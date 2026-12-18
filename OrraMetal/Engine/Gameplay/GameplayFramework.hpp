#pragma once

#include "Engine/Core/Config.hpp"
#include "Engine/Core/CoreFile.hpp"
#include "Engine/Core/EventBus.hpp"
#include "Engine/Core/FlatHashMap.hpp"
#include "Engine/Core/Effect.hpp"
#include "Engine/Core/Entity.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <functional>
#include <limits>
#include <memory>
#include <simd/simd.h>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#if defined( __ARM_NEON ) || defined( __aarch64__ )
#include <arm_neon.h>
#endif

namespace engine::gameplay {

using engine::core::Uuid;
using engine::ecs::Entity;
using engine::ecs::Registry;

// ============================================================================
// Reusable Gameplay Framework Primitives
//
// 1. Hierarchical Gameplay Tags (compile-time FNV-1a + O(1) bitset ancestors)
// 2. Composable Attribute & Timed Modifier Engine (with fx::Effect events)
// 3. Spatial Trigger Volumes (4-wide NEON broadphase + hysteresis Enter/Stay/Exit)
// 4. Decima-Style Archetype Prefab Spawner (immutable PrefabResource + overrides)
// ============================================================================

enum class GameplayError : uint8_t {
	InvalidTagPath,
	TagCapacityExhausted,
	TagDepthExceeded,
	TagNotFound,
	DuplicatePrefab,
	PrefabNotFound,
	InvalidEntity,
	AttributeOutOfRange,
	ModifierCapacityExhausted,
};

struct GameplayFrameworkConfig {
	size_t initialTagReserve = 128u;
	size_t initialTriggerVolumes = 64u;
	size_t initialActiveTriggerPairs = 512u;
	size_t initialPrefabReserve = 64u;
	float attributeChangeEpsilon = 1e-6f;
	size_t maxRegisteredTags = 512u;
	size_t maxAttributes = 32u;
	size_t maxModifiersPerSet = 64u;

	[[nodiscard]] static engine::core::ConfigResult<GameplayFrameworkConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		GameplayFrameworkConfig cfg{};
		cfg.initialTagReserve = static_cast<size_t>( r.requireInt64( "initial_tag_reserve", 16, 65534 ) );
		cfg.initialTriggerVolumes =
			static_cast<size_t>( r.requireInt64( "initial_trigger_volumes", 8, 1048576 ) );
		cfg.initialActiveTriggerPairs =
			static_cast<size_t>( r.requireInt64( "initial_active_trigger_pairs", 16, 4194304 ) );
		cfg.initialPrefabReserve =
			static_cast<size_t>( r.requireInt64( "initial_prefab_reserve", 8, 1048576 ) );
		cfg.attributeChangeEpsilon = r.requireFloat( "attribute_change_epsilon", 1e-9f, 1.0f );
		if ( obj.contains( "max_registered_tags" ) )
			cfg.maxRegisteredTags = static_cast<size_t>( r.requireUint( "max_registered_tags", 64u, 65534u ) );
		if ( obj.contains( "max_attributes" ) )
			cfg.maxAttributes = static_cast<size_t>( r.requireUint( "max_attributes", 1u, 65534u ) );
		if ( obj.contains( "max_modifiers_per_set" ) )
			cfg.maxModifiersPerSet =
				static_cast<size_t>( r.requireUint( "max_modifiers_per_set", 1u, 65536u ) );
		if ( auto st = r.finishStrict(); !st )
			return engine::core::configErr<GameplayFrameworkConfig>( std::move( st ).error() );
		return engine::core::configOk<GameplayFrameworkConfig>( std::move( cfg ) );
	}

	[[nodiscard]] static engine::core::ConfigResult<const GameplayFrameworkConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<GameplayFrameworkConfig>( "Gameplay/GameplayFramework" );
	}
};

// ============================================================================
// 1. Hierarchical Gameplay Tags
// ============================================================================

constexpr uint64_t fnv1a64( std::string_view text ) noexcept {
	uint64_t h = 14695981039346656037ull;
	for ( char c : text ) {
		h ^= uint8_t( c );
		h *= 1099511628211ull;
	}
	return h;
}

// Compile-time hierarchical tag value carrying exact + ancestor prefix hashes.
struct GameplayTag {
	static constexpr size_t kMaxDepth = 16u;
	uint64_t hash = 0;
	std::array<uint64_t, kMaxDepth> ancestorHashes{};
	uint8_t depth = 0;

	constexpr explicit operator bool() const noexcept { return hash != 0 && depth > 0; }
	constexpr bool operator==( const GameplayTag& rhs ) const noexcept { return hash == rhs.hash; }

	static constexpr GameplayTag fromPath( std::string_view path ) noexcept {
		GameplayTag out{};
		if ( path.empty() )
			return out;
		uint64_t h = 14695981039346656037ull;
		size_t segStart = 0;
		for ( size_t i = 0; i <= path.size(); ++i ) {
			const bool atEnd = ( i == path.size() );
			if ( atEnd || path[i] == '.' ) {
				if ( i == segStart || out.depth >= kMaxDepth )
					return GameplayTag{}; // malformed empty segment or excessive nesting
				out.ancestorHashes[out.depth++] = h;
				if ( !atEnd ) {
					h ^= uint8_t( '.' );
					h *= 1099511628211ull;
					segStart = i + 1u;
				}
			} else {
				h ^= uint8_t( path[i] );
				h *= 1099511628211ull;
			}
		}
		out.hash = out.ancestorHashes[out.depth - 1u];
		return out;
	}

	// O(1) compile-time or runtime prefix match:
	// "Combat.State.Parrying"_gtag.matches("Combat.State"_gtag) == true!
	constexpr bool matches( GameplayTag ancestorOrSelf ) const noexcept {
		if ( !ancestorOrSelf || depth < ancestorOrSelf.depth )
			return false;
		return ancestorHashes[ancestorOrSelf.depth - 1u] == ancestorOrSelf.hash;
	}
};

inline namespace literals {
constexpr GameplayTag operator""_gtag( const char* s, size_t len ) noexcept {
	return GameplayTag::fromPath( std::string_view( s, len ) );
}
} // namespace literals

inline constexpr uint16_t kInvalidTagBit = 0xFFFFu;
inline constexpr size_t kMaxRegisteredTags = 512u; // 8 x uint64_t = 64 bytes

// Compact inline 512-bit tag bitmask with lazy dynamic overflow up to 65,534 tags.
// Zero heap allocations on the < 512 inline fast path (overflowWords == nullptr).
struct TagBitset {
	static constexpr size_t kWords = kMaxRegisteredTags / 64u;
	std::array<uint64_t, kWords> words{};
	std::unique_ptr<std::vector<uint64_t>> overflowWords{};

	TagBitset() = default;
	TagBitset( const TagBitset& o )
		: words( o.words ), overflowWords( ( o.overflowWords && !o.overflowWords->empty() )
											   ? std::make_unique<std::vector<uint64_t>>( *o.overflowWords )
											   : nullptr ) {}
	TagBitset& operator=( const TagBitset& o ) {
		if ( this != &o ) {
			words = o.words;
			if ( o.overflowWords && !o.overflowWords->empty() ) {
				if ( overflowWords )
					*overflowWords = *o.overflowWords;
				else
					overflowWords = std::make_unique<std::vector<uint64_t>>( *o.overflowWords );
			} else {
				overflowWords.reset();
			}
		}
		return *this;
	}
	TagBitset( TagBitset&& ) noexcept = default;
	TagBitset& operator=( TagBitset&& ) noexcept = default;

	void trimOverflow() noexcept {
		if ( !overflowWords )
			return;
		while ( !overflowWords->empty() && overflowWords->back() == 0ull )
			overflowWords->pop_back();
		if ( overflowWords->empty() )
			overflowWords.reset();
	}

	void set( uint16_t bit ) {
		if ( bit < kMaxRegisteredTags ) {
			words[bit >> 6u] |= ( uint64_t( 1 ) << ( bit & 63u ) );
			return;
		}
		if ( bit >= kInvalidTagBit )
			return;
		const size_t ovWord = ( size_t( bit ) - kMaxRegisteredTags ) >> 6u;
		if ( !overflowWords )
			overflowWords = std::make_unique<std::vector<uint64_t>>();
		if ( overflowWords->size() <= ovWord )
			overflowWords->resize( ovWord + 1u, 0ull );
		( *overflowWords )[ovWord] |= ( uint64_t( 1 ) << ( bit & 63u ) );
	}
	void clear( uint16_t bit ) noexcept {
		if ( bit < kMaxRegisteredTags ) {
			words[bit >> 6u] &= ~( uint64_t( 1 ) << ( bit & 63u ) );
			return;
		}
		if ( bit >= kInvalidTagBit || !overflowWords )
			return;
		const size_t ovWord = ( size_t( bit ) - kMaxRegisteredTags ) >> 6u;
		if ( ovWord < overflowWords->size() ) {
			( *overflowWords )[ovWord] &= ~( uint64_t( 1 ) << ( bit & 63u ) );
			trimOverflow();
		}
	}
	bool test( uint16_t bit ) const noexcept {
		if ( bit < kMaxRegisteredTags )
			return ( ( words[bit >> 6u] >> ( bit & 63u ) ) & 1u ) != 0u;
		if ( bit >= kInvalidTagBit || !overflowWords )
			return false;
		const size_t ovWord = ( size_t( bit ) - kMaxRegisteredTags ) >> 6u;
		return ovWord < overflowWords->size() && ( ( ( *overflowWords )[ovWord] >> ( bit & 63u ) ) & 1u ) != 0u;
	}
	void clearAll() noexcept {
		words.fill( 0ull );
		overflowWords.reset();
	}
	bool empty() const noexcept {
		uint64_t acc = 0;
		for ( uint64_t w : words )
			acc |= w;
		if ( acc != 0ull )
			return false;
		if ( overflowWords ) {
			for ( uint64_t w : *overflowWords )
				acc |= w;
		}
		return acc == 0ull;
	}
	void orWith( const TagBitset& other ) {
		for ( size_t i = 0; i < kWords; ++i )
			words[i] |= other.words[i];
		if ( other.overflowWords && !other.overflowWords->empty() ) {
			if ( !overflowWords )
				overflowWords = std::make_unique<std::vector<uint64_t>>( *other.overflowWords );
			else {
				if ( overflowWords->size() < other.overflowWords->size() )
					overflowWords->resize( other.overflowWords->size(), 0ull );
				for ( size_t i = 0; i < other.overflowWords->size(); ++i )
					( *overflowWords )[i] |= ( *other.overflowWords )[i];
			}
		}
	}
	bool containsAll( const TagBitset& required ) const noexcept {
		for ( size_t i = 0; i < kWords; ++i ) {
			if ( ( words[i] & required.words[i] ) != required.words[i] )
				return false;
		}
		if ( required.overflowWords ) {
			const size_t reqN = required.overflowWords->size();
			const size_t myN = overflowWords ? overflowWords->size() : 0u;
			for ( size_t i = 0; i < reqN; ++i ) {
				const uint64_t rw = ( *required.overflowWords )[i];
				if ( rw == 0ull )
					continue;
				const uint64_t mw = i < myN ? ( *overflowWords )[i] : 0ull;
				if ( ( mw & rw ) != rw )
					return false;
			}
		}
		return true;
	}
	bool intersects( const TagBitset& other ) const noexcept {
		uint64_t acc = 0;
		for ( size_t i = 0; i < kWords; ++i )
			acc |= ( words[i] & other.words[i] );
		if ( acc != 0ull )
			return true;
		if ( overflowWords && other.overflowWords ) {
			const size_t n = std::min( overflowWords->size(), other.overflowWords->size() );
			for ( size_t i = 0; i < n; ++i )
				acc |= ( ( *overflowWords )[i] & ( *other.overflowWords )[i] );
		}
		return acc != 0ull;
	}
	uint32_t popcount() const noexcept {
		uint32_t c = 0;
		for ( uint64_t w : words )
			c += uint32_t( std::popcount( w ) );
		if ( overflowWords ) {
			for ( uint64_t w : *overflowWords )
				c += uint32_t( std::popcount( w ) );
		}
		return c;
	}
	template <class Fn> void forEachSetBit( Fn&& fn ) const {
		for ( size_t w = 0u; w < kWords; ++w ) {
			uint64_t bits = words[w];
			while ( bits != 0ull ) {
				const uint16_t bit = uint16_t( ( w << 6u ) + size_t( std::countr_zero( bits ) ) );
				bits &= bits - 1ull;
				fn( bit );
			}
		}
		if ( overflowWords ) {
			for ( size_t w = 0u; w < overflowWords->size(); ++w ) {
				uint64_t bits = ( *overflowWords )[w];
				while ( bits != 0ull ) {
					const uint16_t bit =
						uint16_t( kMaxRegisteredTags + ( w << 6u ) + size_t( std::countr_zero( bits ) ) );
					bits &= bits - 1ull;
					fn( bit );
				}
			}
		}
	}
	bool operator==( const TagBitset& other ) const noexcept {
		if ( words != other.words )
			return false;
		const size_t nA = overflowWords ? overflowWords->size() : 0u;
		const size_t nB = other.overflowWords ? other.overflowWords->size() : 0u;
		const size_t nMax = std::max( nA, nB );
		for ( size_t i = 0u; i < nMax; ++i ) {
			const uint64_t wa = i < nA ? ( *overflowWords )[i] : 0ull;
			const uint64_t wb = i < nB ? ( *other.overflowWords )[i] : 0ull;
			if ( wa != wb )
				return false;
		}
		return true;
	}
};
static_assert( sizeof( TagBitset ) <= 80u );

struct TagHandle {
	uint16_t bit = kInvalidTagBit;
	uint16_t parentBit = kInvalidTagBit;
	uint32_t reserved = 0;
	uint64_t hash = 0;

	constexpr explicit operator bool() const noexcept { return bit != kInvalidTagBit; }
	constexpr bool operator==( const TagHandle& ) const = default;
};

class GameplayTagRegistry {
	struct Entry {
		std::string path;
		TagHandle handle{};
		TagBitset ancestorMask{};
		std::vector<uint16_t> extraAncestorBits{};
	};

	std::vector<Entry> entries;
	core::FlatHashMap<uint64_t, uint16_t> hashToBit;
	size_t maxRegisteredTags_ = kMaxRegisteredTags;

public:
	explicit GameplayTagRegistry( const GameplayFrameworkConfig& cfg = {} )
		: maxRegisteredTags_( std::clamp<size_t>( cfg.maxRegisteredTags, 64u, 65534u ) ) {
		const size_t initRes = std::min( cfg.initialTagReserve, maxRegisteredTags_ );
		entries.reserve( initRes );
		hashToBit.reserve( std::max<size_t>( 256u, initRes * 2u ) );
	}

	void setMaxRegisteredTags( size_t maxTags ) {
		maxRegisteredTags_ = std::clamp<size_t>( maxTags, 64u, 65534u );
	}
	size_t maxRegisteredTags() const noexcept { return maxRegisteredTags_; }

	// Register a hierarchical dot-path tag (and all ancestor prefixes automatically).
	fx::Result<TagHandle, GameplayError> registerTag( std::string_view path ) {
		const GameplayTag parsed = GameplayTag::fromPath( path );
		if ( !parsed )
			return fx::Result<TagHandle, GameplayError>::failure( GameplayError::InvalidTagPath );

		uint16_t parentBit = kInvalidTagBit;
		TagBitset runningAncestors{};
		std::vector<uint16_t> runningExtraAncestors{};
		for ( size_t i = 0; i <= path.size(); ++i ) {
			if ( i < path.size() && path[i] != '.' )
				continue;
			const std::string_view prefix = path.substr( 0, i );
			const uint64_t prefixHash = fnv1a64( prefix );
			uint16_t bit = kInvalidTagBit;
			if ( const uint16_t* existing = hashToBit.findPtr( prefixHash ) ) {
				bit = *existing;
				runningAncestors = entries[bit].ancestorMask;
				runningExtraAncestors = entries[bit].extraAncestorBits;
			} else {
				if ( entries.size() >= maxRegisteredTags_ || entries.size() >= kInvalidTagBit )
					return fx::Result<TagHandle, GameplayError>::failure( GameplayError::TagCapacityExhausted );
				bit = uint16_t( entries.size() );
				runningAncestors.set( bit );
				if ( bit >= kMaxRegisteredTags )
					runningExtraAncestors.push_back( bit );
				Entry e{};
				e.path = std::string( prefix );
				e.handle = TagHandle{ bit, parentBit, 0u, prefixHash };
				e.ancestorMask = runningAncestors;
				e.extraAncestorBits = runningExtraAncestors;
				entries.push_back( std::move( e ) );
				hashToBit.insert_or_assign( prefixHash, bit );
			}
			parentBit = bit;
		}
		if ( parentBit >= entries.size() )
			return fx::Result<TagHandle, GameplayError>::failure( GameplayError::InvalidTagPath );
		return fx::Result<TagHandle, GameplayError>::success( entries[parentBit].handle );
	}

	// O(1) runtime lookup by compile-time GameplayTag hash (0 std::string comparisons!).
	TagHandle find( GameplayTag tag ) const noexcept {
		if ( !tag )
			return {};
		const uint16_t* p = hashToBit.findPtr( tag.hash );
		return p ? entries[*p].handle : TagHandle{};
	}

	TagHandle findByHash( uint64_t hash ) const noexcept {
		const uint16_t* p = hashToBit.findPtr( hash );
		return p ? entries[*p].handle : TagHandle{};
	}

	const TagBitset& ancestorMask( uint16_t bit ) const noexcept {
		static const TagBitset kEmpty{};
		return bit < entries.size() ? entries[bit].ancestorMask : kEmpty;
	}

	const TagBitset& ancestorMask( TagHandle h ) const noexcept { return ancestorMask( h.bit ); }

	std::span<const uint16_t> extraAncestorBits( uint16_t bit ) const noexcept {
		return bit < entries.size() ? std::span<const uint16_t>( entries[bit].extraAncestorBits )
									: std::span<const uint16_t>{};
	}

	std::string_view nameOf( TagHandle h ) const noexcept {
		return h.bit < entries.size() ? std::string_view( entries[h.bit].path ) : std::string_view{};
	}

	TagBitset makeMask( std::span<const TagHandle> handles ) const {
		TagBitset m{};
		for ( const auto& h : handles ) {
			if ( h && h.bit < kInvalidTagBit )
				m.set( h.bit );
		}
		return m;
	}

	size_t count() const noexcept { return entries.size(); }
};

// Compact O(1) GameplayTagContainer (inline 512-bit fast path + dynamic overflow up to 65,534 tags).
class GameplayTagContainer {
	static uint64_t allocateInstanceId() noexcept {
		static std::atomic<uint64_t> sNextId{ 1ull };
		return sNextId.fetch_add( 1ull, std::memory_order_relaxed );
	}

	TagBitset exactBits{};
	TagBitset impliedBits{};
	uint64_t changeVersion = 1u;
	uint64_t instanceId_ = allocateInstanceId();

	void rebuildImplied( const GameplayTagRegistry& reg ) {
		impliedBits.clearAll();
		exactBits.forEachSetBit( [&]( uint16_t bit ) { impliedBits.orWith( reg.ancestorMask( bit ) ); } );
	}

public:
	GameplayTagContainer() = default;
	GameplayTagContainer( const GameplayTagContainer& o )
		: exactBits( o.exactBits ), impliedBits( o.impliedBits ), changeVersion( o.changeVersion ),
		  instanceId_( allocateInstanceId() ) {}
	GameplayTagContainer& operator=( const GameplayTagContainer& o ) {
		if ( this != &o ) {
			exactBits = o.exactBits;
			impliedBits = o.impliedBits;
			changeVersion = o.changeVersion;
			instanceId_ = allocateInstanceId();
		}
		return *this;
	}
	GameplayTagContainer( GameplayTagContainer&& o ) noexcept
		: exactBits( std::move( o.exactBits ) ), impliedBits( std::move( o.impliedBits ) ),
		  changeVersion( o.changeVersion ), instanceId_( allocateInstanceId() ) {}
	GameplayTagContainer& operator=( GameplayTagContainer&& o ) noexcept {
		if ( this != &o ) {
			exactBits = std::move( o.exactBits );
			impliedBits = std::move( o.impliedBits );
			changeVersion = o.changeVersion;
			instanceId_ = allocateInstanceId();
		}
		return *this;
	}

	bool add( const GameplayTagRegistry& reg, TagHandle h ) {
		if ( !h || h.bit >= kInvalidTagBit )
			return false;
		if ( exactBits.test( h.bit ) )
			return false;
		exactBits.set( h.bit );
		impliedBits.orWith( reg.ancestorMask( h.bit ) );
		++changeVersion;
		return true;
	}

	bool add( const GameplayTagRegistry& reg, GameplayTag tag ) { return add( reg, reg.find( tag ) ); }

	bool remove( const GameplayTagRegistry& reg, TagHandle h ) {
		if ( !h || h.bit >= kInvalidTagBit )
			return false;
		if ( !exactBits.test( h.bit ) )
			return false;
		exactBits.clear( h.bit );
		rebuildImplied( reg );
		++changeVersion;
		return true;
	}

	bool remove( const GameplayTagRegistry& reg, GameplayTag tag ) { return remove( reg, reg.find( tag ) ); }

	void mergeFrom( const GameplayTagRegistry& reg, const TagBitset& extraExact ) {
		if ( extraExact.empty() )
			return;
		exactBits.orWith( extraExact );
		rebuildImplied( reg );
		++changeVersion;
	}

	void clear() noexcept {
		exactBits.clearAll();
		impliedBits.clearAll();
		++changeVersion;
	}

	// O(1) exact tag match (single bit test for inline bits < 512).
	bool hasExact( TagHandle h ) const noexcept { return h && exactBits.test( h.bit ); }
	bool hasExact( const GameplayTagRegistry& reg, GameplayTag tag ) const noexcept {
		return hasExact( reg.find( tag ) );
	}

	// O(1) hierarchical ancestor-prefix match.
	bool hasTag( TagHandle h ) const noexcept { return h && impliedBits.test( h.bit ); }
	bool hasTag( const GameplayTagRegistry& reg, GameplayTag tag ) const noexcept {
		return hasTag( reg.find( tag ) );
	}

	bool hasAll( const TagBitset& required ) const noexcept { return impliedBits.containsAll( required ); }
	bool hasAny( const TagBitset& any ) const noexcept { return impliedBits.intersects( any ); }
	bool hasNone( const TagBitset& blocked ) const noexcept { return !impliedBits.intersects( blocked ); }

	const TagBitset& exact() const noexcept { return exactBits; }
	const TagBitset& implied() const noexcept { return impliedBits; }
	uint64_t version() const noexcept { return changeVersion; }
	uint64_t instanceId() const noexcept { return instanceId_; }
	uint32_t exactCount() const noexcept { return exactBits.popcount(); }
};

// ============================================================================
// 2. Composable Attribute & Timed Modifier Engine (with fx::Effect Events)
// ============================================================================

using AttributeId = uint16_t;
inline constexpr size_t kMaxAttributes = 32u;
inline constexpr size_t kMaxModifiers = 64u;

enum class ModifierOp : uint8_t {
	AddFlat = 0u,
	MultiplyPercent = 1u,  // Additive percentage bucket: (base + flat) * (1 + sum(pct))
	MultiplyCompound = 2u, // Multiplicative factor applied after percent bucket
	Override = 3u,		   // Highest-priority active Override replaces final value before clamp
};

// Trivially copyable EventBus event emitted via pure fx::Effect on attribute change.
struct AttributeChangedEvent {
	static constexpr size_t kRingCapacity = 256u;
	AttributeId attributeId = 0;
	uint16_t pad = 0;
	float previousValue = 0.f;
	float newValue = 0.f;
	float baseValue = 0.f;
};
static_assert( std::is_trivially_copyable_v<AttributeChangedEvent> );

struct AttributeModifier {
	uint32_t handleId = 0;
	AttributeId attributeId = 0;
	ModifierOp op = ModifierOp::AddFlat;
	uint8_t pad = 0;
	int32_t priority = 0;
	float magnitude = 0.f;
	float remainingSec = -1.f; // < 0 = permanent, > 0 = timed countdown
	TagBitset requiredTags{};
	TagBitset blockedTags{};
};

class AttributeSet {
	struct AttributeSlot {
		float baseValue = 0.f;
		float currentValue = 0.f;
		float lastCommittedValue = 0.f;
		float minValue = -std::numeric_limits<float>::infinity();
		float maxValue = std::numeric_limits<float>::infinity();
		bool defined = false;
	};

	std::array<AttributeSlot, kMaxAttributes> slots{};
	std::array<AttributeModifier, kMaxModifiers> modifiers{};
	std::vector<AttributeSlot> extraSlots_{};
	std::vector<AttributeModifier> extraModifiers_{};
	std::vector<uint64_t> extraDirtyBits_{};
	std::vector<uint64_t> extraPendingBits_{};
	std::vector<uint64_t> extraDefinedBits_{};
	std::vector<uint64_t> extraTagGatedBits_{};
	size_t maxAttributes_ = kMaxAttributes;
	size_t maxModifiers_ = kMaxModifiers;
	uint32_t modifierCount = 0;
	uint32_t nextModifierHandle = 1u;
	uint32_t dirtyMask = 0u;
	uint32_t pendingCommitMask = 0u;
	uint32_t definedMask = 0u;
	uint32_t tagGatedMask = 0u;
	uint64_t lastTagVersion = 0u;
	uint64_t lastTagInstanceId_ = 0u;
	const GameplayTagContainer* lastTagSource_ = nullptr;
	float attributeChangeEpsilon_ = 1e-6f;

	bool hasSlot( AttributeId id ) const noexcept {
		return id < kMaxAttributes || ( size_t( id ) - kMaxAttributes ) < extraSlots_.size();
	}
	AttributeSlot& slotAt( AttributeId id ) noexcept {
		return id < kMaxAttributes ? slots[id] : extraSlots_[size_t( id ) - kMaxAttributes];
	}
	const AttributeSlot& slotAt( AttributeId id ) const noexcept {
		return id < kMaxAttributes ? slots[id] : extraSlots_[size_t( id ) - kMaxAttributes];
	}
	AttributeModifier& modAt( uint32_t i ) noexcept {
		return i < kMaxModifiers ? modifiers[i] : extraModifiers_[size_t( i ) - kMaxModifiers];
	}
	const AttributeModifier& modAt( uint32_t i ) const noexcept {
		return i < kMaxModifiers ? modifiers[i] : extraModifiers_[size_t( i ) - kMaxModifiers];
	}

	static bool testExtraBit( const std::vector<uint64_t>& words, size_t idx ) noexcept {
		const size_t w = idx >> 6u;
		return w < words.size() && ( ( words[w] >> ( idx & 63u ) ) & 1ull ) != 0ull;
	}
	static void setExtraBit( std::vector<uint64_t>& words, size_t idx ) noexcept {
		const size_t w = idx >> 6u;
		if ( w < words.size() )
			words[w] |= ( uint64_t( 1u ) << ( idx & 63u ) );
	}
	static void clearExtraBit( std::vector<uint64_t>& words, size_t idx ) noexcept {
		const size_t w = idx >> 6u;
		if ( w < words.size() )
			words[w] &= ~( uint64_t( 1u ) << ( idx & 63u ) );
	}

	bool testDirty( AttributeId id ) const noexcept {
		return id < kMaxAttributes ? ( ( dirtyMask & ( 1u << id ) ) != 0u )
								   : testExtraBit( extraDirtyBits_, size_t( id ) - kMaxAttributes );
	}
	void setDirty( AttributeId id ) noexcept {
		if ( id < kMaxAttributes )
			dirtyMask |= ( 1u << id );
		else
			setExtraBit( extraDirtyBits_, size_t( id ) - kMaxAttributes );
	}
	void clearDirty( AttributeId id ) noexcept {
		if ( id < kMaxAttributes )
			dirtyMask &= ~( 1u << id );
		else
			clearExtraBit( extraDirtyBits_, size_t( id ) - kMaxAttributes );
	}
	void setPending( AttributeId id ) noexcept {
		if ( id < kMaxAttributes )
			pendingCommitMask |= ( 1u << id );
		else
			setExtraBit( extraPendingBits_, size_t( id ) - kMaxAttributes );
	}
	void clearPending( AttributeId id ) noexcept {
		if ( id < kMaxAttributes )
			pendingCommitMask &= ~( 1u << id );
		else
			clearExtraBit( extraPendingBits_, size_t( id ) - kMaxAttributes );
	}
	void setDefinedBit( AttributeId id ) noexcept {
		if ( id < kMaxAttributes )
			definedMask |= ( 1u << id );
		else
			setExtraBit( extraDefinedBits_, size_t( id ) - kMaxAttributes );
	}
	void setTagGatedBit( AttributeId id ) noexcept {
		if ( id < kMaxAttributes )
			tagGatedMask |= ( 1u << id );
		else
			setExtraBit( extraTagGatedBits_, size_t( id ) - kMaxAttributes );
	}

	static bool modifierMatchesTags( const AttributeModifier& m, const GameplayTagContainer* tags ) noexcept {
		if ( !m.requiredTags.empty() ) {
			if ( !tags || !tags->hasAll( m.requiredTags ) )
				return false;
		}
		if ( !m.blockedTags.empty() && tags && tags->hasAny( m.blockedTags ) )
			return false;
		return true;
	}

	float computeValueConst( AttributeId id, const GameplayTagContainer* tags ) const noexcept {
		const auto& s = slotAt( id );
		float flatSum = 0.f;
		float pctSum = 0.f;
		float compoundProd = 1.f;
		bool hasOverride = false;
		int32_t bestOverridePrio = std::numeric_limits<int32_t>::min();
		uint32_t bestOverrideHandle = 0u;
		float overrideVal = 0.f;

		for ( uint32_t i = 0; i < modifierCount; ++i ) {
			const auto& m = modAt( i );
			if ( m.attributeId != id )
				continue;
			if ( !modifierMatchesTags( m, tags ) )
				continue;
			switch ( m.op ) {
				case ModifierOp::AddFlat:
					flatSum += m.magnitude;
					break;
				case ModifierOp::MultiplyPercent:
					pctSum += m.magnitude;
					break;
				case ModifierOp::MultiplyCompound:
					compoundProd *= m.magnitude;
					break;
				case ModifierOp::Override:
					if ( !hasOverride || m.priority > bestOverridePrio ||
						 ( m.priority == bestOverridePrio && m.handleId > bestOverrideHandle ) ) {
						hasOverride = true;
						bestOverridePrio = m.priority;
						bestOverrideHandle = m.handleId;
						overrideVal = m.magnitude;
					}
					break;
			}
		}

		const float raw =
			hasOverride ? overrideVal : ( ( s.baseValue + flatSum ) * ( 1.f + pctSum ) * compoundProd );
		return std::clamp( raw, s.minValue, s.maxValue );
	}

	void recomputeAttribute( AttributeId id, const GameplayTagContainer* tags ) noexcept {
		slotAt( id ).currentValue = computeValueConst( id, tags );
		clearDirty( id );
	}

	void syncTagDirty( const GameplayTagContainer* tags ) noexcept {
		const uint64_t ver = tags ? tags->version() : 0ull;
		const uint64_t cid = tags ? tags->instanceId() : 0ull;
		if ( tags != lastTagSource_ || cid != lastTagInstanceId_ || ver != lastTagVersion ) {
			const uint32_t gated = tagGatedMask & definedMask;
			dirtyMask |= gated;
			pendingCommitMask |= gated;
			for ( size_t w = 0u; w < extraTagGatedBits_.size(); ++w ) {
				const uint64_t eg = extraTagGatedBits_[w] & extraDefinedBits_[w];
				extraDirtyBits_[w] |= eg;
				extraPendingBits_[w] |= eg;
			}
			lastTagSource_ = tags;
			lastTagInstanceId_ = cid;
			lastTagVersion = ver;
		}
	}

public:
	AttributeSet() = default;
	explicit AttributeSet( const GameplayFrameworkConfig& cfg ) { configure( cfg ); }

	void setCapacities( size_t maxAttributes, size_t maxModifiers ) {
		maxAttributes_ = std::clamp<size_t>( maxAttributes, 1u, 65534u );
		maxModifiers_ = std::clamp<size_t>( maxModifiers, 1u, 65536u );
		if ( maxAttributes_ > kMaxAttributes ) {
			const size_t extra = maxAttributes_ - kMaxAttributes;
			const size_t words = ( extra + 63u ) >> 6u;
			if ( extraSlots_.size() < extra )
				extraSlots_.resize( extra );
			if ( extraDirtyBits_.size() < words ) {
				extraDirtyBits_.resize( words, 0ull );
				extraPendingBits_.resize( words, 0ull );
				extraDefinedBits_.resize( words, 0ull );
				extraTagGatedBits_.resize( words, 0ull );
			}
		}
		if ( maxModifiers_ > kMaxModifiers ) {
			const size_t extraM = maxModifiers_ - kMaxModifiers;
			if ( extraModifiers_.size() < extraM )
				extraModifiers_.resize( extraM );
		}
	}

	void configure( const GameplayFrameworkConfig& cfg ) {
		setCapacities( cfg.maxAttributes, cfg.maxModifiersPerSet );
		setAttributeChangeEpsilon( cfg.attributeChangeEpsilon );
	}

	void setAttributeChangeEpsilon( float eps ) noexcept {
		attributeChangeEpsilon_ = std::isfinite( eps ) ? std::clamp( eps, 1e-9f, 1.0f ) : 1e-6f;
	}
	float attributeChangeEpsilon() const noexcept { return attributeChangeEpsilon_; }

	bool isDefined( AttributeId id ) const noexcept {
		return id < maxAttributes_ && hasSlot( id ) && slotAt( id ).defined;
	}

	size_t maxAttributes() const noexcept { return maxAttributes_; }
	size_t maxModifiers() const noexcept { return maxModifiers_; }

	fx::Result<fx::Unit, GameplayError>
	defineAttribute( AttributeId id, float baseVal, float minVal = -std::numeric_limits<float>::infinity(),
					 float maxVal = std::numeric_limits<float>::infinity() ) noexcept {
		if ( id >= maxAttributes_ || minVal > maxVal || !hasSlot( id ) )
			return fx::Result<fx::Unit, GameplayError>::failure( GameplayError::AttributeOutOfRange );
		auto& s = slotAt( id );
		s.baseValue = baseVal;
		s.minValue = minVal;
		s.maxValue = maxVal;
		s.currentValue = std::clamp( baseVal, minVal, maxVal );
		s.lastCommittedValue = s.currentValue;
		s.defined = true;
		setDefinedBit( id );
		setDirty( id );
		return fx::Result<fx::Unit, GameplayError>::success( fx::Unit{} );
	}

	bool setBase( AttributeId id, float baseVal ) noexcept {
		if ( id >= maxAttributes_ || !hasSlot( id ) || !slotAt( id ).defined )
			return false;
		slotAt( id ).baseValue = baseVal;
		setDirty( id );
		setPending( id );
		return true;
	}

	float getBase( AttributeId id ) const noexcept {
		return ( id < maxAttributes_ && hasSlot( id ) && slotAt( id ).defined ) ? slotAt( id ).baseValue : 0.f;
	}

	// Zero-alloc modifier addition returning a handle for later removal.
	fx::Result<uint32_t, GameplayError> addModifier( AttributeModifier mod ) noexcept {
		if ( mod.attributeId >= maxAttributes_ || !hasSlot( mod.attributeId ) ||
			 !slotAt( mod.attributeId ).defined )
			return fx::Result<uint32_t, GameplayError>::failure( GameplayError::AttributeOutOfRange );
		if ( modifierCount >= maxModifiers_ ||
			 ( modifierCount >= kMaxModifiers &&
			   ( size_t( modifierCount ) - kMaxModifiers ) >= extraModifiers_.size() ) )
			return fx::Result<uint32_t, GameplayError>::failure( GameplayError::ModifierCapacityExhausted );
		mod.handleId = nextModifierHandle++;
		if ( nextModifierHandle == 0u )
			nextModifierHandle = 1u;
		if ( !mod.requiredTags.empty() || !mod.blockedTags.empty() )
			setTagGatedBit( mod.attributeId );
		modAt( modifierCount++ ) = std::move( mod );
		setDirty( mod.attributeId );
		setPending( mod.attributeId );
		return fx::Result<uint32_t, GameplayError>::success( mod.handleId );
	}

	bool removeModifier( uint32_t handleId ) noexcept {
		for ( uint32_t i = 0; i < modifierCount; ++i ) {
			if ( modAt( i ).handleId == handleId ) {
				const AttributeId attr = modAt( i ).attributeId;
				modAt( i ) = std::move( modAt( --modifierCount ) );
				setDirty( attr );
				setPending( attr );
				return true;
			}
		}
		return false;
	}

	// Zero-alloc duration countdown & automatic expiration.
	uint32_t tick( float dtSec ) noexcept {
		if ( dtSec <= 0.f || modifierCount == 0u )
			return 0u;
		uint32_t expired = 0u;
		for ( uint32_t i = 0; i < modifierCount; ) {
			auto& m = modAt( i );
			if ( m.remainingSec >= 0.f ) {
				m.remainingSec -= dtSec;
				if ( m.remainingSec <= 0.f ) {
					const AttributeId attr = m.attributeId;
					m = std::move( modAt( --modifierCount ) );
					setDirty( attr );
					setPending( attr );
					++expired;
					continue;
				}
			}
			++i;
		}
		return expired;
	}

	// Lazy dirty-bit evaluated current value (0 heap allocs!).
	float getCurrent( AttributeId id, const GameplayTagContainer* tags = nullptr ) noexcept {
		if ( id >= maxAttributes_ || !hasSlot( id ) || !slotAt( id ).defined )
			return 0.f;
		syncTagDirty( tags );
		if ( testDirty( id ) )
			recomputeAttribute( id, tags );
		return slotAt( id ).currentValue;
	}

	// Thread-safe pure const evaluation for parallel read views (Registry::get<AttributeSet>).
	float evaluate( AttributeId id, const GameplayTagContainer* tags = nullptr ) const noexcept {
		if ( id >= maxAttributes_ || !hasSlot( id ) || !slotAt( id ).defined )
			return 0.f;
		const uint64_t ver = tags ? tags->version() : 0ull;
		const uint64_t cid = tags ? tags->instanceId() : 0ull;
		const bool tagsMatch =
			( tags == lastTagSource_ ) && ( cid == lastTagInstanceId_ ) && ( ver == lastTagVersion );
		if ( tagsMatch && !testDirty( id ) )
			return slotAt( id ).currentValue;
		return computeValueConst( id, tags );
	}

	bool isDirty( AttributeId id ) const noexcept {
		return id < maxAttributes_ && hasSlot( id ) && testDirty( id );
	}

	uint32_t activeModifierCount() const noexcept { return modifierCount; }

	// Pure fx::Effect: evaluates dirty attributes and emits AttributeChangedEvent
	// into EventBus for every attribute whose effective value changed (0 allocs!).
	[[nodiscard]] auto commitChangesEffect( Entity owner, const GameplayTagContainer* tags = nullptr ) {
		return fx::defer<uint32_t, events::EventError, events::EventRuntime>(
			[this, owner, tags]( const events::EventRuntime& rt ) -> fx::Result<uint32_t, events::EventError> {
				syncTagDirty( tags );
				uint32_t emitted = 0u;
				auto commitId = [&]( AttributeId id ) -> fx::Result<fx::Unit, events::EventError> {
					if ( testDirty( id ) )
						recomputeAttribute( id, tags );
					clearPending( id );
					auto& s = slotAt( id );
					if ( std::fabs( s.currentValue - s.lastCommittedValue ) > attributeChangeEpsilon_ ) {
						const AttributeChangedEvent ev{ id, 0u, s.lastCommittedValue, s.currentValue,
														s.baseValue };
						s.lastCommittedValue = s.currentValue;
						auto pub = events::emit<AttributeChangedEvent>( ev, owner ).run( rt );
						if ( !pub )
							return fx::Result<fx::Unit, events::EventError>::failure(
								std::move( pub ).error() );
						++emitted;
					}
					return fx::Result<fx::Unit, events::EventError>::success( fx::Unit{} );
				};
				uint32_t bits = ( dirtyMask | pendingCommitMask ) & definedMask;
				while ( bits ) {
					const AttributeId id = AttributeId( std::countr_zero( bits ) );
					bits &= bits - 1u;
					if ( auto r = commitId( id ); !r )
						return fx::Result<uint32_t, events::EventError>::failure( std::move( r ).error() );
				}
				for ( size_t w = 0u; w < extraDefinedBits_.size(); ++w ) {
					uint64_t ebits = ( extraDirtyBits_[w] | extraPendingBits_[w] ) & extraDefinedBits_[w];
					while ( ebits ) {
						const size_t bit = ( w << 6u ) + size_t( std::countr_zero( ebits ) );
						ebits &= ebits - 1ull;
						const AttributeId id = AttributeId( kMaxAttributes + bit );
						if ( id < maxAttributes_ && hasSlot( id ) ) {
							if ( auto r = commitId( id ); !r )
								return fx::Result<uint32_t, events::EventError>::failure(
									std::move( r ).error() );
						}
					}
				}
				return fx::Result<uint32_t, events::EventError>::success( emitted );
			} );
	}
};

// ============================================================================
// 3. Spatial Trigger Volumes (4-wide NEON Broadphase + Hysteresis Enter/Stay/Exit)
// ============================================================================

enum class VolumeShape : uint8_t {
	AABB = 0u,
	Sphere = 1u,
	Capsule = 2u,
};

enum class TriggerPhase : uint8_t {
	Enter = 0u,
	Stay = 1u,
	Exit = 2u,
};

struct TriggerTransitionEvent {
	static constexpr size_t kRingCapacity = 256u;
	uint32_t volumeId = 0;
	TriggerPhase phase = TriggerPhase::Enter;
	uint8_t pad[3]{};
	simd_float3 entityPosCm{};
};
static_assert( std::is_trivially_copyable_v<TriggerTransitionEvent> );

struct TriggerVolumeDesc {
	VolumeShape shape = VolumeShape::AABB;
	simd_float3 p0{}; // AABB min | Sphere center | Capsule cap A
	simd_float3 p1{}; // AABB max | unused        | Capsule cap B
	float radiusCm = 0.f;
	float exitHysteresisCm = 0.f;
	TagBitset requiredTags{};
	TagBitset blockedTags{};
	bool enabled = true;
};

struct TriggerActorSample {
	Entity entity{};
	simd_float3 posCm{};
	float radiusCm = 0.f;
	const GameplayTagContainer* tags = nullptr;
};

struct TriggerTransition {
	uint32_t volumeId = 0;
	Entity entity{};
	TriggerPhase phase = TriggerPhase::Enter;
	simd_float3 entityPosCm{};
};

class SpatialTriggerWorld {
	struct VolumeEntry {
		uint32_t id = 0;
		TriggerVolumeDesc desc{};
	};
	struct ActivePair {
		uint32_t volumeId = 0;
		Entity entity{};
		simd_float3 lastPosCm{};

		bool sameKey( const ActivePair& o ) const noexcept {
			return volumeId == o.volumeId && entity == o.entity;
		}
		static bool keyLess( const ActivePair& a, const ActivePair& b ) noexcept {
			if ( a.volumeId != b.volumeId )
				return a.volumeId < b.volumeId;
			if ( a.entity.index != b.entity.index )
				return a.entity.index < b.entity.index;
			return a.entity.generation < b.entity.generation;
		}
	};

	std::vector<VolumeEntry> volumes;
	uint32_t nextVolumeId = 1u;

	// 4-wide NEON SoA broadphase AABBs (includes exit hysteresis margin)
	std::vector<float> minX, minY, minZ, maxX, maxY, maxZ;
	bool broadphaseDirty = true;

	// Pre-allocated deterministic pair & transition scratch buffers (0 per-frame allocs!)
	std::vector<ActivePair> prevActive;
	std::vector<ActivePair> currActive;
	std::vector<TriggerTransition> lastTransitions;

	void rebuildBroadphase() {
		const size_t n = volumes.size();
		const size_t padded = ( n + 3u ) & ~size_t( 3u );
		minX.assign( padded, 1e30f );
		minY.assign( padded, 1e30f );
		minZ.assign( padded, 1e30f );
		maxX.assign( padded, -1e30f );
		maxY.assign( padded, -1e30f );
		maxZ.assign( padded, -1e30f );
		for ( size_t i = 0; i < n; ++i ) {
			const auto& d = volumes[i].desc;
			if ( !d.enabled )
				continue;
			const float margin = std::max( d.exitHysteresisCm, 0.f );
			simd_float3 lo{}, hi{};
			if ( d.shape == VolumeShape::AABB ) {
				const simd_float3 mv = simd_make_float3( margin, margin, margin );
				lo = simd_min( d.p0, d.p1 ) - mv;
				hi = simd_max( d.p0, d.p1 ) + mv;
			} else if ( d.shape == VolumeShape::Sphere ) {
				const float r = std::max( d.radiusCm, 0.f ) + margin;
				const simd_float3 rv = simd_make_float3( r, r, r );
				lo = d.p0 - rv;
				hi = d.p0 + rv;
			} else {
				const float r = std::max( d.radiusCm, 0.f ) + margin;
				const simd_float3 rv = simd_make_float3( r, r, r );
				lo = simd_min( d.p0, d.p1 ) - rv;
				hi = simd_max( d.p0, d.p1 ) + rv;
			}
			minX[i] = lo.x;
			minY[i] = lo.y;
			minZ[i] = lo.z;
			maxX[i] = hi.x;
			maxY[i] = hi.y;
			maxZ[i] = hi.z;
		}
		broadphaseDirty = false;
	}

	static bool narrowphaseOverlap( const TriggerVolumeDesc& d, simd_float3 pos, float actorRadius,
									float extraMargin ) noexcept {
		const float effR = std::max( actorRadius, 0.f ) + std::max( extraMargin, 0.f );
		if ( d.shape == VolumeShape::AABB ) {
			const simd_float3 lo = simd_min( d.p0, d.p1 );
			const simd_float3 hi = simd_max( d.p0, d.p1 );
			const simd_float3 closest = simd_clamp( pos, lo, hi );
			const simd_float3 delta = pos - closest;
			return simd_length_squared( delta ) <= effR * effR;
		}
		if ( d.shape == VolumeShape::Sphere ) {
			const float totalR = std::max( d.radiusCm, 0.f ) + effR;
			return simd_length_squared( pos - d.p0 ) <= totalR * totalR;
		}
		// Capsule narrowphase: closest point on segment [p0, p1]
		const simd_float3 ab = d.p1 - d.p0;
		const float abLen2 = simd_length_squared( ab );
		const float t = abLen2 > 1e-8f ? std::clamp( simd_dot( pos - d.p0, ab ) / abLen2, 0.f, 1.f ) : 0.f;
		const simd_float3 closest = d.p0 + ab * t;
		const float totalR = std::max( d.radiusCm, 0.f ) + effR;
		return simd_length_squared( pos - closest ) <= totalR * totalR;
	}

	static bool passesTags( const TriggerVolumeDesc& d, const GameplayTagContainer* tags ) noexcept {
		if ( !d.requiredTags.empty() ) {
			if ( !tags || !tags->hasAll( d.requiredTags ) )
				return false;
		}
		if ( !d.blockedTags.empty() && tags && tags->hasAny( d.blockedTags ) )
			return false;
		return true;
	}

	bool wasActive( uint32_t volumeId, Entity e ) const noexcept {
		const ActivePair key{ volumeId, e, {} };
		auto it = std::lower_bound( prevActive.begin(), prevActive.end(), key, ActivePair::keyLess );
		return it != prevActive.end() && it->sameKey( key );
	}

public:
	explicit SpatialTriggerWorld( size_t reserveVolumes = 64u, size_t reserveActivePairs = 512u ) {
		volumes.reserve( reserveVolumes );
		const size_t pad = ( reserveVolumes + 3u ) & ~size_t( 3u );
		minX.reserve( pad );
		minY.reserve( pad );
		minZ.reserve( pad );
		maxX.reserve( pad );
		maxY.reserve( pad );
		maxZ.reserve( pad );
		prevActive.reserve( reserveActivePairs );
		currActive.reserve( reserveActivePairs );
		lastTransitions.reserve( reserveActivePairs );
	}

	uint32_t addVolume( const TriggerVolumeDesc& desc ) {
		const uint32_t id = nextVolumeId++;
		volumes.push_back( VolumeEntry{ id, desc } );
		broadphaseDirty = true;
		return id;
	}

	bool removeVolume( uint32_t volumeId ) {
		for ( size_t i = 0; i < volumes.size(); ++i ) {
			if ( volumes[i].id == volumeId ) {
				volumes.erase( volumes.begin() + ptrdiff_t( i ) );
				broadphaseDirty = true;
				return true;
			}
		}
		return false;
	}

	void prepareBroadphase() {
		if ( broadphaseDirty )
			rebuildBroadphase();
	}

	// Zero-alloc steady-state update producing deterministic Enter / Stay / Exit transitions!
	template <class Callback>
	size_t update( std::span<const TriggerActorSample> actors, Callback&& onTransition ) {
		if ( broadphaseDirty )
			rebuildBroadphase();
		currActive.clear();
		lastTransitions.clear();

		const size_t numVols = volumes.size();
		for ( const auto& actor : actors ) {
			if ( !actor.entity )
				continue;
			const float ar = std::max( actor.radiusCm, 0.f );
			const simd_float3 arV = simd_make_float3( ar, ar, ar );
			const simd_float3 aMin = actor.posCm - arV;
			const simd_float3 aMax = actor.posCm + arV;

			// 4-wide NEON broadphase scan over volume bounds
			for ( size_t b = 0; b < numVols; b += 4u ) {
				uint32_t hitMask = 0u;
#if defined( __ARM_NEON ) || defined( __aarch64__ )
				const uint32x4_t ox = vandq_u32( vcleq_f32( vld1q_f32( &minX[b] ), vdupq_n_f32( aMax.x ) ),
												 vcgeq_f32( vld1q_f32( &maxX[b] ), vdupq_n_f32( aMin.x ) ) );
				const uint32x4_t oy = vandq_u32( vcleq_f32( vld1q_f32( &minY[b] ), vdupq_n_f32( aMax.y ) ),
												 vcgeq_f32( vld1q_f32( &maxY[b] ), vdupq_n_f32( aMin.y ) ) );
				const uint32x4_t oz = vandq_u32( vcleq_f32( vld1q_f32( &minZ[b] ), vdupq_n_f32( aMax.z ) ),
												 vcgeq_f32( vld1q_f32( &maxZ[b] ), vdupq_n_f32( aMin.z ) ) );
				const uint32x4_t hit = vandq_u32( vandq_u32( ox, oy ), oz );
				static constexpr uint32_t kBits[4] = { 1u, 2u, 4u, 8u };
				hitMask = vaddvq_u32( vandq_u32( hit, vld1q_u32( kBits ) ) );
#else
				for ( size_t k = 0; k < 4u && ( b + k ) < numVols; ++k ) {
					const size_t idx = b + k;
					if ( minX[idx] <= aMax.x && maxX[idx] >= aMin.x && minY[idx] <= aMax.y &&
						 maxY[idx] >= aMin.y && minZ[idx] <= aMax.z && maxZ[idx] >= aMin.z ) {
						hitMask |= ( 1u << k );
					}
				}
#endif
				while ( hitMask ) {
					const size_t lane = size_t( std::countr_zero( hitMask ) );
					hitMask &= hitMask - 1u;
					const size_t vIdx = b + lane;
					if ( vIdx >= numVols )
						continue;
					const auto& vol = volumes[vIdx];
					if ( !vol.desc.enabled || !passesTags( vol.desc, actor.tags ) )
						continue;
					const bool prevInside = wasActive( vol.id, actor.entity );
					const float margin = prevInside ? vol.desc.exitHysteresisCm : 0.f;
					if ( narrowphaseOverlap( vol.desc, actor.posCm, ar, margin ) )
						currActive.push_back( ActivePair{ vol.id, actor.entity, actor.posCm } );
				}
			}
		}

		// Canonical sort for deterministic merge-diff (Enter / Stay / Exit)
		std::sort( currActive.begin(), currActive.end(), ActivePair::keyLess );
		// Deduplicate if caller supplied duplicate actor records
		currActive.erase(
			std::unique( currActive.begin(), currActive.end(),
						 []( const ActivePair& a, const ActivePair& b ) { return a.sameKey( b ); } ),
			currActive.end() );

		size_t ip = 0, ic = 0;
		while ( ip < prevActive.size() && ic < currActive.size() ) {
			if ( prevActive[ip].sameKey( currActive[ic] ) ) {
				const TriggerTransition t{ currActive[ic].volumeId, currActive[ic].entity, TriggerPhase::Stay,
										   currActive[ic].lastPosCm };
				lastTransitions.push_back( t );
				onTransition( t );
				++ip;
				++ic;
			} else if ( ActivePair::keyLess( prevActive[ip], currActive[ic] ) ) {
				const TriggerTransition t{ prevActive[ip].volumeId, prevActive[ip].entity, TriggerPhase::Exit,
										   prevActive[ip].lastPosCm };
				lastTransitions.push_back( t );
				onTransition( t );
				++ip;
			} else {
				const TriggerTransition t{ currActive[ic].volumeId, currActive[ic].entity, TriggerPhase::Enter,
										   currActive[ic].lastPosCm };
				lastTransitions.push_back( t );
				onTransition( t );
				++ic;
			}
		}
		while ( ip < prevActive.size() ) {
			const TriggerTransition t{ prevActive[ip].volumeId, prevActive[ip].entity, TriggerPhase::Exit,
									   prevActive[ip].lastPosCm };
			lastTransitions.push_back( t );
			onTransition( t );
			++ip;
		}
		while ( ic < currActive.size() ) {
			const TriggerTransition t{ currActive[ic].volumeId, currActive[ic].entity, TriggerPhase::Enter,
									   currActive[ic].lastPosCm };
			lastTransitions.push_back( t );
			onTransition( t );
			++ic;
		}

		prevActive.swap( currActive );
		return lastTransitions.size();
	}

	size_t update( std::span<const TriggerActorSample> actors ) {
		return update( actors, []( const TriggerTransition& ) {} );
	}

	std::span<const TriggerTransition> transitions() const noexcept { return lastTransitions; }

	// Emit last tick's trigger transitions into EventBus as pure fx::Effect!
	[[nodiscard]] auto emitTransitionsEffect() const {
		return fx::defer<uint32_t, events::EventError, events::EventRuntime>(
			[this]( const events::EventRuntime& rt ) -> fx::Result<uint32_t, events::EventError> {
				uint32_t count = 0u;
				for ( const auto& t : lastTransitions ) {
					const TriggerTransitionEvent ev{ t.volumeId, t.phase, {}, t.entityPosCm };
					auto r = events::emit<TriggerTransitionEvent>( ev, t.entity ).run( rt );
					if ( !r )
						return fx::Result<uint32_t, events::EventError>::failure( std::move( r ).error() );
					++count;
				}
				return fx::Result<uint32_t, events::EventError>::success( count );
			} );
	}
};

// ============================================================================
// 4. Decima-Style Archetype Prefab Spawner
// ============================================================================

struct TransformComp {
	simd_float3 posCm{ 0.f, 0.f, 0.f };
	simd_quatf rot = simd_quaternion( 0.f, 0.f, 0.f, 1.f );
	simd_float3 scale{ 1.f, 1.f, 1.f };
};

struct PrefabInstanceComp {
	Uuid prefabUuid{};
	uint32_t prefabSlot = 0;
};

struct SpawnOverrides {
	bool overrideTransform = false;
	TransformComp transform{};
	TagBitset extraExactTags{};
	std::array<std::pair<AttributeId, float>, 8u> attrBaseOverrides{};
	std::vector<std::pair<AttributeId, float>> extraAttrBaseOverrides{};
	uint32_t attrOverrideCount = 0;

	bool addAttributeOverride( AttributeId id, float baseVal ) {
		if ( attrOverrideCount < attrBaseOverrides.size() ) {
			attrBaseOverrides[attrOverrideCount++] = { id, baseVal };
		} else {
			extraAttrBaseOverrides.emplace_back( id, baseVal );
			++attrOverrideCount;
		}
		return true;
	}
};

// Immutable archetype resource combining component recipes, tag sets & default attributes.
class PrefabResource {
	Uuid id{};
	std::string prefabName;
	TransformComp defaultTransform{};
	GameplayTagContainer defaultTags{};
	AttributeSet defaultAttributes{};
	std::vector<std::function<void( Registry&, Entity )>> recipes;

public:
	PrefabResource( Uuid uuid, std::string name ) : id( uuid ), prefabName( std::move( name ) ) {}

	const Uuid& uuid() const noexcept { return id; }
	std::string_view name() const noexcept { return prefabName; }
	TransformComp& transform() noexcept { return defaultTransform; }
	const TransformComp& transform() const noexcept { return defaultTransform; }
	GameplayTagContainer& tags() noexcept { return defaultTags; }
	const GameplayTagContainer& tags() const noexcept { return defaultTags; }
	AttributeSet& attributes() noexcept { return defaultAttributes; }
	const AttributeSet& attributes() const noexcept { return defaultAttributes; }

	template <class Comp> void addComponent( Comp prototype ) {
		recipes.emplace_back( [proto = std::move( prototype )]( Registry& world, Entity e ) {
			(void)world.attach<Comp>( e, proto );
		} );
	}

	void applyRecipes( Registry& world, Entity e ) const {
		for ( const auto& fn : recipes )
			fn( world, e );
	}
};

class PrefabRegistry {
	struct Slot {
		PrefabResource resource;
		uint32_t liveInstances = 0;
		uint64_t totalSpawned = 0;
	};

	std::vector<Slot> prefabs;
	core::FlatHashMap<Uuid, uint32_t, core::UuidHash> uuidIndex;

public:
	PrefabRegistry() {
		prefabs.reserve( 64u );
		uuidIndex.reserve( 128u );
	}

	fx::Result<uint32_t, GameplayError> registerPrefab( PrefabResource resource ) {
		if ( !resource.uuid() || uuidIndex.contains( resource.uuid() ) )
			return fx::Result<uint32_t, GameplayError>::failure( GameplayError::DuplicatePrefab );
		const uint32_t slot = uint32_t( prefabs.size() );
		const Uuid key = resource.uuid();
		prefabs.push_back( Slot{ std::move( resource ), 0u, 0ull } );
		uuidIndex.insert_or_assign( key, slot );
		return fx::Result<uint32_t, GameplayError>::success( slot );
	}

	fx::Result<Entity, GameplayError> spawn( Registry& world, const Uuid& prefabUuid,
											 const GameplayTagRegistry* tagReg = nullptr,
											 const SpawnOverrides& overrides = {} ) {
		const uint32_t* slotPtr = uuidIndex.findPtr( prefabUuid );
		if ( !slotPtr )
			return fx::Result<Entity, GameplayError>::failure( GameplayError::PrefabNotFound );
		auto& slot = prefabs[*slotPtr];
		const Entity e = world.create();
		(void)world.attach( e, PrefabInstanceComp{ prefabUuid, *slotPtr } );
		(void)world.attach( e, overrides.overrideTransform ? overrides.transform : slot.resource.transform() );

		GameplayTagContainer instTags = slot.resource.tags();
		if ( tagReg && !overrides.extraExactTags.empty() )
			instTags.mergeFrom( *tagReg, overrides.extraExactTags );
		(void)world.attach( e, std::move( instTags ) );

		AttributeSet instAttrs = slot.resource.attributes();
		const uint32_t inlineOverrides =
			std::min<uint32_t>( overrides.attrOverrideCount, uint32_t( overrides.attrBaseOverrides.size() ) );
		for ( uint32_t i = 0; i < inlineOverrides; ++i )
			(void)instAttrs.setBase( overrides.attrBaseOverrides[i].first,
									 overrides.attrBaseOverrides[i].second );
		for ( const auto& kv : overrides.extraAttrBaseOverrides )
			(void)instAttrs.setBase( kv.first, kv.second );
		(void)world.attach( e, std::move( instAttrs ) );

		slot.resource.applyRecipes( world, e );
		++slot.liveInstances;
		++slot.totalSpawned;
		return fx::Result<Entity, GameplayError>::success( e );
	}

	bool despawn( Registry& world, Entity e ) {
		if ( !world.alive( e ) )
			return false;
		if ( const auto* inst = world.get<PrefabInstanceComp>( e ) ) {
			if ( inst->prefabSlot < prefabs.size() && prefabs[inst->prefabSlot].liveInstances > 0u )
				--prefabs[inst->prefabSlot].liveInstances;
		}
		return world.destroy( e );
	}

	uint32_t liveInstanceCount( const Uuid& prefabUuid ) const noexcept {
		const uint32_t* slotPtr = uuidIndex.findPtr( prefabUuid );
		return slotPtr ? prefabs[*slotPtr].liveInstances : 0u;
	}

	const PrefabResource* find( const Uuid& prefabUuid ) const noexcept {
		const uint32_t* slotPtr = uuidIndex.findPtr( prefabUuid );
		return slotPtr ? &prefabs[*slotPtr].resource : nullptr;
	}
};

} // namespace engine::gameplay
