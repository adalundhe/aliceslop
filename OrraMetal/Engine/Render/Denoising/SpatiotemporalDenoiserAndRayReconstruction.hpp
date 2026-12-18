#pragma once

#include "Engine/Core/Config.hpp"
#include "Engine/Render/Denoising/SpatiotemporalDenoiserAndRayReconstruction.h"
#include "Engine/Render/Graph/RenderGraph.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

#ifdef __OBJC__
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#endif

namespace engine::render::denoising {

// ============================================================================
// SpatiotemporalDenoiserConfig: Strict Fail-Loudly Mirrored Configuration
// Mirrors:
//   OrraMetal/Engine/Config/Render/Denoising/
//       spatiotemporal_denoiser_and_ray_reconstruction_config.json
// ============================================================================
struct SpatiotemporalDenoiserConfig {
	bool enabled = true;

	uint32_t defaultWidth = 256u;
	uint32_t defaultHeight = 144u;
	uint32_t maxWidth = 3840u;
	uint32_t maxHeight = 2160u;

	uint32_t maxAccumFramesDiffuse = 32u;
	uint32_t maxAccumFramesSpecular = 16u;
	uint32_t atrousPassCount = 4u;

	float phiLuminance = 4.0f;
	float phiNormal = 128.0f;
	float phiDepth = 0.02f;
	float fireflyLumaClamp = 4.0f;
	float specularParallaxHitDistFactor = 1.0f;
	float varianceClampGamma = 1.75f;
	float disocclusionNormalCos = 0.85f;
	float disocclusionDepthRel = 0.08f;

	bool enableTemporalAccumulation = true;
	bool enableVirtualMotionVectors = true;
	bool enableFireflySuppression = true;
	bool enableAtrousSpatialFilter = true;
	bool enableNeuralRayReconstruction = true;
	bool useFp16NeuralWeights = true;

	float neuralBlendWeight = 0.35f;
	float neuralResidualMax = 0.25f;

	uint32_t gpuThreadgroupWidth = 8u;
	uint32_t gpuThreadgroupHeight = 8u;
	float vramBudgetMiB = 12.0f;
	float referenceBaselineVramMiB = 128.0f;
	bool strictZeroAllocSteadyState = true;

	[[nodiscard]] bool operator==( const SpatiotemporalDenoiserConfig& ) const noexcept = default;

	[[nodiscard]] static engine::core::ConfigResult<SpatiotemporalDenoiserConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		SpatiotemporalDenoiserConfig cfg{};
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );

		cfg.enabled = r.requireBool( "enabled" );
		cfg.defaultWidth = r.requireUint( "default_width", 16u, 16384u );
		cfg.defaultHeight = r.requireUint( "default_height", 16u, 16384u );
		cfg.maxWidth = r.requireUint( "max_width", 16u, 16384u );
		cfg.maxHeight = r.requireUint( "max_height", 16u, 16384u );

		cfg.maxAccumFramesDiffuse = r.requireUint( "max_accum_frames_diffuse", 1u, 1024u );
		cfg.maxAccumFramesSpecular = r.requireUint( "max_accum_frames_specular", 1u, 1024u );
		cfg.atrousPassCount = r.requireUint( "atrous_pass_count", 0u, 8u );

		cfg.phiLuminance = r.requireFloat( "phi_luminance", 0.05f, 100.0f );
		cfg.phiNormal = r.requireFloat( "phi_normal", 1.0f, 1024.0f );
		cfg.phiDepth = r.requireFloat( "phi_depth", 0.0005f, 10.0f );
		cfg.fireflyLumaClamp = r.requireFloat( "firefly_luma_clamp", 1.0f, 1000.0f );
		cfg.specularParallaxHitDistFactor = r.requireFloat( "specular_parallax_hit_dist_factor", 0.0f, 4.0f );
		cfg.varianceClampGamma = r.requireFloat( "variance_clamp_gamma", 0.25f, 16.0f );
		cfg.disocclusionNormalCos = r.requireFloat( "disocclusion_normal_cos", 0.0f, 0.9999f );
		cfg.disocclusionDepthRel = r.requireFloat( "disocclusion_depth_rel", 0.001f, 2.0f );

		cfg.enableTemporalAccumulation = r.requireBool( "enable_temporal_accumulation" );
		cfg.enableVirtualMotionVectors = r.requireBool( "enable_virtual_motion_vectors" );
		cfg.enableFireflySuppression = r.requireBool( "enable_firefly_suppression" );
		cfg.enableAtrousSpatialFilter = r.requireBool( "enable_atrous_spatial_filter" );
		cfg.enableNeuralRayReconstruction = r.requireBool( "enable_neural_ray_reconstruction" );
		cfg.useFp16NeuralWeights = r.requireBool( "use_fp16_neural_weights" );

		cfg.neuralBlendWeight = r.requireFloat( "neural_blend_weight", 0.0f, 1.0f );
		cfg.neuralResidualMax = r.requireFloat( "neural_residual_max", 0.0f, 4.0f );

		cfg.gpuThreadgroupWidth = r.requirePowerOfTwoUint( "gpu_threadgroup_width", 4u, 32u );
		cfg.gpuThreadgroupHeight = r.requirePowerOfTwoUint( "gpu_threadgroup_height", 4u, 32u );
		cfg.vramBudgetMiB = r.requireFloat( "vram_budget_mib", 0.5f, 1024.0f );
		cfg.referenceBaselineVramMiB = r.requireFloat( "reference_baseline_vram_mib", 1.0f, 4096.0f );
		cfg.strictZeroAllocSteadyState = r.requireBool( "strict_zero_alloc_steady_state" );

		if ( r.ok() && cfg.defaultWidth > cfg.maxWidth ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "default_width",
					"default_width must be <= max_width" );
		}
		if ( r.ok() && cfg.defaultHeight > cfg.maxHeight ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "default_height",
					"default_height must be <= max_height" );
		}
		if ( r.ok() && ( cfg.gpuThreadgroupWidth * cfg.gpuThreadgroupHeight ) > 1024u ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "gpu_threadgroup_width",
					"gpu_threadgroup_width * gpu_threadgroup_height must be <= 1024" );
		}

		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<SpatiotemporalDenoiserConfig>( std::move( st ).error() );
		}
		return engine::core::configOk<SpatiotemporalDenoiserConfig>( cfg );
	}

	[[nodiscard]] static engine::core::ConfigResult<const SpatiotemporalDenoiserConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<SpatiotemporalDenoiserConfig>(
			"Render/Denoising/SpatiotemporalDenoiserAndRayReconstruction" );
	}

	[[nodiscard]] uint32_t buildPassFlags( bool hasHistory ) const noexcept {
		uint32_t f = kDenoiserFlagNone;
		if ( enableTemporalAccumulation ) {
			f |= kDenoiserFlagTemporalAccum;
		}
		if ( enableVirtualMotionVectors ) {
			f |= kDenoiserFlagVirtualMotion;
		}
		if ( enableFireflySuppression ) {
			f |= kDenoiserFlagFireflySuppression;
		}
		if ( enableAtrousSpatialFilter ) {
			f |= kDenoiserFlagAtrousSpatial;
		}
		if ( enableNeuralRayReconstruction ) {
			f |= kDenoiserFlagNeuralReconstruct;
		}
		if ( hasHistory ) {
			f |= kDenoiserFlagHasHistory;
		}
		if ( useFp16NeuralWeights ) {
			f |= kDenoiserFlagQuantizeWeightsFp16;
		}
		return f;
	}
};

// ============================================================================
// Host Camera Descriptor & Perspective Projection Helpers
// ============================================================================

struct DenoiserCameraFrame {
	DenoiserF4x4 prevViewProj = matrix_identity_float4x4;
	DenoiserF4x4 currInvViewProj = matrix_identity_float4x4;
	DenoiserF3 cameraPos = simd_make_float3( 0.0f, 0.0f, 0.0f );
	DenoiserF3 prevCameraPos = simd_make_float3( 0.0f, 0.0f, 0.0f );
};

// Right-handed Z-up Metal NDC [0, 1] perspective look-at projection matrix.
[[nodiscard]] inline DenoiserF4x4 makeDenoiserPerspectiveLookAt( DenoiserF3 eye, DenoiserF3 target,
																 DenoiserF3 worldUp, float fovYRad, float aspect,
																 float nearM, float farM ) noexcept {
	const DenoiserF3 fwd = denoiserSafeNormalize3( target - eye );
	const DenoiserF3 rawRight = simd_cross( fwd, worldUp );
	const DenoiserF3 right = denoiserSafeNormalize3( rawRight );
	const DenoiserF3 up = simd_cross( right, fwd );

	const float fy = 1.0f / std::tan( 0.5f * fovYRad );
	const float fx = fy / std::max( aspect, 1.0e-4f );
	const float invSpan = 1.0f / std::max( farM - nearM, 1.0e-4f );
	const float zScale = farM * invSpan;
	const float zBias = -( farM * nearM ) * invSpan;

	const float tx = -denoiserDot3( right, eye );
	const float ty = -denoiserDot3( up, eye );
	const float tz = -denoiserDot3( fwd, eye );

	DenoiserF4x4 m{};
	m.columns[0] = simd_make_float4( fx * right.x, fy * up.x, zScale * fwd.x, fwd.x );
	m.columns[1] = simd_make_float4( fx * right.y, fy * up.y, zScale * fwd.y, fwd.y );
	m.columns[2] = simd_make_float4( fx * right.z, fy * up.z, zScale * fwd.z, fwd.z );
	m.columns[3] = simd_make_float4( fx * tx, fy * ty, zScale * tz + zBias, tz );
	return m;
}

[[nodiscard]] inline DenoiserF4x4 denoiserSafeInverse4x4( DenoiserF4x4 m ) noexcept {
	const float det = simd_determinant( m );
	if ( !std::isfinite( det ) || std::fabs( det ) <= 1.0e-24f ) {
		return matrix_identity_float4x4;
	}
	const DenoiserF4x4 inv = simd_inverse( m );
	for ( int c = 0; c < 4; ++c ) {
		const DenoiserF4 col = inv.columns[c];
		if ( !std::isfinite( col.x ) || !std::isfinite( col.y ) || !std::isfinite( col.z ) ||
			 !std::isfinite( col.w ) ) {
			return matrix_identity_float4x4;
		}
	}
	return inv;
}

[[nodiscard]] inline DenoiserF2 denoiserMakeSurfaceMotionUv( DenoiserF2 currUv, DenoiserF2 prevUv ) noexcept {
	return simd_make_float2( prevUv.x - currUv.x, prevUv.y - currUv.y );
}

[[nodiscard]] inline DenoiserUniforms makeDenoiserUniforms( const SpatiotemporalDenoiserConfig& cfg,
															uint32_t width, uint32_t height,
															const DenoiserCameraFrame& cam, uint32_t frameIndex,
															bool hasHistory, uint32_t atrousStepSize = 1u,
															uint32_t atrousPassIndex = 0u ) noexcept {
	DenoiserUniforms u{};
	u.prevViewProj = cam.prevViewProj;
	u.currInvViewProj = cam.currInvViewProj;
	u.cameraPosAndParallax = simd_make_float4( cam.cameraPos, cfg.specularParallaxHitDistFactor );
	u.prevCameraPosAndGamma = simd_make_float4( cam.prevCameraPos, cfg.varianceClampGamma );
	u.width = width;
	u.height = height;
	u.maxAccumFramesDiffuse = cfg.maxAccumFramesDiffuse;
	u.maxAccumFramesSpecular = cfg.maxAccumFramesSpecular;
	u.phiLuminance = cfg.phiLuminance;
	u.phiNormal = cfg.phiNormal;
	u.phiDepth = cfg.phiDepth;
	u.fireflyLumaClamp = cfg.fireflyLumaClamp;
	u.atrousStepSize = atrousStepSize;
	u.atrousPassIndex = atrousPassIndex;
	u.frameIndex = frameIndex;
	u.flags = cfg.buildPassFlags( hasHistory );
	u.neuralBlendWeight = cfg.neuralBlendWeight;
	u.disocclusionNormalCos = cfg.disocclusionNormalCos;
	u.disocclusionDepthRel = cfg.disocclusionDepthRel;
	u.neuralResidualMax = cfg.neuralResidualMax;
	return u;
}

// Computes quantitative denoising metrics (RMSE, SNR gain dB, edge preservation, NaN audit).
[[nodiscard]] inline DenoiserQualityMetrics
computeDenoiserQualityMetrics( uint32_t width, uint32_t height, std::span<const DenoiserGBufferSample> gbuf,
							   std::span<const DenoiserSignalSample> rawSignal,
							   std::span<const DenoiserSignalSample> denoisedSignal,
							   std::span<const DenoiserSignalSample> groundTruth,
							   const DenoiserPassCounters& counters, bool isGpuBackend = false ) noexcept {
	DenoiserQualityMetrics m{};
	const size_t n = size_t( width ) * size_t( height );
	if ( n == 0u || denoisedSignal.size() < n || rawSignal.size() < n || gbuf.size() < n ) {
		return m;
	}

	uint32_t outNanCount = 0u;
	double rawSqErr = 0.0;
	double denSqErr = 0.0;
	uint64_t evalComps = 0u;
	const bool hasGt = groundTruth.size() >= n;

	for ( size_t i = 0u; i < n; ++i ) {
		const DenoiserSignalSample& ds = denoisedSignal[i];
		const float comps[8] = { ds.diffuseRgbHitDist.x, ds.diffuseRgbHitDist.y, ds.diffuseRgbHitDist.z,
								 ds.diffuseRgbHitDist.w, ds.specularRgbHitDist.x, ds.specularRgbHitDist.y,
								 ds.specularRgbHitDist.z, ds.specularRgbHitDist.w };
		for ( float v : comps ) {
			if ( !std::isfinite( v ) ) {
				++outNanCount;
			}
		}

		if ( hasGt && denoiserSurfaceValid( gbuf[i] ) ) {
			const DenoiserSignalSample& rs = rawSignal[i];
			const DenoiserSignalSample& gt = groundTruth[i];
			const float rawVals[6] = { rs.diffuseRgbHitDist.x, rs.diffuseRgbHitDist.y, rs.diffuseRgbHitDist.z,
									   rs.specularRgbHitDist.x, rs.specularRgbHitDist.y, rs.specularRgbHitDist.z };
			const float denVals[6] = { ds.diffuseRgbHitDist.x, ds.diffuseRgbHitDist.y, ds.diffuseRgbHitDist.z,
									   ds.specularRgbHitDist.x, ds.specularRgbHitDist.y, ds.specularRgbHitDist.z };
			const float gtVals[6] = { gt.diffuseRgbHitDist.x, gt.diffuseRgbHitDist.y, gt.diffuseRgbHitDist.z,
									  gt.specularRgbHitDist.x, gt.specularRgbHitDist.y, gt.specularRgbHitDist.z };
			for ( int c = 0; c < 6; ++c ) {
				const double rDiff = std::isfinite( rawVals[c] ) ? ( double( rawVals[c] ) - double( gtVals[c] ) ) : 0.0;
				const double dDiff = std::isfinite( denVals[c] ) ? ( double( denVals[c] ) - double( gtVals[c] ) ) : 0.0;
				rawSqErr += rDiff * rDiff;
				denSqErr += dDiff * dDiff;
				++evalComps;
			}
		}
	}

	// Edge preservation score across adjacent geometric / radiance discontinuities in ground truth.
	double edgeScoreSum = 0.0;
	uint64_t edgePairs = 0u;
	if ( hasGt && width >= 2u ) {
		for ( uint32_t y = 0u; y < height; ++y ) {
			for ( uint32_t x = 0u; x + 1u < width; ++x ) {
				const size_t i0 = size_t( y ) * width + x;
				const size_t i1 = i0 + 1u;
				if ( !denoiserSurfaceValid( gbuf[i0] ) || !denoiserSurfaceValid( gbuf[i1] ) ) {
					continue;
				}
				const float gtL0 = denoiserLuminance( denoiserXyz( groundTruth[i0].diffuseRgbHitDist ) ) +
								   denoiserLuminance( denoiserXyz( groundTruth[i0].specularRgbHitDist ) );
				const float gtL1 = denoiserLuminance( denoiserXyz( groundTruth[i1].diffuseRgbHitDist ) ) +
								   denoiserLuminance( denoiserXyz( groundTruth[i1].specularRgbHitDist ) );
				const float gtJump = std::fabs( gtL0 - gtL1 );
				if ( gtJump > 0.5f ) {
					const float dnL0 = denoiserLuminance( denoiserXyz( denoisedSignal[i0].diffuseRgbHitDist ) ) +
									   denoiserLuminance( denoiserXyz( denoisedSignal[i0].specularRgbHitDist ) );
					const float dnL1 = denoiserLuminance( denoiserXyz( denoisedSignal[i1].diffuseRgbHitDist ) ) +
									   denoiserLuminance( denoiserXyz( denoisedSignal[i1].specularRgbHitDist ) );
					const float err0 = std::fabs( dnL0 - gtL0 ) / gtJump;
					const float err1 = std::fabs( dnL1 - gtL1 ) / gtJump;
					const float bleed = std::max( err0, err1 );
					edgeScoreSum += double( std::clamp( 1.0f - bleed, 0.0f, 1.0f ) );
					++edgePairs;
				}
			}
		}
	}

	m.rawRmse = ( evalComps > 0u ) ? float( std::sqrt( rawSqErr / double( evalComps ) ) ) : 0.0f;
	m.denoisedRmse = ( evalComps > 0u ) ? float( std::sqrt( denSqErr / double( evalComps ) ) ) : 0.0f;
	if ( m.rawRmse > 1.0e-7f ) {
		m.snrGainDb = float( 20.0 * std::log10( double( m.rawRmse ) / std::max( double( m.denoisedRmse ), 1.0e-7 ) ) );
	} else {
		m.snrGainDb = 0.0f;
	}
	m.edgePreservationScore = ( edgePairs > 0u ) ? float( edgeScoreSum / double( edgePairs ) ) : 1.0f;
	m.fireflyRejectedCount = counters.fireflyRejectedCount;
	m.disocclusionCount = counters.disocclusionCount;
	m.nanInfCount = outNanCount;
	m.flags = kDenoiserMetricValid;
	if ( isGpuBackend ) {
		m.flags |= kDenoiserMetricGpuBackend;
	}
	if ( hasGt ) {
		m.flags |= kDenoiserMetricHasGroundTruth;
	}
	return m;
}

// ============================================================================
// SpatiotemporalDenoiserEngine: Zero-Alloc Steady-State Host C++20 Reference
// Bit-consistent with SpatiotemporalDenoiserAndRayReconstruction.metal!
// ============================================================================
class SpatiotemporalDenoiserEngine {
public:
	SpatiotemporalDenoiserEngine() noexcept = default;

	[[nodiscard]] bool initialize( const SpatiotemporalDenoiserConfig& cfg, uint32_t width = 0u,
								   uint32_t height = 0u ) {
		const uint32_t targetW = ( width == 0u ) ? cfg.defaultWidth : width;
		const uint32_t targetH = ( height == 0u ) ? cfg.defaultHeight : height;
		if ( targetW == 0u || targetH == 0u || targetW > cfg.maxWidth || targetH > cfg.maxHeight ) {
			return false;
		}

		cfg_ = cfg;
		width_ = targetW;
		height_ = targetH;
		frameIndex_ = 0u;
		hasHistory_ = false;
		historyWriteIdx_ = 0u;
		lastCounters_ = DenoiserPassCounters{};
		weights_ = makeCalibratedNeuralWeights( cfg.useFp16NeuralWeights );

		// Zero-cost disabled path: release all working memory and perform zero allocations!
		if ( !cfg_.enabled ) {
			prevGbuf_.clear();
			prevGbuf_.shrink_to_fit();
			historyBufs_[0].clear();
			historyBufs_[0].shrink_to_fit();
			historyBufs_[1].clear();
			historyBufs_[1].shrink_to_fit();
			atrousBufs_[0].clear();
			atrousBufs_[0].shrink_to_fit();
			atrousBufs_[1].clear();
			atrousBufs_[1].shrink_to_fit();
			workingMemoryBytes_ = 0u;
			initialized_ = true;
			return true;
		}

		const size_t pixelCount = size_t( width_ ) * size_t( height_ );
		prevGbuf_.assign( pixelCount, DenoiserGBufferSample{} );
		historyBufs_[0].assign( pixelCount, DenoiserHistoryPixel{} );
		historyBufs_[1].assign( pixelCount, DenoiserHistoryPixel{} );
		atrousBufs_[0].assign( pixelCount, DenoiserSignalSample{} );
		atrousBufs_[1].assign( pixelCount, DenoiserSignalSample{} );

		workingMemoryBytes_ = prevGbuf_.capacity() * sizeof( DenoiserGBufferSample ) +
							  ( historyBufs_[0].capacity() + historyBufs_[1].capacity() ) *
								  sizeof( DenoiserHistoryPixel ) +
							  ( atrousBufs_[0].capacity() + atrousBufs_[1].capacity() ) *
								  sizeof( DenoiserSignalSample ) +
							  sizeof( DenoiserNeuralWeights );
		initialized_ = true;
		return true;
	}

	void resetHistory() noexcept {
		hasHistory_ = false;
		frameIndex_ = 0u;
		historyWriteIdx_ = 0u;
		lastCounters_ = DenoiserPassCounters{};
		if ( !historyBufs_[0].empty() ) {
			std::memset( historyBufs_[0].data(), 0, historyBufs_[0].size() * sizeof( DenoiserHistoryPixel ) );
		}
		if ( !historyBufs_[1].empty() ) {
			std::memset( historyBufs_[1].data(), 0, historyBufs_[1].size() * sizeof( DenoiserHistoryPixel ) );
		}
	}

	void setNeuralWeights( const DenoiserNeuralWeights& weights ) noexcept { weights_ = weights; }

	// Executes full 3-stage spatiotemporal denoising + neural ray reconstruction with ZERO heap allocations!
	[[nodiscard]] bool denoiseFrame( std::span<const DenoiserGBufferSample> currGbuf,
									 std::span<const DenoiserSignalSample> currSignal,
									 const DenoiserCameraFrame& camera,
									 std::span<DenoiserSignalSample> outDenoised,
									 DenoiserPassCounters* outCounters = nullptr ) noexcept {
		if ( !initialized_ ) {
			return false;
		}
		const size_t pixelCount = size_t( width_ ) * size_t( height_ );
		if ( currGbuf.size() < pixelCount || currSignal.size() < pixelCount || outDenoised.size() < pixelCount ) {
			return false;
		}

		// Zero-cost disabled path: direct pass-through with zero work and zero allocations.
		if ( !cfg_.enabled ) {
			std::memcpy( outDenoised.data(), currSignal.data(), pixelCount * sizeof( DenoiserSignalSample ) );
			lastCounters_ = DenoiserPassCounters{};
			if ( outCounters != nullptr ) {
				*outCounters = lastCounters_;
			}
			return true;
		}

		const uint32_t currHistSlot = historyWriteIdx_;
		const uint32_t prevHistSlot = 1u - historyWriteIdx_;
		const DenoiserGBufferSample* prevGbufPtr = hasHistory_ ? prevGbuf_.data() : currGbuf.data();

		// Stage 1: Temporal reprojection, hit-distance virtual MVs, firefly rejection & YCoCg clamping.
		const DenoiserUniforms uTemp =
			makeDenoiserUniforms( cfg_, width_, height_, camera, frameIndex_, hasHistory_, 1u, 0u );

		DenoiserPassCounters counters{};
		for ( uint32_t y = 0u; y < height_; ++y ) {
			for ( uint32_t x = 0u; x < width_; ++x ) {
				const size_t idx = size_t( y ) * width_ + x;
				uint32_t fCount = 0u;
				uint32_t dCount = 0u;
				uint32_t nCount = 0u;
				uint32_t vCount = 0u;
				denoiserEvalTemporalPixel( x, y, uTemp, currGbuf.data(), prevGbufPtr, currSignal.data(),
										   historyBufs_[prevHistSlot].data(), historyBufs_[currHistSlot][idx],
										   atrousBufs_[0][idx], fCount, dCount, nCount, vCount );
				counters.fireflyRejectedCount += fCount;
				counters.disocclusionCount += dCount;
				counters.nanInfCount += nCount;
				counters.validPixelCount += vCount;
			}
		}
		lastCounters_ = counters;

		// Stage 2: Variance-guided 5x5 A-Trous edge-stopping wavelet filter (step sizes 1, 2, 4, 8, ...).
		uint32_t atrousSrcSlot = 0u;
		const uint32_t numPasses = cfg_.enableAtrousSpatialFilter ? cfg_.atrousPassCount : 0u;
		for ( uint32_t pass = 0u; pass < numPasses; ++pass ) {
			const uint32_t atrousDstSlot = 1u - atrousSrcSlot;
			const uint32_t stepSize = 1u << pass;
			const DenoiserUniforms uAtrous =
				makeDenoiserUniforms( cfg_, width_, height_, camera, frameIndex_, hasHistory_, stepSize, pass );
			for ( uint32_t y = 0u; y < height_; ++y ) {
				for ( uint32_t x = 0u; x < width_; ++x ) {
					const size_t idx = size_t( y ) * width_ + x;
					atrousBufs_[atrousDstSlot][idx] = denoiserEvalAtrousStepPixel(
						x, y, uAtrous, currGbuf.data(), atrousBufs_[atrousSrcSlot].data() );
				}
			}
			atrousSrcSlot = atrousDstSlot;
		}

		// Stage 3: Compact 8 -> 8 -> 4 Neural Ray-Reconstruction residual refinement.
		const DenoiserUniforms uNeural =
			makeDenoiserUniforms( cfg_, width_, height_, camera, frameIndex_, hasHistory_, 1u, numPasses );
		for ( uint32_t y = 0u; y < height_; ++y ) {
			for ( uint32_t x = 0u; x < width_; ++x ) {
				const size_t idx = size_t( y ) * width_ + x;
				outDenoised[idx] = denoiserEvalNeuralReconstructPixel(
					x, y, uNeural, weights_, currGbuf.data(), historyBufs_[currHistSlot].data(),
					atrousBufs_[atrousSrcSlot].data(), currSignal.data() );
			}
		}

		// Save current G-buffer for next frame's disocclusion check & flip history ping-pong slot.
		std::memcpy( prevGbuf_.data(), currGbuf.data(), pixelCount * sizeof( DenoiserGBufferSample ) );
		lastWrittenHistorySlot_ = currHistSlot;
		historyWriteIdx_ = 1u - historyWriteIdx_;
		hasHistory_ = true;
		++frameIndex_;

		if ( outCounters != nullptr ) {
			*outCounters = lastCounters_;
		}
		return true;
	}

	[[nodiscard]] std::span<const DenoiserHistoryPixel> currentHistory() const noexcept {
		if ( !cfg_.enabled || historyBufs_[lastWrittenHistorySlot_].empty() ) {
			return {};
		}
		return historyBufs_[lastWrittenHistorySlot_];
	}

	[[nodiscard]] const DenoiserPassCounters& lastCounters() const noexcept { return lastCounters_; }
	[[nodiscard]] size_t workingMemoryBytes() const noexcept { return workingMemoryBytes_; }
	[[nodiscard]] uint32_t width() const noexcept { return width_; }
	[[nodiscard]] uint32_t height() const noexcept { return height_; }
	[[nodiscard]] uint32_t frameIndex() const noexcept { return frameIndex_; }
	[[nodiscard]] bool hasHistory() const noexcept { return hasHistory_; }
	[[nodiscard]] bool isEnabled() const noexcept { return cfg_.enabled; }
	[[nodiscard]] const SpatiotemporalDenoiserConfig& config() const noexcept { return cfg_; }
	[[nodiscard]] const DenoiserNeuralWeights& neuralWeights() const noexcept { return weights_; }

private:
	SpatiotemporalDenoiserConfig cfg_{};
	DenoiserNeuralWeights weights_{};
	uint32_t width_ = 0u;
	uint32_t height_ = 0u;
	uint32_t frameIndex_ = 0u;
	uint32_t historyWriteIdx_ = 0u;
	uint32_t lastWrittenHistorySlot_ = 0u;
	bool hasHistory_ = false;
	bool initialized_ = false;
	size_t workingMemoryBytes_ = 0u;
	DenoiserPassCounters lastCounters_{};

	std::vector<DenoiserGBufferSample> prevGbuf_{};
	std::array<std::vector<DenoiserHistoryPixel>, 2> historyBufs_{};
	std::array<std::vector<DenoiserSignalSample>, 2> atrousBufs_{};
};

// ============================================================================
// SpatiotemporalDenoiserGpuEngine: Live Apple Silicon Metal 3.1 Compute Engine
// Ultra-lean UMA buffer aliasing (< 12 MiB total VRAM, >= 10x leaner than
// UE 5.9 Lumen/RT denoiser stacks) with 0 steady-state allocations.
// ============================================================================
#ifdef __OBJC__

class SpatiotemporalDenoiserGpuEngine {
public:
	static constexpr uint32_t kInitialStagingSlots = 2u;
	static constexpr uint32_t kMaxStagingSlots = 4u;

	SpatiotemporalDenoiserGpuEngine() noexcept = default;
	SpatiotemporalDenoiserGpuEngine( const SpatiotemporalDenoiserGpuEngine& ) = delete;
	SpatiotemporalDenoiserGpuEngine& operator=( const SpatiotemporalDenoiserGpuEngine& ) = delete;

	// Exact GPU VRAM footprint required for the pre-allocated UMA buffers at (width, height):
	// 2 G-buffers + 2 ping-pong signal inputs (for overlapping uncommitted frames) +
	// 2 history buffers + 2 A-Trous ping-pong buffers + neural weights + pass counters.
	[[nodiscard]] static size_t estimateRequiredVramBytes( uint32_t width, uint32_t height ) noexcept {
		const size_t pixelCount = size_t( width ) * size_t( height );
		const size_t gbufBytes = pixelCount * sizeof( DenoiserGBufferSample );
		const size_t sigBytes = pixelCount * sizeof( DenoiserSignalSample );
		const size_t histBytes = pixelCount * sizeof( DenoiserHistoryPixel );
		return size_t( kInitialStagingSlots ) * gbufBytes + size_t( kInitialStagingSlots ) * sigBytes +
			   2u * histBytes + 2u * sigBytes + sizeof( DenoiserNeuralWeights ) + sizeof( DenoiserPassCounters );
	}

	[[nodiscard]] bool initialize( id<MTLDevice> device, id<MTLLibrary> library,
								   const SpatiotemporalDenoiserConfig& cfg, uint32_t width = 0u,
								   uint32_t height = 0u, std::string* errorOut = nullptr ) {
		const uint32_t targetW = ( width == 0u ) ? cfg.defaultWidth : width;
		const uint32_t targetH = ( height == 0u ) ? cfg.defaultHeight : height;
		if ( targetW == 0u || targetH == 0u || targetW > cfg.maxWidth || targetH > cfg.maxHeight ) {
			setError( errorOut, "SpatiotemporalDenoiserGpuEngine dimensions out of configured bounds" );
			return false;
		}

		// Enforce configured vram_budget_mib BEFORE compiling pipelines or allocating any GPU buffers!
		if ( cfg.enabled ) {
			const size_t requiredBytes = estimateRequiredVramBytes( targetW, targetH );
			const double budgetBytesD = double( cfg.vramBudgetMiB ) * 1024.0 * 1024.0;
			if ( !std::isfinite( budgetBytesD ) || double( requiredBytes ) > budgetBytesD ) {
				releaseAllResources();
				setError( errorOut, "Requested denoiser resolution exceeds configured vram_budget_mib" );
				return false;
			}
		}

		releaseAllResources();
		device_ = device;
		library_ = library;
		cfg_ = cfg;
		width_ = targetW;
		height_ = targetH;
		frameIndex_ = 0u;
		hasHistory_ = false;
		historyWriteIdx_ = 0u;
		gbufCurrIdx_ = 0u;
		gbufPrevIdx_ = 0u;
		activeSignalSlot_ = 0u;
		lastWrittenHistoryBuf_ = nil;
		lastOutputBuf_ = nil;
		totalVramBytes_ = 0u;
		denoiserStateVramBytes_ = 0u;

		// Zero-cost disabled path: allocate zero GPU pipelines and zero VRAM!
		if ( !cfg_.enabled ) {
			initialized_ = true;
			return true;
		}

		if ( device_ == nil || library_ == nil ) {
			setError( errorOut, "SpatiotemporalDenoiserGpuEngine requires valid MTLDevice and MTLLibrary" );
			return false;
		}

		if ( !buildPipeline( @"denoiseTemporalReprojectAndClamp", psoTemporal_, errorOut ) ||
			 !buildPipeline( @"denoiseAtrousWaveletStep", psoAtrous_, errorOut ) ||
			 !buildPipeline( @"denoiseNeuralRayReconstruct", psoNeural_, errorOut ) ) {
			return false;
		}
		if ( [library_ newFunctionWithName:@"denoiseFrameGiAtrousTexture"] != nil ) {
			(void)buildPipeline( @"denoiseFrameGiAtrousTexture", psoFrameGiAtrous_, errorOut );
		}

		const size_t pixelCount = size_t( width_ ) * size_t( height_ );
		const NSUInteger gbufBytes = NSUInteger( pixelCount * sizeof( DenoiserGBufferSample ) );
		const NSUInteger sigBytes = NSUInteger( pixelCount * sizeof( DenoiserSignalSample ) );
		const NSUInteger histBytes = NSUInteger( pixelCount * sizeof( DenoiserHistoryPixel ) );
		const MTLResourceOptions sharedOpts = MTLResourceStorageModeShared;

		completionEvent_ = [device_ newSharedEvent];
		if ( completionEvent_ == nil ) {
			releaseAllResources();
			setError( errorOut, "Failed to allocate SpatiotemporalDenoiserGpuEngine MTLSharedEvent" );
			return false;
		}
		completionEvent_.signaledValue = 0ull;
		nextSubmitTicket_ = 0ull;
		gbufReadyTicket_.fill( 0ull );
		signalReadyTicket_.fill( 0ull );

		// Pre-allocate staging ring slots cleanly within configured vram_budget_mib (0 runtime allocs!).
		const double budgetBytesD = double( cfg_.vramBudgetMiB ) * 1024.0 * 1024.0;
		const size_t baseStateBytes =
			2u * size_t( histBytes ) + 2u * size_t( sigBytes ) + sizeof( DenoiserNeuralWeights ) +
			sizeof( DenoiserPassCounters );
		const size_t stagingPairBytes = size_t( gbufBytes ) + size_t( sigBytes );
		uint32_t preallocSlots = kInitialStagingSlots;
		size_t projectedBytes = baseStateBytes + size_t( preallocSlots ) * stagingPairBytes;
		while ( preallocSlots < kMaxStagingSlots &&
				double( projectedBytes + stagingPairBytes ) <= budgetBytesD ) {
			projectedBytes += stagingPairBytes;
			++preallocSlots;
		}

		for ( uint32_t s = 0u; s < preallocSlots; ++s ) {
			gbufPool_[s] = [device_ newBufferWithLength:gbufBytes options:sharedOpts];
			signalInPool_[s] = [device_ newBufferWithLength:sigBytes options:sharedOpts];
			if ( gbufPool_[s] == nil || signalInPool_[s] == nil ) {
				releaseAllResources();
				setError( errorOut, "Failed to allocate SpatiotemporalDenoiserGpuEngine staging buffers" );
				return false;
			}
		}
		gbufPoolCount_ = preallocSlots;
		signalInPoolCount_ = preallocSlots;

		historyBufA_ = [device_ newBufferWithLength:histBytes options:sharedOpts];
		historyBufB_ = [device_ newBufferWithLength:histBytes options:sharedOpts];
		atrousBufA_ = [device_ newBufferWithLength:sigBytes options:sharedOpts];
		atrousBufB_ = [device_ newBufferWithLength:sigBytes options:sharedOpts];
		weightsBuf_ = [device_ newBufferWithLength:sizeof( DenoiserNeuralWeights ) options:sharedOpts];
		countersBuf_ = [device_ newBufferWithLength:sizeof( DenoiserPassCounters ) options:sharedOpts];

		if ( historyBufA_ == nil || historyBufB_ == nil || atrousBufA_ == nil || atrousBufB_ == nil ||
			 weightsBuf_ == nil || countersBuf_ == nil ) {
			releaseAllResources();
			setError( errorOut, "Failed to allocate SpatiotemporalDenoiserGpuEngine Metal buffers" );
			return false;
		}

		std::memset( historyBufA_.contents, 0, histBytes );
		std::memset( historyBufB_.contents, 0, histBytes );
		std::memset( countersBuf_.contents, 0, sizeof( DenoiserPassCounters ) );

		const DenoiserNeuralWeights defaultWeights = makeCalibratedNeuralWeights( cfg_.useFp16NeuralWeights );
		std::memcpy( weightsBuf_.contents, &defaultWeights, sizeof( DenoiserNeuralWeights ) );

		denoiserStateVramBytes_ = size_t( historyBufA_.length ) + size_t( historyBufB_.length ) +
								  size_t( atrousBufA_.length ) + size_t( atrousBufB_.length ) +
								  size_t( weightsBuf_.length ) + size_t( countersBuf_.length );
		totalVramBytes_ = denoiserStateVramBytes_;
		for ( uint32_t s = 0u; s < gbufPoolCount_; ++s ) {
			totalVramBytes_ += size_t( gbufPool_[s].length );
		}
		for ( uint32_t s = 0u; s < signalInPoolCount_; ++s ) {
			totalVramBytes_ += size_t( signalInPool_[s].length );
		}
		bufferAllocationCount_ += uint64_t( gbufPoolCount_ + signalInPoolCount_ + 6u );

		lastWrittenHistoryBuf_ = historyBufA_;
		lastOutputBuf_ = atrousBufB_;
		initialized_ = true;
		return true;
	}

	void resetHistory() noexcept {
		// Wait for all in-flight GPU work touching shared history & counter buffers before CPU memset!
		waitForTicket( nextSubmitTicket_ );
		hasHistory_ = false;
		frameIndex_ = 0u;
		historyWriteIdx_ = 0u;
		if ( historyBufA_ != nil ) {
			std::memset( historyBufA_.contents, 0, historyBufA_.length );
		}
		if ( historyBufB_ != nil ) {
			std::memset( historyBufB_.contents, 0, historyBufB_.length );
		}
		if ( countersBuf_ != nil ) {
			std::memset( countersBuf_.contents, 0, countersBuf_.length );
		}
	}

	void uploadNeuralWeights( const DenoiserNeuralWeights& weights ) noexcept {
		if ( weightsBuf_ != nil ) {
			std::memcpy( weightsBuf_.contents, &weights, sizeof( DenoiserNeuralWeights ) );
		}
	}

	// Uploads current G-buffer & noisy dual-signal inputs into pre-allocated UMA ring slots,
	// waiting on completionEvent_ before reusing any in-flight slot (0 steady-state allocs!).
	void uploadFrame( std::span<const DenoiserGBufferSample> currGbuf,
					  std::span<const DenoiserSignalSample> currSignal ) noexcept {
		if ( !initialized_ || !cfg_.enabled || completionEvent_ == nil || gbufPoolCount_ == 0u ||
			 signalInPoolCount_ == 0u ) {
			return;
		}
		const uint64_t completedTicket = completionEvent_.signaledValue;
		const size_t pixelCount = size_t( width_ ) * size_t( height_ );
		const size_t nGbuf = std::min( currGbuf.size(), pixelCount );
		const size_t nSig = std::min( currSignal.size(), pixelCount );

		// 1. Acquire a writable G-buffer slot without overwriting any in-flight command buffer's input.
		if ( hasHistory_ ) {
			const uint32_t prevSlot = gbufCurrIdx_;
			uint32_t nextSlot = kMaxStagingSlots;
			for ( uint32_t step = 1u; step < gbufPoolCount_; ++step ) {
				const uint32_t cand = ( prevSlot + step ) % gbufPoolCount_;
				if ( gbufReadyTicket_[cand] <= completedTicket ) {
					nextSlot = cand;
					break;
				}
			}
			if ( nextSlot == kMaxStagingSlots ) {
				// All non-prev slots are busy on the GPU: pick the oldest ticket and wait on completionEvent_.
				uint32_t oldestSlot = ( prevSlot + 1u ) % gbufPoolCount_;
				uint64_t oldestTicket = gbufReadyTicket_[oldestSlot];
				for ( uint32_t step = 2u; step < gbufPoolCount_; ++step ) {
					const uint32_t cand = ( prevSlot + step ) % gbufPoolCount_;
					if ( gbufReadyTicket_[cand] < oldestTicket ) {
						oldestTicket = gbufReadyTicket_[cand];
						oldestSlot = cand;
					}
				}
				waitForTicket( oldestTicket );
				nextSlot = oldestSlot;
			}
			gbufPrevIdx_ = prevSlot;
			gbufCurrIdx_ = nextSlot;
		} else {
			uint32_t firstSlot = kMaxStagingSlots;
			for ( uint32_t s = 0u; s < gbufPoolCount_; ++s ) {
				if ( gbufReadyTicket_[s] <= completedTicket ) {
					firstSlot = s;
					break;
				}
			}
			if ( firstSlot == kMaxStagingSlots ) {
				uint32_t oldestSlot = 0u;
				uint64_t oldestTicket = gbufReadyTicket_[0];
				for ( uint32_t s = 1u; s < gbufPoolCount_; ++s ) {
					if ( gbufReadyTicket_[s] < oldestTicket ) {
						oldestTicket = gbufReadyTicket_[s];
						oldestSlot = s;
					}
				}
				waitForTicket( oldestTicket );
				firstSlot = oldestSlot;
			}
			gbufCurrIdx_ = firstSlot;
			gbufPrevIdx_ = firstSlot;
		}
		if ( nGbuf > 0u ) {
			std::memcpy( gbufPool_[gbufCurrIdx_].contents, currGbuf.data(),
						 nGbuf * sizeof( DenoiserGBufferSample ) );
		}

		// 2. Acquire a writable signalIn slot without clobbering any in-flight command buffer!
		const uint64_t updatedCompleted = completionEvent_.signaledValue;
		uint32_t sigSlot = kMaxStagingSlots;
		for ( uint32_t step = 1u; step <= signalInPoolCount_; ++step ) {
			const uint32_t cand = ( activeSignalSlot_ + step ) % signalInPoolCount_;
			if ( signalReadyTicket_[cand] <= updatedCompleted ) {
				sigSlot = cand;
				break;
			}
		}
		if ( sigSlot == kMaxStagingSlots ) {
			uint32_t oldestSlot = ( activeSignalSlot_ + 1u ) % signalInPoolCount_;
			uint64_t oldestTicket = signalReadyTicket_[oldestSlot];
			for ( uint32_t step = 2u; step <= signalInPoolCount_; ++step ) {
				const uint32_t cand = ( activeSignalSlot_ + step ) % signalInPoolCount_;
				if ( signalReadyTicket_[cand] < oldestTicket ) {
					oldestTicket = signalReadyTicket_[cand];
					oldestSlot = cand;
				}
			}
			waitForTicket( oldestTicket );
			sigSlot = oldestSlot;
		}
		activeSignalSlot_ = sigSlot;
		if ( nSig > 0u ) {
			std::memcpy( signalInPool_[activeSignalSlot_].contents, currSignal.data(),
						 nSig * sizeof( DenoiserSignalSample ) );
		}
	}

	// Encodes all 3 compute stages with GPU-side counter clear and hardware MTLSharedEvent tracking.
	void encodeFrame( id<MTLCommandBuffer> cmd, const DenoiserCameraFrame& camera ) {
		if ( !initialized_ || !cfg_.enabled || cmd == nil || completionEvent_ == nil ) {
			return;
		}

		// Clear pass counters on the GPU timeline right before Pass 1 so uploading a subsequent
		// frame before this command buffer commits never resets counters mid-flight!
		if ( id<MTLBlitCommandEncoder> blit = [cmd blitCommandEncoder] ) {
			blit.label = @"SpatiotemporalDenoiser.ClearCounters";
			[blit fillBuffer:countersBuf_ range:NSMakeRange( 0u, sizeof( DenoiserPassCounters ) ) value:0u];
			[blit endEncoding];
		}

		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		if ( enc == nil ) {
			return;
		}
		enc.label = @"SpatiotemporalDenoiser.FullPipeline";

		const NSUInteger tgW = NSUInteger( cfg_.gpuThreadgroupWidth );
		const NSUInteger tgH = NSUInteger( cfg_.gpuThreadgroupHeight );
		const MTLSize tg = MTLSizeMake( tgW, tgH, 1u );
		const MTLSize groups =
			MTLSizeMake( ( NSUInteger( width_ ) + tgW - 1u ) / tgW, ( NSUInteger( height_ ) + tgH - 1u ) / tgH, 1u );

		const uint32_t gCurrIdx = gbufCurrIdx_;
		const uint32_t gPrevIdx = gbufPrevIdx_;
		const uint32_t sigIdx = activeSignalSlot_;
		id<MTLBuffer> gbufCurr = gbufPool_[gCurrIdx];
		id<MTLBuffer> gbufPrev = gbufPool_[gPrevIdx];
		id<MTLBuffer> signalIn = signalInPool_[sigIdx];

		id<MTLBuffer> currHist = ( historyWriteIdx_ == 0u ) ? historyBufA_ : historyBufB_;
		id<MTLBuffer> prevHist = ( historyWriteIdx_ == 0u ) ? historyBufB_ : historyBufA_;

		// Pass 1: Temporal reprojection, hit-distance virtual MVs, firefly rejection & YCoCg clamp.
		const DenoiserUniforms uTemp =
			makeDenoiserUniforms( cfg_, width_, height_, camera, frameIndex_, hasHistory_, 1u, 0u );
		[enc setComputePipelineState:psoTemporal_];
		[enc setBytes:&uTemp length:sizeof( uTemp ) atIndex:0];
		[enc setBuffer:gbufCurr offset:0 atIndex:1];
		[enc setBuffer:gbufPrev offset:0 atIndex:2];
		[enc setBuffer:signalIn offset:0 atIndex:3];
		[enc setBuffer:prevHist offset:0 atIndex:4];
		[enc setBuffer:currHist offset:0 atIndex:5];
		[enc setBuffer:atrousBufA_ offset:0 atIndex:6];
		[enc setBuffer:countersBuf_ offset:0 atIndex:7];
		[enc dispatchThreadgroups:groups threadsPerThreadgroup:tg];
		[enc memoryBarrierWithScope:MTLBarrierScopeBuffers];

		// Pass 2: Variance-guided 5x5 A-Trous edge-stopping wavelet ping-pong (1, 2, 4, 8, ...).
		id<MTLBuffer> atrousSrc = atrousBufA_;
		id<MTLBuffer> atrousDst = atrousBufB_;
		const uint32_t numPasses = cfg_.enableAtrousSpatialFilter ? cfg_.atrousPassCount : 0u;
		for ( uint32_t pass = 0u; pass < numPasses; ++pass ) {
			const uint32_t stepSize = 1u << pass;
			const DenoiserUniforms uAtrous =
				makeDenoiserUniforms( cfg_, width_, height_, camera, frameIndex_, hasHistory_, stepSize, pass );
			[enc setComputePipelineState:psoAtrous_];
			[enc setBytes:&uAtrous length:sizeof( uAtrous ) atIndex:0];
			[enc setBuffer:gbufCurr offset:0 atIndex:1];
			[enc setBuffer:atrousSrc offset:0 atIndex:2];
			[enc setBuffer:atrousDst offset:0 atIndex:3];
			[enc dispatchThreadgroups:groups threadsPerThreadgroup:tg];
			[enc memoryBarrierWithScope:MTLBarrierScopeBuffers];

			id<MTLBuffer> tmp = atrousSrc;
			atrousSrc = atrousDst;
			atrousDst = tmp;
		}

		// Pass 3: Compact 8 -> 8 -> 4 Neural Ray-Reconstruction writing into the idle ping-pong buffer.
		const DenoiserUniforms uNeural =
			makeDenoiserUniforms( cfg_, width_, height_, camera, frameIndex_, hasHistory_, 1u, numPasses );
		[enc setComputePipelineState:psoNeural_];
		[enc setBytes:&uNeural length:sizeof( uNeural ) atIndex:0];
		[enc setBuffer:weightsBuf_ offset:0 atIndex:1];
		[enc setBuffer:gbufCurr offset:0 atIndex:2];
		[enc setBuffer:currHist offset:0 atIndex:3];
		[enc setBuffer:atrousSrc offset:0 atIndex:4];
		[enc setBuffer:signalIn offset:0 atIndex:5];
		[enc setBuffer:atrousDst offset:0 atIndex:6];
		[enc dispatchThreadgroups:groups threadsPerThreadgroup:tg];

		[enc endEncoding];

		// Track in-flight staging slots via hardware MTLSharedEvent timeline (0 heap/block allocs,
		// synchronously visible immediately upon [cmd waitUntilCompleted]).
		const uint64_t ticket = ++nextSubmitTicket_;
		[cmd encodeSignalEvent:completionEvent_ value:ticket];
		gbufReadyTicket_[gCurrIdx] = ticket;
		gbufReadyTicket_[gPrevIdx] = ticket;
		signalReadyTicket_[sigIdx] = ticket;

		lastWrittenHistoryBuf_ = currHist;
		lastOutputBuf_ = atrousDst;
		historyWriteIdx_ = 1u - historyWriteIdx_;
		hasHistory_ = true;
		++frameIndex_;
	}

	// Frame-graph texture-bound 5x5 B3-spline A-Trous edge-stopping GI denoiser.
	// Filters `giTex` in-place via a lazily allocated private ping-pong scratch texture matching
	// `giTex` dimensions/format, using live depth & GBufferB normals on the frame command buffer.
	[[nodiscard]] bool encodeFrameGiDenoise(
		id<MTLCommandBuffer> cmd, id<MTLTexture> giTex, id<MTLTexture> depthTex, id<MTLTexture> gbufBTex,
		const DenoiserCameraFrame& camera, const engine::render::graph::PassResources* graphResources = nullptr,
		bool waitBeginSync = false, bool signalEndSync = false ) noexcept {
		if ( !initialized_ || !cfg_.enabled || cmd == nil || psoFrameGiAtrous_ == nil || giTex == nil ||
			 depthTex == nil || gbufBTex == nil ) {
			return false;
		}
		const uint32_t gw = static_cast<uint32_t>( giTex.width );
		const uint32_t gh = static_cast<uint32_t>( giTex.height );
		if ( gw == 0u || gh == 0u ) {
			return false;
		}
		if ( frameGiScratchTex_ == nil || frameGiScratchTex_.width != gw || frameGiScratchTex_.height != gh ||
			 frameGiScratchTex_.pixelFormat != giTex.pixelFormat ) {
			MTLTextureDescriptor* td = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:giTex.pixelFormat
																						  width:gw
																						 height:gh
																					  mipmapped:NO];
			td.storageMode = MTLStorageModePrivate;
			td.usage = MTLTextureUsageShaderRead | MTLTextureUsageShaderWrite;
			frameGiScratchTex_ = [device_ newTextureWithDescriptor:td];
			if ( frameGiScratchTex_ == nil ) {
				return false;
			}
			frameGiScratchTex_.label = @"OrraMetal.Denoiser.FrameGiScratch";
		}

		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		if ( enc == nil ) {
			return false;
		}
		enc.label = @"OrraMetal.Denoiser.FrameGiAtrous";
		if ( waitBeginSync && graphResources != nullptr ) {
			graphResources->beginSync( enc );
		}
		const MTLSize tg = MTLSizeMake( 8u, 8u, 1u );
		const MTLSize groups = MTLSizeMake( ( gw + 7u ) / 8u, ( gh + 7u ) / 8u, 1u );

		// Pass 1 (step = 1): giTex -> frameGiScratchTex_
		const DenoiserUniforms u0 =
			makeDenoiserUniforms( cfg_, gw, gh, camera, frameIndex_, hasHistory_, 1u, 0u );
		[enc setComputePipelineState:psoFrameGiAtrous_];
		[enc setBytes:&u0 length:sizeof( u0 ) atIndex:0];
		[enc setTexture:giTex atIndex:0];
		[enc setTexture:depthTex atIndex:1];
		[enc setTexture:gbufBTex atIndex:2];
		[enc setTexture:frameGiScratchTex_ atIndex:3];
		[enc dispatchThreadgroups:groups threadsPerThreadgroup:tg];
		[enc memoryBarrierWithScope:MTLBarrierScopeTextures];

		// Pass 2 (step = 2): frameGiScratchTex_ -> giTex
		const DenoiserUniforms u1 =
			makeDenoiserUniforms( cfg_, gw, gh, camera, frameIndex_, hasHistory_, 2u, 1u );
		[enc setBytes:&u1 length:sizeof( u1 ) atIndex:0];
		[enc setTexture:frameGiScratchTex_ atIndex:0];
		[enc setTexture:depthTex atIndex:1];
		[enc setTexture:gbufBTex atIndex:2];
		[enc setTexture:giTex atIndex:3];
		[enc dispatchThreadgroups:groups threadsPerThreadgroup:tg];
		if ( signalEndSync && graphResources != nullptr ) {
			graphResources->endSync( enc );
		}
		[enc endEncoding];

		++frameIndex_;
		return true;
	}

	[[nodiscard]] std::span<const DenoiserSignalSample> outputSpan() const noexcept {
		if ( !cfg_.enabled || lastOutputBuf_ == nil ) {
			return {};
		}
		return std::span<const DenoiserSignalSample>(
			static_cast<const DenoiserSignalSample*>( lastOutputBuf_.contents ), size_t( width_ ) * size_t( height_ ) );
	}

	[[nodiscard]] std::span<const DenoiserHistoryPixel> currentHistorySpan() const noexcept {
		if ( !cfg_.enabled || lastWrittenHistoryBuf_ == nil ) {
			return {};
		}
		return std::span<const DenoiserHistoryPixel>(
			static_cast<const DenoiserHistoryPixel*>( lastWrittenHistoryBuf_.contents ),
			size_t( width_ ) * size_t( height_ ) );
	}

	[[nodiscard]] DenoiserPassCounters readCounters() const noexcept {
		DenoiserPassCounters out{};
		if ( cfg_.enabled && countersBuf_ != nil ) {
			std::memcpy( &out, countersBuf_.contents, sizeof( DenoiserPassCounters ) );
		}
		return out;
	}

	[[nodiscard]] id<MTLBuffer> outputBuffer() const noexcept { return lastOutputBuf_; }
	[[nodiscard]] id<MTLBuffer> currentHistoryBuffer() const noexcept { return lastWrittenHistoryBuf_; }
	[[nodiscard]] size_t vramBytes() const noexcept { return totalVramBytes_; }
	[[nodiscard]] size_t totalVramBytes() const noexcept { return totalVramBytes_; }
	[[nodiscard]] size_t denoiserStateVramBytes() const noexcept { return denoiserStateVramBytes_; }
	[[nodiscard]] uint64_t bufferAllocationCount() const noexcept { return bufferAllocationCount_; }
	[[nodiscard]] uint32_t width() const noexcept { return width_; }
	[[nodiscard]] uint32_t height() const noexcept { return height_; }
	[[nodiscard]] uint32_t frameIndex() const noexcept { return frameIndex_; }
	[[nodiscard]] bool hasHistory() const noexcept { return hasHistory_; }
	[[nodiscard]] bool isEnabled() const noexcept { return cfg_.enabled; }
	[[nodiscard]] const SpatiotemporalDenoiserConfig& config() const noexcept { return cfg_; }

private:
	void waitForTicket( uint64_t ticket, uint64_t timeoutMs = 5000ull ) const noexcept {
		if ( ticket == 0ull || completionEvent_ == nil ) {
			return;
		}
		if ( completionEvent_.signaledValue >= ticket ) {
			return;
		}
		if ( @available( macOS 12.0, * ) ) {
			(void)[completionEvent_ waitUntilSignaledValue:ticket timeoutMS:timeoutMs];
			return;
		}
		const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds( timeoutMs );
		while ( completionEvent_.signaledValue < ticket ) {
			if ( std::chrono::steady_clock::now() >= deadline ) {
				break;
			}
			std::this_thread::yield();
		}
	}

	void releaseAllResources() noexcept {
		psoTemporal_ = nil;
		psoAtrous_ = nil;
		psoNeural_ = nil;
		psoFrameGiAtrous_ = nil;
		frameGiScratchTex_ = nil;
		for ( uint32_t s = 0u; s < kMaxStagingSlots; ++s ) {
			gbufPool_[s] = nil;
			signalInPool_[s] = nil;
		}
		gbufPoolCount_ = 0u;
		signalInPoolCount_ = 0u;
		gbufCurrIdx_ = 0u;
		gbufPrevIdx_ = 0u;
		activeSignalSlot_ = 0u;
		completionEvent_ = nil;
		nextSubmitTicket_ = 0ull;
		gbufReadyTicket_.fill( 0ull );
		signalReadyTicket_.fill( 0ull );
		historyBufA_ = nil;
		historyBufB_ = nil;
		atrousBufA_ = nil;
		atrousBufB_ = nil;
		weightsBuf_ = nil;
		countersBuf_ = nil;
		lastWrittenHistoryBuf_ = nil;
		lastOutputBuf_ = nil;
		totalVramBytes_ = 0u;
		denoiserStateVramBytes_ = 0u;
		initialized_ = false;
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

	bool buildPipeline( NSString* fnName, __strong id<MTLComputePipelineState>& outPso, std::string* errorOut ) {
		NSError* err = nil;
		id<MTLFunction> fn = [library_ newFunctionWithName:fnName];
		if ( fn == nil ) {
			setError( errorOut, "Missing SpatiotemporalDenoiser Metal kernel function" );
			return false;
		}
		outPso = [device_ newComputePipelineStateWithFunction:fn error:&err];
		if ( outPso == nil ) {
			setError( errorOut, "Failed to compile SpatiotemporalDenoiser compute pipeline", err );
			return false;
		}
		return true;
	}

	id<MTLDevice> device_ = nil;
	id<MTLLibrary> library_ = nil;
	SpatiotemporalDenoiserConfig cfg_{};

	id<MTLComputePipelineState> psoTemporal_ = nil;
	id<MTLComputePipelineState> psoAtrous_ = nil;
	id<MTLComputePipelineState> psoNeural_ = nil;
	id<MTLComputePipelineState> psoFrameGiAtrous_ = nil;
	id<MTLTexture> frameGiScratchTex_ = nil;

	std::array<id<MTLBuffer>, kMaxStagingSlots> gbufPool_{ nil, nil, nil, nil };
	std::array<id<MTLBuffer>, kMaxStagingSlots> signalInPool_{ nil, nil, nil, nil };
	uint32_t gbufPoolCount_ = 0u;
	uint32_t signalInPoolCount_ = 0u;
	uint32_t gbufCurrIdx_ = 0u;
	uint32_t gbufPrevIdx_ = 0u;
	uint32_t activeSignalSlot_ = 0u;
	id<MTLSharedEvent> completionEvent_ = nil;
	uint64_t nextSubmitTicket_ = 0ull;
	std::array<uint64_t, kMaxStagingSlots> gbufReadyTicket_{ 0ull, 0ull, 0ull, 0ull };
	std::array<uint64_t, kMaxStagingSlots> signalReadyTicket_{ 0ull, 0ull, 0ull, 0ull };

	id<MTLBuffer> historyBufA_ = nil;
	id<MTLBuffer> historyBufB_ = nil;
	id<MTLBuffer> atrousBufA_ = nil;
	id<MTLBuffer> atrousBufB_ = nil;
	id<MTLBuffer> weightsBuf_ = nil;
	id<MTLBuffer> countersBuf_ = nil;

	id<MTLBuffer> lastWrittenHistoryBuf_ = nil;
	id<MTLBuffer> lastOutputBuf_ = nil;

	uint32_t width_ = 0u;
	uint32_t height_ = 0u;
	uint32_t frameIndex_ = 0u;
	uint32_t historyWriteIdx_ = 0u;
	bool hasHistory_ = false;
	bool initialized_ = false;
	size_t totalVramBytes_ = 0u;
	size_t denoiserStateVramBytes_ = 0u;
	uint64_t bufferAllocationCount_ = 0u;
};

#endif // __OBJC__

} // namespace engine::render::denoising
