#pragma once

#include "Engine/Combat/Ballistics/BallisticsAndFirearms.h"
#include "Engine/Core/Config.hpp"
#include "Engine/Core/PhysicalFieldBus.hpp"
#include "Engine/Materials/Frontier/StratifiedInterior.h"
#include "Engine/Physics/Thermo/LiquidSpecies.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <simd/simd.h>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

#ifdef __OBJC__
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#endif

namespace engine::combat::ballistics {

// Strict mirrored configuration schema for
// OrraMetal/Engine/Config/Combat/Ballistics/ballistics_and_firearms_config.json.
struct BallisticsAndFirearmsConfig {
	uint32_t maxActiveProjectiles = 65536u;
	uint32_t maxWeaponInstances = 256u;
	uint32_t maxImpactEventsPerStep = 8192u;
	uint32_t maxAcousticEventsPerStep = 4096u;
	uint32_t maxSpallFragmentsPerImpact = 16u;
	float fixedStepDtSec = 1.0f / 120.0f;
	simd_float3 gravityMps2{ 0.0f, 0.0f, -kBalStdGravityMps2 };
	float ambientAltitudeM = 0.0f;
	float ambientTemperatureK = kBalStdTempK;
	float ambientRelativeHumidity = 0.5f;
	float ambientPressurePa = kBalStdAtmPa;
	float earthLatitudeDeg = 45.0f;
	bool enableWindFieldCoupling = true;
	bool enableMagnusSpinDrift = true;
	bool enableCoriolis = true;
	bool enableSweptCcd = true;
	bool enableRicochet = true;
	bool enableBackfaceSpall = true;
	bool enableBloodDepositEmission = true;
	bool enableBarrelThermalDrift = true;
	bool enableFlintlockWetnessMisfire = true;
	float barrelCookoffTempK = 520.0f;
	float barrelMoaDriftPer100K = 1.85f;
	float magnusLiftCoeff = 0.08f;
	float maxYawDragMultiplier = 4.5f;
	float ricochetCriticalObliquityScale = 1.0f;
	float spallEnergyFraction = 0.14f;
	float bloodSprayBaseVolumeMl = 18.0f;

	[[nodiscard]] static engine::core::ConfigResult<BallisticsAndFirearmsConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		BallisticsAndFirearmsConfig c{};
		c.maxActiveProjectiles = r.requireUint( "max_active_projectiles", 64u, 1048576u );
		c.maxWeaponInstances = r.requireUint( "max_weapon_instances", 1u, 16384u );
		c.maxImpactEventsPerStep = r.requireUint( "max_impact_events_per_step", 16u, 262144u );
		c.maxAcousticEventsPerStep = r.requireUint( "max_acoustic_events_per_step", 16u, 262144u );
		c.maxSpallFragmentsPerImpact = r.requireUint( "max_spall_fragments_per_impact", 0u, 128u );
		c.fixedStepDtSec = r.requireFloat( "fixed_step_dt_sec", 0.0005f, 0.05f );
		c.gravityMps2 = r.requireVec3As<simd_float3>( "gravity_mps2", -50.0f, 50.0f );
		c.ambientAltitudeM = r.requireFloat( "ambient_altitude_m", -500.0f, 30000.0f );
		c.ambientTemperatureK = r.requireFloat( "ambient_temperature_k", 180.0f, 380.0f );
		c.ambientRelativeHumidity = r.requireFloat( "ambient_relative_humidity", 0.0f, 1.0f );
		c.ambientPressurePa = r.requireFloat( "ambient_pressure_pa", 20000.0f, 120000.0f );
		c.earthLatitudeDeg = r.requireFloat( "earth_latitude_deg", -90.0f, 90.0f );
		c.enableWindFieldCoupling = r.requireBool( "enable_wind_field_coupling" );
		c.enableMagnusSpinDrift = r.requireBool( "enable_magnus_spin_drift" );
		c.enableCoriolis = r.requireBool( "enable_coriolis" );
		c.enableSweptCcd = r.requireBool( "enable_swept_ccd" );
		c.enableRicochet = r.requireBool( "enable_ricochet" );
		c.enableBackfaceSpall = r.requireBool( "enable_backface_spall" );
		c.enableBloodDepositEmission = r.requireBool( "enable_blood_deposit_emission" );
		c.enableBarrelThermalDrift = r.requireBool( "enable_barrel_thermal_drift" );
		c.enableFlintlockWetnessMisfire = r.requireBool( "enable_flintlock_wetness_misfire" );
		c.barrelCookoffTempK = r.requireFloat( "barrel_cookoff_temp_k", 380.0f, 900.0f );
		c.barrelMoaDriftPer100K = r.requireFloat( "barrel_moa_drift_per_100k", 0.0f, 30.0f );
		c.magnusLiftCoeff = r.requireFloat( "magnus_lift_coeff", 0.0f, 2.0f );
		c.maxYawDragMultiplier = r.requireFloat( "max_yaw_drag_multiplier", 1.0f, 12.0f );
		c.ricochetCriticalObliquityScale = r.requireFloat( "ricochet_critical_obliquity_scale", 0.1f, 3.0f );
		c.spallEnergyFraction = r.requireFloat( "spall_energy_fraction", 0.0f, 0.6f );
		c.bloodSprayBaseVolumeMl = r.requireFloat( "blood_spray_base_volume_ml", 0.0f, 500.0f );
		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<BallisticsAndFirearmsConfig>( std::move( st ).error() );
		}
		return engine::core::configOk<BallisticsAndFirearmsConfig>( c );
	}

	[[nodiscard]] static engine::core::ConfigResult<const BallisticsAndFirearmsConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<BallisticsAndFirearmsConfig>( "Combat/Ballistics/BallisticsAndFirearms" );
	}
};

enum class ShotgunChoke : uint8_t {
	Cylinder = 0u,
	ImprovedCylinder = 1u,
	Modified = 2u,
	Full = 3u,
};

enum class WeaponMalfunctionKind : uint8_t {
	None = 0u,
	WetPowderMisfire = 1u,
	FlintPanFailure = 2u,
	FailureToFeed = 3u,
	FailureToEject = 4u,
	BarrelCookoff = 5u,
};

enum class FirearmPresetId : uint8_t {
	Sling = 0u,
	EnglishLongbow,
	RecurveBow,
	CompoundBow,
	HeavyCrossbow,
	TorsionBallista,
	CounterweightTrebuchet,
	MatchlockArquebus,
	WheellockPistol,
	FlintlockMusket,
	PercussionCapRifle,
	SmoothboreCannonRound,
	SmoothboreCannonCanister,
	Revolver357,
	LeverAction3030,
	BoltAction308,
	Pistol9mmSubsonic,
	Pistol9mmSupersonic,
	Carbine556,
	SuppressedSubsonic300BLK,
	SuppressedSupersonic556,
	Sniper338Lapua,
	Shotgun12GaBuckshot,
	Shotgun12GaBirdshot,
	Shotgun12GaSlug,
	HeavyMachineGun50BMG,
	Mortar81mm,
	FieldArtillery155mm,
	RocketLauncherRpg7,
	GuidedMissileATGM,
	ElectromagneticRailgun,
	ElectromagneticCoilgun,
	DirectedEnergyLaser,
	ParticleBeamWeapon,
};

struct CartridgeSpec {
	AmmoType ammoType = kAmmoFMJ;
	DragModel dragModel = kDragModelG1;
	float massKg = 0.008f;
	float dryMassKg = 0.008f;
	float diameterM = 0.009f;
	float lengthM = 0.015f;
	float ballisticCoeffKgM2 = 105.0f;
	float muzzleVelMps = 350.0f;
	uint32_t pelletCount = 1u;
	float pelletSpreadMoa = 0.0f;
	float propellantEnergyJ = 1500.0f;
	float rocketThrustN = 0.0f;
	float rocketBurnTimeSec = 0.0f;
	float rocketMassFlowKgPerS = 0.0f;
	float guidedPnGainN = 0.0f;
	float guidedMaxLateralG = 0.0f;
	float expansionFactor = 1.0f;
	float armorPenetrationFactor = 1.0f;
	float heatJetPenetrationRhaM = 0.0f;
	float explosivePayloadKg = 0.0f;
	bool isTracer = false;
	bool isIncendiary = false;
};

struct FirearmSpec {
	FirearmEra era = kEraModernAutomatic;
	FirearmClass weaponClass = kWeaponSemiAutoRifle;
	ActionMechanism action = kActionGasDirectImpingement;
	CartridgeSpec cartridge{};
	float barrelLengthM = 0.406f;
	float riflingTwistMPerTurn = 0.1778f; // 0 = smoothbore; >0 RH twist; <0 LH twist
	float cyclicRateRpm = 750.0f;
	uint32_t magazineCapacity = 30u;
	ShotgunChoke choke = ShotgunChoke::Cylinder;
	float panIgnitionDelayMinSec = 0.0f;
	float panIgnitionDelayMaxSec = 0.0f;
	float baseMisfireProb = 0.0005f;
	float foulingPerShot = 0.0f;
	float cylinderGapVelLossFrac = 0.0f;
	float barrelThermalMassJPerK = 420.0f;
	float heatPerShotJ = 650.0f;
	float barrelCoolingCoeffWPerK = 6.5f;
	float baseDispersionMoa = 1.5f;
	float muzzleSplAt1mDb = 165.0f;
	float suppressorAttenuationDb = 0.0f;
	float drawWeightN = 0.0f;
	float drawLengthM = 0.0f;
	float bowEfficiency = 0.0f;
	float compoundLetOffFrac = 0.0f;
	float bowSpineFlexHz = 0.0f;
	float backblastOverpressurePa = 0.0f;
	float backblastConeHalfAngleRad = 0.0f;
	float railInductanceGradHPerM = 0.0f;
	float railCurrentAmp = 0.0f;
	float beamPowerW = 0.0f;
	float beamPulseDurSec = 0.0f;
	float beamWavelengthUm = 1.064f;
	bool isOpenBolt = false;
	bool isBlackPowder = false;
};

struct WeaponRuntimeState {
	uint32_t ammoInMagazine = 30u;
	float barrelTempK = kBalStdTempK;
	float fouling01 = 0.0f;
	float cycleCooldownSec = 0.0f;
	float ignitionDelayRemainingSec = 0.0f;
	bool panFlashPending = false;
	bool jammed = false;
	WeaponMalfunctionKind lastMalfunction = WeaponMalfunctionKind::None;
	simd_float3 pendingMuzzlePosM{ 0.0f, 0.0f, 0.0f };
	simd_float3 pendingAimDir{ 1.0f, 0.0f, 0.0f };
	uint32_t pendingTargetId = 0u;
	uint32_t shotsFired = 0u;
	uint32_t misfireCount = 0u;
	uint32_t cookoffCount = 0u;
	uint32_t rngState = 0x51a7c3d1u;
};

struct WeaponFireResult {
	bool triggered = false;
	bool launchedImmediately = false;
	bool panFlashQueued = false;
	bool misfired = false;
	bool jammed = false;
	bool smokeCloudEmitted = false;
	bool backblastEmitted = false;
	WeaponMalfunctionKind malfunction = WeaponMalfunctionKind::None;
	uint32_t projectilesSpawned = 0u;
	uint32_t firstProjectileId = 0u;
	float effectiveMuzzleVelMps = 0.0f;
	float effectiveDispersionMoa = 0.0f;
	float panIgnitionDelaySec = 0.0f;
	float archersParadoxFreqHz = 0.0f;
	float cylinderGapFlashFraction = 0.0f;
	float muzzleSplAt1mDb = 0.0f;
};

struct DirectedEnergyHitResult {
	bool hit = false;
	simd_float3 hitPosM{ 0.0f, 0.0f, 0.0f };
	simd_float3 hitNormal{ 0.0f, 0.0f, 1.0f };
	float distanceM = 0.0f;
	float atmosphericTransmittance01 = 1.0f;
	float deliveredFluenceJm2 = 0.0f;
	float ablationDepthMm = 0.0f;
	bool ignitedSurface = false;
	uint32_t colliderId = 0u;
	BallisticMaterialKind material = kMatAir;
};

struct ArmorLayerSpec {
	BallisticMaterialKind material = kMatMildSteel;
	float thicknessM = 0.01f;
	float densityKgM3 = 7850.0f;
	float yieldStrengthPa = 350.0e6f;
	float fractureToughnessJm2 = 25000.0f;
	float acousticImpedanceMRayl = 45.6f;
	float brinellHardness = 160.0f;
};

struct RicochetResult {
	bool ricocheted = false;
	float criticalGrazingDeg = 0.0f;
	float grazingAngleDeg = 0.0f;
	float probability01 = 0.0f;
	simd_float3 reflectedVelMps{ 0.0f, 0.0f, 0.0f };
	float retainedSpeedFrac = 0.0f;
};

struct StratifiedPenetrationResult {
	bool penetratedAllLayers = false;
	uint32_t layersPenetrated = 0u;
	float totalThicknessTraversedM = 0.0f;
	float entrySpeedMps = 0.0f;
	float exitSpeedMps = 0.0f;
	simd_float3 exitVelMps{ 0.0f, 0.0f, 0.0f };
	float energyDepositedJ = 0.0f;
	float ballisticLimitV50Mps = 0.0f;
	uint32_t spallCount = 0u;
};

struct BiologicalWoundResult {
	float temporaryCavityRadiusM = 0.0f;
	float permanentCavityRadiusM = 0.0f;
	float trackLengthM = 0.0f;
	float energyDepositedJ = 0.0f;
	float dropletWeberNumber = 0.0f;
	bool highVelocityAtomized = false;
	uint32_t bloodDepositsEmitted = 0u;
};

struct BallisticImpactRecord {
	uint32_t projectileId = 0u;
	uint32_t colliderId = 0u;
	BallisticMaterialKind material = kMatAir;
	simd_float3 hitPosM{ 0.0f, 0.0f, 0.0f };
	simd_float3 hitNormal{ 0.0f, 0.0f, 1.0f };
	float impactSpeedMps = 0.0f;
	float obliquityRad = 0.0f;
	bool ricocheted = false;
	bool penetrated = false;
	uint32_t spallSpawned = 0u;
	float exitSpeedMps = 0.0f;
};

enum class BallisticAcousticEventKind : uint8_t {
	MuzzleBlast = 0u,
	Backblast = 1u,
	ImpactCrack = 2u,
	RicochetPing = 3u,
};

struct BallisticAcousticEventRecord {
	uint32_t projectileId = 0u;
	BallisticAcousticEventKind kind = BallisticAcousticEventKind::MuzzleBlast;
	simd_float3 worldPosM{ 0.0f, 0.0f, 0.0f };
	simd_float3 dirUnit{ 1.0f, 0.0f, 0.0f };
	float splAt1mDb = 0.0f;
	float overpressurePa = 0.0f;
	float simTimeSec = 0.0f;
};

struct GuidedTargetState {
	uint32_t targetId = 0u;
	simd_float3 posM{ 0.0f, 0.0f, 0.0f };
	simd_float3 velMps{ 0.0f, 0.0f, 0.0f };
	bool active = false;
};

namespace host_detail {

[[nodiscard]] inline uint32_t xorshift32( uint32_t& state ) noexcept {
	uint32_t x = ( state == 0u ) ? 0x6d2b79f5u : state;
	x ^= x << 13u;
	x ^= x >> 17u;
	x ^= x << 5u;
	state = x;
	return x;
}

[[nodiscard]] inline float randUniform01( uint32_t& state ) noexcept {
	const uint32_t h = xorshift32( state );
	return std::clamp( static_cast<float>( h >> 8u ) * ( 1.0f / 16777216.0f ), 1.0e-6f, 1.0f - 1.0e-6f );
}

[[nodiscard]] inline float randNormal01( uint32_t& state ) noexcept {
	const float u1 = randUniform01( state );
	const float u2 = randUniform01( state );
	return std::sqrt( -2.0f * std::log( u1 ) ) * std::cos( kBalTwoPi * u2 );
}

[[nodiscard]] inline simd_float3 safeNormalize( simd_float3 v, simd_float3 fallback ) noexcept {
	const float lenSq = v.x * v.x + v.y * v.y + v.z * v.z;
	if ( !std::isfinite( lenSq ) || lenSq <= 1.0e-12f ) {
		return fallback;
	}
	const float inv = 1.0f / std::sqrt( lenSq );
	return simd_float3{ v.x * inv, v.y * inv, v.z * inv };
}

inline void buildOrthonormalBasis( simd_float3 axisUnit, simd_float3& outT, simd_float3& outB ) noexcept {
	const simd_float3 ref =
		( std::fabs( axisUnit.z ) < 0.9f ) ? simd_float3{ 0.0f, 0.0f, 1.0f } : simd_float3{ 1.0f, 0.0f, 0.0f };
	outT = safeNormalize( simd_cross( ref, axisUnit ), simd_float3{ 1.0f, 0.0f, 0.0f } );
	outB = simd_cross( axisUnit, outT );
}

[[nodiscard]] inline simd_float3 perturbDirectionConeRad( simd_float3 dirUnit, float sigmaRad,
														  uint32_t& rngState ) noexcept {
	if ( sigmaRad <= 1.0e-7f ) {
		return dirUnit;
	}
	simd_float3 t{}, b{};
	buildOrthonormalBasis( dirUnit, t, b );
	const float gx = randNormal01( rngState ) * sigmaRad;
	const float gy = randNormal01( rngState ) * sigmaRad;
	return safeNormalize( dirUnit + t * gx + b * gy, dirUnit );
}

} // namespace host_detail

// Shotgun choke spread factor (1.0 = Cylinder wide spread, ~0.48 = tight Full choke).
[[nodiscard]] inline float chokeSpreadMultiplier( ShotgunChoke choke ) noexcept {
	switch ( choke ) {
		case ShotgunChoke::Cylinder:
			return 1.00f;
		case ShotgunChoke::ImprovedCylinder:
			return 0.82f;
		case ShotgunChoke::Modified:
			return 0.66f;
		case ShotgunChoke::Full:
			return 0.48f;
	}
	return 1.0f;
}

// Integrates bow draw-force curve (traditional linear/recurve vs compound cam let-off) into launch speed.
[[nodiscard]] inline float evalBowLaunchSpeedMps( const FirearmSpec& spec, float arrowMassKg,
												  float* outStoredEnergyJ = nullptr,
												  float* outArchersParadoxFreqHz = nullptr ) noexcept {
	const float Fpeak = std::max( 0.0f, spec.drawWeightN );
	const float drawLen = std::max( 0.0f, spec.drawLengthM );
	const float eff = std::clamp( spec.bowEfficiency, 0.1f, 0.95f );
	const float mass = std::max( 1.0e-4f, arrowMassKg );

	// Force-draw integral area coefficient:
	//   - Longbow (linear F=k*x): 0.50 * F_peak * draw
	//   - Recurve (convex limb geometry): ~0.58 * F_peak * draw
	//   - Compound cam (early peak + plateau + let-off valley): ~0.72 * F_peak * draw
	float fdcAreaFactor = 0.50f;
	if ( spec.weaponClass == kWeaponRecurveBow ) {
		fdcAreaFactor = 0.58f;
	} else if ( spec.weaponClass == kWeaponCompoundBow ) {
		const float letOff = std::clamp( spec.compoundLetOffFrac, 0.0f, 0.85f );
		fdcAreaFactor = 0.62f + 0.16f * letOff;
	} else if ( spec.weaponClass == kWeaponCrossbow ) {
		fdcAreaFactor = 0.56f;
	} else if ( spec.weaponClass == kWeaponTorsionBallista || spec.weaponClass == kWeaponTrebuchet ) {
		fdcAreaFactor = 0.64f;
	}

	const float storedJ = fdcAreaFactor * Fpeak * drawLen;
	const float virtualLimbMassKg = mass * ( ( 1.0f - eff ) / eff );
	const float launchVel = std::sqrt( ( 2.0f * storedJ ) / ( mass + virtualLimbMassKg ) );
	if ( outStoredEnergyJ != nullptr ) {
		*outStoredEnergyJ = storedJ;
	}
	if ( outArchersParadoxFreqHz != nullptr ) {
		*outArchersParadoxFreqHz = spec.bowSpineFlexHz;
	}
	return launchVel;
}

// Electromagnetic railgun Lorentz acceleration: F = 0.5 * L' * I^2 over rail barrel length.
[[nodiscard]] inline float evalRailgunLaunchSpeedMps( const FirearmSpec& spec, float sabotMassKg ) noexcept {
	if ( spec.railInductanceGradHPerM <= 0.0f || spec.railCurrentAmp <= 0.0f || spec.barrelLengthM <= 0.0f ||
		 sabotMassKg <= 1.0e-5f ) {
		return spec.cartridge.muzzleVelMps;
	}
	const double forceN = 0.5 * static_cast<double>( spec.railInductanceGradHPerM ) *
						  static_cast<double>( spec.railCurrentAmp ) *
						  static_cast<double>( spec.railCurrentAmp );
	const double energyJ = forceN * static_cast<double>( spec.barrelLengthM );
	return static_cast<float>( std::sqrt( ( 2.0 * energyJ ) / static_cast<double>( sabotMassKg ) ) );
}

// Wet-powder misfire probability for black-powder firearms (matchlock/wheellock/flintlock/percussion).
[[nodiscard]] inline float evalBlackPowderMisfireProbability( const FirearmSpec& spec,
															  const WeaponRuntimeState& state,
															  float surfaceWetness01, float relativeHumidity01,
															  float rainRateMmHr ) noexcept {
	if ( !spec.isBlackPowder ) {
		return std::clamp( spec.baseMisfireProb, 0.0f, 0.99f );
	}
	const float wet = std::clamp( surfaceWetness01, 0.0f, 1.0f );
	const float rh = std::clamp( relativeHumidity01, 0.0f, 1.0f );
	const float rain01 = std::clamp( rainRateMmHr / 12.0f, 0.0f, 1.0f );
	const float foul = std::clamp( state.fouling01, 0.0f, 1.0f );

	// Sealed percussion caps resist moisture much better than open flintlock/matchlock pans.
	float moistureVulnerability = 0.85f;
	if ( spec.weaponClass == kWeaponPercussionCap ) {
		moistureVulnerability = 0.12f;
	} else if ( spec.weaponClass == kWeaponWheellock ) {
		moistureVulnerability = 0.55f;
	} else if ( spec.weaponClass == kWeaponMatchlock ) {
		moistureVulnerability = 0.95f;
	}

	const float moistureHazard =
		moistureVulnerability *
		std::clamp( 0.65f * wet + 0.55f * rain01 + 0.15f * std::max( 0.0f, rh - 0.7f ), 0.0f, 0.96f );
	const float foulingHazard = 0.18f * foul * foul;
	return std::clamp( spec.baseMisfireProb + moistureHazard + foulingHazard, 0.0f, 0.98f );
}

// High-angle / low-angle vacuum ballistic elevation solver [rad] for mortars and field artillery.
[[nodiscard]] inline bool solveArtilleryElevationRad( float horizontalRangeM, float deltaHeightM,
													  float muzzleVelMps, float gravityMps2, bool highAngle,
													  float& outElevRad ) noexcept {
	if ( horizontalRangeM <= 0.1f || muzzleVelMps <= 1.0f || gravityMps2 <= 0.1f ) {
		return false;
	}
	const float v2 = muzzleVelMps * muzzleVelMps;
	const float g = gravityMps2;
	const float R = horizontalRangeM;
	const float disc = v2 * v2 - g * ( g * R * R + 2.0f * deltaHeightM * v2 );
	if ( disc < 0.0f ) {
		return false;
	}
	const float root = std::sqrt( disc );
	const float tanTheta = highAngle ? ( ( v2 + root ) / ( g * R ) ) : ( ( v2 - root ) / ( g * R ) );
	outElevRad = std::atan( tanTheta );
	return std::isfinite( outElevRad );
}

// Canonical catalog of all-era weapons from slings & longbows through railguns & directed-energy beams.
[[nodiscard]] inline FirearmSpec makeFirearmPreset( FirearmPresetId preset ) noexcept {
	FirearmSpec s{};
	switch ( preset ) {
		case FirearmPresetId::Sling:
			s.era = kEraPreGunpowder;
			s.weaponClass = kWeaponSling;
			s.action = kActionMechanicalTension;
			s.barrelLengthM = 0.85f;
			s.riflingTwistMPerTurn = 0.0f;
			s.cyclicRateRpm = 24.0f;
			s.magazineCapacity = 1u;
			s.baseDispersionMoa = 90.0f;
			s.muzzleSplAt1mDb = 72.0f;
			s.cartridge.ammoType = kAmmoSlingStone;
			s.cartridge.dragModel = kDragModelSpherical;
			s.cartridge.massKg = 0.055f;
			s.cartridge.dryMassKg = 0.055f;
			s.cartridge.diameterM = 0.024f;
			s.cartridge.lengthM = 0.024f;
			s.cartridge.ballisticCoeffKgM2 = 0.055f / ( 0.024f * 0.024f );
			s.cartridge.muzzleVelMps = 48.0f;
			return s;

		case FirearmPresetId::EnglishLongbow:
			s.era = kEraPreGunpowder;
			s.weaponClass = kWeaponLongbow;
			s.action = kActionMechanicalTension;
			s.barrelLengthM = 0.76f;
			s.riflingTwistMPerTurn = 0.0f;
			s.cyclicRateRpm = 12.0f;
			s.magazineCapacity = 1u;
			s.drawWeightN = 490.0f; // ~110 lb warbow
			s.drawLengthM = 0.76f;
			s.bowEfficiency = 0.74f;
			s.bowSpineFlexHz = 68.0f;
			s.baseDispersionMoa = 24.0f;
			s.muzzleSplAt1mDb = 78.0f;
			s.cartridge.ammoType = kAmmoArrowBroadhead;
			s.cartridge.dragModel = kDragModelArrowBolt;
			s.cartridge.massKg = 0.062f;
			s.cartridge.dryMassKg = 0.062f;
			s.cartridge.diameterM = 0.0095f;
			s.cartridge.lengthM = 0.80f;
			s.cartridge.ballisticCoeffKgM2 = 0.062f / ( 0.0095f * 0.0095f );
			s.cartridge.muzzleVelMps = evalBowLaunchSpeedMps( s, s.cartridge.massKg );
			return s;

		case FirearmPresetId::RecurveBow:
			s.era = kEraPreGunpowder;
			s.weaponClass = kWeaponRecurveBow;
			s.action = kActionMechanicalTension;
			s.barrelLengthM = 0.74f;
			s.riflingTwistMPerTurn = 0.0f;
			s.cyclicRateRpm = 15.0f;
			s.magazineCapacity = 1u;
			s.drawWeightN = 310.0f;
			s.drawLengthM = 0.74f;
			s.bowEfficiency = 0.79f;
			s.bowSpineFlexHz = 74.0f;
			s.baseDispersionMoa = 18.0f;
			s.muzzleSplAt1mDb = 76.0f;
			s.cartridge.ammoType = kAmmoArrowBroadhead;
			s.cartridge.dragModel = kDragModelArrowBolt;
			s.cartridge.massKg = 0.032f;
			s.cartridge.dryMassKg = 0.032f;
			s.cartridge.diameterM = 0.0075f;
			s.cartridge.lengthM = 0.76f;
			s.cartridge.ballisticCoeffKgM2 = 0.032f / ( 0.0075f * 0.0075f );
			s.cartridge.muzzleVelMps = evalBowLaunchSpeedMps( s, s.cartridge.massKg );
			return s;

		case FirearmPresetId::CompoundBow:
			s.era = kEraPreGunpowder;
			s.weaponClass = kWeaponCompoundBow;
			s.action = kActionMechanicalTension;
			s.barrelLengthM = 0.76f;
			s.riflingTwistMPerTurn = 0.0f;
			s.cyclicRateRpm = 14.0f;
			s.magazineCapacity = 1u;
			s.drawWeightN = 490.0f; // Matched peak draw weight vs longbow to prove cam energy gain!
			s.drawLengthM = 0.76f;
			s.bowEfficiency = 0.85f;
			s.compoundLetOffFrac = 0.75f;
			s.bowSpineFlexHz = 88.0f;
			s.baseDispersionMoa = 9.0f;
			s.muzzleSplAt1mDb = 74.0f;
			s.cartridge.ammoType = kAmmoArrowBroadhead;
			s.cartridge.dragModel = kDragModelArrowBolt;
			s.cartridge.massKg = 0.062f;
			s.cartridge.dryMassKg = 0.062f;
			s.cartridge.diameterM = 0.0085f;
			s.cartridge.lengthM = 0.78f;
			s.cartridge.ballisticCoeffKgM2 = 0.062f / ( 0.0085f * 0.0085f );
			s.cartridge.muzzleVelMps = evalBowLaunchSpeedMps( s, s.cartridge.massKg );
			return s;

		case FirearmPresetId::HeavyCrossbow:
			s.era = kEraPreGunpowder;
			s.weaponClass = kWeaponCrossbow;
			s.action = kActionMechanicalTension;
			s.barrelLengthM = 0.36f;
			s.riflingTwistMPerTurn = 0.0f;
			s.cyclicRateRpm = 4.0f;
			s.magazineCapacity = 1u;
			s.drawWeightN = 1600.0f;
			s.drawLengthM = 0.28f;
			s.bowEfficiency = 0.68f;
			s.bowSpineFlexHz = 140.0f;
			s.baseDispersionMoa = 12.0f;
			s.muzzleSplAt1mDb = 84.0f;
			s.cartridge.ammoType = kAmmoCrossbowBolt;
			s.cartridge.dragModel = kDragModelArrowBolt;
			s.cartridge.massKg = 0.048f;
			s.cartridge.dryMassKg = 0.048f;
			s.cartridge.diameterM = 0.009f;
			s.cartridge.lengthM = 0.42f;
			s.cartridge.ballisticCoeffKgM2 = 0.048f / ( 0.009f * 0.009f );
			s.cartridge.muzzleVelMps = evalBowLaunchSpeedMps( s, s.cartridge.massKg );
			return s;

		case FirearmPresetId::TorsionBallista:
			s.era = kEraPreGunpowder;
			s.weaponClass = kWeaponTorsionBallista;
			s.action = kActionTorsionCounterweight;
			s.barrelLengthM = 1.60f;
			s.riflingTwistMPerTurn = 0.0f;
			s.cyclicRateRpm = 2.0f;
			s.magazineCapacity = 1u;
			s.drawWeightN = 9500.0f;
			s.drawLengthM = 0.95f;
			s.bowEfficiency = 0.62f;
			s.baseDispersionMoa = 30.0f;
			s.muzzleSplAt1mDb = 98.0f;
			s.cartridge.ammoType = kAmmoCrossbowBolt;
			s.cartridge.dragModel = kDragModelArrowBolt;
			s.cartridge.massKg = 1.40f;
			s.cartridge.dryMassKg = 1.40f;
			s.cartridge.diameterM = 0.036f;
			s.cartridge.lengthM = 1.25f;
			s.cartridge.ballisticCoeffKgM2 = 1.40f / ( 0.036f * 0.036f );
			s.cartridge.muzzleVelMps = evalBowLaunchSpeedMps( s, s.cartridge.massKg );
			return s;

		case FirearmPresetId::CounterweightTrebuchet:
			s.era = kEraPreGunpowder;
			s.weaponClass = kWeaponTrebuchet;
			s.action = kActionTorsionCounterweight;
			s.barrelLengthM = 5.5f;
			s.riflingTwistMPerTurn = 0.0f;
			s.cyclicRateRpm = 0.5f;
			s.magazineCapacity = 1u;
			s.baseDispersionMoa = 120.0f;
			s.muzzleSplAt1mDb = 95.0f;
			s.cartridge.ammoType = kAmmoSlingStone;
			s.cartridge.dragModel = kDragModelSpherical;
			s.cartridge.massKg = 45.0f;
			s.cartridge.dryMassKg = 45.0f;
			s.cartridge.diameterM = 0.32f;
			s.cartridge.lengthM = 0.32f;
			s.cartridge.ballisticCoeffKgM2 = 45.0f / ( 0.32f * 0.32f );
			s.cartridge.muzzleVelMps = 56.0f;
			return s;

		case FirearmPresetId::MatchlockArquebus:
			s.era = kEraBlackPowder;
			s.weaponClass = kWeaponMatchlock;
			s.action = kActionMuzzleloaderMatch;
			s.isBlackPowder = true;
			s.barrelLengthM = 1.02f;
			s.riflingTwistMPerTurn = 0.0f;
			s.cyclicRateRpm = 2.0f;
			s.magazineCapacity = 1u;
			s.panIgnitionDelayMinSec = 0.065f;
			s.panIgnitionDelayMaxSec = 0.110f;
			s.baseMisfireProb = 0.08f;
			s.foulingPerShot = 0.065f;
			s.baseDispersionMoa = 45.0f;
			s.muzzleSplAt1mDb = 158.0f;
			s.cartridge.ammoType = kAmmoRoundBallLead;
			s.cartridge.dragModel = kDragModelSpherical;
			s.cartridge.massKg = 0.028f;
			s.cartridge.dryMassKg = 0.028f;
			s.cartridge.diameterM = 0.0175f;
			s.cartridge.lengthM = 0.0175f;
			s.cartridge.ballisticCoeffKgM2 = 0.028f / ( 0.0175f * 0.0175f );
			s.cartridge.muzzleVelMps = 360.0f;
			return s;

		case FirearmPresetId::WheellockPistol:
			s.era = kEraBlackPowder;
			s.weaponClass = kWeaponWheellock;
			s.action = kActionMuzzleloaderWheel;
			s.isBlackPowder = true;
			s.barrelLengthM = 0.34f;
			s.riflingTwistMPerTurn = 0.0f;
			s.cyclicRateRpm = 3.0f;
			s.magazineCapacity = 1u;
			s.panIgnitionDelayMinSec = 0.045f;
			s.panIgnitionDelayMaxSec = 0.080f;
			s.baseMisfireProb = 0.05f;
			s.foulingPerShot = 0.055f;
			s.baseDispersionMoa = 50.0f;
			s.muzzleSplAt1mDb = 154.0f;
			s.cartridge.ammoType = kAmmoRoundBallLead;
			s.cartridge.dragModel = kDragModelSpherical;
			s.cartridge.massKg = 0.016f;
			s.cartridge.dryMassKg = 0.016f;
			s.cartridge.diameterM = 0.014f;
			s.cartridge.lengthM = 0.014f;
			s.cartridge.ballisticCoeffKgM2 = 0.016f / ( 0.014f * 0.014f );
			s.cartridge.muzzleVelMps = 275.0f;
			return s;

		case FirearmPresetId::FlintlockMusket:
			s.era = kEraBlackPowder;
			s.weaponClass = kWeaponFlintlock;
			s.action = kActionMuzzleloaderFlint;
			s.isBlackPowder = true;
			s.barrelLengthM = 1.07f;
			s.riflingTwistMPerTurn = 0.0f;
			s.cyclicRateRpm = 3.5f;
			s.magazineCapacity = 1u;
			s.panIgnitionDelayMinSec = 0.040f;
			s.panIgnitionDelayMaxSec = 0.080f;
			s.baseMisfireProb = 0.04f;
			s.foulingPerShot = 0.06f;
			s.baseDispersionMoa = 38.0f;
			s.muzzleSplAt1mDb = 160.0f;
			s.cartridge.ammoType = kAmmoRoundBallLead;
			s.cartridge.dragModel = kDragModelSpherical;
			s.cartridge.massKg = 0.032f;
			s.cartridge.dryMassKg = 0.032f;
			s.cartridge.diameterM = 0.0185f;
			s.cartridge.lengthM = 0.0185f;
			s.cartridge.ballisticCoeffKgM2 = 0.032f / ( 0.0185f * 0.0185f );
			s.cartridge.muzzleVelMps = 395.0f;
			return s;

		case FirearmPresetId::PercussionCapRifle:
			s.era = kEraBlackPowder;
			s.weaponClass = kWeaponPercussionCap;
			s.action = kActionMuzzleloaderPercussion;
			s.isBlackPowder = true;
			s.barrelLengthM = 0.99f;
			s.riflingTwistMPerTurn = 1.22f;
			s.cyclicRateRpm = 3.5f;
			s.magazineCapacity = 1u;
			s.panIgnitionDelayMinSec = 0.006f;
			s.panIgnitionDelayMaxSec = 0.012f;
			s.baseMisfireProb = 0.01f;
			s.foulingPerShot = 0.045f;
			s.baseDispersionMoa = 6.0f;
			s.muzzleSplAt1mDb = 161.0f;
			s.cartridge.ammoType = kAmmoRoundBallLead;
			s.cartridge.dragModel = kDragModelG1;
			s.cartridge.massKg = 0.033f;
			s.cartridge.dryMassKg = 0.033f;
			s.cartridge.diameterM = 0.0147f;
			s.cartridge.lengthM = 0.026f;
			s.cartridge.ballisticCoeffKgM2 = 140.0f;
			s.cartridge.muzzleVelMps = 310.0f;
			return s;

		case FirearmPresetId::SmoothboreCannonRound:
			s.era = kEraBlackPowder;
			s.weaponClass = kWeaponSmoothboreCannon;
			s.action = kActionMuzzleloaderMatch;
			s.isBlackPowder = true;
			s.barrelLengthM = 2.0f;
			s.riflingTwistMPerTurn = 0.0f;
			s.cyclicRateRpm = 2.0f;
			s.magazineCapacity = 1u;
			s.panIgnitionDelayMinSec = 0.050f;
			s.panIgnitionDelayMaxSec = 0.085f;
			s.baseMisfireProb = 0.03f;
			s.foulingPerShot = 0.05f;
			s.baseDispersionMoa = 18.0f;
			s.muzzleSplAt1mDb = 178.0f;
			s.cartridge.ammoType = kAmmoRoundBallLead;
			s.cartridge.dragModel = kDragModelSpherical;
			s.cartridge.massKg = 5.44f; // 12-pounder Napoleon iron ball
			s.cartridge.dryMassKg = 5.44f;
			s.cartridge.diameterM = 0.114f;
			s.cartridge.lengthM = 0.114f;
			s.cartridge.ballisticCoeffKgM2 = 5.44f / ( 0.114f * 0.114f );
			s.cartridge.muzzleVelMps = 440.0f;
			return s;

		case FirearmPresetId::SmoothboreCannonCanister:
			s = makeFirearmPreset( FirearmPresetId::SmoothboreCannonRound );
			s.cartridge.ammoType = kAmmoGrapeshotCanister;
			s.cartridge.massKg = 0.18f;
			s.cartridge.dryMassKg = 0.18f;
			s.cartridge.diameterM = 0.036f;
			s.cartridge.lengthM = 0.036f;
			s.cartridge.ballisticCoeffKgM2 = 0.18f / ( 0.036f * 0.036f );
			s.cartridge.pelletCount = 27u;
			s.cartridge.pelletSpreadMoa = 210.0f;
			s.cartridge.muzzleVelMps = 390.0f;
			return s;

		case FirearmPresetId::Revolver357:
			s.era = kEraEarlyCartridge;
			s.weaponClass = kWeaponRevolver;
			s.action = kActionRevolverCylinder;
			s.barrelLengthM = 0.152f;
			s.riflingTwistMPerTurn = 0.476f;
			s.cyclicRateRpm = 180.0f;
			s.magazineCapacity = 6u;
			s.cylinderGapVelLossFrac = 0.048f;
			s.baseDispersionMoa = 4.5f;
			s.muzzleSplAt1mDb = 164.0f;
			s.cartridge.ammoType = kAmmoHollowPoint;
			s.cartridge.dragModel = kDragModelG1;
			s.cartridge.massKg = 0.0102f;
			s.cartridge.dryMassKg = 0.0102f;
			s.cartridge.diameterM = 0.00907f;
			s.cartridge.lengthM = 0.017f;
			s.cartridge.ballisticCoeffKgM2 = 122.0f;
			s.cartridge.muzzleVelMps = 415.0f;
			s.cartridge.expansionFactor = 1.65f;
			return s;

		case FirearmPresetId::LeverAction3030:
			s.era = kEraEarlyCartridge;
			s.weaponClass = kWeaponLeverAction;
			s.action = kActionManualLever;
			s.barrelLengthM = 0.508f;
			s.riflingTwistMPerTurn = 0.305f;
			s.cyclicRateRpm = 60.0f;
			s.magazineCapacity = 7u;
			s.baseDispersionMoa = 2.5f;
			s.muzzleSplAt1mDb = 163.0f;
			s.cartridge.ammoType = kAmmoFMJ;
			s.cartridge.dragModel = kDragModelG1;
			s.cartridge.massKg = 0.00972f;
			s.cartridge.dryMassKg = 0.00972f;
			s.cartridge.diameterM = 0.00782f;
			s.cartridge.lengthM = 0.025f;
			s.cartridge.ballisticCoeffKgM2 = 158.0f;
			s.cartridge.muzzleVelMps = 728.0f;
			return s;

		case FirearmPresetId::BoltAction308:
			s.era = kEraEarlyCartridge;
			s.weaponClass = kWeaponBoltAction;
			s.action = kActionManualBolt;
			s.barrelLengthM = 0.610f;
			s.riflingTwistMPerTurn = 0.254f; // 1:10" RH twist
			s.cyclicRateRpm = 35.0f;
			s.magazineCapacity = 5u;
			s.baseDispersionMoa = 0.75f;
			s.muzzleSplAt1mDb = 167.0f;
			s.cartridge.ammoType = kAmmoFMJ;
			s.cartridge.dragModel = kDragModelG7;
			s.cartridge.massKg = 0.01134f; // 175 gr MatchKing
			s.cartridge.dryMassKg = 0.01134f;
			s.cartridge.diameterM = 0.00782f;
			s.cartridge.lengthM = 0.0315f;
			s.cartridge.ballisticCoeffKgM2 = 175.0f; // G7 BC ~ 0.249 lb/in^2
			s.cartridge.muzzleVelMps = 795.0f;
			return s;

		case FirearmPresetId::Pistol9mmSubsonic:
			s.era = kEraModernAutomatic;
			s.weaponClass = kWeaponSemiAutoPistol;
			s.action = kActionShortRecoil;
			s.barrelLengthM = 0.114f;
			s.riflingTwistMPerTurn = 0.250f;
			s.cyclicRateRpm = 400.0f;
			s.magazineCapacity = 15u;
			s.baseDispersionMoa = 5.5f;
			s.muzzleSplAt1mDb = 156.0f;
			s.cartridge.ammoType = kAmmoSubsonic;
			s.cartridge.dragModel = kDragModelG1;
			s.cartridge.massKg = 0.00953f; // 147 gr
			s.cartridge.dryMassKg = 0.00953f;
			s.cartridge.diameterM = 0.00902f;
			s.cartridge.lengthM = 0.0168f;
			s.cartridge.ballisticCoeffKgM2 = 115.0f;
			s.cartridge.muzzleVelMps = 295.0f; // Mach 0.86 subsonic
			return s;

		case FirearmPresetId::Pistol9mmSupersonic:
			s = makeFirearmPreset( FirearmPresetId::Pistol9mmSubsonic );
			s.muzzleSplAt1mDb = 160.0f;
			s.cartridge.ammoType = kAmmoFMJ;
			s.cartridge.massKg = 0.00745f; // 115 gr
			s.cartridge.dryMassKg = 0.00745f;
			s.cartridge.ballisticCoeffKgM2 = 95.0f;
			s.cartridge.muzzleVelMps = 375.0f;
			return s;

		case FirearmPresetId::Carbine556:
			s.era = kEraModernAutomatic;
			s.weaponClass = kWeaponFullAutoRifle;
			s.action = kActionGasDirectImpingement;
			s.barrelLengthM = 0.368f;
			s.riflingTwistMPerTurn = 0.1778f; // 1:7" RH twist
			s.cyclicRateRpm = 800.0f;
			s.magazineCapacity = 30u;
			s.barrelThermalMassJPerK = 380.0f;
			s.heatPerShotJ = 520.0f;
			s.barrelCoolingCoeffWPerK = 5.5f;
			s.baseDispersionMoa = 1.6f;
			s.muzzleSplAt1mDb = 166.0f;
			s.cartridge.ammoType = kAmmoAP;
			s.cartridge.dragModel = kDragModelG7;
			s.cartridge.massKg = 0.00402f; // 62 gr M855
			s.cartridge.dryMassKg = 0.00402f;
			s.cartridge.diameterM = 0.00570f;
			s.cartridge.lengthM = 0.0230f;
			s.cartridge.ballisticCoeffKgM2 = 109.0f; // G7 BC ~ 0.155
			s.cartridge.muzzleVelMps = 915.0f;		 // Mach ~2.69 supersonic
			s.cartridge.armorPenetrationFactor = 1.45f;
			return s;

		case FirearmPresetId::SuppressedSubsonic300BLK:
			s = makeFirearmPreset( FirearmPresetId::Carbine556 );
			s.weaponClass = kWeaponSuppressedRifle;
			s.muzzleSplAt1mDb = 158.0f;
			s.suppressorAttenuationDb = 32.0f;
			s.cartridge.ammoType = kAmmoSubsonic;
			s.cartridge.massKg = 0.01426f; // 220 gr
			s.cartridge.dryMassKg = 0.01426f;
			s.cartridge.diameterM = 0.00782f;
			s.cartridge.lengthM = 0.036f;
			s.cartridge.ballisticCoeffKgM2 = 210.0f;
			s.cartridge.muzzleVelMps = 305.0f;
			return s;

		case FirearmPresetId::SuppressedSupersonic556:
			s = makeFirearmPreset( FirearmPresetId::Carbine556 );
			s.weaponClass = kWeaponSuppressedRifle;
			s.suppressorAttenuationDb = 30.0f;
			return s;

		case FirearmPresetId::Sniper338Lapua:
			s.era = kEraModernAutomatic;
			s.weaponClass = kWeaponBoltAction;
			s.action = kActionManualBolt;
			s.barrelLengthM = 0.686f;
			s.riflingTwistMPerTurn = 0.254f; // 1:10" RH twist
			s.cyclicRateRpm = 24.0f;
			s.magazineCapacity = 5u;
			s.baseDispersionMoa = 0.5f;
			s.muzzleSplAt1mDb = 171.0f;
			s.cartridge.ammoType = kAmmoAP;
			s.cartridge.dragModel = kDragModelG7;
			s.cartridge.massKg = 0.01944f; // 300 gr Scenar/OTM
			s.cartridge.dryMassKg = 0.01944f;
			s.cartridge.diameterM = 0.00861f;
			s.cartridge.lengthM = 0.0430f;
			s.cartridge.ballisticCoeffKgM2 = 295.0f; // G7 BC ~ 0.42 lb/in^2
			s.cartridge.muzzleVelMps = 855.0f;
			s.cartridge.armorPenetrationFactor = 1.60f;
			return s;

		case FirearmPresetId::Shotgun12GaBuckshot:
			s.era = kEraModernAutomatic;
			s.weaponClass = kWeaponShotgun;
			s.action = kActionPumpShotgun;
			s.barrelLengthM = 0.508f;
			s.riflingTwistMPerTurn = 0.0f;
			s.cyclicRateRpm = 90.0f;
			s.magazineCapacity = 8u;
			s.choke = ShotgunChoke::Cylinder;
			s.baseDispersionMoa = 10.0f;
			s.muzzleSplAt1mDb = 162.0f;
			s.cartridge.ammoType = kAmmoBuckshot;
			s.cartridge.dragModel = kDragModelSpherical;
			s.cartridge.massKg = 0.00349f; // 00 Buck pellet (53.8 gr)
			s.cartridge.dryMassKg = 0.00349f;
			s.cartridge.diameterM = 0.00838f;
			s.cartridge.lengthM = 0.00838f;
			s.cartridge.ballisticCoeffKgM2 = 0.00349f / ( 0.00838f * 0.00838f );
			s.cartridge.muzzleVelMps = 404.0f;
			s.cartridge.pelletCount = 9u;
			s.cartridge.pelletSpreadMoa = 84.0f;
			return s;

		case FirearmPresetId::Shotgun12GaBirdshot:
			s = makeFirearmPreset( FirearmPresetId::Shotgun12GaBuckshot );
			s.cartridge.ammoType = kAmmoBirdshot;
			s.cartridge.massKg = 0.00018f;
			s.cartridge.dryMassKg = 0.00018f;
			s.cartridge.diameterM = 0.0030f;
			s.cartridge.lengthM = 0.0030f;
			s.cartridge.ballisticCoeffKgM2 = 0.00018f / ( 0.0030f * 0.0030f );
			s.cartridge.pelletCount = 48u;
			s.cartridge.pelletSpreadMoa = 110.0f;
			return s;

		case FirearmPresetId::Shotgun12GaSlug:
			s = makeFirearmPreset( FirearmPresetId::Shotgun12GaBuckshot );
			s.cartridge.ammoType = kAmmoSlug;
			s.cartridge.dragModel = kDragModelG1;
			s.cartridge.massKg = 0.02835f; // 1 oz slug
			s.cartridge.dryMassKg = 0.02835f;
			s.cartridge.diameterM = 0.0185f;
			s.cartridge.lengthM = 0.024f;
			s.cartridge.ballisticCoeffKgM2 = 52.0f;
			s.cartridge.muzzleVelMps = 475.0f;
			s.cartridge.pelletCount = 1u;
			s.cartridge.pelletSpreadMoa = 0.0f;
			return s;

		case FirearmPresetId::HeavyMachineGun50BMG:
			s.era = kEraModernAutomatic;
			s.weaponClass = kWeaponHeavyMachineGun;
			s.action = kActionClosedBoltBeltFed;
			s.isOpenBolt = false;
			s.barrelLengthM = 1.143f;
			s.riflingTwistMPerTurn = 0.381f; // 1:15" RH twist
			s.cyclicRateRpm = 550.0f;
			s.magazineCapacity = 200u;
			s.barrelThermalMassJPerK = 2200.0f;
			s.heatPerShotJ = 3400.0f;
			s.barrelCoolingCoeffWPerK = 14.0f;
			s.baseDispersionMoa = 2.2f;
			s.muzzleSplAt1mDb = 174.0f;
			s.cartridge.ammoType = kAmmoAP;
			s.cartridge.dragModel = kDragModelG7;
			s.cartridge.massKg = 0.0428f; // 660 gr M33/M2 AP
			s.cartridge.dryMassKg = 0.0428f;
			s.cartridge.diameterM = 0.01295f;
			s.cartridge.lengthM = 0.058f;
			s.cartridge.ballisticCoeffKgM2 = 240.0f;
			s.cartridge.muzzleVelMps = 890.0f;
			s.cartridge.armorPenetrationFactor = 1.75f;
			return s;

		case FirearmPresetId::Mortar81mm:
			s.era = kEraHeavyArtilleryGuided;
			s.weaponClass = kWeaponMortar;
			s.action = kActionBreechArtillery;
			s.barrelLengthM = 1.28f;
			s.riflingTwistMPerTurn = 0.0f;
			s.cyclicRateRpm = 20.0f;
			s.magazineCapacity = 1u;
			s.baseDispersionMoa = 15.0f;
			s.muzzleSplAt1mDb = 176.0f;
			s.cartridge.ammoType = kAmmoHEFrag;
			s.cartridge.dragModel = kDragModelG1;
			s.cartridge.massKg = 4.20f;
			s.cartridge.dryMassKg = 4.20f;
			s.cartridge.diameterM = 0.081f;
			s.cartridge.lengthM = 0.48f;
			s.cartridge.ballisticCoeffKgM2 = 420.0f;
			s.cartridge.muzzleVelMps = 235.0f;
			s.cartridge.explosivePayloadKg = 0.95f;
			return s;

		case FirearmPresetId::FieldArtillery155mm:
			s.era = kEraHeavyArtilleryGuided;
			s.weaponClass = kWeaponFieldArtillery;
			s.action = kActionBreechArtillery;
			s.barrelLengthM = 6.04f;
			s.riflingTwistMPerTurn = 3.10f;
			s.cyclicRateRpm = 5.0f;
			s.magazineCapacity = 1u;
			s.baseDispersionMoa = 4.0f;
			s.muzzleSplAt1mDb = 186.0f;
			s.cartridge.ammoType = kAmmoHEFrag;
			s.cartridge.dragModel = kDragModelG7;
			s.cartridge.massKg = 43.5f;
			s.cartridge.dryMassKg = 43.5f;
			s.cartridge.diameterM = 0.155f;
			s.cartridge.lengthM = 0.80f;
			s.cartridge.ballisticCoeffKgM2 = 1650.0f;
			s.cartridge.muzzleVelMps = 827.0f;
			s.cartridge.explosivePayloadKg = 6.86f;
			return s;

		case FirearmPresetId::RocketLauncherRpg7:
			s.era = kEraHeavyArtilleryGuided;
			s.weaponClass = kWeaponRocketLauncherRpg;
			s.action = kActionRecoillessRocket;
			s.barrelLengthM = 0.95f;
			s.riflingTwistMPerTurn = 0.0f;
			s.cyclicRateRpm = 6.0f;
			s.magazineCapacity = 1u;
			s.backblastOverpressurePa = 48000.0f;
			s.backblastConeHalfAngleRad = 28.0f * kBalDegToRad;
			s.baseDispersionMoa = 20.0f;
			s.muzzleSplAt1mDb = 175.0f;
			s.cartridge.ammoType = kAmmoHEAT;
			s.cartridge.dragModel = kDragModelG1;
			s.cartridge.massKg = 2.25f;
			s.cartridge.dryMassKg = 1.75f;
			s.cartridge.diameterM = 0.085f;
			s.cartridge.lengthM = 0.64f;
			s.cartridge.ballisticCoeffKgM2 = 240.0f;
			s.cartridge.muzzleVelMps = 115.0f; // Booster launch speed
			s.cartridge.rocketThrustN = 450.0f;
			s.cartridge.rocketBurnTimeSec = 1.0f;
			s.cartridge.rocketMassFlowKgPerS = 0.50f;
			s.cartridge.heatJetPenetrationRhaM = 0.32f;
			s.cartridge.explosivePayloadKg = 0.73f;
			return s;

		case FirearmPresetId::GuidedMissileATGM:
			s.era = kEraHeavyArtilleryGuided;
			s.weaponClass = kWeaponGuidedMissile;
			s.action = kActionRecoillessRocket;
			s.barrelLengthM = 1.20f;
			s.riflingTwistMPerTurn = 0.0f;
			s.cyclicRateRpm = 4.0f;
			s.magazineCapacity = 1u;
			s.backblastOverpressurePa = 26000.0f;
			s.backblastConeHalfAngleRad = 24.0f * kBalDegToRad;
			s.baseDispersionMoa = 2.0f;
			s.muzzleSplAt1mDb = 170.0f;
			s.cartridge.ammoType = kAmmoGuidedWarhead;
			s.cartridge.dragModel = kDragModelG7;
			s.cartridge.massKg = 11.8f;
			s.cartridge.dryMassKg = 8.4f;
			s.cartridge.diameterM = 0.127f;
			s.cartridge.lengthM = 1.08f;
			s.cartridge.ballisticCoeffKgM2 = 760.0f;
			s.cartridge.muzzleVelMps = 95.0f;
			s.cartridge.rocketThrustN = 980.0f;
			s.cartridge.rocketBurnTimeSec = 4.5f;
			s.cartridge.rocketMassFlowKgPerS = 0.75f;
			s.cartridge.guidedPnGainN = 4.0f;
			s.cartridge.guidedMaxLateralG = 18.0f;
			s.cartridge.heatJetPenetrationRhaM = 0.75f;
			s.cartridge.explosivePayloadKg = 2.4f;
			return s;

		case FirearmPresetId::ElectromagneticRailgun:
			s.era = kEraElectromagneticDirected;
			s.weaponClass = kWeaponRailgun;
			s.action = kActionElectromagneticLaunch;
			s.barrelLengthM = 6.0f;
			s.riflingTwistMPerTurn = 0.0f;
			s.cyclicRateRpm = 10.0f;
			s.magazineCapacity = 20u;
			s.railInductanceGradHPerM = 0.50e-6f;
			s.railCurrentAmp = 2.45e6f; // Lorentz launch ~ Mach 7 (~2,400 m/s) for 3.2 kg dart!
			s.baseDispersionMoa = 0.35f;
			s.muzzleSplAt1mDb = 184.0f;
			s.cartridge.ammoType = kAmmoRailgunSabot;
			s.cartridge.dragModel = kDragModelHypersonicSlender;
			s.cartridge.massKg = 3.12f;
			s.cartridge.dryMassKg = 3.12f;
			s.cartridge.diameterM = 0.040f;
			s.cartridge.lengthM = 0.45f;
			s.cartridge.ballisticCoeffKgM2 = 2400.0f;
			s.cartridge.armorPenetrationFactor = 2.8f;
			s.cartridge.muzzleVelMps = evalRailgunLaunchSpeedMps( s, s.cartridge.massKg );
			return s;

		case FirearmPresetId::ElectromagneticCoilgun:
			s.era = kEraElectromagneticDirected;
			s.weaponClass = kWeaponCoilgun;
			s.action = kActionElectromagneticLaunch;
			s.barrelLengthM = 0.90f;
			s.riflingTwistMPerTurn = 0.0f;
			s.cyclicRateRpm = 120.0f;
			s.magazineCapacity = 30u;
			s.baseDispersionMoa = 1.0f;
			s.muzzleSplAt1mDb = 112.0f;
			s.cartridge.ammoType = kAmmoAPFSDS;
			s.cartridge.dragModel = kDragModelHypersonicSlender;
			s.cartridge.massKg = 0.018f;
			s.cartridge.dryMassKg = 0.018f;
			s.cartridge.diameterM = 0.008f;
			s.cartridge.lengthM = 0.065f;
			s.cartridge.ballisticCoeffKgM2 = 340.0f;
			s.cartridge.muzzleVelMps = 1350.0f;
			s.cartridge.armorPenetrationFactor = 2.1f;
			return s;

		case FirearmPresetId::DirectedEnergyLaser:
			s.era = kEraElectromagneticDirected;
			s.weaponClass = kWeaponLaserBeam;
			s.action = kActionDirectedEnergyEmitter;
			s.barrelLengthM = 0.50f;
			s.cyclicRateRpm = 60.0f;
			s.magazineCapacity = 100u;
			s.beamPowerW = 150000.0f; // 150 kW HEL
			s.beamPulseDurSec = 0.25f;
			s.beamWavelengthUm = 1.064f;
			s.baseDispersionMoa = 0.05f;
			s.muzzleSplAt1mDb = 62.0f;
			s.cartridge.ammoType = kAmmoDirectedBeam;
			s.cartridge.muzzleVelMps = kBalSpeedOfLightMps;
			s.cartridge.isIncendiary = true;
			return s;

		case FirearmPresetId::ParticleBeamWeapon:
			s = makeFirearmPreset( FirearmPresetId::DirectedEnergyLaser );
			s.weaponClass = kWeaponParticleBeam;
			s.beamPowerW = 450000.0f;
			s.beamPulseDurSec = 0.10f;
			s.muzzleSplAt1mDb = 135.0f;
			return s;
	}
	return s;
}

// Physical armor/wall layer factory for standard engineering materials.
[[nodiscard]] inline ArmorLayerSpec makeMaterialArmorLayer( BallisticMaterialKind mat,
															float thicknessM ) noexcept {
	ArmorLayerSpec l{};
	l.material = mat;
	l.thicknessM = std::max( 0.0005f, thicknessM );
	switch ( mat ) {
		case kMatWater:
			l.densityKgM3 = 998.0f;
			l.yieldStrengthPa = 1.5e6f;
			l.fractureToughnessJm2 = 5.0f;
			l.acousticImpedanceMRayl = 1.48f;
			l.brinellHardness = 1.0f;
			break;
		case kMatFleshSoftTissue:
			l.densityKgM3 = 1060.0f;
			l.yieldStrengthPa = 3.2e6f;
			l.fractureToughnessJm2 = 450.0f;
			l.acousticImpedanceMRayl = 1.63f;
			l.brinellHardness = 2.0f;
			break;
		case kMatBone:
			l.densityKgM3 = 1900.0f;
			l.yieldStrengthPa = 130.0e6f;
			l.fractureToughnessJm2 = 1600.0f;
			l.acousticImpedanceMRayl = 7.4f;
			l.brinellHardness = 40.0f;
			break;
		case kMatWoodSoft:
			l.densityKgM3 = 510.0f;
			l.yieldStrengthPa = 38.0e6f;
			l.fractureToughnessJm2 = 450.0f;
			l.acousticImpedanceMRayl = 2.0f;
			l.brinellHardness = 12.0f;
			break;
		case kMatWoodHardOak:
			l.densityKgM3 = 740.0f;
			l.yieldStrengthPa = 68.0e6f;
			l.fractureToughnessJm2 = 820.0f;
			l.acousticImpedanceMRayl = 3.3f;
			l.brinellHardness = 24.0f;
			break;
		case kMatGlassTempered:
			l.densityKgM3 = 2500.0f;
			l.yieldStrengthPa = 180.0e6f;
			l.fractureToughnessJm2 = 25.0f;
			l.acousticImpedanceMRayl = 14.5f;
			l.brinellHardness = 150.0f;
			break;
		case kMatBrickMasonry:
			l.densityKgM3 = 1920.0f;
			l.yieldStrengthPa = 75.0e6f;
			l.fractureToughnessJm2 = 190.0f;
			l.acousticImpedanceMRayl = 7.8f;
			l.brinellHardness = 55.0f;
			break;
		case kMatConcreteReinforced:
			l.densityKgM3 = 2400.0f;
			l.yieldStrengthPa = 145.0e6f;
			l.fractureToughnessJm2 = 280.0f;
			l.acousticImpedanceMRayl = 10.2f;
			l.brinellHardness = 95.0f;
			break;
		case kMatMildSteel:
			l.densityKgM3 = 7850.0f;
			l.yieldStrengthPa = 420.0e6f;
			l.fractureToughnessJm2 = 24000.0f;
			l.acousticImpedanceMRayl = 45.6f;
			l.brinellHardness = 170.0f;
			break;
		case kMatRolledHomogeneousArmor:
			l.densityKgM3 = 7850.0f;
			l.yieldStrengthPa = 1050.0e6f;
			l.fractureToughnessJm2 = 38000.0f;
			l.acousticImpedanceMRayl = 46.2f;
			l.brinellHardness = 320.0f;
			break;
		case kMatCeramicComposite:
			l.densityKgM3 = 3850.0f;
			l.yieldStrengthPa = 2400.0e6f;
			l.fractureToughnessJm2 = 320.0f;
			l.acousticImpedanceMRayl = 38.0f;
			l.brinellHardness = 680.0f;
			break;
		case kMatSoilEarth:
			l.densityKgM3 = 1650.0f;
			l.yieldStrengthPa = 18.0e6f;
			l.fractureToughnessJm2 = 80.0f;
			l.acousticImpedanceMRayl = 2.6f;
			l.brinellHardness = 6.0f;
			break;
		case kMatAir:
		default:
			l.densityKgM3 = 1.225f;
			l.yieldStrengthPa = 0.0f;
			l.fractureToughnessJm2 = 0.0f;
			l.acousticImpedanceMRayl = 0.000413f;
			l.brinellHardness = 0.0f;
			break;
	}
	return l;
}

// Bridges StratifiedInterior.h (StratifiedMaterialProfile) strata directly into ArmorLayerSpec layers.
[[nodiscard]] inline uint32_t
makeArmorLayersFromStratifiedProfile( const engine::materials::frontier::StratifiedMaterialProfile& profile,
									  float totalWallThicknessM,
									  std::span<ArmorLayerSpec> outLayers ) noexcept {
	using namespace engine::materials::frontier;
	const uint32_t count = std::min<uint32_t>( std::min<uint32_t>( profile.stratumCount, kMaxInteriorStrata ),
											   static_cast<uint32_t>( outLayers.size() ) );
	if ( count == 0u ) {
		return 0u;
	}
	const float totalMm = std::max( 0.5f, totalWallThicknessM * 1000.0f );
	float prevDepthMm = 0.0f;
	uint32_t written = 0u;
	for ( uint32_t i = 0u; i < count && prevDepthMm < totalMm; ++i ) {
		const MaterialStratum& st = profile.strata[i];
		const float endMm =
			( i + 1u == count ) ? totalMm : std::min( totalMm, std::max( prevDepthMm + 0.1f, st.maxDepthMm ) );
		const float thickM = ( endMm - prevDepthMm ) * 0.001f;
		prevDepthMm = endMm;

		const float metallic = stratified_detail::siUnpackU8( st.f0MetalPorosUnorm8, 1u );
		const float porosity = stratified_detail::siUnpackU8( st.f0MetalPorosUnorm8, 2u ) * kMaxStratumPorosity;

		BallisticMaterialKind mat = kMatBrickMasonry;
		if ( metallic >= 0.5f || st.acousticImpedanceMRayl >= 30.0f ) {
			mat = ( st.fractureToughnessJm2 >= 30000.0f ) ? kMatRolledHomogeneousArmor : kMatMildSteel;
		} else if ( st.acousticImpedanceMRayl >= 9.0f ) {
			mat = kMatConcreteReinforced;
		} else if ( st.acousticImpedanceMRayl >= 4.0f ) {
			mat = kMatBrickMasonry;
		} else {
			mat = ( st.fractureToughnessJm2 >= 500.0f ) ? kMatWoodHardOak : kMatWoodSoft;
		}

		ArmorLayerSpec layer = makeMaterialArmorLayer( mat, thickM );
		layer.fractureToughnessJm2 = std::max( 1.0f, st.fractureToughnessJm2 );
		layer.acousticImpedanceMRayl = std::max( 0.1f, st.acousticImpedanceMRayl );
		// Porous strata reduce effective yield strength modestly.
		layer.yieldStrengthPa *= std::clamp( 1.0f - 0.55f * porosity, 0.35f, 1.0f );
		outLayers[written++] = layer;
	}
	return written;
}

// Birkhoff / Hutchings obliquity-angle ricochet evaluator (handles steel, stone/concrete, wood, and water
// skipping).
[[nodiscard]] inline RicochetResult evaluateRicochet( simd_float3 impactVelMps, simd_float3 surfaceNormal,
													  BallisticMaterialKind material, AmmoType ammoType,
													  uint32_t seed,
													  float criticalObliquityScale = 1.0f ) noexcept {
	RicochetResult out{};
	const float speed = simd_length( impactVelMps );
	if ( speed <= 1.0f || ammoType == kAmmoDirectedBeam || ammoType == kAmmoHEAT ) {
		return out;
	}
	const simd_float3 n = host_detail::safeNormalize( surfaceNormal, simd_float3{ 0.0f, 0.0f, 1.0f } );
	const simd_float3 vDir = impactVelMps / speed;
	const float cosObl = std::clamp( -simd_dot( vDir, n ), 0.0f, 1.0f );
	const float oblDeg = std::acos( cosObl ) * kBalRadToDeg;
	const float grazingDeg = std::max( 0.0f, 90.0f - oblDeg );
	out.grazingAngleDeg = grazingDeg;

	// Critical grazing angle below which ricochet dominates (Birkhoff hydrodynamic / Hutchings oblique
	// rebound).
	float critDeg = 12.0f;
	switch ( material ) {
		case kMatRolledHomogeneousArmor:
		case kMatCeramicComposite:
			critDeg = 28.0f;
			break;
		case kMatMildSteel:
			critDeg = 24.0f;
			break;
		case kMatConcreteReinforced:
		case kMatBrickMasonry:
			critDeg = 19.0f;
			break;
		case kMatGlassTempered:
			critDeg = 16.0f;
			break;
		case kMatWater:
			// Hydrodynamic skipping on water at shallow angles (<~8-11 deg, higher for round balls).
			critDeg = ( ammoType == kAmmoRoundBallLead || ammoType == kAmmoBuckshot ) ? 12.0f : 9.0f;
			break;
		case kMatWoodHardOak:
		case kMatWoodSoft:
		case kMatSoilEarth:
			critDeg = 10.0f;
			break;
		case kMatFleshSoftTissue:
		case kMatAir:
		default:
			critDeg = 0.0f;
			break;
	}

	if ( ammoType == kAmmoFrangible ) {
		critDeg *= 0.15f; // Frangible shatters on hard targets rather than ricocheting.
	} else if ( ammoType == kAmmoAPFSDS || ammoType == kAmmoRailgunSabot ) {
		critDeg *= 0.55f; // Long-rod penetrators bite at steeper obliquities.
	} else if ( ammoType == kAmmoRubberLessLethal ) {
		critDeg = std::max( critDeg, 55.0f );
	}
	critDeg = std::clamp( critDeg * std::max( 0.05f, criticalObliquityScale ), 0.0f, 75.0f );
	out.criticalGrazingDeg = critDeg;

	if ( critDeg <= 0.5f || grazingDeg > critDeg * 1.45f ) {
		return out;
	}

	// Smooth logistic transition around critical grazing angle.
	const float ratio = grazingDeg / critDeg;
	const float prob = ( ratio <= 0.70f )
						   ? 0.98f
						   : std::clamp( 1.0f / ( 1.0f + std::exp( 5.0f * ( ratio - 1.0f ) ) ), 0.0f, 1.0f );
	out.probability01 = prob;

	uint32_t rng = seed ^ 0x9e3779b9u;
	const float u = host_detail::randUniform01( rng );
	if ( u <= prob ) {
		out.ricocheted = true;
		// Decompose into normal rebound & tangential sliding friction loss.
		const float vn = simd_dot( impactVelMps, n );
		const simd_float3 vNorm = n * vn;
		const simd_float3 vTang = impactVelMps - vNorm;
		const float eNormal = ( material == kMatWater ) ? 0.35f : 0.42f;
		const float tangRetention = std::clamp( 0.88f - 0.30f * ( grazingDeg / 45.0f ), 0.35f, 0.92f );
		out.reflectedVelMps = vTang * tangRetention - vNorm * eNormal;
		out.retainedSpeedFrac = simd_length( out.reflectedVelMps ) / speed;
	}
	return out;
}

// Stratified multi-layer De Marre / Poncelet / Lambert-Zukas armor penetration + backface spall generator.
[[nodiscard]] inline StratifiedPenetrationResult evaluateStratifiedPenetration(
	const ProjectileStateGpu& proj, simd_float3 impactPosM, simd_float3 impactVelMps, simd_float3 surfaceNormal,
	std::span<const ArmorLayerSpec> layers, const BallisticsAndFirearmsConfig& cfg,
	std::span<ProjectileStateGpu> outSpallBuffer, uint32_t& nextProjectileId,
	float armorPenetrationFactor = 1.0f, float heatJetPenetrationRhaM = 0.0f ) noexcept {
	StratifiedPenetrationResult res{};
	const float entrySpeed = simd_length( impactVelMps );
	res.entrySpeedMps = entrySpeed;
	if ( entrySpeed <= 1.0f || layers.empty() ) {
		res.exitSpeedMps = entrySpeed;
		res.exitVelMps = impactVelMps;
		res.penetratedAllLayers = layers.empty();
		return res;
	}

	const uint32_t ammoType = unpackProjAmmoType( proj.packedMeta );
	const simd_float3 n = host_detail::safeNormalize( surfaceNormal, simd_float3{ 0.0f, 0.0f, 1.0f } );
	simd_float3 dir = impactVelMps / entrySpeed;
	const float cosObl = std::clamp( -simd_dot( dir, n ), 0.12f, 1.0f );

	float curSpeed = entrySpeed;
	const float mass = std::max( 1.0e-5f, proj.massKg );
	const float baseDiam = std::max( 0.002f, proj.diameterM );
	const float penBonus =
		std::max( 0.25f, armorPenetrationFactor ) *
		( ( ammoType == kAmmoAP )
			  ? 1.35f
			  : ( ( ammoType == kAmmoAPFSDS || ammoType == kAmmoRailgunSabot )
					  ? 1.95f
					  : ( ( ammoType == kAmmoHollowPoint )
							  ? 0.72f
							  : ( ( ammoType == kAmmoRubberLessLethal ) ? 0.05f : 1.0f ) ) ) );

	// Special hydrodynamic shaped-charge Munroe jet penetration (Allison-Vitali / Birkhoff scaling).
	float remainingHeatRhaM = ( ammoType == kAmmoHEAT ) ? std::max( 0.08f, heatJetPenetrationRhaM ) : 0.0f;

	float totalV50Sq = 0.0f;
	for ( size_t li = 0u; li < layers.size(); ++li ) {
		const ArmorLayerSpec& layer = layers[li];
		if ( layer.material == kMatAir || layer.thicknessM <= 1.0e-5f ) {
			++res.layersPenetrated;
			continue;
		}
		const float effThickM = layer.thicknessM / cosObl;

		if ( ammoType == kAmmoHEAT && remainingHeatRhaM > 0.0f ) {
			const float rhaEquivM = effThickM * std::sqrt( std::max( 100.0f, layer.densityKgM3 ) / 7850.0f );
			if ( remainingHeatRhaM >= rhaEquivM ) {
				remainingHeatRhaM -= rhaEquivM;
				res.totalThicknessTraversedM += effThickM;
				++res.layersPenetrated;
				curSpeed *= 0.85f;
				continue;
			}
			curSpeed = 0.0f;
			break;
		}

		// Hollow-point expands inside soft/aqueous media, increasing frontal cross-section.
		const float effDiam = ( ammoType == kAmmoHollowPoint &&
								( layer.material == kMatFleshSoftTissue || layer.material == kMatWater ) )
								  ? ( baseDiam * 1.65f )
								  : baseDiam;
		const float areaM2 = 0.25f * kBalPi * effDiam * effDiam;

		// Layer ballistic limit V_bl via De Marre (metals/ceramics) or Poncelet cavity-expansion
		// (concrete/wood/tissue).
		float vBlMps = 0.0f;
		const bool isMetallicOrCeramic =
			( layer.material == kMatMildSteel || layer.material == kMatRolledHomogeneousArmor ||
			  layer.material == kMatCeramicComposite );
		if ( isMetallicOrCeramic ) {
			// Calibrated De Marre armor equation: v_bl = K * (t/d)^0.70 * d^0.75 / sqrt(m).
			const float kMat =
				1650.0f * std::sqrt( std::max( 100.0e6f, layer.yieldStrengthPa ) / 420.0e6f ) / penBonus;
			vBlMps =
				kMat * std::pow( effThickM / effDiam, 0.70f ) * std::pow( effDiam, 0.75f ) / std::sqrt( mass );
		} else {
			// Poncelet analytical resistance integration: v_bl^2 = (A/B) * (exp(2*B*t/m) - 1).
			const float A = std::max( 1.0e5f, layer.yieldStrengthPa ) * areaM2 / penBonus;
			const float B = 0.5f * std::max( 100.0f, layer.densityKgM3 ) * areaM2 * 0.85f;
			const float expArg = std::clamp( ( 2.0f * B * effThickM ) / mass, 0.0f, 12.0f );
			const float vBlSq = ( A / std::max( 1.0e-6f, B ) ) * ( std::exp( expArg ) - 1.0f );
			vBlMps = std::sqrt( std::max( 0.0f, vBlSq ) );
		}

		totalV50Sq += vBlMps * vBlMps;

		if ( curSpeed <= vBlMps ) {
			const float frac = ( vBlMps > 1.0e-3f )
								   ? std::clamp( ( curSpeed * curSpeed ) / ( vBlMps * vBlMps ), 0.0f, 1.0f )
								   : 0.0f;
			res.totalThicknessTraversedM += effThickM * frac;
			curSpeed = 0.0f;
			break;
		}

		// Lambert-Zukas residual velocity model: v_r = a * (v^p - v_bl^p)^(1/p).
		const float pExp = ( ammoType == kAmmoAPFSDS || ammoType == kAmmoRailgunSabot ) ? 2.2f : 2.0f;
		const float plugMassRatio = ( layer.densityKgM3 * areaM2 * effThickM ) / std::max( 1.0e-5f, mass );
		const float aFactor = 1.0f / std::sqrt( 1.0f + 0.35f * std::min( plugMassRatio, 4.0f ) );
		const float vPow = std::pow( curSpeed, pExp ) - std::pow( vBlMps, pExp );
		curSpeed = aFactor * std::pow( std::max( 0.0f, vPow ), 1.0f / pExp );

		// Subtle normal deflection upon oblique perforation.
		dir = host_detail::safeNormalize( dir - n * ( 0.08f * ( 1.0f - cosObl ) ), dir );
		res.totalThicknessTraversedM += effThickM;
		++res.layersPenetrated;
	}

	res.ballisticLimitV50Mps = std::sqrt( totalV50Sq );
	res.penetratedAllLayers = ( res.layersPenetrated == layers.size() ) && ( curSpeed > 1.0f );
	res.exitSpeedMps = curSpeed;
	res.exitVelMps = dir * curSpeed;
	res.energyDepositedJ = 0.5f * mass * std::max( 0.0f, entrySpeed * entrySpeed - curSpeed * curSpeed );

	// Generate backface spall cone fragments on high-energy perforation of brittle/metallic walls.
	if ( cfg.enableBackfaceSpall && res.penetratedAllLayers && !outSpallBuffer.empty() &&
		 cfg.maxSpallFragmentsPerImpact > 0u ) {
		const ArmorLayerSpec& backLayer = layers.back();
		const bool spallable =
			( backLayer.material == kMatMildSteel || backLayer.material == kMatRolledHomogeneousArmor ||
			  backLayer.material == kMatConcreteReinforced || backLayer.material == kMatBrickMasonry ||
			  backLayer.material == kMatCeramicComposite || backLayer.material == kMatGlassTempered );
		if ( spallable && res.energyDepositedJ > 120.0f ) {
			const uint32_t maxSpall = static_cast<uint32_t>(
				std::min<size_t>( cfg.maxSpallFragmentsPerImpact, outSpallBuffer.size() ) );
			if ( maxSpall > 0u ) {
				const uint32_t minSpall = std::min<uint32_t>( 2u, maxSpall );
				const uint32_t desired = std::clamp<uint32_t>(
					static_cast<uint32_t>( std::sqrt( res.energyDepositedJ / 180.0f ) ), minSpall, maxSpall );
				const float spallTotalEnergy = res.energyDepositedJ * cfg.spallEnergyFraction;
				const float perFragEnergy = spallTotalEnergy / static_cast<float>( desired );
				const simd_float3 exitPos = impactPosM + dir * res.totalThicknessTraversedM;
				const simd_float3 spallAxis = host_detail::safeNormalize( dir - n * 0.35f, dir );
				uint32_t rng = proj.projectileId * 2654435761u + 17u;

				for ( uint32_t si = 0u; si < desired; ++si ) {
					const float uMass = host_detail::randUniform01( rng );
					const float fragMass = std::clamp( 0.0004f + 0.0022f * uMass, 0.0003f, 0.015f );
					const float fragSpeed =
						std::clamp( std::sqrt( ( 2.0f * perFragEnergy ) / fragMass ), 35.0f, 650.0f );
					const simd_float3 fragDir =
						host_detail::perturbDirectionConeRad( spallAxis, 22.0f * kBalDegToRad, rng );
					const float fragVol = fragMass / std::max( 500.0f, backLayer.densityKgM3 );
					const float fragDiam = std::cbrt( ( 6.0f * fragVol ) / kBalPi );

					ProjectileStateGpu sp{};
					sp.posX = exitPos.x;
					sp.posY = exitPos.y;
					sp.posZ = exitPos.z;
					sp.ageSec = 0.0f;
					sp.velX = fragDir.x * fragSpeed;
					sp.velY = fragDir.y * fragSpeed;
					sp.velZ = fragDir.z * fragSpeed;
					sp.massKg = fragMass;
					sp.ballisticCoeffKgM2 = fragMass / std::max( 1.0e-7f, fragDiam * fragDiam );
					sp.diameterM = fragDiam;
					sp.spinRateRadPerS = 0.0f;
					sp.yawDeg = 35.0f;
					uint32_t pFlags = kProjFlagActive | kProjFlagSpallOrShrapnel | kProjFlagTumbling;
					if ( fragSpeed > 343.0f ) {
						pFlags |= kProjFlagSupersonic;
					}
					sp.packedMeta = packProjectileMeta( kAmmoMottShrapnel, kDragModelShrapnelIrregular,
														kWeaponExplosionShrapnel, pFlags );
					sp.burnTimeRemainingSec = 0.0f;
					sp.targetAndSourceId = proj.projectileId;
					sp.projectileId = nextProjectileId++;
					outSpallBuffer[res.spallCount++] = sp;
				}
			}
		}
	}

	return res;
}

// Biological wound cavity estimation + directional entrance/exit blood deposit emission into PhysicalFieldBus.
[[nodiscard]] inline BiologicalWoundResult evaluateBiologicalWoundAndEmitBlood(
	const ProjectileStateGpu& proj, simd_float3 entryPosM, simd_float3 impactVelMps, float tissueThicknessM,
	bool arterialVesselStruck, engine::core::fields::PhysicalFieldBus* fieldBus,
	const BallisticsAndFirearmsConfig& cfg ) noexcept {
	BiologicalWoundResult out{};
	const float speed = simd_length( impactVelMps );
	if ( speed <= 1.0f ) {
		return out;
	}
	const uint32_t ammoType = unpackProjAmmoType( proj.packedMeta );
	const simd_float3 dir = impactVelMps / speed;
	const std::array<ArmorLayerSpec, 1> fleshLayer{
		makeMaterialArmorLayer( kMatFleshSoftTissue, std::max( 0.02f, tissueThicknessM ) ) };
	uint32_t dummyId = 0u;
	const StratifiedPenetrationResult pen = evaluateStratifiedPenetration(
		proj, entryPosM, impactVelMps, -dir, fleshLayer, cfg, {}, dummyId, 1.0f, 0.0f );

	out.trackLengthM = pen.totalThicknessTraversedM;
	out.energyDepositedJ = pen.energyDepositedJ;

	const float expandedDiam = ( ammoType == kAmmoHollowPoint ) ? ( proj.diameterM * 1.75f ) : proj.diameterM;
	// Permanent crush cavity scales with expanded caliber & deposited energy density.
	out.permanentCavityRadiusM =
		0.5f * expandedDiam * ( 1.0f + 0.18f * std::sqrt( std::max( 0.0f, out.energyDepositedJ ) / 100.0f ) );
	// Temporary stretch cavity scales with hydrostatic shock velocity & energy transfer rate dE/dx.
	const float dEdx = out.energyDepositedJ / std::max( 0.02f, out.trackLengthM );
	out.temporaryCavityRadiusM =
		std::max( out.permanentCavityRadiusM, std::min( 0.18f, 0.0045f * std::sqrt( std::max( 0.0f, dEdx ) ) *
																   ( ( speed > 600.0f ) ? 1.45f : 1.0f ) ) );

	// Query LiquidSpecies.h blood rheology & surface tension for droplet Weber atomization number.
	const auto bloodSpecies = engine::physics::thermo::makeBuiltinLiquidSpecies(
		arterialVesselStruck ? engine::physics::thermo::kLiquidSpeciesArterialBlood
							 : engine::physics::thermo::kLiquidSpeciesVenousBlood );
	const float dropletDiamM = 0.0025f;
	const float spraySpeedMps =
		std::clamp( 0.04f * speed + ( arterialVesselStruck ? 4.5f : 1.5f ), 1.0f, 45.0f );
	out.dropletWeberNumber = ( bloodSpecies.densityKgM3 * spraySpeedMps * spraySpeedMps * dropletDiamM ) /
							 std::max( 1.0e-4f, bloodSpecies.surfaceTensionNm );
	out.highVelocityAtomized = ( out.dropletWeberNumber > 80.0f );

	if ( cfg.enableBloodDepositEmission && fieldBus != nullptr && fieldBus->surfaceLiquid().isEnabled() ) {
		const uint32_t busSpeciesId = arterialVesselStruck ? engine::core::fields::kLiquidSpeciesArterialBlood
														   : engine::core::fields::kLiquidSpeciesVenousBlood;
		uint32_t depFlags = engine::core::fields::kDepositFlagNone;
		if ( out.highVelocityAtomized ) {
			depFlags |= engine::core::fields::kDepositFlagHighWeberAtomized;
		}
		if ( arterialVesselStruck ) {
			depFlags |= engine::core::fields::kDepositFlagPressurized;
		}
		const uint32_t packedMeta = engine::core::fields::packSurfaceDepositMeta(
			busSpeciesId, engine::core::fields::kDepositSourceWound, depFlags );
		const float baseVol =
			cfg.bloodSprayBaseVolumeMl * std::clamp( out.energyDepositedJ / 450.0f, 0.2f, 4.0f );

		// Entrance back-spatter deposit (opposite impact direction).
		const simd_float3 backPos = entryPosM - dir * 0.35f;
		engine::core::fields::SurfaceDepositEventGpu backEv{};
		backEv.worldX = backPos.x;
		backEv.worldY = backPos.y;
		backEv.worldZ = backPos.z;
		backEv.volumeMl = baseVol * 0.35f;
		backEv.speciesAndFlags = packedMeta;
		backEv.impactSpeedMps = spraySpeedMps * 0.65f;
		backEv.tempC = 37.0f;
		backEv.soluteConcentration01 = bloodSpecies.absorptionFreshRgbLoad.w;
		if ( fieldBus->surfaceLiquid().pushSurfaceDeposit( backEv ) ) {
			++out.bloodDepositsEmitted;
		}

		// Directional exit forward-spray deposit on perforation.
		if ( pen.penetratedAllLayers ) {
			const simd_float3 exitPos = entryPosM + dir * ( out.trackLengthM + 0.85f );
			engine::core::fields::SurfaceDepositEventGpu exitEv{};
			exitEv.worldX = exitPos.x;
			exitEv.worldY = exitPos.y;
			exitEv.worldZ = exitPos.z;
			exitEv.volumeMl = baseVol * ( arterialVesselStruck ? 1.45f : 0.95f );
			exitEv.speciesAndFlags = packedMeta;
			exitEv.impactSpeedMps = spraySpeedMps;
			exitEv.tempC = 37.0f;
			exitEv.soluteConcentration01 = bloodSpecies.absorptionFreshRgbLoad.w;
			if ( fieldBus->surfaceLiquid().pushSurfaceDeposit( exitEv ) ) {
				++out.bloodDepositsEmitted;
			}
		}
	}

	return out;
}

// Host C++20 deterministic zero-steady-state-allocation Ballistics & All-Era Firearms Engine.
class BallisticsEngine {
public:
	struct ProjectileAux {
		simd_float3 muzzlePosM{ 0.0f, 0.0f, 0.0f };
		float fireTimeSec = 0.0f;
		float lengthM = 0.02f;
		float dryMassKg = 0.008f;
		float rocketThrustN = 0.0f;
		float rocketMassFlowKgPerS = 0.0f;
		float guidedPnGainN = 0.0f;
		float guidedMaxLateralG = 0.0f;
		float stabilitySg = 2.0f;
		float twistSign = 1.0f;
		float armorPenetrationFactor = 1.0f;
		float heatJetPenetrationRhaM = 0.0f;
		float muzzleSplAt1mDb = 160.0f;
		float suppressorAttenuationDb = 0.0f;
		float spinDriftAppliedM = 0.0f;
	};

	struct ManagedWeaponInstance {
		uint32_t instanceId = 0u;
		FirearmSpec spec{};
		WeaponRuntimeState state{};
		bool active = false;
	};

	BallisticsEngine() noexcept = default;
	explicit BallisticsEngine( const BallisticsAndFirearmsConfig& cfg ) { initialize( cfg ); }

	void initialize( const BallisticsAndFirearmsConfig& cfg ) {
		config_ = cfg;
		projectiles_.assign( cfg.maxActiveProjectiles, ProjectileStateGpu{} );
		aux_.assign( cfg.maxActiveProjectiles, ProjectileAux{} );
		colliders_.clear();
		colliders_.reserve( 256u );
		colliderLayers_.clear();
		colliderLayers_.reserve( 256u );
		targets_.clear();
		targets_.reserve( 64u );
		impactEvents_.clear();
		impactEvents_.reserve( cfg.maxImpactEventsPerStep );
		acousticEvents_.clear();
		acousticEvents_.reserve( cfg.maxAcousticEventsPerStep );
		weaponInstances_.clear();
		weaponInstances_.reserve( cfg.maxWeaponInstances );
		spallScratch_.assign( std::max<uint32_t>( 1u, cfg.maxSpallFragmentsPerImpact ), ProjectileStateGpu{} );
		activeCount_ = 0u;
		simTimeSec_ = 0.0f;
		nextProjectileId_ = 1u;
		nextWeaponInstanceId_ = 1u;
		initialized_ = true;
	}

	void resetSimulation() noexcept {
		activeCount_ = 0u;
		simTimeSec_ = 0.0f;
		impactEvents_.clear();
		acousticEvents_.clear();
	}

	[[nodiscard]] const BallisticsAndFirearmsConfig& config() const noexcept { return config_; }
	[[nodiscard]] bool isInitialized() const noexcept { return initialized_; }
	[[nodiscard]] uint32_t activeProjectileCount() const noexcept { return activeCount_; }
	[[nodiscard]] uint32_t maxProjectileCapacity() const noexcept {
		return static_cast<uint32_t>( projectiles_.size() );
	}
	[[nodiscard]] float simTimeSec() const noexcept { return simTimeSec_; }
	[[nodiscard]] std::span<const ProjectileStateGpu> activeProjectiles() const noexcept {
		return std::span<const ProjectileStateGpu>( projectiles_.data(), activeCount_ );
	}
	[[nodiscard]] std::span<ProjectileStateGpu> activeProjectilesMutable() noexcept {
		return std::span<ProjectileStateGpu>( projectiles_.data(), activeCount_ );
	}
	[[nodiscard]] std::span<const ProjectileAux> activeProjectileAux() const noexcept {
		return std::span<const ProjectileAux>( aux_.data(), activeCount_ );
	}
	[[nodiscard]] std::span<const BallisticImpactRecord> lastStepImpacts() const noexcept {
		return std::span<const BallisticImpactRecord>( impactEvents_.data(), impactEvents_.size() );
	}
	[[nodiscard]] std::span<const BallisticAcousticEventRecord> lastStepAcoustics() const noexcept {
		return std::span<const BallisticAcousticEventRecord>( acousticEvents_.data(), acousticEvents_.size() );
	}
	[[nodiscard]] uint32_t maxAcousticEventsPerStep() const noexcept {
		return config_.maxAcousticEventsPerStep;
	}
	[[nodiscard]] uint32_t maxWeaponInstances() const noexcept { return config_.maxWeaponInstances; }
	[[nodiscard]] uint32_t activeWeaponInstanceCount() const noexcept {
		uint32_t count = 0u;
		for ( const auto& w : weaponInstances_ ) {
			if ( w.active ) {
				++count;
			}
		}
		return count;
	}
	[[nodiscard]] std::span<const BallisticColliderGpu> colliders() const noexcept {
		return std::span<const BallisticColliderGpu>( colliders_.data(), colliders_.size() );
	}
	[[nodiscard]] std::span<const GuidedTargetState> guidedTargets() const noexcept {
		return std::span<const GuidedTargetState>( targets_.data(), targets_.size() );
	}

	// Register a managed weapon instance bounded by config_.maxWeaponInstances (zero steady-state alloc).
	[[nodiscard]] uint32_t registerWeaponInstance( const FirearmSpec& spec,
												   const WeaponRuntimeState& initialState = {} ) noexcept {
		if ( !initialized_ ) {
			return 0u;
		}
		for ( auto& w : weaponInstances_ ) {
			if ( !w.active ) {
				w.instanceId = nextWeaponInstanceId_++;
				w.spec = spec;
				w.state = initialState;
				w.active = true;
				return w.instanceId;
			}
		}
		if ( weaponInstances_.size() >= config_.maxWeaponInstances ||
			 weaponInstances_.size() >= weaponInstances_.capacity() ) {
			return 0u;
		}
		ManagedWeaponInstance inst{};
		inst.instanceId = nextWeaponInstanceId_++;
		inst.spec = spec;
		inst.state = initialState;
		inst.active = true;
		weaponInstances_.push_back( inst );
		return inst.instanceId;
	}

	bool unregisterWeaponInstance( uint32_t weaponId ) noexcept {
		for ( auto& w : weaponInstances_ ) {
			if ( w.active && w.instanceId == weaponId ) {
				w.active = false;
				return true;
			}
		}
		return false;
	}

	void clearWeaponInstances() noexcept { weaponInstances_.clear(); }

	[[nodiscard]] WeaponRuntimeState* weaponInstanceState( uint32_t weaponId ) noexcept {
		for ( auto& w : weaponInstances_ ) {
			if ( w.active && w.instanceId == weaponId ) {
				return &w.state;
			}
		}
		return nullptr;
	}

	[[nodiscard]] const WeaponRuntimeState* weaponInstanceState( uint32_t weaponId ) const noexcept {
		for ( const auto& w : weaponInstances_ ) {
			if ( w.active && w.instanceId == weaponId ) {
				return &w.state;
			}
		}
		return nullptr;
	}

	[[nodiscard]] WeaponFireResult
	triggerWeaponInstance( uint32_t weaponId, simd_float3 muzzlePosM, simd_float3 aimDir,
						   engine::core::fields::PhysicalFieldBus* fieldBus = nullptr,
						   uint32_t guidedTargetId = 0u ) noexcept {
		for ( auto& w : weaponInstances_ ) {
			if ( w.active && w.instanceId == weaponId ) {
				return triggerWeapon( w.spec, w.state, muzzlePosM, aimDir, fieldBus, guidedTargetId );
			}
		}
		return WeaponFireResult{};
	}

	// Register static/dynamic collider with up to 4 stratified armor layers (pre-reserved to 256, grows
	// dynamically for larger scenes).
	struct ColliderLayerStack {
		std::array<ArmorLayerSpec, 4> layers{};
		uint32_t layerCount = 0u;
	};

	void reserveColliders( size_t count ) {
		colliders_.reserve( count );
		colliderLayers_.reserve( count );
	}

	void reserveTargets( size_t count ) { targets_.reserve( count ); }

	bool addCollider( const BallisticColliderGpu& col, std::span<const ArmorLayerSpec> customLayers = {} ) {
		ColliderLayerStack stack{};
		if ( !customLayers.empty() ) {
			stack.layerCount = std::min<uint32_t>( 4u, static_cast<uint32_t>( customLayers.size() ) );
			for ( uint32_t i = 0u; i < stack.layerCount; ++i ) {
				stack.layers[i] = customLayers[i];
			}
		} else {
			stack.layerCount = 1u;
			stack.layers[0] = makeMaterialArmorLayer( static_cast<BallisticMaterialKind>( col.materialKind ),
													  col.thicknessM );
		}
		if ( colliders_.size() >= colliders_.capacity() ||
			 colliderLayers_.size() >= colliderLayers_.capacity() ) {
			const size_t nextCap =
				std::max<size_t>( 256u, std::max( colliders_.size(), colliderLayers_.size() ) * 2u );
			colliders_.reserve( nextCap );
			colliderLayers_.reserve( nextCap );
		}
		colliders_.push_back( col );
		colliderLayers_.push_back( stack );
		return true;
	}

	void clearColliders() noexcept {
		colliders_.clear();
		colliderLayers_.clear();
	}

	bool setGuidedTarget( const GuidedTargetState& tgt ) {
		for ( auto& existing : targets_ ) {
			if ( existing.targetId == tgt.targetId ) {
				existing = tgt;
				return true;
			}
		}
		targets_.push_back( tgt );
		return true;
	}

	void clearTargets() noexcept { targets_.clear(); }

	// Zero-allocation spawn directly into pre-allocated contiguous GPU/CPU slab.
	[[nodiscard]] uint32_t spawnProjectile( const ProjectileStateGpu& state,
											const ProjectileAux& aux ) noexcept {
		if ( activeCount_ >= projectiles_.size() ) {
			return 0u;
		}
		ProjectileStateGpu p = state;
		if ( p.projectileId == 0u ) {
			p.projectileId = nextProjectileId_++;
		} else {
			nextProjectileId_ = std::max( nextProjectileId_, p.projectileId + 1u );
		}
		const uint32_t flags = unpackProjFlags( p.packedMeta ) | kProjFlagActive;
		p.packedMeta = setProjFlags( p.packedMeta, flags );
		projectiles_[activeCount_] = p;
		aux_[activeCount_] = aux;
		++activeCount_;
		return p.projectileId;
	}

	// Computes effective weapon dispersion MOA including thermal barrel heating drift.
	[[nodiscard]] float computeEffectiveDispersionMoa( const FirearmSpec& spec,
													   const WeaponRuntimeState& state ) const noexcept {
		float moa = spec.baseDispersionMoa;
		if ( config_.enableBarrelThermalDrift && state.barrelTempK > config_.ambientTemperatureK ) {
			const float deltaT = state.barrelTempK - config_.ambientTemperatureK;
			moa += ( deltaT / 100.0f ) * config_.barrelMoaDriftPer100K;
		}
		if ( spec.isBlackPowder ) {
			moa *= ( 1.0f + 0.50f * std::clamp( state.fouling01, 0.0f, 1.0f ) );
		}
		return moa;
	}

	// Pull weapon trigger: handles pre-gunpowder draw curves, black-powder pan delay & wet misfire,
	// revolver cylinder gap bleed, shotgun choke pattern, HMG heating, RPG backblast, and railgun launch.
	[[nodiscard]] WeaponFireResult triggerWeapon( const FirearmSpec& spec, WeaponRuntimeState& state,
												  simd_float3 muzzlePosM, simd_float3 aimDir,
												  engine::core::fields::PhysicalFieldBus* fieldBus = nullptr,
												  uint32_t guidedTargetId = 0u ) noexcept {
		WeaponFireResult res{};
		res.triggered = true;
		res.muzzleSplAt1mDb = std::max( 0.0f, spec.muzzleSplAt1mDb - spec.suppressorAttenuationDb );

		if ( state.jammed ) {
			res.jammed = true;
			res.malfunction = state.lastMalfunction;
			return res;
		}
		if ( state.cycleCooldownSec > 0.0f || state.panFlashPending ) {
			return res;
		}
		if ( state.ammoInMagazine == 0u ) {
			return res;
		}

		const simd_float3 dirUnit = host_detail::safeNormalize( aimDir, simd_float3{ 1.0f, 0.0f, 0.0f } );

		// Sample local environmental wetness & weather from PhysicalFieldBus for black-powder misfire.
		float surfaceWet01 = 0.0f;
		float localRh01 = config_.ambientRelativeHumidity;
		float localRainMmHr = 0.0f;
		if ( fieldBus != nullptr ) {
			if ( fieldBus->thermalPhase().isEnabled() ) {
				const auto th = fieldBus->thermalPhase().sampleThermal( muzzlePosM );
				localRh01 = th.relativeHumidity01;
				localRainMmHr = th.rainRateMmHr;
			}
			if ( fieldBus->surfaceLiquid().hasProducers() ) {
				const auto liq = fieldBus->surfaceLiquid().sampleSurfaceLiquid( muzzlePosM );
				surfaceWet01 = std::clamp( liq.poreSaturation01 + 0.25f * liq.filmThicknessMm, 0.0f, 1.0f );
			}
		}

		// Misfire check (black-powder moisture + mechanical primer failure).
		const float misfireProb =
			( spec.isBlackPowder && config_.enableFlintlockWetnessMisfire )
				? evalBlackPowderMisfireProbability( spec, state, surfaceWet01, localRh01, localRainMmHr )
				: spec.baseMisfireProb;
		if ( host_detail::randUniform01( state.rngState ) < misfireProb ) {
			res.misfired = true;
			res.malfunction = ( spec.isBlackPowder && ( surfaceWet01 > 0.1f || localRainMmHr > 0.5f ) )
								  ? WeaponMalfunctionKind::WetPowderMisfire
								  : WeaponMalfunctionKind::FlintPanFailure;
			state.lastMalfunction = res.malfunction;
			++state.misfireCount;
			return res;
		}

		// Black-powder flintlock/matchlock/wheellock/percussion pan ignition delay state machine!
		if ( spec.panIgnitionDelayMaxSec > 1.0e-4f ) {
			const float uDelay = host_detail::randUniform01( state.rngState );
			const float delaySec = spec.panIgnitionDelayMinSec +
								   uDelay * ( spec.panIgnitionDelayMaxSec - spec.panIgnitionDelayMinSec );
			state.panFlashPending = true;
			state.ignitionDelayRemainingSec = delaySec;
			state.pendingMuzzlePosM = muzzlePosM;
			state.pendingAimDir = dirUnit;
			state.pendingTargetId = guidedTargetId;
			res.panFlashQueued = true;
			res.panIgnitionDelaySec = delaySec;
			return res;
		}

		return executeWeaponDischarge( spec, state, muzzlePosM, dirUnit, fieldBus, guidedTargetId );
	}

	// Advances weapon barrel thermal cooling, cyclic timer, flintlock pan-flash ignition delay, and cook-off.
	[[nodiscard]] WeaponFireResult
	stepWeaponState( const FirearmSpec& spec, WeaponRuntimeState& state, float dtSec,
					 engine::core::fields::PhysicalFieldBus* fieldBus = nullptr ) noexcept {
		WeaponFireResult out{};
		const float dt = std::clamp( dtSec, 0.0f, 0.1f );
		if ( dt <= 0.0f ) {
			return out;
		}

		if ( state.cycleCooldownSec > 0.0f ) {
			state.cycleCooldownSec = std::max( 0.0f, state.cycleCooldownSec - dt );
		}

		// Convective + Stefan-Boltzmann radiative barrel cooling.
		float ambT = config_.ambientTemperatureK;
		if ( fieldBus != nullptr && fieldBus->thermalPhase().isEnabled() ) {
			ambT = fieldBus->thermalPhase().sampleThermal( state.pendingMuzzlePosM ).temperatureK;
		}
		if ( state.barrelTempK > ambT && spec.barrelThermalMassJPerK > 1.0f ) {
			const float dT = state.barrelTempK - ambT;
			const float t4 = state.barrelTempK * state.barrelTempK * state.barrelTempK * state.barrelTempK;
			const float a4 = ambT * ambT * ambT * ambT;
			const float qCoolW = spec.barrelCoolingCoeffWPerK * dT + 5.6703744e-8f * 0.08f * ( t4 - a4 );
			state.barrelTempK =
				std::max( ambT, state.barrelTempK - ( qCoolW * dt ) / spec.barrelThermalMassJPerK );
		}

		// Complete flintlock / black-powder pan-flash ignition delay -> main charge fires!
		if ( state.panFlashPending ) {
			state.ignitionDelayRemainingSec -= dt;
			if ( state.ignitionDelayRemainingSec <= 0.0f ) {
				state.panFlashPending = false;
				state.ignitionDelayRemainingSec = 0.0f;
				return executeWeaponDischarge( spec, state, state.pendingMuzzlePosM, state.pendingAimDir,
											   fieldBus, state.pendingTargetId );
			}
		}

		// Closed-bolt thermal cook-off check when chambered round exceeds cook-off temperature!
		if ( !spec.isOpenBolt && spec.era != kEraPreGunpowder && spec.era != kEraElectromagneticDirected &&
			 state.ammoInMagazine > 0u && state.barrelTempK >= config_.barrelCookoffTempK ) {
			state.lastMalfunction = WeaponMalfunctionKind::BarrelCookoff;
			++state.cookoffCount;
			out = executeWeaponDischarge( spec, state, state.pendingMuzzlePosM, state.pendingAimDir, fieldBus,
										  state.pendingTargetId );
			out.malfunction = WeaponMalfunctionKind::BarrelCookoff;
		}
		return out;
	}

	// Speed-of-light directed-energy laser / particle beam thermal ablation raycast.
	[[nodiscard]] DirectedEnergyHitResult
	fireDirectedEnergyBeam( const FirearmSpec& spec, simd_float3 originM, simd_float3 dir, float maxRangeM,
							engine::core::fields::PhysicalFieldBus* fieldBus = nullptr ) const noexcept {
		DirectedEnergyHitResult out{};
		const simd_float3 dUnit = host_detail::safeNormalize( dir, simd_float3{ 1.0f, 0.0f, 0.0f } );
		const float range = std::max( 1.0f, maxRangeM );
		const simd_float3 endPos = originM + dUnit * range;

		float bestT = 2.0f;
		simd_float3 bestN{ 0.0f, 0.0f, 1.0f };
		uint32_t bestColId = 0u;
		BallisticMaterialKind bestMat = kMatAir;

		for ( const auto& col : colliders_ ) {
			float tHit = 2.0f;
			float nx = 0.0f, ny = 0.0f, nz = 1.0f;
			if ( intersectSweptSegmentCollider( originM.x, originM.y, originM.z, endPos.x, endPos.y, endPos.z,
												col, tHit, nx, ny, nz ) &&
				 tHit < bestT ) {
				bestT = tHit;
				bestN = simd_float3{ nx, ny, nz };
				bestColId = col.colliderId;
				bestMat = static_cast<BallisticMaterialKind>( col.materialKind );
			}
		}
		if ( fieldBus != nullptr && fieldBus->geometrySdf().hasRaycastProducers() ) {
			const auto rh = fieldBus->geometrySdf().raycast( originM, dUnit, range );
			if ( rh.hit ) {
				const float tBus = rh.distanceM / range;
				if ( tBus < bestT ) {
					bestT = tBus;
					bestN = rh.normal;
					bestColId = rh.bodyOrInstanceId;
					bestMat = kMatMildSteel;
				}
			}
		}

		if ( bestT > 1.0f ) {
			return out;
		}

		out.hit = true;
		out.distanceM = bestT * range;
		out.hitPosM = originM + dUnit * out.distanceM;
		out.hitNormal = bestN;
		out.colliderId = bestColId;
		out.material = bestMat;

		// Atmospheric Beer-Lambert extinction due to rain/humidity/aerosols.
		float rainMmHr = 0.0f;
		float rh01 = config_.ambientRelativeHumidity;
		if ( fieldBus != nullptr && fieldBus->thermalPhase().isEnabled() ) {
			const auto th = fieldBus->thermalPhase().sampleThermal( out.hitPosM );
			rainMmHr = th.rainRateMmHr;
			rh01 = th.relativeHumidity01;
		}
		const float alphaPerM = 0.00018f + 0.0008f * rh01 + 0.0045f * std::max( 0.0f, rainMmHr );
		out.atmosphericTransmittance01 = std::exp( -alphaPerM * out.distanceM );

		// Beam divergence spot area (~1.5 cm baseline expanding slightly with distance).
		const float spotRadiusM = 0.015f + 0.00004f * out.distanceM;
		const float spotAreaM2 = kBalPi * spotRadiusM * spotRadiusM;
		const float pulseEnergyJ = spec.beamPowerW * std::max( 0.001f, spec.beamPulseDurSec );
		out.deliveredFluenceJm2 = ( pulseEnergyJ * out.atmosphericTransmittance01 ) / spotAreaM2;

		const ArmorLayerSpec targetLayer = makeMaterialArmorLayer( bestMat, 0.05f );
		// Specific heat of ablation (~35 MJ/kg for steel, ~5 MJ/kg for wood/organics).
		const float qAblationJPerKg =
			( bestMat == kMatMildSteel || bestMat == kMatRolledHomogeneousArmor ) ? 35.0e6f : 5.5e6f;
		const float absorptivity =
			( bestMat == kMatMildSteel || bestMat == kMatRolledHomogeneousArmor ) ? 0.35f : 0.78f;
		out.ablationDepthMm =
			( ( out.deliveredFluenceJm2 * absorptivity ) / ( targetLayer.densityKgM3 * qAblationJPerKg ) ) *
			1000.0f;
		out.ignitedSurface = ( out.deliveredFluenceJm2 * absorptivity > 4.5e5f );

		if ( fieldBus != nullptr && fieldBus->porousSubstrate().hasFeedbackReceivers() && out.ignitedSurface ) {
			(void)fieldBus->porousSubstrate().applySurfaceFeedback(
				out.hitPosM, 0.0f, std::clamp( out.ablationDepthMm * 0.25f, 0.05f, 1.0f ), 0.0f );
		}
		return out;
	}

	// Deterministic fixed-timestep CPU 6-DOF ballistic step + wind field + PN guidance + swept CCD + terminal
	// physics. Guaranteed 0 heap allocations in steady state.
	void step( float dtSec, engine::core::fields::PhysicalFieldBus* fieldBus = nullptr ) noexcept {
		const float dt = std::clamp( dtSec, 0.0f, 0.05f );
		if ( dt <= 0.0f || !initialized_ ) {
			return;
		}
		impactEvents_.clear();
		acousticEvents_.clear();
		for ( auto& w : weaponInstances_ ) {
			if ( w.active ) {
				(void)stepWeaponState( w.spec, w.state, dt, fieldBus );
			}
		}

		const float ambRho = evalAirDensityKgM3( config_.ambientAltitudeM, config_.ambientTemperatureK,
												 config_.ambientRelativeHumidity, config_.ambientPressurePa );
		const float ambSound =
			evalSpeedOfSoundMps( config_.ambientTemperatureK, config_.ambientRelativeHumidity );
		const float latRad = config_.earthLatitudeDeg * kBalDegToRad;

		BallisticStepParamsGpu params{};
		params.dtSec = dt;
		params.gravityX = config_.gravityMps2.x;
		params.gravityY = config_.gravityMps2.y;
		params.gravityZ = config_.gravityMps2.z;
		params.airDensityKgM3 = ambRho;
		params.speedOfSoundMps = ambSound;
		params.coriolisSinLat = std::sin( latRad );
		params.coriolisCosLat = std::cos( latRad );
		params.magnusLiftCoeff = config_.magnusLiftCoeff;
		params.maxYawDragMultiplier = config_.maxYawDragMultiplier;
		params.projectileCount = activeCount_;
		params.colliderCount = static_cast<uint32_t>( colliders_.size() );
		params.stepFlags = kStepFlagNone;
		if ( config_.enableMagnusSpinDrift ) {
			params.stepFlags |= kStepFlagEnableMagnus;
		}
		if ( config_.enableCoriolis ) {
			params.stepFlags |= kStepFlagEnableCoriolis;
		}
		if ( config_.enableSweptCcd ) {
			params.stepFlags |= kStepFlagEnableSweptCcd;
		}
		params.stepFlags |= kStepFlagEnableRocketThrust;

		// Snapshot initial count so spall spawned mid-step begins stepping on the next tick cleanly.
		const uint32_t stepCount = activeCount_;
		for ( uint32_t i = 0u; i < stepCount; ++i ) {
			ProjectileStateGpu& p = projectiles_[i];
			ProjectileAux& a = aux_[i];
			uint32_t flags = unpackProjFlags( p.packedMeta );
			if ( ( flags & kProjFlagActive ) == 0u ) {
				continue;
			}

			BallisticStepParamsGpu localParams = params;
			if ( config_.enableWindFieldCoupling && fieldBus != nullptr &&
				 fieldBus->velocityPressure().hasProducers() ) {
				const auto vp = fieldBus->velocityPressure().sampleVelocityPressure(
					simd_float3{ p.posX, p.posY, p.posZ } );
				localParams.windX = vp.velX;
				localParams.windY = vp.velY;
				localParams.windZ = vp.velZ;
				if ( vp.densityKgM3 > 0.05f ) {
					localParams.airDensityKgM3 = vp.densityKgM3;
				}
				if ( vp.temperatureK > 150.0f ) {
					localParams.speedOfSoundMps =
						evalSpeedOfSoundMps( vp.temperatureK, config_.ambientRelativeHumidity );
				}
			}

			// Rocket burn-phase thrust & propellant mass depletion (shared CPU/GPU evaluator).
			ProjectileRocketBurnGpu burn{};
			burn.rocketThrustN = a.rocketThrustN;
			burn.rocketMassFlowKgPerS = a.rocketMassFlowKgPerS;
			burn.dryMassKg = a.dryMassKg;
			const float thrustAccel = advanceRocketBurnState( p, localParams, burn );
			flags = unpackProjFlags( p.packedMeta );

			// 3D Proportional Navigation (PN) guidance acceleration: a_cmd = N * V_c * (omega_LOS x u_vel).
			simd_float3 pnAccel{ 0.0f, 0.0f, 0.0f };
			if ( ( flags & kProjFlagGuidedPN ) != 0u && a.guidedPnGainN > 0.0f && p.targetAndSourceId != 0u ) {
				const GuidedTargetState* tgt = findTarget( p.targetAndSourceId );
				if ( tgt != nullptr && tgt->active ) {
					const simd_float3 rVec{ tgt->posM.x - p.posX, tgt->posM.y - p.posY, tgt->posM.z - p.posZ };
					const float rSq = simd_dot( rVec, rVec );
					if ( rSq > 0.04f ) {
						const simd_float3 vM{ p.velX, p.velY, p.velZ };
						const simd_float3 vRel = tgt->velMps - vM;
						const simd_float3 omegaLos = simd_cross( rVec, vRel ) / rSq;
						const float rLen = std::sqrt( rSq );
						const float closingSpeed = std::max( 20.0f, -simd_dot( vRel, rVec ) / rLen );
						const simd_float3 vUnit = host_detail::safeNormalize( vM, rVec / rLen );
						pnAccel = simd_cross( omegaLos, vUnit ) * ( a.guidedPnGainN * closingSpeed );
						// Subtract gravity component so missile maintains level/diving intercept lead.
						pnAccel -= config_.gravityMps2;
						const float maxA = a.guidedMaxLateralG * kBalStdGravityMps2;
						const float aMag = simd_length( pnAccel );
						if ( aMag > maxA && aMag > 1.0e-5f ) {
							pnAccel *= ( maxA / aMag );
						}
					}
				}
			}

			float prevX = p.posX;
			float prevY = p.posY;
			float prevZ = p.posZ;
			stepProjectileRk2( p, localParams, thrustAccel, prevX, prevY, prevZ );

			if ( ( flags & kProjFlagGuidedPN ) != 0u ) {
				p.velX += pnAccel.x * dt;
				p.velY += pnAccel.y * dt;
				p.velZ += pnAccel.z * dt;
				p.posX += 0.5f * pnAccel.x * dt * dt;
				p.posY += 0.5f * pnAccel.y * dt * dt;
				p.posZ += 0.5f * pnAccel.z * dt * dt;
			}

			// Incremental Litz gyroscopic spin-drift displacement for stabilized rifled projectiles.
			if ( config_.enableMagnusSpinDrift && a.stabilitySg >= 1.0f &&
				 std::fabs( p.spinRateRadPerS ) > 50.0f ) {
				const float totalDrift = evalSpinDriftMeters( a.stabilitySg, p.ageSec, a.twistSign );
				const float deltaDrift = totalDrift - a.spinDriftAppliedM;
				a.spinDriftAppliedM = totalDrift;
				const simd_float3 velDir = host_detail::safeNormalize( simd_float3{ p.velX, p.velY, p.velZ },
																	   simd_float3{ 1.0f, 0.0f, 0.0f } );
				const simd_float3 rightVec = host_detail::safeNormalize(
					simd_cross( velDir, simd_float3{ 0.0f, 0.0f, 1.0f } ), simd_float3{ 0.0f, -1.0f, 0.0f } );
				p.posX += rightVec.x * deltaDrift;
				p.posY += rightVec.y * deltaDrift;
				p.posZ += rightVec.z * deltaDrift;
			}

			// Continuous swept-segment CCD against local colliders & PhysicalFieldBus geometry port.
			if ( config_.enableSweptCcd ) {
				resolveSweptCollision( p, a, simd_float3{ prevX, prevY, prevZ }, fieldBus );
			}
		}

		compactInactiveProjectiles();
		simTimeSec_ += dt;
	}

	// Query separated supersonic Mach-cone crack vs delayed muzzle-blast arrival for an active projectile
	// index.
	[[nodiscard]] AcousticArrivalResultGpu queryAcousticArrival( uint32_t activeIdx,
																 simd_float3 listenerPosM ) const noexcept {
		if ( activeIdx >= activeCount_ ) {
			return AcousticArrivalResultGpu{};
		}
		const ProjectileStateGpu& p = projectiles_[activeIdx];
		const ProjectileAux& a = aux_[activeIdx];
		AcousticListenerQueryGpu q{};
		q.muzzleX = a.muzzlePosM.x;
		q.muzzleY = a.muzzlePosM.y;
		q.muzzleZ = a.muzzlePosM.z;
		q.fireTimeSec = a.fireTimeSec;
		q.listenerX = listenerPosM.x;
		q.listenerY = listenerPosM.y;
		q.listenerZ = listenerPosM.z;
		q.muzzleSplAt1mDb = a.muzzleSplAt1mDb;
		q.suppressorAttenuationDb = a.suppressorAttenuationDb;
		q.speedOfSoundMps = evalSpeedOfSoundMps( config_.ambientTemperatureK, config_.ambientRelativeHumidity );
		q.projectileLengthM = a.lengthM;
		return evalAcousticArrival( q, p.posX, p.posY, p.posZ, p.velX, p.velY, p.velZ, p.diameterM );
	}

private:
	bool recordAcousticEvent( const BallisticAcousticEventRecord& ev ) noexcept {
		if ( acousticEvents_.size() >= config_.maxAcousticEventsPerStep ||
			 acousticEvents_.size() >= acousticEvents_.capacity() ) {
			return false;
		}
		acousticEvents_.push_back( ev );
		return true;
	}

	[[nodiscard]] const GuidedTargetState* findTarget( uint32_t targetId ) const noexcept {
		for ( const auto& t : targets_ ) {
			if ( t.targetId == targetId ) {
				return &t;
			}
		}
		return nullptr;
	}

	[[nodiscard]] WeaponFireResult executeWeaponDischarge( const FirearmSpec& spec, WeaponRuntimeState& state,
														   simd_float3 muzzlePosM, simd_float3 dirUnit,
														   engine::core::fields::PhysicalFieldBus* fieldBus,
														   uint32_t guidedTargetId ) noexcept {
		WeaponFireResult res{};
		res.triggered = true;
		res.launchedImmediately = true;
		res.muzzleSplAt1mDb = std::max( 0.0f, spec.muzzleSplAt1mDb - spec.suppressorAttenuationDb );

		if ( state.ammoInMagazine == 0u ) {
			res.launchedImmediately = false;
			return res;
		}
		--state.ammoInMagazine;
		++state.shotsFired;
		state.pendingMuzzlePosM = muzzlePosM;
		state.pendingAimDir = dirUnit;
		state.pendingTargetId = guidedTargetId;

		if ( spec.cyclicRateRpm > 0.1f ) {
			state.cycleCooldownSec = 60.0f / spec.cyclicRateRpm;
		}

		// Thermal barrel heating & black-powder fouling accumulation.
		if ( spec.barrelThermalMassJPerK > 1.0f && spec.heatPerShotJ > 0.0f ) {
			state.barrelTempK += spec.heatPerShotJ / spec.barrelThermalMassJPerK;
		}
		if ( spec.isBlackPowder ) {
			state.fouling01 = std::min( 1.0f, state.fouling01 + spec.foulingPerShot );
			res.smokeCloudEmitted = true;
		}

		// Compute effective launch velocity (bows, railguns, cylinder-gap bleed).
		float launchVel = spec.cartridge.muzzleVelMps;
		if ( spec.era == kEraPreGunpowder && spec.drawWeightN > 0.0f ) {
			float storedJ = 0.0f;
			launchVel =
				evalBowLaunchSpeedMps( spec, spec.cartridge.massKg, &storedJ, &res.archersParadoxFreqHz );
		} else if ( spec.weaponClass == kWeaponRailgun ) {
			launchVel = evalRailgunLaunchSpeedMps( spec, spec.cartridge.massKg );
		}
		if ( spec.cylinderGapVelLossFrac > 0.0f ) {
			launchVel *= ( 1.0f - std::clamp( spec.cylinderGapVelLossFrac, 0.0f, 0.25f ) );
			res.cylinderGapFlashFraction = spec.cylinderGapVelLossFrac;
		}

		// Compute dispersion cone (base + thermal drift + shotgun choke spread).
		const float effMoa = computeEffectiveDispersionMoa( spec, state );
		res.effectiveDispersionMoa = effMoa;
		res.effectiveMuzzleVelMps = launchVel;

		const float baseSigmaRad = ( effMoa / 60.0f ) * kBalDegToRad * 0.5f;
		const float pelletSigmaRad =
			( ( spec.cartridge.pelletSpreadMoa * chokeSpreadMultiplier( spec.choke ) ) / 60.0f ) *
			kBalDegToRad * 0.5f;

		// Rifling axial spin rate & Don Miller gyroscopic stability Sg.
		float spinRadPerS = 0.0f;
		float sg = 2.0f;
		float twistSign = 1.0f;
		if ( std::fabs( spec.riflingTwistMPerTurn ) > 1.0e-4f ) {
			twistSign = ( spec.riflingTwistMPerTurn >= 0.0f ) ? 1.0f : -1.0f;
			spinRadPerS = ( kBalTwoPi * launchVel ) / spec.riflingTwistMPerTurn;
			sg = evalMillerGyroStabilitySg( spec.cartridge.massKg, spec.cartridge.diameterM,
											spec.cartridge.lengthM, spec.riflingTwistMPerTurn, launchVel,
											config_.ambientTemperatureK, config_.ambientPressurePa );
		}

		const float speedOfSound =
			evalSpeedOfSoundMps( config_.ambientTemperatureK, config_.ambientRelativeHumidity );
		const uint32_t count = std::max( 1u, spec.cartridge.pelletCount );

		// Apply weapon-level aim jitter once, then per-pellet choke spread.
		const simd_float3 shotAxis =
			host_detail::perturbDirectionConeRad( dirUnit, baseSigmaRad, state.rngState );

		for ( uint32_t pi = 0u; pi < count; ++pi ) {
			const simd_float3 pDir =
				( count > 1u )
					? host_detail::perturbDirectionConeRad( shotAxis, pelletSigmaRad, state.rngState )
					: shotAxis;
			ProjectileStateGpu p{};
			p.posX = muzzlePosM.x;
			p.posY = muzzlePosM.y;
			p.posZ = muzzlePosM.z;
			p.ageSec = 0.0f;
			p.velX = pDir.x * launchVel;
			p.velY = pDir.y * launchVel;
			p.velZ = pDir.z * launchVel;
			p.massKg = spec.cartridge.massKg;
			p.ballisticCoeffKgM2 = spec.cartridge.ballisticCoeffKgM2;
			p.diameterM = spec.cartridge.diameterM;
			p.spinRateRadPerS = spinRadPerS;
			p.yawDeg = ( std::fabs( spec.riflingTwistMPerTurn ) > 1.0e-4f && sg < 1.0f ) ? 8.0f : 0.0f;
			p.burnTimeRemainingSec = spec.cartridge.rocketBurnTimeSec;
			p.targetAndSourceId = guidedTargetId;

			uint32_t pFlags = kProjFlagActive;
			if ( launchVel > speedOfSound ) {
				pFlags |= kProjFlagSupersonic;
			}
			if ( std::fabs( spec.riflingTwistMPerTurn ) > 1.0e-4f && sg < 1.0f ) {
				pFlags |= kProjFlagTumbling;
			}
			if ( spec.cartridge.rocketBurnTimeSec > 0.0f && spec.cartridge.rocketThrustN > 0.0f ) {
				pFlags |= kProjFlagRocketBurning;
			}
			if ( spec.cartridge.guidedPnGainN > 0.0f && guidedTargetId != 0u ) {
				pFlags |= kProjFlagGuidedPN;
			}
			if ( spec.cartridge.isTracer ) {
				pFlags |= kProjFlagTracer;
			}
			if ( spec.cartridge.isIncendiary ) {
				pFlags |= kProjFlagIncendiary;
			}
			p.packedMeta = packProjectileMeta( spec.cartridge.ammoType, spec.cartridge.dragModel,
											   spec.weaponClass, pFlags );

			ProjectileAux aux{};
			aux.muzzlePosM = muzzlePosM;
			aux.fireTimeSec = simTimeSec_;
			aux.lengthM = spec.cartridge.lengthM;
			aux.dryMassKg =
				( spec.cartridge.dryMassKg > 0.0f ) ? spec.cartridge.dryMassKg : spec.cartridge.massKg;
			aux.rocketThrustN = spec.cartridge.rocketThrustN;
			aux.rocketMassFlowKgPerS = spec.cartridge.rocketMassFlowKgPerS;
			aux.guidedPnGainN = spec.cartridge.guidedPnGainN;
			aux.guidedMaxLateralG = spec.cartridge.guidedMaxLateralG;
			aux.stabilitySg = sg;
			aux.twistSign = twistSign;
			aux.armorPenetrationFactor = spec.cartridge.armorPenetrationFactor;
			aux.heatJetPenetrationRhaM = spec.cartridge.heatJetPenetrationRhaM;
			aux.muzzleSplAt1mDb = spec.muzzleSplAt1mDb;
			aux.suppressorAttenuationDb = spec.suppressorAttenuationDb;

			const uint32_t spawnedId = spawnProjectile( p, aux );
			if ( spawnedId != 0u ) {
				if ( res.firstProjectileId == 0u ) {
					res.firstProjectileId = spawnedId;
				}
				++res.projectilesSpawned;
			}
		}

		// Emit muzzle blast or RPG/ATGM rearward backblast impulse into PhysicalFieldBus and acoustic log.
		if ( spec.backblastOverpressurePa > 100.0f ) {
			const simd_float3 backPos = muzzlePosM - dirUnit * 1.5f;
			BallisticAcousticEventRecord ae{};
			ae.projectileId = res.firstProjectileId;
			ae.kind = BallisticAcousticEventKind::Backblast;
			ae.worldPosM = backPos;
			ae.dirUnit = -dirUnit;
			ae.splAt1mDb = res.muzzleSplAt1mDb;
			ae.overpressurePa = spec.backblastOverpressurePa;
			ae.simTimeSec = simTimeSec_;
			(void)recordAcousticEvent( ae );
			if ( fieldBus != nullptr && fieldBus->velocityPressure().isEnabled() ) {
				engine::core::fields::PressureImpulseEventGpu bb{};
				bb.worldX = backPos.x;
				bb.worldY = backPos.y;
				bb.worldZ = backPos.z;
				bb.overpressurePa = spec.backblastOverpressurePa;
				bb.impulseDirX = -dirUnit.x;
				bb.impulseDirY = -dirUnit.y;
				bb.impulseDirZ = -dirUnit.z;
				bb.sourceAndFlags = engine::core::fields::packPressureImpulseMeta(
					engine::core::fields::kPressureSourceBlastShock,
					engine::core::fields::kPressureFlagSupersonicShock |
						engine::core::fields::kPressureFlagStructuralHazard );
				res.backblastEmitted = fieldBus->velocityPressure().pushPressureImpulse( bb );
			}
		} else if ( spec.muzzleSplAt1mDb > 130.0f ) {
			const float effSpl = std::max( 60.0f, spec.muzzleSplAt1mDb - spec.suppressorAttenuationDb );
			const float overpressurePa = 2.0e-5f * std::pow( 10.0f, effSpl / 20.0f );
			BallisticAcousticEventRecord ae{};
			ae.projectileId = res.firstProjectileId;
			ae.kind = BallisticAcousticEventKind::MuzzleBlast;
			ae.worldPosM = muzzlePosM;
			ae.dirUnit = dirUnit;
			ae.splAt1mDb = effSpl;
			ae.overpressurePa = overpressurePa;
			ae.simTimeSec = simTimeSec_;
			const bool recorded = recordAcousticEvent( ae );
			if ( recorded && fieldBus != nullptr && fieldBus->velocityPressure().isEnabled() ) {
				engine::core::fields::PressureImpulseEventGpu mb{};
				mb.worldX = muzzlePosM.x;
				mb.worldY = muzzlePosM.y;
				mb.worldZ = muzzlePosM.z;
				mb.overpressurePa = overpressurePa;
				mb.impulseDirX = dirUnit.x;
				mb.impulseDirY = dirUnit.y;
				mb.impulseDirZ = dirUnit.z;
				mb.sourceAndFlags = engine::core::fields::packPressureImpulseMeta(
					engine::core::fields::kPressureSourcePneumaticRupture,
					engine::core::fields::kPressureFlagAcousticOnly );
				(void)fieldBus->velocityPressure().pushPressureImpulse( mb );
			}
		}

		return res;
	}

	void resolveSweptCollision( ProjectileStateGpu& p, const ProjectileAux& aux, simd_float3 prevPosM,
								engine::core::fields::PhysicalFieldBus* fieldBus ) noexcept {
		const simd_float3 nextPosM{ p.posX, p.posY, p.posZ };
		const simd_float3 seg = nextPosM - prevPosM;
		const float segLen = simd_length( seg );
		if ( segLen <= 1.0e-6f ) {
			return;
		}

		float bestT = 2.0f;
		simd_float3 bestN{ 0.0f, 0.0f, 1.0f };
		int32_t bestColIndex = -1;
		uint32_t bestColId = 0u;
		BallisticMaterialKind bestMat = kMatAir;

		for ( size_t ci = 0u; ci < colliders_.size(); ++ci ) {
			float tHit = 2.0f;
			float nx = 0.0f, ny = 0.0f, nz = 1.0f;
			if ( intersectSweptSegmentCollider( prevPosM.x, prevPosM.y, prevPosM.z, nextPosM.x, nextPosM.y,
												nextPosM.z, colliders_[ci], tHit, nx, ny, nz ) &&
				 tHit < bestT ) {
				bestT = tHit;
				bestN = simd_float3{ nx, ny, nz };
				bestColIndex = static_cast<int32_t>( ci );
				bestColId = colliders_[ci].colliderId;
				bestMat = static_cast<BallisticMaterialKind>( colliders_[ci].materialKind );
			}
		}

		if ( fieldBus != nullptr && fieldBus->geometrySdf().hasRaycastProducers() ) {
			const auto rh = fieldBus->geometrySdf().raycast( prevPosM, seg / segLen, segLen );
			if ( rh.hit ) {
				const float tBus = rh.distanceM / segLen;
				if ( tBus < bestT ) {
					bestT = tBus;
					bestN = rh.normal;
					bestColIndex = -1;
					bestColId = rh.bodyOrInstanceId;
					bestMat = kMatConcreteReinforced;
				}
			}
		}

		if ( bestT > 1.0f ) {
			return;
		}

		const simd_float3 hitPos = prevPosM + seg * bestT;
		const simd_float3 vel{ p.velX, p.velY, p.velZ };
		const float impactSpeed = simd_length( vel );
		const float cosObl =
			( impactSpeed > 1.0e-4f ) ? std::clamp( -simd_dot( vel / impactSpeed, bestN ), 0.0f, 1.0f ) : 1.0f;
		const float obliquityRad = std::acos( cosObl );

		BallisticImpactRecord rec{};
		rec.projectileId = p.projectileId;
		rec.colliderId = bestColId;
		rec.material = bestMat;
		rec.hitPosM = hitPos;
		rec.hitNormal = bestN;
		rec.impactSpeedMps = impactSpeed;
		rec.obliquityRad = obliquityRad;

		const uint32_t ammoType = unpackProjAmmoType( p.packedMeta );

		// 1. Check Birkhoff / Hutchings obliquity ricochet first.
		if ( config_.enableRicochet ) {
			const RicochetResult ric =
				evaluateRicochet( vel, bestN, bestMat, static_cast<AmmoType>( ammoType ), p.projectileId,
								  config_.ricochetCriticalObliquityScale );
			if ( ric.ricocheted ) {
				p.posX = hitPos.x + bestN.x * 0.005f;
				p.posY = hitPos.y + bestN.y * 0.005f;
				p.posZ = hitPos.z + bestN.z * 0.005f;
				p.velX = ric.reflectedVelMps.x;
				p.velY = ric.reflectedVelMps.y;
				p.velZ = ric.reflectedVelMps.z;
				p.yawDeg = std::min( 75.0f, p.yawDeg + 30.0f );
				p.packedMeta =
					setProjFlags( p.packedMeta, unpackProjFlags( p.packedMeta ) | kProjFlagTumbling );
				rec.ricocheted = true;
				rec.exitSpeedMps = simd_length( ric.reflectedVelMps );
				BallisticAcousticEventRecord ricAe{};
				ricAe.projectileId = p.projectileId;
				ricAe.kind = BallisticAcousticEventKind::RicochetPing;
				ricAe.worldPosM = hitPos;
				ricAe.dirUnit = bestN;
				ricAe.splAt1mDb = std::clamp( 95.0f + 0.04f * impactSpeed, 80.0f, 145.0f );
				ricAe.overpressurePa = 2.0e-5f * std::pow( 10.0f, ricAe.splAt1mDb / 20.0f );
				ricAe.simTimeSec = simTimeSec_;
				(void)recordAcousticEvent( ricAe );
				if ( impactEvents_.size() < config_.maxImpactEventsPerStep &&
					 impactEvents_.size() < impactEvents_.capacity() ) {
					impactEvents_.push_back( rec );
				}
				return;
			}
		}

		// 2. Evaluate stratified penetration or biological tissue wound.
		if ( bestMat == kMatFleshSoftTissue ) {
			const float thick =
				( bestColIndex >= 0 ) ? colliders_[static_cast<size_t>( bestColIndex )].thicknessM : 0.25f;
			(void)evaluateBiologicalWoundAndEmitBlood( p, hitPos, vel, thick, true, fieldBus, config_ );
		}

		std::array<ArmorLayerSpec, 1> fallbackLayer{ makeMaterialArmorLayer( bestMat, 0.15f ) };
		std::span<const ArmorLayerSpec> layerSpan = fallbackLayer;
		if ( bestColIndex >= 0 ) {
			const auto& st = colliderLayers_[static_cast<size_t>( bestColIndex )];
			layerSpan = std::span<const ArmorLayerSpec>( st.layers.data(), st.layerCount );
		}

		const StratifiedPenetrationResult pen = evaluateStratifiedPenetration(
			p, hitPos, vel, bestN, layerSpan, config_, spallScratch_, nextProjectileId_,
			aux.armorPenetrationFactor, aux.heatJetPenetrationRhaM );

		rec.penetrated = pen.penetratedAllLayers;
		rec.exitSpeedMps = pen.exitSpeedMps;
		rec.spallSpawned = pen.spallCount;

		// Spawn backface spall fragments directly into pre-allocated pool (0 heap allocs).
		const uint32_t spawnSpall =
			std::min<uint32_t>( pen.spallCount, static_cast<uint32_t>( spallScratch_.size() ) );
		for ( uint32_t si = 0u; si < spawnSpall; ++si ) {
			ProjectileAux spAux{};
			spAux.muzzlePosM = hitPos;
			spAux.fireTimeSec = simTimeSec_;
			spAux.lengthM = spallScratch_[si].diameterM;
			spAux.dryMassKg = spallScratch_[si].massKg;
			spAux.stabilitySg = 0.0f;
			(void)spawnProjectile( spallScratch_[si], spAux );
		}

		if ( pen.penetratedAllLayers ) {
			const simd_float3 exitDir = host_detail::safeNormalize( pen.exitVelMps, seg / segLen );
			const simd_float3 exitPos = hitPos + exitDir * ( pen.totalThicknessTraversedM + 0.005f );
			p.posX = exitPos.x;
			p.posY = exitPos.y;
			p.posZ = exitPos.z;
			p.velX = pen.exitVelMps.x;
			p.velY = pen.exitVelMps.y;
			p.velZ = pen.exitVelMps.z;
		} else {
			p.posX = hitPos.x;
			p.posY = hitPos.y;
			p.posZ = hitPos.z;
			p.velX = 0.0f;
			p.velY = 0.0f;
			p.velZ = 0.0f;
			p.packedMeta = setProjFlags( p.packedMeta, unpackProjFlags( p.packedMeta ) & ~kProjFlagActive );
		}

		BallisticAcousticEventRecord impAe{};
		impAe.projectileId = p.projectileId;
		impAe.kind = BallisticAcousticEventKind::ImpactCrack;
		impAe.worldPosM = hitPos;
		impAe.dirUnit = bestN;
		impAe.splAt1mDb = std::clamp( 90.0f + 0.035f * impactSpeed, 75.0f, 150.0f );
		impAe.overpressurePa = 2.0e-5f * std::pow( 10.0f, impAe.splAt1mDb / 20.0f );
		impAe.simTimeSec = simTimeSec_;
		(void)recordAcousticEvent( impAe );

		if ( impactEvents_.size() < config_.maxImpactEventsPerStep &&
			 impactEvents_.size() < impactEvents_.capacity() ) {
			impactEvents_.push_back( rec );
		}
	}

	void compactInactiveProjectiles() noexcept {
		uint32_t i = 0u;
		while ( i < activeCount_ ) {
			if ( ( unpackProjFlags( projectiles_[i].packedMeta ) & kProjFlagActive ) == 0u ) {
				const uint32_t last = activeCount_ - 1u;
				if ( i != last ) {
					projectiles_[i] = projectiles_[last];
					aux_[i] = aux_[last];
				}
				--activeCount_;
			} else {
				++i;
			}
		}
	}

	BallisticsAndFirearmsConfig config_{};
	std::vector<ProjectileStateGpu> projectiles_{};
	std::vector<ProjectileAux> aux_{};
	std::vector<BallisticColliderGpu> colliders_{};
	std::vector<ColliderLayerStack> colliderLayers_{};
	std::vector<GuidedTargetState> targets_{};
	std::vector<BallisticImpactRecord> impactEvents_{};
	std::vector<BallisticAcousticEventRecord> acousticEvents_{};
	std::vector<ManagedWeaponInstance> weaponInstances_{};
	std::vector<ProjectileStateGpu> spallScratch_{};
	uint32_t activeCount_{ 0u };
	float simTimeSec_{ 0.0f };
	uint32_t nextProjectileId_{ 1u };
	uint32_t nextWeaponInstanceId_{ 1u };
	bool initialized_{ false };
};

#ifdef __OBJC__

// Objective-C++ Metal 3.1 GPU batch compute runner for thousands of concurrent projectiles + swept CCD.
class BallisticsMetalGpuBatch {
public:
	BallisticsMetalGpuBatch() noexcept = default;

	bool initialize( id<MTLDevice> device, id<MTLLibrary> library, uint32_t maxProjectiles,
					 uint32_t maxColliders, NSError** outError = nullptr ) {
		if ( device == nil || library == nil || maxProjectiles == 0u ) {
			return false;
		}
		queue_ = [device newCommandQueue];
		if ( queue_ == nil ) {
			return false;
		}
		id<MTLFunction> fnStep = [library newFunctionWithName:@"stepBallisticsBatchGpu"];
		if ( fnStep == nil ) {
			return false;
		}
		NSError* localErr = nil;
		psoStep_ = [device newComputePipelineStateWithFunction:fnStep error:&localErr];
		if ( outError != nullptr ) {
			*outError = localErr;
		}
		if ( psoStep_ == nil ) {
			return false;
		}
		maxProjectiles_ = maxProjectiles;
		maxColliders_ = std::max( 1u, maxColliders );
		projBuf_ = [device
			newBufferWithLength:static_cast<NSUInteger>( maxProjectiles_ ) * sizeof( ProjectileStateGpu )
						options:MTLResourceStorageModeShared];
		colBuf_ = [device
			newBufferWithLength:static_cast<NSUInteger>( maxColliders_ ) * sizeof( BallisticColliderGpu )
						options:MTLResourceStorageModeShared];
		hitBuf_ =
			[device newBufferWithLength:static_cast<NSUInteger>( maxProjectiles_ ) * sizeof( ProjectileHitGpu )
								options:MTLResourceStorageModeShared];
		burnBuf_ = [device
			newBufferWithLength:static_cast<NSUInteger>( maxProjectiles_ ) * sizeof( ProjectileRocketBurnGpu )
						options:MTLResourceStorageModeShared];
		if ( burnBuf_ != nil ) {
			std::memset( [burnBuf_ contents], 0,
						 static_cast<size_t>( maxProjectiles_ ) * sizeof( ProjectileRocketBurnGpu ) );
		}
		return projBuf_ != nil && colBuf_ != nil && hitBuf_ != nil && burnBuf_ != nil;
	}

	bool dispatchStep( std::span<ProjectileStateGpu> projectiles,
					   std::span<const BallisticColliderGpu> colliders, const BallisticStepParamsGpu& params,
					   std::span<ProjectileHitGpu> outHits, double* outGpuMs = nullptr ) {
		return dispatchStep( projectiles, colliders, params, outHits,
							 std::span<const ProjectileRocketBurnGpu>{}, outGpuMs );
	}

	bool dispatchStep( std::span<ProjectileStateGpu> projectiles,
					   std::span<const BallisticColliderGpu> colliders, const BallisticStepParamsGpu& params,
					   std::span<ProjectileHitGpu> outHits,
					   std::span<const ProjectileRocketBurnGpu> rocketBurns, double* outGpuMs = nullptr ) {
		if ( psoStep_ == nil || queue_ == nil || burnBuf_ == nil || projectiles.empty() ||
			 projectiles.size() > maxProjectiles_ || colliders.size() > maxColliders_ ) {
			return false;
		}
		std::memcpy( [projBuf_ contents], projectiles.data(),
					 projectiles.size() * sizeof( ProjectileStateGpu ) );
		if ( !colliders.empty() ) {
			std::memcpy( [colBuf_ contents], colliders.data(),
						 colliders.size() * sizeof( BallisticColliderGpu ) );
		}
		if ( !rocketBurns.empty() ) {
			const size_t copyBurns = std::min( rocketBurns.size(), projectiles.size() );
			std::memcpy( [burnBuf_ contents], rocketBurns.data(),
						 copyBurns * sizeof( ProjectileRocketBurnGpu ) );
			if ( copyBurns < projectiles.size() ) {
				auto* burnDst = static_cast<ProjectileRocketBurnGpu*>( [burnBuf_ contents] );
				std::memset( burnDst + copyBurns, 0,
							 ( projectiles.size() - copyBurns ) * sizeof( ProjectileRocketBurnGpu ) );
			}
		} else if ( ( params.stepFlags & kStepFlagEnableRocketThrust ) != 0u ) {
			std::memset( [burnBuf_ contents], 0, projectiles.size() * sizeof( ProjectileRocketBurnGpu ) );
		}

		BallisticStepParamsGpu p = params;
		p.projectileCount = static_cast<uint32_t>( projectiles.size() );
		p.colliderCount = static_cast<uint32_t>( colliders.size() );

		id<MTLCommandBuffer> cb = [queue_ commandBuffer];
		id<MTLComputeCommandEncoder> enc = [cb computeCommandEncoder];
		[enc setComputePipelineState:psoStep_];
		[enc setBuffer:projBuf_ offset:0 atIndex:0];
		[enc setBuffer:colBuf_ offset:0 atIndex:1];
		[enc setBuffer:hitBuf_ offset:0 atIndex:2];
		[enc setBytes:&p length:sizeof( BallisticStepParamsGpu ) atIndex:3];
		[enc setBuffer:burnBuf_ offset:0 atIndex:4];

		const NSUInteger tg = std::min<NSUInteger>( psoStep_.maxTotalThreadsPerThreadgroup, 256u );
		[enc dispatchThreads:MTLSizeMake( projectiles.size(), 1u, 1u )
			threadsPerThreadgroup:MTLSizeMake( tg, 1u, 1u )];
		[enc endEncoding];
		[cb commit];
		[cb waitUntilCompleted];
		if ( cb.status != MTLCommandBufferStatusCompleted ) {
			return false;
		}
		if ( outGpuMs != nullptr ) {
			const double gpuStart = cb.GPUStartTime;
			const double gpuEnd = cb.GPUEndTime;
			*outGpuMs = ( gpuEnd > gpuStart ) ? ( ( gpuEnd - gpuStart ) * 1000.0 ) : 0.0;
		}

		std::memcpy( projectiles.data(), [projBuf_ contents],
					 projectiles.size() * sizeof( ProjectileStateGpu ) );
		const size_t copyHits = std::min( outHits.size(), projectiles.size() );
		if ( copyHits > 0u ) {
			std::memcpy( outHits.data(), [hitBuf_ contents], copyHits * sizeof( ProjectileHitGpu ) );
		}
		return true;
	}

private:
	id<MTLCommandQueue> queue_ = nil;
	id<MTLComputePipelineState> psoStep_ = nil;
	id<MTLBuffer> projBuf_ = nil;
	id<MTLBuffer> colBuf_ = nil;
	id<MTLBuffer> hitBuf_ = nil;
	id<MTLBuffer> burnBuf_ = nil;
	uint32_t maxProjectiles_{ 0u };
	uint32_t maxColliders_{ 0u };
};

#endif // __OBJC__

} // namespace engine::combat::ballistics
