// World: where in a cell something may grow, by the numbers the placement kernels and the CPU share.

#include "Studio/Bench/Bind.hpp"
#include "Engine/World/Placement/ProceduralPlacement.h"

#include <cstdio>
#include <string>

using namespace engine::world::placement;
using orra::bench::Picture;

namespace {

// One sub-cell of one world cell of one layer.
struct Cell {
	int32_t cellX = 3, cellY = -2;
	uint32_t subX = 5, subY = 7;
	uint32_t layerId = 0, worldSeed = 0xCAFEBABEu, gridRes = 32;
	float cellSizeCm = 1600.f, jitterAmount = .4f;
};

struct Scattered {
	// A candidate grows where the layer's density is above its threshold, and stands this far from its sub-cell's middle.
	float threshold01 = 0.f;
	simd_float2 jitterCm{};
	// The id an instance keeps wherever it is seen from, in hexadecimal.
	std::string stableId;
	// The same for every sub-cell of the cell: its threshold, and its jitter as red and green about mid grey.
	Picture thresholds, jitter;
};

const orra::bench::Bound noise{ []( orra::bench::Bindings& bind ) {
	bind.at( "OrraMetal/Engine/World/Placement/ProceduralPlacement.hpp", "Blue-noise thinning threshold and stratified jitter by sub-cell",
			 "Blue noise" )
		.also( "OrraMetal/Engine/World/Placement/ProceduralPlacement.h" )
		.input<Cell>()
		.limit( "cellX", -100000, 100000 )
		.limit( "cellY", -100000, 100000 )
		.limit( "subX", 0, 255 )
		.limit( "subY", 0, 255 )
		.limit( "layerId", 0, 15 )
		.limit( "gridRes", 4, 256 )
		.limit( "cellSizeCm", 100., 100000. )
		.limit( "jitterAmount", 0., 1. )
		.answer( []( const Cell& in ) {
			const float texelSizeCm = in.cellSizeCm / float( in.gridRes );
			Scattered out;
			out.threshold01 = placementBlueNoiseThreshold( in.cellX, in.cellY, in.subX, in.subY, in.layerId, in.worldSeed );
			float jitterEast = 0.f, jitterNorth = 0.f;
			placementStratifiedJitterCm( in.cellX, in.cellY, in.subX, in.subY, in.layerId, in.worldSeed, texelSizeCm, in.jitterAmount,
										 jitterEast, jitterNorth );
			out.jitterCm = { jitterEast, jitterNorth };
			char id[17]{};
			std::snprintf( id, sizeof( id ), "%016llx",
						   static_cast<unsigned long long>( placementCellHash( in.cellX, in.cellY, in.subX, in.subY, in.layerId, in.worldSeed ) ) );
			out.stableId = id;
			const PlacementCellNoiseSeeds seeds = makePlacementCellNoiseSeeds( in.cellX, in.cellY, in.layerId, in.worldSeed );
			out.thresholds.width = out.thresholds.height = out.jitter.width = out.jitter.height = in.gridRes;
			out.thresholds.ready = out.jitter.ready = true;
			for ( uint32_t y = 0; y < in.gridRes; ++y )
				for ( uint32_t x = 0; x < in.gridRes; ++x ) {
					const float threshold = placementBlueNoiseThresholdFast( x, y, seeds );
					float east = 0.f, north = 0.f;
					placementStratifiedJitterCmFast( x, y, seeds, texelSizeCm, in.jitterAmount, east, north );
					out.thresholds.pixels.push_back( simd_float4{ threshold, threshold, threshold, 1.f } );
					out.jitter.pixels.push_back( simd_float4{ .5f + .5f * east / texelSizeCm, .5f + .5f * north / texelSizeCm, .5f, 1.f } );
				}
			return out;
		} )
		.sweep( "subX", 0, 31 );
} };

} // namespace
