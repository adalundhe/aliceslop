#pragma once

#include "Engine/Physics/Collision/QBVH4.hpp"

#include <algorithm>
#include <arm_neon.h>
#include <bit>
#include <cmath>
#include <cstdint>
#include <limits>
#include <span>
#include <stdexcept>
#include <type_traits>
#include <utility>
#include <vector>

namespace engine::physics::collision {

// ============================================================================
// Immutable, Zero-Atomic 4-Wide ARM64 NEON QBVH4 for Static World Geometry
//
// Built once per streaming/residency commit and published via immutable
// std::shared_ptr<const ...> snapshots. Queries touch zero atomics, zero
// reader counters, zero seqlocks, and perform zero heap allocations.
// ============================================================================

struct alignas( 128 ) StaticNode4 {
	static constexpr int32_t kEmptyLane = std::numeric_limits<int32_t>::min();

	float minX[4];
	float minY[4];
	float minZ[4];
	float maxX[4];
	float maxY[4];
	float maxZ[4];
	// >= 0: child StaticNode4 index; < 0 && != kEmptyLane: leaf -(leafIdx + 1); kEmptyLane: empty
	int32_t child[4];
	uint32_t layerMask[4];

	StaticNode4() noexcept { reset(); }

	void reset() noexcept {
		constexpr float inf = std::numeric_limits<float>::infinity();
		for ( int i = 0; i < 4; ++i ) {
			minX[i] = minY[i] = minZ[i] = inf;
			maxX[i] = maxY[i] = maxZ[i] = -inf;
			child[i] = kEmptyLane;
			layerMask[i] = 0u;
		}
	}

	void setLane( int lane, V3 lo, V3 hi, int32_t ref, uint32_t mask ) noexcept {
		minX[lane] = lo.x;
		minY[lane] = lo.y;
		minZ[lane] = lo.z;
		maxX[lane] = hi.x;
		maxY[lane] = hi.y;
		maxZ[lane] = hi.z;
		child[lane] = ref;
		layerMask[lane] = mask;
	}
};

static_assert( sizeof( StaticNode4 ) == 128 && alignof( StaticNode4 ) == 128 );

class StaticQBVH4 {
	struct BuildItem {
		uint32_t leafIndex;
		uint32_t morton;
		V3 lo;
		V3 hi;
		uint32_t layerMask;
	};

	std::vector<StaticNode4> nodes;
	std::vector<BroadphaseBody> leaves;
	int32_t root = StaticNode4::kEmptyLane;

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

	static void radixSortMorton( std::vector<BuildItem>& items ) {
		const size_t n = items.size();
		if ( n <= 64 ) {
			std::sort( items.begin(), items.end(), []( const BuildItem& a, const BuildItem& b ) {
				return a.morton < b.morton || ( a.morton == b.morton && a.leafIndex < b.leafIndex );
			} );
			return;
		}
		std::vector<BuildItem> scratch( n );
		constexpr uint32_t kRadixBits = 10;
		constexpr uint32_t kBuckets = 1u << kRadixBits;
		constexpr uint32_t kMask = kBuckets - 1u;
		uint32_t counts[kBuckets];

		BuildItem* src = items.data();
		BuildItem* dst = scratch.data();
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
		if ( src != items.data() )
			items.swap( scratch );
	}

	int32_t buildRecursive( const std::vector<BuildItem>& items, uint32_t first, uint32_t last, V3& outMin,
							V3& outMax, uint32_t& outMask ) {
		const uint32_t n = last - first;
		const int32_t nodeIdx = int32_t( nodes.size() );
		nodes.emplace_back();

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
				nodes[size_t( nodeIdx )].setLane( int( lane ), it.lo, it.hi, -int32_t( it.leafIndex ) - 1,
												  it.layerMask );
				outMin = simd_min( outMin, it.lo );
				outMax = simd_max( outMax, it.hi );
				outMask |= it.layerMask;
			} else {
				V3 cMin{}, cMax{};
				uint32_t cMask = 0u;
				const int32_t childIdx = buildRecursive( items, a, b, cMin, cMax, cMask );
				nodes[size_t( nodeIdx )].setLane( int( lane ), cMin, cMax, childIdx, cMask );
				outMin = simd_min( outMin, cMin );
				outMax = simd_max( outMax, cMax );
				outMask |= cMask;
			}
		}
		return nodeIdx;
	}

	struct RaySetup {
		float32x4_t vOx, vOy, vOz;
		float32x4_t vInvX, vInvY, vInvZ;
		float32x4_t vNoiX, vNoiY, vNoiZ;
		float32x4_t vPad;
		uint32x4_t qMask;
		uint32x4_t laneBits;
		uint32_t parallelMask;
		bool hasRadius;

		static RaySetup make( V3 origin, V3 dir, float radius, uint32_t layerMask ) noexcept {
			RaySetup r{};
			r.vOx = vdupq_n_f32( origin.x );
			r.vOy = vdupq_n_f32( origin.y );
			r.vOz = vdupq_n_f32( origin.z );
			V3 invDir{}, negOrigInv{};
			r.parallelMask = 0u;
			for ( int a = 0; a < 3; ++a ) {
				if ( std::abs( dir[a] ) <= 1e-12f ) {
					r.parallelMask |= ( 1u << a );
				} else {
					invDir[a] = 1.f / dir[a];
					negOrigInv[a] = -origin[a] * invDir[a];
				}
			}
			r.vInvX = vdupq_n_f32( invDir.x );
			r.vInvY = vdupq_n_f32( invDir.y );
			r.vInvZ = vdupq_n_f32( invDir.z );
			r.vNoiX = vdupq_n_f32( negOrigInv.x );
			r.vNoiY = vdupq_n_f32( negOrigInv.y );
			r.vNoiZ = vdupq_n_f32( negOrigInv.z );
			r.vPad = vdupq_n_f32( radius );
			r.qMask = vdupq_n_u32( layerMask );
			static constexpr uint32_t kBits[4] = { 1u, 2u, 4u, 8u };
			r.laneBits = vld1q_u32( kBits );
			r.hasRadius = radius > 0.f;
			return r;
		}
	};

	static uint32_t testRayNodeNEON( const StaticNode4& node, const RaySetup& rs, float maxT,
									 float ( &outTMin )[4], float ( &outTMax )[4] ) noexcept {
		uint32x4_t alive = vtstq_u32( vld1q_u32( node.layerMask ), rs.qMask );
		float32x4_t tMin = vdupq_n_f32( 0.f );
		float32x4_t tMaxV = vdupq_n_f32( maxT );

		float32x4_t nMinX = vld1q_f32( node.minX );
		float32x4_t nMaxX = vld1q_f32( node.maxX );
		float32x4_t nMinY = vld1q_f32( node.minY );
		float32x4_t nMaxY = vld1q_f32( node.maxY );
		float32x4_t nMinZ = vld1q_f32( node.minZ );
		float32x4_t nMaxZ = vld1q_f32( node.maxZ );
		if ( rs.hasRadius ) {
			nMinX = vsubq_f32( nMinX, rs.vPad );
			nMaxX = vaddq_f32( nMaxX, rs.vPad );
			nMinY = vsubq_f32( nMinY, rs.vPad );
			nMaxY = vaddq_f32( nMaxY, rs.vPad );
			nMinZ = vsubq_f32( nMinZ, rs.vPad );
			nMaxZ = vaddq_f32( nMaxZ, rs.vPad );
		}

		if ( ( rs.parallelMask & 1u ) == 0u ) {
			const float32x4_t t1 = vfmaq_f32( rs.vNoiX, nMinX, rs.vInvX );
			const float32x4_t t2 = vfmaq_f32( rs.vNoiX, nMaxX, rs.vInvX );
			tMin = vmaxq_f32( tMin, vminq_f32( t1, t2 ) );
			tMaxV = vminq_f32( tMaxV, vmaxq_f32( t1, t2 ) );
		} else {
			alive = vandq_u32( alive, vandq_u32( vcleq_f32( nMinX, rs.vOx ), vcgeq_f32( nMaxX, rs.vOx ) ) );
		}

		if ( ( rs.parallelMask & 2u ) == 0u ) {
			const float32x4_t t1 = vfmaq_f32( rs.vNoiY, nMinY, rs.vInvY );
			const float32x4_t t2 = vfmaq_f32( rs.vNoiY, nMaxY, rs.vInvY );
			tMin = vmaxq_f32( tMin, vminq_f32( t1, t2 ) );
			tMaxV = vminq_f32( tMaxV, vmaxq_f32( t1, t2 ) );
		} else {
			alive = vandq_u32( alive, vandq_u32( vcleq_f32( nMinY, rs.vOy ), vcgeq_f32( nMaxY, rs.vOy ) ) );
		}

		if ( ( rs.parallelMask & 4u ) == 0u ) {
			const float32x4_t t1 = vfmaq_f32( rs.vNoiZ, nMinZ, rs.vInvZ );
			const float32x4_t t2 = vfmaq_f32( rs.vNoiZ, nMaxZ, rs.vInvZ );
			tMin = vmaxq_f32( tMin, vminq_f32( t1, t2 ) );
			tMaxV = vminq_f32( tMaxV, vmaxq_f32( t1, t2 ) );
		} else {
			alive = vandq_u32( alive, vandq_u32( vcleq_f32( nMinZ, rs.vOz ), vcgeq_f32( nMaxZ, rs.vOz ) ) );
		}

		// Conservative 1e-5f slack on FMA slab rounding eliminates boundary misses on internal nodes;
		// leaves apply exact scalar bounds verification.
		alive = vandq_u32( alive, vcleq_f32( tMin, vaddq_f32( tMaxV, vdupq_n_f32( 1e-5f ) ) ) );
		const uint32_t hitMask = vaddvq_u32( vandq_u32( alive, rs.laneBits ) );
		if ( hitMask ) {
			vst1q_f32( outTMin, tMin );
			vst1q_f32( outTMax, tMaxV );
		}
		return hitMask;
	}

public:
	void clear() noexcept {
		nodes.clear();
		leaves.clear();
		root = StaticNode4::kEmptyLane;
	}

	bool empty() const noexcept { return root == StaticNode4::kEmptyLane || nodes.empty(); }
	size_t size() const noexcept { return leaves.size(); }
	size_t nodeCount() const noexcept { return nodes.size(); }

	void build( std::span<const BroadphaseBody> items ) {
		buildGenerated( items.size(), [&]( uint32_t i ) -> const BroadphaseBody& { return items[i]; } );
	}

	// Consume a frozen working set directly in the tree's resident storage.
	template <class Read> void buildGenerated( size_t count, Read&& read ) {
		if ( count > size_t( std::numeric_limits<int32_t>::max() ) )
			throw std::length_error( "Static QBVH4 leaf collides with the empty lane" );
		clear();
		if ( !count )
			return;
		try {
			leaves.reserve( count );
			for ( uint32_t i = 0; i < count; ++i )
				leaves.push_back( read( i ) );

			V3 cMin{ 1e30f, 1e30f, 1e30f };
			V3 cMax{ -1e30f, -1e30f, -1e30f };
			std::vector<BuildItem> buildItems;
			buildItems.reserve( leaves.size() );
			for ( uint32_t i = 0; i < uint32_t( leaves.size() ); ++i ) {
				const auto& b = leaves[i];
				const V3 c = ( b.minCm + b.maxCm ) * 0.5f;
				cMin = simd_min( cMin, c );
				cMax = simd_max( cMax, c );
				buildItems.push_back( { i, 0u, b.minCm, b.maxCm, b.layerMask } );
			}

			const V3 ext = cMax - cMin;
			const V3 invExt{
				ext.x > 1e-6f ? 1.f / ext.x : 0.f,
				ext.y > 1e-6f ? 1.f / ext.y : 0.f,
				ext.z > 1e-6f ? 1.f / ext.z : 0.f,
			};
			for ( auto& it : buildItems )
				it.morton = qbvh_detail::morton3D( ( it.lo + it.hi ) * 0.5f, cMin, invExt );

			radixSortMorton( buildItems );

			nodes.reserve( ( buildItems.size() + 2u ) / 3u + 4u );
			V3 rMin{}, rMax{};
			uint32_t rMask = 0u;
			root = buildRecursive( buildItems, 0u, uint32_t( buildItems.size() ), rMin, rMax, rMask );
		} catch ( ... ) {
			clear();
			throw;
		}
	}

	// Zero-atomic 4-wide NEON AABB overlap query. Calls visitor(const BroadphaseBody&).
	template <class Fn> void queryBox( V3 qMin, V3 qMax, uint32_t layerMask, Fn&& visitor ) const {
		if ( empty() )
			return;

		const float32x4_t qMinX = vdupq_n_f32( qMin.x );
		const float32x4_t qMinY = vdupq_n_f32( qMin.y );
		const float32x4_t qMinZ = vdupq_n_f32( qMin.z );
		const float32x4_t qMaxX = vdupq_n_f32( qMax.x );
		const float32x4_t qMaxY = vdupq_n_f32( qMax.y );
		const float32x4_t qMaxZ = vdupq_n_f32( qMax.z );
		const uint32x4_t qMask = vdupq_n_u32( layerMask );
		static constexpr uint32_t kBits[4] = { 1u, 2u, 4u, 8u };
		const uint32x4_t laneBits = vld1q_u32( kBits );

		const StaticNode4* nodeData = nodes.data();
		const BroadphaseBody* leafData = leaves.data();

		int32_t stack[128];
		int sp = 0;
		stack[sp++] = root;

		while ( sp > 0 ) {
			const StaticNode4& node = nodeData[stack[--sp]];
			const uint32x4_t ovX = vandq_u32( vcleq_f32( vld1q_f32( node.minX ), qMaxX ),
											  vcgeq_f32( vld1q_f32( node.maxX ), qMinX ) );
			const uint32x4_t ovY = vandq_u32( vcleq_f32( vld1q_f32( node.minY ), qMaxY ),
											  vcgeq_f32( vld1q_f32( node.maxY ), qMinY ) );
			const uint32x4_t ovZ = vandq_u32( vcleq_f32( vld1q_f32( node.minZ ), qMaxZ ),
											  vcgeq_f32( vld1q_f32( node.maxZ ), qMinZ ) );
			const uint32x4_t lOk = vtstq_u32( vld1q_u32( node.layerMask ), qMask );
			const uint32x4_t hit = vandq_u32( vandq_u32( ovX, ovY ), vandq_u32( ovZ, lOk ) );
			uint32_t hitMask = vaddvq_u32( vandq_u32( hit, laneBits ) );
			while ( hitMask ) {
				const uint32_t lane = uint32_t( std::countr_zero( hitMask ) );
				hitMask &= hitMask - 1u;
				const int32_t ref = node.child[lane];
				if ( ref >= 0 ) {
					if ( sp < 128 )
						stack[sp++] = ref;
				} else if ( ref != StaticNode4::kEmptyLane ) {
					visitor( leafData[uint32_t( -ref - 1 )] );
				}
			}
		}
	}

	// Zero-atomic early-exit 4-wide NEON AABB overlap query. Returns true on first leaf satisfying pred.
	template <class Pred> bool queryBoxAny( V3 qMin, V3 qMax, uint32_t layerMask, Pred&& pred ) const {
		if ( empty() )
			return false;

		const float32x4_t qMinX = vdupq_n_f32( qMin.x );
		const float32x4_t qMinY = vdupq_n_f32( qMin.y );
		const float32x4_t qMinZ = vdupq_n_f32( qMin.z );
		const float32x4_t qMaxX = vdupq_n_f32( qMax.x );
		const float32x4_t qMaxY = vdupq_n_f32( qMax.y );
		const float32x4_t qMaxZ = vdupq_n_f32( qMax.z );
		const uint32x4_t qMask = vdupq_n_u32( layerMask );
		static constexpr uint32_t kBits[4] = { 1u, 2u, 4u, 8u };
		const uint32x4_t laneBits = vld1q_u32( kBits );

		const StaticNode4* nodeData = nodes.data();
		const BroadphaseBody* leafData = leaves.data();

		int32_t stack[128];
		int sp = 0;
		stack[sp++] = root;

		while ( sp > 0 ) {
			const StaticNode4& node = nodeData[stack[--sp]];
			const uint32x4_t ovX = vandq_u32( vcleq_f32( vld1q_f32( node.minX ), qMaxX ),
											  vcgeq_f32( vld1q_f32( node.maxX ), qMinX ) );
			const uint32x4_t ovY = vandq_u32( vcleq_f32( vld1q_f32( node.minY ), qMaxY ),
											  vcgeq_f32( vld1q_f32( node.maxY ), qMinY ) );
			const uint32x4_t ovZ = vandq_u32( vcleq_f32( vld1q_f32( node.minZ ), qMaxZ ),
											  vcgeq_f32( vld1q_f32( node.maxZ ), qMinZ ) );
			const uint32x4_t lOk = vtstq_u32( vld1q_u32( node.layerMask ), qMask );
			const uint32x4_t hit = vandq_u32( vandq_u32( ovX, ovY ), vandq_u32( ovZ, lOk ) );
			uint32_t hitMask = vaddvq_u32( vandq_u32( hit, laneBits ) );
			while ( hitMask ) {
				const uint32_t lane = uint32_t( std::countr_zero( hitMask ) );
				hitMask &= hitMask - 1u;
				const int32_t ref = node.child[lane];
				if ( ref >= 0 ) {
					if ( sp < 128 )
						stack[sp++] = ref;
				} else if ( ref != StaticNode4::kEmptyLane ) {
					if ( pred( leafData[uint32_t( -ref - 1 )] ) )
						return true;
				}
			}
		}
		return false;
	}

	// Zero-atomic 4-wide NEON raycast or sphere-sweep (radius > 0) with front-to-back ordering.
	// Visitor signature: void(const BroadphaseRayHit&, float& ioMaxT) or void(const BroadphaseRayHit&).
	template <class Fn>
	void queryRayOrSphere( V3 origin, V3 dir, float& ioMaxT, float radius, uint32_t layerMask,
						   Fn&& visitor ) const {
		if ( empty() || ioMaxT < 0.f )
			return;

		const RaySetup rs = RaySetup::make( origin, dir, radius, layerMask );
		const V3 pad{ radius, radius, radius };
		const StaticNode4* nodeData = nodes.data();
		const BroadphaseBody* leafData = leaves.data();

		struct StackItem {
			int32_t node;
			float tMin;
		};
		StackItem stack[128];
		int sp = 0;
		stack[sp++] = { root, 0.f };

		while ( sp > 0 ) {
			const StackItem cur = stack[--sp];
			if ( cur.tMin > ioMaxT + 1e-5f )
				continue;

			const StaticNode4& node = nodeData[cur.node];
			alignas( 16 ) float laneTMin[4];
			alignas( 16 ) float laneTMax[4];
			uint32_t hitMask = testRayNodeNEON( node, rs, ioMaxT, laneTMin, laneTMax );
			if ( !hitMask )
				continue;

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

			// Test hit leaves closest-first to shrink ioMaxT before pushing child subtrees.
			for ( int i = hitCount - 1; i >= 0; --i ) {
				const uint32_t lane = hitLanes[i];
				const int32_t ref = node.child[lane];
				if ( ref >= 0 || ref == StaticNode4::kEmptyLane )
					continue;
				if ( laneTMin[lane] > ioMaxT + 1e-5f )
					continue;
				const auto& b = leafData[uint32_t( -ref - 1 )];
				float tEnter = laneTMin[lane];
				float tExit = laneTMax[lane];
				if ( !qbvh_detail::scalarRayBox( origin, dir, ioMaxT, b.minCm - pad, b.maxCm + pad, tEnter,
												 tExit ) )
					continue;
				const BroadphaseRayHit hit{ b.id, b.userIndex, b.layerMask, tEnter, tExit, false };
				if constexpr ( std::is_invocable_v<Fn&, const BroadphaseRayHit&, float&> )
					visitor( hit, ioMaxT );
				else
					visitor( hit );
			}
			for ( int i = 0; i < hitCount; ++i ) {
				const uint32_t lane = hitLanes[i];
				const int32_t ref = node.child[lane];
				if ( ref < 0 || laneTMin[lane] > ioMaxT + 1e-5f )
					continue;
				if ( sp < 128 )
					stack[sp++] = { ref, laneTMin[lane] };
			}
		}
	}

	template <class Fn> void queryRay( V3 origin, V3 dir, float tMax, uint32_t layerMask, Fn&& visitor ) const {
		float maxT = tMax;
		queryRayOrSphere( origin, dir, maxT, 0.f, layerMask, visitor );
	}

	// Zero-atomic early-exit 4-wide NEON raycast (with optional padding radius) in front-to-back order.
	template <class Pred>
	bool queryRayAny( V3 origin, V3 dir, float maxT, float radius, uint32_t layerMask, Pred&& pred ) const {
		if ( empty() || maxT < 0.f )
			return false;

		const RaySetup rs = RaySetup::make( origin, dir, radius, layerMask );
		const V3 pad{ radius, radius, radius };
		const StaticNode4* nodeData = nodes.data();
		const BroadphaseBody* leafData = leaves.data();

		struct StackItem {
			int32_t node;
			float tMin;
		};
		StackItem stack[128];
		int sp = 0;
		stack[sp++] = { root, 0.f };

		while ( sp > 0 ) {
			const StackItem cur = stack[--sp];
			if ( cur.tMin > maxT + 1e-5f )
				continue;

			const StaticNode4& node = nodeData[cur.node];
			alignas( 16 ) float laneTMin[4];
			alignas( 16 ) float laneTMax[4];
			uint32_t hitMask = testRayNodeNEON( node, rs, maxT, laneTMin, laneTMax );
			if ( !hitMask )
				continue;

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

			// Test hit leaves closest-first so nearest occluder exits before pushing subtrees.
			for ( int i = hitCount - 1; i >= 0; --i ) {
				const uint32_t lane = hitLanes[i];
				const int32_t ref = node.child[lane];
				if ( ref >= 0 || ref == StaticNode4::kEmptyLane )
					continue;
				const auto& b = leafData[uint32_t( -ref - 1 )];
				float tEnter = laneTMin[lane];
				float tExit = laneTMax[lane];
				if ( !qbvh_detail::scalarRayBox( origin, dir, maxT, b.minCm - pad, b.maxCm + pad, tEnter,
												 tExit ) )
					continue;
				if ( pred( BroadphaseRayHit{ b.id, b.userIndex, b.layerMask, tEnter, tExit, false } ) )
					return true;
			}
			for ( int i = 0; i < hitCount; ++i ) {
				const uint32_t lane = hitLanes[i];
				const int32_t ref = node.child[lane];
				if ( ref >= 0 && sp < 128 )
					stack[sp++] = { ref, laneTMin[lane] };
			}
		}
		return false;
	}
};

} // namespace engine::physics::collision
