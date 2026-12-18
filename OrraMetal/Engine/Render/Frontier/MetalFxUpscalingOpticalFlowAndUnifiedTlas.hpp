#pragma once
#ifndef ORRA_RENDER_FRONTIER_METALFX_OPTICAL_FLOW_UNIFIED_TLAS_HPP
#define ORRA_RENDER_FRONTIER_METALFX_OPTICAL_FLOW_UNIFIED_TLAS_HPP

// ============================================================================
// Render Lane 3: Native Apple MetalFX Integration +
//                Optical-Flow 120 Hz Frame Extrapolation / Inpainting +
//                Unified Scene Hardware Raytracing TLAS/BLAS Manager
//
// Host C++20 Controller + Optional Objective-C++ / Metal 3.1 / MetalFX Engine.
// 100% engine-generic (zero project/game symbols, zero hardcoded policy caps).
// Compiles cleanly in pure C++20 (-std=c++20 -Wall -Wextra -Werror) without
// MetalFX linked, and activates native MTLFXTemporalScaler / MTLFXSpatialScaler
// when compiled as Objective-C++ with <MetalFX/MetalFX.h>.
// ============================================================================

#include "Engine/Core/Config.hpp"
#include "Engine/Render/Frontier/MetalFxUpscalingOpticalFlowAndUnifiedTlas.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <span>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

#if defined( __OBJC__ )
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#if __has_include( <MetalFX/MetalFX.h> )
#import <MetalFX/MetalFX.h>
#define ORRA_FRONTIER_HAS_METALFX 1
#else
#define ORRA_FRONTIER_HAS_METALFX 0
#endif
#else
#define ORRA_FRONTIER_HAS_METALFX 0
#endif

namespace engine::render::frontier {

// ============================================================================
// 1. Strict Engine JSON Config Schema (Zero Hardcoded Policy Ceilings!)
//    Located at:
//      Engine/Config/Render/Frontier/metal_fx_upscaling_optical_flow_and_unified_tlas_config.json
// ============================================================================
struct MetalFxUpscalingOpticalFlowAndUnifiedTlasConfig {
	bool enabled = true;
	UpscalerBackendKind preferredUpscalerBackend = kUpscalerMetalFxTemporal;
	bool allowSpatialFallback = true;
	bool allowComputeFallback = true;
	bool enableDynamicResolution = true;
	bool enableReactiveMask = true;
	bool enableAutoExposure = false;
	bool depthReversed = true;

	float minUpscaleRatio = 1.0f;
	float maxUpscaleRatio = 3.0f;
	uint32_t haltonJitterSequenceLength = 16u;
	float mipLodBiasClampMin = -4.0f;
	float mipLodBiasClampMax = 0.0f;

	bool enableFrameGeneration = true;
	float defaultExtrapolationAlpha = 0.5f;
	uint32_t opticalFlowBlockRadiusPx = 2u;
	uint32_t opticalFlowSearchRadiusPx = 8u;
	uint32_t opticalFlowPyramidLevels = 3u;
	float opticalFlowMaxMotionPx = 64.0f;
	float opticalFlowMotionWeight = 0.65f;
	float disocclusionDepthThreshold = 0.025f;
	float disocclusionNormalThreshold = 0.85f;
	float disocclusionMotionThresholdPx = 2.5f;
	uint32_t inpaintSearchRadiusPx = 3u;

	uint32_t maxBlasEntries = 4096u;
	uint32_t maxTlasInstances = 16384u;
	uint32_t maxRayQueriesPerBatch = 65536u;
	float tlasRefitDegradationRatio = 1.35f;
	uint32_t tlasMaxConsecutiveRefits = 16u;
	uint32_t blasCompactionMinBytes = 1024u;
	float blasCompactionMinSavingsRatio = 0.05f;
	bool tlasCompactionEnabled = true;

	uint32_t raymaskHybridReflections = kRayMaskReflection;
	uint32_t raymaskRestirGi = kRayMaskGiBounce;
	uint32_t raymaskSoftCachedShadows = kRayMaskShadowCaster;
	uint32_t raymaskSpectralCaustics = kRayMaskCausticRefractor;
	uint32_t raymaskWeatherShelter = kRayMaskWeatherShelter;

	[[nodiscard]] static bool parseBackendName( std::string_view name, UpscalerBackendKind& out ) noexcept {
		if ( name == "metalfx_temporal" ) {
			out = kUpscalerMetalFxTemporal;
			return true;
		}
		if ( name == "metalfx_spatial" ) {
			out = kUpscalerMetalFxSpatial;
			return true;
		}
		if ( name == "orra_temporal_fallback" ) {
			out = kUpscalerOrraTemporalFallback;
			return true;
		}
		return false;
	}

	[[nodiscard]] static engine::core::ConfigResult<MetalFxUpscalingOpticalFlowAndUnifiedTlasConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		MetalFxUpscalingOpticalFlowAndUnifiedTlasConfig cfg{};
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );

		cfg.enabled = r.requireBool( "enabled" );
		const std::string backendName = r.requireString( "preferred_upscaler_backend" );
		if ( r.ok() && !parseBackendName( backendName, cfg.preferredUpscalerBackend ) ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "preferred_upscaler_backend",
					"expected one of 'metalfx_temporal', 'metalfx_spatial', 'orra_temporal_fallback', got '" +
						backendName + "'" );
		}
		cfg.allowSpatialFallback = r.requireBool( "allow_spatial_fallback" );
		cfg.allowComputeFallback = r.requireBool( "allow_compute_fallback" );
		cfg.enableDynamicResolution = r.requireBool( "enable_dynamic_resolution" );
		cfg.enableReactiveMask = r.requireBool( "enable_reactive_mask" );
		cfg.enableAutoExposure = r.requireBool( "enable_auto_exposure" );
		cfg.depthReversed = r.requireBool( "depth_reversed" );

		cfg.minUpscaleRatio = r.requireFloatAtLeast( "min_upscale_ratio", 1.0f );
		cfg.maxUpscaleRatio = r.requireFloatAtLeast( "max_upscale_ratio", 1.0f );
		if ( r.ok() && cfg.minUpscaleRatio > cfg.maxUpscaleRatio ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "min_upscale_ratio",
					"min_upscale_ratio must be <= max_upscale_ratio" );
		}
		cfg.haltonJitterSequenceLength = r.requireUintAtLeast( "halton_jitter_sequence_length", 1u );
		cfg.mipLodBiasClampMin = r.requireFloat( "mip_lod_bias_clamp_min", -16.0f, 0.0f );
		cfg.mipLodBiasClampMax = r.requireFloat( "mip_lod_bias_clamp_max", -16.0f, 4.0f );
		if ( r.ok() && cfg.mipLodBiasClampMin > cfg.mipLodBiasClampMax ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "mip_lod_bias_clamp_min",
					"mip_lod_bias_clamp_min must be <= mip_lod_bias_clamp_max" );
		}

		cfg.enableFrameGeneration = r.requireBool( "enable_frame_generation" );
		cfg.defaultExtrapolationAlpha = r.requireFloat( "default_extrapolation_alpha", 0.0f, 1.0f );
		cfg.opticalFlowBlockRadiusPx = r.requireUintAtLeast( "optical_flow_block_radius_px", 1u );
		cfg.opticalFlowSearchRadiusPx = r.requireUintAtLeast( "optical_flow_search_radius_px", 1u );
		cfg.opticalFlowPyramidLevels = r.requireUintAtLeast( "optical_flow_pyramid_levels", 1u );
		cfg.opticalFlowMaxMotionPx = r.requireFloatAtLeast( "optical_flow_max_motion_px", 0.5f );
		cfg.opticalFlowMotionWeight = r.requireFloat( "optical_flow_motion_weight", 0.0f, 1.0f );
		cfg.disocclusionDepthThreshold = r.requireFloatAtLeast( "disocclusion_depth_threshold", 1e-5f );
		cfg.disocclusionNormalThreshold = r.requireFloat( "disocclusion_normal_threshold", -1.0f, 1.0f );
		cfg.disocclusionMotionThresholdPx = r.requireFloatAtLeast( "disocclusion_motion_threshold_px", 0.01f );
		cfg.inpaintSearchRadiusPx = r.requireUintAtLeast( "inpaint_search_radius_px", 1u );

		cfg.maxBlasEntries = r.requireUintAtLeast( "max_blas_entries", 1u );
		cfg.maxTlasInstances = r.requireUintAtLeast( "max_tlas_instances", 1u );
		cfg.maxRayQueriesPerBatch = r.requireUintAtLeast( "max_ray_queries_per_batch", 1u );
		cfg.tlasRefitDegradationRatio = r.requireFloatAtLeast( "tlas_refit_degradation_ratio", 1.0f );
		cfg.tlasMaxConsecutiveRefits = r.requireUintAtLeast( "tlas_max_consecutive_refits", 1u );
		cfg.blasCompactionMinBytes = r.requireUintAtLeast( "blas_compaction_min_bytes", 1u );
		cfg.blasCompactionMinSavingsRatio = r.requireFloat( "blas_compaction_min_savings_ratio", 0.0f, 0.99f );
		cfg.tlasCompactionEnabled = r.requireBool( "tlas_compaction_enabled" );

		// Hardware raytracing instance masks on Apple Silicon are 8-bit [1..255].
		cfg.raymaskHybridReflections = r.requireUint( "raymask_hybrid_reflections", 1u, 255u );
		cfg.raymaskRestirGi = r.requireUint( "raymask_restir_gi", 1u, 255u );
		cfg.raymaskSoftCachedShadows = r.requireUint( "raymask_soft_cached_shadows", 1u, 255u );
		cfg.raymaskSpectralCaustics = r.requireUint( "raymask_spectral_caustics", 1u, 255u );
		cfg.raymaskWeatherShelter = r.requireUint( "raymask_weather_shelter", 1u, 255u );

		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<MetalFxUpscalingOpticalFlowAndUnifiedTlasConfig>(
				std::move( st ).error() );
		}
		return engine::core::configOk<MetalFxUpscalingOpticalFlowAndUnifiedTlasConfig>( cfg );
	}

	[[nodiscard]] static engine::core::ConfigResult<const MetalFxUpscalingOpticalFlowAndUnifiedTlasConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<MetalFxUpscalingOpticalFlowAndUnifiedTlasConfig>(
			"Render/Frontier/MetalFxUpscalingOpticalFlowAndUnifiedTlas" );
	}

	[[nodiscard]] uint32_t rayMaskForConsumer( RaytraceConsumerChannel channel ) const noexcept {
		switch ( channel ) {
			case kRayConsumerHybridReflections:
				return raymaskHybridReflections & 0xFFu;
			case kRayConsumerRestirGi:
				return raymaskRestirGi & 0xFFu;
			case kRayConsumerSoftCachedShadows:
				return raymaskSoftCachedShadows & 0xFFu;
			case kRayConsumerSpectralCaustics:
				return raymaskSpectralCaustics & 0xFFu;
			case kRayConsumerWeatherShelter:
				return raymaskWeatherShelter & 0xFFu;
			case kRayConsumerCount:
				break;
		}
		return kRayMaskAll;
	}

	[[nodiscard]] bool isUpscaleRatioAllowed( uint32_t inW, uint32_t inH, uint32_t outW,
											  uint32_t outH ) const noexcept {
		if ( inW == 0u || inH == 0u || outW == 0u || outH == 0u ) {
			return false;
		}
		const float rx = static_cast<float>( outW ) / static_cast<float>( inW );
		const float ry = static_cast<float>( outH ) / static_cast<float>( inH );
		constexpr float kEps = 1e-4f;
		return ( rx + kEps >= minUpscaleRatio ) && ( rx - kEps <= maxUpscaleRatio ) &&
			   ( ry + kEps >= minUpscaleRatio ) && ( ry - kEps <= maxUpscaleRatio );
	}

	// Apple MTLFXTemporalScaler requires dynamic resolution input dimensions to maintain
	// the output aspect ratio within integer pixel rounding tolerance (scaleX == scaleY).
	[[nodiscard]] static bool isAspectRatioCompatible( uint32_t inW, uint32_t inH, uint32_t outW,
													   uint32_t outH ) noexcept {
		if ( inW == 0u || inH == 0u || outW == 0u || outH == 0u ) {
			return false;
		}
		const double lhs = static_cast<double>( inW ) * static_cast<double>( outH );
		const double rhs = static_cast<double>( inH ) * static_cast<double>( outW );
		const double maxOutDim = static_cast<double>( std::max( outW, outH ) );
		const double rx = static_cast<double>( outW ) / static_cast<double>( inW );
		const double ry = static_cast<double>( outH ) / static_cast<double>( inH );
		const double relScaleDiff = std::fabs( rx - ry ) / std::max( std::max( rx, ry ), 1e-6 );
		return ( std::fabs( lhs - rhs ) <= maxOutDim * 1.5 ) && ( relScaleDiff <= 0.02 );
	}

	[[nodiscard]] static uint32_t computeOpticalFlowPyramidLevelCount( uint32_t width, uint32_t height,
																	   uint32_t requestedLevels ) noexcept {
		const uint32_t req = std::clamp( requestedLevels, 1u, 4u );
		uint32_t levels = 1u;
		uint32_t curW = width;
		uint32_t curH = height;
		while ( levels < req && ( curW / 2u ) >= 8u && ( curH / 2u ) >= 8u ) {
			curW /= 2u;
			curH /= 2u;
			levels += 1u;
		}
		return levels;
	}

	[[nodiscard]] static float computeMeanFlowMagPx64( uint64_t flowMagSumQ6, uint32_t validPixelCount ) noexcept {
		if ( validPixelCount == 0u ) {
			return 0.0f;
		}
		return static_cast<float>( static_cast<double>( flowMagSumQ6 ) /
								   ( static_cast<double>( validPixelCount ) *
									 static_cast<double>( kFlowMagFixedScaleInt ) ) );
	}

	[[nodiscard]] float computeMipLodBias( uint32_t inW, uint32_t outW ) const noexcept {
		return frontier_math::computeMetalFxMipLodBias( inW, outW, mipLodBiasClampMin, mipLodBiasClampMax );
	}

	[[nodiscard]] Float2 jitterPxForFrame( uint32_t frameIndex ) const noexcept {
		return frontier_math::haltonJitterPx( frameIndex, haltonJitterSequenceLength );
	}

	[[nodiscard]] OpticalFlowUniforms makeOpticalFlowUniforms( uint32_t width, uint32_t height,
															   uint32_t outputWidth, uint32_t outputHeight,
															   uint32_t frameIndex, float nearPlaneCm,
															   float farPlaneCm,
															   uint32_t extraFlags = 0u ) const noexcept {
		const Float2 jitter = jitterPxForFrame( frameIndex );
		OpticalFlowUniforms u{};
		u.width = width;
		u.height = height;
		u.searchRadiusPx = opticalFlowSearchRadiusPx;
		u.pyramidLevel = 0u;
		u.motionWeight = opticalFlowMotionWeight;
		u.depthDisocclusionThresh = disocclusionDepthThreshold;
		u.extrapolationAlpha = defaultExtrapolationAlpha;
		u.blockRadiusPx = opticalFlowBlockRadiusPx;
		u.jitterXY = jitter;
		u.invJitterXY = simd_make_float2( -jitter.x, -jitter.y );
		u.normalDisocclusionThresh = disocclusionNormalThreshold;
		u.motionDisocclusionThreshPx = disocclusionMotionThresholdPx;
		u.maxMotionPx = opticalFlowMaxMotionPx;
		u.inpaintRadiusPx = inpaintSearchRadiusPx;
		u.outputWidth = outputWidth;
		u.outputHeight = outputHeight;
		u.nearPlaneCm = nearPlaneCm;
		u.farPlaneCm = farPlaneCm;
		u.mipLodBias = computeMipLodBias( width, outputWidth );
		u.frameIndex = frameIndex;
		u.flags = extraFlags | ( depthReversed ? kOpticalFlowFlagDepthReversed : 0u ) |
				  kOpticalFlowFlagEnableInpaint | kOpticalFlowFlagBidirectionalCheck;
		u.pyramidLevelCount = opticalFlowPyramidLevels;
		return u;
	}
};

// ============================================================================
// 2. Affine 3x4 Transform Builders (Column-Major MTLPackedFloat4x3 Compatible)
// ============================================================================
[[nodiscard]] inline std::array<float, 12> makeAffineIdentity4x3() noexcept {
	return {
		1.0f, 0.0f, 0.0f, // col0
		0.0f, 1.0f, 0.0f, // col1
		0.0f, 0.0f, 1.0f, // col2
		0.0f, 0.0f, 0.0f, // col3
	};
}

[[nodiscard]] inline std::array<float, 12> makeAffineTranslation4x3( float tx, float ty, float tz ) noexcept {
	return {
		1.0f, 0.0f, 0.0f, // col0
		0.0f, 1.0f, 0.0f, // col1
		0.0f, 0.0f, 1.0f, // col2
		tx,   ty,   tz,   // col3
	};
}

[[nodiscard]] inline std::array<float, 12> makeAffineScaleTranslation4x3( float sx, float sy, float sz,
																		  float tx, float ty,
																		  float tz ) noexcept {
	return {
		sx,   0.0f, 0.0f, // col0
		0.0f, sy,   0.0f, // col1
		0.0f, 0.0f, sz,   // col2
		tx,   ty,   tz,   // col3
	};
}

// ============================================================================
// 3. Exact CPU Reference for Optical Flow & 120 Hz Frame Extrapolation
//    (Bit-consistent mirror of MetalFxUpscalingOpticalFlowAndUnifiedTlas.metal)
// ============================================================================
namespace optical_flow_ref {

struct CpuOpticalFlowOutput {
	std::vector<Float4> flowRgba{};
	OpticalFlowStatsGpu stats{};
	uint64_t flowMagSumQ6_64 = 0ull;
	uint32_t executedPyramidLevels = 1u;

	[[nodiscard]] float meanFlowMagPx() const noexcept {
		return MetalFxUpscalingOpticalFlowAndUnifiedTlasConfig::computeMeanFlowMagPx64( flowMagSumQ6_64,
																						stats.validPixelCount );
	}
};

struct CpuFrameGenOutput {
	std::vector<Float4> syntheticRgba{};
	std::vector<float> disocclusionMask{};
	OpticalFlowStatsGpu stats{};
};

[[nodiscard]] inline Float3 sanitizeRgbCpu( Float3 c ) noexcept {
	return simd_make_float3( std::isfinite( c.x ) ? std::max( c.x, 0.0f ) : 0.0f,
							 std::isfinite( c.y ) ? std::max( c.y, 0.0f ) : 0.0f,
							 std::isfinite( c.z ) ? std::max( c.z, 0.0f ) : 0.0f );
}

[[nodiscard]] inline Float3 readRgbClampedCpu( std::span<const Float4> img, int32_t x, int32_t y,
											   int32_t w, int32_t h ) noexcept {
	const int32_t cx = std::clamp( x, 0, w - 1 );
	const int32_t cy = std::clamp( y, 0, h - 1 );
	const Float4 px = img[static_cast<size_t>( cy ) * static_cast<size_t>( w ) + static_cast<size_t>( cx )];
	return sanitizeRgbCpu( simd_make_float3( px.x, px.y, px.z ) );
}

[[nodiscard]] inline float readLumaClampedCpu( std::span<const Float4> img, int32_t x, int32_t y,
											   int32_t w, int32_t h ) noexcept {
	return frontier_math::lumaRec709( readRgbClampedCpu( img, x, y, w, h ) );
}

[[nodiscard]] inline float sampleLumaBilinearCpu( std::span<const Float4> img, float px, float py,
												  int32_t w, int32_t h ) noexcept {
	const float cx = std::clamp( px, 0.0f, static_cast<float>( w - 1 ) );
	const float cy = std::clamp( py, 0.0f, static_cast<float>( h - 1 ) );
	const int32_t x0 = static_cast<int32_t>( std::floor( cx ) );
	const int32_t y0 = static_cast<int32_t>( std::floor( cy ) );
	const int32_t x1 = std::min( x0 + 1, w - 1 );
	const int32_t y1 = std::min( y0 + 1, h - 1 );
	const float fx = cx - static_cast<float>( x0 );
	const float fy = cy - static_cast<float>( y0 );

	const float l00 = readLumaClampedCpu( img, x0, y0, w, h );
	const float l10 = readLumaClampedCpu( img, x1, y0, w, h );
	const float l01 = readLumaClampedCpu( img, x0, y1, w, h );
	const float l11 = readLumaClampedCpu( img, x1, y1, w, h );
	const float top = l00 + ( l10 - l00 ) * fx;
	const float bot = l01 + ( l11 - l01 ) * fx;
	return top + ( bot - top ) * fy;
}

[[nodiscard]] inline Float3 sampleRgbBilinearCpu( std::span<const Float4> img, float px, float py,
												  int32_t w, int32_t h ) noexcept {
	const float cx = std::clamp( px, 0.0f, static_cast<float>( w - 1 ) );
	const float cy = std::clamp( py, 0.0f, static_cast<float>( h - 1 ) );
	const int32_t x0 = static_cast<int32_t>( std::floor( cx ) );
	const int32_t y0 = static_cast<int32_t>( std::floor( cy ) );
	const int32_t x1 = std::min( x0 + 1, w - 1 );
	const int32_t y1 = std::min( y0 + 1, h - 1 );
	const float fx = cx - static_cast<float>( x0 );
	const float fy = cy - static_cast<float>( y0 );

	const Float3 c00 = readRgbClampedCpu( img, x0, y0, w, h );
	const Float3 c10 = readRgbClampedCpu( img, x1, y0, w, h );
	const Float3 c01 = readRgbClampedCpu( img, x0, y1, w, h );
	const Float3 c11 = readRgbClampedCpu( img, x1, y1, w, h );
	const Float3 top = c00 + ( c10 - c00 ) * fx;
	const Float3 bot = c01 + ( c11 - c01 ) * fx;
	return top + ( bot - top ) * fy;
}

[[nodiscard]] inline uint32_t computeBlockSignature13Cpu( std::span<const Float4> img, int32_t cx, int32_t cy,
														 int32_t w, int32_t h, int32_t blockR,
														 std::array<Float3, 13>& outRgb13 ) noexcept {
	const int32_t oR = std::max<int32_t>( blockR, 1 );
	const int32_t iR = std::max<int32_t>( oR / 2, 1 );
	const std::array<std::pair<int32_t, int32_t>, 12> offsets = {{
		{ -oR, -oR }, { 0, -oR },  { oR, -oR }, { -iR, -iR },
		{ iR, -iR },  { -oR, 0 },  { oR, 0 },   { -iR, iR },
		{ iR, iR },   { -oR, oR }, { 0, oR },   { oR, oR },
	}};
	const Float3 cRgb = readRgbClampedCpu( img, cx, cy, w, h );
	const float cLuma = frontier_math::lumaRec709( cRgb );
	outRgb13[0] = cRgb;
	uint32_t bits = 0u;
	for ( size_t k = 0u; k < 12u; ++k ) {
		const Float3 v = readRgbClampedCpu( img, cx + offsets[k].first, cy + offsets[k].second, w, h );
		outRgb13[k + 1u] = v;
		if ( frontier_math::lumaRec709( v ) > cLuma + 1e-4f ) {
			bits |= ( 1u << static_cast<uint32_t>( k ) );
		}
	}
	return bits;
}

[[nodiscard]] inline Float2 readFlowClampedCpu( std::span<const Float4> flow, int32_t x, int32_t y,
												int32_t w, int32_t h ) noexcept {
	const int32_t cx = std::clamp( x, 0, w - 1 );
	const int32_t cy = std::clamp( y, 0, h - 1 );
	const Float4 px = flow[static_cast<size_t>( cy ) * static_cast<size_t>( w ) + static_cast<size_t>( cx )];
	return ( std::isfinite( px.x ) && std::isfinite( px.y ) ) ? simd_make_float2( px.x, px.y )
															  : simd_make_float2( 0.0f, 0.0f );
}

[[nodiscard]] inline Float2 sampleFlowBilinearCpu( std::span<const Float4> flow, float px, float py,
												   int32_t w, int32_t h ) noexcept {
	const float cx = std::clamp( px, 0.0f, static_cast<float>( w - 1 ) );
	const float cy = std::clamp( py, 0.0f, static_cast<float>( h - 1 ) );
	const int32_t x0 = static_cast<int32_t>( std::floor( cx ) );
	const int32_t y0 = static_cast<int32_t>( std::floor( cy ) );
	const int32_t x1 = std::min( x0 + 1, w - 1 );
	const int32_t y1 = std::min( y0 + 1, h - 1 );
	const float fx = cx - static_cast<float>( x0 );
	const float fy = cy - static_cast<float>( y0 );

	const Float2 v00 = readFlowClampedCpu( flow, x0, y0, w, h );
	const Float2 v10 = readFlowClampedCpu( flow, x1, y0, w, h );
	const Float2 v01 = readFlowClampedCpu( flow, x0, y1, w, h );
	const Float2 v11 = readFlowClampedCpu( flow, x1, y1, w, h );
	const Float2 top = v00 + ( v10 - v00 ) * fx;
	const Float2 bot = v01 + ( v11 - v01 ) * fx;
	return top + ( bot - top ) * fy;
}

[[nodiscard]] inline std::vector<Float4> downsample2xCpu( std::span<const Float4> src, uint32_t srcW,
														  uint32_t srcH, uint32_t dstW, uint32_t dstH ) {
	std::vector<Float4> dst( static_cast<size_t>( dstW ) * static_cast<size_t>( dstH ),
							 simd_make_float4( 0.0f, 0.0f, 0.0f, 1.0f ) );
	const int32_t sw = static_cast<int32_t>( srcW );
	const int32_t sh = static_cast<int32_t>( srcH );
	for ( uint32_t y = 0u; y < dstH; ++y ) {
		for ( uint32_t x = 0u; x < dstW; ++x ) {
			const int32_t bx = static_cast<int32_t>( x * 2u );
			const int32_t by = static_cast<int32_t>( y * 2u );
			const Float3 c00 = readRgbClampedCpu( src, bx, by, sw, sh );
			const Float3 c10 = readRgbClampedCpu( src, bx + 1, by, sw, sh );
			const Float3 c01 = readRgbClampedCpu( src, bx, by + 1, sw, sh );
			const Float3 c11 = readRgbClampedCpu( src, bx + 1, by + 1, sw, sh );
			const Float3 avg = 0.25f * ( c00 + c10 + c01 + c11 );
			dst[static_cast<size_t>( y ) * static_cast<size_t>( dstW ) + static_cast<size_t>( x )] =
				simd_make_float4( avg.x, avg.y, avg.z, 1.0f );
		}
	}
	return dst;
}

[[nodiscard]] inline CpuOpticalFlowOutput
computeOpticalFlowSingleLevelCpu( const OpticalFlowUniforms& u, std::span<const Float4> prevRgba,
								  std::span<const Float4> currRgba, std::span<const Float2> motionPrior = {},
								  std::span<const Float4> coarseFlow = {}, uint32_t coarseW = 0u,
								  uint32_t coarseH = 0u ) {
	CpuOpticalFlowOutput out{};
	if ( u.width == 0u || u.height == 0u ) {
		return out;
	}
	const size_t pixelCount = static_cast<size_t>( u.width ) * static_cast<size_t>( u.height );
	if ( prevRgba.size() < pixelCount || currRgba.size() < pixelCount ) {
		return out;
	}
	out.flowRgba.resize( pixelCount, simd_make_float4( 0.0f, 0.0f, 0.0f, 0.0f ) );

	const int32_t w = static_cast<int32_t>( u.width );
	const int32_t h = static_cast<int32_t>( u.height );
	const int32_t searchR = std::max<int32_t>( static_cast<int32_t>( u.searchRadiusPx ), 1 );
	const int32_t blockR = std::max<int32_t>( static_cast<int32_t>( u.blockRadiusPx ), 1 );
	const bool useCoarsePrior = ( ( u.flags & kOpticalFlowFlagUseCoarseFlowPrior ) != 0u ) &&
								( coarseW > 0u ) && ( coarseH > 0u ) &&
								( coarseFlow.size() >= static_cast<size_t>( coarseW ) * static_cast<size_t>( coarseH ) );
	const bool usePrior = !useCoarsePrior && ( ( u.flags & kOpticalFlowFlagUseMotionPrior ) != 0u ) &&
						  ( motionPrior.size() >= pixelCount );

	for ( int32_t py = 0; py < h; ++py ) {
		for ( int32_t px = 0; px < w; ++px ) {
			const size_t idx = static_cast<size_t>( py ) * static_cast<size_t>( w ) + static_cast<size_t>( px );

			Float2 priorMv = simd_make_float2( 0.0f, 0.0f );
			if ( useCoarsePrior ) {
				const float cpx = ( static_cast<float>( px ) + 0.5f ) * 0.5f - 0.5f;
				const float cpy = ( static_cast<float>( py ) + 0.5f ) * 0.5f - 0.5f;
				priorMv = sampleFlowBilinearCpu( coarseFlow, cpx, cpy, static_cast<int32_t>( coarseW ),
												 static_cast<int32_t>( coarseH ) ) *
						  2.0f;
			} else if ( usePrior ) {
				const Float2 rp = motionPrior[idx];
				if ( std::isfinite( rp.x ) && std::isfinite( rp.y ) ) {
					priorMv = rp;
				}
			}
			const int32_t baseX = static_cast<int32_t>( std::rint( priorMv.x ) );
			const int32_t baseY = static_cast<int32_t>( std::rint( priorMv.y ) );

			std::array<Float3, 13> currRgb13{};
			const uint32_t currCensus = computeBlockSignature13Cpu( currRgba, px, py, w, h, blockR, currRgb13 );

			float bestCost = 1e30f;
			int32_t bestX = baseX;
			int32_t bestY = baseY;

			for ( int32_t sy = -searchR; sy <= searchR; ++sy ) {
				for ( int32_t sx = -searchR; sx <= searchR; ++sx ) {
					const int32_t candX = baseX + sx;
					const int32_t candY = baseY + sy;
					const int32_t qx = px + candX;
					const int32_t qy = py + candY;
					if ( qx < 0 || qy < 0 || qx >= w || qy >= h ) {
						continue;
					}
					std::array<Float3, 13> prevRgb13{};
					const uint32_t prevCensus =
						computeBlockSignature13Cpu( prevRgba, qx, qy, w, h, blockR, prevRgb13 );
					const float censusCost =
						static_cast<float>( frontier_math::uPopcount( ( currCensus ^ prevCensus ) & 0xFFFu ) ) *
						( 1.0f / 12.0f );

					float sad = 0.0f;
					for ( size_t k = 0u; k < 13u; ++k ) {
						sad += std::fabs( currRgb13[k].x - prevRgb13[k].x ) +
							   std::fabs( currRgb13[k].y - prevRgb13[k].y ) +
							   std::fabs( currRgb13[k].z - prevRgb13[k].z );
					}
					const float meanSad = sad * ( 1.0f / 39.0f );
					const float distPenalty =
						1.5e-4f * std::sqrt( static_cast<float>( sx * sx + sy * sy ) );
					const float totalCost = 0.15f * censusCost + meanSad + distPenalty;

					if ( totalCost < bestCost ) {
						bestCost = totalCost;
						bestX = candX;
						bestY = candY;
					}
				}
			}

			Float2 mv = simd_make_float2( static_cast<float>( bestX ), static_cast<float>( bestY ) );
			const float pfx = static_cast<float>( px );
			const float pfy = static_cast<float>( py );
			for ( uint32_t iter = 0u; iter < 3u; ++iter ) {
				float a00 = 0.0f;
				float a01 = 0.0f;
				float a11 = 0.0f;
				float b0 = 0.0f;
				float b1 = 0.0f;

				for ( int32_t oy = -blockR; oy <= blockR; ++oy ) {
					for ( int32_t ox = -blockR; ox <= blockR; ++ox ) {
						const Float3 c1 = readRgbClampedCpu( currRgba, px + ox, py + oy, w, h );
						const float qx = pfx + static_cast<float>( ox ) + mv.x;
						const float qy = pfy + static_cast<float>( oy ) + mv.y;
						const Float3 c0 = sampleRgbBilinearCpu( prevRgba, qx, qy, w, h );
						const Float3 ix =
							0.5f * ( sampleRgbBilinearCpu( prevRgba, qx + 1.0f, qy, w, h ) -
									 sampleRgbBilinearCpu( prevRgba, qx - 1.0f, qy, w, h ) );
						const Float3 iy =
							0.5f * ( sampleRgbBilinearCpu( prevRgba, qx, qy + 1.0f, w, h ) -
									 sampleRgbBilinearCpu( prevRgba, qx, qy - 1.0f, w, h ) );
						const Float3 it = c1 - c0;

						a00 += simd_dot( ix, ix );
						a01 += simd_dot( ix, iy );
						a11 += simd_dot( iy, iy );
						b0 += simd_dot( ix, it );
						b1 += simd_dot( iy, it );
					}
				}
				const Float2 delta = frontier_math::solveLucasKanadeStep2x2( a00, a01, a11, b0, b1, 0.75f );
				mv += delta;
				if ( simd_dot( delta, delta ) < 1e-6f ) {
					break;
				}
			}

			if ( usePrior && u.motionWeight > 1e-4f ) {
				const float errFlow = std::fabs( readLumaClampedCpu( currRgba, px, py, w, h ) -
												 sampleLumaBilinearCpu( prevRgba, pfx + mv.x, pfy + mv.y, w, h ) );
				const float errPrior =
					std::fabs( readLumaClampedCpu( currRgba, px, py, w, h ) -
							   sampleLumaBilinearCpu( prevRgba, pfx + priorMv.x, pfy + priorMv.y, w, h ) );
				if ( errPrior <= errFlow + 0.02f ) {
					const float wt = std::clamp( u.motionWeight, 0.0f, 1.0f );
					mv = mv + ( priorMv - mv ) * wt;
				}
			}

			if ( !std::isfinite( mv.x ) || !std::isfinite( mv.y ) ) {
				mv = simd_make_float2( 0.0f, 0.0f );
			}
			float mag = simd_length( mv );
			const float maxMotion = std::max( u.maxMotionPx, 0.5f );
			if ( mag > maxMotion ) {
				mv *= ( maxMotion / std::max( mag, 1e-6f ) );
				mag = maxMotion;
				out.stats.clampedMotionCount += 1u;
			}

			float finalErr = 0.0f;
			for ( int32_t oy = -1; oy <= 1; ++oy ) {
				for ( int32_t ox = -1; ox <= 1; ++ox ) {
					const float i1 = readLumaClampedCpu( currRgba, px + ox, py + oy, w, h );
					const float i0 = sampleLumaBilinearCpu(
						prevRgba, pfx + static_cast<float>( ox ) + mv.x, pfy + static_cast<float>( oy ) + mv.y, w, h );
					finalErr += std::fabs( i1 - i0 );
				}
			}
			const float meanErr = finalErr * ( 1.0f / 9.0f );
			const float qcx = pfx + mv.x;
			const float qcy = pfy + mv.y;
			const bool inPrev = ( qcx >= 0.0f ) && ( qcy >= 0.0f ) &&
								( qcx <= static_cast<float>( w - 1 ) ) &&
								( qcy <= static_cast<float>( h - 1 ) );
			const float confidence =
				std::clamp( 1.0f - meanErr * 4.0f, 0.0f, 1.0f ) * ( inPrev ? 1.0f : 0.25f );

			out.flowRgba[idx] = simd_make_float4( mv.x, mv.y, confidence, std::clamp( meanErr, 0.0f, 1.0f ) );
			out.stats.validPixelCount += 1u;
			const uint32_t q6 = static_cast<uint32_t>(
				std::min( mag * static_cast<float>( kFlowMagFixedScaleInt ), 65535.0f ) );
			out.flowMagSumQ6_64 += static_cast<uint64_t>( q6 );
			out.stats.flowMagSumQ6 =
				static_cast<uint32_t>( std::min<uint64_t>( out.flowMagSumQ6_64, UINT32_MAX ) );
		}
	}
	out.executedPyramidLevels = std::max( u.pyramidLevelCount, 1u );
	return out;
}

[[nodiscard]] inline CpuOpticalFlowOutput
computeOpticalFlowCpu( const OpticalFlowUniforms& u, std::span<const Float4> prevRgba,
					   std::span<const Float4> currRgba,
					   std::span<const Float2> motionPrior = {} ) {
	if ( u.width == 0u || u.height == 0u ) {
		return {};
	}
	const uint32_t reqLevels = ( u.pyramidLevelCount > 0u ) ? u.pyramidLevelCount : 1u;
	const uint32_t levels =
		MetalFxUpscalingOpticalFlowAndUnifiedTlasConfig::computeOpticalFlowPyramidLevelCount( u.width, u.height,
																							  reqLevels );
	if ( levels <= 1u ) {
		OpticalFlowUniforms u0 = u;
		u0.pyramidLevel = 0u;
		u0.pyramidLevelCount = 1u;
		return computeOpticalFlowSingleLevelCpu( u0, prevRgba, currRgba, motionPrior );
	}

	std::array<uint32_t, 4> lvlW{};
	std::array<uint32_t, 4> lvlH{};
	std::array<std::vector<Float4>, 4> pyrPrev{};
	std::array<std::vector<Float4>, 4> pyrCurr{};
	lvlW[0] = u.width;
	lvlH[0] = u.height;
	for ( uint32_t l = 1u; l < levels; ++l ) {
		lvlW[l] = lvlW[l - 1u] / 2u;
		lvlH[l] = lvlH[l - 1u] / 2u;
		const auto prevSrc = ( l == 1u ) ? prevRgba : std::span<const Float4>( pyrPrev[l - 1u] );
		const auto currSrc = ( l == 1u ) ? currRgba : std::span<const Float4>( pyrCurr[l - 1u] );
		pyrPrev[l] = downsample2xCpu( prevSrc, lvlW[l - 1u], lvlH[l - 1u], lvlW[l], lvlH[l] );
		pyrCurr[l] = downsample2xCpu( currSrc, lvlW[l - 1u], lvlH[l - 1u], lvlW[l], lvlH[l] );
	}

	CpuOpticalFlowOutput coarseOut{};
	for ( int32_t lvl = static_cast<int32_t>( levels ) - 1; lvl >= 0; --lvl ) {
		const uint32_t ul = static_cast<uint32_t>( lvl );
		OpticalFlowUniforms uLvl = u;
		uLvl.width = lvlW[ul];
		uLvl.height = lvlH[ul];
		uLvl.pyramidLevel = ul;
		uLvl.pyramidLevelCount = levels;
		uLvl.maxMotionPx = std::max( u.maxMotionPx / static_cast<float>( 1u << ul ), 0.5f );

		const auto prevSpan = ( ul == 0u ) ? prevRgba : std::span<const Float4>( pyrPrev[ul] );
		const auto currSpan = ( ul == 0u ) ? currRgba : std::span<const Float4>( pyrCurr[ul] );
		const bool isCoarsest = ( ul + 1u == levels );
		const bool hasExtPrior =
			( ul == 0u ) && ( ( u.flags & kOpticalFlowFlagUseMotionPrior ) != 0u ) && !motionPrior.empty();
		if ( isCoarsest ) {
			uLvl.flags &= ~( kOpticalFlowFlagUseMotionPrior | kOpticalFlowFlagUseCoarseFlowPrior );
			coarseOut = computeOpticalFlowSingleLevelCpu( uLvl, prevSpan, currSpan );
		} else if ( hasExtPrior ) {
			uLvl.flags &= ~kOpticalFlowFlagUseCoarseFlowPrior;
			coarseOut = computeOpticalFlowSingleLevelCpu( uLvl, prevSpan, currSpan, motionPrior );
		} else {
			uLvl.flags = ( uLvl.flags & ~kOpticalFlowFlagUseMotionPrior ) | kOpticalFlowFlagUseCoarseFlowPrior;
			coarseOut = computeOpticalFlowSingleLevelCpu( uLvl, prevSpan, currSpan, {}, coarseOut.flowRgba,
														  lvlW[ul + 1u], lvlH[ul + 1u] );
		}
	}
	coarseOut.executedPyramidLevels = levels;
	return coarseOut;
}

[[nodiscard]] inline CpuFrameGenOutput
extrapolateFrameCpu( const OpticalFlowUniforms& u, std::span<const Float4> prevRgba,
					 std::span<const Float4> currRgba, std::span<const float> prevDepth,
					 std::span<const float> currDepth, std::span<const Float4> flowRgba,
					 std::span<const Float4> prevNormals = {}, std::span<const Float4> currNormals = {} ) {
	CpuFrameGenOutput out{};
	if ( u.width == 0u || u.height == 0u ) {
		return out;
	}
	const size_t pixelCount = static_cast<size_t>( u.width ) * static_cast<size_t>( u.height );
	if ( prevRgba.size() < pixelCount || currRgba.size() < pixelCount || prevDepth.size() < pixelCount ||
		 currDepth.size() < pixelCount || flowRgba.size() < pixelCount ) {
		return out;
	}
	out.syntheticRgba.resize( pixelCount, simd_make_float4( 0.0f, 0.0f, 0.0f, 1.0f ) );
	out.disocclusionMask.resize( pixelCount, 0.0f );

	const int32_t w = static_cast<int32_t>( u.width );
	const int32_t h = static_cast<int32_t>( u.height );
	const float alpha = std::clamp( u.extrapolationAlpha, 0.0f, 1.0f );
	const bool extrapForward = ( ( u.flags & kOpticalFlowFlagExtrapolateForward ) != 0u );
	const bool depthRev = ( ( u.flags & kOpticalFlowFlagDepthReversed ) != 0u );
	const bool hasNormalBufs = ( prevNormals.size() >= pixelCount ) && ( currNormals.size() >= pixelCount );

	auto readDepth = [&]( std::span<const float> dBuf, int32_t x, int32_t y ) noexcept -> float {
		const int32_t cx = std::clamp( x, 0, w - 1 );
		const int32_t cy = std::clamp( y, 0, h - 1 );
		const float d = dBuf[static_cast<size_t>( cy ) * static_cast<size_t>( w ) + static_cast<size_t>( cx )];
		return std::isfinite( d ) ? d : 0.0f;
	};

	auto readNorm = [&]( std::span<const Float4> nBuf, int32_t x, int32_t y, bool& valid ) noexcept -> Float3 {
		if ( !hasNormalBufs ) {
			valid = false;
			return simd_make_float3( 0.0f, 0.0f, 1.0f );
		}
		const int32_t cx = std::clamp( x, 0, w - 1 );
		const int32_t cy = std::clamp( y, 0, h - 1 );
		const Float4 n4 = nBuf[static_cast<size_t>( cy ) * static_cast<size_t>( w ) + static_cast<size_t>( cx )];
		const Float3 n = simd_make_float3( n4.x, n4.y, n4.z );
		const float lenSq = simd_dot( n, n );
		if ( !std::isfinite( lenSq ) || lenSq < 0.25f ) {
			valid = false;
			return simd_make_float3( 0.0f, 0.0f, 1.0f );
		}
		valid = true;
		return n / std::sqrt( lenSq );
	};

	for ( int32_t py = 0; py < h; ++py ) {
		for ( int32_t px = 0; px < w; ++px ) {
			const size_t idx = static_cast<size_t>( py ) * static_cast<size_t>( w ) + static_cast<size_t>( px );
			const Float4 fl = flowRgba[idx];
			Float2 mv = simd_make_float2( fl.x, fl.y );
			if ( !std::isfinite( mv.x ) || !std::isfinite( mv.y ) ) {
				mv = simd_make_float2( 0.0f, 0.0f );
			}
			const float pfx = static_cast<float>( px );
			const float pfy = static_cast<float>( py );
			const float posCurrX = extrapForward ? ( pfx + alpha * mv.x ) : ( pfx - alpha * mv.x );
			const float posCurrY = extrapForward ? ( pfy + alpha * mv.y ) : ( pfy - alpha * mv.y );
			const float posPrevX = extrapForward ? ( pfx + ( 1.0f + alpha ) * mv.x ) : ( pfx + ( 1.0f - alpha ) * mv.x );
			const float posPrevY = extrapForward ? ( pfy + ( 1.0f + alpha ) * mv.y ) : ( pfy + ( 1.0f - alpha ) * mv.y );

			const bool inCurr = ( posCurrX >= 0.0f ) && ( posCurrY >= 0.0f ) &&
								( posCurrX <= static_cast<float>( w - 1 ) ) &&
								( posCurrY <= static_cast<float>( h - 1 ) );
			const bool inPrev = ( posPrevX >= 0.0f ) && ( posPrevY >= 0.0f ) &&
								( posPrevX <= static_cast<float>( w - 1 ) ) &&
								( posPrevY <= static_cast<float>( h - 1 ) );

			const int32_t idxCurrX = std::clamp( static_cast<int32_t>( std::rint( posCurrX ) ), 0, w - 1 );
			const int32_t idxCurrY = std::clamp( static_cast<int32_t>( std::rint( posCurrY ) ), 0, h - 1 );
			const int32_t idxPrevX = std::clamp( static_cast<int32_t>( std::rint( posPrevX ) ), 0, w - 1 );
			const int32_t idxPrevY = std::clamp( static_cast<int32_t>( std::rint( posPrevY ) ), 0, h - 1 );

			const Float3 cCurr = sampleRgbBilinearCpu( currRgba, posCurrX, posCurrY, w, h );
			const Float3 cPrev = sampleRgbBilinearCpu( prevRgba, posPrevX, posPrevY, w, h );

			const float dCurrLin = frontier_math::depthSampleToLinearCm(
				readDepth( currDepth, idxCurrX, idxCurrY ), u.nearPlaneCm, u.farPlaneCm, depthRev );
			const float dPrevLin = frontier_math::depthSampleToLinearCm(
				readDepth( prevDepth, idxPrevX, idxPrevY ), u.nearPlaneCm, u.farPlaneCm, depthRev );
			const float dCenterCurrLin = frontier_math::depthSampleToLinearCm(
				readDepth( currDepth, px, py ), u.nearPlaneCm, u.farPlaneCm, depthRev );
			const float dCenterPrevLin = frontier_math::depthSampleToLinearCm(
				readDepth( prevDepth, px, py ), u.nearPlaneCm, u.farPlaneCm, depthRev );

			bool validNC = false;
			bool validNP = false;
			const Float3 nCurr = readNorm( currNormals, idxCurrX, idxCurrY, validNC );
			const Float3 nPrev = readNorm( prevNormals, idxPrevX, idxPrevY, validNP );
			const bool hasNormals = validNC && validNP;
			const float normalDot = hasNormals ? simd_dot( nCurr, nPrev ) : 1.0f;

			float motionJumpPx = 0.0f;
			if ( ( u.flags & kOpticalFlowFlagBidirectionalCheck ) != 0u ) {
				const Float4 fAtC = flowRgba[static_cast<size_t>( idxCurrY ) * static_cast<size_t>( w ) +
											 static_cast<size_t>( idxCurrX )];
				if ( std::isfinite( fAtC.x ) && std::isfinite( fAtC.y ) ) {
					motionJumpPx = simd_length( mv - simd_make_float2( fAtC.x, fAtC.y ) );
				}
			}

			const uint32_t disoccBits = frontier_math::evaluateDisocclusionMask(
				dCurrLin, dPrevLin, dCenterCurrLin, dCenterPrevLin, normalDot, hasNormals, motionJumpPx,
				u.depthDisocclusionThresh, u.normalDisocclusionThresh, u.motionDisocclusionThreshPx,
				inCurr, inPrev );

			Float3 outRgb = simd_make_float3( 0.0f, 0.0f, 0.0f );
			if ( disoccBits == kDisocclusionNone ) {
				const float wPrev = extrapForward ? 0.0f : alpha;
				outRgb = cCurr + ( cPrev - cCurr ) * wPrev;
				out.disocclusionMask[idx] = 0.0f;
			} else {
				out.disocclusionMask[idx] = 1.0f;
				out.stats.disoccludedPixelCount += 1u;

				const Float3 cCenterCurr = readRgbClampedCpu( currRgba, px, py, w, h );
				const float targetBgDepth = std::max( dCenterCurrLin, std::max( dCurrLin, dPrevLin ) );
				Float3 anchorRgb = cCenterCurr;
				bool anchorValid = true;
				if ( dCenterCurrLin >= dCurrLin && dCenterCurrLin >= dPrevLin ) {
					anchorRgb = cCenterCurr;
					anchorValid = true;
				} else if ( inCurr && ( !inPrev || dCurrLin >= dPrevLin ) ) {
					anchorRgb = cCurr;
					anchorValid = true;
				} else if ( inPrev ) {
					anchorRgb = cPrev;
					anchorValid = true;
				} else {
					anchorRgb = cCenterCurr;
					anchorValid = false;
				}

				if ( ( u.flags & kOpticalFlowFlagEnableInpaint ) != 0u ) {
					const int32_t inpaintR = std::max<int32_t>( static_cast<int32_t>( u.inpaintRadiusPx ), 1 );
					const float sigma2 = std::max( static_cast<float>( inpaintR * inpaintR ) * 0.5f, 0.5f );
					const float depthTol = std::max( u.depthDisocclusionThresh * 2.0f, 0.05f );

					Float3 sumRgb = simd_make_float3( 0.0f, 0.0f, 0.0f );
					float sumW = 0.0f;

					for ( int32_t oy = -inpaintR; oy <= inpaintR; ++oy ) {
						for ( int32_t ox = -inpaintR; ox <= inpaintR; ++ox ) {
							const int32_t qx = px + ox;
							const int32_t qy = py + oy;
							if ( qx < 0 || qy < 0 || qx >= w || qy >= h ) {
								continue;
							}
							const float dQ = frontier_math::depthSampleToLinearCm(
								readDepth( currDepth, qx, qy ), u.nearPlaneCm, u.farPlaneCm, depthRev );
							const float relDQ = std::fabs( dQ - targetBgDepth ) / std::max( targetBgDepth, 1e-3f );
							if ( relDQ > depthTol ) {
								continue;
							}
							const size_t qIdx =
								static_cast<size_t>( qy ) * static_cast<size_t>( w ) + static_cast<size_t>( qx );
							const float confQ = std::clamp( flowRgba[qIdx].z, 0.0f, 1.0f );
							const float dist2 = static_cast<float>( ox * ox + oy * oy );
							const float weight = std::exp( -0.5f * dist2 / sigma2 ) * std::max( confQ, 0.1f );
							sumRgb += readRgbClampedCpu( currRgba, qx, qy, w, h ) * weight;
							sumW += weight;
						}
					}
					if ( sumW > 1e-4f ) {
						const Float3 inpaintRgb = sumRgb / sumW;
						outRgb = anchorValid ? ( anchorRgb + ( inpaintRgb - anchorRgb ) * 0.5f ) : inpaintRgb;
					} else {
						outRgb = anchorRgb;
					}
				} else {
					outRgb = anchorRgb;
				}
			}

			const Float3 clean = sanitizeRgbCpu( outRgb );
			out.syntheticRgba[idx] = simd_make_float4( clean.x, clean.y, clean.z, 1.0f );
		}
	}
	return out;
}

} // namespace optical_flow_ref

// ============================================================================
// 4. UnifiedSceneTlasManager:
//    Zero-Steady-State-Allocation BLAS Registry, Multi-Consumer Raymask Manager,
//    SAH Quality-Degradation Refit-vs-Rebuild Scheduler & Live Metal RT Builder
// ============================================================================
enum class TlasUpdateAction : uint8_t {
	kNone = 0u,
	kRefit = 1u,
	kRebuild = 2u,
};

struct BlasEntryMetadata {
	TlasAabb localBounds = frontier_math::makeEmptyTlasAabb();
	uint64_t rawBytes = 0u;
	uint64_t compactedBytes = 0u;
	uint32_t triangleCount = 0u;
	bool compacted = false;
};

class UnifiedSceneTlasManager {
public:
	UnifiedSceneTlasManager() = default;

	[[nodiscard]] bool initialize( const MetalFxUpscalingOpticalFlowAndUnifiedTlasConfig& cfg ) {
		cfg_ = cfg;
		blasEntries_.clear();
		instances_.clear();
		buildAabbs_.clear();
		currAabbs_.clear();
		activeFlags_.clear();
		denseInstanceIndices_.clear();
		refitCount_ = 0u;
		rebuildCount_ = 0u;
		consecutiveRefits_ = 0u;
		compactedBytesSaved_ = 0u;
		tlasBuilt_ = false;
		topologyDirty_ = false;
		transformsDirty_ = false;
		builtInstanceCount_ = 0u;

		if ( !cfg_.enabled ) {
			return true;
		}
		blasEntries_.reserve( cfg_.maxBlasEntries );
		instances_.reserve( cfg_.maxTlasInstances );
		buildAabbs_.reserve( cfg_.maxTlasInstances );
		currAabbs_.reserve( cfg_.maxTlasInstances );
		activeFlags_.reserve( cfg_.maxTlasInstances );
		denseInstanceIndices_.reserve( cfg_.maxTlasInstances );
		return true;
	}

	// Pure C++20 BLAS registration (for CPU-only tests & scene graph dry-runs).
	[[nodiscard]] bool registerBlasMetadata( TlasAabb localBounds, uint32_t triangleCount, uint64_t rawBytes,
											 uint64_t compactedBytes, uint32_t& outBlasHandle ) {
		if ( !cfg_.enabled || blasEntries_.size() >= cfg_.maxBlasEntries ) {
			return false;
		}
		BlasEntryMetadata entry{};
		entry.localBounds = localBounds;
		entry.triangleCount = triangleCount;
		entry.rawBytes = rawBytes;
		entry.compactedBytes = ( compactedBytes > 0u ) ? compactedBytes : rawBytes;
		entry.compacted = ( compactedBytes > 0u && compactedBytes < rawBytes );
		if ( entry.compacted ) {
			compactedBytesSaved_ += ( rawBytes - compactedBytes );
		}
		outBlasHandle = static_cast<uint32_t>( blasEntries_.size() );
		blasEntries_.push_back( entry );
		topologyDirty_ = true;
		return true;
	}

	// Adds a scene instance referencing a registered BLAS. Zero reallocs up to cfg.maxTlasInstances.
	[[nodiscard]] bool addInstance( uint32_t blasHandle, const std::array<float, 12>& transformColMajor4x3,
									uint32_t instanceMask, uint32_t materialId, uint32_t& outInstanceId,
									uint32_t flags = kTlasInstanceFlagOpaque | kTlasInstanceFlagDisableCulling ) {
		if ( !cfg_.enabled || blasHandle >= blasEntries_.size() || instances_.size() >= cfg_.maxTlasInstances ) {
			return false;
		}
		UnifiedTlasInstanceGpu inst{};
		for ( size_t k = 0u; k < 3u; ++k ) {
			inst.transformCol0[k] = transformColMajor4x3[0u + k];
			inst.transformCol1[k] = transformColMajor4x3[3u + k];
			inst.transformCol2[k] = transformColMajor4x3[6u + k];
			inst.transformCol3[k] = transformColMajor4x3[9u + k];
		}
		inst.blasHandle = blasHandle;
		inst.instanceMask = instanceMask & 0xFFu;
		inst.materialId = materialId;
		inst.flags = flags;

		const TlasAabb worldB = frontier_math::transformTlasAabb( blasEntries_[blasHandle].localBounds, inst );
		outInstanceId = static_cast<uint32_t>( instances_.size() );
		instances_.push_back( inst );
		buildAabbs_.push_back( worldB );
		currAabbs_.push_back( worldB );
		activeFlags_.push_back( 1u );
		topologyDirty_ = true;
		transformsDirty_ = true;
		return true;
	}

	// Zero-allocation steady-state transform update.
	[[nodiscard]] bool updateInstanceTransform( uint32_t instanceId,
												const std::array<float, 12>& transformColMajor4x3 ) noexcept {
		if ( !cfg_.enabled || instanceId >= instances_.size() || activeFlags_[instanceId] == 0u ) {
			return false;
		}
		UnifiedTlasInstanceGpu& inst = instances_[instanceId];
		for ( size_t k = 0u; k < 3u; ++k ) {
			inst.transformCol0[k] = transformColMajor4x3[0u + k];
			inst.transformCol1[k] = transformColMajor4x3[3u + k];
			inst.transformCol2[k] = transformColMajor4x3[6u + k];
			inst.transformCol3[k] = transformColMajor4x3[9u + k];
		}
		currAabbs_[instanceId] =
			frontier_math::transformTlasAabb( blasEntries_[inst.blasHandle].localBounds, inst );
		transformsDirty_ = true;
		return true;
	}

	// Zero-allocation steady-state raymask update.
	[[nodiscard]] bool updateInstanceMask( uint32_t instanceId, uint32_t instanceMask ) noexcept {
		if ( !cfg_.enabled || instanceId >= instances_.size() || activeFlags_[instanceId] == 0u ) {
			return false;
		}
		instances_[instanceId].instanceMask = instanceMask & 0xFFu;
		transformsDirty_ = true;
		return true;
	}

	// Zero-allocation instance removal (triggers rebuild on next TLAS update).
	[[nodiscard]] bool removeInstance( uint32_t instanceId ) noexcept {
		if ( !cfg_.enabled || instanceId >= instances_.size() || activeFlags_[instanceId] == 0u ) {
			return false;
		}
		activeFlags_[instanceId] = 0u;
		instances_[instanceId].instanceMask = 0u;
		instances_[instanceId].flags |= kTlasInstanceFlagHidden;
		topologyDirty_ = true;
		return true;
	}

	[[nodiscard]] float currentSahDegradationRatio() const noexcept {
		if ( !cfg_.enabled || !tlasBuilt_ ) {
			return 1.0f;
		}
		float sumBuildArea = 0.0f;
		float sumUnionArea = 0.0f;
		TlasAabb buildRoot = frontier_math::makeEmptyTlasAabb();
		TlasAabb currRoot = frontier_math::makeEmptyTlasAabb();

		for ( size_t i = 0u; i < instances_.size(); ++i ) {
			if ( activeFlags_[i] == 0u ) {
				continue;
			}
			const TlasAabb bA = buildAabbs_[i];
			const TlasAabb cA = currAabbs_[i];
			const TlasAabb uA = frontier_math::unionTlasAabb( bA, cA );
			sumBuildArea += frontier_math::aabbSurfaceArea( bA );
			sumUnionArea += frontier_math::aabbSurfaceArea( uA );
			buildRoot = frontier_math::unionTlasAabb( buildRoot, bA );
			currRoot = frontier_math::unionTlasAabb( currRoot, cA );
		}
		return frontier_math::computeSahDegradationRatio( sumUnionArea, frontier_math::aabbSurfaceArea( currRoot ),
														  sumBuildArea, frontier_math::aabbSurfaceArea( buildRoot ) );
	}

	[[nodiscard]] TlasUpdateAction evaluateUpdatePolicy( float* outDegradationRatio = nullptr ) const noexcept {
		const float ratio = currentSahDegradationRatio();
		if ( outDegradationRatio != nullptr ) {
			*outDegradationRatio = ratio;
		}
		if ( !cfg_.enabled ) {
			return TlasUpdateAction::kNone;
		}
		const uint32_t active = activeInstanceCount();
		if ( active == 0u ) {
			// Removing the last live instance from an already-built TLAS MUST trigger a rebuild
			// so builtInstanceCount_ resets to 0 and ghost geometry can never be intersected!
			return ( topologyDirty_ && tlasBuilt_ ) ? TlasUpdateAction::kRebuild : TlasUpdateAction::kNone;
		}
		if ( !tlasBuilt_ || topologyDirty_ || consecutiveRefits_ >= cfg_.tlasMaxConsecutiveRefits ) {
			return TlasUpdateAction::kRebuild;
		}
		if ( ratio >= cfg_.tlasRefitDegradationRatio ) {
			return TlasUpdateAction::kRebuild;
		}
		if ( transformsDirty_ ) {
			return TlasUpdateAction::kRefit;
		}
		return TlasUpdateAction::kNone;
	}

	// Advances CPU-only TLAS state (used when running purely on CPU without Metal device).
	[[nodiscard]] TlasUpdateAction applyCpuUpdate() noexcept {
		const TlasUpdateAction action = evaluateUpdatePolicy();
		if ( action == TlasUpdateAction::kRefit ) {
			refitCount_ += 1u;
			consecutiveRefits_ += 1u;
			transformsDirty_ = false;
		} else if ( action == TlasUpdateAction::kRebuild ) {
			rebuildCount_ += 1u;
			consecutiveRefits_ = 0u;
			topologyDirty_ = false;
			transformsDirty_ = false;
			for ( size_t i = 0u; i < instances_.size(); ++i ) {
				buildAabbs_[i] = currAabbs_[i];
			}
			builtInstanceCount_ = activeInstanceCount();
			tlasBuilt_ = ( builtInstanceCount_ > 0u );
		}
		return action;
	}

	[[nodiscard]] uint32_t rayMaskForConsumer( RaytraceConsumerChannel channel ) const noexcept {
		return cfg_.rayMaskForConsumer( channel );
	}

	[[nodiscard]] uint32_t blasCount() const noexcept { return static_cast<uint32_t>( blasEntries_.size() ); }
	[[nodiscard]] uint32_t instanceSlotCount() const noexcept {
		return static_cast<uint32_t>( instances_.size() );
	}
	[[nodiscard]] uint32_t activeInstanceCount() const noexcept {
		uint32_t n = 0u;
		for ( uint8_t a : activeFlags_ ) {
			n += ( a != 0u ) ? 1u : 0u;
		}
		return n;
	}
	[[nodiscard]] uint32_t refitCount() const noexcept { return refitCount_; }
	[[nodiscard]] uint32_t rebuildCount() const noexcept { return rebuildCount_; }
	[[nodiscard]] uint32_t consecutiveRefits() const noexcept { return consecutiveRefits_; }
	[[nodiscard]] uint32_t builtInstanceCount() const noexcept { return builtInstanceCount_; }
	[[nodiscard]] uint64_t compactedBytesSaved() const noexcept { return compactedBytesSaved_; }
	[[nodiscard]] const MetalFxUpscalingOpticalFlowAndUnifiedTlasConfig& config() const noexcept { return cfg_; }
	[[nodiscard]] std::span<const BlasEntryMetadata> blasEntries() const noexcept { return blasEntries_; }
	[[nodiscard]] std::span<const UnifiedTlasInstanceGpu> instances() const noexcept { return instances_; }

#if defined( __OBJC__ )
	static constexpr uint32_t kMaxInFlightFrames = 3u;

	[[nodiscard]] bool initializeGpu( id<MTLDevice> device,
									  const MetalFxUpscalingOpticalFlowAndUnifiedTlasConfig& cfg,
									  std::string* errorOut = nullptr ) {
		if ( !initialize( cfg ) ) {
			setError( errorOut, "UnifiedSceneTlasManager host initialization failed" );
			return false;
		}
		device_ = nil;
		blasObjArray_ = nil;
		tlas_ = nil;
		tlasDesc_ = nil;
		for ( uint32_t s = 0u; s < kMaxInFlightFrames; ++s ) {
			instanceDescBufs_[s] = nil;
			instanceMetaBufs_[s] = nil;
			slotReadyTicket_[s] = 0ull;
		}
		uploadFenceEvent_ = nil;
		nextUploadTicket_ = 0ull;
		activeUploadSlot_ = 0u;
		lastSubmittedSlot_ = 0u;
		tlasScratchBuf_ = nil;
		compactionSizeBuf_ = nil;
		tlasCapacityBytes_ = 0u;
		tlasScratchBytes_ = 0u;
		tlasDescBound_ = false;

		if ( !cfg_.enabled ) {
			return true;
		}
		if ( device == nil ) {
			setError( errorOut, "UnifiedSceneTlasManager requires a valid MTLDevice" );
			return false;
		}
		if ( ![device supportsRaytracing] ) {
			setError( errorOut, "MTLDevice does not support hardware raytracing" );
			return false;
		}

		device_ = device;
		blasObjArray_ = [NSMutableArray arrayWithCapacity:cfg_.maxBlasEntries];
		tlasDesc_ = [MTLInstanceAccelerationStructureDescriptor descriptor];
		tlasDesc_.usage = MTLAccelerationStructureUsageRefit;

		const size_t descBytes =
			sizeof( MTLAccelerationStructureInstanceDescriptor ) * static_cast<size_t>( cfg_.maxTlasInstances );
		const size_t metaBytes =
			sizeof( UnifiedTlasInstanceGpu ) * static_cast<size_t>( cfg_.maxTlasInstances );
		if ( descBytes > device_.maxBufferLength || metaBytes > device_.maxBufferLength ) {
			setError( errorOut, "Configured max_tlas_instances exceeds device maxBufferLength" );
			return false;
		}

		uploadFenceEvent_ = [device_ newSharedEvent];
		if ( uploadFenceEvent_ == nil ) {
			setError( errorOut, "Failed to allocate UnifiedSceneTlasManager MTLSharedEvent" );
			return false;
		}
		uploadFenceEvent_.signaledValue = 0ull;

		for ( uint32_t s = 0u; s < kMaxInFlightFrames; ++s ) {
			instanceDescBufs_[s] = [device_ newBufferWithLength:descBytes options:MTLResourceStorageModeShared];
			instanceMetaBufs_[s] = [device_ newBufferWithLength:metaBytes options:MTLResourceStorageModeShared];
			if ( !instanceDescBufs_[s] || !instanceMetaBufs_[s] ) {
				setError( errorOut, "Failed to pre-allocate UnifiedSceneTlasManager ring upload buffers" );
				return false;
			}
		}
		compactionSizeBuf_ = [device_ newBufferWithLength:16u options:MTLResourceStorageModeShared];
		tlasScratchBytes_ = 65536u;
		tlasScratchBuf_ = [device_ newBufferWithLength:tlasScratchBytes_ options:MTLResourceStorageModePrivate];

		if ( !compactionSizeBuf_ || !tlasScratchBuf_ ) {
			setError( errorOut, "Failed to pre-allocate UnifiedSceneTlasManager Metal buffers" );
			return false;
		}
		return true;
	}

	// Builds and optionally compacts a real hardware triangle BLAS on Apple Silicon.
	[[nodiscard]] bool registerTriangleBlas( id<MTLDevice> device, id<MTLCommandQueue> queue,
											 std::span<const simd_float3> vertices,
											 std::span<const uint32_t> indices, uint32_t& outBlasHandle,
											 bool allowCompaction = true, std::string* errorOut = nullptr ) {
		if ( !cfg_.enabled ) {
			setError( errorOut, "UnifiedSceneTlasManager is disabled" );
			return false;
		}
		if ( device == nil || queue == nil || vertices.empty() || indices.size() < 3u ||
			 ( indices.size() % 3u ) != 0u ) {
			setError( errorOut, "Invalid triangle mesh input for BLAS build" );
			return false;
		}
		if ( blasEntries_.size() >= cfg_.maxBlasEntries ) {
			setError( errorOut, "BLAS count reached configured max_blas_entries capacity" );
			return false;
		}
		for ( uint32_t idx : indices ) {
			if ( idx >= vertices.size() ) {
				setError( errorOut, "BLAS triangle index out of vertex buffer bounds" );
				return false;
			}
		}
		if ( device_ == nil ) {
			if ( !initializeGpu( device, cfg_, errorOut ) ) {
				return false;
			}
		}

		// Pack vertices tightly into MTLPackedFloat3 (12 B/vert) and compute exact local AABB.
		std::vector<MTLPackedFloat3> packedVerts;
		packedVerts.reserve( vertices.size() );
		TlasAabb localB = frontier_math::makeEmptyTlasAabb();
		for ( const simd_float3& v : vertices ) {
			packedVerts.push_back( MTLPackedFloat3Make( v.x, v.y, v.z ) );
			localB.minX = std::min( localB.minX, v.x );
			localB.minY = std::min( localB.minY, v.y );
			localB.minZ = std::min( localB.minZ, v.z );
			localB.maxX = std::max( localB.maxX, v.x );
			localB.maxY = std::max( localB.maxY, v.y );
			localB.maxZ = std::max( localB.maxZ, v.z );
		}

		id<MTLBuffer> vBuf = [device_ newBufferWithBytes:packedVerts.data()
												  length:packedVerts.size() * sizeof( MTLPackedFloat3 )
												 options:MTLResourceStorageModeShared];
		id<MTLBuffer> iBuf = [device_ newBufferWithBytes:indices.data()
												  length:indices.size() * sizeof( uint32_t )
												 options:MTLResourceStorageModeShared];
		if ( !vBuf || !iBuf ) {
			setError( errorOut, "Failed to allocate transient BLAS geometry buffers" );
			return false;
		}

		MTLAccelerationStructureTriangleGeometryDescriptor* geo =
			[MTLAccelerationStructureTriangleGeometryDescriptor descriptor];
		geo.vertexBuffer = vBuf;
		geo.vertexFormat = MTLAttributeFormatFloat3;
		geo.vertexStride = sizeof( MTLPackedFloat3 );
		geo.indexBuffer = iBuf;
		geo.indexType = MTLIndexTypeUInt32;
		geo.triangleCount = indices.size() / 3u;
		geo.opaque = YES;

		MTLPrimitiveAccelerationStructureDescriptor* blasDesc =
			[MTLPrimitiveAccelerationStructureDescriptor descriptor];
		blasDesc.geometryDescriptors = @[ geo ];
		blasDesc.usage = MTLAccelerationStructureUsageNone;

		const MTLAccelerationStructureSizes sizes = [device_ accelerationStructureSizesWithDescriptor:blasDesc];
		id<MTLAccelerationStructure> rawBlas =
			[device_ newAccelerationStructureWithSize:sizes.accelerationStructureSize];
		id<MTLBuffer> buildScratch =
			[device_ newBufferWithLength:std::max<NSUInteger>( sizes.buildScratchBufferSize, 256u )
								 options:MTLResourceStorageModePrivate];
		if ( !rawBlas || !buildScratch ) {
			setError( errorOut, "Failed to allocate raw Metal BLAS or scratch buffer" );
			return false;
		}

		// Build BLAS and query its exact hardware compacted size in a single command buffer.
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		id<MTLAccelerationStructureCommandEncoder> enc = [cmd accelerationStructureCommandEncoder];
		if ( !enc ) {
			setError( errorOut, "Failed to create acceleration structure command encoder for BLAS" );
			return false;
		}
		[enc buildAccelerationStructure:rawBlas
							 descriptor:blasDesc
						  scratchBuffer:buildScratch
					scratchBufferOffset:0u];
		[enc writeCompactedAccelerationStructureSize:rawBlas toBuffer:compactionSizeBuf_ offset:0u];
		[enc endEncoding];
		[cmd commit];
		[cmd waitUntilCompleted];
		if ( cmd.status != MTLCommandBufferStatusCompleted ) {
			setError( errorOut, "Metal BLAS build command buffer failed", cmd.error );
			return false;
		}

		uint32_t compactedSize32 = 0u;
		std::memcpy( &compactedSize32, compactionSizeBuf_.contents, sizeof( compactedSize32 ) );
		const uint64_t rawBytes = static_cast<uint64_t>( sizes.accelerationStructureSize );
		uint64_t finalBytes = rawBytes;
		id<MTLAccelerationStructure> finalBlas = rawBlas;
		bool didCompact = false;

		if ( allowCompaction && compactedSize32 > 0u && rawBytes >= cfg_.blasCompactionMinBytes &&
			 static_cast<uint64_t>( compactedSize32 ) < rawBytes ) {
			const uint64_t saved = rawBytes - static_cast<uint64_t>( compactedSize32 );
			const float savingsRatio = static_cast<float>( saved ) / static_cast<float>( rawBytes );
			if ( savingsRatio >= cfg_.blasCompactionMinSavingsRatio ) {
				id<MTLAccelerationStructure> compactBlas =
					[device_ newAccelerationStructureWithSize:compactedSize32];
				if ( compactBlas != nil ) {
					id<MTLCommandBuffer> cCmd = [queue commandBuffer];
					id<MTLAccelerationStructureCommandEncoder> cEnc =
						[cCmd accelerationStructureCommandEncoder];
					[cEnc copyAndCompactAccelerationStructure:rawBlas toAccelerationStructure:compactBlas];
					[cEnc endEncoding];
					[cCmd commit];
					[cCmd waitUntilCompleted];
					if ( cCmd.status == MTLCommandBufferStatusCompleted ) {
						finalBlas = compactBlas;
						finalBytes = static_cast<uint64_t>( compactedSize32 );
						didCompact = true;
					}
				}
			}
		}

		BlasEntryMetadata entry{};
		entry.localBounds = localB;
		entry.triangleCount = static_cast<uint32_t>( indices.size() / 3u );
		entry.rawBytes = rawBytes;
		entry.compactedBytes = finalBytes;
		entry.compacted = didCompact;
		if ( didCompact && rawBytes > finalBytes ) {
			compactedBytesSaved_ += ( rawBytes - finalBytes );
		}

		outBlasHandle = static_cast<uint32_t>( blasEntries_.size() );
		blasEntries_.push_back( entry );
		[blasObjArray_ addObject:finalBlas];
		tlasDescBound_ = false;
		topologyDirty_ = true;
		return true;
	}

	// Zero-allocation steady-state dense instance descriptor & metadata sync for in-place TLAS refit.
	[[nodiscard]] uint32_t prepareRefitInstanceDescriptors() noexcept {
		const uint32_t slot = activeUploadSlot_;
		if ( !cfg_.enabled || instanceDescBufs_[slot] == nil || instanceMetaBufs_[slot] == nil ) {
			return 0u;
		}
		waitForUploadSlot( slot );
		auto* descDst =
			static_cast<MTLAccelerationStructureInstanceDescriptor*>( instanceDescBufs_[slot].contents );
		auto* metaDst = static_cast<UnifiedTlasInstanceGpu*>( instanceMetaBufs_[slot].contents );
		const uint32_t count = static_cast<uint32_t>( denseInstanceIndices_.size() );
		for ( uint32_t i = 0u; i < count; ++i ) {
			const uint32_t instSlot = denseInstanceIndices_[i];
			writeInstanceDescriptorAt( descDst, metaDst, i, instances_[instSlot], activeFlags_[instSlot] != 0u );
		}
		return count;
	}

	// Encodes either fast O(N) TLAS refit (ZERO engine C++ heap allocations!) or full TLAS rebuild into `cmd`.
	[[nodiscard]] bool encodeUpdateTlas( id<MTLCommandBuffer> cmd, TlasUpdateAction* outActionTaken = nullptr,
										 std::string* errorOut = nullptr ) {
		const TlasUpdateAction action = evaluateUpdatePolicy();
		if ( outActionTaken != nullptr ) {
			*outActionTaken = action;
		}
		if ( !cfg_.enabled || action == TlasUpdateAction::kNone ) {
			return true;
		}
		if ( device_ == nil || cmd == nil || blasObjArray_ == nil ) {
			setError( errorOut, "UnifiedSceneTlasManager GPU state not initialized" );
			return false;
		}

		const uint32_t slot = activeUploadSlot_;
		id<MTLBuffer> descBuf = instanceDescBufs_[slot];
		id<MTLBuffer> metaBuf = instanceMetaBufs_[slot];
		if ( descBuf == nil || metaBuf == nil ) {
			setError( errorOut, "UnifiedSceneTlasManager ring upload buffer is nil" );
			return false;
		}

		if ( action == TlasUpdateAction::kRefit && tlas_ != nil ) {
			// Zero-allocation in-place refit over the exact built dense instance table.
			const uint32_t count = prepareRefitInstanceDescriptors();
			tlasDesc_.instanceCount = count;
			tlasDesc_.instanceDescriptorBuffer = descBuf;
			tlasDesc_.instanceDescriptorBufferOffset = 0u;
			if ( !tlasDescBound_ ) {
				tlasDesc_.instanceDescriptorStride = sizeof( MTLAccelerationStructureInstanceDescriptor );
				tlasDesc_.instancedAccelerationStructures = blasObjArray_;
				tlasDesc_.usage = MTLAccelerationStructureUsageRefit;
				tlasDescBound_ = true;
			}

			id<MTLAccelerationStructureCommandEncoder> enc = [cmd accelerationStructureCommandEncoder];
			if ( !enc ) {
				setError( errorOut, "Failed to create acceleration structure encoder for TLAS refit" );
				return false;
			}
			enc.label = @"UnifiedSceneTlas.Refit";
			[enc refitAccelerationStructure:tlas_
								 descriptor:tlasDesc_
								destination:tlas_
							  scratchBuffer:tlasScratchBuf_
						scratchBufferOffset:0u];
			[enc endEncoding];

			const uint64_t ticket = ++nextUploadTicket_;
			if ( uploadFenceEvent_ != nil ) {
				[cmd encodeSignalEvent:uploadFenceEvent_ value:ticket];
			}
			slotReadyTicket_[slot] = ticket;
			lastSubmittedSlot_ = slot;
			activeUploadSlot_ = ( slot + 1u ) % kMaxInFlightFrames;

			refitCount_ += 1u;
			consecutiveRefits_ += 1u;
			transformsDirty_ = false;
			return true;
		}

		// Full rebuild path: wait for ring slot completion before packing active instances densely.
		waitForUploadSlot( slot );
		auto* descDst = static_cast<MTLAccelerationStructureInstanceDescriptor*>( descBuf.contents );
		auto* metaDst = static_cast<UnifiedTlasInstanceGpu*>( metaBuf.contents );
		denseInstanceIndices_.clear();
		for ( uint32_t i = 0u; i < static_cast<uint32_t>( instances_.size() ); ++i ) {
			if ( activeFlags_[i] != 0u ) {
				const uint32_t dstIdx = static_cast<uint32_t>( denseInstanceIndices_.size() );
				denseInstanceIndices_.push_back( i );
				writeInstanceDescriptorAt( descDst, metaDst, dstIdx, instances_[i], true );
			}
		}
		const uint32_t denseCount = static_cast<uint32_t>( denseInstanceIndices_.size() );
		if ( denseCount == 0u ) {
			// Clear stale descriptors and reset TLAS state cleanly so 0-instance scenes never
			// report ghost hits on subsequent hardware ray queries.
			if ( descBuf.length > 0u ) {
				std::memset( descBuf.contents, 0, descBuf.length );
			}
			lastSubmittedSlot_ = slot;
			builtInstanceCount_ = 0u;
			tlasBuilt_ = false;
			rebuildCount_ += 1u;
			consecutiveRefits_ = 0u;
			topologyDirty_ = false;
			transformsDirty_ = false;
			return true;
		}

		tlasDesc_.instancedAccelerationStructures = blasObjArray_;
		tlasDesc_.instanceCount = denseCount;
		tlasDesc_.instanceDescriptorBuffer = descBuf;
		tlasDesc_.instanceDescriptorBufferOffset = 0u;
		tlasDesc_.instanceDescriptorStride = sizeof( MTLAccelerationStructureInstanceDescriptor );
		tlasDesc_.usage = MTLAccelerationStructureUsageRefit;
		tlasDescBound_ = true;

		const MTLAccelerationStructureSizes sizes = [device_ accelerationStructureSizesWithDescriptor:tlasDesc_];
		if ( tlas_ == nil || sizes.accelerationStructureSize > tlasCapacityBytes_ ) {
			tlas_ = [device_ newAccelerationStructureWithSize:sizes.accelerationStructureSize];
			if ( !tlas_ ) {
				setError( errorOut, "Failed to allocate Metal TLAS acceleration structure" );
				return false;
			}
			tlasCapacityBytes_ = static_cast<size_t>( sizes.accelerationStructureSize );
		}
		const size_t needScratch = static_cast<size_t>(
			std::max( sizes.buildScratchBufferSize, sizes.refitScratchBufferSize ) );
		if ( tlasScratchBuf_ == nil || needScratch > tlasScratchBytes_ ) {
			tlasScratchBytes_ = std::max<size_t>( needScratch, 65536u );
			tlasScratchBuf_ =
				[device_ newBufferWithLength:tlasScratchBytes_ options:MTLResourceStorageModePrivate];
			if ( !tlasScratchBuf_ ) {
				setError( errorOut, "Failed to grow Metal TLAS scratch buffer" );
				return false;
			}
		}

		id<MTLAccelerationStructureCommandEncoder> enc = [cmd accelerationStructureCommandEncoder];
		if ( !enc ) {
			setError( errorOut, "Failed to create acceleration structure encoder for TLAS rebuild" );
			return false;
		}
		enc.label = @"UnifiedSceneTlas.Rebuild";
		[enc buildAccelerationStructure:tlas_
							 descriptor:tlasDesc_
						  scratchBuffer:tlasScratchBuf_
					scratchBufferOffset:0u];
		[enc endEncoding];

		const uint64_t ticket = ++nextUploadTicket_;
		if ( uploadFenceEvent_ != nil ) {
			[cmd encodeSignalEvent:uploadFenceEvent_ value:ticket];
		}
		slotReadyTicket_[slot] = ticket;
		lastSubmittedSlot_ = slot;
		activeUploadSlot_ = ( slot + 1u ) % kMaxInFlightFrames;

		for ( size_t i = 0u; i < instances_.size(); ++i ) {
			buildAabbs_[i] = currAabbs_[i];
		}
		builtInstanceCount_ = denseCount;
		rebuildCount_ += 1u;
		consecutiveRefits_ = 0u;
		tlasBuilt_ = true;
		topologyDirty_ = false;
		transformsDirty_ = false;
		return true;
	}

	// Synchronous build/refit + optional TLAS compaction on rebuild.
	[[nodiscard]] bool buildOrUpdateTlas( id<MTLDevice> device, id<MTLCommandQueue> queue,
										  TlasUpdateAction* outActionTaken = nullptr,
										  std::string* errorOut = nullptr ) {
		if ( !cfg_.enabled ) {
			if ( outActionTaken != nullptr ) {
				*outActionTaken = TlasUpdateAction::kNone;
			}
			return true;
		}
		if ( device_ == nil ) {
			if ( !initializeGpu( device, cfg_, errorOut ) ) {
				return false;
			}
		}
		TlasUpdateAction action = TlasUpdateAction::kNone;
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		if ( !encodeUpdateTlas( cmd, &action, errorOut ) ) {
			return false;
		}
		if ( outActionTaken != nullptr ) {
			*outActionTaken = action;
		}
		if ( action == TlasUpdateAction::kNone ) {
			return true;
		}

		const bool tryCompactTlas = ( action == TlasUpdateAction::kRebuild ) && cfg_.tlasCompactionEnabled &&
									( tlas_ != nil ) && ( builtInstanceCount_ > 0u );
		if ( tryCompactTlas ) {
			id<MTLAccelerationStructureCommandEncoder> sizeEnc = [cmd accelerationStructureCommandEncoder];
			[sizeEnc writeCompactedAccelerationStructureSize:tlas_ toBuffer:compactionSizeBuf_ offset:0u];
			[sizeEnc endEncoding];
		}

		[cmd commit];
		[cmd waitUntilCompleted];
		if ( cmd.status != MTLCommandBufferStatusCompleted ) {
			setError( errorOut, "Metal TLAS build/refit command buffer failed", cmd.error );
			return false;
		}

		if ( tryCompactTlas ) {
			uint32_t compactBytes = 0u;
			std::memcpy( &compactBytes, compactionSizeBuf_.contents, sizeof( compactBytes ) );
			const uint64_t rawBytes = static_cast<uint64_t>( tlasCapacityBytes_ );
			if ( compactBytes > 0u && static_cast<uint64_t>( compactBytes ) < rawBytes ) {
				const uint64_t saved = rawBytes - static_cast<uint64_t>( compactBytes );
				const float ratio = static_cast<float>( saved ) / static_cast<float>( rawBytes );
				if ( ratio >= cfg_.blasCompactionMinSavingsRatio ) {
					id<MTLAccelerationStructure> compactTlas =
						[device_ newAccelerationStructureWithSize:compactBytes];
					if ( compactTlas != nil ) {
						id<MTLCommandBuffer> cCmd = [queue commandBuffer];
						id<MTLAccelerationStructureCommandEncoder> cEnc =
							[cCmd accelerationStructureCommandEncoder];
						[cEnc copyAndCompactAccelerationStructure:tlas_ toAccelerationStructure:compactTlas];
						[cEnc endEncoding];
						[cCmd commit];
						[cCmd waitUntilCompleted];
						if ( cCmd.status == MTLCommandBufferStatusCompleted ) {
							tlas_ = compactTlas;
							tlasCapacityBytes_ = static_cast<size_t>( compactBytes );
							compactedBytesSaved_ += saved;
						}
					}
				}
			}
		}
		return true;
	}

	[[nodiscard]] id<MTLAccelerationStructure> tlas() const noexcept { return tlas_; }
	[[nodiscard]] NSArray<id<MTLAccelerationStructure>>* blasList() const noexcept { return blasObjArray_; }
	[[nodiscard]] id<MTLBuffer> instanceMetaBuffer() const noexcept {
		return instanceMetaBufs_[lastSubmittedSlot_];
	}

	[[nodiscard]] size_t totalAllocatedBytes() const noexcept {
		if ( !cfg_.enabled ) {
			return 0u;
		}
		size_t total = 0u;
		if ( blasObjArray_ != nil ) {
			for ( id<MTLAccelerationStructure> blas in blasObjArray_ ) {
				total += static_cast<size_t>( blas.allocatedSize );
			}
		}
		if ( tlas_ != nil ) {
			total += static_cast<size_t>( tlas_.allocatedSize );
		}
		for ( uint32_t s = 0u; s < kMaxInFlightFrames; ++s ) {
			if ( instanceDescBufs_[s] != nil ) {
				total += static_cast<size_t>( instanceDescBufs_[s].allocatedSize );
			}
			if ( instanceMetaBufs_[s] != nil ) {
				total += static_cast<size_t>( instanceMetaBufs_[s].allocatedSize );
			}
		}
		if ( tlasScratchBuf_ != nil ) {
			total += static_cast<size_t>( tlasScratchBuf_.allocatedSize );
		}
		if ( compactionSizeBuf_ != nil ) {
			total += static_cast<size_t>( compactionSizeBuf_.allocatedSize );
		}
		return total;
	}
#else
	[[nodiscard]] size_t totalAllocatedBytes() const noexcept { return 0u; }
#endif

private:
#if defined( __OBJC__ )
	static void writeInstanceDescriptorAt( MTLAccelerationStructureInstanceDescriptor* descDst,
										   UnifiedTlasInstanceGpu* metaDst, uint32_t dstIdx,
										   const UnifiedTlasInstanceGpu& inst, bool active ) noexcept {
		MTLAccelerationStructureInstanceDescriptor d{};
		d.transformationMatrix = MTLPackedFloat4x3(
			MTLPackedFloat3Make( inst.transformCol0[0], inst.transformCol0[1], inst.transformCol0[2] ),
			MTLPackedFloat3Make( inst.transformCol1[0], inst.transformCol1[1], inst.transformCol1[2] ),
			MTLPackedFloat3Make( inst.transformCol2[0], inst.transformCol2[1], inst.transformCol2[2] ),
			MTLPackedFloat3Make( inst.transformCol3[0], inst.transformCol3[1], inst.transformCol3[2] ) );
		MTLAccelerationStructureInstanceOptions opts = MTLAccelerationStructureInstanceOptionNone;
		if ( ( inst.flags & kTlasInstanceFlagOpaque ) != 0u ) {
			opts |= MTLAccelerationStructureInstanceOptionOpaque;
		}
		if ( ( inst.flags & kTlasInstanceFlagDisableCulling ) != 0u ) {
			opts |= MTLAccelerationStructureInstanceOptionDisableTriangleCulling;
		}
		d.options = opts;
		d.mask = active ? ( inst.instanceMask & 0xFFu ) : 0u;
		d.intersectionFunctionTableOffset = 0u;
		d.accelerationStructureIndex = inst.blasHandle;
		descDst[dstIdx] = d;
		metaDst[dstIdx] = inst;
	}

	void waitForUploadSlot( uint32_t slot, uint64_t timeoutMs = 5000ull ) const noexcept {
		if ( uploadFenceEvent_ == nil || slot >= kMaxInFlightFrames ) {
			return;
		}
		const uint64_t ticket = slotReadyTicket_[slot];
		if ( ticket == 0ull || uploadFenceEvent_.signaledValue >= ticket ) {
			return;
		}
		if ( @available( macOS 12.0, * ) ) {
			(void)[uploadFenceEvent_ waitUntilSignaledValue:ticket timeoutMS:timeoutMs];
			return;
		}
		const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds( timeoutMs );
		while ( uploadFenceEvent_.signaledValue < ticket ) {
			if ( std::chrono::steady_clock::now() >= deadline ) {
				break;
			}
			std::this_thread::yield();
		}
	}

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
#endif

	MetalFxUpscalingOpticalFlowAndUnifiedTlasConfig cfg_{};
	std::vector<BlasEntryMetadata> blasEntries_{};
	std::vector<UnifiedTlasInstanceGpu> instances_{};
	std::vector<TlasAabb> buildAabbs_{};
	std::vector<TlasAabb> currAabbs_{};
	std::vector<uint8_t> activeFlags_{};
	std::vector<uint32_t> denseInstanceIndices_{};

	uint32_t refitCount_ = 0u;
	uint32_t rebuildCount_ = 0u;
	uint32_t consecutiveRefits_ = 0u;
	uint32_t builtInstanceCount_ = 0u;
	uint64_t compactedBytesSaved_ = 0u;
	bool tlasBuilt_ = false;
	bool topologyDirty_ = false;
	bool transformsDirty_ = false;

#if defined( __OBJC__ )
	id<MTLDevice> device_ = nil;
	NSMutableArray<id<MTLAccelerationStructure>>* blasObjArray_ = nil;
	id<MTLAccelerationStructure> tlas_ = nil;
	MTLInstanceAccelerationStructureDescriptor* tlasDesc_ = nil;
	std::array<id<MTLBuffer>, kMaxInFlightFrames> instanceDescBufs_{ nil, nil, nil };
	std::array<id<MTLBuffer>, kMaxInFlightFrames> instanceMetaBufs_{ nil, nil, nil };
	id<MTLSharedEvent> uploadFenceEvent_ = nil;
	std::array<uint64_t, kMaxInFlightFrames> slotReadyTicket_{ 0ull, 0ull, 0ull };
	uint64_t nextUploadTicket_ = 0ull;
	uint32_t activeUploadSlot_ = 0u;
	uint32_t lastSubmittedSlot_ = 0u;
	id<MTLBuffer> tlasScratchBuf_ = nil;
	id<MTLBuffer> compactionSizeBuf_ = nil;
	size_t tlasCapacityBytes_ = 0u;
	size_t tlasScratchBytes_ = 0u;
	bool tlasDescBound_ = false;
#endif
};

#if defined( __OBJC__ )
// Declared outside MetalFxAndFrameGenPipeline so C++20 default member initializers work
// cleanly inside default function arguments under strict Clang -std=c++20 -Wall -Wextra -Werror.
struct MetalFxTextureFormats {
	MTLPixelFormat colorFormat = MTLPixelFormatRGBA16Float;
	MTLPixelFormat depthFormat = MTLPixelFormatDepth32Float;
	MTLPixelFormat motionFormat = MTLPixelFormatRG16Float;
	MTLPixelFormat reactiveFormat = MTLPixelFormatR8Unorm;
	MTLPixelFormat outputFormat = MTLPixelFormatRGBA16Float;
};
#endif

// ============================================================================
// 5. MetalFxAndFrameGenPipeline:
//    Native Apple MTLFXTemporalScaler & MTLFXSpatialScaler Orchestrator +
//    Dynamic DRS Reconfiguration + Optical-Flow 120 Hz Extrapolation +
//    Unified Hardware RT Multi-Mask Batch Dispatch
// ============================================================================
class MetalFxAndFrameGenPipeline {
public:
	MetalFxAndFrameGenPipeline() = default;

	// Pure C++20 initialization (validates config & upscale bounds without requiring Metal/ObjC++).
	[[nodiscard]] bool initialize( const MetalFxUpscalingOpticalFlowAndUnifiedTlasConfig& cfg,
								   uint32_t inputWidth, uint32_t inputHeight, uint32_t outputWidth,
								   uint32_t outputHeight, std::string* errorOut = nullptr ) {
		cfg_ = cfg;
		inputW_ = inputWidth;
		inputH_ = inputHeight;
		maxInputW_ = inputWidth;
		maxInputH_ = inputHeight;
		outputW_ = outputWidth;
		outputH_ = outputHeight;
		activeBackend_ = cfg_.preferredUpscalerBackend;
		lastUsedBackend_ = activeBackend_;

		if ( !cfg_.enabled ) {
			return true;
		}
		if ( !cfg_.isUpscaleRatioAllowed( inputWidth, inputHeight, outputWidth, outputHeight ) ) {
			if ( errorOut != nullptr ) {
				*errorOut = "Requested upscale dimensions violate configured min/max upscale ratio bounds";
			}
			return false;
		}
		return true;
	}

	[[nodiscard]] const MetalFxUpscalingOpticalFlowAndUnifiedTlasConfig& config() const noexcept { return cfg_; }
	[[nodiscard]] UpscalerBackendKind activeBackend() const noexcept { return activeBackend_; }
	[[nodiscard]] UpscalerBackendKind lastUsedBackend() const noexcept { return lastUsedBackend_; }
	[[nodiscard]] uint32_t inputWidth() const noexcept { return inputW_; }
	[[nodiscard]] uint32_t inputHeight() const noexcept { return inputH_; }
	[[nodiscard]] uint32_t maxInputWidth() const noexcept { return maxInputW_; }
	[[nodiscard]] uint32_t maxInputHeight() const noexcept { return maxInputH_; }
	[[nodiscard]] uint32_t outputWidth() const noexcept { return outputW_; }
	[[nodiscard]] uint32_t outputHeight() const noexcept { return outputH_; }
	[[nodiscard]] float currentMipLodBias() const noexcept { return cfg_.computeMipLodBias( inputW_, outputW_ ); }
	[[nodiscard]] Float2 jitterPxForFrame( uint32_t frameIndex ) const noexcept {
		return cfg_.jitterPxForFrame( frameIndex );
	}

#if defined( __OBJC__ )
	using TextureFormats = MetalFxTextureFormats;

	struct UpscaleEncodeParams {
		id<MTLTexture> colorTexture = nil;
		id<MTLTexture> depthTexture = nil;
		id<MTLTexture> motionTexture = nil;
		id<MTLTexture> reactiveMaskTexture = nil;
		id<MTLTexture> exposureTexture = nil;
		id<MTLTexture> outputTexture = nil; // Must use MTLStorageModePrivate for native MetalFX!
		id<MTLFence> fence = nil;           // Optional native MetalFX untracked-resource fence
		Float2 jitterPx = simd_make_float2( 0.0f, 0.0f );
		Float2 motionVectorScale = simd_make_float2( 1.0f, 1.0f );
		float preExposure = 1.0f;
		bool resetHistory = false;
		UpscalerBackendKind backendOverride = kUpscalerMetalFxTemporal;
		bool useBackendOverride = false;
	};

	struct FrameGenEncodeParams {
		id<MTLTexture> prevColor = nil;
		id<MTLTexture> currColor = nil;
		id<MTLTexture> prevDepth = nil;
		id<MTLTexture> currDepth = nil;
		id<MTLTexture> motionPriorTex = nil;
		id<MTLTexture> prevNormalTex = nil;
		id<MTLTexture> currNormalTex = nil;
		id<MTLTexture> outFlowTex = nil;
		id<MTLTexture> outSyntheticColor = nil;
		id<MTLTexture> outDisocclusionMask = nil;
		OpticalFlowUniforms uniforms{};
	};

	[[nodiscard]] bool initializeGpu( id<MTLDevice> device, id<MTLLibrary> library, uint32_t inputWidth,
									  uint32_t inputHeight, uint32_t outputWidth, uint32_t outputHeight,
									  const MetalFxUpscalingOpticalFlowAndUnifiedTlasConfig& cfg,
									  TextureFormats formats = TextureFormats{},
									  std::string* errorOut = nullptr ) {
		resetGpuResources();
		if ( !initialize( cfg, inputWidth, inputHeight, outputWidth, outputHeight, errorOut ) ) {
			return false;
		}
		if ( !cfg_.enabled ) {
			return true;
		}
		if ( device == nil || library == nil ) {
			setError( errorOut, "MetalFxAndFrameGenPipeline requires valid MTLDevice and MTLLibrary" );
			return false;
		}

		device_ = device;
		library_ = library;
		formats_ = formats;

		if ( !buildComputePso( @"opticalFlowResetStats", psoResetFlowStats_, errorOut ) ) {
			return false;
		}
		if ( !buildComputePso( @"opticalFlowDownsample2x", psoDownsample2x_, errorOut ) ) {
			return false;
		}
		if ( !buildComputePso( @"opticalFlowCensusEstimate", psoOpticalFlow_, errorOut ) ) {
			return false;
		}
		if ( !buildComputePso( @"frameGenExtrapolateAndInpaint", psoFrameGen_, errorOut ) ) {
			return false;
		}
		if ( !buildComputePso( @"orraTemporalUpscaleFallback", psoTemporalFallback_, errorOut ) ) {
			return false;
		}
		if ( [device_ supportsRaytracing] ) {
			if ( !buildComputePso( @"unifiedTlasQueryBatch", psoTlasQueryBatch_, errorOut ) ) {
				return false;
			}
		}

		// Pre-allocate compact persistent buffers & 1x1 sentinel textures.
		// flowStatsBuf_ uses the 32-byte OpticalFlowStatsGpuExtended layout (64-bit Q6 flow sum).
		flowStatsBuf_ = [device_ newBufferWithLength:sizeof( OpticalFlowStatsGpuExtended )
											 options:MTLResourceStorageModeShared];
		if ( flowStatsBuf_ != nil ) {
			std::memset( flowStatsBuf_.contents, 0, sizeof( OpticalFlowStatsGpuExtended ) );
		}

		const size_t queryBytes =
			sizeof( UnifiedRayQueryGpu ) * static_cast<size_t>( cfg_.maxRayQueriesPerBatch );
		const size_t hitBytes =
			sizeof( UnifiedRayHitGpu ) * static_cast<size_t>( cfg_.maxRayQueriesPerBatch );
		if ( queryBytes > device_.maxBufferLength || hitBytes > device_.maxBufferLength ) {
			setError( errorOut, "Configured max_ray_queries_per_batch exceeds device maxBufferLength" );
			return false;
		}
		// Ring-buffer ray queries across 4 aligned batch slots so multiple ray batches encoded
		// onto the same command buffer before commit never overwrite earlier queries at offset 0!
		constexpr uint32_t kDesiredRingSlots = 4u;
		uint32_t ringSlots = kDesiredRingSlots;
		while ( ringSlots > 1u &&
				( static_cast<size_t>( ringSlots ) * queryBytes > device_.maxBufferLength ) ) {
			ringSlots -= 1u;
		}
		rayQueryRingCapacityElems_ = cfg_.maxRayQueriesPerBatch * ringSlots;
		rayQueryRingOffsetElems_ = 0u;
		rayQueryBuf_ =
			[device_ newBufferWithLength:static_cast<size_t>( rayQueryRingCapacityElems_ ) *
										 sizeof( UnifiedRayQueryGpu )
								 options:MTLResourceStorageModeShared];
		rayHitBuf_ = [device_ newBufferWithLength:hitBytes options:MTLResourceStorageModeShared];

		// 1x1 R16Float exposure = 1.0h (0x3C00) for explicit exposure binding when auto-exposure is off.
		{
			MTLTextureDescriptor* expDesc =
				[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatR16Float
																   width:1u
																  height:1u
															   mipmapped:NO];
			expDesc.storageMode = MTLStorageModeShared;
			expDesc.usage = MTLTextureUsageShaderRead;
			defaultExposureTex_ = [device_ newTextureWithDescriptor:expDesc];
			if ( defaultExposureTex_ != nil ) {
				const uint16_t oneHalf = 0x3C00u;
				[defaultExposureTex_ replaceRegion:MTLRegionMake2D( 0u, 0u, 1u, 1u )
									   mipmapLevel:0u
										 withBytes:&oneHalf
									   bytesPerRow:sizeof( oneHalf )];
			}
		}

		// 1x1 RGBA16Float zero sentinel for optional normal / motion-prior textures.
		{
			MTLTextureDescriptor* zDesc =
				[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA16Float
																   width:1u
																  height:1u
															   mipmapped:NO];
			zDesc.storageMode = MTLStorageModeShared;
			zDesc.usage = MTLTextureUsageShaderRead;
			fallbackZeroRgbaTex_ = [device_ newTextureWithDescriptor:zDesc];
			if ( fallbackZeroRgbaTex_ != nil ) {
				const uint16_t zeros[4] = { 0u, 0u, 0u, 0u };
				[fallbackZeroRgbaTex_ replaceRegion:MTLRegionMake2D( 0u, 0u, 1u, 1u )
										mipmapLevel:0u
										  withBytes:zeros
										bytesPerRow:sizeof( zeros )];
			}
		}

		// 1x1 R32Float zero sentinel for optional fallback depth binding when depthTexture is nil.
		{
			MTLTextureDescriptor* dDesc =
				[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatR32Float
																   width:1u
																  height:1u
															   mipmapped:NO];
			dDesc.storageMode = MTLStorageModeShared;
			dDesc.usage = MTLTextureUsageShaderRead;
			fallbackZeroDepthTex_ = [device_ newTextureWithDescriptor:dDesc];
			if ( fallbackZeroDepthTex_ != nil ) {
				const float zeroDepth = 0.0f;
				[fallbackZeroDepthTex_ replaceRegion:MTLRegionMake2D( 0u, 0u, 1u, 1u )
										 mipmapLevel:0u
										   withBytes:&zeroDepth
										 bytesPerRow:sizeof( zeroDepth )];
			}
		}

		// Fallback temporal color & depth history textures for compute fallback upscaler.
		{
			MTLTextureDescriptor* hDesc =
				[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:formats_.outputFormat
																   width:outputW_
																  height:outputH_
															   mipmapped:NO];
			hDesc.storageMode = MTLStorageModePrivate;
			hDesc.usage = MTLTextureUsageShaderRead | MTLTextureUsageShaderWrite;
			fallbackHistoryTex_[0] = [device_ newTextureWithDescriptor:hDesc];
			fallbackHistoryTex_[1] = [device_ newTextureWithDescriptor:hDesc];

			MTLTextureDescriptor* dhDesc =
				[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatR32Float
																   width:outputW_
																  height:outputH_
															   mipmapped:NO];
			dhDesc.storageMode = MTLStorageModePrivate;
			dhDesc.usage = MTLTextureUsageShaderRead | MTLTextureUsageShaderWrite;
			fallbackDepthHistoryTex_[0] = [device_ newTextureWithDescriptor:dhDesc];
			fallbackDepthHistoryTex_[1] = [device_ newTextureWithDescriptor:dhDesc];
		}

		if ( !flowStatsBuf_ || !rayQueryBuf_ || !rayHitBuf_ || !defaultExposureTex_ || !fallbackZeroRgbaTex_ ||
			 !fallbackZeroDepthTex_ || !fallbackHistoryTex_[0] || !fallbackHistoryTex_[1] ||
			 !fallbackDepthHistoryTex_[0] || !fallbackDepthHistoryTex_[1] ) {
			setError( errorOut, "Failed to allocate MetalFxAndFrameGenPipeline GPU resources" );
			return false;
		}

		// Create native Apple MetalFX Temporal & Spatial scalers when supported.
		if ( !createMetalFxScalers( errorOut ) ) {
			return false;
		}

		// Allocate zeroed reactive fallback texture sized to maxInputW_ x maxInputH_.
		if ( !recreateFallbackReactiveTexture( errorOut ) ) {
			return false;
		}

		// Allocate internal optical-flow & disocclusion scratch targets (only if frame-gen enabled).
		if ( cfg_.enableFrameGeneration ) {
			if ( !recreateFrameGenScratchTextures( inputW_, inputH_, errorOut ) ) {
				return false;
			}
		}

		// Resolve active upscaler backend honoring explicit user preference first, then fallback flags.
		if ( cfg_.preferredUpscalerBackend == kUpscalerOrraTemporalFallback ) {
			if ( !cfg_.allowComputeFallback ) {
				setError( errorOut,
						  "Preferred compute fallback backend requested while allow_compute_fallback is false" );
				return false;
			}
			activeBackend_ = kUpscalerOrraTemporalFallback;
		} else if ( cfg_.preferredUpscalerBackend == kUpscalerMetalFxTemporal && temporalScalerObj_ != nil ) {
			activeBackend_ = kUpscalerMetalFxTemporal;
		} else if ( cfg_.preferredUpscalerBackend == kUpscalerMetalFxSpatial && spatialScalerObj_ != nil ) {
			activeBackend_ = kUpscalerMetalFxSpatial;
		} else if ( cfg_.allowSpatialFallback && spatialScalerObj_ != nil ) {
			activeBackend_ = kUpscalerMetalFxSpatial;
		} else if ( cfg_.allowComputeFallback ) {
			activeBackend_ = kUpscalerOrraTemporalFallback;
		} else {
			setError( errorOut, "Preferred MetalFX backend unavailable and all fallbacks disabled" );
			return false;
		}
		lastUsedBackend_ = activeBackend_;
		return true;
	}

	// Dynamic Resolution Scaling (DRS) input-size reconfiguration:
	//   - Enforces upscale ratio bounds AND MTLFXTemporalScaler invariant aspect-ratio contract.
	//   - Zero-allocation fast update when new size fits inside existing backing dimensions and DRS is active.
	//   - Seamless scaler rebuild if new size grows beyond original backing dimensions.
	[[nodiscard]] bool reconfigureInputSize( uint32_t newInputW, uint32_t newInputH,
											 std::string* errorOut = nullptr ) {
		if ( !cfg_.enabled ) {
			inputW_ = newInputW;
			inputH_ = newInputH;
			return true;
		}
		if ( !cfg_.isUpscaleRatioAllowed( newInputW, newInputH, outputW_, outputH_ ) ) {
			setError( errorOut, "Dynamic input size violates configured min/max upscale ratio bounds" );
			return false;
		}
		if ( !MetalFxUpscalingOpticalFlowAndUnifiedTlasConfig::isAspectRatioCompatible( newInputW, newInputH, outputW_,
																						outputH_ ) ) {
			setError( errorOut,
					  "Dynamic input size violates MTLFXTemporalScaler invariant aspect ratio requirement" );
			return false;
		}
		inputW_ = newInputW;
		inputH_ = newInputH;

		const bool fitsBacking = ( newInputW <= maxInputW_ ) && ( newInputH <= maxInputH_ );
		if ( fitsBacking && drsNativeSupported_ ) {
			// Zero-allocation DRS update directly via inputContentWidth / inputContentHeight!
			return true;
		}

		maxInputW_ = std::max( maxInputW_, newInputW );
		maxInputH_ = std::max( maxInputH_, newInputH );
		if ( !createMetalFxScalers( errorOut ) ) {
			return false;
		}
		if ( !recreateFallbackReactiveTexture( errorOut ) ) {
			return false;
		}
		return true;
	}

	// Encodes native MetalFX Temporal, native MetalFX Spatial, or Metal 3.1 compute fallback upscale.
	[[nodiscard]] bool encodeUpscale( id<MTLCommandBuffer> cmd, const UpscaleEncodeParams& params,
									  std::string* errorOut = nullptr ) {
		if ( !cfg_.enabled ) {
			return true;
		}
		if ( cmd == nil || params.colorTexture == nil || params.outputTexture == nil ) {
			setError( errorOut, "encodeUpscale requires valid command buffer, colorTexture, and outputTexture" );
			return false;
		}

		const UpscalerBackendKind requested =
			params.useBackendOverride ? params.backendOverride : activeBackend_;

#if ORRA_FRONTIER_HAS_METALFX
		if ( @available( macOS 13.0, * ) ) {
			if ( requested == kUpscalerMetalFxTemporal ) {
				if ( temporalScalerObj_ != nil ) {
					if ( params.depthTexture == nil || params.motionTexture == nil ) {
						setError( errorOut, "MetalFX Temporal Scaler requires depthTexture and motionTexture" );
						return false;
					}
					id<MTLFXTemporalScaler> scaler = temporalScalerObj_;
					scaler.colorTexture = params.colorTexture;
					scaler.depthTexture = params.depthTexture;
					scaler.motionTexture = params.motionTexture;
					scaler.outputTexture = params.outputTexture;
					scaler.inputContentWidth = inputW_;
					scaler.inputContentHeight = inputH_;
					scaler.jitterOffsetX = params.jitterPx.x;
					scaler.jitterOffsetY = params.jitterPx.y;
					scaler.motionVectorScaleX = params.motionVectorScale.x;
					scaler.motionVectorScaleY = params.motionVectorScale.y;
					scaler.depthReversed = cfg_.depthReversed ? YES : NO;
					scaler.reset = params.resetHistory ? YES : NO;
					scaler.preExposure = ( params.preExposure > 0.0f ) ? params.preExposure : 1.0f;
					if ( !cfg_.enableAutoExposure ) {
						scaler.exposureTexture =
							( params.exposureTexture != nil ) ? params.exposureTexture : defaultExposureTex_;
					}
					if ( @available( macOS 14.4, * ) ) {
						if ( reactiveMaskEnabledOnScaler_ ) {
							scaler.reactiveMaskTexture = ( params.reactiveMaskTexture != nil )
															 ? params.reactiveMaskTexture
															 : fallbackReactiveTex_;
						}
					}
					scaler.fence = params.fence;
					[scaler encodeToCommandBuffer:cmd];
					lastUsedBackend_ = kUpscalerMetalFxTemporal;
					return true;
				}
				if ( params.useBackendOverride ) {
					setError( errorOut,
							  "Explicitly requested MetalFX Temporal backend is unavailable on this device" );
					return false;
				}
				if ( cfg_.allowSpatialFallback && spatialScalerObj_ != nil ) {
					id<MTLFXSpatialScaler> scaler = spatialScalerObj_;
					scaler.colorTexture = params.colorTexture;
					scaler.outputTexture = params.outputTexture;
					scaler.inputContentWidth = inputW_;
					scaler.inputContentHeight = inputH_;
					scaler.fence = params.fence;
					[scaler encodeToCommandBuffer:cmd];
					lastUsedBackend_ = kUpscalerMetalFxSpatial;
					return true;
				}
				if ( !cfg_.allowComputeFallback ) {
					setError( errorOut,
							  "MetalFX Temporal backend unavailable and compute fallback is disabled" );
					return false;
				}
			} else if ( requested == kUpscalerMetalFxSpatial ) {
				if ( spatialScalerObj_ != nil ) {
					id<MTLFXSpatialScaler> scaler = spatialScalerObj_;
					scaler.colorTexture = params.colorTexture;
					scaler.outputTexture = params.outputTexture;
					scaler.inputContentWidth = inputW_;
					scaler.inputContentHeight = inputH_;
					scaler.fence = params.fence;
					[scaler encodeToCommandBuffer:cmd];
					lastUsedBackend_ = kUpscalerMetalFxSpatial;
					return true;
				}
				if ( params.useBackendOverride ) {
					setError( errorOut,
							  "Explicitly requested MetalFX Spatial backend is unavailable on this device" );
					return false;
				}
				if ( !cfg_.allowComputeFallback ) {
					setError( errorOut,
							  "MetalFX Spatial backend unavailable and compute fallback is disabled" );
					return false;
				}
			} else if ( requested != kUpscalerOrraTemporalFallback ) {
				setError( errorOut, "Unsupported upscaler backend requested" );
				return false;
			}
		} else
#endif
		{
			if ( requested != kUpscalerOrraTemporalFallback ) {
				if ( params.useBackendOverride ) {
					setError( errorOut,
							  "Explicitly requested MetalFX backend is unavailable on this platform" );
					return false;
				}
				if ( !cfg_.allowComputeFallback ) {
					setError( errorOut, "MetalFX backend unavailable and compute fallback is disabled" );
					return false;
				}
			}
		}

		// Honor allow_compute_fallback == false strictly before entering compute fallback!
		if ( !cfg_.allowComputeFallback ) {
			setError( errorOut, "Compute temporal fallback upscaler is disabled by configuration" );
			return false;
		}

		// Metal 3.1 compute temporal fallback (Catmull-Rom + YCoCg variance clamp + depth disocclusion +
		// reactive mask + contrast-adaptive sharpening).
		if ( psoTemporalFallback_ == nil ) {
			setError( errorOut, "Fallback temporal upscale compute pipeline is unavailable" );
			return false;
		}
		const uint32_t currHist = fallbackHistoryIdx_ & 1u;
		const uint32_t prevHist = currHist ^ 1u;
		const bool hasCurrDepth = ( params.depthTexture != nil );
		const bool resetHist = ( params.resetHistory || params.motionTexture == nil );
		const bool hasPrevDepth = hasCurrDepth && !resetHist && fallbackHasPrevDepth_;

		TemporalFallbackUniforms u{};
		u.inputWidth = inputW_;
		u.inputHeight = inputH_;
		u.outputWidth = outputW_;
		u.outputHeight = outputH_;
		u.jitterPx = params.jitterPx;
		u.motionScale = params.motionVectorScale;
		u.depthDisocclusionThresh = cfg_.disocclusionDepthThreshold;
		u.historyBlendMax = 0.85f;
		u.exposure = ( params.preExposure > 0.0f ) ? params.preExposure : 1.0f;
		u.sharpness = 0.25f;
		u.resetHistory = resetHist ? 1u : 0u;
		u.depthReversed = cfg_.depthReversed ? 1u : 0u;
		u.flags = ( hasCurrDepth ? kTemporalFallbackFlagHasDepth : kTemporalFallbackFlagNone ) |
				  ( hasPrevDepth ? kTemporalFallbackFlagHasPrevDepth : kTemporalFallbackFlagNone );
		u.prevExposure = ( u.resetHistory != 0u ) ? u.exposure : lastFallbackExposure_;
		lastFallbackExposure_ = u.exposure;

		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		if ( !enc ) {
			setError( errorOut, "Failed to create compute command encoder for fallback upscaler" );
			return false;
		}
		enc.label = @"MetalFxPipeline.OrraTemporalFallback";
		[enc setComputePipelineState:psoTemporalFallback_];
		[enc setBytes:&u length:sizeof( u ) atIndex:0];
		[enc setTexture:params.colorTexture atIndex:0];
		[enc setTexture:( params.motionTexture != nil ? params.motionTexture : fallbackZeroRgbaTex_ ) atIndex:1];
		[enc setTexture:( params.reactiveMaskTexture != nil ? params.reactiveMaskTexture : fallbackReactiveTex_ )
				atIndex:2];
		[enc setTexture:fallbackHistoryTex_[prevHist] atIndex:3];
		[enc setTexture:params.outputTexture atIndex:4];
		[enc setTexture:( hasCurrDepth ? params.depthTexture : fallbackZeroDepthTex_ ) atIndex:5];
		[enc setTexture:fallbackDepthHistoryTex_[prevHist] atIndex:6];
		[enc setTexture:fallbackDepthHistoryTex_[currHist] atIndex:7];
		[enc dispatchThreadgroups:MTLSizeMake( ( outputW_ + 7u ) / 8u, ( outputH_ + 7u ) / 8u, 1u )
			threadsPerThreadgroup:MTLSizeMake( 8u, 8u, 1u )];
		[enc endEncoding];

		// Copy output into history slot so subsequent frames can accumulate temporally.
		id<MTLBlitCommandEncoder> blit = [cmd blitCommandEncoder];
		[blit copyFromTexture:params.outputTexture
				  sourceSlice:0u
				  sourceLevel:0u
				 sourceOrigin:MTLOriginMake( 0u, 0u, 0u )
				   sourceSize:MTLSizeMake( outputW_, outputH_, 1u )
					toTexture:fallbackHistoryTex_[currHist]
			 destinationSlice:0u
			 destinationLevel:0u
			destinationOrigin:MTLOriginMake( 0u, 0u, 0u )];
		[blit endEncoding];

		fallbackHasPrevDepth_ = hasCurrDepth;
		fallbackHistoryIdx_ = prevHist;
		lastUsedBackend_ = kUpscalerOrraTemporalFallback;
		return true;
	}

	// Encodes Optical-Flow Census+LK estimation + 120 Hz Synthetic Frame Extrapolation & Inpainting.
	[[nodiscard]] bool encodeOpticalFlowAndFrameGen( id<MTLCommandBuffer> cmd,
													 const FrameGenEncodeParams& params,
													 std::string* errorOut = nullptr ) {
		if ( !cfg_.enabled || !cfg_.enableFrameGeneration ) {
			return true;
		}
		if ( cmd == nil || params.prevColor == nil || params.currColor == nil || params.prevDepth == nil ||
			 params.currDepth == nil || params.outSyntheticColor == nil ) {
			setError( errorOut, "encodeOpticalFlowAndFrameGen missing required input/output textures" );
			return false;
		}
		const uint32_t w = params.uniforms.width;
		const uint32_t h = params.uniforms.height;
		if ( w == 0u || h == 0u ) {
			setError( errorOut, "OpticalFlowUniforms width/height must be non-zero" );
			return false;
		}

		const uint32_t requestedLevels =
			( params.uniforms.pyramidLevelCount > 0u ) ? params.uniforms.pyramidLevelCount : cfg_.opticalFlowPyramidLevels;
		const uint32_t effectiveLevels =
			MetalFxUpscalingOpticalFlowAndUnifiedTlasConfig::computeOpticalFlowPyramidLevelCount( w, h,
																								  requestedLevels );

		id<MTLTexture> flowTex = params.outFlowTex;
		id<MTLTexture> disoccTex = params.outDisocclusionMask;
		const bool needScratch =
			( flowTex == nil ) || ( disoccTex == nil ) || ( effectiveLevels > 1u );
		if ( needScratch ) {
			if ( internalFlowTex_ == nil || frameGenScratchW_ != w || frameGenScratchH_ != h ) {
				if ( !recreateFrameGenScratchTextures( w, h, errorOut ) ) {
					return false;
				}
			}
			if ( flowTex == nil ) {
				flowTex = internalFlowTex_;
			}
			if ( disoccTex == nil ) {
				disoccTex = internalDisoccTex_;
			}
		}

		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		if ( !enc ) {
			setError( errorOut, "Failed to create compute encoder for optical flow + frame gen" );
			return false;
		}
		enc.label = @"MetalFxPipeline.OpticalFlowAndFrameGen";

		// Stage 0: Reset atomic stats counters (padded to 32-lane SIMD width).
		[enc setComputePipelineState:psoResetFlowStats_];
		[enc setBuffer:flowStatsBuf_ offset:0u atIndex:0];
		[enc dispatchThreadgroups:MTLSizeMake( 1u, 1u, 1u ) threadsPerThreadgroup:MTLSizeMake( 32u, 1u, 1u )];
		[enc memoryBarrierWithScope:MTLBarrierScopeBuffers];

		// Stage 1a: Build coarse-to-fine image pyramids when optical_flow_pyramid_levels > 1.
		std::array<uint32_t, 4> lvlW{};
		std::array<uint32_t, 4> lvlH{};
		lvlW[0] = w;
		lvlH[0] = h;
		if ( effectiveLevels > 1u ) {
			[enc setComputePipelineState:psoDownsample2x_];
			for ( uint32_t l = 1u; l < effectiveLevels; ++l ) {
				lvlW[l] = lvlW[l - 1u] / 2u;
				lvlH[l] = lvlH[l - 1u] / 2u;
				id<MTLTexture> prevSrc = ( l == 1u ) ? params.prevColor : pyrPrevColor_[l - 1u];
				id<MTLTexture> currSrc = ( l == 1u ) ? params.currColor : pyrCurrColor_[l - 1u];
				const MTLSize tg = MTLSizeMake( 8u, 8u, 1u );
				const MTLSize grid = MTLSizeMake( ( lvlW[l] + 7u ) / 8u, ( lvlH[l] + 7u ) / 8u, 1u );

				[enc setTexture:prevSrc atIndex:0];
				[enc setTexture:pyrPrevColor_[l] atIndex:1];
				[enc dispatchThreadgroups:grid threadsPerThreadgroup:tg];

				[enc setTexture:currSrc atIndex:0];
				[enc setTexture:pyrCurrColor_[l] atIndex:1];
				[enc dispatchThreadgroups:grid threadsPerThreadgroup:tg];

				[enc memoryBarrierWithScope:MTLBarrierScopeTextures];
			}
		}

		// Stage 1b: Coarse-to-Fine Census + Bilinear Lucas-Kanade Optical Flow.
		[enc setComputePipelineState:psoOpticalFlow_];
		for ( int32_t lvl = static_cast<int32_t>( effectiveLevels ) - 1; lvl >= 0; --lvl ) {
			const uint32_t ul = static_cast<uint32_t>( lvl );
			OpticalFlowUniforms uLvl = params.uniforms;
			uLvl.width = lvlW[ul];
			uLvl.height = lvlH[ul];
			uLvl.pyramidLevel = ul;
			uLvl.pyramidLevelCount = effectiveLevels;
			uLvl.maxMotionPx = std::max( params.uniforms.maxMotionPx / static_cast<float>( 1u << ul ), 0.5f );

			id<MTLTexture> srcPrev = ( ul == 0u ) ? params.prevColor : pyrPrevColor_[ul];
			id<MTLTexture> srcCurr = ( ul == 0u ) ? params.currColor : pyrCurrColor_[ul];
			id<MTLTexture> dstFlow = ( ul == 0u ) ? flowTex : pyrFlow_[ul];
			id<MTLTexture> priorTex = fallbackZeroRgbaTex_;

			const bool isCoarsest = ( ul + 1u == effectiveLevels );
			const bool hasExtPrior =
				( ul == 0u ) && ( ( params.uniforms.flags & kOpticalFlowFlagUseMotionPrior ) != 0u ) &&
				( params.motionPriorTex != nil );
			if ( isCoarsest ) {
				if ( hasExtPrior ) {
					uLvl.flags &= ~kOpticalFlowFlagUseCoarseFlowPrior;
					priorTex = params.motionPriorTex;
				} else {
					uLvl.flags &= ~( kOpticalFlowFlagUseMotionPrior | kOpticalFlowFlagUseCoarseFlowPrior );
				}
			} else if ( hasExtPrior ) {
				uLvl.flags &= ~kOpticalFlowFlagUseCoarseFlowPrior;
				priorTex = params.motionPriorTex;
			} else {
				uLvl.flags = ( uLvl.flags & ~kOpticalFlowFlagUseMotionPrior ) | kOpticalFlowFlagUseCoarseFlowPrior;
				priorTex = pyrFlow_[ul + 1u];
			}

			[enc setBytes:&uLvl length:sizeof( uLvl ) atIndex:0];
			[enc setBuffer:flowStatsBuf_ offset:0u atIndex:1];
			[enc setTexture:srcPrev atIndex:0];
			[enc setTexture:srcCurr atIndex:1];
			[enc setTexture:priorTex atIndex:2];
			[enc setTexture:dstFlow atIndex:3];
			[enc dispatchThreadgroups:MTLSizeMake( ( lvlW[ul] + 15u ) / 16u, ( lvlH[ul] + 15u ) / 16u, 1u )
				threadsPerThreadgroup:MTLSizeMake( 16u, 16u, 1u )];
			[enc memoryBarrierWithScope:MTLBarrierScopeBuffers | MTLBarrierScopeTextures];
		}

		// Stage 2: 120 Hz Synthetic Frame Extrapolation + 3-Factor Disocclusion Masking & Inpainting.
		OpticalFlowUniforms uFg = params.uniforms;
		uFg.pyramidLevel = 0u;
		uFg.pyramidLevelCount = effectiveLevels;
		[enc setComputePipelineState:psoFrameGen_];
		[enc setBytes:&uFg length:sizeof( uFg ) atIndex:0];
		[enc setBuffer:flowStatsBuf_ offset:0u atIndex:1];
		[enc setTexture:params.prevColor atIndex:0];
		[enc setTexture:params.currColor atIndex:1];
		[enc setTexture:params.prevDepth atIndex:2];
		[enc setTexture:params.currDepth atIndex:3];
		[enc setTexture:flowTex atIndex:4];
		[enc setTexture:( params.prevNormalTex != nil ? params.prevNormalTex : fallbackZeroRgbaTex_ ) atIndex:5];
		[enc setTexture:( params.currNormalTex != nil ? params.currNormalTex : fallbackZeroRgbaTex_ ) atIndex:6];
		[enc setTexture:params.outSyntheticColor atIndex:7];
		[enc setTexture:disoccTex atIndex:8];
		[enc dispatchThreadgroups:MTLSizeMake( ( w + 7u ) / 8u, ( h + 7u ) / 8u, 1u )
			threadsPerThreadgroup:MTLSizeMake( 8u, 8u, 1u )];

		[enc endEncoding];
		lastExecutedPyramidLevels_ = effectiveLevels;
		return true;
	}

	// Dispatches hardware raytracing batch queries against UnifiedSceneTlasManager on Apple Silicon RT cores.
	// Sub-allocates a 256-byte-aligned non-overlapping slice from rayQueryBuf_ on every call so
	// multiple batches encoded onto the same command buffer before commit never clobber one another!
	[[nodiscard]] bool encodeUnifiedTlasQueryBatch( id<MTLCommandBuffer> cmd,
													const UnifiedSceneTlasManager& tlasMgr,
													std::span<const UnifiedRayQueryGpu> queries,
													id<MTLBuffer> outHitsBuf = nil,
													uint32_t defaultRayMask = kRayMaskAll,
													std::string* errorOut = nullptr ) {
		if ( !cfg_.enabled ) {
			return true;
		}
		if ( queries.empty() ) {
			return true;
		}
		if ( cmd == nil || psoTlasQueryBatch_ == nil || tlasMgr.tlas() == nil ) {
			setError( errorOut, "Hardware RT query batch requires initialized RT PSO and built TLAS" );
			return false;
		}
		if ( queries.size() > cfg_.maxRayQueriesPerBatch ) {
			setError( errorOut, "Ray query batch exceeds configured max_ray_queries_per_batch" );
			return false;
		}

		// Align stride to 16 elements (16 * 48 B = 768 B, multiple of 256 B Metal offset alignment).
		const uint32_t count = static_cast<uint32_t>( queries.size() );
		const uint32_t alignedCount = ( count + 15u ) & ~15u;
		if ( rayQueryRingOffsetElems_ + count > rayQueryRingCapacityElems_ ) {
			rayQueryRingOffsetElems_ = 0u;
		}
		const uint32_t sliceElemOffset = rayQueryRingOffsetElems_;
		const size_t sliceByteOffset = static_cast<size_t>( sliceElemOffset ) * sizeof( UnifiedRayQueryGpu );
		rayQueryRingOffsetElems_ =
			( sliceElemOffset + alignedCount <= rayQueryRingCapacityElems_ )
				? ( sliceElemOffset + alignedCount )
				: 0u;

		std::memcpy( static_cast<uint8_t*>( rayQueryBuf_.contents ) + sliceByteOffset, queries.data(),
					 queries.size() * sizeof( UnifiedRayQueryGpu ) );

		UnifiedRayQueryUniforms u{};
		u.rayCount = count;
		u.instanceCount = tlasMgr.builtInstanceCount();
		u.defaultRayMask = defaultRayMask & 0xFFu;
		u.flags = 0u;

		id<MTLBuffer> dstHits = ( outHitsBuf != nil ) ? outHitsBuf : rayHitBuf_;
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		if ( !enc ) {
			setError( errorOut, "Failed to create compute encoder for unifiedTlasQueryBatch" );
			return false;
		}
		enc.label = @"UnifiedSceneTlas.QueryBatch";
		[enc setComputePipelineState:psoTlasQueryBatch_];
		[enc setBytes:&u length:sizeof( u ) atIndex:0];
		[enc setBuffer:rayQueryBuf_ offset:sliceByteOffset atIndex:1];
		[enc setBuffer:tlasMgr.instanceMetaBuffer() offset:0u atIndex:2];
		[enc setBuffer:dstHits offset:0u atIndex:3];
		[enc setAccelerationStructure:tlasMgr.tlas() atBufferIndex:4];
		NSArray<id<MTLAccelerationStructure>>* blasList = tlasMgr.blasList();
		if ( blasList != nil && u.instanceCount > 0u ) {
			for ( id<MTLAccelerationStructure> blas in blasList ) {
				[enc useResource:blas usage:MTLResourceUsageRead];
			}
		}
		const uint32_t tg = std::min<uint32_t>( 64u, count );
		[enc dispatchThreads:MTLSizeMake( count, 1u, 1u ) threadsPerThreadgroup:MTLSizeMake( tg, 1u, 1u )];
		[enc endEncoding];
		return true;
	}

	[[nodiscard]] std::span<const UnifiedRayHitGpu> readRayHits( uint32_t count ) const noexcept {
		if ( rayHitBuf_ == nil || count == 0u ) {
			return {};
		}
		const uint32_t clamped = std::min( count, cfg_.maxRayQueriesPerBatch );
		return std::span<const UnifiedRayHitGpu>(
			static_cast<const UnifiedRayHitGpu*>( rayHitBuf_.contents ), clamped );
	}

	[[nodiscard]] OpticalFlowStatsGpu readOpticalFlowStats() const noexcept {
		OpticalFlowStatsGpu s{};
		if ( flowStatsBuf_ != nil ) {
			std::memcpy( &s, flowStatsBuf_.contents, sizeof( s ) );
		}
		return s;
	}

	[[nodiscard]] OpticalFlowStatsGpuExtended readOpticalFlowStatsExtended() const noexcept {
		OpticalFlowStatsGpuExtended s{};
		if ( flowStatsBuf_ != nil ) {
			std::memcpy( &s, flowStatsBuf_.contents, sizeof( s ) );
		}
		return s;
	}

	[[nodiscard]] uint32_t lastExecutedPyramidLevels() const noexcept { return lastExecutedPyramidLevels_; }

	[[nodiscard]] FrameGenQualityTelemetry
	readQualityTelemetry( const UnifiedSceneTlasManager* tlasMgr = nullptr ) const noexcept {
		FrameGenQualityTelemetry t{};
		if ( !cfg_.enabled ) {
			t.flags = kTelemetryFlagDisabledNoOp;
			return t;
		}
		const OpticalFlowStatsGpuExtended ext = readOpticalFlowStatsExtended();
		const OpticalFlowStatsGpu& fs = ext.base;
		const uint64_t sumQ6_64 =
			( static_cast<uint64_t>( ext.flowMagSumQ6Hi ) << 32u ) | static_cast<uint64_t>( ext.flowMagSumQ6Lo );
		t.disoccludedPixelCount = fs.disoccludedPixelCount;
		t.clampedMotionCount = fs.clampedMotionCount;
		t.meanFlowMagPx =
			MetalFxUpscalingOpticalFlowAndUnifiedTlasConfig::computeMeanFlowMagPx64( sumQ6_64, fs.validPixelCount );
		if ( tlasMgr != nullptr ) {
			t.tlasInstanceCount = tlasMgr->activeInstanceCount();
			t.tlasRefitCount = tlasMgr->refitCount();
			t.tlasRebuildCount = tlasMgr->rebuildCount();
			t.compactedBytesSaved = static_cast<uint32_t>(
				std::min<uint64_t>( tlasMgr->compactedBytesSaved(), UINT32_MAX ) );
			if ( tlasMgr->tlas() != nil ) {
				t.flags |= kTelemetryFlagTlasHardwareRtActive;
			}
		}
		if ( lastUsedBackend_ == kUpscalerMetalFxTemporal ) {
			t.flags |= kTelemetryFlagMetalFxTemporalActive;
		} else if ( lastUsedBackend_ == kUpscalerMetalFxSpatial ) {
			t.flags |= kTelemetryFlagMetalFxSpatialActive;
		} else {
			t.flags |= kTelemetryFlagComputeFallbackActive;
		}
		if ( cfg_.enableFrameGeneration ) {
			t.flags |= kTelemetryFlagFrameGenEnabled;
		}
		return t;
	}

	[[nodiscard]] bool hasNativeMetalFxTemporal() const noexcept { return temporalScalerObj_ != nil; }
	[[nodiscard]] bool hasNativeMetalFxSpatial() const noexcept { return spatialScalerObj_ != nil; }
	[[nodiscard]] bool supportsDynamicResolutionFastPath() const noexcept { return drsNativeSupported_; }
	[[nodiscard]] id<MTLTexture> internalFlowTexture() const noexcept { return internalFlowTex_; }
	[[nodiscard]] id<MTLTexture> internalDisocclusionTexture() const noexcept { return internalDisoccTex_; }

	[[nodiscard]] MTLTextureUsage requiredColorTextureUsage() const noexcept {
		MTLTextureUsage usage = MTLTextureUsageShaderRead;
#if ORRA_FRONTIER_HAS_METALFX
		if ( @available( macOS 13.0, * ) ) {
			id<MTLFXTemporalScaler> tScaler = temporalScalerObj_;
			if ( tScaler != nil ) {
				usage |= tScaler.colorTextureUsage;
			}
			id<MTLFXSpatialScaler> sScaler = spatialScalerObj_;
			if ( sScaler != nil ) {
				usage |= sScaler.colorTextureUsage;
			}
		}
#endif
		return usage;
	}

	[[nodiscard]] MTLTextureUsage requiredDepthTextureUsage() const noexcept {
		MTLTextureUsage usage = MTLTextureUsageShaderRead;
#if ORRA_FRONTIER_HAS_METALFX
		if ( @available( macOS 13.0, * ) ) {
			id<MTLFXTemporalScaler> tScaler = temporalScalerObj_;
			if ( tScaler != nil ) {
				usage |= tScaler.depthTextureUsage;
			}
		}
#endif
		return usage;
	}

	[[nodiscard]] MTLTextureUsage requiredMotionTextureUsage() const noexcept {
		MTLTextureUsage usage = MTLTextureUsageShaderRead;
#if ORRA_FRONTIER_HAS_METALFX
		if ( @available( macOS 13.0, * ) ) {
			id<MTLFXTemporalScaler> tScaler = temporalScalerObj_;
			if ( tScaler != nil ) {
				usage |= tScaler.motionTextureUsage;
			}
		}
#endif
		return usage;
	}

	[[nodiscard]] MTLTextureUsage requiredReactiveTextureUsage() const noexcept {
		MTLTextureUsage usage = MTLTextureUsageShaderRead;
#if ORRA_FRONTIER_HAS_METALFX
		if ( @available( macOS 14.4, * ) ) {
			id<MTLFXTemporalScaler> tScaler = temporalScalerObj_;
			if ( tScaler != nil && reactiveMaskEnabledOnScaler_ ) {
				usage |= tScaler.reactiveTextureUsage;
			}
		}
#endif
		return usage;
	}

	[[nodiscard]] MTLTextureUsage requiredOutputTextureUsage() const noexcept {
		MTLTextureUsage usage = MTLTextureUsageShaderRead | MTLTextureUsageShaderWrite;
#if ORRA_FRONTIER_HAS_METALFX
		if ( @available( macOS 13.0, * ) ) {
			id<MTLFXTemporalScaler> tScaler = temporalScalerObj_;
			if ( tScaler != nil ) {
				usage |= tScaler.outputTextureUsage;
			}
			id<MTLFXSpatialScaler> sScaler = spatialScalerObj_;
			if ( sScaler != nil ) {
				usage |= sScaler.outputTextureUsage;
			}
		}
#endif
		return usage;
	}

	[[nodiscard]] size_t totalAllocatedBytes() const noexcept {
		if ( !cfg_.enabled ) {
			return 0u;
		}
		size_t total = 0u;
		if ( flowStatsBuf_ != nil ) {
			total += static_cast<size_t>( flowStatsBuf_.allocatedSize );
		}
		if ( rayQueryBuf_ != nil ) {
			total += static_cast<size_t>( rayQueryBuf_.allocatedSize );
		}
		if ( rayHitBuf_ != nil ) {
			total += static_cast<size_t>( rayHitBuf_.allocatedSize );
		}
		if ( defaultExposureTex_ != nil ) {
			total += static_cast<size_t>( defaultExposureTex_.allocatedSize );
		}
		if ( fallbackZeroRgbaTex_ != nil ) {
			total += static_cast<size_t>( fallbackZeroRgbaTex_.allocatedSize );
		}
		if ( fallbackZeroDepthTex_ != nil ) {
			total += static_cast<size_t>( fallbackZeroDepthTex_.allocatedSize );
		}
		if ( fallbackReactiveTex_ != nil ) {
			total += static_cast<size_t>( fallbackReactiveTex_.allocatedSize );
		}
		if ( fallbackHistoryTex_[0] != nil ) {
			total += static_cast<size_t>( fallbackHistoryTex_[0].allocatedSize );
		}
		if ( fallbackHistoryTex_[1] != nil ) {
			total += static_cast<size_t>( fallbackHistoryTex_[1].allocatedSize );
		}
		if ( fallbackDepthHistoryTex_[0] != nil ) {
			total += static_cast<size_t>( fallbackDepthHistoryTex_[0].allocatedSize );
		}
		if ( fallbackDepthHistoryTex_[1] != nil ) {
			total += static_cast<size_t>( fallbackDepthHistoryTex_[1].allocatedSize );
		}
		if ( internalFlowTex_ != nil ) {
			total += static_cast<size_t>( internalFlowTex_.allocatedSize );
		}
		if ( internalDisoccTex_ != nil ) {
			total += static_cast<size_t>( internalDisoccTex_.allocatedSize );
		}
		for ( uint32_t l = 1u; l < 4u; ++l ) {
			if ( pyrPrevColor_[l] != nil ) {
				total += static_cast<size_t>( pyrPrevColor_[l].allocatedSize );
			}
			if ( pyrCurrColor_[l] != nil ) {
				total += static_cast<size_t>( pyrCurrColor_[l].allocatedSize );
			}
			if ( pyrFlow_[l] != nil ) {
				total += static_cast<size_t>( pyrFlow_[l].allocatedSize );
			}
		}
		return total;
	}
#else
	[[nodiscard]] size_t totalAllocatedBytes() const noexcept { return 0u; }
#endif

private:
#if defined( __OBJC__ )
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

	void resetGpuResources() noexcept {
		device_ = nil;
		library_ = nil;
		temporalScalerObj_ = nil;
		spatialScalerObj_ = nil;
		psoResetFlowStats_ = nil;
		psoDownsample2x_ = nil;
		psoOpticalFlow_ = nil;
		psoFrameGen_ = nil;
		psoTlasQueryBatch_ = nil;
		psoTemporalFallback_ = nil;
		flowStatsBuf_ = nil;
		rayQueryBuf_ = nil;
		rayHitBuf_ = nil;
		defaultExposureTex_ = nil;
		fallbackZeroRgbaTex_ = nil;
		fallbackZeroDepthTex_ = nil;
		fallbackReactiveTex_ = nil;
		fallbackHistoryTex_[0] = nil;
		fallbackHistoryTex_[1] = nil;
		fallbackDepthHistoryTex_[0] = nil;
		fallbackDepthHistoryTex_[1] = nil;
		internalFlowTex_ = nil;
		internalDisoccTex_ = nil;
		for ( uint32_t l = 0u; l < 4u; ++l ) {
			pyrPrevColor_[l] = nil;
			pyrCurrColor_[l] = nil;
			pyrFlow_[l] = nil;
		}
		frameGenScratchW_ = 0u;
		frameGenScratchH_ = 0u;
		drsNativeSupported_ = false;
		reactiveMaskEnabledOnScaler_ = false;
		fallbackHasPrevDepth_ = false;
		fallbackHistoryIdx_ = 0u;
		lastFallbackExposure_ = 1.0f;
		rayQueryRingCapacityElems_ = 0u;
		rayQueryRingOffsetElems_ = 0u;
		lastExecutedPyramidLevels_ = 1u;
	}

	[[nodiscard]] bool buildComputePso( NSString* fnName, __strong id<MTLComputePipelineState>& outPso,
										std::string* errorOut ) {
		NSError* err = nil;
		id<MTLFunction> fn = [library_ newFunctionWithName:fnName];
		if ( fn == nil ) {
			setError( errorOut, "Missing Metal compute function in library" );
			return false;
		}
		outPso = [device_ newComputePipelineStateWithFunction:fn error:&err];
		if ( outPso == nil ) {
			setError( errorOut, "Failed to build Metal compute pipeline state", err );
			return false;
		}
		return true;
	}

	[[nodiscard]] bool createMetalFxScalers( std::string* errorOut ) {
		temporalScalerObj_ = nil;
		spatialScalerObj_ = nil;
		drsNativeSupported_ = false;
		reactiveMaskEnabledOnScaler_ = false;

#if ORRA_FRONTIER_HAS_METALFX
		if ( @available( macOS 13.0, * ) ) {
			if ( [MTLFXTemporalScalerDescriptor supportsDevice:device_] ) {
				MTLFXTemporalScalerDescriptor* desc = [MTLFXTemporalScalerDescriptor new];
				desc.colorTextureFormat = formats_.colorFormat;
				desc.depthTextureFormat = formats_.depthFormat;
				desc.motionTextureFormat = formats_.motionFormat;
				desc.outputTextureFormat = formats_.outputFormat;
				desc.inputWidth = maxInputW_;
				desc.inputHeight = maxInputH_;
				desc.outputWidth = outputW_;
				desc.outputHeight = outputH_;
				desc.autoExposureEnabled = cfg_.enableAutoExposure ? YES : NO;
				desc.requiresSynchronousInitialization = YES;

				if ( @available( macOS 14.4, * ) ) {
					if ( cfg_.enableReactiveMask ) {
						desc.reactiveMaskTextureEnabled = YES;
						desc.reactiveMaskTextureFormat = formats_.reactiveFormat;
					}
				}

				if ( cfg_.enableDynamicResolution ) {
					desc.inputContentPropertiesEnabled = YES;
					float devMin = 1.0f;
					float devMax = 3.0f;
					if ( @available( macOS 14.0, * ) ) {
						devMin = [MTLFXTemporalScalerDescriptor supportedInputContentMinScaleForDevice:device_];
						devMax = [MTLFXTemporalScalerDescriptor supportedInputContentMaxScaleForDevice:device_];
					}
					const float outOverIn =
						static_cast<float>( outputW_ ) / static_cast<float>( std::max( maxInputW_, 1u ) );
					const float inOverOut =
						static_cast<float>( maxInputW_ ) / static_cast<float>( std::max( outputW_, 1u ) );
					if ( devMax > 1.01f ) {
						const float dMin = std::min( cfg_.minUpscaleRatio, outOverIn );
						const float dMax = std::max( cfg_.maxUpscaleRatio, outOverIn );
						desc.inputContentMinScale = std::clamp( dMin, devMin, devMax );
						desc.inputContentMaxScale = std::clamp( dMax, desc.inputContentMinScale, devMax );
					} else {
						const float dMin = std::min( 1.0f / std::max( cfg_.maxUpscaleRatio, 1.0f ), inOverOut );
						const float dMax = std::max( 1.0f / std::max( cfg_.minUpscaleRatio, 1.0f ), inOverOut );
						desc.inputContentMinScale = std::clamp( dMin, devMin, devMax );
						desc.inputContentMaxScale = std::clamp( dMax, desc.inputContentMinScale, devMax );
					}
				}

				id<MTLFXTemporalScaler> tScaler = [desc newTemporalScalerWithDevice:device_];
				if ( tScaler != nil ) {
					temporalScalerObj_ = tScaler;
					drsNativeSupported_ = cfg_.enableDynamicResolution;
					if ( @available( macOS 14.4, * ) ) {
						reactiveMaskEnabledOnScaler_ = cfg_.enableReactiveMask;
					}
				} else if ( cfg_.enableDynamicResolution ) {
					// Retry fixed-resolution descriptor cleanly if runtime rejects DRS scale envelope.
					desc.inputContentPropertiesEnabled = NO;
					desc.inputWidth = inputW_;
					desc.inputHeight = inputH_;
					tScaler = [desc newTemporalScalerWithDevice:device_];
					if ( tScaler != nil ) {
						temporalScalerObj_ = tScaler;
						drsNativeSupported_ = false;
						if ( @available( macOS 14.4, * ) ) {
							reactiveMaskEnabledOnScaler_ = cfg_.enableReactiveMask;
						}
					}
				}
			}

			if ( [MTLFXSpatialScalerDescriptor supportsDevice:device_] ) {
				MTLFXSpatialScalerDescriptor* sDesc = [MTLFXSpatialScalerDescriptor new];
				sDesc.colorTextureFormat = formats_.colorFormat;
				sDesc.outputTextureFormat = formats_.outputFormat;
				sDesc.inputWidth = maxInputW_;
				sDesc.inputHeight = maxInputH_;
				sDesc.outputWidth = outputW_;
				sDesc.outputHeight = outputH_;
				sDesc.colorProcessingMode = ( formats_.colorFormat == MTLPixelFormatRGBA16Float ||
											  formats_.colorFormat == MTLPixelFormatRG11B10Float ||
											  formats_.colorFormat == MTLPixelFormatRGBA32Float )
												? MTLFXSpatialScalerColorProcessingModeHDR
												: MTLFXSpatialScalerColorProcessingModeLinear;
				id<MTLFXSpatialScaler> sScaler = [sDesc newSpatialScalerWithDevice:device_];
				if ( sScaler != nil ) {
					spatialScalerObj_ = sScaler;
				}
			}
		}
#endif
		(void)errorOut;
		return true;
	}

	[[nodiscard]] bool recreateFallbackReactiveTexture( std::string* errorOut ) {
		const uint32_t texW = std::max( drsNativeSupported_ ? maxInputW_ : inputW_, 1u );
		const uint32_t texH = std::max( drsNativeSupported_ ? maxInputH_ : inputH_, 1u );
		MTLTextureDescriptor* d =
			[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:formats_.reactiveFormat
															   width:texW
															  height:texH
														   mipmapped:NO];
		d.storageMode = MTLStorageModeShared;
		d.usage = requiredReactiveTextureUsage();
		fallbackReactiveTex_ = [device_ newTextureWithDescriptor:d];
		if ( fallbackReactiveTex_ == nil ) {
			setError( errorOut, "Failed to allocate fallback reactive mask texture" );
			return false;
		}
		size_t bpp = 1u;
		switch ( formats_.reactiveFormat ) {
			case MTLPixelFormatR8Unorm:
				bpp = 1u;
				break;
			case MTLPixelFormatR16Float:
			case MTLPixelFormatR16Unorm:
				bpp = 2u;
				break;
			case MTLPixelFormatR32Float:
			case MTLPixelFormatRGBA8Unorm:
				bpp = 4u;
				break;
			case MTLPixelFormatRGBA16Float:
				bpp = 8u;
				break;
			default:
				bpp = 4u;
				break;
		}
		const size_t bpr = static_cast<size_t>( fallbackReactiveTex_.width ) * bpp;
		std::vector<uint8_t> zeros( bpr * static_cast<size_t>( fallbackReactiveTex_.height ), 0u );
		[fallbackReactiveTex_
			replaceRegion:MTLRegionMake2D( 0u, 0u, fallbackReactiveTex_.width, fallbackReactiveTex_.height )
			  mipmapLevel:0u
				withBytes:zeros.data()
			  bytesPerRow:bpr];
		return true;
	}

	[[nodiscard]] bool recreateFrameGenScratchTextures( uint32_t w, uint32_t h, std::string* errorOut ) {
		MTLTextureDescriptor* d =
			[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA16Float
															   width:std::max( w, 1u )
															  height:std::max( h, 1u )
														   mipmapped:NO];
		d.storageMode = MTLStorageModePrivate;
		d.usage = MTLTextureUsageShaderRead | MTLTextureUsageShaderWrite;
		internalFlowTex_ = [device_ newTextureWithDescriptor:d];
		internalDisoccTex_ = [device_ newTextureWithDescriptor:d];
		if ( !internalFlowTex_ || !internalDisoccTex_ ) {
			setError( errorOut, "Failed to allocate optical-flow scratch textures" );
			return false;
		}
		for ( uint32_t l = 0u; l < 4u; ++l ) {
			pyrPrevColor_[l] = nil;
			pyrCurrColor_[l] = nil;
			pyrFlow_[l] = nil;
		}
		uint32_t curW = w;
		uint32_t curH = h;
		for ( uint32_t l = 1u; l < 4u; ++l ) {
			curW /= 2u;
			curH /= 2u;
			if ( curW < 8u || curH < 8u ) {
				break;
			}
			MTLTextureDescriptor* pd =
				[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA16Float
																   width:curW
																  height:curH
															   mipmapped:NO];
			pd.storageMode = MTLStorageModePrivate;
			pd.usage = MTLTextureUsageShaderRead | MTLTextureUsageShaderWrite;
			pyrPrevColor_[l] = [device_ newTextureWithDescriptor:pd];
			pyrCurrColor_[l] = [device_ newTextureWithDescriptor:pd];
			pyrFlow_[l] = [device_ newTextureWithDescriptor:pd];
			if ( !pyrPrevColor_[l] || !pyrCurrColor_[l] || !pyrFlow_[l] ) {
				setError( errorOut, "Failed to allocate optical-flow pyramid scratch textures" );
				return false;
			}
		}
		frameGenScratchW_ = w;
		frameGenScratchH_ = h;
		return true;
	}
#endif

	MetalFxUpscalingOpticalFlowAndUnifiedTlasConfig cfg_{};
	uint32_t inputW_ = 0u;
	uint32_t inputH_ = 0u;
	uint32_t maxInputW_ = 0u;
	uint32_t maxInputH_ = 0u;
	uint32_t outputW_ = 0u;
	uint32_t outputH_ = 0u;
	UpscalerBackendKind activeBackend_ = kUpscalerMetalFxTemporal;
	UpscalerBackendKind lastUsedBackend_ = kUpscalerMetalFxTemporal;

#if defined( __OBJC__ )
	id<MTLDevice> device_ = nil;
	id<MTLLibrary> library_ = nil;
	MetalFxTextureFormats formats_{};
	id temporalScalerObj_ = nil; // Holds id<MTLFXTemporalScaler> on macOS 13.0+
	id spatialScalerObj_ = nil;  // Holds id<MTLFXSpatialScaler> on macOS 13.0+
	id<MTLComputePipelineState> psoResetFlowStats_ = nil;
	id<MTLComputePipelineState> psoDownsample2x_ = nil;
	id<MTLComputePipelineState> psoOpticalFlow_ = nil;
	id<MTLComputePipelineState> psoFrameGen_ = nil;
	id<MTLComputePipelineState> psoTlasQueryBatch_ = nil;
	id<MTLComputePipelineState> psoTemporalFallback_ = nil;
	id<MTLBuffer> flowStatsBuf_ = nil;
	id<MTLBuffer> rayQueryBuf_ = nil;
	id<MTLBuffer> rayHitBuf_ = nil;
	id<MTLTexture> defaultExposureTex_ = nil;
	id<MTLTexture> fallbackZeroRgbaTex_ = nil;
	id<MTLTexture> fallbackZeroDepthTex_ = nil;
	id<MTLTexture> fallbackReactiveTex_ = nil;
	std::array<id<MTLTexture>, 2> fallbackHistoryTex_{ nil, nil };
	std::array<id<MTLTexture>, 2> fallbackDepthHistoryTex_{ nil, nil };
	id<MTLTexture> internalFlowTex_ = nil;
	id<MTLTexture> internalDisoccTex_ = nil;
	std::array<id<MTLTexture>, 4> pyrPrevColor_{ nil, nil, nil, nil };
	std::array<id<MTLTexture>, 4> pyrCurrColor_{ nil, nil, nil, nil };
	std::array<id<MTLTexture>, 4> pyrFlow_{ nil, nil, nil, nil };
	uint32_t frameGenScratchW_ = 0u;
	uint32_t frameGenScratchH_ = 0u;
	bool drsNativeSupported_ = false;
	bool reactiveMaskEnabledOnScaler_ = false;
	bool fallbackHasPrevDepth_ = false;
	uint32_t fallbackHistoryIdx_ = 0u;
	float lastFallbackExposure_ = 1.0f;
	uint32_t rayQueryRingCapacityElems_ = 0u;
	uint32_t rayQueryRingOffsetElems_ = 0u;
	uint32_t lastExecutedPyramidLevels_ = 1u;
#endif
};

} // namespace engine::render::frontier

#endif // ORRA_RENDER_FRONTIER_METALFX_OPTICAL_FLOW_UNIFIED_TLAS_HPP
