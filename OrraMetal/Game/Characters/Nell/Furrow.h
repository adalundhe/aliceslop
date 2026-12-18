#pragma once
#ifndef __METAL_VERSION__
#include "Game/Runtime/Shared.h"
#include <cmath>
#include <stdexcept>
#include <vector>
namespace orra {
#endif
namespace furrow {
#ifdef __METAL_VERSION__
using Vector = float3;
inline float size2( Vector p ) {
	return dot( p, p );
}
inline Vector area( Vector a, Vector b ) {
	return cross( a, b );
}
inline float root( float x ) {
	return sqrt( x );
}
#else
using Vector = V3;
inline float size2( Vector p ) {
	return simd_length_squared( p );
}
inline Vector area( Vector a, Vector b ) {
	return simd_cross( a, b );
}
inline float root( float x ) {
	return std::sqrt( x );
}
#endif
// Four registered samples. The first pair spans the depression, the
// second follows the crease. Both are on the same physical sheet.
// Signed limit includes the local depth and orientation confidence.
struct Gauge {
	unsigned site, across0, across1, along0, along1;
	float inverseCm, limitCm, gain;
};
static_assert( sizeof( Gauge ) == 32 );
// Separation of the two flanks measured perpendicular to the ridge.
// A rotation, pure tangential shear or stretch along a furrow cannot
// trigger compression merely by changing the area of the patch.
inline Vector shift( Gauge g, Vector across, Vector along ) {
	Vector a = area( across, along );
	const float t2 = size2( along ), a2 = size2( a );
	if ( t2 <= 1.e-12f || a2 <= 1.e-16f )
		return Vector{};
	const float ratio = root( a2 / t2 ) * g.inverseCm;
	const float excess = ( 1.f - ratio ) * g.gain;
	return a * ( g.limitCm * excess / ( root( 1.f + excess * excess ) * root( a2 ) ) );
}
#ifndef __METAL_VERSION__
struct Field {
	size_t first = 0;
	unsigned roots = 0;
	std::vector<Gauge> rows;
	void validate( const Mesh& m ) const {
		if ( !roots || rows.size() < roots || !first )
			throw std::invalid_argument( "Missing dynamic relief" );
		unsigned last = 0;
		auto pad = [&]( unsigned i ) {
			const auto& v = m.vertices.at( i );
			if ( v.uv.w != 4.f || v.p.w != 13.f || v.uv.z < 0.f )
				throw std::invalid_argument( "Furrow leaves fitted lip" );
			return v.p.xyz;
		};
		for ( auto g : rows ) {
			if ( g.site <= last || g.site < first ||
				 !( g.gain > 0.f && g.gain <= 20.f && std::abs( g.limitCm ) <= .005f &&
					std::isfinite( g.inverseCm ) ) )
				throw std::invalid_argument( "Invalid dynamic lip binding" );
			last = g.site;
			auto p = pad( g.site );
			auto u = pad( g.across1 ) - pad( g.across0 ), v = pad( g.along1 ) - pad( g.along0 );
			for ( auto k : { g.across0, g.across1, g.along0, g.along1 } )
				if ( !( size2( pad( k ) - p ) < .04f ) )
					throw std::invalid_argument( "Distant furrow support" );
			const auto n = area( u, v );
			if ( !( size2( v ) > .0004f && size2( n ) > .35f * size2( v ) * size2( u ) &&
					std::abs( root( size2( n ) / size2( v ) ) * g.inverseCm - 1.f ) < .00001f ) )
				throw std::invalid_argument( "Stale furrow measurement" );
		}
	}
};
#endif
} // namespace furrow
#ifndef __METAL_VERSION__
} // namespace orra
#endif
