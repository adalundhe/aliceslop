#include "Game/Environment/Lamina.hpp"
#include <cassert>
#include <cstdio>
#include <cmath>
#include <string>
using namespace orra;
using environment::Lamina;
static std::vector<uint8_t> source;
static uint32_t get( size_t offset ) {
	uint32_t v;
	std::memcpy( &v, source.data() + offset, 4 );
	return v;
}
static unsigned rejected = 0;
static void corrupt( size_t offset, const void* data, size_t length, bool regenerate = true ) {
	auto raw = source;
	assert( offset + length <= raw.size() );
	std::memcpy( raw.data() + offset, data, length );
	if ( regenerate ) {
		const auto crc = uint32_t( crc32( 0, raw.data() + 32, uInt( raw.size() - 32 ) ) );
		std::memcpy( raw.data() + 28, &crc, 4 );
	}
	try {
		Lamina t( raw );
	} catch ( const std::runtime_error& ) {
		++rejected;
		return;
	}
	throw std::logic_error( "Accepted missing Maya data" );
}
static void word( size_t offset, uint32_t value ) {
	corrupt( offset, &value, 4 );
}
int main( int argc, char** argv ) {
	assert( argc == 1 || argc == 2 );
	const char* path = argc == 2 ? argv[1] : "Art/Foundry/Riverworks/Lamina.orra";
	std::ifstream stream( path, std::ios::binary );
	source.assign( std::istreambuf_iterator<char>( stream ), {} );
	assert( !source.empty() );
	auto data = Lamina::read( path );
	size_t sampled = 0;
	unsigned used = 0;
	for ( const auto& row : resources::DriftStock::all ) {
		const auto& s = data[row.uuid];
		float excursion = 0, tilt = 0;
		for ( const auto& sheet : s.detail ) {
			auto dry = sheet.at( 0 ), wet = sheet.at( 1 );
			bool moves = false;
			for ( size_t i = 0; i < sheet.corners.size(); ++i ) {
				const auto distance = simd_distance( wet[i].p, dry[i].p );
				moves |= distance > .001f;
				excursion = std::max( excursion, distance );
				tilt = std::max( tilt, simd_distance( wet[i].n, dry[i].n ) );
			}
			assert( moves );
			for ( unsigned i = 0; i <= 64; ++i ) {
				const float a = float( i ) / 64;
				const auto frame = sheet.at( a );
				for ( size_t v = 0; v < sheet.corners.size(); ++v ) {
					const auto p = frame[v];
					assert( fabsf( simd_length( p.n ) - 1.f ) < .00001f );
					assert( simd_length( p.p ) < 100.f );
					++sampled;
				}
			}
			for ( float invalid : { -1.f, 1.001f, NAN } ) {
				try {
					sheet.at( invalid );
					assert( false );
				} catch ( const std::invalid_argument& ) {
				}
			}
		}
		unsigned paints = 0;
		for ( auto& material : s.finishes ) {
			auto dry = data.layer( material.dry ), wet = data.layer( material.dry + 1 );
			assert( material.dry + 1 < material.relief );
			unsigned unique = 0, charged = 0;
			for ( size_t k = 0; k < dry.size(); k += 4 ) {
				unique += dry[k] != wet[k] || dry[k + 1] != wet[k + 1] || dry[k + 2] != wet[k + 2];
				charged += dry[k + 3] != wet[k + 3];
			}
			assert( unique && charged );
			++paints;
		}
		used += 2 * paints + 1;
		printf( "Stock %02x, %u materials, peak motion %.5f cm, normal chord %.5f\n", s.material.bytes.front(),
				paints, excursion, tilt );
	}
	assert( used == data.layers() );
	try {
		(void)data[Uuid{}];
		assert( false );
	} catch ( const std::out_of_range& ) {
	}
	const auto verticesOffset = 52 + 8 * get( 48 );
	const auto firstChart = verticesOffset + 8, firstIndex = firstChart + 12 * get( verticesOffset );
	const auto firstSample = firstIndex + 2 * get( verticesOffset + 4 );
	const uint16_t missing = 65535;
	const uint8_t bad = source.back() ^ 128;
	corrupt( source.size() - 1, &bad, 1, false );
	word( 0, 0 );
	word( 4, 0 );
	word( 8, 1 );
	word( 12, 3 );
	word( 16, 513 );
	word( 20, 0 );
	word( 24, 4 );
	word( 32, 0 );
	word( 48, 0 );
	word( 52, 0 );
	word( 56, 0 );
	word( verticesOffset, 0xffffffff );
	word( firstChart, 0x7fc00000 );
	word( firstChart + 8, get( 48 ) );
	corrupt( firstIndex, &missing, 2 );
	word( firstSample, 0x7fc00000 );
	const int16_t zero[3] = {};
	corrupt( firstSample + 12, zero, sizeof( zero ) );
	const float shifted = 67;
	corrupt( firstSample, &shifted, 4 );
	const auto tiles = 32 + get( 20 );
	const auto tile = data.layer( 0 ).size();
	corrupt( tiles + tile, source.data() + tiles, tile );
	for ( size_t n : { size_t( 0 ), size_t( 31 ), source.size() - 1 } ) {
		try {
			Lamina t( Lamina::Bytes( source ).first( n ) );
			assert( false );
		} catch ( const std::runtime_error& ) {
			++rejected;
		}
	}
	printf( "%zu articulated samples, %u maps, %u invalid assets refused\n", sampled, used, rejected );
}
