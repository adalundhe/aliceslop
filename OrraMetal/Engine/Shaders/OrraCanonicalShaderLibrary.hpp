#pragma once
#ifndef ORRA_ENGINE_SHADERS_CANONICAL_SHADER_LIBRARY_HPP_INCLUDED
#define ORRA_ENGINE_SHADERS_CANONICAL_SHADER_LIBRARY_HPP_INCLUDED

// ============================================================================
// OrraCanonicalShaderLibrary.hpp — 64 Verified Composable Canonical Shader
// Feature Cartridges, Strict Mirrored Config, Multi-DCC Metadata Catalog,
// CPU Evaluators & Live Objective-C++ Metal 3.1 GPU Evaluator Engine
// (`namespace engine::shaders`)
//
// Strictly pure C++20 (-std=c++20 -Wall -Wextra -Werror), 100% engine-generic.
// ============================================================================

#include "Engine/Core/Config.hpp"
#include "Engine/Shaders/OrraCanonicalShaderLibrary.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#ifdef __OBJC__
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#endif

namespace engine::shaders {

// ============================================================================
// Strict Mirrored Config Schema (`orra_canonical_shader_library_config.json`)
// ============================================================================

struct OrraCanonicalShaderLibraryConfig {
	bool enableCanonicalLibrary = true;
	bool strictWhiteFurnaceGate = true;
	float whiteFurnaceEnergyLimit = 1.005f;
	uint32_t whiteFurnaceSamples = 512u;
	float maxCpuGpuParityDelta = 0.0001f;
	float maxReciprocityDelta = 0.0001f;
	uint32_t maxActiveCartridges = 64u;
	uint32_t defaultGpuBatchCapacity = 4096u;
	uint32_t gpuThreadgroupSize = 64u;
	float defaultAmbientTempK = 295.15f;
	float minRoughnessClamp = 0.03f;
	bool enableDecayCoupling = true;
	bool enableStylizedAndSensorFamily = true;

	[[nodiscard]] static engine::core::ConfigResult<OrraCanonicalShaderLibraryConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		OrraCanonicalShaderLibraryConfig cfg{};
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );

		cfg.enableCanonicalLibrary = r.requireBool( "enable_canonical_library" );
		cfg.strictWhiteFurnaceGate = r.requireBool( "strict_white_furnace_gate" );
		cfg.whiteFurnaceEnergyLimit = r.requireFloat( "white_furnace_energy_limit", 1.0f, 1.05f );
		cfg.whiteFurnaceSamples = r.requireUint( "white_furnace_samples", 64u, 16384u );
		cfg.maxCpuGpuParityDelta = r.requireFloat( "max_cpu_gpu_parity_delta", 1.0e-6f, 0.01f );
		cfg.maxReciprocityDelta = r.requireFloat( "max_reciprocity_delta", 1.0e-6f, 0.01f );
		cfg.maxActiveCartridges = r.requireUint( "max_active_cartridges", 1u, 1024u );
		cfg.defaultGpuBatchCapacity = r.requireUint( "default_gpu_batch_capacity", 64u, 16777216u );
		cfg.gpuThreadgroupSize = r.requireUint( "gpu_threadgroup_size", 1u, 1024u );
		cfg.defaultAmbientTempK = r.requireFloat( "default_ambient_temp_k", 150.0f, 600.0f );
		cfg.minRoughnessClamp = r.requireFloat( "min_roughness_clamp", 0.01f, 0.25f );
		cfg.enableDecayCoupling = r.requireBool( "enable_decay_coupling" );
		cfg.enableStylizedAndSensorFamily = r.requireBool( "enable_stylized_and_sensor_family" );

		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<OrraCanonicalShaderLibraryConfig>( std::move( st ).error() );
		}
		return engine::core::configOk<OrraCanonicalShaderLibraryConfig>( cfg );
	}

	[[nodiscard]] static engine::core::ConfigResult<const OrraCanonicalShaderLibraryConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<OrraCanonicalShaderLibraryConfig>( "Shaders/OrraCanonicalShaderLibrary" );
	}
};

// ============================================================================
// Cartridge Descriptor & Cross-DCC Mapping Metadata
// ============================================================================

struct CanonicalCartridgeDesc {
	CanonicalCartridgeId id = kCartridgeEpidermisDermisSss;
	CanonicalCartridgeFamily family = kCartridgeFamilyCharacterOrganic;
	const char* uniqueKey = "";
	const char* displayName = "";
	uint32_t aluOpsEstimate = 64u;
	uint32_t registerCountEstimate = 24u;
	uint32_t sramBytesEstimate = 144u;
	const char* mayaOpenPbrMapping = "";
	const char* blenderPrincipledMapping = "";
	const char* ue5HlslTag = "";
	int32_t coupledDecayMechanismId = -1;
	CanonicalCartridgeParams defaultParams{};
};

[[nodiscard]] constexpr std::string_view cartridgeFamilyName( CanonicalCartridgeFamily fam ) noexcept {
	switch ( fam ) {
		case kCartridgeFamilyCharacterOrganic:
			return "CharacterAndOrganic";
		case kCartridgeFamilyTextilesCraft:
			return "TextilesAndCraft";
		case kCartridgeFamilyMetalsGemsExotic:
			return "MetalsGemsAndExoticOptics";
		case kCartridgeFamilyWorldWeatherDecay:
			return "WorldWeatherAnd48Decay";
		case kCartridgeFamilyStylizedCinemaSensor:
			return "StylizedCinemaAndMultiSensor";
	}
	return "Unknown";
}

// ============================================================================
// Complete 64-Cartridge Catalog Builder (12 + 12 + 14 + 16 + 10 = 64)
// ============================================================================

namespace library_detail {

struct Vec4Init {
	float x = 0.0f;
	float y = 0.0f;
	float z = 0.0f;
	float w = 0.0f;
	[[nodiscard]] operator ShF4() const noexcept { return simd_make_float4( x, y, z, w ); }
};

[[nodiscard]] inline CanonicalCartridgeParams
makeParams( CanonicalCartridgeId id, CanonicalCartridgeFamily fam, CanonicalOpticsMode mode, uint32_t flags,
			Vec4Init albedoRough, Vec4Init metalIorAnisoRot, Vec4Init coatColW, Vec4Init coatRoughIorFilmThickIor,
			Vec4Init sheenColW, Vec4Init sheenRoughSssFreqAux, Vec4Init secTintAux,
			Vec4Init complexKOrEmissiveGain ) noexcept {
	CanonicalCartridgeParams p{};
	p.cartridgeId = static_cast<uint32_t>( id );
	p.familyId = static_cast<uint32_t>( fam );
	p.opticsMode = static_cast<uint32_t>( mode );
	p.featureFlags = flags;
	p.baseAlbedoAndRoughness = albedoRough;
	p.metalIorAnisoRot = metalIorAnisoRot;
	p.coatColorAndWeight = coatColW;
	p.coatRoughIorFilmThickIor = coatRoughIorFilmThickIor;
	p.sheenColorAndWeight = sheenColW;
	p.sheenRoughSssFreqAux = sheenRoughSssFreqAux;
	p.secondaryTintAndParam = secTintAux;
	p.complexKOrEmissiveAndGain = complexKOrEmissiveGain;
	return p;
}

} // namespace library_detail

[[nodiscard]] inline const std::array<CanonicalCartridgeDesc, kCanonicalCartridgeCount>&
canonicalCartridgeCatalog() noexcept {
	using namespace library_detail;
	static const std::array<CanonicalCartridgeDesc, kCanonicalCartridgeCount> kCatalog = { {
		// ====================================================================
		// Family 0: Character & Organic (12 cartridges: IDs 0..11)
		// ====================================================================
		{ kCartridgeEpidermisDermisSss,
		  kCartridgeFamilyCharacterOrganic,
		  "char.epidermis_dermis_sss",
		  "Epidermis/Dermis Multi-Layer SSS",
		  92u,
		  28u,
		  144u,
		  "openPBRSurface.subsurfaceWeight+subsurfaceRadius+subsurfaceColor",
		  "ShaderNodeBsdfPrincipled.Subsurface Weight+Subsurface Radius+Subsurface Scale",
		  "ORRA_UE5_CHAR_EPIDERMIS_DERMIS_SSS",
		  -1,
		  makeParams( kCartridgeEpidermisDermisSss, kCartridgeFamilyCharacterOrganic, kOpticsModeStandardPbr,
					  kCartridgeFlagNone, { 0.62f, 0.41f, 0.32f, 0.42f }, { 0.0f, 1.40f, 0.0f, 0.0f },
					  { 1.0f, 1.0f, 1.0f, 0.14f }, { 0.24f, 1.44f, 0.0f, 1.33f }, { 0.95f, 0.85f, 0.78f, 0.12f },
					  { 0.55f, 0.82f, 24.0f, 0.0f }, { 0.78f, 0.26f, 0.18f, 0.0f }, { 0.0f, 0.0f, 0.0f, 0.0f } ) },

		{ kCartridgeSebumOilMicroLobe,
		  kCartridgeFamilyCharacterOrganic,
		  "char.sebum_oil_micro_lobe",
		  "Sebum Oil Micro-Lobe",
		  84u,
		  26u,
		  144u,
		  "openPBRSurface.coatWeight+coatRoughness+coatIOR",
		  "ShaderNodeBsdfPrincipled.Coat Weight+Coat Roughness+Coat IOR",
		  "ORRA_UE5_CHAR_SEBUM_OIL_LOBE",
		  -1,
		  makeParams( kCartridgeSebumOilMicroLobe, kCartridgeFamilyCharacterOrganic, kOpticsModeStandardPbr,
					  kCartridgeFlagProceduralCavity, { 0.56f, 0.37f, 0.28f, 0.46f }, { 0.0f, 1.40f, 0.0f, 0.0f },
					  { 1.0f, 0.98f, 0.94f, 0.58f }, { 0.14f, 1.47f, 0.0f, 1.47f }, { 0.9f, 0.8f, 0.72f, 0.08f },
					  { 0.5f, 0.45f, 48.0f, 0.0f }, { 0.70f, 0.28f, 0.20f, 0.0f }, { 0.0f, 0.0f, 0.0f, 0.0f } ) },

		{ kCartridgeBlushFreckleVascular,
		  kCartridgeFamilyCharacterOrganic,
		  "char.blush_freckle_vascular",
		  "Blush & Freckle Vascular Tint",
		  88u,
		  26u,
		  144u,
		  "openPBRSurface.baseColor+subsurfaceColor+subsurfaceWeight",
		  "ShaderNodeBsdfPrincipled.Base Color+Subsurface Weight+Subsurface Radius",
		  "ORRA_UE5_CHAR_BLUSH_FRECKLE_VASCULAR",
		  -1,
		  makeParams( kCartridgeBlushFreckleVascular, kCartridgeFamilyCharacterOrganic, kOpticsModeStandardPbr,
					  kCartridgeFlagNone, { 0.66f, 0.38f, 0.31f, 0.40f }, { 0.0f, 1.40f, 0.0f, 0.0f },
					  { 1.0f, 0.96f, 0.95f, 0.10f }, { 0.26f, 1.42f, 0.0f, 1.33f }, { 0.95f, 0.80f, 0.74f, 0.15f },
					  { 0.55f, 0.72f, 36.0f, 0.0f }, { 0.82f, 0.22f, 0.19f, 0.0f }, { 0.0f, 0.0f, 0.0f, 0.0f } ) },

		{ kCartridgeDynamicWrinkleCavity,
		  kCartridgeFamilyCharacterOrganic,
		  "char.dynamic_wrinkle_cavity",
		  "Dynamic Wrinkle Cavity",
		  86u,
		  24u,
		  144u,
		  "openPBRSurface.geometryNormal+specularRoughness+baseWeight",
		  "ShaderNodeBsdfPrincipled.Normal+Roughness+Subsurface Weight",
		  "ORRA_UE5_CHAR_DYNAMIC_WRINKLE_CAVITY",
		  -1,
		  makeParams( kCartridgeDynamicWrinkleCavity, kCartridgeFamilyCharacterOrganic, kOpticsModeStandardPbr,
					  kCartridgeFlagProceduralCavity, { 0.58f, 0.38f, 0.30f, 0.48f }, { 0.0f, 1.40f, 0.0f, 0.0f },
					  { 1.0f, 1.0f, 1.0f, 0.12f }, { 0.28f, 1.42f, 0.0f, 1.33f }, { 0.92f, 0.82f, 0.76f, 0.10f },
					  { 0.60f, 0.55f, 52.0f, 0.0f }, { 0.70f, 0.28f, 0.22f, 0.0f }, { 0.0f, 0.0f, 0.0f, 0.0f } ) },

		{ kCartridgeCorneaIrisLimbusEye,
		  kCartridgeFamilyCharacterOrganic,
		  "char.cornea_iris_limbus_eye",
		  "Cornea/Iris/Limbus Caustic Eye",
		  112u,
		  32u,
		  144u,
		  "openPBRSurface.coatWeight+coatIOR+transmissionWeight+specularIOR",
		  "ShaderNodeBsdfPrincipled.Coat Weight+Coat IOR+IOR+Roughness",
		  "ORRA_UE5_CHAR_CORNEA_IRIS_EYE",
		  -1,
		  makeParams( kCartridgeCorneaIrisLimbusEye, kCartridgeFamilyCharacterOrganic, kOpticsModeCauchyDispersion,
					  kCartridgeFlagNone, { 0.24f, 0.34f, 0.38f, 0.05f }, { 0.0f, 1.376f, 0.0f, 0.0f },
					  { 1.0f, 1.0f, 1.0f, 0.92f }, { 0.035f, 1.376f, 0.0f, 1.376f }, { 1.0f, 1.0f, 1.0f, 0.0f },
					  { 0.5f, 0.18f, 18.0f, 56.0f }, { 0.12f, 0.22f, 0.28f, 0.0f }, { 0.0f, 0.0f, 0.0f, 0.0f } ) },

		{ kCartridgeWetTearLineMeniscus,
		  kCartridgeFamilyCharacterOrganic,
		  "char.wet_tear_line_meniscus",
		  "Wet Tear-Line Meniscus",
		  78u,
		  24u,
		  144u,
		  "openPBRSurface.coatWeight+coatRoughness+coatIOR",
		  "ShaderNodeBsdfPrincipled.Coat Weight+Coat Roughness+Coat IOR",
		  "ORRA_UE5_CHAR_WET_TEAR_MENISCUS",
		  -1,
		  makeParams( kCartridgeWetTearLineMeniscus, kCartridgeFamilyCharacterOrganic, kOpticsModeStandardPbr,
					  kCartridgeFlagWetCapillary, { 0.72f, 0.52f, 0.48f, 0.18f }, { 0.0f, 1.333f, 0.0f, 0.0f },
					  { 1.0f, 1.0f, 1.0f, 0.95f }, { 0.035f, 1.333f, 0.0f, 1.333f }, { 1.0f, 1.0f, 1.0f, 0.0f },
					  { 0.5f, 0.35f, 20.0f, 0.85f }, { 0.78f, 0.32f, 0.28f, 0.0f }, { 0.0f, 0.0f, 0.0f, 0.0f } ) },

		{ kCartridgeLipVelvetMoisture,
		  kCartridgeFamilyCharacterOrganic,
		  "char.lip_velvet_moisture",
		  "Lip Velvet & Moisture",
		  88u,
		  26u,
		  144u,
		  "openPBRSurface.baseColor+coatWeight+fuzzWeight+subsurfaceWeight",
		  "ShaderNodeBsdfPrincipled.Base Color+Coat Weight+Sheen Weight+Subsurface Weight",
		  "ORRA_UE5_CHAR_LIP_VELVET_MOISTURE",
		  -1,
		  makeParams( kCartridgeLipVelvetMoisture, kCartridgeFamilyCharacterOrganic, kOpticsModeStandardPbr,
					  kCartridgeFlagProceduralCavity, { 0.58f, 0.22f, 0.22f, 0.34f }, { 0.0f, 1.42f, 0.15f, 0.0f },
					  { 1.0f, 0.95f, 0.95f, 0.52f }, { 0.14f, 1.38f, 0.0f, 1.38f }, { 0.90f, 0.55f, 0.55f, 0.22f },
					  { 0.45f, 0.65f, 44.0f, 0.0f }, { 0.76f, 0.16f, 0.16f, 0.0f }, { 0.0f, 0.0f, 0.0f, 0.0f } ) },

		{ kCartridgeMarschnerDualScatterHair,
		  kCartridgeFamilyCharacterOrganic,
		  "char.marschner_dual_scatter_hair",
		  "Marschner Dual-Scatter Hair",
		  124u,
		  36u,
		  144u,
		  "aiStandardHair.melanin+roughness+radialRoughness+ior+shift",
		  "ShaderNodeBsdfHairPrincipled.Melanin+Roughness+Radial Roughness+IOR+Offset",
		  "ORRA_UE5_CHAR_MARSCHNER_HAIR",
		  -1,
		  makeParams( kCartridgeMarschnerDualScatterHair, kCartridgeFamilyCharacterOrganic, kOpticsModeMarschnerHair,
					  kCartridgeFlagNone, { 0.34f, 0.22f, 0.14f, 0.28f }, { 0.0f, 1.55f, 0.65f, 0.0f },
					  { 1.0f, 1.0f, 1.0f, 0.10f }, { 0.22f, 1.55f, 0.0f, 1.55f }, { 0.85f, 0.78f, 0.70f, 0.08f },
					  { 0.45f, 0.0f, 64.0f, 2.5f }, { 0.68f, 0.42f, 0.24f, 0.0f }, { 0.0f, 0.0f, 0.0f, 0.0f } ) },

		{ kCartridgeFineVellusPeachFuzz,
		  kCartridgeFamilyCharacterOrganic,
		  "char.fine_vellus_peach_fuzz",
		  "Fine Vellus Peach-Fuzz",
		  76u,
		  22u,
		  144u,
		  "openPBRSurface.fuzzWeight+fuzzRoughness+fuzzColor",
		  "ShaderNodeBsdfPrincipled.Sheen Weight+Sheen Roughness+Sheen Tint",
		  "ORRA_UE5_CHAR_VELLUS_PEACH_FUZZ",
		  -1,
		  makeParams( kCartridgeFineVellusPeachFuzz, kCartridgeFamilyCharacterOrganic, kOpticsModeStandardPbr,
					  kCartridgeFlagNone, { 0.60f, 0.40f, 0.31f, 0.44f }, { 0.0f, 1.40f, 0.0f, 0.0f },
					  { 1.0f, 1.0f, 1.0f, 0.05f }, { 0.30f, 1.40f, 0.0f, 1.33f }, { 0.96f, 0.88f, 0.80f, 0.68f },
					  { 0.38f, 0.55f, 90.0f, 0.0f }, { 0.75f, 0.30f, 0.22f, 0.0f }, { 0.0f, 0.0f, 0.0f, 0.0f } ) },

		{ kCartridgeFingernailKeratinCoat,
		  kCartridgeFamilyCharacterOrganic,
		  "char.fingernail_keratin_coat",
		  "Fingernail Keratin Coat",
		  82u,
		  24u,
		  144u,
		  "openPBRSurface.coatWeight+coatRoughness+coatIOR+subsurfaceWeight",
		  "ShaderNodeBsdfPrincipled.Coat Weight+Coat Roughness+Coat IOR+Anisotropic",
		  "ORRA_UE5_CHAR_FINGERNAIL_KERATIN",
		  -1,
		  makeParams( kCartridgeFingernailKeratinCoat, kCartridgeFamilyCharacterOrganic, kOpticsModeStandardPbr,
					  kCartridgeFlagNone, { 0.72f, 0.52f, 0.47f, 0.22f }, { 0.0f, 1.51f, 0.25f, 0.0f },
					  { 1.0f, 0.98f, 0.96f, 0.78f }, { 0.10f, 1.54f, 0.0f, 1.54f }, { 1.0f, 1.0f, 1.0f, 0.0f },
					  { 0.50f, 0.35f, 40.0f, 0.0f }, { 0.78f, 0.46f, 0.42f, 0.0f }, { 0.0f, 0.0f, 0.0f, 0.0f } ) },

		{ kCartridgeWetPerspirationMicroBeads,
		  kCartridgeFamilyCharacterOrganic,
		  "char.wet_perspiration_micro_beads",
		  "Wet Perspiration Micro-Beads",
		  94u,
		  28u,
		  144u,
		  "openPBRSurface.coatWeight+coatRoughness+coatIOR",
		  "ShaderNodeBsdfPrincipled.Coat Weight+Coat Roughness+Coat IOR",
		  "ORRA_UE5_CHAR_PERSPIRATION_BEADS",
		  -1,
		  makeParams( kCartridgeWetPerspirationMicroBeads, kCartridgeFamilyCharacterOrganic, kOpticsModeGlintDualLobe,
					  kCartridgeFlagWetCapillary, { 0.56f, 0.36f, 0.28f, 0.42f }, { 0.0f, 1.40f, 0.0f, 0.0f },
					  { 1.0f, 1.0f, 1.0f, 0.82f }, { 0.045f, 1.333f, 0.0f, 1.333f }, { 1.0f, 1.0f, 1.0f, 0.0f },
					  { 0.50f, 0.50f, 80.0f, 0.65f }, { 0.72f, 0.26f, 0.18f, 0.55f }, { 0.0f, 0.0f, 0.0f, 0.0f } ) },

		{ kCartridgeScarBruiseSubStratum,
		  kCartridgeFamilyCharacterOrganic,
		  "char.scar_bruise_sub_stratum",
		  "Scar & Bruise Sub-Stratum",
		  90u,
		  26u,
		  144u,
		  "openPBRSurface.subsurfaceColor+subsurfaceWeight+specularRoughness",
		  "ShaderNodeBsdfPrincipled.Base Color+Subsurface Weight+Roughness",
		  "ORRA_UE5_CHAR_SCAR_BRUISE_STRATUM",
		  -1,
		  makeParams( kCartridgeScarBruiseSubStratum, kCartridgeFamilyCharacterOrganic, kOpticsModeStandardPbr,
					  kCartridgeFlagProceduralCavity, { 0.44f, 0.24f, 0.26f, 0.26f }, { 0.0f, 1.43f, 0.18f, 0.35f },
					  { 1.0f, 0.96f, 0.96f, 0.28f }, { 0.20f, 1.44f, 0.0f, 1.40f }, { 0.80f, 0.65f, 0.68f, 0.08f },
					  { 0.55f, 0.62f, 32.0f, 0.0f }, { 0.48f, 0.18f, 0.30f, 0.0f }, { 0.0f, 0.0f, 0.0f, 0.0f } ) },

		// ====================================================================
		// Family 1: Textiles & Craft (12 cartridges: IDs 12..23)
		// ====================================================================
		{ kCartridgeCharlieClothSheen,
		  kCartridgeFamilyTextilesCraft,
		  "textile.charlie_cloth_sheen",
		  "Charlie/Estevez Cloth Sheen",
		  78u,
		  22u,
		  144u,
		  "openPBRSurface.fuzzWeight+fuzzRoughness+fuzzColor",
		  "ShaderNodeBsdfPrincipled.Sheen Weight+Sheen Roughness+Sheen Tint",
		  "ORRA_UE5_TEXTILE_CHARLIE_SHEEN",
		  -1,
		  makeParams( kCartridgeCharlieClothSheen, kCartridgeFamilyTextilesCraft, kOpticsModeStandardPbr,
					  kCartridgeFlagProceduralWeave, { 0.36f, 0.28f, 0.24f, 0.82f }, { 0.0f, 1.52f, 0.0f, 0.0f },
					  { 1.0f, 1.0f, 1.0f, 0.0f }, { 0.50f, 1.50f, 0.0f, 1.33f }, { 0.92f, 0.86f, 0.82f, 0.85f },
					  { 0.42f, 0.08f, 64.0f, 0.0f }, { 0.36f, 0.28f, 0.24f, 0.0f }, { 0.0f, 0.0f, 0.0f, 0.0f } ) },

		{ kCartridgeAnisotropicWovenSilk,
		  kCartridgeFamilyTextilesCraft,
		  "textile.anisotropic_woven_silk",
		  "Anisotropic Woven Silk",
		  92u,
		  26u,
		  144u,
		  "openPBRSurface.specularRoughnessAnisotropy+fuzzWeight+specularRoughness",
		  "ShaderNodeBsdfPrincipled.Anisotropic+Anisotropic Rotation+Sheen Weight",
		  "ORRA_UE5_TEXTILE_WOVEN_SILK",
		  -1,
		  makeParams( kCartridgeAnisotropicWovenSilk, kCartridgeFamilyTextilesCraft, kOpticsModeStandardPbr,
					  kCartridgeFlagProceduralWeave, { 0.42f, 0.14f, 0.19f, 0.32f }, { 0.0f, 1.54f, 0.72f, 0.20f },
					  { 1.0f, 1.0f, 1.0f, 0.0f }, { 0.30f, 1.54f, 0.0f, 1.33f }, { 0.88f, 0.52f, 0.58f, 0.62f },
					  { 0.32f, 0.10f, 96.0f, 0.0f }, { 0.52f, 0.20f, 0.26f, 0.0f }, { 0.0f, 0.0f, 0.0f, 0.0f } ) },

		{ kCartridgeCrushedVelvetGrazingRim,
		  kCartridgeFamilyTextilesCraft,
		  "textile.crushed_velvet_grazing_rim",
		  "Crushed Velvet Grazing Rim",
		  84u,
		  24u,
		  144u,
		  "openPBRSurface.fuzzWeight+fuzzRoughness+fuzzColor+baseDiffuseRoughness",
		  "ShaderNodeBsdfPrincipled.Sheen Weight+Sheen Roughness+Sheen Tint+Roughness",
		  "ORRA_UE5_TEXTILE_CRUSHED_VELVET",
		  -1,
		  makeParams( kCartridgeCrushedVelvetGrazingRim, kCartridgeFamilyTextilesCraft, kOpticsModeStandardPbr,
					  kCartridgeFlagProceduralCavity, { 0.14f, 0.05f, 0.09f, 0.88f }, { 0.0f, 1.50f, 0.20f, 0.60f },
					  { 1.0f, 1.0f, 1.0f, 0.0f }, { 0.60f, 1.50f, 0.0f, 1.33f }, { 0.78f, 0.36f, 0.50f, 0.96f },
					  { 0.25f, 0.05f, 40.0f, 0.0f }, { 0.18f, 0.06f, 0.11f, 0.0f }, { 0.0f, 0.0f, 0.0f, 0.0f } ) },

		{ kCartridgeDiagonalTwillWeave,
		  kCartridgeFamilyTextilesCraft,
		  "textile.diagonal_twill_weave",
		  "Diagonal Twill Weave",
		  84u,
		  24u,
		  144u,
		  "openPBRSurface.specularRoughnessAnisotropy+specularRotation+fuzzWeight",
		  "ShaderNodeBsdfPrincipled.Anisotropic+Anisotropic Rotation+Sheen Weight",
		  "ORRA_UE5_TEXTILE_DIAGONAL_TWILL",
		  -1,
		  makeParams( kCartridgeDiagonalTwillWeave, kCartridgeFamilyTextilesCraft, kOpticsModeStandardPbr,
					  kCartridgeFlagProceduralWeave, { 0.24f, 0.23f, 0.20f, 0.68f }, { 0.0f, 1.53f, 0.38f, 0.7854f },
					  { 1.0f, 1.0f, 1.0f, 0.0f }, { 0.50f, 1.50f, 0.0f, 1.33f }, { 0.72f, 0.70f, 0.66f, 0.55f },
					  { 0.48f, 0.05f, 84.0f, 0.0f }, { 0.24f, 0.23f, 0.20f, 0.0f }, { 0.0f, 0.0f, 0.0f, 0.0f } ) },

		{ kCartridgeRawIndigoDenim,
		  kCartridgeFamilyTextilesCraft,
		  "textile.raw_indigo_denim",
		  "Raw Indigo Denim",
		  86u,
		  24u,
		  144u,
		  "openPBRSurface.baseColor+fuzzWeight+fuzzColor+specularRoughnessAnisotropy",
		  "ShaderNodeBsdfPrincipled.Base Color+Sheen Weight+Sheen Tint+Anisotropic",
		  "ORRA_UE5_TEXTILE_RAW_INDIGO_DENIM",
		  -1,
		  makeParams( kCartridgeRawIndigoDenim, kCartridgeFamilyTextilesCraft, kOpticsModeStandardPbr,
					  kCartridgeFlagProceduralWeave, { 0.08f, 0.13f, 0.25f, 0.78f }, { 0.0f, 1.53f, 0.30f, 0.7854f },
					  { 1.0f, 1.0f, 1.0f, 0.0f }, { 0.60f, 1.50f, 0.0f, 1.33f }, { 0.64f, 0.70f, 0.80f, 0.64f },
					  { 0.52f, 0.04f, 76.0f, 0.0f }, { 0.12f, 0.18f, 0.32f, 0.0f }, { 0.0f, 0.0f, 0.0f, 0.0f } ) },

		{ kCartridgeBrushedWoolMicroFuzz,
		  kCartridgeFamilyTextilesCraft,
		  "textile.brushed_wool_micro_fuzz",
		  "Brushed Wool Micro-Fuzz",
		  82u,
		  24u,
		  144u,
		  "openPBRSurface.fuzzWeight+fuzzRoughness+baseDiffuseRoughness",
		  "ShaderNodeBsdfPrincipled.Sheen Weight+Sheen Roughness+Roughness",
		  "ORRA_UE5_TEXTILE_BRUSHED_WOOL",
		  -1,
		  makeParams( kCartridgeBrushedWoolMicroFuzz, kCartridgeFamilyTextilesCraft, kOpticsModeStandardPbr,
					  kCartridgeFlagProceduralWeave | kCartridgeFlagProceduralCavity,
					  { 0.18f, 0.17f, 0.16f, 0.90f }, { 0.0f, 1.54f, 0.12f, 0.0f }, { 1.0f, 1.0f, 1.0f, 0.0f },
					  { 0.70f, 1.50f, 0.0f, 1.33f }, { 0.82f, 0.80f, 0.76f, 0.92f }, { 0.68f, 0.08f, 56.0f, 0.0f },
					  { 0.20f, 0.19f, 0.18f, 0.0f }, { 0.0f, 0.0f, 0.0f, 0.0f } ) },

		{ kCartridgeStitchedSeamPleatAo,
		  kCartridgeFamilyTextilesCraft,
		  "textile.stitched_seam_pleat_ao",
		  "Stitched Seam & Pleat AO",
		  80u,
		  22u,
		  144u,
		  "openPBRSurface.geometryNormal+baseWeight+fuzzWeight",
		  "ShaderNodeBsdfPrincipled.Normal+Base Color+Sheen Weight",
		  "ORRA_UE5_TEXTILE_SEAM_PLEAT_AO",
		  -1,
		  makeParams( kCartridgeStitchedSeamPleatAo, kCartridgeFamilyTextilesCraft, kOpticsModeStandardPbr,
					  kCartridgeFlagProceduralWeave | kCartridgeFlagProceduralCavity,
					  { 0.28f, 0.26f, 0.24f, 0.74f }, { 0.0f, 1.52f, 0.20f, 0.0f }, { 1.0f, 1.0f, 1.0f, 0.0f },
					  { 0.50f, 1.50f, 0.0f, 1.33f }, { 0.78f, 0.76f, 0.72f, 0.45f }, { 0.50f, 0.04f, 70.0f, 0.0f },
					  { 0.22f, 0.20f, 0.18f, 0.0f }, { 0.0f, 0.0f, 0.0f, 0.0f } ) },

		{ kCartridgeMetallicThreadEmbroidery,
		  kCartridgeFamilyTextilesCraft,
		  "textile.metallic_thread_embroidery",
		  "Metallic Thread Embroidery",
		  98u,
		  28u,
		  144u,
		  "openPBRSurface.baseMetalness+specularRoughnessAnisotropy+baseColor",
		  "ShaderNodeBsdfPrincipled.Metallic+Anisotropic+Base Color",
		  "ORRA_UE5_TEXTILE_METALLIC_EMBROIDERY",
		  -1,
		  makeParams( kCartridgeMetallicThreadEmbroidery, kCartridgeFamilyTextilesCraft, kOpticsModeComplexIorConductor,
					  kCartridgeFlagProceduralWeave, { 0.90f, 0.74f, 0.34f, 0.26f }, { 0.92f, 1.50f, 0.68f, 0.40f },
					  { 1.0f, 1.0f, 1.0f, 0.0f }, { 0.20f, 1.50f, 0.0f, 1.33f }, { 0.92f, 0.80f, 0.45f, 0.12f },
					  { 0.40f, 0.0f, 110.0f, 0.0f }, { 0.18f, 0.42f, 1.37f, 0.0f }, { 3.42f, 2.35f, 1.77f, 0.0f } ) },

		{ kCartridgeWaxedPullUpLeather,
		  kCartridgeFamilyTextilesCraft,
		  "textile.waxed_pull_up_leather",
		  "Waxed Pull-Up Leather",
		  90u,
		  26u,
		  144u,
		  "openPBRSurface.coatWeight+coatRoughness+specularRoughness+baseColor",
		  "ShaderNodeBsdfPrincipled.Coat Weight+Coat Roughness+Roughness+Subsurface Weight",
		  "ORRA_UE5_TEXTILE_WAXED_LEATHER",
		  -1,
		  makeParams( kCartridgeWaxedPullUpLeather, kCartridgeFamilyTextilesCraft, kOpticsModeStandardPbr,
					  kCartridgeFlagProceduralCavity, { 0.20f, 0.11f, 0.07f, 0.46f }, { 0.0f, 1.52f, 0.0f, 0.0f },
					  { 0.95f, 0.88f, 0.80f, 0.48f }, { 0.22f, 1.48f, 0.0f, 1.48f }, { 0.55f, 0.38f, 0.26f, 0.14f },
					  { 0.55f, 0.18f, 42.0f, 0.0f }, { 0.36f, 0.19f, 0.11f, 0.0f }, { 0.0f, 0.0f, 0.0f, 0.0f } ) },

		{ kCartridgeSuedeNapAnisotropy,
		  kCartridgeFamilyTextilesCraft,
		  "textile.suede_nap_anisotropy",
		  "Suede Nap Anisotropy",
		  84u,
		  24u,
		  144u,
		  "openPBRSurface.fuzzWeight+fuzzRoughness+specularRoughnessAnisotropy",
		  "ShaderNodeBsdfPrincipled.Sheen Weight+Sheen Roughness+Anisotropic",
		  "ORRA_UE5_TEXTILE_SUEDE_NAP",
		  -1,
		  makeParams( kCartridgeSuedeNapAnisotropy, kCartridgeFamilyTextilesCraft, kOpticsModeStandardPbr,
					  kCartridgeFlagProceduralCavity, { 0.32f, 0.21f, 0.14f, 0.86f }, { 0.0f, 1.50f, 0.45f, 0.30f },
					  { 1.0f, 1.0f, 1.0f, 0.0f }, { 0.60f, 1.50f, 0.0f, 1.33f }, { 0.72f, 0.56f, 0.42f, 0.78f },
					  { 0.36f, 0.05f, 68.0f, 0.0f }, { 0.36f, 0.24f, 0.16f, 0.0f }, { 0.0f, 0.0f, 0.0f, 0.0f } ) },

		{ kCartridgeFineLacePerforation,
		  kCartridgeFamilyTextilesCraft,
		  "textile.fine_lace_perforation",
		  "Fine Lace Alpha-Perforation",
		  86u,
		  24u,
		  144u,
		  "openPBRSurface.geometryOpacity+fuzzWeight+specularRoughness",
		  "ShaderNodeBsdfPrincipled.Alpha+Sheen Weight+Roughness",
		  "ORRA_UE5_TEXTILE_FINE_LACE",
		  -1,
		  makeParams( kCartridgeFineLacePerforation, kCartridgeFamilyTextilesCraft, kOpticsModeStandardPbr,
					  kCartridgeFlagProceduralWeave | kCartridgeFlagPerforation,
					  { 0.76f, 0.73f, 0.68f, 0.70f }, { 0.0f, 1.53f, 0.25f, 0.0f }, { 1.0f, 1.0f, 1.0f, 0.0f },
					  { 0.50f, 1.50f, 0.0f, 1.33f }, { 0.94f, 0.92f, 0.88f, 0.52f }, { 0.44f, 0.12f, 120.0f, 0.0f },
					  { 0.80f, 0.78f, 0.72f, 0.0f }, { 0.0f, 0.0f, 0.0f, 0.0f } ) },

		{ kCartridgeWetCapillaryFabricDarkening,
		  kCartridgeFamilyTextilesCraft,
		  "textile.wet_capillary_fabric_darkening",
		  "Wet Capillary Fabric Darkening",
		  88u,
		  26u,
		  144u,
		  "openPBRSurface.coatWeight+coatRoughness+coatIOR+baseColor",
		  "ShaderNodeBsdfPrincipled.Coat Weight+Coat Roughness+Base Color+Sheen Weight",
		  "ORRA_UE5_TEXTILE_WET_CAPILLARY",
		  -1,
		  makeParams( kCartridgeWetCapillaryFabricDarkening, kCartridgeFamilyTextilesCraft, kOpticsModeStandardPbr,
					  kCartridgeFlagProceduralWeave | kCartridgeFlagWetCapillary,
					  { 0.34f, 0.30f, 0.28f, 0.76f }, { 0.0f, 1.53f, 0.15f, 0.0f }, { 1.0f, 1.0f, 1.0f, 0.55f },
					  { 0.12f, 1.333f, 0.0f, 1.333f }, { 0.76f, 0.72f, 0.68f, 0.35f }, { 0.55f, 0.06f, 72.0f, 0.75f },
					  { 0.22f, 0.20f, 0.18f, 0.0f }, { 0.0f, 0.0f, 0.0f, 0.0f } ) },

		// ====================================================================
		// Family 2: Metals, Gems & Exotic Optics (14 cartridges: IDs 24..37)
		// ====================================================================
		{ kCartridgeMeasuredComplexIorMetals,
		  kCartridgeFamilyMetalsGemsExotic,
		  "metal.measured_complex_ior",
		  "Measured Complex-IOR Metals (Au/Ag/Cu/Fe/Ti)",
		  96u,
		  28u,
		  144u,
		  "openPBRSurface.baseMetalness+baseColor+specularColor+specularRoughness",
		  "ShaderNodeBsdfPrincipled.Metallic+Base Color+Specular Tint+Roughness",
		  "ORRA_UE5_METAL_COMPLEX_IOR",
		  -1,
		  // Johnson & Christy measured Gold (Au) RGB complex IOR: n=(0.18, 0.42, 1.37), k=(3.42, 2.35, 1.77)
		  makeParams( kCartridgeMeasuredComplexIorMetals, kCartridgeFamilyMetalsGemsExotic,
					  kOpticsModeComplexIorConductor, kCartridgeFlagNone, { 0.95f, 0.78f, 0.36f, 0.14f },
					  { 1.0f, 1.50f, 0.0f, 0.0f }, { 1.0f, 1.0f, 1.0f, 0.0f }, { 0.14f, 1.50f, 0.0f, 1.33f },
					  { 1.0f, 1.0f, 1.0f, 0.0f }, { 0.50f, 0.0f, 12.0f, 0.0f }, { 0.18f, 0.42f, 1.37f, 0.0f },
					  { 3.42f, 2.35f, 1.77f, 0.0f } ) },

		{ kCartridgeBrushedAnisotropicSteel,
		  kCartridgeFamilyMetalsGemsExotic,
		  "metal.brushed_anisotropic_steel",
		  "Brushed Anisotropic Steel",
		  100u,
		  30u,
		  144u,
		  "openPBRSurface.baseMetalness+specularRoughnessAnisotropy+specularRotation",
		  "ShaderNodeBsdfPrincipled.Metallic+Anisotropic+Anisotropic Rotation+Roughness",
		  "ORRA_UE5_METAL_BRUSHED_STEEL",
		  -1,
		  makeParams( kCartridgeBrushedAnisotropicSteel, kCartridgeFamilyMetalsGemsExotic,
					  kOpticsModeComplexIorConductor, kCartridgeFlagNone, { 0.62f, 0.64f, 0.66f, 0.26f },
					  { 1.0f, 1.50f, 0.78f, 0.15f }, { 1.0f, 1.0f, 1.0f, 0.0f }, { 0.18f, 1.50f, 0.0f, 1.33f },
					  { 1.0f, 1.0f, 1.0f, 0.0f }, { 0.50f, 0.0f, 96.0f, 0.0f }, { 2.91f, 2.86f, 2.74f, 0.0f },
					  { 3.08f, 2.94f, 2.76f, 0.0f } ) },

		{ kCartridgePatinatedBronze,
		  kCartridgeFamilyMetalsGemsExotic,
		  "metal.patinated_bronze",
		  "Patinated Bronze",
		  102u,
		  30u,
		  144u,
		  "openPBRSurface.baseMetalness+baseColor+specularRoughness",
		  "ShaderNodeBsdfPrincipled.Metallic+Base Color+Roughness",
		  "ORRA_UE5_METAL_PATINATED_BRONZE",
		  3,
		  makeParams( kCartridgePatinatedBronze, kCartridgeFamilyMetalsGemsExotic, kOpticsModeComplexIorConductor,
					  kCartridgeFlagDecayCoupled, { 0.26f, 0.34f, 0.28f, 0.34f }, { 0.72f, 1.58f, 0.12f, 0.0f },
					  { 1.0f, 1.0f, 1.0f, 0.0f }, { 0.28f, 1.55f, 0.0f, 1.33f }, { 0.50f, 0.65f, 0.55f, 0.08f },
					  { 0.55f, 0.0f, 28.0f, 0.0f }, { 0.45f, 0.88f, 1.24f, 0.35f }, { 3.10f, 2.48f, 2.02f, 0.0f } ) },

		{ kCartridgeAiryThinFilmIridescence,
		  kCartridgeFamilyMetalsGemsExotic,
		  "exotic.airy_thin_film_iridescence",
		  "Airy Thin-Film Oil/Oxide Iridescence",
		  116u,
		  34u,
		  144u,
		  "openPBRSurface.thinFilmWeight+thinFilmThickness+thinFilmIOR",
		  "ShaderNodeBsdfPrincipled.Thin Film Thickness+Thin Film IOR+Roughness",
		  "ORRA_UE5_EXOTIC_AIRY_THIN_FILM",
		  -1,
		  makeParams( kCartridgeAiryThinFilmIridescence, kCartridgeFamilyMetalsGemsExotic, kOpticsModeAiryThinFilm,
					  kCartridgeFlagNone, { 0.22f, 0.24f, 0.26f, 0.12f }, { 0.0f, 1.52f, 0.0f, 0.0f },
					  { 1.0f, 1.0f, 1.0f, 0.0f }, { 0.12f, 1.50f, 420.0f, 1.48f }, { 1.0f, 1.0f, 1.0f, 0.0f },
					  { 0.50f, 0.0f, 16.0f, 0.0f }, { 0.25f, 0.25f, 0.25f, 0.0f }, { 0.0f, 0.0f, 0.0f, 0.0f } ) },

		{ kCartridgeStructuralOpalDiffraction,
		  kCartridgeFamilyMetalsGemsExotic,
		  "exotic.structural_opal_diffraction",
		  "Structural Opal Diffraction",
		  120u,
		  34u,
		  144u,
		  "openPBRSurface.thinFilmThickness+thinFilmIOR+coatWeight",
		  "ShaderNodeBsdfPrincipled.Thin Film Thickness+Thin Film IOR+Coat Weight",
		  "ORRA_UE5_EXOTIC_STRUCTURAL_OPAL",
		  -1,
		  makeParams( kCartridgeStructuralOpalDiffraction, kCartridgeFamilyMetalsGemsExotic,
					  kOpticsModeBraggCholesteric, kCartridgeFlagNone, { 0.78f, 0.80f, 0.84f, 0.14f },
					  { 0.0f, 1.45f, 0.0f, 0.0f }, { 1.0f, 1.0f, 1.0f, 0.45f }, { 0.06f, 1.46f, 0.0f, 1.45f },
					  { 1.0f, 1.0f, 1.0f, 0.0f }, { 0.50f, 0.25f, 14.0f, 205.0f }, { 0.72f, 0.82f, 0.88f, 0.74f },
					  { 0.0f, 0.0f, 0.0f, 0.0f } ) },

		{ kCartridgeDualCoatPearlescentLacquer,
		  kCartridgeFamilyMetalsGemsExotic,
		  "exotic.dual_coat_pearlescent_lacquer",
		  "Dual-Coat Pearlescent Lacquer",
		  118u,
		  34u,
		  144u,
		  "aiCarPaint.baseColor+specularFlakeColor+coat+coatRoughness+coatIOR",
		  "ShaderNodeBsdfPrincipled.Coat Weight+Coat Roughness+Thin Film Thickness",
		  "ORRA_UE5_EXOTIC_PEARLESCENT_LACQUER",
		  -1,
		  makeParams( kCartridgeDualCoatPearlescentLacquer, kCartridgeFamilyMetalsGemsExotic, kOpticsModeAiryThinFilm,
					  kCartridgeFlagNone, { 0.12f, 0.20f, 0.44f, 0.24f }, { 0.65f, 1.54f, 0.0f, 0.0f },
					  { 1.0f, 1.0f, 1.0f, 0.92f }, { 0.04f, 1.55f, 360.0f, 1.62f }, { 1.0f, 1.0f, 1.0f, 0.0f },
					  { 0.50f, 0.0f, 64.0f, 0.0f }, { 0.48f, 0.72f, 0.94f, 0.55f }, { 0.0f, 0.0f, 0.0f, 0.0f } ) },

		{ kCartridgeChromaticDispersionCrystal,
		  kCartridgeFamilyMetalsGemsExotic,
		  "gem.chromatic_dispersion_crystal",
		  "Chromatic Dispersion Crystal",
		  114u,
		  32u,
		  144u,
		  "openPBRSurface.transmissionWeight+specularIOR+transmissionDispersionAbbeNumber",
		  "ShaderNodeBsdfPrincipled.Transmission Weight+IOR+Roughness",
		  "ORRA_UE5_GEM_CHROMATIC_CRYSTAL",
		  -1,
		  makeParams( kCartridgeChromaticDispersionCrystal, kCartridgeFamilyMetalsGemsExotic,
					  kOpticsModeCauchyDispersion, kCartridgeFlagNone, { 0.92f, 0.94f, 0.98f, 0.04f },
					  { 0.0f, 2.417f, 0.0f, 0.0f }, { 1.0f, 1.0f, 1.0f, 0.0f }, { 0.04f, 2.417f, 0.0f, 2.417f },
					  { 1.0f, 1.0f, 1.0f, 0.0f }, { 0.50f, 0.0f, 8.0f, 55.3f }, { 0.95f, 0.96f, 1.0f, 0.0f },
					  { 0.0f, 0.0f, 0.0f, 0.0f } ) },

		{ kCartridgeBirefringentCalciteIce,
		  kCartridgeFamilyMetalsGemsExotic,
		  "gem.birefringent_calcite_ice",
		  "Birefringent Calcite/Ice",
		  118u,
		  34u,
		  144u,
		  "openPBRSurface.transmissionWeight+specularIOR+transmissionDispersionAbbeNumber",
		  "ShaderNodeBsdfPrincipled.Transmission Weight+IOR+Anisotropic",
		  "ORRA_UE5_GEM_BIREFRINGENT_CALCITE",
		  -1,
		  makeParams( kCartridgeBirefringentCalciteIce, kCartridgeFamilyMetalsGemsExotic, kOpticsModeCauchyDispersion,
					  kCartridgeFlagBirefringent, { 0.86f, 0.91f, 0.96f, 0.08f }, { 0.0f, 1.486f, 0.18f, 0.0f },
					  { 1.0f, 1.0f, 1.0f, 0.25f }, { 0.06f, 1.658f, 0.0f, 1.658f }, { 1.0f, 1.0f, 1.0f, 0.0f },
					  { 0.50f, 0.15f, 12.0f, 48.0f }, { 0.84f, 0.92f, 0.98f, 0.172f }, { 0.0f, 0.0f, 0.0f, 0.0f } ) },

		{ kCartridgeCholestericBeetleCarapace,
		  kCartridgeFamilyMetalsGemsExotic,
		  "exotic.cholesteric_beetle_carapace",
		  "Cholesteric Beetle Carapace",
		  122u,
		  34u,
		  144u,
		  "openPBRSurface.thinFilmThickness+thinFilmIOR+coatWeight",
		  "ShaderNodeBsdfPrincipled.Thin Film Thickness+Coat Weight+Roughness",
		  "ORRA_UE5_EXOTIC_CHOLESTERIC_CARAPACE",
		  -1,
		  makeParams( kCartridgeCholestericBeetleCarapace, kCartridgeFamilyMetalsGemsExotic,
					  kOpticsModeBraggCholesteric, kCartridgeFlagNone, { 0.06f, 0.18f, 0.10f, 0.12f },
					  { 0.0f, 1.56f, 0.0f, 0.0f }, { 1.0f, 1.0f, 1.0f, 0.72f }, { 0.05f, 1.56f, 0.0f, 1.56f },
					  { 1.0f, 1.0f, 1.0f, 0.0f }, { 0.50f, 0.0f, 22.0f, 185.0f }, { 0.10f, 0.55f, 0.32f, 0.86f },
					  { 0.0f, 0.0f, 0.0f, 0.0f } ) },

		{ kCartridgeForgedHammeredSteelGlints,
		  kCartridgeFamilyMetalsGemsExotic,
		  "metal.forged_hammered_steel_glints",
		  "Forged Hammered Steel Glints",
		  106u,
		  30u,
		  144u,
		  "openPBRSurface.baseMetalness+specularRoughness+geometryNormal",
		  "ShaderNodeBsdfPrincipled.Metallic+Roughness+Normal",
		  "ORRA_UE5_METAL_HAMMERED_STEEL_GLINTS",
		  -1,
		  makeParams( kCartridgeForgedHammeredSteelGlints, kCartridgeFamilyMetalsGemsExotic, kOpticsModeGlintDualLobe,
					  kCartridgeFlagProceduralCavity, { 0.54f, 0.56f, 0.58f, 0.44f }, { 1.0f, 1.50f, 0.20f, 0.0f },
					  { 1.0f, 1.0f, 1.0f, 0.0f }, { 0.08f, 1.50f, 0.0f, 1.33f }, { 1.0f, 1.0f, 1.0f, 0.0f },
					  { 0.50f, 0.0f, 76.0f, 0.0f }, { 0.62f, 0.64f, 0.66f, 0.52f }, { 0.0f, 0.0f, 0.0f, 0.0f } ) },

		{ kCartridgeEnamelGlazeOverMetal,
		  kCartridgeFamilyMetalsGemsExotic,
		  "metal.enamel_glaze_over_metal",
		  "Enamel Glaze Over Metal",
		  94u,
		  28u,
		  144u,
		  "openPBRSurface.coatWeight+coatRoughness+coatIOR+baseMetalness",
		  "ShaderNodeBsdfPrincipled.Coat Weight+Coat Roughness+Coat IOR+Metallic",
		  "ORRA_UE5_METAL_ENAMEL_GLAZE",
		  -1,
		  makeParams( kCartridgeEnamelGlazeOverMetal, kCartridgeFamilyMetalsGemsExotic, kOpticsModeStandardPbr,
					  kCartridgeFlagNone, { 0.14f, 0.30f, 0.48f, 0.24f }, { 0.35f, 1.54f, 0.0f, 0.0f },
					  { 0.96f, 0.98f, 1.0f, 0.94f }, { 0.045f, 1.56f, 0.0f, 1.56f }, { 1.0f, 1.0f, 1.0f, 0.0f },
					  { 0.50f, 0.08f, 16.0f, 0.0f }, { 0.18f, 0.36f, 0.55f, 0.0f }, { 0.0f, 0.0f, 0.0f, 0.0f } ) },

		{ kCartridgeSmokedTintedGlass,
		  kCartridgeFamilyMetalsGemsExotic,
		  "glass.smoked_tinted_architectural",
		  "Smoked Tinted Architectural Glass",
		  92u,
		  26u,
		  144u,
		  "openPBRSurface.transmissionWeight+transmissionColor+specularIOR+specularRoughness",
		  "ShaderNodeBsdfPrincipled.Transmission Weight+IOR+Roughness+Base Color",
		  "ORRA_UE5_GLASS_SMOKED_ARCHITECTURAL",
		  -1,
		  makeParams( kCartridgeSmokedTintedGlass, kCartridgeFamilyMetalsGemsExotic, kOpticsModeCauchyDispersion,
					  kCartridgeFlagNone, { 0.18f, 0.22f, 0.21f, 0.04f }, { 0.0f, 1.52f, 0.0f, 0.0f },
					  { 1.0f, 1.0f, 1.0f, 0.0f }, { 0.04f, 1.52f, 0.0f, 1.52f }, { 1.0f, 1.0f, 1.0f, 0.0f },
					  { 0.50f, 0.0f, 8.0f, 60.0f }, { 0.14f, 0.18f, 0.17f, 0.0f }, { 0.0f, 0.0f, 0.0f, 0.0f } ) },

		{ kCartridgeDichroicCoatedLens,
		  kCartridgeFamilyMetalsGemsExotic,
		  "exotic.dichroic_coated_lens",
		  "Dichroic Coated Lens",
		  116u,
		  34u,
		  144u,
		  "openPBRSurface.thinFilmThickness+thinFilmIOR+transmissionWeight+specularIOR",
		  "ShaderNodeBsdfPrincipled.Thin Film Thickness+Thin Film IOR+Transmission Weight",
		  "ORRA_UE5_EXOTIC_DICHROIC_LENS",
		  -1,
		  makeParams( kCartridgeDichroicCoatedLens, kCartridgeFamilyMetalsGemsExotic, kOpticsModeAiryThinFilm,
					  kCartridgeFlagNone, { 0.14f, 0.26f, 0.34f, 0.04f }, { 0.0f, 1.52f, 0.0f, 0.0f },
					  { 1.0f, 1.0f, 1.0f, 0.0f }, { 0.04f, 1.52f, 290.0f, 2.15f }, { 1.0f, 1.0f, 1.0f, 0.0f },
					  { 0.50f, 0.0f, 10.0f, 0.0f }, { 0.18f, 0.28f, 0.38f, 0.0f }, { 0.0f, 0.0f, 0.0f, 0.0f } ) },

		{ kCartridgeElectroplatedChrome,
		  kCartridgeFamilyMetalsGemsExotic,
		  "metal.electroplated_chrome",
		  "Electroplated Chrome",
		  90u,
		  26u,
		  144u,
		  "openPBRSurface.baseMetalness+specularRoughness+baseColor",
		  "ShaderNodeBsdfPrincipled.Metallic+Roughness+Base Color",
		  "ORRA_UE5_METAL_ELECTROPLATED_CHROME",
		  -1,
		  // Chromium measured RGB complex IOR: n=(3.18, 3.18, 2.32), k=(3.30, 3.33, 3.14)
		  makeParams( kCartridgeElectroplatedChrome, kCartridgeFamilyMetalsGemsExotic, kOpticsModeComplexIorConductor,
					  kCartridgeFlagNone, { 0.65f, 0.66f, 0.68f, 0.045f }, { 1.0f, 1.50f, 0.0f, 0.0f },
					  { 1.0f, 1.0f, 1.0f, 0.0f }, { 0.045f, 1.50f, 0.0f, 1.33f }, { 1.0f, 1.0f, 1.0f, 0.0f },
					  { 0.50f, 0.0f, 8.0f, 0.0f }, { 3.18f, 3.18f, 2.32f, 0.0f }, { 3.30f, 3.33f, 3.14f, 0.0f } ) },

		// ====================================================================
		// Family 3: World, Weather & 48-Decay Coupling (16 cartridges: 38..53)
		// ====================================================================
		{ kCartridgeRedRustFlakingCurl,
		  kCartridgeFamilyWorldWeatherDecay,
		  "decay.red_rust_flaking_curl",
		  "Red Rust Flaking Curl",
		  102u,
		  30u,
		  144u,
		  "openPBRSurface.baseColor+baseMetalness+specularRoughness+geometryNormal",
		  "ShaderNodeBsdfPrincipled.Base Color+Metallic+Roughness+Normal",
		  "ORRA_UE5_DECAY_RED_RUST_FLAKING",
		  0, // IronRedRustFlaking
		  makeParams( kCartridgeRedRustFlakingCurl, kCartridgeFamilyWorldWeatherDecay, kOpticsModeStandardPbr,
					  kCartridgeFlagDecayCoupled | kCartridgeFlagProceduralCavity,
					  { 0.52f, 0.53f, 0.54f, 0.44f }, { 0.85f, 1.58f, 0.0f, 0.0f }, { 1.0f, 1.0f, 1.0f, 0.0f },
					  { 0.40f, 1.50f, 0.0f, 1.33f }, { 0.52f, 0.24f, 0.10f, 0.14f }, { 0.65f, 0.0f, 36.0f, 0.0f },
					  { 0.42f, 0.14f, 0.06f, 0.65f }, { 0.0f, 0.0f, 0.0f, 0.0f } ) },

		{ kCartridgeCopperVerdigrisPatina,
		  kCartridgeFamilyWorldWeatherDecay,
		  "decay.copper_verdigris_patina",
		  "Copper Verdigris Patina",
		  100u,
		  28u,
		  144u,
		  "openPBRSurface.baseColor+baseMetalness+specularRoughness+fuzzWeight",
		  "ShaderNodeBsdfPrincipled.Base Color+Metallic+Roughness+Sheen Weight",
		  "ORRA_UE5_DECAY_COPPER_VERDIGRIS",
		  2, // CopperVerdigrisPatina
		  makeParams( kCartridgeCopperVerdigrisPatina, kCartridgeFamilyWorldWeatherDecay, kOpticsModeStandardPbr,
					  kCartridgeFlagDecayCoupled | kCartridgeFlagProceduralCavity,
					  { 0.84f, 0.48f, 0.36f, 0.28f }, { 0.90f, 1.58f, 0.0f, 0.0f }, { 1.0f, 1.0f, 1.0f, 0.0f },
					  { 0.30f, 1.50f, 0.0f, 1.33f }, { 0.32f, 0.64f, 0.52f, 0.22f }, { 0.62f, 0.0f, 28.0f, 0.0f },
					  { 0.22f, 0.56f, 0.46f, 0.72f }, { 0.0f, 0.0f, 0.0f, 0.0f } ) },

		{ kCartridgeFreezeThawSpalledStone,
		  kCartridgeFamilyWorldWeatherDecay,
		  "decay.freeze_thaw_spalled_stone",
		  "Freeze-Thaw Spalled Stone",
		  94u,
		  26u,
		  144u,
		  "openPBRSurface.baseColor+specularRoughness+geometryNormal",
		  "ShaderNodeBsdfPrincipled.Base Color+Roughness+Normal+Displacement",
		  "ORRA_UE5_DECAY_SPALLED_STONE",
		  6, // FreezeThawSpalling
		  makeParams( kCartridgeFreezeThawSpalledStone, kCartridgeFamilyWorldWeatherDecay, kOpticsModeStandardPbr,
					  kCartridgeFlagDecayCoupled | kCartridgeFlagProceduralCavity,
					  { 0.28f, 0.27f, 0.26f, 0.72f }, { 0.0f, 1.55f, 0.0f, 0.0f }, { 1.0f, 1.0f, 1.0f, 0.0f },
					  { 0.60f, 1.55f, 0.0f, 1.33f }, { 0.45f, 0.44f, 0.42f, 0.12f }, { 0.72f, 0.0f, 22.0f, 0.0f },
					  { 0.38f, 0.36f, 0.34f, 0.58f }, { 0.0f, 0.0f, 0.0f, 0.0f } ) },

		{ kCartridgeMossVelvetColonization,
		  kCartridgeFamilyWorldWeatherDecay,
		  "decay.moss_velvet_colonization",
		  "Moss Velvet Colonization",
		  96u,
		  28u,
		  144u,
		  "openPBRSurface.fuzzWeight+fuzzColor+fuzzRoughness+subsurfaceWeight",
		  "ShaderNodeBsdfPrincipled.Sheen Weight+Sheen Tint+Subsurface Weight",
		  "ORRA_UE5_DECAY_MOSS_VELVET",
		  36, // MossVelvetColonization
		  makeParams( kCartridgeMossVelvetColonization, kCartridgeFamilyWorldWeatherDecay, kOpticsModeStandardPbr,
					  kCartridgeFlagDecayCoupled | kCartridgeFlagProceduralCavity,
					  { 0.24f, 0.23f, 0.21f, 0.86f }, { 0.0f, 1.48f, 0.0f, 0.0f }, { 1.0f, 1.0f, 1.0f, 0.0f },
					  { 0.60f, 1.48f, 0.0f, 1.33f }, { 0.32f, 0.48f, 0.16f, 0.88f }, { 0.36f, 0.32f, 34.0f, 0.0f },
					  { 0.14f, 0.28f, 0.09f, 0.78f }, { 0.0f, 0.0f, 0.0f, 0.0f } ) },

		{ kCartridgeAlgaeSlipperyBiofilm,
		  kCartridgeFamilyWorldWeatherDecay,
		  "decay.algae_slippery_biofilm",
		  "Algae Slippery Biofilm",
		  96u,
		  28u,
		  144u,
		  "openPBRSurface.coatWeight+coatRoughness+coatIOR+baseColor",
		  "ShaderNodeBsdfPrincipled.Coat Weight+Coat Roughness+Base Color",
		  "ORRA_UE5_DECAY_ALGAE_BIOFILM",
		  38, // AlgaeSlipperyBiofilm
		  makeParams( kCartridgeAlgaeSlipperyBiofilm, kCartridgeFamilyWorldWeatherDecay, kOpticsModeStandardPbr,
					  kCartridgeFlagDecayCoupled | kCartridgeFlagWetCapillary,
					  { 0.16f, 0.20f, 0.15f, 0.56f }, { 0.0f, 1.46f, 0.0f, 0.0f }, { 0.85f, 0.96f, 0.82f, 0.88f },
					  { 0.07f, 1.35f, 0.0f, 1.35f }, { 1.0f, 1.0f, 1.0f, 0.0f }, { 0.50f, 0.18f, 26.0f, 0.80f },
					  { 0.08f, 0.22f, 0.09f, 0.72f }, { 0.0f, 0.0f, 0.0f, 0.0f } ) },

		{ kCartridgeBioluminescentMycelialVeins,
		  kCartridgeFamilyWorldWeatherDecay,
		  "decay.bioluminescent_mycelial_veins",
		  "Bioluminescent Mycelial Veins",
		  104u,
		  30u,
		  144u,
		  "openPBRSurface.emissionLuminance+emissionColor+subsurfaceWeight",
		  "ShaderNodeBsdfPrincipled.Emission Color+Emission Strength+Subsurface Weight",
		  "ORRA_UE5_DECAY_BIOLUM_MYCELIUM",
		  41, // BioluminescentMycelialDecay
		  makeParams( kCartridgeBioluminescentMycelialVeins, kCartridgeFamilyWorldWeatherDecay,
					  kOpticsModeStandardPbr, kCartridgeFlagDecayCoupled | kCartridgeFlagBioluminescent,
					  { 0.18f, 0.16f, 0.14f, 0.74f }, { 0.0f, 1.45f, 0.0f, 0.0f }, { 0.80f, 0.95f, 0.90f, 0.24f },
					  { 0.22f, 1.38f, 0.0f, 1.38f }, { 0.45f, 0.82f, 0.72f, 0.26f }, { 0.48f, 0.35f, 38.0f, 0.0f },
					  { 0.14f, 0.26f, 0.22f, 0.65f }, { 0.12f, 0.88f, 0.64f, 2.4f } ) },

		{ kCartridgePeelingPaintDelamination,
		  kCartridgeFamilyWorldWeatherDecay,
		  "decay.peeling_paint_delamination",
		  "Peeling Paint Delamination",
		  98u,
		  28u,
		  144u,
		  "openPBRSurface.coatWeight+baseColor+specularRoughness+geometryNormal",
		  "ShaderNodeBsdfPrincipled.Coat Weight+Base Color+Roughness+Normal",
		  "ORRA_UE5_DECAY_PEELING_PAINT",
		  19, // PeelingDelaminationCurl
		  makeParams( kCartridgePeelingPaintDelamination, kCartridgeFamilyWorldWeatherDecay, kOpticsModeStandardPbr,
					  kCartridgeFlagDecayCoupled | kCartridgeFlagProceduralCavity,
					  { 0.56f, 0.54f, 0.48f, 0.32f }, { 0.0f, 1.52f, 0.0f, 0.0f }, { 1.0f, 1.0f, 0.98f, 0.42f },
					  { 0.18f, 1.50f, 0.0f, 1.50f }, { 0.60f, 0.58f, 0.52f, 0.10f }, { 0.60f, 0.0f, 20.0f, 0.0f },
					  { 0.28f, 0.24f, 0.20f, 0.68f }, { 0.0f, 0.0f, 0.0f, 0.0f } ) },

		{ kCartridgeAlligatorCharredTimber,
		  kCartridgeFamilyWorldWeatherDecay,
		  "decay.alligator_charred_timber",
		  "Alligator Charred Timber",
		  96u,
		  28u,
		  144u,
		  "openPBRSurface.baseColor+specularRoughness+emissionLuminance",
		  "ShaderNodeBsdfPrincipled.Base Color+Roughness+Emission Strength",
		  "ORRA_UE5_DECAY_CHARRED_TIMBER",
		  16, // AlligatorCharThermalDecay
		  makeParams( kCartridgeAlligatorCharredTimber, kCartridgeFamilyWorldWeatherDecay, kOpticsModeStandardPbr,
					  kCartridgeFlagDecayCoupled | kCartridgeFlagProceduralCavity,
					  { 0.22f, 0.16f, 0.11f, 0.68f }, { 0.0f, 1.54f, 0.25f, 0.0f }, { 1.0f, 1.0f, 1.0f, 0.0f },
					  { 0.50f, 1.50f, 0.0f, 1.33f }, { 0.18f, 0.16f, 0.15f, 0.18f }, { 0.68f, 0.0f, 30.0f, 0.0f },
					  { 0.035f, 0.032f, 0.030f, 0.85f }, { 0.95f, 0.24f, 0.04f, 0.15f } ) },

		{ kCartridgeCapillaryLiquidSeepage,
		  kCartridgeFamilyWorldWeatherDecay,
		  "weather.capillary_liquid_seepage",
		  "Capillary Liquid Seepage & Meniscus",
		  94u,
		  26u,
		  144u,
		  "openPBRSurface.coatWeight+coatRoughness+coatIOR+baseColor",
		  "ShaderNodeBsdfPrincipled.Coat Weight+Coat Roughness+Coat IOR",
		  "ORRA_UE5_WEATHER_CAPILLARY_SEEPAGE",
		  -1,
		  makeParams( kCartridgeCapillaryLiquidSeepage, kCartridgeFamilyWorldWeatherDecay, kOpticsModeStandardPbr,
					  kCartridgeFlagWetCapillary | kCartridgeFlagProceduralCavity,
					  { 0.34f, 0.32f, 0.30f, 0.64f }, { 0.0f, 1.54f, 0.0f, 0.0f }, { 1.0f, 1.0f, 1.0f, 0.76f },
					  { 0.06f, 1.333f, 0.0f, 1.333f }, { 1.0f, 1.0f, 1.0f, 0.0f }, { 0.50f, 0.0f, 24.0f, 0.82f },
					  { 0.20f, 0.19f, 0.18f, 0.0f }, { 0.0f, 0.0f, 0.0f, 0.0f } ) },

		{ kCartridgeAgedDriedStains,
		  kCartridgeFamilyWorldWeatherDecay,
		  "decay.aged_dried_stains",
		  "Aged Dried Blood/Mud Stains",
		  94u,
		  26u,
		  144u,
		  "openPBRSurface.baseColor+coatWeight+coatRoughness+specularRoughness",
		  "ShaderNodeBsdfPrincipled.Base Color+Coat Weight+Roughness",
		  "ORRA_UE5_DECAY_AGED_STAINS",
		  30, // DesiccationMudCracking
		  makeParams( kCartridgeAgedDriedStains, kCartridgeFamilyWorldWeatherDecay, kOpticsModeStandardPbr,
					  kCartridgeFlagDecayCoupled | kCartridgeFlagProceduralCavity,
					  { 0.36f, 0.34f, 0.32f, 0.68f }, { 0.0f, 1.52f, 0.0f, 0.0f }, { 0.65f, 0.35f, 0.30f, 0.28f },
					  { 0.32f, 1.48f, 0.0f, 1.48f }, { 0.40f, 0.32f, 0.28f, 0.08f }, { 0.62f, 0.08f, 28.0f, 0.0f },
					  { 0.16f, 0.08f, 0.06f, 0.72f }, { 0.0f, 0.0f, 0.0f, 0.0f } ) },

		{ kCartridgeTriPlanarSvtBedrock,
		  kCartridgeFamilyWorldWeatherDecay,
		  "world.triplanar_svt_bedrock",
		  "Tri-Planar SVT Bedrock",
		  88u,
		  24u,
		  144u,
		  "openPBRSurface.baseColor+specularRoughness+geometryNormal",
		  "ShaderNodeBsdfPrincipled.Base Color+Roughness+Normal",
		  "ORRA_UE5_WORLD_TRIPLANAR_BEDROCK",
		  -1,
		  makeParams( kCartridgeTriPlanarSvtBedrock, kCartridgeFamilyWorldWeatherDecay, kOpticsModeStandardPbr,
					  kCartridgeFlagProceduralCavity, { 0.20f, 0.20f, 0.21f, 0.74f }, { 0.0f, 1.56f, 0.0f, 0.0f },
					  { 1.0f, 1.0f, 1.0f, 0.0f }, { 0.60f, 1.56f, 0.0f, 1.33f }, { 0.38f, 0.38f, 0.40f, 0.08f },
					  { 0.70f, 0.0f, 16.0f, 0.0f }, { 0.16f, 0.16f, 0.17f, 0.0f }, { 0.0f, 0.0f, 0.0f, 0.0f } ) },

		{ kCartridgeSparkleIceCrystalSnow,
		  kCartridgeFamilyWorldWeatherDecay,
		  "weather.sparkle_ice_crystal_snow",
		  "Sparkle Ice-Crystal Snow",
		  108u,
		  30u,
		  144u,
		  "openPBRSurface.baseColor+subsurfaceWeight+coatWeight+coatRoughness",
		  "ShaderNodeBsdfPrincipled.Base Color+Subsurface Weight+Coat Weight+Roughness",
		  "ORRA_UE5_WEATHER_SPARKLE_SNOW",
		  -1,
		  makeParams( kCartridgeSparkleIceCrystalSnow, kCartridgeFamilyWorldWeatherDecay, kOpticsModeGlintDualLobe,
					  kCartridgeFlagNone, { 0.86f, 0.89f, 0.94f, 0.66f }, { 0.0f, 1.31f, 0.0f, 0.0f },
					  { 1.0f, 1.0f, 1.0f, 0.18f }, { 0.045f, 1.31f, 0.0f, 1.31f }, { 0.94f, 0.96f, 1.0f, 0.22f },
					  { 0.45f, 0.58f, 140.0f, 0.0f }, { 0.68f, 0.82f, 0.96f, 0.62f }, { 0.0f, 0.0f, 0.0f, 0.0f } ) },

		{ kCartridgeWetAsphaltPuddleMirror,
		  kCartridgeFamilyWorldWeatherDecay,
		  "weather.wet_asphalt_puddle_mirror",
		  "Wet Asphalt Puddle Mirror",
		  96u,
		  28u,
		  144u,
		  "openPBRSurface.coatWeight+coatRoughness+coatIOR+specularRoughness",
		  "ShaderNodeBsdfPrincipled.Coat Weight+Coat Roughness+Coat IOR+Roughness",
		  "ORRA_UE5_WEATHER_WET_ASPHALT",
		  -1,
		  makeParams( kCartridgeWetAsphaltPuddleMirror, kCartridgeFamilyWorldWeatherDecay, kOpticsModeStandardPbr,
					  kCartridgeFlagWetCapillary | kCartridgeFlagProceduralCavity,
					  { 0.11f, 0.11f, 0.12f, 0.72f }, { 0.0f, 1.54f, 0.0f, 0.0f }, { 1.0f, 1.0f, 1.0f, 0.96f },
					  { 0.035f, 1.333f, 0.0f, 1.333f }, { 1.0f, 1.0f, 1.0f, 0.0f }, { 0.50f, 0.0f, 36.0f, 0.92f },
					  { 0.07f, 0.07f, 0.08f, 0.0f }, { 0.0f, 0.0f, 0.0f, 0.0f } ) },

		{ kCartridgeCausticRiverOceanWater,
		  kCartridgeFamilyWorldWeatherDecay,
		  "world.caustic_river_ocean_water",
		  "Caustic River/Ocean Water",
		  110u,
		  32u,
		  144u,
		  "openPBRSurface.transmissionWeight+specularIOR+specularRoughness+transmissionColor",
		  "ShaderNodeBsdfPrincipled.Transmission Weight+IOR+Roughness",
		  "ORRA_UE5_WORLD_CAUSTIC_WATER",
		  -1,
		  makeParams( kCartridgeCausticRiverOceanWater, kCartridgeFamilyWorldWeatherDecay, kOpticsModeCauchyDispersion,
					  kCartridgeFlagNone, { 0.06f, 0.22f, 0.28f, 0.04f }, { 0.0f, 1.333f, 0.10f, 0.0f },
					  { 1.0f, 1.0f, 1.0f, 0.20f }, { 0.035f, 1.333f, 0.0f, 1.333f }, { 1.0f, 1.0f, 1.0f, 0.0f },
					  { 0.50f, 0.25f, 18.0f, 55.7f }, { 0.05f, 0.28f, 0.34f, 0.0f }, { 0.0f, 0.0f, 0.0f, 0.0f } ) },

		{ kCartridgeVolumetricCumulusCloud,
		  kCartridgeFamilyWorldWeatherDecay,
		  "world.volumetric_cumulus_cloud",
		  "Volumetric Cumulus Cloud Scatter",
		  92u,
		  26u,
		  144u,
		  "openPBRSurface.subsurfaceWeight+subsurfaceScatterAnisotropy+baseColor",
		  "ShaderNodeBsdfPrincipled.Subsurface Weight+Subsurface Anisotropy+Base Color",
		  "ORRA_UE5_WORLD_CUMULUS_CLOUD",
		  -1,
		  makeParams( kCartridgeVolumetricCumulusCloud, kCartridgeFamilyWorldWeatherDecay, kOpticsModeStandardPbr,
					  kCartridgeFlagNone, { 0.88f, 0.90f, 0.92f, 0.94f }, { 0.0f, 1.03f, 0.0f, 0.0f },
					  { 1.0f, 1.0f, 1.0f, 0.0f }, { 0.80f, 1.03f, 0.0f, 1.03f }, { 0.96f, 0.97f, 1.0f, 0.42f },
					  { 0.75f, 0.92f, 6.0f, 0.0f }, { 0.80f, 0.84f, 0.90f, 0.0f }, { 0.0f, 0.0f, 0.0f, 0.0f } ) },

		{ kCartridgeStratifiedAtmosphericFog,
		  kCartridgeFamilyWorldWeatherDecay,
		  "world.stratified_atmospheric_fog",
		  "Stratified Atmospheric Fog",
		  86u,
		  24u,
		  144u,
		  "openPBRSurface.subsurfaceWeight+transmissionWeight+baseColor",
		  "ShaderNodeBsdfPrincipled.Subsurface Weight+Transmission Weight+Base Color",
		  "ORRA_UE5_WORLD_STRATIFIED_FOG",
		  -1,
		  makeParams( kCartridgeStratifiedAtmosphericFog, kCartridgeFamilyWorldWeatherDecay, kOpticsModeStandardPbr,
					  kCartridgeFlagNone, { 0.62f, 0.68f, 0.76f, 0.96f }, { 0.0f, 1.02f, 0.0f, 0.0f },
					  { 1.0f, 1.0f, 1.0f, 0.0f }, { 0.90f, 1.02f, 0.0f, 1.02f }, { 0.74f, 0.80f, 0.88f, 0.35f },
					  { 0.85f, 0.85f, 4.0f, 0.0f }, { 0.58f, 0.65f, 0.74f, 0.0f }, { 0.0f, 0.0f, 0.0f, 0.0f } ) },

		// ====================================================================
		// Family 4: Stylized, Cinema & Multi-Sensor (10 cartridges: IDs 54..63)
		// ====================================================================
		{ kCartridgeQuantizedCelToon,
		  kCartridgeFamilyStylizedCinemaSensor,
		  "stylized.quantized_cel_toon",
		  "Quantized Cel Toon Shading",
		  74u,
		  20u,
		  144u,
		  "openPBRSurface.baseColor+specularRoughness",
		  "ShaderNodeBsdfPrincipled.Base Color+Roughness",
		  "ORRA_UE5_STYLIZED_CEL_TOON",
		  -1,
		  makeParams( kCartridgeQuantizedCelToon, kCartridgeFamilyStylizedCinemaSensor, kOpticsModeStylized,
					  kCartridgeFlagNone, { 0.76f, 0.32f, 0.28f, 0.38f }, { 0.0f, 1.48f, 0.0f, 0.0f },
					  { 1.0f, 1.0f, 1.0f, 0.0f }, { 0.30f, 1.48f, 0.0f, 1.33f }, { 1.0f, 1.0f, 1.0f, 0.0f },
					  { 0.50f, 0.0f, 12.0f, 4.0f }, { 0.76f, 0.32f, 0.28f, 0.0f }, { 0.0f, 0.0f, 0.0f, 0.0f } ) },

		{ kCartridgeCrossHatchInkEngraving,
		  kCartridgeFamilyStylizedCinemaSensor,
		  "stylized.cross_hatch_ink_engraving",
		  "Cross-Hatch Ink Engraving",
		  80u,
		  22u,
		  144u,
		  "openPBRSurface.baseColor+baseDiffuseRoughness",
		  "ShaderNodeBsdfPrincipled.Base Color+Roughness",
		  "ORRA_UE5_STYLIZED_CROSS_HATCH",
		  -1,
		  makeParams( kCartridgeCrossHatchInkEngraving, kCartridgeFamilyStylizedCinemaSensor, kOpticsModeStylized,
					  kCartridgeFlagNone, { 0.84f, 0.80f, 0.72f, 0.85f }, { 0.0f, 1.42f, 0.0f, 0.0f },
					  { 1.0f, 1.0f, 1.0f, 0.0f }, { 0.70f, 1.42f, 0.0f, 1.33f }, { 1.0f, 1.0f, 1.0f, 0.0f },
					  { 0.60f, 0.0f, 48.0f, 0.0f }, { 0.12f, 0.11f, 0.10f, 0.0f }, { 0.0f, 0.0f, 0.0f, 0.0f } ) },

		{ kCartridgePainterlyBrushStrokeNormal,
		  kCartridgeFamilyStylizedCinemaSensor,
		  "stylized.painterly_brush_stroke_normal",
		  "Painterly Brush-Stroke Normal",
		  88u,
		  24u,
		  144u,
		  "openPBRSurface.geometryNormal+coatWeight+specularRoughnessAnisotropy",
		  "ShaderNodeBsdfPrincipled.Normal+Coat Weight+Anisotropic",
		  "ORRA_UE5_STYLIZED_PAINTERLY_BRUSH",
		  -1,
		  makeParams( kCartridgePainterlyBrushStrokeNormal, kCartridgeFamilyStylizedCinemaSensor, kOpticsModeStylized,
					  kCartridgeFlagProceduralCavity, { 0.34f, 0.46f, 0.62f, 0.42f }, { 0.0f, 1.50f, 0.55f, 0.45f },
					  { 0.98f, 0.96f, 0.92f, 0.40f }, { 0.24f, 1.52f, 0.0f, 1.52f }, { 1.0f, 1.0f, 1.0f, 0.0f },
					  { 0.50f, 0.0f, 26.0f, 0.0f }, { 0.30f, 0.40f, 0.56f, 0.0f }, { 0.0f, 0.0f, 0.0f, 0.0f } ) },

		{ kCartridgeSilhouetteInkContour,
		  kCartridgeFamilyStylizedCinemaSensor,
		  "stylized.silhouette_ink_contour",
		  "Silhouette Ink Contour",
		  74u,
		  20u,
		  144u,
		  "openPBRSurface.baseColor+specularRoughness",
		  "ShaderNodeBsdfPrincipled.Base Color+Roughness",
		  "ORRA_UE5_STYLIZED_SILHOUETTE_INK",
		  -1,
		  makeParams( kCartridgeSilhouetteInkContour, kCartridgeFamilyStylizedCinemaSensor, kOpticsModeStylized,
					  kCartridgeFlagNone, { 0.72f, 0.70f, 0.66f, 0.58f }, { 0.0f, 1.46f, 0.0f, 0.0f },
					  { 1.0f, 1.0f, 1.0f, 0.0f }, { 0.50f, 1.46f, 0.0f, 1.33f }, { 1.0f, 1.0f, 1.0f, 0.0f },
					  { 0.50f, 0.0f, 16.0f, 0.0f }, { 0.05f, 0.05f, 0.05f, 0.0f }, { 0.0f, 0.0f, 0.0f, 0.0f } ) },

		{ kCartridgeThermalLwirBlackbody,
		  kCartridgeFamilyStylizedCinemaSensor,
		  "sensor.thermal_lwir_blackbody",
		  "Thermal LWIR Blackbody",
		  86u,
		  24u,
		  144u,
		  "openPBRSurface.emissionLuminance+emissionColor+specularRoughness",
		  "ShaderNodeBsdfPrincipled.Emission Strength+Emission Color+Roughness",
		  "ORRA_UE5_SENSOR_THERMAL_LWIR",
		  -1,
		  makeParams( kCartridgeThermalLwirBlackbody, kCartridgeFamilyStylizedCinemaSensor, kOpticsModeMultiSensor,
					  kCartridgeFlagNone, { 0.45f, 0.45f, 0.45f, 0.48f }, { 0.0f, 1.50f, 0.0f, 0.0f },
					  { 1.0f, 1.0f, 1.0f, 0.0f }, { 0.40f, 1.50f, 0.0f, 1.33f }, { 1.0f, 1.0f, 1.0f, 0.0f },
					  { 0.50f, 0.0f, 12.0f, 0.92f }, { 1.0f, 0.55f, 0.12f, 0.0f }, { 1.0f, 0.65f, 0.15f, 1.0f } ) },

		{ kCartridgeGen3NightVisionPhosphor,
		  kCartridgeFamilyStylizedCinemaSensor,
		  "sensor.gen3_night_vision_phosphor",
		  "Gen-3 Night Vision Phosphor",
		  84u,
		  24u,
		  144u,
		  "openPBRSurface.emissionLuminance+emissionColor+baseColor",
		  "ShaderNodeBsdfPrincipled.Emission Strength+Emission Color+Base Color",
		  "ORRA_UE5_SENSOR_GEN3_NVG",
		  -1,
		  makeParams( kCartridgeGen3NightVisionPhosphor, kCartridgeFamilyStylizedCinemaSensor, kOpticsModeMultiSensor,
					  kCartridgeFlagNone, { 0.24f, 0.62f, 0.28f, 0.52f }, { 0.0f, 1.48f, 0.0f, 0.0f },
					  { 1.0f, 1.0f, 1.0f, 0.0f }, { 0.45f, 1.48f, 0.0f, 1.33f }, { 1.0f, 1.0f, 1.0f, 0.0f },
					  { 0.50f, 0.0f, 64.0f, 0.0f }, { 0.18f, 0.98f, 0.24f, 0.0f }, { 0.18f, 0.98f, 0.24f, 4.0f } ) },

		{ kCartridgeAcousticSonarDepthPulse,
		  kCartridgeFamilyStylizedCinemaSensor,
		  "sensor.acoustic_sonar_depth_pulse",
		  "Acoustic Sonar Depth Pulse",
		  84u,
		  24u,
		  144u,
		  "openPBRSurface.emissionLuminance+emissionColor+specularRoughness",
		  "ShaderNodeBsdfPrincipled.Emission Strength+Emission Color+Roughness",
		  "ORRA_UE5_SENSOR_ACOUSTIC_SONAR",
		  -1,
		  makeParams( kCartridgeAcousticSonarDepthPulse, kCartridgeFamilyStylizedCinemaSensor, kOpticsModeMultiSensor,
					  kCartridgeFlagNone, { 0.12f, 0.48f, 0.62f, 0.36f }, { 0.0f, 1.50f, 0.0f, 0.0f },
					  { 1.0f, 1.0f, 1.0f, 0.0f }, { 0.30f, 1.50f, 0.0f, 1.33f }, { 1.0f, 1.0f, 1.0f, 0.0f },
					  { 0.50f, 0.0f, 16.0f, 0.0f }, { 0.08f, 0.72f, 0.95f, 3.8f }, { 0.08f, 0.72f, 0.95f, 1.5f } ) },

		{ kCartridgeXRayAttenuationRadiograph,
		  kCartridgeFamilyStylizedCinemaSensor,
		  "sensor.xray_attenuation_radiograph",
		  "X-Ray Attenuation Radiograph",
		  82u,
		  22u,
		  144u,
		  "openPBRSurface.transmissionWeight+emissionLuminance+geometryOpacity",
		  "ShaderNodeBsdfPrincipled.Transmission Weight+Emission Strength+Alpha",
		  "ORRA_UE5_SENSOR_XRAY_RADIOGRAPH",
		  -1,
		  makeParams( kCartridgeXRayAttenuationRadiograph, kCartridgeFamilyStylizedCinemaSensor, kOpticsModeMultiSensor,
					  kCartridgeFlagNone, { 0.75f, 0.78f, 0.82f, 0.60f }, { 0.0f, 1.20f, 0.0f, 0.0f },
					  { 1.0f, 1.0f, 1.0f, 0.0f }, { 0.60f, 1.20f, 0.0f, 1.20f }, { 1.0f, 1.0f, 1.0f, 0.0f },
					  { 0.50f, 0.0f, 10.0f, 2.4f }, { 0.80f, 0.85f, 0.90f, 0.0f }, { 0.85f, 0.90f, 0.95f, 1.0f } ) },

		{ kCartridgeNonEuclideanPortalRefraction,
		  kCartridgeFamilyStylizedCinemaSensor,
		  "cinema.non_euclidean_portal_refraction",
		  "Non-Euclidean Portal Refraction",
		  98u,
		  28u,
		  144u,
		  "openPBRSurface.transmissionWeight+thinFilmThickness+emissionLuminance",
		  "ShaderNodeBsdfPrincipled.Transmission Weight+Thin Film Thickness+Emission Strength",
		  "ORRA_UE5_CINEMA_PORTAL_REFRACTION",
		  -1,
		  makeParams( kCartridgeNonEuclideanPortalRefraction, kCartridgeFamilyStylizedCinemaSensor,
					  kOpticsModeMultiSensor, kCartridgeFlagNone, { 0.14f, 0.24f, 0.52f, 0.08f },
					  { 0.0f, 1.95f, 0.0f, 0.0f }, { 0.60f, 0.80f, 1.0f, 0.65f }, { 0.06f, 1.95f, 480.0f, 1.75f },
					  { 0.55f, 0.75f, 1.0f, 0.30f }, { 0.35f, 0.0f, 20.0f, 0.0f }, { 0.25f, 0.55f, 0.95f, 0.0f },
					  { 0.25f, 0.55f, 0.95f, 1.8f } ) },

		{ kCartridgeAnamorphicHalationFilm,
		  kCartridgeFamilyStylizedCinemaSensor,
		  "cinema.anamorphic_halation_film",
		  "Anamorphic Halation Film Emulsion",
		  96u,
		  28u,
		  144u,
		  "openPBRSurface.specularRoughnessAnisotropy+emissionColor+emissionLuminance",
		  "ShaderNodeBsdfPrincipled.Anisotropic+Emission Color+Emission Strength",
		  "ORRA_UE5_CINEMA_ANAMORPHIC_HALATION",
		  -1,
		  makeParams( kCartridgeAnamorphicHalationFilm, kCartridgeFamilyStylizedCinemaSensor, kOpticsModeMultiSensor,
					  kCartridgeFlagAnamorphicStreak, { 0.42f, 0.38f, 0.36f, 0.24f }, { 0.0f, 1.52f, 0.85f, 0.0f },
					  { 1.0f, 0.92f, 0.88f, 0.35f }, { 0.12f, 1.52f, 0.0f, 1.52f }, { 1.0f, 1.0f, 1.0f, 0.0f },
					  { 0.50f, 0.0f, 24.0f, 0.0f }, { 0.95f, 0.22f, 0.06f, 0.0f }, { 0.95f, 0.22f, 0.06f, 0.85f } ) },
	} };
	return kCatalog;
}

[[nodiscard]] inline const CanonicalCartridgeDesc* findCartridgeById( CanonicalCartridgeId id ) noexcept {
	const auto& cat = canonicalCartridgeCatalog();
	const uint32_t idx = static_cast<uint32_t>( id );
	if ( idx >= kCanonicalCartridgeCount ) {
		return nullptr;
	}
	return &cat[idx];
}

[[nodiscard]] inline const CanonicalCartridgeDesc* findCartridgeByKey( std::string_view key ) noexcept {
	const auto& cat = canonicalCartridgeCatalog();
	for ( const auto& desc : cat ) {
		if ( key == desc.uniqueKey ) {
			return &desc;
		}
	}
	return nullptr;
}

[[nodiscard]] inline std::array<CanonicalCartridgeParams, kCanonicalCartridgeCount>
buildCanonicalCartridgeGpuTable() noexcept {
	const auto& cat = canonicalCartridgeCatalog();
	std::array<CanonicalCartridgeParams, kCanonicalCartridgeCount> table{};
	for ( size_t i = 0u; i < kCanonicalCartridgeCount; ++i ) {
		table[i] = cat[i].defaultParams;
	}
	return table;
}

// Energy-conserving convex composition of any two canonical shader cartridges.
[[nodiscard]] inline CanonicalCartridgeParams composeCartridges( const CanonicalCartridgeParams& base,
																 const CanonicalCartridgeParams& overlay,
																 float blend01 ) noexcept {
	const float t = std::clamp( blend01, 0.0f, 1.0f );
	auto lerp4 = [t]( ShF4 a, ShF4 b ) noexcept -> ShF4 {
		return ShF4{ a.x + ( b.x - a.x ) * t, a.y + ( b.y - a.y ) * t, a.z + ( b.z - a.z ) * t,
					 a.w + ( b.w - a.w ) * t };
	};
	CanonicalCartridgeParams out = base;
	out.featureFlags = base.featureFlags | overlay.featureFlags;
	out.baseAlbedoAndRoughness = lerp4( base.baseAlbedoAndRoughness, overlay.baseAlbedoAndRoughness );
	out.baseAlbedoAndRoughness.w = std::clamp( out.baseAlbedoAndRoughness.w, kShLibMinRoughness, 1.0f );
	out.metalIorAnisoRot = lerp4( base.metalIorAnisoRot, overlay.metalIorAnisoRot );
	out.coatColorAndWeight = lerp4( base.coatColorAndWeight, overlay.coatColorAndWeight );
	out.coatRoughIorFilmThickIor = lerp4( base.coatRoughIorFilmThickIor, overlay.coatRoughIorFilmThickIor );
	out.coatRoughIorFilmThickIor.x = std::clamp( out.coatRoughIorFilmThickIor.x, kShLibMinRoughness, 1.0f );
	out.sheenColorAndWeight = lerp4( base.sheenColorAndWeight, overlay.sheenColorAndWeight );
	out.sheenRoughSssFreqAux = lerp4( base.sheenRoughSssFreqAux, overlay.sheenRoughSssFreqAux );
	out.sheenRoughSssFreqAux.x = std::clamp( out.sheenRoughSssFreqAux.x, 0.20f, 1.0f );
	out.secondaryTintAndParam = lerp4( base.secondaryTintAndParam, overlay.secondaryTintAndParam );
	out.complexKOrEmissiveAndGain = lerp4( base.complexKOrEmissiveAndGain, overlay.complexKOrEmissiveAndGain );
	return out;
}

// ============================================================================
// Unified Host CPU Evaluators
// ============================================================================

[[nodiscard]] inline CartridgeEvalOutput evaluateCartridgeCpu( const CanonicalCartridgeParams& params,
															   const CartridgeEvalInput& input ) noexcept {
	return evaluateCanonicalCartridgeCore( params, input );
}

[[nodiscard]] inline CartridgeWhiteFurnaceResult
evaluateCartridgeWhiteFurnaceCpu( const CanonicalCartridgeParams& params,
								  const CartridgeWhiteFurnaceQuery& query ) noexcept {
	return integrateCartridgeWhiteFurnace( params, query );
}

[[nodiscard]] inline CartridgeReciprocityResult
evaluateCartridgeReciprocityCpu( const CanonicalCartridgeParams& params,
								 const CartridgeEvalInput& input ) noexcept {
	return evaluateCartridgeReciprocity( params, input );
}

inline uint32_t evaluateCartridgeBatchCpu( std::span<const CanonicalCartridgeParams> cartridges,
										   std::span<const CartridgeEvalInput> inputs,
										   std::span<CartridgeEvalOutput> outputs ) noexcept {
	const size_t n = std::min( inputs.size(), outputs.size() );
	const uint32_t cCount = static_cast<uint32_t>( cartridges.size() );
	uint32_t invalid = 0u;
	for ( size_t i = 0u; i < n; ++i ) {
		const CartridgeEvalInput& inp = inputs[i];
		if ( inp.cartridgeIndex >= cCount ) {
			outputs[i] = CartridgeEvalOutput{};
			++invalid;
			continue;
		}
		outputs[i] = evaluateCartridgeCpu( cartridges[inp.cartridgeIndex], inp );
	}
	return invalid;
}

inline uint32_t evaluateWhiteFurnaceBatchCpu( std::span<const CanonicalCartridgeParams> cartridges,
											  std::span<const CartridgeWhiteFurnaceQuery> queries,
											  std::span<CartridgeWhiteFurnaceResult> outputs ) noexcept {
	const size_t n = std::min( queries.size(), outputs.size() );
	const uint32_t cCount = static_cast<uint32_t>( cartridges.size() );
	uint32_t invalid = 0u;
	for ( size_t i = 0u; i < n; ++i ) {
		const CartridgeWhiteFurnaceQuery& q = queries[i];
		if ( q.cartridgeIndex >= cCount ) {
			outputs[i] = CartridgeWhiteFurnaceResult{};
			++invalid;
			continue;
		}
		outputs[i] = evaluateCartridgeWhiteFurnaceCpu( cartridges[q.cartridgeIndex], q );
	}
	return invalid;
}

inline uint32_t evaluateReciprocityBatchCpu( std::span<const CanonicalCartridgeParams> cartridges,
											 std::span<const CartridgeEvalInput> inputs,
											 std::span<CartridgeReciprocityResult> outputs ) noexcept {
	const size_t n = std::min( inputs.size(), outputs.size() );
	const uint32_t cCount = static_cast<uint32_t>( cartridges.size() );
	uint32_t invalid = 0u;
	for ( size_t i = 0u; i < n; ++i ) {
		const CartridgeEvalInput& inp = inputs[i];
		if ( inp.cartridgeIndex >= cCount ) {
			outputs[i] = CartridgeReciprocityResult{};
			++invalid;
			continue;
		}
		outputs[i] = evaluateCartridgeReciprocityCpu( cartridges[inp.cartridgeIndex], inp );
	}
	return invalid;
}

// ============================================================================
// Live Metal 3.1 GPU Evaluator Engine (Objective-C++)
// ============================================================================

#ifdef __OBJC__

class OrraCanonicalShaderLibraryGpuEngine {
public:
	OrraCanonicalShaderLibraryGpuEngine() = default;

	bool initialize( id<MTLDevice> dev, id<MTLLibrary> lib, const OrraCanonicalShaderLibraryConfig& cfg,
					 uint32_t cartridgeCapOverride = 0u, uint32_t batchCapOverride = 0u,
					 std::string* errorOut = nullptr ) {
		if ( dev == nil || lib == nil ) {
			setError( errorOut, "OrraCanonicalShaderLibraryGpuEngine requires valid Metal device and library" );
			return false;
		}
		device_ = dev;
		library_ = lib;
		config_ = cfg;

		if ( !buildPipeline( @"orraCanonicalCartridgeEvalKernel", psoEval_, errorOut ) ) {
			return false;
		}
		if ( !buildPipeline( @"orraCanonicalCartridgeWhiteFurnaceKernel", psoWhiteFurnace_, errorOut ) ) {
			return false;
		}
		if ( !buildPipeline( @"orraCanonicalCartridgeReciprocityKernel", psoReciprocity_, errorOut ) ) {
			return false;
		}

		const uint32_t cCap = std::max( cartridgeCapOverride > 0u ? cartridgeCapOverride : cfg.maxActiveCartridges,
										kCanonicalCartridgeCount );
		const uint32_t bCap =
			std::max( batchCapOverride > 0u ? batchCapOverride : cfg.defaultGpuBatchCapacity, 64u );

		if ( !ensureCartridgeCapacity( cCap, errorOut ) || !ensureBatchCapacity( bCap, errorOut ) ) {
			return false;
		}
		return true;
	}

	bool ensureCartridgeCapacity( uint32_t needed, std::string* errorOut = nullptr ) {
		if ( needed <= cartridgeCap_ && cartridgeBuf_ != nil ) {
			return true;
		}
		const uint32_t newCap = std::max( needed, std::max( cartridgeCap_, kCanonicalCartridgeCount ) );
		id<MTLBuffer> buf = [device_ newBufferWithLength:sizeof( CanonicalCartridgeParams ) * size_t( newCap )
												 options:MTLResourceStorageModeShared];
		if ( buf == nil ) {
			setError( errorOut, "Failed allocating canonical cartridge parameter buffer" );
			return false;
		}
		cartridgeBuf_ = buf;
		cartridgeCap_ = newCap;
		++bufferAllocCount_;
		return true;
	}

	bool ensureBatchCapacity( uint32_t needed, std::string* errorOut = nullptr ) {
		if ( needed <= batchCap_ && evalInBuf_ != nil && evalOutBuf_ != nil && wfQueryBuf_ != nil &&
			 wfOutBuf_ != nil && recipOutBuf_ != nil ) {
			return true;
		}
		const uint32_t newCap = std::max( needed, std::max( batchCap_, 64u ) );
		const MTLResourceOptions shared = MTLResourceStorageModeShared;

		id<MTLBuffer> bIn = [device_ newBufferWithLength:sizeof( CartridgeEvalInput ) * size_t( newCap )
												 options:shared];
		id<MTLBuffer> bOut = [device_ newBufferWithLength:sizeof( CartridgeEvalOutput ) * size_t( newCap )
												  options:shared];
		id<MTLBuffer> bWfQ = [device_ newBufferWithLength:sizeof( CartridgeWhiteFurnaceQuery ) * size_t( newCap )
												  options:shared];
		id<MTLBuffer> bWfO = [device_ newBufferWithLength:sizeof( CartridgeWhiteFurnaceResult ) * size_t( newCap )
												  options:shared];
		id<MTLBuffer> bRec = [device_ newBufferWithLength:sizeof( CartridgeReciprocityResult ) * size_t( newCap )
												  options:shared];
		if ( !bIn || !bOut || !bWfQ || !bWfO || !bRec ) {
			setError( errorOut, "Failed allocating canonical shader library batch buffers" );
			return false;
		}
		evalInBuf_ = bIn;
		evalOutBuf_ = bOut;
		wfQueryBuf_ = bWfQ;
		wfOutBuf_ = bWfO;
		recipOutBuf_ = bRec;
		batchCap_ = newCap;
		++bufferAllocCount_;
		return true;
	}

	uint32_t encodeEvaluateBatchGpu( id<MTLCommandBuffer> cmd, std::span<const CanonicalCartridgeParams> cartridges,
									 std::span<const CartridgeEvalInput> inputs ) {
		const uint32_t cCount = static_cast<uint32_t>( cartridges.size() );
		const uint32_t n = static_cast<uint32_t>( inputs.size() );
		if ( n == 0u || cCount == 0u || !ensureCartridgeCapacity( cCount ) || !ensureBatchCapacity( n ) ) {
			return 0u;
		}
		std::memcpy( cartridgeBuf_.contents, cartridges.data(),
					 size_t( cCount ) * sizeof( CanonicalCartridgeParams ) );
		std::memcpy( evalInBuf_.contents, inputs.data(), size_t( n ) * sizeof( CartridgeEvalInput ) );

		CartridgeBatchUniforms u{ n, cCount, 0u, 0u };
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		enc.label = @"OrraCanonicalShaderLibrary.EvalBatch";
		[enc setComputePipelineState:psoEval_];
		[enc setBytes:&u length:sizeof( u ) atIndex:0];
		[enc setBuffer:cartridgeBuf_ offset:0 atIndex:1];
		[enc setBuffer:evalInBuf_ offset:0 atIndex:2];
		[enc setBuffer:evalOutBuf_ offset:0 atIndex:3];
		const uint32_t tg = std::max( 1u, std::min( config_.gpuThreadgroupSize,
													uint32_t( psoEval_.maxTotalThreadsPerThreadgroup ) ) );
		[enc dispatchThreads:MTLSizeMake( n, 1u, 1u ) threadsPerThreadgroup:MTLSizeMake( tg, 1u, 1u )];
		[enc endEncoding];
		return n;
	}

	uint32_t encodeWhiteFurnaceBatchGpu( id<MTLCommandBuffer> cmd,
										 std::span<const CanonicalCartridgeParams> cartridges,
										 std::span<const CartridgeWhiteFurnaceQuery> queries ) {
		const uint32_t cCount = static_cast<uint32_t>( cartridges.size() );
		const uint32_t n = static_cast<uint32_t>( queries.size() );
		if ( n == 0u || cCount == 0u || !ensureCartridgeCapacity( cCount ) || !ensureBatchCapacity( n ) ) {
			return 0u;
		}
		std::memcpy( cartridgeBuf_.contents, cartridges.data(),
					 size_t( cCount ) * sizeof( CanonicalCartridgeParams ) );
		std::memcpy( wfQueryBuf_.contents, queries.data(), size_t( n ) * sizeof( CartridgeWhiteFurnaceQuery ) );

		CartridgeBatchUniforms u{ n, cCount, 0u, 0u };
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		enc.label = @"OrraCanonicalShaderLibrary.WhiteFurnaceBatch";
		[enc setComputePipelineState:psoWhiteFurnace_];
		[enc setBytes:&u length:sizeof( u ) atIndex:0];
		[enc setBuffer:cartridgeBuf_ offset:0 atIndex:1];
		[enc setBuffer:wfQueryBuf_ offset:0 atIndex:2];
		[enc setBuffer:wfOutBuf_ offset:0 atIndex:3];
		const uint32_t tg =
			std::max( 1u, std::min( config_.gpuThreadgroupSize,
									uint32_t( psoWhiteFurnace_.maxTotalThreadsPerThreadgroup ) ) );
		[enc dispatchThreads:MTLSizeMake( n, 1u, 1u ) threadsPerThreadgroup:MTLSizeMake( tg, 1u, 1u )];
		[enc endEncoding];
		return n;
	}

	uint32_t encodeReciprocityBatchGpu( id<MTLCommandBuffer> cmd,
										std::span<const CanonicalCartridgeParams> cartridges,
										std::span<const CartridgeEvalInput> inputs ) {
		const uint32_t cCount = static_cast<uint32_t>( cartridges.size() );
		const uint32_t n = static_cast<uint32_t>( inputs.size() );
		if ( n == 0u || cCount == 0u || !ensureCartridgeCapacity( cCount ) || !ensureBatchCapacity( n ) ) {
			return 0u;
		}
		std::memcpy( cartridgeBuf_.contents, cartridges.data(),
					 size_t( cCount ) * sizeof( CanonicalCartridgeParams ) );
		std::memcpy( evalInBuf_.contents, inputs.data(), size_t( n ) * sizeof( CartridgeEvalInput ) );

		CartridgeBatchUniforms u{ n, cCount, 0u, 0u };
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		enc.label = @"OrraCanonicalShaderLibrary.ReciprocityBatch";
		[enc setComputePipelineState:psoReciprocity_];
		[enc setBytes:&u length:sizeof( u ) atIndex:0];
		[enc setBuffer:cartridgeBuf_ offset:0 atIndex:1];
		[enc setBuffer:evalInBuf_ offset:0 atIndex:2];
		[enc setBuffer:recipOutBuf_ offset:0 atIndex:3];
		const uint32_t tg =
			std::max( 1u, std::min( config_.gpuThreadgroupSize,
									uint32_t( psoReciprocity_.maxTotalThreadsPerThreadgroup ) ) );
		[enc dispatchThreads:MTLSizeMake( n, 1u, 1u ) threadsPerThreadgroup:MTLSizeMake( tg, 1u, 1u )];
		[enc endEncoding];
		return n;
	}

	// Convenience synchronous single-cartridge Metal 3.1 GPU evaluator.
	bool evaluateCartridgeGpu( id<MTLCommandQueue> queue, const CanonicalCartridgeParams& params,
							   const CartridgeEvalInput& input, CartridgeEvalOutput& outResult ) {
		if ( queue == nil ) {
			return false;
		}
		CartridgeEvalInput localIn = input;
		localIn.cartridgeIndex = 0u;
		const std::array<CanonicalCartridgeParams, 1> mats{ { params } };
		const std::array<CartridgeEvalInput, 1> ins{ { localIn } };
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		if ( encodeEvaluateBatchGpu( cmd, mats, ins ) != 1u ) {
			return false;
		}
		[cmd commit];
		[cmd waitUntilCompleted];
		if ( cmd.status != MTLCommandBufferStatusCompleted ) {
			return false;
		}
		outResult = evalOutputs( 1u )[0];
		return true;
	}

	[[nodiscard]] std::span<const CartridgeEvalOutput> evalOutputs( uint32_t count ) const noexcept {
		return std::span<const CartridgeEvalOutput>(
			static_cast<const CartridgeEvalOutput*>( evalOutBuf_.contents ), std::min( count, batchCap_ ) );
	}

	[[nodiscard]] std::span<const CartridgeWhiteFurnaceResult>
	whiteFurnaceOutputs( uint32_t count ) const noexcept {
		return std::span<const CartridgeWhiteFurnaceResult>(
			static_cast<const CartridgeWhiteFurnaceResult*>( wfOutBuf_.contents ), std::min( count, batchCap_ ) );
	}

	[[nodiscard]] std::span<const CartridgeReciprocityResult>
	reciprocityOutputs( uint32_t count ) const noexcept {
		return std::span<const CartridgeReciprocityResult>(
			static_cast<const CartridgeReciprocityResult*>( recipOutBuf_.contents ), std::min( count, batchCap_ ) );
	}

	[[nodiscard]] uint64_t bufferAllocationCount() const noexcept { return bufferAllocCount_; }

private:
	static void setError( std::string* out, const char* msg, NSError* err = nil ) {
		if ( out == nullptr ) {
			return;
		}
		*out = msg;
		if ( err != nil ) {
			*out += ": ";
			*out += err.localizedDescription.UTF8String;
		}
	}

	bool buildPipeline( NSString* fnName, __strong id<MTLComputePipelineState>& outPso, std::string* errorOut ) {
		NSError* err = nil;
		id<MTLFunction> fn = [library_ newFunctionWithName:fnName];
		if ( fn == nil ) {
			setError( errorOut, "Missing OrraCanonicalShaderLibrary Metal kernel function" );
			return false;
		}
		outPso = [device_ newComputePipelineStateWithFunction:fn error:&err];
		if ( outPso == nil ) {
			setError( errorOut, "Failed compiling OrraCanonicalShaderLibrary Metal pipeline", err );
			return false;
		}
		return true;
	}

	id<MTLDevice> device_ = nil;
	id<MTLLibrary> library_ = nil;
	OrraCanonicalShaderLibraryConfig config_{};
	id<MTLComputePipelineState> psoEval_ = nil;
	id<MTLComputePipelineState> psoWhiteFurnace_ = nil;
	id<MTLComputePipelineState> psoReciprocity_ = nil;
	id<MTLBuffer> cartridgeBuf_ = nil;
	id<MTLBuffer> evalInBuf_ = nil;
	id<MTLBuffer> evalOutBuf_ = nil;
	id<MTLBuffer> wfQueryBuf_ = nil;
	id<MTLBuffer> wfOutBuf_ = nil;
	id<MTLBuffer> recipOutBuf_ = nil;
	uint32_t cartridgeCap_ = 0u;
	uint32_t batchCap_ = 0u;
	uint64_t bufferAllocCount_ = 0u;
};

#endif // __OBJC__

} // namespace engine::shaders

#endif // ORRA_ENGINE_SHADERS_CANONICAL_SHADER_LIBRARY_HPP_INCLUDED
