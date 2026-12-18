#pragma once
#ifndef __METAL_VERSION__
#include "Game/Characters/Nell/HairMotion.hpp"
namespace orra {
#endif
// Supply arc in centimetres since the follicle. The optional local zone
// weight and its derivative along the same shaft are 1 and 0 by default.
// Compute this after the other deformations in skull bind coordinates.
// Signed position and its along-fibre derivative, in the same frame as
// the measured ORR2 head and the current posed NH01 finger chain.
inline float templeReciprocal( float d2 ) {
#ifndef __METAL_VERSION__
	return 1.f / std::sqrt( d2 );
#else
	return rsqrt( d2 );
#endif
}
inline LockVec contourWeight( float u, float speed ) {
	const float t = hairClamp( u );
	return LockVec{ t * t * ( 3.f - 2.f * t ), 6.f * t * ( 1.f - t ) * speed, 0.f };
}

// The hard limits of the temple and brow were sampled from the current
// ORR2 skin surface in half-centimetre slices. Bridge the orbital hollow
// gently so a free hair slides over a moving lid instead of falling inside.
#ifndef __METAL_VERSION__
inline void faceSurface( V3& p, V3& tangent, float arc, float zone, float zoneRate )
#else
inline void faceSurface( thread float3& p, thread float3& tangent, float arc, float zone, float zoneRate )
#endif
{
	if ( p.z <= 145.f || p.z >= 162.f || p.x <= 1.f || arc <= 0.f )
		return;
	const LockVec radial{ p.x - 1.f, p.y, 0 };
	const float r2 = hairDot( radial, radial );
	if ( r2 >= 8.62f * 8.62f || r2 <= 1.f )
		return;
	const float inv = templeReciprocal( r2 );
	const LockVec n = radial * inv;
	const float rate = hairDot( n, tangent );
	const LockVec dn = ( LockVec{ tangent.x, tangent.y, 0 } - n * rate ) * inv;
	const auto f = contourWeight( ( n.x - .33f ) * 1.78f, dn.x * 1.78f );
	const auto jaw = contourWeight( ( p.z - 145.f ) / 7.5f, tangent.z / 7.5f );
	const auto brow = contourWeight( ( p.z - 154.f ) * .46f, tangent.z * .46f ) -
					  contourWeight( ( p.z - 156.85f ) * .57f, tangent.z * .57f );
	const auto roof = contourWeight( ( p.z - 157.3f ) * .32f, tangent.z * .32f );
	const float width = 1.15f + .52f * brow.x - .6f * roof.x;
	const float radius = 6.75f + f.x * width - 3.36f * ( 1.f - jaw.x ) - .15f * roof.x;
	const float velocity = width * f.y + f.x * ( .52f * brow.y - .6f * roof.y ) + 3.36f * jaw.y - .15f * roof.y;
	const float h = radius - r2 * inv;
	if ( h <= -.13f )
		return;
	const float k = hairClamp( ( h + .13f ) / .26f );
	const float pressure = k * ( h + .13f * ( 1.f - k ) );
	const auto root = contourWeight( arc / 1.65f, 1.f / 1.65f );
	const auto rim = contourWeight( ( p.x - 1.f ) / 1.7f, tangent.x / 1.7f );
	const auto edge = contourWeight( ( p.z - 145.f ) / 1.95f, tangent.z / 1.95f ) -
					  contourWeight( ( p.z - 159.7f ) / 2.3f, tangent.z / 2.3f );
	const float span = root.x * rim.x;
	const float weight = zone * edge.x;
	const float share = span * weight;
	const float ds =
		weight * ( root.y * rim.x + root.x * rim.y ) + span * ( zoneRate * edge.x + zone * edge.y );
	p += share * pressure * n;
	tangent += share * pressure * dn + ( ds * pressure + share * k * ( velocity - rate ) ) * n;
}

#ifndef __METAL_VERSION__
inline void faceSurface( V3& p, V3& tangent, float arc )
#else
inline void faceSurface( thread float3& p, thread float3& tangent, float arc )
#endif
{
	faceSurface( p, tangent, arc, 1.f, 0.f );
}
#ifndef __METAL_VERSION__
} // namespace orra
#endif
