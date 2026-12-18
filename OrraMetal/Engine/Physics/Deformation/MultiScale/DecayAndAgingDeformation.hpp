#pragma once
// Host C++20 Controller, Strict Mirrored Config Loader, 48-Mechanism Built-In +
// Unbounded Custom Catalog, SurfaceDentGouge Breach Nucleation, Zero-Allocation
// Age Progression, Parallel Evaluator & Metal GPU Bridge.

#include "Engine/Core/Jobs.hpp"
#include "Engine/Core/Config.hpp"
#include "Engine/Physics/Deformation/MultiScale/DecayAndAgingDeformation.h"
#include "Engine/Physics/Deformation/MultiScale/SurfaceDentGouge.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#ifdef __OBJC__
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#endif

namespace engine::physics::deformation::multiscale {

// Strict mirrored configuration matching:
// OrraMetal/Engine/Config/Physics/Deformation/MultiScale/decay_and_aging_deformation_config.json
struct DecayAndAgingDeformationConfig {
	uint32_t maxStampsPerSurface = 256u;   // 0 = unbounded dynamic growth
	uint32_t maxCustomMechanismsHint = 0u; // 0 = unbounded custom registration
	float timeAccelerationScale = 1.0f;	   // Multiplier applied to dtSec during advanceAge
	bool enableCoatingBreachNucleation = true;
	bool enableEmissiveDecayLighting = true;
	bool enablePerforationShadowCutout = true;
	bool enableBiofilmFrictionCoupling = true;
	float maxDisplacementMm = 64.0f;
	float minStructuralKtCap = 16.0f;
	uint32_t defaultGridResolution = 256u;
	bool enableGpuEvaluation = true;
	uint32_t cpuParallelChunk = 64u;
	uint32_t cpuParallelThreshold = 128u;

	[[nodiscard]] bool operator==( const DecayAndAgingDeformationConfig& ) const noexcept = default;

	[[nodiscard]] uint32_t evalFeatureFlags() const noexcept {
		uint32_t bits = DecayEvalFlagNone;
		if ( enableEmissiveDecayLighting ) {
			bits |= DecayEvalFlagEnableEmissive;
		}
		if ( enablePerforationShadowCutout ) {
			bits |= DecayEvalFlagEnablePerforation;
		}
		if ( enableBiofilmFrictionCoupling ) {
			bits |= DecayEvalFlagEnableBiofilmFriction;
		}
		return bits;
	}

	[[nodiscard]] static engine::core::ConfigResult<DecayAndAgingDeformationConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		DecayAndAgingDeformationConfig c{};
		c.maxStampsPerSurface = r.requireUintAtLeast( "max_stamps_per_surface", 0u );
		c.maxCustomMechanismsHint = r.requireUintAtLeast( "max_custom_mechanisms_hint", 0u );
		c.timeAccelerationScale = r.requireFloat( "time_acceleration_scale", 0.0f, 1e9f );
		c.enableCoatingBreachNucleation = r.requireBool( "enable_coating_breach_nucleation" );
		c.enableEmissiveDecayLighting = r.requireBool( "enable_emissive_decay_lighting" );
		c.enablePerforationShadowCutout = r.requireBool( "enable_perforation_shadow_cutout" );
		c.enableBiofilmFrictionCoupling = r.requireBool( "enable_biofilm_friction_coupling" );
		c.maxDisplacementMm = r.requireFloat( "max_displacement_mm", 0.1f, 500.0f );
		c.minStructuralKtCap = r.requireFloat( "min_structural_kt_cap", 1.0f, 100.0f );
		c.defaultGridResolution = r.requirePowerOfTwoUint( "default_grid_resolution", 16u, 4096u );
		c.enableGpuEvaluation = r.requireBool( "enable_gpu_evaluation" );
		if ( obj.contains( "cpu_parallel_chunk" ) )
			c.cpuParallelChunk = r.requireUint( "cpu_parallel_chunk", 1u, 65536u );
		if ( obj.contains( "cpu_parallel_threshold" ) )
			c.cpuParallelThreshold = r.requireUintAtLeast( "cpu_parallel_threshold", 1u );
		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<DecayAndAgingDeformationConfig>( std::move( st ).error() );
		}
		return engine::core::configOk<DecayAndAgingDeformationConfig>( c );
	}

	[[nodiscard]] static engine::core::ConfigResult<const DecayAndAgingDeformationConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<DecayAndAgingDeformationConfig>(
			"Physics/Deformation/MultiScale/DecayAndAgingDeformation" );
	}
};

[[nodiscard]] constexpr std::string_view decayFamilyName( DecayFamilyKind f ) noexcept {
	switch ( f ) {
		case DecayFamilyMetallicCorrosion:
			return "MetallicCorrosion";
		case DecayFamilyStoneMasonry:
			return "StoneMasonry";
		case DecayFamilyWoodTimber:
			return "WoodTimber";
		case DecayFamilyCoatingsPlaster:
			return "CoatingsPlaster";
		case DecayFamilyTextilesLeather:
			return "TextilesLeather";
		case DecayFamilySoilMudGround:
			return "SoilMudGround";
		case DecayFamilyBiologicalOrganic:
			return "BiologicalOrganic";
		case DecayFamilyGlassCeramicStructural:
			return "GlassCeramicStructural";
	}
	return "UnknownFamily";
}

[[nodiscard]] constexpr std::string_view builtInDecayMechanismName( DecayMechanismKind k ) noexcept {
	switch ( k ) {
		case IronRedRustFlaking:
			return "IronRedRustFlaking";
		case BlackMagnetiteScale:
			return "BlackMagnetiteScale";
		case CopperVerdigrisPatina:
			return "CopperVerdigrisPatina";
		case BronzeTarnishCuprite:
			return "BronzeTarnishCuprite";
		case SilverSulfideTarnish:
			return "SilverSulfideTarnish";
		case GalvanicPittingCorrosion:
			return "GalvanicPittingCorrosion";
		case FreezeThawSpalling:
			return "FreezeThawSpalling";
		case SaltSubflorescenceCrumble:
			return "SaltSubflorescenceCrumble";
		case AcidRainKarstDissolution:
			return "AcidRainKarstDissolution";
		case AlveolarHoneycombTafoni:
			return "AlveolarHoneycombTafoni";
		case MortarJointErosion:
			return "MortarJointErosion";
		case ThermalExfoliationBlister:
			return "ThermalExfoliationBlister";
		case BrownCubicalRot:
			return "BrownCubicalRot";
		case WhiteFibrousRot:
			return "WhiteFibrousRot";
		case SunCheckSplitting:
			return "SunCheckSplitting";
		case HygricCuppingAndWarping:
			return "HygricCuppingAndWarping";
		case AlligatorCharThermalDecay:
			return "AlligatorCharThermalDecay";
		case InsectBorerTunneling:
			return "InsectBorerTunneling";
		case PaintAlligatoringCraquelure:
			return "PaintAlligatoringCraquelure";
		case PeelingDelaminationCurl:
			return "PeelingDelaminationCurl";
		case OsmoticBlistering:
			return "OsmoticBlistering";
		case LimePlasterSpallAndLathExpose:
			return "LimePlasterSpallAndLathExpose";
		case ChalkingUvBinderBreakdown:
			return "ChalkingUvBinderBreakdown";
		case VarnishYellowingAndMicroCheck:
			return "VarnishYellowingAndMicroCheck";
		case FabricFrayingAndThreadPull:
			return "FabricFrayingAndThreadPull";
		case MothEatenPerforation:
			return "MothEatenPerforation";
		case WetMildewFoxing:
			return "WetMildewFoxing";
		case LeatherDryRotCracking:
			return "LeatherDryRotCracking";
		case AcidBleachAndSunFade:
			return "AcidBleachAndSunFade";
		case SaltSweatStiffeningRim:
			return "SaltSweatStiffeningRim";
		case DesiccationMudCracking:
			return "DesiccationMudCracking";
		case RillAndGullyWaterErosion:
			return "RillAndGullyWaterErosion";
		case WindAeolianAbrasion:
			return "WindAeolianAbrasion";
		case FrostHeaveBuckling:
			return "FrostHeaveBuckling";
		case PermafrostThawSubsidence:
			return "PermafrostThawSubsidence";
		case AshAndSiltCrustSintering:
			return "AshAndSiltCrustSintering";
		case MossVelvetColonization:
			return "MossVelvetColonization";
		case CrustoseLichenPatchwork:
			return "CrustoseLichenPatchwork";
		case AlgaeSlipperyBiofilm:
			return "AlgaeSlipperyBiofilm";
		case BlackMoldSporeBloom:
			return "BlackMoldSporeBloom";
		case SaprophyticFungalDecay:
			return "SaprophyticFungalDecay";
		case BioluminescentMycelialDecay:
			return "BioluminescentMycelialDecay";
		case GlassIridescentDevitrification:
			return "GlassIridescentDevitrification";
		case GlassStressCrazingAndSpall:
			return "GlassStressCrazingAndSpall";
		case CeramicGlazeCrackleStaining:
			return "CeramicGlazeCrackleStaining";
		case ConcreteCarbonationRebarSpall:
			return "ConcreteCarbonationRebarSpall";
		case CyclicCreepSagAndBuckle:
			return "CyclicCreepSagAndBuckle";
		case ElectricalArcAndAcidVitrification:
			return "ElectricalArcAndAcidVitrification";
	}
	return "CustomMechanism";
}

struct DecayRgb {
	float r = 0.0f;
	float g = 0.0f;
	float b = 0.0f;
};

struct DecayCatalystWeights {
	float wetness = 1.0f;
	float salinity = 0.0f;
	float acidity = 0.0f;
	float thermal = 0.2f;
	float freezeThaw = 0.0f;
	float uv = 0.0f;
	float bioShade = 0.0f;
	float coatingBreach = 1.0f;
};

// Structured authoring spec for building any built-in or custom 128 B DecayMechanismDescGpu.
struct DecayMechanismAuthoringSpec {
	uint32_t mechanismId = 0u;
	DecayFamilyKind family = DecayFamilyMetallicCorrosion;
	DecayGeometryProfile profile = DecayProfileVelvetPlaque;
	DecayEmissiveMode emissiveMode = DecayEmissiveNone;
	uint8_t featureFlags = DecayFeatureNone;

	float baseRatePerDay = 0.10f;
	float avramiExponent = 1.25f;
	float activationTempC = 20.0f;
	float featureSpatialFreq = 24.0f;

	// Catalyst weights [wet, salt, acid, thermal, freezeThaw, uv, bioShade, coatingBreach] in [0..4].
	DecayCatalystWeights catalysts = { 1.0f, 0.0f, 0.0f, 0.2f, 0.0f, 0.0f, 0.0f, 1.0f };

	float signedDispMinMm = 0.0f;
	float signedDispMaxMm = 0.0f;
	float crackOrCurlDepthMm = 0.0f;
	float exposedStratumDepthMm = 0.0f;
	float fractureKtGain = 0.0f;
	float cavityAoStrength = 0.0f;
	float frictionMultiplier = 1.0f;
	float liquidExudateRate = 0.0f;

	DecayRgb albedoTintRgb = { 0.5f, 0.5f, 0.5f };
	float albedoBlendMax = 0.75f;
	float roughnessDelta = 0.0f;
	float metallicDelta = 0.0f;
	float porosityDelta = 0.0f;
	float anisotropyDelta = 0.0f;
	float charlieSheen = 0.0f;
	float clearcoatDelta = 0.0f;
	float thinFilmMinNm = 0.0f;
	float thinFilmMaxNm = 0.0f;
	float thinFilmIor = 1.5f;
	float perforationMax = 0.0f;
	float specularGlintBoost = 0.0f;
	DecayRgb emissiveRadianceRgb = { 0.0f, 0.0f, 0.0f };
	DecayRgb subsurfaceTintRgb = { 0.0f, 0.0f, 0.0f };
	float subsurfaceStrength = 0.0f;
};

[[nodiscard]] inline DecayMechanismDescGpu
packDecayMechanismDesc( const DecayMechanismAuthoringSpec& s ) noexcept {
	DecayMechanismDescGpu d{};
	d.mechanismId = s.mechanismId;
	d.familyProfileFlags = packDecayFamilyProfileFlags( s.family, s.profile, s.emissiveMode, s.featureFlags );
	d.baseRatePerDay = std::max( 1e-6f, s.baseRatePerDay );
	d.avramiExponent = std::clamp( s.avramiExponent, 0.4f, 3.0f );
	d.catalystWeights03Q6 = packDecayCatalystWeights4( s.catalysts.wetness, s.catalysts.salinity,
													   s.catalysts.acidity, s.catalysts.thermal );
	d.catalystWeights47Q6 = packDecayCatalystWeights4( s.catalysts.freezeThaw, s.catalysts.uv,
													   s.catalysts.bioShade, s.catalysts.coatingBreach );
	d.activationTempC = s.activationTempC;
	d.featureSpatialFreq = std::max( 0.25f, s.featureSpatialFreq );

	d.signedDispMinMm = std::min( s.signedDispMinMm, s.signedDispMaxMm );
	d.signedDispMaxMm = std::max( s.signedDispMinMm, s.signedDispMaxMm );
	d.crackOrCurlDepthMm = std::max( 0.0f, s.crackOrCurlDepthMm );
	d.exposedStratumDepthMm = std::max( 0.0f, s.exposedStratumDepthMm );

	d.fractureKtGain = std::max( 0.0f, s.fractureKtGain );
	d.cavityAoStrength = std::clamp( s.cavityAoStrength, 0.0f, 1.0f );
	d.frictionMultiplier = std::clamp( s.frictionMultiplier, 0.05f, 3.0f );
	d.liquidExudateRate = std::max( 0.0f, s.liquidExudateRate );

	d.albedoTintR = std::clamp( s.albedoTintRgb.r, 0.0f, 1.0f );
	d.albedoTintG = std::clamp( s.albedoTintRgb.g, 0.0f, 1.0f );
	d.albedoTintB = std::clamp( s.albedoTintRgb.b, 0.0f, 1.0f );
	d.albedoBlendMax = std::clamp( s.albedoBlendMax, 0.0f, 1.0f );

	d.roughnessDelta = std::clamp( s.roughnessDelta, -1.0f, 1.0f );
	d.metallicDelta = std::clamp( s.metallicDelta, -1.0f, 1.0f );
	d.porosityDelta =
		std::clamp( s.porosityDelta, kDecayPorosityDeltaMin, kDecayPorosityDeltaMin + kDecayPorosityDeltaSpan );
	d.anisotropyDelta = std::clamp( s.anisotropyDelta, -1.0f, 1.0f );

	d.thinFilmMinNm = std::max( 0.0f, std::min( s.thinFilmMinNm, s.thinFilmMaxNm ) );
	d.thinFilmMaxNm = std::max( d.thinFilmMinNm, s.thinFilmMaxNm );
	d.thinFilmIor = std::clamp( s.thinFilmIor, 1.0f, 4.0f );
	d.sheenClearcoatPerfGlintPacked =
		packDecaySheenCoatPerfGlint( s.charlieSheen, s.clearcoatDelta, s.perforationMax, s.specularGlintBoost );

	d.emissiveR = std::max( 0.0f, s.emissiveRadianceRgb.r );
	d.emissiveG = std::max( 0.0f, s.emissiveRadianceRgb.g );
	d.emissiveB = std::max( 0.0f, s.emissiveRadianceRgb.b );
	d.subsurfaceTintRgbAndStrength = packDecaySubsurfaceTint( s.subsurfaceTintRgb.r, s.subsurfaceTintRgb.g,
															  s.subsurfaceTintRgb.b, s.subsurfaceStrength );
	return d;
}

[[nodiscard]] inline std::array<DecayMechanismDescGpu, kDecayBuiltInMechanismCount>
buildDefaultDecayMechanisms() noexcept {
	std::array<DecayMechanismDescGpu, kDecayBuiltInMechanismCount> lut{};
	auto set = [&]( DecayMechanismKind id, DecayMechanismAuthoringSpec spec ) {
		spec.mechanismId = uint32_t( id );
		lut[uint32_t( id )] = packDecayMechanismDesc( spec );
	};

	// =========================================================================
	// Family 0 — Metallic Corrosion (0..5)
	// =========================================================================
	set( IronRedRustFlaking, {
								 .family = DecayFamilyMetallicCorrosion,
								 .profile = DecayProfileFlakeLiftCurl,
								 .baseRatePerDay = 0.18f,
								 .avramiExponent = 1.40f,
								 .activationTempC = 20.0f,
								 .featureSpatialFreq = 32.0f,
								 .catalysts = { 2.0f, 2.2f, 1.0f, 0.25f, 0.10f, 0.0f, 0.20f, 3.5f },
								 .signedDispMinMm = 0.40f,
								 .signedDispMaxMm = 4.20f,
								 .crackOrCurlDepthMm = 2.60f,
								 .exposedStratumDepthMm = 0.45f,
								 .fractureKtGain = 1.80f,
								 .cavityAoStrength = 0.58f,
								 .frictionMultiplier = 1.28f,
								 .albedoTintRgb = { 0.42f, 0.14f, 0.05f },
								 .albedoBlendMax = 0.92f,
								 .roughnessDelta = 0.52f,
								 .metallicDelta = -0.95f,
								 .porosityDelta = 0.38f,
								 .anisotropyDelta = -0.15f,
								 .charlieSheen = 0.08f,
								 .clearcoatDelta = -0.60f,
							 } );

	set( BlackMagnetiteScale, {
								  .family = DecayFamilyMetallicCorrosion,
								  .profile = DecayProfileBlisterDome,
								  .baseRatePerDay = 0.22f,
								  .avramiExponent = 1.30f,
								  .activationTempC = 280.0f,
								  .featureSpatialFreq = 26.0f,
								  .catalysts = { 0.80f, 0.50f, 0.30f, 2.80f, 0.0f, 0.0f, 0.60f, 2.0f },
								  .signedDispMinMm = 0.15f,
								  .signedDispMaxMm = 1.80f,
								  .crackOrCurlDepthMm = 0.90f,
								  .exposedStratumDepthMm = 0.35f,
								  .fractureKtGain = 1.10f,
								  .cavityAoStrength = 0.42f,
								  .frictionMultiplier = 1.08f,
								  .albedoTintRgb = { 0.08f, 0.085f, 0.095f },
								  .albedoBlendMax = 0.88f,
								  .roughnessDelta = 0.18f,
								  .metallicDelta = -0.68f,
								  .porosityDelta = 0.12f,
								  .anisotropyDelta = -0.05f,
								  .charlieSheen = 0.04f,
								  .clearcoatDelta = -0.30f,
							  } );

	set( CopperVerdigrisPatina, {
									.family = DecayFamilyMetallicCorrosion,
									.profile = DecayProfilePitCavity,
									.baseRatePerDay = 0.035f,
									.avramiExponent = 1.10f,
									.activationTempC = 18.0f,
									.featureSpatialFreq = 38.0f,
									.catalysts = { 1.80f, 2.40f, 1.90f, 0.15f, 0.05f, 0.10f, 0.30f, 1.6f },
									.signedDispMinMm = -0.40f,
									.signedDispMaxMm = 0.90f,
									.crackOrCurlDepthMm = 0.50f,
									.exposedStratumDepthMm = 0.25f,
									.fractureKtGain = 0.80f,
									.cavityAoStrength = 0.45f,
									.frictionMultiplier = 1.18f,
									.albedoTintRgb = { 0.24f, 0.56f, 0.48f },
									.albedoBlendMax = 0.86f,
									.roughnessDelta = 0.44f,
									.metallicDelta = -0.78f,
									.porosityDelta = 0.28f,
									.anisotropyDelta = -0.10f,
									.charlieSheen = 0.12f,
									.clearcoatDelta = -0.45f,
								} );

	set( BronzeTarnishCuprite, {
								   .family = DecayFamilyMetallicCorrosion,
								   .profile = DecayProfileVelvetPlaque,
								   .baseRatePerDay = 0.09f,
								   .avramiExponent = 0.95f,
								   .activationTempC = 25.0f,
								   .featureSpatialFreq = 18.0f,
								   .catalysts = { 1.20f, 1.30f, 1.00f, 1.10f, 0.0f, 0.20f, 0.10f, 1.2f },
								   .signedDispMinMm = 0.01f,
								   .signedDispMaxMm = 0.08f,
								   .crackOrCurlDepthMm = 0.02f,
								   .exposedStratumDepthMm = 0.05f,
								   .fractureKtGain = 0.15f,
								   .cavityAoStrength = 0.18f,
								   .frictionMultiplier = 1.02f,
								   .albedoTintRgb = { 0.22f, 0.13f, 0.11f },
								   .albedoBlendMax = 0.55f,
								   .roughnessDelta = 0.12f,
								   .metallicDelta = -0.22f,
								   .porosityDelta = 0.03f,
								   .clearcoatDelta = -0.10f,
								   .thinFilmMinNm = 120.0f,
								   .thinFilmMaxNm = 420.0f,
								   .thinFilmIor = 2.70f,
								   .specularGlintBoost = 0.35f,
							   } );

	set( SilverSulfideTarnish, {
								   .family = DecayFamilyMetallicCorrosion,
								   .profile = DecayProfileVelvetPlaque,
								   .baseRatePerDay = 0.14f,
								   .avramiExponent = 0.90f,
								   .activationTempC = 22.0f,
								   .featureSpatialFreq = 22.0f,
								   .catalysts = { 1.10f, 0.80f, 1.80f, 0.50f, 0.0f, 0.25f, 0.10f, 1.0f },
								   .signedDispMinMm = 0.005f,
								   .signedDispMaxMm = 0.05f,
								   .crackOrCurlDepthMm = 0.01f,
								   .exposedStratumDepthMm = 0.03f,
								   .fractureKtGain = 0.10f,
								   .cavityAoStrength = 0.20f,
								   .frictionMultiplier = 1.04f,
								   .albedoTintRgb = { 0.11f, 0.10f, 0.12f },
								   .albedoBlendMax = 0.72f,
								   .roughnessDelta = 0.20f,
								   .metallicDelta = -0.38f,
								   .porosityDelta = 0.02f,
								   .clearcoatDelta = -0.15f,
								   .thinFilmMinNm = 90.0f,
								   .thinFilmMaxNm = 340.0f,
								   .thinFilmIor = 2.95f,
								   .specularGlintBoost = 0.22f,
							   } );

	set( GalvanicPittingCorrosion, {
									   .family = DecayFamilyMetallicCorrosion,
									   .profile = DecayProfilePitCavity,
									   .baseRatePerDay = 0.20f,
									   .avramiExponent = 1.60f,
									   .activationTempC = 22.0f,
									   .featureSpatialFreq = 52.0f,
									   .catalysts = { 2.40f, 3.20f, 2.80f, 0.30f, 0.05f, 0.0f, 0.10f, 3.8f },
									   .signedDispMinMm = -6.50f,
									   .signedDispMaxMm = -0.40f,
									   .crackOrCurlDepthMm = 4.50f,
									   .exposedStratumDepthMm = 5.20f,
									   .fractureKtGain = 4.80f,
									   .cavityAoStrength = 0.88f,
									   .frictionMultiplier = 1.22f,
									   .albedoTintRgb = { 0.18f, 0.11f, 0.08f },
									   .albedoBlendMax = 0.80f,
									   .roughnessDelta = 0.48f,
									   .metallicDelta = -0.65f,
									   .porosityDelta = 0.30f,
									   .clearcoatDelta = -0.85f,
								   } );

	// =========================================================================
	// Family 1 — Stone & Masonry (6..11)
	// =========================================================================
	set( FreezeThawSpalling, {
								 .family = DecayFamilyStoneMasonry,
								 .profile = DecayProfileSpallCrater,
								 .featureFlags = DecayFeatureRequiresWetFreeze,
								 .baseRatePerDay = 0.16f,
								 .avramiExponent = 1.50f,
								 .activationTempC = -2.0f,
								 .featureSpatialFreq = 12.0f,
								 .catalysts = { 2.50f, 0.80f, 0.20f, 1.20f, 3.20f, 0.0f, 0.30f, 2.2f },
								 .signedDispMinMm = -14.0f,
								 .signedDispMaxMm = -1.20f,
								 .crackOrCurlDepthMm = 6.50f,
								 .exposedStratumDepthMm = 11.50f,
								 .fractureKtGain = 3.60f,
								 .cavityAoStrength = 0.72f,
								 .frictionMultiplier = 1.30f,
								 .albedoTintRgb = { 0.74f, 0.71f, 0.65f },
								 .albedoBlendMax = 0.78f,
								 .roughnessDelta = 0.34f,
								 .porosityDelta = 0.36f,
								 .clearcoatDelta = -0.50f,
							 } );

	set( SaltSubflorescenceCrumble, {
										.family = DecayFamilyStoneMasonry,
										.profile = DecayProfileErosionChannel,
										.featureFlags = DecayFeatureGlintCrystals,
										.baseRatePerDay = 0.12f,
										.avramiExponent = 1.30f,
										.activationTempC = 25.0f,
										.featureSpatialFreq = 48.0f,
										.catalysts = { 1.90f, 3.50f, 0.30f, 0.80f, 0.40f, 0.30f, 0.10f, 1.5f },
										.signedDispMinMm = -5.00f,
										.signedDispMaxMm = 0.60f,
										.crackOrCurlDepthMm = 2.20f,
										.exposedStratumDepthMm = 4.00f,
										.fractureKtGain = 1.70f,
										.cavityAoStrength = 0.35f,
										.frictionMultiplier = 1.35f,
										.albedoTintRgb = { 0.92f, 0.90f, 0.87f },
										.albedoBlendMax = 0.85f,
										.roughnessDelta = 0.55f,
										.porosityDelta = 0.48f,
										.charlieSheen = 0.18f,
										.clearcoatDelta = -0.60f,
										.specularGlintBoost = 1.45f,
									} );

	set( AcidRainKarstDissolution, {
									   .family = DecayFamilyStoneMasonry,
									   .profile = DecayProfileErosionChannel,
									   .baseRatePerDay = 0.04f,
									   .avramiExponent = 1.05f,
									   .activationTempC = 18.0f,
									   .featureSpatialFreq = 16.0f,
									   .catalysts = { 2.20f, 0.30f, 3.40f, 0.20f, 0.10f, 0.0f, 0.10f, 1.2f },
									   .signedDispMinMm = -8.50f,
									   .signedDispMaxMm = -0.50f,
									   .crackOrCurlDepthMm = 1.80f,
									   .exposedStratumDepthMm = 6.00f,
									   .fractureKtGain = 1.30f,
									   .cavityAoStrength = 0.48f,
									   .frictionMultiplier = 0.92f,
									   .albedoTintRgb = { 0.64f, 0.63f, 0.60f },
									   .albedoBlendMax = 0.68f,
									   .roughnessDelta = 0.26f,
									   .porosityDelta = 0.24f,
									   .anisotropyDelta = -0.28f,
									   .clearcoatDelta = -0.70f,
								   } );

	set( AlveolarHoneycombTafoni, {
									  .family = DecayFamilyStoneMasonry,
									  .profile = DecayProfilePitCavity,
									  .baseRatePerDay = 0.03f,
									  .avramiExponent = 1.25f,
									  .activationTempC = 22.0f,
									  .featureSpatialFreq = 28.0f,
									  .catalysts = { 1.20f, 3.00f, 0.50f, 0.60f, 0.20f, 0.50f, 0.20f, 1.0f },
									  .signedDispMinMm = -16.0f,
									  .signedDispMaxMm = -1.50f,
									  .crackOrCurlDepthMm = 9.00f,
									  .exposedStratumDepthMm = 12.0f,
									  .fractureKtGain = 2.40f,
									  .cavityAoStrength = 0.92f,
									  .frictionMultiplier = 1.32f,
									  .albedoTintRgb = { 0.48f, 0.43f, 0.36f },
									  .albedoBlendMax = 0.72f,
									  .roughnessDelta = 0.42f,
									  .porosityDelta = 0.50f,
									  .clearcoatDelta = -0.60f,
								  } );

	set( MortarJointErosion, {
								 .family = DecayFamilyStoneMasonry,
								 .profile = DecayProfileErosionChannel,
								 .baseRatePerDay = 0.06f,
								 .avramiExponent = 1.15f,
								 .activationTempC = 15.0f,
								 .featureSpatialFreq = 10.0f,
								 .catalysts = { 2.40f, 1.10f, 1.40f, 0.10f, 1.80f, 0.10f, 0.40f, 1.4f },
								 .signedDispMinMm = -11.0f,
								 .signedDispMaxMm = -0.80f,
								 .crackOrCurlDepthMm = 8.00f,
								 .exposedStratumDepthMm = 9.50f,
								 .fractureKtGain = 2.60f,
								 .cavityAoStrength = 0.82f,
								 .frictionMultiplier = 1.26f,
								 .albedoTintRgb = { 0.34f, 0.32f, 0.29f },
								 .albedoBlendMax = 0.80f,
								 .roughnessDelta = 0.45f,
								 .porosityDelta = 0.44f,
								 .clearcoatDelta = -0.50f,
							 } );

	set( ThermalExfoliationBlister, {
										.family = DecayFamilyStoneMasonry,
										.profile = DecayProfileBlisterDome,
										.featureFlags = DecayFeatureBlisterPop,
										.baseRatePerDay = 0.45f,
										.avramiExponent = 1.80f,
										.activationTempC = 350.0f,
										.featureSpatialFreq = 14.0f,
										.catalysts = { 0.50f, 0.10f, 0.10f, 3.60f, 0.80f, 0.90f, 0.0f, 1.6f },
										.signedDispMinMm = -6.50f,
										.signedDispMaxMm = 4.00f,
										.crackOrCurlDepthMm = 4.20f,
										.exposedStratumDepthMm = 6.00f,
										.fractureKtGain = 2.80f,
										.cavityAoStrength = 0.68f,
										.frictionMultiplier = 1.20f,
										.albedoTintRgb = { 0.14f, 0.13f, 0.12f },
										.albedoBlendMax = 0.84f,
										.roughnessDelta = 0.40f,
										.porosityDelta = 0.30f,
										.clearcoatDelta = -0.60f,
									} );

	// =========================================================================
	// Family 2 — Wood & Timber (12..17)
	// =========================================================================
	set( BrownCubicalRot, {
							  .family = DecayFamilyWoodTimber,
							  .profile = DecayProfilePolygonalCrack,
							  .featureFlags = DecayFeatureBiologicalSuppress,
							  .baseRatePerDay = 0.08f,
							  .avramiExponent = 1.55f,
							  .activationTempC = 22.0f,
							  .featureSpatialFreq = 22.0f,
							  .catalysts = { 2.80f, 0.05f, 0.40f, 0.40f, 0.20f, 0.0f, 2.40f, 2.5f },
							  .signedDispMinMm = -10.5f,
							  .signedDispMaxMm = -1.00f,
							  .crackOrCurlDepthMm = 9.50f,
							  .exposedStratumDepthMm = 9.00f,
							  .fractureKtGain = 4.50f,
							  .cavityAoStrength = 0.84f,
							  .frictionMultiplier = 1.18f,
							  .albedoTintRgb = { 0.24f, 0.12f, 0.06f },
							  .albedoBlendMax = 0.90f,
							  .roughnessDelta = 0.58f,
							  .porosityDelta = 0.58f,
							  .anisotropyDelta = -0.35f,
							  .charlieSheen = 0.12f,
							  .clearcoatDelta = -0.90f,
						  } );

	set( WhiteFibrousRot, {
							  .family = DecayFamilyWoodTimber,
							  .profile = DecayProfileGrainFissure,
							  .featureFlags = DecayFeatureBiologicalSuppress,
							  .baseRatePerDay = 0.07f,
							  .avramiExponent = 1.35f,
							  .activationTempC = 22.0f,
							  .featureSpatialFreq = 34.0f,
							  .catalysts = { 2.60f, 0.05f, 0.30f, 0.35f, 0.10f, 0.10f, 2.20f, 2.0f },
							  .signedDispMinMm = -3.50f,
							  .signedDispMaxMm = 2.80f,
							  .crackOrCurlDepthMm = 3.50f,
							  .exposedStratumDepthMm = 5.00f,
							  .fractureKtGain = 2.90f,
							  .cavityAoStrength = 0.48f,
							  .frictionMultiplier = 1.24f,
							  .albedoTintRgb = { 0.78f, 0.75f, 0.67f },
							  .albedoBlendMax = 0.84f,
							  .roughnessDelta = 0.50f,
							  .porosityDelta = 0.54f,
							  .anisotropyDelta = 0.62f,
							  .charlieSheen = 0.38f,
							  .clearcoatDelta = -0.85f,
						  } );

	set( SunCheckSplitting, {
								.family = DecayFamilyWoodTimber,
								.profile = DecayProfileGrainFissure,
								.baseRatePerDay = 0.09f,
								.avramiExponent = 1.20f,
								.activationTempC = 32.0f,
								.featureSpatialFreq = 18.0f,
								.catalysts = { 0.70f, 0.20f, 0.10f, 1.80f, 0.60f, 3.00f, 0.0f, 1.8f },
								.signedDispMinMm = -7.50f,
								.signedDispMaxMm = 0.30f,
								.crackOrCurlDepthMm = 8.20f,
								.exposedStratumDepthMm = 7.00f,
								.fractureKtGain = 2.70f,
								.cavityAoStrength = 0.78f,
								.frictionMultiplier = 1.16f,
								.albedoTintRgb = { 0.46f, 0.43f, 0.39f },
								.albedoBlendMax = 0.74f,
								.roughnessDelta = 0.36f,
								.porosityDelta = 0.26f,
								.anisotropyDelta = 0.45f,
								.charlieSheen = 0.10f,
								.clearcoatDelta = -0.75f,
							} );

	set( HygricCuppingAndWarping, {
									  .family = DecayFamilyWoodTimber,
									  .profile = DecayProfileMacroWarpSag,
									  .baseRatePerDay = 0.15f,
									  .avramiExponent = 1.10f,
									  .activationTempC = 24.0f,
									  .featureSpatialFreq = 2.4f,
									  .catalysts = { 3.00f, 0.10f, 0.05f, 1.50f, 0.40f, 1.10f, 0.60f, 1.2f },
									  .signedDispMinMm = -8.00f,
									  .signedDispMaxMm = 11.0f,
									  .crackOrCurlDepthMm = 1.50f,
									  .exposedStratumDepthMm = 1.00f,
									  .fractureKtGain = 1.40f,
									  .cavityAoStrength = 0.26f,
									  .frictionMultiplier = 1.05f,
									  .albedoTintRgb = { 0.40f, 0.31f, 0.22f },
									  .albedoBlendMax = 0.35f,
									  .roughnessDelta = 0.15f,
									  .porosityDelta = 0.14f,
									  .anisotropyDelta = 0.15f,
									  .clearcoatDelta = -0.35f,
								  } );

	set( AlligatorCharThermalDecay, {
										.family = DecayFamilyWoodTimber,
										.profile = DecayProfilePolygonalCrack,
										.emissiveMode = DecayEmissiveThermalEmber,
										.baseRatePerDay = 2.50f,
										.avramiExponent = 2.00f,
										.activationTempC = 290.0f,
										.featureSpatialFreq = 28.0f,
										.catalysts = { 0.0f, 0.0f, 0.10f, 3.90f, 0.0f, 0.20f, 0.0f, 1.4f },
										.signedDispMinMm = -9.00f,
										.signedDispMaxMm = 1.50f,
										.crackOrCurlDepthMm = 7.50f,
										.exposedStratumDepthMm = 8.50f,
										.fractureKtGain = 3.40f,
										.cavityAoStrength = 0.86f,
										.frictionMultiplier = 1.14f,
										.albedoTintRgb = { 0.035f, 0.032f, 0.030f },
										.albedoBlendMax = 0.96f,
										.roughnessDelta = 0.22f,
										.porosityDelta = 0.52f,
										.anisotropyDelta = -0.10f,
										.clearcoatDelta = -0.80f,
										.emissiveRadianceRgb = { 4.80f, 1.15f, 0.14f },
									} );

	set( InsectBorerTunneling, {
								   .family = DecayFamilyWoodTimber,
								   .profile = DecayProfilePitCavity,
								   .featureFlags = DecayFeatureBiologicalSuppress,
								   .baseRatePerDay = 0.05f,
								   .avramiExponent = 1.40f,
								   .activationTempC = 24.0f,
								   .featureSpatialFreq = 75.0f,
								   .catalysts = { 1.40f, 0.0f, 0.05f, 0.70f, 0.0f, 0.0f, 2.00f, 1.9f },
								   .signedDispMinMm = -5.50f,
								   .signedDispMaxMm = 0.40f,
								   .crackOrCurlDepthMm = 5.00f,
								   .exposedStratumDepthMm = 6.50f,
								   .fractureKtGain = 3.90f,
								   .cavityAoStrength = 0.80f,
								   .frictionMultiplier = 1.12f,
								   .albedoTintRgb = { 0.56f, 0.45f, 0.30f },
								   .albedoBlendMax = 0.62f,
								   .roughnessDelta = 0.38f,
								   .porosityDelta = 0.46f,
								   .charlieSheen = 0.08f,
								   .clearcoatDelta = -0.65f,
							   } );

	// =========================================================================
	// Family 3 — Coatings & Plaster (18..23)
	// =========================================================================
	set( PaintAlligatoringCraquelure,
		 {
			 .family = DecayFamilyCoatingsPlaster,
			 .profile = DecayProfileFlakeLiftCurl,
			 .baseRatePerDay = 0.08f,
			 .avramiExponent = 1.35f,
			 .activationTempC = 28.0f,
			 .featureSpatialFreq = 42.0f,
			 .catalysts = { 1.00f, 0.50f, 0.40f, 1.60f, 1.10f, 2.80f, 0.10f, 2.4f },
			 .signedDispMinMm = -0.80f,
			 .signedDispMaxMm = 1.20f,
			 .crackOrCurlDepthMm = 1.10f,
			 .exposedStratumDepthMm = 1.20f,
			 .fractureKtGain = 0.55f,
			 .cavityAoStrength = 0.56f,
			 .frictionMultiplier = 1.14f,
			 .albedoTintRgb = { 0.54f, 0.48f, 0.40f },
			 .albedoBlendMax = 0.65f,
			 .roughnessDelta = 0.32f,
			 .porosityDelta = 0.20f,
			 .charlieSheen = 0.05f,
			 .clearcoatDelta = -0.75f,
		 } );

	set( PeelingDelaminationCurl, {
									  .family = DecayFamilyCoatingsPlaster,
									  .profile = DecayProfileFlakeLiftCurl,
									  .featureFlags = DecayFeatureBacklitCurl,
									  .baseRatePerDay = 0.14f,
									  .avramiExponent = 1.50f,
									  .activationTempC = 22.0f,
									  .featureSpatialFreq = 18.0f,
									  .catalysts = { 2.60f, 1.00f, 0.50f, 1.20f, 1.30f, 1.80f, 0.40f, 3.2f },
									  .signedDispMinMm = -0.60f,
									  .signedDispMaxMm = 6.20f,
									  .crackOrCurlDepthMm = 5.80f,
									  .exposedStratumDepthMm = 1.80f,
									  .fractureKtGain = 0.65f,
									  .cavityAoStrength = 0.74f,
									  .frictionMultiplier = 1.22f,
									  .albedoTintRgb = { 0.68f, 0.62f, 0.52f },
									  .albedoBlendMax = 0.70f,
									  .roughnessDelta = 0.28f,
									  .porosityDelta = 0.18f,
									  .charlieSheen = 0.12f,
									  .clearcoatDelta = -0.65f,
									  .subsurfaceTintRgb = { 0.88f, 0.72f, 0.54f },
									  .subsurfaceStrength = 0.72f,
								  } );

	set( OsmoticBlistering, {
								.family = DecayFamilyCoatingsPlaster,
								.profile = DecayProfileBlisterDome,
								.featureFlags = DecayFeatureBlisterPop,
								.baseRatePerDay = 0.19f,
								.avramiExponent = 1.65f,
								.activationTempC = 35.0f,
								.featureSpatialFreq = 24.0f,
								.catalysts = { 2.90f, 1.60f, 0.60f, 2.20f, 0.30f, 1.20f, 0.20f, 1.8f },
								.signedDispMinMm = -2.20f,
								.signedDispMaxMm = 5.40f,
								.crackOrCurlDepthMm = 2.40f,
								.exposedStratumDepthMm = 2.00f,
								.fractureKtGain = 0.75f,
								.cavityAoStrength = 0.52f,
								.frictionMultiplier = 1.06f,
								.albedoTintRgb = { 0.58f, 0.54f, 0.48f },
								.albedoBlendMax = 0.55f,
								.roughnessDelta = 0.18f,
								.porosityDelta = 0.16f,
								.charlieSheen = 0.04f,
								.clearcoatDelta = -0.40f,
								.subsurfaceTintRgb = { 0.65f, 0.55f, 0.45f },
								.subsurfaceStrength = 0.30f,
							} );

	set( LimePlasterSpallAndLathExpose,
		 {
			 .family = DecayFamilyCoatingsPlaster,
			 .profile = DecayProfileSpallCrater,
			 .baseRatePerDay = 0.07f,
			 .avramiExponent = 1.45f,
			 .activationTempC = 18.0f,
			 .featureSpatialFreq = 9.0f,
			 .catalysts = { 2.50f, 1.80f, 0.80f, 0.40f, 2.20f, 0.20f, 0.60f, 2.8f },
			 .signedDispMinMm = -18.0f,
			 .signedDispMaxMm = -1.50f,
			 .crackOrCurlDepthMm = 8.00f,
			 .exposedStratumDepthMm = 16.0f,
			 .fractureKtGain = 2.10f,
			 .cavityAoStrength = 0.78f,
			 .frictionMultiplier = 1.30f,
			 .albedoTintRgb = { 0.55f, 0.34f, 0.24f },
			 .albedoBlendMax = 0.88f,
			 .roughnessDelta = 0.46f,
			 .porosityDelta = 0.50f,
			 .anisotropyDelta = 0.12f,
			 .clearcoatDelta = -0.70f,
		 } );

	set( ChalkingUvBinderBreakdown, {
										.family = DecayFamilyCoatingsPlaster,
										.profile = DecayProfileVelvetPlaque,
										.baseRatePerDay = 0.10f,
										.avramiExponent = 1.00f,
										.activationTempC = 30.0f,
										.featureSpatialFreq = 30.0f,
										.catalysts = { 0.50f, 0.30f, 0.60f, 1.20f, 0.10f, 3.60f, 0.0f, 0.8f },
										.signedDispMinMm = -0.40f,
										.signedDispMaxMm = 0.15f,
										.crackOrCurlDepthMm = 0.15f,
										.exposedStratumDepthMm = 0.25f,
										.fractureKtGain = 0.20f,
										.cavityAoStrength = 0.22f,
										.frictionMultiplier = 1.18f,
										.albedoTintRgb = { 0.86f, 0.85f, 0.82f },
										.albedoBlendMax = 0.76f,
										.roughnessDelta = 0.60f,
										.metallicDelta = -0.15f,
										.porosityDelta = 0.34f,
										.charlieSheen = 0.28f,
										.clearcoatDelta = -0.95f,
									} );

	set( VarnishYellowingAndMicroCheck,
		 {
			 .family = DecayFamilyCoatingsPlaster,
			 .profile = DecayProfileFlakeLiftCurl,
			 .baseRatePerDay = 0.06f,
			 .avramiExponent = 1.10f,
			 .activationTempC = 28.0f,
			 .featureSpatialFreq = 65.0f,
			 .catalysts = { 0.40f, 0.10f, 0.30f, 1.50f, 0.50f, 3.20f, 0.0f, 0.6f },
			 .signedDispMinMm = -0.15f,
			 .signedDispMaxMm = 0.12f,
			 .crackOrCurlDepthMm = 0.25f,
			 .exposedStratumDepthMm = 0.15f,
			 .fractureKtGain = 0.18f,
			 .cavityAoStrength = 0.34f,
			 .frictionMultiplier = 1.06f,
			 .albedoTintRgb = { 0.72f, 0.48f, 0.14f },
			 .albedoBlendMax = 0.62f,
			 .roughnessDelta = 0.24f,
			 .porosityDelta = 0.08f,
			 .clearcoatDelta = -0.82f,
			 .specularGlintBoost = 0.30f,
		 } );

	// =========================================================================
	// Family 4 — Textiles & Leather (24..29)
	// =========================================================================
	set( FabricFrayingAndThreadPull, {
										 .family = DecayFamilyTextilesLeather,
										 .profile = DecayProfileGrainFissure,
										 .baseRatePerDay = 0.13f,
										 .avramiExponent = 1.25f,
										 .activationTempC = 20.0f,
										 .featureSpatialFreq = 58.0f,
										 .catalysts = { 0.90f, 0.40f, 0.60f, 0.40f, 0.20f, 1.50f, 0.20f, 3.0f },
										 .signedDispMinMm = -0.60f,
										 .signedDispMaxMm = 2.40f,
										 .crackOrCurlDepthMm = 2.20f,
										 .exposedStratumDepthMm = 0.60f,
										 .fractureKtGain = 1.60f,
										 .cavityAoStrength = 0.40f,
										 .frictionMultiplier = 1.25f,
										 .albedoTintRgb = { 0.66f, 0.62f, 0.56f },
										 .albedoBlendMax = 0.52f,
										 .roughnessDelta = 0.34f,
										 .porosityDelta = 0.35f,
										 .anisotropyDelta = 0.72f,
										 .charlieSheen = 0.88f,
										 .clearcoatDelta = -0.50f,
										 .subsurfaceTintRgb = { 0.72f, 0.66f, 0.58f },
										 .subsurfaceStrength = 0.45f,
									 } );

	set( MothEatenPerforation, {
								   .family = DecayFamilyTextilesLeather,
								   .profile = DecayProfilePerforationWeb,
								   .featureFlags = DecayFeaturePerforation | DecayFeatureBiologicalSuppress,
								   .baseRatePerDay = 0.11f,
								   .avramiExponent = 1.45f,
								   .activationTempC = 22.0f,
								   .featureSpatialFreq = 36.0f,
								   .catalysts = { 0.80f, 0.0f, 0.20f, 0.50f, 0.0f, 0.10f, 2.60f, 1.8f },
								   .signedDispMinMm = -1.40f,
								   .signedDispMaxMm = 0.60f,
								   .crackOrCurlDepthMm = 0.80f,
								   .exposedStratumDepthMm = 1.50f,
								   .fractureKtGain = 2.40f,
								   .cavityAoStrength = 0.62f,
								   .frictionMultiplier = 1.10f,
								   .albedoTintRgb = { 0.45f, 0.41f, 0.35f },
								   .albedoBlendMax = 0.48f,
								   .roughnessDelta = 0.30f,
								   .porosityDelta = 0.40f,
								   .anisotropyDelta = 0.25f,
								   .charlieSheen = 0.45f,
								   .clearcoatDelta = -0.40f,
								   .perforationMax = 0.95f,
								   .subsurfaceTintRgb = { 0.78f, 0.72f, 0.60f },
								   .subsurfaceStrength = 0.55f,
							   } );

	set( WetMildewFoxing, {
							  .family = DecayFamilyTextilesLeather,
							  .profile = DecayProfileVelvetPlaque,
							  .featureFlags = DecayFeatureBiologicalSuppress,
							  .baseRatePerDay = 0.17f,
							  .avramiExponent = 1.30f,
							  .activationTempC = 22.0f,
							  .featureSpatialFreq = 34.0f,
							  .catalysts = { 2.80f, 0.10f, 0.50f, 0.50f, 0.0f, 0.0f, 2.80f, 0.9f },
							  .signedDispMinMm = 0.02f,
							  .signedDispMaxMm = 0.35f,
							  .crackOrCurlDepthMm = 0.05f,
							  .exposedStratumDepthMm = 0.15f,
							  .fractureKtGain = 0.50f,
							  .cavityAoStrength = 0.38f,
							  .frictionMultiplier = 1.12f,
							  .albedoTintRgb = { 0.28f, 0.17f, 0.11f },
							  .albedoBlendMax = 0.82f,
							  .roughnessDelta = 0.48f,
							  .porosityDelta = 0.26f,
							  .anisotropyDelta = -0.10f,
							  .charlieSheen = 0.22f,
							  .clearcoatDelta = -0.65f,
						  } );

	set( LeatherDryRotCracking, {
									.family = DecayFamilyTextilesLeather,
									.profile = DecayProfileGrainFissure,
									.baseRatePerDay = 0.09f,
									.avramiExponent = 1.40f,
									.activationTempC = 26.0f,
									.featureSpatialFreq = 40.0f,
									.catalysts = { 0.40f, 0.80f, 1.40f, 1.80f, 0.40f, 2.40f, 0.0f, 2.2f },
									.signedDispMinMm = -2.60f,
									.signedDispMaxMm = 1.40f,
									.crackOrCurlDepthMm = 2.80f,
									.exposedStratumDepthMm = 2.20f,
									.fractureKtGain = 2.80f,
									.cavityAoStrength = 0.74f,
									.frictionMultiplier = 1.22f,
									.albedoTintRgb = { 0.68f, 0.56f, 0.42f },
									.albedoBlendMax = 0.76f,
									.roughnessDelta = 0.48f,
									.porosityDelta = 0.42f,
									.anisotropyDelta = 0.22f,
									.charlieSheen = 0.35f,
									.clearcoatDelta = -0.85f,
								} );

	set( AcidBleachAndSunFade, {
								   .family = DecayFamilyTextilesLeather,
								   .profile = DecayProfileVelvetPlaque,
								   .baseRatePerDay = 0.15f,
								   .avramiExponent = 0.95f,
								   .activationTempC = 28.0f,
								   .featureSpatialFreq = 12.0f,
								   .catalysts = { 0.60f, 0.50f, 2.80f, 1.00f, 0.0f, 3.50f, 0.0f, 1.0f },
								   .signedDispMinMm = -0.25f,
								   .signedDispMaxMm = 0.0f,
								   .crackOrCurlDepthMm = 0.10f,
								   .exposedStratumDepthMm = 0.30f,
								   .fractureKtGain = 1.90f,
								   .cavityAoStrength = 0.12f,
								   .frictionMultiplier = 1.05f,
								   .albedoTintRgb = { 0.88f, 0.85f, 0.79f },
								   .albedoBlendMax = 0.80f,
								   .roughnessDelta = 0.22f,
								   .porosityDelta = 0.20f,
								   .charlieSheen = 0.26f,
								   .clearcoatDelta = -0.45f,
							   } );

	set( SaltSweatStiffeningRim, {
									 .family = DecayFamilyTextilesLeather,
									 .profile = DecayProfileVelvetPlaque,
									 .featureFlags = DecayFeatureGlintCrystals,
									 .baseRatePerDay = 0.20f,
									 .avramiExponent = 1.20f,
									 .activationTempC = 26.0f,
									 .featureSpatialFreq = 20.0f,
									 .catalysts = { 1.80f, 3.40f, 0.60f, 1.20f, 0.0f, 0.40f, 0.10f, 0.8f },
									 .signedDispMinMm = 0.15f,
									 .signedDispMaxMm = 1.60f,
									 .crackOrCurlDepthMm = 0.80f,
									 .exposedStratumDepthMm = 0.20f,
									 .fractureKtGain = 0.90f,
									 .cavityAoStrength = 0.28f,
									 .frictionMultiplier = 1.24f,
									 .albedoTintRgb = { 0.84f, 0.82f, 0.78f },
									 .albedoBlendMax = 0.74f,
									 .roughnessDelta = 0.38f,
									 .porosityDelta = 0.15f,
									 .anisotropyDelta = -0.20f,
									 .charlieSheen = 0.14f,
									 .clearcoatDelta = -0.30f,
									 .specularGlintBoost = 0.75f,
								 } );

	// =========================================================================
	// Family 5 — Soil, Mud & Ground (30..35)
	// =========================================================================
	set( DesiccationMudCracking, {
									 .family = DecayFamilySoilMudGround,
									 .profile = DecayProfilePolygonalCrack,
									 .baseRatePerDay = 0.65f,
									 .avramiExponent = 1.60f,
									 .activationTempC = 32.0f,
									 .featureSpatialFreq = 8.0f,
									 .catalysts = { 0.30f, 0.40f, 0.10f, 2.80f, 0.20f, 2.60f, 0.0f, 0.8f },
									 .signedDispMinMm = -14.0f,
									 .signedDispMaxMm = 4.20f,
									 .crackOrCurlDepthMm = 14.0f,
									 .exposedStratumDepthMm = 10.0f,
									 .fractureKtGain = 2.20f,
									 .cavityAoStrength = 0.86f,
									 .frictionMultiplier = 1.18f,
									 .albedoTintRgb = { 0.38f, 0.30f, 0.22f },
									 .albedoBlendMax = 0.82f,
									 .roughnessDelta = 0.42f,
									 .porosityDelta = 0.35f,
									 .charlieSheen = 0.06f,
									 .clearcoatDelta = -0.65f,
									 .specularGlintBoost = 0.18f,
								 } );

	set( RillAndGullyWaterErosion, {
									   .family = DecayFamilySoilMudGround,
									   .profile = DecayProfileErosionChannel,
									   .baseRatePerDay = 0.45f,
									   .avramiExponent = 1.25f,
									   .activationTempC = 16.0f,
									   .featureSpatialFreq = 5.0f,
									   .catalysts = { 3.60f, 0.20f, 0.40f, 0.10f, 0.40f, 0.0f, 0.20f, 1.5f },
									   .signedDispMinMm = -24.0f,
									   .signedDispMaxMm = -1.50f,
									   .crackOrCurlDepthMm = 12.0f,
									   .exposedStratumDepthMm = 20.0f,
									   .fractureKtGain = 1.60f,
									   .cavityAoStrength = 0.72f,
									   .frictionMultiplier = 0.78f,
									   .liquidExudateRate = 0.35f,
									   .albedoTintRgb = { 0.24f, 0.21f, 0.18f },
									   .albedoBlendMax = 0.80f,
									   .roughnessDelta = -0.22f,
									   .porosityDelta = 0.28f,
									   .anisotropyDelta = 0.32f,
									   .clearcoatDelta = 0.35f,
								   } );

	set( WindAeolianAbrasion, {
								  .family = DecayFamilySoilMudGround,
								  .profile = DecayProfileErosionChannel,
								  .baseRatePerDay = 0.05f,
								  .avramiExponent = 1.00f,
								  .activationTempC = 28.0f,
								  .featureSpatialFreq = 22.0f,
								  .catalysts = { 0.05f, 0.60f, 0.10f, 1.10f, 0.20f, 1.80f, 0.0f, 1.2f },
								  .signedDispMinMm = -6.50f,
								  .signedDispMaxMm = -0.40f,
								  .crackOrCurlDepthMm = 1.40f,
								  .exposedStratumDepthMm = 5.00f,
								  .fractureKtGain = 0.90f,
								  .cavityAoStrength = 0.36f,
								  .frictionMultiplier = 0.96f,
								  .albedoTintRgb = { 0.66f, 0.58f, 0.46f },
								  .albedoBlendMax = 0.70f,
								  .roughnessDelta = 0.20f,
								  .porosityDelta = 0.12f,
								  .anisotropyDelta = 0.48f,
								  .charlieSheen = 0.05f,
								  .clearcoatDelta = -0.40f,
								  .specularGlintBoost = 0.32f,
							  } );

	set( FrostHeaveBuckling, {
								 .family = DecayFamilySoilMudGround,
								 .profile = DecayProfileMacroWarpSag,
								 .featureFlags = DecayFeatureRequiresWetFreeze,
								 .baseRatePerDay = 0.25f,
								 .avramiExponent = 1.50f,
								 .activationTempC = -3.0f,
								 .featureSpatialFreq = 3.2f,
								 .catalysts = { 2.80f, 0.30f, 0.0f, 1.40f, 3.60f, 0.0f, 0.40f, 1.4f },
								 .signedDispMinMm = 2.00f,
								 .signedDispMaxMm = 26.0f,
								 .crackOrCurlDepthMm = 8.50f,
								 .exposedStratumDepthMm = 6.00f,
								 .fractureKtGain = 2.90f,
								 .cavityAoStrength = 0.58f,
								 .frictionMultiplier = 1.15f,
								 .albedoTintRgb = { 0.58f, 0.60f, 0.62f },
								 .albedoBlendMax = 0.48f,
								 .roughnessDelta = 0.25f,
								 .porosityDelta = 0.22f,
								 .charlieSheen = 0.08f,
								 .clearcoatDelta = -0.20f,
							 } );

	set( PermafrostThawSubsidence, {
									   .family = DecayFamilySoilMudGround,
									   .profile = DecayProfileMacroWarpSag,
									   .baseRatePerDay = 0.30f,
									   .avramiExponent = 1.35f,
									   .activationTempC = 12.0f,
									   .featureSpatialFreq = 2.8f,
									   .catalysts = { 1.80f, 0.20f, 0.10f, 3.40f, 0.60f, 1.00f, 0.10f, 1.0f },
									   .signedDispMinMm = -28.0f,
									   .signedDispMaxMm = -2.00f,
									   .crackOrCurlDepthMm = 9.00f,
									   .exposedStratumDepthMm = 15.0f,
									   .fractureKtGain = 2.10f,
									   .cavityAoStrength = 0.66f,
									   .frictionMultiplier = 0.55f,
									   .liquidExudateRate = 0.85f,
									   .albedoTintRgb = { 0.20f, 0.17f, 0.14f },
									   .albedoBlendMax = 0.84f,
									   .roughnessDelta = -0.30f,
									   .porosityDelta = 0.40f,
									   .clearcoatDelta = 0.48f,
								   } );

	set( AshAndSiltCrustSintering, {
									   .family = DecayFamilySoilMudGround,
									   .profile = DecayProfilePolygonalCrack,
									   .baseRatePerDay = 0.35f,
									   .avramiExponent = 1.40f,
									   .activationTempC = 45.0f,
									   .featureSpatialFreq = 18.0f,
									   .catalysts = { 2.00f, 0.40f, 0.80f, 2.20f, 0.30f, 0.90f, 0.10f, 0.9f },
									   .signedDispMinMm = -2.50f,
									   .signedDispMaxMm = 4.80f,
									   .crackOrCurlDepthMm = 3.50f,
									   .exposedStratumDepthMm = 2.50f,
									   .fractureKtGain = 1.50f,
									   .cavityAoStrength = 0.54f,
									   .frictionMultiplier = 1.34f,
									   .albedoTintRgb = { 0.40f, 0.39f, 0.37f },
									   .albedoBlendMax = 0.90f,
									   .roughnessDelta = 0.58f,
									   .porosityDelta = 0.56f,
									   .charlieSheen = 0.10f,
									   .clearcoatDelta = -0.80f,
								   } );

	// =========================================================================
	// Family 6 — Biological & Organic (36..41)
	// =========================================================================
	set( MossVelvetColonization, {
									 .family = DecayFamilyBiologicalOrganic,
									 .profile = DecayProfileVelvetPlaque,
									 .featureFlags = DecayFeatureBiologicalSuppress,
									 .baseRatePerDay = 0.06f,
									 .avramiExponent = 1.35f,
									 .activationTempC = 16.0f,
									 .featureSpatialFreq = 26.0f,
									 .catalysts = { 2.60f, 0.0f, 0.20f, 0.20f, 0.0f, 0.0f, 3.40f, 0.8f },
									 .signedDispMinMm = 1.50f,
									 .signedDispMaxMm = 9.50f,
									 .crackOrCurlDepthMm = 2.50f,
									 .exposedStratumDepthMm = 0.10f,
									 .fractureKtGain = 0.08f,
									 .cavityAoStrength = 0.44f,
									 .frictionMultiplier = 1.20f,
									 .albedoTintRgb = { 0.14f, 0.34f, 0.08f },
									 .albedoBlendMax = 0.94f,
									 .roughnessDelta = 0.52f,
									 .metallicDelta = -0.90f,
									 .porosityDelta = 0.55f,
									 .charlieSheen = 0.92f,
									 .clearcoatDelta = -0.90f,
									 .subsurfaceTintRgb = { 0.24f, 0.62f, 0.10f },
									 .subsurfaceStrength = 0.78f,
								 } );

	set( CrustoseLichenPatchwork, {
									  .family = DecayFamilyBiologicalOrganic,
									  .profile = DecayProfileVelvetPlaque,
									  .featureFlags = DecayFeatureBiologicalSuppress,
									  .baseRatePerDay = 0.015f,
									  .avramiExponent = 1.15f,
									  .activationTempC = 15.0f,
									  .featureSpatialFreq = 16.0f,
									  .catalysts = { 1.50f, 0.40f, 0.10f, 0.25f, 0.10f, 0.90f, 2.20f, 0.5f },
									  .signedDispMinMm = 0.30f,
									  .signedDispMaxMm = 1.90f,
									  .crackOrCurlDepthMm = 0.40f,
									  .exposedStratumDepthMm = 0.35f,
									  .fractureKtGain = 0.25f,
									  .cavityAoStrength = 0.32f,
									  .frictionMultiplier = 1.28f,
									  .albedoTintRgb = { 0.68f, 0.66f, 0.34f },
									  .albedoBlendMax = 0.88f,
									  .roughnessDelta = 0.46f,
									  .metallicDelta = -0.85f,
									  .porosityDelta = 0.30f,
									  .charlieSheen = 0.24f,
									  .clearcoatDelta = -0.75f,
									  .subsurfaceTintRgb = { 0.56f, 0.54f, 0.25f },
									  .subsurfaceStrength = 0.28f,
								  } );

	set( AlgaeSlipperyBiofilm, {
								   .family = DecayFamilyBiologicalOrganic,
								   .profile = DecayProfileVelvetPlaque,
								   .featureFlags = DecayFeatureBiologicalSuppress,
								   .baseRatePerDay = 0.28f,
								   .avramiExponent = 1.45f,
								   .activationTempC = 18.0f,
								   .featureSpatialFreq = 14.0f,
								   .catalysts = { 3.60f, 0.50f, 0.20f, 0.40f, 0.0f, 0.40f, 2.80f, 0.6f },
								   .signedDispMinMm = 0.05f,
								   .signedDispMaxMm = 0.45f,
								   .crackOrCurlDepthMm = 0.0f,
								   .exposedStratumDepthMm = 0.05f,
								   .fractureKtGain = 0.05f,
								   .cavityAoStrength = 0.22f,
								   .frictionMultiplier = 0.25f,
								   .liquidExudateRate = 0.45f,
								   .albedoTintRgb = { 0.06f, 0.19f, 0.08f },
								   .albedoBlendMax = 0.86f,
								   .roughnessDelta = -0.52f,
								   .metallicDelta = -0.80f,
								   .porosityDelta = 0.05f,
								   .clearcoatDelta = 0.82f,
							   } );

	set( BlackMoldSporeBloom, {
								  .family = DecayFamilyBiologicalOrganic,
								  .profile = DecayProfileVelvetPlaque,
								  .featureFlags = DecayFeatureBiologicalSuppress,
								  .baseRatePerDay = 0.24f,
								  .avramiExponent = 1.50f,
								  .activationTempC = 22.0f,
								  .featureSpatialFreq = 32.0f,
								  .catalysts = { 2.90f, 0.0f, 0.30f, 0.45f, 0.0f, 0.0f, 3.60f, 1.1f },
								  .signedDispMinMm = 0.15f,
								  .signedDispMaxMm = 1.40f,
								  .crackOrCurlDepthMm = 0.10f,
								  .exposedStratumDepthMm = 0.20f,
								  .fractureKtGain = 0.35f,
								  .cavityAoStrength = 0.62f,
								  .frictionMultiplier = 1.16f,
								  .albedoTintRgb = { 0.035f, 0.038f, 0.035f },
								  .albedoBlendMax = 0.94f,
								  .roughnessDelta = 0.62f,
								  .metallicDelta = -0.95f,
								  .porosityDelta = 0.48f,
								  .charlieSheen = 0.56f,
								  .clearcoatDelta = -0.95f,
							  } );

	set( SaprophyticFungalDecay, {
									 .family = DecayFamilyBiologicalOrganic,
									 .profile = DecayProfileVelvetPlaque,
									 .featureFlags = DecayFeatureBiologicalSuppress,
									 .baseRatePerDay = 0.32f,
									 .avramiExponent = 1.60f,
									 .activationTempC = 24.0f,
									 .featureSpatialFreq = 20.0f,
									 .catalysts = { 2.70f, 0.10f, 0.50f, 0.90f, 0.0f, 0.0f, 2.50f, 2.4f },
									 .signedDispMinMm = -6.50f,
									 .signedDispMaxMm = 3.20f,
									 .crackOrCurlDepthMm = 2.50f,
									 .exposedStratumDepthMm = 5.00f,
									 .fractureKtGain = 2.40f,
									 .cavityAoStrength = 0.55f,
									 .frictionMultiplier = 0.58f,
									 .liquidExudateRate = 0.92f,
									 .albedoTintRgb = { 0.20f, 0.18f, 0.14f },
									 .albedoBlendMax = 0.88f,
									 .roughnessDelta = -0.18f,
									 .metallicDelta = -0.90f,
									 .porosityDelta = 0.45f,
									 .charlieSheen = 0.18f,
									 .clearcoatDelta = 0.38f,
									 .subsurfaceTintRgb = { 0.32f, 0.24f, 0.28f },
									 .subsurfaceStrength = 0.65f,
								 } );

	set( BioluminescentMycelialDecay,
		 {
			 .family = DecayFamilyBiologicalOrganic,
			 .profile = DecayProfileVelvetPlaque,
			 .emissiveMode = DecayEmissiveMoistureBiolum,
			 .featureFlags = DecayFeatureBiologicalSuppress | DecayFeatureMycelialVeins,
			 .baseRatePerDay = 0.14f,
			 .avramiExponent = 1.40f,
			 .activationTempC = 18.0f,
			 .featureSpatialFreq = 24.0f,
			 .catalysts = { 2.80f, 0.0f, 0.20f, 0.30f, 0.0f, 0.0f, 3.50f, 1.5f },
			 .signedDispMinMm = 0.25f,
			 .signedDispMaxMm = 2.40f,
			 .crackOrCurlDepthMm = 0.40f,
			 .exposedStratumDepthMm = 0.80f,
			 .fractureKtGain = 1.10f,
			 .cavityAoStrength = 0.30f,
			 .frictionMultiplier = 0.85f,
			 .albedoTintRgb = { 0.14f, 0.36f, 0.32f },
			 .albedoBlendMax = 0.80f,
			 .roughnessDelta = 0.28f,
			 .metallicDelta = -0.85f,
			 .porosityDelta = 0.36f,
			 .anisotropyDelta = 0.20f,
			 .charlieSheen = 0.42f,
			 .clearcoatDelta = -0.30f,
			 .emissiveRadianceRgb = { 0.45f, 3.60f, 2.85f },
			 .subsurfaceTintRgb = { 0.15f, 0.82f, 0.68f },
			 .subsurfaceStrength = 0.72f,
		 } );

	// =========================================================================
	// Family 7 — Glass, Ceramic & Structural (42..47)
	// =========================================================================
	set( GlassIridescentDevitrification,
		 {
			 .family = DecayFamilyGlassCeramicStructural,
			 .profile = DecayProfileFlakeLiftCurl,
			 .featureFlags = DecayFeatureGlintCrystals,
			 .baseRatePerDay = 0.008f,
			 .avramiExponent = 1.05f,
			 .activationTempC = 20.0f,
			 .featureSpatialFreq = 36.0f,
			 .catalysts = { 2.20f, 1.60f, 2.60f, 0.30f, 0.20f, 0.30f, 0.80f, 1.0f },
			 .signedDispMinMm = -0.25f,
			 .signedDispMaxMm = 0.40f,
			 .crackOrCurlDepthMm = 0.35f,
			 .exposedStratumDepthMm = 0.35f,
			 .fractureKtGain = 0.85f,
			 .cavityAoStrength = 0.22f,
			 .frictionMultiplier = 1.08f,
			 .albedoTintRgb = { 0.76f, 0.80f, 0.84f },
			 .albedoBlendMax = 0.52f,
			 .roughnessDelta = 0.34f,
			 .porosityDelta = 0.18f,
			 .charlieSheen = 0.18f,
			 .clearcoatDelta = -0.35f,
			 .thinFilmMinNm = 260.0f,
			 .thinFilmMaxNm = 760.0f,
			 .thinFilmIor = 1.46f,
			 .specularGlintBoost = 0.95f,
			 .subsurfaceTintRgb = { 0.82f, 0.88f, 0.94f },
			 .subsurfaceStrength = 0.60f,
		 } );

	set( GlassStressCrazingAndSpall, {
										 .family = DecayFamilyGlassCeramicStructural,
										 .profile = DecayProfilePolygonalCrack,
										 .featureFlags = DecayFeatureGlintCrystals,
										 .baseRatePerDay = 0.22f,
										 .avramiExponent = 1.70f,
										 .activationTempC = 40.0f,
										 .featureSpatialFreq = 55.0f,
										 .catalysts = { 0.60f, 0.20f, 0.40f, 2.20f, 2.40f, 0.50f, 0.0f, 3.6f },
										 .signedDispMinMm = -2.80f,
										 .signedDispMaxMm = 0.30f,
										 .crackOrCurlDepthMm = 3.20f,
										 .exposedStratumDepthMm = 2.50f,
										 .fractureKtGain = 5.20f,
										 .cavityAoStrength = 0.36f,
										 .frictionMultiplier = 1.18f,
										 .albedoTintRgb = { 0.88f, 0.91f, 0.94f },
										 .albedoBlendMax = 0.72f,
										 .roughnessDelta = 0.45f,
										 .porosityDelta = 0.12f,
										 .charlieSheen = 0.12f,
										 .clearcoatDelta = -0.55f,
										 .specularGlintBoost = 1.85f,
									 } );

	set( CeramicGlazeCrackleStaining,
		 {
			 .family = DecayFamilyGlassCeramicStructural,
			 .profile = DecayProfilePolygonalCrack,
			 .baseRatePerDay = 0.11f,
			 .avramiExponent = 1.25f,
			 .activationTempC = 35.0f,
			 .featureSpatialFreq = 46.0f,
			 .catalysts = { 2.00f, 0.60f, 1.20f, 1.80f, 1.40f, 0.20f, 0.40f, 1.4f },
			 .signedDispMinMm = -0.55f,
			 .signedDispMaxMm = 0.0f,
			 .crackOrCurlDepthMm = 0.65f,
			 .exposedStratumDepthMm = 0.45f,
			 .fractureKtGain = 1.10f,
			 .cavityAoStrength = 0.64f,
			 .frictionMultiplier = 1.04f,
			 .albedoTintRgb = { 0.16f, 0.12f, 0.09f },
			 .albedoBlendMax = 0.84f,
			 .roughnessDelta = 0.36f,
			 .porosityDelta = 0.22f,
			 .clearcoatDelta = -0.78f,
		 } );

	set( ConcreteCarbonationRebarSpall,
		 {
			 .family = DecayFamilyGlassCeramicStructural,
			 .profile = DecayProfileSpallCrater,
			 .baseRatePerDay = 0.07f,
			 .avramiExponent = 1.75f,
			 .activationTempC = 20.0f,
			 .featureSpatialFreq = 8.0f,
			 .catalysts = { 2.60f, 3.20f, 1.80f, 0.30f, 1.60f, 0.10f, 0.20f, 3.4f },
			 .signedDispMinMm = -32.0f,
			 .signedDispMaxMm = 3.50f,
			 .crackOrCurlDepthMm = 16.0f,
			 .exposedStratumDepthMm = 28.0f,
			 .fractureKtGain = 6.80f,
			 .cavityAoStrength = 0.88f,
			 .frictionMultiplier = 1.32f,
			 .albedoTintRgb = { 0.38f, 0.16f, 0.08f },
			 .albedoBlendMax = 0.88f,
			 .roughnessDelta = 0.48f,
			 .metallicDelta = 0.18f,
			 .porosityDelta = 0.46f,
			 .clearcoatDelta = -0.75f,
		 } );

	set( CyclicCreepSagAndBuckle, {
									  .family = DecayFamilyGlassCeramicStructural,
									  .profile = DecayProfileMacroWarpSag,
									  .baseRatePerDay = 0.025f,
									  .avramiExponent = 1.20f,
									  .activationTempC = 55.0f,
									  .featureSpatialFreq = 1.6f,
									  .catalysts = { 0.60f, 0.10f, 0.20f, 2.80f, 1.00f, 0.40f, 0.0f, 1.8f },
									  .signedDispMinMm = -24.0f,
									  .signedDispMaxMm = 14.0f,
									  .crackOrCurlDepthMm = 6.00f,
									  .exposedStratumDepthMm = 4.50f,
									  .fractureKtGain = 3.20f,
									  .cavityAoStrength = 0.44f,
									  .frictionMultiplier = 1.06f,
									  .albedoTintRgb = { 0.44f, 0.42f, 0.40f },
									  .albedoBlendMax = 0.38f,
									  .roughnessDelta = 0.16f,
									  .porosityDelta = 0.12f,
									  .clearcoatDelta = -0.25f,
								  } );

	set( ElectricalArcAndAcidVitrification,
		 {
			 .family = DecayFamilyGlassCeramicStructural,
			 .profile = DecayProfileSpallCrater,
			 .emissiveMode = DecayEmissiveThermalEmber,
			 .baseRatePerDay = 4.00f,
			 .avramiExponent = 2.10f,
			 .activationTempC = 420.0f,
			 .featureSpatialFreq = 24.0f,
			 .catalysts = { 0.20f, 0.50f, 3.00f, 3.90f, 0.0f, 0.10f, 0.0f, 2.5f },
			 .signedDispMinMm = -7.50f,
			 .signedDispMaxMm = 2.60f,
			 .crackOrCurlDepthMm = 3.00f,
			 .exposedStratumDepthMm = 6.00f,
			 .fractureKtGain = 3.10f,
			 .cavityAoStrength = 0.72f,
			 .frictionMultiplier = 0.72f,
			 .albedoTintRgb = { 0.06f, 0.055f, 0.065f },
			 .albedoBlendMax = 0.92f,
			 .roughnessDelta = -0.42f,
			 .metallicDelta = -0.35f,
			 .porosityDelta = 0.10f,
			 .clearcoatDelta = 0.78f,
			 .specularGlintBoost = 0.85f,
			 .emissiveRadianceRgb = { 5.50f, 1.45f, 0.25f },
		 } );

	return lut;
}

// ============================================================================
// DecayMechanismCatalog: 48 Built-Ins (6 KiB) + Unbounded Custom Registration
// Pure C++20 layout (identical ODR in .cpp and .mm).
// ============================================================================
class DecayMechanismCatalog {
	std::vector<DecayMechanismDescGpu> mechanisms_{};
	std::vector<std::string> names_{};

public:
	explicit DecayMechanismCatalog( uint32_t customCapacityHint = 0u ) {
		const auto defaults = buildDefaultDecayMechanisms();
		mechanisms_.reserve( size_t( kDecayBuiltInMechanismCount ) + size_t( customCapacityHint ) );
		names_.reserve( size_t( kDecayBuiltInMechanismCount ) + size_t( customCapacityHint ) );
		for ( uint32_t i = 0u; i < kDecayBuiltInMechanismCount; ++i ) {
			mechanisms_.push_back( defaults[i] );
			names_.emplace_back( builtInDecayMechanismName( DecayMechanismKind( i ) ) );
		}
	}

	// Unbounded registration of project/biome/exotic custom mechanisms (returns ID >= 48).
	[[nodiscard]] uint32_t registerCustomMechanism( DecayMechanismDescGpu desc, std::string name = {} ) {
		const uint32_t newId = static_cast<uint32_t>( mechanisms_.size() );
		desc.mechanismId = newId;
		mechanisms_.push_back( desc );
		if ( name.empty() ) {
			names_.push_back( "CustomDecay_" + std::to_string( newId ) );
		} else {
			names_.push_back( std::move( name ) );
		}
		return newId;
	}

	[[nodiscard]] uint32_t registerCustomMechanism( DecayMechanismAuthoringSpec spec, std::string name = {} ) {
		spec.mechanismId = static_cast<uint32_t>( mechanisms_.size() );
		return registerCustomMechanism( packDecayMechanismDesc( spec ), std::move( name ) );
	}

	[[nodiscard]] uint32_t count() const noexcept { return static_cast<uint32_t>( mechanisms_.size() ); }
	[[nodiscard]] size_t gpuLutBytes() const noexcept {
		return mechanisms_.size() * sizeof( DecayMechanismDescGpu );
	}
	[[nodiscard]] std::span<const DecayMechanismDescGpu> mechanisms() const noexcept { return mechanisms_; }

	[[nodiscard]] const DecayMechanismDescGpu& get( uint32_t mechanismId ) const noexcept {
		if ( mechanismId < mechanisms_.size() ) {
			return mechanisms_[mechanismId];
		}
		if ( !mechanisms_.empty() ) {
			return mechanisms_[0];
		}
		static const DecayMechanismDescGpu kFallback{};
		return kFallback;
	}

	[[nodiscard]] const DecayMechanismDescGpu& get( DecayMechanismKind kind ) const noexcept {
		return get( static_cast<uint32_t>( kind ) );
	}

	[[nodiscard]] std::string_view nameOf( uint32_t mechanismId ) const noexcept {
		return ( mechanismId < names_.size() ) ? std::string_view( names_[mechanismId] )
											   : std::string_view( "UnknownMechanism" );
	}
};

// ============================================================================
// DecayDeformationField: Per-Surface/Object Stamp Pool + SurfaceDentGouge Coupling
// 0 steady-state heap allocations across advanceAge & evaluateBatchCpu!
// ============================================================================
class DecayDeformationField {
	DecayAndAgingDeformationConfig cfg_{};
	std::vector<SurfaceDecayStampGpu> stamps_{};
	uint32_t writeCursor_ = 0u;

public:
	DecayDeformationField() { stamps_.reserve( cfg_.maxStampsPerSurface ); }

	explicit DecayDeformationField( const DecayAndAgingDeformationConfig& cfg ) : cfg_( cfg ) {
		const uint32_t reserveN = ( cfg_.maxStampsPerSurface > 0u ) ? cfg_.maxStampsPerSurface : 256u;
		stamps_.reserve( reserveN );
	}

	void reset( const DecayAndAgingDeformationConfig& cfg ) {
		cfg_ = cfg;
		stamps_.clear();
		writeCursor_ = 0u;
		const uint32_t reserveN = ( cfg_.maxStampsPerSurface > 0u ) ? cfg_.maxStampsPerSurface : 256u;
		if ( stamps_.capacity() < reserveN ) {
			stamps_.reserve( reserveN );
		}
	}

	void clear() noexcept {
		stamps_.clear();
		writeCursor_ = 0u;
	}

	[[nodiscard]] const DecayAndAgingDeformationConfig& config() const noexcept { return cfg_; }
	[[nodiscard]] uint32_t stampCount() const noexcept { return static_cast<uint32_t>( stamps_.size() ); }
	[[nodiscard]] std::span<const SurfaceDecayStampGpu> stamps() const noexcept { return stamps_; }
	[[nodiscard]] std::span<SurfaceDecayStampGpu> mutableStamps() noexcept { return stamps_; }

	// Bounded ring-overwrite when maxStampsPerSurface > 0 (0 allocs); unbounded append when == 0.
	void addDecayStamp( const SurfaceDecayStampGpu& stamp ) {
		if ( cfg_.maxStampsPerSurface == 0u ) {
			stamps_.push_back( stamp );
			return;
		}
		if ( stamps_.size() < cfg_.maxStampsPerSurface ) {
			stamps_.push_back( stamp );
			writeCursor_ = static_cast<uint32_t>( stamps_.size() % cfg_.maxStampsPerSurface );
			return;
		}
		stamps_[writeCursor_] = stamp;
		writeCursor_ = ( writeCursor_ + 1u ) % cfg_.maxStampsPerSurface;
	}

	SurfaceDecayStampGpu addDecayZone( DecayF3 posM, DecayF3 normal, float tangentAngleRad, float radiusM,
									   uint32_t mechanismId, const DecayMechanismCatalog& catalog, float ageSec,
									   float intensity01, float anisotropyAspect,
									   const DecayEnvironmentCatalyst& env, uint16_t seed,
									   uint8_t stampFlags = DecayStampFlagDynamicCatalyst ) {
		const SurfaceDecayStampGpu st =
			packSurfaceDecayStamp( posM, normal, tangentAngleRad, radiusM, catalog.get( mechanismId ), ageSec,
								   intensity01, anisotropyAspect, env, seed, stampFlags );
		addDecayStamp( st );
		return st;
	}

	// Couples SurfaceDentGouge impact/coating-breach sites directly into accelerated physical decay.
	SurfaceDecayStampGpu nucleateFromSurfaceDent( DecayF3 impactPosM, DecayF3 impactNormal,
												  float exposedStratumDepthMm, SurfaceDentArchetype archetype,
												  float radiusM, const DecayEnvironmentCatalyst& env,
												  const DecayMechanismCatalog& catalog, uint16_t seed = 1u,
												  uint32_t explicitMechanismId = kDecayNoMechanismId ) {
		uint32_t mechId = explicitMechanismId;
		if ( mechId == kDecayNoMechanismId ) {
			switch ( archetype ) {
				case DentArchetypeSteelArmor:
					mechId = ( env.acidity01 > 0.55f && env.salinity01 > 0.55f )
								 ? uint32_t( GalvanicPittingCorrosion )
								 : uint32_t( IronRedRustFlaking );
					break;
				case DentArchetypeWoodTimber:
					mechId = ( env.wetness01 > 0.45f || env.shadeMoisture01 > 0.45f )
								 ? uint32_t( BrownCubicalRot )
								 : uint32_t( SunCheckSplitting );
					break;
				case DentArchetypeStoneMasonry:
					mechId = ( env.freezeThawCycles > 1.0f || env.temperatureC <= 1.0f )
								 ? uint32_t( FreezeThawSpalling )
								 : uint32_t( SaltSubflorescenceCrumble );
					break;
				case DentArchetypeSoftTissue:
					mechId = uint32_t( SaprophyticFungalDecay );
					break;
			}
		}

		DecayEnvironmentCatalyst breachedEnv = env;
		if ( cfg_.enableCoatingBreachNucleation ) {
			const float breachFromDepth = std::clamp( exposedStratumDepthMm / 1.5f, 0.35f, 1.0f );
			breachedEnv.coatingBreach01 = std::max( breachedEnv.coatingBreach01, breachFromDepth );
		}
		const uint8_t flags = DecayStampFlagNucleatedFromDent | DecayStampFlagDynamicCatalyst;
		return addDecayZone( impactPosM, impactNormal, 0.0f, std::max( 0.02f, radiusM ), mechId, catalog, 0.0f,
							 1.0f, 1.0f, breachedEnv, seed, flags );
	}

	// Zero-allocation real-time or historical (seconds -> centuries) age progression.
	void advanceAge( float dtSec, const DecayEnvironmentCatalyst& env,
					 const DecayMechanismCatalog& catalog ) noexcept {
		if ( dtSec <= 0.0f || cfg_.timeAccelerationScale <= 0.0f || stamps_.empty() ) {
			return;
		}
		const uint32_t mechCount = catalog.count();
		const DecayMechanismDescGpu* mechs = catalog.mechanisms().data();
		for ( SurfaceDecayStampGpu& st : stamps_ ) {
			const uint32_t id = decayStampMechanismId( st );
			if ( id < mechCount ) {
				advanceDecayStampInPlace( st, mechs[id], dtSec, cfg_.timeAccelerationScale, env );
			}
		}
	}

	[[nodiscard]] DecayEvalParams makeEvalParams( uint32_t sampleCount, uint32_t mechanismCount,
												  float liveThermalNorm01 = -1.0f,
												  float liveMoisture01 = -1.0f ) const noexcept {
		DecayEvalParams p{};
		p.sampleCount = sampleCount;
		p.stampCount = static_cast<uint32_t>( stamps_.size() );
		p.mechanismCount = mechanismCount;
		p.featureFlags = cfg_.evalFeatureFlags();
		p.maxDisplacementMm = cfg_.maxDisplacementMm;
		p.maxStructuralKtCap = cfg_.minStructuralKtCap;
		p.liveThermalNorm01 = liveThermalNorm01;
		p.liveMoisture01 = liveMoisture01;
		return p;
	}

	[[nodiscard]] DecayAdvanceParams makeAdvanceParams( float dtSec, const DecayEnvironmentCatalyst& env,
														uint32_t mechanismCount ) const noexcept {
		DecayAdvanceParams p{};
		p.stampCount = static_cast<uint32_t>( stamps_.size() );
		p.mechanismCount = mechanismCount;
		p.dtSec = dtSec;
		p.timeAccelerationScale = cfg_.timeAccelerationScale;
		p.env = env;
		return p;
	}

	[[nodiscard]] DecayDeformationEval evaluatePointCpu( DecayQueryInput query,
														 const DecayMechanismCatalog& catalog,
														 float liveThermalNorm01 = -1.0f,
														 float liveMoisture01 = -1.0f ) const noexcept {
		const DecayEvalParams p = makeEvalParams( 1u, catalog.count(), liveThermalNorm01, liveMoisture01 );
		return evaluateDecayPoint( query, stamps_.data(), catalog.mechanisms().data(), p );
	}

	// Run the same per-point evaluation as the Metal kernel.
	void evaluateBatchCpu( std::span<const DecayQueryInput> inputs, std::span<DecayDeformationEval> outputs,
						   const DecayMechanismCatalog& catalog, uint32_t maxThreads = 0u,
						   float liveThermalNorm01 = -1.0f, float liveMoisture01 = -1.0f ) const {
		const size_t n = std::min( inputs.size(), outputs.size() );
		if ( n == 0u ) {
			return;
		}
		const DecayEvalParams p =
			makeEvalParams( static_cast<uint32_t>( n ), catalog.count(), liveThermalNorm01, liveMoisture01 );
		const SurfaceDecayStampGpu* stPtr = stamps_.data();
		const DecayMechanismDescGpu* mechPtr = catalog.mechanisms().data();

		const auto evaluate = [&]( size_t i ) {
			outputs[i] = evaluateDecayPoint( inputs[i], stPtr, mechPtr, p );
		};
		const auto ceiling = n < cfg_.cpuParallelThreshold ? 1u : maxThreads;
		::engine::jobs::parallelForGranted( n, cfg_.cpuParallelChunk, ceiling, evaluate );
	}

	// Compact VRAM footprint accounting (LUT + stamps + 3 RGBA16F surface atlas textures).
	[[nodiscard]] static size_t estimateGpuVramBytes( uint32_t mechanismCount, uint32_t stampCount,
													  uint32_t atlasResolution ) noexcept {
		const size_t lutBytes = size_t( mechanismCount ) * sizeof( DecayMechanismDescGpu );
		const size_t stampBytes = size_t( stampCount ) * sizeof( SurfaceDecayStampGpu );
		const size_t atlasBytes = size_t( 3u ) * size_t( atlasResolution ) * size_t( atlasResolution ) * 8u;
		return lutBytes + stampBytes + atlasBytes;
	}
};

#ifdef __OBJC__

// Uploads the compact mechanism LUT (6 KiB for 48 built-ins) to a shared Metal GPU buffer.
[[nodiscard]] inline id<MTLBuffer> uploadDecayCatalogToGpu( id<MTLDevice> device,
															const DecayMechanismCatalog& catalog ) {
	if ( device == nil || catalog.count() == 0u ) {
		return nil;
	}
	return [device newBufferWithBytes:catalog.mechanisms().data()
							   length:catalog.gpuLutBytes()
							  options:MTLResourceStorageModeShared];
}

// Uploads a surface's 48 B decay stamp array to a shared Metal GPU buffer.
[[nodiscard]] inline id<MTLBuffer> uploadDecayStampsToGpu( id<MTLDevice> device,
														   const DecayDeformationField& field ) {
	if ( device == nil ) {
		return nil;
	}
	const size_t bytes = std::max<size_t>( sizeof( SurfaceDecayStampGpu ),
										   size_t( field.stampCount() ) * sizeof( SurfaceDecayStampGpu ) );
	if ( field.stampCount() == 0u ) {
		return [device newBufferWithLength:bytes options:MTLResourceStorageModeShared];
	}
	return [device newBufferWithBytes:field.stamps().data() length:bytes options:MTLResourceStorageModeShared];
}

// Holds the compact surface decay atlas textures produced by decayBakeSurfaceAtlasKernel /
// decayBakeSurfaceAtlasSeparatedKernel (3 RGBA16F + 1 R8Unorm separated perforation mask = 25 B/texel).
struct DecayGpuAtlasTextures {
	id<MTLTexture> geomTex = nil;	  // [dispMm, crackMm, stratumMm, Kt]
	id<MTLTexture> albedoTex = nil;	  // [albedoTintR, albedoTintG, albedoTintB, blend]
	id<MTLTexture> brdfTex = nil;	  // [roughDelta, metalDelta, thinFilmNm, cavityAo (or legacy aoOrPerf)]
	id<MTLTexture> perfMaskTex = nil; // [perforationMask01] (R8Unorm, hardware-linear-filter-safe)
	uint32_t width = 0u;
	uint32_t height = 0u;

	[[nodiscard]] bool valid() const noexcept {
		return geomTex != nil && albedoTex != nil && brdfTex != nil && perfMaskTex != nil;
	}

	[[nodiscard]] size_t vramBytes() const noexcept {
		return size_t( width ) * size_t( height ) * ( 3u * 8u + 1u );
	}
};

[[nodiscard]] inline DecayGpuAtlasTextures createDecayGpuAtlasTextures( id<MTLDevice> device, uint32_t width,
																		uint32_t height ) {
	DecayGpuAtlasTextures atlas{};
	if ( device == nil || width == 0u || height == 0u ) {
		return atlas;
	}
	MTLTextureDescriptor* desc =
		[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA16Float
														   width:width
														  height:height
													   mipmapped:NO];
	desc.usage = MTLTextureUsageShaderWrite | MTLTextureUsageShaderRead;
	desc.storageMode = MTLStorageModeShared;
	atlas.geomTex = [device newTextureWithDescriptor:desc];
	atlas.albedoTex = [device newTextureWithDescriptor:desc];
	atlas.brdfTex = [device newTextureWithDescriptor:desc];

	MTLTextureDescriptor* perfDesc =
		[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatR8Unorm
														   width:width
														  height:height
													   mipmapped:NO];
	perfDesc.usage = MTLTextureUsageShaderWrite | MTLTextureUsageShaderRead;
	perfDesc.storageMode = MTLStorageModeShared;
	atlas.perfMaskTex = [device newTextureWithDescriptor:perfDesc];

	atlas.width = width;
	atlas.height = height;
	return atlas;
}

#endif // __OBJC__

} // namespace engine::physics::deformation::multiscale
