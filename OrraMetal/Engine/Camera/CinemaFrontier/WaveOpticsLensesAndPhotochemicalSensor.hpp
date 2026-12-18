#pragma once
#ifndef ORRA_CINEMA_FRONTIER_WAVE_OPTICS_LENSES_AND_PHOTOCHEMICAL_SENSOR_HPP
#define ORRA_CINEMA_FRONTIER_WAVE_OPTICS_LENSES_AND_PHOTOCHEMICAL_SENSOR_HPP

// ============================================================================
// OrraMetal Cinema Frontier — Lane 1 Host C++20 Engine & Metal 3.1 GPU Runner
//
// Provides:
//   - Strict JSON configuration (`WaveOpticsAndPhotochemConfig`) loaded from
//     `Engine/Config/Camera/CinemaFrontier/wave_optics_lenses_and_photochemical_sensor_config.json`
//     via `engine::core::ConfigRegistry` / `ConfigReader` (schema_version == 1,
//     finishStrict(), lower-bounded upward overrides, zero hardcoded caps).
//   - Zero-cost disabled path (0 B CPU & 0 B GPU when `enabled == false`).
//   - Zero steady-state heap allocations across spectral ghost tracing,
//     specialty cinema lenses, rolling/rotary shutter & flash banding, and
//     analog darkroom photochemistry + digital sensor artifacts.
//   - Isolated `#if defined(__OBJC__) && defined(__APPLE__)` Metal 3.1 compute
//     engine (`WaveOpticsAndPhotochemGpuEngine`, VRAM < 8 MiB) with exact
//     CPU <-> GPU parity.
// ============================================================================

#include "Engine/Camera/CinemaFrontier/WaveOpticsLensesAndPhotochemicalSensor.h"
#include "Engine/Core/Config.hpp"
#include "Engine/Render/Graph/RenderGraph.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <limits>
#include <simd/simd.h>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#if defined( __OBJC__ ) && defined( __APPLE__ )
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#include "Engine/Render/MetalEncoding.hpp"
#endif

namespace engine::camera::cinema_frontier {

// ----------------------------------------------------------------------------
// Strict Engine JSON Configuration
// (`Engine/Config/Camera/CinemaFrontier/wave_optics_lenses_and_photochemical_sensor_config.json`)
// ----------------------------------------------------------------------------

struct WaveOpticsAndPhotochemConfig {
	bool enabled = true;

	// Resource limits (lower-bounded upward overrides; zero policy ceilings).
	uint32_t maxLensElements = 24u;
	uint32_t maxSpectralEmitters = 16u;
	uint32_t maxGhostSpots = 4096u;
	uint32_t maxSpecialtyQueries = 16384u;
	uint32_t maxRollingFlashes = 16u;
	uint32_t sensorViewportWidth = 256u;
	uint32_t sensorViewportHeight = 144u;

	// Wave-optics thin-film AR & 2-bounce spectral ghost parameters.
	float heroLambdaRNm = 630.0f;
	float heroLambdaGNm = 532.0f;
	float heroLambdaBNm = 465.0f;
	float defaultArCoatingIor = 1.38f;
	float defaultArDesignLambdaNm = 550.0f;
	float bbarHighIndexIor = 2.05f;
	float ghostEnergyGain = 1.0f;
	float veilingGlareScale = 0.12f;
	float minGhostRadiance = 1e-6f;
	float minGhostRadiusUv = 0.008f;
	float maxGhostRadiusUv = 0.35f;

	// Specialty cinema lens defaults & contamination scales.
	float defaultFocalLengthMm = 50.0f;
	float defaultApertureTStop = 2.0f;
	float defaultFocusDistM = 3.5f;
	float minFocusDistM = 0.45f;
	float defaultFocusBreathingGain = 0.08f;
	float defaultPetzvalCurvatureCoeff = 0.12f;
	float defaultSwirlBokehStrength = 0.35f;
	float defaultBarrelLengthMm = 55.0f;
	float defaultNominalAnamorphicSqueeze = 2.0f;
	float defaultAnamorphicMumpsCoeff = 0.18f;
	float defaultSplitDiopterSeamWidth = 0.06f;
	float defaultSensorWidthMm = 36.0f;
	float defaultSensorHeightMm = 24.0f;
	float contaminationRainScale = 1.0f;
	float contaminationFogScale = 1.65f;
	float contaminationSmearScale = 1.35f;

	// Rolling/rotary shutter & digital sensor artifact defaults.
	float defaultShutterAngleDeg = 180.0f;
	float defaultReadoutTimeMs = 16.0f;
	float defaultFrameDurationMs = 41.6667f;
	float defaultFpnNoiseStd = 0.0035f;
	float defaultDualIsoGainJump = 4.0f;
	float dualIsoThresholdLin = 0.06f;
	float defaultIrContamStrength = 0.0f;
	float irLeakRedWeight = 0.85f;
	float irLeakBlueWeight = 0.55f;
	float defaultGateWeaveAmpPx = 0.25f;

	// Analog darkroom photochemistry defaults.
	float defaultHalationIntensity = 0.38f;
	float defaultHalationRadiusPx = 6.0f;
	float halationThreshold = 0.95f;
	float halationRedWeight = 1.0f;
	float halationGreenWeight = 0.22f;
	float remjetSuppressionFactor = 0.96f;
	float defaultBaseGrainSigma = 0.018f;
	float grainMidtonePivot = 0.35f;
	float grainChromaMix = 0.35f;
	float bleachContrastGain = 0.65f;
	float bleachDesatGain = 0.72f;
	float pushContrastPerStop = 0.18f;
	float pushGrainPerStop = 0.32f;

	// Feature enables.
	bool enableSpectralGhosts = true;
	bool enableSpecialtyLenses = true;
	bool enableRollingShutterAndPhotochem = true;

	[[nodiscard]] bool operator==( const WaveOpticsAndPhotochemConfig& ) const noexcept = default;

	[[nodiscard]] static engine::core::ConfigResult<WaveOpticsAndPhotochemConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );

		WaveOpticsAndPhotochemConfig c{};
		c.enabled = r.requireBool( "enabled" );

		r.requireObject( "limits", [&]( engine::core::ConfigReader& lr ) {
			c.maxLensElements = lr.requireUintAtLeast( "max_lens_elements", 2u, 4096u );
			c.maxSpectralEmitters = lr.requireUintAtLeast( "max_spectral_emitters", 1u, 65536u );
			c.maxGhostSpots = lr.requireUintAtLeast( "max_ghost_spots", 1u, 1048576u );
			c.maxSpecialtyQueries = lr.requireUintAtLeast( "max_specialty_queries", 1u, 4194304u );
			c.maxRollingFlashes = lr.requireUintAtLeast( "max_rolling_flashes", 1u, 4096u );
			c.sensorViewportWidth = lr.requireUintAtLeast( "sensor_viewport_width", 8u, 8192u );
			c.sensorViewportHeight = lr.requireUintAtLeast( "sensor_viewport_height", 8u, 8192u );
			if ( lr.ok() && uint64_t( c.sensorViewportWidth ) * uint64_t( c.sensorViewportHeight ) > 16777216ull ) {
				lr.fail( engine::core::ConfigErrorCode::RangeViolation, "sensor_viewport_height",
						 "sensor viewport pixel count exceeds 16M hardware bound" );
			}
		} );

		r.requireObject( "wave_optics", [&]( engine::core::ConfigReader& wr ) {
			c.heroLambdaRNm = wr.requireFloat( "hero_lambda_r_nm", 560.0f, 780.0f );
			c.heroLambdaGNm = wr.requireFloat( "hero_lambda_g_nm", 490.0f, 620.0f );
			c.heroLambdaBNm = wr.requireFloat( "hero_lambda_b_nm", 380.0f, 520.0f );
			if ( wr.ok() && !( c.heroLambdaRNm > c.heroLambdaGNm && c.heroLambdaGNm > c.heroLambdaBNm ) ) {
				wr.fail( engine::core::ConfigErrorCode::RangeViolation, "hero_lambda_r_nm",
						 "hero wavelengths must satisfy hero_lambda_r_nm > hero_lambda_g_nm > hero_lambda_b_nm" );
			}
			c.defaultArCoatingIor = wr.requireFloat( "default_ar_coating_ior", 1.10f, 2.50f );
			c.defaultArDesignLambdaNm = wr.requireFloat( "default_ar_design_lambda_nm", 380.0f, 780.0f );
			c.bbarHighIndexIor = wr.requireFloat( "bbar_high_index_ior", 1.30f, 3.00f );
			if ( wr.ok() && c.bbarHighIndexIor <= c.defaultArCoatingIor ) {
				wr.fail( engine::core::ConfigErrorCode::RangeViolation, "bbar_high_index_ior",
						 "bbar_high_index_ior must exceed default_ar_coating_ior" );
			}
			c.ghostEnergyGain = wr.requireFloatAtLeast( "ghost_energy_gain", 0.0f, 100.0f );
			c.veilingGlareScale = wr.requireFloatAtLeast( "veiling_glare_scale", 0.0f, 10.0f );
			c.minGhostRadiance = wr.requireFloatAtLeast( "min_ghost_radiance", 0.0f, 1.0f );
			c.minGhostRadiusUv = wr.requireFloat( "min_ghost_radius_uv", 1e-4f, 0.5f );
			c.maxGhostRadiusUv = wr.requireFloat( "max_ghost_radius_uv", 1e-3f, 2.0f );
			if ( wr.ok() && c.minGhostRadiusUv >= c.maxGhostRadiusUv ) {
				wr.fail( engine::core::ConfigErrorCode::RangeViolation, "max_ghost_radius_uv",
						 "max_ghost_radius_uv must exceed min_ghost_radius_uv" );
			}
		} );

		r.requireObject( "specialty_lenses", [&]( engine::core::ConfigReader& sr ) {
			c.defaultFocalLengthMm = sr.requireFloatAtLeast( "default_focal_length_mm", 4.0f, 2000.0f );
			c.defaultApertureTStop = sr.requireFloatAtLeast( "default_aperture_t_stop", 0.7f, 64.0f );
			c.defaultFocusDistM = sr.requireFloatAtLeast( "default_focus_dist_m", 0.05f, 10000.0f );
			c.minFocusDistM = sr.requireFloatAtLeast( "min_focus_dist_m", 0.02f, 100.0f );
			if ( sr.ok() && c.defaultFocusDistM < c.minFocusDistM ) {
				sr.fail( engine::core::ConfigErrorCode::RangeViolation, "default_focus_dist_m",
						 "default_focus_dist_m must be >= min_focus_dist_m" );
			}
			c.defaultFocusBreathingGain = sr.requireFloat( "default_focus_breathing_gain", -0.5f, 0.5f );
			c.defaultPetzvalCurvatureCoeff = sr.requireFloat( "default_petzval_curvature_coeff", -2.0f, 2.0f );
			c.defaultSwirlBokehStrength = sr.requireFloat( "default_swirl_bokeh_strength", 0.0f, 4.0f );
			c.defaultBarrelLengthMm = sr.requireFloatAtLeast( "default_barrel_length_mm", 0.0f, 1000.0f );
			c.defaultNominalAnamorphicSqueeze = sr.requireFloat( "default_nominal_anamorphic_squeeze", 0.5f, 4.0f );
			c.defaultAnamorphicMumpsCoeff = sr.requireFloat( "default_anamorphic_mumps_coeff", 0.0f, 2.0f );
			c.defaultSplitDiopterSeamWidth = sr.requireFloat( "default_split_diopter_seam_width", 1e-3f, 0.5f );
			c.defaultSensorWidthMm = sr.requireFloatAtLeast( "default_sensor_width_mm", 2.0f, 250.0f );
			c.defaultSensorHeightMm = sr.requireFloatAtLeast( "default_sensor_height_mm", 2.0f, 250.0f );
			c.contaminationRainScale = sr.requireFloatAtLeast( "contamination_rain_scale", 0.0f, 20.0f );
			c.contaminationFogScale = sr.requireFloatAtLeast( "contamination_fog_scale", 0.0f, 20.0f );
			c.contaminationSmearScale = sr.requireFloatAtLeast( "contamination_smear_scale", 0.0f, 20.0f );
		} );

		r.requireObject( "shutter_and_sensor", [&]( engine::core::ConfigReader& ssr ) {
			c.defaultShutterAngleDeg = ssr.requireFloat( "default_shutter_angle_deg", 11.25f, 360.0f );
			c.defaultReadoutTimeMs = ssr.requireFloat( "default_readout_time_ms", 0.0f, 100.0f );
			c.defaultFrameDurationMs = ssr.requireFloatAtLeast( "default_frame_duration_ms", 1.0f, 1000.0f );
			c.defaultFpnNoiseStd = ssr.requireFloat( "default_fpn_noise_std", 0.0f, 0.5f );
			c.defaultDualIsoGainJump = ssr.requireFloatAtLeast( "default_dual_iso_gain_jump", 1.0f, 64.0f );
			c.dualIsoThresholdLin = ssr.requireFloat( "dual_iso_threshold_lin", 1e-4f, 1.0f );
			c.defaultIrContamStrength = ssr.requireFloat( "default_ir_contam_strength", 0.0f, 2.0f );
			c.irLeakRedWeight = ssr.requireFloat( "ir_leak_red_weight", 0.0f, 4.0f );
			c.irLeakBlueWeight = ssr.requireFloat( "ir_leak_blue_weight", 0.0f, 4.0f );
			c.defaultGateWeaveAmpPx = ssr.requireFloatAtLeast( "default_gate_weave_amp_px", 0.0f, 16.0f );
		} );

		r.requireObject( "darkroom_photochem", [&]( engine::core::ConfigReader& dr ) {
			c.defaultHalationIntensity = dr.requireFloatAtLeast( "default_halation_intensity", 0.0f, 10.0f );
			c.defaultHalationRadiusPx = dr.requireFloatAtLeast( "default_halation_radius_px", 0.0f, 64.0f );
			c.halationThreshold = dr.requireFloatAtLeast( "halation_threshold", 0.0f, 100.0f );
			c.halationRedWeight = dr.requireFloatAtLeast( "halation_red_weight", 0.0f, 10.0f );
			c.halationGreenWeight = dr.requireFloatAtLeast( "halation_green_weight", 0.0f, 10.0f );
			c.remjetSuppressionFactor = dr.requireFloat( "remjet_suppression_factor", 0.0f, 1.0f );
			c.defaultBaseGrainSigma = dr.requireFloat( "default_base_grain_sigma", 0.0f, 0.5f );
			c.grainMidtonePivot = dr.requireFloat( "grain_midtone_pivot", 0.01f, 0.99f );
			c.grainChromaMix = dr.requireFloat( "grain_chroma_mix", 0.0f, 1.0f );
			c.bleachContrastGain = dr.requireFloatAtLeast( "bleach_contrast_gain", 0.0f, 4.0f );
			c.bleachDesatGain = dr.requireFloat( "bleach_desat_gain", 0.0f, 1.0f );
			c.pushContrastPerStop = dr.requireFloatAtLeast( "push_contrast_per_stop", 0.0f, 2.0f );
			c.pushGrainPerStop = dr.requireFloatAtLeast( "push_grain_per_stop", 0.0f, 4.0f );
		} );

		r.requireObject( "features", [&]( engine::core::ConfigReader& fr ) {
			c.enableSpectralGhosts = fr.requireBool( "enable_spectral_ghosts" );
			c.enableSpecialtyLenses = fr.requireBool( "enable_specialty_lenses" );
			c.enableRollingShutterAndPhotochem = fr.requireBool( "enable_rolling_shutter_and_photochem" );
		} );

		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<WaveOpticsAndPhotochemConfig>( std::move( st ).error() );
		}
		return engine::core::configOk<WaveOpticsAndPhotochemConfig>( c );
	}

	[[nodiscard]] static engine::core::ConfigResult<const WaveOpticsAndPhotochemConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<WaveOpticsAndPhotochemConfig>(
			"Camera/CinemaFrontier/WaveOpticsLensesAndPhotochemicalSensor" );
	}
};

// ----------------------------------------------------------------------------
// Memory Footprint Accounting & Uniform / Prescription Builders
// ----------------------------------------------------------------------------

struct WaveOpticsAndPhotochemMemoryFootprint {
	size_t lensElementBytes = 0u;
	size_t emitterBytes = 0u;
	size_t ghostSpotBytes = 0u;
	size_t specialtyBatchBytes = 0u;
	size_t flashBytes = 0u;
	size_t sensorFramebufferBytes = 0u;
	size_t uniformBytes = 0u;
	size_t totalGpuBytes = 0u;
};

[[nodiscard]] inline WaveOpticsAndPhotochemMemoryFootprint
computeWaveOpticsAndPhotochemMemoryFootprint( const WaveOpticsAndPhotochemConfig& cfg ) noexcept {
	WaveOpticsAndPhotochemMemoryFootprint m{};
	if ( !cfg.enabled ) {
		return m;
	}
	const size_t pixels =
		static_cast<size_t>( cfg.sensorViewportWidth ) * static_cast<size_t>( cfg.sensorViewportHeight );
	m.lensElementBytes = static_cast<size_t>( cfg.maxLensElements ) * sizeof( LensElementCoatingGpu );
	m.emitterBytes = static_cast<size_t>( cfg.maxSpectralEmitters ) * sizeof( SpectralEmitterGpu );
	m.ghostSpotBytes = static_cast<size_t>( cfg.maxGhostSpots ) * sizeof( SpectralGhostSpotGpu );
	m.specialtyBatchBytes = static_cast<size_t>( cfg.maxSpecialtyQueries ) *
							( sizeof( SpecialtyOpticsQueryGpu ) + sizeof( SpecialtyOpticsSampleGpu ) );
	m.flashBytes = static_cast<size_t>( cfg.maxRollingFlashes ) * sizeof( RollingShutterFlashGpu );
	m.sensorFramebufferBytes = 2u * pixels * sizeof( WopF4 );
	m.uniformBytes = sizeof( SpectralGhostTraceUniforms ) + sizeof( SpecialtyLensParamsGpu ) +
					 sizeof( SpecialtyOpticsDispatchUniforms ) + sizeof( DarkroomPhotochemUniforms );
	m.totalGpuBytes = m.lensElementBytes + m.emitterBytes + m.ghostSpotBytes + m.specialtyBatchBytes +
					  m.flashBytes + m.sensorFramebufferBytes + m.uniformBytes;
	return m;
}

[[nodiscard]] inline SpectralGhostTraceUniforms
makeDefaultGhostTraceUniforms( const WaveOpticsAndPhotochemConfig& cfg ) noexcept {
	SpectralGhostTraceUniforms u{};
	u.maxOutputSpots = cfg.maxGhostSpots;
	u.heroLambdaRNm = cfg.heroLambdaRNm;
	u.heroLambdaGNm = cfg.heroLambdaGNm;
	u.heroLambdaBNm = cfg.heroLambdaBNm;
	u.focalLengthMm = cfg.defaultFocalLengthMm;
	u.apertureTStop = cfg.defaultApertureTStop;
	u.sensorWidthMm = cfg.defaultSensorWidthMm;
	u.sensorHeightMm = cfg.defaultSensorHeightMm;
	u.anamorphicSqueeze = 1.0f;
	u.barrelLengthMm = cfg.defaultBarrelLengthMm;
	u.veilingGlareScale = cfg.veilingGlareScale;
	u.ghostEnergyGain = cfg.ghostEnergyGain;
	u.bbarHighIndexIor = cfg.bbarHighIndexIor;
	u.minGhostRadiance = cfg.minGhostRadiance;
	u.minGhostRadiusUv = cfg.minGhostRadiusUv;
	u.maxGhostRadiusUv = cfg.maxGhostRadiusUv;
	return u;
}

[[nodiscard]] inline SpecialtyLensParamsGpu
makeDefaultSpecialtyLensParams( const WaveOpticsAndPhotochemConfig& cfg ) noexcept {
	SpecialtyLensParamsGpu p{};
	p.focalLengthMm = cfg.defaultFocalLengthMm;
	p.apertureTStop = cfg.defaultApertureTStop;
	p.focusDistM = cfg.defaultFocusDistM;
	p.focusBreathingGain = cfg.defaultFocusBreathingGain;
	p.petzvalCurvatureCoeff = 0.0f;
	p.swirlBokehStrength = 0.0f;
	p.barrelLengthMm = cfg.defaultBarrelLengthMm;
	p.nominalAnamorphicSqueeze = 1.0f;
	p.anamorphicMumpsCoeff = 0.0f;
	p.tiltAngleRad = 0.0f;
	p.swingAngleRad = 0.0f;
	p.splitDiopterSplitPos01 = 0.5f;
	p.splitDiopterPowerD = 0.0f;
	p.splitDiopterSeamWidth = cfg.defaultSplitDiopterSeamWidth;
	p.macroMagnification = 0.0f;
	p.polarizerAngleRad = 0.0f;
	p.contaminationRain01 = 0.0f;
	p.contaminationFog01 = 0.0f;
	p.contaminationSmear01 = 0.0f;
	p.lensKind = kSpecialtyStandard;
	p.sensorWidthMm = cfg.defaultSensorWidthMm;
	p.sensorHeightMm = cfg.defaultSensorHeightMm;
	p.minFocusDistM = cfg.minFocusDistM;
	p.flags = kSpecialtyFlagAll;
	return p;
}

[[nodiscard]] inline SpecialtyOpticsDispatchUniforms
makeDefaultSpecialtyDispatchUniforms( const WaveOpticsAndPhotochemConfig& cfg ) noexcept {
	SpecialtyOpticsDispatchUniforms d{};
	d.viewportWidth = cfg.sensorViewportWidth;
	d.viewportHeight = cfg.sensorViewportHeight;
	d.contaminationRainScale = cfg.contaminationRainScale;
	d.contaminationFogScale = cfg.contaminationFogScale;
	d.contaminationSmearScale = cfg.contaminationSmearScale;
	return d;
}

[[nodiscard]] inline DarkroomPhotochemUniforms
makeDefaultDarkroomPhotochemUniforms( const WaveOpticsAndPhotochemConfig& cfg ) noexcept {
	DarkroomPhotochemUniforms u{};
	u.gaugeKind = kGauge35mm4Perf;
	u.printStock = kPrintKodak2383;
	u.shutterAngleDeg = cfg.defaultShutterAngleDeg;
	u.readoutTimeMs = cfg.defaultReadoutTimeMs;
	u.frameDurationMs = cfg.defaultFrameDurationMs;
	u.halationIntensity = cfg.defaultHalationIntensity;
	u.halationRadiusPx = cfg.defaultHalationRadiusPx;
	u.remjetPresent01 = 0.0f;
	u.bleachBypass01 = 0.0f;
	u.pushPullStops = 0.0f;
	u.crossProcess01 = 0.0f;
	u.preFlashLift = 0.0f;
	u.gateWeaveAmpPx = cfg.defaultGateWeaveAmpPx;
	u.fpnNoiseStd = cfg.defaultFpnNoiseStd;
	u.dualIsoGainJump = cfg.defaultDualIsoGainJump;
	u.irContamStrength = cfg.defaultIrContamStrength;
	u.timeSec = 0.0f;
	u.frameIndex = 0u;
	u.viewportDims = simd_make_uint2( cfg.sensorViewportWidth, cfg.sensorViewportHeight );
	u.flags = kDarkroomFlagAll;
	u.flashCount = 0u;
	u.cameraPanVelPxPerSec = 0.0f;
	u.cameraTiltVelPxPerSec = 0.0f;
	u.baseGrainSigma = cfg.defaultBaseGrainSigma;
	u.grainMidtonePivot = cfg.grainMidtonePivot;
	u.grainChromaMix = cfg.grainChromaMix;
	u.remjetSuppressionFactor = cfg.remjetSuppressionFactor;
	u.bleachContrastGain = cfg.bleachContrastGain;
	u.bleachDesatGain = cfg.bleachDesatGain;
	u.pushContrastPerStop = cfg.pushContrastPerStop;
	u.pushGrainPerStop = cfg.pushGrainPerStop;
	u.halationThreshold = cfg.halationThreshold;
	u.halationRedWeight = cfg.halationRedWeight;
	u.halationGreenWeight = cfg.halationGreenWeight;
	u.irLeakRedWeight = cfg.irLeakRedWeight;
	u.irLeakBlueWeight = cfg.irLeakBlueWeight;
	u.sensorIsoRatio = 1.0f;
	u.sensorDualIsoThreshold = cfg.dualIsoThresholdLin;
	u.exposureGain = 1.0f;
	return u;
}

// Reference 6-surface symmetric cinema prime optical prescription (Cooke/Double-Gauss inspired).
// Passing coatingLayers = 0 builds uncoated vintage glass; 1 = single MgF2; 3/4 = multi-layer BBAR!
[[nodiscard]] inline std::array<LensElementCoatingGpu, 6>
makeReferenceCinemaPrimePrescription( uint32_t coatingLayers, float coatingIor, float designLambdaNm ) noexcept {
	const float qwPhysicalNm =
		( coatingLayers > 0u ) ? ( designLambdaNm / ( 4.0f * std::max( coatingIor, 1.05f ) ) ) : 0.0f;
	return std::array<LensElementCoatingGpu, 6>{ {
		// Front crown positive element (N-BK7)
		LensElementCoatingGpu{ 35.0f, 5.5f, 1.5168f, 64.17f, qwPhysicalNm, coatingIor, 15.0f, coatingLayers },
		LensElementCoatingGpu{ -130.0f, 5.0f, 1.0000f, 0.00f, qwPhysicalNm, coatingIor, 14.5f, coatingLayers },
		// Center flint negative element (N-F2)
		LensElementCoatingGpu{ -42.0f, 2.4f, 1.6200f, 36.37f, qwPhysicalNm, coatingIor, 12.0f, coatingLayers },
		LensElementCoatingGpu{ 48.0f, 5.5f, 1.0000f, 0.00f, qwPhysicalNm, coatingIor, 12.0f, coatingLayers },
		// Rear crown positive element (N-SK16)
		LensElementCoatingGpu{ 115.0f, 5.2f, 1.6204f, 60.32f, qwPhysicalNm, coatingIor, 14.0f, coatingLayers },
		LensElementCoatingGpu{ -34.0f, 32.0f, 1.0000f, 0.00f, qwPhysicalNm, coatingIor, 14.0f, coatingLayers },
	} };
}

// ----------------------------------------------------------------------------
// Host C++20 Reference Engine (Zero-Cost Disabled Path, Zero Steady-State Allocs)
// ----------------------------------------------------------------------------

class WaveOpticsAndPhotochemEngine {
	WaveOpticsAndPhotochemConfig cfg_{};
	bool active_ = false;

	std::vector<LensElementCoatingGpu> elements_{};
	std::vector<SpectralEmitterGpu> emitters_{};
	std::vector<SpectralGhostSpotGpu> ghostSpots_{};
	std::vector<SpecialtyOpticsQueryGpu> specialtyQueries_{};
	std::vector<SpecialtyOpticsSampleGpu> specialtyOutputs_{};
	std::vector<RollingShutterFlashGpu> flashes_{};
	std::vector<WopF4> sensorHdrIn_{};
	std::vector<WopF4> sensorRgbaOut_{};

	uint32_t activeElementCount_ = 0u;
	uint32_t activeEmitterCount_ = 0u;
	uint32_t activeGhostCount_ = 0u;
	uint32_t activeSpecialtyCount_ = 0u;
	uint32_t activeFlashCount_ = 0u;

public:
	WaveOpticsAndPhotochemEngine() noexcept = default;

	explicit WaveOpticsAndPhotochemEngine( const WaveOpticsAndPhotochemConfig& cfg ) { reconfigure( cfg ); }

	void reconfigure( const WaveOpticsAndPhotochemConfig& cfg ) {
		cfg_ = cfg;
		active_ = cfg.enabled;
		activeElementCount_ = 0u;
		activeEmitterCount_ = 0u;
		activeGhostCount_ = 0u;
		activeSpecialtyCount_ = 0u;
		activeFlashCount_ = 0u;

		if ( !active_ ) {
			std::vector<LensElementCoatingGpu>().swap( elements_ );
			std::vector<SpectralEmitterGpu>().swap( emitters_ );
			std::vector<SpectralGhostSpotGpu>().swap( ghostSpots_ );
			std::vector<SpecialtyOpticsQueryGpu>().swap( specialtyQueries_ );
			std::vector<SpecialtyOpticsSampleGpu>().swap( specialtyOutputs_ );
			std::vector<RollingShutterFlashGpu>().swap( flashes_ );
			std::vector<WopF4>().swap( sensorHdrIn_ );
			std::vector<WopF4>().swap( sensorRgbaOut_ );
			return;
		}

		elements_.assign( cfg.maxLensElements, LensElementCoatingGpu{} );
		emitters_.assign( cfg.maxSpectralEmitters, SpectralEmitterGpu{} );
		ghostSpots_.assign( cfg.maxGhostSpots, SpectralGhostSpotGpu{} );
		specialtyQueries_.assign( cfg.maxSpecialtyQueries, SpecialtyOpticsQueryGpu{} );
		specialtyOutputs_.assign( cfg.maxSpecialtyQueries, SpecialtyOpticsSampleGpu{} );
		flashes_.assign( cfg.maxRollingFlashes, RollingShutterFlashGpu{} );

		const size_t pixels =
			static_cast<size_t>( cfg.sensorViewportWidth ) * static_cast<size_t>( cfg.sensorViewportHeight );
		sensorHdrIn_.assign( pixels, simd_make_float4( 0.0f, 0.0f, 0.0f, 1.0f ) );
		sensorRgbaOut_.assign( pixels, simd_make_float4( 0.0f, 0.0f, 0.0f, 0.0f ) );
	}

	[[nodiscard]] bool isActive() const noexcept { return active_; }
	[[nodiscard]] const WaveOpticsAndPhotochemConfig& config() const noexcept { return cfg_; }

	[[nodiscard]] size_t allocatedCpuBytes() const noexcept {
		if ( !active_ ) {
			return 0u;
		}
		return elements_.capacity() * sizeof( LensElementCoatingGpu ) +
			   emitters_.capacity() * sizeof( SpectralEmitterGpu ) +
			   ghostSpots_.capacity() * sizeof( SpectralGhostSpotGpu ) +
			   specialtyQueries_.capacity() * sizeof( SpecialtyOpticsQueryGpu ) +
			   specialtyOutputs_.capacity() * sizeof( SpecialtyOpticsSampleGpu ) +
			   flashes_.capacity() * sizeof( RollingShutterFlashGpu ) +
			   sensorHdrIn_.capacity() * sizeof( WopF4 ) +
			   sensorRgbaOut_.capacity() * sizeof( WopF4 );
	}

	// Zero-allocation input setters (copy strictly into pre-allocated capacity).
	void setLensElements( std::span<const LensElementCoatingGpu> elems ) noexcept {
		if ( !active_ ) {
			return;
		}
		activeElementCount_ =
			static_cast<uint32_t>( std::min<size_t>( elems.size(), elements_.size() ) );
		if ( activeElementCount_ > 0u ) {
			std::memcpy( elements_.data(), elems.data(), activeElementCount_ * sizeof( LensElementCoatingGpu ) );
		}
	}

	void setSpectralEmitters( std::span<const SpectralEmitterGpu> emits ) noexcept {
		if ( !active_ ) {
			return;
		}
		activeEmitterCount_ =
			static_cast<uint32_t>( std::min<size_t>( emits.size(), emitters_.size() ) );
		if ( activeEmitterCount_ > 0u ) {
			std::memcpy( emitters_.data(), emits.data(), activeEmitterCount_ * sizeof( SpectralEmitterGpu ) );
		}
	}

	void setSpecialtyQueries( std::span<const SpecialtyOpticsQueryGpu> queries ) noexcept {
		if ( !active_ ) {
			return;
		}
		activeSpecialtyCount_ =
			static_cast<uint32_t>( std::min<size_t>( queries.size(), specialtyQueries_.size() ) );
		if ( activeSpecialtyCount_ > 0u ) {
			std::memcpy( specialtyQueries_.data(), queries.data(),
						 activeSpecialtyCount_ * sizeof( SpecialtyOpticsQueryGpu ) );
		}
	}

	void setRollingFlashes( std::span<const RollingShutterFlashGpu> flashes ) noexcept {
		if ( !active_ ) {
			return;
		}
		activeFlashCount_ = static_cast<uint32_t>( std::min<size_t>( flashes.size(), flashes_.size() ) );
		if ( activeFlashCount_ > 0u ) {
			std::memcpy( flashes_.data(), flashes.data(), activeFlashCount_ * sizeof( RollingShutterFlashGpu ) );
		}
	}

	void clearRollingFlashes() noexcept { activeFlashCount_ = 0u; }

	void fillSensorHdrInput( WopF4 constantColor ) noexcept {
		if ( !active_ ) {
			return;
		}
		std::fill( sensorHdrIn_.begin(), sensorHdrIn_.end(), constantColor );
	}

	void setSensorHdrPixel( uint32_t x, uint32_t y, WopF4 rgba ) noexcept {
		if ( !active_ || x >= cfg_.sensorViewportWidth || y >= cfg_.sensorViewportHeight ) {
			return;
		}
		sensorHdrIn_[static_cast<size_t>( y ) * cfg_.sensorViewportWidth + x] = rgba;
	}

	void setSensorHdrInput( std::span<const WopF4> pixels ) noexcept {
		if ( !active_ ) {
			return;
		}
		const size_t n = std::min( pixels.size(), sensorHdrIn_.size() );
		if ( n > 0u ) {
			std::memcpy( sensorHdrIn_.data(), pixels.data(), n * sizeof( WopF4 ) );
		}
	}

	void setActiveGhostCount( uint32_t count ) noexcept {
		if ( !active_ ) {
			activeGhostCount_ = 0u;
			return;
		}
		activeGhostCount_ = std::min<uint32_t>( count, static_cast<uint32_t>( ghostSpots_.size() ) );
	}

	void setActiveSpecialtyCount( uint32_t count ) noexcept {
		if ( !active_ ) {
			activeSpecialtyCount_ = 0u;
			return;
		}
		activeSpecialtyCount_ = std::min<uint32_t>( count, static_cast<uint32_t>( specialtyOutputs_.size() ) );
	}

	// Read-only & mutable views for GPU upload / readback.
	[[nodiscard]] std::span<const LensElementCoatingGpu> lensElements() const noexcept {
		return std::span<const LensElementCoatingGpu>( elements_.data(), activeElementCount_ );
	}
	[[nodiscard]] std::span<const SpectralEmitterGpu> spectralEmitters() const noexcept {
		return std::span<const SpectralEmitterGpu>( emitters_.data(), activeEmitterCount_ );
	}
	[[nodiscard]] std::span<const SpectralGhostSpotGpu> ghostSpots() const noexcept {
		return std::span<const SpectralGhostSpotGpu>( ghostSpots_.data(), activeGhostCount_ );
	}
	[[nodiscard]] std::span<SpectralGhostSpotGpu> mutableGhostSpots() noexcept {
		return std::span<SpectralGhostSpotGpu>( ghostSpots_.data(), ghostSpots_.size() );
	}
	[[nodiscard]] std::span<const SpecialtyOpticsQueryGpu> specialtyQueries() const noexcept {
		return std::span<const SpecialtyOpticsQueryGpu>( specialtyQueries_.data(), activeSpecialtyCount_ );
	}
	[[nodiscard]] std::span<const SpecialtyOpticsSampleGpu> specialtyOutputs() const noexcept {
		return std::span<const SpecialtyOpticsSampleGpu>( specialtyOutputs_.data(), activeSpecialtyCount_ );
	}
	[[nodiscard]] std::span<SpecialtyOpticsSampleGpu> mutableSpecialtyOutputs() noexcept {
		return std::span<SpecialtyOpticsSampleGpu>( specialtyOutputs_.data(), specialtyOutputs_.size() );
	}
	[[nodiscard]] std::span<const RollingShutterFlashGpu> rollingFlashes() const noexcept {
		return std::span<const RollingShutterFlashGpu>( flashes_.data(), activeFlashCount_ );
	}
	[[nodiscard]] std::span<const WopF4> sensorHdrIn() const noexcept { return sensorHdrIn_; }
	[[nodiscard]] std::span<const WopF4> sensorRgbaOut() const noexcept { return sensorRgbaOut_; }
	[[nodiscard]] std::span<WopF4> mutableSensorRgbaOut() noexcept { return sensorRgbaOut_; }

	[[nodiscard]] uint32_t activeElementCount() const noexcept { return activeElementCount_; }
	[[nodiscard]] uint32_t activeEmitterCount() const noexcept { return activeEmitterCount_; }
	[[nodiscard]] uint32_t activeGhostCount() const noexcept { return activeGhostCount_; }
	[[nodiscard]] uint32_t activeSpecialtyCount() const noexcept { return activeSpecialtyCount_; }
	[[nodiscard]] uint32_t activeFlashCount() const noexcept { return activeFlashCount_; }

	// 1. CPU reference execution for Kernel 1 (`opticsTraceSpectralGhosts`).
	void traceSpectralGhostsCpu( SpectralGhostTraceUniforms uniforms ) noexcept {
		if ( !active_ || !cfg_.enableSpectralGhosts ) {
			activeGhostCount_ = 0u;
			return;
		}
		uniforms.elementCount = activeElementCount_;
		uniforms.emitterCount = activeEmitterCount_;
		uniforms.maxOutputSpots =
			std::min<uint32_t>( uniforms.maxOutputSpots == 0u ? cfg_.maxGhostSpots : uniforms.maxOutputSpots,
								static_cast<uint32_t>( ghostSpots_.size() ) );

		const uint32_t pairCount = ghostPairCountForElements( uniforms.elementCount );
		if ( pairCount == 0u || uniforms.emitterCount == 0u ) {
			activeGhostCount_ = 0u;
			return;
		}
		const uint64_t cand = static_cast<uint64_t>( uniforms.emitterCount ) * static_cast<uint64_t>( pairCount );
		const uint32_t totalSpots =
			static_cast<uint32_t>( std::min<uint64_t>( cand, static_cast<uint64_t>( uniforms.maxOutputSpots ) ) );
		activeGhostCount_ = totalSpots;

		for ( uint32_t gid = 0u; gid < totalSpots; ++gid ) {
			const uint32_t emitterIdx = gid / pairCount;
			const uint32_t pairIdx = gid - emitterIdx * pairCount;
			uint32_t surfI = 1u;
			uint32_t surfJ = 0u;
			decodeGhostBouncePair( pairIdx, surfI, surfJ );
			ghostSpots_[gid] = evalSpectralGhostSpot( elements_.data(), uniforms.elementCount,
													  emitters_[emitterIdx], surfI, surfJ, uniforms );
		}
	}

	// 2. CPU reference execution for Kernel 2 (`opticsEvalSpecialtyCocAndMumps`).
	void evalSpecialtyOpticsCpu( const SpecialtyLensParamsGpu& params,
								 SpecialtyOpticsDispatchUniforms dispatch ) noexcept {
		if ( !active_ || !cfg_.enableSpecialtyLenses || activeSpecialtyCount_ == 0u ) {
			return;
		}
		dispatch.sampleCount = activeSpecialtyCount_;
		for ( uint32_t gid = 0u; gid < activeSpecialtyCount_; ++gid ) {
			specialtyOutputs_[gid] = evalSpecialtyLensSample( specialtyQueries_[gid], params, dispatch );
		}
	}

	// 3. CPU reference execution for Kernel 3 (`sensorApplyRollingShutterAndPhotochem`).
	void applyRollingShutterAndPhotochemCpu( DarkroomPhotochemUniforms uniforms ) noexcept {
		if ( !active_ || !cfg_.enableRollingShutterAndPhotochem ) {
			return;
		}
		const uint32_t w = std::min<uint32_t>( uniforms.viewportDims.x, cfg_.sensorViewportWidth );
		const uint32_t h = std::min<uint32_t>( uniforms.viewportDims.y, cfg_.sensorViewportHeight );
		uniforms.viewportDims = simd_make_uint2( w, h );
		uniforms.flashCount = activeFlashCount_;

		for ( uint32_t y = 0u; y < h; ++y ) {
			for ( uint32_t x = 0u; x < w; ++x ) {
				sensorRgbaOut_[static_cast<size_t>( y ) * w + x] = evalRollingShutterAndPhotochemPixel(
					x, y, sensorHdrIn_.data(), flashes_.data(), uniforms );
			}
		}
	}

	// Runs all 3 enabled stages with zero heap allocations.
	void stepAllCpu( const SpectralGhostTraceUniforms& ghostU, const SpecialtyLensParamsGpu& specP,
					 const SpecialtyOpticsDispatchUniforms& specD,
					 const DarkroomPhotochemUniforms& darkU ) noexcept {
		traceSpectralGhostsCpu( ghostU );
		evalSpecialtyOpticsCpu( specP, specD );
		applyRollingShutterAndPhotochemCpu( darkU );
	}

	[[nodiscard]] bool hasAnyNonFinite() const noexcept {
		if ( !active_ ) {
			return false;
		}
		for ( uint32_t i = 0u; i < activeGhostCount_; ++i ) {
			const SpectralGhostSpotGpu& g = ghostSpots_[i];
			if ( !std::isfinite( g.screenCenterUV.x ) || !std::isfinite( g.screenCenterUV.y ) ||
				 !std::isfinite( g.radiusUV ) || !std::isfinite( g.squeezeRatio ) ||
				 !std::isfinite( g.rgbRadiance.x ) || !std::isfinite( g.rgbRadiance.y ) ||
				 !std::isfinite( g.rgbRadiance.z ) || !std::isfinite( g.pupilClipCos ) ||
				 !std::isfinite( g.veilingGlareContrib ) ) {
				return true;
			}
		}
		for ( uint32_t i = 0u; i < activeSpecialtyCount_; ++i ) {
			const SpecialtyOpticsSampleGpu& s = specialtyOutputs_[i];
			if ( !std::isfinite( s.effectiveFocusDistM ) || !std::isfinite( s.signedCocMm ) ||
				 !std::isfinite( s.localAnamorphicSqueeze ) || !std::isfinite( s.effectiveFocalLengthMm ) ||
				 !std::isfinite( s.catsEyeTransmission01 ) || !std::isfinite( s.swirlBokehAngleRad ) ||
				 !std::isfinite( s.effectiveTStop ) || !std::isfinite( s.macroTransmissionScale ) ||
				 !std::isfinite( s.polarizerTransmittance ) || !std::isfinite( s.filteredRadiance ) ||
				 !std::isfinite( s.contaminationBlurRadiusPx ) || !std::isfinite( s.splitDiopterSeamBlur01 ) ) {
				return true;
			}
		}
		for ( const WopF4& px : sensorRgbaOut_ ) {
			if ( !std::isfinite( px.x ) || !std::isfinite( px.y ) || !std::isfinite( px.z ) ||
				 !std::isfinite( px.w ) ) {
				return true;
			}
		}
		return false;
	}
};

// ----------------------------------------------------------------------------
// Metal 3.1 GPU Compute Engine (Strictly Isolated Under __OBJC__ && __APPLE__)
// ----------------------------------------------------------------------------
#if defined( __OBJC__ ) && defined( __APPLE__ )

[[nodiscard]] inline std::string
loadMergedWaveOpticsAndPhotochemMetalSource( const std::filesystem::path& orraRoot ) {
	auto readClean = []( const std::filesystem::path& p ) {
		std::ifstream f( p );
		if ( !f.good() ) {
			throw std::runtime_error( "WaveOpticsLensesAndPhotochemicalSensor: unable to open Metal source " +
									  p.string() );
		}
		std::string out;
		std::string line;
		while ( std::getline( f, line ) ) {
			if ( line.find( "#pragma once" ) != std::string::npos ) {
				continue;
			}
			out += line;
			out.push_back( '\n' );
		}
		return out;
	};
	std::string merged;
	merged +=
		readClean( orraRoot / "Engine/Camera/CinemaFrontier/WaveOpticsLensesAndPhotochemicalSensor.h" );
	merged += "\n";
	merged +=
		readClean( orraRoot / "Engine/Camera/CinemaFrontier/WaveOpticsLensesAndPhotochemicalSensor.metal" );
	return merged;
}

class WaveOpticsAndPhotochemGpuEngine {
	id<MTLDevice> gpu_ = nil;
	id<MTLCommandQueue> queue_ = nil;
	id<MTLComputePipelineState> pTraceGhosts_ = nil;
	id<MTLComputePipelineState> pSpecialtyOptics_ = nil;
	id<MTLComputePipelineState> pSensorPhotochem_ = nil;
	id<MTLComputePipelineState> pFrameTextureOptics_ = nil;

	id<MTLBuffer> bufElements_ = nil;
	id<MTLBuffer> bufEmitters_ = nil;
	id<MTLBuffer> bufGhostSpots_ = nil;
	id<MTLBuffer> bufSpecialtyQueries_ = nil;
	id<MTLBuffer> bufSpecialtyOutputs_ = nil;
	id<MTLBuffer> bufFlashes_ = nil;
	id<MTLBuffer> bufSensorHdrIn_ = nil;
	id<MTLBuffer> bufSensorRgbaOut_ = nil;

	WaveOpticsAndPhotochemConfig cfg_{};
	uint32_t uploadedElementCount_ = 0u;
	uint32_t uploadedEmitterCount_ = 0u;
	uint32_t lastDispatchedGhostCount_ = 0u;
	uint32_t uploadedSpecialtyCount_ = 0u;
	uint32_t uploadedFlashCount_ = 0u;
	bool initialized_ = false;

	static id<MTLComputePipelineState> makePipe( id<MTLDevice> dev, id<MTLLibrary> lib, const char* name ) {
		id<MTLFunction> fn = [lib newFunctionWithName:[NSString stringWithUTF8String:name]];
		if ( fn == nil ) {
			throw std::runtime_error(
				std::string( "WaveOpticsAndPhotochemGpuEngine: missing Metal kernel " ) + name );
		}
		NSError* err = nil;
		id<MTLComputePipelineState> pso = [dev newComputePipelineStateWithFunction:fn error:&err];
		if ( pso == nil ) {
			throw std::runtime_error( err != nil ? err.localizedDescription.UTF8String : name );
		}
		return pso;
	}

	static MTLSize makeThreadgroup1D( id<MTLComputePipelineState> pso ) noexcept {
		const NSUInteger maxT = ( pso != nil ) ? pso.maxTotalThreadsPerThreadgroup : 64u;
		return MTLSizeMake( std::min<NSUInteger>( 128u, maxT ), 1u, 1u );
	}

	static MTLSize makeThreadgroup2D( id<MTLComputePipelineState> pso ) noexcept {
		const NSUInteger side = ( pso != nil && pso.maxTotalThreadsPerThreadgroup >= 256u ) ? 16u : 8u;
		return MTLSizeMake( side, side, 1u );
	}

public:
	WaveOpticsAndPhotochemGpuEngine() noexcept = default;
	WaveOpticsAndPhotochemGpuEngine( const WaveOpticsAndPhotochemGpuEngine& ) = delete;
	WaveOpticsAndPhotochemGpuEngine& operator=( const WaveOpticsAndPhotochemGpuEngine& ) = delete;

	void init( id<MTLDevice> dev, id<MTLCommandQueue> q, id<MTLLibrary> lib,
			   const WaveOpticsAndPhotochemConfig& cfg ) {
		shutdown();
		cfg_ = cfg;
		if ( !cfg.enabled ) {
			return;
		}
		if ( dev == nil || q == nil || lib == nil ) {
			throw std::invalid_argument(
				"WaveOpticsAndPhotochemGpuEngine::init: nil Metal device/queue/library" );
		}

		gpu_ = dev;
		queue_ = q;
		pTraceGhosts_ = makePipe( dev, lib, "opticsTraceSpectralGhosts" );
		pSpecialtyOptics_ = makePipe( dev, lib, "opticsEvalSpecialtyCocAndMumps" );
		pSensorPhotochem_ = makePipe( dev, lib, "sensorApplyRollingShutterAndPhotochem" );
		if ( [lib newFunctionWithName:@"sensorApplyFrameTextureOpticsAndPhotochem"] != nil ) {
			pFrameTextureOptics_ = makePipe( dev, lib, "sensorApplyFrameTextureOpticsAndPhotochem" );
		}

		const size_t pixels =
			static_cast<size_t>( cfg.sensorViewportWidth ) * static_cast<size_t>( cfg.sensorViewportHeight );
		const MTLResourceOptions shrd = MTLResourceStorageModeShared;

		bufElements_ =
			[dev newBufferWithLength:static_cast<size_t>( cfg.maxLensElements ) * sizeof( LensElementCoatingGpu )
							 options:shrd];
		bufEmitters_ =
			[dev newBufferWithLength:static_cast<size_t>( cfg.maxSpectralEmitters ) * sizeof( SpectralEmitterGpu )
							 options:shrd];
		bufGhostSpots_ =
			[dev newBufferWithLength:static_cast<size_t>( cfg.maxGhostSpots ) * sizeof( SpectralGhostSpotGpu )
							 options:shrd];
		bufSpecialtyQueries_ =
			[dev newBufferWithLength:static_cast<size_t>( cfg.maxSpecialtyQueries ) *
										 sizeof( SpecialtyOpticsQueryGpu )
							 options:shrd];
		bufSpecialtyOutputs_ =
			[dev newBufferWithLength:static_cast<size_t>( cfg.maxSpecialtyQueries ) *
										 sizeof( SpecialtyOpticsSampleGpu )
							 options:shrd];
		bufFlashes_ =
			[dev newBufferWithLength:static_cast<size_t>( cfg.maxRollingFlashes ) *
										 sizeof( RollingShutterFlashGpu )
							 options:shrd];
		bufSensorHdrIn_ = [dev newBufferWithLength:pixels * sizeof( WopF4 ) options:shrd];
		bufSensorRgbaOut_ = [dev newBufferWithLength:pixels * sizeof( WopF4 ) options:shrd];

		if ( bufElements_ == nil || bufEmitters_ == nil || bufGhostSpots_ == nil ||
			 bufSpecialtyQueries_ == nil || bufSpecialtyOutputs_ == nil || bufFlashes_ == nil ||
			 bufSensorHdrIn_ == nil || bufSensorRgbaOut_ == nil ) {
			shutdown();
			throw std::runtime_error( "WaveOpticsAndPhotochemGpuEngine::init: MTLBuffer allocation failed" );
		}

		bufElements_.label = @"OrraMetal.CinemaFrontier.LensElementCoatings";
		bufEmitters_.label = @"OrraMetal.CinemaFrontier.SpectralEmitters";
		bufGhostSpots_.label = @"OrraMetal.CinemaFrontier.SpectralGhostSpots";
		bufSpecialtyQueries_.label = @"OrraMetal.CinemaFrontier.SpecialtyOpticsQueries";
		bufSpecialtyOutputs_.label = @"OrraMetal.CinemaFrontier.SpecialtyOpticsSamples";
		bufFlashes_.label = @"OrraMetal.CinemaFrontier.RollingShutterFlashes";
		bufSensorHdrIn_.label = @"OrraMetal.CinemaFrontier.SensorHdrIn";
		bufSensorRgbaOut_.label = @"OrraMetal.CinemaFrontier.SensorRgbaOut";

		initialized_ = true;
	}

	void shutdown() noexcept {
		gpu_ = nil;
		queue_ = nil;
		pTraceGhosts_ = nil;
		pSpecialtyOptics_ = nil;
		pSensorPhotochem_ = nil;
		pFrameTextureOptics_ = nil;
		bufElements_ = nil;
		bufEmitters_ = nil;
		bufGhostSpots_ = nil;
		bufSpecialtyQueries_ = nil;
		bufSpecialtyOutputs_ = nil;
		bufFlashes_ = nil;
		bufSensorHdrIn_ = nil;
		bufSensorRgbaOut_ = nil;
		uploadedElementCount_ = 0u;
		uploadedEmitterCount_ = 0u;
		lastDispatchedGhostCount_ = 0u;
		uploadedSpecialtyCount_ = 0u;
		uploadedFlashCount_ = 0u;
		initialized_ = false;
	}

	[[nodiscard]] bool isInitialized() const noexcept { return initialized_; }

	[[nodiscard]] size_t residentGpuBytes() const noexcept {
		if ( !initialized_ ) {
			return 0u;
		}
		return static_cast<size_t>( bufElements_.length + bufEmitters_.length + bufGhostSpots_.length +
									bufSpecialtyQueries_.length + bufSpecialtyOutputs_.length +
									bufFlashes_.length + bufSensorHdrIn_.length + bufSensorRgbaOut_.length );
	}

	void uploadFromEngine( const WaveOpticsAndPhotochemEngine& eng ) {
		if ( !initialized_ || !eng.isActive() ) {
			return;
		}
		if ( eng.config().sensorViewportWidth != cfg_.sensorViewportWidth ||
			 eng.config().sensorViewportHeight != cfg_.sensorViewportHeight ) {
			throw std::invalid_argument(
				"WaveOpticsAndPhotochemGpuEngine::uploadFromEngine: viewport dimension mismatch" );
		}

		const auto elems = eng.lensElements();
		uploadedElementCount_ =
			std::min<uint32_t>( static_cast<uint32_t>( elems.size() ), cfg_.maxLensElements );
		if ( uploadedElementCount_ > 0u ) {
			std::memcpy( bufElements_.contents, elems.data(),
						 uploadedElementCount_ * sizeof( LensElementCoatingGpu ) );
		}

		const auto emits = eng.spectralEmitters();
		uploadedEmitterCount_ =
			std::min<uint32_t>( static_cast<uint32_t>( emits.size() ), cfg_.maxSpectralEmitters );
		if ( uploadedEmitterCount_ > 0u ) {
			std::memcpy( bufEmitters_.contents, emits.data(),
						 uploadedEmitterCount_ * sizeof( SpectralEmitterGpu ) );
		}

		const auto queries = eng.specialtyQueries();
		uploadedSpecialtyCount_ =
			std::min<uint32_t>( static_cast<uint32_t>( queries.size() ), cfg_.maxSpecialtyQueries );
		if ( uploadedSpecialtyCount_ > 0u ) {
			std::memcpy( bufSpecialtyQueries_.contents, queries.data(),
						 uploadedSpecialtyCount_ * sizeof( SpecialtyOpticsQueryGpu ) );
		}

		const auto fls = eng.rollingFlashes();
		uploadedFlashCount_ = std::min<uint32_t>( static_cast<uint32_t>( fls.size() ), cfg_.maxRollingFlashes );
		if ( uploadedFlashCount_ > 0u ) {
			std::memcpy( bufFlashes_.contents, fls.data(),
						 uploadedFlashCount_ * sizeof( RollingShutterFlashGpu ) );
		}

		const auto hdr = eng.sensorHdrIn();
		if ( !hdr.empty() ) {
			std::memcpy( bufSensorHdrIn_.contents, hdr.data(), hdr.size() * sizeof( WopF4 ) );
		}
	}

	void downloadToEngine( WaveOpticsAndPhotochemEngine& eng ) const {
		if ( !initialized_ || !eng.isActive() ) {
			return;
		}
		const uint32_t gCount =
			std::min<uint32_t>( lastDispatchedGhostCount_, static_cast<uint32_t>( eng.mutableGhostSpots().size() ) );
		eng.setActiveGhostCount( gCount );
		if ( gCount > 0u ) {
			std::memcpy( eng.mutableGhostSpots().data(), bufGhostSpots_.contents,
						 gCount * sizeof( SpectralGhostSpotGpu ) );
		}

		const uint32_t sCount = std::min<uint32_t>(
			uploadedSpecialtyCount_, static_cast<uint32_t>( eng.mutableSpecialtyOutputs().size() ) );
		eng.setActiveSpecialtyCount( sCount );
		if ( sCount > 0u ) {
			std::memcpy( eng.mutableSpecialtyOutputs().data(), bufSpecialtyOutputs_.contents,
						 sCount * sizeof( SpecialtyOpticsSampleGpu ) );
		}

		const auto outSpan = eng.mutableSensorRgbaOut();
		if ( !outSpan.empty() ) {
			std::memcpy( outSpan.data(), bufSensorRgbaOut_.contents, outSpan.size() * sizeof( WopF4 ) );
		}
	}

	// Zero-heap-allocation compute encoders for all 3 Metal 3.1 kernels.
	void encodeTraceSpectralGhosts( id<MTLComputeCommandEncoder> enc,
									SpectralGhostTraceUniforms uniforms ) noexcept {
		if ( !initialized_ || enc == nil || !cfg_.enableSpectralGhosts || uploadedElementCount_ < 2u ||
			 uploadedEmitterCount_ == 0u ) {
			lastDispatchedGhostCount_ = 0u;
			return;
		}
		uniforms.elementCount = uploadedElementCount_;
		uniforms.emitterCount = uploadedEmitterCount_;
		uniforms.maxOutputSpots =
			std::min<uint32_t>( uniforms.maxOutputSpots == 0u ? cfg_.maxGhostSpots : uniforms.maxOutputSpots,
								cfg_.maxGhostSpots );
		const uint32_t pairCount = ghostPairCountForElements( uniforms.elementCount );
		const uint64_t cand = static_cast<uint64_t>( uniforms.emitterCount ) * static_cast<uint64_t>( pairCount );
		const uint32_t totalSpots =
			static_cast<uint32_t>( std::min<uint64_t>( cand, static_cast<uint64_t>( uniforms.maxOutputSpots ) ) );
		lastDispatchedGhostCount_ = totalSpots;
		if ( totalSpots == 0u ) {
			return;
		}

		[enc setComputePipelineState:pTraceGhosts_];
		[enc setBuffer:bufElements_ offset:0 atIndex:0];
		[enc setBuffer:bufEmitters_ offset:0 atIndex:1];
		[enc setBuffer:bufGhostSpots_ offset:0 atIndex:2];
		[enc setBytes:&uniforms length:sizeof( uniforms ) atIndex:3];
		[enc dispatchThreads:MTLSizeMake( totalSpots, 1u, 1u )
			threadsPerThreadgroup:makeThreadgroup1D( pTraceGhosts_ )];
	}

	void encodeEvalSpecialtyOptics( id<MTLComputeCommandEncoder> enc, const SpecialtyLensParamsGpu& params,
									SpecialtyOpticsDispatchUniforms dispatch ) const noexcept {
		if ( !initialized_ || enc == nil || !cfg_.enableSpecialtyLenses || uploadedSpecialtyCount_ == 0u ) {
			return;
		}
		dispatch.sampleCount = uploadedSpecialtyCount_;

		[enc setComputePipelineState:pSpecialtyOptics_];
		[enc setBuffer:bufSpecialtyQueries_ offset:0 atIndex:0];
		[enc setBuffer:bufSpecialtyOutputs_ offset:0 atIndex:1];
		[enc setBytes:&params length:sizeof( params ) atIndex:2];
		[enc setBytes:&dispatch length:sizeof( dispatch ) atIndex:3];
		[enc dispatchThreads:MTLSizeMake( uploadedSpecialtyCount_, 1u, 1u )
			threadsPerThreadgroup:makeThreadgroup1D( pSpecialtyOptics_ )];
	}

	void encodeRollingShutterAndPhotochem( id<MTLComputeCommandEncoder> enc,
										   DarkroomPhotochemUniforms uniforms ) const noexcept {
		if ( !initialized_ || enc == nil || !cfg_.enableRollingShutterAndPhotochem ) {
			return;
		}
		const uint32_t w = std::min<uint32_t>( uniforms.viewportDims.x, cfg_.sensorViewportWidth );
		const uint32_t h = std::min<uint32_t>( uniforms.viewportDims.y, cfg_.sensorViewportHeight );
		if ( w == 0u || h == 0u ) {
			return;
		}
		uniforms.viewportDims = simd_make_uint2( w, h );
		uniforms.flashCount = uploadedFlashCount_;

		[enc setComputePipelineState:pSensorPhotochem_];
		[enc setBuffer:bufSensorHdrIn_ offset:0 atIndex:0];
		[enc setBuffer:bufSensorRgbaOut_ offset:0 atIndex:1];
		[enc setBuffer:bufFlashes_ offset:0 atIndex:2];
		[enc setBytes:&uniforms length:sizeof( uniforms ) atIndex:3];
		[enc dispatchThreads:MTLSizeMake( w, h, 1u )
			threadsPerThreadgroup:makeThreadgroup2D( pSensorPhotochem_ )];
	}

	// Zero-allocation frame-graph texture-bound encoder: reads live HDR scene texture and writes
	// linear HDR wave-optics + photochemical output directly into opticsOut on the frame command buffer.
	[[nodiscard]] bool encodeFrameTextureOptics(
		id<MTLCommandBuffer> cmd, id<MTLTexture> hdrIn, id<MTLTexture> opticsOut, DarkroomPhotochemUniforms uniforms,
		const engine::render::graph::PassResources* graphResources = nullptr, bool waitBeginSync = true,
		bool signalEndSync = true ) const noexcept {
		if ( !initialized_ || cmd == nil || hdrIn == nil || opticsOut == nil || pFrameTextureOptics_ == nil ||
			 bufFlashes_ == nil ) {
			return false;
		}
		const uint32_t w = static_cast<uint32_t>( opticsOut.width );
		const uint32_t h = static_cast<uint32_t>( opticsOut.height );
		if ( w == 0u || h == 0u ) {
			return false;
		}
		uniforms.viewportDims = simd_make_uint2( w, h );
		uniforms.flashCount = uploadedFlashCount_;
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		if ( enc == nil ) {
			return false;
		}
		enc.label = @"OrraMetal.WaveOptics.FrameTextureOptics";
		if ( waitBeginSync && graphResources != nullptr ) {
			graphResources->beginSync( enc );
		}
		[enc setComputePipelineState:pFrameTextureOptics_];
		[enc setTexture:hdrIn atIndex:0];
		[enc setTexture:opticsOut atIndex:1];
		[enc setBuffer:bufFlashes_ offset:0 atIndex:0];
		[enc setBytes:&uniforms length:sizeof( uniforms ) atIndex:1];
		[enc dispatchThreads:MTLSizeMake( w, h, 1u )
			threadsPerThreadgroup:makeThreadgroup2D( pFrameTextureOptics_ )];
		if ( signalEndSync && graphResources != nullptr ) {
			graphResources->endSync( enc );
		}
		[enc endEncoding];
		return true;
	}

	double stepAllGpu( const SpectralGhostTraceUniforms& ghostU, const SpecialtyLensParamsGpu& specP,
					   const SpecialtyOpticsDispatchUniforms& specD,
					   const DarkroomPhotochemUniforms& darkU ) {
		if ( !initialized_ ) {
			return 0.0;
		}
		id<MTLCommandBuffer> cmd = [queue_ commandBuffer];
		::engine::render::withEncoder( [cmd computeCommandEncoder], [&]( id<MTLComputeCommandEncoder> enc ) {
			encodeTraceSpectralGhosts( enc, ghostU );
			encodeEvalSpecialtyOptics( enc, specP, specD );
			encodeRollingShutterAndPhotochem( enc, darkU );
		} );
		[cmd commit];
		[cmd waitUntilCompleted];
		if ( cmd.status != MTLCommandBufferStatusCompleted ) {
			throw std::runtime_error(
				cmd.error != nil ? cmd.error.localizedDescription.UTF8String
								 : "WaveOpticsAndPhotochemGpuEngine: command buffer failed" );
		}
		return ( cmd.GPUEndTime - cmd.GPUStartTime ) * 1000.0;
	}
};

#endif // defined( __OBJC__ ) && defined( __APPLE__ )

} // namespace engine::camera::cinema_frontier

#endif // ORRA_CINEMA_FRONTIER_WAVE_OPTICS_LENSES_AND_PHOTOCHEMICAL_SENSOR_HPP
