#pragma once

#include "Engine/AI/HTN/WorldState.hpp"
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
// Infinite-Axis NEON Response-Curve Utility Scorer x HTN Goal Selector +
// Fairness-Bounded 64-Byte Per-Encounter Opponent Habit Model
//
// - Composable normalized response curves (Linear, Quadratic, Logistic, Logit,
//   Inverse, Piecewise) evaluated in 4-wide ARM64 NEON with exact geometric-mean
//   compensation (removing the (1 - 1/k) dimensional penalty of k-axis products
//   while preserving hard 0-vetoes and k=1 identity), hysteresis/momentum bonus
//   (eliminating frame-to-frame goal thrashing), and direct HTN WorldState goal
//   binding (`syncGoalToHtnWorldState`).
// - Compact 64-byte per-encounter `OpponentHabitModel` tracking ONLY observed
//   player habits via EMAs (dodge-left vs dodge-right bias, parry-timing/spam,
//   heal-punish distance, ranged spam, high-ground camping, guard-heavy stance)
//   and outputting strictly fairness-capped tactical counter-modifiers (never
//   input-reading!) with clean decay/reset between encounters.
// - Strict opt-in Decima Entity traits (`UtilityBrainComponent`,
//   `OpponentModelComponent`): 0 bytes and 0 cycles for entities that omit them.
// ============================================================================

inline constexpr size_t kMaxUtilityAxes = 32u;
inline constexpr size_t kMaxConsiderationsPerAction = 8u;
inline constexpr size_t kMaxUtilityActionsPerSet = 16u;
inline constexpr uint16_t kInvalidUtilityAction = 0xFFFFu;

enum class ResponseCurveKind : uint8_t {
	Linear = 0,
	Quadratic = 1,
	Logistic = 2,
	Logit = 3,
	Inverse = 4,
	Piecewise = 5,
};

enum class UtilityCounterTag : uint8_t {
	None = 0,
	Feint = 1,
	DelayedSwing = 2,
	FlankLeft = 3,
	FlankRight = 4,
	GuardBreak = 5,
	HealPunish = 6,
	AntiRanged = 7,
	HighGroundFlush = 8,
};

enum class ObservedPlayerAction : uint8_t {
	DodgeLeft = 0,
	DodgeRight = 1,
	DodgeBack = 2,
	ParryEarly = 3,
	ParryReactive = 4,
	HealUse = 5,
	RangedAttack = 6,
	HighGroundHold = 7,
	GuardHold = 8,
	MeleeRush = 9,
};

struct UtilityAdaptiveAiConfig {
	float compensationStrength = 1.0f;
	float defaultHysteresisBonus = 0.08f;
	float defaultMomentumBonus = 0.12f;
	float defaultMomentumDecaySec = 1.5f;
	float defaultMinActionHoldSec = 0.45f;
	float switchThresholdMargin = 0.05f;
	uint32_t parallelMinAgents = 64u;

	float habitEmaAlpha = 0.22f;
	float habitDecayRatePerSec = 0.03f;
	uint32_t minObservationsForAdaptation = 3u;
	uint32_t fullConfidenceObservations = 10u;
	float maxGlobalAdaptationCap = 0.65f;
	float maxFeintRate = 0.45f;
	float maxDelayedSwingProb = 0.40f;
	float maxFlankBias = 0.35f;
	float maxGuardBreakBonus = 0.45f;
	float maxHealPunishBonus = 0.40f;
	float maxAntiRangedBonus = 0.40f;
	float maxHighGroundFlushBonus = 0.40f;
	uint32_t maxUtilityAxes = static_cast<uint32_t>( kMaxUtilityAxes );
	uint32_t maxConsiderationsPerAction = static_cast<uint32_t>( kMaxConsiderationsPerAction );
	uint32_t maxUtilityActionsPerSet = static_cast<uint32_t>( kMaxUtilityActionsPerSet );

	[[nodiscard]] static engine::core::ConfigResult<UtilityAdaptiveAiConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		UtilityAdaptiveAiConfig cfg{};
		cfg.compensationStrength = r.requireFloat( "compensation_strength", 0.0f, 1.0f );
		cfg.defaultHysteresisBonus = r.requireFloat( "default_hysteresis_bonus", 0.0f, 1.0f );
		cfg.defaultMomentumBonus = r.requireFloat( "default_momentum_bonus", 0.0f, 1.0f );
		cfg.defaultMomentumDecaySec = r.requireFloat( "default_momentum_decay_sec", 0.05f, 30.0f );
		cfg.defaultMinActionHoldSec = r.requireFloat( "default_min_action_hold_sec", 0.0f, 10.0f );
		cfg.switchThresholdMargin = r.requireFloat( "switch_threshold_margin", 0.0f, 0.5f );
		cfg.parallelMinAgents = r.requireUint( "parallel_min_agents", 1u, 65536u );

		cfg.habitEmaAlpha = r.requireFloat( "habit_ema_alpha", 0.01f, 0.75f );
		cfg.habitDecayRatePerSec = r.requireFloat( "habit_decay_rate_per_sec", 0.0f, 2.0f );
		cfg.minObservationsForAdaptation = r.requireUint( "min_observations_for_adaptation", 1u, 10000u );
		cfg.fullConfidenceObservations = r.requireUint( "full_confidence_observations", 1u, 100000u );
		cfg.maxGlobalAdaptationCap = r.requireFloat( "max_global_adaptation_cap", 0.0f, 0.85f );
		cfg.maxFeintRate = r.requireFloat( "max_feint_rate", 0.0f, 0.75f );
		cfg.maxDelayedSwingProb = r.requireFloat( "max_delayed_swing_prob", 0.0f, 0.75f );
		cfg.maxFlankBias = r.requireFloat( "max_flank_bias", 0.0f, 0.75f );
		cfg.maxGuardBreakBonus = r.requireFloat( "max_guard_break_bonus", 0.0f, 0.75f );
		cfg.maxHealPunishBonus = r.requireFloat( "max_heal_punish_bonus", 0.0f, 0.75f );
		cfg.maxAntiRangedBonus = r.requireFloat( "max_anti_ranged_bonus", 0.0f, 0.75f );
		cfg.maxHighGroundFlushBonus = r.requireFloat( "max_high_ground_flush_bonus", 0.0f, 0.75f );
		if ( obj.contains( "max_utility_axes" ) )
			cfg.maxUtilityAxes = r.requireUint( "max_utility_axes", 4u, 1024u );
		if ( obj.contains( "max_considerations_per_action" ) )
			cfg.maxConsiderationsPerAction = r.requireUint( "max_considerations_per_action", 1u, 64u );
		if ( obj.contains( "max_utility_actions_per_set" ) )
			cfg.maxUtilityActionsPerSet = r.requireUint( "max_utility_actions_per_set", 1u, 512u );

		if ( r.ok() && cfg.fullConfidenceObservations < cfg.minObservationsForAdaptation ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "full_confidence_observations",
					"full_confidence_observations must be >= min_observations_for_adaptation" );
		}
		if ( auto st = r.finishStrict(); !st )
			return engine::core::configErr<UtilityAdaptiveAiConfig>( std::move( st ).error() );
		return engine::core::configOk<UtilityAdaptiveAiConfig>( cfg );
	}

	[[nodiscard]] static engine::core::ConfigResult<const UtilityAdaptiveAiConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<UtilityAdaptiveAiConfig>( "AI/UtilityAdaptiveAI" );
	}
};

// ============================================================================
// Response Curves (Scalar + 4-Wide ARM64 NEON SIMD)
// ============================================================================
struct ResponseCurve {
	ResponseCurveKind kind = ResponseCurveKind::Linear;
	uint8_t pad[3]{};
	float slope = 1.0f;
	float exponent = 2.0f;
	float xShift = 0.0f;
	float yShift = 0.0f;
	std::array<float, 4> knotX{ 0.0f, 0.33333334f, 0.66666669f, 1.0f };
	std::array<float, 4> knotY{ 0.0f, 0.33333334f, 0.66666669f, 1.0f };

	[[nodiscard]] static constexpr ResponseCurve linear( float m = 1.0f, float x0 = 0.0f,
														 float b = 0.0f ) noexcept {
		ResponseCurve c{};
		c.kind = ResponseCurveKind::Linear;
		c.slope = m;
		c.xShift = x0;
		c.yShift = b;
		return c;
	}

	[[nodiscard]] static constexpr ResponseCurve quadratic( float m = 1.0f, float k = 2.0f, float x0 = 0.0f,
															float b = 0.0f ) noexcept {
		ResponseCurve c{};
		c.kind = ResponseCurveKind::Quadratic;
		c.slope = m;
		c.exponent = k;
		c.xShift = x0;
		c.yShift = b;
		return c;
	}

	[[nodiscard]] static constexpr ResponseCurve logistic( float steepness = 10.0f, float midpoint = 0.5f,
														   float b = 0.0f ) noexcept {
		ResponseCurve c{};
		c.kind = ResponseCurveKind::Logistic;
		c.slope = steepness;
		c.xShift = midpoint;
		c.yShift = b;
		return c;
	}

	[[nodiscard]] static constexpr ResponseCurve logit( float slopeScale = 0.18f, float x0 = 0.0f,
														float b = 0.0f ) noexcept {
		ResponseCurve c{};
		c.kind = ResponseCurveKind::Logit;
		c.slope = slopeScale;
		c.xShift = x0;
		c.yShift = b;
		return c;
	}

	[[nodiscard]] static constexpr ResponseCurve inverse( float m = 1.0f, float k = 3.0f, float x0 = 0.0f,
														  float b = 0.0f ) noexcept {
		ResponseCurve c{};
		c.kind = ResponseCurveKind::Inverse;
		c.slope = m;
		c.exponent = k;
		c.xShift = x0;
		c.yShift = b;
		return c;
	}

	[[nodiscard]] static constexpr ResponseCurve piecewise( std::array<float, 4> kx,
															std::array<float, 4> ky ) noexcept {
		ResponseCurve c{};
		c.kind = ResponseCurveKind::Piecewise;
		c.knotX = kx;
		c.knotY = ky;
		return c;
	}

	[[nodiscard]] float evaluateScalar( float x ) const noexcept {
		const float xc = std::clamp( x, 0.0f, 1.0f );
		float out = 0.0f;
		switch ( kind ) {
			case ResponseCurveKind::Linear:
				out = slope * ( xc - xShift ) + yShift;
				break;
			case ResponseCurveKind::Quadratic: {
				const float t = std::clamp( xc - xShift, 0.0f, 1.0f );
				out = slope * std::pow( t, std::max( 0.05f, exponent ) ) + yShift;
				break;
			}
			case ResponseCurveKind::Logistic: {
				const float z = std::clamp( -slope * ( xc - xShift ), -40.0f, 40.0f );
				out = yShift + 1.0f / ( 1.0f + std::exp( z ) );
				break;
			}
			case ResponseCurveKind::Logit: {
				const float t = std::clamp( xc - xShift, 0.001f, 0.999f );
				out = 0.5f + yShift + slope * std::log( t / ( 1.0f - t ) );
				break;
			}
			case ResponseCurveKind::Inverse: {
				const float t = std::max( 0.0f, xc - xShift );
				out = yShift + slope / ( 1.0f + std::max( 0.0f, exponent ) * t );
				break;
			}
			case ResponseCurveKind::Piecewise: {
				if ( xc <= knotX[0] ) {
					out = knotY[0];
				} else if ( xc >= knotX[3] ) {
					out = knotY[3];
				} else {
					for ( size_t s = 0u; s < 3u; ++s ) {
						if ( xc <= knotX[s + 1u] ) {
							const float span = std::max( 1e-6f, knotX[s + 1u] - knotX[s] );
							const float f = std::clamp( ( xc - knotX[s] ) / span, 0.0f, 1.0f );
							out = knotY[s] + f * ( knotY[s + 1u] - knotY[s] );
							break;
						}
					}
				}
				break;
			}
		}
		return std::isfinite( out ) ? std::clamp( out, 0.0f, 1.0f ) : 0.0f;
	}
};
static_assert( sizeof( ResponseCurve ) == 52u );
static_assert( std::is_trivially_copyable_v<ResponseCurve> );

namespace detail {

#if defined( __ARM_NEON ) && defined( __aarch64__ )
// High-precision range-reduced 4-wide ARM64 NEON exp(x) (< 1e-6 relative error on [-20, 20]).
[[nodiscard]] inline float32x4_t neonFastExp4( float32x4_t x ) noexcept {
	const float32x4_t clamped = vmaxq_f32( vdupq_n_f32( -40.0f ), vminq_f32( vdupq_n_f32( 40.0f ), x ) );
	const float32x4_t log2e = vdupq_n_f32( 1.4426950408889634f );
	const float32x4_t ln2 = vdupq_n_f32( 0.6931471805599453f );
	const float32x4_t n = vrndnq_f32( vmulq_f32( clamped, log2e ) );
	const float32x4_t r = vfmsq_f32( clamped, n, ln2 );

	float32x4_t p = vdupq_n_f32( 0.008333334f );
	p = vfmaq_f32( vdupq_n_f32( 0.041666668f ), p, r );
	p = vfmaq_f32( vdupq_n_f32( 0.16666667f ), p, r );
	p = vfmaq_f32( vdupq_n_f32( 0.5f ), p, r );
	p = vfmaq_f32( vdupq_n_f32( 1.0f ), p, r );
	p = vfmaq_f32( vdupq_n_f32( 1.0f ), p, r );

	const int32x4_t ni = vcvtq_s32_f32( n );
	const int32x4_t pow2i = vshlq_n_s32( vaddq_s32( ni, vdupq_n_s32( 127 ) ), 23 );
	return vmulq_f32( p, vreinterpretq_f32_s32( pow2i ) );
}

// High-precision range-reduced 4-wide ARM64 NEON ln(x) for x > 0 (< 2e-6 error).
[[nodiscard]] inline float32x4_t neonFastLog4( float32x4_t x ) noexcept {
	const float32x4_t safeX = vmaxq_f32( x, vdupq_n_f32( 1e-12f ) );
	const int32x4_t xi = vreinterpretq_s32_f32( safeX );
	int32x4_t expI = vsubq_s32( vshrq_n_s32( xi, 23 ), vdupq_n_s32( 127 ) );
	const int32x4_t mantBits =
		vorrq_s32( vandq_s32( xi, vdupq_n_s32( 0x007FFFFF ) ), vdupq_n_s32( 0x3F800000 ) );
	float32x4_t m = vreinterpretq_f32_s32( mantBits );

	const uint32x4_t gtSqrt2 = vcgtq_f32( m, vdupq_n_f32( 1.4142135623730951f ) );
	m = vbslq_f32( gtSqrt2, vmulq_f32( m, vdupq_n_f32( 0.5f ) ), m );
	expI = vsubq_s32( expI, vreinterpretq_s32_u32( gtSqrt2 ) ); // gtSqrt2 lanes are -1 -> subtracts -1 == +1

	const float32x4_t one = vdupq_n_f32( 1.0f );
	const float32x4_t u = vdivq_f32( vsubq_f32( m, one ), vaddq_f32( m, one ) );
	const float32x4_t u2 = vmulq_f32( u, u );

	float32x4_t poly = vdupq_n_f32( 1.0f / 7.0f );
	poly = vfmaq_f32( vdupq_n_f32( 1.0f / 5.0f ), poly, u2 );
	poly = vfmaq_f32( vdupq_n_f32( 1.0f / 3.0f ), poly, u2 );
	poly = vfmaq_f32( one, poly, u2 );
	const float32x4_t lnM = vmulq_f32( vmulq_f32( vdupq_n_f32( 2.0f ), u ), poly );
	return vfmaq_f32( lnM, vcvtq_f32_s32( expI ), vdupq_n_f32( 0.6931471805599453f ) );
}

[[nodiscard]] inline float32x4_t evalResponseCurveNeon4( const ResponseCurve& c, float32x4_t xRaw ) noexcept {
	const float32x4_t zero = vdupq_n_f32( 0.0f );
	const float32x4_t one = vdupq_n_f32( 1.0f );
	const float32x4_t xc = vminq_f32( one, vmaxq_f32( zero, xRaw ) );
	const float32x4_t vSlope = vdupq_n_f32( c.slope );
	const float32x4_t vX0 = vdupq_n_f32( c.xShift );
	const float32x4_t vY0 = vdupq_n_f32( c.yShift );
	float32x4_t out = zero;

	switch ( c.kind ) {
		case ResponseCurveKind::Linear:
			out = vfmaq_f32( vY0, vSlope, vsubq_f32( xc, vX0 ) );
			break;
		case ResponseCurveKind::Quadratic: {
			const float32x4_t t = vminq_f32( one, vmaxq_f32( zero, vsubq_f32( xc, vX0 ) ) );
			const float k = std::max( 0.05f, c.exponent );
			float32x4_t pw;
			if ( std::fabs( k - 2.0f ) < 1e-6f ) {
				pw = vmulq_f32( t, t );
			} else if ( std::fabs( k - 3.0f ) < 1e-6f ) {
				pw = vmulq_f32( vmulq_f32( t, t ), t );
			} else if ( std::fabs( k - 0.5f ) < 1e-6f ) {
				pw = vsqrtq_f32( t );
			} else {
				const uint32x4_t pos = vcgtq_f32( t, vdupq_n_f32( 1e-12f ) );
				pw = vbslq_f32( pos, neonFastExp4( vmulq_f32( vdupq_n_f32( k ), neonFastLog4( t ) ) ), zero );
			}
			out = vfmaq_f32( vY0, vSlope, pw );
			break;
		}
		case ResponseCurveKind::Logistic: {
			const float32x4_t z = vnegq_f32( vmulq_f32( vSlope, vsubq_f32( xc, vX0 ) ) );
			const float32x4_t denom = vaddq_f32( one, neonFastExp4( z ) );
			out = vaddq_f32( vY0, vdivq_f32( one, denom ) );
			break;
		}
		case ResponseCurveKind::Logit: {
			const float32x4_t t =
				vminq_f32( vdupq_n_f32( 0.999f ), vmaxq_f32( vdupq_n_f32( 0.001f ), vsubq_f32( xc, vX0 ) ) );
			const float32x4_t ratio = vdivq_f32( t, vsubq_f32( one, t ) );
			out = vfmaq_f32( vaddq_f32( vdupq_n_f32( 0.5f ), vY0 ), vSlope, neonFastLog4( ratio ) );
			break;
		}
		case ResponseCurveKind::Inverse: {
			const float32x4_t t = vmaxq_f32( zero, vsubq_f32( xc, vX0 ) );
			const float32x4_t denom = vfmaq_f32( one, vdupq_n_f32( std::max( 0.0f, c.exponent ) ), t );
			out = vaddq_f32( vY0, vdivq_f32( vSlope, denom ) );
			break;
		}
		case ResponseCurveKind::Piecewise: {
			const float32x4_t x0 = vdupq_n_f32( c.knotX[0] );
			const float32x4_t x1 = vdupq_n_f32( c.knotX[1] );
			const float32x4_t x2 = vdupq_n_f32( c.knotX[2] );
			const float32x4_t x3 = vdupq_n_f32( c.knotX[3] );
			const float32x4_t y0 = vdupq_n_f32( c.knotY[0] );
			const float32x4_t y1 = vdupq_n_f32( c.knotY[1] );
			const float32x4_t y2 = vdupq_n_f32( c.knotY[2] );
			const float32x4_t y3 = vdupq_n_f32( c.knotY[3] );

			const float32x4_t s0 = vdupq_n_f32( 1.0f / std::max( 1e-6f, c.knotX[1] - c.knotX[0] ) );
			const float32x4_t s1 = vdupq_n_f32( 1.0f / std::max( 1e-6f, c.knotX[2] - c.knotX[1] ) );
			const float32x4_t s2 = vdupq_n_f32( 1.0f / std::max( 1e-6f, c.knotX[3] - c.knotX[2] ) );

			const float32x4_t f0 = vminq_f32( one, vmaxq_f32( zero, vmulq_f32( vsubq_f32( xc, x0 ), s0 ) ) );
			const float32x4_t f1 = vminq_f32( one, vmaxq_f32( zero, vmulq_f32( vsubq_f32( xc, x1 ), s1 ) ) );
			const float32x4_t f2 = vminq_f32( one, vmaxq_f32( zero, vmulq_f32( vsubq_f32( xc, x2 ), s2 ) ) );

			const float32x4_t seg0 = vfmaq_f32( y0, f0, vsubq_f32( y1, y0 ) );
			const float32x4_t seg1 = vfmaq_f32( y1, f1, vsubq_f32( y2, y1 ) );
			const float32x4_t seg2 = vfmaq_f32( y2, f2, vsubq_f32( y3, y2 ) );

			out = vbslq_f32( vcleq_f32( xc, x2 ), seg1, seg2 );
			out = vbslq_f32( vcleq_f32( xc, x1 ), seg0, out );
			out = vbslq_f32( vcleq_f32( xc, x0 ), y0, out );
			out = vbslq_f32( vcgeq_f32( xc, x3 ), y3, out );
			break;
		}
	}
	return vminq_f32( one, vmaxq_f32( zero, out ) );
}
#endif

} // namespace detail

// Batch-evaluate one ResponseCurve across 4 inputs in ARM64 NEON (or scalar fallback).
inline void evaluateCurve4( const ResponseCurve& curve, const float inX[4], float outY[4] ) noexcept {
#if defined( __ARM_NEON ) && defined( __aarch64__ )
	vst1q_f32( outY, detail::evalResponseCurveNeon4( curve, vld1q_f32( inX ) ) );
#else
	for ( int i = 0; i < 4; ++i )
		outY[i] = curve.evaluateScalar( inX[i] );
#endif
}

// ============================================================================
// Compact 64-Byte Per-Encounter Opponent Habit Model (Fairness-Bounded!)
// ============================================================================
struct TacticalCounterModifiers {
	float feintRate = 0.0f;				   // [0..cfg.maxFeintRate]
	float delayedSwingMixupProb = 0.0f;	   // [0..cfg.maxDelayedSwingProb]
	float flankLeftWeight = 1.0f;		   // [1 - maxFlankBias .. 1 + maxFlankBias]
	float flankRightWeight = 1.0f;		   // [1 - maxFlankBias .. 1 + maxFlankBias]
	float guardBreakPriority = 0.0f;	   // [0..cfg.maxGuardBreakBonus]
	float healPunishBonus = 0.0f;		   // [0..cfg.maxHealPunishBonus]
	float expectedHealDistM = 6.0f;		   // Learned typical player heal distance (m)
	float antiRangedPressureBonus = 0.0f;  // [0..cfg.maxAntiRangedBonus]
	float highGroundFlushBonus = 0.0f;	   // [0..cfg.maxHighGroundFlushBonus]
	float effectiveAdaptationScale = 0.0f; // [0..cfg.maxGlobalAdaptationCap]
};
static_assert( std::is_trivially_copyable_v<TacticalCounterModifiers> );

// Exact 64-byte per-encounter player habit tracker (2 models fit in 1 M5 Max cache line!).
// Tracks ONLY observed player actions (never reads player controller input!).
struct OpponentHabitModel {
	uint32_t encounterId = 0u;
	uint32_t observationCount = 0u;
	float encounterTimeSec = 0.0f;
	float timeSinceLastObsSec = 0.0f;
	float dodgeLeftEma = 0.5f;		 // 0.5 = neutral, ->1.0 = dodges left, ->0.0 = dodges right
	float dodgeActivityEma = 0.0f;	 // [0..1]
	float parrySpamEma = 0.0f;		 // [0..1]
	float parryEarlyBiasEma = 0.5f;	 // 0.5 = neutral, ->1.0 = early/baitable parry timing
	float healRateEma = 0.0f;		 // [0..1]
	float healDistMEma = 6.0f;		 // Observed distance (m) when player triggers heal
	float rangedSpamEma = 0.0f;		 // [0..1]
	float highGroundCampEma = 0.0f;	 // [0..1]
	float guardHeavyEma = 0.0f;		 // [0..1]
	float meleeAggressionEma = 0.0f; // [0..1]
	float confidence01 = 0.0f;		 // Smoothly ramps with observations, decays when idle
	uint16_t dodgeSamples = 0u;
	uint16_t parrySamples = 0u;

	void resetForNewEncounter( uint32_t newEncounterId = 0u, float carryOverFraction = 0.0f ) noexcept {
		const float carry = std::clamp( carryOverFraction, 0.0f, 0.35f );
		const OpponentHabitModel prev = *this;
		*this = OpponentHabitModel{};
		encounterId = newEncounterId;
		if ( carry > 0.0f && prev.observationCount > 0u ) {
			dodgeLeftEma = 0.5f + ( prev.dodgeLeftEma - 0.5f ) * carry;
			dodgeActivityEma = prev.dodgeActivityEma * carry;
			parrySpamEma = prev.parrySpamEma * carry;
			parryEarlyBiasEma = 0.5f + ( prev.parryEarlyBiasEma - 0.5f ) * carry;
			healRateEma = prev.healRateEma * carry;
			healDistMEma = 6.0f + ( prev.healDistMEma - 6.0f ) * carry;
			rangedSpamEma = prev.rangedSpamEma * carry;
			highGroundCampEma = prev.highGroundCampEma * carry;
			guardHeavyEma = prev.guardHeavyEma * carry;
			meleeAggressionEma = prev.meleeAggressionEma * carry;
			confidence01 = prev.confidence01 * carry;
		}
	}

	void observeAction( ObservedPlayerAction act, float distanceM,
						const UtilityAdaptiveAiConfig& cfg ) noexcept {
		const float a = std::clamp( cfg.habitEmaAlpha, 0.01f, 0.75f );
		const float invA = 1.0f - a;
		++observationCount;
		timeSinceLastObsSec = 0.0f;

		// Softly attenuate all action-frequency EMAs on every observation, then reinforce the observed habit.
		dodgeActivityEma *= invA;
		parrySpamEma *= invA;
		healRateEma *= invA;
		rangedSpamEma *= invA;
		highGroundCampEma *= invA;
		guardHeavyEma *= invA;
		meleeAggressionEma *= invA;

		switch ( act ) {
			case ObservedPlayerAction::DodgeLeft:
				dodgeActivityEma += a;
				dodgeLeftEma = dodgeLeftEma * invA + a * 1.0f;
				if ( dodgeSamples < 65535u )
					++dodgeSamples;
				break;
			case ObservedPlayerAction::DodgeRight:
				dodgeActivityEma += a;
				dodgeLeftEma = dodgeLeftEma * invA + a * 0.0f;
				if ( dodgeSamples < 65535u )
					++dodgeSamples;
				break;
			case ObservedPlayerAction::DodgeBack:
				dodgeActivityEma += a;
				dodgeLeftEma = dodgeLeftEma * invA + a * 0.5f;
				break;
			case ObservedPlayerAction::ParryEarly:
				parrySpamEma += a;
				parryEarlyBiasEma = parryEarlyBiasEma * invA + a * 1.0f;
				if ( parrySamples < 65535u )
					++parrySamples;
				break;
			case ObservedPlayerAction::ParryReactive:
				parrySpamEma += a;
				parryEarlyBiasEma = parryEarlyBiasEma * invA + a * 0.35f;
				if ( parrySamples < 65535u )
					++parrySamples;
				break;
			case ObservedPlayerAction::HealUse:
				healRateEma += a;
				healDistMEma = healDistMEma * invA + a * std::clamp( distanceM, 0.5f, 30.0f );
				break;
			case ObservedPlayerAction::RangedAttack:
				rangedSpamEma += a;
				break;
			case ObservedPlayerAction::HighGroundHold:
				highGroundCampEma += a;
				break;
			case ObservedPlayerAction::GuardHold:
				guardHeavyEma += a;
				break;
			case ObservedPlayerAction::MeleeRush:
				meleeAggressionEma += a;
				break;
		}

		if ( observationCount >= cfg.minObservationsForAdaptation ) {
			const uint32_t span = std::max<uint32_t>( 1u, cfg.fullConfidenceObservations -
															  cfg.minObservationsForAdaptation + 1u );
			const float rawConf =
				float( observationCount - cfg.minObservationsForAdaptation + 1u ) / float( span );
			confidence01 = std::clamp( std::max( confidence01, rawConf ), 0.0f, 1.0f );
		}
		// Preserve any carried-over confidence01 from resetForNewEncounter() prior to reaching
		// minObservationsForAdaptation (fresh encounters start at 0.0f and remain 0.0f until threshold).
	}

	void tickDecay( float dtSec, const UtilityAdaptiveAiConfig& cfg ) noexcept {
		if ( dtSec <= 0.0f )
			return;
		encounterTimeSec += dtSec;
		timeSinceLastObsSec += dtSec;
		if ( cfg.habitDecayRatePerSec <= 0.0f )
			return;
		const float k = std::exp( -cfg.habitDecayRatePerSec * dtSec );
		dodgeLeftEma = 0.5f + ( dodgeLeftEma - 0.5f ) * k;
		dodgeActivityEma *= k;
		parrySpamEma *= k;
		parryEarlyBiasEma = 0.5f + ( parryEarlyBiasEma - 0.5f ) * k;
		healRateEma *= k;
		healDistMEma = 6.0f + ( healDistMEma - 6.0f ) * k;
		rangedSpamEma *= k;
		highGroundCampEma *= k;
		guardHeavyEma *= k;
		meleeAggressionEma *= k;
		confidence01 *= k;
	}

	[[nodiscard]] TacticalCounterModifiers
	computeCounterModifiers( const UtilityAdaptiveAiConfig& cfg ) const noexcept {
		TacticalCounterModifiers out{};
		out.expectedHealDistM = healDistMEma;
		const float adaptScale =
			std::clamp( confidence01 * cfg.maxGlobalAdaptationCap, 0.0f, cfg.maxGlobalAdaptationCap );
		out.effectiveAdaptationScale = adaptScale;
		if ( adaptScale <= 1e-5f )
			return out;

		// Parry-spam / early-parry -> feints & delayed-swing mixups (strictly capped!)
		const float parryThreat = std::clamp( parrySpamEma * 1.4f, 0.0f, 1.0f );
		const float earlyBias = std::clamp( ( parryEarlyBiasEma - 0.5f ) * 2.0f, 0.0f, 1.0f );
		out.feintRate = std::min( cfg.maxFeintRate,
								  adaptScale * cfg.maxFeintRate * ( 0.65f * parryThreat + 0.35f * earlyBias ) );
		out.delayedSwingMixupProb =
			std::min( cfg.maxDelayedSwingProb,
					  adaptScale * cfg.maxDelayedSwingProb * ( 0.45f * parryThreat + 0.55f * earlyBias ) );

		// Directional dodge bias -> modest catch-flank shift (strictly bounded within 1 +- maxFlankBias!)
		const float dirBias = std::clamp( ( dodgeLeftEma - 0.5f ) * 2.0f, -1.0f, 1.0f ); // +1 = always left
		const float dodgeStrength = std::clamp( dodgeActivityEma * 1.5f, 0.0f, 1.0f );
		const float flankDelta = std::clamp( adaptScale * cfg.maxFlankBias * dirBias * dodgeStrength,
											 -cfg.maxFlankBias, cfg.maxFlankBias );
		out.flankLeftWeight = 1.0f + flankDelta;
		out.flankRightWeight = 1.0f - flankDelta;

		// Guard-heavy, heal-punish, ranged-spam, and high-ground counters (all fairness capped!)
		out.guardBreakPriority =
			std::min( cfg.maxGuardBreakBonus,
					  adaptScale * cfg.maxGuardBreakBonus * std::clamp( guardHeavyEma * 1.5f, 0.0f, 1.0f ) );
		out.healPunishBonus =
			std::min( cfg.maxHealPunishBonus,
					  adaptScale * cfg.maxHealPunishBonus * std::clamp( healRateEma * 1.6f, 0.0f, 1.0f ) );
		out.antiRangedPressureBonus =
			std::min( cfg.maxAntiRangedBonus,
					  adaptScale * cfg.maxAntiRangedBonus * std::clamp( rangedSpamEma * 1.5f, 0.0f, 1.0f ) );
		out.highGroundFlushBonus =
			std::min( cfg.maxHighGroundFlushBonus, adaptScale * cfg.maxHighGroundFlushBonus *
													   std::clamp( highGroundCampEma * 1.5f, 0.0f, 1.0f ) );
		return out;
	}
};
static_assert( sizeof( OpponentHabitModel ) == 64u );
static_assert( std::is_trivially_copyable_v<OpponentHabitModel> );

// ============================================================================
// Infinite-Axis Utility Action Definition, Hysteresis State & HTN Goal Bridge
// ============================================================================
struct UtilityConsideration {
	uint16_t axisId = 0u;
	uint16_t pad = 0u;
	ResponseCurve curve{};
};
static_assert( std::is_trivially_copyable_v<UtilityConsideration> );

struct UtilityActionDef {
	uint16_t actionId = 0u;
	uint16_t htnGoalId = 0u;
	float baseWeight = 1.0f;
	float hysteresisOverride = -1.0f;
	float minHoldOverrideSec = -1.0f;
	UtilityCounterTag counterTag = UtilityCounterTag::None;
	uint8_t considerationCount = 0u;
	uint16_t maxConsiderations = static_cast<uint16_t>( kMaxConsiderationsPerAction );
	uint16_t maxAxes = static_cast<uint16_t>( kMaxUtilityAxes );
	std::array<UtilityConsideration, kMaxConsiderationsPerAction> considerations{};
	std::vector<UtilityConsideration> extraConsiderations{};

	void configureLimits( const UtilityAdaptiveAiConfig& cfg ) noexcept {
		maxConsiderations =
			static_cast<uint16_t>( std::clamp<uint32_t>( cfg.maxConsiderationsPerAction, 1u, 64u ) );
		maxAxes = static_cast<uint16_t>( std::clamp<uint32_t>( cfg.maxUtilityAxes, 4u, 1024u ) );
	}

	bool addConsideration( uint16_t axisId, const ResponseCurve& curve ) {
		if ( considerationCount >= maxConsiderations || axisId >= maxAxes )
			return false;
		const UtilityConsideration c{ axisId, 0u, curve };
		if ( considerationCount < kMaxConsiderationsPerAction )
			considerations[considerationCount++] = c;
		else {
			extraConsiderations.push_back( c );
			++considerationCount;
		}
		return true;
	}

	[[nodiscard]] const UtilityConsideration& considerationAt( uint32_t idx ) const noexcept {
		return ( idx < kMaxConsiderationsPerAction ) ? considerations[idx]
													 : extraConsiderations[idx - kMaxConsiderationsPerAction];
	}
};

struct UtilityActionSet {
	std::array<UtilityActionDef, kMaxUtilityActionsPerSet> actions{};
	std::vector<UtilityActionDef> extraActions{};
	uint32_t actionCount = 0u;
	uint32_t maxActions = static_cast<uint32_t>( kMaxUtilityActionsPerSet );

	void configureLimits( const UtilityAdaptiveAiConfig& cfg ) {
		maxActions = std::clamp<uint32_t>( cfg.maxUtilityActionsPerSet, 1u, 512u );
		if ( maxActions > kMaxUtilityActionsPerSet )
			extraActions.reserve( maxActions - kMaxUtilityActionsPerSet );
	}

	bool addAction( const UtilityActionDef& def ) {
		if ( actionCount >= maxActions )
			return false;
		if ( actionCount < kMaxUtilityActionsPerSet )
			actions[actionCount++] = def;
		else {
			extraActions.push_back( def );
			++actionCount;
		}
		return true;
	}

	[[nodiscard]] const UtilityActionDef& actionAt( uint32_t idx ) const noexcept {
		return ( idx < kMaxUtilityActionsPerSet ) ? actions[idx] : extraActions[idx - kMaxUtilityActionsPerSet];
	}
};

struct alignas( 16 ) UtilityAxisContext {
	std::array<float, kMaxUtilityAxes> axes{};

	void set( uint16_t axisId, float normalized01 ) noexcept {
		if ( axisId < kMaxUtilityAxes )
			axes[axisId] = std::clamp( normalized01, 0.0f, 1.0f );
	}
	[[nodiscard]] float get( uint16_t axisId ) const noexcept {
		return ( axisId < kMaxUtilityAxes ) ? axes[axisId] : 0.0f;
	}
};
static_assert( sizeof( UtilityAxisContext ) == 128u );

// Config-sized dynamic axis context for > 32 utility axes (0 steady-state hot-path allocations!).
struct DynamicUtilityAxisContext {
	std::vector<float> axes{};

	explicit DynamicUtilityAxisContext( uint32_t axisCount = static_cast<uint32_t>( kMaxUtilityAxes ) )
		: axes( std::max<uint32_t>( axisCount, 4u ), 0.0f ) {}

	explicit DynamicUtilityAxisContext( const UtilityAdaptiveAiConfig& cfg )
		: axes( std::clamp<uint32_t>( cfg.maxUtilityAxes, 4u, 1024u ), 0.0f ) {}

	void set( uint16_t axisId, float normalized01 ) noexcept {
		if ( axisId < axes.size() )
			axes[axisId] = std::clamp( normalized01, 0.0f, 1.0f );
	}
	[[nodiscard]] float get( uint16_t axisId ) const noexcept {
		return ( axisId < axes.size() ) ? axes[axisId] : 0.0f;
	}
};

// Compact 24-byte per-agent utility selector state (5.3 instances per 128 B cache line!).
struct UtilitySelectorState {
	uint16_t currentActionId = kInvalidUtilityAction;
	uint16_t currentHtnGoalId = 0u;
	float holdElapsedSec = 0.0f;
	float lastScore = 0.0f;
	uint32_t switchCount = 0u;
	uint32_t evalCount = 0u;
	uint32_t pad = 0u;
};
static_assert( sizeof( UtilitySelectorState ) == 24u );
static_assert( std::is_trivially_copyable_v<UtilitySelectorState> );

struct UtilityDecision {
	uint16_t actionId = kInvalidUtilityAction;
	uint16_t htnGoalId = 0u;
	float finalScore = 0.0f;
	float rawScore = 0.0f;
	bool switched = false;
	bool valid = false;
};

struct UtilityHtnRelations {
	uint16_t activeGoal = 30u; // arity 3: (agentId, htnGoalId, scorePermille)
};

// Trivially copyable cross-system EventBus events.
struct UtilityGoalChangedEvent {
	static constexpr size_t kRingCapacity = 256u;
	uint32_t agentId = 0u;
	uint16_t previousGoalId = 0u;
	uint16_t newGoalId = 0u;
	uint16_t actionId = kInvalidUtilityAction;
	uint16_t pad = 0u;
	float score = 0.0f;
};
static_assert( std::is_trivially_copyable_v<UtilityGoalChangedEvent> );

struct OpponentAdaptationEvent {
	static constexpr size_t kRingCapacity = 128u;
	uint32_t encounterId = 0u;
	uint32_t observationCount = 0u;
	float feintRate = 0.0f;
	float flankLeftWeight = 1.0f;
	float guardBreakPriority = 0.0f;
	float adaptationScale = 0.0f;
};
static_assert( std::is_trivially_copyable_v<OpponentAdaptationEvent> );

class UtilityScorer {
	UtilityAdaptiveAiConfig cfg_{};

	[[nodiscard]] static float counterModifierMultiplier( UtilityCounterTag tag,
														  const TacticalCounterModifiers* mods ) noexcept {
		if ( mods == nullptr || tag == UtilityCounterTag::None )
			return 1.0f;
		switch ( tag ) {
			case UtilityCounterTag::None:
				return 1.0f;
			case UtilityCounterTag::Feint:
				return 1.0f + mods->feintRate;
			case UtilityCounterTag::DelayedSwing:
				return 1.0f + mods->delayedSwingMixupProb;
			case UtilityCounterTag::FlankLeft:
				return mods->flankLeftWeight;
			case UtilityCounterTag::FlankRight:
				return mods->flankRightWeight;
			case UtilityCounterTag::GuardBreak:
				return 1.0f + mods->guardBreakPriority;
			case UtilityCounterTag::HealPunish:
				return 1.0f + mods->healPunishBonus;
			case UtilityCounterTag::AntiRanged:
				return 1.0f + mods->antiRangedPressureBonus;
			case UtilityCounterTag::HighGroundFlush:
				return 1.0f + mods->highGroundFlushBonus;
		}
		return 1.0f;
	}

public:
	explicit UtilityScorer( const UtilityAdaptiveAiConfig& cfg = {} ) noexcept : cfg_( cfg ) {}

	[[nodiscard]] const UtilityAdaptiveAiConfig& config() const noexcept { return cfg_; }

	// Geometric-mean compensation factor removing the (1 - 1/k) dimensional penalty
	// while preserving k=1 identity and hard 0-vetoes.
	[[nodiscard]] float applyGeometricCompensation( float rawProduct, uint32_t k ) const noexcept {
		if ( k == 0u )
			return 0.0f;
		const float p = std::clamp( rawProduct, 0.0f, 1.0f );
		if ( k == 1u || p <= 0.0f )
			return p;
		const float compPenalty = 1.0f - ( 1.0f / float( k ) );
		const float exponent = 1.0f - cfg_.compensationStrength * compPenalty;
		return std::clamp( std::pow( p, exponent ), 0.0f, 1.0f );
	}

	// Score a single UtilityActionDef against any axis context (4-wide NEON chunked product over any k!).
	template <class AxisCtxT>
	[[nodiscard]] float
	scoreActionWithContext( const UtilityActionDef& action, const AxisCtxT& ctx,
							const TacticalCounterModifiers* counterMods = nullptr ) const noexcept {
		const uint32_t k = action.considerationCount;
		if ( k == 0u || action.baseWeight <= 0.0f )
			return 0.0f;

#if defined( __ARM_NEON ) && defined( __aarch64__ )
		float32x4_t acc = vdupq_n_f32( 1.0f );
		uint32_t i = 0u;
		while ( i < k ) {
			alignas( 16 ) float chunk[4]{ 1.f, 1.f, 1.f, 1.f };
			const uint32_t end = std::min<uint32_t>( i + 4u, k );
			for ( uint32_t j = i; j < end; ++j ) {
				const auto& c = action.considerationAt( j );
				const float v = c.curve.evaluateScalar( ctx.get( c.axisId ) );
				if ( v <= 0.0f )
					return 0.0f; // Fast hard-veto short circuit
				chunk[j - i] = v;
			}
			acc = vmulq_f32( acc, vld1q_f32( chunk ) );
			i = end;
		}
		const float32x2_t lo = vget_low_f32( acc );
		const float32x2_t hi = vget_high_f32( acc );
		const float32x2_t p2 = vmul_f32( lo, hi );
		const float rawProd = vget_lane_f32( p2, 0 ) * vget_lane_f32( p2, 1 );
#else
		float rawProd = 1.0f;
		for ( uint32_t i = 0u; i < k; ++i ) {
			const auto& c = action.considerationAt( i );
			const float v = c.curve.evaluateScalar( ctx.get( c.axisId ) );
			if ( v <= 0.0f )
				return 0.0f;
			rawProd *= v;
		}
#endif

		const float compensated = applyGeometricCompensation( rawProd, k );
		return compensated * action.baseWeight * counterModifierMultiplier( action.counterTag, counterMods );
	}

	[[nodiscard]] float scoreAction( const UtilityActionDef& action, const UtilityAxisContext& ctx,
									 const TacticalCounterModifiers* counterMods = nullptr ) const noexcept {
		return scoreActionWithContext( action, ctx, counterMods );
	}

	[[nodiscard]] float scoreAction( const UtilityActionDef& action, const DynamicUtilityAxisContext& ctx,
									 const TacticalCounterModifiers* counterMods = nullptr ) const noexcept {
		return scoreActionWithContext( action, ctx, counterMods );
	}

	// Batch-score ONE action across 4 distinct agent contexts simultaneously in 4-wide ARM64 NEON!
	void scoreActionBatch4( const UtilityActionDef& action, const UtilityAxisContext* const ctx4[4],
							float outScores[4],
							const TacticalCounterModifiers* counterMods = nullptr ) const noexcept {
		const uint32_t k = action.considerationCount;
		if ( k == 0u || action.baseWeight <= 0.0f ) {
			outScores[0] = outScores[1] = outScores[2] = outScores[3] = 0.0f;
			return;
		}
		const float weightMul = action.baseWeight * counterModifierMultiplier( action.counterTag, counterMods );

#if defined( __ARM_NEON ) && defined( __aarch64__ )
		float32x4_t prod = vdupq_n_f32( 1.0f );
		for ( uint32_t i = 0u; i < k; ++i ) {
			const auto& cons = action.considerationAt( i );
			alignas( 16 ) float xs[4] = {
				ctx4[0]->get( cons.axisId ),
				ctx4[1]->get( cons.axisId ),
				ctx4[2]->get( cons.axisId ),
				ctx4[3]->get( cons.axisId ),
			};
			const float32x4_t ys = detail::evalResponseCurveNeon4( cons.curve, vld1q_f32( xs ) );
			prod = vmulq_f32( prod, ys );
		}
		alignas( 16 ) float rawArr[4]{};
		vst1q_f32( rawArr, prod );
		for ( int lane = 0; lane < 4; ++lane )
			outScores[lane] = applyGeometricCompensation( rawArr[lane], k ) * weightMul;
#else
		for ( int lane = 0; lane < 4; ++lane )
			outScores[lane] = scoreAction( action, *ctx4[lane], counterMods );
		(void)weightMul;
#endif
	}

	// Select highest-utility action with hysteresis + decaying momentum bonus preventing thrash.
	template <class AxisCtxT>
	[[nodiscard]] UtilityDecision selectActionWithContext(
		const UtilityActionSet& set, const AxisCtxT& ctx, UtilitySelectorState& state, float dtSec,
		const TacticalCounterModifiers* counterMods = nullptr, engine::events::EventBus* bus = nullptr,
		uint32_t agentId = 0u, engine::events::SimTimeNs simTimeNs = 0u,
		engine::events::DomainId sourceDomain = engine::events::kGlobalDomain ) const noexcept {
		UtilityDecision dec{};
		if ( set.actionCount == 0u )
			return dec;

		if ( dtSec > 0.0f && state.currentActionId != kInvalidUtilityAction )
			state.holdElapsedSec += dtSec;

		float bestScore = -1.0f;
		float bestRaw = 0.0f;
		uint16_t bestAction = kInvalidUtilityAction;
		uint16_t bestGoal = 0u;

		float curEffective = -1.0f;
		float curRaw = 0.0f;
		uint16_t curGoal = state.currentHtnGoalId;
		float curMinHold = cfg_.defaultMinActionHoldSec;
		bool curValid = false;

		for ( uint32_t i = 0u; i < set.actionCount; ++i ) {
			const auto& a = set.actionAt( i );
			const float raw = scoreActionWithContext( a, ctx, counterMods );
			float eff = raw;
			const bool isCurrent = ( a.actionId == state.currentActionId );
			if ( isCurrent && raw > 0.0f ) {
				const float hyst =
					( a.hysteresisOverride >= 0.0f ) ? a.hysteresisOverride : cfg_.defaultHysteresisBonus;
				const float mom =
					cfg_.defaultMomentumBonus *
					std::exp( -state.holdElapsedSec / std::max( 0.05f, cfg_.defaultMomentumDecaySec ) );
				eff += hyst + mom;
				curEffective = eff;
				curRaw = raw;
				curGoal = a.htnGoalId;
				curMinHold =
					( a.minHoldOverrideSec >= 0.0f ) ? a.minHoldOverrideSec : cfg_.defaultMinActionHoldSec;
				curValid = true;
			}
			if ( eff > bestScore ) {
				bestScore = eff;
				bestRaw = raw;
				bestAction = a.actionId;
				bestGoal = a.htnGoalId;
			}
		}

		// Apply minimum hold lock & switch margin against twitchy indecisiveness unless current action is
		// vetoed.
		if ( curValid && bestAction != state.currentActionId ) {
			const bool underMinHold = state.holdElapsedSec < curMinHold;
			const bool withinMargin = ( bestScore - curEffective ) < cfg_.switchThresholdMargin;
			if ( underMinHold || withinMargin ) {
				bestAction = state.currentActionId;
				bestGoal = curGoal;
				bestScore = curEffective;
				bestRaw = curRaw;
			}
		}

		const bool hasValidWinner = ( bestAction != kInvalidUtilityAction ) && ( bestScore > 0.0f );
		if ( !hasValidWinner ) {
			++state.evalCount;
			dec.actionId = kInvalidUtilityAction;
			dec.htnGoalId = 0u;
			dec.finalScore = 0.0f;
			dec.rawScore = 0.0f;
			dec.switched = false;
			dec.valid = false;
			return dec;
		}

		const uint16_t prevAction = state.currentActionId;
		const uint16_t prevGoal = state.currentHtnGoalId;
		const bool switched = ( bestAction != prevAction );

		if ( switched ) {
			state.currentActionId = bestAction;
			state.currentHtnGoalId = bestGoal;
			state.holdElapsedSec = 0.0f;
			if ( prevAction != kInvalidUtilityAction )
				++state.switchCount;
			if ( bus != nullptr ) {
				(void)bus->tryPublish<UtilityGoalChangedEvent>(
					simTimeNs, sourceDomain,
					UtilityGoalChangedEvent{ agentId, prevGoal, bestGoal, bestAction, 0u, bestScore } );
			}
		}
		state.lastScore = bestScore;
		++state.evalCount;

		dec.actionId = bestAction;
		dec.htnGoalId = bestGoal;
		dec.finalScore = bestScore;
		dec.rawScore = bestRaw;
		dec.switched = switched;
		dec.valid = true;
		return dec;
	}

	[[nodiscard]] UtilityDecision
	selectAction( const UtilityActionSet& set, const UtilityAxisContext& ctx, UtilitySelectorState& state,
				  float dtSec, const TacticalCounterModifiers* counterMods = nullptr,
				  engine::events::EventBus* bus = nullptr, uint32_t agentId = 0u,
				  engine::events::SimTimeNs simTimeNs = 0u,
				  engine::events::DomainId sourceDomain = engine::events::kGlobalDomain ) const noexcept {
		return selectActionWithContext( set, ctx, state, dtSec, counterMods, bus, agentId, simTimeNs,
										sourceDomain );
	}

	[[nodiscard]] UtilityDecision
	selectAction( const UtilityActionSet& set, const DynamicUtilityAxisContext& ctx,
				  UtilitySelectorState& state, float dtSec,
				  const TacticalCounterModifiers* counterMods = nullptr,
				  engine::events::EventBus* bus = nullptr, uint32_t agentId = 0u,
				  engine::events::SimTimeNs simTimeNs = 0u,
				  engine::events::DomainId sourceDomain = engine::events::kGlobalDomain ) const noexcept {
		return selectActionWithContext( set, ctx, state, dtSec, counterMods, bus, agentId, simTimeNs,
										sourceDomain );
	}

	// Direct zero-allocation HTN WorldState goal binding!
	static void syncGoalToHtnWorldState( htn::WorldState& ws, uint32_t agentId, const UtilityDecision& dec,
										 const UtilityHtnRelations& rels = {} ) noexcept {
		(void)ws.retractMatching( rels.activeGoal, 3u, agentId, htn::kAny, htn::kAny );
		if ( dec.valid ) {
			const uint32_t permille =
				static_cast<uint32_t>( std::clamp( std::lround( dec.finalScore * 1000.0f ), 0L, 65535L ) );
			(void)ws.assertFact( rels.activeGoal, 3u, agentId, uint32_t( dec.htnGoalId ), permille );
		}
	}

	static void registerEvents( engine::events::EventBus& bus ) {
		bus.registerEvent<UtilityGoalChangedEvent>();
		bus.registerEvent<OpponentAdaptationEvent>();
	}
};

// ============================================================================
// Strict Opt-In Decima Entity Component Traits & Pure Effect Helpers
// ============================================================================
struct UtilityBrainTrait {};
struct OpponentAdaptiveTrait {};

struct UtilityEvalServices {
	const UtilityScorer* scorer = nullptr;
	const UtilityActionSet* actionSet = nullptr;
	const TacticalCounterModifiers* counterMods = nullptr;
};

struct SelectUtilityGoalMsg {
	using Reply = UtilityDecision;
	using Error = engine::fx::Never;
	using Services = UtilityEvalServices;
	UtilityAxisContext context{};
	float dtSec = 0.0f;
	Reply initial() const noexcept { return {}; }
};

struct UtilityBrainComponent {
	using Traits = engine::ecs::TraitsList<UtilityBrainTrait>;
	using Handles = engine::ecs::Messages<SelectUtilityGoalMsg>;

	UtilitySelectorState state{};
	uint32_t actionSetId = 0u;
	uint8_t enabled = 1u;
	uint8_t pad[3]{};

	auto receive( const SelectUtilityGoalMsg& msg, const UtilityDecision& prior ) const noexcept {
		return engine::fx::defer<UtilityDecision, engine::fx::Never, UtilityEvalServices>(
			[this, ctx = msg.context, dt = msg.dtSec, prev = prior]( const UtilityEvalServices& svc ) noexcept {
				if ( !enabled || svc.scorer == nullptr || svc.actionSet == nullptr )
					return engine::fx::Result<UtilityDecision, engine::fx::Never>::success( prev );
				UtilitySelectorState copy = state;
				const UtilityDecision dec =
					svc.scorer->selectAction( *svc.actionSet, ctx, copy, dt, svc.counterMods );
				return engine::fx::Result<UtilityDecision, engine::fx::Never>::success( dec );
			} );
	}
};
static_assert( sizeof( UtilityBrainComponent ) == 32u );
static_assert( std::is_trivially_copyable_v<UtilityBrainComponent> );

struct OpponentModelComponent {
	using Traits = engine::ecs::TraitsList<OpponentAdaptiveTrait>;
	OpponentHabitModel model{};
};
static_assert( sizeof( OpponentModelComponent ) == 64u );
static_assert( std::is_trivially_copyable_v<OpponentModelComponent> );

inline void registerUtilityAdaptiveComponents( engine::ecs::Registry& reg ) {
	reg.registerComponent<UtilityBrainComponent>( 10 );
	reg.registerComponent<OpponentModelComponent>( 15 );
}

[[nodiscard]] inline auto evaluateOpponentCountersEffect( const OpponentHabitModel& model,
														  const UtilityAdaptiveAiConfig& cfg ) {
	return engine::fx::defer<TacticalCounterModifiers, engine::fx::Never, engine::fx::Unit>(
		[model, cfg]( const engine::fx::Unit& ) noexcept {
			return engine::fx::Result<TacticalCounterModifiers, engine::fx::Never>::success(
				model.computeCounterModifiers( cfg ) );
		} );
}

} // namespace engine::ai
