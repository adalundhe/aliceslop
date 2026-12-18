#pragma once

#include "Engine/Core/Config.hpp"
#include "Engine/Core/EventBus.hpp"
#include "Engine/Core/Effect.hpp"
#include "Engine/Core/Entity.hpp"
#include "Engine/Physics/Rigid/Gravity.hpp"
#include "Engine/Core/Scene.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <limits>
#include <span>
#include <string_view>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>

#if defined( __aarch64__ )
#include <arm_neon.h>
#endif

namespace engine::combat {

using engine::core::V3;
using engine::core::V4;

// ============================================================================
// Physically Grounded Biomechanical Combat, Multi-Layer Armor & Parry Model
//
// Research grounding & calibration separation:
//   - Cutting mechanics: Atkins (2009), The Science and Engineering of Cutting
//     (slice-push ratio xi = v_t / v_n reducing normal cut force on fibrous
//     textiles and soft tissue).
//   - Rigid-body percussion: center-of-percussion x_cop = I_grip / (m * d_cm),
//     yielding zero impulsive reaction force at the grip when struck at x_cop.
//   - Blast loading: analytical Friedlander overpressure waveform
//     p(t) = P_s * (1 - t / t_+) * exp(-b * t / t_+), exact specific impulse
//     i_+ = P_s * t_+ * (b - 1 + exp(-b)) / b^2.
//   - Thermal/Cryo wetness coupling: water conductivity (~0.60 W/(m*K)) vs dry
//     wool (~0.04 W/(m*K)) and latent heat of vaporization (2.26e6 J/kg).
//   - Gameplay feel & artistic stylization live strictly in StylizationProfile
//     (1.0 = physical baseline), scaling presentation channels without breaking
//     conservation of mechanical energy or Newtonian impulse accounting.
// ============================================================================

inline constexpr float kAirAcousticImpedancePaSM = 413.0f; // rho_air * c_air at ~15 C
inline constexpr float kWaterLatentHeatJPerKg = 2.26e6f;
inline constexpr float kDryWoolConductivityWmK = 0.04f;
inline constexpr float kWaterConductivityWmK = 0.60f;
inline constexpr float kPiF = 3.14159265358979323846f;

enum class HitModality : uint8_t {
	Cut = 0,	   // Edge alignment + Atkins tangential draw-cut shear
	Thrust = 1,	   // Tip cross-section penetration pressure sigma = F / A_tip
	Blunt = 2,	   // Impulse / shockwave momentum transfer through rigid armor
	Sweep = 3,	   // Rotational torque about foot base-of-support / COM trip
	Shockwave = 4, // Friedlander blast overpressure & barotrauma
	Thermal = 5,   // Radiant / flash heat coupled to wetness & conductivity
	Cryo = 6,	   // Conductive heat extraction amplified by surface wetness
	Acoustic = 7,  // High-SPL pressure wave coupled to armor resonance
};

enum class ArmorLayerKind : uint8_t {
	OuterCoat = 0,
	Plate = 1,
	Mail = 2,
	Padding = 3,
	TissueBone = 4,
	Count = 5,
};

enum class HitZone : uint8_t {
	Head = 0,
	Neck = 1,
	Torso = 2,
	LeftArm = 3,
	RightArm = 4,
	LeftHand = 5,
	RightHand = 6,
	Pelvis = 7,
	LeftLeg = 8,
	RightLeg = 9,
	LeftFoot = 10,
	RightFoot = 11,
	Weapon = 12,
};

enum class DefenseOutcome : uint8_t {
	Unblocked = 0,
	PerfectDeflect = 1,
	TimedParry = 2,
	SolidBlock = 3,
	GlancingDeflect = 4,
	GuardBreak = 5,
	WallRebound = 6,
};

enum class BladeZone : uint8_t {
	Hilt = 0,
	Forte = 1,
	CenterOfPercussion = 2,
	Foible = 3,
};

enum class FootingSurface : uint8_t {
	DryStone = 0,
	WetCobble = 1,
	Mud = 2,
	Snow = 3,
	Ice = 4,
	OilSlick = 5,
	Airborne = 6,
};

enum class EnvironmentMedium : uint8_t {
	Air = 0,
	WaterPuddle = 1,
	DeepSnow = 2,
	DenseGas = 3,
	OilPool = 4,
};

enum class CombatError : uint8_t {
	InvalidInput = 0,
	NonFiniteVector = 1,
	NegativeEnergy = 2,
	InvalidNormal = 3,
	InvalidWeapon = 4,
	InvalidStylization = 5,
	TargetStale = 6,
	TargetUnhandled = 7,
	EventFault = 8,
};

// ============================================================================
// Decima Traits & Cross-System Typed Surface Disturbance Event
// ============================================================================
struct CombatantTrait {};
struct ArmoredTrait {};
struct BlockableTrait {};
struct EnvironmentalHazardTrait {};

// Trivially copyable EventBus event emitted when weapon strikes or sweeps
// interact with puddles, snowdrifts, dense gas/smoke, or oil pools.
struct SurfaceDisturbanceEvent {
	static constexpr size_t kRingCapacity = 256;
	ecs::Entity sourceEntity{};
	float worldPosCm[3]{};
	float normal[3]{};
	float impulseNs = 0.f;
	float energyJ = 0.f;
	float radiusCm = 0.f;
	float depthCm = 0.f;
	uint8_t medium = 0;	  // EnvironmentMedium
	uint8_t modality = 0; // HitModality
	uint16_t flags = 0;
};
static_assert( std::is_trivially_copyable_v<SurfaceDisturbanceEvent> );

// ============================================================================
// Math & Validation Utilities
// ============================================================================
inline bool isFiniteFloat( float v ) noexcept {
	return std::isfinite( v );
}

inline bool isFiniteVec3( V3 v ) noexcept {
	return std::isfinite( v.x ) && std::isfinite( v.y ) && std::isfinite( v.z );
}

inline float clamp01( float x ) noexcept {
	return std::clamp( x, 0.f, 1.f );
}

inline bool validUnitNormal( V3 n ) noexcept {
	if ( !isFiniteVec3( n ) )
		return false;
	const float lenSq = simd_length_squared( n );
	return lenSq >= 0.90f && lenSq <= 1.10f;
}

inline V3 safeNormalize( V3 v, V3 fallback = V3{ 0.f, 0.f, 1.f } ) noexcept {
	const float lenSq = simd_length_squared( v );
	if ( !( lenSq > 1.e-12f && std::isfinite( lenSq ) ) )
		return fallback;
	if ( std::fabs( lenSq - 1.f ) <= 1.e-6f )
		return v;
	return v * ( 1.f / std::sqrt( lenSq ) );
}

inline constexpr float kExpNeg0p4 = 0.6703200460356393f;
inline constexpr float kCos1p48Rad = 0.0906715505921666f;

// Fast degree-4 minimax/Chebyshev acos(x) for x in [0, 1].
// Verified max absolute error: 1.09e-5 rad across [0, 1], exact 0 at x == 1.
inline float fastAcos01( float x ) noexcept {
	const float xc = clamp01( x );
	const float p =
		( ( ( 0.00836455f * xc - 0.03518326f ) * xc + 0.08430383f ) * xc - 0.21405063f ) * xc + 1.57078546f;
	return std::sqrt( std::max( 0.f, 1.f - xc ) ) * p;
}

inline constexpr float baseFootingFriction( FootingSurface s ) noexcept {
	constexpr std::array<float, 7> kLut = { 0.78f, 0.42f, 0.28f, 0.24f, 0.08f, 0.14f, 0.0f };
	const auto idx = static_cast<size_t>( s );
	return idx < kLut.size() ? kLut[idx] : 0.5f;
}

inline constexpr float hitZoneVulnerability( HitZone z ) noexcept {
	constexpr std::array<float, 13> kLut = { 1.65f, 1.85f, 1.00f, 0.78f, 0.78f, 0.65f, 0.65f,
											 1.05f, 0.85f, 0.85f, 0.60f, 0.60f, 0.0f };
	const auto idx = static_cast<size_t>( z );
	return idx < kLut.size() ? kLut[idx] : 1.0f;
}

inline constexpr bool isSeverableZone( HitZone z ) noexcept {
	constexpr uint32_t kMask = ( 1u << 0 ) | ( 1u << 1 ) | ( 1u << 3 ) | ( 1u << 4 ) | ( 1u << 5 ) |
							   ( 1u << 6 ) | ( 1u << 8 ) | ( 1u << 9 ) | ( 1u << 10 ) | ( 1u << 11 );
	const auto idx = static_cast<uint32_t>( z );
	return idx < 13u && ( ( kMask >> idx ) & 1u ) != 0u;
}

inline constexpr float zoneDetachmentThresholdJ( HitZone z ) noexcept {
	constexpr std::array<float, 13> kLut = { 220.f, 165.f, 1.e9f, 165.f, 165.f, 95.f, 95.f,
											 1.e9f, 260.f, 260.f, 95.f,	 95.f,	1.e9f };
	const auto idx = static_cast<size_t>( z );
	return idx < kLut.size() ? kLut[idx] : 1.e9f;
}

// ============================================================================
// Artist-Controlled Stylization Profile (1.0 = Physically Calibrated Baseline)
// ============================================================================
struct StylizationProfile {
	float hitstopScale = 1.0f;		  // 1.0 = minimal contact crispness; >1 = theatrical hitstop freeze
	float impulseExaggeration = 1.0f; // 1.0 = exact Newtonian impulse; scales stylizedKnockbackImpulseNs
	float parrySparkYield = 1.0f;	  // 1.0 = physical spark yield; >1 = heroic arc sparks
	float parryArcShockwave = 1.0f;	  // 1.0 = subtle acoustic ring; >1 = dramatic radial shockwave ring
	float staggerArcScale = 1.0f;	  // 1.0 = biomechanical recoil arc; >1 = expressive stagger exaggeration
	float recoilExaggeration = 1.0f;  // 1.0 = physical clash rebound; >1 = dramatic weapon bounce
	float cameraShakeScale = 1.0f;	  // 1.0 = grounded physical trauma scale

	static constexpr StylizationProfile realismDefault() noexcept { return {}; }
	static constexpr StylizationProfile cinematicAction() noexcept {
		return { 1.65f, 1.35f, 1.90f, 1.60f, 1.40f, 1.30f, 1.40f };
	}
	static constexpr StylizationProfile stylizedAnime() noexcept {
		return { 2.80f, 2.25f, 3.60f, 3.20f, 2.10f, 2.00f, 2.20f };
	}

	bool valid() const noexcept {
#if defined( __aarch64__ )
		const float32x4_t v0 = vld1q_f32( &hitstopScale );
		const float32x4_t v1 = vld1q_f32( &parryArcShockwave );
		const float32x4_t lo = vdupq_n_f32( 0.f );
		const float32x4_t hi = vdupq_n_f32( 16.f );
		const uint32x4_t ok0 = vandq_u32( vcgeq_f32( v0, lo ), vcleq_f32( v0, hi ) );
		const uint32x4_t ok1 = vandq_u32( vcgeq_f32( v1, lo ), vcleq_f32( v1, hi ) );
		return vminvq_u32( vandq_u32( ok0, ok1 ) ) == 0xFFFFFFFFu;
#else
		auto ok = []( float v ) noexcept { return std::isfinite( v ) && v >= 0.f && v <= 16.f; };
		return ok( hitstopScale ) && ok( impulseExaggeration ) && ok( parrySparkYield ) &&
			   ok( parryArcShockwave ) && ok( staggerArcScale ) && ok( recoilExaggeration ) &&
			   ok( cameraShakeScale );
#endif
	}

	static void readFrom( engine::core::ConfigReader& r, StylizationProfile& out ) {
		out.hitstopScale = r.requireFloat( "hitstop_scale", 0.f, 16.f );
		out.impulseExaggeration = r.requireFloat( "impulse_exaggeration", 0.f, 16.f );
		out.parrySparkYield = r.requireFloat( "parry_spark_yield", 0.f, 16.f );
		out.parryArcShockwave = r.requireFloat( "parry_arc_shockwave", 0.f, 16.f );
		out.staggerArcScale = r.requireFloat( "stagger_arc_scale", 0.f, 16.f );
		out.recoilExaggeration = r.requireFloat( "recoil_exaggeration", 0.f, 16.f );
		out.cameraShakeScale = r.requireFloat( "camera_shake_scale", 0.f, 16.f );
	}

	static engine::core::ConfigResult<StylizationProfile> fromConfig( const engine::core::ConfigObject& obj,
																	  std::string_view path ) {
		engine::core::ConfigReader r( obj, path );
		StylizationProfile out{};
		readFrom( r, out );
		if ( auto status = r.finishStrict(); !status )
			return engine::core::configErr<StylizationProfile>( std::move( status ).error() );
		if ( !out.valid() ) {
			return engine::core::configErr<StylizationProfile>( engine::core::ConfigError{
				engine::core::ConfigErrorCode::RangeViolation,
				std::string( path ),
				{},
				0,
				0,
				"StylizationProfile failed validity invariant",
			} );
		}
		return engine::core::configOk<StylizationProfile>( out );
	}
};

// ============================================================================
// Weapon Physical Profile (Mass, Inertia, Center of Percussion, Edge Geometry)
// ============================================================================
struct WeaponProfile {
	float massKg = 1.15f;
	float effectiveArmCouplingKg = 1.60f; // Effective forearm/wrist mass coupled at impact
	float bladeLengthM = 0.90f;
	float comFromGripM = 0.14f;
	float inertiaAboutGripKgM2 = 0.098f; // Gives x_cop = I / (m * d_cm) ~ 0.608 m (~67.5% of blade)
	float edgeWidthMm = 0.25f;
	float bevelHalfAngleRad = 0.28f;
	float tipAreaMm2 = 5.0f;
	float hardnessMPa = 1450.f; // Quenched high-carbon steel ~52-56 HRC
	float restitution = 0.34f;
	float sharpness = 0.92f; // [0..1] live edge sharpness
	float naturalFreqHz = 285.f;
	uint16_t materialId = 13; // Physics Material::Iron slot by default

	float centerOfPercussionM() const noexcept {
		const float denom = massKg * comFromGripM;
		if ( !( denom > 1.e-5f ) )
			return 0.65f * bladeLengthM;
		return std::clamp( inertiaAboutGripKgM2 / denom, 0.15f * bladeLengthM, 0.95f * bladeLengthM );
	}

	float centerOfPercussionFraction() const noexcept {
		return bladeLengthM > 1.e-4f ? clamp01( centerOfPercussionM() / bladeLengthM ) : 0.65f;
	}

	float effectiveStrikeMassKg() const noexcept { return massKg + effectiveArmCouplingKg; }

	bool valid() const noexcept {
#if defined( __aarch64__ )
		const float fMax = std::numeric_limits<float>::max();
		const float32x4_t a = vld1q_f32( &massKg );
		const float32x4_t b = vld1q_f32( &tipAreaMm2 );
		const uint32x4_t okA = vandq_u32( vandq_u32( vcgtq_f32( a, float32x4_t{ 0.01f, -1.f, 0.f, 0.005f } ),
													 vcgeq_f32( a, float32x4_t{ 0.f, 0.f, 0.02f, 0.f } ) ),
										  vcleq_f32( a, float32x4_t{ 5000.f, fMax, 6.0f, fMax } ) );
		const uint32x4_t okB = vandq_u32( vandq_u32( vcgtq_f32( b, float32x4_t{ 0.f, 1.f, -1.f, -1.f } ),
													 vcgeq_f32( b, float32x4_t{ 0.5f, 0.f, 0.f, 0.f } ) ),
										  vcleq_f32( b, float32x4_t{ fMax, fMax, 1.f, 1.f } ) );
		return vminvq_u32( vandq_u32( okA, okB ) ) == 0xFFFFFFFFu && inertiaAboutGripKgM2 > 1.e-5f &&
			   inertiaAboutGripKgM2 <= fMax;
#else
		return isFiniteFloat( massKg ) && massKg > 0.01f && massKg <= 5000.f &&
			   isFiniteFloat( effectiveArmCouplingKg ) && effectiveArmCouplingKg >= 0.f &&
			   isFiniteFloat( bladeLengthM ) && bladeLengthM >= 0.02f && bladeLengthM <= 6.0f &&
			   isFiniteFloat( comFromGripM ) && comFromGripM > 0.005f &&
			   isFiniteFloat( inertiaAboutGripKgM2 ) && inertiaAboutGripKgM2 > 1.e-5f &&
			   isFiniteFloat( tipAreaMm2 ) && tipAreaMm2 >= 0.5f && isFiniteFloat( hardnessMPa ) &&
			   hardnessMPa > 1.f && isFiniteFloat( restitution ) && restitution >= 0.f && restitution <= 1.f &&
			   isFiniteFloat( sharpness ) && sharpness >= 0.f && sharpness <= 1.f;
#endif
	}

	static constexpr WeaponProfile rapier() noexcept {
		return { 1.05f, 1.35f, 1.04f, 0.12f, 0.088f, 0.22f, 0.24f, 2.4f, 1500.f, 0.38f, 0.94f, 230.f, 13 };
	}
	static constexpr WeaponProfile armingSword() noexcept {
		return { 1.15f, 1.60f, 0.88f, 0.14f, 0.097f, 0.24f, 0.27f, 5.2f, 1480.f, 0.34f, 0.92f, 290.f, 13 };
	}
	static constexpr WeaponProfile longsword() noexcept {
		return { 1.52f, 2.40f, 1.02f, 0.16f, 0.168f, 0.26f, 0.29f, 6.0f, 1520.f, 0.33f, 0.90f, 245.f, 13 };
	}
	static constexpr WeaponProfile warhammer() noexcept {
		return { 1.45f, 2.25f, 0.72f, 0.44f, 0.390f, 8.0f, 0.78f, 45.0f, 1400.f, 0.22f, 0.20f, 410.f, 13 };
	}
	static constexpr WeaponProfile fallingMasonry( float massKg, float faceAreaMm2 ) noexcept {
		const float clampedMass = massKg > 0.1f ? massKg : 0.1f;
		const float clampedArea = faceAreaMm2 > 100.f ? faceAreaMm2 : 100.f;
		return { clampedMass, 0.f,	 0.30f, 0.15f, 0.05f * clampedMass, 25.0f, 0.78f, clampedArea, 280.f,
				 0.12f,		  0.10f, 620.f, 11 };
	}
	static void readFrom( engine::core::ConfigReader& r, WeaponProfile& out ) {
		out.massKg = r.requireFloat( "mass_kg", 0.011f, 5000.f );
		out.effectiveArmCouplingKg = r.requireFloat( "effective_arm_coupling_kg", 0.f, 5000.f );
		out.bladeLengthM = r.requireFloat( "blade_length_m", 0.02f, 6.f );
		out.comFromGripM = r.requireFloat( "com_from_grip_m", 0.006f, 6.f );
		out.inertiaAboutGripKgM2 = r.requireFloat( "inertia_about_grip_kg_m2", 1.e-4f, 1.e5f );
		out.edgeWidthMm = r.requireFloat( "edge_width_mm", 0.01f, 500.f );
		out.bevelHalfAngleRad = r.requireFloat( "bevel_half_angle_rad", 0.01f, 1.55f );
		out.tipAreaMm2 = r.requireFloat( "tip_area_mm2", 0.5f, 1.e6f );
		out.hardnessMPa = r.requireFloat( "hardness_mpa", 1.1f, 1.e6f );
		out.restitution = r.requireFloat( "restitution", 0.f, 1.f );
		out.sharpness = r.requireFloat( "sharpness", 0.f, 1.f );
		out.naturalFreqHz = r.requireFloat( "natural_freq_hz", 1.f, 20000.f );
		out.materialId = static_cast<uint16_t>( r.requireUint( "material_id", 0u, 65535u ) );
		if ( r.ok() && !out.valid() ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, {},
					"WeaponProfile failed validity invariant" );
		}
	}

	static engine::core::ConfigResult<WeaponProfile> fromConfig( const engine::core::ConfigObject& obj,
																 std::string_view path ) {
		engine::core::ConfigReader r( obj, path );
		WeaponProfile out{};
		readFrom( r, out );
		if ( auto status = r.finishStrict(); !status )
			return engine::core::configErr<WeaponProfile>( std::move( status ).error() );
		return engine::core::configOk<WeaponProfile>( out );
	}
};

// Precomputed weapon invariants hoisting divisions & sqrt out of strike hot paths.
struct PreparedWeapon {
	float effMass = 2.75f;
	float xCopM = 0.608f;
	float invCopM = 1.6447368f;
	float copFrac = 0.675f;
	float tipDiamM = 0.0025231326f;
	float invTipAreaM2 = 200000.f;
	float bladeLengthM = 0.90f;
	float swingClearanceCm = 40.5f;
	float hardnessMPa = 1450.f;
	float restitution = 0.34f;
	float sharpness = 0.92f;
	uint16_t materialId = 13;

	static PreparedWeapon from( const WeaponProfile& w ) noexcept {
		PreparedWeapon p{};
		p.effMass = w.effectiveStrikeMassKg();
		p.xCopM = w.centerOfPercussionM();
		p.invCopM = 1.f / std::max( 1.e-4f, p.xCopM );
		p.copFrac = w.bladeLengthM > 1.e-4f ? clamp01( p.xCopM / w.bladeLengthM ) : 0.65f;
		const float tipAreaM2 = w.tipAreaMm2 * 1.e-6f;
		p.invTipAreaM2 = tipAreaM2 > 0.f ? ( 1.f / tipAreaM2 ) : 0.f;
		p.tipDiamM = tipAreaM2 > 0.f ? ( 2.f * std::sqrt( tipAreaM2 / kPiF ) ) : 0.f;
		p.bladeLengthM = w.bladeLengthM;
		p.swingClearanceCm = w.bladeLengthM * 100.f * 0.45f;
		p.hardnessMPa = w.hardnessMPa;
		p.restitution = w.restitution;
		p.sharpness = w.sharpness;
		p.materialId = w.materialId;
		return p;
	}
};

// ============================================================================
// Multi-Layer Armor & Anatomical Tissue Stack
// ============================================================================
struct ArmorLayer {
	ArmorLayerKind kind = ArmorLayerKind::TissueBone;
	uint16_t materialId = 0;
	bool present = false;
	float thicknessMm = 0.f;
	float densityKgM3 = 1050.f;
	float yieldStrengthMPa = 45.f;		  // Compression/puncture resistance
	float cutToughnessJm2 = 1200.f;		  // Specific work of fracture under sharp edge
	float bluntDamping = 0.25f;			  // Viscoelastic shockwave damping [0..0.95]
	float restitution = 0.15f;			  // Elastic bounce coefficient [0..0.95]
	float surfaceFriction = 0.35f;		  // Controls oblique thrust glacis deflection
	float thermalConductivityWmK = 0.25f; // Dry conductivity
	float acousticCoupling = 0.15f;		  // Acoustic transmission / ringing factor
	float wetness = 0.f;				  // [0..1] surface moisture / soak
	float integrity = 1.f;				  // [0..1] surviving structural integrity
	float dentDepthMm = 0.f;			  // Permanent plastic deformation
	static bool parseKind( std::string_view name, ArmorLayerKind& out ) noexcept {
		if ( name == "outer_coat" ) {
			out = ArmorLayerKind::OuterCoat;
			return true;
		}
		if ( name == "plate" ) {
			out = ArmorLayerKind::Plate;
			return true;
		}
		if ( name == "mail" ) {
			out = ArmorLayerKind::Mail;
			return true;
		}
		if ( name == "padding" ) {
			out = ArmorLayerKind::Padding;
			return true;
		}
		if ( name == "tissue_bone" ) {
			out = ArmorLayerKind::TissueBone;
			return true;
		}
		return false;
	}

	static void readFrom( engine::core::ConfigReader& r, ArmorLayer& out ) {
		const std::string kindStr = r.requireString( "kind" );
		if ( r.ok() && !parseKind( kindStr, out.kind ) ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "kind",
					"unknown ArmorLayerKind '" + kindStr + "'" );
		}
		out.materialId = static_cast<uint16_t>( r.requireUint( "material_id", 0u, 65535u ) );
		out.present = r.requireBool( "present" );
		out.thicknessMm = r.requireFloat( "thickness_mm", 0.f, 500.f );
		out.densityKgM3 = r.requireFloat( "density_kg_m3", 1.f, 25000.f );
		out.yieldStrengthMPa = r.requireFloat( "yield_strength_mpa", 0.1f, 1.e5f );
		out.cutToughnessJm2 = r.requireFloat( "cut_toughness_j_m2", 1.f, 1.e8f );
		out.bluntDamping = r.requireFloat( "blunt_damping", 0.f, 0.95f );
		out.restitution = r.requireFloat( "restitution", 0.f, 0.95f );
		out.surfaceFriction = r.requireFloat( "surface_friction", 0.f, 2.f );
		out.thermalConductivityWmK = r.requireFloat( "thermal_conductivity_w_mk", 0.001f, 1000.f );
		out.acousticCoupling = r.requireFloat( "acoustic_coupling", 0.f, 1.f );
		out.wetness = r.requireFloat( "wetness", 0.f, 1.f );
		out.integrity = r.requireFloat( "integrity", 0.f, 1.f );
		out.dentDepthMm = r.requireFloat( "dent_depth_mm", 0.f, 500.f );
	}

	static engine::core::ConfigResult<ArmorLayer> fromConfig( const engine::core::ConfigObject& obj,
															  std::string_view path ) {
		engine::core::ConfigReader r( obj, path );
		ArmorLayer out{};
		readFrom( r, out );
		if ( auto status = r.finishStrict(); !status )
			return engine::core::configErr<ArmorLayer>( std::move( status ).error() );
		return engine::core::configOk<ArmorLayer>( out );
	}
};

struct ArmorTissueStack {
	static constexpr size_t kLayerCount = static_cast<size_t>( ArmorLayerKind::Count );
	std::array<ArmorLayer, kLayerCount> layers{};

	ArmorLayer& layer( ArmorLayerKind k ) noexcept { return layers[static_cast<size_t>( k )]; }
	const ArmorLayer& layer( ArmorLayerKind k ) const noexcept { return layers[static_cast<size_t>( k )]; }

	constexpr uint8_t presentMask() const noexcept {
		return uint8_t( ( layers[0].present ? 1u : 0u ) | ( layers[1].present ? 2u : 0u ) |
						( layers[2].present ? 4u : 0u ) | ( layers[3].present ? 8u : 0u ) |
						( layers[4].present ? 16u : 0u ) );
	}

	constexpr uint8_t outerPresentMask() const noexcept {
		return uint8_t( ( ( layers[0].present && layers[0].thicknessMm > 0.f ) ? 1u : 0u ) |
						( ( layers[1].present && layers[1].thicknessMm > 0.f ) ? 2u : 0u ) |
						( ( layers[2].present && layers[2].thicknessMm > 0.f ) ? 4u : 0u ) |
						( ( layers[3].present && layers[3].thicknessMm > 0.f ) ? 8u : 0u ) );
	}

	constexpr void setLayerPresent( ArmorLayerKind k, bool p ) noexcept {
		layers[static_cast<size_t>( k )].present = p;
	}

	static constexpr ArmorTissueStack unarmoredFlesh() noexcept {
		ArmorTissueStack s{};
		s.layers[4] = { ArmorLayerKind::TissueBone,
						1,
						true,
						45.f,
						1060.f,
						12.f,
						1800.f,
						0.30f,
						0.06f,
						0.45f,
						0.48f,
						0.12f,
						0.f,
						1.f,
						0.f };
		return s;
	}

	// Tailored wool coat, lined leather bodice, light quilted lining, and athletic anatomy.
	static constexpr ArmorTissueStack lightTailoredCoat() noexcept {
		ArmorTissueStack s = unarmoredFlesh();
		s.layers[0] = { ArmorLayerKind::OuterCoat,
						2,
						true,
						3.2f,
						780.f,
						18.f,
						42000.f,
						0.18f,
						0.08f,
						0.42f,
						0.045f,
						0.05f,
						0.f,
						1.f,
						0.f };
		s.layers[3] = { ArmorLayerKind::Padding, 2,		true, 6.5f, 420.f, 14.f, 32000.f, 0.42f, 0.10f, 0.48f,
						kDryWoolConductivityWmK, 0.06f, 0.f,  1.f,	0.f };
		return s;
	}

	// Infantry / guard brigandine: heavy wool coat + riveted mail + quilted gambeson + tissue.
	static constexpr ArmorTissueStack mailAndGambeson() noexcept {
		ArmorTissueStack s = unarmoredFlesh();
		s.layers[0] = { ArmorLayerKind::OuterCoat,
						2,
						true,
						3.5f,
						760.f,
						16.f,
						38000.f,
						0.15f,
						0.08f,
						0.44f,
						0.045f,
						0.05f,
						0.f,
						1.f,
						0.f };
		s.layers[2] = { ArmorLayerKind::Mail,
						13,
						true,
						3.8f,
						4200.f,
						420.f,
						120000.f,
						0.14f,
						0.22f,
						0.28f,
						18.0f,
						0.35f,
						0.f,
						1.f,
						0.f };
		s.layers[3] = { ArmorLayerKind::Padding, 2,		true, 14.0f, 380.f, 18.f, 36000.f, 0.62f, 0.12f, 0.50f,
						kDryWoolConductivityWmK, 0.05f, 0.f,  1.f,	 0.f };
		return s;
	}

	// Full hardened steel plate harness over mail voiders and heavy quilted arming doublet.
	static constexpr ArmorTissueStack plateKnight() noexcept {
		ArmorTissueStack s = unarmoredFlesh();
		s.layers[1] = { ArmorLayerKind::Plate,
						13,
						true,
						2.2f,
						7860.f,
						920.f,
						240000.f,
						0.12f,
						0.38f,
						0.16f,
						45.0f,
						0.85f,
						0.f,
						1.f,
						0.f };
		s.layers[2] = { ArmorLayerKind::Mail,
						13,
						true,
						3.2f,
						4200.f,
						390.f,
						110000.f,
						0.12f,
						0.20f,
						0.26f,
						16.0f,
						0.30f,
						0.f,
						1.f,
						0.f };
		s.layers[3] = { ArmorLayerKind::Padding, 2,		true, 16.0f, 360.f, 20.f, 38000.f, 0.68f, 0.12f, 0.50f,
						kDryWoolConductivityWmK, 0.05f, 0.f,  1.f,	 0.f };
		return s;
	}

	static void readFrom( engine::core::ConfigReader& r, ArmorTissueStack& out ) {
		out = ArmorTissueStack{};
		for ( size_t i = 0; i < kLayerCount; ++i )
			out.layers[i].kind = static_cast<ArmorLayerKind>( i );
		uint8_t seenMask = 0u;
		r.requireObjectArray( "layers", 1u, kLayerCount, [&]( size_t, engine::core::ConfigReader& lr ) {
			ArmorLayer layer{};
			ArmorLayer::readFrom( lr, layer );
			if ( !lr.ok() )
				return;
			const size_t slot = static_cast<size_t>( layer.kind );
			const uint8_t bit = static_cast<uint8_t>( 1u << slot );
			if ( ( seenMask & bit ) != 0u ) {
				lr.fail( engine::core::ConfigErrorCode::RangeViolation, "kind",
						 "duplicate ArmorLayerKind in ArmorTissueStack" );
				return;
			}
			seenMask |= bit;
			out.layers[slot] = layer;
		} );
	}

	static engine::core::ConfigResult<ArmorTissueStack> fromConfig( const engine::core::ConfigObject& obj,
																	std::string_view path ) {
		engine::core::ConfigReader r( obj, path );
		ArmorTissueStack out{};
		readFrom( r, out );
		if ( auto status = r.finishStrict(); !status )
			return engine::core::configErr<ArmorTissueStack>( std::move( status ).error() );
		return engine::core::configOk<ArmorTissueStack>( out );
	}
};

// ============================================================================
// Data-Driven Combat Model Configuration (Engine/Config/Combat/damage_model_config.json)
// ============================================================================
struct DamageModelConfig {
	uint32_t schemaVersion = 1u;

	// Solver / guard / geometry defaults
	float defaultDefenderMassKg = 62.f;
	float defaultBaseOfSupportRadiusM = 0.24f;
	float defaultLethalTraumaThreshold = 140.f;
	float defaultGlobalDamageScale = 1.0f;
	float perfectDeflectWindowSec = 0.055f;
	float timedParryWindowSec = 0.125f;
	float attackerWallReboundCm = 275.f;
	float defenderBackWallCrushCm = 28.f;

	// Footing surface friction table (matches FootingSurface order 0..6)
	std::array<float, 7> footingFriction{ 0.78f, 0.42f, 0.28f, 0.24f, 0.08f, 0.14f, 0.0f };

	// Anatomical hit-zone LUTs (matches HitZone order 0..12)
	std::array<float, 13> hitZoneVulnerabilityLut{ 1.65f, 1.85f, 1.00f, 0.78f, 0.78f, 0.65f, 0.65f,
												   1.05f, 0.85f, 0.85f, 0.60f, 0.60f, 0.0f };
	std::array<float, 13> zoneDetachmentThresholdJLut{ 220.f, 165.f, 1.e9f, 165.f, 165.f, 95.f, 95.f,
													   1.e9f, 260.f, 260.f, 95.f,  95.f,  1.e9f };

	// Artist-controlled stylization presets
	StylizationProfile realismDefault = StylizationProfile::realismDefault();
	StylizationProfile cinematicAction = StylizationProfile::cinematicAction();
	StylizationProfile stylizedAnime = StylizationProfile::stylizedAnime();

	// Baseline physical weapon profiles
	WeaponProfile rapier = WeaponProfile::rapier();
	WeaponProfile armingSword = WeaponProfile::armingSword();
	WeaponProfile longsword = WeaponProfile::longsword();
	WeaponProfile warhammer = WeaponProfile::warhammer();

	// Baseline multi-layer armor stacks
	ArmorTissueStack unarmoredFlesh = ArmorTissueStack::unarmoredFlesh();
	ArmorTissueStack lightTailoredCoat = ArmorTissueStack::lightTailoredCoat();
	ArmorTissueStack mailAndGambeson = ArmorTissueStack::mailAndGambeson();
	ArmorTissueStack plateKnight = ArmorTissueStack::plateKnight();

	float footingFrictionFor( FootingSurface s ) const noexcept {
		const auto idx = static_cast<size_t>( s );
		return idx < footingFriction.size() ? footingFriction[idx] : 0.5f;
	}

	float hitZoneVulnerabilityFor( HitZone z ) const noexcept {
		const auto idx = static_cast<size_t>( z );
		return idx < hitZoneVulnerabilityLut.size() ? hitZoneVulnerabilityLut[idx] : 1.0f;
	}

	float zoneDetachmentThresholdJFor( HitZone z ) const noexcept {
		const auto idx = static_cast<size_t>( z );
		return idx < zoneDetachmentThresholdJLut.size() ? zoneDetachmentThresholdJLut[idx] : 1.e9f;
	}

	static engine::core::ConfigResult<DamageModelConfig> fromConfig( const engine::core::ConfigObject& root,
																	 std::string_view path ) {
		engine::core::ConfigReader r( root, path );
		DamageModelConfig cfg{};
		cfg.schemaVersion = r.requireSchemaVersion( 1u );

		r.requireObject( "solver", [&]( engine::core::ConfigReader& sr ) {
			cfg.defaultDefenderMassKg = sr.requireFloat( "default_defender_mass_kg", 10.f, 5000.f );
			cfg.defaultBaseOfSupportRadiusM = sr.requireFloat( "default_base_of_support_radius_m", 0.05f, 3.f );
			cfg.defaultLethalTraumaThreshold = sr.requireFloat( "default_lethal_trauma_threshold", 1.f, 1.e6f );
			cfg.defaultGlobalDamageScale = sr.requireFloat( "default_global_damage_scale", 0.f, 100.f );
			cfg.perfectDeflectWindowSec = sr.requireFloat( "perfect_deflect_window_sec", 0.005f, 0.5f );
			cfg.timedParryWindowSec = sr.requireFloat( "timed_parry_window_sec", 0.01f, 1.f );
			cfg.attackerWallReboundCm = sr.requireFloat( "attacker_wall_rebound_cm", 10.f, 2000.f );
			cfg.defenderBackWallCrushCm = sr.requireFloat( "defender_back_wall_crush_cm", 1.f, 500.f );
			if ( sr.ok() && cfg.timedParryWindowSec < cfg.perfectDeflectWindowSec ) {
				sr.fail( engine::core::ConfigErrorCode::RangeViolation, "timed_parry_window_sec",
						 "timed_parry_window_sec must be >= perfect_deflect_window_sec" );
			}
		} );

		r.requireObject( "footing_friction", [&]( engine::core::ConfigReader& fr ) {
			cfg.footingFriction[0] = fr.requireFloat( "dry_stone", 0.f, 2.f );
			cfg.footingFriction[1] = fr.requireFloat( "wet_cobble", 0.f, 2.f );
			cfg.footingFriction[2] = fr.requireFloat( "mud", 0.f, 2.f );
			cfg.footingFriction[3] = fr.requireFloat( "snow", 0.f, 2.f );
			cfg.footingFriction[4] = fr.requireFloat( "ice", 0.f, 2.f );
			cfg.footingFriction[5] = fr.requireFloat( "oil_slick", 0.f, 2.f );
			cfg.footingFriction[6] = fr.requireFloat( "airborne", 0.f, 2.f );
		} );

		r.requireFloatArray( "hit_zone_vulnerability", std::span<float>( cfg.hitZoneVulnerabilityLut ), 0.f,
							 10.f );
		r.requireFloatArray( "zone_detachment_threshold_j", std::span<float>( cfg.zoneDetachmentThresholdJLut ),
							 1.f, 1.e12f );

		r.requireObject( "stylization_presets", [&]( engine::core::ConfigReader& pr ) {
			pr.requireObject( "realism_default", [&]( engine::core::ConfigReader& cr ) {
				StylizationProfile::readFrom( cr, cfg.realismDefault );
			} );
			pr.requireObject( "cinematic_action", [&]( engine::core::ConfigReader& cr ) {
				StylizationProfile::readFrom( cr, cfg.cinematicAction );
			} );
			pr.requireObject( "stylized_anime", [&]( engine::core::ConfigReader& cr ) {
				StylizationProfile::readFrom( cr, cfg.stylizedAnime );
			} );
		} );

		r.requireObject( "weapons", [&]( engine::core::ConfigReader& wr ) {
			wr.requireObject( "rapier", [&]( engine::core::ConfigReader& cr ) {
				WeaponProfile::readFrom( cr, cfg.rapier );
			} );
			wr.requireObject( "arming_sword", [&]( engine::core::ConfigReader& cr ) {
				WeaponProfile::readFrom( cr, cfg.armingSword );
			} );
			wr.requireObject( "longsword", [&]( engine::core::ConfigReader& cr ) {
				WeaponProfile::readFrom( cr, cfg.longsword );
			} );
			wr.requireObject( "warhammer", [&]( engine::core::ConfigReader& cr ) {
				WeaponProfile::readFrom( cr, cfg.warhammer );
			} );
		} );

		r.requireObject( "armor_stacks", [&]( engine::core::ConfigReader& ar ) {
			ar.requireObject( "unarmored_flesh", [&]( engine::core::ConfigReader& cr ) {
				ArmorTissueStack::readFrom( cr, cfg.unarmoredFlesh );
			} );
			ar.requireObject( "light_tailored_coat", [&]( engine::core::ConfigReader& cr ) {
				ArmorTissueStack::readFrom( cr, cfg.lightTailoredCoat );
			} );
			ar.requireObject( "mail_and_gambeson", [&]( engine::core::ConfigReader& cr ) {
				ArmorTissueStack::readFrom( cr, cfg.mailAndGambeson );
			} );
			ar.requireObject( "plate_knight", [&]( engine::core::ConfigReader& cr ) {
				ArmorTissueStack::readFrom( cr, cfg.plateKnight );
			} );
		} );

		if ( auto status = r.finishStrict(); !status )
			return engine::core::configErr<DamageModelConfig>( std::move( status ).error() );
		return engine::core::configOk<DamageModelConfig>( std::move( cfg ) );
	}
};

// ============================================================================
// Physics-Driven Guard Geometry & Environmental Contact State
// ============================================================================
struct GuardGeometryState {
	bool active = false;
	WeaponProfile weapon = WeaponProfile::armingSword();
	V3 guardNormal{ 1.f, 0.f, 0.f };	// Outward defending normal of blade/guard plane
	float bladeContactFraction = 0.65f; // u in [0..1]: 0=hilt, ~0.25=forte, ~0.67=CoP, 1=foible
	float timingDeltaSec = 0.50f; // |delta| <= 0.055s PerfectDeflect, <= 0.125s TimedParry, else held block
	float postureReserve = 100.f; // Current stance/posture capacity
	float armCapacity = 1.0f;	  // [0..1] live limb exertion capacity from simulation effort model
};

struct EnvironmentContactContext {
	FootingSurface footing = FootingSurface::DryStone;
	float surfaceWetness = 0.f; // [0..1] further reduces traction on cobble/stone
	float attackerWallDistanceCm = 1.e4f;
	V3 attackerWallNormal{ 0.f, 1.f, 0.f };
	float defenderBackWallDistanceCm = 1.e4f;
	V3 defenderBackWallNormal{ 1.f, 0.f, 0.f };
	EnvironmentMedium medium = EnvironmentMedium::Air;
	float mediumDepthCm = 0.f;
	float ambientTempC = 14.f;

	float effectiveFootingFriction( const DamageModelConfig* cfg = nullptr ) const noexcept {
		const float base = cfg ? cfg->footingFrictionFor( footing ) : baseFootingFriction( footing );
		if ( footing == FootingSurface::Airborne )
			return 0.f;
		const float wetDrop = ( footing == FootingSurface::DryStone || footing == FootingSurface::WetCobble )
								  ? ( 1.f - 0.42f * clamp01( surfaceWetness ) )
								  : ( 1.f - 0.18f * clamp01( surfaceWetness ) );
		return std::max( 0.04f, base * wetDrop );
	}
};

// ============================================================================
// Strike Input & Strictly Conserved Energy Partition
// ============================================================================
struct StrikeInput {
	ecs::Entity attacker{};
	HitModality modality = HitModality::Cut;
	HitZone hitZone = HitZone::Torso;
	V3 worldPosCm{};
	V3 impactNormal{ -1.f, 0.f, 0.f }; // Outward surface normal on target (points from target toward attacker)
	V3 incomingVelMps{ 10.f, 0.f, 0.f };
	V3 bladeEdgeDir{ 1.f, 0.f, 0.f }; // Direction edge faces (aligned with velocity for true Cut)
	float tangentialDrawMps = 0.f;	  // Extra draw-cut slice speed along edge
	float contactDurationSec = 0.005f;
	float contactAreaCm2 = 12.f;
	float impactHeightCm = 110.f; // Height above ground for Sweep torque lever arm
	float explicitEnergyJ = -1.f; // <0 means derive from 0.5 * m_eff * v^2; ==0 means zero-work control
	WeaponProfile weapon = WeaponProfile::armingSword();

	// Shockwave (Friedlander blast) parameters
	float blastOverpressurePa = 0.f;
	float blastPositivePhaseSec = 0.012f;
	float blastDecayB = 1.6f;

	// Thermal / Cryo / Acoustic parameters
	float thermalFluxWm2 = 0.f;		// Positive for Thermal heat, positive magnitude for Cryo extraction
	float acousticPressurePa = 0.f; // Peak acoustic overpressure in Pa
};

struct EnergyPartition {
	float inputJ = 0.f;
	float elasticReflectedJ = 0.f;
	float guardDeflectWorkJ = 0.f;
	float plasticArmorJ = 0.f;
	float cutWorkJ = 0.f;
	float paddingDampedJ = 0.f;
	float tissueTraumaJ = 0.f;
	float weaponVibrationJ = 0.f;
	float recoilKineticJ = 0.f;
	float environmentalCrushJ = 0.f;
	float residualUnassignedJ = 0.f;

	float accountedSumJ() const noexcept {
		return elasticReflectedJ + guardDeflectWorkJ + plasticArmorJ + cutWorkJ + paddingDampedJ +
			   tissueTraumaJ + weaponVibrationJ + recoilKineticJ + environmentalCrushJ + residualUnassignedJ;
	}

	float conservedErrorJ() const noexcept { return std::fabs( inputJ - accountedSumJ() ); }
};

struct StrikeResolution {
	DefenseOutcome defense = DefenseOutcome::Unblocked;
	BladeZone contactBladeZone = BladeZone::CenterOfPercussion;
	HitModality modality = HitModality::Cut;
	HitZone hitZone = HitZone::Torso;

	float bladeContactFraction = 0.65f;
	float incidentAngleRad = 0.f;
	float edgeAlignmentCos = 1.f;
	float slicePushRatio = 0.f;
	float tipPressureMPa = 0.f;
	float handPercussionFactor = 0.f; // |1 - r / x_cop|: 0 at Center of Percussion!

	EnergyPartition energy{};

	// Physical biomechanical & equipment outcomes (unscaled by StylizationProfile)
	float physicalDamage = 0.f;
	std::array<float, ArmorTissueStack::kLayerCount> armorWearDelta{};
	float limbDisabilityDelta = 0.f;
	float bleedRatePerSec = 0.f;
	float thermalLoadC = 0.f;
	float acousticStunSec = 0.f;
	float weaponEdgeWearDelta = 0.f;
	float weaponHarmonicAmp = 0.f;

	float defenderPostureDamage = 0.f;
	float attackerPostureDamage = 0.f;
	bool defenderGuardBrokenAfterTurn = false;

	V3 defenderImpulseNs{};
	V3 attackerRecoilImpulseNs{};
	float slipDistanceCm = 0.f;
	bool lostFooting = false;
	bool corneredCrushTriggered = false;
	bool wallReboundTriggered = false;
	bool shouldDetachLimb = false;
	bool fatalTrauma = false;

	// Environmental surface disturbance (puddle splash / snow plume / gas vortex)
	bool hasSurfaceDisturbance = false;
	EnvironmentMedium disturbanceMedium = EnvironmentMedium::Air;
	float disturbanceEnergyJ = 0.f;
	float disturbanceRadiusCm = 0.f;

	// Artist-stylized presentation & feel outputs (1.0 = physical baseline)
	float hitstopSeconds = 0.f;
	V3 stylizedKnockbackImpulseNs{};
	V3 stylizedAttackerRecoilNs{};
	float parrySparkIntensity = 0.f;
	float parryShockwaveRadiusCm = 0.f;
	float staggerArcMultiplier = 1.f;
	float cameraShakeIntensity = 0.f;

	// Internal pipeline handoff across Decima message stages
	float remainingKineticJ = 0.f;
	float transmittedImpulseNs = 0.f;
	float defenderMassKg = 62.f;
	float effectiveSurfaceWetness = -1.f;
	uint8_t stagesVisited = 0;
};

// ============================================================================
// Pure Physical Core Functions (Zero Heap Allocations, Branch-Lean Hot Path)
// ============================================================================
inline BladeZone classifyBladeZone( float u, float copFraction ) noexcept {
	if ( u < 0.08f )
		return BladeZone::Hilt;
	if ( std::fabs( u - copFraction ) <= 0.12f )
		return BladeZone::CenterOfPercussion;
	if ( u < 0.42f )
		return BladeZone::Forte;
	return BladeZone::Foible;
}

inline float friedlanderSpecificImpulse( float peakPa, float positivePhaseSec, float decayB ) noexcept {
	if ( !( peakPa > 0.f && positivePhaseSec > 0.f && decayB > 0.f ) )
		return 0.f;
	if ( decayB < 1.e-3f )
		return 0.5f * peakPa * positivePhaseSec;
	const float expNegB = std::exp( -decayB );
	return peakPa * positivePhaseSec * ( decayB - 1.f + expNegB ) / ( decayB * decayB );
}

// Precomputed single-pass incident kinematics threaded across Stages 1-4.
struct IncidentKinematics {
	V3 n{ 0.f, 0.f, 1.f };
	V3 strikeDir{ 0.f, 0.f, -1.f };
	float speed = 0.f;
	float invSpeed = 0.f;
	float cosInc = 1.f;
	float vNormal = 0.f;
	float invDur = 200.f;
};

inline IncidentKinematics computeIncidentKinematics( const StrikeInput& s ) noexcept {
	IncidentKinematics kin{};
	kin.n = safeNormalize( s.impactNormal );
	const float vLenSq = simd_length_squared( s.incomingVelMps );
	kin.invDur = s.contactDurationSec > 0.f ? ( 1.f / s.contactDurationSec ) : 0.f;
	if ( vLenSq > 1.e-10f ) {
		kin.speed = std::sqrt( vLenSq );
		kin.invSpeed = 1.f / kin.speed;
		kin.strikeDir = s.incomingVelMps * kin.invSpeed;
		const float vDotNegN = simd_dot( s.incomingVelMps, -kin.n );
		kin.vNormal = std::max( 0.f, vDotNegN );
		kin.cosInc = clamp01( vDotNegN * kin.invSpeed );
	} else {
		kin.speed = std::sqrt( vLenSq );
		kin.invSpeed = 0.f;
		kin.strikeDir = -kin.n;
		kin.vNormal = std::max( 0.f, simd_dot( s.incomingVelMps, -kin.n ) );
		kin.cosInc = 1.f;
	}
	return kin;
}

inline CombatError diagnoseStrikeInputError( const StrikeInput& s, const StylizationProfile& style ) noexcept {
	if ( !style.valid() )
		return CombatError::InvalidStylization;
	if ( !isFiniteVec3( s.worldPosCm ) || !isFiniteVec3( s.incomingVelMps ) || !isFiniteVec3( s.bladeEdgeDir ) )
		return CombatError::NonFiniteVector;
	if ( !validUnitNormal( s.impactNormal ) )
		return CombatError::InvalidNormal;
	if ( !s.weapon.valid() )
		return CombatError::InvalidWeapon;
	if ( !isFiniteFloat( s.explicitEnergyJ ) )
		return CombatError::InvalidInput;
	if ( s.explicitEnergyJ < 0.f && std::fabs( s.explicitEnergyJ + 1.f ) > 1.e-6f )
		return CombatError::NegativeEnergy;
	return CombatError::InvalidInput;
}

inline fx::Result<fx::Unit, CombatError> validateStrikeInput( const StrikeInput& s,
															  const StylizationProfile& style ) noexcept {
#if defined( __aarch64__ )
	const float fMax = std::numeric_limits<float>::max();
	const float32x4_t fMaxV = vdupq_n_f32( fMax );
	const float32x4_t zeroV = vdupq_n_f32( 0.f );

	// Style [0..6]
	const float32x4_t st0 = vld1q_f32( &style.hitstopScale );
	const float32x4_t st1 = vld1q_f32( &style.parryArcShockwave );
	const float32x4_t stHi = vdupq_n_f32( 16.f );
	uint32x4_t ok = vandq_u32( vandq_u32( vcgeq_f32( st0, zeroV ), vcleq_f32( st0, stHi ) ),
							   vandq_u32( vcgeq_f32( st1, zeroV ), vcleq_f32( st1, stHi ) ) );

	// WorldPos / IncomingVel / BladeEdge finite check (4th lane padded with 0)
	const float32x4_t vPos = { s.worldPosCm.x, s.worldPosCm.y, s.worldPosCm.z, 0.f };
	const float32x4_t vVel = { s.incomingVelMps.x, s.incomingVelMps.y, s.incomingVelMps.z, 0.f };
	const float32x4_t vEdg = { s.bladeEdgeDir.x, s.bladeEdgeDir.y, s.bladeEdgeDir.z, 0.f };
	ok = vandq_u32( ok, vcleq_f32( vabsq_f32( vPos ), fMaxV ) );
	ok = vandq_u32( ok, vcleq_f32( vabsq_f32( vVel ), fMaxV ) );
	ok = vandq_u32( ok, vcleq_f32( vabsq_f32( vEdg ), fMaxV ) );

	// WeaponProfile [0..3], [7..10] + inertia
	const float32x4_t wa = vld1q_f32( &s.weapon.massKg );
	const float32x4_t wb = vld1q_f32( &s.weapon.tipAreaMm2 );
	ok = vandq_u32( ok, vandq_u32( vcgtq_f32( wa, float32x4_t{ 0.01f, -1.f, 0.f, 0.005f } ),
								   vandq_u32( vcgeq_f32( wa, float32x4_t{ 0.f, 0.f, 0.02f, 0.f } ),
											  vcleq_f32( wa, float32x4_t{ 5000.f, fMax, 6.0f, fMax } ) ) ) );
	ok = vandq_u32( ok, vandq_u32( vcgtq_f32( wb, float32x4_t{ 0.f, 1.f, -1.f, -1.f } ),
								   vandq_u32( vcgeq_f32( wb, float32x4_t{ 0.5f, 0.f, 0.f, 0.f } ),
											  vcleq_f32( wb, float32x4_t{ fMax, fMax, 1.f, 1.f } ) ) ) );

	// Scalars: contactDurationSec, contactAreaCm2, tangentialDrawMps, blastOverpressurePa
	const float32x4_t sc0 = { s.contactDurationSec, s.contactAreaCm2, s.tangentialDrawMps,
							  s.blastOverpressurePa };
	ok = vandq_u32( ok, vandq_u32( vcgtq_f32( sc0, float32x4_t{ 1.e-5f, 0.f, -1.f, -1.f } ),
								   vandq_u32( vcgeq_f32( sc0, zeroV ),
											  vcleq_f32( sc0, float32x4_t{ 2.f, fMax, fMax, fMax } ) ) ) );

	// thermalFluxWm2, acousticPressurePa, weapon.inertiaAboutGripKgM2, impactNormal lenSq
	const float nLenSq = simd_length_squared( s.impactNormal );
	const float32x4_t sc1 = { s.thermalFluxWm2, s.acousticPressurePa, s.weapon.inertiaAboutGripKgM2, nLenSq };
	ok = vandq_u32( ok, vandq_u32( vcgtq_f32( sc1, float32x4_t{ -1.f, -1.f, 1.e-5f, 0.89f } ),
								   vandq_u32( vcgeq_f32( sc1, float32x4_t{ 0.f, 0.f, 0.f, 0.90f } ),
											  vcleq_f32( sc1, float32x4_t{ fMax, fMax, fMax, 1.10f } ) ) ) );

	// blastPositivePhaseSec, blastDecayB, impactHeightCm (must be finite and >= 0)
	const float32x4_t sc2 = { s.blastPositivePhaseSec, s.blastDecayB, s.impactHeightCm, 0.f };
	ok = vandq_u32( ok, vandq_u32( vcgeq_f32( sc2, zeroV ), vcleq_f32( sc2, fMaxV ) ) );

	const bool expOk = ( s.explicitEnergyJ >= 0.f && s.explicitEnergyJ <= fMax ) ||
					   ( std::fabs( s.explicitEnergyJ + 1.f ) <= 1.e-6f );
	if ( __builtin_expect( vminvq_u32( ok ) == 0xFFFFFFFFu && expOk, 1 ) )
		return fx::Result<fx::Unit, CombatError>::success( fx::Unit{} );
	return fx::Result<fx::Unit, CombatError>::failure( diagnoseStrikeInputError( s, style ) );
#else
	if ( !style.valid() )
		return fx::Result<fx::Unit, CombatError>::failure( CombatError::InvalidStylization );
	if ( !isFiniteVec3( s.worldPosCm ) || !isFiniteVec3( s.incomingVelMps ) || !isFiniteVec3( s.bladeEdgeDir ) )
		return fx::Result<fx::Unit, CombatError>::failure( CombatError::NonFiniteVector );
	if ( !validUnitNormal( s.impactNormal ) )
		return fx::Result<fx::Unit, CombatError>::failure( CombatError::InvalidNormal );
	if ( !s.weapon.valid() )
		return fx::Result<fx::Unit, CombatError>::failure( CombatError::InvalidWeapon );
	if ( !isFiniteFloat( s.explicitEnergyJ ) )
		return fx::Result<fx::Unit, CombatError>::failure( CombatError::InvalidInput );
	if ( s.explicitEnergyJ < 0.f && std::fabs( s.explicitEnergyJ + 1.f ) > 1.e-6f )
		return fx::Result<fx::Unit, CombatError>::failure( CombatError::NegativeEnergy );
	if ( !isFiniteFloat( s.contactDurationSec ) ||
		 !( s.contactDurationSec > 1.e-5f && s.contactDurationSec <= 2.f ) ||
		 !isFiniteFloat( s.contactAreaCm2 ) || !( s.contactAreaCm2 > 0.f ) ||
		 !isFiniteFloat( s.tangentialDrawMps ) || s.tangentialDrawMps < 0.f ||
		 !isFiniteFloat( s.blastOverpressurePa ) || s.blastOverpressurePa < 0.f ||
		 !isFiniteFloat( s.blastPositivePhaseSec ) || s.blastPositivePhaseSec < 0.f ||
		 !isFiniteFloat( s.blastDecayB ) || s.blastDecayB < 0.f || !isFiniteFloat( s.impactHeightCm ) ||
		 s.impactHeightCm < 0.f || !isFiniteFloat( s.thermalFluxWm2 ) || s.thermalFluxWm2 < 0.f ||
		 !isFiniteFloat( s.acousticPressurePa ) || s.acousticPressurePa < 0.f )
		return fx::Result<fx::Unit, CombatError>::failure( CombatError::InvalidInput );
	return fx::Result<fx::Unit, CombatError>::success( fx::Unit{} );
#endif
}

inline void initializeIncidentMechanics( const StrikeInput& s, const IncidentKinematics& kin,
										 StrikeResolution& out,
										 const PreparedWeapon* prepWeapon = nullptr ) noexcept {
	out.modality = s.modality;
	out.hitZone = s.hitZone;
	out.incidentAngleRad = fastAcos01( kin.cosInc );

	// Compute tangential draw speed and edge alignment ONLY for Cut modality.
	if ( s.modality == HitModality::Cut ) {
		const V3 vTanVec = s.incomingVelMps + kin.n * kin.vNormal;
		const float vTan = simd_length( vTanVec ) + s.tangentialDrawMps;
		const V3 edgeDir = safeNormalize( s.bladeEdgeDir, kin.strikeDir );
		out.edgeAlignmentCos = clamp01( std::fabs( simd_dot( edgeDir, kin.strikeDir ) ) );
		out.slicePushRatio = vTan / std::max( kin.vNormal, 0.25f );
	} else {
		out.edgeAlignmentCos = 1.f;
		out.slicePushRatio = 0.f;
	}

	const float areaM2 = std::max( 1.e-6f, s.contactAreaCm2 * 1.e-4f );
	float inputJ = 0.f;
	float baseImpulseNs = 0.f;

	if ( s.explicitEnergyJ >= 0.f ) {
		inputJ = s.explicitEnergyJ;
	}

	switch ( s.modality ) {
		case HitModality::Cut:
		case HitModality::Thrust:
		case HitModality::Blunt:
		case HitModality::Sweep: {
			const float mEff = prepWeapon ? prepWeapon->effMass : s.weapon.effectiveStrikeMassKg();
			if ( s.explicitEnergyJ < 0.f )
				inputJ =
					0.5f * mEff * ( kin.speed * kin.speed + 0.35f * s.tangentialDrawMps * s.tangentialDrawMps );
			baseImpulseNs = mEff * std::max( kin.vNormal, kin.speed * 0.35f );
			if ( inputJ <= 0.f )
				baseImpulseNs = 0.f;
			break;
		}
		case HitModality::Shockwave: {
			const float bodyProjAreaM2 = std::max( 0.12f, areaM2 * 40.f );
			const float dragCd = 1.15f;
			float specImp = 0.f;
			float shapeFactor = 0.f;
			if ( s.blastDecayB >= 0.2f ) {
				const float b = s.blastDecayB;
				const float expNegB = std::exp( -b );
				if ( s.blastOverpressurePa > 0.f && s.blastPositivePhaseSec > 0.f ) {
					specImp =
						s.blastOverpressurePa * s.blastPositivePhaseSec * ( b - 1.f + expNegB ) / ( b * b );
				}
				if ( s.explicitEnergyJ < 0.f )
					shapeFactor = ( 1.f - expNegB * expNegB ) / ( 2.f * b );
			} else {
				specImp =
					friedlanderSpecificImpulse( s.blastOverpressurePa, s.blastPositivePhaseSec, s.blastDecayB );
				if ( s.explicitEnergyJ < 0.f )
					shapeFactor = ( 1.f - kExpNeg0p4 ) / 0.4f;
			}
			baseImpulseNs = dragCd * bodyProjAreaM2 * specImp;
			if ( s.explicitEnergyJ < 0.f ) {
				inputJ = ( s.blastOverpressurePa * s.blastOverpressurePa / kAirAcousticImpedancePaSM ) *
						 bodyProjAreaM2 * s.blastPositivePhaseSec * shapeFactor;
			}
			break;
		}
		case HitModality::Thermal:
		case HitModality::Cryo: {
			if ( s.explicitEnergyJ < 0.f )
				inputJ = s.thermalFluxWm2 * areaM2 * s.contactDurationSec;
			baseImpulseNs = 0.f;
			break;
		}
		case HitModality::Acoustic: {
			if ( s.explicitEnergyJ < 0.f ) {
				const float rmsPa = s.acousticPressurePa * 0.70710678f;
				inputJ = ( rmsPa * rmsPa / kAirAcousticImpedancePaSM ) * std::max( 0.02f, areaM2 ) *
						 s.contactDurationSec;
			}
			baseImpulseNs = s.acousticPressurePa * areaM2 * s.contactDurationSec;
			break;
		}
	}

	out.energy.inputJ = std::max( 0.f, inputJ );
	out.remainingKineticJ = out.energy.inputJ;
	out.transmittedImpulseNs = std::max( 0.f, baseImpulseNs );
	if ( s.modality == HitModality::Thrust && s.contactDurationSec > 0.f ) {
		const float peakForceN = ( 2.f * out.transmittedImpulseNs ) * kin.invDur;
		const float invTipAreaM2 =
			prepWeapon ? prepWeapon->invTipAreaM2 : ( 1.f / ( s.weapon.tipAreaMm2 * 1.e-6f ) );
		out.tipPressureMPa = ( peakForceN * invTipAreaM2 ) * 1.e-6f;
	}
}

inline void initializeIncidentMechanics( const StrikeInput& s, StrikeResolution& out ) noexcept {
	const IncidentKinematics kin = computeIncidentKinematics( s );
	initializeIncidentMechanics( s, kin, out );
}

// Stage 1: Physics-driven directional block, CoP deflection, timed parry, and wall rebound.
inline void evaluateGuardStage( const StrikeInput& s, const IncidentKinematics& kin,
								const GuardGeometryState& guard, const EnvironmentContactContext& env,
								StrikeResolution& out, const PreparedWeapon* attackPrep = nullptr,
								const PreparedWeapon* guardPrep = nullptr, float precomputedMuFoot = -1.f,
								const DamageModelConfig* cfg = nullptr ) noexcept {
	out.stagesVisited |= 1u;
	if ( out.energy.inputJ <= 0.f )
		return;

	// 1. Check Wall Rebound (swing arc clips adjacent stone/iron wall/pillar).
	const bool swingModality = ( s.modality == HitModality::Cut || s.modality == HitModality::Blunt ||
								 s.modality == HitModality::Sweep );
	const float swingClearanceCm =
		attackPrep ? attackPrep->swingClearanceCm : ( s.weapon.bladeLengthM * 100.f * 0.45f );
	const float wallReboundCapCm = cfg ? cfg->attackerWallReboundCm : 275.f;
	if ( swingModality && env.attackerWallDistanceCm < std::min( swingClearanceCm, wallReboundCapCm ) &&
		 validUnitNormal( env.attackerWallNormal ) ) {
		const V3 wallN = safeNormalize( env.attackerWallNormal );
		const float intoWall = simd_dot( kin.strikeDir, -wallN );
		if ( intoWall > 0.25f ) {
			out.defense = DefenseOutcome::WallRebound;
			out.wallReboundTriggered = true;
			const float reboundJ =
				out.remainingKineticJ * std::clamp( s.weapon.restitution + 0.18f, 0.25f, 0.72f );
			const float vibJ = ( out.remainingKineticJ - reboundJ ) * 0.45f;
			const float sparkWorkJ = out.remainingKineticJ - reboundJ - vibJ;
			out.energy.elasticReflectedJ += reboundJ;
			out.energy.weaponVibrationJ += vibJ;
			out.energy.guardDeflectWorkJ += sparkWorkJ;
			out.remainingKineticJ = 0.f;
			out.attackerRecoilImpulseNs = wallN * ( out.transmittedImpulseNs * ( 1.f + s.weapon.restitution ) );
			out.transmittedImpulseNs = 0.f;
			out.attackerPostureDamage += 18.f + 0.35f * out.energy.inputJ;
			out.weaponEdgeWearDelta +=
				0.035f * ( 1.f - 0.3f * s.weapon.sharpness ) + 0.0004f * out.energy.inputJ;
			out.weaponHarmonicAmp = clamp01( std::sqrt( vibJ / std::max( 1.f, out.energy.inputJ ) ) * 1.4f );
			return;
		}
	}

	// Non-mechanical environmental fields bypass blade parry (Shockwave/Thermal/Cryo/Acoustic).
	const bool blockableModality = ( static_cast<uint8_t>( s.modality ) <= 3u );
	if ( !guard.active || !blockableModality || guard.armCapacity <= 0.02f ) {
		out.defense = DefenseOutcome::Unblocked;
		return;
	}

	// 2. Exact Center-of-Percussion rigid-body percussion & lever-arm geometry.
	const float u = clamp01( guard.bladeContactFraction );
	const float guardBladeLenM = guardPrep ? guardPrep->bladeLengthM : guard.weapon.bladeLengthM;
	const float copFrac = guardPrep ? guardPrep->copFrac : guard.weapon.centerOfPercussionFraction();
	const float invCopM =
		guardPrep ? guardPrep->invCopM : ( 1.f / std::max( 1.e-4f, guard.weapon.centerOfPercussionM() ) );
	out.bladeContactFraction = u;
	out.contactBladeZone = classifyBladeZone( u, copFrac );

	const float rContactM = u * guardBladeLenM;
	// J_hand = J * (1 - r / x_cop): vanishes identically at Center of Percussion!
	const float percussionFactor = std::fabs( 1.f - rContactM * invCopM );
	out.handPercussionFactor = percussionFactor;

	// Directional alignment of defender's guard plane against incoming strike.
	const V3 guardN = validUnitNormal( guard.guardNormal ) ? safeNormalize( guard.guardNormal ) : kin.n;
	const float alignment = clamp01( simd_dot( guardN, -kin.strikeDir ) );
	if ( alignment < 0.22f ) {
		// Strike completely bypassed guard angle!
		out.defense = DefenseOutcome::Unblocked;
		return;
	}

	// Leverage advantage: Forte gives mechanical dominance; Foible yields wrist-wrenching torque.
	constexpr std::array<float, 4> kZoneLeverage = { 1.38f, 1.38f, 1.24f, 0.68f };
	const float zoneLeverage = kZoneLeverage[static_cast<size_t>( out.contactBladeZone )];

	const float absTiming = std::fabs( guard.timingDeltaSec );
	const float muFoot = ( precomputedMuFoot >= 0.f ) ? precomputedMuFoot : env.effectiveFootingFriction( cfg );
	const float footingFactor = std::clamp( 0.45f + 0.75f * muFoot, 0.35f, 1.15f );
	const float wristTorqueNm = ( rContactM * out.transmittedImpulseNs ) * kin.invDur;
	const float guardDemandPosture =
		( 0.42f * out.transmittedImpulseNs + 0.012f * wristTorqueNm ) / ( zoneLeverage * footingFactor );
	const float effectiveCapacity = guard.postureReserve * clamp01( guard.armCapacity ) * footingFactor;

	const float perfectWinSec = cfg ? cfg->perfectDeflectWindowSec : 0.055f;
	const float timedWinSec = cfg ? std::max( perfectWinSec, cfg->timedParryWindowSec ) : 0.125f;

	// Oblique deflection angle (glancing off angled steel)
	const bool obliqueGlance = ( alignment < 0.56f && absTiming > timedWinSec );

	// 3. Classify timing & geometric outcome
	if ( absTiming <= perfectWinSec && alignment >= 0.60f && out.contactBladeZone != BladeZone::Foible ) {
		// PERFECT DEFLECT: optimal CoP/Forte timing redirects angular momentum cleanly!
		out.defense = DefenseOutcome::PerfectDeflect;
		const float reflectFrac = 0.68f;
		const float vibFrac = 0.04f + 0.14f * clamp01( percussionFactor );
		const float reflectJ = out.remainingKineticJ * reflectFrac;
		const float vibJ = out.remainingKineticJ * vibFrac;
		const float workJ = out.remainingKineticJ - reflectJ - vibJ;
		out.energy.elasticReflectedJ += reflectJ;
		out.energy.weaponVibrationJ += vibJ;
		out.energy.guardDeflectWorkJ += workJ;
		out.remainingKineticJ = 0.f;

		// Redirected tangential impulse knocks attacker's blade wide open!
		const V3 tangent =
			safeNormalize( kin.strikeDir - guardN * simd_dot( kin.strikeDir, guardN ), V3{ 0.f, 1.f, 0.f } );
		out.attackerRecoilImpulseNs =
			( guardN * 0.75f + tangent * 0.66f ) * ( out.transmittedImpulseNs * 1.15f );
		out.transmittedImpulseNs *= 0.16f * ( 0.35f + percussionFactor );
		out.attackerPostureDamage += ( 26.f + 0.95f * guardDemandPosture ) * zoneLeverage;
		out.defenderPostureDamage += guardDemandPosture * 0.14f;
		out.weaponEdgeWearDelta += 0.004f;
		out.weaponHarmonicAmp = clamp01( 0.15f + 0.65f * percussionFactor );
		return;
	}

	if ( absTiming <= timedWinSec && alignment >= 0.42f ) {
		// TIMED PARRY: turns the strike; can still break a fatigued stance!
		out.defense = DefenseOutcome::TimedParry;
		const float reflectJ = out.remainingKineticJ * 0.54f;
		const float vibJ = out.remainingKineticJ * ( 0.08f + 0.16f * clamp01( percussionFactor ) );
		const float workJ = out.remainingKineticJ - reflectJ - vibJ;
		out.energy.elasticReflectedJ += reflectJ;
		out.energy.weaponVibrationJ += vibJ;
		out.energy.guardDeflectWorkJ += workJ;
		out.remainingKineticJ = 0.f;

		out.attackerRecoilImpulseNs = guardN * ( out.transmittedImpulseNs * 0.85f );
		out.transmittedImpulseNs *= 0.34f * ( 0.55f + 0.45f * percussionFactor );
		out.attackerPostureDamage += ( 16.f + 0.65f * guardDemandPosture ) * zoneLeverage;
		out.defenderPostureDamage += guardDemandPosture * 0.48f;
		if ( out.defenderPostureDamage > effectiveCapacity )
			out.defenderGuardBrokenAfterTurn = true;
		out.weaponEdgeWearDelta += 0.008f;
		out.weaponHarmonicAmp = clamp01( 0.25f + 0.65f * percussionFactor );
		return;
	}

	if ( obliqueGlance ) {
		// GLANCING DEFLECT: oblique blade angle sheds most kinetic energy tangentially
		out.defense = DefenseOutcome::GlancingDeflect;
		const float shedFrac = std::clamp( 0.76f - 0.25f * alignment, 0.50f, 0.82f );
		const float shedJ = out.remainingKineticJ * shedFrac;
		const float reflectJ = shedJ * 0.65f;
		const float workJ = shedJ - reflectJ;
		out.energy.elasticReflectedJ += reflectJ;
		out.energy.guardDeflectWorkJ += workJ;
		out.remainingKineticJ -= shedJ;
		out.attackerRecoilImpulseNs = guardN * ( out.transmittedImpulseNs * 0.35f );
		out.transmittedImpulseNs *= ( 1.f - shedFrac * 0.75f );
		out.defenderPostureDamage += guardDemandPosture * 0.35f;
		out.weaponEdgeWearDelta += 0.010f;
		out.weaponHarmonicAmp = clamp01( 0.20f + 0.40f * percussionFactor );
		return;
	}

	// Held Guard: SolidBlock vs GuardBreak!
	if ( guardDemandPosture > effectiveCapacity ) {
		// GUARD BREAK: defender's wrist/stance collapses, residual energy bleeds through!
		out.defense = DefenseOutcome::GuardBreak;
		out.defenderGuardBrokenAfterTurn = true;
		const float absorbedRatio = clamp01( effectiveCapacity / std::max( 1.e-4f, guardDemandPosture ) );
		const float arrestedFrac = std::clamp( 0.22f + 0.42f * absorbedRatio, 0.22f, 0.64f );
		const float arrestedJ = out.remainingKineticJ * arrestedFrac;
		const float vibJ = arrestedJ * ( 0.20f + 0.20f * clamp01( percussionFactor ) );
		const float workJ = arrestedJ - vibJ;
		out.energy.weaponVibrationJ += vibJ;
		out.energy.guardDeflectWorkJ += workJ;
		out.remainingKineticJ -= arrestedJ;
		out.attackerRecoilImpulseNs = guardN * ( out.transmittedImpulseNs * 0.25f * absorbedRatio );
		out.transmittedImpulseNs *= ( 1.f - 0.35f * absorbedRatio );
		out.defenderPostureDamage += guardDemandPosture * 1.25f;
		out.weaponEdgeWearDelta += 0.016f;
		out.weaponHarmonicAmp = clamp01( 0.55f + 0.45f * percussionFactor );
		return;
	}

	// SOLID BLOCK: blade arrested, momentum transfers into defender's grounded stance.
	out.defense = DefenseOutcome::SolidBlock;
	const float guardRest = guardPrep ? guardPrep->restitution : guard.weapon.restitution;
	const float reflectFrac = std::clamp( 0.20f + 0.40f * guardRest, 0.15f, 0.45f );
	const float vibFrac = std::clamp( 0.08f + 0.22f * percussionFactor, 0.05f, 0.32f );
	const float bleedThroughFrac = ( s.modality == HitModality::Blunt ) ? 0.18f : 0.04f;
	const float reflectJ = out.remainingKineticJ * reflectFrac;
	const float vibJ = out.remainingKineticJ * vibFrac;
	const float bleedJ = out.remainingKineticJ * bleedThroughFrac;
	const float guardWorkJ = std::max( 0.f, out.remainingKineticJ - reflectJ - vibJ - bleedJ );
	out.energy.elasticReflectedJ += reflectJ;
	out.energy.weaponVibrationJ += vibJ;
	out.energy.guardDeflectWorkJ += guardWorkJ;
	out.remainingKineticJ = bleedJ;

	out.attackerRecoilImpulseNs = guardN * ( out.transmittedImpulseNs * ( 0.45f + 0.35f * guardRest ) );
	out.transmittedImpulseNs *= ( 0.68f + 0.18f * percussionFactor );
	out.defenderPostureDamage += guardDemandPosture;
	out.attackerPostureDamage += guardDemandPosture * 0.22f * zoneLeverage;
	out.weaponEdgeWearDelta += 0.012f;
	out.weaponHarmonicAmp = clamp01( 0.25f + 0.60f * percussionFactor );
}

inline void evaluateGuardStage( const StrikeInput& s, const GuardGeometryState& guard,
								const EnvironmentContactContext& env, StrikeResolution& out,
								const DamageModelConfig* cfg = nullptr ) noexcept {
	const IncidentKinematics kin = computeIncidentKinematics( s );
	evaluateGuardStage( s, kin, guard, env, out, nullptr, nullptr, -1.f, cfg );
}

// Stage 2: Environmental surface / hazard medium interaction (puddle/snow/gas/oil).
inline void evaluateEnvironmentHazardStage( const StrikeInput& s, const EnvironmentContactContext& env,
											StrikeResolution& out ) noexcept {
	out.stagesVisited |= 2u;
	out.effectiveSurfaceWetness = clamp01( std::max( out.effectiveSurfaceWetness, env.surfaceWetness ) );
	if ( env.medium != EnvironmentMedium::Air && out.energy.inputJ > 1.5f ) {
		out.hasSurfaceDisturbance = true;
		out.disturbanceMedium = env.medium;
		const float coupling = ( s.modality == HitModality::Shockwave ) ? 0.45f
							   : ( s.modality == HitModality::Sweep )	? 0.28f
																		: 0.16f;
		out.disturbanceEnergyJ = out.energy.inputJ * coupling;
		out.disturbanceRadiusCm = std::clamp(
			18.f + std::sqrt( out.disturbanceEnergyJ ) * 6.5f + env.mediumDepthCm * 1.4f, 15.f, 240.f );
	}
}

// Stage 3: Exact 5-Layer Armor & Tissue Stack Energy Partitioning.
inline void evaluateArmorStackStage( const StrikeInput& s, const IncidentKinematics& kin,
									 const ArmorTissueStack& stack, const EnvironmentContactContext& env,
									 StrikeResolution& out, const PreparedWeapon* attackPrep = nullptr,
									 const DamageModelConfig* cfg = nullptr ) noexcept {
	out.stagesVisited |= 4u;
	if ( out.energy.inputJ <= 0.f || out.remainingKineticJ <= 0.f )
		return;

	const float zoneVuln = cfg ? cfg->hitZoneVulnerabilityFor( s.hitZone ) : hitZoneVulnerability( s.hitZone );
	const float effSurfaceWetness = out.effectiveSurfaceWetness >= 0.f
										? std::max( env.surfaceWetness, out.effectiveSurfaceWetness )
										: env.surfaceWetness;
	const float areaM2 = std::max( 1.e-6f, s.contactAreaCm2 * 1.e-4f );
	float remJ = out.remainingKineticJ;

	// Special physics for Thermal / Cryo / Acoustic modalities coupled to wetness & conductivity
	if ( s.modality == HitModality::Thermal || s.modality == HitModality::Cryo ) {
		float transmittedHeatJ = remJ;
		float steamBufferUsedJ = 0.f;
		uint32_t mask = stack.outerPresentMask();
		while ( mask ) {
			const uint32_t i = uint32_t( std::countr_zero( mask ) );
			mask &= mask - 1u;
			const auto& L = stack.layers[i];
			const float wet = clamp01( std::max( L.wetness, effSurfaceWetness * 0.5f ) );
			// Effective thermal conductivity jumps dramatically when porous cloth/padding is wet!
			const float effK = L.thermalConductivityWmK * ( 1.f - wet ) +
							   std::max( L.thermalConductivityWmK, kWaterConductivityWmK ) * wet;
			const float hM = L.thicknessMm * 1.e-3f;
			const float thermalResistance = hM / std::max( 0.01f, effK );
			if ( s.modality == HitModality::Thermal ) {
				// Latent heat of surface moisture briefly buffers flash heat before scalding!
				const float filmWaterKg = wet * areaM2 * 0.00035f * 1000.f; // up to 0.35 mm film
				const float latentCapJ = filmWaterKg * kWaterLatentHeatJPerKg * 0.15f;
				const float buffered = std::min( transmittedHeatJ * 0.45f, latentCapJ );
				steamBufferUsedJ += buffered;
				transmittedHeatJ -= buffered;
				const float insulFrac = clamp01( thermalResistance / ( thermalResistance + 0.035f ) ) *
										( 0.45f + 0.55f * L.integrity );
				const float blocked = transmittedHeatJ * insulFrac;
				out.energy.paddingDampedJ += blocked;
				transmittedHeatJ -= blocked;
				out.armorWearDelta[i] += clamp01( ( blocked + buffered ) * ( 1.f / 650.f ) );
			} else {
				// Cryo: wet fabric conducts chill rapidly (up to 15x dry wool!) & weakens insulation!
				const float insulFrac = clamp01( thermalResistance / ( thermalResistance + 0.040f ) ) *
										( 1.f - 0.72f * wet ) * ( 0.45f + 0.55f * L.integrity );
				const float blocked = transmittedHeatJ * insulFrac;
				out.energy.paddingDampedJ += blocked;
				transmittedHeatJ -= blocked;
				out.armorWearDelta[i] += clamp01( wet * 0.02f );
			}
		}
		out.energy.residualUnassignedJ += steamBufferUsedJ;
		const auto& tissue = stack.layer( ArmorLayerKind::TissueBone );
		const float tissueWetBoost =
			( s.modality == HitModality::Cryo ) ? ( 1.f + 0.85f * clamp01( tissue.wetness ) ) : 1.f;
		const float tissueWork = std::min( transmittedHeatJ, transmittedHeatJ * 0.85f );
		out.energy.tissueTraumaJ += tissueWork;
		out.energy.residualUnassignedJ += ( transmittedHeatJ - tissueWork );
		out.remainingKineticJ = 0.f;
		// Temperature shift in C (specific heat tissue ~3500 J/(kg*K), local affected patch ~0.18 kg)
		const float deltaC = ( tissueWork / ( 3500.f * 0.18f ) ) * tissueWetBoost * 6.5f;
		out.thermalLoadC = ( s.modality == HitModality::Thermal ) ? deltaC : ( -deltaC );
		out.physicalDamage += tissueWork * 0.42f * zoneVuln * tissueWetBoost;
		if ( s.modality == HitModality::Cryo )
			out.limbDisabilityDelta += clamp01( deltaC * 0.065f );
		else
			out.limbDisabilityDelta += clamp01( deltaC * 0.040f );
		return;
	}

	if ( s.modality == HitModality::Acoustic ) {
		float acousticAmp = 1.0f;
		uint32_t mask = stack.presentMask() & 0x0Fu;
		while ( mask ) {
			const uint32_t i = uint32_t( std::countr_zero( mask ) );
			mask &= mask - 1u;
			const auto& L = stack.layers[i];
			if ( L.kind == ArmorLayerKind::Plate )
				acousticAmp *= ( 1.f + 0.65f * L.acousticCoupling * L.integrity ); // Hollow plate ringing!
			else if ( L.kind == ArmorLayerKind::Padding || L.kind == ArmorLayerKind::OuterCoat ) {
				const float damp = std::min( remJ, remJ * L.bluntDamping * 0.65f * L.integrity );
				out.energy.paddingDampedJ += damp;
				remJ -= damp;
				acousticAmp *= ( 1.f - 0.35f * L.bluntDamping );
			}
		}
		const float earTraumaJ = std::min( remJ, remJ * 0.60f );
		out.energy.tissueTraumaJ += earTraumaJ;
		remJ -= earTraumaJ;
		out.remainingKineticJ = remJ;
		const float splPressure = s.acousticPressurePa * acousticAmp;
		out.acousticStunSec = clamp01( ( splPressure - 400.f ) * ( 1.f / 32000.f ) ) * 2.4f;
		out.physicalDamage += earTraumaJ * 0.30f * zoneVuln;
		out.defenderPostureDamage += out.acousticStunSec * 14.f;
		return;
	}

	// Mechanical modalities: Cut, Thrust, Blunt, Sweep, Shockwave
	// Atkins slice-push efficiency factor for Cut:
	const float xi = out.slicePushRatio;
	const float sliceFactor =
		( s.modality == HitModality::Cut ) ? ( 1.f + ( 1.35f * xi * xi ) / ( 1.f + 0.45f * xi * xi ) ) : 1.0f;
	const float edgeAlignSq = out.edgeAlignmentCos * out.edgeAlignmentCos;
	// Hoist loop-invariant Cut / Thrust geometry outside the armor loop.
	const float cutLengthM =
		( s.modality == HitModality::Cut ) ? std::clamp( std::sqrt( areaM2 ) * 2.4f, 0.02f, 0.22f ) : 0.f;
	const float tipDiamM = ( s.modality == HitModality::Thrust )
							   ? ( attackPrep ? attackPrep->tipDiamM
											  : ( 2.f * std::sqrt( ( s.weapon.tipAreaMm2 * 1.e-6f ) / kPiF ) ) )
							   : 0.f;
	const float cEff = std::max( kin.cosInc, kCos1p48Rad );
	const float cEffSq = cEff * cEff;
	const float oneMinusCSq = 1.f - cEffSq;
	bool penetratedOuterArmor = true;

	// Traverse present outer armor layers via 4-bit bitmask: OuterCoat(0) -> Plate(1) -> Mail(2) -> Padding(3)
	uint32_t mask = stack.outerPresentMask();
	while ( mask && remJ > 1.e-6f ) {
		const uint32_t i = uint32_t( std::countr_zero( mask ) );
		mask &= mask - 1u;
		const auto& L = stack.layers[i];

		const float effIntegrity = std::max( 0.10f, clamp01( L.integrity ) );
		const float hM = L.thicknessMm * 1.e-3f;

		// 1. Oblique Thrust Glacis Deflection on rigid steel Plate (exact zero-trig algebraic identity)!
		if ( L.kind == ArmorLayerKind::Plate && s.modality == HitModality::Thrust && L.integrity > 0.35f ) {
			const float biteLimit = L.surfaceFriction * ( 1.f + 0.45f * s.weapon.sharpness ) + 0.18f;
			if ( oneMinusCSq > ( biteLimit * biteLimit ) * cEffSq ) {
				out.defense = DefenseOutcome::GlancingDeflect;
				const float reflectJ = remJ * std::clamp( 0.72f + 0.20f * L.restitution, 0.65f, 0.90f );
				const float scratchJ = ( remJ - reflectJ ) * 0.60f;
				const float vibJ = ( remJ - reflectJ ) * 0.30f;
				out.energy.elasticReflectedJ += reflectJ;
				out.energy.plasticArmorJ += scratchJ;
				out.energy.weaponVibrationJ += vibJ;
				remJ -= ( reflectJ + scratchJ + vibJ );
				out.transmittedImpulseNs *= 0.28f;
				out.weaponEdgeWearDelta += 0.025f;
				out.armorWearDelta[i] += 0.015f;
				penetratedOuterArmor = false;
				continue;
			}
		}

		// 2. Elastic surface reflection
		const float reflectFrac = std::clamp(
			L.restitution * ( s.modality == HitModality::Cut ? ( 1.f - 0.65f * edgeAlignSq ) : 0.45f ), 0.f,
			0.55f );
		const float reflectJ = std::min( remJ, remJ * reflectFrac );
		out.energy.elasticReflectedJ += reflectJ;
		remJ -= reflectJ;
		if ( remJ <= 1.e-6f )
			break;

		// 3. Modality-specific penetration / denting / viscoelastic work
		if ( s.modality == HitModality::Cut ) {
			// Rigid Plate & riveted Mail strongly resist edge cuts!
			const float cutAreaM2 = hM * cutLengthM;
			const float hardnessRatio = s.weapon.hardnessMPa / std::max( 1.f, L.yieldStrengthMPa );
			const float cutDemandJ = ( L.cutToughnessJm2 * cutAreaM2 * effIntegrity ) /
									 std::max( 0.15f, sliceFactor * ( 0.20f + 0.80f * edgeAlignSq ) *
														  std::clamp( hardnessRatio, 0.25f, 2.5f ) );

			if ( L.kind == ArmorLayerKind::Plate || L.kind == ArmorLayerKind::Mail ) {
				// Steel plate cannot be sliced cleanly by a sword edge; energy goes into plastic score,
				// blade vibration, edge dulling, and a small transmitted blunt shock.
				const float bluntTransmission = ( L.kind == ArmorLayerKind::Plate ) ? 0.26f : 0.36f;
				const float absorbBudget = remJ * ( 1.f - bluntTransmission );
				const float plasticJ =
					std::min( absorbBudget, std::max( absorbBudget * 0.72f, cutDemandJ * 0.5f ) );
				const float vibJ = std::max( 0.f, absorbBudget - plasticJ );
				out.energy.plasticArmorJ += plasticJ;
				out.energy.weaponVibrationJ += vibJ;
				remJ -= ( plasticJ + vibJ );
				out.armorWearDelta[i] += clamp01( plasticJ / std::max( 80.f, cutDemandJ * 2.5f ) );
				out.weaponEdgeWearDelta += ( L.kind == ArmorLayerKind::Plate ? 0.030f : 0.018f ) *
										   clamp01( plasticJ * ( 1.f / 60.f ) );
				out.weaponHarmonicAmp = std::max( out.weaponHarmonicAmp, clamp01( vibJ * ( 1.f / 35.f ) ) );
				penetratedOuterArmor = false;
			} else {
				// Cloth / leather / quilted padding can be severed if remJ exceeds cutDemandJ!
				const float cutSpent = std::min( remJ, cutDemandJ );
				out.energy.cutWorkJ += cutSpent;
				remJ -= cutSpent;
				out.armorWearDelta[i] += clamp01( cutSpent / std::max( 10.f, cutDemandJ ) );
				if ( cutSpent < cutDemandJ * 0.92f )
					penetratedOuterArmor = false;
			}
		} else if ( s.modality == HitModality::Thrust ) {
			const float plugShearAreaM2 = kPiF * tipDiamM * hM;
			const float shearYieldPa = L.yieldStrengthMPa * 1.e6f * 0.58f * effIntegrity;
			const float punchWorkJ =
				shearYieldPa * plugShearAreaM2 * hM * 1.6f + L.cutToughnessJm2 * plugShearAreaM2;

			if ( L.kind == ArmorLayerKind::Plate && out.tipPressureMPa < L.yieldStrengthMPa * effIntegrity ) {
				// Failed to perforate steel plate -> plastic dent + blade shock + blunt transmission!
				const float bluntShare = 0.24f;
				const float dentJ = remJ * ( 1.f - bluntShare ) * 0.75f;
				const float vibJ = remJ * ( 1.f - bluntShare ) * 0.25f;
				out.energy.plasticArmorJ += dentJ;
				out.energy.weaponVibrationJ += vibJ;
				remJ -= ( dentJ + vibJ );
				out.armorWearDelta[i] += clamp01( dentJ / std::max( 60.f, punchWorkJ ) );
				out.weaponEdgeWearDelta += 0.020f * clamp01( dentJ * ( 1.f / 50.f ) );
				penetratedOuterArmor = false;
			} else {
				// Mail rings wedge open under sharp thrust tip (~0.55x plate work)
				const float effectiveWork =
					( L.kind == ArmorLayerKind::Mail ) ? ( punchWorkJ * 0.52f ) : punchWorkJ;
				const float spent = std::min( remJ, effectiveWork );
				out.energy.cutWorkJ += spent;
				remJ -= spent;
				out.armorWearDelta[i] += clamp01( spent / std::max( 12.f, effectiveWork ) );
				if ( spent < effectiveWork * 0.90f )
					penetratedOuterArmor = false;
			}
		} else {
			// Blunt / Sweep / Shockwave: Plate dents plastically yet transmits shockwave!
			// Padding absorbs shockwave energy via viscoelastic hysteresis!
			if ( L.kind == ArmorLayerKind::Plate || L.kind == ArmorLayerKind::Mail ) {
				const float dentShare = ( L.kind == ArmorLayerKind::Plate ) ? 0.22f : 0.16f;
				const float plasticJ = std::min( remJ, remJ * dentShare * ( 0.6f + 0.4f * effIntegrity ) );
				const float vibJ = std::min( remJ - plasticJ, remJ * 0.06f );
				out.energy.plasticArmorJ += plasticJ;
				out.energy.weaponVibrationJ += vibJ;
				remJ -= ( plasticJ + vibJ );
				out.armorWearDelta[i] += clamp01( plasticJ * ( 1.f / 180.f ) );
				if ( L.kind == ArmorLayerKind::Plate && s.modality == HitModality::Shockwave )
					out.acousticStunSec += clamp01( plasticJ * ( 1.f / 90.f ) ) * 0.35f * L.acousticCoupling;
				penetratedOuterArmor = false;
			} else {
				const float padFrac =
					clamp01( L.bluntDamping * effIntegrity * ( 0.65f + 0.03f * L.thicknessMm ) );
				const float dampedJ = std::min( remJ, remJ * padFrac );
				out.energy.paddingDampedJ += dampedJ;
				remJ -= dampedJ;
				out.armorWearDelta[i] += clamp01( dampedJ * ( 1.f / 220.f ) );
			}
		}
	}

	// 4. Inner Layer [4]: Anatomical Tissue & Bone Trauma
	if ( remJ > 1.e-6f ) {
		const auto& tissue = stack.layer( ArmorLayerKind::TissueBone );
		// Reserve a bounded fraction for whole-body recoil kinetic energy in CombatantStage.
		const float tissueCaptureFrac = ( s.modality == HitModality::Cut || s.modality == HitModality::Thrust )
											? ( penetratedOuterArmor ? 0.82f : 0.48f )
											: ( s.modality == HitModality::Sweep ? 0.35f : 0.58f );
		const float tissueJ = std::min( remJ, remJ * tissueCaptureFrac );
		out.energy.tissueTraumaJ += tissueJ;
		remJ -= tissueJ;

		const float lacerationFactor =
			( ( s.modality == HitModality::Cut || s.modality == HitModality::Thrust ) && penetratedOuterArmor )
				? ( 1.30f * ( 0.35f + 0.65f * edgeAlignSq ) )
				: 0.90f;
		out.physicalDamage += tissueJ * lacerationFactor * zoneVuln;

		// Bleed rate scales strictly with open laceration/perforation into vascular soft tissue
		if ( penetratedOuterArmor && ( s.modality == HitModality::Cut || s.modality == HitModality::Thrust ) &&
			 tissueJ > 6.f ) {
			out.bleedRatePerSec += ( tissueJ - 6.f ) * 0.025f * zoneVuln;
		}
		// Local joint/limb disability (contusion, tendon shear, bone fracture risk)
		const float boneYieldThresholdJ = 42.f * ( 0.65f + 0.35f * tissue.integrity );
		out.limbDisabilityDelta += clamp01( tissueJ / ( boneYieldThresholdJ * 2.2f ) ) *
								   ( s.hitZone == HitZone::Torso ? 0.45f : 1.0f );

		if ( s.modality == HitModality::Shockwave && s.blastOverpressurePa > 35000.f ) {
			out.acousticStunSec += clamp01( ( s.blastOverpressurePa - 35000.f ) * ( 1.f / 120000.f ) ) * 1.8f;
		}

		// Severable limb / anatomical detachment check
		const float detThreshJ =
			cfg ? cfg->zoneDetachmentThresholdJFor( s.hitZone ) : zoneDetachmentThresholdJ( s.hitZone );
		if ( isSeverableZone( s.hitZone ) && penetratedOuterArmor &&
			 ( s.modality == HitModality::Cut || s.modality == HitModality::Blunt ) && tissueJ >= detThreshJ ) {
			out.shouldDetachLimb = true;
		}
	}

	out.remainingKineticJ = remJ;
}

inline void evaluateArmorStackStage( const StrikeInput& s, const ArmorTissueStack& stack,
									 const EnvironmentContactContext& env, StrikeResolution& out,
									 const DamageModelConfig* cfg = nullptr ) noexcept {
	const IncidentKinematics kin = computeIncidentKinematics( s );
	evaluateArmorStackStage( s, kin, stack, env, out, nullptr, cfg );
}

// Stage 4: Combatant Biomechanics (Footing Friction, Sweep Torque, Cornered Crush,
// Energy Closure & Artist Stylization Mapping).
inline void evaluateCombatantStage( const StrikeInput& s, const IncidentKinematics& kin, float defenderMassKg,
									float baseOfSupportRadiusM, float lethalTraumaThreshold,
									const EnvironmentContactContext& env, const StylizationProfile& style,
									StrikeResolution& out, float precomputedMuFoot = -1.f,
									const DamageModelConfig* cfg = nullptr ) noexcept {
	out.stagesVisited |= 8u;
	out.defenderMassKg = std::max( 10.f, defenderMassKg );
	const float invDefMass = 1.f / out.defenderMassKg;

	// 1. Directional physical impulse on defender
	const V3 impulseDir = safeNormalize( kin.strikeDir * 0.72f + ( -kin.n ) * 0.28f, -kin.n );
	out.defenderImpulseNs = impulseDir * out.transmittedImpulseNs;

	// 2. Footing Friction Traction & Slip Mechanics
	const V3 horizImp{ out.defenderImpulseNs.x, out.defenderImpulseNs.y, 0.f };
	const float horizMagNs = simd_length( horizImp );
	EnvironmentContactContext effEnv = env;
	if ( out.effectiveSurfaceWetness >= 0.f )
		effEnv.surfaceWetness = std::max( effEnv.surfaceWetness, out.effectiveSurfaceWetness );
	const float muFoot = ( precomputedMuFoot >= 0.f && effEnv.surfaceWetness == env.surfaceWetness )
							 ? precomputedMuFoot
							 : effEnv.effectiveFootingFriction( cfg );
	const float normalLoadN = out.defenderMassKg * physics::rigid::gravityMps2 +
							  std::max( 0.f, -out.defenderImpulseNs.z * kin.invDur );
	const float maxStaticFrictionNs = muFoot * normalLoadN * std::max( 0.025f, s.contactDurationSec * 4.f );

	if ( env.footing == FootingSurface::Airborne ) {
		out.lostFooting = true;
		out.slipDistanceCm = ( horizMagNs * invDefMass ) * 35.f;
	} else if ( horizMagNs > maxStaticFrictionNs && horizMagNs > 1.e-3f ) {
		out.lostFooting = true;
		const float excessNs = horizMagNs - maxStaticFrictionNs;
		const float slipVelMps = excessNs * invDefMass;
		const float decelMps2 = std::max( 0.5f, muFoot * physics::rigid::gravityMps2 );
		out.slipDistanceCm = std::min( 260.f, ( ( slipVelMps * slipVelMps ) / ( 2.f * decelMps2 ) ) * 100.f );
		out.defenderPostureDamage += excessNs * ( 0.85f + 0.90f * ( 1.f - clamp01( muFoot ) ) );
	}

	// 3. Sweep Rotational Overturning Torque vs Base-of-Support Gravitational Restoring Torque
	if ( s.modality == HitModality::Sweep && out.transmittedImpulseNs > 0.f ) {
		const float leverM = std::max( 0.12f, s.impactHeightCm * 0.01f );
		const float sweepTorqueNm = ( horizMagNs / std::max( 0.015f, s.contactDurationSec * 3.f ) ) * leverM;
		const float restoringTorqueNm = out.defenderMassKg * physics::rigid::gravityMps2 *
										std::max( 0.10f, baseOfSupportRadiusM ) * std::max( 0.12f, muFoot );
		if ( sweepTorqueNm > restoringTorqueNm ) {
			out.lostFooting = true;
			const float ratio = sweepTorqueNm / std::max( 1.f, restoringTorqueNm );
			out.defenderPostureDamage += 18.f * std::min( 4.f, ratio );
		}
	}

	// 4. Exact Recoil Kinetic Energy & Cornered Wall Crush
	const float rawRecoilKeJ = ( out.transmittedImpulseNs * out.transmittedImpulseNs ) * ( 0.5f * invDefMass );
	const float recoilBudgetJ = std::min( out.remainingKineticJ, rawRecoilKeJ );

	bool cornered = false;
	const float backWallDistCap = cfg ? std::max( 1.f, cfg->defenderBackWallCrushCm ) : 28.f;
	if ( env.defenderBackWallDistanceCm < backWallDistCap && validUnitNormal( env.defenderBackWallNormal ) &&
		 horizMagNs > 1.5f ) {
		const V3 wallN = safeNormalize( env.defenderBackWallNormal );
		const float intoBackWall = simd_dot( safeNormalize( horizImp ), -wallN );
		if ( intoBackWall > 0.35f ) {
			cornered = true;
			out.corneredCrushTriggered = true;
			const float crushShare =
				clamp01( ( 1.f - env.defenderBackWallDistanceCm * ( 1.f / backWallDistCap ) ) * intoBackWall );
			const float crushJ = recoilBudgetJ * crushShare;
			out.energy.environmentalCrushJ += crushJ;
			out.energy.recoilKineticJ += ( recoilBudgetJ - crushJ );
			out.remainingKineticJ -= recoilBudgetJ;
			// Secondary blunt crush trauma & massive stance compression!
			out.physicalDamage += crushJ * 1.15f + 0.35f * horizMagNs * crushShare;
			out.defenderPostureDamage += 20.f * crushShare + 0.55f * crushJ;
			out.defenderImpulseNs -= wallN * std::min( 0.f, simd_dot( out.defenderImpulseNs, wallN ) );
		}
	}
	if ( !cornered ) {
		out.energy.recoilKineticJ += recoilBudgetJ;
		out.remainingKineticJ -= recoilBudgetJ;
	}

	// Close exact energy ledger: remaining energy goes to acoustic/thermal micro-dissipation.
	if ( out.remainingKineticJ > 0.f ) {
		out.energy.residualUnassignedJ += out.remainingKineticJ;
		out.remainingKineticJ = 0.f;
	}

	// Posture shock from direct blunt/trauma load
	out.defenderPostureDamage += 0.22f * out.energy.tissueTraumaJ + 0.08f * out.energy.paddingDampedJ;
	out.fatalTrauma = ( out.physicalDamage >= lethalTraumaThreshold ) ||
					  ( out.shouldDetachLimb && ( s.hitZone == HitZone::Head || s.hitZone == HitZone::Neck ) );

	// 5. Artist Stylization Mapping (Strictly Separate from Physical Invariants!)
	const float energyNorm = clamp01( out.energy.inputJ * ( 1.f / 160.f ) );
	float baseHitstopSec = 0.010f + 0.036f * energyNorm;
	if ( out.defense == DefenseOutcome::PerfectDeflect )
		baseHitstopSec = 0.038f + 0.020f * energyNorm;
	else if ( out.defense == DefenseOutcome::GuardBreak )
		baseHitstopSec = 0.045f + 0.025f * energyNorm;
	else if ( out.energy.inputJ <= 0.f )
		baseHitstopSec = 0.f;
	out.hitstopSeconds = baseHitstopSec * style.hitstopScale;

	out.stylizedKnockbackImpulseNs = out.defenderImpulseNs * style.impulseExaggeration;
	out.stylizedAttackerRecoilNs = out.attackerRecoilImpulseNs * style.recoilExaggeration;

	const bool metalClash =
		( out.defense == DefenseOutcome::PerfectDeflect || out.defense == DefenseOutcome::TimedParry ||
		  out.defense == DefenseOutcome::SolidBlock || out.defense == DefenseOutcome::GlancingDeflect ||
		  out.defense == DefenseOutcome::WallRebound );
	const float baseSpark = metalClash ? ( ( out.defense == DefenseOutcome::PerfectDeflect ? 1.0f : 0.55f ) *
										   ( 0.35f + 0.65f * energyNorm ) )
									   : 0.f;
	out.parrySparkIntensity = baseSpark * style.parrySparkYield;

	const float baseShockRadiusCm =
		( out.defense == DefenseOutcome::PerfectDeflect ) ? ( 55.f + 45.f * energyNorm )
		: ( out.defense == DefenseOutcome::TimedParry )	  ? ( 28.f + 22.f * energyNorm )
		: ( s.modality == HitModality::Shockwave )		  ? ( 140.f + 120.f * energyNorm )
														  : 0.f;
	out.parryShockwaveRadiusCm = baseShockRadiusCm * style.parryArcShockwave;
	out.staggerArcMultiplier =
		( out.lostFooting || out.defense == DefenseOutcome::GuardBreak ? 1.25f : 1.0f ) * style.staggerArcScale;
	out.cameraShakeIntensity =
		clamp01( ( 0.18f * energyNorm + ( out.defense == DefenseOutcome::PerfectDeflect ? 0.25f : 0.f ) +
				   ( out.corneredCrushTriggered ? 0.30f : 0.f ) ) *
				 style.cameraShakeScale );
}

inline void evaluateCombatantStage( const StrikeInput& s, float defenderMassKg, float baseOfSupportRadiusM,
									float lethalTraumaThreshold, const EnvironmentContactContext& env,
									const StylizationProfile& style, StrikeResolution& out,
									const DamageModelConfig* cfg = nullptr ) noexcept {
	const IncidentKinematics kin = computeIncidentKinematics( s );
	evaluateCombatantStage( s, kin, defenderMassKg, baseOfSupportRadiusM, lethalTraumaThreshold, env, style,
							out, -1.f, cfg );
}

// ============================================================================
// Direct Zero-Overhead Pure Combat Resolution (Non-ECS / Batch / Physics Hook)
// ============================================================================
inline void resetStrikeResolutionAccumulators( StrikeResolution& out ) noexcept {
	out.defense = DefenseOutcome::Unblocked;
	out.contactBladeZone = BladeZone::CenterOfPercussion;
	out.bladeContactFraction = 0.65f;
	out.tipPressureMPa = 0.f;
	out.handPercussionFactor = 0.f;
	out.energy = {};
	out.physicalDamage = 0.f;
	out.armorWearDelta = {};
	out.limbDisabilityDelta = 0.f;
	out.bleedRatePerSec = 0.f;
	out.thermalLoadC = 0.f;
	out.acousticStunSec = 0.f;
	out.weaponEdgeWearDelta = 0.f;
	out.weaponHarmonicAmp = 0.f;
	out.defenderPostureDamage = 0.f;
	out.attackerPostureDamage = 0.f;
	out.defenderGuardBrokenAfterTurn = false;
	out.attackerRecoilImpulseNs = {};
	out.slipDistanceCm = 0.f;
	out.lostFooting = false;
	out.corneredCrushTriggered = false;
	out.wallReboundTriggered = false;
	out.shouldDetachLimb = false;
	out.fatalTrauma = false;
	out.hasSurfaceDisturbance = false;
	out.disturbanceMedium = EnvironmentMedium::Air;
	out.disturbanceEnergyJ = 0.f;
	out.disturbanceRadiusCm = 0.f;
	out.effectiveSurfaceWetness = -1.f;
	out.stagesVisited = 0u;
}

// Zero-copy out-ref direct strike resolution (avoids 304 B return-value move copy).
inline fx::Result<fx::Unit, CombatError> resolveStrikeDirectInto(
	const StrikeInput& strike, const GuardGeometryState& guard, const ArmorTissueStack& armor,
	const EnvironmentContactContext& env, StrikeResolution& out,
	const StylizationProfile& style = StylizationProfile::realismDefault(), float defenderMassKg = 62.f,
	float baseOfSupportRadiusM = 0.24f, float lethalTraumaThreshold = 140.f,
	const PreparedWeapon* attackPrep = nullptr, const PreparedWeapon* guardPrep = nullptr,
	const DamageModelConfig* cfg = nullptr ) noexcept {
	const auto valid = validateStrikeInput( strike, style );
	if ( !valid )
		return fx::Result<fx::Unit, CombatError>::failure( valid.error() );

	resetStrikeResolutionAccumulators( out );
	const float muFoot = env.effectiveFootingFriction( cfg );
	const IncidentKinematics kin = computeIncidentKinematics( strike );
	initializeIncidentMechanics( strike, kin, out, attackPrep );
	evaluateGuardStage( strike, kin, guard, env, out, attackPrep, guardPrep, muFoot, cfg );
	evaluateEnvironmentHazardStage( strike, env, out );
	evaluateArmorStackStage( strike, kin, armor, env, out, attackPrep, cfg );
	evaluateCombatantStage( strike, kin, defenderMassKg, baseOfSupportRadiusM, lethalTraumaThreshold, env,
							style, out, muFoot, cfg );
	if ( cfg && cfg->defaultGlobalDamageScale != 1.0f && isFiniteFloat( cfg->defaultGlobalDamageScale ) &&
		 cfg->defaultGlobalDamageScale >= 0.f ) {
		out.physicalDamage *= cfg->defaultGlobalDamageScale;
		out.fatalTrauma =
			( out.physicalDamage >= lethalTraumaThreshold ) ||
			( out.shouldDetachLimb && ( strike.hitZone == HitZone::Head || strike.hitZone == HitZone::Neck ) );
	}
	return fx::Result<fx::Unit, CombatError>::success( fx::Unit{} );
}

inline fx::Result<StrikeResolution, CombatError>
resolveStrikeDirect( const StrikeInput& strike, const GuardGeometryState& guard, const ArmorTissueStack& armor,
					 const EnvironmentContactContext& env,
					 const StylizationProfile& style = StylizationProfile::realismDefault(),
					 float defenderMassKg = 62.f, float baseOfSupportRadiusM = 0.24f,
					 float lethalTraumaThreshold = 140.f, const DamageModelConfig* cfg = nullptr ) noexcept {
	StrikeResolution out;
	const auto chk =
		resolveStrikeDirectInto( strike, guard, armor, env, out, style, defenderMassKg, baseOfSupportRadiusM,
								 lethalTraumaThreshold, nullptr, nullptr, cfg );
	if ( !chk )
		return fx::Result<StrikeResolution, CombatError>::failure( chk.error() );
	return fx::Result<StrikeResolution, CombatError>::success( out );
}

inline fx::Result<StrikeResolution, CombatError>
resolveStrikeDirectWithConfig( const StrikeInput& strike, const GuardGeometryState& guard,
							   const ArmorTissueStack& armor, const EnvironmentContactContext& env,
							   const DamageModelConfig& cfg,
							   const StylizationProfile* styleOverride = nullptr ) noexcept {
	return resolveStrikeDirect( strike, guard, armor, env, styleOverride ? *styleOverride : cfg.realismDefault,
								cfg.defaultDefenderMassKg, cfg.defaultBaseOfSupportRadiusM,
								cfg.defaultLethalTraumaThreshold, &cfg );
}

// Apply resolved wear & denting back onto mutable armor stack.
inline void applyArmorWear( ArmorTissueStack& armor, const StrikeResolution& res ) noexcept {
	uint32_t mask = armor.presentMask();
	while ( mask ) {
		const uint32_t i = uint32_t( std::countr_zero( mask ) );
		mask &= mask - 1u;
		armor.layers[i].integrity = std::max( 0.f, armor.layers[i].integrity - res.armorWearDelta[i] );
		if ( armor.layers[i].kind == ArmorLayerKind::Plate )
			armor.layers[i].dentDepthMm += res.armorWearDelta[i] * 4.5f;
	}
}

// ============================================================================
// Decima Open Message & Composition-First Components
// ============================================================================
struct CombatResolveServices {
	StylizationProfile style = StylizationProfile::realismDefault();
	EnvironmentContactContext env{};
	float globalDamageScale = 1.0f;
	const DamageModelConfig* config = nullptr;

	static CombatResolveServices fromConfig( const DamageModelConfig& cfg,
											 EnvironmentContactContext envCtx = {} ) noexcept {
		CombatResolveServices svc{};
		svc.style = cfg.realismDefault;
		svc.env = envCtx;
		svc.globalDamageScale = cfg.defaultGlobalDamageScale;
		svc.config = &cfg;
		return svc;
	}
};

struct ResolveStrikeMsg {
	using Reply = StrikeResolution;
	using Error = CombatError;
	using Services = CombatResolveServices;
	StrikeInput strike{};
	Reply initial() const noexcept { return {}; }
};

struct GuardComponent {
	using Traits = ecs::TraitsList<BlockableTrait>;
	using Handles = ecs::Messages<ResolveStrikeMsg>;
	GuardGeometryState state{};

	auto receive( const ResolveStrikeMsg& msg, const StrikeResolution& prior ) const {
		return fx::defer<StrikeResolution, CombatError, CombatResolveServices>(
			[this, strikePtr = &msg.strike, priorPtr = &prior]( const CombatResolveServices& svc ) {
				const StrikeInput& strike = *strikePtr;
				const StrikeResolution& prev = *priorPtr;
				if ( prev.stagesVisited == 0 ) {
					const auto chk = validateStrikeInput( strike, svc.style );
					if ( !chk )
						return fx::Result<StrikeResolution, CombatError>::failure( chk.error() );
				}
				StrikeResolution out = prev;
				const IncidentKinematics kin = computeIncidentKinematics( strike );
				if ( out.stagesVisited == 0 )
					initializeIncidentMechanics( strike, kin, out );
				evaluateGuardStage( strike, kin, state, svc.env, out, nullptr, nullptr, -1.f, svc.config );
				return fx::Result<StrikeResolution, CombatError>::success( out );
			} );
	}
};

struct EnvironmentalHazardComponent {
	using Traits = ecs::TraitsList<EnvironmentalHazardTrait>;
	using Handles = ecs::Messages<ResolveStrikeMsg>;
	EnvironmentMedium localMedium = EnvironmentMedium::Air;
	float localDepthCm = 0.f;
	float extraWetness = 0.f;

	auto receive( const ResolveStrikeMsg& msg, const StrikeResolution& prior ) const {
		return fx::defer<StrikeResolution, CombatError, CombatResolveServices>(
			[this, strikePtr = &msg.strike, priorPtr = &prior]( const CombatResolveServices& svc ) {
				const StrikeInput& strike = *strikePtr;
				const StrikeResolution& prev = *priorPtr;
				if ( prev.stagesVisited == 0 ) {
					const auto chk = validateStrikeInput( strike, svc.style );
					if ( !chk )
						return fx::Result<StrikeResolution, CombatError>::failure( chk.error() );
				}
				StrikeResolution out = prev;
				if ( out.stagesVisited == 0 )
					initializeIncidentMechanics( strike, out );
				EnvironmentContactContext mergedEnv = svc.env;
				if ( localMedium != EnvironmentMedium::Air ) {
					mergedEnv.medium = localMedium;
					mergedEnv.mediumDepthCm = std::max( mergedEnv.mediumDepthCm, localDepthCm );
				}
				mergedEnv.surfaceWetness = clamp01( std::max( mergedEnv.surfaceWetness, extraWetness ) );
				evaluateEnvironmentHazardStage( strike, mergedEnv, out );
				return fx::Result<StrikeResolution, CombatError>::success( out );
			} );
	}
};

struct ArmorStackComponent {
	using Traits = ecs::TraitsList<ArmoredTrait>;
	using Handles = ecs::Messages<ResolveStrikeMsg>;
	ArmorTissueStack stack = ArmorTissueStack::unarmoredFlesh();

	auto receive( const ResolveStrikeMsg& msg, const StrikeResolution& prior ) const {
		return fx::defer<StrikeResolution, CombatError, CombatResolveServices>(
			[this, strikePtr = &msg.strike, priorPtr = &prior]( const CombatResolveServices& svc ) {
				const StrikeInput& strike = *strikePtr;
				const StrikeResolution& prev = *priorPtr;
				if ( prev.stagesVisited == 0 ) {
					const auto chk = validateStrikeInput( strike, svc.style );
					if ( !chk )
						return fx::Result<StrikeResolution, CombatError>::failure( chk.error() );
				}
				StrikeResolution out = prev;
				const IncidentKinematics kin = computeIncidentKinematics( strike );
				if ( out.stagesVisited == 0 )
					initializeIncidentMechanics( strike, kin, out );
				EnvironmentContactContext effEnv = svc.env;
				if ( out.effectiveSurfaceWetness >= 0.f )
					effEnv.surfaceWetness = std::max( effEnv.surfaceWetness, out.effectiveSurfaceWetness );
				evaluateArmorStackStage( strike, kin, stack, effEnv, out, nullptr, svc.config );
				return fx::Result<StrikeResolution, CombatError>::success( out );
			} );
	}
};

struct CombatantComponent {
	using Traits = ecs::TraitsList<CombatantTrait>;
	using Handles = ecs::Messages<ResolveStrikeMsg>;
	float massKg = 62.f;
	float baseOfSupportRadiusM = 0.24f;
	float lethalTraumaThreshold = 140.f;
	uint16_t factionGroupId = 1;

	auto receive( const ResolveStrikeMsg& msg, const StrikeResolution& prior ) const {
		return fx::defer<StrikeResolution, CombatError, CombatResolveServices>(
			[this, strikePtr = &msg.strike, priorPtr = &prior]( const CombatResolveServices& svc ) {
				const StrikeInput& strike = *strikePtr;
				const StrikeResolution& prev = *priorPtr;
				if ( prev.stagesVisited == 0 ) {
					const auto chk = validateStrikeInput( strike, svc.style );
					if ( !chk )
						return fx::Result<StrikeResolution, CombatError>::failure( chk.error() );
				}
				StrikeResolution out = prev;
				const IncidentKinematics kin = computeIncidentKinematics( strike );
				if ( out.stagesVisited == 0 ) {
					initializeIncidentMechanics( strike, kin, out );
					// Even without a GuardComponent, swings can clip an adjacent wall!
					GuardGeometryState inactiveGuard{};
					evaluateGuardStage( strike, kin, inactiveGuard, svc.env, out, nullptr, nullptr, -1.f,
										svc.config );
				}
				if ( ( out.stagesVisited & 2u ) == 0u )
					evaluateEnvironmentHazardStage( strike, svc.env, out );
				EnvironmentContactContext effEnv = svc.env;
				if ( out.effectiveSurfaceWetness >= 0.f )
					effEnv.surfaceWetness = std::max( effEnv.surfaceWetness, out.effectiveSurfaceWetness );
				if ( ( out.stagesVisited & 4u ) == 0u ) {
					static constexpr ArmorTissueStack kUnarmored = ArmorTissueStack::unarmoredFlesh();
					evaluateArmorStackStage( strike, kin, kUnarmored, effEnv, out, nullptr, svc.config );
				}
				const float effMassKg =
					( svc.config && massKg == 62.f ) ? svc.config->defaultDefenderMassKg : massKg;
				const float effBosM = ( svc.config && baseOfSupportRadiusM == 0.24f )
										  ? svc.config->defaultBaseOfSupportRadiusM
										  : baseOfSupportRadiusM;
				const float effLethal = ( svc.config && lethalTraumaThreshold == 140.f )
											? svc.config->defaultLethalTraumaThreshold
											: lethalTraumaThreshold;
				evaluateCombatantStage( strike, kin, effMassKg, effBosM, effLethal, effEnv, svc.style, out,
										-1.f, svc.config );
				const float dmgScale = ( svc.globalDamageScale != 1.0f )
										   ? svc.globalDamageScale
										   : ( svc.config ? svc.config->defaultGlobalDamageScale : 1.0f );
				if ( dmgScale != 1.0f && isFiniteFloat( dmgScale ) && dmgScale >= 0.f ) {
					out.physicalDamage *= dmgScale;
					out.fatalTrauma = ( out.physicalDamage >= effLethal ) ||
									  ( out.shouldDetachLimb && ( strike.hitZone == HitZone::Head ||
																  strike.hitZone == HitZone::Neck ) );
				}
				return fx::Result<StrikeResolution, CombatError>::success( out );
			} );
	}
};

inline void registerCombatComponents( ecs::Registry& reg ) {
	reg.registerComponent<GuardComponent>( 10 );
	reg.registerComponent<EnvironmentalHazardComponent>( 15 );
	reg.registerComponent<ArmorStackComponent>( 20 );
	reg.registerComponent<CombatantComponent>( 30 );
}

// ============================================================================
// Pure Composed fx::Effect Combat Pipelines (Decima Entity + EventBus)
// ============================================================================
inline void preRegisterCombatEvents( events::EventBus& bus ) {
	bus.registerEvent<events::CombatImpactEvent>();
	bus.registerEvent<events::HtnAlertEvent>();
	bus.registerEvent<events::MemberDetachedEvent>();
	bus.registerEvent<SurfaceDisturbanceEvent>();
}

// Pure Effect emitting all typed cross-system events for an already-computed StrikeResolution.
[[nodiscard]] inline auto emitStrikeEventsEffect( ecs::Entity target, const StrikeInput& strike,
												  const StrikeResolution& res ) {
	events::CombatImpactEvent impactEv{};
	impactEv.attacker = strike.attacker;
	impactEv.worldPosCm[0] = strike.worldPosCm.x;
	impactEv.worldPosCm[1] = strike.worldPosCm.y;
	impactEv.worldPosCm[2] = strike.worldPosCm.z;
	impactEv.normal[0] = strike.impactNormal.x;
	impactEv.normal[1] = strike.impactNormal.y;
	impactEv.normal[2] = strike.impactNormal.z;
	impactEv.impulseNs = simd_length( res.defenderImpulseNs ) + simd_length( res.attackerRecoilImpulseNs );
	impactEv.energyJ = res.energy.inputJ;
	impactEv.materialId = strike.weapon.materialId;
	impactEv.parried =
		( res.defense == DefenseOutcome::PerfectDeflect || res.defense == DefenseOutcome::TimedParry )
			? uint8_t( 1 )
			: uint8_t( 0 );
	impactEv.hitZone = static_cast<uint8_t>( strike.hitZone );
	impactEv.modality = static_cast<uint8_t>( strike.modality );

	const bool significantAlert =
		( res.energy.inputJ >= 12.f ) || ( res.defense == DefenseOutcome::PerfectDeflect ) ||
		( res.defense == DefenseOutcome::GuardBreak ) || ( strike.modality == HitModality::Shockwave );
	events::HtnAlertEvent alertEv{};
	alertEv.sourceEntity = strike.attacker;
	alertEv.alertPosCm[0] = strike.worldPosCm.x;
	alertEv.alertPosCm[1] = strike.worldPosCm.y;
	alertEv.alertPosCm[2] = strike.worldPosCm.z;
	alertEv.threatLevel = clamp01( res.energy.inputJ / 120.f + ( res.fatalTrauma ? 0.5f : 0.f ) );
	alertEv.alertKind = static_cast<uint16_t>( res.defense );
	alertEv.groupId = 1;

	events::MemberDetachedEvent detachEv{};
	detachEv.parentEntity = target;
	detachEv.boneIndex = static_cast<uint32_t>( strike.hitZone );
	detachEv.detachedBodyId = ( target.index << 8u ) | static_cast<uint32_t>( strike.hitZone );
	detachEv.worldPosCm[0] = strike.worldPosCm.x;
	detachEv.worldPosCm[1] = strike.worldPosCm.y;
	detachEv.worldPosCm[2] = strike.worldPosCm.z;
	const V3 ejectVel = res.defenderImpulseNs * ( 1.f / std::max( 2.5f, res.defenderMassKg * 0.10f ) );
	detachEv.linearVelMps[0] = ejectVel.x;
	detachEv.linearVelMps[1] = ejectVel.y;
	detachEv.linearVelMps[2] = ejectVel.z + 0.6f;
	detachEv.angularVelRadS[0] = 2.5f;
	detachEv.angularVelRadS[1] = 4.0f;
	detachEv.angularVelRadS[2] = 1.8f;
	detachEv.massKg = res.defenderMassKg * 0.065f;

	SurfaceDisturbanceEvent surfEv{};
	surfEv.sourceEntity = strike.attacker;
	surfEv.worldPosCm[0] = strike.worldPosCm.x;
	surfEv.worldPosCm[1] = strike.worldPosCm.y;
	surfEv.worldPosCm[2] = strike.worldPosCm.z;
	surfEv.normal[0] = strike.impactNormal.x;
	surfEv.normal[1] = strike.impactNormal.y;
	surfEv.normal[2] = strike.impactNormal.z;
	surfEv.impulseNs = impactEv.impulseNs;
	surfEv.energyJ = res.disturbanceEnergyJ;
	surfEv.radiusCm = res.disturbanceRadiusCm;
	surfEv.medium = static_cast<uint8_t>( res.disturbanceMedium );
	surfEv.modality = static_cast<uint8_t>( strike.modality );

	return fx::all( events::emit( impactEv, target ), events::emitIf( significantAlert, alertEv, target ),
					events::emitIf( res.shouldDetachLimb, detachEv, target ),
					events::emitIf( res.hasSurfaceDisturbance, surfEv, target ) )
		.as( res )
		.mapError( []( const events::EventError& ) { return CombatError::EventFault; } );
}

// Pure Composed Decima Entity + EventBus Effect:
//   Entity::dispatch(ResolveStrikeMsg)
//     -> Lift into EntityEventEnv<CombatResolveServices>
//     -> Emit CombatImpactEvent + HtnAlertEvent + MemberDetachedEvent + SurfaceDisturbanceEvent!
using CombatEntityEnv = events::EntityEventEnv<CombatResolveServices>;

[[nodiscard]] inline auto resolveStrikeEffect( ecs::Entity target, StrikeInput strike ) {
	auto dispatchEff = target.dispatch( ResolveStrikeMsg{ strike } )
						   .mapError( []( const std::variant<ecs::Delivery, CombatError>& err ) -> CombatError {
							   if ( err.index() == 1 )
								   return std::get<1>( err );
							   return std::get<0>( err ) == ecs::Delivery::Stale ? CombatError::TargetStale
																				 : CombatError::TargetUnhandled;
						   } )
						   .lift<CombatEntityEnv>();

	return std::move( dispatchEff ).flatMap( [target, strike]( const StrikeResolution& res ) {
		return emitStrikeEventsEffect( target, strike, res ).lift<CombatEntityEnv>();
	} );
}

// ============================================================================
// Wave 2: 4-Wide ARM64 NEON AoSoA-4 Batch Combat Resolver (< 6 ns/strike on M5 Max)
// ============================================================================
struct alignas( 64 ) StrikeHotQuad4 {
	float normalX[4]{};
	float normalY[4]{};
	float normalZ[4]{};
	float velX[4]{};
	float velY[4]{};
	float velZ[4]{};
	float edgeX[4]{};
	float edgeY[4]{};
	float edgeZ[4]{};
	float tangentialDrawMps[4]{};
	float contactDurationSec[4]{};
	float contactAreaCm2[4]{};
	float impactHeightCm[4]{};
	float explicitEnergyJ[4]{};
	float weaponEffMass[4]{};
	float weaponHardnessMPa[4]{};
	float weaponRestitution[4]{};
	float weaponSharpness[4]{};
	float weaponSwingClearanceCm[4]{};
	float weaponTipDiamM[4]{};
	float weaponInvTipAreaM2[4]{};
};

struct alignas( 64 ) StrikeFieldQuad4 {
	float blastOverpressurePa[4]{};
	float blastPositivePhaseSec[4]{};
	float blastDecayB[4]{};
	float thermalFluxWm2[4]{};
	float acousticPressurePa[4]{};
};

struct StrikeColdQuad4 {
	float worldPosX[4]{};
	float worldPosY[4]{};
	float worldPosZ[4]{};
	float weaponMassKg[4]{};
	float weaponArmCouplingKg[4]{};
	float weaponBladeLenM[4]{};
	float weaponComM[4]{};
	float weaponInertia[4]{};
	float weaponTipAreaMm2[4]{};
};

struct StrikeBatchSoA {
	uint32_t count = 0;

	std::vector<uint8_t> modality;
	std::vector<uint8_t> hitZone;
	std::vector<uint8_t> preValid;

	std::vector<StrikeHotQuad4> hotQuads;
	std::vector<StrikeFieldQuad4> fieldQuads;
	std::vector<StrikeColdQuad4> coldQuads;

	void reserve( uint32_t n ) {
		const size_t cap = size_t( n );
		const size_t qCap = ( cap + 3u ) >> 2;
		modality.reserve( cap );
		hitZone.reserve( cap );
		preValid.reserve( cap );
		hotQuads.reserve( qCap );
		fieldQuads.reserve( qCap );
		coldQuads.reserve( qCap );
	}

	void clear() noexcept {
		count = 0;
		modality.clear();
		hitZone.clear();
		preValid.clear();
		hotQuads.clear();
		fieldQuads.clear();
		coldQuads.clear();
	}

	void push( const StrikeInput& s ) {
		const PreparedWeapon pw = PreparedWeapon::from( s.weapon );
		const uint32_t qIdx = count >> 2;
		const uint32_t lane = count & 3u;
		if ( lane == 0u ) {
			hotQuads.emplace_back();
			fieldQuads.emplace_back();
			coldQuads.emplace_back();
		}
		auto& hq = hotQuads[qIdx];
		auto& fq = fieldQuads[qIdx];
		auto& cq = coldQuads[qIdx];

		modality.push_back( static_cast<uint8_t>( s.modality ) );
		hitZone.push_back( static_cast<uint8_t>( s.hitZone ) );
		const bool ok = static_cast<bool>( validateStrikeInput( s, StylizationProfile::realismDefault() ) );
		preValid.push_back( ok ? uint8_t( 1 ) : uint8_t( 0 ) );

		hq.normalX[lane] = s.impactNormal.x;
		hq.normalY[lane] = s.impactNormal.y;
		hq.normalZ[lane] = s.impactNormal.z;
		hq.velX[lane] = s.incomingVelMps.x;
		hq.velY[lane] = s.incomingVelMps.y;
		hq.velZ[lane] = s.incomingVelMps.z;
		hq.edgeX[lane] = s.bladeEdgeDir.x;
		hq.edgeY[lane] = s.bladeEdgeDir.y;
		hq.edgeZ[lane] = s.bladeEdgeDir.z;
		hq.tangentialDrawMps[lane] = s.tangentialDrawMps;
		hq.contactDurationSec[lane] = s.contactDurationSec;
		hq.contactAreaCm2[lane] = s.contactAreaCm2;
		hq.impactHeightCm[lane] = s.impactHeightCm;
		hq.explicitEnergyJ[lane] = s.explicitEnergyJ;
		hq.weaponEffMass[lane] = pw.effMass;
		hq.weaponHardnessMPa[lane] = s.weapon.hardnessMPa;
		hq.weaponRestitution[lane] = s.weapon.restitution;
		hq.weaponSharpness[lane] = s.weapon.sharpness;
		hq.weaponSwingClearanceCm[lane] = pw.swingClearanceCm;
		hq.weaponTipDiamM[lane] = pw.tipDiamM;
		hq.weaponInvTipAreaM2[lane] = pw.invTipAreaM2;

		fq.blastOverpressurePa[lane] = s.blastOverpressurePa;
		fq.blastPositivePhaseSec[lane] = s.blastPositivePhaseSec;
		fq.blastDecayB[lane] = s.blastDecayB;
		fq.thermalFluxWm2[lane] = s.thermalFluxWm2;
		fq.acousticPressurePa[lane] = s.acousticPressurePa;

		cq.worldPosX[lane] = s.worldPosCm.x;
		cq.worldPosY[lane] = s.worldPosCm.y;
		cq.worldPosZ[lane] = s.worldPosCm.z;
		cq.weaponMassKg[lane] = s.weapon.massKg;
		cq.weaponArmCouplingKg[lane] = s.weapon.effectiveArmCouplingKg;
		cq.weaponBladeLenM[lane] = s.weapon.bladeLengthM;
		cq.weaponComM[lane] = s.weapon.comFromGripM;
		cq.weaponInertia[lane] = s.weapon.inertiaAboutGripKgM2;
		cq.weaponTipAreaMm2[lane] = s.weapon.tipAreaMm2;

		++count;
	}

	StrikeInput extract( uint32_t i ) const noexcept {
		const uint32_t qIdx = i >> 2;
		const uint32_t lane = i & 3u;
		const auto& hq = hotQuads[qIdx];
		const auto& fq = fieldQuads[qIdx];
		const auto& cq = coldQuads[qIdx];
		StrikeInput s{};
		s.modality = static_cast<HitModality>( modality[i] );
		s.hitZone = static_cast<HitZone>( hitZone[i] );
		s.worldPosCm = V3{ cq.worldPosX[lane], cq.worldPosY[lane], cq.worldPosZ[lane] };
		s.impactNormal = V3{ hq.normalX[lane], hq.normalY[lane], hq.normalZ[lane] };
		s.incomingVelMps = V3{ hq.velX[lane], hq.velY[lane], hq.velZ[lane] };
		s.bladeEdgeDir = V3{ hq.edgeX[lane], hq.edgeY[lane], hq.edgeZ[lane] };
		s.tangentialDrawMps = hq.tangentialDrawMps[lane];
		s.contactDurationSec = hq.contactDurationSec[lane];
		s.contactAreaCm2 = hq.contactAreaCm2[lane];
		s.impactHeightCm = hq.impactHeightCm[lane];
		s.explicitEnergyJ = hq.explicitEnergyJ[lane];
		s.weapon.massKg = cq.weaponMassKg[lane];
		s.weapon.effectiveArmCouplingKg = cq.weaponArmCouplingKg[lane];
		s.weapon.bladeLengthM = cq.weaponBladeLenM[lane];
		s.weapon.comFromGripM = cq.weaponComM[lane];
		s.weapon.inertiaAboutGripKgM2 = cq.weaponInertia[lane];
		s.weapon.tipAreaMm2 = cq.weaponTipAreaMm2[lane];
		s.weapon.hardnessMPa = hq.weaponHardnessMPa[lane];
		s.weapon.restitution = hq.weaponRestitution[lane];
		s.weapon.sharpness = hq.weaponSharpness[lane];
		s.blastOverpressurePa = fq.blastOverpressurePa[lane];
		s.blastPositivePhaseSec = fq.blastPositivePhaseSec[lane];
		s.blastDecayB = fq.blastDecayB[lane];
		s.thermalFluxWm2 = fq.thermalFluxWm2[lane];
		s.acousticPressurePa = fq.acousticPressurePa[lane];
		return s;
	}
};

struct alignas( 64 ) GuardHotQuad4 {
	float guardNormalX[4]{};
	float guardNormalY[4]{};
	float guardNormalZ[4]{};
	float bladeContactFraction[4]{};
	float timingDeltaSec[4]{};
	float postureReserve[4]{};
	float armCapacity[4]{};
	float guardBladeLenM[4]{};
	float guardCopFrac[4]{};
	float guardInvCopM[4]{};
	float guardRestitution[4]{};
};

struct GuardColdQuad4 {
	float guardWeaponMassKg[4]{};
	float guardWeaponComM[4]{};
	float guardWeaponInertia[4]{};
};

struct GuardBatchSoA {
	uint32_t count = 0;

	std::vector<uint8_t> active;
	std::vector<GuardHotQuad4> hotQuads;
	std::vector<GuardColdQuad4> coldQuads;

	void reserve( uint32_t n ) {
		const size_t cap = size_t( n );
		const size_t qCap = ( cap + 3u ) >> 2;
		active.reserve( cap );
		hotQuads.reserve( qCap );
		coldQuads.reserve( qCap );
	}

	void clear() noexcept {
		count = 0;
		active.clear();
		hotQuads.clear();
		coldQuads.clear();
	}

	void push( const GuardGeometryState& g ) {
		const PreparedWeapon pw = PreparedWeapon::from( g.weapon );
		const uint32_t qIdx = count >> 2;
		const uint32_t lane = count & 3u;
		if ( lane == 0u ) {
			hotQuads.emplace_back();
			coldQuads.emplace_back();
		}
		auto& hq = hotQuads[qIdx];
		auto& cq = coldQuads[qIdx];

		active.push_back( g.active ? uint8_t( 1 ) : uint8_t( 0 ) );
		hq.guardNormalX[lane] = g.guardNormal.x;
		hq.guardNormalY[lane] = g.guardNormal.y;
		hq.guardNormalZ[lane] = g.guardNormal.z;
		hq.bladeContactFraction[lane] = g.bladeContactFraction;
		hq.timingDeltaSec[lane] = g.timingDeltaSec;
		hq.postureReserve[lane] = g.postureReserve;
		hq.armCapacity[lane] = g.armCapacity;
		hq.guardBladeLenM[lane] = pw.bladeLengthM;
		hq.guardCopFrac[lane] = pw.copFrac;
		hq.guardInvCopM[lane] = pw.invCopM;
		hq.guardRestitution[lane] = pw.restitution;
		cq.guardWeaponMassKg[lane] = g.weapon.massKg;
		cq.guardWeaponComM[lane] = g.weapon.comFromGripM;
		cq.guardWeaponInertia[lane] = g.weapon.inertiaAboutGripKgM2;
		++count;
	}

	GuardGeometryState extract( uint32_t i ) const noexcept {
		const uint32_t qIdx = i >> 2;
		const uint32_t lane = i & 3u;
		const auto& hq = hotQuads[qIdx];
		const auto& cq = coldQuads[qIdx];
		GuardGeometryState g{};
		g.active = active[i] != 0u;
		g.guardNormal = V3{ hq.guardNormalX[lane], hq.guardNormalY[lane], hq.guardNormalZ[lane] };
		g.bladeContactFraction = hq.bladeContactFraction[lane];
		g.timingDeltaSec = hq.timingDeltaSec[lane];
		g.postureReserve = hq.postureReserve[lane];
		g.armCapacity = hq.armCapacity[lane];
		g.weapon.bladeLengthM = hq.guardBladeLenM[lane];
		g.weapon.restitution = hq.guardRestitution[lane];
		g.weapon.massKg = cq.guardWeaponMassKg[lane];
		g.weapon.comFromGripM = cq.guardWeaponComM[lane];
		g.weapon.inertiaAboutGripKgM2 = cq.guardWeaponInertia[lane];
		return g;
	}
};

struct StrikeResultBatchSoA {
	enum ByteCh : size_t {
		BValid = 0,
		BErrorCode = 1,
		BDefense = 2,
		BContactBladeZone = 3,
		BModality = 4,
		BHitZone = 5,
		BDefenderGuardBrokenAfterTurn = 6,
		BLostFooting = 7,
		BCorneredCrushTriggered = 8,
		BWallReboundTriggered = 9,
		BShouldDetachLimb = 10,
		BFatalTrauma = 11,
		BHasSurfaceDisturbance = 12,
		BDisturbanceMedium = 13,
		kByteChannelCount = 14,
	};

	enum FloatCh : size_t {
		FBladeContactFraction = 0,
		FIncidentAngleRad = 1,
		FEdgeAlignmentCos = 2,
		FSlicePushRatio = 3,
		FTipPressureMPa = 4,
		FHandPercussionFactor = 5,
		FEnergyInputJ = 6,
		FEnergyElasticReflectedJ = 7,
		FEnergyGuardDeflectWorkJ = 8,
		FEnergyPlasticArmorJ = 9,
		FEnergyCutWorkJ = 10,
		FEnergyPaddingDampedJ = 11,
		FEnergyTissueTraumaJ = 12,
		FEnergyWeaponVibrationJ = 13,
		FEnergyRecoilKineticJ = 14,
		FEnergyEnvironmentalCrushJ = 15,
		FEnergyResidualUnassignedJ = 16,
		FPhysicalDamage = 17,
		FArmorWear0 = 18,
		FArmorWear1 = 19,
		FArmorWear2 = 20,
		FArmorWear3 = 21,
		FArmorWear4 = 22,
		FLimbDisabilityDelta = 23,
		FBleedRatePerSec = 24,
		FThermalLoadC = 25,
		FAcousticStunSec = 26,
		FWeaponEdgeWearDelta = 27,
		FWeaponHarmonicAmp = 28,
		FDefenderPostureDamage = 29,
		FAttackerPostureDamage = 30,
		FDefenderImpulseX = 31,
		FDefenderImpulseY = 32,
		FDefenderImpulseZ = 33,
		FAttackerRecoilX = 34,
		FAttackerRecoilY = 35,
		FAttackerRecoilZ = 36,
		FSlipDistanceCm = 37,
		FDisturbanceEnergyJ = 38,
		FDisturbanceRadiusCm = 39,
		FHitstopSeconds = 40,
		FStylizedKnockbackX = 41,
		FStylizedKnockbackY = 42,
		FStylizedKnockbackZ = 43,
		FStylizedAttackerRecoilX = 44,
		FStylizedAttackerRecoilY = 45,
		FStylizedAttackerRecoilZ = 46,
		FParrySparkIntensity = 47,
		FParryShockwaveRadiusCm = 48,
		FStaggerArcMultiplier = 49,
		FCameraShakeIntensity = 50,
		kFloatChannelCount = 51,
	};

	uint32_t count = 0;
	uint32_t invalidCount = 0;
	uint32_t capacity_ = 0;
	uint32_t spanSize_ = 0;
	size_t floatStride = 0;
	size_t byteStride = 0;

	// Single contiguous arenas (2 allocations total instead of 65!) with non-aliasing strides.
	std::vector<float> floatArena;
	std::vector<uint8_t> byteArena;

	std::span<uint8_t> valid;
	std::span<uint8_t> errorCode;
	std::span<uint8_t> defense;
	std::span<uint8_t> contactBladeZone;
	std::span<uint8_t> modality;
	std::span<uint8_t> hitZone;
	std::span<uint8_t> defenderGuardBrokenAfterTurn;
	std::span<uint8_t> lostFooting;
	std::span<uint8_t> corneredCrushTriggered;
	std::span<uint8_t> wallReboundTriggered;
	std::span<uint8_t> shouldDetachLimb;
	std::span<uint8_t> fatalTrauma;
	std::span<uint8_t> hasSurfaceDisturbance;
	std::span<uint8_t> disturbanceMedium;

	std::span<float> bladeContactFraction;
	std::span<float> incidentAngleRad;
	std::span<float> edgeAlignmentCos;
	std::span<float> slicePushRatio;
	std::span<float> tipPressureMPa;
	std::span<float> handPercussionFactor;

	std::span<float> energyInputJ;
	std::span<float> energyElasticReflectedJ;
	std::span<float> energyGuardDeflectWorkJ;
	std::span<float> energyPlasticArmorJ;
	std::span<float> energyCutWorkJ;
	std::span<float> energyPaddingDampedJ;
	std::span<float> energyTissueTraumaJ;
	std::span<float> energyWeaponVibrationJ;
	std::span<float> energyRecoilKineticJ;
	std::span<float> energyEnvironmentalCrushJ;
	std::span<float> energyResidualUnassignedJ;

	std::span<float> physicalDamage;
	std::array<std::span<float>, ArmorTissueStack::kLayerCount> armorWearDelta;
	std::span<float> limbDisabilityDelta;
	std::span<float> bleedRatePerSec;
	std::span<float> thermalLoadC;
	std::span<float> acousticStunSec;
	std::span<float> weaponEdgeWearDelta;
	std::span<float> weaponHarmonicAmp;

	std::span<float> defenderPostureDamage;
	std::span<float> attackerPostureDamage;

	std::span<float> defenderImpulseX, defenderImpulseY, defenderImpulseZ;
	std::span<float> attackerRecoilX, attackerRecoilY, attackerRecoilZ;
	std::span<float> slipDistanceCm;
	std::span<float> disturbanceEnergyJ;
	std::span<float> disturbanceRadiusCm;

	std::span<float> hitstopSeconds;
	std::span<float> stylizedKnockbackX, stylizedKnockbackY, stylizedKnockbackZ;
	std::span<float> stylizedAttackerRecoilX, stylizedAttackerRecoilY, stylizedAttackerRecoilZ;
	std::span<float> parrySparkIntensity;
	std::span<float> parryShockwaveRadiusCm;
	std::span<float> staggerArcMultiplier;
	std::span<float> cameraShakeIntensity;

	StrikeResultBatchSoA() = default;
	StrikeResultBatchSoA( const StrikeResultBatchSoA& o )
		: count( o.count ), invalidCount( o.invalidCount ), capacity_( o.capacity_ ), spanSize_( 0 ),
		  floatStride( o.floatStride ), byteStride( o.byteStride ), floatArena( o.floatArena ),
		  byteArena( o.byteArena ) {
		rebindSpans( o.spanSize_ );
	}
	StrikeResultBatchSoA& operator=( const StrikeResultBatchSoA& o ) {
		if ( this == &o )
			return *this;
		count = o.count;
		invalidCount = o.invalidCount;
		capacity_ = o.capacity_;
		floatStride = o.floatStride;
		byteStride = o.byteStride;
		floatArena = o.floatArena;
		byteArena = o.byteArena;
		spanSize_ = 0;
		rebindSpans( o.spanSize_ );
		return *this;
	}
	StrikeResultBatchSoA( StrikeResultBatchSoA&& o ) noexcept
		: count( o.count ), invalidCount( o.invalidCount ), capacity_( o.capacity_ ), spanSize_( 0 ),
		  floatStride( o.floatStride ), byteStride( o.byteStride ), floatArena( std::move( o.floatArena ) ),
		  byteArena( std::move( o.byteArena ) ) {
		const uint32_t sz = o.spanSize_;
		o.count = 0;
		o.invalidCount = 0;
		o.capacity_ = 0;
		o.spanSize_ = 0;
		o.floatStride = 0;
		o.byteStride = 0;
		o.rebindSpans( 0u );
		rebindSpans( sz );
	}
	StrikeResultBatchSoA& operator=( StrikeResultBatchSoA&& o ) noexcept {
		if ( this == &o )
			return *this;
		count = o.count;
		invalidCount = o.invalidCount;
		capacity_ = o.capacity_;
		floatStride = o.floatStride;
		byteStride = o.byteStride;
		floatArena = std::move( o.floatArena );
		byteArena = std::move( o.byteArena );
		const uint32_t sz = o.spanSize_;
		o.count = 0;
		o.invalidCount = 0;
		o.capacity_ = 0;
		o.spanSize_ = 0;
		o.floatStride = 0;
		o.byteStride = 0;
		o.rebindSpans( 0u );
		spanSize_ = 0;
		rebindSpans( sz );
		return *this;
	}

	void rebindSpans( uint32_t n ) noexcept {
		const bool hasStorage = ( capacity_ != 0u && !floatArena.empty() && !byteArena.empty() );
		spanSize_ = hasStorage ? n : 0u;
		const size_t sz = size_t( spanSize_ );
		auto bSpan = [&]( ByteCh c ) noexcept {
			return hasStorage ? std::span<uint8_t>( byteArena.data() + size_t( c ) * byteStride, sz )
							  : std::span<uint8_t>{};
		};
		auto fSpan = [&]( FloatCh c ) noexcept {
			return hasStorage ? std::span<float>( floatArena.data() + size_t( c ) * floatStride, sz )
							  : std::span<float>{};
		};

		valid = bSpan( BValid );
		errorCode = bSpan( BErrorCode );
		defense = bSpan( BDefense );
		contactBladeZone = bSpan( BContactBladeZone );
		modality = bSpan( BModality );
		hitZone = bSpan( BHitZone );
		defenderGuardBrokenAfterTurn = bSpan( BDefenderGuardBrokenAfterTurn );
		lostFooting = bSpan( BLostFooting );
		corneredCrushTriggered = bSpan( BCorneredCrushTriggered );
		wallReboundTriggered = bSpan( BWallReboundTriggered );
		shouldDetachLimb = bSpan( BShouldDetachLimb );
		fatalTrauma = bSpan( BFatalTrauma );
		hasSurfaceDisturbance = bSpan( BHasSurfaceDisturbance );
		disturbanceMedium = bSpan( BDisturbanceMedium );

		bladeContactFraction = fSpan( FBladeContactFraction );
		incidentAngleRad = fSpan( FIncidentAngleRad );
		edgeAlignmentCos = fSpan( FEdgeAlignmentCos );
		slicePushRatio = fSpan( FSlicePushRatio );
		tipPressureMPa = fSpan( FTipPressureMPa );
		handPercussionFactor = fSpan( FHandPercussionFactor );

		energyInputJ = fSpan( FEnergyInputJ );
		energyElasticReflectedJ = fSpan( FEnergyElasticReflectedJ );
		energyGuardDeflectWorkJ = fSpan( FEnergyGuardDeflectWorkJ );
		energyPlasticArmorJ = fSpan( FEnergyPlasticArmorJ );
		energyCutWorkJ = fSpan( FEnergyCutWorkJ );
		energyPaddingDampedJ = fSpan( FEnergyPaddingDampedJ );
		energyTissueTraumaJ = fSpan( FEnergyTissueTraumaJ );
		energyWeaponVibrationJ = fSpan( FEnergyWeaponVibrationJ );
		energyRecoilKineticJ = fSpan( FEnergyRecoilKineticJ );
		energyEnvironmentalCrushJ = fSpan( FEnergyEnvironmentalCrushJ );
		energyResidualUnassignedJ = fSpan( FEnergyResidualUnassignedJ );

		physicalDamage = fSpan( FPhysicalDamage );
		armorWearDelta[0] = fSpan( FArmorWear0 );
		armorWearDelta[1] = fSpan( FArmorWear1 );
		armorWearDelta[2] = fSpan( FArmorWear2 );
		armorWearDelta[3] = fSpan( FArmorWear3 );
		armorWearDelta[4] = fSpan( FArmorWear4 );
		limbDisabilityDelta = fSpan( FLimbDisabilityDelta );
		bleedRatePerSec = fSpan( FBleedRatePerSec );
		thermalLoadC = fSpan( FThermalLoadC );
		acousticStunSec = fSpan( FAcousticStunSec );
		weaponEdgeWearDelta = fSpan( FWeaponEdgeWearDelta );
		weaponHarmonicAmp = fSpan( FWeaponHarmonicAmp );

		defenderPostureDamage = fSpan( FDefenderPostureDamage );
		attackerPostureDamage = fSpan( FAttackerPostureDamage );

		defenderImpulseX = fSpan( FDefenderImpulseX );
		defenderImpulseY = fSpan( FDefenderImpulseY );
		defenderImpulseZ = fSpan( FDefenderImpulseZ );
		attackerRecoilX = fSpan( FAttackerRecoilX );
		attackerRecoilY = fSpan( FAttackerRecoilY );
		attackerRecoilZ = fSpan( FAttackerRecoilZ );
		slipDistanceCm = fSpan( FSlipDistanceCm );
		disturbanceEnergyJ = fSpan( FDisturbanceEnergyJ );
		disturbanceRadiusCm = fSpan( FDisturbanceRadiusCm );

		hitstopSeconds = fSpan( FHitstopSeconds );
		stylizedKnockbackX = fSpan( FStylizedKnockbackX );
		stylizedKnockbackY = fSpan( FStylizedKnockbackY );
		stylizedKnockbackZ = fSpan( FStylizedKnockbackZ );
		stylizedAttackerRecoilX = fSpan( FStylizedAttackerRecoilX );
		stylizedAttackerRecoilY = fSpan( FStylizedAttackerRecoilY );
		stylizedAttackerRecoilZ = fSpan( FStylizedAttackerRecoilZ );
		parrySparkIntensity = fSpan( FParrySparkIntensity );
		parryShockwaveRadiusCm = fSpan( FParryShockwaveRadiusCm );
		staggerArcMultiplier = fSpan( FStaggerArcMultiplier );
		cameraShakeIntensity = fSpan( FCameraShakeIntensity );
	}

	void resize( uint32_t n ) {
		count = n;
		invalidCount = 0;
		if ( n <= capacity_ ) {
			if ( n != spanSize_ )
				rebindSpans( n );
			return;
		}
		const size_t cap = std::max<size_t>( 4u, ( size_t( n ) + 3u ) & ~size_t( 3u ) );
		size_t fStride = cap;
		if ( ( fStride & 31u ) == 0u )
			fStride += 4u; // Break 128 B / 4 KiB set-aliasing while staying 16 B aligned
		size_t bStride = cap;
		if ( ( bStride & 127u ) == 0u )
			bStride += 16u;
		floatArena.assign( kFloatChannelCount * fStride, 0.f );
		byteArena.assign( kByteChannelCount * bStride, uint8_t( 0 ) );
		capacity_ = uint32_t( cap );
		floatStride = fStride;
		byteStride = bStride;
		rebindSpans( n );
	}

	void writeScalarAt( uint32_t i, const StrikeResolution& r ) noexcept {
		uint8_t* const b = byteArena.data() + i;
		float* const f = floatArena.data() + i;
		const size_t sb = byteStride;
		const size_t sf = floatStride;

		b[BValid * sb] = 1u;
		b[BErrorCode * sb] = 0u;
		b[BDefense * sb] = static_cast<uint8_t>( r.defense );
		b[BContactBladeZone * sb] = static_cast<uint8_t>( r.contactBladeZone );
		b[BModality * sb] = static_cast<uint8_t>( r.modality );
		b[BHitZone * sb] = static_cast<uint8_t>( r.hitZone );
		b[BDefenderGuardBrokenAfterTurn * sb] = r.defenderGuardBrokenAfterTurn ? 1u : 0u;
		b[BLostFooting * sb] = r.lostFooting ? 1u : 0u;
		b[BCorneredCrushTriggered * sb] = r.corneredCrushTriggered ? 1u : 0u;
		b[BWallReboundTriggered * sb] = r.wallReboundTriggered ? 1u : 0u;
		b[BShouldDetachLimb * sb] = r.shouldDetachLimb ? 1u : 0u;
		b[BFatalTrauma * sb] = r.fatalTrauma ? 1u : 0u;
		b[BHasSurfaceDisturbance * sb] = r.hasSurfaceDisturbance ? 1u : 0u;
		b[BDisturbanceMedium * sb] = static_cast<uint8_t>( r.disturbanceMedium );

		f[FBladeContactFraction * sf] = r.bladeContactFraction;
		f[FIncidentAngleRad * sf] = r.incidentAngleRad;
		f[FEdgeAlignmentCos * sf] = r.edgeAlignmentCos;
		f[FSlicePushRatio * sf] = r.slicePushRatio;
		f[FTipPressureMPa * sf] = r.tipPressureMPa;
		f[FHandPercussionFactor * sf] = r.handPercussionFactor;

		f[FEnergyInputJ * sf] = r.energy.inputJ;
		f[FEnergyElasticReflectedJ * sf] = r.energy.elasticReflectedJ;
		f[FEnergyGuardDeflectWorkJ * sf] = r.energy.guardDeflectWorkJ;
		f[FEnergyPlasticArmorJ * sf] = r.energy.plasticArmorJ;
		f[FEnergyCutWorkJ * sf] = r.energy.cutWorkJ;
		f[FEnergyPaddingDampedJ * sf] = r.energy.paddingDampedJ;
		f[FEnergyTissueTraumaJ * sf] = r.energy.tissueTraumaJ;
		f[FEnergyWeaponVibrationJ * sf] = r.energy.weaponVibrationJ;
		f[FEnergyRecoilKineticJ * sf] = r.energy.recoilKineticJ;
		f[FEnergyEnvironmentalCrushJ * sf] = r.energy.environmentalCrushJ;
		f[FEnergyResidualUnassignedJ * sf] = r.energy.residualUnassignedJ;

		f[FPhysicalDamage * sf] = r.physicalDamage;
		f[FArmorWear0 * sf] = r.armorWearDelta[0];
		f[FArmorWear1 * sf] = r.armorWearDelta[1];
		f[FArmorWear2 * sf] = r.armorWearDelta[2];
		f[FArmorWear3 * sf] = r.armorWearDelta[3];
		f[FArmorWear4 * sf] = r.armorWearDelta[4];
		f[FLimbDisabilityDelta * sf] = r.limbDisabilityDelta;
		f[FBleedRatePerSec * sf] = r.bleedRatePerSec;
		f[FThermalLoadC * sf] = r.thermalLoadC;
		f[FAcousticStunSec * sf] = r.acousticStunSec;
		f[FWeaponEdgeWearDelta * sf] = r.weaponEdgeWearDelta;
		f[FWeaponHarmonicAmp * sf] = r.weaponHarmonicAmp;

		f[FDefenderPostureDamage * sf] = r.defenderPostureDamage;
		f[FAttackerPostureDamage * sf] = r.attackerPostureDamage;

		f[FDefenderImpulseX * sf] = r.defenderImpulseNs.x;
		f[FDefenderImpulseY * sf] = r.defenderImpulseNs.y;
		f[FDefenderImpulseZ * sf] = r.defenderImpulseNs.z;
		f[FAttackerRecoilX * sf] = r.attackerRecoilImpulseNs.x;
		f[FAttackerRecoilY * sf] = r.attackerRecoilImpulseNs.y;
		f[FAttackerRecoilZ * sf] = r.attackerRecoilImpulseNs.z;
		f[FSlipDistanceCm * sf] = r.slipDistanceCm;
		f[FDisturbanceEnergyJ * sf] = r.disturbanceEnergyJ;
		f[FDisturbanceRadiusCm * sf] = r.disturbanceRadiusCm;

		f[FHitstopSeconds * sf] = r.hitstopSeconds;
		f[FStylizedKnockbackX * sf] = r.stylizedKnockbackImpulseNs.x;
		f[FStylizedKnockbackY * sf] = r.stylizedKnockbackImpulseNs.y;
		f[FStylizedKnockbackZ * sf] = r.stylizedKnockbackImpulseNs.z;
		f[FStylizedAttackerRecoilX * sf] = r.stylizedAttackerRecoilNs.x;
		f[FStylizedAttackerRecoilY * sf] = r.stylizedAttackerRecoilNs.y;
		f[FStylizedAttackerRecoilZ * sf] = r.stylizedAttackerRecoilNs.z;
		f[FParrySparkIntensity * sf] = r.parrySparkIntensity;
		f[FParryShockwaveRadiusCm * sf] = r.parryShockwaveRadiusCm;
		f[FStaggerArcMultiplier * sf] = r.staggerArcMultiplier;
		f[FCameraShakeIntensity * sf] = r.cameraShakeIntensity;
	}

	StrikeResolution extract( uint32_t i ) const noexcept {
		const uint8_t* const b = byteArena.data() + i;
		const float* const f = floatArena.data() + i;
		const size_t sb = byteStride;
		const size_t sf = floatStride;

		StrikeResolution r{};
		r.defense = static_cast<DefenseOutcome>( b[BDefense * sb] );
		r.contactBladeZone = static_cast<BladeZone>( b[BContactBladeZone * sb] );
		r.modality = static_cast<HitModality>( b[BModality * sb] );
		r.hitZone = static_cast<HitZone>( b[BHitZone * sb] );
		r.bladeContactFraction = f[FBladeContactFraction * sf];
		r.incidentAngleRad = f[FIncidentAngleRad * sf];
		r.edgeAlignmentCos = f[FEdgeAlignmentCos * sf];
		r.slicePushRatio = f[FSlicePushRatio * sf];
		r.tipPressureMPa = f[FTipPressureMPa * sf];
		r.handPercussionFactor = f[FHandPercussionFactor * sf];
		r.energy.inputJ = f[FEnergyInputJ * sf];
		r.energy.elasticReflectedJ = f[FEnergyElasticReflectedJ * sf];
		r.energy.guardDeflectWorkJ = f[FEnergyGuardDeflectWorkJ * sf];
		r.energy.plasticArmorJ = f[FEnergyPlasticArmorJ * sf];
		r.energy.cutWorkJ = f[FEnergyCutWorkJ * sf];
		r.energy.paddingDampedJ = f[FEnergyPaddingDampedJ * sf];
		r.energy.tissueTraumaJ = f[FEnergyTissueTraumaJ * sf];
		r.energy.weaponVibrationJ = f[FEnergyWeaponVibrationJ * sf];
		r.energy.recoilKineticJ = f[FEnergyRecoilKineticJ * sf];
		r.energy.environmentalCrushJ = f[FEnergyEnvironmentalCrushJ * sf];
		r.energy.residualUnassignedJ = f[FEnergyResidualUnassignedJ * sf];
		r.physicalDamage = f[FPhysicalDamage * sf];
		r.armorWearDelta[0] = f[FArmorWear0 * sf];
		r.armorWearDelta[1] = f[FArmorWear1 * sf];
		r.armorWearDelta[2] = f[FArmorWear2 * sf];
		r.armorWearDelta[3] = f[FArmorWear3 * sf];
		r.armorWearDelta[4] = f[FArmorWear4 * sf];
		r.limbDisabilityDelta = f[FLimbDisabilityDelta * sf];
		r.bleedRatePerSec = f[FBleedRatePerSec * sf];
		r.thermalLoadC = f[FThermalLoadC * sf];
		r.acousticStunSec = f[FAcousticStunSec * sf];
		r.weaponEdgeWearDelta = f[FWeaponEdgeWearDelta * sf];
		r.weaponHarmonicAmp = f[FWeaponHarmonicAmp * sf];
		r.defenderPostureDamage = f[FDefenderPostureDamage * sf];
		r.attackerPostureDamage = f[FAttackerPostureDamage * sf];
		r.defenderGuardBrokenAfterTurn = b[BDefenderGuardBrokenAfterTurn * sb] != 0u;
		r.defenderImpulseNs =
			V3{ f[FDefenderImpulseX * sf], f[FDefenderImpulseY * sf], f[FDefenderImpulseZ * sf] };
		r.attackerRecoilImpulseNs =
			V3{ f[FAttackerRecoilX * sf], f[FAttackerRecoilY * sf], f[FAttackerRecoilZ * sf] };
		r.slipDistanceCm = f[FSlipDistanceCm * sf];
		r.lostFooting = b[BLostFooting * sb] != 0u;
		r.corneredCrushTriggered = b[BCorneredCrushTriggered * sb] != 0u;
		r.wallReboundTriggered = b[BWallReboundTriggered * sb] != 0u;
		r.shouldDetachLimb = b[BShouldDetachLimb * sb] != 0u;
		r.fatalTrauma = b[BFatalTrauma * sb] != 0u;
		r.hasSurfaceDisturbance = b[BHasSurfaceDisturbance * sb] != 0u;
		r.disturbanceMedium = static_cast<EnvironmentMedium>( b[BDisturbanceMedium * sb] );
		r.disturbanceEnergyJ = f[FDisturbanceEnergyJ * sf];
		r.disturbanceRadiusCm = f[FDisturbanceRadiusCm * sf];
		r.hitstopSeconds = f[FHitstopSeconds * sf];
		r.stylizedKnockbackImpulseNs =
			V3{ f[FStylizedKnockbackX * sf], f[FStylizedKnockbackY * sf], f[FStylizedKnockbackZ * sf] };
		r.stylizedAttackerRecoilNs = V3{ f[FStylizedAttackerRecoilX * sf], f[FStylizedAttackerRecoilY * sf],
										 f[FStylizedAttackerRecoilZ * sf] };
		r.parrySparkIntensity = f[FParrySparkIntensity * sf];
		r.parryShockwaveRadiusCm = f[FParryShockwaveRadiusCm * sf];
		r.staggerArcMultiplier = f[FStaggerArcMultiplier * sf];
		r.cameraShakeIntensity = f[FCameraShakeIntensity * sf];
		r.stagesVisited = 0x0Fu;
		return r;
	}
};

namespace detail {

inline void resolveStrikeRangeScalar( const StrikeBatchSoA& strikes, const GuardBatchSoA& guards,
									  const ArmorTissueStack& armor, const EnvironmentContactContext& env,
									  const StylizationProfile& style, float defenderMassKg,
									  float baseOfSupportRadiusM, float lethalTraumaThreshold,
									  uint32_t beginIdx, uint32_t endIdx, StrikeResultBatchSoA& out,
									  const DamageModelConfig* cfg = nullptr ) noexcept {
	const bool hasGuards = ( guards.count == strikes.count );
	StrikeResolution r{};
	for ( uint32_t i = beginIdx; i < endIdx; ++i ) {
		const StrikeInput s = strikes.extract( i );
		const GuardGeometryState g = hasGuards ? guards.extract( i ) : GuardGeometryState{};
		const auto chk =
			resolveStrikeDirectInto( s, g, armor, env, r, style, defenderMassKg, baseOfSupportRadiusM,
									 lethalTraumaThreshold, nullptr, nullptr, cfg );
		if ( !chk ) {
			StrikeResolution empty{};
			out.writeScalarAt( i, empty );
			out.valid[i] = 0u;
			out.errorCode[i] = static_cast<uint8_t>( chk.error() );
			++out.invalidCount;
		} else {
			out.writeScalarAt( i, r );
		}
	}
}

#if defined( __aarch64__ )

[[clang::always_inline]] inline float32x4_t neonClamp01( float32x4_t x ) noexcept {
	return vminq_f32( vmaxq_f32( x, vdupq_n_f32( 0.f ) ), vdupq_n_f32( 1.f ) );
}

[[clang::always_inline]] inline float32x4_t neonClamp( float32x4_t x, float lo, float hi ) noexcept {
	return vminq_f32( vmaxq_f32( x, vdupq_n_f32( lo ) ), vdupq_n_f32( hi ) );
}

[[clang::always_inline]] inline float32x4_t neonRsqrt4( float32x4_t x ) noexcept {
	float32x4_t r = vrsqrteq_f32( x );
	r = vmulq_f32( r, vrsqrtsq_f32( vmulq_f32( x, r ), r ) );
	r = vmulq_f32( r, vrsqrtsq_f32( vmulq_f32( x, r ), r ) );
	return r;
}

[[clang::always_inline]] inline float32x4_t neonRecip4( float32x4_t x ) noexcept {
	float32x4_t r = vrecpeq_f32( x );
	r = vmulq_f32( r, vrecpsq_f32( x, r ) );
	r = vmulq_f32( r, vrecpsq_f32( x, r ) );
	return r;
}

[[clang::always_inline]] inline float32x4_t neonAcos01_4( float32x4_t x ) noexcept {
	const float32x4_t xc = neonClamp01( x );
	float32x4_t p = vfmaq_f32( vdupq_n_f32( -0.03518326f ), vdupq_n_f32( 0.00836455f ), xc );
	p = vfmaq_f32( vdupq_n_f32( 0.08430383f ), p, xc );
	p = vfmaq_f32( vdupq_n_f32( -0.21405063f ), p, xc );
	p = vfmaq_f32( vdupq_n_f32( 1.57078546f ), p, xc );
	const float32x4_t oneMinusX = vmaxq_f32( vdupq_n_f32( 0.f ), vsubq_f32( vdupq_n_f32( 1.f ), xc ) );
	return vmulq_f32( vsqrtq_f32( oneMinusX ), p );
}

// Inline 4-wide NEON exp(x) without libm calls (max rel err 3.3e-6 on [-50, 0]).
[[clang::always_inline]] inline float32x4_t neonExp4( float32x4_t x ) noexcept {
	const uint32x4_t underflow = vcltq_f32( x, vdupq_n_f32( -86.5f ) );
	const float32x4_t xc = neonClamp( x, -86.5f, 88.0f );
	const float32x4_t nF = vrndnq_f32( vmulq_f32( xc, vdupq_n_f32( 1.4426950408889634f ) ) );
	const int32x4_t nI = vcvtq_s32_f32( nF );
	float32x4_t r = vfmsq_f32( xc, nF, vdupq_n_f32( 0.693359375f ) );
	r = vfmsq_f32( r, nF, vdupq_n_f32( -2.12194440e-4f ) );
	float32x4_t p = vdupq_n_f32( 1.f / 720.f );
	p = vfmaq_f32( vdupq_n_f32( 1.f / 120.f ), p, r );
	p = vfmaq_f32( vdupq_n_f32( 1.f / 24.f ), p, r );
	p = vfmaq_f32( vdupq_n_f32( 1.f / 6.f ), p, r );
	p = vfmaq_f32( vdupq_n_f32( 0.5f ), p, r );
	p = vfmaq_f32( vdupq_n_f32( 1.f ), p, r );
	p = vfmaq_f32( vdupq_n_f32( 1.f ), p, r );
	const int32x4_t expBits = vshlq_n_s32( vaddq_s32( nI, vdupq_n_s32( 127 ) ), 23 );
	const float32x4_t scale = vreinterpretq_f32_s32( expBits );
	return vbslq_f32( underflow, vdupq_n_f32( 0.f ), vmulq_f32( p, scale ) );
}

[[clang::always_inline]] inline void storeFCh( float* baseF, size_t stF, size_t ch, float32x4_t v ) noexcept {
	vst1q_f32( baseF + ch * stF, v );
}

[[clang::always_inline]] inline void store4BytesCh( uint8_t* baseB, size_t stB, size_t ch,
													uint32_t packed4 ) noexcept {
	std::memcpy( baseB + ch * stB, &packed4, 4u );
}

[[clang::always_inline]] inline void store4ByteChannels4( uint8_t* baseB, size_t stB, size_t ch0, size_t ch1,
														  size_t ch2, size_t ch3, uint32x4_t v0, uint32x4_t v1,
														  uint32x4_t v2, uint32x4_t v3 ) noexcept {
	const uint16x8_t p01 = vcombine_u16( vmovn_u32( v0 ), vmovn_u32( v1 ) );
	const uint16x8_t p23 = vcombine_u16( vmovn_u32( v2 ), vmovn_u32( v3 ) );
	const uint32x4_t w = vreinterpretq_u32_u8( vcombine_u8( vmovn_u16( p01 ), vmovn_u16( p23 ) ) );
	uint32_t s0, s1, s2, s3;
	vst1q_lane_u32( &s0, w, 0 );
	vst1q_lane_u32( &s1, w, 1 );
	vst1q_lane_u32( &s2, w, 2 );
	vst1q_lane_u32( &s3, w, 3 );
	std::memcpy( baseB + ch0 * stB, &s0, 4u );
	std::memcpy( baseB + ch1 * stB, &s1, 4u );
	std::memcpy( baseB + ch2 * stB, &s2, 4u );
	std::memcpy( baseB + ch3 * stB, &s3, 4u );
}

[[clang::always_inline]] inline uint32x4_t unpack4U8ToU32( uint32_t p ) noexcept {
	return uint32x4_t{ p & 0xFFu, ( p >> 8 ) & 0xFFu, ( p >> 16 ) & 0xFFu, p >> 24 };
}

struct BatchUniforms {
	struct LayerPrecomp {
		float restitution = 0.f;
		float reflectFracNonCut = 0.f;
		float invLayerYield = 1.f;
		float cutNumScale = 0.f;
		float cutAbsorbFrac = 0.f;
		float cutEdgeWearScale = 0.f;
		float plateYieldEff = 0.f;
		float glacisBiteBase = 0.f;
		float glacisBiteSharp = 0.f;
		float glacisReflFrac = 0.f;
		float punchScale = 0.f;
		float mailPunchScale = 0.f;
		float thermLatentPerM2 = 0.f;
		float thermInsul = 0.f;
		float cryoInsul = 0.f;
		float cryoWearConst = 0.f;
		float bluntWearScale = 0.f;
		bool isPlate = false;
		bool isMetal = false;
		bool glacisActive = false;
	};

	float muFoot = 0.78f;
	float footingFactor = 1.f;
	float defenderMassKg = 62.f;
	float invDefenderMass = 1.f / 62.f;
	float inv2DefenderMass = 1.f / 124.f;
	float baseGravityLoadN = 62.f * physics::rigid::gravityMps2;
	float restoringTorqueNm = 0.f;
	float invRestoringTorque = 1.f;
	float decelMps2 = 1.f;
	float inv2Decel100 = 50.f;
	float slipPostureScale = 1.f;
	float lethalTraumaThreshold = 140.f;

	bool isAirborne = false;
	bool hasAttackerWall = false;
	float attackerWallDistCm = 1.e4f;
	V3 attackerWallN{ 0.f, 1.f, 0.f };
	bool hasBackWall = false;
	float backWallDistTerm = 0.f;
	V3 backWallN{ 1.f, 0.f, 0.f };
	bool hasMedium = false;
	uint8_t medium = 0;
	float mediumBaseRadCm = 18.f;

	uint8_t outerMask = 0;
	bool hasPlateGlacis = false;
	bool hasPlateLayer = false;
	bool bluntPenetratesOuter = true;
	float tissueWetBoostCryo = 1.f;
	float invBoneYield = 1.f;

	// Whole-stack linear summary for Blunt / Sweep / Shockwave
	float bluntElasticFrac = 0.f;
	float bluntPlasticFrac = 0.f;
	float bluntVibFrac = 0.f;
	float bluntPadFrac = 0.f;
	float shockPlateStunScale = 0.f;
	float shockPlateStunMult = 0.f;

	// Whole-stack linear summary for Cryo & Acoustic
	float cryoPadFrac = 0.f;
	float acousAmp = 1.f;
	float acousPadFrac = 0.f;

	std::array<LayerPrecomp, 4> layer{};
	StylizationProfile style{};
	float perfectDeflectWindowSec = 0.055f;
	float timedParryWindowSec = 0.125f;
	float globalDamageScale = 1.0f;
	std::array<float, 13> hitZoneVulnerabilityLut{ 1.65f, 1.85f, 1.00f, 0.78f, 0.78f, 0.65f, 0.65f,
												   1.05f, 0.85f, 0.85f, 0.60f, 0.60f, 0.0f };
	std::array<float, 13> zoneDetachmentThresholdJLut{ 220.f, 165.f, 1.e9f, 165.f, 165.f, 95.f, 95.f,
													   1.e9f, 260.f, 260.f, 95.f,  95.f,  1.e9f };
	const DamageModelConfig* cfg = nullptr;
};

inline BatchUniforms buildBatchUniforms( const ArmorTissueStack& armor, const EnvironmentContactContext& env,
										 const StylizationProfile& style, float defenderMassKg,
										 float baseOfSupportRadiusM, float lethalTraumaThreshold,
										 const DamageModelConfig* cfg = nullptr ) noexcept {
	BatchUniforms u{};
	u.cfg = cfg;
	u.muFoot = env.effectiveFootingFriction( cfg );
	u.footingFactor = std::clamp( 0.45f + 0.75f * u.muFoot, 0.35f, 1.15f );
	u.defenderMassKg = std::max( 10.f, defenderMassKg );
	u.invDefenderMass = 1.f / u.defenderMassKg;
	u.inv2DefenderMass = 0.5f * u.invDefenderMass;
	u.baseGravityLoadN = u.defenderMassKg * physics::rigid::gravityMps2;
	u.restoringTorqueNm =
		u.baseGravityLoadN * std::max( 0.10f, baseOfSupportRadiusM ) * std::max( 0.12f, u.muFoot );
	u.invRestoringTorque = 1.f / std::max( 1.f, u.restoringTorqueNm );
	u.decelMps2 = std::max( 0.5f, u.muFoot * physics::rigid::gravityMps2 );
	u.inv2Decel100 = 100.f / ( 2.f * u.decelMps2 );
	u.slipPostureScale = 0.85f + 0.90f * ( 1.f - clamp01( u.muFoot ) );
	u.lethalTraumaThreshold = lethalTraumaThreshold;
	if ( cfg ) {
		u.perfectDeflectWindowSec = cfg->perfectDeflectWindowSec;
		u.timedParryWindowSec = std::max( cfg->perfectDeflectWindowSec, cfg->timedParryWindowSec );
		u.globalDamageScale =
			( isFiniteFloat( cfg->defaultGlobalDamageScale ) && cfg->defaultGlobalDamageScale >= 0.f )
				? cfg->defaultGlobalDamageScale
				: 1.0f;
		u.hitZoneVulnerabilityLut = cfg->hitZoneVulnerabilityLut;
		u.zoneDetachmentThresholdJLut = cfg->zoneDetachmentThresholdJLut;
	}

	u.isAirborne = ( env.footing == FootingSurface::Airborne );
	const float wallReboundCap = cfg ? cfg->attackerWallReboundCm : 275.f;
	u.hasAttackerWall =
		( env.attackerWallDistanceCm < wallReboundCap ) && validUnitNormal( env.attackerWallNormal );
	u.attackerWallDistCm = env.attackerWallDistanceCm;
	if ( u.hasAttackerWall )
		u.attackerWallN = safeNormalize( env.attackerWallNormal );
	const float backWallCap = cfg ? std::max( 1.f, cfg->defenderBackWallCrushCm ) : 28.f;
	u.hasBackWall =
		( env.defenderBackWallDistanceCm < backWallCap ) && validUnitNormal( env.defenderBackWallNormal );
	u.backWallDistTerm = 1.f - env.defenderBackWallDistanceCm * ( 1.f / backWallCap );
	if ( u.hasBackWall )
		u.backWallN = safeNormalize( env.defenderBackWallNormal );
	u.hasMedium = ( env.medium != EnvironmentMedium::Air );
	u.medium = static_cast<uint8_t>( env.medium );
	u.mediumBaseRadCm = 18.f + env.mediumDepthCm * 1.4f;

	u.outerMask = armor.outerPresentMask();
	const auto& tissue = armor.layer( ArmorLayerKind::TissueBone );
	u.tissueWetBoostCryo = 1.f + 0.85f * clamp01( tissue.wetness );
	const float boneYieldThresholdJ = 42.f * ( 0.65f + 0.35f * tissue.integrity );
	u.invBoneYield = 1.f / ( boneYieldThresholdJ * 2.2f );
	u.style = style;

	double bRem = 1.0, bEl = 0.0, bPl = 0.0, bVb = 0.0, bPd = 0.0;
	double cRem = 1.0, cPad = 0.0;
	bool bPenetrates = true;
	for ( uint32_t m = u.outerMask; m; ) {
		const uint32_t li = uint32_t( std::countr_zero( m ) );
		m &= m - 1u;
		const auto& L = armor.layers[li];
		auto& lp = u.layer[li];
		const float effInt = std::max( 0.10f, clamp01( L.integrity ) );
		const float hM = L.thicknessMm * 1.e-3f;

		lp.restitution = L.restitution;
		lp.reflectFracNonCut = std::clamp( L.restitution * 0.45f, 0.f, 0.55f );
		lp.invLayerYield = 1.f / std::max( 1.f, L.yieldStrengthMPa );
		lp.cutNumScale = hM * L.cutToughnessJm2 * effInt;
		lp.isPlate = ( L.kind == ArmorLayerKind::Plate );
		lp.isMetal = ( L.kind == ArmorLayerKind::Plate || L.kind == ArmorLayerKind::Mail );
		lp.cutAbsorbFrac = lp.isPlate ? 0.74f : 0.64f;
		lp.cutEdgeWearScale = lp.isPlate ? 0.030f : 0.018f;
		lp.plateYieldEff = L.yieldStrengthMPa * effInt;
		lp.glacisActive = lp.isPlate && ( L.integrity > 0.35f );
		if ( lp.glacisActive )
			u.hasPlateGlacis = true;
		lp.glacisBiteBase = L.surfaceFriction + 0.18f;
		lp.glacisBiteSharp = L.surfaceFriction * 0.45f;
		lp.glacisReflFrac = std::clamp( 0.72f + 0.20f * L.restitution, 0.65f, 0.90f );
		lp.punchScale =
			( kPiF * hM ) * ( L.yieldStrengthMPa * 1.e6f * 0.58f * effInt * hM * 1.6f + L.cutToughnessJm2 );
		lp.mailPunchScale = lp.punchScale * 0.52f;

		const float wet = clamp01( std::max( L.wetness, env.surfaceWetness * 0.5f ) );
		const float effK = L.thermalConductivityWmK * ( 1.f - wet ) +
						   std::max( L.thermalConductivityWmK, kWaterConductivityWmK ) * wet;
		const float rTh = hM / std::max( 0.01f, effK );
		lp.thermLatentPerM2 = wet * 0.00035f * 1000.f * kWaterLatentHeatJPerKg * 0.15f;
		lp.thermInsul = clamp01( rTh / ( rTh + 0.035f ) ) * ( 0.45f + 0.55f * L.integrity );
		lp.cryoInsul =
			clamp01( rTh / ( rTh + 0.040f ) ) * ( 1.f - 0.72f * wet ) * ( 0.45f + 0.55f * L.integrity );
		lp.cryoWearConst = clamp01( wet * 0.02f );

		const double cBlk = cRem * double( lp.cryoInsul );
		cPad += cBlk;
		cRem -= cBlk;

		if ( bRem > 0.0 ) {
			const double rJ = bRem * double( lp.reflectFracNonCut );
			bEl += rJ;
			bRem -= rJ;
			if ( bRem > 0.0 ) {
				if ( lp.isMetal ) {
					const double dentShare = lp.isPlate ? 0.22 : 0.16;
					const double plScale = dentShare * ( 0.6 + 0.4 * double( effInt ) );
					const double plJ = std::min( bRem, bRem * plScale );
					const double vJ = std::min( bRem - plJ, bRem * 0.06 );
					bPl += plJ;
					bVb += vJ;
					bRem -= ( plJ + vJ );
					lp.bluntWearScale = float( plJ / 180.0 );
					if ( lp.isPlate ) {
						u.hasPlateLayer = true;
						u.shockPlateStunScale = float( plJ / 90.0 );
						u.shockPlateStunMult = 0.35f * L.acousticCoupling;
					}
					bPenetrates = false;
				} else {
					const double padFrac =
						double( clamp01( L.bluntDamping * effInt * ( 0.65f + 0.03f * L.thicknessMm ) ) );
					const double dJ = std::min( bRem, bRem * padFrac );
					bPd += dJ;
					bRem -= dJ;
					lp.bluntWearScale = float( dJ / 220.0 );
				}
			}
		}
	}
	u.bluntElasticFrac = float( bEl );
	u.bluntPlasticFrac = float( bPl );
	u.bluntVibFrac = float( bVb );
	u.bluntPadFrac = float( bPd );
	u.bluntPenetratesOuter = bPenetrates;

	u.cryoPadFrac = float( cPad );

	double aRem = 1.0, aPad = 0.0;
	float aAmp = 1.0f;
	for ( uint32_t m = armor.presentMask() & 0x0Fu; m; ) {
		const uint32_t li = uint32_t( std::countr_zero( m ) );
		m &= m - 1u;
		const auto& L = armor.layers[li];
		if ( L.kind == ArmorLayerKind::Plate ) {
			aAmp *= ( 1.f + 0.65f * L.acousticCoupling * L.integrity );
		} else if ( L.kind == ArmorLayerKind::Padding || L.kind == ArmorLayerKind::OuterCoat ) {
			const double dFrac = std::min( 1.0, double( L.bluntDamping * 0.65f * L.integrity ) );
			const double damp = aRem * dFrac;
			aPad += damp;
			aRem -= damp;
			aAmp *= ( 1.f - 0.35f * L.bluntDamping );
		}
	}
	u.acousAmp = aAmp;
	u.acousPadFrac = float( aPad );
	return u;
}

[[clang::always_inline]] inline void store1ByteChannel4( uint8_t* baseB, size_t stB, size_t ch,
														 uint32x4_t v0 ) noexcept {
	const uint16x4_t p0 = vmovn_u32( v0 );
	const uint32x2_t w = vreinterpret_u32_u8( vmovn_u16( vcombine_u16( p0, p0 ) ) );
	uint32_t s0;
	vst1_lane_u32( &s0, w, 0 );
	std::memcpy( baseB + ch * stB, &s0, 4u );
}

// 4-Wide Branchless Spill-Free Contiguous Mechanical Kernel (Cut / Thrust / Blunt / Sweep)
inline void evalMechanicalQuad4( const StrikeBatchSoA& strikes, const GuardBatchSoA& guards,
								 const ArmorTissueStack& armor, const EnvironmentContactContext& env,
								 const BatchUniforms& u, float defenderMassKg, float baseOfSupportRadiusM,
								 float lethalTraumaThreshold, uint32_t baseIdx, uint32_t m4,
								 StrikeResultBatchSoA& out ) noexcept {
	uint32_t v4 = 0u;
	std::memcpy( &v4, strikes.preValid.data() + baseIdx, 4u );
	if ( __builtin_expect( v4 != 0x01010101u, 0 ) ) {
		resolveStrikeRangeScalar( strikes, guards, armor, env, u.style, defenderMassKg, baseOfSupportRadiusM,
								  lethalTraumaThreshold, baseIdx, baseIdx + 4u, out, u.cfg );
		return;
	}

	using ChB = StrikeResultBatchSoA::ByteCh;
	using ChF = StrikeResultBatchSoA::FloatCh;
	float* const outF = out.floatArena.data() + baseIdx;
	uint8_t* const outB = out.byteArena.data() + baseIdx;
	const size_t stF = out.floatStride;
	const size_t stB = out.byteStride;

	uint32_t hz4 = 0u;
	std::memcpy( &hz4, strikes.hitZone.data() + baseIdx, 4u );

	store4BytesCh( outB, stB, ChB::BValid, 0x01010101u );
	store4BytesCh( outB, stB, ChB::BErrorCode, 0u );
	store4BytesCh( outB, stB, ChB::BModality, m4 );
	store4BytesCh( outB, stB, ChB::BHitZone, hz4 );

	const bool hasCut = ( ( ( m4 - 0x01010101u ) & ~m4 & 0x80808080u ) != 0u );
	const uint32_t x1 = m4 ^ 0x01010101u;
	const bool hasThrust = ( ( ( x1 - 0x01010101u ) & ~x1 & 0x80808080u ) != 0u );
	const bool hasBluntSwp = ( ( m4 & 0x02020202u ) != 0u );
	const bool hasSweep = ( ( ( m4 & ( m4 >> 1 ) ) & 0x01010101u ) != 0u );

	const auto& hq = strikes.hotQuads[baseIdx >> 2];
	const float32x4_t zero = vdupq_n_f32( 0.f );
	const float32x4_t one = vdupq_n_f32( 1.f );
	const uint32x4_t modU32 = unpack4U8ToU32( m4 );
	const uint32x4_t isCut = vceqq_u32( modU32, vdupq_n_u32( uint32_t( HitModality::Cut ) ) );
	const uint32x4_t isThrust = vceqq_u32( modU32, vdupq_n_u32( uint32_t( HitModality::Thrust ) ) );
	const uint32x4_t isBlunt = vceqq_u32( modU32, vdupq_n_u32( uint32_t( HitModality::Blunt ) ) );
	const uint32x4_t isSweep = vceqq_u32( modU32, vdupq_n_u32( uint32_t( HitModality::Sweep ) ) );
	const uint32x4_t isCutOrThrust = vorrq_u32( isCut, isThrust );

	// Stage 0: Incident Kinematics (single rsqrt for speed, single recip for invDur)
	const float32x4_t nxIn = vld1q_f32( hq.normalX );
	const float32x4_t nyIn = vld1q_f32( hq.normalY );
	const float32x4_t nzIn = vld1q_f32( hq.normalZ );
	const float32x4_t vxIn = vld1q_f32( hq.velX );
	const float32x4_t vyIn = vld1q_f32( hq.velY );
	const float32x4_t vzIn = vld1q_f32( hq.velZ );
	const float32x4_t dur = vld1q_f32( hq.contactDurationSec );
	const float32x4_t invDur = neonRecip4( dur );
	const float32x4_t tangDraw = vld1q_f32( hq.tangentialDrawMps );

	const float32x4_t nLenSq = vfmaq_f32( vfmaq_f32( vmulq_f32( nxIn, nxIn ), nyIn, nyIn ), nzIn, nzIn );
	const float32x4_t invNLen = neonRsqrt4( nLenSq );
	const float32x4_t nx = vmulq_f32( nxIn, invNLen );
	const float32x4_t ny = vmulq_f32( nyIn, invNLen );
	const float32x4_t nz = vmulq_f32( nzIn, invNLen );

	const float32x4_t vLenSq = vfmaq_f32( vfmaq_f32( vmulq_f32( vxIn, vxIn ), vyIn, vyIn ), vzIn, vzIn );
	const uint32x4_t hasSpeed = vcgtq_f32( vLenSq, vdupq_n_f32( 1.e-10f ) );
	const float32x4_t invSpeedRaw = neonRsqrt4( vbslq_f32( hasSpeed, vLenSq, one ) );
	const float32x4_t invSpeed = vbslq_f32( hasSpeed, invSpeedRaw, zero );
	const float32x4_t speed = vbslq_f32( hasSpeed, vmulq_f32( vLenSq, invSpeedRaw ), zero );

	const float32x4_t sdx = vbslq_f32( hasSpeed, vmulq_f32( vxIn, invSpeed ), vnegq_f32( nx ) );
	const float32x4_t sdy = vbslq_f32( hasSpeed, vmulq_f32( vyIn, invSpeed ), vnegq_f32( ny ) );
	const float32x4_t sdz = vbslq_f32( hasSpeed, vmulq_f32( vzIn, invSpeed ), vnegq_f32( nz ) );
	const float32x4_t vDotNegN =
		vnegq_f32( vfmaq_f32( vfmaq_f32( vmulq_f32( vxIn, nx ), vyIn, ny ), vzIn, nz ) );
	const float32x4_t vNormal = vmaxq_f32( zero, vDotNegN );
	const float32x4_t cosInc = vbslq_f32( hasSpeed, neonClamp01( vmulq_f32( vDotNegN, invSpeed ) ), one );
	storeFCh( outF, stF, ChF::FIncidentAngleRad, neonAcos01_4( cosInc ) );

	float32x4_t edgeAlignCos = one;
	float32x4_t slicePush = zero;
	if ( hasCut ) {
		const float32x4_t exIn = vld1q_f32( hq.edgeX );
		const float32x4_t eyIn = vld1q_f32( hq.edgeY );
		const float32x4_t ezIn = vld1q_f32( hq.edgeZ );
		const float32x4_t eLenSq = vfmaq_f32( vfmaq_f32( vmulq_f32( exIn, exIn ), eyIn, eyIn ), ezIn, ezIn );
		const uint32x4_t eValid = vcgtq_f32( eLenSq, vdupq_n_f32( 1.e-12f ) );
		const float32x4_t invELen = neonRsqrt4( vbslq_f32( eValid, eLenSq, one ) );
		const float32x4_t edx = vbslq_f32( eValid, vmulq_f32( exIn, invELen ), sdx );
		const float32x4_t edy = vbslq_f32( eValid, vmulq_f32( eyIn, invELen ), sdy );
		const float32x4_t edz = vbslq_f32( eValid, vmulq_f32( ezIn, invELen ), sdz );
		const float32x4_t rawEdge =
			neonClamp01( vabsq_f32( vfmaq_f32( vfmaq_f32( vmulq_f32( edx, sdx ), edy, sdy ), edz, sdz ) ) );
		edgeAlignCos = vbslq_f32( isCut, rawEdge, one );

		const float32x4_t vtx = vfmaq_f32( vxIn, nx, vNormal );
		const float32x4_t vty = vfmaq_f32( vyIn, ny, vNormal );
		const float32x4_t vtz = vfmaq_f32( vzIn, nz, vNormal );
		const float32x4_t vtSq = vfmaq_f32( vfmaq_f32( vmulq_f32( vtx, vtx ), vty, vty ), vtz, vtz );
		const float32x4_t vTan = vaddq_f32( vsqrtq_f32( vtSq ), tangDraw );
		const float32x4_t rawXi = vmulq_f32( vTan, neonRecip4( vmaxq_f32( vNormal, vdupq_n_f32( 0.25f ) ) ) );
		slicePush = vbslq_f32( isCut, rawXi, zero );
	}
	storeFCh( outF, stF, ChF::FEdgeAlignmentCos, edgeAlignCos );
	storeFCh( outF, stF, ChF::FSlicePushRatio, slicePush );

	const float32x4_t expJ = vld1q_f32( hq.explicitEnergyJ );
	const float32x4_t mEff = vld1q_f32( hq.weaponEffMass );
	const float32x4_t keDerived =
		vmulq_f32( vmulq_f32( vdupq_n_f32( 0.5f ), mEff ),
				   vfmaq_f32( vLenSq, vmulq_f32( tangDraw, tangDraw ), vdupq_n_f32( 0.35f ) ) );
	const float32x4_t eInputJ = vmaxq_f32( zero, vbslq_f32( vcgeq_f32( expJ, zero ), expJ, keDerived ) );
	storeFCh( outF, stF, ChF::FEnergyInputJ, eInputJ );

	const uint32x4_t posEnergy = vcgtq_f32( eInputJ, zero );
	float32x4_t remJ = eInputJ;
	float32x4_t transImpNs = vbslq_f32(
		posEnergy,
		vmaxq_f32( zero, vmulq_f32( mEff, vmaxq_f32( vNormal, vmulq_f32( speed, vdupq_n_f32( 0.35f ) ) ) ) ),
		zero );

	float32x4_t tipPressMPa = zero;
	if ( hasThrust ) {
		const float32x4_t invTipA = vld1q_f32( hq.weaponInvTipAreaM2 );
		const float32x4_t peakF = vmulq_f32( vaddq_f32( transImpNs, transImpNs ), invDur );
		tipPressMPa =
			vbslq_f32( isThrust, vmulq_f32( vmulq_f32( peakF, invTipA ), vdupq_n_f32( 1.e-6f ) ), zero );
	}
	storeFCh( outF, stF, ChF::FTipPressureMPa, tipPressMPa );

	// Stage 1A + 1B: Wall Rebound & Fully Branchless Unified Guard Stage
	uint32x4_t defense = vdupq_n_u32( uint32_t( DefenseOutcome::Unblocked ) );
	uint32x4_t bladeZone = vdupq_n_u32( uint32_t( BladeZone::CenterOfPercussion ) );
	float32x4_t bladeContactFrac = vdupq_n_f32( 0.65f );
	float32x4_t handPerc = zero;
	float32x4_t eElasticJ = zero, eGuardJ = zero, eVibJ = zero;
	float32x4_t wEdgeWear = zero, wHarmAmp = zero;
	float32x4_t defPosture = zero, atkPosture = zero;
	uint32x4_t defBroken = vdupq_n_u32( 0u ), wallReb = vdupq_n_u32( 0u );
	float32x4_t atkRecX = zero, atkRecY = zero, atkRecZ = zero;

	if ( __builtin_expect( u.hasAttackerWall, 0 ) ) {
		const uint32x4_t swingMask = vmvnq_u32( isThrust );
		const float32x4_t swingClr = vld1q_f32( hq.weaponSwingClearanceCm );
		const float32x4_t wnx = vdupq_n_f32( u.attackerWallN.x );
		const float32x4_t wny = vdupq_n_f32( u.attackerWallN.y );
		const float32x4_t wnz = vdupq_n_f32( u.attackerWallN.z );
		const float32x4_t intoWall =
			vnegq_f32( vfmaq_f32( vfmaq_f32( vmulq_f32( sdx, wnx ), sdy, wny ), sdz, wnz ) );
		wallReb = vandq_u32( vandq_u32( posEnergy, swingMask ),
							 vandq_u32( vcltq_f32( vdupq_n_f32( u.attackerWallDistCm ), swingClr ),
										vcgtq_f32( intoWall, vdupq_n_f32( 0.25f ) ) ) );
		if ( vmaxvq_u32( wallReb ) != 0u ) {
			const float32x4_t wRst = vld1q_f32( hq.weaponRestitution );
			const float32x4_t wShp = vld1q_f32( hq.weaponSharpness );
			const float32x4_t rebFrac = neonClamp( vaddq_f32( wRst, vdupq_n_f32( 0.18f ) ), 0.25f, 0.72f );
			const float32x4_t rebJ = vmulq_f32( remJ, rebFrac );
			const float32x4_t vibJ = vmulq_f32( vsubq_f32( remJ, rebJ ), vdupq_n_f32( 0.45f ) );
			const float32x4_t sparkJ = vsubq_f32( vsubq_f32( remJ, rebJ ), vibJ );
			defense = vbslq_u32( wallReb, vdupq_n_u32( uint32_t( DefenseOutcome::WallRebound ) ), defense );
			eElasticJ = vbslq_f32( wallReb, rebJ, eElasticJ );
			eVibJ = vbslq_f32( wallReb, vibJ, eVibJ );
			eGuardJ = vbslq_f32( wallReb, sparkJ, eGuardJ );
			remJ = vbslq_f32( wallReb, zero, remJ );
			const float32x4_t recMag = vmulq_f32( transImpNs, vaddq_f32( one, wRst ) );
			atkRecX = vbslq_f32( wallReb, vmulq_f32( wnx, recMag ), atkRecX );
			atkRecY = vbslq_f32( wallReb, vmulq_f32( wny, recMag ), atkRecY );
			atkRecZ = vbslq_f32( wallReb, vmulq_f32( wnz, recMag ), atkRecZ );
			transImpNs = vbslq_f32( wallReb, zero, transImpNs );
			atkPosture = vbslq_f32( wallReb, vfmaq_f32( vdupq_n_f32( 18.f ), eInputJ, vdupq_n_f32( 0.35f ) ),
									atkPosture );
			wEdgeWear = vbslq_f32(
				wallReb,
				vfmaq_f32( vmulq_f32( vdupq_n_f32( 0.035f ), vfmsq_f32( one, wShp, vdupq_n_f32( 0.3f ) ) ),
						   eInputJ, vdupq_n_f32( 0.0004f ) ),
				wEdgeWear );
			wHarmAmp = vbslq_f32( wallReb,
								  neonClamp01( vmulq_f32(
									  vsqrtq_f32( vmulq_f32( vibJ, neonRecip4( vmaxq_f32( one, eInputJ ) ) ) ),
									  vdupq_n_f32( 1.4f ) ) ),
								  wHarmAmp );
		}
	}

	if ( guards.count == strikes.count ) {
		uint32_t gAct4 = 0u;
		std::memcpy( &gAct4, guards.active.data() + baseIdx, 4u );
		if ( gAct4 != 0u ) {
			const auto& gq = guards.hotQuads[baseIdx >> 2];
			const uint32x4_t gActU32 = unpack4U8ToU32( gAct4 );
			const float32x4_t gArmCap = vld1q_f32( gq.armCapacity );
			const uint32x4_t gEligible = vandq_u32( vbicq_u32( posEnergy, wallReb ),
													vandq_u32( vcgtq_u32( gActU32, vdupq_n_u32( 0u ) ),
															   vcgtq_f32( gArmCap, vdupq_n_f32( 0.02f ) ) ) );

			const float32x4_t uFrac = neonClamp01( vld1q_f32( gq.bladeContactFraction ) );
			const float32x4_t gBladeLen = vld1q_f32( gq.guardBladeLenM );
			const float32x4_t gCopFrac = vld1q_f32( gq.guardCopFrac );
			const float32x4_t gInvCop = vld1q_f32( gq.guardInvCopM );

			const uint32x4_t isHilt = vcltq_f32( uFrac, vdupq_n_f32( 0.08f ) );
			const uint32x4_t isCoP = vbicq_u32(
				vcleq_f32( vabsq_f32( vsubq_f32( uFrac, gCopFrac ) ), vdupq_n_f32( 0.12f ) ), isHilt );
			const uint32x4_t isForte =
				vbicq_u32( vcltq_f32( uFrac, vdupq_n_f32( 0.42f ) ), vorrq_u32( isHilt, isCoP ) );
			const uint32x4_t isFoible = vmvnq_u32( vorrq_u32( vorrq_u32( isHilt, isCoP ), isForte ) );

			uint32x4_t bz = vdupq_n_u32( uint32_t( BladeZone::Foible ) );
			bz = vbslq_u32( isForte, vdupq_n_u32( uint32_t( BladeZone::Forte ) ), bz );
			bz = vbslq_u32( isCoP, vdupq_n_u32( uint32_t( BladeZone::CenterOfPercussion ) ), bz );
			bz = vbslq_u32( isHilt, vdupq_n_u32( uint32_t( BladeZone::Hilt ) ), bz );

			const float32x4_t rContactM = vmulq_f32( uFrac, gBladeLen );
			const float32x4_t perc = vabsq_f32( vfmsq_f32( one, rContactM, gInvCop ) );

			bladeContactFrac = vbslq_f32( gEligible, uFrac, bladeContactFrac );
			bladeZone = vbslq_u32( gEligible, bz, bladeZone );
			handPerc = vbslq_f32( gEligible, perc, handPerc );

			const float32x4_t gnxIn = vld1q_f32( gq.guardNormalX );
			const float32x4_t gnyIn = vld1q_f32( gq.guardNormalY );
			const float32x4_t gnzIn = vld1q_f32( gq.guardNormalZ );
			const float32x4_t gLenSq =
				vfmaq_f32( vfmaq_f32( vmulq_f32( gnxIn, gnxIn ), gnyIn, gnyIn ), gnzIn, gnzIn );
			const uint32x4_t gNormOk = vandq_u32( vcgeq_f32( gLenSq, vdupq_n_f32( 0.90f ) ),
												  vcleq_f32( gLenSq, vdupq_n_f32( 1.10f ) ) );
			const float32x4_t invGLen = neonRsqrt4( vbslq_f32( gNormOk, gLenSq, one ) );
			const float32x4_t gnx = vbslq_f32( gNormOk, vmulq_f32( gnxIn, invGLen ), nx );
			const float32x4_t gny = vbslq_f32( gNormOk, vmulq_f32( gnyIn, invGLen ), ny );
			const float32x4_t gnz = vbslq_f32( gNormOk, vmulq_f32( gnzIn, invGLen ), nz );

			const float32x4_t alignment =
				neonClamp01( vnegq_f32( vfmaq_f32( vfmaq_f32( vmulq_f32( gnx, sdx ), gny, sdy ), gnz, sdz ) ) );
			const uint32x4_t gHits = vandq_u32( gEligible, vcgeq_f32( alignment, vdupq_n_f32( 0.22f ) ) );

			float32x4_t zLev = vdupq_n_f32( 0.68f );
			zLev = vbslq_f32( isCoP, vdupq_n_f32( 1.24f ), zLev );
			zLev = vbslq_f32( vorrq_u32( isHilt, isForte ), vdupq_n_f32( 1.38f ), zLev );

			const float32x4_t absT = vabsq_f32( vld1q_f32( gq.timingDeltaSec ) );
			const float32x4_t gPostRes = vld1q_f32( gq.postureReserve );
			const float32x4_t gRest = vld1q_f32( gq.guardRestitution );
			const float32x4_t footF = vdupq_n_f32( u.footingFactor );
			const float32x4_t wristT = vmulq_f32( vmulq_f32( rContactM, transImpNs ), invDur );
			const float32x4_t demand = vmulq_f32(
				vfmaq_f32( vmulq_f32( transImpNs, vdupq_n_f32( 0.42f ) ), wristT, vdupq_n_f32( 0.012f ) ),
				neonRecip4( vmulq_f32( zLev, footF ) ) );
			const float32x4_t effCap = vmulq_f32( vmulq_f32( gPostRes, neonClamp01( gArmCap ) ), footF );
			const float32x4_t perc01 = neonClamp01( perc );

			const uint32x4_t mPerf = vandq_u32(
				gHits, vandq_u32( vandq_u32( vcleq_f32( absT, vdupq_n_f32( u.perfectDeflectWindowSec ) ),
											 vcgeq_f32( alignment, vdupq_n_f32( 0.60f ) ) ),
								  vmvnq_u32( isFoible ) ) );
			const uint32x4_t remAfterPerf = vbicq_u32( gHits, mPerf );
			const uint32x4_t mTimed =
				vandq_u32( remAfterPerf, vandq_u32( vcleq_f32( absT, vdupq_n_f32( u.timedParryWindowSec ) ),
													vcgeq_f32( alignment, vdupq_n_f32( 0.42f ) ) ) );
			const uint32x4_t remAfterTimed = vbicq_u32( remAfterPerf, mTimed );
			const uint32x4_t mGlance = vandq_u32(
				remAfterTimed, vandq_u32( vcltq_f32( alignment, vdupq_n_f32( 0.56f ) ),
										  vcgtq_f32( absT, vdupq_n_f32( u.timedParryWindowSec ) ) ) );
			const uint32x4_t remHeld = vbicq_u32( remAfterTimed, mGlance );
			const uint32x4_t mBreak = vandq_u32( remHeld, vcgtq_f32( demand, effCap ) );

			// Branchless unified coefficients across all 5 outcomes (Solid -> Break -> Glance -> Timed -> Perf)
			const float32x4_t shedFrac =
				neonClamp( vfmsq_f32( vdupq_n_f32( 0.76f ), alignment, vdupq_n_f32( 0.25f ) ), 0.50f, 0.82f );
			const float32x4_t absRatio =
				neonClamp01( vmulq_f32( effCap, neonRecip4( vmaxq_f32( vdupq_n_f32( 1.e-4f ), demand ) ) ) );
			const float32x4_t arrFrac =
				neonClamp( vfmaq_f32( vdupq_n_f32( 0.22f ), absRatio, vdupq_n_f32( 0.42f ) ), 0.22f, 0.64f );

			uint32x4_t dOut = vdupq_n_u32( uint32_t( DefenseOutcome::SolidBlock ) );
			dOut = vbslq_u32( mBreak, vdupq_n_u32( uint32_t( DefenseOutcome::GuardBreak ) ), dOut );
			dOut = vbslq_u32( mGlance, vdupq_n_u32( uint32_t( DefenseOutcome::GlancingDeflect ) ), dOut );
			dOut = vbslq_u32( mTimed, vdupq_n_u32( uint32_t( DefenseOutcome::TimedParry ) ), dOut );
			dOut = vbslq_u32( mPerf, vdupq_n_u32( uint32_t( DefenseOutcome::PerfectDeflect ) ), dOut );
			defense = vbslq_u32( gHits, dOut, defense );

			float32x4_t rFrac =
				neonClamp( vfmaq_f32( vdupq_n_f32( 0.20f ), gRest, vdupq_n_f32( 0.40f ) ), 0.15f, 0.45f );
			rFrac = vbslq_f32( mBreak, zero, rFrac );
			rFrac = vbslq_f32( mGlance, vmulq_f32( shedFrac, vdupq_n_f32( 0.65f ) ), rFrac );
			rFrac = vbslq_f32( mTimed, vdupq_n_f32( 0.54f ), rFrac );
			rFrac = vbslq_f32( mPerf, vdupq_n_f32( 0.68f ), rFrac );

			float32x4_t vFrac =
				neonClamp( vfmaq_f32( vdupq_n_f32( 0.08f ), perc, vdupq_n_f32( 0.22f ) ), 0.05f, 0.32f );
			vFrac = vbslq_f32(
				mBreak, vmulq_f32( arrFrac, vfmaq_f32( vdupq_n_f32( 0.20f ), perc01, vdupq_n_f32( 0.20f ) ) ),
				vFrac );
			vFrac = vbslq_f32( mGlance, zero, vFrac );
			vFrac = vbslq_f32( mTimed, vfmaq_f32( vdupq_n_f32( 0.08f ), perc01, vdupq_n_f32( 0.16f ) ), vFrac );
			vFrac = vbslq_f32( mPerf, vfmaq_f32( vdupq_n_f32( 0.04f ), perc01, vdupq_n_f32( 0.14f ) ), vFrac );

			float32x4_t nextRemF = vbslq_f32( isBlunt, vdupq_n_f32( 0.18f ), vdupq_n_f32( 0.04f ) );
			nextRemF = vbslq_f32( mBreak, vsubq_f32( one, arrFrac ), nextRemF );
			nextRemF = vbslq_f32( mGlance, vsubq_f32( one, shedFrac ), nextRemF );
			nextRemF = vbslq_f32( vorrq_u32( mTimed, mPerf ), zero, nextRemF );

			const float32x4_t rJ = vmulq_f32( remJ, rFrac );
			const float32x4_t vJ = vmulq_f32( remJ, vFrac );
			const float32x4_t nRemJ = vmulq_f32( remJ, nextRemF );
			const float32x4_t wJ =
				vmaxq_f32( zero, vsubq_f32( vsubq_f32( vsubq_f32( remJ, rJ ), vJ ), nRemJ ) );
			eElasticJ = vbslq_f32( gHits, vaddq_f32( eElasticJ, rJ ), eElasticJ );
			eVibJ = vbslq_f32( gHits, vaddq_f32( eVibJ, vJ ), eVibJ );
			eGuardJ = vbslq_f32( gHits, vaddq_f32( eGuardJ, wJ ), eGuardJ );
			remJ = vbslq_f32( gHits, nRemJ, remJ );

			float32x4_t recScale = vfmaq_f32( vdupq_n_f32( 0.45f ), gRest, vdupq_n_f32( 0.35f ) );
			recScale = vbslq_f32( mBreak, vmulq_f32( vdupq_n_f32( 0.25f ), absRatio ), recScale );
			recScale = vbslq_f32( mGlance, vdupq_n_f32( 0.35f ), recScale );
			recScale = vbslq_f32( mTimed, vdupq_n_f32( 0.85f ), recScale );
			recScale = vbslq_f32( mPerf, vdupq_n_f32( 1.15f ), recScale );

			const float32x4_t sdDotG = vfmaq_f32( vfmaq_f32( vmulq_f32( sdx, gnx ), sdy, gny ), sdz, gnz );
			const float32x4_t rtx = vfmsq_f32( sdx, gnx, sdDotG );
			const float32x4_t rty = vfmsq_f32( sdy, gny, sdDotG );
			const float32x4_t rtz = vfmsq_f32( sdz, gnz, sdDotG );
			const float32x4_t tSq = vfmaq_f32( vfmaq_f32( vmulq_f32( rtx, rtx ), rty, rty ), rtz, rtz );
			const uint32x4_t tOk = vcgtq_f32( tSq, vdupq_n_f32( 1.e-12f ) );
			const float32x4_t invT = neonRsqrt4( vbslq_f32( tOk, tSq, one ) );
			const float32x4_t tx = vbslq_f32( tOk, vmulq_f32( rtx, invT ), zero );
			const float32x4_t ty = vbslq_f32( tOk, vmulq_f32( rty, invT ), one );
			const float32x4_t tz = vbslq_f32( tOk, vmulq_f32( rtz, invT ), zero );

			const float32x4_t rDirX = vbslq_f32(
				mPerf, vfmaq_f32( vmulq_f32( gnx, vdupq_n_f32( 0.75f ) ), tx, vdupq_n_f32( 0.66f ) ), gnx );
			const float32x4_t rDirY = vbslq_f32(
				mPerf, vfmaq_f32( vmulq_f32( gny, vdupq_n_f32( 0.75f ) ), ty, vdupq_n_f32( 0.66f ) ), gny );
			const float32x4_t rDirZ = vbslq_f32(
				mPerf, vfmaq_f32( vmulq_f32( gnz, vdupq_n_f32( 0.75f ) ), tz, vdupq_n_f32( 0.66f ) ), gnz );
			const float32x4_t recMag = vmulq_f32( transImpNs, recScale );
			atkRecX = vbslq_f32( gHits, vmulq_f32( rDirX, recMag ), atkRecX );
			atkRecY = vbslq_f32( gHits, vmulq_f32( rDirY, recMag ), atkRecY );
			atkRecZ = vbslq_f32( gHits, vmulq_f32( rDirZ, recMag ), atkRecZ );

			float32x4_t impScale = vfmaq_f32( vdupq_n_f32( 0.68f ), perc, vdupq_n_f32( 0.18f ) );
			impScale = vbslq_f32( mBreak, vfmsq_f32( one, absRatio, vdupq_n_f32( 0.35f ) ), impScale );
			impScale = vbslq_f32( mGlance, vfmsq_f32( one, shedFrac, vdupq_n_f32( 0.75f ) ), impScale );
			impScale = vbslq_f32( mTimed,
								  vmulq_f32( vdupq_n_f32( 0.34f ),
											 vfmaq_f32( vdupq_n_f32( 0.55f ), perc, vdupq_n_f32( 0.45f ) ) ),
								  impScale );
			impScale = vbslq_f32(
				mPerf, vmulq_f32( vdupq_n_f32( 0.16f ), vaddq_f32( vdupq_n_f32( 0.35f ), perc ) ), impScale );
			transImpNs = vbslq_f32( gHits, vmulq_f32( transImpNs, impScale ), transImpNs );

			float32x4_t defPScale = one;
			defPScale = vbslq_f32( mBreak, vdupq_n_f32( 1.25f ), defPScale );
			defPScale = vbslq_f32( mGlance, vdupq_n_f32( 0.35f ), defPScale );
			defPScale = vbslq_f32( mTimed, vdupq_n_f32( 0.48f ), defPScale );
			defPScale = vbslq_f32( mPerf, vdupq_n_f32( 0.14f ), defPScale );
			const float32x4_t newDefP = vfmaq_f32( defPosture, demand, defPScale );
			defPosture = vbslq_f32( gHits, newDefP, defPosture );
			defBroken = vorrq_u32( mBreak, vandq_u32( mTimed, vcgtq_f32( newDefP, effCap ) ) );

			float32x4_t atkAdd = vmulq_f32( vmulq_f32( demand, zLev ), vdupq_n_f32( 0.22f ) );
			atkAdd = vbslq_f32( vorrq_u32( mBreak, mGlance ), zero, atkAdd );
			atkAdd = vbslq_f32(
				mTimed, vmulq_f32( vfmaq_f32( vdupq_n_f32( 16.f ), demand, vdupq_n_f32( 0.65f ) ), zLev ),
				atkAdd );
			atkAdd = vbslq_f32(
				mPerf, vmulq_f32( vfmaq_f32( vdupq_n_f32( 26.f ), demand, vdupq_n_f32( 0.95f ) ), zLev ),
				atkAdd );
			atkPosture = vbslq_f32( gHits, vaddq_f32( atkPosture, atkAdd ), atkPosture );

			float32x4_t ewAdd = vdupq_n_f32( 0.012f );
			ewAdd = vbslq_f32( mBreak, vdupq_n_f32( 0.016f ), ewAdd );
			ewAdd = vbslq_f32( mGlance, vdupq_n_f32( 0.010f ), ewAdd );
			ewAdd = vbslq_f32( mTimed, vdupq_n_f32( 0.008f ), ewAdd );
			ewAdd = vbslq_f32( mPerf, vdupq_n_f32( 0.004f ), ewAdd );
			wEdgeWear = vbslq_f32( gHits, vaddq_f32( wEdgeWear, ewAdd ), wEdgeWear );

			float32x4_t hBase = vdupq_n_f32( 0.25f );
			float32x4_t hSlope = vdupq_n_f32( 0.60f );
			hBase = vbslq_f32( mBreak, vdupq_n_f32( 0.55f ), hBase );
			hSlope = vbslq_f32( mBreak, vdupq_n_f32( 0.45f ), hSlope );
			hBase = vbslq_f32( mGlance, vdupq_n_f32( 0.20f ), hBase );
			hSlope = vbslq_f32( mGlance, vdupq_n_f32( 0.40f ), hSlope );
			hBase = vbslq_f32( mTimed, vdupq_n_f32( 0.25f ), hBase );
			hSlope = vbslq_f32( mTimed, vdupq_n_f32( 0.65f ), hSlope );
			hBase = vbslq_f32( mPerf, vdupq_n_f32( 0.15f ), hBase );
			hSlope = vbslq_f32( mPerf, vdupq_n_f32( 0.65f ), hSlope );
			wHarmAmp = vbslq_f32( gHits, neonClamp01( vfmaq_f32( hBase, perc, hSlope ) ), wHarmAmp );
		}
	}

	// Early-store finalized Stage 1 channels to keep NEON register pressure <= 18 (0 spills!)
	const float32x4_t recExag = vdupq_n_f32( u.style.recoilExaggeration );
	storeFCh( outF, stF, ChF::FBladeContactFraction, bladeContactFrac );
	storeFCh( outF, stF, ChF::FHandPercussionFactor, handPerc );
	storeFCh( outF, stF, ChF::FEnergyGuardDeflectWorkJ, eGuardJ );
	storeFCh( outF, stF, ChF::FAttackerPostureDamage, atkPosture );
	storeFCh( outF, stF, ChF::FAttackerRecoilX, atkRecX );
	storeFCh( outF, stF, ChF::FAttackerRecoilY, atkRecY );
	storeFCh( outF, stF, ChF::FAttackerRecoilZ, atkRecZ );
	storeFCh( outF, stF, ChF::FStylizedAttackerRecoilX, vmulq_f32( atkRecX, recExag ) );
	storeFCh( outF, stF, ChF::FStylizedAttackerRecoilY, vmulq_f32( atkRecY, recExag ) );
	storeFCh( outF, stF, ChF::FStylizedAttackerRecoilZ, vmulq_f32( atkRecZ, recExag ) );

	// Stage 2: Environmental Medium Disturbance (early-stored)
	uint32x4_t hasSurf = vdupq_n_u32( 0u );
	if ( u.hasMedium ) {
		hasSurf = vcgtq_f32( eInputJ, vdupq_n_f32( 1.5f ) );
		const float32x4_t coup =
			hasSweep ? vbslq_f32( isSweep, vdupq_n_f32( 0.28f ), vdupq_n_f32( 0.16f ) ) : vdupq_n_f32( 0.16f );
		const float32x4_t distEnJ = vbslq_f32( hasSurf, vmulq_f32( eInputJ, coup ), zero );
		const float32x4_t rawRad =
			vfmaq_f32( vdupq_n_f32( u.mediumBaseRadCm ), vsqrtq_f32( distEnJ ), vdupq_n_f32( 6.5f ) );
		storeFCh( outF, stF, ChF::FDisturbanceEnergyJ, distEnJ );
		storeFCh( outF, stF, ChF::FDisturbanceRadiusCm,
				  vbslq_f32( hasSurf, neonClamp( rawRad, 15.f, 240.f ), zero ) );
		store1ByteChannel4( outB, stB, ChB::BDisturbanceMedium,
							vbslq_u32( hasSurf, vdupq_n_u32( u.medium ), vdupq_n_u32( 0u ) ) );
	} else {
		storeFCh( outF, stF, ChF::FDisturbanceEnergyJ, zero );
		storeFCh( outF, stF, ChF::FDisturbanceRadiusCm, zero );
		store4BytesCh( outB, stB, ChB::BDisturbanceMedium, 0u );
	}
	store4ByteChannels4( outB, stB, ChB::BContactBladeZone, ChB::BDefenderGuardBrokenAfterTurn,
						 ChB::BWallReboundTriggered, ChB::BHasSurfaceDisturbance, bladeZone,
						 vshrq_n_u32( defBroken, 31 ), vshrq_n_u32( wallReb, 31 ), vshrq_n_u32( hasSurf, 31 ) );

	// Stage 3: Multi-Layer Armor Stack + Tissue Trauma
	float32x4_t ePlasticJ = zero, eCutJ = zero, ePadJ = zero;
	float32x4_t wear[4] = { zero, zero, zero, zero };
	uint32x4_t detachLimb = vdupq_n_u32( 0u );

	const uint32x4_t anyRem = vandq_u32( posEnergy, vcgtq_f32( remJ, vdupq_n_f32( 1.e-6f ) ) );
	uint32x4_t penetrated = vdupq_n_u32( 0xFFFFFFFFu );
	const float32x4_t edgeAlignSq = vmulq_f32( edgeAlignCos, edgeAlignCos );

	// 3A. Closed-form linear outer-armor pass for Blunt / Sweep (0 loop, exact subtraction closure!)
	if ( hasBluntSwp && u.outerMask != 0u ) {
		const uint32x4_t actBS = vbicq_u32( anyRem, isCutOrThrust );
		const float32x4_t remIn = vbslq_f32( actBS, remJ, zero );
		const float32x4_t bsEl = vmulq_f32( remIn, vdupq_n_f32( u.bluntElasticFrac ) );
		const float32x4_t bsPl = vmulq_f32( remIn, vdupq_n_f32( u.bluntPlasticFrac ) );
		const float32x4_t bsVb = vmulq_f32( remIn, vdupq_n_f32( u.bluntVibFrac ) );
		const float32x4_t bsPd = vmulq_f32( remIn, vdupq_n_f32( u.bluntPadFrac ) );
		eElasticJ = vaddq_f32( eElasticJ, bsEl );
		ePlasticJ = bsPl;
		eVibJ = vaddq_f32( eVibJ, bsVb );
		ePadJ = bsPd;
		for ( uint32_t m = u.outerMask; m; ) {
			const uint32_t li = uint32_t( std::countr_zero( m ) );
			m &= m - 1u;
			wear[li] = neonClamp01( vmulq_f32( remIn, vdupq_n_f32( u.layer[li].bluntWearScale ) ) );
		}
		const float32x4_t bsSpent = vaddq_f32( vaddq_f32( bsEl, bsPl ), vaddq_f32( bsVb, bsPd ) );
		remJ = vbslq_f32( actBS, vmaxq_f32( zero, vsubq_f32( remIn, bsSpent ) ), remJ );
		if ( !u.bluntPenetratesOuter )
			penetrated = vbicq_u32( penetrated, actBS );
	}

	// 3B. Branchless per-layer pass for Cut / Thrust ONLY
	if ( ( hasCut || hasThrust ) && u.outerMask != 0u ) {
		const uint32x4_t activeCT = vandq_u32( anyRem, isCutOrThrust );
		float32x4_t cutBaseDenom = one;
		float32x4_t cutLenM = zero;
		float32x4_t wHrd = zero;
		if ( hasCut ) {
			const float32x4_t xiSq = vmulq_f32( slicePush, slicePush );
			const float32x4_t sliceF =
				vaddq_f32( one, vmulq_f32( vmulq_f32( vdupq_n_f32( 1.35f ), xiSq ),
										   neonRecip4( vfmaq_f32( one, xiSq, vdupq_n_f32( 0.45f ) ) ) ) );
			cutBaseDenom =
				vmulq_f32( sliceF, vfmaq_f32( vdupq_n_f32( 0.20f ), edgeAlignSq, vdupq_n_f32( 0.80f ) ) );
			const float32x4_t areaM2 = vmaxq_f32(
				vdupq_n_f32( 1.e-6f ), vmulq_f32( vld1q_f32( hq.contactAreaCm2 ), vdupq_n_f32( 1.e-4f ) ) );
			cutLenM = neonClamp( vmulq_f32( vsqrtq_f32( areaM2 ), vdupq_n_f32( 2.4f ) ), 0.02f, 0.22f );
			wHrd = vld1q_f32( hq.weaponHardnessMPa );
		}
		float32x4_t tipDiamM = zero;
		float32x4_t wShp = zero;
		float32x4_t cEffSq = one;
		float32x4_t oneMinusCSq = zero;
		if ( hasThrust ) {
			tipDiamM = vld1q_f32( hq.weaponTipDiamM );
			if ( u.hasPlateGlacis ) {
				wShp = vld1q_f32( hq.weaponSharpness );
				const float32x4_t cEff = vmaxq_f32( cosInc, vdupq_n_f32( kCos1p48Rad ) );
				cEffSq = vmulq_f32( cEff, cEff );
				oneMinusCSq = vsubq_f32( one, cEffSq );
			}
		}

		for ( uint32_t m = u.outerMask; m; ) {
			const uint32_t li = uint32_t( std::countr_zero( m ) );
			m &= m - 1u;
			const auto& L = u.layer[li];
			const uint32x4_t active = vandq_u32( activeCT, vcgtq_f32( remJ, vdupq_n_f32( 1.e-6f ) ) );
			uint32x4_t stepActive = active;

			// 1. Oblique Thrust Glacis Deflection on Plate
			if ( L.glacisActive && hasThrust ) {
				const float32x4_t bite =
					vfmaq_f32( vdupq_n_f32( L.glacisBiteBase ), wShp, vdupq_n_f32( L.glacisBiteSharp ) );
				const uint32x4_t glacis =
					vandq_u32( vandq_u32( active, isThrust ),
							   vcgtq_f32( oneMinusCSq, vmulq_f32( vmulq_f32( bite, bite ), cEffSq ) ) );
				const float32x4_t rJ = vmulq_f32( remJ, vdupq_n_f32( L.glacisReflFrac ) );
				const float32x4_t left = vsubq_f32( remJ, rJ );
				const float32x4_t sJ = vmulq_f32( left, vdupq_n_f32( 0.60f ) );
				const float32x4_t vJ = vmulq_f32( left, vdupq_n_f32( 0.30f ) );
				defense =
					vbslq_u32( glacis, vdupq_n_u32( uint32_t( DefenseOutcome::GlancingDeflect ) ), defense );
				eElasticJ = vbslq_f32( glacis, vaddq_f32( eElasticJ, rJ ), eElasticJ );
				ePlasticJ = vbslq_f32( glacis, vaddq_f32( ePlasticJ, sJ ), ePlasticJ );
				eVibJ = vbslq_f32( glacis, vaddq_f32( eVibJ, vJ ), eVibJ );
				remJ = vbslq_f32( glacis, vsubq_f32( remJ, vaddq_f32( vaddq_f32( rJ, sJ ), vJ ) ), remJ );
				transImpNs = vbslq_f32( glacis, vmulq_f32( transImpNs, vdupq_n_f32( 0.28f ) ), transImpNs );
				wEdgeWear = vbslq_f32( glacis, vaddq_f32( wEdgeWear, vdupq_n_f32( 0.025f ) ), wEdgeWear );
				wear[li] = vbslq_f32( glacis, vaddq_f32( wear[li], vdupq_n_f32( 0.015f ) ), wear[li] );
				penetrated = vbicq_u32( penetrated, glacis );
				stepActive = vbicq_u32( active, glacis );
			}

			// 2. Elastic surface reflection
			const float32x4_t rFrac =
				hasCut ? vbslq_f32( isCut,
									neonClamp( vmulq_f32( vdupq_n_f32( L.restitution ),
														  vfmsq_f32( one, edgeAlignSq, vdupq_n_f32( 0.65f ) ) ),
											   0.f, 0.55f ),
									vdupq_n_f32( L.reflectFracNonCut ) )
					   : vdupq_n_f32( L.reflectFracNonCut );
			const float32x4_t rJ = vminq_f32( remJ, vmulq_f32( remJ, rFrac ) );
			eElasticJ = vbslq_f32( stepActive, vaddq_f32( eElasticJ, rJ ), eElasticJ );
			remJ = vbslq_f32( stepActive, vsubq_f32( remJ, rJ ), remJ );
			const uint32x4_t remAct = vandq_u32( stepActive, vcgtq_f32( remJ, vdupq_n_f32( 1.e-6f ) ) );

			if ( L.isMetal ) {
				if ( hasCut ) {
					const uint32x4_t actCut = vandq_u32( remAct, isCut );
					const float32x4_t hrdRatio =
						neonClamp( vmulq_f32( wHrd, vdupq_n_f32( L.invLayerYield ) ), 0.25f, 2.5f );
					const float32x4_t cutDenom =
						vmaxq_f32( vdupq_n_f32( 0.15f ), vmulq_f32( cutBaseDenom, hrdRatio ) );
					const float32x4_t cutDemandJ =
						vmulq_f32( vmulq_f32( cutLenM, vdupq_n_f32( L.cutNumScale ) ), neonRecip4( cutDenom ) );
					const float32x4_t absBud = vmulq_f32( remJ, vdupq_n_f32( L.cutAbsorbFrac ) );
					const float32x4_t plJ =
						vminq_f32( absBud, vmaxq_f32( vmulq_f32( absBud, vdupq_n_f32( 0.72f ) ),
													  vmulq_f32( cutDemandJ, vdupq_n_f32( 0.5f ) ) ) );
					const float32x4_t vJ = vmaxq_f32( zero, vsubq_f32( absBud, plJ ) );
					ePlasticJ = vbslq_f32( actCut, vaddq_f32( ePlasticJ, plJ ), ePlasticJ );
					eVibJ = vbslq_f32( actCut, vaddq_f32( eVibJ, vJ ), eVibJ );
					remJ = vbslq_f32( actCut, vsubq_f32( remJ, vaddq_f32( plJ, vJ ) ), remJ );
					const float32x4_t wAdd = neonClamp01( vmulq_f32(
						plJ, neonRecip4( vmaxq_f32( vdupq_n_f32( 80.f ),
													vmulq_f32( cutDemandJ, vdupq_n_f32( 2.5f ) ) ) ) ) );
					wear[li] = vbslq_f32( actCut, vaddq_f32( wear[li], wAdd ), wear[li] );
					wEdgeWear = vbslq_f32(
						actCut,
						vfmaq_f32( wEdgeWear, neonClamp01( vmulq_f32( plJ, vdupq_n_f32( 1.f / 60.f ) ) ),
								   vdupq_n_f32( L.cutEdgeWearScale ) ),
						wEdgeWear );
					wHarmAmp = vbslq_f32(
						actCut,
						vmaxq_f32( wHarmAmp, neonClamp01( vmulq_f32( vJ, vdupq_n_f32( 1.f / 35.f ) ) ) ),
						wHarmAmp );
					penetrated = vbicq_u32( penetrated, actCut );
				}
				if ( hasThrust ) {
					const uint32x4_t actThrust = vandq_u32( remAct, isThrust );
					if ( L.isPlate ) {
						const float32x4_t punchWorkJ = vmulq_f32( tipDiamM, vdupq_n_f32( L.punchScale ) );
						const uint32x4_t plateFail =
							vandq_u32( actThrust, vcltq_f32( tipPressMPa, vdupq_n_f32( L.plateYieldEff ) ) );
						const uint32x4_t thrustPerf = vbicq_u32( actThrust, plateFail );
						const float32x4_t dJ = vmulq_f32( remJ, vdupq_n_f32( 0.76f * 0.75f ) );
						const float32x4_t vJ = vmulq_f32( remJ, vdupq_n_f32( 0.76f * 0.25f ) );
						const float32x4_t spent = vminq_f32( remJ, punchWorkJ );
						const float32x4_t wNum = vbslq_f32( plateFail, dJ, spent );
						const float32x4_t wDen =
							vbslq_f32( plateFail, vmaxq_f32( vdupq_n_f32( 60.f ), punchWorkJ ),
									   vmaxq_f32( vdupq_n_f32( 12.f ), punchWorkJ ) );
						const float32x4_t wAdd = neonClamp01( vmulq_f32( wNum, neonRecip4( wDen ) ) );
						ePlasticJ = vbslq_f32( plateFail, vaddq_f32( ePlasticJ, dJ ), ePlasticJ );
						eVibJ = vbslq_f32( plateFail, vaddq_f32( eVibJ, vJ ), eVibJ );
						eCutJ = vbslq_f32( thrustPerf, vaddq_f32( eCutJ, spent ), eCutJ );
						remJ = vbslq_f32( actThrust,
										  vsubq_f32( remJ, vbslq_f32( plateFail, vaddq_f32( dJ, vJ ), spent ) ),
										  remJ );
						wear[li] = vbslq_f32( actThrust, vaddq_f32( wear[li], wAdd ), wear[li] );
						wEdgeWear = vbslq_f32(
							plateFail,
							vfmaq_f32( wEdgeWear, neonClamp01( vmulq_f32( dJ, vdupq_n_f32( 1.f / 50.f ) ) ),
									   vdupq_n_f32( 0.020f ) ),
							wEdgeWear );
						const uint32x4_t lowPerf =
							vcltq_f32( spent, vmulq_f32( punchWorkJ, vdupq_n_f32( 0.90f ) ) );
						const uint32x4_t stopped = vorrq_u32( plateFail, vandq_u32( thrustPerf, lowPerf ) );
						penetrated = vbicq_u32( penetrated, stopped );
					} else {
						const float32x4_t effW = vmulq_f32( tipDiamM, vdupq_n_f32( L.mailPunchScale ) );
						const float32x4_t spent = vminq_f32( remJ, effW );
						eCutJ = vbslq_f32( actThrust, vaddq_f32( eCutJ, spent ), eCutJ );
						remJ = vbslq_f32( actThrust, vsubq_f32( remJ, spent ), remJ );
						wear[li] = vbslq_f32(
							actThrust,
							vaddq_f32( wear[li],
									   neonClamp01( vmulq_f32(
										   spent, neonRecip4( vmaxq_f32( vdupq_n_f32( 12.f ), effW ) ) ) ) ),
							wear[li] );
						const uint32x4_t stopped =
							vandq_u32( actThrust, vcltq_f32( spent, vmulq_f32( effW, vdupq_n_f32( 0.90f ) ) ) );
						penetrated = vbicq_u32( penetrated, stopped );
					}
				}
			} else {
				// Unified OuterCoat / Padding Cut + Thrust block (single reciprocal!)
				float32x4_t cutDemandJ = zero;
				if ( hasCut ) {
					const float32x4_t hrdRatio =
						neonClamp( vmulq_f32( wHrd, vdupq_n_f32( L.invLayerYield ) ), 0.25f, 2.5f );
					const float32x4_t cutDenom =
						vmaxq_f32( vdupq_n_f32( 0.15f ), vmulq_f32( cutBaseDenom, hrdRatio ) );
					cutDemandJ =
						vmulq_f32( vmulq_f32( cutLenM, vdupq_n_f32( L.cutNumScale ) ), neonRecip4( cutDenom ) );
				}
				const float32x4_t punchWorkJ =
					hasThrust ? vmulq_f32( tipDiamM, vdupq_n_f32( L.punchScale ) ) : zero;
				const float32x4_t demand =
					hasCut ? ( hasThrust ? vbslq_f32( isCut, cutDemandJ, punchWorkJ ) : cutDemandJ )
						   : punchWorkJ;
				const float32x4_t minW =
					hasCut ? ( hasThrust ? vbslq_f32( isCut, vdupq_n_f32( 10.f ), vdupq_n_f32( 12.f ) )
										 : vdupq_n_f32( 10.f ) )
						   : vdupq_n_f32( 12.f );
				const float32x4_t stopK =
					hasCut ? ( hasThrust ? vbslq_f32( isCut, vdupq_n_f32( 0.92f ), vdupq_n_f32( 0.90f ) )
										 : vdupq_n_f32( 0.92f ) )
						   : vdupq_n_f32( 0.90f );
				const float32x4_t spent = vminq_f32( remJ, demand );
				eCutJ = vbslq_f32( remAct, vaddq_f32( eCutJ, spent ), eCutJ );
				remJ = vbslq_f32( remAct, vsubq_f32( remJ, spent ), remJ );
				wear[li] = vbslq_f32(
					remAct,
					vaddq_f32( wear[li],
							   neonClamp01( vmulq_f32( spent, neonRecip4( vmaxq_f32( minW, demand ) ) ) ) ),
					wear[li] );
				const uint32x4_t stopped = vandq_u32( remAct, vcltq_f32( spent, vmulq_f32( demand, stopK ) ) );
				penetrated = vbicq_u32( penetrated, stopped );
			}
		}
	}

	// 3C. Inner Layer [4]: Anatomical Tissue & Bone Trauma
	uint32x4_t headOrNeck = vdupq_n_u32( 0u );
	float32x4_t eTissueJ, physDmg, limbDis, bleedRate;
	{
		const uint32x4_t hasTissue = vandq_u32( posEnergy, vcgtq_f32( remJ, vdupq_n_f32( 1.e-6f ) ) );
		const float32x4_t ctFrac = vbslq_f32( penetrated, vdupq_n_f32( 0.82f ), vdupq_n_f32( 0.48f ) );
		const float32x4_t bsFrac =
			hasSweep ? vbslq_f32( isSweep, vdupq_n_f32( 0.35f ), vdupq_n_f32( 0.58f ) ) : vdupq_n_f32( 0.58f );
		const float32x4_t capFrac = vbslq_f32( isCutOrThrust, ctFrac, bsFrac );
		const float32x4_t tJ = vbslq_f32( hasTissue, vminq_f32( remJ, vmulq_f32( remJ, capFrac ) ), zero );
		eTissueJ = tJ;
		remJ = vsubq_f32( remJ, tJ );

		const uint32x4_t openLac = vandq_u32( isCutOrThrust, penetrated );
		const float32x4_t lacF =
			vbslq_f32( openLac,
					   vmulq_f32( vdupq_n_f32( 1.30f ),
								  vfmaq_f32( vdupq_n_f32( 0.35f ), edgeAlignSq, vdupq_n_f32( 0.65f ) ) ),
					   vdupq_n_f32( 0.90f ) );

		if ( __builtin_expect( hz4 == 0x02020202u, 1 ) ) {
			const float32x4_t torsoVuln = vdupq_n_f32( u.hitZoneVulnerabilityLut[2] );
			physDmg = vmulq_f32( vmulq_f32( tJ, lacF ), torsoVuln );
			const uint32x4_t bleeds =
				vandq_u32( vandq_u32( hasTissue, openLac ), vcgtq_f32( tJ, vdupq_n_f32( 6.f ) ) );
			bleedRate = vbslq_f32(
				bleeds,
				vmulq_f32( vmulq_f32( vsubq_f32( tJ, vdupq_n_f32( 6.f ) ), vdupq_n_f32( 0.025f ) ), torsoVuln ),
				zero );
			const float32x4_t rawDis = neonClamp01( vmulq_f32( tJ, vdupq_n_f32( u.invBoneYield ) ) );
			limbDis = vbslq_f32( hasTissue, vmulq_f32( rawDis, vdupq_n_f32( 0.45f ) ), zero );
		} else {
			const uint32_t h0 = hz4 & 0xFFu;
			const uint32_t h1 = ( hz4 >> 8 ) & 0xFFu;
			const uint32_t h2 = ( hz4 >> 16 ) & 0xFFu;
			const uint32_t h3 = hz4 >> 24;
			const uint32x4_t hzU32 = { h0, h1, h2, h3 };
			auto zVulnLookup = [&]( uint32_t h ) noexcept -> float {
				return h < u.hitZoneVulnerabilityLut.size() ? u.hitZoneVulnerabilityLut[h] : 1.0f;
			};
			auto detLookup = [&]( uint32_t h ) noexcept -> float {
				return h < u.zoneDetachmentThresholdJLut.size() ? u.zoneDetachmentThresholdJLut[h] : 1.e9f;
			};
			const float32x4_t zVuln = { zVulnLookup( h0 ), zVulnLookup( h1 ), zVulnLookup( h2 ),
										zVulnLookup( h3 ) };
			physDmg = vmulq_f32( vmulq_f32( tJ, lacF ), zVuln );
			const uint32x4_t bleeds =
				vandq_u32( vandq_u32( hasTissue, openLac ), vcgtq_f32( tJ, vdupq_n_f32( 6.f ) ) );
			bleedRate = vbslq_f32(
				bleeds,
				vmulq_f32( vmulq_f32( vsubq_f32( tJ, vdupq_n_f32( 6.f ) ), vdupq_n_f32( 0.025f ) ), zVuln ),
				zero );
			const uint32x4_t isTorso = vceqq_u32( hzU32, vdupq_n_u32( uint32_t( HitZone::Torso ) ) );
			const float32x4_t disScale = vbslq_f32( isTorso, vdupq_n_f32( 0.45f ), one );
			limbDis = vbslq_f32(
				hasTissue, vmulq_f32( neonClamp01( vmulq_f32( tJ, vdupq_n_f32( u.invBoneYield ) ) ), disScale ),
				zero );
			const uint32x4_t severable = {
				isSeverableZone( static_cast<HitZone>( h0 ) ) ? 0xFFFFFFFFu : 0u,
				isSeverableZone( static_cast<HitZone>( h1 ) ) ? 0xFFFFFFFFu : 0u,
				isSeverableZone( static_cast<HitZone>( h2 ) ) ? 0xFFFFFFFFu : 0u,
				isSeverableZone( static_cast<HitZone>( h3 ) ) ? 0xFFFFFFFFu : 0u,
			};
			const float32x4_t detThresh = { detLookup( h0 ), detLookup( h1 ), detLookup( h2 ),
											detLookup( h3 ) };
			detachLimb = vandq_u32( vandq_u32( hasTissue, vandq_u32( severable, penetrated ) ),
									vandq_u32( vorrq_u32( isCut, isBlunt ), vcgeq_f32( tJ, detThresh ) ) );
			headOrNeck = vorrq_u32( vceqq_u32( hzU32, vdupq_n_u32( uint32_t( HitZone::Head ) ) ),
									vceqq_u32( hzU32, vdupq_n_u32( uint32_t( HitZone::Neck ) ) ) );
		}
	}

	// Fold Stage 3 posture contribution early & store all finalized Stage 3 channels!
	defPosture =
		vfmaq_f32( vfmaq_f32( defPosture, eTissueJ, vdupq_n_f32( 0.22f ) ), ePadJ, vdupq_n_f32( 0.08f ) );
	storeFCh( outF, stF, ChF::FEnergyElasticReflectedJ, eElasticJ );
	storeFCh( outF, stF, ChF::FEnergyPlasticArmorJ, ePlasticJ );
	storeFCh( outF, stF, ChF::FEnergyCutWorkJ, eCutJ );
	storeFCh( outF, stF, ChF::FEnergyPaddingDampedJ, ePadJ );
	storeFCh( outF, stF, ChF::FEnergyTissueTraumaJ, eTissueJ );
	storeFCh( outF, stF, ChF::FEnergyWeaponVibrationJ, eVibJ );
	storeFCh( outF, stF, ChF::FArmorWear0, wear[0] );
	storeFCh( outF, stF, ChF::FArmorWear1, wear[1] );
	storeFCh( outF, stF, ChF::FArmorWear2, wear[2] );
	storeFCh( outF, stF, ChF::FArmorWear3, wear[3] );
	storeFCh( outF, stF, ChF::FArmorWear4, zero );
	storeFCh( outF, stF, ChF::FLimbDisabilityDelta, limbDis );
	storeFCh( outF, stF, ChF::FBleedRatePerSec, bleedRate );
	storeFCh( outF, stF, ChF::FThermalLoadC, zero );
	storeFCh( outF, stF, ChF::FAcousticStunSec, zero );
	storeFCh( outF, stF, ChF::FWeaponEdgeWearDelta, wEdgeWear );
	storeFCh( outF, stF, ChF::FWeaponHarmonicAmp, wHarmAmp );

	// Stage 4: Branchless Combatant Biomechanics + Energy Closure + Stylization
	const float32x4_t rawIx = vfmsq_f32( vmulq_f32( sdx, vdupq_n_f32( 0.72f ) ), nx, vdupq_n_f32( 0.28f ) );
	const float32x4_t rawIy = vfmsq_f32( vmulq_f32( sdy, vdupq_n_f32( 0.72f ) ), ny, vdupq_n_f32( 0.28f ) );
	const float32x4_t rawIz = vfmsq_f32( vmulq_f32( sdz, vdupq_n_f32( 0.72f ) ), nz, vdupq_n_f32( 0.28f ) );
	const float32x4_t iLenSq = vfmaq_f32( vfmaq_f32( vmulq_f32( rawIx, rawIx ), rawIy, rawIy ), rawIz, rawIz );
	const uint32x4_t iValid = vcgtq_f32( iLenSq, vdupq_n_f32( 1.e-12f ) );
	const float32x4_t invILen = neonRsqrt4( vbslq_f32( iValid, iLenSq, one ) );
	const float32x4_t impDirX = vbslq_f32( iValid, vmulq_f32( rawIx, invILen ), vnegq_f32( nx ) );
	const float32x4_t impDirY = vbslq_f32( iValid, vmulq_f32( rawIy, invILen ), vnegq_f32( ny ) );
	const float32x4_t impDirZ = vbslq_f32( iValid, vmulq_f32( rawIz, invILen ), vnegq_f32( nz ) );
	float32x4_t defImpX = vmulq_f32( impDirX, transImpNs );
	float32x4_t defImpY = vmulq_f32( impDirY, transImpNs );
	float32x4_t defImpZ = vmulq_f32( impDirZ, transImpNs );

	const float32x4_t horizSq = vfmaq_f32( vmulq_f32( defImpX, defImpX ), defImpY, defImpY );
	const float32x4_t horizMag = vsqrtq_f32( horizSq );
	const float32x4_t downForce = vmaxq_f32( zero, vmulq_f32( vnegq_f32( defImpZ ), invDur ) );
	const float32x4_t normalLoadN = vaddq_f32( vdupq_n_f32( u.baseGravityLoadN ), downForce );
	const float32x4_t maxStaticNs =
		vmulq_f32( vmulq_f32( vdupq_n_f32( u.muFoot ), normalLoadN ),
				   vmaxq_f32( vdupq_n_f32( 0.025f ), vmulq_f32( dur, vdupq_n_f32( 4.f ) ) ) );

	uint32x4_t lostFoot;
	float32x4_t slipCm;
	if ( u.isAirborne ) {
		lostFoot = vdupq_n_u32( 0xFFFFFFFFu );
		slipCm = vmulq_f32( horizMag, vdupq_n_f32( u.invDefenderMass * 35.f ) );
	} else {
		const uint32x4_t slipped =
			vandq_u32( vcgtq_f32( horizMag, maxStaticNs ), vcgtq_f32( horizMag, vdupq_n_f32( 1.e-3f ) ) );
		lostFoot = slipped;
		const float32x4_t excessNs = vmaxq_f32( zero, vsubq_f32( horizMag, maxStaticNs ) );
		const float32x4_t slipVel = vmulq_f32( excessNs, vdupq_n_f32( u.invDefenderMass ) );
		const float32x4_t rawSlip = vminq_f32(
			vdupq_n_f32( 260.f ), vmulq_f32( vmulq_f32( slipVel, slipVel ), vdupq_n_f32( u.inv2Decel100 ) ) );
		slipCm = vbslq_f32( slipped, rawSlip, zero );
		defPosture = vbslq_f32( slipped, vfmaq_f32( defPosture, excessNs, vdupq_n_f32( u.slipPostureScale ) ),
								defPosture );
	}

	if ( hasSweep ) {
		const uint32x4_t sweepActive = vandq_u32( isSweep, vcgtq_f32( transImpNs, zero ) );
		const float32x4_t heightM = vmulq_f32( vld1q_f32( hq.impactHeightCm ), vdupq_n_f32( 0.01f ) );
		const float32x4_t leverM = vmaxq_f32( vdupq_n_f32( 0.12f ), heightM );
		const float32x4_t swDur = vmaxq_f32( vdupq_n_f32( 0.015f ), vmulq_f32( dur, vdupq_n_f32( 3.f ) ) );
		const float32x4_t sweepTorque = vmulq_f32( vmulq_f32( horizMag, neonRecip4( swDur ) ), leverM );
		const uint32x4_t swept =
			vandq_u32( sweepActive, vcgtq_f32( sweepTorque, vdupq_n_f32( u.restoringTorqueNm ) ) );
		lostFoot = vorrq_u32( lostFoot, swept );
		const float32x4_t ratio =
			vminq_f32( vdupq_n_f32( 4.f ), vmulq_f32( sweepTorque, vdupq_n_f32( u.invRestoringTorque ) ) );
		defPosture = vbslq_f32( swept, vfmaq_f32( defPosture, ratio, vdupq_n_f32( 18.f ) ), defPosture );
	}

	const float32x4_t rawRecoilKe =
		vmulq_f32( vmulq_f32( transImpNs, transImpNs ), vdupq_n_f32( u.inv2DefenderMass ) );
	const float32x4_t recoilBudget = vminq_f32( remJ, rawRecoilKe );
	float32x4_t eCrushJ = zero;
	float32x4_t eRecoilJ = recoilBudget;
	uint32x4_t corneredMask = vdupq_n_u32( 0u );
	if ( __builtin_expect( u.hasBackWall, 0 ) ) {
		const uint32x4_t pushEnough = vcgtq_f32( horizMag, vdupq_n_f32( 1.5f ) );
		const float32x4_t invH = neonRsqrt4( vmaxq_f32( horizSq, vdupq_n_f32( 1.e-12f ) ) );
		const float32x4_t intoBack =
			vnegq_f32( vfmaq_f32( vmulq_f32( vmulq_f32( defImpX, invH ), vdupq_n_f32( u.backWallN.x ) ),
								  vmulq_f32( defImpY, invH ), vdupq_n_f32( u.backWallN.y ) ) );
		corneredMask = vandq_u32( pushEnough, vcgtq_f32( intoBack, vdupq_n_f32( 0.35f ) ) );
		const float32x4_t crushShare = neonClamp01( vmulq_f32( vdupq_n_f32( u.backWallDistTerm ), intoBack ) );
		const float32x4_t crushJ = vmulq_f32( recoilBudget, crushShare );
		eCrushJ = vbslq_f32( corneredMask, crushJ, zero );
		eRecoilJ = vsubq_f32( recoilBudget, eCrushJ );
		const float32x4_t addDmg = vfmaq_f32( vmulq_f32( crushJ, vdupq_n_f32( 1.15f ) ),
											  vmulq_f32( horizMag, crushShare ), vdupq_n_f32( 0.35f ) );
		const float32x4_t addPos =
			vfmaq_f32( vmulq_f32( crushShare, vdupq_n_f32( 20.f ) ), crushJ, vdupq_n_f32( 0.55f ) );
		physDmg = vbslq_f32( corneredMask, vaddq_f32( physDmg, addDmg ), physDmg );
		defPosture = vbslq_f32( corneredMask, vaddq_f32( defPosture, addPos ), defPosture );
		const float32x4_t wnX = vdupq_n_f32( u.backWallN.x );
		const float32x4_t wnY = vdupq_n_f32( u.backWallN.y );
		const float32x4_t wnZ = vdupq_n_f32( u.backWallN.z );
		const float32x4_t dotW =
			vminq_f32( zero, vfmaq_f32( vfmaq_f32( vmulq_f32( defImpX, wnX ), defImpY, wnY ), defImpZ, wnZ ) );
		defImpX = vbslq_f32( corneredMask, vfmsq_f32( defImpX, wnX, dotW ), defImpX );
		defImpY = vbslq_f32( corneredMask, vfmsq_f32( defImpY, wnY, dotW ), defImpY );
		defImpZ = vbslq_f32( corneredMask, vfmsq_f32( defImpZ, wnZ, dotW ), defImpZ );
	}
	const float32x4_t eResidJ = vmaxq_f32( zero, vsubq_f32( remJ, recoilBudget ) );
	if ( u.globalDamageScale != 1.0f )
		physDmg = vmulq_f32( physDmg, vdupq_n_f32( u.globalDamageScale ) );
	const uint32x4_t fatalMask = vorrq_u32( vcgeq_f32( physDmg, vdupq_n_f32( u.lethalTraumaThreshold ) ),
											vandq_u32( detachLimb, headOrNeck ) );

	// Artist Stylization Mapping
	const float32x4_t energyNorm = neonClamp01( vmulq_f32( eInputJ, vdupq_n_f32( 1.f / 160.f ) ) );
	const uint32x4_t isPerf = vceqq_u32( defense, vdupq_n_u32( uint32_t( DefenseOutcome::PerfectDeflect ) ) );
	const uint32x4_t isTimed = vceqq_u32( defense, vdupq_n_u32( uint32_t( DefenseOutcome::TimedParry ) ) );
	const uint32x4_t isBreak = vceqq_u32( defense, vdupq_n_u32( uint32_t( DefenseOutcome::GuardBreak ) ) );
	const uint32x4_t isUnblk = vceqq_u32( defense, vdupq_n_u32( uint32_t( DefenseOutcome::Unblocked ) ) );

	float32x4_t baseHitstop = vfmaq_f32( vdupq_n_f32( 0.010f ), energyNorm, vdupq_n_f32( 0.036f ) );
	baseHitstop = vbslq_f32( vcleq_f32( eInputJ, zero ), zero, baseHitstop );
	baseHitstop = vbslq_f32( isBreak, vfmaq_f32( vdupq_n_f32( 0.045f ), energyNorm, vdupq_n_f32( 0.025f ) ),
							 baseHitstop );
	baseHitstop =
		vbslq_f32( isPerf, vfmaq_f32( vdupq_n_f32( 0.038f ), energyNorm, vdupq_n_f32( 0.020f ) ), baseHitstop );
	const float32x4_t hitstopSec = vmulq_f32( baseHitstop, vdupq_n_f32( u.style.hitstopScale ) );

	const float32x4_t impExag = vdupq_n_f32( u.style.impulseExaggeration );
	const uint32x4_t metalClash = vmvnq_u32( vorrq_u32( isUnblk, isBreak ) );
	const float32x4_t sparkScale =
		vmulq_f32( vbslq_f32( isPerf, one, vdupq_n_f32( 0.55f ) ),
				   vfmaq_f32( vdupq_n_f32( 0.35f ), energyNorm, vdupq_n_f32( 0.65f ) ) );
	const float32x4_t parrySpark =
		vmulq_f32( vbslq_f32( metalClash, sparkScale, zero ), vdupq_n_f32( u.style.parrySparkYield ) );

	float32x4_t baseShockR =
		vbslq_f32( isTimed, vfmaq_f32( vdupq_n_f32( 28.f ), energyNorm, vdupq_n_f32( 22.f ) ), zero );
	baseShockR =
		vbslq_f32( isPerf, vfmaq_f32( vdupq_n_f32( 55.f ), energyNorm, vdupq_n_f32( 45.f ) ), baseShockR );
	const float32x4_t parryShockR = vmulq_f32( baseShockR, vdupq_n_f32( u.style.parryArcShockwave ) );

	const float32x4_t staggerMult =
		vmulq_f32( vbslq_f32( vorrq_u32( lostFoot, isBreak ), vdupq_n_f32( 1.25f ), one ),
				   vdupq_n_f32( u.style.staggerArcScale ) );
	const float32x4_t rawCam = vaddq_f32( vaddq_f32( vmulq_f32( energyNorm, vdupq_n_f32( 0.18f ) ),
													 vbslq_f32( isPerf, vdupq_n_f32( 0.25f ), zero ) ),
										  vbslq_f32( corneredMask, vdupq_n_f32( 0.30f ), zero ) );
	const float32x4_t camShake = neonClamp01( vmulq_f32( rawCam, vdupq_n_f32( u.style.cameraShakeScale ) ) );

	// Final Stage 4 stores
	store4ByteChannels4( outB, stB, ChB::BDefense, ChB::BLostFooting, ChB::BCorneredCrushTriggered,
						 ChB::BShouldDetachLimb, defense, vshrq_n_u32( lostFoot, 31 ),
						 vshrq_n_u32( corneredMask, 31 ), vshrq_n_u32( detachLimb, 31 ) );
	store1ByteChannel4( outB, stB, ChB::BFatalTrauma, vshrq_n_u32( fatalMask, 31 ) );

	storeFCh( outF, stF, ChF::FEnergyRecoilKineticJ, eRecoilJ );
	storeFCh( outF, stF, ChF::FEnergyEnvironmentalCrushJ, eCrushJ );
	storeFCh( outF, stF, ChF::FEnergyResidualUnassignedJ, eResidJ );
	storeFCh( outF, stF, ChF::FPhysicalDamage, physDmg );
	storeFCh( outF, stF, ChF::FDefenderPostureDamage, defPosture );
	storeFCh( outF, stF, ChF::FDefenderImpulseX, defImpX );
	storeFCh( outF, stF, ChF::FDefenderImpulseY, defImpY );
	storeFCh( outF, stF, ChF::FDefenderImpulseZ, defImpZ );
	storeFCh( outF, stF, ChF::FSlipDistanceCm, slipCm );
	storeFCh( outF, stF, ChF::FHitstopSeconds, hitstopSec );
	storeFCh( outF, stF, ChF::FStylizedKnockbackX, vmulq_f32( defImpX, impExag ) );
	storeFCh( outF, stF, ChF::FStylizedKnockbackY, vmulq_f32( defImpY, impExag ) );
	storeFCh( outF, stF, ChF::FStylizedKnockbackZ, vmulq_f32( defImpZ, impExag ) );
	storeFCh( outF, stF, ChF::FParrySparkIntensity, parrySpark );
	storeFCh( outF, stF, ChF::FParryShockwaveRadiusCm, parryShockR );
	storeFCh( outF, stF, ChF::FStaggerArcMultiplier, staggerMult );
	storeFCh( outF, stF, ChF::FCameraShakeIntensity, camShake );
}

// 4-Wide Branchless Spill-Free Contiguous Non-Mechanical Kernel (Shockwave / Thermal / Cryo / Acoustic)
inline void evalNonMechQuad4( const StrikeBatchSoA& strikes, const GuardBatchSoA& guards,
							  const ArmorTissueStack& armor, const EnvironmentContactContext& env,
							  const BatchUniforms& u, float defenderMassKg, float baseOfSupportRadiusM,
							  float lethalTraumaThreshold, uint32_t baseIdx, uint32_t m4,
							  StrikeResultBatchSoA& out ) noexcept {
	uint32_t v4 = 0u;
	std::memcpy( &v4, strikes.preValid.data() + baseIdx, 4u );
	if ( __builtin_expect( v4 != 0x01010101u, 0 ) ) {
		resolveStrikeRangeScalar( strikes, guards, armor, env, u.style, defenderMassKg, baseOfSupportRadiusM,
								  lethalTraumaThreshold, baseIdx, baseIdx + 4u, out, u.cfg );
		return;
	}

	using ChB = StrikeResultBatchSoA::ByteCh;
	using ChF = StrikeResultBatchSoA::FloatCh;
	float* const outF = out.floatArena.data() + baseIdx;
	uint8_t* const outB = out.byteArena.data() + baseIdx;
	const size_t stF = out.floatStride;
	const size_t stB = out.byteStride;

	uint32_t hz4 = 0u;
	std::memcpy( &hz4, strikes.hitZone.data() + baseIdx, 4u );

	// Write all 9 compile-time-constant byte channels in GPRs immediately!
	store4BytesCh( outB, stB, ChB::BValid, 0x01010101u );
	store4BytesCh( outB, stB, ChB::BErrorCode, 0u );
	store4BytesCh( outB, stB, ChB::BDefense, 0u );					 // DefenseOutcome::Unblocked
	store4BytesCh( outB, stB, ChB::BContactBladeZone, 0x02020202u ); // BladeZone::CenterOfPercussion
	store4BytesCh( outB, stB, ChB::BModality, m4 );
	store4BytesCh( outB, stB, ChB::BHitZone, hz4 );
	store4BytesCh( outB, stB, ChB::BDefenderGuardBrokenAfterTurn, 0u );
	store4BytesCh( outB, stB, ChB::BWallReboundTriggered, 0u );
	store4BytesCh( outB, stB, ChB::BShouldDetachLimb, 0u );

	const uint32_t lo4 = m4 & 0x03030303u;
	const bool hasShock = ( ( ( lo4 - 0x01010101u ) & ~lo4 & 0x80808080u ) != 0u );
	const uint32_t x1 = lo4 ^ 0x01010101u;
	const bool hasTherm = ( ( ( x1 - 0x01010101u ) & ~x1 & 0x80808080u ) != 0u );
	const uint32_t x2 = lo4 ^ 0x02020202u;
	const bool hasCryo = ( ( ( x2 - 0x01010101u ) & ~x2 & 0x80808080u ) != 0u );
	const bool hasAcous = ( ( ( lo4 & ( lo4 >> 1 ) ) & 0x01010101u ) != 0u );

	const uint32_t qIdx = baseIdx >> 2;
	const auto& hq = strikes.hotQuads[qIdx];
	const auto& fq = strikes.fieldQuads[qIdx];
	const float32x4_t zero = vdupq_n_f32( 0.f );
	const float32x4_t one = vdupq_n_f32( 1.f );
	const uint32x4_t modU32 = unpack4U8ToU32( m4 );
	const uint32x4_t isShock = vceqq_u32( modU32, vdupq_n_u32( uint32_t( HitModality::Shockwave ) ) );
	const uint32x4_t isTherm = vceqq_u32( modU32, vdupq_n_u32( uint32_t( HitModality::Thermal ) ) );
	const uint32x4_t isCryo = vceqq_u32( modU32, vdupq_n_u32( uint32_t( HitModality::Cryo ) ) );
	const uint32x4_t isAcous = vceqq_u32( modU32, vdupq_n_u32( uint32_t( HitModality::Acoustic ) ) );

	// Write all 18 constant float channels immediately!
	storeFCh( outF, stF, ChF::FBladeContactFraction, vdupq_n_f32( 0.65f ) );
	storeFCh( outF, stF, ChF::FEdgeAlignmentCos, one );
	storeFCh( outF, stF, ChF::FSlicePushRatio, zero );
	storeFCh( outF, stF, ChF::FTipPressureMPa, zero );
	storeFCh( outF, stF, ChF::FHandPercussionFactor, zero );
	storeFCh( outF, stF, ChF::FEnergyGuardDeflectWorkJ, zero );
	storeFCh( outF, stF, ChF::FEnergyCutWorkJ, zero );
	storeFCh( outF, stF, ChF::FArmorWear4, zero );
	storeFCh( outF, stF, ChF::FBleedRatePerSec, zero );
	storeFCh( outF, stF, ChF::FWeaponEdgeWearDelta, zero );
	storeFCh( outF, stF, ChF::FWeaponHarmonicAmp, zero );
	storeFCh( outF, stF, ChF::FAttackerPostureDamage, zero );
	storeFCh( outF, stF, ChF::FAttackerRecoilX, zero );
	storeFCh( outF, stF, ChF::FAttackerRecoilY, zero );
	storeFCh( outF, stF, ChF::FAttackerRecoilZ, zero );
	storeFCh( outF, stF, ChF::FStylizedAttackerRecoilX, zero );
	storeFCh( outF, stF, ChF::FStylizedAttackerRecoilY, zero );
	storeFCh( outF, stF, ChF::FStylizedAttackerRecoilZ, zero );
	storeFCh( outF, stF, ChF::FParrySparkIntensity, zero );

	// Stage 0: Incident Kinematics
	const float32x4_t nxIn = vld1q_f32( hq.normalX );
	const float32x4_t nyIn = vld1q_f32( hq.normalY );
	const float32x4_t nzIn = vld1q_f32( hq.normalZ );
	const float32x4_t vxIn = vld1q_f32( hq.velX );
	const float32x4_t vyIn = vld1q_f32( hq.velY );
	const float32x4_t vzIn = vld1q_f32( hq.velZ );
	const float32x4_t dur = vld1q_f32( hq.contactDurationSec );
	const float32x4_t areaM2 =
		vmaxq_f32( vdupq_n_f32( 1.e-6f ), vmulq_f32( vld1q_f32( hq.contactAreaCm2 ), vdupq_n_f32( 1.e-4f ) ) );
	const float32x4_t expJ = vld1q_f32( hq.explicitEnergyJ );

	const float32x4_t nLenSq = vfmaq_f32( vfmaq_f32( vmulq_f32( nxIn, nxIn ), nyIn, nyIn ), nzIn, nzIn );
	const float32x4_t invNLen = neonRsqrt4( nLenSq );
	const float32x4_t nx = vmulq_f32( nxIn, invNLen );
	const float32x4_t ny = vmulq_f32( nyIn, invNLen );
	const float32x4_t nz = vmulq_f32( nzIn, invNLen );

	const float32x4_t vLenSq = vfmaq_f32( vfmaq_f32( vmulq_f32( vxIn, vxIn ), vyIn, vyIn ), vzIn, vzIn );
	const uint32x4_t hasSpeed = vcgtq_f32( vLenSq, vdupq_n_f32( 1.e-10f ) );
	const float32x4_t invSpeed = vbslq_f32( hasSpeed, neonRsqrt4( vbslq_f32( hasSpeed, vLenSq, one ) ), zero );
	const float32x4_t sdx = vbslq_f32( hasSpeed, vmulq_f32( vxIn, invSpeed ), vnegq_f32( nx ) );
	const float32x4_t sdy = vbslq_f32( hasSpeed, vmulq_f32( vyIn, invSpeed ), vnegq_f32( ny ) );
	const float32x4_t sdz = vbslq_f32( hasSpeed, vmulq_f32( vzIn, invSpeed ), vnegq_f32( nz ) );
	const float32x4_t vDotNegN =
		vnegq_f32( vfmaq_f32( vfmaq_f32( vmulq_f32( vxIn, nx ), vyIn, ny ), vzIn, nz ) );
	const float32x4_t cosInc = vbslq_f32( hasSpeed, neonClamp01( vmulq_f32( vDotNegN, invSpeed ) ), one );
	storeFCh( outF, stF, ChF::FIncidentAngleRad, neonAcos01_4( cosInc ) );

	// Modality-specific Incident Energy & Impulse
	float32x4_t derivedJ = zero;
	float32x4_t transImpNs = zero;
	float32x4_t blastP = zero;
	float32x4_t acousP = zero;

	if ( hasTherm || hasCryo ) {
		const float32x4_t flux = vld1q_f32( fq.thermalFluxWm2 );
		derivedJ = vmulq_f32( vmulq_f32( flux, areaM2 ), dur );
	}
	if ( hasShock ) {
		blastP = vld1q_f32( fq.blastOverpressurePa );
		const float32x4_t tPlus = vld1q_f32( fq.blastPositivePhaseSec );
		const float32x4_t bRaw = vld1q_f32( fq.blastDecayB );
		const float32x4_t bClamped = vmaxq_f32( vdupq_n_f32( 0.2f ), bRaw );
		const float32x4_t projA = vmaxq_f32( vdupq_n_f32( 0.12f ), vmulq_f32( areaM2, vdupq_n_f32( 40.f ) ) );
		const float32x4_t eNegB = neonExp4( vnegq_f32( bRaw ) );
		const uint32x4_t validBlast = vandq_u32(
			vcgtq_f32( blastP, zero ), vandq_u32( vcgtq_f32( tPlus, zero ), vcgtq_f32( bRaw, zero ) ) );
		const uint32x4_t tinyB = vcltq_f32( bRaw, vdupq_n_f32( 1.e-3f ) );
		const float32x4_t pt = vmulq_f32( blastP, tPlus );
		const float32x4_t bSafe = vmaxq_f32( bRaw, vdupq_n_f32( 1.e-3f ) );
		const float32x4_t impFull = vmulq_f32( vmulq_f32( pt, vaddq_f32( vsubq_f32( bRaw, one ), eNegB ) ),
											   neonRecip4( vmulq_f32( bSafe, bSafe ) ) );
		const float32x4_t specImp =
			vbslq_f32( validBlast, vbslq_f32( tinyB, vmulq_f32( vdupq_n_f32( 0.5f ), pt ), impFull ), zero );
		const float32x4_t shockImp =
			vmaxq_f32( zero, vmulq_f32( vmulq_f32( vdupq_n_f32( 1.15f ), projA ), specImp ) );
		const float32x4_t e2 = vbslq_f32( vcltq_f32( bRaw, vdupq_n_f32( 0.2f ) ), vdupq_n_f32( kExpNeg0p4 ),
										  vmulq_f32( eNegB, eNegB ) );
		const float32x4_t shapeF =
			vmulq_f32( vsubq_f32( one, e2 ), neonRecip4( vaddq_f32( bClamped, bClamped ) ) );
		const float32x4_t shockJ =
			vmulq_f32( vmulq_f32( vmulq_f32( blastP, blastP ), vdupq_n_f32( 1.f / kAirAcousticImpedancePaSM ) ),
					   vmulq_f32( vmulq_f32( projA, tPlus ), shapeF ) );
		derivedJ = vbslq_f32( isShock, shockJ, derivedJ );
		transImpNs = vbslq_f32( isShock, shockImp, transImpNs );
	}
	if ( hasAcous ) {
		acousP = vld1q_f32( fq.acousticPressurePa );
		const float32x4_t rmsPa = vmulq_f32( acousP, vdupq_n_f32( 0.70710678f ) );
		const float32x4_t acJ =
			vmulq_f32( vmulq_f32( vmulq_f32( rmsPa, rmsPa ), vdupq_n_f32( 1.f / kAirAcousticImpedancePaSM ) ),
					   vmulq_f32( vmaxq_f32( vdupq_n_f32( 0.02f ), areaM2 ), dur ) );
		const float32x4_t acImp = vmaxq_f32( zero, vmulq_f32( vmulq_f32( acousP, areaM2 ), dur ) );
		derivedJ = vbslq_f32( isAcous, acJ, derivedJ );
		transImpNs = vbslq_f32( isAcous, acImp, transImpNs );
	}

	const float32x4_t eInputJ = vmaxq_f32( zero, vbslq_f32( vcgeq_f32( expJ, zero ), expJ, derivedJ ) );
	storeFCh( outF, stF, ChF::FEnergyInputJ, eInputJ );
	const uint32x4_t posEnergy = vcgtq_f32( eInputJ, zero );

	// Stage 2: Surface Disturbance
	uint32x4_t hasSurf = vdupq_n_u32( 0u );
	if ( u.hasMedium ) {
		hasSurf = vcgtq_f32( eInputJ, vdupq_n_f32( 1.5f ) );
		const float32x4_t coup =
			hasShock ? vbslq_f32( isShock, vdupq_n_f32( 0.45f ), vdupq_n_f32( 0.16f ) ) : vdupq_n_f32( 0.16f );
		const float32x4_t distEnJ = vbslq_f32( hasSurf, vmulq_f32( eInputJ, coup ), zero );
		const float32x4_t rawRad =
			vfmaq_f32( vdupq_n_f32( u.mediumBaseRadCm ), vsqrtq_f32( distEnJ ), vdupq_n_f32( 6.5f ) );
		storeFCh( outF, stF, ChF::FDisturbanceEnergyJ, distEnJ );
		storeFCh( outF, stF, ChF::FDisturbanceRadiusCm,
				  vbslq_f32( hasSurf, neonClamp( rawRad, 15.f, 240.f ), zero ) );
	} else {
		storeFCh( outF, stF, ChF::FDisturbanceEnergyJ, zero );
		storeFCh( outF, stF, ChF::FDisturbanceRadiusCm, zero );
	}

	// Stage 3: Closed-form precomputed armor stack for Shockwave / Cryo / Acoustic + tiny Thermal loop
	float32x4_t zVuln = vdupq_n_f32( u.hitZoneVulnerabilityLut[2] );
	float32x4_t disScale = vdupq_n_f32( 0.45f );
	if ( __builtin_expect( hz4 != 0x02020202u, 0 ) ) {
		const uint32_t h0 = hz4 & 0xFFu;
		const uint32_t h1 = ( hz4 >> 8 ) & 0xFFu;
		const uint32_t h2 = ( hz4 >> 16 ) & 0xFFu;
		const uint32_t h3 = hz4 >> 24;
		auto zVulnLookup = [&]( uint32_t h ) noexcept -> float {
			return h < u.hitZoneVulnerabilityLut.size() ? u.hitZoneVulnerabilityLut[h] : 1.0f;
		};
		zVuln = float32x4_t{ zVulnLookup( h0 ), zVulnLookup( h1 ), zVulnLookup( h2 ), zVulnLookup( h3 ) };
		const uint32x4_t isTorso =
			vceqq_u32( uint32x4_t{ h0, h1, h2, h3 }, vdupq_n_u32( uint32_t( HitZone::Torso ) ) );
		disScale = vbslq_f32( isTorso, vdupq_n_f32( 0.45f ), one );
	}

	float32x4_t eElasticJ = zero, ePlasticJ = zero, ePadJ = zero;
	float32x4_t eTissueJ = zero, eVibJ = zero, eResidStage3 = zero;
	float32x4_t remJ = zero;
	float32x4_t wear[4] = { zero, zero, zero, zero };
	float32x4_t physDmg = zero, limbDis = zero, thermLoadC = zero, acousStun = zero, defPosture = zero;

	if ( hasShock ) {
		const uint32x4_t actS = vandq_u32( posEnergy, vcgtq_f32( eInputJ, vdupq_n_f32( 1.e-6f ) ) );
		const float32x4_t sIn = vbslq_f32( actS, eInputJ, zero );
		const float32x4_t sEl = vmulq_f32( sIn, vdupq_n_f32( u.bluntElasticFrac ) );
		const float32x4_t sPl = vmulq_f32( sIn, vdupq_n_f32( u.bluntPlasticFrac ) );
		const float32x4_t sVb = vmulq_f32( sIn, vdupq_n_f32( u.bluntVibFrac ) );
		const float32x4_t sPd = vmulq_f32( sIn, vdupq_n_f32( u.bluntPadFrac ) );
		const float32x4_t sSpent = vaddq_f32( vaddq_f32( sEl, sPl ), vaddq_f32( sVb, sPd ) );
		const float32x4_t remOuter = vbslq_f32( actS, vmaxq_f32( zero, vsubq_f32( sIn, sSpent ) ), eInputJ );
		const uint32x4_t hasTisS = vandq_u32( posEnergy, vcgtq_f32( remOuter, vdupq_n_f32( 1.e-6f ) ) );
		const float32x4_t tJS =
			vbslq_f32( hasTisS, vminq_f32( remOuter, vmulq_f32( remOuter, vdupq_n_f32( 0.58f ) ) ), zero );
		const float32x4_t remS = vsubq_f32( remOuter, tJS );
		const float32x4_t dmgS = vmulq_f32( vmulq_f32( tJS, vdupq_n_f32( 0.90f ) ), zVuln );
		const float32x4_t disS = vbslq_f32(
			hasTisS, vmulq_f32( neonClamp01( vmulq_f32( tJS, vdupq_n_f32( u.invBoneYield ) ) ), disScale ),
			zero );
		float32x4_t stunS = zero;
		if ( u.hasPlateLayer ) {
			stunS = vmulq_f32( neonClamp01( vmulq_f32( sIn, vdupq_n_f32( u.shockPlateStunScale ) ) ),
							   vdupq_n_f32( u.shockPlateStunMult ) );
		}
		const uint32x4_t overP = vandq_u32( hasTisS, vcgtq_f32( blastP, vdupq_n_f32( 35000.f ) ) );
		stunS = vbslq_f32( overP,
						   vfmaq_f32( stunS,
									  neonClamp01( vmulq_f32( vsubq_f32( blastP, vdupq_n_f32( 35000.f ) ),
															  vdupq_n_f32( 1.f / 120000.f ) ) ),
									  vdupq_n_f32( 1.8f ) ),
						   stunS );

		eElasticJ = vbslq_f32( isShock, sEl, eElasticJ );
		ePlasticJ = vbslq_f32( isShock, sPl, ePlasticJ );
		eVibJ = vbslq_f32( isShock, sVb, eVibJ );
		ePadJ = vbslq_f32( isShock, sPd, ePadJ );
		eTissueJ = vbslq_f32( isShock, tJS, eTissueJ );
		remJ = vbslq_f32( isShock, remS, remJ );
		physDmg = vbslq_f32( isShock, dmgS, physDmg );
		limbDis = vbslq_f32( isShock, disS, limbDis );
		acousStun = vbslq_f32( isShock, stunS, acousStun );
		for ( uint32_t m = u.outerMask; m; ) {
			const uint32_t li = uint32_t( std::countr_zero( m ) );
			m &= m - 1u;
			const float32x4_t wShk = neonClamp01( vmulq_f32( sIn, vdupq_n_f32( u.layer[li].bluntWearScale ) ) );
			wear[li] = vbslq_f32( isShock, wShk, wear[li] );
		}
	}

	if ( hasTherm ) {
		float32x4_t trans = vbslq_f32( posEnergy, eInputJ, zero );
		float32x4_t sBuf = zero, pTh = zero;
		for ( uint32_t m = u.outerMask; m; ) {
			const uint32_t li = uint32_t( std::countr_zero( m ) );
			m &= m - 1u;
			const auto& lp = u.layer[li];
			const float32x4_t latCap = vmulq_f32( areaM2, vdupq_n_f32( lp.thermLatentPerM2 ) );
			const float32x4_t buf = vminq_f32( vmulq_f32( trans, vdupq_n_f32( 0.45f ) ), latCap );
			sBuf = vaddq_f32( sBuf, buf );
			trans = vsubq_f32( trans, buf );
			const float32x4_t blk = vmulq_f32( trans, vdupq_n_f32( lp.thermInsul ) );
			pTh = vaddq_f32( pTh, blk );
			trans = vsubq_f32( trans, blk );
			const float32x4_t wTh =
				neonClamp01( vmulq_f32( vaddq_f32( blk, buf ), vdupq_n_f32( 1.f / 650.f ) ) );
			wear[li] = vbslq_f32( isTherm, wTh, wear[li] );
		}
		const float32x4_t tTh = vminq_f32( trans, vmulq_f32( trans, vdupq_n_f32( 0.85f ) ) );
		const float32x4_t rTh = vaddq_f32( sBuf, vsubq_f32( trans, tTh ) );
		const float32x4_t dC = vmulq_f32( tTh, vdupq_n_f32( 6.5f / ( 3500.f * 0.18f ) ) );
		const float32x4_t dmgTh = vmulq_f32( vmulq_f32( tTh, vdupq_n_f32( 0.42f ) ), zVuln );
		const float32x4_t disTh = neonClamp01( vmulq_f32( dC, vdupq_n_f32( 0.040f ) ) );

		ePadJ = vbslq_f32( isTherm, pTh, ePadJ );
		eTissueJ = vbslq_f32( isTherm, tTh, eTissueJ );
		eResidStage3 = vbslq_f32( isTherm, rTh, eResidStage3 );
		thermLoadC = vbslq_f32( isTherm, dC, thermLoadC );
		physDmg = vbslq_f32( isTherm, dmgTh, physDmg );
		limbDis = vbslq_f32( isTherm, disTh, limbDis );
	}

	if ( hasCryo ) {
		const float32x4_t cIn = vbslq_f32( posEnergy, eInputJ, zero );
		const float32x4_t pCr = vmulq_f32( cIn, vdupq_n_f32( u.cryoPadFrac ) );
		const float32x4_t remCr = vmaxq_f32( zero, vsubq_f32( cIn, pCr ) );
		const float32x4_t tCr = vmulq_f32( remCr, vdupq_n_f32( 0.85f ) );
		const float32x4_t rCr = vsubq_f32( remCr, tCr );
		const float32x4_t dC =
			vmulq_f32( tCr, vdupq_n_f32( ( u.tissueWetBoostCryo * 6.5f ) / ( 3500.f * 0.18f ) ) );
		const float32x4_t dmgCr =
			vmulq_f32( vmulq_f32( tCr, vdupq_n_f32( 0.42f * u.tissueWetBoostCryo ) ), zVuln );
		const float32x4_t disCr = neonClamp01( vmulq_f32( dC, vdupq_n_f32( 0.065f ) ) );

		ePadJ = vbslq_f32( isCryo, pCr, ePadJ );
		eTissueJ = vbslq_f32( isCryo, tCr, eTissueJ );
		eResidStage3 = vbslq_f32( isCryo, rCr, eResidStage3 );
		thermLoadC = vbslq_f32( isCryo, vnegq_f32( dC ), thermLoadC );
		physDmg = vbslq_f32( isCryo, dmgCr, physDmg );
		limbDis = vbslq_f32( isCryo, disCr, limbDis );
		for ( uint32_t m = u.outerMask; m; ) {
			const uint32_t li = uint32_t( std::countr_zero( m ) );
			m &= m - 1u;
			const float32x4_t wCr = vbslq_f32( posEnergy, vdupq_n_f32( u.layer[li].cryoWearConst ), zero );
			wear[li] = vbslq_f32( isCryo, wCr, wear[li] );
		}
	}

	if ( hasAcous ) {
		const float32x4_t aIn = vbslq_f32( posEnergy, eInputJ, zero );
		const float32x4_t pAc = vmulq_f32( aIn, vdupq_n_f32( u.acousPadFrac ) );
		const float32x4_t remAfterPad = vmaxq_f32( zero, vsubq_f32( aIn, pAc ) );
		const float32x4_t tAc = vmulq_f32( remAfterPad, vdupq_n_f32( 0.60f ) );
		const float32x4_t remAc = vsubq_f32( remAfterPad, tAc );
		const float32x4_t splP = vmulq_f32( acousP, vdupq_n_f32( u.acousAmp ) );
		const float32x4_t stAc =
			vbslq_f32( posEnergy,
					   vmulq_f32( neonClamp01( vmulq_f32( vsubq_f32( splP, vdupq_n_f32( 400.f ) ),
														  vdupq_n_f32( 1.f / 32000.f ) ) ),
								  vdupq_n_f32( 2.4f ) ),
					   zero );
		const float32x4_t dmgAc = vmulq_f32( vmulq_f32( tAc, vdupq_n_f32( 0.30f ) ), zVuln );

		ePadJ = vbslq_f32( isAcous, pAc, ePadJ );
		eTissueJ = vbslq_f32( isAcous, tAc, eTissueJ );
		remJ = vbslq_f32( isAcous, remAc, remJ );
		acousStun = vbslq_f32( isAcous, stAc, acousStun );
		physDmg = vbslq_f32( isAcous, dmgAc, physDmg );
		defPosture = vbslq_f32( isAcous, vmulq_f32( stAc, vdupq_n_f32( 14.f ) ), defPosture );
	}

	// Fold Stage 3 posture contribution & early-store all finalized Stage 3 channels!
	defPosture =
		vfmaq_f32( vfmaq_f32( defPosture, eTissueJ, vdupq_n_f32( 0.22f ) ), ePadJ, vdupq_n_f32( 0.08f ) );
	storeFCh( outF, stF, ChF::FEnergyElasticReflectedJ, eElasticJ );
	storeFCh( outF, stF, ChF::FEnergyPlasticArmorJ, ePlasticJ );
	storeFCh( outF, stF, ChF::FEnergyPaddingDampedJ, ePadJ );
	storeFCh( outF, stF, ChF::FEnergyTissueTraumaJ, eTissueJ );
	storeFCh( outF, stF, ChF::FEnergyWeaponVibrationJ, eVibJ );
	storeFCh( outF, stF, ChF::FArmorWear0, wear[0] );
	storeFCh( outF, stF, ChF::FArmorWear1, wear[1] );
	storeFCh( outF, stF, ChF::FArmorWear2, wear[2] );
	storeFCh( outF, stF, ChF::FArmorWear3, wear[3] );
	storeFCh( outF, stF, ChF::FLimbDisabilityDelta, limbDis );
	storeFCh( outF, stF, ChF::FThermalLoadC, thermLoadC );
	storeFCh( outF, stF, ChF::FAcousticStunSec, acousStun );

	// Stage 4: Combatant Biomechanics (zero-impulse fast path for pure Thermal/Cryo!)
	float32x4_t defImpX = zero, defImpY = zero, defImpZ = zero;
	float32x4_t slipCm = zero, eRecoilJ = zero, eCrushJ = zero;
	uint32x4_t lostFoot = u.isAirborne ? vdupq_n_u32( 0xFFFFFFFFu ) : vdupq_n_u32( 0u );
	uint32x4_t corneredMask = vdupq_n_u32( 0u );

	if ( hasShock || hasAcous ) {
		const float32x4_t invDur = neonRecip4( dur );
		const float32x4_t rawIx = vfmsq_f32( vmulq_f32( sdx, vdupq_n_f32( 0.72f ) ), nx, vdupq_n_f32( 0.28f ) );
		const float32x4_t rawIy = vfmsq_f32( vmulq_f32( sdy, vdupq_n_f32( 0.72f ) ), ny, vdupq_n_f32( 0.28f ) );
		const float32x4_t rawIz = vfmsq_f32( vmulq_f32( sdz, vdupq_n_f32( 0.72f ) ), nz, vdupq_n_f32( 0.28f ) );
		const float32x4_t iLenSq =
			vfmaq_f32( vfmaq_f32( vmulq_f32( rawIx, rawIx ), rawIy, rawIy ), rawIz, rawIz );
		const uint32x4_t iValid = vcgtq_f32( iLenSq, vdupq_n_f32( 1.e-12f ) );
		const float32x4_t invILen = neonRsqrt4( vbslq_f32( iValid, iLenSq, one ) );
		defImpX = vmulq_f32( vbslq_f32( iValid, vmulq_f32( rawIx, invILen ), vnegq_f32( nx ) ), transImpNs );
		defImpY = vmulq_f32( vbslq_f32( iValid, vmulq_f32( rawIy, invILen ), vnegq_f32( ny ) ), transImpNs );
		defImpZ = vmulq_f32( vbslq_f32( iValid, vmulq_f32( rawIz, invILen ), vnegq_f32( nz ) ), transImpNs );

		const float32x4_t horizSq = vfmaq_f32( vmulq_f32( defImpX, defImpX ), defImpY, defImpY );
		const float32x4_t horizMag = vsqrtq_f32( horizSq );
		if ( u.isAirborne ) {
			slipCm = vmulq_f32( horizMag, vdupq_n_f32( u.invDefenderMass * 35.f ) );
		} else {
			const float32x4_t downForce = vmaxq_f32( zero, vmulq_f32( vnegq_f32( defImpZ ), invDur ) );
			const float32x4_t normalLoadN = vaddq_f32( vdupq_n_f32( u.baseGravityLoadN ), downForce );
			const float32x4_t maxStaticNs =
				vmulq_f32( vmulq_f32( vdupq_n_f32( u.muFoot ), normalLoadN ),
						   vmaxq_f32( vdupq_n_f32( 0.025f ), vmulq_f32( dur, vdupq_n_f32( 4.f ) ) ) );
			const uint32x4_t slipped =
				vandq_u32( vcgtq_f32( horizMag, maxStaticNs ), vcgtq_f32( horizMag, vdupq_n_f32( 1.e-3f ) ) );
			lostFoot = slipped;
			const float32x4_t excessNs = vmaxq_f32( zero, vsubq_f32( horizMag, maxStaticNs ) );
			const float32x4_t slipVel = vmulq_f32( excessNs, vdupq_n_f32( u.invDefenderMass ) );
			const float32x4_t rawSlip =
				vminq_f32( vdupq_n_f32( 260.f ),
						   vmulq_f32( vmulq_f32( slipVel, slipVel ), vdupq_n_f32( u.inv2Decel100 ) ) );
			slipCm = vbslq_f32( slipped, rawSlip, zero );
			defPosture = vbslq_f32(
				slipped, vfmaq_f32( defPosture, excessNs, vdupq_n_f32( u.slipPostureScale ) ), defPosture );
		}

		const float32x4_t rawRecoilKe =
			vmulq_f32( vmulq_f32( transImpNs, transImpNs ), vdupq_n_f32( u.inv2DefenderMass ) );
		const float32x4_t recoilBudget = vminq_f32( remJ, rawRecoilKe );
		eRecoilJ = recoilBudget;
		if ( __builtin_expect( u.hasBackWall, 0 ) ) {
			const uint32x4_t pushEnough = vcgtq_f32( horizMag, vdupq_n_f32( 1.5f ) );
			const float32x4_t invH = neonRsqrt4( vmaxq_f32( horizSq, vdupq_n_f32( 1.e-12f ) ) );
			const float32x4_t intoBack =
				vnegq_f32( vfmaq_f32( vmulq_f32( vmulq_f32( defImpX, invH ), vdupq_n_f32( u.backWallN.x ) ),
									  vmulq_f32( defImpY, invH ), vdupq_n_f32( u.backWallN.y ) ) );
			corneredMask = vandq_u32( pushEnough, vcgtq_f32( intoBack, vdupq_n_f32( 0.35f ) ) );
			const float32x4_t crushShare =
				neonClamp01( vmulq_f32( vdupq_n_f32( u.backWallDistTerm ), intoBack ) );
			const float32x4_t crushJ = vmulq_f32( recoilBudget, crushShare );
			eCrushJ = vbslq_f32( corneredMask, crushJ, zero );
			eRecoilJ = vsubq_f32( recoilBudget, eCrushJ );
			const float32x4_t addDmg = vfmaq_f32( vmulq_f32( crushJ, vdupq_n_f32( 1.15f ) ),
												  vmulq_f32( horizMag, crushShare ), vdupq_n_f32( 0.35f ) );
			const float32x4_t addPos =
				vfmaq_f32( vmulq_f32( crushShare, vdupq_n_f32( 20.f ) ), crushJ, vdupq_n_f32( 0.55f ) );
			physDmg = vbslq_f32( corneredMask, vaddq_f32( physDmg, addDmg ), physDmg );
			defPosture = vbslq_f32( corneredMask, vaddq_f32( defPosture, addPos ), defPosture );
			const float32x4_t wnX = vdupq_n_f32( u.backWallN.x );
			const float32x4_t wnY = vdupq_n_f32( u.backWallN.y );
			const float32x4_t wnZ = vdupq_n_f32( u.backWallN.z );
			const float32x4_t dotW = vminq_f32(
				zero, vfmaq_f32( vfmaq_f32( vmulq_f32( defImpX, wnX ), defImpY, wnY ), defImpZ, wnZ ) );
			defImpX = vbslq_f32( corneredMask, vfmsq_f32( defImpX, wnX, dotW ), defImpX );
			defImpY = vbslq_f32( corneredMask, vfmsq_f32( defImpY, wnY, dotW ), defImpY );
			defImpZ = vbslq_f32( corneredMask, vfmsq_f32( defImpZ, wnZ, dotW ), defImpZ );
		}
		remJ = vsubq_f32( remJ, recoilBudget );
	}

	const float32x4_t eResidJ = vaddq_f32( eResidStage3, vmaxq_f32( zero, remJ ) );
	if ( u.globalDamageScale != 1.0f )
		physDmg = vmulq_f32( physDmg, vdupq_n_f32( u.globalDamageScale ) );
	const uint32x4_t fatalMask = vcgeq_f32( physDmg, vdupq_n_f32( u.lethalTraumaThreshold ) );

	// Simplified Stylization Mapping (defense is ALWAYS Unblocked!)
	const float32x4_t energyNorm = neonClamp01( vmulq_f32( eInputJ, vdupq_n_f32( 1.f / 160.f ) ) );
	const float32x4_t baseHitstop =
		vbslq_f32( vcleq_f32( eInputJ, zero ), zero,
				   vfmaq_f32( vdupq_n_f32( 0.010f ), energyNorm, vdupq_n_f32( 0.036f ) ) );
	const float32x4_t hitstopSec = vmulq_f32( baseHitstop, vdupq_n_f32( u.style.hitstopScale ) );
	const float32x4_t impExag = vdupq_n_f32( u.style.impulseExaggeration );
	const float32x4_t shockBase = vfmaq_f32( vdupq_n_f32( 140.f ), energyNorm, vdupq_n_f32( 120.f ) );
	const float32x4_t parryShockR =
		hasShock ? vmulq_f32( vbslq_f32( isShock, shockBase, zero ), vdupq_n_f32( u.style.parryArcShockwave ) )
				 : zero;
	const float32x4_t staggerMult =
		vmulq_f32( vbslq_f32( lostFoot, vdupq_n_f32( 1.25f ), one ), vdupq_n_f32( u.style.staggerArcScale ) );
	const float32x4_t rawCam = vaddq_f32( vmulq_f32( energyNorm, vdupq_n_f32( 0.18f ) ),
										  vbslq_f32( corneredMask, vdupq_n_f32( 0.30f ), zero ) );
	const float32x4_t camShake = neonClamp01( vmulq_f32( rawCam, vdupq_n_f32( u.style.cameraShakeScale ) ) );

	// Final Stage 4 stores
	const uint32x4_t distMed =
		u.hasMedium ? vbslq_u32( hasSurf, vdupq_n_u32( u.medium ), vdupq_n_u32( 0u ) ) : vdupq_n_u32( 0u );
	store4ByteChannels4( outB, stB, ChB::BLostFooting, ChB::BCorneredCrushTriggered, ChB::BFatalTrauma,
						 ChB::BHasSurfaceDisturbance, vshrq_n_u32( lostFoot, 31 ),
						 vshrq_n_u32( corneredMask, 31 ), vshrq_n_u32( fatalMask, 31 ),
						 vshrq_n_u32( hasSurf, 31 ) );
	if ( u.hasMedium )
		store1ByteChannel4( outB, stB, ChB::BDisturbanceMedium, distMed );
	else
		store4BytesCh( outB, stB, ChB::BDisturbanceMedium, 0u );

	storeFCh( outF, stF, ChF::FEnergyRecoilKineticJ, eRecoilJ );
	storeFCh( outF, stF, ChF::FEnergyEnvironmentalCrushJ, eCrushJ );
	storeFCh( outF, stF, ChF::FEnergyResidualUnassignedJ, eResidJ );
	storeFCh( outF, stF, ChF::FPhysicalDamage, physDmg );
	storeFCh( outF, stF, ChF::FDefenderPostureDamage, defPosture );
	storeFCh( outF, stF, ChF::FDefenderImpulseX, defImpX );
	storeFCh( outF, stF, ChF::FDefenderImpulseY, defImpY );
	storeFCh( outF, stF, ChF::FDefenderImpulseZ, defImpZ );
	storeFCh( outF, stF, ChF::FSlipDistanceCm, slipCm );
	storeFCh( outF, stF, ChF::FHitstopSeconds, hitstopSec );
	storeFCh( outF, stF, ChF::FStylizedKnockbackX, vmulq_f32( defImpX, impExag ) );
	storeFCh( outF, stF, ChF::FStylizedKnockbackY, vmulq_f32( defImpY, impExag ) );
	storeFCh( outF, stF, ChF::FStylizedKnockbackZ, vmulq_f32( defImpZ, impExag ) );
	storeFCh( outF, stF, ChF::FParryShockwaveRadiusCm, parryShockR );
	storeFCh( outF, stF, ChF::FStaggerArcMultiplier, staggerMult );
	storeFCh( outF, stF, ChF::FCameraShakeIntensity, camShake );
}

#endif // defined(__aarch64__)

} // namespace detail

// High-throughput 4-wide ARM64 NEON AoSoA-4 batch combat resolver (zero heap allocs when `out` pre-sized).
inline fx::Result<fx::Unit, CombatError>
resolveStrikeBatchSoA( const StrikeBatchSoA& strikes, const GuardBatchSoA& guards,
					   const ArmorTissueStack& armor, const EnvironmentContactContext& env,
					   StrikeResultBatchSoA& out,
					   const StylizationProfile& style = StylizationProfile::realismDefault(),
					   float defenderMassKg = 62.f, float baseOfSupportRadiusM = 0.24f,
					   float lethalTraumaThreshold = 140.f, const DamageModelConfig* cfg = nullptr ) {
	if ( !style.valid() )
		return fx::Result<fx::Unit, CombatError>::failure( CombatError::InvalidStylization );
	if ( guards.count != 0u && guards.count != strikes.count )
		return fx::Result<fx::Unit, CombatError>::failure( CombatError::InvalidInput );

	const uint32_t n = strikes.count;
	out.resize( n );
	out.count = n;
	out.invalidCount = 0u;
	if ( n == 0u )
		return fx::Result<fx::Unit, CombatError>::success( fx::Unit{} );

#if defined( __aarch64__ )
	const detail::BatchUniforms u = detail::buildBatchUniforms(
		armor, env, style, defenderMassKg, baseOfSupportRadiusM, lethalTraumaThreshold, cfg );
	const uint8_t* const modPtr = strikes.modality.data();
	uint32_t i = 0u;
	for ( ; i + 4u <= n; i += 4u ) {
		uint32_t m4 = 0u;
		std::memcpy( &m4, modPtr + i, 4u );
		const uint32_t hiBits = m4 & 0xFCFCFCFCu;
		if ( hiBits == 0u ) {
			detail::evalMechanicalQuad4( strikes, guards, armor, env, u, defenderMassKg, baseOfSupportRadiusM,
										 lethalTraumaThreshold, i, m4, out );
		} else if ( hiBits == 0x04040404u ) {
			detail::evalNonMechQuad4( strikes, guards, armor, env, u, defenderMassKg, baseOfSupportRadiusM,
									  lethalTraumaThreshold, i, m4, out );
		} else {
			detail::resolveStrikeRangeScalar( strikes, guards, armor, env, style, defenderMassKg,
											  baseOfSupportRadiusM, lethalTraumaThreshold, i, i + 4u, out,
											  cfg );
		}
	}
	if ( i < n ) {
		detail::resolveStrikeRangeScalar( strikes, guards, armor, env, style, defenderMassKg,
										  baseOfSupportRadiusM, lethalTraumaThreshold, i, n, out, cfg );
	}
#else
	detail::resolveStrikeRangeScalar( strikes, guards, armor, env, style, defenderMassKg, baseOfSupportRadiusM,
									  lethalTraumaThreshold, 0u, n, out, cfg );
#endif
	return fx::Result<fx::Unit, CombatError>::success( fx::Unit{} );
}

inline fx::Result<fx::Unit, CombatError>
resolveStrikeBatchSoAWithConfig( const StrikeBatchSoA& strikes, const GuardBatchSoA& guards,
								 const ArmorTissueStack& armor, const EnvironmentContactContext& env,
								 StrikeResultBatchSoA& out, const DamageModelConfig& cfg,
								 const StylizationProfile* styleOverride = nullptr ) {
	return resolveStrikeBatchSoA(
		strikes, guards, armor, env, out, styleOverride ? *styleOverride : cfg.realismDefault,
		cfg.defaultDefenderMassKg, cfg.defaultBaseOfSupportRadiusM, cfg.defaultLethalTraumaThreshold, &cfg );
}

} // namespace engine::combat
