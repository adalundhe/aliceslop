#pragma once

#include "Engine/Core/AllCoreRuntime.hpp"
#include "Engine/Core/Jobs.hpp"
#include "Engine/Core/Config.hpp"
#include "Engine/Core/StartupService.hpp"
#include "Engine/Physics/Collision/RigidGeometry.hpp"
#include "Engine/Physics/Rigid/Types.hpp"

#include <algorithm>
#include <arm_neon.h>
#include <array>
#include <atomic>
#include <bit>
#include <cmath>
#include <cstdint>
#include <limits>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <thread>
#include <utility>
#include <type_traits>
#include <vector>

namespace engine::physics::collision {

struct Qbvh4Config {
	uint32_t parallelMortonThreshold = 512u;
	uint32_t parallelMortonChunk = 64u;
	uint32_t parallelQueryMinCount = 64u;
	uint32_t parallelQueryMinChunk = 16u;
	uint32_t maxWorkerThreads = 0u;
	float defaultLeafMarginCm = skinCm;
	bool operator==( const Qbvh4Config& ) const = default;

	// Both limits include the caller. Zero lets the other limit decide.
	[[nodiscard]] constexpr uint32_t limitWorkers( uint32_t requested ) const noexcept {
		return !maxWorkerThreads ? requested
			   : !requested		 ? maxWorkerThreads
								 : std::min( maxWorkerThreads, requested );
	}

	// Use one range for independent collision queries, including callers that
	// trace different shapes against the same frozen scene. The query owner
	// retains its read lease and commits results after the synchronous join.
	template <class Fn> uint32_t forQueries( size_t count, const Fn& query, uint32_t maxThreads = 0u ) const {
		if ( count == 0u )
			return 0u;
		const uint32_t budget = limitWorkers( maxThreads );
		if ( count >= parallelQueryMinCount && budget != 1u )
			return ::engine::jobs::parallelForGranted( count, parallelQueryMinChunk, budget, query );
		for ( size_t i = 0; i < count; ++i )
			query( i );
		return 1u;
	}

	[[nodiscard]] static engine::core::ConfigResult<Qbvh4Config>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		Qbvh4Config out{};
		out.parallelMortonThreshold = r.requireUint( "parallel_morton_threshold", 16u, 1000000u );
		out.parallelMortonChunk = r.requireUint( "parallel_morton_chunk", 1u, 65536u );
		out.parallelQueryMinCount = r.requireUint( "parallel_query_min_count", 1u, 1000000u );
		out.parallelQueryMinChunk = r.requireUint( "parallel_query_min_chunk", 1u, 65536u );
		out.maxWorkerThreads = r.requireUint( "max_worker_threads", 0u, 256u );
		out.defaultLeafMarginCm = r.requireFloat( "default_leaf_margin_cm", 0.f, 100.f );
		if ( auto status = r.finishStrict(); !status )
			return engine::core::configErr<Qbvh4Config>( std::move( status ).error() );
		return engine::core::configOk<Qbvh4Config>( out );
	}

	[[nodiscard]] static engine::core::ConfigResult<const Qbvh4Config*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<Qbvh4Config>( "Physics/Collision/QBVH4" );
	}
};

// ============================================================================
// Jolt-Caliber Dual-Layer Lock-Free 4-Wide ARM64 NEON SIMD QuadTree Broadphase
//
// - 128-byte cache-line aligned Node4 (exactly 1 Apple Silicon L1/L2 line)
// - Dual-layer architecture:
//     * staticTree  : built once on district/fracture residency (0 rebuilds/tick)
//     * dynamicTree : lock-free atomic AABB expansion on body move +
//                     double-buffered background rebuild/swap without stalling readers
// - 4-wide ARM64 NEON SIMD box overlap, ray slab, and sphere-sweep queries
// - O(1) open-addressing hash map (backward-shift erase, zero tombstones)
// ============================================================================

inline constexpr uint32_t kInvalidBroadphaseSlot = std::numeric_limits<uint32_t>::max();

struct BroadphaseBody {
	uint64_t id = 0;
	V3 minCm{};
	V3 maxCm{};
	uint32_t layerMask = ~0u;
	uint32_t userIndex = 0;
};

struct BroadphaseRayHit {
	uint64_t id = 0;
	uint32_t userIndex = 0;
	uint32_t layerMask = 0;
	float tEnter = 0.f;
	float tExit = 0.f;
	bool isDynamic = false;
};

// O(1) open-addressing hash map (uint64_t id -> uint32_t slot) with backward-shift
// deletion so repeated dynamic spawn/despawn cycles accumulate zero tombstones.
class IdSlotMap {
	struct Entry {
		uint64_t key = 0;
		uint32_t value = kInvalidBroadphaseSlot;
		uint32_t pad = 0;
	};
	std::vector<Entry> table;
	size_t used = 0;
	uint32_t shift = 64;

	static uint32_t home( uint64_t key, uint32_t s ) noexcept {
		return uint32_t( ( key * 0x9e3779b97f4a7c15ULL ) >> s );
	}

	size_t locate( uint64_t key ) const noexcept {
		const size_t mask = table.size() - 1;
		size_t pos = home( key, shift ) & mask;
		while ( table[pos].key && table[pos].key != key )
			pos = ( pos + 1 ) & mask;
		return pos;
	}

	void rehash( size_t newCap ) {
		std::vector<Entry> next( newCap );
		const uint32_t nextShift = 64u - uint32_t( std::countr_zero( newCap ) );
		const size_t mask = newCap - 1;
		for ( const auto& e : table ) {
			if ( !e.key )
				continue;
			size_t pos = home( e.key, nextShift ) & mask;
			while ( next[pos].key )
				pos = ( pos + 1 ) & mask;
			next[pos] = e;
		}
		table.swap( next );
		shift = nextShift;
	}

public:
	void clear() noexcept {
		for ( auto& e : table )
			e.key = 0;
		used = 0;
	}

	void reserve( size_t expected ) {
		const size_t needed = expected + expected / 2 + 8;
		size_t cap = table.empty() ? 16 : table.size();
		while ( cap < needed )
			cap <<= 1;
		if ( cap > table.size() )
			rehash( cap );
	}

	size_t size() const noexcept { return used; }

	uint32_t find( uint64_t key ) const noexcept {
		if ( !key || !used || table.empty() )
			return kInvalidBroadphaseSlot;
		const auto& e = table[locate( key )];
		return e.key == key ? e.value : kInvalidBroadphaseSlot;
	}

	bool insert( uint64_t key, uint32_t value ) {
		if ( !key )
			return false;
		if ( table.empty() || ( used + 1 ) * 10 >= table.size() * 7 )
			rehash( table.empty() ? 16 : table.size() * 2 );
		auto& e = table[locate( key )];
		if ( e.key == key )
			return false;
		e.key = key;
		e.value = value;
		++used;
		return true;
	}

	bool upsert( uint64_t key, uint32_t value ) {
		if ( !key )
			return false;
		if ( table.empty() || ( used + 1 ) * 10 >= table.size() * 7 )
			rehash( table.empty() ? 16 : table.size() * 2 );
		auto& e = table[locate( key )];
		const bool inserted = ( e.key == 0 );
		e.key = key;
		e.value = value;
		if ( inserted )
			++used;
		return inserted;
	}

	bool erase( uint64_t key ) noexcept {
		if ( !key || !used || table.empty() )
			return false;
		size_t vacant = locate( key );
		if ( table[vacant].key != key )
			return false;
		const size_t mask = table.size() - 1;
		for ( size_t i = ( vacant + 1 ) & mask; table[i].key; i = ( i + 1 ) & mask ) {
			const size_t start = home( table[i].key, shift ) & mask;
			if ( ( ( vacant - start ) & mask ) < ( ( i - start ) & mask ) ) {
				table[vacant] = table[i];
				vacant = i;
			}
		}
		table[vacant] = {};
		--used;
		return true;
	}
};

namespace qbvh_detail {

inline void atomicExpandMin( std::atomic<float>& slot, float v ) noexcept {
	float cur = slot.load( std::memory_order_relaxed );
	while ( v < cur &&
			!slot.compare_exchange_weak( cur, v, std::memory_order_release, std::memory_order_relaxed ) ) {
	}
}

inline void atomicExpandMax( std::atomic<float>& slot, float v ) noexcept {
	float cur = slot.load( std::memory_order_relaxed );
	while ( v > cur &&
			!slot.compare_exchange_weak( cur, v, std::memory_order_release, std::memory_order_relaxed ) ) {
	}
}

inline float32x4_t loadAtomic4( const std::atomic<float> ( &a )[4] ) noexcept {
	alignas( 16 ) float tmp[4] = {
		a[0].load( std::memory_order_relaxed ),
		a[1].load( std::memory_order_relaxed ),
		a[2].load( std::memory_order_relaxed ),
		a[3].load( std::memory_order_relaxed ),
	};
	return vld1q_f32( tmp );
}

inline uint32x4_t loadAtomicMask4( const std::atomic<uint32_t> ( &a )[4] ) noexcept {
	alignas( 16 ) uint32_t tmp[4] = {
		a[0].load( std::memory_order_relaxed ),
		a[1].load( std::memory_order_relaxed ),
		a[2].load( std::memory_order_relaxed ),
		a[3].load( std::memory_order_relaxed ),
	};
	return vld1q_u32( tmp );
}

inline uint32_t expandBits10( uint32_t v ) noexcept {
	v = ( v * 0x00010001u ) & 0xFF0000FFu;
	v = ( v * 0x00000101u ) & 0x0F00F00Fu;
	v = ( v * 0x00000011u ) & 0xC30C30C3u;
	v = ( v * 0x00000005u ) & 0x49249249u;
	return v;
}

inline uint32_t morton3D( V3 p, V3 origin, V3 invExtent ) noexcept {
	const float nx = std::clamp( ( p.x - origin.x ) * invExtent.x, 0.f, 1.f );
	const float ny = std::clamp( ( p.y - origin.y ) * invExtent.y, 0.f, 1.f );
	const float nz = std::clamp( ( p.z - origin.z ) * invExtent.z, 0.f, 1.f );
	const uint32_t x = std::min( 1023u, uint32_t( nx * 1023.f ) );
	const uint32_t y = std::min( 1023u, uint32_t( ny * 1023.f ) );
	const uint32_t z = std::min( 1023u, uint32_t( nz * 1023.f ) );
	return ( expandBits10( x ) << 2 ) | ( expandBits10( y ) << 1 ) | expandBits10( z );
}

inline bool scalarBoxOverlap( V3 aMin, V3 aMax, V3 bMin, V3 bMax ) noexcept {
	return aMin.x <= bMax.x && aMax.x >= bMin.x && aMin.y <= bMax.y && aMax.y >= bMin.y && aMin.z <= bMax.z &&
		   aMax.z >= bMin.z;
}

inline bool scalarRayBox( V3 origin, V3 dir, float maxT, V3 bMin, V3 bMax, float& outEnter,
						  float& outExit ) noexcept {
	float tMin = 0.f;
	float tMax = maxT;
	for ( int axis = 0; axis < 3; ++axis ) {
		const float d = dir[axis];
		const float o = origin[axis];
		const float lo = bMin[axis];
		const float hi = bMax[axis];
		if ( std::abs( d ) <= 1e-12f ) {
			if ( o < lo || o > hi )
				return false;
		} else {
			const float inv = 1.f / d;
			float t1 = ( lo - o ) * inv;
			float t2 = ( hi - o ) * inv;
			if ( t1 > t2 )
				std::swap( t1, t2 );
			tMin = std::max( tMin, t1 );
			tMax = std::min( tMax, t2 );
			if ( tMin > tMax )
				return false;
		}
	}
	outEnter = tMin;
	outExit = tMax;
	return true;
}

} // namespace qbvh_detail

// 128-byte aligned 4-wide SIMD QBVH4 node (exact Apple Silicon cache line).
struct alignas( 128 ) Node4 {
	static constexpr int32_t kEmptyLane = std::numeric_limits<int32_t>::min();

	std::atomic<float> minX[4];
	std::atomic<float> minY[4];
	std::atomic<float> minZ[4];
	std::atomic<float> maxX[4];
	std::atomic<float> maxY[4];
	std::atomic<float> maxZ[4];
	// >= 0: child Node4 index; < 0 && != kEmptyLane: leaf -(entryIdx + 1); kEmptyLane: empty
	int32_t child[4];
	std::atomic<uint32_t> layerMask[4];

	Node4() noexcept { reset(); }

	Node4( const Node4& other ) noexcept { copyFrom( other ); }
	Node4& operator=( const Node4& other ) noexcept {
		if ( this != &other )
			copyFrom( other );
		return *this;
	}
	Node4( Node4&& other ) noexcept { copyFrom( other ); }
	Node4& operator=( Node4&& other ) noexcept {
		if ( this != &other )
			copyFrom( other );
		return *this;
	}

	void reset() noexcept {
		constexpr float big = 1e30f;
		for ( int i = 0; i < 4; ++i ) {
			minX[i].store( big, std::memory_order_relaxed );
			minY[i].store( big, std::memory_order_relaxed );
			minZ[i].store( big, std::memory_order_relaxed );
			maxX[i].store( -big, std::memory_order_relaxed );
			maxY[i].store( -big, std::memory_order_relaxed );
			maxZ[i].store( -big, std::memory_order_relaxed );
			child[i] = kEmptyLane;
			layerMask[i].store( 0u, std::memory_order_relaxed );
		}
	}

	void copyFrom( const Node4& o ) noexcept {
		for ( int i = 0; i < 4; ++i ) {
			minX[i].store( o.minX[i].load( std::memory_order_relaxed ), std::memory_order_relaxed );
			minY[i].store( o.minY[i].load( std::memory_order_relaxed ), std::memory_order_relaxed );
			minZ[i].store( o.minZ[i].load( std::memory_order_relaxed ), std::memory_order_relaxed );
			maxX[i].store( o.maxX[i].load( std::memory_order_relaxed ), std::memory_order_relaxed );
			maxY[i].store( o.maxY[i].load( std::memory_order_relaxed ), std::memory_order_relaxed );
			maxZ[i].store( o.maxZ[i].load( std::memory_order_relaxed ), std::memory_order_relaxed );
			child[i] = o.child[i];
			layerMask[i].store( o.layerMask[i].load( std::memory_order_relaxed ), std::memory_order_relaxed );
		}
	}

	void setLane( int lane, V3 lo, V3 hi, int32_t childRef, uint32_t mask ) noexcept {
		minX[lane].store( lo.x, std::memory_order_relaxed );
		minY[lane].store( lo.y, std::memory_order_relaxed );
		minZ[lane].store( lo.z, std::memory_order_relaxed );
		maxX[lane].store( hi.x, std::memory_order_relaxed );
		maxY[lane].store( hi.y, std::memory_order_relaxed );
		maxZ[lane].store( hi.z, std::memory_order_relaxed );
		child[lane] = childRef;
		layerMask[lane].store( mask, std::memory_order_relaxed );
	}

	void expandLaneAtomic( int lane, V3 lo, V3 hi, uint32_t mask = 0u ) noexcept {
		qbvh_detail::atomicExpandMin( minX[lane], lo.x );
		qbvh_detail::atomicExpandMin( minY[lane], lo.y );
		qbvh_detail::atomicExpandMin( minZ[lane], lo.z );
		qbvh_detail::atomicExpandMax( maxX[lane], hi.x );
		qbvh_detail::atomicExpandMax( maxY[lane], hi.y );
		qbvh_detail::atomicExpandMax( maxZ[lane], hi.z );
		if ( mask != 0u )
			layerMask[lane].fetch_or( mask, std::memory_order_release );
	}
};

static_assert( std::atomic<float>::is_always_lock_free );
static_assert( std::atomic<uint32_t>::is_always_lock_free );
static_assert( std::atomic<uint64_t>::is_always_lock_free );
static_assert( sizeof( Node4 ) == 128 );
static_assert( alignof( Node4 ) == 128 );

// 4-wide ARM64 NEON AABB overlap test against query box + layer bitmask.
inline uint32_t testNode4BoxNEON( const Node4& node, V3 qMin, V3 qMax, uint32_t queryLayerMask ) noexcept {
	const float32x4_t nMinX = qbvh_detail::loadAtomic4( node.minX );
	const float32x4_t nMinY = qbvh_detail::loadAtomic4( node.minY );
	const float32x4_t nMinZ = qbvh_detail::loadAtomic4( node.minZ );
	const float32x4_t nMaxX = qbvh_detail::loadAtomic4( node.maxX );
	const float32x4_t nMaxY = qbvh_detail::loadAtomic4( node.maxY );
	const float32x4_t nMaxZ = qbvh_detail::loadAtomic4( node.maxZ );

	const uint32x4_t ox =
		vandq_u32( vcleq_f32( nMinX, vdupq_n_f32( qMax.x ) ), vcgeq_f32( nMaxX, vdupq_n_f32( qMin.x ) ) );
	const uint32x4_t oy =
		vandq_u32( vcleq_f32( nMinY, vdupq_n_f32( qMax.y ) ), vcgeq_f32( nMaxY, vdupq_n_f32( qMin.y ) ) );
	const uint32x4_t oz =
		vandq_u32( vcleq_f32( nMinZ, vdupq_n_f32( qMax.z ) ), vcgeq_f32( nMaxZ, vdupq_n_f32( qMin.z ) ) );
	const uint32x4_t layerOk =
		vtstq_u32( qbvh_detail::loadAtomicMask4( node.layerMask ), vdupq_n_u32( queryLayerMask ) );
	const uint32x4_t hit = vandq_u32( vandq_u32( ox, oy ), vandq_u32( oz, layerOk ) );

	alignas( 16 ) uint32_t lanes[4];
	vst1q_u32( lanes, hit );
	uint32_t mask = 0;
	for ( int k = 0; k < 4; ++k ) {
		if ( lanes[k] && node.child[k] != Node4::kEmptyLane )
			mask |= ( 1u << k );
	}
	return mask;
}

// 4-wide ARM64 NEON raycast / Minkowski-expanded sphere-sweep slab test.
// Uses vld1q_f32 / vfmaq_f32 / vminq_f32 / vmaxq_f32 with exact parallel-axis handling.
inline uint32_t testNode4RayNEON( const Node4& node, V3 origin, V3 invDir, V3 negOrigInv, uint32_t parallelMask,
								  float maxT, float expandRadius, uint32_t queryLayerMask, float outTMin[4],
								  float outTMax[4] ) noexcept {
	float32x4_t nMinX = qbvh_detail::loadAtomic4( node.minX );
	float32x4_t nMinY = qbvh_detail::loadAtomic4( node.minY );
	float32x4_t nMinZ = qbvh_detail::loadAtomic4( node.minZ );
	float32x4_t nMaxX = qbvh_detail::loadAtomic4( node.maxX );
	float32x4_t nMaxY = qbvh_detail::loadAtomic4( node.maxY );
	float32x4_t nMaxZ = qbvh_detail::loadAtomic4( node.maxZ );

	if ( expandRadius > 0.f ) {
		const float32x4_t vR = vdupq_n_f32( expandRadius );
		nMinX = vsubq_f32( nMinX, vR );
		nMinY = vsubq_f32( nMinY, vR );
		nMinZ = vsubq_f32( nMinZ, vR );
		nMaxX = vaddq_f32( nMaxX, vR );
		nMaxY = vaddq_f32( nMaxY, vR );
		nMaxZ = vaddq_f32( nMaxZ, vR );
	}

	float32x4_t tMin = vdupq_n_f32( 0.f );
	float32x4_t tMaxV = vdupq_n_f32( maxT );
	uint32x4_t alive =
		vtstq_u32( qbvh_detail::loadAtomicMask4( node.layerMask ), vdupq_n_u32( queryLayerMask ) );

	if ( ( parallelMask & 1u ) == 0u ) {
		const float32x4_t invX = vdupq_n_f32( invDir.x );
		const float32x4_t noiX = vdupq_n_f32( negOrigInv.x );
		const float32x4_t t1 = vfmaq_f32( noiX, nMinX, invX );
		const float32x4_t t2 = vfmaq_f32( noiX, nMaxX, invX );
		tMin = vmaxq_f32( tMin, vminq_f32( t1, t2 ) );
		tMaxV = vminq_f32( tMaxV, vmaxq_f32( t1, t2 ) );
	} else {
		const float32x4_t ox = vdupq_n_f32( origin.x );
		alive = vandq_u32( alive, vandq_u32( vcleq_f32( nMinX, ox ), vcgeq_f32( nMaxX, ox ) ) );
	}

	if ( ( parallelMask & 2u ) == 0u ) {
		const float32x4_t invY = vdupq_n_f32( invDir.y );
		const float32x4_t noiY = vdupq_n_f32( negOrigInv.y );
		const float32x4_t t1 = vfmaq_f32( noiY, nMinY, invY );
		const float32x4_t t2 = vfmaq_f32( noiY, nMaxY, invY );
		tMin = vmaxq_f32( tMin, vminq_f32( t1, t2 ) );
		tMaxV = vminq_f32( tMaxV, vmaxq_f32( t1, t2 ) );
	} else {
		const float32x4_t oy = vdupq_n_f32( origin.y );
		alive = vandq_u32( alive, vandq_u32( vcleq_f32( nMinY, oy ), vcgeq_f32( nMaxY, oy ) ) );
	}

	if ( ( parallelMask & 4u ) == 0u ) {
		const float32x4_t invZ = vdupq_n_f32( invDir.z );
		const float32x4_t noiZ = vdupq_n_f32( negOrigInv.z );
		const float32x4_t t1 = vfmaq_f32( noiZ, nMinZ, invZ );
		const float32x4_t t2 = vfmaq_f32( noiZ, nMaxZ, invZ );
		tMin = vmaxq_f32( tMin, vminq_f32( t1, t2 ) );
		tMaxV = vminq_f32( tMaxV, vmaxq_f32( t1, t2 ) );
	} else {
		const float32x4_t oz = vdupq_n_f32( origin.z );
		alive = vandq_u32( alive, vandq_u32( vcleq_f32( nMinZ, oz ), vcgeq_f32( nMaxZ, oz ) ) );
	}

	// Conservative 1e-5f slack on FMA slab rounding eliminates boundary misses on internal nodes;
	// leaves apply exact scalar bounds verification.
	const float32x4_t tMaxSlack = vaddq_f32( tMaxV, vdupq_n_f32( 1e-5f ) );
	alive = vandq_u32( alive, vcleq_f32( tMin, tMaxSlack ) );

	alignas( 16 ) uint32_t lanes[4];
	vst1q_u32( lanes, alive );
	vst1q_f32( outTMin, tMin );
	vst1q_f32( outTMax, tMaxV );

	uint32_t mask = 0;
	for ( int k = 0; k < 4; ++k ) {
		if ( lanes[k] && node.child[k] != Node4::kEmptyLane )
			mask |= ( 1u << k );
	}
	return mask;
}

// Single-layer lock-free 4-wide NEON QBVH4 with double-buffered snapshots.
class QuadTree4;
inline const Qbvh4Config& qbvh4Settings( const Qbvh4Config* startup = nullptr ) {
	return core::startupSettings<QuadTree4>( startup );
}

class QuadTree4 {
	struct LiveEntry {
		std::atomic<uint64_t> id{ 0 };
		std::atomic<uint32_t> userIndex{ 0 };
		std::atomic<uint32_t> layerMask{ ~0u };
		std::atomic<uint32_t> seq{ 0 };		// even = stable, odd = writer active
		std::atomic<uint32_t> version{ 0 }; // bumped on every bounds/entry update
		std::atomic<float> minX{ 0.f }, minY{ 0.f }, minZ{ 0.f };
		std::atomic<float> maxX{ 0.f }, maxY{ 0.f }, maxZ{ 0.f };
		std::atomic<bool> active{ false };

		LiveEntry() = default;
		LiveEntry( const LiveEntry& o ) noexcept { copyFrom( o ); }
		LiveEntry& operator=( const LiveEntry& o ) noexcept {
			if ( this != &o )
				copyFrom( o );
			return *this;
		}
		LiveEntry( LiveEntry&& o ) noexcept { copyFrom( o ); }
		LiveEntry& operator=( LiveEntry&& o ) noexcept {
			if ( this != &o )
				copyFrom( o );
			return *this;
		}

		void copyFrom( const LiveEntry& o ) noexcept {
			id.store( o.id.load( std::memory_order_relaxed ), std::memory_order_relaxed );
			userIndex.store( o.userIndex.load( std::memory_order_relaxed ), std::memory_order_relaxed );
			layerMask.store( o.layerMask.load( std::memory_order_relaxed ), std::memory_order_relaxed );
			seq.store( o.seq.load( std::memory_order_relaxed ), std::memory_order_relaxed );
			version.store( o.version.load( std::memory_order_relaxed ), std::memory_order_relaxed );
			minX.store( o.minX.load( std::memory_order_relaxed ), std::memory_order_relaxed );
			minY.store( o.minY.load( std::memory_order_relaxed ), std::memory_order_relaxed );
			minZ.store( o.minZ.load( std::memory_order_relaxed ), std::memory_order_relaxed );
			maxX.store( o.maxX.load( std::memory_order_relaxed ), std::memory_order_relaxed );
			maxY.store( o.maxY.load( std::memory_order_relaxed ), std::memory_order_relaxed );
			maxZ.store( o.maxZ.load( std::memory_order_relaxed ), std::memory_order_relaxed );
			active.store( o.active.load( std::memory_order_relaxed ), std::memory_order_relaxed );
		}

		void writeBounds( V3 lo, V3 hi ) noexcept {
			const uint32_t s = seq.load( std::memory_order_relaxed );
			// Boehm C++20 seqlock protocol: publish odd seq + release fence BEFORE
			// payload stores so ARM64 cannot reorder minX..maxZ ahead of odd seq!
			seq.store( s + 1u, std::memory_order_relaxed );
			std::atomic_thread_fence( std::memory_order_release );
			minX.store( lo.x, std::memory_order_relaxed );
			minY.store( lo.y, std::memory_order_relaxed );
			minZ.store( lo.z, std::memory_order_relaxed );
			maxX.store( hi.x, std::memory_order_relaxed );
			maxY.store( hi.y, std::memory_order_relaxed );
			maxZ.store( hi.z, std::memory_order_relaxed );
			seq.store( s + 2u, std::memory_order_release );
			version.fetch_add( 1u, std::memory_order_release );
		}

		void writeEntry( uint64_t newId, uint32_t newUserIdx, uint32_t newLayerMask, V3 lo, V3 hi,
						 bool isActive ) noexcept {
			const uint32_t s = seq.load( std::memory_order_relaxed );
			seq.store( s + 1u, std::memory_order_relaxed );
			std::atomic_thread_fence( std::memory_order_release );
			id.store( newId, std::memory_order_relaxed );
			userIndex.store( newUserIdx, std::memory_order_relaxed );
			layerMask.store( newLayerMask, std::memory_order_relaxed );
			minX.store( lo.x, std::memory_order_relaxed );
			minY.store( lo.y, std::memory_order_relaxed );
			minZ.store( lo.z, std::memory_order_relaxed );
			maxX.store( hi.x, std::memory_order_relaxed );
			maxY.store( hi.y, std::memory_order_relaxed );
			maxZ.store( hi.z, std::memory_order_relaxed );
			active.store( isActive, std::memory_order_release );
			seq.store( s + 2u, std::memory_order_release );
			version.fetch_add( 1u, std::memory_order_release );
		}

		void writeMetadata( uint32_t newUserIdx, uint32_t newLayerMask, bool isActive ) noexcept {
			const uint32_t s = seq.load( std::memory_order_relaxed );
			seq.store( s + 1u, std::memory_order_relaxed );
			std::atomic_thread_fence( std::memory_order_release );
			userIndex.store( newUserIdx, std::memory_order_relaxed );
			layerMask.store( newLayerMask, std::memory_order_relaxed );
			active.store( isActive, std::memory_order_release );
			seq.store( s + 2u, std::memory_order_release );
			version.fetch_add( 1u, std::memory_order_release );
		}

		// Lock-free seqlock read: returns false if writer is concurrently mid-update
		// so the reader can conservatively use the already-expanded Node4 lane bounds.
		bool tryReadBounds( V3& lo, V3& hi ) const noexcept {
			const uint32_t s0 = seq.load( std::memory_order_acquire );
			if ( ( s0 & 1u ) != 0u )
				return false;
			lo = { minX.load( std::memory_order_relaxed ), minY.load( std::memory_order_relaxed ),
				   minZ.load( std::memory_order_relaxed ) };
			hi = { maxX.load( std::memory_order_relaxed ), maxY.load( std::memory_order_relaxed ),
				   maxZ.load( std::memory_order_relaxed ) };
			std::atomic_thread_fence( std::memory_order_acquire );
			const uint32_t s1 = seq.load( std::memory_order_relaxed );
			return s0 == s1;
		}

		bool tryReadEntry( BroadphaseBody& out, bool& outActive ) const noexcept {
			const uint32_t s0 = seq.load( std::memory_order_acquire );
			if ( ( s0 & 1u ) != 0u )
				return false;
			const bool act = active.load( std::memory_order_relaxed );
			const uint64_t bid = id.load( std::memory_order_relaxed );
			const uint32_t uidx = userIndex.load( std::memory_order_relaxed );
			const uint32_t lmask = layerMask.load( std::memory_order_relaxed );
			const V3 lo{ minX.load( std::memory_order_relaxed ), minY.load( std::memory_order_relaxed ),
						 minZ.load( std::memory_order_relaxed ) };
			const V3 hi{ maxX.load( std::memory_order_relaxed ), maxY.load( std::memory_order_relaxed ),
						 maxZ.load( std::memory_order_relaxed ) };
			std::atomic_thread_fence( std::memory_order_acquire );
			const uint32_t s1 = seq.load( std::memory_order_relaxed );
			if ( s0 != s1 )
				return false;
			outActive = act;
			out = BroadphaseBody{ bid, lo, hi, lmask, uidx };
			return true;
		}
	};

	// Pointer-stable exponential bucket table: existing LiveEntry addresses remain valid
	// across concurrent insertBody() growth so lock-free ReaderGuard queries never UAF.
	class EntryTable {
		static constexpr uint32_t kBaseShift = 6u;
		static constexpr uint32_t kBaseSize = 1u << kBaseShift;
		static constexpr uint32_t kNumBuckets = 27u;

		std::array<std::atomic<LiveEntry*>, kNumBuckets> buckets_{};
		std::atomic<uint32_t> count_{ 0u };

		static void locate( uint32_t slot, uint32_t& outBucket, uint32_t& outOffset ) noexcept {
			const uint64_t shifted = uint64_t( slot ) + uint64_t( kBaseSize );
			const uint32_t msb = 63u - uint32_t( std::countl_zero( shifted ) );
			outBucket = msb - kBaseShift;
			outOffset = uint32_t( shifted - ( 1ULL << msb ) );
		}

		static size_t bucketCapacity( uint32_t bucket ) noexcept { return size_t( kBaseSize ) << bucket; }

		void ensureBucket( uint32_t bucket ) {
			if ( buckets_[bucket].load( std::memory_order_relaxed ) == nullptr ) {
				LiveEntry* block = new LiveEntry[bucketCapacity( bucket )]();
				buckets_[bucket].store( block, std::memory_order_release );
			}
		}

	public:
		EntryTable() noexcept {
			for ( auto& b : buckets_ )
				b.store( nullptr, std::memory_order_relaxed );
		}

		~EntryTable() noexcept {
			for ( auto& b : buckets_ ) {
				LiveEntry* ptr = b.exchange( nullptr, std::memory_order_relaxed );
				delete[] ptr;
			}
		}

		EntryTable( const EntryTable& ) = delete;
		EntryTable& operator=( const EntryTable& ) = delete;
		EntryTable( EntryTable&& ) = delete;
		EntryTable& operator=( EntryTable&& ) = delete;

		size_t size() const noexcept { return size_t( count_.load( std::memory_order_acquire ) ); }
		bool empty() const noexcept { return count_.load( std::memory_order_acquire ) == 0u; }

		void clear() noexcept {
			const uint32_t n = count_.load( std::memory_order_relaxed );
			for ( uint32_t i = 0u; i < n; ++i ) {
				uint32_t b = 0u, off = 0u;
				locate( i, b, off );
				LiveEntry* ptr = buckets_[b].load( std::memory_order_relaxed );
				if ( ptr )
					ptr[off].active.store( false, std::memory_order_relaxed );
			}
			count_.store( 0u, std::memory_order_release );
		}

		void resize( size_t newSize ) {
			const uint32_t n = uint32_t( newSize );
			if ( n > 0u ) {
				uint32_t maxB = 0u, dummyOff = 0u;
				locate( n - 1u, maxB, dummyOff );
				for ( uint32_t b = 0u; b <= maxB; ++b )
					ensureBucket( b );
			}
			for ( uint32_t i = 0u; i < n; ++i ) {
				uint32_t b = 0u, off = 0u;
				locate( i, b, off );
				LiveEntry& e = buckets_[b].load( std::memory_order_relaxed )[off];
				e.active.store( false, std::memory_order_relaxed );
				e.id.store( 0u, std::memory_order_relaxed );
				e.userIndex.store( 0u, std::memory_order_relaxed );
				e.layerMask.store( ~0u, std::memory_order_relaxed );
				e.seq.store( 0u, std::memory_order_relaxed );
				e.version.store( 0u, std::memory_order_relaxed );
			}
			count_.store( n, std::memory_order_release );
		}

		uint32_t appendSlot() {
			const uint32_t slot = count_.load( std::memory_order_relaxed );
			if ( slot >= uint32_t( std::numeric_limits<int32_t>::max() ) )
				throw std::length_error( "QBVH4 leaf collides with the empty lane" );
			uint32_t b = 0u, off = 0u;
			locate( slot, b, off );
			ensureBucket( b );
			LiveEntry& e = buckets_[b].load( std::memory_order_relaxed )[off];
			e.active.store( false, std::memory_order_relaxed );
			e.id.store( 0u, std::memory_order_relaxed );
			e.userIndex.store( 0u, std::memory_order_relaxed );
			e.layerMask.store( ~0u, std::memory_order_relaxed );
			e.seq.store( 0u, std::memory_order_relaxed );
			e.version.store( 0u, std::memory_order_relaxed );
			count_.store( slot + 1u, std::memory_order_release );
			return slot;
		}

		LiveEntry& operator[]( uint32_t slot ) noexcept {
			uint32_t b = 0u, off = 0u;
			locate( slot, b, off );
			return buckets_[b].load( std::memory_order_acquire )[off];
		}

		const LiveEntry& operator[]( uint32_t slot ) const noexcept {
			uint32_t b = 0u, off = 0u;
			locate( slot, b, off );
			return buckets_[b].load( std::memory_order_acquire )[off];
		}
	};

	struct ParentLink {
		int32_t node = -1;
		uint8_t lane = 0;
	};

	struct TreeBuffer {
		std::vector<Node4> nodes;
		std::vector<ParentLink> nodeParent;
		// Maps entry slot -> (nodeIdx, lane) for O(log4 N) lock-free upward bounds expansion.
		std::vector<ParentLink> entryParent;
		std::vector<uint32_t> snapVersion;
		uint64_t topology = 0;
		int32_t root = Node4::kEmptyLane;
		bool built = false;

		void clear() noexcept {
			nodes.clear();
			nodeParent.clear();
			entryParent.clear();
			snapVersion.clear();
			topology = 0;
			root = Node4::kEmptyLane;
			built = false;
		}
	};

	struct alignas( 128 ) ReaderCounter {
		std::atomic<uint32_t> count{ 0 };
	};

	struct ReaderGuard {
		const QuadTree4& tree;
		uint64_t gen;
		uint32_t idx;
		explicit ReaderGuard( const QuadTree4& t ) noexcept : tree( t ) {
			for ( ;; ) {
				gen = tree.publishGen.load( std::memory_order_acquire );
				idx = uint32_t( gen & 1u );
				// ARM64 Dekker/SB handshake: seq_cst increment of readers[idx] before
				// seq_cst re-check of monotonic publishGen pairs with writer's seq_cst store(publishGen)
				// before seq_cst load(readers[old]), closing both Store-Buffering UAF and 1-bit ABA!
				tree.readers[idx].count.fetch_add( 1u, std::memory_order_seq_cst );
				if ( tree.publishGen.load( std::memory_order_seq_cst ) == gen )
					break;
				tree.readers[idx].count.fetch_sub( 1u, std::memory_order_release );
				core::cpuPause();
			}
		}
		~ReaderGuard() noexcept { tree.readers[idx].count.fetch_sub( 1u, std::memory_order_release ); }
		const TreeBuffer& buffer() const noexcept { return tree.buffers[idx]; }
	};

	struct BuildItem {
		uint32_t slot;
		uint32_t morton;
		V3 lo;
		V3 hi;
		V3 centroid;
		uint32_t layerMask;
	};

	// Radix-partition a Morton-sorted range [first, last) at the highest differing Morton bit.
	static uint32_t mortonSplit( const std::vector<BuildItem>& items, uint32_t first, uint32_t last ) noexcept {
		const uint32_t firstCode = items[first].morton;
		const uint32_t lastCode = items[last - 1u].morton;
		if ( firstCode == lastCode )
			return first + ( last - first ) / 2u;
		const uint32_t commonPrefix = uint32_t( std::countl_zero( firstCode ^ lastCode ) );
		uint32_t lo = first;
		uint32_t hi = last - 1u;
		while ( lo + 1u < hi ) {
			const uint32_t mid = lo + ( hi - lo ) / 2u;
			if ( uint32_t( std::countl_zero( firstCode ^ items[mid].morton ) ) > commonPrefix )
				lo = mid;
			else
				hi = mid;
		}
		return lo + 1u;
	}

	static void expandUpwards( TreeBuffer& buf, uint32_t slot, V3 lo, V3 hi, uint32_t mask = 0u ) noexcept {
		if ( slot >= buf.entryParent.size() )
			return;
		ParentLink link = buf.entryParent[slot];
		while ( link.node >= 0 ) {
			buf.nodes[size_t( link.node )].expandLaneAtomic( link.lane, lo, hi, mask );
			link = buf.nodeParent[size_t( link.node )];
		}
	}

	static int32_t buildRecursive( TreeBuffer& buf, std::vector<BuildItem>& items, uint32_t first,
								   uint32_t last, V3& outMin, V3& outMax, uint32_t& outMask ) {
		const uint32_t n = last - first;
		const int32_t nodeIdx = int32_t( buf.nodes.size() );
		buf.nodes.emplace_back();
		buf.nodeParent.push_back( { -1, 0 } );

		// Partition Morton-ordered [first, last) into up to 4 non-empty spatial quadrants
		// (O(log N) binary split per level — beats O(N log N) median nth_element on large scenes!).
		uint32_t segBegin[4]{};
		uint32_t segEnd[4]{};
		uint32_t numChildren = 0;

		if ( n <= 4u ) {
			for ( uint32_t i = 0; i < n; ++i ) {
				segBegin[i] = first + i;
				segEnd[i] = first + i + 1u;
			}
			numChildren = n;
		} else {
			const uint32_t mid = mortonSplit( items, first, last );
			if ( mid - first > 1u ) {
				const uint32_t q1 = mortonSplit( items, first, mid );
				segBegin[numChildren] = first;
				segEnd[numChildren++] = q1;
				segBegin[numChildren] = q1;
				segEnd[numChildren++] = mid;
			} else {
				segBegin[numChildren] = first;
				segEnd[numChildren++] = mid;
			}
			if ( last - mid > 1u ) {
				const uint32_t q3 = mortonSplit( items, mid, last );
				segBegin[numChildren] = mid;
				segEnd[numChildren++] = q3;
				segBegin[numChildren] = q3;
				segEnd[numChildren++] = last;
			} else {
				segBegin[numChildren] = mid;
				segEnd[numChildren++] = last;
			}
		}

		outMin = { 1e30f, 1e30f, 1e30f };
		outMax = { -1e30f, -1e30f, -1e30f };
		outMask = 0u;

		for ( uint32_t lane = 0; lane < numChildren; ++lane ) {
			const uint32_t a = segBegin[lane];
			const uint32_t b = segEnd[lane];
			if ( b - a == 1u ) {
				const auto& it = items[a];
				buf.nodes[size_t( nodeIdx )].setLane( int( lane ), it.lo, it.hi, -int32_t( it.slot ) - 1,
													  it.layerMask );
				buf.entryParent[it.slot] = { nodeIdx, uint8_t( lane ) };
				outMin = simd_min( outMin, it.lo );
				outMax = simd_max( outMax, it.hi );
				outMask |= it.layerMask;
			} else {
				V3 cMin{}, cMax{};
				uint32_t cMask = 0u;
				const int32_t childIdx = buildRecursive( buf, items, a, b, cMin, cMax, cMask );
				buf.nodes[size_t( nodeIdx )].setLane( int( lane ), cMin, cMax, childIdx, cMask );
				buf.nodeParent[size_t( childIdx )] = { nodeIdx, uint8_t( lane ) };
				outMin = simd_min( outMin, cMin );
				outMax = simd_max( outMax, cMax );
				outMask |= cMask;
			}
		}

		return nodeIdx;
	}

	void waitReadersIdle( uint32_t idx ) const noexcept {
		uint32_t spins = 0u;
		while ( readers[idx].count.load( std::memory_order_seq_cst ) != 0u ) {
			if ( spins < 1024u ) {
				++spins;
				core::cpuPause();
			} else {
				std::this_thread::yield();
			}
		}
	}

	EntryTable entries;
	std::vector<uint32_t> freeSlots;
	IdSlotMap idMap;
	TreeBuffer buffers[2];
	// Persistent build scratch buffers reused across rebuilds (zero steady-state allocs).
	std::vector<BuildItem> buildScratch;
	std::vector<BuildItem> radixScratch;
	alignas( 128 ) std::atomic<uint64_t> publishGen{ 0 };
	alignas( 128 ) std::atomic<uint64_t> updateEpoch{ 0 };
	mutable ReaderCounter readers[2];
	Qbvh4Config config{};
	uint64_t rebuildCounter = 0;
	uint64_t refitCounter = 0;
	bool hasUnplacedEntries = false;
	bool isDynamicLayer = false;

	uint32_t activeBufferIndex() const noexcept {
		return uint32_t( publishGen.load( std::memory_order_acquire ) & 1u );
	}

	// 3-pass 10-bit radix sort on 30-bit Morton codes (O(N), zero comparisons!).
	void radixSortMorton( std::vector<BuildItem>& items ) {
		const size_t n = items.size();
		if ( n <= 64 ) {
			std::sort( items.begin(), items.end(), []( const BuildItem& a, const BuildItem& b ) {
				return a.morton < b.morton || ( a.morton == b.morton && a.slot < b.slot );
			} );
			return;
		}
		radixScratch.resize( n );
		constexpr uint32_t kRadixBits = 10;
		constexpr uint32_t kBuckets = 1u << kRadixBits;
		constexpr uint32_t kMask = kBuckets - 1u;
		uint32_t counts[kBuckets];

		BuildItem* src = items.data();
		BuildItem* dst = radixScratch.data();

		for ( uint32_t pass = 0; pass < 3; ++pass ) {
			const uint32_t shift = pass * kRadixBits;
			std::fill_n( counts, kBuckets, 0u );
			for ( size_t i = 0; i < n; ++i )
				++counts[( src[i].morton >> shift ) & kMask];
			uint32_t sum = 0;
			for ( uint32_t b = 0; b < kBuckets; ++b ) {
				const uint32_t c = counts[b];
				counts[b] = sum;
				sum += c;
			}
			for ( size_t i = 0; i < n; ++i ) {
				const uint32_t bucket = ( src[i].morton >> shift ) & kMask;
				dst[counts[bucket]++] = src[i];
			}
			std::swap( src, dst );
		}
		// 3 passes leaves sorted output in radixScratch (src == radixScratch.data()).
		if ( src != items.data() )
			items.swap( radixScratch );
	}

public:
	explicit QuadTree4( bool dynamicLayer = false, const Qbvh4Config& cfg = qbvh4Settings() ) noexcept
		: config( cfg ), isDynamicLayer( dynamicLayer ) {}

	void setConfig( const Qbvh4Config& cfg ) noexcept { config = cfg; }
	const Qbvh4Config& getConfig() const noexcept { return config; }

	uint64_t rebuildCount() const noexcept { return rebuildCounter; }
	uint64_t refitCount() const noexcept { return refitCounter; }
	size_t bodyCount() const noexcept { return idMap.size(); }

	uint32_t findSlot( uint64_t id ) const noexcept { return idMap.find( id ); }

	std::optional<BroadphaseBody> getBody( uint64_t id ) const noexcept {
		uint32_t slot;
		return getBodyWithSlot( id, slot );
	}

	std::optional<BroadphaseBody> getBodyWithSlot( uint64_t id, uint32_t& slot ) const noexcept {
		slot = findSlot( id );
		if ( slot == kInvalidBroadphaseSlot || slot >= entries.size() )
			return std::nullopt;
		const auto& e = entries[slot];
		BroadphaseBody body{};
		bool isActive = false;
		while ( !e.tryReadEntry( body, isActive ) ) {
			core::cpuPause();
		}
		if ( !isActive || body.id != id )
			return std::nullopt;
		return body;
	}

	void clear() {
		// Publish an empty back buffer and drain active readers BEFORE mutating `entries`/`idMap`
		// so concurrent readers never dereference freed `entries` memory!
		const uint64_t curGen = publishGen.load( std::memory_order_acquire );
		const uint32_t old = uint32_t( curGen & 1u );
		const uint32_t back = 1u - old;
		waitReadersIdle( back );
		buffers[back].clear();
		publishGen.store( curGen + 1u, std::memory_order_seq_cst );
		waitReadersIdle( old );
		buffers[old].clear();
		idMap.clear();
		entries.clear();
		freeSlots.clear();
		hasUnplacedEntries = false;
	}

	// Read each body exactly once in slot order while the writer owns the
	// unpublished layer. The callback and its inputs never escape this call.
	template <class Read> uint32_t buildGenerated( size_t count, Read&& read, uint32_t workerLimit = 0u ) {
		// Children encode a leaf as -slot-1. INT32_MIN is the empty lane.
		if ( count > size_t( std::numeric_limits<int32_t>::max() ) )
			throw std::length_error( "QBVH4 input exceeds addressable slots" );
		if ( !entries.empty() || buffers[activeBufferIndex()].built )
			clear();
		try {
			idMap.clear();
			idMap.reserve( count );
			entries.clear();
			freeSlots.clear();
			hasUnplacedEntries = false;
			entries.resize( count );
			for ( uint32_t i = 0; i < uint32_t( count ); ++i ) {
				const auto& b = read( i );
				if ( !b.id )
					throw std::invalid_argument( "QBVH4 body id must be non-zero" );
				if ( !idMap.insert( b.id, i ) )
					throw std::invalid_argument( "QBVH4 duplicate body id" );
				auto& e = entries[i];
				e.writeEntry( b.id, b.userIndex, b.layerMask, b.minCm, b.maxCm, true );
			}
			const uint32_t granted = prepareRebuild( workerLimit );
			commitRebuild();
			const auto& front = buffers[activeBufferIndex()];
			auto& back = buffers[1u - activeBufferIndex()];
			back.nodes.reserve( front.nodes.size() );
			back.nodeParent.reserve( front.nodeParent.size() );
			back.entryParent.reserve( front.entryParent.size() );
			back.snapVersion.reserve( std::max( front.snapVersion.size(), entries.size() ) );
			return granted;
		} catch ( ... ) {
			// A rejected producer must never publish a prefix of an interval.
			clear();
			throw;
		}
	}

	uint32_t build( std::span<const BroadphaseBody> bodies, uint32_t workerLimit = 0u ) {
		return buildGenerated(
			bodies.size(), [&]( uint32_t i ) -> const BroadphaseBody& { return bodies[i]; }, workerLimit );
	}

	// Replace a dense set of moving leaves after the preceding readers join.
	// Read must be a pure lookup into a frozen interval. On a stable roster
	// the identity check precedes the batch, so no stale slot can be refit.
	template <class Read> uint32_t publishDense( size_t count, Read&& read, uint32_t workerLimit = 0u ) {
		static_assert( std::is_nothrow_invocable_r_v<BroadphaseBody, Read&, uint32_t> );
		if ( count != entries.size() || count != bodyCount() || hasUnplacedEntries )
			return buildGenerated( count, read, workerLimit );
		if ( !count )
			return 0u;
		for ( uint32_t i = 0; i < count; ++i ) {
			const auto& src = read( i );
			const auto& dst = entries[i];
			if ( dst.id.load( std::memory_order_relaxed ) != src.id ||
				 dst.userIndex.load( std::memory_order_relaxed ) != src.userIndex ||
				 dst.layerMask.load( std::memory_order_relaxed ) != src.layerMask )
				return buildGenerated( count, read, workerLimit );
		}
		for ( uint32_t i = 0; i < count; ++i ) {
			const auto& body = read( i );
			writeBoundsBatch( i, body.minCm, body.maxCm );
		}
		refit();
		return 0u;
	}

	// Insert a single dynamic body; reuses freed slots, propagates layer masks & bounds
	// immediately if already placed in the active tree, and flags unplaced entries so the
	// next refit() or rebuild() incorporates them.
	uint32_t insertBody( const BroadphaseBody& b ) {
		if ( !b.id )
			throw std::invalid_argument( "QBVH4 body id must be non-zero" );
		const uint32_t existing = idMap.find( b.id );
		if ( existing != kInvalidBroadphaseSlot ) {
			auto& e = entries[existing];
			e.writeMetadata( b.userIndex, b.layerMask, true );
			updateBounds( b.id, b.minCm, b.maxCm );
			return existing;
		}
		uint32_t slot = kInvalidBroadphaseSlot;
		if ( !freeSlots.empty() ) {
			slot = freeSlots.back();
			freeSlots.pop_back();
		} else {
			slot = entries.appendSlot();
		}
		auto& e = entries[slot];
		e.active.store( false, std::memory_order_release );
		e.writeEntry( b.id, b.userIndex, b.layerMask, b.minCm, b.maxCm, false );
		idMap.insert( b.id, slot );

		bool placedInActive = false;
		uint64_t expandedGen = 0u;
		{
			ReaderGuard guard( *this );
			expandedGen = guard.gen;
			TreeBuffer& cur = const_cast<TreeBuffer&>( guard.buffer() );
			if ( cur.built && slot < cur.entryParent.size() ) {
				const ParentLink link = cur.entryParent[slot];
				if ( link.node >= 0 && size_t( link.node ) < cur.nodes.size() &&
					 cur.nodes[size_t( link.node )].child[link.lane] == -int32_t( slot ) - 1 ) {
					expandUpwards( cur, slot, b.minCm, b.maxCm, b.layerMask );
					placedInActive = true;
				}
			}
		}
		e.active.store( true, std::memory_order_release );
		updateEpoch.fetch_add( 1u, std::memory_order_seq_cst );
		if ( placedInActive && publishGen.load( std::memory_order_seq_cst ) != expandedGen ) {
			ReaderGuard guard( *this );
			TreeBuffer& cur = const_cast<TreeBuffer&>( guard.buffer() );
			if ( cur.built && slot < cur.entryParent.size() ) {
				const ParentLink link = cur.entryParent[slot];
				if ( link.node >= 0 && size_t( link.node ) < cur.nodes.size() &&
					 cur.nodes[size_t( link.node )].child[link.lane] == -int32_t( slot ) - 1 ) {
					expandUpwards( cur, slot, b.minCm, b.maxCm, b.layerMask );
				} else {
					placedInActive = false;
				}
			} else {
				placedInActive = false;
			}
		}
		if ( !placedInActive )
			hasUnplacedEntries = true;
		return slot;
	}

	bool removeBody( uint64_t id ) noexcept {
		const uint32_t slot = idMap.find( id );
		if ( slot == kInvalidBroadphaseSlot )
			return false;
		entries[slot].active.store( false, std::memory_order_release );
		idMap.erase( id );
		freeSlots.push_back( slot );
		return true;
	}

	// Direct O(1) slot bounds write without hash lookup or per-body ancestor
	// atomic expansion, for single-writer batch updates immediately followed by refit().
	void writeBoundsBatch( uint32_t slot, V3 minCm, V3 maxCm ) noexcept {
		if ( slot < entries.size() )
			entries[slot].writeBounds( minCm, maxCm );
	}

	// Lock-free atomic bounds expansion on dynamic body movement — safe concurrently
	// with active NEON queries on other cores!
	bool updateBounds( uint64_t id, V3 minCm, V3 maxCm ) noexcept {
		const uint32_t slot = idMap.find( id );
		if ( slot == kInvalidBroadphaseSlot || slot >= entries.size() )
			return false;
		auto& e = entries[slot];
		if ( !e.active.load( std::memory_order_acquire ) )
			return false;
		// Expand ancestor Node4 bounds & layer masks FIRST so concurrent readers never miss the new
		// position/layer, then publish bounds + updateEpoch and re-expand if `commitRebuild()` flipped buffers!
		const uint32_t mask = e.layerMask.load( std::memory_order_acquire );
		uint64_t expandedGen = 0u;
		{
			ReaderGuard guard( *this );
			expandedGen = guard.gen;
			TreeBuffer& cur = const_cast<TreeBuffer&>( guard.buffer() );
			expandUpwards( cur, slot, minCm, maxCm, mask );
		}
		e.writeBounds( minCm, maxCm );
		updateEpoch.fetch_add( 1u, std::memory_order_seq_cst );
		if ( publishGen.load( std::memory_order_seq_cst ) != expandedGen ) {
			ReaderGuard guard( *this );
			TreeBuffer& cur = const_cast<TreeBuffer&>( guard.buffer() );
			expandUpwards( cur, slot, minCm, maxCm, mask );
		}
		return true;
	}

	// Build a tight Morton-LBVH QBVH4 in the inactive back buffer (parallel Morton code
	// generation + O(N) 30-bit radix sort; safe concurrently with active NEON queries!).
	uint32_t prepareRebuild( uint32_t workerLimit = 0u ) {
		uint32_t granted = 0;
		const uint32_t back = 1u - activeBufferIndex();
		waitReadersIdle( back );
		auto& buf = buffers[back];
		buf.clear();
		buf.entryParent.assign( entries.size(), ParentLink{ -1, 0 } );
		buf.snapVersion.assign( entries.size(), 0u );

		buildScratch.clear();
		buildScratch.reserve( entries.size() );
		V3 sceneMin{ 1e30f, 1e30f, 1e30f };
		V3 sceneMax{ -1e30f, -1e30f, -1e30f };
		for ( uint32_t slot = 0; slot < uint32_t( entries.size() ); ++slot ) {
			const auto& e = entries[slot];
			if ( !e.active.load( std::memory_order_acquire ) )
				continue;
			// Load version strictly BEFORE reading bounds so any concurrent write that lands
			// during/after tryReadBounds causes replayDirty() to see version != snapVersion.
			const uint32_t ver = e.version.load( std::memory_order_acquire );
			V3 lo{}, hi{};
			while ( !e.tryReadBounds( lo, hi ) ) {
				core::cpuPause();
			}
			buf.snapVersion[slot] = ver;
			const V3 c = 0.5f * ( lo + hi );
			sceneMin = simd_min( sceneMin, c );
			sceneMax = simd_max( sceneMax, c );
			buildScratch.push_back( { slot, 0u, lo, hi, c, e.layerMask.load( std::memory_order_acquire ) } );
		}

		if ( !buildScratch.empty() ) {
			const V3 ext = sceneMax - sceneMin;
			const V3 invExt{ ext.x > 1e-5f ? 1.f / ext.x : 0.f, ext.y > 1e-5f ? 1.f / ext.y : 0.f,
							 ext.z > 1e-5f ? 1.f / ext.z : 0.f };
			const size_t n = buildScratch.size();
			const uint32_t mortonThreshold = std::max<uint32_t>( 1u, config.parallelMortonThreshold );
			const uint32_t mortonChunk = std::max<uint32_t>( 1u, config.parallelMortonChunk );
			// A caller may constrain this build without mutating the tree's profile.
			const uint32_t budget = config.limitWorkers( workerLimit );
			const auto assign = [&]( size_t i ) {
				buildScratch[i].morton = qbvh_detail::morton3D( buildScratch[i].centroid, sceneMin, invExt );
			};
			if ( n >= mortonThreshold && budget != 1u )
				granted = ::engine::jobs::parallelForGranted( n, mortonChunk, budget, assign );
			else {
				granted = 1;
				for ( size_t i = 0; i < n; ++i )
					assign( i );
			}
			radixSortMorton( buildScratch );

			buf.nodes.reserve( n / 2 + 4 );
			buf.nodeParent.reserve( n / 2 + 4 );
			V3 rootMin{}, rootMax{};
			uint32_t rootMask = 0u;
			buf.root = buildRecursive( buf, buildScratch, 0u, uint32_t( n ), rootMin, rootMax, rootMask );
		}
		buf.topology = rebuildCounter + 1u;
		buf.built = true;
		hasUnplacedEntries = false;
		return granted;
	}

	// Incremental zero-allocation bottom-up AABB refit: tightens existing tree topology
	// in reverse preorder (children always have higher indices than parents!) into the
	// back buffer and swaps atomically without stalling concurrent readers.
	void refit() {
		const uint32_t curIdx = activeBufferIndex();
		const auto& src = buffers[curIdx];
		if ( hasUnplacedEntries || !src.built || src.root == Node4::kEmptyLane || src.nodes.empty() ) {
			rebuild();
			return;
		}
		const uint32_t back = 1u - curIdx;
		waitReadersIdle( back );
		auto& dst = buffers[back];
		// A Morton rebuild can permute every leaf and keep the same root
		// and node count. Publish parent links for that topology as well.
		if ( dst.topology != src.topology || dst.nodes.size() != src.nodes.size() || dst.root != src.root ) {
			dst.topology = src.topology;
			dst.nodes = src.nodes;
			dst.nodeParent = src.nodeParent;
			dst.entryParent = src.entryParent;
			dst.root = src.root;
		} else {
			for ( size_t i = 0; i < src.nodes.size(); ++i )
				for ( int l = 0; l < 4; ++l )
					dst.nodes[i].child[l] = src.nodes[i].child[l];
			if ( dst.entryParent.size() == src.entryParent.size() )
				std::copy( src.entryParent.begin(), src.entryParent.end(), dst.entryParent.begin() );
			else
				dst.entryParent = src.entryParent;
		}
		dst.snapVersion.assign( entries.size(), 0u );

		// Preorder allocation guarantees child node index > parent node index, so
		// walking nodes backwards computes exact bottom-up tight AABBs in a single O(N) pass!
		for ( int32_t ni = int32_t( dst.nodes.size() ) - 1; ni >= 0; --ni ) {
			auto& node = dst.nodes[size_t( ni )];
			for ( int lane = 0; lane < 4; ++lane ) {
				const int32_t ref = node.child[lane];
				if ( ref == Node4::kEmptyLane ) {
					node.setLane( lane, { 1e30f, 1e30f, 1e30f }, { -1e30f, -1e30f, -1e30f }, Node4::kEmptyLane,
								  0u );
					continue;
				}
				if ( ref < 0 ) {
					const uint32_t slot = uint32_t( -ref - 1 );
					if ( slot < entries.size() && entries[slot].active.load( std::memory_order_acquire ) ) {
						const uint32_t ver = entries[slot].version.load( std::memory_order_acquire );
						V3 lo{}, hi{};
						while ( !entries[slot].tryReadBounds( lo, hi ) ) {
							core::cpuPause();
						}
						dst.snapVersion[slot] = ver;
						node.setLane( lane, lo, hi, ref,
									  entries[slot].layerMask.load( std::memory_order_acquire ) );
					} else {
						if ( slot < dst.entryParent.size() )
							dst.entryParent[slot] = { -1, 0 };
						node.setLane( lane, { 1e30f, 1e30f, 1e30f }, { -1e30f, -1e30f, -1e30f },
									  Node4::kEmptyLane, 0u );
					}
				} else {
					const auto& cNode = dst.nodes[size_t( ref )];
					const float32x4_t cMinX = qbvh_detail::loadAtomic4( cNode.minX );
					const float32x4_t cMinY = qbvh_detail::loadAtomic4( cNode.minY );
					const float32x4_t cMinZ = qbvh_detail::loadAtomic4( cNode.minZ );
					const float32x4_t cMaxX = qbvh_detail::loadAtomic4( cNode.maxX );
					const float32x4_t cMaxY = qbvh_detail::loadAtomic4( cNode.maxY );
					const float32x4_t cMaxZ = qbvh_detail::loadAtomic4( cNode.maxZ );
					const V3 lo{ vminvq_f32( cMinX ), vminvq_f32( cMinY ), vminvq_f32( cMinZ ) };
					const V3 hi{ vmaxvq_f32( cMaxX ), vmaxvq_f32( cMaxY ), vmaxvq_f32( cMaxZ ) };
					const uint32_t mask = cNode.layerMask[0].load( std::memory_order_relaxed ) |
										  cNode.layerMask[1].load( std::memory_order_relaxed ) |
										  cNode.layerMask[2].load( std::memory_order_relaxed ) |
										  cNode.layerMask[3].load( std::memory_order_relaxed );
					if ( lo.x <= hi.x )
						node.setLane( lane, lo, hi, ref, mask );
					else
						node.setLane( lane, { 1e30f, 1e30f, 1e30f }, { -1e30f, -1e30f, -1e30f },
									  Node4::kEmptyLane, 0u );
				}
			}
		}
		dst.built = true;
		commitRebuild( true );
	}

	// Atomically publish the prepared back buffer and replay any concurrent moves
	// that happened while prepareRebuild() was in flight.
	void commitRebuild( bool isRefit = false ) noexcept {
		const uint64_t curGen = publishGen.load( std::memory_order_acquire );
		const uint32_t back = 1u - uint32_t( curGen & 1u );
		auto& buf = buffers[back];
		if ( !buf.built )
			return;
		const size_t n = std::min( entries.size(), buf.snapVersion.size() );
		auto replayDirty = [&]() noexcept {
			for ( uint32_t slot = 0; slot < uint32_t( n ); ++slot ) {
				const auto& e = entries[slot];
				if ( !e.active.load( std::memory_order_acquire ) )
					continue;
				const uint32_t ver = e.version.load( std::memory_order_acquire );
				if ( ver != buf.snapVersion[slot] ) {
					V3 lo{}, hi{};
					while ( !e.tryReadBounds( lo, hi ) ) {
						core::cpuPause();
					}
					expandUpwards( buf, slot, lo, hi, e.layerMask.load( std::memory_order_acquire ) );
					buf.snapVersion[slot] = ver;
				}
			}
		};
		const uint64_t ep0 = updateEpoch.load( std::memory_order_seq_cst );
		replayDirty();
		publishGen.store( curGen + 1u, std::memory_order_seq_cst );
		if ( updateEpoch.load( std::memory_order_seq_cst ) != ep0 )
			replayDirty();
		if ( isRefit )
			++refitCounter;
		else
			++rebuildCounter;
	}

	void rebuild() {
		prepareRebuild();
		commitRebuild();
	}

	template <class Fn> void forEachActive( Fn&& fn ) const {
		for ( uint32_t slot = 0; slot < uint32_t( entries.size() ); ++slot ) {
			const auto& e = entries[slot];
			if ( e.active.load( std::memory_order_acquire ) )
				fn( slot, e.id.load( std::memory_order_relaxed ) );
		}
	}

	// Scoped read session: acquires the lock-free ReaderGuard ONCE for a batch
	// of queries on a worker thread, eliminating per-query atomic counter bouncing!
	class ReadSession {
		ReaderGuard guard;
		const QuadTree4& tree;

	public:
		explicit ReadSession( const QuadTree4& t ) noexcept : guard( t ), tree( t ) {}
		template <class Fn> void queryBox( V3 qMin, V3 qMax, uint32_t layerMask, Fn&& visitor ) const {
			tree.queryBoxInBuffer( guard.buffer(), qMin, qMax, layerMask, visitor );
		}
		template <class Pred> bool queryBoxAny( V3 qMin, V3 qMax, uint32_t layerMask, Pred&& pred ) const {
			return tree.queryBoxAnyInBuffer( guard.buffer(), qMin, qMax, layerMask, pred );
		}
	};

	ReadSession openReadSession() const noexcept { return ReadSession( *this ); }

	template <class Fn>
	void queryBoxInBuffer( const TreeBuffer& buf, V3 qMin, V3 qMax, uint32_t layerMask, Fn&& visitor ) const {
		if ( buf.root == Node4::kEmptyLane || buf.nodes.empty() )
			return;

		int32_t stack[128];
		int sp = 0;
		stack[sp++] = buf.root;

		while ( sp > 0 ) {
			const int32_t nodeIdx = stack[--sp];
			const Node4& node = buf.nodes[size_t( nodeIdx )];
			uint32_t hitMask = testNode4BoxNEON( node, qMin, qMax, layerMask );
			while ( hitMask ) {
				const uint32_t lane = uint32_t( std::countr_zero( hitMask ) );
				hitMask &= hitMask - 1u;
				const int32_t ref = node.child[lane];
				if ( ref >= 0 ) {
					if ( sp < 128 )
						stack[sp++] = ref;
				} else if ( ref != Node4::kEmptyLane ) {
					const uint32_t slot = uint32_t( -ref - 1 );
					if ( slot >= entries.size() )
						continue;
					const auto& e = entries[slot];
					BroadphaseBody body{};
					bool isActive = false;
					bool readOk = false;
					for ( int attempt = 0; attempt < 8; ++attempt ) {
						if ( e.tryReadEntry( body, isActive ) ) {
							readOk = true;
							break;
						}
						core::cpuPause();
					}
					if ( readOk ) {
						if ( !isActive || ( body.layerMask & layerMask ) == 0u )
							continue;
						if ( !qbvh_detail::scalarBoxOverlap( body.minCm, body.maxCm, qMin, qMax ) )
							continue;
						visitor( body );
					} else {
						if ( !e.active.load( std::memory_order_acquire ) )
							continue;
						const uint32_t eLayer = e.layerMask.load( std::memory_order_relaxed );
						if ( ( eLayer & layerMask ) == 0u )
							continue;
						const V3 lo{ node.minX[lane].load( std::memory_order_relaxed ),
									 node.minY[lane].load( std::memory_order_relaxed ),
									 node.minZ[lane].load( std::memory_order_relaxed ) };
						const V3 hi{ node.maxX[lane].load( std::memory_order_relaxed ),
									 node.maxY[lane].load( std::memory_order_relaxed ),
									 node.maxZ[lane].load( std::memory_order_relaxed ) };
						visitor( BroadphaseBody{ e.id.load( std::memory_order_relaxed ), lo, hi, eLayer,
												 e.userIndex.load( std::memory_order_relaxed ) } );
					}
				}
			}
		}
	}

	template <class Pred>
	bool queryBoxAnyInBuffer( const TreeBuffer& buf, V3 qMin, V3 qMax, uint32_t layerMask, Pred&& pred ) const {
		if ( buf.root == Node4::kEmptyLane || buf.nodes.empty() )
			return false;

		int32_t stack[128];
		int sp = 0;
		stack[sp++] = buf.root;

		while ( sp > 0 ) {
			const int32_t nodeIdx = stack[--sp];
			const Node4& node = buf.nodes[size_t( nodeIdx )];
			uint32_t hitMask = testNode4BoxNEON( node, qMin, qMax, layerMask );
			while ( hitMask ) {
				const uint32_t lane = uint32_t( std::countr_zero( hitMask ) );
				hitMask &= hitMask - 1u;
				const int32_t ref = node.child[lane];
				if ( ref >= 0 ) {
					if ( sp < 128 )
						stack[sp++] = ref;
				} else if ( ref != Node4::kEmptyLane ) {
					const uint32_t slot = uint32_t( -ref - 1 );
					if ( slot >= entries.size() )
						continue;
					const auto& e = entries[slot];
					BroadphaseBody body{};
					bool isActive = false;
					bool readOk = false;
					for ( int attempt = 0; attempt < 8; ++attempt ) {
						if ( e.tryReadEntry( body, isActive ) ) {
							readOk = true;
							break;
						}
						core::cpuPause();
					}
					if ( readOk ) {
						if ( !isActive || ( body.layerMask & layerMask ) == 0u )
							continue;
						if ( !qbvh_detail::scalarBoxOverlap( body.minCm, body.maxCm, qMin, qMax ) )
							continue;
						if ( pred( body ) )
							return true;
					} else {
						if ( !e.active.load( std::memory_order_acquire ) )
							continue;
						const uint32_t eLayer = e.layerMask.load( std::memory_order_relaxed );
						if ( ( eLayer & layerMask ) == 0u )
							continue;
						const V3 lo{ node.minX[lane].load( std::memory_order_relaxed ),
									 node.minY[lane].load( std::memory_order_relaxed ),
									 node.minZ[lane].load( std::memory_order_relaxed ) };
						const V3 hi{ node.maxX[lane].load( std::memory_order_relaxed ),
									 node.maxY[lane].load( std::memory_order_relaxed ),
									 node.maxZ[lane].load( std::memory_order_relaxed ) };
						if ( pred( BroadphaseBody{ e.id.load( std::memory_order_relaxed ), lo, hi, eLayer,
												   e.userIndex.load( std::memory_order_relaxed ) } ) )
							return true;
					}
				}
			}
		}
		return false;
	}

	// 4-wide NEON AABB overlap query. Calls visitor(const BroadphaseBody&).
	template <class Fn> void queryBox( V3 qMin, V3 qMax, uint32_t layerMask, Fn&& visitor ) const {
		ReaderGuard guard( *this );
		queryBoxInBuffer( guard.buffer(), qMin, qMax, layerMask, visitor );
	}

	// Early-exit 4-wide NEON AABB overlap query. Returns true on first leaf satisfying pred.
	template <class Pred> bool queryBoxAny( V3 qMin, V3 qMax, uint32_t layerMask, Pred&& pred ) const {
		ReaderGuard guard( *this );
		return queryBoxAnyInBuffer( guard.buffer(), qMin, qMax, layerMask, pred );
	}

	// 4-wide NEON raycast or sphere-sweep (radius > 0) with front-to-back ordering.
	// Visitor signature: void(const BroadphaseRayHit&, float& ioMaxT) or void(const BroadphaseRayHit&).
	template <class Fn>
	void queryRayOrSphere( V3 origin, V3 dir, float& ioMaxT, float radius, uint32_t layerMask,
						   Fn&& visitor ) const {
		ReaderGuard guard( *this );
		const auto& buf = guard.buffer();
		if ( buf.root == Node4::kEmptyLane || buf.nodes.empty() || ioMaxT < 0.f )
			return;

		uint32_t parallelMask = 0u;
		V3 invDir{};
		V3 negOrigInv{};
		for ( int a = 0; a < 3; ++a ) {
			if ( std::abs( dir[a] ) <= 1e-12f ) {
				parallelMask |= ( 1u << a );
			} else {
				invDir[a] = 1.f / dir[a];
				negOrigInv[a] = -origin[a] * invDir[a];
			}
		}

		struct StackItem {
			int32_t node;
			float tMin;
		};
		StackItem stack[128];
		int sp = 0;
		stack[sp++] = { buf.root, 0.f };

		while ( sp > 0 ) {
			const StackItem cur = stack[--sp];
			if ( cur.tMin > ioMaxT )
				continue;

			const Node4& node = buf.nodes[size_t( cur.node )];
			alignas( 16 ) float laneTMin[4];
			alignas( 16 ) float laneTMax[4];
			uint32_t hitMask = testNode4RayNEON( node, origin, invDir, negOrigInv, parallelMask, ioMaxT, radius,
												 layerMask, laneTMin, laneTMax );
			if ( !hitMask )
				continue;

			// Collect hit lanes and sort descending by tMin so closest child pops first.
			uint32_t hitLanes[4];
			int hitCount = 0;
			while ( hitMask ) {
				const uint32_t lane = uint32_t( std::countr_zero( hitMask ) );
				hitMask &= hitMask - 1u;
				hitLanes[hitCount++] = lane;
			}
			for ( int i = 1; i < hitCount; ++i ) {
				const uint32_t key = hitLanes[i];
				int j = i - 1;
				while ( j >= 0 && laneTMin[hitLanes[j]] < laneTMin[key] ) {
					hitLanes[j + 1] = hitLanes[j];
					--j;
				}
				hitLanes[j + 1] = key;
			}

			for ( int i = 0; i < hitCount; ++i ) {
				const uint32_t lane = hitLanes[i];
				if ( laneTMin[lane] > ioMaxT )
					continue;
				const int32_t ref = node.child[lane];
				if ( ref >= 0 ) {
					if ( sp < 128 )
						stack[sp++] = { ref, laneTMin[lane] };
				} else if ( ref != Node4::kEmptyLane ) {
					const uint32_t slot = uint32_t( -ref - 1 );
					if ( slot >= entries.size() )
						continue;
					const auto& e = entries[slot];
					BroadphaseBody body{};
					bool isActive = false;
					bool readOk = false;
					for ( int attempt = 0; attempt < 8; ++attempt ) {
						if ( e.tryReadEntry( body, isActive ) ) {
							readOk = true;
							break;
						}
						core::cpuPause();
					}
					float tEnter = laneTMin[lane];
					float tExit = laneTMax[lane];
					uint64_t hitId = 0;
					uint32_t hitUserIndex = 0;
					uint32_t hitLayer = 0;
					if ( readOk ) {
						if ( !isActive || ( body.layerMask & layerMask ) == 0u )
							continue;
						const V3 pad{ radius, radius, radius };
						if ( !qbvh_detail::scalarRayBox( origin, dir, ioMaxT, body.minCm - pad,
														 body.maxCm + pad, tEnter, tExit ) )
							continue;
						hitId = body.id;
						hitUserIndex = body.userIndex;
						hitLayer = body.layerMask;
					} else {
						if ( !e.active.load( std::memory_order_acquire ) )
							continue;
						hitLayer = e.layerMask.load( std::memory_order_relaxed );
						if ( ( hitLayer & layerMask ) == 0u )
							continue;
						hitId = e.id.load( std::memory_order_relaxed );
						hitUserIndex = e.userIndex.load( std::memory_order_relaxed );
					}
					const BroadphaseRayHit hit{ hitId, hitUserIndex, hitLayer, tEnter, tExit, isDynamicLayer };
					if constexpr ( std::is_invocable_v<Fn&, const BroadphaseRayHit&, float&> )
						visitor( hit, ioMaxT );
					else
						visitor( hit );
				}
			}
		}
	}
};

// Dual-layer lock-free QBVH4 broadphase (static layer + dynamic layer + unified O(1) lookup).
class QBVH4 {
	QuadTree4 staticTree{ false };
	QuadTree4 dynamicTree{ true };
	Qbvh4Config config{};

public:
	QBVH4() noexcept : QBVH4( qbvh4Settings() ) {}
	explicit QBVH4( const Qbvh4Config& cfg ) noexcept
		: staticTree( false, cfg ), dynamicTree( true, cfg ), config( cfg ) {}

	void setConfig( const Qbvh4Config& cfg ) noexcept {
		config = cfg;
		staticTree.setConfig( cfg );
		dynamicTree.setConfig( cfg );
	}
	const Qbvh4Config& getConfig() const noexcept { return config; }
	const QuadTree4& staticLayer() const noexcept { return staticTree; }
	const QuadTree4& dynamicLayer() const noexcept { return dynamicTree; }

	uint64_t staticBuildCount() const noexcept { return staticTree.rebuildCount(); }
	uint64_t dynamicRebuildCount() const noexcept { return dynamicTree.rebuildCount(); }

	size_t staticCount() const noexcept { return staticTree.bodyCount(); }
	size_t dynamicCount() const noexcept { return dynamicTree.bodyCount(); }

	void clear() {
		staticTree.clear();
		dynamicTree.clear();
	}

	// Generated and contiguous sources publish through the same entry table.
	template <class Read>
	uint32_t buildStaticGenerated( size_t count, Read&& read, uint32_t workerLimit = 0u ) {
		return staticTree.buildGenerated( count, read, workerLimit );
	}

	uint32_t buildStatic( std::span<const BroadphaseBody> bodies, uint32_t workerLimit = 0u ) {
		return buildStaticGenerated(
			bodies.size(), [&]( uint32_t i ) -> const BroadphaseBody& { return bodies[i]; }, workerLimit );
	}

	void buildStatic( std::span<const rigid::Collider> colliders ) {
		buildStaticGenerated( colliders.size(), [&]( uint32_t i ) {
			const auto& c = colliders[i];
			const auto box = path( c ).bounds();
			return BroadphaseBody{ c.id, box.low, box.high, c.group, i };
		} );
	}

	template <class Read>
	uint32_t buildDynamicGenerated( size_t count, Read&& read, uint32_t workerLimit = 0u ) {
		return dynamicTree.buildGenerated( count, read, workerLimit );
	}

	uint32_t buildDynamic( std::span<const BroadphaseBody> bodies, uint32_t workerLimit = 0u ) {
		return buildDynamicGenerated(
			bodies.size(), [&]( uint32_t i ) -> const BroadphaseBody& { return bodies[i]; }, workerLimit );
	}

	void buildDynamic( std::span<const rigid::Body> bodies ) {
		buildDynamicGenerated( bodies.size(), [&]( uint32_t i ) {
			const auto& b = bodies[i];
			const auto f = frame( b.positionCm, b.shape, b.rotation );
			const V3 ext = f.extent() + config.defaultLeafMarginCm;
			return BroadphaseBody{ b.id, f.centre - ext, f.centre + ext, b.group, i };
		} );
	}

	void insertDynamic( const BroadphaseBody& body ) { dynamicTree.insertBody( body ); }

	bool removeDynamic( uint64_t id ) noexcept { return dynamicTree.removeBody( id ); }

	// Direct batch slot bounds update (zero hash lookup / zero per-body upward atomic)
	// followed by a single bottom-up refitDynamic().
	void writeDynamicBoundsBatch( uint32_t dynamicSlot, V3 minCm, V3 maxCm ) noexcept {
		dynamicTree.writeBoundsBatch( dynamicSlot, minCm, maxCm );
	}

	// Lock-free atomic AABB expansion for a moving dynamic body.
	bool updateDynamicBounds( uint64_t id, V3 minCm, V3 maxCm ) noexcept {
		return dynamicTree.updateBounds( id, minCm, maxCm );
	}

	void prepareDynamicRebuild() { dynamicTree.prepareRebuild(); }
	void commitDynamicRebuild() noexcept { dynamicTree.commitRebuild(); }
	void rebuildDynamic() { dynamicTree.rebuild(); }
	void refitDynamic() { dynamicTree.refit(); }
	uint64_t dynamicRefitCount() const noexcept { return dynamicTree.refitCount(); }

	// O(1) body lookup across both static and dynamic layers.
	struct LookupResult {
		bool found = false;
		bool isDynamic = false;
		uint32_t slot = kInvalidBroadphaseSlot;
		BroadphaseBody body{};
	};

	LookupResult findBody( uint64_t id ) const noexcept {
		// Dynamic placement wins during a handoff. Removing it reveals the
		// stationary record immediately, without maintaining a third index.
		uint32_t slot;
		if ( const auto body = dynamicTree.getBodyWithSlot( id, slot ) )
			return { true, true, slot, *body };
		if ( const auto body = staticTree.getBodyWithSlot( id, slot ) )
			return { true, false, slot, *body };
		return {};
	}

	// Dual-layer zero-contention read session (1 atomic guard per worker chunk!).
	struct ReadSession {
		QuadTree4::ReadSession staticSession;
		QuadTree4::ReadSession dynamicSession;
		explicit ReadSession( const QBVH4& q ) noexcept
			: staticSession( q.staticTree.openReadSession() ),
			  dynamicSession( q.dynamicTree.openReadSession() ) {}
		template <class Fn> void queryBox( V3 minCm, V3 maxCm, uint32_t layerMask, Fn&& visitor ) const {
			staticSession.queryBox( minCm, maxCm, layerMask, visitor );
			dynamicSession.queryBox( minCm, maxCm, layerMask, visitor );
		}
	};
	ReadSession openReadSession() const noexcept { return ReadSession( *this ); }

	// Dual-layer 4-wide NEON AABB overlap query.
	template <class Fn> void queryBox( V3 minCm, V3 maxCm, uint32_t layerMask, Fn&& visitor ) const {
		staticTree.queryBox( minCm, maxCm, layerMask, visitor );
		dynamicTree.queryBox( minCm, maxCm, layerMask, visitor );
	}

	// Early-exit dual-layer 4-wide NEON AABB overlap query.
	template <class Pred> bool queryBoxAny( V3 minCm, V3 maxCm, uint32_t layerMask, Pred&& pred ) const {
		return staticTree.queryBoxAny( minCm, maxCm, layerMask, pred ) ||
			   dynamicTree.queryBoxAny( minCm, maxCm, layerMask, pred );
	}

	// Pin both published buffers for the entire batch. The session is read-only
	// and outlives the synchronous join, including visitor exceptions.
	template <class BoxRange, class Fn>
	uint32_t queryBoxBatchParallel( const BoxRange& queries, uint32_t layerMask, Fn&& visitor,
									uint32_t maxThreads = 0u ) const {
		const size_t n = queries.size();
		if ( n == 0u )
			return 0u;
		const auto session = openReadSession();
		const auto query = [&]( size_t i ) {
			session.queryBox( queries[i].first, queries[i].second, layerMask,
							  [&]( const BroadphaseBody& hit ) { visitor( i, hit ); } );
		};
		return getConfig().forQueries( n, query, maxThreads );
	}

	// Dual-layer 4-wide NEON raycast slab query (front-to-back with dynamic maxT pruning).
	template <class Fn> void queryRay( V3 origin, V3 dir, float maxT, uint32_t layerMask, Fn&& visitor ) const {
		float curMax = maxT;
		staticTree.queryRayOrSphere( origin, dir, curMax, 0.f, layerMask, visitor );
		dynamicTree.queryRayOrSphere( origin, dir, curMax, 0.f, layerMask, visitor );
	}

	// Dual-layer 4-wide NEON sphere-sweep query from `from` to `to` with radius `radiusCm`.
	template <class Fn>
	void querySphereSweep( V3 from, V3 to, float radiusCm, uint32_t layerMask, Fn&& visitor ) const {
		float curMax = 1.f;
		const V3 dir = to - from;
		staticTree.queryRayOrSphere( from, dir, curMax, std::max( 0.f, radiusCm ), layerMask, visitor );
		dynamicTree.queryRayOrSphere( from, dir, curMax, std::max( 0.f, radiusCm ), layerMask, visitor );
	}
};

} // namespace engine::physics::collision
