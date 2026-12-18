#pragma once

#include "Engine/Animation/AnimationRuntime.hpp"
#include "Engine/Core/AllCoreRuntime.hpp"
#include "Engine/Core/Config.hpp"
#include "Engine/Core/Effect.hpp"
#include "Engine/Core/Scene.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace engine::biomechanics {

using engine::animation::Quat;
using engine::animation::quatConj;
using engine::animation::quatFromAxisAngle;
using engine::animation::quatMul;
using engine::animation::quatNormalize;
using engine::animation::quatRotate;
using engine::core::V3;

// ============================================================================
// OrraMetal Frontier 240 Hz Hill-Thelen Musculotendon Solver, Analytical Bone
// Wrapping Obstacles, Exact Moment Arms & Synovial Joint Taxonomy
//
// Strictly opt-in composable (0 heap bytes when unattached), zero arbitrary
// hard caps (all capacities scale dynamically from mirrored JSON config),
// 0 steady-state heap allocations, and 100% bitwise deterministic 1T == 18T.
//
// Biomechanical literature anchors:
//   - Hill (1938), Thelen (2003), Millard et al. (2013): equilibrium fiber-
//     tendon dynamics, activation/deactivation kinetics, pennation thickness
//     conservation (l_f * sin(alpha) = l_opt * sin(alpha_0)), nonlinear toe
//     + linear tendon elasticity with exact analytical strain energy.
//   - Moltubakk et al. (2018): trained dancer calf architecture (55 mm medial
//     gastrocnemius fascicles, 207 mm Achilles tendon, 230 N/mm stiffness at
//     54 kg reference body mass scaling with (M / M_ref)^(1/3)).
//   - Betancourt Leon et al., Riem et al., Zheng et al., Bruno et al.:
//     whole-body regional muscle volumes, 17-segment thoracolumbar spine,
//     and separated unladen body mass vs. carried equipment/armor mass.
//   - Charlton & Johnson (2001) / Garner & Pandy (2000): closed-form geodesic
//     wrapping over anatomical Cylinders, Spheres, Ellipsoids & Retinacula.
// ============================================================================

inline constexpr float kBioPi = 3.14159265358979323846f;
inline constexpr float kBioTwoPi = 6.28318530717958647692f;
inline constexpr float kBioDegToRad = kBioPi / 180.0f;
inline constexpr float kBioRadToDeg = 180.0f / kBioPi;
inline constexpr float kBioCmToM = 0.01f;
inline constexpr float kBioMToCm = 100.0f;
inline constexpr uint32_t kInvalidBioIndex = 0xFFFFFFFFu;
inline constexpr float kMaxPennationRad = 1.4311699866f; // 82 deg geometric clamp

// ============================================================================
// Strict Mirrored Config Schema (`musculotendon_anatomy_config.json`)
// ============================================================================

struct MusculotendonAnatomyConfig {
	float simHz = 240.0f;
	uint32_t maxSubstepsPerFrame = 16u;
	uint32_t initialMuscleCapacity = 256u;
	uint32_t maxMuscles = 0u; // 0 = unbounded (no artificial hard ceiling)
	uint32_t initialWrapSurfaceCapacity = 64u;
	uint32_t initialSegmentCapacity = 128u;
	uint32_t initialJointCapacity = 128u;
	float muscleDensityKgM3 = 1060.0f;
	float tendonDensityKgM3 = 1120.0f;
	float specificTensionPa = 268000.0f;
	float tendonYoungsModulusGpa = 1.2f;
	float defaultTendonStrainAtF0 = 0.049f;
	float defaultActivationTauSec = 0.015f;
	float defaultDeactivationTauSec = 0.050f;
	float defaultMaxEccentricMultiplier = 1.40f;
	float defaultMaxContractionVelLoptS = 10.0f;
	float hillAfShape = 0.25f;
	float passiveKpe = 4.0f;
	float passiveStrain0 = 0.60f;
	float activeGamma = 0.45f;
	float tendonToeStrainFraction = 0.33f;
	float tendonToeK = 3.0f;
	float coContractionStiffnessGain = 1.0f;
	float achillesReferenceStiffnessNPerM = 180000.0f; // Generic adult baseline (~180 N/mm; dancer presets override)
	float referenceBodyMassKg = 70.0f;                 // Generic adult reference mass (70 kg)
	float gravityMS2 = 9.80665f;
	float momentArmFdEpsRad = 0.002f;
	uint32_t equilibriumNewtonIters = 6u;
	float stylizationForceGain = 1.0f;
	float stylizationBulgeGain = 1.0f;
	uint32_t parallelGrainSize = 16u;

	[[nodiscard]] static engine::core::ConfigResult<MusculotendonAnatomyConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		MusculotendonAnatomyConfig c{};
		c.simHz = r.requireFloat( "sim_hz", 30.0f, 4000.0f );
		c.maxSubstepsPerFrame = r.requireUintAtLeast( "max_substeps_per_frame", 1u );
		c.initialMuscleCapacity = r.requireUintAtLeast( "initial_muscle_capacity", 0u );
		c.maxMuscles = r.requireUintAtLeast( "max_muscles", 0u );
		c.initialWrapSurfaceCapacity = r.requireUintAtLeast( "initial_wrap_surface_capacity", 0u );
		c.initialSegmentCapacity = r.requireUintAtLeast( "initial_segment_capacity", 0u );
		c.initialJointCapacity = r.requireUintAtLeast( "initial_joint_capacity", 0u );
		c.muscleDensityKgM3 = r.requireFloat( "muscle_density_kg_m3", 500.0f, 2500.0f );
		c.tendonDensityKgM3 = r.requireFloat( "tendon_density_kg_m3", 500.0f, 2500.0f );
		c.specificTensionPa = r.requireFloat( "specific_tension_pa", 50000.0f, 1500000.0f );
		c.tendonYoungsModulusGpa = r.requireFloat( "tendon_youngs_modulus_gpa", 0.1f, 20.0f );
		c.defaultTendonStrainAtF0 = r.requireFloat( "default_tendon_strain_at_f0", 0.005f, 0.25f );
		c.defaultActivationTauSec = r.requireFloat( "default_activation_tau_sec", 0.002f, 0.5f );
		c.defaultDeactivationTauSec = r.requireFloat( "default_deactivation_tau_sec", 0.004f, 1.0f );
		c.defaultMaxEccentricMultiplier = r.requireFloat( "default_max_eccentric_multiplier", 1.05f, 2.5f );
		c.defaultMaxContractionVelLoptS = r.requireFloat( "default_max_contraction_vel_lopt_s", 1.0f, 40.0f );
		c.hillAfShape = r.requireFloat( "hill_af_shape", 0.05f, 2.0f );
		c.passiveKpe = r.requireFloat( "passive_kpe", 0.5f, 12.0f );
		c.passiveStrain0 = r.requireFloat( "passive_strain_0", 0.15f, 2.0f );
		c.activeGamma = r.requireFloat( "active_gamma", 0.10f, 2.0f );
		c.tendonToeStrainFraction = r.requireFloat( "tendon_toe_strain_fraction", 0.05f, 0.75f );
		c.tendonToeK = r.requireFloat( "tendon_toe_k", 0.25f, 10.0f );
		c.coContractionStiffnessGain = r.requireFloat( "co_contraction_stiffness_gain", 0.0f, 5.0f );
		c.achillesReferenceStiffnessNPerM =
			r.requireFloat( "achilles_reference_stiffness_n_per_m", 10000.0f, 2000000.0f );
		c.referenceBodyMassKg = r.requireFloat( "reference_body_mass_kg", 5.0f, 1000.0f );
		c.gravityMS2 = r.requireFloat( "gravity_m_s2", 0.0f, 50.0f );
		c.momentArmFdEpsRad = r.requireFloat( "moment_arm_fd_eps_rad", 1e-5f, 0.05f );
		c.equilibriumNewtonIters = r.requireUint( "equilibrium_newton_iters", 1u, 32u );
		c.stylizationForceGain = r.requireFloat( "stylization_force_gain", 0.1f, 10.0f );
		c.stylizationBulgeGain = r.requireFloat( "stylization_bulge_gain", 0.0f, 5.0f );
		c.parallelGrainSize = r.requireUintAtLeast( "parallel_grain_size", 1u );

		if ( r.ok() && c.defaultActivationTauSec > c.defaultDeactivationTauSec ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "default_activation_tau_sec",
					"activation tau must be <= deactivation tau" );
		}
		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<MusculotendonAnatomyConfig>( std::move( st ).error() );
		}
		return engine::core::configOk<MusculotendonAnatomyConfig>( c );
	}

	[[nodiscard]] static engine::core::ConfigResult<const MusculotendonAnatomyConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<MusculotendonAnatomyConfig>( "Biomechanics/MusculotendonAnatomy" );
	}
};

// ============================================================================
// Synovial Joint Taxonomy & Separated Body vs. Carried Mass Model
// ============================================================================

enum class SynovialJointKind : uint8_t {
	BallAndSocket = 0, // 3 DoF rotational (glenohumeral shoulder, acetabulofemoral hip)
	Hinge = 1,		   // 1 DoF rotational (humeroulnar elbow, interphalangeal, talocrural)
	Pivot = 2,		   // 1 DoF axial twist (atlantoaxial C1-C2, proximal radioulnar)
	Gliding = 3,	   // Plane translational / small coupled roll (intercarpal, acromioclavicular)
	Condyloid = 4,	   // 2 DoF biaxial (radiocarpal wrist, MCP knuckles, tibiofemoral knee)
	Saddle = 5,		   // 2 DoF reciprocal saddle (1st CMC thumb, sternoclavicular)
	Coupled = 6,	   // Multi-segment coupled chain (thoracic/lumbar vertebral facets)
};

[[nodiscard]] constexpr uint8_t synovialJointDofCount( SynovialJointKind kind ) noexcept {
	switch ( kind ) {
		case SynovialJointKind::BallAndSocket:
			return 3u;
		case SynovialJointKind::Hinge:
		case SynovialJointKind::Pivot:
			return 1u;
		case SynovialJointKind::Gliding:
		case SynovialJointKind::Condyloid:
		case SynovialJointKind::Saddle:
			return 2u;
		case SynovialJointKind::Coupled:
			return 3u;
	}
	return 1u;
}

[[nodiscard]] constexpr std::string_view synovialJointKindName( SynovialJointKind kind ) noexcept {
	switch ( kind ) {
		case SynovialJointKind::BallAndSocket:
			return "BallAndSocket";
		case SynovialJointKind::Hinge:
			return "Hinge";
		case SynovialJointKind::Pivot:
			return "Pivot";
		case SynovialJointKind::Gliding:
			return "Gliding";
		case SynovialJointKind::Condyloid:
			return "Condyloid";
		case SynovialJointKind::Saddle:
			return "Saddle";
		case SynovialJointKind::Coupled:
			return "Coupled";
	}
	return "Unknown";
}

enum class AnatomicalRegion : uint8_t {
	Trunk = 0,
	NeckHead = 1,
	ShoulderArm = 2,
	ForearmHand = 3,
	PelvisHip = 4,
	Thigh = 5,
	CalfAnkle = 6,
	FootDigit = 7,
};

struct SegmentPose {
	V3 posCm{ 0.f, 0.f, 0.f };
	Quat rot = Quat::identity();

	[[nodiscard]] V3 transformPoint( V3 localCm ) const noexcept { return posCm + quatRotate( rot, localCm ); }
	[[nodiscard]] V3 transformVector( V3 localVec ) const noexcept { return quatRotate( rot, localVec ); }
	[[nodiscard]] V3 inverseTransformPoint( V3 worldCm ) const noexcept {
		return quatRotate( quatConj( rot ), worldCm - posCm );
	}
	[[nodiscard]] V3 inverseTransformVector( V3 worldVec ) const noexcept {
		return quatRotate( quatConj( rot ), worldVec );
	}
};

struct BodySegmentDef {
	uint32_t segmentId = 0u;
	uint32_t parentSegment = kInvalidBioIndex;
	AnatomicalRegion region = AnatomicalRegion::Trunk;
	float segmentBodyMassKg = 1.0f; // Unladen anatomical tissue mass (enters muscle volume budgets)
	float carriedMassKg = 0.0f;		// External gear/armor/weapon mass (never alters tissue volume)
	V3 restOffsetLocalCm{ 0.f, 0.f, 0.f };
	V3 bodyComLocalCm{ 0.f, 0.f, 0.f };
	V3 carriedComLocalCm{ 0.f, 0.f, 0.f };
	V3 inertiaDiagKgM2{ 0.01f, 0.01f, 0.01f };
};

struct SynovialJointDef {
	uint32_t jointId = 0u;
	SynovialJointKind kind = SynovialJointKind::Hinge;
	uint32_t parentSegment = kInvalidBioIndex;
	uint32_t childSegment = 0u;
	V3 anchorInParentCm{ 0.f, 0.f, 0.f };
	V3 axisPrimary{ 0.f, 1.f, 0.f };
	V3 axisSecondary{ 1.f, 0.f, 0.f };
	V3 axisTertiary{ 0.f, 0.f, 1.f };
	float minPrimaryRad = -1.5707963f;
	float maxPrimaryRad = 1.5707963f;
	float minSecondaryRad = -0.5235988f;
	float maxSecondaryRad = 0.5235988f;
	float passiveStiffnessNmPerRad = 8.0f;
	float passiveDampingNmsPerRad = 0.8f;
	float flexionAxialAllowanceRatio = 0.0f; // e.g. knee axial twist grows with knee flexion
};

struct WholeBodyMassProperties {
	float unladenBodyMassKg = 0.f;
	float carriedMassKg = 0.f;
	float totalMovingMassKg = 0.f;
	V3 unladenComCm{ 0.f, 0.f, 0.f };
	V3 totalComCm{ 0.f, 0.f, 0.f };
	V3 comShiftCm{ 0.f, 0.f, 0.f };
};

struct JointTorqueAccum {
	float muscleTorquePrimaryNm = 0.f;
	float gravitationalTorquePrimaryNm = 0.f;
	float passiveLigamentTorqueNm = 0.f;
	float netTorquePrimaryNm = 0.f;
	float coContractionJointStiffnessNmPerRad = 0.f;
	V3 muscleTorqueWorldNm{ 0.f, 0.f, 0.f };
	V3 gravitationalTorqueWorldNm{ 0.f, 0.f, 0.f };

	[[nodiscard]] static bool bitwiseEqual( const JointTorqueAccum& a, const JointTorqueAccum& b ) noexcept {
		auto feq = []( float x, float y ) noexcept -> bool {
			return std::bit_cast<uint32_t>( x ) == std::bit_cast<uint32_t>( y );
		};
		auto veq = [&]( V3 x, V3 y ) noexcept -> bool {
			return feq( x.x, y.x ) && feq( x.y, y.y ) && feq( x.z, y.z );
		};
		return feq( a.muscleTorquePrimaryNm, b.muscleTorquePrimaryNm ) &&
			   feq( a.gravitationalTorquePrimaryNm, b.gravitationalTorquePrimaryNm ) &&
			   feq( a.passiveLigamentTorqueNm, b.passiveLigamentTorqueNm ) &&
			   feq( a.netTorquePrimaryNm, b.netTorquePrimaryNm ) &&
			   feq( a.coContractionJointStiffnessNmPerRad, b.coContractionJointStiffnessNmPerRad ) &&
			   veq( a.muscleTorqueWorldNm, b.muscleTorqueWorldNm ) &&
			   veq( a.gravitationalTorqueWorldNm, b.gravitationalTorqueWorldNm );
	}
};

// ============================================================================
// Analytical Bone Wrapping Obstacles (Cylinder, Sphere, Ellipsoid, Retinaculum)
// ============================================================================

enum class WrapSurfaceKind : uint8_t {
	None = 0,
	Cylinder = 1,
	Sphere = 2,
	Ellipsoid = 3,
	Retinaculum = 4, // Fibrous pulley ring / tunnel (e.g. ankle/wrist extensor retinaculum)
};

struct WrapSurfaceDef {
	WrapSurfaceKind kind = WrapSurfaceKind::None;
	uint32_t boneIndex = 0u;
	V3 localCenterCm{ 0.f, 0.f, 0.f };
	V3 localAxis{ 0.f, 1.f, 0.f };	 // Cylinder axis / retinaculum plane normal / ellipsoid Z
	V3 localRefDir{ 1.f, 0.f, 0.f }; // Anatomical wrap-side direction (e.g. anterior for patella)
	V3 radiiCm{ 3.0f, 3.0f, 3.0f };	 // x = radius for cylinder/sphere/retinaculum; (rx,ry,rz) ellipsoid
	float wrapSideBias = 1.0f;		 // +1 enforces wrapping on +localRefDir side, 0 = shortest arc
};

struct WrapSurfaceWorld {
	WrapSurfaceKind kind = WrapSurfaceKind::None;
	V3 centerCm{ 0.f, 0.f, 0.f };
	V3 axisX{ 1.f, 0.f, 0.f }; // Orthonormal basis in world space (axisX aligned with refDir)
	V3 axisY{ 0.f, 1.f, 0.f };
	V3 axisZ{ 0.f, 0.f, 1.f }; // Cylinder axis / retinaculum normal
	V3 radiiCm{ 3.0f, 3.0f, 3.0f };
	float wrapSideBias = 1.0f;
};

struct ViaPointDef {
	uint32_t boneIndex = 0u;
	V3 localPosCm{ 0.f, 0.f, 0.f };
};

// ============================================================================
// Hill-Thelen Analytical Math Primitives (Zero-Alloc, C1-Smooth, Unconditional)
// ============================================================================

namespace detail {

[[nodiscard]] inline V3 safeNormalize3( V3 v, V3 fallback ) noexcept {
	const float l2 = simd_dot( v, v );
	if ( l2 <= 1e-12f || !std::isfinite( l2 ) ) {
		return fallback;
	}
	return v * ( 1.0f / std::sqrt( l2 ) );
}

[[nodiscard]] inline WrapSurfaceWorld makeWrapSurfaceWorld( const WrapSurfaceDef& def,
															const SegmentPose& pose ) noexcept {
	WrapSurfaceWorld w{};
	w.kind = def.kind;
	w.centerCm = pose.transformPoint( def.localCenterCm );
	w.axisZ = safeNormalize3( pose.transformVector( def.localAxis ), V3{ 0.f, 0.f, 1.f } );
	const V3 refWorld = safeNormalize3( pose.transformVector( def.localRefDir ), V3{ 1.f, 0.f, 0.f } );
	V3 xOrtho = refWorld - w.axisZ * simd_dot( refWorld, w.axisZ );
	if ( simd_dot( xOrtho, xOrtho ) <= 1e-8f ) {
		const V3 helper = ( std::fabs( w.axisZ.x ) < 0.9f ) ? V3{ 1.f, 0.f, 0.f } : V3{ 0.f, 1.f, 0.f };
		xOrtho = helper - w.axisZ * simd_dot( helper, w.axisZ );
	}
	w.axisX = safeNormalize3( xOrtho, V3{ 1.f, 0.f, 0.f } );
	w.axisY = safeNormalize3( simd_cross( w.axisZ, w.axisX ), V3{ 0.f, 1.f, 0.f } );
	w.radiiCm = V3{ std::max( 0.05f, def.radiiCm.x ), std::max( 0.05f, def.radiiCm.y ),
					std::max( 0.05f, def.radiiCm.z ) };
	w.wrapSideBias = def.wrapSideBias;
	return w;
}

[[nodiscard]] inline V3 worldToWrapLocal( const WrapSurfaceWorld& w, V3 pWorld ) noexcept {
	const V3 d = pWorld - w.centerCm;
	return V3{ simd_dot( d, w.axisX ), simd_dot( d, w.axisY ), simd_dot( d, w.axisZ ) };
}

[[nodiscard]] inline V3 wrapLocalToWorld( const WrapSurfaceWorld& w, V3 pLocal ) noexcept {
	return w.centerCm + w.axisX * pLocal.x + w.axisY * pLocal.y + w.axisZ * pLocal.z;
}

struct TendonCurveConstants {
	float eps0T = 0.049f;
	float epsToe = 0.01617f;
	float fToe = 0.333f;
	float kToe = 3.0f;
	float invExpKMinus1 = 0.052396f;
	float kLin = 28.0f;
	float eToeNormalized = 0.002f; // Integral of f_T from 0 to epsToe
};

[[nodiscard]] inline TendonCurveConstants bakeTendonCurve( float eps0T, float toeFrac, float kToe ) noexcept {
	TendonCurveConstants tc{};
	tc.eps0T = std::max( 1e-4f, eps0T );
	const float rho = std::clamp( toeFrac, 0.05f, 0.75f );
	tc.epsToe = rho * tc.eps0T;
	tc.kToe = std::clamp( kToe, 0.25f, 10.0f );
	const float expK = std::exp( tc.kToe );
	tc.invExpKMinus1 = 1.0f / std::max( 1e-6f, expK - 1.0f );
	// Continuity at epsToe: f_T(epsToe) + f'_T(epsToe) * (eps0T - epsToe) = 1.0
	const float slopeFactor = ( ( 1.0f - rho ) / rho ) * ( tc.kToe * expK * tc.invExpKMinus1 );
	tc.fToe = 1.0f / ( 1.0f + slopeFactor );
	tc.kLin = tc.fToe * ( tc.kToe * expK * tc.invExpKMinus1 ) / tc.epsToe;
	tc.eToeNormalized = tc.fToe * tc.invExpKMinus1 * ( ( tc.epsToe / tc.kToe ) * ( expK - 1.0f ) - tc.epsToe );
	return tc;
}

} // namespace detail

// Constant-thickness pennation angle: l_f * sin(alpha) = l_opt * sin(alpha_0).
inline void evalPennationCosSin( float fiberLengthM, float optFiberLengthM, float pennationAtOptRad,
								 float& outAlphaRad, float& outCosA, float& outSinA ) noexcept {
	const float h = optFiberLengthM * std::sin( std::clamp( pennationAtOptRad, 0.0f, kMaxPennationRad ) );
	if ( h <= 1e-7f ) {
		outAlphaRad = 0.0f;
		outCosA = 1.0f;
		outSinA = 0.0f;
		return;
	}
	const float sinMax = std::sin( kMaxPennationRad );
	const float s = std::clamp( h / std::max( fiberLengthM, 1e-5f ), 0.0f, sinMax );
	outSinA = s;
	outCosA = std::sqrt( std::max( 1e-6f, 1.0f - s * s ) );
	outAlphaRad = std::asin( s );
}

// Active Gaussian force-length curve f_L(l_tilde): peaks at 1.0 when l_tilde == 1.0.
[[nodiscard]] inline float evalActiveForceLength( float normLf, float gamma ) noexcept {
	const float d = normLf - 1.0f;
	const float g = std::max( 0.05f, gamma );
	return std::exp( -( d * d ) / g );
}

// Passive exponential fiber force-length curve f_PE(l_tilde) and analytical derivative df_PE/dl_tilde.
inline void evalPassiveForceLength( float normLf, float kPe, float e0M, float& outFpe,
									float& outDFpeDl ) noexcept {
	if ( normLf <= 1.0f ) {
		outFpe = 0.0f;
		outDFpeDl = 0.0f;
		return;
	}
	const float denom = std::max( 0.05f, e0M );
	const float invExpMinus1 = 1.0f / std::max( 1e-6f, std::exp( kPe ) - 1.0f );
	const float arg = std::min( 12.0f, kPe * ( normLf - 1.0f ) / denom );
	const float ex = std::exp( arg );
	outFpe = ( ex - 1.0f ) * invExpMinus1;
	outDFpeDl = ( kPe / denom ) * ex * invExpMinus1;
}

// C1-smooth concentric (Hill hyperbola) + eccentric (Thelen hyperbola) force-velocity curve & derivative.
// normVf < 0: concentric shortening; normVf == 0: isometric (f_V = 1); normVf > 0: eccentric lengthening.
inline void evalForceVelocity( float normVf, float aF, float fMaxEcc, float& outFv, float& outDFvDv ) noexcept {
	const float af = std::max( 0.05f, aF );
	const float fLen = std::max( 1.05f, fMaxEcc );
	const float slope0 = 1.0f + ( 1.0f / af );
	if ( normVf <= 0.0f ) {
		if ( normVf <= -0.999f ) {
			// Smooth asymptotic floor at maximal shortening velocity (keeps derivative positive for Newton).
			outFv = 0.0f;
			outDFvDv = 0.02f;
			return;
		}
		const float denom = 1.0f - normVf / af;
		outFv = ( 1.0f + normVf ) / denom;
		outDFvDv = slope0 / ( denom * denom );
	} else {
		const float cEcc = ( fLen - 1.0f ) / slope0;
		const float denom = normVf + cEcc;
		outFv = 1.0f + ( fLen - 1.0f ) * ( normVf / denom );
		outDFvDv = ( fLen - 1.0f ) * cEcc / ( denom * denom );
	}
}

// C1-smooth nonlinear tendon force-strain curve, tangent stiffness (N/m) & exact analytical elastic energy (J).
inline void evalTendonForceAndEnergy( float strain, float peakForceN, float slackLenM,
									  const detail::TendonCurveConstants& tc, float& outForceN,
									  float& outStiffnessNPerM, float& outEnergyJ ) noexcept {
	if ( strain <= 0.0f || slackLenM <= 1e-6f ) {
		outForceN = 0.0f;
		outStiffnessNPerM = 0.0f;
		outEnergyJ = 0.0f;
		return;
	}
	const float f0 = std::max( 0.0f, peakForceN );
	if ( strain <= tc.epsToe ) {
		const float ratio = strain / tc.epsToe;
		const float ex = std::exp( tc.kToe * ratio );
		const float fNorm = tc.fToe * ( ex - 1.0f ) * tc.invExpKMinus1;
		const float dfDeps = tc.fToe * ( tc.kToe / tc.epsToe ) * ex * tc.invExpKMinus1;
		const float eNorm = tc.fToe * tc.invExpKMinus1 * ( ( tc.epsToe / tc.kToe ) * ( ex - 1.0f ) - strain );
		outForceN = f0 * fNorm;
		outStiffnessNPerM = ( f0 * dfDeps ) / slackLenM;
		outEnergyJ = f0 * slackLenM * std::max( 0.0f, eNorm );
	} else {
		const float de = strain - tc.epsToe;
		const float fNorm = tc.fToe + tc.kLin * de;
		const float eNorm = tc.eToeNormalized + tc.fToe * de + 0.5f * tc.kLin * de * de;
		outForceN = f0 * fNorm;
		outStiffnessNPerM = ( f0 * tc.kLin ) / slackLenM;
		outEnergyJ = f0 * slackLenM * std::max( 0.0f, eNorm );
	}
}

// ============================================================================
// Closed-Form Analytical Geodesic Bone Wrapping Solver
// Supports Cylinder (exact helical geodesic), Sphere (exact great-circle),
// Ellipsoid (scaled tangent + geodesic arc refinement) & Retinaculum (pulley).
// ============================================================================

struct WrapPathResult {
	float pathLengthCm = 0.0f;
	float straightLengthCm = 0.0f;
	float arcLengthCm = 0.0f;
	V3 tangentStartCm{ 0.f, 0.f, 0.f };
	V3 tangentEndCm{ 0.f, 0.f, 0.f };
	bool wrapped = false;
};

[[nodiscard]] inline WrapPathResult solveWrappedPathSegment( V3 pWorldCm, V3 sWorldCm,
															 const WrapSurfaceWorld& w ) noexcept {
	WrapPathResult res{};
	const V3 chord = sWorldCm - pWorldCm;
	res.straightLengthCm = simd_length( chord );
	res.pathLengthCm = res.straightLengthCm;
	res.tangentStartCm = pWorldCm;
	res.tangentEndCm = sWorldCm;
	res.wrapped = false;

	if ( w.kind == WrapSurfaceKind::None || res.straightLengthCm <= 1e-5f ) {
		return res;
	}

	const V3 pL = detail::worldToWrapLocal( w, pWorldCm );
	const V3 sL = detail::worldToWrapLocal( w, sWorldCm );

	if ( w.kind == WrapSurfaceKind::Retinaculum ) {
		// Fibrous pulley ring in local XY plane (z == 0) of aperture radius R.
		// Forces tendon to thread cleanly through the retinacular tunnel without bowstringing!
		const float R = w.radiiCm.x;
		const float dz = sL.z - pL.z;
		const float tPlane = ( std::fabs( dz ) > 1e-5f ) ? std::clamp( -pL.z / dz, 0.0f, 1.0f ) : 0.5f;
		V3 crossPt = pL + ( sL - pL ) * tPlane;
		crossPt.z = 0.0f;
		const float r2 = crossPt.x * crossPt.x + crossPt.y * crossPt.y;
		if ( r2 > R * R ) {
			const float invR = R / std::sqrt( r2 );
			crossPt.x *= invR;
			crossPt.y *= invR;
			const V3 pulleyWorld = detail::wrapLocalToWorld( w, crossPt );
			const float l1 = simd_length( pulleyWorld - pWorldCm );
			const float l2 = simd_length( sWorldCm - pulleyWorld );
			res.pathLengthCm = l1 + l2;
			res.arcLengthCm = 0.0f;
			res.tangentStartCm = pulleyWorld;
			res.tangentEndCm = pulleyWorld;
			res.wrapped = true;
		}
		return res;
	}

	if ( w.kind == WrapSurfaceKind::Sphere ) {
		const float R = w.radiiCm.x;
		V3 pEff = pL;
		V3 sEff = sL;
		float rP = simd_length( pEff );
		float rS = simd_length( sEff );
		if ( rP < R * 1.0005f ) {
			pEff = detail::safeNormalize3( pEff, V3{ 1.f, 0.f, 0.f } ) * ( R * 1.0005f );
			rP = R * 1.0005f;
		}
		if ( rS < R * 1.0005f ) {
			sEff = detail::safeNormalize3( sEff, V3{ 0.f, 1.f, 0.f } ) * ( R * 1.0005f );
			rS = R * 1.0005f;
		}
		const V3 d = sEff - pEff;
		const float dLen2 = simd_dot( d, d );
		const float tClosest =
			( dLen2 > 1e-10f ) ? std::clamp( -simd_dot( pEff, d ) / dLen2, 0.0f, 1.0f ) : 0.0f;
		const V3 closest = pEff + d * tClosest;
		const bool forceSideWrap = ( w.wrapSideBias > 0.5f && closest.x < R &&
									 ( pEff.x > 0.f || sEff.x > 0.f ) && simd_length( closest ) < R );
		if ( simd_length( closest ) >= R && !forceSideWrap ) {
			return res;
		}

		const V3 uP = pEff * ( 1.0f / rP );
		const V3 uS = sEff * ( 1.0f / rS );
		const float cosTheta = std::clamp( simd_dot( uP, uS ), -1.0f, 1.0f );
		const float theta = std::acos( cosTheta );
		const float alphaP = std::acos( std::clamp( R / rP, -1.0f, 1.0f ) );
		const float alphaS = std::acos( std::clamp( R / rS, -1.0f, 1.0f ) );
		const float arcAngle = theta - alphaP - alphaS;
		if ( arcAngle <= 1e-5f ) {
			return res;
		}

		V3 planeN = simd_cross( uP, uS );
		if ( simd_dot( planeN, planeN ) <= 1e-10f ) {
			// Nearly antipodal points: choose great-circle plane favoring +X anatomical wrap side.
			planeN = simd_cross( uP, V3{ 1.f, 0.f, 0.f } );
			if ( simd_dot( planeN, planeN ) <= 1e-10f ) {
				planeN = simd_cross( uP, V3{ 0.f, 1.f, 0.f } );
			}
		}
		planeN = detail::safeNormalize3( planeN, V3{ 0.f, 0.f, 1.f } );
		const V3 e1 = uP;
		const V3 e2 = detail::safeNormalize3( simd_cross( planeN, e1 ), V3{ 0.f, 1.f, 0.f } );
		const V3 q1L = ( e1 * std::cos( alphaP ) + e2 * std::sin( alphaP ) ) * R;
		const float phi2 = alphaP + arcAngle;
		const V3 q2L = ( e1 * std::cos( phi2 ) + e2 * std::sin( phi2 ) ) * R;

		const float lp = std::sqrt( std::max( 0.0f, rP * rP - R * R ) );
		const float ls = std::sqrt( std::max( 0.0f, rS * rS - R * R ) );
		const float arc = R * arcAngle;

		res.pathLengthCm = lp + arc + ls;
		res.arcLengthCm = arc;
		res.tangentStartCm = detail::wrapLocalToWorld( w, q1L );
		res.tangentEndCm = detail::wrapLocalToWorld( w, q2L );
		res.wrapped = true;
		return res;
	}

	if ( w.kind == WrapSurfaceKind::Cylinder ) {
		// Exact analytical helical geodesic on right circular cylinder of radius R around local Z!
		const float R = w.radiiCm.x;
		float px = pL.x;
		float py = pL.y;
		float sx = sL.x;
		float sy = sL.y;
		float rP = std::hypot( px, py );
		float rS = std::hypot( sx, sy );
		if ( rP < R * 1.0005f ) {
			const float scale = ( rP > 1e-6f ) ? ( R * 1.0005f / rP ) : 0.0f;
			px = ( rP > 1e-6f ) ? ( px * scale ) : ( R * 1.0005f );
			py = ( rP > 1e-6f ) ? ( py * scale ) : 0.0f;
			rP = R * 1.0005f;
		}
		if ( rS < R * 1.0005f ) {
			const float scale = ( rS > 1e-6f ) ? ( R * 1.0005f / rS ) : 0.0f;
			sx = ( rS > 1e-6f ) ? ( sx * scale ) : ( R * 1.0005f );
			sy = ( rS > 1e-6f ) ? ( sy * scale ) : 0.0f;
			rS = R * 1.0005f;
		}

		// 2D closest point from origin to segment (p2D -> s2D)
		const float dx = sx - px;
		const float dy = sy - py;
		const float d2 = dx * dx + dy * dy;
		const float t2 = ( d2 > 1e-10f ) ? std::clamp( -( px * dx + py * dy ) / d2, 0.0f, 1.0f ) : 0.0f;
		const float cx = px + dx * t2;
		const float cy = py + dy * t2;
		const float cDist = std::hypot( cx, cy );

		const float angP = std::atan2( py, px );
		const float angS = std::atan2( sy, sx );
		const float alphaP = std::acos( std::clamp( R / rP, -1.0f, 1.0f ) );
		const float alphaS = std::acos( std::clamp( R / rS, -1.0f, 1.0f ) );

		// Evaluate both CCW (+1) and CW (-1) tangent wrap arcs on circle; pick anatomically valid wrap!
		auto evalArcDir = [&]( float dirSign, float& outArc, float& outQ1Ang, float& outQ2Ang,
							   float& outMidX ) noexcept {
			// Tangent departure angle from P along dirSign (+1 = CCW, -1 = CW):
			// Moving from P in dirSign around circle meets circle at angP + dirSign * alphaP.
			const float q1Ang = angP + dirSign * alphaP;
			const float q2Ang = angS - dirSign * alphaS;
			float delta = ( q2Ang - q1Ang ) * dirSign;
			while ( delta < 0.0f ) {
				delta += kBioTwoPi;
			}
			while ( delta >= kBioTwoPi ) {
				delta -= kBioTwoPi;
			}
			const float midAng = q1Ang + dirSign * ( 0.5f * delta );
			outArc = delta;
			outQ1Ang = q1Ang;
			outQ2Ang = q2Ang;
			outMidX = std::cos( midAng ); // +1 = on +localRefDir (+X) side of bone
		};

		float arcCcw = 0.f, q1Ccw = 0.f, q2Ccw = 0.f, midXCcw = 0.f;
		float arcCw = 0.f, q1Cw = 0.f, q2Cw = 0.f, midXCw = 0.f;
		evalArcDir( 1.0f, arcCcw, q1Ccw, q2Ccw, midXCcw );
		evalArcDir( -1.0f, arcCw, q1Cw, q2Cw, midXCw );

		const bool intersectsCircle = ( cDist < R );
		// When side-biased (+1 = anatomical +X side, -1 = -X side), any chord whose closest
		// point lies strictly interior and behind the anatomical tangent plane (cx < R for +X)
		// must remain wrapped on the anatomical side rather than snapping through the bone!
		const bool chordBehindPosX = ( w.wrapSideBias > 0.5f && t2 > 1e-4f && t2 < 0.9999f && cx < R );
		const bool chordBehindNegX = ( w.wrapSideBias < -0.5f && t2 > 1e-4f && t2 < 0.9999f && cx > -R );
		if ( !intersectsCircle && !chordBehindPosX && !chordBehindNegX ) {
			return res;
		}

		auto arcCoversAngle = []( float startAng, float delta, float dirSign,
								  float targetAng ) noexcept -> bool {
			float rel = ( targetAng - startAng ) * dirSign;
			while ( rel < 0.0f ) {
				rel += kBioTwoPi;
			}
			while ( rel >= kBioTwoPi ) {
				rel -= kBioTwoPi;
			}
			return rel <= delta + 1e-5f;
		};

		bool pickCcw = ( arcCcw <= arcCw );
		if ( w.wrapSideBias > 0.5f ) {
			const bool ccwPosX = arcCoversAngle( q1Ccw, arcCcw, 1.0f, 0.0f );
			const bool cwPosX = arcCoversAngle( q1Cw, arcCw, -1.0f, 0.0f );
			if ( ccwPosX && !cwPosX ) {
				pickCcw = true;
			} else if ( cwPosX && !ccwPosX ) {
				pickCcw = false;
			} else if ( midXCcw > 0.0f && midXCw <= 0.0f ) {
				pickCcw = true;
			} else if ( midXCw > 0.0f && midXCcw <= 0.0f ) {
				pickCcw = false;
			}
		} else if ( w.wrapSideBias < -0.5f ) {
			const bool ccwNegX = arcCoversAngle( q1Ccw, arcCcw, 1.0f, kBioPi );
			const bool cwNegX = arcCoversAngle( q1Cw, arcCw, -1.0f, kBioPi );
			if ( ccwNegX && !cwNegX ) {
				pickCcw = true;
			} else if ( cwNegX && !ccwNegX ) {
				pickCcw = false;
			} else if ( midXCcw < 0.0f && midXCw >= 0.0f ) {
				pickCcw = true;
			} else if ( midXCw < 0.0f && midXCcw >= 0.0f ) {
				pickCcw = false;
			}
		}

		const float arcAngle = pickCcw ? arcCcw : arcCw;
		if ( arcAngle <= 1e-5f || arcAngle >= ( kBioTwoPi - 1e-4f ) ) {
			return res;
		}

		const float q1Ang = pickCcw ? q1Ccw : q1Cw;
		const float q2Ang = pickCcw ? q2Ccw : q2Cw;
		const float dP = std::sqrt( std::max( 0.0f, rP * rP - R * R ) );
		const float dS = std::sqrt( std::max( 0.0f, rS * rS - R * R ) );
		const float arc2D = R * arcAngle;
		const float total2D = dP + arc2D + dS;
		const float dz = sL.z - pL.z;
		const float invTotal2D = 1.0f / std::max( 1e-6f, total2D );

		const V3 q1L{ R * std::cos( q1Ang ), R * std::sin( q1Ang ), pL.z + dz * ( dP * invTotal2D ) };
		const V3 q2L{ R * std::cos( q2Ang ), R * std::sin( q2Ang ),
					  pL.z + dz * ( ( dP + arc2D ) * invTotal2D ) };

		const float helicalScale = std::hypot( total2D, dz ) * invTotal2D;
		res.pathLengthCm = std::hypot( total2D, dz );
		res.arcLengthCm = arc2D * helicalScale;
		res.tangentStartCm = detail::wrapLocalToWorld( w, q1L );
		res.tangentEndCm = detail::wrapLocalToWorld( w, q2L );
		res.wrapped = true;
		return res;
	}

	// Ellipsoid wrapping: exact unit-sphere tangent mapping in scaled space + 8-segment geodesic arc on
	// ellipsoid.
	const V3 invR{ 1.0f / w.radiiCm.x, 1.0f / w.radiiCm.y, 1.0f / w.radiiCm.z };
	V3 pU = pL * invR;
	V3 sU = sL * invR;
	float rPu = simd_length( pU );
	float rSu = simd_length( sU );
	if ( rPu < 1.0005f ) {
		pU = detail::safeNormalize3( pU, V3{ 1.f, 0.f, 0.f } ) * 1.0005f;
		rPu = 1.0005f;
	}
	if ( rSu < 1.0005f ) {
		sU = detail::safeNormalize3( sU, V3{ 0.f, 1.f, 0.f } ) * 1.0005f;
		rSu = 1.0005f;
	}
	const V3 dU = sU - pU;
	const float dU2 = simd_dot( dU, dU );
	const float tU = ( dU2 > 1e-10f ) ? std::clamp( -simd_dot( pU, dU ) / dU2, 0.0f, 1.0f ) : 0.0f;
	const V3 cU = pU + dU * tU;
	if ( simd_length( cU ) >= 1.0f ) {
		return res;
	}

	const V3 uP = pU * ( 1.0f / rPu );
	const V3 uS = sU * ( 1.0f / rSu );
	const float theta = std::acos( std::clamp( simd_dot( uP, uS ), -1.0f, 1.0f ) );
	const float alphaP = std::acos( std::clamp( 1.0f / rPu, -1.0f, 1.0f ) );
	const float alphaS = std::acos( std::clamp( 1.0f / rSu, -1.0f, 1.0f ) );
	const float arcAngle = theta - alphaP - alphaS;
	if ( arcAngle <= 1e-5f ) {
		return res;
	}

	V3 planeN = simd_cross( uP, uS );
	if ( simd_dot( planeN, planeN ) <= 1e-10f ) {
		planeN = simd_cross( uP, V3{ 1.f, 0.f, 0.f } );
	}
	planeN = detail::safeNormalize3( planeN, V3{ 0.f, 0.f, 1.f } );
	const V3 e1 = uP;
	const V3 e2 = detail::safeNormalize3( simd_cross( planeN, e1 ), V3{ 0.f, 1.f, 0.f } );

	constexpr uint32_t kArcSamples = 8u;
	V3 prevPt = ( e1 * std::cos( alphaP ) + e2 * std::sin( alphaP ) ) * w.radiiCm;
	const V3 q1L = prevPt;
	float arcLen = 0.0f;
	for ( uint32_t k = 1u; k <= kArcSamples; ++k ) {
		const float frac = float( k ) / float( kArcSamples );
		const float ang = alphaP + frac * arcAngle;
		const V3 curPt = ( e1 * std::cos( ang ) + e2 * std::sin( ang ) ) * w.radiiCm;
		arcLen += simd_length( curPt - prevPt );
		prevPt = curPt;
	}
	const V3 q2L = prevPt;
	const float lp = simd_length( q1L - pL );
	const float ls = simd_length( sL - q2L );

	res.pathLengthCm = lp + arcLen + ls;
	res.arcLengthCm = arcLen;
	res.tangentStartCm = detail::wrapLocalToWorld( w, q1L );
	res.tangentEndCm = detail::wrapLocalToWorld( w, q2L );
	res.wrapped = true;
	return res;
}

// ============================================================================
// Per-Muscle & Per-Tendon Definition and Live Physical State
// ============================================================================

struct MusculotendonDef {
	uint32_t compartmentId = 0u;
	uint32_t lineOfPullId = 0u;
	AnatomicalRegion region = AnatomicalRegion::Trunk;
	uint32_t originBone = 0u;
	uint32_t insertionBone = 0u;
	V3 originLocalCm{ 0.f, 0.f, 0.f };
	V3 insertionLocalCm{ 0.f, 0.f, 0.f };
	uint32_t viaPointOffset = 0u;
	uint32_t viaPointCount = 0u;
	uint32_t wrapSurfaceOffset = 0u;
	uint32_t wrapSurfaceCount = 0u;
	uint32_t primaryJointIndex = kInvalidBioIndex;
	uint32_t antagonistMuscleIndex = kInvalidBioIndex;

	// Peer-reviewed architectural parameters (SI units)
	float volumeM3 = 1.5e-4f;
	float optimalFiberLengthM = 0.085f;
	float tendonSlackLengthM = 0.140f;
	float pennationAtOptRad = 0.1745329f; // ~10 deg
	float peakIsometricForceN = 450.0f;
	float tendonStiffnessNPerM = 0.0f; // > 0 overrides secant stiffness (e.g. Achilles 230,000 N/m)
	float tendonStrainAtF0 = 0.049f;
	float activationTauSec = 0.015f;
	float deactivationTauSec = 0.050f;
	float maxContractionVelLoptS = 10.0f;
	float maxEccentricMultiplier = 1.40f;
	float muscleMassKg = 0.15f;
	float tendonMassKg = 0.01f;
	float dampingRatioZeta = 0.22f;

	// Surface/GPU coupling geometry parameters
	float restBellyRadiusCm = 2.2f;
	float tendonDistalFraction = 0.35f;
	float tissueCompliance01 = 0.75f;
	bool isTendonProminent = false;

	// Precomputed immutable curve constants (baked once on registration -> 0 hot-path work!)
	float pennationWidthM = 0.0f;
	float fiberDampingNsPerM = 0.0f;
	detail::TendonCurveConstants tendonCurve{};

	void bakeDerivedConstants( const MusculotendonAnatomyConfig& cfg ) noexcept {
		optimalFiberLengthM = std::max( 0.005f, optimalFiberLengthM );
		tendonSlackLengthM = std::max( 0.005f, tendonSlackLengthM );
		pennationAtOptRad = std::clamp( pennationAtOptRad, 0.0f, kMaxPennationRad );
		pennationWidthM = optimalFiberLengthM * std::sin( pennationAtOptRad );

		// Partition volume into contractile & tendon cross-sections when peak force not explicitly set.
		if ( peakIsometricForceN <= 0.0f && volumeM3 > 0.0f ) {
			const float eTendonPa = cfg.tendonYoungsModulusGpa * 1.0e9f;
			const float eps0 = ( tendonStrainAtF0 > 0.0f ) ? tendonStrainAtF0 : cfg.defaultTendonStrainAtF0;
			const float denom =
				( optimalFiberLengthM / cfg.specificTensionPa ) + ( tendonSlackLengthM / ( eTendonPa * eps0 ) );
			peakIsometricForceN = ( denom > 1e-12f ) ? ( volumeM3 / denom ) : 100.0f;
		}
		peakIsometricForceN = std::max( 1.0f, peakIsometricForceN );

		float effEps0 = ( tendonStrainAtF0 > 0.0f ) ? tendonStrainAtF0 : cfg.defaultTendonStrainAtF0;
		if ( tendonStiffnessNPerM > 0.0f ) {
			effEps0 = std::clamp( peakIsometricForceN / ( tendonStiffnessNPerM * tendonSlackLengthM ), 0.004f,
								  0.25f );
		}
		tendonStrainAtF0 = effEps0;
		tendonCurve = detail::bakeTendonCurve( effEps0, cfg.tendonToeStrainFraction, cfg.tendonToeK );

		// Series damping scaling from TissueCalibration (2 * zeta * sqrt(k * (m_muscle + m_tendon/3)))
		// capped to lightweight parallel fiber dashpot for unconditionally stable Hill-Thelen equilibrium.
		const float effK = ( tendonStiffnessNPerM > 0.0f )
							   ? tendonStiffnessNPerM
							   : ( peakIsometricForceN / std::max( 1e-5f, effEps0 * tendonSlackLengthM ) );
		const float effMass = std::max( 1e-4f, muscleMassKg + tendonMassKg / 3.0f );
		const float rawDamp = 2.0f * std::clamp( dampingRatioZeta, 0.05f, 0.6f ) * std::sqrt( effK * effMass );
		const float millardDamp =
			0.05f * peakIsometricForceN / std::max( 0.05f, maxContractionVelLoptS * optimalFiberLengthM );
		fiberDampingNsPerM = std::min( rawDamp, millardDamp * 3.0f );
	}
};

struct MusculotendonState {
	float excitation01 = 0.01f;
	float activation01 = 0.01f;
	float pathLengthM = 0.0f;
	float pathVelocityMPerS = 0.0f;
	float straightLineLengthM = 0.0f;
	float wrapArcLengthM = 0.0f;
	bool wrapped = false;

	V3 effectiveOriginCm{ 0.f, 0.f, 0.f };
	V3 effectiveInsertionCm{ 0.f, 0.f, 0.f };
	V3 wrapTangentStartCm{ 0.f, 0.f, 0.f };
	V3 wrapTangentEndCm{ 0.f, 0.f, 0.f };

	float fiberLengthM = 0.085f;
	float fiberVelocityMPerS = 0.0f;
	float normalizedFiberLength = 1.0f;
	float fiberStrain = 0.0f;
	float pennationRad = 0.1745329f;
	float cosPennation = 0.9848077f;
	float sinPennation = 0.1736482f;

	float tendonLengthM = 0.140f;
	float tendonStrain = 0.0f;
	float activeLengthFactor = 1.0f;
	float forceVelocityFactor = 1.0f;
	float passiveFiberFactor = 0.0f;

	float activeFiberForceN = 0.0f;
	float passiveFiberForceN = 0.0f;
	float tendonForceN = 0.0f;
	float tendonStiffnessNPerM = 0.0f;
	float tendonElasticEnergyJ = 0.0f;
	float eccentricBrakingPowerW = 0.0f;
	float concentricWorkPowerW = 0.0f;
	float metabolicPowerW = 0.0f;
	float coContractionStiffnessNPerM = 0.0f;

	float momentArmM = 0.0f;
	float jointTorqueNm = 0.0f;
	V3 torqueWorldNm{ 0.f, 0.f, 0.f };

	float liveBellyRadiusCm = 2.2f;
	float tendonTension01 = 0.0f;

	// Strict IEEE-754 bit-exact equality across every scalar & V3 xyz lane (immune to ARM64 simd_float3 lane-3
	// undefined padding bytes!).
	[[nodiscard]] static bool bitwiseEqual( const MusculotendonState& a,
											const MusculotendonState& b ) noexcept {
		auto feq = []( float x, float y ) noexcept -> bool {
			return std::bit_cast<uint32_t>( x ) == std::bit_cast<uint32_t>( y );
		};
		auto veq = [&]( V3 x, V3 y ) noexcept -> bool {
			return feq( x.x, y.x ) && feq( x.y, y.y ) && feq( x.z, y.z );
		};
		return a.wrapped == b.wrapped && feq( a.excitation01, b.excitation01 ) &&
			   feq( a.activation01, b.activation01 ) && feq( a.pathLengthM, b.pathLengthM ) &&
			   feq( a.pathVelocityMPerS, b.pathVelocityMPerS ) &&
			   feq( a.straightLineLengthM, b.straightLineLengthM ) &&
			   feq( a.wrapArcLengthM, b.wrapArcLengthM ) && veq( a.effectiveOriginCm, b.effectiveOriginCm ) &&
			   veq( a.effectiveInsertionCm, b.effectiveInsertionCm ) &&
			   veq( a.wrapTangentStartCm, b.wrapTangentStartCm ) &&
			   veq( a.wrapTangentEndCm, b.wrapTangentEndCm ) && feq( a.fiberLengthM, b.fiberLengthM ) &&
			   feq( a.fiberVelocityMPerS, b.fiberVelocityMPerS ) &&
			   feq( a.normalizedFiberLength, b.normalizedFiberLength ) && feq( a.fiberStrain, b.fiberStrain ) &&
			   feq( a.pennationRad, b.pennationRad ) && feq( a.cosPennation, b.cosPennation ) &&
			   feq( a.sinPennation, b.sinPennation ) && feq( a.tendonLengthM, b.tendonLengthM ) &&
			   feq( a.tendonStrain, b.tendonStrain ) && feq( a.activeLengthFactor, b.activeLengthFactor ) &&
			   feq( a.forceVelocityFactor, b.forceVelocityFactor ) &&
			   feq( a.passiveFiberFactor, b.passiveFiberFactor ) &&
			   feq( a.activeFiberForceN, b.activeFiberForceN ) &&
			   feq( a.passiveFiberForceN, b.passiveFiberForceN ) && feq( a.tendonForceN, b.tendonForceN ) &&
			   feq( a.tendonStiffnessNPerM, b.tendonStiffnessNPerM ) &&
			   feq( a.tendonElasticEnergyJ, b.tendonElasticEnergyJ ) &&
			   feq( a.eccentricBrakingPowerW, b.eccentricBrakingPowerW ) &&
			   feq( a.concentricWorkPowerW, b.concentricWorkPowerW ) &&
			   feq( a.metabolicPowerW, b.metabolicPowerW ) &&
			   feq( a.coContractionStiffnessNPerM, b.coContractionStiffnessNPerM ) &&
			   feq( a.momentArmM, b.momentArmM ) && feq( a.jointTorqueNm, b.jointTorqueNm ) &&
			   veq( a.torqueWorldNm, b.torqueWorldNm ) && feq( a.liveBellyRadiusCm, b.liveBellyRadiusCm ) &&
			   feq( a.tendonTension01, b.tendonTension01 );
	}
};

struct MusculotendonStepInput {
	std::span<const SegmentPose> segmentPoses{};
	std::span<const float> excitations01{};		  // Optional per-muscle neural drive [0..1]
	std::span<const float> fatigueForceScale01{}; // Optional per-muscle Pillar 2 force capacity [0..1]
	std::span<const float> jointAnglesRad{};	  // Optional joint primary angles for passive torque
	std::span<const float> jointVelocitiesRadS{}; // Optional joint velocities
	bool bypassWrapping = false;				  // Negative-control toggle (straight-line bone clipping!)
	bool computeFiniteDiffMomentArms = true;
};

struct MusculotendonStepSummary {
	uint32_t substepsExecuted = 0u;
	uint32_t wrappedMuscleCount = 0u;
	float totalTendonForceN = 0.0f;
	float totalElasticEnergyJ = 0.0f;
	float totalEccentricBrakingPowerW = 0.0f;
	float totalConcentricWorkPowerW = 0.0f;
	float totalMetabolicPowerW = 0.0f;
	float peakTendonStrain = 0.0f;
};

// ============================================================================
// Opt-In Composable MusculotendonRig (0 Heap Bytes Unattached!)
// ============================================================================

class MusculotendonRig {
	MusculotendonAnatomyConfig cfg_{};
	std::vector<BodySegmentDef> segments_{};
	std::vector<SynovialJointDef> joints_{};
	std::vector<WrapSurfaceDef> wrapSurfaces_{};
	std::vector<uint32_t> muscleWrapIndices_{};
	std::vector<ViaPointDef> viaPoints_{};
	std::vector<MusculotendonDef> muscleDefs_{};
	std::vector<MusculotendonState> muscleStates_{};
	std::vector<WrapSurfaceWorld> scratchWrapWorld_{};
	std::vector<JointTorqueAccum> jointTorques_{};
	std::vector<float> scratchExcitation_{};
	std::vector<float> scratchSubtreeMassKg_{};
	std::vector<V3> scratchSubtreeComNum_{};
	float accumulatorSec_ = 0.0f;

	void evaluatePathForMuscle( uint32_t mIdx, std::span<const SegmentPose> poses,
								std::span<const WrapSurfaceWorld> wrapsWorld, bool bypassWrapping,
								float& outPathLenCm, float& outStraightLenCm, float& outArcLenCm,
								V3& outOriginW, V3& outInsertionW, V3& outT1W, V3& outT2W,
								bool& outWrapped ) const noexcept {
		const MusculotendonDef& def = muscleDefs_[mIdx];
		const size_t nPoses = poses.size();
		const SegmentPose pOrig = ( def.originBone < nPoses ) ? poses[def.originBone] : SegmentPose{};
		const SegmentPose pIns = ( def.insertionBone < nPoses ) ? poses[def.insertionBone] : SegmentPose{};

		outOriginW = pOrig.transformPoint( def.originLocalCm );
		outInsertionW = pIns.transformPoint( def.insertionLocalCm );
		outStraightLenCm = simd_length( outInsertionW - outOriginW );
		outT1W = outOriginW;
		outT2W = outInsertionW;
		outArcLenCm = 0.0f;
		outWrapped = false;

		if ( bypassWrapping || ( def.viaPointCount == 0u && def.wrapSurfaceCount == 0u ) ) {
			outPathLenCm = outStraightLenCm;
			return;
		}

		// Traverse ordered waypoints (origin -> via points -> insertion), applying wrap surfaces cleanly.
		V3 curPt = outOriginW;
		float totalLenCm = 0.0f;
		const uint32_t segCount = def.viaPointCount + 1u;

		for ( uint32_t s = 0u; s < segCount; ++s ) {
			V3 nextPt = outInsertionW;
			if ( s < def.viaPointCount ) {
				const ViaPointDef& vp = viaPoints_[def.viaPointOffset + s];
				const SegmentPose vpPose = ( vp.boneIndex < nPoses ) ? poses[vp.boneIndex] : SegmentPose{};
				nextPt = vpPose.transformPoint( vp.localPosCm );
			}

			bool segWrapped = false;
			if ( s == 0u && def.wrapSurfaceCount > 0u ) {
				V3 subCur = curPt;
				for ( uint32_t wi = 0u; wi < def.wrapSurfaceCount; ++wi ) {
					const uint32_t wIdx = muscleWrapIndices_[def.wrapSurfaceOffset + wi];
					if ( wIdx >= wrapsWorld.size() ) {
						continue;
					}
					const WrapPathResult wr = solveWrappedPathSegment( subCur, nextPt, wrapsWorld[wIdx] );
					if ( wr.wrapped ) {
						totalLenCm += wr.pathLengthCm;
						outArcLenCm += wr.arcLengthCm;
						if ( !outWrapped ) {
							outT1W = wr.tangentStartCm;
						}
						outT2W = wr.tangentEndCm;
						outWrapped = true;
						segWrapped = true;
						subCur = nextPt;
						break;
					}
				}
				if ( !segWrapped ) {
					totalLenCm += simd_length( nextPt - subCur );
				}
			} else {
				totalLenCm += simd_length( nextPt - curPt );
			}
			curPt = nextPt;
		}

		outPathLenCm = totalLenCm;
	}

	[[nodiscard]] bool isSegmentInSubtree( uint32_t segIdx, uint32_t subtreeRoot ) const noexcept {
		uint32_t cur = segIdx;
		const size_t maxHops = segments_.size();
		for ( size_t hop = 0u; hop <= maxHops && cur < maxHops; ++hop ) {
			if ( cur == subtreeRoot ) {
				return true;
			}
			const uint32_t parent = segments_[cur].parentSegment;
			if ( parent == cur || parent >= maxHops ) {
				break;
			}
			cur = parent;
		}
		return false;
	}

	// Computes exact generalized moment arm r(q) = -d(l_mt)/dq via central finite difference about the
	// muscle's primary spanned synovial joint along the full routed via-point & wrap path (0 heap allocs!).
	[[nodiscard]] float computeMomentArmPrimaryM( uint32_t mIdx, std::span<const SegmentPose> poses,
												  std::span<const WrapSurfaceWorld> wrapsWorld,
												  bool bypassWrapping ) const noexcept {
		const MusculotendonDef& def = muscleDefs_[mIdx];
		if ( def.primaryJointIndex >= joints_.size() ) {
			return 0.0f;
		}
		const SynovialJointDef& jnt = joints_[def.primaryJointIndex];
		if ( jnt.childSegment >= poses.size() ) {
			return 0.0f;
		}
		const SegmentPose parentPose =
			( jnt.parentSegment < poses.size() ) ? poses[jnt.parentSegment] : SegmentPose{};
		const V3 jointWorld = parentPose.transformPoint( jnt.anchorInParentCm );
		const V3 axisWorld =
			detail::safeNormalize3( parentPose.transformVector( jnt.axisPrimary ), V3{ 0.f, 1.f, 0.f } );

		const size_t nPoses = poses.size();
		const bool origInSub = isSegmentInSubtree( def.originBone, jnt.childSegment );
		const bool insInSub = isSegmentInSubtree( def.insertionBone, jnt.childSegment );
		bool anyInSub = origInSub || insInSub;
		bool anyOutSub = ( !origInSub ) || ( !insInSub );
		if ( !bypassWrapping ) {
			for ( uint32_t s = 0u; s < def.viaPointCount; ++s ) {
				const bool vpIn =
					isSegmentInSubtree( viaPoints_[def.viaPointOffset + s].boneIndex, jnt.childSegment );
				anyInSub = anyInSub || vpIn;
				anyOutSub = anyOutSub || !vpIn;
			}
			for ( uint32_t wi = 0u; wi < def.wrapSurfaceCount; ++wi ) {
				const uint32_t wIdx = muscleWrapIndices_[def.wrapSurfaceOffset + wi];
				if ( wIdx < wrapSurfaces_.size() ) {
					const bool wIn = isSegmentInSubtree( wrapSurfaces_[wIdx].boneIndex, jnt.childSegment );
					anyInSub = anyInSub || wIn;
					anyOutSub = anyOutSub || !wIn;
				}
			}
		}
		if ( !anyInSub || !anyOutSub ) {
			return 0.0f;
		}

		const SegmentPose origBase = ( def.originBone < nPoses ) ? poses[def.originBone] : SegmentPose{};
		const SegmentPose insBase = ( def.insertionBone < nPoses ) ? poses[def.insertionBone] : SegmentPose{};
		const V3 baseOrigW = origBase.transformPoint( def.originLocalCm );
		const V3 baseInsW = insBase.transformPoint( def.insertionLocalCm );

		const float eps = cfg_.momentArmFdEpsRad;
		auto evalLengthAtDeltaQ = [&]( float dq ) noexcept -> float {
			const Quat qRot = quatFromAxisAngle( axisWorld, dq );
			auto rotIfSub = [&]( bool inSub, V3 pt ) noexcept -> V3 {
				return inSub ? ( jointWorld + quatRotate( qRot, pt - jointWorld ) ) : pt;
			};

			const V3 pOrig = rotIfSub( origInSub, baseOrigW );
			const V3 pIns = rotIfSub( insInSub, baseInsW );
			if ( bypassWrapping || ( def.viaPointCount == 0u && def.wrapSurfaceCount == 0u ) ) {
				return simd_length( pIns - pOrig ) * kBioCmToM;
			}

			V3 curPt = pOrig;
			float totalLenCm = 0.0f;
			const uint32_t segCount = def.viaPointCount + 1u;
			for ( uint32_t s = 0u; s < segCount; ++s ) {
				V3 nextPt = pIns;
				if ( s < def.viaPointCount ) {
					const ViaPointDef& vp = viaPoints_[def.viaPointOffset + s];
					const SegmentPose vpPose = ( vp.boneIndex < nPoses ) ? poses[vp.boneIndex] : SegmentPose{};
					const V3 vpW = vpPose.transformPoint( vp.localPosCm );
					nextPt = rotIfSub( isSegmentInSubtree( vp.boneIndex, jnt.childSegment ), vpW );
				}

				bool segWrapped = false;
				if ( s == 0u && def.wrapSurfaceCount > 0u ) {
					for ( uint32_t wi = 0u; wi < def.wrapSurfaceCount; ++wi ) {
						const uint32_t wIdx = muscleWrapIndices_[def.wrapSurfaceOffset + wi];
						if ( wIdx >= wrapsWorld.size() ) {
							continue;
						}
						WrapSurfaceWorld w = wrapsWorld[wIdx];
						if ( wIdx < wrapSurfaces_.size() &&
							 isSegmentInSubtree( wrapSurfaces_[wIdx].boneIndex, jnt.childSegment ) ) {
							w.centerCm = jointWorld + quatRotate( qRot, w.centerCm - jointWorld );
							w.axisX = quatRotate( qRot, w.axisX );
							w.axisY = quatRotate( qRot, w.axisY );
							w.axisZ = quatRotate( qRot, w.axisZ );
						}
						const WrapPathResult wr = solveWrappedPathSegment( curPt, nextPt, w );
						if ( wr.wrapped ) {
							totalLenCm += wr.pathLengthCm;
							segWrapped = true;
							break;
						}
					}
					if ( !segWrapped ) {
						totalLenCm += simd_length( nextPt - curPt );
					}
				} else {
					totalLenCm += simd_length( nextPt - curPt );
				}
				curPt = nextPt;
			}
			return totalLenCm * kBioCmToM;
		};

		const float lPlus = evalLengthAtDeltaQ( eps );
		const float lMinus = evalLengthAtDeltaQ( -eps );
		// Principle of virtual work: tau * dq = -F_mt * d(l_mt) => r = -d(l_mt)/dq.
		return -( lPlus - lMinus ) / ( 2.0f * eps );
	}

	void integrateSingleMuscleSubstep( uint32_t mIdx, float dtSub, float targetExcitation, float fatigueScale,
									   std::span<const SegmentPose> poses,
									   std::span<const WrapSurfaceWorld> wrapsWorld, bool bypassWrapping,
									   bool computeFdMomentArm ) noexcept {
		const MusculotendonDef& def = muscleDefs_[mIdx];
		MusculotendonState& st = muscleStates_[mIdx];

		// 1. Evaluate wrapped or straight-line musculotendon path geometry.
		float pathLenCm = 0.0f;
		float straightLenCm = 0.0f;
		float arcLenCm = 0.0f;
		V3 origW{}, insW{}, t1W{}, t2W{};
		bool isWrapped = false;
		evaluatePathForMuscle( mIdx, poses, wrapsWorld, bypassWrapping, pathLenCm, straightLenCm, arcLenCm,
							   origW, insW, t1W, t2W, isWrapped );

		const float newPathLenM = std::max( 0.01f, pathLenCm * kBioCmToM );
		const float prevPathLenM = ( st.pathLengthM > 1e-5f ) ? st.pathLengthM : newPathLenM;
		st.pathVelocityMPerS = ( newPathLenM - prevPathLenM ) / std::max( 1e-6f, dtSub );
		st.pathLengthM = newPathLenM;
		st.straightLineLengthM = straightLenCm * kBioCmToM;
		st.wrapArcLengthM = arcLenCm * kBioCmToM;
		st.wrapped = isWrapped;
		st.effectiveOriginCm = origW;
		st.effectiveInsertionCm = insW;
		st.wrapTangentStartCm = t1W;
		st.wrapTangentEndCm = t2W;

		// 2. First-order Thelen activation/deactivation dynamics (exact exponential integration).
		const float u = std::clamp( targetExcitation, 0.005f, 1.0f );
		st.excitation01 = u;
		const float aPrev = std::clamp( st.activation01, 0.005f, 1.0f );
		const float tau = ( u > aPrev ) ? ( def.activationTauSec * ( 0.5f + 1.5f * aPrev ) )
										: ( def.deactivationTauSec / ( 0.5f + 1.5f * aPrev ) );
		const float alphaExp = 1.0f - std::exp( -dtSub / std::max( 1e-4f, tau ) );
		const float a = std::clamp( aPrev + ( u - aPrev ) * alphaExp, 0.005f, 1.0f );
		st.activation01 = a;

		// 3. Implicit backward-Euler damped Newton-Raphson fiber-tendon force equilibrium at 240 Hz.
		// Strictly monotonic residual R(l_f) = F_muscle(l_f) - F_tendon(l_f) == 0 -> unconditional stability!
		const float lOpt = def.optimalFiberLengthM;
		const float lTs = def.tendonSlackLengthM;
		const float vMaxMPerS = std::max( 0.05f, def.maxContractionVelLoptS * lOpt );
		const float invDt = 1.0f / std::max( 1e-6f, dtSub );
		const float f0Base = def.peakIsometricForceN;
		const float f0Eff = f0Base * std::clamp( fatigueScale, 0.05f, 2.0f ) * cfg_.stylizationForceGain;

		const float minLf =
			std::max( 0.25f * lOpt, 1.005f * def.pennationWidthM / std::sin( kMaxPennationRad ) );
		const float maxLf = std::max( minLf + 0.01f, 2.10f * lOpt );
		const float lfPrev = std::clamp( st.fiberLengthM, minLf, maxLf );
		float lf = lfPrev;

		float alphaRad = def.pennationAtOptRad;
		float cosA = 1.0f;
		float sinA = 0.0f;
		float fL = 1.0f;
		float fV = 1.0f;
		float fPe = 0.0f;
		float fTendon = 0.0f;
		float kTendon = 0.0f;
		float eTendon = 0.0f;
		float tendonStrain = 0.0f;
		float tendonLenM = lTs;
		float vf = 0.0f;

		const uint32_t iters = cfg_.equilibriumNewtonIters;
		for ( uint32_t it = 0u; it < iters; ++it ) {
			evalPennationCosSin( lf, lOpt, def.pennationAtOptRad, alphaRad, cosA, sinA );
			tendonLenM = newPathLenM - lf * cosA;
			tendonStrain = ( tendonLenM - lTs ) / lTs;
			evalTendonForceAndEnergy( tendonStrain, f0Base, lTs, def.tendonCurve, fTendon, kTendon, eTendon );

			const float normLf = lf / lOpt;
			vf = ( lf - lfPrev ) * invDt;
			const float normVf = vf / vMaxMPerS;
			fL = evalActiveForceLength( normLf, cfg_.activeGamma );
			float dFpeDl = 0.0f;
			evalPassiveForceLength( normLf, cfg_.passiveKpe, cfg_.passiveStrain0, fPe, dFpeDl );
			float dFvDv = 0.0f;
			evalForceVelocity( normVf, cfg_.hillAfShape, def.maxEccentricMultiplier, fV, dFvDv );

			const float fActive = f0Eff * a * fL * fV;
			const float fPassive = f0Base * fPe;
			const float fDamp = def.fiberDampingNsPerM * vf;
			const float fMuscleProj = ( fActive + fPassive + fDamp ) * cosA;
			const float residual = fMuscleProj - fTendon;
			if ( std::fabs( residual ) <= 1e-4f * f0Base ) {
				break;
			}

			// Exact positive derivative dR/dl_f = dF_muscle/dl_f + k_tendon / cos(alpha) > 0.
			const float dFActiveDl = f0Eff * a * fL * ( dFvDv * invDt / vMaxMPerS );
			const float dFPassiveDl = f0Base * ( dFpeDl / lOpt );
			const float dFDampDl = def.fiberDampingNsPerM * invDt;
			const float dRdl =
				std::max( 1e-3f, ( dFActiveDl + dFPassiveDl + dFDampDl ) * cosA + ( kTendon / cosA ) );

			const float step = std::clamp( residual / dRdl, -0.15f * lOpt, 0.15f * lOpt );
			lf = std::clamp( lf - step, minLf, maxLf );
		}

		// Final consistent evaluation at converged lf.
		evalPennationCosSin( lf, lOpt, def.pennationAtOptRad, alphaRad, cosA, sinA );
		tendonLenM = newPathLenM - lf * cosA;
		tendonStrain = ( tendonLenM - lTs ) / lTs;
		evalTendonForceAndEnergy( tendonStrain, f0Base, lTs, def.tendonCurve, fTendon, kTendon, eTendon );
		const float normLf = lf / lOpt;
		vf = ( lf - lfPrev ) * invDt;
		const float normVf = vf / vMaxMPerS;
		fL = evalActiveForceLength( normLf, cfg_.activeGamma );
		float dFpeDl = 0.0f;
		evalPassiveForceLength( normLf, cfg_.passiveKpe, cfg_.passiveStrain0, fPe, dFpeDl );
		float dFvDv = 0.0f;
		evalForceVelocity( normVf, cfg_.hillAfShape, def.maxEccentricMultiplier, fV, dFvDv );

		const float fActive = f0Eff * a * fL * fV;
		const float fPassive = f0Base * fPe;
		const float fTotalTendon = std::max( 0.0f, fTendon );

		st.fiberLengthM = lf;
		st.fiberVelocityMPerS = vf;
		st.normalizedFiberLength = normLf;
		st.fiberStrain = normLf - 1.0f;
		st.pennationRad = alphaRad;
		st.cosPennation = cosA;
		st.sinPennation = sinA;
		st.tendonLengthM = tendonLenM;
		st.tendonStrain = tendonStrain;
		st.activeLengthFactor = fL;
		st.forceVelocityFactor = fV;
		st.passiveFiberFactor = fPe;
		st.activeFiberForceN = fActive;
		st.passiveFiberForceN = fPassive;
		st.tendonForceN = fTotalTendon;
		st.tendonStiffnessNPerM = kTendon;
		st.tendonElasticEnergyJ = eTendon;

		// Eccentric braking absorbs positive mechanical power during active lengthening (vf > 0).
		st.eccentricBrakingPowerW = std::max( 0.0f, fActive * vf );
		st.concentricWorkPowerW = std::max( 0.0f, -fActive * vf );

		// Umberger-inspired metabolic heat + mechanical work rate (Watts) -> feeds Pillar 2 Physiology!
		const float activationMaintenanceHeatW = ( 40.0f * a + 20.0f * a * a ) * def.muscleMassKg;
		const float shorteningHeatW =
			( vf < 0.0f ) ? ( 1.25f * st.concentricWorkPowerW ) : ( 0.30f * st.eccentricBrakingPowerW );
		st.metabolicPowerW =
			std::max( 0.0f, activationMaintenanceHeatW + st.concentricWorkPowerW + shorteningHeatW );

		// Co-contraction series stiffness: active fiber short-range stiffness in series with tendon.
		const float kFiberActive = ( 12.0f * f0Eff * a / lOpt ) + ( f0Base * dFpeDl / lOpt );
		const float kSeries = ( kFiberActive > 1e-3f && kTendon > 1e-3f )
								  ? ( ( kFiberActive * kTendon ) / ( kFiberActive + kTendon ) )
								  : kFiberActive;
		st.coContractionStiffnessNPerM = kSeries * cfg_.coContractionStiffnessGain;

		// Constant-volume radial muscle belly bulge: V = pi * r^2 * L_f => r_live = r_rest / sqrt(l_tilde).
		const float isoRadiusCm = def.restBellyRadiusCm / std::sqrt( std::max( 0.45f, normLf ) );
		const float deltaR = ( isoRadiusCm - def.restBellyRadiusCm ) * cfg_.stylizationBulgeGain;
		const float activeToneBulgeCm = 0.08f * def.restBellyRadiusCm * a * cfg_.stylizationBulgeGain;
		st.liveBellyRadiusCm =
			std::max( 0.35f * def.restBellyRadiusCm, def.restBellyRadiusCm + deltaR + activeToneBulgeCm );
		st.tendonTension01 = std::clamp( fTotalTendon / std::max( 1.0f, f0Base ), 0.0f, 1.5f );

		// 4. Exact moment arm & joint torque (finite-difference virtual work + 3D line-of-action cross).
		if ( computeFdMomentArm && def.primaryJointIndex < joints_.size() ) {
			st.momentArmM = computeMomentArmPrimaryM( mIdx, poses, wrapsWorld, bypassWrapping );
			st.jointTorqueNm = st.momentArmM * fTotalTendon;

			const SynovialJointDef& jnt = joints_[def.primaryJointIndex];
			const SegmentPose parentPose =
				( jnt.parentSegment < poses.size() ) ? poses[jnt.parentSegment] : SegmentPose{};
			const V3 jointWorld = parentPose.transformPoint( jnt.anchorInParentCm );
			const V3 linePullDir = detail::safeNormalize3(
				st.wrapTangentStartCm - st.effectiveInsertionCm,
				detail::safeNormalize3( st.effectiveOriginCm - st.effectiveInsertionCm, V3{ 0.f, 0.f, 1.f } ) );
			const V3 leverM = ( st.effectiveInsertionCm - jointWorld ) * kBioCmToM;
			st.torqueWorldNm = simd_cross( leverM, linePullDir * fTotalTendon );
		} else {
			st.momentArmM = 0.0f;
			st.jointTorqueNm = 0.0f;
			st.torqueWorldNm = V3{ 0.f, 0.f, 0.f };
		}
	}

public:
	MusculotendonRig() noexcept = default;
	explicit MusculotendonRig( const MusculotendonAnatomyConfig& cfg ) noexcept : cfg_( cfg ) {}

	[[nodiscard]] const MusculotendonAnatomyConfig& config() const noexcept { return cfg_; }
	void setConfig( const MusculotendonAnatomyConfig& cfg ) noexcept { cfg_ = cfg; }

	// Strictly opt-in: reserve only when explicitly attached/configured.
	void reserveFromConfig( const MusculotendonAnatomyConfig& cfg ) {
		cfg_ = cfg;
		if ( cfg.initialSegmentCapacity > 0u ) {
			segments_.reserve( cfg.initialSegmentCapacity );
			scratchSubtreeMassKg_.reserve( cfg.initialSegmentCapacity );
			scratchSubtreeComNum_.reserve( cfg.initialSegmentCapacity );
		}
		if ( cfg.initialJointCapacity > 0u ) {
			joints_.reserve( cfg.initialJointCapacity );
			jointTorques_.reserve( cfg.initialJointCapacity );
		}
		if ( cfg.initialWrapSurfaceCapacity > 0u ) {
			wrapSurfaces_.reserve( cfg.initialWrapSurfaceCapacity );
			scratchWrapWorld_.reserve( cfg.initialWrapSurfaceCapacity );
		}
		if ( cfg.initialMuscleCapacity > 0u ) {
			muscleDefs_.reserve( cfg.initialMuscleCapacity );
			muscleStates_.reserve( cfg.initialMuscleCapacity );
			scratchExcitation_.reserve( cfg.initialMuscleCapacity );
		}
	}

	void clear() noexcept {
		segments_.clear();
		joints_.clear();
		wrapSurfaces_.clear();
		muscleWrapIndices_.clear();
		viaPoints_.clear();
		muscleDefs_.clear();
		muscleStates_.clear();
		scratchWrapWorld_.clear();
		jointTorques_.clear();
		scratchExcitation_.clear();
		scratchSubtreeMassKg_.clear();
		scratchSubtreeComNum_.clear();
		accumulatorSec_ = 0.0f;
	}

	[[nodiscard]] size_t allocatedHeapBytes() const noexcept {
		return segments_.capacity() * sizeof( BodySegmentDef ) +
			   joints_.capacity() * sizeof( SynovialJointDef ) +
			   wrapSurfaces_.capacity() * sizeof( WrapSurfaceDef ) +
			   muscleWrapIndices_.capacity() * sizeof( uint32_t ) +
			   viaPoints_.capacity() * sizeof( ViaPointDef ) +
			   muscleDefs_.capacity() * sizeof( MusculotendonDef ) +
			   muscleStates_.capacity() * sizeof( MusculotendonState ) +
			   scratchWrapWorld_.capacity() * sizeof( WrapSurfaceWorld ) +
			   jointTorques_.capacity() * sizeof( JointTorqueAccum ) +
			   scratchExcitation_.capacity() * sizeof( float ) +
			   scratchSubtreeMassKg_.capacity() * sizeof( float ) +
			   scratchSubtreeComNum_.capacity() * sizeof( V3 );
	}

	[[nodiscard]] uint32_t segmentCount() const noexcept { return uint32_t( segments_.size() ); }
	[[nodiscard]] uint32_t jointCount() const noexcept { return uint32_t( joints_.size() ); }
	[[nodiscard]] uint32_t wrapSurfaceCount() const noexcept { return uint32_t( wrapSurfaces_.size() ); }
	[[nodiscard]] uint32_t muscleCount() const noexcept { return uint32_t( muscleDefs_.size() ); }

	[[nodiscard]] std::span<const BodySegmentDef> segments() const noexcept { return segments_; }
	[[nodiscard]] std::span<BodySegmentDef> segmentsMutable() noexcept { return segments_; }
	[[nodiscard]] std::span<const SynovialJointDef> joints() const noexcept { return joints_; }
	[[nodiscard]] std::span<const WrapSurfaceDef> wrapSurfaces() const noexcept { return wrapSurfaces_; }
	[[nodiscard]] std::span<const MusculotendonDef> muscleDefs() const noexcept { return muscleDefs_; }
	[[nodiscard]] std::span<const MusculotendonState> muscleStates() const noexcept { return muscleStates_; }
	[[nodiscard]] std::span<MusculotendonState> muscleStatesMutable() noexcept { return muscleStates_; }
	[[nodiscard]] std::span<const JointTorqueAccum> jointTorques() const noexcept { return jointTorques_; }

	uint32_t addSegment( BodySegmentDef seg ) {
		const uint32_t id = uint32_t( segments_.size() );
		seg.segmentId = id;
		segments_.push_back( seg );
		scratchSubtreeMassKg_.push_back( 0.0f );
		scratchSubtreeComNum_.push_back( V3{ 0.f, 0.f, 0.f } );
		return id;
	}

	uint32_t addJoint( SynovialJointDef joint ) {
		const uint32_t id = uint32_t( joints_.size() );
		joint.jointId = id;
		joints_.push_back( joint );
		jointTorques_.push_back( JointTorqueAccum{} );
		return id;
	}

	uint32_t addWrapSurface( const WrapSurfaceDef& wrap ) {
		const uint32_t id = uint32_t( wrapSurfaces_.size() );
		wrapSurfaces_.push_back( wrap );
		scratchWrapWorld_.push_back( WrapSurfaceWorld{} );
		return id;
	}

	// Returns kInvalidBioIndex only if cfg_.maxMuscles > 0 and limit is reached (0 = unbounded!).
	uint32_t addMuscle( MusculotendonDef def, std::span<const ViaPointDef> viaPts = {},
						std::span<const uint32_t> wrapIndices = {} ) {
		if ( cfg_.maxMuscles > 0u && muscleDefs_.size() >= cfg_.maxMuscles ) {
			return kInvalidBioIndex;
		}
		const uint32_t id = uint32_t( muscleDefs_.size() );
		def.compartmentId = id;
		if ( !viaPts.empty() ) {
			def.viaPointOffset = uint32_t( viaPoints_.size() );
			def.viaPointCount = uint32_t( viaPts.size() );
			viaPoints_.insert( viaPoints_.end(), viaPts.begin(), viaPts.end() );
		}
		if ( !wrapIndices.empty() ) {
			def.wrapSurfaceOffset = uint32_t( muscleWrapIndices_.size() );
			def.wrapSurfaceCount = uint32_t( wrapIndices.size() );
			muscleWrapIndices_.insert( muscleWrapIndices_.end(), wrapIndices.begin(), wrapIndices.end() );
		}
		def.bakeDerivedConstants( cfg_ );
		muscleDefs_.push_back( def );

		MusculotendonState st{};
		st.fiberLengthM = def.optimalFiberLengthM;
		st.normalizedFiberLength = 1.0f;
		st.tendonLengthM = def.tendonSlackLengthM;
		st.pathLengthM = def.tendonSlackLengthM + def.optimalFiberLengthM * std::cos( def.pennationAtOptRad );
		st.pennationRad = def.pennationAtOptRad;
		st.cosPennation = std::cos( def.pennationAtOptRad );
		st.sinPennation = std::sin( def.pennationAtOptRad );
		st.liveBellyRadiusCm = def.restBellyRadiusCm;
		muscleStates_.push_back( st );
		scratchExcitation_.push_back( 0.01f );
		return id;
	}

	// Links an agonist-antagonist pair for co-contraction joint stiffening.
	void linkAntagonistPair( uint32_t mA, uint32_t mB ) noexcept {
		if ( mA < muscleDefs_.size() && mB < muscleDefs_.size() && mA != mB ) {
			muscleDefs_[mA].antagonistMuscleIndex = mB;
			muscleDefs_[mB].antagonistMuscleIndex = mA;
		}
	}

	// Adjust carried mass on a specific segment without altering unladen muscle volumes or architecture.
	void setSegmentCarriedMass( uint32_t segmentIndex, float carriedKg,
								V3 carriedComLocalCm = V3{ 0.f, 0.f, 0.f } ) noexcept {
		if ( segmentIndex < segments_.size() ) {
			segments_[segmentIndex].carriedMassKg = std::max( 0.0f, carriedKg );
			segments_[segmentIndex].carriedComLocalCm = carriedComLocalCm;
		}
	}

	void initializeRestLengthsFromPose( std::span<const SegmentPose> restPoses,
										bool bypassWrapping = false ) noexcept {
		for ( size_t i = 0u; i < wrapSurfaces_.size(); ++i ) {
			const uint32_t b = wrapSurfaces_[i].boneIndex;
			const SegmentPose bp = ( b < restPoses.size() ) ? restPoses[b] : SegmentPose{};
			scratchWrapWorld_[i] = detail::makeWrapSurfaceWorld( wrapSurfaces_[i], bp );
		}
		for ( uint32_t m = 0u; m < muscleDefs_.size(); ++m ) {
			float pathLenCm = 0.0f, straightLenCm = 0.0f, arcLenCm = 0.0f;
			V3 origW{}, insW{}, t1W{}, t2W{};
			bool wrapped = false;
			evaluatePathForMuscle( m, restPoses, scratchWrapWorld_, bypassWrapping, pathLenCm, straightLenCm,
								   arcLenCm, origW, insW, t1W, t2W, wrapped );
			MusculotendonDef& def = muscleDefs_[m];
			MusculotendonState& st = muscleStates_[m];
			const float restM = std::max( 0.015f, pathLenCm * kBioCmToM );
			const float projFiber = def.optimalFiberLengthM * std::cos( def.pennationAtOptRad );
			if ( restM > projFiber + 0.005f ) {
				def.tendonSlackLengthM = restM - projFiber;
				def.bakeDerivedConstants( cfg_ );
			}
			st.pathLengthM = restM;
			st.straightLineLengthM = straightLenCm * kBioCmToM;
			st.wrapArcLengthM = arcLenCm * kBioCmToM;
			st.wrapped = wrapped;
			st.fiberLengthM = def.optimalFiberLengthM;
			st.fiberVelocityMPerS = 0.0f;
			st.normalizedFiberLength = 1.0f;
			st.tendonLengthM = def.tendonSlackLengthM;
			st.tendonStrain = 0.0f;
			st.effectiveOriginCm = origW;
			st.effectiveInsertionCm = insW;
			st.wrapTangentStartCm = t1W;
			st.wrapTangentEndCm = t2W;
			st.liveBellyRadiusCm = def.restBellyRadiusCm;
		}
	}

	// Computes separated unladen body mass vs. carried equipment/weapon mass and exact CoM shift.
	[[nodiscard]] WholeBodyMassProperties
	computeWholeBodyMassProperties( std::span<const SegmentPose> poses ) const noexcept {
		WholeBodyMassProperties props{};
		V3 sumUnladen{ 0.f, 0.f, 0.f };
		V3 sumTotal{ 0.f, 0.f, 0.f };
		for ( size_t i = 0u; i < segments_.size(); ++i ) {
			const BodySegmentDef& seg = segments_[i];
			const SegmentPose sp = ( i < poses.size() ) ? poses[i] : SegmentPose{};
			const V3 bodyW = sp.transformPoint( seg.bodyComLocalCm );
			const V3 carriedW = sp.transformPoint( seg.carriedComLocalCm );
			props.unladenBodyMassKg += seg.segmentBodyMassKg;
			props.carriedMassKg += seg.carriedMassKg;
			sumUnladen += bodyW * seg.segmentBodyMassKg;
			sumTotal += bodyW * seg.segmentBodyMassKg + carriedW * seg.carriedMassKg;
		}
		props.totalMovingMassKg = props.unladenBodyMassKg + props.carriedMassKg;
		if ( props.unladenBodyMassKg > 1e-6f ) {
			props.unladenComCm = sumUnladen * ( 1.0f / props.unladenBodyMassKg );
		}
		if ( props.totalMovingMassKg > 1e-6f ) {
			props.totalComCm = sumTotal * ( 1.0f / props.totalMovingMassKg );
		}
		props.comShiftCm = props.totalComCm - props.unladenComCm;
		return props;
	}

	// O(N) reverse-topological distal-to-proximal gravitational torques using caller-owned scratch
	// (strictly thread-safe, 0 shared writes, 0 heap allocs!).
	void computeGravitationalJointTorques( std::span<const SegmentPose> poses,
										   std::span<JointTorqueAccum> outTorques,
										   std::span<float> scratchSubtreeMassKg,
										   std::span<V3> scratchSubtreeComNum ) const noexcept {
		const size_t nSegs = segments_.size();
		const size_t nJoints = std::min( joints_.size(), outTorques.size() );
		if ( nSegs == 0u || nJoints == 0u ) {
			return;
		}
		const V3 gravForcePerKg{ 0.0f, 0.0f, -cfg_.gravityMS2 }; // Z-up gravity (N/kg)

		if ( scratchSubtreeMassKg.size() >= nSegs && scratchSubtreeComNum.size() >= nSegs ) {
			// Pass 1: Seed each segment's own total mass & weighted world CoM (body + carried).
			for ( size_t s = 0u; s < nSegs; ++s ) {
				const BodySegmentDef& seg = segments_[s];
				const SegmentPose sp = ( s < poses.size() ) ? poses[s] : SegmentPose{};
				const float mBody = seg.segmentBodyMassKg;
				const float mCarry = seg.carriedMassKg;
				scratchSubtreeMassKg[s] = mBody + mCarry;
				scratchSubtreeComNum[s] = sp.transformPoint( seg.bodyComLocalCm ) * mBody +
										  sp.transformPoint( seg.carriedComLocalCm ) * mCarry;
			}
			// Pass 2: Accumulate bottom-up into parent segments (parentIndex < childIndex in anatomical tree).
			for ( size_t s = nSegs; s-- > 0u; ) {
				const uint32_t p = segments_[s].parentSegment;
				if ( p < s ) {
					scratchSubtreeMassKg[p] += scratchSubtreeMassKg[s];
					scratchSubtreeComNum[p] += scratchSubtreeComNum[s];
				}
			}
			// Pass 3: Exact gravitational torque at every joint from its child subtree mass & CoM.
			for ( size_t j = 0u; j < nJoints; ++j ) {
				const SynovialJointDef& jnt = joints_[j];
				if ( jnt.childSegment >= nSegs ) {
					continue;
				}
				const float subMass = scratchSubtreeMassKg[jnt.childSegment];
				if ( subMass <= 1e-6f ) {
					outTorques[j].gravitationalTorqueWorldNm = V3{ 0.f, 0.f, 0.f };
					outTorques[j].gravitationalTorquePrimaryNm = 0.0f;
					continue;
				}
				const SegmentPose pPose =
					( jnt.parentSegment < poses.size() ) ? poses[jnt.parentSegment] : SegmentPose{};
				const V3 jWorld = pPose.transformPoint( jnt.anchorInParentCm );
				const V3 axisW =
					detail::safeNormalize3( pPose.transformVector( jnt.axisPrimary ), V3{ 0.f, 1.f, 0.f } );
				const V3 subComWorld = scratchSubtreeComNum[jnt.childSegment] * ( 1.0f / subMass );
				const V3 rM = ( subComWorld - jWorld ) * kBioCmToM;
				const V3 tauGravWorld = simd_cross( rM, gravForcePerKg * subMass );
				outTorques[j].gravitationalTorqueWorldNm = tauGravWorld;
				outTorques[j].gravitationalTorquePrimaryNm = simd_dot( tauGravWorld, axisW );
			}
			return;
		}

		// Zero-allocation fallback when caller scratch is smaller than nSegs.
		for ( size_t j = 0u; j < nJoints; ++j ) {
			const SynovialJointDef& jnt = joints_[j];
			if ( jnt.childSegment >= nSegs ) {
				continue;
			}
			float subMass = 0.0f;
			V3 subComNum{ 0.f, 0.f, 0.f };
			for ( size_t s = 0u; s < nSegs; ++s ) {
				if ( !isSegmentInSubtree( uint32_t( s ), jnt.childSegment ) ) {
					continue;
				}
				const BodySegmentDef& seg = segments_[s];
				const SegmentPose sp = ( s < poses.size() ) ? poses[s] : SegmentPose{};
				subMass += seg.segmentBodyMassKg + seg.carriedMassKg;
				subComNum += sp.transformPoint( seg.bodyComLocalCm ) * seg.segmentBodyMassKg +
							 sp.transformPoint( seg.carriedComLocalCm ) * seg.carriedMassKg;
			}
			if ( subMass <= 1e-6f ) {
				outTorques[j].gravitationalTorqueWorldNm = V3{ 0.f, 0.f, 0.f };
				outTorques[j].gravitationalTorquePrimaryNm = 0.0f;
				continue;
			}
			const SegmentPose pPose =
				( jnt.parentSegment < poses.size() ) ? poses[jnt.parentSegment] : SegmentPose{};
			const V3 jWorld = pPose.transformPoint( jnt.anchorInParentCm );
			const V3 axisW =
				detail::safeNormalize3( pPose.transformVector( jnt.axisPrimary ), V3{ 0.f, 1.f, 0.f } );
			const V3 subComWorld = subComNum * ( 1.0f / subMass );
			const V3 rM = ( subComWorld - jWorld ) * kBioCmToM;
			const V3 tauGravWorld = simd_cross( rM, gravForcePerKg * subMass );
			outTorques[j].gravitationalTorqueWorldNm = tauGravWorld;
			outTorques[j].gravitationalTorquePrimaryNm = simd_dot( tauGravWorld, axisW );
		}
	}

	// Thread-safe const overload using thread-private stack scratch (0 shared writes, 0 heap allocs!).
	void computeGravitationalJointTorques( std::span<const SegmentPose> poses,
										   std::span<JointTorqueAccum> outTorques ) const noexcept {
		constexpr size_t kStackCap = 256u;
		if ( segments_.size() <= kStackCap ) {
			std::array<float, kStackCap> stackMass{};
			std::array<V3, kStackCap> stackComNum{};
			computeGravitationalJointTorques( poses, outTorques,
											  std::span<float>( stackMass.data(), segments_.size() ),
											  std::span<V3>( stackComNum.data(), segments_.size() ) );
			return;
		}
		computeGravitationalJointTorques( poses, outTorques, std::span<float>{}, std::span<V3>{} );
	}

	// Deterministic 240 Hz step for one character (0 steady-state heap allocations!).
	// Optionally parallelizes across muscles using AllCoreTeam while keeping 1T == 18T bit-exact.
	[[nodiscard]] MusculotendonStepSummary step( const MusculotendonStepInput& input, float frameDtSec,
												 uint32_t maxThreads = 1u ) noexcept {
		MusculotendonStepSummary summary{};
		if ( muscleDefs_.empty() || !std::isfinite( frameDtSec ) || frameDtSec <= 0.0f ) {
			return summary;
		}

		// Update world-space wrapping surfaces once per pose update.
		for ( size_t i = 0u; i < wrapSurfaces_.size(); ++i ) {
			const uint32_t b = wrapSurfaces_[i].boneIndex;
			const SegmentPose bp = ( b < input.segmentPoses.size() ) ? input.segmentPoses[b] : SegmentPose{};
			scratchWrapWorld_[i] = detail::makeWrapSurfaceWorld( wrapSurfaces_[i], bp );
		}

		const float fixedDt = 1.0f / std::max( 30.0f, cfg_.simHz );
		const uint32_t maxSubsteps = std::max( 1u, cfg_.maxSubstepsPerFrame );
		const float maxAccumSec = float( maxSubsteps ) * fixedDt;
		accumulatorSec_ = std::min( accumulatorSec_ + frameDtSec, maxAccumSec );
		uint32_t substeps = uint32_t( std::floor( accumulatorSec_ / fixedDt + 1e-6f ) );
		float dtSub = fixedDt;
		if ( substeps == 0u ) {
			// Single sub-frame call below fixedDt: advance cleanly by exact accumulated time without losing dt.
			substeps = 1u;
			dtSub = accumulatorSec_;
			accumulatorSec_ = 0.0f;
		} else {
			substeps = std::min( substeps, maxSubsteps );
			accumulatorSec_ = std::max( 0.0f, accumulatorSec_ - float( substeps ) * fixedDt );
			dtSub = fixedDt;
		}

		const uint32_t nMuscles = uint32_t( muscleDefs_.size() );
		const uint32_t grain = std::max( 1u, cfg_.parallelGrainSize );
		const uint32_t numChunks = ( nMuscles + grain - 1u ) / grain;

		for ( uint32_t stepIdx = 0u; stepIdx < substeps; ++stepIdx ) {
			const bool lastSub = ( stepIdx + 1u == substeps );
			const bool doFdMoment = lastSub && input.computeFiniteDiffMomentArms;

			auto runChunk = [&]( size_t chunkIdx ) noexcept {
				const uint32_t begin = uint32_t( chunkIdx ) * grain;
				const uint32_t end = std::min( nMuscles, begin + grain );
				for ( uint32_t m = begin; m < end; ++m ) {
					const float u =
						( m < input.excitations01.size() ) ? input.excitations01[m] : scratchExcitation_[m];
					const float fat =
						( m < input.fatigueForceScale01.size() ) ? input.fatigueForceScale01[m] : 1.0f;
					integrateSingleMuscleSubstep( m, dtSub, u, fat, input.segmentPoses, scratchWrapWorld_,
												  input.bypassWrapping, doFdMoment );
				}
			};

			if ( maxThreads > 1u && numChunks > 1u ) {
				engine::core::allCoreTeam().parallelForDeterministic( numChunks, runChunk, maxThreads );
			} else {
				for ( uint32_t c = 0u; c < numChunks; ++c ) {
					runChunk( c );
				}
			}
		}

		// Canonical index-ordered torque & summary reduction (guarantees 1T == 18T bitwise equality!).
		for ( auto& jt : jointTorques_ ) {
			jt = JointTorqueAccum{};
		}
		computeGravitationalJointTorques( input.segmentPoses, jointTorques_, scratchSubtreeMassKg_,
										  scratchSubtreeComNum_ );

		for ( uint32_t m = 0u; m < nMuscles; ++m ) {
			const MusculotendonDef& def = muscleDefs_[m];
			const MusculotendonState& st = muscleStates_[m];
			if ( st.wrapped ) {
				++summary.wrappedMuscleCount;
			}
			summary.totalTendonForceN += st.tendonForceN;
			summary.totalElasticEnergyJ += st.tendonElasticEnergyJ;
			summary.totalEccentricBrakingPowerW += st.eccentricBrakingPowerW;
			summary.totalConcentricWorkPowerW += st.concentricWorkPowerW;
			summary.totalMetabolicPowerW += st.metabolicPowerW;
			summary.peakTendonStrain = std::max( summary.peakTendonStrain, st.tendonStrain );

			if ( def.primaryJointIndex < jointTorques_.size() ) {
				JointTorqueAccum& jt = jointTorques_[def.primaryJointIndex];
				jt.muscleTorquePrimaryNm += st.jointTorqueNm;
				jt.muscleTorqueWorldNm += st.torqueWorldNm;
				// Co-contraction joint rotational stiffness: K_joint = sum(r^2 * k_mt) boosted when
				// antagonist is simultaneously active!
				float antBoost = 1.0f;
				if ( def.antagonistMuscleIndex < nMuscles ) {
					antBoost += 0.5f * std::min( st.activation01,
												 muscleStates_[def.antagonistMuscleIndex].activation01 );
				}
				jt.coContractionJointStiffnessNmPerRad +=
					( st.momentArmM * st.momentArmM ) * st.coContractionStiffnessNPerM * antBoost;
			}
		}

		for ( size_t j = 0u; j < joints_.size(); ++j ) {
			const SynovialJointDef& jnt = joints_[j];
			JointTorqueAccum& jt = jointTorques_[j];
			float passiveTau = 0.0f;
			if ( j < input.jointAnglesRad.size() ) {
				const float q = input.jointAnglesRad[j];
				const float qd = ( j < input.jointVelocitiesRadS.size() ) ? input.jointVelocitiesRadS[j] : 0.0f;
				if ( q < jnt.minPrimaryRad ) {
					passiveTau += ( jnt.minPrimaryRad - q ) * jnt.passiveStiffnessNmPerRad * 4.0f;
				} else if ( q > jnt.maxPrimaryRad ) {
					passiveTau += ( jnt.maxPrimaryRad - q ) * jnt.passiveStiffnessNmPerRad * 4.0f;
				}
				passiveTau -= qd * jnt.passiveDampingNmsPerRad;
			}
			jt.passiveLigamentTorqueNm = passiveTau;
			jt.netTorquePrimaryNm =
				jt.muscleTorquePrimaryNm + jt.gravitationalTorquePrimaryNm + jt.passiveLigamentTorqueNm;
		}

		summary.substepsExecuted = substeps;
		return summary;
	}

	// 18-Core Deterministic Multi-Character Batch Solver (1T == 18T bitwise identical, 0 steady-state allocs!).
	static void stepBatchParallel( std::span<MusculotendonRig*> rigs,
								   std::span<const MusculotendonStepInput> inputs,
								   std::span<MusculotendonStepSummary> outSummaries, float frameDtSec,
								   uint32_t maxThreads = 0u ) noexcept {
		const size_t n = std::min( { rigs.size(), inputs.size(), outSummaries.size() } );
		if ( n == 0u ) {
			return;
		}
		if ( n == 1u ) {
			if ( rigs[0] != nullptr ) {
				outSummaries[0] = rigs[0]->step( inputs[0], frameDtSec, maxThreads );
			}
			return;
		}
		if ( maxThreads == 1u ) {
			for ( size_t i = 0u; i < n; ++i ) {
				if ( rigs[i] != nullptr ) {
					outSummaries[i] = rigs[i]->step( inputs[i], frameDtSec, 1u );
				}
			}
			return;
		}
		engine::core::allCoreTeam().parallelForDeterministic(
			n,
			[&]( size_t i ) noexcept {
				if ( rigs[i] != nullptr ) {
					outSummaries[i] = rigs[i]->step( inputs[i], frameDtSec, 1u );
				}
			},
			maxThreads );
	}
};

// ============================================================================
// Reusable Peer-Reviewed Anatomical Atlas Builders (Zero Hard Caps!)
// ============================================================================

struct BuiltAtlasPose {
	MusculotendonRig rig{};
	std::vector<SegmentPose> restPoses{};
	uint32_t pelvisSegment = 0u;
	uint32_t kneeRightJoint = 0u;
	uint32_t ankleRightJoint = 0u;
	uint32_t shoulderRightJoint = 0u;
	uint32_t elbowRightJoint = 0u;
	uint32_t achillesRightMuscle = 0u;
	uint32_t quadricepsRightMuscle = 0u;
	uint32_t bicepsRightMuscle = 0u;
};

// Builds a reusable 226-compartment, 112+-line-of-pull human athletic atlas grounded in:
//   - Bruno et al. (17 thoracolumbar spine segments L5..L1 + T12..T1)
//   - Moltubakk et al. (55 mm medial gastrocnemius fascicle, 207 mm Achilles, 230 N/mm @ 54 kg)
//   - Riem et al. & Female Sprint MRI regional muscle volumes & separated unladen vs. carried mass
//   - All 7 SynovialJointKind categories + analytical Cylinder/Sphere/Ellipsoid/Retinaculum wrap surfaces.
[[nodiscard]] inline BuiltAtlasPose buildHumanAthleticAtlas( const MusculotendonAnatomyConfig& cfg,
															 float unladenBodyMassKg = 70.0f,
															 float carriedMassKg = 5.0f ) {
	BuiltAtlasPose out{};
	out.rig.reserveFromConfig( cfg );

	// Baseline MRI segment geometry and regional muscle volumes below are anchored to the 54 kg
	// reference dataset, while Achilles stiffness scales relative to `cfg.referenceBodyMassKg`.
	constexpr float kAtlasMriBaselineMassKg = 54.0f;
	const float atlasMassScale = std::max( 0.25f, unladenBodyMassKg / kAtlasMriBaselineMassKg );
	const float lengthScale = std::cbrt( atlasMassScale );
	const float tendonMassScale = std::max( 0.25f, unladenBodyMassKg / std::max( 1.0f, cfg.referenceBodyMassKg ) );
	const float tendonStiffScale = std::cbrt( tendonMassScale );
	const float volScale = atlasMassScale;

	auto addSeg = [&]( uint32_t parent, AnatomicalRegion reg, float massFrac, V3 worldPosCm,
					   float carryFrac = 0.0f, V3 carryOffCm = V3{ 0.f, 0.f, 0.f } ) -> uint32_t {
		BodySegmentDef seg{};
		seg.parentSegment = parent;
		seg.region = reg;
		seg.segmentBodyMassKg = unladenBodyMassKg * massFrac;
		seg.carriedMassKg = carriedMassKg * carryFrac;
		seg.restOffsetLocalCm = worldPosCm;
		seg.bodyComLocalCm = V3{ 0.f, 0.f, 0.f };
		seg.carriedComLocalCm = carryOffCm;
		const uint32_t idx = out.rig.addSegment( seg );
		out.restPoses.push_back( SegmentPose{ worldPosCm * lengthScale, Quat::identity() } );
		return idx;
	};

	auto addJnt = [&]( SynovialJointKind kind, uint32_t parent, uint32_t child, V3 axis1, float minA,
					   float maxA, float stiff, float flexCouple = 0.0f ) -> uint32_t {
		SynovialJointDef j{};
		j.kind = kind;
		j.parentSegment = parent;
		j.childSegment = child;
		const V3 pPos = ( parent < out.restPoses.size() ) ? out.restPoses[parent].posCm : V3{ 0.f, 0.f, 0.f };
		const V3 cPos = out.restPoses[child].posCm;
		j.anchorInParentCm = cPos - pPos;
		j.axisPrimary = axis1;
		j.minPrimaryRad = minA;
		j.maxPrimaryRad = maxA;
		j.passiveStiffnessNmPerRad = stiff;
		j.flexionAxialAllowanceRatio = flexCouple;
		return out.rig.addJoint( j );
	};

	// 1. Axial Skeleton: Pelvis + 5 Lumbar (L5..L1) + 12 Thoracic (T12..T1) + Cervical + Head (20 segments)
	const uint32_t segPelvis = addSeg( kInvalidBioIndex, AnatomicalRegion::PelvisHip, 0.136f,
									   V3{ 0.f, 0.f, 92.0f }, 0.35f, V3{ -2.f, 0.f, -4.f } );
	out.pelvisSegment = segPelvis;

	std::array<uint32_t, 17> segSpine{};
	uint32_t prevSeg = segPelvis;
	for ( uint32_t v = 0u; v < 17u; ++v ) {
		const float zCm = 97.0f + float( v ) * 2.55f;
		const float massFrac = ( v < 5u ) ? 0.014f : 0.0195f;
		const float carryFrac = ( v == 10u ) ? 0.40f : 0.0f; // Torso garment/pack carried load on mid-thorax
		segSpine[v] = addSeg( prevSeg, AnatomicalRegion::Trunk, massFrac, V3{ -1.5f, 0.f, zCm }, carryFrac,
							  V3{ -6.f, 0.f, 0.f } );
		(void)addJnt( SynovialJointKind::Coupled, prevSeg, segSpine[v], V3{ 0.f, 1.f, 0.f }, -0.14f, 0.18f,
					  22.0f );
		prevSeg = segSpine[v];
	}
	const uint32_t segThoraxTop = segSpine[16];
	const uint32_t segNeck =
		addSeg( segThoraxTop, AnatomicalRegion::NeckHead, 0.020f, V3{ -0.5f, 0.f, 145.0f } );
	(void)addJnt( SynovialJointKind::Pivot, segThoraxTop, segNeck, V3{ 0.f, 0.f, 1.f }, -1.25f, 1.25f, 10.0f );
	const uint32_t segHead = addSeg( segNeck, AnatomicalRegion::NeckHead, 0.068f, V3{ 1.0f, 0.f, 155.0f } );
	(void)addJnt( SynovialJointKind::Condyloid, segNeck, segHead, V3{ 0.f, 1.f, 0.f }, -0.75f, 0.75f, 9.0f );

	// 2. Bilateral Appendicular Skeleton (Clavicle, Scapula, Humerus, Forearm, Hand, Femur, Patella, Tibia,
	// Foot, Toes)
	std::array<uint32_t, 2> segClav{}, segScap{}, segHum{}, segFore{}, segHand{};
	std::array<uint32_t, 2> segFem{}, segPat{}, segTib{}, segFoot{}, segToe{};
	std::array<uint32_t, 2> jntShoulder{}, jntElbow{}, jntWrist{}, jntHip{}, jntKnee{}, jntAnkle{};
	std::array<uint32_t, 2> wrapHumeralHead{}, wrapFemoralCondyle{}, wrapWristRet{}, wrapAnkleRet{};

	for ( uint32_t side = 0u; side < 2u; ++side ) {
		const float sgn = ( side == 0u ) ? 1.0f : -1.0f; // 0 = Left (+Y), 1 = Right (-Y)
		segClav[side] =
			addSeg( segThoraxTop, AnatomicalRegion::ShoulderArm, 0.008f, V3{ 2.0f, sgn * 8.0f, 139.0f } );
		(void)addJnt( SynovialJointKind::Saddle, segThoraxTop, segClav[side], V3{ 1.f, 0.f, 0.f }, -0.35f,
					  0.60f, 12.0f );

		segScap[side] =
			addSeg( segClav[side], AnatomicalRegion::ShoulderArm, 0.012f, V3{ -5.5f, sgn * 13.0f, 134.0f } );
		(void)addJnt( SynovialJointKind::Gliding, segClav[side], segScap[side], V3{ 1.f, 0.f, 0.f }, -0.45f,
					  0.95f, 11.0f );

		segHum[side] =
			addSeg( segScap[side], AnatomicalRegion::ShoulderArm, 0.028f, V3{ 0.0f, sgn * 17.5f, 134.0f } );
		jntShoulder[side] = addJnt( SynovialJointKind::BallAndSocket, segScap[side], segHum[side],
									V3{ 0.f, 1.f, 0.f }, -1.0f, 3.0f, 14.0f );

		segFore[side] =
			addSeg( segHum[side], AnatomicalRegion::ForearmHand, 0.016f, V3{ 0.0f, sgn * 17.5f, 105.0f } );
		jntElbow[side] = addJnt( SynovialJointKind::Hinge, segHum[side], segFore[side], V3{ 0.f, 1.f, 0.f },
								 0.0f, 2.53f, 10.0f );

		const float handCarry = ( side == 1u ) ? 0.15f : 0.0f; // Optional held tool/weapon in right hand
		segHand[side] = addSeg( segFore[side], AnatomicalRegion::ForearmHand, 0.006f,
								V3{ 0.5f, sgn * 17.5f, 80.0f }, handCarry, V3{ 12.f, 0.f, 0.f } );
		jntWrist[side] = addJnt( SynovialJointKind::Condyloid, segFore[side], segHand[side],
								 V3{ 0.f, 1.f, 0.f }, -1.2f, 1.2f, 6.0f );

		segFem[side] = addSeg( segPelvis, AnatomicalRegion::Thigh, 0.102f, V3{ 0.0f, sgn * 9.5f, 88.0f } );
		jntHip[side] = addJnt( SynovialJointKind::BallAndSocket, segPelvis, segFem[side], V3{ 0.f, 1.f, 0.f },
							   -0.52f, 2.18f, 24.0f );

		segPat[side] = addSeg( segFem[side], AnatomicalRegion::Thigh, 0.003f, V3{ 4.5f, sgn * 9.5f, 48.0f } );
		(void)addJnt( SynovialJointKind::Gliding, segFem[side], segPat[side], V3{ 0.f, 1.f, 0.f }, -0.4f, 0.4f,
					  15.0f );

		segTib[side] =
			addSeg( segFem[side], AnatomicalRegion::CalfAnkle, 0.046f, V3{ 0.0f, sgn * 9.5f, 47.0f } );
		jntKnee[side] = addJnt( SynovialJointKind::Condyloid, segFem[side], segTib[side], V3{ 0.f, 1.f, 0.f },
								0.0f, 2.55f, 18.0f, 0.35f );

		const float bootCarry = 0.05f; // Footwear mass per foot
		segFoot[side] = addSeg( segTib[side], AnatomicalRegion::FootDigit, 0.013f, V3{ 0.0f, sgn * 9.5f, 8.0f },
								bootCarry, V3{ 4.f, 0.f, -4.f } );
		jntAnkle[side] = addJnt( SynovialJointKind::Hinge, segTib[side], segFoot[side], V3{ 0.f, 1.f, 0.f },
								 -0.95f, 0.55f, 16.0f );

		segToe[side] =
			addSeg( segFoot[side], AnatomicalRegion::FootDigit, 0.002f, V3{ 14.5f, sgn * 9.5f, 1.5f } );
		(void)addJnt( SynovialJointKind::Hinge, segFoot[side], segToe[side], V3{ 0.f, 1.f, 0.f }, -0.35f, 1.25f,
					  4.0f );

		// Analytical Wrapping Obstacles on this side:
		wrapHumeralHead[side] = out.rig.addWrapSurface( WrapSurfaceDef{
			WrapSurfaceKind::Sphere,
			segHum[side],
			V3{ 0.f, 0.f, 0.f },
			V3{ 0.f, 0.f, 1.f },
			V3{ 0.f, sgn, 0.4f },
			V3{ 2.8f * lengthScale, 2.8f * lengthScale, 2.8f * lengthScale },
			1.0f,
		} );
		wrapFemoralCondyle[side] = out.rig.addWrapSurface( WrapSurfaceDef{
			WrapSurfaceKind::Cylinder,
			segFem[side],
			V3{ 0.f, 0.f, -40.5f * lengthScale },
			V3{ 0.f, 1.f, 0.f },
			V3{ 1.f, 0.f, 0.f }, // Anterior patellar groove wrap!
			V3{ 3.6f * lengthScale, 3.6f * lengthScale, 3.6f * lengthScale },
			1.0f,
		} );
		wrapWristRet[side] = out.rig.addWrapSurface( WrapSurfaceDef{
			WrapSurfaceKind::Retinaculum,
			segFore[side],
			V3{ 0.f, 0.f, -24.0f * lengthScale },
			V3{ 0.f, 0.f, 1.f },
			V3{ 1.f, 0.f, 0.f },
			V3{ 2.2f * lengthScale, 2.2f * lengthScale, 2.2f * lengthScale },
			1.0f,
		} );
		wrapAnkleRet[side] = out.rig.addWrapSurface( WrapSurfaceDef{
			WrapSurfaceKind::Retinaculum,
			segTib[side],
			V3{ 1.5f * lengthScale, 0.f, -37.0f * lengthScale },
			V3{ 0.f, 0.f, 1.f },
			V3{ 1.f, 0.f, 0.f },
			V3{ 2.8f * lengthScale, 2.8f * lengthScale, 2.8f * lengthScale },
			1.0f,
		} );
	}

	const uint32_t wrapThoraxEllipsoid = out.rig.addWrapSurface( WrapSurfaceDef{
		WrapSurfaceKind::Ellipsoid,
		segSpine[10],
		V3{ 2.0f * lengthScale, 0.f, 0.f },
		V3{ 0.f, 0.f, 1.f },
		V3{ 1.f, 0.f, 0.f },
		V3{ 10.5f * lengthScale, 14.0f * lengthScale, 16.5f * lengthScale },
		1.0f,
	} );

	out.kneeRightJoint = jntKnee[1];
	out.ankleRightJoint = jntAnkle[1];
	out.shoulderRightJoint = jntShoulder[1];
	out.elbowRightJoint = jntElbow[1];

	// Helper to register calibrated muscle compartments cleanly.
	uint32_t nextLineId = 0u;
	auto addCompartment = [&]( uint32_t lineId, AnatomicalRegion reg, uint32_t origB, V3 origL, uint32_t insB,
							   V3 insL, uint32_t jntIdx, float volCm3, float lOptM, float lTsM, float pennDeg,
							   float stiffOverrideNPerM, float tauAct, float tauDeact, float radiusCm,
							   float tendonFrac, bool tendonProminent,
							   uint32_t wrapIdx = kInvalidBioIndex ) -> uint32_t {
		MusculotendonDef d{};
		d.lineOfPullId = lineId;
		d.region = reg;
		d.originBone = origB;
		d.insertionBone = insB;
		d.originLocalCm = origL * lengthScale;
		d.insertionLocalCm = insL * lengthScale;
		d.primaryJointIndex = jntIdx;
		d.volumeM3 = ( volCm3 * volScale ) * 1.0e-6f;
		d.optimalFiberLengthM = lOptM * lengthScale;
		d.tendonSlackLengthM = lTsM * lengthScale;
		d.pennationAtOptRad = pennDeg * kBioDegToRad;
		d.peakIsometricForceN = 0.0f; // Derived via exact V / (Lf/sigma + Lt/(E*eps)) formula!
		d.tendonStiffnessNPerM = stiffOverrideNPerM;
		d.tendonStrainAtF0 = cfg.defaultTendonStrainAtF0;
		d.activationTauSec = tauAct;
		d.deactivationTauSec = tauDeact;
		d.maxContractionVelLoptS = cfg.defaultMaxContractionVelLoptS;
		d.maxEccentricMultiplier = cfg.defaultMaxEccentricMultiplier;
		d.muscleMassKg = d.volumeM3 * cfg.muscleDensityKgM3 * 0.96f;
		d.tendonMassKg = d.volumeM3 * cfg.tendonDensityKgM3 * 0.04f;
		d.restBellyRadiusCm = radiusCm * lengthScale;
		d.tendonDistalFraction = tendonFrac;
		d.isTendonProminent = tendonProminent;
		if ( wrapIdx != kInvalidBioIndex ) {
			const uint32_t arr[1] = { wrapIdx };
			return out.rig.addMuscle( d, {}, arr );
		}
		return out.rig.addMuscle( d );
	};

	// ------------------------------------------------------------------------
	// Build Exact 226 Calibrated Compartments Across 112+ Lines of Pull:
	//   A. Axial & Trunk Wall (66 compartments: 30 multifidus slips + 20 long
	//      erector/rectus/oblique/QL/psoas + 6 waist transversus + 10 thorax/serratus)
	//   B. Neck & Shoulder Girdle (32 compartments: SCM, splenius, trap, lat, pec, deltoid, cuff)
	//   C. Arms & Forearms/Hands (40 compartments: biceps, brachialis, triceps, brachioradialis, wrist/digits)
	//   D. Pelvis, Thigh & Lower Leg/Foot (88 compartments: glutes, adductors, quads, hamstrings,
	//      Moltubakk medial/lateral gastroc + soleus Achilles, tibialis, peroneals, intrinsics)
	//   Total: 66 + 32 + 40 + 88 = 226 compartments!
	// ------------------------------------------------------------------------

	// A. Axial & Trunk (66 compartments)
	for ( uint32_t side = 0u; side < 2u; ++side ) {
		const float sgn = ( side == 0u ) ? 1.0f : -1.0f;
		// 15 lumbar/thoracic multifidus slips per side = 30 compartments (Riem: 161 cm3 / side total)
		for ( uint32_t slip = 0u; slip < 15u; ++slip ) {
			const uint32_t origSeg = ( slip < 2u ) ? segPelvis : segSpine[slip - 2u];
			const uint32_t insSeg = segSpine[std::min<uint32_t>( 16u, slip + 1u )];
			(void)addCompartment( nextLineId++, AnatomicalRegion::Trunk, origSeg, V3{ -4.2f, sgn * 2.2f, 0.f },
								  insSeg, V3{ -3.8f, sgn * 1.4f, 0.f }, std::min<uint32_t>( 16u, slip ), 10.7f,
								  0.045f, 0.030f, 18.0f, 0.0f, 0.026f, 0.068f, 1.25f, 0.22f, false );
		}
		// 5 long axial pairs per side x 2 compartments each = 20 compartments:
		// Erector spinae (370 cm3/side -> 2 slips), Rectus abdominis (208 cm3/side -> 2),
		// Ext oblique (146 cm3), Int oblique (110 cm3), Quadratus lumborum (42 cm3), Iliopsoas-trunk (120 cm3),
		// Plus 2 longissimus/iliocostalis slips
		struct TrunkSpec {
			uint32_t origS, insS;
			V3 oL, iL;
			float vol, lOpt, lTs, rad;
			uint32_t wrap;
		};
		const std::array<TrunkSpec, 10> trunkSpecs = { {
			{ segPelvis, segSpine[11], V3{ -5.0f, sgn * 3.5f, 2.f }, V3{ -5.0f, sgn * 3.8f, 0.f }, 185.f, 0.14f,
			  0.14f, 2.4f, kInvalidBioIndex },
			{ segSpine[3], segSpine[15], V3{ -4.8f, sgn * 4.2f, 0.f }, V3{ -4.5f, sgn * 4.0f, 0.f }, 185.f,
			  0.14f, 0.13f, 2.3f, kInvalidBioIndex },
			{ segPelvis, segSpine[8], V3{ 8.5f, sgn * 2.8f, -4.f }, V3{ 9.5f, sgn * 3.2f, 0.f }, 104.f, 0.13f,
			  0.08f, 1.6f, kInvalidBioIndex },
			{ segSpine[5], segSpine[12], V3{ 9.8f, sgn * 3.0f, 0.f }, V3{ 10.2f, sgn * 3.5f, 0.f }, 104.f,
			  0.12f, 0.07f, 1.6f, kInvalidBioIndex },
			{ segPelvis, segSpine[10], V3{ 4.0f, sgn * 11.5f, 0.f }, V3{ 7.0f, sgn * 11.0f, 0.f }, 73.f, 0.11f,
			  0.09f, 1.3f, wrapThoraxEllipsoid },
			{ segPelvis, segSpine[12], V3{ 2.0f, sgn * 12.0f, 1.f }, V3{ 8.5f, sgn * 9.5f, 0.f }, 73.f, 0.11f,
			  0.09f, 1.3f, wrapThoraxEllipsoid },
			{ segPelvis, segSpine[7], V3{ 3.0f, sgn * 10.5f, 0.f }, V3{ 6.5f, sgn * 9.0f, 0.f }, 55.f, 0.09f,
			  0.07f, 1.2f, kInvalidBioIndex },
			{ segPelvis, segSpine[9], V3{ 1.5f, sgn * 11.0f, 0.f }, V3{ 5.5f, sgn * 8.5f, 0.f }, 55.f, 0.09f,
			  0.07f, 1.2f, kInvalidBioIndex },
			{ segPelvis, segSpine[5], V3{ -2.5f, sgn * 6.5f, 0.f }, V3{ -2.0f, sgn * 5.0f, 0.f }, 42.f, 0.08f,
			  0.05f, 1.4f, kInvalidBioIndex },
			{ segSpine[2], segFem[side], V3{ 1.5f, sgn * 3.5f, 0.f }, V3{ 1.0f, sgn * 1.5f, -6.f }, 120.f,
			  0.11f, 0.10f, 2.0f, kInvalidBioIndex },
		} };
		for ( const auto& ts : trunkSpecs ) {
			(void)addCompartment( nextLineId++, AnatomicalRegion::Trunk, ts.origS, ts.oL, ts.insS, ts.iL, 2u,
								  ts.vol, ts.lOpt, ts.lTs, 8.0f, 0.0f, 0.024f, 0.064f, ts.rad, 0.25f, false,
								  ts.wrap );
		}
		// 3 waist-wrapping transversus abdominis bands per side = 6 compartments
		for ( uint32_t band = 0u; band < 3u; ++band ) {
			const uint32_t sIdx = 1u + band * 3u;
			(void)addCompartment( nextLineId++, AnatomicalRegion::Trunk, segSpine[sIdx],
								  V3{ -3.0f, sgn * 8.5f, 0.f }, segSpine[sIdx], V3{ 9.0f, sgn * 2.0f, 0.f },
								  sIdx, 28.0f, 0.10f, 0.05f, 4.0f, 0.0f, 0.022f, 0.058f, 0.9f, 0.20f, false,
								  wrapThoraxEllipsoid );
		}
		// 5 serratus anterior / intercostal / diaphragm slips per side = 10 compartments (Riem: 137 cm3/side)
		for ( uint32_t k = 0u; k < 5u; ++k ) {
			(void)addCompartment( nextLineId++, AnatomicalRegion::Trunk, segSpine[7u + k],
								  V3{ 4.0f, sgn * 11.5f, 0.f }, segScap[side],
								  V3{ -2.0f, sgn * 1.0f, -float( k ) * 1.8f }, 10u, 27.4f, 0.095f, 0.045f, 6.0f,
								  0.0f, 0.020f, 0.054f, 1.1f, 0.18f, false, wrapThoraxEllipsoid );
		}
	}

	// B. Neck & Shoulder Girdle (32 compartments: 16 per side)
	for ( uint32_t side = 0u; side < 2u; ++side ) {
		const float sgn = ( side == 0u ) ? 1.0f : -1.0f;
		// Sternocleidomastoid (Zheng et al.: 44.15 cm3 per side, split sternal + clavicular, tendon prominent!)
		(void)addCompartment( nextLineId++, AnatomicalRegion::NeckHead, segThoraxTop,
							  V3{ 6.5f, sgn * 1.2f, 2.f }, segHead, V3{ -1.5f, sgn * 6.0f, -3.f }, 17u, 22.1f,
							  0.115f, 0.055f, 5.0f, 0.0f, 0.015f, 0.045f, 1.15f, 0.35f, true );
		(void)addCompartment( nextLineId++, AnatomicalRegion::NeckHead, segClav[side],
							  V3{ 1.5f, sgn * 2.0f, 0.f }, segHead, V3{ -2.0f, sgn * 6.2f, -3.f }, 17u, 22.05f,
							  0.110f, 0.052f, 5.0f, 0.0f, 0.015f, 0.045f, 1.10f, 0.35f, true );
		// Splenius + levator scapulae (2 compartments)
		(void)addCompartment( nextLineId++, AnatomicalRegion::NeckHead, segThoraxTop,
							  V3{ -4.5f, sgn * 1.5f, -3.f }, segHead, V3{ -4.5f, sgn * 4.5f, -2.f }, 18u, 38.0f,
							  0.095f, 0.045f, 7.0f, 0.0f, 0.018f, 0.050f, 1.35f, 0.25f, false );
		(void)addCompartment( nextLineId++, AnatomicalRegion::NeckHead, segNeck, V3{ -2.0f, sgn * 2.5f, 1.f },
							  segScap[side], V3{ -1.5f, sgn * 1.0f, 3.f }, 18u, 26.0f, 0.085f, 0.040f, 7.0f,
							  0.0f, 0.018f, 0.050f, 1.15f, 0.25f, false );
		// Trapezius (Riem: 137 cm3 @ 54kg -> upper/mid/lower = 3 compartments)
		for ( uint32_t tp = 0u; tp < 3u; ++tp ) {
			const uint32_t origB = ( tp == 0u ) ? segNeck : ( tp == 1u ? segThoraxTop : segSpine[9] );
			(void)addCompartment( nextLineId++, AnatomicalRegion::ShoulderArm, origB,
								  V3{ -4.5f, sgn * 1.5f, 0.f }, segScap[side],
								  V3{ -1.0f, sgn * 3.5f, 2.0f - float( tp ) * 2.5f }, jntShoulder[side], 45.7f,
								  0.105f, 0.055f, 8.0f, 0.0f, 0.018f, 0.052f, 1.7f, 0.24f, false );
		}
		// Latissimus dorsi (Riem: 237 cm3 @ 54kg -> 2 compartments wrapping thorax!)
		for ( uint32_t ld = 0u; ld < 2u; ++ld ) {
			(void)addCompartment(
				nextLineId++, AnatomicalRegion::ShoulderArm, ( ld == 0u ) ? segSpine[4] : segSpine[9],
				V3{ -5.0f, sgn * 4.5f, 0.f }, segHum[side], V3{ 0.5f, -sgn * 1.2f, -4.5f }, jntShoulder[side],
				118.5f, 0.175f, 0.145f, 6.0f, 0.0f, 0.018f, 0.052f, 2.1f, 0.34f, false, wrapThoraxEllipsoid );
		}
		// Pectoralis major (2) + minor (1) (Riem: 173 + 27 cm3 @ 54kg)
		(void)addCompartment( nextLineId++, AnatomicalRegion::ShoulderArm, segClav[side],
							  V3{ 2.0f, sgn * 2.0f, -1.f }, segHum[side], V3{ 1.5f, 0.f, -5.0f },
							  jntShoulder[side], 86.5f, 0.135f, 0.075f, 8.0f, 0.0f, 0.016f, 0.048f, 2.1f, 0.28f,
							  false );
		(void)addCompartment( nextLineId++, AnatomicalRegion::ShoulderArm, segSpine[13],
							  V3{ 9.0f, sgn * 2.0f, 0.f }, segHum[side], V3{ 1.5f, 0.f, -5.5f },
							  jntShoulder[side], 86.5f, 0.145f, 0.080f, 8.0f, 0.0f, 0.016f, 0.048f, 2.1f, 0.28f,
							  false );
		(void)addCompartment( nextLineId++, AnatomicalRegion::ShoulderArm, segSpine[12],
							  V3{ 7.5f, sgn * 6.0f, 0.f }, segScap[side], V3{ 2.5f, sgn * 1.0f, 1.f },
							  jntShoulder[side], 27.0f, 0.075f, 0.045f, 9.0f, 0.0f, 0.017f, 0.050f, 1.2f, 0.25f,
							  false );
		// Deltoid ant/mid/post (3 compartments wrapping humeral head sphere! Riem: 235 cm3 @ 54kg)
		const std::array<V3, 3> deltOrig = {
			V3{ 2.0f, sgn * 6.5f, 1.f },
			V3{ 0.0f, sgn * 5.0f, 2.f },
			V3{ -3.5f, sgn * 3.0f, 1.f },
		};
		for ( uint32_t d = 0u; d < 3u; ++d ) {
			(void)addCompartment( nextLineId++, AnatomicalRegion::ShoulderArm,
								  ( d == 0u ) ? segClav[side] : segScap[side], deltOrig[d], segHum[side],
								  V3{ 0.f, sgn * 1.5f, -11.5f }, jntShoulder[side], 78.3f, 0.095f, 0.075f,
								  20.0f, 0.0f, 0.015f, 0.046f, 2.3f, 0.30f, false, wrapHumeralHead[side] );
		}
		// Rotator cuff aggregate (infraspinatus/supraspinatus/subscapularis = 1 compartment wrapping humeral
		// head)
		(void)addCompartment( nextLineId++, AnatomicalRegion::ShoulderArm, segScap[side],
							  V3{ -1.0f, sgn * 2.0f, -1.f }, segHum[side], V3{ 0.5f, sgn * 2.5f, 0.5f },
							  jntShoulder[side], 92.0f, 0.068f, 0.048f, 16.0f, 0.0f, 0.016f, 0.048f, 1.8f,
							  0.32f, false, wrapHumeralHead[side] );
	}

	// C. Arms, Forearms & Hands (40 compartments: 20 per side)
	for ( uint32_t side = 0u; side < 2u; ++side ) {
		const float sgn = ( side == 0u ) ? 1.0f : -1.0f;
		// Biceps brachii long & short heads (Riem: 87 cm3 @ 54kg)
		const uint32_t bicLong = addCompartment(
			nextLineId++, AnatomicalRegion::ShoulderArm, segScap[side], V3{ 1.5f, sgn * 4.5f, 0.5f },
			segFore[side], V3{ 2.2f, 0.f, -3.5f }, jntElbow[side], 46.0f, 0.115f, 0.195f, 0.0f, 0.0f, 0.014f,
			0.044f, 1.9f, 0.42f, true, wrapHumeralHead[side] );
		(void)addCompartment( nextLineId++, AnatomicalRegion::ShoulderArm, segScap[side],
							  V3{ 2.2f, sgn * 3.0f, 0.f }, segFore[side], V3{ 2.0f, 0.f, -3.5f },
							  jntElbow[side], 41.0f, 0.125f, 0.180f, 0.0f, 0.0f, 0.014f, 0.044f, 1.8f, 0.40f,
							  false );
		if ( side == 1u ) {
			out.bicepsRightMuscle = bicLong;
		}
		// Brachialis (Riem: 79 cm3 @ 54kg)
		(void)addCompartment( nextLineId++, AnatomicalRegion::ShoulderArm, segHum[side],
							  V3{ 1.2f, 0.f, -14.0f }, segFore[side], V3{ 1.8f, 0.f, -2.5f }, jntElbow[side],
							  79.0f, 0.086f, 0.054f, 12.0f, 0.0f, 0.015f, 0.046f, 1.85f, 0.28f, false );
		// Triceps brachii long / lateral / medial (~2.7x biceps per Riem = 233 cm3 @ 54kg)
		const uint32_t triLong = addCompartment( nextLineId++, AnatomicalRegion::ShoulderArm, segScap[side],
												 V3{ -1.5f, sgn * 4.0f, -2.0f }, segFore[side],
												 V3{ -2.4f, 0.f, 1.5f }, jntElbow[side], 92.0f, 0.118f, 0.185f,
												 14.0f, 0.0f, 0.015f, 0.046f, 2.3f, 0.40f, true );
		out.rig.linkAntagonistPair( bicLong, triLong );
		(void)addCompartment( nextLineId++, AnatomicalRegion::ShoulderArm, segHum[side],
							  V3{ -1.6f, sgn * 1.2f, -8.0f }, segFore[side], V3{ -2.4f, 0.f, 1.5f },
							  jntElbow[side], 84.0f, 0.095f, 0.145f, 16.0f, 0.0f, 0.015f, 0.046f, 2.2f, 0.38f,
							  false );
		(void)addCompartment( nextLineId++, AnatomicalRegion::ShoulderArm, segHum[side],
							  V3{ -1.4f, -sgn * 0.8f, -15.0f }, segFore[side], V3{ -2.2f, 0.f, 1.5f },
							  jntElbow[side], 57.0f, 0.082f, 0.095f, 14.0f, 0.0f, 0.015f, 0.046f, 1.8f, 0.34f,
							  false );
		// Brachioradialis (Riem: 37 cm3 @ 54kg) + pronator teres + supinator (3 compartments)
		(void)addCompartment( nextLineId++, AnatomicalRegion::ForearmHand, segHum[side],
							  V3{ 0.5f, sgn * 2.0f, -22.0f }, segFore[side], V3{ 1.2f, sgn * 1.5f, -22.0f },
							  jntElbow[side], 37.0f, 0.165f, 0.115f, 4.0f, 0.0f, 0.014f, 0.042f, 1.45f, 0.38f,
							  true );
		(void)addCompartment( nextLineId++, AnatomicalRegion::ForearmHand, segHum[side],
							  V3{ 0.5f, -sgn * 2.0f, -26.0f }, segFore[side], V3{ 0.5f, sgn * 1.0f, -11.0f },
							  jntElbow[side], 24.0f, 0.056f, 0.085f, 10.0f, 0.0f, 0.014f, 0.042f, 1.15f, 0.35f,
							  false );
		(void)addCompartment( nextLineId++, AnatomicalRegion::ForearmHand, segFore[side],
							  V3{ -1.2f, -sgn * 1.0f, -3.0f }, segFore[side], V3{ 1.0f, sgn * 1.2f, -8.0f },
							  jntElbow[side], 18.0f, 0.042f, 0.032f, 8.0f, 0.0f, 0.014f, 0.042f, 1.0f, 0.25f,
							  false );
		// 11 wrist/finger flexor & extensor compartments threading through wrist retinaculum!
		for ( uint32_t f = 0u; f < 11u; ++f ) {
			const bool isExtensor = ( f >= 6u );
			const float ap = isExtensor ? -1.4f : 1.4f;
			const float lat = ( float( f % 5u ) - 2.0f ) * 0.55f * sgn;
			(void)addCompartment( nextLineId++, AnatomicalRegion::ForearmHand, segFore[side],
								  V3{ ap, lat, -4.0f - float( f % 3u ) * 2.0f }, segHand[side],
								  V3{ ap * 0.7f, lat * 1.1f, -5.5f }, jntWrist[side], 24.5f, 0.068f, 0.205f,
								  10.0f, 0.0f, 0.013f, 0.040f, 0.95f, 0.62f, true, wrapWristRet[side] );
		}
	}

	// D. Pelvis, Thigh, Calf & Foot (88 compartments: 44 per side)
	for ( uint32_t side = 0u; side < 2u; ++side ) {
		const float sgn = ( side == 0u ) ? 1.0f : -1.0f;
		// Gluteus maximus (3), medius (3), minimus (2) (Female sprint MRI @ 54 kg: 765, 267, 137 cm3)
		for ( uint32_t g = 0u; g < 3u; ++g ) {
			(void)addCompartment( nextLineId++, AnatomicalRegion::PelvisHip, segPelvis,
								  V3{ -7.5f, sgn * ( 4.0f + float( g ) * 2.5f ), 3.0f - float( g ) * 3.0f },
								  segFem[side], V3{ -2.5f, sgn * 2.5f, -8.0f - float( g ) * 2.5f },
								  jntHip[side], 255.0f, 0.145f, 0.115f, 12.0f, 0.0f, 0.018f, 0.054f, 3.6f,
								  0.30f, false );
		}
		for ( uint32_t g = 0u; g < 3u; ++g ) {
			(void)addCompartment( nextLineId++, AnatomicalRegion::PelvisHip, segPelvis,
								  V3{ -2.0f + float( g ) * 2.5f, sgn * 12.5f, 6.0f }, segFem[side],
								  V3{ 0.0f, sgn * 4.2f, -1.5f }, jntHip[side], 89.0f, 0.065f, 0.068f, 18.0f,
								  0.0f, 0.017f, 0.052f, 2.4f, 0.34f, false );
		}
		for ( uint32_t g = 0u; g < 2u; ++g ) {
			(void)addCompartment( nextLineId++, AnatomicalRegion::PelvisHip, segPelvis,
								  V3{ 0.5f + float( g ) * 2.0f, sgn * 11.0f, 3.0f }, segFem[side],
								  V3{ 1.0f, sgn * 3.8f, -1.0f }, jntHip[side], 68.5f, 0.055f, 0.050f, 15.0f,
								  0.0f, 0.017f, 0.052f, 1.9f, 0.32f, false );
		}
		// Adductor magnus (3), longus (1), brevis (1), gracilis (1), tensor fasciae latae (1), sartorius (1),
		// iliacus (1), deep external rotators (2) = 11 pelvic/hip compartments
		for ( uint32_t ad = 0u; ad < 3u; ++ad ) {
			(void)addCompartment( nextLineId++, AnatomicalRegion::Thigh, segPelvis,
								  V3{ -1.5f, sgn * 3.0f, -6.5f }, segFem[side],
								  V3{ -1.0f, -sgn * 1.5f, -12.0f - float( ad ) * 9.0f }, jntHip[side], 167.4f,
								  0.125f, 0.135f, 11.0f, 0.0f, 0.018f, 0.054f, 2.7f, 0.34f, false );
		}
		for ( uint32_t h = 0u; h < 8u; ++h ) {
			const float ap = ( h < 4u ) ? 2.5f : -3.5f;
			const float lat = ( h == 3u ) ? ( sgn * 12.0f ) : ( sgn * ( 4.0f + float( h % 3u ) * 2.0f ) );
			(void)addCompartment( nextLineId++, AnatomicalRegion::Thigh, segPelvis, V3{ ap, lat, -2.0f },
								  segFem[side], V3{ ap * 0.5f, lat * 0.25f, -15.0f - float( h % 4u ) * 5.0f },
								  jntHip[side], 58.0f, 0.115f, 0.110f, 9.0f, 0.0f, 0.017f, 0.052f, 1.7f, 0.32f,
								  false );
		}

		// Quadriceps Femoris wrapping anterior femoral condyle cylinder! (8 compartments:
		// Rectus femoris 2, Vastus lateralis 2, Vastus intermedius 2, Vastus medialis 2)
		// Female sprint MRI @ 54 kg: RF 234, VL 531, VI 464, VM 326 cm3 per side!
		const std::array<float, 4> quadVols = { 117.0f, 265.5f, 232.0f, 163.0f };
		const std::array<float, 4> quadLat = { 0.0f, 3.2f, 0.0f, -2.8f };
		uint32_t firstQuad = kInvalidBioIndex;
		for ( uint32_t q = 0u; q < 8u; ++q ) {
			const uint32_t head = q / 2u;
			const uint32_t origB = ( head == 0u ) ? segPelvis : segFem[side];
			const V3 origL = ( head == 0u ) ? V3{ 5.5f, sgn * 9.5f, -1.0f }
											: V3{ 3.0f, sgn * quadLat[head], -6.0f - float( q % 2u ) * 8.0f };
			const uint32_t mId = addCompartment(
				nextLineId++, AnatomicalRegion::Thigh, origB, origL, segTib[side],
				V3{ 4.2f, sgn * ( quadLat[head] * 0.25f ), -5.5f }, jntKnee[side], quadVols[head], 0.088f,
				0.215f, 14.0f, 0.0f, 0.016f, 0.048f, 3.0f, 0.38f, ( head == 0u ), wrapFemoralCondyle[side] );
			if ( q == 0u ) {
				firstQuad = mId;
			}
			if ( side == 1u && q == 0u ) {
				out.quadricepsRightMuscle = mId;
			}
		}

		// Hamstrings (6 compartments: Semimembranosus 2, Semitendinosus 2, Biceps femoris LH + SH)
		// Female sprint MRI @ 54 kg: SM 216, ST 207, BFLH 175.5, BFSH 70.2 cm3!
		const std::array<float, 6> hamVols = { 108.0f, 108.0f, 103.5f, 103.5f, 175.5f, 70.2f };
		for ( uint32_t hm = 0u; hm < 6u; ++hm ) {
			const bool isShort = ( hm == 5u );
			const uint32_t origB = isShort ? segFem[side] : segPelvis;
			const V3 origL = isShort ? V3{ -2.2f, sgn * 1.5f, -18.0f }
									 : V3{ -5.5f, sgn * ( 7.5f + float( hm >= 4u ? 1.5f : -1.0f ) ), -6.5f };
			const V3 insL = V3{ -2.2f, sgn * ( hm >= 4u ? 2.5f : -2.2f ), -4.5f };
			const uint32_t hId =
				addCompartment( nextLineId++, AnatomicalRegion::Thigh, origB, origL, segTib[side], insL,
								jntKnee[side], hamVols[hm], 0.098f, 0.245f, 11.0f, 0.0f, 0.016f, 0.050f, 2.4f,
								0.44f, ( hm == 2u || hm == 4u ) );
			if ( hm == 0u && firstQuad != kInvalidBioIndex ) {
				out.rig.linkAntagonistPair( firstQuad, hId );
			}
		}

		// Calf & Achilles Tendon Complex (Moltubakk et al. calibrated!):
		// Medial gastroc (55 mm fascicle, 207 mm Achilles -> 25.96 cm series span, 230,000 N/m * (M/54)^(1/3)
		// aggregate across 3 calf paths -> medial gastroc + lateral gastroc + soleus = 4 compartments!)
		const float achillesTotalK = cfg.achillesReferenceStiffnessNPerM * tendonStiffScale;
		// Medial Gastrocnemius (Moltubakk exact 55 mm fascicle + 207 mm Achilles!)
		const uint32_t medGastroc = addCompartment(
			nextLineId++, AnatomicalRegion::CalfAnkle, segTib[side], V3{ -2.8f, -sgn * 1.6f, -15.5f },
			segFoot[side], V3{ -5.5f, 0.0f, -2.5f }, jntAnkle[side], 237.6f, 0.055f, 0.207f, 17.0f,
			achillesTotalK * 0.40f, 0.015f, 0.048f, 2.65f, 0.54f, true );
		if ( side == 1u ) {
			out.achillesRightMuscle = medGastroc;
		}
		// Lateral Gastrocnemius
		(void)addCompartment( nextLineId++, AnatomicalRegion::CalfAnkle, segTib[side],
							  V3{ -2.8f, sgn * 1.8f, -15.2f }, segFoot[side], V3{ -5.5f, 0.0f, -2.5f },
							  jntAnkle[side], 141.5f, 0.059f, 0.210f, 14.0f, achillesTotalK * 0.22f, 0.015f,
							  0.048f, 2.2f, 0.55f, true );
		// Soleus (2 deep/superficial compartments, Female sprint MRI 328 cm3)
		(void)addCompartment( nextLineId++, AnatomicalRegion::CalfAnkle, segTib[side],
							  V3{ -2.8f, -sgn * 1.0f, -15.8f }, segFoot[side], V3{ -5.5f, 0.0f, -2.5f },
							  jntAnkle[side], 164.0f, 0.042f, 0.215f, 25.0f, achillesTotalK * 0.19f, 0.019f,
							  0.058f, 2.6f, 0.52f, true );
		(void)addCompartment( nextLineId++, AnatomicalRegion::CalfAnkle, segTib[side],
							  V3{ -2.8f, sgn * 1.2f, -15.8f }, segFoot[side], V3{ -5.5f, 0.0f, -2.5f },
							  jntAnkle[side], 164.0f, 0.042f, 0.215f, 25.0f, achillesTotalK * 0.19f, 0.019f,
							  0.058f, 2.6f, 0.52f, true );

		// Anterior/Lateral Shin & Foot Intrinsics (7 compartments, threading through ankle retinaculum!)
		// Tibialis anterior (Riem: 77 cm3 @ 54kg), Tibialis posterior, Peroneus longus/brevis,
		// Extensor hallucis/digitorum longus, Flexor digitorum/hallucis longus, Foot intrinsic arch
		const std::array<float, 7> shinVols = { 77.0f, 52.0f, 44.0f, 26.0f, 32.0f, 36.0f, 28.0f };
		for ( uint32_t sh = 0u; sh < 7u; ++sh ) {
			const bool isAnt = ( sh == 0u || sh == 4u );
			const uint32_t insB = ( sh >= 4u ) ? segToe[side] : segFoot[side];
			const V3 origL =
				V3{ isAnt ? 2.4f : -1.5f, sgn * ( sh == 2u || sh == 3u ? 2.2f : -0.8f ), -8.0f - float( sh ) };
			const V3 insL = V3{ isAnt ? 5.0f : 2.0f, sgn * ( sh == 2u ? 1.8f : -1.2f ), -1.0f };
			const uint32_t shId =
				addCompartment( nextLineId++, AnatomicalRegion::CalfAnkle, segTib[side], origL, insB, insL,
								jntAnkle[side], shinVols[sh], 0.068f, 0.225f, 10.0f, 0.0f, 0.015f, 0.046f,
								1.45f, 0.58f, true, isAnt ? wrapAnkleRet[side] : kInvalidBioIndex );
			if ( sh == 0u ) {
				out.rig.linkAntagonistPair( medGastroc, shId );
			}
		}
	}

	out.rig.initializeRestLengthsFromPose( out.restPoses );
	return out;
}

// Builds a reusable digitigrade quadruped predator atlas (96 compartments, elongated spring calcaneal tendon!).
[[nodiscard]] inline BuiltAtlasPose buildQuadrupedAtlas( const MusculotendonAnatomyConfig& cfg,
														 float unladenBodyMassKg = 68.0f,
														 float carriedMassKg = 0.0f ) {
	BuiltAtlasPose out{};
	out.rig.reserveFromConfig( cfg );
	const float massScale = std::max( 0.25f, unladenBodyMassKg / 68.0f );
	const float lenScale = std::cbrt( massScale );

	auto addSeg = [&]( uint32_t parent, AnatomicalRegion reg, float massFrac, V3 worldPosCm ) -> uint32_t {
		BodySegmentDef seg{};
		seg.parentSegment = parent;
		seg.region = reg;
		seg.segmentBodyMassKg = unladenBodyMassKg * massFrac;
		seg.carriedMassKg = carriedMassKg * ( parent == kInvalidBioIndex ? 1.0f : 0.0f );
		seg.restOffsetLocalCm = worldPosCm;
		const uint32_t idx = out.rig.addSegment( seg );
		out.restPoses.push_back( SegmentPose{ worldPosCm * lenScale, Quat::identity() } );
		return idx;
	};
	auto addJnt = [&]( SynovialJointKind kind, uint32_t p, uint32_t c, V3 ax, float lo, float hi ) -> uint32_t {
		SynovialJointDef j{};
		j.kind = kind;
		j.parentSegment = p;
		j.childSegment = c;
		j.anchorInParentCm = out.restPoses[c].posCm - out.restPoses[p].posCm;
		j.axisPrimary = ax;
		j.minPrimaryRad = lo;
		j.maxPrimaryRad = hi;
		return out.rig.addJoint( j );
	};

	const uint32_t pelvis =
		addSeg( kInvalidBioIndex, AnatomicalRegion::PelvisHip, 0.14f, V3{ -42.f, 0.f, 76.f } );
	out.pelvisSegment = pelvis;
	const uint32_t lumbar = addSeg( pelvis, AnatomicalRegion::Trunk, 0.14f, V3{ -18.f, 0.f, 78.f } );
	(void)addJnt( SynovialJointKind::Coupled, pelvis, lumbar, V3{ 0.f, 1.f, 0.f }, -0.65f, 0.75f );
	const uint32_t thorax = addSeg( lumbar, AnatomicalRegion::Trunk, 0.20f, V3{ 16.f, 0.f, 79.f } );
	(void)addJnt( SynovialJointKind::Coupled, lumbar, thorax, V3{ 0.f, 1.f, 0.f }, -0.35f, 0.45f );
	const uint32_t neck = addSeg( thorax, AnatomicalRegion::NeckHead, 0.05f, V3{ 42.f, 0.f, 88.f } );
	(void)addJnt( SynovialJointKind::Pivot, thorax, neck, V3{ 0.f, 0.f, 1.f }, -1.1f, 1.1f );
	const uint32_t head = addSeg( neck, AnatomicalRegion::NeckHead, 0.06f, V3{ 58.f, 0.f, 92.f } );
	(void)addJnt( SynovialJointKind::Condyloid, neck, head, V3{ 0.f, 1.f, 0.f }, -0.8f, 0.8f );
	const uint32_t tail = addSeg( pelvis, AnatomicalRegion::Trunk, 0.03f, V3{ -78.f, 0.f, 72.f } );
	(void)addJnt( SynovialJointKind::BallAndSocket, pelvis, tail, V3{ 0.f, 1.f, 0.f }, -1.2f, 1.2f );

	uint32_t lineId = 0u;
	auto addQuadMuscle = [&]( AnatomicalRegion reg, uint32_t oB, V3 oL, uint32_t iB, V3 iL, uint32_t jIdx,
							  float volCm3, float lOptM, float lTsM, float stiffNPerM, float radCm,
							  bool tendProm, uint32_t wrapIdx = kInvalidBioIndex ) -> uint32_t {
		MusculotendonDef d{};
		d.lineOfPullId = lineId++;
		d.region = reg;
		d.originBone = oB;
		d.insertionBone = iB;
		d.originLocalCm = oL * lenScale;
		d.insertionLocalCm = iL * lenScale;
		d.primaryJointIndex = jIdx;
		d.volumeM3 = volCm3 * massScale * 1.0e-6f;
		d.optimalFiberLengthM = lOptM * lenScale;
		d.tendonSlackLengthM = lTsM * lenScale;
		d.pennationAtOptRad = 14.0f * kBioDegToRad;
		d.peakIsometricForceN = 0.0f;
		d.tendonStiffnessNPerM = stiffNPerM;
		d.activationTauSec = cfg.defaultActivationTauSec;
		d.deactivationTauSec = cfg.defaultDeactivationTauSec;
		d.maxContractionVelLoptS = cfg.defaultMaxContractionVelLoptS;
		d.maxEccentricMultiplier = cfg.defaultMaxEccentricMultiplier;
		d.muscleMassKg = d.volumeM3 * cfg.muscleDensityKgM3 * 0.94f;
		d.tendonMassKg = d.volumeM3 * cfg.tendonDensityKgM3 * 0.06f;
		d.restBellyRadiusCm = radCm * lenScale;
		d.tendonDistalFraction = 0.58f;
		d.isTendonProminent = tendProm;
		if ( wrapIdx != kInvalidBioIndex ) {
			const uint32_t arr[1] = { wrapIdx };
			return out.rig.addMuscle( d, {}, arr );
		}
		return out.rig.addMuscle( d );
	};

	for ( uint32_t side = 0u; side < 2u; ++side ) {
		const float sgn = ( side == 0u ) ? 1.0f : -1.0f;
		// Forelimb
		const uint32_t scap =
			addSeg( thorax, AnatomicalRegion::ShoulderArm, 0.03f, V3{ 24.f, sgn * 14.f, 76.f } );
		(void)addJnt( SynovialJointKind::Gliding, thorax, scap, V3{ 0.f, 1.f, 0.f }, -0.7f, 0.7f );
		const uint32_t hum = addSeg( scap, AnatomicalRegion::ShoulderArm, 0.03f, V3{ 26.f, sgn * 15.f, 54.f } );
		const uint32_t jSh =
			addJnt( SynovialJointKind::BallAndSocket, scap, hum, V3{ 0.f, 1.f, 0.f }, -1.1f, 1.6f );
		const uint32_t rad = addSeg( hum, AnatomicalRegion::ForearmHand, 0.02f, V3{ 20.f, sgn * 15.f, 28.f } );
		const uint32_t jEl = addJnt( SynovialJointKind::Hinge, hum, rad, V3{ 0.f, 1.f, 0.f }, -0.1f, 2.2f );
		const uint32_t pawF = addSeg( rad, AnatomicalRegion::FootDigit, 0.01f, V3{ 24.f, sgn * 15.f, 4.f } );
		const uint32_t jWr =
			addJnt( SynovialJointKind::Condyloid, rad, pawF, V3{ 0.f, 1.f, 0.f }, -1.1f, 1.1f );

		// Hindlimb (digitigrade stifle + hock elastic catapult)
		const uint32_t fem = addSeg( pelvis, AnatomicalRegion::Thigh, 0.05f, V3{ -38.f, sgn * 14.f, 54.f } );
		const uint32_t jHip =
			addJnt( SynovialJointKind::BallAndSocket, pelvis, fem, V3{ 0.f, 1.f, 0.f }, -1.0f, 1.8f );
		const uint32_t tib = addSeg( fem, AnatomicalRegion::CalfAnkle, 0.03f, V3{ -48.f, sgn * 14.f, 28.f } );
		const uint32_t jStifle =
			addJnt( SynovialJointKind::Condyloid, fem, tib, V3{ 0.f, 1.f, 0.f }, 0.0f, 2.4f );
		const uint32_t hock = addSeg( tib, AnatomicalRegion::FootDigit, 0.02f, V3{ -42.f, sgn * 14.f, 4.f } );
		const uint32_t jHock = addJnt( SynovialJointKind::Hinge, tib, hock, V3{ 0.f, 1.f, 0.f }, -1.2f, 1.2f );

		const uint32_t wStifle = out.rig.addWrapSurface( WrapSurfaceDef{
			WrapSurfaceKind::Cylinder,
			fem,
			V3{ -8.f * lenScale, 0.f, -24.f * lenScale },
			V3{ 0.f, 1.f, 0.f },
			V3{ 1.f, 0.f, 0.f },
			V3{ 3.8f * lenScale, 3.8f * lenScale, 3.8f * lenScale },
			1.0f,
		} );

		if ( side == 1u ) {
			out.shoulderRightJoint = jSh;
			out.elbowRightJoint = jEl;
			out.kneeRightJoint = jStifle;
			out.ankleRightJoint = jHock;
		}

		// 48 compartments per side -> 96 total compartments across gallop spine, forelimb & hindlimb!
		for ( uint32_t k = 0u; k < 12u; ++k ) {
			(void)addQuadMuscle(
				AnatomicalRegion::Trunk, pelvis, V3{ 0.f, sgn * ( 3.f + float( k % 4u ) ), 3.f }, thorax,
				V3{ -4.f, sgn * ( 3.f + float( k % 4u ) ), 3.f }, 1u, 145.f, 0.14f, 0.22f, 0.0f, 2.6f, false );
		}
		for ( uint32_t k = 0u; k < 12u; ++k ) {
			const uint32_t jUse = ( k < 6u ) ? jSh : ( k < 10u ? jEl : jWr );
			const uint32_t oB = ( k < 6u ) ? thorax : ( k < 10u ? scap : rad );
			const uint32_t iB = ( k < 6u ) ? hum : ( k < 10u ? rad : pawF );
			(void)addQuadMuscle( AnatomicalRegion::ShoulderArm, oB, V3{ 2.f, sgn * 2.f, 4.f }, iB,
								 V3{ -2.f, 0.f, -6.f }, jUse, 130.f, 0.095f, 0.18f, 0.0f, 2.5f, ( k >= 10u ) );
		}
		for ( uint32_t k = 0u; k < 12u; ++k ) {
			const uint32_t jUse = ( k < 6u ) ? jHip : jStifle;
			const uint32_t oB = ( k < 6u ) ? pelvis : fem;
			const uint32_t iB = ( k < 6u ) ? fem : tib;
			const uint32_t mId = addQuadMuscle( AnatomicalRegion::Thigh, oB, V3{ 3.f, sgn * 2.5f, 2.f }, iB,
												V3{ 3.f, 0.f, -8.f }, jUse, 210.f, 0.095f, 0.21f, 0.0f, 3.1f,
												false, ( k >= 6u ) ? wStifle : kInvalidBioIndex );
			if ( side == 1u && k == 6u ) {
				out.quadricepsRightMuscle = mId;
			}
		}
		for ( uint32_t k = 0u; k < 12u; ++k ) {
			const uint32_t mId = addQuadMuscle( AnatomicalRegion::CalfAnkle, fem, V3{ -3.f, sgn * 1.5f, -20.f },
												hock, V3{ -6.f, 0.f, 5.f }, jHock, 125.f, 0.048f, 0.265f,
												cfg.achillesReferenceStiffnessNPerM * 0.22f, 2.3f, true );
			if ( side == 1u && k == 0u ) {
				out.achillesRightMuscle = mId;
			}
		}
	}

	out.rig.initializeRestLengthsFromPose( out.restPoses );
	return out;
}

// Builds a heavy armored humanoid atlas separating heavy unladen body mass from +25 kg carried armor/weapon.
[[nodiscard]] inline BuiltAtlasPose buildHeavyArmoredAtlas( const MusculotendonAnatomyConfig& cfg,
															float unladenBodyMassKg = 88.0f,
															float carriedMassKg = 25.0f ) {
	return buildHumanAthleticAtlas( cfg, unladenBodyMassKg, carriedMassKg );
}

} // namespace engine::biomechanics
