#include "Game/Graphs/Generated/DisplayResponse.hpp"
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdio>

using namespace orra::graph;
// Independent double reference. Evaluate the bounded colour excursion
// directly rather than subtracting the lost part as in the graph.
using Colour = simd_float3;
static double curve( double y ) {
	return ( y * y + .1115841492 * y ) / ( y * y + .266333861 * y + .1162334888 );
}
static double map( Colour rgb, unsigned channel ) {
	rgb = simd_max( rgb, Colour{} );
	double y = .2126 * rgb.x + .7152 * rgb.y + .0722 * rgb.z;
	if ( y == 0. )
		return 0.;
	const double grey = curve( y );
	const double head = 1. - grey;
	const double extent = grey * ( simd_reduce_max( rgb ) / y - 1. );
	const double knee = .72 * head;
	const double scale =
		extent <= knee
			? 1.
			: ( knee + ( head - knee ) * ( extent - knee ) / ( head + extent - 2. * knee ) ) / extent;
	return grey + scale * grey * ( rgb[channel] / y - 1. );
}
int main() {
	using namespace DisplayResponse;
	float previous = -1.f;
	double peak = 0.;
	assert( evaluate( { { 0, 0, 0 } } ).linearRgb.x == 0.f );
	assert( evaluate( { { -1, -.2f, -.03f } } ).linearRgb.z == 0.f );
	assert( std::abs( evaluate( { { .18f, .18f, .18f } } ).linearRgb.x - .267f ) < .00001f );
	assert( std::abs( evaluate( { { 1, 1, 1 } } ).linearRgb.x - .804f ) < .00001f );
	for ( unsigned i = 0; i <= 65536; i++ ) {
		const float x = std::exp2( -18.f + 26.f * i / 65536.f );
		auto out = evaluate( { { x, x, x } } ).linearRgb;
		if ( !( out.x >= previous && out.x == out.y && out.y == out.z ) )
			std::fprintf( stderr, "Neutral reversal x=%.9g, previous %.9g, out %.9g %.9g %.9g\n", x, previous,
						  out.x, out.y, out.z );
		assert( out.x >= previous && out.x == out.y && out.y == out.z );
		previous = out.x;
	}
	unsigned n = 0;
	for ( unsigned i = 0; i < 37; ++i )
		for ( unsigned j = 0; j < 37; ++j )
			for ( unsigned k = 0; k < 37; ++k ) {
				const auto f = []( unsigned t ) { return t ? std::exp2( float( t ) * .5f - 12.f ) : 0.f; };
				const Colour c = { f( i ), f( j ), f( k ) };
				Trace trace{};
				const auto rgb = inspect( { c }, trace ).linearRgb;
				for ( unsigned a = 0; a < 3; a++ ) {
					assert( rgb[a] >= 0.f && rgb[a] <= 1.f );
					const double error = std::abs( rgb[a] - map( c, a ) );
					assert( error < .00001 );
					peak = std::max( error, peak );
				}
				const Colour y = { .2126f, .7152f, .0722f };
				const double expected = curve( simd_dot( c, y ) );
				assert( std::abs( simd_dot( rgb, y ) - expected ) < .000005 );
				if ( simd_reduce_max( c ) > .001f ) {
					auto direct = evaluate( { c } );
					assert( simd_all( rgb == direct.linearRgb ) );
				}
				++n;
			}
	std::printf(
		"SDR black, reference grey, white, monotone ramp and %u chromaticities, peak linear error %.9g\n", n,
		peak );
}
