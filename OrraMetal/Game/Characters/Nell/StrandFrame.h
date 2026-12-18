#pragma once
#ifndef __METAL_VERSION__
#include "Engine/Core/Scene.hpp"
#include "Game/Core/EngineBindings.hpp"
namespace orra {
using GuideVector = V3;
#else
using GuideVector = float3;
#endif

// Keep ND01 station and quarter in the low 19 bits, including an exact
// zero pin. Only a child on a pin-to-free edge carries the original
// span in 1/128 cm and its orientation. No animated state lives here.
inline unsigned guideStation( unsigned key ) { return key & 0x7ffffu; }
inline unsigned guideExtent( unsigned key ) { return ( key >> 19 ) & 4095u; }
inline bool guideToPin( unsigned key ) { return ( key >> 31 ) != 0; }
struct GuideTransfer {
	float weight, slope;
};
inline float guideEase( float t ) { return t * t * ( 3.f - 2.f * t ); }
inline GuideTransfer guideTransfer( unsigned key ) {
	if ( !guideExtent( key ) )
		return { key ? 1.f : 0.f, 0.f };
	const float t = .25f * float( key & 3u );
	const float rate = ( guideToPin( key ) ? -128.f : 128.f ) / float( guideExtent( key ) );
	return { guideEase( guideToPin( key ) ? 1.f - t : t ), 6.f * t * ( 1.f - t ) * rate };
}

// A rotation about the material tangent's shortest swing and its affine
// translation. Never pack head pose, wind, or a second motion clock here.
struct StrandFrame {
	V4 swing, offset;
#ifndef __METAL_VERSION__
	static StrandFrame identity() { return { { 0, 0, 0, 1 }, {} }; }
#endif
};
#ifndef __METAL_VERSION__
inline GuideVector rotateGuide( V4 q, GuideVector v ) {
	auto twice = 2.f * simd_cross( q.xyz, v );
	return v + q.w * twice + simd_cross( q.xyz, twice );
}
inline GuideVector followGuide( const StrandFrame* frames, unsigned key, V3 bind, V3& tangent )
#else
inline GuideVector rotateGuide( V4 q, GuideVector v ) {
	auto twice = 2.f * cross( q.xyz, v );
	return v + q.w * twice + cross( q.xyz, twice );
}
inline GuideVector followGuide( const device StrandFrame* frames, unsigned key, float3 bind,
								thread float3& tangent )
#endif
{
	const unsigned span = guideExtent( key );
	key = guideStation( key );
	if ( !key )
		return bind;
	const unsigned i = ( key >> 2 ) - 1;
	const StrandFrame a = frames[i];
	// Identity is common in the pinned sections of an arch.
	const GuideVector p = rotateGuide( a.swing, bind ) + a.offset.xyz;
	const GuideVector t = rotateGuide( a.swing, tangent );
	if ( ( key & 3u ) == 0u ) {
		tangent = t;
		return p;
	}
	// Subdivided followers already have their own Catmull positions.
	// Interpolate the two displaced positions, never the original knots.
	const StrandFrame b = frames[i + 1];
	const float f = .25f * float( key & 3u );
	tangent = t + f * ( rotateGuide( b.swing, tangent ) - t );
	const GuideVector delta = rotateGuide( b.swing, bind ) + b.offset.xyz - p;
	// Only a new splice carries a measured parameter speed. The two
	// adjacent frame transforms act on the same point along the fibre.
	if ( span )
		tangent += ( 128.f / float( span ) ) * delta;
	return p + f * delta;
}
#ifndef __METAL_VERSION__
static_assert( sizeof( StrandFrame ) == 32 );
} // namespace orra
#endif
