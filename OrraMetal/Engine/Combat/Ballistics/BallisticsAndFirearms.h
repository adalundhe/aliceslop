#pragma once
#ifndef ORRA_ENGINE_COMBAT_BALLISTICS_BALLISTICS_AND_FIREARMS_H
#define ORRA_ENGINE_COMBAT_BALLISTICS_BALLISTICS_AND_FIREARMS_H

// Shared C++20 / Metal 3.1 POD ABI and pure 6-DOF external ballistics + swept CCD
// evaluators for OrraMetal's all-era firearms, ballistics, and fragmentation engine.

#ifdef __METAL_VERSION__
#include <metal_stdlib>
using namespace metal;
#define ORRA_BAL_CONST static constant constexpr
#define ORRA_BAL_CONST_FLOAT_PTR constant float*
#define ORRA_BAL_INIT( x )
#define ORRA_BAL_THREAD thread
#define ORRA_BAL_INLINE inline
#define ORRA_BAL_NOEXCEPT
#define ORRA_BAL_NODISCARD
#else
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <type_traits>
#define ORRA_BAL_CONST inline constexpr
#define ORRA_BAL_CONST_FLOAT_PTR const float*
#define ORRA_BAL_INIT( x ) = x
#define ORRA_BAL_THREAD
#define ORRA_BAL_INLINE inline
#define ORRA_BAL_NOEXCEPT noexcept
#define ORRA_BAL_NODISCARD [[nodiscard]]
#endif

namespace engine {
namespace combat {
namespace ballistics {

// Immutable physical & mathematical constants (SI).
ORRA_BAL_CONST float kBalPi = 3.14159265358979323846f;
ORRA_BAL_CONST float kBalTwoPi = 6.28318530717958647692f;
ORRA_BAL_CONST float kBalDegToRad = 0.01745329251994329577f;
ORRA_BAL_CONST float kBalRadToDeg = 57.2957795130823208768f;
ORRA_BAL_CONST float kBalStdGravityMps2 = 9.80665f;
ORRA_BAL_CONST float kBalStdAtmPa = 101325.0f;
ORRA_BAL_CONST float kBalStdTempK = 288.15f;
ORRA_BAL_CONST float kBalGasConstantDryAir = 287.058f;
ORRA_BAL_CONST float kBalGasConstantVapor = 461.518f;
ORRA_BAL_CONST float kBalAirGamma = 1.4f;
ORRA_BAL_CONST float kBalEarthOmegaRadPerS = 7.2921159e-5f;
ORRA_BAL_CONST float kBalSpeedOfLightMps = 299792458.0f;
ORRA_BAL_CONST float kBalAirAcousticImpedance = 413.0f;
ORRA_BAL_CONST float kBalZeroCelsiusK = 273.15f;

enum FirearmEra : uint8_t {
	kEraPreGunpowder = 0u,
	kEraBlackPowder = 1u,
	kEraEarlyCartridge = 2u,
	kEraModernAutomatic = 3u,
	kEraHeavyArtilleryGuided = 4u,
	kEraElectromagneticDirected = 5u,
};

enum FirearmClass : uint8_t {
	kWeaponSling = 0u,
	kWeaponLongbow = 1u,
	kWeaponRecurveBow = 2u,
	kWeaponCompoundBow = 3u,
	kWeaponCrossbow = 4u,
	kWeaponTorsionBallista = 5u,
	kWeaponTrebuchet = 6u,
	kWeaponMatchlock = 7u,
	kWeaponWheellock = 8u,
	kWeaponFlintlock = 9u,
	kWeaponPercussionCap = 10u,
	kWeaponSmoothboreCannon = 11u,
	kWeaponRevolver = 12u,
	kWeaponLeverAction = 13u,
	kWeaponBoltAction = 14u,
	kWeaponSemiAutoPistol = 15u,
	kWeaponSemiAutoRifle = 16u,
	kWeaponFullAutoRifle = 17u,
	kWeaponShotgun = 18u,
	kWeaponHeavyMachineGun = 19u,
	kWeaponSuppressedRifle = 20u,
	kWeaponMortar = 21u,
	kWeaponFieldArtillery = 22u,
	kWeaponRocketLauncherRpg = 23u,
	kWeaponGuidedMissile = 24u,
	kWeaponRailgun = 25u,
	kWeaponCoilgun = 26u,
	kWeaponLaserBeam = 27u,
	kWeaponParticleBeam = 28u,
	kWeaponExplosionShrapnel = 29u,
	kWeaponClassCount = 30u,
};

enum ActionMechanism : uint8_t {
	kActionMechanicalTension = 0u,
	kActionTorsionCounterweight = 1u,
	kActionMuzzleloaderMatch = 2u,
	kActionMuzzleloaderWheel = 3u,
	kActionMuzzleloaderFlint = 4u,
	kActionMuzzleloaderPercussion = 5u,
	kActionRevolverCylinder = 6u,
	kActionManualLever = 7u,
	kActionManualBolt = 8u,
	kActionBlowback = 9u,
	kActionShortRecoil = 10u,
	kActionGasDirectImpingement = 11u,
	kActionGasShortStrokePiston = 12u,
	kActionOpenBoltBeltFed = 13u,
	kActionClosedBoltBeltFed = 14u,
	kActionPumpShotgun = 15u,
	kActionBreechArtillery = 16u,
	kActionRecoillessRocket = 17u,
	kActionElectromagneticLaunch = 18u,
	kActionDirectedEnergyEmitter = 19u,
};

enum AmmoType : uint8_t {
	kAmmoSlingStone = 0u,
	kAmmoArrowBroadhead = 1u,
	kAmmoCrossbowBolt = 2u,
	kAmmoRoundBallLead = 3u,
	kAmmoGrapeshotCanister = 4u,
	kAmmoFMJ = 5u,
	kAmmoHollowPoint = 6u,
	kAmmoAP = 7u,
	kAmmoAPFSDS = 8u,
	kAmmoFrangible = 9u,
	kAmmoIncendiary = 10u,
	kAmmoTracer = 11u,
	kAmmoBuckshot = 12u,
	kAmmoBirdshot = 13u,
	kAmmoSlug = 14u,
	kAmmoHEFrag = 15u,
	kAmmoHEAT = 16u,
	kAmmoSubsonic = 17u,
	kAmmoFlechette = 18u,
	kAmmoRubberLessLethal = 19u,
	kAmmoRocketWarhead = 20u,
	kAmmoGuidedWarhead = 21u,
	kAmmoRailgunSabot = 22u,
	kAmmoDirectedBeam = 23u,
	kAmmoMottShrapnel = 24u,
	kAmmoTypeCount = 25u,
};

enum DragModel : uint8_t {
	kDragModelG1 = 0u,
	kDragModelG7 = 1u,
	kDragModelSpherical = 2u,
	kDragModelArrowBolt = 3u,
	kDragModelShrapnelIrregular = 4u,
	kDragModelHypersonicSlender = 5u,
	kDragModelCount = 6u,
};

enum ProjectileFlags : uint32_t {
	kProjFlagNone = 0u,
	kProjFlagActive = 1u << 0u,
	kProjFlagSupersonic = 1u << 1u,
	kProjFlagTumbling = 1u << 2u,
	kProjFlagRocketBurning = 1u << 3u,
	kProjFlagGuidedPN = 1u << 4u,
	kProjFlagTracer = 1u << 5u,
	kProjFlagIncendiary = 1u << 6u,
	kProjFlagSpallOrShrapnel = 1u << 7u,
};

enum BallisticMaterialKind : uint8_t {
	kMatAir = 0u,
	kMatWater = 1u,
	kMatFleshSoftTissue = 2u,
	kMatBone = 3u,
	kMatWoodSoft = 4u,
	kMatWoodHardOak = 5u,
	kMatGlassTempered = 6u,
	kMatBrickMasonry = 7u,
	kMatConcreteReinforced = 8u,
	kMatMildSteel = 9u,
	kMatRolledHomogeneousArmor = 10u,
	kMatCeramicComposite = 11u,
	kMatSoilEarth = 12u,
	kMatKindCount = 13u,
};

enum BallisticColliderShape : uint32_t {
	kColliderBoxAabb = 0u,
	kColliderPlaneSlab = 1u,
	kColliderSphere = 2u,
	kColliderCapsule = 3u,
};

enum BallisticStepFlags : uint32_t {
	kStepFlagNone = 0u,
	kStepFlagEnableMagnus = 1u << 0u,
	kStepFlagEnableCoriolis = 1u << 1u,
	kStepFlagEnableSweptCcd = 1u << 2u,
	kStepFlagEnableRocketThrust = 1u << 3u,
};

ORRA_BAL_NODISCARD ORRA_BAL_INLINE uint32_t packProjectileMeta( uint32_t ammoType, uint32_t dragModel,
																uint32_t weaponClass,
																uint32_t flags ) ORRA_BAL_NOEXCEPT {
	return ( ammoType & 0xffu ) | ( ( dragModel & 0xffu ) << 8u ) | ( ( weaponClass & 0xffu ) << 16u ) |
		   ( ( flags & 0xffu ) << 24u );
}

ORRA_BAL_NODISCARD ORRA_BAL_INLINE uint32_t unpackProjAmmoType( uint32_t meta ) ORRA_BAL_NOEXCEPT {
	return meta & 0xffu;
}

ORRA_BAL_NODISCARD ORRA_BAL_INLINE uint32_t unpackProjDragModel( uint32_t meta ) ORRA_BAL_NOEXCEPT {
	return ( meta >> 8u ) & 0xffu;
}

ORRA_BAL_NODISCARD ORRA_BAL_INLINE uint32_t unpackProjWeaponClass( uint32_t meta ) ORRA_BAL_NOEXCEPT {
	return ( meta >> 16u ) & 0xffu;
}

ORRA_BAL_NODISCARD ORRA_BAL_INLINE uint32_t unpackProjFlags( uint32_t meta ) ORRA_BAL_NOEXCEPT {
	return ( meta >> 24u ) & 0xffu;
}

ORRA_BAL_NODISCARD ORRA_BAL_INLINE uint32_t setProjFlags( uint32_t meta, uint32_t flags ) ORRA_BAL_NOEXCEPT {
	return ( meta & 0x00ffffffu ) | ( ( flags & 0xffu ) << 24u );
}

// Compact 64-byte (2 per 128 B Apple Silicon cache line) GPU/CPU projectile POD.
struct alignas( 16 ) ProjectileStateGpu {
	float posX ORRA_BAL_INIT( 0.0f );
	float posY ORRA_BAL_INIT( 0.0f );
	float posZ ORRA_BAL_INIT( 0.0f );
	float ageSec ORRA_BAL_INIT( 0.0f );

	float velX ORRA_BAL_INIT( 0.0f );
	float velY ORRA_BAL_INIT( 0.0f );
	float velZ ORRA_BAL_INIT( 0.0f );
	float massKg ORRA_BAL_INIT( 0.01f );

	float ballisticCoeffKgM2 ORRA_BAL_INIT( 150.0f );
	float diameterM ORRA_BAL_INIT( 0.009f );
	float spinRateRadPerS ORRA_BAL_INIT( 0.0f );
	float yawDeg ORRA_BAL_INIT( 0.0f );

	uint32_t packedMeta ORRA_BAL_INIT( 0u );
	float burnTimeRemainingSec ORRA_BAL_INIT( 0.0f );
	uint32_t targetAndSourceId ORRA_BAL_INIT( 0u );
	uint32_t projectileId ORRA_BAL_INIT( 0u );
};
static_assert( sizeof( ProjectileStateGpu ) == 64u, "ProjectileStateGpu must be exactly 64 bytes" );
static_assert( alignof( ProjectileStateGpu ) == 16u, "ProjectileStateGpu must be 16-byte aligned" );

// Uniform parameters for batched 6-DOF external ballistics + swept CCD step (64 bytes exact).
struct alignas( 16 ) BallisticStepParamsGpu {
	float dtSec ORRA_BAL_INIT( 1.0f / 120.0f );
	float gravityX ORRA_BAL_INIT( 0.0f );
	float gravityY ORRA_BAL_INIT( 0.0f );
	float gravityZ ORRA_BAL_INIT( -kBalStdGravityMps2 );

	float airDensityKgM3 ORRA_BAL_INIT( 1.225f );
	float speedOfSoundMps ORRA_BAL_INIT( 340.29f );
	float windX ORRA_BAL_INIT( 0.0f );
	float windY ORRA_BAL_INIT( 0.0f );

	float windZ ORRA_BAL_INIT( 0.0f );
	float coriolisSinLat ORRA_BAL_INIT( 0.70710678f );
	float coriolisCosLat ORRA_BAL_INIT( 0.70710678f );
	float magnusLiftCoeff ORRA_BAL_INIT( 0.08f );

	float maxYawDragMultiplier ORRA_BAL_INIT( 4.5f );
	uint32_t projectileCount ORRA_BAL_INIT( 0u );
	uint32_t colliderCount ORRA_BAL_INIT( 0u );
	uint32_t stepFlags ORRA_BAL_INIT( kStepFlagEnableMagnus | kStepFlagEnableSweptCcd );
};
static_assert( sizeof( BallisticStepParamsGpu ) == 64u, "BallisticStepParamsGpu must be exactly 64 bytes" );
static_assert( alignof( BallisticStepParamsGpu ) == 16u, "BallisticStepParamsGpu must be 16-byte aligned" );

// Swept-segment CCD collider primitive (64 bytes exact).
// BoxAabb: p0 = min(x,y,z), p1 = max(x,y,z).
// Sphere: p0 = center, radiusOrHalfWidth = radius.
// Capsule: p0 = segA, p1 = segB, radiusOrHalfWidth = radius.
// PlaneSlab: p0 = center, n = unit normal, radiusOrHalfWidth = half-extent, thicknessM = plate thickness.
struct alignas( 16 ) BallisticColliderGpu {
	float p0X ORRA_BAL_INIT( 0.0f );
	float p0Y ORRA_BAL_INIT( 0.0f );
	float p0Z ORRA_BAL_INIT( 0.0f );
	float radiusOrHalfWidth ORRA_BAL_INIT( 0.0f );

	float p1X ORRA_BAL_INIT( 0.0f );
	float p1Y ORRA_BAL_INIT( 0.0f );
	float p1Z ORRA_BAL_INIT( 0.0f );
	float thicknessM ORRA_BAL_INIT( 0.01f );

	float normalX ORRA_BAL_INIT( 0.0f );
	float normalY ORRA_BAL_INIT( 0.0f );
	float normalZ ORRA_BAL_INIT( 1.0f );
	uint32_t shapeKind ORRA_BAL_INIT( kColliderBoxAabb );

	uint32_t colliderId ORRA_BAL_INIT( 0u );
	uint32_t materialKind ORRA_BAL_INIT( kMatMildSteel );
	uint32_t stratifiedProfileIdx ORRA_BAL_INIT( 0xffffffffu );
	uint32_t flags ORRA_BAL_INIT( 0u );
};
static_assert( sizeof( BallisticColliderGpu ) == 64u, "BallisticColliderGpu must be exactly 64 bytes" );
static_assert( alignof( BallisticColliderGpu ) == 16u, "BallisticColliderGpu must be 16-byte aligned" );

// Swept-segment impact output record (48 bytes exact).
struct alignas( 16 ) ProjectileHitGpu {
	float hitPosX ORRA_BAL_INIT( 0.0f );
	float hitPosY ORRA_BAL_INIT( 0.0f );
	float hitPosZ ORRA_BAL_INIT( 0.0f );
	float hitFractionT ORRA_BAL_INIT( 2.0f );

	float hitNormalX ORRA_BAL_INIT( 0.0f );
	float hitNormalY ORRA_BAL_INIT( 0.0f );
	float hitNormalZ ORRA_BAL_INIT( 1.0f );
	float impactSpeedMps ORRA_BAL_INIT( 0.0f );

	float obliquityRad ORRA_BAL_INIT( 0.0f );
	uint32_t colliderId ORRA_BAL_INIT( 0u );
	uint32_t materialKind ORRA_BAL_INIT( kMatAir );
	uint32_t hitFlag ORRA_BAL_INIT( 0u );
};
static_assert( sizeof( ProjectileHitGpu ) == 48u, "ProjectileHitGpu must be exactly 48 bytes" );
static_assert( alignof( ProjectileHitGpu ) == 16u, "ProjectileHitGpu must be 16-byte aligned" );

// Compact 16-byte per-projectile rocket sustainer propulsion parameters for GPU/CPU batch stepping.
struct alignas( 16 ) ProjectileRocketBurnGpu {
	float rocketThrustN ORRA_BAL_INIT( 0.0f );
	float rocketMassFlowKgPerS ORRA_BAL_INIT( 0.0f );
	float dryMassKg ORRA_BAL_INIT( 0.01f );
	float pad0 ORRA_BAL_INIT( 0.0f );
};
static_assert( sizeof( ProjectileRocketBurnGpu ) == 16u,
			   "ProjectileRocketBurnGpu must be exactly 16 bytes" );
static_assert( alignof( ProjectileRocketBurnGpu ) == 16u,
			   "ProjectileRocketBurnGpu must be 16-byte aligned" );

// Acoustic arrival query input & output for GPU/CPU Mach-cone vs muzzle-blast separation.
struct alignas( 16 ) AcousticListenerQueryGpu {
	float muzzleX ORRA_BAL_INIT( 0.0f );
	float muzzleY ORRA_BAL_INIT( 0.0f );
	float muzzleZ ORRA_BAL_INIT( 0.0f );
	float fireTimeSec ORRA_BAL_INIT( 0.0f );

	float listenerX ORRA_BAL_INIT( 0.0f );
	float listenerY ORRA_BAL_INIT( 0.0f );
	float listenerZ ORRA_BAL_INIT( 0.0f );
	float muzzleSplAt1mDb ORRA_BAL_INIT( 160.0f );

	float suppressorAttenuationDb ORRA_BAL_INIT( 0.0f );
	float speedOfSoundMps ORRA_BAL_INIT( 340.29f );
	float projectileLengthM ORRA_BAL_INIT( 0.025f );
	float pad0 ORRA_BAL_INIT( 0.0f );
};
static_assert( sizeof( AcousticListenerQueryGpu ) == 48u, "AcousticListenerQueryGpu must be 48 bytes" );

struct alignas( 16 ) AcousticArrivalResultGpu {
	float muzzleArrivalSec ORRA_BAL_INIT( 0.0f );
	float muzzleSplDb ORRA_BAL_INIT( 0.0f );
	float crackArrivalSec ORRA_BAL_INIT( -1.0f );
	float crackOverpressurePa ORRA_BAL_INIT( 0.0f );

	float crackSplDb ORRA_BAL_INIT( 0.0f );
	float closestApproachDistM ORRA_BAL_INIT( 0.0f );
	float localMach ORRA_BAL_INIT( 0.0f );
	uint32_t hasBallisticCrack ORRA_BAL_INIT( 0u );
};
static_assert( sizeof( AcousticArrivalResultGpu ) == 32u, "AcousticArrivalResultGpu must be 32 bytes" );

#ifndef __METAL_VERSION__
static_assert( std::is_trivially_copyable_v<ProjectileStateGpu> &&
			   std::is_standard_layout_v<ProjectileStateGpu> );
static_assert( std::is_trivially_copyable_v<BallisticStepParamsGpu> &&
			   std::is_standard_layout_v<BallisticStepParamsGpu> );
static_assert( std::is_trivially_copyable_v<BallisticColliderGpu> &&
			   std::is_standard_layout_v<BallisticColliderGpu> );
static_assert( std::is_trivially_copyable_v<ProjectileHitGpu> && std::is_standard_layout_v<ProjectileHitGpu> );
static_assert( std::is_trivially_copyable_v<ProjectileRocketBurnGpu> &&
			   std::is_standard_layout_v<ProjectileRocketBurnGpu> );
#endif

namespace bal_detail {

ORRA_BAL_INLINE float bAbs( float x ) ORRA_BAL_NOEXCEPT {
#ifdef __METAL_VERSION__
	return metal::precise::abs( x );
#else
	return std::fabs( x );
#endif
}

ORRA_BAL_INLINE float bMin( float a, float b ) ORRA_BAL_NOEXCEPT {
#ifdef __METAL_VERSION__
	return metal::precise::min( a, b );
#else
	return std::min( a, b );
#endif
}

ORRA_BAL_INLINE float bMax( float a, float b ) ORRA_BAL_NOEXCEPT {
#ifdef __METAL_VERSION__
	return metal::precise::max( a, b );
#else
	return std::max( a, b );
#endif
}

ORRA_BAL_INLINE float bClamp( float x, float lo, float hi ) ORRA_BAL_NOEXCEPT {
	return bMin( hi, bMax( lo, x ) );
}

ORRA_BAL_INLINE float bSqrt( float x ) ORRA_BAL_NOEXCEPT {
#ifdef __METAL_VERSION__
	return metal::precise::sqrt( bMax( 0.0f, x ) );
#else
	return std::sqrt( bMax( 0.0f, x ) );
#endif
}

ORRA_BAL_INLINE float bExp( float x ) ORRA_BAL_NOEXCEPT {
#ifdef __METAL_VERSION__
	return metal::precise::exp( bClamp( x, -80.0f, 80.0f ) );
#else
	return std::exp( bClamp( x, -80.0f, 80.0f ) );
#endif
}

ORRA_BAL_INLINE float bLog( float x ) ORRA_BAL_NOEXCEPT {
#ifdef __METAL_VERSION__
	return metal::precise::log( bMax( 1.0e-12f, x ) );
#else
	return std::log( bMax( 1.0e-12f, x ) );
#endif
}

ORRA_BAL_INLINE float bPowPos( float base, float exponent ) ORRA_BAL_NOEXCEPT {
#ifdef __METAL_VERSION__
	return metal::precise::pow( bMax( 1.0e-12f, base ), exponent );
#else
	return std::pow( bMax( 1.0e-12f, base ), exponent );
#endif
}

ORRA_BAL_INLINE float bLog10( float x ) ORRA_BAL_NOEXCEPT {
#ifdef __METAL_VERSION__
	return metal::precise::log10( bMax( 1.0e-12f, x ) );
#else
	return std::log10( bMax( 1.0e-12f, x ) );
#endif
}

ORRA_BAL_INLINE float bSin( float x ) ORRA_BAL_NOEXCEPT {
#ifdef __METAL_VERSION__
	return metal::precise::sin( x );
#else
	return std::sin( x );
#endif
}

ORRA_BAL_INLINE float bAcos( float x ) ORRA_BAL_NOEXCEPT {
#ifdef __METAL_VERSION__
	return metal::precise::acos( bClamp( x, -1.0f, 1.0f ) );
#else
	return std::acos( bClamp( x, -1.0f, 1.0f ) );
#endif
}

ORRA_BAL_INLINE bool bIsFinite( float x ) ORRA_BAL_NOEXCEPT {
#ifdef __METAL_VERSION__
	return metal::isfinite( x );
#else
	return std::isfinite( x );
#endif
}

ORRA_BAL_INLINE float bFiniteOr( float x, float fallback ) ORRA_BAL_NOEXCEPT {
	return bIsFinite( x ) ? x : fallback;
}

ORRA_BAL_INLINE float bLerpTable( float x, ORRA_BAL_CONST_FLOAT_PTR xs, ORRA_BAL_CONST_FLOAT_PTR ys,
								  uint32_t count ) ORRA_BAL_NOEXCEPT {
	if ( x <= xs[0] ) {
		return ys[0];
	}
	if ( x >= xs[count - 1u] ) {
		return ys[count - 1u];
	}
	for ( uint32_t i = 0u; i + 1u < count; ++i ) {
		if ( x <= xs[i + 1u] ) {
			const float denom = bMax( 1.0e-6f, xs[i + 1u] - xs[i] );
			const float t = ( x - xs[i] ) / denom;
			return ys[i] + ( ys[i + 1u] - ys[i] ) * t;
		}
	}
	return ys[count - 1u];
}

ORRA_BAL_CONST uint32_t kDragTablePts = 14u;
ORRA_BAL_CONST float kDragMachGrid[kDragTablePts] = { 0.00f, 0.50f, 0.80f, 0.90f, 0.95f, 1.00f, 1.05f,
													  1.15f, 1.30f, 1.60f, 2.00f, 3.00f, 5.00f, 10.0f };
ORRA_BAL_CONST float kDragCdG1[kDragTablePts] = { 0.262f, 0.203f, 0.235f, 0.294f, 0.363f, 0.480f, 0.557f,
												  0.625f, 0.659f, 0.640f, 0.593f, 0.513f, 0.455f, 0.420f };
ORRA_BAL_CONST float kDragCdG7[kDragTablePts] = { 0.120f, 0.120f, 0.132f, 0.160f, 0.205f, 0.340f, 0.408f,
												  0.402f, 0.377f, 0.335f, 0.298f, 0.242f, 0.195f, 0.165f };
ORRA_BAL_CONST float kDragCdSph[kDragTablePts] = { 0.470f, 0.470f, 0.520f, 0.610f, 0.720f, 0.840f, 0.930f,
												   0.980f, 1.010f, 0.990f, 0.950f, 0.920f, 0.900f, 0.890f };
ORRA_BAL_CONST float kDragCdArr[kDragTablePts] = { 1.45f, 1.52f, 1.68f, 1.85f, 2.05f, 2.25f, 2.35f,
												   2.30f, 2.15f, 1.95f, 1.80f, 1.65f, 1.55f, 1.50f };
ORRA_BAL_CONST float kDragCdFrag[kDragTablePts] = { 1.18f, 1.22f, 1.35f, 1.52f, 1.72f, 1.92f, 2.04f,
													1.98f, 1.82f, 1.62f, 1.46f, 1.34f, 1.26f, 1.22f };
ORRA_BAL_CONST float kDragCdHyp[kDragTablePts] = { 0.110f, 0.110f, 0.125f, 0.155f, 0.195f, 0.285f, 0.310f,
												   0.290f, 0.255f, 0.215f, 0.180f, 0.140f, 0.118f, 0.105f };

ORRA_BAL_INLINE void testCapsuleEndcapSphere( float p0X, float p0Y, float p0Z, float dX, float dY, float dZ,
											  float segLenSq, float cX, float cY, float cZ, float rSq,
											  ORRA_BAL_THREAD bool& hit, ORRA_BAL_THREAD float& bestT,
											  ORRA_BAL_THREAD float& bestNx, ORRA_BAL_THREAD float& bestNy,
											  ORRA_BAL_THREAD float& bestNz ) ORRA_BAL_NOEXCEPT {
	const float mX = p0X - cX;
	const float mY = p0Y - cY;
	const float mZ = p0Z - cZ;
	const float halfB = mX * dX + mY * dY + mZ * dZ;
	const float tC = -halfB / segLenSq;
	const float qX = mX + dX * tC;
	const float qY = mY + dY * tC;
	const float qZ = mZ + dZ * tC;
	const float perpSq = qX * qX + qY * qY + qZ * qZ;
	if ( perpSq > rSq ) {
		return;
	}
	const float dt = bSqrt( ( rSq - perpSq ) / segLenSq );
	const float tEnter = tC - dt;
	if ( tEnter < 0.0f || tEnter > 1.0f || tEnter >= bestT ) {
		return;
	}
	const float hx = ( p0X + dX * tEnter ) - cX;
	const float hy = ( p0Y + dY * tEnter ) - cY;
	const float hz = ( p0Z + dZ * tEnter ) - cZ;
	const float invH = 1.0f / bMax( 1.0e-6f, bSqrt( hx * hx + hy * hy + hz * hz ) );
	hit = true;
	bestT = tEnter;
	bestNx = hx * invH;
	bestNy = hy * invH;
	bestNz = hz * invH;
}

} // namespace bal_detail

// ISA barometric air density [kg/m^3] accounting for altitude, temperature, pressure, and humidity.
ORRA_BAL_NODISCARD ORRA_BAL_INLINE float
evalAirDensityKgM3( float altitudeM, float temperatureK, float relativeHumidity01,
					float seaLevelPressurePa = kBalStdAtmPa ) ORRA_BAL_NOEXCEPT {
	using namespace bal_detail;
	const float alt = bClamp( bFiniteOr( altitudeM, 0.0f ), -500.0f, 30000.0f );
	const float T = bClamp( bFiniteOr( temperatureK, kBalStdTempK ), 180.0f, 400.0f );
	const float rh = bClamp( bFiniteOr( relativeHumidity01, 0.5f ), 0.0f, 1.0f );
	const float p0 = bClamp( bFiniteOr( seaLevelPressurePa, kBalStdAtmPa ), 20000.0f, 120000.0f );

	// Tropospheric lapse pressure scaling (lapse rate L = 0.0065 K/m).
	const float tempRatio = bMax( 0.1f, 1.0f - ( 0.0065f * alt ) / kBalStdTempK );
	const float pTotal = p0 * bPowPos( tempRatio, 5.25588f );

	// Tetens saturation vapor pressure (Pa) for moist air density reduction.
	const float tempC = T - kBalZeroCelsiusK;
	const float pSat = 610.78f * bExp( ( 17.27f * tempC ) / bMax( 10.0f, tempC + 237.3f ) );
	const float pVapor = bMin( pTotal * 0.25f, rh * pSat );
	const float pDry = bMax( 100.0f, pTotal - pVapor );
	return ( pDry / ( kBalGasConstantDryAir * T ) ) + ( pVapor / ( kBalGasConstantVapor * T ) );
}

// Speed of sound in humid air [m/s].
ORRA_BAL_NODISCARD ORRA_BAL_INLINE float evalSpeedOfSoundMps( float temperatureK,
															  float relativeHumidity01 ) ORRA_BAL_NOEXCEPT {
	using namespace bal_detail;
	const float T = bClamp( bFiniteOr( temperatureK, kBalStdTempK ), 180.0f, 400.0f );
	const float rh = bClamp( bFiniteOr( relativeHumidity01, 0.5f ), 0.0f, 1.0f );
	// Humid air has slightly lower molar mass (~0.15% to 0.4% faster sound speed at warm temps).
	const float humidityFactor = 1.0f + 0.0032f * rh * bClamp( ( T - 260.0f ) / 60.0f, 0.0f, 1.5f );
	return bSqrt( kBalAirGamma * kBalGasConstantDryAir * T ) * humidityFactor;
}

// Mach-dependent drag coefficient Cd(M) across 6 ballistic drag standards (Mach 0..10).
ORRA_BAL_NODISCARD ORRA_BAL_INLINE float evalDragCoefficientCd( uint32_t dragModel,
																float mach ) ORRA_BAL_NOEXCEPT {
	using namespace bal_detail;
	const float m = bClamp( bFiniteOr( mach, 0.0f ), 0.0f, 12.0f );
	switch ( dragModel ) {
		case kDragModelG1:
			return bLerpTable( m, kDragMachGrid, kDragCdG1, kDragTablePts );
		case kDragModelG7:
			return bLerpTable( m, kDragMachGrid, kDragCdG7, kDragTablePts );
		case kDragModelSpherical:
			return bLerpTable( m, kDragMachGrid, kDragCdSph, kDragTablePts );
		case kDragModelArrowBolt:
			return bLerpTable( m, kDragMachGrid, kDragCdArr, kDragTablePts );
		case kDragModelShrapnelIrregular:
			return bLerpTable( m, kDragMachGrid, kDragCdFrag, kDragTablePts );
		case kDragModelHypersonicSlender:
			return bLerpTable( m, kDragMachGrid, kDragCdHyp, kDragTablePts );
		default:
			return 0.5f;
	}
}

// Yaw-angle drag multiplier: stable point-forward flight -> 1.0, 90-deg tumble -> up to maxYawDragMultiplier.
ORRA_BAL_NODISCARD ORRA_BAL_INLINE float evalYawDragMultiplier( float yawDeg,
																float maxYawDragMultiplier ) ORRA_BAL_NOEXCEPT {
	using namespace bal_detail;
	const float clampedYaw = bClamp( bAbs( bFiniteOr( yawDeg, 0.0f ) ), 0.0f, 90.0f );
	const float s = bSin( clampedYaw * kBalDegToRad );
	const float multCap = bMax( 1.0f, bFiniteOr( maxYawDragMultiplier, 4.5f ) );
	return 1.0f + ( multCap - 1.0f ) * s * s;
}

// Don Miller gyroscopic stability factor Sg (SI inputs). Sg >= 1.5 is fully stable; Sg < 1.0 tumbles.
ORRA_BAL_NODISCARD ORRA_BAL_INLINE float evalMillerGyroStabilitySg( float massKg, float diameterM,
																	float lengthM, float twistMPerTurn,
																	float muzzleSpeedMps, float temperatureK,
																	float pressurePa ) ORRA_BAL_NOEXCEPT {
	using namespace bal_detail;
	if ( massKg <= 1.0e-6f || diameterM <= 1.0e-5f || lengthM <= 1.0e-5f || bAbs( twistMPerTurn ) <= 1.0e-5f ) {
		return 0.0f;
	}
	// Convert SI to Miller's native units (grains, inches, calibers, ft/s, degF, inHg).
	const float massGrains = massKg * 15432.3584f;
	const float dIn = diameterM * 39.3700787f;
	const float lCal = lengthM / diameterM;
	const float tCal = bAbs( twistMPerTurn ) / diameterM;
	const float vFps = bMax( 50.0f, muzzleSpeedMps * 3.2808399f );

	const float sgBase =
		( 30.0f * massGrains ) / ( tCal * tCal * dIn * dIn * dIn * lCal * ( 1.0f + lCal * lCal ) );
	const float velCorr = bPowPos( vFps / 2800.0f, 1.0f / 3.0f );
	const float tempF = ( bClamp( temperatureK, 180.0f, 400.0f ) - 273.15f ) * 1.8f + 32.0f;
	const float pressureInHg = bClamp( pressurePa, 20000.0f, 120000.0f ) * 0.00029529983f;
	const float atmCorr = ( ( tempF + 460.0f ) / 519.0f ) * ( 29.92f / bMax( 5.0f, pressureInHg ) );
	return sgBase * velCorr * atmCorr;
}

// Bryan Litz empirical gyroscopic spin-drift displacement [m] perpendicular to line of fire.
ORRA_BAL_NODISCARD ORRA_BAL_INLINE float evalSpinDriftMeters( float stabilitySg, float flightTimeSec,
															  float twistSign ) ORRA_BAL_NOEXCEPT {
	using namespace bal_detail;
	if ( stabilitySg <= 0.1f || flightTimeSec <= 0.0f ) {
		return 0.0f;
	}
	const float driftInches = 1.25f * ( stabilitySg + 1.2f ) * bPowPos( flightTimeSec, 1.83f );
	const float sign = ( twistSign < 0.0f ) ? -1.0f : 1.0f;
	return sign * driftInches * 0.0254f;
}

// Hypersonic stagnation shock temperature [K] on nose tip.
ORRA_BAL_NODISCARD ORRA_BAL_INLINE float evalStagnationTempK( float ambientTempK,
															  float mach ) ORRA_BAL_NOEXCEPT {
	using namespace bal_detail;
	const float m = bClamp( bFiniteOr( mach, 0.0f ), 0.0f, 20.0f );
	return bClamp( ambientTempK, 180.0f, 400.0f ) * ( 1.0f + 0.5f * ( kBalAirGamma - 1.0f ) * m * m );
}

// Evaluates separated supersonic Mach-cone N-wave crack vs delayed spherical muzzle-blast arrival.
ORRA_BAL_NODISCARD ORRA_BAL_INLINE AcousticArrivalResultGpu evalAcousticArrival(
	const ORRA_BAL_THREAD AcousticListenerQueryGpu& q, float projPosX, float projPosY, float projPosZ,
	float projVelX, float projVelY, float projVelZ, float projDiameterM ) ORRA_BAL_NOEXCEPT {
	using namespace bal_detail;
	AcousticArrivalResultGpu out{};
	const float c = bMax( 100.0f, bFiniteOr( q.speedOfSoundMps, 340.29f ) );

	const float dmX = q.listenerX - q.muzzleX;
	const float dmY = q.listenerY - q.muzzleY;
	const float dmZ = q.listenerZ - q.muzzleZ;
	const float muzzleDist = bSqrt( dmX * dmX + dmY * dmY + dmZ * dmZ );
	out.muzzleArrivalSec = q.fireTimeSec + muzzleDist / c;
	const float spreadLossDb = 20.0f * bLog10( bMax( 1.0f, muzzleDist ) );
	out.muzzleSplDb = bMax( 0.0f, q.muzzleSplAt1mDb - q.suppressorAttenuationDb - spreadLossDb );

	const float speed = bSqrt( projVelX * projVelX + projVelY * projVelY + projVelZ * projVelZ );
	const float mach = speed / c;
	out.localMach = mach;

	if ( mach <= 1.02f || speed <= 1.0f ) {
		out.hasBallisticCrack = 0u;
		out.crackArrivalSec = -1.0f;
		out.crackOverpressurePa = 0.0f;
		out.crackSplDb = 0.0f;
		out.closestApproachDistM = muzzleDist;
		return out;
	}

	const float invSpeed = 1.0f / speed;
	const float dirX = projVelX * invSpeed;
	const float dirY = projVelY * invSpeed;
	const float dirZ = projVelZ * invSpeed;

	// Project listener onto flight line anchored at muzzle along current velocity vector.
	const float alongDist = dmX * dirX + dmY * dirY + dmZ * dirZ;
	const float perpX = dmX - alongDist * dirX;
	const float perpY = dmY - alongDist * dirY;
	const float perpZ = dmZ - alongDist * dirZ;
	const float missDist = bMax( 0.25f, bSqrt( perpX * perpX + perpY * perpY + perpZ * perpZ ) );
	out.closestApproachDistM = missDist;

	// Mach cone emission point precedes closest approach by missDist / sqrt(M^2 - 1).
	const float beta = bSqrt( bMax( 1.0e-4f, mach * mach - 1.0f ) );
	const float emitDistAlong = alongDist - missDist / beta;
	if ( emitDistAlong <= 0.0f ) {
		// Listener is behind the muzzle cone; check current projectile point as fallback.
		const float dpX = q.listenerX - projPosX;
		const float dpY = q.listenerY - projPosY;
		const float dpZ = q.listenerZ - projPosZ;
		const float curDist = bSqrt( dpX * dpX + dpY * dpY + dpZ * dpZ );
		out.hasBallisticCrack = 0u;
		out.crackArrivalSec = -1.0f;
		out.crackOverpressurePa = 0.0f;
		out.crackSplDb = 0.0f;
		out.closestApproachDistM = curDist;
		return out;
	}

	const float tEmit = emitDistAlong / speed;
	const float acousticRayDist = missDist * ( mach / beta );
	out.crackArrivalSec = q.fireTimeSec + tEmit + acousticRayDist / c;
	out.hasBallisticCrack = 1u;

	// Whitham ballistic N-wave shock overpressure (Pa) scaled to ambient 101.325 kPa.
	const float d = bMax( 0.002f, projDiameterM );
	const float len = bMax( d, q.projectileLengthM );
	const float whitham = 0.53f * kBalStdAtmPa * bPowPos( mach * mach - 1.0f, 0.125f ) *
						  ( d / ( bPowPos( len, 0.25f ) * bPowPos( missDist, 0.75f ) ) );
	out.crackOverpressurePa = bClamp( whitham, 0.0f, 50000.0f );
	out.crackSplDb =
		( out.crackOverpressurePa > 1.0e-4f ) ? ( 20.0f * bLog10( out.crackOverpressurePa / 2.0e-5f ) ) : 0.0f;
	return out;
}

namespace bal_detail {

// Separates non-drag accelerations (gravity, Magnus, Coriolis, thrust) from the quadratic aerodynamic
// drag coefficient k [1/m] where a_drag = -k * |v_rel| * v_rel.
ORRA_BAL_INLINE void computeBallisticDragAndForces( const ORRA_BAL_THREAD ProjectileStateGpu& p,
													const ORRA_BAL_THREAD BallisticStepParamsGpu& params,
													float velX, float velY, float velZ, float thrustAccelMps2,
													ORRA_BAL_THREAD float& outNonDragAx,
													ORRA_BAL_THREAD float& outNonDragAy,
													ORRA_BAL_THREAD float& outNonDragAz,
													ORRA_BAL_THREAD float& outDragK ) ORRA_BAL_NOEXCEPT {
	const float relX = velX - params.windX;
	const float relY = velY - params.windY;
	const float relZ = velZ - params.windZ;
	const float relSpeedSq = relX * relX + relY * relY + relZ * relZ;
	const float relSpeed = bSqrt( relSpeedSq );

	float ax = params.gravityX;
	float ay = params.gravityY;
	float az = params.gravityZ;
	float dragK = 0.0f;

	if ( relSpeed > 1.0e-4f ) {
		const float c = bMax( 100.0f, params.speedOfSoundMps );
		const float mach = relSpeed / c;
		const uint32_t dragModel = unpackProjDragModel( p.packedMeta );
		const float cd = evalDragCoefficientCd( dragModel, mach );
		const float yawMult = evalYawDragMultiplier( p.yawDeg, params.maxYawDragMultiplier );

		// Quadratic drag coefficient k = 0.5 * rho * Cd * yawMult * (A_ref / m) [1/m].
		const float mass = bMax( 1.0e-5f, p.massKg );
		const float area = 0.25f * kBalPi * bMax( 1.0e-6f, p.diameterM * p.diameterM );
		const float invSectional = ( p.ballisticCoeffKgM2 > 1.0e-3f )
									   ? ( ( 0.25f * kBalPi ) / p.ballisticCoeffKgM2 )
									   : ( area / mass );
		dragK = 0.5f * bMax( 0.0f, params.airDensityKgM3 ) * cd * yawMult * invSectional;

		// Magnus cross-force due to axial spin in crosswind / pitch: F_M proportional to omega x v_rel.
		if ( ( params.stepFlags & kStepFlagEnableMagnus ) != 0u && bAbs( p.spinRateRadPerS ) > 1.0f ) {
			const float speed = bSqrt( velX * velX + velY * velY + velZ * velZ );
			if ( speed > 1.0f ) {
				const float invS = 1.0f / speed;
				const float spinAxisX = velX * invS;
				const float spinAxisY = velY * invS;
				const float spinAxisZ = velZ * invS;
				const float cx = spinAxisY * relZ - spinAxisZ * relY;
				const float cy = spinAxisZ * relX - spinAxisX * relZ;
				const float cz = spinAxisX * relY - spinAxisY * relX;
				const float radius = 0.5f * bMax( 1.0e-4f, p.diameterM );
				const float spinRatio = bClamp( ( p.spinRateRadPerS * radius ) / relSpeed, -1.5f, 1.5f );
				const float magnusScale = 0.5f * bMax( 0.0f, params.airDensityKgM3 ) * area *
										  params.magnusLiftCoeff * spinRatio / mass;
				ax += magnusScale * cx;
				ay += magnusScale * cy;
				az += magnusScale * cz;
			}
		}
	}

	// Earth Coriolis acceleration: a_cor = -2 * (Omega x v) in local ENU (X=East, Y=North, Z=Up).
	if ( ( params.stepFlags & kStepFlagEnableCoriolis ) != 0u ) {
		const float omegaY = kBalEarthOmegaRadPerS * params.coriolisCosLat;
		const float omegaZ = kBalEarthOmegaRadPerS * params.coriolisSinLat;
		ax += -2.0f * ( omegaY * velZ - omegaZ * velY );
		ay += -2.0f * ( omegaZ * velX );
		az += -2.0f * ( -omegaY * velX );
	}

	// Optional rocket sustainer thrust along instantaneous velocity axis.
	if ( thrustAccelMps2 > 0.0f ) {
		const float speed = bSqrt( velX * velX + velY * velY + velZ * velZ );
		if ( speed > 1.0e-3f ) {
			const float invS = 1.0f / speed;
			ax += thrustAccelMps2 * velX * invS;
			ay += thrustAccelMps2 * velY * invS;
			az += thrustAccelMps2 * velZ * invS;
		}
	}

	outNonDragAx = bFiniteOr( ax, 0.0f );
	outNonDragAy = bFiniteOr( ay, 0.0f );
	outNonDragAz = bFiniteOr( az, 0.0f );
	outDragK = bFiniteOr( bMax( 0.0f, dragK ), 0.0f );
}

} // namespace bal_detail

// Compute net 6-DOF aerodynamic + gravitational + Magnus + Coriolis acceleration [m/s^2].
ORRA_BAL_INLINE void computeBallisticAcceleration( const ORRA_BAL_THREAD ProjectileStateGpu& p,
												   const ORRA_BAL_THREAD BallisticStepParamsGpu& params,
												   float velX, float velY, float velZ, float thrustAccelMps2,
												   ORRA_BAL_THREAD float& outAx, ORRA_BAL_THREAD float& outAy,
												   ORRA_BAL_THREAD float& outAz ) ORRA_BAL_NOEXCEPT {
	using namespace bal_detail;
	float ax = 0.0f, ay = 0.0f, az = 0.0f, dragK = 0.0f;
	computeBallisticDragAndForces( p, params, velX, velY, velZ, thrustAccelMps2, ax, ay, az, dragK );
	const float relX = velX - params.windX;
	const float relY = velY - params.windY;
	const float relZ = velZ - params.windZ;
	const float relSpeed = bSqrt( relX * relX + relY * relY + relZ * relZ );
	const float dragMag = dragK * relSpeed;
	outAx = bFiniteOr( ax - dragMag * relX, 0.0f );
	outAy = bFiniteOr( ay - dragMag * relY, 0.0f );
	outAz = bFiniteOr( az - dragMag * relZ, 0.0f );
}

// Analytical continuous swept-segment [p0 -> p1] intersection against a BallisticColliderGpu.
// Guarantees zero tunneling at arbitrary Mach speeds.
ORRA_BAL_NODISCARD ORRA_BAL_INLINE bool
intersectSweptSegmentCollider( float p0X, float p0Y, float p0Z, float p1X, float p1Y, float p1Z,
							   const ORRA_BAL_THREAD BallisticColliderGpu& col, ORRA_BAL_THREAD float& outT,
							   ORRA_BAL_THREAD float& outNx, ORRA_BAL_THREAD float& outNy,
							   ORRA_BAL_THREAD float& outNz ) ORRA_BAL_NOEXCEPT {
	using namespace bal_detail;
	const float dX = p1X - p0X;
	const float dY = p1Y - p0Y;
	const float dZ = p1Z - p0Z;
	const float segLenSq = dX * dX + dY * dY + dZ * dZ;
	if ( segLenSq <= 1.0e-12f ) {
		return false;
	}

	switch ( col.shapeKind ) {
		case kColliderBoxAabb: {
			float tMin = 0.0f;
			float tMax = 1.0f;
			float nX = 0.0f, nY = 0.0f, nZ = 1.0f;

			// X slab
			if ( bAbs( dX ) < 1.0e-9f ) {
				if ( p0X < col.p0X || p0X > col.p1X ) {
					return false;
				}
			} else {
				const float inv = 1.0f / dX;
				float t1 = ( col.p0X - p0X ) * inv;
				float t2 = ( col.p1X - p0X ) * inv;
				float sgn = -1.0f;
				if ( t1 > t2 ) {
					const float tmp = t1;
					t1 = t2;
					t2 = tmp;
					sgn = 1.0f;
				}
				if ( t1 > tMin ) {
					tMin = t1;
					nX = sgn;
					nY = 0.0f;
					nZ = 0.0f;
				}
				tMax = bMin( tMax, t2 );
				if ( tMin > tMax ) {
					return false;
				}
			}

			// Y slab
			if ( bAbs( dY ) < 1.0e-9f ) {
				if ( p0Y < col.p0Y || p0Y > col.p1Y ) {
					return false;
				}
			} else {
				const float inv = 1.0f / dY;
				float t1 = ( col.p0Y - p0Y ) * inv;
				float t2 = ( col.p1Y - p0Y ) * inv;
				float sgn = -1.0f;
				if ( t1 > t2 ) {
					const float tmp = t1;
					t1 = t2;
					t2 = tmp;
					sgn = 1.0f;
				}
				if ( t1 > tMin ) {
					tMin = t1;
					nX = 0.0f;
					nY = sgn;
					nZ = 0.0f;
				}
				tMax = bMin( tMax, t2 );
				if ( tMin > tMax ) {
					return false;
				}
			}

			// Z slab
			if ( bAbs( dZ ) < 1.0e-9f ) {
				if ( p0Z < col.p0Z || p0Z > col.p1Z ) {
					return false;
				}
			} else {
				const float inv = 1.0f / dZ;
				float t1 = ( col.p0Z - p0Z ) * inv;
				float t2 = ( col.p1Z - p0Z ) * inv;
				float sgn = -1.0f;
				if ( t1 > t2 ) {
					const float tmp = t1;
					t1 = t2;
					t2 = tmp;
					sgn = 1.0f;
				}
				if ( t1 > tMin ) {
					tMin = t1;
					nX = 0.0f;
					nY = 0.0f;
					nZ = sgn;
				}
				tMax = bMin( tMax, t2 );
				if ( tMin > tMax ) {
					return false;
				}
			}

			outT = bClamp( tMin, 0.0f, 1.0f );
			outNx = nX;
			outNy = nY;
			outNz = nZ;
			return true;
		}

		case kColliderPlaneSlab: {
			const float nLen =
				bSqrt( col.normalX * col.normalX + col.normalY * col.normalY + col.normalZ * col.normalZ );
			if ( nLen <= 1.0e-6f ) {
				return false;
			}
			const float invN = 1.0f / nLen;
			const float nX = col.normalX * invN;
			const float nY = col.normalY * invN;
			const float nZ = col.normalZ * invN;
			const float halfThick = 0.5f * bMax( 1.0e-4f, col.thicknessM );

			const float s0 = ( p0X - col.p0X ) * nX + ( p0Y - col.p0Y ) * nY + ( p0Z - col.p0Z ) * nZ;
			const float denom = dX * nX + dY * nY + dZ * nZ;

			float tEnter = 0.0f;
			float hitSign = ( s0 >= 0.0f ) ? 1.0f : -1.0f;
			if ( bAbs( denom ) < 1.0e-8f ) {
				if ( bAbs( s0 ) > halfThick ) {
					return false;
				}
				tEnter = 0.0f;
			} else {
				float tA = ( -halfThick - s0 ) / denom;
				float tB = ( halfThick - s0 ) / denom;
				float sA = -1.0f;
				float sB = 1.0f;
				if ( tA > tB ) {
					const float tmp = tA;
					tA = tB;
					tB = tmp;
					const float stmp = sA;
					sA = sB;
					sB = stmp;
				}
				if ( tB < 0.0f || tA > 1.0f ) {
					return false;
				}
				tEnter = bClamp( tA, 0.0f, 1.0f );
				hitSign = sA;
			}

			// Optional lateral disk/square half-width bound (radiusOrHalfWidth <= 0 means infinite plane).
			if ( col.radiusOrHalfWidth > 0.0f ) {
				const float hx = ( p0X + dX * tEnter ) - col.p0X;
				const float hy = ( p0Y + dY * tEnter ) - col.p0Y;
				const float hz = ( p0Z + dZ * tEnter ) - col.p0Z;
				const float hDotN = hx * nX + hy * nY + hz * nZ;
				const float tx = hx - hDotN * nX;
				const float ty = hy - hDotN * nY;
				const float tz = hz - hDotN * nZ;
				if ( tx * tx + ty * ty + tz * tz > col.radiusOrHalfWidth * col.radiusOrHalfWidth ) {
					return false;
				}
			}

			outT = tEnter;
			outNx = nX * hitSign;
			outNy = nY * hitSign;
			outNz = nZ * hitSign;
			return true;
		}

		case kColliderSphere: {
			const float r = bMax( 1.0e-5f, col.radiusOrHalfWidth );
			const float mX = p0X - col.p0X;
			const float mY = p0Y - col.p0Y;
			const float mZ = p0Z - col.p0Z;
			const float a = segLenSq;
			const float b = 2.0f * ( mX * dX + mY * dY + mZ * dZ );
			const float c = ( mX * mX + mY * mY + mZ * mZ ) - r * r;
			const float disc = b * b - 4.0f * a * c;
			if ( disc < 0.0f ) {
				return false;
			}
			const float sqrtDisc = bSqrt( disc );
			const float t1 = ( -b - sqrtDisc ) / ( 2.0f * a );
			const float t2 = ( -b + sqrtDisc ) / ( 2.0f * a );
			if ( t2 < 0.0f || t1 > 1.0f ) {
				return false;
			}
			const float tHit = bClamp( t1, 0.0f, 1.0f );
			const float hx = ( p0X + dX * tHit ) - col.p0X;
			const float hy = ( p0Y + dY * tHit ) - col.p0Y;
			const float hz = ( p0Z + dZ * tHit ) - col.p0Z;
			const float invR = 1.0f / bMax( 1.0e-6f, bSqrt( hx * hx + hy * hy + hz * hz ) );
			outT = tHit;
			outNx = hx * invR;
			outNy = hy * invR;
			outNz = hz * invR;
			return true;
		}

		case kColliderCapsule: {
			// Exact analytical ray-segment [p0, p1] vs capsule surface intersection (finite open cylinder + 2
			// endcap spheres).
			const float r = bMax( 1.0e-5f, col.radiusOrHalfWidth );
			const float rSq = r * r;
			const float uX = col.p1X - col.p0X;
			const float uY = col.p1Y - col.p0Y;
			const float uZ = col.p1Z - col.p0Z;
			const float uu = uX * uX + uY * uY + uZ * uZ;
			const float wX = p0X - col.p0X;
			const float wY = p0Y - col.p0Y;
			const float wZ = p0Z - col.p0Z;

			const float s0 =
				( uu > 1.0e-12f ) ? bClamp( ( wX * uX + wY * uY + wZ * uZ ) / uu, 0.0f, 1.0f ) : 0.0f;
			const float v0X = wX - uX * s0;
			const float v0Y = wY - uY * s0;
			const float v0Z = wZ - uZ * s0;
			const float v0Sq = v0X * v0X + v0Y * v0Y + v0Z * v0Z;
			if ( v0Sq <= rSq ) {
				outT = 0.0f;
				if ( v0Sq > 1.0e-12f ) {
					const float invV0 = 1.0f / bSqrt( v0Sq );
					outNx = v0X * invV0;
					outNy = v0Y * invV0;
					outNz = v0Z * invV0;
				} else {
					const float invD = 1.0f / bMax( 1.0e-6f, bSqrt( segLenSq ) );
					outNx = -dX * invD;
					outNy = -dY * invD;
					outNz = -dZ * invD;
				}
				return true;
			}

			bool hit = false;
			float bestT = 2.0f;
			float bestNx = 0.0f;
			float bestNy = 0.0f;
			float bestNz = 1.0f;

			if ( uu > 1.0e-12f ) {
				const float uLen = bSqrt( uu );
				const float invULen = 1.0f / uLen;
				const float axX = uX * invULen;
				const float axY = uY * invULen;
				const float axZ = uZ * invULen;

				const float dDotA = dX * axX + dY * axY + dZ * axZ;
				const float wDotA = wX * axX + wY * axY + wZ * axZ;

				const float dPerpX = dX - axX * dDotA;
				const float dPerpY = dY - axY * dDotA;
				const float dPerpZ = dZ - axZ * dDotA;
				const float wPerpX = wX - axX * wDotA;
				const float wPerpY = wY - axY * wDotA;
				const float wPerpZ = wZ - axZ * wDotA;

				const float aCyl = dPerpX * dPerpX + dPerpY * dPerpY + dPerpZ * dPerpZ;
				if ( aCyl > 1.0e-12f ) {
					const float halfBCyl = wPerpX * dPerpX + wPerpY * dPerpY + wPerpZ * dPerpZ;
					const float tC = -halfBCyl / aCyl;
					const float qX = wPerpX + dPerpX * tC;
					const float qY = wPerpY + dPerpY * tC;
					const float qZ = wPerpZ + dPerpZ * tC;
					const float perpSq = qX * qX + qY * qY + qZ * qZ;
					if ( perpSq <= rSq ) {
						const float dt = bSqrt( ( rSq - perpSq ) / aCyl );
						const float tEnter = tC - dt;
						if ( tEnter >= 0.0f && tEnter <= 1.0f ) {
							const float axial = wDotA + dDotA * tEnter;
							if ( axial >= 0.0f && axial <= uLen ) {
								const float nX = wPerpX + dPerpX * tEnter;
								const float nY = wPerpY + dPerpY * tEnter;
								const float nZ = wPerpZ + dPerpZ * tEnter;
								const float invN = 1.0f / bMax( 1.0e-6f, bSqrt( nX * nX + nY * nY + nZ * nZ ) );
								hit = true;
								bestT = tEnter;
								bestNx = nX * invN;
								bestNy = nY * invN;
								bestNz = nZ * invN;
							}
						}
					}
				}
			}

			testCapsuleEndcapSphere( p0X, p0Y, p0Z, dX, dY, dZ, segLenSq, col.p0X, col.p0Y, col.p0Z, rSq, hit,
									 bestT, bestNx, bestNy, bestNz );
			if ( uu > 1.0e-12f ) {
				testCapsuleEndcapSphere( p0X, p0Y, p0Z, dX, dY, dZ, segLenSq, col.p1X, col.p1Y, col.p1Z, rSq,
										 hit, bestT, bestNx, bestNy, bestNz );
			}

			if ( !hit ) {
				return false;
			}
			outT = bestT;
			outNx = bestNx;
			outNy = bestNy;
			outNz = bestNz;
			return true;
		}

		default:
			return false;
	}
}

// Default rocket sustainer burn parameters by FirearmClass when no explicit per-projectile burn entry is supplied.
ORRA_BAL_NODISCARD ORRA_BAL_INLINE ProjectileRocketBurnGpu
defaultRocketBurnForWeaponClass( uint32_t weaponClass, float fallbackMassKg ) ORRA_BAL_NOEXCEPT {
	ProjectileRocketBurnGpu b;
	if ( weaponClass == kWeaponRocketLauncherRpg ) {
		b.rocketThrustN = 450.0f;
		b.rocketMassFlowKgPerS = 0.50f;
		b.dryMassKg = 1.75f;
	} else if ( weaponClass == kWeaponGuidedMissile ) {
		b.rocketThrustN = 980.0f;
		b.rocketMassFlowKgPerS = 0.75f;
		b.dryMassKg = 8.4f;
	} else {
		b.rocketThrustN = 0.0f;
		b.rocketMassFlowKgPerS = 0.0f;
		b.dryMassKg = bal_detail::bMax( 0.01f, fallbackMassKg );
	}
	b.pad0 = 0.0f;
	return b;
}

// Shared rocket burn-phase thrust & propellant mass depletion step (identical on C++20 CPU & Metal 3.1 GPU).
// Returns instantaneous rocket thrust acceleration [m/s^2] to feed into stepProjectileRk2().
ORRA_BAL_NODISCARD ORRA_BAL_INLINE float
advanceRocketBurnState( ORRA_BAL_THREAD ProjectileStateGpu& p,
						const ORRA_BAL_THREAD BallisticStepParamsGpu& params,
						const ORRA_BAL_THREAD ProjectileRocketBurnGpu& burn ) ORRA_BAL_NOEXCEPT {
	using namespace bal_detail;
	uint32_t flags = unpackProjFlags( p.packedMeta );
	if ( ( params.stepFlags & kStepFlagEnableRocketThrust ) == 0u || ( flags & kProjFlagRocketBurning ) == 0u ||
		 p.burnTimeRemainingSec <= 0.0f ) {
		return 0.0f;
	}
	const float dt = bClamp( bFiniteOr( params.dtSec, 0.0f ), 0.0f, 0.05f );
	if ( dt <= 0.0f ) {
		return 0.0f;
	}
	float thrustN = burn.rocketThrustN;
	float massFlow = burn.rocketMassFlowKgPerS;
	float dryMass = burn.dryMassKg;
	if ( thrustN <= 0.0f ) {
		const ProjectileRocketBurnGpu def =
			defaultRocketBurnForWeaponClass( unpackProjWeaponClass( p.packedMeta ), p.massKg );
		thrustN = def.rocketThrustN;
		massFlow = def.rocketMassFlowKgPerS;
		dryMass = def.dryMassKg;
	}
	if ( thrustN <= 0.0f ) {
		return 0.0f;
	}
	const float burnDt = bMin( dt, p.burnTimeRemainingSec );
	const float thrustAccel = thrustN / bMax( 0.01f, p.massKg );
	const float clampedDry = bMax( 0.01f, dryMass );
	p.massKg = bMax( clampedDry, p.massKg - bMax( 0.0f, massFlow ) * burnDt );
	p.burnTimeRemainingSec = bMax( 0.0f, p.burnTimeRemainingSec - dt );
	if ( p.burnTimeRemainingSec <= 0.0f ) {
		flags &= ~kProjFlagRocketBurning;
		p.packedMeta = setProjFlags( p.packedMeta, flags );
	}
	return thrustAccel;
}

// Shared RK2 midpoint 6-DOF ballistic step executed identically on C++20 CPU and Metal 3.1 GPU.
ORRA_BAL_INLINE void stepProjectileRk2( ORRA_BAL_THREAD ProjectileStateGpu& p,
										const ORRA_BAL_THREAD BallisticStepParamsGpu& params,
										float thrustAccelMps2, ORRA_BAL_THREAD float& outPrevX,
										ORRA_BAL_THREAD float& outPrevY,
										ORRA_BAL_THREAD float& outPrevZ ) ORRA_BAL_NOEXCEPT {
	using namespace bal_detail;
	outPrevX = p.posX;
	outPrevY = p.posY;
	outPrevZ = p.posZ;

	uint32_t flags = unpackProjFlags( p.packedMeta );
	if ( ( flags & kProjFlagActive ) == 0u ) {
		return;
	}

	const float dt = bClamp( bFiniteOr( params.dtSec, 0.0f ), 0.0f, 0.05f );
	if ( dt <= 0.0f ) {
		return;
	}

	// Stage 1: evaluate non-drag accelerations and quadratic drag coefficient k1 at v0.
	float a1x = 0.0f, a1y = 0.0f, a1z = 0.0f, k1 = 0.0f;
	computeBallisticDragAndForces( p, params, p.velX, p.velY, p.velZ, thrustAccelMps2, a1x, a1y, a1z, k1 );

	// Strang-split analytic quadratic-drag RK2: unconditionally stable for arbitrary drag stiffness
	// (including tiny Mott shrapnel at Mach 5+ where explicit RK2 diverges for k*|u|*dt > 2) while
	// preserving exact 2nd-order accuracy across gravity, wind, Magnus, Coriolis, thrust, and Cd(M).
	const float halfDt = 0.5f * dt;
	const float uStarX = ( p.velX + halfDt * a1x ) - params.windX;
	const float uStarY = ( p.velY + halfDt * a1y ) - params.windY;
	const float uStarZ = ( p.velZ + halfDt * a1z ) - params.windZ;
	const float uStarSpeed = bSqrt( uStarX * uStarX + uStarY * uStarY + uStarZ * uStarZ );

	const float midScale = 1.0f / ( 1.0f + k1 * uStarSpeed * halfDt );
	const float vmX = params.windX + uStarX * midScale;
	const float vmY = params.windY + uStarY * midScale;
	const float vmZ = params.windZ + uStarZ * midScale;

	// Stage 2: evaluate midpoint Mach drag coefficient k2 and non-drag forces a2 at vm.
	float a2x = 0.0f, a2y = 0.0f, a2z = 0.0f, k2 = 0.0f;
	computeBallisticDragAndForces( p, params, vmX, vmY, vmZ, thrustAccelMps2, a2x, a2y, a2z, k2 );

	const float s = k2 * uStarSpeed * dt;
	const float dispFactor =
		( s > 1.0e-4f ) ? ( bLog( 1.0f + s ) / s ) : ( 1.0f - 0.5f * s + ( 1.0f / 3.0f ) * s * s );
	const float endScale = 1.0f / ( 1.0f + s );

	p.posX += dt * ( params.windX + uStarX * dispFactor );
	p.posY += dt * ( params.windY + uStarY * dispFactor );
	p.posZ += dt * ( params.windZ + uStarZ * dispFactor );
	p.velX = params.windX + uStarX * endScale + halfDt * ( 2.0f * a2x - a1x );
	p.velY = params.windY + uStarY * endScale + halfDt * ( 2.0f * a2y - a1y );
	p.velZ = params.windZ + uStarZ * endScale + halfDt * ( 2.0f * a2z - a1z );
	p.ageSec += dt;

	// Spin rate viscous decay (~2% per second for small arms).
	p.spinRateRadPerS *= bExp( -0.02f * dt );

	// Update supersonic flag and destabilized yaw growth when tumbling.
	const float speed = bSqrt( p.velX * p.velX + p.velY * p.velY + p.velZ * p.velZ );
	const float mach = speed / bMax( 100.0f, params.speedOfSoundMps );
	if ( mach > 1.0f ) {
		flags |= kProjFlagSupersonic;
	} else {
		flags &= ~kProjFlagSupersonic;
	}
	if ( ( flags & kProjFlagTumbling ) != 0u ) {
		p.yawDeg = bMin( 90.0f, p.yawDeg + 180.0f * dt );
	}
	p.packedMeta = setProjFlags( p.packedMeta, flags );
}

} // namespace ballistics
} // namespace combat
} // namespace engine

#undef ORRA_BAL_CONST
#undef ORRA_BAL_CONST_FLOAT_PTR
#undef ORRA_BAL_INIT
#undef ORRA_BAL_THREAD
#undef ORRA_BAL_INLINE
#undef ORRA_BAL_NOEXCEPT
#undef ORRA_BAL_NODISCARD

#endif // ORRA_ENGINE_COMBAT_BALLISTICS_BALLISTICS_AND_FIREARMS_H
