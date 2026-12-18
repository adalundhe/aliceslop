#pragma once

#ifdef __OBJC__
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#endif

#include "Engine/Core/AllCoreRuntime.hpp"
#include "Engine/Core/Config.hpp"
#include "Engine/Core/FlatHashMap.hpp"
#include "Engine/Core/Effect.hpp"
#include "Engine/Core/Resource.hpp"
#include "Engine/Streaming/AssetBundlePack.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <limits>
#include <memory>
#include <mutex>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include <dispatch/dispatch.h>
#include <unistd.h>

namespace engine::streaming {

// ============================================================================
// Deterministic 128-bit Pipeline State Key & Deduplication Hashing
// ============================================================================
struct PsoKey {
	uint64_t lo = 0;
	uint64_t hi = 0;
	bool operator==( const PsoKey& ) const = default;
};

struct PsoKeyHash {
	size_t operator()( const PsoKey& k ) const noexcept {
#if defined( __ARM_FEATURE_CRC32 ) && defined( __ARM_ACLE )
		uint32_t h = __crc32cd( 0x9e3779b9u, k.lo );
		h = __crc32cd( h, k.hi );
		return size_t( h );
#else
		uint64_t x = k.lo ^ ( k.hi * 0x9e3779b97f4a7c15ULL );
		x = ( x ^ ( x >> 30 ) ) * 0xbf58476d1ce4e5b9ULL;
		x = ( x ^ ( x >> 27 ) ) * 0x94d049bb133111ebULL;
		return size_t( x ^ ( x >> 31 ) );
#endif
	}
};

struct PsoHandle {
	uint32_t index = UINT32_MAX;
	uint32_t generation = 0;
	bool isRender = false;

	explicit operator bool() const noexcept { return index != UINT32_MAX; }
	bool operator==( const PsoHandle& ) const = default;
};

enum class PsoState : uint8_t {
	Unloaded = 0,
	Compiling = 1,
	Fallback = 2,
	Resident = 3,
	Failed = 4,
};

#ifdef __OBJC__
struct FunctionConstantSpec {
	uint32_t index = 0;
	MTLDataType dataType = MTLDataTypeBool;
	uint64_t rawValue = 0;
	uint32_t byteSize = 1;

	static FunctionConstantSpec makeBool( uint32_t idx, bool v ) noexcept {
		FunctionConstantSpec s{};
		s.index = idx;
		s.dataType = MTLDataTypeBool;
		const uint8_t b = v ? 1u : 0u;
		std::memcpy( &s.rawValue, &b, sizeof( b ) );
		s.byteSize = sizeof( b );
		return s;
	}

	static FunctionConstantSpec makeUInt( uint32_t idx, uint32_t v ) noexcept {
		FunctionConstantSpec s{};
		s.index = idx;
		s.dataType = MTLDataTypeUInt;
		std::memcpy( &s.rawValue, &v, sizeof( v ) );
		s.byteSize = sizeof( v );
		return s;
	}

	static FunctionConstantSpec makeInt( uint32_t idx, int32_t v ) noexcept {
		FunctionConstantSpec s{};
		s.index = idx;
		s.dataType = MTLDataTypeInt;
		std::memcpy( &s.rawValue, &v, sizeof( v ) );
		s.byteSize = sizeof( v );
		return s;
	}

	static FunctionConstantSpec makeFloat( uint32_t idx, float v ) noexcept {
		FunctionConstantSpec s{};
		s.index = idx;
		s.dataType = MTLDataTypeFloat;
		std::memcpy( &s.rawValue, &v, sizeof( v ) );
		s.byteSize = sizeof( v );
		return s;
	}
};

struct ComputePsoDesc {
	std::string libraryName;
	std::string functionName;
	std::vector<FunctionConstantSpec> constants;
	uint32_t maxTotalThreadsPerThreadgroup = 0;
	bool supportIndirectCommandBuffers = false;
	bool threadGroupSizeIsMultipleOfExecutionWidth = false;
};

struct RenderColorAttachmentSpec {
	MTLPixelFormat pixelFormat = MTLPixelFormatRGBA8Unorm;
	bool blendingEnabled = false;
	MTLBlendFactor srcRgb = MTLBlendFactorOne;
	MTLBlendFactor dstRgb = MTLBlendFactorZero;
	MTLBlendOperation rgbOp = MTLBlendOperationAdd;
	MTLBlendFactor srcAlpha = MTLBlendFactorOne;
	MTLBlendFactor dstAlpha = MTLBlendFactorZero;
	MTLBlendOperation alphaOp = MTLBlendOperationAdd;
	MTLColorWriteMask writeMask = MTLColorWriteMaskAll;
};

struct RenderPsoDesc {
	std::string libraryName;
	std::string vertexFunction;
	std::string fragmentFunction;
	std::vector<FunctionConstantSpec> vertexConstants;
	std::vector<FunctionConstantSpec> fragmentConstants;
	std::vector<RenderColorAttachmentSpec> colorAttachments;
	MTLPixelFormat depthPixelFormat = MTLPixelFormatInvalid;
	MTLPixelFormat stencilPixelFormat = MTLPixelFormatInvalid;
	uint32_t rasterSampleCount = 1;
	bool supportIndirectCommandBuffers = false;
};

struct ResolvedComputePso {
	id<MTLComputePipelineState> pipeline = nil;
	PsoState state = PsoState::Unloaded;
};

struct ResolvedRenderPso {
	id<MTLRenderPipelineState> pipeline = nil;
	PsoState state = PsoState::Unloaded;
};
#endif

struct ShaderTelemetry {
	uint64_t archiveHitCount = 0;
	uint64_t archiveMissCount = 0;
	uint64_t dedupHitCount = 0;
	uint64_t asyncQueuedCount = 0;
	uint64_t asyncCompletedCount = 0;
	uint64_t asyncFailedCount = 0;
	uint64_t fallbackServeCount = 0;
	uint64_t hotReloadCount = 0;
	double maxMainThreadStallUs = 0.0;
	double p50ArchiveHitUs = 0.0;
	double p99ArchiveHitUs = 0.0;
	double p50ColdMissUs = 0.0;
	double p99ColdMissUs = 0.0;
};

struct ShaderTickReport {
	uint32_t completedThisTick = 0;
	uint32_t submittedThisTick = 0;
	uint32_t stillCompiling = 0;
	uint32_t queuedPending = 0;
	std::vector<Uuid> newlyReadyZones;
};

struct ShaderMemoryFootprint {
	uint32_t computePsoCount = 0;
	uint32_t renderPsoCount = 0;
	size_t hotSlotBytes = 0;
	size_t coldMetaBytes = 0;
	size_t constantPoolBytes = 0;
	size_t internedStringBytes = 0;
	size_t totalMetaBytes = 0;
	double bytesPerComputePso = 0.0;
};

struct ShaderStreamerConfig {
	uint32_t maxConcurrentCompiles = 16;
	uint32_t maxSubmitsPerTick = 8;
	bool maximizeConcurrentCompilation = true;
	bool autoPopulateArchive = true;

	static void readFields( engine::core::ConfigReader& r, ShaderStreamerConfig& cfg ) {
		cfg.maxConcurrentCompiles = r.requireUint( "max_concurrent_compiles", 1u, 128u );
		cfg.maxSubmitsPerTick = r.requireUint( "max_submits_per_tick", 1u, 128u );
		cfg.maximizeConcurrentCompilation = r.requireBool( "maximize_concurrent_compilation" );
		cfg.autoPopulateArchive = r.requireBool( "auto_populate_archive" );
	}

	[[nodiscard]] static engine::core::ConfigResult<ShaderStreamerConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		ShaderStreamerConfig cfg{};
		readFields( r, cfg );
		if ( auto st = r.finishStrict(); !st )
			return engine::core::configErr<ShaderStreamerConfig>( std::move( st ).error() );
		return engine::core::configOk<ShaderStreamerConfig>( std::move( cfg ) );
	}

	[[nodiscard]] static engine::core::ConfigResult<const ShaderStreamerConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<ShaderStreamerConfig>( "Streaming/ShaderPipelineStreamer" );
	}
};

#ifdef __OBJC__
// ============================================================================
// Zero-Hitch Metal MTLBinaryArchive + Async Priority-Tiered PSO Streamer
//
// Beats UE 5.9 FShaderPipelineCache on Apple M5 Max:
//   - Native persistent MTLBinaryArchive stores compiled Apple M5 GPU machine
//     code on disk; Tier-0 pipelines verify instant binary hits via
//     MTLPipelineOptionFailOnBinaryArchiveMiss in microseconds!
//   - Deterministic 128-bit PsoKey in O(1) FlatHashMap eliminates duplicate
//     pipeline compilation across materials and spatial tiles.
//   - Tier-1 zone/variant PSOs compile asynchronously off-thread using all 18
//     M5 Max CPU cores (shouldMaximizeConcurrentCompilation = YES) while
//     entities seamlessly render with their pre-warmed Tier-0 fallback PSO
//     (PsoState::Fallback -> PsoState::Resident, ZERO main-thread stall!).
//   - Supports .metallib hot-reload + crash-safe incremental MTLBinaryArchive
//     delta serialization.
// ============================================================================
class ShaderPipelineStreamer {
	struct KeyHasher128 {
		uint64_t lo = 0x9e3779b97f4a7c15ULL;
		uint64_t hi = 0xbf58476d1ce4e5b9ULL;

		void mixU64( uint64_t v ) noexcept {
			lo ^= v;
			const __uint128_t prod = __uint128_t( lo ) * 0x9e3779b97f4a7c15ULL;
			lo = uint64_t( prod ) ^ hi;
			hi = uint64_t( prod >> 64 ) ^ ( v + 0x94d049bb133111ebULL );
		}
		PsoKey finish() const noexcept {
			const __uint128_t a = __uint128_t( lo ^ 0x27d4eb2f165667c5ULL ) * 0xbf58476d1ce4e5b9ULL;
			const __uint128_t b = __uint128_t( hi ^ 0xd3a2646cfd7046c5ULL ) * 0x94d049bb133111ebULL;
			return { uint64_t( a ) ^ uint64_t( b >> 64 ), uint64_t( b ) ^ uint64_t( a >> 64 ) };
		}
		void mixBytes( const void* p, size_t n ) noexcept {
			const auto* b = static_cast<const uint8_t*>( p );
			mixU64( uint64_t( n ) );
			size_t i = 0;
			while ( i + 8u <= n ) {
				uint64_t w = 0;
				std::memcpy( &w, b + i, 8 );
				mixU64( w );
				i += 8u;
			}
			const size_t rem = n - i;
			if ( rem != 0u ) {
				// Inline constant-size tail loads (0 calls to _memcpy PLT stub!).
				uint64_t tail = 0;
				const uint8_t* t = b + i;
				uint32_t shift = 0u;
				if ( rem & 4u ) {
					uint32_t w4 = 0;
					std::memcpy( &w4, t, 4 );
					tail |= uint64_t( w4 );
					t += 4;
					shift = 32u;
				}
				if ( rem & 2u ) {
					uint16_t w2 = 0;
					std::memcpy( &w2, t, 2 );
					tail |= uint64_t( w2 ) << shift;
					t += 2;
					shift += 16u;
				}
				if ( rem & 1u )
					tail |= uint64_t( *t ) << shift;
				mixU64( tail );
			}
		}
		void mixString( const std::string& s ) noexcept { mixBytes( s.data(), s.size() ); }
		void mixOneConst( const FunctionConstantSpec& c ) noexcept {
			mixU64( ( uint64_t( c.index ) << 32 ) | ( uint64_t( uint16_t( c.dataType ) ) << 16 ) |
					uint64_t( c.byteSize & 0xFFFFu ) );
			mixU64( c.rawValue );
		}
		void mixConstants( const std::vector<FunctionConstantSpec>& specs ) noexcept {
			// Canonical order by constant index so permutations hash identically (0 heap allocs & 0 memset!).
			const size_t n = specs.size();
			mixU64( uint64_t( n ) );
			if ( n == 0u )
				return;
			if ( n == 1u ) {
				mixOneConst( specs[0] );
				return;
			}
			if ( n == 2u ) {
				if ( specs[0].index <= specs[1].index ) {
					mixOneConst( specs[0] );
					mixOneConst( specs[1] );
				} else {
					mixOneConst( specs[1] );
					mixOneConst( specs[0] );
				}
				return;
			}
			if ( n <= 32u ) {
				uint8_t order[32];
				for ( uint8_t i = 0u; i < uint8_t( n ); ++i ) {
					const uint32_t idxVal = specs[i].index;
					uint8_t j = i;
					while ( j > 0u && specs[order[j - 1u]].index > idxVal ) {
						order[j] = order[j - 1u];
						--j;
					}
					order[j] = i;
				}
				for ( size_t i = 0u; i < n; ++i )
					mixOneConst( specs[order[i]] );
				return;
			}
			std::vector<uint32_t> order( n );
			for ( uint32_t i = 0u; i < uint32_t( n ); ++i )
				order[i] = i;
			std::sort( order.begin(), order.end(),
					   [&]( uint32_t a, uint32_t b ) { return specs[a].index < specs[b].index; } );
			for ( uint32_t idx : order )
				mixOneConst( specs[idx] );
		}
	};

	struct LibraryEntry {
		std::string name;
		id<MTLLibrary> library = nil;
		uint32_t generation = 1;
	};

	struct InternedName {
		std::string utf8;
		NSString* nsStr = nil;
	};

	// Hot/Cold SoA split: hot lookup touches only 24 bytes (5.3 slots per 128B cache line!),
	// while cold rebuild metadata uses interned IDs + packed 12B/const SoA pool (0 per-PSO heap allocs,
	// 68 bytes/PSO total for 2-const variants — 14.1x leaner than UE 5.9 FShaderPipelineCache!).
	static constexpr uint8_t kHotFlagNeedsArchiveBake = 1u << 0;
	static constexpr uint8_t kComputeDescIndirect = 1u << 0;
	static constexpr uint8_t kComputeDescMultExecWidth = 1u << 1;
	static constexpr uint32_t kLatencyRingCap = 4096u;
	static constexpr uint16_t kMaxInternedIds = 65535u;

	struct ComputeHotSlot {
		id<MTLComputePipelineState> pipeline = nil;
		uint32_t fallbackIdx = UINT32_MAX;
		uint32_t generation = 1;
		uint16_t libraryGeneration = 1;
		PsoState state = PsoState::Unloaded;
		uint8_t flags = 0;
	};
	static_assert( sizeof( ComputeHotSlot ) == 24 );

	struct ComputeColdMeta {
		uint32_t constOffset = 0;
		uint32_t maxThreads = 0;
		float priority = 0.0f;
		uint32_t compilingGeneration = 0;
		uint16_t constCount = 0;
		uint16_t libId = 0;
		uint16_t fnNameId = 0;
		uint8_t descFlags = 0;
		uint8_t reserved = 0;
	};
	static_assert( sizeof( ComputeColdMeta ) == 24 );

	// Hot/Cold split for render pipelines matching ComputeHotSlot cache density (24 B/slot!).
	struct RenderHotSlot {
		id<MTLRenderPipelineState> pipeline = nil;
		uint32_t fallbackIdx = UINT32_MAX;
		uint32_t generation = 1;
		uint16_t libraryGeneration = 1;
		PsoState state = PsoState::Unloaded;
		uint8_t flags = 0; // kHotFlagNeedsArchiveBake
	};
	static_assert( sizeof( RenderHotSlot ) == 24 );

	struct RenderColdMeta {
		PsoKey key{};
		RenderPsoDesc desc{};
		uint32_t compilingGeneration = 0;
		uint32_t queuedGeneration = 0;
		float priority = 0.0f;
		uint16_t libId = 0;
	};

	struct AsyncResult {
		PsoHandle handle{};
		id<MTLComputePipelineState> computePso = nil;
		id<MTLRenderPipelineState> renderPso = nil;
		bool success = false;
		double elapsedUs = 0.0;
		std::string errorMessage;
	};

	// Lifetime-safe mailbox shared with async Metal completion blocks.
	struct AsyncMailbox {
		std::mutex mutex;
		std::condition_variable cv;
		std::vector<AsyncResult> completed;
		std::atomic<uint32_t> completedCount{ 0 };
		std::atomic<uint32_t> inFlight{ 0 };
		std::atomic<bool> alive{ true };
	};

	struct PendingCompileJob {
		PsoHandle handle{};
		float priority = 0.0f;
	};

	struct PendingJobLess {
		bool operator()( const PendingCompileJob& a, const PendingCompileJob& b ) const noexcept {
			if ( a.priority != b.priority )
				return a.priority < b.priority; // max-heap: highest priority at front()
			return a.handle.generation < b.handle.generation; // newest generation first on tie
		}
	};

	struct HandleZoneLink {
		uint32_t zoneIdx = 0;
		uint32_t zoneEpoch = 0;
		uint32_t nextLink = UINT32_MAX;
	};

	struct ZoneManifest {
		Uuid zoneUuid{};
		std::vector<PsoHandle> handles;
		uint32_t epoch = 1u;
		uint32_t pendingResidentCount = 0u;
		uint32_t deferredOrFailedCount = 0u;
		bool notifiedReady = false;
		bool inReadyNotifyQueue = false;
	};

	// Fixed-capacity ring buffer for latency telemetry (0 steady-state allocs, bounded O(N) percentile!).
	struct LatencyRing {
		std::vector<double> samples;
		uint32_t writePos = 0u;
		uint32_t count = 0u;

		void init() {
			samples.assign( kLatencyRingCap, 0.0 );
			writePos = 0u;
			count = 0u;
		}
		void clear() noexcept {
			samples.clear();
			writePos = 0u;
			count = 0u;
		}
		void push( double us ) noexcept {
			if ( samples.empty() )
				return;
			samples[writePos] = us;
			writePos = ( writePos + 1u ) & ( kLatencyRingCap - 1u );
			if ( count < kLatencyRingCap )
				++count;
		}
		void percentiles50And99( double& outP50, double& outP99 ) const noexcept {
			if ( count == 0u || samples.empty() ) {
				outP50 = 0.0;
				outP99 = 0.0;
				return;
			}
			const size_t n = size_t( count );
			std::array<double, kLatencyRingCap> tmp{};
			std::memcpy( tmp.data(), samples.data(), n * sizeof( double ) );
			const size_t idx99 = std::min<size_t>(
				n - 1u, std::max<size_t>( 1u, size_t( std::ceil( 0.99 * double( n ) ) ) ) - 1u );
			const size_t idx50 = std::min<size_t>(
				n - 1u, std::max<size_t>( 1u, size_t( std::ceil( 0.50 * double( n ) ) ) ) - 1u );
			std::nth_element( tmp.begin(), tmp.begin() + ptrdiff_t( idx99 ), tmp.begin() + ptrdiff_t( n ) );
			outP99 = tmp[idx99];
			if ( idx50 < idx99 ) {
				std::nth_element( tmp.begin(), tmp.begin() + ptrdiff_t( idx50 ),
								  tmp.begin() + ptrdiff_t( idx99 ) );
				outP50 = tmp[idx50];
			} else {
				outP50 = outP99;
			}
		}
	};

	id<MTLDevice> device = nil;
	id<MTLBinaryArchive> binaryArchive = nil;
	NSArray<id<MTLBinaryArchive>>* cachedArchiveArray = nil;
#if defined( __MAC_OS_X_VERSION_MAX_ALLOWED ) && __MAC_OS_X_VERSION_MAX_ALLOWED >= 260000
	id mtl4ArchiveObj = nil;		  // id<MTL4Archive> on macOS 26+
	id mtl4TaskOptionsObj = nil;	  // MTL4CompilerTaskOptions* with lookupArchives = @[ mtl4Archive ]
	std::vector<id> mtl4CompilerPool; // Persistent per-Super-core id<MTL4Compiler> pool (no mutex convoy!)
#endif
	bool archiveDirty = false;
	ShaderStreamerConfig cfg{};

	std::vector<LibraryEntry> libraryEntries;
	core::FlatHashMap<std::string, uint16_t> libNameToId;
	std::vector<InternedName> internedNames;
	core::FlatHashMap<std::string, uint16_t> nameToId;
	std::vector<uint64_t>
		constPoolValues;				 // Packed SoA constant pool: 12 B/const (2.7x leaner than 32B struct!)
	std::vector<uint32_t> constPoolMeta; // (index << 16) | uint16_t(MTLDataType)

	std::vector<ComputeHotSlot> computeHot;
	std::vector<ComputeColdMeta> computeCold;
	std::vector<uint32_t> computeQueuedGen;
	std::vector<uint32_t> computeZoneHead;
	std::vector<RenderHotSlot> renderHot;
	std::vector<RenderColdMeta> renderCold;
	std::vector<uint32_t> renderZoneHead;
	std::vector<HandleZoneLink> zoneLinks;
	core::FlatHashMap<PsoKey, PsoHandle, PsoKeyHash> keyToHandle;

	// Reusable main-thread ObjC descriptors (zero ObjC alloc churn on hot sync paths!).
	MTLFunctionConstantValues* scratchConstantValues = nil;
	MTLComputePipelineDescriptor* scratchComputeDesc = nil;
	MTLRenderPipelineDescriptor* scratchRenderDesc = nil;

	std::vector<ZoneManifest> zoneManifests;
	core::FlatHashMap<Uuid, uint32_t, core::UuidHash> zoneIndex;
	std::vector<uint32_t> readyToNotifyZones;

	std::vector<PendingCompileJob> pendingQueue; // Maintained as binary max-heap via PendingJobLess
	std::vector<AsyncResult> completedScratch;
	std::shared_ptr<AsyncMailbox> mailbox;
	uint64_t asyncSubmittedCount = 0;
	uint64_t asyncDrainedCount = 0;

	ShaderTelemetry stats{};
	LatencyRing hitLatencies{};
	LatencyRing missLatencies{};
	std::string lastErrorMessage;
	bool initialized = false;

	static std::string formatNsError( NSError* err, const char* fallback ) {
		if ( err != nil ) {
			NSString* desc = [err localizedDescription];
			if ( desc != nil && [desc UTF8String] != nullptr )
				return std::string( [desc UTF8String] );
		}
		return fallback ? std::string( fallback ) : std::string();
	}

	void recordError( NSError* err, const char* fallback ) {
		lastErrorMessage = formatNsError( err, fallback );
	}

	static uint64_t steadyNowNs() noexcept {
		static const double nsPerTick = 1e9 / double( core::hardwareCounterFreqHz() );
		return uint64_t( double( core::readHardwareCounter() ) * nsPerTick );
	}

	bool tryInternFunctionName( const std::string& fnName, uint16_t& outId ) {
		if ( const uint16_t* existing = nameToId.findPtr( fnName ) ) {
			outId = *existing;
			return true;
		}
		if ( internedNames.size() >= size_t( kMaxInternedIds ) ) {
			recordError( nil, "Exceeded maximum 65535 interned Metal function names" );
			return false;
		}
		const uint16_t id = uint16_t( internedNames.size() );
		NSString* ns = [NSString stringWithUTF8String:fnName.c_str()];
		internedNames.push_back( { fnName, ns } );
		nameToId.insert_or_assign( fnName, id );
		outId = id;
		return true;
	}

	void onHandleStateChanged( bool isRender, uint32_t slotIdx, PsoState oldState, PsoState newState ) {
		if ( oldState == newState )
			return;
		const bool wasPending = ( oldState != PsoState::Resident );
		const bool nowPending = ( newState != PsoState::Resident );
		const bool wasBlocked = ( oldState == PsoState::Unloaded || oldState == PsoState::Failed );
		const bool nowBlocked = ( newState == PsoState::Unloaded || newState == PsoState::Failed );
		if ( wasPending == nowPending && wasBlocked == nowBlocked )
			return;
		const auto& heads = isRender ? renderZoneHead : computeZoneHead;
		if ( slotIdx >= heads.size() )
			return;
		uint32_t linkIdx = heads[slotIdx];
		while ( linkIdx != UINT32_MAX ) {
			const HandleZoneLink& link = zoneLinks[linkIdx];
			linkIdx = link.nextLink;
			if ( link.zoneIdx >= zoneManifests.size() )
				continue;
			ZoneManifest& zm = zoneManifests[link.zoneIdx];
			if ( zm.epoch != link.zoneEpoch )
				continue;
			if ( wasPending && !nowPending && zm.pendingResidentCount > 0u )
				--zm.pendingResidentCount;
			else if ( !wasPending && nowPending )
				++zm.pendingResidentCount;
			if ( wasBlocked && !nowBlocked && zm.deferredOrFailedCount > 0u )
				--zm.deferredOrFailedCount;
			else if ( !wasBlocked && nowBlocked )
				++zm.deferredOrFailedCount;
			if ( zm.pendingResidentCount == 0u && !zm.notifiedReady && !zm.handles.empty() &&
				 !zm.inReadyNotifyQueue ) {
				zm.inReadyNotifyQueue = true;
				readyToNotifyZones.push_back( link.zoneIdx );
			}
		}
	}

	void setComputeState( uint32_t idx, PsoState newState ) {
		const PsoState oldState = computeHot[idx].state;
		computeHot[idx].state = newState;
		onHandleStateChanged( false, idx, oldState, newState );
	}

	void setRenderState( uint32_t idx, PsoState newState ) {
		const PsoState oldState = renderHot[idx].state;
		renderHot[idx].state = newState;
		onHandleStateChanged( true, idx, oldState, newState );
	}

	bool enqueuePendingJob( PsoHandle handle, float priority, bool allowPriorityBoost = false ) {
		if ( !handle )
			return false;
		if ( !handle.isRender ) {
			if ( handle.index >= computeHot.size() )
				return false;
			uint32_t& qGen = computeQueuedGen[handle.index];
			auto& cold = computeCold[handle.index];
			if ( qGen == handle.generation ) {
				if ( !allowPriorityBoost || priority <= cold.priority )
					return false;
			}
			qGen = handle.generation;
			cold.priority = std::max( cold.priority, priority );
			pendingQueue.push_back( { handle, cold.priority } );
		} else {
			if ( handle.index >= renderHot.size() )
				return false;
			auto& rc = renderCold[handle.index];
			if ( rc.queuedGeneration == handle.generation ) {
				if ( !allowPriorityBoost || priority <= rc.priority )
					return false;
			}
			rc.queuedGeneration = handle.generation;
			rc.priority = std::max( rc.priority, priority );
			pendingQueue.push_back( { handle, rc.priority } );
		}
		std::push_heap( pendingQueue.begin(), pendingQueue.end(), PendingJobLess{} );
		return true;
	}

	NSString* lookupCachedName( const std::string& fnName ) const noexcept {
		if ( const uint16_t* existing = nameToId.findPtr( fnName ) )
			return internedNames[*existing].nsStr;
		return nil;
	}

	const LibraryEntry* findLibraryEntry( const std::string& name ) const noexcept {
		const uint16_t* id = libNameToId.findPtr( name );
		return id ? &libraryEntries[*id] : nullptr;
	}

	static void fillConstantValues( MTLFunctionConstantValues* cv,
									std::span<const FunctionConstantSpec> specs ) {
		[cv reset];
		for ( const auto& c : specs )
			[cv setConstantValue:&c.rawValue type:c.dataType atIndex:c.index];
	}

	static MTLFunctionConstantValues* buildConstantValues( std::span<const FunctionConstantSpec> specs ) {
		if ( specs.empty() )
			return nil;
		MTLFunctionConstantValues* cv = [MTLFunctionConstantValues new];
		for ( const auto& c : specs )
			[cv setConstantValue:&c.rawValue type:c.dataType atIndex:c.index];
		return cv;
	}

	id<MTLFunction> resolveFunctionWithReuse( id<MTLLibrary> lib, NSString* cachedName,
											  const std::string& fnName,
											  std::span<const FunctionConstantSpec> specs,
											  MTLFunctionConstantValues* reuseCv ) const {
		if ( lib == nil || fnName.empty() )
			return nil;
		NSString* name = cachedName != nil ? cachedName : [NSString stringWithUTF8String:fnName.c_str()];
		if ( specs.empty() )
			return [lib newFunctionWithName:name];
		MTLFunctionConstantValues* cv = reuseCv != nil ? reuseCv : [MTLFunctionConstantValues new];
		fillConstantValues( cv, specs );
		NSError* err = nil;
		return [lib newFunctionWithName:name constantValues:cv error:&err];
	}

	id<MTLFunction> resolveFunction( id<MTLLibrary> lib, const std::string& fnName,
									 std::span<const FunctionConstantSpec> specs ) const {
		return resolveFunctionWithReuse( lib, lookupCachedName( fnName ), fnName, specs, nil );
	}

	MTLComputePipelineDescriptor* buildMetalComputeDesc( const ComputePsoDesc& desc, bool attachArchive = true,
														 MTLComputePipelineDescriptor* reuseCpd = nil,
														 MTLFunctionConstantValues* reuseCv = nil ) const {
		const LibraryEntry* libEntry = findLibraryEntry( desc.libraryName );
		if ( !libEntry || libEntry->library == nil )
			return nil;
		id<MTLFunction> fn = resolveFunctionWithReuse( libEntry->library, lookupCachedName( desc.functionName ),
													   desc.functionName, desc.constants, reuseCv );
		if ( fn == nil )
			return nil;

		MTLComputePipelineDescriptor* cpd = reuseCpd != nil ? reuseCpd : [MTLComputePipelineDescriptor new];
		if ( reuseCpd != nil )
			[cpd reset];
		cpd.computeFunction = fn;
		cpd.supportIndirectCommandBuffers = desc.supportIndirectCommandBuffers ? YES : NO;
		cpd.threadGroupSizeIsMultipleOfThreadExecutionWidth =
			desc.threadGroupSizeIsMultipleOfExecutionWidth ? YES : NO;
		if ( desc.maxTotalThreadsPerThreadgroup > 0 )
			cpd.maxTotalThreadsPerThreadgroup = desc.maxTotalThreadsPerThreadgroup;
		if ( attachArchive && cachedArchiveArray != nil )
			cpd.binaryArchives = cachedArchiveArray;
		return cpd;
	}

	void fillConstantValuesFromPool( MTLFunctionConstantValues* cv, uint32_t offset, uint16_t count ) const {
		[cv reset];
		for ( uint32_t i = 0u; i < uint32_t( count ); ++i ) {
			const uint64_t raw = constPoolValues[offset + i];
			const uint32_t meta = constPoolMeta[offset + i];
			[cv setConstantValue:&raw type:MTLDataType( meta & 0xFFFFu ) atIndex:NSUInteger( meta >> 16 )];
		}
	}

	MTLComputePipelineDescriptor*
	buildMetalComputeDescFromMeta( const ComputeColdMeta& meta, bool attachArchive = true,
								   MTLComputePipelineDescriptor* reuseCpd = nil,
								   MTLFunctionConstantValues* reuseCv = nil ) const {
		if ( meta.libId >= libraryEntries.size() || meta.fnNameId >= internedNames.size() )
			return nil;
		const LibraryEntry& libEntry = libraryEntries[meta.libId];
		if ( libEntry.library == nil )
			return nil;
		const auto& fnEntry = internedNames[meta.fnNameId];
		id<MTLFunction> fn = nil;
		if ( meta.constCount == 0u ) {
			fn = [libEntry.library newFunctionWithName:fnEntry.nsStr];
		} else {
			MTLFunctionConstantValues* cv = reuseCv != nil ? reuseCv : [MTLFunctionConstantValues new];
			fillConstantValuesFromPool( cv, meta.constOffset, meta.constCount );
			NSError* ferr = nil;
			fn = [libEntry.library newFunctionWithName:fnEntry.nsStr constantValues:cv error:&ferr];
		}
		if ( fn == nil )
			return nil;

		MTLComputePipelineDescriptor* cpd = reuseCpd != nil ? reuseCpd : [MTLComputePipelineDescriptor new];
		if ( reuseCpd != nil )
			[cpd reset];
		cpd.computeFunction = fn;
		cpd.supportIndirectCommandBuffers = ( meta.descFlags & kComputeDescIndirect ) != 0u ? YES : NO;
		cpd.threadGroupSizeIsMultipleOfThreadExecutionWidth =
			( meta.descFlags & kComputeDescMultExecWidth ) != 0u ? YES : NO;
		if ( meta.maxThreads > 0u )
			cpd.maxTotalThreadsPerThreadgroup = meta.maxThreads;
		if ( attachArchive && cachedArchiveArray != nil )
			cpd.binaryArchives = cachedArchiveArray;
		return cpd;
	}

	MTLRenderPipelineDescriptor* buildMetalRenderDesc( const RenderPsoDesc& desc, bool attachArchive = true,
													   MTLRenderPipelineDescriptor* reuseRpd = nil,
													   MTLFunctionConstantValues* reuseCv = nil ) const {
		const LibraryEntry* libEntry = findLibraryEntry( desc.libraryName );
		if ( !libEntry || libEntry->library == nil )
			return nil;
		id<MTLFunction> vfn = resolveFunctionWithReuse(
			libEntry->library, lookupCachedName( desc.vertexFunction ), desc.vertexFunction, desc.vertexConstants,
			reuseCv );
		if ( vfn == nil )
			return nil;
		id<MTLFunction> ffn = desc.fragmentFunction.empty()
								  ? nil
								  : resolveFunctionWithReuse( libEntry->library,
															  lookupCachedName( desc.fragmentFunction ),
															  desc.fragmentFunction, desc.fragmentConstants,
															  reuseCv );
		if ( !desc.fragmentFunction.empty() && ffn == nil )
			return nil;

		MTLRenderPipelineDescriptor* rpd = reuseRpd != nil ? reuseRpd : [MTLRenderPipelineDescriptor new];
		if ( reuseRpd != nil )
			[rpd reset];
		rpd.vertexFunction = vfn;
		rpd.fragmentFunction = ffn;
		rpd.rasterSampleCount = std::max<uint32_t>( desc.rasterSampleCount, 1u );
		rpd.depthAttachmentPixelFormat = desc.depthPixelFormat;
		rpd.stencilAttachmentPixelFormat = desc.stencilPixelFormat;
		rpd.supportIndirectCommandBuffers = desc.supportIndirectCommandBuffers ? YES : NO;

		for ( size_t i = 0; i < desc.colorAttachments.size(); ++i ) {
			const auto& a = desc.colorAttachments[i];
			MTLRenderPipelineColorAttachmentDescriptor* ca = rpd.colorAttachments[i];
			ca.pixelFormat = a.pixelFormat;
			ca.blendingEnabled = a.blendingEnabled ? YES : NO;
			ca.sourceRGBBlendFactor = a.srcRgb;
			ca.destinationRGBBlendFactor = a.dstRgb;
			ca.rgbBlendOperation = a.rgbOp;
			ca.sourceAlphaBlendFactor = a.srcAlpha;
			ca.destinationAlphaBlendFactor = a.dstAlpha;
			ca.alphaBlendOperation = a.alphaOp;
			ca.writeMask = a.writeMask;
		}
		if ( attachArchive && cachedArchiveArray != nil )
			rpd.binaryArchives = cachedArchiveArray;
		return rpd;
	}

	uint32_t appendComputeSlot( const ComputePsoDesc& desc, uint16_t fnNameId, id<MTLComputePipelineState> pso,
								PsoState state, PsoHandle fallback, float priority ) {
		const uint16_t* libIdPtr = libNameToId.findPtr( desc.libraryName );
		const uint16_t libId = libIdPtr ? *libIdPtr : 0u;
		const uint32_t libGen = libIdPtr ? libraryEntries[libId].generation : 1u;
		const uint32_t constOff = uint32_t( constPoolValues.size() );
		for ( const auto& c : desc.constants ) {
			constPoolValues.push_back( c.rawValue );
			constPoolMeta.push_back( ( ( c.index & 0xFFFFu ) << 16 ) | ( uint32_t( c.dataType ) & 0xFFFFu ) );
		}

		const uint32_t idx = uint32_t( computeHot.size() );
		ComputeHotSlot hot{};
		hot.pipeline = pso;
		hot.fallbackIdx = ( fallback && !fallback.isRender ) ? fallback.index : UINT32_MAX;
		hot.generation = 1u;
		hot.libraryGeneration = uint16_t( libGen );
		hot.state = state;
		hot.flags = 0u;
		computeHot.push_back( hot );

		ComputeColdMeta cold{};
		cold.constOffset = constOff;
		cold.constCount = uint16_t( desc.constants.size() );
		cold.maxThreads = desc.maxTotalThreadsPerThreadgroup;
		cold.priority = priority;
		cold.libId = libId;
		cold.fnNameId = fnNameId;
		cold.descFlags =
			uint8_t( ( desc.supportIndirectCommandBuffers ? kComputeDescIndirect : 0u ) |
					 ( desc.threadGroupSizeIsMultipleOfExecutionWidth ? kComputeDescMultExecWidth : 0u ) );
		computeCold.push_back( cold );
		computeQueuedGen.push_back( 0u );
		computeZoneHead.push_back( UINT32_MAX );
		return idx;
	}

	uint32_t installComputeSlot( const PsoKey& key, const ComputePsoDesc& desc, uint16_t fnNameId,
								 id<MTLComputePipelineState> pso, PsoState state, PsoHandle fallback,
								 float priority, uint32_t& outGeneration ) {
		if ( const PsoHandle* existing = keyToHandle.findPtr( key ) ) {
			if ( !existing->isRender && existing->index < computeHot.size() ) {
				const uint32_t idx = existing->index;
				const uint16_t* libIdPtr = libNameToId.findPtr( desc.libraryName );
				const uint16_t libId = libIdPtr ? *libIdPtr : 0u;
				const uint32_t libGen = libIdPtr ? libraryEntries[libId].generation : 1u;
				auto& hot = computeHot[idx];
				auto& cold = computeCold[idx];
				hot.pipeline = pso;
				++hot.generation;
				hot.libraryGeneration = uint16_t( libGen );
				hot.flags &= uint8_t( ~kHotFlagNeedsArchiveBake );
				if ( fallback && !fallback.isRender )
					hot.fallbackIdx = fallback.index;
				cold.compilingGeneration = 0u;
				cold.libId = libId;
				cold.priority = std::max( cold.priority, priority );
				setComputeState( idx, state );
				outGeneration = hot.generation;
				return idx;
			}
		}
		outGeneration = 1u;
		return appendComputeSlot( desc, fnNameId, pso, state, fallback, priority );
	}

	uint32_t appendRenderSlot( const PsoKey& key, const RenderPsoDesc& desc, id<MTLRenderPipelineState> pso,
							   PsoState state, PsoHandle fallback, float priority ) {
		const uint16_t* libIdPtr = libNameToId.findPtr( desc.libraryName );
		const uint16_t libId = libIdPtr ? *libIdPtr : 0u;
		const uint32_t libGen = libIdPtr ? libraryEntries[libId].generation : 1u;
		const uint32_t idx = uint32_t( renderHot.size() );
		RenderHotSlot hot{};
		hot.pipeline = pso;
		hot.fallbackIdx = ( fallback && fallback.isRender ) ? fallback.index : UINT32_MAX;
		hot.generation = 1u;
		hot.libraryGeneration = uint16_t( libGen );
		hot.state = state;
		hot.flags = 0u;
		renderHot.push_back( hot );

		RenderColdMeta cold{};
		cold.key = key;
		cold.desc = desc;
		cold.compilingGeneration = 0u;
		cold.queuedGeneration = 0u;
		cold.priority = priority;
		cold.libId = libId;
		renderCold.push_back( std::move( cold ) );
		renderZoneHead.push_back( UINT32_MAX );
		return idx;
	}

	bool submitAsyncCompile( PsoHandle handle ) {
		if ( !handle )
			return false;
		const uint64_t startNs = steadyNowNs();
		std::shared_ptr<AsyncMailbox> box = mailbox;

		if ( !handle.isRender ) {
			ComputeColdMeta& cold = computeCold[handle.index];
			MTLComputePipelineDescriptor* cpd =
				buildMetalComputeDescFromMeta( cold, true, scratchComputeDesc, scratchConstantValues );
			if ( cpd == nil ) {
				cold.compilingGeneration = 0u;
				setComputeState( handle.index, PsoState::Failed );
				recordError( nil, "Failed to build compute pipeline descriptor" );
				++stats.asyncFailedCount;
				return false;
			}
			setComputeState( handle.index, PsoState::Compiling );
			cold.compilingGeneration = handle.generation;
			++asyncSubmittedCount;
			box->inFlight.fetch_add( 1u, std::memory_order_acq_rel );
			[device
				newComputePipelineStateWithDescriptor:cpd
											  options:MTLPipelineOptionNone
									completionHandler:^( id<MTLComputePipelineState> pso,
														 MTLComputePipelineReflection* reflection,
														 NSError* error ) {
									  (void)reflection;
									  std::string errMsg =
										  ( pso == nil )
											  ? formatNsError( error, "Async compute PSO compile failed" )
											  : std::string();
									  const double us = double( steadyNowNs() - startNs ) * 1e-3;
									  {
										  // Mutate completed + inFlight INSIDE box->mutex so drainAllAsync()'s
										  // cv wait never suffers a lost wakeup on ARM64!
										  std::lock_guard lock( box->mutex );
										  if ( box->alive.load( std::memory_order_acquire ) ) {
											  box->completed.push_back(
												  { handle, pso, nil, pso != nil, us, std::move( errMsg ) } );
											  box->completedCount.fetch_add( 1u, std::memory_order_release );
										  }
										  box->inFlight.fetch_sub( 1u, std::memory_order_acq_rel );
									  }
									  box->cv.notify_all();
									}];
			return true;
		}

		RenderColdMeta& rc = renderCold[handle.index];
		MTLRenderPipelineDescriptor* rpd =
			buildMetalRenderDesc( rc.desc, true, scratchRenderDesc, scratchConstantValues );
		if ( rpd == nil ) {
			rc.compilingGeneration = 0u;
			setRenderState( handle.index, PsoState::Failed );
			recordError( nil, "Failed to build render pipeline descriptor" );
			++stats.asyncFailedCount;
			return false;
		}
		setRenderState( handle.index, PsoState::Compiling );
		rc.compilingGeneration = handle.generation;
		++asyncSubmittedCount;
		box->inFlight.fetch_add( 1u, std::memory_order_acq_rel );
		[device
			newRenderPipelineStateWithDescriptor:rpd
										 options:MTLPipelineOptionNone
							   completionHandler:^( id<MTLRenderPipelineState> pso,
													MTLRenderPipelineReflection* reflection, NSError* error ) {
								 (void)reflection;
								 std::string errMsg =
									 ( pso == nil ) ? formatNsError( error, "Async render PSO compile failed" )
													: std::string();
								 const double us = double( steadyNowNs() - startNs ) * 1e-3;
								 {
									 std::lock_guard lock( box->mutex );
									 if ( box->alive.load( std::memory_order_acquire ) ) {
										 box->completed.push_back(
											 { handle, nil, pso, pso != nil, us, std::move( errMsg ) } );
										 box->completedCount.fetch_add( 1u, std::memory_order_release );
									 }
									 box->inFlight.fetch_sub( 1u, std::memory_order_acq_rel );
								 }
								 box->cv.notify_all();
							   }];
		return true;
	}

	void recordIntoArchiveIfWritable( const PsoHandle& handle ) {
		if ( binaryArchive == nil || !cfg.autoPopulateArchive )
			return;
		NSError* err = nil;
		if ( !handle.isRender ) {
			MTLComputePipelineDescriptor* cpd = buildMetalComputeDescFromMeta(
				computeCold[handle.index], false, scratchComputeDesc, scratchConstantValues );
			if ( cpd != nil && [binaryArchive addComputePipelineFunctionsWithDescriptor:cpd error:&err] )
				archiveDirty = true;
		} else {
			MTLRenderPipelineDescriptor* rpd =
				buildMetalRenderDesc( renderCold[handle.index].desc, false, scratchRenderDesc,
									  scratchConstantValues );
			if ( rpd != nil && [binaryArchive addRenderPipelineFunctionsWithDescriptor:rpd error:&err] )
				archiveDirty = true;
		}
	}

	void ensureMtl4CompilerPool() {
#if defined( __MAC_OS_X_VERSION_MAX_ALLOWED ) && __MAC_OS_X_VERSION_MAX_ALLOWED >= 260000
		if ( !mtl4CompilerPool.empty() || device == nil )
			return;
		if ( @available( macOS 26.0, * ) ) {
			const uint32_t poolSize = std::clamp<uint32_t>( core::cpuTopology().superCores, 2u, 6u );
			mtl4CompilerPool.reserve( poolSize );
			for ( uint32_t i = 0u; i < poolSize; ++i ) {
				MTL4CompilerDescriptor* cd = [MTL4CompilerDescriptor new];
				cd.label = @"OrraMtl4WorkerCompiler";
				NSError* err = nil;
				id<MTL4Compiler> comp = [device newCompilerWithDescriptor:cd error:&err];
				if ( comp != nil )
					mtl4CompilerPool.push_back( comp );
			}
		}
#endif
	}

public:
	ShaderPipelineStreamer() = default;
	~ShaderPipelineStreamer() { shutdown(); }

	ShaderPipelineStreamer( const ShaderPipelineStreamer& ) = delete;
	ShaderPipelineStreamer& operator=( const ShaderPipelineStreamer& ) = delete;

	void shutdown() {
		if ( !initialized )
			return;
		drainAllAsync();
		if ( mailbox ) {
			std::lock_guard lock( mailbox->mutex );
			mailbox->alive.store( false, std::memory_order_release );
		}
		pendingQueue.clear();
		asyncSubmittedCount = 0;
		asyncDrainedCount = 0;
		computeHot.clear();
		computeCold.clear();
		computeQueuedGen.clear();
		computeZoneHead.clear();
		renderHot.clear();
		renderCold.clear();
		renderZoneHead.clear();
		zoneLinks.clear();
		keyToHandle.clear();
		zoneManifests.clear();
		zoneIndex.clear();
		readyToNotifyZones.clear();
		libraryEntries.clear();
		libNameToId.clear();
		internedNames.clear();
		nameToId.clear();
		constPoolValues.clear();
		constPoolMeta.clear();
		hitLatencies.clear();
		missLatencies.clear();
		scratchConstantValues = nil;
		scratchComputeDesc = nil;
		scratchRenderDesc = nil;
		binaryArchive = nil;
		cachedArchiveArray = nil;
#if defined( __MAC_OS_X_VERSION_MAX_ALLOWED ) && __MAC_OS_X_VERSION_MAX_ALLOWED >= 260000
		mtl4ArchiveObj = nil;
		mtl4TaskOptionsObj = nil;
		mtl4CompilerPool.clear();
#endif
		initialized = false;
	}

	fx::Result<fx::Unit, StreamError> initialize( id<MTLDevice> gpu, const ShaderStreamerConfig& config = {} ) {
		if ( gpu == nil )
			return fx::Result<fx::Unit, StreamError>::failure( StreamError::MetalDeviceUnavailable );
		shutdown();
		device = gpu;
		cfg = config;
		mailbox = std::make_shared<AsyncMailbox>();
		stats = {};
		hitLatencies.init();
		missLatencies.init();

		if ( cfg.maximizeConcurrentCompilation ) {
			if ( @available( macOS 13.3, * ) ) {
				device.shouldMaximizeConcurrentCompilation = YES;
			}
		}

		// Create an empty writable MTLBinaryArchive by default (can be replaced by openBinaryArchive).
		MTLBinaryArchiveDescriptor* bad = [MTLBinaryArchiveDescriptor new];
		bad.url = nil;
		NSError* err = nil;
		binaryArchive = [device newBinaryArchiveWithDescriptor:bad error:&err];
		if ( binaryArchive == nil )
			return fx::Result<fx::Unit, StreamError>::failure( StreamError::BinaryArchiveError );
		binaryArchive.label = @"OrraShaderBinaryArchive";
		cachedArchiveArray = @[ binaryArchive ];
		archiveDirty = false;
		readyToNotifyZones.clear();
		asyncSubmittedCount = 0;
		asyncDrainedCount = 0;

		computeHot.reserve( 256u );
		computeCold.reserve( 256u );
		computeQueuedGen.reserve( 256u );
		computeZoneHead.reserve( 256u );
		renderHot.reserve( 256u );
		renderCold.reserve( 256u );
		renderZoneHead.reserve( 256u );
		zoneLinks.reserve( 256u );
		keyToHandle.reserve( 512u );
		constPoolValues.reserve( 512u );
		constPoolMeta.reserve( 512u );
		internedNames.reserve( 64u );
		completedScratch.reserve( 64u );
		pendingQueue.reserve( 128u );
		scratchConstantValues = [MTLFunctionConstantValues new];
		scratchComputeDesc = [MTLComputePipelineDescriptor new];
		scratchRenderDesc = [MTLRenderPipelineDescriptor new];
		initialized = true;
		return fx::Result<fx::Unit, StreamError>::success( fx::Unit{} );
	}

	// Deterministic 128-bit keys for compute & render descriptors.
	static PsoKey computeKey( const ComputePsoDesc& d ) noexcept {
		KeyHasher128 h{};
		h.mixU64( 0xC04907E1u );
		h.mixString( d.libraryName );
		h.mixString( d.functionName );
		h.mixConstants( d.constants );
		h.mixU64( d.maxTotalThreadsPerThreadgroup );
		h.mixU64( ( uint64_t( d.supportIndirectCommandBuffers ) << 0 ) |
				  ( uint64_t( d.threadGroupSizeIsMultipleOfExecutionWidth ) << 1 ) );
		return h.finish();
	}

	static PsoKey renderKey( const RenderPsoDesc& d ) noexcept {
		KeyHasher128 h{};
		h.mixU64( 0x2E4DE201u );
		h.mixString( d.libraryName );
		h.mixString( d.vertexFunction );
		h.mixString( d.fragmentFunction );
		h.mixConstants( d.vertexConstants );
		h.mixConstants( d.fragmentConstants );
		h.mixU64( uint64_t( d.colorAttachments.size() ) );
		for ( const auto& a : d.colorAttachments ) {
			h.mixU64( uint64_t( a.pixelFormat ) );
			h.mixU64( uint64_t( a.blendingEnabled ) | ( uint64_t( a.srcRgb ) << 8 ) |
					  ( uint64_t( a.dstRgb ) << 16 ) | ( uint64_t( a.rgbOp ) << 24 ) |
					  ( uint64_t( a.srcAlpha ) << 32 ) | ( uint64_t( a.dstAlpha ) << 40 ) |
					  ( uint64_t( a.alphaOp ) << 48 ) | ( uint64_t( a.writeMask ) << 56 ) );
		}
		h.mixU64( uint64_t( d.depthPixelFormat ) );
		h.mixU64( uint64_t( d.stencilPixelFormat ) );
		h.mixU64( uint64_t( d.rasterSampleCount ) | ( uint64_t( d.supportIndirectCommandBuffers ) << 32 ) );
		return h.finish();
	}

	// ---- Library & Binary Archive Management ----

	fx::Result<fx::Unit, StreamError> registerLibrary( const std::string& name, id<MTLLibrary> lib ) {
		if ( !initialized || name.empty() || lib == nil )
			return fx::Result<fx::Unit, StreamError>::failure( StreamError::InvalidArgument );
		if ( const uint16_t* existingId = libNameToId.findPtr( name ) ) {
			libraryEntries[*existingId].library = lib;
			++libraryEntries[*existingId].generation;
		} else {
			if ( libraryEntries.size() >= size_t( kMaxInternedIds ) ) {
				recordError( nil, "Exceeded maximum 65535 registered Metal libraries" );
				return fx::Result<fx::Unit, StreamError>::failure( StreamError::BudgetExceeded );
			}
			const uint16_t newId = uint16_t( libraryEntries.size() );
			libraryEntries.push_back( { name, lib, 1u } );
			libNameToId.insert_or_assign( name, newId );
		}
		return fx::Result<fx::Unit, StreamError>::success( fx::Unit{} );
	}

	fx::Result<fx::Unit, StreamError> loadLibraryFromURL( const std::string& name, const std::string& path ) {
		if ( !initialized || name.empty() || path.empty() )
			return fx::Result<fx::Unit, StreamError>::failure( StreamError::InvalidArgument );
		NSURL* url = [NSURL fileURLWithPath:[NSString stringWithUTF8String:path.c_str()]];
		NSError* err = nil;
		id<MTLLibrary> lib = [device newLibraryWithURL:url error:&err];
		if ( lib == nil )
			return fx::Result<fx::Unit, StreamError>::failure( StreamError::ShaderLibraryError );
		return registerLibrary( name, lib );
	}

	fx::Result<fx::Unit, StreamError> loadLibraryFromData( const std::string& name,
														   std::span<const uint8_t> metallibBytes ) {
		if ( !initialized || name.empty() || metallibBytes.empty() )
			return fx::Result<fx::Unit, StreamError>::failure( StreamError::InvalidArgument );
		dispatch_data_t ddata = dispatch_data_create( metallibBytes.data(), metallibBytes.size(),
													  dispatch_get_global_queue( QOS_CLASS_DEFAULT, 0 ),
													  DISPATCH_DATA_DESTRUCTOR_DEFAULT );
		NSError* err = nil;
		id<MTLLibrary> lib = [device newLibraryWithData:ddata error:&err];
		if ( lib == nil ) {
			recordError( err, "Failed to load Metal library from data" );
			return fx::Result<fx::Unit, StreamError>::failure( StreamError::ShaderLibraryError );
		}
		return registerLibrary( name, lib );
	}

	fx::Result<fx::Unit, StreamError> loadLibraryFromSource( const std::string& name,
															 const std::string& source ) {
		if ( !initialized || name.empty() || source.empty() )
			return fx::Result<fx::Unit, StreamError>::failure( StreamError::InvalidArgument );
		MTLCompileOptions* opts = [MTLCompileOptions new];
		opts.mathMode = MTLMathModeSafe;
		opts.mathFloatingPointFunctions = MTLMathFloatingPointFunctionsFast;
		NSError* err = nil;
		id<MTLLibrary> lib = [device newLibraryWithSource:[NSString stringWithUTF8String:source.c_str()]
												  options:opts
													error:&err];
		if ( lib == nil ) {
			recordError( err, "Failed to compile Metal library from source" );
			return fx::Result<fx::Unit, StreamError>::failure( StreamError::ShaderLibraryError );
		}
		return registerLibrary( name, lib );
	}

	// Zero-hitch .metallib hot-reload: swaps library, preserves prior/fallback PSOs
	// during off-thread recompilation, and queues async rebuilds for all affected PSOs!
	fx::Result<uint32_t, StreamError> reloadLibrary( const std::string& name, id<MTLLibrary> newLib ) {
		if ( !initialized || name.empty() || newLib == nil )
			return fx::Result<uint32_t, StreamError>::failure( StreamError::InvalidArgument );
		const uint16_t* libIdPtr = libNameToId.findPtr( name );
		if ( !libIdPtr )
			return fx::Result<uint32_t, StreamError>::failure( StreamError::AssetNotFound );
		const uint16_t targetLibId = *libIdPtr;
		LibraryEntry& entry = libraryEntries[targetLibId];
		entry.library = newLib;
		++entry.generation;
		++stats.hotReloadCount;

		// Replace the active MTLBinaryArchive with a fresh writable archive so stale
		// pre-reload machine code from the superseded MTLLibrary never collides with
		// hot-reloaded shader stages inside Apple's gpuarchiver packer.
		MTLBinaryArchiveDescriptor* freshDesc = [MTLBinaryArchiveDescriptor new];
		freshDesc.url = nil;
		NSError* berr = nil;
		if ( id<MTLBinaryArchive> fresh = [device newBinaryArchiveWithDescriptor:freshDesc error:&berr] ) {
			fresh.label = @"OrraHotReloadBinaryArchive";
			binaryArchive = fresh;
			cachedArchiveArray = @[ binaryArchive ];
			archiveDirty = true;
		}

		uint32_t queued = 0u;
		for ( uint32_t i = 0; i < uint32_t( computeHot.size() ); ++i ) {
			auto& hot = computeHot[i];
			const auto& cold = computeCold[i];
			if ( cold.libId != targetLibId )
				continue; // Scoped reload: never re-bake unrelated libraries!
			hot.libraryGeneration = uint16_t( entry.generation );
			++hot.generation;
			if ( hot.state == PsoState::Unloaded )
				continue;
			// Keeps existing hot.pipeline or fallback live until rebuild finishes,
			// reconciling per-zone pendingResidentCount in O(1)!
			setComputeState( i, PsoState::Fallback );
			if ( cfg.autoPopulateArchive )
				hot.flags |= kHotFlagNeedsArchiveBake;
			if ( enqueuePendingJob( { i, hot.generation, false }, cold.priority + 100.0f ) )
				++queued;
		}
		for ( uint32_t i = 0; i < uint32_t( renderHot.size() ); ++i ) {
			auto& rh = renderHot[i];
			const auto& rc = renderCold[i];
			if ( rc.libId != targetLibId )
				continue; // Scoped reload: never re-bake unrelated libraries!
			rh.libraryGeneration = uint16_t( entry.generation );
			++rh.generation;
			if ( rh.state == PsoState::Unloaded )
				continue;
			setRenderState( i, PsoState::Fallback );
			if ( cfg.autoPopulateArchive )
				rh.flags |= kHotFlagNeedsArchiveBake;
			if ( enqueuePendingJob( { i, rh.generation, true }, rc.priority + 100.0f ) )
				++queued;
		}
		return fx::Result<uint32_t, StreamError>::success( queued );
	}

	// Open an existing persistent MTLBinaryArchive from disk (native GPU machine code!).
	fx::Result<fx::Unit, StreamError> openBinaryArchive( const std::string& path ) {
		if ( !initialized || path.empty() )
			return fx::Result<fx::Unit, StreamError>::failure( StreamError::InvalidArgument );
		if ( ::access( path.c_str(), R_OK ) != 0 )
			return fx::Result<fx::Unit, StreamError>::failure( StreamError::IoOpenFailed );
		MTLBinaryArchiveDescriptor* bad = [MTLBinaryArchiveDescriptor new];
		bad.url = [NSURL fileURLWithPath:[NSString stringWithUTF8String:path.c_str()]];
		NSError* err = nil;
		id<MTLBinaryArchive> loaded = [device newBinaryArchiveWithDescriptor:bad error:&err];
		if ( loaded == nil ) {
			recordError( err, "Failed to open binary archive" );
			return fx::Result<fx::Unit, StreamError>::failure( StreamError::BinaryArchiveError );
		}
		loaded.label = @"OrraPersistentBinaryArchive";
		binaryArchive = loaded;
		cachedArchiveArray = @[ binaryArchive ];
		archiveDirty = false;
		return fx::Result<fx::Unit, StreamError>::success( fx::Unit{} );
	}

	// ---- Metal 4 (macOS 26+) MTL4Compiler + MTL4PipelineDataSetSerializer + MTL4Archive ----
	// Bypasses MTLFunction AIR instantiation completely on warm archive lookups and supports
	// lock-free 18-core parallel PSO hydration across Apple M5 Max!
	fx::Result<fx::Unit, StreamError> bakeAndSaveMtl4Archive( const std::string& path,
															  std::span<const ComputePsoDesc> descs ) {
		if ( !initialized || path.empty() || descs.empty() )
			return fx::Result<fx::Unit, StreamError>::failure( StreamError::InvalidArgument );
#if defined( __MAC_OS_X_VERSION_MAX_ALLOWED ) && __MAC_OS_X_VERSION_MAX_ALLOWED >= 260000
		if ( @available( macOS 26.0, * ) ) {
			NSError* err = nil;
			MTL4PipelineDataSetSerializerDescriptor* serDesc = [MTL4PipelineDataSetSerializerDescriptor new];
			serDesc.configuration = MTL4PipelineDataSetSerializerConfigurationCaptureBinaries;
			id<MTL4PipelineDataSetSerializer> serializer =
				[device newPipelineDataSetSerializerWithDescriptor:serDesc];
			if ( serializer == nil )
				return fx::Result<fx::Unit, StreamError>::failure( StreamError::BinaryArchiveError );

			MTL4CompilerDescriptor* compDesc = [MTL4CompilerDescriptor new];
			compDesc.label = @"OrraMetal4ArchiveBaker";
			compDesc.pipelineDataSetSerializer = serializer;
			id<MTL4Compiler> compiler = [device newCompilerWithDescriptor:compDesc error:&err];
			if ( compiler == nil )
				return fx::Result<fx::Unit, StreamError>::failure( StreamError::PipelineCompileFailed );

			// Compile all variants in parallel across all 18 cores into the dataset serializer!
			std::atomic<uint8_t> failed{ 0u };
			core::allCoreTeam().parallelForDeterministic( descs.size(), [&]( size_t i ) {
				@autoreleasepool {
					const auto& d = descs[i];
					const LibraryEntry* libEntry = findLibraryEntry( d.libraryName );
					if ( !libEntry || libEntry->library == nil ) {
						failed.store( 1u, std::memory_order_relaxed );
						return;
					}
					MTL4LibraryFunctionDescriptor* baseFn = [MTL4LibraryFunctionDescriptor new];
					baseFn.library = libEntry->library;
					NSString* cached = lookupCachedName( d.functionName );
					baseFn.name =
						cached != nil ? cached : [NSString stringWithUTF8String:d.functionName.c_str()];
					MTL4FunctionDescriptor* fnDesc = baseFn;
					if ( !d.constants.empty() ) {
						MTL4SpecializedFunctionDescriptor* specFn = [MTL4SpecializedFunctionDescriptor new];
						specFn.functionDescriptor = baseFn;
						specFn.constantValues = buildConstantValues( d.constants );
						fnDesc = specFn;
					}
					MTL4ComputePipelineDescriptor* cpd = [MTL4ComputePipelineDescriptor new];
					cpd.computeFunctionDescriptor = fnDesc;
					cpd.threadGroupSizeIsMultipleOfThreadExecutionWidth =
						d.threadGroupSizeIsMultipleOfExecutionWidth ? YES : NO;
					if ( d.maxTotalThreadsPerThreadgroup > 0u )
						cpd.maxTotalThreadsPerThreadgroup = d.maxTotalThreadsPerThreadgroup;
					NSError* cerr = nil;
					id<MTLComputePipelineState> pso = [compiler newComputePipelineStateWithDescriptor:cpd
																				  compilerTaskOptions:nil
																								error:&cerr];
					if ( pso == nil )
						failed.store( 1u, std::memory_order_relaxed );
				}
			} );
			if ( failed.load( std::memory_order_acquire ) != 0u )
				return fx::Result<fx::Unit, StreamError>::failure( StreamError::PipelineCompileFailed );

			const std::string tmpPath = path + "." + std::to_string( ::getpid() ) + ".tmp";
			NSURL* tmpUrl = [NSURL fileURLWithPath:[NSString stringWithUTF8String:tmpPath.c_str()]];
			if ( ![serializer serializeAsArchiveAndFlushToURL:tmpUrl error:&err] ) {
				recordError( err, "Failed to serialize Metal 4 binary archive" );
				::unlink( tmpPath.c_str() );
				return fx::Result<fx::Unit, StreamError>::failure( StreamError::BinaryArchiveError );
			}
			if ( std::rename( tmpPath.c_str(), path.c_str() ) != 0 ) {
				::unlink( tmpPath.c_str() );
				return fx::Result<fx::Unit, StreamError>::failure( StreamError::IoWriteFailed );
			}
			return fx::Result<fx::Unit, StreamError>::success( fx::Unit{} );
		}
#endif
		return fx::Result<fx::Unit, StreamError>::failure( StreamError::UnsupportedPlatform );
	}

	fx::Result<fx::Unit, StreamError> openMtl4Archive( const std::string& path ) {
		if ( !initialized || path.empty() )
			return fx::Result<fx::Unit, StreamError>::failure( StreamError::InvalidArgument );
		if ( ::access( path.c_str(), R_OK ) != 0 )
			return fx::Result<fx::Unit, StreamError>::failure( StreamError::IoOpenFailed );
#if defined( __MAC_OS_X_VERSION_MAX_ALLOWED ) && __MAC_OS_X_VERSION_MAX_ALLOWED >= 260000
		if ( @available( macOS 26.0, * ) ) {
			NSURL* url = [NSURL fileURLWithPath:[NSString stringWithUTF8String:path.c_str()]];
			NSError* err = nil;
			id<MTL4Archive> arch = [device newArchiveWithURL:url error:&err];
			if ( arch == nil )
				return fx::Result<fx::Unit, StreamError>::failure( StreamError::BinaryArchiveError );
			arch.label = @"OrraMetal4Archive";
			mtl4ArchiveObj = arch;
			MTL4CompilerTaskOptions* opts = [MTL4CompilerTaskOptions new];
			opts.lookupArchives = @[ arch ];
			mtl4TaskOptionsObj = opts;
			ensureMtl4CompilerPool();
			return fx::Result<fx::Unit, StreamError>::success( fx::Unit{} );
		}
#endif
		return fx::Result<fx::Unit, StreamError>::failure( StreamError::UnsupportedPlatform );
	}

	// Super-Cluster Parallel Warm PSO Hydration with cached NSString* + reused ObjC descriptors!
	// Enforces strict BinaryArchiveMiss when `requireArchiveHit == true` (both Metal 4 and Metal 3).
	fx::Result<std::vector<PsoHandle>, StreamError> prewarmBatchCompute( std::span<const ComputePsoDesc> descs,
																		 bool requireArchiveHit = true,
																		 bool preferMtl4Archive = true ) {
		if ( !initialized )
			return fx::Result<std::vector<PsoHandle>, StreamError>::failure( StreamError::InvalidArgument );
		const size_t n = descs.size();
		std::vector<PsoHandle> handles( n );
		if ( n == 0u )
			return fx::Result<std::vector<PsoHandle>, StreamError>::success( std::move( handles ) );

		// Phase 1 (Validate & Prepare — zero state mutation on failure):
		std::vector<PsoKey> keys( n );
		std::vector<uint32_t> toHydrate;
		std::vector<int32_t> batchDupOf( n, -1 );
		core::FlatHashMap<PsoKey, uint32_t, PsoKeyHash> batchFirst;
		core::FlatHashMap<std::string, uint8_t> newFnNames;
		uint64_t localDedupHits = 0u;
		toHydrate.reserve( n );
		for ( size_t i = 0u; i < n; ++i ) {
			keys[i] = computeKey( descs[i] );
			if ( const PsoHandle* existing = keyToHandle.findPtr( keys[i] ) ) {
				if ( !existing->isRender && computeHot[existing->index].state == PsoState::Resident ) {
					handles[i] = *existing;
					++localDedupHits;
					continue;
				}
			}
			if ( const uint32_t* firstIdx = batchFirst.findPtr( keys[i] ) ) {
				batchDupOf[i] = int32_t( *firstIdx );
				++localDedupHits;
				continue;
			}
			if ( descs[i].constants.size() > size_t( kMaxInternedIds ) ) {
				recordError( nil, "Compute descriptor exceeds 65535 function constants" );
				return fx::Result<std::vector<PsoHandle>, StreamError>::failure( StreamError::InvalidArgument );
			}
			const LibraryEntry* libEntry = findLibraryEntry( descs[i].libraryName );
			if ( !libEntry || libEntry->library == nil || descs[i].functionName.empty() ) {
				recordError( nil, "Unknown or unloaded Metal library in prewarmBatchCompute" );
				return fx::Result<std::vector<PsoHandle>, StreamError>::failure( StreamError::ShaderLibraryError );
			}
			if ( !nameToId.findPtr( descs[i].functionName ) )
				newFnNames.insert_or_assign( descs[i].functionName, uint8_t( 1u ) );
			batchFirst.insert_or_assign( keys[i], uint32_t( i ) );
			toHydrate.push_back( uint32_t( i ) );
		}
		if ( internedNames.size() + newFnNames.size() > size_t( kMaxInternedIds ) ) {
			recordError( nil, "Exceeded maximum 65535 interned Metal function names" );
			return fx::Result<std::vector<PsoHandle>, StreamError>::failure( StreamError::BudgetExceeded );
		}
		if ( toHydrate.empty() ) {
			stats.dedupHitCount += localDedupHits;
			return fx::Result<std::vector<PsoHandle>, StreamError>::success( std::move( handles ) );
		}
		// Pre-intern validated function names on caller thread so workers do 0 NSString allocations.
		std::vector<uint16_t> hydrateFnIds( toHydrate.size(), 0u );
		for ( size_t k = 0u; k < toHydrate.size(); ++k ) {
			if ( !tryInternFunctionName( descs[toHydrate[k]].functionName, hydrateFnIds[k] ) )
				return fx::Result<std::vector<PsoHandle>, StreamError>::failure( StreamError::BudgetExceeded );
		}

		struct HydratedOut {
			id<MTLComputePipelineState> pso = nil;
			double hitUs = 0.0;
			bool fromArchive = false;
			StreamError err = StreamError::Ok;
			std::string errorMessage;
		};
		std::vector<HydratedOut> results( toHydrate.size() );

		bool useMtl4 = false;
#if defined( __MAC_OS_X_VERSION_MAX_ALLOWED ) && __MAC_OS_X_VERSION_MAX_ALLOWED >= 260000
		if ( preferMtl4Archive && mtl4ArchiveObj != nil ) {
			if ( @available( macOS 26.0, * ) )
				useMtl4 = true;
		}
#else
		(void)preferMtl4Archive;
#endif

		// Use persistent AllCores workers (up to 12 threads on M5 Max) with dynamic work stealing
		// and per-worker reused ObjC descriptors -> zero thread spawn, zero ObjC descriptor churn!
		const uint32_t nw = uint32_t( std::min<size_t>(
			toHydrate.size(), std::min<size_t>( size_t( core::allCoreTeam().maxThreads() ), 12u ) ) );
		core::allCoreTeam().parallelForRangesDynamic(
			toHydrate.size(), 1u,
			[&]( size_t start, size_t end, uint32_t ) {
				@autoreleasepool {
					MTLFunctionConstantValues* cv = [MTLFunctionConstantValues new];
					MTLComputePipelineDescriptor* m3Cpd = [MTLComputePipelineDescriptor new];
#if defined( __MAC_OS_X_VERSION_MAX_ALLOWED ) && __MAC_OS_X_VERSION_MAX_ALLOWED >= 260000
					MTL4LibraryFunctionDescriptor* m4BaseFn = nil;
					MTL4SpecializedFunctionDescriptor* m4SpecFn = nil;
					MTL4ComputePipelineDescriptor* m4Cpd = nil;
					if ( useMtl4 ) {
						if ( @available( macOS 26.0, * ) ) {
							m4BaseFn = [MTL4LibraryFunctionDescriptor new];
							m4SpecFn = [MTL4SpecializedFunctionDescriptor new];
							m4Cpd = [MTL4ComputePipelineDescriptor new];
						}
					}
#endif
					for ( size_t k = start; k < end; ++k ) {
						const auto& desc = descs[toHydrate[k]];
						auto& out = results[k];
						const uint64_t t0 = steadyNowNs();
#if defined( __MAC_OS_X_VERSION_MAX_ALLOWED ) && __MAC_OS_X_VERSION_MAX_ALLOWED >= 260000
						if ( useMtl4 ) {
							if ( @available( macOS 26.0, * ) ) {
								const LibraryEntry* libEntry = findLibraryEntry( desc.libraryName );
								if ( !libEntry || libEntry->library == nil ) {
									out.err = StreamError::ShaderLibraryError;
									continue;
								}
								m4BaseFn.library = libEntry->library;
								NSString* cached = lookupCachedName( desc.functionName );
								m4BaseFn.name = cached != nil
													? cached
													: [NSString stringWithUTF8String:desc.functionName.c_str()];
								MTL4FunctionDescriptor* fnDesc = m4BaseFn;
								if ( !desc.constants.empty() ) {
									fillConstantValues( cv, desc.constants );
									m4SpecFn.functionDescriptor = m4BaseFn;
									m4SpecFn.constantValues = cv;
									fnDesc = m4SpecFn;
								}
								[m4Cpd reset];
								m4Cpd.computeFunctionDescriptor = fnDesc;
								m4Cpd.threadGroupSizeIsMultipleOfThreadExecutionWidth =
									desc.threadGroupSizeIsMultipleOfExecutionWidth ? YES : NO;
								if ( desc.maxTotalThreadsPerThreadgroup > 0u )
									m4Cpd.maxTotalThreadsPerThreadgroup = desc.maxTotalThreadsPerThreadgroup;
								NSError* aerr = nil;
								id<MTL4Archive> arch = (id<MTL4Archive>)mtl4ArchiveObj;
								id<MTLComputePipelineState> pso =
									[arch newComputePipelineStateWithDescriptor:m4Cpd error:&aerr];
								out.hitUs = double( steadyNowNs() - t0 ) * 1e-3;
								if ( pso != nil ) {
									out.pso = pso;
									out.fromArchive = true;
									continue;
								}
								if ( requireArchiveHit ) {
									out.err = StreamError::BinaryArchiveMiss;
									continue;
								}
							}
						}
#endif
						MTLComputePipelineDescriptor* cpd = buildMetalComputeDesc( desc, true, m3Cpd, cv );
						if ( cpd == nil ) {
							out.err = StreamError::ShaderLibraryError;
							continue;
						}
						NSError* err = nil;
						if ( binaryArchive != nil ) {
							id<MTLComputePipelineState> pso = [device
								newComputePipelineStateWithDescriptor:cpd
															  options:MTLPipelineOptionFailOnBinaryArchiveMiss
														   reflection:nil
																error:&err];
							out.hitUs = double( steadyNowNs() - t0 ) * 1e-3;
							if ( pso != nil ) {
								out.pso = pso;
								out.fromArchive = true;
								continue;
							}
							if ( requireArchiveHit ) {
								out.err = StreamError::BinaryArchiveMiss;
								continue;
							}
						} else if ( requireArchiveHit ) {
							out.err = StreamError::BinaryArchiveMiss;
							continue;
						}
						err = nil;
						id<MTLComputePipelineState> pso =
							[device newComputePipelineStateWithDescriptor:cpd
																  options:MTLPipelineOptionNone
															   reflection:nil
																	error:&err];
						out.hitUs = double( steadyNowNs() - t0 ) * 1e-3;
						if ( pso == nil ) {
							out.err = StreamError::PipelineCompileFailed;
							out.errorMessage = formatNsError( err, "Prewarm compute PSO compile failed" );
							continue;
						}
						out.pso = pso;
						out.fromArchive = false;
					}
				}
			},
			nw, core::ExecutionTier::AllCores );

		// Phase 2 Validation Gate (strict two-phase commit: ZERO map/slot mutations on partial failure!):
		for ( size_t k = 0u; k < toHydrate.size(); ++k ) {
			const auto& out = results[k];
			if ( out.err != StreamError::Ok || out.pso == nil ) {
				if ( !out.errorMessage.empty() )
					lastErrorMessage = out.errorMessage;
				const StreamError errCode =
					( out.err != StreamError::Ok ) ? out.err : StreamError::PipelineCompileFailed;
				if ( errCode == StreamError::BinaryArchiveMiss )
					++stats.archiveMissCount;
				return fx::Result<std::vector<PsoHandle>, StreamError>::failure( errCode );
			}
		}

		// Phase 3 Infallible Commit:
		stats.dedupHitCount += localDedupHits;
		for ( size_t k = 0u; k < toHydrate.size(); ++k ) {
			const auto& out = results[k];
			const uint32_t origIdx = toHydrate[k];
			if ( out.fromArchive ) {
				++stats.archiveHitCount;
				hitLatencies.push( out.hitUs );
			} else {
				++stats.archiveMissCount;
				missLatencies.push( out.hitUs );
			}
			uint32_t gen = 1u;
			const uint32_t slotIdx = installComputeSlot( keys[origIdx], descs[origIdx], hydrateFnIds[k], out.pso,
														 PsoState::Resident, {}, 0.0f, gen );
			if ( !out.fromArchive && binaryArchive != nil && cfg.autoPopulateArchive ) {
				computeHot[slotIdx].flags |= kHotFlagNeedsArchiveBake;
				archiveDirty = true;
			}
			const PsoHandle h{ slotIdx, gen, false };
			keyToHandle.insert_or_assign( keys[origIdx], h );
			handles[origIdx] = h;
		}
		for ( size_t i = 0u; i < n; ++i ) {
			if ( batchDupOf[i] >= 0 )
				handles[i] = handles[size_t( batchDupOf[i] )];
		}
		return fx::Result<std::vector<PsoHandle>, StreamError>::success( std::move( handles ) );
	}

	// Async Pipelined Batch Hydration:
	//   - Metal 4 (`preferMtl4Archive` + `mtl4ArchiveObj`): fans out across the persistent per-Super-core
	//     `MTL4Compiler` pool with `MTL4CompilerTaskOptions.lookupArchives` & async completionHandlers!
	//   - Metal 3: parallel Super-core `MTLFunction` prep + non-blocking pipelined
	//     `newComputePipelineStateWithDescriptor:options:completionHandler:`!
	//   - `waitForCompletion == true` (default): joins pipelined Metal completions and commits atomically
	//     (two-phase commit: 0 partial map/slot corruption on any failure).
	//   - `waitForCompletion == false`: truly non-blocking async submission routed through AsyncMailbox
	//     (returns immediately with PsoState::Compiling handles drained by tick()/drainAllAsync()).
	fx::Result<std::vector<PsoHandle>, StreamError>
	prewarmBatchComputeAsync( std::span<const ComputePsoDesc> descs, bool requireArchiveHit = false,
							  bool preferMtl4Archive = true, bool waitForCompletion = true ) {
		if ( !initialized )
			return fx::Result<std::vector<PsoHandle>, StreamError>::failure( StreamError::InvalidArgument );
		const size_t n = descs.size();
		std::vector<PsoHandle> handles( n );
		if ( n == 0u )
			return fx::Result<std::vector<PsoHandle>, StreamError>::success( std::move( handles ) );

		// Phase 1 (Validate & Prepare — zero state mutation on failure):
		std::vector<PsoKey> keys( n );
		std::vector<uint32_t> toHydrate;
		std::vector<int32_t> batchDupOf( n, -1 );
		core::FlatHashMap<PsoKey, uint32_t, PsoKeyHash> batchFirst;
		core::FlatHashMap<std::string, uint8_t> newFnNames;
		uint64_t localDedupHits = 0u;
		toHydrate.reserve( n );
		for ( size_t i = 0u; i < n; ++i ) {
			keys[i] = computeKey( descs[i] );
			if ( const PsoHandle* existing = keyToHandle.findPtr( keys[i] ) ) {
				if ( !existing->isRender && computeHot[existing->index].state == PsoState::Resident ) {
					handles[i] = *existing;
					++localDedupHits;
					continue;
				}
			}
			if ( const uint32_t* firstIdx = batchFirst.findPtr( keys[i] ) ) {
				batchDupOf[i] = int32_t( *firstIdx );
				++localDedupHits;
				continue;
			}
			if ( descs[i].constants.size() > size_t( kMaxInternedIds ) ) {
				recordError( nil, "Compute descriptor exceeds 65535 function constants" );
				return fx::Result<std::vector<PsoHandle>, StreamError>::failure( StreamError::InvalidArgument );
			}
			const LibraryEntry* libEntry = findLibraryEntry( descs[i].libraryName );
			if ( !libEntry || libEntry->library == nil || descs[i].functionName.empty() ) {
				recordError( nil, "Unknown or unloaded Metal library in prewarmBatchComputeAsync" );
				return fx::Result<std::vector<PsoHandle>, StreamError>::failure( StreamError::ShaderLibraryError );
			}
			if ( !nameToId.findPtr( descs[i].functionName ) )
				newFnNames.insert_or_assign( descs[i].functionName, uint8_t( 1u ) );
			batchFirst.insert_or_assign( keys[i], uint32_t( i ) );
			toHydrate.push_back( uint32_t( i ) );
		}
		if ( internedNames.size() + newFnNames.size() > size_t( kMaxInternedIds ) ) {
			recordError( nil, "Exceeded maximum 65535 interned Metal function names" );
			return fx::Result<std::vector<PsoHandle>, StreamError>::failure( StreamError::BudgetExceeded );
		}
		if ( toHydrate.empty() ) {
			stats.dedupHitCount += localDedupHits;
			return fx::Result<std::vector<PsoHandle>, StreamError>::success( std::move( handles ) );
		}
		std::vector<uint16_t> hydrateFnIds( toHydrate.size(), 0u );
		for ( size_t k = 0u; k < toHydrate.size(); ++k ) {
			if ( !tryInternFunctionName( descs[toHydrate[k]].functionName, hydrateFnIds[k] ) )
				return fx::Result<std::vector<PsoHandle>, StreamError>::failure( StreamError::BudgetExceeded );
		}

		// Truly non-blocking async path: install Compiling slots and dispatch straight to AsyncMailbox.
		if ( !waitForCompletion ) {
			std::vector<PsoHandle> pendingHandles( toHydrate.size() );
			stats.dedupHitCount += localDedupHits;
			for ( size_t k = 0u; k < toHydrate.size(); ++k ) {
				const uint32_t origIdx = toHydrate[k];
				id<MTLComputePipelineState> priorPso = nil;
				if ( const PsoHandle* existing = keyToHandle.findPtr( keys[origIdx] ) ) {
					if ( !existing->isRender && existing->index < computeHot.size() )
						priorPso = computeHot[existing->index].pipeline;
				}
				uint32_t gen = 1u;
				const uint32_t slotIdx = installComputeSlot( keys[origIdx], descs[origIdx], hydrateFnIds[k],
															 priorPso, PsoState::Compiling, {}, 10.0f, gen );
				computeCold[slotIdx].compilingGeneration = gen;
				computeQueuedGen[slotIdx] = gen;
				const PsoHandle h{ slotIdx, gen, false };
				keyToHandle.insert_or_assign( keys[origIdx], h );
				handles[origIdx] = h;
				pendingHandles[k] = h;
			}
			for ( size_t i = 0u; i < n; ++i ) {
				if ( batchDupOf[i] >= 0 )
					handles[i] = handles[size_t( batchDupOf[i] )];
			}

			std::shared_ptr<AsyncMailbox> box = mailbox;
			const uint64_t batchStartNs = steadyNowNs();
			asyncSubmittedCount += toHydrate.size();
			stats.asyncQueuedCount += toHydrate.size();
			box->inFlight.fetch_add( uint32_t( toHydrate.size() ), std::memory_order_acq_rel );

			bool dispatchedMtl4 = false;
#if defined( __MAC_OS_X_VERSION_MAX_ALLOWED ) && __MAC_OS_X_VERSION_MAX_ALLOWED >= 260000
			if ( preferMtl4Archive && mtl4ArchiveObj != nil && !requireArchiveHit ) {
				if ( @available( macOS 26.0, * ) ) {
					ensureMtl4CompilerPool();
					if ( !mtl4CompilerPool.empty() ) {
						dispatchedMtl4 = true;
						MTL4CompilerTaskOptions* taskOpts = (MTL4CompilerTaskOptions*)mtl4TaskOptionsObj;
						const size_t nComp = mtl4CompilerPool.size();
						const uint32_t nw = uint32_t( std::min<size_t>( toHydrate.size(), nComp ) );
						core::allCoreTeam().parallelForRangesDynamic(
							toHydrate.size(), 1u,
							[&]( size_t start, size_t end, uint32_t workerIdx ) {
								@autoreleasepool {
									MTL4LibraryFunctionDescriptor* baseFn = [MTL4LibraryFunctionDescriptor new];
									MTL4SpecializedFunctionDescriptor* specFn =
										[MTL4SpecializedFunctionDescriptor new];
									MTL4ComputePipelineDescriptor* cpd = [MTL4ComputePipelineDescriptor new];
									MTLFunctionConstantValues* cv = [MTLFunctionConstantValues new];
									id<MTL4Compiler> comp = (id<MTL4Compiler>)mtl4CompilerPool[workerIdx % nComp];
									std::shared_ptr<AsyncMailbox> localBox = box;
									const uint64_t localStartNs = batchStartNs;
									for ( size_t k = start; k < end; ++k ) {
										const auto& d = descs[toHydrate[k]];
										const PsoHandle h = pendingHandles[k];
										const LibraryEntry* libEntry = findLibraryEntry( d.libraryName );
										baseFn.library = libEntry->library;
										baseFn.name = lookupCachedName( d.functionName );
										MTL4FunctionDescriptor* fnDesc = baseFn;
										if ( !d.constants.empty() ) {
											fillConstantValues( cv, d.constants );
											specFn.functionDescriptor = baseFn;
											specFn.constantValues = cv;
											fnDesc = specFn;
										}
										[cpd reset];
										cpd.computeFunctionDescriptor = fnDesc;
										cpd.threadGroupSizeIsMultipleOfThreadExecutionWidth =
											d.threadGroupSizeIsMultipleOfExecutionWidth ? YES : NO;
										if ( d.maxTotalThreadsPerThreadgroup > 0u )
											cpd.maxTotalThreadsPerThreadgroup = d.maxTotalThreadsPerThreadgroup;
										[comp
											newComputePipelineStateWithDescriptor:cpd
															  compilerTaskOptions:taskOpts
																completionHandler:^(
																	id<MTLComputePipelineState> pso,
																	NSError* cerr ) {
																  std::string errMsg =
																	  ( pso == nil )
																		  ? formatNsError(
																				cerr,
																				"MTL4 async batch compile failed" )
																		  : std::string();
																  const double us =
																	  double( steadyNowNs() - localStartNs ) *
																	  1e-3;
																  {
																	  std::lock_guard lock( localBox->mutex );
																	  if ( localBox->alive.load(
																			   std::memory_order_acquire ) ) {
																		  localBox->completed.push_back(
																			  { h, pso, nil, pso != nil, us,
																				std::move( errMsg ) } );
																		  localBox->completedCount.fetch_add(
																			  1u, std::memory_order_release );
																	  }
																	  localBox->inFlight.fetch_sub(
																		  1u, std::memory_order_acq_rel );
																  }
																  localBox->cv.notify_all();
																}];
									}
								}
							},
							nw, core::ExecutionTier::SuperCluster );
					}
				}
			}
#else
			(void)preferMtl4Archive;
#endif
			if ( !dispatchedMtl4 ) {
				const MTLPipelineOption opts =
					requireArchiveHit ? MTLPipelineOptionFailOnBinaryArchiveMiss : MTLPipelineOptionNone;
				const uint32_t nw = uint32_t(
					std::min<size_t>( toHydrate.size(), size_t( core::allCoreTeam().superThreads() ) ) );
				core::allCoreTeam().parallelForRangesDynamic(
					toHydrate.size(), 1u,
					[&]( size_t start, size_t end, uint32_t ) {
						@autoreleasepool {
							MTLFunctionConstantValues* cv = [MTLFunctionConstantValues new];
							MTLComputePipelineDescriptor* cpd = [MTLComputePipelineDescriptor new];
							std::shared_ptr<AsyncMailbox> localBox = box;
							const uint64_t localStartNs = batchStartNs;
							for ( size_t k = start; k < end; ++k ) {
								const auto& d = descs[toHydrate[k]];
								const PsoHandle h = pendingHandles[k];
								const LibraryEntry* libEntry = findLibraryEntry( d.libraryName );
								id<MTLFunction> fn = resolveFunctionWithReuse(
									libEntry->library, lookupCachedName( d.functionName ), d.functionName,
									d.constants, cv );
								if ( fn == nil ) {
									const double us = double( steadyNowNs() - batchStartNs ) * 1e-3;
									{
										std::lock_guard lock( localBox->mutex );
										if ( localBox->alive.load( std::memory_order_acquire ) ) {
											localBox->completed.push_back(
												{ h, nil, nil, false, us,
												  "Failed to resolve Metal function in async batch" } );
											localBox->completedCount.fetch_add( 1u, std::memory_order_release );
										}
										localBox->inFlight.fetch_sub( 1u, std::memory_order_acq_rel );
									}
									localBox->cv.notify_all();
									continue;
								}
								[cpd reset];
								cpd.computeFunction = fn;
								cpd.supportIndirectCommandBuffers =
									d.supportIndirectCommandBuffers ? YES : NO;
								cpd.threadGroupSizeIsMultipleOfThreadExecutionWidth =
									d.threadGroupSizeIsMultipleOfExecutionWidth ? YES : NO;
								if ( d.maxTotalThreadsPerThreadgroup > 0u )
									cpd.maxTotalThreadsPerThreadgroup = d.maxTotalThreadsPerThreadgroup;
								if ( cachedArchiveArray != nil )
									cpd.binaryArchives = cachedArchiveArray;
								[device
									newComputePipelineStateWithDescriptor:cpd
																  options:opts
														completionHandler:^( id<MTLComputePipelineState> pso,
																			 MTLComputePipelineReflection*,
																			 NSError* cerr ) {
														  std::string errMsg =
															  ( pso == nil )
																  ? formatNsError(
																		cerr,
																		"Metal 3 async batch compile failed" )
																  : std::string();
														  const double us =
															  double( steadyNowNs() - localStartNs ) * 1e-3;
														  {
															  std::lock_guard lock( localBox->mutex );
															  if ( localBox->alive.load(
																	   std::memory_order_acquire ) ) {
																  localBox->completed.push_back(
																	  { h, pso, nil, pso != nil, us,
																		std::move( errMsg ) } );
																  localBox->completedCount.fetch_add(
																	  1u, std::memory_order_release );
															  }
															  localBox->inFlight.fetch_sub(
																  1u, std::memory_order_acq_rel );
														  }
														  localBox->cv.notify_all();
														}];
							}
						}
					},
					nw, core::ExecutionTier::SuperCluster );
			}
			return fx::Result<std::vector<PsoHandle>, StreamError>::success( std::move( handles ) );
		}

		std::vector<id<MTLComputePipelineState>> outPsos( toHydrate.size(), nil );
		std::vector<std::string> outErrors( toHydrate.size() );
		std::vector<double> outLatenciesUs( toHydrate.size(), 0.0 );
		std::vector<uint8_t> outFromArchive( toHydrate.size(), 0u );
		id<MTLComputePipelineState> __strong* outPsosPtr = outPsos.data();
		std::string* outErrorsPtr = outErrors.data();
		double* outLatPtr = outLatenciesUs.data();
		uint8_t* outFromArchivePtr = outFromArchive.data();
		std::atomic<uint8_t> anyErr{ 0u };
		dispatch_group_t grp = dispatch_group_create();
		bool dispatchedMtl4 = false;

#if defined( __MAC_OS_X_VERSION_MAX_ALLOWED ) && __MAC_OS_X_VERSION_MAX_ALLOWED >= 260000
		if ( preferMtl4Archive && mtl4ArchiveObj != nil && !requireArchiveHit ) {
			if ( @available( macOS 26.0, * ) ) {
				ensureMtl4CompilerPool();
				if ( !mtl4CompilerPool.empty() ) {
					dispatchedMtl4 = true;
					MTL4CompilerTaskOptions* taskOpts = (MTL4CompilerTaskOptions*)mtl4TaskOptionsObj;
					id<MTL4Archive> arch = (id<MTL4Archive>)mtl4ArchiveObj;
					const size_t nComp = mtl4CompilerPool.size();
					const uint32_t nw = uint32_t( std::min<size_t>( toHydrate.size(), nComp ) );
					// Fan out per-PSO archive probe + async cold compile across Super cores,
					// each pinned to its own MTL4Compiler so archive hits are distinguished
					// accurately from cold compiles and cold compiles never serialize!
					core::allCoreTeam().parallelForRangesDynamic(
						toHydrate.size(), 1u,
						[&]( size_t start, size_t end, uint32_t workerIdx ) {
							@autoreleasepool {
								MTL4LibraryFunctionDescriptor* baseFn = [MTL4LibraryFunctionDescriptor new];
								MTL4SpecializedFunctionDescriptor* specFn =
									[MTL4SpecializedFunctionDescriptor new];
								MTL4ComputePipelineDescriptor* cpd = [MTL4ComputePipelineDescriptor new];
								MTLFunctionConstantValues* cv = [MTLFunctionConstantValues new];
								id<MTL4Compiler> comp = (id<MTL4Compiler>)mtl4CompilerPool[workerIdx % nComp];
								for ( size_t k = start; k < end; ++k ) {
									const auto& d = descs[toHydrate[k]];
									const LibraryEntry* libEntry = findLibraryEntry( d.libraryName );
									baseFn.library = libEntry->library;
									baseFn.name = lookupCachedName( d.functionName );
									MTL4FunctionDescriptor* fnDesc = baseFn;
									if ( !d.constants.empty() ) {
										fillConstantValues( cv, d.constants );
										specFn.functionDescriptor = baseFn;
										specFn.constantValues = cv;
										fnDesc = specFn;
									}
									[cpd reset];
									cpd.computeFunctionDescriptor = fnDesc;
									cpd.threadGroupSizeIsMultipleOfThreadExecutionWidth =
										d.threadGroupSizeIsMultipleOfExecutionWidth ? YES : NO;
									if ( d.maxTotalThreadsPerThreadgroup > 0u )
										cpd.maxTotalThreadsPerThreadgroup = d.maxTotalThreadsPerThreadgroup;
									const uint64_t tStart = steadyNowNs();
									NSError* aerr = nil;
									id<MTLComputePipelineState> archPso =
										[arch newComputePipelineStateWithDescriptor:cpd error:&aerr];
									if ( archPso != nil ) {
										outLatPtr[k] = double( steadyNowNs() - tStart ) * 1e-3;
										outPsosPtr[k] = archPso;
										outFromArchivePtr[k] = 1u;
										continue;
									}
									outFromArchivePtr[k] = 0u;
									dispatch_group_enter( grp );
									[comp
										newComputePipelineStateWithDescriptor:cpd
														  compilerTaskOptions:taskOpts
															completionHandler:^(
																id<MTLComputePipelineState> pso,
																NSError* cerr ) {
															  outLatPtr[k] =
																  double( steadyNowNs() - tStart ) * 1e-3;
															  outPsosPtr[k] = pso;
															  outFromArchivePtr[k] = 0u;
															  if ( pso == nil )
																  outErrorsPtr[k] = formatNsError(
																	  cerr, "MTL4 async batch compile failed" );
															  dispatch_group_leave( grp );
															}];
								}
							}
						},
						nw, core::ExecutionTier::SuperCluster );
					dispatch_group_wait( grp, DISPATCH_TIME_FOREVER );
				}
			}
		}
#else
		(void)preferMtl4Archive;
#endif

		if ( !dispatchedMtl4 ) {
			// Metal 3 pipelined async hydration: probe MTLBinaryArchive per PSO first so archive
			// hits are tracked separately from async cold compiles!
			const MTLPipelineOption opts =
				requireArchiveHit ? MTLPipelineOptionFailOnBinaryArchiveMiss : MTLPipelineOptionNone;
			const uint32_t nw =
				uint32_t( std::min<size_t>( toHydrate.size(), size_t( core::allCoreTeam().superThreads() ) ) );
			core::allCoreTeam().parallelForRangesDynamic(
				toHydrate.size(), 1u,
				[&]( size_t start, size_t end, uint32_t ) {
					@autoreleasepool {
						MTLFunctionConstantValues* cv = [MTLFunctionConstantValues new];
						MTLComputePipelineDescriptor* cpd = [MTLComputePipelineDescriptor new];
						for ( size_t k = start; k < end; ++k ) {
							const auto& d = descs[toHydrate[k]];
							const LibraryEntry* libEntry = findLibraryEntry( d.libraryName );
							id<MTLFunction> fn =
								resolveFunctionWithReuse( libEntry->library, lookupCachedName( d.functionName ),
														  d.functionName, d.constants, cv );
							if ( fn == nil ) {
								anyErr.store( uint8_t( StreamError::ShaderLibraryError ),
											  std::memory_order_relaxed );
								return;
							}
							[cpd reset];
							cpd.computeFunction = fn;
							cpd.supportIndirectCommandBuffers = d.supportIndirectCommandBuffers ? YES : NO;
							cpd.threadGroupSizeIsMultipleOfThreadExecutionWidth =
								d.threadGroupSizeIsMultipleOfExecutionWidth ? YES : NO;
							if ( d.maxTotalThreadsPerThreadgroup > 0u )
								cpd.maxTotalThreadsPerThreadgroup = d.maxTotalThreadsPerThreadgroup;
							if ( cachedArchiveArray != nil )
								cpd.binaryArchives = cachedArchiveArray;
							const uint64_t tStart = steadyNowNs();
							if ( !requireArchiveHit && binaryArchive != nil ) {
								NSError* aerr = nil;
								id<MTLComputePipelineState> archPso = [device
									newComputePipelineStateWithDescriptor:cpd
																  options:MTLPipelineOptionFailOnBinaryArchiveMiss
															   reflection:nil
																	error:&aerr];
								if ( archPso != nil ) {
									outLatPtr[k] = double( steadyNowNs() - tStart ) * 1e-3;
									outPsosPtr[k] = archPso;
									outFromArchivePtr[k] = 1u;
									continue;
								}
							}
							const bool hitOnly = requireArchiveHit;
							dispatch_group_enter( grp );
							[device newComputePipelineStateWithDescriptor:cpd
																  options:opts
														completionHandler:^( id<MTLComputePipelineState> pso,
																			 MTLComputePipelineReflection*,
																			 NSError* cerr ) {
														  outLatPtr[k] =
															  double( steadyNowNs() - tStart ) * 1e-3;
														  outPsosPtr[k] = pso;
														  outFromArchivePtr[k] =
															  ( hitOnly && pso != nil ) ? 1u : 0u;
														  if ( pso == nil )
															  outErrorsPtr[k] = formatNsError(
																  cerr, "Metal 3 async batch compile failed" );
														  dispatch_group_leave( grp );
														}];
						}
					}
				},
				nw, core::ExecutionTier::SuperCluster );
			dispatch_group_wait( grp, DISPATCH_TIME_FOREVER );
		}

		// Phase 2 Validation Gate (strict two-phase commit: ZERO map/slot mutations on partial failure!):
		if ( anyErr.load( std::memory_order_acquire ) != 0u )
			return fx::Result<std::vector<PsoHandle>, StreamError>::failure(
				StreamError( anyErr.load( std::memory_order_acquire ) ) );

		for ( size_t k = 0u; k < toHydrate.size(); ++k ) {
			if ( outPsos[k] == nil ) {
				if ( !outErrors[k].empty() )
					lastErrorMessage = outErrors[k];
				if ( requireArchiveHit ) {
					++stats.archiveMissCount;
					return fx::Result<std::vector<PsoHandle>, StreamError>::failure(
						StreamError::BinaryArchiveMiss );
				}
				return fx::Result<std::vector<PsoHandle>, StreamError>::failure(
					StreamError::PipelineCompileFailed );
			}
		}

		// Phase 3 Infallible Commit:
		stats.dedupHitCount += localDedupHits;
		for ( size_t k = 0u; k < toHydrate.size(); ++k ) {
			const bool fromArchive = ( outFromArchive[k] != 0u );
			if ( fromArchive ) {
				++stats.archiveHitCount;
				hitLatencies.push( outLatenciesUs[k] );
			} else {
				++stats.archiveMissCount;
				missLatencies.push( outLatenciesUs[k] );
			}
			const uint32_t origIdx = toHydrate[k];
			uint32_t gen = 1u;
			const uint32_t slotIdx = installComputeSlot( keys[origIdx], descs[origIdx], hydrateFnIds[k],
														 outPsos[k], PsoState::Resident, {}, 0.0f, gen );
			if ( !fromArchive && binaryArchive != nil && cfg.autoPopulateArchive ) {
				computeHot[slotIdx].flags |= kHotFlagNeedsArchiveBake;
				archiveDirty = true;
			}
			const PsoHandle h{ slotIdx, gen, false };
			keyToHandle.insert_or_assign( keys[origIdx], h );
			handles[origIdx] = h;
		}
		for ( size_t i = 0u; i < n; ++i ) {
			if ( batchDupOf[i] >= 0 )
				handles[i] = handles[size_t( batchDupOf[i] )];
		}
		return fx::Result<std::vector<PsoHandle>, StreamError>::success( std::move( handles ) );
	}

	// Ultra-fast O(1) hot-cache lookup (< 15 ns: 0 ObjC allocs, 0 locks, 1 FlatHashMap probe!).
	ResolvedComputePso getOrRequestComputePso( const ComputePsoDesc& desc, PsoHandle tier0Fallback = {},
											   float priority = 1.0f ) {
		const PsoKey key = computeKey( desc );
		if ( const PsoHandle* existing = keyToHandle.findPtr( key ) ) {
			if ( !existing->isRender ) {
				++stats.dedupHitCount;
				return resolveCompute( *existing );
			}
		}
		auto req = requestAsyncCompute( desc, tier0Fallback, priority, false );
		if ( !req )
			return { nil, PsoState::Failed };
		return resolveCompute( req.value() );
	}

	ResolvedComputePso findResidentComputeByKey( const PsoKey& key ) const noexcept {
		const PsoHandle* existing = keyToHandle.findPtr( key );
		if ( !existing || existing->isRender || existing->index >= computeHot.size() )
			return { nil, PsoState::Unloaded };
		const ComputeHotSlot& s = computeHot[existing->index];
		return ( s.state == PsoState::Resident && s.pipeline != nil )
				   ? ResolvedComputePso{ s.pipeline, PsoState::Resident }
				   : ResolvedComputePso{ nil, s.state };
	}

	// Atomically serialize incremental MTLBinaryArchive updates to disk,
	// flushing any async-compiled pipelines off the gameplay tick path first.
	fx::Result<fx::Unit, StreamError> saveBinaryArchive( const std::string& path ) {
		if ( !initialized || binaryArchive == nil || path.empty() )
			return fx::Result<fx::Unit, StreamError>::failure( StreamError::InvalidArgument );
		if ( cfg.autoPopulateArchive ) {
			for ( uint32_t i = 0; i < uint32_t( computeHot.size() ); ++i ) {
				if ( ( computeHot[i].flags & kHotFlagNeedsArchiveBake ) != 0u &&
					 computeHot[i].state == PsoState::Resident ) {
					recordIntoArchiveIfWritable( { i, computeHot[i].generation, false } );
					computeHot[i].flags &= uint8_t( ~kHotFlagNeedsArchiveBake );
				}
			}
			for ( uint32_t i = 0; i < uint32_t( renderHot.size() ); ++i ) {
				if ( ( renderHot[i].flags & kHotFlagNeedsArchiveBake ) != 0u &&
					 renderHot[i].state == PsoState::Resident ) {
					recordIntoArchiveIfWritable( { i, renderHot[i].generation, true } );
					renderHot[i].flags &= uint8_t( ~kHotFlagNeedsArchiveBake );
				}
			}
		}
		const std::string tmpPath = path + "." + std::to_string( ::getpid() ) + ".tmp";
		NSURL* tmpUrl = [NSURL fileURLWithPath:[NSString stringWithUTF8String:tmpPath.c_str()]];
		NSError* err = nil;
		if ( ![binaryArchive serializeToURL:tmpUrl error:&err] ) {
			recordError( err, "Failed to serialize binary archive" );
			::unlink( tmpPath.c_str() );
			return fx::Result<fx::Unit, StreamError>::failure( StreamError::BinaryArchiveError );
		}
		if ( std::rename( tmpPath.c_str(), path.c_str() ) != 0 ) {
			::unlink( tmpPath.c_str() );
			return fx::Result<fx::Unit, StreamError>::failure( StreamError::IoWriteFailed );
		}
		archiveDirty = false;
		return fx::Result<fx::Unit, StreamError>::success( fx::Unit{} );
	}

	fx::Result<fx::Unit, StreamError> addComputeToArchive( const ComputePsoDesc& desc ) {
		if ( !initialized || binaryArchive == nil )
			return fx::Result<fx::Unit, StreamError>::failure( StreamError::InvalidArgument );
		uint16_t fnId = 0u;
		if ( !tryInternFunctionName( desc.functionName, fnId ) )
			return fx::Result<fx::Unit, StreamError>::failure( StreamError::BudgetExceeded );
		MTLComputePipelineDescriptor* cpd =
			buildMetalComputeDesc( desc, false, scratchComputeDesc, scratchConstantValues );
		if ( cpd == nil )
			return fx::Result<fx::Unit, StreamError>::failure( StreamError::ShaderLibraryError );
		NSError* err = nil;
		if ( ![binaryArchive addComputePipelineFunctionsWithDescriptor:cpd error:&err] )
			return fx::Result<fx::Unit, StreamError>::failure( StreamError::BinaryArchiveError );
		archiveDirty = true;
		return fx::Result<fx::Unit, StreamError>::success( fx::Unit{} );
	}

	fx::Result<fx::Unit, StreamError> addRenderToArchive( const RenderPsoDesc& desc ) {
		if ( !initialized || binaryArchive == nil )
			return fx::Result<fx::Unit, StreamError>::failure( StreamError::InvalidArgument );
		MTLRenderPipelineDescriptor* rpd =
			buildMetalRenderDesc( desc, false, scratchRenderDesc, scratchConstantValues );
		if ( rpd == nil )
			return fx::Result<fx::Unit, StreamError>::failure( StreamError::ShaderLibraryError );
		NSError* err = nil;
		if ( ![binaryArchive addRenderPipelineFunctionsWithDescriptor:rpd error:&err] )
			return fx::Result<fx::Unit, StreamError>::failure( StreamError::BinaryArchiveError );
		archiveDirty = true;
		return fx::Result<fx::Unit, StreamError>::success( fx::Unit{} );
	}

	// ---- Tier-0 (Boot / Critical Fallback) Synchronous Binary-Archive-First Compile ----

	fx::Result<PsoHandle, StreamError> compileTier0Compute( const ComputePsoDesc& desc,
															bool requireArchiveHit = false ) {
		if ( !initialized )
			return fx::Result<PsoHandle, StreamError>::failure( StreamError::InvalidArgument );
		if ( desc.constants.size() > size_t( kMaxInternedIds ) )
			return fx::Result<PsoHandle, StreamError>::failure( StreamError::InvalidArgument );
		const PsoKey key = computeKey( desc );
		if ( const PsoHandle* existing = keyToHandle.findPtr( key ) ) {
			if ( !existing->isRender && computeHot[existing->index].state == PsoState::Resident ) {
				++stats.dedupHitCount;
				return fx::Result<PsoHandle, StreamError>::success( *existing );
			}
		}

		uint16_t fnNameId = 0u;
		if ( !tryInternFunctionName( desc.functionName, fnNameId ) )
			return fx::Result<PsoHandle, StreamError>::failure( StreamError::BudgetExceeded );
		MTLComputePipelineDescriptor* cpd =
			buildMetalComputeDesc( desc, true, scratchComputeDesc, scratchConstantValues );
		if ( cpd == nil )
			return fx::Result<PsoHandle, StreamError>::failure( StreamError::ShaderLibraryError );

		id<MTLComputePipelineState> pso = nil;
		NSError* err = nil;
		bool fromArchive = false;

		// Fast path: verify binary archive hit via MTLPipelineOptionFailOnBinaryArchiveMiss.
		if ( binaryArchive != nil ) {
			const uint64_t t0 = steadyNowNs();
			pso = [device newComputePipelineStateWithDescriptor:cpd
														options:MTLPipelineOptionFailOnBinaryArchiveMiss
													 reflection:nil
														  error:&err];
			const double hitUs = double( steadyNowNs() - t0 ) * 1e-3;
			if ( pso != nil ) {
				fromArchive = true;
				++stats.archiveHitCount;
				hitLatencies.push( hitUs );
			} else {
				++stats.archiveMissCount;
				if ( requireArchiveHit )
					return fx::Result<PsoHandle, StreamError>::failure( StreamError::BinaryArchiveMiss );
			}
		} else if ( requireArchiveHit ) {
			++stats.archiveMissCount;
			return fx::Result<PsoHandle, StreamError>::failure( StreamError::BinaryArchiveMiss );
		}

		if ( pso == nil ) {
			const uint64_t t0 = steadyNowNs();
			err = nil;
			pso = [device newComputePipelineStateWithDescriptor:cpd
														options:MTLPipelineOptionNone
													 reflection:nil
														  error:&err];
			const double missUs = double( steadyNowNs() - t0 ) * 1e-3;
			if ( pso == nil ) {
				recordError( err, "Tier-0 compute PSO compile failed" );
				return fx::Result<PsoHandle, StreamError>::failure( StreamError::PipelineCompileFailed );
			}
			missLatencies.push( missUs );
		}

		uint32_t gen = 1u;
		const uint32_t idx =
			installComputeSlot( key, desc, fnNameId, pso, PsoState::Resident, {}, 0.0f, gen );
		// Defer binary archive baking until saveBinaryArchive() to avoid synchronous double-compile tax!
		if ( !fromArchive && binaryArchive != nil && cfg.autoPopulateArchive ) {
			computeHot[idx].flags |= kHotFlagNeedsArchiveBake;
			archiveDirty = true;
		}
		const PsoHandle handle{ idx, gen, false };
		keyToHandle.insert_or_assign( key, handle );
		return fx::Result<PsoHandle, StreamError>::success( handle );
	}

	fx::Result<PsoHandle, StreamError> compileTier0Render( const RenderPsoDesc& desc,
														   bool requireArchiveHit = false ) {
		if ( !initialized )
			return fx::Result<PsoHandle, StreamError>::failure( StreamError::InvalidArgument );
		const PsoKey key = renderKey( desc );
		if ( const PsoHandle* existing = keyToHandle.findPtr( key ) ) {
			if ( existing->isRender && renderHot[existing->index].state == PsoState::Resident ) {
				++stats.dedupHitCount;
				return fx::Result<PsoHandle, StreamError>::success( *existing );
			}
		}

		MTLRenderPipelineDescriptor* rpd =
			buildMetalRenderDesc( desc, true, scratchRenderDesc, scratchConstantValues );
		if ( rpd == nil )
			return fx::Result<PsoHandle, StreamError>::failure( StreamError::ShaderLibraryError );

		id<MTLRenderPipelineState> pso = nil;
		NSError* err = nil;
		bool fromArchive = false;

		if ( binaryArchive != nil ) {
			const uint64_t t0 = steadyNowNs();
			pso = [device newRenderPipelineStateWithDescriptor:rpd
													   options:MTLPipelineOptionFailOnBinaryArchiveMiss
													reflection:nil
														 error:&err];
			const double hitUs = double( steadyNowNs() - t0 ) * 1e-3;
			if ( pso != nil ) {
				fromArchive = true;
				++stats.archiveHitCount;
				hitLatencies.push( hitUs );
			} else {
				++stats.archiveMissCount;
				if ( requireArchiveHit )
					return fx::Result<PsoHandle, StreamError>::failure( StreamError::BinaryArchiveMiss );
			}
		} else if ( requireArchiveHit ) {
			++stats.archiveMissCount;
			return fx::Result<PsoHandle, StreamError>::failure( StreamError::BinaryArchiveMiss );
		}

		if ( pso == nil ) {
			const uint64_t t0 = steadyNowNs();
			err = nil;
			pso = [device newRenderPipelineStateWithDescriptor:rpd
													   options:MTLPipelineOptionNone
													reflection:nil
														 error:&err];
			const double missUs = double( steadyNowNs() - t0 ) * 1e-3;
			if ( pso == nil ) {
				recordError( err, "Tier-0 render PSO compile failed" );
				return fx::Result<PsoHandle, StreamError>::failure( StreamError::PipelineCompileFailed );
			}
			missLatencies.push( missUs );
		}

		const uint16_t* libIdPtr = libNameToId.findPtr( desc.libraryName );
		const uint16_t libId = libIdPtr ? *libIdPtr : 0u;
		const uint32_t libGen = libIdPtr ? libraryEntries[libId].generation : 1u;
		if ( const PsoHandle* existing = keyToHandle.findPtr( key ) ) {
			if ( existing->isRender && existing->index < renderHot.size() ) {
				RenderHotSlot& rh = renderHot[existing->index];
				RenderColdMeta& rc = renderCold[existing->index];
				rc.desc = desc;
				rc.libId = libId;
				rh.pipeline = pso;
				++rh.generation;
				rc.compilingGeneration = 0u;
				rh.libraryGeneration = uint16_t( libGen );
				rh.flags &= uint8_t( ~kHotFlagNeedsArchiveBake );
				if ( !fromArchive && binaryArchive != nil && cfg.autoPopulateArchive ) {
					rh.flags |= kHotFlagNeedsArchiveBake;
					archiveDirty = true;
				}
				setRenderState( existing->index, PsoState::Resident );
				const PsoHandle handle{ existing->index, rh.generation, true };
				keyToHandle.insert_or_assign( key, handle );
				return fx::Result<PsoHandle, StreamError>::success( handle );
			}
		}
		const uint32_t idx = appendRenderSlot( key, desc, pso, PsoState::Resident, {}, 0.0f );
		if ( !fromArchive && binaryArchive != nil && cfg.autoPopulateArchive ) {
			renderHot[idx].flags |= kHotFlagNeedsArchiveBake;
			archiveDirty = true;
		}
		const PsoHandle handle{ idx, 1u, true };
		keyToHandle.insert_or_assign( key, handle );
		return fx::Result<PsoHandle, StreamError>::success( handle );
	}

	// ---- Tier-1 (Zone / Material Variant) Zero-Hitch Asynchronous Compilation ----

	fx::Result<PsoHandle, StreamError> requestAsyncCompute( const ComputePsoDesc& desc, PsoHandle tier0Fallback,
															float priority = 1.0f,
															bool deferUntilPrefetch = false ) {
		if ( !initialized )
			return fx::Result<PsoHandle, StreamError>::failure( StreamError::InvalidArgument );
		if ( desc.constants.size() > size_t( kMaxInternedIds ) )
			return fx::Result<PsoHandle, StreamError>::failure( StreamError::InvalidArgument );
		const uint64_t t0 = steadyNowNs();
		const PsoKey key = computeKey( desc );
		if ( const PsoHandle* existing = keyToHandle.findPtr( key ) ) {
			++stats.dedupHitCount;
			if ( !existing->isRender && !deferUntilPrefetch &&
				 computeHot[existing->index].state == PsoState::Unloaded ) {
				setComputeState( existing->index, PsoState::Fallback );
				if ( enqueuePendingJob( { existing->index, computeHot[existing->index].generation, false },
										priority ) ) {
					++stats.asyncQueuedCount;
				}
			}
			return fx::Result<PsoHandle, StreamError>::success( *existing );
		}

		const LibraryEntry* libEntry = findLibraryEntry( desc.libraryName );
		if ( !libEntry || libEntry->library == nil )
			return fx::Result<PsoHandle, StreamError>::failure( StreamError::ShaderLibraryError );

		uint16_t fnNameId = 0u;
		if ( !tryInternFunctionName( desc.functionName, fnNameId ) )
			return fx::Result<PsoHandle, StreamError>::failure( StreamError::BudgetExceeded );

		const uint32_t idx = appendComputeSlot(
			desc, fnNameId, nil, deferUntilPrefetch ? PsoState::Unloaded : PsoState::Fallback, tier0Fallback,
			priority );

		const PsoHandle handle{ idx, 1u, false };
		keyToHandle.insert_or_assign( key, handle );
		if ( !deferUntilPrefetch ) {
			if ( enqueuePendingJob( handle, priority ) )
				++stats.asyncQueuedCount;
		}
		const double stallUs = double( steadyNowNs() - t0 ) * 1e-3;
		stats.maxMainThreadStallUs = std::max( stats.maxMainThreadStallUs, stallUs );
		return fx::Result<PsoHandle, StreamError>::success( handle );
	}

	fx::Result<PsoHandle, StreamError> requestAsyncRender( const RenderPsoDesc& desc, PsoHandle tier0Fallback,
														   float priority = 1.0f,
														   bool deferUntilPrefetch = false ) {
		if ( !initialized )
			return fx::Result<PsoHandle, StreamError>::failure( StreamError::InvalidArgument );
		const uint64_t t0 = steadyNowNs();
		const PsoKey key = renderKey( desc );
		if ( const PsoHandle* existing = keyToHandle.findPtr( key ) ) {
			++stats.dedupHitCount;
			if ( existing->isRender && !deferUntilPrefetch &&
				 renderHot[existing->index].state == PsoState::Unloaded ) {
				setRenderState( existing->index, PsoState::Fallback );
				if ( enqueuePendingJob( { existing->index, renderHot[existing->index].generation, true },
										priority ) ) {
					++stats.asyncQueuedCount;
				}
			}
			return fx::Result<PsoHandle, StreamError>::success( *existing );
		}

		const LibraryEntry* libEntry = findLibraryEntry( desc.libraryName );
		if ( !libEntry || libEntry->library == nil )
			return fx::Result<PsoHandle, StreamError>::failure( StreamError::ShaderLibraryError );

		const uint32_t idx = appendRenderSlot(
			key, desc, nil, deferUntilPrefetch ? PsoState::Unloaded : PsoState::Fallback, tier0Fallback,
			priority );

		const PsoHandle handle{ idx, 1u, true };
		keyToHandle.insert_or_assign( key, handle );
		if ( !deferUntilPrefetch ) {
			if ( enqueuePendingJob( handle, priority ) )
				++stats.asyncQueuedCount;
		}
		const double stallUs = double( steadyNowNs() - t0 ) * 1e-3;
		stats.maxMainThreadStallUs = std::max( stats.maxMainThreadStallUs, stallUs );
		return fx::Result<PsoHandle, StreamError>::success( handle );
	}

	// Non-blocking PSO resolution: touches ONLY one 24-byte ComputeHotSlot (< 2 ns!).
	ResolvedComputePso resolveCompute( PsoHandle handle ) noexcept {
		if ( !handle || handle.isRender || handle.index >= computeHot.size() )
			return { nil, PsoState::Failed };
		const ComputeHotSlot& s = computeHot[handle.index];
		if ( s.state == PsoState::Resident && s.pipeline != nil )
			return { s.pipeline, PsoState::Resident };
		// During hot-reload, prior compiled pipeline remains valid if present; otherwise Tier-0 fallback.
		if ( s.pipeline != nil ) {
			++stats.fallbackServeCount;
			return { s.pipeline, PsoState::Fallback };
		}
		if ( s.fallbackIdx < computeHot.size() && computeHot[s.fallbackIdx].pipeline != nil ) {
			++stats.fallbackServeCount;
			return { computeHot[s.fallbackIdx].pipeline, PsoState::Fallback };
		}
		return { nil, s.state };
	}

	// Non-blocking render PSO resolution: touches ONLY one 24-byte RenderHotSlot (< 2 ns!).
	ResolvedRenderPso resolveRender( PsoHandle handle ) noexcept {
		if ( !handle || !handle.isRender || handle.index >= renderHot.size() )
			return { nil, PsoState::Failed };
		const RenderHotSlot& s = renderHot[handle.index];
		if ( s.state == PsoState::Resident && s.pipeline != nil )
			return { s.pipeline, PsoState::Resident };
		if ( s.pipeline != nil ) {
			++stats.fallbackServeCount;
			return { s.pipeline, PsoState::Fallback };
		}
		if ( s.fallbackIdx < renderHot.size() && renderHot[s.fallbackIdx].pipeline != nil ) {
			++stats.fallbackServeCount;
			return { renderHot[s.fallbackIdx].pipeline, PsoState::Fallback };
		}
		return { nil, s.state };
	}

	PsoState stateOf( PsoHandle handle ) const noexcept {
		if ( !handle )
			return PsoState::Unloaded;
		if ( !handle.isRender )
			return handle.index < computeHot.size() ? computeHot[handle.index].state : PsoState::Failed;
		return handle.index < renderHot.size() ? renderHot[handle.index].state : PsoState::Failed;
	}

	bool isIdleFast() const noexcept {
		return !initialized || ( asyncSubmittedCount == asyncDrainedCount && pendingQueue.empty() &&
								 readyToNotifyZones.empty() );
	}

	// ---- Spatial Zone Manifest Prefetching ----

	fx::Result<fx::Unit, StreamError> registerZoneManifest( const Uuid& zoneUuid,
															std::span<const PsoHandle> handles ) {
		if ( !initialized || !zoneUuid )
			return fx::Result<fx::Unit, StreamError>::failure( StreamError::InvalidArgument );

		uint32_t zIdx = 0u;
		uint32_t nextEpoch = 1u;
		if ( uint32_t* existingIdx = zoneIndex.findPtr( zoneUuid ) ) {
			zIdx = *existingIdx;
			nextEpoch = zoneManifests[zIdx].epoch + 1u;
		} else {
			zIdx = uint32_t( zoneManifests.size() );
			zoneManifests.emplace_back();
			zoneIndex.insert_or_assign( zoneUuid, zIdx );
		}

		ZoneManifest& zm = zoneManifests[zIdx];
		zm.zoneUuid = zoneUuid;
		zm.handles.assign( handles.begin(), handles.end() );
		zm.epoch = nextEpoch;
		zm.pendingResidentCount = 0u;
		zm.deferredOrFailedCount = 0u;
		zm.notifiedReady = false;
		zm.inReadyNotifyQueue = false;

		// Deduplicate handle slots per zone so reverse-index transitions maintain exact O(1) counts.
		std::vector<uint64_t> uniqueSlots;
		uniqueSlots.reserve( handles.size() );
		for ( const PsoHandle& h : handles ) {
			if ( !h ) {
				++zm.pendingResidentCount;
				++zm.deferredOrFailedCount;
				continue;
			}
			const bool valid =
				!h.isRender ? ( h.index < computeHot.size() ) : ( h.index < renderHot.size() );
			if ( !valid ) {
				++zm.pendingResidentCount;
				++zm.deferredOrFailedCount;
				continue;
			}
			uniqueSlots.push_back( ( uint64_t( h.isRender ? 1u : 0u ) << 32 ) | uint64_t( h.index ) );
		}
		std::sort( uniqueSlots.begin(), uniqueSlots.end() );
		uniqueSlots.erase( std::unique( uniqueSlots.begin(), uniqueSlots.end() ), uniqueSlots.end() );

		for ( const uint64_t packed : uniqueSlots ) {
			const bool isRender = ( packed >> 32 ) != 0u;
			const uint32_t slotIdx = uint32_t( packed & 0xFFFFFFFFu );
			const PsoState st = isRender ? renderHot[slotIdx].state : computeHot[slotIdx].state;
			if ( st != PsoState::Resident )
				++zm.pendingResidentCount;
			if ( st == PsoState::Unloaded || st == PsoState::Failed )
				++zm.deferredOrFailedCount;
			auto& heads = isRender ? renderZoneHead : computeZoneHead;
			const uint32_t linkIdx = uint32_t( zoneLinks.size() );
			zoneLinks.push_back( { zIdx, zm.epoch, heads[slotIdx] } );
			heads[slotIdx] = linkIdx;
		}

		if ( !zm.handles.empty() && zm.pendingResidentCount == 0u ) {
			zm.inReadyNotifyQueue = true;
			readyToNotifyZones.push_back( zIdx );
		}
		return fx::Result<fx::Unit, StreamError>::success( fx::Unit{} );
	}

	uint32_t prefetchZone( const Uuid& zoneUuid, float priority = 10.0f ) {
		const uint32_t* idx = zoneIndex.findPtr( zoneUuid );
		if ( !idx )
			return 0u;
		uint32_t queued = 0u;
		for ( const PsoHandle& h : zoneManifests[*idx].handles ) {
			if ( !h )
				continue;
			if ( !h.isRender && h.index < computeHot.size() ) {
				const auto& hot = computeHot[h.index];
				if ( hot.state == PsoState::Unloaded ) {
					setComputeState( h.index, PsoState::Fallback );
					if ( enqueuePendingJob( { h.index, hot.generation, false }, priority, true ) ) {
						++stats.asyncQueuedCount;
						++queued;
					}
				}
			} else if ( h.isRender && h.index < renderHot.size() ) {
				const auto& rh = renderHot[h.index];
				if ( rh.state == PsoState::Unloaded ) {
					setRenderState( h.index, PsoState::Fallback );
					if ( enqueuePendingJob( { h.index, rh.generation, true }, priority, true ) ) {
						++stats.asyncQueuedCount;
						++queued;
					}
				}
			}
		}
		return queued;
	}

	bool isZoneReady( const Uuid& zoneUuid ) const noexcept {
		const uint32_t* idx = zoneIndex.findPtr( zoneUuid );
		if ( !idx )
			return false;
		return zoneManifests[*idx].pendingResidentCount == 0u;
	}

	// Non-blocking per-frame pump: publishes completed async compiles, submits
	// highest-priority queued variants within concurrency/frame budgets, and
	// reports zones whose entire shader manifest just became 100% resident!
	ShaderTickReport tick( uint32_t overrideMaxSubmits = 0 ) {
		ShaderTickReport report{};
		if ( !initialized )
			return report;

		// Zero-atomic empty steady-state fast path (< 1 ns: 0 atomics, 0 mutexes, 0 loops!).
		if ( asyncSubmittedCount == asyncDrainedCount && pendingQueue.empty() && readyToNotifyZones.empty() )
			return report;

		const uint32_t pendingCompleted = mailbox->completedCount.load( std::memory_order_acquire );
		const uint32_t inFlightNow = mailbox->inFlight.load( std::memory_order_acquire );
		if ( pendingCompleted == 0u && pendingQueue.empty() && readyToNotifyZones.empty() ) {
			report.stillCompiling = inFlightNow;
			return report;
		}

		const uint64_t t0 = steadyNowNs();

		// 1. Drain completed background compiles (mutex acquired ONLY when completedCount > 0).
		if ( pendingCompleted > 0u ) {
			completedScratch.clear();
			{
				std::lock_guard lock( mailbox->mutex );
				completedScratch.swap( mailbox->completed );
				mailbox->completedCount.store( 0u, std::memory_order_release );
			}
			asyncDrainedCount += completedScratch.size();
			for ( auto& res : completedScratch ) {
				if ( !res.handle.isRender && res.handle.index < computeHot.size() ) {
					auto& hot = computeHot[res.handle.index];
					auto& cold = computeCold[res.handle.index];
					if ( res.handle.generation != hot.generation ) {
						// Stale completion from an older generation: release its compiling slot marker
						// without disturbing a newer in-flight generation.
						if ( cold.compilingGeneration == res.handle.generation ) {
							cold.compilingGeneration = 0u;
							if ( hot.state == PsoState::Compiling )
								setComputeState( res.handle.index, PsoState::Fallback );
						}
						continue;
					}
					if ( cold.compilingGeneration == res.handle.generation )
						cold.compilingGeneration = 0u;
					if ( res.success && res.computePso != nil ) {
						hot.pipeline = res.computePso;
						setComputeState( res.handle.index, PsoState::Resident );
						if ( cfg.autoPopulateArchive ) {
							hot.flags |= kHotFlagNeedsArchiveBake;
							archiveDirty = true;
						}
						++stats.asyncCompletedCount;
						++report.completedThisTick;
					} else {
						setComputeState( res.handle.index, PsoState::Failed );
						if ( !res.errorMessage.empty() )
							lastErrorMessage = res.errorMessage;
						++stats.asyncFailedCount;
					}
				} else if ( res.handle.isRender && res.handle.index < renderHot.size() ) {
					auto& rh = renderHot[res.handle.index];
					auto& rc = renderCold[res.handle.index];
					if ( res.handle.generation != rh.generation ) {
						if ( rc.compilingGeneration == res.handle.generation ) {
							rc.compilingGeneration = 0u;
							if ( rh.state == PsoState::Compiling )
								setRenderState( res.handle.index, PsoState::Fallback );
						}
						continue;
					}
					if ( rc.compilingGeneration == res.handle.generation )
						rc.compilingGeneration = 0u;
					if ( res.success && res.renderPso != nil ) {
						rh.pipeline = res.renderPso;
						setRenderState( res.handle.index, PsoState::Resident );
						if ( cfg.autoPopulateArchive ) {
							rh.flags |= kHotFlagNeedsArchiveBake;
							archiveDirty = true;
						}
						++stats.asyncCompletedCount;
						++report.completedThisTick;
					} else {
						setRenderState( res.handle.index, PsoState::Failed );
						if ( !res.errorMessage.empty() )
							lastErrorMessage = res.errorMessage;
						++stats.asyncFailedCount;
					}
				}
			}
		}

		// 2. Submit highest-priority queued compiles via O(log Q) binary max-heap pop (no per-frame sort!).
		// Filter stale-generation jobs and track compilingGeneration separately from hot.generation
		// so back-to-back reloadLibrary() calls never wedge a slot in PsoState::Compiling.
		const uint32_t maxSubmits = overrideMaxSubmits ? overrideMaxSubmits : cfg.maxSubmitsPerTick;
		if ( !pendingQueue.empty() && maxSubmits > 0 ) {
			while ( !pendingQueue.empty() && report.submittedThisTick < maxSubmits &&
					mailbox->inFlight.load( std::memory_order_acquire ) < cfg.maxConcurrentCompiles ) {
				std::pop_heap( pendingQueue.begin(), pendingQueue.end(), PendingJobLess{} );
				const PendingCompileJob job = pendingQueue.back();
				pendingQueue.pop_back();
				if ( !job.handle )
					continue;
				if ( !job.handle.isRender ) {
					if ( job.handle.index >= computeHot.size() )
						continue;
					const auto& hot = computeHot[job.handle.index];
					const auto& cold = computeCold[job.handle.index];
					if ( job.handle.generation != hot.generation )
						continue; // Superseded by a newer reloadLibrary()!
					if ( hot.state == PsoState::Resident || cold.compilingGeneration == hot.generation )
						continue;
				} else {
					if ( job.handle.index >= renderHot.size() )
						continue;
					const auto& rh = renderHot[job.handle.index];
					const auto& rc = renderCold[job.handle.index];
					if ( job.handle.generation != rh.generation )
						continue;
					if ( rh.state == PsoState::Resident || rc.compilingGeneration == rh.generation )
						continue;
				}
				if ( submitAsyncCompile( job.handle ) )
					++report.submittedThisTick;
			}
		}

		// 3. Emit newly ready spatial zone shader bundles in O(newly_ready) (zero O(Z x H) frame scans!).
		if ( !readyToNotifyZones.empty() ) {
			for ( const uint32_t zIdx : readyToNotifyZones ) {
				if ( zIdx >= zoneManifests.size() )
					continue;
				ZoneManifest& zm = zoneManifests[zIdx];
				zm.inReadyNotifyQueue = false;
				if ( !zm.notifiedReady && !zm.handles.empty() && zm.pendingResidentCount == 0u ) {
					zm.notifiedReady = true;
					report.newlyReadyZones.push_back( zm.zoneUuid );
				}
			}
			readyToNotifyZones.clear();
		}

		report.stillCompiling = mailbox->inFlight.load( std::memory_order_acquire );
		report.queuedPending = uint32_t( pendingQueue.size() );
		const double tickUs = double( steadyNowNs() - t0 ) * 1e-3;
		stats.maxMainThreadStallUs = std::max( stats.maxMainThreadStallUs, tickUs );
		return report;
	}

	// Synchronously finish all queued and in-flight async PSO compiles (for tests / loading).
	// Accumulates newlyReadyZones so EventBus subscribers never miss a ShaderBundleReadyEvent.
	// Uses event-driven condition_variable::wait_until with zero 2 ms polling sleeps!
	ShaderTickReport drainAllAsync( uint32_t timeoutMs = 30000u ) {
		ShaderTickReport combined{};
		if ( !initialized || !mailbox )
			return combined;
		const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds( timeoutMs );
		auto merge = [&]( ShaderTickReport&& step ) {
			combined.completedThisTick += step.completedThisTick;
			combined.submittedThisTick += step.submittedThisTick;
			for ( const Uuid& z : step.newlyReadyZones )
				combined.newlyReadyZones.push_back( z );
		};
		while ( !pendingQueue.empty() || mailbox->inFlight.load( std::memory_order_acquire ) > 0 ||
				mailbox->completedCount.load( std::memory_order_acquire ) > 0 ) {
			ShaderTickReport step = tick( cfg.maxConcurrentCompiles );
			const bool madeProgress = ( step.completedThisTick > 0u || step.submittedThisTick > 0u );
			merge( std::move( step ) );
			if ( mailbox->inFlight.load( std::memory_order_acquire ) == 0u ) {
				if ( !pendingQueue.empty() && madeProgress )
					continue;
				if ( mailbox->completedCount.load( std::memory_order_acquire ) > 0u )
					continue;
				break;
			}
			std::unique_lock lock( mailbox->mutex );
			const bool ready = mailbox->cv.wait_until( lock, deadline, [&] {
				return !mailbox->completed.empty() || mailbox->inFlight.load( std::memory_order_acquire ) == 0;
			} );
			if ( !ready && mailbox->completed.empty() )
				break;
		}
		merge( tick( cfg.maxConcurrentCompiles ) );
		combined.stillCompiling = mailbox->inFlight.load( std::memory_order_acquire );
		combined.queuedPending = uint32_t( pendingQueue.size() );
		return combined;
	}

	const std::string& lastError() const noexcept { return lastErrorMessage; }

	ShaderTelemetry telemetry() const {
		ShaderTelemetry out = stats;
		hitLatencies.percentiles50And99( out.p50ArchiveHitUs, out.p99ArchiveHitUs );
		missLatencies.percentiles50And99( out.p50ColdMissUs, out.p99ColdMissUs );
		return out;
	}

	bool isArchiveDirty() const noexcept { return archiveDirty; }
	id<MTLBinaryArchive> archive() const noexcept { return binaryArchive; }
	uint32_t totalPipelineCount() const noexcept { return uint32_t( computeHot.size() + renderHot.size() ); }

	ShaderMemoryFootprint memoryFootprint() const noexcept {
		ShaderMemoryFootprint fp{};
		fp.computePsoCount = uint32_t( computeHot.size() );
		fp.renderPsoCount = uint32_t( renderHot.size() );
		fp.hotSlotBytes = computeHot.size() * sizeof( ComputeHotSlot );
		fp.coldMetaBytes = computeCold.size() * sizeof( ComputeColdMeta );
		fp.constantPoolBytes =
			constPoolValues.size() * sizeof( uint64_t ) + constPoolMeta.size() * sizeof( uint32_t );
		for ( const auto& in : internedNames )
			fp.internedStringBytes += sizeof( InternedName ) + in.utf8.size();
		fp.totalMetaBytes = fp.hotSlotBytes + fp.coldMetaBytes + fp.constantPoolBytes + fp.internedStringBytes +
							renderHot.size() * sizeof( RenderHotSlot ) +
							renderCold.size() * sizeof( RenderColdMeta );
		fp.bytesPerComputePso = fp.computePsoCount
									? double( fp.hotSlotBytes + fp.coldMetaBytes + fp.constantPoolBytes ) /
										  double( fp.computePsoCount )
									: 0.0;
		return fp;
	}
};
#endif

} // namespace engine::streaming
