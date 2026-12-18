// World: roads, rivers and wires laid over the ground, rooms that fit their neighbours, and blocks cut into lots.

#include "Studio/Bench/Bind.hpp"
#include "Engine/World/PCG/WorldPcgAndSplineGraph.hpp"

#include <array>
#include <cmath>
#include <vector>

using namespace engine::world::pcg;
using orra::bench::Picture;

namespace {

using Pcg = WorldPcgAndSplineGraphConfig;

// --- Corridors ---------------------------------------------------------------------------------------

// The ground of the engine's own test, 160 m by 80 m: a valley and then a ridge, crossed by a level highway from
// west to east, by a river from north to south with a rise written into it, and by a power line.
struct Route {
	float roadElevationM = 10.f, roadHalfWidthM = 4.f, roadBowM = 0.f;
	float valleyDepthM = 10.f, ridgeHeightM = 12.f;
	bool river = true, enforceRiverMonotonicity = true, powerline = true;
};
// The height that is white in the picture of the ground.
struct Shade {
	float whiteHeightM = 25.f;
};

struct Segment {
	SplineKind kind{};
	bool embankment = false, cut = false, bridge = false, tunnel = false, riverBed = false, noCarve = false;
	float elevationClearanceM = 0.f, bankAngleRad = 0.f;
	simd_float3 posM{};
};
struct Anchor {
	AnchorKind kind{};
	simd_float3 posM{};
	uint32_t spacingIndex = 0;
};
struct Crossing {
	SplineKind kindA{}, kindB{};
	uint32_t splineIdA = 0, splineIdB = 0;
	simd_float3 posM{};
};
struct Laid {
	PcgError built{}, carved{};
	size_t allocatedBytes = 0;
	// The carved ground under the bridge, over the tunnel and in the river's bed, where the engine's test looks.
	float carvedInValleyM = 0.f, carvedOnRidgeM = 0.f, carvedRiverBedM = 0.f;
	std::vector<Segment> segments;
	std::vector<Anchor> anchors;
	std::vector<Crossing> intersections;
	std::vector<float> naturalAlongRoadM, carvedAlongRoadM, carvedAlongRiverM;
	Picture carvedGround, corridorMask;
};

[[nodiscard]] TerrainHeightField groundOf( const Route& in ) {
	TerrainHeightField out;
	out.allocate( 0.f, 0.f, 160.f, 80.f, 81u, 41u, 10.f );
	for ( uint32_t y = 0; y < out.dimY; ++y )
		for ( uint32_t x = 0; x < out.dimX; ++x ) {
			const float east = 2.f * float( x );
			float height = 10.f;
			if ( east > 25.f && east < 65.f )
				height -= in.valleyDepthM * .5f * ( 1.f + std::cos( kPcgPi * ( east - 45.f ) / 20.f ) );
			if ( east > 95.f && east < 135.f )
				height += in.ridgeHeightM * .5f * ( 1.f + std::cos( kPcgPi * ( east - 115.f ) / 20.f ) );
			out.set( x, y, height );
		}
	return out;
}

[[nodiscard]] SplineControlPoint at( float east, float north, float up ) {
	SplineControlPoint out;
	out.posM[0] = east;
	out.posM[1] = north;
	out.posM[2] = up;
	return out;
}

// --- Rooms -------------------------------------------------------------------------------------------

// The three sets of tiles of the engine's own test.
enum class Tiles { Dungeon, CycleTrap, Permissive };

struct Rooms {
	Tiles tiles = Tiles::Dungeon;
	uint32_t dimX = 8, dimY = 8, dimZ = 4;
	uint64_t seed = 0x5EED1234ull;
	// The dungeon's wall and corridor, or the trap's four cells: what the test pins. Or two that cannot touch.
	bool pins = true, impossiblePins = false;
	uint32_t layerZ = 1;
};

struct Collapsed {
	PcgError error{};
	uint32_t collapsedCells = 0, backtracks = 0, propagations = 0;
	size_t peakDecisionStackBytes = 0, peakTrailBytes = 0;
	bool verified = false;
	uint32_t checkedPairs = 0;
	// One layer from above, each tile in a colour of its own.
	Picture layer;
};

struct Tileset {
	std::vector<WfcTileRule> rules;
	std::vector<WfcPinConstraint> pins;
};

[[nodiscard]] Tileset tilesOf( const Rooms& in ) {
	Tileset out;
	if ( in.tiles == Tiles::Dungeon ) {
		// Sockets on the four sides and on the two faces, as the test writes them.
		enum : uint32_t { solid = 1, open = 2, sky = 4 };
		enum : uint32_t { baseWall = 1, baseFloor = 2, wallStack = 4, roomAir = 8, roof = 16 };
		struct Spec {
			float weight;
			uint32_t px, nx, py, ny, pz, nz, minZ, maxZ, symmetry;
		};
		const uint32_t under = baseFloor | roomAir;
		const std::array<Spec, 16> specs{ {
			{ 1.5f, solid, solid, solid, solid, baseWall, baseWall, 0, 0, kWfcSymBoundaryGround },
			{ 2.f, solid, solid, solid, solid, baseFloor, baseFloor, 0, 0, kWfcSymBoundaryGround },
			{ 2.5f, solid, solid, solid, solid, wallStack, baseWall | wallStack, 1, 2, kWfcSymRotZ90 },
			{ 1.6f, open, open, open, open, roomAir, under, 1, 2, kWfcSymRotZ90 },
			{ 1.2f, open, open, solid, solid, roomAir, under, 1, 2, kWfcSymRotZ180 },
			{ 1.2f, solid, solid, open, open, roomAir, under, 1, 2, kWfcSymRotZ180 },
			{ 1.f, open, solid, open, solid, roomAir, under, 1, 2, kWfcSymNone },
			{ 1.f, solid, open, open, solid, roomAir, under, 1, 2, kWfcSymNone },
			{ 1.f, open, solid, solid, open, roomAir, under, 1, 2, kWfcSymNone },
			{ 1.f, solid, open, solid, open, roomAir, under, 1, 2, kWfcSymNone },
			{ .9f, open, open, open, solid, roomAir, under, 1, 2, kWfcSymNone },
			{ .9f, open, open, solid, open, roomAir, under, 1, 2, kWfcSymNone },
			{ .9f, open, solid, open, open, roomAir, under, 1, 2, kWfcSymNone },
			{ .9f, solid, open, open, open, roomAir, under, 1, 2, kWfcSymNone },
			{ 1.5f, sky, sky, sky, sky, roof, wallStack, 3, 3, kWfcSymBoundaryAir },
			{ 1.5f, sky, sky, sky, sky, roof, roomAir, 3, 3, kWfcSymBoundaryAir },
		} };
		out.rules.resize( specs.size() );
		for ( size_t a = 0; a < specs.size(); ++a ) {
			WfcTileRule& rule = out.rules[a];
			rule.tileId = uint32_t( a );
			rule.weight = specs[a].weight;
			rule.symmetryFlags = specs[a].symmetry;
			rule.minZLayer = specs[a].minZ;
			rule.maxZLayer = specs[a].maxZ;
			for ( size_t b = 0; b < specs.size(); ++b ) {
				const uint32_t bit = 1u << b;
				rule.socketMaskPosX |= specs[a].px & specs[b].nx ? bit : 0u;
				rule.socketMaskNegX |= specs[a].nx & specs[b].px ? bit : 0u;
				rule.socketMaskPosY |= specs[a].py & specs[b].ny ? bit : 0u;
				rule.socketMaskNegY |= specs[a].ny & specs[b].py ? bit : 0u;
				rule.socketMaskPosZ |= specs[a].pz & specs[b].nz ? bit : 0u;
				rule.socketMaskNegZ |= specs[a].nz & specs[b].pz ? bit : 0u;
			}
		}
		if ( in.pins )
			out.pins = { { 0, 0, 1, 1u << 2 }, { 4, 4, 1, 1u << 4 } };
		if ( in.impossiblePins )
			out.pins = { { 0, 0, 1, 1u << 2 }, { 0, 0, 2, 1u << 3 } };
	} else if ( in.tiles == Tiles::CycleTrap ) {
		// A ring of four cells whose likeliest first choice cannot be finished, so that the solver has to go back.
		out.rules.resize( 4 );
		for ( uint32_t i = 0; i < 4; ++i ) {
			out.rules[i].tileId = i;
			out.rules[i].weight = i == 0 ? 10000.f : 1.f;
			out.rules[i].minZLayer = 0;
			out.rules[i].maxZLayer = kPcgInvalidId;
			out.rules[i].socketMaskPosZ = out.rules[i].socketMaskNegZ = 0xFu;
		}
		const auto east = [&]( uint32_t a, uint32_t b ) {
			out.rules[a].socketMaskPosX |= 1u << b;
			out.rules[b].socketMaskNegX |= 1u << a;
		};
		const auto north = [&]( uint32_t a, uint32_t b ) {
			out.rules[a].socketMaskPosY |= 1u << b;
			out.rules[b].socketMaskNegY |= 1u << a;
		};
		east( 0, 1 ), east( 1, 3 ), east( 2, 2 ), east( 3, 3 );
		north( 0, 1 ), north( 1, 2 ), north( 3, 2 ), north( 3, 3 );
		if ( in.pins )
			out.pins = { { 0, 0, 0, 0b1001 }, { 1, 0, 0, 0b1010 }, { 0, 1, 0, 0b1110 }, { 1, 1, 0, 0b1100 } };
		if ( in.impossiblePins )
			out.pins = { { 0, 0, 0, 0b0001 }, { 1, 0, 0, 0b1000 } };
	} else {
		out.rules.resize( 4 );
		for ( uint32_t i = 0; i < 4; ++i ) {
			WfcTileRule& rule = out.rules[i];
			rule.tileId = 100u + i;
			rule.weight = 1.f + .25f * float( i );
			rule.socketMaskPosX = rule.socketMaskNegX = rule.socketMaskPosY = rule.socketMaskNegY = 0xFu;
			rule.socketMaskPosZ = rule.socketMaskNegZ = 0xFu;
		}
	}
	return out;
}

// A colour for each tile, so that one can be told from the next.
constexpr simd_float3 tileColors[16] = {
	{ .10f, .10f, .12f }, { .30f, .26f, .22f }, { .20f, .20f, .24f }, { .92f, .88f, .76f }, { .30f, .55f, .90f },
	{ .20f, .40f, .75f }, { .30f, .75f, .45f }, { .22f, .62f, .38f }, { .45f, .82f, .55f }, { .16f, .50f, .30f },
	{ .95f, .62f, .22f }, { .85f, .50f, .15f }, { .98f, .74f, .36f }, { .75f, .42f, .12f }, { .55f, .30f, .60f },
	{ .75f, .50f, .82f },
};

// --- Lots --------------------------------------------------------------------------------------------

struct Block {
	float widthM = 120.f, depthM = 80.f, yawDeg = 0.f;
	uint64_t seed = 42;
	bool streetNegU = true, streetPosU = true, streetNegV = true, streetPosV = true;
};
// A CityLotParcel, in the block's own two directions, with its zoning by name.
struct Lot {
	ZoningKind zoning{};
	simd_float2 minUvM{}, maxUvM{}, frontEdgeDir{};
	float buildingHeightLimitM = 0.f, streetDistanceM = 0.f;
	uint32_t parcelId = 0, streetEdgeMask = 0, subdivisionDepth = 0;
};
struct Parcelled {
	PcgError error{};
	float blockAreaM2 = 0.f, totalParcelAreaM2 = 0.f;
	std::vector<Lot> parcels;
	// The block from above, each lot in the colour of its zoning: plaza, residential, civic, industrial, park.
	Picture plan;
};

constexpr simd_float3 zoneColors[5] = {
	{ .85f, .82f, .70f }, { .85f, .45f, .30f }, { .30f, .50f, .85f }, { .50f, .50f, .55f }, { .30f, .70f, .35f },
};

const orra::bench::Bound pcg{ []( orra::bench::Bindings& bind ) {
	const char* header = "OrraMetal/Engine/World/PCG/WorldPcgAndSplineGraph.hpp";

	bind.at( header, "Bridge, tunnel and culvert classification with terrain carving" )
		.config<Pcg>()
		.input<Route>()
		.input<Shade>()
		.limit( "roadElevationM", -10., 40. )
		.limit( "roadHalfWidthM", .5, 20. )
		.limit( "roadBowM", -30., 30. )
		.limit( "valleyDepthM", 0., 40. )
		.limit( "ridgeHeightM", 0., 40. )
		.limit( "whiteHeightM", 1., 100. )
		.answer( []( const Route& in, const Shade& shade, const Pcg& config ) {
			const TerrainHeightField ground = groundOf( in );
			SplineNetworkAndCarver network;
			network.initialize( config );
			Laid out;

			SplineSpec highway;
			highway.splineId = 100;
			highway.kind = kSplineRoad;
			highway.halfWidthM = in.roadHalfWidthM;
			highway.shoulderWidthM = 2.f;
			highway.emitLampPosts = true;
			for ( int i = 0; i <= 6; ++i )
				highway.controlPoints.push_back(
					at( 5.f + 25.f * float( i ), 40.f + in.roadBowM * std::sin( kPcgPi * float( i ) / 6.f ), in.roadElevationM ) );
			out.built = network.addSpline( highway );
			if ( in.river && out.built == PcgErrNone ) {
				SplineSpec river;
				river.splineId = 200;
				river.kind = kSplineRiver;
				river.halfWidthM = 4.5f;
				river.shoulderWidthM = 2.f;
				river.enforceRiverMonotonicity = in.enforceRiverMonotonicity;
				const float north[5]{ 5.f, 22.f, 40.f, 58.f, 75.f }, up[5]{ 14.f, 11.5f, 16.f, 9.5f, 7.f };
				for ( int i = 0; i < 5; ++i )
					river.controlPoints.push_back( at( 80.f, north[i], up[i] ) );
				out.built = network.addSpline( river );
			}
			if ( in.powerline && out.built == PcgErrNone ) {
				SplineSpec wire;
				wire.splineId = 300;
				wire.kind = kSplinePowerline;
				wire.controlPoints = { at( 10.f, 12.f, 20.f ), at( 140.f, 12.f, 20.f ) };
				out.built = network.addSpline( wire );
			}
			if ( out.built == PcgErrNone )
				out.built = network.buildNetwork( &ground );
			out.allocatedBytes = network.allocatedBytes();
			if ( out.built != PcgErrNone )
				return out;

			for ( const SplineSegmentGpu& from : network.segments() ) {
				Segment each;
				each.kind = SplineKind( from.kind );
				each.embankment = from.bridgeOrTunnelFlags & kSplineSegFlagEmbankment;
				each.cut = from.bridgeOrTunnelFlags & kSplineSegFlagCut;
				each.bridge = from.bridgeOrTunnelFlags & kSplineSegFlagBridge;
				each.tunnel = from.bridgeOrTunnelFlags & kSplineSegFlagTunnel;
				each.riverBed = from.bridgeOrTunnelFlags & kSplineSegFlagRiverBed;
				each.noCarve = from.bridgeOrTunnelFlags & kSplineSegFlagNoCarve;
				each.elevationClearanceM = from.elevationClearanceM;
				each.bankAngleRad = from.bankAngleRad;
				each.posM = { from.p0[0], from.p0[1], from.p0[2] };
				out.segments.push_back( each );
			}
			for ( const SplineAnchorPoint& from : network.anchors() )
				out.anchors.push_back( { AnchorKind( from.anchorKind ), { from.worldPos[0], from.worldPos[1], from.worldPos[2] },
										 from.spacingIndex } );
			for ( const SplineIntersection& from : network.intersections() )
				out.intersections.push_back( { SplineKind( from.kindA ), SplineKind( from.kindB ), from.splineIdA, from.splineIdB,
											   { from.worldPos[0], from.worldPos[1], from.worldPos[2] } } );

			TerrainHeightField carved;
			std::vector<float> mask;
			out.carved = network.carveHeightfieldCpu(
				ground, carved, mask,
				config.makeCarveUniforms( ground.originXY[0], ground.originXY[1], ground.spanM[0], ground.spanM[1], ground.dimX,
										  ground.dimY, uint32_t( network.segments().size() ) ) );
			if ( out.carved != PcgErrNone )
				return out;
			out.carvedInValleyM = carved.sampleBilinear( 45.f, 40.f );
			out.carvedOnRidgeM = carved.sampleBilinear( 115.f, 40.f );
			out.carvedRiverBedM = carved.sampleBilinear( 80.f, 65.f );
			for ( float east = 0.f; east <= 160.f; east += 2.f ) {
				out.naturalAlongRoadM.push_back( ground.sampleBilinear( east, 40.f ) );
				out.carvedAlongRoadM.push_back( carved.sampleBilinear( east, 40.f ) );
			}
			for ( float north = 0.f; north <= 80.f; north += 2.f )
				out.carvedAlongRiverM.push_back( carved.sampleBilinear( 80.f, north ) );
			out.carvedGround.width = out.corridorMask.width = carved.dimX;
			out.carvedGround.height = out.corridorMask.height = carved.dimY;
			// North is up, as on a map.
			for ( uint32_t y = carved.dimY; y-- > 0; )
				for ( uint32_t x = 0; x < carved.dimX; ++x ) {
					const float height = carved.at( x, y ) / shade.whiteHeightM, corridor = mask[size_t( y ) * carved.dimX + x];
					out.carvedGround.pixels.push_back( simd_float4{ height, height, height, 1.f } );
					out.corridorMask.pixels.push_back( simd_float4{ corridor, corridor, corridor, 1.f } );
				}
			return out;
		} )
		.line( "naturalAlongRoadM", "eastM", 0., 160. )
		.line( "carvedAlongRoadM", "eastM", 0., 160. )
		.line( "carvedAlongRiverM", "northM", 0., 80. )
		.sweep( "roadElevationM", 0., 26. );

	bind.at( header, "Wave function collapse with propagation and backtracking", "Wave function collapse" )
		.config<Pcg>()
		.input<Rooms>()
		.limit( "dimX", 1, 64 )
		.limit( "dimY", 1, 64 )
		.limit( "dimZ", 1, 32 )
		.limit( "seed", 0, 4294967295. )
		.limit( "layerZ", 0, 31 )
		.answer( []( const Rooms& in, const Pcg& config ) {
			const Tileset tiles = tilesOf( in );
			WaveFunctionCollapse3D solver;
			solver.initialize( config );
			const WfcSolveResult solved = solver.solve( in.dimX, in.dimY, in.dimZ, tiles.rules, in.seed, tiles.pins );
			Collapsed out;
			out.error = solved.error;
			out.collapsedCells = solved.collapsedCells;
			out.backtracks = solved.backtracks;
			out.propagations = solved.propagations;
			out.peakDecisionStackBytes = solved.peakDecisionStackBytes;
			out.peakTrailBytes = solved.peakTrailBytes;
			out.verified = WaveFunctionCollapse3D::verifySolution( solved, tiles.rules, &out.checkedPairs );
			if ( solved.error == PcgErrNone && in.layerZ < solved.dimZ && !solved.gridTileIds.empty() ) {
				out.layer.width = solved.dimX;
				out.layer.height = solved.dimY;
				out.layer.ready = true;
				for ( uint32_t y = solved.dimY; y-- > 0; )
					for ( uint32_t x = 0; x < solved.dimX; ++x )
						out.layer.pixels.push_back( simd_make_float4( tileColors[solved.tileIdAt( x, y, in.layerZ ) % 16u], 1.f ) );
			}
			return out;
		} )
		// The dungeon's corridor is pinned in the fifth column: a narrower grid is refused for it.
		.sweep( "dimX", 5, 32 );

	bind.at( header, "City block subdivision into zoned street-front lots", "City block" )
		.config<Pcg>()
		.input<Block>()
		.limit( "widthM", 0., 600. )
		.limit( "depthM", 0., 600. )
		.limit( "yawDeg", -180., 180. )
		.limit( "seed", 0, 4294967295. )
		.answer( []( const Block& in, const Pcg& config ) {
			CityBlockPcgSubdivider subdivider;
			subdivider.initialize( config );
			const uint32_t streets = ( in.streetNegU ? uint32_t( kBlockEdgeNegU ) : 0u ) | ( in.streetPosU ? uint32_t( kBlockEdgePosU ) : 0u ) |
									 ( in.streetNegV ? uint32_t( kBlockEdgeNegV ) : 0u ) | ( in.streetPosV ? uint32_t( kBlockEdgePosV ) : 0u );
			const CityBlockObb block = CityBlockObb::makeOriented( 0.f, 0.f, in.widthM, in.depthM, in.yawDeg * kPcgDegToRad, streets, 1u );
			CityBlockSubdivisionResult cut;
			Parcelled out;
			out.error = subdivider.subdivide( block, in.seed, cut );
			out.blockAreaM2 = block.totalAreaM2();
			out.totalParcelAreaM2 = cut.totalParcelAreaM2;
			for ( const CityLotParcel& from : cut.parcels ) {
				Lot each;
				each.zoning = ZoningKind( from.zoningKind );
				each.minUvM = { from.minXY[0], from.minXY[1] };
				each.maxUvM = { from.maxXY[0], from.maxXY[1] };
				each.frontEdgeDir = { from.frontEdgeDir[0], from.frontEdgeDir[1] };
				each.buildingHeightLimitM = from.buildingHeightLimitM;
				each.streetDistanceM = from.streetDistanceM;
				each.parcelId = from.parcelId;
				each.streetEdgeMask = from.streetEdgeMask;
				each.subdivisionDepth = from.subdivisionDepth;
				out.parcels.push_back( each );
			}
			if ( out.error != PcgErrNone || cut.parcels.empty() )
				return out;
			// The block is at the middle of its own two directions, so its lots lie about zero.
			constexpr uint32_t wide = 96, high = 64;
			out.plan.width = wide;
			out.plan.height = high;
			out.plan.ready = true;
			for ( uint32_t y = high; y-- > 0; )
				for ( uint32_t x = 0; x < wide; ++x ) {
					const float u = ( ( float( x ) + .5f ) / float( wide ) - .5f ) * in.widthM;
					const float v = ( ( float( y ) + .5f ) / float( high ) - .5f ) * in.depthM;
					simd_float3 color{};
					for ( const CityLotParcel& lot : cut.parcels )
						if ( u >= lot.minXY[0] && u < lot.maxXY[0] && v >= lot.minXY[1] && v < lot.maxXY[1] ) {
							// Every other lot a little darker, so that neighbours of one zoning can be told apart.
							color = zoneColors[lot.zoningKind % 5u] * ( lot.parcelId % 2u ? .8f : 1.f );
							break;
						}
					out.plan.pixels.push_back( simd_make_float4( color, 1.f ) );
				}
			return out;
		} )
		.sweep( "widthM", 10., 300. );
} };

} // namespace
