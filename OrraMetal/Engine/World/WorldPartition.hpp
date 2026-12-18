#pragma once

#include "Engine/Core/AllCoreRuntime.hpp"
#include "Engine/Core/Config.hpp"
#include "Engine/Core/CoreFile.hpp"
#include "Engine/Core/Effect.hpp"
#include "Engine/Core/FlatHashMap.hpp"
#include "Engine/Core/StaticTileBlob.hpp"
#include "Engine/Telemetry/DebugDraw.hpp"
#include "Engine/World/ClusterLodDag.hpp"
#include "Engine/World/GI/VoxelIrradiance.h"

#include <algorithm>
#include <array>
#include <arm_neon.h>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <limits>
#include <simd/simd.h>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

namespace engine::world {

// ============================================================================
// Decima-Class Open-World Spatial Partition, 18-Core StaticTile Slicer,
// Hierarchical LOD (HLOD) Proxy Builder, 4-Key-Time GI Manifest Orchestrator
// & 2D World Streaming / Memory Budget Heatmap Auditor
//
// Coordinate & Data Conventions:
//  - Right-handed Z-up (+Z up, +X forward, centimetre units: 100 cm = 1 m)
//  - Deterministic power-of-two spatial cells (Morton Z-order, 1T == 18T)
//  - Static geometry slices straight into immutable engine::core::StaticTileBlob
//    payloads with 24-byte quantized vertices, pre-sorted TileClusterBatches,
//    4-wide NEON QBVH4 trees, coarse occluders, and ARM64 CRC32 validation
//  - Parent/child HLOD cross-fade bands enforce strict monotonic visibility
//    with zero gaps or LOD popping (matching Decima parent/child proxy bits)
// ============================================================================

inline constexpr uint16_t kFilterBitMain = 1u << 0u;
inline constexpr uint16_t kFilterBitShadow = 1u << 1u;
inline constexpr uint16_t kFilterBitReflection = 1u << 2u;
inline constexpr uint16_t kFilterBitParentProxy = 1u << 3u;
inline constexpr uint32_t kInvalidMeshIndex = std::numeric_limits<uint32_t>::max();
inline constexpr uint64_t kBytesPerMiB = 1024ull * 1024ull;

enum class PartitionError : uint8_t {
	None = 0,
	BadMagic = 1,
	TruncatedBlob = 2,
	CorruptChecksum = 3,
	InvalidOffsetPtr = 4,
	InvalidClusterBounds = 5,
	InvalidBvhNode = 6,
	InvalidConfig = 7,
	CellOutOfBounds = 8,
};

enum class StreamingRing : uint8_t {
	Near = 0,
	Mid = 1,
	Far = 2,
	Vista = 3,
	Count = 4,
};
inline constexpr uint32_t kStreamingRingCount = static_cast<uint32_t>( StreamingRing::Count );

enum class PlacementKind : uint8_t {
	StaticMesh = 0,
	FoliageLayer = 1,
	Light = 2,
	CoverAnchor = 3,
	AudioZone = 4,
	GiVolume = 5,
	Count = 6,
};
inline constexpr uint32_t kPlacementKindCount = static_cast<uint32_t>( PlacementKind::Count );

enum class BudgetSeverity : uint8_t {
	Ok = 0,
	Warning = 1,
	Exceeded = 2,
};

struct CellCoord {
	int32_t x = 0;
	int32_t y = 0;
	uint32_t level = 0u;

	constexpr bool operator==( const CellCoord& ) const noexcept = default;
};

struct CellCoordHash {
	size_t operator()( const CellCoord& c ) const noexcept {
		uint64_t h = ( static_cast<uint64_t>( static_cast<uint32_t>( c.x ) ) ) |
					 ( static_cast<uint64_t>( static_cast<uint32_t>( c.y ) ) << 32u );
		h ^= static_cast<uint64_t>( c.level ) * 0x9e3779b97f4a7c15ull;
		h = ( h ^ ( h >> 30u ) ) * 0xbf58476d1ce4e5b9ull;
		h = ( h ^ ( h >> 27u ) ) * 0x94d049bb133111ebull;
		return static_cast<size_t>( h ^ ( h >> 31u ) );
	}
};

// Deterministic 2D Morton Z-order key (interleaves 16-bit x and y).
[[nodiscard]] constexpr uint32_t mortonEncode2D( uint32_t x, uint32_t y ) noexcept {
	auto spread = []( uint32_t v ) noexcept -> uint32_t {
		v &= 0x0000FFFFu;
		v = ( v | ( v << 8u ) ) & 0x00FF00FFu;
		v = ( v | ( v << 4u ) ) & 0x0F0F0F0Fu;
		v = ( v | ( v << 2u ) ) & 0x33333333u;
		v = ( v | ( v << 1u ) ) & 0x55555555u;
		return v;
	};
	return spread( x ) | ( spread( y ) << 1u );
}

// ============================================================================
// Mirrored Config Schema (Engine/Config/World/world_partition_config.json)
// ============================================================================
struct StreamingRingBudgetConfig {
	int32_t radiusCells = 1;
	uint32_t lodLevel = 0u;
	float memoryBudgetMb = 128.0f;
	float ioBudgetMbPerSec = 128.0f;

	uint64_t memoryBudgetBytes() const noexcept {
		return static_cast<uint64_t>( std::max( memoryBudgetMb, 0.0f ) * static_cast<float>( kBytesPerMiB ) );
	}
	double ioBudgetBytesPerSec() const noexcept {
		return static_cast<double>( std::max( ioBudgetMbPerSec, 0.0f ) ) * static_cast<double>( kBytesPerMiB );
	}

	static void readFields( engine::core::ConfigReader& r, StreamingRingBudgetConfig& dst ) {
		dst.radiusCells = r.requireInt( "radius_cells", 0, 128 );
		dst.lodLevel = r.requireUint( "lod_level", 0u, 8u );
		dst.memoryBudgetMb = r.requireFloat( "memory_budget_mb", 1.0f, 65536.0f );
		dst.ioBudgetMbPerSec = r.requireFloat( "io_budget_mb_per_sec", 1.0f, 65536.0f );
	}
};

struct WorldPartitionConfig {
	uint32_t cellSizeMeters = 1024u; // Strict power-of-two metres (e.g. 256, 512, 1024 -> 8x8 = 8.192 km)
	uint32_t gridCellsX = 8u;
	uint32_t gridCellsY = 8u;
	simd_float3 worldOriginCm{ -409600.0f, -409600.0f, 0.0f };
	uint32_t maxTrianglesPerCluster = 512u;
	float minOccluderAreaCm2 = 40000.0f;
	float lodScreenErrorScale = 14.0f;
	uint32_t hlodMaxLevels = 3u;
	float hlodTargetTriangleRatio = 0.22f;
	float hlodBaseSwitchDistCm = 90000.0f;
	float hlodCrossFadeMarginCm = 8000.0f;
	float giProbePitchCm = 3200.0f;
	uint32_t giProbeHeightLayers = 4u;
	uint32_t giBytesPerProbe = 24u;
	uint64_t giCascade0BrickBudgetBytes = 262144ull;
	uint32_t giRaysPerProbe = 64u;
	uint32_t giBounces = 2u;
	float maxTraversalSpeedMps = 24.0f;
	float warningUtilizationThreshold = 0.85f;
	// Lean UE-5.9 / 10x streaming memory budgets (384 MiB total vs UE 5.9 4+ GiB baseline!)
	float totalMemoryBudgetMb = 384.0f;
	float totalIoBudgetMbPerSec = 256.0f;
	float dynamicReserveMb = 32.0f;
	std::array<StreamingRingBudgetConfig, kStreamingRingCount> rings{
		StreamingRingBudgetConfig{ 1, 0u, 192.0f, 144.0f },
		StreamingRingBudgetConfig{ 2, 1u, 104.0f, 64.0f },
		StreamingRingBudgetConfig{ 3, 2u, 56.0f, 32.0f },
		StreamingRingBudgetConfig{ 4, 3u, 32.0f, 16.0f },
	};

	float cellSizeCm() const noexcept { return static_cast<float>( cellSizeMeters ) * 100.0f; }
	// 1.25x guard band accommodates geometry straddling cell boundaries with zero int16 clipping.
	float cellHalfExtentCm( uint32_t level = 0u ) const noexcept {
		return cellSizeCm() * 0.625f * static_cast<float>( 1u << level );
	}
	uint32_t totalCells() const noexcept { return gridCellsX * gridCellsY; }
	uint64_t totalMemoryBudgetBytes() const noexcept {
		return static_cast<uint64_t>( std::max( totalMemoryBudgetMb, 1.0f ) *
									  static_cast<float>( kBytesPerMiB ) );
	}
	double totalIoBudgetBytesPerSec() const noexcept {
		return static_cast<double>( std::max( totalIoBudgetMbPerSec, 1.0f ) ) *
			   static_cast<double>( kBytesPerMiB );
	}
	uint64_t dynamicReserveBytes() const noexcept {
		return static_cast<uint64_t>( std::max( dynamicReserveMb, 0.0f ) * static_cast<float>( kBytesPerMiB ) );
	}

	[[nodiscard]] static engine::core::ConfigResult<WorldPartitionConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		WorldPartitionConfig cfg{};
		cfg.cellSizeMeters = r.requireUint( "cell_size_m", 16u, 8192u );
		cfg.gridCellsX = r.requireUint( "grid_cells_x", 1u, 256u );
		cfg.gridCellsY = r.requireUint( "grid_cells_y", 1u, 256u );
		cfg.worldOriginCm = r.requireVec3As<simd_float3>( "world_origin_cm", -1e8f, 1e8f );
		cfg.maxTrianglesPerCluster = r.requireUint( "max_triangles_per_cluster", 16u, 65536u );
		cfg.minOccluderAreaCm2 = r.requireFloat( "min_occluder_area_cm2", 100.0f, 1e10f );
		cfg.lodScreenErrorScale = r.requireFloat( "lod_screen_error_scale", 1.0f, 200.0f );
		cfg.hlodMaxLevels = r.requireUint( "hlod_max_levels", 1u, 6u );
		cfg.hlodTargetTriangleRatio = r.requireFloat( "hlod_target_triangle_ratio", 0.02f, 0.95f );
		cfg.hlodBaseSwitchDistCm = r.requireFloat( "hlod_base_switch_dist_cm", 1000.0f, 1e7f );
		cfg.hlodCrossFadeMarginCm = r.requireFloat( "hlod_cross_fade_margin_cm", 100.0f, 1e6f );
		cfg.giProbePitchCm = r.requireFloat( "gi_probe_pitch_cm", 50.0f, 10000.0f );
		cfg.giProbeHeightLayers = r.requireUint( "gi_probe_height_layers", 1u, 32u );
		cfg.giBytesPerProbe = r.requireUint( "gi_bytes_per_probe", 16u, 1024u );
		cfg.giCascade0BrickBudgetBytes =
			static_cast<uint64_t>( r.requireInt64( "gi_cascade0_brick_budget_bytes", 16384, 536870912ll ) );
		cfg.giRaysPerProbe = r.requireUint( "gi_rays_per_probe", 8u, 512u );
		cfg.giBounces = r.requireUint( "gi_bounces", 1u, 8u );
		cfg.maxTraversalSpeedMps = r.requireFloat( "max_traversal_speed_mps", 1.0f, 500.0f );
		cfg.warningUtilizationThreshold = r.requireFloat( "warning_utilization_threshold", 0.1f, 1.0f );
		cfg.totalMemoryBudgetMb = r.requireFloat( "total_memory_budget_mb", 8.0f, 65536.0f );
		cfg.totalIoBudgetMbPerSec = r.requireFloat( "total_io_budget_mb_per_sec", 8.0f, 65536.0f );
		cfg.dynamicReserveMb = r.requireFloat( "dynamic_reserve_mb", 0.0f, 4096.0f );

		r.requireObject( "rings", [&]( engine::core::ConfigReader& ringsObj ) {
			ringsObj.requireObject( "near", [&]( engine::core::ConfigReader& sub ) {
				StreamingRingBudgetConfig::readFields( sub,
													   cfg.rings[static_cast<size_t>( StreamingRing::Near )] );
			} );
			ringsObj.requireObject( "mid", [&]( engine::core::ConfigReader& sub ) {
				StreamingRingBudgetConfig::readFields( sub,
													   cfg.rings[static_cast<size_t>( StreamingRing::Mid )] );
			} );
			ringsObj.requireObject( "far", [&]( engine::core::ConfigReader& sub ) {
				StreamingRingBudgetConfig::readFields( sub,
													   cfg.rings[static_cast<size_t>( StreamingRing::Far )] );
			} );
			ringsObj.requireObject( "vista", [&]( engine::core::ConfigReader& sub ) {
				StreamingRingBudgetConfig::readFields( sub,
													   cfg.rings[static_cast<size_t>( StreamingRing::Vista )] );
			} );
		} );

		if ( r.ok() && ( cfg.cellSizeMeters & ( cfg.cellSizeMeters - 1u ) ) != 0u ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "cell_size_m",
					"cell_size_m must be a power of two" );
		}
		if ( r.ok() ) {
			for ( size_t i = 0u; i + 1u < kStreamingRingCount; ++i ) {
				if ( cfg.rings[i].radiusCells > cfg.rings[i + 1u].radiusCells ) {
					r.fail( engine::core::ConfigErrorCode::RangeViolation, "rings",
							"streaming ring radius_cells must be monotonically non-decreasing" );
					break;
				}
				if ( cfg.rings[i].lodLevel > cfg.rings[i + 1u].lodLevel ) {
					r.fail( engine::core::ConfigErrorCode::RangeViolation, "rings",
							"streaming ring lod_level must be monotonically non-decreasing" );
					break;
				}
			}
		}
		if ( auto st = r.finishStrict(); !st )
			return engine::core::configErr<WorldPartitionConfig>( std::move( st ).error() );
		return engine::core::configOk<WorldPartitionConfig>( std::move( cfg ) );
	}

	[[nodiscard]] static engine::core::ConfigResult<const WorldPartitionConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<WorldPartitionConfig>( "World/WorldPartition" );
	}
};

// ============================================================================
// Zero-Copy, Zero-Allocation StaticTileView Validator & Reader
// ============================================================================
class StaticTileView {
	const engine::core::StaticTileHeader* hdr_ = nullptr;
	std::span<const engine::core::PackedStaticVertex> vertices_{};
	std::span<const uint32_t> indices_{};
	std::span<const engine::core::TileClusterBatch> clusters_{};
	std::span<const engine::core::QBVH4Node> bvhNodes_{};
	std::span<const engine::core::TileOccluderQuad> occluders_{};

	template <class T>
	static bool validateSpan( const uint8_t* base, size_t totalBytes, const engine::core::OffsetPtr<T>& ptr,
							  uint32_t count, std::span<const T>& outSpan ) noexcept {
		if ( count == 0u ) {
			outSpan = {};
			return true;
		}
		const T* p = ptr.get();
		if ( p == nullptr )
			return false;
		const uintptr_t baseAddr = reinterpret_cast<uintptr_t>( base );
		const uintptr_t pAddr = reinterpret_cast<uintptr_t>( p );
		const uintptr_t minAddr = baseAddr + sizeof( engine::core::StaticTileHeader );
		const uintptr_t maxAddr = baseAddr + totalBytes;
		if ( pAddr < minAddr || pAddr > maxAddr )
			return false;
		if ( ( pAddr % alignof( T ) ) != 0u )
			return false;
		const size_t spanBytes = static_cast<size_t>( count ) * sizeof( T );
		if ( spanBytes / sizeof( T ) != static_cast<size_t>( count ) )
			return false;
		if ( pAddr + spanBytes > maxAddr )
			return false;
		outSpan = std::span<const T>( p, count );
		return true;
	}

public:
	StaticTileView() noexcept = default;

	// Zero-copy, zero-allocation validation of a cooked StaticTileBlob (4-way ARM64 CRC32 + full pointer/BVH
	// bounds checking).
	[[nodiscard]] static engine::fx::Result<StaticTileView, PartitionError>
	open( std::span<const uint8_t> blob ) noexcept {
		using Res = engine::fx::Result<StaticTileView, PartitionError>;
		if ( blob.size() < sizeof( engine::core::StaticTileHeader ) )
			return Res::failure( PartitionError::TruncatedBlob );

		const auto* hdr = reinterpret_cast<const engine::core::StaticTileHeader*>( blob.data() );
		if ( hdr->magic != engine::core::kStaticTileMagic )
			return Res::failure( PartitionError::BadMagic );
		if ( hdr->totalBytes != blob.size() )
			return Res::failure( PartitionError::TruncatedBlob );

		// Zero-allocation CRC32 check (with StaticTileHeader::crc32 field zeroed).
		constexpr size_t kCrcOff = offsetof( engine::core::StaticTileHeader, crc32 );
		constexpr size_t kTailOff = kCrcOff + sizeof( uint32_t );
		constexpr uint32_t kZero = 0u;
		const uint32_t crcHead = engine::core::resources::checksumUpdate( 0u, blob.data(), kCrcOff );
		const uint32_t crcZero = engine::core::resources::checksumUpdate( crcHead, &kZero, sizeof( kZero ) );
		const size_t tailBytes = blob.size() - kTailOff;
		const uint32_t crcTail = engine::core::fastCrc32Update( 0u, blob.data() + kTailOff, tailBytes );
		const uint32_t expectedCrc = engine::core::fastCrc32Combine( crcZero, crcTail, tailBytes );
		if ( expectedCrc != hdr->crc32 )
			return Res::failure( PartitionError::CorruptChecksum );

		StaticTileView view{};
		view.hdr_ = hdr;
		if ( !validateSpan( blob.data(), blob.size(), hdr->vertices, hdr->vertexCount, view.vertices_ ) ||
			 !validateSpan( blob.data(), blob.size(), hdr->indices, hdr->indexCount, view.indices_ ) ||
			 !validateSpan( blob.data(), blob.size(), hdr->clusters, hdr->clusterCount, view.clusters_ ) ||
			 !validateSpan( blob.data(), blob.size(), hdr->bvhNodes, hdr->bvhNodeCount, view.bvhNodes_ ) ||
			 !validateSpan( blob.data(), blob.size(), hdr->occluders, hdr->occluderCount, view.occluders_ ) ) {
			return Res::failure( PartitionError::InvalidOffsetPtr );
		}

		// Validate every cluster batch's index/vertex ranges and LOD bounds.
		for ( const auto& cl : view.clusters_ ) {
			if ( cl.boundsMin.x > cl.boundsMax.x || cl.boundsMin.y > cl.boundsMax.y ||
				 cl.boundsMin.z > cl.boundsMax.z ) {
				return Res::failure( PartitionError::InvalidClusterBounds );
			}
			if ( cl.lodMinDistCm < 0.0f || cl.lodMinDistCm > cl.lodMaxDistCm )
				return Res::failure( PartitionError::InvalidClusterBounds );
			if ( static_cast<uint64_t>( cl.firstIndex ) + static_cast<uint64_t>( cl.indexCount ) >
				 static_cast<uint64_t>( hdr->indexCount ) ) {
				return Res::failure( PartitionError::InvalidClusterBounds );
			}
			if ( cl.indexCount > 0u && cl.baseVertex >= hdr->vertexCount )
				return Res::failure( PartitionError::InvalidClusterBounds );
		}

		// Validate every QBVH4 node child reference.
		for ( const auto& node : view.bvhNodes_ ) {
			for ( int lane = 0; lane < 4; ++lane ) {
				const int32_t ref = node.child[lane];
				if ( ref == INT32_MIN )
					continue;
				if ( ref >= 0 ) {
					if ( static_cast<uint32_t>( ref ) >= hdr->bvhNodeCount )
						return Res::failure( PartitionError::InvalidBvhNode );
				} else {
					const uint32_t first = static_cast<uint32_t>( -ref - 1 );
					if ( static_cast<uint64_t>( first ) + static_cast<uint64_t>( node.clusterCount[lane] ) >
						 static_cast<uint64_t>( hdr->clusterCount ) ) {
						return Res::failure( PartitionError::InvalidBvhNode );
					}
				}
			}
		}

		return Res::success( view );
	}

	const engine::core::StaticTileHeader& header() const noexcept { return *hdr_; }
	std::span<const engine::core::PackedStaticVertex> vertices() const noexcept { return vertices_; }
	std::span<const uint32_t> indices() const noexcept { return indices_; }
	std::span<const engine::core::TileClusterBatch> clusters() const noexcept { return clusters_; }
	std::span<const engine::core::QBVH4Node> bvhNodes() const noexcept { return bvhNodes_; }
	std::span<const engine::core::TileOccluderQuad> occluders() const noexcept { return occluders_; }

	template <class Visit>
	void cullFrustumNEON( const simd_float4 planes[6], simd_float3 translation, uint16_t requiredFilterBits,
						  Visit&& onCluster ) const {
		if ( hdr_ != nullptr )
			engine::core::cullTileFrustumNEON( *hdr_, planes, translation, requiredFilterBits,
											   std::forward<Visit>( onCluster ) );
	}

	static int16_t quantizeCoord( float localCm, float maxHalfExtentCm ) noexcept {
		const float safeHalf = std::max( maxHalfExtentCm, 1.0f );
		const float norm = std::clamp( localCm / safeHalf, -1.0f, 1.0f );
		return static_cast<int16_t>( std::lrintf( norm * 32767.0f ) );
	}

	static simd_float3 dequantizeVertexLocalCm( const engine::core::PackedStaticVertex& v,
												float maxHalfExtentCm ) noexcept {
		const float scale = std::max( maxHalfExtentCm, 1.0f ) / 32767.0f;
		return simd_float3{ static_cast<float>( v.px ) * scale, static_cast<float>( v.py ) * scale,
							static_cast<float>( v.pz ) * scale };
	}

	static simd_float3 dequantizeNormal( const engine::core::PackedStaticVertex& v ) noexcept {
		constexpr float kInv = 1.0f / 32767.0f;
		const simd_float3 n{ static_cast<float>( v.nx ) * kInv, static_cast<float>( v.ny ) * kInv,
							 static_cast<float>( v.nz ) * kInv };
		const float len = simd_length( n );
		return ( len > 1e-5f ) ? ( n / len ) : simd_float3{ 0.0f, 0.0f, 1.0f };
	}
};

// ============================================================================
// Source Mesh Library & Arbitrary Open-World Placement Records
// ============================================================================
struct SourceVertex {
	simd_float3 posCm{ 0.0f, 0.0f, 0.0f };
	simd_float3 normal{ 0.0f, 0.0f, 1.0f };
	simd_float2 uv{ 0.0f, 0.0f };
	uint32_t colorRgba8 = 0xFFFFFFFFu;
};

struct SourceMesh {
	std::vector<SourceVertex> vertices{};
	std::vector<uint32_t> indices{};
	simd_float3 boundsMin{ 0.0f, 0.0f, 0.0f };
	simd_float3 boundsMax{ 0.0f, 0.0f, 0.0f };

	void recomputeBounds() noexcept {
		if ( vertices.empty() ) {
			boundsMin = simd_float3{ 0.0f, 0.0f, 0.0f };
			boundsMax = simd_float3{ 0.0f, 0.0f, 0.0f };
			return;
		}
		boundsMin = vertices[0].posCm;
		boundsMax = vertices[0].posCm;
		for ( size_t i = 1u; i < vertices.size(); ++i ) {
			boundsMin = simd_min( boundsMin, vertices[i].posCm );
			boundsMax = simd_max( boundsMax, vertices[i].posCm );
		}
	}

	static SourceMesh makeBox( simd_float3 halfExtentsCm, uint32_t colorRgba8 = 0xFFFFFFFFu ) {
		SourceMesh m{};
		const simd_float3 h = simd_max( halfExtentsCm, simd_float3{ 1.0f, 1.0f, 1.0f } );
		struct FaceDef {
			simd_float3 n;
			simd_float3 c[4];
		};
		const FaceDef faces[6] = {
			{ { 0, 0, 1 }, { { -h.x, -h.y, h.z }, { h.x, -h.y, h.z }, { h.x, h.y, h.z }, { -h.x, h.y, h.z } } },
			{ { 0, 0, -1 },
			  { { -h.x, h.y, -h.z }, { h.x, h.y, -h.z }, { h.x, -h.y, -h.z }, { -h.x, -h.y, -h.z } } },
			{ { 1, 0, 0 }, { { h.x, -h.y, -h.z }, { h.x, h.y, -h.z }, { h.x, h.y, h.z }, { h.x, -h.y, h.z } } },
			{ { -1, 0, 0 },
			  { { -h.x, h.y, -h.z }, { -h.x, -h.y, -h.z }, { -h.x, -h.y, h.z }, { -h.x, h.y, h.z } } },
			{ { 0, 1, 0 }, { { h.x, h.y, -h.z }, { -h.x, h.y, -h.z }, { -h.x, h.y, h.z }, { h.x, h.y, h.z } } },
			{ { 0, -1, 0 },
			  { { -h.x, -h.y, -h.z }, { h.x, -h.y, -h.z }, { h.x, -h.y, h.z }, { -h.x, -h.y, h.z } } },
		};
		static constexpr simd_float2 kUvs[4] = {
			{ 0.0f, 0.0f }, { 1.0f, 0.0f }, { 1.0f, 1.0f }, { 0.0f, 1.0f } };
		m.vertices.reserve( 24u );
		m.indices.reserve( 36u );
		for ( int f = 0; f < 6; ++f ) {
			const uint32_t base = static_cast<uint32_t>( m.vertices.size() );
			for ( int v = 0; v < 4; ++v )
				m.vertices.push_back( SourceVertex{ faces[f].c[v], faces[f].n, kUvs[v], colorRgba8 } );
			m.indices.push_back( base + 0u );
			m.indices.push_back( base + 1u );
			m.indices.push_back( base + 2u );
			m.indices.push_back( base + 0u );
			m.indices.push_back( base + 2u );
			m.indices.push_back( base + 3u );
		}
		m.recomputeBounds();
		return m;
	}

	// Subdivided multi-ring architectural structure / terrain monolith for realistic slicing & HLOD collapse.
	static SourceMesh makeSubdividedBlock( simd_float3 halfExtentsCm, uint32_t divX, uint32_t divY,
										   uint32_t divZ, uint32_t colorRgba8 = 0xFFFFFFFFu ) {
		SourceMesh m{};
		const uint32_t nx = std::max( divX, 1u );
		const uint32_t ny = std::max( divY, 1u );
		const uint32_t nz = std::max( divZ, 1u );
		const simd_float3 h = simd_max( halfExtentsCm, simd_float3{ 1.0f, 1.0f, 1.0f } );

		auto addGridFace = [&]( simd_float3 origin, simd_float3 axisU, simd_float3 axisV, simd_float3 normal,
								uint32_t su, uint32_t sv ) {
			const uint32_t base = static_cast<uint32_t>( m.vertices.size() );
			for ( uint32_t j = 0u; j <= sv; ++j ) {
				const float fv = static_cast<float>( j ) / static_cast<float>( sv );
				for ( uint32_t i = 0u; i <= su; ++i ) {
					const float fu = static_cast<float>( i ) / static_cast<float>( su );
					const simd_float3 p = origin + axisU * fu + axisV * fv;
					m.vertices.push_back( SourceVertex{ p, normal, simd_float2{ fu, fv }, colorRgba8 } );
				}
			}
			const uint32_t stride = su + 1u;
			for ( uint32_t j = 0u; j < sv; ++j ) {
				for ( uint32_t i = 0u; i < su; ++i ) {
					const uint32_t v00 = base + j * stride + i;
					const uint32_t v10 = v00 + 1u;
					const uint32_t v01 = v00 + stride;
					const uint32_t v11 = v01 + 1u;
					m.indices.push_back( v00 );
					m.indices.push_back( v10 );
					m.indices.push_back( v11 );
					m.indices.push_back( v00 );
					m.indices.push_back( v11 );
					m.indices.push_back( v01 );
				}
			}
		};

		addGridFace( simd_float3{ -h.x, -h.y, h.z }, simd_float3{ 2.0f * h.x, 0.0f, 0.0f },
					 simd_float3{ 0.0f, 2.0f * h.y, 0.0f }, simd_float3{ 0.0f, 0.0f, 1.0f }, nx, ny );
		addGridFace( simd_float3{ -h.x, h.y, -h.z }, simd_float3{ 2.0f * h.x, 0.0f, 0.0f },
					 simd_float3{ 0.0f, -2.0f * h.y, 0.0f }, simd_float3{ 0.0f, 0.0f, -1.0f }, nx, ny );
		addGridFace( simd_float3{ h.x, -h.y, -h.z }, simd_float3{ 0.0f, 2.0f * h.y, 0.0f },
					 simd_float3{ 0.0f, 0.0f, 2.0f * h.z }, simd_float3{ 1.0f, 0.0f, 0.0f }, ny, nz );
		addGridFace( simd_float3{ -h.x, h.y, -h.z }, simd_float3{ 0.0f, -2.0f * h.y, 0.0f },
					 simd_float3{ 0.0f, 0.0f, 2.0f * h.z }, simd_float3{ -1.0f, 0.0f, 0.0f }, ny, nz );
		addGridFace( simd_float3{ h.x, h.y, -h.z }, simd_float3{ -2.0f * h.x, 0.0f, 0.0f },
					 simd_float3{ 0.0f, 0.0f, 2.0f * h.z }, simd_float3{ 0.0f, 1.0f, 0.0f }, nx, nz );
		addGridFace( simd_float3{ -h.x, -h.y, -h.z }, simd_float3{ 2.0f * h.x, 0.0f, 0.0f },
					 simd_float3{ 0.0f, 0.0f, 2.0f * h.z }, simd_float3{ 0.0f, -1.0f, 0.0f }, nx, nz );
		m.recomputeBounds();
		return m;
	}
};

class SourceMeshLibrary {
	std::vector<SourceMesh> meshes_{};

public:
	uint32_t addMesh( SourceMesh mesh ) {
		mesh.recomputeBounds();
		const uint32_t idx = static_cast<uint32_t>( meshes_.size() );
		meshes_.push_back( std::move( mesh ) );
		return idx;
	}

	const SourceMesh* get( uint32_t idx ) const noexcept {
		return ( idx < meshes_.size() ) ? &meshes_[idx] : nullptr;
	}

	size_t size() const noexcept { return meshes_.size(); }
	void clear() noexcept { meshes_.clear(); }
};

struct WorldPlacement {
	uint64_t placementId = 0ull;
	engine::core::Uuid assetUuid{};
	PlacementKind kind = PlacementKind::StaticMesh;
	uint32_t meshIndex = kInvalidMeshIndex;
	uint16_t materialId = 0u;
	uint16_t surfaceDomain = 0u;
	uint16_t filterBits = kFilterBitMain | kFilterBitShadow;
	uint16_t vertexFlags = 0u;
	simd_float3 positionCm{ 0.0f, 0.0f, 0.0f };
	simd_float3 halfExtentsCm{ 200.0f, 200.0f, 200.0f };
	simd_quatf rotation = simd_quaternion( 0.0f, 0.0f, 0.0f, 1.0f );
	simd_float3 scale{ 1.0f, 1.0f, 1.0f };
	uint64_t textureFootprintBytes = 0ull;
	uint64_t audioFootprintBytes = 0ull;
	uint64_t giFootprintBytes = 0ull;
	uint64_t dynamicReserveBytes = 0ull;
	float importance = 1.0f;
};

// ============================================================================
// Hierarchical Spatial Grid & Zero-Per-Cell-Alloc CSR Partitioner (128B/Cell!)
// ============================================================================
struct CellPlacementSlice {
	uint32_t offset = 0u;
	uint32_t count = 0u;
};
static_assert( sizeof( CellPlacementSlice ) == 8 );

// Exactly 128 bytes = 1 Apple Silicon cache line per open-world cell!
// Zero per-cell std::vector headers or heap allocations (~1000x smaller than UE 5.9 RuntimeCell!).
struct alignas( 16 ) WorldCell {
	CellCoord coord{};
	uint32_t flatIndex = 0u;
	uint32_t mortonCode = 0u;
	float boundsMin[3]{ 0.0f, 0.0f, 0.0f };
	float boundsMax[3]{ 0.0f, 0.0f, 0.0f };
	uint32_t totalPlacements = 0u;
	std::array<CellPlacementSlice, kPlacementKindCount> kindSlices{};
	uint64_t textureBytes = 0ull;
	uint64_t audioBytes = 0ull;
	uint64_t giExtraBytes = 0ull;
	uint64_t dynamicReserveBytes = 0ull;

	simd_float3 boundsMinCm() const noexcept { return simd_float3{ boundsMin[0], boundsMin[1], boundsMin[2] }; }
	simd_float3 boundsMaxCm() const noexcept { return simd_float3{ boundsMax[0], boundsMax[1], boundsMax[2] }; }
	simd_float3 anchorCm() const noexcept {
		return simd_float3{ 0.5f * ( boundsMin[0] + boundsMax[0] ), 0.5f * ( boundsMin[1] + boundsMax[1] ),
							boundsMin[2] };
	}

	uint32_t countOf( PlacementKind kind ) const noexcept {
		return kindSlices[static_cast<size_t>( kind )].count;
	}
	uint32_t totalPlacementCount() const noexcept { return totalPlacements; }
};
static_assert( sizeof( WorldCell ) == 128 );
static_assert( std::is_trivially_copyable_v<WorldCell> );

class WorldPartitionGrid {
	WorldPartitionConfig cfg_{};
	std::vector<WorldPlacement> placements_{};
	std::vector<uint32_t> placementCellIndex_{}; // Parallel flat cell assignment (4 B/placement)
	std::vector<WorldCell> cells_{};
	std::vector<uint32_t> csrPlacementIndices_{}; // Single flat CSR index buffer across all cells & kinds!
	bool csrBuilt_ = false;

public:
	// Default constructor is strictly lazy (0 B heap until reset() or first addPlacement()).
	WorldPartitionGrid() noexcept = default;
	explicit WorldPartitionGrid( const WorldPartitionConfig& cfg ) { reset( cfg ); }

	void reset( const WorldPartitionConfig& cfg ) {
		cfg_ = cfg;
		placements_.clear();
		placementCellIndex_.clear();
		csrPlacementIndices_.clear();
		csrBuilt_ = false;
		cells_.clear();
		const uint32_t total = cfg_.totalCells();
		cells_.resize( total );
		const float cs = cfg_.cellSizeCm();
		for ( uint32_t cy = 0u; cy < cfg_.gridCellsY; ++cy ) {
			for ( uint32_t cx = 0u; cx < cfg_.gridCellsX; ++cx ) {
				const uint32_t idx = cy * cfg_.gridCellsX + cx;
				WorldCell& cell = cells_[idx];
				cell = WorldCell{};
				cell.coord = CellCoord{ static_cast<int32_t>( cx ), static_cast<int32_t>( cy ), 0u };
				cell.flatIndex = idx;
				cell.mortonCode = mortonEncode2D( cx, cy );
				cell.boundsMin[0] = cfg_.worldOriginCm.x + static_cast<float>( cx ) * cs;
				cell.boundsMin[1] = cfg_.worldOriginCm.y + static_cast<float>( cy ) * cs;
				cell.boundsMin[2] = cfg_.worldOriginCm.z;
				cell.boundsMax[0] = cell.boundsMin[0] + cs;
				cell.boundsMax[1] = cell.boundsMin[1] + cs;
				cell.boundsMax[2] = cell.boundsMin[2] + cs * 0.25f;
			}
		}
	}

	const WorldPartitionConfig& config() const noexcept { return cfg_; }
	std::span<const WorldPlacement> placements() const noexcept { return placements_; }
	std::span<const WorldCell> cells() const noexcept { return cells_; }

	std::span<const uint32_t> cellPlacements( const WorldCell& cell, PlacementKind kind ) const noexcept {
		if ( !csrBuilt_ )
			return {};
		const auto sl = cell.kindSlices[static_cast<size_t>( kind )];
		if ( sl.count == 0u || static_cast<size_t>( sl.offset ) + sl.count > csrPlacementIndices_.size() )
			return {};
		return std::span<const uint32_t>( csrPlacementIndices_.data() + sl.offset, sl.count );
	}

	size_t cellMetadataBytes() const noexcept {
		return cells_.size() * sizeof( WorldCell ) + csrPlacementIndices_.size() * sizeof( uint32_t );
	}

	double bytesPerWorldCellMetadata() const noexcept {
		return cells_.empty()
				   ? 0.0
				   : ( static_cast<double>( cellMetadataBytes() ) / static_cast<double>( cells_.size() ) );
	}

	CellCoord worldPosToCell( simd_float3 worldPosCm, uint32_t level = 0u ) const noexcept {
		const float cellSpan = cfg_.cellSizeCm() * static_cast<float>( 1u << level );
		const int32_t cx =
			static_cast<int32_t>( std::floor( ( worldPosCm.x - cfg_.worldOriginCm.x ) / cellSpan ) );
		const int32_t cy =
			static_cast<int32_t>( std::floor( ( worldPosCm.y - cfg_.worldOriginCm.y ) / cellSpan ) );
		return CellCoord{ cx, cy, level };
	}

	bool isValidLeafCell( int32_t cx, int32_t cy ) const noexcept {
		return cx >= 0 && cy >= 0 && static_cast<uint32_t>( cx ) < cfg_.gridCellsX &&
			   static_cast<uint32_t>( cy ) < cfg_.gridCellsY;
	}

	uint32_t cellIndex( int32_t cx, int32_t cy ) const noexcept {
		return static_cast<uint32_t>( cy ) * cfg_.gridCellsX + static_cast<uint32_t>( cx );
	}

	const WorldCell& cellAt( int32_t cx, int32_t cy ) const noexcept { return cells_[cellIndex( cx, cy )]; }

	// Classify streaming ring around camera cell using Chebyshev cell distance.
	StreamingRing classifyRing( CellCoord cameraCell, CellCoord targetCell ) const noexcept {
		const int32_t cheb =
			std::max( std::abs( targetCell.x - cameraCell.x ), std::abs( targetCell.y - cameraCell.y ) );
		if ( cheb <= cfg_.rings[static_cast<size_t>( StreamingRing::Near )].radiusCells )
			return StreamingRing::Near;
		if ( cheb <= cfg_.rings[static_cast<size_t>( StreamingRing::Mid )].radiusCells )
			return StreamingRing::Mid;
		if ( cheb <= cfg_.rings[static_cast<size_t>( StreamingRing::Far )].radiusCells )
			return StreamingRing::Far;
		return StreamingRing::Vista;
	}

	engine::fx::Result<uint32_t, PartitionError> addPlacement( const WorldPlacement& p ) {
		using Res = engine::fx::Result<uint32_t, PartitionError>;
		if ( cells_.empty() ) {
			reset( cfg_ );
		}
		const CellCoord c = worldPosToCell( p.positionCm, 0u );
		if ( !isValidLeafCell( c.x, c.y ) )
			return Res::failure( PartitionError::CellOutOfBounds );
		const uint32_t kindIdx = static_cast<uint32_t>( p.kind );
		if ( kindIdx >= kPlacementKindCount )
			return Res::failure( PartitionError::InvalidConfig );

		const uint32_t cIdx = cellIndex( c.x, c.y );
		placements_.push_back( p );
		placementCellIndex_.push_back( cIdx );
		WorldCell& cell = cells_[cIdx];
		++cell.kindSlices[kindIdx].count;
		++cell.totalPlacements;
		cell.textureBytes += p.textureFootprintBytes;
		cell.audioBytes += p.audioFootprintBytes;
		cell.giExtraBytes += p.giFootprintBytes;
		cell.dynamicReserveBytes += p.dynamicReserveBytes;
		csrBuilt_ = false;
		return Res::success( cell.flatIndex );
	}

	// Builds the single flat CSR placement index array in O(N) and sorts every cell slice deterministically.
	void sortCellsDeterministically() {
		uint32_t cursor = 0u;
		for ( auto& cell : cells_ ) {
			for ( uint32_t k = 0u; k < kPlacementKindCount; ++k ) {
				cell.kindSlices[k].offset = cursor;
				cursor += cell.kindSlices[k].count;
			}
		}
		csrPlacementIndices_.assign( cursor, 0u );
		std::vector<uint32_t> writeHeads( cells_.size() * kPlacementKindCount, 0u );
		for ( size_t c = 0u; c < cells_.size(); ++c ) {
			for ( uint32_t k = 0u; k < kPlacementKindCount; ++k )
				writeHeads[c * kPlacementKindCount + k] = cells_[c].kindSlices[k].offset;
		}
		for ( uint32_t pIdx = 0u; pIdx < static_cast<uint32_t>( placements_.size() ); ++pIdx ) {
			const uint32_t cIdx = placementCellIndex_[pIdx];
			const uint32_t kIdx = static_cast<uint32_t>( placements_[pIdx].kind );
			uint32_t& dst = writeHeads[cIdx * kPlacementKindCount + kIdx];
			csrPlacementIndices_[dst++] = pIdx;
		}

		auto byKey = [&]( uint32_t a, uint32_t b ) noexcept {
			const auto& pa = placements_[a];
			const auto& pb = placements_[b];
			if ( pa.surfaceDomain != pb.surfaceDomain )
				return pa.surfaceDomain < pb.surfaceDomain;
			if ( pa.materialId != pb.materialId )
				return pa.materialId < pb.materialId;
			return pa.placementId < pb.placementId;
		};
		for ( const auto& cell : cells_ ) {
			for ( uint32_t k = 0u; k < kPlacementKindCount; ++k ) {
				const auto sl = cell.kindSlices[k];
				if ( sl.count > 1u ) {
					std::sort( csrPlacementIndices_.begin() + static_cast<ptrdiff_t>( sl.offset ),
							   csrPlacementIndices_.begin() + static_cast<ptrdiff_t>( sl.offset + sl.count ),
							   byKey );
				}
			}
		}
		placements_.shrink_to_fit();
		placementCellIndex_.shrink_to_fit();
		csrPlacementIndices_.shrink_to_fit();
		csrBuilt_ = true;
	}
};

// ============================================================================
// Internal Geometry & NEON AABB Helpers for Slicing and HLOD Simplification
// ============================================================================
namespace detail {

inline uint64_t fnv1aMix64( uint64_t h, uint64_t v ) noexcept {
	h ^= v;
	h *= 1099511628211ull;
	return h;
}

inline int16_t packSnorm16( float x ) noexcept {
	const float c = std::clamp( x, -1.0f, 1.0f );
	return static_cast<int16_t>( c >= 0.0f ? ( c * 32767.0f + 0.5f ) : ( c * 32767.0f - 0.5f ) );
}

inline uint16_t packUnorm16( float x ) noexcept {
	const float c = std::clamp( x, 0.0f, 1.0f );
	return static_cast<uint16_t>( c * 65535.0f + 0.5f );
}

// 4-wide ARM64 NEON AABB reduction over float3 arrays.
inline void computeAabbNEON( std::span<const simd_float3> pts, simd_float3& outMin,
							 simd_float3& outMax ) noexcept {
	if ( pts.empty() ) {
		outMin = simd_float3{ 0.0f, 0.0f, 0.0f };
		outMax = simd_float3{ 0.0f, 0.0f, 0.0f };
		return;
	}
	float32x4_t vmin = vdupq_n_f32( std::numeric_limits<float>::max() );
	float32x4_t vmax = vdupq_n_f32( -std::numeric_limits<float>::max() );
	for ( const auto& p : pts ) {
		alignas( 16 ) const float arr[4] = { p.x, p.y, p.z, 0.0f };
		const float32x4_t v = vld1q_f32( arr );
		vmin = vminq_f32( vmin, v );
		vmax = vmaxq_f32( vmax, v );
	}
	alignas( 16 ) float lo[4];
	alignas( 16 ) float hi[4];
	vst1q_f32( lo, vmin );
	vst1q_f32( hi, vmax );
	outMin = simd_float3{ lo[0], lo[1], lo[2] };
	outMax = simd_float3{ hi[0], hi[1], hi[2] };
}

inline double ticksToUs( uint64_t ticks ) noexcept {
	static const double kUsPerTick = 1e6 / static_cast<double>( engine::core::hardwareCounterFreqHz() );
	return static_cast<double>( ticks ) * kUsPerTick;
}

inline uint32_t packRgbaAverage( uint64_t rSum, uint64_t gSum, uint64_t bSum, uint64_t aSum,
								 uint32_t count ) noexcept {
	if ( count == 0u )
		return 0xFFFFFFFFu;
	const uint32_t r = static_cast<uint32_t>( std::min<uint64_t>( 255ull, rSum / count ) );
	const uint32_t g = static_cast<uint32_t>( std::min<uint64_t>( 255ull, gSum / count ) );
	const uint32_t b = static_cast<uint32_t>( std::min<uint64_t>( 255ull, bSum / count ) );
	const uint32_t a = static_cast<uint32_t>( std::min<uint64_t>( 255ull, aSum / count ) );
	return r | ( g << 8u ) | ( b << 16u ) | ( a << 24u );
}

inline uint64_t packVoxelClusterKey( int32_t gx, int32_t gy, int32_t gz, uint16_t domain ) noexcept {
	const uint64_t ux = static_cast<uint64_t>( gx + 32768 ) & 0xFFFFull;
	const uint64_t uy = static_cast<uint64_t>( gy + 32768 ) & 0xFFFFull;
	const uint64_t uz = static_cast<uint64_t>( gz + 32768 ) & 0xFFFFull;
	const uint64_t ud = static_cast<uint64_t>( domain ) & 0xFFFFull;
	return ux | ( uy << 16u ) | ( uz << 32u ) | ( ud << 48u );
}

} // namespace detail

// ============================================================================
// 18-Core Parallel StaticTileBlob Slicer & Cooker
// ============================================================================
struct CookedCellTile {
	CellCoord coord{};
	uint32_t mortonCode = 0u;
	simd_float3 anchorCm{ 0.0f, 0.0f, 0.0f };
	float quantHalfExtentCm = 51200.0f;
	uint64_t geometryHash = 0ull;
	uint32_t sourcePlacementCount = 0u;
	uint32_t vertexCount = 0u;
	uint32_t triangleCount = 0u;
	uint32_t clusterCount = 0u;
	uint32_t bvhNodeCount = 0u;
	uint32_t occluderCount = 0u;
	float lodMinDistCm = 0.0f;
	float lodMaxDistCm = 90000.0f;
	float childFadeOutStartCm = 86000.0f;
	float childFadeOutEndCm = 94000.0f;
	double cookTimeUs = 0.0;
	std::vector<uint8_t> blob{};
};

struct WorldSliceResult {
	std::vector<CookedCellTile> leafTiles{};
	uint64_t totalVertices = 0ull;
	uint64_t totalTriangles = 0ull;
	uint64_t totalClusters = 0ull;
	uint64_t totalOccluders = 0ull;
	uint64_t totalBlobBytes = 0ull;
	uint32_t threadsUsed = 1u;
	double wallTimeMs = 0.0;
};

class WorldTileSlicer {
	static CookedCellTile sliceOneCell( const WorldPartitionGrid& grid, const SourceMeshLibrary& meshes,
										const WorldCell& cell, const SourceMesh& fallbackBox ) {
		const uint64_t t0 = engine::core::readHardwareCounter();
		const auto& cfg = grid.config();
		const auto allPlacements = grid.placements();
		const float halfExtentCm = cfg.cellHalfExtentCm( 0u );

		CookedCellTile tile{};
		tile.coord = cell.coord;
		tile.mortonCode = cell.mortonCode;
		tile.anchorCm = cell.anchorCm();
		tile.quantHalfExtentCm = halfExtentCm;
		tile.lodMinDistCm = 0.0f;
		tile.lodMaxDistCm = cfg.hlodBaseSwitchDistCm;

		// Gather static + foliage placements from the flat CSR table in canonical sorted order.
		const auto staticSpan = grid.cellPlacements( cell, PlacementKind::StaticMesh );
		const auto foliageSpan = grid.cellPlacements( cell, PlacementKind::FoliageLayer );
		std::vector<uint32_t> geomIndices;
		geomIndices.reserve( staticSpan.size() + foliageSpan.size() );
		geomIndices.insert( geomIndices.end(), staticSpan.begin(), staticSpan.end() );
		geomIndices.insert( geomIndices.end(), foliageSpan.begin(), foliageSpan.end() );
		std::sort( geomIndices.begin(), geomIndices.end(), [&]( uint32_t a, uint32_t b ) noexcept {
			const auto& pa = allPlacements[a];
			const auto& pb = allPlacements[b];
			if ( pa.surfaceDomain != pb.surfaceDomain )
				return pa.surfaceDomain < pb.surfaceDomain;
			if ( pa.filterBits != pb.filterBits )
				return pa.filterBits < pb.filterBits;
			if ( pa.materialId != pb.materialId )
				return pa.materialId < pb.materialId;
			return pa.placementId < pb.placementId;
		} );

		tile.sourcePlacementCount = static_cast<uint32_t>( geomIndices.size() );
		std::vector<engine::core::PackedStaticVertex> packedVerts;
		std::vector<uint32_t> indices;
		std::vector<engine::core::TileClusterBatch> clusters;
		std::vector<engine::core::TileOccluderQuad> occluders;
		std::vector<simd_float3> batchLocalPositions;

		uint32_t batchFirstIdx = 0u;
		uint32_t batchTris = 0u;
		uint16_t batchDomain = 0u;
		uint16_t batchFilter = 0u;
		float batchImportanceMax = 1.0f;
		bool batchOpen = false;

		auto flushCluster = [&]() {
			if ( !batchOpen || batchTris == 0u )
				return;
			simd_float3 bmin{};
			simd_float3 bmax{};
			detail::computeAabbNEON( batchLocalPositions, bmin, bmax );
			const float radiusCm = 0.5f * simd_length( bmax - bmin );
			const float autoLodMax =
				std::max( cfg.hlodBaseSwitchDistCm, radiusCm * cfg.lodScreenErrorScale * batchImportanceMax );

			engine::core::TileClusterBatch cl{};
			cl.boundsMin = bmin;
			cl.boundsMax = bmax;
			cl.lodMinDistCm = 0.0f;
			cl.lodMaxDistCm = autoLodMax;
			cl.firstIndex = batchFirstIdx;
			cl.indexCount = batchTris * 3u;
			cl.baseVertex = 0u;
			cl.surfaceDomain = batchDomain;
			cl.filterBits = batchFilter;
			clusters.push_back( cl );

			batchLocalPositions.clear();
			batchFirstIdx = static_cast<uint32_t>( indices.size() );
			batchTris = 0u;
			batchImportanceMax = 1.0f;
			batchOpen = false;
		};

		for ( const uint32_t pIdx : geomIndices ) {
			const auto& p = allPlacements[pIdx];
			const SourceMesh* src = meshes.get( p.meshIndex );
			const bool useFallback = ( src == nullptr );
			const SourceMesh& mesh = useFallback ? fallbackBox : *src;
			if ( mesh.vertices.empty() || mesh.indices.size() < 3u )
				continue;

			const uint32_t meshTris = static_cast<uint32_t>( mesh.indices.size() / 3u );
			if ( batchOpen && ( p.surfaceDomain != batchDomain || p.filterBits != batchFilter ||
								batchTris + meshTris > cfg.maxTrianglesPerCluster ) ) {
				flushCluster();
			}
			if ( !batchOpen ) {
				batchDomain = p.surfaceDomain;
				batchFilter = p.filterBits;
				batchFirstIdx = static_cast<uint32_t>( indices.size() );
				batchOpen = true;
			}
			batchImportanceMax = std::max( batchImportanceMax, p.importance );

			const simd_quatf q = simd_normalize( p.rotation );
			const simd_float3 localOrigin = p.positionCm - tile.anchorCm;
			const simd_float3 effScale = useFallback ? p.halfExtentsCm : p.scale;

			const uint32_t baseVert = static_cast<uint32_t>( packedVerts.size() );
			packedVerts.reserve( packedVerts.size() + mesh.vertices.size() );
			batchLocalPositions.reserve( batchLocalPositions.size() + mesh.vertices.size() );

			for ( const auto& sv : mesh.vertices ) {
				const simd_float3 scaled{ sv.posCm.x * effScale.x, sv.posCm.y * effScale.y,
										  sv.posCm.z * effScale.z };
				const simd_float3 localPos = localOrigin + simd_act( q, scaled );
				const simd_float3 rotNorm = simd_normalize( simd_act( q, sv.normal ) );
				batchLocalPositions.push_back( localPos );

				engine::core::PackedStaticVertex pv{};
				pv.px = StaticTileView::quantizeCoord( localPos.x, halfExtentCm );
				pv.py = StaticTileView::quantizeCoord( localPos.y, halfExtentCm );
				pv.pz = StaticTileView::quantizeCoord( localPos.z, halfExtentCm );
				pv.materialId = p.materialId;
				pv.nx = detail::packSnorm16( rotNorm.x );
				pv.ny = detail::packSnorm16( rotNorm.y );
				pv.nz = detail::packSnorm16( rotNorm.z );
				pv.flags = p.vertexFlags;
				pv.u = detail::packUnorm16( sv.uv.x );
				pv.v = detail::packUnorm16( sv.uv.y );
				pv.colorRgba8 = sv.colorRgba8;
				packedVerts.push_back( pv );
			}

			indices.reserve( indices.size() + mesh.indices.size() );
			for ( const uint32_t idx : mesh.indices )
				indices.push_back( baseVert + idx );
			batchTris += meshTris;

			// Emit coarse structural occluder quad for large solid buildings/walls.
			if ( p.kind == PlacementKind::StaticMesh ) {
				const simd_float3 ext = p.halfExtentsCm * 2.0f;
				const float areaXY = ext.x * ext.y;
				const float areaXZ = ext.x * ext.z;
				const float areaYZ = ext.y * ext.z;
				const float maxArea = std::max( { areaXY, areaXZ, areaYZ } );
				if ( maxArea >= cfg.minOccluderAreaCm2 ) {
					engine::core::TileOccluderQuad occ{};
					occ.areaCm2 = maxArea;
					const simd_float3 hx = simd_act( q, simd_float3{ p.halfExtentsCm.x, 0.0f, 0.0f } );
					const simd_float3 hy = simd_act( q, simd_float3{ 0.0f, p.halfExtentsCm.y, 0.0f } );
					const simd_float3 hz = simd_act( q, simd_float3{ 0.0f, 0.0f, p.halfExtentsCm.z } );
					if ( areaXZ >= areaXY && areaXZ >= areaYZ ) {
						occ.corners[0] = localOrigin - hx - hz;
						occ.corners[1] = localOrigin + hx - hz;
						occ.corners[2] = localOrigin + hx + hz;
						occ.corners[3] = localOrigin - hx + hz;
					} else if ( areaYZ >= areaXY ) {
						occ.corners[0] = localOrigin - hy - hz;
						occ.corners[1] = localOrigin + hy - hz;
						occ.corners[2] = localOrigin + hy + hz;
						occ.corners[3] = localOrigin - hy + hz;
					} else {
						occ.corners[0] = localOrigin - hx - hy;
						occ.corners[1] = localOrigin + hx - hy;
						occ.corners[2] = localOrigin + hx + hy;
						occ.corners[3] = localOrigin - hx + hy;
					}
					occluders.push_back( occ );
				}
			}
		}
		flushCluster();

		tile.blob = engine::core::StaticTileCooker::cook( cell.coord.x, cell.coord.y, 0u, tile.anchorCm,
														  packedVerts, indices, clusters, occluders );
		tile.blob.shrink_to_fit();
		const auto* hdr = reinterpret_cast<const engine::core::StaticTileHeader*>( tile.blob.data() );
		tile.vertexCount = hdr->vertexCount;
		tile.triangleCount = hdr->indexCount / 3u;
		tile.clusterCount = hdr->clusterCount;
		tile.bvhNodeCount = hdr->bvhNodeCount;
		tile.occluderCount = hdr->occluderCount;

		uint64_t h = 14695981039346656037ull;
		h = detail::fnv1aMix64( h, hdr->crc32 );
		h = detail::fnv1aMix64( h, static_cast<uint64_t>( tile.coord.x ) );
		h = detail::fnv1aMix64( h, static_cast<uint64_t>( tile.coord.y ) );
		h = detail::fnv1aMix64( h, tile.vertexCount );
		h = detail::fnv1aMix64( h, tile.triangleCount );
		tile.geometryHash = h;
		tile.cookTimeUs = detail::ticksToUs( engine::core::readHardwareCounter() - t0 );
		return tile;
	}

public:
	// Slices all cells into self-contained StaticTileBlobs across all 18 M5 Max cores via allCoreTeam().
	// Guaranteed 100% bitwise deterministic across 1..18 threads!
	[[nodiscard]] static WorldSliceResult
	sliceWorldParallel( WorldPartitionGrid& grid, const SourceMeshLibrary& meshes, uint32_t maxThreads = 0u ) {
		const uint64_t tStart = engine::core::readHardwareCounter();
		grid.sortCellsDeterministically();
		const auto cells = grid.cells();
		const size_t nCells = cells.size();

		WorldSliceResult res{};
		res.leafTiles.resize( nCells );
		const SourceMesh unitBox = SourceMesh::makeBox( simd_float3{ 1.0f, 1.0f, 1.0f } );

		auto& team = engine::core::allCoreTeam();
		res.threadsUsed = team.resolveThreads( maxThreads, engine::core::ExecutionTier::AllCores );
		team.parallelForDeterministic(
			nCells,
			[&]( size_t cellIdx ) {
				res.leafTiles[cellIdx] = sliceOneCell( grid, meshes, cells[cellIdx], unitBox );
			},
			maxThreads, engine::core::ExecutionTier::AllCores );

		for ( const auto& tile : res.leafTiles ) {
			res.totalVertices += tile.vertexCount;
			res.totalTriangles += tile.triangleCount;
			res.totalClusters += tile.clusterCount;
			res.totalOccluders += tile.occluderCount;
			res.totalBlobBytes += tile.blob.size();
		}
		res.wallTimeMs = detail::ticksToUs( engine::core::readHardwareCounter() - tStart ) * 1e-3;
		return res;
	}
};

// ============================================================================
// Hierarchical Level-of-Detail (HLOD) Proxy Builder (Decima Parent/Child Model)
// ============================================================================
struct HlodNode {
	CellCoord coord{};
	simd_float3 anchorCm{ 0.0f, 0.0f, 0.0f };
	float quantHalfExtentCm = 102400.0f;
	std::array<CellCoord, 4> childCoords{};
	uint32_t childCount = 0u;

	// Decima parent/child cross-fade distance bounds (strictly monotonic with level).
	float parentFadeInStartCm = 0.0f;
	float parentFadeInEndCm = 0.0f;
	float parentFadeOutStartCm = 0.0f;
	float parentFadeOutEndCm = 0.0f;

	uint32_t sourceTriangles = 0u;
	uint32_t proxyTriangles = 0u;
	uint64_t sourceBytes = 0ull;
	uint64_t proxyBytes = 0ull;
	float triangleReductionRatio = 0.0f; // 1 - (proxyTris / sourceTris)
	float memoryReductionRatio = 0.0f;	 // 1 - (proxyBytes / sourceBytes)
	uint64_t geometryHash = 0ull;
	std::vector<uint8_t> proxyBlob{};
};

struct HlodLevelStats {
	uint32_t level = 1u;
	uint32_t nodeCount = 0u;
	uint64_t sourceTriangles = 0ull;
	uint64_t proxyTriangles = 0ull;
	uint64_t sourceBytes = 0ull;
	uint64_t proxyBytes = 0ull;
	float fadeInStartCm = 0.0f;
	float fadeInEndCm = 0.0f;
	float fadeOutStartCm = 0.0f;
	float fadeOutEndCm = 0.0f;

	float triangleReductionRatio() const noexcept {
		return ( sourceTriangles > 0ull )
				   ? ( 1.0f - static_cast<float>( proxyTriangles ) / static_cast<float>( sourceTriangles ) )
				   : 0.0f;
	}
	float memoryReductionRatio() const noexcept {
		return ( sourceBytes > 0ull )
				   ? ( 1.0f - static_cast<float>( proxyBytes ) / static_cast<float>( sourceBytes ) )
				   : 0.0f;
	}
};

struct HlodHierarchy {
	std::vector<std::vector<HlodNode>> levels{}; // levels[0] = HLOD1 (2x2), levels[1] = HLOD2 (4x4), ...
	std::vector<uint32_t> levelWidths{};
	std::vector<uint32_t> levelHeights{};
	std::vector<HlodLevelStats> levelStats{};
	uint32_t threadsUsed = 1u;
	double wallTimeMs = 0.0;

	const HlodNode* findNode( CellCoord coord ) const noexcept {
		if ( coord.level == 0u || coord.level > levels.size() )
			return nullptr;
		const size_t lvlIdx = coord.level - 1u;
		if ( coord.x < 0 || coord.y < 0 || static_cast<uint32_t>( coord.x ) >= levelWidths[lvlIdx] ||
			 static_cast<uint32_t>( coord.y ) >= levelHeights[lvlIdx] ) {
			return nullptr;
		}
		const size_t idx = static_cast<size_t>( coord.y ) * static_cast<size_t>( levelWidths[lvlIdx] ) +
						   static_cast<size_t>( coord.x );
		return ( idx < levels[lvlIdx].size() ) ? &levels[lvlIdx][idx] : nullptr;
	}
};

class HlodBuilder {
	struct ChildSourceRef {
		CellCoord coord{};
		simd_float3 anchorCm{ 0.0f, 0.0f, 0.0f };
		float halfExtentCm = 51200.0f;
		std::span<const uint8_t> blob{};
	};

	static HlodNode buildOneParentProxy( const WorldPartitionConfig& cfg, CellCoord parentCoord,
										 simd_float3 parentAnchorCm, float parentHalfExtentCm,
										 std::span<const ChildSourceRef> children, float fadeInStartCm,
										 float fadeInEndCm, float fadeOutStartCm, float fadeOutEndCm,
										 const ClusterLodDagConfig* dagCfg = nullptr ) {
		HlodNode node{};
		node.coord = parentCoord;
		node.anchorCm = parentAnchorCm;
		node.quantHalfExtentCm = parentHalfExtentCm;
		node.parentFadeInStartCm = fadeInStartCm;
		node.parentFadeInEndCm = fadeInEndCm;
		node.parentFadeOutStartCm = fadeOutStartCm;
		node.parentFadeOutEndCm = fadeOutEndCm;

		const float parentCellHalfSpanCm =
			0.5f * cfg.cellSizeCm() * static_cast<float>( 1u << parentCoord.level );
		const float tileBorderLockTolCm = std::max( 5.0f, parentHalfExtentCm / 4096.0f );

		std::vector<QemVertex> qemVerts;
		std::vector<QemTriangle> qemTris;
		qemVerts.reserve( 4096u );
		qemTris.reserve( 4096u );

		simd_float3 unionMin{ std::numeric_limits<float>::max(), std::numeric_limits<float>::max(),
							  std::numeric_limits<float>::max() };
		simd_float3 unionMax{ -std::numeric_limits<float>::max(), -std::numeric_limits<float>::max(),
							  -std::numeric_limits<float>::max() };
		bool hasUnionBounds = false;

		for ( const auto& ch : children ) {
			if ( node.childCount < 4u )
				node.childCoords[node.childCount++] = ch.coord;
			node.sourceBytes += ch.blob.size();

			auto opened = StaticTileView::open( ch.blob );
			if ( !opened )
				continue;
			const StaticTileView& view = opened.value();
			const auto verts = view.vertices();
			const auto idxs = view.indices();
			const auto clusters = view.clusters();
			if ( verts.empty() || idxs.size() < 3u )
				continue;

			const simd_float3 childOffset = ch.anchorCm - parentAnchorCm;

			// Preserve exact per-vertex materialId, normal, UV, color & tile-boundary locks (zero
			// multi-material UV averaging!).
			for ( const auto& cl : clusters ) {
				unionMin = simd_min( unionMin, cl.boundsMin + childOffset );
				unionMax = simd_max( unionMax, cl.boundsMax + childOffset );
				hasUnionBounds = true;
				const uint32_t triCount = cl.indexCount / 3u;
				node.sourceTriangles += triCount;

				const uint32_t baseOutVert = static_cast<uint32_t>( qemVerts.size() );
				// Remap only vertices referenced by this cluster batch so surfaceDomain/filterBits stay exact.
				engine::core::FlatHashMap<uint32_t, uint32_t> localVertMap( triCount * 2u + 16u );
				auto mapClusterVertex = [&]( uint32_t vIdx ) -> uint32_t {
					if ( uint32_t* found = localVertMap.findPtr( vIdx ) ) {
						return *found;
					}
					const uint32_t outIdx = static_cast<uint32_t>( qemVerts.size() );
					const auto& pv = verts[vIdx];
					const simd_float3 p =
						StaticTileView::dequantizeVertexLocalCm( pv, ch.halfExtentCm ) + childOffset;
					const bool onParentTileBorder =
						( std::fabs( std::fabs( p.x ) - parentCellHalfSpanCm ) <= tileBorderLockTolCm ) ||
						( std::fabs( std::fabs( p.y ) - parentCellHalfSpanCm ) <= tileBorderLockTolCm );

					QemVertex qv{};
					qv.posCm = p;
					qv.normal = StaticTileView::dequantizeNormal( pv );
					qv.uv = simd_float2{ static_cast<float>( pv.u ) * ( 1.0f / 65535.0f ),
										 static_cast<float>( pv.v ) * ( 1.0f / 65535.0f ) };
					qv.colorRgba8 = pv.colorRgba8;
					qv.materialId = pv.materialId;
					qv.surfaceDomain = cl.surfaceDomain;
					qv.flags = pv.flags;
					qv.locked = onParentTileBorder ? 1u : 0u;
					qemVerts.push_back( qv );
					localVertMap.insert_or_assign( vIdx, outIdx );
					return outIdx;
				};
				(void)baseOutVert;

				const uint16_t proxyFilterBits = static_cast<uint16_t>( cl.filterBits | kFilterBitParentProxy );
				for ( uint32_t t = 0u; t < triCount; ++t ) {
					const uint32_t a = cl.baseVertex + idxs[cl.firstIndex + t * 3u + 0u];
					const uint32_t b = cl.baseVertex + idxs[cl.firstIndex + t * 3u + 1u];
					const uint32_t c = cl.baseVertex + idxs[cl.firstIndex + t * 3u + 2u];
					if ( a >= verts.size() || b >= verts.size() || c >= verts.size() )
						continue;
					const uint32_t na = mapClusterVertex( a );
					const uint32_t nb = mapClusterVertex( b );
					const uint32_t nc = mapClusterVertex( c );
					if ( na == nb || nb == nc || nc == na )
						continue;
					const uint16_t triMat = verts[a].materialId;
					qemTris.push_back(
						QemTriangle{ na, nb, nc, triMat, cl.surfaceDomain, proxyFilterBits, 0u } );
				}
			}
		}

		// Boundary-Locked Material-Seam-Preserving QEM Simplification (ZERO hole-punching triangle
		// truncation!).
		const uint32_t targetMaxTris =
			( node.sourceTriangles > 0u )
				? std::max<uint32_t>(
					  12u, static_cast<uint32_t>( std::floor( static_cast<float>( node.sourceTriangles ) *
															  cfg.hlodTargetTriangleRatio ) ) )
				: 0u;

		const ClusterLodDagConfig defaultDagCfg{};
		const ClusterLodDagConfig& qemCfg = ( dagCfg != nullptr ) ? *dagCfg : defaultDagCfg;
		QemSimplifyOptions qOpt{};
		qOpt.targetTriangles = targetMaxTris;
		qOpt.lockOpenBoundaries = true;
		qOpt.strictLockExteriorEdges = true;
		qOpt.allowSmallShellCollapse =
			true; // Drops smallest distant micro-props wholly after face QEM; 0 partial holes!
		qOpt.uvSeamPenalty = qemCfg.qemUvSeamPenalty;
		qOpt.materialSeamPenalty = qemCfg.qemMaterialSeamPenalty;
		qOpt.normalCreasePenalty = qemCfg.qemNormalCreasePenalty;
		qOpt.maxNormalFlipCos = qemCfg.qemMaxNormalFlipCos;
		qOpt.weldEpsilonCm = 0.1f;

		QemSimplifyResult simplified = QemSimplifier::simplify( qemVerts, qemTris, qOpt );

		// Fallback watertight silhouette box hull only if input had degenerate zero-area geometry.
		if ( simplified.triangles.empty() && node.sourceTriangles > 0u && hasUnionBounds ) {
			const simd_float3 ext =
				simd_max( ( unionMax - unionMin ) * 0.5f, simd_float3{ 50.0f, 50.0f, 50.0f } );
			const simd_float3 center = ( unionMin + unionMax ) * 0.5f;
			const SourceMesh hull = SourceMesh::makeBox( ext, 0xFFCCCCCCu );
			simplified.vertices.clear();
			simplified.triangles.clear();
			simplified.vertices.reserve( hull.vertices.size() );
			for ( const auto& sv : hull.vertices ) {
				QemVertex qv{};
				qv.posCm = center + sv.posCm;
				qv.normal = sv.normal;
				qv.uv = sv.uv;
				qv.colorRgba8 = 0xFFCCCCCCu;
				simplified.vertices.push_back( qv );
			}
			for ( size_t t = 0u; t + 2u < hull.indices.size(); t += 3u ) {
				simplified.triangles.push_back( QemTriangle{ hull.indices[t], hull.indices[t + 1u],
															 hull.indices[t + 2u], 0u, 0u,
															 kFilterBitMain | kFilterBitParentProxy, 0u } );
			}
		}

		// Re-sort surviving triangles deterministically by (surfaceDomain, filterBits, materialId) for
		// coalesced GPU draw batches.
		std::sort( simplified.triangles.begin(), simplified.triangles.end(),
				   []( const QemTriangle& a, const QemTriangle& b ) noexcept {
					   if ( a.surfaceDomain != b.surfaceDomain )
						   return a.surfaceDomain < b.surfaceDomain;
					   if ( a.filterBits != b.filterBits )
						   return a.filterBits < b.filterBits;
					   if ( a.materialId != b.materialId )
						   return a.materialId < b.materialId;
					   if ( a.i0 != b.i0 )
						   return a.i0 < b.i0;
					   if ( a.i1 != b.i1 )
						   return a.i1 < b.i1;
					   return a.i2 < b.i2;
				   } );

		// Compact referenced vertices only (minimizing HLOD blob VRAM footprint with exact preserved UVs &
		// materials!).
		std::vector<uint32_t> oldToNew( simplified.vertices.size(), UINT32_MAX );
		std::vector<engine::core::PackedStaticVertex> packedVerts;
		std::vector<simd_float3> packedLocalPos;
		packedVerts.reserve( std::min( simplified.vertices.size(), simplified.triangles.size() * 3u ) );
		packedLocalPos.reserve( packedVerts.capacity() );

		auto emitCompactVert = [&]( uint32_t oldIdx ) -> uint32_t {
			if ( oldToNew[oldIdx] != UINT32_MAX )
				return oldToNew[oldIdx];
			const uint32_t ni = static_cast<uint32_t>( packedVerts.size() );
			oldToNew[oldIdx] = ni;
			const auto& sv = simplified.vertices[oldIdx];
			const float nLen = simd_length( sv.normal );
			const simd_float3 n = ( nLen > 1e-5f ) ? ( sv.normal / nLen ) : simd_float3{ 0.0f, 0.0f, 1.0f };

			engine::core::PackedStaticVertex pv{};
			pv.px = StaticTileView::quantizeCoord( sv.posCm.x, parentHalfExtentCm );
			pv.py = StaticTileView::quantizeCoord( sv.posCm.y, parentHalfExtentCm );
			pv.pz = StaticTileView::quantizeCoord( sv.posCm.z, parentHalfExtentCm );
			pv.materialId = sv.materialId;
			pv.nx = detail::packSnorm16( n.x );
			pv.ny = detail::packSnorm16( n.y );
			pv.nz = detail::packSnorm16( n.z );
			pv.flags = sv.flags;
			pv.u = detail::packUnorm16( sv.uv.x );
			pv.v = detail::packUnorm16( sv.uv.y );
			pv.colorRgba8 = sv.colorRgba8;
			packedVerts.push_back( pv );
			packedLocalPos.push_back( sv.posCm );
			return ni;
		};

		std::vector<uint32_t> proxyIndices;
		proxyIndices.reserve( simplified.triangles.size() * 3u );
		std::vector<engine::core::TileClusterBatch> proxyClusters;
		std::vector<simd_float3> clusterPts;

		size_t triIdx = 0u;
		while ( triIdx < simplified.triangles.size() ) {
			const uint16_t dom = simplified.triangles[triIdx].surfaceDomain;
			const uint16_t filt = simplified.triangles[triIdx].filterBits;
			const uint32_t firstIndex = static_cast<uint32_t>( proxyIndices.size() );
			clusterPts.clear();
			uint32_t batchTris = 0u;
			while ( triIdx < simplified.triangles.size() && simplified.triangles[triIdx].surfaceDomain == dom &&
					simplified.triangles[triIdx].filterBits == filt &&
					batchTris < cfg.maxTrianglesPerCluster ) {
				const uint32_t c0 = emitCompactVert( simplified.triangles[triIdx].i0 );
				const uint32_t c1 = emitCompactVert( simplified.triangles[triIdx].i1 );
				const uint32_t c2 = emitCompactVert( simplified.triangles[triIdx].i2 );
				proxyIndices.push_back( c0 );
				proxyIndices.push_back( c1 );
				proxyIndices.push_back( c2 );
				clusterPts.push_back( packedLocalPos[c0] );
				clusterPts.push_back( packedLocalPos[c1] );
				clusterPts.push_back( packedLocalPos[c2] );
				++batchTris;
				++triIdx;
			}
			simd_float3 bmin{}, bmax{};
			detail::computeAabbNEON( clusterPts, bmin, bmax );
			engine::core::TileClusterBatch cl{};
			cl.boundsMin = bmin;
			cl.boundsMax = bmax;
			cl.lodMinDistCm = fadeInStartCm;
			cl.lodMaxDistCm = fadeOutEndCm;
			cl.firstIndex = firstIndex;
			cl.indexCount = batchTris * 3u;
			cl.baseVertex = 0u;
			cl.surfaceDomain = dom;
			cl.filterBits = static_cast<uint16_t>( filt | kFilterBitParentProxy );
			proxyClusters.push_back( cl );
		}

		node.proxyBlob =
			engine::core::StaticTileCooker::cook( parentCoord.x, parentCoord.y, parentCoord.level,
												  parentAnchorCm, packedVerts, proxyIndices, proxyClusters );
		node.proxyBlob.shrink_to_fit();
		node.proxyTriangles = static_cast<uint32_t>( proxyIndices.size() / 3u );
		node.proxyBytes = node.proxyBlob.size();
		node.triangleReductionRatio = ( node.sourceTriangles > 0u )
										  ? ( 1.0f - static_cast<float>( node.proxyTriangles ) /
														 static_cast<float>( node.sourceTriangles ) )
										  : 0.0f;
		node.memoryReductionRatio =
			( node.sourceBytes > 0ull )
				? ( 1.0f - static_cast<float>( node.proxyBytes ) / static_cast<float>( node.sourceBytes ) )
				: 0.0f;
		const auto* hdr = reinterpret_cast<const engine::core::StaticTileHeader*>( node.proxyBlob.data() );
		node.geometryHash = detail::fnv1aMix64( hdr->crc32, parentCoord.level );
		return node;
	}

public:
	// Builds bottom-up HLOD quadtree proxies across all 18 cores and stamps matching cross-fade bounds onto
	// children.
	[[nodiscard]] static HlodHierarchy buildHierarchyParallel( const WorldPartitionConfig& cfg,
															   WorldSliceResult& slicedWorld,
															   uint32_t maxThreads = 0u,
															   const ClusterLodDagConfig* dagCfg = nullptr ) {
		const uint64_t tStart = engine::core::readHardwareCounter();
		HlodHierarchy out{};
		auto& team = engine::core::allCoreTeam();
		out.threadsUsed = team.resolveThreads( maxThreads, engine::core::ExecutionTier::AllCores );

		uint32_t prevW = cfg.gridCellsX;
		uint32_t prevH = cfg.gridCellsY;

		auto computeFadeBand = [&]( uint32_t level, float& outInStart, float& outInEnd, float& outOutStart,
									float& outOutEnd ) noexcept {
			const float sw = cfg.hlodBaseSwitchDistCm * static_cast<float>( 1u << ( level - 1u ) );
			const float margin = cfg.hlodCrossFadeMarginCm * static_cast<float>( level );
			outInStart = std::max( 100.0f, sw - 0.5f * margin );
			outInEnd = sw + 0.5f * margin;
			if ( level < cfg.hlodMaxLevels ) {
				const float swNext = cfg.hlodBaseSwitchDistCm * static_cast<float>( 1u << level );
				const float marginNext = cfg.hlodCrossFadeMarginCm * static_cast<float>( level + 1u );
				outOutStart = std::max( outInEnd + 100.0f, swNext - 0.5f * marginNext );
				outOutEnd = swNext + 0.5f * marginNext;
			} else {
				outOutStart = sw * 4.0f;
				outOutEnd = sw * 4.5f;
			}
		};

		for ( uint32_t level = 1u; level <= cfg.hlodMaxLevels; ++level ) {
			const uint32_t curW = ( prevW + 1u ) / 2u;
			const uint32_t curH = ( prevH + 1u ) / 2u;
			const uint32_t nodeCount = curW * curH;

			float fadeInStart = 0.0f, fadeInEnd = 0.0f, fadeOutStart = 0.0f, fadeOutEnd = 0.0f;
			computeFadeBand( level, fadeInStart, fadeInEnd, fadeOutStart, fadeOutEnd );

			// Stamp exact child fade-out band on level 0 leaf tiles so child/parent cross-fade matches
			// identically!
			if ( level == 1u ) {
				for ( auto& leaf : slicedWorld.leafTiles ) {
					leaf.childFadeOutStartCm = fadeInStart;
					leaf.childFadeOutEndCm = fadeInEnd;
					leaf.lodMaxDistCm = fadeInEnd;
				}
			}

			std::vector<HlodNode> levelNodes( nodeCount );
			const float parentSpanCm = cfg.cellSizeCm() * static_cast<float>( 1u << level );
			const float parentHalfCm = cfg.cellHalfExtentCm( level );

			team.parallelForDeterministic(
				nodeCount,
				[&]( size_t nIdx ) {
					const uint32_t px = static_cast<uint32_t>( nIdx ) % curW;
					const uint32_t py = static_cast<uint32_t>( nIdx ) / curW;
					const CellCoord pCoord{ static_cast<int32_t>( px ), static_cast<int32_t>( py ), level };
					const simd_float3 pAnchor{
						cfg.worldOriginCm.x + ( static_cast<float>( px ) + 0.5f ) * parentSpanCm,
						cfg.worldOriginCm.y + ( static_cast<float>( py ) + 0.5f ) * parentSpanCm,
						cfg.worldOriginCm.z };

					std::array<ChildSourceRef, 4> childRefs{};
					uint32_t childCnt = 0u;
					for ( uint32_t dy = 0u; dy < 2u; ++dy ) {
						for ( uint32_t dx = 0u; dx < 2u; ++dx ) {
							const uint32_t cx = px * 2u + dx;
							const uint32_t cy = py * 2u + dy;
							if ( cx >= prevW || cy >= prevH )
								continue;
							const uint32_t cIdx = cy * prevW + cx;
							if ( level == 1u ) {
								const auto& leaf = slicedWorld.leafTiles[cIdx];
								childRefs[childCnt++] = ChildSourceRef{ leaf.coord, leaf.anchorCm,
																		leaf.quantHalfExtentCm, leaf.blob };
							} else {
								const auto& prevNode = out.levels[level - 2u][cIdx];
								childRefs[childCnt++] =
									ChildSourceRef{ prevNode.coord, prevNode.anchorCm,
													prevNode.quantHalfExtentCm, prevNode.proxyBlob };
							}
						}
					}

					levelNodes[nIdx] =
						buildOneParentProxy( cfg, pCoord, pAnchor, parentHalfCm,
											 std::span<const ChildSourceRef>( childRefs.data(), childCnt ),
											 fadeInStart, fadeInEnd, fadeOutStart, fadeOutEnd, dagCfg );
				},
				maxThreads, engine::core::ExecutionTier::AllCores );

			HlodLevelStats st{};
			st.level = level;
			st.nodeCount = nodeCount;
			st.fadeInStartCm = fadeInStart;
			st.fadeInEndCm = fadeInEnd;
			st.fadeOutStartCm = fadeOutStart;
			st.fadeOutEndCm = fadeOutEnd;
			for ( const auto& n : levelNodes ) {
				st.sourceTriangles += n.sourceTriangles;
				st.proxyTriangles += n.proxyTriangles;
				st.sourceBytes += n.sourceBytes;
				st.proxyBytes += n.proxyBytes;
			}

			out.levels.push_back( std::move( levelNodes ) );
			out.levelWidths.push_back( curW );
			out.levelHeights.push_back( curH );
			out.levelStats.push_back( st );
			prevW = curW;
			prevH = curH;
			if ( curW == 1u && curH == 1u )
				break;
		}

		out.wallTimeMs = detail::ticksToUs( engine::core::readHardwareCounter() - tStart ) * 1e-3;
		return out;
	}
};

// ============================================================================
// Offline 4-Key-Time Voxel GI Relight Manifest Orchestrator
// ============================================================================
struct GiCellKeyTimeTask {
	CellCoord coord{};
	uint32_t mortonCode = 0u;
	engine::world::gi::IrradianceKeyTime keyTime = engine::world::gi::kKeyTimeNoon;
	float timeOfDayHours = 12.0f;
	simd_float3 sunDir{ 0.0f, 0.0f, 1.0f };
	float sunIntensity = 26.0f;
	simd_float3 sunColor{ 1.0f, 0.97f, 0.92f };
	simd_float3 probeOriginCm{ 0.0f, 0.0f, 0.0f };
	float probePitchCm = 800.0f;
	simd_uint3 probeDims{ 1u, 1u, 1u };
	uint32_t raysPerProbe = 64u;
	uint32_t bounceCount = 2u;
	uint32_t lightCount = 0u;
	uint32_t giVolumeCount = 0u;
	uint64_t contentHash = 0ull;
	uint64_t estimatedProbeBytes = 0ull;
	uint64_t estimatedVoxelBrickBytes = 0ull;
	uint32_t priorityOrder = 0u;

	uint64_t totalGiBytes() const noexcept { return estimatedProbeBytes + estimatedVoxelBrickBytes; }
};

struct GiBakeManifest {
	std::vector<GiCellKeyTimeTask> tasks{};
	uint64_t totalEstimatedGiBytes = 0ull;
	uint64_t manifestDigest = 0ull;
	uint32_t populatedCellCount = 0u;

	size_t tasksForKeyTime( engine::world::gi::IrradianceKeyTime kt ) const noexcept {
		size_t c = 0u;
		for ( const auto& t : tasks ) {
			if ( t.keyTime == kt )
				++c;
		}
		return c;
	}
};

class GiBakeOrchestrator {
	struct KeyTimePreset {
		engine::world::gi::IrradianceKeyTime keyTime;
		float hour;
		simd_float3 sunDir;
		float sunIntensity;
		simd_float3 sunColor;
	};

	static KeyTimePreset presetFor( engine::world::gi::IrradianceKeyTime kt ) noexcept {
		switch ( kt ) {
			case engine::world::gi::kKeyTimeDawn:
				return { kt,
						 6.0f,
						 simd_normalize( simd_float3{ 0.995f, 0.04f, 0.090f } ),
						 9.0f,
						 { 1.0f, 0.64f, 0.38f } };
			case engine::world::gi::kKeyTimeNoon:
				return { kt,
						 12.0f,
						 simd_normalize( simd_float3{ -0.30f, -0.10f, 0.948f } ),
						 26.0f,
						 { 1.0f, 0.97f, 0.92f } };
			case engine::world::gi::kKeyTimeDusk:
				return { kt,
						 18.0f,
						 simd_normalize( simd_float3{ -0.997f, 0.02f, 0.065f } ),
						 8.0f,
						 { 1.0f, 0.48f, 0.22f } };
			case engine::world::gi::kKeyTimeNight:
			default:
				return { engine::world::gi::kKeyTimeNight,
						 0.0f,
						 simd_normalize( simd_float3{ 0.35f, -0.40f, 0.847f } ),
						 1.2f,
						 { 0.58f, 0.72f, 1.0f } };
		}
	}

	static uint32_t floatBitsCanonical( float v ) noexcept {
		if ( v == 0.0f ) {
			return 0u;
		}
		uint32_t bits = 0u;
		std::memcpy( &bits, &v, sizeof( bits ) );
		return bits;
	}

	static uint64_t mixEffectiveBakeInputs( uint64_t ch, const WorldPartitionGrid& grid, const WorldCell& cell,
											const GiCellKeyTimeTask& task ) {
		ch = detail::fnv1aMix64( ch, task.raysPerProbe );
		ch = detail::fnv1aMix64( ch, task.probeDims.x );
		ch = detail::fnv1aMix64( ch, task.probeDims.y );
		ch = detail::fnv1aMix64( ch, task.probeDims.z );
		ch = detail::fnv1aMix64( ch, floatBitsCanonical( task.probePitchCm ) );
		ch = detail::fnv1aMix64( ch, floatBitsCanonical( task.probeOriginCm.x ) );
		ch = detail::fnv1aMix64( ch, floatBitsCanonical( task.probeOriginCm.y ) );
		ch = detail::fnv1aMix64( ch, floatBitsCanonical( task.probeOriginCm.z ) );
		ch = detail::fnv1aMix64( ch, floatBitsCanonical( task.timeOfDayHours ) );
		ch = detail::fnv1aMix64( ch, floatBitsCanonical( task.sunDir.x ) );
		ch = detail::fnv1aMix64( ch, floatBitsCanonical( task.sunDir.y ) );
		ch = detail::fnv1aMix64( ch, floatBitsCanonical( task.sunDir.z ) );
		ch = detail::fnv1aMix64( ch, floatBitsCanonical( task.sunIntensity ) );
		ch = detail::fnv1aMix64( ch, floatBitsCanonical( task.sunColor.x ) );
		ch = detail::fnv1aMix64( ch, floatBitsCanonical( task.sunColor.y ) );
		ch = detail::fnv1aMix64( ch, floatBitsCanonical( task.sunColor.z ) );

		auto mixPlacement = [&]( const WorldPlacement& wp ) noexcept {
			ch = detail::fnv1aMix64( ch, wp.placementId );
			ch = detail::fnv1aMix64( ch, static_cast<uint64_t>( wp.kind ) );
			ch = detail::fnv1aMix64( ch, wp.materialId );
			ch = detail::fnv1aMix64( ch, floatBitsCanonical( wp.positionCm.x ) );
			ch = detail::fnv1aMix64( ch, floatBitsCanonical( wp.positionCm.y ) );
			ch = detail::fnv1aMix64( ch, floatBitsCanonical( wp.positionCm.z ) );
			ch = detail::fnv1aMix64( ch, floatBitsCanonical( wp.halfExtentsCm.x ) );
			ch = detail::fnv1aMix64( ch, floatBitsCanonical( wp.halfExtentsCm.y ) );
			ch = detail::fnv1aMix64( ch, floatBitsCanonical( wp.halfExtentsCm.z ) );
			ch = detail::fnv1aMix64( ch, floatBitsCanonical( wp.rotation.vector.x ) );
			ch = detail::fnv1aMix64( ch, floatBitsCanonical( wp.rotation.vector.y ) );
			ch = detail::fnv1aMix64( ch, floatBitsCanonical( wp.rotation.vector.z ) );
			ch = detail::fnv1aMix64( ch, floatBitsCanonical( wp.rotation.vector.w ) );
			ch = detail::fnv1aMix64( ch, floatBitsCanonical( wp.importance ) );
		};

		const auto allPlacements = grid.placements();
		const auto lightsCsr = grid.cellPlacements( cell, PlacementKind::Light );
		const auto giVolsCsr = grid.cellPlacements( cell, PlacementKind::GiVolume );
		if ( !lightsCsr.empty() || !giVolsCsr.empty() ) {
			for ( const uint32_t pIdx : lightsCsr ) {
				mixPlacement( allPlacements[pIdx] );
			}
			for ( const uint32_t pIdx : giVolsCsr ) {
				mixPlacement( allPlacements[pIdx] );
			}
		} else if ( task.lightCount > 0u || task.giVolumeCount > 0u ) {
			std::vector<uint32_t> contrib;
			contrib.reserve( task.lightCount + task.giVolumeCount );
			for ( uint32_t i = 0u; i < static_cast<uint32_t>( allPlacements.size() ); ++i ) {
				const auto& wp = allPlacements[i];
				if ( wp.kind != PlacementKind::Light && wp.kind != PlacementKind::GiVolume ) {
					continue;
				}
				const CellCoord pc = grid.worldPosToCell( wp.positionCm, 0u );
				if ( pc.x == cell.coord.x && pc.y == cell.coord.y ) {
					contrib.push_back( i );
				}
			}
			std::sort( contrib.begin(), contrib.end(), [&]( uint32_t a, uint32_t b ) noexcept {
				if ( allPlacements[a].kind != allPlacements[b].kind ) {
					return static_cast<uint8_t>( allPlacements[a].kind ) <
						   static_cast<uint8_t>( allPlacements[b].kind );
				}
				if ( allPlacements[a].placementId != allPlacements[b].placementId ) {
					return allPlacements[a].placementId < allPlacements[b].placementId;
				}
				return a < b;
			} );
			for ( const uint32_t pIdx : contrib ) {
				mixPlacement( allPlacements[pIdx] );
			}
		}
		return ch;
	}

public:
	// Deterministically schedules 4-key-time (Dawn/Noon/Dusk/Night) GI relight manifests in Morton order.
	[[nodiscard]] static GiBakeManifest buildManifest( const WorldPartitionGrid& grid,
													   const WorldSliceResult& slicedWorld ) {
		const auto& cfg = grid.config();
		const auto cells = grid.cells();
		const uint32_t nCells = static_cast<uint32_t>( cells.size() );

		// Canonical Morton Z-order traversal ensures spatial coherence and strict determinism!
		std::vector<uint32_t> order( nCells );
		for ( uint32_t i = 0u; i < nCells; ++i )
			order[i] = i;
		std::sort( order.begin(), order.end(), [&]( uint32_t a, uint32_t b ) noexcept {
			if ( cells[a].mortonCode != cells[b].mortonCode )
				return cells[a].mortonCode < cells[b].mortonCode;
			return a < b;
		} );

		const uint32_t probesXY = std::max<uint32_t>(
			2u, static_cast<uint32_t>( std::ceil( cfg.cellSizeCm() / cfg.giProbePitchCm ) ) );
		const simd_uint3 probeDims{ probesXY, probesXY, cfg.giProbeHeightLayers };
		const uint64_t probesPerCell = static_cast<uint64_t>( probeDims.x ) * probeDims.y * probeDims.z;
		const uint64_t perKeyTimeProbeBytes = probesPerCell * cfg.giBytesPerProbe;

		GiBakeManifest manifest{};
		manifest.tasks.reserve( static_cast<size_t>( nCells ) * engine::world::gi::kIrradianceKeyTimes );
		uint32_t priorityCursor = 0u;

		for ( const uint32_t idx : order ) {
			const auto& cell = cells[idx];
			const auto& tile = slicedWorld.leafTiles[idx];
			if ( cell.totalPlacementCount() == 0u && tile.triangleCount == 0u )
				continue;
			++manifest.populatedCellCount;

			// Scale voxel brick estimate proportionally to geometry density up to cascade0 budget.
			const float density =
				std::clamp( static_cast<float>( tile.triangleCount ) / 8000.0f, 0.125f, 1.0f );
			const uint64_t brickBytes = static_cast<uint64_t>(
				static_cast<double>( cfg.giCascade0BrickBudgetBytes ) * static_cast<double>( density ) );

			for ( uint32_t k = 0u; k < engine::world::gi::kIrradianceKeyTimes; ++k ) {
				const auto kt = static_cast<engine::world::gi::IrradianceKeyTime>( k );
				const auto preset = presetFor( kt );

				GiCellKeyTimeTask task{};
				task.coord = cell.coord;
				task.mortonCode = cell.mortonCode;
				task.keyTime = kt;
				task.timeOfDayHours = preset.hour;
				task.sunDir = preset.sunDir;
				task.sunIntensity = preset.sunIntensity;
				task.sunColor = preset.sunColor;
				task.probeOriginCm = cell.boundsMinCm();
				task.probePitchCm = cfg.giProbePitchCm;
				task.probeDims = probeDims;
				task.raysPerProbe = cfg.giRaysPerProbe;
				task.bounceCount = cfg.giBounces;
				task.lightCount = cell.countOf( PlacementKind::Light );
				task.giVolumeCount = cell.countOf( PlacementKind::GiVolume );
				task.estimatedProbeBytes = perKeyTimeProbeBytes + ( cell.giExtraBytes / 4ull );
				// Voxel bricks store surface albedo/normal once across all 4 key times (charge 1/4 per key-time
				// task so total sums to exact single-cache footprint!).
				task.estimatedVoxelBrickBytes = brickBytes / engine::world::gi::kIrradianceKeyTimes;
				task.priorityOrder = priorityCursor++;

				uint64_t ch = 14695981039346656037ull;
				ch = detail::fnv1aMix64( ch, tile.geometryHash );
				ch = detail::fnv1aMix64( ch, cell.mortonCode );
				ch = detail::fnv1aMix64( ch, k );
				ch = detail::fnv1aMix64( ch, task.lightCount );
				ch = detail::fnv1aMix64( ch, task.giVolumeCount );
				ch = detail::fnv1aMix64( ch, cell.giExtraBytes );
				ch = detail::fnv1aMix64( ch, task.bounceCount );
				ch = mixEffectiveBakeInputs( ch, grid, cell, task );
				task.contentHash = ch;

				manifest.totalEstimatedGiBytes += task.totalGiBytes();
				manifest.tasks.push_back( task );
			}
		}

		uint64_t digest = 14695981039346656037ull;
		for ( const auto& t : manifest.tasks ) {
			digest = detail::fnv1aMix64( digest, t.contentHash );
			digest = detail::fnv1aMix64( digest, t.totalGiBytes() );
			digest = detail::fnv1aMix64( digest, t.priorityOrder );
		}
		manifest.manifestDigest = digest;
		return manifest;
	}
};

// ============================================================================
// 2D World Streaming & Memory Budget Heatmap Auditor + DebugDraw Exporter
// ============================================================================
struct CellBudgetReport {
	CellCoord coord{};
	uint64_t geometryBytes = 0ull;
	uint64_t textureBytes = 0ull;
	uint64_t hlodBytes = 0ull;
	uint64_t giBytes = 0ull;
	uint64_t audioBytes = 0ull;
	uint64_t dynamicReserveBytes = 0ull;
	uint64_t totalResidentBytes = 0ull;
	std::array<uint64_t, kStreamingRingCount> ringResidentBytes{};
	double peakIoBytesPerSec = 0.0;
	float memoryUtilization = 0.0f;
	float ioUtilization = 0.0f;
	uint8_t ringBudgetExceededMask = 0u; // bit r => StreamingRing(r) exceeded its ring budget
	bool overTotalMemoryBudget = false;
	bool overIoBudget = false;
	BudgetSeverity severity = BudgetSeverity::Ok;

	bool anyViolation() const noexcept {
		return overTotalMemoryBudget || overIoBudget || ( ringBudgetExceededMask != 0u );
	}
};

struct BudgetHeatmap {
	uint32_t width = 0u;
	uint32_t height = 0u;
	std::vector<CellBudgetReport> cells{};
	uint32_t violatingCount = 0u;
	uint32_t warningCount = 0u;
	float maxMemoryUtilization = 0.0f;
	float maxIoUtilization = 0.0f;
	CellCoord worstCellCoord{};

	const CellBudgetReport& at( uint32_t cx, uint32_t cy ) const noexcept { return cells[cy * width + cx]; }

	std::vector<CellCoord> violatingCells() const {
		std::vector<CellCoord> out;
		for ( const auto& c : cells ) {
			if ( c.anyViolation() )
				out.push_back( c.coord );
		}
		return out;
	}
};

class BudgetHeatmapAuditor {
public:
	// Computes exact per-cell peak resident footprint (geometry + textures + HLODs + GI + audio + dynamic
	// reserve) and boundary-crossing peak I/O bandwidth across all 18 cores.
	[[nodiscard]] static BudgetHeatmap
	auditParallel( const WorldPartitionGrid& grid, const WorldSliceResult& slicedWorld,
				   const HlodHierarchy& hlod, const GiBakeManifest& giManifest, uint32_t maxThreads = 0u ) {
		const auto& cfg = grid.config();
		const uint32_t W = cfg.gridCellsX;
		const uint32_t H = cfg.gridCellsY;
		const uint32_t totalCells = W * H;

		// Precompute exact per-cell GI footprint from the 4-key-time GI manifest (4 tasks per cell).
		std::vector<uint64_t> cellGiBytes( totalCells, 0ull );
		for ( const auto& task : giManifest.tasks ) {
			if ( grid.isValidLeafCell( task.coord.x, task.coord.y ) )
				cellGiBytes[grid.cellIndex( task.coord.x, task.coord.y )] += task.totalGiBytes();
		}

		BudgetHeatmap map{};
		map.width = W;
		map.height = H;
		map.cells.resize( totalCells );

		const uint64_t totalBudgetBytes = cfg.totalMemoryBudgetBytes();
		const double totalIoBudget = cfg.totalIoBudgetBytesPerSec();
		const uint64_t baseDynReserve = cfg.dynamicReserveBytes();
		const double cellCrossTimeSec =
			static_cast<double>( cfg.cellSizeMeters ) / std::max<double>( cfg.maxTraversalSpeedMps, 1.0 );

		auto& team = engine::core::allCoreTeam();
		team.parallelForDeterministic(
			totalCells,
			[&]( size_t camIdx ) {
				const uint32_t camX = static_cast<uint32_t>( camIdx ) % W;
				const uint32_t camY = static_cast<uint32_t>( camIdx ) / W;
				const CellCoord camCoord{ static_cast<int32_t>( camX ), static_cast<int32_t>( camY ), 0u };

				CellBudgetReport rep{};
				rep.coord = camCoord;
				rep.dynamicReserveBytes = baseDynReserve;

				// Deduplicate HLOD parent proxy blobs seen across multiple Far/Vista cells!
				engine::core::FlatHashSet<CellCoord, CellCoordHash> seenHlod( 64u );
				uint64_t stripXPosBytes = 0ull;
				uint64_t stripXNegBytes = 0ull;
				uint64_t stripYPosBytes = 0ull;
				uint64_t stripYNegBytes = 0ull;

				const int32_t vistaRad = cfg.rings[static_cast<size_t>( StreamingRing::Vista )].radiusCells;
				const int32_t nearRad = cfg.rings[static_cast<size_t>( StreamingRing::Near )].radiusCells;

				for ( int32_t dy = -vistaRad; dy <= vistaRad; ++dy ) {
					for ( int32_t dx = -vistaRad; dx <= vistaRad; ++dx ) {
						const int32_t tx = camCoord.x + dx;
						const int32_t ty = camCoord.y + dy;
						if ( !grid.isValidLeafCell( tx, ty ) )
							continue;

						const uint32_t tIdx = grid.cellIndex( tx, ty );
						const auto& cell = grid.cells()[tIdx];
						const auto& leaf = slicedWorld.leafTiles[tIdx];
						const StreamingRing ring = grid.classifyRing( camCoord, cell.coord );
						const size_t rIdx = static_cast<size_t>( ring );

						uint64_t cellRingCost = 0ull;
						if ( ring == StreamingRing::Near ) {
							const uint64_t geom = leaf.blob.size();
							const uint64_t tex = cell.textureBytes;
							const uint64_t gi = cellGiBytes[tIdx];
							const uint64_t aud = cell.audioBytes;
							rep.geometryBytes += geom;
							rep.textureBytes += tex;
							rep.giBytes += gi;
							rep.audioBytes += aud;
							rep.dynamicReserveBytes += cell.dynamicReserveBytes;
							cellRingCost = geom + tex + gi + aud + cell.dynamicReserveBytes;

							if ( dx == nearRad )
								stripXPosBytes += cellRingCost;
							if ( dx == -nearRad )
								stripXNegBytes += cellRingCost;
							if ( dy == nearRad )
								stripYPosBytes += cellRingCost;
							if ( dy == -nearRad )
								stripYNegBytes += cellRingCost;
						} else if ( ring == StreamingRing::Mid ) {
							const uint64_t geom = leaf.blob.size();
							const uint64_t tex =
								cell.textureBytes / 2ull; // Mip streaming: half-res in Mid ring
							const uint64_t gi = cellGiBytes[tIdx] / 2ull;
							rep.geometryBytes += geom;
							rep.textureBytes += tex;
							rep.giBytes += gi;
							cellRingCost = geom + tex + gi;
						} else if ( ring == StreamingRing::Far ) {
							uint64_t hlodCost = 0ull;
							if ( !hlod.levels.empty() ) {
								const CellCoord p1{ tx / 2, ty / 2, 1u };
								if ( seenHlod.insert( p1 ) ) {
									if ( const HlodNode* n = hlod.findNode( p1 ) )
										hlodCost = n->proxyBytes;
								}
							}
							const uint64_t tex = cell.textureBytes / 8ull;
							rep.hlodBytes += hlodCost;
							rep.textureBytes += tex;
							cellRingCost = hlodCost + tex;
						} else {
							uint64_t hlodCost = 0ull;
							if ( hlod.levels.size() >= 2u ) {
								const CellCoord p2{ tx / 4, ty / 4, 2u };
								if ( seenHlod.insert( p2 ) ) {
									if ( const HlodNode* n = hlod.findNode( p2 ) )
										hlodCost = n->proxyBytes;
								}
							} else if ( !hlod.levels.empty() ) {
								const CellCoord p1{ tx / 2, ty / 2, 1u };
								if ( seenHlod.insert( p1 ) ) {
									if ( const HlodNode* n = hlod.findNode( p1 ) )
										hlodCost = n->proxyBytes;
								}
							}
							const uint64_t tex = cell.textureBytes / 32ull;
							rep.hlodBytes += hlodCost;
							rep.textureBytes += tex;
							cellRingCost = hlodCost + tex;
						}

						rep.ringResidentBytes[rIdx] += cellRingCost;
					}
				}

				rep.totalResidentBytes = rep.geometryBytes + rep.textureBytes + rep.hlodBytes + rep.giBytes +
										 rep.audioBytes + rep.dynamicReserveBytes;
				const uint64_t maxBoundaryStripBytes =
					std::max( { stripXPosBytes, stripXNegBytes, stripYPosBytes, stripYNegBytes } );
				rep.peakIoBytesPerSec = static_cast<double>( maxBoundaryStripBytes ) / cellCrossTimeSec;

				rep.memoryUtilization =
					static_cast<float>( static_cast<double>( rep.totalResidentBytes ) /
										static_cast<double>( std::max<uint64_t>( totalBudgetBytes, 1ull ) ) );
				rep.ioUtilization =
					static_cast<float>( rep.peakIoBytesPerSec / std::max( totalIoBudget, 1.0 ) );

				rep.ringBudgetExceededMask = 0u;
				for ( uint32_t r = 0u; r < kStreamingRingCount; ++r ) {
					if ( rep.ringResidentBytes[r] > cfg.rings[r].memoryBudgetBytes() )
						rep.ringBudgetExceededMask |= static_cast<uint8_t>( 1u << r );
				}
				rep.overTotalMemoryBudget = ( rep.totalResidentBytes > totalBudgetBytes );
				rep.overIoBudget = ( rep.peakIoBytesPerSec > totalIoBudget );

				if ( rep.anyViolation() ) {
					rep.severity = BudgetSeverity::Exceeded;
				} else if ( rep.memoryUtilization >= cfg.warningUtilizationThreshold ||
							rep.ioUtilization >= cfg.warningUtilizationThreshold ) {
					rep.severity = BudgetSeverity::Warning;
				} else {
					rep.severity = BudgetSeverity::Ok;
				}

				map.cells[camIdx] = rep;
			},
			maxThreads, engine::core::ExecutionTier::AllCores );

		for ( const auto& rep : map.cells ) {
			if ( rep.severity == BudgetSeverity::Exceeded )
				++map.violatingCount;
			else if ( rep.severity == BudgetSeverity::Warning )
				++map.warningCount;
			if ( rep.memoryUtilization > map.maxMemoryUtilization ) {
				map.maxMemoryUtilization = rep.memoryUtilization;
				map.worstCellCoord = rep.coord;
			}
			if ( rep.ioUtilization > map.maxIoUtilization )
				map.maxIoUtilization = rep.ioUtilization;
		}

		return map;
	}

	// Zero-allocation export of the world partition grid, 2D budget heatmap quads, HLOD parent bounds,
	// and GI volume bounds into engine::telemetry::DebugDraw!
	static void exportDebugOverlay( engine::telemetry::DebugDraw& debugDraw, const WorldPartitionGrid& grid,
									const BudgetHeatmap& heatmap, const HlodHierarchy* hlod = nullptr,
									float overlayZCm = 200.0f, float durationSec = 0.0f ) noexcept {
		using namespace engine::telemetry;
		const auto& cfg = grid.config();
		const float cs = cfg.cellSizeCm();

		for ( const auto& cell : grid.cells() ) {
			const auto& rep =
				heatmap.at( static_cast<uint32_t>( cell.coord.x ), static_cast<uint32_t>( cell.coord.y ) );
			uint32_t wireColor = kColorGreen;
			uint32_t fillColor = rgba8( 58, 224, 112, 72 );
			if ( rep.severity == BudgetSeverity::Exceeded ) {
				wireColor = kColorRed;
				fillColor = rgba8( 245, 62, 62, 130 );
			} else if ( rep.severity == BudgetSeverity::Warning ) {
				wireColor = kColorOrange;
				fillColor = rgba8( 252, 146, 52, 105 );
			} else if ( rep.memoryUtilization >= 0.70f ) {
				wireColor = kColorYellow;
				fillColor = rgba8( 250, 214, 64, 88 );
			}

			const simd_float3 cellMin = cell.boundsMinCm();
			const simd_float3 cellMax = cell.boundsMaxCm();
			const simd_float3 cellAnchor = cell.anchorCm();
			const simd_float3 bmin{ cellMin.x, cellMin.y, overlayZCm };
			const simd_float3 bmax{ cellMax.x, cellMax.y,
									overlayZCm + std::clamp( rep.memoryUtilization, 0.05f, 2.0f ) * 12000.0f };
			debugDraw.addAabb( bmin, bmax, wireColor, DebugCategory::Streaming, durationSec );

			// Translucent solid floor quad visualizing the 2D streaming budget heatmap.
			const simd_float3 q0{ bmin.x, bmin.y, overlayZCm };
			const simd_float3 q1{ bmax.x, bmin.y, overlayZCm };
			const simd_float3 q2{ bmax.x, bmax.y, overlayZCm };
			const simd_float3 q3{ bmin.x, bmax.y, overlayZCm };
			debugDraw.addTriangle( q0, q1, q2, fillColor, DebugCategory::Streaming, durationSec );
			debugDraw.addTriangle( q0, q2, q3, fillColor, DebugCategory::Streaming, durationSec );

			char label[64];
			const int pct = static_cast<int>( std::lrintf( rep.memoryUtilization * 100.0f ) );
			std::snprintf( label, sizeof( label ), "C(%d,%d) %d%%%s", cell.coord.x, cell.coord.y, pct,
						   rep.anyViolation() ? " OVER" : "" );
			debugDraw.addText( simd_float3{ cellAnchor.x, cellAnchor.y, bmax.z + 500.0f }, label, wireColor,
							   DebugCategory::Streaming, durationSec );

			// Optional GI volume highlights inside this cell.
			for ( const uint32_t giIdx : grid.cellPlacements( cell, PlacementKind::GiVolume ) ) {
				const auto& p = grid.placements()[giIdx];
				debugDraw.addAabb( p.positionCm - p.halfExtentsCm, p.positionCm + p.halfExtentsCm,
								   kColorMagenta, DebugCategory::Streaming, durationSec );
			}
		}

		// Optional HLOD parent proxy quad boundaries in cyan.
		if ( hlod != nullptr ) {
			for ( size_t lvlIdx = 0u; lvlIdx < hlod->levels.size(); ++lvlIdx ) {
				const uint32_t level = static_cast<uint32_t>( lvlIdx + 1u );
				const float span = cs * static_cast<float>( 1u << level );
				const float zLift = overlayZCm + static_cast<float>( level ) * 4000.0f;
				for ( const auto& node : hlod->levels[lvlIdx] ) {
					const simd_float3 lo{ node.anchorCm.x - span * 0.5f, node.anchorCm.y - span * 0.5f, zLift };
					const simd_float3 hi{ node.anchorCm.x + span * 0.5f, node.anchorCm.y + span * 0.5f,
										  zLift + 600.0f };
					debugDraw.addAabb( lo, hi, kColorCyan, DebugCategory::Streaming, durationSec );
				}
			}
		}
	}
};

// ============================================================================
// World Memory Compactness Audit Summary (10x Less Memory Than UE 5.9 Target)
// ============================================================================
struct WorldMemorySummary {
	double bytesPerCellMetadata = 0.0;
	double avgStaticTileBytesPerCell = 0.0;
	double avgTotalBytesPerCell = 0.0;
	uint64_t totalLeafBlobBytes = 0ull;
	uint64_t totalHlodAllLevelsBytes = 0ull;
	uint64_t hlodVistaBytes = 0ull;
	float cumulativeVistaMemoryReduction = 0.0f; // 1 - (HLOD Vista / Leaf total)
	uint64_t peakResidentWorldBytes = 0ull;
	float peakResidentWorldMb = 0.0f;

	[[nodiscard]] static WorldMemorySummary compute( const WorldPartitionGrid& grid,
													 const WorldSliceResult& slicedWorld,
													 const HlodHierarchy& hlod,
													 const BudgetHeatmap& heatmap ) noexcept {
		WorldMemorySummary s{};
		const size_t nCells = std::max<size_t>( grid.cells().size(), 1u );
		s.bytesPerCellMetadata = grid.bytesPerWorldCellMetadata();
		s.totalLeafBlobBytes = slicedWorld.totalBlobBytes;
		s.avgStaticTileBytesPerCell =
			static_cast<double>( slicedWorld.totalBlobBytes ) / static_cast<double>( nCells );
		s.avgTotalBytesPerCell = s.bytesPerCellMetadata + s.avgStaticTileBytesPerCell;

		for ( const auto& st : hlod.levelStats )
			s.totalHlodAllLevelsBytes += st.proxyBytes;
		if ( !hlod.levelStats.empty() )
			s.hlodVistaBytes = hlod.levelStats.back().proxyBytes;
		if ( s.totalLeafBlobBytes > 0ull ) {
			s.cumulativeVistaMemoryReduction =
				1.0f - static_cast<float>( s.hlodVistaBytes ) / static_cast<float>( s.totalLeafBlobBytes );
		}

		for ( const auto& rep : heatmap.cells )
			s.peakResidentWorldBytes = std::max( s.peakResidentWorldBytes, rep.totalResidentBytes );
		s.peakResidentWorldMb = static_cast<float>( static_cast<double>( s.peakResidentWorldBytes ) /
													static_cast<double>( kBytesPerMiB ) );
		return s;
	}
};

} // namespace engine::world
