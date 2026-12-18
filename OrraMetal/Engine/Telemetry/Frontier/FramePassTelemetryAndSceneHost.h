#pragma once
#ifndef ORRA_TELEMETRY_FRONTIER_FRAME_PASS_TELEMETRY_AND_SCENE_HOST_H
#define ORRA_TELEMETRY_FRONTIER_FRAME_PASS_TELEMETRY_AND_SCENE_HOST_H

// ============================================================================
// Phase 1 Item 1: 64-Stage Lockless ExtendedLivePassClock (Compute + Vertex +
//                 Fragment + Blit — ZERO untimed passes) +
//                 Lockless Apple Continuous-Time CpuSubScopeClock +
//                 Engine-Owned ISceneFrameSource Host & Fixed 4-Scene 4K60 Route
//
// 100% engine-generic pure C++20 / Objective-C++ / Metal 3.1 architecture:
//   - Zero locks on GPU flight claiming, pass stage binding, or CPU sub-scopes.
//   - Zero heap allocations on hot-path frame begin, pass bind, commit, audit,
//     snapshot recording, or report generation.
//   - Full 64-stage GPU active bitmask using generation-tagged lock-free 64-bit
//     CAS pairs (split boundLo / boundHi with ABA-proof taking generation).
//   - Decoupled engine-owned frame loop enforcing simulation off draw callback,
//     streaming off simulation tick, and zero per-frame CPU uploads.
// ============================================================================

#include "Engine/Core/Config.hpp"
#include "Engine/Telemetry/Profiler.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <limits>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#if defined( __APPLE__ )
#include <mach/mach_time.h>
#endif

#if defined( __OBJC__ )
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#endif

namespace engine::telemetry::frontier {

inline constexpr uint32_t kMaxExtendedGpuStages = 64u;
inline constexpr uint32_t kCanonicalGpuStageCount = 36u;
inline constexpr uint32_t kCanonicalCpuSubScopeCount = 6u;
inline constexpr uint32_t kFixedFourSceneCount = 4u;
inline constexpr size_t kTelemetryCacheLineBytes = 128u;

// ============================================================================
// 1. Strict Mirrored Engine Config Schema
//    Mirrored JSON:
//      Engine/Config/Telemetry/Frontier/frame_pass_telemetry_and_scene_host_config.json
// ============================================================================

struct FramePassTelemetryConfig {
	uint32_t targetWidth = 3840u;
	uint32_t targetHeight = 2160u;
	uint32_t targetFps = 60u;
	double frameBudgetMs = 16.6667;
	uint32_t passClockFlights = 4u;
	uint32_t passClockHistory = 600u;
	uint32_t cpuSubscopeHistory = 600u;
	uint32_t maxGpuStages = 64u;
	bool enableBlitPassTiming = true;
	bool enableParallelCommandEncoding = true;
	bool forbidPerFrameCpuUploads = true;
	double districtCrossingBudgetMs = 33.0;
	double warmStartupBudgetS = 3.0;
	double coldStartupBudgetS = 8.0;

	[[nodiscard]] bool isValid() const noexcept;

	[[nodiscard]] static engine::core::ConfigResult<FramePassTelemetryConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath );

	[[nodiscard]] static engine::core::ConfigResult<const FramePassTelemetryConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry );
};

// ============================================================================
// 2. 64-Stage GPU Pass Stage Taxonomy & Reporting Types
// ============================================================================

enum class ExtendedPassStageKind : uint8_t {
	Compute = 0u,
	Vertex = 1u,
	Fragment = 2u,
	Blit = 3u,
};

enum class ExtendedPassStageCategory : uint8_t {
	Shadows = 0u,
	VisibilityOpaque = 1u,
	HairFibre = 2u,
	DermalSubsurface = 3u,
	WetLensRefraction = 4u,
	Reflections = 5u,
	TemporalReconstruction = 6u,
	OpticsPostProcess = 7u,
	BlitResolve = 8u,
	Display = 9u,
	Custom = 10u,
};

[[nodiscard]] constexpr const char* extendedPassStageKindName( ExtendedPassStageKind kind ) noexcept {
	switch ( kind ) {
		case ExtendedPassStageKind::Compute:
			return "Compute";
		case ExtendedPassStageKind::Vertex:
			return "Vertex";
		case ExtendedPassStageKind::Fragment:
			return "Fragment";
		case ExtendedPassStageKind::Blit:
			return "Blit";
	}
	return "Unknown";
}

[[nodiscard]] constexpr const char*
extendedPassStageCategoryName( ExtendedPassStageCategory category ) noexcept {
	switch ( category ) {
		case ExtendedPassStageCategory::Shadows:
			return "Shadows";
		case ExtendedPassStageCategory::VisibilityOpaque:
			return "VisibilityOpaque";
		case ExtendedPassStageCategory::HairFibre:
			return "HairFibre";
		case ExtendedPassStageCategory::DermalSubsurface:
			return "DermalSubsurface";
		case ExtendedPassStageCategory::WetLensRefraction:
			return "WetLensRefraction";
		case ExtendedPassStageCategory::Reflections:
			return "Reflections";
		case ExtendedPassStageCategory::TemporalReconstruction:
			return "TemporalReconstruction";
		case ExtendedPassStageCategory::OpticsPostProcess:
			return "OpticsPostProcess";
		case ExtendedPassStageCategory::BlitResolve:
			return "BlitResolve";
		case ExtendedPassStageCategory::Display:
			return "Display";
		case ExtendedPassStageCategory::Custom:
			return "Custom";
	}
	return "Custom";
}

struct ExtendedPassStage {
	const char* name = nullptr;
	ExtendedPassStageKind kind = ExtendedPassStageKind::Compute;
	ExtendedPassStageCategory category = ExtendedPassStageCategory::Custom;
};

struct ExtendedPassStageTime {
	const char* name = nullptr;
	ExtendedPassStageKind kind = ExtendedPassStageKind::Compute;
	ExtendedPassStageCategory category = ExtendedPassStageCategory::Custom;
	uint32_t frames = 0u;
	double medianMs = 0.0;
	double p95Ms = 0.0;
	double maxMs = 0.0;
	double lastMs = 0.0;
};

template <unsigned N> struct ExtendedLivePassReport {
	static_assert( N > 0u && N <= kMaxExtendedGpuStages,
				   "ExtendedLivePassReport supports 1 to 64 GPU stages" );

	bool available = false;
	const char* unavailable = "";
	std::array<ExtendedPassStageTime, N> stages{};
	uint64_t timed = 0u;
	uint64_t passedOver = 0u;
	uint64_t refused = 0u;
	uint32_t timedStageCount = 0u;
	uint32_t untimedStageCount = 0u;
	uint32_t blitStageCount = 0u;
	double submissionMedianMs = 0.0;
	double submissionP95Ms = 0.0;
	double submissionMaxMs = 0.0;
	double totalStageMedianSumMs = 0.0;
};

[[nodiscard]] std::array<ExtendedPassStage, kCanonicalGpuStageCount> makeCanonical36StageCatalog() noexcept;

// ============================================================================
// 3. 64-Stage Zero-Allocation Lockless GPU Clock (Objective-C++ / Metal 3.1)
// ============================================================================

#if defined( __OBJC__ )

template <unsigned N> class ExtendedLivePassClock {
	static_assert( N > 0u && N <= kMaxExtendedGpuStages,
				   "ExtendedLivePassClock supports 1 to 64 GPU stages" );
	static constexpr unsigned kStride = 2u * N;
	static constexpr uint64_t kPlaceBits = 16u;
	static constexpr uint64_t kPlaceMask = ( uint64_t( 1u ) << kPlaceBits ) - 1u;

	struct Ring {
		std::atomic<float>* values = nullptr;
		std::atomic<uint64_t> written{ 0u };
		std::atomic<float> lastMs{ std::numeric_limits<float>::quiet_NaN() };

		void keep( uint32_t capacity, float value ) noexcept;
		[[nodiscard]] uint32_t read( uint32_t capacity, float* into ) const noexcept;
	};

	struct Flight {
		static constexpr uint64_t kFree = 0u;
		static constexpr uint64_t kOut = 1u;
		static constexpr uint64_t kCommitted = 2u;

		id<MTLCounterSampleBuffer> samples = nil;
		std::atomic<uint64_t> state{ ( uint64_t( 1u ) << 2u ) | kFree };
		// Split 64-stage active bitmask into two generation-tagged 64-bit lock-free atomics:
		//   boundLo: high 32 bits = (taking & 0xffffffff), low 32 bits = stages [0..31]
		//   boundHi: high 32 bits = (taking & 0xffffffff), low 32 bits = stages [32..63]
		std::atomic<uint64_t> boundLo{ uint64_t( 1u ) << 32u };
		std::atomic<uint64_t> boundHi{ uint64_t( 1u ) << 32u };

		[[nodiscard]] static constexpr uint64_t word( uint64_t taking, uint64_t phase ) noexcept {
			return ( taking << 2u ) | phase;
		}
		[[nodiscard]] static constexpr uint64_t tag( uint64_t taking ) noexcept {
			return ( taking & 0xFFFFFFFFull ) << 32u;
		}

		[[nodiscard]] bool bindSingle( uint64_t taking, unsigned stage ) noexcept;
		[[nodiscard]] bool bindRenderPair( uint64_t taking, unsigned vertexStage ) noexcept;
		[[nodiscard]] uint64_t loadActiveMask( uint64_t taking ) const noexcept;
		void comeBack( uint64_t taking ) noexcept;
	};

	struct State {
		std::array<ExtendedPassStage, N> stages{};
		std::unique_ptr<Flight[]> flights;
		uint32_t flightCount = 0u;
		id<MTLDevice> device = nil;
		MTLTimestamp cpuOrigin = 0u;
		MTLTimestamp gpuOrigin = 0u;
		std::shared_ptr<Profiler> sink;
		bool enableBlitTiming = true;

		uint32_t history = 0u;
		std::unique_ptr<std::atomic<float>[]> storage;
		std::array<Ring, N> stageMs{};
		Ring submissionMs{};
		std::atomic<uint64_t> timed{ 0u };
		std::atomic<uint64_t> refused{ 0u };
		std::atomic<uint64_t> passedOver{ 0u };

		void land( uint32_t index, uint64_t taking, id<MTLCommandBuffer> done ) noexcept;
	};

	struct Held {
		Flight* flight = nullptr;
		uint64_t taking = 0u;
	};

	std::shared_ptr<State> state_;
	std::unique_ptr<float[]> scratch_;
	const char* unavailable_ = "The extended pass clock was not set up.";

	[[nodiscard]] static double quantile( const float* sorted, uint32_t count, double q ) noexcept;
	[[nodiscard]] Held named( uint64_t ticket ) const noexcept;

public:
	ExtendedLivePassClock() = default;
	ExtendedLivePassClock( const ExtendedLivePassClock& ) = delete;
	ExtendedLivePassClock& operator=( const ExtendedLivePassClock& ) = delete;

	bool setup( id<MTLDevice> device, const std::array<ExtendedPassStage, N>& stages, uint32_t flights,
				uint32_t history, bool enableBlitTiming = true, std::shared_ptr<Profiler> sink = nullptr );

	bool setup( id<MTLDevice> device, const std::array<ExtendedPassStage, N>& stages,
				const FramePassTelemetryConfig& config, std::shared_ptr<Profiler> sink = nullptr );

	[[nodiscard]] bool available() const noexcept;
	[[nodiscard]] bool blitTimingEnabled() const noexcept;
	[[nodiscard]] uint64_t begin() noexcept;

	void compute( uint64_t ticket, unsigned stage, MTLComputePassDescriptor* pass );
	[[nodiscard]] MTLComputePassDescriptor* compute( uint64_t ticket, unsigned stage );

	void render( uint64_t ticket, unsigned stage, MTLRenderPassDescriptor* pass );

	void blit( uint64_t ticket, unsigned stage, MTLBlitPassDescriptor* pass );
	[[nodiscard]] MTLBlitPassDescriptor* blit( uint64_t ticket, unsigned stage );

	void commit( uint64_t ticket, id<MTLCommandBuffer> commands );

	[[nodiscard]] ExtendedLivePassReport<N> report() const noexcept;
};

#endif // defined(__OBJC__)

// ============================================================================
// 4. Zero-Allocation Lockless CPU Sub-Scope Clock (mach_continuous_time)
// ============================================================================

[[nodiscard]] double machTimebaseNsPerTick() noexcept;
[[nodiscard]] uint64_t readContinuousTimeTicks() noexcept;
[[nodiscard]] double continuousTicksToMs( uint64_t deltaTicks ) noexcept;
[[nodiscard]] uint64_t continuousTicksToNs( uint64_t deltaTicks ) noexcept;

enum class CpuSubScopeKind : uint8_t {
	Simulation = 0u,
	Streaming = 1u,
	VisibilityCull = 2u,
	CommandEncode = 3u,
	UploadAudit = 4u,
	PresentWait = 5u,
};

[[nodiscard]] constexpr const char* cpuSubScopeKindName( CpuSubScopeKind kind ) noexcept {
	switch ( kind ) {
		case CpuSubScopeKind::Simulation:
			return "Simulation";
		case CpuSubScopeKind::Streaming:
			return "Streaming";
		case CpuSubScopeKind::VisibilityCull:
			return "VisibilityCull";
		case CpuSubScopeKind::CommandEncode:
			return "CommandEncode";
		case CpuSubScopeKind::UploadAudit:
			return "UploadAudit";
		case CpuSubScopeKind::PresentWait:
			return "PresentWait";
	}
	return "Unknown";
}

struct CpuSubScopeDescriptor {
	const char* name = nullptr;
	CpuSubScopeKind kind = CpuSubScopeKind::Simulation;
};

struct CpuSubScopeStats {
	const char* name = nullptr;
	CpuSubScopeKind kind = CpuSubScopeKind::Simulation;
	uint64_t totalWritten = 0u;
	uint32_t samples = 0u;
	double minMs = 0.0;
	double meanMs = 0.0;
	double p50Ms = 0.0;
	double p95Ms = 0.0;
	double p99Ms = 0.0;
	double maxMs = 0.0;
	double lastMs = 0.0;
};

template <unsigned M> struct CpuSubScopeReport {
	static_assert( M > 0u && M <= 64u, "CpuSubScopeReport supports 1 to 64 CPU sub-scopes" );

	bool initialized = false;
	uint64_t frameIndex = 0u;
	std::array<CpuSubScopeStats, M> scopes{};
	uint64_t perFrameCpuUploadsBytes = 0u;
	uint64_t totalCpuUploadsBytes = 0u;
	uint64_t perFrameHotAllocs = 0u;
	uint64_t totalHotAllocs = 0u;
	uint64_t uploadViolationFrames = 0u;
	uint64_t allocViolationFrames = 0u;
	uint64_t simulationOnDrawCallbackViolations = 0u;
	uint64_t streamingOnTickViolations = 0u;
};

[[nodiscard]] std::array<CpuSubScopeDescriptor, kCanonicalCpuSubScopeCount>
makeCanonicalCpuSubScopes() noexcept;

template <unsigned M> class CpuSubScopeClock {
	static_assert( M > 0u && M <= 64u, "CpuSubScopeClock supports 1 to 64 CPU sub-scopes" );

	struct alignas( kTelemetryCacheLineBytes ) ScopeRing {
		std::atomic<float>* values = nullptr;
		std::atomic<uint64_t> written{ 0u };
		std::atomic<float> lastMs{ std::numeric_limits<float>::quiet_NaN() };

		void keep( uint32_t capacity, float value ) noexcept;
		[[nodiscard]] uint32_t read( uint32_t capacity, float* into ) const noexcept;
	};

	std::array<CpuSubScopeDescriptor, M> scopes_{};
	std::unique_ptr<std::atomic<float>[]> storage_;
	std::unique_ptr<ScopeRing[]> rings_;
	std::unique_ptr<float[]> scratch_;
	uint32_t history_ = 0u;
	bool initialized_ = false;

	std::atomic<uint64_t> frameIndex_{ 0u };
	std::atomic<uint64_t> perFrameCpuUploadsBytes_{ 0u };
	std::atomic<uint64_t> totalCpuUploadsBytes_{ 0u };
	std::atomic<uint64_t> perFrameHotAllocs_{ 0u };
	std::atomic<uint64_t> totalHotAllocs_{ 0u };
	std::atomic<uint64_t> uploadViolationFrames_{ 0u };
	std::atomic<uint64_t> allocViolationFrames_{ 0u };
	std::atomic<uint64_t> simulationOnDrawCallbackViolations_{ 0u };
	std::atomic<uint64_t> streamingOnTickViolations_{ 0u };

	[[nodiscard]] static double quantile( const float* sorted, uint32_t count, double q ) noexcept;

public:
	CpuSubScopeClock() = default;
	CpuSubScopeClock( const CpuSubScopeClock& ) = delete;
	CpuSubScopeClock& operator=( const CpuSubScopeClock& ) = delete;

	bool setup( const std::array<CpuSubScopeDescriptor, M>& scopes, uint32_t history );
	void resetSamples() noexcept;

	[[nodiscard]] bool initialized() const noexcept;
	[[nodiscard]] uint32_t historyCapacity() const noexcept;

	void beginFrame( uint64_t frameIndex ) noexcept;
	void recordDurationMs( unsigned scopeIndex, double durationMs ) noexcept;
	void recordDurationMs( CpuSubScopeKind kind, double durationMs ) noexcept;
	void recordCpuUploadBytes( uint64_t bytes ) noexcept;
	void recordHotAllocation( uint64_t count = 1u ) noexcept;
	void recordSimulationOnDrawCallbackViolation() noexcept;
	void recordStreamingOnTickViolation() noexcept;
	void endFrameAudit( bool forbidPerFrameCpuUploads ) noexcept;

	[[nodiscard]] uint64_t perFrameCpuUploadsBytes() const noexcept;
	[[nodiscard]] uint64_t totalCpuUploadsBytes() const noexcept;
	[[nodiscard]] uint64_t perFrameHotAllocs() const noexcept;
	[[nodiscard]] uint64_t totalHotAllocs() const noexcept;
	[[nodiscard]] uint64_t uploadViolationFrames() const noexcept;
	[[nodiscard]] uint64_t allocViolationFrames() const noexcept;
	[[nodiscard]] uint64_t simulationOnDrawCallbackViolations() const noexcept;
	[[nodiscard]] uint64_t streamingOnTickViolations() const noexcept;

	[[nodiscard]] CpuSubScopeReport<M> report() const noexcept;
};

template <unsigned M> class ScopedCpuSubTimer {
	CpuSubScopeClock<M>* clock_ = nullptr;
	unsigned scopeIndex_ = 0u;
	uint64_t startTicks_ = 0u;
	bool stopped_ = false;

public:
	ScopedCpuSubTimer( CpuSubScopeClock<M>* clock, unsigned scopeIndex ) noexcept;
	ScopedCpuSubTimer( CpuSubScopeClock<M>& clock, unsigned scopeIndex ) noexcept;
	ScopedCpuSubTimer( CpuSubScopeClock<M>* clock, CpuSubScopeKind kind ) noexcept;
	ScopedCpuSubTimer( CpuSubScopeClock<M>& clock, CpuSubScopeKind kind ) noexcept;
	~ScopedCpuSubTimer() noexcept;

	ScopedCpuSubTimer( const ScopedCpuSubTimer& ) = delete;
	ScopedCpuSubTimer& operator=( const ScopedCpuSubTimer& ) = delete;
	ScopedCpuSubTimer( ScopedCpuSubTimer&& ) = delete;
	ScopedCpuSubTimer& operator=( ScopedCpuSubTimer&& ) = delete;

	double stopAndGetMs() noexcept;
};

template <unsigned M>
ScopedCpuSubTimer( CpuSubScopeClock<M>&, unsigned ) -> ScopedCpuSubTimer<M>;
template <unsigned M>
ScopedCpuSubTimer( CpuSubScopeClock<M>*, unsigned ) -> ScopedCpuSubTimer<M>;
template <unsigned M>
ScopedCpuSubTimer( CpuSubScopeClock<M>&, CpuSubScopeKind ) -> ScopedCpuSubTimer<M>;
template <unsigned M>
ScopedCpuSubTimer( CpuSubScopeClock<M>*, CpuSubScopeKind ) -> ScopedCpuSubTimer<M>;

using CanonicalCpuSubScopeClock = CpuSubScopeClock<kCanonicalCpuSubScopeCount>;
using CanonicalScopedCpuSubTimer = ScopedCpuSubTimer<kCanonicalCpuSubScopeCount>;

// ============================================================================
// 5. Engine-Owned Frame Loop, ISceneFrameSource & Fixed 4-Scene 4K60 Route
// ============================================================================

struct SceneVec3 {
	float x = 0.0f;
	float y = 0.0f;
	float z = 0.0f;
};

struct SceneCameraPose {
	SceneVec3 position{ 0.0f, 1.7f, 0.0f };
	SceneVec3 target{ 0.0f, 1.5f, 10.0f };
	SceneVec3 up{ 0.0f, 1.0f, 0.0f };
	float verticalFovDeg = 50.0f;
	float nearPlaneM = 0.1f;
	float farPlaneM = 2000.0f;
	float focalDistanceM = 8.0f;
	float apertureFStop = 2.8f;
	float shutterSeconds = 1.0f / 120.0f;
	float iso = 100.0f;
};

struct SceneLightingPreset {
	const char* presetName = "NeutralOvercast";
	SceneVec3 keyDirection{ -0.45f, -0.78f, 0.43f };
	SceneVec3 keyRadiance{ 6.5f, 6.2f, 5.8f };
	SceneVec3 skyIrradiance{ 1.2f, 1.35f, 1.6f };
	float sunElevationDeg = 35.0f;
	float sunAzimuthDeg = 135.0f;
	float atmosphericTurbidity = 2.4f;
	float precipitationIntensity = 0.0f;
	float surfaceWetness = 0.0f;
	float volumetricFogDensity = 0.002f;
	float exposureEv100 = 10.0f;
};

struct SceneViewPacket {
	uint64_t frameIndex = 0u;
	uint64_t simulationTickIndex = 0u;
	uint32_t sceneIndex = 0u;
	uint32_t sceneLocalFrame = 0u;
	uint32_t viewportWidth = 3840u;
	uint32_t viewportHeight = 2160u;
	double simulationTimeS = 0.0;
	double interpolationAlpha = 0.0;
	SceneCameraPose camera{};
	SceneLightingPreset lighting{};
	uint32_t visibleMeshletCount = 0u;
	uint32_t visibleInstanceCount = 0u;
	uint32_t activeLightCount = 0u;
	uint32_t activeHairStrandCount = 0u;
	bool districtCrossingActive = false;
	bool wetLensActive = false;
	bool volumetricsActive = false;
};

struct SceneDrawCommandItem {
	uint32_t passStageIndex = 0u;
	ExtendedPassStageKind stageKind = ExtendedPassStageKind::Compute;
	uint32_t pipelineKey = 0u;
	uint32_t instanceOffset = 0u;
	uint32_t instanceCount = 0u;
	uint32_t threadgroupsX = 0u;
	uint32_t threadgroupsY = 0u;
	uint32_t threadgroupsZ = 1u;
	uint32_t vertexCount = 0u;
	uint32_t blitByteCount = 0u;
};

struct SceneDrawCommandBatch {
	static constexpr uint32_t kMaxInlineCommands = 64u;

	std::array<SceneDrawCommandItem, kMaxInlineCommands> items{};
	uint32_t count = 0u;
	uint32_t workerLaneIndex = 0u;
	uint64_t cpuUploadBytes = 0u;

	void clear() noexcept {
		count = 0u;
		cpuUploadBytes = 0u;
	}

	[[nodiscard]] bool push( const SceneDrawCommandItem& item ) noexcept {
		if ( count >= kMaxInlineCommands ) {
			return false;
		}
		items[count++] = item;
		return true;
	}

	[[nodiscard]] std::span<const SceneDrawCommandItem> span() const noexcept {
		return std::span<const SceneDrawCommandItem>( items.data(), count );
	}
};

enum class FrameExecutionPhase : uint8_t {
	Idle = 0u,
	SimulationTick = 1u,
	StreamingStep = 2u,
	ViewBuild = 3u,
	DrawCallbackEncode = 4u,
	UploadAudit = 5u,
	PresentWait = 6u,
};

struct SceneFrameContext {
	uint64_t frameIndex = 0u;
	uint32_t sceneIndex = 0u;
	uint32_t sceneLocalFrame = 0u;
	uint32_t viewportWidth = 3840u;
	uint32_t viewportHeight = 2160u;
	uint32_t parallelLaneCount = 1u;
	bool parallelEncodingEnabled = true;
	bool blitPassTimingEnabled = true;
	bool forbidPerFrameCpuUploads = true;
	const SceneViewPacket* view = nullptr;
	SceneDrawCommandBatch* commandBatches = nullptr;
	CanonicalCpuSubScopeClock* cpuClock = nullptr;
	uint64_t gpuPassTicket = 0u;
	void* nativeCommandQueue = nullptr;
	void* nativeCommandBuffer = nullptr;
	void* nativePassClock = nullptr;
	uint64_t reportedCpuUploadBytes = 0u;
	uint64_t reportedHotAllocations = 0u;
	uint32_t encodedPassCount = 0u;
	uint32_t encodedBlitPassCount = 0u;
	uint32_t encodedParallelCommandBuffers = 0u;

	void recordCpuUploadBytes( uint64_t bytes ) noexcept {
		reportedCpuUploadBytes += bytes;
		if ( cpuClock != nullptr ) {
			cpuClock->recordCpuUploadBytes( bytes );
		}
	}

	void recordHotAllocation( uint64_t count = 1u ) noexcept {
		reportedHotAllocations += count;
		if ( cpuClock != nullptr ) {
			cpuClock->recordHotAllocation( count );
		}
	}
};

struct SceneFrameTelemetrySnapshot {
	uint64_t frameIndex = 0u;
	uint32_t sceneIndex = 0u;
	uint32_t sceneLocalFrame = 0u;
	bool isWarmup = false;
	uint32_t viewportWidth = 3840u;
	uint32_t viewportHeight = 2160u;
	double frameTotalCpuMs = 0.0;
	double simulationMs = 0.0;
	double streamingMs = 0.0;
	double visibilityCullMs = 0.0;
	double commandEncodeMs = 0.0;
	double uploadAuditMs = 0.0;
	double presentWaitMs = 0.0;
	double gpuSubmissionMs = 0.0;
	uint64_t perFrameCpuUploadsBytes = 0u;
	uint64_t perFrameHotAllocs = 0u;
	uint32_t encodedPassCount = 0u;
	uint32_t encodedBlitPassCount = 0u;
	uint32_t encodedParallelCommandBuffers = 0u;
	bool simulationDecoupledFromDraw = true;
	bool streamingDecoupledFromTick = true;
	bool withinFrameBudget = true;
};

enum class BenchmarkSceneId : uint32_t {
	OpenVista4K = 0u,
	WetStreetReflections4K = 1u,
	DenseGroomAndSubsurface4K = 2u,
	DynamicStormVolumetrics4K = 3u,
};

struct BenchmarkSceneSpec {
	BenchmarkSceneId id = BenchmarkSceneId::OpenVista4K;
	const char* name = "";
	const char* description = "";
	uint32_t targetWidth = 3840u;
	uint32_t targetHeight = 2160u;
	uint32_t targetFps = 60u;
	uint32_t warmupFrames = 8u;
	uint32_t measuredFrames = 60u;
	double frameBudgetMs = 16.6667;
	SceneCameraPose startPose{};
	SceneCameraPose endPose{};
	SceneLightingPreset lighting{};
	uint32_t expectedMeshlets = 0u;
	uint32_t expectedInstances = 0u;
	uint32_t expectedLights = 0u;
	uint32_t expectedHairStrands = 0u;
	bool expectWetLens = false;
	bool expectVolumetrics = false;
	bool expectDistrictCrossing = false;

	[[nodiscard]] SceneCameraPose evaluateCameraPose( double t01 ) const noexcept;
};

struct FixedFourSceneRoute {
	static constexpr uint32_t kSceneCount = kFixedFourSceneCount;

	std::array<BenchmarkSceneSpec, kSceneCount> scenes{};

	[[nodiscard]] static FixedFourSceneRoute
	makeDefault4K60Route( const FramePassTelemetryConfig& cfg = FramePassTelemetryConfig{} ) noexcept;

	[[nodiscard]] uint32_t totalMeasuredFrames() const noexcept;
	[[nodiscard]] uint32_t totalFramesIncludingWarmup() const noexcept;
};

struct BenchmarkSceneReport {
	BenchmarkSceneId sceneId = BenchmarkSceneId::OpenVista4K;
	const char* sceneName = "";
	uint32_t warmupFrames = 0u;
	uint32_t measuredFrames = 0u;
	double cpuFrameP50Ms = 0.0;
	double cpuFrameP95Ms = 0.0;
	double cpuFrameMaxMs = 0.0;
	double simulationP95Ms = 0.0;
	double streamingP95Ms = 0.0;
	double visibilityCullP95Ms = 0.0;
	double commandEncodeP95Ms = 0.0;
	uint64_t totalCpuUploadsBytes = 0u;
	uint64_t totalHotAllocs = 0u;
	uint64_t decouplingViolations = 0u;
	uint64_t uploadViolationFrames = 0u;
	bool passedBudget = true;
};

struct FourSceneRouteReport {
	std::array<BenchmarkSceneReport, FixedFourSceneRoute::kSceneCount> scenes{};
	uint64_t totalMeasuredFrames = 0u;
	uint64_t totalCpuUploadsBytes = 0u;
	uint64_t totalHotAllocs = 0u;
	uint64_t totalDecouplingViolations = 0u;
	uint64_t totalUploadViolations = 0u;
	uint64_t totalAllocViolations = 0u;
	bool allScenesPassed = false;
};

class ISceneFrameSource {
public:
	virtual ~ISceneFrameSource() = default;

	// Decoupled fixed-rate simulation step (must NEVER execute inside draw callback).
	virtual void prepareSimulationTick( double dtSeconds ) = 0;

	// Decoupled streaming residency step (must NEVER execute inside simulation tick or draw callback).
	virtual void prepareStreamingStep() = 0;

	// Builds immutable interpolated camera/lighting/visibility view packet for the render frame.
	[[nodiscard]] virtual SceneViewPacket buildSceneView( double interpAlpha ) = 0;

	// Encodes compute/render/blit passes into pre-allocated parallel command batches / Metal encoders.
	virtual void encodeRenderPasses( SceneFrameContext& frameCtx ) = 0;

	// Optional hook fired when FixedFourSceneRoute transitions to a new benchmark scene.
	virtual void onBenchmarkSceneActivated( const BenchmarkSceneSpec& /*sceneSpec*/ ) {}
};

class EngineSceneFrameHost {
public:
	using HotAllocCounterFn = uint64_t ( * )() noexcept;
	using PresentWaitHookFn = void ( * )( void* userData ) noexcept;

private:
	FramePassTelemetryConfig config_{};
	CanonicalCpuSubScopeClock cpuClock_{};
	std::unique_ptr<SceneDrawCommandBatch[]> commandBatches_;
	uint32_t parallelLaneCount_ = 1u;
	std::unique_ptr<SceneFrameTelemetrySnapshot[]> snapshots_;
	mutable std::unique_ptr<double[]> quantileScratch_;
	uint32_t maxSnapshots_ = 0u;
	uint32_t snapshotCount_ = 0u;
	bool initialized_ = false;

	HotAllocCounterFn hotAllocCounterFn_ = nullptr;
	PresentWaitHookFn presentWaitHookFn_ = nullptr;
	void* presentWaitUserData_ = nullptr;

	std::atomic<uint64_t> frameCounter_{ 0u };
	std::atomic<uint64_t> simTickCount_{ 0u };
	std::atomic<uint64_t> streamingStepCount_{ 0u };
	std::atomic<uint64_t> drawCallbackCount_{ 0u };
	std::atomic<uint64_t> decouplingViolations_{ 0u };
	std::atomic<FrameExecutionPhase> currentPhase_{ FrameExecutionPhase::Idle };
	std::atomic<bool> inDrawCallback_{ false };
	std::atomic<bool> inSimulationTick_{ false };

	double lastSimulationMs_ = 0.0;
	double lastStreamingMs_ = 0.0;

	[[nodiscard]] static double computeDoubleQuantile( const double* sorted, uint32_t count,
													   double q ) noexcept;

public:
	EngineSceneFrameHost() = default;
	EngineSceneFrameHost( const EngineSceneFrameHost& ) = delete;
	EngineSceneFrameHost& operator=( const EngineSceneFrameHost& ) = delete;

	bool initialize( const FramePassTelemetryConfig& cfg, uint32_t maxRecordedSnapshots = 4096u,
					 uint32_t parallelLanes = 0u );

	void resetSession() noexcept;
	void setHotAllocationCounterHook( HotAllocCounterFn probeFn ) noexcept;
	void setPresentWaitHook( PresentWaitHookFn hookFn, void* userData = nullptr ) noexcept;

	double runSimulationTick( ISceneFrameSource& source, double dtSeconds );
	double runStreamingStep( ISceneFrameSource& source );

	SceneFrameTelemetrySnapshot runDrawCallback( ISceneFrameSource& source, double interpAlpha,
												 uint32_t sceneIndex, uint32_t sceneLocalFrame,
												 bool isWarmup, double gpuSubmissionMs = 0.0,
												 void* nativeCommandQueue = nullptr,
												 void* nativeCommandBuffer = nullptr,
												 void* nativePassClock = nullptr,
												 uint64_t gpuPassTicket = 0u,
												 uint64_t preFrameHotAllocs = 0u,
												 bool hasPreFrameHotAllocs = false );

	SceneFrameTelemetrySnapshot runDecoupledFrame( ISceneFrameSource& source, double fixedSimDtS,
												   double interpAlpha, uint32_t sceneIndex,
												   uint32_t sceneLocalFrame, bool isWarmup,
												   double gpuSubmissionMs = 0.0,
												   void* nativeCommandQueue = nullptr,
												   void* nativeCommandBuffer = nullptr,
												   void* nativePassClock = nullptr,
												   uint64_t gpuPassTicket = 0u );

	FourSceneRouteReport runFixedFourSceneBenchmark( ISceneFrameSource& source,
													 const FixedFourSceneRoute& route,
													 void* nativeCommandQueue = nullptr );

	[[nodiscard]] FourSceneRouteReport summarizeRoute( const FixedFourSceneRoute& route ) const noexcept;

	[[nodiscard]] std::string exportTelemetryJson( const FixedFourSceneRoute& route,
												   const FourSceneRouteReport& report ) const;

	[[nodiscard]] bool initialized() const noexcept { return initialized_; }
	[[nodiscard]] const FramePassTelemetryConfig& config() const noexcept { return config_; }
	[[nodiscard]] CanonicalCpuSubScopeClock& cpuClock() noexcept { return cpuClock_; }
	[[nodiscard]] const CanonicalCpuSubScopeClock& cpuClock() const noexcept { return cpuClock_; }
	[[nodiscard]] uint32_t parallelLaneCount() const noexcept { return parallelLaneCount_; }
	[[nodiscard]] uint32_t snapshotCount() const noexcept { return snapshotCount_; }
	[[nodiscard]] std::span<const SceneFrameTelemetrySnapshot> snapshots() const noexcept {
		return std::span<const SceneFrameTelemetrySnapshot>( snapshots_.get(), snapshotCount_ );
	}
	[[nodiscard]] FrameExecutionPhase currentPhase() const noexcept {
		return currentPhase_.load( std::memory_order_acquire );
	}
	[[nodiscard]] bool isInDrawCallback() const noexcept {
		return inDrawCallback_.load( std::memory_order_acquire );
	}
	[[nodiscard]] bool isInSimulationTick() const noexcept {
		return inSimulationTick_.load( std::memory_order_acquire );
	}
	[[nodiscard]] uint64_t simTickCount() const noexcept {
		return simTickCount_.load( std::memory_order_acquire );
	}
	[[nodiscard]] uint64_t streamingStepCount() const noexcept {
		return streamingStepCount_.load( std::memory_order_acquire );
	}
	[[nodiscard]] uint64_t drawCallbackCount() const noexcept {
		return drawCallbackCount_.load( std::memory_order_acquire );
	}
	[[nodiscard]] uint64_t decouplingViolations() const noexcept {
		return decouplingViolations_.load( std::memory_order_acquire );
	}
};

} // namespace engine::telemetry::frontier

#endif // ORRA_TELEMETRY_FRONTIER_FRAME_PASS_TELEMETRY_AND_SCENE_HOST_H
