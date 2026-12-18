#include "Game/Lighting/Bake/Publish.hpp"
#include <charconv>
#include <cstdio>
#include <string_view>

using namespace orra;
namespace {
float coordinate( std::string_view text, float extent ) {
	int cm{};
	const auto end = text.data() + text.size();
	const auto [ptr, error] = std::from_chars( text.data(), end, cm );
	if ( error != std::errc{} || ptr != end || cm < -extent * .5f || cm > extent * .5f )
		throw std::invalid_argument( "Expected an integer city coordinate in centimetres" );
	const float step = City::block * .5f;
	return float( int( std::round( float( cm ) / step ) ) ) * step;
}
} // namespace

int main( int argc, char** argv ) {
	try {
		if ( argc < 4 || argc % 2 || argc > 2 + 2 * int( bake::Atlas::limit ) )
			throw std::invalid_argument( "Usage: BakeDistricts OUTPUT X_CM Y_CM [X_CM Y_CM ...]" );
		std::vector<V3> origins;
		for ( int i = 2; i < argc; i += 2 )
			origins.push_back(
				V3{ coordinate( argv[i], City::width ), coordinate( argv[i + 1], City::depth ), 0.f } );
		bake::publish( argv[1], origins );
		const bake::Atlas atlas( argv[1] );
		for ( V3 origin : origins )
			std::printf( "District %.0f %.0f cm\n", origin.x, origin.y );
		std::printf( "%zu bytes, %u paths per fixture, SHA-256 %s\n", atlas.bytes(), bake::Atlas::samples,
					 atlas.digest().c_str() );
		return 0;
	} catch ( const std::exception& error ) {
		std::fprintf( stderr, "BakeDistricts: %s\n", error.what() );
		return 1;
	}
}
