#pragma once
// Per-reach gravity directory (absolute float4 offsets). Independent
// of the short packets, identity, pixel derivatives and cover topology.
// All packet vectors are authored in the moving water frame.
#ifdef __METAL_VERSION__
namespace fluid_gravity {
using Page = const device float4*;
using Quad = float4;
using Axis = float2;
#else
#include "Game/Physics/FluidFilter.h"
namespace orra::physics::fluid_gravity {
using Page = const V4*;
using Quad = V4;
using Axis = V2;
using std::max;
using std::min;
#endif

struct Sample {
	float heightCm;
	Axis slope;
	float variance, missing, heightVarianceCm2;
};
struct Mask {
	float scale;
	Axis derivative;
};
struct GridPoint {
	unsigned a, b, stride;
	Axis s, rate;
};
inline GridPoint at( Quad cells, Axis deltaCm ) {
	const Axis maxUV = cells.zw;
	const Axis p = deltaCm * cells.xy;
	const Axis uv{ min( max( p.x, 0.f ), maxUV.x ), min( max( p.y, 0.f ), maxUV.y ) };
	const unsigned width = unsigned( cells.z ) + 1u;
	const unsigned x = min( unsigned( uv.x ), width - 2u ),
				   y = min( unsigned( uv.y ), unsigned( cells.w ) - 1u );
	const Axis t = uv - Axis{ float( x ), float( y ) };
	return { y * width + x, ( y + 1u ) * width + x, ( width * ( unsigned( cells.w ) + 1u ) + 3u ) / 4u,
			 t * t * ( 3.f - 2.f * t ), 6.f * t * ( 1.f - t ) * cells.xy };
}
inline float readNode( Page page, unsigned offset, unsigned n ) {
	return page[offset + ( n >> 2u )][n & 3u];
}
inline Quad corners( Page page, unsigned offset, GridPoint grid ) {
	return Quad{ readNode( page, offset, grid.a ), readNode( page, offset, grid.a + 1u ),
				 readNode( page, offset, grid.b ), readNode( page, offset, grid.b + 1u ) };
}
inline Mask maskAt( Quad data, unsigned j, GridPoint g ) {
	const unsigned shift = ( j & 3u ) * 6u;
	// Bilinear in normalized C1 weights on the *amplitude*.
	// Both orthogonal derivatives vanish at closed edge nodes.
	const float a = float( ( unsigned( data.x ) >> shift ) & 63u ) * ( 1.f / 63.f );
	const float b = float( ( unsigned( data.y ) >> shift ) & 63u ) * ( 1.f / 63.f );
	const float c = float( ( unsigned( data.z ) >> shift ) & 63u ) * ( 1.f / 63.f );
	const float d = float( ( unsigned( data.w ) >> shift ) & 63u ) * ( 1.f / 63.f );
	const float top = a + g.s.x * ( b - a ), bottom = c + g.s.x * ( d - c );
	const Axis grad{ ( b - a ) + g.s.y * ( ( d - c ) - ( b - a ) ), bottom - top };
	return { top + g.s.y * ( bottom - top ), grad * g.rate };
}
// geometry=true evaluates the tessellated height and its consistent
// derivatives. Otherwise dx,dy are the pixel's XY edges, in cm.
// Zero edges give the unfiltered physical signal available at that time.
inline Sample sampleAt( Page page, Quad info, Axis deltaCm, GridPoint grid, Axis dx, Axis dy, bool geometry ) {
	Sample result{};
	const unsigned count = unsigned( info.y );
	if ( !count )
		return result;
	const unsigned first = unsigned( info.x ), base = unsigned( info.z );
	const float trace = fluid_filter::project( dx, dx ) + fluid_filter::project( dy, dy );
	Quad data{};
	for ( unsigned j = 0; j < count; ++j ) {
		if ( !( j & 3u ) )
			data = corners( page, base + ( j >> 2u ) * grid.stride, grid );
		const Mask mask = maskAt( data, j, grid );
		if ( mask.scale <= 0.f )
			continue;
		const Quad wave = page[first + 2u * j], optics = page[first + 2u * j + 1u];
		const float k2 = fluid_filter::project( wave.xy, wave.xy );
		const float signal = .5f * wave.w * wave.w;
		// The normalized quadrature has zero covariance with its
		// derivative. The cover envelope adds its own resolved term.
		const float height = signal * mask.scale * mask.scale;
		const float power = height * k2 + signal * fluid_filter::project( mask.derivative, mask.derivative );
		const float spatial =
			geometry ? optics.z
					 : fluid_filter::packetGain( fluid_filter::packetSpread( wave.xy, dx, dy, trace ) );
		const float gain = spatial * optics.w;
		result.variance += power;
		result.missing += power * max( 0.f, 1.f - gain * gain );
		result.heightVarianceCm2 += height;
		if ( gain <= 0.f )
			continue;
		const auto packet = fluid_filter::packet( wave.xy, wave.z, optics.xy, deltaCm );
		const float amplitude = wave.w * gain;
		result.heightCm += amplitude * mask.scale * packet.value;
		result.slope += amplitude * ( mask.scale * packet.slope + mask.derivative * packet.value );
	}
	return result;
}
inline Sample sample( Page page, Quad info, Axis deltaCm, Quad cells, Axis dx, Axis dy, bool geometry ) {
	if ( info.y <= 0.f )
		return {};
	return sampleAt( page, info, deltaCm, at( cells, deltaCm ), dx, dy, geometry );
}
} // namespace fluid_gravity
