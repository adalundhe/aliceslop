// Read-only C++20 control for the same include as the Maya command.
// Probe PATH UUID32 widthCm heightCm depthCm
#include "Spindle.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <stdexcept>
namespace {
using orra::spindle::Cloth;
using orra::spindle::Sample;
void require( bool b, const char* why ) {
	if ( !b )
		throw std::runtime_error( why );
}
float delta( Sample a, Sample b ) {
	return std::max( { std::abs( a.r - b.r ), std::abs( a.g - b.g ), std::abs( a.b - b.b ),
					   std::abs( a.dx - b.dx ), std::abs( a.dy - b.dy ), std::abs( a.height - b.height ),
					   std::abs( a.roughness - b.roughness ), std::abs( a.opacity - b.opacity ) } );
}
} // namespace
int main( int argc, char** argv ) {
	if ( argc != 6 )
		return 2;
	const std::string uid = argv[2];
	const float w = std::stof( argv[3] ), h = std::stof( argv[4] ), d = std::stof( argv[5] );
	Cloth card;
	std::string error;
	if ( !card.load( argv[1], uid, w, h, d, error ) ) {
		std::fprintf( stderr, "%s\n", error.c_str() );
		return 1;
	}
	require( card.strands() > 0 && card.sections() >= card.strands() && card.entries() >= card.sections(),
			 "empty drawing" );
	float lo = 1, hi = 0, coverage = 0;
	unsigned visible = 0;
	constexpr int side = 128;
	for ( int j = 0; j < side; ++j )
		for ( int i = 0; i < side; ++i ) {
			float u = ( i + .5f ) / side, v = ( j + .5f ) / side;
			auto q = card.sample( u, v, 2048 );
			for ( float f : { q.r, q.g, q.b, q.height, q.roughness, q.opacity } )
				require( f >= 0 && f <= 1, "sample out of range" );
			require( std::abs( std::hypot( q.dx, q.dy ) - 1 ) < .0001f, "invalid tangent" );
			require( delta( q, card.sample( u + 2, v - 3, 2048 ) ) < 1.e-6f, "signed repeat" );
			if ( q.opacity > .5f ) {
				lo = std::min( lo, q.height );
				hi = std::max( hi, q.height );
				++visible;
			}
			coverage += q.opacity;
		}
	require( visible > 0 && hi > lo, "invisible or flat drawing" );
	std::printf( "%s %zu strands %zu sections %zu entries, H %.6f..%.6f, coverage %.4f\n", argv[1],
				 card.strands(), card.sections(), card.entries(), lo, hi, coverage / ( side * side ) );
	std::string wrong = uid;
	wrong[0] = uid[0] == '1' ? '0' : '1';
	require( !card.load( argv[1], wrong, w, h, d, error ) && !error.empty(), "accepted wrong identity" );
	require( !std::isfinite( card.sample( .5f, .5f, 2048 ).r ), "stale sample after failure" );
	require( !card.load( argv[1], uid, w, h, 2 * d, error ), "accepted wrong relief" );
	require( !card.load( std::filesystem::path{}, uid, w, h, d, error ), "accepted missing curve packet" );
	return 0;
}
