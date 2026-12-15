#pragma once
#ifndef __METAL_VERSION__
#include "Scene.hpp"
namespace orra {
using GuideVector = V3;
#else
using GuideVector = float3;
#endif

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
	return p + f * ( rotateGuide( b.swing, bind ) + b.offset.xyz - p );
}
#ifndef __METAL_VERSION__
static_assert( sizeof( StrandFrame ) == 32 );
} // namespace orra
#endif
