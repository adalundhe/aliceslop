#pragma once
// A single finite-segment test in physics-local cm for both Metal and C++.
// A distant source is open to the sky. A drop leaving a lip has already
// reached that lip and only tests the path ahead of it.
#ifndef __METAL_VERSION__
#include "Engine/Core/Scene.hpp"
#include "Game/Core/EngineBindings.hpp"
#include <algorithm>
namespace orra::physics::rain_path {
using Page = const V4*;
using std::clamp;
using std::max;
using std::min;
inline float product( V2 a, V2 b ) {
	return simd_dot( a, b );
}
#else
namespace rain_path {
using V2 = float2;
using V3 = float3;
using V4 = float4;
using Page = const device float4*;
inline float product( V2 a, V2 b ) {
	return dot( a, b );
}
#endif
// Four metre groups of immutable metre cells. A padded cell candidate
// always gets an exact test against the original physical surface.
#ifdef __METAL_VERSION__
constant int side = 64;
constant float pitchCm = 400.f;
#else
inline constexpr int side = 64;
inline constexpr float pitchCm = 400.f;
inline constexpr int stride = 4;
#endif
inline int cell( float x ) {
	return int( clamp( x / pitchCm + float( side / 2 ), 0.f, float( side - 1 ) ) );
}
inline float edge( int index, int step ) {
	return float( index - side / 2 + ( step > 0 ? 1 : 0 ) ) * pitchCm;
}
inline float entry( Page row, V3 a, V3 b, bool fromSky ) {
	V4 meta = row[3];
	V4 bounds = row[0];
	if ( meta.z > 2.5f ) {
		// Closed solid. A horizontal segment touching only a boundary
		// does not enter the occupied interior.
		V3 lo{ bounds.x, bounds.y, meta.x }, hi{ bounds.z, bounds.w, meta.y };
		if ( meta.z > 3.5f ) {
			// The containing cell covers the full hinge arc. Test against
			// the occupied iron at this pose only, including at rest.
			const V3 p = a - row[1].xyz, q = b - row[1].xyz;
			const float s = meta.w, c = row[2].w;
			a = V3{ p.x, c * p.y + s * p.z, c * p.z - s * p.y };
			b = V3{ q.x, c * q.y + s * q.z, c * q.z - s * q.y };
			hi = row[2].xyz;
			lo = -hi;
		}
		float first = 0.f, last = 1.f;
		for ( int i = 0; i < 3; ++i ) {
			const float d = b[i] - a[i];
			if ( d == 0.f ) {
				if ( a[i] <= lo[i] || a[i] >= hi[i] )
					return 1.f;
			} else {
				float t0 = ( lo[i] - a[i] ) / d, t1 = ( hi[i] - a[i] ) / d;
				first = max( first, min( t0, t1 ) );
				last = min( last, max( t0, t1 ) );
				if ( first >= last )
					return 1.f;
			}
		}
		return first;
	}
	const V4 c = row[1], axes = row[2];
	float z0 = a.z - c.z, z1 = b.z - c.z;
	if ( meta.z > .5f ) {
		const V2 d = a.xy - c.xy, e = b.xy - c.xy;
		z0 -= product( V2{ product( d, axes.xy ), product( d, axes.zw ) }, meta.xy );
		z1 -= product( V2{ product( e, axes.xy ), product( e, axes.zw ) }, meta.xy );
	}
	const bool under = z0 < 0.f;
	if ( under ? !fromSky : z1 >= 0.f )
		return 1.f;
	const float t = under ? 0.f : z0 / ( z0 - z1 );
	const V2 p = a.xy + t * ( b.xy - a.xy );
	if ( meta.z > .5f ) {
		const V2 delta = p - c.xy;
		const float u = product( delta, axes.xy ), v = product( delta, axes.zw );
		return u >= 0.f && v >= 0.f && u <= 1.f && v <= 1.f && ( meta.z < 1.5f || u + v <= 1.f ) ? t : 1.f;
	}
	const V2 d = p - V2{ clamp( p.x, bounds.x, bounds.z ), clamp( p.y, bounds.y, bounds.w ) };
	const float d2 = product( d, d );
	return ( d2 == 0.f || d2 < c.w * c.w ) ? t : 1.f;
}
// Thin overhangs and sloped faces can lie between every temporal sample.
// Visit the cells actually traversed, with no fixed time or distance taps.
// A return value of one means the drop reached the receiver.
inline float trace( Page page, V3 a, V3 b, bool fromSky = true ) {
	float first = 1.f;
	const float base = page[0].x;
	if ( fromSky && a.z < base )
		return 0.f;
	if ( b.z < base && a.z >= base )
		first = ( a.z - base ) / ( a.z - b.z );
	const V2 d = b.xy - a.xy;
	const int sx = d.x < 0.f ? -1 : 1, sy = d.y < 0.f ? -1 : 1;
	const int endX = cell( b.x ), endY = cell( b.y );
	int x = cell( a.x ), y = cell( a.y );
	const float low = min( a.z, b.z );
	for ( int i = 0; i < 2 * side; ++i ) {
		const V4 box = page[1 + y * side + x];
		if ( low < box.z ) {
			for ( unsigned j = unsigned( box.x ); j < unsigned( box.y ); ++j ) {
				// Packed link offsets are exact integers below 2^24.
				unsigned at = unsigned( page[j >> 2][j & 3u] );
				first = min( first, entry( page + at, a, b, fromSky ) );
				if ( first == 0.f )
					return 0.f;
			}
		}
		if ( x == endX && y == endY )
			break;
		// Recompute boundary time, avoiding a cumulative tie error
		// when the ray crosses a corner or enters from outside the grid.
		float tx = x == endX ? 2.f : ( edge( x, sx ) - a.x ) / d.x;
		float ty = y == endY ? 2.f : ( edge( y, sy ) - a.y ) / d.y;
		if ( min( tx, ty ) > first )
			break;
		if ( x == endX ) {
			y += sy;
			continue;
		}
		if ( y == endY ) {
			x += sx;
			continue;
		}
		if ( tx <= ty )
			x += sx;
		if ( ty <= tx )
			y += sy;
	}
	return first;
}
} // namespace rain_path
