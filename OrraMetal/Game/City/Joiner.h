#pragma once
#ifdef __METAL_VERSION__
#include <metal_stdlib>
#else
#include "Engine/Core/Scene.hpp"
#include "Game/Core/EngineBindings.hpp"
#include <algorithm>
#include <cmath>
#endif

namespace orra::joiner {
#ifdef __METAL_VERSION__
using namespace metal;
using V2 = float2;
#else
using std::abs;
using std::max;
using std::min;
using std::sqrt;
#endif
// The stock scan keeps the same UV. Pack the shape into the spare z of
// authored boards. Every value and corner sign is exactly representable in
// one float. Only a dimension key is flat. Distances interpolate at pixels.
struct Frame {
	float key;
	V2 local;
};
#ifndef __METAL_VERSION__
inline float board( V2 projected, float length, float width ) {
	if ( !( width >= .25f && width <= 255.75f && length >= width && length <= 1023.75f ) )
		return 0;
	const unsigned l = unsigned( length * 4 + .5f ), w = unsigned( width * 4 + .5f );
	return float( ( w << 14 ) | ( l << 2 ) | ( projected.x > 0 ? 1u : 0u ) | ( projected.y > 0 ? 2u : 0u ) );
}
inline float caseEnd( unsigned index, unsigned slat, unsigned seal, bool splice, float age, float spacing,
					  float stain ) {
	const unsigned section =
		slat | ( seal << 3 ) | ( unsigned( splice ) << 5 ) | ( unsigned( age * 127.f + .5f ) << 6 ) |
		( unsigned( ( spacing - 54.f ) / 3.f ) << 13 ) | ( unsigned( stain * 15.f + .5f ) << 15 );
	const unsigned corner = ( index == 1 || index == 2 ? 1u : 0u ) | ( index >= 2 ? 2u : 0u );
	return -float( 5000000 + section * 4 + corner );
}
inline float strake( float tide, float shoulder ) {
	const auto q = []( float x ) { return unsigned( std::clamp( ( x + 128.f ) * 8.f + .5f, 0.f, 2047.f ) ); };
	return -float( 65536u + q( tide ) + ( q( shoulder ) << 11 ) );
}
#endif
inline Frame decode( float chart ) {
	if ( chart == 0.f )
		return { 0, V2{ 0, 0 } };
	const unsigned code = unsigned( abs( chart ) );
	if ( chart < 0.f && chart > -5000000.f ) {
		const unsigned pairCm = code - 65536u;
		return { 64.f, V2{ float( pairCm & 2047u ), float( pairCm >> 11 ) } * .125f - 128.f };
	}
	const unsigned bits = chart < 0.f ? code - 5000000u : code;
	const float address = chart < 0.f ? 5000000.f : 64.f;
	return { address + float( bits >> 2 ), V2{ bits & 1u ? 1.f : -1.f, bits & 2u ? 1.f : -1.f } };
}
inline V2 halfSize( float key ) {
	if ( key >= 5000000.f )
		return V2{ 10.f, 55.f };
	const unsigned d = unsigned( key ) - 64u;
	return V2{ float( d & 4095u ), float( d >> 12 ) } * .125f;
}
inline V2 gap( Frame f ) {
	const V2 d = halfSize( f.key ) * V2{ 1.f - abs( f.local.x ), 1.f - abs( f.local.y ) };
	return f.key >= 5000000.f ? V2{ d.y, d.x } : d; // end grain, edge
}
struct Mark {
	unsigned slat, seal;
	bool splice;
	float age, spacing, stain;
};
inline Mark die( float key ) {
	const unsigned v = unsigned( key ) - 5000000u;
	return { v & 7u,
			 ( v >> 3 ) & 3u,
			 ( ( v >> 5 ) & 1u ) != 0,
			 float( ( v >> 6 ) & 127u ) / 127.f,
			 54.f + 3.f * float( ( v >> 13 ) & 3u ),
			 float( v >> 15 ) / 15.f };
}
inline float stroke( V2 p, V2 start, V2 axis, float halfWidth ) {
	const V2 r = p - start;
	const float across = abs( r.x * axis.y - r.y * axis.x ) - halfWidth;
	const float along = r.x * axis.x + r.y * axis.y;
	const float length = axis.x * axis.x + axis.y * axis.y;
	return max( across, max( -along, along - length ) );
}
// Signed distance to a cut stencil in cm. Mirror its paired strokes around
// the case centre. Match the 5 cm border and the different forked marks.
// No extra sheet of geometry between the eye and the planks.
inline float bar( V2 p, V2 a, V2 b, float width ) {
	const V2 d = b - a;
	const float L = sqrt( d.x * d.x + d.y * d.y );
	return stroke( p, a, d, width * .5f * L ) / L;
}
inline float edgeOfMark( V2 local, Mark m ) {
	V2 p{ abs( 22.f * ( float( m.slat ) - 3.f ) + local.x * 10.f ), local.y * 55.f };
	const float border = bar( V2{ p.x, abs( p.y ) }, V2{ 38, 2 }, V2{ 2, 38 }, 5 );
	const float stem = max( p.x - 3.f, max( -18.f - p.y, p.y - 13.f ) );
	float blade;
	if ( m.seal == 0 )
		blade = max( p.x - 14.f, abs( p.y - 17.f ) - 2.5f );
	else if ( m.seal == 1 )
		blade = bar( p, V2{ 5, 2 }, V2{ 16, 16 }, 5 );
	else
		blade = bar( p, V2{ 5, -7 }, V2{ 16, 6 }, 5 );
	float ink = min( min( stem, border ), blade );
	const float u = 22.f * ( float( m.slat ) - 3.f ) + local.x * 10.f;
	for ( unsigned i = 0; i < 3; ++i ) {
		if ( i > m.seal )
			break;
		const float delta = 6.f * float( i );
		ink = min( ink, bar( V2{ u, p.y }, V2{ 26 + delta, -43 }, V2{ 29 + delta, -30 }, 3.f ) );
	}
	return ink;
}
} // namespace orra::joiner
