#pragma once
#include "Types.hpp"
#include "StaticTile.hpp"
#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <vector>

namespace orra::physics {
// A roof is a one-sided screen. Occupancy below it rejects births.
// Later motion must cross its upper face, so wind may carry precipitation
// under the edge of an open awning. Closed walls belong to rigid geometry.
class Shelter {
	struct Screen {
		V3 centre{};
		V2 u{}, v{}, rise{}, low{}, high{};
		float radius = 0;
		bool pitched = false, triangle = false;
		float gap( V3 p ) const {
			if ( !pitched )
				return p.z - centre.z;
			const V3 d = p - centre;
			return d.z - simd_dot( V2{ simd_dot( d.xy, u ), simd_dot( d.xy, v ) }, rise );
		}
		bool inside( V2 p ) const {
			if ( !pitched ) {
				const float d = simd_length_squared( p - simd_clamp( p, low, high ) );
				return d == 0 || d < radius * radius;
			}
			const auto d = p - centre.xy;
			const V2 st{ simd_dot( d, u ), simd_dot( d, v ) };
			return simd_all( st >= 0.f ) && simd_all( st <= 1.f ) && ( !triangle || st.x + st.y <= 1.f );
		}
	};
	// Two compact passes on a streaming event. A query only touches the
	// overlapped columns. Oversized panels also cover the outermost bins.
	static constexpr unsigned side = 96, cells = side * side;
	static constexpr float pitchCm = StaticTile::centimetres;
	std::vector<Screen> panels;
	std::array<unsigned, cells + 1> starts{};
	std::vector<unsigned> links;
	float floorCm = -1.e20f;
	static unsigned bin( float x ) {
		return unsigned( std::clamp( x / pitchCm + side * .5f, 0.f, float( side - 1 ) ) );
	}
	template <class F> static bool any( V2 low, V2 high, F test ) {
		const unsigned x0 = bin( low.x ), x1 = bin( high.x ), y0 = bin( low.y ), y1 = bin( high.y );
		for ( unsigned y = y0; y <= y1; ++y )
			for ( unsigned x = x0; x <= x1; ++x )
				if ( test( y * side + x ) )
					return true;
		return false;
	}

public:
	template <class Site> void load( const Site& site, V3 origin ) {
		floorCm = Site::shelterFloorCm - origin.z;
		panels.clear();
		starts.fill( 0 );
		auto add = [&]( const Screen& p ) {
			if ( !std::isfinite( simd_length_squared( p.low ) + simd_length_squared( p.high ) ) ||
				 simd_any( p.low > p.high ) || !( p.radius >= 0 ) )
				throw std::invalid_argument( "Invalid weather screen" );
			panels.push_back( p );
		};
		site.forEachShelter(
			[&]( V2 low, V2 high, float z, float radius ) {
				Screen p;
				p.low = low - origin.xy;
				p.high = high - origin.xy;
				p.centre.z = z - origin.z;
				p.radius = radius;
				add( p );
			},
			[&]( V3 at, V2 u, V2 v, V2 rise, bool tri ) {
				const double det = double( u.x ) * v.y - double( u.y ) * v.x;
				if ( !( std::abs( det ) > 1.e-20 ) )
					throw std::invalid_argument( "Degenerate roof projection" );
				const V2 a{ float( v.y / det ), float( -v.x / det ) },
					b{ float( -u.y / det ), float( u.x / det ) };
				Screen p;
				p.centre = at - origin;
				p.u = u;
				p.v = v;
				p.rise = rise;
				p.triangle = tri;
				p.pitched = true;
				p.low = p.centre.xy + simd_min( a, V2{} ) + simd_min( b, V2{} );
				p.high = p.centre.xy + simd_max( a, V2{} ) + simd_max( b, V2{} );
				add( p );
			} );
		auto each = [&]( auto put ) {
			for ( unsigned i = 0; i < panels.size(); ++i ) {
				auto& p = panels[i];
				// Pad only the bin selection, never the exact footprint.
				const float pad = p.radius + .05f;
				any( p.low - pad, p.high + pad, [&]( unsigned cell ) {
					put( cell, i );
					return false;
				} );
			}
		};
		each( [&]( unsigned c, unsigned ) { ++starts[c + 1]; } );
		for ( unsigned c = 1; c <= cells; ++c )
			starts[c] += starts[c - 1];
		links.resize( starts[cells] );
		auto cursor = starts;
		each( [&]( unsigned c, unsigned i ) { links[cursor[c]++] = i; } );
	}
	bool blocked( V3 p ) const {
		if ( p.z < floorCm )
			return true;
		const unsigned c = bin( p.y ) * side + bin( p.x );
		for ( unsigned j = starts[c]; j < starts[c + 1]; ++j ) {
			const auto& s = panels[links[j]];
			if ( s.gap( p ) < 0.f && s.inside( p.xy ) )
				return true;
		}
		return false;
	}
	bool crosses( V3 a, V3 b ) const {
		if ( a.z >= floorCm && b.z < floorCm )
			return true;
		return any( simd_min( a.xy, b.xy ), simd_max( a.xy, b.xy ), [&]( unsigned c ) {
			for ( unsigned j = starts[c]; j < starts[c + 1]; ++j ) {
				const auto& s = panels[links[j]];
				const float z1 = s.gap( b );
				if ( z1 >= 0.f )
					continue;
				const float z0 = s.gap( a );
				if ( z0 >= 0.f && s.inside( a.xy + ( b.xy - a.xy ) * ( z0 / ( z0 - z1 ) ) ) )
					return true;
			}
			return false;
		} );
	}
	size_t size() const { return panels.size(); }
	float base() const { return floorCm; }
	void forEach( const auto& visit ) const {
		for ( const auto& p : panels )
			visit( p );
	}
};
} // namespace orra::physics
