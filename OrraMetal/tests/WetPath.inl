#include "Game/Physics/WetPath.h"
#include "Game/Physics/StreetReach.h"
#include "Game/Lighting/Rays/LiquidOptics.hpp"
#include "Game/Environment/Paviors.hpp"
#include <numbers>
#include <stdexcept>
#include <cstdio>
#include <vector>
#include <algorithm>
namespace path_controls {
using namespace orra;
using namespace orra::physics;
namespace wp = wet_path;
namespace sf = street_film;
void need( bool ok, const char* problem ) {
	if ( !ok )
		throw std::runtime_error( problem );
}
constexpr double radians = std::numbers::pi / 180.;
void close( double a, double b, double tol, const char* label ) {
	if ( !( std::abs( a - b ) <= tol ) ) {
		std::fprintf( stderr, "%s got %.12f vs %.12f\n", label, a, b );
		throw std::logic_error( label );
	}
}
auto indexAt( double temperature ) {
	auto material = liquids::evaluate( liquids::fresh, temperature, liquids::atmospherePa );
	return lighting::refraction::resolve( liquids::fresh, material ).inAir;
}
V3 view( double theta, double azimuth ) {
	return { -float( std::sin( theta ) * std::cos( azimuth ) ),
			 -float( std::sin( theta ) * std::sin( azimuth ) ), float( std::cos( theta ) ) };
}
void angles() {
	auto n = indexAt( 293.15 );
	const V3 z{ 0, 0, 1 };
	need( n > 1.33 && n < 1.34 && indexAt( 318.15 ) < n && indexAt( 278.15 ) > n,
		  "Lost phase index dependence" );
	for ( double h : { .0001, .001, .3, 5., 75. } )
		for ( int a : { 0, 15, 30, 60, 70, 75, 80, 85, 88 } ) {
			const auto t = radians * a, u = std::asin( std::sin( t ) / n );
			// Independent unpolarized result using the angle form. The two
			// exterior and interior rays meet at exactly the same top point.
			const auto f = a ? .5 * ( std::pow( std::sin( t - u ) / std::sin( t + u ), 2 ) +
									  std::pow( std::tan( t - u ) / std::tan( t + u ), 2 ) )
							 : std::pow( ( 1. - n ) / ( 1. + n ), 2 );
			const auto p = wp::boundary( view( t, 0. ), z, 1.f, float( n ) );
			const auto hit = wp::toBed( p.transmitted, h, {} ), straight = wp::toBed( p.incident, h, {} );
			need( p.valid && p.enters && hit.valid && straight.valid, "Missing real crossing" );
			close( p.reflectance, f, 6.e-7, "Fresnel" );
			close( p.reflected.z, -p.incident.z, 3.e-7, "Reflection" );
			close( hit.pathCm / h, 1. / std::cos( u ), 8.e-7, "Wrong path" );
			close( hit.offsetCm.x / h, std::tan( u ), 8.e-7, "Wrong wet intercept" );
			close( ( straight.offsetCm.x - hit.offsetCm.x ) / h, std::tan( t ) - std::tan( u ), 1.e-5,
				   "Wrong shift" );
			const auto back = wp::boundary( p.transmitted, -z, n, 1.f );
			need( back.valid && back.enters, "Missing return path" );
			close( simd_length( back.transmitted + p.incident ), 0., 1.e-5, "Broken reciprocity" );
			close( p.reflectance, back.reflectance, 3.e-5, "Nonreciprocal power" );
			if ( h == .3 )
				std::printf( "index %.9f view %d in-water %.6f deg R %.7f length %.7g mm lateral %.7g mm "
							 "difference %.7g mm\n",
							 n, a, u / radians, p.reflectance, 10. * hit.pathCm, 10. * hit.offsetCm.x,
							 10. * ( straight.offsetCm.x - hit.offsetCm.x ) );
		}
	const auto scaled = wp::toBed( V3{ 3.f, 0, -4.f }, 2.f, {} );
	need( scaled.valid && scaled.pathCm == 2.5f && scaled.offsetCm.x == 1.5f,
		  "Non-unit direction changed distance" );
	const auto internal = wp::boundary( view( 60 * radians, 0. ), z, n, 1.f );
	need( internal.valid && !internal.enters && internal.reflectance == 1.f, "Total internal reflection" );
	need( !wp::boundary( -z, z, 1, n ).valid && !wp::boundary( z, {}, 1, n ).valid &&
			  !wp::boundary( z, z, 0, n ).valid && !wp::boundary( {}, z, n, 1 ).valid,
		  "Invalid interface" );
	const auto matched = wp::boundary( view( 80 * radians, 0. ), z, n, n );
	need( matched.enters && matched.reflectance == 0.f &&
			  simd_length( matched.transmitted - matched.incident ) < 1.e-6f,
		  "Equal phase contrast" );
	need( !wp::toBed( { 1, 0, 0 }, 1.f, {} ).valid && !wp::toBed( -z, 0.f, {} ).valid &&
			  !wp::toBed( z, 1.f, {} ).valid && !wp::toBed( { .6f, 0, -.8f }, 1.f, { -2, 0 } ).valid,
		  "Reached imaginary substrate" );
}
// Geometric ground truth. Build a non-axis-aligned chart through real
// facet vertices. Solve ray distance in double precision and check its
// barycentric domain before accepting the planar approximation.
void slopes( V2 at ) {
	const auto low = street::paviors::origin( at );
	const double n = indexAt( 293.15 );
	unsigned accepted = 0, left = 0, away = 0;
	double maximum = 0., slope = 0.;
	street::paviors::visit( low, [&]( V3 a, V3 b, V3 c ) {
		using D = simd_double3;
		const auto vec = []( V3 v ) -> D { return { v.x, v.y, v.z }; };
		const D A = vec( a ), B = vec( b ), C = vec( c );
		const D e = B - A, f = C - A, N = simd_cross( e, f );
		if ( N.z < 1.e-8 )
			return;
		V2 grade{ -float( N.x / N.z ), -float( N.y / N.z ) };
		for ( double angle : { 20., 60., 80. } )
			for ( int k = 0; k < 8; ++k ) {
				const double azimuth = k * 45 * radians;
				const auto paths = wp::boundary( view( radians * angle, azimuth ), { 0, 0, 1 }, 1.f, n );
				const D d = vec( paths.transmitted );
				constexpr double h = .3;
				const D start = ( A + B + C ) / 3. + D{ 0., 0., h };
				const auto cross = wp::toBed( paths.transmitted, h, grade );
				const double den = simd_dot( d, N );
				if ( den >= 0. ) {
					++away;
					need( !cross.valid, "Crossed a departing plane" );
					continue;
				}
				const double ray = simd_dot( A - start, N ) / den;
				const D p = start + d * ray;
				const double u = simd_cross( p - A, f ).z / N.z, v = simd_cross( e, p - A ).z / N.z;
				if ( u < 0. || v < 0. || u + v > 1. ) {
					++left;
					continue;
				}
				need( cross.valid && ray > 0, "Did not hit a positive triangle" );
				const double err = std::abs( ray - cross.pathCm );
				close( cross.pathCm, ray, 4.e-6 * ( 1. + ray ), "Plane distance" );
				close( cross.offsetCm.x, p.x - start.x, 4.e-6 * ( 1. + ray ), "Wrong substrate X" );
				close( cross.offsetCm.y, p.y - start.y, 4.e-6 * ( 1. + ray ), "Wrong substrate Y" );
				slope = std::max( slope, double( simd_length( grade ) ) );
				maximum = std::max( maximum, err );
				++accepted;
			}
	} );
	need( accepted > 10 && left > 10 && slope > 0, "Missing fitted surface controls" );
	std::printf( "Origin (%.0f, %.0f) interior %u exit %u departing %u slope %.5g distance error %.5g cm\n",
				 low.x, low.y, accepted, left, away, slope, maximum );
}
void connected( int n ) {
	constexpr int count = sf::width() * sf::width(), first = 2 * count + 1;
	int base = first + 4 * n * n * sf::localWords(), end = sf::poreStart( base, n );
	std::vector<V4> data( end + 1 );
	data[0] = { -3900, -3900, 0, -1 };
	data[1 + count] = { .5f, -float( end ), float( base ), sf::surveyTag() };
	for ( int page = 0; page < 4; ++page ) {
		int x = sf::width() / 2 + ( page & 1 ) - 1, y = sf::width() / 2 + ( page >> 1 ) - 1;
		auto start = first + page * n * n * sf::localWords();
		data[2 + count + x + y * sf::width()] = { float( start ), float( n ), 1, 1 };
		auto r = sf::rimOffset( base, n, start );
		for ( int k = 0; k < n * n; ++k ) {
			data[1 + start + k * sf::localWords()] = { .3f, .7f, 0.f, 0.f };
			data[1 + r + k / 4][k % 4] = float( sf::sillCode( -.05f ) * 4097 );
		}
	}
	const float s = 25.f / n;
	auto passage = [&]( V3 a, V3 b, bool expected ) {
		need( sf::joinedSegment( data.data(), a, b ) == expected &&
				  sf::joinedSegment( data.data(), b, a ) == expected,
			  "Non-reciprocal path or crossed dry gap" );
	};
	passage( V3{ -49, -49, 0 }, V3{ 49, 49, 0 }, true );
	passage( V3{ -49, -s, 0 }, V3{ 49, -s, 0 }, true );
	passage( V3{ -49, -s, 0 }, V3{ 49, -s, 4.f }, false );
	passage( V3{ -49, -s, 0 }, V3{ 51, -s, 0 }, false );
	int k = n * n - 1;
	const auto wall = 1 + sf::rimOffset( base, n, first ) + k / 4;
	float open = data[wall][k % 4];
	data[wall][k % 4] = float( sf::closedSill() | ( sf::sillCode( -.05f ) << 12 ) );
	passage( V3{ -49, -s, 0 }, V3{ 49, -s, 0 }, false );
	passage( V3{ -s, -s, 0 }, V3{ s, s, 0 }, false );
	passage( V3{ -s, -s, 0 }, V3{ s, s * 1.001f, 0 }, true );
	passage( V3{ -s, -s, 0 }, V3{ s, s * .999f, 0 }, false );
	passage( V3{ -s, -s, 0 }, V3{ -s, s, 0 }, true );
	data[wall][k % 4] = float( sf::sillCode( .31f ) | ( sf::sillCode( -.05f ) << 12 ) );
	passage( V3{ -s, -s, 0 }, V3{ s, -s, 0 }, false );
	data[wall][k % 4] = open;
	data[1 + first + k * sf::localWords()].y = 0.f;
	passage( V3{ -49, -s, 0 }, V3{ 49, -s, 0 }, false );
	passage( V3{ -s, s, 0 }, V3{ s, -s, 0 }, false );
	passage( V3{ s, s, 0 }, V3{ s, -s, 0 }, true );
	data[1 + count].w = 0;
	passage( V3{ s, s, 0 }, V3{ s, -s, 0 }, false );
	std::printf( "n%d clear, closed, dry, diagonal, missing, out-of-plane, disconnected controls\n", n );
}
void verify() {
	angles();
	for ( int n : { 2, 4, 6, 8 } )
		connected( n );
	for ( V2 p : { V2{ 564.f, 411.f }, V2{ -564, -411 }, V2{ 10435, 2911.08f }, V2{ 140000, -10000 } } )
		slopes( p );
}

} // namespace path_controls
