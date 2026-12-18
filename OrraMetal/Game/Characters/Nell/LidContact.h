#pragma once
#ifdef __METAL_VERSION__
#define LID_FRAME constant
using LidVector = float3;
#else
#include "Game/Runtime/Shared.h"
#include <stdexcept>
#include <cmath>
#define LID_FRAME const
namespace orra {
using LidVector = V3;
#endif
struct LidSupport {
	V4 edge[2][41];
};
struct LidHistory {
	LidSupport now, previous;
};
static_assert( sizeof( LidHistory ) == 2624 );
inline float lidEase( float a, float b, float h ) {
	if ( h <= a )
		return 0.f;
	if ( h >= b )
		return 1.f;
	const float x = ( h - a ) / ( b - a );
	return x * x * ( 3.f - 2.f * x );
}
#ifndef __METAL_VERSION__
// Both endpoints come from the evaluated wet margins. Retain the
// asymmetry of the quiet blink and the local seal of a hard squeeze.
inline LidSupport lidSupport( const LidFrame& f ) {
	LidSupport r{};
	for ( int i = 0; i < 2; ++i ) {
		const auto& upper = f.line[2 * i + 1];
		const auto& lower = f.line[2 * i];
		for ( int j = 0; j < 41; ++j ) {
			auto edge = upper[j];
			if ( !std::isfinite( simd_dot( edge, edge ) ) || edge.x < 4.f || ( j && upper[j - 1].y >= edge.y ) )
				throw std::runtime_error( "Invalid Nell upper rim" );
			float u = ( edge.y - 3.f ) / 1.365f;
			float span = std::pow( std::max( 0.f, 1.f - u * u ), .79f );
			float gap = ( edge.z - lower[j].z ) / std::max( .44f, 1.025f * span );
			edge.w = ( 1.f - lidEase( .04f, .97f, gap ) ) * lidEase( .21f, .81f, span );
			r.edge[i][j] = edge;
		}
	}
	return r;
}
#endif
inline V4 lidRail( LID_FRAME LidSupport& lids, LidVector p ) {
	const int side = p.y < 0.f;
	const float y = side ? -p.y : p.y;
	int a = 0, b = 40;
	while ( b - a > 1 ) {
		int i = ( a + b ) / 2;
		if ( y < lids.edge[side][i].y )
			b = i;
		else
			a = i;
	}
	const auto l = lids.edge[side][a], r = lids.edge[side][b];
	if ( y <= l.y )
		return l;
	if ( y >= r.y )
		return r;
	return l + ( r - l ) * ( ( y - l.y ) / ( r.y - l.y ) );
}
// The lid sculpt includes slip through the preseptal skin. Limit its
// transmission where that skin meets the arch. Both the native 24 Hz
// performance and live gestures provide the same moving upper rail.
// Preserve independent brow motion, including a forceful wince.
inline LidVector orbitSlide( LidVector p, LidVector bind, V4 rim ) {
	const float side = bind.y < 0.f ? -1.f : 1.f;
	float u = ( side * bind.y - 3.f ) / 1.365f;
	if ( u <= -1.f || u >= 1.f )
		return p;
#ifdef __METAL_VERSION__
	float span = pow( 1.f - u * u, .79f );
#else
	float span = std::pow( 1.f - u * u, .79f );
#endif
	float roof = 154.773f + .0145f * side + .114f * u + ( .558f + .007f * side ) * span;
	float height = bind.z - roof;
	if ( height < .20f || height >= 1.47f )
		return p;
	float pull = roof - rim.z;
	if ( pull <= .0f )
		return p;
	// Rest field of nell_blink.fields. Let the plate unfold below the
	// orbital rim, keep a small share of travel under the follicles.
	float field = lidEase( .20f, .72f, height ) * ( 1.f - lidEase( 0.f, 1.47f, height ) );
	field *= lidEase( 0.f, .42f, span ) * lidEase( 5.1f, 6.7f, bind.x );
	float turn = lidEase( 0.f, .18f, pull );
	float arc = ( .772f + .007f * side ) * span;
	float t = pull / arc;
	t = t < 1.f ? t : 1.f;
	float advance = span * t * ( .128f + .352f * ( 1.f - t ) );
	p.x -= .90f * turn * field * advance;
	p.z += .90f * turn * field * arc * t;
	return p;
}
// The anterior lamella unfolds over a curved plate as the lash line
// falls. Leave its attachment, rim, lashes, conjunctiva, brow and tear
// duct intact. Distances in cm are fitted to this head in the rest take.
inline LidVector supportLid( LidVector p, LidVector bind, LID_FRAME LidSupport& lids ) {
	if ( bind.x < 6.7f || bind.z < 154.36f || bind.z > 156.74f || bind.y < -4.52f || bind.y > 4.52f )
		return p;
	if ( bind.z > 155.25f && lids.edge[0][0].x > 0.f )
		p = orbitSlide( p, bind, lidRail( lids, bind ) );
	const auto rim = lidRail( lids, p );
	const float h = p.z - rim.z;
	if ( h <= 0.f || h >= 1.28f || rim.w <= 0.f )
		return p;
	const float skin = lidEase( -.39f, -.16f, p.x - rim.x );
	const float slide = lidEase( 0.f, .17f, h ) * ( 1.f - lidEase( .665f, 1.28f, h ) );
	const float surface = rim.x + .046f + h * ( .521f - .363f * h );
	p.x += ( surface - p.x ) * rim.w * slide * skin;
	return p;
}
#undef LID_FRAME
#ifndef __METAL_VERSION__
} // namespace orra
#endif
