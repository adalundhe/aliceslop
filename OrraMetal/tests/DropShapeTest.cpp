#include "Lighting/FrontGlass.hpp"
#include "Game/Lighting/CapOptics.h"
#include <cstdio>
#include <random>
#include <cassert>
using namespace orra;
namespace w = orra::wet_lens;
int main() {
	std::mt19937 rng( 619 );
	auto choose = [&]( float a, float b ) { return std::uniform_real_distribution<float>( a, b )( rng ); };
	constexpr float pi = 3.14159265359f;
	double residual = 0., normal = 0., area = 0., maxArea = 0., base = 0.;
	unsigned tiled = 0, rays = 0, leaks = 0, contacts = 0;
	for ( int i = 0; i < 8000; ++i ) {
		const float angle = choose( -pi, pi );
		auto foot = w::unpackFoot(
			w::footCode( V2{ std::cos( angle ), std::sin( angle ) } * choose( 0, 1.92f ) ), .68f );
		const float radius = choose( .55f, 3.5f ), pupil = choose( .11f, 2.25f );
		const float c = choose( .675f, .995f );
		const V2 delta = V2{ choose( -1, 1 ), choose( -1, 1 ) } * ( radius + pupil );
		const V2 axis = { std::cos( angle ), std::sin( angle ) };
		const V2 view = axis * choose( 0, .51f );
		auto s = w::stream( foot, delta, view, V2{}, pupil, radius, c, 1.333f );
		if ( s.halfWidth <= 0 )
			continue;
		double estimate = 0, admitted = 0;
		for ( unsigned j = 0; j < 8; ++j ) {
			auto row = w::acrossFlow( s, j );
			if ( row.area <= 0 )
				continue;
			estimate += 2. * row.area;
			for ( unsigned m = 0; m < 6; ++m ) {
				float x = row.mid + row.halfHeight * w::across[m].x;
				auto h = w::streamHit( s, x, row.x );
				auto q = w::throughFlow( s, row, m );
				++rays;
				residual = std::max( residual, double( std::abs( simd_length_squared( h ) - 1.f ) ) );
				assert( h.z >= s.c - .00001f && q.fraction >= 0 && q.solidAngle >= 0 );
				admitted += q.fraction;
				if ( q.fraction > 0 )
					normal = std::max( normal, double( std::abs( simd_length( q.ray ) - 1.f ) ) );
			}
		}
		const double full = pi * s.p * s.p;
		const double upper = std::min( full, double( pi * s.r * s.r ) );
		if ( admitted * full > estimate + 2.e-6 )
			++leaks;
		estimate = w::projectedFilm( s, float( estimate ) ) * full;
		assert( estimate >= 0 && estimate <= upper + .00002 );
		// Independent mid-point chord integration.
		double dense = 0.;
		const double low = s.mid - s.halfWidth, dy = 2. * s.halfWidth / 8192.;
		for ( int j = 0; j < 8192; ++j ) {
			double y = low + dy * ( j + .5 );
			double v = foot.stretch * y;
			double wx = foot.stretch * std::sqrt( std::max( 0., double( s.r ) * s.r - v * v ) );
			double centre = foot.bow * ( v * v / s.r - foot.mean * s.r );
			double dp = y - s.centre.y;
			double px = std::sqrt( std::max( 0., double( s.p ) * s.p - dp * dp ) );
			double dx = std::min( centre + wx, s.centre.x + px ) - std::max( centre - wx, s.centre.x - px );
			dense += dy * std::max( 0., dx );
		}
		double miss = std::abs( dense - estimate ) / full;
		area += miss;
		maxArea = std::max( maxArea, miss );
		++tiled;
	}
	for ( int i = 0; i < 3000; ++i ) {
		w::Bead a{}, b{};
		for ( auto* q : { &a, &b } ) {
			const float angle = choose( -pi, pi );
			q->stretch = V2{ std::cos( angle ), std::sin( angle ) } * choose( 0, 1.92f );
			q->radiusMm = choose( .3f, 2.5f );
			q->cosine = .69f;
		}
		const float angle = choose( -pi, pi );
		const V2 n = { std::cos( angle ), std::sin( angle ) };
		auto u = w::supportMm( a, n ), v = w::supportMm( b, -n );
		const auto f = w::wetShape( a );
		double at = simd_dot( u, n );
		double hi = -1000.;
		for ( int j = 0; j < 4096; ++j ) {
			float t = j * 2 * pi / 4096.f, x = std::cos( t ), y = std::sin( t );
			V2 p = a.radiusMm * ( V2{ f.x, f.y } * ( x * f.stretch + f.bow * ( y * y - f.mean ) ) +
								  V2{ -f.y, f.x } * ( y / f.stretch ) );
			hi = std::max( hi, double( simd_dot( p, n ) ) );
		}
		base = std::max( base, std::abs( hi - at ) );
		b.position = u - v + .001f * n;
		assert( !w::shareLine( a, b ) && !w::shareLine( b, a ) );
		b.position = u - v - .001f * n;
		assert( w::shareLine( a, b ) && w::shareLine( b, a ) );
		V2 side = { -5 * n.y, 5 * n.x };
		b.position += side;
		assert( w::shareLine( a, b, side * 2.f ) );
		b.position += .002f * n;
		assert( !w::shareLine( a, b, side * 2.f ) );
		contacts += 6;
	}
	std::printf( "Body %u rays residual %.9g normal %.9g area %u mean %.9g worst %.9g energy leaks %u. Contact "
				 "%u symmetry / moving, support %.7g mm. Packet %zu bytes\n",
				 rays, residual, normal, tiled, area / tiled, maxArea, leaks, contacts, base,
				 sizeof( w::Packet ) );
	std::fflush( stdout );
	assert( tiled > 1000 && area / tiled < .00018 && maxArea < .012 );
	assert( residual < .00002 && normal < .00002 && !leaks && base < .00001 );
}
