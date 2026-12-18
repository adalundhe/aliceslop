#pragma once
// x is measured in centimetres along the plan normal into the liquid.
// Contact angles are internal to the liquid. u=tan(psi/4), where psi
// inclines the interface towards the solid. Positive means a wetting rise.
// Straight-interface solution for z''/(1+z'^2)^1.5 = z / l^2.
#ifdef __METAL_VERSION__
namespace fluid_margin {
using Axis = float2;
using Word = float4;
#define ORRA_BANK_DATA const device Word*
inline float dot2( Axis a, Axis b ) {
	return dot( a, b );
}
#else
#include "Engine/Core/Scene.hpp"
#include "Game/Core/EngineBindings.hpp"
#include <cmath>
#include <algorithm>
namespace orra::physics::fluid_margin {
using Axis = V2;
using Word = V4;
using std::abs;
using std::exp;
using std::max;
using std::min;
using std::sqrt;
#define ORRA_BANK_DATA const Word*
inline float dot2( Axis a, Axis b ) {
	return simd_dot( a, b );
}
#endif
struct Profile {
	float heightCm;
	float slope;
};
inline Profile section( float d, float capillaryCm, float u0 ) {
	if ( !( capillaryCm > 0.f ) || abs( u0 ) < 1.e-7f || d >= 12.f * capillaryCm )
		return { 0, 0 };
	// Solve log(u/u0) = -x/l + 4/(1+u0²) - 4/(1+u²).
	// The tabulated operating interval |psi|<=65 degrees keeps the
	// inverse strictly monotone, including at the contact line.
	const float atWall = 4.f / ( 1.f + u0 * u0 );
	float c = atWall - max( 0.f, d ) / capillaryCm;
	float u = u0 * exp( c - atWall );
	for ( int i = 0; i < 3; ++i ) {
		// Newton in log space, with no log/division by a vanishing u.
		float f = 1.f + u * u;
		float rhs = u0 * exp( c - 4.f / f );
		u += ( rhs - u ) * f * f / ( f * f - 8.f * u * rhs );
	}
	const float v = u * u;
	return { capillaryCm * 4.f * u / ( 1.f + v ), -4.f * u * ( 1.f - v ) / ( 1.f - 6.f * v + v * v ) };
}
inline float lineAverage( float d, float width, float lengthCm, float u0 ) {
	if ( width < .01f * lengthCm )
		return section( d, lengthCm, u0 ).slope;
	float a = max( 0.f, d - .5f * width ), b = d + .5f * width;
	return b > a ? ( section( b, lengthCm, u0 ).heightCm - section( a, lengthCm, u0 ).heightCm ) / ( b - a )
				 : 0.f;
}
struct Shore {
	Axis inward;
	float gapCm;
	float tangentU;
	float extinctionCm;
};
inline Shore nearest( ORRA_BANK_DATA data, Word directory, Axis delta, Axis uv, unsigned nx, unsigned ny,
					  float elevationCm ) {
	Shore q = { {}, 1.e9f, 0, 0 };
	if ( directory.x <= 0.f )
		return q;
	// One compact span per hydraulic cell. Water coordinates are relative
	// to this volume, so the list survives render and physics rebases.
	unsigned j = min( nx - 1, unsigned( uv.x ) ) + nx * min( ny - 1, unsigned( uv.y ) );
	unsigned entry = unsigned( data[unsigned( directory.x ) + ( j >> 2u )][j & 3u] );
	unsigned count = entry & 255u;
	if ( !count )
		return q;
	unsigned first = entry >> 8u;
	float best = 1.e18f;
	for ( unsigned n = 0; n < count; ++n ) {
		unsigned lane = first + n;
		unsigned record = unsigned( directory.z ) +
						  unsigned( data[unsigned( directory.y ) + ( lane >> 2u )][lane & 3u] ) * 4u;
		Word base = data[record], rise = data[record + 1u], z = data[record + 2u], wet = data[record + 3u];
		float tA = ( elevationCm - z.x ) * z.z, tB = ( elevationCm - z.y ) * z.w;
		Axis a = base.xy + min( 1.f, max( 0.f, tA ) ) * rise.xy;
		Axis b = base.zw + min( 1.f, max( 0.f, tB ) ) * rise.zw;
		Axis along = b - a;
		float length2 = dot2( along, along );
		if ( length2 < 1.e-9f )
			continue;
		float f = min( 1.f, max( 0.f, dot2( delta - a, along ) / length2 ) );
		float exposure = tA + f * ( tB - tA );
		if ( exposure < 0.f || exposure > 1.f )
			continue;
		Axis radial = delta - ( a + along * f );
		float d2 = dot2( radial, radial );
		if ( d2 >= best || d2 > wet.y * wet.y )
			continue;
		Axis normal = Axis{ along.y, -along.x } / sqrt( length2 );
		if ( dot2( radial, normal ) < -.002f )
			continue;
		// A closest endpoint uses a radial normal, continuous around
		// an exposed convex corner. Never project down a hidden side.
		float d = sqrt( d2 );
		q = { ( ( f == 0.f || f == 1.f ) && d > .002f ) ? radial / d : normal, d, wet.x, wet.y };
		best = d2;
	}
	return q;
}
inline Axis contact( Shore q, Axis dx, Axis dy, float lengthCm ) {
	if ( q.gapCm > q.extinctionCm || !( lengthCm > 0.f ) )
		return {};
	const float x = dot2( dx, q.inward ), y = dot2( dy, q.inward );
	const float width = sqrt( x * x + y * y );
	if ( q.gapCm > 12.f * lengthCm + .5f * width )
		return {};
	return q.inward * lineAverage( q.gapCm, width, lengthCm, q.tangentU );
}
#undef ORRA_BANK_DATA
} // namespace fluid_margin
