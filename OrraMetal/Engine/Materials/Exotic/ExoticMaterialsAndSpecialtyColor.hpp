#pragma once

// Host C++20 Controller, Strict Mirrored Config Schema, Curated Optical Preset Catalog,
// 18-Core CPU Batch Evaluators & Optional Objective-C++ Metal 3.1 GPU Batch Engine
// for Exotic/Structural/Biological Materials, Historical Film Emulsions, and CVD Accessibility.

#include "Engine/Core/AllCoreRuntime.hpp"
#include "Engine/Core/Config.hpp"
#include "Engine/Materials/Exotic/ExoticMaterialsAndSpecialtyColor.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <span>
#include <string>
#include <string_view>
#include <thread>

#ifdef __OBJC__
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#endif

namespace engine::materials::exotic {

// ----------------------------------------------------------------------------
// Strict Boundary Enum Parsers for Mirrored Config Keys
// ----------------------------------------------------------------------------

[[nodiscard]] inline bool parseHistoricalFilmProcess( std::string_view name,
													  HistoricalFilmProcess& out ) noexcept {
	if ( name == "none" ) {
		out = kFilmProcessNone;
		return true;
	}
	if ( name == "technicolor_3strip" ) {
		out = kFilmProcessTechnicolor3Strip;
		return true;
	}
	if ( name == "kodachrome_64" ) {
		out = kFilmProcessKodachrome64;
		return true;
	}
	if ( name == "kodak_trix_400" ) {
		out = kFilmProcessKodakTriX400;
		return true;
	}
	if ( name == "kodak_aerochrome_ir" ) {
		out = kFilmProcessKodakAerochromeIr;
		return true;
	}
	if ( name == "cyanotype" ) {
		out = kFilmProcessCyanotype;
		return true;
	}
	if ( name == "autochrome" ) {
		out = kFilmProcessAutochrome;
		return true;
	}
	if ( name == "wet_plate_collodion" ) {
		out = kFilmProcessWetPlateCollodion;
		return true;
	}
	return false;
}

[[nodiscard]] inline bool parseFilmLensFilter( std::string_view name, FilmLensFilter& out ) noexcept {
	if ( name == "none" ) {
		out = kLensFilterNone;
		return true;
	}
	if ( name == "red_25" ) {
		out = kLensFilterRed25;
		return true;
	}
	if ( name == "yellow_8" ) {
		out = kLensFilterYellow8;
		return true;
	}
	if ( name == "green_11" ) {
		out = kLensFilterGreen11;
		return true;
	}
	return false;
}

[[nodiscard]] inline bool parseCvdDeficiencyType( std::string_view name, CvdDeficiencyType& out ) noexcept {
	if ( name == "none" ) {
		out = kCvdNone;
		return true;
	}
	if ( name == "protanopia" ) {
		out = kCvdProtanopia;
		return true;
	}
	if ( name == "deuteranopia" ) {
		out = kCvdDeuteranopia;
		return true;
	}
	if ( name == "tritanopia" ) {
		out = kCvdTritanopia;
		return true;
	}
	if ( name == "achromatopsia" ) {
		out = kCvdAchromatopsia;
		return true;
	}
	return false;
}

[[nodiscard]] inline bool parseCvdAccessibilityMode( std::string_view name,
													 CvdAccessibilityMode& out ) noexcept {
	if ( name == "disabled" ) {
		out = kCvdModeDisabled;
		return true;
	}
	if ( name == "simulate" ) {
		out = kCvdModeSimulate;
		return true;
	}
	if ( name == "daltonize" ) {
		out = kCvdModeDaltonize;
		return true;
	}
	if ( name == "daltonize_and_simulate" ) {
		out = kCvdModeDaltonizeAndSimulate;
		return true;
	}
	return false;
}

// ----------------------------------------------------------------------------
// Strict Fail-Loudly Mirrored Configuration
// ----------------------------------------------------------------------------

struct ExoticMaterialsAndSpecialtyColorConfig {
	bool enableExoticMaterials = false;
	bool enableHistoricalFilm = false;
	bool enableCvdAccessibility = false;
	HistoricalFilmProcess defaultFilmProcess = kFilmProcessNone;
	FilmLensFilter defaultLensFilter = kLensFilterNone;
	CvdDeficiencyType defaultCvdDeficiency = kCvdNone;
	CvdAccessibilityMode defaultCvdMode = kCvdModeDisabled;
	float defaultCvdSeverity = 0.0f;
	float defaultDaltonizationStrength = 0.85f;
	bool cvdPreserveLuminance = true;
	float cvdGamutClampMax = 1.0f;
	float whiteFurnaceEnergyLimit = 1.005f;
	uint32_t whiteFurnaceSamples = 512u;
	float defaultAmbientTempC = 25.0f;
	float defaultFilmGrainAmount = 0.35f;
	float defaultFilmGrainScale = 4.0f;
	uint32_t defaultMaterialCapacity = 64u;
	uint32_t defaultGpuBatchCapacity = 4096u;
	uint32_t gpuBatchThreadgroupSize = 256u;
	uint32_t cpuParallelChunk = 512u;

	[[nodiscard]] HistoricalFilmParams toDefaultFilmParams() const noexcept {
		HistoricalFilmParams p{};
		p.processKind = enableHistoricalFilm ? static_cast<uint32_t>( defaultFilmProcess )
											 : static_cast<uint32_t>( kFilmProcessNone );
		p.lensFilter = static_cast<uint32_t>( defaultLensFilter );
		p.enableGrain = defaultFilmGrainAmount > 0.0f ? 1u : 0u;
		p.seed = 0x19351964u;
		p.exposureContrastGrain = ExoticF4{ 0.0f, 1.0f, defaultFilmGrainAmount, defaultFilmGrainScale };
		p.dyeAndFilterParams = ExoticF4{ 1.15f, 1.0f, 0.85f, 24.0f };
		p.toeShoulderDmax = ExoticF4{ 0.35f, 0.40f, 2.8f, enableHistoricalFilm ? 1.0f : 0.0f };
		return p;
	}

	[[nodiscard]] CvdAccessibilityParams toDefaultCvdParams() const noexcept {
		CvdAccessibilityParams p{};
		p.deficiencyType = static_cast<uint32_t>( defaultCvdDeficiency );
		p.mode = enableCvdAccessibility ? static_cast<uint32_t>( defaultCvdMode )
										: static_cast<uint32_t>( kCvdModeDisabled );
		p.preserveLuminance = cvdPreserveLuminance ? 1u : 0u;
		p.pad0 = 0u;
		p.severity01 = defaultCvdSeverity;
		p.daltonizationStrength01 = defaultDaltonizationStrength;
		p.gamutClampMax = cvdGamutClampMax;
		p.pad1 = 0.0f;
		return p;
	}

	[[nodiscard]] static engine::core::ConfigResult<ExoticMaterialsAndSpecialtyColorConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		ExoticMaterialsAndSpecialtyColorConfig cfg{};
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );

		cfg.enableExoticMaterials = r.requireBool( "enable_exotic_materials" );
		cfg.enableHistoricalFilm = r.requireBool( "enable_historical_film" );
		cfg.enableCvdAccessibility = r.requireBool( "enable_cvd_accessibility" );

		const std::string filmStr = r.requireString( "default_film_process" );
		if ( !parseHistoricalFilmProcess( filmStr, cfg.defaultFilmProcess ) && r.ok() ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "default_film_process",
					"unknown historical film process identifier" );
		}

		const std::string filterStr = r.requireString( "default_lens_filter" );
		if ( !parseFilmLensFilter( filterStr, cfg.defaultLensFilter ) && r.ok() ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "default_lens_filter",
					"expected one of: none, red_25, yellow_8, green_11" );
		}

		const std::string cvdStr = r.requireString( "default_cvd_deficiency" );
		if ( !parseCvdDeficiencyType( cvdStr, cfg.defaultCvdDeficiency ) && r.ok() ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "default_cvd_deficiency",
					"expected one of: none, protanopia, deuteranopia, tritanopia, achromatopsia" );
		}

		const std::string cvdModeStr = r.requireString( "default_cvd_mode" );
		if ( !parseCvdAccessibilityMode( cvdModeStr, cfg.defaultCvdMode ) && r.ok() ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "default_cvd_mode",
					"expected one of: disabled, simulate, daltonize, daltonize_and_simulate" );
		}

		cfg.defaultCvdSeverity = r.requireFloat( "default_cvd_severity", 0.0f, 1.0f );
		cfg.defaultDaltonizationStrength = r.requireFloat( "default_daltonization_strength", 0.0f, 1.0f );
		cfg.cvdPreserveLuminance = r.requireBool( "cvd_preserve_luminance" );
		cfg.cvdGamutClampMax = r.requireFloat( "cvd_gamut_clamp_max", 1.0f, 100.0f );
		cfg.whiteFurnaceEnergyLimit = r.requireFloat( "white_furnace_energy_limit", 1.0f, 1.05f );
		cfg.whiteFurnaceSamples = r.requireUint( "white_furnace_samples", 64u, 16384u );
		cfg.defaultAmbientTempC = r.requireFloat( "default_ambient_temp_c", -40.0f, 120.0f );
		cfg.defaultFilmGrainAmount = r.requireFloat( "default_film_grain_amount", 0.0f, 1.0f );
		cfg.defaultFilmGrainScale = r.requireFloat( "default_film_grain_scale", 0.25f, 64.0f );
		cfg.defaultMaterialCapacity = r.requireUint( "default_material_capacity", 1u, 16384u );
		cfg.defaultGpuBatchCapacity = r.requireUint( "default_gpu_batch_capacity", 1u, 16777216u );
		cfg.gpuBatchThreadgroupSize = r.requireUint( "gpu_batch_threadgroup_size", 1u, 1024u );
		cfg.cpuParallelChunk = r.requireUint( "cpu_parallel_chunk", 16u, 65536u );

		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<ExoticMaterialsAndSpecialtyColorConfig>( std::move( st ).error() );
		}
		return engine::core::configOk<ExoticMaterialsAndSpecialtyColorConfig>( cfg );
	}

	[[nodiscard]] static engine::core::ConfigResult<const ExoticMaterialsAndSpecialtyColorConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<ExoticMaterialsAndSpecialtyColorConfig>(
			"Materials/Exotic/ExoticMaterialsAndSpecialtyColor" );
	}
};

// ----------------------------------------------------------------------------
// Curated Physically Calibrated Exotic Material Presets
// ----------------------------------------------------------------------------

[[nodiscard]] inline ExoticMaterialDesc makeDisabledExoticMaterialPreset() noexcept {
	ExoticMaterialDesc d{};
	d.materialKind = kExoticMaterialDisabled;
	return d;
}

// Morpho rhetenor butterfly wing: chitin lamellar ridges (~780 nm pitch, ~210 nm lamella, n=1.56).
[[nodiscard]] inline ExoticMaterialDesc makeMorphoButterflyPreset() noexcept {
	ExoticMaterialDesc d{};
	d.materialKind = kExoticDiffractionGrating;
	d.subMode = kGratingMorphoLamellae;
	d.flags = kExoticFlagThinFilmOvercoat;
	d.seed = 0x4D08F001u;
	d.baseAlbedoAndRoughness = ExoticF4{ 0.10f, 0.36f, 0.92f, 0.24f };
	d.secondaryColorAndParam = ExoticF4{ 0.04f, 0.14f, 0.65f, 0.0f };
	d.spectralOptics0 = ExoticF4{ 780.0f, 0.0f, 0.62f, 210.0f };
	d.spectralOptics1 = ExoticF4{ 1.56f, 0.0f, 0.0f, 52.0f };
	d.extraOptics = ExoticF4{ 1.0f, 0.0f, 0.0f, 0.0f };
	return d;
}

// Chrysina jewel scarab beetle: chitin photonic multilayer (~680 nm ridge, ~320 nm chitin film, n=1.58).
[[nodiscard]] inline ExoticMaterialDesc makeJewelScarabPreset() noexcept {
	ExoticMaterialDesc d{};
	d.materialKind = kExoticDiffractionGrating;
	d.subMode = kGratingScarabPhotonic;
	d.flags = kExoticFlagThinFilmOvercoat;
	d.seed = 0x5CA8AB02u;
	d.baseAlbedoAndRoughness = ExoticF4{ 0.24f, 0.78f, 0.34f, 0.16f };
	d.secondaryColorAndParam = ExoticF4{ 0.72f, 0.64f, 0.16f, 0.0f };
	d.spectralOptics0 = ExoticF4{ 680.0f, 0.35f, 0.58f, 320.0f };
	d.spectralOptics1 = ExoticF4{ 1.58f, 0.0f, 0.0f, 70.0f };
	d.extraOptics = ExoticF4{ 1.62f, 0.12f, 0.0f, 0.0f };
	return d;
}

// Optical Disc micro-grooves: CD (1600 nm track pitch) or DVD (740 nm track pitch) on aluminum.
[[nodiscard]] inline ExoticMaterialDesc makeOpticalDiscGratingPreset( bool dvdPitch = false ) noexcept {
	ExoticMaterialDesc d{};
	d.materialKind = kExoticDiffractionGrating;
	d.subMode = kGratingLinearGrooves;
	d.flags = kExoticFlagNone;
	d.seed = dvdPitch ? 0xD0D74000u : 0xCD160000u;
	d.baseAlbedoAndRoughness = ExoticF4{ 0.91f, 0.92f, 0.94f, 0.12f };
	d.secondaryColorAndParam = ExoticF4{ 0.91f, 0.92f, 0.94f, 0.0f };
	d.spectralOptics0 = ExoticF4{ dvdPitch ? 740.0f : 1600.0f, 0.0f, 0.74f, 0.0f };
	d.spectralOptics1 = ExoticF4{ 1.55f, 0.0f, 0.0f, 80.0f };
	d.extraOptics = ExoticF4{ 1.37f, 7.60f, 0.0f, 0.0f };
	return d;
}

// Precious Opal: 3D close-packed silica nanospheres (d=225 nm, n_eff=1.45 Bragg play-of-color).
[[nodiscard]] inline ExoticMaterialDesc makePreciousOpalPreset() noexcept {
	ExoticMaterialDesc d{};
	d.materialKind = kExoticDiffractionGrating;
	d.subMode = kGratingOpalBragg;
	d.flags = kExoticFlagNone;
	d.seed = 0x0FA1B8A6u;
	d.baseAlbedoAndRoughness = ExoticF4{ 0.78f, 0.80f, 0.82f, 0.18f };
	d.secondaryColorAndParam = ExoticF4{ 0.25f, 0.85f, 0.75f, 0.0f };
	d.spectralOptics0 = ExoticF4{ 225.0f, 0.0f, 0.72f, 0.0f };
	d.spectralOptics1 = ExoticF4{ 1.45f, 0.0f, 0.0f, 90.0f };
	return d;
}

// Cholesteric Liquid Crystal / Thermochromic Film: shifts Red (~22 C) -> Green (~28 C) -> Blue (~35 C).
[[nodiscard]] inline ExoticMaterialDesc makeThermochromicCholestericPreset( bool dualHanded = true ) noexcept {
	ExoticMaterialDesc d{};
	d.materialKind = kExoticCholestericThermochromic;
	d.subMode = 0u;
	d.flags = dualHanded ? kExoticFlagDualHandedCholesteric : kExoticFlagNone;
	d.seed = 0xC1C73800u;
	d.baseAlbedoAndRoughness = ExoticF4{ 0.04f, 0.04f, 0.05f, 0.16f };
	d.secondaryColorAndParam = ExoticF4{ 0.12f, 0.78f, 0.45f, 0.12f };
	d.spectralOptics0 = ExoticF4{ 355.0f, 28.0f, 0.028f, 0.15f };
	d.spectralOptics1 = ExoticF4{ 1.54f, 20.0f, 38.0f, 64.0f };
	return d;
}

// Pearlescent / Metallic Car-Paint: clearcoat (n=1.50) + mica thin-film flop + stochastic micro-flake glints.
[[nodiscard]] inline ExoticMaterialDesc makePearlescentCarPaintPreset() noexcept {
	ExoticMaterialDesc d{};
	d.materialKind = kExoticPearlescentCarPaint;
	d.subMode = 0u;
	d.flags = kExoticFlagThinFilmOvercoat | kExoticFlagEnableFlakeGlints;
	d.seed = 0xCA8FA1A7u;
	d.baseAlbedoAndRoughness = ExoticF4{ 0.08f, 0.22f, 0.72f, 0.28f };
	d.secondaryColorAndParam = ExoticF4{ 0.56f, 0.12f, 0.68f, 0.04f };
	d.spectralOptics0 = ExoticF4{ 1.50f, 0.04f, 24.0f, 0.35f };
	d.spectralOptics1 = ExoticF4{ 0.14f, 0.18f, 340.0f, 2.2f };
	d.absorptionSigmaAndDepth = ExoticF4{ 18.0f, 12.0f, 6.0f, 0.00005f };
	return d;
}

// High-index Barium Titanate Glass-Bead Retroreflector (road markings / safety signage, n=1.92).
[[nodiscard]] inline ExoticMaterialDesc makeGlassBeadRetroreflectorPreset() noexcept {
	ExoticMaterialDesc d{};
	d.materialKind = kExoticRetroreflective;
	d.subMode = kRetroGlassBead;
	d.flags = kExoticFlagNone;
	d.seed = 0xBEAD1920u;
	d.baseAlbedoAndRoughness = ExoticF4{ 0.72f, 0.64f, 0.10f, 0.32f };
	d.secondaryColorAndParam = ExoticF4{ 0.96f, 0.88f, 0.22f, 0.12f };
	d.spectralOptics0 = ExoticF4{ 0.085f, 0.86f, 1.92f, 0.15f };
	d.spectralOptics1 = ExoticF4{ 1.1f, 0.14f, 0.82f, 0.0f };
	return d;
}

// Micro-Prismatic Corner-Cube Retroreflector (tight ~2.5 deg backscatter cone, highway cat's-eyes / vests).
[[nodiscard]] inline ExoticMaterialDesc makeCornerCubeRetroreflectorPreset() noexcept {
	ExoticMaterialDesc d{};
	d.materialKind = kExoticRetroreflective;
	d.subMode = kRetroCornerCube;
	d.flags = kExoticFlagNone;
	d.seed = 0xC08AE8C3u;
	d.baseAlbedoAndRoughness = ExoticF4{ 0.65f, 0.08f, 0.08f, 0.20f };
	d.secondaryColorAndParam = ExoticF4{ 0.96f, 0.24f, 0.20f, 0.08f };
	d.spectralOptics0 = ExoticF4{ 0.045f, 0.90f, 1.52f, 0.12f };
	d.spectralOptics1 = ExoticF4{ 1.8f, 0.08f, 0.88f, 0.0f };
	return d;
}

// UV/Blue Stokes-Shifted Fluorescent Mineral (365 nm UV -> 528 nm vivid green emission).
[[nodiscard]] inline ExoticMaterialDesc makeUvFluorescentMineralPreset() noexcept {
	ExoticMaterialDesc d{};
	d.materialKind = kExoticLuminescent;
	d.subMode = kLumFluorescence;
	d.flags = kExoticFlagNone;
	d.seed = 0xF1003650u;
	d.baseAlbedoAndRoughness = ExoticF4{ 0.32f, 0.42f, 0.18f, 0.42f };
	d.secondaryColorAndParam = ExoticF4{ 0.20f, 0.98f, 0.35f, 0.0f };
	d.spectralOptics0 = ExoticF4{ 365.0f, 528.0f, 0.82f, 1.0f };
	d.spectralOptics1 = ExoticF4{ 1.0f, 1.0f, 22.0f, 0.25f };
	d.emissionColorAndGain = ExoticF4{ 0.0f, 0.0f, 0.0f, 2.4f };
	d.extraOptics = ExoticF4{ 1.54f, 0.0f, 0.95f, 0.35f };
	return d;
}

// Strontium Aluminate Phosphorescent Pigment (bi-exponential afterglow decay, 520 nm cyan-green).
[[nodiscard]] inline ExoticMaterialDesc makeStrontiumAluminatePhosphorPreset() noexcept {
	ExoticMaterialDesc d{};
	d.materialKind = kExoticLuminescent;
	d.subMode = kLumPhosphorescence;
	d.flags = kExoticFlagNone;
	d.seed = 0x58A12040u;
	d.baseAlbedoAndRoughness = ExoticF4{ 0.72f, 0.80f, 0.68f, 0.38f };
	d.secondaryColorAndParam = ExoticF4{ 0.15f, 0.95f, 0.58f, 0.0f };
	d.spectralOptics0 = ExoticF4{ 405.0f, 520.0f, 0.88f, 18.0f };
	d.spectralOptics1 = ExoticF4{ 180.0f, 0.65f, 22.0f, 0.25f };
	d.emissionColorAndGain = ExoticF4{ 0.0f, 0.0f, 0.0f, 2.0f };
	d.extraOptics = ExoticF4{ 1.52f, 0.0f, 0.85f, 0.50f };
	return d;
}

// Enzymatic Luciferin-Luciferase Bioluminescence (480 nm marine cyan, Michaelis-Menten kinetics).
[[nodiscard]] inline ExoticMaterialDesc makeLuciferinBioluminescentPreset() noexcept {
	ExoticMaterialDesc d{};
	d.materialKind = kExoticLuminescent;
	d.subMode = kLumBioluminescence;
	d.flags = kExoticFlagNone;
	d.seed = 0xB1010480u;
	d.baseAlbedoAndRoughness = ExoticF4{ 0.12f, 0.26f, 0.32f, 0.30f };
	d.secondaryColorAndParam = ExoticF4{ 0.08f, 0.82f, 1.00f, 0.0f };
	d.spectralOptics0 = ExoticF4{ 400.0f, 480.0f, 0.85f, 1.0f };
	d.spectralOptics1 = ExoticF4{ 1.0f, 1.0f, 22.0f, 0.25f };
	d.emissionColorAndGain = ExoticF4{ 0.0f, 0.0f, 0.0f, 3.0f };
	d.extraOptics = ExoticF4{ 1.40f, 0.0f, 0.0f, 0.0f };
	return d;
}

// Diamond: n_D = 2.417, Abbe V_d = 55.3, extreme brilliance & Cauchy spectral fire.
[[nodiscard]] inline ExoticMaterialDesc makeDiamondGemstonePreset() noexcept {
	ExoticMaterialDesc d{};
	d.materialKind = kExoticGemstone;
	d.subMode = 0u;
	d.flags = kExoticFlagNone;
	d.seed = 0xD1A24170u;
	d.baseAlbedoAndRoughness = ExoticF4{ 0.98f, 0.98f, 0.99f, 0.04f };
	d.secondaryColorAndParam = ExoticF4{ 1.0f, 1.0f, 1.0f, 0.0f };
	d.spectralOptics0 = ExoticF4{ 2.417f, 55.3f, 0.008f, 5.5f };
	d.spectralOptics1 = ExoticF4{ 1.0f, 0.04f, 0.14f, 0.0f };
	d.absorptionSigmaAndDepth = ExoticF4{ 1.5f, 1.5f, 1.8f, 0.008f };
	return d;
}

// Emerald (Beryl): n_D = 1.576, Abbe V_d = 57.0, Cr3+/V3+ Beer-Lambert green transmission.
[[nodiscard]] inline ExoticMaterialDesc makeEmeraldGemstonePreset() noexcept {
	ExoticMaterialDesc d{};
	d.materialKind = kExoticGemstone;
	d.subMode = 1u;
	d.flags = kExoticFlagNone;
	d.seed = 0xE3E15760u;
	d.baseAlbedoAndRoughness = ExoticF4{ 0.12f, 0.78f, 0.36f, 0.06f };
	d.secondaryColorAndParam = ExoticF4{ 0.12f, 0.78f, 0.36f, 0.0f };
	d.spectralOptics0 = ExoticF4{ 1.576f, 57.0f, 0.007f, 3.8f };
	d.spectralOptics1 = ExoticF4{ 1.0f, 0.06f, 0.18f, 0.0f };
	d.absorptionSigmaAndDepth = ExoticF4{ 280.0f, 26.0f, 195.0f, 0.007f };
	return d;
}

// Ruby (Corundum): n_D = 1.770, Abbe V_d = 72.2, Cr3+ crimson absorption + 694.3 nm UV fluorescence.
[[nodiscard]] inline ExoticMaterialDesc makeRubyGemstonePreset() noexcept {
	ExoticMaterialDesc d{};
	d.materialKind = kExoticGemstone;
	d.subMode = 2u;
	d.flags = kExoticFlagNone;
	d.seed = 0x80B17700u;
	d.baseAlbedoAndRoughness = ExoticF4{ 0.84f, 0.08f, 0.16f, 0.05f };
	d.secondaryColorAndParam = ExoticF4{ 0.84f, 0.08f, 0.16f, 0.0f };
	d.spectralOptics0 = ExoticF4{ 1.770f, 72.2f, 0.007f, 4.0f };
	d.spectralOptics1 = ExoticF4{ 1.0f, 0.05f, 0.16f, 0.45f };
	d.absorptionSigmaAndDepth = ExoticF4{ 24.0f, 340.0f, 290.0f, 0.007f };
	return d;
}

// Sapphire (Corundum): n_D = 1.770, Abbe V_d = 72.2, Fe/Ti charge-transfer deep royal blue.
[[nodiscard]] inline ExoticMaterialDesc makeSapphireGemstonePreset() noexcept {
	ExoticMaterialDesc d{};
	d.materialKind = kExoticGemstone;
	d.subMode = 3u;
	d.flags = kExoticFlagNone;
	d.seed = 0x5AF17700u;
	d.baseAlbedoAndRoughness = ExoticF4{ 0.10f, 0.24f, 0.86f, 0.05f };
	d.secondaryColorAndParam = ExoticF4{ 0.10f, 0.24f, 0.86f, 0.0f };
	d.spectralOptics0 = ExoticF4{ 1.770f, 72.2f, 0.007f, 4.0f };
	d.spectralOptics1 = ExoticF4{ 1.0f, 0.05f, 0.16f, 0.0f };
	d.absorptionSigmaAndDepth = ExoticF4{ 320.0f, 165.0f, 22.0f, 0.007f };
	return d;
}

// Anisotropic Upright-Fiber Velvet (Estevez-Kulla Charlie grazing sheen).
[[nodiscard]] inline ExoticMaterialDesc makeAnisotropicVelvetPreset() noexcept {
	ExoticMaterialDesc d{};
	d.materialKind = kExoticAnisotropicAndHolographic;
	d.subMode = kAnisoVelvet;
	d.flags = kExoticFlagNone;
	d.seed = 0x0E10E701u;
	d.baseAlbedoAndRoughness = ExoticF4{ 0.26f, 0.03f, 0.06f, 0.85f };
	d.secondaryColorAndParam = ExoticF4{ 0.88f, 0.36f, 0.42f, 0.0f };
	d.spectralOptics0 = ExoticF4{ 0.0f, 0.92f, 1000.0f, 0.0f };
	d.spectralOptics1 = ExoticF4{ 0.0f, 0.04f, 0.28f, 1.0f };
	return d;
}

// Shot-Silk Anisotropic Weave (golden warp + teal weft, strong directional highlight stretch).
[[nodiscard]] inline ExoticMaterialDesc makeAnisotropicSilkPreset() noexcept {
	ExoticMaterialDesc d{};
	d.materialKind = kExoticAnisotropicAndHolographic;
	d.subMode = kAnisoSilk;
	d.flags = kExoticFlagNone;
	d.seed = 0x511C0002u;
	d.baseAlbedoAndRoughness = ExoticF4{ 0.80f, 0.60f, 0.22f, 0.30f };
	d.secondaryColorAndParam = ExoticF4{ 0.14f, 0.48f, 0.56f, 0.72f };
	d.spectralOptics0 = ExoticF4{ 0.0f, 0.85f, 1000.0f, 0.0f };
	d.spectralOptics1 = ExoticF4{ 0.0f, 0.045f, 0.35f, 1.0f };
	return d;
}

// Brushed Anisotropic Metal (linearly brushed titanium/steel, anisotropy = 0.80).
[[nodiscard]] inline ExoticMaterialDesc makeBrushedMetalPreset() noexcept {
	ExoticMaterialDesc d{};
	d.materialKind = kExoticAnisotropicAndHolographic;
	d.subMode = kAnisoBrushedMetal;
	d.flags = kExoticFlagNone;
	d.seed = 0xB8054E03u;
	d.baseAlbedoAndRoughness = ExoticF4{ 0.76f, 0.77f, 0.80f, 0.34f };
	d.secondaryColorAndParam = ExoticF4{ 0.76f, 0.77f, 0.80f, 0.80f };
	d.spectralOptics0 = ExoticF4{ 0.0f, 1.0f, 1000.0f, 0.0f };
	d.spectralOptics1 = ExoticF4{ 1.0f, 0.04f, 0.34f, 1.0f };
	return d;
}

// Embossed Holographic Foil (multi-domain spatial grating patches + thin-film metallic overcoat).
[[nodiscard]] inline ExoticMaterialDesc makeHolographicFoilPreset() noexcept {
	ExoticMaterialDesc d{};
	d.materialKind = kExoticAnisotropicAndHolographic;
	d.subMode = kAnisoHolographicFoil;
	d.flags = kExoticFlagThinFilmOvercoat;
	d.seed = 0x4010F014u;
	d.baseAlbedoAndRoughness = ExoticF4{ 0.92f, 0.93f, 0.95f, 0.14f };
	d.secondaryColorAndParam = ExoticF4{ 0.92f, 0.93f, 0.95f, 0.0f };
	d.spectralOptics0 = ExoticF4{ 0.0f, 0.75f, 1100.0f, 240.0f };
	d.spectralOptics1 = ExoticF4{ 1.0f, 0.04f, 0.14f, 4.0f };
	d.extraOptics = ExoticF4{ 1.37f, 7.60f, 0.0f, 0.0f };
	return d;
}

inline constexpr size_t kCanonicalExoticPresetCount = 20u;

[[nodiscard]] inline std::array<ExoticMaterialDesc, kCanonicalExoticPresetCount>
buildCanonicalExoticMaterialCatalog() noexcept {
	return { {
		makeMorphoButterflyPreset(),
		makeJewelScarabPreset(),
		makeOpticalDiscGratingPreset( false ),
		makeOpticalDiscGratingPreset( true ),
		makePreciousOpalPreset(),
		makeThermochromicCholestericPreset( true ),
		makePearlescentCarPaintPreset(),
		makeGlassBeadRetroreflectorPreset(),
		makeCornerCubeRetroreflectorPreset(),
		makeUvFluorescentMineralPreset(),
		makeStrontiumAluminatePhosphorPreset(),
		makeLuciferinBioluminescentPreset(),
		makeDiamondGemstonePreset(),
		makeEmeraldGemstonePreset(),
		makeRubyGemstonePreset(),
		makeSapphireGemstonePreset(),
		makeAnisotropicVelvetPreset(),
		makeAnisotropicSilkPreset(),
		makeBrushedMetalPreset(),
		makeHolographicFoilPreset(),
	} };
}

// ----------------------------------------------------------------------------
// Historical Film Emulsion & CVD Accessibility Preset Builders
// ----------------------------------------------------------------------------

[[nodiscard]] inline HistoricalFilmParams makeDisabledFilmParams() noexcept {
	HistoricalFilmParams p{};
	p.processKind = kFilmProcessNone;
	p.toeShoulderDmax = ExoticF4{ 0.35f, 0.40f, 2.8f, 0.0f };
	return p;
}

[[nodiscard]] inline HistoricalFilmParams makeTechnicolor3StripParams() noexcept {
	HistoricalFilmParams p{};
	p.processKind = kFilmProcessTechnicolor3Strip;
	p.lensFilter = kLensFilterNone;
	p.enableGrain = 0u;
	p.seed = 0x19397EC4u;
	p.exposureContrastGrain = ExoticF4{ 0.10f, 1.08f, 0.12f, 4.0f };
	p.dyeAndFilterParams = ExoticF4{ 1.24f, 0.0f, 0.0f, 1.0f };
	p.toeShoulderDmax = ExoticF4{ 0.28f, 0.45f, 3.0f, 1.0f };
	return p;
}

[[nodiscard]] inline HistoricalFilmParams makeKodachrome64Params() noexcept {
	HistoricalFilmParams p{};
	p.processKind = kFilmProcessKodachrome64;
	p.lensFilter = kLensFilterNone;
	p.enableGrain = 0u;
	p.seed = 0x1974C064u;
	p.exposureContrastGrain = ExoticF4{ 0.0f, 1.12f, 0.08f, 6.0f };
	p.dyeAndFilterParams = ExoticF4{ 1.18f, 0.0f, 0.0f, 1.0f };
	p.toeShoulderDmax = ExoticF4{ 0.22f, 0.38f, 3.4f, 1.0f };
	return p;
}

[[nodiscard]] inline HistoricalFilmParams makeKodakTriX400Params( FilmLensFilter filter = kLensFilterNone,
																  bool enableGrain = true,
																  float grainAmount = 0.45f ) noexcept {
	HistoricalFilmParams p{};
	p.processKind = kFilmProcessKodakTriX400;
	p.lensFilter = static_cast<uint32_t>( filter );
	p.enableGrain = enableGrain ? 1u : 0u;
	p.seed = 0x19547814u;
	p.exposureContrastGrain = ExoticF4{ 0.0f, 1.05f, grainAmount, 4.0f };
	p.dyeAndFilterParams = ExoticF4{ 1.0f, 0.0f, 0.0f, 1.0f };
	p.toeShoulderDmax = ExoticF4{ 0.35f, 0.50f, 2.6f, 1.0f };
	return p;
}

[[nodiscard]] inline HistoricalFilmParams makeKodakAerochromeIrParams( float yellowFilter01 = 1.0f ) noexcept {
	HistoricalFilmParams p{};
	p.processKind = kFilmProcessKodakAerochromeIr;
	p.lensFilter = kLensFilterYellow8;
	p.enableGrain = 0u;
	p.seed = 0x1443AE80u;
	p.exposureContrastGrain = ExoticF4{ 0.05f, 0.92f, 0.14f, 4.0f };
	p.dyeAndFilterParams = ExoticF4{ 1.15f, yellowFilter01, 0.0f, 1.0f };
	p.toeShoulderDmax = ExoticF4{ 0.25f, 0.40f, 3.1f, 1.0f };
	return p;
}

[[nodiscard]] inline HistoricalFilmParams makeCyanotypeParams( float paperTone01 = 0.90f ) noexcept {
	HistoricalFilmParams p{};
	p.processKind = kFilmProcessCyanotype;
	p.lensFilter = kLensFilterNone;
	p.enableGrain = 0u;
	p.seed = 0x1842C9A4u;
	p.exposureContrastGrain = ExoticF4{ 0.0f, 1.05f, 0.08f, 2.0f };
	p.dyeAndFilterParams = ExoticF4{ 1.0f, 0.0f, paperTone01, 1.0f };
	p.toeShoulderDmax = ExoticF4{ 0.30f, 0.35f, 2.5f, 1.0f };
	return p;
}

[[nodiscard]] inline HistoricalFilmParams makeAutochromeParams( float grainAmount = 0.35f,
																float mosaicFreq = 32.0f ) noexcept {
	HistoricalFilmParams p{};
	p.processKind = kFilmProcessAutochrome;
	p.lensFilter = kLensFilterNone;
	p.enableGrain = grainAmount > 0.0f ? 1u : 0u;
	p.seed = 0x1907A070u;
	p.exposureContrastGrain = ExoticF4{ 0.0f, 0.96f, grainAmount, 4.0f };
	p.dyeAndFilterParams = ExoticF4{ 0.95f, 0.0f, 0.80f, mosaicFreq };
	p.toeShoulderDmax = ExoticF4{ 0.42f, 0.48f, 2.3f, 1.0f };
	return p;
}

[[nodiscard]] inline HistoricalFilmParams makeWetPlateCollodionParams( float paperTone01 = 0.85f ) noexcept {
	HistoricalFilmParams p{};
	p.processKind = kFilmProcessWetPlateCollodion;
	p.lensFilter = kLensFilterNone;
	p.enableGrain = 1u;
	p.seed = 0x1851C011u;
	p.exposureContrastGrain = ExoticF4{ 0.0f, 1.15f, 0.25f, 3.0f };
	p.dyeAndFilterParams = ExoticF4{ 1.0f, 0.0f, paperTone01, 1.0f };
	p.toeShoulderDmax = ExoticF4{ 0.26f, 0.42f, 2.9f, 1.0f };
	return p;
}

[[nodiscard]] inline CvdAccessibilityParams
makeCvdAccessibilityParams( CvdDeficiencyType type, CvdAccessibilityMode mode, float severity01 = 1.0f,
							float daltonizationStrength01 = 0.90f, bool preserveLuminance = false,
							float gamutClampMax = 1.0f ) noexcept {
	CvdAccessibilityParams p{};
	p.deficiencyType = static_cast<uint32_t>( type );
	p.mode = static_cast<uint32_t>( mode );
	p.preserveLuminance = preserveLuminance ? 1u : 0u;
	p.pad0 = 0u;
	p.severity01 = severity01;
	p.daltonizationStrength01 = daltonizationStrength01;
	p.gamutClampMax = gamutClampMax;
	p.pad1 = 0.0f;
	return p;
}

// ----------------------------------------------------------------------------
// Zero-Allocation 18-Core CPU Batch Evaluators
// ----------------------------------------------------------------------------

inline uint32_t evaluateExoticMaterialBatchCpu( std::span<const ExoticMaterialDesc> materials,
												std::span<const ExoticMaterialSampleInput> inputs,
												std::span<ExoticMaterialEval> outputs,
												const ExoticMaterialsAndSpecialtyColorConfig& cfg,
												uint32_t requestedThreads = 0u ) {
	const size_t n = std::min( inputs.size(), outputs.size() );
	if ( n == 0u ) {
		return 0u;
	}
	const uint32_t matCount = static_cast<uint32_t>( materials.size() );
	const size_t minChunk = std::max<size_t>( 16u, cfg.cpuParallelChunk );
	std::atomic<uint32_t> invalidCount{ 0u };

	auto evalRange = [&]( size_t start, size_t end, uint32_t ) noexcept {
		uint32_t localInvalid = 0u;
		for ( size_t i = start; i < end; ++i ) {
			const ExoticMaterialSampleInput& sample = inputs[i];
			if ( sample.materialIndex >= matCount ) {
				ExoticMaterialEval inv{};
				outputs[i] = inv;
				++localInvalid;
				continue;
			}
			outputs[i] = evaluateExoticMaterial( materials[sample.materialIndex], sample );
		}
		if ( localInvalid > 0u ) {
			invalidCount.fetch_add( localInvalid, std::memory_order_relaxed );
		}
	};

	if ( requestedThreads == 1u || n < minChunk * 2u ) {
		evalRange( 0u, n, 0u );
		return invalidCount.load( std::memory_order_relaxed );
	}
	engine::core::allCoreTeam().parallelForRangesDynamic( n, minChunk, evalRange, requestedThreads );
	return invalidCount.load( std::memory_order_relaxed );
}

inline uint32_t evaluateWhiteFurnaceBatchCpu( std::span<const ExoticMaterialDesc> materials,
											  std::span<const ExoticWhiteFurnaceQuery> queries,
											  std::span<ExoticWhiteFurnaceResult> outputs,
											  const ExoticMaterialsAndSpecialtyColorConfig& cfg,
											  uint32_t requestedThreads = 0u ) {
	const size_t n = std::min( queries.size(), outputs.size() );
	if ( n == 0u ) {
		return 0u;
	}
	const uint32_t matCount = static_cast<uint32_t>( materials.size() );
	std::atomic<uint32_t> invalidCount{ 0u };

	auto evalRange = [&]( size_t start, size_t end, uint32_t ) noexcept {
		uint32_t localInvalid = 0u;
		for ( size_t i = start; i < end; ++i ) {
			const ExoticWhiteFurnaceQuery& q = queries[i];
			if ( q.materialIndex >= matCount ) {
				ExoticWhiteFurnaceResult inv{};
				inv.stats = ExoticF4{ 0.0f, q.cosThetaV, 0.0f, 1.0f };
				outputs[i] = inv;
				++localInvalid;
				continue;
			}
			outputs[i] = integrateExoticWhiteFurnace( materials[q.materialIndex], q );
		}
		if ( localInvalid > 0u ) {
			invalidCount.fetch_add( localInvalid, std::memory_order_relaxed );
		}
	};

	const size_t minChunk = std::max<size_t>( 4u, cfg.cpuParallelChunk / 64u );
	if ( requestedThreads == 1u || n < minChunk * 2u ) {
		evalRange( 0u, n, 0u );
		return invalidCount.load( std::memory_order_relaxed );
	}
	engine::core::allCoreTeam().parallelForRangesDynamic( n, minChunk, evalRange, requestedThreads );
	return invalidCount.load( std::memory_order_relaxed );
}

inline void evaluateHistoricalFilmBatchCpu( const HistoricalFilmParams& params,
											std::span<const FilmSampleInput> inputs,
											std::span<FilmSampleOutput> outputs,
											const ExoticMaterialsAndSpecialtyColorConfig& cfg,
											uint32_t requestedThreads = 0u ) {
	const size_t n = std::min( inputs.size(), outputs.size() );
	if ( n == 0u ) {
		return;
	}
	const size_t minChunk = std::max<size_t>( 16u, cfg.cpuParallelChunk );
	auto evalRange = [&]( size_t start, size_t end, uint32_t ) noexcept {
		for ( size_t i = start; i < end; ++i ) {
			outputs[i] = evaluateHistoricalFilmProcess( params, inputs[i] );
		}
	};
	if ( requestedThreads == 1u || n < minChunk * 2u ) {
		evalRange( 0u, n, 0u );
		return;
	}
	engine::core::allCoreTeam().parallelForRangesDynamic( n, minChunk, evalRange, requestedThreads );
}

inline void evaluateCvdAccessibilityBatchCpu( const CvdAccessibilityParams& params,
											  std::span<const ExoticF4> inColors,
											  std::span<CvdSampleOutput> outputs,
											  const ExoticMaterialsAndSpecialtyColorConfig& cfg,
											  uint32_t requestedThreads = 0u ) {
	const size_t n = std::min( inColors.size(), outputs.size() );
	if ( n == 0u ) {
		return;
	}
	const size_t minChunk = std::max<size_t>( 16u, cfg.cpuParallelChunk );
	auto evalRange = [&]( size_t start, size_t end, uint32_t ) noexcept {
		for ( size_t i = start; i < end; ++i ) {
			const ExoticF4 c = inColors[i];
			outputs[i] = evaluateCvdAccessibility( params, ExoticF3{ c.x, c.y, c.z } );
		}
	};
	if ( requestedThreads == 1u || n < minChunk * 2u ) {
		evalRange( 0u, n, 0u );
		return;
	}
	engine::core::allCoreTeam().parallelForRangesDynamic( n, minChunk, evalRange, requestedThreads );
}

#ifdef __OBJC__

// ----------------------------------------------------------------------------
// Zero-Steady-State-Allocation Metal 3.1 GPU Batch Engine
// ----------------------------------------------------------------------------

class ExoticMaterialsGpuEngine {
	static constexpr uint32_t kMaxInFlightFrames = 3u;
	static constexpr uint32_t kMaxConfiguredMaterialCapacity = 16384u;
	static constexpr uint32_t kMaxConfiguredGpuBatchCapacity = 16777216u;

	struct RingCursor {
		uint32_t nextSlot = 0u;
		uint32_t lastEncodedSlot = 0u;
		std::array<uint64_t, kMaxInFlightFrames> slotReadyTicket{};
		std::array<const void*, kMaxInFlightFrames> slotCmdPtr{};
	};

public:
	ExoticMaterialsGpuEngine() = default;

	bool initialize( id<MTLDevice> dev, id<MTLLibrary> lib, const ExoticMaterialsAndSpecialtyColorConfig& cfg,
					 uint32_t initialMaterialCapacityOverride = 0u, uint32_t initialBatchCapacityOverride = 0u,
					 std::string* errorOut = nullptr ) {
		if ( dev == nil || lib == nil ) {
			setError( errorOut, "ExoticMaterialsGpuEngine requires valid Metal device and library" );
			return false;
		}
		device_ = dev;
		library_ = lib;
		config_ = cfg;

		if ( !buildPipeline( @"exoticMaterialBrdfBatchKernel", psoBrdf_, errorOut ) ) {
			return false;
		}
		if ( !buildPipeline( @"exoticMaterialWhiteFurnaceKernel", psoWhiteFurnace_, errorOut ) ) {
			return false;
		}
		if ( !buildPipeline( @"historicalFilmEmulsionBatchKernel", psoFilm_, errorOut ) ) {
			return false;
		}
		if ( !buildPipeline( @"cvdAccessibilityBatchKernel", psoCvd_, errorOut ) ) {
			return false;
		}

		const uint32_t matReq =
			initialMaterialCapacityOverride > 0u ? initialMaterialCapacityOverride : cfg.defaultMaterialCapacity;
		const uint32_t batchReq =
			initialBatchCapacityOverride > 0u ? initialBatchCapacityOverride : cfg.defaultGpuBatchCapacity;
		if ( matReq == 0u || matReq > kMaxConfiguredMaterialCapacity ) {
			setError( errorOut,
					  "ExoticMaterialsGpuEngine material capacity exceeds configured schema ceiling" );
			return false;
		}
		if ( batchReq == 0u || batchReq > kMaxConfiguredGpuBatchCapacity ) {
			setError( errorOut,
					  "ExoticMaterialsGpuEngine GPU batch capacity exceeds configured schema ceiling" );
			return false;
		}

		completionEvent_ = [device_ newSharedEvent];
		if ( completionEvent_ == nil ) {
			setError( errorOut, "Failed creating ExoticMaterialsGpuEngine MTLSharedEvent" );
			return false;
		}
		completionEvent_.signaledValue = 0ull;
		nextTicket_ = 0ull;
		matRing_ = RingCursor{};
		brdfRing_ = RingCursor{};
		wfRing_ = RingCursor{};
		filmRing_ = RingCursor{};
		cvdRing_ = RingCursor{};
		matBufs_.fill( nil );
		sampleInBufs_.fill( nil );
		evalOutBufs_.fill( nil );
		wfQueryBufs_.fill( nil );
		wfOutBufs_.fill( nil );
		filmInBufs_.fill( nil );
		filmOutBufs_.fill( nil );
		cvdInBufs_.fill( nil );
		cvdOutBufs_.fill( nil );
		materialCap_ = 0u;
		batchCap_ = 0u;
		maxMaterialCeiling_ = matReq;
		maxBatchCeiling_ = batchReq;

		if ( !ensureMaterialCapacity( matReq, errorOut ) ) {
			return false;
		}
		if ( !ensureBatchCapacity( batchReq, errorOut ) ) {
			return false;
		}
		return true;
	}

	bool ensureMaterialCapacity( uint32_t needed, std::string* errorOut = nullptr ) {
		if ( needed == 0u || needed > maxMaterialCeiling_ ) {
			setError( errorOut, "ExoticMaterialsGpuEngine material count exceeds configured ceiling" );
			return false;
		}
		if ( needed <= materialCap_ && matBufs_[0] != nil ) {
			return true;
		}
		const uint32_t newCap = std::min( std::max( needed, std::max( materialCap_, 1u ) ), maxMaterialCeiling_ );
		std::array<id<MTLBuffer>, kMaxInFlightFrames> newMats{};
		for ( uint32_t s = 0u; s < kMaxInFlightFrames; ++s ) {
			newMats[s] = [device_ newBufferWithLength:sizeof( ExoticMaterialDesc ) * size_t( newCap )
											  options:MTLResourceStorageModeShared];
			if ( !newMats[s] ) {
				setError( errorOut, "Failed allocating ExoticMaterialsGpuEngine material buffer" );
				return false;
			}
		}
		matBufs_ = newMats;
		matRing_.slotReadyTicket.fill( 0ull );
		matRing_.slotCmdPtr.fill( nullptr );
		materialCap_ = newCap;
		++bufferAllocCount_;
		return true;
	}

	bool ensureBatchCapacity( uint32_t needed, std::string* errorOut = nullptr ) {
		if ( needed == 0u || needed > maxBatchCeiling_ ) {
			setError( errorOut, "ExoticMaterialsGpuEngine batch size exceeds configured ceiling" );
			return false;
		}
		if ( needed <= batchCap_ && sampleInBufs_[0] != nil && evalOutBufs_[0] != nil &&
			 wfQueryBufs_[0] != nil && wfOutBufs_[0] != nil && filmInBufs_[0] != nil &&
			 filmOutBufs_[0] != nil && cvdInBufs_[0] != nil && cvdOutBufs_[0] != nil ) {
			return true;
		}
		const uint32_t newCap = std::min( std::max( needed, std::max( batchCap_, 1u ) ), maxBatchCeiling_ );
		const MTLResourceOptions shared = MTLResourceStorageModeShared;

		std::array<id<MTLBuffer>, kMaxInFlightFrames> newSampleIn{};
		std::array<id<MTLBuffer>, kMaxInFlightFrames> newEvalOut{};
		std::array<id<MTLBuffer>, kMaxInFlightFrames> newWfQuery{};
		std::array<id<MTLBuffer>, kMaxInFlightFrames> newWfOut{};
		std::array<id<MTLBuffer>, kMaxInFlightFrames> newFilmIn{};
		std::array<id<MTLBuffer>, kMaxInFlightFrames> newFilmOut{};
		std::array<id<MTLBuffer>, kMaxInFlightFrames> newCvdIn{};
		std::array<id<MTLBuffer>, kMaxInFlightFrames> newCvdOut{};
		for ( uint32_t s = 0u; s < kMaxInFlightFrames; ++s ) {
			newSampleIn[s] = [device_ newBufferWithLength:sizeof( ExoticMaterialSampleInput ) * size_t( newCap )
												  options:shared];
			newEvalOut[s] =
				[device_ newBufferWithLength:sizeof( ExoticMaterialEval ) * size_t( newCap ) options:shared];
			newWfQuery[s] = [device_ newBufferWithLength:sizeof( ExoticWhiteFurnaceQuery ) * size_t( newCap )
												 options:shared];
			newWfOut[s] = [device_ newBufferWithLength:sizeof( ExoticWhiteFurnaceResult ) * size_t( newCap )
											   options:shared];
			newFilmIn[s] =
				[device_ newBufferWithLength:sizeof( FilmSampleInput ) * size_t( newCap ) options:shared];
			newFilmOut[s] =
				[device_ newBufferWithLength:sizeof( FilmSampleOutput ) * size_t( newCap ) options:shared];
			newCvdIn[s] = [device_ newBufferWithLength:sizeof( ExoticF4 ) * size_t( newCap ) options:shared];
			newCvdOut[s] =
				[device_ newBufferWithLength:sizeof( CvdSampleOutput ) * size_t( newCap ) options:shared];
			if ( !newSampleIn[s] || !newEvalOut[s] || !newWfQuery[s] || !newWfOut[s] || !newFilmIn[s] ||
				 !newFilmOut[s] || !newCvdIn[s] || !newCvdOut[s] ) {
				setError( errorOut, "Failed allocating ExoticMaterialsGpuEngine batch buffers" );
				return false;
			}
		}
		sampleInBufs_ = newSampleIn;
		evalOutBufs_ = newEvalOut;
		wfQueryBufs_ = newWfQuery;
		wfOutBufs_ = newWfOut;
		filmInBufs_ = newFilmIn;
		filmOutBufs_ = newFilmOut;
		cvdInBufs_ = newCvdIn;
		cvdOutBufs_ = newCvdOut;
		brdfRing_.slotReadyTicket.fill( 0ull );
		brdfRing_.slotCmdPtr.fill( nullptr );
		wfRing_.slotReadyTicket.fill( 0ull );
		wfRing_.slotCmdPtr.fill( nullptr );
		filmRing_.slotReadyTicket.fill( 0ull );
		filmRing_.slotCmdPtr.fill( nullptr );
		cvdRing_.slotReadyTicket.fill( 0ull );
		cvdRing_.slotCmdPtr.fill( nullptr );
		batchCap_ = newCap;
		++bufferAllocCount_;
		return true;
	}

	uint32_t encodeExoticMaterialBatch( id<MTLCommandBuffer> cmd, std::span<const ExoticMaterialDesc> materials,
										std::span<const ExoticMaterialSampleInput> inputs ) {
		const uint32_t mCount = static_cast<uint32_t>( materials.size() );
		const uint32_t n = static_cast<uint32_t>( inputs.size() );
		uint32_t matSlot = 0u;
		uint32_t brdfSlot = 0u;
		if ( n == 0u || mCount == 0u || !ensureMaterialCapacity( mCount ) || !ensureBatchCapacity( n ) ||
			 !acquireRingSlot( cmd, matRing_, matSlot ) || !acquireRingSlot( cmd, brdfRing_, brdfSlot ) ) {
			return 0u;
		}
		std::memcpy( matBufs_[matSlot].contents, materials.data(),
					 size_t( mCount ) * sizeof( ExoticMaterialDesc ) );
		std::memcpy( sampleInBufs_[brdfSlot].contents, inputs.data(),
					 size_t( n ) * sizeof( ExoticMaterialSampleInput ) );

		ExoticBatchUniforms u{ n, mCount, 0u, 0u };
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		enc.label = @"ExoticMaterials.BrdfBatch";
		[enc setComputePipelineState:psoBrdf_];
		[enc setBytes:&u length:sizeof( u ) atIndex:0];
		[enc setBuffer:matBufs_[matSlot] offset:0 atIndex:1];
		[enc setBuffer:sampleInBufs_[brdfSlot] offset:0 atIndex:2];
		[enc setBuffer:evalOutBufs_[brdfSlot] offset:0 atIndex:3];
		const uint32_t tg = std::max( 1u, std::min( config_.gpuBatchThreadgroupSize,
													uint32_t( psoBrdf_.maxTotalThreadsPerThreadgroup ) ) );
		[enc dispatchThreads:MTLSizeMake( n, 1u, 1u ) threadsPerThreadgroup:MTLSizeMake( tg, 1u, 1u )];
		[enc endEncoding];
		const uint64_t ticket = encodeSignalTicket( cmd );
		markSlotRetired( cmd, matRing_, matSlot, ticket );
		markSlotRetired( cmd, brdfRing_, brdfSlot, ticket );
		return n;
	}

	uint32_t encodeWhiteFurnaceBatch( id<MTLCommandBuffer> cmd, std::span<const ExoticMaterialDesc> materials,
									  std::span<const ExoticWhiteFurnaceQuery> queries ) {
		const uint32_t mCount = static_cast<uint32_t>( materials.size() );
		const uint32_t n = static_cast<uint32_t>( queries.size() );
		uint32_t matSlot = 0u;
		uint32_t wfSlot = 0u;
		if ( n == 0u || mCount == 0u || !ensureMaterialCapacity( mCount ) || !ensureBatchCapacity( n ) ||
			 !acquireRingSlot( cmd, matRing_, matSlot ) || !acquireRingSlot( cmd, wfRing_, wfSlot ) ) {
			return 0u;
		}
		std::memcpy( matBufs_[matSlot].contents, materials.data(),
					 size_t( mCount ) * sizeof( ExoticMaterialDesc ) );
		std::memcpy( wfQueryBufs_[wfSlot].contents, queries.data(),
					 size_t( n ) * sizeof( ExoticWhiteFurnaceQuery ) );

		ExoticBatchUniforms u{ n, mCount, 0u, 0u };
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		enc.label = @"ExoticMaterials.WhiteFurnaceBatch";
		[enc setComputePipelineState:psoWhiteFurnace_];
		[enc setBytes:&u length:sizeof( u ) atIndex:0];
		[enc setBuffer:matBufs_[matSlot] offset:0 atIndex:1];
		[enc setBuffer:wfQueryBufs_[wfSlot] offset:0 atIndex:2];
		[enc setBuffer:wfOutBufs_[wfSlot] offset:0 atIndex:3];
		const uint32_t tg =
			std::max( 1u, std::min( config_.gpuBatchThreadgroupSize,
									uint32_t( psoWhiteFurnace_.maxTotalThreadsPerThreadgroup ) ) );
		[enc dispatchThreads:MTLSizeMake( n, 1u, 1u ) threadsPerThreadgroup:MTLSizeMake( tg, 1u, 1u )];
		[enc endEncoding];
		const uint64_t ticket = encodeSignalTicket( cmd );
		markSlotRetired( cmd, matRing_, matSlot, ticket );
		markSlotRetired( cmd, wfRing_, wfSlot, ticket );
		return n;
	}

	uint32_t encodeHistoricalFilmBatch( id<MTLCommandBuffer> cmd, const HistoricalFilmParams& params,
										std::span<const FilmSampleInput> inputs ) {
		const uint32_t n = static_cast<uint32_t>( inputs.size() );
		uint32_t filmSlot = 0u;
		if ( n == 0u || !ensureBatchCapacity( n ) || !acquireRingSlot( cmd, filmRing_, filmSlot ) ) {
			return 0u;
		}
		std::memcpy( filmInBufs_[filmSlot].contents, inputs.data(), size_t( n ) * sizeof( FilmSampleInput ) );

		FilmBatchUniforms u{ n, 0u, 0u, 0u, params };
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		enc.label = @"ExoticMaterials.HistoricalFilmBatch";
		[enc setComputePipelineState:psoFilm_];
		[enc setBytes:&u length:sizeof( u ) atIndex:0];
		[enc setBuffer:filmInBufs_[filmSlot] offset:0 atIndex:1];
		[enc setBuffer:filmOutBufs_[filmSlot] offset:0 atIndex:2];
		const uint32_t tg = std::max( 1u, std::min( config_.gpuBatchThreadgroupSize,
													uint32_t( psoFilm_.maxTotalThreadsPerThreadgroup ) ) );
		[enc dispatchThreads:MTLSizeMake( n, 1u, 1u ) threadsPerThreadgroup:MTLSizeMake( tg, 1u, 1u )];
		[enc endEncoding];
		const uint64_t ticket = encodeSignalTicket( cmd );
		markSlotRetired( cmd, filmRing_, filmSlot, ticket );
		return n;
	}

	uint32_t encodeCvdAccessibilityBatch( id<MTLCommandBuffer> cmd, const CvdAccessibilityParams& params,
										  std::span<const ExoticF4> inColors ) {
		const uint32_t n = static_cast<uint32_t>( inColors.size() );
		uint32_t cvdSlot = 0u;
		if ( n == 0u || !ensureBatchCapacity( n ) || !acquireRingSlot( cmd, cvdRing_, cvdSlot ) ) {
			return 0u;
		}
		std::memcpy( cvdInBufs_[cvdSlot].contents, inColors.data(), size_t( n ) * sizeof( ExoticF4 ) );

		CvdBatchUniforms u{ n, 0u, 0u, 0u, params };
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		enc.label = @"ExoticMaterials.CvdAccessibilityBatch";
		[enc setComputePipelineState:psoCvd_];
		[enc setBytes:&u length:sizeof( u ) atIndex:0];
		[enc setBuffer:cvdInBufs_[cvdSlot] offset:0 atIndex:1];
		[enc setBuffer:cvdOutBufs_[cvdSlot] offset:0 atIndex:2];
		const uint32_t tg = std::max( 1u, std::min( config_.gpuBatchThreadgroupSize,
													uint32_t( psoCvd_.maxTotalThreadsPerThreadgroup ) ) );
		[enc dispatchThreads:MTLSizeMake( n, 1u, 1u ) threadsPerThreadgroup:MTLSizeMake( tg, 1u, 1u )];
		[enc endEncoding];
		const uint64_t ticket = encodeSignalTicket( cmd );
		markSlotRetired( cmd, cvdRing_, cvdSlot, ticket );
		return n;
	}

	[[nodiscard]] std::span<const ExoticMaterialEval> materialOutputs( uint32_t count ) const noexcept {
		id<MTLBuffer> buf = evalOutBufs_[brdfRing_.lastEncodedSlot];
		if ( buf == nil ) {
			return {};
		}
		return std::span<const ExoticMaterialEval>( static_cast<const ExoticMaterialEval*>( buf.contents ),
													std::min( count, batchCap_ ) );
	}

	[[nodiscard]] std::span<const ExoticWhiteFurnaceResult>
	whiteFurnaceOutputs( uint32_t count ) const noexcept {
		id<MTLBuffer> buf = wfOutBufs_[wfRing_.lastEncodedSlot];
		if ( buf == nil ) {
			return {};
		}
		return std::span<const ExoticWhiteFurnaceResult>(
			static_cast<const ExoticWhiteFurnaceResult*>( buf.contents ), std::min( count, batchCap_ ) );
	}

	[[nodiscard]] std::span<const FilmSampleOutput> filmOutputs( uint32_t count ) const noexcept {
		id<MTLBuffer> buf = filmOutBufs_[filmRing_.lastEncodedSlot];
		if ( buf == nil ) {
			return {};
		}
		return std::span<const FilmSampleOutput>( static_cast<const FilmSampleOutput*>( buf.contents ),
												  std::min( count, batchCap_ ) );
	}

	[[nodiscard]] std::span<const CvdSampleOutput> cvdOutputs( uint32_t count ) const noexcept {
		id<MTLBuffer> buf = cvdOutBufs_[cvdRing_.lastEncodedSlot];
		if ( buf == nil ) {
			return {};
		}
		return std::span<const CvdSampleOutput>( static_cast<const CvdSampleOutput*>( buf.contents ),
												 std::min( count, batchCap_ ) );
	}

	[[nodiscard]] uint32_t materialCapacity() const noexcept { return materialCap_; }
	[[nodiscard]] uint32_t batchCapacity() const noexcept { return batchCap_; }
	[[nodiscard]] uint32_t maxMaterialCapacity() const noexcept { return maxMaterialCeiling_; }
	[[nodiscard]] uint32_t maxBatchCapacity() const noexcept { return maxBatchCeiling_; }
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

	bool buildPipeline( NSString* fnName, __strong id<MTLComputePipelineState>& outPso,
						std::string* errorOut ) {
		NSError* err = nil;
		id<MTLFunction> fn = [library_ newFunctionWithName:fnName];
		if ( fn == nil ) {
			setError( errorOut, "Missing ExoticMaterials Metal kernel function" );
			return false;
		}
		outPso = [device_ newComputePipelineStateWithFunction:fn error:&err];
		if ( outPso == nil ) {
			setError( errorOut, "Failed compiling ExoticMaterials Metal compute pipeline", err );
			return false;
		}
		return true;
	}

	bool acquireRingSlot( id<MTLCommandBuffer> cmd, RingCursor& lane, uint32_t& outSlot ) noexcept {
		if ( cmd == nil || completionEvent_ == nil ) {
			return false;
		}
		const uint32_t slot = lane.nextSlot;
		const uint64_t needed = lane.slotReadyTicket[slot];
		const void* rawCmd = ( __bridge const void* )cmd;
		if ( needed > 0ull && completionEvent_.signaledValue < needed ) {
			if ( lane.slotCmdPtr[slot] == rawCmd && cmd.status == MTLCommandBufferStatusNotEnqueued ) {
				return false;
			}
			if ( @available( macOS 12.0, * ) ) {
				const BOOL ok = [completionEvent_ waitUntilSignaledValue:needed timeoutMS:5000ull];
				if ( !ok && completionEvent_.signaledValue < needed ) {
					return false;
				}
			} else {
				const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds( 5000 );
				while ( completionEvent_.signaledValue < needed ) {
					if ( std::chrono::steady_clock::now() >= deadline ) {
						return false;
					}
					std::this_thread::yield();
				}
			}
		}
		outSlot = slot;
		return true;
	}

	uint64_t encodeSignalTicket( id<MTLCommandBuffer> cmd ) noexcept {
		const uint64_t ticket = ++nextTicket_;
		[cmd encodeSignalEvent:completionEvent_ value:ticket];
		return ticket;
	}

	static void markSlotRetired( id<MTLCommandBuffer> cmd, RingCursor& lane, uint32_t slot,
								 uint64_t ticket ) noexcept {
		lane.slotReadyTicket[slot] = ticket;
		lane.slotCmdPtr[slot] = ( __bridge const void* )cmd;
		lane.lastEncodedSlot = slot;
		lane.nextSlot = ( slot + 1u ) % kMaxInFlightFrames;
	}

	id<MTLDevice> device_ = nil;
	id<MTLLibrary> library_ = nil;
	ExoticMaterialsAndSpecialtyColorConfig config_{};
	id<MTLComputePipelineState> psoBrdf_ = nil;
	id<MTLComputePipelineState> psoWhiteFurnace_ = nil;
	id<MTLComputePipelineState> psoFilm_ = nil;
	id<MTLComputePipelineState> psoCvd_ = nil;
	std::array<id<MTLBuffer>, kMaxInFlightFrames> matBufs_{};
	std::array<id<MTLBuffer>, kMaxInFlightFrames> sampleInBufs_{};
	std::array<id<MTLBuffer>, kMaxInFlightFrames> evalOutBufs_{};
	std::array<id<MTLBuffer>, kMaxInFlightFrames> wfQueryBufs_{};
	std::array<id<MTLBuffer>, kMaxInFlightFrames> wfOutBufs_{};
	std::array<id<MTLBuffer>, kMaxInFlightFrames> filmInBufs_{};
	std::array<id<MTLBuffer>, kMaxInFlightFrames> filmOutBufs_{};
	std::array<id<MTLBuffer>, kMaxInFlightFrames> cvdInBufs_{};
	std::array<id<MTLBuffer>, kMaxInFlightFrames> cvdOutBufs_{};
	id<MTLSharedEvent> completionEvent_ = nil;
	uint64_t nextTicket_ = 0ull;
	RingCursor matRing_{};
	RingCursor brdfRing_{};
	RingCursor wfRing_{};
	RingCursor filmRing_{};
	RingCursor cvdRing_{};
	uint32_t materialCap_ = 0u;
	uint32_t batchCap_ = 0u;
	uint32_t maxMaterialCeiling_ = kMaxConfiguredMaterialCapacity;
	uint32_t maxBatchCeiling_ = kMaxConfiguredGpuBatchCapacity;
	uint64_t bufferAllocCount_ = 0u;
};

#endif // __OBJC__

} // namespace engine::materials::exotic
