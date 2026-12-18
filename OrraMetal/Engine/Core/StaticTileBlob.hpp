#pragma once

#include "Engine/Core/Config.hpp"
#include "Engine/Core/CoreFile.hpp"
#include "Engine/Core/FlatHashMap.hpp"
#include "Engine/Core/Memory.hpp"
#include "Engine/Core/Jobs.hpp"
#include <algorithm>
#include <array>
#include <arm_neon.h>
#include <atomic>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <deque>
#include <limits>
#include <memory>
#include <new>
#include <simd/simd.h>
#include <stdexcept>
#include <utility>
#include <vector>

namespace engine::core {

struct TileCoord {
	int32_t x = 0;
	int32_t y = 0;
	bool operator==( const TileCoord& ) const = default;
};
using StaticTile = TileCoord;

// ============================================================================
// Decima StaticTile Spatial Blob & Async Distance-Driven Ring Streamer
//
// Static environment geometry bypasses the dynamic Entity system completely.
// Each StaticTileBlob is a self-contained, immutable binary payload containing:
//  - Quantized 24-byte static vertices (camera-relative 1m tile anchor, fp16/snorm16)
//  - Pre-sorted draw batches grouped by SurfaceDomain + parent/child LOD distances
//  - Pre-built 4-wide NEON SIMD QBVH4 bounding volume hierarchy for CPU culling
//  - Coarse occluder quads for software depth rejection
//  - Static collision AABBs
//
// When a tile leaves the active radius, the entire blob is dropped in ONE
// RelocatableHeap::free() call — zero piecemeal object destruction.
// ============================================================================

inline constexpr uint32_t kStaticTileMagic = 0x54534F31u; // "1OST"

// 24-byte quantized static vertex (vs. legacy 64-byte Vertex = 2.67x smaller!)
struct PackedStaticVertex {
	int16_t px, py, pz;	 // 0.1 mm local precision inside 50m parcel (±3.27m per tile or 1mm in parcel)
	uint16_t materialId; // unified trait-composed Material slot
	int16_t nx, ny, nz;	 // snorm16 unit normal
	uint16_t flags;		 // water / alpha / shadow-caster / wind bits
	uint16_t u, v;		 // unorm16 UV
	uint32_t colorRgba8; // packed sRGB vertex tint + AO
};
static_assert( sizeof( PackedStaticVertex ) == 24 );

// Pre-sorted GPU draw batch inside a StaticTileBlob with parent/child LOD range.
struct TileClusterBatch {
	simd_float3 boundsMin;
	simd_float3 boundsMax;
	float lodMinDistCm;
	float lodMaxDistCm;
	uint32_t firstIndex;
	uint32_t indexCount;
	uint32_t baseVertex;
	uint16_t surfaceDomain;
	uint16_t filterBits; // bit0: main, bit1: shadow, bit2: reflection, bit3: parentProxy
};
static_assert( sizeof( TileClusterBatch ) == 64 );

// 4-wide SIMD QBVH4 node (128 bytes = exactly 1 Apple Silicon cache line!).
// Evaluates 4 child AABBs simultaneously via ARM64 NEON float32x4_t.
struct alignas( 128 ) QBVH4Node {
	float minX[4];
	float minY[4];
	float minZ[4];
	float maxX[4];
	float maxY[4];
	float maxZ[4];
	// >= 0: child QBVH4Node index; < 0: leaf encoded as -(firstCluster + 1); INT32_MIN: empty lane
	int32_t child[4];
	uint32_t clusterCount[4]; // number of clusters if leaf lane
};
static_assert( sizeof( QBVH4Node ) == 128 );

// Coarse axis-aligned or oriented occluder quad for CPU software occlusion.
struct TileOccluderQuad {
	simd_float3 corners[4];
	float areaCm2;
	uint32_t pad[3];
};

// Self-contained immutable StaticTile binary blob header.
struct StaticTileHeader {
	uint32_t magic = kStaticTileMagic;
	int32_t tileX = 0;
	int32_t tileY = 0;
	uint32_t lodLevel = 0;
	simd_float3 anchorCm{};
	float pad0 = 0;
	simd_float3 boundsMin{};
	float pad1 = 0;
	simd_float3 boundsMax{};
	float pad2 = 0;
	uint32_t vertexCount = 0;
	uint32_t indexCount = 0;
	uint32_t clusterCount = 0;
	uint32_t bvhNodeCount = 0;
	uint32_t occluderCount = 0;
	uint32_t totalBytes = 0;
	OffsetPtr<PackedStaticVertex> vertices;
	OffsetPtr<uint32_t> indices;
	OffsetPtr<TileClusterBatch> clusters;
	OffsetPtr<QBVH4Node> bvhNodes;
	OffsetPtr<TileOccluderQuad> occluders;
	uint32_t crc32 = 0;
};

// 4-wide NEON AABB vs. Frustum (6 planes) visibility mask for QBVH4Node.
// Returns 4-bit mask of children intersecting the frustum.
inline uint32_t testQBVH4FrustumNEON( const QBVH4Node& node, const simd_float4 planes[6],
									  simd_float3 translation ) noexcept {
	const float32x4_t tx = vdupq_n_f32( translation.x );
	const float32x4_t ty = vdupq_n_f32( translation.y );
	const float32x4_t tz = vdupq_n_f32( translation.z );

	const float32x4_t minX = vaddq_f32( vld1q_f32( node.minX ), tx );
	const float32x4_t minY = vaddq_f32( vld1q_f32( node.minY ), ty );
	const float32x4_t minZ = vaddq_f32( vld1q_f32( node.minZ ), tz );
	const float32x4_t maxX = vaddq_f32( vld1q_f32( node.maxX ), tx );
	const float32x4_t maxY = vaddq_f32( vld1q_f32( node.maxY ), ty );
	const float32x4_t maxZ = vaddq_f32( vld1q_f32( node.maxZ ), tz );

	uint32x4_t alive = vdupq_n_u32( 0xffffffffu );
	const float32x4_t zero = vdupq_n_f32( 0.0f );

	for ( int p = 0; p < 6; ++p ) {
		const float32x4_t nx = vdupq_n_f32( planes[p].x );
		const float32x4_t ny = vdupq_n_f32( planes[p].y );
		const float32x4_t nz = vdupq_n_f32( planes[p].z );
		const float32x4_t d = vdupq_n_f32( planes[p].w );

		const float32x4_t px = vbslq_f32( vcgtq_f32( nx, zero ), maxX, minX );
		const float32x4_t py = vbslq_f32( vcgtq_f32( ny, zero ), maxY, minY );
		const float32x4_t pz = vbslq_f32( vcgtq_f32( nz, zero ), maxZ, minZ );

		float32x4_t dist = vfmaq_f32( d, nx, px );
		dist = vfmaq_f32( dist, ny, py );
		dist = vfmaq_f32( dist, nz, pz );
		alive = vandq_u32( alive, vcgeq_f32( dist, zero ) );
	}
	static constexpr uint32_t kLaneBitsArr[4] = { 1u, 2u, 4u, 8u };
	const uint32x4_t kLaneBits = vld1q_u32( kLaneBitsArr );
	const uint32x4_t isEmpty = vceqq_s32( vld1q_s32( node.child ), vdupq_n_s32( INT32_MIN ) );
	const uint32x4_t validHit = vbicq_u32( alive, isEmpty );
	return vaddvq_u32( vandq_u32( validHit, kLaneBits ) );
}

// 4-wide NEON AABB overlap test against a query box (returns 4-bit mask).
inline uint32_t testQBVH4BoxNEON( const QBVH4Node& node, simd_float3 qMin, simd_float3 qMax ) noexcept {
	const uint32x4_t ox = vandq_u32( vcleq_f32( vld1q_f32( node.minX ), vdupq_n_f32( qMax.x ) ),
									 vcgeq_f32( vld1q_f32( node.maxX ), vdupq_n_f32( qMin.x ) ) );
	const uint32x4_t oy = vandq_u32( vcleq_f32( vld1q_f32( node.minY ), vdupq_n_f32( qMax.y ) ),
									 vcgeq_f32( vld1q_f32( node.maxY ), vdupq_n_f32( qMin.y ) ) );
	const uint32x4_t oz = vandq_u32( vcleq_f32( vld1q_f32( node.minZ ), vdupq_n_f32( qMax.z ) ),
									 vcgeq_f32( vld1q_f32( node.maxZ ), vdupq_n_f32( qMin.z ) ) );
	const uint32x4_t hit = vandq_u32( vandq_u32( ox, oy ), oz );
	static constexpr uint32_t kLaneBitsArr[4] = { 1u, 2u, 4u, 8u };
	const uint32x4_t kLaneBits = vld1q_u32( kLaneBitsArr );
	const uint32x4_t isEmpty = vceqq_s32( vld1q_s32( node.child ), vdupq_n_s32( INT32_MIN ) );
	const uint32x4_t validHit = vbicq_u32( hit, isEmpty );
	return vaddvq_u32( vandq_u32( validHit, kLaneBits ) );
}

// Cook a StaticTileHeader + contiguous self-contained binary blob with QBVH4.
class StaticTileCooker {
	static void buildQBVH4( std::vector<TileClusterBatch>& clusters, uint32_t first, uint32_t last,
							std::vector<QBVH4Node>& outNodes, int32_t& outRef, uint32_t& outCount,
							simd_float3& outMin, simd_float3& outMax ) {
		const uint32_t n = last - first;
		outMin = clusters[first].boundsMin;
		outMax = clusters[first].boundsMax;
		for ( uint32_t i = first + 1; i < last; ++i ) {
			outMin = simd_min( outMin, clusters[i].boundsMin );
			outMax = simd_max( outMax, clusters[i].boundsMax );
		}
		if ( n <= 4 ) {
			outRef = -int32_t( first ) - 1;
			outCount = n;
			return;
		}
		// Partition into up to 4 children using recursive median splits along longest axis.
		uint32_t ranges[5] = { first, first, first, first, last };
		auto splitHalf = [&]( uint32_t a, uint32_t b ) -> uint32_t {
			simd_float3 lo = clusters[a].boundsMin, hi = clusters[a].boundsMax;
			for ( uint32_t i = a + 1; i < b; ++i ) {
				lo = simd_min( lo, clusters[i].boundsMin );
				hi = simd_max( hi, clusters[i].boundsMax );
			}
			const simd_float3 ext = hi - lo;
			const int axis = ( ext.x >= ext.y && ext.x >= ext.z ) ? 0 : ( ext.y >= ext.z ? 1 : 2 );
			const uint32_t mid = a + ( b - a ) / 2;
			std::nth_element( clusters.begin() + a, clusters.begin() + mid, clusters.begin() + b,
							  [axis]( const TileClusterBatch& lhs, const TileClusterBatch& rhs ) {
								  return ( lhs.boundsMin[axis] + lhs.boundsMax[axis] ) <
										 ( rhs.boundsMin[axis] + rhs.boundsMax[axis] );
							  } );
			return mid;
		};
		ranges[2] = splitHalf( first, last );
		ranges[1] = splitHalf( first, ranges[2] );
		ranges[3] = splitHalf( ranges[2], last );

		const uint32_t nodeIdx = uint32_t( outNodes.size() );
		outNodes.emplace_back();
		QBVH4Node node{};
		for ( int k = 0; k < 4; ++k ) {
			node.child[k] = INT32_MIN;
			node.clusterCount[k] = 0;
			node.minX[k] = node.minY[k] = node.minZ[k] = 1e30f;
			node.maxX[k] = node.maxY[k] = node.maxZ[k] = -1e30f;
		}
		for ( int k = 0; k < 4; ++k ) {
			if ( ranges[k] >= ranges[k + 1] )
				continue;
			simd_float3 cMin{}, cMax{};
			int32_t cRef = INT32_MIN;
			uint32_t cCnt = 0;
			buildQBVH4( clusters, ranges[k], ranges[k + 1], outNodes, cRef, cCnt, cMin, cMax );
			node.minX[k] = cMin.x;
			node.minY[k] = cMin.y;
			node.minZ[k] = cMin.z;
			node.maxX[k] = cMax.x;
			node.maxY[k] = cMax.y;
			node.maxZ[k] = cMax.z;
			node.child[k] = cRef;
			node.clusterCount[k] = cCnt;
		}
		outNodes[nodeIdx] = node;
		outRef = int32_t( nodeIdx );
		outCount = 0;
	}

public:
	static std::vector<uint8_t> cook( int32_t tileX, int32_t tileY, uint32_t lod, simd_float3 anchorCm,
									  std::span<const PackedStaticVertex> vertices,
									  std::span<const uint32_t> indices, std::vector<TileClusterBatch> clusters,
									  std::span<const TileOccluderQuad> occluders = {} ) {
		std::vector<QBVH4Node> bvh;
		simd_float3 totalMin{ 0, 0, 0 }, totalMax{ 0, 0, 0 };
		if ( !clusters.empty() ) {
			if ( clusters.size() <= 4 ) {
				QBVH4Node root{};
				totalMin = clusters[0].boundsMin;
				totalMax = clusters[0].boundsMax;
				for ( int k = 0; k < 4; ++k ) {
					root.child[k] = INT32_MIN;
					root.clusterCount[k] = 0;
					root.minX[k] = root.minY[k] = root.minZ[k] = 1e30f;
					root.maxX[k] = root.maxY[k] = root.maxZ[k] = -1e30f;
				}
				for ( size_t k = 0; k < clusters.size(); ++k ) {
					root.minX[k] = clusters[k].boundsMin.x;
					root.minY[k] = clusters[k].boundsMin.y;
					root.minZ[k] = clusters[k].boundsMin.z;
					root.maxX[k] = clusters[k].boundsMax.x;
					root.maxY[k] = clusters[k].boundsMax.y;
					root.maxZ[k] = clusters[k].boundsMax.z;
					root.child[k] = -int32_t( k ) - 1;
					root.clusterCount[k] = 1;
					totalMin = simd_min( totalMin, clusters[k].boundsMin );
					totalMax = simd_max( totalMax, clusters[k].boundsMax );
				}
				bvh.push_back( root );
			} else {
				int32_t rootRef = 0;
				uint32_t rootCnt = 0;
				buildQBVH4( clusters, 0, uint32_t( clusters.size() ), bvh, rootRef, rootCnt, totalMin,
							totalMax );
			}
		}

		size_t cursor = alignUp( sizeof( StaticTileHeader ), 16 );
		const size_t vertOff = cursor;
		cursor = alignUp( cursor + vertices.size_bytes(), 16 );
		const size_t idxOff = cursor;
		cursor = alignUp( cursor + indices.size_bytes(), 16 );
		const size_t clusterOff = cursor;
		cursor = alignUp( cursor + clusters.size() * sizeof( TileClusterBatch ), kCacheLine );
		const size_t bvhOff = cursor;
		cursor = alignUp( cursor + bvh.size() * sizeof( QBVH4Node ), 16 );
		const size_t occOff = cursor;
		cursor = alignUp( cursor + occluders.size_bytes(), 16 );

		if ( cursor > std::numeric_limits<uint32_t>::max() )
			throw std::overflow_error( "StaticTileBlob exceeds 4 GiB" );

		std::vector<uint8_t> blob( cursor, 0 );
		StaticTileHeader hdr{};
		std::memset( static_cast<void*>( &hdr ), 0, sizeof( hdr ) );
		hdr.magic = kStaticTileMagic;
		hdr.tileX = tileX;
		hdr.tileY = tileY;
		hdr.lodLevel = lod;
		hdr.anchorCm = anchorCm;
		hdr.boundsMin = totalMin;
		hdr.boundsMax = totalMax;
		hdr.vertexCount = uint32_t( vertices.size() );
		hdr.indexCount = uint32_t( indices.size() );
		hdr.clusterCount = uint32_t( clusters.size() );
		hdr.bvhNodeCount = uint32_t( bvh.size() );
		hdr.occluderCount = uint32_t( occluders.size() );
		hdr.totalBytes = uint32_t( cursor );

		auto setRelativeOffset = []( auto& offsetPtr, size_t fieldOffset, size_t targetOffset ) {
			const int64_t diff = static_cast<int64_t>( targetOffset ) - static_cast<int64_t>( fieldOffset );
			if ( diff < std::numeric_limits<int32_t>::min() || diff > std::numeric_limits<int32_t>::max() )
				throw std::overflow_error( "OffsetPtr displacement out of 2 GiB range" );
			offsetPtr.setRawOffset( static_cast<int32_t>( diff ) );
		};

		if ( !vertices.empty() ) {
			std::memcpy( blob.data() + vertOff, vertices.data(), vertices.size_bytes() );
			setRelativeOffset( hdr.vertices, offsetof( StaticTileHeader, vertices ), vertOff );
		}
		if ( !indices.empty() ) {
			std::memcpy( blob.data() + idxOff, indices.data(), indices.size_bytes() );
			setRelativeOffset( hdr.indices, offsetof( StaticTileHeader, indices ), idxOff );
		}
		if ( !clusters.empty() ) {
			std::memcpy( blob.data() + clusterOff, clusters.data(),
						 clusters.size() * sizeof( TileClusterBatch ) );
			setRelativeOffset( hdr.clusters, offsetof( StaticTileHeader, clusters ), clusterOff );
		}
		if ( !bvh.empty() ) {
			std::memcpy( blob.data() + bvhOff, bvh.data(), bvh.size() * sizeof( QBVH4Node ) );
			setRelativeOffset( hdr.bvhNodes, offsetof( StaticTileHeader, bvhNodes ), bvhOff );
		}
		if ( !occluders.empty() ) {
			std::memcpy( blob.data() + occOff, occluders.data(), occluders.size_bytes() );
			setRelativeOffset( hdr.occluders, offsetof( StaticTileHeader, occluders ), occOff );
		}
		hdr.crc32 = 0;
		std::memcpy( blob.data(), &hdr, sizeof( StaticTileHeader ) );
		const uint32_t crc = resources::checksum( blob );
		std::memcpy( blob.data() + offsetof( StaticTileHeader, crc32 ), &crc, sizeof( crc ) );
		return blob;
	}
};

// Traverse a mounted StaticTileHeader's QBVH4 against 6 frustum planes using
// 4-wide NEON SIMD, invoking `onCluster(const TileClusterBatch&)` for survivors.
template <class Visit>
inline void cullTileFrustumNEON( const StaticTileHeader& tile, const simd_float4 planes[6],
								 simd_float3 translation, uint16_t requiredFilterBits, Visit&& onCluster ) {
	if ( !tile.bvhNodeCount || !tile.clusterCount )
		return;
	const int32_t bvhRel = tile.bvhNodes.rawOffset();
	const int32_t clusterRel = tile.clusters.rawOffset();
	if ( bvhRel == 0 || clusterRel == 0 )
		return;
	const uint8_t* const bvhBytes =
		reinterpret_cast<const uint8_t*>( &tile.bvhNodes ) + static_cast<ptrdiff_t>( bvhRel );
	const uint8_t* const clusterBytes =
		reinterpret_cast<const uint8_t*>( &tile.clusters ) + static_cast<ptrdiff_t>( clusterRel );
	const bool bvhAligned =
		( ( reinterpret_cast<uintptr_t>( bvhBytes ) & ( alignof( QBVH4Node ) - 1u ) ) == 0u );
	const bool clustersAligned =
		( ( reinterpret_cast<uintptr_t>( clusterBytes ) & ( alignof( TileClusterBatch ) - 1u ) ) == 0u );
	int32_t stack[128];
	uint32_t top = 0;
	std::vector<int32_t> overflowStack;
	stack[top++] = 0;
	uint32_t popped = 0u;
	while ( ( top > 0u || !overflowStack.empty() ) && popped < tile.bvhNodeCount ) {
		int32_t nodeIdx = 0;
		if ( !overflowStack.empty() ) [[unlikely]] {
			nodeIdx = overflowStack.back();
			overflowStack.pop_back();
		} else {
			nodeIdx = stack[--top];
		}
		if ( nodeIdx < 0 || static_cast<uint32_t>( nodeIdx ) >= tile.bvhNodeCount )
			continue;
		++popped;
		QBVH4Node nodeCopy{};
		const QBVH4Node* nodePtr = nullptr;
		if ( bvhAligned ) [[likely]] {
			nodePtr = reinterpret_cast<const QBVH4Node*>( bvhBytes ) + static_cast<size_t>( nodeIdx );
		} else {
			std::memcpy( &nodeCopy, bvhBytes + static_cast<size_t>( nodeIdx ) * sizeof( QBVH4Node ),
						 sizeof( QBVH4Node ) );
			nodePtr = &nodeCopy;
		}
		const QBVH4Node& node = *nodePtr;
		uint32_t mask = testQBVH4FrustumNEON( node, planes, translation );
		while ( mask ) {
			const unsigned lane = unsigned( std::countr_zero( mask ) );
			mask &= mask - 1;
			const int32_t ref = node.child[lane];
			if ( ref >= 0 ) {
				if ( static_cast<uint32_t>( ref ) >= tile.bvhNodeCount )
					continue;
				if ( top < 128u ) [[likely]]
					stack[top++] = ref;
				else
					overflowStack.push_back( ref );
			} else if ( ref != INT32_MIN ) {
				const uint32_t first = static_cast<uint32_t>( -( int64_t( ref ) + 1 ) );
				const uint32_t cnt = node.clusterCount[lane];
				if ( first > tile.clusterCount || cnt > tile.clusterCount - first )
					continue;
				for ( uint32_t c = first; c < first + cnt; ++c ) {
					TileClusterBatch clCopy{};
					const TileClusterBatch* clPtr = nullptr;
					if ( clustersAligned ) [[likely]] {
						clPtr =
							reinterpret_cast<const TileClusterBatch*>( clusterBytes ) + static_cast<size_t>( c );
					} else {
						std::memcpy( &clCopy,
									 clusterBytes + static_cast<size_t>( c ) * sizeof( TileClusterBatch ),
									 sizeof( TileClusterBatch ) );
						clPtr = &clCopy;
					}
					const auto& cl = *clPtr;
					if ( ( cl.filterBits & requiredFilterBits ) != requiredFilterBits )
						continue;
					const simd_float3 lo = cl.boundsMin + translation;
					const simd_float3 hi = cl.boundsMax + translation;
					bool inside = true;
					for ( int p = 0; p < 6; ++p ) {
						const simd_float4 pl = planes[p];
						const simd_float3 pv = { pl.x >= 0.f ? hi.x : lo.x, pl.y >= 0.f ? hi.y : lo.y,
												 pl.z >= 0.f ? hi.z : lo.z };
						if ( simd_dot( pl.xyz, pv ) + pl.w < 0.f ) {
							inside = false;
							break;
						}
					}
					if ( inside )
						onCluster( cl );
				}
			}
		}
	}
}

// ============================================================================
// Distance-Driven Asynchronous Spatial Ring Streamer
// Evaluates tile priority rings around camera on background threads, cooks/loads
// StaticTileBlobs asynchronously, and commits bounded batches to RelocatableHeap
// without stalling the main thread. Evicts distant tiles as whole arena blocks.
// ============================================================================
struct SpatialRingConfig {
	int32_t lod0Radius = 1; // 3x3 high-detail parcels
	int32_t lod1Radius = 3; // 7x7 medium-detail parcels
	int32_t lod2Radius = 5; // 11x11 distant parcels
	uint32_t maxCommitsPerFrame = 4;
	size_t defragBudgetPerFrame = 256u * 1024u;

	[[nodiscard]] static ConfigResult<SpatialRingConfig> fromConfig( const ConfigObject& obj,
																	 std::string_view filePath ) {
		ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		SpatialRingConfig cfg{};
		cfg.lod0Radius = r.requireIntAtLeast( "lod0_radius", 0, 16384 );
		cfg.lod1Radius = r.requireIntAtLeast( "lod1_radius", 0, 16384 );
		cfg.lod2Radius = r.requireIntAtLeast( "lod2_radius", 0, 16384 );
		cfg.maxCommitsPerFrame = r.requireUintAtLeast( "max_commits_per_frame", 1u );
		cfg.defragBudgetPerFrame = r.requireSizeAtLeast( "defrag_budget_per_frame_bytes", 0u );
		if ( r.ok() && ( cfg.lod0Radius > cfg.lod1Radius || cfg.lod1Radius > cfg.lod2Radius ) ) {
			r.fail( ConfigErrorCode::RangeViolation, "lod2_radius",
					"require lod0_radius <= lod1_radius <= lod2_radius" );
		}
		if ( auto st = r.finishStrict(); !st )
			return configErr<SpatialRingConfig>( std::move( st ).error() );
		return configOk<SpatialRingConfig>( std::move( cfg ) );
	}

	[[nodiscard]] static ConfigResult<const SpatialRingConfig*> loadDefaultConfig( ConfigRegistry& registry ) {
		return registry.loadEngine<SpatialRingConfig>( "Core/StaticTileBlob" );
	}
};

class SpatialRingStreamer {
public:
	struct TileKey {
		int32_t x = 0, y = 0;
		uint32_t lod = 0;
		bool operator==( const TileKey& ) const = default;
	};
	struct ResidentTile {
		TileKey key{};
		RelocatableHandle handle{};
		uint64_t lastTouchedFrame = 0;
	};
	using RingConfig = SpatialRingConfig;

private:
	struct PendingResult {
		TileKey key{};
		std::vector<uint8_t> blob;
	};
	struct PendingNode {
		TileKey key{};
		std::vector<uint8_t> blob;
		PendingNode* next = nullptr;
	};
	struct Request {
		TileKey key{};
		int64_t dist2 = 0;
	};
	struct TileKeyHash {
		size_t operator()( const TileKey& k ) const noexcept {
			const uint64_t xy = uint64_t( uint32_t( k.x ) ) | ( uint64_t( uint32_t( k.y ) ) << 32 );
#if defined( __ARM_FEATURE_CRC32 ) && defined( __ARM_ACLE )
			uint32_t h = __crc32cd( 0x9e3779b9u, xy );
			h = __crc32cw( h, k.lod );
			return size_t( h );
#else
			uint64_t h = xy ^ ( uint64_t( k.lod ) * 0x9e3779b97f4a7c15ULL );
			h = ( h ^ ( h >> 30 ) ) * 0xbf58476d1ce4e5b9ULL;
			h = ( h ^ ( h >> 27 ) ) * 0x94d049bb133111ebULL;
			return size_t( h ^ ( h >> 31 ) );
#endif
		}
	};

	RelocatableHeap& heap;
	jobs::Scheduler& scheduler;
	RingConfig config;
	std::vector<ResidentTile> resident;
	FlatHashMap<TileKey, uint32_t, TileKeyHash> residentIndex;
	FlatHashSet<TileKey, TileKeyHash> inFlightSet;
	std::vector<jobs::JobHandle> ioHandles;
	// Lock-free atomic MPSC completion stack (0 mutexes, 0 lock-order hazards, 0 O(N) vector erase).
	alignas( kAllCoreCacheLine ) std::atomic<PendingNode*> readyHead{ nullptr };
	alignas( kAllCoreCacheLine ) std::atomic<bool> shuttingDown{ false };
	std::deque<PendingResult> localReadyQueue;
	std::vector<PendingResult> commitBatchScratch;
	std::vector<Request> missingScratch;
	uint64_t frameIndex = 0;

	bool isResident( TileKey k ) const noexcept { return residentIndex.contains( k ); }
	bool isInFlight( TileKey k ) const noexcept { return inFlightSet.contains( k ); }

	void pushReadyLockFree( TileKey key, std::vector<uint8_t>&& bytes ) noexcept {
		auto* node = new ( std::nothrow ) PendingNode{ key, std::move( bytes ), nullptr };
		if ( !node )
			return;
		PendingNode* head = readyHead.load( std::memory_order_relaxed );
		do {
			node->next = head;
		} while ( !readyHead.compare_exchange_weak( head, node, std::memory_order_release,
													std::memory_order_relaxed ) );
	}

	void harvestReadyLockFree() {
		PendingNode* list = readyHead.exchange( nullptr, std::memory_order_acq_rel );
		if ( !list )
			return;
		// Reverse LIFO Treiber batch into FIFO completion order on the owner thread.
		PendingNode* rev = nullptr;
		while ( list ) {
			PendingNode* next = list->next;
			list->next = rev;
			rev = list;
			list = next;
		}
		while ( rev ) {
			PendingNode* next = rev->next;
			localReadyQueue.push_back( { rev->key, std::move( rev->blob ) } );
			delete rev;
			rev = next;
		}
	}

public:
	SpatialRingStreamer( RelocatableHeap& h, jobs::Scheduler& s, RingConfig cfg = {} )
		: heap( h ), scheduler( s ), config( cfg ) {
		const size_t side = size_t( std::max<int32_t>( cfg.lod2Radius, 0 ) ) * 2u + 1u;
		const size_t maxRingTiles = side * side;
		resident.reserve( maxRingTiles );
		residentIndex.reserve( maxRingTiles * 2u );
		inFlightSet.reserve( maxRingTiles * 2u );
		commitBatchScratch.reserve( cfg.maxCommitsPerFrame );
		missingScratch.reserve( maxRingTiles );
		ioHandles.reserve( maxRingTiles );
	}

	SpatialRingStreamer( const SpatialRingStreamer& ) = delete;
	SpatialRingStreamer& operator=( const SpatialRingStreamer& ) = delete;
	SpatialRingStreamer( SpatialRingStreamer&& ) = delete;
	SpatialRingStreamer& operator=( SpatialRingStreamer&& ) = delete;

	static bool validateStaticTileBlob( std::vector<uint8_t>& blob ) noexcept {
		if ( blob.size() < sizeof( StaticTileHeader ) )
			return false;
		StaticTileHeader hdr{};
		std::memcpy( &hdr, blob.data(), sizeof( StaticTileHeader ) );
		if ( hdr.magic != kStaticTileMagic || hdr.totalBytes != blob.size() )
			return false;

		// Verify CRC32 over the entire blob with the header crc32 field zeroed (matching
		// StaticTileCooker::cook).
		const uint32_t expectedCrc = hdr.crc32;
		uint32_t zero = 0u;
		std::memcpy( blob.data() + offsetof( StaticTileHeader, crc32 ), &zero, sizeof( zero ) );
		const uint32_t actualCrc = resources::checksum( blob );
		std::memcpy( blob.data() + offsetof( StaticTileHeader, crc32 ), &expectedCrc, sizeof( expectedCrc ) );
		if ( actualCrc != expectedCrc )
			return false;

		// Validate every non-empty OffsetPtr section stays strictly inside [sizeof(StaticTileHeader),
		// totalBytes] AND satisfies its element alignment relative to the 128-byte-aligned mounted base
		// (using raw byte offsets without forming unaligned reinterpret_cast pointers over blob.data()).
		auto validSection = [&]( size_t fieldOffset, int32_t rawRel, uint32_t count, size_t elemSize,
								 size_t elemAlign, size_t& outOffset ) noexcept -> bool {
			outOffset = 0u;
			if ( count == 0u )
				return true;
			if ( rawRel == 0 )
				return false;
			const int64_t signedOff = static_cast<int64_t>( fieldOffset ) + static_cast<int64_t>( rawRel );
			if ( signedOff < static_cast<int64_t>( sizeof( StaticTileHeader ) ) ||
				 static_cast<uint64_t>( signedOff ) > static_cast<uint64_t>( blob.size() ) )
				return false;
			const size_t sectionOff = static_cast<size_t>( signedOff );
			if ( ( sectionOff % elemAlign ) != 0u )
				return false;
			const size_t avail = blob.size() - sectionOff;
			if ( uint64_t( count ) > uint64_t( avail ) / uint64_t( elemSize ) )
				return false;
			outOffset = sectionOff;
			return true;
		};

		size_t vertOff = 0u, idxOff = 0u, clusterOff = 0u, bvhOff = 0u, occOff = 0u;
		if ( !validSection( offsetof( StaticTileHeader, vertices ), hdr.vertices.rawOffset(), hdr.vertexCount,
							sizeof( PackedStaticVertex ), alignof( PackedStaticVertex ), vertOff ) ||
			 !validSection( offsetof( StaticTileHeader, indices ), hdr.indices.rawOffset(), hdr.indexCount,
							sizeof( uint32_t ), alignof( uint32_t ), idxOff ) ||
			 !validSection( offsetof( StaticTileHeader, clusters ), hdr.clusters.rawOffset(), hdr.clusterCount,
							sizeof( TileClusterBatch ), alignof( TileClusterBatch ), clusterOff ) ||
			 !validSection( offsetof( StaticTileHeader, bvhNodes ), hdr.bvhNodes.rawOffset(), hdr.bvhNodeCount,
							sizeof( QBVH4Node ), alignof( QBVH4Node ), bvhOff ) ||
			 !validSection( offsetof( StaticTileHeader, occluders ), hdr.occluders.rawOffset(),
							hdr.occluderCount, sizeof( TileOccluderQuad ), alignof( TileOccluderQuad ),
							occOff ) ) {
			return false;
		}
		(void)vertOff;
		(void)idxOff;
		(void)clusterOff;
		(void)occOff;

		// Validate all QBVH4Node child/leaf bounds and verify strict tree acyclicity from root 0.
		if ( hdr.bvhNodeCount > 0u ) {
			constexpr size_t kInlineMaxNodes = 1024u;
			uint8_t inlineVisited[kInlineMaxNodes]{};
			uint32_t inlineStack[kInlineMaxNodes]{};
			std::unique_ptr<uint8_t[]> heapVisited;
			std::unique_ptr<uint32_t[]> heapStack;
			uint8_t* visited = inlineVisited;
			uint32_t* dfsStack = inlineStack;
			if ( hdr.bvhNodeCount > kInlineMaxNodes ) {
				heapVisited.reset( new ( std::nothrow ) uint8_t[hdr.bvhNodeCount]() );
				heapStack.reset( new ( std::nothrow ) uint32_t[hdr.bvhNodeCount]() );
				if ( !heapVisited || !heapStack )
					return false;
				visited = heapVisited.get();
				dfsStack = heapStack.get();
			}

			uint32_t top = 0u;
			uint32_t visitedCount = 0u;
			visited[0] = 1u;
			dfsStack[top++] = 0u;
			while ( top > 0u ) {
				const uint32_t nodeIdx = dfsStack[--top];
				++visitedCount;
				QBVH4Node node{};
				std::memcpy( &node, blob.data() + bvhOff + static_cast<size_t>( nodeIdx ) * sizeof( QBVH4Node ),
							 sizeof( QBVH4Node ) );
				for ( int lane = 0; lane < 4; ++lane ) {
					const int32_t ref = node.child[lane];
					if ( ref == INT32_MIN )
						continue;
					if ( ref >= 0 ) {
						const uint32_t childIdx = static_cast<uint32_t>( ref );
						if ( childIdx >= hdr.bvhNodeCount || visited[childIdx] != 0u )
							return false;
						visited[childIdx] = 1u;
						dfsStack[top++] = childIdx;
					} else {
						const uint32_t first = static_cast<uint32_t>( -( int64_t( ref ) + 1 ) );
						const uint32_t cnt = node.clusterCount[lane];
						if ( cnt == 0u || first >= hdr.clusterCount || cnt > hdr.clusterCount - first )
							return false;
					}
				}
			}
			if ( visitedCount != hdr.bvhNodeCount )
				return false;
		}
		return true;
	}

	~SpatialRingStreamer() {
		shuttingDown.store( true, std::memory_order_release );
		for ( auto& h : ioHandles ) {
			if ( h ) {
				try {
					scheduler.wait( h );
				} catch ( ... ) {
				}
			}
		}
		PendingNode* list = readyHead.exchange( nullptr, std::memory_order_acq_rel );
		while ( list ) {
			PendingNode* next = list->next;
			delete list;
			list = next;
		}
		for ( const auto& tile : resident ) {
			if ( tile.handle )
				(void)heap.free( tile.handle );
		}
		resident.clear();
		residentIndex.clear();
	}

	// Non-blocking per-frame update:
	// 1. Commits up to `maxCommitsPerFrame` ready background blobs into RelocatableHeap.
	// 2. Evicts tiles outside the outer ring in single block-free operations.
	// 3. Schedules missing tiles sorted closest-first onto the async I/O lane.
	// 4. Runs bounded incremental defragmentation if idle.
	template <class FetchBlob>
	uint32_t update( int32_t centerTileX, int32_t centerTileY, FetchBlob&& fetchBlob ) {
		++frameIndex;

		// 1. Commit ready tiles from lock-free MPSC handoff (bounded per frame, O(1) pop_front!).
		uint32_t committed = 0;
		{
			commitBatchScratch.clear();
			harvestReadyLockFree();
			const size_t take = std::min<size_t>( localReadyQueue.size(), config.maxCommitsPerFrame );
			for ( size_t i = 0; i < take; ++i ) {
				commitBatchScratch.push_back( std::move( localReadyQueue.front() ) );
				localReadyQueue.pop_front();
			}
			for ( auto& item : commitBatchScratch ) {
				inFlightSet.erase( item.key );
				if ( !validateStaticTileBlob( item.blob ) )
					continue;
				// Drop stale tile if player already moved out of range while loading.
				const int32_t d =
					std::max( std::abs( item.key.x - centerTileX ), std::abs( item.key.y - centerTileY ) );
				if ( d > config.lod2Radius )
					continue;
				const uint32_t wantedLod = d <= config.lod0Radius ? 0u : ( d <= config.lod1Radius ? 1u : 2u );
				if ( item.key.lod != wantedLod || residentIndex.contains( item.key ) )
					continue;
				const RelocatableHandle h = heap.allocate( item.blob.size(), kCacheLine );
				if ( !h )
					continue;
				void* dst = heap.resolve( h );
				if ( !dst ) {
					heap.free( h );
					continue;
				}
				std::memcpy( dst, item.blob.data(), item.blob.size() );
				const uint32_t idx = uint32_t( resident.size() );
				resident.push_back( { item.key, h, frameIndex } );
				residentIndex.insert_or_assign( item.key, idx );
				++committed;
			}
			commitBatchScratch.clear();
		}

		// 2. Determine desired ring set & evict out-of-range tiles atomically.
		for ( size_t i = 0; i < resident.size(); ) {
			const int32_t d = std::max( std::abs( resident[i].key.x - centerTileX ),
										std::abs( resident[i].key.y - centerTileY ) );
			const uint32_t wantedLod = d <= config.lod0Radius ? 0u : ( d <= config.lod1Radius ? 1u : 2u );
			if ( d > config.lod2Radius || resident[i].key.lod != wantedLod ) {
				heap.free( resident[i].handle );
				residentIndex.erase( resident[i].key );
				if ( i + 1u < resident.size() ) {
					resident[i] = resident.back();
					residentIndex.insert_or_assign( resident[i].key, uint32_t( i ) );
				}
				resident.pop_back();
			} else {
				resident[i].lastTouchedFrame = frameIndex;
				++i;
			}
		}

		// 3. Collect missing tiles prioritized by squared distance from camera (zero scratch alloc, O(1)
		// lookup).
		missingScratch.clear();
		for ( int32_t dy = -config.lod2Radius; dy <= config.lod2Radius; ++dy ) {
			for ( int32_t dx = -config.lod2Radius; dx <= config.lod2Radius; ++dx ) {
				const int32_t cheb = std::max( std::abs( dx ), std::abs( dy ) );
				const uint32_t lod = cheb <= config.lod0Radius ? 0u : ( cheb <= config.lod1Radius ? 1u : 2u );
				const TileKey k{ centerTileX + dx, centerTileY + dy, lod };
				if ( !isResident( k ) && !isInFlight( k ) )
					missingScratch.push_back(
						{ k, int64_t( dx ) * int64_t( dx ) + int64_t( dy ) * int64_t( dy ) } );
			}
		}
		std::sort( missingScratch.begin(), missingScratch.end(),
				   []( const Request& a, const Request& b ) { return a.dist2 < b.dist2; } );

		ioHandles.reserve( ioHandles.size() + missingScratch.size() );
		for ( const auto& req : missingScratch ) {
			inFlightSet.insert( req.key );
			try {
				auto loader = fetchBlob;
				const TileKey key = req.key;
				ioHandles.push_back( scheduler.submitIO( [this, key, loader = std::move( loader )]() noexcept {
					if ( shuttingDown.load( std::memory_order_acquire ) )
						return;
					std::vector<uint8_t> bytes{};
					try {
						bytes = loader( key );
					} catch ( ... ) {
						bytes.clear();
					}
					if ( !shuttingDown.load( std::memory_order_acquire ) )
						pushReadyLockFree( key, std::move( bytes ) );
				} ) );
			} catch ( ... ) {
				inFlightSet.erase( req.key );
				throw;
			}
		}
		ioHandles.erase( std::remove_if( ioHandles.begin(), ioHandles.end(),
										 []( const jobs::JobHandle& h ) { return !h || h->done(); } ),
						 ioHandles.end() );

		// 4. Incremental background defragmentation when frame budget permits.
		if ( committed == 0 && config.defragBudgetPerFrame > 0 )
			heap.defragmentStep( config.defragBudgetPerFrame );

		return committed;
	}

	const StaticTileHeader* resolve( const ResidentTile& t ) const noexcept {
		return static_cast<const StaticTileHeader*>( heap.resolve( t.handle ) );
	}
	std::span<const ResidentTile> tiles() const noexcept { return resident; }
	size_t pendingCount() const noexcept { return inFlightSet.size(); }
	const RingConfig& ringConfig() const noexcept { return config; }

	void drain( int32_t centerTileX, int32_t centerTileY, auto&& fetchBlob ) {
		uint32_t stagnantPasses = 0u;
		while ( !inFlightSet.empty() || !ioHandles.empty() || !localReadyQueue.empty() ||
				readyHead.load( std::memory_order_acquire ) != nullptr ) {
			const size_t beforeInFlight = inFlightSet.size();
			auto handles = std::move( ioHandles );
			ioHandles.clear();
			for ( auto& h : handles ) {
				if ( h )
					scheduler.wait( h );
			}
			const uint32_t committed = update( centerTileX, centerTileY, fetchBlob );
			if ( committed == 0u && localReadyQueue.empty() && inFlightSet.size() >= beforeInFlight ) {
				if ( ++stagnantPasses >= 2u )
					break;
			} else {
				stagnantPasses = 0u;
			}
		}
		update( centerTileX, centerTileY, fetchBlob );
	}
};

} // namespace engine::core
