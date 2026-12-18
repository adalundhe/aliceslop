#pragma once
#include "Game/City/City.hpp"
#include "Game/Lighting/Bake/Bounce.h"
#include <CommonCrypto/CommonDigest.h>
#include <array>
#include <bit>
#include <filesystem>
#include <fstream>
#include <map>
#include <set>
#include <stdexcept>
#include <string>

// Offline radiance data is immutable. Load and check once before play.
// The streaming path only accesses memory, including on a guard tile.
namespace orra::bake {
using Texel = _Float16 __attribute__( ( ext_vector_type( 4 ) ) );
using Volume = std::vector<Texel>;
static_assert( sizeof( Texel ) == 8 && std::endian::native == std::endian::little );

class Atlas {
public:
	static constexpr unsigned limit = 32, samples = 3072;
	explicit Atlas( const std::filesystem::path& path ) {
		const size_t length = std::filesystem::file_size( path );
		if ( !std::filesystem::is_regular_file( path ) || length > bytesFor( limit, 8 * limit ) )
			throw std::runtime_error( "Lighting atlas is not a bounded regular file" );
		std::ifstream input( path, std::ios::binary );
		Hash hash;
		auto read = [&]( void* data, size_t n ) {
			if ( !input.read( static_cast<char*>( data ), n ) )
				throw std::runtime_error( "Truncated lighting atlas" );
			hash.add( data, n );
		};
		Header header{};
		read( &header, sizeof header );
		const auto [tag, side, levels, pitch, paths, sites, guards] = header;
		if ( tag != version )
			throw std::runtime_error( "Lighting atlas revision mismatch, regenerate with BakeDistricts" );
		if ( side != Width || levels != Height || pitch != PitchCm || paths != samples || !sites ||
			 sites > limit || guards > 8 * sites || length != bytesFor( sites, guards ) )
			throw std::runtime_error( "Invalid lighting atlas layout" );
		// Reject a foreign world before allocating any volume. Recheck the
		// binding inside every named and guard digest when its source is used.
		Uuid source{};
		read( source.bytes.data(), source.bytes.size() );
		if ( source != City::source.uuid )
			throw std::runtime_error( "Lighting atlas city resource mismatch" );
		for ( unsigned i = 0; i < sites + guards; ++i ) {
			Site at{};
			read( &at, sizeof at );
			if ( !legal( at ) || entries.contains( at ) )
				throw std::runtime_error( "Invalid or duplicate atlas district" );
			auto& record = entries[at];
			read( record.source.data(), record.source.size() );
			if ( i >= sites )
				continue;
			named.insert( at );
			record.field.resize( voxels );
			read( record.field.data(), fieldBytes );
			for ( auto texel : record.field ) {
				const V4 f = __builtin_convertvector( texel, V4 );
				if ( !simd_all( f.xyz >= 0.f ) || !std::isfinite( simd_reduce_add( f ) ) ||
					 std::abs( f.w ) > 1.002f * simd_dot( f.xyz, V3{ .2126f, .7152f, .0722f } ) + 1.e-7f )
					throw std::runtime_error( "Invalid atlas radiance" );
			}
		}
		const auto covered = coverage();
		for ( const auto& at : covered )
			if ( !entries.contains( at ) )
				throw std::runtime_error( "Missing lighting atlas guard district" );
		if ( covered.size() != entries.size() )
			throw std::runtime_error( "Unexpected lighting atlas guard district" );
		const auto computed = hash.finish();
		Digest expected;
		read( expected.data(), expected.size() );
		if ( computed != expected || input.peek() != std::char_traits<char>::eof() )
			throw std::runtime_error( "Lighting atlas checksum or end mismatch" );
		// Shot receipts identify every byte, including the integrity footer.
		checksum = hash.finish();
	}
	bool contains( V3 origin ) const { return named.contains( site( origin ) ); }
	size_t bytes() const { return bytesFor( named.size(), entries.size() - named.size() ); }
	std::string digest() const {
		constexpr char hex[] = "0123456789abcdef";
		std::string result;
		for ( auto byte : checksum ) {
			result += hex[byte >> 4];
			result += hex[byte & 15];
		}
		return result;
	}

private:
	friend class Cache;
	friend void publish( const std::filesystem::path&, std::span<const V3> );
	Atlas() = default;
	// ORB4. Advance the revision for a change in the source binding,
	// sampling, transfer or reconstruction. Sizes are 32-bit LE words.
	static constexpr uint32_t version = 0x3442524f;
	static_assert( City::source.uuid && City::source.uuid == StaticTile::source.uuid );
	static constexpr int stepCm = int( City::block ) / 2, edge = stepCm / PitchCm;
	static constexpr int stepMetres = stepCm / StaticTile::centimetres;
	static_assert( stepMetres > 0 && stepMetres * StaticTile::centimetres == stepCm );
	static constexpr size_t voxels = Width * Width * Height, fieldBytes = voxels * sizeof( Texel );
	using Header = std::array<uint32_t, 7>;
	// Signed world metres. A legal district can lie on the upper city
	// boundary even though the half-open grid has no cell beyond it.
	using Site = std::array<int32_t, 2>;
	static_assert( sizeof( Site ) == 8 && sizeof( Header ) == 28 );
	using Digest = std::array<unsigned char, CC_SHA256_DIGEST_LENGTH>;
	struct Hash {
		CC_SHA256_CTX state;
		Hash() { CC_SHA256_Init( &state ); }
		void add( const void* data, size_t n ) {
			if ( n > UINT32_MAX )
				throw std::length_error( "Lighting digest size" );
			CC_SHA256_Update( &state, data, CC_LONG( n ) );
		}
		Digest finish() const {
			Digest digest{};
			auto copy = state;
			CC_SHA256_Final( digest.data(), &copy );
			return digest;
		}
	};
	static Digest signature( Site site, const Digest& transfer ) {
		// Hash canonical UUID octets, two signed LE metre coordinates and
		// the full effective transfer digest. No platform object layout.
		Hash hash;
		hash.add( City::source.uuid.bytes.data(), City::source.uuid.bytes.size() );
		hash.add( site.data(), sizeof( site ) );
		hash.add( transfer.data(), transfer.size() );
		return hash.finish();
	}
	struct Record {
		Digest source;
		Volume field;
	};
	std::set<Site> named;
	std::map<Site, Record> entries;
	Digest checksum{};
	static size_t bytesFor( size_t sites, size_t guards ) {
		return sizeof( Header ) + City::source.uuid.bytes.size() +
			   ( sites + guards ) * ( sizeof( Site ) + sizeof( Digest ) ) + sites * fieldBytes +
			   sizeof( Digest );
	}
	static Site offset( Site at, int dx, int dy ) {
		return { at[0] + dx * stepMetres, at[1] + dy * stepMetres };
	}
	static bool legal( Site at ) {
		return at[0] >= -StaticTile::halfWidth && at[0] <= StaticTile::halfWidth &&
			   at[1] >= -StaticTile::halfDepth && at[1] <= StaticTile::halfDepth && at[0] % stepMetres == 0 &&
			   at[1] % stepMetres == 0;
	}
	static Site site( V3 origin ) {
		if ( !simd_all( simd_abs( origin ) <= V3{ City::width * .5f, City::depth * .5f, 0.f } ) ||
			 fmodf( origin.x, stepCm ) || fmodf( origin.y, stepCm ) )
			throw std::invalid_argument( "Expected a half-block lighting origin" );
		const auto key = StaticTile::at( origin.xy );
		return { key.x, key.y };
	}
	std::set<Site> coverage() const {
		std::set<Site> result;
		for ( const auto& centre : named )
			for ( int y = -1; y <= 1; ++y )
				for ( int x = -1; x <= 1; ++x ) {
					const Site at = offset( centre, x, y );
					if ( legal( at ) )
						result.insert( at );
				}
		return result;
	}

	// The central half-block belongs to its offline solve in every
	// neighbouring window. A guard stores only an input digest and
	// receives exactly the same texels when entering in either direction.
	void copyNeighbours( Site target, Volume& field ) const {
		static_assert( edge % 2 == 0 && 3 * edge <= Width );
		constexpr int first = ( Width - edge ) / 2;
		for ( int dy = -1; dy <= 1; ++dy )
			for ( int dx = -1; dx <= 1; ++dx ) {
				if ( dx == 0 && dy == 0 )
					continue;
				const Site owner = offset( target, dx, dy );
				if ( !named.contains( owner ) )
					continue;
				const Volume& source = entries.at( owner ).field;
				for ( int z = 0; z < Height; ++z )
					for ( int y = first; y < first + edge; ++y ) {
						const int row = first + Width * ( y + z * Width );
						std::copy_n( source.data() + row, edge,
									 field.data() + ( row + edge * ( dx + Width * dy ) ) );
					}
			}
	}
};
} // namespace orra::bake
