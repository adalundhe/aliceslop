// World: ground texture that is only partly in memory, and how it is laid on a slope.

#include "Studio/Bench/Bind.hpp"
#include "Engine/World/Terrain/Volumetric/TerrainSvtAndErosion.hpp"

#include <cmath>

using namespace engine::world::terrain::volumetric;
using orra::bench::Picture;

namespace {

using Svt = TerrainSvtAndErosionConfig;

// --- The page cache ----------------------------------------------------------------------------------

// The pages a view asks for each frame: a square of them about a place in the virtual texture.
struct View {
	float viewPageX = 100.f, viewPageY = 100.f;
	uint32_t windowPages = 9, mip = 0;
};
struct Paged {
	SvtPageCache cache;
	uint64_t frameIndex = 0;
};
// What the cache said to the last page asked for in a frame.
struct Asked {
	bool lastHit = false, lastEvicted = false;
	uint32_t lastPhysX = 0, lastPhysY = 0;
};
struct Resident {
	uint64_t hits = 0, misses = 0, evictions = 0;
	uint32_t residentTileCount = 0, capacityTiles = 0;
	bool viewCenterResident = false;
	SvtMemoryBudget budget{};
};

// --- On a slope --------------------------------------------------------------------------------------

struct Slope {
	float slopeDeg = 45.f, wetness01 = 0.f;
	uint32_t biomeId = 0;
	simd_float3 worldPosCm{ 100.f, 100.f, 0.f };
	float worldFootprintCm = 0.f;
	// One page that is in memory, besides the coarsest, which always is.
	uint32_t residentPageX = 256, residentPageY = 256, residentMip = 0;
};
// A TerrainSvtSampleOutput, by what its parts are.
struct Laid {
	simd_float3 albedoRgb{};
	float roughness = 0.f;
	simd_float3 triplanarWeights{};
	float triplanarStretch = 0.f, naivePlanarStretch = 0.f;
	simd_float2 atlasUv{};
	bool pageHit = false;
	// Sixteen metres of ground across, from level at the top to a wall at the bottom.
	Picture bySlope;
};

[[nodiscard]] TerrainSvtSampleInput sampleOf( simd_float3 worldPosCm, float slopeDeg, uint32_t biomeId, float wetness01 ) {
	const float slope = slopeDeg * kSvtDegToRad;
	return { simd_make_float4( worldPosCm, float( biomeId ) ), { std::sin( slope ), 0.f, std::cos( slope ), wetness01 } };
}

const orra::bench::Bound volumetric{ []( orra::bench::Bindings& bind ) {
	const char* header = "OrraMetal/Engine/World/Terrain/Volumetric/TerrainSvtAndErosion.hpp";

	bind.at( header, "Sparse virtual texture page cache under a moving view" )
		.config<Svt>()
		.input<View>()
		.limit( "viewPageX", 0., 511. )
		.limit( "viewPageY", 0., 511. )
		.limit( "windowPages", 1, 32 )
		.limit( "mip", 0, 11 )
		.make( []( const Svt& config ) { return Paged{ SvtPageCache( config ), 0 }; } )
		.step( []( Paged& paged, const View& in ) {
			++paged.frameIndex;
			const int32_t half = int32_t( in.windowPages / 2u ), centerX = int32_t( in.viewPageX ), centerY = int32_t( in.viewPageY );
			SvtCacheLookupResult last{};
			for ( int32_t y = 0; y < int32_t( in.windowPages ); ++y )
				for ( int32_t x = 0; x < int32_t( in.windowPages ); ++x )
					last = paged.cache.requestPage( uint32_t( std::max( 0, centerX + x - half ) ),
													uint32_t( std::max( 0, centerY + y - half ) ), in.mip, paged.frameIndex );
			return Asked{ last.hit, last.evicted, last.physX, last.physY };
		} )
		.answer( []( const Paged& paged, const View& in ) {
			Resident out;
			out.hits = paged.cache.hits();
			out.misses = paged.cache.misses();
			out.evictions = paged.cache.evictions();
			out.residentTileCount = paged.cache.residentTileCount();
			out.capacityTiles = paged.cache.capacityTiles();
			out.viewCenterResident = paged.cache.isResident( uint32_t( in.viewPageX ), uint32_t( in.viewPageY ), in.mip );
			out.budget = paged.cache.computeMemoryBudget();
			return out;
		} )
		// The view pans six pages a second, and after six seconds it takes in more pages than the cache holds.
		.over( "viewPageX", { { 0., 100. }, { 10., 160. } } )
		.over( "windowPages", { { 0., 9. }, { 6., 9. }, { 6., 13. } } )
		.during( 10., 30. );

	bind.at( header, "Slope-adaptive triplanar blend against planar texture stretch", "Triplanar" )
		.config<Svt>()
		.input<Slope>()
		.limit( "slopeDeg", 0., 90. )
		.limit( "biomeId", 0, 7 )
		.limit( "worldPosCm", -102400., 102400. )
		.limit( "worldFootprintCm", 0., 10000. )
		.limit( "residentPageX", 0, 511 )
		.limit( "residentPageY", 0, 511 )
		.limit( "residentMip", 0, 11 )
		.answer( []( const Slope& in, const Svt& config ) {
			SvtPageCache cache( config );
			cache.requestPage( 0, 0, config.svtMipLevels - 1u, 1 );
			cache.requestPage( in.residentPageX, in.residentPageY, in.residentMip, 1 );
			const TerrainSvtParams params = cache.makeSvtParams();
			const uint16_t* table = cache.pageTable().data();
			const TerrainSvtSampleOutput told =
				evalTerrainSvtTriplanar( sampleOf( in.worldPosCm, in.slopeDeg, in.biomeId, in.wetness01 ), params, table, in.worldFootprintCm );
			Laid out;
			out.albedoRgb = told.albedoAndRoughness.xyz;
			out.roughness = told.albedoAndRoughness.w;
			out.triplanarWeights = told.triplanarWeights.xyz;
			out.triplanarStretch = told.triplanarWeights.w;
			out.naivePlanarStretch = told.svtUvAndStats.z;
			out.atlasUv = told.svtUvAndStats.xy;
			out.pageHit = told.svtUvAndStats.w != 0.f;
			constexpr uint32_t wide = 64, high = 48;
			out.bySlope.width = wide;
			out.bySlope.height = high;
			for ( uint32_t y = 0; y < high; ++y )
				for ( uint32_t x = 0; x < wide; ++x ) {
					// Down a slope the ground is as far along it as it is down the picture.
					const float along = 25.f * float( y ), slope = 90.f * ( float( y ) + .5f ) / float( high ) * kSvtDegToRad;
					const simd_float3 at = in.worldPosCm + simd_float3{ along * std::cos( slope ), 25.f * float( x ), along * std::sin( slope ) };
					const TerrainSvtSampleOutput each = evalTerrainSvtTriplanar(
						sampleOf( at, 90.f * ( float( y ) + .5f ) / float( high ), in.biomeId, in.wetness01 ), params, table, in.worldFootprintCm );
					out.bySlope.pixels.push_back( simd_make_float4( each.albedoAndRoughness.xyz, 1.f ) );
				}
			return out;
		} )
		.sweep( "slopeDeg", 0., 89. );
} };

} // namespace
