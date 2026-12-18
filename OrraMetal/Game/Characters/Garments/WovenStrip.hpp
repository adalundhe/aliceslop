#pragma once
#include "Game/Characters/Garments/Couching.hpp"
#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <map>

namespace orra::tailoring {
// Rest coordinates on an open quad strip. Preserve the cut's ordering
// across a fold even if its front and return share a projected position.
// Copied vertices at a chart seam receive the same material coordinates.
class WovenStrip {
	unsigned width, length;
	std::vector<V3> grid;
	// Optional centimetre-based chart for a strip cut on a half turn.
	// Keep the original index coordinates for edge fittings and geometry.
	std::vector<float> distanceFromEdge;
	void measureAcross() {
		distanceFromEdge.resize( grid.size() );
		for ( unsigned y = 0; y <= length; ++y ) {
			auto warp = [&]( unsigned i ) {
				return grid[index( i, std::min( y + 1, length ) )] - grid[index( i, y ? y - 1 : 0 )];
			};
			float widthCm = 0;
			for ( unsigned x = 0; x < width; ++x ) {
				// Use both rails to avoid favoring one side of a mirrored cut.
				const V3 axis = warp( x ) + warp( x + 1 );
				const V3 transverse = grid[index( x + 1, y )] - grid[index( x, y )];
				const float span = simd_length( axis );
				if ( !( span > 0 ) )
					throw std::invalid_argument( "Degenerate ribbon warp" );
				const float increment = simd_length( simd_cross( transverse, axis ) ) / span;
				const float next = widthCm + increment;
				if ( !( next > widthCm && std::isfinite( next ) ) )
					throw std::invalid_argument( "Degenerate ribbon weft" );
				distanceFromEdge[index( x + 1, y )] = next;
				widthCm = next;
			}
			for ( unsigned x = 1; x <= width; ++x )
				distanceFromEdge[index( x, y )] /= widthCm;
		}
	}
	float across( float u, float v ) const {
		if ( distanceFromEdge.empty() )
			return u;
		float x = u * width, y = v * length;
		unsigned a = std::min( width - 1, unsigned( x ) ), b = std::min( length - 1, unsigned( y ) );
		auto section = [&]( unsigned row ) {
			return std::lerp( distanceFromEdge[index( a, row )], distanceFromEdge[index( a + 1, row )], x - a );
		};
		return std::lerp( section( b ), section( b + 1 ), y - b );
	}
	static bool touches( unsigned site, couching::Corners cell, const auto& point ) {
		for ( unsigned other : cell )
			if ( simd_equal( point( site ), point( other ) ) )
				return true;
		return false;
	}
	size_t index( unsigned x, unsigned y ) const { return size_t( y ) * ( width + 1 ) + x; }

public:
	enum class Course { Indexed, Measured };
	WovenStrip( couching::Corners cloth, unsigned span, unsigned along, const auto& point, const auto& bind,
				Course course = Course::Indexed )
		: width( span ), length( along ) {
		if ( width < 2 || length < 2 || cloth.size() / 6 != size_t( width ) * length || cloth.size() % 6 )
			throw std::invalid_argument( "Incomplete woven strip" );
		grid.resize( size_t( width + 1 ) * ( length + 1 ) );
		std::vector<bool> used( grid.size() );
		std::vector<size_t> station;
		station.reserve( cloth.size() );
		for ( size_t cell = 0; cell < cloth.size() / 6; ++cell ) {
			unsigned x = unsigned( cell % width ), y = unsigned( cell / width );
			bool end = x + 1 == width, last = y + 1 == length;
			auto next = cloth.subspan( 6 * ( end ? cell - 1 : cell + 1 ), 6 );
			auto row = cloth.subspan( 6 * ( last ? cell - width : cell + width ), 6 );
			unsigned seen = 0, triangle = 0;
			for ( unsigned id : cloth.subspan( 6 * cell, 6 ) ) {
				unsigned dx = unsigned( touches( id, next, point ) != end ),
						 dy = unsigned( touches( id, row, point ) != last );
				unsigned bit = 1u << ( dx + 2 * dy );
				if ( triangle & bit )
					throw std::invalid_argument( "Repeated woven corner" );
				triangle |= bit;
				if ( std::popcount( triangle ) == 3 )
					triangle = 0;
				seen |= bit;
				size_t k = index( x + dx, y + dy );
				V3 p = point( id );
				if ( !std::isfinite( simd_length_squared( p ) ) || ( used[k] && !simd_equal( grid[k], p ) ) )
					throw std::invalid_argument( "Woven strip is disconnected" );
				grid[k] = p;
				used[k] = true;
				station.push_back( k );
			}
			if ( seen != 15 )
				throw std::invalid_argument( "Missing woven corner" );
		}
		if ( course == Course::Measured )
			measureAcross();
		for ( size_t i = 0; i < station.size(); ++i ) {
			const size_t k = station[i];
			const float u = distanceFromEdge.empty() ? float( k % ( width + 1 ) ) / width : distanceFromEdge[k];
			bind( cloth[i], u, float( k / ( width + 1 ) ) / length );
		}
	}
	V3 station( unsigned x, unsigned y ) const {
		if ( x > width || y > length )
			throw std::invalid_argument( "Missing woven station" );
		return grid[index( x, y )];
	}
	V3 sample( float u, float v ) const {
		if ( !( u >= 0 && u <= 1 && v >= 0 && v <= 1 ) )
			throw std::invalid_argument( "Trim station outside strip" );
		float x = u * width, y = v * length;
		unsigned i = std::min( width - 1, unsigned( x ) ), j = std::min( length - 1, unsigned( y ) );
		auto row = [&]( unsigned k ) {
			V3 a = grid[index( i, k )];
			return a + ( x - i ) * ( grid[index( i + 1, k )] - a );
		};
		V3 a = row( j );
		return a + ( y - j ) * ( row( j + 1 ) - a );
	}
	// A trim may run along the selvedge or across a shaped end.
	// Sample with its own station count. Assign all radial and cap
	// copies to the same material point without welding their normals.
	void trim( couching::Corners span, unsigned sides, V2 first, V2 last, float reachCm, bool closed,
			   const auto& point, const auto& bind ) const {
		auto rings = couching::rings( span, sides, point );
		couching::validate( rings );
		auto xyz = []( V3 p ) { return std::array<float, 3>{ p.x, p.y, p.z }; };
		std::map<std::array<float, 3>, V2> at;
		for ( unsigned i = 0; i < rings.size(); ++i ) {
			V2 st = first + ( float( i ) / float( rings.size() - 1 ) ) * ( last - first );
			const auto& ring = rings[i];
			if ( !( simd_distance( ring.center, sample( st.x, st.y ) ) <= reachCm ) )
				throw std::invalid_argument( "Detached trim in material chart" );
			if ( closed && i + 1 == rings.size() ) {
				if ( !( simd_distance( ring.center, rings.front().center ) < .001f ) )
					throw std::invalid_argument( "Open trim at a closed tape" );
				st = first;
			}
			for ( unsigned j = 0; j < ring.count; ++j ) {
				auto [entry, added] = at.emplace( xyz( ring.points[j] ), st );
				if ( !added && !simd_equal( entry->second, st ) )
					throw std::invalid_argument( "Conflated trim stations" );
			}
		}
		for ( unsigned id : span ) {
			auto st = at.at( xyz( point( id ) ) );
			bind( id, across( st.x, st.y ), st.y );
		}
	}
};
} // namespace orra::tailoring
