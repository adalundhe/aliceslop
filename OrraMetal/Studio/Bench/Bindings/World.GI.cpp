// World: what light bounces off, kept as sparse bricks of voxels in a near cascade and a wide one.

#include "Studio/Bench/Bind.hpp"
#include "Engine/World/GI/VoxelIrradiance.hpp"

using namespace engine::world::gi;

namespace {

// The courtyard of the engine's own test: a white floor, a red brick wall with a cornice, a tree's canopy and a
// stone alcove.
struct Courtyard {
	float floorHalfCm = 750.f;
	float wallHeightCm = 550.f, wallLengthCm = 1000.f;
	simd_float3 canopyCenterCm{ -300.f, -350.f, 360.f };
	float canopyRadiusCm = 160.f;
	bool alcove = true;
};

[[nodiscard]] VoxelCache cacheOf( const Courtyard& in, const VoxelIrradianceConfig& config ) {
	VoxelCache cache;
	cache.configure( config.cascade0, config.cascade1, config.maxBricks );
	const simd_float3 none{ 0.f, 0.f, 0.f };
	cache.voxelizeBox( { -in.floorHalfCm, -in.floorHalfCm, -50.f }, { in.floorHalfCm, in.floorHalfCm, 0.f },
					   { .84f, .84f, .84f }, none, 1.f, 0.f, kVoxelFlagTerrain, { 0.f, 0.f, 1.f } );
	if ( in.wallHeightCm > 0.f ) {
		cache.voxelizeBox( { 250.f, -.5f * in.wallLengthCm, 0.f }, { 400.f, .5f * in.wallLengthCm, in.wallHeightCm },
						   { .90f, .06f, .05f }, none, 1.f, 0.f, kVoxelFlagNone, { -1.f, 0.f, 0.f } );
		cache.voxelizeTriangle( { 250.f, -200.f, in.wallHeightCm }, { 250.f, 200.f, in.wallHeightCm },
								{ 200.f, 0.f, in.wallHeightCm + 50.f }, { .85f, .10f, .08f } );
	}
	if ( in.canopyRadiusCm > 0.f )
		cache.voxelizeFoliageCanopy( in.canopyCenterCm, in.canopyRadiusCm, { .14f, .56f, .12f }, { .12f, .88f, .10f }, .72f,
									 .90f );
	if ( in.alcove ) {
		cache.voxelizeBox( { -700.f, 250.f, 250.f }, { -350.f, 650.f, 350.f }, { .45f, .45f, .46f }, none, 1.f, 0.f,
						   kVoxelFlagNone, { 0.f, 0.f, -1.f } );
		cache.voxelizeBox( { -700.f, 250.f, 0.f }, { -600.f, 650.f, 300.f }, { .45f, .45f, .46f }, none, 1.f, 0.f,
						   kVoxelFlagNone, { 1.f, 0.f, 0.f } );
	}
	return cache;
}

// One brick that holds something, where the cache's table says it is, with its VoxelBrickSummary unpacked.
struct Brick {
	uint32_t cascade = 0;
	simd_float3 minCm{};
	float sideCm = 0.f;
	uint32_t occupiedCount = 0;
	simd_float3 avgAlbedo{}, avgNormal{};
	float occupancy01 = 0.f, translucency01 = 0.f;
};

[[nodiscard]] std::vector<Brick> bricksOf( VoxelCache& cache ) {
	std::vector<Brick> out;
	const auto cascades = cache.cascadeDescs();
	const std::vector<uint32_t>& table = cache.brickTable();
	const std::vector<VoxelBrickSummary>& summaries = cache.brickSummaries();
	for ( uint32_t which = 0; which < kVoxelCascades; ++which ) {
		const simd_uint4 dims = cascades[which].brickDimsOffset;
		const simd_float4 origin = cascades[which].originVoxelSizeCm;
		const float side = origin.w * float( kVoxelBrickDim );
		for ( uint32_t z = 0; z < dims.z; ++z )
			for ( uint32_t y = 0; y < dims.y; ++y )
				for ( uint32_t x = 0; x < dims.x; ++x ) {
					const uint32_t slot = table[dims.w + x + dims.x * ( y + dims.y * z )];
					if ( slot == kVoxelEmptyBrick )
						continue;
					const VoxelBrickSummary& summary = summaries[cascades[which].poolMeta.x + slot];
					const auto albedo = unpackVoxelRgba8( summary.avgAlbedoOpacity );
					const auto normal = unpackVoxelNormal( summary.avgNx, summary.avgNy, summary.avgNz );
					out.push_back( { which,
									 origin.xyz + side * simd_float3{ float( x ), float( y ), float( z ) },
									 side,
									 summary.occupiedCount,
									 { albedo.x, albedo.y, albedo.z },
									 { normal.x, normal.y, normal.z },
									 albedo.w,
									 unpackVoxelRgba8( summary.avgTranslucency ).w } );
				}
	}
	return out;
}

struct Cached {
	uint32_t nearBricks = 0, nearBrickSlots = 0, wideBricks = 0, wideBrickSlots = 0;
	float sparsityRatio = 0.f;
	size_t voxelCount = 0;
	std::vector<Brick> bricks;
};

const orra::bench::Bound gi{ []( orra::bench::Bindings& bind ) {
	bind.at( "OrraMetal/Engine/World/GI/VoxelIrradiance.hpp", "Sparse voxel brick occupancy of a scene by cascade" )
		.config<VoxelIrradianceConfig>()
		.input<Courtyard>()
		.limit( "floorHalfCm", 50., 6000. )
		.limit( "wallHeightCm", 0., 6000. )
		.limit( "wallLengthCm", 50., 6000. )
		.limit( "canopyCenterCm", -6000., 6000. )
		.limit( "canopyRadiusCm", 0., 3000. )
		.answer( []( const Courtyard& in, const VoxelIrradianceConfig& config ) {
			VoxelCache cache = cacheOf( in, config );
			Cached out{ cache.allocatedBrickCount( 0 ), cache.totalBrickSlotCount( 0 ), cache.allocatedBrickCount( 1 ),
						cache.totalBrickSlotCount( 1 ),	cache.sparsityRatio(),			cache.voxelPool().size(),
						{} };
			out.bricks = bricksOf( cache );
			return out;
		} )
		// The bricks themselves: the near cascade's as bodies, the wide one's as what stands still.
		.figure( []( const Courtyard& in, const VoxelIrradianceConfig& config ) {
			VoxelCache cache = cacheOf( in, config );
			orra::bench::Solids out;
			for ( const Brick& each : bricksOf( cache ) ) {
				const float half = .5f * each.sideCm;
				out.box( each.minCm + half, { half, half, half }, { 0.f, 0.f, 0.f, 1.f }, each.cascade == 0 );
			}
			return out;
		} )
		.sweep( "wallHeightCm", 0., 1400. );
} };

} // namespace
