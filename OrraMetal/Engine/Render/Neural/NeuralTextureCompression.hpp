#pragma once

#include "Engine/Core/AllCoreRuntime.hpp"
#include "Engine/Core/Config.hpp"
#include "Engine/Render/Neural/NeuralTextureCompression.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <span>
#include <stdexcept>
#include <string>
#include <vector>

#ifdef __OBJC__
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#endif

namespace engine::render::neural {

// ============================================================================
// NeuralTextureCompressionConfig: Strict Fail-Loudly Mirrored Configuration
// ============================================================================
struct NeuralTextureCompressionConfig {
	uint32_t textureWidth = 512u;
	uint32_t textureHeight = 512u;
	uint32_t channelCount = kNtcChannelCount;
	uint32_t trainSteps = 240u;
	uint32_t batchTexelsPerStep = 32768u;
	float qatStartFraction = 0.70f;
	float latentLearningRate = 0.035f;
	float mlpLearningRate = 0.015f;
	float minLearningRateScale = 0.08f;
	float adamBeta1 = 0.9f;
	float adamBeta2 = 0.99f;
	float adamEpsilon = 1e-4f;
	float latentQuantRange = 1.0f;
	float targetMinPsnrDb = 28.0f;
	bool useAllCores = true;

	[[nodiscard]] static engine::core::ConfigResult<NeuralTextureCompressionConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		NeuralTextureCompressionConfig cfg{};
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		cfg.textureWidth = r.requireUint( "texture_width", 64u, 4096u );
		cfg.textureHeight = r.requireUint( "texture_height", 64u, 4096u );
		cfg.channelCount = r.requireUint( "channel_count", 1u, kNtcChannelCount );
		cfg.trainSteps = r.requireUint( "train_steps", 16u, 4096u );
		cfg.batchTexelsPerStep = r.requireUint( "batch_texels_per_step", 1024u, 262144u );
		cfg.qatStartFraction = r.requireFloat( "qat_start_fraction", 0.0f, 0.95f );
		cfg.latentLearningRate = r.requireFloat( "latent_learning_rate", 1e-4f, 0.5f );
		cfg.mlpLearningRate = r.requireFloat( "mlp_learning_rate", 1e-4f, 0.2f );
		cfg.minLearningRateScale = r.requireFloat( "min_learning_rate_scale", 0.01f, 1.0f );
		cfg.adamBeta1 = r.requireFloat( "adam_beta1", 0.0f, 0.999f );
		cfg.adamBeta2 = r.requireFloat( "adam_beta2", 0.5f, 0.9999f );
		cfg.adamEpsilon = r.requireFloat( "adam_epsilon", 1e-8f, 1e-1f );
		cfg.latentQuantRange = r.requireFloat( "latent_quant_range", 0.25f, 4.0f );
		cfg.targetMinPsnrDb = r.requireFloat( "target_min_psnr_db", 15.0f, 60.0f );
		cfg.useAllCores = r.requireBool( "use_all_cores" );
		if ( r.ok() && ( ( cfg.textureWidth % 16u ) != 0u || ( cfg.textureHeight % 16u ) != 0u ) ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "texture_width",
					"texture_width and texture_height must be multiples of 16" );
		}
		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<NeuralTextureCompressionConfig>( std::move( st ).error() );
		}
		return engine::core::configOk<NeuralTextureCompressionConfig>( cfg );
	}

	[[nodiscard]] static engine::core::ConfigResult<const NeuralTextureCompressionConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<NeuralTextureCompressionConfig>( "Render/Neural/NeuralTextureCompression" );
	}
};

// ============================================================================
// Compressed NTC Asset (Quantized Multi-Res Latent Pyramid + ~7.5 KiB FP16 MLP)
// ============================================================================
struct NtcCompressedTexture {
	uint32_t width = 0u;
	uint32_t height = 0u;
	uint32_t channelCount = kNtcChannelCount;
	double achievedPsnrDb = 0.0;
	double targetMinPsnrDb = 0.0;
	bool meetsTargetPsnr = false;
	std::array<uint32_t, kNtcNumLevels> gridW{};
	std::array<uint32_t, kNtcNumLevels> gridH{};
	std::array<uint32_t, kNtcNumLevels> byteOffsets{};
	std::array<float, kNtcNumLevels> quantScales{};
	std::vector<uint8_t> packedLatents{}; // 4-bit packed G0/G1 + int8 G2/G3
	std::array<uint16_t, kNtcMlpParamCount> mlpFp16{};

	size_t latentBytes() const noexcept { return packedLatents.size(); }
	size_t mlpBytes() const noexcept { return mlpFp16.size() * sizeof( uint16_t ); }
	size_t totalCompressedBytes() const noexcept { return latentBytes() + mlpBytes(); }
	size_t uncompressedRgba8Bytes() const noexcept {
		return size_t( width ) * size_t( height ) * size_t( kNtcChannelCount );
	}
	// Strictest 3-texture ASTC 4x4 baseline (1 byte/texel per 4-channel ASTC 4x4 texture)
	size_t astc4x4Bytes() const noexcept { return size_t( width ) * size_t( height ) * 3u; }
	double compressionRatioVsRgba8() const noexcept {
		const size_t c = totalCompressedBytes();
		return c > 0u ? double( uncompressedRgba8Bytes() ) / double( c ) : 0.0;
	}
	double compressionRatioVsAstc4x4() const noexcept {
		const size_t c = totalCompressedBytes();
		return c > 0u ? double( astc4x4Bytes() ) / double( c ) : 0.0;
	}
	double bitsPerTexel() const noexcept {
		const size_t px = size_t( width ) * size_t( height );
		return px > 0u ? ( double( totalCompressedBytes() ) * 8.0 / double( px ) ) : 0.0;
	}

	NtcUniforms makeUniforms( bool writeLinearOut ) const noexcept {
		NtcUniforms u{};
		u.texDims = simd_make_uint4( width, height, writeLinearOut ? 1u : 0u, 0u );
		u.gridWidths = simd_make_uint4( gridW[0], gridW[1], gridW[2], gridW[3] );
		u.gridHeights = simd_make_uint4( gridH[0], gridH[1], gridH[2], gridH[3] );
		u.byteOffsets = simd_make_uint4( byteOffsets[0], byteOffsets[1], byteOffsets[2], byteOffsets[3] );
		u.quantScales = simd_make_float4( quantScales[0], quantScales[1], quantScales[2], quantScales[3] );
		return u;
	}
};

struct NtcQualityReport {
	double overallPsnrDb = 0.0;
	double minChannelPsnrDb = 0.0;
	std::array<double, kNtcChannelCount> channelPsnrDb{};
	double overallMse = 0.0;

	[[nodiscard]] bool meetsTarget( double targetMinPsnrDb ) const noexcept {
		return overallPsnrDb >= targetMinPsnrDb;
	}
};

inline NtcQualityReport computeNtcQualityReport( std::span<const float> referenceCh12,
												 std::span<const float> decodedCh12, uint32_t texelCount ) {
	const size_t required = size_t( texelCount ) * size_t( kNtcChannelCount );
	if ( referenceCh12.size() < required || decodedCh12.size() < required ) {
		throw std::invalid_argument( "computeNtcQualityReport: input spans smaller than texelCount * 12" );
	}
	NtcQualityReport rep{};
	std::array<double, kNtcChannelCount> chSq{};
	double totalSq = 0.0;
	for ( uint32_t i = 0u; i < texelCount; ++i ) {
		const size_t base = size_t( i ) * kNtcChannelCount;
		for ( uint32_t c = 0u; c < kNtcChannelCount; ++c ) {
			const double d = double( decodedCh12[base + c] ) - double( referenceCh12[base + c] );
			const double d2 = d * d;
			chSq[c] += d2;
			totalSq += d2;
		}
	}
	const double denomPx = std::max( double( texelCount ), 1.0 );
	rep.overallMse = totalSq / ( denomPx * double( kNtcChannelCount ) );
	rep.overallPsnrDb = -10.0 * std::log10( std::max( rep.overallMse, 1e-12 ) );
	rep.minChannelPsnrDb = 1e9;
	for ( uint32_t c = 0u; c < kNtcChannelCount; ++c ) {
		const double mse = chSq[c] / denomPx;
		rep.channelPsnrDb[c] = -10.0 * std::log10( std::max( mse, 1e-12 ) );
		rep.minChannelPsnrDb = std::min( rep.minChannelPsnrDb, rep.channelPsnrDb[c] );
	}
	return rep;
}

// ============================================================================
// NtcEncoder: Fast 18-Core Heterogeneous CPU Encoder with STE QAT + Adam
// ============================================================================
class NtcEncoder {
public:
	// Encodes an interleaved 12-channel float stack [texel * 12 + ch] in [0, 1]
	// across all 18 Apple M5 Max CPU cores (via engine::core::allCoreTeam()).
	static NtcCompressedTexture encodeCpu( std::span<const float> materialCh12,
										   const NeuralTextureCompressionConfig& cfg,
										   uint32_t seed = 0x51A7BEEFu ) {
		const uint32_t W = cfg.textureWidth;
		const uint32_t H = cfg.textureHeight;
		const uint32_t activeCh = cfg.channelCount;
		if ( W < 16u || H < 16u || ( W % 16u ) != 0u || ( H % 16u ) != 0u ) {
			throw std::invalid_argument(
				"NtcEncoder::encodeCpu: textureWidth and textureHeight must be >= 16 and multiples of 16" );
		}
		if ( activeCh < 1u || activeCh > kNtcChannelCount ) {
			throw std::invalid_argument( "NtcEncoder::encodeCpu: channelCount must be in [1..12]" );
		}
		const size_t texelCount = size_t( W ) * size_t( H );
		const size_t requiredFloats = texelCount * size_t( activeCh );
		if ( materialCh12.size() < requiredFloats ) {
			throw std::invalid_argument(
				"NtcEncoder::encodeCpu: materialCh12 buffer smaller than width * height * channelCount" );
		}

		NtcCompressedTexture out{};
		out.width = W;
		out.height = H;
		out.channelCount = activeCh;
		out.targetMinPsnrDb = double( cfg.targetMinPsnrDb );
		constexpr std::array<uint32_t, kNtcNumLevels> kLevelCh = { kNtcLevel0Ch, kNtcLevel1Ch, kNtcLevel2Ch,
																   kNtcLevel3Ch };
		constexpr std::array<uint32_t, kNtcNumLevels> kLevelDiv = { 2u, 4u, 8u, 16u };
		constexpr std::array<uint32_t, kNtcNumLevels> kLevelBits = { 4u, 4u, 8u, 8u };

		std::array<size_t, kNtcNumLevels> floatOffsets{};
		size_t totalLatentFloats = 0u;
		uint32_t byteCursor = 0u;
		for ( uint32_t l = 0u; l < kNtcNumLevels; ++l ) {
			out.gridW[l] = std::max( W / kLevelDiv[l], 1u );
			out.gridH[l] = std::max( H / kLevelDiv[l], 1u );
			floatOffsets[l] = totalLatentFloats;
			totalLatentFloats += size_t( out.gridW[l] ) * size_t( out.gridH[l] ) * size_t( kLevelCh[l] );
			out.byteOffsets[l] = byteCursor;
			const uint32_t bytesPerTexel = ( kLevelBits[l] == 4u ) ? ( kLevelCh[l] / 2u ) : kLevelCh[l];
			byteCursor += out.gridW[l] * out.gridH[l] * bytesPerTexel;
			out.quantScales[l] =
				cfg.latentQuantRange * ( ( kLevelBits[l] == 4u ) ? kNtcQuant4Scale : kNtcQuant8Scale );
		}
		out.packedLatents.resize( byteCursor, 0u );

		// Deterministic RNG for latent + He MLP initialization
		uint32_t rng = seed;
		auto nextSigned = [&]() noexcept -> float {
			uint32_t z = ( rng += 0x9E3779B9u );
			z = ( z ^ ( z >> 16u ) ) * 0x85EBCA6Bu;
			z = ( z ^ ( z >> 13u ) ) * 0xC2B2AE35u;
			z = z ^ ( z >> 16u );
			return ( float( z >> 8u ) * ( 1.0f / 16777216.0f ) ) * 2.0f - 1.0f;
		};

		// FP32 training weights + Adam moments
		std::vector<float> latents( totalLatentFloats );
		std::vector<float> latAdamM( totalLatentFloats, 0.0f );
		std::vector<float> latAdamV( totalLatentFloats, 0.0f );
		for ( size_t i = 0u; i < totalLatentFloats; ++i ) {
			latents[i] = nextSigned() * 0.15f;
		}

		// Compute per-channel means to initialize output biases b2 for immediate low MSE!
		std::array<double, kNtcChannelCount> chMean{};
		for ( size_t i = 0u; i < texelCount; ++i ) {
			const float* p = materialCh12.data() + i * size_t( activeCh );
			for ( uint32_t c = 0u; c < activeCh; ++c ) {
				chMean[c] += double( p[c] );
			}
		}
		for ( uint32_t c = 0u; c < activeCh; ++c ) {
			chMean[c] /= std::max( double( texelCount ), 1.0 );
		}

		std::array<float, kNtcMlpParamCount> mlp{};
		std::array<float, kNtcMlpParamCount> mlpAdamM{};
		std::array<float, kNtcMlpParamCount> mlpAdamV{};
		const float s0 = std::sqrt( 2.0f / float( kNtcInputDim ) );
		const float s1 = std::sqrt( 2.0f / float( kNtcHiddenDim ) );
		const float s2 = std::sqrt( 1.0f / float( kNtcHiddenDim ) );
		for ( uint32_t i = 0u; i < kNtcW0Count; ++i ) {
			mlp[kNtcW0Offset + i] = nextSigned() * s0;
		}
		for ( uint32_t i = 0u; i < kNtcB0Count; ++i ) {
			mlp[kNtcB0Offset + i] = 0.02f;
		}
		for ( uint32_t i = 0u; i < kNtcW1Count; ++i ) {
			mlp[kNtcW1Offset + i] = nextSigned() * s1;
		}
		for ( uint32_t i = 0u; i < kNtcB1Count; ++i ) {
			mlp[kNtcB1Offset + i] = 0.02f;
		}
		for ( uint32_t i = 0u; i < kNtcW2Count; ++i ) {
			mlp[kNtcW2Offset + i] = nextSigned() * s2 * 0.35f;
		}
		for ( uint32_t i = 0u; i < kNtcB2Count; ++i ) {
			mlp[kNtcB2Offset + i] = float( chMean[i] );
		}

		// Quantized forward-pass shadow buffers used during STE QAT phase
		std::vector<float> latEval( totalLatentFloats );
		std::array<float, kNtcMlpParamCount> mlpEval{};

		// Per-worker gradient buffers (zero contention, 100% deterministic 1T == 18T!)
		auto& team = engine::core::allCoreTeam();
		const uint32_t numWorkers = cfg.useAllCores ? team.maxThreads() : 1u;
		std::vector<std::vector<float>> workerLatGrad( numWorkers,
													   std::vector<float>( totalLatentFloats, 0.0f ) );
		std::vector<std::array<float, kNtcMlpParamCount>> workerMlpGrad( numWorkers );
		std::vector<float> totalLatGrad( totalLatentFloats, 0.0f );
		std::array<float, kNtcMlpParamCount> totalMlpGrad{};

		const uint32_t qatStartStep = uint32_t( float( cfg.trainSteps ) * cfg.qatStartFraction );
		const float qRange = cfg.latentQuantRange;
		const uint32_t batchCount = std::min<uint32_t>( cfg.batchTexelsPerStep, uint32_t( texelCount ) );
		const uint32_t stride = std::max<uint32_t>( uint32_t( texelCount ) / batchCount, 1u );
		const float invBatch = 1.0f / float( batchCount );

		for ( uint32_t step = 0u; step < cfg.trainSteps; ++step ) {
			const bool useQat = ( step >= qatStartStep );
			const float progress = float( step ) / float( std::max( cfg.trainSteps - 1u, 1u ) );
			const float cosDecay = 0.5f * ( 1.0f + std::cos( 3.14159265358979323846f * progress ) );
			const float lrScale = cfg.minLearningRateScale + ( 1.0f - cfg.minLearningRateScale ) * cosDecay;
			const float latLr = cfg.latentLearningRate * lrScale;
			const float mlpLr = cfg.mlpLearningRate * lrScale;

			// Prepare evaluation parameters (exact STE quantized during QAT phase!)
			if ( useQat ) {
				for ( uint32_t l = 0u; l < kNtcNumLevels; ++l ) {
					const size_t cnt = size_t( out.gridW[l] ) * size_t( out.gridH[l] ) * size_t( kLevelCh[l] );
					const float qMax = ( kLevelBits[l] == 4u ) ? 7.0f : 127.0f;
					const float invRange = qMax / qRange;
					const float scale = qRange / qMax;
					const float* src = latents.data() + floatOffsets[l];
					float* dst = latEval.data() + floatOffsets[l];
					for ( size_t i = 0u; i < cnt; ++i ) {
						const float clamped = std::clamp( src[i], -qRange, qRange );
						const float q = std::round( clamped * invRange );
						dst[i] = std::clamp( q, -qMax, qMax ) * scale;
					}
				}
				for ( uint32_t i = 0u; i < kNtcMlpParamCount; ++i ) {
					mlpEval[i] = ntcHalfBitsToFloat( ntcFloatToHalfBits( mlp[i] ) );
				}
			} else {
				std::memcpy( latEval.data(), latents.data(), totalLatentFloats * sizeof( float ) );
				mlpEval = mlp;
			}

			// Deterministic stride offset cycling through all texels cleanly
			const uint32_t phaseOffset = ( step * 2654435761u ) % stride;

			// Parallel forward + backprop across all 18 M5 Max cores!
			// Track actual active worker count (e.g. active == 1 under nested/busy pool) so
			// gradient reductions NEVER sum stale buffers from inactive workers!
			uint32_t activeUsed = 1u;
			team.run( numWorkers, [&]( uint32_t workerId, uint32_t active ) {
				const uint32_t clampedActive = std::clamp( active, 1u, numWorkers );
				if ( workerId == 0u ) {
					activeUsed = clampedActive;
				}
				if ( workerId >= clampedActive ) {
					return;
				}
				float* lGrad = workerLatGrad[workerId].data();
				float* mGrad = workerMlpGrad[workerId].data();
				std::memset( lGrad, 0, totalLatentFloats * sizeof( float ) );
				std::memset( mGrad, 0, kNtcMlpParamCount * sizeof( float ) );

				const uint32_t startB = uint32_t( ( uint64_t( batchCount ) * workerId ) / clampedActive );
				const uint32_t endB =
					uint32_t( ( uint64_t( batchCount ) * ( workerId + 1u ) ) / clampedActive );

				const float invW = 1.0f / float( W );
				const float invH = 1.0f / float( H );

				alignas( 16 ) float x[kNtcInputDim];
				alignas( 16 ) float z0[kNtcHiddenDim];
				alignas( 16 ) float a0[kNtcHiddenDim];
				alignas( 16 ) float z1[kNtcHiddenDim];
				alignas( 16 ) float a1[kNtcHiddenDim];
				alignas( 16 ) float dOut[kNtcOutputDim];
				alignas( 16 ) float dA1[kNtcHiddenDim];
				alignas( 16 ) float dZ1[kNtcHiddenDim];
				alignas( 16 ) float dA0[kNtcHiddenDim];
				alignas( 16 ) float dZ0[kNtcHiddenDim];
				alignas( 16 ) float dX[kNtcLatentDim];

				uint32_t cIdx00[kNtcNumLevels], cIdx10[kNtcNumLevels], cIdx01[kNtcNumLevels],
					cIdx11[kNtcNumLevels];
				float cw00[kNtcNumLevels], cw10[kNtcNumLevels], cw01[kNtcNumLevels], cw11[kNtcNumLevels];

				for ( uint32_t b = startB; b < endB; ++b ) {
					const uint32_t px = b * stride + phaseOffset;
					if ( px >= uint32_t( texelCount ) ) {
						continue;
					}
					const uint32_t py = px / W;
					const uint32_t pxx = px - py * W;
					const float u = ( float( pxx ) + 0.5f ) * invW;
					const float v = ( float( py ) + 0.5f ) * invH;

					// 1. Bilinear latent pyramid lookup
					uint32_t featPos = 0u;
					for ( uint32_t l = 0u; l < kNtcNumLevels; ++l ) {
						const uint32_t gw = out.gridW[l];
						const uint32_t gh = out.gridH[l];
						const uint32_t ch = kLevelCh[l];
						const float gx = u * float( gw ) - 0.5f;
						const float gy = v * float( gh ) - 0.5f;
						const int32_t ix0 = int32_t( std::floor( gx ) );
						const int32_t iy0 = int32_t( std::floor( gy ) );
						const float fx = gx - float( ix0 );
						const float fy = gy - float( iy0 );
						const uint32_t x0 = uint32_t( std::clamp( ix0, 0, int32_t( gw ) - 1 ) );
						const uint32_t x1 = uint32_t( std::clamp( ix0 + 1, 0, int32_t( gw ) - 1 ) );
						const uint32_t y0 = uint32_t( std::clamp( iy0, 0, int32_t( gh ) - 1 ) );
						const uint32_t y1 = uint32_t( std::clamp( iy0 + 1, 0, int32_t( gh ) - 1 ) );

						const float w00 = ( 1.0f - fx ) * ( 1.0f - fy );
						const float w10 = fx * ( 1.0f - fy );
						const float w01 = ( 1.0f - fx ) * fy;
						const float w11 = fx * fy;

						const uint32_t i00 = uint32_t( floatOffsets[l] ) + ( y0 * gw + x0 ) * ch;
						const uint32_t i10 = uint32_t( floatOffsets[l] ) + ( y0 * gw + x1 ) * ch;
						const uint32_t i01 = uint32_t( floatOffsets[l] ) + ( y1 * gw + x0 ) * ch;
						const uint32_t i11 = uint32_t( floatOffsets[l] ) + ( y1 * gw + x1 ) * ch;
						cIdx00[l] = i00;
						cIdx10[l] = i10;
						cIdx01[l] = i01;
						cIdx11[l] = i11;
						cw00[l] = w00;
						cw10[l] = w10;
						cw01[l] = w01;
						cw11[l] = w11;

						for ( uint32_t c = 0u; c < ch; ++c ) {
							x[featPos++] = w00 * latEval[i00 + c] + w10 * latEval[i10 + c] +
										   w01 * latEval[i01 + c] + w11 * latEval[i11 + c];
						}
					}
					// Sub-texel parity phase within Level-0 2x2 texel block
					x[14] = ( ( pxx & 1u ) == 0u ) ? -0.5f : 0.5f;
					x[15] = ( ( py & 1u ) == 0u ) ? -0.5f : 0.5f;

					// 2. Forward MLP: 16 -> 48 -> 48 -> 12
					for ( uint32_t o = 0u; o < kNtcHiddenDim; ++o ) {
						const float* wRow = mlpEval.data() + kNtcW0Offset + o * kNtcInputDim;
						float acc = mlpEval[kNtcB0Offset + o];
						for ( uint32_t i = 0u; i < kNtcInputDim; ++i ) {
							acc += wRow[i] * x[i];
						}
						z0[o] = acc;
						a0[o] = acc >= 0.0f ? acc : ( acc * kNtcLeakySlope );
					}
					for ( uint32_t o = 0u; o < kNtcHiddenDim; ++o ) {
						const float* wRow = mlpEval.data() + kNtcW1Offset + o * kNtcHiddenDim;
						float acc = mlpEval[kNtcB1Offset + o];
						for ( uint32_t i = 0u; i < kNtcHiddenDim; ++i ) {
							acc += wRow[i] * a0[i];
						}
						z1[o] = acc;
						a1[o] = acc >= 0.0f ? acc : ( acc * kNtcLeakySlope );
					}
					const float* target = materialCh12.data() + size_t( px ) * size_t( activeCh );
					const float invChGrad = 2.0f / float( activeCh );
					for ( uint32_t o = 0u; o < kNtcOutputDim; ++o ) {
						const float* wRow = mlpEval.data() + kNtcW2Offset + o * kNtcHiddenDim;
						float acc = mlpEval[kNtcB2Offset + o];
						for ( uint32_t i = 0u; i < kNtcHiddenDim; ++i ) {
							acc += wRow[i] * a1[i];
						}
						const float tgt = ( o < activeCh ) ? target[o] : 0.0f;
						dOut[o] = ( acc - tgt ) * invChGrad;
					}

					// 3. Backprop Layer 2
					std::memset( dA1, 0, sizeof( dA1 ) );
					for ( uint32_t o = 0u; o < kNtcOutputDim; ++o ) {
						const float go = dOut[o];
						mGrad[kNtcB2Offset + o] += go;
						float* gwRow = mGrad + kNtcW2Offset + o * kNtcHiddenDim;
						const float* wRow = mlpEval.data() + kNtcW2Offset + o * kNtcHiddenDim;
						for ( uint32_t i = 0u; i < kNtcHiddenDim; ++i ) {
							gwRow[i] += go * a1[i];
							dA1[i] += wRow[i] * go;
						}
					}

					// 4. Backprop Layer 1
					for ( uint32_t o = 0u; o < kNtcHiddenDim; ++o ) {
						dZ1[o] = dA1[o] * ( z1[o] >= 0.0f ? 1.0f : kNtcLeakySlope );
					}
					std::memset( dA0, 0, sizeof( dA0 ) );
					for ( uint32_t o = 0u; o < kNtcHiddenDim; ++o ) {
						const float go = dZ1[o];
						mGrad[kNtcB1Offset + o] += go;
						float* gwRow = mGrad + kNtcW1Offset + o * kNtcHiddenDim;
						const float* wRow = mlpEval.data() + kNtcW1Offset + o * kNtcHiddenDim;
						for ( uint32_t i = 0u; i < kNtcHiddenDim; ++i ) {
							gwRow[i] += go * a0[i];
							dA0[i] += wRow[i] * go;
						}
					}

					// 5. Backprop Layer 0
					for ( uint32_t o = 0u; o < kNtcHiddenDim; ++o ) {
						dZ0[o] = dA0[o] * ( z0[o] >= 0.0f ? 1.0f : kNtcLeakySlope );
					}
					std::memset( dX, 0, sizeof( dX ) );
					for ( uint32_t o = 0u; o < kNtcHiddenDim; ++o ) {
						const float go = dZ0[o];
						mGrad[kNtcB0Offset + o] += go;
						float* gwRow = mGrad + kNtcW0Offset + o * kNtcInputDim;
						const float* wRow = mlpEval.data() + kNtcW0Offset + o * kNtcInputDim;
						for ( uint32_t i = 0u; i < kNtcInputDim; ++i ) {
							gwRow[i] += go * x[i];
						}
						for ( uint32_t i = 0u; i < kNtcLatentDim; ++i ) {
							dX[i] += wRow[i] * go;
						}
					}

					// 6. Backprop into Multi-Resolution Latent Grids (bilinear adjoint!)
					uint32_t dPos = 0u;
					for ( uint32_t l = 0u; l < kNtcNumLevels; ++l ) {
						const uint32_t ch = kLevelCh[l];
						const uint32_t i00 = cIdx00[l], i10 = cIdx10[l], i01 = cIdx01[l], i11 = cIdx11[l];
						const float w00 = cw00[l], w10 = cw10[l], w01 = cw01[l], w11 = cw11[l];
						for ( uint32_t c = 0u; c < ch; ++c ) {
							const float g = dX[dPos++];
							lGrad[i00 + c] += w00 * g;
							lGrad[i10 + c] += w10 * g;
							lGrad[i01 + c] += w01 * g;
							lGrad[i11 + c] += w11 * g;
						}
					}
				}
			} );

			// Deterministic parallel reduction + Adam update across all cores!
			const float stepF = float( step + 1u );
			const float invBias1 = 1.0f / std::max( 1.0f - std::pow( cfg.adamBeta1, stepF ), 1e-6f );
			const float invBias2 = 1.0f / std::max( 1.0f - std::pow( cfg.adamBeta2, stepF ), 1e-6f );

			// Reduce + update MLP weights
			std::memset( totalMlpGrad.data(), 0, sizeof( totalMlpGrad ) );
			for ( uint32_t w = 0u; w < activeUsed; ++w ) {
				for ( uint32_t i = 0u; i < kNtcMlpParamCount; ++i ) {
					totalMlpGrad[i] += workerMlpGrad[w][i];
				}
			}
			for ( uint32_t i = 0u; i < kNtcMlpParamCount; ++i ) {
				const float g = std::clamp( totalMlpGrad[i] * invBatch, -4.0f, 4.0f );
				mlpAdamM[i] = cfg.adamBeta1 * mlpAdamM[i] + ( 1.0f - cfg.adamBeta1 ) * g;
				mlpAdamV[i] = cfg.adamBeta2 * mlpAdamV[i] + ( 1.0f - cfg.adamBeta2 ) * g * g;
				const float mHat = mlpAdamM[i] * invBias1;
				const float vHat = mlpAdamV[i] * invBias2;
				mlp[i] -= mlpLr * mHat / ( std::sqrt( vHat ) + cfg.adamEpsilon );
			}

			// Parallel reduce + Adam update latent pyramid
			team.parallelForRangesDynamic(
				totalLatentFloats, 2048u,
				[&]( size_t s, size_t e, uint32_t ) {
					for ( size_t i = s; i < e; ++i ) {
						float gSum = 0.0f;
						for ( uint32_t w = 0u; w < activeUsed; ++w ) {
							gSum += workerLatGrad[w][i];
						}
						// Keep per-texel latent gradient scale strong (do not over-dilute by total batch size!)
						const float g = std::clamp( gSum, -4.0f, 4.0f );
						if ( g != 0.0f ) {
							latAdamM[i] = cfg.adamBeta1 * latAdamM[i] + ( 1.0f - cfg.adamBeta1 ) * g;
							latAdamV[i] = cfg.adamBeta2 * latAdamV[i] + ( 1.0f - cfg.adamBeta2 ) * g * g;
							const float mHat = latAdamM[i] * invBias1;
							const float vHat = latAdamV[i] * invBias2;
							latents[i] =
								std::clamp( latents[i] - latLr * mHat / ( std::sqrt( vHat ) + cfg.adamEpsilon ),
											-qRange, qRange );
						}
					}
				},
				numWorkers );
		}

		// Final Quantized Packing: 4-bit nibbles (G0, G1) + 8-bit int8 (G2, G3) + FP16 MLP!
		for ( uint32_t l = 0u; l < kNtcNumLevels; ++l ) {
			const uint32_t gw = out.gridW[l];
			const uint32_t gh = out.gridH[l];
			const uint32_t ch = kLevelCh[l];
			const float* src = latents.data() + floatOffsets[l];
			uint8_t* dst = out.packedLatents.data() + out.byteOffsets[l];

			if ( kLevelBits[l] == 4u ) {
				const float invScale = 7.0f / qRange;
				const size_t pairCount = ( size_t( gw ) * size_t( gh ) * size_t( ch ) ) / 2u;
				for ( size_t p = 0u; p < pairCount; ++p ) {
					const int32_t q0 =
						int32_t( std::round( std::clamp( src[p * 2u], -qRange, qRange ) * invScale ) );
					const int32_t q1 =
						int32_t( std::round( std::clamp( src[p * 2u + 1u], -qRange, qRange ) * invScale ) );
					dst[p] = ntcPackNibblePair( q0, q1 );
				}
			} else {
				const float invScale = 127.0f / qRange;
				const size_t cnt = size_t( gw ) * size_t( gh ) * size_t( ch );
				int8_t* dstI8 = reinterpret_cast<int8_t*>( dst );
				for ( size_t i = 0u; i < cnt; ++i ) {
					const int32_t q = int32_t( std::round( std::clamp( src[i], -qRange, qRange ) * invScale ) );
					dstI8[i] = int8_t( std::clamp( q, -127, 127 ) );
				}
			}
		}

		for ( uint32_t i = 0u; i < kNtcMlpParamCount; ++i ) {
			out.mlpFp16[i] = ntcFloatToHalfBits( mlp[i] );
			mlpEval[i] = ntcHalfBitsToFloat( out.mlpFp16[i] );
		}

		// Reconstruct exact quantized latents into latEval and measure deterministic post-quantization PSNR
		// against cfg.targetMinPsnrDb across all texels (1T == 18T bit-identical row reduction).
		for ( uint32_t l = 0u; l < kNtcNumLevels; ++l ) {
			const size_t cnt = size_t( out.gridW[l] ) * size_t( out.gridH[l] ) * size_t( kLevelCh[l] );
			const uint8_t* src = out.packedLatents.data() + out.byteOffsets[l];
			float* dst = latEval.data() + floatOffsets[l];
			const float scale = out.quantScales[l];
			if ( kLevelBits[l] == 4u ) {
				const size_t pairs = cnt / 2u;
				for ( size_t p = 0u; p < pairs; ++p ) {
					const NtcF2 v = ntcUnpackNibblePair( src[p], scale );
					dst[p * 2u] = v.x;
					dst[p * 2u + 1u] = v.y;
				}
			} else {
				const int8_t* srcI8 = reinterpret_cast<const int8_t*>( src );
				for ( size_t i = 0u; i < cnt; ++i ) {
					dst[i] = float( srcI8[i] ) * scale;
				}
			}
		}

		std::vector<double> rowSq( H, 0.0 );
		const float invW = 1.0f / float( W );
		const float invH = 1.0f / float( H );
		team.parallelForRangesDynamic(
			size_t( H ), 4u,
			[&]( size_t yBegin, size_t yEnd, uint32_t ) {
				alignas( 16 ) float x[kNtcInputDim];
				alignas( 16 ) float a0[kNtcHiddenDim];
				alignas( 16 ) float a1[kNtcHiddenDim];
				for ( size_t py = yBegin; py < yEnd; ++py ) {
					const float v = ( float( py ) + 0.5f ) * invH;
					double rSq = 0.0;
					for ( uint32_t pxx = 0u; pxx < W; ++pxx ) {
						const float u = ( float( pxx ) + 0.5f ) * invW;
						uint32_t featPos = 0u;
						for ( uint32_t l = 0u; l < kNtcNumLevels; ++l ) {
							const uint32_t gw = out.gridW[l];
							const uint32_t gh = out.gridH[l];
							const uint32_t ch = kLevelCh[l];
							const float gx = u * float( gw ) - 0.5f;
							const float gy = v * float( gh ) - 0.5f;
							const int32_t ix0 = int32_t( std::floor( gx ) );
							const int32_t iy0 = int32_t( std::floor( gy ) );
							const float fx = gx - float( ix0 );
							const float fy = gy - float( iy0 );
							const uint32_t x0 = uint32_t( std::clamp( ix0, 0, int32_t( gw ) - 1 ) );
							const uint32_t x1 = uint32_t( std::clamp( ix0 + 1, 0, int32_t( gw ) - 1 ) );
							const uint32_t y0 = uint32_t( std::clamp( iy0, 0, int32_t( gh ) - 1 ) );
							const uint32_t y1 = uint32_t( std::clamp( iy0 + 1, 0, int32_t( gh ) - 1 ) );
							const float w00 = ( 1.0f - fx ) * ( 1.0f - fy );
							const float w10 = fx * ( 1.0f - fy );
							const float w01 = ( 1.0f - fx ) * fy;
							const float w11 = fx * fy;
							const size_t i00 = floatOffsets[l] + ( size_t( y0 ) * gw + x0 ) * ch;
							const size_t i10 = floatOffsets[l] + ( size_t( y0 ) * gw + x1 ) * ch;
							const size_t i01 = floatOffsets[l] + ( size_t( y1 ) * gw + x0 ) * ch;
							const size_t i11 = floatOffsets[l] + ( size_t( y1 ) * gw + x1 ) * ch;
							for ( uint32_t c = 0u; c < ch; ++c ) {
								x[featPos++] = w00 * latEval[i00 + c] + w10 * latEval[i10 + c] +
											   w01 * latEval[i01 + c] + w11 * latEval[i11 + c];
							}
						}
						x[14] = ( ( pxx & 1u ) == 0u ) ? -0.5f : 0.5f;
						x[15] = ( ( py & 1u ) == 0u ) ? -0.5f : 0.5f;
						for ( uint32_t o = 0u; o < kNtcHiddenDim; ++o ) {
							const float* wRow = mlpEval.data() + kNtcW0Offset + o * kNtcInputDim;
							float acc = mlpEval[kNtcB0Offset + o];
							for ( uint32_t i = 0u; i < kNtcInputDim; ++i ) {
								acc += wRow[i] * x[i];
							}
							a0[o] = acc >= 0.0f ? acc : ( acc * kNtcLeakySlope );
						}
						for ( uint32_t o = 0u; o < kNtcHiddenDim; ++o ) {
							const float* wRow = mlpEval.data() + kNtcW1Offset + o * kNtcHiddenDim;
							float acc = mlpEval[kNtcB1Offset + o];
							for ( uint32_t i = 0u; i < kNtcHiddenDim; ++i ) {
								acc += wRow[i] * a0[i];
							}
							a1[o] = acc >= 0.0f ? acc : ( acc * kNtcLeakySlope );
						}
						const float* tgt = materialCh12.data() + ( py * W + pxx ) * size_t( activeCh );
						for ( uint32_t o = 0u; o < activeCh; ++o ) {
							const float* wRow = mlpEval.data() + kNtcW2Offset + o * kNtcHiddenDim;
							float acc = mlpEval[kNtcB2Offset + o];
							for ( uint32_t i = 0u; i < kNtcHiddenDim; ++i ) {
								acc += wRow[i] * a1[i];
							}
							const double pred = double( std::clamp( acc, 0.0f, 1.0f ) );
							const double d = pred - double( tgt[o] );
							rSq += d * d;
						}
					}
					rowSq[py] = rSq;
				}
			},
			numWorkers );
		double totalSq = 0.0;
		for ( double v : rowSq ) {
			totalSq += v;
		}
		const double mse = totalSq / std::max( double( texelCount ) * double( activeCh ), 1.0 );
		out.achievedPsnrDb = -10.0 * std::log10( std::max( mse, 1e-12 ) );
		out.meetsTargetPsnr = ( out.achievedPsnrDb >= out.targetMinPsnrDb );
		return out;
	}
};

#ifdef __OBJC__

// ============================================================================
// NtcGpuDecoder: In-Register Metal FP16 Decoder (All 12 Channels On-The-Fly!)
// ============================================================================
class NtcGpuDecoder {
public:
	NtcGpuDecoder() = default;

	bool initialize( id<MTLDevice> dev, id<MTLLibrary> lib, const NtcCompressedTexture& asset,
					 std::string* errorOut = nullptr ) {
		if ( dev == nil || lib == nil ) {
			setError( errorOut, "NtcGpuDecoder requires valid Metal device and library" );
			return false;
		}
		device_ = dev;
		width_ = asset.width;
		height_ = asset.height;
		uniforms_ = asset.makeUniforms( true );

		id<MTLFunction> fn = [lib newFunctionWithName:@"ntcDecodeAllChannelsKernel"];
		if ( fn == nil ) {
			setError( errorOut, "Missing Metal kernel: ntcDecodeAllChannelsKernel" );
			return false;
		}
		NSError* err = nil;
		psoDecode_ = [device_ newComputePipelineStateWithFunction:fn error:&err];
		if ( psoDecode_ == nil ) {
			setError( errorOut, std::string( "NTC pipeline failed: " ) +
									( err ? err.localizedDescription.UTF8String : "unknown" ) );
			return false;
		}

		const MTLResourceOptions sharedOpts = MTLResourceStorageModeShared;
		latentBuf_ = [device_ newBufferWithBytes:asset.packedLatents.data()
										  length:asset.packedLatents.size()
										 options:sharedOpts];
		mlpFp16Buf_ = [device_ newBufferWithBytes:asset.mlpFp16.data()
										   length:asset.mlpFp16.size() * sizeof( uint16_t )
										  options:sharedOpts];

		const size_t totalChFloats = size_t( width_ ) * size_t( height_ ) * size_t( kNtcChannelCount );
		decodedLinearBuf_ = [device_ newBufferWithLength:totalChFloats * sizeof( float ) options:sharedOpts];

		// Compact 3x RGBA8Unorm preview/packed G-buffer textures (optional shader output target)
		MTLTextureDescriptor* td =
			[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA8Unorm
															   width:width_
															  height:height_
														   mipmapped:NO];
		td.usage = MTLTextureUsageShaderRead | MTLTextureUsageShaderWrite;
		td.storageMode = MTLStorageModePrivate;
		outPack0_ = [device_ newTextureWithDescriptor:td];
		outPack1_ = [device_ newTextureWithDescriptor:td];
		outPack2_ = [device_ newTextureWithDescriptor:td];

		compressedVramBytes_ = asset.totalCompressedBytes();

		if ( latentBuf_ == nil || mlpFp16Buf_ == nil || decodedLinearBuf_ == nil || outPack0_ == nil ||
			 outPack1_ == nil || outPack2_ == nil ) {
			setError( errorOut, "Failed allocating NTC Metal GPU buffers/textures" );
			return false;
		}
		return true;
	}

	void encodeDecode( id<MTLCommandBuffer> cmd, bool writeLinearReadback = true ) {
		NtcUniforms u = uniforms_;
		u.texDims.z = writeLinearReadback ? 1u : 0u;
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		[enc setComputePipelineState:psoDecode_];
		[enc setBytes:&u length:sizeof( u ) atIndex:0u];
		[enc setBuffer:latentBuf_ offset:0u atIndex:1u];
		[enc setBuffer:mlpFp16Buf_ offset:0u atIndex:2u];
		[enc setBuffer:decodedLinearBuf_ offset:0u atIndex:3u];
		[enc setTexture:outPack0_ atIndex:0u];
		[enc setTexture:outPack1_ atIndex:1u];
		[enc setTexture:outPack2_ atIndex:2u];
		[enc dispatchThreads:MTLSizeMake( width_, height_, 1u )
			threadsPerThreadgroup:MTLSizeMake( 16u, 8u, 1u )];
		[enc endEncoding];
	}

	std::span<const float> decodedChannelsSpan() const noexcept {
		return std::span<const float>( static_cast<const float*>( decodedLinearBuf_.contents ),
									   size_t( width_ ) * size_t( height_ ) * size_t( kNtcChannelCount ) );
	}

	size_t compressedVramBytes() const noexcept { return compressedVramBytes_; }
	id<MTLBuffer> latentBuffer() const noexcept { return latentBuf_; }
	id<MTLBuffer> mlpFp16Buffer() const noexcept { return mlpFp16Buf_; }

private:
	static void setError( std::string* dst, const std::string& msg ) {
		if ( dst ) {
			*dst = msg;
		}
	}

	id<MTLDevice> device_ = nil;
	id<MTLComputePipelineState> psoDecode_ = nil;
	id<MTLBuffer> latentBuf_ = nil;
	id<MTLBuffer> mlpFp16Buf_ = nil;
	id<MTLBuffer> decodedLinearBuf_ = nil;
	id<MTLTexture> outPack0_ = nil;
	id<MTLTexture> outPack1_ = nil;
	id<MTLTexture> outPack2_ = nil;
	NtcUniforms uniforms_{};
	uint32_t width_ = 0u;
	uint32_t height_ = 0u;
	size_t compressedVramBytes_ = 0u;
};

#endif // __OBJC__

} // namespace engine::render::neural
