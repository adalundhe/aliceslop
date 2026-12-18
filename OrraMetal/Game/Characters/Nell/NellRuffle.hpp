#pragma once
#include "Game/Characters/Garments/CourseMap.hpp"
#include "Game/Characters/Garments/WovenStrip.hpp"

namespace orra::nellRuffle {
// Original circular lawn. The sheet is cut in clockwise order. Each
// scallop spans twelve stations along the lower edge. Two returns join
// the third and seventh thread stations to the first inner course.
inline tailoring::CourseMap fit( tailoring::couching::Corners cotton, unsigned width, unsigned rows,
								 unsigned groups, const auto& point ) {
	using Map = tailoring::CourseMap;
	using Rings = tailoring::couching::Cord;
	const size_t boundary = size_t( 6 ) * width * rows;
	if ( !groups || width != 12 * groups || cotton.size() != boundary + size_t( groups ) * 468 )
		throw std::invalid_argument( "Missing lawn or scallop" );
	const tailoring::WovenStrip sheet( cotton.first( boundary ), width, rows, point,
									   []( unsigned, float, float ) {} );
	Map::Fit course;
	course.rising( width, rows, true, [&]( unsigned x, unsigned y ) { return sheet.station( x, y ); } );
	// The folded layer constraints use these same mid-edge witnesses.
	for ( size_t i = 0; i < boundary; i += 6 ) {
		V3 a = point( cotton[i] ), b = point( cotton[i + 5] );
		course.add( .5f * ( a + b ), Map::Fit::between( course.at( a ), course.at( b ), .5f ) );
	}
	auto span = cotton.subspan( boundary );
	auto take = [&]( unsigned steps ) {
		const size_t n = 24 * steps + 12;
		const auto ring = tailoring::couching::rings( span.first( n ), 4, point );
		span = span.subspan( n );
		return ring;
	};
	auto seat = []( V3 station, V3 support ) {
		// Covers the measured source rounding at the two sewn ends.
		if ( !( simd_distance( station, support ) < .001f ) )
			throw std::invalid_argument( "Unseated lawn detail" );
	};
	auto carry = [&]( const Rings& path, unsigned k, V2 uv ) {
		const auto& r = path[k];
		for ( unsigned i = 0; i < r.count; ++i )
			course.add( r.points[i], uv );
	};
	for ( unsigned group = 0; group < groups; ++group ) {
		auto cell = [&]( unsigned x, unsigned y ) { return sheet.station( group * 12 + x, y ); };
		auto edge = take( 10 );
		seat( edge[0].center, cell( 0, 0 ) );
		seat( edge[10].center, cell( 12, 0 ) );
		// Match the actual evenly spaced needle stations around the
		// shaped edge. Keep the sag in the original ring positions.
		const auto left = course.at( cell( 0, 0 ) ), right = course.at( cell( 12, 0 ) );
		auto ground = [&]( unsigned k ) {
			return k == 10 ? right : Map::Fit::between( left, right, float( k ) / 10 );
		};
		for ( unsigned k = 0; k <= 10; ++k )
			carry( edge, k, ground( k ) );
		for ( unsigned side = 0; side < 2; ++side ) {
			const unsigned start = 3 + 4 * side;
			auto thread = take( 4 );
			auto end = cell( 4 + 4 * side, 1 );
			seat( thread[0].center, edge[start].center );
			seat( thread[4].center, end );
			std::array<float, 5> arc{};
			for ( unsigned j = 1; j <= 4; ++j ) {
				arc[j] = arc[j - 1] + simd_distance( thread[j - 1].center, thread[j].center );
				if ( !( arc[j] > arc[j - 1] ) )
					throw std::invalid_argument( "Empty return segment" );
			}
			const auto a = ground( start ), b = course.at( end );
			for ( unsigned k = 0; k <= 4; ++k )
				carry( thread, k, k == 4 ? b : Map::Fit::between( a, b, arc[k] / arc[4] ) );
		}
	}
	// Includes cap and normal splits. A dropped corner is not allowed
	// to bind to a nearby surface just because it shares the material.
	for ( auto id : cotton.subspan( boundary ) )
		(void)course.at( point( id ) );
	return Map( course );
}
} // namespace orra::nellRuffle
