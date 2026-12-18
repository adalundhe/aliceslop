#pragma once
#include "Game/Environment/Paviors.hpp"
#include "Game/Physics/StreetFilm.hpp"
#include <vector>

namespace orra::physics::pavement::contact {
// A time interval along one moving quadrature point. Any affine
// inequality along it cuts the interval in at most one place.
struct Span {
	double enter = 0., exit = 1.;
	bool above( double a, double b, bool own = true ) {
		if ( a == 0 && b == 0 )
			return own;
		if ( a < 0 ) {
			if ( b <= 0 )
				return false;
			enter = std::max( enter, -a / ( b - a ) );
		} else if ( b < 0 )
			exit = std::min( exit, a / ( a - b ) );
		return enter < exit;
	}
	bool axis( float a, float b, double l, double h ) {
		return above( a - l, b - l ) && above( h - a, h - b, false );
	}
};
struct Plane {
	V3 a, b, c;
	V2 low, high;
	double twice;
	static double side( V3 u, V3 v, V3 p ) {
		return ( double( v.x ) - u.x ) * ( double( p.y ) - u.y ) -
			   ( double( v.y ) - u.y ) * ( double( p.x ) - u.x );
	}
	Plane( V3 p, V3 q, V3 r )
		: a( p ), b( q ), c( r ), low( simd_min( p.xy, simd_min( q.xy, r.xy ) ) ),
		  high( simd_max( p.xy, simd_max( q.xy, r.xy ) ) ), twice( side( p, q, r ) ) {
		if ( !( twice > 0. ) )
			throw std::logic_error( "Invalid street triangle" );
	}
	static bool owns( V3 u, V3 v ) { return u.y > v.y || ( u.y == v.y && u.x < v.x ); }
	bool cut( V3 p, V3 q, Span& s ) const {
		if ( simd_any( simd_min( p.xy, q.xy ) > high ) || simd_any( simd_max( p.xy, q.xy ) < low ) )
			return false;
		// Adjacent faces share an edge, including motion exactly along a seam.
		const double up = side( b, c, p ), uq = side( b, c, q );
		if ( !s.above( up, uq, owns( b, c ) ) )
			return false;
		const double vp = side( c, a, p ), vq = side( c, a, q );
		if ( !s.above( vp, vq, owns( c, a ) ) || !s.above( side( a, b, p ), side( a, b, q ), owns( a, b ) ) )
			return false;
		const auto gap = [&]( double z, double u, double v ) {
			return ( z - c.z ) * twice - ( double( a.z ) - c.z ) * u - ( double( b.z ) - c.z ) * v;
		};
		return s.above( gap( p.z, up, vp ), gap( q.z, uq, vq ), false );
	}
};
struct Piece {
	int x{}, y{};
	V3 witness{};
	double lower{}, upper{};
	float levelCm{};
	double duration() const { return upper - lower; }
};
struct Block {
	V2 low{};
	std::vector<Plane> faces;
};
class Sweep {
	const StreetFilm& film;
	std::vector<Block> cache;
	const Block& block( int x, int y ) {
		const int n = film.subdivisions();
		auto lower = [n]( int t ) { return float( t / n - ( t % n < 0 ) ) * street_film::spacingCm(); };
		const V2 low{ lower( x ), lower( y ) };
		for ( const auto& b : cache )
			if ( simd_all( b.low == low ) )
				return b;
		auto& b = cache.emplace_back();
		b.low = low;
		b.faces.reserve( 200 );
		street::paviors::visit( film.pavingOriginCm() + low,
								[&]( V3 u, V3 v, V3 w ) { b.faces.emplace_back( u, v, w ); } );
		return b;
	}

public:
	std::vector<Piece> pieces;
	explicit Sweep( const StreetFilm& f ) : film( f ) {}
	double cut( V3 a, V3 b ) {
		pieces.clear();
		if ( !( a.z > b.z ) )
			return 0.;
		const double dx = double( street_film::spacingCm() ) / film.subdivisions();
		const auto low = simd_min( a.xy, b.xy ), high = simd_max( a.xy, b.xy );
		const int x0 = int( std::floor( low.x / dx ) ), x1 = int( std::floor( high.x / dx ) );
		const int y0 = int( std::floor( low.y / dx ) ), y1 = int( std::floor( high.y / dx ) );
		double covered = 0.;
		for ( int j = y0; j <= y1; ++j )
			for ( int i = x0; i <= x1; ++i ) {
				Span cell;
				if ( !cell.axis( a.x, b.x, dx * i, dx * ( i + 1 ) ) ||
					 !cell.axis( a.y, b.y, dx * j, dx * ( j + 1 ) ) )
					continue;
				const auto head = film.waterlineCm( { float( dx * ( i + .5 ) ), float( dx * ( j + .5 ) ) } );
				if ( !head || !cell.above( *head - double( a.z ), *head - double( b.z ), false ) )
					continue;
				const auto& page = block( i, j );
				V3 offset{ page.low.x, page.low.y, 0 };
				for ( const auto& face : page.faces ) {
					auto wet = cell;
					if ( !face.cut( a - offset, b - offset, wet ) )
						continue;
					const auto p = a + ( b - a ) * float( .5 * ( wet.enter + wet.exit ) );
					pieces.push_back( { i, j, { p.x, p.y, 0.f }, wet.enter, wet.exit, *head } );
					covered += wet.exit - wet.enter;
				}
			}
		if ( covered > 1.000001 )
			throw std::logic_error( "Duplicate mobile street interval" );
		return covered;
	}
};
} // namespace orra::physics::pavement::contact
