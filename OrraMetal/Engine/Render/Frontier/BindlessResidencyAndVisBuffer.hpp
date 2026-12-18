#pragma once

#include "Engine/Core/Config.hpp"
#include "Engine/Render/Frontier/BindlessResidencyAndVisBuffer.h"
#include "Engine/Render/Graph/RenderGraph.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <iterator>
#include <limits>
#include <memory>
#include <os/lock.h>
#include <simd/simd.h>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#ifdef __OBJC__
#import <Availability.h>
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#endif

namespace engine::render::frontier {

// ============================================================================
// Mirrored Strict JSON Configuration Schema
//   Engine/Config/Render/Frontier/bindless_residency_and_vis_buffer_config.json
// ============================================================================

inline constexpr uint32_t computeMaxHiZMipLevels( uint32_t w, uint32_t h ) noexcept {
	const uint32_t d = ( w > h ) ? w : h;
	if ( d <= 1u ) {
		return 1u;
	}
	uint32_t mips = 1u;
	uint32_t cur = d;
	while ( cur > 1u && mips < kVisMaxHiZMipLevels ) {
		cur >>= 1u;
		++mips;
	}
	return mips;
}

inline constexpr size_t computeHiZPyramidBytes( uint32_t w, uint32_t h, uint32_t mipCount ) noexcept {
	if ( w == 0u || h == 0u || mipCount == 0u ) {
		return 0u;
	}
	size_t bytes = 0u;
	uint32_t mw = w;
	uint32_t mh = h;
	const uint32_t effMips = ( mipCount < computeMaxHiZMipLevels( w, h ) ) ? mipCount : computeMaxHiZMipLevels( w, h );
	for ( uint32_t m = 0u; m < effMips; ++m ) {
		bytes += static_cast<size_t>( mw ) * static_cast<size_t>( mh ) * sizeof( float );
		mw = ( mw > 1u ) ? ( mw >> 1u ) : 1u;
		mh = ( mh > 1u ) ? ( mh >> 1u ) : 1u;
	}
	return bytes;
}

struct BindlessResidencyAndVisBufferConfig {
	bool enabled = true;

	// Unified global bindless descriptor table caps (zero hard-coded policy limits)
	uint32_t maxBindlessBuffers = 8192u;
	uint32_t maxBindlessTextures = 4096u;
	uint32_t maxBindlessSamplers = 2048u;
	uint32_t maxBindlessTlas = 2048u;
	uint32_t residencySetInitialCapacity = 2048u;

	// Geometry / cluster / material budgets
	uint32_t maxMeshlets = 65536u;
	uint32_t maxClusters = 65536u;
	uint32_t maxVertices = 262144u;
	uint32_t maxLocalIndices = 786432u;
	uint32_t maxMaterials = 256u;

	// VisBuffer resolution & Hi-Z pyramid
	uint32_t visbufferWidth = 2560u;
	uint32_t visbufferHeight = 1440u;
	bool enableCheckerboardHalfWidth = true;
	uint32_t hizWidth = 640u;
	uint32_t hizHeight = 360u;
	uint32_t hizMipLevels = 10u;
	float hizDepthBias = 0.0001f;

	// Hybrid SW-vs-HW routing & TBDR material-tile classification
	float swRasterMaxTriAreaPx2 = 4.0f;
	float subpixelCullThresholdPx = 0.5f;
	uint32_t tileSizePx = 16u;
	uint32_t maxTileBins = 65536u;

	// Feature switches
	bool enableTwoPassHiZ = true;
	bool enableConeCull = true;
	bool enableSwRaster = true;
	bool enableHwMeshShader = true;
	bool enableResidencySets = true;

	[[nodiscard]] constexpr uint32_t totalBindlessSlots() const noexcept {
		return maxBindlessBuffers + maxBindlessTextures + maxBindlessSamplers + maxBindlessTlas;
	}

	[[nodiscard]] constexpr uint32_t internalVisWidth() const noexcept {
		if ( !enabled ) {
			return 0u;
		}
		return enableCheckerboardHalfWidth ? ( ( visbufferWidth + 1u ) / 2u ) : visbufferWidth;
	}

	[[nodiscard]] constexpr uint32_t internalVisHeight() const noexcept {
		return enabled ? visbufferHeight : 0u;
	}

	[[nodiscard]] constexpr uint32_t effectiveHiZMipCount() const noexcept {
		const uint32_t maxMips = computeMaxHiZMipLevels( hizWidth, hizHeight );
		return ( hizMipLevels < maxMips ) ? hizMipLevels : maxMips;
	}

	[[nodiscard]] constexpr uint32_t effectiveTilesX() const noexcept {
		const uint32_t ts = ( tileSizePx > 0u ) ? tileSizePx : 16u;
		return ( internalVisWidth() + ts - 1u ) / ts;
	}

	[[nodiscard]] constexpr uint32_t effectiveTilesY() const noexcept {
		const uint32_t ts = ( tileSizePx > 0u ) ? tileSizePx : 16u;
		return ( internalVisHeight() + ts - 1u ) / ts;
	}

	// Dynamically guarantee full-screen tile bin capacity (at least 4 material layers/tile across
	// every screen tile, capped at the 16M ABI ceiling) so 4K 8x8 (129,600 tiles) NEVER drops
	// >50% of the screen to black when cfg.maxTileBins defaults to 65,536.
	[[nodiscard]] constexpr uint32_t effectiveMaxTileBins() const noexcept {
		if ( !enabled ) {
			return 0u;
		}
		constexpr uint64_t kDefaultMatsPerTile = 4ull;
		constexpr uint64_t kMaxBinsCeiling = 16777216ull;
		const uint64_t screenMinBins = static_cast<uint64_t>( effectiveTilesX() ) *
									   static_cast<uint64_t>( effectiveTilesY() ) * kDefaultMatsPerTile;
		const uint64_t required = ( static_cast<uint64_t>( maxTileBins ) > screenMinBins )
									  ? static_cast<uint64_t>( maxTileBins )
									  : screenMinBins;
		return static_cast<uint32_t>( ( required < kMaxBinsCeiling ) ? required : kMaxBinsCeiling );
	}

	// Exact GPU VRAM footprint of the bindless table + 64-bit VisBuffer + Hi-Z + queues + tile bins.
	// Returns strictly 0 bytes when disabled!
	[[nodiscard]] constexpr size_t estimatePipelineVramBytes() const noexcept {
		if ( !enabled ) {
			return 0u;
		}
		const size_t visBufBytes =
			static_cast<size_t>( internalVisWidth() ) * static_cast<size_t>( internalVisHeight() ) *
			sizeof( uint64_t );
		const size_t hizBytes = computeHiZPyramidBytes( hizWidth, hizHeight, effectiveHiZMipCount() );
		const size_t routeQueuesBytes = 3u * static_cast<size_t>( maxMeshlets ) * sizeof( uint32_t );
		const size_t tileBinsBytes =
			static_cast<size_t>( effectiveMaxTileBins() ) * sizeof( MaterialTileBinGpu );
		const size_t bindlessTableBytes =
			static_cast<size_t>( totalBindlessSlots() ) * sizeof( BindlessResourceEntryGpu );
		const size_t ctrlBytes = sizeof( VisBufferDrawRouteCounters ) + sizeof( VisBufferOverflowCounters ) +
								 sizeof( VisActiveRangeGpu ) + sizeof( VisQueueCursorsGpu ) +
								 5u * sizeof( VisBufferDispatchArgsGpu ) + 2u * sizeof( uint32_t );
		return visBufBytes + hizBytes + routeQueuesBytes + tileBinsBytes + bindlessTableBytes + ctrlBytes;
	}

	[[nodiscard]] static engine::core::ConfigResult<BindlessResidencyAndVisBufferConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );

		BindlessResidencyAndVisBufferConfig cfg{};
		cfg.enabled = r.requireBool( "enabled" );

		// Upper bounds reflect genuine ABI bitfield / hardware ceilings (24-bit bindless index,
		// 20-bit VisBuffer cluster ID, 16-mip texture pyramid) so upward overrides never hit policy walls!
		cfg.maxBindlessBuffers = r.requireUint( "max_bindless_buffers", 1u, 4194304u );
		cfg.maxBindlessTextures = r.requireUint( "max_bindless_textures", 1u, 4194304u );
		cfg.maxBindlessSamplers = r.requireUint( "max_bindless_samplers", 1u, 1048576u );
		cfg.maxBindlessTlas = r.requireUint( "max_bindless_tlas", 1u, 1048576u );
		cfg.residencySetInitialCapacity = r.requireUint( "residency_set_initial_capacity", 1u, 4194304u );

		// 20-bit VisBuffer clusterId ABI holds indices 0..1,048,575 (exact max count 1,048,576).
		cfg.maxMeshlets = r.requireUint( "max_meshlets", 1u, kVisClusterIdMask + 1u );
		cfg.maxClusters = r.requireUint( "max_clusters", 1u, kVisClusterIdMask + 1u );
		cfg.maxVertices = r.requireUint( "max_vertices", 3u, 67108864u );
		cfg.maxLocalIndices = r.requireUint( "max_local_indices", 3u, 201326592u );
		cfg.maxMaterials = r.requireUint( "max_materials", 1u, 65536u );

		cfg.visbufferWidth = r.requireUint( "visbuffer_width", 8u, 16384u );
		cfg.visbufferHeight = r.requireUint( "visbuffer_height", 8u, 16384u );
		cfg.enableCheckerboardHalfWidth = r.requireBool( "enable_checkerboard_half_width" );
		cfg.hizWidth = r.requireUint( "hiz_width", 1u, 8192u );
		cfg.hizHeight = r.requireUint( "hiz_height", 1u, 8192u );
		cfg.hizMipLevels = r.requireUint( "hiz_mip_levels", 1u, kVisMaxHiZMipLevels );
		cfg.hizDepthBias = r.requireFloat( "hiz_depth_bias", 0.0f, 0.1f );

		cfg.swRasterMaxTriAreaPx2 = r.requireFloat( "sw_raster_max_tri_area_px2", 0.0f, 1000000.0f );
		cfg.subpixelCullThresholdPx = r.requireFloat( "subpixel_cull_threshold_px", 0.0f, 64.0f );
		cfg.tileSizePx = r.requirePowerOfTwoUint( "tile_size_px", 8u, 16u );
		cfg.maxTileBins = r.requireUint( "max_tile_bins", 1u, 16777216u );

		cfg.enableTwoPassHiZ = r.requireBool( "enable_two_pass_hiz" );
		cfg.enableConeCull = r.requireBool( "enable_cone_cull" );
		cfg.enableSwRaster = r.requireBool( "enable_sw_raster" );
		cfg.enableHwMeshShader = r.requireBool( "enable_hw_mesh_shader" );
		cfg.enableResidencySets = r.requireBool( "enable_residency_sets" );

		if ( r.ok() ) {
			const uint64_t sumSlots = static_cast<uint64_t>( cfg.maxBindlessBuffers ) +
									  static_cast<uint64_t>( cfg.maxBindlessTextures ) +
									  static_cast<uint64_t>( cfg.maxBindlessSamplers ) +
									  static_cast<uint64_t>( cfg.maxBindlessTlas );
			if ( sumSlots > static_cast<uint64_t>( kBindlessIndexMask ) ) {
				r.fail( engine::core::ConfigErrorCode::RangeViolation, "max_bindless_buffers",
						"total bindless slots exceed 24-bit BindlessHandle index ABI" );
			}
			if ( !cfg.enableSwRaster && !cfg.enableHwMeshShader ) {
				r.fail( engine::core::ConfigErrorCode::RangeViolation, "enable_sw_raster",
						"at least one rasterization path (SW or HW mesh shader) must be enabled" );
			}
		}

		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<BindlessResidencyAndVisBufferConfig>( std::move( st ).error() );
		}
		return engine::core::configOk<BindlessResidencyAndVisBufferConfig>( cfg );
	}

	[[nodiscard]] static engine::core::ConfigResult<const BindlessResidencyAndVisBufferConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<BindlessResidencyAndVisBufferConfig>(
			"Render/Frontier/BindlessResidencyAndVisBuffer" );
	}
};

// ============================================================================
// BindlessResidencyManager:
//   - Lock-Free, ABA-Safe Generation-Stamped Bindless Handle Allocator
//   - Zero Steady-State CPU Heap Allocations
//   - Native macOS 15+ Metal 3.2 MTLResidencySet attached to MTLCommandQueue
//     with dirty-batch commit (zero per-draw useResource: overhead!)
//   - Graceful compact useResources: fallback on pre-macOS 15 runtimes
// ============================================================================

class BindlessResidencyManager {
	static constexpr uint32_t kFreeListEnd = 0xFFFFFFFFu;
	static constexpr uint32_t kPartitionCount = 4u;

	struct Partition {
		uint32_t baseIndex = 0u;
		uint32_t capacity = 0u;
		std::atomic<uint64_t> freeHead{ static_cast<uint64_t>( kFreeListEnd ) };
		std::atomic<uint32_t> activeCount{ 0u };
	};

	static constexpr uint64_t packFreeHead( uint32_t tag, uint32_t idx ) noexcept {
		return ( static_cast<uint64_t>( tag ) << 32u ) | static_cast<uint64_t>( idx );
	}
	static constexpr uint32_t unpackFreeIdx( uint64_t packed ) noexcept {
		return static_cast<uint32_t>( packed & 0xFFFFFFFFull );
	}
	static constexpr uint32_t unpackFreeTag( uint64_t packed ) noexcept {
		return static_cast<uint32_t>( packed >> 32u );
	}

	static constexpr uint32_t kindToPartitionIndex( uint8_t kind ) noexcept {
		switch ( kind ) {
			case kBindlessKindBuffer:
				return 0u;
			case kBindlessKindTexture2D:
			case kBindlessKindTexture3D:
				return 1u;
			case kBindlessKindSampler:
				return 2u;
			case kBindlessKindTlas:
				return 3u;
			default:
				return kPartitionCount;
		}
	}

	BindlessResidencyAndVisBufferConfig cfg_{};
	bool initialized_ = false;
	uint32_t totalCapacity_ = 0u;
	std::array<Partition, kPartitionCount> partitions_{};

	// Pre-allocated flat tables (allocated ONCE in initialize(), 0 steady-state heap allocs!).
	// Note: 24-bit generations wrap after 2^24 - 1 = 16,777,215 reuses of a single slot
	// (~77.7 hours at 1 reuse per frame at 60 fps).
	std::vector<BindlessResourceEntryGpu> entries_{};
	std::unique_ptr<std::atomic<uint32_t>[]> generations_{};
	std::unique_ptr<std::atomic<uint32_t>[]> nextFree_{};

	// Zero-allocation unfair lock synchronizing dirty descriptor table queue,
	// pending residency add/remove queues, and ARC slotMetalResources_ mutations/drains.
	struct ScopedUnfairLock {
		os_unfair_lock* lock_ = nullptr;
		explicit ScopedUnfairLock( os_unfair_lock& lock ) noexcept : lock_( &lock ) {
			os_unfair_lock_lock( lock_ );
		}
		~ScopedUnfairLock() noexcept {
			if ( lock_ != nullptr ) {
				os_unfair_lock_unlock( lock_ );
			}
		}
		ScopedUnfairLock( const ScopedUnfairLock& ) = delete;
		ScopedUnfairLock& operator=( const ScopedUnfairLock& ) = delete;
	};
	mutable os_unfair_lock residencyLock_ = OS_UNFAIR_LOCK_INIT;

	// Synchronized dirty entry queue for GPU descriptor table sync (protected by residencyLock_).
	std::vector<uint32_t> dirtyTableSlots_{};
	uint32_t dirtyTableCount_ = 0u;
	bool dirtyTableOverflow_ = false;

#ifdef __OBJC__
	id<MTLDevice> device_ = nil;
	id<MTLBuffer> gpuResourceTableBuf_ = nil;
	// Stored as `id` so member declaration never triggers macOS 15 availability warnings on older targets.
	id residencySetObj_ = nil;
	bool usesNativeResidencySet_ = false;
	bool attachedToQueue_ = false;
	uint64_t residencyCommitCount_ = 0u;
	uint32_t residencySetAllocationCount_ = 0u;

	std::vector<id> slotMetalResources_{};
	std::vector<uint32_t> pendingAddSlots_{};
	uint32_t pendingAddCount_ = 0u;
	std::vector<id> pendingRemoveObjs_{};
	uint32_t pendingRemoveCount_ = 0u;
	bool needsFullResync_ = false;
	std::vector<id> drainAddObjs_{};
	std::vector<id> drainRemoveObjs_{};
	std::vector<__unsafe_unretained id<MTLResource>> fallbackScratch_{};
#endif

	void recordDirtySlotLocked( uint32_t slotIdx ) noexcept {
		if ( dirtyTableSlots_.empty() || dirtyTableOverflow_ ) {
			return;
		}
		if ( dirtyTableCount_ < static_cast<uint32_t>( dirtyTableSlots_.size() ) ) {
			dirtyTableSlots_[dirtyTableCount_++] = slotIdx;
		} else {
			dirtyTableOverflow_ = true;
		}
	}

	void markTableSlotDirty( uint32_t slotIdx ) noexcept {
		ScopedUnfairLock guard( residencyLock_ );
		recordDirtySlotLocked( slotIdx );
	}

	BindlessHandle allocateFromPartition( uint32_t pIdx, uint64_t gpuAddrOrId, uint64_t sizeBytes,
										  uint8_t kind, uint32_t formatOrStride, uint8_t flags ) noexcept {
		if ( !initialized_ || !cfg_.enabled || pIdx >= kPartitionCount ) {
			return bindlessNullHandle();
		}
		Partition& part = partitions_[pIdx];
		uint64_t curHead = part.freeHead.load( std::memory_order_acquire );
		uint32_t slotIdx = kFreeListEnd;
		for ( ;; ) {
			slotIdx = unpackFreeIdx( curHead );
			if ( slotIdx == kFreeListEnd ) {
				return bindlessNullHandle();
			}
			const uint32_t next = nextFree_[slotIdx].load( std::memory_order_acquire );
			const uint32_t nextTag = unpackFreeTag( curHead ) + 1u;
			const uint64_t desired = packFreeHead( nextTag, next );
			if ( part.freeHead.compare_exchange_weak( curHead, desired, std::memory_order_acq_rel,
													  std::memory_order_acquire ) ) {
				break;
			}
		}

		const uint32_t gen = generations_[slotIdx].load( std::memory_order_acquire );
		{
			ScopedUnfairLock guard( residencyLock_ );
			BindlessResourceEntryGpu& entry = entries_[slotIdx];
			entry.gpuAddressOrTexId = gpuAddrOrId;
			entry.sizeBytes = sizeBytes;
			entry.kind = static_cast<uint32_t>( kind );
			entry.generation = gen;
			entry.formatOrStride = formatOrStride;
			entry.flags = static_cast<uint32_t>( flags );
			recordDirtySlotLocked( slotIdx );
		}

		part.activeCount.fetch_add( 1u, std::memory_order_relaxed );
		return bindlessPackHandle( slotIdx, gen, kind, flags );
	}

	void initPartition( uint32_t pIdx, uint32_t base, uint32_t cap ) noexcept {
		Partition& part = partitions_[pIdx];
		part.baseIndex = base;
		part.capacity = cap;
		part.activeCount.store( 0u, std::memory_order_relaxed );
		if ( cap == 0u ) {
			part.freeHead.store( packFreeHead( 0u, kFreeListEnd ), std::memory_order_release );
			return;
		}
		for ( uint32_t i = 0u; i + 1u < cap; ++i ) {
			nextFree_[base + i].store( base + i + 1u, std::memory_order_relaxed );
		}
		nextFree_[base + cap - 1u].store( kFreeListEnd, std::memory_order_relaxed );
		part.freeHead.store( packFreeHead( 1u, base ), std::memory_order_release );
	}

public:
	BindlessResidencyManager() = default;
	BindlessResidencyManager( const BindlessResidencyManager& ) = delete;
	BindlessResidencyManager& operator=( const BindlessResidencyManager& ) = delete;

	void initialize( const BindlessResidencyAndVisBufferConfig& cfg ) {
		ScopedUnfairLock guard( residencyLock_ );
		cfg_ = cfg;
		initialized_ = false;
		totalCapacity_ = 0u;
		entries_.clear();
		dirtyTableSlots_.clear();
		dirtyTableCount_ = 0u;
		dirtyTableOverflow_ = false;
		generations_.reset();
		nextFree_.reset();

		if ( !cfg.enabled ) {
			for ( uint32_t p = 0u; p < kPartitionCount; ++p ) {
				partitions_[p].baseIndex = 0u;
				partitions_[p].capacity = 0u;
				partitions_[p].activeCount.store( 0u, std::memory_order_relaxed );
				partitions_[p].freeHead.store( packFreeHead( 0u, kFreeListEnd ), std::memory_order_relaxed );
			}
			initialized_ = true;
			return;
		}

		totalCapacity_ = cfg.totalBindlessSlots();
		entries_.assign( totalCapacity_, BindlessResourceEntryGpu{} );
		generations_ = std::make_unique<std::atomic<uint32_t>[]>( totalCapacity_ );
		nextFree_ = std::make_unique<std::atomic<uint32_t>[]>( totalCapacity_ );
		dirtyTableSlots_.resize( totalCapacity_, 0u );

		for ( uint32_t i = 0u; i < totalCapacity_; ++i ) {
			// Start every slot at generation 1 so generation 0 is permanently invalid!
			generations_[i].store( 1u, std::memory_order_relaxed );
		}

		uint32_t cursor = 0u;
		initPartition( 0u, cursor, cfg.maxBindlessBuffers );
		cursor += cfg.maxBindlessBuffers;
		initPartition( 1u, cursor, cfg.maxBindlessTextures );
		cursor += cfg.maxBindlessTextures;
		initPartition( 2u, cursor, cfg.maxBindlessSamplers );
		cursor += cfg.maxBindlessSamplers;
		initPartition( 3u, cursor, cfg.maxBindlessTlas );

		initialized_ = true;
	}

	[[nodiscard]] BindlessHandle allocateBuffer( uint64_t gpuAddress, uint64_t sizeBytes,
												 uint32_t stride = 0u,
												 uint8_t flags = kBindlessFlagReadOnly ) noexcept {
		return allocateFromPartition( 0u, gpuAddress, sizeBytes, kBindlessKindBuffer, stride, flags );
	}

	[[nodiscard]] BindlessHandle allocateTexture( uint64_t gpuResourceId, uint64_t sizeBytes,
												  uint32_t format = 0u,
												  uint8_t flags = kBindlessFlagReadOnly,
												  bool is3D = false ) noexcept {
		return allocateFromPartition( 1u, gpuResourceId, sizeBytes,
									  is3D ? kBindlessKindTexture3D : kBindlessKindTexture2D, format, flags );
	}

	[[nodiscard]] BindlessHandle allocateSampler( uint64_t gpuResourceId,
												  uint8_t flags = kBindlessFlagReadOnly ) noexcept {
		return allocateFromPartition( 2u, gpuResourceId, 0u, kBindlessKindSampler, 0u, flags );
	}

	[[nodiscard]] BindlessHandle allocateTlas( uint64_t gpuResourceId, uint64_t sizeBytes,
											   uint8_t flags = kBindlessFlagReadOnly ) noexcept {
		return allocateFromPartition( 3u, gpuResourceId, sizeBytes, kBindlessKindTlas, 0u, flags );
	}

	[[nodiscard]] bool isValid( BindlessHandle handle ) const noexcept {
		if ( !initialized_ || !cfg_.enabled || !bindlessHandleIsValid( handle ) ) {
			return false;
		}
		const uint32_t idx = bindlessHandleIndex( handle );
		if ( idx >= totalCapacity_ ) {
			return false;
		}
		const uint32_t gen = bindlessHandleGeneration( handle );
		if ( generations_[idx].load( std::memory_order_acquire ) != gen ) {
			return false;
		}
		return entries_[idx].kind == static_cast<uint32_t>( bindlessHandleKind( handle ) );
	}

	[[nodiscard]] const BindlessResourceEntryGpu* lookupGpuEntry( BindlessHandle handle ) const noexcept {
		if ( !isValid( handle ) ) {
			return nullptr;
		}
		return &entries_[bindlessHandleIndex( handle )];
	}

private:
	bool claimSlotForRelease( BindlessHandle handle, uint32_t& outPartitionIdx, uint32_t& outSlotIdx ) noexcept {
		if ( !initialized_ || !cfg_.enabled || !bindlessHandleIsValid( handle ) ) {
			return false;
		}
		const uint32_t idx = bindlessHandleIndex( handle );
		const uint8_t kind = bindlessHandleKind( handle );
		const uint32_t pIdx = kindToPartitionIndex( kind );
		if ( idx >= totalCapacity_ || pIdx >= kPartitionCount ) {
			return false;
		}
		Partition& part = partitions_[pIdx];
		// Validate partition ownership and live occupancy BEFORE CAS so releasing an already-free,
		// cross-partition, or post-reinit stale handle can NEVER corrupt the free-list into a cycle!
		if ( idx < part.baseIndex || idx >= part.baseIndex + part.capacity ) {
			return false;
		}
		if ( entries_[idx].kind != static_cast<uint32_t>( kind ) ) {
			return false;
		}

		uint32_t expectedGen = bindlessHandleGeneration( handle );
		const uint32_t nextGen = ( expectedGen >= kBindlessGenMask ) ? 1u : ( expectedGen + 1u );
		if ( !generations_[idx].compare_exchange_strong( expectedGen, nextGen, std::memory_order_acq_rel,
														 std::memory_order_acquire ) ) {
			// Stale or already released handle — ABA safely rejected!
			return false;
		}

		{
			ScopedUnfairLock guard( residencyLock_ );
			BindlessResourceEntryGpu& entry = entries_[idx];
			entry.gpuAddressOrTexId = 0ull;
			entry.sizeBytes = 0ull;
			entry.kind = kBindlessKindInvalid;
			entry.generation = nextGen;
			entry.formatOrStride = 0u;
			entry.flags = kBindlessFlagNone;
			recordDirtySlotLocked( idx );
		}

		part.activeCount.fetch_sub( 1u, std::memory_order_relaxed );
		outPartitionIdx = pIdx;
		outSlotIdx = idx;
		return true;
	}

	void publishSlotToFreeList( uint32_t pIdx, uint32_t idx ) noexcept {
		Partition& part = partitions_[pIdx];
		uint64_t curHead = part.freeHead.load( std::memory_order_acquire );
		for ( ;; ) {
			nextFree_[idx].store( unpackFreeIdx( curHead ), std::memory_order_release );
			const uint32_t nextTag = unpackFreeTag( curHead ) + 1u;
			const uint64_t desired = packFreeHead( nextTag, idx );
			if ( part.freeHead.compare_exchange_weak( curHead, desired, std::memory_order_acq_rel,
													  std::memory_order_acquire ) ) {
				break;
			}
		}
	}

public:
	bool release( BindlessHandle handle ) noexcept {
		uint32_t pIdx = 0u;
		uint32_t idx = 0u;
		if ( !claimSlotForRelease( handle, pIdx, idx ) ) {
			return false;
		}
#ifdef __OBJC__
		[[maybe_unused]] id releasedObj = nil;
		{
			ScopedUnfairLock guard( residencyLock_ );
			if ( idx < slotMetalResources_.size() ) {
				releasedObj = slotMetalResources_[idx];
				slotMetalResources_[idx] = nil;
			}
		}
		releasedObj = nil;
		(void)releasedObj;
#endif
		publishSlotToFreeList( pIdx, idx );
		return true;
	}

	[[nodiscard]] uint32_t activeCount( BindlessResourceKind kind ) const noexcept {
		const uint32_t pIdx = kindToPartitionIndex( static_cast<uint8_t>( kind ) );
		return ( pIdx < kPartitionCount ) ? partitions_[pIdx].activeCount.load( std::memory_order_acquire ) : 0u;
	}

	[[nodiscard]] uint32_t totalActiveCount() const noexcept {
		uint32_t sum = 0u;
		for ( uint32_t p = 0u; p < kPartitionCount; ++p ) {
			sum += partitions_[p].activeCount.load( std::memory_order_acquire );
		}
		return sum;
	}

	[[nodiscard]] uint32_t totalCapacity() const noexcept { return totalCapacity_; }
	[[nodiscard]] size_t gpuTableBytes() const noexcept {
		return cfg_.enabled ? ( static_cast<size_t>( totalCapacity_ ) * sizeof( BindlessResourceEntryGpu ) ) : 0u;
	}
	[[nodiscard]] std::span<const BindlessResourceEntryGpu> entriesView() const noexcept {
		return std::span<const BindlessResourceEntryGpu>( entries_.data(), entries_.size() );
	}

#ifdef __OBJC__
	bool initializeMetal( id<MTLDevice> device, const BindlessResidencyAndVisBufferConfig& cfg ) {
		initialize( cfg );
		device_ = device;
		gpuResourceTableBuf_ = nil;
		residencySetObj_ = nil;
		usesNativeResidencySet_ = false;
		attachedToQueue_ = false;
		residencyCommitCount_ = 0u;
		residencySetAllocationCount_ = 0u;
		slotMetalResources_.clear();
		pendingAddSlots_.clear();
		pendingAddCount_ = 0u;
		pendingRemoveObjs_.clear();
		pendingRemoveCount_ = 0u;
		needsFullResync_ = false;
		drainAddObjs_.clear();
		drainRemoveObjs_.clear();
		fallbackScratch_.clear();

		if ( !cfg.enabled || device == nil ) {
			return true;
		}

		const size_t tableBytes = std::max<size_t>( gpuTableBytes(), sizeof( BindlessResourceEntryGpu ) );
		gpuResourceTableBuf_ =
			[device newBufferWithLength:tableBytes options:MTLResourceStorageModeShared];
		if ( gpuResourceTableBuf_ == nil ) {
			return false;
		}
		gpuResourceTableBuf_.label = @"OrraFrontier.BindlessResourceTable";
		std::memset( gpuResourceTableBuf_.contents, 0, tableBytes );

		slotMetalResources_.assign( totalCapacity_, nil );
		pendingAddSlots_.resize( totalCapacity_, 0u );
		pendingRemoveObjs_.assign( totalCapacity_, nil );
		drainAddObjs_.assign( totalCapacity_, nil );
		drainRemoveObjs_.assign( totalCapacity_, nil );
		fallbackScratch_.reserve( totalCapacity_ );

#if defined( __MAC_15_0 )
		if ( cfg.enableResidencySets ) {
			if ( @available( macOS 15.0, * ) ) {
				MTLResidencySetDescriptor* desc = [MTLResidencySetDescriptor new];
				desc.label = @"OrraFrontier.GlobalBindlessResidencySet";
				desc.initialCapacity = static_cast<NSUInteger>( cfg.residencySetInitialCapacity );
				NSError* err = nil;
				id<MTLResidencySet> rset = [device newResidencySetWithDescriptor:desc error:&err];
				if ( rset != nil ) {
					residencySetObj_ = rset;
					usesNativeResidencySet_ = true;
					[rset addAllocation:gpuResourceTableBuf_];
					[rset commit];
					[rset requestResidency];
					residencyCommitCount_ = 1u;
					residencySetAllocationCount_ = static_cast<uint32_t>( rset.allocationCount );
				}
			}
		}
#endif
		return true;
	}

	void attachToCommandQueue( id<MTLCommandQueue> queue ) noexcept {
		if ( !cfg_.enabled || queue == nil ) {
			return;
		}
#if defined( __MAC_15_0 )
		if ( @available( macOS 15.0, * ) ) {
			if ( usesNativeResidencySet_ && residencySetObj_ != nil ) {
				id<MTLResidencySet> rset = residencySetObj_;
				[queue addResidencySet:rset];
				attachedToQueue_ = true;
			}
		}
#else
		(void)queue;
#endif
	}

	void detachFromCommandQueue( id<MTLCommandQueue> queue ) noexcept {
		if ( queue == nil ) {
			return;
		}
#if defined( __MAC_15_0 )
		if ( @available( macOS 15.0, * ) ) {
			if ( usesNativeResidencySet_ && residencySetObj_ != nil && attachedToQueue_ ) {
				id<MTLResidencySet> rset = residencySetObj_;
				[queue removeResidencySet:rset];
				attachedToQueue_ = false;
			}
		}
#else
		(void)queue;
#endif
	}

	[[nodiscard]] BindlessHandle registerMetalBuffer( id<MTLBuffer> buf, uint32_t stride = 0u,
													  uint8_t flags = kBindlessFlagReadOnly ) noexcept {
		if ( !cfg_.enabled || buf == nil ) {
			return bindlessNullHandle();
		}
		uint64_t gpuAddr = 0ull;
		if ( @available( macOS 13.0, * ) ) {
			gpuAddr = static_cast<uint64_t>( buf.gpuAddress );
		}
		const uint8_t effFlags = static_cast<uint8_t>( flags | kBindlessFlagResident );
		const BindlessHandle h =
			allocateBuffer( gpuAddr, static_cast<uint64_t>( buf.length ), stride, effFlags );
		if ( bindlessHandleIsValid( h ) ) {
			const uint32_t idx = bindlessHandleIndex( h );
			[[maybe_unused]] id prevObj = nil;
			{
				ScopedUnfairLock guard( residencyLock_ );
				if ( idx < slotMetalResources_.size() ) {
					prevObj = slotMetalResources_[idx];
					slotMetalResources_[idx] = buf;
				}
				if ( pendingAddCount_ < static_cast<uint32_t>( pendingAddSlots_.size() ) ) {
					pendingAddSlots_[pendingAddCount_++] = idx;
				} else {
					needsFullResync_ = true;
				}
			}
			prevObj = nil;
			(void)prevObj;
		}
		return h;
	}

	[[nodiscard]] BindlessHandle registerMetalTexture( id<MTLTexture> tex,
													   uint8_t flags = kBindlessFlagReadOnly ) noexcept {
		if ( !cfg_.enabled || tex == nil ) {
			return bindlessNullHandle();
		}
		uint64_t texId = 0ull;
		if ( @available( macOS 13.0, * ) ) {
			const MTLResourceID rid = tex.gpuResourceID;
			std::memcpy( &texId, &rid, sizeof( texId ) );
		}
		const bool is3D = ( tex.textureType == MTLTextureType3D );
		const uint64_t estBytes = static_cast<uint64_t>( tex.allocatedSize );
		const uint8_t effFlags = static_cast<uint8_t>( flags | kBindlessFlagResident );
		const BindlessHandle h = allocateTexture(
			texId, estBytes, static_cast<uint32_t>( tex.pixelFormat ), effFlags, is3D );
		if ( bindlessHandleIsValid( h ) ) {
			const uint32_t idx = bindlessHandleIndex( h );
			[[maybe_unused]] id prevObj = nil;
			{
				ScopedUnfairLock guard( residencyLock_ );
				if ( idx < slotMetalResources_.size() ) {
					prevObj = slotMetalResources_[idx];
					slotMetalResources_[idx] = tex;
				}
				if ( pendingAddCount_ < static_cast<uint32_t>( pendingAddSlots_.size() ) ) {
					pendingAddSlots_[pendingAddCount_++] = idx;
				} else {
					needsFullResync_ = true;
				}
			}
			prevObj = nil;
			(void)prevObj;
		}
		return h;
	}

	[[nodiscard]] BindlessHandle registerMetalSampler( id<MTLSamplerState> samp,
													   uint8_t flags = kBindlessFlagReadOnly ) noexcept {
		if ( !cfg_.enabled || samp == nil ) {
			return bindlessNullHandle();
		}
		uint64_t sampId = 0ull;
		if ( @available( macOS 13.0, * ) ) {
			const MTLResourceID rid = samp.gpuResourceID;
			std::memcpy( &sampId, &rid, sizeof( sampId ) );
		}
		// Samplers are immutable state objects (not MTLAllocation), so they bind directly via gpuResourceID.
		return allocateSampler( sampId, flags );
	}

	[[nodiscard]] BindlessHandle registerMetalTlas( id<MTLAccelerationStructure> tlas,
													uint8_t flags = kBindlessFlagReadOnly ) noexcept {
		if ( !cfg_.enabled || tlas == nil ) {
			return bindlessNullHandle();
		}
		uint64_t tlasId = 0ull;
		if ( @available( macOS 13.0, * ) ) {
			const MTLResourceID rid = tlas.gpuResourceID;
			std::memcpy( &tlasId, &rid, sizeof( tlasId ) );
		}
		const uint8_t effFlags = static_cast<uint8_t>( flags | kBindlessFlagResident );
		const BindlessHandle h = allocateTlas( tlasId, static_cast<uint64_t>( tlas.size ), effFlags );
		if ( bindlessHandleIsValid( h ) ) {
			const uint32_t idx = bindlessHandleIndex( h );
			[[maybe_unused]] id prevObj = nil;
			{
				ScopedUnfairLock guard( residencyLock_ );
				if ( idx < slotMetalResources_.size() ) {
					prevObj = slotMetalResources_[idx];
					slotMetalResources_[idx] = tlas;
				}
				if ( pendingAddCount_ < static_cast<uint32_t>( pendingAddSlots_.size() ) ) {
					pendingAddSlots_[pendingAddCount_++] = idx;
				} else {
					needsFullResync_ = true;
				}
			}
			prevObj = nil;
			(void)prevObj;
		}
		return h;
	}

	bool releaseMetal( BindlessHandle handle ) noexcept {
		uint32_t pIdx = 0u;
		uint32_t idx = 0u;
		if ( !claimSlotForRelease( handle, pIdx, idx ) ) {
			return false;
		}
		// Detach & clear the ARC strong reference under residencyLock_ BEFORE publishing `idx`
		// back onto the free-list so neither a concurrent allocator nor commitResidency() can race!
		[[maybe_unused]] id overflowObj = nil;
		{
			ScopedUnfairLock guard( residencyLock_ );
			id resObj = nil;
			if ( idx < slotMetalResources_.size() ) {
				resObj = slotMetalResources_[idx];
				slotMetalResources_[idx] = nil;
			}
			if ( resObj != nil ) {
				if ( pendingRemoveCount_ < static_cast<uint32_t>( pendingRemoveObjs_.size() ) ) {
					pendingRemoveObjs_[pendingRemoveCount_++] = resObj;
				} else {
					overflowObj = resObj;
					needsFullResync_ = true;
				}
			}
		}
		overflowObj = nil;
		(void)overflowObj;
		publishSlotToFreeList( pIdx, idx );
		return true;
	}

	// Dirty-batch sync to GPU descriptor table + native MTLResidencySet commit (0 steady-state allocs!).
	void commitResidency() noexcept {
		if ( !cfg_.enabled || gpuResourceTableBuf_ == nil ) {
			return;
		}

		auto* dstTable = static_cast<BindlessResourceEntryGpu*>( gpuResourceTableBuf_.contents );
		bool fullResync = false;
		uint32_t drainAddCount = 0u;
		uint32_t drainRemCount = 0u;
		bool hadResidencyWork = false;

		// 1. Atomically sync dirty GPU descriptor table slots and drain pending residency queues
		//    under residencyLock_, releasing the lock before invoking Metal driver / ARC release calls.
		{
			ScopedUnfairLock guard( residencyLock_ );

			if ( dirtyTableOverflow_ || dirtyTableCount_ >= totalCapacity_ ) {
				std::memcpy( dstTable, entries_.data(), gpuTableBytes() );
			} else if ( dirtyTableCount_ > 0u ) {
				for ( uint32_t i = 0u; i < dirtyTableCount_; ++i ) {
					const uint32_t slot = dirtyTableSlots_[i];
					if ( slot < totalCapacity_ ) {
						dstTable[slot] = entries_[slot];
					}
				}
			}
			dirtyTableCount_ = 0u;
			dirtyTableOverflow_ = false;

			const uint32_t addN = pendingAddCount_;
			const uint32_t remN = pendingRemoveCount_;
			fullResync = needsFullResync_;
			pendingAddCount_ = 0u;
			pendingRemoveCount_ = 0u;
			needsFullResync_ = false;

			hadResidencyWork = ( addN > 0u || remN > 0u || fullResync );
			if ( hadResidencyWork ) {
				const uint32_t safeRem =
					std::min( remN, static_cast<uint32_t>(
										std::min( pendingRemoveObjs_.size(), drainRemoveObjs_.size() ) ) );
				for ( uint32_t i = 0u; i < safeRem; ++i ) {
					drainRemoveObjs_[i] = pendingRemoveObjs_[i];
					pendingRemoveObjs_[i] = nil;
				}
				drainRemCount = safeRem;

				if ( fullResync ) {
					const uint32_t cap = static_cast<uint32_t>( drainAddObjs_.size() );
					for ( id obj : slotMetalResources_ ) {
						if ( obj != nil && drainAddCount < cap ) {
							drainAddObjs_[drainAddCount++] = obj;
						}
					}
				} else {
					const uint32_t safeAdd = std::min( addN, static_cast<uint32_t>( pendingAddSlots_.size() ) );
					const uint32_t cap = static_cast<uint32_t>( drainAddObjs_.size() );
					for ( uint32_t i = 0u; i < safeAdd && drainAddCount < cap; ++i ) {
						const uint32_t slot = pendingAddSlots_[i];
						if ( slot < slotMetalResources_.size() ) {
							id obj = slotMetalResources_[slot];
							if ( obj != nil ) {
								drainAddObjs_[drainAddCount++] = obj;
							}
						}
					}
				}
			}
		}

		if ( !hadResidencyWork ) {
			return;
		}

		// 2. Dirty-batch commit into native macOS 15+ MTLResidencySet outside residencyLock_.
		bool committedNative = false;
#if defined( __MAC_15_0 )
		if ( @available( macOS 15.0, * ) ) {
			if ( usesNativeResidencySet_ && residencySetObj_ != nil ) {
				id<MTLResidencySet> rset = residencySetObj_;
				if ( fullResync ) {
					[rset removeAllAllocations];
					[rset addAllocation:gpuResourceTableBuf_];
					for ( uint32_t i = 0u; i < drainAddCount; ++i ) {
						id obj = drainAddObjs_[i];
						if ( obj != nil && [obj conformsToProtocol:@protocol( MTLAllocation )] ) {
							id<MTLAllocation> alloc = obj;
							[rset addAllocation:alloc];
						}
					}
				} else {
					for ( uint32_t i = 0u; i < drainRemCount; ++i ) {
						id obj = drainRemoveObjs_[i];
						if ( obj != nil && [obj conformsToProtocol:@protocol( MTLAllocation )] ) {
							id<MTLAllocation> alloc = obj;
							[rset removeAllocation:alloc];
						}
					}
					for ( uint32_t i = 0u; i < drainAddCount; ++i ) {
						id obj = drainAddObjs_[i];
						if ( obj != nil && [obj conformsToProtocol:@protocol( MTLAllocation )] ) {
							id<MTLAllocation> alloc = obj;
							[rset addAllocation:alloc];
						}
					}
				}
				[rset commit];
				[rset requestResidency];
				++residencyCommitCount_;
				residencySetAllocationCount_ = static_cast<uint32_t>( rset.allocationCount );
				committedNative = true;
			}
		}
#endif
		// Release drained ARC references outside the lock so dealloc never runs under os_unfair_lock.
		for ( uint32_t i = 0u; i < drainRemCount; ++i ) {
			drainRemoveObjs_[i] = nil;
		}
		for ( uint32_t i = 0u; i < drainAddCount; ++i ) {
			drainAddObjs_[i] = nil;
		}
		if ( !committedNative ) {
			++residencyCommitCount_;
		}
	}

	// Compact fallback residency binder for pre-macOS 15 runtimes (no-op when MTLResidencySet is active!).
	void encodeFallbackResidency( id<MTLComputeCommandEncoder> enc ) noexcept {
		if ( !cfg_.enabled || enc == nil || usesNativeResidencySet_ ) {
			return;
		}
		uint32_t snapCount = 0u;
		{
			ScopedUnfairLock guard( residencyLock_ );
			const uint32_t cap = static_cast<uint32_t>( drainAddObjs_.size() );
			for ( id obj : slotMetalResources_ ) {
				if ( obj != nil && snapCount < cap ) {
					drainAddObjs_[snapCount++] = obj;
				}
			}
		}
		fallbackScratch_.clear();
		for ( uint32_t i = 0u; i < snapCount; ++i ) {
			id obj = drainAddObjs_[i];
			if ( obj != nil && [obj conformsToProtocol:@protocol( MTLResource )] ) {
				id<MTLResource> res = obj;
				fallbackScratch_.push_back( res );
			}
		}
		if ( !fallbackScratch_.empty() ) {
			[enc useResources:fallbackScratch_.data()
						count:static_cast<NSUInteger>( fallbackScratch_.size() )
						usage:MTLResourceUsageRead];
		}
		for ( uint32_t i = 0u; i < snapCount; ++i ) {
			drainAddObjs_[i] = nil;
		}
	}

	void encodeFallbackResidency( id<MTLRenderCommandEncoder> enc ) noexcept {
		if ( !cfg_.enabled || enc == nil || usesNativeResidencySet_ ) {
			return;
		}
		uint32_t snapCount = 0u;
		{
			ScopedUnfairLock guard( residencyLock_ );
			const uint32_t cap = static_cast<uint32_t>( drainAddObjs_.size() );
			for ( id obj : slotMetalResources_ ) {
				if ( obj != nil && snapCount < cap ) {
					drainAddObjs_[snapCount++] = obj;
				}
			}
		}
		fallbackScratch_.clear();
		for ( uint32_t i = 0u; i < snapCount; ++i ) {
			id obj = drainAddObjs_[i];
			if ( obj != nil && [obj conformsToProtocol:@protocol( MTLResource )] ) {
				id<MTLResource> res = obj;
				fallbackScratch_.push_back( res );
			}
		}
		if ( !fallbackScratch_.empty() ) {
			MTLRenderStages stages = MTLRenderStageVertex | MTLRenderStageFragment;
			if ( @available( macOS 13.0, * ) ) {
				stages = MTLRenderStageObject | MTLRenderStageMesh | MTLRenderStageFragment;
			}
			[enc useResources:fallbackScratch_.data()
						count:static_cast<NSUInteger>( fallbackScratch_.size() )
						usage:MTLResourceUsageRead
					   stages:stages];
		}
		for ( uint32_t i = 0u; i < snapCount; ++i ) {
			drainAddObjs_[i] = nil;
		}
	}

	[[nodiscard]] bool usesNativeResidencySet() const noexcept { return usesNativeResidencySet_; }
	[[nodiscard]] bool isAttachedToQueue() const noexcept { return attachedToQueue_; }
	[[nodiscard]] uint64_t residencyCommitCount() const noexcept { return residencyCommitCount_; }
	[[nodiscard]] uint32_t residencySetAllocationCount() const noexcept { return residencySetAllocationCount_; }
	[[nodiscard]] id<MTLBuffer> gpuResourceTableBuffer() const noexcept { return gpuResourceTableBuf_; }
#endif // __OBJC__
};

// ============================================================================
// Camera & Uniform Builder (Z-Up Right-Handed, Reversed-Z Metal NDC [0, 1])
// ============================================================================

struct VisBufferCamera {
	simd_float3 positionCm{ 0.0f, 0.0f, 0.0f };
	simd_float3 forward{ 1.0f, 0.0f, 0.0f };
	simd_float3 right{ 0.0f, -1.0f, 0.0f };
	simd_float3 up{ 0.0f, 0.0f, 1.0f };
	float fovYRad = 1.04719755f; // 60 deg
	float nearPlaneCm = 10.0f;
	float farPlaneCm = 200000.0f;

	[[nodiscard]] static VisBufferCamera lookAt( simd_float3 eyeCm, simd_float3 targetCm,
												 float fovYDeg = 60.0f, float nearCm = 10.0f,
												 float farCm = 200000.0f ) noexcept {
		VisBufferCamera cam{};
		cam.positionCm = eyeCm;
		cam.fovYRad = fovYDeg * 0.017453292519943295f;
		cam.nearPlaneCm = nearCm;
		cam.farPlaneCm = farCm;
		const simd_float3 f = simd_normalize( targetCm - eyeCm );
		const simd_float3 worldUp =
			( std::fabs( f.z ) > 0.99f ) ? simd_make_float3( 0.0f, 1.0f, 0.0f )
										 : simd_make_float3( 0.0f, 0.0f, 1.0f );
		cam.forward = f;
		cam.right = simd_normalize( simd_cross( f, worldUp ) );
		cam.up = simd_cross( cam.right, cam.forward );
		return cam;
	}

	[[nodiscard]] simd_float4x4 viewProj( uint32_t vpW, uint32_t vpH ) const noexcept {
		const float aspect =
			static_cast<float>( std::max( vpW, 1u ) ) / static_cast<float>( std::max( vpH, 1u ) );
		const float p11 = 1.0f / std::tan( 0.5f * std::clamp( fovYRad, 0.05f, 3.0f ) );
		const float p00 = p11 / aspect;
		const simd_float3 eye = positionCm;
		const simd_float4x4 view{
			simd_make_float4( right.x, up.x, forward.x, 0.0f ),
			simd_make_float4( right.y, up.y, forward.y, 0.0f ),
			simd_make_float4( right.z, up.z, forward.z, 0.0f ),
			simd_make_float4( -simd_dot( right, eye ), -simd_dot( up, eye ), -simd_dot( forward, eye ), 1.0f ),
		};
		const float n = std::max( nearPlaneCm, 0.1f );
		const float f = std::max( farPlaneCm, n + 10.0f );
		// Reversed-Z projection: near -> 1.0, far -> 0.0.
		const float a = -n / ( f - n );
		const float b = ( f * n ) / ( f - n );
		const simd_float4x4 proj{
			simd_make_float4( p00, 0.0f, 0.0f, 0.0f ),
			simd_make_float4( 0.0f, p11, 0.0f, 0.0f ),
			simd_make_float4( 0.0f, 0.0f, a, 1.0f ),
			simd_make_float4( 0.0f, 0.0f, b, 0.0f ),
		};
		return simd_mul( proj, view );
	}

	[[nodiscard]] VisBufferUniforms makeUniforms( const BindlessResidencyAndVisBufferConfig& cfg,
												  uint32_t clusterCount, uint32_t passIndex = 0u,
												  uint32_t frameIndex = 0u,
												  const simd_float4x4* prevVpOverride = nullptr,
												  bool prevHiZValid = false ) const noexcept {
		VisBufferUniforms u{};
		const uint32_t vpW = cfg.internalVisWidth();
		const uint32_t vpH = cfg.internalVisHeight();
		const simd_float4x4 vp = viewProj( vpW, vpH );
		u.viewProj = vp;
		u.prevViewProj = ( prevVpOverride != nullptr ) ? *prevVpOverride : vp;
		u.invViewProj = simd_inverse( vp );

		const simd_float4 row0{ vp.columns[0].x, vp.columns[1].x, vp.columns[2].x, vp.columns[3].x };
		const simd_float4 row1{ vp.columns[0].y, vp.columns[1].y, vp.columns[2].y, vp.columns[3].y };
		const simd_float4 row2{ vp.columns[0].z, vp.columns[1].z, vp.columns[2].z, vp.columns[3].z };
		const simd_float4 row3{ vp.columns[0].w, vp.columns[1].w, vp.columns[2].w, vp.columns[3].w };
		auto normPlane = []( simd_float4 pl ) noexcept -> simd_float4 {
			const float len = simd_length( simd_make_float3( pl.x, pl.y, pl.z ) );
			return ( len > 1e-6f ) ? ( pl / len ) : pl;
		};
		u.frustumPlanes[0] = normPlane( row3 + row0 ); // left
		u.frustumPlanes[1] = normPlane( row3 - row0 ); // right
		u.frustumPlanes[2] = normPlane( row3 + row1 ); // bottom
		u.frustumPlanes[3] = normPlane( row3 - row1 ); // top
		u.frustumPlanes[4] = normPlane( row3 - row2 ); // near (Reversed-Z: z <= w)
		u.frustumPlanes[5] = normPlane( row2 );		   // far  (Reversed-Z: z >= 0)

		u.cameraPos = simd_make_float4( positionCm.x, positionCm.y, positionCm.z, nearPlaneCm );
		u.viewportDims = simd_make_uint2( vpW, vpH );
		u.hiZDims = simd_make_uint2( cfg.hizWidth, cfg.hizHeight );
		u.swRasterMaxTriAreaPx2 = cfg.swRasterMaxTriAreaPx2;
		u.subpixelCullThresholdPx = cfg.subpixelCullThresholdPx;
		u.hiZDepthBias = cfg.hizDepthBias;
		u.clusterCount =
			std::min( { clusterCount, cfg.maxMeshlets, static_cast<uint32_t>( kVisClusterIdMask + 1u ) } );
		u.hizMipCount = cfg.effectiveHiZMipCount();
		u.passIndex = passIndex;
		u.tileSizePx = cfg.tileSizePx;
		u.flags = kVisFlagEnableFrustumCull | kVisFlagEnableSubPixelCull |
				  ( cfg.enableTwoPassHiZ ? kVisFlagEnableHiZCull : 0u ) |
				  ( cfg.enableConeCull ? kVisFlagEnableConeCull : 0u ) |
				  ( cfg.enableSwRaster ? kVisFlagEnableSwRaster : 0u ) |
				  ( cfg.enableHwMeshShader ? kVisFlagEnableHwMeshShader : 0u ) |
				  ( prevHiZValid ? kVisFlagPrevHiZValid : 0u );
		u.maxSwMeshlets = cfg.maxMeshlets;
		u.maxHwMeshlets = cfg.maxMeshlets;
		u.maxTileBins = cfg.effectiveMaxTileBins();
		u.maxMaterialSlots = cfg.maxMaterials;
		u.tilesX = ( vpW + cfg.tileSizePx - 1u ) / std::max( cfg.tileSizePx, 1u );
		u.tilesY = ( vpH + cfg.tileSizePx - 1u ) / std::max( cfg.tileSizePx, 1u );
		u.frameIndex = frameIndex;
		u.pad0 = 0u;
		return u;
	}
};

// ============================================================================
// Portable CPU Reference Oracle (Exact CPU <-> GPU Parity & Unit Proof Harness)
// ============================================================================

struct VisBufferCpuHiZ {
	uint32_t width = 0u;
	uint32_t height = 0u;
	uint32_t mipCount = 0u;
	std::vector<std::vector<float>> mips{};

	void buildConstant( uint32_t w, uint32_t h, uint32_t maxMips, float depthVal ) {
		width = w;
		height = h;
		mipCount = std::min( maxMips, computeMaxHiZMipLevels( w, h ) );
		mips.resize( mipCount );
		uint32_t mw = w;
		uint32_t mh = h;
		for ( uint32_t m = 0u; m < mipCount; ++m ) {
			mips[m].assign( static_cast<size_t>( mw ) * static_cast<size_t>( mh ), depthVal );
			mw = std::max( mw >> 1u, 1u );
			mh = std::max( mh >> 1u, 1u );
		}
	}

	[[nodiscard]] bool testRectVisible( const VisProjectedRect& rect, float depthBias ) const noexcept {
		if ( rect.valid == 0u || rect.offScreen != 0u || mipCount == 0u || width == 0u || height == 0u ) {
			return true;
		}
		const float u0 = std::clamp( rect.uvMin.x, 0.0f, 1.0f );
		const float v0 = std::clamp( rect.uvMin.y, 0.0f, 1.0f );
		const float u1 = std::clamp( rect.uvMax.x, 0.0f, 1.0f );
		const float v1 = std::clamp( rect.uvMax.y, 0.0f, 1.0f );
		const float maxDim = std::max( ( u1 - u0 ) * static_cast<float>( width ),
									   ( v1 - v0 ) * static_cast<float>( height ) );
		const int32_t maxMip = static_cast<int32_t>( mipCount ) - 1;
		int32_t mip = ( maxDim > 1.0f ) ? static_cast<int32_t>( std::ceil( std::log2( maxDim ) ) ) : 0;
		mip = std::clamp( mip, 0, maxMip );

		auto mipDimsFor = [&]( int32_t m ) noexcept {
			return simd_make_uint2( std::max( 1u, width >> static_cast<uint32_t>( m ) ),
									std::max( 1u, height >> static_cast<uint32_t>( m ) ) );
		};
		simd_uint2 md = mipDimsFor( mip );
		int32_t pxMinX = std::clamp( static_cast<int32_t>( std::floor( u0 * static_cast<float>( md.x ) ) ), 0,
									 static_cast<int32_t>( md.x ) - 1 );
		int32_t pxMinY = std::clamp( static_cast<int32_t>( std::floor( v0 * static_cast<float>( md.y ) ) ), 0,
									 static_cast<int32_t>( md.y ) - 1 );
		int32_t pxMaxX = std::clamp( static_cast<int32_t>( std::floor( u1 * static_cast<float>( md.x ) ) ), 0,
									 static_cast<int32_t>( md.x ) - 1 );
		int32_t pxMaxY = std::clamp( static_cast<int32_t>( std::floor( v1 * static_cast<float>( md.y ) ) ), 0,
									 static_cast<int32_t>( md.y ) - 1 );
		if ( ( ( pxMaxX - pxMinX ) > 1 || ( pxMaxY - pxMinY ) > 1 ) && mip < maxMip ) {
			++mip;
			md = mipDimsFor( mip );
			pxMinX = std::clamp( static_cast<int32_t>( std::floor( u0 * static_cast<float>( md.x ) ) ), 0,
								 static_cast<int32_t>( md.x ) - 1 );
			pxMinY = std::clamp( static_cast<int32_t>( std::floor( v0 * static_cast<float>( md.y ) ) ), 0,
								 static_cast<int32_t>( md.y ) - 1 );
			pxMaxX = std::clamp( static_cast<int32_t>( std::floor( u1 * static_cast<float>( md.x ) ) ), 0,
								 static_cast<int32_t>( md.x ) - 1 );
			pxMaxY = std::clamp( static_cast<int32_t>( std::floor( v1 * static_cast<float>( md.y ) ) ), 0,
								 static_cast<int32_t>( md.y ) - 1 );
		}
		const auto& data = mips[static_cast<size_t>( mip )];
		auto sample = [&]( int32_t x, int32_t y ) noexcept -> float {
			return data[static_cast<size_t>( y ) * static_cast<size_t>( md.x ) + static_cast<size_t>( x )];
		};
		float minD = sample( pxMinX, pxMinY );
		if ( pxMaxX != pxMinX ) {
			minD = std::min( minD, sample( pxMaxX, pxMinY ) );
		}
		if ( pxMaxY != pxMinY ) {
			minD = std::min( minD, sample( pxMinX, pxMaxY ) );
		}
		if ( pxMaxX != pxMinX && pxMaxY != pxMinY ) {
			minD = std::min( minD, sample( pxMaxX, pxMaxY ) );
		}
		return ( rect.maxZ + depthBias ) >= minD;
	}
};

struct VisBufferCpuCullResult {
	VisBufferDrawRouteCounters counters{};
	std::vector<uint32_t> swQueue{};
	std::vector<uint32_t> hwQueue{};
	std::vector<uint32_t> postPassQueue{};
};

inline VisBufferCpuCullResult
visCpuCullAndRoute( std::span<const VisBufferMeshletGpu> meshlets, const VisBufferUniforms& u,
					const VisBufferCpuHiZ* prevHiZ = nullptr, const VisBufferCpuHiZ* currHiZ = nullptr ) {
	VisBufferCpuCullResult res{};
	const uint32_t count = std::min( u.clusterCount, static_cast<uint32_t>( meshlets.size() ) );
	res.counters.totalMeshlets = count;
	const simd_float2 vpF = simd_make_float2( static_cast<float>( u.viewportDims.x ),
											  static_cast<float>( u.viewportDims.y ) );

	for ( uint32_t i = 0u; i < count; ++i ) {
		const VisBufferMeshletGpu& m = meshlets[i];
		if ( m.triCount == 0u || m.vertexCount < 3u ) {
			++res.counters.frustumCulled;
			continue;
		}
		if ( ( u.flags & kVisFlagEnableFrustumCull ) != 0u && !visTestFrustumSphere( u, m.boundSphere ) ) {
			++res.counters.frustumCulled;
			continue;
		}
		if ( ( u.flags & kVisFlagEnableConeCull ) != 0u &&
			 !visTestNormalConeVisible( m.boundSphere, m.normalCone,
										simd_make_float3( u.cameraPos.x, u.cameraPos.y, u.cameraPos.z ),
										m.flags ) ) {
			++res.counters.coneCulled;
			continue;
		}

		const VisProjectedRect currRect = visProjectSphereToScreen( u.viewProj, m.boundSphere );
		if ( currRect.valid != 0u && currRect.offScreen != 0u &&
			 ( u.flags & kVisFlagEnableFrustumCull ) != 0u ) {
			++res.counters.frustumCulled;
			continue;
		}
		if ( ( u.flags & kVisFlagEnableSubPixelCull ) != 0u && u.subpixelCullThresholdPx > 0.0f &&
			 currRect.valid != 0u ) {
			const simd_float2 uvLo = simd_clamp( currRect.uvMin, simd_make_float2( 0.0f, 0.0f ),
												 simd_make_float2( 1.0f, 1.0f ) );
			const simd_float2 uvHi = simd_clamp( currRect.uvMax, simd_make_float2( 0.0f, 0.0f ),
												 simd_make_float2( 1.0f, 1.0f ) );
			const simd_float2 ext = ( uvHi - uvLo ) * vpF;
			if ( std::max( ext.x, ext.y ) < u.subpixelCullThresholdPx ) {
				++res.counters.frustumCulled;
				continue;
			}
		}

		if ( ( u.flags & kVisFlagEnableHiZCull ) != 0u && ( u.flags & kVisFlagPrevHiZValid ) != 0u &&
			 prevHiZ != nullptr ) {
			const VisProjectedRect prevRect = visProjectSphereToScreen( u.prevViewProj, m.boundSphere );
			if ( prevRect.valid != 0u && prevRect.offScreen == 0u &&
				 !prevHiZ->testRectVisible( prevRect, u.hiZDepthBias ) ) {
				++res.counters.hizCulled;
				res.postPassQueue.push_back( i );
				continue;
			}
		}

		const uint32_t route = visRouteVisibleMeshlet( m, currRect, u );
		if ( route == kVisRouteSwRaster ) {
			++res.counters.swRasterMeshlets;
			res.swQueue.push_back( i );
		} else {
			++res.counters.hwMeshShaderMeshlets;
			res.hwQueue.push_back( i );
		}
	}

	// Pass 1: rescue disoccluded meshlets against updated current-frame Hi-Z!
	if ( currHiZ != nullptr && !res.postPassQueue.empty() ) {
		for ( const uint32_t idx : res.postPassQueue ) {
			const VisBufferMeshletGpu& m = meshlets[idx];
			const VisProjectedRect currRect = visProjectSphereToScreen( u.viewProj, m.boundSphere );
			if ( currRect.valid == 0u || currHiZ->testRectVisible( currRect, u.hiZDepthBias ) ) {
				--res.counters.hizCulled;
				const uint32_t route = visRouteVisibleMeshlet( m, currRect, u );
				if ( route == kVisRouteSwRaster ) {
					++res.counters.swRasterMeshlets;
					res.swQueue.push_back( idx );
				} else {
					++res.counters.hwMeshShaderMeshlets;
					res.hwQueue.push_back( idx );
				}
			}
		}
	}
	return res;
}

inline void visCpuSwRasterize( std::span<const VisBufferMeshletGpu> meshlets,
							   std::span<const VisBufferVertexGpu> vertices,
							   std::span<const uint8_t> localIndices, std::span<const uint32_t> queue,
							   const VisBufferUniforms& u, std::vector<uint64_t>& visBuffer,
							   uint32_t& outRasterizedTris ) {
	const uint32_t W = u.viewportDims.x;
	const uint32_t H = u.viewportDims.y;
	visBuffer.assign( static_cast<size_t>( W ) * static_cast<size_t>( H ), 0ull );
	outRasterizedTris = 0u;

	auto edgeFn = []( simd_float2 a, simd_float2 b, simd_float2 p ) noexcept -> float {
		const bool swapOrder = ( a.y > b.y ) || ( ( a.y == b.y ) && ( a.x > b.x ) );
		const simd_float2 v0 = swapOrder ? b : a;
		const simd_float2 v1 = swapOrder ? a : b;
		const float e = ( v1.y - v0.y ) * ( p.x - v0.x ) - ( v1.x - v0.x ) * ( p.y - v0.y );
		return swapOrder ? -e : e;
	};
	auto isTopLeft = []( simd_float2 a, simd_float2 b ) noexcept -> bool {
		return ( b.y > a.y ) || ( ( b.y == a.y ) && ( b.x < a.x ) );
	};

	const float vpW = static_cast<float>( W );
	const float vpH = static_cast<float>( H );

	for ( const uint32_t meshletIdx : queue ) {
		const VisBufferMeshletGpu& m = meshlets[meshletIdx];
		const uint32_t vCnt = std::min( m.vertexCount, static_cast<uint32_t>( kVisMeshletMaxVerts ) );
		const uint32_t tCnt = std::min( m.triCount, static_cast<uint32_t>( kVisMeshletMaxTris ) );
		std::array<simd_float3, kVisMeshletMaxVerts> screenPos{};
		std::array<float, kVisMeshletMaxVerts> clipW{};
		for ( uint32_t v = 0u; v < vCnt; ++v ) {
			const auto& src = vertices[m.vertexOffset + v];
			const simd_float4 c =
				simd_mul( u.viewProj, simd_make_float4( src.posU.x, src.posU.y, src.posU.z, 1.0f ) );
			clipW[v] = c.w;
			if ( c.w > 1e-5f ) {
				const float invW = 1.0f / c.w;
				screenPos[v] = simd_make_float3( ( 0.5f + 0.5f * c.x * invW ) * vpW,
												 ( 0.5f - 0.5f * c.y * invW ) * vpH, c.z * invW );
			}
		}

		for ( uint32_t t = 0u; t < tCnt; ++t ) {
			const uint32_t base = m.primOffset + t * 3u;
			const uint32_t i0 = localIndices[base + 0u];
			const uint32_t i1 = localIndices[base + 1u];
			const uint32_t i2 = localIndices[base + 2u];
			if ( i0 >= vCnt || i1 >= vCnt || i2 >= vCnt || clipW[i0] <= 1e-5f || clipW[i1] <= 1e-5f ||
				 clipW[i2] <= 1e-5f ) {
				continue;
			}
			simd_float3 s0 = screenPos[i0];
			simd_float3 s1 = screenPos[i1];
			simd_float3 s2 = screenPos[i2];
			float area2 = ( s1.x - s0.x ) * ( s2.y - s0.y ) - ( s1.y - s0.y ) * ( s2.x - s0.x );
			if ( std::fabs( area2 ) < 1e-5f ) {
				continue;
			}
			if ( area2 > 0.0f ) {
				if ( ( m.flags & kVisMeshletFlagTwoSided ) != 0u ) {
					std::swap( s1, s2 );
					area2 = -area2;
				} else {
					continue;
				}
			}
			const float invPosArea = 1.0f / ( -area2 );
			const int32_t minX =
				std::max( 0, static_cast<int32_t>( std::floor( std::min( { s0.x, s1.x, s2.x } ) ) ) );
			const int32_t maxX = std::min(
				static_cast<int32_t>( W ) - 1,
				static_cast<int32_t>( std::floor( std::max( { s0.x, s1.x, s2.x } ) ) ) );
			const int32_t minY =
				std::max( 0, static_cast<int32_t>( std::floor( std::min( { s0.y, s1.y, s2.y } ) ) ) );
			const int32_t maxY = std::min(
				static_cast<int32_t>( H ) - 1,
				static_cast<int32_t>( std::floor( std::max( { s0.y, s1.y, s2.y } ) ) ) );
			if ( minX > maxX || minY > maxY ) {
				continue;
			}
			++outRasterizedTris;
			const simd_float2 p0 = simd_make_float2( s0.x, s0.y );
			const simd_float2 p1 = simd_make_float2( s1.x, s1.y );
			const simd_float2 p2 = simd_make_float2( s2.x, s2.y );
			const bool tl0 = isTopLeft( p1, p2 );
			const bool tl1 = isTopLeft( p2, p0 );
			const bool tl2 = isTopLeft( p0, p1 );
			for ( int32_t py = minY; py <= maxY; ++py ) {
				const float cy = static_cast<float>( py ) + 0.5f;
				const size_t rowBase = static_cast<size_t>( py ) * static_cast<size_t>( W );
				for ( int32_t px = minX; px <= maxX; ++px ) {
					const simd_float2 p = simd_make_float2( static_cast<float>( px ) + 0.5f, cy );
					const float e0 = edgeFn( p1, p2, p );
					const float e1 = edgeFn( p2, p0, p );
					const float e2 = edgeFn( p0, p1, p );
					if ( ( e0 > 0.0f || ( e0 == 0.0f && tl0 ) ) && ( e1 > 0.0f || ( e1 == 0.0f && tl1 ) ) &&
						 ( e2 > 0.0f || ( e2 == 0.0f && tl2 ) ) ) {
						const float a0 = e0 * invPosArea;
						const float a1 = e1 * invPosArea;
						const float a2 = 1.0f - a0 - a1;
						const float depth = a0 * s0.z + a1 * s1.z + a2 * s2.z;
						if ( depth > 0.0f && depth <= 1.0f ) {
							const uint64_t key = visPackKey( depth, meshletIdx, t );
							uint64_t& dst = visBuffer[rowBase + static_cast<size_t>( px )];
							if ( key > dst ) {
								dst = key;
							}
						}
					}
				}
			}
		}
	}
}

inline void visCpuShadeDeferred( std::span<const uint64_t> visBuffer,
								 std::span<const VisBufferMeshletGpu> meshlets,
								 std::span<const VisBufferVertexGpu> vertices,
								 std::span<const uint8_t> localIndices,
								 std::span<const VisBufferMaterialGpu> materials, const VisBufferUniforms& u,
								 std::vector<simd_float4>& outColorRgba ) {
	const uint32_t W = u.viewportDims.x;
	const uint32_t H = u.viewportDims.y;
	outColorRgba.assign( static_cast<size_t>( W ) * static_cast<size_t>( H ),
						 simd_make_float4( 0.0f, 0.0f, 0.0f, 0.0f ) );
	const simd_float2 vpF = simd_make_float2( static_cast<float>( W ), static_cast<float>( H ) );
	const simd_float3 camPos = simd_make_float3( u.cameraPos.x, u.cameraPos.y, u.cameraPos.z );

	for ( uint32_t py = 0u; py < H; ++py ) {
		for ( uint32_t px = 0u; px < W; ++px ) {
			const size_t idx = static_cast<size_t>( py ) * static_cast<size_t>( W ) + static_cast<size_t>( px );
			const uint64_t key = visBuffer[idx];
			if ( !visKeyIsValid( key ) ) {
				continue;
			}
			const uint32_t clusterId = visUnpackClusterId( key );
			const uint32_t triId = visUnpackTriId( key );
			if ( clusterId >= meshlets.size() ) {
				continue;
			}
			const auto& m = meshlets[clusterId];
			if ( triId >= m.triCount ) {
				continue;
			}
			const uint32_t base = m.primOffset + triId * 3u;
			const auto& v0 = vertices[m.vertexOffset + localIndices[base + 0u]];
			const auto& v1 = vertices[m.vertexOffset + localIndices[base + 1u]];
			const auto& v2 = vertices[m.vertexOffset + localIndices[base + 2u]];
			const simd_float4 c0 =
				simd_mul( u.viewProj, simd_make_float4( v0.posU.x, v0.posU.y, v0.posU.z, 1.0f ) );
			const simd_float4 c1 =
				simd_mul( u.viewProj, simd_make_float4( v1.posU.x, v1.posU.y, v1.posU.z, 1.0f ) );
			const simd_float4 c2 =
				simd_mul( u.viewProj, simd_make_float4( v2.posU.x, v2.posU.y, v2.posU.z, 1.0f ) );
			const VisBarycentrics bary = visComputePerspectiveBarycentrics(
				c0, c1, c2, simd_make_float2( static_cast<float>( px ) + 0.5f, static_cast<float>( py ) + 0.5f ),
				vpF );
			if ( bary.valid == 0u ) {
				continue;
			}
			const uint32_t matSlot =
				std::min( m.materialId, static_cast<uint32_t>( std::max<size_t>( materials.size(), 1u ) - 1u ) );
			const VisShadedSample s = visEvaluateDeferredMaterial( bary, v0, v1, v2, materials[matSlot], camPos );
			outColorRgba[idx] = s.colorDepth;
		}
	}
}

// ============================================================================
// VisBufferHybridPipeline (Metal 3.1 / 3.2 Host Orchestrator)
// ============================================================================
#ifdef __OBJC__

class VisBufferHybridPipeline {
	id<MTLDevice> device_ = nil;
	id<MTLLibrary> library_ = nil;
	BindlessResidencyAndVisBufferConfig cfg_{};
	bool initialized_ = false;
	uint32_t internalW_ = 0u;
	uint32_t internalH_ = 0u;
	uint32_t hiZMipCount_ = 0u;
	uint32_t effectiveMaxTileBins_ = 0u;

	// Compute PSOs
	id<MTLComputePipelineState> psoClear_ = nil;
	id<MTLComputePipelineState> psoCullRoute_ = nil;
	id<MTLComputePipelineState> psoBuildIndirect_ = nil;
	id<MTLComputePipelineState> psoSwRaster_ = nil;
	id<MTLComputePipelineState> psoBuildHiZ0_ = nil;
	id<MTLComputePipelineState> psoDownsampleHiZ_ = nil;
	id<MTLComputePipelineState> psoClassifyTiles_ = nil;
	id<MTLComputePipelineState> psoShadeTiles_ = nil;
	id<MTLComputePipelineState> psoShadeOverflow_ = nil;
	id<MTLComputePipelineState> psoClearFrameAttachments_ = nil;
	id<MTLComputePipelineState> psoResolveGBufTiles_ = nil;
	id<MTLComputePipelineState> psoResolveGBufOverflow_ = nil;
	id<MTLComputePipelineState> psoBindSceneInstances_ = nil;
	id<MTLComputePipelineState> psoBindSceneMaterials_ = nil;
	id<MTLComputePipelineState> psoBindSceneRemap_ = nil;
	id<MTLRenderPipelineState> psoShadowDepth_ = nil;

	// Metal 3.1 Hardware Object/Mesh + Fragment VisBuffer PSO & Depth State
	id<MTLRenderPipelineState> psoHwMesh_ = nil;
	id<MTLDepthStencilState> hwDepthStencilState_ = nil;
	MTLRenderPassDescriptor* hwRenderPassDesc_ = nil;
	id<MTLTexture> shadowMapTex_ = nil;
	id<MTLFence> clearAttachFence_ = nil;
	id<MTLFence> handoffFence_ = nil;

	// Core Pipeline GPU Resources (strictly < 24 MiB at 1440p!)
	id<MTLBuffer> visBufferBuf_ = nil;
	id<MTLTexture> hiZTex_ = nil;
	std::array<id<MTLTexture>, kVisMaxHiZMipLevels> hiZMipViews_{};
	id<MTLTexture> dummyHiZTex_ = nil;
	id<MTLTexture> hwDepthMemorylessTex_ = nil;

	// GPU-only intermediates (StorageModePrivate) + CPU-inspectable readback/telemetry (Shared)
	id<MTLBuffer> swMeshletQueueBuf_ = nil;
	id<MTLBuffer> hwMeshletQueueBuf_ = nil;
	id<MTLBuffer> postPassQueueBuf_ = nil;
	id<MTLBuffer> tileBinsBuf_ = nil;
	id<MTLBuffer> countersBuf_ = nil;
	id<MTLBuffer> overflowCountersBuf_ = nil;
	id<MTLBuffer> postPassCountBuf_ = nil;
	id<MTLBuffer> tileBinCountBuf_ = nil;
	id<MTLBuffer> activeRangeBuf_ = nil;
	id<MTLBuffer> queueCursorsBuf_ = nil;
	id<MTLBuffer> swDispatchArgsBuf_ = nil;
	id<MTLBuffer> hwDispatchArgsBuf_ = nil;
	id<MTLBuffer> postPassDispatchArgsBuf_ = nil;
	id<MTLBuffer> shadeDispatchArgsBuf_ = nil;
	id<MTLBuffer> overflowShadeDispatchArgsBuf_ = nil;

	// Uploaded Scene Geometry, Instance & Material Buffers + Cooked Albedo Texture Array
	id<MTLBuffer> meshletsBuf_ = nil;
	id<MTLBuffer> verticesBuf_ = nil;
	id<MTLBuffer> localIndicesBuf_ = nil;
	id<MTLBuffer> materialsBuf_ = nil;
	id<MTLBuffer> instancesBuf_ = nil;
	id<MTLBuffer> meshletInstIdsBuf_ = nil;
	id<MTLBuffer> sceneBoundMaterialsBuf_ = nil;
	id<MTLBuffer> sceneBoundInstancesBuf_ = nil;
	id<MTLBuffer> sceneBoundMeshletInstIdsBuf_ = nil;
	id<MTLBuffer> dummyInstancesBuf_ = nil;
	id<MTLBuffer> dummyMeshletInstIdsBuf_ = nil;
	id<MTLTexture> albedoTexArray_ = nil;
	id<MTLTexture> dummyAlbedoTexArray_ = nil;
	BindlessHandle meshletsHandle_ = bindlessNullHandle();
	BindlessHandle verticesHandle_ = bindlessNullHandle();
	BindlessHandle localIndicesHandle_ = bindlessNullHandle();
	BindlessHandle materialsHandle_ = bindlessNullHandle();
	BindlessHandle instancesHandle_ = bindlessNullHandle();
	BindlessHandle meshletInstIdsHandle_ = bindlessNullHandle();
	uint32_t uploadedClusterCount_ = 0u;
	uint32_t uploadedMaterialCount_ = 0u;
	uint32_t uploadedInstanceCount_ = 0u;
	uint32_t sceneBoundInstanceCount_ = 0u;
	uint32_t sceneBoundMaterialCount_ = 0u;
	bool useSceneBoundInstances_ = false;
	bool useSceneBoundMaterials_ = false;
	bool useSceneBoundRemap_ = false;

	BindlessResidencyManager residency_{};
	size_t pipelineVramBytes_ = 0u;

	static void requireOk( bool ok, const char* what, NSError* err = nil ) {
		if ( !ok ) {
			std::string msg( what );
			if ( err != nil ) {
				msg += ": ";
				msg += err.localizedDescription.UTF8String;
			}
			throw std::runtime_error( msg );
		}
	}

	static std::string readSourceFile( const char* relPath ) {
		std::ifstream f( relPath );
		if ( !f ) {
			f.open( std::string( "OrraMetal/" ) + relPath );
		}
		if ( !f ) {
			f.open( std::string( "../" ) + relPath );
		}
		requireOk( bool( f ), ( std::string( "Missing BindlessResidencyAndVisBuffer shader: " ) + relPath ).c_str() );
		std::string s{ std::istreambuf_iterator<char>( f ), std::istreambuf_iterator<char>() };
		if ( s.starts_with( "#pragma once" ) ) {
			const size_t nl = s.find( '\n' );
			if ( nl != std::string::npos ) {
				s.erase( 0, nl + 1u );
			}
		}
		return s + "\n";
	}

	id<MTLComputePipelineState> buildComputePso( NSString* fnName ) {
		NSError* err = nil;
		id<MTLFunction> fn = [library_ newFunctionWithName:fnName];
		requireOk( fn != nil, "Missing BindlessResidencyAndVisBuffer compute kernel" );
		id<MTLComputePipelineState> pso = [device_ newComputePipelineStateWithFunction:fn error:&err];
		requireOk( pso != nil, "Failed to compile BindlessResidencyAndVisBuffer compute PSO", err );
		return pso;
	}

	id<MTLBuffer> makeSharedBuf( size_t bytes, NSString* label ) {
		const size_t allocBytes = std::max<size_t>( bytes, 16u );
		id<MTLBuffer> b = [device_ newBufferWithLength:allocBytes options:MTLResourceStorageModeShared];
		requireOk( b != nil, "Failed to allocate VisBuffer Metal buffer" );
		b.label = label;
		std::memset( b.contents, 0, allocBytes );
		return b;
	}

	id<MTLBuffer> makePrivateBuf( size_t bytes, NSString* label ) {
		const size_t allocBytes = std::max<size_t>( bytes, 16u );
		id<MTLBuffer> b = [device_ newBufferWithLength:allocBytes options:MTLResourceStorageModePrivate];
		requireOk( b != nil, "Failed to allocate private VisBuffer Metal buffer" );
		b.label = label;
		return b;
	}

	[[nodiscard]] VisBufferUniforms clampUniformsToCapacity( const VisBufferUniforms& u ) const noexcept {
		VisBufferUniforms out = u;
		if ( out.maxTileBins == 0u || out.maxTileBins > effectiveMaxTileBins_ ) {
			out.maxTileBins = effectiveMaxTileBins_;
		}
		if ( out.maxSwMeshlets == 0u || out.maxSwMeshlets > cfg_.maxMeshlets ) {
			out.maxSwMeshlets = cfg_.maxMeshlets;
		}
		if ( out.maxHwMeshlets == 0u || out.maxHwMeshlets > cfg_.maxMeshlets ) {
			out.maxHwMeshlets = cfg_.maxMeshlets;
		}
		if ( albedoTexArray_ != nil ) {
			out.flags |= kVisFlagHasAlbedoTexArray;
		} else {
			out.flags &= ~kVisFlagHasAlbedoTexArray;
		}
		const bool hasInst =
			( useSceneBoundInstances_ && sceneBoundInstancesBuf_ != nil && sceneBoundInstanceCount_ > 0u &&
			  ( ( useSceneBoundRemap_ && sceneBoundMeshletInstIdsBuf_ != nil ) || meshletInstIdsBuf_ != nil ) ) ||
			( instancesBuf_ != nil && meshletInstIdsBuf_ != nil && uploadedInstanceCount_ > 0u );
		if ( hasInst ) {
			out.flags |= kVisFlagHasInstanceTable;
		} else {
			out.flags &= ~kVisFlagHasInstanceTable;
		}
		if ( useSceneBoundMaterials_ && sceneBoundMaterialCount_ > 0u ) {
			out.maxMaterialSlots = sceneBoundMaterialCount_;
		}
		return out;
	}

	[[nodiscard]] id<MTLBuffer> effectiveMaterialsBuf() const noexcept {
		return ( useSceneBoundMaterials_ && sceneBoundMaterialsBuf_ != nil ) ? sceneBoundMaterialsBuf_ : materialsBuf_;
	}

	[[nodiscard]] id<MTLBuffer> effectiveInstancesBuf() const noexcept {
		if ( useSceneBoundInstances_ && sceneBoundInstancesBuf_ != nil ) {
			return sceneBoundInstancesBuf_;
		}
		return instancesBuf_ != nil ? instancesBuf_ : dummyInstancesBuf_;
	}

	[[nodiscard]] id<MTLBuffer> effectiveMeshletInstIdsBuf() const noexcept {
		if ( useSceneBoundRemap_ && sceneBoundMeshletInstIdsBuf_ != nil ) {
			return sceneBoundMeshletInstIdsBuf_;
		}
		return meshletInstIdsBuf_ != nil ? meshletInstIdsBuf_ : dummyMeshletInstIdsBuf_;
	}

	[[nodiscard]] id<MTLTexture> effectiveAlbedoTexArray() const noexcept {
		return albedoTexArray_ != nil ? albedoTexArray_ : dummyAlbedoTexArray_;
	}

	void releaseMetalResources() noexcept {
		library_ = nil;
		psoClear_ = nil;
		psoCullRoute_ = nil;
		psoBuildIndirect_ = nil;
		psoSwRaster_ = nil;
		psoBuildHiZ0_ = nil;
		psoDownsampleHiZ_ = nil;
		psoClassifyTiles_ = nil;
		psoShadeTiles_ = nil;
		psoShadeOverflow_ = nil;
		psoClearFrameAttachments_ = nil;
		psoResolveGBufTiles_ = nil;
		psoResolveGBufOverflow_ = nil;
		psoBindSceneInstances_ = nil;
		psoBindSceneMaterials_ = nil;
		psoBindSceneRemap_ = nil;
		psoShadowDepth_ = nil;
		psoHwMesh_ = nil;
		hwDepthStencilState_ = nil;
		hwRenderPassDesc_ = nil;
		shadowMapTex_ = nil;
		clearAttachFence_ = nil;
		handoffFence_ = nil;

		visBufferBuf_ = nil;
		hiZTex_ = nil;
		hiZMipViews_.fill( nil );
		dummyHiZTex_ = nil;
		hwDepthMemorylessTex_ = nil;

		swMeshletQueueBuf_ = nil;
		hwMeshletQueueBuf_ = nil;
		postPassQueueBuf_ = nil;
		tileBinsBuf_ = nil;
		countersBuf_ = nil;
		overflowCountersBuf_ = nil;
		postPassCountBuf_ = nil;
		tileBinCountBuf_ = nil;
		activeRangeBuf_ = nil;
		queueCursorsBuf_ = nil;
		swDispatchArgsBuf_ = nil;
		hwDispatchArgsBuf_ = nil;
		postPassDispatchArgsBuf_ = nil;
		shadeDispatchArgsBuf_ = nil;
		overflowShadeDispatchArgsBuf_ = nil;

		meshletsBuf_ = nil;
		verticesBuf_ = nil;
		localIndicesBuf_ = nil;
		materialsBuf_ = nil;
		instancesBuf_ = nil;
		meshletInstIdsBuf_ = nil;
		sceneBoundMaterialsBuf_ = nil;
		sceneBoundInstancesBuf_ = nil;
		sceneBoundMeshletInstIdsBuf_ = nil;
		dummyInstancesBuf_ = nil;
		dummyMeshletInstIdsBuf_ = nil;
		albedoTexArray_ = nil;
		dummyAlbedoTexArray_ = nil;
		meshletsHandle_ = bindlessNullHandle();
		verticesHandle_ = bindlessNullHandle();
		localIndicesHandle_ = bindlessNullHandle();
		materialsHandle_ = bindlessNullHandle();
		instancesHandle_ = bindlessNullHandle();
		meshletInstIdsHandle_ = bindlessNullHandle();
		uploadedClusterCount_ = 0u;
		uploadedMaterialCount_ = 0u;
		uploadedInstanceCount_ = 0u;
		sceneBoundInstanceCount_ = 0u;
		sceneBoundMaterialCount_ = 0u;
		useSceneBoundInstances_ = false;
		useSceneBoundMaterials_ = false;
		useSceneBoundRemap_ = false;
	}

	void encodeClearOn( id<MTLComputeCommandEncoder> enc, const VisBufferUniforms& u,
						id<MTLTexture> outColorTex ) const noexcept {
		const VisBufferUniforms uc = clampUniformsToCapacity( u );
		[enc setComputePipelineState:psoClear_];
		[enc setBytes:&uc length:sizeof( uc ) atIndex:0];
		[enc setBuffer:visBufferBuf_ offset:0 atIndex:1];
		[enc setBuffer:countersBuf_ offset:0 atIndex:2];
		[enc setBuffer:postPassCountBuf_ offset:0 atIndex:3];
		[enc setBuffer:tileBinCountBuf_ offset:0 atIndex:4];
		[enc setBuffer:activeRangeBuf_ offset:0 atIndex:5];
		[enc setBuffer:overflowCountersBuf_ offset:0 atIndex:6];
		[enc setBuffer:queueCursorsBuf_ offset:0 atIndex:7];
		[enc setTexture:outColorTex atIndex:0];
		[enc dispatchThreadgroups:MTLSizeMake( ( uc.viewportDims.x + 15u ) / 16u,
											   ( uc.viewportDims.y + 15u ) / 16u, 1u )
			threadsPerThreadgroup:MTLSizeMake( 16u, 16u, 1u )];
	}

	void encodeCullAndRouteOn( id<MTLComputeCommandEncoder> enc, const VisBufferUniforms& u,
							   id<MTLTexture> hiZOverride ) const noexcept {
		if ( meshletsBuf_ == nil ) {
			return;
		}
		const VisBufferUniforms uc = clampUniformsToCapacity( u );
		[enc setComputePipelineState:psoCullRoute_];
		[enc setBytes:&uc length:sizeof( uc ) atIndex:0];
		[enc setBuffer:meshletsBuf_ offset:0 atIndex:1];
		[enc setBuffer:postPassQueueBuf_ offset:0 atIndex:2];
		[enc setBuffer:postPassCountBuf_ offset:0 atIndex:3];
		[enc setBuffer:swMeshletQueueBuf_ offset:0 atIndex:4];
		[enc setBuffer:hwMeshletQueueBuf_ offset:0 atIndex:5];
		[enc setBuffer:postPassQueueBuf_ offset:0 atIndex:6];
		[enc setBuffer:postPassCountBuf_ offset:0 atIndex:7];
		[enc setBuffer:countersBuf_ offset:0 atIndex:8];
		[enc setBuffer:overflowCountersBuf_ offset:0 atIndex:9];
		[enc setBuffer:queueCursorsBuf_ offset:0 atIndex:10];
		[enc setBuffer:effectiveInstancesBuf() offset:0 atIndex:11];
		[enc setBuffer:effectiveMeshletInstIdsBuf() offset:0 atIndex:12];
		[enc setTexture:( hiZOverride != nil ? hiZOverride : dummyHiZTex_ ) atIndex:0];
		if ( uc.passIndex == 0u ) {
			const uint32_t tgs = ( uc.clusterCount + 255u ) / 256u;
			if ( tgs > 0u ) {
				[enc dispatchThreadgroups:MTLSizeMake( tgs, 1u, 1u )
					threadsPerThreadgroup:MTLSizeMake( 256u, 1u, 1u )];
			}
		} else {
			[enc dispatchThreadgroupsWithIndirectBuffer:postPassDispatchArgsBuf_
								   indirectBufferOffset:0
								  threadsPerThreadgroup:MTLSizeMake( 256u, 1u, 1u )];
		}
	}

	void encodeBuildIndirectArgsOn( id<MTLComputeCommandEncoder> enc,
									const VisBufferUniforms& u ) const noexcept {
		const VisBufferUniforms uc = clampUniformsToCapacity( u );
		[enc setComputePipelineState:psoBuildIndirect_];
		[enc setBytes:&uc length:sizeof( uc ) atIndex:0];
		[enc setBuffer:countersBuf_ offset:0 atIndex:1];
		[enc setBuffer:postPassCountBuf_ offset:0 atIndex:2];
		[enc setBuffer:tileBinCountBuf_ offset:0 atIndex:3];
		[enc setBuffer:activeRangeBuf_ offset:0 atIndex:4];
		[enc setBuffer:swDispatchArgsBuf_ offset:0 atIndex:5];
		[enc setBuffer:hwDispatchArgsBuf_ offset:0 atIndex:6];
		[enc setBuffer:postPassDispatchArgsBuf_ offset:0 atIndex:7];
		[enc setBuffer:shadeDispatchArgsBuf_ offset:0 atIndex:8];
		[enc setBuffer:overflowCountersBuf_ offset:0 atIndex:9];
		[enc setBuffer:queueCursorsBuf_ offset:0 atIndex:10];
		[enc setBuffer:overflowShadeDispatchArgsBuf_ offset:0 atIndex:11];
		// Padded to 1 full Apple Silicon 32-lane SIMD group (eliminates 1x1x1 prep stall).
		[enc dispatchThreadgroups:MTLSizeMake( 1u, 1u, 1u )
			threadsPerThreadgroup:MTLSizeMake( 32u, 1u, 1u )];
	}

	void encodeSwRasterizeOn( id<MTLComputeCommandEncoder> enc, const VisBufferUniforms& u ) const noexcept {
		if ( meshletsBuf_ == nil ) {
			return;
		}
		const VisBufferUniforms uc = clampUniformsToCapacity( u );
		[enc setComputePipelineState:psoSwRaster_];
		[enc setBytes:&uc length:sizeof( uc ) atIndex:0];
		[enc setBuffer:meshletsBuf_ offset:0 atIndex:1];
		[enc setBuffer:verticesBuf_ offset:0 atIndex:2];
		[enc setBuffer:localIndicesBuf_ offset:0 atIndex:3];
		[enc setBuffer:swMeshletQueueBuf_ offset:0 atIndex:4];
		[enc setBuffer:activeRangeBuf_ offset:0 atIndex:5];
		[enc setBuffer:visBufferBuf_ offset:0 atIndex:6];
		[enc setBuffer:countersBuf_ offset:0 atIndex:7];
		[enc setBuffer:effectiveInstancesBuf() offset:0 atIndex:8];
		[enc setBuffer:effectiveMeshletInstIdsBuf() offset:0 atIndex:9];
		[enc dispatchThreadgroupsWithIndirectBuffer:swDispatchArgsBuf_
							   indirectBufferOffset:0
							  threadsPerThreadgroup:MTLSizeMake( 128u, 1u, 1u )];
	}

	void encodeBuildHiZOn( id<MTLComputeCommandEncoder> enc, const VisBufferUniforms& u ) const noexcept {
		if ( hiZTex_ == nil || hiZMipCount_ == 0u ) {
			return;
		}
		const VisBufferUniforms uc = clampUniformsToCapacity( u );
		[enc setComputePipelineState:psoBuildHiZ0_];
		[enc setBytes:&uc length:sizeof( uc ) atIndex:0];
		[enc setBuffer:visBufferBuf_ offset:0 atIndex:1];
		[enc setTexture:hiZMipViews_[0] atIndex:0];
		[enc dispatchThreadgroups:MTLSizeMake( ( uc.hiZDims.x + 15u ) / 16u, ( uc.hiZDims.y + 15u ) / 16u, 1u )
			threadsPerThreadgroup:MTLSizeMake( 16u, 16u, 1u )];

		[enc setComputePipelineState:psoDownsampleHiZ_];
		uint32_t mw = uc.hiZDims.x;
		uint32_t mh = uc.hiZDims.y;
		for ( uint32_t m = 1u; m < hiZMipCount_; ++m ) {
			mw = std::max( mw >> 1u, 1u );
			mh = std::max( mh >> 1u, 1u );
			[enc memoryBarrierWithScope:MTLBarrierScopeTextures];
			[enc setTexture:hiZMipViews_[m - 1u] atIndex:0];
			[enc setTexture:hiZMipViews_[m] atIndex:1];
			[enc dispatchThreadgroups:MTLSizeMake( ( mw + 15u ) / 16u, ( mh + 15u ) / 16u, 1u )
				threadsPerThreadgroup:MTLSizeMake( 16u, 16u, 1u )];
		}
	}

	void encodeClassifyMaterialTilesOn( id<MTLComputeCommandEncoder> enc,
										const VisBufferUniforms& u ) const noexcept {
		if ( meshletsBuf_ == nil ) {
			return;
		}
		const VisBufferUniforms uc = clampUniformsToCapacity( u );
		[enc setComputePipelineState:psoClassifyTiles_];
		[enc setBytes:&uc length:sizeof( uc ) atIndex:0];
		[enc setBuffer:visBufferBuf_ offset:0 atIndex:1];
		[enc setBuffer:meshletsBuf_ offset:0 atIndex:2];
		[enc setBuffer:tileBinsBuf_ offset:0 atIndex:3];
		[enc setBuffer:tileBinCountBuf_ offset:0 atIndex:4];
		[enc setBuffer:countersBuf_ offset:0 atIndex:5];
		[enc setBuffer:overflowCountersBuf_ offset:0 atIndex:6];
		[enc setBuffer:effectiveInstancesBuf() offset:0 atIndex:7];
		[enc setBuffer:effectiveMeshletInstIdsBuf() offset:0 atIndex:8];
		[enc dispatchThreadgroups:MTLSizeMake( uc.tilesX, uc.tilesY, 1u )
			threadsPerThreadgroup:MTLSizeMake( uc.tileSizePx, uc.tileSizePx, 1u )];
	}

	void encodeShadeDeferredMaterialTilesOn( id<MTLComputeCommandEncoder> enc, const VisBufferUniforms& u,
											 id<MTLTexture> outColorTex ) const noexcept {
		if ( meshletsBuf_ == nil || outColorTex == nil ) {
			return;
		}
		const VisBufferUniforms uc = clampUniformsToCapacity( u );
		[enc setComputePipelineState:psoShadeTiles_];
		[enc setBytes:&uc length:sizeof( uc ) atIndex:0];
		[enc setBuffer:visBufferBuf_ offset:0 atIndex:1];
		[enc setBuffer:meshletsBuf_ offset:0 atIndex:2];
		[enc setBuffer:verticesBuf_ offset:0 atIndex:3];
		[enc setBuffer:localIndicesBuf_ offset:0 atIndex:4];
		[enc setBuffer:effectiveMaterialsBuf() offset:0 atIndex:5];
		[enc setBuffer:tileBinsBuf_ offset:0 atIndex:6];
		[enc setBuffer:tileBinCountBuf_ offset:0 atIndex:7];
		[enc setBuffer:effectiveInstancesBuf() offset:0 atIndex:8];
		[enc setBuffer:effectiveMeshletInstIdsBuf() offset:0 atIndex:9];
		[enc setTexture:outColorTex atIndex:0];
		[enc setTexture:effectiveAlbedoTexArray() atIndex:1];
		[enc dispatchThreadgroupsWithIndirectBuffer:shadeDispatchArgsBuf_
							   indirectBufferOffset:0
							  threadsPerThreadgroup:MTLSizeMake( uc.tileSizePx, uc.tileSizePx, 1u )];
	}

	void encodeShadeOverflowFallbackOn( id<MTLComputeCommandEncoder> enc, const VisBufferUniforms& u,
										id<MTLTexture> outColorTex ) const noexcept {
		if ( meshletsBuf_ == nil || outColorTex == nil || psoShadeOverflow_ == nil ) {
			return;
		}
		const VisBufferUniforms uc = clampUniformsToCapacity( u );
		[enc setComputePipelineState:psoShadeOverflow_];
		[enc setBytes:&uc length:sizeof( uc ) atIndex:0];
		[enc setBuffer:visBufferBuf_ offset:0 atIndex:1];
		[enc setBuffer:meshletsBuf_ offset:0 atIndex:2];
		[enc setBuffer:verticesBuf_ offset:0 atIndex:3];
		[enc setBuffer:localIndicesBuf_ offset:0 atIndex:4];
		[enc setBuffer:effectiveMaterialsBuf() offset:0 atIndex:5];
		[enc setBuffer:effectiveInstancesBuf() offset:0 atIndex:6];
		[enc setBuffer:effectiveMeshletInstIdsBuf() offset:0 atIndex:7];
		[enc setTexture:outColorTex atIndex:0];
		[enc setTexture:effectiveAlbedoTexArray() atIndex:1];
		[enc dispatchThreadgroupsWithIndirectBuffer:overflowShadeDispatchArgsBuf_
							   indirectBufferOffset:0
							  threadsPerThreadgroup:MTLSizeMake( uc.tileSizePx, uc.tileSizePx, 1u )];
	}

	void encodeClearFrameAttachmentsOn( id<MTLComputeCommandEncoder> enc, const VisBufferUniforms& u,
										id<MTLTexture> outDepthTex, id<MTLTexture> outGBufATex,
										id<MTLTexture> outGBufBTex,
										id<MTLTexture> outMotionTex ) const noexcept {
		if ( psoClearFrameAttachments_ == nil || outDepthTex == nil || outGBufATex == nil || outGBufBTex == nil ||
			 outMotionTex == nil ) {
			return;
		}
		const VisBufferUniforms uc = clampUniformsToCapacity( u );
		const uint32_t clearW = std::max<uint32_t>( uc.viewportDims.x, static_cast<uint32_t>( outDepthTex.width ) );
		const uint32_t clearH = std::max<uint32_t>( uc.viewportDims.y, static_cast<uint32_t>( outDepthTex.height ) );
		[enc setComputePipelineState:psoClearFrameAttachments_];
		[enc setBytes:&uc length:sizeof( uc ) atIndex:0];
		[enc setBuffer:visBufferBuf_ offset:0 atIndex:1];
		[enc setBuffer:countersBuf_ offset:0 atIndex:2];
		[enc setBuffer:postPassCountBuf_ offset:0 atIndex:3];
		[enc setBuffer:tileBinCountBuf_ offset:0 atIndex:4];
		[enc setBuffer:activeRangeBuf_ offset:0 atIndex:5];
		[enc setBuffer:overflowCountersBuf_ offset:0 atIndex:6];
		[enc setBuffer:queueCursorsBuf_ offset:0 atIndex:7];
		[enc setTexture:outDepthTex atIndex:0];
		[enc setTexture:outGBufATex atIndex:1];
		[enc setTexture:outGBufBTex atIndex:2];
		[enc setTexture:outMotionTex atIndex:3];
		[enc dispatchThreadgroups:MTLSizeMake( ( clearW + 15u ) / 16u, ( clearH + 15u ) / 16u, 1u )
			threadsPerThreadgroup:MTLSizeMake( 16u, 16u, 1u )];
	}

	void encodeResolveGBufTilesOn( id<MTLComputeCommandEncoder> enc, const VisBufferUniforms& u,
								   id<MTLTexture> outDepthTex, id<MTLTexture> outGBufATex,
								   id<MTLTexture> outGBufBTex, id<MTLTexture> outMotionTex ) const noexcept {
		if ( meshletsBuf_ == nil || psoResolveGBufTiles_ == nil || outDepthTex == nil || outGBufATex == nil ||
			 outGBufBTex == nil || outMotionTex == nil ) {
			return;
		}
		const VisBufferUniforms uc = clampUniformsToCapacity( u );
		[enc setComputePipelineState:psoResolveGBufTiles_];
		[enc setBytes:&uc length:sizeof( uc ) atIndex:0];
		[enc setBuffer:visBufferBuf_ offset:0 atIndex:1];
		[enc setBuffer:meshletsBuf_ offset:0 atIndex:2];
		[enc setBuffer:verticesBuf_ offset:0 atIndex:3];
		[enc setBuffer:localIndicesBuf_ offset:0 atIndex:4];
		[enc setBuffer:effectiveMaterialsBuf() offset:0 atIndex:5];
		[enc setBuffer:tileBinsBuf_ offset:0 atIndex:6];
		[enc setBuffer:tileBinCountBuf_ offset:0 atIndex:7];
		[enc setBuffer:effectiveInstancesBuf() offset:0 atIndex:8];
		[enc setBuffer:effectiveMeshletInstIdsBuf() offset:0 atIndex:9];
		[enc setTexture:outDepthTex atIndex:0];
		[enc setTexture:outGBufATex atIndex:1];
		[enc setTexture:outGBufBTex atIndex:2];
		[enc setTexture:outMotionTex atIndex:3];
		[enc setTexture:effectiveAlbedoTexArray() atIndex:4];
		[enc dispatchThreadgroupsWithIndirectBuffer:shadeDispatchArgsBuf_
							   indirectBufferOffset:0
							  threadsPerThreadgroup:MTLSizeMake( uc.tileSizePx, uc.tileSizePx, 1u )];
	}

	void encodeResolveGBufOverflowOn( id<MTLComputeCommandEncoder> enc, const VisBufferUniforms& u,
									  id<MTLTexture> outDepthTex, id<MTLTexture> outGBufATex,
									  id<MTLTexture> outGBufBTex, id<MTLTexture> outMotionTex ) const noexcept {
		if ( meshletsBuf_ == nil || psoResolveGBufOverflow_ == nil || outDepthTex == nil || outGBufATex == nil ||
			 outGBufBTex == nil || outMotionTex == nil ) {
			return;
		}
		const VisBufferUniforms uc = clampUniformsToCapacity( u );
		[enc setComputePipelineState:psoResolveGBufOverflow_];
		[enc setBytes:&uc length:sizeof( uc ) atIndex:0];
		[enc setBuffer:visBufferBuf_ offset:0 atIndex:1];
		[enc setBuffer:meshletsBuf_ offset:0 atIndex:2];
		[enc setBuffer:verticesBuf_ offset:0 atIndex:3];
		[enc setBuffer:localIndicesBuf_ offset:0 atIndex:4];
		[enc setBuffer:effectiveMaterialsBuf() offset:0 atIndex:5];
		[enc setBuffer:effectiveInstancesBuf() offset:0 atIndex:6];
		[enc setBuffer:effectiveMeshletInstIdsBuf() offset:0 atIndex:7];
		[enc setTexture:outDepthTex atIndex:0];
		[enc setTexture:outGBufATex atIndex:1];
		[enc setTexture:outGBufBTex atIndex:2];
		[enc setTexture:outMotionTex atIndex:3];
		[enc setTexture:effectiveAlbedoTexArray() atIndex:4];
		[enc dispatchThreadgroupsWithIndirectBuffer:overflowShadeDispatchArgsBuf_
							   indirectBufferOffset:0
							  threadsPerThreadgroup:MTLSizeMake( uc.tileSizePx, uc.tileSizePx, 1u )];
	}

public:
	VisBufferHybridPipeline() = default;
	VisBufferHybridPipeline( const VisBufferHybridPipeline& ) = delete;
	VisBufferHybridPipeline& operator=( const VisBufferHybridPipeline& ) = delete;

	void initialize( id<MTLDevice> device, const BindlessResidencyAndVisBufferConfig& cfg,
					 const char* headerPath = "OrraMetal/Engine/Render/Frontier/BindlessResidencyAndVisBuffer.h",
					 const char* metalPath =
						 "OrraMetal/Engine/Render/Frontier/BindlessResidencyAndVisBuffer.metal" ) {
		releaseMetalResources();
		cfg_ = cfg;
		device_ = nil;
		initialized_ = false;
		pipelineVramBytes_ = 0u;
		internalW_ = 0u;
		internalH_ = 0u;
		hiZMipCount_ = 0u;
		effectiveMaxTileBins_ = 0u;

		if ( !cfg.enabled ) {
			// Zero-cost disabled path: release any previously allocated GPU buffers/textures/PSOs!
			residency_.initializeMetal( nil, cfg );
			initialized_ = true;
			return;
		}

		device_ = device;
		requireOk( device != nil, "VisBufferHybridPipeline requires a valid MTLDevice" );
		if ( @available( macOS 13.0, * ) ) {
			requireOk( [device_ supportsFamily:MTLGPUFamilyMetal3] || [device_ supportsFamily:MTLGPUFamilyApple7],
					   "VisBufferHybridPipeline requires Metal 3 / Apple7+ GPU family for 64-bit atomic_max" );
		}
		requireOk( residency_.initializeMetal( device, cfg ), "Failed to initialize BindlessResidencyManager" );

		const std::string combined = readSourceFile( headerPath ) + readSourceFile( metalPath );
		MTLCompileOptions* opts = [MTLCompileOptions new];
		if ( @available( macOS 14.0, * ) ) {
			opts.languageVersion = MTLLanguageVersion3_1;
		}
#if defined( __MAC_15_0 )
		if ( @available( macOS 15.0, * ) ) {
			opts.mathMode = MTLMathModeSafe;
			opts.mathFloatingPointFunctions = MTLMathFloatingPointFunctionsFast;
		}
#endif
		NSError* err = nil;
		library_ = [device_ newLibraryWithSource:[NSString stringWithUTF8String:combined.c_str()]
										 options:opts
										   error:&err];
		requireOk( library_ != nil, "Failed to compile BindlessResidencyAndVisBuffer.metal", err );

		psoClear_ = buildComputePso( @"visClearPassState" );
		psoCullRoute_ = buildComputePso( @"visCullAndRouteMeshlets" );
		psoBuildIndirect_ = buildComputePso( @"visBuildIndirectArgs" );
		psoSwRaster_ = buildComputePso( @"visSwRasterizeTriangles" );
		psoBuildHiZ0_ = buildComputePso( @"visBuildHiZMip0" );
		psoDownsampleHiZ_ = buildComputePso( @"visDownsampleHiZMip" );
		psoClassifyTiles_ = buildComputePso( @"visClassifyMaterialTiles" );
		psoShadeTiles_ = buildComputePso( @"visShadeDeferredMaterialTile" );
		psoShadeOverflow_ = buildComputePso( @"visShadeOverflowFallback" );
		psoClearFrameAttachments_ = buildComputePso( @"visClearFrameAttachments" );
		psoResolveGBufTiles_ = buildComputePso( @"visResolveGBufferAndMotionTile" );
		psoResolveGBufOverflow_ = buildComputePso( @"visResolveGBufferAndMotionOverflow" );
		psoBindSceneInstances_ = buildComputePso( @"visBindSceneInstances" );
		psoBindSceneMaterials_ = buildComputePso( @"visBindSceneMaterials" );
		psoBindSceneRemap_ = buildComputePso( @"visBindSceneRemap" );

		// Directional Raster Shadow Map Pipeline for VisBuffer meshlets (100% independent of HW RT!)
		{
			id<MTLFunction> svFn = [library_ newFunctionWithName:@"visMeshletShadowVertex"];
			if ( svFn != nil ) {
				MTLRenderPipelineDescriptor* sd = [MTLRenderPipelineDescriptor new];
				sd.label = @"OrraFrontier.VisBufferShadowDepthPipe";
				sd.vertexFunction = svFn;
				sd.fragmentFunction = nil;
				sd.depthAttachmentPixelFormat = MTLPixelFormatDepth32Float;
				psoShadowDepth_ = [device_ newRenderPipelineStateWithDescriptor:sd error:&err];
				requireOk( psoShadowDepth_ != nil, "Failed to compile VisBuffer directional shadow depth PSO", err );
			}
		}

		// Metal 3.1 Hardware Object + Mesh + Fragment VisBuffer Pipeline.
		if ( @available( macOS 13.0, * ) ) {
			id<MTLFunction> objFn = [library_ newFunctionWithName:@"visObjectStage"];
			id<MTLFunction> meshFn = [library_ newFunctionWithName:@"visMeshStage"];
			id<MTLFunction> fragFn = [library_ newFunctionWithName:@"visMeshFragmentStage"];
			if ( objFn != nil && meshFn != nil && fragFn != nil ) {
				MTLMeshRenderPipelineDescriptor* md = [MTLMeshRenderPipelineDescriptor new];
				md.label = @"OrraFrontier.VisBufferHwMeshPipe";
				md.objectFunction = objFn;
				md.meshFunction = meshFn;
				md.fragmentFunction = fragFn;
				md.maxTotalThreadsPerObjectThreadgroup = 32u;
				md.maxTotalThreadsPerMeshThreadgroup = 64u;
				md.maxTotalThreadgroupsPerMeshGrid = 32u;
				md.objectThreadgroupSizeIsMultipleOfThreadExecutionWidth = YES;
				md.meshThreadgroupSizeIsMultipleOfThreadExecutionWidth = YES;
				md.rasterSampleCount = 1u;
				md.depthAttachmentPixelFormat = MTLPixelFormatDepth32Float;
				md.colorAttachments[0].pixelFormat = MTLPixelFormatInvalid;
				psoHwMesh_ = [device_ newRenderPipelineStateWithMeshDescriptor:md
																	   options:MTLPipelineOptionNone
																	reflection:nil
																		 error:&err];
				requireOk( psoHwMesh_ != nil, "Failed to compile VisBuffer HW Object/Mesh PSO", err );
			}
		}

		MTLDepthStencilDescriptor* ds = [MTLDepthStencilDescriptor new];
		ds.depthCompareFunction = MTLCompareFunctionGreaterEqual; // Reversed-Z!
		ds.depthWriteEnabled = YES;
		hwDepthStencilState_ = [device_ newDepthStencilStateWithDescriptor:ds];
		requireOk( hwDepthStencilState_ != nil, "Failed to create Reversed-Z depth stencil state" );
		clearAttachFence_ = [device_ newFence];
		requireOk( clearAttachFence_ != nil, "Failed to create VisBuffer attachment clear fence" );
		handoffFence_ = [device_ newFence];
		requireOk( handoffFence_ != nil, "Failed to create VisBuffer material handoff fence" );

		// Allocate core VisBuffer, Hi-Z, queues, bins, and memoryless HW depth attachment.
		internalW_ = cfg.internalVisWidth();
		internalH_ = cfg.internalVisHeight();
		hiZMipCount_ = cfg.effectiveHiZMipCount();
		effectiveMaxTileBins_ = cfg.effectiveMaxTileBins();

		const size_t visBytes =
			static_cast<size_t>( internalW_ ) * static_cast<size_t>( internalH_ ) * sizeof( uint64_t );
		visBufferBuf_ = makeSharedBuf( visBytes, @"OrraFrontier.VisBuffer64" );

		// R32Float Hi-Z pyramid + per-mip texture views
		{
			MTLTextureDescriptor* td =
				[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatR32Float
																   width:cfg.hizWidth
																  height:cfg.hizHeight
															   mipmapped:YES];
			td.mipmapLevelCount = hiZMipCount_;
			td.storageMode = MTLStorageModePrivate;
			td.usage = MTLTextureUsageShaderRead | MTLTextureUsageShaderWrite;
			hiZTex_ = [device_ newTextureWithDescriptor:td];
			requireOk( hiZTex_ != nil, "Failed to allocate VisBuffer Hi-Z pyramid texture" );
			hiZTex_.label = @"OrraFrontier.HiZPyramid";
			for ( uint32_t m = 0u; m < hiZMipCount_; ++m ) {
				hiZMipViews_[m] = [hiZTex_ newTextureViewWithPixelFormat:MTLPixelFormatR32Float
															 textureType:MTLTextureType2D
																  levels:NSMakeRange( m, 1u )
																  slices:NSMakeRange( 0u, 1u )];
			}

			MTLTextureDescriptor* dd =
				[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatR32Float
																   width:1u
																  height:1u
															   mipmapped:NO];
			dd.storageMode = MTLStorageModeShared;
			dd.usage = MTLTextureUsageShaderRead;
			dummyHiZTex_ = [device_ newTextureWithDescriptor:dd];
			const float zero = 0.0f;
			[dummyHiZTex_ replaceRegion:MTLRegionMake2D( 0u, 0u, 1u, 1u )
							mipmapLevel:0u
							  withBytes:&zero
							bytesPerRow:sizeof( float )];
		}

		// Zero-VRAM Apple Silicon TBDR Memoryless Depth32Float for HW mesh Early-Z!
		{
			MTLTextureDescriptor* depthDesc =
				[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatDepth32Float
																   width:internalW_
																  height:internalH_
															   mipmapped:NO];
			depthDesc.storageMode = MTLStorageModeMemoryless;
			depthDesc.usage = MTLTextureUsageRenderTarget;
			hwDepthMemorylessTex_ = [device_ newTextureWithDescriptor:depthDesc];
			requireOk( hwDepthMemorylessTex_ != nil, "Failed to allocate memoryless HW depth texture" );

			hwRenderPassDesc_ = [MTLRenderPassDescriptor new];
			hwRenderPassDesc_.depthAttachment.texture = hwDepthMemorylessTex_;
			hwRenderPassDesc_.depthAttachment.loadAction = MTLLoadActionClear;
			hwRenderPassDesc_.depthAttachment.clearDepth = 0.0; // Reversed-Z far plane
			hwRenderPassDesc_.depthAttachment.storeAction = MTLStoreActionDontCare;
		}

		// GPU-only queues, active ranges, cursors & indirect args live in StorageModePrivate for peak
		// Apple Silicon GPU bandwidth; CPU-inspected views & telemetry remain Shared (zero-alloc readback).
		swMeshletQueueBuf_ =
			makePrivateBuf( static_cast<size_t>( cfg.maxMeshlets ) * sizeof( uint32_t ), @"OrraFrontier.SwQueue" );
		hwMeshletQueueBuf_ =
			makePrivateBuf( static_cast<size_t>( cfg.maxMeshlets ) * sizeof( uint32_t ), @"OrraFrontier.HwQueue" );
		postPassQueueBuf_ = makePrivateBuf( static_cast<size_t>( cfg.maxMeshlets ) * sizeof( uint32_t ),
											@"OrraFrontier.PostPassQueue" );
		tileBinsBuf_ = makeSharedBuf( static_cast<size_t>( effectiveMaxTileBins_ ) * sizeof( MaterialTileBinGpu ),
									  @"OrraFrontier.MaterialTileBins" );
		countersBuf_ = makeSharedBuf( sizeof( VisBufferDrawRouteCounters ), @"OrraFrontier.Counters" );
		overflowCountersBuf_ =
			makeSharedBuf( sizeof( VisBufferOverflowCounters ), @"OrraFrontier.OverflowCounters" );
		postPassCountBuf_ = makeSharedBuf( sizeof( uint32_t ), @"OrraFrontier.PostPassCount" );
		tileBinCountBuf_ = makeSharedBuf( sizeof( uint32_t ), @"OrraFrontier.TileBinCount" );
		activeRangeBuf_ = makePrivateBuf( sizeof( VisActiveRangeGpu ), @"OrraFrontier.ActiveRange" );
		queueCursorsBuf_ = makePrivateBuf( sizeof( VisQueueCursorsGpu ), @"OrraFrontier.QueueCursors" );
		swDispatchArgsBuf_ = makePrivateBuf( sizeof( VisBufferDispatchArgsGpu ), @"OrraFrontier.SwDispatchArgs" );
		hwDispatchArgsBuf_ = makePrivateBuf( sizeof( VisBufferDispatchArgsGpu ), @"OrraFrontier.HwDispatchArgs" );
		postPassDispatchArgsBuf_ =
			makePrivateBuf( sizeof( VisBufferDispatchArgsGpu ), @"OrraFrontier.PostDispatchArgs" );
		shadeDispatchArgsBuf_ =
			makePrivateBuf( sizeof( VisBufferDispatchArgsGpu ), @"OrraFrontier.ShadeDispatchArgs" );
		overflowShadeDispatchArgsBuf_ =
			makePrivateBuf( sizeof( VisBufferDispatchArgsGpu ), @"OrraFrontier.OverflowShadeDispatchArgs" );

		// Allocate safe 1-entry fallback buffers & 1x1x1 white albedo texture array for untextured / non-instanced scenes.
		dummyInstancesBuf_ = makeSharedBuf( sizeof( VisBufferInstanceGpu ), @"OrraFrontier.DummyInstances" );
		{
			VisBufferInstanceGpu ident{};
			ident.worldFromLocal = matrix_identity_float4x4;
			ident.prevWorldFromLocal = matrix_identity_float4x4;
			ident.materialSlotOverride = 0xFFFFFFFFu;
			ident.flags = kVisInstFlagActive;
			std::memcpy( dummyInstancesBuf_.contents, &ident, sizeof( ident ) );
		}
		dummyMeshletInstIdsBuf_ = makeSharedBuf( sizeof( uint32_t ), @"OrraFrontier.DummyMeshletInstIds" );
		{
			MTLTextureDescriptor* td =
				[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA8Unorm
																   width:1u
																  height:1u
															   mipmapped:NO];
			td.textureType = MTLTextureType2DArray;
			td.arrayLength = 1u;
			td.storageMode = MTLStorageModeShared;
			td.usage = MTLTextureUsageShaderRead;
			dummyAlbedoTexArray_ = [device_ newTextureWithDescriptor:td];
			requireOk( dummyAlbedoTexArray_ != nil, "Failed to allocate VisBuffer fallback albedo texture array" );
			const uint8_t white[4] = { 255u, 255u, 255u, 255u };
			[dummyAlbedoTexArray_ replaceRegion:MTLRegionMake2D( 0u, 0u, 1u, 1u )
									mipmapLevel:0u
										  slice:0u
									  withBytes:white
									bytesPerRow:4u
								  bytesPerImage:4u];
		}

		// Register core working buffers in unified bindless residency set!
		(void)residency_.registerMetalBuffer( visBufferBuf_, sizeof( uint64_t ),
											  kBindlessFlagReadOnly | kBindlessFlagWriteable );
		(void)residency_.registerMetalTexture( hiZTex_, kBindlessFlagReadOnly | kBindlessFlagWriteable );
		(void)residency_.registerMetalBuffer( swMeshletQueueBuf_, sizeof( uint32_t ), kBindlessFlagReadOnly );
		(void)residency_.registerMetalBuffer( hwMeshletQueueBuf_, sizeof( uint32_t ), kBindlessFlagReadOnly );
		(void)residency_.registerMetalBuffer( tileBinsBuf_, sizeof( MaterialTileBinGpu ), kBindlessFlagReadOnly );
		residency_.commitResidency();

		pipelineVramBytes_ = cfg.estimatePipelineVramBytes();
		initialized_ = true;
	}

	void attachResidencyToQueue( id<MTLCommandQueue> queue ) noexcept {
		residency_.attachToCommandQueue( queue );
	}

	void detachResidencyFromQueue( id<MTLCommandQueue> queue ) noexcept {
		residency_.detachFromCommandQueue( queue );
	}

	void uploadScene( std::span<const VisBufferMeshletGpu> meshlets,
					  std::span<const VisBufferVertexGpu> vertices, std::span<const uint8_t> localIndices,
					  std::span<const VisBufferMaterialGpu> materials ) {
		if ( !initialized_ || !cfg_.enabled ) {
			return;
		}
		requireOk( meshlets.size() <= cfg_.maxMeshlets, "Scene meshlets exceed configured max_meshlets" );
		requireOk( meshlets.size() <= static_cast<size_t>( kVisClusterIdMask + 1u ),
				   "Scene meshlets exceed 20-bit VisBuffer clusterId ABI ceiling (1,048,576)" );
		for ( const auto& m : meshlets ) {
			requireOk( m.clusterId <= kVisClusterIdMask, "Meshlet clusterId exceeds 20-bit VisBuffer key mask" );
		}
		requireOk( vertices.size() <= cfg_.maxVertices, "Scene vertices exceed configured max_vertices" );
		requireOk( localIndices.size() <= cfg_.maxLocalIndices,
				   "Scene local indices exceed configured max_local_indices" );
		requireOk( materials.size() <= cfg_.maxMaterials, "Scene materials exceed configured max_materials" );

		auto ensureAndCopy = [&]( __strong id<MTLBuffer>& buf, BindlessHandle& handle, const void* src,
								  size_t bytes, NSString* label ) {
			const size_t req = std::max<size_t>( bytes, 16u );
			if ( buf == nil || buf.length < req ) {
				if ( bindlessHandleIsValid( handle ) ) {
					(void)residency_.releaseMetal( handle );
					handle = bindlessNullHandle();
				}
				buf = makeSharedBuf( req, label );
				handle = residency_.registerMetalBuffer( buf, 0u, kBindlessFlagReadOnly );
			}
			if ( src != nullptr && bytes > 0u ) {
				std::memcpy( buf.contents, src, bytes );
			}
		};

		ensureAndCopy( meshletsBuf_, meshletsHandle_, meshlets.data(),
					   meshlets.size() * sizeof( VisBufferMeshletGpu ), @"OrraFrontier.SceneMeshlets" );
		ensureAndCopy( verticesBuf_, verticesHandle_, vertices.data(),
					   vertices.size() * sizeof( VisBufferVertexGpu ), @"OrraFrontier.SceneVertices" );
		ensureAndCopy( localIndicesBuf_, localIndicesHandle_, localIndices.data(),
					   localIndices.size() * sizeof( uint8_t ), @"OrraFrontier.SceneLocalIndices" );
		ensureAndCopy( materialsBuf_, materialsHandle_, materials.data(),
					   materials.size() * sizeof( VisBufferMaterialGpu ), @"OrraFrontier.SceneMaterials" );
		uploadedClusterCount_ = static_cast<uint32_t>( meshlets.size() );
		uploadedMaterialCount_ = static_cast<uint32_t>( materials.size() );
		residency_.commitResidency();
	}

	void uploadInstances( std::span<const VisBufferInstanceGpu> instances,
						  std::span<const uint32_t> meshletInstanceIds ) {
		if ( !initialized_ || !cfg_.enabled ) {
			return;
		}
		if ( instances.empty() || meshletInstanceIds.empty() ) {
			uploadedInstanceCount_ = 0u;
			return;
		}
		auto ensureAndCopy = [&]( __strong id<MTLBuffer>& buf, BindlessHandle& handle, const void* src,
								  size_t bytes, NSString* label ) {
			const size_t req = std::max<size_t>( bytes, 16u );
			if ( buf == nil || buf.length < req ) {
				if ( bindlessHandleIsValid( handle ) ) {
					(void)residency_.releaseMetal( handle );
					handle = bindlessNullHandle();
				}
				buf = makeSharedBuf( req, label );
				handle = residency_.registerMetalBuffer( buf, 0u, kBindlessFlagReadOnly );
			}
			if ( src != nullptr && bytes > 0u ) {
				std::memcpy( buf.contents, src, bytes );
			}
		};
		ensureAndCopy( instancesBuf_, instancesHandle_, instances.data(),
					   instances.size() * sizeof( VisBufferInstanceGpu ), @"OrraFrontier.SceneInstances" );
		ensureAndCopy( meshletInstIdsBuf_, meshletInstIdsHandle_, meshletInstanceIds.data(),
					   meshletInstanceIds.size() * sizeof( uint32_t ), @"OrraFrontier.MeshletInstanceIds" );
		uploadedInstanceCount_ = static_cast<uint32_t>( instances.size() );
		residency_.commitResidency();
	}

	void setAlbedoTextureArray( id<MTLTexture> texArray ) noexcept { albedoTexArray_ = texArray; }

	void clearCanonicalSceneBinding() noexcept {
		useSceneBoundInstances_ = false;
		useSceneBoundMaterials_ = false;
		useSceneBoundRemap_ = false;
		sceneBoundInstanceCount_ = 0u;
		sceneBoundMaterialCount_ = 0u;
	}

	// Binds canonical GpuScene-owned instances, materials, and culled cluster remap directly on the GPU
	// so VisBuffer shading & culling consume live ECS transforms/materials instead of stale private copies!
	void encodeBindCanonicalSceneTables( id<MTLCommandBuffer> cmd, id<MTLBuffer> sceneInstBuf, uint64_t sceneInstOff,
										 uint32_t sceneInstCount, id<MTLBuffer> sceneMatBuf, uint64_t sceneMatOff,
										 uint32_t sceneMatCount, id<MTLBuffer> sceneRemapBuf,
										 id<MTLBuffer> sceneCountersBuf ) noexcept {
		clearCanonicalSceneBinding();
		if ( !initialized_ || !cfg_.enabled || cmd == nil ) {
			return;
		}
		const bool bindInst = ( sceneInstBuf != nil && sceneInstCount > 0u && psoBindSceneInstances_ != nil );
		const bool bindMat = ( sceneMatBuf != nil && sceneMatCount > 0u && psoBindSceneMaterials_ != nil );
		const bool bindRemap =
			( bindInst && sceneRemapBuf != nil && uploadedClusterCount_ > 0u && psoBindSceneRemap_ != nil );
		if ( !bindInst && !bindMat ) {
			return;
		}
		auto ensurePriv = [&]( __strong id<MTLBuffer>& dst, size_t bytes, NSString* label ) noexcept -> bool {
			const size_t req = std::max<size_t>( bytes, 16u );
			if ( dst == nil || dst.length < req ) {
				dst = [device_ newBufferWithLength:req options:MTLResourceStorageModePrivate];
				if ( dst == nil ) {
					return false;
				}
				dst.label = label;
			}
			return true;
		};
		if ( bindInst ) {
			if ( !ensurePriv( sceneBoundInstancesBuf_,
							  static_cast<size_t>( sceneInstCount ) * sizeof( VisBufferInstanceGpu ),
							  @"OrraFrontier.SceneBoundInstances" ) ) {
				return;
			}
		}
		if ( bindMat ) {
			if ( !ensurePriv( sceneBoundMaterialsBuf_,
							  static_cast<size_t>( sceneMatCount ) * sizeof( VisBufferMaterialGpu ),
							  @"OrraFrontier.SceneBoundMaterials" ) ) {
				return;
			}
		}
		if ( bindRemap ) {
			if ( !ensurePriv( sceneBoundMeshletInstIdsBuf_,
							  static_cast<size_t>( uploadedClusterCount_ ) * sizeof( uint32_t ),
							  @"OrraFrontier.SceneBoundMeshletInstIds" ) ) {
				return;
			}
		}

		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		if ( enc == nil ) {
			return;
		}
		enc.label = @"OrraFrontier.VisBindCanonicalSceneTables";
		VisSceneTableBindUniforms bu{};
		bu.sceneInstanceCount = sceneInstCount;
		bu.sceneMaterialCount = sceneMatCount;
		bu.clusterCount = uploadedClusterCount_;
		bu.remapEntryLimit =
			( sceneRemapBuf != nil )
				? static_cast<uint32_t>( static_cast<size_t>( sceneRemapBuf.length ) / sizeof( VisSceneClusterRemapAbi ) )
				: 0u;
		bu.hasSceneInstances = bindInst ? 1u : 0u;
		bu.hasSceneMaterials = bindMat ? 1u : 0u;
		bu.hasSceneRemap = bindRemap ? 1u : 0u;
		bu.hasSceneCounters = ( sceneCountersBuf != nil ) ? 1u : 0u;

		if ( bindInst ) {
			[enc setComputePipelineState:psoBindSceneInstances_];
			[enc setBytes:&bu length:sizeof( bu ) atIndex:0];
			[enc setBuffer:sceneInstBuf offset:static_cast<NSUInteger>( sceneInstOff ) atIndex:1];
			[enc setBuffer:sceneBoundInstancesBuf_ offset:0 atIndex:2];
			[enc dispatchThreads:MTLSizeMake( sceneInstCount, 1u, 1u )
				threadsPerThreadgroup:MTLSizeMake( std::min<NSUInteger>( 64u, sceneInstCount ), 1u, 1u )];
			useSceneBoundInstances_ = true;
			sceneBoundInstanceCount_ = sceneInstCount;
		}
		if ( bindMat ) {
			[enc setComputePipelineState:psoBindSceneMaterials_];
			[enc setBytes:&bu length:sizeof( bu ) atIndex:0];
			[enc setBuffer:sceneMatBuf offset:static_cast<NSUInteger>( sceneMatOff ) atIndex:1];
			[enc setBuffer:sceneBoundMaterialsBuf_ offset:0 atIndex:2];
			[enc dispatchThreads:MTLSizeMake( sceneMatCount, 1u, 1u )
				threadsPerThreadgroup:MTLSizeMake( std::min<NSUInteger>( 64u, sceneMatCount ), 1u, 1u )];
			useSceneBoundMaterials_ = true;
			sceneBoundMaterialCount_ = sceneMatCount;
		}
		if ( bindRemap ) {
			[enc setComputePipelineState:psoBindSceneRemap_];
			[enc setBytes:&bu length:sizeof( bu ) atIndex:0];
			[enc setBuffer:sceneRemapBuf offset:0 atIndex:1];
			[enc setBuffer:( sceneCountersBuf != nil ? sceneCountersBuf : dummyMeshletInstIdsBuf_ )
					offset:0
				   atIndex:2];
			[enc setBuffer:sceneBoundMeshletInstIdsBuf_ offset:0 atIndex:3];
			[enc dispatchThreads:MTLSizeMake( uploadedClusterCount_, 1u, 1u )
				threadsPerThreadgroup:MTLSizeMake( std::min<NSUInteger>( 64u, uploadedClusterCount_ ), 1u, 1u )];
			useSceneBoundRemap_ = true;
		}
		[enc endEncoding];
	}

	// Rasterizes all active VisBuffer meshlets into a Reversed-Z directional shadow map (100% independent of HW RT!).
	[[nodiscard]] id<MTLTexture> encodeMeshletDirectionalShadowMap( id<MTLCommandBuffer> cmd,
																	const simd_float4x4& shadowViewProj,
																	uint32_t shadowMapResolution = 1024u ) noexcept {
		if ( !initialized_ || !cfg_.enabled || cmd == nil || psoShadowDepth_ == nil || hwDepthStencilState_ == nil ||
			 meshletsBuf_ == nil || verticesBuf_ == nil || localIndicesBuf_ == nil || uploadedClusterCount_ == 0u ) {
			return nil;
		}
		const uint32_t res = std::clamp( shadowMapResolution, 256u, 4096u );
		if ( shadowMapTex_ == nil || shadowMapTex_.width != res || shadowMapTex_.height != res ) {
			MTLTextureDescriptor* sd =
				[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatDepth32Float
																   width:res
																  height:res
															   mipmapped:NO];
			sd.storageMode = MTLStorageModePrivate;
			sd.usage = MTLTextureUsageRenderTarget | MTLTextureUsageShaderRead;
			shadowMapTex_ = [device_ newTextureWithDescriptor:sd];
			if ( shadowMapTex_ == nil ) {
				return nil;
			}
			shadowMapTex_.label = @"OrraFrontier.VisBufferDirectionalShadowMap";
		}

		MTLRenderPassDescriptor* rp = [MTLRenderPassDescriptor renderPassDescriptor];
		rp.depthAttachment.texture = shadowMapTex_;
		rp.depthAttachment.loadAction = MTLLoadActionClear;
		rp.depthAttachment.storeAction = MTLStoreActionStore;
		rp.depthAttachment.clearDepth = 0.0; // Reversed-Z far = 0

		id<MTLRenderCommandEncoder> renc = [cmd renderCommandEncoderWithDescriptor:rp];
		if ( renc == nil ) {
			return nil;
		}
		renc.label = @"OrraFrontier.VisBufferShadowDepth";
		[renc setRenderPipelineState:psoShadowDepth_];
		[renc setDepthStencilState:hwDepthStencilState_];
		[renc setCullMode:MTLCullModeNone];
		MTLViewport vp{};
		vp.width = static_cast<double>( res );
		vp.height = static_cast<double>( res );
		vp.znear = 0.0;
		vp.zfar = 1.0;
		[renc setViewport:vp];

		const bool hasInst =
			( useSceneBoundInstances_ && sceneBoundInstancesBuf_ != nil && sceneBoundInstanceCount_ > 0u ) ||
			( instancesBuf_ != nil && meshletInstIdsBuf_ != nil && uploadedInstanceCount_ > 0u );
		VisShadowDepthUniforms su{};
		su.shadowViewProj = shadowViewProj;
		su.clusterCount = uploadedClusterCount_;
		su.maxTrisPerMeshlet = kVisMeshletMaxTris;
		su.hasInstanceTable = hasInst ? 1u : 0u;
		[renc setVertexBytes:&su length:sizeof( su ) atIndex:0];
		[renc setVertexBuffer:meshletsBuf_ offset:0 atIndex:1];
		[renc setVertexBuffer:verticesBuf_ offset:0 atIndex:2];
		[renc setVertexBuffer:localIndicesBuf_ offset:0 atIndex:3];
		[renc setVertexBuffer:effectiveInstancesBuf() offset:0 atIndex:4];
		[renc setVertexBuffer:effectiveMeshletInstIdsBuf() offset:0 atIndex:5];
		[renc drawPrimitives:MTLPrimitiveTypeTriangle
				 vertexStart:0
				 vertexCount:static_cast<NSUInteger>( kVisMeshletMaxTris ) * 3u
			   instanceCount:uploadedClusterCount_];
		[renc endEncoding];
		return shadowMapTex_;
	}

	void encodeClear( id<MTLCommandBuffer> cmd, const VisBufferUniforms& u,
					  id<MTLTexture> outColorTex ) const noexcept {
		if ( !initialized_ || !cfg_.enabled || cmd == nil || outColorTex == nil ) {
			return;
		}
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		if ( enc == nil ) {
			return;
		}
		encodeClearOn( enc, u, outColorTex );
		[enc endEncoding];
	}

	void encodeCullAndRoute( id<MTLCommandBuffer> cmd, const VisBufferUniforms& u,
							 id<MTLTexture> hiZOverride = nil ) noexcept {
		if ( !initialized_ || !cfg_.enabled || cmd == nil || meshletsBuf_ == nil ) {
			return;
		}
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		if ( enc == nil ) {
			return;
		}
		residency_.encodeFallbackResidency( enc );
		encodeCullAndRouteOn( enc, u, hiZOverride );
		[enc endEncoding];
	}

	void encodeBuildIndirectArgs( id<MTLCommandBuffer> cmd, const VisBufferUniforms& u ) const noexcept {
		if ( !initialized_ || !cfg_.enabled || cmd == nil ) {
			return;
		}
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		if ( enc == nil ) {
			return;
		}
		encodeBuildIndirectArgsOn( enc, u );
		[enc endEncoding];
	}

	void encodeSwRasterize( id<MTLCommandBuffer> cmd, const VisBufferUniforms& u ) noexcept {
		if ( !initialized_ || !cfg_.enabled || cmd == nil || meshletsBuf_ == nil ) {
			return;
		}
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		if ( enc == nil ) {
			return;
		}
		residency_.encodeFallbackResidency( enc );
		encodeSwRasterizeOn( enc, u );
		[enc endEncoding];
	}

	void encodeHwMeshRasterize( id<MTLCommandBuffer> cmd, const VisBufferUniforms& u ) noexcept {
		if ( !initialized_ || !cfg_.enabled || cmd == nil || psoHwMesh_ == nil || meshletsBuf_ == nil ) {
			return;
		}
		if ( @available( macOS 13.0, * ) ) {
			const VisBufferUniforms uc = clampUniformsToCapacity( u );
			id<MTLRenderCommandEncoder> enc = [cmd renderCommandEncoderWithDescriptor:hwRenderPassDesc_];
			if ( enc == nil ) {
				return;
			}
			residency_.encodeFallbackResidency( enc );
			[enc setRenderPipelineState:psoHwMesh_];
			[enc setDepthStencilState:hwDepthStencilState_];
			[enc setFrontFacingWinding:MTLWindingCounterClockwise];
			[enc setCullMode:MTLCullModeNone];

			MTLViewport vp{};
			vp.originX = 0.0;
			vp.originY = 0.0;
			vp.width = static_cast<double>( uc.viewportDims.x );
			vp.height = static_cast<double>( uc.viewportDims.y );
			vp.znear = 0.0;
			vp.zfar = 1.0;
			[enc setViewport:vp];

			[enc setObjectBuffer:hwMeshletQueueBuf_ offset:0 atIndex:0];
			[enc setObjectBuffer:meshletsBuf_ offset:0 atIndex:1];
			[enc setObjectBuffer:activeRangeBuf_ offset:0 atIndex:2];
			[enc setObjectBytes:&uc length:sizeof( uc ) atIndex:3];

			[enc setMeshBuffer:meshletsBuf_ offset:0 atIndex:0];
			[enc setMeshBuffer:verticesBuf_ offset:0 atIndex:1];
			[enc setMeshBuffer:localIndicesBuf_ offset:0 atIndex:2];
			[enc setMeshBytes:&uc length:sizeof( uc ) atIndex:3];
			[enc setMeshBuffer:effectiveInstancesBuf() offset:0 atIndex:4];
			[enc setMeshBuffer:effectiveMeshletInstIdsBuf() offset:0 atIndex:5];

			[enc setFragmentBytes:&uc length:sizeof( uc ) atIndex:0];
			[enc setFragmentBuffer:visBufferBuf_ offset:0 atIndex:1];

			[enc drawMeshThreadgroupsWithIndirectBuffer:hwDispatchArgsBuf_
								   indirectBufferOffset:0
							threadsPerObjectThreadgroup:MTLSizeMake( 32u, 1u, 1u )
							  threadsPerMeshThreadgroup:MTLSizeMake( 64u, 1u, 1u )];
			[enc endEncoding];
		}
	}

	void encodeBuildHiZ( id<MTLCommandBuffer> cmd, const VisBufferUniforms& u ) const noexcept {
		if ( !initialized_ || !cfg_.enabled || cmd == nil || hiZTex_ == nil || hiZMipCount_ == 0u ) {
			return;
		}
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		if ( enc == nil ) {
			return;
		}
		encodeBuildHiZOn( enc, u );
		[enc endEncoding];
	}

	void encodeClassifyMaterialTiles( id<MTLCommandBuffer> cmd, const VisBufferUniforms& u ) noexcept {
		if ( !initialized_ || !cfg_.enabled || cmd == nil || meshletsBuf_ == nil ) {
			return;
		}
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		if ( enc == nil ) {
			return;
		}
		residency_.encodeFallbackResidency( enc );
		encodeClassifyMaterialTilesOn( enc, u );
		[enc endEncoding];
	}

	void encodeShadeDeferredMaterialTiles( id<MTLCommandBuffer> cmd, const VisBufferUniforms& u,
										   id<MTLTexture> outColorTex ) noexcept {
		if ( !initialized_ || !cfg_.enabled || cmd == nil || outColorTex == nil || meshletsBuf_ == nil ) {
			return;
		}
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		if ( enc == nil ) {
			return;
		}
		residency_.encodeFallbackResidency( enc );
		VisBufferUniforms uStage = u;
		uStage.passIndex = 2u;
		encodeBuildIndirectArgsOn( enc, uStage );
		[enc memoryBarrierWithScope:MTLBarrierScopeBuffers];
		encodeShadeDeferredMaterialTilesOn( enc, u, outColorTex );
		encodeShadeOverflowFallbackOn( enc, u, outColorTex );
		[enc endEncoding];
	}

	// Complete Fused 2-Pass Hybrid VisBuffer Frame Execution (<= 3 compute encoders total!):
	//   Compute Enc 1: Clear -> Pass 0 Cull/Route -> Indirect Prep -> Pass 0 SW Raster
	//   [Render Enc 1: Pass 0 HW Object/Mesh Raster (if HW mesh enabled)]
	//   Compute Enc 2: Pass 0 Build Hi-Z -> (Pass 1 Cull/Route -> Indirect Prep -> Pass 1 SW Raster)
	//   [Render Enc 2: Pass 1 HW Object/Mesh Raster (if 2-pass & HW mesh enabled)]
	//   Compute Enc 3: (Pass 1 Build Hi-Z ->) Classify Tiles -> Shade Prep -> Deferred Shade (+ Fallback)
	void encodeFullFrame( id<MTLCommandBuffer> cmd, const VisBufferUniforms& uMain,
						  id<MTLTexture> outColorTex, id<MTLTexture> prevHiZTex = nil ) noexcept {
		if ( !initialized_ || !cfg_.enabled || cmd == nil || outColorTex == nil ) {
			return;
		}
		VisBufferUniforms u0 = clampUniformsToCapacity( uMain );
		u0.passIndex = 0u;
		const bool runHwMesh =
			cfg_.enableHwMeshShader && ( ( u0.flags & kVisFlagEnableHwMeshShader ) != 0u ) &&
			( psoHwMesh_ != nil ) && ( meshletsBuf_ != nil );
		const bool runTwoPass = cfg_.enableTwoPassHiZ && ( ( u0.flags & kVisFlagPrevHiZValid ) != 0u );

		id<MTLComputeCommandEncoder> enc = nil;
		auto ensureComputeEnc = [&]() noexcept -> id<MTLComputeCommandEncoder> {
			if ( enc == nil ) {
				enc = [cmd computeCommandEncoder];
				if ( enc != nil ) {
					residency_.encodeFallbackResidency( enc );
				}
			}
			return enc;
		};
		auto flushComputeEnc = [&]() noexcept {
			if ( enc != nil ) {
				[enc endEncoding];
				enc = nil;
			}
		};

		// Compute Encoder #1: Clear -> Pass 0 Cull/Route -> Indirect Prep -> Pass 0 SW Raster.
		if ( ensureComputeEnc() == nil ) {
			return;
		}
		encodeClearOn( enc, u0, outColorTex );
		[enc memoryBarrierWithScope:MTLBarrierScopeBuffers];
		encodeCullAndRouteOn( enc, u0, prevHiZTex );
		[enc memoryBarrierWithScope:MTLBarrierScopeBuffers];
		encodeBuildIndirectArgsOn( enc, u0 );
		[enc memoryBarrierWithScope:MTLBarrierScopeBuffers];
		encodeSwRasterizeOn( enc, u0 );

		if ( runHwMesh ) {
			flushComputeEnc();
			encodeHwMeshRasterize( cmd, u0 );
			if ( ensureComputeEnc() == nil ) {
				return;
			}
		} else {
			[enc memoryBarrierWithScope:MTLBarrierScopeBuffers];
		}

		// Compute Encoder #2: Pass 0 Hi-Z (+ Pass 1 Disocclusion Cull/Prep/SW if 2-pass active).
		encodeBuildHiZOn( enc, u0 );

		if ( runTwoPass ) {
			VisBufferUniforms u1 = u0;
			u1.passIndex = 1u;
			[enc memoryBarrierWithScope:MTLBarrierScopeTextures];
			encodeCullAndRouteOn( enc, u1, hiZTex_ );
			[enc memoryBarrierWithScope:MTLBarrierScopeBuffers];
			encodeBuildIndirectArgsOn( enc, u1 );
			[enc memoryBarrierWithScope:MTLBarrierScopeBuffers];
			encodeSwRasterizeOn( enc, u1 );

			if ( runHwMesh ) {
				flushComputeEnc();
				encodeHwMeshRasterize( cmd, u1 );
				if ( ensureComputeEnc() == nil ) {
					return;
				}
			} else {
				[enc memoryBarrierWithScope:MTLBarrierScopeBuffers];
			}

			// Compute Encoder #3 (in 2-pass hybrid): Pass 1 Hi-Z -> Classify -> Shade Prep -> Shade.
			encodeBuildHiZOn( enc, u1 );
		}

		[enc memoryBarrierWithScope:MTLBarrierScopeBuffers | MTLBarrierScopeTextures];
		encodeClassifyMaterialTilesOn( enc, u0 );
		[enc memoryBarrierWithScope:MTLBarrierScopeBuffers];
		VisBufferUniforms uShade = u0;
		uShade.passIndex = 2u;
		encodeBuildIndirectArgsOn( enc, uShade );
		[enc memoryBarrierWithScope:MTLBarrierScopeBuffers];
		encodeShadeDeferredMaterialTilesOn( enc, u0, outColorTex );
		encodeShadeOverflowFallbackOn( enc, u0, outColorTex );
		flushComputeEnc();
	}

	// Connected Frame-Renderer Execution: executes the complete 2-pass hybrid VisBuffer
	// (cull -> SW/HW raster -> Hi-Z -> pass-1 disocclusion -> material-tile classify) and
	// resolves REAL Depth, textured GBufferA (albedo.rgb, metallic), GBufferB (normal.xyz,
	// roughness), and per-pixel camera+instance Motion directly into EngineFrameRenderer!
	// Returns true ONLY when every required GPU encoder & clear/resolve dispatch actually encoded.
	[[nodiscard]] bool encodeResolveToFrameAttachments(
		id<MTLCommandBuffer> cmd, const VisBufferUniforms& uMain, id<MTLTexture> outDepthTex,
		id<MTLTexture> outGBufATex, id<MTLTexture> outGBufBTex, id<MTLTexture> outMotionTex,
		id<MTLTexture> prevHiZTex = nil, const engine::render::graph::PassResources* graphResources = nullptr,
		bool waitBeginSync = true, bool signalEndSync = true, id<MTLFence> handoffSignalFence = nil ) noexcept {
		if ( !initialized_ || !cfg_.enabled || cmd == nil || outDepthTex == nil || outGBufATex == nil ||
			 outGBufBTex == nil || outMotionTex == nil || psoClearFrameAttachments_ == nil ||
			 psoResolveGBufTiles_ == nil || psoResolveGBufOverflow_ == nil ) {
			return false;
		}
		VisBufferUniforms u0 = clampUniformsToCapacity( uMain );
		u0.passIndex = 0u;
		const bool runHwMesh =
			cfg_.enableHwMeshShader && ( ( u0.flags & kVisFlagEnableHwMeshShader ) != 0u ) &&
			( psoHwMesh_ != nil ) && ( meshletsBuf_ != nil );
		const bool runTwoPass = cfg_.enableTwoPassHiZ && ( ( u0.flags & kVisFlagPrevHiZValid ) != 0u );

		id<MTLComputeCommandEncoder> enc = nil;
		auto ensureComputeEnc = [&]() noexcept -> id<MTLComputeCommandEncoder> {
			if ( enc == nil ) {
				enc = [cmd computeCommandEncoder];
				if ( enc != nil ) {
					residency_.encodeFallbackResidency( enc );
				}
			}
			return enc;
		};
		auto flushComputeEnc = [&]() noexcept {
			if ( enc != nil ) {
				[enc endEncoding];
				enc = nil;
			}
		};

		if ( ensureComputeEnc() == nil ) {
			return false;
		}
		if ( waitBeginSync && graphResources != nullptr ) {
			graphResources->beginSync( enc );
		}
		encodeClearFrameAttachmentsOn( enc, u0, outDepthTex, outGBufATex, outGBufBTex, outMotionTex );
		[enc memoryBarrierWithScope:MTLBarrierScopeBuffers | MTLBarrierScopeTextures];
		bool needClearAttachFenceWait = false;
		if ( meshletsBuf_ != nil && u0.clusterCount > 0u ) {
			encodeCullAndRouteOn( enc, u0, prevHiZTex );
			[enc memoryBarrierWithScope:MTLBarrierScopeBuffers];
			encodeBuildIndirectArgsOn( enc, u0 );
			[enc memoryBarrierWithScope:MTLBarrierScopeBuffers];
			encodeSwRasterizeOn( enc, u0 );

			if ( runHwMesh ) {
				// Synchronize Encoder 1's untracked attachment clear against Encoder 2's resolve across HW mesh!
				if ( clearAttachFence_ != nil ) {
					[enc updateFence:clearAttachFence_];
					needClearAttachFenceWait = true;
				}
				flushComputeEnc();
				encodeHwMeshRasterize( cmd, u0 );
				if ( ensureComputeEnc() == nil ) {
					return false;
				}
			} else {
				[enc memoryBarrierWithScope:MTLBarrierScopeBuffers];
			}

			encodeBuildHiZOn( enc, u0 );

			if ( runTwoPass ) {
				VisBufferUniforms u1 = u0;
				u1.passIndex = 1u;
				[enc memoryBarrierWithScope:MTLBarrierScopeTextures];
				encodeCullAndRouteOn( enc, u1, hiZTex_ );
				[enc memoryBarrierWithScope:MTLBarrierScopeBuffers];
				encodeBuildIndirectArgsOn( enc, u1 );
				[enc memoryBarrierWithScope:MTLBarrierScopeBuffers];
				encodeSwRasterizeOn( enc, u1 );

				if ( runHwMesh ) {
					flushComputeEnc();
					encodeHwMeshRasterize( cmd, u1 );
					if ( ensureComputeEnc() == nil ) {
						return false;
					}
				} else {
					[enc memoryBarrierWithScope:MTLBarrierScopeBuffers];
				}
				encodeBuildHiZOn( enc, u1 );
			}

			[enc memoryBarrierWithScope:MTLBarrierScopeBuffers | MTLBarrierScopeTextures];
			encodeClassifyMaterialTilesOn( enc, u0 );
			[enc memoryBarrierWithScope:MTLBarrierScopeBuffers];
			VisBufferUniforms uShade = u0;
			uShade.passIndex = 2u;
			encodeBuildIndirectArgsOn( enc, uShade );
			[enc memoryBarrierWithScope:MTLBarrierScopeBuffers];
			if ( needClearAttachFenceWait && clearAttachFence_ != nil ) {
				[enc waitForFence:clearAttachFence_];
			}
			encodeResolveGBufTilesOn( enc, u0, outDepthTex, outGBufATex, outGBufBTex, outMotionTex );
			encodeResolveGBufOverflowOn( enc, u0, outDepthTex, outGBufATex, outGBufBTex, outMotionTex );
		}
		if ( signalEndSync && graphResources != nullptr ) {
			graphResources->endSync( enc );
		}
		if ( handoffSignalFence != nil ) {
			[enc updateFence:handoffSignalFence];
		}
		flushComputeEnc();
		return true;
	}

	// Explicit readback helper for GPU-only StorageModePrivate buffers (queues, active ranges, args).
	void encodeReadbackBuffer( id<MTLCommandBuffer> cmd, id<MTLBuffer> srcPrivate, id<MTLBuffer> dstShared,
							   size_t bytes ) const noexcept {
		if ( cmd == nil || srcPrivate == nil || dstShared == nil || bytes == 0u ) {
			return;
		}
		const size_t copyBytes = std::min( { bytes, static_cast<size_t>( srcPrivate.length ),
											 static_cast<size_t>( dstShared.length ) } );
		id<MTLBlitCommandEncoder> blit = [cmd blitCommandEncoder];
		if ( blit == nil ) {
			return;
		}
		[blit copyFromBuffer:srcPrivate sourceOffset:0 toBuffer:dstShared destinationOffset:0 size:copyBytes];
		[blit endEncoding];
	}

	// Zero-allocation readback views & telemetry
	[[nodiscard]] VisBufferDrawRouteCounters readCounters() const noexcept {
		if ( countersBuf_ == nil ) {
			return VisBufferDrawRouteCounters{};
		}
		VisBufferDrawRouteCounters out{};
		std::memcpy( &out, countersBuf_.contents, sizeof( out ) );
		return out;
	}

	[[nodiscard]] VisBufferOverflowCounters readOverflowCounters() const noexcept {
		if ( overflowCountersBuf_ == nil ) {
			return VisBufferOverflowCounters{};
		}
		VisBufferOverflowCounters out{};
		std::memcpy( &out, overflowCountersBuf_.contents, sizeof( out ) );
		return out;
	}

	[[nodiscard]] uint32_t readTileBinCount() const noexcept {
		return ( tileBinCountBuf_ != nil ) ? *static_cast<const uint32_t*>( tileBinCountBuf_.contents ) : 0u;
	}

	[[nodiscard]] uint32_t readPostPassCount() const noexcept {
		return ( postPassCountBuf_ != nil ) ? *static_cast<const uint32_t*>( postPassCountBuf_.contents ) : 0u;
	}

	[[nodiscard]] std::span<const MaterialTileBinGpu> tileBinsView() const noexcept {
		if ( tileBinsBuf_ == nil ) {
			return {};
		}
		const uint32_t n = std::min( readTileBinCount(), effectiveMaxTileBins_ );
		return std::span<const MaterialTileBinGpu>(
			static_cast<const MaterialTileBinGpu*>( tileBinsBuf_.contents ), n );
	}

	[[nodiscard]] std::span<const uint64_t> visBufferView() const noexcept {
		if ( visBufferBuf_ == nil ) {
			return {};
		}
		return std::span<const uint64_t>(
			static_cast<const uint64_t*>( visBufferBuf_.contents ),
			static_cast<size_t>( internalW_ ) * static_cast<size_t>( internalH_ ) );
	}

	[[nodiscard]] std::span<const uint32_t> swQueueView() const noexcept {
		if ( swMeshletQueueBuf_ == nil || swMeshletQueueBuf_.storageMode != MTLStorageModeShared ||
			 swMeshletQueueBuf_.contents == nullptr ) {
			return {};
		}
		const uint32_t n = std::min( readCounters().swRasterMeshlets, cfg_.maxMeshlets );
		return std::span<const uint32_t>( static_cast<const uint32_t*>( swMeshletQueueBuf_.contents ), n );
	}

	[[nodiscard]] std::span<const uint32_t> hwQueueView() const noexcept {
		if ( hwMeshletQueueBuf_ == nil || hwMeshletQueueBuf_.storageMode != MTLStorageModeShared ||
			 hwMeshletQueueBuf_.contents == nullptr ) {
			return {};
		}
		const uint32_t n = std::min( readCounters().hwMeshShaderMeshlets, cfg_.maxMeshlets );
		return std::span<const uint32_t>( static_cast<const uint32_t*>( hwMeshletQueueBuf_.contents ), n );
	}

	[[nodiscard]] BindlessResidencyManager& residency() noexcept { return residency_; }
	[[nodiscard]] const BindlessResidencyManager& residency() const noexcept { return residency_; }
	[[nodiscard]] id<MTLTexture> hiZTexture() const noexcept { return hiZTex_; }
	[[nodiscard]] id<MTLBuffer> visBuffer() const noexcept { return visBufferBuf_; }
	[[nodiscard]] id<MTLBuffer> meshletsBuf() const noexcept { return meshletsBuf_; }
	[[nodiscard]] id<MTLBuffer> verticesBuf() const noexcept { return verticesBuf_; }
	[[nodiscard]] id<MTLBuffer> localIndicesBuf() const noexcept { return localIndicesBuf_; }
	[[nodiscard]] id<MTLBuffer> activeInstancesBuf() const noexcept { return effectiveInstancesBuf(); }
	[[nodiscard]] id<MTLBuffer> activeMeshletInstIdsBuf() const noexcept { return effectiveMeshletInstIdsBuf(); }
	[[nodiscard]] id<MTLBuffer> tileBinsBuf() const noexcept { return tileBinsBuf_; }
	[[nodiscard]] id<MTLBuffer> tileBinCountBuf() const noexcept { return tileBinCountBuf_; }
	[[nodiscard]] id<MTLBuffer> overflowCountersBuf() const noexcept { return overflowCountersBuf_; }
	[[nodiscard]] id<MTLFence> handoffFence() const noexcept { return handoffFence_; }
	[[nodiscard]] bool hasActiveInstanceTable() const noexcept {
		return ( useSceneBoundInstances_ && sceneBoundInstancesBuf_ != nil && sceneBoundInstanceCount_ > 0u &&
				 ( ( useSceneBoundRemap_ && sceneBoundMeshletInstIdsBuf_ != nil ) || meshletInstIdsBuf_ != nil ) ) ||
			   ( instancesBuf_ != nil && meshletInstIdsBuf_ != nil && uploadedInstanceCount_ > 0u );
	}
	[[nodiscard]] VisBufferUniforms clampedUniforms( const VisBufferUniforms& u ) const noexcept {
		return clampUniformsToCapacity( u );
	}
	[[nodiscard]] id<MTLBuffer> swQueueBuffer() const noexcept { return swMeshletQueueBuf_; }
	[[nodiscard]] id<MTLBuffer> hwQueueBuffer() const noexcept { return hwMeshletQueueBuf_; }
	[[nodiscard]] uint32_t effectiveMaxTileBins() const noexcept { return effectiveMaxTileBins_; }
	[[nodiscard]] size_t pipelineVramBytes() const noexcept { return pipelineVramBytes_; }
	[[nodiscard]] bool isEnabled() const noexcept { return cfg_.enabled; }
	[[nodiscard]] bool hasUploadedScene() const noexcept {
		return initialized_ && cfg_.enabled && meshletsBuf_ != nil && uploadedClusterCount_ > 0u;
	}
	[[nodiscard]] uint32_t uploadedClusterCount() const noexcept { return uploadedClusterCount_; }
	[[nodiscard]] uint32_t uploadedMaterialCount() const noexcept { return uploadedMaterialCount_; }
	[[nodiscard]] uint32_t uploadedInstanceCount() const noexcept { return uploadedInstanceCount_; }
	[[nodiscard]] bool hasInstanceTable() const noexcept {
		return instancesBuf_ != nil && meshletInstIdsBuf_ != nil && uploadedInstanceCount_ > 0u;
	}
	[[nodiscard]] bool hasAlbedoTextureArray() const noexcept { return albedoTexArray_ != nil; }
	[[nodiscard]] uint32_t internalWidth() const noexcept { return internalW_; }
	[[nodiscard]] uint32_t internalHeight() const noexcept { return internalH_; }
};

#endif // __OBJC__

} // namespace engine::render::frontier
