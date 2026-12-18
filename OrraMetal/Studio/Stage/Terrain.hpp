#pragma once

// Ground that is sculpted: the engine's VolumetricTerrainSdfSystem. A brush cuts into the ground or adds to
// it, and what is left is asked of the engine place by place, so the surface that is drawn is the one the
// game's feet would find. The engine turns the field into triangles only on the GPU, so the stage draws the
// surface as lines laid over it.

#include "Engine/World/Terrain/Volumetric/VolumetricTerrainSdf.hpp"
#include "Show.hpp"
#include "Stage.hpp"
#include "World.hpp"

#include <algorithm>
#include <memory>
#include <string>
#include <vector>

namespace orra::stage {

namespace terrain = ::engine::world::terrain::volumetric;

// The ground before anybody sculpts it: level, at a height. One to a stage.
struct TerrainGround {
	float baseHeightCm = 0.f;
};

// One stroke of a brush. The engine's own struct packs these into three vectors whose parts mean different
// things for each shape; here each has its name.
struct TerrainBrush {
	terrain::SdfCsgOpKind op = terrain::SdfOpSmoothSubtract;
	terrain::SdfCsgShapeKind shape = terrain::SdfShapeSphere;
	simd_float3 atCm{ 0.f, 0.f, 0.f };
	float radiusCm = 150.f;
	// The far end of a capsule, which is how a tunnel is cut.
	simd_float3 endCm{ 300.f, 0.f, 0.f };
	// How far a box or an ellipsoid reaches each way from its middle.
	simd_float3 halfExtentsCm{ 150.f, 150.f, 150.f };
	float smoothCm = 30.f;
	// A crater: how deep its bowl, and how high and wide the rim thrown up round it.
	float depthCm = 80.f;
	float rimHeightCm = 20.f;
	float rimWidthCm = 60.f;
	uint32_t materialId = 1u;
};

class Terrain final : public System {
public:
	static void describe( std::vector<Kind>& kinds, const terrain::VolumetricTerrainSdfConfig& config ) {
		kinds.push_back( Kind::of<TerrainGround>( "world", "ground" ).level( "baseHeightCm" ).looks( "ground", "quiet" ).only() );
		TerrainBrush usual;
		usual.smoothCm = config.defaultSmoothBlendCm;
		usual.materialId = config.defaultMaterialId;
		Kind brush = Kind::of<TerrainBrush>( "world", "terrain" );
		brush.rules = describe::rules( usual );
		kinds.push_back( brush.place( "atCm" )
							 .place( "endCm" )
							 .when( "endCm", "shape", { "SdfShapeCapsule" } )
							 .when( "halfExtentsCm", "shape", { "SdfShapeEllipsoid", "SdfShapeBox" } )
							 .unless( "radiusCm", "shape", { "SdfShapeEllipsoid", "SdfShapeBox" } )
							 .when( "depthCm", "shape", { "SdfShapeCrater" } )
							 .when( "rimHeightCm", "shape", { "SdfShapeCrater" } )
							 .when( "rimWidthCm", "shape", { "SdfShapeCrater" } )
							 .end( "endCm" )
							 .reach( "radiusCm" )
							 .reach( "rimWidthCm", { .past = "radiusCm" } )
							 .size( "halfExtentsCm" )
							 .level( "depthCm", { .from = "atCm", .down = true } )
							 .level( "rimHeightCm", { .from = "atCm" } )
							 .looks( "ground", "quiet" )
							 .first( { "op", "shape", "radiusCm", "smoothCm" } ) );
	}

	void build( Setting& setting, Recorder& record ) override {
		using namespace terrain;
		struct Stroke {
			std::string id;
			TerrainBrush brush;
		};
		std::vector<Stroke> strokes;
		float base = 0.f;
		bool grounded = false;
		for ( const Item& item : setting.document.items ) {
			if ( item.kind == "world.ground" ) {
				if ( const auto ground = made<TerrainGround>( item, setting.faults ) ) {
					base = ground->baseHeightCm;
					grounded = true;
				}
			} else if ( item.kind == "world.terrain" ) {
				if ( const auto brush = made<TerrainBrush>( item, setting.faults ) )
					strokes.push_back( { item.id, *brush } );
			}
		}
		if ( strokes.empty() && !grounded )
			return;
		const auto config = configured<VolumetricTerrainSdfConfig>( setting, "World/Terrain/Volumetric/VolumetricTerrainSdf" );
		// Kept for the whole shot, since the field bus asks it where the ground is whenever anybody wants to know.
		ground_ = std::make_unique<VolumetricTerrainSdfSystem>( config );
		VolumetricTerrainSdfSystem& ground = *ground_;
		ground.setFlatHeightfield( base );
		if ( setting.world )
			(void)setting.world->fields().geometrySdf().registerSdfProducer( &Terrain::solid, ground_.get() );
		// The engine sculpts inside a square of bricks and says nothing of a stroke that falls outside it.
		const float brick = config.voxelSizeCm * 16.f;
		const simd_float2 low{ float( config.portalOriginBrickX ) * brick, float( config.portalOriginBrickY ) * brick };
		const simd_float2 high{ low.x + float( config.portalWidthBricks ) * brick, low.y + float( config.portalHeightBricks ) * brick };
		for ( const Stroke& stroke : strokes ) {
			const TerrainBrush& b = stroke.brush;
			if ( b.atCm.x < low.x || b.atCm.y < low.y || b.atCm.x > high.x || b.atCm.y > high.y ) {
				setting.faults.push_back( { stroke.id, "atCm", "is outside the ground the engine can sculpt, which its settings give" } );
				continue;
			}
			ground.applyCsgEditCpu( edit( b ) );
		}
		// What is left, laid over with lines a little way apart, out to where each stroke could have reached.
		for ( const Stroke& stroke : strokes ) {
			const TerrainBrush& b = stroke.brush;
			float reach = b.radiusCm;
			if ( b.shape == SdfShapeEllipsoid || b.shape == SdfShapeBox )
				reach = std::max( b.halfExtentsCm.x, b.halfExtentsCm.y );
			if ( b.shape == SdfShapeCrater )
				reach = b.radiusCm + b.rimWidthCm;
			reach += b.smoothCm + 2.f * config.voxelSizeCm;
			simd_float3 from = b.atCm, to = b.atCm;
			if ( b.shape == SdfShapeCapsule ) {
				from = simd_min( b.atCm, b.endCm );
				to = simd_max( b.atCm, b.endCm );
			}
			static constexpr int lines = 24;
			const auto surface = [&]( int i, int j ) {
				const float x = from.x - reach + ( to.x - from.x + 2.f * reach ) * float( i ) / float( lines );
				const float y = from.y - reach + ( to.y - from.y + 2.f * reach ) * float( j ) / float( lines );
				// Asked from above, so that the ground a tunnel runs under is still the ground.
				const AuthoritativeSurfaceHit hit =
					ground.querySurfaceCpu( VsdfF3{ x, y, std::max( from.z, to.z ) + reach + config.narrowBandCm } );
				return V3{ x, y, hit.surfacePosAndSignedDepthCm.z };
			};
			double lowest = 1.e12, highest = -1.e12;
			for ( int j = 0; j <= lines; ++j ) {
				Shape along{ "line", "first", {} }, across{ "line", "first", {} };
				for ( int i = 0; i <= lines; ++i ) {
					along.points.push_back( surface( i, j ) );
					across.points.push_back( surface( j, i ) );
					lowest = std::min( lowest, along.points.back().z );
					highest = std::max( highest, along.points.back().z );
				}
				record.shape( stroke.id, std::move( along ) );
				record.shape( stroke.id, std::move( across ) );
			}
			// A tunnel leaves the ground over it as it was, so the line it is cut along is drawn too.
			if ( b.shape == SdfShapeCapsule )
				record.shape( stroke.id, Shape{ "line", "quiet", { v3( b.atCm ), v3( b.endCm ) } } );
			record.place( stroke.id, "positionCm", v3( b.atCm ) );
			record.value( stroke.id, "lowestCm", lowest );
			record.value( stroke.id, "highestCm", highest );
		}
	}

	void step( Frame&, Recorder& ) override {}

private:
	// The ground as the field bus asks for it, in the bus's metres. What it answers with is the engine's own
	// measure of the ground, which is taken straight down: how far the place is above the surface under it,
	// or below the surface over it. That is the distance to level ground, and more than the distance to
	// ground that slopes. Nothing here asks for memory.
	static bool solid( void* context, simd_float3 atM, bus::SdfSampleResult& out ) noexcept {
		const auto& ground = *static_cast<const terrain::VolumetricTerrainSdfSystem*>( context );
		const simd_float3 at = inCentimetres( atM );
		const terrain::AuthoritativeSurfaceHit hit = ground.querySurfaceCpu( terrain::VsdfF3{ at.x, at.y, at.z } );
		out.signedDistanceM = inMetres( at.z - hit.surfacePosAndSignedDepthCm.z );
		out.normal = simd_float3{ hit.normalAndCeilingZCm.x, hit.normalAndCeilingZCm.y, hit.normalAndCeilingZCm.z };
		out.materialId = hit.materialId;
		out.valid = true;
		return true;
	}

	std::unique_ptr<terrain::VolumetricTerrainSdfSystem> ground_;

	// A stroke as the engine takes it. A crater and a tunnel are made by the engine's own makers.
	[[nodiscard]] static terrain::SdfCsgEdit edit( const TerrainBrush& b ) noexcept {
		using namespace terrain;
		const VsdfF3 at{ b.atCm.x, b.atCm.y, b.atCm.z };
		if ( b.shape == SdfShapeCrater ) {
			SdfCsgEdit out = VolumetricTerrainSdfSystem::makeBlastCrater( at, b.radiusCm, b.depthCm, b.rimHeightCm,
																		 b.rimWidthCm, b.smoothCm, b.materialId );
			return out;
		}
		SdfCsgEdit out{};
		out.opKind = b.op;
		out.shapeKind = b.shape;
		out.materialId = b.materialId;
		switch ( b.shape ) {
			case SdfShapeCapsule:
				out.p0AndRadiusCm = VsdfF4{ at.x, at.y, at.z, b.radiusCm };
				out.p1AndSmoothCm = VsdfF4{ b.endCm.x, b.endCm.y, b.endCm.z, b.smoothCm };
				break;
			case SdfShapeEllipsoid:
			case SdfShapeBox:
				out.p0AndRadiusCm = VsdfF4{ at.x, at.y, at.z, b.halfExtentsCm.x };
				out.p1AndSmoothCm = VsdfF4{ b.halfExtentsCm.x, b.halfExtentsCm.y, b.halfExtentsCm.z, b.smoothCm };
				break;
			default:
				out.p0AndRadiusCm = VsdfF4{ at.x, at.y, at.z, b.radiusCm };
				out.p1AndSmoothCm = VsdfF4{ 0.f, 0.f, 0.f, b.smoothCm };
				break;
		}
		return out;
	}
};

} // namespace orra::stage
