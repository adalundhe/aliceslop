#pragma once
#include "Game/City/WorldAddress.hpp"
#include <array>
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace orra::environment {
// Slab section of a metropolitan interceptor. Poses are relative to the
// parcel's low corner in cm. Each side is measured from the channel axis.
// The central junction has no raised lip and must never acquire one
// by extending a run through the intersection.
class Bench {
	float a, b;
	Variation identity;
	Bench( float start, float end, Variation v ) : a( start ), b( end ), identity( v ) {}

public:
	static constexpr float floorCm = -1024.f, wallCm = 240.f, footCm = 59.5f, heelCm = 66.5f;
	struct Run {
		bool alongX;
		float startCm, endCm, midCm;
		bool contains( float t ) const { return t >= startCm && t <= endCm; }
	};
	static constexpr V2 junction{ 3660, 2500 };
	static constexpr float extent = 100 * StaticTile::source.data.parcelMetres;
	static constexpr std::array<Run, 4> runs{ { { true, 0, junction.x - wallCm, junction.y },
												{ true, junction.x + wallCm, extent, junction.y },
												{ false, 0, junction.y - wallCm, junction.x },
												{ false, junction.y + wallCm, extent, junction.x } } };
	float startCm() const { return a; }
	float endCm() const { return b; }
	static Bench at( V3 parcelLowCm, Run reach, float side ) {
		return at( parcelLowCm, reach.alongX, reach.startCm, reach.endCm, reach.midCm, side );
	}
	static Bench at( V3 parcelLowCm, bool alongX, float startCm, float endCm, float midCm, float side ) {
		if ( !( side == 1.f || side == -1.f ) || !( endCm > startCm + 100.f ) )
			throw std::invalid_argument( "Invalid interceptor side or run" );
		const float edge = midCm + side * heelCm;
		const auto q =
			Address::local( parcelLowCm, alongX ? V3{ startCm, edge, floorCm } : V3{ edge, startCm, floorCm } );
		return { startCm, endCm,
				 Variation::at( StaticTile::source.uuid, StaticTile::source.data.seed, q.owner, q.key )
					 .part( 0x731 ) };
	}
	const Variation& bank() const { return identity; }
	int stones() const { return int( std::lround( ( b - a ) / 183.f ) ); }
	// Station, distance outward from axis, height above invert.
	std::array<V3, 4> section( int i ) const {
		const int n = stones();
		if ( i < 0 || i > n )
			throw std::out_of_range( "No such interceptor stone" );
		const bool end = i == 0 || i == n;
		const float t = i == n ? b : a + ( b - a ) * i / n;
		const float chip = end ? 0.f : identity.pick( 0x13, 5, i ) == 0 ? 1.f : .23f * identity.unit( 0x14, i );
		const float rake = end ? 0.f : ( identity.unit( 0x15, i ) - .5f ) * 7.f;
		return { V3{ t, footCm, 0 }, V3{ t + rake, 60.375f + 2.25f * chip, 3.2f - 1.25f * chip },
				 V3{ t - rake, 65.75f, 2.7f }, V3{ t, heelCm, 0 } };
	}
	struct Slice {
		// The half section starts at the channel centre. The second
		// component in each cut is the required bed height above slab.
		std::array<V2, 32> points{};
		size_t count{};
		float crestCm{};
		float heightCm( float transverseCm ) const {
			if ( !( transverseCm >= 0 && transverseCm <= wallCm ) )
				throw std::out_of_range( "Position beyond the barrel" );
			for ( size_t j = 1; j < count; j++ ) {
				const auto l = points[j - 1], r = points[j];
				if ( transverseCm <= r.x )
					return std::lerp( l.y, r.y, ( transverseCm - l.x ) / ( r.x - l.x ) );
			}
			return 0;
		}
		// Exact area below a horizontal stage on the selected interval.
		// This reports capacity only. Connectivity and admission are
		// properties of the fluid solution on each side of the crest.
		double areaCm2( double aboveSlabCm, double leftCm = 0., double rightCm = wallCm ) const {
			if ( !( std::isfinite( aboveSlabCm ) && 0 <= leftCm && leftCm <= rightCm && rightCm <= wallCm ) )
				throw std::invalid_argument( "Invalid interceptor area query" );
			// The surveyed invert is the lowest ordinate. A dry station
			// cannot leak a residual area at a rounded endpoint.
			if ( aboveSlabCm <= 0. )
				return 0.;
			double area = 0.;
			for ( size_t j = 1; j < count; j++ ) {
				const auto p = points[j - 1], q = points[j];
				const double l = std::max<double>( leftCm, p.x ), r = std::min<double>( rightCm, q.x );
				if ( !( r > l ) )
					continue;
				const auto wet = [&]( double at ) {
					return aboveSlabCm -
						   std::lerp( double( p.y ), double( q.y ), ( at - p.x ) / ( double( q.x ) - p.x ) );
				};
				double dl = wet( l ), dr = wet( r );
				if ( dl < dr )
					std::swap( dl, dr );
				if ( dl <= 0. )
					continue;
				area += .5 * ( r - l ) * ( dr >= 0 ? dl + dr : dl * dl / ( dl - dr ) );
			}
			return area;
		}
	};

	Slice atCm( float t ) const {
		if ( !( t >= a && t <= b ) )
			throw std::out_of_range( "Station in the junction or beyond this reach" );
		Slice cut;
		auto add = [&]( V2 q ) {
			if ( cut.count >= cut.points.size() )
				throw std::logic_error( "Excess interceptor intersections" );
			cut.points[cut.count++] = q;
		};
		add( V2{ 0, 0 } );
		// Keep the actual panel diagonal. A raked edge can cross a
		// station on the neighbouring stone and change the spill height.
		auto hit = [&]( V3 p, V3 q ) {
			if ( q.x < p.x )
				std::swap( p, q );
			if ( t < p.x || t > q.x )
				return;
			if ( p.x == q.x ) {
				add( p.yz );
				add( q.yz );
				return;
			}
			if ( t == p.x ) {
				add( p.yz );
				return;
			}
			if ( t == q.x ) {
				add( q.yz );
				return;
			}
			add( p.yz + ( q.yz - p.yz ) * ( ( t - p.x ) / ( q.x - p.x ) ) );
		};
		int n = stones(), centre = int( ( t - a ) * n / ( b - a ) );
		const int first = std::max( 0, centre - 1 ), last = std::min( n, centre + 2 );
		auto u = section( first );
		for ( int k = 0; k < 3; k++ )
			hit( u[k], u[k + 1] );
		for ( int i = first; i < last; i++ ) {
			auto v = section( i + 1 );
			for ( int j = 0; j < 4; j++ )
				hit( u[j], v[j] );
			for ( int j = 0; j < 3; j++ ) {
				hit( u[j], v[j + 1] );
				hit( v[j], v[j + 1] );
			}
			u = v;
		}
		add( V2{ wallCm, 0 } );
		auto& p = cut.points;
		std::sort( p.begin(), p.begin() + cut.count, []( V2 x, V2 y ) { return x.x < y.x; } );
		size_t used = 0;
		for ( size_t j = 0; j < cut.count; j++ ) {
			cut.crestCm = std::max( cut.crestCm, p[j].y );
			if ( used && p[used - 1].x == p[j].x )
				p[used - 1].y = std::max( p[used - 1].y, p[j].y );
			else
				p[used++] = p[j];
		}
		cut.count = used;
		return cut;
	}
};
} // namespace orra::environment
