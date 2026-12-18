#pragma once
#ifndef ORRA_RENDER_NEURAL_DYNAMIC_4DGS_AND_NEURAL_ENGINE_RUNTIME_HPP
#define ORRA_RENDER_NEURAL_DYNAMIC_4DGS_AND_NEURAL_ENGINE_RUNTIME_HPP

// ============================================================================
// OrraMetal Cutting-Edge Pillar 4:
//   Dynamic 4D Gaussian Splatting (4DGS) & Volumetric Video Playback with
//   Temporal Deformation Fields & Relighting + Native Apple MPSGraph
//   Hardware-Accelerated Neural Runtime
//
// Host C++20 Engine + Mirrored JSON Configuration + Native Objective-C++
// MPSGraph & Metal 3.1 GPU Compute Engine.
//
// 100% engine-generic. Pure C++20 TUs compile cleanly without Objective-C;
// Objective-C++ TUs execute live Apple MPSGraph MLP graphs and Metal 3.1
// 4DGS compute pipelines directly on Apple Silicon hardware.
// ============================================================================

#include "Engine/Core/Config.hpp"
#include "Engine/Render/Neural/Dynamic4DGSAndNeuralEngineRuntime.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#ifdef __OBJC__
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#endif

#if defined( __OBJC__ ) && __has_include( <MetalPerformanceShadersGraph/MetalPerformanceShadersGraph.h> )
#import <MetalPerformanceShadersGraph/MetalPerformanceShadersGraph.h>
#define ORRA_D4GS_HAS_MPSGRAPH 1
#else
#define ORRA_D4GS_HAS_MPSGRAPH 0
#endif

namespace engine::render::neural {

inline constexpr std::string_view kDynamic4DGSConfigModulePath =
	"Render/Neural/Dynamic4DGSAndNeuralEngineRuntime";
inline constexpr std::string_view kDynamic4DGSEngineConfigKey =
	"Engine/Render/Neural/Dynamic4DGSAndNeuralEngineRuntime";

// ============================================================================
// Strict Engine JSON Configuration (Zero Hard-Coded Policy Limits!)
// ============================================================================

struct Dynamic4DGSAndNeuralEngineConfig {
	bool enabled = true;
	uint32_t renderWidth = 256u;
	uint32_t renderHeight = 144u;
	uint32_t max4DGaussians = 16384u;
	uint32_t temporalHexPlaneResolution = 32u;
	uint32_t maxActiveSplatsPerTile = 256u;
	uint32_t shDegree = 1u;
	float playbackDurationSec = 4.0f;
	uint32_t playbackLoopMode = kPlaybackLoop;
	float lowPassFilterEps = 0.3f;
	float minAlphaCutoff = 1.0f / 255.0f;
	float earlyOutTransmittance = 0.001f;
	float maxAlphaClamp = 0.99f;
	float depthCompositeEpsilon = 0.0001f;
	bool enableRelighting = true;
	bool enableDepthCompositing = true;
	uint32_t mpsGraphMaxBatchSize = 256u;
	uint32_t mpsGraphMaxHiddenDim = 128u;
	uint32_t mpsGraphMaxLayers = 8u;
	bool mpsGraphUseFp16 = false;
	float mpsGraphParityTolerance = 0.001f;
	uint32_t maxVramBudgetBytes = 16777216u;

	[[nodiscard]] bool operator==( const Dynamic4DGSAndNeuralEngineConfig& ) const noexcept = default;

	[[nodiscard]] static engine::core::ConfigResult<Dynamic4DGSAndNeuralEngineConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		Dynamic4DGSAndNeuralEngineConfig cfg{};
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );

		cfg.enabled = r.requireBool( "enabled" );
		cfg.renderWidth = r.requireUint( "render_width", 16u, 7680u );
		cfg.renderHeight = r.requireUint( "render_height", 16u, 4320u );
		cfg.max4DGaussians = r.requireUintAtLeast( "max_4d_gaussians", 1u, 16777216u );
		cfg.temporalHexPlaneResolution =
			r.requirePowerOfTwoUint( "temporal_hex_plane_resolution", 4u, 1024u );
		// Bounded only by Apple Silicon 32 KiB GPU threadgroup SRAM hardware ceiling.
		cfg.maxActiveSplatsPerTile =
			r.requirePowerOfTwoUint( "max_active_splats_per_tile", 16u, kD4gsHwMaxTileSplats );
		cfg.shDegree = r.requireUint( "sh_degree", 0u, 3u );
		cfg.playbackDurationSec = r.requireFloat( "playback_duration_sec", 0.01f, 86400.0f );

		const std::string loopStr = r.requireString( "playback_loop_mode" );
		if ( r.ok() ) {
			if ( loopStr == "clamp" ) {
				cfg.playbackLoopMode = kPlaybackClamp;
			} else if ( loopStr == "loop" ) {
				cfg.playbackLoopMode = kPlaybackLoop;
			} else if ( loopStr == "ping_pong" ) {
				cfg.playbackLoopMode = kPlaybackPingPong;
			} else {
				r.fail( engine::core::ConfigErrorCode::RangeViolation, "playback_loop_mode",
						"playback_loop_mode must be 'clamp', 'loop', or 'ping_pong'" );
			}
		}

		cfg.lowPassFilterEps = r.requireFloat( "low_pass_filter_eps", 1e-4f, 16.0f );
		cfg.minAlphaCutoff = r.requireFloat( "min_alpha_cutoff", 1e-6f, 0.5f );
		cfg.earlyOutTransmittance = r.requireFloat( "early_out_transmittance", 1e-6f, 0.25f );
		cfg.maxAlphaClamp = r.requireFloat( "max_alpha_clamp", 0.1f, 1.0f );
		cfg.depthCompositeEpsilon = r.requireFloat( "depth_composite_epsilon", 0.0f, 0.1f );
		cfg.enableRelighting = r.requireBool( "enable_relighting" );
		cfg.enableDepthCompositing = r.requireBool( "enable_depth_compositing" );

		cfg.mpsGraphMaxBatchSize = r.requireUintAtLeast( "mps_graph_max_batch_size", 1u, 1048576u );
		cfg.mpsGraphMaxHiddenDim = r.requireUintAtLeast( "mps_graph_max_hidden_dim", 1u, 16384u );
		cfg.mpsGraphMaxLayers = r.requireUint( "mps_graph_max_layers", 1u, 64u );
		cfg.mpsGraphUseFp16 = r.requireBool( "mps_graph_use_fp16" );
		cfg.mpsGraphParityTolerance = r.requireFloat( "mps_graph_parity_tolerance", 1e-6f, 0.25f );
		cfg.maxVramBudgetBytes = r.requireUintAtLeast( "max_vram_budget_bytes", 65536u, 2147483648u );

		if ( r.ok() && cfg.minAlphaCutoff >= cfg.maxAlphaClamp ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "min_alpha_cutoff",
					"min_alpha_cutoff must be strictly less than max_alpha_clamp" );
		}

		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<Dynamic4DGSAndNeuralEngineConfig>( std::move( st ).error() );
		}
		return engine::core::configOk<Dynamic4DGSAndNeuralEngineConfig>( cfg );
	}

	[[nodiscard]] static engine::core::ConfigResult<const Dynamic4DGSAndNeuralEngineConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<Dynamic4DGSAndNeuralEngineConfig>( kDynamic4DGSConfigModulePath );
	}
};

// ============================================================================
// VRAM Footprint Audit & Camera Reversed-Z Projection Utilities
// ============================================================================

struct Dynamic4DGSVramBreakdown {
	size_t gaussiansBytes = 0u;
	size_t evaluatedSplatsBytes = 0u;
	size_t hexPlanesBytes = 0u;
	size_t tileBinningBytes = 0u;
	size_t sceneAndOutputBytes = 0u;
	size_t mpsGraphIoBytes = 0u;

	[[nodiscard]] size_t total4DGSBytes() const noexcept {
		return gaussiansBytes + evaluatedSplatsBytes + hexPlanesBytes + tileBinningBytes + sceneAndOutputBytes;
	}

	[[nodiscard]] size_t totalBytes() const noexcept { return total4DGSBytes() + mpsGraphIoBytes; }
};

[[nodiscard]] inline Dynamic4DGSVramBreakdown
estimateDynamic4DGSVramBytes( const Dynamic4DGSAndNeuralEngineConfig& cfg ) noexcept {
	Dynamic4DGSVramBreakdown b{};
	if ( !cfg.enabled ) {
		return b;
	}
	const size_t tilesX = ( size_t( cfg.renderWidth ) + kD4gsTileSize - 1u ) / kD4gsTileSize;
	const size_t tilesY = ( size_t( cfg.renderHeight ) + kD4gsTileSize - 1u ) / kD4gsTileSize;
	const size_t tileCount = tilesX * tilesY;
	const size_t pixelCount = size_t( cfg.renderWidth ) * size_t( cfg.renderHeight );

	b.gaussiansBytes = size_t( cfg.max4DGaussians ) * sizeof( DynamicGaussian4DGpu );
	b.evaluatedSplatsBytes = size_t( cfg.max4DGaussians ) * sizeof( EvaluatedSplat2DGpu );
	b.hexPlanesBytes = size_t( kD4gsHexPlaneCount ) * size_t( cfg.temporalHexPlaneResolution ) *
					   size_t( cfg.temporalHexPlaneResolution ) * 4u * sizeof( float );
	b.tileBinningBytes = tileCount * sizeof( uint32_t ) + tileCount * sizeof( float ) +
						 tileCount * size_t( cfg.maxActiveSplatsPerTile ) * sizeof( uint32_t ) + 16u;
	// sceneColor (float4) + sceneDepth (float) + outPixels (float4) + RGBA16F texture (8 B/px)
	b.sceneAndOutputBytes = pixelCount * ( sizeof( simd_float4 ) + sizeof( float ) + sizeof( simd_float4 ) + 8u );
	// MPSGraph input + output shared staging buffers
	b.mpsGraphIoBytes = 2u * size_t( cfg.mpsGraphMaxBatchSize ) * size_t( cfg.mpsGraphMaxHiddenDim ) * sizeof( float );
	return b;
}

// Builds a right-handed view matrix with +Z_cam pointing forward (from eye toward target),
// +X_cam pointing right, and +Y_cam pointing up.
[[nodiscard]] inline simd_float4x4 buildLookAtForwardZ( simd_float3 eye, simd_float3 target,
														simd_float3 worldUp ) noexcept {
	const simd_float3 fwd = d4gsNormalize3( target - eye, simd_make_float3( 1.0f, 0.0f, 0.0f ) );
	simd_float3 upRef = d4gsNormalize3( worldUp, simd_make_float3( 0.0f, 0.0f, 1.0f ) );
	if ( std::fabs( simd_dot( fwd, upRef ) ) > 0.999f ) {
		upRef = ( std::fabs( fwd.z ) < 0.9f ) ? simd_make_float3( 0.0f, 0.0f, 1.0f )
											  : simd_make_float3( 0.0f, 1.0f, 0.0f );
	}
	const simd_float3 right = d4gsNormalize3( simd_cross( fwd, upRef ), simd_make_float3( 1.0f, 0.0f, 0.0f ) );
	const simd_float3 camUp = simd_cross( right, fwd );

	simd_float4x4 v = matrix_identity_float4x4;
	v.columns[0] = simd_make_float4( right.x, camUp.x, fwd.x, 0.0f );
	v.columns[1] = simd_make_float4( right.y, camUp.y, fwd.y, 0.0f );
	v.columns[2] = simd_make_float4( right.z, camUp.z, fwd.z, 0.0f );
	v.columns[3] = simd_make_float4( -simd_dot( right, eye ), -simd_dot( camUp, eye ), -simd_dot( fwd, eye ), 1.0f );
	return v;
}

// Builds a Metal Reversed-Z [0, 1] perspective matrix (+Z_cam forward):
// z_cam == nearZ -> ndcZ == 1.0; z_cam == farZ -> ndcZ == 0.0.
[[nodiscard]] inline simd_float4x4 buildReversedZPerspectiveMetal( float fovYRad, float aspect, float nearZ,
																   float farZ ) noexcept {
	const float safeAspect = std::max( aspect, 1e-4f );
	const float safeNear = std::max( nearZ, 1e-4f );
	const float safeFar = std::max( farZ, safeNear + 1e-2f );
	const float fy = 1.0f / std::max( std::tan( 0.5f * fovYRad ), 1e-4f );
	const float fx = fy / safeAspect;
	const float invSpan = 1.0f / ( safeFar - safeNear );
	const float a = -safeNear * invSpan;
	const float b = ( safeFar * safeNear ) * invSpan;

	simd_float4x4 p{};
	p.columns[0] = simd_make_float4( fx, 0.0f, 0.0f, 0.0f );
	p.columns[1] = simd_make_float4( 0.0f, fy, 0.0f, 0.0f );
	p.columns[2] = simd_make_float4( 0.0f, 0.0f, a, 1.0f );
	p.columns[3] = simd_make_float4( 0.0f, 0.0f, b, 0.0f );
	return p;
}

[[nodiscard]] inline simd_float4x4 buildLookAtReversedZViewProj( simd_float3 eye, simd_float3 target,
																 simd_float3 worldUp, float fovYRad, float aspect,
																 float nearZ, float farZ ) noexcept {
	const simd_float4x4 v = buildLookAtForwardZ( eye, target, worldUp );
	const simd_float4x4 p = buildReversedZPerspectiveMetal( fovYRad, aspect, nearZ, farZ );
	return simd_mul( p, v );
}

[[nodiscard]] inline float projectWorldPointReversedZ( simd_float4x4 viewProj, simd_float3 worldPos ) noexcept {
	const simd_float4 clip = simd_mul( viewProj, simd_make_float4( worldPos, 1.0f ) );
	if ( clip.w <= 1e-6f || !std::isfinite( clip.w ) ) {
		return -1.0f;
	}
	return clip.z / clip.w;
}

[[nodiscard]] inline Dynamic4DGSUniforms
makeDefault4DGSUniforms( const Dynamic4DGSAndNeuralEngineConfig& cfg, simd_float4x4 viewProj, simd_float3 cameraPos,
						 float timeSec, uint32_t gaussianCount,
						 simd_float3 lightDir = simd_make_float3( 0.0f, 0.0f, 1.0f ),
						 simd_float3 lightColor = simd_make_float3( 1.0f, 1.0f, 1.0f ),
						 simd_float3 ambientColor = simd_make_float3( 0.15f, 0.15f, 0.15f ) ) noexcept {
	Dynamic4DGSUniforms u{};
	u.viewProj = viewProj;
	u.cameraPosAndTime = simd_make_float4( cameraPos, timeSec );
	u.viewportAndDepthEps = simd_make_float4( float( cfg.renderWidth ), float( cfg.renderHeight ),
											  cfg.depthCompositeEpsilon, cfg.lowPassFilterEps );
	const simd_float3 unitL = d4gsNormalize3( lightDir, simd_make_float3( 0.0f, 0.0f, 1.0f ) );
	u.lightDirAndMinAlpha = simd_make_float4( unitL, cfg.minAlphaCutoff );
	u.lightColorAndEarlyOut = simd_make_float4( lightColor, cfg.earlyOutTransmittance );
	u.ambientColorAndMaxAlpha = simd_make_float4( ambientColor, cfg.maxAlphaClamp );
	u.enableRelighting = cfg.enableRelighting ? 1u : 0u;
	u.depthCompositeEnable = cfg.enableDepthCompositing ? 1u : 0u;
	u.gaussianCount = std::min( gaussianCount, cfg.max4DGaussians );
	uint32_t lowFlags = kD4gsUniformFlagTileBinning | kD4gsUniformFlagHexPlaneEnabled;
	if ( cfg.shDegree >= 1u ) {
		lowFlags |= kD4gsUniformFlagViewDependentSh;
	}
	u.flags = d4gsPackInvDurationIntoFlags( lowFlags, cfg.playbackDurationSec );
	return u;
}

[[nodiscard]] inline Dynamic4DGSTileMeta make4DGSTileMeta( const Dynamic4DGSAndNeuralEngineConfig& cfg, uint32_t width,
														   uint32_t height ) noexcept {
	Dynamic4DGSTileMeta meta{};
	meta.tilesX = ( width + kD4gsTileSize - 1u ) / kD4gsTileSize;
	meta.tilesY = ( height + kD4gsTileSize - 1u ) / kD4gsTileSize;
	meta.maxSplatsPerTile = std::min( cfg.maxActiveSplatsPerTile, kD4gsHwMaxTileSplats );
	meta.hexResAndSh = ( cfg.temporalHexPlaneResolution & 0xFFFFu ) | ( ( cfg.shDegree & 0xFFFFu ) << 16u );
	return meta;
}

// ============================================================================
// Pure C++20 Host Engine: Zero-Cost Disabled Path, Deterministic 4DGS Playback,
// Preallocated Zero-Alloc CPU Reference 4DGS & MLP Evaluator
// ============================================================================

class Dynamic4DGSAndNeuralEngine {
public:
	Dynamic4DGSAndNeuralEngine() = default;

	bool initialize( const Dynamic4DGSAndNeuralEngineConfig& cfg ) {
		shutdown();
		cfg_ = cfg;
		playbackUnwrappedSec_ = 0.0;
		playbackTimeSec_ = 0.0f;
		if ( !cfg_.enabled ) {
			telemetry_.backendKind = kBackendDisabled;
			return true;
		}

		tilesX_ = ( cfg_.renderWidth + kD4gsTileSize - 1u ) / kD4gsTileSize;
		tilesY_ = ( cfg_.renderHeight + kD4gsTileSize - 1u ) / kD4gsTileSize;
		const size_t tileCount = size_t( tilesX_ ) * size_t( tilesY_ );
		const size_t pixelCount = size_t( cfg_.renderWidth ) * size_t( cfg_.renderHeight );
		const size_t hexCount = size_t( kD4gsHexPlaneCount ) * size_t( cfg_.temporalHexPlaneResolution ) *
								size_t( cfg_.temporalHexPlaneResolution ) * 4u;
		const size_t mlpScratchCount = size_t( cfg_.mpsGraphMaxBatchSize ) * size_t( cfg_.mpsGraphMaxHiddenDim );

		gaussians_.assign( cfg_.max4DGaussians, DynamicGaussian4DGpu{} );
		evaluatedSplats_.assign( cfg_.max4DGaussians, EvaluatedSplat2DGpu{} );
		hexPlanes_.assign( hexCount, 0.0f );
		tileCounts_.assign( tileCount, 0u );
		tileMinSceneDepth_.assign( tileCount, 0.0f );
		tileIndices_.assign( tileCount * size_t( cfg_.maxActiveSplatsPerTile ), 0u );
		tileSortOrder_.assign( cfg_.maxActiveSplatsPerTile, 0u );
		sceneColor_.assign( pixelCount, simd_make_float4( 0.0f, 0.0f, 0.0f, 1.0f ) );
		sceneDepth_.assign( pixelCount, 0.0f );
		outputPixels_.assign( pixelCount, simd_make_float4( 0.0f, 0.0f, 0.0f, 0.0f ) );
		mlpScratchA_.assign( mlpScratchCount, 0.0f );
		mlpScratchB_.assign( mlpScratchCount, 0.0f );

		activeGaussianCount_ = 0u;
		lastEvaluatedCount_ = 0u;
		initialized_ = true;
		telemetry_ = NeuralRuntimeTelemetry{};
		telemetry_.backendKind = kBackendCpuReference;
		return true;
	}

	void shutdown() noexcept {
		gaussians_.clear();
		gaussians_.shrink_to_fit();
		evaluatedSplats_.clear();
		evaluatedSplats_.shrink_to_fit();
		hexPlanes_.clear();
		hexPlanes_.shrink_to_fit();
		tileCounts_.clear();
		tileCounts_.shrink_to_fit();
		tileMinSceneDepth_.clear();
		tileMinSceneDepth_.shrink_to_fit();
		tileIndices_.clear();
		tileIndices_.shrink_to_fit();
		tileSortOrder_.clear();
		tileSortOrder_.shrink_to_fit();
		sceneColor_.clear();
		sceneColor_.shrink_to_fit();
		sceneDepth_.clear();
		sceneDepth_.shrink_to_fit();
		outputPixels_.clear();
		outputPixels_.shrink_to_fit();
		mlpScratchA_.clear();
		mlpScratchA_.shrink_to_fit();
		mlpScratchB_.clear();
		mlpScratchB_.shrink_to_fit();

		activeGaussianCount_ = 0u;
		lastEvaluatedCount_ = 0u;
		tilesX_ = 0u;
		tilesY_ = 0u;
		playbackUnwrappedSec_ = 0.0;
		playbackTimeSec_ = 0.0f;
		initialized_ = false;
		telemetry_ = NeuralRuntimeTelemetry{};
		telemetry_.backendKind = kBackendDisabled;
	}

	[[nodiscard]] bool isEnabled() const noexcept { return initialized_ && cfg_.enabled; }
	[[nodiscard]] const Dynamic4DGSAndNeuralEngineConfig& config() const noexcept { return cfg_; }
	[[nodiscard]] const NeuralRuntimeTelemetry& telemetry() const noexcept { return telemetry_; }

	[[nodiscard]] size_t cpuAllocatedBytes() const noexcept {
		return gaussians_.capacity() * sizeof( DynamicGaussian4DGpu ) +
			   evaluatedSplats_.capacity() * sizeof( EvaluatedSplat2DGpu ) + hexPlanes_.capacity() * sizeof( float ) +
			   tileCounts_.capacity() * sizeof( uint32_t ) + tileMinSceneDepth_.capacity() * sizeof( float ) +
			   tileIndices_.capacity() * sizeof( uint32_t ) + tileSortOrder_.capacity() * sizeof( uint32_t ) +
			   sceneColor_.capacity() * sizeof( simd_float4 ) + sceneDepth_.capacity() * sizeof( float ) +
			   outputPixels_.capacity() * sizeof( simd_float4 ) + mlpScratchA_.capacity() * sizeof( float ) +
			   mlpScratchB_.capacity() * sizeof( float );
	}

	// Deterministic volumetric-video playback / scrubbing ([0..duration], clamp / loop / ping-pong).
	[[nodiscard]] static float wrapPlaybackTime( float rawTimeSec, float durationSec, uint32_t loopMode ) noexcept {
		const float dur = std::max( durationSec, 1e-4f );
		if ( !std::isfinite( rawTimeSec ) ) {
			return 0.0f;
		}
		if ( loopMode == kPlaybackClamp ) {
			return std::clamp( rawTimeSec, 0.0f, dur );
		}
		if ( loopMode == kPlaybackPingPong ) {
			const float period = 2.0f * dur;
			float phase = std::fmod( rawTimeSec, period );
			if ( phase < 0.0f ) {
				phase += period;
			}
			return ( phase <= dur ) ? phase : ( period - phase );
		}
		// Default: kPlaybackLoop
		float phase = std::fmod( rawTimeSec, dur );
		if ( phase < 0.0f ) {
			phase += dur;
		}
		return phase;
	}

	void setPlaybackTime( float rawTimeSec ) noexcept {
		const double dur = static_cast<double>( std::max( cfg_.playbackDurationSec, 1e-4f ) );
		if ( !std::isfinite( rawTimeSec ) ) {
			playbackUnwrappedSec_ = 0.0;
			playbackTimeSec_ = 0.0f;
			return;
		}
		if ( cfg_.playbackLoopMode == kPlaybackClamp ) {
			playbackUnwrappedSec_ = std::clamp( static_cast<double>( rawTimeSec ), 0.0, dur );
		} else if ( cfg_.playbackLoopMode == kPlaybackPingPong ) {
			const double period = 2.0 * dur;
			double phase = std::fmod( static_cast<double>( rawTimeSec ), period );
			if ( phase < 0.0 ) {
				phase += period;
			}
			playbackUnwrappedSec_ = phase;
		} else {
			double phase = std::fmod( static_cast<double>( rawTimeSec ), dur );
			if ( phase < 0.0 ) {
				phase += dur;
			}
			playbackUnwrappedSec_ = phase;
		}
		playbackTimeSec_ =
			wrapPlaybackTime( static_cast<float>( playbackUnwrappedSec_ ), cfg_.playbackDurationSec,
							  cfg_.playbackLoopMode );
	}

	void advancePlayback( float dtSec ) noexcept {
		if ( !isEnabled() || !std::isfinite( dtSec ) ) {
			return;
		}
		const double dur = static_cast<double>( std::max( cfg_.playbackDurationSec, 1e-4f ) );
		double next = playbackUnwrappedSec_ + static_cast<double>( dtSec );
		if ( cfg_.playbackLoopMode == kPlaybackClamp ) {
			next = std::clamp( next, 0.0, dur );
		} else if ( cfg_.playbackLoopMode == kPlaybackPingPong ) {
			const double period = 2.0 * dur;
			next = std::fmod( next, period );
			if ( next < 0.0 ) {
				next += period;
			}
		} else {
			next = std::fmod( next, dur );
			if ( next < 0.0 ) {
				next += dur;
			}
		}
		playbackUnwrappedSec_ = next;
		playbackTimeSec_ =
			wrapPlaybackTime( static_cast<float>( playbackUnwrappedSec_ ), cfg_.playbackDurationSec,
							  cfg_.playbackLoopMode );
	}

	[[nodiscard]] float playbackTimeSec() const noexcept { return playbackTimeSec_; }

	// Zero-alloc data upload into preallocated host workspace.
	uint32_t uploadGaussians( std::span<const DynamicGaussian4DGpu> src ) noexcept {
		if ( !isEnabled() ) {
			return 0u;
		}
		const uint32_t count =
			static_cast<uint32_t>( std::min<size_t>( src.size(), gaussians_.size() ) );
		if ( count > 0u ) {
			std::memcpy( gaussians_.data(), src.data(), size_t( count ) * sizeof( DynamicGaussian4DGpu ) );
		}
		activeGaussianCount_ = count;
		telemetry_.activeSplats = count;
		return count;
	}

	void uploadHexPlaneFeatures( std::span<const float> features ) noexcept {
		if ( !isEnabled() ) {
			return;
		}
		std::fill( hexPlanes_.begin(), hexPlanes_.end(), 0.0f );
		const size_t n = std::min( features.size(), hexPlanes_.size() );
		if ( n > 0u ) {
			std::memcpy( hexPlanes_.data(), features.data(), n * sizeof( float ) );
		}
	}

	void uploadSceneColorAndDepth( std::span<const simd_float4> sceneColor,
								   std::span<const float> sceneDepth ) noexcept {
		if ( !isEnabled() ) {
			return;
		}
		const size_t nCol = std::min( sceneColor.size(), sceneColor_.size() );
		if ( nCol > 0u ) {
			std::memcpy( sceneColor_.data(), sceneColor.data(), nCol * sizeof( simd_float4 ) );
		}
		const size_t nDep = std::min( sceneDepth.size(), sceneDepth_.size() );
		if ( nDep > 0u ) {
			std::memcpy( sceneDepth_.data(), sceneDepth.data(), nDep * sizeof( float ) );
		}
	}

	// Zero-allocation CPU reference 4DGS evaluation & tile binning (exact parity with Metal kernel 1).
	bool evaluate4DGaussiansCpu( const Dynamic4DGSUniforms& uniforms ) noexcept {
		if ( !isEnabled() ) {
			return false;
		}
		const uint32_t w = std::min( static_cast<uint32_t>( std::max( uniforms.viewportAndDepthEps.x, 0.0f ) ),
									 cfg_.renderWidth );
		const uint32_t h = std::min( static_cast<uint32_t>( std::max( uniforms.viewportAndDepthEps.y, 0.0f ) ),
									 cfg_.renderHeight );
		if ( w == 0u || h == 0u ) {
			return false;
		}
		Dynamic4DGSUniforms safeU = uniforms;
		safeU.viewportAndDepthEps.x = float( w );
		safeU.viewportAndDepthEps.y = float( h );
		if ( ( safeU.flags >> 16u ) == 0u ) {
			safeU.flags = d4gsPackInvDurationIntoFlags( safeU.flags, cfg_.playbackDurationSec );
		}
		const uint32_t count = std::min( uniforms.gaussianCount, activeGaussianCount_ );
		safeU.gaussianCount = count;
		lastEvaluatedCount_ = count;

		const Dynamic4DGSTileMeta meta = make4DGSTileMeta( cfg_, w, h );
		const uint32_t totalTiles = meta.tilesX * meta.tilesY;
		if ( totalTiles <= tileCounts_.size() ) {
			std::fill_n( tileCounts_.data(), totalTiles, 0u );
		}
		// Precompute per-tile minimum Reversed-Z scene depth (mirrors GPU Kernel 0).
		for ( uint32_t ty = 0u; ty < meta.tilesY; ++ty ) {
			const uint32_t yStart = ty * kD4gsTileSize;
			const uint32_t yEnd = std::min( yStart + kD4gsTileSize, h );
			for ( uint32_t tx = 0u; tx < meta.tilesX; ++tx ) {
				const uint32_t xStart = tx * kD4gsTileSize;
				const uint32_t xEnd = std::min( xStart + kD4gsTileSize, w );
				float minD = 1e30f;
				for ( uint32_t y = yStart; y < yEnd; ++y ) {
					for ( uint32_t x = xStart; x < xEnd; ++x ) {
						const float rawD = sceneDepth_[size_t( y ) * w + x];
						const float d = ( std::isfinite( rawD ) && rawD >= 0.0f ) ? rawD : 0.0f;
						minD = std::min( minD, d );
					}
				}
				const uint32_t tileId = ty * meta.tilesX + tx;
				if ( tileId < tileMinSceneDepth_.size() ) {
					tileMinSceneDepth_[tileId] = ( minD < 1e20f ) ? minD : 0.0f;
				}
			}
		}

		uint32_t visible = 0u;
		const float invTile = 1.0f / float( kD4gsTileSize );
		const float depthEps = std::max( safeU.viewportAndDepthEps.z, 0.0f );
		const int tilesX = static_cast<int>( meta.tilesX );
		const int tilesY = static_cast<int>( meta.tilesY );
		const uint32_t maxPerTile = meta.maxSplatsPerTile;

		for ( uint32_t i = 0u; i < count; ++i ) {
			const EvaluatedSplat2DGpu sp = d4gsEvaluateGaussian4D( gaussians_[i], i, safeU, meta, hexPlanes_.data() );
			evaluatedSplats_[i] = sp;
			if ( sp.radiusPx <= 0.0f || sp.alpha <= safeU.lightDirAndMinAlpha.w ) {
				continue;
			}
			++visible;
			if ( ( safeU.flags & kD4gsUniformFlagTileBinning ) == 0u || meta.tilesX == 0u || meta.tilesY == 0u ||
				 maxPerTile == 0u ) {
				continue;
			}
			const int minTX = std::clamp( static_cast<int>( std::floor( ( sp.screenPosX - sp.radiusPx ) * invTile ) ),
										  0, tilesX - 1 );
			const int maxTX = std::clamp( static_cast<int>( std::floor( ( sp.screenPosX + sp.radiusPx ) * invTile ) ),
										  0, tilesX - 1 );
			const int minTY = std::clamp( static_cast<int>( std::floor( ( sp.screenPosY - sp.radiusPx ) * invTile ) ),
										  0, tilesY - 1 );
			const int maxTY = std::clamp( static_cast<int>( std::floor( ( sp.screenPosY + sp.radiusPx ) * invTile ) ),
										  0, tilesY - 1 );
			for ( int ty = minTY; ty <= maxTY; ++ty ) {
				for ( int tx = minTX; tx <= maxTX; ++tx ) {
					const uint32_t tileId = static_cast<uint32_t>( ty ) * meta.tilesX + static_cast<uint32_t>( tx );
					if ( safeU.depthCompositeEnable != 0u &&
						 sp.depthZ < ( tileMinSceneDepth_[tileId] - depthEps ) ) {
						continue;
					}
					const uint32_t slot = tileCounts_[tileId]++;
					if ( slot < maxPerTile ) {
						tileIndices_[size_t( tileId ) * size_t( maxPerTile ) + size_t( slot )] = i;
					}
				}
			}
		}

		telemetry_.activeSplats = count;
		telemetry_.visibleSplats = visible;
		return true;
	}

	// Zero-allocation CPU reference tiled Reversed-Z depth compositing (exact parity with Metal kernel 2).
	bool compositeTilesWithDepthCpu( const Dynamic4DGSUniforms& uniforms ) noexcept {
		if ( !isEnabled() ) {
			return false;
		}
		const uint32_t w = std::min( static_cast<uint32_t>( std::max( uniforms.viewportAndDepthEps.x, 0.0f ) ),
									 cfg_.renderWidth );
		const uint32_t h = std::min( static_cast<uint32_t>( std::max( uniforms.viewportAndDepthEps.y, 0.0f ) ),
									 cfg_.renderHeight );
		if ( w == 0u || h == 0u ) {
			return false;
		}

		const Dynamic4DGSTileMeta meta = make4DGSTileMeta( cfg_, w, h );
		const uint32_t maxPerTile = meta.maxSplatsPerTile;
		const float depthEps = std::max( uniforms.viewportAndDepthEps.z, 0.0f );
		const float minAlpha = uniforms.lightDirAndMinAlpha.w;
		const float earlyOutT = uniforms.lightColorAndEarlyOut.w;
		const float maxAlpha = uniforms.ambientColorAndMaxAlpha.w;

		const float invTile = 1.0f / float( kD4gsTileSize );
		const int tilesXi = static_cast<int>( meta.tilesX );
		const int tilesYi = static_cast<int>( meta.tilesY );

		for ( uint32_t ty = 0u; ty < meta.tilesY; ++ty ) {
			for ( uint32_t tx = 0u; tx < meta.tilesX; ++tx ) {
				const uint32_t tileId = ty * meta.tilesX + tx;
				const uint32_t rawCount = tileCounts_[tileId];
				uint32_t count = std::min( rawCount, maxPerTile );
				if ( rawCount <= maxPerTile ) {
					const uint32_t* tileBase = tileIndices_.data() + size_t( tileId ) * size_t( maxPerTile );
					for ( uint32_t i = 0u; i < count; ++i ) {
						tileSortOrder_[i] = tileBase[i];
					}
					// Sort descending by Reversed-Z depthZ (nearest first), tie-break ascending gaussianIdx.
					std::sort( tileSortOrder_.begin(), tileSortOrder_.begin() + static_cast<std::ptrdiff_t>( count ),
							   [&]( uint32_t a, uint32_t b ) noexcept {
								   const float dA = evaluatedSplats_[a].depthZ;
								   const float dB = evaluatedSplats_[b].depthZ;
								   if ( dA != dB ) {
									   return dA > dB;
								   }
								   return a < b;
							   } );
				} else {
					// Append-order-independent overflow fallback (exact parity with GPU Kernel 2):
					// select top-maxPerTile nearest unoccluded splats overlapping (tx, ty) with 0 heap allocs.
					uint32_t filled = 0u;
					const float tileMinD = tileMinSceneDepth_[tileId];
					const int txi = static_cast<int>( tx );
					const int tyi = static_cast<int>( ty );
					for ( uint32_t sIdx = 0u; sIdx < lastEvaluatedCount_; ++sIdx ) {
						const EvaluatedSplat2DGpu& sp = evaluatedSplats_[sIdx];
						if ( sp.radiusPx <= 0.0f || sp.alpha <= minAlpha ) {
							continue;
						}
						if ( uniforms.depthCompositeEnable != 0u && sp.depthZ < ( tileMinD - depthEps ) ) {
							continue;
						}
						const int minTX =
							std::clamp( static_cast<int>( std::floor( ( sp.screenPosX - sp.radiusPx ) * invTile ) ), 0,
										tilesXi - 1 );
						const int maxTX =
							std::clamp( static_cast<int>( std::floor( ( sp.screenPosX + sp.radiusPx ) * invTile ) ), 0,
										tilesXi - 1 );
						const int minTY =
							std::clamp( static_cast<int>( std::floor( ( sp.screenPosY - sp.radiusPx ) * invTile ) ), 0,
										tilesYi - 1 );
						const int maxTY =
							std::clamp( static_cast<int>( std::floor( ( sp.screenPosY + sp.radiusPx ) * invTile ) ), 0,
										tilesYi - 1 );
						if ( txi < minTX || txi > maxTX || tyi < minTY || tyi > maxTY ) {
							continue;
						}
						if ( filled == maxPerTile ) {
							const uint32_t worstIdx = tileSortOrder_[maxPerTile - 1u];
							const float worstD = evaluatedSplats_[worstIdx].depthZ;
							if ( sp.depthZ < worstD || ( sp.depthZ == worstD && sIdx >= worstIdx ) ) {
								continue;
							}
						} else {
							++filled;
						}
						uint32_t pos = filled - 1u;
						while ( pos > 0u ) {
							const uint32_t prevIdx = tileSortOrder_[pos - 1u];
							const float prevD = evaluatedSplats_[prevIdx].depthZ;
							if ( prevD > sp.depthZ || ( prevD == sp.depthZ && prevIdx < sIdx ) ) {
								break;
							}
							tileSortOrder_[pos] = prevIdx;
							--pos;
						}
						tileSortOrder_[pos] = sIdx;
					}
					count = filled;
				}

				const uint32_t yStart = ty * kD4gsTileSize;
				const uint32_t yEnd = std::min( yStart + kD4gsTileSize, h );
				const uint32_t xStart = tx * kD4gsTileSize;
				const uint32_t xEnd = std::min( xStart + kD4gsTileSize, w );

				for ( uint32_t y = yStart; y < yEnd; ++y ) {
					for ( uint32_t x = xStart; x < xEnd; ++x ) {
						const uint32_t pixIdx = y * w + x;
						const simd_float4 bg = sceneColor_[pixIdx];
						const float bgDepth = sceneDepth_[pixIdx];
						const float pxX = float( x ) + 0.5f;
						const float pxY = float( y ) + 0.5f;

						float accR = 0.0f;
						float accG = 0.0f;
						float accB = 0.0f;
						float transmittance = 1.0f;

						for ( uint32_t i = 0u; i < count; ++i ) {
							const EvaluatedSplat2DGpu& sp = evaluatedSplats_[tileSortOrder_[i]];
							if ( uniforms.depthCompositeEnable != 0u && sp.depthZ < ( bgDepth - depthEps ) ) {
								break;
							}
							const float a = d4gsEvaluateSplatAlphaAtPixel( sp, pxX, pxY, maxAlpha );
							if ( a < minAlpha ) {
								continue;
							}
							accR += transmittance * a * sp.colorR;
							accG += transmittance * a * sp.colorG;
							accB += transmittance * a * sp.colorB;
							transmittance *= ( 1.0f - a );
							if ( transmittance < earlyOutT ) {
								break;
							}
						}

						const float bgR = std::isfinite( bg.x ) ? std::max( bg.x, 0.0f ) : 0.0f;
						const float bgG = std::isfinite( bg.y ) ? std::max( bg.y, 0.0f ) : 0.0f;
						const float bgB = std::isfinite( bg.z ) ? std::max( bg.z, 0.0f ) : 0.0f;
						const float outR = std::isfinite( accR + transmittance * bgR )
											   ? std::max( accR + transmittance * bgR, 0.0f )
											   : 0.0f;
						const float outG = std::isfinite( accG + transmittance * bgG )
											   ? std::max( accG + transmittance * bgG, 0.0f )
											   : 0.0f;
						const float outB = std::isfinite( accB + transmittance * bgB )
											   ? std::max( accB + transmittance * bgB, 0.0f )
											   : 0.0f;
						const float cov = std::clamp( 1.0f - transmittance, 0.0f, 1.0f );
						outputPixels_[pixIdx] = simd_make_float4( outR, outG, outB, cov );
					}
				}
			}
		}
		return true;
	}

	// Zero-allocation CPU reference MLP inference using preallocated workspace scratch buffers.
	bool evaluateMlpCpu( std::span<const NeuralMlpLayerSpec> layers, std::span<const float> weights,
						 std::span<const float> biases, std::span<const float> input, std::span<float> output,
						 uint32_t batchSize ) noexcept {
		if ( !isEnabled() || layers.empty() || layers.size() > cfg_.mpsGraphMaxLayers ||
			 batchSize == 0u || batchSize > cfg_.mpsGraphMaxBatchSize ) {
			return false;
		}
		for ( const NeuralMlpLayerSpec& layer : layers ) {
			if ( layer.inDim > cfg_.mpsGraphMaxHiddenDim || layer.outDim > cfg_.mpsGraphMaxHiddenDim ) {
				return false;
			}
		}
		const auto t0 = std::chrono::steady_clock::now();
		const bool ok = d4gsEvaluateMlpReference( layers, weights, biases, input, output, batchSize, mlpScratchA_,
												  mlpScratchB_ );
		const auto t1 = std::chrono::steady_clock::now();
		if ( ok ) {
			telemetry_.lastInferenceUs =
				std::chrono::duration<float, std::micro>( t1 - t0 ).count();
			telemetry_.backendKind = kBackendCpuReference;
		}
		return ok;
	}

	[[nodiscard]] std::span<const EvaluatedSplat2DGpu> evaluatedSplats( uint32_t count ) const noexcept {
		return std::span<const EvaluatedSplat2DGpu>( evaluatedSplats_.data(),
													 std::min<size_t>( count, evaluatedSplats_.size() ) );
	}

	[[nodiscard]] std::span<const simd_float4> outputPixels() const noexcept { return outputPixels_; }

private:
	Dynamic4DGSAndNeuralEngineConfig cfg_{};
	bool initialized_ = false;
	uint32_t activeGaussianCount_ = 0u;
	uint32_t lastEvaluatedCount_ = 0u;
	uint32_t tilesX_ = 0u;
	uint32_t tilesY_ = 0u;
	double playbackUnwrappedSec_ = 0.0;
	float playbackTimeSec_ = 0.0f;
	NeuralRuntimeTelemetry telemetry_{};

	std::vector<DynamicGaussian4DGpu> gaussians_{};
	std::vector<EvaluatedSplat2DGpu> evaluatedSplats_{};
	std::vector<float> hexPlanes_{};
	std::vector<uint32_t> tileCounts_{};
	std::vector<float> tileMinSceneDepth_{};
	std::vector<uint32_t> tileIndices_{};
	std::vector<uint32_t> tileSortOrder_{};
	std::vector<simd_float4> sceneColor_{};
	std::vector<float> sceneDepth_{};
	std::vector<simd_float4> outputPixels_{};
	std::vector<float> mlpScratchA_{};
	std::vector<float> mlpScratchB_{};
};

// ============================================================================
// Objective-C++ Native Apple MPSGraph Runner + Metal 3.1 4DGS GPU Engine
// ============================================================================

#ifdef __OBJC__

class MpsGraphNeuralRunner {
public:
	MpsGraphNeuralRunner() = default;

	bool initialize( id<MTLDevice> dev, const Dynamic4DGSAndNeuralEngineConfig& cfg,
					 std::string* errorOut = nullptr ) {
		shutdown();
		cfg_ = cfg;
		if ( !cfg_.enabled ) {
			backendKind_ = kBackendDisabled;
			return true;
		}
		if ( dev == nil ) {
			setError( errorOut, "MpsGraphNeuralRunner requires valid MTLDevice" );
			return false;
		}
#if ORRA_D4GS_HAS_MPSGRAPH
		if ( @available( macOS 12.0, * ) ) {
			device_ = dev;
			MPSGraphDevice* gDev = [MPSGraphDevice deviceWithMTLDevice:dev];
			if ( gDev == nil ) {
				setError( errorOut, "Failed creating MPSGraphDevice from MTLDevice" );
				shutdown();
				return false;
			}
			graphDevice_ = gDev;
			backendKind_ = kBackendMpsGraph;
			return true;
		}
#endif
		setError( errorOut, "MetalPerformanceShadersGraph requires macOS 12.0+" );
		return false;
	}

	void shutdown() noexcept {
		device_ = nil;
		graphDevice_ = nil;
		executable_ = nil;
		inputBuf_ = nil;
		outputBuf_ = nil;
		inputTensorData_ = nil;
		outputTensorData_ = nil;
		inputArray_ = nil;
		outputArray_ = nil;
		batchSize_ = 0u;
		inputDim_ = 0u;
		outputDim_ = 0u;
		gpuAllocatedBytes_ = 0u;
		runCount_ = 0u;
		lastInferenceUs_ = 0.0f;
		compiled_ = false;
		backendKind_ = kBackendDisabled;
	}

	// Builds and compiles a multi-layer MLP directly into a cached Apple MPSGraphExecutable.
	bool compileMlp( std::span<const NeuralMlpLayerSpec> layers, std::span<const float> weights,
					 std::span<const float> biases, uint32_t batchSize, std::string* errorOut = nullptr ) {
		if ( !cfg_.enabled ) {
			setError( errorOut, "MpsGraphNeuralRunner is disabled in configuration" );
			return false;
		}
		if ( device_ == nil || graphDevice_ == nil ) {
			setError( errorOut, "MpsGraphNeuralRunner is not initialized" );
			return false;
		}
		if ( layers.empty() || layers.size() > cfg_.mpsGraphMaxLayers ) {
			setError( errorOut, "MLP layer count outside configured mps_graph_max_layers range" );
			return false;
		}
		if ( batchSize == 0u || batchSize > cfg_.mpsGraphMaxBatchSize ) {
			setError( errorOut, "MLP batchSize outside configured mps_graph_max_batch_size range" );
			return false;
		}
		for ( size_t li = 0u; li < layers.size(); ++li ) {
			const NeuralMlpLayerSpec& layer = layers[li];
			if ( layer.inDim == 0u || layer.outDim == 0u || layer.inDim > cfg_.mpsGraphMaxHiddenDim ||
				 layer.outDim > cfg_.mpsGraphMaxHiddenDim ) {
				setError( errorOut, "MLP layer dimensions exceed configured mps_graph_max_hidden_dim" );
				return false;
			}
			if ( li > 0u && layer.inDim != layers[li - 1u].outDim ) {
				setError( errorOut, "Adjacent MLP layer dimensions do not match" );
				return false;
			}
			const size_t wCount = size_t( layer.inDim ) * size_t( layer.outDim );
			if ( size_t( layer.weightOffset ) > weights.size() ||
				 wCount > weights.size() - size_t( layer.weightOffset ) ) {
				setError( errorOut, "MLP layer weightOffset out of bounds" );
				return false;
			}
			if ( size_t( layer.biasOffset ) > biases.size() ||
				 size_t( layer.outDim ) > biases.size() - size_t( layer.biasOffset ) ) {
				setError( errorOut, "MLP layer biasOffset out of bounds" );
				return false;
			}
		}

#if ORRA_D4GS_HAS_MPSGRAPH
		if ( @available( macOS 12.0, * ) ) {
			@autoreleasepool {
				MPSGraphDevice* gDev = (MPSGraphDevice*)graphDevice_;
				MPSGraph* graph = [[MPSGraph alloc] init];
				if ( graph == nil ) {
					setError( errorOut, "Failed allocating MPSGraph" );
					return false;
				}

				const uint32_t firstIn = layers.front().inDim;
				const uint32_t lastOut = layers.back().outDim;
				NSArray<NSNumber*>* inShape = @[ @( batchSize ), @( firstIn ) ];
				NSArray<NSNumber*>* outShape = @[ @( batchSize ), @( lastOut ) ];

				MPSGraphTensor* inputTensor = [graph placeholderWithShape:inShape
																 dataType:MPSDataTypeFloat32
																	 name:@"d4gs_mlp_input"];
				MPSGraphTensor* cur = inputTensor;
				MPSDataType curType = MPSDataTypeFloat32;

				std::vector<uint16_t> halfScratch{};
				for ( size_t li = 0u; li < layers.size(); ++li ) {
					const NeuralMlpLayerSpec& layer = layers[li];
					const bool layerFp16 = ( layer.useFp16 != 0u ) || cfg_.mpsGraphUseFp16;
					const MPSDataType dt = layerFp16 ? MPSDataTypeFloat16 : MPSDataTypeFloat32;
					if ( curType != dt ) {
						cur = [graph castTensor:cur toType:dt name:nil];
						curType = dt;
					}

					const size_t wCount = size_t( layer.inDim ) * size_t( layer.outDim );
					NSData* wData = nil;
					NSData* bData = nil;
					if ( layerFp16 ) {
						halfScratch.resize( wCount );
						for ( size_t k = 0u; k < wCount; ++k ) {
							halfScratch[k] = d4gsFloatToHalfBits( weights[size_t( layer.weightOffset ) + k] );
						}
						wData = [NSData dataWithBytes:halfScratch.data() length:wCount * sizeof( uint16_t )];

						halfScratch.resize( layer.outDim );
						for ( uint32_t k = 0u; k < layer.outDim; ++k ) {
							halfScratch[k] = d4gsFloatToHalfBits( biases[size_t( layer.biasOffset ) + k] );
						}
						bData = [NSData dataWithBytes:halfScratch.data() length:size_t( layer.outDim ) * sizeof( uint16_t )];
					} else {
						wData = [NSData dataWithBytes:( weights.data() + layer.weightOffset )
											   length:wCount * sizeof( float )];
						bData = [NSData dataWithBytes:( biases.data() + layer.biasOffset )
											   length:size_t( layer.outDim ) * sizeof( float )];
					}

					MPSGraphTensor* wTensor =
						[graph constantWithData:wData shape:@[ @( layer.inDim ), @( layer.outDim ) ] dataType:dt];
					MPSGraphTensor* bTensor =
						[graph constantWithData:bData shape:@[ @( 1u ), @( layer.outDim ) ] dataType:dt];

					cur = [graph matrixMultiplicationWithPrimaryTensor:cur secondaryTensor:wTensor name:nil];
					cur = [graph additionWithPrimaryTensor:cur secondaryTensor:bTensor name:nil];

					switch ( layer.activationKind ) {
						case kActRelu:
							cur = [graph reLUWithTensor:cur name:nil];
							break;
						case kActTanh:
							cur = [graph tanhWithTensor:cur name:nil];
							break;
						case kActSilu: {
							MPSGraphTensor* sig = [graph sigmoidWithTensor:cur name:nil];
							cur = [graph multiplicationWithPrimaryTensor:cur secondaryTensor:sig name:nil];
							break;
						}
						case kActGelu: {
							MPSGraphTensor* invSqrt2T =
								[graph constantWithScalar:static_cast<double>( kD4gsInvSqrt2 ) dataType:dt];
							MPSGraphTensor* halfT = [graph constantWithScalar:0.5 dataType:dt];
							MPSGraphTensor* oneT = [graph constantWithScalar:1.0 dataType:dt];
							MPSGraphTensor* scaled =
								[graph multiplicationWithPrimaryTensor:cur secondaryTensor:invSqrt2T name:nil];
							MPSGraphTensor* erfT = [graph erfWithTensor:scaled name:nil];
							MPSGraphTensor* gate =
								[graph additionWithPrimaryTensor:oneT secondaryTensor:erfT name:nil];
							MPSGraphTensor* halfX =
								[graph multiplicationWithPrimaryTensor:cur secondaryTensor:halfT name:nil];
							cur = [graph multiplicationWithPrimaryTensor:halfX secondaryTensor:gate name:nil];
							break;
						}
						case kActIdentity:
						default:
							break;
					}
				}

				if ( curType != MPSDataTypeFloat32 ) {
					cur = [graph castTensor:cur toType:MPSDataTypeFloat32 name:@"d4gs_mlp_out_fp32"];
				}

				MPSGraphShapedType* inShapedType =
					[[MPSGraphShapedType alloc] initWithShape:inShape dataType:MPSDataTypeFloat32];
				MPSGraphExecutable* exec = [graph compileWithDevice:gDev
															  feeds:@{ inputTensor : inShapedType }
													  targetTensors:@[ cur ]
												   targetOperations:nil
											  compilationDescriptor:nil];
				if ( exec == nil ) {
					setError( errorOut, "MPSGraph compileWithDevice failed" );
					return false;
				}
				exec.options = MPSGraphOptionsSynchronizeResults;

				const size_t inBytes = std::max<size_t>( size_t( batchSize ) * size_t( firstIn ) * sizeof( float ), 16u );
				const size_t outBytes = std::max<size_t>( size_t( batchSize ) * size_t( lastOut ) * sizeof( float ), 16u );
				if ( inBytes + outBytes > size_t( cfg_.maxVramBudgetBytes ) ) {
					setError( errorOut, "MPSGraph I/O buffers exceed configured max_vram_budget_bytes" );
					return false;
				}

				id<MTLBuffer> inBuf = [device_ newBufferWithLength:inBytes options:MTLResourceStorageModeShared];
				id<MTLBuffer> outBuf = [device_ newBufferWithLength:outBytes options:MTLResourceStorageModeShared];
				if ( inBuf == nil || outBuf == nil ) {
					setError( errorOut, "Failed allocating shared MTLBuffers for MPSGraph I/O" );
					return false;
				}

				MPSGraphTensorData* inTd = [[MPSGraphTensorData alloc] initWithMTLBuffer:inBuf
																				   shape:inShape
																				dataType:MPSDataTypeFloat32];
				MPSGraphTensorData* outTd = [[MPSGraphTensorData alloc] initWithMTLBuffer:outBuf
																					shape:outShape
																				 dataType:MPSDataTypeFloat32];
				if ( inTd == nil || outTd == nil ) {
					setError( errorOut, "Failed creating MPSGraphTensorData wrappers" );
					return false;
				}

				executable_ = exec;
				inputBuf_ = inBuf;
				outputBuf_ = outBuf;
				inputTensorData_ = inTd;
				outputTensorData_ = outTd;
				inputArray_ = @[ inTd ];
				outputArray_ = @[ outTd ];
				batchSize_ = batchSize;
				inputDim_ = firstIn;
				outputDim_ = lastOut;
				gpuAllocatedBytes_ = inBytes + outBytes;
				compiled_ = true;
				backendKind_ = kBackendMpsGraph;
				return true;
			}
		}
#endif
		setError( errorOut, "MPSGraph unavailable on this SDK/OS" );
		return false;
	}

	// Executes the compiled MPSGraphExecutable on Apple Silicon GPU/ANE via MTLCommandBuffer.
	// Strictly zero C++ heap allocations in steady state (when errorOut == nullptr).
	bool execute( id<MTLCommandQueue> queue, std::span<const float> input, std::span<float> output,
				  float* outElapsedUs = nullptr, std::string* errorOut = nullptr ) {
		if ( !compiled_ || queue == nil || inputBuf_ == nil || outputBuf_ == nil ) {
			setError( errorOut, "MpsGraphNeuralRunner must be compiled with a valid MTLCommandQueue" );
			return false;
		}
		const size_t expectedIn = size_t( batchSize_ ) * size_t( inputDim_ );
		const size_t expectedOut = size_t( batchSize_ ) * size_t( outputDim_ );
		if ( input.size() < expectedIn || output.size() < expectedOut ) {
			setError( errorOut, "Input or output span smaller than compiled MPSGraph shape" );
			return false;
		}

#if ORRA_D4GS_HAS_MPSGRAPH
		if ( @available( macOS 12.0, * ) ) {
			std::memcpy( inputBuf_.contents, input.data(), expectedIn * sizeof( float ) );

			const auto t0 = std::chrono::steady_clock::now();
			bool completedOk = false;
			@autoreleasepool {
				id<MTLCommandBuffer> rawCmd = [queue commandBuffer];
				if ( rawCmd == nil ) {
					setError( errorOut, "Failed creating MTLCommandBuffer for MPSGraph" );
					return false;
				}
				MPSCommandBuffer* mpsCmd = [MPSCommandBuffer commandBufferWithCommandBuffer:rawCmd];
				MPSGraphExecutable* exec = (MPSGraphExecutable*)executable_;
				NSArray<MPSGraphTensorData*>* inArr = (NSArray<MPSGraphTensorData*>*)inputArray_;
				NSArray<MPSGraphTensorData*>* outArr = (NSArray<MPSGraphTensorData*>*)outputArray_;
				MPSGraphTensorData* outTd = (MPSGraphTensorData*)outputTensorData_;

				NSArray<MPSGraphTensorData*>* resArr = [exec encodeToCommandBuffer:mpsCmd
																	   inputsArray:inArr
																	  resultsArray:outArr
															   executionDescriptor:nil];
				[mpsCmd commit];
				[mpsCmd waitUntilCompleted];
				completedOk = ( mpsCmd.rootCommandBuffer.status == MTLCommandBufferStatusCompleted );

				if ( completedOk ) {
					if ( resArr != nil && resArr.count > 0u && resArr[0] != outTd ) {
						MPSNDArray* arr = [resArr[0] mpsndarray];
						if ( arr != nil ) {
							[arr readBytes:output.data() strideBytes:nil];
						} else {
							completedOk = false;
						}
					} else {
						std::memcpy( output.data(), outputBuf_.contents, expectedOut * sizeof( float ) );
					}
				}
			}
			const auto t1 = std::chrono::steady_clock::now();

			if ( !completedOk ) {
				setError( errorOut, "MPSGraph command buffer execution failed" );
				return false;
			}
			const float elapsedUs = std::chrono::duration<float, std::micro>( t1 - t0 ).count();
			lastInferenceUs_ = elapsedUs;
			++runCount_;
			if ( outElapsedUs != nullptr ) {
				*outElapsedUs = elapsedUs;
			}
			return true;
		}
#else
		(void)outElapsedUs;
#endif
		setError( errorOut, "MPSGraph unavailable on this SDK/OS" );
		return false;
	}

	[[nodiscard]] bool isCompiled() const noexcept { return compiled_; }
	[[nodiscard]] uint32_t runCount() const noexcept { return runCount_; }
	[[nodiscard]] float lastInferenceUs() const noexcept { return lastInferenceUs_; }
	[[nodiscard]] size_t gpuAllocatedBytes() const noexcept { return gpuAllocatedBytes_; }
	[[nodiscard]] uint32_t backendKind() const noexcept { return backendKind_; }
	[[nodiscard]] uint32_t batchSize() const noexcept { return batchSize_; }
	[[nodiscard]] uint32_t inputDim() const noexcept { return inputDim_; }
	[[nodiscard]] uint32_t outputDim() const noexcept { return outputDim_; }

private:
	static void setError( std::string* out, const char* msg ) {
		if ( out != nullptr ) {
			*out = msg;
		}
	}

	Dynamic4DGSAndNeuralEngineConfig cfg_{};
	id<MTLDevice> device_ = nil;
	id graphDevice_ = nil;
	id executable_ = nil;
	id<MTLBuffer> inputBuf_ = nil;
	id<MTLBuffer> outputBuf_ = nil;
	id inputTensorData_ = nil;
	id outputTensorData_ = nil;
	id inputArray_ = nil;
	id outputArray_ = nil;

	uint32_t batchSize_ = 0u;
	uint32_t inputDim_ = 0u;
	uint32_t outputDim_ = 0u;
	size_t gpuAllocatedBytes_ = 0u;
	uint32_t runCount_ = 0u;
	float lastInferenceUs_ = 0.0f;
	uint32_t backendKind_ = kBackendDisabled;
	bool compiled_ = false;
};

// ============================================================================
// Metal 3.1 GPU Compute Engine for 4DGS Evaluation & Reversed-Z Depth Composite
// ============================================================================

class Dynamic4DGSGpuEngine {
public:
	Dynamic4DGSGpuEngine() = default;

	bool initialize( id<MTLDevice> dev, id<MTLLibrary> lib, const Dynamic4DGSAndNeuralEngineConfig& cfg,
					 std::string* errorOut = nullptr ) {
		shutdown();
		cfg_ = cfg;
		if ( !cfg_.enabled ) {
			return true;
		}
		if ( dev == nil || lib == nil ) {
			setError( errorOut, "Dynamic4DGSGpuEngine requires valid MTLDevice and MTLLibrary" );
			return false;
		}

		const Dynamic4DGSVramBreakdown est = estimateDynamic4DGSVramBytes( cfg_ );
		if ( est.total4DGSBytes() > size_t( cfg_.maxVramBudgetBytes ) ) {
			setError( errorOut, "4DGS GPU buffers exceed configured max_vram_budget_bytes" );
			return false;
		}
		const size_t requiredTgBytes =
			size_t( cfg_.maxActiveSplatsPerTile ) * ( sizeof( float ) + sizeof( uint32_t ) ) + 2128u;
		if ( requiredTgBytes > kD4gsHwMaxThreadgroupBytes || requiredTgBytes > dev.maxThreadgroupMemoryLength ) {
			setError( errorOut, "max_active_splats_per_tile exceeds GPU threadgroup SRAM hardware limit" );
			return false;
		}

		device_ = dev;
		auto makePipe = [&]( NSString* fnName ) -> id<MTLComputePipelineState> {
			id<MTLFunction> fn = [lib newFunctionWithName:fnName];
			if ( fn == nil ) {
				setError( errorOut, std::string( "Missing Metal kernel: " ) + fnName.UTF8String );
				return nil;
			}
			NSError* err = nil;
			id<MTLComputePipelineState> pso = [device_ newComputePipelineStateWithFunction:fn error:&err];
			if ( pso == nil ) {
				setError( errorOut, std::string( "Pipeline creation failed for " ) + fnName.UTF8String + ": " +
										( err ? err.localizedDescription.UTF8String : "unknown" ) );
				return nil;
			}
			return pso;
		};

		psoTileMinDepth_ = makePipe( @"computeTileMinSceneDepth" );
		psoEval_ = makePipe( @"evalDynamic4DGaussiansTo2D" );
		psoComposite_ = makePipe( @"composite4DGSTilesWithDepth" );
		if ( psoTileMinDepth_ == nil || psoEval_ == nil || psoComposite_ == nil ) {
			shutdown();
			return false;
		}

		auto allocShared = [&]( size_t bytes ) -> id<MTLBuffer> {
			const size_t sz = std::max<size_t>( bytes, 16u );
			id<MTLBuffer> b = [device_ newBufferWithLength:sz options:MTLResourceStorageModeShared];
			if ( b != nil ) {
				gpuAllocatedBytes_ += sz;
			}
			return b;
		};
		auto allocPrivate = [&]( size_t bytes ) -> id<MTLBuffer> {
			const size_t sz = std::max<size_t>( bytes, 16u );
			id<MTLBuffer> b = [device_ newBufferWithLength:sz options:MTLResourceStorageModePrivate];
			if ( b != nil ) {
				gpuAllocatedBytes_ += sz;
			}
			return b;
		};

		tilesX_ = ( cfg_.renderWidth + kD4gsTileSize - 1u ) / kD4gsTileSize;
		tilesY_ = ( cfg_.renderHeight + kD4gsTileSize - 1u ) / kD4gsTileSize;
		const size_t tileCount = size_t( tilesX_ ) * size_t( tilesY_ );
		const size_t pixelCount = size_t( cfg_.renderWidth ) * size_t( cfg_.renderHeight );
		const size_t hexFloats = size_t( kD4gsHexPlaneCount ) * size_t( cfg_.temporalHexPlaneResolution ) *
								 size_t( cfg_.temporalHexPlaneResolution ) * 4u;

		gaussiansBuf_ = allocShared( size_t( cfg_.max4DGaussians ) * sizeof( DynamicGaussian4DGpu ) );
		evaluatedSplatsBuf_ = allocShared( size_t( cfg_.max4DGaussians ) * sizeof( EvaluatedSplat2DGpu ) );
		hexPlaneBuf_ = allocShared( hexFloats * sizeof( float ) );
		tileCountsBuf_ = allocPrivate( tileCount * sizeof( uint32_t ) );
		tileMinDepthBuf_ = allocPrivate( tileCount * sizeof( float ) );
		tileIndicesBuf_ = allocPrivate( tileCount * size_t( cfg_.maxActiveSplatsPerTile ) * sizeof( uint32_t ) );
		visibleCounterBuf_ = allocShared( 16u );
		sceneColorBuf_ = allocShared( pixelCount * sizeof( simd_float4 ) );
		sceneDepthBuf_ = allocShared( pixelCount * sizeof( float ) );
		outPixelsBuf_ = allocShared( pixelCount * sizeof( simd_float4 ) );

		MTLTextureDescriptor* td =
			[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA16Float
															   width:cfg_.renderWidth
															  height:cfg_.renderHeight
														   mipmapped:NO];
		td.usage = MTLTextureUsageShaderRead | MTLTextureUsageShaderWrite;
		td.storageMode = MTLStorageModePrivate;
		outTex_ = [device_ newTextureWithDescriptor:td];
		if ( outTex_ != nil ) {
			gpuAllocatedBytes_ += pixelCount * 8u;
		}

		if ( gaussiansBuf_ == nil || evaluatedSplatsBuf_ == nil || hexPlaneBuf_ == nil || tileCountsBuf_ == nil ||
			 tileMinDepthBuf_ == nil || tileIndicesBuf_ == nil || visibleCounterBuf_ == nil || sceneColorBuf_ == nil ||
			 sceneDepthBuf_ == nil || outPixelsBuf_ == nil || outTex_ == nil ) {
			setError( errorOut, "Failed allocating 4DGS Metal GPU resources" );
			shutdown();
			return false;
		}

		std::memset( hexPlaneBuf_.contents, 0, hexFloats * sizeof( float ) );
		std::memset( visibleCounterBuf_.contents, 0, 16u );
		std::memset( sceneDepthBuf_.contents, 0, pixelCount * sizeof( float ) );
		simd_float4* sc = static_cast<simd_float4*>( sceneColorBuf_.contents );
		for ( size_t i = 0u; i < pixelCount; ++i ) {
			sc[i] = simd_make_float4( 0.0f, 0.0f, 0.0f, 1.0f );
		}

		initialized_ = true;
		return true;
	}

	void shutdown() noexcept {
		device_ = nil;
		psoTileMinDepth_ = nil;
		psoEval_ = nil;
		psoComposite_ = nil;
		gaussiansBuf_ = nil;
		evaluatedSplatsBuf_ = nil;
		hexPlaneBuf_ = nil;
		tileCountsBuf_ = nil;
		tileMinDepthBuf_ = nil;
		tileIndicesBuf_ = nil;
		visibleCounterBuf_ = nil;
		sceneColorBuf_ = nil;
		sceneDepthBuf_ = nil;
		outPixelsBuf_ = nil;
		outTex_ = nil;
		gpuAllocatedBytes_ = 0u;
		tilesX_ = 0u;
		tilesY_ = 0u;
		uploadedGaussianCount_ = 0u;
		lastActiveSplats_ = 0u;
		initialized_ = false;
	}

	[[nodiscard]] bool isEnabled() const noexcept { return initialized_ && cfg_.enabled; }
	[[nodiscard]] size_t gpuAllocatedBytes() const noexcept { return gpuAllocatedBytes_; }
	[[nodiscard]] size_t cpuAllocatedBytes() const noexcept { return 0u; }
	[[nodiscard]] const Dynamic4DGSAndNeuralEngineConfig& config() const noexcept { return cfg_; }
	[[nodiscard]] id<MTLTexture> outputTexture() const noexcept { return outTex_; }

	uint32_t uploadGaussians( std::span<const DynamicGaussian4DGpu> src ) noexcept {
		const uint32_t prevUploaded = uploadedGaussianCount_;
		if ( !isEnabled() || gaussiansBuf_ == nil || src.empty() ) {
			if ( prevUploaded > 0u && gaussiansBuf_ != nil ) {
				std::memset( gaussiansBuf_.contents, 0, size_t( prevUploaded ) * sizeof( DynamicGaussian4DGpu ) );
			}
			if ( prevUploaded > 0u && evaluatedSplatsBuf_ != nil ) {
				std::memset( evaluatedSplatsBuf_.contents, 0, size_t( prevUploaded ) * sizeof( EvaluatedSplat2DGpu ) );
			}
			uploadedGaussianCount_ = 0u;
			lastActiveSplats_ = 0u;
			return 0u;
		}
		const uint32_t n = std::min<uint32_t>( static_cast<uint32_t>( src.size() ), cfg_.max4DGaussians );
		std::memcpy( gaussiansBuf_.contents, src.data(), size_t( n ) * sizeof( DynamicGaussian4DGpu ) );
		if ( n < prevUploaded ) {
			const size_t tailCount = size_t( prevUploaded - n );
			std::memset( static_cast<DynamicGaussian4DGpu*>( gaussiansBuf_.contents ) + n, 0,
						 tailCount * sizeof( DynamicGaussian4DGpu ) );
			if ( evaluatedSplatsBuf_ != nil ) {
				std::memset( static_cast<EvaluatedSplat2DGpu*>( evaluatedSplatsBuf_.contents ) + n, 0,
							 tailCount * sizeof( EvaluatedSplat2DGpu ) );
			}
		}
		uploadedGaussianCount_ = n;
		lastActiveSplats_ = n;
		return n;
	}

	void uploadHexPlaneFeatures( std::span<const float> features ) noexcept {
		if ( !isEnabled() || hexPlaneBuf_ == nil ) {
			return;
		}
		const size_t totalFloats = size_t( kD4gsHexPlaneCount ) * size_t( cfg_.temporalHexPlaneResolution ) *
								   size_t( cfg_.temporalHexPlaneResolution ) * 4u;
		std::memset( hexPlaneBuf_.contents, 0, totalFloats * sizeof( float ) );
		const size_t n = std::min( features.size(), totalFloats );
		if ( n > 0u ) {
			std::memcpy( hexPlaneBuf_.contents, features.data(), n * sizeof( float ) );
		}
	}

	void uploadSceneColorAndDepth( std::span<const simd_float4> sceneColor,
								   std::span<const float> sceneDepth ) noexcept {
		if ( !isEnabled() || sceneColorBuf_ == nil || sceneDepthBuf_ == nil ) {
			return;
		}
		const size_t pixelCount = size_t( cfg_.renderWidth ) * size_t( cfg_.renderHeight );
		const size_t nCol = std::min( sceneColor.size(), pixelCount );
		if ( nCol > 0u ) {
			std::memcpy( sceneColorBuf_.contents, sceneColor.data(), nCol * sizeof( simd_float4 ) );
		}
		const size_t nDep = std::min( sceneDepth.size(), pixelCount );
		if ( nDep > 0u ) {
			std::memcpy( sceneDepthBuf_.contents, sceneDepth.data(), nDep * sizeof( float ) );
		}
	}

	// Strictly zero-allocation GPU command encoding for 4DGS evaluate + tiled Reversed-Z composite.
	bool encode4DGSPass( id<MTLCommandBuffer> cmd, const Dynamic4DGSUniforms& uniforms ) noexcept {
		if ( !isEnabled() || cmd == nil ) {
			return false;
		}
		const uint32_t w = std::min( static_cast<uint32_t>( std::max( uniforms.viewportAndDepthEps.x, 0.0f ) ),
									 cfg_.renderWidth );
		const uint32_t h = std::min( static_cast<uint32_t>( std::max( uniforms.viewportAndDepthEps.y, 0.0f ) ),
									 cfg_.renderHeight );
		if ( w == 0u || h == 0u ) {
			return false;
		}

		Dynamic4DGSUniforms safeU = uniforms;
		safeU.viewportAndDepthEps.x = float( w );
		safeU.viewportAndDepthEps.y = float( h );
		if ( ( safeU.flags >> 16u ) == 0u ) {
			safeU.flags = d4gsPackInvDurationIntoFlags( safeU.flags, cfg_.playbackDurationSec );
		}
		// Clamp GPU dispatch count strictly against uploadedGaussianCount_ so removed splats
		// from an earlier larger upload are NEVER evaluated or composited!
		safeU.gaussianCount = std::min( { uniforms.gaussianCount, uploadedGaussianCount_, cfg_.max4DGaussians } );
		lastActiveSplats_ = safeU.gaussianCount;

		const Dynamic4DGSTileMeta meta = make4DGSTileMeta( cfg_, w, h );
		if ( meta.tilesX == 0u || meta.tilesY == 0u || meta.tilesX > tilesX_ || meta.tilesY > tilesY_ ) {
			return false;
		}

		// 1. GPU Blit zero-fill of tile counters & visible splat counter (zero CPU stall).
		id<MTLBlitCommandEncoder> blit = [cmd blitCommandEncoder];
		if ( blit == nil ) {
			return false;
		}
		[blit fillBuffer:tileCountsBuf_
				   range:NSMakeRange( 0u, size_t( meta.tilesX ) * size_t( meta.tilesY ) * sizeof( uint32_t ) )
				   value:0u];
		[blit fillBuffer:visibleCounterBuf_ range:NSMakeRange( 0u, 16u ) value:0u];
		[blit endEncoding];

		// 1b. Kernel 0: Compute per-tile minimum Reversed-Z scene depth for pre-binning occlusion cull.
		{
			id<MTLComputeCommandEncoder> minDepthEnc = [cmd computeCommandEncoder];
			if ( minDepthEnc == nil ) {
				return false;
			}
			[minDepthEnc setComputePipelineState:psoTileMinDepth_];
			[minDepthEnc setBytes:&safeU length:sizeof( safeU ) atIndex:0u];
			[minDepthEnc setBytes:&meta length:sizeof( meta ) atIndex:1u];
			[minDepthEnc setBuffer:sceneDepthBuf_ offset:0u atIndex:2u];
			[minDepthEnc setBuffer:tileMinDepthBuf_ offset:0u atIndex:3u];
			[minDepthEnc dispatchThreadgroups:MTLSizeMake( meta.tilesX, meta.tilesY, 1u )
						threadsPerThreadgroup:MTLSizeMake( kD4gsTileSize, kD4gsTileSize, 1u )];
			[minDepthEnc endEncoding];
		}

		// 2. Kernel 1: Evaluate 4D spacetime gaussians -> 2D EWA splats & depth-culled tile bin.
		if ( safeU.gaussianCount > 0u ) {
			id<MTLComputeCommandEncoder> evalEnc = [cmd computeCommandEncoder];
			if ( evalEnc == nil ) {
				return false;
			}
			[evalEnc setComputePipelineState:psoEval_];
			[evalEnc setBytes:&safeU length:sizeof( safeU ) atIndex:0u];
			[evalEnc setBytes:&meta length:sizeof( meta ) atIndex:1u];
			[evalEnc setBuffer:gaussiansBuf_ offset:0u atIndex:2u];
			[evalEnc setBuffer:hexPlaneBuf_ offset:0u atIndex:3u];
			[evalEnc setBuffer:evaluatedSplatsBuf_ offset:0u atIndex:4u];
			[evalEnc setBuffer:tileCountsBuf_ offset:0u atIndex:5u];
			[evalEnc setBuffer:tileIndicesBuf_ offset:0u atIndex:6u];
			[evalEnc setBuffer:visibleCounterBuf_ offset:0u atIndex:7u];
			[evalEnc setBuffer:tileMinDepthBuf_ offset:0u atIndex:8u];
			const NSUInteger evalTgW =
				std::min<NSUInteger>( 256u, psoEval_.maxTotalThreadsPerThreadgroup );
			const NSUInteger evalTgCount =
				( static_cast<NSUInteger>( safeU.gaussianCount ) + evalTgW - 1u ) / evalTgW;
			[evalEnc dispatchThreadgroups:MTLSizeMake( evalTgCount, 1u, 1u )
					threadsPerThreadgroup:MTLSizeMake( evalTgW, 1u, 1u )];
			[evalEnc endEncoding];
		}

		// 3. Kernel 2: Dynamic threadgroup SRAM Bitonic sort + Reversed-Z scene depth compositing.
		id<MTLComputeCommandEncoder> compEnc = [cmd computeCommandEncoder];
		if ( compEnc == nil ) {
			return false;
		}
		const NSUInteger tgBytes = size_t( meta.maxSplatsPerTile ) * sizeof( float );
		[compEnc setComputePipelineState:psoComposite_];
		[compEnc setBytes:&safeU length:sizeof( safeU ) atIndex:0u];
		[compEnc setBytes:&meta length:sizeof( meta ) atIndex:1u];
		[compEnc setBuffer:evaluatedSplatsBuf_ offset:0u atIndex:2u];
		[compEnc setBuffer:tileCountsBuf_ offset:0u atIndex:3u];
		[compEnc setBuffer:tileIndicesBuf_ offset:0u atIndex:4u];
		[compEnc setBuffer:sceneColorBuf_ offset:0u atIndex:5u];
		[compEnc setBuffer:sceneDepthBuf_ offset:0u atIndex:6u];
		[compEnc setBuffer:outPixelsBuf_ offset:0u atIndex:7u];
		[compEnc setBuffer:tileMinDepthBuf_ offset:0u atIndex:8u];
		[compEnc setTexture:outTex_ atIndex:0u];
		[compEnc setThreadgroupMemoryLength:tgBytes atIndex:0u];
		[compEnc setThreadgroupMemoryLength:tgBytes atIndex:1u];
		[compEnc dispatchThreadgroups:MTLSizeMake( meta.tilesX, meta.tilesY, 1u )
				threadsPerThreadgroup:MTLSizeMake( kD4gsTileSize, kD4gsTileSize, 1u )];
		[compEnc endEncoding];
		return true;
	}

	[[nodiscard]] std::span<const EvaluatedSplat2DGpu> evaluatedSplats( uint32_t count ) const noexcept {
		if ( evaluatedSplatsBuf_ == nil ) {
			return {};
		}
		return std::span<const EvaluatedSplat2DGpu>(
			static_cast<const EvaluatedSplat2DGpu*>( evaluatedSplatsBuf_.contents ),
			std::min( count, cfg_.max4DGaussians ) );
	}

	[[nodiscard]] std::span<const simd_float4> outputPixels() const noexcept {
		if ( outPixelsBuf_ == nil ) {
			return {};
		}
		return std::span<const simd_float4>( static_cast<const simd_float4*>( outPixelsBuf_.contents ),
											 size_t( cfg_.renderWidth ) * size_t( cfg_.renderHeight ) );
	}

	[[nodiscard]] uint32_t visibleSplatCount() const noexcept {
		if ( visibleCounterBuf_ == nil ) {
			return 0u;
		}
		uint32_t v = 0u;
		std::memcpy( &v, visibleCounterBuf_.contents, sizeof( v ) );
		return v;
	}

	[[nodiscard]] uint32_t uploadedGaussianCount() const noexcept { return uploadedGaussianCount_; }

	[[nodiscard]] NeuralRuntimeTelemetry telemetry( const MpsGraphNeuralRunner* neuralRunner = nullptr,
													float maxParityErr = 0.0f ) const noexcept {
		NeuralRuntimeTelemetry t{};
		t.activeSplats = lastActiveSplats_;
		t.visibleSplats = visibleSplatCount();
		t.mpsGraphRuns = ( neuralRunner != nullptr ) ? neuralRunner->runCount() : 0u;
		t.lastInferenceUs = ( neuralRunner != nullptr ) ? neuralRunner->lastInferenceUs() : 0.0f;
		t.maxRelParityErr = maxParityErr;
		const size_t totalVram =
			gpuAllocatedBytes_ + ( ( neuralRunner != nullptr ) ? neuralRunner->gpuAllocatedBytes() : 0u );
		t.vramBytes = static_cast<uint32_t>(
			std::min<size_t>( totalVram, std::numeric_limits<uint32_t>::max() ) );
		t.backendKind = ( neuralRunner != nullptr ) ? neuralRunner->backendKind()
													: ( isEnabled() ? kBackendCpuReference : kBackendDisabled );
		t.flags = isEnabled() ? 1u : 0u;
		return t;
	}

private:
	static void setError( std::string* out, const std::string& msg ) {
		if ( out != nullptr ) {
			*out = msg;
		}
	}

	Dynamic4DGSAndNeuralEngineConfig cfg_{};
	bool initialized_ = false;
	size_t gpuAllocatedBytes_ = 0u;
	uint32_t tilesX_ = 0u;
	uint32_t tilesY_ = 0u;
	uint32_t uploadedGaussianCount_ = 0u;
	uint32_t lastActiveSplats_ = 0u;

	id<MTLDevice> device_ = nil;
	id<MTLComputePipelineState> psoTileMinDepth_ = nil;
	id<MTLComputePipelineState> psoEval_ = nil;
	id<MTLComputePipelineState> psoComposite_ = nil;
	id<MTLBuffer> gaussiansBuf_ = nil;
	id<MTLBuffer> evaluatedSplatsBuf_ = nil;
	id<MTLBuffer> hexPlaneBuf_ = nil;
	id<MTLBuffer> tileCountsBuf_ = nil;
	id<MTLBuffer> tileMinDepthBuf_ = nil;
	id<MTLBuffer> tileIndicesBuf_ = nil;
	id<MTLBuffer> visibleCounterBuf_ = nil;
	id<MTLBuffer> sceneColorBuf_ = nil;
	id<MTLBuffer> sceneDepthBuf_ = nil;
	id<MTLBuffer> outPixelsBuf_ = nil;
	id<MTLTexture> outTex_ = nil;
};

#endif // __OBJC__

} // namespace engine::render::neural

#endif // ORRA_RENDER_NEURAL_DYNAMIC_4DGS_AND_NEURAL_ENGINE_RUNTIME_HPP
