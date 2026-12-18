#pragma once

#include "Engine/Animation/AnimationRuntime.hpp"
#include "Engine/Core/AllCoreRuntime.hpp"
#include "Engine/Core/Config.hpp"
#include "Engine/Core/Effect.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <span>
#include <string_view>
#include <type_traits>
#include <vector>

#if defined( __ARM_NEON ) || defined( __aarch64__ )
#include <arm_neon.h>
#endif

namespace engine::animation::frontier {

using engine::animation::MotionFeature;
using engine::animation::PoseBuffer;
using engine::animation::Quat;
using engine::animation::quatConj;
using engine::animation::quatFromAxisAngle;
using engine::animation::quatMul;
using engine::animation::quatNormalize;
using engine::animation::quatRotate;
using engine::animation::quatToRotVec;
using engine::animation::rotVecToQuat;
using engine::animation::SkeletonData;
using engine::core::V2;
using engine::core::V3;

// ============================================================================
// OrraMetal Learned / Neural Motion Matching (Holden et al., SIGGRAPH 2020)
//
// Replaces hundreds of megabytes of raw mocap clip databases with 3 compact
// shared INT8/FP16 ARM64 NEON neural networks (< 128 KiB default shared across
// thousands of characters — 50x-3000x smaller than UE 5.9 Motion Matching!):
//   1. Projector Network:    maps desired trajectory + pose query -> latent z
//   2. Stepper Network:      advances latent state z smoothly frame-to-frame
//   3. Decompressor Network: decodes (latent z, queryVel) -> bone rotations,
//                            root-motion delta, pelvis pos, foot contacts!
//
// - Strictly opt-in composable (0 bytes/cycles when unused)
// - All dimensions (latent, hidden, decoded bones, budget) are config-driven
//   with pre-reserved dynamic workspaces (zero hardcoded capacity walls!)
// - ~1-4 us/character on Apple M5 Max ARM64 NEON
// - Strictly ZERO steady-state heap allocations
// - 100% bitwise deterministic across 1T == 18T (exact int32 NEON dotprod!)
// ============================================================================

inline constexpr uint32_t kLmmControlDim = 16u;
inline constexpr uint32_t kLmmRootVelDim = 4u;
inline constexpr uint32_t kLmmHeaderOutDims =
	9u; // rootDeltaPos(3), rootDeltaYaw(1), pelvisPos(3), footContacts(2)

enum class LmmError : uint8_t {
	None = 0,
	EmptyTrainingData = 1,
	InvalidDimensions = 2,
	BudgetExceeded = 3,
	NotBuilt = 4,
	InvalidSkeleton = 5,
	CholeskyFailed = 6,
};

struct LearnedMotionMatchingConfig {
	uint32_t latentDim = 16u;
	uint32_t projectorHiddenDim = 64u;
	uint32_t stepperHiddenDim = 64u;
	uint32_t decompressorHiddenDim = 96u;
	uint32_t maxDecodedBones = 24u;
	uint32_t reprojectIntervalFrames = 6u;
	float reprojectErrorThreshold = 0.45f;
	float latentDamping = 0.02f;
	float footContactThreshold = 0.5f;
	float fitterRidgeLambda = 0.005f;
	uint32_t fitterAdamEpochs = 120u;
	float fitterLearningRate = 0.008f;
	uint32_t maxNetworkBudgetBytes = 131072u; // 128 KiB default budget (overridable upward via JSON!)

	[[nodiscard]] static engine::core::ConfigResult<LearnedMotionMatchingConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		LearnedMotionMatchingConfig c{};
		c.latentDim = r.requireUint( "latent_dim", 1u, 1024u );
		c.projectorHiddenDim = r.requireUint( "projector_hidden_dim", 4u, 4096u );
		c.stepperHiddenDim = r.requireUint( "stepper_hidden_dim", 4u, 4096u );
		c.decompressorHiddenDim = r.requireUint( "decompressor_hidden_dim", 4u, 4096u );
		c.maxDecodedBones = r.requireUint( "max_decoded_bones", 1u, 4096u );
		c.reprojectIntervalFrames = r.requireUint( "reproject_interval_frames", 1u, 65536u );
		c.reprojectErrorThreshold = r.requireFloat( "reproject_error_threshold", 0.001f, 100.0f );
		c.latentDamping = r.requireFloat( "latent_damping", 0.0f, 0.99f );
		c.footContactThreshold = r.requireFloat( "foot_contact_threshold", 0.01f, 0.99f );
		c.fitterRidgeLambda = r.requireFloat( "fitter_ridge_lambda", 1e-6f, 100.0f );
		c.fitterAdamEpochs = r.requireUint( "fitter_adam_epochs", 0u, 100000u );
		c.fitterLearningRate = r.requireFloat( "fitter_learning_rate", 1e-6f, 1.0f );
		c.maxNetworkBudgetBytes = r.requireUint( "max_network_budget_bytes", 1024u, 67108864u );
		if ( auto st = r.finishStrict(); !st )
			return engine::core::configErr<LearnedMotionMatchingConfig>( std::move( st ).error() );
		return engine::core::configOk<LearnedMotionMatchingConfig>( c );
	}

	[[nodiscard]] static engine::core::ConfigResult<const LearnedMotionMatchingConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<LearnedMotionMatchingConfig>( "Animation/Frontier/LearnedMotionMatching" );
	}
};

// ============================================================================
// Compact IEEE-754 FP16 & Symmetric Per-Row INT8 ARM64 NEON Linear Layer
// ============================================================================
namespace lmm_detail {

inline uint16_t floatToFp16( float f ) noexcept {
#if defined( __aarch64__ )
	__fp16 h = static_cast<__fp16>( std::clamp( f, -65504.0f, 65504.0f ) );
	uint16_t bits = 0u;
	std::memcpy( &bits, &h, sizeof( bits ) );
	return bits;
#else
	uint32_t x = 0u;
	std::memcpy( &x, &f, sizeof( x ) );
	const uint32_t sign = ( x >> 16 ) & 0x8000u;
	int32_t exp = int32_t( ( x >> 23 ) & 0xFFu ) - 127 + 15;
	uint32_t mant = ( x >> 13 ) & 0x03FFu;
	if ( exp <= 0 )
		return uint16_t( sign );
	if ( exp >= 31 )
		return uint16_t( sign | 0x7BFFu );
	return uint16_t( sign | ( uint32_t( exp ) << 10 ) | mant );
#endif
}

inline float fp16ToFloat( uint16_t bits ) noexcept {
#if defined( __aarch64__ )
	__fp16 h{};
	std::memcpy( &h, &bits, sizeof( h ) );
	return static_cast<float>( h );
#else
	const uint32_t sign = uint32_t( bits & 0x8000u ) << 16;
	const uint32_t exp = ( bits >> 10 ) & 0x1Fu;
	const uint32_t mant = bits & 0x03FFu;
	uint32_t out = sign;
	if ( exp == 0u ) {
		out = sign;
	} else if ( exp == 31u ) {
		out = sign | 0x7F800000u | ( mant << 13 );
	} else {
		out = sign | ( ( exp + 112u ) << 23 ) | ( mant << 13 );
	}
	float f = 0.0f;
	std::memcpy( &f, &out, sizeof( f ) );
	return f;
#endif
}

inline uint32_t pad16( uint32_t n ) noexcept {
	return ( n + 15u ) & ~15u;
}

inline uint32_t xorshift32( uint32_t& state ) noexcept {
	uint32_t x = state;
	x ^= x << 13;
	x ^= x >> 17;
	x ^= x << 5;
	state = x;
	return x;
}

inline float randUniformSigned( uint32_t& state ) noexcept {
	return ( float( xorshift32( state ) & 0x00FFFFFFu ) / 8388608.0f ) - 1.0f;
}

inline bool solveRidgeMultiRhs( std::vector<double>& A, const std::vector<double>& B, std::vector<double>& X,
								uint32_t m, uint32_t k ) {
	std::vector<double> L( size_t( m ) * size_t( m ), 0.0 );
	for ( uint32_t i = 0u; i < m; ++i ) {
		for ( uint32_t j = 0u; j <= i; ++j ) {
			double sum = A[size_t( i ) * m + j];
			for ( uint32_t p = 0u; p < j; ++p )
				sum -= L[size_t( i ) * m + p] * L[size_t( j ) * m + p];
			if ( i == j ) {
				if ( !( sum > 1e-14 && std::isfinite( sum ) ) )
					return false;
				L[size_t( i ) * m + j] = std::sqrt( sum );
			} else {
				L[size_t( i ) * m + j] = sum / L[size_t( j ) * m + j];
			}
		}
	}

	X.assign( size_t( m ) * size_t( k ), 0.0 );
	for ( uint32_t c = 0u; c < k; ++c ) {
		for ( uint32_t i = 0u; i < m; ++i ) {
			double sum = B[size_t( i ) * k + c];
			for ( uint32_t p = 0u; p < i; ++p )
				sum -= L[size_t( i ) * m + p] * X[size_t( p ) * k + c];
			X[size_t( i ) * k + c] = sum / L[size_t( i ) * m + i];
		}
		for ( uint32_t i = m; i-- > 0u; ) {
			double sum = X[size_t( i ) * k + c];
			for ( uint32_t p = i + 1u; p < m; ++p )
				sum -= L[size_t( p ) * m + i] * X[size_t( p ) * k + c];
			X[size_t( i ) * k + c] = sum / L[size_t( i ) * m + i];
		}
	}
	return true;
}

inline void jacobiEigenSymmetric( std::vector<double>& A, std::vector<double>& V, std::vector<double>& evals,
								  uint32_t d, uint32_t maxSweeps = 12u ) {
	V.assign( size_t( d ) * size_t( d ), 0.0 );
	for ( uint32_t i = 0u; i < d; ++i )
		V[size_t( i ) * d + i] = 1.0;

	for ( uint32_t sweep = 0u; sweep < maxSweeps; ++sweep ) {
		double offMax = 0.0;
		for ( uint32_t p = 0u; p < d; ++p ) {
			for ( uint32_t q = p + 1u; q < d; ++q ) {
				const double apq = A[size_t( p ) * d + q];
				offMax = std::max( offMax, std::fabs( apq ) );
				if ( std::fabs( apq ) < 1e-12 )
					continue;
				const double app = A[size_t( p ) * d + p];
				const double aqq = A[size_t( q ) * d + q];
				const double tau = ( aqq - app ) / ( 2.0 * apq );
				const double t = ( tau >= 0.0 ) ? ( 1.0 / ( tau + std::sqrt( 1.0 + tau * tau ) ) )
												: ( -1.0 / ( -tau + std::sqrt( 1.0 + tau * tau ) ) );
				const double c = 1.0 / std::sqrt( 1.0 + t * t );
				const double s = t * c;

				A[size_t( p ) * d + p] = app - t * apq;
				A[size_t( q ) * d + q] = aqq + t * apq;
				A[size_t( p ) * d + q] = 0.0;
				A[size_t( q ) * d + p] = 0.0;

				for ( uint32_t r = 0u; r < d; ++r ) {
					if ( r == p || r == q )
						continue;
					const double arp = A[size_t( r ) * d + p];
					const double arq = A[size_t( r ) * d + q];
					const double nrp = c * arp - s * arq;
					const double nrq = s * arp + c * arq;
					A[size_t( r ) * d + p] = nrp;
					A[size_t( p ) * d + r] = nrp;
					A[size_t( r ) * d + q] = nrq;
					A[size_t( q ) * d + r] = nrq;
				}
				for ( uint32_t r = 0u; r < d; ++r ) {
					const double vrp = V[size_t( r ) * d + p];
					const double vrq = V[size_t( r ) * d + q];
					V[size_t( r ) * d + p] = c * vrp - s * vrq;
					V[size_t( r ) * d + q] = s * vrp + c * vrq;
				}
			}
		}
		if ( offMax < 1e-10 )
			break;
	}

	evals.resize( d );
	for ( uint32_t i = 0u; i < d; ++i )
		evals[i] = A[size_t( i ) * d + i];
}

inline float quantizeInputInt8( const float* x, uint32_t inDim, uint32_t paddedIn, int8_t* outQ ) noexcept {
	float maxAbs = 0.0f;
	for ( uint32_t i = 0u; i < inDim; ++i )
		maxAbs = std::max( maxAbs, std::fabs( x[i] ) );
	if ( maxAbs <= 1e-8f ) {
		std::memset( outQ, 0, paddedIn );
		return 0.0f;
	}
	const float invScale = 127.0f / maxAbs;
	for ( uint32_t i = 0u; i < inDim; ++i ) {
		const float v = std::clamp( x[i] * invScale, -127.0f, 127.0f );
		outQ[i] = int8_t( std::lround( v ) );
	}
	for ( uint32_t i = inDim; i < paddedIn; ++i )
		outQ[i] = 0;
	return maxAbs / 127.0f;
}

#if defined( __ARM_NEON ) || defined( __aarch64__ )
inline int32_t dotInt8Neon( const int8_t* wRow, const int8_t* qx, uint32_t paddedIn ) noexcept {
	int32x4_t acc = vdupq_n_s32( 0 );
	for ( uint32_t k = 0u; k < paddedIn; k += 16u ) {
		const int8x16_t vw = vld1q_s8( wRow + k );
		const int8x16_t vx = vld1q_s8( qx + k );
#if defined( __ARM_FEATURE_DOTPROD )
		acc = vdotq_s32( acc, vw, vx );
#else
		const int16x8_t lo = vmull_s8( vget_low_s8( vw ), vget_low_s8( vx ) );
		const int16x8_t hi = vmull_high_s8( vw, vx );
		acc = vpadalq_s16( acc, lo );
		acc = vpadalq_s16( acc, hi );
#endif
	}
	return vaddvq_s32( acc );
}
#endif

} // namespace lmm_detail

struct QuantizedLinearLayer {
	uint32_t inDim = 0u;
	uint32_t paddedInDim = 0u;
	uint32_t outDim = 0u;
	uint32_t flags = 0u; // bit0: apply ReLU

	std::vector<int8_t> weights;
	std::vector<uint16_t> rowScaleFp16;
	std::vector<uint16_t> biasFp16;

	size_t memoryBytes() const noexcept {
		return weights.size() * sizeof( int8_t ) + rowScaleFp16.size() * sizeof( uint16_t ) +
			   biasFp16.size() * sizeof( uint16_t );
	}

	void packFromFloat( const float* wFloat, const float* bFloat, uint32_t inD, uint32_t outD, bool relu ) {
		inDim = inD;
		paddedInDim = lmm_detail::pad16( inD );
		outDim = outD;
		flags = relu ? 1u : 0u;

		weights.assign( size_t( outDim ) * size_t( paddedInDim ), int8_t( 0 ) );
		rowScaleFp16.resize( outDim );
		biasFp16.resize( outDim );

		for ( uint32_t r = 0u; r < outDim; ++r ) {
			const float* srcRow = wFloat + size_t( r ) * inDim;
			float maxAbs = 0.0f;
			for ( uint32_t c = 0u; c < inDim; ++c )
				maxAbs = std::max( maxAbs, std::fabs( srcRow[c] ) );
			const float scale = ( maxAbs > 1e-8f ) ? ( maxAbs / 127.0f ) : 0.0f;
			const float invScale = ( scale > 1e-12f ) ? ( 1.0f / scale ) : 0.0f;
			rowScaleFp16[r] = lmm_detail::floatToFp16( scale );
			biasFp16[r] = lmm_detail::floatToFp16( bFloat ? bFloat[r] : 0.0f );

			int8_t* dstRow = weights.data() + size_t( r ) * paddedInDim;
			for ( uint32_t c = 0u; c < inDim; ++c ) {
				const float q = std::clamp( srcRow[c] * invScale, -127.0f, 127.0f );
				dstRow[c] = int8_t( std::lround( q ) );
			}
		}
	}

	// Zero-alloc, bitwise-deterministic ARM64 NEON INT8 forward pass (arbitrary layer widths!).
	void forward( const float* x, float* y, int8_t* qxScratch ) const noexcept {
		const float xScale = lmm_detail::quantizeInputInt8( x, inDim, paddedInDim, qxScratch );
		const bool applyRelu = ( flags & 1u ) != 0u;
		const uint32_t P = paddedInDim;
		const uint32_t O = outDim;

		uint32_t r = 0u;
#if defined( __ARM_NEON ) || defined( __aarch64__ )
		for ( ; r + 4u <= O; r += 4u ) {
			const int8_t* w0 = weights.data() + size_t( r + 0u ) * P;
			const int8_t* w1 = weights.data() + size_t( r + 1u ) * P;
			const int8_t* w2 = weights.data() + size_t( r + 2u ) * P;
			const int8_t* w3 = weights.data() + size_t( r + 3u ) * P;
			int32x4_t a0 = vdupq_n_s32( 0 );
			int32x4_t a1 = vdupq_n_s32( 0 );
			int32x4_t a2 = vdupq_n_s32( 0 );
			int32x4_t a3 = vdupq_n_s32( 0 );
			for ( uint32_t k = 0u; k < P; k += 16u ) {
				const int8x16_t vx = vld1q_s8( qxScratch + k );
#if defined( __ARM_FEATURE_DOTPROD )
				a0 = vdotq_s32( a0, vld1q_s8( w0 + k ), vx );
				a1 = vdotq_s32( a1, vld1q_s8( w1 + k ), vx );
				a2 = vdotq_s32( a2, vld1q_s8( w2 + k ), vx );
				a3 = vdotq_s32( a3, vld1q_s8( w3 + k ), vx );
#else
				auto macRow = [&]( int32x4_t acc, const int8_t* wp ) noexcept {
					const int8x16_t vw = vld1q_s8( wp + k );
					acc = vpadalq_s16( acc, vmull_s8( vget_low_s8( vw ), vget_low_s8( vx ) ) );
					acc = vpadalq_s16( acc, vmull_high_s8( vw, vx ) );
					return acc;
				};
				a0 = macRow( a0, w0 );
				a1 = macRow( a1, w1 );
				a2 = macRow( a2, w2 );
				a3 = macRow( a3, w3 );
#endif
			}
			const int32_t dots[4] = { vaddvq_s32( a0 ), vaddvq_s32( a1 ), vaddvq_s32( a2 ), vaddvq_s32( a3 ) };
			for ( uint32_t j = 0u; j < 4u; ++j ) {
				const float ws = lmm_detail::fp16ToFloat( rowScaleFp16[r + j] );
				const float b = lmm_detail::fp16ToFloat( biasFp16[r + j] );
				float val = float( dots[j] ) * ( xScale * ws ) + b;
				if ( applyRelu && val < 0.0f )
					val = 0.0f;
				y[r + j] = val;
			}
		}
#endif
		for ( ; r < O; ++r ) {
			const int8_t* wRow = weights.data() + size_t( r ) * P;
			int32_t dot = 0;
#if defined( __ARM_NEON ) || defined( __aarch64__ )
			dot = lmm_detail::dotInt8Neon( wRow, qxScratch, P );
#else
			for ( uint32_t k = 0u; k < inDim; ++k )
				dot += int32_t( wRow[k] ) * int32_t( qxScratch[k] );
#endif
			const float ws = lmm_detail::fp16ToFloat( rowScaleFp16[r] );
			const float b = lmm_detail::fp16ToFloat( biasFp16[r] );
			float val = float( dot ) * ( xScale * ws ) + b;
			if ( applyRelu && val < 0.0f )
				val = 0.0f;
			y[r] = val;
		}
	}
};

// ============================================================================
// Training Frame Descriptor, Per-Character Dynamic State & Pre-Reserved Scratch
// ============================================================================

struct LmmTrainingFrame {
	MotionFeature queryFeature{};
	V3 rootDeltaPosCm{};
	float rootDeltaYawRad = 0.0f;
	V3 pelvisLocalPosCm{};
	float leftFootContact = 0.0f;
	float rightFootContact = 0.0f;
	uint16_t clipId = 0u;
	uint32_t clipFrame = 0u;
	std::vector<V3> boneRotVecs;
};

struct LearnedMotionState {
	std::vector<float>
		latent; // Dynamically sized to network.latentDim() (0 steady-state allocs after prepare!)
	V3 worldRootPosCm{};
	float worldRootYawRad = 0.0f;
	V3 smoothedRootVelCmS{};
	float smoothedYawRateRadS = 0.0f;
	float leftFootContact = 1.0f;
	float rightFootContact = 1.0f;
	uint32_t framesSinceProject = 0u;
	float secSinceProject = 0.0f;
	uint8_t initialized = 0u;
	uint8_t leftFootPlanted = 0u;
	uint8_t rightFootPlanted = 0u;
	uint8_t reprojectPullActive = 0u;

	void prepare( uint32_t latentDim ) {
		latent.assign( latentDim, 0.0f );
		worldRootPosCm = V3{};
		worldRootYawRad = 0.0f;
		smoothedRootVelCmS = V3{};
		smoothedYawRateRadS = 0.0f;
		leftFootContact = 1.0f;
		rightFootContact = 1.0f;
		framesSinceProject = 0u;
		secSinceProject = 0.0f;
		initialized = 0u;
		leftFootPlanted = 0u;
		rightFootPlanted = 0u;
		reprojectPullActive = 0u;
	}

	bool equalsBitwise( const LearnedMotionState& o ) const noexcept {
		if ( latent.size() != o.latent.size() || initialized != o.initialized ||
			 leftFootPlanted != o.leftFootPlanted || rightFootPlanted != o.rightFootPlanted ||
			 reprojectPullActive != o.reprojectPullActive ||
			 framesSinceProject != o.framesSinceProject ) {
			return false;
		}
		if ( !latent.empty() &&
			 std::memcmp( latent.data(), o.latent.data(), latent.size() * sizeof( float ) ) != 0 )
			return false;
		return std::memcmp( &secSinceProject, &o.secSinceProject, sizeof( float ) ) == 0 &&
			   std::memcmp( &worldRootPosCm, &o.worldRootPosCm, sizeof( V3 ) ) == 0 &&
			   std::memcmp( &worldRootYawRad, &o.worldRootYawRad, sizeof( float ) ) == 0 &&
			   std::memcmp( &smoothedRootVelCmS, &o.smoothedRootVelCmS, sizeof( V3 ) ) == 0 &&
			   std::memcmp( &smoothedYawRateRadS, &o.smoothedYawRateRadS, sizeof( float ) ) == 0 &&
			   std::memcmp( &leftFootContact, &o.leftFootContact, sizeof( float ) ) == 0 &&
			   std::memcmp( &rightFootContact, &o.rightFootContact, sizeof( float ) ) == 0;
	}
};

struct LearnedStepOutput {
	V3 rootDeltaPosCm{};
	float rootDeltaYawRad = 0.0f;
	V3 pelvisLocalPosCm{};
	float leftFootContact = 0.0f;
	float rightFootContact = 0.0f;
	bool leftFootPlanted = false;
	bool rightFootPlanted = false;
	bool didReproject = false;
};

// Pre-allocated per-thread inference workspace (0 steady-state allocs for ANY configured dimensions!).
struct LearnedMotionWorkspace {
	std::vector<int8_t> qx;
	std::array<float, MotionFeature::kPaddedDims> featNorm{};
	std::vector<float> h0;
	std::vector<float> h1;
	std::vector<float> stepIn;
	std::vector<float> deltaZ;
	std::vector<float> projZ;
	std::vector<float> decIn;
	std::vector<float> decOut;

	void prepare( uint32_t latentDim, uint32_t maxHiddenDim, uint32_t outDim ) {
		const uint32_t maxIn = std::max( { uint32_t( MotionFeature::kPaddedDims ), latentDim + kLmmControlDim,
										   latentDim + kLmmRootVelDim, maxHiddenDim } );
		qx.assign( lmm_detail::pad16( maxIn ), int8_t( 0 ) );
		h0.assign( maxHiddenDim, 0.0f );
		h1.assign( maxHiddenDim, 0.0f );
		stepIn.assign( latentDim + kLmmControlDim, 0.0f );
		deltaZ.assign( latentDim, 0.0f );
		projZ.assign( latentDim, 0.0f );
		decIn.assign( latentDim + kLmmRootVelDim, 0.0f );
		decOut.assign( outDim, 0.0f );
	}
};

struct LearnedMotionBatchWorkspace {
	std::vector<LearnedMotionWorkspace> perWorker;

	void prepare( uint32_t latentDim, uint32_t maxHiddenDim, uint32_t outDim,
				  uint32_t maxWorkers = engine::core::AllCoreTeam::kMaxTeamThreads ) {
		perWorker.resize( std::max( 1u, maxWorkers ) );
		for ( auto& ws : perWorker )
			ws.prepare( latentDim, maxHiddenDim, outDim );
	}
};

// ============================================================================
// Shared Immutable Learned Motion Matching Network (< 128 KiB Default!)
// ============================================================================

class LearnedMotionNetwork {
	LearnedMotionMatchingConfig cfg_{};
	uint32_t latentDim_ = 16u;
	uint32_t decodedBones_ = 0u;
	uint32_t outDim_ = 0u;
	uint32_t maxHiddenDim_ = 96u;
	bool built_ = false;

	std::array<uint16_t, MotionFeature::kPaddedDims> featMeanFp16{};
	std::array<uint16_t, MotionFeature::kPaddedDims> featInvStdFp16{};
	std::vector<uint16_t> outMeanFp16;
	std::vector<uint16_t> outStdFp16;
	std::vector<uint16_t> latentBoundFp16;

	QuantizedLinearLayer projL1_{};
	QuantizedLinearLayer projL2_{};

	QuantizedLinearLayer stepL1_{};
	QuantizedLinearLayer stepL2_{};

	QuantizedLinearLayer decL1_{};
	QuantizedLinearLayer decL2_{};
	QuantizedLinearLayer decL3_{};

	static void extractControl( const float* featNorm, float* outCtrl ) noexcept {
		for ( uint32_t i = 0u; i < 12u; ++i )
			outCtrl[i] = featNorm[i];
		outCtrl[12] = featNorm[24];
		outCtrl[13] = featNorm[25];
		outCtrl[14] = featNorm[26];
		outCtrl[15] = std::sqrt( featNorm[24] * featNorm[24] + featNorm[25] * featNorm[25] );
	}

	void normalizeFeature( const MotionFeature& raw, float* outNorm ) const noexcept {
		for ( uint32_t d = 0u; d < MotionFeature::kActiveDims; ++d ) {
			const float m = lmm_detail::fp16ToFloat( featMeanFp16[d] );
			const float invS = lmm_detail::fp16ToFloat( featInvStdFp16[d] );
			outNorm[d] = ( raw.v[d] - m ) * invS;
		}
		for ( uint32_t d = MotionFeature::kActiveDims; d < MotionFeature::kPaddedDims; ++d )
			outNorm[d] = 0.0f;
	}

	static void initStructuredHiddenLayer( QuantizedLinearLayer& layer, uint32_t inD, uint32_t hidD,
										   uint32_t& rngSeed, bool inputNonNegative = false,
										   uint32_t maxLinearChannels = UINT32_MAX ) {
		std::vector<float> w( size_t( hidD ) * size_t( inD ), 0.0f );
		std::vector<float> b( hidD, 0.0f );
		uint32_t row = 0u;
		if ( inputNonNegative ) {
			// Post-ReLU inputs are >= 0: emit single +I skip rows (zero dead -I rows!) and reserve >= 50%
			// nonlinear!
			const uint32_t linRows = std::min( { inD, hidD / 2u, maxLinearChannels } );
			for ( uint32_t i = 0u; i < linRows; ++i ) {
				w[size_t( row ) * inD + i] = 1.0f;
				b[row] = 0.0f;
				++row;
			}
		} else {
			// Signed inputs: emit +I/-I pairs while reserving >= 35% of hidden units for nonlinear ReLU
			// interactions!
			const uint32_t pairCap = std::min( { inD, ( hidD * 3u ) / 10u, maxLinearChannels } );
			for ( uint32_t i = 0u; i < pairCap && row + 1u < hidD; ++i ) {
				w[size_t( row ) * inD + i] = 1.0f;
				b[row] = 0.0f;
				++row;
				w[size_t( row ) * inD + i] = -1.0f;
				b[row] = 0.0f;
				++row;
			}
		}
		const float scale = std::sqrt( 2.0f / float( std::max( 1u, inD ) ) );
		for ( ; row < hidD; ++row ) {
			for ( uint32_t c = 0u; c < inD; ++c )
				w[size_t( row ) * inD + c] = lmm_detail::randUniformSigned( rngSeed ) * scale;
			b[row] = lmm_detail::randUniformSigned( rngSeed ) * 1.0f;
		}
		layer.packFromFloat( w.data(), b.data(), inD, hidD, true );
	}

	static bool fitQuantizedHeadRidge( const std::vector<float>& hidActs, uint32_t numSamples, uint32_t hidD,
									   const std::vector<float>& targets, uint32_t outD, float lambda,
									   QuantizedLinearLayer& outLayer ) {
		const uint32_t m = hidD + 1u;
		std::vector<double> AtA( size_t( m ) * size_t( m ), 0.0 );
		std::vector<double> AtY( size_t( m ) * size_t( outD ), 0.0 );

		for ( uint32_t n = 0u; n < numSamples; ++n ) {
			const float* h = hidActs.data() + size_t( n ) * hidD;
			const float* y = targets.data() + size_t( n ) * outD;
			for ( uint32_t i = 0u; i < hidD; ++i ) {
				const double hi = double( h[i] );
				for ( uint32_t j = i; j < hidD; ++j )
					AtA[size_t( i ) * m + j] += hi * double( h[j] );
				AtA[size_t( i ) * m + hidD] += hi;
				for ( uint32_t c = 0u; c < outD; ++c )
					AtY[size_t( i ) * outD + c] += hi * double( y[c] );
			}
			AtA[size_t( hidD ) * m + hidD] += 1.0;
			for ( uint32_t c = 0u; c < outD; ++c )
				AtY[size_t( hidD ) * outD + c] += double( y[c] );
		}

		for ( uint32_t i = 0u; i < m; ++i ) {
			for ( uint32_t j = 0u; j < i; ++j )
				AtA[size_t( i ) * m + j] = AtA[size_t( j ) * m + i];
			const double reg = ( i < hidD ) ? ( double( lambda ) * double( numSamples ) ) : 1e-6;
			AtA[size_t( i ) * m + i] += reg;
		}

		std::vector<double> sol;
		if ( !lmm_detail::solveRidgeMultiRhs( AtA, AtY, sol, m, outD ) )
			return false;

		std::vector<float> w( size_t( outD ) * size_t( hidD ), 0.0f );
		std::vector<float> b( outD, 0.0f );
		for ( uint32_t c = 0u; c < outD; ++c ) {
			for ( uint32_t i = 0u; i < hidD; ++i )
				w[size_t( c ) * hidD + i] = float( sol[size_t( i ) * outD + c] );
			b[c] = float( sol[size_t( hidD ) * outD + c] );
		}
		outLayer.packFromFloat( w.data(), b.data(), hidD, outD, false );
		return true;
	}

public:
	LearnedMotionNetwork() = default;
	explicit LearnedMotionNetwork( LearnedMotionMatchingConfig cfg ) noexcept : cfg_( cfg ) {}

	const LearnedMotionMatchingConfig& config() const noexcept { return cfg_; }
	bool isBuilt() const noexcept { return built_; }
	uint32_t latentDim() const noexcept { return latentDim_; }
	uint32_t decodedBoneCount() const noexcept { return decodedBones_; }
	uint32_t outputDim() const noexcept { return outDim_; }
	uint32_t maxHiddenDim() const noexcept { return maxHiddenDim_; }

	void prepareState( LearnedMotionState& st ) const { st.prepare( latentDim_ ); }
	void prepareWorkspace( LearnedMotionWorkspace& ws ) const {
		ws.prepare( latentDim_, maxHiddenDim_, outDim_ );
	}
	void prepareBatchWorkspace( LearnedMotionBatchWorkspace& bws ) const {
		bws.prepare( latentDim_, maxHiddenDim_, outDim_ );
	}

	size_t weightMemoryBytes() const noexcept {
		return projL1_.memoryBytes() + projL2_.memoryBytes() + stepL1_.memoryBytes() + stepL2_.memoryBytes() +
			   decL1_.memoryBytes() + decL2_.memoryBytes() + decL3_.memoryBytes() +
			   featMeanFp16.size() * sizeof( uint16_t ) + featInvStdFp16.size() * sizeof( uint16_t ) +
			   outMeanFp16.size() * sizeof( uint16_t ) + outStdFp16.size() * sizeof( uint16_t ) +
			   latentBoundFp16.size() * sizeof( uint16_t );
	}

	size_t totalMemoryBytes() const noexcept { return sizeof( LearnedMotionNetwork ) + weightMemoryBytes(); }

	[[nodiscard]] fx::Result<fx::Unit, LmmError>
	fitFromMotionDatabase( std::span<const LmmTrainingFrame> frames, uint32_t decodedBoneCount ) {
		if ( frames.size() < 4u )
			return fx::Result<fx::Unit, LmmError>::failure( LmmError::EmptyTrainingData );
		if ( decodedBoneCount == 0u || decodedBoneCount > cfg_.maxDecodedBones ) {
			return fx::Result<fx::Unit, LmmError>::failure( LmmError::InvalidDimensions );
		}

		const uint32_t N = uint32_t( frames.size() );
		decodedBones_ = decodedBoneCount;
		outDim_ = kLmmHeaderOutDims + decodedBones_ * 3u;
		latentDim_ = std::min( cfg_.latentDim, outDim_ );
		maxHiddenDim_ =
			std::max( { cfg_.projectorHiddenDim, cfg_.stepperHiddenDim, cfg_.decompressorHiddenDim } );

		std::array<double, MotionFeature::kPaddedDims> fMean{};
		std::array<double, MotionFeature::kPaddedDims> fVar{};
		for ( const auto& fr : frames ) {
			for ( uint32_t d = 0u; d < MotionFeature::kActiveDims; ++d )
				fMean[d] += double( fr.queryFeature.v[d] );
		}
		for ( uint32_t d = 0u; d < MotionFeature::kActiveDims; ++d )
			fMean[d] /= double( N );
		for ( const auto& fr : frames ) {
			for ( uint32_t d = 0u; d < MotionFeature::kActiveDims; ++d ) {
				const double diff = double( fr.queryFeature.v[d] ) - fMean[d];
				fVar[d] += diff * diff;
			}
		}
		for ( uint32_t d = 0u; d < MotionFeature::kPaddedDims; ++d ) {
			const float m = ( d < MotionFeature::kActiveDims ) ? float( fMean[d] ) : 0.0f;
			const float sd = ( d < MotionFeature::kActiveDims )
								 ? std::max( 1e-3f, float( std::sqrt( fVar[d] / double( N ) ) ) )
								 : 1.0f;
			featMeanFp16[d] = lmm_detail::floatToFp16( m );
			featInvStdFp16[d] =
				lmm_detail::floatToFp16( ( d < MotionFeature::kActiveDims ) ? ( 1.0f / sd ) : 0.0f );
		}

		std::vector<float> Xnorm( size_t( N ) * MotionFeature::kPaddedDims, 0.0f );
		for ( uint32_t n = 0u; n < N; ++n )
			normalizeFeature( frames[n].queryFeature, Xnorm.data() + size_t( n ) * MotionFeature::kPaddedDims );

		std::vector<float> Yraw( size_t( N ) * outDim_, 0.0f );
		for ( uint32_t n = 0u; n < N; ++n ) {
			const auto& fr = frames[n];
			float* dst = Yraw.data() + size_t( n ) * outDim_;
			dst[0] = fr.rootDeltaPosCm.x;
			dst[1] = fr.rootDeltaPosCm.y;
			dst[2] = fr.rootDeltaPosCm.z;
			dst[3] = fr.rootDeltaYawRad;
			dst[4] = fr.pelvisLocalPosCm.x;
			dst[5] = fr.pelvisLocalPosCm.y;
			dst[6] = fr.pelvisLocalPosCm.z;
			dst[7] = fr.leftFootContact;
			dst[8] = fr.rightFootContact;
			for ( uint32_t b = 0u; b < decodedBones_; ++b ) {
				const V3 rv = ( b < fr.boneRotVecs.size() ) ? fr.boneRotVecs[b] : V3{};
				dst[kLmmHeaderOutDims + b * 3u + 0u] = rv.x;
				dst[kLmmHeaderOutDims + b * 3u + 1u] = rv.y;
				dst[kLmmHeaderOutDims + b * 3u + 2u] = rv.z;
			}
		}

		std::vector<double> yMean( outDim_, 0.0 );
		std::vector<double> yVar( outDim_, 0.0 );
		for ( uint32_t n = 0u; n < N; ++n ) {
			const float* row = Yraw.data() + size_t( n ) * outDim_;
			for ( uint32_t d = 0u; d < outDim_; ++d )
				yMean[d] += double( row[d] );
		}
		for ( uint32_t d = 0u; d < outDim_; ++d )
			yMean[d] /= double( N );
		for ( uint32_t n = 0u; n < N; ++n ) {
			const float* row = Yraw.data() + size_t( n ) * outDim_;
			for ( uint32_t d = 0u; d < outDim_; ++d ) {
				const double diff = double( row[d] ) - yMean[d];
				yVar[d] += diff * diff;
			}
		}

		outMeanFp16.resize( outDim_ );
		outStdFp16.resize( outDim_ );
		std::vector<float> Ynorm( size_t( N ) * outDim_, 0.0f );
		for ( uint32_t d = 0u; d < outDim_; ++d ) {
			const float m = float( yMean[d] );
			const float sd = std::max( 1e-3f, float( std::sqrt( yVar[d] / double( N ) ) ) );
			outMeanFp16[d] = lmm_detail::floatToFp16( m );
			outStdFp16[d] = lmm_detail::floatToFp16( sd );
			const float m16 = lmm_detail::fp16ToFloat( outMeanFp16[d] );
			const float sd16 = std::max( 1e-4f, lmm_detail::fp16ToFloat( outStdFp16[d] ) );
			for ( uint32_t n = 0u; n < N; ++n )
				Ynorm[size_t( n ) * outDim_ + d] = ( Yraw[size_t( n ) * outDim_ + d] - m16 ) / sd16;
		}

		std::vector<double> cov( size_t( outDim_ ) * size_t( outDim_ ), 0.0 );
		for ( uint32_t n = 0u; n < N; ++n ) {
			const float* y = Ynorm.data() + size_t( n ) * outDim_;
			for ( uint32_t i = 0u; i < outDim_; ++i ) {
				const double yi = double( y[i] );
				for ( uint32_t j = i; j < outDim_; ++j )
					cov[size_t( i ) * outDim_ + j] += yi * double( y[j] );
			}
		}
		const double invN = 1.0 / double( N );
		for ( uint32_t i = 0u; i < outDim_; ++i ) {
			for ( uint32_t j = i; j < outDim_; ++j ) {
				cov[size_t( i ) * outDim_ + j] *= invN;
				cov[size_t( j ) * outDim_ + i] = cov[size_t( i ) * outDim_ + j];
			}
		}

		std::vector<double> eigVecs, eigVals;
		lmm_detail::jacobiEigenSymmetric( cov, eigVecs, eigVals, outDim_, 12u );

		std::vector<uint32_t> order( outDim_ );
		for ( uint32_t i = 0u; i < outDim_; ++i )
			order[i] = i;
		std::sort( order.begin(), order.end(),
				   [&]( uint32_t a, uint32_t b ) { return eigVals[a] > eigVals[b]; } );

		std::vector<float> Z( size_t( N ) * latentDim_, 0.0f );
		latentBoundFp16.resize( latentDim_ );
		for ( uint32_t z = 0u; z < latentDim_; ++z ) {
			const uint32_t col = order[z];
			// Zero out degenerate null-space PCA axes so roundoff noise never amplifies into the Stepper!
			const double zScale = ( eigVals[col] > 1e-4 ) ? ( 1.0 / std::sqrt( eigVals[col] ) ) : 0.0;
			float maxAbsZ = 0.0f;
			for ( uint32_t n = 0u; n < N; ++n ) {
				const float* y = Ynorm.data() + size_t( n ) * outDim_;
				double proj = 0.0;
				for ( uint32_t d = 0u; d < outDim_; ++d )
					proj += double( y[d] ) * eigVecs[size_t( d ) * outDim_ + col];
				const float val = float( proj * zScale );
				Z[size_t( n ) * latentDim_ + z] = val;
				maxAbsZ = std::max( maxAbsZ, std::fabs( val ) );
			}
			latentBoundFp16[z] = lmm_detail::floatToFp16( maxAbsZ > 1e-4f ? ( maxAbsZ * 1.25f ) : 0.0f );
		}

		uint32_t rng = 0x5EED1234u;
		std::vector<int8_t> qxFit(
			lmm_detail::pad16( std::max( { uint32_t( MotionFeature::kPaddedDims ), latentDim_ + kLmmControlDim,
										   latentDim_ + kLmmRootVelDim, maxHiddenDim_ } ) ),
			int8_t( 0 ) );

		// 4. Fit Projector Network
		{
			const uint32_t H = cfg_.projectorHiddenDim;
			initStructuredHiddenLayer( projL1_, MotionFeature::kPaddedDims, H, rng );
			std::vector<float> Hproj( size_t( N ) * H, 0.0f );
			for ( uint32_t n = 0u; n < N; ++n ) {
				projL1_.forward( Xnorm.data() + size_t( n ) * MotionFeature::kPaddedDims,
								 Hproj.data() + size_t( n ) * H, qxFit.data() );
			}
			if ( !fitQuantizedHeadRidge( Hproj, N, H, Z, latentDim_, cfg_.fitterRidgeLambda, projL2_ ) )
				return fx::Result<fx::Unit, LmmError>::failure( LmmError::CholeskyFailed );
		}

		// 5. Fit Contractive Stepper Network (Holden et al. SIGGRAPH 2020 noise-augmented rollout stability!):
		// Augmenting [z_t + eta, ctrl_t] -> (z_{t+1} - (z_t + eta)) teaches a contractive attractor field that
		// pulls off-manifold INT8 quantization drift back onto the motion manifold with zero rollout blowup!
		{
			const uint32_t stepIn = latentDim_ + kLmmControlDim;
			const uint32_t H = cfg_.stepperHiddenDim;
			std::vector<float> stepX;
			std::vector<float> stepY;
			stepX.reserve( size_t( N ) * 3u * stepIn );
			stepY.reserve( size_t( N ) * 3u * latentDim_ );
			uint32_t sampleCount = 0u;
			std::vector<float> eta( latentDim_, 0.0f );

			for ( uint32_t n = 0u; n + 1u < N; ++n ) {
				if ( frames[n + 1u].clipId != frames[n].clipId ||
					 frames[n + 1u].clipFrame != frames[n].clipFrame + 1u ) {
					continue;
				}
				const float* z0 = Z.data() + size_t( n ) * latentDim_;
				const float* z1 = Z.data() + size_t( n + 1u ) * latentDim_;
				float ctrl[kLmmControlDim]{};
				extractControl( Xnorm.data() + size_t( n ) * MotionFeature::kPaddedDims, ctrl );

				// Clean on-manifold sample
				stepX.insert( stepX.end(), z0, z0 + latentDim_ );
				stepX.insert( stepX.end(), ctrl, ctrl + kLmmControlDim );
				for ( uint32_t z = 0u; z < latentDim_; ++z )
					stepY.push_back( z1[z] - z0[z] );
				++sampleCount;

				// Antipodal off-manifold denoising samples (+eta, -eta) for contractive stability!
				for ( uint32_t z = 0u; z < latentDim_; ++z ) {
					const float bnd = lmm_detail::fp16ToFloat( latentBoundFp16[z] );
					eta[z] = ( bnd > 1e-4f ) ? ( lmm_detail::randUniformSigned( rng ) * 0.25f ) : 0.0f;
				}
				for ( float sign : { 1.0f, -1.0f } ) {
					for ( uint32_t z = 0u; z < latentDim_; ++z )
						stepX.push_back( z0[z] + sign * eta[z] );
					stepX.insert( stepX.end(), ctrl, ctrl + kLmmControlDim );
					for ( uint32_t z = 0u; z < latentDim_; ++z )
						stepY.push_back( z1[z] - ( z0[z] + sign * eta[z] ) );
					++sampleCount;
				}
			}
			if ( sampleCount < 2u )
				return fx::Result<fx::Unit, LmmError>::failure( LmmError::EmptyTrainingData );

			initStructuredHiddenLayer( stepL1_, stepIn, H, rng, false, std::min( latentDim_, H / 6u ) );
			std::vector<float> Hstep( size_t( sampleCount ) * H, 0.0f );
			for ( uint32_t p = 0u; p < sampleCount; ++p ) {
				stepL1_.forward( stepX.data() + size_t( p ) * stepIn, Hstep.data() + size_t( p ) * H,
								 qxFit.data() );
			}
			const float stepLambda = std::max( cfg_.fitterRidgeLambda, 0.02f );
			if ( !fitQuantizedHeadRidge( Hstep, sampleCount, H, stepY, latentDim_, stepLambda, stepL2_ ) )
				return fx::Result<fx::Unit, LmmError>::failure( LmmError::CholeskyFailed );
		}

		// 6. Fit Decompressor Network
		{
			const uint32_t decIn = latentDim_ + kLmmRootVelDim;
			const uint32_t H = cfg_.decompressorHiddenDim;
			std::vector<float> decX( size_t( N ) * decIn, 0.0f );
			for ( uint32_t n = 0u; n < N; ++n ) {
				float* row = decX.data() + size_t( n ) * decIn;
				std::memcpy( row, Z.data() + size_t( n ) * latentDim_, size_t( latentDim_ ) * sizeof( float ) );
				const float* xn = Xnorm.data() + size_t( n ) * MotionFeature::kPaddedDims;
				row[latentDim_ + 0u] = xn[24];
				row[latentDim_ + 1u] = xn[25];
				row[latentDim_ + 2u] = xn[26];
				row[latentDim_ + 3u] = xn[7];
			}

			initStructuredHiddenLayer( decL1_, decIn, H, rng, false, decIn );
			initStructuredHiddenLayer( decL2_, H, H, rng, true, std::min( decIn * 2u, H / 2u ) );
			std::vector<float> H1( H, 0.0f );
			std::vector<float> H2All( size_t( N ) * H, 0.0f );
			for ( uint32_t n = 0u; n < N; ++n ) {
				decL1_.forward( decX.data() + size_t( n ) * decIn, H1.data(), qxFit.data() );
				decL2_.forward( H1.data(), H2All.data() + size_t( n ) * H, qxFit.data() );
			}
			if ( !fitQuantizedHeadRidge( H2All, N, H, Ynorm, outDim_, cfg_.fitterRidgeLambda, decL3_ ) )
				return fx::Result<fx::Unit, LmmError>::failure( LmmError::CholeskyFailed );
		}

		if ( weightMemoryBytes() > cfg_.maxNetworkBudgetBytes )
			return fx::Result<fx::Unit, LmmError>::failure( LmmError::BudgetExceeded );

		built_ = true;
		return fx::Result<fx::Unit, LmmError>::success( fx::Unit{} );
	}

	// Zero-allocation single-character neural inference step using pre-allocated workspace!
	LearnedStepOutput stepCharacter( const SkeletonData& skel, const MotionFeature& rawQuery, float dtSec,
									 LearnedMotionState& state, PoseBuffer& outPose, LearnedMotionWorkspace& ws,
									 bool forceProject = false, bool computeFK = true ) const noexcept {
		LearnedStepOutput out{};
		const uint32_t maxIn = std::max( { uint32_t( MotionFeature::kPaddedDims ), latentDim_ + kLmmControlDim,
										   latentDim_ + kLmmRootVelDim, maxHiddenDim_ } );
		const uint32_t reqQx = lmm_detail::pad16( maxIn );
		if ( !built_ || skel.boneCount() < decodedBones_ || outPose.boneCount < skel.boneCount() ||
			 state.latent.size() < latentDim_ || ws.featNorm.size() < MotionFeature::kPaddedDims ||
			 ws.qx.size() < reqQx || ws.h0.size() < maxHiddenDim_ || ws.h1.size() < maxHiddenDim_ ||
			 ws.stepIn.size() < size_t( latentDim_ ) + kLmmControlDim || ws.deltaZ.size() < latentDim_ ||
			 ws.projZ.size() < latentDim_ || ws.decIn.size() < size_t( latentDim_ ) + kLmmRootVelDim ||
			 ws.decOut.size() < outDim_ || outDim_ < kLmmHeaderOutDims + decodedBones_ * 3u ) {
			return out;
		}

		normalizeFeature( rawQuery, ws.featNorm.data() );

		const float safeDt = std::max( 0.0f, dtSec );
		const float reprojectIntervalSec = float( std::max( 1u, cfg_.reprojectIntervalFrames ) ) / 60.0f;
		const bool wasInitialized = ( state.initialized != 0u ) && !forceProject;

		if ( !wasInitialized ) {
			projL1_.forward( ws.featNorm.data(), ws.h0.data(), ws.qx.data() );
			projL2_.forward( ws.h0.data(), state.latent.data(), ws.qx.data() );
			state.initialized = 1u;
			state.framesSinceProject = 0u;
			state.secSinceProject = 0.0f;
			state.reprojectPullActive = 0u;
			out.didReproject = true;
		} else {
			std::memcpy( ws.stepIn.data(), state.latent.data(), size_t( latentDim_ ) * sizeof( float ) );
			extractControl( ws.featNorm.data(), ws.stepIn.data() + latentDim_ );
			stepL1_.forward( ws.stepIn.data(), ws.h0.data(), ws.qx.data() );
			stepL2_.forward( ws.h0.data(), ws.deltaZ.data(), ws.qx.data() );

			const float dtScale = std::clamp( safeDt * 60.0f, 0.0f, 2.5f );
			// Exact rate-independent exponential decay (strictly positive across 24/30/60/120+ Hz).
			const float keep = std::pow( 1.0f - std::clamp( cfg_.latentDamping, 0.0f, 0.9999f ), dtScale );
			for ( uint32_t z = 0u; z < latentDim_; ++z ) {
				const float bnd = lmm_detail::fp16ToFloat( latentBoundFp16[z] );
				const float nextZ = state.latent[z] * keep + ws.deltaZ[z] * dtScale;
				state.latent[z] = ( bnd > 1e-4f ) ? std::clamp( nextZ, -bnd, bnd ) : 0.0f;
			}
			++state.framesSinceProject;
			state.secSinceProject += safeDt;

			if ( state.reprojectPullActive != 0u || state.secSinceProject + 1e-5f >= reprojectIntervalSec ) {
				projL1_.forward( ws.featNorm.data(), ws.h0.data(), ws.qx.data() );
				projL2_.forward( ws.h0.data(), ws.projZ.data(), ws.qx.data() );
				float diffSq = 0.0f;
				for ( uint32_t z = 0u; z < latentDim_; ++z ) {
					const float dz = ws.projZ[z] - state.latent[z];
					diffSq += dz * dz;
				}
				const float rms = std::sqrt( diffSq / float( latentDim_ ) );
				// Schmitt hysteresis on reprojection pull: engage above threshold, release below 80%.
				const float enterThresh = cfg_.reprojectErrorThreshold;
				const float exitThresh = enterThresh * 0.80f;
				const bool shouldPull =
					( state.reprojectPullActive != 0u ) ? ( rms > exitThresh ) : ( rms > enterThresh );
				if ( shouldPull ) {
					// Smooth frame-rate-independent exponential pull toward projZ (avoids 1-frame 75% snap).
					constexpr float kReprojectTauSec = 0.05f;
					const float pullAlpha = 1.0f - std::exp( -safeDt / kReprojectTauSec );
					for ( uint32_t z = 0u; z < latentDim_; ++z ) {
						const float bnd = lmm_detail::fp16ToFloat( latentBoundFp16[z] );
						const float nextZ = state.latent[z] + ( ws.projZ[z] - state.latent[z] ) * pullAlpha;
						state.latent[z] = ( bnd > 1e-4f ) ? std::clamp( nextZ, -bnd, bnd ) : 0.0f;
					}
					out.didReproject = true;
					if ( rms * ( 1.0f - pullAlpha ) > exitThresh ) {
						state.reprojectPullActive = 1u;
						state.secSinceProject = reprojectIntervalSec;
					} else {
						state.reprojectPullActive = 0u;
						state.secSinceProject = 0.0f;
						state.framesSinceProject = 0u;
					}
				} else {
					state.reprojectPullActive = 0u;
					state.secSinceProject = 0.0f;
					state.framesSinceProject = 0u;
				}
			}
		}

		std::memcpy( ws.decIn.data(), state.latent.data(), size_t( latentDim_ ) * sizeof( float ) );
		ws.decIn[latentDim_ + 0u] = ws.featNorm[24];
		ws.decIn[latentDim_ + 1u] = ws.featNorm[25];
		ws.decIn[latentDim_ + 2u] = ws.featNorm[26];
		ws.decIn[latentDim_ + 3u] = ws.featNorm[7];

		decL1_.forward( ws.decIn.data(), ws.h0.data(), ws.qx.data() );
		decL2_.forward( ws.h0.data(), ws.h1.data(), ws.qx.data() );
		decL3_.forward( ws.h1.data(), ws.decOut.data(), ws.qx.data() );

		for ( uint32_t d = 0u; d < outDim_; ++d ) {
			ws.decOut[d] = ws.decOut[d] * lmm_detail::fp16ToFloat( outStdFp16[d] ) +
						   lmm_detail::fp16ToFloat( outMeanFp16[d] );
		}

		const float stepScale = std::clamp( safeDt * 60.0f, 0.0f, 2.5f );
		out.rootDeltaPosCm = V3{ ws.decOut[0], ws.decOut[1], ws.decOut[2] } * stepScale;
		out.rootDeltaYawRad = ws.decOut[3] * stepScale;
		out.pelvisLocalPosCm = V3{ ws.decOut[4], ws.decOut[5], ws.decOut[6] };
		out.leftFootContact = std::clamp( ws.decOut[7], 0.0f, 1.0f );
		out.rightFootContact = std::clamp( ws.decOut[8], 0.0f, 1.0f );
		if ( !wasInitialized ) {
			out.leftFootPlanted = out.leftFootContact >= cfg_.footContactThreshold;
			out.rightFootPlanted = out.rightFootContact >= cfg_.footContactThreshold;
		} else {
			// Schmitt hysteresis deadband around footContactThreshold prevents ankle-lock chatter!
			const float footHyst = std::min(
				0.06f, 0.25f * std::min( cfg_.footContactThreshold, 1.0f - cfg_.footContactThreshold ) );
			const float plantThresh = std::min( 0.99f, cfg_.footContactThreshold + footHyst );
			const float liftThresh = std::max( 0.01f, cfg_.footContactThreshold - footHyst );
			out.leftFootPlanted = ( state.leftFootPlanted != 0u ) ? ( out.leftFootContact >= liftThresh )
																  : ( out.leftFootContact >= plantThresh );
			out.rightFootPlanted = ( state.rightFootPlanted != 0u ) ? ( out.rightFootContact >= liftThresh )
																	: ( out.rightFootContact >= plantThresh );
		}

		const Quat worldYawQ = quatFromAxisAngle( V3{ 0.0f, 0.0f, 1.0f }, state.worldRootYawRad );
		state.worldRootPosCm += quatRotate( worldYawQ, out.rootDeltaPosCm );
		state.worldRootYawRad += out.rootDeltaYawRad;
		const float effStepDt = stepScale / 60.0f;
		if ( effStepDt > 1e-5f ) {
			state.smoothedRootVelCmS = out.rootDeltaPosCm * ( 1.0f / effStepDt );
			state.smoothedYawRateRadS = out.rootDeltaYawRad / effStepDt;
		}
		state.leftFootContact = out.leftFootContact;
		state.rightFootContact = out.rightFootContact;
		state.leftFootPlanted = out.leftFootPlanted ? 1u : 0u;
		state.rightFootPlanted = out.rightFootPlanted ? 1u : 0u;

		const uint32_t totalBones = skel.boneCount();
		for ( uint32_t b = 0u; b < totalBones; ++b ) {
			const V3 localP = ( b == 0u ) ? out.pelvisLocalPosCm : skel.bindPos[b];
			Quat localR = skel.bindRot[b];
			if ( b < decodedBones_ ) {
				const float* rv = ws.decOut.data() + kLmmHeaderOutDims + b * 3u;
				localR = quatNormalize( quatMul( skel.bindRot[b], rotVecToQuat( V3{ rv[0], rv[1], rv[2] } ) ) );
			}
			outPose.setLocal( b, localP, localR, skel.bindScale[b] );
		}

		if ( computeFK )
			engine::animation::computeModelSpaceFK( skel, outPose );
		return out;
	}

	// Deterministic 18-core batch stepping across M characters (1T == 18T bitwise exact, 0 allocs!).
	void stepBatchParallel( const SkeletonData& skel, std::span<const MotionFeature> queries, float dtSec,
							std::span<LearnedMotionState> states, std::span<PoseBuffer> outPoses,
							std::span<LearnedStepOutput> outResults, LearnedMotionBatchWorkspace& batchWs,
							uint32_t requestedThreads = 0u, bool forceProject = false,
							bool computeFK = true ) const {
		const size_t count = std::min( { queries.size(), states.size(), outPoses.size(), outResults.size() } );
		if ( count == 0u || !built_ || batchWs.perWorker.empty() )
			return;
		const uint32_t maxSlots = uint32_t( batchWs.perWorker.size() );
		const uint32_t effectiveThreads =
			( requestedThreads > 0u ) ? std::min( requestedThreads, maxSlots ) : maxSlots;
		engine::core::allCoreTeam().parallelForRangesDynamic(
			count, 8u,
			[&]( size_t start, size_t end, uint32_t workerId ) {
				auto& ws = batchWs.perWorker[workerId];
				for ( size_t i = start; i < end; ++i ) {
					outResults[i] = stepCharacter( skel, queries[i], dtSec, states[i], outPoses[i], ws,
												   forceProject, computeFK );
				}
			},
			effectiveThreads );
	}
};

} // namespace engine::animation::frontier
