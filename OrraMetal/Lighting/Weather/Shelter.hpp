#pragma once
#include "City.hpp"
#include "Shelter.h"
#include <array>
#include <vector>

namespace orra::shelter {
static_assert( sizeof( Texel ) == 2 && Side * Side * sizeof( Texel ) < 2 * 1024 * 1024 );
static_assert( City::shelterFloorCm + OffsetCm == 0.f );
static_assert( City::block == 5000.f );

// For a fixed XY, shelter is the union of intervals extending downward.
// Their union is represented by just the largest exclusive Z threshold.
// City owns the profiles, position tolerances and individual roof shapes.
inline std::vector<Texel> build( const City& city, V3 origin ) {
	constexpr float step = City::block * .5f;
	if ( !simd_all( simd_abs( origin ) <= V3{ City::width * .5f, City::depth * .5f, 0.f } ) ||
		 fmodf( origin.x, step ) || fmodf( origin.y, step ) )
		throw std::invalid_argument( "Expected a half-block shelter origin" );

	constexpr int guard = 4;
	static const auto centres = [] {
		std::array<float, Side> result;
		for ( int i = 0; i < Side; ++i )
			result[i] = centreCm( i );
		return result;
	}();
	const auto first = centres.begin() + guard, last = centres.end() - guard;
	auto start = [&]( float x ) { return int( std::lower_bound( first, last, x ) - centres.begin() ); };
	auto end = [&]( float x ) { return int( std::upper_bound( first, last, x ) - centres.begin() ); };

	constexpr float floor = City::shelterFloorCm + OffsetCm;
	std::vector<Texel> field( Side * Side, Texel( floor ) );
	auto box = [&]( V2 low, V2 high, float thresholdCm, float radiusCm ) {
		if ( thresholdCm <= City::shelterFloorCm )
			return;
		const float z = thresholdCm + OffsetCm;
		if ( !( z <= 65504.f ) || !( radiusCm >= 0.f ) || !simd_all( low <= high ) )
			throw std::invalid_argument( "Invalid shelter ceiling" );
		low -= origin.xy;
		high -= origin.xy;
		const int bottom = start( low.y - radiusCm ), top = end( high.y + radiusCm );
		const int left = start( low.x - radiusCm ), right = end( high.x + radiusCm );
		// An expanded rectangle would incorrectly close the round corners
		// of the ceiling test near narrow awnings and passage entrances.
		const float r2 = radiusCm * radiusCm;
		for ( int y = bottom; y < top; ++y ) {
			const float dy = centres[y] - std::clamp( centres[y], low.y, high.y );
			Texel* row = field.data() + y * Side;
			for ( int x = left; x < right; ++x ) {
				const float dx = centres[x] - std::clamp( centres[x], low.x, high.x );
				const float d2 = dx * dx + dy * dy;
				if ( ( d2 == 0.f || d2 < r2 ) && z > abs( float( row[x] ) ) )
					row[x] = Texel( z );
			}
		}
	};
	auto plane = [&]( V3 world, V2 u, V2 v, V2 rise, bool triangle ) {
		const V3 p = world - origin;
		const float determinant = u.x * v.y - u.y * v.x;
		if ( !std::isfinite( determinant ) || determinant == 0.f ||
			 !std::isfinite( simd_reduce_add( p ) + simd_reduce_add( rise ) ) )
			throw std::invalid_argument( "Invalid shelter canopy" );
		const float maximum =
			p.z + OffsetCm +
			std::max( std::max( 0.f, rise.x ), std::max( rise.y, triangle ? 0.f : rise.x + rise.y ) );
		if ( !( maximum <= 65504.f ) )
			throw std::invalid_argument( "Shelter canopy exceeds half-float range" );
		const V2 a = V2{ v.y, -v.x } / determinant, b = V2{ -u.y, u.x } / determinant;
		const V2 other = triangle ? V2{} : a + b;
		const V2 low = p.xy + simd_min( simd_min( a, b ), simd_min( V2{}, other ) );
		const V2 high = p.xy + simd_max( simd_max( a, b ), simd_max( V2{}, other ) );
		// Expand just the search bounds for centimetre roundoff in the
		// inverse. Membership uses the original City basis in each cell.
		const int bottom = start( low.y - .125f ), top = end( high.y + .125f );
		const int left = start( low.x - .125f ), right = end( high.x + .125f );
		for ( int y = bottom; y < top; ++y ) {
			const float dy = centres[y] - p.y;
			Texel* row = field.data() + y * Side;
			for ( int x = left; x < right; ++x ) {
				const float dx = centres[x] - p.x;
				const float s = dx * u.x + dy * u.y, t = dx * v.x + dy * v.y;
				if ( s < 0.f || s > 1.f || t < 0.f || t > 1.f || ( triangle && s + t > 1.f ) )
					continue;
				const float z = p.z + OffsetCm + s * rise.x + t * rise.y;
				if ( z > abs( float( row[x] ) ) )
					row[x] = Texel( -z );
			}
		}
	};
	city.forEachShelter( box, plane );
	return field;
}
} // namespace orra::shelter
