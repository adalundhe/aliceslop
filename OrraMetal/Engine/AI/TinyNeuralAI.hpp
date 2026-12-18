#pragma once

#include "Engine/Core/AllCoreRuntime.hpp"
#include "Engine/Core/Config.hpp"
#include "Engine/Core/Effect.hpp"
#include "Engine/Core/Entity.hpp"
#include "Engine/Core/EventBus.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <span>
#include <type_traits>
#include <vector>

#if defined( __ARM_NEON ) && defined( __aarch64__ )
#include <arm_neon.h>
#endif

namespace engine::ai {

// ============================================================================
// Zero-Dependency Deterministic ARM64 NEON INT8 / FP16 Quantized Tiny Neural
// Policy Engine (MLP & GRU) + Imitation Replay Recorder
//
// - Decima Resources vs Instances: immutable shared `NeuralPolicyResource`
//   (per-row symmetric int8_t quantized weights + FP32 row scales + biases,
//   or IEEE-754 FP16 weights = ~8-32 KiB shared across thousands of agents!)
//   paired with a tiny 128-byte per-agent `GruHiddenState` (1 cache line!).
// - Hand-tuned 4-wide ARM64 NEON `vdotq_s32` / `vmlal_s16` matrix-vector
//   kernel with Padé minimax polynomial tanh/sigmoid/ReLU/SiLU activations
//   (< 1-3 us/agent, 0 heap allocations, bitwise deterministic 1T == 18T!).
// - Supports Micro-Spacing / Combat Footwork Policy, Locomotion Style
//   Modulator (value-compatible with MotionMatcher without forced coupling),
//   and a zero-alloc Experience Replay Trajectory Recorder (`ImitationSample`
//   ring buffer with checksummed binary export/import round-trip).
// - Strict opt-in Decima Entity trait (`NeuralPolicyComponent`): 0 bytes and
//   0 cycles for entities that omit it.
// ============================================================================

inline constexpr size_t kMaxNeuralLayers = 4u;
inline constexpr size_t kMaxNeuralWidth = 128u;
inline constexpr size_t kMaxGruHiddenDim = 32u;
inline constexpr size_t kMaxImitationObsDim = 16u;
inline constexpr size_t kMaxImitationActDim = 8u;
inline constexpr uint32_t kReplayBinaryMagic = 0x4F524E50u; // "ORNP"
inline constexpr uint32_t kReplayBinaryVersion = 1u;

enum class NeuralQuantMode : uint8_t {
	Int8Symmetric = 0,
	Fp16 = 1,
};

enum class NeuralActivation : uint8_t {
	Linear = 0,
	ReLU = 1,
	Tanh = 2,
	Sigmoid = 3,
	SiLU = 4,
};

enum class NeuralLayerKind : uint8_t {
	Dense = 0,
	Gru = 1,
};

struct TinyNeuralAiConfig {
	uint32_t maxSharedPolicies = 32u;
	uint32_t maxNeuralLayers = static_cast<uint32_t>( kMaxNeuralLayers );
	uint32_t maxNeuralWidth = static_cast<uint32_t>( kMaxNeuralWidth );
	uint32_t maxGruHiddenDim = static_cast<uint32_t>( kMaxGruHiddenDim );
	uint32_t replayRingCapacity = 1024u;
	uint32_t parallelMinBatchAgents = 32u;
	float defaultActionClamp = 1.0f;
	float footworkMaxRadialDeltaM = 1.8f;
	float footworkMaxStrafeMps = 3.2f;
	float locoWeightScaleMin = 0.50f;
	float locoWeightScaleMax = 1.80f;
	float locoSwitchRatioMin = 0.72f;
	float locoSwitchRatioMax = 0.96f;
	bool preferFp16Weights = false;

	[[nodiscard]] static engine::core::ConfigResult<TinyNeuralAiConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		TinyNeuralAiConfig cfg{};
		cfg.maxSharedPolicies = r.requireUint( "max_shared_policies", 1u, 65536u );
		if ( obj.contains( "max_neural_layers" ) )
			cfg.maxNeuralLayers = r.requireUint( "max_neural_layers", 1u, 32u );
		if ( obj.contains( "max_neural_width" ) )
			cfg.maxNeuralWidth = r.requireUint( "max_neural_width", 8u, 2048u );
		if ( obj.contains( "max_gru_hidden_dim" ) )
			cfg.maxGruHiddenDim = r.requireUint( "max_gru_hidden_dim", 4u, 512u );
		cfg.replayRingCapacity = r.requireUint( "replay_ring_capacity", 16u, 16777216u );
		cfg.parallelMinBatchAgents = r.requireUint( "parallel_min_batch_agents", 1u, 65536u );
		cfg.defaultActionClamp = r.requireFloat( "default_action_clamp", 0.1f, 100.0f );
		cfg.footworkMaxRadialDeltaM = r.requireFloat( "footwork_max_radial_delta_m", 0.1f, 10.0f );
		cfg.footworkMaxStrafeMps = r.requireFloat( "footwork_max_strafe_mps", 0.1f, 15.0f );
		cfg.locoWeightScaleMin = r.requireFloat( "loco_weight_scale_min", 0.05f, 2.0f );
		cfg.locoWeightScaleMax = r.requireFloat( "loco_weight_scale_max", 0.5f, 5.0f );
		cfg.locoSwitchRatioMin = r.requireFloat( "loco_switch_ratio_min", 0.2f, 0.99f );
		cfg.locoSwitchRatioMax = r.requireFloat( "loco_switch_ratio_max", 0.3f, 1.0f );
		cfg.preferFp16Weights = r.requireBool( "prefer_fp16_weights" );

		if ( r.ok() && cfg.locoWeightScaleMin >= cfg.locoWeightScaleMax ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "loco_weight_scale_min",
					"loco_weight_scale_min must be < loco_weight_scale_max" );
		}
		if ( r.ok() && cfg.locoSwitchRatioMin >= cfg.locoSwitchRatioMax ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "loco_switch_ratio_min",
					"loco_switch_ratio_min must be < loco_switch_ratio_max" );
		}
		if ( auto st = r.finishStrict(); !st )
			return engine::core::configErr<TinyNeuralAiConfig>( std::move( st ).error() );
		return engine::core::configOk<TinyNeuralAiConfig>( cfg );
	}

	[[nodiscard]] static engine::core::ConfigResult<const TinyNeuralAiConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<TinyNeuralAiConfig>( "AI/TinyNeuralAI" );
	}
};

// Exact 128-byte per-agent recurrent GRU hidden state (1 M5 Max cache line, 16 B NEON aligned!).
struct alignas( 16 ) GruHiddenState {
	std::array<float, kMaxGruHiddenDim> h{};

	void reset() noexcept { h.fill( 0.0f ); }
};
static_assert( sizeof( GruHiddenState ) == 128u );
static_assert( sizeof( GruHiddenState ) <= 128u );
static_assert( std::is_trivially_copyable_v<GruHiddenState> );

// Dynamic recurrent GRU hidden state for networks configured above kMaxGruHiddenDim (32).
struct DynamicGruHiddenState {
	std::vector<float> h{};

	explicit DynamicGruHiddenState( size_t dim = kMaxGruHiddenDim ) : h( dim, 0.0f ) {}
	void resize( size_t dim ) { h.assign( dim, 0.0f ); }
	void reset() noexcept { std::fill( h.begin(), h.end(), 0.0f ); }
};

// Optional pre-allocated scratch for 0-alloc evaluation of wide networks (> 128 width or > 32 GRU dim).
struct NeuralEvalScratch {
	std::vector<float> bufA{};
	std::vector<float> bufB{};
	std::vector<float> concatBuf{};
	std::vector<float> gateBuf{};
	std::vector<float> prevH{};
	std::vector<float> fp16Pad{};
	std::vector<int8_t> xqBuf{};

	void reserveFor( uint32_t maxWidth, uint32_t maxGruDim ) {
		const uint32_t w = ( std::max<uint32_t>( maxWidth, 16u ) + 15u ) & ~15u;
		const uint32_t g = std::max<uint32_t>( maxGruDim, 16u );
		bufA.assign( w, 0.0f );
		bufB.assign( w, 0.0f );
		concatBuf.assign( w, 0.0f );
		gateBuf.assign( g * 2u, 0.0f );
		prevH.assign( g, 0.0f );
		fp16Pad.assign( w, 0.0f );
		xqBuf.assign( w, 0 );
	}
};

namespace neural_detail {

// Fast [9/8] Padé rational tanh(x): max abs error < 8e-7 on [-5, 5] (< 7e-6 on all R), exact clamp outside!
[[nodiscard]] inline float fastTanhScalar( float x ) noexcept {
	if ( x <= -6.5f )
		return -1.0f;
	if ( x >= 6.5f )
		return 1.0f;
	const float x2 = x * x;
	const float num = x * ( 34459425.0f + x2 * ( 4729725.0f + x2 * ( 135135.0f + x2 * ( 990.0f + x2 ) ) ) );
	const float den = 34459425.0f + x2 * ( 16216200.0f + x2 * ( 945945.0f + x2 * ( 13860.0f + x2 * 45.0f ) ) );
	return std::clamp( num / den, -1.0f, 1.0f );
}

[[nodiscard]] inline float fastSigmoidScalar( float x ) noexcept {
	return 0.5f + 0.5f * fastTanhScalar( 0.5f * x );
}

[[nodiscard]] inline float applyActivationScalar( float x, NeuralActivation act ) noexcept {
	switch ( act ) {
		case NeuralActivation::Linear:
			return x;
		case NeuralActivation::ReLU:
			return x > 0.0f ? x : 0.0f;
		case NeuralActivation::Tanh:
			return fastTanhScalar( x );
		case NeuralActivation::Sigmoid:
			return fastSigmoidScalar( x );
		case NeuralActivation::SiLU:
			return x * fastSigmoidScalar( x );
	}
	return x;
}

#if defined( __ARM_NEON ) && defined( __aarch64__ )
[[nodiscard]] inline float32x4_t fastTanhNeon4( float32x4_t x ) noexcept {
	const float32x4_t lo = vdupq_n_f32( -6.5f );
	const float32x4_t hi = vdupq_n_f32( 6.5f );
	const float32x4_t xc = vminq_f32( hi, vmaxq_f32( lo, x ) );
	const float32x4_t x2 = vmulq_f32( xc, xc );

	float32x4_t num = vaddq_f32( vdupq_n_f32( 990.0f ), x2 );
	num = vfmaq_f32( vdupq_n_f32( 135135.0f ), num, x2 );
	num = vfmaq_f32( vdupq_n_f32( 4729725.0f ), num, x2 );
	num = vfmaq_f32( vdupq_n_f32( 34459425.0f ), num, x2 );
	num = vmulq_f32( xc, num );

	float32x4_t den = vfmaq_f32( vdupq_n_f32( 13860.0f ), vdupq_n_f32( 45.0f ), x2 );
	den = vfmaq_f32( vdupq_n_f32( 945945.0f ), den, x2 );
	den = vfmaq_f32( vdupq_n_f32( 16216200.0f ), den, x2 );
	den = vfmaq_f32( vdupq_n_f32( 34459425.0f ), den, x2 );

	return vminq_f32( vdupq_n_f32( 1.0f ), vmaxq_f32( vdupq_n_f32( -1.0f ), vdivq_f32( num, den ) ) );
}

[[nodiscard]] inline float32x4_t fastSigmoidNeon4( float32x4_t x ) noexcept {
	const float32x4_t half = vdupq_n_f32( 0.5f );
	return vfmaq_f32( half, half, fastTanhNeon4( vmulq_f32( half, x ) ) );
}

inline void applyActivationInPlace( float* data, uint32_t n, NeuralActivation act ) noexcept {
	if ( act == NeuralActivation::Linear )
		return;
	uint32_t i = 0u;
	const float32x4_t zero = vdupq_n_f32( 0.0f );
	for ( ; i + 4u <= n; i += 4u ) {
		const float32x4_t v = vld1q_f32( data + i );
		float32x4_t o = v;
		switch ( act ) {
			case NeuralActivation::ReLU:
				o = vmaxq_f32( v, zero );
				break;
			case NeuralActivation::Tanh:
				o = fastTanhNeon4( v );
				break;
			case NeuralActivation::Sigmoid:
				o = fastSigmoidNeon4( v );
				break;
			case NeuralActivation::SiLU:
				o = vmulq_f32( v, fastSigmoidNeon4( v ) );
				break;
			case NeuralActivation::Linear:
				break;
		}
		vst1q_f32( data + i, o );
	}
	for ( ; i < n; ++i )
		data[i] = applyActivationScalar( data[i], act );
}
#else
inline void applyActivationInPlace( float* data, uint32_t n, NeuralActivation act ) noexcept {
	if ( act == NeuralActivation::Linear )
		return;
	for ( uint32_t i = 0u; i < n; ++i )
		data[i] = applyActivationScalar( data[i], act );
}
#endif

[[nodiscard]] inline uint16_t floatToFp16Bits( float f ) noexcept {
#if defined( __ARM_FP16_FORMAT_IEEE )
	const __fp16 h = static_cast<__fp16>( f );
	uint16_t bits = 0u;
	std::memcpy( &bits, &h, sizeof( bits ) );
	return bits;
#else
	uint32_t u = 0u;
	std::memcpy( &u, &f, sizeof( u ) );
	const uint16_t sign = static_cast<uint16_t>( ( u >> 16u ) & 0x8000u );
	int32_t exp = static_cast<int32_t>( ( u >> 23u ) & 0xFFu ) - 127 + 15;
	uint32_t mant = u & 0x7FFFFFu;
	if ( exp <= 0 )
		return sign;
	if ( exp >= 31 )
		return static_cast<uint16_t>( sign | 0x7BFFu );
	return static_cast<uint16_t>( sign | ( uint16_t( exp ) << 10u ) | static_cast<uint16_t>( mant >> 13u ) );
#endif
}

[[nodiscard]] inline float fp16BitsToFloat( uint16_t bits ) noexcept {
#if defined( __ARM_FP16_FORMAT_IEEE )
	__fp16 h{};
	std::memcpy( &h, &bits, sizeof( h ) );
	return static_cast<float>( h );
#else
	const uint32_t sign = uint32_t( bits & 0x8000u ) << 16u;
	const uint32_t exp = ( bits >> 10u ) & 0x1Fu;
	const uint32_t mant = bits & 0x3FFu;
	uint32_t outBits = sign;
	if ( exp > 0u && exp < 31u )
		outBits |= ( ( exp + 112u ) << 23u ) | ( mant << 13u );
	float out = 0.0f;
	std::memcpy( &out, &outBits, sizeof( out ) );
	return out;
#endif
}

// Quantize FP32 input vector into 16-byte-padded symmetric int8_t vector, returning xScale.
[[nodiscard]] inline float quantizeInputSymmetricI8( const float* x, uint32_t inDim, uint32_t paddedStride,
													 int8_t* outXq ) noexcept {
	float maxAbs = 0.0f;
#if defined( __ARM_NEON ) && defined( __aarch64__ )
	float32x4_t vMax = vdupq_n_f32( 0.0f );
	uint32_t i = 0u;
	for ( ; i + 4u <= inDim; i += 4u )
		vMax = vmaxq_f32( vMax, vabsq_f32( vld1q_f32( x + i ) ) );
	maxAbs = vmaxvq_f32( vMax );
	for ( ; i < inDim; ++i )
		maxAbs = std::max( maxAbs, std::fabs( x[i] ) );
#else
	for ( uint32_t i = 0u; i < inDim; ++i )
		maxAbs = std::max( maxAbs, std::fabs( x[i] ) );
#endif

	if ( maxAbs <= 1e-8f ) {
		std::memset( outXq, 0, paddedStride );
		return 0.0f;
	}

	const float xScale = maxAbs * ( 1.0f / 127.0f );
	const float invScale = 127.0f / maxAbs;

#if defined( __ARM_NEON ) && defined( __aarch64__ )
	const float32x4_t vInv = vdupq_n_f32( invScale );
	const float32x4_t vLo = vdupq_n_f32( -127.0f );
	const float32x4_t vHi = vdupq_n_f32( 127.0f );
	uint32_t k = 0u;
	for ( ; k + 4u <= inDim; k += 4u ) {
		const float32x4_t qf = vminq_f32( vHi, vmaxq_f32( vLo, vmulq_f32( vld1q_f32( x + k ), vInv ) ) );
		const int32x4_t qi = vcvtnq_s32_f32( qf );
		outXq[k + 0u] = static_cast<int8_t>( vgetq_lane_s32( qi, 0 ) );
		outXq[k + 1u] = static_cast<int8_t>( vgetq_lane_s32( qi, 1 ) );
		outXq[k + 2u] = static_cast<int8_t>( vgetq_lane_s32( qi, 2 ) );
		outXq[k + 3u] = static_cast<int8_t>( vgetq_lane_s32( qi, 3 ) );
	}
	for ( ; k < inDim; ++k ) {
		const float q = std::clamp( x[k] * invScale, -127.0f, 127.0f );
		outXq[k] = static_cast<int8_t>( std::nearbyint( q ) );
	}
#else
	for ( uint32_t k = 0u; k < inDim; ++k ) {
		const float q = std::clamp( x[k] * invScale, -127.0f, 127.0f );
		outXq[k] = static_cast<int8_t>( std::nearbyint( q ) );
	}
#endif
	for ( uint32_t k = inDim; k < paddedStride; ++k )
		outXq[k] = 0;
	return xScale;
}

// Hand-tuned 4-row-unrolled ARM64 NEON INT8 matrix-vector multiply using vdotq_s32 / vmlal_s16.
// Bitwise identical int32 dot product across dotprod, vmlal_s16, and scalar fallbacks!
inline void matVecInt8( const int8_t* weights, const float* rowScales, const float* biases, const int8_t* xq,
						float xScale, uint32_t outDim, uint32_t paddedStride, float* out ) noexcept {
	uint32_t r = 0u;
#if defined( __ARM_NEON ) && defined( __aarch64__ )
	const float32x4_t vXScale = vdupq_n_f32( xScale );
	for ( ; r + 4u <= outDim; r += 4u ) {
		const int8_t* w0 = weights + size_t( r + 0u ) * paddedStride;
		const int8_t* w1 = weights + size_t( r + 1u ) * paddedStride;
		const int8_t* w2 = weights + size_t( r + 2u ) * paddedStride;
		const int8_t* w3 = weights + size_t( r + 3u ) * paddedStride;

		int32x4_t a0 = vdupq_n_s32( 0 );
		int32x4_t a1 = vdupq_n_s32( 0 );
		int32x4_t a2 = vdupq_n_s32( 0 );
		int32x4_t a3 = vdupq_n_s32( 0 );

		for ( uint32_t k = 0u; k < paddedStride; k += 16u ) {
			const int8x16_t vx = vld1q_s8( xq + k );
#if defined( __ARM_FEATURE_DOTPROD )
			a0 = vdotq_s32( a0, vld1q_s8( w0 + k ), vx );
			a1 = vdotq_s32( a1, vld1q_s8( w1 + k ), vx );
			a2 = vdotq_s32( a2, vld1q_s8( w2 + k ), vx );
			a3 = vdotq_s32( a3, vld1q_s8( w3 + k ), vx );
#else
			const int16x8_t vxLo = vmovl_s8( vget_low_s8( vx ) );
			const int16x8_t vxHi = vmovl_high_s8( vx );
			auto mac16 = [&]( int32x4_t& acc, const int8_t* wp ) noexcept {
				const int8x16_t vw = vld1q_s8( wp );
				const int16x8_t vwLo = vmovl_s8( vget_low_s8( vw ) );
				const int16x8_t vwHi = vmovl_high_s8( vw );
				acc = vmlal_s16( acc, vget_low_s16( vwLo ), vget_low_s16( vxLo ) );
				acc = vmlal_high_s16( acc, vwLo, vxLo );
				acc = vmlal_s16( acc, vget_low_s16( vwHi ), vget_low_s16( vxHi ) );
				acc = vmlal_high_s16( acc, vwHi, vxHi );
			};
			mac16( a0, w0 + k );
			mac16( a1, w1 + k );
			mac16( a2, w2 + k );
			mac16( a3, w3 + k );
#endif
		}
		alignas( 16 ) const int32_t sums[4] = {
			vaddvq_s32( a0 ),
			vaddvq_s32( a1 ),
			vaddvq_s32( a2 ),
			vaddvq_s32( a3 ),
		};
		const float32x4_t vf = vcvtq_f32_s32( vld1q_s32( sums ) );
		const float32x4_t vScale = vmulq_f32( vld1q_f32( rowScales + r ), vXScale );
		const float32x4_t vy = vfmaq_f32( vld1q_f32( biases + r ), vf, vScale );
		vst1q_f32( out + r, vy );
	}
#endif
	for ( ; r < outDim; ++r ) {
		const int8_t* wr = weights + size_t( r ) * paddedStride;
		int32_t acc = 0;
#if defined( __ARM_NEON ) && defined( __aarch64__ )
		int32x4_t va = vdupq_n_s32( 0 );
		for ( uint32_t k = 0u; k < paddedStride; k += 16u ) {
			const int8x16_t vx = vld1q_s8( xq + k );
#if defined( __ARM_FEATURE_DOTPROD )
			va = vdotq_s32( va, vld1q_s8( wr + k ), vx );
#else
			const int8x16_t vw = vld1q_s8( wr + k );
			const int16x8_t vxLo = vmovl_s8( vget_low_s8( vx ) );
			const int16x8_t vxHi = vmovl_high_s8( vx );
			const int16x8_t vwLo = vmovl_s8( vget_low_s8( vw ) );
			const int16x8_t vwHi = vmovl_high_s8( vw );
			va = vmlal_s16( va, vget_low_s16( vwLo ), vget_low_s16( vxLo ) );
			va = vmlal_high_s16( va, vwLo, vxLo );
			va = vmlal_s16( va, vget_low_s16( vwHi ), vget_low_s16( vxHi ) );
			va = vmlal_high_s16( va, vwHi, vxHi );
#endif
		}
		acc = vaddvq_s32( va );
#else
		for ( uint32_t k = 0u; k < paddedStride; ++k )
			acc += int32_t( wr[k] ) * int32_t( xq[k] );
#endif
		out[r] = float( acc ) * ( rowScales[r] * xScale ) + biases[r];
	}
}

inline void matVecFp16( const uint16_t* weights, const float* biases, const float* x, uint32_t outDim,
						uint32_t inDim, uint32_t paddedStride, float* out,
						float* externalXPad = nullptr ) noexcept {
	alignas( 16 ) float stackXPad[kMaxNeuralWidth]{};
	std::vector<float> heapXPad{};
	float* xPad = stackXPad;
	if ( externalXPad != nullptr ) {
		xPad = externalXPad;
		std::memset( xPad + inDim, 0, size_t( paddedStride - inDim ) * sizeof( float ) );
	} else if ( paddedStride > kMaxNeuralWidth ) {
		heapXPad.assign( paddedStride, 0.0f );
		xPad = heapXPad.data();
	}
	std::memcpy( xPad, x, size_t( inDim ) * sizeof( float ) );

	for ( uint32_t r = 0u; r < outDim; ++r ) {
		const uint16_t* wr = weights + size_t( r ) * paddedStride;
#if defined( __ARM_NEON ) && defined( __aarch64__ ) && defined( __ARM_FEATURE_FP16_VECTOR_ARITHMETIC )
		float32x4_t acc0 = vdupq_n_f32( 0.0f );
		float32x4_t acc1 = vdupq_n_f32( 0.0f );
		for ( uint32_t k = 0u; k < paddedStride; k += 8u ) {
			const float16x8_t wh = vreinterpretq_f16_u16( vld1q_u16( wr + k ) );
			const float32x4_t wLo = vcvt_f32_f16( vget_low_f16( wh ) );
			const float32x4_t wHi = vcvt_f32_f16( vget_high_f16( wh ) );
			acc0 = vfmaq_f32( acc0, wLo, vld1q_f32( xPad + k ) );
			acc1 = vfmaq_f32( acc1, wHi, vld1q_f32( xPad + k + 4u ) );
		}
		out[r] = vaddvq_f32( vaddq_f32( acc0, acc1 ) ) + biases[r];
#else
		float acc = 0.0f;
		for ( uint32_t k = 0u; k < inDim; ++k )
			acc += fp16BitsToFloat( wr[k] ) * xPad[k];
		out[r] = acc + biases[r];
#endif
	}
}

} // namespace neural_detail

// ============================================================================
// Immutable Shared Quantized Neural Policy Resource (Decima Resource!)
// ============================================================================
struct NeuralLayerDesc {
	NeuralLayerKind kind = NeuralLayerKind::Dense;
	NeuralActivation activation = NeuralActivation::ReLU;
	uint16_t inDim = 0u;
	uint16_t outDim = 0u;		// For GRU: hiddenDim
	uint16_t paddedStride = 0u; // Multiple of 16 for INT8, 8 for FP16
	uint16_t hiddenOffset = 0u; // Per-layer slice offset into agent hidden state (stacked GRUs!)
	uint32_t weightOffset = 0u; // Element offset in weightsI8_ or weightsF16_
	uint32_t scaleOffset = 0u;	// Element offset in rowScales_ (Dense: outDim, GRU: 3*hiddenDim)
	uint32_t biasOffset = 0u;	// Element offset in biases_ (Dense: outDim, GRU: 3*hiddenDim)
};

class NeuralPolicyResource {
	friend class NeuralPolicyBuilder;

	static constexpr uint32_t kStackWorkWidth = 256u;
	static constexpr uint32_t kStackGruHidden = 64u;

	uint32_t policyId_ = 0u;
	NeuralQuantMode quantMode_ = NeuralQuantMode::Int8Symmetric;
	uint16_t inputDim_ = 0u;
	uint16_t outputDim_ = 0u;
	uint16_t gruHiddenDim_ = 0u;   // Sum of all GRU layer dims (total recurrent state floats)
	uint16_t maxGruLayerDim_ = 0u; // Max single GRU layer dim (for gateBuf/prevH scratch)
	uint16_t maxWorkWidth_ = 0u;
	uint8_t layerCount_ = 0u;
	std::vector<NeuralLayerDesc> layers_{};
	std::vector<int8_t> weightsI8_{};
	std::vector<uint16_t> weightsF16_{};
	std::vector<float> rowScales_{};
	std::vector<float> biases_{};

	bool evaluateImpl( std::span<const float> obs, std::span<float> outAction, float* hiddenPtr,
					   size_t hiddenCap, NeuralEvalScratch* scratch ) const noexcept {
		if ( !valid() || obs.size() < inputDim_ || outAction.size() < outputDim_ )
			return false;
		if ( hiddenPtr != nullptr && hiddenCap < gruHiddenDim_ ) {
			std::fill_n( outAction.data(), size_t( outputDim_ ), 0.0f );
			return false;
		}

		alignas( 16 ) float stackA[kStackWorkWidth]{};
		alignas( 16 ) float stackB[kStackWorkWidth]{};
		alignas( 16 ) float stackConcat[kStackWorkWidth]{};
		alignas( 16 ) float stackGate[kStackGruHidden * 2u]{};
		alignas( 16 ) float stackPrevH[kStackGruHidden]{};
		alignas( 16 ) float stackFp16Pad[kStackWorkWidth]{};
		alignas( 16 ) int8_t stackXq[kStackWorkWidth]{};

		const uint32_t reqW = std::max<uint32_t>( maxWorkWidth_, std::max<uint32_t>( inputDim_, outputDim_ ) );
		const uint32_t reqG = std::max<uint32_t>( maxGruLayerDim_, 1u );
		const bool fitsStack = ( reqW <= kStackWorkWidth ) && ( maxGruLayerDim_ <= kStackGruHidden );

		NeuralEvalScratch localScratch{};
		float* bufA = stackA;
		float* bufB = stackB;
		float* concatBuf = stackConcat;
		float* gateBuf = stackGate;
		float* prevH = stackPrevH;
		float* fp16Pad = stackFp16Pad;
		int8_t* xqBuf = stackXq;

		if ( !fitsStack ) {
			NeuralEvalScratch* s = scratch;
			if ( s == nullptr || s->bufA.size() < reqW || s->gateBuf.size() < reqG * 2u ) {
				localScratch.reserveFor( reqW, reqG );
				s = &localScratch;
			}
			bufA = s->bufA.data();
			bufB = s->bufB.data();
			concatBuf = s->concatBuf.data();
			gateBuf = s->gateBuf.data();
			prevH = s->prevH.data();
			fp16Pad = s->fp16Pad.data();
			xqBuf = s->xqBuf.data();
		}

		std::memcpy( bufA, obs.data(), size_t( inputDim_ ) * sizeof( float ) );
		float* curIn = bufA;
		float* curOut = bufB;

		for ( uint8_t li = 0u; li < layerCount_; ++li ) {
			const auto& L = layers_[li];
			if ( L.kind == NeuralLayerKind::Dense ) {
				if ( quantMode_ == NeuralQuantMode::Int8Symmetric ) {
					const float xScale =
						neural_detail::quantizeInputSymmetricI8( curIn, L.inDim, L.paddedStride, xqBuf );
					neural_detail::matVecInt8( weightsI8_.data() + L.weightOffset,
											   rowScales_.data() + L.scaleOffset, biases_.data() + L.biasOffset,
											   xqBuf, xScale, L.outDim, L.paddedStride, curOut );
				} else {
					neural_detail::matVecFp16( weightsF16_.data() + L.weightOffset,
											   biases_.data() + L.biasOffset, curIn, L.outDim, L.inDim,
											   L.paddedStride, curOut, fp16Pad );
				}
				neural_detail::applyActivationInPlace( curOut, L.outDim, L.activation );
			} else {
				const uint32_t H = L.outDim;
				const uint32_t catDim = uint32_t( L.inDim ) + H;
				const size_t hOff = L.hiddenOffset;
				const size_t avail = ( hiddenPtr != nullptr && hiddenCap > hOff )
										 ? std::min<size_t>( hiddenCap - hOff, size_t( H ) )
										 : 0u;
				std::memset( prevH, 0, size_t( H ) * sizeof( float ) );
				if ( avail > 0u )
					std::memcpy( prevH, hiddenPtr + hOff, avail * sizeof( float ) );

				std::memcpy( concatBuf, curIn, size_t( L.inDim ) * sizeof( float ) );
				std::memcpy( concatBuf + L.inDim, prevH, size_t( H ) * sizeof( float ) );

				if ( quantMode_ == NeuralQuantMode::Int8Symmetric ) {
					const float xScale =
						neural_detail::quantizeInputSymmetricI8( concatBuf, catDim, L.paddedStride, xqBuf );
					neural_detail::matVecInt8( weightsI8_.data() + L.weightOffset,
											   rowScales_.data() + L.scaleOffset, biases_.data() + L.biasOffset,
											   xqBuf, xScale, 2u * H, L.paddedStride, gateBuf );
				} else {
					neural_detail::matVecFp16( weightsF16_.data() + L.weightOffset,
											   biases_.data() + L.biasOffset, concatBuf, 2u * H, catDim,
											   L.paddedStride, gateBuf, fp16Pad );
				}
				neural_detail::applyActivationInPlace( gateBuf, 2u * H, NeuralActivation::Sigmoid );

				const float* zGate = gateBuf;
				const float* rGate = gateBuf + H;

				for ( uint32_t i = 0u; i < H; ++i )
					concatBuf[L.inDim + i] = rGate[i] * prevH[i];

				const size_t candRowOff = size_t( 2u * H );
				const size_t candWOff = size_t( L.weightOffset ) + candRowOff * L.paddedStride;
				if ( quantMode_ == NeuralQuantMode::Int8Symmetric ) {
					const float xScale =
						neural_detail::quantizeInputSymmetricI8( concatBuf, catDim, L.paddedStride, xqBuf );
					neural_detail::matVecInt8(
						weightsI8_.data() + candWOff, rowScales_.data() + L.scaleOffset + candRowOff,
						biases_.data() + L.biasOffset + candRowOff, xqBuf, xScale, H, L.paddedStride, curOut );
				} else {
					neural_detail::matVecFp16( weightsF16_.data() + candWOff,
											   biases_.data() + L.biasOffset + candRowOff, concatBuf, H, catDim,
											   L.paddedStride, curOut, fp16Pad );
				}
				neural_detail::applyActivationInPlace( curOut, H, NeuralActivation::Tanh );

#if defined( __ARM_NEON ) && defined( __aarch64__ )
				const float32x4_t one = vdupq_n_f32( 1.0f );
				uint32_t i = 0u;
				for ( ; i + 4u <= H; i += 4u ) {
					const float32x4_t vz = vld1q_f32( zGate + i );
					const float32x4_t vn = vld1q_f32( curOut + i );
					const float32x4_t vh = vld1q_f32( prevH + i );
					const float32x4_t hNew = vfmaq_f32( vmulq_f32( vsubq_f32( one, vz ), vn ), vz, vh );
					vst1q_f32( curOut + i, hNew );
				}
				for ( ; i < H; ++i )
					curOut[i] = ( 1.0f - zGate[i] ) * curOut[i] + zGate[i] * prevH[i];
#else
				for ( uint32_t i = 0u; i < H; ++i )
					curOut[i] = ( 1.0f - zGate[i] ) * curOut[i] + zGate[i] * prevH[i];
#endif
				if ( avail > 0u )
					std::memcpy( hiddenPtr + hOff, curOut, avail * sizeof( float ) );
			}
			std::swap( curIn, curOut );
		}

		std::memcpy( outAction.data(), curIn, size_t( outputDim_ ) * sizeof( float ) );
		return true;
	}

public:
	[[nodiscard]] uint32_t policyId() const noexcept { return policyId_; }
	[[nodiscard]] NeuralQuantMode quantMode() const noexcept { return quantMode_; }
	[[nodiscard]] uint16_t inputDim() const noexcept { return inputDim_; }
	[[nodiscard]] uint16_t outputDim() const noexcept { return outputDim_; }
	[[nodiscard]] uint16_t gruHiddenDim() const noexcept { return gruHiddenDim_; }
	[[nodiscard]] uint16_t maxWorkWidth() const noexcept { return maxWorkWidth_; }
	[[nodiscard]] uint8_t layerCount() const noexcept { return layerCount_; }
	[[nodiscard]] bool hasRecurrentGru() const noexcept { return gruHiddenDim_ > 0u; }
	[[nodiscard]] bool valid() const noexcept { return layerCount_ > 0u && inputDim_ > 0u && outputDim_ > 0u; }

	[[nodiscard]] size_t memoryFootprintBytes() const noexcept {
		return sizeof( NeuralPolicyResource ) + layers_.capacity() * sizeof( NeuralLayerDesc ) +
			   weightsI8_.capacity() * sizeof( int8_t ) + weightsF16_.capacity() * sizeof( uint16_t ) +
			   rowScales_.capacity() * sizeof( float ) + biases_.capacity() * sizeof( float );
	}

	// Zero-allocation deterministic forward pass for 1 agent (1-3 us on M5 Max!).
	// Returns false without truncating if a non-null hidden buffer is smaller than gruHiddenDim().
	bool evaluate( std::span<const float> obs, std::span<float> outAction,
				   GruHiddenState* hiddenState = nullptr,
				   NeuralEvalScratch* scratch = nullptr ) const noexcept {
		return evaluateImpl( obs, outAction, hiddenState ? hiddenState->h.data() : nullptr,
							 hiddenState ? hiddenState->h.size() : 0u, scratch );
	}

	bool evaluate( std::span<const float> obs, std::span<float> outAction, std::span<float> hiddenSpan,
				   NeuralEvalScratch* scratch = nullptr ) const noexcept {
		return evaluateImpl( obs, outAction, hiddenSpan.empty() ? nullptr : hiddenSpan.data(),
							 hiddenSpan.size(), scratch );
	}

	bool evaluate( std::span<const float> obs, std::span<float> outAction,
				   DynamicGruHiddenState& hiddenState,
				   NeuralEvalScratch* scratch = nullptr ) const noexcept {
		if ( hiddenState.h.size() < gruHiddenDim_ ) {
			if ( valid() && outAction.size() >= outputDim_ )
				std::fill_n( outAction.data(), size_t( outputDim_ ), 0.0f );
			return false;
		}
		return evaluateImpl( obs, outAction, hiddenState.h.empty() ? nullptr : hiddenState.h.data(),
							 hiddenState.h.size(), scratch );
	}
};

// ============================================================================
// Offline / Cook-Time Builder + FP32 Exact Reference Model for Verification
// ============================================================================
struct Fp32ReferenceLayer {
	NeuralLayerKind kind = NeuralLayerKind::Dense;
	NeuralActivation activation = NeuralActivation::ReLU;
	uint16_t inDim = 0u;
	uint16_t outDim = 0u;
	std::vector<float> weights{}; // Dense: outDim * inDim; GRU: (3*outDim) * (inDim + outDim)
	std::vector<float> bias{};	  // Dense: outDim; GRU: 3*outDim
};

class Fp32ReferencePolicy {
	std::vector<Fp32ReferenceLayer> layers_{};

public:
	void addLayer( Fp32ReferenceLayer layer ) { layers_.push_back( std::move( layer ) ); }

	bool evaluate( std::span<const float> obs, std::span<float> outAction,
				   GruHiddenState* hiddenState = nullptr ) const noexcept {
		return evaluate( obs, outAction,
						 hiddenState ? std::span<float>( hiddenState->h.data(), hiddenState->h.size() )
									 : std::span<float>{} );
	}

	bool evaluate( std::span<const float> obs, std::span<float> outAction,
				   DynamicGruHiddenState& hiddenState ) const noexcept {
		size_t totalGruDim = 0u;
		for ( const auto& L : layers_ ) {
			if ( L.kind == NeuralLayerKind::Gru )
				totalGruDim += L.outDim;
		}
		if ( hiddenState.h.size() < totalGruDim ) {
			if ( !layers_.empty() && outAction.size() >= layers_.back().outDim )
				std::fill_n( outAction.data(), size_t( layers_.back().outDim ), 0.0f );
			return false;
		}
		return evaluate( obs, outAction, std::span<float>( hiddenState.h.data(), hiddenState.h.size() ) );
	}

	bool evaluate( std::span<const float> obs, std::span<float> outAction,
				   std::span<float> hiddenSpan ) const noexcept {
		if ( layers_.empty() || obs.size() < layers_[0].inDim || outAction.size() < layers_.back().outDim )
			return false;
		uint32_t maxW = 0u;
		uint32_t maxG = 0u;
		size_t totalGruDim = 0u;
		for ( const auto& L : layers_ ) {
			maxW = std::max<uint32_t>( maxW, std::max<uint32_t>( L.inDim, L.outDim ) );
			if ( L.kind == NeuralLayerKind::Gru ) {
				maxW = std::max<uint32_t>( maxW, uint32_t( L.inDim ) + uint32_t( L.outDim ) );
				maxG = std::max<uint32_t>( maxG, L.outDim );
				totalGruDim += L.outDim;
			}
		}
		if ( !hiddenSpan.empty() && hiddenSpan.size() < totalGruDim ) {
			std::fill_n( outAction.data(), size_t( layers_.back().outDim ), 0.0f );
			return false;
		}
		std::vector<float> bufA( std::max<uint32_t>( maxW, 1u ), 0.0f );
		std::vector<float> bufB( std::max<uint32_t>( maxW, 1u ), 0.0f );
		std::vector<float> cat( std::max<uint32_t>( maxW, 1u ), 0.0f );
		std::vector<float> gates( std::max<uint32_t>( maxG * 2u, 1u ), 0.0f );
		std::vector<float> prevH( std::max<uint32_t>( maxG, 1u ), 0.0f );

		std::memcpy( bufA.data(), obs.data(), size_t( layers_[0].inDim ) * sizeof( float ) );
		float* curIn = bufA.data();
		float* curOut = bufB.data();

		auto exactAct = []( float x, NeuralActivation act ) noexcept -> float {
			switch ( act ) {
				case NeuralActivation::Linear:
					return x;
				case NeuralActivation::ReLU:
					return x > 0.0f ? x : 0.0f;
				case NeuralActivation::Tanh:
					return std::tanh( x );
				case NeuralActivation::Sigmoid:
					return 1.0f / ( 1.0f + std::exp( -x ) );
				case NeuralActivation::SiLU:
					return x / ( 1.0f + std::exp( -x ) );
			}
			return x;
		};

		size_t hOff = 0u;
		for ( const auto& L : layers_ ) {
			if ( L.kind == NeuralLayerKind::Dense ) {
				for ( uint32_t r = 0u; r < L.outDim; ++r ) {
					float s = L.bias[r];
					const float* wr = L.weights.data() + size_t( r ) * L.inDim;
					for ( uint32_t k = 0u; k < L.inDim; ++k )
						s += wr[k] * curIn[k];
					curOut[r] = exactAct( s, L.activation );
				}
			} else {
				const uint32_t H = L.outDim;
				const uint32_t catDim = uint32_t( L.inDim ) + H;
				const size_t avail = ( hiddenSpan.size() > hOff )
										 ? std::min<size_t>( hiddenSpan.size() - hOff, size_t( H ) )
										 : 0u;
				std::fill( prevH.begin(), prevH.begin() + H, 0.0f );
				if ( avail > 0u )
					std::memcpy( prevH.data(), hiddenSpan.data() + hOff, avail * sizeof( float ) );

				std::memcpy( cat.data(), curIn, size_t( L.inDim ) * sizeof( float ) );
				std::memcpy( cat.data() + L.inDim, prevH.data(), size_t( H ) * sizeof( float ) );

				for ( uint32_t r = 0u; r < 2u * H; ++r ) {
					float s = L.bias[r];
					const float* wr = L.weights.data() + size_t( r ) * catDim;
					for ( uint32_t k = 0u; k < catDim; ++k )
						s += wr[k] * cat[k];
					gates[r] = exactAct( s, NeuralActivation::Sigmoid );
				}
				for ( uint32_t i = 0u; i < H; ++i )
					cat[L.inDim + i] = gates[H + i] * prevH[i];

				for ( uint32_t r = 0u; r < H; ++r ) {
					float s = L.bias[2u * H + r];
					const float* wr = L.weights.data() + size_t( 2u * H + r ) * catDim;
					for ( uint32_t k = 0u; k < catDim; ++k )
						s += wr[k] * cat[k];
					const float n = exactAct( s, NeuralActivation::Tanh );
					curOut[r] = ( 1.0f - gates[r] ) * n + gates[r] * prevH[r];
				}
				if ( avail > 0u )
					std::memcpy( hiddenSpan.data() + hOff, curOut, avail * sizeof( float ) );
				hOff += H;
			}
			std::swap( curIn, curOut );
		}
		std::memcpy( outAction.data(), curIn, size_t( layers_.back().outDim ) * sizeof( float ) );
		return true;
	}
};

class NeuralPolicyBuilder {
	NeuralPolicyResource res_{};
	uint32_t maxLayers_ = static_cast<uint32_t>( kMaxNeuralLayers );
	uint32_t maxWidth_ = static_cast<uint32_t>( kMaxNeuralWidth );
	uint32_t maxGruHiddenDim_ = static_cast<uint32_t>( kMaxGruHiddenDim );
	bool ok_ = true;

	void appendQuantizedMatrix( std::span<const float> weightsF32, std::span<const float> biasF32,
								uint32_t rows, uint32_t cols, uint32_t paddedStride ) {
		if ( res_.quantMode_ == NeuralQuantMode::Int8Symmetric ) {
			const size_t baseW = res_.weightsI8_.size();
			res_.weightsI8_.resize( baseW + size_t( rows ) * paddedStride, 0 );
			for ( uint32_t r = 0u; r < rows; ++r ) {
				const float* src = weightsF32.data() + size_t( r ) * cols;
				float maxAbs = 0.0f;
				for ( uint32_t c = 0u; c < cols; ++c )
					maxAbs = std::max( maxAbs, std::fabs( src[c] ) );
				const float scale = ( maxAbs > 1e-8f ) ? ( maxAbs / 127.0f ) : 0.0f;
				const float invScale = ( scale > 0.0f ) ? ( 127.0f / maxAbs ) : 0.0f;
				res_.rowScales_.push_back( scale );
				res_.biases_.push_back( biasF32[r] );
				int8_t* dst = res_.weightsI8_.data() + baseW + size_t( r ) * paddedStride;
				for ( uint32_t c = 0u; c < cols; ++c ) {
					dst[c] = static_cast<int8_t>( std::clamp( std::lround( src[c] * invScale ), -127L, 127L ) );
				}
			}
		} else {
			const size_t baseW = res_.weightsF16_.size();
			res_.weightsF16_.resize( baseW + size_t( rows ) * paddedStride, 0u );
			for ( uint32_t r = 0u; r < rows; ++r ) {
				const float* src = weightsF32.data() + size_t( r ) * cols;
				res_.biases_.push_back( biasF32[r] );
				uint16_t* dst = res_.weightsF16_.data() + baseW + size_t( r ) * paddedStride;
				for ( uint32_t c = 0u; c < cols; ++c )
					dst[c] = neural_detail::floatToFp16Bits( src[c] );
			}
		}
	}

public:
	explicit NeuralPolicyBuilder( uint32_t policyId = 1u,
								  NeuralQuantMode mode = NeuralQuantMode::Int8Symmetric ) noexcept {
		res_.policyId_ = policyId;
		res_.quantMode_ = mode;
	}

	NeuralPolicyBuilder( uint32_t policyId, NeuralQuantMode mode, const TinyNeuralAiConfig& cfg ) noexcept
		: maxLayers_( std::clamp<uint32_t>( cfg.maxNeuralLayers, 1u, 32u ) ),
		  maxWidth_( std::clamp<uint32_t>( cfg.maxNeuralWidth, 8u, 2048u ) ),
		  maxGruHiddenDim_( std::clamp<uint32_t>( cfg.maxGruHiddenDim, 4u, 512u ) ) {
		res_.policyId_ = policyId;
		res_.quantMode_ = mode;
	}

	NeuralPolicyBuilder& setLimits( uint32_t maxLayers, uint32_t maxWidth, uint32_t maxGruHiddenDim ) noexcept {
		maxLayers_ = std::clamp<uint32_t>( maxLayers, 1u, 32u );
		maxWidth_ = std::clamp<uint32_t>( maxWidth, 8u, 2048u );
		maxGruHiddenDim_ = std::clamp<uint32_t>( maxGruHiddenDim, 4u, 512u );
		return *this;
	}

	NeuralPolicyBuilder& addDenseLayer( uint16_t inDim, uint16_t outDim, NeuralActivation act,
										std::span<const float> weightsF32, std::span<const float> biasF32 ) {
		if ( !ok_ || res_.layerCount_ >= maxLayers_ || inDim == 0u || outDim == 0u || inDim > maxWidth_ ||
			 outDim > maxWidth_ || weightsF32.size() != size_t( outDim ) * inDim || biasF32.size() != outDim ) {
			ok_ = false;
			return *this;
		}
		if ( res_.layerCount_ == 0u )
			res_.inputDim_ = inDim;
		else if ( res_.outputDim_ != inDim ) {
			ok_ = false;
			return *this;
		}

		const uint16_t align = ( res_.quantMode_ == NeuralQuantMode::Int8Symmetric ) ? 16u : 8u;
		const uint16_t stride = static_cast<uint16_t>( ( inDim + align - 1u ) & ~( align - 1u ) );

		NeuralLayerDesc desc{};
		desc.kind = NeuralLayerKind::Dense;
		desc.activation = act;
		desc.inDim = inDim;
		desc.outDim = outDim;
		desc.paddedStride = stride;
		desc.weightOffset = static_cast<uint32_t>( res_.quantMode_ == NeuralQuantMode::Int8Symmetric
													   ? res_.weightsI8_.size()
													   : res_.weightsF16_.size() );
		desc.scaleOffset = static_cast<uint32_t>( res_.rowScales_.size() );
		desc.biasOffset = static_cast<uint32_t>( res_.biases_.size() );

		appendQuantizedMatrix( weightsF32, biasF32, outDim, inDim, stride );
		res_.layers_.push_back( desc );
		++res_.layerCount_;
		res_.outputDim_ = outDim;
		res_.maxWorkWidth_ = std::max<uint16_t>( res_.maxWorkWidth_, std::max<uint16_t>( stride, outDim ) );
		return *this;
	}

	NeuralPolicyBuilder& addGruLayer( uint16_t inDim, uint16_t hiddenDim, std::span<const float> weightsF32,
									  std::span<const float> biasF32 ) {
		const uint32_t catDim = uint32_t( inDim ) + uint32_t( hiddenDim );
		const uint32_t rows = 3u * uint32_t( hiddenDim );
		if ( !ok_ || res_.layerCount_ >= maxLayers_ || inDim == 0u || hiddenDim == 0u ||
			 hiddenDim > maxGruHiddenDim_ || catDim > maxWidth_ ||
			 weightsF32.size() != size_t( rows ) * catDim || biasF32.size() != rows ) {
			ok_ = false;
			return *this;
		}
		if ( res_.layerCount_ == 0u )
			res_.inputDim_ = inDim;
		else if ( res_.outputDim_ != inDim ) {
			ok_ = false;
			return *this;
		}

		const uint16_t align = ( res_.quantMode_ == NeuralQuantMode::Int8Symmetric ) ? 16u : 8u;
		const uint16_t stride = static_cast<uint16_t>( ( catDim + align - 1u ) & ~( align - 1u ) );

		NeuralLayerDesc desc{};
		desc.kind = NeuralLayerKind::Gru;
		desc.activation = NeuralActivation::Tanh;
		desc.inDim = inDim;
		desc.outDim = hiddenDim;
		desc.paddedStride = stride;
		if ( uint32_t( res_.gruHiddenDim_ ) + uint32_t( hiddenDim ) > 65535u ) {
			ok_ = false;
			return *this;
		}
		desc.hiddenOffset = res_.gruHiddenDim_;
		desc.weightOffset = static_cast<uint32_t>( res_.quantMode_ == NeuralQuantMode::Int8Symmetric
													   ? res_.weightsI8_.size()
													   : res_.weightsF16_.size() );
		desc.scaleOffset = static_cast<uint32_t>( res_.rowScales_.size() );
		desc.biasOffset = static_cast<uint32_t>( res_.biases_.size() );

		appendQuantizedMatrix( weightsF32, biasF32, rows, catDim, stride );
		res_.layers_.push_back( desc );
		++res_.layerCount_;
		res_.outputDim_ = hiddenDim;
		res_.gruHiddenDim_ = static_cast<uint16_t>( res_.gruHiddenDim_ + hiddenDim );
		res_.maxGruLayerDim_ = std::max( res_.maxGruLayerDim_, hiddenDim );
		res_.maxWorkWidth_ = std::max<uint16_t>(
			res_.maxWorkWidth_, std::max<uint16_t>( stride, static_cast<uint16_t>( catDim ) ) );
		return *this;
	}

	[[nodiscard]] bool ok() const noexcept { return ok_ && res_.valid(); }
	[[nodiscard]] NeuralPolicyResource build() {
		if ( !ok_ ) {
			res_ = NeuralPolicyResource{};
			return std::move( res_ );
		}
		res_.layers_.shrink_to_fit();
		res_.weightsI8_.shrink_to_fit();
		res_.weightsF16_.shrink_to_fit();
		res_.rowScales_.shrink_to_fit();
		res_.biases_.shrink_to_fit();
		return std::move( res_ );
	}
};

// ============================================================================
// Domain Policy I/O Value Types (Zero Forced Coupling!)
// ============================================================================
struct CombatFootworkObs {
	float distToTargetNorm = 0.5f;
	float closingSpeedNorm = 0.0f;
	float relativeBearingSin = 0.0f;
	float relativeBearingCos = 1.0f;
	float targetAttackPhase01 = 0.0f;
	float selfStamina01 = 1.0f;
	float selfPosture01 = 1.0f;
	float targetStamina01 = 1.0f;
	float targetPosture01 = 1.0f;
	float flankAngle01 = 0.0f;
	float coverProximity01 = 0.0f;
	float allySpacing01 = 1.0f;
	float terrainSlope01 = 0.0f;
	float guardState01 = 0.0f;
	float feintBias01 = 0.0f;
	float urgency01 = 0.5f;

	void pack( std::array<float, 16>& out ) const noexcept {
		out = {
			distToTargetNorm,	 closingSpeedNorm, relativeBearingSin, relativeBearingCos,
			targetAttackPhase01, selfStamina01,	   selfPosture01,	   targetStamina01,
			targetPosture01,	 flankAngle01,	   coverProximity01,   allySpacing01,
			terrainSlope01,		 guardState01,	   feintBias01,		   urgency01,
		};
	}
};

struct CombatFootworkAction {
	float desiredRadialDeltaM = 0.0f;
	float strafeVelocityMps = 0.0f;
	float footworkCadence01 = 0.5f;
	float commitBias01 = 0.5f;
	float guardTension01 = 0.5f;
	float evadeLateralBias = 0.0f;
};

// Value-compatible with AnimationRuntime::MotionFeatureWeights & MotionMatcher::setHysteresis
// with ZERO forced include of AnimationRuntime.hpp!
struct LocomotionStyleModulation {
	float trajectoryPosWeightScale = 1.0f;
	float trajectoryFacingWeightScale = 1.0f;
	float footPosWeightScale = 1.0f;
	float footVelWeightScale = 1.0f;
	float hipVelWeightScale = 1.0f;
	float switchCostBenefitRatio = 0.88f;
	float strideUrgency01 = 0.5f;
	float crouchBlend01 = 0.0f;
};

// ============================================================================
// Zero-Alloc Experience Replay Trajectory Recorder (`ImitationSample` Ring)
// ============================================================================
struct ImitationSample {
	static constexpr uint8_t kFlagTerminal = 1u << 0u;
	static constexpr uint8_t kFlagTruncated = 1u << 1u;

	uint64_t simTick = 0u;
	uint32_t agentId = 0u;
	uint16_t policyId = 0u;
	uint8_t obsDim = 0u;
	uint8_t actDim = 0u;
	float reward = 0.0f;
	uint8_t flags = 0u;
	uint8_t pad[3]{};
	std::array<float, kMaxImitationObsDim> obs{};
	std::array<float, kMaxImitationActDim> action{};
};
static_assert( sizeof( ImitationSample ) == 120u );
static_assert( std::is_trivially_copyable_v<ImitationSample> );

struct NeuralTrajectoryFlushedEvent {
	static constexpr size_t kRingCapacity = 64u;
	uint32_t sampleCount = 0u;
	uint32_t totalBytes = 0u;
	uint64_t checksumFnv64 = 0u;
};
static_assert( std::is_trivially_copyable_v<NeuralTrajectoryFlushedEvent> );

class ImitationReplayBuffer {
	struct BinaryHeader {
		uint32_t magic = kReplayBinaryMagic;
		uint32_t version = kReplayBinaryVersion;
		uint32_t sampleCount = 0u;
		uint32_t sampleStrideBytes = sizeof( ImitationSample );
		uint64_t checksumFnv64 = 0u;
	};
	static_assert( sizeof( BinaryHeader ) == 24u );

	std::vector<ImitationSample> ring_{};
	uint32_t capacity_ = 0u;
	uint32_t writeHead_ = 0u;
	uint32_t count_ = 0u;
	uint64_t totalRecorded_ = 0u;

	[[nodiscard]] static uint64_t fnv1a64( const std::byte* data, size_t len ) noexcept {
		uint64_t h = 14695981039346656037ull;
		for ( size_t i = 0u; i < len; ++i ) {
			h ^= static_cast<uint64_t>( std::to_integer<uint8_t>( data[i] ) );
			h *= 1099511628211ull;
		}
		return h;
	}

public:
	explicit ImitationReplayBuffer( uint32_t capacity = 1024u )
		: capacity_( std::max<uint32_t>( 1u, capacity ) ) {
		ring_.resize( capacity_ );
	}

	void clear() noexcept {
		writeHead_ = 0u;
		count_ = 0u;
	}

	[[nodiscard]] uint32_t capacity() const noexcept { return capacity_; }
	[[nodiscard]] uint32_t size() const noexcept { return count_; }
	[[nodiscard]] uint64_t totalRecorded() const noexcept { return totalRecorded_; }

	// O(1) zero-allocation ring push (overwrites oldest sample when full).
	void record( const ImitationSample& sample ) noexcept {
		ring_[writeHead_] = sample;
		writeHead_ = ( writeHead_ + 1u ) % capacity_;
		if ( count_ < capacity_ )
			++count_;
		++totalRecorded_;
	}

	// Chronological read (0 = oldest retained sample, size()-1 = most recent).
	[[nodiscard]] const ImitationSample& chronologicalAt( uint32_t idx ) const noexcept {
		const uint32_t start = ( count_ == capacity_ ) ? writeHead_ : 0u;
		return ring_[( start + idx ) % capacity_];
	}

	[[nodiscard]] size_t exportRequiredBytes() const noexcept {
		return sizeof( BinaryHeader ) + size_t( count_ ) * sizeof( ImitationSample );
	}

	// Zero-alloc checksummed binary export for offline RL/imitation training pipelines.
	[[nodiscard]] size_t
	exportToBytes( std::span<std::byte> dst, engine::events::EventBus* bus = nullptr,
				   engine::events::SimTimeNs simTimeNs = 0u,
				   engine::events::DomainId sourceDomain = engine::events::kGlobalDomain ) const noexcept {
		const size_t need = exportRequiredBytes();
		if ( dst.size() < need )
			return 0u;

		std::byte* payloadPtr = dst.data() + sizeof( BinaryHeader );
		for ( uint32_t i = 0u; i < count_; ++i ) {
			const auto& s = chronologicalAt( i );
			std::memcpy( payloadPtr + size_t( i ) * sizeof( ImitationSample ), &s, sizeof( ImitationSample ) );
		}
		const size_t payloadBytes = size_t( count_ ) * sizeof( ImitationSample );
		BinaryHeader hdr{};
		hdr.sampleCount = count_;
		hdr.checksumFnv64 = fnv1a64( payloadPtr, payloadBytes );
		std::memcpy( dst.data(), &hdr, sizeof( BinaryHeader ) );

		if ( bus != nullptr ) {
			(void)bus->tryPublish<NeuralTrajectoryFlushedEvent>(
				simTimeNs, sourceDomain,
				NeuralTrajectoryFlushedEvent{ count_, static_cast<uint32_t>( need ), hdr.checksumFnv64 } );
		}
		return need;
	}

	// Verified binary import round-trip (rejects bad magic, version, stride, truncation, or checksum mismatch).
	[[nodiscard]] bool importFromBytes( std::span<const std::byte> src ) noexcept {
		if ( src.size() < sizeof( BinaryHeader ) )
			return false;
		BinaryHeader hdr{};
		std::memcpy( &hdr, src.data(), sizeof( BinaryHeader ) );
		if ( hdr.magic != kReplayBinaryMagic || hdr.version != kReplayBinaryVersion ||
			 hdr.sampleStrideBytes != sizeof( ImitationSample ) )
			return false;
		const size_t payloadBytes = size_t( hdr.sampleCount ) * sizeof( ImitationSample );
		if ( src.size() < sizeof( BinaryHeader ) + payloadBytes )
			return false;
		const std::byte* payloadPtr = src.data() + sizeof( BinaryHeader );
		if ( fnv1a64( payloadPtr, payloadBytes ) != hdr.checksumFnv64 )
			return false;

		clear();
		for ( uint32_t i = 0u; i < hdr.sampleCount; ++i ) {
			ImitationSample s{};
			std::memcpy( &s, payloadPtr + size_t( i ) * sizeof( ImitationSample ), sizeof( ImitationSample ) );
			record( s );
		}
		return true;
	}

	[[nodiscard]] size_t memoryFootprintBytes() const noexcept {
		return sizeof( ImitationReplayBuffer ) + ring_.capacity() * sizeof( ImitationSample );
	}
};

// ============================================================================
// TinyNeuralEngine: Batch 18-Core Inference + Domain Decoders
// ============================================================================
class TinyNeuralEngine {
	TinyNeuralAiConfig cfg_{};

public:
	explicit TinyNeuralEngine( const TinyNeuralAiConfig& cfg = {} ) noexcept : cfg_( cfg ) {}

	[[nodiscard]] const TinyNeuralAiConfig& config() const noexcept { return cfg_; }

	// Deterministic 1T == 18T batch policy inference across N agents (0 heap allocations!).
	// Returns false without truncating if fixed 32-unit GruHiddenState* is passed for a >32 GRU.
	bool evaluateBatch( const NeuralPolicyResource& policy, std::span<const float> obsBatch, uint32_t obsStride,
						std::span<float> outBatch, uint32_t outStride, uint32_t agentCount,
						GruHiddenState* hiddenStates = nullptr, uint32_t maxThreads = 0u ) const noexcept {
		if ( !policy.valid() || agentCount == 0u || obsStride < policy.inputDim() ||
			 outStride < policy.outputDim() )
			return false;
		if ( obsBatch.size() < size_t( agentCount ) * obsStride ||
			 outBatch.size() < size_t( agentCount ) * outStride )
			return false;
		if ( hiddenStates != nullptr && policy.gruHiddenDim() > kMaxGruHiddenDim )
			return false;

		const bool useParallel = ( agentCount >= cfg_.parallelMinBatchAgents ) && ( maxThreads != 1u );
		auto evalOne = [&]( size_t i ) noexcept {
			const std::span<const float> inSlice( obsBatch.data() + i * obsStride, policy.inputDim() );
			const std::span<float> outSlice( outBatch.data() + i * outStride, policy.outputDim() );
			GruHiddenState* hPtr = hiddenStates ? ( hiddenStates + i ) : nullptr;
			(void)policy.evaluate( inSlice, outSlice, hPtr );
		};

		if ( useParallel )
			engine::core::allCoreTeam().parallelForDeterministic( agentCount, evalOne, maxThreads );
		else {
			for ( size_t i = 0u; i < agentCount; ++i )
				evalOne( i );
		}
		return true;
	}

	// Strided hidden-state batch overload supporting > 32 GRU hidden units & stacked GRUs with 0 allocs!
	bool evaluateBatch( const NeuralPolicyResource& policy, std::span<const float> obsBatch, uint32_t obsStride,
						std::span<float> outBatch, uint32_t outStride, uint32_t agentCount,
						std::span<float> hiddenBatch, uint32_t hiddenStride,
						uint32_t maxThreads = 0u ) const noexcept {
		if ( !policy.valid() || agentCount == 0u || obsStride < policy.inputDim() ||
			 outStride < policy.outputDim() )
			return false;
		if ( obsBatch.size() < size_t( agentCount ) * obsStride ||
			 outBatch.size() < size_t( agentCount ) * outStride )
			return false;
		const bool hasHidden = !hiddenBatch.empty();
		if ( hasHidden && ( hiddenStride < policy.gruHiddenDim() ||
							hiddenBatch.size() < size_t( agentCount ) * hiddenStride ) )
			return false;

		const bool useParallel = ( agentCount >= cfg_.parallelMinBatchAgents ) && ( maxThreads != 1u );
		auto evalOne = [&]( size_t i ) noexcept {
			const std::span<const float> inSlice( obsBatch.data() + i * obsStride, policy.inputDim() );
			const std::span<float> outSlice( outBatch.data() + i * outStride, policy.outputDim() );
			if ( hasHidden ) {
				const std::span<float> hSlice( hiddenBatch.data() + i * hiddenStride, hiddenStride );
				(void)policy.evaluate( inSlice, outSlice, hSlice );
			} else {
				(void)policy.evaluate( inSlice, outSlice, static_cast<GruHiddenState*>( nullptr ) );
			}
		};

		if ( useParallel )
			engine::core::allCoreTeam().parallelForDeterministic( agentCount, evalOne, maxThreads );
		else {
			for ( size_t i = 0u; i < agentCount; ++i )
				evalOne( i );
		}
		return true;
	}

private:
	[[nodiscard]] CombatFootworkAction
	decodeCombatFootwork( const std::array<float, 8>& raw ) const noexcept {
		CombatFootworkAction act{};
		act.desiredRadialDeltaM = std::clamp( raw[0], -1.0f, 1.0f ) * cfg_.footworkMaxRadialDeltaM;
		act.strafeVelocityMps = std::clamp( raw[1], -1.0f, 1.0f ) * cfg_.footworkMaxStrafeMps;
		act.footworkCadence01 = std::clamp( 0.5f + 0.5f * raw[2], 0.0f, 1.0f );
		act.commitBias01 = std::clamp( 0.5f + 0.5f * raw[3], 0.0f, 1.0f );
		act.guardTension01 = std::clamp( 0.5f + 0.5f * raw[4], 0.0f, 1.0f );
		act.evadeLateralBias = std::clamp( raw[5], -1.0f, 1.0f );
		return act;
	}

	[[nodiscard]] LocomotionStyleModulation
	decodeLocomotionModulator( const std::array<float, 8>& raw ) const noexcept {
		auto mapScale = [&]( float v ) noexcept {
			const float t = std::clamp( 0.5f + 0.5f * v, 0.0f, 1.0f );
			return cfg_.locoWeightScaleMin + t * ( cfg_.locoWeightScaleMax - cfg_.locoWeightScaleMin );
		};
		LocomotionStyleModulation out{};
		out.trajectoryPosWeightScale = mapScale( raw[0] );
		out.trajectoryFacingWeightScale = mapScale( raw[1] );
		out.footPosWeightScale = mapScale( raw[2] );
		out.footVelWeightScale = mapScale( raw[3] );
		out.hipVelWeightScale = mapScale( raw[4] );
		const float swT = std::clamp( 0.5f + 0.5f * raw[5], 0.0f, 1.0f );
		out.switchCostBenefitRatio =
			cfg_.locoSwitchRatioMin + swT * ( cfg_.locoSwitchRatioMax - cfg_.locoSwitchRatioMin );
		out.strideUrgency01 = std::clamp( 0.5f + 0.5f * raw[6], 0.0f, 1.0f );
		out.crouchBlend01 = std::clamp( 0.5f + 0.5f * raw[7], 0.0f, 1.0f );
		return out;
	}

public:
	[[nodiscard]] CombatFootworkAction
	evaluateCombatFootwork( const NeuralPolicyResource& policy, const CombatFootworkObs& obs,
							GruHiddenState* hiddenState = nullptr,
							NeuralEvalScratch* scratch = nullptr ) const noexcept {
		std::array<float, 16> in{};
		std::array<float, 8> raw{};
		obs.pack( in );
		if ( !policy.evaluate( std::span<const float>( in.data(), std::min<size_t>( in.size(), policy.inputDim() ) ),
							   std::span<float>( raw.data(), std::min<size_t>( raw.size(), policy.outputDim() ) ),
							   hiddenState, scratch ) ) {
			return CombatFootworkAction{};
		}
		return decodeCombatFootwork( raw );
	}

	[[nodiscard]] CombatFootworkAction
	evaluateCombatFootwork( const NeuralPolicyResource& policy, const CombatFootworkObs& obs,
							std::span<float> hiddenSpan, NeuralEvalScratch* scratch = nullptr ) const noexcept {
		std::array<float, 16> in{};
		std::array<float, 8> raw{};
		obs.pack( in );
		if ( !policy.evaluate( std::span<const float>( in.data(), std::min<size_t>( in.size(), policy.inputDim() ) ),
							   std::span<float>( raw.data(), std::min<size_t>( raw.size(), policy.outputDim() ) ),
							   hiddenSpan, scratch ) ) {
			return CombatFootworkAction{};
		}
		return decodeCombatFootwork( raw );
	}

	[[nodiscard]] CombatFootworkAction
	evaluateCombatFootwork( const NeuralPolicyResource& policy, const CombatFootworkObs& obs,
							DynamicGruHiddenState& hiddenState,
							NeuralEvalScratch* scratch = nullptr ) const noexcept {
		std::array<float, 16> in{};
		std::array<float, 8> raw{};
		obs.pack( in );
		if ( !policy.evaluate( std::span<const float>( in.data(), std::min<size_t>( in.size(), policy.inputDim() ) ),
							   std::span<float>( raw.data(), std::min<size_t>( raw.size(), policy.outputDim() ) ),
							   hiddenState, scratch ) ) {
			return CombatFootworkAction{};
		}
		return decodeCombatFootwork( raw );
	}

	[[nodiscard]] LocomotionStyleModulation
	evaluateLocomotionModulator( const NeuralPolicyResource& policy, std::span<const float> obs,
								 GruHiddenState* hiddenState = nullptr,
								 NeuralEvalScratch* scratch = nullptr ) const noexcept {
		std::array<float, 8> raw{};
		if ( !policy.evaluate( obs,
							   std::span<float>( raw.data(), std::min<size_t>( raw.size(), policy.outputDim() ) ),
							   hiddenState, scratch ) ) {
			return LocomotionStyleModulation{};
		}
		return decodeLocomotionModulator( raw );
	}

	[[nodiscard]] LocomotionStyleModulation
	evaluateLocomotionModulator( const NeuralPolicyResource& policy, std::span<const float> obs,
								 std::span<float> hiddenSpan,
								 NeuralEvalScratch* scratch = nullptr ) const noexcept {
		std::array<float, 8> raw{};
		if ( !policy.evaluate( obs,
							   std::span<float>( raw.data(), std::min<size_t>( raw.size(), policy.outputDim() ) ),
							   hiddenSpan, scratch ) ) {
			return LocomotionStyleModulation{};
		}
		return decodeLocomotionModulator( raw );
	}

	[[nodiscard]] LocomotionStyleModulation
	evaluateLocomotionModulator( const NeuralPolicyResource& policy, std::span<const float> obs,
								 DynamicGruHiddenState& hiddenState,
								 NeuralEvalScratch* scratch = nullptr ) const noexcept {
		std::array<float, 8> raw{};
		if ( !policy.evaluate( obs,
							   std::span<float>( raw.data(), std::min<size_t>( raw.size(), policy.outputDim() ) ),
							   hiddenState, scratch ) ) {
			return LocomotionStyleModulation{};
		}
		return decodeLocomotionModulator( raw );
	}

	static void registerEvents( engine::events::EventBus& bus ) {
		bus.registerEvent<NeuralTrajectoryFlushedEvent>();
	}
};

// ============================================================================
// Strict Opt-In Decima Entity Component Trait & Pure Effect Helper
// ============================================================================
struct NeuralPolicyTrait {};

struct NeuralEvalServices {
	const NeuralPolicyResource* policy = nullptr;
};

struct NeuralEvalOutput {
	std::array<float, kMaxImitationActDim> action{};
	GruHiddenState nextHidden{};
	uint8_t actDim = 0u;
	bool valid = false;
};

struct EvaluateNeuralPolicyMsg {
	using Reply = NeuralEvalOutput;
	using Error = engine::fx::Never;
	using Services = NeuralEvalServices;
	std::array<float, kMaxImitationObsDim> obs{};
	uint8_t obsDim = 16u;
	Reply initial() const noexcept { return {}; }
};

struct alignas( 16 ) NeuralPolicyComponent {
	using Traits = engine::ecs::TraitsList<NeuralPolicyTrait>;
	using Handles = engine::ecs::Messages<EvaluateNeuralPolicyMsg>;

	GruHiddenState hidden{}; // 128 B recurrent state
	uint32_t policyId = 0u;
	uint8_t enabled = 1u;
	uint8_t useRecurrent = 1u;
	uint16_t pad[5]{};

	auto receive( const EvaluateNeuralPolicyMsg& msg, const NeuralEvalOutput& prior ) const noexcept {
		return engine::fx::defer<NeuralEvalOutput, engine::fx::Never, NeuralEvalServices>(
			[this, obs = msg.obs, obsDim = msg.obsDim, prev = prior]( const NeuralEvalServices& svc ) noexcept {
				if ( !enabled || svc.policy == nullptr || !svc.policy->valid() )
					return engine::fx::Result<NeuralEvalOutput, engine::fx::Never>::success( prev );
				NeuralEvalOutput out{};
				out.nextHidden = hidden;
				out.actDim =
					static_cast<uint8_t>( std::min<size_t>( kMaxImitationActDim, svc.policy->outputDim() ) );
				out.valid = svc.policy->evaluate(
					std::span<const float>( obs.data(), std::min<size_t>( obsDim, obs.size() ) ),
					std::span<float>( out.action.data(), out.actDim ),
					useRecurrent ? &out.nextHidden : nullptr );
				return engine::fx::Result<NeuralEvalOutput, engine::fx::Never>::success( out );
			} );
	}
};
static_assert( sizeof( NeuralPolicyComponent ) == 144u );
static_assert( std::is_trivially_copyable_v<NeuralPolicyComponent> );

inline void registerTinyNeuralComponents( engine::ecs::Registry& reg ) {
	reg.registerComponent<NeuralPolicyComponent>( 10 );
}

[[nodiscard]] inline auto evaluateNeuralPolicyEffect( std::array<float, kMaxImitationObsDim> obs,
													  uint8_t obsDim, GruHiddenState initialHidden = {} ) {
	return engine::fx::defer<NeuralEvalOutput, engine::fx::Never, NeuralEvalServices>(
		[obs, obsDim, initialHidden]( const NeuralEvalServices& svc ) noexcept {
			NeuralEvalOutput out{};
			if ( !svc.policy || !svc.policy->valid() )
				return engine::fx::Result<NeuralEvalOutput, engine::fx::Never>::success( out );
			out.nextHidden = initialHidden;
			out.actDim =
				static_cast<uint8_t>( std::min<size_t>( kMaxImitationActDim, svc.policy->outputDim() ) );
			out.valid = svc.policy->evaluate(
				std::span<const float>( obs.data(), std::min<size_t>( obsDim, obs.size() ) ),
				std::span<float>( out.action.data(), out.actDim ),
				svc.policy->hasRecurrentGru() ? &out.nextHidden : nullptr );
			return engine::fx::Result<NeuralEvalOutput, engine::fx::Never>::success( out );
		} );
}

} // namespace engine::ai
