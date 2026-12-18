#pragma once
#include "Game/Lighting/Bake/Bounce.hpp"
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <unistd.h>

namespace orra::bake {
// The tool and tests are the only writers. Do not touch playback state,
// launch an editor, open Metal, or overwrite an earlier named result.
inline void publish( const std::filesystem::path& output, std::span<const V3> origins ) {
	if ( origins.empty() || origins.size() > Atlas::limit )
		throw std::invalid_argument( "An atlas contains one to 32 unique half-blocks" );
	if ( std::filesystem::exists( output ) )
		throw std::runtime_error( "Lighting atlas output already exists" );
	Atlas atlas;
	for ( V3 origin : origins )
		if ( !atlas.named.insert( Atlas::site( origin ) ).second )
			throw std::invalid_argument( "Duplicate half-block in lighting atlas" );
	City city;
	Cache cache;
	constexpr int side = Atlas::edge, first = ( Width - side ) / 2;
	for ( const auto& site : atlas.coverage() ) {
		auto& record = atlas.entries[site];
		const V3 origin = simd_make_float3( StaticTile{ site[0], site[1] }.lowCm(), 0.f );
		city.stream( origin, [&]( const City::Parcel& p, const Mesh& mesh ) { cache.capture( p, mesh ); } );
		for ( size_t i = 0; i < City::capacity; ++i )
			if ( !city.resident( i ) )
				cache.release( i );
		const auto scene = cache.prepare( city, origin );
		record.source = Cache::signature( scene, site );
		if ( !atlas.named.contains( site ) )
			continue;
		record.field = Cache::solve<Cache::liveSamples>( scene );
		const auto fine = Cache::solve<Atlas::samples>( scene );

		// Ease the high-sample contribution to zero before a second
		// unlisted neighbour could see it. This is a world-space mask,
		// independent of the camera, traversal order and playback time.
		constexpr float guard = ( Width - 3 * side ) * .5f;
		static_assert( guard >= 0.f && guard + 4.f < side * .5f );
		for ( int y = 0; y < side; ++y )
			for ( int x = 0; x < side; ++x ) {
				auto gap = []( int i, int step ) {
					return step < 0 ? i + .5f : step > 0 ? side - .5f - i : 0.f;
				};
				float distance = side;
				for ( int dy = -1; dy <= 1; ++dy )
					for ( int dx = -1; dx <= 1; ++dx )
						if ( !atlas.named.contains( Atlas::offset( site, dx, dy ) ) )
							distance = std::min( distance, std::max( gap( x, dx ), gap( y, dy ) ) );
				const float weight = lightFalloff( ( guard + 4.f - distance ) * .25f );
				for ( int z = 0; z < Height; ++z ) {
					const int i = Cache::index( x + first, y + first, z );
					const auto a = __builtin_convertvector( record.field[i], V4 );
					const auto b = __builtin_convertvector( fine[i], V4 );
					record.field[i] = __builtin_convertvector( a + ( b - a ) * weight, Texel );
				}
			}
	}
	for ( const auto& at : atlas.named )
		atlas.copyNeighbours( at, atlas.entries.at( at ).field );

	// Build a complete file beside the destination. Publish atomically
	// only if the last byte and close both succeeded and the path is free.
	std::string temporary = output.string() + ".tmp.XXXXXX";
	int fd = ::mkstemp( temporary.data() );
	if ( fd < 0 )
		throw std::system_error( errno, std::generic_category(), "Create lighting atlas" );
	try {
		Atlas::Hash hash;
		auto write = [&]( const void* data, size_t size ) {
			hash.add( data, size );
			auto cursor = static_cast<const unsigned char*>( data );
			while ( size ) {
				const auto n = ::write( fd, cursor, size );
				if ( n < 0 && errno == EINTR )
					continue;
				if ( n <= 0 )
					throw std::system_error( n < 0 ? errno : EIO, std::generic_category(),
											 "Write lighting atlas" );
				cursor += n;
				size -= n;
			}
		};
		const Atlas::Header header{ Atlas::version,
									Width,
									Height,
									PitchCm,
									Atlas::samples,
									uint32_t( atlas.named.size() ),
									uint32_t( atlas.entries.size() - atlas.named.size() ) };
		write( &header, sizeof header );
		write( City::source.uuid.bytes.data(), City::source.uuid.bytes.size() );
		for ( bool named : { true, false } )
			for ( const auto& [at, record] : atlas.entries ) {
				if ( named != atlas.named.contains( at ) )
					continue;
				write( &at, sizeof at );
				write( record.source.data(), record.source.size() );
				if ( named )
					write( record.field.data(), Atlas::fieldBytes );
			}
		const auto footer = hash.finish();
		write( footer.data(), footer.size() );
		if ( ::close( std::exchange( fd, -1 ) ) < 0 )
			throw std::system_error( errno, std::generic_category(), "Close lighting atlas" );
		if ( ::renamex_np( temporary.c_str(), output.c_str(), RENAME_EXCL ) < 0 )
			throw std::system_error( errno, std::generic_category(), "Publish lighting atlas" );
	} catch ( ... ) {
		if ( fd >= 0 )
			::close( fd );
		::unlink( temporary.c_str() );
		throw;
	}
}
} // namespace orra::bake
