#pragma once
#ifndef __METAL_VERSION__
#include "Scene.hpp"
#include <cmath>
namespace orra {
using PanelV = V3;
#else
using PanelV = float3;
#endif

// Displacement over a closed 16-gore skirt. There is a sewn row at the
// waist and three simulated rows. Evaluate identical values and first
// derivatives on CPU (attachments, loads) and GPU (position, normal).
struct ClothSurface {
	PanelV cm, dx, dy, dz;
	PanelV carry( PanelV n ) const {
#ifdef __METAL_VERSION__
		return n.x * cross( dy, dz ) + n.y * cross( dz, dx ) + n.z * cross( dx, dy );
#else
		return n.x * simd_cross( dy, dz ) + n.y * simd_cross( dz, dx ) + n.z * simd_cross( dx, dy );
#endif
	}
#ifndef __METAL_VERSION__
	float determinant() const { return simd_dot( simd_cross( dx, dy ), dz ); }
#endif
};
struct ClothArc {
	PanelV p, t;
	ClothArc( PanelV a, PanelV b, PanelV c, PanelV d, float f ) {
		const PanelV left = .5f * ( c - a );
		const PanelV right = .5f * ( d - b );
		const PanelV second = 3.f * ( c - b ) - 2.f * left - right;
		const PanelV third = left + right - 2.f * ( c - b );
		p = b + f * ( left + f * ( second + f * third ) );
		t = left + f * ( 2.f * second + 3.f * f * third );
	}
};
#ifdef __METAL_VERSION__
inline ClothSurface clothSurface( constant V4* offsets, PanelV p )
#else
inline ClothSurface clothSurface( const V4* offsets, PanelV p )
#endif
{
	const PanelV x{ 1, 0, 0 }, y{ 0, 1, 0 }, z{ 0, 0, 1 };
	if ( p.z >= 90.f )
		return { p, x, y, z };
	constexpr float perRad = 2.54647908947f;
	const float r = p.x * p.x + p.y * p.y;
	const float h = ( 90.f - p.z ) * .05f;
#ifdef __METAL_VERSION__
	const float turn = atan2( p.y, p.x ) * perRad + 16.f;
#else
	const float turn = atan2f( p.y, p.x ) * perRad + 16.f;
#endif
	const int i = int( turn ) & 15;
	const float u = turn - float( int( turn ) ), v = h < 3.f ? h : 3.f;
	const auto band = int( v ) < 2 ? int( v ) : 2;
	// Periodic around the waist. Shared slopes on both sides of each
	// ring. Mirror the end samples so the transition to the pinned
	// bodice and to the hanging finish is flat in displacement space.
	const ClothArc top( offsets[( i + 15 ) & 15].xyz, offsets[i].xyz, offsets[( i + 1 ) & 15].xyz,
						offsets[( i + 2 ) & 15].xyz, u );
	const ClothArc mid( offsets[16 + ( ( i + 15 ) & 15 )].xyz, offsets[16 + i].xyz,
						offsets[16 + ( ( i + 1 ) & 15 )].xyz, offsets[16 + ( ( i + 2 ) & 15 )].xyz, u );
	const ClothArc low( offsets[32 + ( ( i + 15 ) & 15 )].xyz, offsets[32 + i].xyz,
						offsets[32 + ( ( i + 1 ) & 15 )].xyz, offsets[32 + ( ( i + 2 ) & 15 )].xyz, u );
	const PanelV pin = { 0, 0, 0 };
	const PanelV a = band == 1 ? pin : top.p, b = band == 0 ? pin : band == 1 ? top.p : mid.p;
	const PanelV c = band == 0 ? top.p : band == 1 ? mid.p : low.p, d = band == 1 ? low.p : mid.p;
	const ClothArc span( a, b, c, d, v - float( band ) );
	const ClothArc around( band == 1 ? pin : top.t,
						   band == 0   ? pin
						   : band == 1 ? top.t
									   : mid.t,
						   band == 0   ? top.t
						   : band == 1 ? mid.t
									   : low.t,
						   band == 1 ? low.t : mid.t, v - float( band ) );
	const PanelV shear = around.p * ( perRad / ( r > .001f ? r : .001f ) );
	return { p + span.p, x - p.y * shear, y + p.x * shear, z - .05f * span.t };
}
#ifndef __METAL_VERSION__
} // namespace orra
#endif
