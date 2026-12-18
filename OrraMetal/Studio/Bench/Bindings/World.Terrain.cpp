// World: the ground about the camera in rings, and what a foot leaves in it.

#include "Studio/Bench/Bind.hpp"
#include "Engine/World/Terrain/TerrainClipmap.hpp"

#include <vector>

using namespace engine::world::terrain;
namespace multiscale = engine::physics::deformation::multiscale;

namespace {

// --- Rings -------------------------------------------------------------------------------------------

struct Eye {
	simd_float3 cameraPosCm{ 137.4f, -289.7f, 650.f };
	uint32_t deformTexDim = 256;
};

// One ClipmapRingGpu, by what its parts are, and how much of the mesh is drawn for it.
struct Ring {
	uint32_t ringIndex = 0;
	float stepCm = 0.f, morphBandCells = 0.f;
	simd_float2 originCm{}, centerCm{};
	bool hasFinerRingInside = false, morphsToCoarser = false;
	uint32_t holeMinX = 0, holeMinY = 0, holeMaxX = 0, holeMaxY = 0;
	uint32_t indexOffset = 0, indexCount = 0;
};
struct Rings {
	// Where each ring is centred: the finest follows the camera in small steps, the coarsest in large ones.
	simd_float2 ring0CenterCm{}, ring1CenterCm{}, ring2CenterCm{}, ring3CenterCm{}, ring4CenterCm{}, ring5CenterCm{};
	simd_float2 deformationCenterCm{};
	size_t indexCount = 0;
	std::vector<Ring> rings;
};

// --- A footprint -------------------------------------------------------------------------------------

// A boot print as the terrain queues it, and what it is pressed into.
struct Print {
	multiscale::NestedSubstrateKind substrate = multiscale::NestedSubstrateSoilMud;
	multiscale::NestedStampShape shape = multiscale::NestedShapeBootSole;
	float halfLengthCm = 13.f, halfWidthCm = 4.5f, depthCm = 2.5f;
	float wetnessDeposit01 = .85f, compactionDeposit01 = .9f, rimHeightCm = 0.f;
	simd_float2 worldXYCm{ 120.f, -80.f }, forwardDir{ 1.f, .25f };
};
// The NestedDeformStamp it comes to, by what its parts are.
struct Pressed {
	float normalForceN = 0.f, durationS = 0.f, rimWidthCm = 0.f;
	float youngsModulusPa = 0.f, yieldStressPa = 0.f, layerThicknessMm = 0.f;
	float porosity = 0.f, hydraulicConductivityMps = 0.f, saturation01 = 0.f, cohesionPa = 0.f;
	float rimAreaScale = 0.f, treadLugAmp = 0.f;
	simd_float2 forwardDir{};
	// The stamp as the terrain keeps it for its own kernel: with no rim given, the engine's mass-conserving one.
	float queuedDepthCm = 0.f, queuedRimHeightCm = 0.f;
};

// --- The pyramid -------------------------------------------------------------------------------------

struct Heights {
	uint32_t width = 1000, height = 1000, mipCount = 10;
};
struct Planned {
	std::vector<ClipmapSpdMipBatch> batches;
};

const orra::bench::Bound terrain{ []( orra::bench::Bindings& bind ) {
	const char* header = "OrraMetal/Engine/World/Terrain/TerrainClipmap.hpp";

	bind.at( header, "Nested clipmap rings snapped about the camera" )
		.config<TerrainClipmapConfig>()
		.input<Eye>()
		.limit( "cameraPosCm", -1.e7, 1.e7 )
		.limit( "deformTexDim", 1, 4096 )
		.answer( []( const Eye& in, const TerrainClipmapConfig& config ) {
			TerrainClipmapSystem clipmap;
			clipmap.config() = config;
			clipmap.updateDeformationAnchor( in.cameraPosCm.xy, in.deformTexDim );
			const auto rings = clipmap.buildRings( in.cameraPosCm );
			const ClipmapRingMeshIndices mesh = TerrainClipmapSystem::buildRingIndices( rings );
			Rings out;
			out.ring0CenterCm = rings[0].centerMorph.xy;
			out.ring1CenterCm = rings[1].centerMorph.xy;
			out.ring2CenterCm = rings[2].centerMorph.xy;
			out.ring3CenterCm = rings[3].centerMorph.xy;
			out.ring4CenterCm = rings[4].centerMorph.xy;
			out.ring5CenterCm = rings[5].centerMorph.xy;
			out.deformationCenterCm = clipmap.deformationCenterCm();
			out.indexCount = mesh.indices.size();
			for ( uint32_t i = 0; i < kClipmapRings; ++i ) {
				const ClipmapRingGpu& from = rings[i];
				Ring each;
				each.ringIndex = uint32_t( from.originStep.w );
				each.stepCm = from.originStep.z;
				each.morphBandCells = from.centerMorph.z;
				each.originCm = from.originStep.xy;
				each.centerCm = from.centerMorph.xy;
				each.hasFinerRingInside = from.meta.y != 0u;
				each.morphsToCoarser = from.centerMorph.w != 0.f;
				each.holeMinX = from.holeBounds.x;
				each.holeMinY = from.holeBounds.y;
				each.holeMaxX = from.holeBounds.z;
				each.holeMaxY = from.holeBounds.w;
				each.indexOffset = mesh.indexOffsets[i];
				each.indexCount = mesh.indexCounts[i];
				out.rings.push_back( each );
			}
			return out;
		} )
		.sweep( "cameraPosCm.x", 0., 6400. );

	bind.at( header, "Footprint depth as a poroelastic stamp load", "Footprint" )
		.also( "OrraMetal/Engine/Physics/Deformation/MultiScale/NestedDeformationClipmap.hpp" )
		.config<TerrainClipmapConfig>()
		.input<Print>()
		.limit( "halfLengthCm", 1., 200. )
		.limit( "halfWidthCm", 1., 200. )
		.limit( "depthCm", 0., 30. )
		.limit( "rimHeightCm", 0., 30. )
		.limit( "worldXYCm", -1.e6, 1.e6 )
		.limit( "forwardDir", -1., 1. )
		.answer( []( const Print& in, const TerrainClipmapConfig& config ) {
			TerrainClipmapSystem clipmap;
			clipmap.config() = config;
			clipmap.queueFootprint( in.worldXYCm, in.forwardDir, in.halfLengthCm, in.halfWidthCm, in.depthCm, in.wetnessDeposit01,
									in.compactionDeposit01, in.rimHeightCm );
			const DeformationStamp& queued = clipmap.queuedStamps().front();
			const multiscale::NestedDeformStamp stamp = TerrainClipmapSystem::toNestedDeformStamp( queued, in.substrate, in.shape );
			Pressed out;
			out.normalForceN = stamp.loadAndSuction.x;
			out.durationS = stamp.loadAndSuction.y;
			out.rimWidthCm = stamp.loadAndSuction.w;
			out.youngsModulusPa = stamp.mechanical.x;
			out.yieldStressPa = stamp.mechanical.y;
			out.layerThicknessMm = stamp.mechanical.w;
			out.porosity = stamp.poroelastic.x;
			out.hydraulicConductivityMps = stamp.poroelastic.y;
			out.saturation01 = stamp.poroelastic.z;
			out.cohesionPa = stamp.poroelastic.w;
			out.rimAreaScale = stamp.rimAreaScale;
			out.treadLugAmp = stamp.treadLugAmp;
			out.forwardDir = stamp.dirAndShear.xy;
			out.queuedDepthCm = queued.shapeCm.z;
			out.queuedRimHeightCm = queued.shapeCm.w;
			return out;
		} )
		.sweep( "depthCm", 0., 12. );

	bind.at( header, "Min-max height pyramid dispatch plan by texture size", "Mip batches" )
		.input<Heights>()
		.limit( "width", 1, 16384 )
		.limit( "height", 1, 16384 )
		.limit( "mipCount", 1, 15 )
		.answer( []( const Heights& in ) {
			return Planned{ TerrainClipmapSystem::planMinMaxMipBatches( in.width, in.height, in.mipCount ) };
		} )
		.sweep( "width", 16, 2048 );
} };

} // namespace
