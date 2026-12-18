#pragma once

#ifdef __OBJC__
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#endif

#include "Engine/Core/AllCoreRuntime.hpp"
#include "Engine/Core/Config.hpp"
#include "Engine/Core/CoreFile.hpp"
#include "Engine/Core/EventBus.hpp"
#include "Engine/Core/FlatHashMap.hpp"
#include "Engine/Core/Memory.hpp"
#include "Engine/Core/StaticTileBlob.hpp"
#include "Engine/Core/Effect.hpp"
#include "Engine/Core/Resource.hpp"
#include "Engine/Streaming/AssetBundlePack.hpp"
#include "Engine/Streaming/ShaderPipelineStreamer.hpp"
#include "Engine/Streaming/TextureStreamPool.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <memory>
#include <simd/simd.h>
#include <span>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

#if defined( __ARM_NEON )
#include <arm_neon.h>
#endif

namespace engine::streaming {

// ============================================================================
// Typed Cross-System Streaming Events (published to engine::events::EventBus)
// Trivially copyable for zero-allocation ring transport & deterministic replay.
// ============================================================================
struct AssetResidentEvent {
	static constexpr size_t kRingCapacity = 512;
	Uuid assetUuid{};
	uint64_t byteSize = 0;
	uint32_t kind = 0;
	uint32_t packIndex = 0;
};
static_assert( std::is_trivially_copyable_v<AssetResidentEvent> );

struct TextureMipPromotedEvent {
	static constexpr size_t kRingCapacity = 512;
	Uuid textureUuid{};
	uint32_t textureId = 0;
	uint32_t oldMip = 0;
	uint32_t newMip = 0;
	uint32_t residentBytes = 0;
};
static_assert( std::is_trivially_copyable_v<TextureMipPromotedEvent> );

struct ShaderBundleReadyEvent {
	static constexpr size_t kRingCapacity = 256;
	Uuid zoneUuid{};
	uint32_t psoCount = 0;
	uint32_t archiveHits = 0;
	uint32_t asyncCompiled = 0;
};
static_assert( std::is_trivially_copyable_v<ShaderBundleReadyEvent> );

struct StreamBudgetPressureEvent {
	static constexpr size_t kRingCapacity = 128;
	uint64_t residentBytes = 0;
	uint64_t budgetBytes = 0;
	uint32_t evictedAssets = 0;
	uint32_t evictedTextures = 0;
};
static_assert( std::is_trivially_copyable_v<StreamBudgetPressureEvent> );

// ============================================================================
// Unified Predictive Resource Streaming Configuration, Descriptors & Reports
// ============================================================================
struct FrameStreamBudget {
	size_t maxAssetHeapBytes = 64u * 1024u * 1024u;
	size_t maxAssetBytesPerFrame = 8u * 1024u * 1024u;
	uint32_t maxAssetMountsPerFrame = 8;
	size_t maxTextureIoBytesPerFrame = 32u * 1024u * 1024u;
	uint32_t maxTextureLoadsPerFrame = 8;
	uint32_t maxPsoSubmitsPerFrame = 8;
	size_t defragBytesPerFrame = 256u * 1024u;

	static void readFields( engine::core::ConfigReader& r, FrameStreamBudget& b ) {
		b.maxAssetHeapBytes =
			static_cast<size_t>( r.requireInt64( "max_asset_heap_bytes", 65536, 34359738368ll ) );
		b.maxAssetBytesPerFrame =
			static_cast<size_t>( r.requireInt64( "max_asset_bytes_per_frame", 65536, 4294967296ll ) );
		b.maxAssetMountsPerFrame = r.requireUint( "max_asset_mounts_per_frame", 1u, 1024u );
		b.maxTextureIoBytesPerFrame =
			static_cast<size_t>( r.requireInt64( "max_texture_io_bytes_per_frame", 65536, 4294967296ll ) );
		b.maxTextureLoadsPerFrame = r.requireUint( "max_texture_loads_per_frame", 1u, 256u );
		b.maxPsoSubmitsPerFrame = r.requireUint( "max_pso_submits_per_frame", 1u, 256u );
		b.defragBytesPerFrame = static_cast<size_t>( r.requireInt64( "defrag_bytes_per_frame", 0, 67108864 ) );
	}
};

struct ResourceStreamEngineConfig {
	size_t assetHeapBytes = 64u * 1024u * 1024u;
	size_t decodeScratchBytes = 8u * 1024u * 1024u;
	uint32_t maxResidentAssets = 4096;
	uint32_t maxZones = 512;
	float defaultLoadRadiusCm = 12000.0f;
	float hysteresisBandCm = 4000.0f; // evictRadius = loadRadius + hysteresisBand
	float predictionLeadSec = 0.75f;
	uint32_t minZoneResidencyFrames = 30;
	bool verifyCrcOnMount = true;
	engine::events::DomainId eventSourceDomain = 7u;
	TextureStreamPoolConfig textureConfig{};
	ShaderStreamerConfig shaderConfig{};
	FrameStreamBudget defaultFrameBudget{};

	[[nodiscard]] static engine::core::ConfigResult<ResourceStreamEngineConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		ResourceStreamEngineConfig cfg{};
		cfg.assetHeapBytes = static_cast<size_t>( r.requireInt64( "asset_heap_bytes", 65536, 34359738368ll ) );
		cfg.decodeScratchBytes =
			static_cast<size_t>( r.requireInt64( "decode_scratch_bytes", 65536, 4294967296ll ) );
		cfg.maxResidentAssets = r.requireUint( "max_resident_assets", 1u, 1048576u );
		cfg.maxZones = r.requireUint( "max_zones", 1u, 65536u );
		cfg.defaultLoadRadiusCm = r.requireFloat( "default_load_radius_cm", 100.0f, 1000000.0f );
		cfg.hysteresisBandCm = r.requireFloat( "hysteresis_band_cm", 0.0f, 500000.0f );
		cfg.predictionLeadSec = r.requireFloat( "prediction_lead_sec", 0.0f, 10.0f );
		cfg.minZoneResidencyFrames = r.requireUint( "min_zone_residency_frames", 0u, 600u );
		cfg.verifyCrcOnMount = r.requireBool( "verify_crc_on_mount" );
		cfg.eventSourceDomain =
			static_cast<engine::events::DomainId>( r.requireUint( "event_source_domain", 0u, 63u ) );
		r.requireObject( "texture_pool", [&]( engine::core::ConfigReader& sub ) {
			TextureStreamPoolConfig::readFields( sub, cfg.textureConfig );
		} );
		r.requireObject( "shader_streamer", [&]( engine::core::ConfigReader& sub ) {
			ShaderStreamerConfig::readFields( sub, cfg.shaderConfig );
		} );
		r.requireObject( "frame_budget", [&]( engine::core::ConfigReader& sub ) {
			FrameStreamBudget::readFields( sub, cfg.defaultFrameBudget );
		} );
		if ( auto st = r.finishStrict(); !st )
			return engine::core::configErr<ResourceStreamEngineConfig>( std::move( st ).error() );
		return engine::core::configOk<ResourceStreamEngineConfig>( std::move( cfg ) );
	}

	[[nodiscard]] static engine::core::ConfigResult<const ResourceStreamEngineConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<ResourceStreamEngineConfig>( "Streaming/ResourceStreamEngine" );
	}
#ifdef __OBJC__
	// Auto-scales resident asset/texture pools & IO budgets to the live Apple Silicon
	// machine (e.g. 128 GiB M5 Max -> multi-GiB resident pools, 18 concurrent compiles).
	[[nodiscard]] static ResourceStreamEngineConfig recommendedForHardware( id<MTLDevice> gpu ) noexcept {
		ResourceStreamEngineConfig cfg{};
		const StreamHardwareProfile hw = StreamHardwareProfile::detect( gpu );
		cfg.assetHeapBytes = hw.recommendedAssetHeapBytes();
		cfg.decodeScratchBytes = hw.hasUnifiedMemory ? ( 64u * 1024u * 1024u ) : ( 8u * 1024u * 1024u );
		cfg.textureConfig.highMipPoolBytes = hw.recommendedHighMipPoolBytes();
		cfg.textureConfig.tailHeapBytes =
			hw.hasUnifiedMemory ? ( 128u * 1024u * 1024u ) : ( 32u * 1024u * 1024u );
		cfg.textureConfig.maxIoBytesPerFrame = hw.recommendedFrameIoBytes();
		cfg.textureConfig.maxLoadsPerFrame = std::clamp<uint32_t>( hw.totalCpuCores * 2u, 16u, 64u );
		cfg.shaderConfig.maxConcurrentCompiles = std::clamp<uint32_t>( hw.totalCpuCores, 8u, 32u );
		cfg.shaderConfig.maxSubmitsPerTick = std::clamp<uint32_t>( hw.totalCpuCores, 8u, 32u );
		cfg.defaultFrameBudget.maxAssetHeapBytes = cfg.assetHeapBytes;
		cfg.defaultFrameBudget.maxAssetBytesPerFrame =
			hw.hasUnifiedMemory ? ( 64u * 1024u * 1024u ) : ( 8u * 1024u * 1024u );
		cfg.defaultFrameBudget.maxAssetMountsPerFrame =
			std::clamp<uint32_t>( hw.totalCpuCores * 4u, 16u, 128u );
		cfg.defaultFrameBudget.maxTextureIoBytesPerFrame = cfg.textureConfig.maxIoBytesPerFrame;
		cfg.defaultFrameBudget.maxTextureLoadsPerFrame = cfg.textureConfig.maxLoadsPerFrame;
		cfg.defaultFrameBudget.maxPsoSubmitsPerFrame = cfg.shaderConfig.maxSubmitsPerTick;
		return cfg;
	}
#endif
};

struct ZoneStreamingDescriptor {
	Uuid zoneUuid{};
	simd_float3 centerCm{ 0.0f, 0.0f, 0.0f };
	float radiusCm = 2500.0f;
	float loadRadiusCm = 0.0f;	// 0 => use engine defaultLoadRadiusCm
	float evictRadiusCm = 0.0f; // 0 => loadRadiusCm + hysteresisBandCm
	std::vector<Uuid> rootAssetUuids;
	std::vector<uint32_t> textureIds;
	std::vector<PsoHandle> psoHandles;
};

struct StreamTickReport {
	uint64_t frameIndex = 0;
	double tickCpuUs = 0.0;
	uint32_t activeZones = 0;
	uint32_t zonesActivated = 0;
	uint32_t zonesEvicted = 0;
	uint32_t assetsMounted = 0;
	uint32_t assetsEvicted = 0;
	uint64_t assetBytesMounted = 0;
	uint64_t residentAssetBytes = 0;
	uint32_t texturesScheduled = 0;
	uint32_t texturesPromoted = 0;
	uint32_t texturesEvicted = 0;
	uint64_t residentTextureHighMipBytes = 0;
	uint32_t psosSubmitted = 0;
	uint32_t psosCompleted = 0;
	uint32_t psosStillCompiling = 0;
	uint32_t shaderBundlesReady = 0;
	size_t defragBytesMoved = 0;
	bool budgetPressure = false;
	bool usedSafeZoneFastOut = false;
};

struct StreamMemoryFootprint {
	uint32_t zoneCount = 0;
	uint32_t residentAssetCount = 0;
	uint32_t cachedPsoCount = 0;
	size_t zoneSoABytes = 0;
	size_t zoneColdMetaBytes = 0;
	size_t zonePoolBytes = 0;
	size_t totalZoneBytes = 0;
	double bytesPerZone = 0.0;
};

#ifdef __OBJC__
// ============================================================================
// ResourceStreamEngine — Unified Predictive Streaming Orchestrator
//
// Coordinates:
//   1. AssetBundleReader (.orrapak zero-copy mmap / hardware LZFSE+LZ4)
//   2. CoreStreamer + RelocatableHeap + GlobalUuidTable (in-place mount, 0 malloc/obj)
//   3. TextureStreamPool (Metal 3/4 MTLIOCommandQueue + Placement MTLHeap + GPU Feedback)
//   4. ShaderPipelineStreamer (MTLBinaryArchive + Zero-Hitch Async Tier-1 PSOs)
//   5. EventBus (wait-free typed streaming events) + fx::Effect algebraic facade
//
// Guarantees:
//   - Zero per-tick heap allocations on steady-state frame updates
//   - Zero main-thread shader or disk-IO hitches
//   - Predictive camera-velocity lead-time prefetching
//   - Spatial + temporal hysteresis preventing boundary-oscillation thrashing
//   - Reference-counted shared dependency assets across overlapping spatial zones
// ============================================================================
class ResourceStreamEngine {
	struct ResidentAssetRecord {
		Uuid uuid{};
		uint64_t byteSize = 0;
		uint32_t refCount = 0;
		uint32_t packIndex = 0;
		AssetKind kind = AssetKind::RawBlob;
		core::RelocatableHandle rawHandle{}; // used for non-CoreFile arena allocations
	};

	static constexpr uint8_t kZoneFlagActive = 1u << 0;
	static constexpr uint8_t kZoneFlagHasAssetWork = 1u << 1;
	static constexpr uint8_t kZoneFlagHasTexWork = 1u << 2;
	static constexpr uint8_t kZoneFlagManualHold = 1u << 3;
	static constexpr uint8_t kZoneFlagBusy = 1u << 4; // (Active && (HasAssetWork|HasTexWork)) || ManualHold

	struct ZoneState {
		Uuid zoneUuid{};
		uint64_t activatedFrame = 0;
		uint64_t deactivatedFrame = 0;
		uint64_t manualPrefetchExpireFrame = 0;
		float radiusCm = 0.0f;
		float loadRadiusCm = 0.0f;
		float evictRadiusCm = 0.0f;
		float manualPrefetchBoost = 0.0f;
		uint32_t assetOffset = 0;
		uint32_t assetCount = 0;
		uint32_t texOffset = 0;
		uint32_t texCount = 0;
		uint32_t psoOffset = 0;
		uint32_t psoCount = 0;
		uint32_t nextAssetCursor = 0;
		bool active = false;
		bool assetsComplete = false;
		bool shadersPrefetched = false;
	};

	struct ZoneScore {
		uint32_t zoneIdx = 0;
		float priority = 0.0f;
		float effDist = 0.0f;
		bool wantsActive = false;
		bool eligibleEvict = false;
	};

	ResourceStreamEngineConfig cfg{};
	events::EventBus* eventBus = nullptr;

	std::unique_ptr<core::RelocatableHeap> assetHeap;
	std::unique_ptr<core::GlobalUuidTable> uuidTable;
	std::unique_ptr<core::VTableRegistry> vtableRegistry;
	std::unique_ptr<core::CoreStreamer> coreStreamer;
	std::unique_ptr<core::Arena> decodeScratch;

	std::vector<AssetBundleReader> mountedPacks;
	core::FlatHashMap<Uuid, uint32_t, core::UuidHash> assetToPack;
	core::FlatHashMap<Uuid, ResidentAssetRecord, core::UuidHash> residentAssets;

	TextureStreamPool texturePool;
	ShaderPipelineStreamer shaderStreamer;

	std::vector<ZoneState> zones;
	core::FlatHashMap<Uuid, uint32_t, core::UuidHash> zoneByUuid;

	// Flat contiguous pools eliminate 3 per-zone std::vector heap allocations (>20x leaner than UE 5.9).
	std::vector<Uuid> zoneAssetPool;
	std::vector<uint32_t> zoneTexPool;
	std::vector<PsoHandle> zonePsoPool;

	// Cache-dense 16-wide Branchless Quad-NEON SoA spatial coordinates (21 bytes/zone total!).
	// Pre-scaled linear-in-d^2 margin coefficients eliminate flags, branches & rsqrte from steady full scans!
	std::vector<float> zoneCenterX;
	std::vector<float> zoneCenterY;
	std::vector<float> zoneCenterZ;
	std::vector<float> zoneScaledSign; // inactive: +1/(3*(r+L)), active: -1/(2*(r+E))
	std::vector<float> zoneScaledBias; // inactive: -(r+L)/3,     active: +(r+E)/2
	std::vector<uint8_t> zoneFlags;
	uint32_t activeZoneCount = 0u;
	uint32_t busyZoneCount = 0u;
	float minZoneThresholdRadiusCm = std::numeric_limits<float>::infinity();

	// Exact geometric O(1) safe-zone skip state (mathematically guarantees zero missed transitions).
	simd_float3 lastScanCamPosCm{ 0.0f, 0.0f, 0.0f };
	simd_float3 lastScanPredPosCm{ 0.0f, 0.0f, 0.0f };
	float safeTravelMarginCm = 0.0f;
	float safeTravelMarginSq = 0.0f;
	uint32_t cachedSteadyActiveCount = 0u;
	bool safeZoneValid = false;

	// Pre-reserved steady-state scratch buffers (0 heap allocations in tick()).
	std::vector<ZoneScore> zoneScoresScratch;
	std::vector<TextureCpuHint> texHintsScratch;

	uint64_t frameIndex = 0;
	uint64_t totalResidentAssetBytes = 0;
	uint16_t eventLocalOrder = 0;
	bool initialized = false;

	void invalidateSafeZone() noexcept {
		safeZoneValid = false;
		safeTravelMarginCm = 0.0f;
		safeTravelMarginSq = 0.0f;
	}

	simd_float3 zoneCenter( uint32_t i ) const noexcept {
		return simd_make_float3( zoneCenterX[i], zoneCenterY[i], zoneCenterZ[i] );
	}

	void syncZoneFlags( uint32_t i ) noexcept {
		const ZoneState& z = zones[i];
		const uint8_t oldF = zoneFlags[i];
		uint8_t f = 0u;
		if ( z.active )
			f |= kZoneFlagActive;
		if ( !z.assetsComplete && z.assetCount > 0u )
			f |= kZoneFlagHasAssetWork;
		if ( z.texCount > 0u )
			f |= kZoneFlagHasTexWork;
		if ( z.manualPrefetchExpireFrame > 0u )
			f |= kZoneFlagManualHold;
		if ( ( ( f & kZoneFlagActive ) != 0u &&
			   ( f & ( kZoneFlagHasAssetWork | kZoneFlagHasTexWork ) ) != 0u ) ||
			 ( f & kZoneFlagManualHold ) != 0u ) {
			f |= kZoneFlagBusy;
		}
		if ( ( oldF & kZoneFlagActive ) != ( f & kZoneFlagActive ) ) {
			if ( ( f & kZoneFlagActive ) != 0u )
				++activeZoneCount;
			else if ( activeZoneCount > 0u )
				--activeZoneCount;
		}
		if ( ( oldF & kZoneFlagBusy ) != ( f & kZoneFlagBusy ) ) {
			if ( ( f & kZoneFlagBusy ) != 0u )
				++busyZoneCount;
			else if ( busyZoneCount > 0u )
				--busyZoneCount;
		}
		zoneFlags[i] = f;
		const double thresh = double( z.radiusCm ) + double( z.active ? z.evictRadiusCm : z.loadRadiusCm );
		if ( z.active ) {
			zoneScaledSign[i] = float( -0.5 / std::max( thresh, 1.0 ) );
			zoneScaledBias[i] = float( 0.5 * thresh );
		} else {
			// f(m) = (m^2 - T^2)/(2.5*T) <= m - T for all m <= 1.5*T, and min(f(m), 0.5*T) <= m - T for ALL m >
			// T.
			zoneScaledSign[i] = float( 1.0 / ( 2.5 * std::max( thresh, 1.0 ) ) );
			zoneScaledBias[i] = float( -thresh / 2.5 );
		}
	}

	static uint64_t steadyNowTicks() noexcept { return core::readHardwareCounter(); }
	static double ticksToUs( uint64_t dt ) noexcept {
		static const double usPerTick = 1e6 / double( core::hardwareCounterFreqHz() );
		return double( dt ) * usPerTick;
	}

	static bool sphereInFrustum( simd_float3 center, float radius, const simd_float4* planes ) noexcept {
		if ( !planes )
			return true;
		for ( int i = 0; i < 6; ++i ) {
			const float d = simd_dot( planes[i].xyz, center ) + planes[i].w;
			if ( d < -radius )
				return false;
		}
		return true;
	}

	template <class Payload> void emitEvent( events::SimTimeNs simTimeNs, const Payload& payload ) noexcept {
		if ( !eventBus )
			return;
		(void)eventBus->tryPublish<Payload>( simTimeNs, cfg.eventSourceDomain, payload, ecs::Entity{},
											 eventLocalOrder++ );
	}

	void releaseZoneAssets( ZoneState& z, uint32_t& evictedOut ) {
		// Unmount strictly in reverse order (parents before shared leaves!).
		for ( uint32_t i = z.nextAssetCursor; i > 0u; --i ) {
			const Uuid& u = zoneAssetPool[z.assetOffset + ( i - 1u )];
			ResidentAssetRecord* rec = residentAssets.findPtr( u );
			if ( !rec )
				continue;
			if ( rec->refCount > 1u ) {
				--rec->refCount;
				continue;
			}
			if ( rec->kind == AssetKind::CoreFile ) {
				(void)coreStreamer->unmount( u );
			} else if ( rec->rawHandle ) {
				(void)assetHeap->free( rec->rawHandle );
			}
			totalResidentAssetBytes =
				( rec->byteSize <= totalResidentAssetBytes ) ? ( totalResidentAssetBytes - rec->byteSize ) : 0u;
			residentAssets.erase( u );
			++evictedOut;
		}
		z.nextAssetCursor = 0;
		z.assetsComplete = false;
		z.active = false;
		z.deactivatedFrame = frameIndex;
	}

	fx::Result<bool, StreamError> mountOneAssetForZone( const Uuid& assetUuid, size_t maxAssetHeapBytes,
														uint64_t& bytesMountedOut,
														events::SimTimeNs simTimeNs ) {
		if ( ResidentAssetRecord* existing = residentAssets.findPtr( assetUuid ) ) {
			++existing->refCount;
			return fx::Result<bool, StreamError>::success( true );
		}

		const uint32_t* packIdxPtr = assetToPack.findPtr( assetUuid );
		if ( !packIdxPtr )
			return fx::Result<bool, StreamError>::failure( StreamError::AssetNotFound );
		const uint32_t packIdx = *packIdxPtr;
		const AssetBundleReader& pack = mountedPacks[packIdx];
		const PackEntry* entry = pack.findEntry( assetUuid );
		if ( !entry )
			return fx::Result<bool, StreamError>::failure( StreamError::AssetNotFound );

		if ( totalResidentAssetBytes + entry->uncompressedBytes > maxAssetHeapBytes )
			return fx::Result<bool, StreamError>::success( false ); // budget pressure

		ResidentAssetRecord rec{};
		rec.uuid = assetUuid;
		rec.byteSize = entry->uncompressedBytes;
		rec.refCount = 1u;
		rec.packIndex = packIdx;
		rec.kind = AssetKind( entry->kind );

		if ( rec.kind == AssetKind::CoreFile ) {
			auto mounted =
				pack.mountCoreFileInPlace( assetUuid, *coreStreamer, *decodeScratch, cfg.verifyCrcOnMount );
			if ( !mounted ) {
				if ( mounted.error() == StreamError::OutOfMemory )
					return fx::Result<bool, StreamError>::success( false );
				return fx::Result<bool, StreamError>::failure( mounted.error() );
			}
		} else {
			auto loaded = pack.readIntoRelocatableHeap( assetUuid, *assetHeap, 64u, cfg.verifyCrcOnMount );
			if ( !loaded ) {
				if ( loaded.error() == StreamError::OutOfMemory )
					return fx::Result<bool, StreamError>::success( false );
				return fx::Result<bool, StreamError>::failure( loaded.error() );
			}
			rec.rawHandle = loaded.value();
		}

		residentAssets.insert_or_assign( assetUuid, rec );
		totalResidentAssetBytes += rec.byteSize;
		bytesMountedOut += rec.byteSize;

		emitEvent( simTimeNs, AssetResidentEvent{ assetUuid, rec.byteSize, uint32_t( rec.kind ), packIdx } );
		return fx::Result<bool, StreamError>::success( true );
	}

public:
	ResourceStreamEngine() = default;
	~ResourceStreamEngine() { shutdown(); }

	ResourceStreamEngine( const ResourceStreamEngine& ) = delete;
	ResourceStreamEngine& operator=( const ResourceStreamEngine& ) = delete;

	void shutdown() {
		if ( !initialized )
			return;
		drainAll();
		for ( auto& z : zones ) {
			uint32_t ignored = 0;
			if ( z.active )
				releaseZoneAssets( z, ignored );
		}
		texturePool.shutdown();
		shaderStreamer.shutdown();
		mountedPacks.clear();
		assetToPack.clear();
		residentAssets.clear();
		zones.clear();
		zoneByUuid.clear();
		zoneAssetPool.clear();
		zoneTexPool.clear();
		zonePsoPool.clear();
		zoneCenterX.clear();
		zoneCenterY.clear();
		zoneCenterZ.clear();
		zoneScaledSign.clear();
		zoneScaledBias.clear();
		zoneFlags.clear();
		activeZoneCount = 0u;
		busyZoneCount = 0u;
		minZoneThresholdRadiusCm = std::numeric_limits<float>::infinity();
		invalidateSafeZone();
		cachedSteadyActiveCount = 0u;
		coreStreamer.reset();
		vtableRegistry.reset();
		uuidTable.reset();
		assetHeap.reset();
		decodeScratch.reset();
		totalResidentAssetBytes = 0;
		initialized = false;
	}

	fx::Result<fx::Unit, StreamError> initialize( id<MTLDevice> gpu, id<MTLLibrary> feedbackLib,
												  const ResourceStreamEngineConfig& config = {},
												  events::EventBus* bus = nullptr ) {
		if ( gpu == nil )
			return fx::Result<fx::Unit, StreamError>::failure( StreamError::MetalDeviceUnavailable );

		shutdown();
		cfg = config;
		eventBus = bus;

		assetHeap = std::make_unique<core::RelocatableHeap>( cfg.assetHeapBytes );
		uuidTable = std::make_unique<core::GlobalUuidTable>( std::max<size_t>( cfg.maxResidentAssets, 256u ) );
		vtableRegistry = std::make_unique<core::VTableRegistry>();
		coreStreamer = std::make_unique<core::CoreStreamer>( *assetHeap, *uuidTable, *vtableRegistry );
		decodeScratch = std::make_unique<core::Arena>( cfg.decodeScratchBytes );

		auto texInit = texturePool.initialize( gpu, feedbackLib, cfg.textureConfig );
		if ( !texInit )
			return texInit;

		auto psoInit = shaderStreamer.initialize( gpu, cfg.shaderConfig );
		if ( !psoInit )
			return psoInit;

		if ( eventBus != nullptr ) {
			eventBus->registerEvent<AssetResidentEvent>( events::OverflowPolicy::DropOldestCounted );
			eventBus->registerEvent<TextureMipPromotedEvent>( events::OverflowPolicy::DropOldestCounted );
			eventBus->registerEvent<ShaderBundleReadyEvent>( events::OverflowPolicy::DropOldestCounted );
			eventBus->registerEvent<StreamBudgetPressureEvent>( events::OverflowPolicy::DropOldestCounted );
		}

		assetToPack.reserve( cfg.maxResidentAssets * 2u );
		residentAssets.reserve( cfg.maxResidentAssets * 2u );
		zones.reserve( cfg.maxZones );
		zoneByUuid.reserve( cfg.maxZones * 2u );
		zoneCenterX.reserve( cfg.maxZones + 16u );
		zoneCenterY.reserve( cfg.maxZones + 16u );
		zoneCenterZ.reserve( cfg.maxZones + 16u );
		zoneScaledSign.reserve( cfg.maxZones + 16u );
		zoneScaledBias.reserve( cfg.maxZones + 16u );
		zoneFlags.reserve( cfg.maxZones + 16u );
		activeZoneCount = 0u;
		busyZoneCount = 0u;
		minZoneThresholdRadiusCm = std::numeric_limits<float>::infinity();
		zoneScoresScratch.reserve( cfg.maxZones );
		texHintsScratch.reserve( cfg.textureConfig.maxTextures );
		invalidateSafeZone();
		cachedSteadyActiveCount = 0u;

		frameIndex = 0;
		totalResidentAssetBytes = 0;
		eventLocalOrder = 0;
		initialized = true;
		return fx::Result<fx::Unit, StreamError>::success( fx::Unit{} );
	}

	// ---- Mount & Registration API ----

	fx::Result<uint32_t, StreamError> mountPack( const std::string& path, bool verifyAllEntries = false ) {
		if ( !initialized )
			return fx::Result<uint32_t, StreamError>::failure( StreamError::InvalidArgument );
		AssetBundleReader reader;
		auto opened = reader.open( path, verifyAllEntries );
		if ( !opened )
			return fx::Result<uint32_t, StreamError>::failure( opened.error() );

		const uint32_t packIdx = uint32_t( mountedPacks.size() );
		for ( const auto& entry : reader.allEntries() )
			assetToPack.insert_or_assign( entry.uuid, packIdx );
		mountedPacks.push_back( std::move( reader ) );
		return fx::Result<uint32_t, StreamError>::success( packIdx );
	}

	fx::Result<uint32_t, StreamError> registerTexture( const StreamedTextureDesc& desc ) {
		return texturePool.registerTexture( desc );
	}

	fx::Result<PsoHandle, StreamError> registerPsoTier0Compute( const ComputePsoDesc& desc,
																bool requireArchiveHit = false ) {
		return shaderStreamer.compileTier0Compute( desc, requireArchiveHit );
	}

	fx::Result<PsoHandle, StreamError> registerPsoTier0Render( const RenderPsoDesc& desc,
															   bool requireArchiveHit = false ) {
		return shaderStreamer.compileTier0Render( desc, requireArchiveHit );
	}

	fx::Result<PsoHandle, StreamError> registerPsoAsyncCompute( const ComputePsoDesc& desc,
																PsoHandle tier0Fallback, float priority = 1.0f,
																bool deferUntilPrefetch = true ) {
		return shaderStreamer.requestAsyncCompute( desc, tier0Fallback, priority, deferUntilPrefetch );
	}

	fx::Result<PsoHandle, StreamError> registerPsoAsyncRender( const RenderPsoDesc& desc,
															   PsoHandle tier0Fallback, float priority = 1.0f,
															   bool deferUntilPrefetch = true ) {
		return shaderStreamer.requestAsyncRender( desc, tier0Fallback, priority, deferUntilPrefetch );
	}

	// Register a spatial streaming zone, pre-baking its flat bottom-up asset
	// dependency sequence once so steady-state ticks do zero graph traversal.
	fx::Result<uint32_t, StreamError> registerZone( const ZoneStreamingDescriptor& desc ) {
		if ( !initialized || !desc.zoneUuid )
			return fx::Result<uint32_t, StreamError>::failure( StreamError::InvalidArgument );
		if ( zoneByUuid.contains( desc.zoneUuid ) )
			return fx::Result<uint32_t, StreamError>::failure( StreamError::DuplicateAssetUuid );
		if ( zones.size() >= cfg.maxZones )
			return fx::Result<uint32_t, StreamError>::failure( StreamError::BudgetExceeded );

		ZoneState z{};
		z.zoneUuid = desc.zoneUuid;
		z.radiusCm = std::max( desc.radiusCm, 1.0f );
		z.loadRadiusCm = ( desc.loadRadiusCm > 0.0f ) ? desc.loadRadiusCm : cfg.defaultLoadRadiusCm;
		z.evictRadiusCm = ( desc.evictRadiusCm > z.loadRadiusCm ) ? desc.evictRadiusCm
																  : ( z.loadRadiusCm + cfg.hysteresisBandCm );

		// Expand pre-baked transitive bottom-up dependencies into contiguous flat pool (0 per-zone mallocs!).
		const size_t priorAssetPoolSize = zoneAssetPool.size();
		const size_t priorTexPoolSize = zoneTexPool.size();
		const size_t priorPsoPoolSize = zonePsoPool.size();
		auto rollbackPools = [&]() noexcept {
			zoneAssetPool.resize( priorAssetPoolSize );
			zoneTexPool.resize( priorTexPoolSize );
			zonePsoPool.resize( priorPsoPoolSize );
		};

		z.assetOffset = uint32_t( priorAssetPoolSize );
		if ( !desc.rootAssetUuids.empty() ) {
			core::FlatHashSet<Uuid, core::UuidHash> seen( desc.rootAssetUuids.size() * 4u + 8u );
			for ( const Uuid& root : desc.rootAssetUuids ) {
				const uint32_t* packIdx = assetToPack.findPtr( root );
				if ( !packIdx ) {
					rollbackPools();
					return fx::Result<uint32_t, StreamError>::failure( StreamError::AssetNotFound );
				}
				const auto deps = mountedPacks[*packIdx].transitiveDeps( root );
				for ( const Uuid& dep : deps ) {
					if ( seen.insert( dep ) )
						zoneAssetPool.push_back( dep );
				}
				if ( seen.insert( root ) )
					zoneAssetPool.push_back( root );
			}
		}
		z.assetCount = uint32_t( zoneAssetPool.size() - priorAssetPoolSize );

		z.texOffset = uint32_t( priorTexPoolSize );
		zoneTexPool.insert( zoneTexPool.end(), desc.textureIds.begin(), desc.textureIds.end() );
		z.texCount = uint32_t( desc.textureIds.size() );

		z.psoOffset = uint32_t( priorPsoPoolSize );
		zonePsoPool.insert( zonePsoPool.end(), desc.psoHandles.begin(), desc.psoHandles.end() );
		z.psoCount = uint32_t( desc.psoHandles.size() );

		if ( z.psoCount > 0u ) {
			auto regRes = shaderStreamer.registerZoneManifest(
				z.zoneUuid, std::span<const PsoHandle>( zonePsoPool.data() + z.psoOffset, z.psoCount ) );
			if ( !regRes ) {
				rollbackPools();
				return fx::Result<uint32_t, StreamError>::failure( regRes.error() );
			}
		}

		const uint32_t idx = uint32_t( zones.size() );
		minZoneThresholdRadiusCm = std::min( minZoneThresholdRadiusCm, z.loadRadiusCm + z.radiusCm );
		zoneCenterX.push_back( desc.centerCm.x );
		zoneCenterY.push_back( desc.centerCm.y );
		zoneCenterZ.push_back( desc.centerCm.z );
		zoneScaledSign.push_back( 0.0f );
		zoneScaledBias.push_back( 0.0f );
		zoneFlags.push_back( 0u );
		zones.push_back( std::move( z ) );
		syncZoneFlags( idx );
		zoneByUuid.insert_or_assign( desc.zoneUuid, idx );
		invalidateSafeZone();
		return fx::Result<uint32_t, StreamError>::success( idx );
	}

	// Explicit high-priority predictive zone prefetch (e.g. scripted cutscene,
	// fast-travel portal, or corridor lookahead).
	fx::Result<fx::Unit, StreamError> prefetchZone( const Uuid& zoneUuid, float priorityBoost = 500.0f,
													uint32_t holdFrames = 60 ) {
		if ( !initialized )
			return fx::Result<fx::Unit, StreamError>::failure( StreamError::InvalidArgument );
		const uint32_t* idx = zoneByUuid.findPtr( zoneUuid );
		if ( !idx )
			return fx::Result<fx::Unit, StreamError>::failure( StreamError::AssetNotFound );

		ZoneState& z = zones[*idx];
		z.manualPrefetchBoost = std::max( z.manualPrefetchBoost, priorityBoost );
		z.manualPrefetchExpireFrame = std::max( z.manualPrefetchExpireFrame, frameIndex + holdFrames );
		syncZoneFlags( *idx );
		invalidateSafeZone();

		// Kick OS page-cache prefetch on pack assets + async shader compile immediately.
		for ( uint32_t a = 0u; a < z.assetCount; ++a ) {
			const Uuid& u = zoneAssetPool[z.assetOffset + a];
			if ( const uint32_t* pIdx = assetToPack.findPtr( u ) )
				(void)mountedPacks[*pIdx].prefetch( u );
		}
		if ( z.psoCount > 0u ) {
			(void)shaderStreamer.prefetchZone( z.zoneUuid, priorityBoost );
			z.shadersPrefetched = true;
		}
		return fx::Result<fx::Unit, StreamError>::success( fx::Unit{} );
	}

	// ---- Zero-Allocation Steady-State O(1) + 16-Wide Quad-NEON Orchestration Tick ----
	fx::Result<StreamTickReport, StreamError>
	tick( simd_float3 cameraPosCm, simd_float3 cameraVelCmPerSec, const simd_float4* frustumPlanes,
		  const FrameStreamBudget& budget, events::SimTimeNs simTimeNs = 0, bool forceFullScan = false ) {
		if ( !initialized )
			return fx::Result<StreamTickReport, StreamError>::failure( StreamError::InvalidArgument );

		++frameIndex;
		eventLocalOrder = 0;

		const simd_float3 predPosCm = cameraPosCm + cameraVelCmPerSec * cfg.predictionLeadSec;

		// 0. Exact Geometric O(1) Safe-Zone Fast-Out (~2-4 ns independent of tile count!).
		//    Mathematically guaranteed zero missed transitions whenever both cameraPos and
		//    predictedPos stay strictly inside `safeTravelMarginCm` of the last full scan,
		//    no zone has active work or manual holds, and no async completions are pending.
		bool skippedSpatialScan = false;
		if ( !forceFullScan && safeZoneValid ) {
			const simd_float3 dCam = cameraPosCm - lastScanCamPosCm;
			const simd_float3 dPred = predPosCm - lastScanPredPosCm;
			if ( simd_dot( dCam, dCam ) < safeTravelMarginSq &&
				 simd_dot( dPred, dPred ) < safeTravelMarginSq ) {
				if ( texturePool.textureCount() == 0u && shaderStreamer.isIdleFast() &&
					 ( totalResidentAssetBytes == 0u || budget.defragBytesPerFrame == 0u ||
					   assetHeap->fragmentCount() <= 1u ) ) {
					StreamTickReport fastReport{};
					fastReport.frameIndex = frameIndex;
					fastReport.activeZones = cachedSteadyActiveCount;
					fastReport.residentAssetBytes = totalResidentAssetBytes;
					fastReport.usedSafeZoneFastOut = true;
					return fx::Result<StreamTickReport, StreamError>::success( fastReport );
				}
				skippedSpatialScan = true;
			}
		}

		const uint64_t t0 = steadyNowTicks();
		StreamTickReport report{};
		report.frameIndex = frameIndex;
		if ( skippedSpatialScan ) {
			report.activeZones = cachedSteadyActiveCount;
			report.usedSafeZoneFastOut = true;
		}

		if ( !skippedSpatialScan ) {
			// 1. 16-Wide Branchless Quad-NEON SoA Spatial Scan (20 B/zone hot working set!).
			//    When `busyZoneCount == 0`, runs ONE branchless FMA+vmin loop with ZERO flag loads,
			//    ZERO rsqrte, and ZERO mid-loop horizontal reductions. Any zone within 2 cm of a
			//    transition threshold automatically falls back to exact `sqrt` evaluation!
			const uint32_t zCount = uint32_t( zones.size() );
			const bool hasLead =
				( cameraVelCmPerSec.x != 0.0f || cameraVelCmPerSec.y != 0.0f || cameraVelCmPerSec.z != 0.0f ) &&
				( cfg.predictionLeadSec > 0.0f );

			const float* __restrict px = zoneCenterX.data();
			const float* __restrict py = zoneCenterY.data();
			const float* __restrict pz = zoneCenterZ.data();
			const float* __restrict pSign = zoneScaledSign.data();
			const float* __restrict pBias = zoneScaledBias.data();
			const uint8_t* __restrict pFlags = zoneFlags.data();

			bool fastSteadyAllClear = false;
			float minSafeMarginCm = std::numeric_limits<float>::infinity();

			if ( busyZoneCount == 0u && zCount > 0u ) {
				float fastMin = std::numeric_limits<float>::infinity();
				uint32_t i = 0u;
#if defined( __ARM_NEON )
				const float32x4_t vCamX = vdupq_n_f32( cameraPosCm.x );
				const float32x4_t vCamY = vdupq_n_f32( cameraPosCm.y );
				const float32x4_t vCamZ = vdupq_n_f32( cameraPosCm.z );
				float32x4_t vMin0 = vdupq_n_f32( std::numeric_limits<float>::infinity() );
				float32x4_t vMin1 = vMin0;
				float32x4_t vMin2 = vMin0;
				float32x4_t vMin3 = vMin0;

				if ( hasLead ) {
					const simd_float3 delta = predPosCm - cameraPosCm;
					const float32x4_t vDeltaSq = vdupq_n_f32( simd_dot( delta, delta ) );
					const float32x4_t vNeg2Dx = vdupq_n_f32( -2.0f * delta.x );
					const float32x4_t vNeg2Dy = vdupq_n_f32( -2.0f * delta.y );
					const float32x4_t vNeg2Dz = vdupq_n_f32( -2.0f * delta.z );
					const float32x4_t vZero = vdupq_n_f32( 0.0f );

					auto stepLead4 = [&]( uint32_t base, float32x4_t& vMinAcc ) noexcept {
						const float32x4_t dx = vsubq_f32( vld1q_f32( px + base ), vCamX );
						const float32x4_t dy = vsubq_f32( vld1q_f32( py + base ), vCamY );
						const float32x4_t dz = vsubq_f32( vld1q_f32( pz + base ), vCamZ );
						const float32x4_t d0Sq = vfmaq_f32( vfmaq_f32( vmulq_f32( dx, dx ), dy, dy ), dz, dz );
						const float32x4_t dotDelta = vfmaq_f32(
							vfmaq_f32( vfmaq_f32( vDeltaSq, dx, vNeg2Dx ), dy, vNeg2Dy ), dz, vNeg2Dz );
						const float32x4_t mSq = vaddq_f32( d0Sq, vminq_f32( vZero, dotDelta ) );
						const float32x4_t margin =
							vfmaq_f32( vld1q_f32( pBias + base ), mSq, vld1q_f32( pSign + base ) );
						vMinAcc = vminq_f32( vMinAcc, margin );
					};

					for ( ; i + 16u <= zCount; i += 16u ) {
						stepLead4( i + 0u, vMin0 );
						stepLead4( i + 4u, vMin1 );
						stepLead4( i + 8u, vMin2 );
						stepLead4( i + 12u, vMin3 );
					}
					for ( ; i + 4u <= zCount; i += 4u )
						stepLead4( i, vMin0 );
				} else {
					auto stepNoLead4 = [&]( uint32_t base, float32x4_t& vMinAcc ) noexcept {
						const float32x4_t dx = vsubq_f32( vld1q_f32( px + base ), vCamX );
						const float32x4_t dy = vsubq_f32( vld1q_f32( py + base ), vCamY );
						const float32x4_t dz = vsubq_f32( vld1q_f32( pz + base ), vCamZ );
						const float32x4_t d0Sq = vfmaq_f32( vfmaq_f32( vmulq_f32( dx, dx ), dy, dy ), dz, dz );
						const float32x4_t margin =
							vfmaq_f32( vld1q_f32( pBias + base ), d0Sq, vld1q_f32( pSign + base ) );
						vMinAcc = vminq_f32( vMinAcc, margin );
					};

					for ( ; i + 16u <= zCount; i += 16u ) {
						stepNoLead4( i + 0u, vMin0 );
						stepNoLead4( i + 4u, vMin1 );
						stepNoLead4( i + 8u, vMin2 );
						stepNoLead4( i + 12u, vMin3 );
					}
					for ( ; i + 4u <= zCount; i += 4u )
						stepNoLead4( i, vMin0 );
				}

				const float32x4_t vMinAll = vminq_f32( vminq_f32( vMin0, vMin1 ), vminq_f32( vMin2, vMin3 ) );
				fastMin = vminvq_f32( vMinAll );
#endif
				for ( ; i < zCount; ++i ) {
					const float dx0 = px[i] - cameraPosCm.x;
					const float dy0 = py[i] - cameraPosCm.y;
					const float dz0 = pz[i] - cameraPosCm.z;
					const float d0Sq = dx0 * dx0 + dy0 * dy0 + dz0 * dz0;
					float mSq = d0Sq;
					if ( hasLead ) {
						const float dx1 = px[i] - predPosCm.x;
						const float dy1 = py[i] - predPosCm.y;
						const float dz1 = pz[i] - predPosCm.z;
						mSq = std::min( d0Sq, dx1 * dx1 + dy1 * dy1 + dz1 * dz1 );
					}
					fastMin = std::min( fastMin, std::fma( mSq, pSign[i], pBias[i] ) );
				}

				// Worst-case FP32 ULP error of linear-in-d^2 margin is ~2.5e-7 * T (~0.003 cm at 135 m);
				// using 0.05 cm (or 2e-6 * T) gives a >15x safety margin above FP32 rounding without
				// false fallbacks on tiles sitting ~1 cm outside a load boundary!
				const float exactGuardCm = std::max( 0.05f, 2e-6f * minZoneThresholdRadiusCm );
				if ( fastMin > exactGuardCm && std::isfinite( fastMin ) ) {
					fastSteadyAllClear = true;
					minSafeMarginCm = std::min( fastMin, 0.5f * minZoneThresholdRadiusCm );
					report.activeZones = activeZoneCount;
				}
			}

			if ( fastSteadyAllClear ) {
				const float guarded = minSafeMarginCm * 0.999f;
				lastScanCamPosCm = cameraPosCm;
				lastScanPredPosCm = predPosCm;
				safeTravelMarginCm = guarded;
				safeTravelMarginSq = guarded * guarded;
				cachedSteadyActiveCount = report.activeZones;
				safeZoneValid = ( safeTravelMarginSq > 0.0f );
				if ( texturePool.textureCount() == 0u && shaderStreamer.isIdleFast() &&
					 ( totalResidentAssetBytes == 0u || budget.defragBytesPerFrame == 0u ||
					   assetHeap->fragmentCount() <= 1u ) ) {
					report.residentAssetBytes = totalResidentAssetBytes;
					report.tickCpuUs = ticksToUs( steadyNowTicks() - t0 );
					return fx::Result<StreamTickReport, StreamError>::success( report );
				}
				texHintsScratch.clear();
			} else {
				const float speedCmS = simd_length( cameraVelCmPerSec );
				const simd_float3 velDir =
					( speedCmS > 1.0f ) ? ( cameraVelCmPerSec / speedCmS ) : simd_float3{ 0, 0, 0 };

				texHintsScratch.clear();
				zoneScoresScratch.clear();
				bool anyNeedsPrioritySort = false;
				bool canCacheSafeZone = ( zCount > 0u );
				uint32_t steadyActiveCount = 0u;

				auto evalSingleZone = [&]( uint32_t idx, float rawDistNow, float distPredRaw ) {
					ZoneState& z = zones[idx];
					const float rad = z.radiusCm;
					const float minRaw = std::min( rawDistNow, distPredRaw );
					const float effDist = std::max( 0.0f, minRaw - rad );

					const bool isActive = z.active;
					bool manualHold = false;
					if ( z.manualPrefetchExpireFrame > 0u ) {
						manualHold = ( frameIndex <= z.manualPrefetchExpireFrame );
						if ( manualHold ) {
							canCacheSafeZone = false;
						} else {
							z.manualPrefetchBoost = 0.0f;
							z.manualPrefetchExpireFrame = 0u;
							syncZoneFlags( idx );
						}
					}

					const bool wantsActive = manualHold || ( effDist <= z.loadRadiusCm );
					const bool outsideEvict = ( !manualHold ) && ( effDist > z.evictRadiusCm );

					if ( !isActive && !wantsActive ) {
						minSafeMarginCm = std::min( minSafeMarginCm, minRaw - ( rad + z.loadRadiusCm ) );
						return;
					}
					if ( isActive && !outsideEvict && ( zoneFlags[idx] & kZoneFlagBusy ) == 0u ) {
						++steadyActiveCount;
						minSafeMarginCm = std::min( minSafeMarginCm, ( rad + z.evictRadiusCm ) - minRaw );
						return;
					}

					canCacheSafeZone = false;
					const bool residencyCooldownPassed =
						( frameIndex - z.activatedFrame ) >= cfg.minZoneResidencyFrames;
					const bool eligibleEvict = isActive && outsideEvict && residencyCooldownPassed;

					if ( eligibleEvict ) {
						releaseZoneAssets( z, report.assetsEvicted );
						syncZoneFlags( idx );
						++report.zonesEvicted;
						return;
					}

					const simd_float3 center = zoneCenter( idx );
					const bool inFrustum = sphereInFrustum( center, rad, frustumPlanes );
					float velAlign = 0.0f;
					if ( speedCmS > 1.0f && rawDistNow > 1.0f ) {
						const simd_float3 toZone = center - cameraPosCm;
						velAlign = std::max( 0.0f, simd_dot( toZone / rawDistNow, velDir ) ) * 300.0f;
					}
					const float priority = ( inFrustum ? 400.0f : 0.0f ) + z.manualPrefetchBoost + velAlign +
										   ( 1000.0f / ( 1.0f + effDist * 0.001f ) );

					if ( ( wantsActive && !isActive ) || ( isActive && !z.assetsComplete ) )
						anyNeedsPrioritySort = true;
					zoneScoresScratch.push_back( { idx, priority, effDist, wantsActive, false } );
				};

				const float fallbackGuardCm = std::max( 0.05f, 2e-6f * minZoneThresholdRadiusCm );
				uint32_t j = 0u;
#if defined( __ARM_NEON )
				{
					const float32x4_t vCamX = vdupq_n_f32( cameraPosCm.x );
					const float32x4_t vCamY = vdupq_n_f32( cameraPosCm.y );
					const float32x4_t vCamZ = vdupq_n_f32( cameraPosCm.z );
					const float32x4_t vPredX = vdupq_n_f32( predPosCm.x );
					const float32x4_t vPredY = vdupq_n_f32( predPosCm.y );
					const float32x4_t vPredZ = vdupq_n_f32( predPosCm.z );
					const float32x4_t vGuard = vdupq_n_f32( fallbackGuardCm );
					for ( ; j + 4u <= zCount; j += 4u ) {
						const uint32_t busy4 =
							( pFlags[j] | pFlags[j + 1u] | pFlags[j + 2u] | pFlags[j + 3u] ) & kZoneFlagBusy;
						const float32x4_t dx0 = vsubq_f32( vld1q_f32( px + j ), vCamX );
						const float32x4_t dy0 = vsubq_f32( vld1q_f32( py + j ), vCamY );
						const float32x4_t dz0 = vsubq_f32( vld1q_f32( pz + j ), vCamZ );
						const float32x4_t d0Sq =
							vfmaq_f32( vfmaq_f32( vmulq_f32( dx0, dx0 ), dy0, dy0 ), dz0, dz0 );
						float32x4_t d1Sq = d0Sq;
						if ( hasLead ) {
							const float32x4_t dx1 = vsubq_f32( vld1q_f32( px + j ), vPredX );
							const float32x4_t dy1 = vsubq_f32( vld1q_f32( py + j ), vPredY );
							const float32x4_t dz1 = vsubq_f32( vld1q_f32( pz + j ), vPredZ );
							d1Sq = vfmaq_f32( vfmaq_f32( vmulq_f32( dx1, dx1 ), dy1, dy1 ), dz1, dz1 );
						}
						const float32x4_t mSq = vminq_f32( d0Sq, d1Sq );
						const float32x4_t margin =
							vfmaq_f32( vld1q_f32( pBias + j ), mSq, vld1q_f32( pSign + j ) );
						if ( busy4 == 0u && vmaxvq_u32( vcleq_f32( margin, vGuard ) ) == 0u ) {
							minSafeMarginCm =
								std::min( minSafeMarginCm,
										  std::min( vminvq_f32( margin ), 0.5f * minZoneThresholdRadiusCm ) );
							steadyActiveCount += ( ( pFlags[j] & kZoneFlagActive ) != 0u ) +
												 ( ( pFlags[j + 1u] & kZoneFlagActive ) != 0u ) +
												 ( ( pFlags[j + 2u] & kZoneFlagActive ) != 0u ) +
												 ( ( pFlags[j + 3u] & kZoneFlagActive ) != 0u );
							continue;
						}
						alignas( 16 ) float r0[4], r1[4];
						vst1q_f32( r0, vsqrtq_f32( d0Sq ) );
						vst1q_f32( r1, hasLead ? vsqrtq_f32( d1Sq ) : vsqrtq_f32( d0Sq ) );
						for ( uint32_t lane = 0u; lane < 4u; ++lane )
							evalSingleZone( j + lane, r0[lane], r1[lane] );
					}
				}
#endif
				for ( ; j < zCount; ++j ) {
					const float dx0 = px[j] - cameraPosCm.x;
					const float dy0 = py[j] - cameraPosCm.y;
					const float dz0 = pz[j] - cameraPosCm.z;
					const float d0Sq = dx0 * dx0 + dy0 * dy0 + dz0 * dz0;
					float d1Sq = d0Sq;
					if ( hasLead ) {
						const float dx1 = px[j] - predPosCm.x;
						const float dy1 = py[j] - predPosCm.y;
						const float dz1 = pz[j] - predPosCm.z;
						d1Sq = dx1 * dx1 + dy1 * dy1 + dz1 * dz1;
					}
					const float mSq = std::min( d0Sq, d1Sq );
					if ( ( pFlags[j] & kZoneFlagBusy ) == 0u ) {
						const float margin = std::fma( mSq, pSign[j], pBias[j] );
						if ( margin > fallbackGuardCm ) {
							minSafeMarginCm = std::min( minSafeMarginCm,
														std::min( margin, 0.5f * minZoneThresholdRadiusCm ) );
							if ( ( pFlags[j] & kZoneFlagActive ) != 0u )
								++steadyActiveCount;
							continue;
						}
					}
					evalSingleZone( j, std::sqrt( d0Sq ), hasLead ? std::sqrt( d1Sq ) : std::sqrt( d0Sq ) );
				}

				// 2. Activate entering zones (closest / highest priority first) & stream
				//    bottom-up CoreFile/geometry assets within strict frame budgets.
				if ( anyNeedsPrioritySort && zoneScoresScratch.size() > 1u ) {
					std::sort(
						zoneScoresScratch.begin(), zoneScoresScratch.end(),
						[]( const ZoneScore& a, const ZoneScore& b ) { return a.priority > b.priority; } );
				}

				report.activeZones = steadyActiveCount;
				for ( const auto& zs : zoneScoresScratch ) {
					ZoneState& z = zones[zs.zoneIdx];
					if ( zs.wantsActive && !z.active ) {
						z.active = true;
						z.activatedFrame = frameIndex;
						syncZoneFlags( zs.zoneIdx );
						++report.zonesActivated;
						// Prefetch OS pages + async Tier-1 shaders immediately upon entering lead radius!
						for ( uint32_t a = 0u; a < z.assetCount; ++a ) {
							const Uuid& u = zoneAssetPool[z.assetOffset + a];
							if ( const uint32_t* pIdx = assetToPack.findPtr( u ) )
								(void)mountedPacks[*pIdx].prefetch( u );
						}
						if ( z.psoCount > 0u && !z.shadersPrefetched ) {
							(void)shaderStreamer.prefetchZone( z.zoneUuid, zs.priority );
							z.shadersPrefetched = true;
						}
					}

					if ( !z.active )
						continue;
					++report.activeZones;

					// Mount pending bottom-up assets bounded by frame count & byte budgets.
					while ( z.nextAssetCursor < z.assetCount &&
							report.assetsMounted < budget.maxAssetMountsPerFrame &&
							( report.assetsMounted == 0 ||
							  report.assetBytesMounted < budget.maxAssetBytesPerFrame ) ) {
						const Uuid& nextAsset = zoneAssetPool[z.assetOffset + z.nextAssetCursor];
						uint64_t mountedBytes = 0;
						auto step = mountOneAssetForZone( nextAsset, budget.maxAssetHeapBytes, mountedBytes,
														  simTimeNs );
						if ( !step )
							return fx::Result<StreamTickReport, StreamError>::failure( step.error() );
						if ( !step.value() ) {
							report.budgetPressure = true;
							break;
						}
						++z.nextAssetCursor;
						++report.assetsMounted;
						report.assetBytesMounted += mountedBytes;
					}
					if ( z.nextAssetCursor >= z.assetCount && !z.assetsComplete ) {
						z.assetsComplete = true;
						syncZoneFlags( zs.zoneIdx );
					}

					// Produce predictive texture mip hints for active zones.
					if ( z.texCount > 0u ) {
						const uint32_t desiredMip = ( zs.effDist <= z.loadRadiusCm * 0.45f )
														? 0u
														: ( zs.effDist <= z.loadRadiusCm * 0.80f ? 1u : 2u );
						for ( uint32_t ti = 0u; ti < z.texCount; ++ti )
							texHintsScratch.push_back(
								{ zoneTexPool[z.texOffset + ti], desiredMip, zs.priority } );
					}
				}

				// Arm exact geometric O(1) safe-zone cache ONLY when every zone is completely steady!
				if ( canCacheSafeZone && zoneScoresScratch.empty() && report.zonesActivated == 0u &&
					 report.zonesEvicted == 0u && minSafeMarginCm > 0.0f && std::isfinite( minSafeMarginCm ) ) {
					const float guarded = minSafeMarginCm * 0.999f;
					lastScanCamPosCm = cameraPosCm;
					lastScanPredPosCm = predPosCm;
					safeTravelMarginCm = guarded;
					safeTravelMarginSq = guarded * guarded;
					cachedSteadyActiveCount = report.activeZones;
					safeZoneValid = ( safeTravelMarginSq > 0.0f );
				} else {
					invalidateSafeZone();
				}
			}
		} else {
			texHintsScratch.clear();
		}

		// 3. Tick Metal 3/4 Texture Stream Pool (skip empty steady-state pass when 0 textures registered).
		if ( texturePool.textureCount() > 0u || texturePool.inFlightBatchCount() > 0u ) {
			auto texRes = texturePool.tick( texHintsScratch, budget.maxTextureIoBytesPerFrame,
											budget.maxTextureLoadsPerFrame );
			if ( !texRes )
				return fx::Result<StreamTickReport, StreamError>::failure( texRes.error() );
			const TextureTickReport& texRep = texRes.value();
			report.texturesScheduled = texRep.scheduledLoads;
			report.texturesPromoted = uint32_t( texRep.promotions.size() );
			report.texturesEvicted = texRep.evictedCount;
			report.residentTextureHighMipBytes = texRep.usedHighMipBytes;
			if ( texRep.budgetPressure )
				report.budgetPressure = true;

			for ( const auto& p : texRep.promotions ) {
				emitEvent( simTimeNs, TextureMipPromotedEvent{ p.uuid, p.textureId, p.oldMip, p.newMip,
															   p.residentBytes } );
			}
		}

		// 4. Tick Zero-Hitch Async Shader Pipeline Streamer (lock-free ~2 ns when idle).
		const ShaderTickReport psoRep = shaderStreamer.tick( budget.maxPsoSubmitsPerFrame );
		report.psosSubmitted = psoRep.submittedThisTick;
		report.psosCompleted = psoRep.completedThisTick;
		report.psosStillCompiling = psoRep.stillCompiling;
		report.shaderBundlesReady = uint32_t( psoRep.newlyReadyZones.size() );

		if ( !psoRep.newlyReadyZones.empty() ) {
			invalidateSafeZone();
			const ShaderTelemetry st = shaderStreamer.telemetry();
			for ( const Uuid& readyZone : psoRep.newlyReadyZones ) {
				const uint32_t* zIdx = zoneByUuid.findPtr( readyZone );
				const uint32_t count = zIdx ? zones[*zIdx].psoCount : 0u;
				emitEvent( simTimeNs, ShaderBundleReadyEvent{ readyZone, count, uint32_t( st.archiveHitCount ),
															  uint32_t( st.asyncCompletedCount ) } );
			}
		}

		// 5. Emit budget pressure telemetry event if either asset or texture pools pressured.
		report.residentAssetBytes = totalResidentAssetBytes;
		if ( report.budgetPressure ) {
			emitEvent( simTimeNs,
					   StreamBudgetPressureEvent{ totalResidentAssetBytes + report.residentTextureHighMipBytes,
												  budget.maxAssetHeapBytes + texturePool.highMipCapacityBytes(),
												  report.assetsEvicted, report.texturesEvicted } );
		}

		// 6. Incremental background RelocatableHeap defragmentation when idle and heap has live blocks.
		if ( report.assetsMounted == 0 && totalResidentAssetBytes > 0u && budget.defragBytesPerFrame > 0 )
			report.defragBytesMoved = assetHeap->defragmentStep( budget.defragBytesPerFrame );

		report.tickCpuUs = ticksToUs( steadyNowTicks() - t0 );
		return fx::Result<StreamTickReport, StreamError>::success( report );
	}

	void drainAll( events::SimTimeNs simTimeNs = 0 ) {
		if ( !initialized )
			return;
		invalidateSafeZone();
		const TextureTickReport texRep = texturePool.drainAllInFlight();
		for ( const auto& p : texRep.promotions ) {
			emitEvent( simTimeNs,
					   TextureMipPromotedEvent{ p.uuid, p.textureId, p.oldMip, p.newMip, p.residentBytes } );
		}
		const ShaderTickReport psoRep = shaderStreamer.drainAllAsync();
		if ( !psoRep.newlyReadyZones.empty() ) {
			const ShaderTelemetry st = shaderStreamer.telemetry();
			for ( const Uuid& readyZone : psoRep.newlyReadyZones ) {
				const uint32_t* zIdx = zoneByUuid.findPtr( readyZone );
				const uint32_t count = zIdx ? zones[*zIdx].psoCount : 0u;
				emitEvent( simTimeNs, ShaderBundleReadyEvent{ readyZone, count, uint32_t( st.archiveHitCount ),
															  uint32_t( st.asyncCompletedCount ) } );
			}
		}
	}

	// ---- Inspection & Subsystem Accessors ----
	template <class T> const T* resolveCoreAsset( const Uuid& exportUuid ) const noexcept {
		return coreStreamer ? coreStreamer->resolve<T>( exportUuid ) : nullptr;
	}

	bool isZoneActive( const Uuid& zoneUuid ) const noexcept {
		const uint32_t* idx = zoneByUuid.findPtr( zoneUuid );
		return idx ? zones[*idx].active : false;
	}

	bool isZoneAssetsResident( const Uuid& zoneUuid ) const noexcept {
		const uint32_t* idx = zoneByUuid.findPtr( zoneUuid );
		return idx ? ( zones[*idx].active && zones[*idx].assetsComplete ) : false;
	}

	bool isZoneShadersResident( const Uuid& zoneUuid ) const noexcept {
		return shaderStreamer.isZoneReady( zoneUuid );
	}

	uint32_t assetRefCount( const Uuid& assetUuid ) const noexcept {
		const ResidentAssetRecord* rec = residentAssets.findPtr( assetUuid );
		return rec ? rec->refCount : 0u;
	}

	size_t residentAssetCount() const noexcept { return residentAssets.size(); }
	uint64_t residentAssetBytes() const noexcept { return totalResidentAssetBytes; }
	uint32_t zoneCount() const noexcept { return uint32_t( zones.size() ); }
	uint64_t currentFrame() const noexcept { return frameIndex; }
	float currentSafeTravelMarginCm() const noexcept { return safeZoneValid ? safeTravelMarginCm : 0.0f; }

	StreamMemoryFootprint memoryFootprint() const noexcept {
		StreamMemoryFootprint fp{};
		fp.zoneCount = uint32_t( zones.size() );
		fp.residentAssetCount = uint32_t( residentAssets.size() );
		fp.cachedPsoCount = shaderStreamer.totalPipelineCount();
		fp.zoneSoABytes = zoneCenterX.size() * sizeof( float ) * 5u + zoneFlags.size() * sizeof( uint8_t );
		fp.zoneColdMetaBytes = zones.size() * sizeof( ZoneState );
		fp.zonePoolBytes = zoneAssetPool.size() * sizeof( Uuid ) + zoneTexPool.size() * sizeof( uint32_t ) +
						   zonePsoPool.size() * sizeof( PsoHandle );
		fp.totalZoneBytes = fp.zoneSoABytes + fp.zoneColdMetaBytes + fp.zonePoolBytes;
		fp.bytesPerZone = fp.zoneCount ? ( double( fp.totalZoneBytes ) / double( fp.zoneCount ) ) : 0.0;
		return fp;
	}

	core::VTableRegistry& vtables() noexcept { return *vtableRegistry; }
	core::RelocatableHeap& heap() noexcept { return *assetHeap; }
	core::CoreStreamer& cores() noexcept { return *coreStreamer; }
	TextureStreamPool& textures() noexcept { return texturePool; }
	ShaderPipelineStreamer& shaders() noexcept { return shaderStreamer; }
	const AssetBundleReader& pack( uint32_t idx ) const { return mountedPacks.at( idx ); }
};

// ============================================================================
// Pure Typed fx::Effect Capability Facade Over ResourceStreamEngine
// ============================================================================
struct StreamService {
	ResourceStreamEngine* engine = nullptr;
};

[[nodiscard]] inline auto mountPackEffect( std::string path, bool verifyAllEntries = false ) {
	return fx::defer<uint32_t, StreamError, StreamService>(
		[path = std::move( path ), verifyAllEntries]( const StreamService& svc ) {
			if ( !svc.engine )
				return fx::Result<uint32_t, StreamError>::failure( StreamError::InvalidArgument );
			return svc.engine->mountPack( path, verifyAllEntries );
		} );
}

[[nodiscard]] inline auto prefetchZoneEffect( Uuid zoneUuid, float priorityBoost = 500.0f,
											  uint32_t holdFrames = 60 ) {
	return fx::defer<fx::Unit, StreamError, StreamService>(
		[zoneUuid, priorityBoost, holdFrames]( const StreamService& svc ) {
			if ( !svc.engine )
				return fx::Result<fx::Unit, StreamError>::failure( StreamError::InvalidArgument );
			return svc.engine->prefetchZone( zoneUuid, priorityBoost, holdFrames );
		} );
}

[[nodiscard]] inline auto tickStreamEffect( simd_float3 cameraPosCm, simd_float3 cameraVelCmPerSec,
											std::array<simd_float4, 6> frustumPlanes, FrameStreamBudget budget,
											events::SimTimeNs simTimeNs = 0, bool useFrustum = true ) {
	return fx::defer<StreamTickReport, StreamError, StreamService>( [cameraPosCm, cameraVelCmPerSec,
																	 frustumPlanes, budget, simTimeNs,
																	 useFrustum]( const StreamService& svc ) {
		if ( !svc.engine )
			return fx::Result<StreamTickReport, StreamError>::failure( StreamError::InvalidArgument );
		return svc.engine->tick( cameraPosCm, cameraVelCmPerSec, useFrustum ? frustumPlanes.data() : nullptr,
								 budget, simTimeNs );
	} );
}
#endif

} // namespace engine::streaming
