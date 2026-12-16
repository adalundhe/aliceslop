// Reads PNT2 exactly as the game does. Capture extrema on unfiltered plate
// values, repeated neighbourhoods, and border errors relative to internal
// steps. Height is a linear displacement in centimetres.
#include "Environment/Print.hpp"
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <numeric>
#include <set>
#include <string>

using namespace orra::print;
namespace {
void require( bool ok, const char* why ) {
	if ( !ok ) {
		std::fprintf( stderr, "PrintTest failure %s\n", why );
		std::exit( 1 );
	}
}
struct Moment {
	double n = 0, sum = 0, sum2 = 0;
	void add( double v ) {
		++n;
		sum += v;
		sum2 += v * v;
	}
	double rms() const { return std::sqrt( sum2 / std::max( n, 1. ) ); }
	double sd() const {
		double d = std::max( n, 1. );
		return std::sqrt( std::max( 0., sum2 / d - sum / d * ( sum / d ) ) );
	}
};
struct Sheet {
	Info i{};
	Bytes p;
	explicit Sheet( const std::string& path, const Identity& id, bool sabotage ) {
		std::ifstream f( path, std::ios::binary | std::ios::ate );
		require( bool( f ), "stream" );
		auto length = f.tellg();
		require( length > 0 && length <= 1 << 30, "extent" );
		f.seekg( 0 );
		Bytes data( size_t( length ), Byte{} );
		f.read( reinterpret_cast<char*>( data.data() ), length );
		require( bool( f ), "short input" );
		require( unpack( data, id, i, p ), "decode" );
		if ( !sabotage )
			return;
		const auto reject = [&]( const Identity& key ) {
			Info test = { { 1 }, 3, 8, 2, 1, 0 }, saved = test;
			Bytes check{ Byte( 200 ), Byte( 51 ) };
			require( !unpack( data, key, test, check ) && saved == test && check == Bytes{ 200, 51 },
					 "rejected data changed result" );
		};
		auto wrong = id;
		wrong[12] ^= 17;
		reject( wrong );
		for ( size_t j : { size_t( 0 ), size_t( 8 ), offsetof( Header, size ), offsetof( Header, checksum ),
						   sizeof( Header ), data.size() - 1 } ) {
			data[j] ^= 31;
			reject( id );
			data[j] ^= 31;
		}
		data.pop_back();
		reject( id );
		data.resize( 8 );
		reject( id );
	}
	double z( size_t k ) const {
		size_t n = i.width * i.height;
		return ( 256 * p[3 * n + k] + p[4 * n + k] ) * ( i.depthCm * 10. / 65535. );
	}
	void stats( const std::string& key ) const {
		const size_t w = i.width, h = i.height, n = w * h;
		Moment u, v, edgeU, edgeV, relief, colour, rough, cover, micro, macro;
		std::set<uint32_t> patches;
		const size_t unit = std::min( w, h ) / 16;
		for ( size_t y = 0; y < h; ++y ) {
			for ( size_t x = 0; x < w; ++x ) {
				size_t k = y * w + x;
				double a = z( k );
				relief.add( a );
				if ( x + 1 < w )
					u.add( z( k + 1 ) - a );
				else
					edgeU.add( z( y * w ) - a );
				if ( y + 1 < h )
					v.add( z( k + w ) - a );
				else
					edgeV.add( z( x ) - a );
				if ( x && y && x + 1 < w && y + 1 < h )
					micro.add( a - .25 * ( z( k - w ) + z( k + w ) + z( k - 1 ) + z( k + 1 ) ) );
				if ( x + unit < w )
					macro.add( z( k + unit ) - a );
				colour.add( ( .2126 * p[k] + .7152 * p[n + k] + .0722 * p[2 * n + k] ) / 255. );
				rough.add( p[k + 5 * n] / 255. );
				cover.add( p[k + 6 * n] / 255. );
				if ( !( x % unit || y % unit ) ) {
					uint32_t crc = 0;
					for ( size_t j = 0; j < unit; ++j )
						crc = uint32_t( crc32( crc, p.data() + k + j * w + 3 * n, uInt( unit ) ) );
					patches.insert( crc );
				}
			}
		}
		std::printf( "%s,%zu,%zu,%.7g,%.7g,%.7g,%.7g,%.7g,%.7g,%.7g,%.7g,%zu,%.7g,%.7g\n", key.c_str(), w, h,
					 relief.sd(), micro.rms(), macro.rms(), u.rms(), v.rms(), edgeU.rms(), edgeV.rms(),
					 colour.sd(), patches.size(), rough.sd(), cover.sum / cover.n );
	}
	// Exact region from a stored channel, for inspection in a colour-managed browser.
	void roi( const std::string& output, unsigned startX, unsigned startY, unsigned side ) const {
		require( startX < i.width && startY < i.height && side <= i.width - startX && side <= i.height - startY,
				 "bad chart crop" );
		std::ofstream f( output, std::ios::binary );
		require( bool( f ), "crop output" );
		const size_t n = i.width * i.height;
		for ( size_t y = startY; y < startY + side; ++y )
			for ( size_t x = startX; x < startX + side; ++x )
				for ( int plane = 0; plane < planes; ++plane )
					f.put( char( p[plane * n + y * i.width + x] ) );
		require( bool( f ), "short crop output" );
	}
};
} // namespace
int main( int argc, char** argv ) {
	require( argc == 5 || argc == 9, "FILE UUID32 NAME NEGATIVE [OUTPUT X Y SIDE]" );
	Identity id{};
	const std::string text = argv[2];
	require( text.size() == 32, "id length" );
	for ( size_t i = 0; i < 16; i++ ) {
		const auto part = text.substr( 2 * i, 2 );
		require( part.find_first_not_of( "0123456789abcdef" ) == std::string::npos, "hex id" );
		id[i] = Byte( std::stoul( part, nullptr, 16 ) );
	}
	Sheet plate( argv[1], id, std::string( argv[4] ) == "1" );
	plate.stats( argv[3] );
	if ( argc == 9 )
		plate.roi( argv[5], std::stoul( argv[6] ), std::stoul( argv[7] ), std::stoul( argv[8] ) );
	return 0;
}
