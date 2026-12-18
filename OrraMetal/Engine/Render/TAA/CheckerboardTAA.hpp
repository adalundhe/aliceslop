#pragma once

#include "Engine/Core/Config.hpp"
#include "Engine/Render/Graph/RenderGraph.hpp"
#include "Engine/Render/TAA/CheckerboardTAA.h"
#include "Engine/Render/Visuals/FilmSurface.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <initializer_list>
#include <string>
#include <vector>

#ifdef __OBJC__
#include "Engine/Render/Reflections/HiZPyramid.hpp"
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#endif

namespace engine::render::taa {

// ============================================================================
// Default Configuration Builders
// ============================================================================
// Bind the width from the same AaaShadingModels configuration as direct light.
// This simple G-buffer has fractional water cover, without per-species thickness.
inline Float4 hiZSkyFilm( Float3 zenith,
						  float liquidFilmRoughness = visuals::kAaaLiquidFilmRoughness ) noexcept {
	return simd_make_float4( zenith, liquidFilmRoughness );
}

inline constexpr float kDrsMinAlpha = 0.01f;
inline constexpr float kDrsDefaultAdaptiveLimit = 0.16f;

inline DrsConfig defaultDrsConfig( float targetFrameMs = 13.5f ) noexcept {
	DrsConfig cfg{};
	cfg.targetFrameMs = targetFrameMs;
	cfg.minScale = 0.667f; // ~2560 / 3840 (1440p horizontal)
	cfg.maxScale = 1.0f;   // Full 4K checkerboard
	cfg.emaAlpha = 0.25f;
	cfg.downstepRate = 0.055f; // Fast downward defense against combat spikes
	cfg.upstepRate = 0.015f;   // Smooth steady upward recovery
	cfg.downThresholdRatio = 1.02f;
	cfg.upThresholdRatio = 0.85f;
	cfg.pidKp = 0.14f;
	cfg.pidKi = 0.012f;
	cfg.pidKd = 0.35f;
	cfg.spikeBypassRatio = 1.30f;
	cfg.upHysteresisFrames = 8u;
	cfg.downHysteresisFrames = 2u;
	cfg.alignmentMultiple = 16u;
	cfg.scaleVertical = 0u; // Horizontal-only Decima DRS scaling by default
	return cfg;
}

struct CheckerboardTaaConfig {
	DrsConfig drs = defaultDrsConfig();
	float disocclusionDepthThresh = 0.025f;
	float velocityRejectionScale = 0.15f;
	float sharpness = 0.25f;
	float exposure = 1.0f;
	float filmGrainStrength = 0.012f;
	float historyBlendMin = 0.05f;
	float historyBlendMax = 0.97f;
	float varianceGamma = 1.25f;
	float nearPlaneCm = 2.0f;
	float farPlaneCm = 100000.0f;
	// Budget for predictive downscaling. The configured base step always
	// applies, even if it alone reaches the limit. Host-only, outside the GPU ABI.
	float adaptiveDownstepLimit = kDrsDefaultAdaptiveLimit;

	[[nodiscard]] static engine::core::ConfigResult<CheckerboardTaaConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		CheckerboardTaaConfig cfg{};
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		r.requireObject( "drs", [&]( engine::core::ConfigReader& d ) {
			cfg.drs.targetFrameMs = d.requireFloat( "target_frame_ms", 1.f, 100.f );
			cfg.drs.minScale = d.requireFloat( "min_scale", 0.25f, 1.f );
			cfg.drs.maxScale = d.requireFloat( "max_scale", 0.25f, 1.f );
			if ( cfg.drs.minScale > cfg.drs.maxScale )
				d.fail( engine::core::ConfigErrorCode::RangeViolation, "max_scale",
						"must be at least min_scale" );
			cfg.drs.emaAlpha = d.requireFloat( "ema_alpha", kDrsMinAlpha, 1.f );
			if ( obj.find( "drs" )->asObject().contains( "adaptive_downstep_limit" ) )
				cfg.adaptiveDownstepLimit = d.requireFloat( "adaptive_downstep_limit", 0.f, 1.f );
			cfg.drs.downstepRate = d.requireFloat( "downstep_rate", 0.001f, 0.5f );
			cfg.drs.upstepRate = d.requireFloat( "upstep_rate", 0.001f, 0.5f );
			cfg.drs.downThresholdRatio = d.requireFloat( "down_threshold_ratio", 0.5f, 2.f );
			cfg.drs.upThresholdRatio = d.requireFloat( "up_threshold_ratio", 0.1f, 1.5f );
			cfg.drs.pidKp = d.requireFloat( "pid_kp", 0.f, 4.f );
			cfg.drs.pidKi = d.requireFloat( "pid_ki", 0.f, 4.f );
			cfg.drs.pidKd = d.requireFloat( "pid_kd", 0.f, 4.f );
			cfg.drs.spikeBypassRatio = d.requireFloat( "spike_bypass_ratio", 1.f, 5.f );
			cfg.drs.upHysteresisFrames = d.requireUint( "up_hysteresis_frames", 0u, 240u );
			cfg.drs.downHysteresisFrames = d.requireUint( "down_hysteresis_frames", 0u, 120u );
			cfg.drs.alignmentMultiple = d.requireUint( "alignment_multiple", 2u, 128u );
			cfg.drs.scaleVertical = d.requireBool( "scale_vertical" ) ? 1u : 0u;
		} );
		cfg.disocclusionDepthThresh = r.requireFloat( "disocclusion_depth_thresh", 0.f, 1.f );
		cfg.velocityRejectionScale = r.requireFloat( "velocity_rejection_scale", 0.f, 4.f );
		cfg.sharpness = r.requireFloat( "sharpness", 0.f, 2.f );
		cfg.exposure = r.requireFloat( "exposure", 0.01f, 64.f );
		cfg.filmGrainStrength = r.requireFloat( "film_grain_strength", 0.f, 0.5f );
		cfg.historyBlendMin = r.requireFloat( "history_blend_min", 0.f, 1.f );
		cfg.historyBlendMax = r.requireFloat( "history_blend_max", 0.f, 1.f );
		cfg.varianceGamma = r.requireFloat( "variance_gamma", 0.25f, 4.f );
		cfg.nearPlaneCm = r.requireFloat( "near_plane_cm", 0.1f, 1000.f );
		cfg.farPlaneCm = r.requireFloat( "far_plane_cm", 100.f, 1e8f );
		if ( auto status = r.finishStrict(); !status )
			return engine::core::configErr<CheckerboardTaaConfig>( std::move( status ).error() );
		return engine::core::configOk<CheckerboardTaaConfig>( cfg );
	}
};

inline CheckerboardUniforms buildCheckerboardUniforms( const CheckerboardTaaConfig& cfg, uint32_t displayW,
													   uint32_t displayH, uint32_t internalW,
													   uint32_t internalH, uint32_t prevInternalW,
													   uint32_t prevInternalH, uint32_t frameParity,
													   uint32_t frameIndex, bool historyValid ) noexcept {
	CheckerboardUniforms u{};
	u.displayW = displayW;
	u.displayH = displayH;
	u.internalW = internalW;
	u.internalH = internalH;
	u.prevInternalW = prevInternalW;
	u.prevInternalH = prevInternalH;
	u.cbW = internalW / 2u;
	u.cbH = internalH;
	u.frameParity = frameParity & 1u;
	u.frameIndex = frameIndex;
	u.historyValid = historyValid ? 1u : 0u;
	u.uiQuadCount = 0u;
	u.jitterNdc = Float2{ 0.0f, 0.0f };
	u.prevJitterNdc = Float2{ 0.0f, 0.0f };
	u.disocclusionDepthThresh = cfg.disocclusionDepthThresh;
	u.velocityRejectionScale = cfg.velocityRejectionScale;
	u.sharpness = cfg.sharpness;
	u.exposure = cfg.exposure;
	u.filmGrainStrength = cfg.filmGrainStrength;
	u.historyBlendMin = cfg.historyBlendMin;
	u.historyBlendMax = std::max( cfg.historyBlendMax, cfg.historyBlendMin );
	u.varianceGamma = cfg.varianceGamma;
	u.nearPlaneCm = cfg.nearPlaneCm;
	u.farPlaneCm = std::max( cfg.farPlaneCm, cfg.nearPlaneCm + 1.0f );
	return u;
}

inline CheckerboardUniforms defaultCheckerboardUniforms( uint32_t displayW, uint32_t displayH,
														 uint32_t internalW, uint32_t internalH,
														 uint32_t prevInternalW, uint32_t prevInternalH,
														 uint32_t frameParity, uint32_t frameIndex,
														 bool historyValid ) noexcept {
	return buildCheckerboardUniforms( CheckerboardTaaConfig{}, displayW, displayH, internalW, internalH,
									  prevInternalW, prevInternalH, frameParity, frameIndex, historyValid );
}

// ============================================================================
// PID-Smoothed Predictive GPU-Budget DRS Controller
// Tracks exponentially weighted GPU frame time + rising-edge derivative trend
// + anti-windup integral error, with asymmetric fast-down / hysteresis-up
// resolution scaling and per-pass GPU telemetry.
// ============================================================================
class DrsController {
public:
	DrsController( uint32_t displayW = 3840u, uint32_t displayH = 2160u, DrsConfig config = defaultDrsConfig(),
				   float adaptiveLimit = kDrsDefaultAdaptiveLimit ) noexcept
		: displayW_( std::max( displayW, 2u ) & ~1u ), displayH_( std::max( displayH, 2u ) & ~1u ),
		  config_( config ), adaptiveLimit_( adaptiveLimit ) {
		reset();
	}

	void reset( float initialScale = 1.0f ) noexcept {
		hasSample_ = false;
		telemetry_ = DrsTelemetry{};
		telemetry_.currentScale = std::clamp( initialScale, config_.minScale, config_.maxScale );
		telemetry_.smoothedGpuMs = config_.targetFrameMs;
		telemetry_.predictedGpuMs = config_.targetFrameMs;
		telemetry_.lastGpuMs = config_.targetFrameMs;
		telemetry_.headroomMs = 0.0f;
		recomputeDimensions();
	}

	void setConfig( const DrsConfig& config, float adaptiveLimit = kDrsDefaultAdaptiveLimit ) noexcept {
		config_ = config;
		adaptiveLimit_ = adaptiveLimit;
		telemetry_.currentScale = std::clamp( telemetry_.currentScale, config_.minScale, config_.maxScale );
		recomputeDimensions();
	}

	void setDisplaySize( uint32_t displayW, uint32_t displayH ) noexcept {
		displayW_ = std::max( displayW, 2u ) & ~1u;
		displayH_ = std::max( displayH, 2u ) & ~1u;
		recomputeDimensions();
	}

	void setManualScale( float scale ) noexcept {
		telemetry_.currentScale = std::clamp( scale, config_.minScale, config_.maxScale );
		telemetry_.consecutiveHeavyFrames = 0u;
		telemetry_.consecutiveLightFrames = 0u;
		telemetry_.integralErrorMs = 0.0f;
		recomputeDimensions();
	}

	DrsTelemetry update( float gpuFrameMs ) noexcept {
		const float clampedMs = std::max( gpuFrameMs, 0.01f );
		const float prevMs = hasSample_ ? telemetry_.lastGpuMs : clampedMs;
		const float alpha = std::clamp( config_.emaAlpha, kDrsMinAlpha, 1.f );

		if ( !hasSample_ ) {
			telemetry_.smoothedGpuMs = clampedMs;
			hasSample_ = true;
		} else {
			telemetry_.smoothedGpuMs = alpha * clampedMs + ( 1.0f - alpha ) * telemetry_.smoothedGpuMs;
		}

		telemetry_.lastGpuMs = clampedMs;
		telemetry_.derivativeMs = clampedMs - prevMs;

		// Predictive trend looks ahead on rising spikes while ignoring transient dips.
		const float risingTrend = std::max( 0.0f, telemetry_.derivativeMs );
		telemetry_.predictedGpuMs = telemetry_.smoothedGpuMs + config_.pidKd * risingTrend;

		const float budget = std::max( config_.targetFrameMs, 1.0f );
		const float errorMs = telemetry_.predictedGpuMs - budget;
		telemetry_.headroomMs = budget - telemetry_.smoothedGpuMs;

		// Anti-windup integral accumulator decays smoothly inside the deadband.
		const float downThresh = budget * config_.downThresholdRatio;
		const float upThresh = budget * config_.upThresholdRatio;

		if ( telemetry_.predictedGpuMs > downThresh || clampedMs > budget * config_.spikeBypassRatio ) {
			telemetry_.integralErrorMs = std::clamp( telemetry_.integralErrorMs + errorMs, -6.0f, 10.0f );
			telemetry_.consecutiveHeavyFrames += 1u;
			telemetry_.consecutiveLightFrames = 0u;

			const bool spikeBypass = ( clampedMs >= budget * config_.spikeBypassRatio );
			if ( spikeBypass || telemetry_.consecutiveHeavyFrames >= config_.downHysteresisFrames ) {
				const float overshootRatio = std::max( 0.0f, errorMs / budget );
				const float integralTerm =
					std::max( 0.0f, telemetry_.integralErrorMs / budget ) * config_.pidKi;
				const float downStep =
					std::clamp( config_.downstepRate + config_.pidKp * overshootRatio + integralTerm,
								config_.downstepRate, std::max( config_.downstepRate, adaptiveLimit_ ) );
				const float nextScale =
					std::clamp( telemetry_.currentScale - downStep, config_.minScale, config_.maxScale );
				if ( nextScale < telemetry_.currentScale - 1e-5f ) {
					telemetry_.currentScale = nextScale;
					telemetry_.scaleDownEvents += 1u;
				}
			}
		} else if ( telemetry_.smoothedGpuMs < upThresh && clampedMs < budget * 0.96f ) {
			telemetry_.integralErrorMs = std::clamp( telemetry_.integralErrorMs + errorMs * 0.5f, -6.0f, 6.0f );
			telemetry_.consecutiveLightFrames += 1u;
			telemetry_.consecutiveHeavyFrames = 0u;

			if ( telemetry_.consecutiveLightFrames >= config_.upHysteresisFrames &&
				 telemetry_.currentScale < config_.maxScale - 1e-5f ) {
				const float headroomRatio = std::max( 0.0f, ( upThresh - telemetry_.smoothedGpuMs ) / budget );
				const float upStep = std::clamp( config_.upstepRate + 0.25f * config_.pidKp * headroomRatio,
												 config_.upstepRate * 0.5f, config_.upstepRate * 2.0f );
				const float nextScale =
					std::clamp( telemetry_.currentScale + upStep, config_.minScale, config_.maxScale );
				if ( nextScale > telemetry_.currentScale + 1e-5f ) {
					telemetry_.currentScale = nextScale;
					telemetry_.scaleUpEvents += 1u;
				}
			}
		} else {
			// Inside deadband [upThresh, downThresh]: hold resolution rock-solid (zero pumping).
			telemetry_.integralErrorMs *= 0.85f;
			telemetry_.consecutiveHeavyFrames = 0u;
			telemetry_.consecutiveLightFrames = 0u;
		}

		recomputeDimensions();
		return telemetry_;
	}

	DrsTelemetry updateWithPasses( const PassTimingsMs& passes ) noexcept {
		telemetry_.lastPasses = passes;
		return update( passes.totalGpuMs );
	}

	const DrsTelemetry& telemetry() const noexcept { return telemetry_; }
	const DrsConfig& config() const noexcept { return config_; }
	uint32_t displayWidth() const noexcept { return displayW_; }
	uint32_t displayHeight() const noexcept { return displayH_; }

private:
	static uint32_t alignEvenDimension( float scaled, uint32_t minDim, uint32_t maxDim,
										uint32_t align ) noexcept {
		const uint32_t step = std::max( 2u, align & ~1u );
		const uint32_t rounded =
			static_cast<uint32_t>( std::lround( scaled / static_cast<float>( step ) ) ) * step;
		const uint32_t clamped = std::clamp( rounded, minDim, maxDim );
		return std::max( 2u, clamped & ~1u );
	}

	void recomputeDimensions() noexcept {
		const uint32_t minW = std::max(
			2u, ( static_cast<uint32_t>( std::floor( static_cast<float>( displayW_ ) * config_.minScale ) ) ) &
					~1u );
		telemetry_.internalW = alignEvenDimension( static_cast<float>( displayW_ ) * telemetry_.currentScale,
												   minW, displayW_, config_.alignmentMultiple );

		if ( config_.scaleVertical != 0u ) {
			const uint32_t minH = std::max(
				2u,
				( static_cast<uint32_t>( std::floor( static_cast<float>( displayH_ ) * config_.minScale ) ) ) &
					~1u );
			telemetry_.internalH =
				alignEvenDimension( static_cast<float>( displayH_ ) * telemetry_.currentScale, minH, displayH_,
									config_.alignmentMultiple );
		} else {
			telemetry_.internalH = displayH_;
		}

		telemetry_.cbW = std::max( 1u, telemetry_.internalW / 2u );
		telemetry_.cbH = telemetry_.internalH;
	}

	uint32_t displayW_ = 3840u;
	uint32_t displayH_ = 2160u;
	DrsConfig config_{};
	float adaptiveLimit_ = kDrsDefaultAdaptiveLimit;
	DrsTelemetry telemetry_{};
	bool hasSample_ = false;
};

#ifdef __OBJC__

// ============================================================================
// Apple Silicon Metal Host Controller:
// - 45-deg Rotated 2x MSAA Checkerboard (MTLStorageModeMemoryless attachments)
// - R11G11B10F MTLStorageModePrivate HDR Resolve & History Ping-Pong Targets
// - Half-Res Stochastic Hi-Z Screen-Space Reflections + Bilateral Denoiser
// - Metal 3 Mesh-Shader Hair + On-Chip 64B Imageblock K-Buffer Hair OIT
// - Decoupled Native-4K DRS Upscale + Post-Processing + Pixel-Exact UI Pass
// ============================================================================
class CheckerboardRenderer {
public:
	CheckerboardRenderer() = default;

	using DepthPyramid = ::engine::render::reflections::HiZPyramid;
	static uint32_t mipLevelsForSize( uint32_t w, uint32_t h ) noexcept {
		return DepthPyramid::mipLevelsForSize( w, h );
	}
	static id<MTLTexture> createHiZDepthPyramid( id<MTLDevice> dev, uint32_t width, uint32_t height ) {
		return DepthPyramid::createHiZDepthPyramid( dev, width, height );
	}

	bool initialize( id<MTLDevice> dev, id<MTLLibrary> cbLib, id<MTLLibrary> hizLib, uint32_t displayW,
					 uint32_t displayH, DrsConfig cfg = defaultDrsConfig(), std::string* errorOut = nullptr,
					 MTLPixelFormat historyColorFormat = MTLPixelFormatRG11B10Float ) {
		CheckerboardTaaConfig settings{};
		settings.drs = cfg;
		return initialize( dev, cbLib, hizLib, displayW, displayH, settings, errorOut, historyColorFormat );
	}

	bool initialize( id<MTLDevice> dev, id<MTLLibrary> cbLib, id<MTLLibrary> hizLib, uint32_t displayW,
					 uint32_t displayH, const CheckerboardTaaConfig& taaCfg, std::string* errorOut = nullptr,
					 MTLPixelFormat historyColorFormat = MTLPixelFormatRG11B10Float ) {
		if ( !dev || !cbLib || !hizLib || displayW < 2u || displayH < 2u ) {
			setError( errorOut, "Invalid device, shader library, or display dimensions" );
			return false;
		}
		if ( historyColorFormat != MTLPixelFormatRG11B10Float &&
			 historyColorFormat != MTLPixelFormatRGBA16Float ) {
			setError( errorOut, "Unsupported historyColorFormat (expected RG11B10Float or RGBA16Float)" );
			return false;
		}
		device_ = dev;
		historyColorFormat_ = historyColorFormat;
		displayW_ = displayW & ~1u;
		displayH_ = displayH & ~1u;
		cbMaxW_ = displayW_ / 2u;
		halfW_ = std::max( 1u, displayW_ / 2u );
		halfH_ = std::max( 1u, displayH_ / 2u );
		taaConfig_ = taaCfg;
		drs_ = DrsController( displayW_, displayH_, taaCfg.drs, taaCfg.adaptiveDownstepLimit );
		prevInternalW_ = drs_.telemetry().internalW;
		prevInternalH_ = drs_.telemetry().internalH;
		historyIdx_ = 0u;
		reflectIdx_ = 0u;
		frameParity_ = 0u;
		frameIndex_ = 0u;

		if ( !buildPipelines( cbLib, hizLib, errorOut ) ) {
			return false;
		}
		if ( !allocateTargets( errorOut ) ) {
			return false;
		}
		return true;
	}

	void setConfig( const CheckerboardTaaConfig& cfg ) noexcept {
		taaConfig_ = cfg;
		drs_.setConfig( cfg.drs, cfg.adaptiveDownstepLimit );
	}
	const CheckerboardTaaConfig& config() const noexcept { return taaConfig_; }

	// Builds uniforms synchronized with current DRS dimensions, previous DRS dimensions,
	// CheckerboardTaaConfig settings, and alternating checkerboard frame parity.
	CheckerboardUniforms makeFrameUniforms( bool historyValid, Float2 jitterNdc = Float2{ 0.0f, 0.0f },
											Float2 prevJitterNdc = Float2{ 0.0f, 0.0f },
											uint32_t uiQuadCount = 0u ) const noexcept {
		const DrsTelemetry& t = drs_.telemetry();
		CheckerboardUniforms u = buildCheckerboardUniforms( taaConfig_, displayW_, displayH_, t.internalW,
															t.internalH, prevInternalW_, prevInternalH_,
															frameParity_, frameIndex_, historyValid );
		u.jitterNdc = jitterNdc;
		u.prevJitterNdc = prevJitterNdc;
		u.uiQuadCount = uiQuadCount;
		return u;
	}

	// Encodes the half-width (cbW x cbH) 45-degree rotated 2x MSAA checkerboard
	// render pass using MTLStorageModeMemoryless MSAA attachments and an in-pass
	// Apple Silicon TBDR tile extract kernel into compact private single-sample targets.
	template <class DrawSceneFn>
	void encodeCheckerboardPassCustom( id<MTLCommandBuffer> cmd, const CheckerboardUniforms& cb,
									   DrawSceneFn&& drawScene,
									   MTLClearColor clearColor = MTLClearColorMake( 0.0, 0.0, 0.0, 1.0 ) ) {
		waitTransientAlias( cmd );
		MTLRenderPassDescriptor* pass = [MTLRenderPassDescriptor renderPassDescriptor];
		pass.renderTargetWidth = cb.cbW;
		pass.renderTargetHeight = cb.cbH;
		pass.tileWidth = 16u;
		pass.tileHeight = 16u;

		// 45-degree rotated diagonal 2x MSAA sample positions inside [0, 1)^2:
		// sample 0 = (0.25, 0.25) [(-0.25, -0.25) from center] -> full-res pixel 2*cx
		// sample 1 = (0.75, 0.75) [(+0.25, +0.25) from center] -> full-res pixel 2*cx + 1
		if ( [device_ areProgrammableSamplePositionsSupported] ) {
			const MTLSamplePosition cbSamples[2] = {
				MTLSamplePositionMake( 0.25f, 0.25f ),
				MTLSamplePositionMake( 0.75f, 0.75f ),
			};
			[pass setSamplePositions:cbSamples count:2];
		}

		pass.colorAttachments[0].texture = cbColorMSAA_;
		pass.colorAttachments[0].loadAction = MTLLoadActionClear;
		pass.colorAttachments[0].clearColor = clearColor;
		pass.colorAttachments[0].storeAction = MTLStoreActionDontCare;

		pass.colorAttachments[1].texture = cbMotionMSAA_;
		pass.colorAttachments[1].loadAction = MTLLoadActionClear;
		pass.colorAttachments[1].clearColor = MTLClearColorMake( 0.0, 0.0, 0.0, 0.0 );
		pass.colorAttachments[1].storeAction = MTLStoreActionDontCare;

		pass.colorAttachments[2].texture = cbDepthCopyMSAA_;
		pass.colorAttachments[2].loadAction = MTLLoadActionClear;
		pass.colorAttachments[2].clearColor = MTLClearColorMake( 0.0, 0.0, 0.0, 0.0 ); // Reversed-Z far = 0
		pass.colorAttachments[2].storeAction = MTLStoreActionDontCare;

		pass.depthAttachment.texture = cbDepthMSAA_;
		pass.depthAttachment.loadAction = MTLLoadActionClear;
		pass.depthAttachment.clearDepth = 0.0; // Reversed-Z far plane
		pass.depthAttachment.storeAction = MTLStoreActionDontCare;

		id<MTLRenderCommandEncoder> enc = [cmd renderCommandEncoderWithDescriptor:pass];
		enc.label = @"OrraCheckerboard2xMSAA";

		MTLViewport vp{};
		vp.originX = 0.0;
		vp.originY = 0.0;
		vp.width = static_cast<double>( cb.cbW );
		vp.height = static_cast<double>( cb.cbH );
		vp.znear = 0.0;
		vp.zfar = 1.0;
		[enc setViewport:vp];

		MTLScissorRect sc{};
		sc.x = 0u;
		sc.y = 0u;
		sc.width = cb.cbW;
		sc.height = cb.cbH;
		[enc setScissorRect:sc];

		[enc setRenderPipelineState:cbRenderPipe_];
		[enc setDepthStencilState:depthStencilState_];
		[enc setVertexBytes:&cb length:sizeof( cb ) atIndex:2];
		[enc setFragmentBytes:&cb length:sizeof( cb ) atIndex:2];

		drawScene( enc );

		// On-chip TBDR tile resolve: extracts ONLY the active checkerboard MSAA sample
		// directly out of memoryless tile SRAM into single-sample Private RG11B10F/RGBA16F/R32F!
		[enc setRenderPipelineState:cbExtractTilePipe_];
		[enc setTileBytes:&cb length:sizeof( cb ) atIndex:0];
		[enc setTileTexture:cbColor_ atIndex:0];
		[enc setTileTexture:cbMotion_ atIndex:1];
		[enc setTileTexture:cbDepth_ atIndex:2];
		[enc dispatchThreadsPerTile:MTLSizeMake( enc.tileWidth, enc.tileHeight, 1u )];

		[enc endEncoding];
		signalTransientAlias( cmd );
	}

	void encodeCheckerboardPass( id<MTLCommandBuffer> cmd, const CheckerboardUniforms& cb,
								 const CbDrawUniforms& draw, id<MTLBuffer> vertexBuffer, uint32_t vertexCount,
								 id<MTLBuffer> indexBuffer = nil, uint32_t indexCount = 0u,
								 MTLClearColor clearColor = MTLClearColorMake( 0.0, 0.0, 0.0, 1.0 ) ) {
		encodeCheckerboardPassCustom(
			cmd, cb,
			[&]( id<MTLRenderCommandEncoder> enc ) {
				[enc setVertexBuffer:vertexBuffer offset:0 atIndex:0];
				[enc setVertexBytes:&draw length:sizeof( draw ) atIndex:1];
				[enc setFragmentBytes:&draw length:sizeof( draw ) atIndex:1];
				if ( indexBuffer != nil && indexCount > 0u ) {
					[enc drawIndexedPrimitives:MTLPrimitiveTypeTriangle
									indexCount:indexCount
									 indexType:MTLIndexTypeUInt32
								   indexBuffer:indexBuffer
							 indexBufferOffset:0];
				} else if ( vertexCount > 0u ) {
					[enc drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:vertexCount];
				}
			},
			clearColor );
	}

	// Encodes the 2-pixel-pair Checkerboard TAA Resolve pass into Private RG11B10F historyColor[curr].
	void encodeResolveAndUpscale( id<MTLCommandBuffer> cmd, const CheckerboardUniforms& cb ) {
		waitTransientAlias( cmd );
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		enc.label = @"OrraCheckerboardTAAResolve";
		encodeResolvePass( enc, cb );
		[enc endEncoding];
		signalTransientAlias( cmd );
	}

	// Encodes frame-graph texture-bound Checkerboard TAA Resolve + RCAS directly into external RenderGraph targets.
	[[nodiscard]] bool encodeFrameResolveToTarget(
		id<MTLCommandBuffer> cmd, const CheckerboardUniforms& cb, id<MTLTexture> srcTex, id<MTLTexture> depthTex,
		id<MTLTexture> motionTex, id<MTLTexture> prevHistoryTex, id<MTLTexture> prevDepthTex, id<MTLTexture> outTaaTex,
		id<MTLTexture> nextHistoryTex, id<MTLTexture> nextPrevDepthTex,
		const engine::render::graph::PassResources* graphResources = nullptr, bool waitBeginSync = true,
		bool signalEndSync = true ) noexcept {
		if ( cmd == nil || frameResolvePipe_ == nil || srcTex == nil || depthTex == nil || motionTex == nil ||
			 outTaaTex == nil || nextHistoryTex == nil || nextPrevDepthTex == nil ) {
			return false;
		}
		const uint32_t tw = static_cast<uint32_t>( outTaaTex.width );
		const uint32_t th = static_cast<uint32_t>( outTaaTex.height );
		if ( tw == 0u || th == 0u ) {
			return false;
		}
		id<MTLTexture> safePrevHist = ( prevHistoryTex != nil ) ? prevHistoryTex : srcTex;
		id<MTLTexture> safePrevDepth = ( prevDepthTex != nil ) ? prevDepthTex : depthTex;
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		if ( enc == nil ) {
			return false;
		}
		enc.label = @"OrraCheckerboardFrameResolveToTarget";
		if ( waitBeginSync && graphResources != nullptr ) {
			graphResources->beginSync( enc );
		}
		[enc setComputePipelineState:frameResolvePipe_];
		[enc setBytes:&cb length:sizeof( cb ) atIndex:0];
		[enc setTexture:srcTex atIndex:0];
		[enc setTexture:depthTex atIndex:1];
		[enc setTexture:motionTex atIndex:2];
		[enc setTexture:safePrevHist atIndex:3];
		[enc setTexture:safePrevDepth atIndex:4];
		[enc setTexture:outTaaTex atIndex:5];
		[enc setTexture:nextHistoryTex atIndex:6];
		[enc setTexture:nextPrevDepthTex atIndex:7];
		const MTLSize tg = MTLSizeMake( 16u, 16u, 1u );
		const MTLSize tgGrid = MTLSizeMake( ( tw + 15u ) / 16u, ( th + 15u ) / 16u, 1u );
		[enc dispatchThreadgroups:tgGrid threadsPerThreadgroup:tg];
		if ( signalEndSync && graphResources != nullptr ) {
			graphResources->endSync( enc );
		}
		[enc endEncoding];
		return true;
	}

	// Encodes Checkerboard TAA Resolve + Decoupled Native-4K Composite.
	// When targeting an external swapchain texture, both passes fuse into ONE compute encoder;
	// when targeting the aliased internal displayOutput_, an MTLEvent cleanly transitions the
	// placement MTLHeap from cb* inputs to displayOutput_ with zero extra VRAM!
	void encodeResolveAndComposite( id<MTLCommandBuffer> cmd, const CheckerboardUniforms& cb,
									id<MTLBuffer> uiQuadBuffer = nil, id<MTLTexture> uiAtlas = nil,
									id<MTLTexture> customOutTarget = nil ) {
		const bool usesAliasedOut = ( customOutTarget == nil );
		id<MTLTexture> outTarget = usesAliasedOut ? displayOutput_ : customOutTarget;
		waitTransientAlias( cmd );
		if ( usesAliasedOut ) {
			id<MTLComputeCommandEncoder> encResolve = [cmd computeCommandEncoder];
			encResolve.label = @"OrraCheckerboardTAAResolve";
			encodeResolvePass( encResolve, cb );
			[encResolve endEncoding];
			signalTransientAlias( cmd );

			waitTransientAlias( cmd );
			id<MTLComputeCommandEncoder> encComp = [cmd computeCommandEncoder];
			encComp.label = @"OrraNative4KComposite";
			encodeCompositePass( encComp, cb, uiQuadBuffer, uiAtlas, outTarget );
			[encComp endEncoding];
			signalTransientAlias( cmd );
		} else {
			id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
			enc.label = @"OrraResolveAndComposite4K";
			encodeResolvePass( enc, cb );
			[enc memoryBarrierWithScope:MTLBarrierScopeTextures];
			encodeCompositePass( enc, cb, uiQuadBuffer, uiAtlas, outTarget );
			[enc endEncoding];
			signalTransientAlias( cmd );
		}
	}

	void encodeHiZBuild( id<MTLCommandBuffer> cmd, id<MTLTexture> depthPyramid ) {
		nearest_.encodeHiZBuild( cmd, depthPyramid );
	}

	// Encodes half-res Stochastic GGX VNDF Hi-Z SSR + Contact-Hardening Bilateral Denoiser.
	// Return the actual destination. advanceFrame rotates the next write target.
	id<MTLTexture> encodeHiZReflections( id<MTLCommandBuffer> cmd, const HiZReflectUniforms& hiz,
										 id<MTLTexture> hiZDepth, id<MTLTexture> sceneColor,
										 id<MTLTexture> gbufNormalRough, id<MTLTexture> gbufWetnessMotion,
										 id<MTLTexture> irradianceVol0, id<MTLTexture> irradianceVol1 ) {
		if ( !( hiz.skyZenithFilm.w >= 0.f && hiz.skyZenithFilm.w <= 1.f ) )
			return nil;
		ensureReflectionTargets();
		const uint32_t prevRefl = 1u - reflectIdx_;
		const NSUInteger traceW = static_cast<NSUInteger>( hiz.viewportFullHalf.z );
		const NSUInteger traceH = static_cast<NSUInteger>( hiz.viewportFullHalf.w );
		const MTLSize tg = MTLSizeMake( 16u, 16u, 1u );
		const MTLSize tgGrid = MTLSizeMake( ( traceW + 15u ) / 16u, ( traceH + 15u ) / 16u, 1u );

		waitTransientAlias( cmd );
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		enc.label = @"OrraHiZReflections";

		// Pass 1: Stochastic GGX VNDF Hi-Z Trace + Roughness Early-Out + Hit-Gated Voxel GI Fallback
		[enc setComputePipelineState:hiZReflectPipe_];
		[enc setBytes:&hiz length:sizeof( hiz ) atIndex:0];
		[enc setTexture:hiZDepth atIndex:0];
		[enc setTexture:sceneColor atIndex:1];
		[enc setTexture:gbufNormalRough atIndex:2];
		[enc setTexture:gbufWetnessMotion atIndex:3];
		[enc setTexture:irradianceVol0 atIndex:4];
		[enc setTexture:irradianceVol1 atIndex:5];
		[enc setTexture:reflectRaw_ atIndex:6];
		[enc setTexture:reflectHitDist_ atIndex:7];
		[enc dispatchThreadgroups:tgGrid threadsPerThreadgroup:tg];

		[enc memoryBarrierWithScope:MTLBarrierScopeTextures];

		// Pass 2: Stage-1 Dry/Rough Tile Early-Out + Stage-2 SRAM Bilateral Denoiser
		[enc setComputePipelineState:hiZReflectFilterPipe_];
		[enc setBytes:&hiz length:sizeof( hiz ) atIndex:0];
		[enc setTexture:reflectRaw_ atIndex:0];
		[enc setTexture:reflectHitDist_ atIndex:1];
		[enc setTexture:reflectFiltered_[prevRefl] atIndex:2];
		[enc setTexture:hiZDepth atIndex:3];
		[enc setTexture:gbufNormalRough atIndex:4];
		[enc setTexture:gbufWetnessMotion atIndex:5];
		[enc setTexture:reflectFiltered_[reflectIdx_] atIndex:6];
		[enc dispatchThreadgroups:tgGrid threadsPerThreadgroup:tg];

		[enc endEncoding];
		signalTransientAlias( cmd );
		return reflectFiltered_[reflectIdx_];
	}

	// Marks all hair output tiles dirty so the next encodeTileHairPass clears every tile deterministically.
	void resetHairDirtyMask() noexcept { hairMaskNeedsInit_ = true; }

	// Encodes Metal 3 Mesh-Shader Hair + On-Chip 64B TBDR Imageblock K-Buffer Hair OIT
	// + Dirty-Tile-Masked 4-Tap Pre-Filtered Transmittance Tile Lighting in ONE render pass!
	void encodeTileHairPass( id<MTLCommandBuffer> cmd, const TileHairUniforms& hair,
							 id<MTLBuffer> meshletBuffer, id<MTLBuffer> knotBuffer,
							 id<MTLTexture> transmittanceVol, id<MTLTexture> sceneDepth = nil ) {
		ensureHairTargets();
		if ( hairMaskNeedsInit_ ) {
			id<MTLBlitCommandEncoder> blit = [cmd blitCommandEncoder];
			blit.label = @"OrraHairDirtyMaskInit";
			[blit fillBuffer:hairActiveTileMask_ range:NSMakeRange( 0u, hairActiveTileMaskBytes_ ) value:0xFFu];
			[blit endEncoding];
			hairMaskNeedsInit_ = false;
		}

		const NSUInteger targetW = hairLit_.width;
		const NSUInteger targetH = hairLit_.height;
		const bool useDepth = ( sceneDepth != nil );

		MTLRenderPassDescriptor* pass = [MTLRenderPassDescriptor renderPassDescriptor];
		pass.renderTargetWidth = targetW;
		pass.renderTargetHeight = targetH;
		pass.defaultRasterSampleCount = 1u;
		pass.tileWidth = 16u;
		pass.tileHeight = 16u;
		pass.imageblockSampleLength = hairImageblockSampleLength_;
		pass.threadgroupMemoryLength = 16u;

		if ( useDepth ) {
			pass.depthAttachment.texture = sceneDepth;
			pass.depthAttachment.loadAction = MTLLoadActionLoad;
			pass.depthAttachment.storeAction = MTLStoreActionDontCare;
		}

		id<MTLRenderCommandEncoder> enc = [cmd renderCommandEncoderWithDescriptor:pass];
		enc.label = @"OrraTBDRTileHairKBuffer";

		MTLViewport vp{};
		vp.originX = 0.0;
		vp.originY = 0.0;
		vp.width = static_cast<double>( targetW );
		vp.height = static_cast<double>( targetH );
		vp.znear = 0.0;
		vp.zfar = 1.0;
		[enc setViewport:vp];

		// 1. Lean 16B on-chip imageblock K-buffer clear (depth & optical count only).
		[enc setRenderPipelineState:hairTileClearPipe_];
		[enc dispatchThreadsPerTile:MTLSizeMake( enc.tileWidth, enc.tileHeight, 1u )];

		// 2. GPU Object-cull + Mesh-shader ribbon amplification -> on-chip K-buffer insertion.
		const NSUInteger objectGroups = ( hair.meshletCount + 31u ) / 32u;
		if ( objectGroups > 0u ) {
			[enc setRenderPipelineState:useDepth ? hairMeshPipeWithDepth_ : hairMeshPipeNoDepth_];
			if ( useDepth ) {
				[enc setDepthStencilState:hairDepthStencilState_];
			}
			[enc setObjectBuffer:meshletBuffer offset:0 atIndex:0];
			[enc setObjectBytes:&hair length:sizeof( hair ) atIndex:1];
			[enc setMeshBuffer:meshletBuffer offset:0 atIndex:0];
			[enc setMeshBuffer:knotBuffer offset:0 atIndex:1];
			[enc setMeshBytes:&hair length:sizeof( hair ) atIndex:2];
			[enc setFragmentBytes:&hair length:sizeof( hair ) atIndex:0];
			[enc drawMeshThreadgroups:MTLSizeMake( objectGroups, 1u, 1u )
				threadsPerObjectThreadgroup:MTLSizeMake( 32u, 1u, 1u )
				  threadsPerMeshThreadgroup:MTLSizeMake( 32u, 1u, 1u )];
		}

		// 3. Dirty-tile-masked on-chip TBDR tile lighting with 4-tap transmittance mip query.
		[enc setRenderPipelineState:hairTileLightPipe_];
		[enc setThreadgroupMemoryLength:16u offset:0u atIndex:0];
		[enc setTileBytes:&hair length:sizeof( hair ) atIndex:0];
		[enc setTileBuffer:hairActiveTileMask_ offset:0 atIndex:1];
		[enc setTileTexture:transmittanceVol atIndex:0];
		[enc setTileTexture:hairLit_ atIndex:1];
		[enc setTileTexture:hairMotion_ atIndex:2];
		[enc dispatchThreadsPerTile:MTLSizeMake( enc.tileWidth, enc.tileHeight, 1u )];

		[enc endEncoding];
		signalTransientAlias( cmd );
	}

	// Encodes Decoupled Native-4K DRS Spatial Upscale + ACES Tone Map + Film Grain + UI Quads.
	void encodeNative4KComposite( id<MTLCommandBuffer> cmd, const CheckerboardUniforms& cb,
								  id<MTLBuffer> uiQuadBuffer = nil, id<MTLTexture> uiAtlas = nil,
								  id<MTLTexture> customOutTarget = nil ) {
		const bool usesAliasedOut = ( customOutTarget == nil );
		id<MTLTexture> outTarget = usesAliasedOut ? displayOutput_ : customOutTarget;
		if ( usesAliasedOut ) {
			waitTransientAlias( cmd );
		}
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		enc.label = @"OrraNative4KComposite";
		encodeCompositePass( enc, cb, uiQuadBuffer, uiAtlas, outTarget );
		[enc endEncoding];
		if ( usesAliasedOut ) {
			signalTransientAlias( cmd );
		}
	}

	void advanceFrame() noexcept {
		prevInternalW_ = drs_.telemetry().internalW;
		prevInternalH_ = drs_.telemetry().internalH;
		historyIdx_ = 1u - historyIdx_;
		reflectIdx_ = 1u - reflectIdx_;
		frameParity_ ^= 1u;
		frameIndex_ += 1u;
	}

	DrsController& drs() noexcept { return drs_; }
	const DrsController& drs() const noexcept { return drs_; }

	uint32_t frameParity() const noexcept { return frameParity_; }
	uint32_t frameIndex() const noexcept { return frameIndex_; }
	NSUInteger hairImageblockSampleLength() const noexcept { return hairImageblockSampleLength_; }
	NSUInteger hairTileMemoryBytes() const noexcept { return hairImageblockSampleLength_ * 16u * 16u; }

	id<MTLTexture> currentResolvedColor() const noexcept { return historyColor_[historyIdx_]; }
	MTLPixelFormat historyColorFormat() const noexcept { return historyColorFormat_; }
	id<MTLTexture> previousResolvedColor() const noexcept { return historyColor_[1u - historyIdx_]; }
	id<MTLTexture> currentResolvedDepth() const noexcept { return historyDepth_[historyIdx_]; }
	id<MTLTexture> checkerboardColor() const noexcept { return cbColor_; }
	id<MTLTexture> checkerboardMotion() const noexcept { return cbMotion_; }
	id<MTLTexture> checkerboardDepth() const noexcept { return cbDepth_; }
	id<MTLTexture> checkerboardColorMSAA() const noexcept { return cbColorMSAA_; }
	id<MTLTexture> displayOutput() const noexcept { return displayOutput_; }
	// The write target for this frame, rotated by advanceFrame().
	id<MTLTexture> currentReflection() const noexcept {
		ensureReflectionTargets();
		return reflectFiltered_[reflectIdx_];
	}
	id<MTLTexture> rawReflection() const noexcept { return reflectRaw_; }
	id<MTLTexture> hairLitOutput() const noexcept {
		ensureHairTargets();
		return hairLit_;
	}
	id<MTLTexture> hairMotionOutput() const noexcept {
		ensureHairTargets();
		return hairMotion_;
	}

private:
	static NSUInteger alignUpNS( NSUInteger v, NSUInteger a ) noexcept {
		const NSUInteger mask = ( a > 1u ) ? ( a - 1u ) : 0u;
		return ( v + mask ) & ~mask;
	}

	void waitTransientAlias( id<MTLCommandBuffer> cmd ) noexcept {
		if ( aliasEvent_ != nil && aliasEventVal_ > 0u ) {
			[cmd encodeWaitForEvent:aliasEvent_ value:aliasEventVal_];
		}
	}

	void signalTransientAlias( id<MTLCommandBuffer> cmd ) noexcept {
		if ( aliasEvent_ != nil ) {
			[cmd encodeSignalEvent:aliasEvent_ value:++aliasEventVal_];
		}
	}

	void ensureReflectionTargets() const noexcept {
		if ( reflectFiltered_[0] != nil && reflectFiltered_[1] != nil ) {
			return;
		}
		if ( device_ == nil || halfW_ == 0u || halfH_ == 0u ) {
			return;
		}
		MTLTextureDescriptor* d =
			[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA16Float
															   width:halfW_
															  height:halfH_
														   mipmapped:NO];
		d.storageMode = MTLStorageModePrivate;
		d.usage = MTLTextureUsageShaderRead | MTLTextureUsageShaderWrite;
		for ( uint32_t i = 0u; i < 2u; ++i ) {
			if ( reflectFiltered_[i] == nil ) {
				reflectFiltered_[i] = [device_ newTextureWithDescriptor:d];
			}
		}
	}

	void ensureHairTargets() const noexcept {
		if ( hairLit_ != nil && hairMotion_ != nil && hairActiveTileMask_ != nil ) {
			return;
		}
		if ( device_ == nil || displayW_ == 0u || displayH_ == 0u ) {
			return;
		}
		const MTLTextureUsage rwUsage = MTLTextureUsageShaderRead | MTLTextureUsageShaderWrite;
		if ( hairLit_ == nil ) {
			MTLTextureDescriptor* d =
				[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA16Float
																   width:displayW_
																  height:displayH_
															   mipmapped:NO];
			d.storageMode = MTLStorageModePrivate;
			d.usage = rwUsage;
			hairLit_ = [device_ newTextureWithDescriptor:d];
		}
		if ( hairMotion_ == nil ) {
			// RG16Float (4 B/px): sub-pixel UV motion precision at 4K without RG8Snorm 30.24 px quantization.
			MTLTextureDescriptor* d =
				[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRG16Float
																   width:displayW_
																  height:displayH_
															   mipmapped:NO];
			d.storageMode = MTLStorageModePrivate;
			d.usage = rwUsage;
			hairMotion_ = [device_ newTextureWithDescriptor:d];
		}
		if ( hairActiveTileMask_ == nil ) {
			const uint32_t hairTilesX = ( displayW_ + 15u ) / 16u;
			const uint32_t hairTilesY = ( displayH_ + 15u ) / 16u;
			const uint32_t hairTileCount = hairTilesX * hairTilesY;
			const uint32_t hairMaskWords = std::max( 1u, ( hairTileCount + 31u ) / 32u );
			hairActiveTileMaskBytes_ = static_cast<NSUInteger>( hairMaskWords ) * sizeof( uint32_t );
			hairActiveTileMask_ =
				[device_ newBufferWithLength:hairActiveTileMaskBytes_ options:MTLResourceStorageModePrivate];
			hairMaskNeedsInit_ = true;
		}
	}
	void encodeResolvePass( id<MTLComputeCommandEncoder> enc, const CheckerboardUniforms& cb ) {
		const uint32_t prevIdx = 1u - historyIdx_;
		[enc setComputePipelineState:cbResolvePipe_];
		[enc setBytes:&cb length:sizeof( cb ) atIndex:0];
		[enc setTexture:cbColor_ atIndex:0];
		[enc setTexture:cbMotion_ atIndex:1];
		[enc setTexture:cbDepth_ atIndex:2];
		[enc setTexture:historyColor_[prevIdx] atIndex:3];
		[enc setTexture:historyDepth_[prevIdx] atIndex:4];
		[enc setTexture:historyColor_[historyIdx_] atIndex:5];
		[enc setTexture:historyDepth_[historyIdx_] atIndex:6];

		// 2-pixel horizontal pair dispatch: (cbW x cbH) with 16x16 TG (= 32x16 full-res pixels/TG).
		const MTLSize tg = MTLSizeMake( 16u, 16u, 1u );
		const MTLSize tgGrid = MTLSizeMake( ( cb.cbW + 15u ) / 16u, ( cb.cbH + 15u ) / 16u, 1u );
		[enc dispatchThreadgroups:tgGrid threadsPerThreadgroup:tg];
	}

	void encodeCompositePass( id<MTLComputeCommandEncoder> enc, const CheckerboardUniforms& cb,
							  id<MTLBuffer> uiQuadBuffer, id<MTLTexture> uiAtlas, id<MTLTexture> outTarget ) {
		[enc setComputePipelineState:composite4KPipe_];
		[enc setBytes:&cb length:sizeof( cb ) atIndex:0];
		[enc setBuffer:( uiQuadBuffer != nil ? uiQuadBuffer : dummyUiQuadBuf_ ) offset:0 atIndex:1];
		[enc setTexture:historyColor_[historyIdx_] atIndex:0];
		[enc setTexture:( uiAtlas != nil ? uiAtlas : dummyWhiteTex_ ) atIndex:1];
		[enc setTexture:outTarget atIndex:2];

		const MTLSize tg = MTLSizeMake( 16u, 16u, 1u );
		const MTLSize tgGrid = MTLSizeMake( ( cb.displayW + 15u ) / 16u, ( cb.displayH + 15u ) / 16u, 1u );
		[enc dispatchThreadgroups:tgGrid threadsPerThreadgroup:tg];
	}

	static void setError( std::string* out, const std::string& msg, NSError* err = nil ) {
		if ( !out ) {
			return;
		}
		*out = msg;
		if ( err != nil ) {
			*out += ": ";
			*out += err.localizedDescription.UTF8String;
		}
	}

	bool buildPipelines( id<MTLLibrary> cbLib, id<MTLLibrary> hizLib, std::string* errorOut ) {
		NSError* err = nil;

		// 1. Checkerboard 2x MSAA Render Pipeline
		{
			id<MTLFunction> vfn = [cbLib newFunctionWithName:@"cbVertex"];
			id<MTLFunction> ffn = [cbLib newFunctionWithName:@"cbFragment"];
			if ( !vfn || !ffn ) {
				setError( errorOut, "Missing cbVertex or cbFragment in CheckerboardTAA library" );
				return false;
			}
			MTLRenderPipelineDescriptor* d = [MTLRenderPipelineDescriptor new];
			d.label = @"OrraCheckerboardRenderPipe";
			d.vertexFunction = vfn;
			d.fragmentFunction = ffn;
			d.rasterSampleCount = 2u;
			d.colorAttachments[0].pixelFormat = MTLPixelFormatRG11B10Float;
			d.colorAttachments[1].pixelFormat = MTLPixelFormatRGBA16Float;
			d.colorAttachments[2].pixelFormat = MTLPixelFormatR32Float;
			d.depthAttachmentPixelFormat = MTLPixelFormatDepth32Float;
			cbRenderPipe_ = [device_ newRenderPipelineStateWithDescriptor:d error:&err];
			if ( !cbRenderPipe_ ) {
				setError( errorOut, "Failed to build cbRenderPipe", err );
				return false;
			}
		}

		// 2. Checkerboard On-Chip TBDR Tile Extract Pipeline (2x MSAA -> single-sample)
		{
			id<MTLFunction> tfn = [cbLib newFunctionWithName:@"cbExtractTileKernel"];
			if ( !tfn ) {
				setError( errorOut, "Missing cbExtractTileKernel" );
				return false;
			}
			MTLTileRenderPipelineDescriptor* td = [MTLTileRenderPipelineDescriptor new];
			td.label = @"OrraCheckerboardTileExtractPipe";
			td.tileFunction = tfn;
			td.rasterSampleCount = 2u;
			td.threadgroupSizeMatchesTileSize = YES;
			td.colorAttachments[0].pixelFormat = MTLPixelFormatRG11B10Float;
			td.colorAttachments[1].pixelFormat = MTLPixelFormatRGBA16Float;
			td.colorAttachments[2].pixelFormat = MTLPixelFormatR32Float;
			cbExtractTilePipe_ = [device_ newRenderPipelineStateWithTileDescriptor:td
																		   options:MTLPipelineOptionNone
																		reflection:nil
																			 error:&err];
			if ( !cbExtractTilePipe_ ) {
				setError( errorOut, "Failed to build cbExtractTilePipe", err );
				return false;
			}
		}

		// 3. Compute Pipelines (TAA Resolve, Native 4K Composite, Hi-Z Build / SSR / Filter)
		auto makeCompute = [&]( id<MTLLibrary> lib, NSString* name,
								__strong id<MTLComputePipelineState>& dst ) -> bool {
			id<MTLFunction> fn = [lib newFunctionWithName:name];
			if ( !fn ) {
				setError( errorOut, std::string( "Missing compute kernel " ) + name.UTF8String );
				return false;
			}
			dst = [device_ newComputePipelineStateWithFunction:fn error:&err];
			if ( !dst ) {
				setError( errorOut, std::string( "Failed to build compute pipeline " ) + name.UTF8String, err );
				return false;
			}
			return true;
		};
		if ( !makeCompute( cbLib, @"checkerboardTAAResolve", cbResolvePipe_ ) ||
			 !makeCompute( cbLib, @"checkerboardFrameResolveToTarget", frameResolvePipe_ ) ||
			 !makeCompute( cbLib, @"compositeNative4K", composite4KPipe_ ) ||
			 !nearest_.initialize( hizLib, makeCompute ) ||
			 !makeCompute( hizLib, @"hiZReflectKernel", hiZReflectPipe_ ) ||
			 !makeCompute( hizLib, @"hiZReflectFilterKernel", hiZReflectFilterPipe_ ) ) {
			return false;
		}

		// 4. TBDR On-Chip Imageblock K-Buffer Hair Tile & Metal 3 Mesh Pipelines
		{
			id<MTLFunction> clearFn = [cbLib newFunctionWithName:@"hairTileClearKernel"];
			id<MTLFunction> lightFn = [cbLib newFunctionWithName:@"hairTileLightingKernel"];
			id<MTLFunction> objFn = [cbLib newFunctionWithName:@"hairStrandObject"];
			id<MTLFunction> meshFn = [cbLib newFunctionWithName:@"hairStrandMesh"];
			id<MTLFunction> fragFn = [cbLib newFunctionWithName:@"hairTileFragment"];
			if ( !clearFn || !lightFn || !objFn || !meshFn || !fragFn ) {
				setError( errorOut, "Missing TBDR hair tile/mesh shader functions" );
				return false;
			}

			MTLTileRenderPipelineDescriptor* clearDesc = [MTLTileRenderPipelineDescriptor new];
			clearDesc.label = @"OrraHairTileClearPipe";
			clearDesc.tileFunction = clearFn;
			clearDesc.rasterSampleCount = 1u;
			clearDesc.threadgroupSizeMatchesTileSize = YES;
			hairTileClearPipe_ = [device_ newRenderPipelineStateWithTileDescriptor:clearDesc
																		   options:MTLPipelineOptionNone
																		reflection:nil
																			 error:&err];
			if ( !hairTileClearPipe_ ) {
				setError( errorOut, "Failed to build hairTileClearPipe", err );
				return false;
			}

			MTLTileRenderPipelineDescriptor* lightDesc = [MTLTileRenderPipelineDescriptor new];
			lightDesc.label = @"OrraHairTileLightPipe";
			lightDesc.tileFunction = lightFn;
			lightDesc.rasterSampleCount = 1u;
			lightDesc.threadgroupSizeMatchesTileSize = YES;
			hairTileLightPipe_ = [device_ newRenderPipelineStateWithTileDescriptor:lightDesc
																		   options:MTLPipelineOptionNone
																		reflection:nil
																			 error:&err];
			if ( !hairTileLightPipe_ ) {
				setError( errorOut, "Failed to build hairTileLightPipe", err );
				return false;
			}

			auto makeHairMeshPipe = [&]( MTLPixelFormat depthFmt,
										 __strong id<MTLRenderPipelineState>& dst ) -> bool {
				MTLMeshRenderPipelineDescriptor* md = [MTLMeshRenderPipelineDescriptor new];
				md.label =
					depthFmt == MTLPixelFormatInvalid ? @"OrraHairMeshNoDepth" : @"OrraHairMeshWithDepth";
				md.objectFunction = objFn;
				md.meshFunction = meshFn;
				md.fragmentFunction = fragFn;
				md.maxTotalThreadsPerObjectThreadgroup = 32u;
				md.maxTotalThreadsPerMeshThreadgroup = 32u;
				md.maxTotalThreadgroupsPerMeshGrid = 32u;
				md.objectThreadgroupSizeIsMultipleOfThreadExecutionWidth = YES;
				md.meshThreadgroupSizeIsMultipleOfThreadExecutionWidth = YES;
				md.rasterSampleCount = 1u;
				md.depthAttachmentPixelFormat = depthFmt;
				dst = [device_ newRenderPipelineStateWithMeshDescriptor:md
																options:MTLPipelineOptionNone
															 reflection:nil
																  error:&err];
				if ( !dst ) {
					setError( errorOut, "Failed to build hairMeshPipe", err );
					return false;
				}
				return true;
			};
			if ( !makeHairMeshPipe( MTLPixelFormatInvalid, hairMeshPipeNoDepth_ ) ||
				 !makeHairMeshPipe( MTLPixelFormatDepth32Float, hairMeshPipeWithDepth_ ) ) {
				return false;
			}

			const NSUInteger rawLen = std::max<NSUInteger>(
				{ NSUInteger( 64u ), hairTileClearPipe_.imageblockSampleLength,
				  hairTileLightPipe_.imageblockSampleLength, hairMeshPipeNoDepth_.imageblockSampleLength,
				  hairMeshPipeWithDepth_.imageblockSampleLength } );
			hairImageblockSampleLength_ = ( rawLen + 15u ) & ~NSUInteger( 15u );
		}

		// 5. Reversed-Z Depth Stencil States
		{
			MTLDepthStencilDescriptor* ds = [MTLDepthStencilDescriptor new];
			ds.depthCompareFunction = MTLCompareFunctionGreaterEqual;
			ds.depthWriteEnabled = YES;
			depthStencilState_ = [device_ newDepthStencilStateWithDescriptor:ds];

			ds.depthWriteEnabled = NO;
			hairDepthStencilState_ = [device_ newDepthStencilStateWithDescriptor:ds];
		}

		return true;
	}

	bool allocateTargets( std::string* errorOut ) {
		auto makeMemoryless2x = [&]( MTLPixelFormat fmt, uint32_t w, uint32_t h ) -> id<MTLTexture> {
			MTLTextureDescriptor* d =
				[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:fmt width:w height:h mipmapped:NO];
			d.textureType = MTLTextureType2DMultisample;
			d.sampleCount = 2u;
			d.storageMode = MTLStorageModeMemoryless;
			d.usage = MTLTextureUsageRenderTarget;
			return [device_ newTextureWithDescriptor:d];
		};
		auto makePrivate2D = [&]( MTLPixelFormat fmt, uint32_t w, uint32_t h,
								  MTLTextureUsage usage ) -> id<MTLTexture> {
			MTLTextureDescriptor* d =
				[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:fmt width:w height:h mipmapped:NO];
			d.storageMode = MTLStorageModePrivate;
			d.usage = usage;
			return [device_ newTextureWithDescriptor:d];
		};

		// Memoryless 2x MSAA Checkerboard Attachments (zero VRAM footprint!)
		cbColorMSAA_ = makeMemoryless2x( MTLPixelFormatRG11B10Float, cbMaxW_, displayH_ );
		cbMotionMSAA_ = makeMemoryless2x( MTLPixelFormatRGBA16Float, cbMaxW_, displayH_ );
		cbDepthCopyMSAA_ = makeMemoryless2x( MTLPixelFormatR32Float, cbMaxW_, displayH_ );
		cbDepthMSAA_ = makeMemoryless2x( MTLPixelFormatDepth32Float, cbMaxW_, displayH_ );

		// Placement MTLHeap aliasing disjoint transient targets:
		//   Group A: {cbColor_, cbMotion_, cbDepth_} (~66.4 MiB at 4K)
		//   Group B: {displayOutput_}                (~66.4 MiB at 4K)
		//   Group C: {reflectRaw_, reflectHitDist_}  (~24.9 MiB at 4K)
		// Saves 91.3 MiB VRAM at 4K via MTLEvent-synchronized placement aliasing!
		const MTLTextureUsage rwUsage = MTLTextureUsageShaderRead | MTLTextureUsageShaderWrite;
		auto makeHeapTexDesc = [&]( MTLPixelFormat fmt, uint32_t w, uint32_t h ) -> MTLTextureDescriptor* {
			MTLTextureDescriptor* d =
				[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:fmt width:w height:h mipmapped:NO];
			d.storageMode = MTLStorageModePrivate;
			d.hazardTrackingMode = MTLHazardTrackingModeUntracked;
			d.usage = rwUsage;
			return d;
		};

		MTLTextureDescriptor* dCbColor = makeHeapTexDesc( MTLPixelFormatRG11B10Float, cbMaxW_, displayH_ );
		MTLTextureDescriptor* dCbMotion = makeHeapTexDesc( MTLPixelFormatRGBA16Float, cbMaxW_, displayH_ );
		MTLTextureDescriptor* dCbDepth = makeHeapTexDesc( MTLPixelFormatR32Float, cbMaxW_, displayH_ );
		MTLTextureDescriptor* dDisplayOut = makeHeapTexDesc( MTLPixelFormatRGBA16Float, displayW_, displayH_ );
		MTLTextureDescriptor* dReflRaw = makeHeapTexDesc( MTLPixelFormatRGBA16Float, halfW_, halfH_ );
		MTLTextureDescriptor* dReflHit = makeHeapTexDesc( MTLPixelFormatRG16Float, halfW_, halfH_ );

		const MTLSizeAndAlign saCbColor = [device_ heapTextureSizeAndAlignWithDescriptor:dCbColor];
		const MTLSizeAndAlign saCbMotion = [device_ heapTextureSizeAndAlignWithDescriptor:dCbMotion];
		const MTLSizeAndAlign saCbDepth = [device_ heapTextureSizeAndAlignWithDescriptor:dCbDepth];
		const MTLSizeAndAlign saDisplayOut = [device_ heapTextureSizeAndAlignWithDescriptor:dDisplayOut];
		const MTLSizeAndAlign saReflRaw = [device_ heapTextureSizeAndAlignWithDescriptor:dReflRaw];
		const MTLSizeAndAlign saReflHit = [device_ heapTextureSizeAndAlignWithDescriptor:dReflHit];

		const NSUInteger offCbColor = 0u;
		const NSUInteger offCbMotion = alignUpNS( offCbColor + saCbColor.size, saCbMotion.align );
		const NSUInteger offCbDepth = alignUpNS( offCbMotion + saCbMotion.size, saCbDepth.align );
		const NSUInteger groupASize = offCbDepth + saCbDepth.size;
		const NSUInteger groupBSize = saDisplayOut.size;
		const NSUInteger offReflHit = alignUpNS( saReflRaw.size, saReflHit.align );
		const NSUInteger groupCSize = offReflHit + saReflHit.size;
		const NSUInteger heapSize = alignUpNS( std::max( { groupASize, groupBSize, groupCSize } ), 4096u );

		MTLHeapDescriptor* hd = [MTLHeapDescriptor new];
		hd.size = heapSize;
		hd.storageMode = MTLStorageModePrivate;
		hd.type = MTLHeapTypePlacement;
		hd.hazardTrackingMode = MTLHazardTrackingModeUntracked;
		transientHeap_ = [device_ newHeapWithDescriptor:hd];
		if ( !transientHeap_ ) {
			setError( errorOut, "Failed to allocate CheckerboardRenderer transient placement MTLHeap" );
			return false;
		}
		transientHeap_.label = @"OrraCheckerboard.TransientHeap";
		aliasEvent_ = [device_ newEvent];
		aliasEventVal_ = 0u;

		cbColor_ = [transientHeap_ newTextureWithDescriptor:dCbColor offset:offCbColor];
		cbMotion_ = [transientHeap_ newTextureWithDescriptor:dCbMotion offset:offCbMotion];
		cbDepth_ = [transientHeap_ newTextureWithDescriptor:dCbDepth offset:offCbDepth];
		displayOutput_ = [transientHeap_ newTextureWithDescriptor:dDisplayOut offset:0u];
		reflectRaw_ = [transientHeap_ newTextureWithDescriptor:dReflRaw offset:0u];
		reflectHitDist_ = [transientHeap_ newTextureWithDescriptor:dReflHit offset:offReflHit];

		// Private HDR (RG11B10F default for 4K VRAM/test parity, RGBA16Float opt-in for zero
		// 5-bit blue quantization) & R16F History Depth Ping-Pong Targets.
		for ( uint32_t i = 0u; i < 2u; ++i ) {
			historyColor_[i] = makePrivate2D( historyColorFormat_, displayW_, displayH_, rwUsage );
			historyDepth_[i] = makePrivate2D( MTLPixelFormatR16Float, displayW_, displayH_, rwUsage );
			reflectFiltered_[i] = nil;
		}

		// Reflection filtered history & TBDR hair targets allocate lazily on first use.
		hairLit_ = nil;
		hairMotion_ = nil;
		hairActiveTileMask_ = nil;
		hairActiveTileMaskBytes_ = 0u;
		hairMaskNeedsInit_ = true;
		nearest_.resetViews();

		// 1x1 White Dummy Atlas & 1-Quad Dummy Buffer for safe optional UI bindings
		{
			MTLTextureDescriptor* d =
				[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA8Unorm
																   width:1u
																  height:1u
															   mipmapped:NO];
			d.storageMode = MTLStorageModeShared;
			d.usage = MTLTextureUsageShaderRead;
			dummyWhiteTex_ = [device_ newTextureWithDescriptor:d];
			const uint32_t white = 0xffffffffu;
			[dummyWhiteTex_ replaceRegion:MTLRegionMake2D( 0u, 0u, 1u, 1u )
							  mipmapLevel:0u
								withBytes:&white
							  bytesPerRow:4u];
			UiQuad zeroQuad{};
			dummyUiQuadBuf_ = [device_ newBufferWithBytes:&zeroQuad
												   length:sizeof( zeroQuad )
												  options:MTLResourceStorageModeShared];
		}

		const bool ok = cbColorMSAA_ && cbMotionMSAA_ && cbDepthCopyMSAA_ && cbDepthMSAA_ && transientHeap_ &&
						aliasEvent_ && cbColor_ && cbMotion_ && cbDepth_ && historyColor_[0] &&
						historyColor_[1] && historyDepth_[0] && historyDepth_[1] && reflectRaw_ &&
						reflectHitDist_ && displayOutput_ && dummyWhiteTex_ && dummyUiQuadBuf_;
		if ( !ok ) {
			setError( errorOut, "Failed to allocate checkerboard / reflection / hair Metal textures" );
		}
		return ok;
	}

	id<MTLDevice> device_ = nil;
	MTLPixelFormat historyColorFormat_ = MTLPixelFormatRG11B10Float;
	uint32_t displayW_ = 0u;
	uint32_t displayH_ = 0u;
	uint32_t cbMaxW_ = 0u;
	uint32_t halfW_ = 0u;
	uint32_t halfH_ = 0u;
	uint32_t prevInternalW_ = 0u;
	uint32_t prevInternalH_ = 0u;
	uint32_t historyIdx_ = 0u;
	uint32_t reflectIdx_ = 0u;
	uint32_t frameParity_ = 0u;
	uint32_t frameIndex_ = 0u;
	NSUInteger hairImageblockSampleLength_ = 64u;

	CheckerboardTaaConfig taaConfig_{};
	DrsController drs_{};

	id<MTLRenderPipelineState> cbRenderPipe_ = nil;
	id<MTLRenderPipelineState> cbExtractTilePipe_ = nil;
	id<MTLComputePipelineState> cbResolvePipe_ = nil;
	id<MTLComputePipelineState> frameResolvePipe_ = nil;
	id<MTLComputePipelineState> composite4KPipe_ = nil;
	DepthPyramid nearest_;
	id<MTLComputePipelineState> hiZReflectPipe_ = nil;
	id<MTLComputePipelineState> hiZReflectFilterPipe_ = nil;
	id<MTLRenderPipelineState> hairTileClearPipe_ = nil;
	id<MTLRenderPipelineState> hairTileLightPipe_ = nil;
	id<MTLRenderPipelineState> hairMeshPipeNoDepth_ = nil;
	id<MTLRenderPipelineState> hairMeshPipeWithDepth_ = nil;
	id<MTLDepthStencilState> depthStencilState_ = nil;
	id<MTLDepthStencilState> hairDepthStencilState_ = nil;

	id<MTLHeap> transientHeap_ = nil;
	id<MTLEvent> aliasEvent_ = nil;
	uint64_t aliasEventVal_ = 0u;
	id<MTLTexture> cbColorMSAA_ = nil;
	id<MTLTexture> cbMotionMSAA_ = nil;
	id<MTLTexture> cbDepthCopyMSAA_ = nil;
	id<MTLTexture> cbDepthMSAA_ = nil;
	id<MTLTexture> cbColor_ = nil;
	id<MTLTexture> cbMotion_ = nil;
	id<MTLTexture> cbDepth_ = nil;
	id<MTLTexture> historyColor_[2] = { nil, nil };
	id<MTLTexture> historyDepth_[2] = { nil, nil };
	id<MTLTexture> reflectRaw_ = nil;
	id<MTLTexture> reflectHitDist_ = nil;
	mutable id<MTLTexture> reflectFiltered_[2] = { nil, nil };
	id<MTLTexture> displayOutput_ = nil;
	mutable id<MTLTexture> hairLit_ = nil;
	mutable id<MTLTexture> hairMotion_ = nil;
	mutable id<MTLBuffer> hairActiveTileMask_ = nil;
	mutable NSUInteger hairActiveTileMaskBytes_ = 0u;
	mutable bool hairMaskNeedsInit_ = true;
	id<MTLTexture> dummyWhiteTex_ = nil;
	id<MTLBuffer> dummyUiQuadBuf_ = nil;
};

#endif // __OBJC__

} // namespace engine::render::taa
