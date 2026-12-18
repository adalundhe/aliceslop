#pragma once
#include "Engine/Core/Config.hpp"
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <type_traits>
#if defined( __ARM_FEATURE_CRC32 )
#include <arm_acle.h>
#endif
#if defined( __ARM_NEON ) && defined( __aarch64__ )
#include <arm_neon.h>
#endif

namespace engine::ai::htn {

struct WorldStateConfig {
	uint32_t maxFacts = 512u;
	uint32_t maxRelations = 64u;
	uint32_t keyBuckets = 512u;
	uint32_t tombstoneRehashDivisor = 4u;

	[[nodiscard]] static engine::core::ConfigResult<WorldStateConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		WorldStateConfig cfg{};
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		cfg.maxFacts = r.requireUint( "max_facts", 16u, 65536u );
		cfg.maxRelations = r.requireUint( "max_relations", 1u, 1024u );
		cfg.keyBuckets = r.requireUint( "key_buckets", 16u, 65536u );
		cfg.tombstoneRehashDivisor = r.requireUint( "tombstone_rehash_divisor", 2u, 16u );
		if ( auto status = r.finishStrict(); !status )
			return engine::core::configErr<WorldStateConfig>( std::move( status ).error() );
		return engine::core::configOk<WorldStateConfig>( cfg );
	}
};

inline constexpr uint32_t kAny = 0xFFFFFFFFu;
inline constexpr uint32_t kInvalidFact = 0xFFFFFFFFu;
inline constexpr uint32_t kTombstoneSlot = 0xFFFFFFFEu;
inline constexpr size_t kMaxTupleArity = 4u;

struct Fact {
	uint16_t relation = 0;
	uint8_t arity = 0;
	uint8_t flags = 0;
	std::array<uint32_t, kMaxTupleArity> fields{ 0u, 0u, 0u, 0u };
};

enum class QueryMode : uint8_t {
	Empty = 0,
	Exact,		  // O(1) exact open-addressed hash table hit
	KeyedIndex,	  // O(1) primary-key (relation, field[0]) bucket chain
	RelationScan, // O(k_rel/4) NEON-filtered per-relation dense SoA chunk scan
};

// Stack-only read-only cursor used during Prolog-style HTN backtracking.
struct QueryCursor {
	uint32_t current = kInvalidFact;
	uint64_t scanMask = 0u;
	uint16_t relation = 0;
	uint8_t arity = 0;
	QueryMode mode = QueryMode::Empty;
	std::array<uint32_t, kMaxTupleArity> pattern{ kAny, kAny, kAny, kAny };
};

// Decima Named-Tuple Relational World State.
// Fixed-capacity, zero-heap-allocation relational database with three-tier O(1)
// indexing: hardware CRC32 exact tuple hash table (16-bit handles), (relation,
// field[0]) keyed bucket chains, and per-relation dense SoA 64-row chunks with
// uint64_t active bitmasks for 4-row/cycle ARM64 NEON RelationScan filtering.
// Strictly const/read-only during HTN planning so parallel workers share a
// snapshot race-free.
template <size_t MaxFacts = 512u, size_t MaxRelations = 64u, size_t KeyBuckets = 512u> class WorldStateBase {
	static_assert( MaxFacts > 0 && MaxFacts <= 65536u );
	static_assert( MaxRelations > 0 && MaxRelations <= 1024u );
	static_assert( KeyBuckets >= 16u && ( KeyBuckets & ( KeyBuckets - 1u ) ) == 0u,
				   "KeyBuckets must be a power of two" );

	static constexpr size_t computeHashCap( size_t n ) noexcept {
		size_t cap = 64u;
		while ( cap < n * 2u )
			cap <<= 1u;
		return cap;
	}
	static constexpr size_t kExactCap = computeHashCap( MaxFacts );
	static constexpr size_t kExactMask = kExactCap - 1u;
	static constexpr size_t kKeyMask = KeyBuckets - 1u;

	static constexpr size_t kChunkCap = 64u;
	static constexpr size_t kChunkShift = 6u;
	static constexpr uint32_t kChunkMask = static_cast<uint32_t>( kChunkCap - 1u );
	static constexpr size_t kRawChunks = MaxRelations + ( MaxFacts / kChunkCap ) + 1u;
	static constexpr size_t kMaxChunks = ( MaxFacts < kRawChunks ) ? MaxFacts : kRawChunks;
	static constexpr bool kUse16BitHandle = ( kMaxChunks * kChunkCap <= 65534u );
	using HandleT = std::conditional_t<kUse16BitHandle, uint16_t, uint32_t>;
	static constexpr HandleT kEmptyHandle = static_cast<HandleT>( ~HandleT( 0u ) );
	static constexpr HandleT kTombstoneHandle = static_cast<HandleT>( kEmptyHandle - HandleT( 1u ) );

	// Compact per-relation dense SoA chunk (64 rows, 16-byte aligned columns).
	// Intentionally trivial so WorldStateBase::clear() only resets the small
	// 16-bit index tables (~4.5 KiB) without zeroing untouched chunks.
	struct RelChunk {
		alignas( 16 ) std::array<uint32_t, kChunkCap> col0;
		alignas( 16 ) std::array<uint32_t, kChunkCap> col1;
		alignas( 16 ) std::array<uint32_t, kChunkCap> col2;
		alignas( 16 ) std::array<uint32_t, kChunkCap> col3;
		std::array<uint8_t, kChunkCap> arity;
		std::array<HandleT, kChunkCap> prevInKey;
		std::array<HandleT, kChunkCap> nextInKey;
		uint64_t activeMask;
		HandleT prevChunk;
		HandleT nextChunk;
		uint16_t relation;
		uint8_t highWater;
		uint8_t uniformArity;
	};

	std::array<RelChunk, kMaxChunks> chunks_;

	std::array<HandleT, MaxRelations> relHead_{};
	std::array<HandleT, MaxRelations> relTail_{};
	std::array<uint32_t, MaxRelations> relCount_{};

	std::array<HandleT, KeyBuckets> keyHead_{};
	std::array<HandleT, KeyBuckets> keyTail_{};

	std::array<HandleT, kExactCap> exactTable_{};

	HandleT freeChunkHead_ = kEmptyHandle;
	uint32_t chunkCount_ = 0u;
	uint32_t totalFacts_ = 0u;
	uint32_t tombstones_ = 0u;

	static constexpr HandleT makeHandle( HandleT cIdx, uint32_t slot ) noexcept {
		return static_cast<HandleT>( ( static_cast<uint32_t>( cIdx ) << kChunkShift ) | slot );
	}
	static constexpr HandleT chunkOf( HandleT h ) noexcept {
		return static_cast<HandleT>( static_cast<uint32_t>( h ) >> kChunkShift );
	}
	static constexpr uint32_t slotOf( HandleT h ) noexcept { return static_cast<uint32_t>( h ) & kChunkMask; }

	static constexpr uint64_t mix64( uint64_t x ) noexcept {
		x ^= x >> 30u;
		x *= 0xbf58476d1ce4e5b9ull;
		x ^= x >> 27u;
		x *= 0x94d049bb133111ebull;
		return x ^ ( x >> 31u );
	}

	static size_t keyBucket( uint16_t rel, uint32_t key0 ) noexcept {
		const uint64_t packed = ( uint64_t( rel ) << 32u ) | uint64_t( key0 );
#if defined( __ARM_FEATURE_CRC32 )
		return static_cast<size_t>( __crc32cd( 0x9e3779b9u, packed ) ) & kKeyMask;
#else
		return static_cast<size_t>( ( packed * 0x9e3779b97f4a7c15ull ) >> 32u ) & kKeyMask;
#endif
	}

	static size_t exactBucket( uint16_t rel, uint8_t arity, uint32_t f0, uint32_t f1, uint32_t f2,
							   uint32_t f3 ) noexcept {
		const uint64_t w0 = ( uint64_t( rel ) << 40u ) | ( uint64_t( arity ) << 32u ) | uint64_t( f0 );
		const uint64_t w1 = ( uint64_t( f2 ) << 32u ) | uint64_t( f1 );
#if defined( __ARM_FEATURE_CRC32 )
		uint32_t h = __crc32cd( 0x9e3779b9u, w0 );
		if ( arity > 1u )
			h = __crc32cd( h, w1 );
		if ( arity > 3u )
			h = __crc32cw( h, f3 );
		return static_cast<size_t>( h ) & kExactMask;
#else
		const uint64_t h =
			( w0 ^ ( w1 * 0xbf58476d1ce4e5b9ull ) ^ ( uint64_t( f3 ) * 0x94d049bb133111ebull ) ) *
			0x9e3779b97f4a7c15ull;
		return static_cast<size_t>( h >> 32u ) & kExactMask;
#endif
	}

	static void zeroQuadTail( RelChunk& c, uint32_t count ) noexcept {
		const uint32_t limit = ( count + 3u ) & ~3u;
		for ( uint32_t s = count; s < limit; ++s ) {
			c.col0[s] = 0u;
			c.col1[s] = 0u;
			c.col2[s] = 0u;
			c.col3[s] = 0u;
		}
	}

	static uint64_t computeChunkMatchMask( const RelChunk& c, uint8_t arity,
										   const std::array<uint32_t, kMaxTupleArity>& pat ) noexcept {
		const uint64_t active = c.activeMask;
		if ( active == 0u )
			return 0u;
		const bool checkArity = ( c.uniformArity != arity );
		const bool c0 = ( arity >= 1u && pat[0] != kAny );
		const bool c1 = ( arity >= 2u && pat[1] != kAny );
		const bool c2 = ( arity >= 3u && pat[2] != kAny );
		const bool c3 = ( arity >= 4u && pat[3] != kAny );

		if ( !checkArity && !c0 && !c1 && !c2 && !c3 )
			return active;

#if defined( __ARM_NEON ) && defined( __aarch64__ )
		if ( !checkArity ) {
			static constexpr uint32_t kLaneBits[4] = { 1u, 2u, 4u, 8u };
			const uint32x4_t vBits = vld1q_u32( kLaneBits );
			const uint32x4_t vp0 = vdupq_n_u32( pat[0] );
			const uint32x4_t vp1 = vdupq_n_u32( pat[1] );
			const uint32x4_t vp2 = vdupq_n_u32( pat[2] );
			const uint32x4_t vp3 = vdupq_n_u32( pat[3] );
			const uint32_t limit = ( static_cast<uint32_t>( c.highWater ) + 3u ) & ~3u;
			uint64_t matchMask = 0u;
			for ( uint32_t r = 0u; r < limit; r += 4u ) {
				if ( ( ( active >> r ) & 0xFu ) == 0u )
					continue;
				uint32x4_t m = vdupq_n_u32( 0xFFFFFFFFu );
				if ( c0 )
					m = vandq_u32( m, vceqq_u32( vld1q_u32( c.col0.data() + r ), vp0 ) );
				if ( c1 )
					m = vandq_u32( m, vceqq_u32( vld1q_u32( c.col1.data() + r ), vp1 ) );
				if ( c2 )
					m = vandq_u32( m, vceqq_u32( vld1q_u32( c.col2.data() + r ), vp2 ) );
				if ( c3 )
					m = vandq_u32( m, vceqq_u32( vld1q_u32( c.col3.data() + r ), vp3 ) );
				const uint32_t bits4 = vaddvq_u32( vandq_u32( m, vBits ) );
				matchMask |= ( uint64_t( bits4 ) << r );
			}
			return matchMask & active;
		}
#endif
		uint64_t matchMask = 0u;
		for ( uint64_t m = active; m; m &= m - 1u ) {
			const uint32_t s = static_cast<uint32_t>( std::countr_zero( m ) );
			if ( checkArity && c.arity[s] != arity )
				continue;
			if ( c0 && c.col0[s] != pat[0] )
				continue;
			if ( c1 && c.col1[s] != pat[1] )
				continue;
			if ( c2 && c.col2[s] != pat[2] )
				continue;
			if ( c3 && c.col3[s] != pat[3] )
				continue;
			matchMask |= ( uint64_t( 1u ) << s );
		}
		return matchMask;
	}

	HandleT findExactSlot( uint16_t rel, uint8_t arity, uint32_t f0, uint32_t f1, uint32_t f2, uint32_t f3,
						   size_t& outTablePos ) const noexcept {
		size_t pos = exactBucket( rel, arity, f0, f1, f2, f3 );
		size_t firstTomb = kExactCap;
		for ( size_t step = 0u; step < kExactCap; ++step ) {
			const HandleT entry = exactTable_[pos];
			if ( entry == kEmptyHandle ) {
				outTablePos = ( firstTomb != kExactCap ) ? firstTomb : pos;
				return kEmptyHandle;
			}
			if ( entry == kTombstoneHandle ) {
				if ( firstTomb == kExactCap )
					firstTomb = pos;
			} else {
				const auto& c = chunks_[chunkOf( entry )];
				const uint32_t s = slotOf( entry );
				if ( c.relation == rel && c.arity[s] == arity && c.col0[s] == f0 &&
					 ( arity < 2u || c.col1[s] == f1 ) && ( arity < 3u || c.col2[s] == f2 ) &&
					 ( arity < 4u || c.col3[s] == f3 ) ) {
					outTablePos = pos;
					return entry;
				}
			}
			pos = ( pos + 1u ) & kExactMask;
		}
		outTablePos = firstTomb;
		return kEmptyHandle;
	}

	HandleT allocChunk( uint16_t rel ) noexcept {
		HandleT cIdx = kEmptyHandle;
		if ( freeChunkHead_ != kEmptyHandle ) {
			cIdx = freeChunkHead_;
			freeChunkHead_ = chunks_[cIdx].nextChunk;
		} else if ( chunkCount_ < kMaxChunks ) {
			cIdx = static_cast<HandleT>( chunkCount_++ );
		} else {
			return kEmptyHandle;
		}
		auto& c = chunks_[cIdx];
		c.activeMask = 0u;
		c.prevChunk = kEmptyHandle;
		c.nextChunk = kEmptyHandle;
		c.relation = rel;
		c.highWater = 0u;
		c.uniformArity = 0u;
		return cIdx;
	}

	void unlinkAndFreeChunk( HandleT cIdx ) noexcept {
		auto& c = chunks_[cIdx];
		const uint16_t rel = c.relation;
		const HandleT pc = c.prevChunk;
		const HandleT nc = c.nextChunk;
		if ( pc != kEmptyHandle )
			chunks_[pc].nextChunk = nc;
		else
			relHead_[rel] = nc;
		if ( nc != kEmptyHandle )
			chunks_[nc].prevChunk = pc;
		else
			relTail_[rel] = pc;
		c.nextChunk = freeChunkHead_;
		freeChunkHead_ = cIdx;
	}

	void compactSingleChunk( HandleT cIdx ) noexcept {
		auto& c = chunks_[cIdx];
		uint32_t dst = 0u;
		uint8_t ua = 0u;
		for ( uint64_t m = c.activeMask; m; m &= m - 1u ) {
			const uint32_t src = static_cast<uint32_t>( std::countr_zero( m ) );
			if ( dst != src ) {
				c.col0[dst] = c.col0[src];
				c.col1[dst] = c.col1[src];
				c.col2[dst] = c.col2[src];
				c.col3[dst] = c.col3[src];
				c.arity[dst] = c.arity[src];
			}
			const uint8_t ar = c.arity[dst];
			ua = ( ua == 0u ) ? ar : ( ua == ar ? ua : uint8_t( 0xFFu ) );
			++dst;
		}
		c.activeMask = ( dst == kChunkCap ) ? ~uint64_t( 0u ) : ( ( uint64_t( 1u ) << dst ) - 1u );
		c.highWater = static_cast<uint8_t>( dst );
		c.uniformArity = ua;
		zeroQuadTail( c, dst );
	}

	void rehashExactTable() noexcept {
		exactTable_.fill( kEmptyHandle );
		tombstones_ = 0u;
		for ( uint16_t rel = 0u; rel < MaxRelations; ++rel ) {
			for ( HandleT cIdx = relHead_[rel]; cIdx != kEmptyHandle; cIdx = chunks_[cIdx].nextChunk ) {
				const auto& c = chunks_[cIdx];
				for ( uint64_t m = c.activeMask; m; m &= m - 1u ) {
					const uint32_t s = static_cast<uint32_t>( std::countr_zero( m ) );
					size_t pos = exactBucket( rel, c.arity[s], c.col0[s], c.col1[s], c.col2[s], c.col3[s] );
					while ( exactTable_[pos] != kEmptyHandle )
						pos = ( pos + 1u ) & kExactMask;
					exactTable_[pos] = makeHandle( cIdx, s );
				}
			}
		}
	}

	void rebuildIndices() noexcept {
		exactTable_.fill( kEmptyHandle );
		keyHead_.fill( kEmptyHandle );
		keyTail_.fill( kEmptyHandle );
		tombstones_ = 0u;
		for ( uint16_t rel = 0u; rel < MaxRelations; ++rel ) {
			for ( HandleT cIdx = relHead_[rel]; cIdx != kEmptyHandle; cIdx = chunks_[cIdx].nextChunk ) {
				auto& c = chunks_[cIdx];
				for ( uint64_t m = c.activeMask; m; m &= m - 1u ) {
					const uint32_t s = static_cast<uint32_t>( std::countr_zero( m ) );
					const HandleT h = makeHandle( cIdx, s );
					size_t pos = exactBucket( rel, c.arity[s], c.col0[s], c.col1[s], c.col2[s], c.col3[s] );
					while ( exactTable_[pos] != kEmptyHandle )
						pos = ( pos + 1u ) & kExactMask;
					exactTable_[pos] = h;
					const size_t kb = keyBucket( rel, c.col0[s] );
					const HandleT oldTail = keyTail_[kb];
					c.prevInKey[s] = oldTail;
					c.nextInKey[s] = kEmptyHandle;
					if ( oldTail != kEmptyHandle )
						chunks_[chunkOf( oldTail )].nextInKey[slotOf( oldTail )] = h;
					else
						keyHead_[kb] = h;
					keyTail_[kb] = h;
				}
			}
		}
	}

	void compactAllChunks() noexcept {
		for ( uint16_t rel = 0u; rel < MaxRelations; ++rel ) {
			HandleT dstC = relHead_[rel];
			if ( dstC == kEmptyHandle )
				continue;
			HandleT srcC = dstC;
			uint32_t dstSlot = 0u;
			uint8_t dstUa = 0u;
			uint64_t dstMask = 0u;
			while ( srcC != kEmptyHandle ) {
				const HandleT nextSrc = chunks_[srcC].nextChunk;
				uint64_t m = chunks_[srcC].activeMask;
				while ( m ) {
					const uint32_t srcSlot = static_cast<uint32_t>( std::countr_zero( m ) );
					m &= m - 1u;
					if ( dstSlot == kChunkCap ) {
						chunks_[dstC].activeMask = dstMask;
						chunks_[dstC].highWater = static_cast<uint8_t>( dstSlot );
						chunks_[dstC].uniformArity = dstUa;
						dstC = chunks_[dstC].nextChunk;
						dstSlot = 0u;
						dstUa = 0u;
						dstMask = 0u;
					}
					if ( dstC != srcC || dstSlot != srcSlot ) {
						chunks_[dstC].col0[dstSlot] = chunks_[srcC].col0[srcSlot];
						chunks_[dstC].col1[dstSlot] = chunks_[srcC].col1[srcSlot];
						chunks_[dstC].col2[dstSlot] = chunks_[srcC].col2[srcSlot];
						chunks_[dstC].col3[dstSlot] = chunks_[srcC].col3[srcSlot];
						chunks_[dstC].arity[dstSlot] = chunks_[srcC].arity[srcSlot];
					}
					const uint8_t ar = chunks_[dstC].arity[dstSlot];
					dstUa = ( dstUa == 0u ) ? ar : ( dstUa == ar ? dstUa : uint8_t( 0xFFu ) );
					dstMask |= ( uint64_t( 1u ) << dstSlot );
					++dstSlot;
				}
				srcC = nextSrc;
			}
			chunks_[dstC].activeMask = dstMask;
			chunks_[dstC].highWater = static_cast<uint8_t>( dstSlot );
			chunks_[dstC].uniformArity = dstUa;
			zeroQuadTail( chunks_[dstC], dstSlot );
			HandleT extra = chunks_[dstC].nextChunk;
			chunks_[dstC].nextChunk = kEmptyHandle;
			relTail_[rel] = dstC;
			while ( extra != kEmptyHandle ) {
				const HandleT nextExtra = chunks_[extra].nextChunk;
				chunks_[extra].nextChunk = freeChunkHead_;
				freeChunkHead_ = extra;
				extra = nextExtra;
			}
		}
		rebuildIndices();
	}

	void unlinkSlot( HandleT h ) noexcept {
		const HandleT cIdx = chunkOf( h );
		const uint32_t s = slotOf( h );
		auto& c = chunks_[cIdx];
		const uint16_t rel = c.relation;

		// O(1) unlink from primary-key (relation, field[0]) bucket chain
		const size_t kb = keyBucket( rel, c.col0[s] );
		const HandleT pk = c.prevInKey[s];
		const HandleT nk = c.nextInKey[s];
		if ( pk != kEmptyHandle )
			chunks_[chunkOf( pk )].nextInKey[slotOf( pk )] = nk;
		else
			keyHead_[kb] = nk;
		if ( nk != kEmptyHandle )
			chunks_[chunkOf( nk )].prevInKey[slotOf( nk )] = pk;
		else
			keyTail_[kb] = pk;

		// O(1) clear bit in dense SoA chunk activeMask
		c.activeMask &= ~( uint64_t( 1u ) << s );
		--relCount_[rel];
		--totalFacts_;
		if ( c.activeMask == 0u )
			unlinkAndFreeChunk( cIdx );
	}

public:
	static constexpr size_t kMaxFacts = MaxFacts;
	static constexpr size_t kMaxRelations = MaxRelations;
	static constexpr size_t kKeyBuckets = KeyBuckets;

	WorldStateBase() noexcept { clear(); }

	void clear() noexcept {
		relHead_.fill( kEmptyHandle );
		relTail_.fill( kEmptyHandle );
		relCount_.fill( 0u );
		keyHead_.fill( kEmptyHandle );
		keyTail_.fill( kEmptyHandle );
		exactTable_.fill( kEmptyHandle );
		freeChunkHead_ = kEmptyHandle;
		chunkCount_ = 0u;
		totalFacts_ = 0u;
		tombstones_ = 0u;
	}

	uint32_t totalFacts() const noexcept { return totalFacts_; }
	static constexpr size_t capacity() noexcept { return MaxFacts; }
	uint32_t count( uint16_t relation ) const noexcept {
		return relation < MaxRelations ? relCount_[relation] : 0u;
	}

	// Assert a typed relational tuple. Returns false if duplicate or capacity full.
	bool assertFact( uint16_t relation, uint8_t arity, uint32_t f0 = 0u, uint32_t f1 = 0u, uint32_t f2 = 0u,
					 uint32_t f3 = 0u ) noexcept {
		if ( relation >= MaxRelations || arity == 0u || arity > kMaxTupleArity )
			return false;
		const uint32_t a0 = f0;
		const uint32_t a1 = ( arity >= 2u ) ? f1 : 0u;
		const uint32_t a2 = ( arity >= 3u ) ? f2 : 0u;
		const uint32_t a3 = ( arity >= 4u ) ? f3 : 0u;

		if ( tombstones_ > kExactCap / 4u )
			rehashExactTable();

		size_t tablePos = 0u;
		if ( findExactSlot( relation, arity, a0, a1, a2, a3, tablePos ) != kEmptyHandle )
			return false; // Duplicate fact suppressed
		if ( totalFacts_ >= MaxFacts )
			return false;

		bool indicesRebuilt = false;
		HandleT cIdx = relTail_[relation];
		if ( cIdx != kEmptyHandle && chunks_[cIdx].highWater == kChunkCap &&
			 chunks_[cIdx].activeMask != ~uint64_t( 0u ) ) {
			compactSingleChunk( cIdx );
			rebuildIndices();
			indicesRebuilt = true;
		}
		if ( cIdx == kEmptyHandle || chunks_[cIdx].highWater == kChunkCap ) {
			HandleT nc = allocChunk( relation );
			if ( nc == kEmptyHandle ) {
				compactAllChunks();
				indicesRebuilt = true;
				cIdx = relTail_[relation];
				if ( cIdx == kEmptyHandle || chunks_[cIdx].highWater == kChunkCap ) {
					nc = allocChunk( relation );
					if ( nc == kEmptyHandle )
						return false;
				}
			}
			if ( nc != kEmptyHandle ) {
				chunks_[nc].prevChunk = cIdx;
				chunks_[nc].nextChunk = kEmptyHandle;
				if ( cIdx != kEmptyHandle )
					chunks_[cIdx].nextChunk = nc;
				else
					relHead_[relation] = nc;
				relTail_[relation] = nc;
				cIdx = nc;
			}
		}

		if ( indicesRebuilt )
			(void)findExactSlot( relation, arity, a0, a1, a2, a3, tablePos );

		auto& c = chunks_[cIdx];
		const uint32_t slot = c.highWater++;
		if ( ( slot & 3u ) == 0u ) {
			c.col0[slot + 1u] = c.col0[slot + 2u] = c.col0[slot + 3u] = 0u;
			c.col1[slot + 1u] = c.col1[slot + 2u] = c.col1[slot + 3u] = 0u;
			c.col2[slot + 1u] = c.col2[slot + 2u] = c.col2[slot + 3u] = 0u;
			c.col3[slot + 1u] = c.col3[slot + 2u] = c.col3[slot + 3u] = 0u;
		}
		c.col0[slot] = a0;
		c.col1[slot] = a1;
		c.col2[slot] = a2;
		c.col3[slot] = a3;
		c.arity[slot] = arity;
		c.activeMask |= ( uint64_t( 1u ) << slot );
		c.uniformArity =
			( c.uniformArity == 0u ) ? arity : ( c.uniformArity == arity ? arity : uint8_t( 0xFFu ) );

		// Append to (relation, field[0]) primary-key hash bucket tail
		const HandleT h = makeHandle( cIdx, slot );
		const size_t kb = keyBucket( relation, a0 );
		const HandleT oldKeyTail = keyTail_[kb];
		c.prevInKey[slot] = oldKeyTail;
		c.nextInKey[slot] = kEmptyHandle;
		if ( oldKeyTail != kEmptyHandle )
			chunks_[chunkOf( oldKeyTail )].nextInKey[slotOf( oldKeyTail )] = h;
		else
			keyHead_[kb] = h;
		keyTail_[kb] = h;

		if ( exactTable_[tablePos] == kTombstoneHandle && tombstones_ > 0u )
			--tombstones_;
		exactTable_[tablePos] = h;
		++relCount_[relation];
		++totalFacts_;
		return true;
	}

	bool retractFact( uint16_t relation, uint8_t arity, uint32_t f0 = 0u, uint32_t f1 = 0u, uint32_t f2 = 0u,
					  uint32_t f3 = 0u ) noexcept {
		if ( relation >= MaxRelations || arity == 0u || arity > kMaxTupleArity || relCount_[relation] == 0u )
			return false;
		const uint32_t a1 = ( arity >= 2u ) ? f1 : 0u;
		const uint32_t a2 = ( arity >= 3u ) ? f2 : 0u;
		const uint32_t a3 = ( arity >= 4u ) ? f3 : 0u;

		size_t tablePos = 0u;
		const HandleT h = findExactSlot( relation, arity, f0, a1, a2, a3, tablePos );
		if ( h == kEmptyHandle )
			return false;

		exactTable_[tablePos] = kTombstoneHandle;
		++tombstones_;
		unlinkSlot( h );
		if ( tombstones_ > kExactCap / 4u )
			rehashExactTable();
		return true;
	}

	// Retract every fact matching the wildcard pattern (useful for replacing dynamic roles/slots).
	uint32_t retractMatching( uint16_t relation, uint8_t arity, uint32_t p0 = kAny, uint32_t p1 = kAny,
							  uint32_t p2 = kAny, uint32_t p3 = kAny ) noexcept {
		if ( relation >= MaxRelations || arity == 0u || arity > kMaxTupleArity || relCount_[relation] == 0u )
			return 0u;
		const std::array<uint32_t, kMaxTupleArity> pat{ p0, p1, p2, p3 };
		uint32_t removed = 0u;
		if ( p0 != kAny ) {
			HandleT h = keyHead_[keyBucket( relation, p0 )];
			while ( h != kEmptyHandle ) {
				const HandleT cIdx = chunkOf( h );
				const uint32_t s = slotOf( h );
				const auto& c = chunks_[cIdx];
				const HandleT nextH = c.nextInKey[s];
				if ( c.relation == relation && c.arity[s] == arity && c.col0[s] == p0 &&
					 ( arity < 2u || p1 == kAny || c.col1[s] == p1 ) &&
					 ( arity < 3u || p2 == kAny || c.col2[s] == p2 ) &&
					 ( arity < 4u || p3 == kAny || c.col3[s] == p3 ) ) {
					size_t tablePos = 0u;
					if ( findExactSlot( relation, arity, c.col0[s], c.col1[s], c.col2[s], c.col3[s],
										tablePos ) == h ) {
						exactTable_[tablePos] = kTombstoneHandle;
						++tombstones_;
					}
					unlinkSlot( h );
					++removed;
				}
				h = nextH;
			}
		} else {
			HandleT cIdx = relHead_[relation];
			while ( cIdx != kEmptyHandle ) {
				const HandleT nextC = chunks_[cIdx].nextChunk;
				uint64_t matches = computeChunkMatchMask( chunks_[cIdx], arity, pat );
				while ( matches ) {
					const uint32_t s = static_cast<uint32_t>( std::countr_zero( matches ) );
					matches &= matches - 1u;
					const auto& c = chunks_[cIdx];
					const HandleT h = makeHandle( cIdx, s );
					size_t tablePos = 0u;
					if ( findExactSlot( relation, arity, c.col0[s], c.col1[s], c.col2[s], c.col3[s],
										tablePos ) == h ) {
						exactTable_[tablePos] = kTombstoneHandle;
						++tombstones_;
					}
					unlinkSlot( h );
					++removed;
				}
				cIdx = nextC;
			}
		}
		if ( tombstones_ > kExactCap / 4u )
			rehashExactTable();
		return removed;
	}

	// =========================================================================
	// Strictly Read-Only Query Interface (const noexcept, 0 heap allocations)
	// =========================================================================

	template <uint8_t Arity>
	bool containsExact( uint16_t relation, uint32_t f0, uint32_t f1 = 0u, uint32_t f2 = 0u,
						uint32_t f3 = 0u ) const noexcept {
		static_assert( Arity >= 1u && Arity <= kMaxTupleArity );
		if ( relation >= MaxRelations || relCount_[relation] == 0u )
			return false;
		const uint32_t a1 = ( Arity >= 2u ) ? f1 : 0u;
		const uint32_t a2 = ( Arity >= 3u ) ? f2 : 0u;
		const uint32_t a3 = ( Arity >= 4u ) ? f3 : 0u;
		size_t pos = exactBucket( relation, Arity, f0, a1, a2, a3 );
		for ( size_t step = 0u; step < kExactCap; ++step ) {
			const HandleT entry = exactTable_[pos];
			if ( entry == kEmptyHandle )
				return false;
			if ( entry != kTombstoneHandle ) {
				const auto& c = chunks_[chunkOf( entry )];
				const uint32_t s = slotOf( entry );
				if ( c.relation == relation && c.arity[s] == Arity && c.col0[s] == f0 ) {
					if constexpr ( Arity == 1u )
						return true;
					else if constexpr ( Arity == 2u ) {
						if ( c.col1[s] == a1 )
							return true;
					} else if constexpr ( Arity == 3u ) {
						if ( c.col1[s] == a1 && c.col2[s] == a2 )
							return true;
					} else {
						if ( c.col1[s] == a1 && c.col2[s] == a2 && c.col3[s] == a3 )
							return true;
					}
				}
			}
			pos = ( pos + 1u ) & kExactMask;
		}
		return false;
	}

	bool containsExact( uint16_t relation, uint8_t arity,
						const std::array<uint32_t, kMaxTupleArity>& fields ) const noexcept {
		if ( relation >= MaxRelations || arity == 0u || arity > kMaxTupleArity || relCount_[relation] == 0u )
			return false;
		size_t pos = 0u;
		return findExactSlot( relation, arity, fields[0], ( arity >= 2u ) ? fields[1] : 0u,
							  ( arity >= 3u ) ? fields[2] : 0u, ( arity >= 4u ) ? fields[3] : 0u,
							  pos ) != kEmptyHandle;
	}

	bool findFirstKeyed2( uint16_t relation, uint32_t key0, uint32_t& outF1 ) const noexcept {
		if ( relation >= MaxRelations || relCount_[relation] == 0u )
			return false;
		for ( HandleT h = keyHead_[keyBucket( relation, key0 )]; h != kEmptyHandle; ) {
			const auto& c = chunks_[chunkOf( h )];
			const uint32_t s = slotOf( h );
			if ( c.relation == relation && c.arity[s] == 2u && c.col0[s] == key0 ) {
				outF1 = c.col1[s];
				return true;
			}
			h = c.nextInKey[s];
		}
		return false;
	}

	template <class Fn> void forEachKeyed2( uint16_t relation, uint32_t key0, Fn&& fn ) const noexcept {
		if ( relation >= MaxRelations || relCount_[relation] == 0u )
			return;
		for ( HandleT h = keyHead_[keyBucket( relation, key0 )]; h != kEmptyHandle; ) {
			const auto& c = chunks_[chunkOf( h )];
			const uint32_t s = slotOf( h );
			if ( c.relation == relation && c.arity[s] == 2u && c.col0[s] == key0 )
				fn( c.col1[s] );
			h = c.nextInKey[s];
		}
	}

	QueryCursor openQuery( uint16_t relation, uint8_t arity, uint32_t p0 = kAny, uint32_t p1 = kAny,
						   uint32_t p2 = kAny, uint32_t p3 = kAny ) const noexcept {
		QueryCursor cur{};
		cur.relation = relation;
		cur.arity = arity;
		cur.pattern = { p0, p1, p2, p3 };
		if ( relation >= MaxRelations || arity == 0u || arity > kMaxTupleArity || relCount_[relation] == 0u ) {
			cur.mode = QueryMode::Empty;
			cur.current = kInvalidFact;
			cur.scanMask = 0u;
			return cur;
		}

		const bool allBound = ( p0 != kAny ) && ( arity < 2u || p1 != kAny ) && ( arity < 3u || p2 != kAny ) &&
							  ( arity < 4u || p3 != kAny );

		// Tier 1: Exact O(1) hash lookup when no wildcards exist.
		if ( allBound ) {
			const uint32_t a1 = ( arity >= 2u ) ? p1 : 0u;
			const uint32_t a2 = ( arity >= 3u ) ? p2 : 0u;
			const uint32_t a3 = ( arity >= 4u ) ? p3 : 0u;
			size_t pos = 0u;
			cur.mode = QueryMode::Exact;
			const HandleT h = findExactSlot( relation, arity, p0, a1, a2, a3, pos );
			cur.current = ( h == kEmptyHandle ) ? kInvalidFact : static_cast<uint32_t>( h );
			cur.scanMask = 0u;
			return cur;
		}

		// Tier 2: O(1) primary-key (relation, field[0]) bucket lookup.
		if ( p0 != kAny ) {
			cur.mode = QueryMode::KeyedIndex;
			const HandleT h = keyHead_[keyBucket( relation, p0 )];
			cur.current = ( h == kEmptyHandle ) ? kInvalidFact : static_cast<uint32_t>( h );
			cur.scanMask = 0u;
			return cur;
		}

		// Tier 3: Per-relation dense SoA chunk scan with NEON 4-row SIMD pre-filtering.
		cur.mode = QueryMode::RelationScan;
		HandleT cIdx = relHead_[relation];
		while ( cIdx != kEmptyHandle ) {
			const uint64_t mask = computeChunkMatchMask( chunks_[cIdx], arity, cur.pattern );
			if ( mask != 0u ) {
				cur.current = static_cast<uint32_t>( cIdx );
				cur.scanMask = mask;
				return cur;
			}
			cIdx = chunks_[cIdx].nextChunk;
		}
		cur.current = kInvalidFact;
		cur.scanMask = 0u;
		return cur;
	}

	bool next( QueryCursor& cursor, std::array<uint32_t, kMaxTupleArity>& outFields ) const noexcept {
		if ( cursor.current == kInvalidFact )
			return false;

		if ( cursor.mode == QueryMode::Exact ) {
			const HandleT h = static_cast<HandleT>( cursor.current );
			cursor.current = kInvalidFact;
			const auto& c = chunks_[chunkOf( h )];
			const uint32_t s = slotOf( h );
			outFields = { c.col0[s], c.col1[s], c.col2[s], c.col3[s] };
			return true;
		}

		if ( cursor.mode == QueryMode::RelationScan ) {
			HandleT cIdx = static_cast<HandleT>( cursor.current );
			uint64_t mask = cursor.scanMask;
			while ( mask == 0u ) {
				cIdx = chunks_[cIdx].nextChunk;
				if ( cIdx == kEmptyHandle ) {
					cursor.current = kInvalidFact;
					cursor.scanMask = 0u;
					return false;
				}
				mask = computeChunkMatchMask( chunks_[cIdx], cursor.arity, cursor.pattern );
			}
			const uint32_t s = static_cast<uint32_t>( std::countr_zero( mask ) );
			cursor.current = static_cast<uint32_t>( cIdx );
			cursor.scanMask = mask & ( mask - 1u );
			const auto& c = chunks_[cIdx];
			outFields = { c.col0[s], c.col1[s], c.col2[s], c.col3[s] };
			return true;
		}

		// Tier 2: KeyedIndex (all handles linked in key buckets are live)
		const uint16_t rel = cursor.relation;
		const uint8_t arity = cursor.arity;
		const uint32_t p0 = cursor.pattern[0];
		const uint32_t p1 = cursor.pattern[1];
		const uint32_t p2 = cursor.pattern[2];
		const uint32_t p3 = cursor.pattern[3];
		HandleT h = static_cast<HandleT>( cursor.current );
		while ( h != kEmptyHandle ) {
			const auto& c = chunks_[chunkOf( h )];
			const uint32_t s = slotOf( h );
			const HandleT nextH = c.nextInKey[s];
			if ( c.relation == rel && c.arity[s] == arity && c.col0[s] == p0 &&
				 ( arity < 2u || p1 == kAny || c.col1[s] == p1 ) &&
				 ( arity < 3u || p2 == kAny || c.col2[s] == p2 ) &&
				 ( arity < 4u || p3 == kAny || c.col3[s] == p3 ) ) {
				cursor.current = ( nextH == kEmptyHandle ) ? kInvalidFact : static_cast<uint32_t>( nextH );
				outFields = { c.col0[s], c.col1[s], c.col2[s], c.col3[s] };
				return true;
			}
			h = nextH;
		}
		cursor.current = kInvalidFact;
		return false;
	}

	bool exists( uint16_t relation, uint8_t arity, uint32_t p0 = kAny, uint32_t p1 = kAny, uint32_t p2 = kAny,
				 uint32_t p3 = kAny ) const noexcept {
		if ( relation >= MaxRelations || arity == 0u || arity > kMaxTupleArity || relCount_[relation] == 0u )
			return false;
		const bool allBound = ( p0 != kAny ) && ( arity < 2u || p1 != kAny ) && ( arity < 3u || p2 != kAny ) &&
							  ( arity < 4u || p3 != kAny );
		if ( allBound ) {
			size_t pos = 0u;
			return findExactSlot( relation, arity, p0, ( arity >= 2u ) ? p1 : 0u, ( arity >= 3u ) ? p2 : 0u,
								  ( arity >= 4u ) ? p3 : 0u, pos ) != kEmptyHandle;
		}
		QueryCursor cur = openQuery( relation, arity, p0, p1, p2, p3 );
		if ( cur.mode == QueryMode::RelationScan )
			return cur.current != kInvalidFact;
		std::array<uint32_t, kMaxTupleArity> row{};
		return next( cur, row );
	}

	uint64_t digest() const noexcept {
		uint64_t h = 14695981039346656037ull;
		for ( uint16_t rel = 0u; rel < MaxRelations; ++rel ) {
			for ( HandleT cIdx = relHead_[rel]; cIdx != kEmptyHandle; cIdx = chunks_[cIdx].nextChunk ) {
				const auto& c = chunks_[cIdx];
				for ( uint64_t m = c.activeMask; m; m &= m - 1u ) {
					const uint32_t s = static_cast<uint32_t>( std::countr_zero( m ) );
					const uint8_t ar = c.arity[s];
					h = mix64( h ^ ( ( uint64_t( rel ) << 8u ) | uint64_t( ar ) ) );
					if ( ar >= 1u )
						h = mix64( h ^ c.col0[s] );
					if ( ar >= 2u )
						h = mix64( h ^ c.col1[s] );
					if ( ar >= 3u )
						h = mix64( h ^ c.col2[s] );
					if ( ar >= 4u )
						h = mix64( h ^ c.col3[s] );
				}
			}
		}
		return h;
	}
};

using WorldState = WorldStateBase<512u, 64u, 512u>;

} // namespace engine::ai::htn
