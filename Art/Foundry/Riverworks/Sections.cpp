#define ORRA_WRITE_IMMERSION
#include "Environment/Immersion.hpp"
#include "Sections.hpp"
using namespace orra::environment::immersion;
int main( int argc, char** argv ) {
	calibrate();
	assert( argc == 2 );
	const auto data = environment::Lamina::read( argv[1] );
	puts( "// From the closed Maya skins via Sections.cpp. Do not hand edit." );
	printf( "inline constexpr std::array<Profile, %zu> profiles{{\n", resources::DriftStock::all.size() );
	for ( const auto& stock : resources::DriftStock::all ) {
		const auto& sheet = data[stock.uuid].detail[0];
		printf( "    {Uuid{{" );
		for ( auto b : stock.uuid.bytes )
			printf( "0x%02x,", b );
		puts( "}}, {{" );
		for ( size_t k = 0; k <= stages; k++ ) {
			const auto mesh = load( sheet, float( k ) / stages );
			const auto a = mesh.lo, b = mesh.hi;
			printf( "        {" );
			for ( auto f : { b.x - a.x, b.y - a.y, a.z, b.z, mesh.area, mesh.volume } )
				printf( "%af, ", double( float( f ) ) );
			printf( "{{" );
			double last = 0.;
			for ( size_t j = 0; j <= columns; j++ ) {
				const double q =
					immersed( mesh.skin, std::lerp( a.z, b.z, double( j ) / columns ) ) / mesh.volume;
				assert( q + 1.e-8 >= last && q <= 1. + 1.e-8 );
				if ( !( j % 16 ) )
					printf( "\n            " );
				printf( "%ld,", std::lround( std::clamp( q, 0., 1. ) * 65535 ) );
				last = q;
			}
			puts( "}}}," );
		}
		puts( "    }}}," );
	}
	puts( "}};" );
}
