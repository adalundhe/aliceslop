#pragma once

#include "Engine/Core/Config.hpp"
#include "Engine/Rigging/Creatures/NonHumanoidRiggingAndAnim.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <simd/simd.h>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

namespace engine::rigging::creatures {

// Strict mirrored configuration schema for
// OrraMetal/Engine/Config/Rigging/Creatures/non_humanoid_rigging_and_anim_config.json.
struct NonHumanoidRiggingAndAnimConfig {
	bool enableQuadrupedSolver = true;
	bool enableArthropodSolver = true;
	bool enableSerpentineSolver = true;
	bool enableAvianWingSolver = true;
	bool enableTentacleAndCentaurSolver = true;
	bool enableStylizedModifiers = true;
	bool enableVatCrowdSampler = true;
	bool enableSecondaryDynamics = true;
	bool strictZeroAllocSteadyState = true;

	float quadWalkToTrotFroude = 0.45f;
	float quadTrotToCanterFroude = 1.25f;
	float quadCanterToGallopFroude = 2.05f;
	float quadTransitionBlendWidth = 0.25f;
	float quadWalkDutyFactor = 0.65f;
	float quadTrotDutyFactor = 0.48f;
	float quadCanterDutyFactor = 0.36f;
	float quadGallopDutyFactor = 0.26f;
	float quadMaxSpinalFlexRad = 0.28f;
	float quadMaxPelvicPitchRad = 0.42f;
	float quadMaxPelvicRollRad = 0.35f;
	float quadDigitigradeIkToleranceM = 1.0e-5f;
	uint32_t quadDigitigradeIkMaxIterations = 12u;

	float arthropodTripodDutyFactor = 0.58f;
	float arthropodMetachronalDutyFactor = 0.72f;
	float arthropodStepClearanceM = 0.08f;
	float arthropodStabilityMarginM = 0.02f;
	float arthropodSurfaceAlignRateHz = 12.0f;

	float serpentWaveAmplitudeRadPerM = 2.6f;
	float serpentWaveCyclesAlongBody = 1.35f;
	float serpentWaveFrequencyHz = 1.6f;
	float serpentAnisotropicFrictionRatio = 6.0f;
	float serpentTangentFrictionCoeff = 0.12f;
	float serpentForwardPropulsionGain = 1.0f;

	float avianDownstrokeFraction = 0.56f;
	float avianDownstrokeAmplitudeRad = 0.95f;
	float avianUpstrokeWristFoldRad = 1.15f;
	float avianFigure8ForeAftRatio = 0.35f;
	float avianDownstrokeFeatherSplayRad = 0.52f;
	float avianUpstrokeFeatherSplayRad = 0.10f;

	uint32_t tentacleFabrikIterations = 10u;
	float tentacleFabrikToleranceM = 1.0e-4f;
	float tentacleVerletDamping = 0.88f;
	float tentacleGraspCurlRateRadPerSeg = 0.48f;
	float centaurTorsoCounterPitchGain = 0.65f;
	float centaurTorsoCounterRollGain = 0.75f;

	float squashStretchMaxFactor = 2.5f;
	float squashStretchMinFactor = 0.4f;
	float smearVelocityThresholdMps = 4.0f;
	float smearElongationPerMps = 0.045f;
	float smearMaxElongationM = 0.85f;
	float steppedBaseFrameRateHz = 24.0f;
	uint32_t steppedDefaultHoldFrames = 2u;
	float steppedAnticipationBias = 0.25f;

	uint32_t vatMaxClips = 256u;
	uint32_t vatMaxInstances = 65536u;
	float vatDefaultFrameRateHz = 30.0f;

	float secondaryDefaultStiffness = 140.0f;
	float secondaryDefaultDamping = 14.0f;
	float secondaryGravityMps2 = kCreatureStandardGravityMps2;
	float secondaryWindDragCoeff = 0.85f;
	float secondaryMaxVelocityMps = 25.0f;
	float secondaryMaxStepSec = 0.0166667f;
	uint32_t secondaryConstraintIterations = 6u;
	float secondaryMaxStretchRatio = 1.05f;

	[[nodiscard]] bool operator==( const NonHumanoidRiggingAndAnimConfig& ) const noexcept = default;

	[[nodiscard]] static engine::core::ConfigResult<NonHumanoidRiggingAndAnimConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		NonHumanoidRiggingAndAnimConfig c{};
		c.enableQuadrupedSolver = r.requireBool( "enable_quadruped_solver" );
		c.enableArthropodSolver = r.requireBool( "enable_arthropod_solver" );
		c.enableSerpentineSolver = r.requireBool( "enable_serpentine_solver" );
		c.enableAvianWingSolver = r.requireBool( "enable_avian_wing_solver" );
		c.enableTentacleAndCentaurSolver = r.requireBool( "enable_tentacle_and_centaur_solver" );
		c.enableStylizedModifiers = r.requireBool( "enable_stylized_modifiers" );
		c.enableVatCrowdSampler = r.requireBool( "enable_vat_crowd_sampler" );
		c.enableSecondaryDynamics = r.requireBool( "enable_secondary_dynamics" );
		c.strictZeroAllocSteadyState = r.requireBool( "strict_zero_alloc_steady_state" );

		c.quadWalkToTrotFroude = r.requireFloat( "quad_walk_to_trot_froude", 0.05f, 10.0f );
		c.quadTrotToCanterFroude = r.requireFloat( "quad_trot_to_canter_froude", 0.1f, 20.0f );
		c.quadCanterToGallopFroude = r.requireFloat( "quad_canter_to_gallop_froude", 0.2f, 30.0f );
		c.quadTransitionBlendWidth = r.requireFloat( "quad_transition_blend_width", 0.01f, 5.0f );
		c.quadWalkDutyFactor = r.requireFloat( "quad_walk_duty_factor", 0.1f, 0.95f );
		c.quadTrotDutyFactor = r.requireFloat( "quad_trot_duty_factor", 0.1f, 0.95f );
		c.quadCanterDutyFactor = r.requireFloat( "quad_canter_duty_factor", 0.1f, 0.95f );
		c.quadGallopDutyFactor = r.requireFloat( "quad_gallop_duty_factor", 0.05f, 0.9f );
		c.quadMaxSpinalFlexRad = r.requireFloat( "quad_max_spinal_flex_rad", 0.0f, 1.4f );
		c.quadMaxPelvicPitchRad = r.requireFloat( "quad_max_pelvic_pitch_rad", 0.0f, 1.4f );
		c.quadMaxPelvicRollRad = r.requireFloat( "quad_max_pelvic_roll_rad", 0.0f, 1.4f );
		c.quadDigitigradeIkToleranceM = r.requireFloat( "quad_digitigrade_ik_tolerance_m", 1.0e-7f, 0.1f );
		c.quadDigitigradeIkMaxIterations = r.requireUint( "quad_digitigrade_ik_max_iterations", 1u, 128u );

		c.arthropodTripodDutyFactor = r.requireFloat( "arthropod_tripod_duty_factor", 0.501f, 0.95f );
		c.arthropodMetachronalDutyFactor = r.requireFloat( "arthropod_metachronal_duty_factor", 0.55f, 0.98f );
		c.arthropodStepClearanceM = r.requireFloat( "arthropod_step_clearance_m", 0.001f, 2.0f );
		c.arthropodStabilityMarginM = r.requireFloat( "arthropod_stability_margin_m", 0.0f, 1.0f );
		c.arthropodSurfaceAlignRateHz = r.requireFloat( "arthropod_surface_align_rate_hz", 0.1f, 200.0f );

		c.serpentWaveAmplitudeRadPerM = r.requireFloat( "serpent_wave_amplitude_rad_per_m", 0.05f, 20.0f );
		c.serpentWaveCyclesAlongBody = r.requireFloat( "serpent_wave_cycles_along_body", 0.25f, 8.0f );
		c.serpentWaveFrequencyHz = r.requireFloat( "serpent_wave_frequency_hz", 0.05f, 20.0f );
		c.serpentAnisotropicFrictionRatio =
			r.requireFloat( "serpent_anisotropic_friction_ratio", 1.0f, 100.0f );
		c.serpentTangentFrictionCoeff = r.requireFloat( "serpent_tangent_friction_coeff", 0.001f, 5.0f );
		c.serpentForwardPropulsionGain = r.requireFloat( "serpent_forward_propulsion_gain", 0.0f, 10.0f );

		c.avianDownstrokeFraction = r.requireFloat( "avian_downstroke_fraction", 0.2f, 0.85f );
		c.avianDownstrokeAmplitudeRad = r.requireFloat( "avian_downstroke_amplitude_rad", 0.05f, 1.5f );
		c.avianUpstrokeWristFoldRad = r.requireFloat( "avian_upstroke_wrist_fold_rad", 0.05f, 2.5f );
		c.avianFigure8ForeAftRatio = r.requireFloat( "avian_figure8_fore_aft_ratio", 0.0f, 1.5f );
		c.avianDownstrokeFeatherSplayRad = r.requireFloat( "avian_downstroke_feather_splay_rad", 0.0f, 1.5f );
		c.avianUpstrokeFeatherSplayRad = r.requireFloat( "avian_upstroke_feather_splay_rad", 0.0f, 1.5f );

		c.tentacleFabrikIterations = r.requireUint( "tentacle_fabrik_iterations", 1u, 128u );
		c.tentacleFabrikToleranceM = r.requireFloat( "tentacle_fabrik_tolerance_m", 1.0e-6f, 0.1f );
		c.tentacleVerletDamping = r.requireFloat( "tentacle_verlet_damping", 0.0f, 0.999f );
		c.tentacleGraspCurlRateRadPerSeg = r.requireFloat( "tentacle_grasp_curl_rate_rad_per_seg", 0.0f, 1.5f );
		c.centaurTorsoCounterPitchGain = r.requireFloat( "centaur_torso_counter_pitch_gain", 0.0f, 1.5f );
		c.centaurTorsoCounterRollGain = r.requireFloat( "centaur_torso_counter_roll_gain", 0.0f, 1.5f );

		c.squashStretchMaxFactor = r.requireFloat( "squash_stretch_max_factor", 1.0f, 10.0f );
		c.squashStretchMinFactor = r.requireFloat( "squash_stretch_min_factor", 0.1f, 1.0f );
		c.smearVelocityThresholdMps = r.requireFloat( "smear_velocity_threshold_mps", 0.0f, 200.0f );
		c.smearElongationPerMps = r.requireFloat( "smear_elongation_per_mps", 0.0f, 5.0f );
		c.smearMaxElongationM = r.requireFloat( "smear_max_elongation_m", 0.0f, 20.0f );
		c.steppedBaseFrameRateHz = r.requireFloat( "stepped_base_frame_rate_hz", 1.0f, 240.0f );
		c.steppedDefaultHoldFrames = r.requireUint( "stepped_default_hold_frames", 1u, 24u );
		c.steppedAnticipationBias = r.requireFloat( "stepped_anticipation_bias", 0.0f, 0.95f );

		c.vatMaxClips = r.requireUint( "vat_max_clips", 1u, 65536u );
		c.vatMaxInstances = r.requireUint( "vat_max_instances", 1u, 4194304u );
		c.vatDefaultFrameRateHz = r.requireFloat( "vat_default_frame_rate_hz", 1.0f, 240.0f );

		c.secondaryDefaultStiffness = r.requireFloat( "secondary_default_stiffness", 0.0f, 50000.0f );
		c.secondaryDefaultDamping = r.requireFloat( "secondary_default_damping", 0.0f, 5000.0f );
		c.secondaryGravityMps2 = r.requireFloat( "secondary_gravity_mps2", 0.0f, 100.0f );
		c.secondaryWindDragCoeff = r.requireFloat( "secondary_wind_drag_coeff", 0.0f, 100.0f );
		c.secondaryMaxVelocityMps = r.requireFloat( "secondary_max_velocity_mps", 0.1f, 500.0f );
		c.secondaryMaxStepSec = r.requireFloat( "secondary_max_step_sec", 0.0005f, 0.1f );
		c.secondaryConstraintIterations = r.requireUint( "secondary_constraint_iterations", 1u, 64u );
		c.secondaryMaxStretchRatio = r.requireFloat( "secondary_max_stretch_ratio", 1.0f, 3.0f );

		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<NonHumanoidRiggingAndAnimConfig>( std::move( st ).error() );
		}
		if ( !( c.quadWalkToTrotFroude < c.quadTrotToCanterFroude &&
				c.quadTrotToCanterFroude < c.quadCanterToGallopFroude ) ) {
			return engine::core::configErr<NonHumanoidRiggingAndAnimConfig>( engine::core::ConfigError{
				engine::core::ConfigErrorCode::RangeViolation,
				std::string( filePath ),
				"quad_walk_to_trot_froude",
				0u,
				0u,
				"quadruped gait Froude thresholds must be strictly increasing",
			} );
		}
		if ( c.squashStretchMinFactor > c.squashStretchMaxFactor ) {
			return engine::core::configErr<NonHumanoidRiggingAndAnimConfig>( engine::core::ConfigError{
				engine::core::ConfigErrorCode::RangeViolation,
				std::string( filePath ),
				"squash_stretch_min_factor",
				0u,
				0u,
				"squash_stretch_min_factor must be <= squash_stretch_max_factor",
			} );
		}
		return engine::core::configOk<NonHumanoidRiggingAndAnimConfig>( c );
	}

	[[nodiscard]] static engine::core::ConfigResult<const NonHumanoidRiggingAndAnimConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<NonHumanoidRiggingAndAnimConfig>(
			"Rigging/Creatures/NonHumanoidRiggingAndAnim" );
	}
};

struct alignas( 16 ) Quat4 {
	float x = 0.0f;
	float y = 0.0f;
	float z = 0.0f;
	float w = 1.0f;

	[[nodiscard]] static constexpr Quat4 identity() noexcept { return Quat4{ 0.0f, 0.0f, 0.0f, 1.0f }; }
};
static_assert( sizeof( Quat4 ) == 16u && alignof( Quat4 ) == 16u );

struct Mat3Rows {
	simd_float3 row0{ 1.0f, 0.0f, 0.0f };
	simd_float3 row1{ 0.0f, 1.0f, 0.0f };
	simd_float3 row2{ 0.0f, 0.0f, 1.0f };
};

namespace detail {

[[nodiscard]] inline float finiteOr( float v, float fallback ) noexcept {
	return std::isfinite( v ) ? v : fallback;
}

[[nodiscard]] inline simd_float3 finiteVec3( simd_float3 v,
											 simd_float3 fallback = { 0.0f, 0.0f, 0.0f } ) noexcept {
	return {
		std::isfinite( v.x ) ? v.x : fallback.x,
		std::isfinite( v.y ) ? v.y : fallback.y,
		std::isfinite( v.z ) ? v.z : fallback.z,
	};
}

[[nodiscard]] inline bool isFiniteVec3( simd_float3 v ) noexcept {
	return std::isfinite( v.x ) && std::isfinite( v.y ) && std::isfinite( v.z );
}

[[nodiscard]] inline float clamp01( float v ) noexcept {
	return std::clamp( finiteOr( v, 0.0f ), 0.0f, 1.0f );
}

[[nodiscard]] inline float smoothstep01( float x ) noexcept {
	const float t = clamp01( x );
	return t * t * ( 3.0f - 2.0f * t );
}

[[nodiscard]] inline float wrap01( float x ) noexcept {
	const float fx = finiteOr( x, 0.0f );
	float w = std::fmod( fx, 1.0f );
	if ( w < 0.0f ) {
		w += 1.0f;
	}
	if ( w >= 1.0f ) {
		w = 0.0f;
	}
	return w;
}

[[nodiscard]] inline float lerpCircular01( float a, float b, float t ) noexcept {
	const float fa = wrap01( a );
	const float fb = wrap01( b );
	float diff = wrap01( fb - fa );
	if ( diff > 0.5f ) {
		diff -= 1.0f;
	}
	return wrap01( fa + diff * clamp01( t ) );
}

[[nodiscard]] inline simd_float3 safeNormalize( simd_float3 v, simd_float3 fallback ) noexcept {
	const simd_float3 fv = finiteVec3( v );
	const float lenSq = simd_length_squared( fv );
	if ( !( lenSq > 1.0e-12f && std::isfinite( lenSq ) ) ) {
		return fallback;
	}
	return fv * ( 1.0f / std::sqrt( lenSq ) );
}

[[nodiscard]] inline simd_float3 anyOrthogonalUnit( simd_float3 unitAxis ) noexcept {
	const simd_float3 ref =
		( std::fabs( unitAxis.z ) < 0.9f ) ? simd_float3{ 0.0f, 0.0f, 1.0f } : simd_float3{ 1.0f, 0.0f, 0.0f };
	return safeNormalize( simd_cross( ref, unitAxis ), simd_float3{ 1.0f, 0.0f, 0.0f } );
}

// Right-handed basis: cross(forward, left) == up.
inline void buildOrthonormalBasisFromUp( simd_float3 upHint, simd_float3 forwardHint, simd_float3& outForward,
										 simd_float3& outLeft, simd_float3& outUp ) noexcept {
	outUp = safeNormalize( upHint, simd_float3{ 0.0f, 0.0f, 1.0f } );
	const simd_float3 fClean = finiteVec3( forwardHint, simd_float3{ 1.0f, 0.0f, 0.0f } );
	const simd_float3 fProj = fClean - outUp * simd_dot( fClean, outUp );
	if ( simd_length_squared( fProj ) > 1.0e-10f ) {
		outForward = safeNormalize( fProj, anyOrthogonalUnit( outUp ) );
	} else {
		outForward = anyOrthogonalUnit( outUp );
	}
	outLeft = safeNormalize( simd_cross( outUp, outForward ), simd_float3{ 0.0f, 1.0f, 0.0f } );
	outForward = safeNormalize( simd_cross( outLeft, outUp ), simd_float3{ 1.0f, 0.0f, 0.0f } );
}

[[nodiscard]] inline Quat4 quatNormalize( Quat4 q ) noexcept {
	const float x = finiteOr( q.x, 0.0f );
	const float y = finiteOr( q.y, 0.0f );
	const float z = finiteOr( q.z, 0.0f );
	const float w = finiteOr( q.w, 1.0f );
	const float n2 = x * x + y * y + z * z + w * w;
	if ( !( n2 > 1.0e-12f && std::isfinite( n2 ) ) ) {
		return Quat4::identity();
	}
	const float inv = 1.0f / std::sqrt( n2 );
	return Quat4{ x * inv, y * inv, z * inv, w * inv };
}

[[nodiscard]] inline Quat4 quatFromAxisAngle( simd_float3 axis, float angleRad ) noexcept {
	const simd_float3 u = safeNormalize( axis, simd_float3{ 0.0f, 0.0f, 1.0f } );
	const float half = 0.5f * finiteOr( angleRad, 0.0f );
	const float s = std::sin( half );
	const float c = std::cos( half );
	return quatNormalize( Quat4{ u.x * s, u.y * s, u.z * s, c } );
}

[[nodiscard]] inline Quat4 quatMul( Quat4 a, Quat4 b ) noexcept {
	return Quat4{
		a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y,
		a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x,
		a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w,
		a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z,
	};
}

[[nodiscard]] inline simd_float3 quatRotate( Quat4 q, simd_float3 v ) noexcept {
	const Quat4 uq = quatNormalize( q );
	const simd_float3 fv = finiteVec3( v );
	const simd_float3 u{ uq.x, uq.y, uq.z };
	const simd_float3 t = 2.0f * simd_cross( u, fv );
	return fv + uq.w * t + simd_cross( u, t );
}

[[nodiscard]] inline Quat4 quatFromTwoUnitVectors( simd_float3 fromUnit, simd_float3 toUnit,
												   simd_float3 antipodalFallbackAxis ) noexcept {
	const simd_float3 a = safeNormalize( fromUnit, simd_float3{ 0.0f, 0.0f, 1.0f } );
	const simd_float3 b = safeNormalize( toUnit, a );
	const float d = std::clamp( simd_dot( a, b ), -1.0f, 1.0f );
	if ( d > 1.0f - 1.0e-6f ) {
		return Quat4::identity();
	}
	if ( d < -1.0f + 1.0e-6f ) {
		const simd_float3 proj = antipodalFallbackAxis - a * simd_dot( antipodalFallbackAxis, a );
		const simd_float3 axis = ( simd_length_squared( proj ) > 1.0e-8f )
									 ? safeNormalize( proj, anyOrthogonalUnit( a ) )
									 : anyOrthogonalUnit( a );
		return quatFromAxisAngle( axis, kCreaturePi );
	}
	const simd_float3 c = simd_cross( a, b );
	return quatNormalize( Quat4{ c.x, c.y, c.z, 1.0f + d } );
}

[[nodiscard]] inline Quat4 quatSlerp( Quat4 a, Quat4 b, float t ) noexcept {
	const Quat4 qa = quatNormalize( a );
	Quat4 qb = quatNormalize( b );
	float dot = qa.x * qb.x + qa.y * qb.y + qa.z * qb.z + qa.w * qb.w;
	if ( dot < 0.0f ) {
		dot = -dot;
		qb = Quat4{ -qb.x, -qb.y, -qb.z, -qb.w };
	}
	const float ft = clamp01( t );
	if ( dot > 0.9995f ) {
		return quatNormalize( Quat4{
			qa.x + ( qb.x - qa.x ) * ft,
			qa.y + ( qb.y - qa.y ) * ft,
			qa.z + ( qb.z - qa.z ) * ft,
			qa.w + ( qb.w - qa.w ) * ft,
		} );
	}
	const float theta = std::acos( std::clamp( dot, -1.0f, 1.0f ) );
	const float sinTheta = std::sin( theta );
	if ( !( sinTheta > 1.0e-6f ) ) {
		return qa;
	}
	const float w0 = std::sin( ( 1.0f - ft ) * theta ) / sinTheta;
	const float w1 = std::sin( ft * theta ) / sinTheta;
	return quatNormalize( Quat4{
		qa.x * w0 + qb.x * w1,
		qa.y * w0 + qb.y * w1,
		qa.z * w0 + qb.z * w1,
		qa.w * w0 + qb.w * w1,
	} );
}

[[nodiscard]] inline simd_float3 rotateVectorAroundAxis( simd_float3 v, simd_float3 unitAxis,
														 float angleRad ) noexcept {
	const float a = finiteOr( angleRad, 0.0f );
	const float c = std::cos( a );
	const float s = std::sin( a );
	const simd_float3 fv = finiteVec3( v );
	const simd_float3 k = safeNormalize( unitAxis, simd_float3{ 0.0f, 0.0f, 1.0f } );
	return fv * c + simd_cross( k, fv ) * s + k * ( simd_dot( k, fv ) * ( 1.0f - c ) );
}

[[nodiscard]] inline simd_float3 closestPointOnSegment( simd_float3 p, simd_float3 a, simd_float3 b ) noexcept {
	const simd_float3 ab = b - a;
	const float abLenSq = simd_length_squared( ab );
	if ( !( abLenSq > 1.0e-12f ) ) {
		return a;
	}
	const float t = clamp01( simd_dot( p - a, ab ) / abLenSq );
	return a + ab * t;
}

[[nodiscard]] inline float det3x3( const Mat3Rows& m ) noexcept {
	return m.row0.x * ( m.row1.y * m.row2.z - m.row1.z * m.row2.y ) -
		   m.row0.y * ( m.row1.x * m.row2.z - m.row1.z * m.row2.x ) +
		   m.row0.z * ( m.row1.x * m.row2.y - m.row1.y * m.row2.x );
}

[[nodiscard]] inline simd_float3 mulMat3( const Mat3Rows& m, simd_float3 v ) noexcept {
	return {
		simd_dot( m.row0, v ),
		simd_dot( m.row1, v ),
		simd_dot( m.row2, v ),
	};
}

[[nodiscard]] inline float cross2d( simd_float2 a, simd_float2 b ) noexcept {
	return a.x * b.y - a.y * b.x;
}

// Andrew's monotone chain on fixed stack buffers (zero heap allocations).
[[nodiscard]] inline uint32_t
buildConvexHull2d( const std::array<simd_float2, kMaxArthropodLegs>& pts, uint32_t count,
				   std::array<simd_float2, kMaxArthropodLegs>& outHull ) noexcept {
	if ( count == 0u ) {
		return 0u;
	}
	const uint32_t n = std::min( count, kMaxArthropodLegs );
	std::array<simd_float2, kMaxArthropodLegs> sorted{};
	for ( uint32_t i = 0u; i < n; ++i ) {
		sorted[i] = pts[i];
	}
	std::sort(
		sorted.begin(), sorted.begin() + static_cast<std::ptrdiff_t>( n ),
		[]( simd_float2 a, simd_float2 b ) noexcept { return ( a.x < b.x ) || ( a.x == b.x && a.y < b.y ); } );

	std::array<simd_float2, kMaxArthropodLegs * 2u> work{};
	uint32_t k = 0u;
	for ( uint32_t i = 0u; i < n; ++i ) {
		while ( k >= 2u && cross2d( work[k - 1u] - work[k - 2u], sorted[i] - work[k - 2u] ) <= 0.0f ) {
			--k;
		}
		work[k++] = sorted[i];
	}
	const uint32_t lowerCount = k + 1u;
	for ( uint32_t idx = n; idx > 1u; --idx ) {
		const simd_float2 p = sorted[idx - 2u];
		while ( k >= lowerCount && cross2d( work[k - 1u] - work[k - 2u], p - work[k - 2u] ) <= 0.0f ) {
			--k;
		}
		work[k++] = p;
	}
	const uint32_t hullCount = ( k > 1u ) ? std::min( k - 1u, kMaxArthropodLegs ) : 1u;
	for ( uint32_t i = 0u; i < hullCount; ++i ) {
		outHull[i] = work[i];
	}
	return hullCount;
}

} // namespace detail

// 1A. Quadruped Locomotion, Continuous Gait Transitions & 3-Bone Digitigrade IK

struct DigitigradeIkInput {
	simd_float3 hipPos{ 0.0f, 0.0f, 0.9f };
	simd_float3 targetPos{ 0.0f, 0.0f, 0.0f };
	simd_float3 poleForwardHint{ 1.0f, 0.0f, 0.0f };
	float femurLenM = 0.36f;
	float tibiaLenM = 0.38f;
	float metatarsalLenM = 0.24f;
	float preferredHockFlexRad = 0.55f;
};

struct DigitigradeIkResult {
	simd_float3 hipPos{ 0.0f, 0.0f, 0.9f };
	simd_float3 kneePos{ 0.0f, 0.0f, 0.6f };
	simd_float3 hockPos{ 0.0f, 0.0f, 0.25f };
	simd_float3 pawPos{ 0.0f, 0.0f, 0.0f };
	float endEffectorErrorM = 0.0f;
	float maxBoneLengthErrorM = 0.0f;
	bool reachable = true;
	bool solved = false;
};

// Analytical closed-form 3-bone digitigrade IK (knee bends +pole, hock bends -pole).
[[nodiscard]] inline DigitigradeIkResult
solveDigitigrade3BoneIk( const DigitigradeIkInput& in, const NonHumanoidRiggingAndAnimConfig& cfg ) noexcept {
	DigitigradeIkResult out{};
	if ( !cfg.enableQuadrupedSolver ) {
		return out;
	}

	const simd_float3 hip = detail::finiteVec3( in.hipPos );
	const simd_float3 target = detail::finiteVec3( in.targetPos, hip );
	const float l1 = std::max( detail::finiteOr( in.femurLenM, 0.36f ), 1.0e-4f );
	const float l2 = std::max( detail::finiteOr( in.tibiaLenM, 0.38f ), 1.0e-4f );
	const float l3 = std::max( detail::finiteOr( in.metatarsalLenM, 0.24f ), 1.0e-4f );
	const float prefFlex = std::clamp( detail::finiteOr( in.preferredHockFlexRad, 0.55f ), 0.0f, 2.2f );

	const simd_float3 delta = target - hip;
	const float rawDist = simd_length( delta );
	const float rMax = l1 + l2 + l3;
	const float maxSeg = std::max( l1, std::max( l2, l3 ) );
	const float rMin = std::max( 0.0f, 2.0f * maxSeg - rMax );
	const float clampedDist = std::clamp( rawDist, rMin, rMax );
	out.reachable = ( rawDist >= rMin - cfg.quadDigitigradeIkToleranceM ) &&
					( rawDist <= rMax + cfg.quadDigitigradeIkToleranceM );

	const simd_float3 u =
		( rawDist > 1.0e-6f ) ? ( delta * ( 1.0f / rawDist ) ) : simd_float3{ 0.0f, 0.0f, -1.0f };
	const simd_float3 poleClean = detail::finiteVec3( in.poleForwardHint, simd_float3{ 1.0f, 0.0f, 0.0f } );
	const simd_float3 vProj = poleClean - u * simd_dot( poleClean, u );
	const simd_float3 v = ( simd_length_squared( vProj ) > 1.0e-10f )
							  ? detail::safeNormalize( vProj, detail::anyOrthogonalUnit( u ) )
							  : detail::anyOrthogonalUnit( u );
	const simd_float3 planeNormal =
		detail::safeNormalize( simd_cross( u, v ), simd_float3{ 0.0f, -1.0f, 0.0f } );

	const simd_float3 clampedTarget = hip + u * clampedDist;

	const float dLow = std::max( std::fabs( l1 - l2 ), std::fabs( clampedDist - l3 ) );
	const float dHigh = std::max( dLow, std::min( l1 + l2, clampedDist + l3 ) );
	const float extRatio = detail::clamp01( clampedDist / std::max( rMax, 1.0e-5f ) );
	const float betaWant = std::clamp( ( 1.0f - extRatio ) * prefFlex, 0.0f, kCreaturePi * 0.85f );
	const float d12WantSq =
		std::max( 0.0f, clampedDist * clampedDist + l3 * l3 - 2.0f * clampedDist * l3 * std::cos( betaWant ) );
	const float d12 = std::clamp( std::sqrt( d12WantSq ), dLow, dHigh );

	float cosBeta = 1.0f;
	float sinBeta = 0.0f;
	if ( clampedDist > 1.0e-6f ) {
		cosBeta = std::clamp( ( clampedDist * clampedDist + l3 * l3 - d12 * d12 ) / ( 2.0f * clampedDist * l3 ),
							  -1.0f, 1.0f );
		sinBeta = std::sqrt( std::max( 0.0f, 1.0f - cosBeta * cosBeta ) );
	}

	const simd_float3 hock = clampedTarget - ( u * ( l3 * cosBeta ) + v * ( l3 * sinBeta ) );

	const simd_float3 hipToHock = hock - hip;
	const float hDist = simd_length( hipToHock );
	const simd_float3 hDir = ( hDist > 1.0e-6f ) ? ( hipToHock * ( 1.0f / hDist ) ) : u;
	const simd_float3 kDir = detail::safeNormalize( simd_cross( planeNormal, hDir ), v );
	const float hSafe = std::max( hDist, 1.0e-6f );
	const float cosAlpha =
		std::clamp( ( l1 * l1 + hSafe * hSafe - l2 * l2 ) / ( 2.0f * l1 * hSafe ), -1.0f, 1.0f );
	const float sinAlpha = std::sqrt( std::max( 0.0f, 1.0f - cosAlpha * cosAlpha ) );
	simd_float3 knee = hip + hDir * ( l1 * cosAlpha ) + kDir * ( l1 * sinAlpha );
	simd_float3 hockPos = hock;
	simd_float3 paw = clampedTarget;

	auto computeErrors = [&]( simd_float3 kPos, simd_float3 hPos, simd_float3 pPos, float& outEndErr,
							  float& outMaxBoneErr ) noexcept {
		outEndErr = simd_length( pPos - clampedTarget );
		const float e1 = std::fabs( simd_length( kPos - hip ) - l1 );
		const float e2 = std::fabs( simd_length( hPos - kPos ) - l2 );
		const float e3 = std::fabs( simd_length( pPos - hPos ) - l3 );
		outMaxBoneErr = std::max( e1, std::max( e2, e3 ) );
	};

	float bestEndErr = 0.0f;
	float bestBoneErr = 0.0f;
	computeErrors( knee, hockPos, paw, bestEndErr, bestBoneErr );

	const float ikTol = std::max( detail::finiteOr( cfg.quadDigitigradeIkToleranceM, 1.0e-5f ), 1.0e-7f );
	const uint32_t maxIters = cfg.quadDigitigradeIkMaxIterations;
	if ( ( bestEndErr > ikTol || bestBoneErr > ikTol ) && maxIters > 0u ) {
		simd_float3 curKnee = knee;
		simd_float3 curHock = hockPos;
		simd_float3 curPaw = paw;
		for ( uint32_t iter = 0u; iter < maxIters; ++iter ) {
			// Backward FABRIK refinement pass anchored at clampedTarget.
			curPaw = clampedTarget;
			curHock = curPaw + detail::safeNormalize( curHock - curPaw, -u ) * l3;
			curKnee = curHock + detail::safeNormalize( curKnee - curHock, v ) * l2;
			// Forward FABRIK refinement pass anchored at hip.
			curKnee = hip + detail::safeNormalize( curKnee - hip, v ) * l1;
			curHock = curKnee + detail::safeNormalize( curHock - curKnee, u ) * l2;
			curPaw = curHock + detail::safeNormalize( clampedTarget - curHock, u ) * l3;

			float candEndErr = 0.0f;
			float candBoneErr = 0.0f;
			computeErrors( curKnee, curHock, curPaw, candEndErr, candBoneErr );
			const bool postureValid = ( simd_dot( curKnee - hip, v ) >= -1.0e-5f ) &&
									  ( simd_dot( curHock - clampedTarget, v ) <= 1.0e-5f );
			if ( postureValid && ( candEndErr + candBoneErr < bestEndErr + bestBoneErr ) ) {
				knee = curKnee;
				hockPos = curHock;
				paw = curPaw;
				bestEndErr = candEndErr;
				bestBoneErr = candBoneErr;
			}
			if ( bestEndErr <= ikTol && bestBoneErr <= ikTol ) {
				break;
			}
		}
	}

	out.hipPos = hip;
	out.kneePos = knee;
	out.hockPos = hockPos;
	out.pawPos = paw;
	out.endEffectorErrorM = simd_length( out.pawPos - target );
	out.maxBoneLengthErrorM = bestBoneErr;
	out.solved = true;
	return out;
}

struct QuadrupedInput {
	simd_float3 rootPos{ 0.0f, 0.0f, 0.0f };
	simd_float3 forwardDir{ 1.0f, 0.0f, 0.0f };
	float forwardSpeedMps = 0.0f;
	float hipHeightM = 0.85f;
	float wheelbaseM = 1.25f;
	float trackWidthM = 0.48f;
	float strideLengthM = 1.4f;
	float stepHeightM = 0.16f;
	float femurLenM = 0.36f;
	float tibiaLenM = 0.38f;
	float metatarsalLenM = 0.24f;
	uint32_t spineSegmentCount = 6u;
	std::array<float, kQuadrupedLegCount> groundHeightsM{ 0.0f, 0.0f, 0.0f, 0.0f };
};

struct QuadrupedState {
	float cyclePhase = 0.0f;
	float froudeSpeed = 0.0f;
	float dutyFactor = 0.65f;
	QuadrupedGaitId dominantGait = kQuadGaitWalk;
	std::array<float, 4u> gaitWeights{ 1.0f, 0.0f, 0.0f, 0.0f };
	std::array<float, kQuadrupedLegCount> phaseOffsets{ 0.25f, 0.75f, 0.0f, 0.5f };
	std::array<float, kQuadrupedLegCount> legPhases{ 0.0f, 0.0f, 0.0f, 0.0f };
	std::array<uint8_t, kQuadrupedLegCount> legGrounded{ 1u, 1u, 1u, 1u };
	std::array<DigitigradeIkResult, kQuadrupedLegCount> legIk{};

	simd_float3 pelvisPos{ 0.0f, 0.0f, 0.85f };
	float pelvicPitchRad = 0.0f;
	float pelvicRollRad = 0.0f;
	float spinalFlexRad = 0.0f;
	uint32_t spineSegmentCount = 6u;
	std::array<float, kQuadrupedMaxSpineSegments> spinePitchAnglesRad{};
};

inline void stepQuadrupedLocomotion( QuadrupedState& state, const QuadrupedInput& input, float dt,
									 const NonHumanoidRiggingAndAnimConfig& cfg ) noexcept {
	if ( !cfg.enableQuadrupedSolver ) {
		return;
	}

	const float safeDt = std::max( detail::finiteOr( dt, 0.0f ), 0.0f );
	const float speed = std::max( detail::finiteOr( input.forwardSpeedMps, 0.0f ), 0.0f );
	const float hipHeight = std::max( detail::finiteOr( input.hipHeightM, 0.85f ), 0.1f );
	const float wheelbase = std::max( detail::finiteOr( input.wheelbaseM, 1.25f ), 0.1f );
	const float trackWidth = std::max( detail::finiteOr( input.trackWidthM, 0.48f ), 0.1f );
	const float strideLen = std::max( detail::finiteOr( input.strideLengthM, 1.4f ), 0.2f );
	const float stepH = std::max( detail::finiteOr( input.stepHeightM, 0.16f ), 0.01f );

	const float froude = speed / std::sqrt( kCreatureStandardGravityMps2 * hipHeight );
	state.froudeSpeed = froude;

	const float bw = std::max( cfg.quadTransitionBlendWidth, 1.0e-3f );
	const float wTrot = detail::smoothstep01( ( froude - ( cfg.quadWalkToTrotFroude - 0.5f * bw ) ) / bw );
	const float wCanter = detail::smoothstep01( ( froude - ( cfg.quadTrotToCanterFroude - 0.5f * bw ) ) / bw );
	const float wGallop =
		detail::smoothstep01( ( froude - ( cfg.quadCanterToGallopFroude - 0.5f * bw ) ) / bw );

	state.gaitWeights[0] = 1.0f - wTrot;
	state.gaitWeights[1] = wTrot * ( 1.0f - wCanter );
	state.gaitWeights[2] = wTrot * wCanter * ( 1.0f - wGallop );
	state.gaitWeights[3] = wTrot * wCanter * wGallop;

	uint32_t domIdx = 0u;
	for ( uint32_t g = 1u; g < 4u; ++g ) {
		if ( state.gaitWeights[g] > state.gaitWeights[domIdx] ) {
			domIdx = g;
		}
	}
	state.dominantGait = static_cast<QuadrupedGaitId>( domIdx );

	// Hildebrand canonical quadruped phase offsets [FL, FR, HL, HR] relative to HL = 0.
	constexpr std::array<float, 4u> kWalkPhase{ 0.25f, 0.75f, 0.0f, 0.50f };
	constexpr std::array<float, 4u> kTrotPhase{ 0.50f, 0.00f, 0.0f, 0.50f };
	constexpr std::array<float, 4u> kCanterPhase{ 0.28f, 0.62f, 0.0f, 0.28f };
	constexpr std::array<float, 4u> kGallopPhase{ 0.54f, 0.68f, 0.0f, 0.14f };

	for ( uint32_t leg = 0u; leg < kQuadrupedLegCount; ++leg ) {
		const float p01 = detail::lerpCircular01( kWalkPhase[leg], kTrotPhase[leg], wTrot );
		const float p02 = detail::lerpCircular01( p01, kCanterPhase[leg], wCanter );
		state.phaseOffsets[leg] = detail::lerpCircular01( p02, kGallopPhase[leg], wGallop );
	}

	const float d01 = cfg.quadWalkDutyFactor + ( cfg.quadTrotDutyFactor - cfg.quadWalkDutyFactor ) * wTrot;
	const float d02 = d01 + ( cfg.quadCanterDutyFactor - d01 ) * wCanter;
	state.dutyFactor = d02 + ( cfg.quadGallopDutyFactor - d02 ) * wGallop;

	const float freqHz = ( speed > 1.0e-4f ) ? ( speed / strideLen ) : 0.0f;
	state.cyclePhase = detail::wrap01( state.cyclePhase + freqHz * safeDt );

	std::array<float, kQuadrupedLegCount> gz{};
	for ( uint32_t i = 0u; i < kQuadrupedLegCount; ++i ) {
		gz[i] = detail::finiteOr( input.groundHeightsM[i], 0.0f );
	}
	const float frontZ = 0.5f * ( gz[kQuadLegFrontLeft] + gz[kQuadLegFrontRight] );
	const float hindZ = 0.5f * ( gz[kQuadLegHindLeft] + gz[kQuadLegHindRight] );
	const float leftZ = 0.5f * ( gz[kQuadLegFrontLeft] + gz[kQuadLegHindLeft] );
	const float rightZ = 0.5f * ( gz[kQuadLegFrontRight] + gz[kQuadLegHindRight] );

	state.pelvicPitchRad = std::clamp( std::atan2( frontZ - hindZ, wheelbase ), -cfg.quadMaxPelvicPitchRad,
									   cfg.quadMaxPelvicPitchRad );
	state.pelvicRollRad = std::clamp( std::atan2( leftZ - rightZ, trackWidth ), -cfg.quadMaxPelvicRollRad,
									  cfg.quadMaxPelvicRollRad );

	const float flexGain = state.gaitWeights[0] * 0.08f + state.gaitWeights[1] * 0.16f +
						   state.gaitWeights[2] * 0.65f + state.gaitWeights[3] * 1.0f;
	state.spinalFlexRad = flexGain * cfg.quadMaxSpinalFlexRad * std::sin( kCreatureTwoPi * state.cyclePhase );
	state.spineSegmentCount = std::clamp( input.spineSegmentCount, 1u, kQuadrupedMaxSpineSegments );
	const float invSpine = 1.0f / static_cast<float>( state.spineSegmentCount );
	for ( uint32_t s = 0u; s < state.spineSegmentCount; ++s ) {
		const float frac = ( static_cast<float>( s ) + 0.5f ) * invSpine;
		const float archWeight = 0.5f + std::sin( kCreaturePi * frac );
		state.spinePitchAnglesRad[s] = state.spinalFlexRad * invSpine * archWeight;
	}

	simd_float3 fwd{};
	simd_float3 left{};
	simd_float3 up{};
	detail::buildOrthonormalBasisFromUp( simd_float3{ 0.0f, 0.0f, 1.0f }, input.forwardDir, fwd, left, up );

	const simd_float3 rootPos = detail::finiteVec3( input.rootPos );
	const float meanGroundZ = 0.25f * ( gz[0] + gz[1] + gz[2] + gz[3] );
	const float bounceZ = 0.04f * flexGain * std::cos( kCreatureTwoPi * state.cyclePhase );
	state.pelvisPos = simd_float3{ rootPos.x, rootPos.y, meanGroundZ + hipHeight + bounceZ };

	const float halfWb = 0.5f * wheelbase;
	const float halfTw = 0.5f * trackWidth;
	const float maxLegReach = std::max( detail::finiteOr( input.femurLenM, 0.36f ), 0.05f ) +
							  std::max( detail::finiteOr( input.tibiaLenM, 0.38f ), 0.05f ) +
							  std::max( detail::finiteOr( input.metatarsalLenM, 0.24f ), 0.05f );
	const float swingAmp = std::min( 0.28f * strideLen, 0.35f * maxLegReach );

	constexpr std::array<float, 4u> kLongSign{ 1.0f, 1.0f, -1.0f, -1.0f };
	constexpr std::array<float, 4u> kLatSign{ 1.0f, -1.0f, 1.0f, -1.0f };

	for ( uint32_t leg = 0u; leg < kQuadrupedLegCount; ++leg ) {
		const float lp = detail::wrap01( state.cyclePhase - state.phaseOffsets[leg] );
		state.legPhases[leg] = lp;
		const bool grounded = ( speed <= 1.0e-4f ) || ( lp < state.dutyFactor );
		state.legGrounded[leg] = grounded ? 1u : 0u;

		float foreOffset = 0.0f;
		float liftOffset = 0.0f;
		if ( speed > 1.0e-4f ) {
			if ( grounded ) {
				const float stanceU = detail::clamp01( lp / std::max( state.dutyFactor, 1.0e-3f ) );
				foreOffset = swingAmp * ( 1.0f - 2.0f * stanceU );
			} else {
				const float swingU =
					detail::clamp01( ( lp - state.dutyFactor ) / std::max( 1.0f - state.dutyFactor, 1.0e-3f ) );
				foreOffset = swingAmp * ( 2.0f * swingU - 1.0f );
				liftOffset = stepH * std::sin( kCreaturePi * swingU );
			}
		}

		const float pitchDZ = kLongSign[leg] * halfWb * std::sin( state.pelvicPitchRad );
		const float rollDZ = kLatSign[leg] * halfTw * std::sin( state.pelvicRollRad );
		const simd_float3 hipWorld = state.pelvisPos + fwd * ( kLongSign[leg] * halfWb ) +
									 left * ( kLatSign[leg] * halfTw ) + up * ( pitchDZ + rollDZ );
		const simd_float3 footTarget = simd_float3{
			hipWorld.x + fwd.x * foreOffset,
			hipWorld.y + fwd.y * foreOffset,
			gz[leg] + liftOffset,
		};

		DigitigradeIkInput ikIn{};
		ikIn.hipPos = hipWorld;
		ikIn.targetPos = footTarget;
		ikIn.poleForwardHint = fwd;
		ikIn.femurLenM = input.femurLenM;
		ikIn.tibiaLenM = input.tibiaLenM;
		ikIn.metatarsalLenM = input.metatarsalLenM;
		state.legIk[leg] = solveDigitigrade3BoneIk( ikIn, cfg );
	}
}

// 1B. Hexapods & Arachnids: Alternating Tripod / Metachronal Wave,
//     2D Convex Support Polygon Check & Wall/Ceiling Surface-Normal Alignment

struct ArthropodInput {
	simd_float3 bodyPos{ 0.0f, 0.0f, 0.25f };
	simd_float3 headingDir{ 1.0f, 0.0f, 0.0f };
	simd_float3 targetSurfaceNormal{ 0.0f, 0.0f, 1.0f };
	simd_float3 comOffsetLocal{ 0.0f, 0.0f, 0.0f };
	ArthropodGaitMode gaitMode = kArthropodGaitAlternatingTripod;
	uint32_t legCount = 6u;
	float forwardSpeedMps = 0.6f;
	float bodyLengthM = 0.6f;
	float stanceHalfWidthM = 0.35f;
	float bodyClearanceM = 0.22f;
	float strideLengthM = 0.24f;
	bool snapSurfaceAlign = false;
};

struct ArthropodState {
	float cyclePhase = 0.0f;
	uint32_t legCount = 6u;
	uint32_t groundedLegCount = 6u;
	float dutyFactor = 0.58f;
	simd_float3 bodyForward{ 1.0f, 0.0f, 0.0f };
	simd_float3 bodyLeft{ 0.0f, 1.0f, 0.0f };
	simd_float3 bodyUp{ 0.0f, 0.0f, 1.0f };
	std::array<float, kMaxArthropodLegs> phaseOffsets{};
	std::array<float, kMaxArthropodLegs> legPhases{};
	std::array<uint8_t, kMaxArthropodLegs> legGrounded{};
	std::array<simd_float3, kMaxArthropodLegs> footWorldPos{};
	uint32_t supportHullVertexCount = 0u;
	std::array<simd_float2, kMaxArthropodLegs> supportHull2d{};
	float stabilityMarginM = 0.0f;
	bool isStaticallyStable = true;
	bool valid = true;
	bool hasPrevStep = false;
	bool worldLockActive = false;
	simd_float3 comCorrectionWorld{ 0.0f, 0.0f, 0.0f };
	simd_float3 prevBodyPos{ 0.0f, 0.0f, 0.0f };
	simd_float3 prevBodyUp{ 0.0f, 0.0f, 1.0f };
	std::array<uint8_t, kMaxArthropodLegs> legPlanted{};
	std::array<simd_float3, kMaxArthropodLegs> plantedFootWorldPos{};
	std::array<simd_float3, kMaxArthropodLegs> liftOffFootWorldPos{};
};

inline bool stepArthropodLocomotion( ArthropodState& state, const ArthropodInput& input, float dt,
									 const NonHumanoidRiggingAndAnimConfig& cfg ) noexcept {
	if ( !cfg.enableArthropodSolver ) {
		return false;
	}

	if ( input.legCount < 4u || input.legCount > kMaxArthropodLegs || ( input.legCount & 1u ) != 0u ) {
		state.valid = false;
		state.legCount = 0u;
		state.groundedLegCount = 0u;
		state.supportHullVertexCount = 0u;
		state.stabilityMarginM = -1.0f;
		state.isStaticallyStable = false;
		state.comCorrectionWorld = simd_float3{ 0.0f, 0.0f, 0.0f };
		state.legPlanted.fill( 0u );
		state.hasPrevStep = false;
		state.worldLockActive = false;
		return false;
	}

	const float safeDt = std::max( detail::finiteOr( dt, 0.0f ), 0.0f );
	const uint32_t evenLegs = input.legCount;
	if ( state.legCount != evenLegs ) {
		state.legPlanted.fill( 0u );
		state.hasPrevStep = false;
		state.worldLockActive = false;
	}
	state.valid = true;
	state.legCount = evenLegs;

	const simd_float3 targetUp =
		detail::safeNormalize( input.targetSurfaceNormal, simd_float3{ 0.0f, 0.0f, 1.0f } );
	const simd_float3 curUp = detail::safeNormalize( state.bodyUp, simd_float3{ 0.0f, 0.0f, 1.0f } );
	const Quat4 fullAlign = detail::quatFromTwoUnitVectors( curUp, targetUp, state.bodyForward );
	const float alignBlend = ( input.snapSurfaceAlign || safeDt <= 0.0f )
								 ? 1.0f
								 : ( 1.0f - std::exp( -cfg.arthropodSurfaceAlignRateHz * safeDt ) );
	const Quat4 stepQ = detail::quatSlerp( Quat4::identity(), fullAlign, alignBlend );
	const simd_float3 alignedUp = detail::safeNormalize( detail::quatRotate( stepQ, curUp ), targetUp );

	const simd_float3 carriedFwd = detail::quatRotate( stepQ, state.bodyForward );
	const simd_float3 desiredHeading = detail::finiteVec3( input.headingDir, carriedFwd );
	const simd_float3 headingProj = desiredHeading - alignedUp * simd_dot( desiredHeading, alignedUp );
	const simd_float3 forwardHint = ( simd_length_squared( headingProj ) > 1.0e-6f ) ? headingProj : carriedFwd;
	detail::buildOrthonormalBasisFromUp( alignedUp, forwardHint, state.bodyForward, state.bodyLeft,
										 state.bodyUp );

	const float duty = ( input.gaitMode == kArthropodGaitAlternatingTripod )
						   ? std::max( cfg.arthropodTripodDutyFactor, 0.501f )
						   : std::clamp( cfg.arthropodMetachronalDutyFactor, 0.55f, 0.98f );
	state.dutyFactor = duty;

	const float speed = std::max( detail::finiteOr( input.forwardSpeedMps, 0.0f ), 0.0f );
	const float stride = std::max( detail::finiteOr( input.strideLengthM, 0.24f ), 0.05f );
	const float freqHz = ( speed > 1.0e-4f ) ? ( speed / stride ) : 0.0f;
	state.cyclePhase = detail::wrap01( state.cyclePhase + freqHz * safeDt );

	const uint32_t pairs = evenLegs / 2u;
	const float bodyLen = std::max( detail::finiteOr( input.bodyLengthM, 0.6f ), 0.1f );
	const float halfW = std::max( detail::finiteOr( input.stanceHalfWidthM, 0.35f ), 0.05f );
	const float clearance = std::max( detail::finiteOr( input.bodyClearanceM, 0.22f ), 0.02f );
	const simd_float3 bodyPos = detail::finiteVec3( input.bodyPos );
	const simd_float3 surfaceCenter = bodyPos - state.bodyUp * clearance;

	// Stance travel over duty * (stride / speed) seconds equals duty * stride, so half-span is 0.5 * duty * stride.
	const float stanceHalf = 0.5f * duty * stride;
	const bool bodyMoved =
		state.hasPrevStep && ( simd_length_squared( bodyPos - state.prevBodyPos ) > 1.0e-12f );
	const bool stablePlane =
		state.hasPrevStep && ( simd_dot( state.bodyUp, state.prevBodyUp ) > 0.999f );
	if ( bodyMoved ) {
		state.worldLockActive = true;
	}
	const bool useWorldLock = state.worldLockActive && stablePlane;
	const float maxPlantDriftM = stride + bodyLen + halfW;

	uint32_t groundedCount = 0u;
	std::array<simd_float2, kMaxArthropodLegs> groundedPts2d{};

	for ( uint32_t leg = 0u; leg < evenLegs; ++leg ) {
		const uint32_t pair = leg / 2u;
		const uint32_t side = leg & 1u;
		float offset = 0.0f;
		if ( input.gaitMode == kArthropodGaitAlternatingTripod ) {
			offset = ( ( ( pair + side ) & 1u ) == 0u ) ? 0.0f : 0.5f;
		} else {
			const uint32_t fromRear = ( pairs > 1u ) ? ( ( pairs - 1u ) - pair ) : 0u;
			const float waveBase = static_cast<float>( fromRear ) / static_cast<float>( std::max( pairs, 1u ) );
			offset = detail::wrap01( waveBase + ( side != 0u ? 0.5f : 0.0f ) );
		}
		state.phaseOffsets[leg] = offset;
		const float lp = detail::wrap01( state.cyclePhase - offset );
		state.legPhases[leg] = lp;
		const bool grounded = ( speed <= 1.0e-4f ) || ( lp < duty );
		state.legGrounded[leg] = grounded ? 1u : 0u;

		const float pairT =
			( pairs > 1u ) ? ( 1.0f - 2.0f * ( static_cast<float>( pair ) / static_cast<float>( pairs - 1u ) ) )
						   : 0.0f;
		const float baseLong = 0.5f * bodyLen * pairT;
		const float baseLat = ( side == 0u ? 1.0f : -1.0f ) * halfW;

		float swingFore = 0.0f;
		float swingU = 0.0f;
		float lift = 0.0f;
		if ( speed > 1.0e-4f ) {
			if ( grounded ) {
				const float u = detail::clamp01( lp / std::max( duty, 1.0e-3f ) );
				swingFore = stanceHalf * ( 1.0f - 2.0f * u );
			} else {
				swingU = detail::clamp01( ( lp - duty ) / std::max( 1.0f - duty, 1.0e-3f ) );
				swingFore = stanceHalf * ( 2.0f * swingU - 1.0f );
				lift = cfg.arthropodStepClearanceM * std::sin( kCreaturePi * swingU );
			}
		}

		const simd_float3 nominalWorld = surfaceCenter + state.bodyForward * ( baseLong + swingFore ) +
										 state.bodyLeft * baseLat + state.bodyUp * lift;
		simd_float3 footWorld = nominalWorld;

		if ( grounded ) {
			if ( useWorldLock && state.legPlanted[leg] != 0u ) {
				simd_float3 locked = state.plantedFootWorldPos[leg];
				locked = locked - state.bodyUp * simd_dot( locked - surfaceCenter, state.bodyUp );
				if ( simd_length_squared( locked - nominalWorld ) <= maxPlantDriftM * maxPlantDriftM ) {
					footWorld = locked;
				}
			}
			state.plantedFootWorldPos[leg] = footWorld;
			state.liftOffFootWorldPos[leg] = footWorld;
			state.legPlanted[leg] = 1u;
		} else {
			if ( state.legPlanted[leg] != 0u ) {
				state.liftOffFootWorldPos[leg] = state.plantedFootWorldPos[leg];
				state.legPlanted[leg] = 0u;
			} else if ( !useWorldLock ) {
				state.liftOffFootWorldPos[leg] =
					surfaceCenter + state.bodyForward * ( baseLong - stanceHalf ) + state.bodyLeft * baseLat;
			}
			if ( useWorldLock ) {
				const simd_float3 touchTarget =
					surfaceCenter + state.bodyForward * ( baseLong + stanceHalf ) + state.bodyLeft * baseLat;
				const simd_float3 liftOff = state.liftOffFootWorldPos[leg];
				footWorld = liftOff + ( touchTarget - liftOff ) * swingU + state.bodyUp * lift;
			}
		}

		state.footWorldPos[leg] = footWorld;

		if ( grounded ) {
			const simd_float3 rel = footWorld - surfaceCenter;
			groundedPts2d[groundedCount++] =
				simd_float2{ simd_dot( rel, state.bodyForward ), simd_dot( rel, state.bodyLeft ) };
		}
	}
	state.groundedLegCount = groundedCount;
	state.prevBodyPos = bodyPos;
	state.prevBodyUp = state.bodyUp;
	state.hasPrevStep = true;

	const simd_float3 comOff = detail::finiteVec3( input.comOffsetLocal );
	const simd_float2 com2d{ comOff.x, comOff.y };
	state.supportHullVertexCount =
		detail::buildConvexHull2d( groundedPts2d, groundedCount, state.supportHull2d );

	if ( state.supportHullVertexCount >= 3u ) {
		float minSignedDist = std::numeric_limits<float>::infinity();
		simd_float2 centroid{ 0.0f, 0.0f };
		for ( uint32_t i = 0u; i < state.supportHullVertexCount; ++i ) {
			const simd_float2 a = state.supportHull2d[i];
			const simd_float2 b = state.supportHull2d[( i + 1u ) % state.supportHullVertexCount];
			centroid = centroid + a;
			const simd_float2 edge = b - a;
			const float edgeLen = std::sqrt( edge.x * edge.x + edge.y * edge.y );
			if ( edgeLen > 1.0e-6f ) {
				const float signedInward = detail::cross2d( edge, com2d - a ) / edgeLen;
				minSignedDist = std::min( minSignedDist, signedInward );
			}
		}
		centroid = centroid * ( 1.0f / static_cast<float>( state.supportHullVertexCount ) );
		state.stabilityMarginM = std::isfinite( minSignedDist ) ? minSignedDist : -1.0f;
		state.isStaticallyStable =
			( groundedCount >= 3u ) && ( state.stabilityMarginM >= cfg.arthropodStabilityMarginM );
		if ( !state.isStaticallyStable ) {
			const simd_float2 corr = centroid - com2d;
			state.comCorrectionWorld = state.bodyForward * corr.x + state.bodyLeft * corr.y;
		} else {
			state.comCorrectionWorld = simd_float3{ 0.0f, 0.0f, 0.0f };
		}
	} else {
		state.stabilityMarginM = -1.0f;
		state.isStaticallyStable = false;
		state.comCorrectionWorld = simd_float3{ 0.0f, 0.0f, 0.0f };
	}
	return true;
}

// 1C. Serpentine / Slithering & Aquatic Undulation with Anisotropic Friction

struct SerpentineInput {
	simd_float3 headingDir{ 1.0f, 0.0f, 0.0f };
	simd_float3 surfaceNormal{ 0.0f, 0.0f, 1.0f };
	uint32_t segmentCount = 24u;
	float bodyLengthM = 2.0f;
	float bodyMassKg = 3.0f;
	float waveAmplitudeScale = 1.0f;
	float waveFrequencyScale = 1.0f;
	bool aquaticMode = false;
};

struct SerpentineState {
	float simTimeSec = 0.0f;
	uint32_t segmentCount = 24u;
	simd_float3 comWorldPos{ 0.0f, 0.0f, 0.0f };
	simd_float3 comWorldVel{ 0.0f, 0.0f, 0.0f };
	float forwardSpeedMps = 0.0f;
	float totalForwardDisplacementM = 0.0f;
	bool initialized = false;
	std::array<float, kMaxSerpentineSegments> curvatureRadPerM{};
	std::array<simd_float3, kMaxSerpentineSegments> localSegments{};
	std::array<simd_float3, kMaxSerpentineSegments> prevLocalSegments{};
	std::array<simd_float3, kMaxSerpentineSegments> worldSegments{};
};

inline void stepSerpentineLocomotion( SerpentineState& state, const SerpentineInput& input, float dt,
									  const NonHumanoidRiggingAndAnimConfig& cfg ) noexcept {
	if ( !cfg.enableSerpentineSolver ) {
		return;
	}

	const float safeDt = std::max( detail::finiteOr( dt, 0.0f ), 0.0f );
	const uint32_t segCount = std::clamp( input.segmentCount, 4u, kMaxSerpentineSegments );
	state.segmentCount = segCount;
	const float bodyLen = std::max( detail::finiteOr( input.bodyLengthM, 2.0f ), 0.2f );
	const float bodyMass = std::max( detail::finiteOr( input.bodyMassKg, 3.0f ), 0.05f );
	const float segLen = bodyLen / static_cast<float>( segCount - 1u );

	simd_float3 fwd{};
	simd_float3 left{};
	simd_float3 up{};
	detail::buildOrthonormalBasisFromUp( input.surfaceNormal, input.headingDir, fwd, left, up );

	const float amp =
		cfg.serpentWaveAmplitudeRadPerM * std::max( detail::finiteOr( input.waveAmplitudeScale, 1.0f ), 0.0f );
	const float freqHz =
		cfg.serpentWaveFrequencyHz * std::max( detail::finiteOr( input.waveFrequencyScale, 1.0f ), 0.0f );
	const float cycles = cfg.serpentWaveCyclesAlongBody;

	auto buildBodyAtTime = [&]( float tSec, std::array<simd_float3, kMaxSerpentineSegments>& outLocal,
								std::array<float, kMaxSerpentineSegments>& outKappa ) noexcept {
		std::array<float, kMaxSerpentineSegments> angles{};
		float theta = 0.0f;
		float thetaSum = 0.0f;
		for ( uint32_t i = 0u; i < segCount; ++i ) {
			const float s = static_cast<float>( i ) * segLen;
			const float u = s / bodyLen;
			const float env = input.aquaticMode ? ( 0.35f + 0.65f * u ) : 1.0f;
			const float phase = kCreatureTwoPi * ( cycles * u - freqHz * tSec );
			const float kappa = amp * env * std::sin( phase );
			outKappa[i] = kappa;
			if ( i > 0u ) {
				theta += 0.5f * ( outKappa[i - 1u] + kappa ) * segLen;
			}
			angles[i] = theta;
			thetaSum += theta;
		}
		const float meanTheta = thetaSum / static_cast<float>( segCount );

		outLocal[0] = simd_float3{ 0.0f, 0.0f, 0.0f };
		simd_float3 centroid{ 0.0f, 0.0f, 0.0f };
		for ( uint32_t i = 1u; i < segCount; ++i ) {
			const float ang = angles[i - 1u] - meanTheta;
			const simd_float3 segDir = fwd * std::cos( ang ) + left * std::sin( ang );
			outLocal[i] = outLocal[i - 1u] - segDir * segLen;
			centroid = centroid + outLocal[i];
		}
		centroid = centroid * ( 1.0f / static_cast<float>( segCount ) );
		for ( uint32_t i = 0u; i < segCount; ++i ) {
			outLocal[i] = outLocal[i] - centroid;
		}
	};

	if ( !state.initialized ) {
		std::array<float, kMaxSerpentineSegments> prevKappa{};
		buildBodyAtTime( state.simTimeSec - std::max( safeDt, 1.0e-3f ), state.prevLocalSegments, prevKappa );
		buildBodyAtTime( state.simTimeSec, state.localSegments, state.curvatureRadPerM );
		state.initialized = true;
	}

	if ( safeDt > 1.0e-6f ) {
		state.prevLocalSegments = state.localSegments;
		state.simTimeSec += safeDt;
		buildBodyAtTime( state.simTimeSec, state.localSegments, state.curvatureRadPerM );

		// Anisotropic ventral scale friction: semi-implicit 2x2 SPD velocity update in (fwd, left).
		const float segMass = bodyMass / static_cast<float>( segCount );
		const float muT = cfg.serpentTangentFrictionCoeff;
		const float muN = muT * cfg.serpentAnisotropicFrictionRatio;
		const float vReg = 0.05f;
		const float invDt = 1.0f / safeDt;

		float d00 = 0.0f;
		float d01 = 0.0f;
		float d11 = 0.0f;
		float fxDrive = 0.0f;
		float fyDrive = 0.0f;

		const float vxPrev = simd_dot( state.comWorldVel, fwd );
		const float vyPrev = simd_dot( state.comWorldVel, left );

		for ( uint32_t i = 0u; i < segCount; ++i ) {
			simd_float3 tang{};
			if ( i == 0u ) {
				tang = state.localSegments[0] - state.localSegments[1];
			} else if ( i + 1u == segCount ) {
				tang = state.localSegments[i - 1u] - state.localSegments[i];
			} else {
				tang = state.localSegments[i - 1u] - state.localSegments[i + 1u];
			}
			const simd_float3 tHat = detail::safeNormalize( tang, fwd );
			const simd_float3 nHat = detail::safeNormalize( simd_cross( up, tHat ), left );

			const float tx = simd_dot( tHat, fwd );
			const float ty = simd_dot( tHat, left );
			const float nx = simd_dot( nHat, fwd );
			const float ny = simd_dot( nHat, left );

			const simd_float3 vRel = ( state.localSegments[i] - state.prevLocalSegments[i] ) * invDt;
			const float vRelX = simd_dot( vRel, fwd );
			const float vRelY = simd_dot( vRel, left );

			const float vtPrev = ( vxPrev + vRelX ) * tx + ( vyPrev + vRelY ) * ty;
			const float vnPrev = ( vxPrev + vRelX ) * nx + ( vyPrev + vRelY ) * ny;

			const float sMag = std::sqrt( vtPrev * vtPrev + vnPrev * vnPrev + vReg * vReg );
			const float cT = segMass * kCreatureStandardGravityMps2 * muT / sMag;
			const float cN = segMass * kCreatureStandardGravityMps2 * muN / sMag;

			const float vRelT = vRelX * tx + vRelY * ty;
			const float vRelN = vRelX * nx + vRelY * ny;

			fxDrive += -( cT * vRelT * tx + cN * vRelN * nx ) * cfg.serpentForwardPropulsionGain;
			fyDrive += -( cT * vRelT * ty + cN * vRelN * ny ) * cfg.serpentForwardPropulsionGain;

			d00 += cT * tx * tx + cN * nx * nx;
			d01 += cT * tx * ty + cN * nx * ny;
			d11 += cT * ty * ty + cN * ny * ny;
		}

		const float a00 = bodyMass + safeDt * d00;
		const float a01 = safeDt * d01;
		const float a11 = bodyMass + safeDt * d11;
		const float rhs0 = bodyMass * vxPrev + safeDt * fxDrive;
		const float rhs1 = bodyMass * vyPrev + safeDt * fyDrive;
		const float det = a00 * a11 - a01 * a01;
		float vxNew = vxPrev;
		float vyNew = vyPrev;
		if ( det > 1.0e-12f ) {
			const float invDet = 1.0f / det;
			vxNew = ( a11 * rhs0 - a01 * rhs1 ) * invDet;
			vyNew = ( -a01 * rhs0 + a00 * rhs1 ) * invDet;
		}

		state.comWorldVel = fwd * vxNew + left * vyNew;
		state.comWorldPos = state.comWorldPos + state.comWorldVel * safeDt;
		state.forwardSpeedMps = vxNew;
		state.totalForwardDisplacementM += vxNew * safeDt;
	}

	for ( uint32_t i = 0u; i < segCount; ++i ) {
		state.worldSegments[i] = state.comWorldPos + state.localSegments[i];
	}
}

// 1D. Avian / Winged Flight Rig (Figure-8 Downstroke, Folded-Wrist Upstroke,
//     Primary Feather Splay)

struct AvianWingInput {
	simd_float3 bodyPos{ 0.0f, 0.0f, 2.0f };
	simd_float3 bodyForward{ 1.0f, 0.0f, 0.0f };
	simd_float3 bodyUp{ 0.0f, 0.0f, 1.0f };
	float wingPhase01 = 0.0f;
	float flapIntensity01 = 1.0f;
	float shoulderHalfWidthM = 0.12f;
	float humerusLenM = 0.28f;
	float radiusLenM = 0.34f;
	float manusLenM = 0.42f;
	uint32_t primaryFeatherCount = 8u;
};

struct AvianSingleWingPose {
	simd_float3 shoulder{};
	simd_float3 elbow{};
	simd_float3 wrist{};
	simd_float3 wingtip{};
	uint32_t primaryFeatherCount = 0u;
	std::array<float, kMaxWingPrimaryFeathers> primaryFeatherAnglesRad{};
	std::array<simd_float3, kMaxWingPrimaryFeathers> primaryFeatherTips{};
};

struct AvianWingPose {
	AvianSingleWingPose left{};
	AvianSingleWingPose right{};
	float wingspanM = 0.0f;
	float elevationRad = 0.0f;
	float figure8SweepRad = 0.0f;
	float wristFoldRad = 0.0f;
	float featherSplayRad = 0.0f;
	bool isDownstroke = true;
	bool valid = false;
};

[[nodiscard]] inline AvianWingPose evaluateAvianWingRig( const AvianWingInput& input,
														 const NonHumanoidRiggingAndAnimConfig& cfg ) noexcept {
	AvianWingPose out{};
	if ( !cfg.enableAvianWingSolver || input.primaryFeatherCount == 0u ||
		 input.primaryFeatherCount > kMaxWingPrimaryFeathers ) {
		return out;
	}

	simd_float3 fwd{};
	simd_float3 left{};
	simd_float3 up{};
	detail::buildOrthonormalBasisFromUp( input.bodyUp, input.bodyForward, fwd, left, up );

	const simd_float3 bodyPos = detail::finiteVec3( input.bodyPos );
	const float u = detail::wrap01( input.wingPhase01 );
	const float intensity = detail::clamp01( input.flapIntensity01 );
	const float dFrac = std::clamp( cfg.avianDownstrokeFraction, 0.2f, 0.85f );
	const bool isDown = ( u < dFrac );
	out.isDownstroke = isDown;

	float theta = 0.0f;
	float wristFold = 0.0f;
	float elbowFold = 0.0f;
	float splay = cfg.avianUpstrokeFeatherSplayRad;

	if ( isDown ) {
		const float downU = detail::clamp01( u / dFrac );
		theta = kCreaturePi * downU;
		wristFold = 0.04f * intensity;
		elbowFold = 0.02f * intensity;
		const float splayWeight = 0.4f + 0.6f * std::sin( kCreaturePi * downU );
		splay = cfg.avianUpstrokeFeatherSplayRad +
				( cfg.avianDownstrokeFeatherSplayRad - cfg.avianUpstrokeFeatherSplayRad ) * splayWeight;
	} else {
		const float upU = detail::clamp01( ( u - dFrac ) / std::max( 1.0f - dFrac, 1.0e-3f ) );
		theta = kCreaturePi + kCreaturePi * upU;
		const float foldBell = std::sin( kCreaturePi * upU );
		wristFold = cfg.avianUpstrokeWristFoldRad * foldBell * intensity;
		elbowFold = 0.55f * wristFold;
		const float splayWeight = 0.4f * ( 1.0f - foldBell );
		splay = cfg.avianUpstrokeFeatherSplayRad +
				( cfg.avianDownstrokeFeatherSplayRad - cfg.avianUpstrokeFeatherSplayRad ) * splayWeight;
	}

	const float amp = cfg.avianDownstrokeAmplitudeRad * intensity;
	const float elevRad = amp * std::cos( theta );
	const float sweepRad = amp * cfg.avianFigure8ForeAftRatio * std::sin( 2.0f * theta );

	out.elevationRad = elevRad;
	out.figure8SweepRad = sweepRad;
	out.wristFoldRad = wristFold;
	out.featherSplayRad = splay;

	const float shHalf = std::max( detail::finiteOr( input.shoulderHalfWidthM, 0.12f ), 0.01f );
	const float lHum = std::max( detail::finiteOr( input.humerusLenM, 0.28f ), 0.02f );
	const float lRad = std::max( detail::finiteOr( input.radiusLenM, 0.34f ), 0.02f );
	const float lMan = std::max( detail::finiteOr( input.manusLenM, 0.42f ), 0.02f );
	const uint32_t featherCount = input.primaryFeatherCount;

	auto buildSide = [&]( float sideSign, AvianSingleWingPose& wing ) noexcept {
		const simd_float3 lat = left * sideSign;
		wing.shoulder = bodyPos + lat * shHalf;

		const simd_float3 humDir =
			detail::safeNormalize( lat * ( std::cos( elevRad ) * std::cos( sweepRad ) ) +
									   fwd * std::sin( sweepRad ) + up * std::sin( elevRad ),
								   lat );
		wing.elbow = wing.shoulder + humDir * lHum;

		// Fold elbow/wrist inward and trailing aft during recovery upstroke to shrink span and drag.
		const simd_float3 radDir =
			detail::safeNormalize( humDir * std::cos( elbowFold ) - fwd * ( 0.65f * std::sin( elbowFold ) ) -
									   lat * ( 0.75f * std::sin( elbowFold ) ),
								   humDir );
		wing.wrist = wing.elbow + radDir * lRad;

		const float totalDistalFold = elbowFold + wristFold;
		const simd_float3 manDir = detail::safeNormalize( humDir * std::cos( totalDistalFold ) -
															  fwd * ( 0.85f * std::sin( totalDistalFold ) ) -
															  lat * ( 0.52f * std::sin( totalDistalFold ) ),
														  radDir );
		wing.wingtip = wing.wrist + manDir * lMan;

		wing.primaryFeatherCount = featherCount;
		const simd_float3 fanNormal = detail::safeNormalize( simd_cross( manDir, fwd ), up );
		for ( uint32_t f = 0u; f < featherCount; ++f ) {
			const float frac = ( featherCount > 1u )
								   ? ( static_cast<float>( f ) / static_cast<float>( featherCount - 1u ) )
								   : 0.5f;
			const float fanAngle = ( frac - 0.5f ) * splay;
			wing.primaryFeatherAnglesRad[f] = fanAngle;
			const simd_float3 fDir = detail::rotateVectorAroundAxis( manDir, fanNormal, fanAngle );
			const float fLen = lMan * ( 0.75f + 0.25f * frac );
			wing.primaryFeatherTips[f] = wing.wrist + fDir * fLen;
		}
	};

	buildSide( 1.0f, out.left );
	buildSide( -1.0f, out.right );
	out.wingspanM = simd_length( out.left.wingtip - out.right.wingtip );
	out.valid = true;
	return out;
}

// 1E. Multi-Segment Tentacles / Tails (FABRIK + Verlet + Grasp Curl)
//     & Centaur Hybrid Spine

struct TentacleChainState {
	uint32_t nodeCount = 0u;
	std::array<simd_float3, kMaxTentacleSegments> positions{};
	std::array<simd_float3, kMaxTentacleSegments> prevPositions{};
	std::array<float, kMaxTentacleSegments> segmentLengths{};
	float tipErrorM = 0.0f;
	float maxSegmentLengthErrorM = 0.0f;
	float cumulativeCurlRad = 0.0f;
	float prevDtSec = 0.0f;
	bool valid = false;

	bool initStraight( simd_float3 rootPos, simd_float3 initialDir, uint32_t count, float segLenM ) noexcept {
		if ( count < 2u || count > kMaxTentacleSegments ) {
			nodeCount = 0u;
			tipErrorM = 0.0f;
			maxSegmentLengthErrorM = 0.0f;
			cumulativeCurlRad = 0.0f;
			prevDtSec = 0.0f;
			valid = false;
			return false;
		}
		nodeCount = count;
		const simd_float3 root = detail::finiteVec3( rootPos );
		const simd_float3 dir = detail::safeNormalize( initialDir, simd_float3{ -1.0f, 0.0f, 0.0f } );
		const float len = std::max( detail::finiteOr( segLenM, 0.15f ), 1.0e-3f );
		positions[0] = root;
		prevPositions[0] = root;
		segmentLengths[0] = 0.0f;
		for ( uint32_t i = 1u; i < nodeCount; ++i ) {
			positions[i] = positions[i - 1u] + dir * len;
			prevPositions[i] = positions[i];
			segmentLengths[i] = len;
		}
		tipErrorM = 0.0f;
		maxSegmentLengthErrorM = 0.0f;
		cumulativeCurlRad = 0.0f;
		prevDtSec = 0.0f;
		valid = true;
		return true;
	}
};

struct TentacleStepInput {
	simd_float3 rootPos{ 0.0f, 0.0f, 0.0f };
	simd_float3 externalAccelMps2{ 0.0f, 0.0f, -kCreatureStandardGravityMps2 };
	simd_float3 reachTargetPos{ 0.0f, 0.0f, 0.0f };
	float reachBlend01 = 0.0f;
	float graspCurl01 = 0.0f;
	simd_float3 graspAxis{ 0.0f, 0.0f, 1.0f };
	uint32_t graspSegmentCount = 5u;
};

inline void stepTentacleChain( TentacleChainState& state, const TentacleStepInput& input, float dt,
							   const NonHumanoidRiggingAndAnimConfig& cfg ) noexcept {
	if ( !cfg.enableTentacleAndCentaurSolver || state.nodeCount < 2u ) {
		return;
	}

	const uint32_t n = std::min( state.nodeCount, kMaxTentacleSegments );
	const float safeDt = std::clamp( detail::finiteOr( dt, 0.0f ), 0.0f, 0.1f );
	const simd_float3 root = detail::finiteVec3( input.rootPos, state.positions[0] );
	const simd_float3 extAccel = detail::finiteVec3( input.externalAccelMps2 );
	const float damp = std::clamp( cfg.tentacleVerletDamping, 0.0f, 0.999f );
	const float dtRatio =
		( state.prevDtSec > 1.0e-5f ) ? std::clamp( safeDt / state.prevDtSec, 0.25f, 4.0f ) : 1.0f;
	const float dampScaled = ( damp > 0.0f ) ? std::pow( damp, safeDt * 60.0f ) : 0.0f;

	// 1. Time-corrected, frame-rate-independent Verlet inertial follow-through (30/60/120 Hz consistent).
	state.prevPositions[0] = state.positions[0];
	state.positions[0] = root;
	if ( safeDt > 1.0e-6f ) {
		for ( uint32_t i = 1u; i < n; ++i ) {
			const simd_float3 cur = state.positions[i];
			const simd_float3 vel = ( cur - state.prevPositions[i] ) * ( dtRatio * dampScaled );
			state.prevPositions[i] = cur;
			state.positions[i] = cur + vel + extAccel * ( safeDt * safeDt );
		}
		state.prevDtSec = safeDt;
	}

	// 2. FABRIK reach-and-length solver (or pure forward length projection when reachBlend01 == 0).
	const float reachBlend = detail::clamp01( input.reachBlend01 );
	const simd_float3 target = detail::finiteVec3( input.reachTargetPos, state.positions[n - 1u] );
	if ( reachBlend > 1.0e-4f ) {
		const simd_float3 goal = state.positions[n - 1u] + ( target - state.positions[n - 1u] ) * reachBlend;
		for ( uint32_t iter = 0u; iter < cfg.tentacleFabrikIterations; ++iter ) {
			state.positions[n - 1u] = goal;
			for ( uint32_t i = n - 1u; i > 0u; --i ) {
				const simd_float3 dir = detail::safeNormalize( state.positions[i - 1u] - state.positions[i],
															   simd_float3{ 1.0f, 0.0f, 0.0f } );
				state.positions[i - 1u] = state.positions[i] + dir * state.segmentLengths[i];
			}
			state.positions[0] = root;
			for ( uint32_t i = 1u; i < n; ++i ) {
				const simd_float3 dir = detail::safeNormalize( state.positions[i] - state.positions[i - 1u],
															   simd_float3{ 1.0f, 0.0f, 0.0f } );
				state.positions[i] = state.positions[i - 1u] + dir * state.segmentLengths[i];
			}
			if ( simd_length( state.positions[n - 1u] - goal ) <= cfg.tentacleFabrikToleranceM ) {
				break;
			}
		}
	} else {
		state.positions[0] = root;
		for ( uint32_t i = 1u; i < n; ++i ) {
			const simd_float3 dir = detail::safeNormalize( state.positions[i] - state.positions[i - 1u],
														   simd_float3{ -1.0f, 0.0f, 0.0f } );
			state.positions[i] = state.positions[i - 1u] + dir * state.segmentLengths[i];
		}
	}

	// 3. Distal reach-grasp curl applied incrementally on top of the solved FABRIK pose,
	//    preserving exact segment lengths and continuous C0 behavior as graspCurl01 -> 0+.
	const float curl01 = detail::clamp01( input.graspCurl01 );
	state.cumulativeCurlRad = 0.0f;
	if ( curl01 > 1.0e-4f && n >= 3u ) {
		const uint32_t curlSegs = std::clamp( input.graspSegmentCount, 1u, n - 2u );
		const uint32_t startIdx = n - curlSegs;
		const simd_float3 curlAxis = detail::safeNormalize( input.graspAxis, simd_float3{ 0.0f, 0.0f, 1.0f } );
		const float perSegAngle = curl01 * cfg.tentacleGraspCurlRateRadPerSeg;

		std::array<simd_float3, kMaxTentacleSegments> origDirs{};
		for ( uint32_t i = startIdx; i < n; ++i ) {
			origDirs[i] = detail::safeNormalize( state.positions[i] - state.positions[i - 1u],
												 simd_float3{ 1.0f, 0.0f, 0.0f } );
		}
		float accumAngle = 0.0f;
		for ( uint32_t i = startIdx; i < n; ++i ) {
			accumAngle += perSegAngle;
			const simd_float3 curledDir = detail::safeNormalize(
				detail::rotateVectorAroundAxis( origDirs[i], curlAxis, accumAngle ), origDirs[i] );
			state.positions[i] = state.positions[i - 1u] + curledDir * state.segmentLengths[i];
			state.cumulativeCurlRad += perSegAngle;
		}
	}

	state.tipErrorM = simd_length( state.positions[n - 1u] - target );
	float maxLenErr = 0.0f;
	for ( uint32_t i = 1u; i < n; ++i ) {
		maxLenErr =
			std::max( maxLenErr, std::fabs( simd_length( state.positions[i] - state.positions[i - 1u] ) -
											state.segmentLengths[i] ) );
	}
	state.maxSegmentLengthErrorM = maxLenErr;
}

struct CentaurSpineInput {
	simd_float3 lowerForwardDir{ 1.0f, 0.0f, 0.0f };
	simd_float3 withersOffsetLocal{ 0.55f, 0.0f, 0.18f };
	float upperBodyAimYawRad = 0.0f;
	float torsoHeightM = 0.68f;
	uint32_t torsoSegmentCount = 6u;
};

struct CentaurSpineResult {
	uint32_t segmentCount = 0u;
	std::array<simd_float3, kMaxCentaurTorsoSegments> spineJointPositions{};
	float lowerPitchRad = 0.0f;
	float lowerRollRad = 0.0f;
	float upperResidualPitchRad = 0.0f;
	float upperResidualRollRad = 0.0f;
	float upperYawRad = 0.0f;
	bool valid = false;
};

[[nodiscard]] inline CentaurSpineResult
evaluateCentaurHybridSpine( const QuadrupedState& quadState, const CentaurSpineInput& input,
							const NonHumanoidRiggingAndAnimConfig& cfg ) noexcept {
	CentaurSpineResult out{};
	if ( !cfg.enableTentacleAndCentaurSolver ) {
		return out;
	}

	const uint32_t n = std::clamp( input.torsoSegmentCount, 2u, kMaxCentaurTorsoSegments );
	out.segmentCount = n;
	out.lowerPitchRad = quadState.pelvicPitchRad;
	out.lowerRollRad = quadState.pelvicRollRad;
	out.upperYawRad = detail::finiteOr( input.upperBodyAimYawRad, 0.0f );

	const float counterPitch = -quadState.pelvicPitchRad * cfg.centaurTorsoCounterPitchGain;
	const float counterRoll = -quadState.pelvicRollRad * cfg.centaurTorsoCounterRollGain;
	out.upperResidualPitchRad = quadState.pelvicPitchRad + counterPitch;
	out.upperResidualRollRad = quadState.pelvicRollRad + counterRoll;

	simd_float3 fwd{};
	simd_float3 left{};
	simd_float3 up{};
	detail::buildOrthonormalBasisFromUp( simd_float3{ 0.0f, 0.0f, 1.0f }, input.lowerForwardDir, fwd, left,
										 up );

	const simd_float3 withersOff = detail::finiteVec3( input.withersOffsetLocal );
	const simd_float3 basePos =
		quadState.pelvisPos + fwd * withersOff.x + left * withersOff.y + up * withersOff.z;
	const float segLen =
		std::max( detail::finiteOr( input.torsoHeightM, 0.68f ), 0.1f ) / static_cast<float>( n - 1u );

	out.spineJointPositions[0] = basePos;
	for ( uint32_t i = 1u; i < n; ++i ) {
		const float frac = static_cast<float>( i ) / static_cast<float>( n - 1u );
		const float pitch = quadState.pelvicPitchRad + counterPitch * frac;
		const float roll = quadState.pelvicRollRad + counterRoll * frac;
		const float yaw = out.upperYawRad * frac;

		const Quat4 qPitch = detail::quatFromAxisAngle( left, -pitch );
		const Quat4 qRoll = detail::quatFromAxisAngle( fwd, roll );
		const Quat4 qYaw = detail::quatFromAxisAngle( up, yaw );
		const Quat4 qSeg = detail::quatNormalize( detail::quatMul( qYaw, detail::quatMul( qPitch, qRoll ) ) );
		const simd_float3 segUp = detail::quatRotate( qSeg, up );
		out.spineJointPositions[i] = out.spineJointPositions[i - 1u] + segUp * segLen;
	}
	out.valid = true;
	return out;
}

// 2. Stylized Animation Modifiers: Volume-Preserving Squash-and-Stretch,
//    Velocity Motion Smear-Frame Elongation & Stepped Quantization (2s / 3s)

struct SquashStretchResult {
	simd_float3 scale{ 1.0f, 1.0f, 1.0f };
	float volumeDeterminant = 1.0f;
};

[[nodiscard]] inline SquashStretchResult
computeVolumePreservingSquashStretch( float desiredPrimaryScale, uint32_t primaryAxis,
									  const NonHumanoidRiggingAndAnimConfig& cfg ) noexcept {
	SquashStretchResult out{};
	if ( !cfg.enableStylizedModifiers ) {
		return out;
	}

	const float s = std::clamp( detail::finiteOr( desiredPrimaryScale, 1.0f ), cfg.squashStretchMinFactor,
								cfg.squashStretchMaxFactor );
	const float sPerp = 1.0f / std::sqrt( s );
	const uint32_t axis = primaryAxis % 3u;
	if ( axis == 0u ) {
		out.scale = simd_float3{ s, sPerp, sPerp };
	} else if ( axis == 1u ) {
		out.scale = simd_float3{ sPerp, s, sPerp };
	} else {
		out.scale = simd_float3{ sPerp, sPerp, s };
	}
	out.volumeDeterminant = out.scale.x * out.scale.y * out.scale.z;
	return out;
}

// Arbitrary-axis symmetric volume-preserving deformation: M = sPerp*I + (s - sPerp)*a*a^T, det(M) == 1.
[[nodiscard]] inline Mat3Rows
computeArbitraryAxisSquashStretchMatrix( float desiredPrimaryScale, simd_float3 stretchAxis,
										 const NonHumanoidRiggingAndAnimConfig& cfg ) noexcept {
	Mat3Rows m{};
	if ( !cfg.enableStylizedModifiers ) {
		return m;
	}

	const float s = std::clamp( detail::finiteOr( desiredPrimaryScale, 1.0f ), cfg.squashStretchMinFactor,
								cfg.squashStretchMaxFactor );
	const float sPerp = 1.0f / std::sqrt( s );
	const float d = s - sPerp;
	const simd_float3 a = detail::safeNormalize( stretchAxis, simd_float3{ 0.0f, 0.0f, 1.0f } );

	m.row0 = simd_float3{ sPerp + d * a.x * a.x, d * a.x * a.y, d * a.x * a.z };
	m.row1 = simd_float3{ d * a.y * a.x, sPerp + d * a.y * a.y, d * a.y * a.z };
	m.row2 = simd_float3{ d * a.z * a.x, d * a.z * a.y, sPerp + d * a.z * a.z };
	return m;
}

// In-place velocity-driven motion smear-frame elongation (zero heap allocations).
inline float applyVelocitySmearFrame( std::span<simd_float3> positions, simd_float3 pivotPos,
									  simd_float3 velocityMps, float maxLocalRadiusM,
									  const NonHumanoidRiggingAndAnimConfig& cfg ) noexcept {
	if ( !cfg.enableStylizedModifiers || positions.empty() ) {
		return 0.0f;
	}

	const simd_float3 vel = detail::finiteVec3( velocityMps );
	const float speed = simd_length( vel );
	if ( speed <= cfg.smearVelocityThresholdMps ) {
		return 0.0f;
	}

	const simd_float3 dir = vel * ( 1.0f / speed );
	const float elongM = std::min( ( speed - cfg.smearVelocityThresholdMps ) * cfg.smearElongationPerMps,
								   cfg.smearMaxElongationM );
	const simd_float3 pivot = detail::finiteVec3( pivotPos );
	const float invRadius = 1.0f / std::max( detail::finiteOr( maxLocalRadiusM, 0.5f ), 0.01f );

	for ( simd_float3& p : positions ) {
		const simd_float3 cleanP = detail::finiteVec3( p, pivot );
		const simd_float3 rel = cleanP - pivot;
		const float along = simd_dot( rel, dir );
		if ( along < 0.0f ) {
			const float trailWeight = detail::clamp01( ( -along ) * invRadius );
			p = cleanP - dir * ( elongM * trailWeight );
		} else {
			const float leadWeight = detail::clamp01( along * invRadius );
			p = cleanP + dir * ( 0.15f * elongM * leadWeight );
		}
	}
	return elongM;
}

struct SteppedTimeResult {
	float quantizedTimeSec = 0.0f;
	uint32_t quantizedFrameIndex = 0u;
	uint32_t stepIndex = 0u;
	float intraStepPhase01 = 0.0f;
	bool valid = true;
};

[[nodiscard]] inline SteppedTimeResult
evaluateSteppedTime( float continuousTimeSec, float durationSec, bool looping, uint32_t holdFrames,
					 SteppedCurveMode curveMode, const NonHumanoidRiggingAndAnimConfig& cfg ) noexcept {
	SteppedTimeResult out{};
	const float safeT = std::max( detail::finiteOr( continuousTimeSec, 0.0f ), 0.0f );
	const float safeDur = std::max( detail::finiteOr( durationSec, 0.0f ), 0.0f );
	float t = safeT;
	if ( safeDur > 1.0e-6f ) {
		if ( looping ) {
			t = std::fmod( safeT, safeDur );
			if ( t < 0.0f ) {
				t += safeDur;
			}
		} else {
			t = std::clamp( safeT, 0.0f, safeDur );
		}
	}

	if ( !cfg.enableStylizedModifiers ) {
		out.quantizedTimeSec = t;
		out.quantizedFrameIndex = static_cast<uint32_t>( std::floor( t * cfg.steppedBaseFrameRateHz ) );
		out.stepIndex = out.quantizedFrameIndex;
		out.intraStepPhase01 = 0.0f;
		return out;
	}

	const uint32_t effHold = ( holdFrames == 0u ) ? std::max( cfg.steppedDefaultHoldFrames, 1u ) : holdFrames;
	const float fps = std::max( cfg.steppedBaseFrameRateHz, 1.0f );
	const float stepDurSec = static_cast<float>( effHold ) / fps;

	const double rawSteps =
		std::floor( ( static_cast<double>( t ) + 1.0e-6 ) / static_cast<double>( stepDurSec ) );
	const double clampedSteps =
		std::clamp( rawSteps, 0.0, static_cast<double>( std::numeric_limits<uint32_t>::max() / effHold ) );
	const uint32_t stepIdx = static_cast<uint32_t>( clampedSteps );
	const float baseStepTime = static_cast<float>( stepIdx ) * stepDurSec;
	const float intra = detail::clamp01( ( t - baseStepTime ) / stepDurSec );

	out.stepIndex = stepIdx;
	out.quantizedFrameIndex = stepIdx * effHold;
	out.intraStepPhase01 = intra;

	if ( curveMode == kSteppedCurveAnticipationHold && cfg.steppedAnticipationBias > 1.0e-4f ) {
		const float holdEnd = 1.0f - cfg.steppedAnticipationBias;
		if ( intra <= holdEnd ) {
			out.quantizedTimeSec = baseStepTime;
		} else {
			const float u = detail::clamp01( ( intra - holdEnd ) / cfg.steppedAnticipationBias );
			const float antic = ( u * u * u ) - 0.12f * std::sin( kCreaturePi * u ) * ( 1.0f - u );
			float curvedTime = baseStepTime + antic * stepDurSec;
			if ( safeDur > 1.0e-6f ) {
				curvedTime = std::clamp( curvedTime, 0.0f, safeDur );
			} else {
				curvedTime = std::max( curvedTime, 0.0f );
			}
			out.quantizedTimeSec = curvedTime;
		}
	} else {
		out.quantizedTimeSec = baseStepTime;
	}
	return out;
}

// 3. Vertex Animation Texture (VAT) Crowd Baker & Runtime Sampler (FP16)

struct VatCrowdAtlas {
	std::vector<VatClipHeaderGpu> clips{};
	std::vector<VatTexelFp16> texels{};

	void clear() noexcept {
		clips.clear();
		texels.clear();
	}
};

// Offline / load-time VAT FP16 baker. Returns clip index or UINT32_MAX on invalid inputs.
[[nodiscard]] inline uint32_t bakeVatClip( VatCrowdAtlas& atlas, uint32_t clipId, uint32_t frameCount,
										   uint32_t vertexCount, float frameRateHz, bool looping,
										   std::span<const simd_float3> frameMajorPositions,
										   std::span<const simd_float3> frameMajorNormals,
										   const NonHumanoidRiggingAndAnimConfig& cfg ) {
	if ( frameCount == 0u || vertexCount == 0u || atlas.clips.size() >= cfg.vatMaxClips ) {
		return std::numeric_limits<uint32_t>::max();
	}
	const uint64_t totalCount = static_cast<uint64_t>( frameCount ) * static_cast<uint64_t>( vertexCount );
	if ( frameMajorPositions.size() < totalCount || frameMajorNormals.size() < totalCount ) {
		return std::numeric_limits<uint32_t>::max();
	}
	if ( atlas.texels.size() + totalCount > std::numeric_limits<uint32_t>::max() ) {
		return std::numeric_limits<uint32_t>::max();
	}

	simd_float3 bMin{ std::numeric_limits<float>::infinity(), std::numeric_limits<float>::infinity(),
					  std::numeric_limits<float>::infinity() };
	simd_float3 bMax{ -std::numeric_limits<float>::infinity(), -std::numeric_limits<float>::infinity(),
					  -std::numeric_limits<float>::infinity() };

	for ( uint64_t i = 0u; i < totalCount; ++i ) {
		const simd_float3 p = detail::finiteVec3( frameMajorPositions[static_cast<size_t>( i )] );
		bMin.x = std::min( bMin.x, p.x );
		bMin.y = std::min( bMin.y, p.y );
		bMin.z = std::min( bMin.z, p.z );
		bMax.x = std::max( bMax.x, p.x );
		bMax.y = std::max( bMax.y, p.y );
		bMax.z = std::max( bMax.z, p.z );
	}
	const simd_float3 extent{
		std::max( bMax.x - bMin.x, 1.0e-4f ),
		std::max( bMax.y - bMin.y, 1.0e-4f ),
		std::max( bMax.z - bMin.z, 1.0e-4f ),
	};

	const float fps =
		( std::isfinite( frameRateHz ) && frameRateHz > 1.0e-3f ) ? frameRateHz : cfg.vatDefaultFrameRateHz;
	VatClipHeaderGpu header{};
	header.boundsMinX = bMin.x;
	header.boundsMinY = bMin.y;
	header.boundsMinZ = bMin.z;
	header.durationSec = static_cast<float>( frameCount ) / fps;
	header.boundsExtentX = extent.x;
	header.boundsExtentY = extent.y;
	header.boundsExtentZ = extent.z;
	header.frameRateHz = fps;
	header.vertexCount = vertexCount;
	header.frameCount = frameCount;
	header.texelOffset = static_cast<uint32_t>( atlas.texels.size() );
	header.flags = kVatClipFlagNormalizedBounds | ( looping ? kVatClipFlagLooping : kVatClipFlagNone );
	header.clipId = clipId;

	atlas.texels.reserve( atlas.texels.size() + static_cast<size_t>( totalCount ) );
	const float invEx = 1.0f / extent.x;
	const float invEy = 1.0f / extent.y;
	const float invEz = 1.0f / extent.z;

	for ( uint64_t i = 0u; i < totalCount; ++i ) {
		const simd_float3 p = detail::finiteVec3( frameMajorPositions[static_cast<size_t>( i )] );
		const simd_float3 n = detail::safeNormalize( frameMajorNormals[static_cast<size_t>( i )],
													 simd_float3{ 0.0f, 0.0f, 1.0f } );
		const float ux = detail::clamp01( ( p.x - bMin.x ) * invEx );
		const float uy = detail::clamp01( ( p.y - bMin.y ) * invEy );
		const float uz = detail::clamp01( ( p.z - bMin.z ) * invEz );
		atlas.texels.push_back( packVatTexelFp16( ux, uy, uz, n.x, n.y, n.z, 0u ) );
	}

	const uint32_t clipIdx = static_cast<uint32_t>( atlas.clips.size() );
	atlas.clips.push_back( header );
	return clipIdx;
}

// Zero-allocation runtime VAT crowd sampler (0 skeletal skinning overhead).
class VatCrowdSampler {
public:
	VatCrowdSampler() noexcept = default;

	VatCrowdSampler( std::span<const VatClipHeaderGpu> clips, std::span<const VatTexelFp16> texels ) noexcept
		: clips_( clips ), texels_( texels ) {}

	explicit VatCrowdSampler( const VatCrowdAtlas& atlas ) noexcept
		: clips_( atlas.clips ), texels_( atlas.texels ) {}

	[[nodiscard]] VatSampledVertex sampleVertex( uint32_t clipIndex, uint32_t vertexIndex, float timeSec,
												 bool looping,
												 const NonHumanoidRiggingAndAnimConfig& cfg ) const noexcept {
		VatSampledVertex empty{};
		if ( !cfg.enableVatCrowdSampler || clipIndex >= clips_.size() ) {
			return empty;
		}
		return sampleVatClipAtTime( clips_[clipIndex], texels_.data(), static_cast<uint32_t>( texels_.size() ),
									vertexIndex, timeSec, looping );
	}

	// Samples N crowd instances (10,000+) into caller output span with strictly zero heap allocations.
	[[nodiscard]] uint32_t sampleCrowdVertexBatch( std::span<const VatCrowdInstanceGpu> instances,
												   uint32_t vertexIndex,
												   std::span<VatSampledVertex> outWorldVertices,
												   const NonHumanoidRiggingAndAnimConfig& cfg ) const noexcept {
		if ( !cfg.enableVatCrowdSampler ) {
			return 0u;
		}
		const uint32_t count = static_cast<uint32_t>( std::min(
			{ instances.size(), outWorldVertices.size(), static_cast<size_t>( cfg.vatMaxInstances ) } ) );
		uint32_t sampled = 0u;
		for ( uint32_t i = 0u; i < count; ++i ) {
			const VatCrowdInstanceGpu& inst = instances[i];
			if ( ( inst.flags & kVatInstanceFlagActive ) == 0u || inst.clipIndex >= clips_.size() ) {
				outWorldVertices[i] = VatSampledVertex{};
				continue;
			}
			const bool loop = ( inst.flags & kVatInstanceFlagLooping ) != 0u;
			const float t =
				detail::finiteOr( inst.animTimeSec, 0.0f ) * detail::finiteOr( inst.playbackRate, 1.0f );
			VatSampledVertex local =
				sampleVatClipAtTime( clips_[inst.clipIndex], texels_.data(),
									 static_cast<uint32_t>( texels_.size() ), vertexIndex, t, loop );
			if ( local.valid <= 0.0f ) {
				outWorldVertices[i] = local;
				continue;
			}
			const float scale = std::max( detail::finiteOr( inst.uniformScale, 1.0f ), 1.0e-4f );
			const Quat4 rot =
				detail::quatNormalize( Quat4{ inst.rotQuatX, inst.rotQuatY, inst.rotQuatZ, inst.rotQuatW } );
			const simd_float3 wPos =
				detail::finiteVec3( simd_float3{ inst.worldPosX, inst.worldPosY, inst.worldPosZ } ) +
				detail::quatRotate( rot, simd_float3{ local.posX, local.posY, local.posZ } * scale );
			const simd_float3 wNorm = detail::safeNormalize(
				detail::quatRotate( rot, simd_float3{ local.normX, local.normY, local.normZ } ),
				simd_float3{ 0.0f, 0.0f, 1.0f } );

			local.posX = wPos.x;
			local.posY = wPos.y;
			local.posZ = wPos.z;
			local.normX = wNorm.x;
			local.normY = wNorm.y;
			local.normZ = wNorm.z;
			outWorldVertices[i] = local;
			++sampled;
		}
		return sampled;
	}

private:
	std::span<const VatClipHeaderGpu> clips_{};
	std::span<const VatTexelFp16> texels_{};
};

// 4. Procedural Secondary Spring-Damper Dynamics (Capes, Ears, Tails,
//    Hair Ribbons, Pouches, Antennae + Wind + Sphere/Capsule Self-Collision)

struct SecondaryChainParams {
	float stiffness = 140.0f;
	float damping = 14.0f;
	float gravityScale = 1.0f;
	float windDragScale = 1.0f;
	float maxBendAngleRad = 2.6f;
	bool enablePoseSpring = true;
	bool enableLengthConstraint = true;
};

struct SecondaryChainState {
	uint32_t nodeCount = 0u;
	std::array<simd_float3, kMaxSecondaryChainNodes> positions{};
	std::array<simd_float3, kMaxSecondaryChainNodes> velocities{};
	std::array<simd_float3, kMaxSecondaryChainNodes> restLocalOffsets{};
	std::array<float, kMaxSecondaryChainNodes> segmentLengths{};
	std::array<float, kMaxSecondaryChainNodes> nodeRadii{};
	std::array<float, kMaxSecondaryChainNodes> nodeMassesKg{};
	float maxConstraintLengthErrorM = 0.0f;
	float maxColliderPenetrationM = 0.0f;
	uint32_t collisionPushCount = 0u;
	bool valid = false;

	bool initChain( simd_float3 rootPos, Quat4 rootRot, std::span<const simd_float3> restOffsetsLocal,
					float defaultNodeRadiusM = 0.03f, float defaultNodeMassKg = 0.12f ) noexcept {
		if ( restOffsetsLocal.size() < 2u || restOffsetsLocal.size() > kMaxSecondaryChainNodes ) {
			nodeCount = 0u;
			maxConstraintLengthErrorM = 0.0f;
			maxColliderPenetrationM = 0.0f;
			collisionPushCount = 0u;
			valid = false;
			return false;
		}
		nodeCount = static_cast<uint32_t>( restOffsetsLocal.size() );
		const simd_float3 root = detail::finiteVec3( rootPos );
		const Quat4 rot = detail::quatNormalize( rootRot );
		const float defR = std::max( detail::finiteOr( defaultNodeRadiusM, 0.03f ), 0.0f );
		const float defM = std::max( detail::finiteOr( defaultNodeMassKg, 0.12f ), 1.0e-3f );

		for ( uint32_t i = 0u; i < nodeCount; ++i ) {
			restLocalOffsets[i] = detail::finiteVec3( restOffsetsLocal[i] );
			positions[i] = root + detail::quatRotate( rot, restLocalOffsets[i] - restLocalOffsets[0] );
			velocities[i] = simd_float3{ 0.0f, 0.0f, 0.0f };
			nodeRadii[i] = defR;
			nodeMassesKg[i] = defM;
			if ( i == 0u ) {
				segmentLengths[0] = 0.0f;
			} else {
				segmentLengths[i] =
					std::max( simd_length( restLocalOffsets[i] - restLocalOffsets[i - 1u] ), 1.0e-4f );
			}
		}
		maxConstraintLengthErrorM = 0.0f;
		maxColliderPenetrationM = 0.0f;
		collisionPushCount = 0u;
		valid = true;
		return true;
	}
};

// Constraint-clamped semi-implicit spring-damper integration (zero heap allocations).
inline void stepSecondaryChain( SecondaryChainState& state, const SecondaryChainParams& params,
								simd_float3 rootPos, Quat4 rootRot, simd_float3 windVelocityMps,
								std::span<const SecondaryColliderGpu> colliders, float dt,
								const NonHumanoidRiggingAndAnimConfig& cfg ) noexcept {
	if ( !cfg.enableSecondaryDynamics || state.nodeCount < 2u ) {
		return;
	}

	const uint32_t n = std::min( state.nodeCount, kMaxSecondaryChainNodes );
	const float totalDt = std::clamp( detail::finiteOr( dt, 0.0f ), 0.0f, 1.0f );
	if ( totalDt <= 1.0e-7f ) {
		return;
	}

	const uint32_t substeps = std::clamp(
		static_cast<uint32_t>( std::ceil( totalDt / std::max( cfg.secondaryMaxStepSec, 1.0e-4f ) ) ), 1u, 16u );
	const float h = totalDt / static_cast<float>( substeps );
	const float invH = 1.0f / h;

	const simd_float3 rootTarget = detail::finiteVec3( rootPos, state.positions[0] );
	const Quat4 rot = detail::quatNormalize( rootRot );
	const simd_float3 wind = detail::finiteVec3( windVelocityMps );

	const float stiffness =
		std::max( detail::finiteOr( params.stiffness, cfg.secondaryDefaultStiffness ), 0.0f );
	const float damping = std::max( detail::finiteOr( params.damping, cfg.secondaryDefaultDamping ), 0.0f );
	const float gravZ = -cfg.secondaryGravityMps2 * detail::finiteOr( params.gravityScale, 1.0f );
	const float windDrag =
		cfg.secondaryWindDragCoeff * std::max( detail::finiteOr( params.windDragScale, 1.0f ), 0.0f );
	const float maxVel = std::max( cfg.secondaryMaxVelocityMps, 0.1f );
	const float maxBend = std::clamp( detail::finiteOr( params.maxBendAngleRad, 2.6f ), 0.05f, kCreaturePi );
	const float cosMaxBend = std::cos( maxBend );
	const uint32_t colCount = std::min( static_cast<uint32_t>( colliders.size() ), kMaxSecondaryColliders );

	state.collisionPushCount = 0u;
	std::array<simd_float3, kMaxSecondaryChainNodes> prevSubPos{};

	auto resolveColliders = [&]( simd_float3& pos, simd_float3& vel, float nodeRadius,
								 uint32_t& pushCounter ) noexcept {
		for ( uint32_t c = 0u; c < colCount; ++c ) {
			const SecondaryColliderGpu& col = colliders[c];
			const float colR = std::max( detail::finiteOr( col.radius, 0.0f ), 0.0f );
			if ( colR <= 0.0f ) {
				continue;
			}
			const simd_float3 a = detail::finiteVec3( simd_float3{ col.ax, col.ay, col.az } );
			simd_float3 closest = a;
			if ( col.kind == kSecondaryColliderCapsule ) {
				const simd_float3 b = detail::finiteVec3( simd_float3{ col.bx, col.by, col.bz }, a );
				closest = detail::closestPointOnSegment( pos, a, b );
			}
			const float minDist = colR + nodeRadius;
			const simd_float3 diff = pos - closest;
			const float distSq = simd_length_squared( diff );
			if ( distSq < minDist * minDist ) {
				const simd_float3 normal = ( distSq > 1.0e-12f ) ? ( diff * ( 1.0f / std::sqrt( distSq ) ) )
																 : simd_float3{ 0.0f, 0.0f, 1.0f };
				pos = closest + normal * minDist;
				const float vn = simd_dot( vel, normal );
				if ( vn < 0.0f ) {
					vel = vel - normal * vn;
				}
				++pushCounter;
			}
		}
	};

	for ( uint32_t step = 0u; step < substeps; ++step ) {
		for ( uint32_t i = 0u; i < n; ++i ) {
			prevSubPos[i] = state.positions[i];
		}

		state.positions[0] = rootTarget;
		state.velocities[0] = simd_float3{ 0.0f, 0.0f, 0.0f };

		for ( uint32_t i = 1u; i < n; ++i ) {
			const float mass = std::max( state.nodeMassesKg[i], 1.0e-3f );
			const float invMass = 1.0f / mass;

			simd_float3 force{ 0.0f, 0.0f, mass * gravZ };
			if ( params.enablePoseSpring && stiffness > 0.0f ) {
				const simd_float3 restWorld =
					rootTarget +
					detail::quatRotate( rot, state.restLocalOffsets[i] - state.restLocalOffsets[0] );
				force = force + ( restWorld - state.positions[i] ) * stiffness;
			}
			if ( windDrag > 0.0f ) {
				const simd_float3 vRel = wind - state.velocities[i];
				const float vRelMag = std::min( simd_length( vRel ), maxVel );
				force = force + vRel * ( windDrag * ( 1.0f + 0.1f * vRelMag ) );
			}

			// Implicit damping denominator + implicit spring stability term prevents blowup at high stiffness.
			const float dampRate = ( damping + ( params.enablePoseSpring ? stiffness * h : 0.0f ) ) * invMass;
			simd_float3 vNew = ( state.velocities[i] + force * ( invMass * h ) ) / ( 1.0f + dampRate * h );
			const float vLen = simd_length( vNew );
			if ( vLen > maxVel ) {
				vNew = vNew * ( maxVel / vLen );
			}
			state.velocities[i] = vNew;
			state.positions[i] = state.positions[i] + vNew * h;
		}

		for ( uint32_t iter = 0u; iter < cfg.secondaryConstraintIterations; ++iter ) {
			state.positions[0] = rootTarget;
			for ( uint32_t i = 1u; i < n; ++i ) {
				if ( params.enableLengthConstraint ) {
					const simd_float3 fallbackDir = detail::safeNormalize(
						detail::quatRotate( rot, state.restLocalOffsets[i] - state.restLocalOffsets[i - 1u] ),
						simd_float3{ 0.0f, 0.0f, -1.0f } );
					simd_float3 dir =
						detail::safeNormalize( state.positions[i] - state.positions[i - 1u], fallbackDir );

					if ( i >= 2u && maxBend < kCreaturePi - 1.0e-3f ) {
						const simd_float3 parentDir = detail::safeNormalize(
							state.positions[i - 1u] - state.positions[i - 2u], fallbackDir );
						const float c = simd_dot( parentDir, dir );
						if ( c < cosMaxBend ) {
							const simd_float3 perp = dir - parentDir * c;
							const simd_float3 perpUnit =
								( simd_length_squared( perp ) > 1.0e-10f )
									? detail::safeNormalize( perp, detail::anyOrthogonalUnit( parentDir ) )
									: detail::anyOrthogonalUnit( parentDir );
							dir = parentDir * cosMaxBend + perpUnit * std::sin( maxBend );
						}
					}
					state.positions[i] = state.positions[i - 1u] + dir * state.segmentLengths[i];
				}
				resolveColliders( state.positions[i], state.velocities[i], state.nodeRadii[i],
								  state.collisionPushCount );
			}
		}

		// Final stretch clamp + non-penetration guarantee.
		for ( uint32_t i = 1u; i < n; ++i ) {
			if ( params.enableLengthConstraint ) {
				const simd_float3 seg = state.positions[i] - state.positions[i - 1u];
				const float segDist = simd_length( seg );
				const float maxAllow = state.segmentLengths[i] * cfg.secondaryMaxStretchRatio;
				if ( segDist > maxAllow && segDist > 1.0e-6f ) {
					state.positions[i] = state.positions[i - 1u] + seg * ( maxAllow / segDist );
				}
			}
			resolveColliders( state.positions[i], state.velocities[i], state.nodeRadii[i],
							  state.collisionPushCount );

			simd_float3 reconciledV = ( state.positions[i] - prevSubPos[i] ) * invH;
			const float rvLen = simd_length( reconciledV );
			if ( rvLen > maxVel ) {
				reconciledV = reconciledV * ( maxVel / rvLen );
			}
			state.velocities[i] = reconciledV;
		}
	}

	// Diagnostics: maximum length drift and maximum residual collider penetration.
	float maxLenErr = 0.0f;
	float maxPen = 0.0f;
	for ( uint32_t i = 1u; i < n; ++i ) {
		maxLenErr =
			std::max( maxLenErr, std::fabs( simd_length( state.positions[i] - state.positions[i - 1u] ) -
											state.segmentLengths[i] ) );
		for ( uint32_t c = 0u; c < colCount; ++c ) {
			const SecondaryColliderGpu& col = colliders[c];
			const float colR = std::max( detail::finiteOr( col.radius, 0.0f ), 0.0f );
			if ( colR <= 0.0f ) {
				continue;
			}
			const simd_float3 a = detail::finiteVec3( simd_float3{ col.ax, col.ay, col.az } );
			const simd_float3 closest =
				( col.kind == kSecondaryColliderCapsule )
					? detail::closestPointOnSegment(
						  state.positions[i], a,
						  detail::finiteVec3( simd_float3{ col.bx, col.by, col.bz }, a ) )
					: a;
			const float pen = ( colR + state.nodeRadii[i] ) - simd_length( state.positions[i] - closest );
			if ( pen > maxPen ) {
				maxPen = pen;
			}
		}
	}
	state.maxConstraintLengthErrorM = maxLenErr;
	state.maxColliderPenetrationM = maxPen;
}

} // namespace engine::rigging::creatures
