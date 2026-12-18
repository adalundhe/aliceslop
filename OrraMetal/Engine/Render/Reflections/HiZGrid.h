#ifndef ORRA_ENGINE_RENDER_HIZ_GRID_H
#define ORRA_ENGINE_RENDER_HIZ_GRID_H

#include <metal_stdlib>

namespace engine {
namespace render {
namespace reflections {
using namespace metal;

// Max reduction groups children by pairs. A final odd row or column belongs
// to the last cell, so using uv * mipSize would shift every interior boundary.
struct HiZGrid {
	float2 cells, extent;
	uint2 last;
};
inline HiZGrid hizGrid( uint2 fullSize, uint level ) {
	const float span = float( 1u << level );
	uint2 dim = max( uint2( 1 ), fullSize >> uint2( level ) );
	return { float2( fullSize ) / span, span / float2( fullSize ), dim - 1u };
}
inline uint2 hizCell( HiZGrid grid, float2 uv ) {
	return min( uint2( max( 0.f, uv * grid.cells ) ), grid.last );
}
inline float2 hizBoundary( HiZGrid grid, uint2 cell, float2 positive ) {
	const float2 edge = ( float2( cell ) + positive ) * grid.extent;
	return select( edge, float2( 1.f ), ( cell == grid.last ) & ( positive > float2( 0.f ) ) );
}

} // namespace reflections
} // namespace render
} // namespace engine
#endif
