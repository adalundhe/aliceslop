#pragma once
#ifndef ORRA_ENGINE_SHADERS_FRONTIER_SIMDGROUP_NEURAL_BRDF_AND_RELIGHTABLE_4DGS_HPP
#define ORRA_ENGINE_SHADERS_FRONTIER_SIMDGROUP_NEURAL_BRDF_AND_RELIGHTABLE_4DGS_HPP

// ============================================================================
// OrraShader Wave 4C: SimdgroupNeuralBrdfAndRelightable4Dgs.hpp
//   1. SimdgroupNeuralBrdfEngine:
//      - Apple Silicon Metal 3.1 simdgroup_half8x8 cooperative MLP inference
//        (8 -> 16 -> 16 -> 8, SiLU hidden, physical output mapping)
//      - C++20 FP32 & FP16 reference evaluators + deterministic Adam CPU
//        mini-trainer fitting anisotropic/iridescent BRDFs (< 0.02 RMSE)
//   2. Relightable4DgsShadingEngine:
//      - BRDF-decomposed 4D Gaussian splat dynamic relighting under directional,
//        point & area lights with shadow occlusion, GGX specular, wet-film
//        Fresnel darkening & coat boost, decay modulation, and wrap SSS
//   3. GpuDifferentiableLookdevFitter:
//      - Exact analytical reverse-mode adjoint per pixel + deterministic
//        threadgroup reduction + live GPU/CPU Adam optimization (< 200 ms,
//        > 95% MSE reduction in <= 60 iterations)
//
// Compiles cleanly under pure C++20 (-std=c++20 -Wall -Wextra -Werror) AND
// Objective-C++ (-x objective-c++ -std=c++20 -fobjc-arc -Wall -Wextra -Werror).
// 100% Engine-generic: zero game-domain includes, symbols, or literals.
// ============================================================================

#include "Engine/Core/Config.hpp"
#include "Engine/Shaders/Frontier/SimdgroupNeuralBrdfAndRelightable4Dgs.h"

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
#include <utility>
#include <vector>

#ifdef __OBJC__
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#endif

namespace engine::shaders::frontier {

inline constexpr std::string_view kSimdgroupBrdf4DgsConfigModulePath =
	"Shaders/Frontier/simdgroup_neural_brdf_and_relightable4_dgs";
inline constexpr std::string_view kSimdgroupBrdf4DgsEngineConfigKey =
	"Engine/Shaders/Frontier/simdgroup_neural_brdf_and_relightable4_dgs";

// ============================================================================
// Strict Engine JSON Configuration (Zero Hard-Coded Policy Limits)
// ============================================================================

struct SimdgroupNeuralBrdfAndRelightable4DgsConfig {
	bool enabled = true;
	uint32_t maxNeuralBrdfSamples = 4096u;
	float neuralBrdfFp16ParityTolerance = 0.002f;
	float neuralBrdfTargetRmse = 0.02f;
	uint32_t neuralBrdfTrainEpochs = 320u;
	float neuralBrdfTrainLr = 0.015f;

	uint32_t maxRelightable4DgsSplats = 16384u;
	uint32_t maxDynamicLights = 16u;
	float relightParityTolerance = 0.0001f;
	float defaultWetnessScale = 1.0f;
	float defaultDecayScale = 1.0f;
	float defaultResidualShWeight = 0.15f;

	uint32_t lookdevMaxSwatchPixels = 4096u;
	uint32_t lookdevMaxIterations = 60u;
	float lookdevLearningRate = 0.055f;
	float lookdevLrDecayPerIter = 0.025f;
	float lookdevAdamBeta1 = 0.85f;
	float lookdevAdamBeta2 = 0.99f;
	float lookdevAdamEps = 1.0e-8f;
	float lookdevTargetMse = 1.0e-6f;
	float lookdevMinMseReduction = 0.95f;
	float lookdevTimeBudgetMs = 200.0f;

	[[nodiscard]] bool operator==( const SimdgroupNeuralBrdfAndRelightable4DgsConfig& ) const noexcept = default;

	[[nodiscard]] static engine::core::ConfigResult<SimdgroupNeuralBrdfAndRelightable4DgsConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		SimdgroupNeuralBrdfAndRelightable4DgsConfig cfg{};
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );

		cfg.enabled = r.requireBool( "enabled" );
		cfg.maxNeuralBrdfSamples = r.requireUintAtLeast( "max_neural_brdf_samples", 8u, 1048576u );
		cfg.neuralBrdfFp16ParityTolerance =
			r.requireFloat( "neural_brdf_fp16_parity_tolerance", 1.0e-5f, 0.1f );
		cfg.neuralBrdfTargetRmse = r.requireFloat( "neural_brdf_target_rmse", 1.0e-4f, 0.25f );
		cfg.neuralBrdfTrainEpochs = r.requireUint( "neural_brdf_train_epochs", 10u, 5000u );
		cfg.neuralBrdfTrainLr = r.requireFloat( "neural_brdf_train_lr", 1.0e-4f, 0.5f );

		cfg.maxRelightable4DgsSplats = r.requireUintAtLeast( "max_relightable_4dgs_splats", 1u, 16777216u );
		cfg.maxDynamicLights = r.requireUint( "max_dynamic_lights", 1u, kMaxRelightDynamicLights );
		cfg.relightParityTolerance = r.requireFloat( "relight_parity_tolerance", 1.0e-6f, 0.05f );
		cfg.defaultWetnessScale = r.requireFloat( "default_wetness_scale", 0.0f, 4.0f );
		cfg.defaultDecayScale = r.requireFloat( "default_decay_scale", 0.0f, 4.0f );
		cfg.defaultResidualShWeight = r.requireFloat( "default_residual_sh_weight", 0.0f, 1.0f );

		cfg.lookdevMaxSwatchPixels = r.requireUintAtLeast( "lookdev_max_swatch_pixels", 16u, 1048576u );
		cfg.lookdevMaxIterations = r.requireUint( "lookdev_max_iterations", 1u, 500u );
		cfg.lookdevLearningRate = r.requireFloat( "lookdev_learning_rate", 1.0e-4f, 0.5f );
		cfg.lookdevLrDecayPerIter = r.requireFloat( "lookdev_lr_decay_per_iter", 0.0f, 1.0f );
		cfg.lookdevAdamBeta1 = r.requireFloat( "lookdev_adam_beta1", 0.0f, 0.999f );
		cfg.lookdevAdamBeta2 = r.requireFloat( "lookdev_adam_beta2", 0.0f, 0.9999f );
		cfg.lookdevAdamEps = r.requireFloat( "lookdev_adam_eps", 1.0e-10f, 1.0e-2f );
		cfg.lookdevTargetMse = r.requireFloat( "lookdev_target_mse", 1.0e-9f, 0.1f );
		cfg.lookdevMinMseReduction = r.requireFloat( "lookdev_min_mse_reduction", 0.5f, 0.9999f );
		cfg.lookdevTimeBudgetMs = r.requireFloat( "lookdev_time_budget_ms", 1.0f, 10000.0f );

		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<SimdgroupNeuralBrdfAndRelightable4DgsConfig>( std::move( st ).error() );
		}
		return engine::core::configOk<SimdgroupNeuralBrdfAndRelightable4DgsConfig>( cfg );
	}

	[[nodiscard]] static engine::core::ConfigResult<const SimdgroupNeuralBrdfAndRelightable4DgsConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<SimdgroupNeuralBrdfAndRelightable4DgsConfig>(
			kSimdgroupBrdf4DgsConfigModulePath );
	}
};

namespace detail {

[[nodiscard]] inline uint32_t nextDetU32( uint32_t& state ) noexcept {
	uint32_t z = ( state += 0x9E3779B9u );
	z = ( z ^ ( z >> 16u ) ) * 0x85EBCA6Bu;
	z = ( z ^ ( z >> 13u ) ) * 0xC2B2AE35u;
	return z ^ ( z >> 16u );
}

[[nodiscard]] inline float nextDetUnit01( uint32_t& state ) noexcept {
	return static_cast<float>( nextDetU32( state ) >> 8u ) * ( 1.0f / 16777216.0f );
}

[[nodiscard]] inline float nextDetSigned( uint32_t& state ) noexcept {
	return nextDetUnit01( state ) * 2.0f - 1.0f;
}

inline void setErrorMessage( std::string* out, const std::string& msg ) {
	if ( out != nullptr ) {
		*out = msg;
	}
}

} // namespace detail

// ============================================================================
// Pillar 1: SimdgroupNeuralBrdfEngine
//   - Apple Silicon Metal 3.1 simdgroup_half8x8 cooperative MLP evaluator
//   - Zero-alloc C++20 FP32 & FP16 reference evaluators
//   - Deterministic C++20 Adam mini-trainer for anisotropic/iridescent BRDFs
// ============================================================================

struct BrdfTrainingReport {
	float initialRmse = 0.0f;
	float finalFp32Rmse = 0.0f;
	float finalFp16Rmse = 0.0f;
	uint32_t epochsRun = 0u;
	double elapsedMs = 0.0;
};

class SimdgroupNeuralBrdfEngine {
public:
	SimdgroupNeuralBrdfEngine() = default;

	bool initialize( const SimdgroupNeuralBrdfAndRelightable4DgsConfig& cfg ) {
		shutdown();
		cfg_ = cfg;
		if ( !cfg_.enabled ) {
			return true;
		}
		cpuScratchOut_.assign( cfg_.maxNeuralBrdfSamples, NeuralBrdfSampleOutput{} );
		initialized_ = true;
		return true;
	}

#ifdef __OBJC__
	bool initializeGpu( id<MTLDevice> dev, id<MTLLibrary> lib,
						const SimdgroupNeuralBrdfAndRelightable4DgsConfig& cfg,
						std::string* errorOut = nullptr ) {
		shutdown();
		cfg_ = cfg;
		if ( !cfg_.enabled ) {
			return true;
		}
		if ( dev == nil || lib == nil ) {
			detail::setErrorMessage( errorOut, "SimdgroupNeuralBrdfEngine requires valid MTLDevice and MTLLibrary" );
			return false;
		}

		id<MTLFunction> fn = [lib newFunctionWithName:@"evalSimdgroupNeuralBrdfKernel"];
		if ( fn == nil ) {
			detail::setErrorMessage( errorOut, "Missing Metal kernel: evalSimdgroupNeuralBrdfKernel" );
			return false;
		}
		NSError* err = nil;
		psoEval_ = [dev newComputePipelineStateWithFunction:fn error:&err];
		if ( psoEval_ == nil ) {
			detail::setErrorMessage( errorOut, std::string( "Pipeline creation failed: " ) +
												   ( err ? err.localizedDescription.UTF8String : "unknown" ) );
			return false;
		}
		if ( psoEval_.maxTotalThreadsPerThreadgroup <
			 static_cast<NSUInteger>( kNeuralBrdfSimdGroupsPerTg * kNeuralBrdfSimdWidth ) ) {
			detail::setErrorMessage( errorOut, "evalSimdgroupNeuralBrdfKernel requires >= 128 threads/threadgroup" );
			shutdown();
			return false;
		}

		device_ = dev;
		auto allocShared = [&]( size_t bytes ) -> id<MTLBuffer> {
			const size_t sz = std::max<size_t>( bytes, 16u );
			id<MTLBuffer> b = [device_ newBufferWithLength:sz options:MTLResourceStorageModeShared];
			if ( b != nil ) {
				gpuAllocatedBytes_ += sz;
			}
			return b;
		};

		weightsBuf_ = allocShared( sizeof( NeuralBrdfMlpWeights ) );
		inputsBuf_ = allocShared( size_t( cfg_.maxNeuralBrdfSamples ) * sizeof( NeuralBrdfSampleInput ) );
		outputsBuf_ = allocShared( size_t( cfg_.maxNeuralBrdfSamples ) * sizeof( NeuralBrdfSampleOutput ) );
		if ( weightsBuf_ == nil || inputsBuf_ == nil || outputsBuf_ == nil ) {
			detail::setErrorMessage( errorOut, "Failed allocating SimdgroupNeuralBrdfEngine Metal buffers" );
			shutdown();
			return false;
		}

		std::memset( weightsBuf_.contents, 0, sizeof( NeuralBrdfMlpWeights ) );
		std::memset( inputsBuf_.contents, 0, size_t( cfg_.maxNeuralBrdfSamples ) * sizeof( NeuralBrdfSampleInput ) );
		std::memset( outputsBuf_.contents, 0, size_t( cfg_.maxNeuralBrdfSamples ) * sizeof( NeuralBrdfSampleOutput ) );

		cpuScratchOut_.assign( cfg_.maxNeuralBrdfSamples, NeuralBrdfSampleOutput{} );
		initialized_ = true;
		gpuReady_ = true;
		return true;
	}
#endif

	void shutdown() noexcept {
		cpuScratchOut_.clear();
		cpuScratchOut_.shrink_to_fit();
		initialized_ = false;
#ifdef __OBJC__
		device_ = nil;
		psoEval_ = nil;
		weightsBuf_ = nil;
		inputsBuf_ = nil;
		outputsBuf_ = nil;
		gpuAllocatedBytes_ = 0u;
		uploadedSampleCount_ = 0u;
		truncatedSampleUploadCount_ = 0u;
		truncatedSampleElementCount_ = 0u;
		truncatedDispatchCount_ = 0u;
		gpuReady_ = false;
#endif
	}

	[[nodiscard]] bool isEnabled() const noexcept { return initialized_ && cfg_.enabled; }
	[[nodiscard]] const SimdgroupNeuralBrdfAndRelightable4DgsConfig& config() const noexcept { return cfg_; }
	[[nodiscard]] size_t cpuAllocatedBytes() const noexcept {
		return cpuScratchOut_.capacity() * sizeof( NeuralBrdfSampleOutput );
	}
	[[nodiscard]] std::span<NeuralBrdfSampleOutput> cpuScratchOutputs( uint32_t count ) noexcept {
		return std::span<NeuralBrdfSampleOutput>(
			cpuScratchOut_.data(), std::min<size_t>( count, cpuScratchOut_.size() ) );
	}

	static void packWeightsFp16( const float w0[kNeuralBrdfW0Count], const float b0[kNeuralBrdfB0Count],
								 const float w1[kNeuralBrdfW1Count], const float b1[kNeuralBrdfB1Count],
								 const float w2[kNeuralBrdfW2Count], const float b2[kNeuralBrdfB2Count],
								 float outputScale, uint32_t materialClassId,
								 NeuralBrdfMlpWeights& outWeights ) noexcept {
		for ( uint32_t i = 0u; i < kNeuralBrdfW0Count; ++i ) {
			outWeights.w0[i] = sf4cFloatToHalfBits( w0[i] );
		}
		for ( uint32_t i = 0u; i < kNeuralBrdfB0Count; ++i ) {
			outWeights.b0[i] = sf4cFloatToHalfBits( b0[i] );
		}
		for ( uint32_t i = 0u; i < kNeuralBrdfW1Count; ++i ) {
			outWeights.w1[i] = sf4cFloatToHalfBits( w1[i] );
		}
		for ( uint32_t i = 0u; i < kNeuralBrdfB1Count; ++i ) {
			outWeights.b1[i] = sf4cFloatToHalfBits( b1[i] );
		}
		for ( uint32_t i = 0u; i < kNeuralBrdfW2Count; ++i ) {
			outWeights.w2[i] = sf4cFloatToHalfBits( w2[i] );
		}
		for ( uint32_t i = 0u; i < kNeuralBrdfB2Count; ++i ) {
			outWeights.b2[i] = sf4cFloatToHalfBits( b2[i] );
		}
		outWeights.version = 1u;
		outWeights.materialClassId = materialClassId;
		outWeights.outputScale = ( std::isfinite( outputScale ) && outputScale > 0.0f ) ? outputScale : 1.0f;
		outWeights.flags = 0u;
	}

	// Exact FP32 CPU reference evaluating quantized FP16 weights in full FP32 arithmetic.
	[[nodiscard]] static NeuralBrdfSampleOutput evaluateSampleFp32( const NeuralBrdfMlpWeights& w,
																	const NeuralBrdfSampleInput& inp ) noexcept {
		ORRA_SF4C_NO_FP_CONTRACT
		const float x[kNeuralBrdfInDim] = {
			inp.cosThetaH, inp.sinThetaH, inp.cosThetaD, inp.cosPhiD,
			inp.latent[0], inp.latent[1], inp.latent[2], inp.latent[3],
		};

		float h0[kNeuralBrdfHiddenDim]{};
		for ( uint32_t o = 0u; o < kNeuralBrdfHiddenDim; ++o ) {
			float acc = sf4cHalfBitsToFloat( w.b0[o] );
			for ( uint32_t k = 0u; k < kNeuralBrdfInDim; ++k ) {
				acc += x[k] * sf4cHalfBitsToFloat( w.w0[k * kNeuralBrdfHiddenDim + o] );
			}
			h0[o] = sf4cSilu( acc );
		}

		float h1[kNeuralBrdfHiddenDim]{};
		for ( uint32_t o = 0u; o < kNeuralBrdfHiddenDim; ++o ) {
			float acc = sf4cHalfBitsToFloat( w.b1[o] );
			for ( uint32_t k = 0u; k < kNeuralBrdfHiddenDim; ++k ) {
				acc += h0[k] * sf4cHalfBitsToFloat( w.w1[k * kNeuralBrdfHiddenDim + o] );
			}
			h1[o] = sf4cSilu( acc );
		}

		const float outScale = ( std::isfinite( w.outputScale ) && w.outputScale > 0.0f ) ? w.outputScale : 1.0f;
		float y[kNeuralBrdfOutDim]{};
		for ( uint32_t o = 0u; o < kNeuralBrdfOutDim; ++o ) {
			float acc = sf4cHalfBitsToFloat( w.b2[o] );
			for ( uint32_t k = 0u; k < kNeuralBrdfHiddenDim; ++k ) {
				acc += h1[k] * sf4cHalfBitsToFloat( w.w2[k * kNeuralBrdfOutDim + o] );
			}
			y[o] = sf4cSigmoid( acc );
		}

		NeuralBrdfSampleOutput out{};
		out.diffuseRgb[0] = y[0];
		out.diffuseRgb[1] = y[1];
		out.diffuseRgb[2] = y[2];
		out.specularRgb[0] = y[3] * outScale;
		out.specularRgb[1] = y[4] * outScale;
		out.specularRgb[2] = y[5] * outScale;
		out.roughness = 0.04f + 0.96f * y[6];
		out.energyScale = y[7];
		return out;
	}

	// Emulates Apple Silicon simdgroup_half8x8 8-wide tile accumulation & FP16 activation staging.
	[[nodiscard]] static NeuralBrdfSampleOutput evaluateSampleFp16( const NeuralBrdfMlpWeights& w,
																	const NeuralBrdfSampleInput& inp ) noexcept {
		ORRA_SF4C_NO_FP_CONTRACT
		const float x[kNeuralBrdfInDim] = {
			sf4cRoundHalfFloat( inp.cosThetaH ), sf4cRoundHalfFloat( inp.sinThetaH ),
			sf4cRoundHalfFloat( inp.cosThetaD ), sf4cRoundHalfFloat( inp.cosPhiD ),
			sf4cRoundHalfFloat( inp.latent[0] ), sf4cRoundHalfFloat( inp.latent[1] ),
			sf4cRoundHalfFloat( inp.latent[2] ), sf4cRoundHalfFloat( inp.latent[3] ),
		};

		float h0[kNeuralBrdfHiddenDim]{};
		for ( uint32_t o = 0u; o < kNeuralBrdfHiddenDim; ++o ) {
			float acc = sf4cHalfBitsToFloat( w.b0[o] );
			for ( uint32_t k = 0u; k < kNeuralBrdfInDim; ++k ) {
				acc = sf4cRoundHalfFloat( acc + sf4cRoundHalfFloat( x[k] * sf4cHalfBitsToFloat(
																			   w.w0[k * kNeuralBrdfHiddenDim + o] ) ) );
			}
			h0[o] = sf4cRoundHalfFloat( sf4cSilu( acc ) );
		}

		float h1[kNeuralBrdfHiddenDim]{};
		for ( uint32_t o = 0u; o < kNeuralBrdfHiddenDim; ++o ) {
			float acc = sf4cHalfBitsToFloat( w.b1[o] );
			for ( uint32_t k = 0u; k < 8u; ++k ) {
				acc = sf4cRoundHalfFloat( acc + sf4cRoundHalfFloat( h0[k] * sf4cHalfBitsToFloat(
																				w.w1[k * kNeuralBrdfHiddenDim + o] ) ) );
			}
			for ( uint32_t k = 8u; k < kNeuralBrdfHiddenDim; ++k ) {
				acc = sf4cRoundHalfFloat( acc + sf4cRoundHalfFloat( h0[k] * sf4cHalfBitsToFloat(
																				w.w1[k * kNeuralBrdfHiddenDim + o] ) ) );
			}
			h1[o] = sf4cRoundHalfFloat( sf4cSilu( acc ) );
		}

		const float outScale = ( std::isfinite( w.outputScale ) && w.outputScale > 0.0f ) ? w.outputScale : 1.0f;
		float y[kNeuralBrdfOutDim]{};
		for ( uint32_t o = 0u; o < kNeuralBrdfOutDim; ++o ) {
			float acc = sf4cHalfBitsToFloat( w.b2[o] );
			for ( uint32_t k = 0u; k < 8u; ++k ) {
				acc = sf4cRoundHalfFloat( acc + sf4cRoundHalfFloat( h1[k] * sf4cHalfBitsToFloat(
																				w.w2[k * kNeuralBrdfOutDim + o] ) ) );
			}
			for ( uint32_t k = 8u; k < kNeuralBrdfHiddenDim; ++k ) {
				acc = sf4cRoundHalfFloat( acc + sf4cRoundHalfFloat( h1[k] * sf4cHalfBitsToFloat(
																				w.w2[k * kNeuralBrdfOutDim + o] ) ) );
			}
			y[o] = sf4cSigmoid( acc );
		}

		NeuralBrdfSampleOutput out{};
		out.diffuseRgb[0] = y[0];
		out.diffuseRgb[1] = y[1];
		out.diffuseRgb[2] = y[2];
		out.specularRgb[0] = y[3] * outScale;
		out.specularRgb[1] = y[4] * outScale;
		out.specularRgb[2] = y[5] * outScale;
		out.roughness = 0.04f + 0.96f * y[6];
		out.energyScale = y[7];
		return out;
	}

	// Zero-allocation batch CPU evaluation (FP32 and FP16 reference paths).
	void evaluateBatchCpuFp32( const NeuralBrdfMlpWeights& weights,
							   std::span<const NeuralBrdfSampleInput> inputs,
							   std::span<NeuralBrdfSampleOutput> outputs ) const noexcept {
		const size_t n = std::min( inputs.size(), outputs.size() );
		for ( size_t i = 0u; i < n; ++i ) {
			outputs[i] = evaluateSampleFp32( weights, inputs[i] );
		}
	}

	void evaluateBatchCpuFp16( const NeuralBrdfMlpWeights& weights,
							   std::span<const NeuralBrdfSampleInput> inputs,
							   std::span<NeuralBrdfSampleOutput> outputs ) const noexcept {
		const size_t n = std::min( inputs.size(), outputs.size() );
		for ( size_t i = 0u; i < n; ++i ) {
			outputs[i] = evaluateSampleFp16( weights, inputs[i] );
		}
	}

	[[nodiscard]] static float computeOutputRmse( std::span<const NeuralBrdfSampleOutput> pred,
												  std::span<const NeuralBrdfSampleOutput> target ) noexcept {
		const size_t n = std::min( pred.size(), target.size() );
		if ( n == 0u ) {
			return 0.0f;
		}
		double sumSq = 0.0;
		for ( size_t i = 0u; i < n; ++i ) {
			const NeuralBrdfSampleOutput& a = pred[i];
			const NeuralBrdfSampleOutput& b = target[i];
			const double d0 = double( a.diffuseRgb[0] ) - double( b.diffuseRgb[0] );
			const double d1 = double( a.diffuseRgb[1] ) - double( b.diffuseRgb[1] );
			const double d2 = double( a.diffuseRgb[2] ) - double( b.diffuseRgb[2] );
			const double d3 = double( a.specularRgb[0] ) - double( b.specularRgb[0] );
			const double d4 = double( a.specularRgb[1] ) - double( b.specularRgb[1] );
			const double d5 = double( a.specularRgb[2] ) - double( b.specularRgb[2] );
			const double d6 = double( a.roughness ) - double( b.roughness );
			const double d7 = double( a.energyScale ) - double( b.energyScale );
			sumSq += d0 * d0 + d1 * d1 + d2 * d2 + d3 * d3 + d4 * d4 + d5 * d5 + d6 * d6 + d7 * d7;
		}
		return static_cast<float>( std::sqrt( sumSq / static_cast<double>( n * 8u ) ) );
	}

	[[nodiscard]] static float computeMaxAbsDiff( std::span<const NeuralBrdfSampleOutput> a,
												  std::span<const NeuralBrdfSampleOutput> b ) noexcept {
		const size_t n = std::min( a.size(), b.size() );
		float worst = 0.0f;
		for ( size_t i = 0u; i < n; ++i ) {
			worst = std::max( worst, std::fabs( a[i].diffuseRgb[0] - b[i].diffuseRgb[0] ) );
			worst = std::max( worst, std::fabs( a[i].diffuseRgb[1] - b[i].diffuseRgb[1] ) );
			worst = std::max( worst, std::fabs( a[i].diffuseRgb[2] - b[i].diffuseRgb[2] ) );
			worst = std::max( worst, std::fabs( a[i].specularRgb[0] - b[i].specularRgb[0] ) );
			worst = std::max( worst, std::fabs( a[i].specularRgb[1] - b[i].specularRgb[1] ) );
			worst = std::max( worst, std::fabs( a[i].specularRgb[2] - b[i].specularRgb[2] ) );
			worst = std::max( worst, std::fabs( a[i].roughness - b[i].roughness ) );
			worst = std::max( worst, std::fabs( a[i].energyScale - b[i].energyScale ) );
		}
		return worst;
	}

	// Generates stratified Rusinkiewicz + 4D latent samples from the ground-truth anisotropic/iridescent BRDF.
	static void generateAnisoIridescentDataset( uint32_t sampleCount, uint32_t seed,
												std::vector<NeuralBrdfSampleInput>& outInputs,
												std::vector<NeuralBrdfSampleOutput>& outTargets ) {
		outInputs.resize( sampleCount );
		outTargets.resize( sampleCount );
		uint32_t rng = seed;
		for ( uint32_t i = 0u; i < sampleCount; ++i ) {
			const float uH = ( static_cast<float>( i ) + detail::nextDetUnit01( rng ) ) /
							 static_cast<float>( std::max( 1u, sampleCount ) );
			const float thetaH = uH * uH * ( 0.45f * kSf4cPi );
			const float thetaD = detail::nextDetUnit01( rng ) * ( 0.44f * kSf4cPi );
			const float phiD = detail::nextDetUnit01( rng ) * kSf4cPi;

			NeuralBrdfSampleInput inp{};
			inp.cosThetaH = std::cos( thetaH );
			inp.sinThetaH = std::sin( thetaH );
			inp.cosThetaD = std::cos( thetaD );
			inp.cosPhiD = std::cos( phiD );
			inp.latent[0] = detail::nextDetSigned( rng ) * 0.85f;
			inp.latent[1] = detail::nextDetSigned( rng ) * 0.85f;
			inp.latent[2] = detail::nextDetSigned( rng ) * 0.85f;
			inp.latent[3] = detail::nextDetSigned( rng ) * 0.85f;

			outInputs[i] = inp;
			outTargets[i] = evalGroundTruthAnisoIridescentBrdf( inp );
		}
	}

	// Deterministic C++20 FP32 Adam mini-trainer fitting 8 -> 16 -> 16 -> 8 SiLU MLP to target BRDF,
	// followed by IEEE-754 binary16 quantization into NeuralBrdfMlpWeights for simdgroup_half8x8 execution.
	static BrdfTrainingReport trainAnisoIridescentBrdf( std::span<const NeuralBrdfSampleInput> trainInputs,
														std::span<const NeuralBrdfSampleOutput> trainTargets,
														NeuralBrdfMlpWeights& outWeights, uint32_t epochs = 320u,
														float learningRate = 0.015f,
														uint32_t seed = 0x51D6B0DFu ) {
		const auto tStart = std::chrono::steady_clock::now();
		BrdfTrainingReport rep{};
		const size_t n = std::min( trainInputs.size(), trainTargets.size() );
		if ( n == 0u ) {
			return rep;
		}

		constexpr uint32_t kOffW0 = 0u;
		constexpr uint32_t kOffB0 = kOffW0 + kNeuralBrdfW0Count;
		constexpr uint32_t kOffW1 = kOffB0 + kNeuralBrdfB0Count;
		constexpr uint32_t kOffB1 = kOffW1 + kNeuralBrdfW1Count;
		constexpr uint32_t kOffW2 = kOffB1 + kNeuralBrdfB1Count;
		constexpr uint32_t kOffB2 = kOffW2 + kNeuralBrdfW2Count;
		static_assert( kOffB2 + kNeuralBrdfB2Count == kNeuralBrdfTotalParams );

		std::array<float, kNeuralBrdfTotalParams> theta{};
		std::array<float, kNeuralBrdfTotalParams> grad{};
		std::array<float, kNeuralBrdfTotalParams> adamM{};
		std::array<float, kNeuralBrdfTotalParams> adamV{};

		uint32_t rng = seed;
		for ( uint32_t i = 0u; i < kNeuralBrdfW0Count; ++i ) {
			theta[kOffW0 + i] = detail::nextDetSigned( rng ) * 0.45f;
		}
		for ( uint32_t i = 0u; i < kNeuralBrdfW1Count; ++i ) {
			theta[kOffW1 + i] = detail::nextDetSigned( rng ) * 0.40f;
		}
		for ( uint32_t i = 0u; i < kNeuralBrdfW2Count; ++i ) {
			theta[kOffW2 + i] = detail::nextDetSigned( rng ) * 0.45f;
		}

		auto evalFp32DatasetRmse = [&]( const std::array<float, kNeuralBrdfTotalParams>& p ) -> float {
			double sumSq = 0.0;
			for ( size_t s = 0u; s < n; ++s ) {
				const NeuralBrdfSampleInput& inp = trainInputs[s];
				const NeuralBrdfSampleOutput& tgt = trainTargets[s];
				const float x[8] = { inp.cosThetaH, inp.sinThetaH, inp.cosThetaD, inp.cosPhiD,
									 inp.latent[0], inp.latent[1], inp.latent[2], inp.latent[3] };
				float h0[16];
				for ( uint32_t i = 0u; i < 16u; ++i ) {
					float acc = p[kOffB0 + i];
					for ( uint32_t k = 0u; k < 8u; ++k ) {
						acc += x[k] * p[kOffW0 + k * 16u + i];
					}
					h0[i] = sf4cSilu( acc );
				}
				float h1[16];
				for ( uint32_t j = 0u; j < 16u; ++j ) {
					float acc = p[kOffB1 + j];
					for ( uint32_t i = 0u; i < 16u; ++i ) {
						acc += h0[i] * p[kOffW1 + i * 16u + j];
					}
					h1[j] = sf4cSilu( acc );
				}
				const float tVec[8] = { tgt.diffuseRgb[0],  tgt.diffuseRgb[1],  tgt.diffuseRgb[2],
										tgt.specularRgb[0], tgt.specularRgb[1], tgt.specularRgb[2],
										tgt.roughness,      tgt.energyScale };
				for ( uint32_t o = 0u; o < 8u; ++o ) {
					float acc = p[kOffB2 + o];
					for ( uint32_t j = 0u; j < 16u; ++j ) {
						acc += h1[j] * p[kOffW2 + j * 8u + o];
					}
					const float sig = sf4cSigmoid( acc );
					const float pred = ( o == 6u ) ? ( 0.04f + 0.96f * sig ) : sig;
					const double d = double( pred ) - double( tVec[o] );
					sumSq += d * d;
				}
			}
			return static_cast<float>( std::sqrt( sumSq / static_cast<double>( n * 8u ) ) );
		};

		rep.initialRmse = evalFp32DatasetRmse( theta );

		std::vector<size_t> order( n );
		for ( size_t i = 0u; i < n; ++i ) {
			order[i] = i;
		}

		const size_t batchSize = std::min<size_t>( 32u, n );
		constexpr float kBeta1 = 0.9f;
		constexpr float kBeta2 = 0.999f;
		constexpr float kEps = 1.0e-8f;
		constexpr float kWeightDecay = 1.0e-5f;

		float b1Pow = 1.0f;
		float b2Pow = 1.0f;

		for ( uint32_t ep = 0u; ep < epochs; ++ep ) {
			// Deterministic Fisher-Yates shuffle.
			for ( size_t i = n - 1u; i > 0u; --i ) {
				const size_t j = static_cast<size_t>( detail::nextDetU32( rng ) ) % ( i + 1u );
				std::swap( order[i], order[j] );
			}

			const float progress = static_cast<float>( ep ) / static_cast<float>( std::max( 1u, epochs ) );
			const float cosDecay = 0.5f * ( 1.0f + std::cos( kSf4cPi * progress ) );
			const float lr = learningRate * ( 0.08f + 0.92f * cosDecay );

			for ( size_t bStart = 0u; bStart < n; bStart += batchSize ) {
				const size_t bEnd = std::min( bStart + batchSize, n );
				const size_t bLen = bEnd - bStart;
				const float invScale = 2.0f / static_cast<float>( bLen * 8u );
				grad.fill( 0.0f );

				for ( size_t bi = bStart; bi < bEnd; ++bi ) {
					const size_t s = order[bi];
					const NeuralBrdfSampleInput& inp = trainInputs[s];
					const NeuralBrdfSampleOutput& tgt = trainTargets[s];
					const float x[8] = { inp.cosThetaH, inp.sinThetaH, inp.cosThetaD, inp.cosPhiD,
										 inp.latent[0], inp.latent[1], inp.latent[2], inp.latent[3] };
					const float tVec[8] = { tgt.diffuseRgb[0],  tgt.diffuseRgb[1],  tgt.diffuseRgb[2],
											tgt.specularRgb[0], tgt.specularRgb[1], tgt.specularRgb[2],
											tgt.roughness,      tgt.energyScale };

					float z0[16];
					float sig0[16];
					float h0[16];
					for ( uint32_t i = 0u; i < 16u; ++i ) {
						float acc = theta[kOffB0 + i];
						for ( uint32_t k = 0u; k < 8u; ++k ) {
							acc += x[k] * theta[kOffW0 + k * 16u + i];
						}
						const float cz = sf4cClamp( acc, -16.0f, 16.0f );
						z0[i] = cz;
						sig0[i] = 1.0f / ( 1.0f + std::exp( -cz ) );
						h0[i] = cz * sig0[i];
					}

					float z1[16];
					float sig1[16];
					float h1[16];
					for ( uint32_t j = 0u; j < 16u; ++j ) {
						float acc = theta[kOffB1 + j];
						for ( uint32_t i = 0u; i < 16u; ++i ) {
							acc += h0[i] * theta[kOffW1 + i * 16u + j];
						}
						const float cz = sf4cClamp( acc, -16.0f, 16.0f );
						z1[j] = cz;
						sig1[j] = 1.0f / ( 1.0f + std::exp( -cz ) );
						h1[j] = cz * sig1[j];
					}

					float dz2[8];
					for ( uint32_t o = 0u; o < 8u; ++o ) {
						float acc = theta[kOffB2 + o];
						for ( uint32_t j = 0u; j < 16u; ++j ) {
							acc += h1[j] * theta[kOffW2 + j * 8u + o];
						}
						const float cz = sf4cClamp( acc, -16.0f, 16.0f );
						const float s2 = 1.0f / ( 1.0f + std::exp( -cz ) );
						const float pred = ( o == 6u ) ? ( 0.04f + 0.96f * s2 ) : s2;
						const float dAct = ( o == 6u ) ? ( 0.96f * s2 * ( 1.0f - s2 ) ) : ( s2 * ( 1.0f - s2 ) );
						dz2[o] = invScale * ( pred - tVec[o] ) * dAct;
						grad[kOffB2 + o] += dz2[o];
					}

					float dz1[16];
					for ( uint32_t j = 0u; j < 16u; ++j ) {
						float dh = 0.0f;
						for ( uint32_t o = 0u; o < 8u; ++o ) {
							grad[kOffW2 + j * 8u + o] += h1[j] * dz2[o];
							dh += theta[kOffW2 + j * 8u + o] * dz2[o];
						}
						const float dSilu = sig1[j] * ( 1.0f + z1[j] * ( 1.0f - sig1[j] ) );
						dz1[j] = dh * dSilu;
						grad[kOffB1 + j] += dz1[j];
					}

					float dz0[16];
					for ( uint32_t i = 0u; i < 16u; ++i ) {
						float dh = 0.0f;
						for ( uint32_t j = 0u; j < 16u; ++j ) {
							grad[kOffW1 + i * 16u + j] += h0[i] * dz1[j];
							dh += theta[kOffW1 + i * 16u + j] * dz1[j];
						}
						const float dSilu = sig0[i] * ( 1.0f + z0[i] * ( 1.0f - sig0[i] ) );
						dz0[i] = dh * dSilu;
						grad[kOffB0 + i] += dz0[i];
					}

					for ( uint32_t k = 0u; k < 8u; ++k ) {
						const float xk = x[k];
						for ( uint32_t i = 0u; i < 16u; ++i ) {
							grad[kOffW0 + k * 16u + i] += xk * dz0[i];
						}
					}
				}

				b1Pow *= kBeta1;
				b2Pow *= kBeta2;
				const float invB1 = 1.0f / std::max( 1.0f - b1Pow, 1.0e-6f );
				const float invB2 = 1.0f / std::max( 1.0f - b2Pow, 1.0e-6f );

				for ( uint32_t idx = 0u; idx < kNeuralBrdfTotalParams; ++idx ) {
					const bool isWeight = ( idx < kOffB0 ) || ( idx >= kOffW1 && idx < kOffB1 ) ||
										  ( idx >= kOffW2 && idx < kOffB2 );
					const float g = grad[idx] + ( isWeight ? ( kWeightDecay * theta[idx] ) : 0.0f );
					adamM[idx] = kBeta1 * adamM[idx] + ( 1.0f - kBeta1 ) * g;
					adamV[idx] = kBeta2 * adamV[idx] + ( 1.0f - kBeta2 ) * g * g;
					const float mHat = adamM[idx] * invB1;
					const float vHat = adamV[idx] * invB2;
					theta[idx] = std::clamp( theta[idx] - lr * mHat / ( std::sqrt( vHat ) + kEps ), -6.0f, 6.0f );
				}
			}
			rep.epochsRun = ep + 1u;
		}

		packWeightsFp16( &theta[kOffW0], &theta[kOffB0], &theta[kOffW1], &theta[kOffB1], &theta[kOffW2], &theta[kOffB2],
						 1.0f, 1u, outWeights );

		std::vector<NeuralBrdfSampleOutput> predFp32( n );
		std::vector<NeuralBrdfSampleOutput> predFp16( n );
		for ( size_t i = 0u; i < n; ++i ) {
			predFp32[i] = evaluateSampleFp32( outWeights, trainInputs[i] );
			predFp16[i] = evaluateSampleFp16( outWeights, trainInputs[i] );
		}
		rep.finalFp32Rmse = computeOutputRmse( predFp32, trainTargets );
		rep.finalFp16Rmse = computeOutputRmse( predFp16, trainTargets );

		const auto tEnd = std::chrono::steady_clock::now();
		rep.elapsedMs = std::chrono::duration<double, std::milli>( tEnd - tStart ).count();
		return rep;
	}

#ifdef __OBJC__
	[[nodiscard]] bool isGpuReady() const noexcept { return gpuReady_ && isEnabled(); }
	[[nodiscard]] size_t gpuAllocatedBytes() const noexcept { return gpuAllocatedBytes_; }
	[[nodiscard]] uint64_t truncatedUploadCount() const noexcept { return truncatedSampleUploadCount_; }
	[[nodiscard]] uint64_t truncatedSampleCount() const noexcept { return truncatedSampleElementCount_; }
	[[nodiscard]] uint64_t truncatedDispatchCount() const noexcept { return truncatedDispatchCount_; }
	[[nodiscard]] bool hadAnyTruncation() const noexcept {
		return truncatedSampleUploadCount_ != 0u || truncatedDispatchCount_ != 0u;
	}
	void resetTruncationCounters() noexcept {
		truncatedSampleUploadCount_ = 0u;
		truncatedSampleElementCount_ = 0u;
		truncatedDispatchCount_ = 0u;
	}

	void uploadWeights( const NeuralBrdfMlpWeights& weights ) noexcept {
		if ( !isGpuReady() || weightsBuf_ == nil ) {
			return;
		}
		std::memcpy( weightsBuf_.contents, &weights, sizeof( NeuralBrdfMlpWeights ) );
	}

	// Strict non-truncating sample upload: rejects oversized input explicitly instead of dropping tail samples.
	[[nodiscard]] bool uploadSamplesStrict( std::span<const NeuralBrdfSampleInput> inputs,
											std::string* errorOut = nullptr ) {
		if ( !isGpuReady() || inputsBuf_ == nil ) {
			if ( errorOut != nullptr ) {
				detail::setErrorMessage( errorOut, "SimdgroupNeuralBrdfEngine is not GPU-ready" );
			}
			return false;
		}
		if ( inputs.size() > cfg_.maxNeuralBrdfSamples ) {
			++truncatedSampleUploadCount_;
			truncatedSampleElementCount_ += static_cast<uint64_t>( inputs.size() - cfg_.maxNeuralBrdfSamples );
			if ( errorOut != nullptr ) {
				detail::setErrorMessage( errorOut,
										 "Neural BRDF sample input count exceeds configured max_neural_brdf_samples" );
			}
			return false;
		}
		const uint32_t count = static_cast<uint32_t>( inputs.size() );
		if ( count > 0u ) {
			std::memcpy( inputsBuf_.contents, inputs.data(), size_t( count ) * sizeof( NeuralBrdfSampleInput ) );
		}
		uploadedSampleCount_ = count;
		return true;
	}

	uint32_t uploadSamples( std::span<const NeuralBrdfSampleInput> inputs ) noexcept {
		if ( !isGpuReady() || inputsBuf_ == nil ) {
			return 0u;
		}
		const uint32_t count =
			static_cast<uint32_t>( std::min<size_t>( inputs.size(), cfg_.maxNeuralBrdfSamples ) );
		if ( inputs.size() > cfg_.maxNeuralBrdfSamples ) {
			++truncatedSampleUploadCount_;
			truncatedSampleElementCount_ += static_cast<uint64_t>( inputs.size() - cfg_.maxNeuralBrdfSamples );
		}
		if ( count > 0u ) {
			std::memcpy( inputsBuf_.contents, inputs.data(), size_t( count ) * sizeof( NeuralBrdfSampleInput ) );
		}
		uploadedSampleCount_ = count;
		return count;
	}

	void stampOutputSentinel( uint32_t index, float sentinelVal ) noexcept {
		if ( !isGpuReady() || outputsBuf_ == nil || index >= cfg_.maxNeuralBrdfSamples ) {
			return;
		}
		NeuralBrdfSampleOutput* dst = static_cast<NeuralBrdfSampleOutput*>( outputsBuf_.contents );
		dst[index].diffuseRgb[0] = sentinelVal;
		dst[index].diffuseRgb[1] = sentinelVal;
		dst[index].diffuseRgb[2] = sentinelVal;
		dst[index].specularRgb[0] = sentinelVal;
		dst[index].specularRgb[1] = sentinelVal;
		dst[index].specularRgb[2] = sentinelVal;
		dst[index].roughness = sentinelVal;
		dst[index].energyScale = sentinelVal;
	}

	// Zero-allocation Metal 3.1 simdgroup_half8x8 compute dispatch (128 threads/TG = 4 SIMD groups, 4x weight reuse).
	bool encodeSimdgroupInference( id<MTLCommandBuffer> cmd, uint32_t sampleCount ) noexcept {
		if ( !isGpuReady() || cmd == nil || psoEval_ == nil ) {
			return false;
		}
		const uint32_t safeCount = std::min( { sampleCount, uploadedSampleCount_, cfg_.maxNeuralBrdfSamples } );
		if ( sampleCount > safeCount ) {
			++truncatedDispatchCount_;
		}
		if ( safeCount == 0u ) {
			return true;
		}
		const uint32_t batchCount8 = ( safeCount + kNeuralBrdfBatchTile - 1u ) / kNeuralBrdfBatchTile;
		const uint32_t samplesPerTg = kNeuralBrdfBatchTile * kNeuralBrdfSimdGroupsPerTg;
		const uint32_t tgCount = ( safeCount + samplesPerTg - 1u ) / samplesPerTg;
		NeuralBrdfDispatchUniforms u{};
		u.sampleCount = safeCount;
		u.batchCount8 = batchCount8;
		u.flags = 0u;
		u.reserved = 0u;

		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		if ( enc == nil ) {
			return false;
		}
		[enc setComputePipelineState:psoEval_];
		[enc setBytes:&u length:sizeof( u ) atIndex:0u];
		[enc setBuffer:weightsBuf_ offset:0u atIndex:1u];
		[enc setBuffer:inputsBuf_ offset:0u atIndex:2u];
		[enc setBuffer:outputsBuf_ offset:0u atIndex:3u];
		[enc dispatchThreadgroups:MTLSizeMake( tgCount, 1u, 1u )
			threadsPerThreadgroup:MTLSizeMake( kNeuralBrdfSimdGroupsPerTg * kNeuralBrdfSimdWidth, 1u, 1u )];
		[enc endEncoding];
		return true;
	}

	[[nodiscard]] std::span<const NeuralBrdfSampleOutput> gpuOutputs( uint32_t count ) const noexcept {
		if ( outputsBuf_ == nil ) {
			return {};
		}
		return std::span<const NeuralBrdfSampleOutput>(
			static_cast<const NeuralBrdfSampleOutput*>( outputsBuf_.contents ),
			std::min( count, cfg_.maxNeuralBrdfSamples ) );
	}
#endif

private:
	SimdgroupNeuralBrdfAndRelightable4DgsConfig cfg_{};
	std::vector<NeuralBrdfSampleOutput> cpuScratchOut_{};
	bool initialized_ = false;

#ifdef __OBJC__
	id<MTLDevice> device_ = nil;
	id<MTLComputePipelineState> psoEval_ = nil;
	id<MTLBuffer> weightsBuf_ = nil;
	id<MTLBuffer> inputsBuf_ = nil;
	id<MTLBuffer> outputsBuf_ = nil;
	size_t gpuAllocatedBytes_ = 0u;
	uint32_t uploadedSampleCount_ = 0u;
	uint64_t truncatedSampleUploadCount_ = 0u;
	uint64_t truncatedSampleElementCount_ = 0u;
	uint64_t truncatedDispatchCount_ = 0u;
	bool gpuReady_ = false;
#endif
};

// ============================================================================
// Pillar 2: Relightable4DgsShadingEngine
//   - BRDF-decomposed 4DGS relighting under dynamic directional/point/area lights
//   - Exact CPU <-> Metal 3.1 parity (< 1e-4) & zero steady-state allocations
// ============================================================================

class Relightable4DgsShadingEngine {
public:
	Relightable4DgsShadingEngine() = default;

	bool initialize( const SimdgroupNeuralBrdfAndRelightable4DgsConfig& cfg ) {
		shutdown();
		cfg_ = cfg;
		if ( !cfg_.enabled ) {
			return true;
		}
		cpuScratchOut_.assign( cfg_.maxRelightable4DgsSplats, Relit4DgsSplatOutput{} );
		initialized_ = true;
		return true;
	}

#ifdef __OBJC__
	bool initializeGpu( id<MTLDevice> dev, id<MTLLibrary> lib,
						const SimdgroupNeuralBrdfAndRelightable4DgsConfig& cfg,
						std::string* errorOut = nullptr ) {
		shutdown();
		cfg_ = cfg;
		if ( !cfg_.enabled ) {
			return true;
		}
		if ( dev == nil || lib == nil ) {
			detail::setErrorMessage( errorOut,
									 "Relightable4DgsShadingEngine requires valid MTLDevice and MTLLibrary" );
			return false;
		}

		id<MTLFunction> fn = [lib newFunctionWithName:@"relight4DgsSplatsKernel"];
		if ( fn == nil ) {
			detail::setErrorMessage( errorOut, "Missing Metal kernel: relight4DgsSplatsKernel" );
			return false;
		}
		NSError* err = nil;
		psoRelight_ = [dev newComputePipelineStateWithFunction:fn error:&err];
		if ( psoRelight_ == nil ) {
			detail::setErrorMessage( errorOut, std::string( "Pipeline creation failed: " ) +
												   ( err ? err.localizedDescription.UTF8String : "unknown" ) );
			return false;
		}

		device_ = dev;
		auto allocShared = [&]( size_t bytes ) -> id<MTLBuffer> {
			const size_t sz = std::max<size_t>( bytes, 16u );
			id<MTLBuffer> b = [device_ newBufferWithLength:sz options:MTLResourceStorageModeShared];
			if ( b != nil ) {
				gpuAllocatedBytes_ += sz;
			}
			return b;
		};

		splatsBuf_ = allocShared( size_t( cfg_.maxRelightable4DgsSplats ) * sizeof( Relightable4DgsSplat ) );
		lightsBuf_ = allocShared( size_t( kMaxRelightDynamicLights ) * sizeof( DynamicLightPrompt ) );
		outputsBuf_ = allocShared( size_t( cfg_.maxRelightable4DgsSplats ) * sizeof( Relit4DgsSplatOutput ) );
		if ( splatsBuf_ == nil || lightsBuf_ == nil || outputsBuf_ == nil ) {
			detail::setErrorMessage( errorOut, "Failed allocating Relightable4DgsShadingEngine Metal buffers" );
			shutdown();
			return false;
		}

		std::memset( splatsBuf_.contents, 0,
					 size_t( cfg_.maxRelightable4DgsSplats ) * sizeof( Relightable4DgsSplat ) );
		std::memset( lightsBuf_.contents, 0, size_t( kMaxRelightDynamicLights ) * sizeof( DynamicLightPrompt ) );
		std::memset( outputsBuf_.contents, 0,
					 size_t( cfg_.maxRelightable4DgsSplats ) * sizeof( Relit4DgsSplatOutput ) );

		cpuScratchOut_.assign( cfg_.maxRelightable4DgsSplats, Relit4DgsSplatOutput{} );
		initialized_ = true;
		gpuReady_ = true;
		return true;
	}
#endif

	void shutdown() noexcept {
		cpuScratchOut_.clear();
		cpuScratchOut_.shrink_to_fit();
		initialized_ = false;
#ifdef __OBJC__
		device_ = nil;
		psoRelight_ = nil;
		splatsBuf_ = nil;
		lightsBuf_ = nil;
		outputsBuf_ = nil;
		gpuAllocatedBytes_ = 0u;
		uploadedSplatCount_ = 0u;
		uploadedLightCount_ = 0u;
		truncatedSplatUploadCount_ = 0u;
		truncatedSplatElementCount_ = 0u;
		truncatedLightUploadCount_ = 0u;
		truncatedLightElementCount_ = 0u;
		truncatedDispatchCount_ = 0u;
		gpuReady_ = false;
#endif
	}

	[[nodiscard]] bool isEnabled() const noexcept { return initialized_ && cfg_.enabled; }
	[[nodiscard]] size_t cpuAllocatedBytes() const noexcept {
		return cpuScratchOut_.capacity() * sizeof( Relit4DgsSplatOutput );
	}
	[[nodiscard]] std::span<Relit4DgsSplatOutput> cpuScratchOutputs( uint32_t count ) noexcept {
		return std::span<Relit4DgsSplatOutput>(
			cpuScratchOut_.data(), std::min<size_t>( count, cpuScratchOut_.size() ) );
	}

	[[nodiscard]] static DynamicLightPrompt makeDirectionalLight( simd_float3 dirToLight, simd_float3 radianceRgb,
																  float shadowOcclusion = 0.0f,
																  float ambientScale = 0.0f ) noexcept {
		const simd_float3 unitL = sf4cNormalize3( dirToLight, simd_make_float3( 0.0f, 1.0f, 0.0f ) );
		DynamicLightPrompt l{};
		l.positionOrDir[0] = unitL.x;
		l.positionOrDir[1] = unitL.y;
		l.positionOrDir[2] = unitL.z;
		l.lightType = kLightTypeDirectional;
		l.radianceRgb[0] = radianceRgb.x;
		l.radianceRgb[1] = radianceRgb.y;
		l.radianceRgb[2] = radianceRgb.z;
		l.rangeOrRadius = 0.0f;
		l.shadowOcclusion = shadowOcclusion;
		l.ambientScale = ambientScale;
		l.flags = kLightFlagEnabled;
		return l;
	}

	[[nodiscard]] static DynamicLightPrompt makePointLight( simd_float3 worldPos, simd_float3 radianceRgb,
															float rangeMeters,
															float shadowOcclusion = 0.0f ) noexcept {
		DynamicLightPrompt l{};
		l.positionOrDir[0] = worldPos.x;
		l.positionOrDir[1] = worldPos.y;
		l.positionOrDir[2] = worldPos.z;
		l.lightType = kLightTypePoint;
		l.radianceRgb[0] = radianceRgb.x;
		l.radianceRgb[1] = radianceRgb.y;
		l.radianceRgb[2] = radianceRgb.z;
		l.rangeOrRadius = std::max( rangeMeters, 0.1f );
		l.shadowOcclusion = shadowOcclusion;
		l.flags = kLightFlagEnabled;
		return l;
	}

	[[nodiscard]] static DynamicLightPrompt makeAreaLight( simd_float3 worldPos, simd_float3 emitNormal,
														   simd_float3 radianceRgb, float radiusMeters,
														   float halfWidthMeters,
														   float shadowOcclusion = 0.0f ) noexcept {
		const simd_float3 unitN = sf4cNormalize3( emitNormal, simd_make_float3( 0.0f, -1.0f, 0.0f ) );
		DynamicLightPrompt l{};
		l.positionOrDir[0] = worldPos.x;
		l.positionOrDir[1] = worldPos.y;
		l.positionOrDir[2] = worldPos.z;
		l.lightType = kLightTypeArea;
		l.radianceRgb[0] = radianceRgb.x;
		l.radianceRgb[1] = radianceRgb.y;
		l.radianceRgb[2] = radianceRgb.z;
		l.rangeOrRadius = std::max( radiusMeters, 0.05f );
		l.areaNormal[0] = unitN.x;
		l.areaNormal[1] = unitN.y;
		l.areaNormal[2] = unitN.z;
		l.areaHalfWidth = std::max( halfWidthMeters, 0.05f );
		l.shadowOcclusion = shadowOcclusion;
		l.flags = kLightFlagEnabled;
		return l;
	}

	[[nodiscard]] static Relight4DgsUniforms
	makeUniforms( const SimdgroupNeuralBrdfAndRelightable4DgsConfig& cfg, simd_float3 cameraPos,
				  simd_float3 ambientRgb, uint32_t splatCount, uint32_t lightCount ) noexcept {
		Relight4DgsUniforms u{};
		u.cameraPos[0] = cameraPos.x;
		u.cameraPos[1] = cameraPos.y;
		u.cameraPos[2] = cameraPos.z;
		u.splatCount = std::min( splatCount, cfg.maxRelightable4DgsSplats );
		u.ambientRgb[0] = ambientRgb.x;
		u.ambientRgb[1] = ambientRgb.y;
		u.ambientRgb[2] = ambientRgb.z;
		u.lightCount = std::min( { lightCount, cfg.maxDynamicLights, kMaxRelightDynamicLights } );
		u.globalWetnessScale = cfg.defaultWetnessScale;
		u.globalDecayScale = cfg.defaultDecayScale;
		u.residualShWeight = cfg.defaultResidualShWeight;
		u.flags = kRelightFlagEnableWetness | kRelightFlagEnableDecay | kRelightFlagEnableSss;
		return u;
	}

	// Zero-allocation CPU reference relighting (exact parity with relight4DgsSplatsKernel).
	void relightCpu( std::span<const Relightable4DgsSplat> splats, std::span<const DynamicLightPrompt> lights,
					 const Relight4DgsUniforms& uniforms,
					 std::span<Relit4DgsSplatOutput> outputs ) const noexcept {
		Relight4DgsUniforms safeU = uniforms;
		const uint32_t n =
			static_cast<uint32_t>( std::min( { size_t( uniforms.splatCount ), splats.size(), outputs.size() } ) );
		safeU.splatCount = n;
		safeU.lightCount = static_cast<uint32_t>(
			std::min( { size_t( uniforms.lightCount ), lights.size(), size_t( kMaxRelightDynamicLights ) } ) );
		for ( uint32_t i = 0u; i < n; ++i ) {
			outputs[i] = relight4DgsSplat( splats[i], safeU, lights.data() );
		}
	}

	[[nodiscard]] static float computeMaxAbsDiff( std::span<const Relit4DgsSplatOutput> a,
												  std::span<const Relit4DgsSplatOutput> b ) noexcept {
		const size_t n = std::min( a.size(), b.size() );
		float worst = 0.0f;
		for ( size_t i = 0u; i < n; ++i ) {
			worst = std::max( worst, std::fabs( a[i].totalRgb[0] - b[i].totalRgb[0] ) );
			worst = std::max( worst, std::fabs( a[i].totalRgb[1] - b[i].totalRgb[1] ) );
			worst = std::max( worst, std::fabs( a[i].totalRgb[2] - b[i].totalRgb[2] ) );
			worst = std::max( worst, std::fabs( a[i].effectiveRough - b[i].effectiveRough ) );
			worst = std::max( worst, std::fabs( a[i].diffuseRgb[0] - b[i].diffuseRgb[0] ) );
			worst = std::max( worst, std::fabs( a[i].diffuseRgb[1] - b[i].diffuseRgb[1] ) );
			worst = std::max( worst, std::fabs( a[i].diffuseRgb[2] - b[i].diffuseRgb[2] ) );
			worst = std::max( worst, std::fabs( a[i].wetCoatFactor - b[i].wetCoatFactor ) );
			worst = std::max( worst, std::fabs( a[i].specularRgb[0] - b[i].specularRgb[0] ) );
			worst = std::max( worst, std::fabs( a[i].specularRgb[1] - b[i].specularRgb[1] ) );
			worst = std::max( worst, std::fabs( a[i].specularRgb[2] - b[i].specularRgb[2] ) );
			worst = std::max( worst, std::fabs( a[i].ndotlPrimary - b[i].ndotlPrimary ) );
		}
		return worst;
	}

#ifdef __OBJC__
	[[nodiscard]] bool isGpuReady() const noexcept { return gpuReady_ && isEnabled(); }
	[[nodiscard]] size_t gpuAllocatedBytes() const noexcept { return gpuAllocatedBytes_; }
	[[nodiscard]] uint64_t truncatedSplatUploadCount() const noexcept { return truncatedSplatUploadCount_; }
	[[nodiscard]] uint64_t truncatedSplatCount() const noexcept { return truncatedSplatElementCount_; }
	[[nodiscard]] uint64_t truncatedLightUploadCount() const noexcept { return truncatedLightUploadCount_; }
	[[nodiscard]] uint64_t truncatedLightCount() const noexcept { return truncatedLightElementCount_; }
	[[nodiscard]] uint64_t truncatedDispatchCount() const noexcept { return truncatedDispatchCount_; }
	[[nodiscard]] bool hadAnyTruncation() const noexcept {
		return truncatedSplatUploadCount_ != 0u || truncatedLightUploadCount_ != 0u || truncatedDispatchCount_ != 0u;
	}
	void resetTruncationCounters() noexcept {
		truncatedSplatUploadCount_ = 0u;
		truncatedSplatElementCount_ = 0u;
		truncatedLightUploadCount_ = 0u;
		truncatedLightElementCount_ = 0u;
		truncatedDispatchCount_ = 0u;
	}

	[[nodiscard]] bool uploadSplatsStrict( std::span<const Relightable4DgsSplat> splats,
										   std::string* errorOut = nullptr ) {
		if ( !isGpuReady() || splatsBuf_ == nil ) {
			if ( errorOut != nullptr ) {
				detail::setErrorMessage( errorOut, "Relightable4DgsShadingEngine is not GPU-ready" );
			}
			return false;
		}
		if ( splats.size() > cfg_.maxRelightable4DgsSplats ) {
			++truncatedSplatUploadCount_;
			truncatedSplatElementCount_ += static_cast<uint64_t>( splats.size() - cfg_.maxRelightable4DgsSplats );
			if ( errorOut != nullptr ) {
				detail::setErrorMessage( errorOut,
										 "4DGS splat upload count exceeds configured max_relightable_4dgs_splats" );
			}
			return false;
		}
		const uint32_t count = static_cast<uint32_t>( splats.size() );
		if ( count > 0u ) {
			std::memcpy( splatsBuf_.contents, splats.data(), size_t( count ) * sizeof( Relightable4DgsSplat ) );
		}
		uploadedSplatCount_ = count;
		return true;
	}

	uint32_t uploadSplats( std::span<const Relightable4DgsSplat> splats ) noexcept {
		if ( !isGpuReady() || splatsBuf_ == nil ) {
			return 0u;
		}
		const uint32_t count =
			static_cast<uint32_t>( std::min<size_t>( splats.size(), cfg_.maxRelightable4DgsSplats ) );
		if ( splats.size() > cfg_.maxRelightable4DgsSplats ) {
			++truncatedSplatUploadCount_;
			truncatedSplatElementCount_ += static_cast<uint64_t>( splats.size() - cfg_.maxRelightable4DgsSplats );
		}
		if ( count > 0u ) {
			std::memcpy( splatsBuf_.contents, splats.data(), size_t( count ) * sizeof( Relightable4DgsSplat ) );
		}
		uploadedSplatCount_ = count;
		return count;
	}

	[[nodiscard]] bool uploadLightsStrict( std::span<const DynamicLightPrompt> lights,
										   std::string* errorOut = nullptr ) {
		if ( !isGpuReady() || lightsBuf_ == nil ) {
			if ( errorOut != nullptr ) {
				detail::setErrorMessage( errorOut, "Relightable4DgsShadingEngine is not GPU-ready" );
			}
			return false;
		}
		const uint32_t cap = std::min( cfg_.maxDynamicLights, kMaxRelightDynamicLights );
		if ( lights.size() > cap ) {
			++truncatedLightUploadCount_;
			truncatedLightElementCount_ += static_cast<uint64_t>( lights.size() - cap );
			if ( errorOut != nullptr ) {
				detail::setErrorMessage( errorOut,
										 "Dynamic light upload count exceeds configured max_dynamic_lights" );
			}
			return false;
		}
		const uint32_t count = static_cast<uint32_t>( lights.size() );
		if ( count > 0u ) {
			std::memcpy( lightsBuf_.contents, lights.data(), size_t( count ) * sizeof( DynamicLightPrompt ) );
		}
		uploadedLightCount_ = count;
		return true;
	}

	uint32_t uploadLights( std::span<const DynamicLightPrompt> lights ) noexcept {
		if ( !isGpuReady() || lightsBuf_ == nil ) {
			return 0u;
		}
		const uint32_t cap = std::min( cfg_.maxDynamicLights, kMaxRelightDynamicLights );
		const uint32_t count = static_cast<uint32_t>( std::min<size_t>( lights.size(), cap ) );
		if ( lights.size() > cap ) {
			++truncatedLightUploadCount_;
			truncatedLightElementCount_ += static_cast<uint64_t>( lights.size() - cap );
		}
		if ( count > 0u ) {
			std::memcpy( lightsBuf_.contents, lights.data(), size_t( count ) * sizeof( DynamicLightPrompt ) );
		}
		uploadedLightCount_ = count;
		return count;
	}

	// Zero-allocation Metal 3.1 compute dispatch for 4DGS BRDF relighting.
	bool encodeRelightPass( id<MTLCommandBuffer> cmd, const Relight4DgsUniforms& uniforms ) noexcept {
		if ( !isGpuReady() || cmd == nil || psoRelight_ == nil ) {
			return false;
		}
		Relight4DgsUniforms safeU = uniforms;
		safeU.splatCount = std::min( { uniforms.splatCount, uploadedSplatCount_, cfg_.maxRelightable4DgsSplats } );
		safeU.lightCount =
			std::min( { uniforms.lightCount, uploadedLightCount_, cfg_.maxDynamicLights, kMaxRelightDynamicLights } );
		if ( uniforms.splatCount > safeU.splatCount || uniforms.lightCount > safeU.lightCount ) {
			++truncatedDispatchCount_;
		}
		if ( safeU.splatCount == 0u ) {
			return true;
		}

		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		if ( enc == nil ) {
			return false;
		}
		[enc setComputePipelineState:psoRelight_];
		[enc setBytes:&safeU length:sizeof( safeU ) atIndex:0u];
		[enc setBuffer:splatsBuf_ offset:0u atIndex:1u];
		[enc setBuffer:lightsBuf_ offset:0u atIndex:2u];
		[enc setBuffer:outputsBuf_ offset:0u atIndex:3u];
		const NSUInteger tgWidth = std::min<NSUInteger>( 64u, psoRelight_.maxTotalThreadsPerThreadgroup );
		[enc dispatchThreads:MTLSizeMake( safeU.splatCount, 1u, 1u )
			threadsPerThreadgroup:MTLSizeMake( tgWidth, 1u, 1u )];
		[enc endEncoding];
		return true;
	}

	[[nodiscard]] std::span<const Relit4DgsSplatOutput> gpuOutputs( uint32_t count ) const noexcept {
		if ( outputsBuf_ == nil ) {
			return {};
		}
		return std::span<const Relit4DgsSplatOutput>(
			static_cast<const Relit4DgsSplatOutput*>( outputsBuf_.contents ),
			std::min( count, cfg_.maxRelightable4DgsSplats ) );
	}
#endif

private:
	SimdgroupNeuralBrdfAndRelightable4DgsConfig cfg_{};
	std::vector<Relit4DgsSplatOutput> cpuScratchOut_{};
	bool initialized_ = false;

#ifdef __OBJC__
	id<MTLDevice> device_ = nil;
	id<MTLComputePipelineState> psoRelight_ = nil;
	id<MTLBuffer> splatsBuf_ = nil;
	id<MTLBuffer> lightsBuf_ = nil;
	id<MTLBuffer> outputsBuf_ = nil;
	size_t gpuAllocatedBytes_ = 0u;
	uint32_t uploadedSplatCount_ = 0u;
	uint32_t uploadedLightCount_ = 0u;
	uint64_t truncatedSplatUploadCount_ = 0u;
	uint64_t truncatedSplatElementCount_ = 0u;
	uint64_t truncatedLightUploadCount_ = 0u;
	uint64_t truncatedLightElementCount_ = 0u;
	uint64_t truncatedDispatchCount_ = 0u;
	bool gpuReady_ = false;
#endif
};

// ============================================================================
// Pillar 3: GpuDifferentiableLookdevFitter
//   - Exact analytical reverse-mode adjoint per swatch pixel
//   - Deterministic threadgroup reduction + live GPU/CPU Adam optimization
//   - Drives MSE down > 95% in <= 60 iterations (< 200 ms on Apple Silicon)
// ============================================================================

class GpuDifferentiableLookdevFitter {
public:
	GpuDifferentiableLookdevFitter() = default;

	bool initialize( const SimdgroupNeuralBrdfAndRelightable4DgsConfig& cfg ) {
		shutdown();
		cfg_ = cfg;
		if ( !cfg_.enabled ) {
			return true;
		}
		maxGroups_ = ( cfg_.lookdevMaxSwatchPixels + kLookdevReduceGroupSize - 1u ) / kLookdevReduceGroupSize;
		cpuPartials_.assign( size_t( maxGroups_ ) * 2u, simd_make_float4( 0.0f, 0.0f, 0.0f, 0.0f ) );
		initialized_ = true;
		return true;
	}

#ifdef __OBJC__
	bool initializeGpu( id<MTLDevice> dev, id<MTLLibrary> lib,
						const SimdgroupNeuralBrdfAndRelightable4DgsConfig& cfg,
						std::string* errorOut = nullptr ) {
		shutdown();
		cfg_ = cfg;
		if ( !cfg_.enabled ) {
			return true;
		}
		if ( dev == nil || lib == nil ) {
			detail::setErrorMessage( errorOut,
									 "GpuDifferentiableLookdevFitter requires valid MTLDevice and MTLLibrary" );
			return false;
		}

		auto makePipe = [&]( NSString* name ) -> id<MTLComputePipelineState> {
			id<MTLFunction> fn = [lib newFunctionWithName:name];
			if ( fn == nil ) {
				detail::setErrorMessage( errorOut, std::string( "Missing Metal kernel: " ) + name.UTF8String );
				return nil;
			}
			NSError* err = nil;
			id<MTLComputePipelineState> pso = [dev newComputePipelineStateWithFunction:fn error:&err];
			if ( pso == nil ) {
				detail::setErrorMessage( errorOut, std::string( "Pipeline creation failed for " ) + name.UTF8String +
													   ": " +
													   ( err ? err.localizedDescription.UTF8String : "unknown" ) );
				return nil;
			}
			return pso;
		};

		psoAdjointReduce_ = makePipe( @"diffLookdevAdjointReduceKernel" );
		psoAdamStep_ = makePipe( @"diffLookdevAdamStepKernel" );
		if ( psoAdjointReduce_ == nil || psoAdamStep_ == nil ) {
			shutdown();
			return false;
		}
		if ( psoAdjointReduce_.maxTotalThreadsPerThreadgroup < kLookdevReduceGroupSize ||
			 psoAdamStep_.maxTotalThreadsPerThreadgroup < kLookdevAdamGroupSize ) {
			detail::setErrorMessage( errorOut, "Differentiable LookDev kernels require 256/64 threads/threadgroup" );
			shutdown();
			return false;
		}

		device_ = dev;
		maxGroups_ = ( cfg_.lookdevMaxSwatchPixels + kLookdevReduceGroupSize - 1u ) / kLookdevReduceGroupSize;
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

		pixelsBuf_ = allocShared( size_t( cfg_.lookdevMaxSwatchPixels ) * sizeof( LookdevSwatchPixel ) );
		partialSumsBuf_ = allocPrivate( size_t( maxGroups_ ) * 2u * sizeof( simd_float4 ) );
		fitStateBuf_ = allocShared( sizeof( DiffLookdevFitState ) );
		if ( pixelsBuf_ == nil || partialSumsBuf_ == nil || fitStateBuf_ == nil ) {
			detail::setErrorMessage( errorOut, "Failed allocating GpuDifferentiableLookdevFitter Metal buffers" );
			shutdown();
			return false;
		}

		std::memset( pixelsBuf_.contents, 0, size_t( cfg_.lookdevMaxSwatchPixels ) * sizeof( LookdevSwatchPixel ) );
		std::memset( fitStateBuf_.contents, 0, sizeof( DiffLookdevFitState ) );
		cpuPartials_.assign( size_t( maxGroups_ ) * 2u, simd_make_float4( 0.0f, 0.0f, 0.0f, 0.0f ) );
		initialized_ = true;
		gpuReady_ = true;
		return true;
	}
#endif

	void shutdown() noexcept {
		cpuPartials_.clear();
		cpuPartials_.shrink_to_fit();
		maxGroups_ = 0u;
		initialized_ = false;
#ifdef __OBJC__
		device_ = nil;
		psoAdjointReduce_ = nil;
		psoAdamStep_ = nil;
		pixelsBuf_ = nil;
		partialSumsBuf_ = nil;
		fitStateBuf_ = nil;
		gpuAllocatedBytes_ = 0u;
		uploadedPixelCount_ = 0u;
		truncatedPixelUploadCount_ = 0u;
		truncatedPixelElementCount_ = 0u;
		truncatedDispatchCount_ = 0u;
		gpuReady_ = false;
#endif
	}

	[[nodiscard]] bool isEnabled() const noexcept { return initialized_ && cfg_.enabled; }
	[[nodiscard]] size_t cpuAllocatedBytes() const noexcept {
		return cpuPartials_.capacity() * sizeof( simd_float4 );
	}

	[[nodiscard]] static DiffLookdevFitState
	makeInitialFitState( const std::array<float, kLookdevParamCount>& initParams,
						 const SimdgroupNeuralBrdfAndRelightable4DgsConfig& cfg ) noexcept {
		DiffLookdevFitState s{};
		for ( uint32_t k = 0u; k < kLookdevParamCount; ++k ) {
			s.params[k] = initParams[k];
		}
		s.learningRate = cfg.lookdevLearningRate;
		s.adamBeta1 = cfg.lookdevAdamBeta1;
		s.adamBeta2 = cfg.lookdevAdamBeta2;
		s.adamEps = cfg.lookdevAdamEps;
		return s;
	}

	// Generates a studio LookDev shaderball swatch rendered with hidden ground-truth target parameters.
	static void generateLookdevSphereSwatch( uint32_t width, uint32_t height,
											 const std::array<float, kLookdevParamCount>& targetParams,
											 simd_float3 lightDir, simd_float3 lightRgb, float ambientIrr,
											 std::vector<LookdevSwatchPixel>& outPixels ) {
		outPixels.resize( size_t( width ) * size_t( height ) );
		const simd_float3 unitL = sf4cNormalize3( lightDir, simd_make_float3( 0.45f, 0.55f, 0.70f ) );
		LookdevMaterialParams mp{};
		for ( uint32_t k = 0u; k < kLookdevParamCount; ++k ) {
			mp.p[k] = targetParams[k];
		}

		for ( uint32_t y = 0u; y < height; ++y ) {
			const float ny = 1.0f - 2.0f * ( ( static_cast<float>( y ) + 0.5f ) / static_cast<float>( height ) );
			for ( uint32_t x = 0u; x < width; ++x ) {
				const float nx = 2.0f * ( ( static_cast<float>( x ) + 0.5f ) / static_cast<float>( width ) ) - 1.0f;
				const float r2 = nx * nx + ny * ny;
				LookdevSwatchPixel px{};
				if ( r2 < 0.92f ) {
					const float nz = std::sqrt( std::max( 1.0f - r2, 1.0e-4f ) );
					px.normal[0] = nx;
					px.normal[1] = ny;
					px.normal[2] = nz;
					// Slight perspective view variation across the sphere for rich Fresnel/coat cues.
					const simd_float3 V = sf4cNormalize3( simd_make_float3( -0.18f * nx, -0.18f * ny, 1.0f ),
														  simd_make_float3( 0.0f, 0.0f, 1.0f ) );
					px.viewDir[0] = V.x;
					px.viewDir[1] = V.y;
					px.viewDir[2] = V.z;
					px.lightDir[0] = unitL.x;
					px.lightDir[1] = unitL.y;
					px.lightDir[2] = unitL.z;
					px.lightRgb[0] = lightRgb.x;
					px.lightRgb[1] = lightRgb.y;
					px.lightRgb[2] = lightRgb.z;
					px.ambientIrr = ambientIrr;
					px.weight = 1.0f;

					float targetRgb[3]{};
					evalLookdevPixelForward( px, mp, targetRgb );
					px.targetRgb[0] = targetRgb[0];
					px.targetRgb[1] = targetRgb[1];
					px.targetRgb[2] = targetRgb[2];
				}
				outPixels[size_t( y ) * size_t( width ) + size_t( x )] = px;
			}
		}
	}

	// Deterministic zero-alloc CPU adjoint evaluation matching GPU threadgroup reduction order.
	static void evaluateAdjointCpu( std::span<const LookdevSwatchPixel> pixels, const DiffLookdevFitState& state,
									float outGrad[kLookdevParamCount], float& outLossSum,
									float& outWeightSum ) noexcept {
		ORRA_SF4C_NO_FP_CONTRACT
		LookdevMaterialParams mp{};
		for ( uint32_t k = 0u; k < 8u; ++k ) {
			mp.p[k] = state.params[k];
		}

		double sumG[6] = { 0.0, 0.0, 0.0, 0.0, 0.0, 0.0 };
		double sumLoss = 0.0;
		double sumWeight = 0.0;

		for ( const LookdevSwatchPixel& px : pixels ) {
			float acc[8]{};
			evalLookdevPixelAdjoint( px, mp, acc );
			for ( uint32_t k = 0u; k < 6u; ++k ) {
				sumG[k] += static_cast<double>( acc[k] );
			}
			sumLoss += static_cast<double>( acc[6] );
			sumWeight += static_cast<double>( acc[7] );
		}

		for ( uint32_t k = 0u; k < 6u; ++k ) {
			outGrad[k] = static_cast<float>( sumG[k] );
		}
		outLossSum = static_cast<float>( sumLoss );
		outWeightSum = static_cast<float>( sumWeight );
	}

	// Zero-allocation CPU reference Adam optimization loop matching GPU iterations.
	void fitCpu( std::span<const LookdevSwatchPixel> pixels, DiffLookdevFitState& state, uint32_t maxIterations,
				 float targetMse, float lrDecayPerIter ) const noexcept {
		const uint32_t pixCount = static_cast<uint32_t>( pixels.size() );
		const uint32_t numGroups = ( pixCount + kLookdevReduceGroupSize - 1u ) / kLookdevReduceGroupSize;
		DiffLookdevUniforms uStep{};
		uStep.pixelCount = pixCount;
		uStep.numGroups = numGroups;
		uStep.maxIterations = maxIterations;
		uStep.targetMse = targetMse;
		uStep.applyAdamUpdate = 1u;
		uStep.lrDecayPerIter = lrDecayPerIter;

		float grad[6]{};
		float lossSum = 0.0f;
		float weightSum = 0.0f;
		for ( uint32_t it = 0u; it < maxIterations; ++it ) {
			evaluateAdjointCpu( pixels, state, grad, lossSum, weightSum );
			applyLookdevAdamStep( &state, grad, lossSum, weightSum, uStep );
		}
		// Final post-update evaluation to stamp exact final MSE & gradients.
		uStep.applyAdamUpdate = 0u;
		evaluateAdjointCpu( pixels, state, grad, lossSum, weightSum );
		applyLookdevAdamStep( &state, grad, lossSum, weightSum, uStep );
	}

#ifdef __OBJC__
	[[nodiscard]] bool isGpuReady() const noexcept { return gpuReady_ && isEnabled(); }
	[[nodiscard]] size_t gpuAllocatedBytes() const noexcept { return gpuAllocatedBytes_; }
	[[nodiscard]] uint64_t truncatedUploadCount() const noexcept { return truncatedPixelUploadCount_; }
	[[nodiscard]] uint64_t truncatedPixelCount() const noexcept { return truncatedPixelElementCount_; }
	[[nodiscard]] uint64_t truncatedDispatchCount() const noexcept { return truncatedDispatchCount_; }
	[[nodiscard]] bool hadAnyTruncation() const noexcept {
		return truncatedPixelUploadCount_ != 0u || truncatedDispatchCount_ != 0u;
	}
	void resetTruncationCounters() noexcept {
		truncatedPixelUploadCount_ = 0u;
		truncatedPixelElementCount_ = 0u;
		truncatedDispatchCount_ = 0u;
	}

	[[nodiscard]] bool uploadSwatchPixelsStrict( std::span<const LookdevSwatchPixel> pixels,
												 std::string* errorOut = nullptr ) {
		if ( !isGpuReady() || pixelsBuf_ == nil ) {
			if ( errorOut != nullptr ) {
				detail::setErrorMessage( errorOut, "GpuDifferentiableLookdevFitter is not GPU-ready" );
			}
			return false;
		}
		if ( pixels.size() > cfg_.lookdevMaxSwatchPixels ) {
			++truncatedPixelUploadCount_;
			truncatedPixelElementCount_ += static_cast<uint64_t>( pixels.size() - cfg_.lookdevMaxSwatchPixels );
			if ( errorOut != nullptr ) {
				detail::setErrorMessage( errorOut,
										 "LookDev swatch pixel count exceeds configured lookdev_max_swatch_pixels" );
			}
			return false;
		}
		const uint32_t count = static_cast<uint32_t>( pixels.size() );
		if ( count > 0u ) {
			std::memcpy( pixelsBuf_.contents, pixels.data(), size_t( count ) * sizeof( LookdevSwatchPixel ) );
		}
		uploadedPixelCount_ = count;
		return true;
	}

	uint32_t uploadSwatchPixels( std::span<const LookdevSwatchPixel> pixels ) noexcept {
		if ( !isGpuReady() || pixelsBuf_ == nil ) {
			return 0u;
		}
		const uint32_t count =
			static_cast<uint32_t>( std::min<size_t>( pixels.size(), cfg_.lookdevMaxSwatchPixels ) );
		if ( pixels.size() > cfg_.lookdevMaxSwatchPixels ) {
			++truncatedPixelUploadCount_;
			truncatedPixelElementCount_ += static_cast<uint64_t>( pixels.size() - cfg_.lookdevMaxSwatchPixels );
		}
		if ( count > 0u ) {
			std::memcpy( pixelsBuf_.contents, pixels.data(), size_t( count ) * sizeof( LookdevSwatchPixel ) );
		}
		uploadedPixelCount_ = count;
		return count;
	}

	void uploadFitState( const DiffLookdevFitState& state ) noexcept {
		if ( !isGpuReady() || fitStateBuf_ == nil ) {
			return;
		}
		std::memcpy( fitStateBuf_.contents, &state, sizeof( DiffLookdevFitState ) );
	}

	[[nodiscard]] DiffLookdevFitState readFitState() const noexcept {
		DiffLookdevFitState out{};
		if ( fitStateBuf_ != nil ) {
			std::memcpy( &out, fitStateBuf_.contents, sizeof( DiffLookdevFitState ) );
		}
		return out;
	}

	// Zero-allocation single evaluation pass (computes MSE and analytical gradients without stepping Adam).
	bool encodeEvaluateGradients( id<MTLCommandBuffer> cmd, uint32_t pixelCount ) noexcept {
		return encodeFitIterations( cmd, pixelCount, 0u, cfg_.lookdevTargetMse, cfg_.lookdevLrDecayPerIter );
	}

	// Zero-allocation live GPU multi-iteration Adam optimization inside ONE serial compute command encoder.
	bool encodeFitIterations( id<MTLCommandBuffer> cmd, uint32_t pixelCount, uint32_t iterations, float targetMse,
							  float lrDecayPerIter ) noexcept {
		if ( !isGpuReady() || cmd == nil || psoAdjointReduce_ == nil || psoAdamStep_ == nil ) {
			return false;
		}
		const uint32_t safePixels = std::min( { pixelCount, uploadedPixelCount_, cfg_.lookdevMaxSwatchPixels } );
		if ( pixelCount > safePixels ) {
			++truncatedDispatchCount_;
		}
		if ( safePixels == 0u ) {
			return false;
		}
		const uint32_t numGroups = ( safePixels + kLookdevReduceGroupSize - 1u ) / kLookdevReduceGroupSize;
		if ( numGroups == 0u || numGroups > maxGroups_ ) {
			return false;
		}

		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		if ( enc == nil ) {
			return false;
		}

		auto encodeOnePass = [&]( uint32_t applyUpdate ) noexcept {
			DiffLookdevUniforms u{};
			u.pixelCount = safePixels;
			u.numGroups = numGroups;
			u.maxIterations = iterations;
			u.targetMse = targetMse;
			u.applyAdamUpdate = applyUpdate;
			u.lrDecayPerIter = lrDecayPerIter;

			[enc setComputePipelineState:psoAdjointReduce_];
			[enc setBytes:&u length:sizeof( u ) atIndex:0u];
			[enc setBuffer:pixelsBuf_ offset:0u atIndex:1u];
			[enc setBuffer:fitStateBuf_ offset:0u atIndex:2u];
			[enc setBuffer:partialSumsBuf_ offset:0u atIndex:3u];
			[enc dispatchThreadgroups:MTLSizeMake( numGroups, 1u, 1u )
				threadsPerThreadgroup:MTLSizeMake( kLookdevReduceGroupSize, 1u, 1u )];
			[enc memoryBarrierWithScope:MTLBarrierScopeBuffers];

			[enc setComputePipelineState:psoAdamStep_];
			[enc setBytes:&u length:sizeof( u ) atIndex:0u];
			[enc setBuffer:partialSumsBuf_ offset:0u atIndex:1u];
			[enc setBuffer:fitStateBuf_ offset:0u atIndex:2u];
			[enc dispatchThreadgroups:MTLSizeMake( 1u, 1u, 1u )
				threadsPerThreadgroup:MTLSizeMake( kLookdevAdamGroupSize, 1u, 1u )];
			[enc memoryBarrierWithScope:MTLBarrierScopeBuffers];
		};

		for ( uint32_t it = 0u; it < iterations; ++it ) {
			encodeOnePass( 1u );
		}
		// Final post-update evaluation pass so fitState.currentMse & grad reflect the final parameters.
		encodeOnePass( 0u );

		[enc endEncoding];
		return true;
	}
#endif

private:
	SimdgroupNeuralBrdfAndRelightable4DgsConfig cfg_{};
	std::vector<simd_float4> cpuPartials_{};
	uint32_t maxGroups_ = 0u;
	bool initialized_ = false;

#ifdef __OBJC__
	id<MTLDevice> device_ = nil;
	id<MTLComputePipelineState> psoAdjointReduce_ = nil;
	id<MTLComputePipelineState> psoAdamStep_ = nil;
	id<MTLBuffer> pixelsBuf_ = nil;
	id<MTLBuffer> partialSumsBuf_ = nil;
	id<MTLBuffer> fitStateBuf_ = nil;
	size_t gpuAllocatedBytes_ = 0u;
	uint32_t uploadedPixelCount_ = 0u;
	uint64_t truncatedPixelUploadCount_ = 0u;
	uint64_t truncatedPixelElementCount_ = 0u;
	uint64_t truncatedDispatchCount_ = 0u;
	bool gpuReady_ = false;
#endif
};

} // namespace engine::shaders::frontier

#endif // ORRA_ENGINE_SHADERS_FRONTIER_SIMDGROUP_NEURAL_BRDF_AND_RELIGHTABLE_4DGS_HPP
