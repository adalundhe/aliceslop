#pragma once

// ============================================================================
// Render Lane 2: Async Render Graph, Automatic Apple Silicon TBDR Subpass
// Fusion, Hardware MTLCounterSampleBuffer GPU Profiling, Closed-Loop DRS
// Governor, Roofline/Occupancy Gate & Perceptual Visual-Regression Gate
//
// 100% engine-generic C++20 (+ optional Objective-C++ Metal 3.1 backend).
// Composes cleanly with Engine/Render/Graph/RenderGraph.hpp and
// Engine/Render/FramePacer.hpp. All policy limits load strictly from mirrored
// JSON config via Engine/Core/Config.hpp (ConfigRegistry / ConfigReader).
// ============================================================================

#include "Engine/Core/Config.hpp"
#include "Engine/Core/Effect.hpp"
#include "Engine/Render/FramePacer.hpp"
#include "Engine/Render/Graph/AsyncRenderGraphTbdrAndProfiling.h"
#include "Engine/Render/Graph/RenderGraph.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#ifdef __OBJC__
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#endif

namespace engine::render::graph {

// ============================================================================
// 1. Strict Mirrored JSON Configuration Schema (Zero Hardcoded Policy Caps)
// ============================================================================

struct AsyncSchedulerConfig {
	uint32_t maxPasses = 128u;
	uint32_t maxResources = 256u;
	uint32_t maxSyncEvents = 64u;
	float minAsyncOverlapBenefitUs = 25.0f;
	bool preferAsyncComputeWhenIndependent = true;
	bool pruneTransitiveBarriers = true;

	[[nodiscard]] bool operator==( const AsyncSchedulerConfig& ) const noexcept = default;
};

struct TbdrFusionConfig {
	uint32_t maxSubpassFusionChain = 8u;
	uint32_t maxColorAttachmentsPerGroup = 8u;
	uint32_t tileWidthPx = 32u;
	uint32_t tileHeightPx = 32u;
	uint32_t tileImageblockBudgetBytes = 32768u;
	float dramTrafficMultiplierRw = 2.0f;

	[[nodiscard]] bool operator==( const TbdrFusionConfig& ) const noexcept = default;
};

struct DrsGovernorConfig {
	float targetBudgetMs = 16.6667f;
	float minScale = 0.50f;
	float maxScale = 1.00f;
	float scaleStepQuantization = 0.025f;
	float emaAlphaUp = 0.35f;
	float emaAlphaDown = 0.12f;
	float pidKp = 0.30f;
	float pidKi = 0.04f;
	float pidKd = 0.15f;
	float integralClampMs = 8.0f;
	float downscaleThresholdRatio = 0.95f;
	float upscaleThresholdRatio = 0.80f;
	float spikeBypassRatio = 1.15f;
	uint32_t downHysteresisFrames = 2u;
	uint32_t upHysteresisFrames = 8u;
	float maxDownstepPerFrame = 0.125f;
	float maxUpstepPerFrame = 0.050f;

	[[nodiscard]] bool operator==( const DrsGovernorConfig& ) const noexcept = default;
};

struct RooflineGateConfig {
	float peakMemoryBandwidthGBs = 546.0f;
	float peakFp32Tflops = 18.0f;
	float minAchievedBandwidthEfficiency = 0.25f;
	float minSimdOccupancy = 0.50f;
	float minAluUtilization = 0.20f;
	float maxAllowedPassDurationUs = 16667.0f;

	[[nodiscard]] bool operator==( const RooflineGateConfig& ) const noexcept = default;
};

struct PerceptualGateConfig {
	float pixelsPerDegree = 67.0f;
	float maxMeanFlip = 0.05f;
	float maxP95Flip = 0.15f;
	float minSsim = 0.98f;
	float maxMeanDeltaE2000 = 1.50f;
	float hdrExposure = 1.0f;
	float ssimK1 = 0.01f;
	float ssimK2 = 0.03f;
	float flipQc = 0.70f;
	float flipQf = 0.50f;
	float flipColorWeight = 1.0f;
	float flipFeatureWeight = 0.25f;
	uint32_t ssimTileSize = 8u;
	uint32_t gpuThreadgroupWidth = 8u;
	uint32_t gpuThreadgroupHeight = 8u;
	uint32_t counterSampleCapacity = 128u;

	[[nodiscard]] bool operator==( const PerceptualGateConfig& ) const noexcept = default;
};

struct AsyncRenderGraphTbdrAndProfilingConfig {
	bool enableAsyncComputeScheduling = true;
	bool enableTbdrSubpassFusion = true;
	bool enableGpuProfiling = true;
	bool enableDrsGovernor = true;
	bool enablePerceptualGate = true;
	bool enableRooflineGate = true;

	AsyncSchedulerConfig asyncScheduler{};
	TbdrFusionConfig tbdrFusion{};
	DrsGovernorConfig drs{};
	RooflineGateConfig roofline{};
	PerceptualGateConfig perceptualGate{};

	[[nodiscard]] bool operator==( const AsyncRenderGraphTbdrAndProfilingConfig& ) const noexcept = default;

	[[nodiscard]] bool isValid() const noexcept {
		if ( asyncScheduler.maxPasses == 0u || asyncScheduler.maxResources == 0u ||
			 asyncScheduler.maxSyncEvents == 0u ) {
			return false;
		}
		if ( !std::isfinite( asyncScheduler.minAsyncOverlapBenefitUs ) ||
			 asyncScheduler.minAsyncOverlapBenefitUs < 0.0f ) {
			return false;
		}
		if ( tbdrFusion.maxSubpassFusionChain == 0u || tbdrFusion.maxColorAttachmentsPerGroup == 0u ||
			 tbdrFusion.tileWidthPx == 0u || tbdrFusion.tileHeightPx == 0u ||
			 tbdrFusion.tileImageblockBudgetBytes == 0u || !std::isfinite( tbdrFusion.dramTrafficMultiplierRw ) ||
			 tbdrFusion.dramTrafficMultiplierRw < 1.0f ) {
			return false;
		}
		if ( !std::isfinite( drs.targetBudgetMs ) || drs.targetBudgetMs <= 0.0f || !std::isfinite( drs.minScale ) ||
			 !std::isfinite( drs.maxScale ) || drs.minScale <= 0.0f || drs.minScale > drs.maxScale ||
			 !std::isfinite( drs.scaleStepQuantization ) || drs.scaleStepQuantization <= 0.0f ||
			 !std::isfinite( drs.emaAlphaUp ) || drs.emaAlphaUp <= 0.0f || drs.emaAlphaUp > 1.0f ||
			 !std::isfinite( drs.emaAlphaDown ) || drs.emaAlphaDown <= 0.0f || drs.emaAlphaDown > 1.0f ||
			 drs.upscaleThresholdRatio >= drs.downscaleThresholdRatio || drs.downHysteresisFrames == 0u ||
			 drs.upHysteresisFrames == 0u ) {
			return false;
		}
		if ( !std::isfinite( roofline.peakMemoryBandwidthGBs ) || roofline.peakMemoryBandwidthGBs <= 0.0f ||
			 !std::isfinite( roofline.peakFp32Tflops ) || roofline.peakFp32Tflops <= 0.0f ||
			 roofline.minSimdOccupancy < 0.0f || roofline.minSimdOccupancy > 1.0f ) {
			return false;
		}
		if ( !std::isfinite( perceptualGate.pixelsPerDegree ) || perceptualGate.pixelsPerDegree <= 0.0f ||
			 perceptualGate.minSsim < 0.0f || perceptualGate.minSsim > 1.0f || perceptualGate.maxMeanFlip < 0.0f ||
			 perceptualGate.maxMeanFlip > 1.0f || perceptualGate.ssimTileSize == 0u ||
			 perceptualGate.gpuThreadgroupWidth == 0u || perceptualGate.gpuThreadgroupHeight == 0u ||
			 perceptualGate.counterSampleCapacity < 2u ) {
			return false;
		}
		return true;
	}

	[[nodiscard]] PerceptualDiffUniforms
	toPerceptualUniforms( uint32_t width, uint32_t height,
						  uint32_t modeFlags = kPerceptualFlagInputSrgb ) const noexcept {
		PerceptualDiffUniforms u{};
		u.width = width;
		u.height = height;
		u.pixelsPerDegree = perceptualGate.pixelsPerDegree;
		u.flipTolerance = perceptualGate.maxMeanFlip;
		u.ssimFloor = perceptualGate.minSsim;
		u.deltaE2000Tolerance = perceptualGate.maxMeanDeltaE2000;
		u.hdrExposure = perceptualGate.hdrExposure;
		u.flags = modeFlags | ( enablePerceptualGate ? kPerceptualFlagEnabled : kPerceptualFlagNone );
		u.ssimK1 = perceptualGate.ssimK1;
		u.ssimK2 = perceptualGate.ssimK2;
		u.flipQc = perceptualGate.flipQc;
		u.flipQf = perceptualGate.flipQf;
		u.flipColorWeight = perceptualGate.flipColorWeight;
		u.flipFeatureWeight = perceptualGate.flipFeatureWeight;
		u.tileSize = perceptualGate.ssimTileSize;
		u.reserved = 0u;
		return u;
	}

	[[nodiscard]] static engine::core::ConfigResult<AsyncRenderGraphTbdrAndProfilingConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		AsyncRenderGraphTbdrAndProfilingConfig cfg{};
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );

		cfg.enableAsyncComputeScheduling = r.requireBool( "enable_async_compute_scheduling" );
		cfg.enableTbdrSubpassFusion = r.requireBool( "enable_tbdr_subpass_fusion" );
		cfg.enableGpuProfiling = r.requireBool( "enable_gpu_profiling" );
		cfg.enableDrsGovernor = r.requireBool( "enable_drs_governor" );
		cfg.enablePerceptualGate = r.requireBool( "enable_perceptual_gate" );
		cfg.enableRooflineGate = r.requireBool( "enable_roofline_gate" );

		r.requireObject( "async_scheduler", [&]( engine::core::ConfigReader& s ) {
			cfg.asyncScheduler.maxPasses = s.requireUintAtLeast( "max_passes", 1u, 65536u );
			cfg.asyncScheduler.maxResources = s.requireUintAtLeast( "max_resources", 1u, 131072u );
			cfg.asyncScheduler.maxSyncEvents = s.requireUintAtLeast( "max_sync_events", 1u, 4096u );
			cfg.asyncScheduler.minAsyncOverlapBenefitUs =
				s.requireFloatAtLeast( "min_async_overlap_benefit_us", 0.0f, 1000000.0f );
			cfg.asyncScheduler.preferAsyncComputeWhenIndependent =
				s.requireBool( "prefer_async_compute_when_independent" );
			cfg.asyncScheduler.pruneTransitiveBarriers = s.requireBool( "prune_transitive_barriers" );
		} );

		r.requireObject( "tbdr_fusion", [&]( engine::core::ConfigReader& t ) {
			cfg.tbdrFusion.maxSubpassFusionChain = t.requireUintAtLeast( "max_subpass_fusion_chain", 1u, 1024u );
			cfg.tbdrFusion.maxColorAttachmentsPerGroup =
				t.requireUintAtLeast( "max_color_attachments_per_group", 1u, 32u );
			cfg.tbdrFusion.tileWidthPx = t.requirePowerOfTwoUint( "tile_width_px", 8u, 128u );
			cfg.tbdrFusion.tileHeightPx = t.requirePowerOfTwoUint( "tile_height_px", 8u, 128u );
			cfg.tbdrFusion.tileImageblockBudgetBytes =
				t.requireUintAtLeast( "tile_imageblock_budget_bytes", 1024u, 262144u );
			cfg.tbdrFusion.dramTrafficMultiplierRw = t.requireFloat( "dram_traffic_multiplier_rw", 1.0f, 8.0f );
		} );

		r.requireObject( "drs", [&]( engine::core::ConfigReader& d ) {
			cfg.drs.targetBudgetMs = d.requireFloat( "target_budget_ms", 1.0f, 250.0f );
			cfg.drs.minScale = d.requireFloat( "min_scale", 0.10f, 1.0f );
			cfg.drs.maxScale = d.requireFloat( "max_scale", 0.10f, 2.0f );
			if ( d.ok() && cfg.drs.minScale > cfg.drs.maxScale ) {
				d.fail( engine::core::ConfigErrorCode::RangeViolation, "max_scale",
						"max_scale must be >= min_scale" );
			}
			cfg.drs.scaleStepQuantization = d.requireFloat( "scale_step_quantization", 0.001f, 0.5f );
			cfg.drs.emaAlphaUp = d.requireFloat( "ema_alpha_up", 0.01f, 1.0f );
			cfg.drs.emaAlphaDown = d.requireFloat( "ema_alpha_down", 0.01f, 1.0f );
			cfg.drs.pidKp = d.requireFloat( "pid_kp", 0.0f, 10.0f );
			cfg.drs.pidKi = d.requireFloat( "pid_ki", 0.0f, 10.0f );
			cfg.drs.pidKd = d.requireFloat( "pid_kd", 0.0f, 10.0f );
			cfg.drs.integralClampMs = d.requireFloat( "integral_clamp_ms", 0.0f, 100.0f );
			cfg.drs.downscaleThresholdRatio = d.requireFloat( "downscale_threshold_ratio", 0.50f, 1.50f );
			cfg.drs.upscaleThresholdRatio = d.requireFloat( "upscale_threshold_ratio", 0.10f, 1.00f );
			if ( d.ok() && cfg.drs.upscaleThresholdRatio >= cfg.drs.downscaleThresholdRatio ) {
				d.fail( engine::core::ConfigErrorCode::RangeViolation, "upscale_threshold_ratio",
						"upscale_threshold_ratio must be strictly less than downscale_threshold_ratio" );
			}
			cfg.drs.spikeBypassRatio = d.requireFloat( "spike_bypass_ratio", 1.00f, 5.00f );
			cfg.drs.downHysteresisFrames = d.requireUint( "down_hysteresis_frames", 1u, 120u );
			cfg.drs.upHysteresisFrames = d.requireUint( "up_hysteresis_frames", 1u, 600u );
			cfg.drs.maxDownstepPerFrame = d.requireFloat( "max_downstep_per_frame", 0.005f, 0.50f );
			cfg.drs.maxUpstepPerFrame = d.requireFloat( "max_upstep_per_frame", 0.005f, 0.50f );
		} );

		r.requireObject( "roofline", [&]( engine::core::ConfigReader& rf ) {
			cfg.roofline.peakMemoryBandwidthGBs =
				rf.requireFloatAtLeast( "peak_memory_bandwidth_gbs", 1.0f, 100000.0f );
			cfg.roofline.peakFp32Tflops = rf.requireFloatAtLeast( "peak_fp32_tflops", 0.1f, 10000.0f );
			cfg.roofline.minAchievedBandwidthEfficiency =
				rf.requireFloat( "min_achieved_bandwidth_efficiency", 0.0f, 1.0f );
			cfg.roofline.minSimdOccupancy = rf.requireFloat( "min_simd_occupancy", 0.0f, 1.0f );
			cfg.roofline.minAluUtilization = rf.requireFloat( "min_alu_utilization", 0.0f, 1.0f );
			cfg.roofline.maxAllowedPassDurationUs =
				rf.requireFloatAtLeast( "max_allowed_pass_duration_us", 1.0f, 10000000.0f );
		} );

		r.requireObject( "perceptual_gate", [&]( engine::core::ConfigReader& pg ) {
			cfg.perceptualGate.pixelsPerDegree = pg.requireFloat( "pixels_per_degree", 5.0f, 400.0f );
			cfg.perceptualGate.maxMeanFlip = pg.requireFloat( "max_mean_flip", 0.0f, 1.0f );
			cfg.perceptualGate.maxP95Flip = pg.requireFloat( "max_p95_flip", 0.0f, 1.0f );
			cfg.perceptualGate.minSsim = pg.requireFloat( "min_ssim", 0.0f, 1.0f );
			cfg.perceptualGate.maxMeanDeltaE2000 = pg.requireFloat( "max_mean_delta_e2000", 0.0f, 100.0f );
			cfg.perceptualGate.hdrExposure = pg.requireFloat( "hdr_exposure", 0.001f, 1000.0f );
			cfg.perceptualGate.ssimK1 = pg.requireFloat( "ssim_k1", 0.0001f, 0.5f );
			cfg.perceptualGate.ssimK2 = pg.requireFloat( "ssim_k2", 0.0001f, 0.5f );
			cfg.perceptualGate.flipQc = pg.requireFloat( "flip_qc", 0.1f, 4.0f );
			cfg.perceptualGate.flipQf = pg.requireFloat( "flip_qf", 0.1f, 4.0f );
			cfg.perceptualGate.flipColorWeight = pg.requireFloat( "flip_color_weight", 0.0f, 2.0f );
			cfg.perceptualGate.flipFeatureWeight = pg.requireFloat( "flip_feature_weight", 0.0f, 2.0f );
			cfg.perceptualGate.ssimTileSize = pg.requireUint( "ssim_tile_size", 2u, 32u );
			cfg.perceptualGate.gpuThreadgroupWidth = pg.requireUint( "gpu_threadgroup_width", 1u, 32u );
			cfg.perceptualGate.gpuThreadgroupHeight = pg.requireUint( "gpu_threadgroup_height", 1u, 32u );
			cfg.perceptualGate.counterSampleCapacity =
				pg.requireUintAtLeast( "counter_sample_capacity", 2u, 16384u );
		} );

		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<AsyncRenderGraphTbdrAndProfilingConfig>( std::move( st ).error() );
		}
		return engine::core::configOk<AsyncRenderGraphTbdrAndProfilingConfig>( cfg );
	}

	[[nodiscard]] static engine::core::ConfigResult<const AsyncRenderGraphTbdrAndProfilingConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<AsyncRenderGraphTbdrAndProfilingConfig>(
			"Render/Graph/AsyncRenderGraphTbdrAndProfiling" );
	}
};

// ============================================================================
// 2. Dual-Queue Async Compute Schedule Compiler (Minimal Transitive MTLEvent)
// ============================================================================

enum class AsyncScheduleError : uint8_t {
	InvalidConfig = 0,
	PassCapacityExceeded,
	ResourceCapacityExceeded,
	SyncEventCapacityExceeded,
	InvalidHandle,
	InvalidDescriptor,
	ReadBeforeWrite,
	CyclicDependency,
};

[[nodiscard]] constexpr std::string_view asyncScheduleErrorName( AsyncScheduleError err ) noexcept {
	switch ( err ) {
		case AsyncScheduleError::InvalidConfig:
			return "InvalidConfig";
		case AsyncScheduleError::PassCapacityExceeded:
			return "PassCapacityExceeded";
		case AsyncScheduleError::ResourceCapacityExceeded:
			return "ResourceCapacityExceeded";
		case AsyncScheduleError::SyncEventCapacityExceeded:
			return "SyncEventCapacityExceeded";
		case AsyncScheduleError::InvalidHandle:
			return "InvalidHandle";
		case AsyncScheduleError::InvalidDescriptor:
			return "InvalidDescriptor";
		case AsyncScheduleError::ReadBeforeWrite:
			return "ReadBeforeWrite";
		case AsyncScheduleError::CyclicDependency:
			return "CyclicDependency";
	}
	return "Unknown";
}

struct AsyncResourceDesc {
	std::array<char, 64> name{};
	TextureDesc desc{};
	bool isImported = false;
	bool isExported = false;
	bool sampledOutsideLocalPixel = false;

	static AsyncResourceDesc make( std::string_view label, const TextureDesc& texDesc, bool imported = false,
								   bool exported = false, bool crossPixel = false ) noexcept {
		AsyncResourceDesc r{};
		RenderGraph::copyName( r.name, label );
		r.desc = texDesc;
		r.isImported = imported;
		r.isExported = exported;
		r.sampledOutsideLocalPixel = crossPixel;
		return r;
	}
};

struct AsyncPassDesc {
	std::array<char, 64> name{};
	PassQueueKind preferredQueue = kQueueGraphics;
	bool asyncComputeEligible = false;
	bool isDepthPass = false;
	bool hasSideEffects = false;
	float estimatedDurationUs = 100.0f;
	SmallList<uint32_t, 16> reads{};
	SmallList<uint32_t, 8> writes{};
	SmallList<uint32_t, 8> readWrites{};
	SmallList<uint32_t, 8> explicitDeps{};
	SmallList<uint32_t, 16> crossPixelReads{};

	static AsyncPassDesc make( std::string_view label, PassQueueKind queue, float durationUs,
							   bool asyncEligible = false ) noexcept {
		AsyncPassDesc p{};
		RenderGraph::copyName( p.name, label );
		p.preferredQueue = queue;
		p.asyncComputeEligible = asyncEligible || ( queue == kQueueAsyncCompute );
		p.estimatedDurationUs = durationUs;
		return p;
	}

	AsyncPassDesc& addRead( uint32_t resId, bool crossPixel = false ) {
		reads.pushUnique( resId );
		if ( crossPixel ) {
			crossPixelReads.pushUnique( resId );
		}
		return *this;
	}

	AsyncPassDesc& addWrite( uint32_t resId ) {
		writes.pushUnique( resId );
		return *this;
	}

	AsyncPassDesc& addReadWrite( uint32_t resId ) {
		readWrites.pushUnique( resId );
		return *this;
	}

	AsyncPassDesc& addExplicitDep( uint32_t passId ) {
		explicitDeps.pushUnique( passId );
		return *this;
	}
};

struct ScheduledPassInfo {
	uint32_t passId = 0u;
	uint32_t topoRank = 0u;
	uint32_t queueOrderIndex = 0u;
	PassQueueKind assignedQueue = kQueueGraphics;
	float earliestStartUs = 0.0f;
	float earliestFinishUs = 0.0f;
	float latestStartUs = 0.0f;
	float latestFinishUs = 0.0f;
	float slackUs = 0.0f;
	float scheduledStartUs = 0.0f;
	float scheduledEndUs = 0.0f;
	float durationUs = 0.0f;
	uint32_t signalEventId = UINT32_MAX;
	uint32_t signalValue = 0u;
	uint32_t firstWaitIndex = 0u;
	uint32_t waitCount = 0u;
	bool isOnCriticalPath = false;
};

struct AsyncScheduleReport {
	uint32_t passCount = 0u;
	uint32_t graphicsPassCount = 0u;
	uint32_t asyncComputePassCount = 0u;
	uint32_t blitPassCount = 0u;
	uint32_t rawCrossQueueEdgeCount = 0u;
	uint32_t emittedSyncPointCount = 0u;
	uint32_t prunedRedundantBarriers = 0u;
	uint32_t eventsUsedCount = 0u;
	float singleQueueTotalUs = 0.0f;
	float criticalPathUs = 0.0f;
	float dualQueueMakespanUs = 0.0f;
	float overlapSavedUs = 0.0f;
	float theoreticalSpeedup = 1.0f;
};

class AsyncComputeScheduleCompiler {
public:
	AsyncComputeScheduleCompiler() { reserveForConfig( cfg_ ); }

	explicit AsyncComputeScheduleCompiler( const AsyncRenderGraphTbdrAndProfilingConfig& cfg ) : cfg_( cfg ) {
		reserveForConfig( cfg_ );
	}

	void setConfig( const AsyncRenderGraphTbdrAndProfilingConfig& cfg ) {
		cfg_ = cfg;
		reserveForConfig( cfg_ );
	}

	[[nodiscard]] const AsyncRenderGraphTbdrAndProfilingConfig& config() const noexcept { return cfg_; }

	void reserveForConfig( const AsyncRenderGraphTbdrAndProfilingConfig& cfg ) {
		const size_t maxP = std::max<size_t>( cfg.asyncScheduler.maxPasses, 16u );
		const size_t maxR = std::max<size_t>( cfg.asyncScheduler.maxResources, 16u );
		const size_t edgeCap = maxP * 8u;
		const size_t wordsPerRow = ( maxP + 63u ) / 64u;

		adjHead_.reserve( maxP );
		adjTo_.reserve( edgeCap );
		adjNext_.reserve( edgeCap );
		revHead_.reserve( maxP );
		revFrom_.reserve( edgeCap );
		revNext_.reserve( edgeCap );
		inDeg_.reserve( maxP );
		kahnQueue_.reserve( maxP );
		topoOrder_.reserve( maxP );
		execOrder_.reserve( maxP );
		writerHead_.reserve( maxR );
		writerPass_.reserve( maxP * 4u );
		writerNext_.reserve( maxP * 4u );
		readerHead_.reserve( maxR );
		readerPass_.reserve( maxP * 4u );
		readerNext_.reserve( maxP * 4u );
		writerTmp_.reserve( maxP );
		reachBits_.reserve( maxP * wordsPerRow );
		earliestStart_.reserve( maxP );
		earliestFinish_.reserve( maxP );
		latestStart_.reserve( maxP );
		latestFinish_.reserve( maxP );
		assignedQueue_.reserve( maxP );
		schedStart_.reserve( maxP );
		schedEnd_.reserve( maxP );
		queuePos_.reserve( maxP );
		topoRankOfPass_.reserve( maxP );
		execPosOfPass_.reserve( maxP );
		passClocks_.reserve( maxP );
		needsSignal_.reserve( maxP );
		passSignalVal_.reserve( maxP );
		pendingBarriers_.reserve( maxP * 4u );
		predScratch_.reserve( maxP );
		minPredScratch_.reserve( maxP );
		scheduledPasses_.reserve( maxP );
		syncPoints_.reserve( maxP * 4u );
		passToScheduledIdx_.reserve( maxP );
	}

	[[nodiscard]] engine::fx::Result<AsyncScheduleReport, AsyncScheduleError>
	compile( std::span<const AsyncResourceDesc> resources, std::span<const AsyncPassDesc> passes ) {
		scheduledPasses_.clear();
		syncPoints_.clear();
		lastReport_ = AsyncScheduleReport{};

		if ( !cfg_.isValid() ) {
			return engine::fx::Result<AsyncScheduleReport, AsyncScheduleError>::failure(
				AsyncScheduleError::InvalidConfig );
		}
		if ( passes.size() > cfg_.asyncScheduler.maxPasses ) {
			return engine::fx::Result<AsyncScheduleReport, AsyncScheduleError>::failure(
				AsyncScheduleError::PassCapacityExceeded );
		}
		if ( resources.size() > cfg_.asyncScheduler.maxResources ) {
			return engine::fx::Result<AsyncScheduleReport, AsyncScheduleError>::failure(
				AsyncScheduleError::ResourceCapacityExceeded );
		}

		const uint32_t numPasses = static_cast<uint32_t>( passes.size() );
		const uint32_t numRes = static_cast<uint32_t>( resources.size() );
		lastReport_.passCount = numPasses;
		if ( numPasses == 0u ) {
			return engine::fx::Result<AsyncScheduleReport, AsyncScheduleError>::success( lastReport_ );
		}

		// 1. Validate descriptors, handles, and non-negative finite durations.
		for ( uint32_t r = 0u; r < numRes; ++r ) {
			if ( !resources[r].isImported &&
				 ( resources[r].desc.width == 0u || resources[r].desc.height == 0u ||
				   resources[r].desc.depth == 0u ) ) {
				return engine::fx::Result<AsyncScheduleReport, AsyncScheduleError>::failure(
					AsyncScheduleError::InvalidDescriptor );
			}
		}
		for ( uint32_t p = 0u; p < numPasses; ++p ) {
			const auto& pass = passes[p];
			if ( !std::isfinite( pass.estimatedDurationUs ) || pass.estimatedDurationUs < 0.0f ) {
				return engine::fx::Result<AsyncScheduleReport, AsyncScheduleError>::failure(
					AsyncScheduleError::InvalidDescriptor );
			}
			for ( uint32_t r : pass.reads ) {
				if ( r >= numRes ) {
					return engine::fx::Result<AsyncScheduleReport, AsyncScheduleError>::failure(
						AsyncScheduleError::InvalidHandle );
				}
			}
			for ( uint32_t r : pass.writes ) {
				if ( r >= numRes ) {
					return engine::fx::Result<AsyncScheduleReport, AsyncScheduleError>::failure(
						AsyncScheduleError::InvalidHandle );
				}
			}
			for ( uint32_t r : pass.readWrites ) {
				if ( r >= numRes ) {
					return engine::fx::Result<AsyncScheduleReport, AsyncScheduleError>::failure(
						AsyncScheduleError::InvalidHandle );
				}
			}
			for ( uint32_t dep : pass.explicitDeps ) {
				if ( dep >= numPasses ) {
					return engine::fx::Result<AsyncScheduleReport, AsyncScheduleError>::failure(
						AsyncScheduleError::InvalidHandle );
				}
				if ( dep == p ) {
					return engine::fx::Result<AsyncScheduleReport, AsyncScheduleError>::failure(
						AsyncScheduleError::CyclicDependency );
				}
			}
		}

		// 2. Build flat writer/reader lists per resource & detect ReadBeforeWrite hazards.
		// NOTE: DAG construction, topological ordering, and cycle rejection ALWAYS run even
		// when async compute scheduling is disabled; disabled mode simply keeps every pass
		// serialized on kQueueGraphics with zero cross-queue barriers.
		writerHead_.assign( numRes, UINT32_MAX );
		writerPass_.clear();
		writerNext_.clear();
		readerHead_.assign( numRes, UINT32_MAX );
		readerPass_.clear();
		readerNext_.clear();

		auto appendWriter = [&]( uint32_t r, uint32_t p ) {
			const uint32_t node = static_cast<uint32_t>( writerPass_.size() );
			writerPass_.push_back( p );
			writerNext_.push_back( writerHead_[r] );
			writerHead_[r] = node;
		};
		auto appendReader = [&]( uint32_t r, uint32_t p ) {
			const uint32_t node = static_cast<uint32_t>( readerPass_.size() );
			readerPass_.push_back( p );
			readerNext_.push_back( readerHead_[r] );
			readerHead_[r] = node;
		};

		for ( uint32_t p = 0u; p < numPasses; ++p ) {
			const auto& pass = passes[p];
			for ( uint32_t r : pass.writes ) {
				appendWriter( r, p );
			}
			for ( uint32_t r : pass.readWrites ) {
				if ( !resources[r].isImported && writerHead_[r] == UINT32_MAX ) {
					return engine::fx::Result<AsyncScheduleReport, AsyncScheduleError>::failure(
						AsyncScheduleError::ReadBeforeWrite );
				}
				appendWriter( r, p );
			}
			for ( uint32_t r : pass.reads ) {
				appendReader( r, p );
			}
		}

		for ( uint32_t r = 0u; r < numRes; ++r ) {
			if ( !resources[r].isImported && readerHead_[r] != UINT32_MAX && writerHead_[r] == UINT32_MAX ) {
				return engine::fx::Result<AsyncScheduleReport, AsyncScheduleError>::failure(
					AsyncScheduleError::ReadBeforeWrite );
			}
		}

		// 4. Construct directed dependency DAG (flat adjacency lists, zero nested allocs).
		adjHead_.assign( numPasses, UINT32_MAX );
		adjTo_.clear();
		adjNext_.clear();
		revHead_.assign( numPasses, UINT32_MAX );
		revFrom_.clear();
		revNext_.clear();
		inDeg_.assign( numPasses, 0u );

		auto addEdge = [&]( uint32_t u, uint32_t v ) {
			if ( u == v ) {
				return;
			}
			for ( uint32_t e = adjHead_[u]; e != UINT32_MAX; e = adjNext_[e] ) {
				if ( adjTo_[e] == v ) {
					return;
				}
			}
			const uint32_t fwdIdx = static_cast<uint32_t>( adjTo_.size() );
			adjTo_.push_back( v );
			adjNext_.push_back( adjHead_[u] );
			adjHead_[u] = fwdIdx;

			const uint32_t revIdx = static_cast<uint32_t>( revFrom_.size() );
			revFrom_.push_back( u );
			revNext_.push_back( revHead_[v] );
			revHead_[v] = revIdx;

			++inDeg_[v];
		};

		for ( uint32_t p = 0u; p < numPasses; ++p ) {
			for ( uint32_t dep : passes[p].explicitDeps ) {
				addEdge( dep, p );
			}
		}

		for ( uint32_t r = 0u; r < numRes; ++r ) {
			writerTmp_.clear();
			for ( uint32_t w = writerHead_[r]; w != UINT32_MAX; w = writerNext_[w] ) {
				writerTmp_.push_back( writerPass_[w] );
			}
			std::reverse( writerTmp_.begin(), writerTmp_.end() );
			const bool imported = resources[r].isImported;

			// Sequential WAW/RAW chain across writers in declaration order.
			for ( size_t i = 1u; i < writerTmp_.size(); ++i ) {
				addEdge( writerTmp_[i - 1u], writerTmp_[i] );
			}

			for ( uint32_t rn = readerHead_[r]; rn != UINT32_MAX; rn = readerNext_[rn] ) {
				const uint32_t reader = readerPass_[rn];
				if ( writerTmp_.empty() ) {
					continue;
				}
				bool hasPriorWriter = false;
				uint32_t prod = 0u;
				for ( uint32_t w : writerTmp_ ) {
					if ( w < reader ) {
						prod = w;
						hasPriorWriter = true;
					}
				}
				if ( hasPriorWriter ) {
					addEdge( prod, reader );
				} else if ( !imported ) {
					if ( writerTmp_.size() == 1u ) {
						if ( writerTmp_[0] != reader ) {
							addEdge( writerTmp_[0], reader );
						}
					} else {
						return engine::fx::Result<AsyncScheduleReport, AsyncScheduleError>::failure(
							AsyncScheduleError::ReadBeforeWrite );
					}
				}
				for ( uint32_t w : writerTmp_ ) {
					if ( w > reader ) {
						if ( imported || hasPriorWriter ) {
							addEdge( reader, w );
						}
						break;
					}
				}
			}
		}

		// 5. Kahn's topological sort + loud cycle rejection.
		kahnQueue_.clear();
		for ( uint32_t p = 0u; p < numPasses; ++p ) {
			if ( inDeg_[p] == 0u ) {
				kahnQueue_.push_back( p );
			}
		}
		topoOrder_.clear();
		size_t qHead = 0u;
		while ( qHead < kahnQueue_.size() ) {
			const uint32_t u = kahnQueue_[qHead++];
			topoOrder_.push_back( u );
			for ( uint32_t e = adjHead_[u]; e != UINT32_MAX; e = adjNext_[e] ) {
				const uint32_t v = adjTo_[e];
				if ( --inDeg_[v] == 0u ) {
					kahnQueue_.push_back( v );
				}
			}
		}
		if ( topoOrder_.size() != numPasses ) {
			return engine::fx::Result<AsyncScheduleReport, AsyncScheduleError>::failure(
				AsyncScheduleError::CyclicDependency );
		}

		topoRankOfPass_.assign( numPasses, 0u );
		for ( uint32_t rank = 0u; rank < numPasses; ++rank ) {
			topoRankOfPass_[topoOrder_[rank]] = rank;
		}

		// 6. Critical-path analysis (ASAP / ALAP / slack).
		earliestStart_.assign( numPasses, 0.0f );
		earliestFinish_.assign( numPasses, 0.0f );
		float criticalPathUs = 0.0f;
		float singleQueueTotalUs = 0.0f;

		for ( uint32_t u : topoOrder_ ) {
			const float dur = passes[u].estimatedDurationUs;
			singleQueueTotalUs += dur;
			earliestFinish_[u] = earliestStart_[u] + dur;
			if ( earliestFinish_[u] > criticalPathUs ) {
				criticalPathUs = earliestFinish_[u];
			}
			for ( uint32_t e = adjHead_[u]; e != UINT32_MAX; e = adjNext_[e] ) {
				const uint32_t v = adjTo_[e];
				if ( earliestFinish_[u] > earliestStart_[v] ) {
					earliestStart_[v] = earliestFinish_[u];
				}
			}
		}

		latestFinish_.assign( numPasses, criticalPathUs );
		latestStart_.assign( numPasses, 0.0f );
		for ( size_t idx = numPasses; idx-- > 0u; ) {
			const uint32_t u = topoOrder_[idx];
			float lf = criticalPathUs;
			for ( uint32_t e = adjHead_[u]; e != UINT32_MAX; e = adjNext_[e] ) {
				const uint32_t v = adjTo_[e];
				if ( latestStart_[v] < lf ) {
					lf = latestStart_[v];
				}
			}
			latestFinish_[u] = lf;
			latestStart_[u] = lf - passes[u].estimatedDurationUs;
		}

		// 7. Exact transitive reachability bitset (reverse topo DP: reach[u] |= reach[v] | {v}).
		const size_t wordsPerRow = ( static_cast<size_t>( numPasses ) + 63u ) / 64u;
		reachBits_.assign( static_cast<size_t>( numPasses ) * wordsPerRow, 0ull );
		auto setReach = [&]( uint32_t u, uint32_t v ) noexcept {
			reachBits_[static_cast<size_t>( u ) * wordsPerRow + ( v >> 6u )] |= ( 1ull << ( v & 63u ) );
		};
		auto hasReach = [&]( uint32_t u, uint32_t v ) noexcept -> bool {
			return ( reachBits_[static_cast<size_t>( u ) * wordsPerRow + ( v >> 6u )] &
					 ( 1ull << ( v & 63u ) ) ) != 0ull;
		};
		for ( size_t idx = numPasses; idx-- > 0u; ) {
			const uint32_t u = topoOrder_[idx];
			const size_t uBase = static_cast<size_t>( u ) * wordsPerRow;
			for ( uint32_t e = adjHead_[u]; e != UINT32_MAX; e = adjNext_[e] ) {
				const uint32_t v = adjTo_[e];
				setReach( u, v );
				const size_t vBase = static_cast<size_t>( v ) * wordsPerRow;
				for ( size_t w = 0u; w < wordsPerRow; ++w ) {
					reachBits_[uBase + w] |= reachBits_[vBase + w];
				}
			}
		}

		// 8. Assign passes to Graphics / Async Compute / Blit queues.
		// When async compute scheduling is disabled, all passes remain serialized on kQueueGraphics
		// in valid topological order with zero cross-queue sync events.
		assignedQueue_.assign( numPasses, kQueueGraphics );
		if ( cfg_.enableAsyncComputeScheduling ) {
			for ( uint32_t p = 0u; p < numPasses; ++p ) {
				const auto& pass = passes[p];
				if ( pass.preferredQueue == kQueueBlitIo ) {
					assignedQueue_[p] = kQueueBlitIo;
					continue;
				}
				if ( pass.preferredQueue == kQueueAsyncCompute ) {
					assignedQueue_[p] = kQueueAsyncCompute;
					continue;
				}
				if ( pass.asyncComputeEligible && cfg_.asyncScheduler.preferAsyncComputeWhenIndependent &&
					 pass.estimatedDurationUs >= cfg_.asyncScheduler.minAsyncOverlapBenefitUs ) {
					bool hasIndependentGraphics = false;
					for ( uint32_t other = 0u; other < numPasses; ++other ) {
						if ( other == p ) {
							continue;
						}
						if ( passes[other].preferredQueue == kQueueGraphics && !passes[other].asyncComputeEligible &&
							 !hasReach( p, other ) && !hasReach( other, p ) ) {
							hasIndependentGraphics = true;
							break;
						}
					}
					if ( hasIndependentGraphics ) {
						assignedQueue_[p] = kQueueAsyncCompute;
					}
				}
			}
		}

		// 9. Critical-path list scheduling across all 3 queues (guarantees zero data hazards!).
		inDeg_.assign( numPasses, 0u );
		for ( uint32_t u = 0u; u < numPasses; ++u ) {
			for ( uint32_t e = adjHead_[u]; e != UINT32_MAX; e = adjNext_[e] ) {
				++inDeg_[adjTo_[e]];
			}
		}
		kahnQueue_.clear();
		for ( uint32_t p = 0u; p < numPasses; ++p ) {
			if ( inDeg_[p] == 0u ) {
				kahnQueue_.push_back( p );
			}
		}
		execOrder_.clear();
		std::array<float, kQueueKindCount> queueAvailUs{ 0.0f, 0.0f, 0.0f };
		std::array<uint32_t, kQueueKindCount> queueSeqCount{ 0u, 0u, 0u };
		schedStart_.assign( numPasses, 0.0f );
		schedEnd_.assign( numPasses, 0.0f );
		queuePos_.assign( numPasses, 0u );

		auto readyDepTime = [&]( uint32_t p ) noexcept -> float {
			float t = 0.0f;
			for ( uint32_t e = revHead_[p]; e != UINT32_MAX; e = revNext_[e] ) {
				const uint32_t u = revFrom_[e];
				if ( schedEnd_[u] > t ) {
					t = schedEnd_[u];
				}
			}
			return t;
		};

		while ( !kahnQueue_.empty() ) {
			size_t bestIdx = 0u;
			float bestStart = std::numeric_limits<float>::infinity();
			float bestPriority = -1.0f;
			for ( size_t i = 0u; i < kahnQueue_.size(); ++i ) {
				const uint32_t cand = kahnQueue_[i];
				const uint32_t q = static_cast<uint32_t>( assignedQueue_[cand] );
				const float startT = std::max( queueAvailUs[q], readyDepTime( cand ) );
				const float remCrit = criticalPathUs - latestStart_[cand];
				const bool better = ( startT < bestStart - 1e-4f ) ||
									( std::fabs( startT - bestStart ) <= 1e-4f && remCrit > bestPriority );
				if ( better ) {
					bestStart = startT;
					bestPriority = remCrit;
					bestIdx = i;
				}
			}

			const uint32_t p = kahnQueue_[bestIdx];
			kahnQueue_[bestIdx] = kahnQueue_.back();
			kahnQueue_.pop_back();

			const uint32_t q = static_cast<uint32_t>( assignedQueue_[p] );
			const float st = std::max( queueAvailUs[q], readyDepTime( p ) );
			const float en = st + passes[p].estimatedDurationUs;
			schedStart_[p] = st;
			schedEnd_[p] = en;
			queueAvailUs[q] = en;
			queuePos_[p] = ++queueSeqCount[q]; // 1-based monotonic order on queue q
			execOrder_.push_back( p );

			for ( uint32_t e = adjHead_[p]; e != UINT32_MAX; e = adjNext_[e] ) {
				const uint32_t v = adjTo_[e];
				if ( --inDeg_[v] == 0u ) {
					kahnQueue_.push_back( v );
				}
			}
		}

		execPosOfPass_.assign( numPasses, 0u );
		for ( uint32_t idx = 0u; idx < numPasses; ++idx ) {
			execPosOfPass_[execOrder_[idx]] = idx;
		}

		// 10. Synthesize minimal transitive-reduced MTLEvent cross-queue synchronization barriers.
		passClocks_.assign( numPasses, std::array<uint32_t, kQueueKindCount>{ 0u, 0u, 0u } );
		std::array<std::array<uint32_t, kQueueKindCount>, kQueueKindCount> queueClock{};
		needsSignal_.assign( numPasses, 0u );
		pendingBarriers_.clear();

		uint32_t rawCrossQueueEdges = 0u;
		const bool prune = cfg_.asyncScheduler.pruneTransitiveBarriers;

		for ( uint32_t p : execOrder_ ) {
			const uint32_t qP = static_cast<uint32_t>( assignedQueue_[p] );
			std::array<uint32_t, kQueueKindCount> curClock = queueClock[qP];

			predScratch_.clear();
			for ( uint32_t e = revHead_[p]; e != UINT32_MAX; e = revNext_[e] ) {
				const uint32_t u = revFrom_[e];
				predScratch_.push_back( u );
				if ( static_cast<uint32_t>( assignedQueue_[u] ) != qP ) {
					++rawCrossQueueEdges;
				}
			}

			// Step 10a: DAG transitive reduction among p's incoming predecessors.
			minPredScratch_.clear();
			for ( uint32_t u : predScratch_ ) {
				if ( static_cast<uint32_t>( assignedQueue_[u] ) == qP ) {
					continue;
				}
				bool dominatedInDag = false;
				if ( prune ) {
					for ( uint32_t w : predScratch_ ) {
						if ( w != u && hasReach( u, w ) ) {
							dominatedInDag = true;
							break;
						}
					}
				}
				if ( !dominatedInDag ) {
					minPredScratch_.push_back( u );
				}
			}

			if ( prune ) {
				// Step 10b: Collapse multiple waits targeting the same producer queue to the latest producer.
				std::array<uint32_t, kQueueKindCount> latestProdForQueue{ UINT32_MAX, UINT32_MAX, UINT32_MAX };
				for ( uint32_t u : minPredScratch_ ) {
					const uint32_t qU = static_cast<uint32_t>( assignedQueue_[u] );
					if ( latestProdForQueue[qU] == UINT32_MAX || queuePos_[u] > queuePos_[latestProdForQueue[qU]] ) {
						latestProdForQueue[qU] = u;
					}
				}
				// Sort candidate cross-queue waits by descending execOrder so later producers transitively
				// subsume earlier cross-queue dependencies before we check curClock.
				minPredScratch_.clear();
				for ( uint32_t qU = 0u; qU < kQueueKindCount; ++qU ) {
					if ( qU != qP && latestProdForQueue[qU] != UINT32_MAX ) {
						minPredScratch_.push_back( latestProdForQueue[qU] );
					}
				}
				std::sort( minPredScratch_.begin(), minPredScratch_.end(),
						   [&]( uint32_t a, uint32_t b ) { return execPosOfPass_[a] > execPosOfPass_[b]; } );

				// Step 10c: Vector-clock FIFO & transitive-across-queues pruning!
				for ( uint32_t u : minPredScratch_ ) {
					const uint32_t qU = static_cast<uint32_t>( assignedQueue_[u] );
					if ( queuePos_[u] <= curClock[qU] ) {
						continue; // Already transitively guaranteed completed!
					}
					needsSignal_[u] = 1u;
					pendingBarriers_.push_back( PendingBarrier{ u, p, qU, qP } );
					for ( uint32_t k = 0u; k < kQueueKindCount; ++k ) {
						curClock[k] = std::max( curClock[k], passClocks_[u][k] );
					}
				}
			} else {
				for ( uint32_t u : minPredScratch_ ) {
					const uint32_t qU = static_cast<uint32_t>( assignedQueue_[u] );
					needsSignal_[u] = 1u;
					pendingBarriers_.push_back( PendingBarrier{ u, p, qU, qP } );
					for ( uint32_t k = 0u; k < kQueueKindCount; ++k ) {
						curClock[k] = std::max( curClock[k], passClocks_[u][k] );
					}
				}
			}

			// Include intra-queue predecessors' clocks as well (already satisfied by FIFO on qP).
			for ( uint32_t u : predScratch_ ) {
				if ( static_cast<uint32_t>( assignedQueue_[u] ) == qP ) {
					for ( uint32_t k = 0u; k < kQueueKindCount; ++k ) {
						curClock[k] = std::max( curClock[k], passClocks_[u][k] );
					}
				}
			}
			curClock[qP] = std::max( curClock[qP], queuePos_[p] );
			passClocks_[p] = curClock;
			queueClock[qP] = curClock;
		}

		// Step 10d: Assign monotonic per-producer-queue MTLEvent IDs and consecutive signal values.
		std::array<uint32_t, kQueueKindCount> eventIdForQueue{ UINT32_MAX, UINT32_MAX, UINT32_MAX };
		std::array<uint32_t, kQueueKindCount> nextEventVal{ 0u, 0u, 0u };
		uint32_t eventsUsed = 0u;
		passSignalVal_.assign( numPasses, 0u );

		for ( uint32_t p : execOrder_ ) {
			if ( needsSignal_[p] == 0u ) {
				continue;
			}
			const uint32_t qP = static_cast<uint32_t>( assignedQueue_[p] );
			if ( eventIdForQueue[qP] == UINT32_MAX ) {
				if ( eventsUsed >= cfg_.asyncScheduler.maxSyncEvents ) {
					return engine::fx::Result<AsyncScheduleReport, AsyncScheduleError>::failure(
						AsyncScheduleError::SyncEventCapacityExceeded );
				}
				eventIdForQueue[qP] = eventsUsed++;
			}
			passSignalVal_[p] = ++nextEventVal[qP];
		}

		// Emit AsyncSyncPoint list grouped by consumer pass execution order.
		scheduledPasses_.resize( numPasses );
		passToScheduledIdx_.assign( numPasses, 0u );
		for ( uint32_t idx = 0u; idx < numPasses; ++idx ) {
			const uint32_t p = execOrder_[idx];
			passToScheduledIdx_[p] = idx;
			const uint32_t qP = static_cast<uint32_t>( assignedQueue_[p] );
			const float slack = std::max( 0.0f, latestStart_[p] - earliestStart_[p] );

			ScheduledPassInfo info{};
			info.passId = p;
			info.topoRank = topoRankOfPass_[p];
			info.queueOrderIndex = queuePos_[p] - 1u;
			info.assignedQueue = assignedQueue_[p];
			info.earliestStartUs = earliestStart_[p];
			info.earliestFinishUs = earliestFinish_[p];
			info.latestStartUs = latestStart_[p];
			info.latestFinishUs = latestFinish_[p];
			info.slackUs = slack;
			info.scheduledStartUs = schedStart_[p];
			info.scheduledEndUs = schedEnd_[p];
			info.durationUs = passes[p].estimatedDurationUs;
			info.signalEventId = ( needsSignal_[p] != 0u ) ? eventIdForQueue[qP] : UINT32_MAX;
			info.signalValue = passSignalVal_[p];
			info.firstWaitIndex = static_cast<uint32_t>( syncPoints_.size() );
			info.waitCount = 0u;
			info.isOnCriticalPath = ( slack <= 1e-3f );

			for ( const PendingBarrier& b : pendingBarriers_ ) {
				if ( b.consumer != p ) {
					continue;
				}
				AsyncSyncPoint sp{};
				sp.eventId = eventIdForQueue[b.prodQueue];
				sp.signalValue = passSignalVal_[b.producer];
				sp.waitValue = passSignalVal_[b.producer];
				sp.producerPass = b.producer;
				sp.consumerPass = b.consumer;
				uint32_t fl = kSyncFlagCrossQueue | ( prune ? kSyncFlagTransitiveReduced : kSyncFlagNone );
				if ( b.prodQueue == kQueueGraphics && b.consQueue == kQueueAsyncCompute ) {
					fl |= kSyncFlagGraphicsToCompute;
				} else if ( b.prodQueue == kQueueAsyncCompute && b.consQueue == kQueueGraphics ) {
					fl |= kSyncFlagComputeToGraphics;
				} else if ( b.prodQueue == kQueueBlitIo || b.consQueue == kQueueBlitIo ) {
					fl |= kSyncFlagBlitBarrier;
				}
				sp.flags = fl;
				syncPoints_.push_back( sp );
				++info.waitCount;
			}
			scheduledPasses_[idx] = info;
		}

		// 11. Compute final schedule metrics.
		float makespanUs = 0.0f;
		uint32_t gfxCnt = 0u;
		uint32_t asyncCnt = 0u;
		uint32_t blitCnt = 0u;
		for ( uint32_t idx = 0u; idx < numPasses; ++idx ) {
			const auto& sp = scheduledPasses_[idx];
			if ( sp.scheduledEndUs > makespanUs ) {
				makespanUs = sp.scheduledEndUs;
			}
			if ( sp.assignedQueue == kQueueGraphics ) {
				++gfxCnt;
			} else if ( sp.assignedQueue == kQueueAsyncCompute ) {
				++asyncCnt;
			} else {
				++blitCnt;
			}
		}

		lastReport_.passCount = numPasses;
		lastReport_.graphicsPassCount = gfxCnt;
		lastReport_.asyncComputePassCount = asyncCnt;
		lastReport_.blitPassCount = blitCnt;
		lastReport_.rawCrossQueueEdgeCount = rawCrossQueueEdges;
		lastReport_.emittedSyncPointCount = static_cast<uint32_t>( syncPoints_.size() );
		lastReport_.prunedRedundantBarriers =
			( rawCrossQueueEdges >= lastReport_.emittedSyncPointCount )
				? ( rawCrossQueueEdges - lastReport_.emittedSyncPointCount )
				: 0u;
		lastReport_.eventsUsedCount = eventsUsed;
		lastReport_.singleQueueTotalUs = singleQueueTotalUs;
		lastReport_.criticalPathUs = criticalPathUs;
		lastReport_.dualQueueMakespanUs = makespanUs;
		lastReport_.overlapSavedUs = std::max( 0.0f, singleQueueTotalUs - makespanUs );
		lastReport_.theoreticalSpeedup = ( makespanUs > 1e-6f ) ? ( singleQueueTotalUs / makespanUs ) : 1.0f;

		return engine::fx::Result<AsyncScheduleReport, AsyncScheduleError>::success( lastReport_ );
	}

	[[nodiscard]] std::span<const ScheduledPassInfo> scheduledPasses() const noexcept { return scheduledPasses_; }
	[[nodiscard]] std::span<const AsyncSyncPoint> syncPoints() const noexcept { return syncPoints_; }
	[[nodiscard]] const AsyncScheduleReport& report() const noexcept { return lastReport_; }

	[[nodiscard]] const ScheduledPassInfo* findScheduledPass( uint32_t passId ) const noexcept {
		if ( passId >= passToScheduledIdx_.size() ) {
			return nullptr;
		}
		const uint32_t idx = passToScheduledIdx_[passId];
		return ( idx < scheduledPasses_.size() ) ? &scheduledPasses_[idx] : nullptr;
	}

private:
	struct PendingBarrier {
		uint32_t producer = 0u;
		uint32_t consumer = 0u;
		uint32_t prodQueue = 0u;
		uint32_t consQueue = 0u;
	};

	AsyncRenderGraphTbdrAndProfilingConfig cfg_{};
	AsyncScheduleReport lastReport_{};

	std::vector<uint32_t> adjHead_{};
	std::vector<uint32_t> adjTo_{};
	std::vector<uint32_t> adjNext_{};
	std::vector<uint32_t> revHead_{};
	std::vector<uint32_t> revFrom_{};
	std::vector<uint32_t> revNext_{};
	std::vector<uint32_t> inDeg_{};
	std::vector<uint32_t> kahnQueue_{};
	std::vector<uint32_t> topoOrder_{};
	std::vector<uint32_t> execOrder_{};
	std::vector<uint32_t> writerHead_{};
	std::vector<uint32_t> writerPass_{};
	std::vector<uint32_t> writerNext_{};
	std::vector<uint32_t> readerHead_{};
	std::vector<uint32_t> readerPass_{};
	std::vector<uint32_t> readerNext_{};
	std::vector<uint32_t> writerTmp_{};
	std::vector<uint64_t> reachBits_{};
	std::vector<float> earliestStart_{};
	std::vector<float> earliestFinish_{};
	std::vector<float> latestStart_{};
	std::vector<float> latestFinish_{};
	std::vector<PassQueueKind> assignedQueue_{};
	std::vector<float> schedStart_{};
	std::vector<float> schedEnd_{};
	std::vector<uint32_t> queuePos_{};
	std::vector<uint32_t> topoRankOfPass_{};
	std::vector<uint32_t> execPosOfPass_{};
	std::vector<std::array<uint32_t, kQueueKindCount>> passClocks_{};
	std::vector<uint8_t> needsSignal_{};
	std::vector<uint32_t> passSignalVal_{};
	std::vector<PendingBarrier> pendingBarriers_{};
	std::vector<uint32_t> predScratch_{};
	std::vector<uint32_t> minPredScratch_{};
	std::vector<ScheduledPassInfo> scheduledPasses_{};
	std::vector<AsyncSyncPoint> syncPoints_{};
	std::vector<uint32_t> passToScheduledIdx_{};
};

// ============================================================================
// 3. Automatic Apple Silicon TBDR Subpass Fusion Planner
// ============================================================================

struct TbdrResourceFusionState {
	uint32_t resourceId = 0u;
	uint32_t ownerGroupId = UINT32_MAX;
	bool promotedMemoryless = false;
	bool crossPixelReadDetected = false;
	uint64_t savedDramBytes = 0ull;
};

struct TbdrFusionReport {
	uint32_t graphicsPassCount = 0u;
	uint32_t encoderCountBefore = 0u;
	uint32_t encoderCountAfter = 0u;
	uint32_t fusedGroupCount = 0u;
	uint32_t memorylessResourceCount = 0u;
	uint32_t crossPixelBreakCount = 0u;
	uint32_t imageblockCapBreakCount = 0u;
	uint32_t chainLengthCapBreakCount = 0u;
	uint64_t totalSavedDramBytes = 0ull;
	double totalSavedDramMB = 0.0;
};

class TbdrSubpassFusionPlanner {
public:
	TbdrSubpassFusionPlanner() { reserveForConfig( cfg_ ); }

	explicit TbdrSubpassFusionPlanner( const AsyncRenderGraphTbdrAndProfilingConfig& cfg ) : cfg_( cfg ) {
		reserveForConfig( cfg_ );
	}

	void setConfig( const AsyncRenderGraphTbdrAndProfilingConfig& cfg ) {
		cfg_ = cfg;
		reserveForConfig( cfg_ );
	}

	[[nodiscard]] const AsyncRenderGraphTbdrAndProfilingConfig& config() const noexcept { return cfg_; }

	void reserveForConfig( const AsyncRenderGraphTbdrAndProfilingConfig& cfg ) {
		const size_t maxP = std::max<size_t>( cfg.asyncScheduler.maxPasses, 16u );
		const size_t maxR = std::max<size_t>( cfg.asyncScheduler.maxResources, 16u );
		groups_.reserve( maxP );
		resourceStates_.reserve( maxR );
		resFirstExec_.reserve( maxR );
		resLastExec_.reserve( maxR );
		resCrossPixel_.reserve( maxR );
		resReadCount_.reserve( maxR );
		resWriteCount_.reserve( maxR );
		groupResList_.reserve( 64u );
		groupWrittenList_.reserve( 64u );
		candResList_.reserve( 64u );
		passGroupOfExec_.reserve( maxP );
		synthSchedule_.reserve( maxP );
	}

	// Convenience overload planning directly over passes in declaration order.
	[[nodiscard]] TbdrFusionReport plan( std::span<const AsyncResourceDesc> resources,
										 std::span<const AsyncPassDesc> passes ) {
		synthSchedule_.clear();
		for ( uint32_t i = 0u; i < passes.size(); ++i ) {
			ScheduledPassInfo info{};
			info.passId = i;
			info.topoRank = i;
			info.queueOrderIndex = i;
			info.assignedQueue = passes[i].preferredQueue;
			synthSchedule_.push_back( info );
		}
		return plan( resources, passes, synthSchedule_ );
	}

	[[nodiscard]] TbdrFusionReport plan( std::span<const AsyncResourceDesc> resources,
										 std::span<const AsyncPassDesc> passes,
										 std::span<const ScheduledPassInfo> schedule ) {
		groups_.clear();
		resourceStates_.clear();
		lastReport_ = TbdrFusionReport{};

		const uint32_t numRes = static_cast<uint32_t>( resources.size() );
		const uint32_t numExec = static_cast<uint32_t>( schedule.size() );
		resourceStates_.resize( numRes );
		for ( uint32_t r = 0u; r < numRes; ++r ) {
			resourceStates_[r].resourceId = r;
			resourceStates_[r].ownerGroupId = UINT32_MAX;
			resourceStates_[r].promotedMemoryless = false;
			resourceStates_[r].crossPixelReadDetected = resources[r].sampledOutsideLocalPixel;
			resourceStates_[r].savedDramBytes = 0ull;
		}

		if ( numExec == 0u ) {
			return lastReport_;
		}

		// Zero-cost disabled path: one unmerged encoder per graphics pass, zero saved DRAM.
		if ( !cfg_.enableTbdrSubpassFusion ) {
			uint32_t gid = 0u;
			for ( uint32_t ei = 0u; ei < numExec; ++ei ) {
				if ( schedule[ei].assignedQueue != kQueueGraphics ) {
					continue;
				}
				TbdrFusedSubpassGroup grp{};
				grp.groupId = gid++;
				grp.firstPassIdx = ei;
				grp.passCount = 1u;
				grp.memorylessAttachmentMask = 0u;
				grp.savedDramBytesEstimate = 0ull;
				grp.tileImageblockBytes = 0u;
				grp.flags = kTbdrFlagNone;
				groups_.push_back( grp );
			}
			lastReport_.graphicsPassCount = gid;
			lastReport_.encoderCountBefore = gid;
			lastReport_.encoderCountAfter = gid;
			return lastReport_;
		}

		// 1. Precompute global [firstExec, lastExec], cross-pixel flags, and read/write counts.
		resFirstExec_.assign( numRes, UINT32_MAX );
		resLastExec_.assign( numRes, 0u );
		resCrossPixel_.assign( numRes, 0u );
		resReadCount_.assign( numRes, 0u );
		resWriteCount_.assign( numRes, 0u );
		for ( uint32_t r = 0u; r < numRes; ++r ) {
			if ( resources[r].sampledOutsideLocalPixel ) {
				resCrossPixel_[r] = 1u;
			}
		}

		for ( uint32_t ei = 0u; ei < numExec; ++ei ) {
			const uint32_t pId = schedule[ei].passId;
			if ( pId >= passes.size() ) {
				continue;
			}
			const auto& pass = passes[pId];
			auto touch = [&]( uint32_t r ) {
				if ( r >= numRes ) {
					return;
				}
				resFirstExec_[r] = std::min( resFirstExec_[r], ei );
				resLastExec_[r] = std::max( resLastExec_[r], ei );
			};
			for ( uint32_t r : pass.reads ) {
				touch( r );
				if ( r < numRes ) {
					++resReadCount_[r];
				}
			}
			for ( uint32_t r : pass.writes ) {
				touch( r );
				if ( r < numRes ) {
					++resWriteCount_[r];
				}
			}
			for ( uint32_t r : pass.readWrites ) {
				touch( r );
				if ( r < numRes ) {
					++resReadCount_[r];
					++resWriteCount_[r];
				}
			}
			for ( uint32_t r : pass.crossPixelReads ) {
				if ( r < numRes ) {
					resCrossPixel_[r] = 1u;
					resourceStates_[r].crossPixelReadDetected = true;
				}
			}
		}

		const uint64_t tilePixels =
			static_cast<uint64_t>( cfg_.tbdrFusion.tileWidthPx ) * static_cast<uint64_t>( cfg_.tbdrFusion.tileHeightPx );
		const uint32_t tileBudgetBytes = cfg_.tbdrFusion.tileImageblockBudgetBytes;
		const uint32_t maxChain = cfg_.tbdrFusion.maxSubpassFusionChain;
		const uint32_t maxColorAtts = cfg_.tbdrFusion.maxColorAttachmentsPerGroup;

		auto extractPassDims = [&]( const AsyncPassDesc& pass, uint32_t& outW, uint32_t& outH,
									uint32_t& outSamples ) -> bool {
			auto tryRes = [&]( uint32_t r ) -> bool {
				if ( r >= numRes ) {
					return false;
				}
				const auto& d = resources[r].desc;
				if ( !d.is3D && d.width > 0u && d.height > 0u ) {
					outW = d.width;
					outH = d.height;
					outSamples = std::max( d.sampleCount, 1u );
					return true;
				}
				return false;
			};
			for ( uint32_t r : pass.writes ) {
				if ( tryRes( r ) ) {
					return true;
				}
			}
			for ( uint32_t r : pass.readWrites ) {
				if ( tryRes( r ) ) {
					return true;
				}
			}
			for ( uint32_t r : pass.reads ) {
				if ( tryRes( r ) ) {
					return true;
				}
			}
			return false;
		};

		auto pushUniqueRes = []( std::vector<uint32_t>& vec, uint32_t r ) {
			if ( std::find( vec.begin(), vec.end(), r ) == vec.end() ) {
				vec.push_back( r );
			}
		};

		auto computeAttachmentFootprint = [&]( const std::vector<uint32_t>& attList, uint32_t& outColorCount,
											   bool& outHasDepth ) -> uint32_t {
			uint64_t totalBytesPerPx = 0ull;
			outColorCount = 0u;
			outHasDepth = false;
			for ( uint32_t r : attList ) {
				const auto& d = resources[r].desc;
				const uint64_t bpp = static_cast<uint64_t>( textureFormatBytesPerPixel( d.format ) );
				const uint64_t samples = static_cast<uint64_t>( std::max( d.sampleCount, 1u ) );
				totalBytesPerPx += bpp * samples;
				if ( d.format == TextureFormat::Depth32Float ) {
					outHasDepth = true;
				} else {
					++outColorCount;
				}
			}
			const uint64_t tileBytes = totalBytesPerPx * tilePixels;
			return static_cast<uint32_t>( std::min<uint64_t>( tileBytes, UINT32_MAX ) );
		};

		// 2. Greedy TBDR subpass grouping across execution order.
		passGroupOfExec_.assign( numExec, UINT32_MAX );
		bool open = false;
		uint32_t openFirstExec = 0u;
		uint32_t openLastExec = 0u;
		uint32_t openPassCount = 0u;
		uint32_t openW = 0u;
		uint32_t openH = 0u;
		uint32_t openSamples = 1u;
		uint32_t openFlags = kTbdrFlagNone;
		groupResList_.clear();
		groupWrittenList_.clear();

		auto flushOpenGroup = [&]() {
			if ( !open ) {
				return;
			}
			const uint32_t gid = static_cast<uint32_t>( groups_.size() );
			uint32_t colorCnt = 0u;
			bool hasDepth = false;
			const uint32_t tileBytes = computeAttachmentFootprint( groupResList_, colorCnt, hasDepth );

			uint32_t memMask = 0u;
			uint64_t savedBytes = 0ull;
			uint32_t flags = openFlags;
			if ( openPassCount > 1u ) {
				flags |= kTbdrFlagFused;
				++lastReport_.fusedGroupCount;
			}
			if ( hasDepth ) {
				flags |= kTbdrFlagHasDepthAttachment;
			}

			uint32_t attSlot = 0u;
			for ( uint32_t r : groupResList_ ) {
				const auto& res = resources[r];
				const bool strictlyInsideGroup =
					( resFirstExec_[r] >= openFirstExec ) && ( resLastExec_[r] <= openLastExec );
				const bool transferredInsideGroup =
					strictlyInsideGroup && ( resWriteCount_[r] > 0u ) && ( resReadCount_[r] > 0u ) &&
					( resFirstExec_[r] < resLastExec_[r] );
				const bool memorylessEligible = !res.isImported && !res.isExported && res.desc.allowMemoryless &&
												( resCrossPixel_[r] == 0u ) && strictlyInsideGroup;

				if ( memorylessEligible && ( openPassCount > 1u || resFirstExec_[r] == resLastExec_[r] ) ) {
					if ( attSlot < 32u ) {
						memMask |= ( 1u << attSlot );
					}
					flags |= kTbdrFlagMemorylessActive;
					resourceStates_[r].ownerGroupId = gid;
					resourceStates_[r].promotedMemoryless = true;
					++lastReport_.memorylessResourceCount;

					if ( transferredInsideGroup ) {
						const uint64_t bpp = static_cast<uint64_t>( textureFormatBytesPerPixel( res.desc.format ) );
						const uint64_t samples = static_cast<uint64_t>( std::max( res.desc.sampleCount, 1u ) );
						const double rawBytes = static_cast<double>( res.desc.width ) *
												static_cast<double>( res.desc.height ) *
												static_cast<double>( samples ) * static_cast<double>( bpp ) *
												static_cast<double>( cfg_.tbdrFusion.dramTrafficMultiplierRw );
						const uint64_t saved = static_cast<uint64_t>( std::llround( rawBytes ) );
						savedBytes += saved;
						resourceStates_[r].savedDramBytes = saved;
					}
				}
				++attSlot;
			}

			TbdrFusedSubpassGroup grp{};
			grp.groupId = gid;
			grp.firstPassIdx = openFirstExec;
			grp.passCount = openPassCount;
			grp.memorylessAttachmentMask = memMask;
			grp.savedDramBytesEstimate = savedBytes;
			grp.tileImageblockBytes = tileBytes;
			grp.flags = flags;
			groups_.push_back( grp );
			lastReport_.totalSavedDramBytes += savedBytes;

			open = false;
			openPassCount = 0u;
			openFlags = kTbdrFlagNone;
			groupResList_.clear();
			groupWrittenList_.clear();
		};

		for ( uint32_t ei = 0u; ei < numExec; ++ei ) {
			const uint32_t pId = schedule[ei].passId;
			if ( pId >= passes.size() || schedule[ei].assignedQueue != kQueueGraphics ) {
				flushOpenGroup();
				continue;
			}
			++lastReport_.graphicsPassCount;
			const auto& pass = passes[pId];

			uint32_t pW = 0u;
			uint32_t pH = 0u;
			uint32_t pSamples = 1u;
			const bool hasDims = extractPassDims( pass, pW, pH, pSamples );

			uint32_t nextGroupCarryFlags = kTbdrFlagNone;
			if ( open ) {
				bool canFuse = true;
				if ( openPassCount >= maxChain ) {
					canFuse = false;
					openFlags |= kTbdrFlagChainLengthCapped;
					++lastReport_.chainLengthCapBreakCount;
				}
				if ( canFuse && ( !hasDims || pW != openW || pH != openH || pSamples != openSamples ) ) {
					canFuse = false;
				}

				// Check cross-pixel read hazard against any target written in the open group!
				if ( canFuse ) {
					bool crossPixelHazard = false;
					for ( uint32_t r : pass.crossPixelReads ) {
						if ( std::find( groupWrittenList_.begin(), groupWrittenList_.end(), r ) !=
							 groupWrittenList_.end() ) {
							crossPixelHazard = true;
							break;
						}
					}
					if ( !crossPixelHazard ) {
						for ( uint32_t r : pass.reads ) {
							if ( r < numRes && ( resCrossPixel_[r] != 0u || !resources[r].desc.allowMemoryless ) &&
								 std::find( groupWrittenList_.begin(), groupWrittenList_.end(), r ) !=
									 groupWrittenList_.end() ) {
								crossPixelHazard = true;
								break;
							}
						}
					}
					if ( !crossPixelHazard ) {
						for ( uint32_t r : pass.readWrites ) {
							if ( r < numRes && ( resCrossPixel_[r] != 0u || !resources[r].desc.allowMemoryless ) &&
								 std::find( groupWrittenList_.begin(), groupWrittenList_.end(), r ) !=
									 groupWrittenList_.end() ) {
								crossPixelHazard = true;
								break;
							}
						}
					}
					if ( crossPixelHazard ) {
						canFuse = false;
						openFlags |= kTbdrFlagBrokenByCrossPixelRead;
						nextGroupCarryFlags |= kTbdrFlagBrokenByCrossPixelRead;
						++lastReport_.crossPixelBreakCount;
					}
				}

				// Check shared intermediate continuity & attachment/imageblock limits.
				if ( canFuse ) {
					bool sharesGroupTarget = false;
					for ( uint32_t r : pass.reads ) {
						if ( std::find( groupWrittenList_.begin(), groupWrittenList_.end(), r ) !=
							 groupWrittenList_.end() ) {
							sharesGroupTarget = true;
							break;
						}
					}
					if ( !sharesGroupTarget ) {
						for ( uint32_t r : pass.readWrites ) {
							if ( std::find( groupWrittenList_.begin(), groupWrittenList_.end(), r ) !=
								 groupWrittenList_.end() ) {
								sharesGroupTarget = true;
								break;
							}
						}
					}
					if ( !sharesGroupTarget ) {
						canFuse = false;
					}
				}

				if ( canFuse ) {
					candResList_ = groupResList_;
					for ( uint32_t r : pass.writes ) {
						if ( r < numRes ) {
							pushUniqueRes( candResList_, r );
						}
					}
					for ( uint32_t r : pass.readWrites ) {
						if ( r < numRes ) {
							pushUniqueRes( candResList_, r );
						}
					}

					uint32_t candColors = 0u;
					bool candDepth = false;
					const uint32_t candTileBytes = computeAttachmentFootprint( candResList_, candColors, candDepth );
					if ( candColors > maxColorAtts || candTileBytes > tileBudgetBytes ) {
						canFuse = false;
						openFlags |= kTbdrFlagImageblockCapped;
						nextGroupCarryFlags |= kTbdrFlagImageblockCapped;
						++lastReport_.imageblockCapBreakCount;
					}
				}

				if ( !canFuse ) {
					flushOpenGroup();
				}
			}

			if ( !open ) {
				open = true;
				openFirstExec = ei;
				openLastExec = ei;
				openPassCount = 1u;
				openW = pW;
				openH = pH;
				openSamples = pSamples;
				openFlags = nextGroupCarryFlags;
				groupResList_.clear();
				groupWrittenList_.clear();
			} else {
				openLastExec = ei;
				++openPassCount;
			}

			passGroupOfExec_[ei] = static_cast<uint32_t>( groups_.size() );
			for ( uint32_t r : pass.writes ) {
				if ( r < numRes ) {
					pushUniqueRes( groupResList_, r );
					pushUniqueRes( groupWrittenList_, r );
				}
			}
			for ( uint32_t r : pass.readWrites ) {
				if ( r < numRes ) {
					pushUniqueRes( groupResList_, r );
					pushUniqueRes( groupWrittenList_, r );
				}
			}
		}

		flushOpenGroup();

		lastReport_.encoderCountBefore = lastReport_.graphicsPassCount;
		lastReport_.encoderCountAfter = static_cast<uint32_t>( groups_.size() );
		lastReport_.totalSavedDramMB = static_cast<double>( lastReport_.totalSavedDramBytes ) / ( 1024.0 * 1024.0 );
		return lastReport_;
	}

	[[nodiscard]] std::span<const TbdrFusedSubpassGroup> groups() const noexcept { return groups_; }
	[[nodiscard]] std::span<const TbdrResourceFusionState> resourceStates() const noexcept {
		return resourceStates_;
	}
	[[nodiscard]] const TbdrFusionReport& report() const noexcept { return lastReport_; }

private:
	AsyncRenderGraphTbdrAndProfilingConfig cfg_{};
	TbdrFusionReport lastReport_{};
	std::vector<TbdrFusedSubpassGroup> groups_{};
	std::vector<TbdrResourceFusionState> resourceStates_{};
	std::vector<uint32_t> resFirstExec_{};
	std::vector<uint32_t> resLastExec_{};
	std::vector<uint8_t> resCrossPixel_{};
	std::vector<uint32_t> resReadCount_{};
	std::vector<uint32_t> resWriteCount_{};
	std::vector<uint32_t> groupResList_{};
	std::vector<uint32_t> groupWrittenList_{};
	std::vector<uint32_t> candResList_{};
	std::vector<uint32_t> passGroupOfExec_{};
	std::vector<ScheduledPassInfo> synthSchedule_{};
};

// ============================================================================
// 4. Closed-Loop Dynamic Resolution Scaling (DRS) Governor (Zero Heap Allocs)
// ============================================================================

class DynamicResolutionGovernor {
public:
	DynamicResolutionGovernor() noexcept { reset(); }

	explicit DynamicResolutionGovernor( const AsyncRenderGraphTbdrAndProfilingConfig& cfg ) noexcept : cfg_( cfg ) {
		reset();
	}

	void configure( const AsyncRenderGraphTbdrAndProfilingConfig& cfg ) noexcept {
		cfg_ = cfg;
		reset();
	}

	void reset( float initialScale = -1.0f ) noexcept {
		const float startScale = ( initialScale > 0.0f ) ? initialScale : cfg_.drs.maxScale;
		state_ = DrsControllerState{};
		state_.currentScale = quantizeScale( startScale );
		state_.targetScale = state_.currentScale;
		state_.budgetMs = ( budgetOverrideMs_ > 0.0f ) ? budgetOverrideMs_ : cfg_.drs.targetBudgetMs;
		state_.filteredGpuMs = state_.budgetMs * 0.5f * ( cfg_.drs.upscaleThresholdRatio + cfg_.drs.downscaleThresholdRatio );
		state_.headroomMs = state_.budgetMs - state_.filteredGpuMs;
		state_.flags = cfg_.enableDrsGovernor ? kDrsFlagEnabled : kDrsFlagNone;
		hasSample_ = false;
		prevGpuMs_ = state_.filteredGpuMs;
		integralMs_ = 0.0f;
		downStreak_ = 0u;
		upStreak_ = 0u;
	}

	void setBudgetOverrideMs( float budgetMs ) noexcept {
		if ( std::isfinite( budgetMs ) && budgetMs >= 1.0f ) {
			budgetOverrideMs_ = budgetMs;
			state_.budgetMs = budgetMs;
		} else {
			budgetOverrideMs_ = 0.0f;
			state_.budgetMs = cfg_.drs.targetBudgetMs;
		}
	}

	// Clean composition with engine::render::FramePacer.
	void syncBudgetFromFramePacer( const engine::render::FramePacer& pacer ) noexcept {
		const double targetMs = pacer.targetFrameMs();
		if ( std::isfinite( targetMs ) && targetMs >= 1.0 ) {
			setBudgetOverrideMs( static_cast<float>( targetMs ) );
		}
	}

	void reportToFramePacer( engine::render::FramePacer& pacer, double measuredGpuMs ) const noexcept {
		if ( std::isfinite( measuredGpuMs ) && measuredGpuMs > 0.0 ) {
			pacer.recordGpuFrameTimeMs( measuredGpuMs );
		}
	}

	[[nodiscard]] DrsControllerState update( float measuredGpuMs ) noexcept {
		if ( !cfg_.enableDrsGovernor ) {
			DrsControllerState disabled{};
			disabled.currentScale = cfg_.drs.maxScale;
			disabled.targetScale = cfg_.drs.maxScale;
			disabled.budgetMs = ( budgetOverrideMs_ > 0.0f ) ? budgetOverrideMs_ : cfg_.drs.targetBudgetMs;
			disabled.filteredGpuMs = std::isfinite( measuredGpuMs ) ? std::max( measuredGpuMs, 0.0f ) : 0.0f;
			disabled.headroomMs = disabled.budgetMs - disabled.filteredGpuMs;
			disabled.frameIndex = state_.frameIndex;
			disabled.flags = kDrsFlagNone;
			return disabled;
		}

		const float budget =
			std::max( ( budgetOverrideMs_ > 0.0f ) ? budgetOverrideMs_ : cfg_.drs.targetBudgetMs, 1.0f );
		const float sampleMs =
			( std::isfinite( measuredGpuMs ) && measuredGpuMs > 0.0f ) ? measuredGpuMs : state_.filteredGpuMs;

		const float prevMs = hasSample_ ? prevGpuMs_ : sampleMs;
		if ( !hasSample_ ) {
			state_.filteredGpuMs = sampleMs;
			hasSample_ = true;
		} else {
			// Asymmetric EMA: fast attack on rising GPU load, smooth decay on falling load.
			const float alpha = ( sampleMs > state_.filteredGpuMs ) ? cfg_.drs.emaAlphaUp : cfg_.drs.emaAlphaDown;
			state_.filteredGpuMs = alpha * sampleMs + ( 1.0f - alpha ) * state_.filteredGpuMs;
		}
		prevGpuMs_ = sampleMs;

		const float derivMs = std::max( 0.0f, sampleMs - prevMs );
		const float predictedMs = state_.filteredGpuMs + cfg_.drs.pidKd * derivMs;
		const float downThresh = budget * cfg_.drs.downscaleThresholdRatio;
		const float upThresh = budget * cfg_.drs.upscaleThresholdRatio;
		const float spikeThresh = budget * cfg_.drs.spikeBypassRatio;

		state_.budgetMs = budget;
		state_.headroomMs = budget - state_.filteredGpuMs;
		state_.frameIndex += 1ull;

		uint32_t flags = kDrsFlagEnabled;
		const float stepQ = std::max( cfg_.drs.scaleStepQuantization, 1e-4f );
		const bool spikeBypass = ( sampleMs >= spikeThresh );

		if ( spikeBypass || ( predictedMs > downThresh && sampleMs > downThresh ) ) {
			const float overshootMs = std::max( 0.0f, sampleMs - downThresh );
			integralMs_ = std::clamp( integralMs_ + overshootMs, -cfg_.drs.integralClampMs, cfg_.drs.integralClampMs );
			++downStreak_;
			upStreak_ = 0u;
			state_.hysteresisFrames = downStreak_;

			if ( spikeBypass || downStreak_ >= cfg_.drs.downHysteresisFrames ) {
				if ( spikeBypass ) {
					flags |= kDrsFlagSpikeBypass;
				}
				const float normErr = overshootMs / budget;
				const float normInt = std::max( 0.0f, integralMs_ ) / budget;
				const float rawStep = cfg_.drs.pidKp * normErr + cfg_.drs.pidKi * normInt;
				const float boundedStep =
					std::clamp( std::max( rawStep, stepQ ), stepQ, std::max( cfg_.drs.maxDownstepPerFrame, stepQ ) );
				const float desired = std::clamp( state_.currentScale - boundedStep, cfg_.drs.minScale, cfg_.drs.maxScale );
				const float quantized = quantizeScale( desired );
				state_.targetScale = desired;
				if ( quantized < state_.currentScale - 1e-5f ) {
					state_.currentScale = quantized;
					flags |= kDrsFlagScaledDown;
					downStreak_ = 0u;
					integralMs_ *= 0.5f;
				}
			}
		} else if ( state_.filteredGpuMs < upThresh && sampleMs < downThresh ) {
			const float marginMs = std::max( 0.0f, upThresh - state_.filteredGpuMs );
			integralMs_ = std::clamp( integralMs_ - 0.5f * marginMs, -cfg_.drs.integralClampMs, cfg_.drs.integralClampMs );
			++upStreak_;
			downStreak_ = 0u;
			state_.hysteresisFrames = upStreak_;

			if ( upStreak_ >= cfg_.drs.upHysteresisFrames && state_.currentScale < cfg_.drs.maxScale - 1e-5f ) {
				const float normHeadroom = marginMs / budget;
				const float rawStep = stepQ + 0.25f * cfg_.drs.pidKp * normHeadroom;
				const float boundedStep =
					std::clamp( rawStep, stepQ, std::max( cfg_.drs.maxUpstepPerFrame, stepQ ) );
				const float desired = std::clamp( state_.currentScale + boundedStep, cfg_.drs.minScale, cfg_.drs.maxScale );
				const float quantized = quantizeScale( desired );
				state_.targetScale = desired;
				if ( quantized > state_.currentScale + 1e-5f ) {
					state_.currentScale = quantized;
					flags |= kDrsFlagScaledUp;
					upStreak_ = 0u;
					integralMs_ *= 0.5f;
				}
			}
		} else {
			// Deadband hold: zero scale oscillation or hunting.
			integralMs_ *= 0.85f;
			downStreak_ = 0u;
			upStreak_ = 0u;
			state_.hysteresisFrames = 0u;
			state_.targetScale = state_.currentScale;
			flags |= kDrsFlagInDeadband;
		}

		if ( state_.currentScale <= cfg_.drs.minScale + 1e-5f ) {
			state_.currentScale = cfg_.drs.minScale;
			state_.clampedMinCount += 1u;
			flags |= kDrsFlagClampedMin;
		}
		if ( state_.currentScale >= cfg_.drs.maxScale - 1e-5f ) {
			state_.currentScale = cfg_.drs.maxScale;
			state_.clampedMaxCount += 1u;
			flags |= kDrsFlagClampedMax;
		}

		state_.flags = flags;
		return state_;
	}

	// Aggregates wall-clock GPU span from real hardware PassGpuProfileSample records.
	[[nodiscard]] DrsControllerState
	updateFromProfileSamples( std::span<const PassGpuProfileSample> samples ) noexcept {
		if ( samples.empty() ) {
			return update( 0.0f );
		}
		uint64_t minStart = UINT64_MAX;
		uint64_t maxEnd = 0ull;
		double sumUs = 0.0;
		for ( const auto& s : samples ) {
			if ( s.gpuStartNs > 0ull && s.gpuEndNs > s.gpuStartNs ) {
				minStart = std::min( minStart, s.gpuStartNs );
				maxEnd = std::max( maxEnd, s.gpuEndNs );
			}
			if ( std::isfinite( s.gpuDurationUs ) && s.gpuDurationUs > 0.0f ) {
				sumUs += static_cast<double>( s.gpuDurationUs );
			}
		}
		const double spanMs =
			( minStart < maxEnd && minStart != UINT64_MAX )
				? ( static_cast<double>( maxEnd - minStart ) * 1e-6 )
				: ( sumUs * 1e-3 );
		return update( static_cast<float>( spanMs ) );
	}

	[[nodiscard]] std::pair<uint32_t, uint32_t>
	scaledRenderDimensions( uint32_t displayW, uint32_t displayH, uint32_t alignment = 2u ) const noexcept {
		const uint32_t align = std::max<uint32_t>( 2u, alignment & ~1u );
		auto alignDim = [align]( float v, uint32_t maxD ) noexcept -> uint32_t {
			const uint32_t raw = static_cast<uint32_t>( std::lround( v / static_cast<float>( align ) ) ) * align;
			return std::clamp( std::max( align, raw ), align, std::max( align, maxD ) );
		};
		return { alignDim( static_cast<float>( displayW ) * state_.currentScale, displayW ),
				 alignDim( static_cast<float>( displayH ) * state_.currentScale, displayH ) };
	}

	[[nodiscard]] const DrsControllerState& state() const noexcept { return state_; }
	[[nodiscard]] const AsyncRenderGraphTbdrAndProfilingConfig& config() const noexcept { return cfg_; }

private:
	[[nodiscard]] float quantizeScale( float scale ) const noexcept {
		const float step = std::max( cfg_.drs.scaleStepQuantization, 1e-4f );
		const float clamped = std::clamp( scale, cfg_.drs.minScale, cfg_.drs.maxScale );
		const float q = std::round( clamped / step ) * step;
		return std::clamp( q, cfg_.drs.minScale, cfg_.drs.maxScale );
	}

	AsyncRenderGraphTbdrAndProfilingConfig cfg_{};
	DrsControllerState state_{};
	float budgetOverrideMs_ = 0.0f;
	float prevGpuMs_ = 0.0f;
	float integralMs_ = 0.0f;
	uint32_t downStreak_ = 0u;
	uint32_t upStreak_ = 0u;
	bool hasSample_ = false;
};

// ============================================================================
// 5. Roofline Bandwidth & Shader Occupancy Gate (Zero Heap Allocs)
// ============================================================================

struct RooflineGateSummary {
	uint32_t evaluatedPassCount = 0u;
	uint32_t passedPassCount = 0u;
	uint32_t failedRooflineCount = 0u;
	uint32_t failedOccupancyCount = 0u;
	uint32_t failedDurationCount = 0u;
	float peakAchievedBandwidthGBs = 0.0f;
	float meanBandwidthEfficiency = 0.0f;
	float minObservedOccupancy = 1.0f;
	float ridgePointFlopsPerByte = 0.0f;
	bool allPassed = true;
};

class RooflineAndOccupancyGate {
public:
	RooflineAndOccupancyGate() noexcept = default;
	explicit RooflineAndOccupancyGate( const AsyncRenderGraphTbdrAndProfilingConfig& cfg ) noexcept : cfg_( cfg ) {}

	void setConfig( const AsyncRenderGraphTbdrAndProfilingConfig& cfg ) noexcept { cfg_ = cfg; }
	[[nodiscard]] const AsyncRenderGraphTbdrAndProfilingConfig& config() const noexcept { return cfg_; }

	[[nodiscard]] float ridgePointFlopsPerByte() const noexcept {
		const float bw = std::max( cfg_.roofline.peakMemoryBandwidthGBs, 1e-3f );
		return ( cfg_.roofline.peakFp32Tflops * 1000.0f ) / bw;
	}

	[[nodiscard]] RooflineGateSummary
	evaluate( std::span<PassGpuProfileSample> samples,
			  std::span<const double> estimatedFlopsPerPass = {} ) const noexcept {
		RooflineGateSummary sum{};
		sum.ridgePointFlopsPerByte = ridgePointFlopsPerByte();
		if ( !cfg_.enableRooflineGate || samples.empty() ) {
			sum.allPassed = true;
			return sum;
		}

		const float peakBw = std::max( cfg_.roofline.peakMemoryBandwidthGBs, 1e-3f );
		double effAccum = 0.0;
		uint32_t bwMeasuredCount = 0u;

		for ( size_t i = 0u; i < samples.size(); ++i ) {
			PassGpuProfileSample& s = samples[i];
			++sum.evaluatedPassCount;

			const uint64_t totalBytes = s.dramReadBytes + s.dramWriteBytes;
			const double durSec = ( std::isfinite( s.gpuDurationUs ) && s.gpuDurationUs > 0.0f )
									  ? ( static_cast<double>( s.gpuDurationUs ) * 1e-6 )
									  : 0.0;
			if ( totalBytes > 0ull && durSec > 0.0 ) {
				s.achievedBandwidthGBs = static_cast<float>( ( static_cast<double>( totalBytes ) * 1e-9 ) / durSec );
			}

			const double estFlops =
				( i < estimatedFlopsPerPass.size() && std::isfinite( estimatedFlopsPerPass[i] ) &&
				  estimatedFlopsPerPass[i] > 0.0 )
					? estimatedFlopsPerPass[i]
					: 0.0;
			if ( estFlops > 0.0 && durSec > 0.0 ) {
				const double peakFlopsPerSec =
					static_cast<double>( std::max( cfg_.roofline.peakFp32Tflops, 1e-3f ) ) * 1e12;
				s.aluUtilization01 =
					static_cast<float>( std::clamp( estFlops / ( durSec * peakFlopsPerSec ), 0.0, 1.0 ) );
			}
			const double arithIntensity =
				( totalBytes > 0ull ) ? ( estFlops / static_cast<double>( totalBytes ) ) : 1e9;
			const bool isMemoryBound =
				( totalBytes > 0ull ) &&
				( estFlops <= 0.0 || arithIntensity < static_cast<double>( sum.ridgePointFlopsPerByte ) );

			s.flags &= ~( kProfileFlagBandwidthBound | kProfileFlagComputeBound | kProfileFlagRooflinePassed |
						  kProfileFlagOccupancyPassed | kProfileFlagDurationPassed );
			s.flags |= isMemoryBound ? kProfileFlagBandwidthBound : kProfileFlagComputeBound;

			const float bwEff = ( std::isfinite( s.achievedBandwidthGBs ) && s.achievedBandwidthGBs >= 0.0f )
									? ( s.achievedBandwidthGBs / peakBw )
									: 0.0f;
			if ( totalBytes > 0ull ) {
				effAccum += static_cast<double>( bwEff );
				++bwMeasuredCount;
				sum.peakAchievedBandwidthGBs = std::max( sum.peakAchievedBandwidthGBs, s.achievedBandwidthGBs );
			}

			const bool rooflineOk = isMemoryBound ? ( bwEff >= cfg_.roofline.minAchievedBandwidthEfficiency )
												  : ( s.aluUtilization01 >= cfg_.roofline.minAluUtilization );
			const bool occOk =
				std::isfinite( s.simdOccupancy01 ) && ( s.simdOccupancy01 >= cfg_.roofline.minSimdOccupancy );
			const bool durOk = std::isfinite( s.gpuDurationUs ) && ( s.gpuDurationUs >= 0.0f ) &&
							   ( s.gpuDurationUs <= cfg_.roofline.maxAllowedPassDurationUs );

			if ( rooflineOk ) {
				s.flags |= kProfileFlagRooflinePassed;
			} else {
				++sum.failedRooflineCount;
			}
			if ( occOk ) {
				s.flags |= kProfileFlagOccupancyPassed;
			} else {
				++sum.failedOccupancyCount;
			}
			if ( durOk ) {
				s.flags |= kProfileFlagDurationPassed;
			} else {
				++sum.failedDurationCount;
			}

			if ( std::isfinite( s.simdOccupancy01 ) ) {
				sum.minObservedOccupancy = std::min( sum.minObservedOccupancy, s.simdOccupancy01 );
			}
			if ( rooflineOk && occOk && durOk ) {
				++sum.passedPassCount;
			}
		}

		sum.meanBandwidthEfficiency =
			( bwMeasuredCount > 0u ) ? static_cast<float>( effAccum / static_cast<double>( bwMeasuredCount ) ) : 0.0f;
		sum.allPassed = ( sum.failedRooflineCount == 0u ) && ( sum.failedOccupancyCount == 0u ) &&
						( sum.failedDurationCount == 0u );
		return sum;
	}

private:
	AsyncRenderGraphTbdrAndProfilingConfig cfg_{};
};

// ============================================================================
// 6. Perceptual Visual-Regression Gate CPU Oracle & GPU Reducer
// ============================================================================

class PerceptualDiffEvaluator {
public:
	PerceptualDiffEvaluator() = default;
	explicit PerceptualDiffEvaluator( const AsyncRenderGraphTbdrAndProfilingConfig& cfg ) : cfg_( cfg ) {}

	void setConfig( const AsyncRenderGraphTbdrAndProfilingConfig& cfg ) noexcept { cfg_ = cfg; }
	[[nodiscard]] const AsyncRenderGraphTbdrAndProfilingConfig& config() const noexcept { return cfg_; }

	void reservePixels( size_t maxPixels ) { flipScratch_.reserve( maxPixels ); }

	[[nodiscard]] PerceptualDiffMetrics
	evaluateCpu( std::span<const PerceptualF4> refPixels, std::span<const PerceptualF4> testPixels, uint32_t width,
				 uint32_t height, uint32_t modeFlags = kPerceptualFlagInputSrgb ) {
		if ( !cfg_.enablePerceptualGate ) {
			PerceptualDiffMetrics disabled{};
			disabled.ssim = 1.0f;
			disabled.passed = 1u;
			return disabled;
		}

		const size_t n = static_cast<size_t>( width ) * static_cast<size_t>( height );
		if ( n == 0u || refPixels.size() < n || testPixels.size() < n ) {
			PerceptualDiffMetrics invalid{};
			invalid.ssim = 0.0f;
			invalid.passed = 0u;
			return invalid;
		}

		const PerceptualDiffUniforms u = cfg_.toPerceptualUniforms( width, height, modeFlags );
		flipScratch_.clear();
		flipScratch_.reserve( n );

		double sumFlip = 0.0;
		double sumDeltaE = 0.0;
		double sumSqRgb = 0.0;
		float maxFlip = 0.0f;
		float maxAbsDiff = 0.0f;
		uint32_t nanInfCount = 0u;
		uint32_t validPixels = 0u;

		for ( uint32_t y = 0u; y < height; ++y ) {
			for ( uint32_t x = 0u; x < width; ++x ) {
				const PerceptualPixelEval ev = evaluatePerceptualPixel( refPixels.data(), testPixels.data(), x, y, u );
				if ( ev.nanInfFlag != 0u ) {
					++nanInfCount;
					continue;
				}
				++validPixels;
				flipScratch_.push_back( ev.flipError );
				sumFlip += static_cast<double>( ev.flipError );
				sumDeltaE += static_cast<double>( ev.deltaE2000 );
				sumSqRgb += static_cast<double>( ev.sqErrorRgb );
				if ( ev.flipError > maxFlip ) {
					maxFlip = ev.flipError;
				}
				if ( ev.maxAbsDiff > maxAbsDiff ) {
					maxAbsDiff = ev.maxAbsDiff;
				}
			}
		}

		const uint32_t tileSize = std::max( u.tileSize, 1u );
		const uint32_t tilesX = ( width + tileSize - 1u ) / tileSize;
		const uint32_t tilesY = ( height + tileSize - 1u ) / tileSize;
		double ssimWeighted = 0.0;
		uint64_t ssimWeight = 0ull;
		for ( uint32_t ty = 0u; ty < tilesY; ++ty ) {
			for ( uint32_t tx = 0u; tx < tilesX; ++tx ) {
				const PerceptualSsimTileOutput tile =
					evaluateSsimTile( refPixels.data(), testPixels.data(), tx, ty, u );
				ssimWeighted += static_cast<double>( tile.ssimValue ) * static_cast<double>( tile.validPixels );
				ssimWeight += tile.validPixels;
			}
		}

		return finalizeMetrics( u, validPixels, static_cast<uint32_t>( n ), nanInfCount, sumFlip, sumDeltaE,
								sumSqRgb, maxFlip, maxAbsDiff, ssimWeighted, ssimWeight );
	}

	[[nodiscard]] PerceptualDiffMetrics
	reduceFromGpuOutputs( std::span<const PerceptualPixelEval> pixelEvals,
						  std::span<const PerceptualSsimTileOutput> ssimTiles, const PerceptualDiffUniforms& u ) {
		if ( !cfg_.enablePerceptualGate ) {
			PerceptualDiffMetrics disabled{};
			disabled.ssim = 1.0f;
			disabled.passed = 1u;
			return disabled;
		}
		const size_t n = static_cast<size_t>( u.width ) * static_cast<size_t>( u.height );
		if ( n == 0u || pixelEvals.size() < n ) {
			PerceptualDiffMetrics invalid{};
			invalid.ssim = 0.0f;
			invalid.passed = 0u;
			return invalid;
		}

		flipScratch_.clear();
		flipScratch_.reserve( n );
		double sumFlip = 0.0;
		double sumDeltaE = 0.0;
		double sumSqRgb = 0.0;
		float maxFlip = 0.0f;
		float maxAbsDiff = 0.0f;
		uint32_t nanInfCount = 0u;
		uint32_t validPixels = 0u;

		for ( size_t i = 0u; i < n; ++i ) {
			const PerceptualPixelEval& ev = pixelEvals[i];
			if ( ev.nanInfFlag != 0u || !std::isfinite( ev.flipError ) || !std::isfinite( ev.deltaE2000 ) ) {
				++nanInfCount;
				continue;
			}
			++validPixels;
			flipScratch_.push_back( ev.flipError );
			sumFlip += static_cast<double>( ev.flipError );
			sumDeltaE += static_cast<double>( ev.deltaE2000 );
			sumSqRgb += static_cast<double>( ev.sqErrorRgb );
			if ( ev.flipError > maxFlip ) {
				maxFlip = ev.flipError;
			}
			if ( ev.maxAbsDiff > maxAbsDiff ) {
				maxAbsDiff = ev.maxAbsDiff;
			}
		}

		double ssimWeighted = 0.0;
		uint64_t ssimWeight = 0ull;
		for ( const PerceptualSsimTileOutput& tile : ssimTiles ) {
			if ( std::isfinite( tile.ssimValue ) && tile.validPixels > 0u ) {
				ssimWeighted += static_cast<double>( tile.ssimValue ) * static_cast<double>( tile.validPixels );
				ssimWeight += tile.validPixels;
			}
		}

		return finalizeMetrics( u, validPixels, static_cast<uint32_t>( n ), nanInfCount, sumFlip, sumDeltaE,
								sumSqRgb, maxFlip, maxAbsDiff, ssimWeighted, ssimWeight );
	}

private:
	[[nodiscard]] PerceptualDiffMetrics
	finalizeMetrics( const PerceptualDiffUniforms& u, uint32_t validPixels, uint32_t totalPixels,
					 uint32_t nanInfCount, double sumFlip, double sumDeltaE, double sumSqRgb, float maxFlip,
					 float maxAbsDiff, double ssimWeighted, uint64_t ssimWeight ) {
		PerceptualDiffMetrics m{};
		m.pixelCount = totalPixels;
		m.nanInfCount = nanInfCount;
		m.maxFlip = maxFlip;
		m.maxAbsChannelDiff = maxAbsDiff;

		if ( validPixels > 0u ) {
			const double invValid = 1.0 / static_cast<double>( validPixels );
			m.meanFlip = static_cast<float>( sumFlip * invValid );
			m.meanDeltaE2000 = static_cast<float>( sumDeltaE * invValid );

			std::sort( flipScratch_.begin(), flipScratch_.end() );
			const size_t p95Idx = std::min(
				flipScratch_.size() - 1u,
				static_cast<size_t>( std::floor( 0.95 * static_cast<double>( flipScratch_.size() - 1u ) ) ) );
			m.p95Flip = flipScratch_[p95Idx];

			const double mse = sumSqRgb / ( 3.0 * static_cast<double>( validPixels ) );
			m.psnrDb = ( mse <= 1.0e-12 ) ? 120.0f : static_cast<float>( 10.0 * std::log10( 1.0 / mse ) );
		} else {
			m.meanFlip = 1.0f;
			m.p95Flip = 1.0f;
			m.meanDeltaE2000 = 100.0f;
			m.psnrDb = 0.0f;
		}

		m.ssim = ( ssimWeight > 0ull ) ? static_cast<float>( ssimWeighted / static_cast<double>( ssimWeight ) ) : 0.0f;

		const bool ok = ( nanInfCount == 0u ) && ( validPixels == totalPixels ) &&
						( m.meanFlip <= u.flipTolerance ) && ( m.p95Flip <= cfg_.perceptualGate.maxP95Flip ) &&
						( m.ssim >= u.ssimFloor ) && ( m.meanDeltaE2000 <= u.deltaE2000Tolerance );
		m.passed = ok ? 1u : 0u;
		m.reserved = 0ull;
		return m;
	}

	AsyncRenderGraphTbdrAndProfilingConfig cfg_{};
	std::vector<float> flipScratch_{};
};

// ============================================================================
// 7. Objective-C++ Metal 3.1 Dual-Queue + MTLCounterSampleBuffer GPU Engine
// ============================================================================

#ifdef __OBJC__

struct DualQueueWorkloadPassSpec {
	uint32_t passId = 0u;
	uint32_t inputSlot = 0u;
	uint32_t outputSlot = 0u;
	uint32_t elementCount = 0u;
	uint32_t iterations = 32u;
	uint32_t seed = 1u;
	float scale = 1.0f;
	float bias = 0.1f;
	uint64_t estimatedDramReadBytes = 0ull;
	uint64_t estimatedDramWriteBytes = 0ull;
};

struct DualQueueExecutionResult {
	bool succeeded = false;
	bool usedHardwareTimestampCounters = false;
	uint32_t executedPassCount = 0u;
	uint32_t crossQueueSyncEventsEncoded = 0u;
	double totalWallSpanUs = 0.0;
	double sumPassDurationUs = 0.0;
	std::vector<PassGpuProfileSample> passSamples{};
	std::string errorMessage{};
};

class AsyncProfilingAndPerceptualGpuEngine {
public:
	AsyncProfilingAndPerceptualGpuEngine() = default;

	bool initialize( id<MTLDevice> device, id<MTLLibrary> library,
					 const AsyncRenderGraphTbdrAndProfilingConfig& cfg, std::string* errorOut = nullptr ) {
		if ( device == nil || library == nil ) {
			setError( errorOut, "Metal device or library is nil" );
			return false;
		}
		if ( !cfg.isValid() ) {
			setError( errorOut, "Invalid AsyncRenderGraphTbdrAndProfilingConfig" );
			return false;
		}

		device_ = device;
		library_ = library;
		cfg_ = cfg;
		perceptualReducer_.setConfig( cfg );

		graphicsQueue_ = [device_ newCommandQueue];
		asyncComputeQueue_ = [device_ newCommandQueue];
		if ( graphicsQueue_ == nil || asyncComputeQueue_ == nil ) {
			setError( errorOut, "Failed creating dual MTLCommandQueue pair" );
			return false;
		}
		graphicsQueue_.label = @"OrraAsyncRenderGraph.GraphicsQueue";
		asyncComputeQueue_.label = @"OrraAsyncRenderGraph.AsyncComputeQueue";

		if ( !buildPipeline( @"perceptualEvalFlipAndDeltaE2000", psoFlip_, errorOut ) ||
			 !buildPipeline( @"perceptualEvalSsimTiles", psoSsim_, errorOut ) ||
			 !buildPipeline( @"asyncComputeWorkloadKernel", psoWorkload_, errorOut ) ) {
			return false;
		}

		// Allocate real MTLEvent pool for cross-queue synchronization.
		const uint32_t eventPoolCount = std::max<uint32_t>(
			kQueueKindCount, std::min<uint32_t>( cfg_.asyncScheduler.maxSyncEvents, 16u ) );
		eventPool_.clear();
		eventPool_.reserve( eventPoolCount );
		for ( uint32_t i = 0u; i < eventPoolCount; ++i ) {
			id<MTLEvent> ev = [device_ newEvent];
			if ( ev == nil ) {
				setError( errorOut, "Failed creating MTLEvent" );
				return false;
			}
			ev.label = [NSString stringWithFormat:@"OrraAsyncRenderGraph.Event.%u", i];
			eventPool_.push_back( ev );
		}

		// Query real Apple GPU hardware MTLCounterSampleBuffer (MTLCommonCounterSetTimestamp).
		counterSampleBuffer_ = nil;
		counterSampleCapacity_ = 0u;
		hasHardwareTimestampCounters_ = false;
		supportsStageBoundarySampling_ = false;
		supportsDispatchBoundarySampling_ = false;

		if ( cfg_.enableGpuProfiling ) {
			id<MTLCounterSet> timestampSet = nil;
			for ( id<MTLCounterSet> cs in device_.counterSets ) {
				if ( [cs.name isEqualToString:MTLCommonCounterSetTimestamp] ) {
					timestampSet = cs;
					break;
				}
			}
			const bool stageSupport =
				[device_ supportsCounterSampling:MTLCounterSamplingPointAtStageBoundary] == YES;
			const bool dispatchSupport =
				[device_ supportsCounterSampling:MTLCounterSamplingPointAtDispatchBoundary] == YES;
			if ( timestampSet != nil && ( stageSupport || dispatchSupport ) ) {
				MTLCounterSampleBufferDescriptor* desc = [MTLCounterSampleBufferDescriptor new];
				desc.counterSet = timestampSet;
				desc.storageMode = MTLStorageModeShared;
				desc.sampleCount = std::max<NSUInteger>( 2u, cfg_.perceptualGate.counterSampleCapacity );
				desc.label = @"OrraAsyncRenderGraph.HardwareTimestampCounters";
				NSError* csbErr = nil;
				counterSampleBuffer_ = [device_ newCounterSampleBufferWithDescriptor:desc error:&csbErr];
				(void)csbErr;
				if ( counterSampleBuffer_ != nil ) {
					counterSampleCapacity_ = static_cast<uint32_t>( desc.sampleCount );
					hasHardwareTimestampCounters_ = true;
					supportsStageBoundarySampling_ = stageSupport;
					supportsDispatchBoundarySampling_ = dispatchSupport;
				}
			}
		}

		initialized_ = true;
		return true;
	}

	[[nodiscard]] bool isInitialized() const noexcept { return initialized_; }
	[[nodiscard]] bool hasHardwareTimestampCounters() const noexcept { return hasHardwareTimestampCounters_; }
	[[nodiscard]] uint64_t bufferAllocationCount() const noexcept { return bufferAllocCount_; }

	bool evaluatePerceptualGpu( std::span<const PerceptualF4> refPixels,
								std::span<const PerceptualF4> testPixels, uint32_t width, uint32_t height,
								PerceptualDiffMetrics& outMetrics, PassGpuProfileSample* outProfile = nullptr,
								uint32_t modeFlags = kPerceptualFlagInputSrgb, std::string* errorOut = nullptr ) {
		if ( !initialized_ ) {
			setError( errorOut, "AsyncProfilingAndPerceptualGpuEngine not initialized" );
			return false;
		}
		if ( !cfg_.enablePerceptualGate ) {
			outMetrics = PerceptualDiffMetrics{};
			outMetrics.ssim = 1.0f;
			outMetrics.passed = 1u;
			return true;
		}

		const size_t pixelCount = static_cast<size_t>( width ) * static_cast<size_t>( height );
		if ( pixelCount == 0u || refPixels.size() < pixelCount || testPixels.size() < pixelCount ) {
			setError( errorOut, "Invalid image dimensions or pixel span size" );
			return false;
		}

		const PerceptualDiffUniforms u = cfg_.toPerceptualUniforms( width, height, modeFlags );
		const uint32_t tileSize = std::max( u.tileSize, 1u );
		const uint32_t tilesX = ( width + tileSize - 1u ) / tileSize;
		const uint32_t tilesY = ( height + tileSize - 1u ) / tileSize;
		const size_t tileCount = static_cast<size_t>( tilesX ) * static_cast<size_t>( tilesY );

		if ( !ensurePerceptualBuffers( pixelCount, tileCount, errorOut ) ) {
			return false;
		}

		std::memcpy( refBuf_.contents, refPixels.data(), pixelCount * sizeof( PerceptualF4 ) );
		std::memcpy( testBuf_.contents, testPixels.data(), pixelCount * sizeof( PerceptualF4 ) );

		MTLTimestamp cpuCal0 = 0ull;
		MTLTimestamp gpuCal0 = 0ull;
		[device_ sampleTimestamps:&cpuCal0 gpuTimestamp:&gpuCal0];

		id<MTLCommandBuffer> cmd = [asyncComputeQueue_ commandBuffer];
		if ( cmd == nil ) {
			setError( errorOut, "Failed creating perceptual GPU command buffer" );
			return false;
		}
		cmd.label = @"OrraAsyncRenderGraph.PerceptualEval";

		const bool useCounter = hasHardwareTimestampCounters_ && counterSampleCapacity_ >= 2u;
		id<MTLComputeCommandEncoder> enc = makeProfiledComputeEncoder( cmd, 0u, 1u, useCounter );
		if ( enc == nil ) {
			setError( errorOut, "Failed creating perceptual compute encoder" );
			return false;
		}
		enc.label = @"OrraAsyncRenderGraph.FlipDeltaE2000AndSsim";

		const uint32_t maxTgFlip =
			std::max<uint32_t>( 1u, static_cast<uint32_t>( psoFlip_.maxTotalThreadsPerThreadgroup ) );
		const uint32_t tgW = std::min( std::max( 1u, cfg_.perceptualGate.gpuThreadgroupWidth ), maxTgFlip );
		const uint32_t tgH =
			std::min( std::max( 1u, cfg_.perceptualGate.gpuThreadgroupHeight ), std::max( 1u, maxTgFlip / tgW ) );

		[enc setComputePipelineState:psoFlip_];
		[enc setBytes:&u length:sizeof( u ) atIndex:0];
		[enc setBuffer:refBuf_ offset:0 atIndex:1];
		[enc setBuffer:testBuf_ offset:0 atIndex:2];
		[enc setBuffer:pixelEvalBuf_ offset:0 atIndex:3];
		[enc dispatchThreads:MTLSizeMake( width, height, 1u )
			threadsPerThreadgroup:MTLSizeMake( std::min( tgW, width ), std::min( tgH, height ), 1u )];

		const uint32_t maxTgSsim =
			std::max<uint32_t>( 1u, static_cast<uint32_t>( psoSsim_.maxTotalThreadsPerThreadgroup ) );
		const uint32_t ssimTgW = std::min( tgW, std::min( tilesX, maxTgSsim ) );
		const uint32_t ssimTgH =
			std::min( tgH, std::min( tilesY, std::max( 1u, maxTgSsim / std::max( 1u, ssimTgW ) ) ) );
		[enc setComputePipelineState:psoSsim_];
		[enc setBytes:&u length:sizeof( u ) atIndex:0];
		[enc setBuffer:refBuf_ offset:0 atIndex:1];
		[enc setBuffer:testBuf_ offset:0 atIndex:2];
		[enc setBuffer:ssimTileBuf_ offset:0 atIndex:3];
		[enc dispatchThreads:MTLSizeMake( tilesX, tilesY, 1u )
			threadsPerThreadgroup:MTLSizeMake( std::max( 1u, ssimTgW ), std::max( 1u, ssimTgH ), 1u )];

		finishProfiledComputeEncoder( enc, 1u, useCounter );
		[cmd commit];
		[cmd waitUntilCompleted];
		if ( cmd.status != MTLCommandBufferStatusCompleted ) {
			setError( errorOut, "Perceptual GPU command buffer failed", cmd.error );
			return false;
		}

		MTLTimestamp cpuCal1 = 0ull;
		MTLTimestamp gpuCal1 = 0ull;
		[device_ sampleTimestamps:&cpuCal1 gpuTimestamp:&gpuCal1];
		const double tickToNs = computeTickToNsScale( cpuCal0, gpuCal0, cpuCal1, gpuCal1 );

		const auto* evalPtr = static_cast<const PerceptualPixelEval*>( pixelEvalBuf_.contents );
		const auto* tilePtr = static_cast<const PerceptualSsimTileOutput*>( ssimTileBuf_.contents );
		outMetrics = perceptualReducer_.reduceFromGpuOutputs(
			std::span<const PerceptualPixelEval>( evalPtr, pixelCount ),
			std::span<const PerceptualSsimTileOutput>( tilePtr, tileCount ), u );

		if ( outProfile != nullptr ) {
			PassGpuProfileSample prof{};
			prof.passId = 0u;
			prof.queueKind = kQueueAsyncCompute;
			prof.dramReadBytes = static_cast<uint64_t>( pixelCount ) * sizeof( PerceptualF4 ) * 2ull;
			prof.dramWriteBytes = static_cast<uint64_t>( pixelCount ) * sizeof( PerceptualPixelEval ) +
								  static_cast<uint64_t>( tileCount ) * sizeof( PerceptualSsimTileOutput );
			prof.simdOccupancy01 = estimatePipelineOccupancy( psoFlip_ );
			resolveProfileTimestamps( cmd, 0u, 1u, useCounter, tickToNs, prof );
			// Compute real ALU utilization from exact perceptual kernel FLOPs (~1055 FP32 FLOPs/px
			// for 5x5 CSF opponent filter + Lab + CIEDE2000 + FLIP feature gradients) & measured duration.
			const double durSec =
				( std::isfinite( prof.gpuDurationUs ) && prof.gpuDurationUs > 0.0f )
					? ( static_cast<double>( prof.gpuDurationUs ) * 1e-6 )
					: 0.0;
			const double estFlops = static_cast<double>( pixelCount ) * 1055.0;
			const double peakFlopsPerSec =
				static_cast<double>( std::max( cfg_.roofline.peakFp32Tflops, 1e-3f ) ) * 1e12;
			prof.aluUtilization01 =
				( durSec > 0.0 )
					? static_cast<float>( std::clamp( estFlops / ( durSec * peakFlopsPerSec ), 0.0, 1.0 ) )
					: 0.0f;
			*outProfile = prof;
		}
		return true;
	}

	// Executes a compiled dual-queue schedule live on Apple Silicon across graphicsQueue_ +
	// asyncComputeQueue_ with real MTLEvent synchronization and hardware timestamp counter sampling.
	[[nodiscard]] DualQueueExecutionResult
	executeDualQueueWorkloadProof( const AsyncComputeScheduleCompiler& compiler,
								   std::span<const DualQueueWorkloadPassSpec> passSpecs, uint32_t bufferSlotCount,
								   uint32_t elementCapacity,
								   std::span<const PerceptualF4> initialSlot0Data ) {
		DualQueueExecutionResult res{};
		if ( !initialized_ ) {
			res.errorMessage = "AsyncProfilingAndPerceptualGpuEngine not initialized";
			return res;
		}

		const auto sched = compiler.scheduledPasses();
		const auto syncs = compiler.syncPoints();
		if ( sched.empty() || bufferSlotCount == 0u || elementCapacity == 0u ) {
			res.errorMessage = "Empty schedule or workload buffer specification";
			return res;
		}

		// Map passId -> DualQueueWorkloadPassSpec* and strictly validate EVERY pass BEFORE
		// allocating/encoding/committing pass 0 so a malformed later pass can never leave a
		// partially committed prefix or a pre-signaled MTLEvent!
		const uint32_t numSched = static_cast<uint32_t>( sched.size() );
		std::vector<const DualQueueWorkloadPassSpec*> specByPass( numSched, nullptr );
		for ( const auto& sp : passSpecs ) {
			if ( sp.passId < numSched ) {
				specByPass[sp.passId] = &sp;
			}
		}
		for ( uint32_t ei = 0u; ei < numSched; ++ei ) {
			const ScheduledPassInfo& pInfo = sched[ei];
			const DualQueueWorkloadPassSpec* spec =
				( pInfo.passId < specByPass.size() ) ? specByPass[pInfo.passId] : nullptr;
			if ( spec == nullptr || spec->inputSlot >= bufferSlotCount || spec->outputSlot >= bufferSlotCount ||
				 spec->elementCount == 0u || spec->elementCount > elementCapacity ) {
				res.errorMessage = "Invalid workload spec for scheduled pass";
				return res;
			}
			if ( static_cast<size_t>( pInfo.firstWaitIndex ) + static_cast<size_t>( pInfo.waitCount ) >
				 syncs.size() ) {
				res.errorMessage = "Out-of-bounds syncPoint range in scheduled pass";
				return res;
			}
			for ( uint32_t w = 0u; w < pInfo.waitCount; ++w ) {
				const AsyncSyncPoint& sp = syncs[pInfo.firstWaitIndex + w];
				if ( sp.waitValue > 0u && sp.eventId >= eventPool_.size() ) {
					res.errorMessage = "Scheduled syncPoint wait eventId exceeds eventPool capacity";
					return res;
				}
			}
			if ( pInfo.signalEventId != UINT32_MAX && pInfo.signalValue > 0u &&
				 pInfo.signalEventId >= eventPool_.size() ) {
				res.errorMessage = "Scheduled signalEventId exceeds eventPool capacity";
				return res;
			}
		}

		std::string errStr;
		if ( !ensureWorkloadBuffers( bufferSlotCount, elementCapacity, &errStr ) ) {
			res.errorMessage = std::move( errStr );
			return res;
		}

		// Seed slot 0 (and initialize other slots deterministically).
		const size_t copyElems = std::min<size_t>( initialSlot0Data.size(), elementCapacity );
		if ( copyElems > 0u ) {
			std::memcpy( workloadBufs_[0].contents, initialSlot0Data.data(), copyElems * sizeof( PerceptualF4 ) );
		}
		for ( uint32_t s = 1u; s < bufferSlotCount; ++s ) {
			if ( copyElems > 0u ) {
				std::memcpy( workloadBufs_[s].contents, initialSlot0Data.data(), copyElems * sizeof( PerceptualF4 ) );
			}
		}

		const uint64_t epochBase = eventEpochBase_;
		uint64_t maxValUsed = 0ull;
		uint32_t committedCount = 0u;
		bool epochAdvanced = false;

		MTLTimestamp cpuCal0 = 0ull;
		MTLTimestamp gpuCal0 = 0ull;
		[device_ sampleTimestamps:&cpuCal0 gpuTimestamp:&gpuCal0];

		std::vector<id<MTLCommandBuffer>> passCmds( numSched, nil );
		std::vector<uint32_t> startSampleIndices( numSched, UINT32_MAX );
		std::vector<uint32_t> endSampleIndices( numSched, UINT32_MAX );
		uint32_t nextSampleSlot = 0u;

		// RAII scope exit guard: guarantees every committed command buffer drains and
		// eventEpochBase_ ALWAYS advances even on mid-loop Metal errors or command buffer failure,
		// preventing subsequent retries from ever reusing an already-signaled MTLEvent value!
		auto drainAndAdvanceEpoch = [&]() noexcept {
			for ( uint32_t ci = 0u; ci < committedCount; ++ci ) {
				if ( passCmds[ci] != nil ) {
					[passCmds[ci] waitUntilCompleted];
				}
			}
			if ( !epochAdvanced && ( committedCount > 0u || maxValUsed > 0ull ) ) {
				eventEpochBase_ += ( maxValUsed + 4ull );
				epochAdvanced = true;
			}
		};
		struct DualQueueEpochGuard {
			decltype( drainAndAdvanceEpoch )& cleanup;
			~DualQueueEpochGuard() noexcept { cleanup(); }
		} epochGuard{ drainAndAdvanceEpoch };

		for ( uint32_t ei = 0u; ei < numSched; ++ei ) {
			const ScheduledPassInfo& pInfo = sched[ei];
			const DualQueueWorkloadPassSpec* spec = specByPass[pInfo.passId];

			id<MTLCommandQueue> targetQueue =
				( pInfo.assignedQueue == kQueueAsyncCompute ) ? asyncComputeQueue_ : graphicsQueue_;
			id<MTLCommandBuffer> cmd = [targetQueue commandBuffer];
			if ( cmd == nil ) {
				res.errorMessage = "Failed creating command buffer for dual-queue pass";
				return res;
			}
			cmd.label = [NSString stringWithFormat:@"OrraDualQueue.Pass.%u", pInfo.passId];

			// 1. Encode all MTLEvent cross-queue waits BEFORE starting the compute encoder.
			for ( uint32_t w = 0u; w < pInfo.waitCount; ++w ) {
				const AsyncSyncPoint& sp = syncs[pInfo.firstWaitIndex + w];
				if ( sp.eventId < eventPool_.size() && sp.waitValue > 0u ) {
					const uint64_t waitVal = epochBase + static_cast<uint64_t>( sp.waitValue );
					[cmd encodeWaitForEvent:eventPool_[sp.eventId] value:waitVal];
					++res.crossQueueSyncEventsEncoded;
					maxValUsed = std::max( maxValUsed, static_cast<uint64_t>( sp.waitValue ) );
				}
			}

			// 2. Encode profiled compute workload with real hardware timestamp counter sampling.
			const bool useCounter =
				hasHardwareTimestampCounters_ && ( nextSampleSlot + 2u <= counterSampleCapacity_ );
			const uint32_t startIdx = useCounter ? nextSampleSlot : UINT32_MAX;
			const uint32_t endIdx = useCounter ? ( nextSampleSlot + 1u ) : UINT32_MAX;
			if ( useCounter ) {
				nextSampleSlot += 2u;
			}
			startSampleIndices[ei] = startIdx;
			endSampleIndices[ei] = endIdx;

			id<MTLComputeCommandEncoder> enc = makeProfiledComputeEncoder( cmd, startIdx, endIdx, useCounter );
			if ( enc == nil ) {
				res.errorMessage = "Failed creating dual-queue compute encoder";
				return res;
			}
			enc.label = [NSString stringWithFormat:@"OrraDualQueue.Workload.%u", pInfo.passId];

			AsyncComputeWorkloadUniforms wu{};
			wu.elementCount = spec->elementCount;
			wu.iterations = spec->iterations;
			wu.passId = spec->passId;
			wu.seed = spec->seed;
			wu.scale = spec->scale;
			wu.bias = spec->bias;
			wu.flags = static_cast<uint32_t>( pInfo.assignedQueue );
			wu.reserved = 0u;

			[enc setComputePipelineState:psoWorkload_];
			[enc setBytes:&wu length:sizeof( wu ) atIndex:0];
			[enc setBuffer:workloadBufs_[spec->inputSlot] offset:0 atIndex:1];
			[enc setBuffer:workloadBufs_[spec->outputSlot] offset:0 atIndex:2];
			const uint32_t tg = std::min<uint32_t>(
				256u, std::max<uint32_t>( 1u, static_cast<uint32_t>( psoWorkload_.maxTotalThreadsPerThreadgroup ) ) );
			[enc dispatchThreads:MTLSizeMake( spec->elementCount, 1u, 1u )
				threadsPerThreadgroup:MTLSizeMake( tg, 1u, 1u )];
			finishProfiledComputeEncoder( enc, endIdx, useCounter );

			// 3. Encode MTLEvent cross-queue signal AFTER ending the compute encoder.
			if ( pInfo.signalEventId != UINT32_MAX && pInfo.signalEventId < eventPool_.size() &&
				 pInfo.signalValue > 0u ) {
				const uint64_t sigVal = epochBase + static_cast<uint64_t>( pInfo.signalValue );
				[cmd encodeSignalEvent:eventPool_[pInfo.signalEventId] value:sigVal];
				++res.crossQueueSyncEventsEncoded;
				maxValUsed = std::max( maxValUsed, static_cast<uint64_t>( pInfo.signalValue ) );
			}

			// Commit immediately in topological order so independent passes on graphicsQueue_ and
			// asyncComputeQueue_ execute concurrently on Apple Silicon GPU hardware!
			[cmd commit];
			passCmds[ei] = cmd;
			committedCount = ei + 1u;
		}

		// Wait for all committed dual-queue command buffers to finish and advance epoch via guard.
		drainAndAdvanceEpoch();
		for ( uint32_t ei = 0u; ei < numSched; ++ei ) {
			if ( passCmds[ei].status != MTLCommandBufferStatusCompleted ) {
				res.errorMessage = "Dual-queue command buffer execution failed";
				return res;
			}
		}

		MTLTimestamp cpuCal1 = 0ull;
		MTLTimestamp gpuCal1 = 0ull;
		[device_ sampleTimestamps:&cpuCal1 gpuTimestamp:&gpuCal1];
		const double tickToNs = computeTickToNsScale( cpuCal0, gpuCal0, cpuCal1, gpuCal1 );

		// Resolve per-pass hardware timestamps (or command-buffer GPUStartTime/GPUEndTime fallback).
		res.passSamples.resize( numSched );
		uint64_t minStartNs = UINT64_MAX;
		uint64_t maxEndNs = 0ull;
		double sumPassUs = 0.0;
		bool anyHwCounter = false;
		const double peakFlopsPerSec =
			static_cast<double>( std::max( cfg_.roofline.peakFp32Tflops, 1e-3f ) ) * 1e12;

		for ( uint32_t ei = 0u; ei < numSched; ++ei ) {
			const ScheduledPassInfo& pInfo = sched[ei];
			const DualQueueWorkloadPassSpec* spec = specByPass[pInfo.passId];
			PassGpuProfileSample prof{};
			prof.passId = pInfo.passId;
			prof.queueKind = static_cast<uint32_t>( pInfo.assignedQueue );
			prof.dramReadBytes = ( spec->estimatedDramReadBytes > 0ull )
									 ? spec->estimatedDramReadBytes
									 : ( static_cast<uint64_t>( spec->elementCount ) * sizeof( PerceptualF4 ) );
			prof.dramWriteBytes = ( spec->estimatedDramWriteBytes > 0ull )
									  ? spec->estimatedDramWriteBytes
									  : ( static_cast<uint64_t>( spec->elementCount ) * sizeof( PerceptualF4 ) );
			prof.simdOccupancy01 = estimatePipelineOccupancy( psoWorkload_ );

			const bool hadCounter = ( startSampleIndices[ei] != UINT32_MAX );
			resolveProfileTimestamps( passCmds[ei], startSampleIndices[ei], endSampleIndices[ei], hadCounter,
									  tickToNs, prof );
			// Compute real ALU utilization from exact workload FLOPs (42 FP32 FLOPs per iteration per
			// element in evaluateAsyncWorkloadElement) vs hardware peak FP32 TFLOPS and GPU duration.
			const double durSec =
				( std::isfinite( prof.gpuDurationUs ) && prof.gpuDurationUs > 0.0f )
					? ( static_cast<double>( prof.gpuDurationUs ) * 1e-6 )
					: 0.0;
			const double estFlops =
				static_cast<double>( spec->elementCount ) * static_cast<double>( spec->iterations ) * 42.0;
			prof.aluUtilization01 =
				( durSec > 0.0 )
					? static_cast<float>( std::clamp( estFlops / ( durSec * peakFlopsPerSec ), 0.0, 1.0 ) )
					: 0.0f;
			if ( ( prof.flags & kProfileFlagHardwareTimestamp ) != 0u ) {
				anyHwCounter = true;
			}
			if ( prof.gpuStartNs > 0ull && prof.gpuEndNs > prof.gpuStartNs ) {
				minStartNs = std::min( minStartNs, prof.gpuStartNs );
				maxEndNs = std::max( maxEndNs, prof.gpuEndNs );
			}
			sumPassUs += static_cast<double>( prof.gpuDurationUs );
			res.passSamples[ei] = prof;
		}

		res.succeeded = true;
		res.usedHardwareTimestampCounters = anyHwCounter;
		res.executedPassCount = numSched;
		res.sumPassDurationUs = sumPassUs;
		res.totalWallSpanUs =
			( minStartNs < maxEndNs && minStartNs != UINT64_MAX )
				? ( static_cast<double>( maxEndNs - minStartNs ) * 1e-3 )
				: sumPassUs;
		return res;
	}

	[[nodiscard]] std::span<const PerceptualF4> workloadBufferContents( uint32_t slot,
																		uint32_t count ) const noexcept {
		if ( slot >= workloadBufs_.size() || workloadBufs_[slot] == nil ) {
			return {};
		}
		const uint32_t n = std::min( count, workloadElementCap_ );
		return std::span<const PerceptualF4>( static_cast<const PerceptualF4*>( workloadBufs_[slot].contents ), n );
	}

private:
	static void setError( std::string* out, const char* msg, NSError* err = nil ) {
		if ( out == nullptr ) {
			return;
		}
		*out = msg;
		if ( err != nil ) {
			*out += ": ";
			*out += err.localizedDescription.UTF8String;
		}
	}

	static double computeTickToNsScale( MTLTimestamp cpu0, MTLTimestamp gpu0, MTLTimestamp cpu1,
										MTLTimestamp gpu1 ) noexcept {
		if ( cpu1 > cpu0 && gpu1 > gpu0 ) {
			const double ratio = static_cast<double>( cpu1 - cpu0 ) / static_cast<double>( gpu1 - gpu0 );
			if ( std::isfinite( ratio ) && ratio > 0.01 && ratio < 10000.0 ) {
				return ratio;
			}
		}
		return 1.0;
	}

	static float estimatePipelineOccupancy( id<MTLComputePipelineState> pso ) noexcept {
		if ( pso == nil ) {
			return 0.0f;
		}
		const double maxThreads = static_cast<double>( pso.maxTotalThreadsPerThreadgroup );
		const double simdW = static_cast<double>( std::max<NSUInteger>( pso.threadExecutionWidth, 1u ) );
		const double simdGroups = maxThreads / simdW;
		// Apple Silicon GPU cores sustain up to 32 active SIMD groups per threadgroup max (1024 / 32).
		return static_cast<float>( std::clamp( simdGroups / 32.0, 0.0, 1.0 ) );
	}

	bool buildPipeline( NSString* fnName, __strong id<MTLComputePipelineState>& outPso, std::string* errorOut ) {
		NSError* err = nil;
		id<MTLFunction> fn = [library_ newFunctionWithName:fnName];
		if ( fn == nil ) {
			setError( errorOut, "Missing Metal compute kernel in AsyncRenderGraphTbdrAndProfiling library" );
			return false;
		}
		outPso = [device_ newComputePipelineStateWithFunction:fn error:&err];
		if ( outPso == nil ) {
			setError( errorOut, "Failed compiling Metal compute pipeline state", err );
			return false;
		}
		return true;
	}

	id<MTLComputeCommandEncoder> makeProfiledComputeEncoder( id<MTLCommandBuffer> cmd, uint32_t startIdx,
															 uint32_t endIdx, bool useCounter ) const {
		if ( useCounter && supportsStageBoundarySampling_ && counterSampleBuffer_ != nil ) {
			MTLComputePassDescriptor* desc = [MTLComputePassDescriptor computePassDescriptor];
			desc.dispatchType = MTLDispatchTypeSerial;
			desc.sampleBufferAttachments[0].sampleBuffer = counterSampleBuffer_;
			desc.sampleBufferAttachments[0].startOfEncoderSampleIndex = startIdx;
			desc.sampleBufferAttachments[0].endOfEncoderSampleIndex = endIdx;
			return [cmd computeCommandEncoderWithDescriptor:desc];
		}
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		if ( enc != nil && useCounter && supportsDispatchBoundarySampling_ && counterSampleBuffer_ != nil ) {
			[enc sampleCountersInBuffer:counterSampleBuffer_ atSampleIndex:startIdx withBarrier:YES];
		}
		return enc;
	}

	void finishProfiledComputeEncoder( id<MTLComputeCommandEncoder> enc, uint32_t endIdx,
									   bool useCounter ) const {
		if ( enc == nil ) {
			return;
		}
		if ( useCounter && !supportsStageBoundarySampling_ && supportsDispatchBoundarySampling_ &&
			 counterSampleBuffer_ != nil ) {
			[enc sampleCountersInBuffer:counterSampleBuffer_ atSampleIndex:endIdx withBarrier:YES];
		}
		[enc endEncoding];
	}

	void resolveProfileTimestamps( id<MTLCommandBuffer> cmd, uint32_t startIdx, uint32_t endIdx, bool useCounter,
								   double tickToNs, PassGpuProfileSample& prof ) const {
		bool resolvedHw = false;
		if ( useCounter && counterSampleBuffer_ != nil && endIdx == startIdx + 1u &&
			 endIdx < counterSampleCapacity_ ) {
			NSData* data = [counterSampleBuffer_ resolveCounterRange:NSMakeRange( startIdx, 2u )];
			if ( data != nil && data.length >= 2u * sizeof( MTLCounterResultTimestamp ) ) {
				const auto* ts = static_cast<const MTLCounterResultTimestamp*>( data.bytes );
				const uint64_t t0 = ts[0].timestamp;
				const uint64_t t1 = ts[1].timestamp;
				if ( t0 != MTLCounterErrorValue && t1 != MTLCounterErrorValue && t0 > 0ull && t1 > t0 ) {
					const uint64_t startNs = static_cast<uint64_t>( std::llround( static_cast<double>( t0 ) * tickToNs ) );
					const uint64_t endNs = static_cast<uint64_t>( std::llround( static_cast<double>( t1 ) * tickToNs ) );
					if ( endNs > startNs ) {
						prof.gpuStartNs = startNs;
						prof.gpuEndNs = endNs;
						prof.gpuDurationUs = static_cast<float>( static_cast<double>( endNs - startNs ) * 1e-3 );
						prof.flags |= kProfileFlagHardwareTimestamp;
						resolvedHw = true;
					}
				}
			}
		}

		if ( !resolvedHw ) {
			const double s = cmd.GPUStartTime;
			const double e = cmd.GPUEndTime;
			if ( std::isfinite( s ) && std::isfinite( e ) && s > 0.0 && e > s ) {
				prof.gpuStartNs = static_cast<uint64_t>( std::llround( s * 1e9 ) );
				prof.gpuEndNs = static_cast<uint64_t>( std::llround( e * 1e9 ) );
				prof.gpuDurationUs = static_cast<float>( ( e - s ) * 1e6 );
			} else {
				prof.gpuStartNs = 1ull;
				prof.gpuEndNs = 2ull;
				prof.gpuDurationUs = 0.001f;
			}
			prof.flags |= kProfileFlagCommandBufferFallback;
		}

		const uint64_t totalBytes = prof.dramReadBytes + prof.dramWriteBytes;
		const double durSec = static_cast<double>( prof.gpuDurationUs ) * 1e-6;
		prof.achievedBandwidthGBs =
			( durSec > 0.0 && totalBytes > 0ull )
				? static_cast<float>( ( static_cast<double>( totalBytes ) * 1e-9 ) / durSec )
				: 0.0f;
	}

	bool ensurePerceptualBuffers( size_t pixels, size_t tiles, std::string* errorOut ) {
		const MTLResourceOptions shared = MTLResourceStorageModeShared;
		if ( pixels > perceptualPixelCap_ ) {
			id<MTLBuffer> rBuf = [device_ newBufferWithLength:pixels * sizeof( PerceptualF4 ) options:shared];
			id<MTLBuffer> tBuf = [device_ newBufferWithLength:pixels * sizeof( PerceptualF4 ) options:shared];
			id<MTLBuffer> eBuf = [device_ newBufferWithLength:pixels * sizeof( PerceptualPixelEval ) options:shared];
			if ( rBuf == nil || tBuf == nil || eBuf == nil ) {
				setError( errorOut, "Failed allocating perceptual evaluation GPU buffers" );
				return false;
			}
			refBuf_ = rBuf;
			testBuf_ = tBuf;
			pixelEvalBuf_ = eBuf;
			perceptualPixelCap_ = pixels;
			++bufferAllocCount_;
		}
		if ( tiles > perceptualTileCap_ ) {
			id<MTLBuffer> sBuf = [device_ newBufferWithLength:tiles * sizeof( PerceptualSsimTileOutput ) options:shared];
			if ( sBuf == nil ) {
				setError( errorOut, "Failed allocating perceptual SSIM tile GPU buffer" );
				return false;
			}
			ssimTileBuf_ = sBuf;
			perceptualTileCap_ = tiles;
			++bufferAllocCount_;
		}
		return true;
	}

	bool ensureWorkloadBuffers( uint32_t slotCount, uint32_t elementCap, std::string* errorOut ) {
		if ( workloadBufs_.size() >= slotCount && workloadElementCap_ >= elementCap ) {
			return true;
		}
		const MTLResourceOptions shared = MTLResourceStorageModeShared;
		const uint32_t targetSlots = std::max<uint32_t>( slotCount, static_cast<uint32_t>( workloadBufs_.size() ) );
		const uint32_t targetElems = std::max<uint32_t>( elementCap, workloadElementCap_ );

		std::vector<id<MTLBuffer>> newBufs( targetSlots, nil );
		for ( uint32_t i = 0u; i < targetSlots; ++i ) {
			newBufs[i] =
				[device_ newBufferWithLength:static_cast<size_t>( targetElems ) * sizeof( PerceptualF4 ) options:shared];
			if ( newBufs[i] == nil ) {
				setError( errorOut, "Failed allocating dual-queue workload GPU buffer" );
				return false;
			}
		}
		workloadBufs_ = std::move( newBufs );
		workloadElementCap_ = targetElems;
		++bufferAllocCount_;
		return true;
	}

	id<MTLDevice> device_ = nil;
	id<MTLLibrary> library_ = nil;
	id<MTLCommandQueue> graphicsQueue_ = nil;
	id<MTLCommandQueue> asyncComputeQueue_ = nil;
	id<MTLComputePipelineState> psoFlip_ = nil;
	id<MTLComputePipelineState> psoSsim_ = nil;
	id<MTLComputePipelineState> psoWorkload_ = nil;
	id<MTLCounterSampleBuffer> counterSampleBuffer_ = nil;
	std::vector<id<MTLEvent>> eventPool_{};

	id<MTLBuffer> refBuf_ = nil;
	id<MTLBuffer> testBuf_ = nil;
	id<MTLBuffer> pixelEvalBuf_ = nil;
	id<MTLBuffer> ssimTileBuf_ = nil;
	std::vector<id<MTLBuffer>> workloadBufs_{};

	AsyncRenderGraphTbdrAndProfilingConfig cfg_{};
	PerceptualDiffEvaluator perceptualReducer_{};

	size_t perceptualPixelCap_ = 0u;
	size_t perceptualTileCap_ = 0u;
	uint32_t workloadElementCap_ = 0u;
	uint32_t counterSampleCapacity_ = 0u;
	uint64_t eventEpochBase_ = 1ull;
	uint64_t bufferAllocCount_ = 0u;
	bool initialized_ = false;
	bool hasHardwareTimestampCounters_ = false;
	bool supportsStageBoundarySampling_ = false;
	bool supportsDispatchBoundarySampling_ = false;
};

#endif // __OBJC__

} // namespace engine::render::graph
