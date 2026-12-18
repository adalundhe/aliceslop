#pragma once
// Cold path for reviewed dry sections. This interface never opens files,
// guesses the seat of a layer or claims that a texture page is resident.
#include "Engine/Core/Config.hpp"
#include "Engine/Core/Resource.hpp"
#include "Engine/Materials/MaterialTraits.hpp"
#include "Engine/Persistence/Frontier/Sha256.hpp"
#include "Game/Environment/StockBook.hpp"
#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <set>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace orra::construction {
using Digest = stockroom::Digest;
using Bytes = std::span<const uint8_t>;

struct Plan {
	std::string_view name, json, expectedSHA256;
};

struct Source {
	std::string name;
	Digest digest{};
	uint32_t count{};
	bool operator==( const Source& ) const = default;
};

struct Layer {
	std::string role;
	Uuid uuid{};
	uint32_t ordinal{}; // contact order from support to viewed side
	std::optional<double> thicknessM;
	Digest scene{}, registration{};
	bool operator==( const Layer& ) const = default;
};

struct Recipe {
	std::string key, role, face, process, evidence;
	std::optional<std::string> draft, finish, scope, limit;
	std::vector<Layer> layers;
	uint32_t source{}; // index into Catalogue::sources()
	bool operator==( const Recipe& ) const = default;
};

namespace detail {
using Hash = ::engine::persistence::frontier::Sha256;
using Reader = ::engine::core::ConfigReader;
using Object = ::engine::core::ConfigObject;
using Value = ::engine::core::ConfigValue;
// These limits are for the wire format, not for a physical solver.
constexpr uint32_t countLimit = ( 1u << 20 ) - 1u;
constexpr uint32_t sourceLimit = 65535u;
constexpr uint32_t depthLimit = 65535u;
constexpr uint32_t textLimit = 65535u;

inline void require( bool value, std::string_view what ) {
	if ( !value )
		throw std::invalid_argument( "Construction: " + std::string( what ) );
}

inline bool token( std::string_view s, bool numericDraft = false ) {
	const auto letter = []( char c ) { return ( c >= 'a' && c <= 'z' ) || ( c >= 'A' && c <= 'Z' ); };
	if ( s.empty() || s.size() > 255u || ( !letter( s.front() ) &&
		 !( numericDraft && s.front() >= '0' && s.front() <= '9' ) ) )
		return false;
	for ( const char c : s )
		if ( !letter( c ) && !( c >= '0' && c <= '9' ) && c != '_' && c != '-' )
			return false;
	return true;
}

// JSON escapes have already been expanded by ConfigReader. The binary reader
// is held to the same UTF-8 requirement, including shortest-form scalars.
inline bool prose( std::string_view s ) {
	if ( s.empty() || s.size() > textLimit )
		return false;
	bool ink = false;
	for ( size_t i = 0; i < s.size(); ) {
		const auto lead = uint8_t( s[i++] );
		if ( lead < 128 ) {
			if ( lead < 32 || lead == 127 )
				return false;
			ink |= lead != 32;
			continue;
		}
		if ( lead < 0xc2 || lead > 0xf4 )
			return false;
		const unsigned n = lead < 0xe0 ? 1u : lead < 0xf0 ? 2u : 3u;
		if ( s.size() - i < n )
			return false;
		uint32_t point = lead & ( 0x3fu >> n );
		for ( unsigned j = 0; j < n; ++j ) {
			const auto octet = uint8_t( s[i++] );
			if ( ( octet & 0xc0 ) != 0x80 )
				return false;
			point = ( point << 6 ) | ( octet & 63u );
		}
		if ( ( n == 2 && point < 0x800 ) || ( n == 3 && point < 0x10000 ) ||
			 ( point >= 0xd800 && point <= 0xdfff ) || point > 0x10ffff )
			return false;
		ink = true;
	}
	return ink;
}

inline Digest stockFingerprint( const stockroom::Book& book ) {
	// STK1 already validates padding, channel count, sorted identities and
	// little-endian layout. Bind the whole typed body, including physical
	// chart spans and the distinction between an absent and a zero property.
	const auto records = book.all();
	return Hash::hash( { reinterpret_cast<const uint8_t*>( records.data() ), records.size_bytes() } );
}

inline void bind( Layer& layer, const stockroom::Book& book ) {
	const auto* s = book.find( layer.uuid );
	require( s && s->chart.section == stockroom::Section::SurfaceHeight,
			 "unregistered layer or optical path offered as solid stock" );
	layer.scene = s->scene;
	layer.registration = s->registration;
}
} // namespace detail

inline Uuid fromUuid( std::string_view text ) {
	Uuid id{};
	detail::require( text.find_first_of( "ABCDEF" ) == std::string_view::npos &&
					 ::engine::materials::detail::parseUuidString( text, id ) && bool( id ),
					 "expected a canonical nonzero stock UUID" );
	return id;
}

inline std::string hexDigest( const Digest& d ) {
	constexpr char digits[] = "0123456789abcdef";
	std::string result;
	result.reserve( d.size() * 2 );
	for ( auto b : d ) {
		result.push_back( digits[b >> 4] );
		result.push_back( digits[b & 15u] );
	}
	return result;
}

class Catalogue {
	Digest stock_{};
	std::vector<Source> sources_;
	std::vector<Recipe> rows_;
	uint32_t layers_{};

	Catalogue() = default;
	void validate() const;
	void append( const stockroom::Book&, const Plan&, std::set<Digest>& );
public:
	// Inputs are borrowed only while compiling. No JSON, Kit, Maya, Book or
	// filesystem object is retained. Throws before returning any partial set.
	[[nodiscard]] static Catalogue compile( const stockroom::Book&, std::span<const Plan> );
	[[nodiscard]] static Catalogue read( const stockroom::Book&, Bytes, std::string_view expectedPayloadSHA256 );
	[[nodiscard]] std::vector<uint8_t> encode() const;
	[[nodiscard]] std::span<const Recipe> all() const noexcept { return rows_; }
	[[nodiscard]] std::span<const Source> sources() const noexcept { return sources_; }
	[[nodiscard]] uint32_t layerCount() const noexcept { return layers_; }
	[[nodiscard]] const Digest& stockDigest() const noexcept { return stock_; }

	[[nodiscard]] const Recipe* find( std::string_view key ) const noexcept {
		const auto it = std::lower_bound( rows_.begin(), rows_.end(), key,
			[]( const Recipe& r, std::string_view k ) { return r.key < k; } );
		return it != rows_.end() && it->key == key ? &*it : nullptr;
	}
	[[nodiscard]] const Layer* resolve( std::string_view key, size_t ordinal, Uuid id ) const noexcept {
		const Recipe* r = find( key );
		if ( !r || ordinal >= r->layers.size() || r->layers[ordinal].uuid != id )
			return nullptr;
		return &r->layers[ordinal];
	}
	bool operator==( const Catalogue& ) const = default;
};

inline void Catalogue::validate() const {
	using detail::require;
	require( !sources_.empty() && sources_.size() <= detail::sourceLimit &&
			 !rows_.empty() && rows_.size() <= detail::countLimit &&
			 layers_ >= rows_.size() && layers_ <= detail::countLimit, "invalid census" );
	std::string_view prior;
	std::vector<uint32_t> counts( sources_.size() );
	for ( const auto& src : sources_ ) {
		require( detail::token( src.name ) && src.name > prior && src.digest != Digest{} &&
				 src.count > 0 && src.count <= rows_.size(), "invalid source order or count" );
		prior = src.name;
	}
	prior = {};
	size_t total = 0;
	for ( const auto& r : rows_ ) {
		require( detail::token( r.key ) && r.key > prior, "duplicate or unordered recipe" );
		prior = r.key;
		require( r.source < counts.size(), "missing source" );
		++counts[r.source];
		require( detail::token( r.role ) && detail::token( r.face ) &&
				 detail::prose( r.process ) && detail::prose( r.evidence ), "invalid recipe terms" );
		require( bool( r.draft ) == bool( r.finish ) && bool( r.scope ) == bool( r.limit ),
				 "incomplete textile or assembly metadata" );
		if ( r.draft )
			require( detail::token( *r.draft, true ) && detail::token( *r.finish ), "invalid textile terms" );
		if ( r.scope )
			require( detail::token( *r.scope ) && detail::prose( *r.limit ), "invalid scope or limits" );
		require( !r.layers.empty() && r.layers.size() <= detail::depthLimit, "invalid section depth" );
		total += r.layers.size();
		std::vector<std::string_view> roles;
		roles.reserve( r.layers.size() );
		for ( const auto& layer : r.layers ) {
			require( layer.ordinal == roles.size() && detail::token( layer.role ) &&
					 bool( layer.uuid ) && layer.scene != Digest{} && layer.registration != Digest{},
					 "incomplete or reordered layer" );
			if ( layer.thicknessM )
				require( std::isfinite( *layer.thicknessM ) && *layer.thicknessM > 0.,
						 "nonpositive declared gauge" );
			roles.push_back( layer.role );
		}
		std::sort( roles.begin(), roles.end() );
		require( std::adjacent_find( roles.begin(), roles.end() ) == roles.end(),
				 "ambiguous role within section" );
	}
	require( total == layers_, "inconsistent layer census" );
	for ( size_t i = 0; i < counts.size(); ++i )
		require( counts[i] == sources_[i].count, "inconsistent plan census" );
}
} // namespace orra::construction

#include "SectionSource.inl"
#include "SectionPacket.inl"
