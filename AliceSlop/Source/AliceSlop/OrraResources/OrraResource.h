#pragma once
#include <array>
#include <bit>
#include <compare>
#include <cstddef>
#include <cstdint>
#include <span>
#include <cstdlib>
#include <stdexcept>
#include <utility>

namespace orra {
namespace resources {
[[noreturn]] inline void invalid( const char* why ) {
#if defined( __cpp_exceptions )
	throw std::invalid_argument( why );
#else
	(void)why;
	std::abort();
#endif
}
} // namespace resources
struct Uuid {
	std::array<uint8_t, 16> bytes;
	constexpr auto operator<=>( const Uuid& ) const = default;
	constexpr explicit operator bool() const { return bytes != std::array<uint8_t, 16>{}; }
};
static_assert( sizeof( Uuid ) == 16 );

template <class Data> struct Resource {
	const Uuid uuid;
	const Data data;
};

// Keyed choices have no cursor. A placement's traits survive changes to the
// streaming order, worker count, handle generation, mesh LOD or other traits.
// Never use this key in place of the authored identity or the entity handle.
class Variation {
	uint64_t key;
	explicit constexpr Variation( uint64_t value ) : key( value ) {}
	// Bijective finalizer (Stafford mix13). All arithmetic here is unsigned.
	static constexpr uint64_t mix( uint64_t n ) {
		n = ( n ^ ( n >> 30 ) ) * 0xbf58476d1ce4e5b9ULL;
		n = ( n ^ ( n >> 27 ) ) * 0x94d049bb133111ebULL;
		return n ^ ( n >> 31 );
	}
	static constexpr uint64_t limb( Uuid id, unsigned offset ) {
		uint64_t result = 0;
		for ( unsigned k = offset; k < offset + 8; ++k )
			result = ( result << 8 ) | id.bytes[k];
		return result;
	}
	constexpr uint64_t stream( uint64_t feature, uint64_t event ) const { return mix( key ^ feature ) + event; }

public:
	static constexpr Variation at( Uuid resource, uint64_t worldSeed, uint64_t owner, uint64_t authoredKey ) {
		if ( !resource )
			::orra::resources::invalid( "variant requires a named resource" );
		auto base = mix( limb( resource, 0 ) ^ 0x6a09e667f3bcc909ULL );
		base = mix( base + limb( resource, 8 ) );
		return Variation( mix( mix( mix( base ^ worldSeed ) + owner ) ^ authoredKey ) );
	}
	constexpr Variation part( uint64_t subkey ) const {
		return subkey ? Variation( mix( key + subkey ) ) : *this;
	}
	// Feature is a stable authored tag, event zero selects the as-made trait.
	constexpr uint32_t word( uint64_t feature, uint64_t event = 0 ) const {
		return uint32_t( mix( stream( feature, event ) ) >> 32 );
	}
	constexpr float unit( uint64_t feature, uint64_t event = 0 ) const {
		return float( word( feature, event ) >> 8 ) * 0x1p-24f;
	}
	constexpr uint32_t pick( uint64_t feature, uint32_t count, uint64_t event = 0 ) const {
		if ( !count )
			::orra::resources::invalid( "empty variant set" );
		// Multiply-high range reduction with rejection of the incomplete bucket.
		// Retries change only the local proposal, never the next feature.
		uint64_t proposal = stream( feature, event );
		for ( ;; proposal += 0x9e3779b97f4a7c15ULL ) {
			const uint64_t product = ( mix( proposal ) >> 32 ) * count;
			const auto low = uint32_t( product );
			if ( low >= count || low >= uint32_t( 0 - count ) % count )
				return uint32_t( product >> 32 );
		}
	}
	constexpr auto operator<=>( const Variation& ) const = default;
};

namespace resources {
struct CommonVariant {};
struct NoMutation {};
} // namespace resources

// Variant records identity-dependent choices. Mutation records changes
// owned by this specific instance, even across reloads of its resource.
template <class Data, class State, class Variant = resources::CommonVariant,
		  class Mutation = resources::NoMutation>
struct Instance {
	const Resource<Data>* base;
	State state;
	[[no_unique_address]] Variant variant;
	[[no_unique_address]] Mutation mutation;
	constexpr Instance( const Resource<Data>* resource, State value = {}, Variant traits = {},
						Mutation history = {} )
		: base( resource ), state( std::move( value ) ), variant( std::move( traits ) ),
		  mutation( std::move( history ) ) {
		if ( !base || !base->uuid )
			::orra::resources::invalid( "instance requires a named resource" );
	}
};

namespace resources {
// Portable ORR1 payloads use canonical UUID byte order followed by tightly
// packed little-endian fields. Never use host struct padding as a disk ABI.
class Reader {
	std::span<const uint8_t> bytes;
	size_t cursor = 0;

public:
	explicit constexpr Reader( std::span<const uint8_t> block ) : bytes( block ) {}
	constexpr uint8_t next() {
		if ( cursor >= bytes.size() )
			::orra::resources::invalid( "truncated resource" );
		return bytes[cursor++];
	}
	constexpr uint32_t u32() {
		uint32_t u = 0;
		for ( unsigned n = 0; n < 32; n += 8 )
			u |= uint32_t( next() ) << n;
		return u;
	}
	constexpr int32_t i32() { return std::bit_cast<int32_t>( u32() ); }
	constexpr float scalar() {
		auto u = u32();
		if ( ( u & 0x7f800000u ) == 0x7f800000u )
			::orra::resources::invalid( "nonfinite resource field" );
		return std::bit_cast<float>( u );
	}
	constexpr bool flag() {
		auto b = next();
		if ( b > 1 )
			::orra::resources::invalid( "invalid resource flag" );
		return b != 0;
	}
	constexpr Uuid uuid() {
		Uuid key{};
		for ( auto& b : key.bytes )
			b = next();
		if ( !key )
			::orra::resources::invalid( "nil resource UUID" );
		return key;
	}
	constexpr bool done() const { return cursor == bytes.size(); }
};

inline constexpr size_t header = 32;
constexpr uint32_t checksum( std::span<const uint8_t> bytes ) {
	uint32_t crc = 0xffffffffu;
	for ( uint8_t b : bytes ) {
		crc ^= b;
		for ( int i = 0; i < 8; ++i )
			crc = ( crc >> 1 ) ^ ( ( 0u - ( crc & 1u ) ) & 0xedb88320u );
	}
	return ~crc;
}
constexpr bool valid( std::span<const uint8_t> file, Uuid schema, uint32_t count, uint32_t stride ) {
	if ( !count || stride < 16 || file.size() != header + size_t( count ) * stride + 4 )
		return false;
	Reader input( file );
	if ( input.u32() != 0x3152524f || input.u32() != count || input.u32() != stride || input.u32() != 1 )
		return false;
	for ( auto b : schema.bytes )
		if ( input.next() != b )
			return false;
	return checksum( file.first( file.size() - 4 ) ) == Reader( file.last( 4 ) ).u32();
}
} // namespace resources
} // namespace orra
