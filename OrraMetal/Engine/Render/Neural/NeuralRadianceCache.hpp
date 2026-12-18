#pragma once

#include "Engine/Core/Config.hpp"
#include "Engine/Render/Neural/NeuralRadianceCache.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <span>
#include <string>
#include <vector>

#ifdef __OBJC__
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#endif

namespace engine::render::neural {

// ============================================================================
// NeuralRadianceCacheConfig: Strict Fail-Loudly Mirrored Configuration
// ============================================================================
struct NeuralRadianceCacheConfig {
	uint32_t inferenceWidth = 640u;
	uint32_t inferenceHeight = 360u;
	uint32_t maxTrainSamples = 4096u;
	uint32_t miniBatchesPerFrame = 4u;
	uint32_t hashLevels = kNrcHashLevels;
	uint32_t hashEntriesPerLevel = kNrcHashEntriesPerLevel;
	uint32_t baseResolution = 4u;
	uint32_t maxResolution = 128u;
	simd_float3 worldOriginCm = simd_make_float3( -400.0f, -400.0f, 0.0f );
	simd_float3 worldSpanCm = simd_make_float3( 800.0f, 800.0f, 600.0f );
	float mlpLearningRate = 0.02f;
	float hashLearningRate = 0.045f;
	float adamBeta1 = 0.9f;
	float adamBeta2 = 0.99f;
	float adamEpsilon = 1e-4f;
	float weightDecay = 1e-4f;
	float emaAlpha = 0.65f;
	float gradientClip = 4.0f;
	bool enableSelfBootstrap = true;

	[[nodiscard]] static engine::core::ConfigResult<NeuralRadianceCacheConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		NeuralRadianceCacheConfig cfg{};
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		cfg.inferenceWidth = r.requireUint( "inference_width", 32u, 3840u );
		cfg.inferenceHeight = r.requireUint( "inference_height", 32u, 2160u );
		cfg.maxTrainSamples = r.requireUint( "max_train_samples", 64u, 65536u );
		cfg.miniBatchesPerFrame = r.requireUint( "mini_batches_per_frame", 1u, 16u );
		cfg.hashLevels = r.requireUint( "hash_levels", 1u, kNrcHashLevels );
		cfg.hashEntriesPerLevel = r.requireUint( "hash_entries_per_level", 16u, kNrcHashEntriesPerLevel );
		cfg.baseResolution = r.requireUint( "base_resolution", 2u, 64u );
		cfg.maxResolution = r.requireUint( "max_resolution", 16u, 512u );
		const auto org = r.requireVec3( "world_origin_cm", -100000.0f, 100000.0f );
		const auto spn = r.requireVec3( "world_span_cm", 10.0f, 200000.0f );
		cfg.worldOriginCm = simd_make_float3( org.x, org.y, org.z );
		cfg.worldSpanCm = simd_make_float3( spn.x, spn.y, spn.z );
		cfg.mlpLearningRate = r.requireFloat( "mlp_learning_rate", 1e-4f, 0.5f );
		cfg.hashLearningRate = r.requireFloat( "hash_learning_rate", 1e-4f, 1.0f );
		cfg.adamBeta1 = r.requireFloat( "adam_beta1", 0.0f, 0.999f );
		cfg.adamBeta2 = r.requireFloat( "adam_beta2", 0.5f, 0.9999f );
		cfg.adamEpsilon = r.requireFloat( "adam_epsilon", 1e-8f, 1e-1f );
		cfg.weightDecay = r.requireFloat( "weight_decay", 0.0f, 0.1f );
		cfg.emaAlpha = r.requireFloat( "ema_alpha", 0.01f, 1.0f );
		cfg.gradientClip = r.requireFloat( "gradient_clip", 0.1f, 100.0f );
		cfg.enableSelfBootstrap = r.requireBool( "enable_self_bootstrap" );
		if ( r.ok() && ( cfg.hashEntriesPerLevel & ( cfg.hashEntriesPerLevel - 1u ) ) != 0u ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "hash_entries_per_level",
					"hash_entries_per_level must be a power of two" );
		}
		if ( r.ok() && cfg.maxResolution < cfg.baseResolution ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "max_resolution",
					"max_resolution must be >= base_resolution" );
		}
		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<NeuralRadianceCacheConfig>( std::move( st ).error() );
		}
		return engine::core::configOk<NeuralRadianceCacheConfig>( cfg );
	}

	[[nodiscard]] static engine::core::ConfigResult<const NeuralRadianceCacheConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<NeuralRadianceCacheConfig>( "Render/Neural/NeuralRadianceCache" );
	}
};

// Exact persistent GPU model + online optimizer memory footprint breakdown
struct NrcMemoryFootprint {
	size_t inferenceHashBytes = 0u; // FP16 multi-resolution spatial hash grid
	size_t inferenceMlpBytes = 0u;	// FP16 2-hidden-layer MLP weights + biases
	size_t trainingHashBytes = 0u;	// FP32 master + grad + hit counters
	size_t trainingMlpBytes = 0u;	// FP32 master + Adam m/v + grad
	size_t totalModelVramBytes() const noexcept {
		return inferenceHashBytes + inferenceMlpBytes + trainingHashBytes + trainingMlpBytes;
	}
	size_t inferenceOnlyBytes() const noexcept { return inferenceHashBytes + inferenceMlpBytes; }
};

inline NrcMemoryFootprint computeNrcMemoryFootprint() noexcept {
	NrcMemoryFootprint m{};
	m.inferenceHashBytes = size_t( kNrcHashTotalFloats ) * sizeof( uint16_t ); // 12,288 B
	m.inferenceMlpBytes = size_t( kNrcMlpParamCount ) * sizeof( uint16_t );	   // 4,480 B
	m.trainingHashBytes = size_t( kNrcHashTotalFloats ) * sizeof( float ) * 2u +
						  size_t( kNrcHashTotalFloats ) * sizeof( uint16_t ); // 61,440 B
	m.trainingMlpBytes = size_t( kNrcMlpParamCount ) * sizeof( float ) * 4u;  // 35,840 B
	return m; // Total = 114,048 B = 111.375 KiB (< 128 KiB!)
}

inline NrcQuery makeNrcQuery( simd_float3 posCm, simd_float3 viewDir, simd_float3 normal,
							  float roughness ) noexcept {
	NrcQuery q{};
	q.posRough = simd_make_float4( posCm, std::clamp( roughness, 0.02f, 1.0f ) );
	const simd_float3 vd = simd_normalize( viewDir );
	const simd_float3 nn = simd_normalize( normal );
	q.dirNormValid = simd_make_float4( vd, 1.0f );
	q.normalPad = simd_make_float4( nn, 0.0f );
	return q;
}

inline NrcTrainSample
makeNrcTrainSample( simd_float3 posCm, simd_float3 viewDir, simd_float3 normal, float roughness,
					simd_float3 targetRgb, float weight = 1.0f, bool hasTailBootstrap = false,
					simd_float3 tailPosCm = simd_make_float3( 0.0f, 0.0f, 0.0f ), float tailRoughness = 0.5f,
					simd_float3 tailThroughput = simd_make_float3( 0.0f, 0.0f, 0.0f ),
					simd_float3 tailViewDir = simd_make_float3( 0.0f, 0.0f, 0.0f ),
					simd_float3 tailNormal = simd_make_float3( 0.0f, 0.0f, 0.0f ) ) noexcept {
	const simd_float3 primaryDir = simd_normalize( viewDir );
	const simd_float3 primaryNorm = simd_normalize( normal );
	const simd_float3 resolvedTailDir =
		( simd_length_squared( tailViewDir ) > 1e-8f ) ? simd_normalize( tailViewDir ) : primaryDir;
	const simd_float3 resolvedTailNorm =
		( simd_length_squared( tailNormal ) > 1e-8f ) ? simd_normalize( tailNormal ) : primaryNorm;
	const uint32_t tailDirOct = nrcPackOct28( resolvedTailDir );
	const uint32_t tailNormOct = nrcPackOct28( resolvedTailNorm );
	float tailDirBitsF = 0.0f;
	float tailNormBitsF = 0.0f;
	std::memcpy( &tailDirBitsF, &tailDirOct, sizeof( tailDirBitsF ) );
	std::memcpy( &tailNormBitsF, &tailNormOct, sizeof( tailNormBitsF ) );

	NrcTrainSample s{};
	s.posRough = simd_make_float4( posCm, std::clamp( roughness, 0.02f, 1.0f ) );
	s.dirWeight = simd_make_float4( primaryDir, weight );
	s.normalPad = simd_make_float4( primaryNorm, hasTailBootstrap ? 1.0f : 0.0f );
	s.targetRgbPad = simd_make_float4( targetRgb, tailDirBitsF );
	s.tailPosRough = simd_make_float4( tailPosCm, std::clamp( tailRoughness, 0.02f, 1.0f ) );
	s.tailThroughputDir = simd_make_float4( tailThroughput, tailNormBitsF );
	return s;
}

#ifdef __OBJC__

// ============================================================================
// NeuralRadianceCacheEngine: Zero-Alloc Online GPU Trainer & Fast Inferencer
// ============================================================================
class NeuralRadianceCacheEngine {
public:
	NeuralRadianceCacheEngine() = default;

	bool initialize( id<MTLDevice> dev, id<MTLLibrary> lib, const NeuralRadianceCacheConfig& cfg,
					 std::string* errorOut = nullptr ) {
		if ( dev == nil || lib == nil ) {
			setError( errorOut, "NeuralRadianceCacheEngine requires valid Metal device and library" );
			return false;
		}
		device_ = dev;
		cfg_ = cfg;
		stepIndex_ = 0u;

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

		psoTrain_ = makePipe( @"nrcTrainKernel" );
		psoOptimize_ = makePipe( @"nrcOptimizeKernel" );
		psoInfer_ = makePipe( @"nrcInferKernel" );
		if ( psoTrain_ == nil || psoOptimize_ == nil || psoInfer_ == nil ) {
			return false;
		}

		const MTLResourceOptions sharedOpts = MTLResourceStorageModeShared;

		// 1. Compact L2/SLC-resident Neural Model + Online Optimizer State (~111.4 KiB!)
		hashFp16Buf_ =
			[device_ newBufferWithLength:size_t( kNrcHashTotalFloats ) * sizeof( uint16_t ) options:sharedOpts];
		hashMasterBuf_ =
			[device_ newBufferWithLength:size_t( kNrcHashTotalFloats ) * sizeof( float ) options:sharedOpts];
		hashGradBuf_ =
			[device_ newBufferWithLength:size_t( kNrcHashTotalFloats ) * sizeof( float ) options:sharedOpts];
		hashRmsFp16Buf_ =
			[device_ newBufferWithLength:size_t( kNrcHashTotalFloats ) * sizeof( uint16_t ) options:sharedOpts];

		mlpFp16Buf_ =
			[device_ newBufferWithLength:size_t( kNrcMlpParamCount ) * sizeof( uint16_t ) options:sharedOpts];
		mlpMasterBuf_ =
			[device_ newBufferWithLength:size_t( kNrcMlpParamCount ) * sizeof( float ) options:sharedOpts];
		mlpAdamMBuf_ =
			[device_ newBufferWithLength:size_t( kNrcMlpParamCount ) * sizeof( float ) options:sharedOpts];
		mlpAdamVBuf_ =
			[device_ newBufferWithLength:size_t( kNrcMlpParamCount ) * sizeof( float ) options:sharedOpts];
		mlpGradBuf_ =
			[device_ newBufferWithLength:size_t( kNrcMlpParamCount ) * sizeof( float ) options:sharedOpts];

		// 2. Transient training batch, query batch, stats, and inference HDR output texture
		trainSampleBuf_ = [device_ newBufferWithLength:size_t( cfg_.maxTrainSamples ) * sizeof( NrcTrainSample )
											   options:sharedOpts];
		const size_t pixelCount = size_t( cfg_.inferenceWidth ) * size_t( cfg_.inferenceHeight );
		queryBuf_ = [device_ newBufferWithLength:pixelCount * sizeof( NrcQuery ) options:sharedOpts];
		inferOutBuf_ = [device_ newBufferWithLength:pixelCount * sizeof( simd_float4 ) options:sharedOpts];
		statsBuf_ = [device_ newBufferWithLength:sizeof( NrcTrainStats ) options:sharedOpts];

		MTLTextureDescriptor* td =
			[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA16Float
															   width:cfg_.inferenceWidth
															  height:cfg_.inferenceHeight
														   mipmapped:NO];
		td.usage = MTLTextureUsageShaderRead | MTLTextureUsageShaderWrite;
		td.storageMode = MTLStorageModePrivate;
		radianceTex_ = [device_ newTextureWithDescriptor:td];

		if ( hashFp16Buf_ == nil || hashMasterBuf_ == nil || hashGradBuf_ == nil || hashRmsFp16Buf_ == nil ||
			 mlpFp16Buf_ == nil || mlpMasterBuf_ == nil || mlpAdamMBuf_ == nil || mlpAdamVBuf_ == nil ||
			 mlpGradBuf_ == nil || trainSampleBuf_ == nil || queryBuf_ == nil || inferOutBuf_ == nil ||
			 statsBuf_ == nil || radianceTex_ == nil ) {
			setError( errorOut, "Failed allocating NRC Metal GPU buffers/textures" );
			return false;
		}

		resetWeights( 0xC0FFEE42u );
		return true;
	}

	// Deterministic He / Instant-NGP initialization of hash grid and MLP weights
	void resetWeights( uint32_t seed = 0xC0FFEE42u ) noexcept {
		uint32_t state = seed;
		auto nextUnit = [&]() noexcept -> float {
			uint32_t z = ( state += 0x9E3779B9u );
			z = ( z ^ ( z >> 16u ) ) * 0x85EBCA6Bu;
			z = ( z ^ ( z >> 13u ) ) * 0xC2B2AE35u;
			z = z ^ ( z >> 16u );
			return ( float( z >> 8u ) * ( 1.0f / 16777216.0f ) ) * 2.0f - 1.0f;
		};

		float* hMaster = static_cast<float*>( hashMasterBuf_.contents );
		uint16_t* hFp16 = static_cast<uint16_t*>( hashFp16Buf_.contents );
		for ( uint32_t i = 0u; i < kNrcHashTotalFloats; ++i ) {
			const float v = nextUnit() * 1e-3f; // Instant-NGP small uniform [-1e-3, 1e-3]
			hMaster[i] = v;
			hFp16[i] = nrcFloatToHalfBits( v );
		}
		std::memset( hashGradBuf_.contents, 0, size_t( kNrcHashTotalFloats ) * sizeof( float ) );
		std::memset( hashRmsFp16Buf_.contents, 0, size_t( kNrcHashTotalFloats ) * sizeof( uint16_t ) );

		float* mMaster = static_cast<float*>( mlpMasterBuf_.contents );
		uint16_t* mFp16 = static_cast<uint16_t*>( mlpFp16Buf_.contents );
		std::memset( mMaster, 0, size_t( kNrcMlpParamCount ) * sizeof( float ) );
		const float s0 = std::sqrt( 6.0f / float( kNrcInputDim ) );
		const float s1 = std::sqrt( 6.0f / float( kNrcHiddenDim ) );
		const float s2 = std::sqrt( 3.0f / float( kNrcHiddenDim ) );
		for ( uint32_t i = 0u; i < kNrcW0Count; ++i ) {
			mMaster[kNrcW0Offset + i] = nextUnit() * s0 * 0.5f;
		}
		for ( uint32_t i = 0u; i < kNrcB0Count; ++i ) {
			mMaster[kNrcB0Offset + i] = 0.02f;
		}
		for ( uint32_t i = 0u; i < kNrcW1Count; ++i ) {
			mMaster[kNrcW1Offset + i] = nextUnit() * s1 * 0.5f;
		}
		for ( uint32_t i = 0u; i < kNrcB1Count; ++i ) {
			mMaster[kNrcB1Offset + i] = 0.02f;
		}
		for ( uint32_t i = 0u; i < kNrcW2Count; ++i ) {
			mMaster[kNrcW2Offset + i] = nextUnit() * s2 * 0.25f;
		}
		for ( uint32_t i = 0u; i < kNrcB2Count; ++i ) {
			mMaster[kNrcB2Offset + i] = 0.05f;
		}
		for ( uint32_t i = 0u; i < kNrcMlpParamCount; ++i ) {
			mFp16[i] = nrcFloatToHalfBits( mMaster[i] );
		}
		std::memset( mlpAdamMBuf_.contents, 0, size_t( kNrcMlpParamCount ) * sizeof( float ) );
		std::memset( mlpAdamVBuf_.contents, 0, size_t( kNrcMlpParamCount ) * sizeof( float ) );
		std::memset( mlpGradBuf_.contents, 0, size_t( kNrcMlpParamCount ) * sizeof( float ) );
		std::memset( statsBuf_.contents, 0, sizeof( NrcTrainStats ) );
		stepIndex_ = 0u;
	}

	uint32_t uploadTrainingBatch( std::span<const NrcTrainSample> samples ) noexcept {
		const uint32_t count = std::min<uint32_t>( uint32_t( samples.size() ), cfg_.maxTrainSamples );
		if ( count > 0u ) {
			std::memcpy( trainSampleBuf_.contents, samples.data(), size_t( count ) * sizeof( NrcTrainSample ) );
		}
		return count;
	}

	uint32_t uploadInferenceQueries( std::span<const NrcQuery> queries ) noexcept {
		const size_t maxPixels = size_t( cfg_.inferenceWidth ) * size_t( cfg_.inferenceHeight );
		const uint32_t count = uint32_t( std::min( queries.size(), maxPixels ) );
		if ( count > 0u ) {
			std::memcpy( queryBuf_.contents, queries.data(), size_t( count ) * sizeof( NrcQuery ) );
		}
		return count;
	}

	// Encodes online training backprop + FP32 Adam / FP16 RMSProp + EMA FP16 sync in one command encoder!
	// Splits training suffixes into `miniBatchesPerFrame` (default 4, per Mueller et al. NRC) for fast
	// convergence!
	void encodeTrainStep( id<MTLCommandBuffer> cmd, uint32_t sampleCount, bool useSelfBootstrap = false ) {
		if ( sampleCount == 0u ) {
			return;
		}
		NrcTrainStats* st = static_cast<NrcTrainStats*>( statsBuf_.contents );
		st->lossSum = 0.0f;
		st->sampleCount = sampleCount;

		const uint32_t numMini = std::clamp( cfg_.miniBatchesPerFrame, 1u, std::max( sampleCount / 32u, 1u ) );
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];

		for ( uint32_t mb = 0u; mb < numMini; ++mb ) {
			const uint32_t startIdx = ( sampleCount * mb ) / numMini;
			const uint32_t endIdx = ( sampleCount * ( mb + 1u ) ) / numMini;
			const uint32_t mbCount = endIdx - startIdx;
			if ( mbCount == 0u ) {
				continue;
			}
			++stepIndex_;
			st->stepIndex = stepIndex_;

			NrcUniforms u = makeUniforms( mbCount, useSelfBootstrap && cfg_.enableSelfBootstrap );
			u.dimsAndCounts.x = startIdx; // Pass mini-batch start sample offset to nrcTrainKernel

			if ( mb > 0u ) {
				[enc memoryBarrierWithScope:MTLBarrierScopeBuffers];
			}

			// Pass 1: Forward + Analytical Backprop + 32-lane SIMD-group & 128-thread TG reduction
			[enc setComputePipelineState:psoTrain_];
			[enc setBytes:&u length:sizeof( u ) atIndex:0u];
			[enc setBuffer:trainSampleBuf_ offset:0u atIndex:1u];
			[enc setBuffer:hashMasterBuf_ offset:0u atIndex:2u];
			[enc setBuffer:mlpMasterBuf_ offset:0u atIndex:3u];
			[enc setBuffer:hashGradBuf_ offset:0u atIndex:4u];
			[enc setBuffer:mlpGradBuf_ offset:0u atIndex:5u];
			[enc setBuffer:statsBuf_ offset:0u atIndex:6u];
			[enc setBuffer:hashFp16Buf_ offset:0u atIndex:7u];
			[enc setBuffer:mlpFp16Buf_ offset:0u atIndex:8u];
			const NSUInteger tgTrain = 128u;
			const NSUInteger gridTrain = ( ( mbCount + tgTrain - 1u ) / tgTrain ) * tgTrain;
			[enc dispatchThreads:MTLSizeMake( gridTrain, 1u, 1u )
				threadsPerThreadgroup:MTLSizeMake( tgTrain, 1u, 1u )];

			// Pass 2: FP32 Adam (MLP) + Scale-Invariant FP16 RMSProp (Hash Grid) + EMA FP16 sync
			[enc memoryBarrierWithScope:MTLBarrierScopeBuffers];
			[enc setComputePipelineState:psoOptimize_];
			[enc setBytes:&u length:sizeof( u ) atIndex:0u];
			[enc setBuffer:hashMasterBuf_ offset:0u atIndex:1u];
			[enc setBuffer:hashFp16Buf_ offset:0u atIndex:2u];
			[enc setBuffer:hashGradBuf_ offset:0u atIndex:3u];
			[enc setBuffer:hashRmsFp16Buf_ offset:0u atIndex:4u];
			[enc setBuffer:mlpMasterBuf_ offset:0u atIndex:5u];
			[enc setBuffer:mlpFp16Buf_ offset:0u atIndex:6u];
			[enc setBuffer:mlpAdamMBuf_ offset:0u atIndex:7u];
			[enc setBuffer:mlpAdamVBuf_ offset:0u atIndex:8u];
			[enc setBuffer:mlpGradBuf_ offset:0u atIndex:9u];
			const uint32_t totalWorkItems = kNrcHashTotalFloats + kNrcMlpParamCount;
			[enc dispatchThreads:MTLSizeMake( totalWorkItems, 1u, 1u )
				threadsPerThreadgroup:MTLSizeMake( 256u, 1u, 1u )];
		}
		[enc endEncoding];
	}

	// Encodes fast full-screen FP16 inference pass writing HDR radiance texture + linear buffer
	void encodeInference( id<MTLCommandBuffer> cmd, uint32_t width = 0u, uint32_t height = 0u,
						  bool writeLinearBuffer = true ) {
		const uint32_t w = width > 0u ? std::min( width, cfg_.inferenceWidth ) : cfg_.inferenceWidth;
		const uint32_t h = height > 0u ? std::min( height, cfg_.inferenceHeight ) : cfg_.inferenceHeight;
		NrcUniforms u = makeUniforms( 0u, false );
		u.dimsAndCounts.x = w;
		u.dimsAndCounts.y = h;
		u.dimsAndCounts.z = writeLinearBuffer ? 1u : 0u;

		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		[enc setComputePipelineState:psoInfer_];
		[enc setBytes:&u length:sizeof( u ) atIndex:0u];
		[enc setBuffer:queryBuf_ offset:0u atIndex:1u];
		[enc setBuffer:hashFp16Buf_ offset:0u atIndex:2u];
		[enc setBuffer:mlpFp16Buf_ offset:0u atIndex:3u];
		[enc setBuffer:inferOutBuf_ offset:0u atIndex:4u];
		[enc setTexture:radianceTex_ atIndex:0u];
		[enc dispatchThreads:MTLSizeMake( w, h, 1u ) threadsPerThreadgroup:MTLSizeMake( 16u, 8u, 1u )];
		[enc endEncoding];
	}

	std::span<const simd_float4> inferenceOutputSpan( uint32_t count ) const noexcept {
		const size_t maxPixels = size_t( cfg_.inferenceWidth ) * size_t( cfg_.inferenceHeight );
		return std::span<const simd_float4>( static_cast<const simd_float4*>( inferOutBuf_.contents ),
											 std::min<size_t>( count, maxPixels ) );
	}

	float lastBatchMse() const noexcept {
		const NrcTrainStats* st = static_cast<const NrcTrainStats*>( statsBuf_.contents );
		return st->sampleCount > 0u ? ( st->lossSum / float( st->sampleCount ) ) : 0.0f;
	}

	uint32_t stepIndex() const noexcept { return stepIndex_; }
	id<MTLTexture> radianceTexture() const noexcept { return radianceTex_; }
	id<MTLBuffer> hashFp16Buffer() const noexcept { return hashFp16Buf_; }
	id<MTLBuffer> mlpFp16Buffer() const noexcept { return mlpFp16Buf_; }

	NrcMemoryFootprint memoryFootprint() const noexcept { return computeNrcMemoryFootprint(); }
	size_t modelVramBytes() const noexcept { return computeNrcMemoryFootprint().totalModelVramBytes(); }

private:
	static void setError( std::string* dst, const std::string& msg ) {
		if ( dst ) {
			*dst = msg;
		}
	}

	NrcUniforms makeUniforms( uint32_t trainCount, bool bootstrap ) const noexcept {
		const uint32_t step = std::max( stepIndex_, 1u );
		const double stepD = static_cast<double>( step );
		const float denom1 = std::max(
			static_cast<float>( 1.0 - std::pow( static_cast<double>( cfg_.adamBeta1 ), stepD ) ), 1e-6f );
		const float denom2 = std::max(
			static_cast<float>( 1.0 - std::pow( static_cast<double>( cfg_.adamBeta2 ), stepD ) ), 1e-6f );

		NrcUniforms u{};
		u.dimsAndCounts = simd_make_uint4( cfg_.inferenceWidth, cfg_.inferenceHeight, trainCount, step );
		u.hashMeta = simd_make_uint4( cfg_.hashLevels, cfg_.hashEntriesPerLevel, cfg_.baseResolution,
									  cfg_.maxResolution );
		u.worldOriginCm = simd_make_float4( cfg_.worldOriginCm, cfg_.emaAlpha );
		u.worldInvSpan = simd_make_float4( 1.0f / std::max( cfg_.worldSpanCm.x, 1e-3f ),
										   1.0f / std::max( cfg_.worldSpanCm.y, 1e-3f ),
										   1.0f / std::max( cfg_.worldSpanCm.z, 1e-3f ), cfg_.gradientClip );
		u.optParams =
			simd_make_float4( cfg_.mlpLearningRate, cfg_.hashLearningRate, cfg_.adamBeta1, cfg_.adamBeta2 );
		u.regParams = simd_make_float4( cfg_.adamEpsilon, cfg_.weightDecay, bootstrap ? 1.0f : 0.0f,
										trainCount > 0u ? ( 1.0f / float( trainCount ) ) : 0.0f );
		u.invOneMinusBeta1Pow = 1.0f / denom1;
		u.invOneMinusBeta2Pow = 1.0f / denom2;
		u.adamBiasPad0 = 0.0f;
		u.adamBiasPad1 = 0.0f;
		return u;
	}

	id<MTLDevice> device_ = nil;
	NeuralRadianceCacheConfig cfg_{};
	uint32_t stepIndex_ = 0u;

	id<MTLComputePipelineState> psoTrain_ = nil;
	id<MTLComputePipelineState> psoOptimize_ = nil;
	id<MTLComputePipelineState> psoInfer_ = nil;

	id<MTLBuffer> hashFp16Buf_ = nil;
	id<MTLBuffer> hashMasterBuf_ = nil;
	id<MTLBuffer> hashGradBuf_ = nil;
	id<MTLBuffer> hashRmsFp16Buf_ = nil;

	id<MTLBuffer> mlpFp16Buf_ = nil;
	id<MTLBuffer> mlpMasterBuf_ = nil;
	id<MTLBuffer> mlpAdamMBuf_ = nil;
	id<MTLBuffer> mlpAdamVBuf_ = nil;
	id<MTLBuffer> mlpGradBuf_ = nil;

	id<MTLBuffer> trainSampleBuf_ = nil;
	id<MTLBuffer> queryBuf_ = nil;
	id<MTLBuffer> inferOutBuf_ = nil;
	id<MTLBuffer> statsBuf_ = nil;
	id<MTLTexture> radianceTex_ = nil;
};

#endif // __OBJC__

} // namespace engine::render::neural
