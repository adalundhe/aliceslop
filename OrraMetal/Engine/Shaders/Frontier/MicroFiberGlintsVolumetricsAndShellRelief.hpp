#pragma once
#ifndef ORRA_SHADERS_FRONTIER_MICRO_FIBER_GLINTS_VOLUMETRICS_AND_SHELL_RELIEF_HPP
#define ORRA_SHADERS_FRONTIER_MICRO_FIBER_GLINTS_VOLUMETRICS_AND_SHELL_RELIEF_HPP

// ============================================================================
// OrraShader Wave 4B — MicroFiberGlintsVolumetricsAndShellRelief.hpp
// Host C++20 Evaluators, Strict Engine JSON Configuration & Metal 3.1 GPU Runner
//
// Provides:
//   - Strict JSON configuration (`MicroFiberGlintsVolumetricsAndShellReliefConfig`)
//     loaded from `Engine/Config/Shaders/Frontier/micro_fiber_glints_volumetrics_and_shell_relief_config.json`
//     via `engine::core::ConfigRegistry` / `ConfigReader` (schema_version == 1,
//     finishStrict(), lower-bounded upward overrides, zero policy ceilings).
//   - Four dedicated single-source-of-truth C++20 optical evaluators:
//       1. YarnPlyMicroClothEvaluator
//       2. MicroGlintVmfEvaluator
//       3. CorrelatedVolumeAndSpectralSssEvaluator
//       4. PrismaticShellReliefEvaluator
//   - Pre-allocated zero-steady-state-allocation CPU batch engine and isolated
//     `#if defined(__OBJC__) && defined(__APPLE__)` Metal 3.1 GPU compute engine
//     with exact CPU <-> GPU parity (< 1e-4) and zero-cost disabled path.
// ============================================================================

#include "Engine/Core/Config.hpp"
#include "Engine/Shaders/Frontier/MicroFiberGlintsVolumetricsAndShellRelief.h"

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

namespace engine::shaders::frontier {

// ============================================================================
// Strict Engine JSON Configuration
// (`Engine/Config/Shaders/Frontier/micro_fiber_glints_volumetrics_and_shell_relief_config.json`)
// ============================================================================

struct MicroFiberGlintsVolumetricsAndShellReliefConfig {
	bool enabled = true;

	// Resource limits (lower-bounded upward overrides; zero artificial policy caps).
	uint32_t maxYarnClothSamples = 4096u;
	uint32_t maxMicroGlintSamples = 4096u;
	uint32_t maxVolSssSamples = 4096u;
	uint32_t maxShellReliefSamples = 4096u;

	// 1. Twisted Yarn / Ply & Flyaway Cloth BCSDF defaults.
	float airIor = 1.0f;
	float defaultFiberIor = 1.54f;
	float defaultWaterIor = 1.333f;
	float wetRoughnessFloor = 0.04f;
	float wetClumpTightening = 0.62f;
	float maxFlyawayRimWeight = 0.65f;
	float energyConservationCeiling = 1.005f;

	// 2. Multi-Scale Micro-Glints & vMF/LEAN Specular AA defaults.
	float defaultBaseRoughness = 0.25f;
	float defaultMicroRoughness = 0.02f;
	float densityPerUv = 512.0f;
	uint32_t maxLodLevels = 12u;
	float vmfMinKappa = 0.5f;
	float vmfMaxKappa = 100000.0f;
	float minNdotV = 1.0e-6f;
	float leanScale = 1.0f;

	// 3. Correlated Non-Exponential Volumetrics & 4-Band Spectral SSS defaults.
	float heroWavelength0Nm = 650.0f;
	float heroWavelength1Nm = 550.0f;
	float heroWavelength2Nm = 490.0f;
	float heroWavelength3Nm = 450.0f;
	float alphaBeerThreshold = 0.01f;
	float minMfpMm = 0.001f;

	// 4. Prismatic Shell-Space Ray-Marched Micro-Displacement defaults.
	uint32_t coarseSteps = 16u;
	uint32_t binarySteps = 6u;
	uint32_t shadowSteps = 16u;
	float minViewZ = 0.001f;
	float minLightZ = 0.001f;

	// Feature enables.
	bool enableYarnPlyCloth = true;
	bool enableMicroGlintsVmf = true;
	bool enableCorrelatedVolumetricsSss = true;
	bool enablePrismaticShellRelief = true;

	[[nodiscard]] bool operator==( const MicroFiberGlintsVolumetricsAndShellReliefConfig& ) const noexcept = default;

	[[nodiscard]] static engine::core::ConfigResult<MicroFiberGlintsVolumetricsAndShellReliefConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );

		MicroFiberGlintsVolumetricsAndShellReliefConfig c{};
		c.enabled = r.requireBool( "enabled" );

		r.requireObject( "limits", [&]( engine::core::ConfigReader& lr ) {
			c.maxYarnClothSamples = lr.requireUintAtLeast( "max_yarn_cloth_samples", 1u, 4194304u );
			c.maxMicroGlintSamples = lr.requireUintAtLeast( "max_micro_glint_samples", 1u, 4194304u );
			c.maxVolSssSamples = lr.requireUintAtLeast( "max_vol_sss_samples", 1u, 4194304u );
			c.maxShellReliefSamples = lr.requireUintAtLeast( "max_shell_relief_samples", 1u, 4194304u );
		} );

		r.requireObject( "yarn_ply_cloth", [&]( engine::core::ConfigReader& yr ) {
			c.airIor = yr.requireFloat( "air_ior", 1.0f, 1.2f );
			c.defaultFiberIor = yr.requireFloat( "default_fiber_ior", 1.1f, 2.5f );
			c.defaultWaterIor = yr.requireFloat( "default_water_ior", 1.1f, 2.0f );
			c.wetRoughnessFloor = yr.requireFloat( "wet_roughness_floor", 0.01f, 0.5f );
			c.wetClumpTightening = yr.requireFloat( "wet_clump_tightening", 0.0f, 0.95f );
			c.maxFlyawayRimWeight = yr.requireFloat( "max_flyaway_rim_weight", 0.0f, 1.0f );
			c.energyConservationCeiling = yr.requireFloat( "energy_conservation_ceiling", 0.5f, 1.005f );
		} );

		r.requireObject( "micro_glints_vmf", [&]( engine::core::ConfigReader& gr ) {
			c.defaultBaseRoughness = gr.requireFloat( "default_base_roughness", 0.02f, 1.0f );
			c.defaultMicroRoughness = gr.requireFloat( "default_micro_roughness", 0.002f, 1.0f );
			c.densityPerUv = gr.requireFloatAtLeast( "density_per_uv", 1.0f, 1.0e6f );
			c.maxLodLevels = gr.requireUint( "max_lod_levels", 2u, 20u );
			c.vmfMinKappa = gr.requireFloat( "vmf_min_kappa", 0.05f, 100.0f );
			c.vmfMaxKappa = gr.requireFloatAtLeast( "vmf_max_kappa", 10.0f, 1.0e8f );
			if ( gr.ok() && c.vmfMaxKappa <= c.vmfMinKappa ) {
				gr.fail( engine::core::ConfigErrorCode::RangeViolation, "vmf_max_kappa",
						 "vmf_max_kappa must exceed vmf_min_kappa" );
			}
			c.minNdotV = gr.requireFloat( "min_ndotv", 1.0e-7f, 1.0e-3f );
			c.leanScale = gr.requireFloatAtLeast( "lean_scale", 0.0f, 16.0f );
		} );

		r.requireObject( "correlated_volumetrics_sss", [&]( engine::core::ConfigReader& vr ) {
			c.heroWavelength0Nm = vr.requireFloat( "hero_wavelength_0_nm", 580.0f, 780.0f );
			c.heroWavelength1Nm = vr.requireFloat( "hero_wavelength_1_nm", 510.0f, 620.0f );
			c.heroWavelength2Nm = vr.requireFloat( "hero_wavelength_2_nm", 460.0f, 540.0f );
			c.heroWavelength3Nm = vr.requireFloat( "hero_wavelength_3_nm", 380.0f, 490.0f );
			if ( vr.ok() && !( c.heroWavelength0Nm > c.heroWavelength1Nm &&
							   c.heroWavelength1Nm > c.heroWavelength2Nm &&
							   c.heroWavelength2Nm > c.heroWavelength3Nm ) ) {
				vr.fail( engine::core::ConfigErrorCode::RangeViolation, "hero_wavelength_0_nm",
						 "hero wavelengths must strictly descend: w0 > w1 > w2 > w3" );
			}
			c.alphaBeerThreshold = vr.requireFloat( "alpha_beer_threshold", 1.0e-5f, 0.05f );
			c.minMfpMm = vr.requireFloat( "min_mfp_mm", 1.0e-5f, 0.1f );
		} );

		r.requireObject( "prismatic_shell_relief", [&]( engine::core::ConfigReader& sr ) {
			c.coarseSteps = sr.requireUint( "coarse_steps", 1u, 16u );
			c.binarySteps = sr.requireUint( "binary_steps", 1u, 6u );
			c.shadowSteps = sr.requireUint( "shadow_steps", 1u, 16u );
			c.minViewZ = sr.requireFloat( "min_view_z", 1.0e-4f, 0.1f );
			c.minLightZ = sr.requireFloat( "min_light_z", 1.0e-4f, 0.1f );
		} );

		r.requireObject( "features", [&]( engine::core::ConfigReader& fr ) {
			c.enableYarnPlyCloth = fr.requireBool( "enable_yarn_ply_cloth" );
			c.enableMicroGlintsVmf = fr.requireBool( "enable_micro_glints_vmf" );
			c.enableCorrelatedVolumetricsSss = fr.requireBool( "enable_correlated_volumetrics_sss" );
			c.enablePrismaticShellRelief = fr.requireBool( "enable_prismatic_shell_relief" );
		} );

		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<MicroFiberGlintsVolumetricsAndShellReliefConfig>( std::move( st ).error() );
		}
		return engine::core::configOk<MicroFiberGlintsVolumetricsAndShellReliefConfig>( c );
	}

	[[nodiscard]] static engine::core::ConfigResult<const MicroFiberGlintsVolumetricsAndShellReliefConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<MicroFiberGlintsVolumetricsAndShellReliefConfig>(
			"Shaders/Frontier/MicroFiberGlintsVolumetricsAndShellRelief" );
	}
};

// ============================================================================
// Memory Footprint Accounting & Default Uniform Factories
// ============================================================================

struct MicroFiberGlintsVolumetricsAndShellReliefMemoryFootprint {
	size_t yarnClothBytes = 0u;
	size_t microGlintBytes = 0u;
	size_t volSssBytes = 0u;
	size_t shellReliefBytes = 0u;
	size_t uniformBytes = 0u;
	size_t totalGpuBytes = 0u;
};

[[nodiscard]] inline MicroFiberGlintsVolumetricsAndShellReliefMemoryFootprint
computeMicroFiberGlintsVolumetricsAndShellReliefMemoryFootprint(
	const MicroFiberGlintsVolumetricsAndShellReliefConfig& cfg ) noexcept {
	MicroFiberGlintsVolumetricsAndShellReliefMemoryFootprint m{};
	if ( !cfg.enabled ) {
		return m;
	}
	m.yarnClothBytes = static_cast<size_t>( cfg.maxYarnClothSamples ) *
					   ( sizeof( YarnPlyClothEvalInput ) + sizeof( YarnPlyClothEvalOutput ) );
	m.microGlintBytes = static_cast<size_t>( cfg.maxMicroGlintSamples ) *
						( sizeof( MicroGlintVmfEvalInput ) + sizeof( MicroGlintVmfEvalOutput ) );
	m.volSssBytes = static_cast<size_t>( cfg.maxVolSssSamples ) *
					( sizeof( CorrelatedVolSssEvalInput ) + sizeof( CorrelatedVolSssEvalOutput ) );
	m.shellReliefBytes = static_cast<size_t>( cfg.maxShellReliefSamples ) *
						 ( sizeof( PrismaticShellReliefInput ) + sizeof( PrismaticShellReliefOutput ) );
	m.uniformBytes = sizeof( YarnPlyClothUniforms ) + sizeof( MicroGlintVmfUniforms ) +
					 sizeof( CorrelatedVolSssUniforms ) + sizeof( PrismaticShellReliefUniforms );
	m.totalGpuBytes = m.yarnClothBytes + m.microGlintBytes + m.volSssBytes + m.shellReliefBytes + m.uniformBytes;
	return m;
}

[[nodiscard]] inline YarnPlyClothUniforms
makeDefaultYarnPlyClothUniforms( const MicroFiberGlintsVolumetricsAndShellReliefConfig& cfg ) noexcept {
	YarnPlyClothUniforms u{};
	u.sampleCount = 0u;
	u.flags = kYarnFlagAll;
	u.airIor = cfg.airIor;
	u.energyConservationCeiling = cfg.energyConservationCeiling;
	u.wetRoughnessFloor = cfg.wetRoughnessFloor;
	u.wetClumpTightening = cfg.wetClumpTightening;
	u.maxFlyawayRimWeight = cfg.maxFlyawayRimWeight;
	u.pad0 = 0.0f;
	return u;
}

[[nodiscard]] inline MicroGlintVmfUniforms
makeDefaultMicroGlintVmfUniforms( const MicroFiberGlintsVolumetricsAndShellReliefConfig& cfg ) noexcept {
	MicroGlintVmfUniforms u{};
	u.sampleCount = 0u;
	u.maxLodLevels = cfg.maxLodLevels;
	u.flags = kGlintFlagAll;
	u.seedOffset = 0u;
	u.defaultBaseRoughness = cfg.defaultBaseRoughness;
	u.defaultMicroRoughness = cfg.defaultMicroRoughness;
	u.densityPerUv = cfg.densityPerUv;
	u.vmfMinKappa = cfg.vmfMinKappa;
	u.vmfMaxKappa = cfg.vmfMaxKappa;
	u.minNdotV = cfg.minNdotV;
	u.leanScale = cfg.leanScale;
	u.pad0 = 0.0f;
	return u;
}

[[nodiscard]] inline CorrelatedVolSssUniforms
makeDefaultCorrelatedVolSssUniforms( const MicroFiberGlintsVolumetricsAndShellReliefConfig& cfg ) noexcept {
	CorrelatedVolSssUniforms u{};
	u.sampleCount = 0u;
	u.flags = kVolSssFlagAll;
	u.alphaBeerThreshold = cfg.alphaBeerThreshold;
	u.minMfpMm = cfg.minMfpMm;
	u.heroWavelengthsNm = simd_make_float4( cfg.heroWavelength0Nm, cfg.heroWavelength1Nm, cfg.heroWavelength2Nm,
											cfg.heroWavelength3Nm );
	return u;
}

[[nodiscard]] inline PrismaticShellReliefUniforms
makeDefaultPrismaticShellReliefUniforms( const MicroFiberGlintsVolumetricsAndShellReliefConfig& cfg ) noexcept {
	PrismaticShellReliefUniforms u{};
	u.sampleCount = 0u;
	u.coarseSteps = cfg.coarseSteps;
	u.binarySteps = cfg.binarySteps;
	u.shadowSteps = cfg.shadowSteps;
	u.flags = kShellFlagAll;
	u.minViewZ = cfg.minViewZ;
	u.minLightZ = cfg.minLightZ;
	u.pad0 = 0.0f;
	return u;
}

// ============================================================================
// Dedicated C++20 Optical Evaluators (Single-Source-of-Truth with Metal 3.1)
// ============================================================================

class YarnPlyMicroClothEvaluator {
	YarnPlyClothUniforms uniforms_{};

public:
	explicit YarnPlyMicroClothEvaluator( const MicroFiberGlintsVolumetricsAndShellReliefConfig& cfg ) noexcept
		: uniforms_( makeDefaultYarnPlyClothUniforms( cfg ) ) {}

	explicit YarnPlyMicroClothEvaluator( const YarnPlyClothUniforms& uniforms ) noexcept : uniforms_( uniforms ) {}

	[[nodiscard]] const YarnPlyClothUniforms& uniforms() const noexcept { return uniforms_; }

	void setUniforms( const YarnPlyClothUniforms& uniforms ) noexcept { uniforms_ = uniforms; }

	[[nodiscard]] YarnPlyClothEvalOutput evaluate( const YarnPlyClothEvalInput& input ) const noexcept {
		return evalYarnPlyMicroCloth( input, uniforms_ );
	}

	void evaluateBatch( std::span<const YarnPlyClothEvalInput> inputs,
						std::span<YarnPlyClothEvalOutput> outputs ) const noexcept {
		const size_t n = std::min( inputs.size(), outputs.size() );
		for ( size_t i = 0u; i < n; ++i ) {
			outputs[i] = evalYarnPlyMicroCloth( inputs[i], uniforms_ );
		}
	}

	// Deterministic midpoint hemispherical quadrature of directional-hemispherical reflectance
	// rho_dh(V) = integral_{Omega+} f_cloth(V, L) * cos(theta_L) dOmega_L (zero heap allocations).
	[[nodiscard]] MfgvsF3 integrateDirectionalHemisphericalAlbedo( const YarnPlyClothEvalInput& baseInput,
																   uint32_t thetaSteps = 48u,
																   uint32_t phiSteps = 64u ) const noexcept {
		const uint32_t nt = std::max<uint32_t>( thetaSteps, 8u );
		const uint32_t np = std::max<uint32_t>( phiSteps, 16u );
		const double dTheta = ( 0.5 * static_cast<double>( kMfgvsPi ) ) / static_cast<double>( nt );
		const double dPhi = static_cast<double>( kMfgvsTwoPi ) / static_cast<double>( np );

		double sumR = 0.0;
		double sumG = 0.0;
		double sumB = 0.0;
		YarnPlyClothEvalInput probe = baseInput;

		for ( uint32_t it = 0u; it < nt; ++it ) {
			const double theta = ( static_cast<double>( it ) + 0.5 ) * dTheta;
			const double sinT = std::sin( theta );
			const double cosT = std::cos( theta );
			const double dOmega = sinT * dTheta * dPhi;
			for ( uint32_t ip = 0u; ip < np; ++ip ) {
				const double phi = ( static_cast<double>( ip ) + 0.5 ) * dPhi;
				probe.lightTangent = simd_make_float4( static_cast<float>( sinT * std::cos( phi ) ),
													   static_cast<float>( sinT * std::sin( phi ) ),
													   static_cast<float>( cosT ), baseInput.lightTangent.w );
				const YarnPlyClothEvalOutput o = evalYarnPlyMicroCloth( probe, uniforms_ );
				sumR += static_cast<double>( o.totalBrdfCos.x ) * dOmega;
				sumG += static_cast<double>( o.totalBrdfCos.y ) * dOmega;
				sumB += static_cast<double>( o.totalBrdfCos.z ) * dOmega;
			}
		}
		return simd_make_float3( static_cast<float>( sumR ), static_cast<float>( sumG ),
								 static_cast<float>( sumB ) );
	}
};

class MicroGlintVmfEvaluator {
	MicroGlintVmfUniforms uniforms_{};

public:
	explicit MicroGlintVmfEvaluator( const MicroFiberGlintsVolumetricsAndShellReliefConfig& cfg ) noexcept
		: uniforms_( makeDefaultMicroGlintVmfUniforms( cfg ) ) {}

	explicit MicroGlintVmfEvaluator( const MicroGlintVmfUniforms& uniforms ) noexcept : uniforms_( uniforms ) {}

	[[nodiscard]] const MicroGlintVmfUniforms& uniforms() const noexcept { return uniforms_; }

	void setUniforms( const MicroGlintVmfUniforms& uniforms ) noexcept { uniforms_ = uniforms; }

	[[nodiscard]] MicroGlintVmfEvalOutput evaluate( const MicroGlintVmfEvalInput& input ) const noexcept {
		return evalMicroGlintVmf( input, uniforms_ );
	}

	void evaluateBatch( std::span<const MicroGlintVmfEvalInput> inputs,
						std::span<MicroGlintVmfEvalOutput> outputs ) const noexcept {
		const size_t n = std::min( inputs.size(), outputs.size() );
		for ( size_t i = 0u; i < n; ++i ) {
			outputs[i] = evalMicroGlintVmf( inputs[i], uniforms_ );
		}
	}
};

class CorrelatedVolumeAndSpectralSssEvaluator {
	CorrelatedVolSssUniforms uniforms_{};

public:
	explicit CorrelatedVolumeAndSpectralSssEvaluator(
		const MicroFiberGlintsVolumetricsAndShellReliefConfig& cfg ) noexcept
		: uniforms_( makeDefaultCorrelatedVolSssUniforms( cfg ) ) {}

	explicit CorrelatedVolumeAndSpectralSssEvaluator( const CorrelatedVolSssUniforms& uniforms ) noexcept
		: uniforms_( uniforms ) {}

	[[nodiscard]] const CorrelatedVolSssUniforms& uniforms() const noexcept { return uniforms_; }

	void setUniforms( const CorrelatedVolSssUniforms& uniforms ) noexcept { uniforms_ = uniforms; }

	[[nodiscard]] float transmittance( float opticalDepthTau, float clumpinessAlpha ) const noexcept {
		return evalCorrelatedTransmittance( opticalDepthTau, clumpinessAlpha, uniforms_.alphaBeerThreshold );
	}

	[[nodiscard]] CorrelatedVolSssEvalOutput evaluate( const CorrelatedVolSssEvalInput& input ) const noexcept {
		return evalCorrelatedVolumeAndSpectralSss( input, uniforms_ );
	}

	void evaluateBatch( std::span<const CorrelatedVolSssEvalInput> inputs,
						std::span<CorrelatedVolSssEvalOutput> outputs ) const noexcept {
		const size_t n = std::min( inputs.size(), outputs.size() );
		for ( size_t i = 0u; i < n; ++i ) {
			outputs[i] = evalCorrelatedVolumeAndSpectralSss( inputs[i], uniforms_ );
		}
	}
};

class PrismaticShellReliefEvaluator {
	PrismaticShellReliefUniforms uniforms_{};

public:
	explicit PrismaticShellReliefEvaluator( const MicroFiberGlintsVolumetricsAndShellReliefConfig& cfg ) noexcept
		: uniforms_( makeDefaultPrismaticShellReliefUniforms( cfg ) ) {}

	explicit PrismaticShellReliefEvaluator( const PrismaticShellReliefUniforms& uniforms ) noexcept
		: uniforms_( uniforms ) {}

	[[nodiscard]] const PrismaticShellReliefUniforms& uniforms() const noexcept { return uniforms_; }

	void setUniforms( const PrismaticShellReliefUniforms& uniforms ) noexcept { uniforms_ = uniforms; }

	[[nodiscard]] PrismaticShellReliefOutput evaluate( const PrismaticShellReliefInput& input ) const noexcept {
		return evalPrismaticShellRelief( input, uniforms_ );
	}

	void evaluateBatch( std::span<const PrismaticShellReliefInput> inputs,
						std::span<PrismaticShellReliefOutput> outputs ) const noexcept {
		const size_t n = std::min( inputs.size(), outputs.size() );
		for ( size_t i = 0u; i < n; ++i ) {
			outputs[i] = evalPrismaticShellRelief( inputs[i], uniforms_ );
		}
	}
};

// ============================================================================
// Pre-Allocated Zero-Steady-State-Allocation Host Batch Engine
// ============================================================================

class MicroFiberGlintsVolumetricsAndShellReliefEngine {
	MicroFiberGlintsVolumetricsAndShellReliefConfig cfg_{};
	bool active_ = false;

	std::vector<YarnPlyClothEvalInput> yarnInputs_{};
	std::vector<YarnPlyClothEvalOutput> yarnOutputs_{};
	uint32_t activeYarnCount_ = 0u;

	std::vector<MicroGlintVmfEvalInput> glintInputs_{};
	std::vector<MicroGlintVmfEvalOutput> glintOutputs_{};
	uint32_t activeGlintCount_ = 0u;

	std::vector<CorrelatedVolSssEvalInput> volSssInputs_{};
	std::vector<CorrelatedVolSssEvalOutput> volSssOutputs_{};
	uint32_t activeVolSssCount_ = 0u;

	std::vector<PrismaticShellReliefInput> shellInputs_{};
	std::vector<PrismaticShellReliefOutput> shellOutputs_{};
	uint32_t activeShellCount_ = 0u;

public:
	explicit MicroFiberGlintsVolumetricsAndShellReliefEngine(
		const MicroFiberGlintsVolumetricsAndShellReliefConfig& cfg )
		: cfg_( cfg ), active_( cfg.enabled ) {
		if ( !active_ ) {
			return;
		}
		yarnInputs_.resize( cfg_.maxYarnClothSamples );
		yarnOutputs_.resize( cfg_.maxYarnClothSamples );
		glintInputs_.resize( cfg_.maxMicroGlintSamples );
		glintOutputs_.resize( cfg_.maxMicroGlintSamples );
		volSssInputs_.resize( cfg_.maxVolSssSamples );
		volSssOutputs_.resize( cfg_.maxVolSssSamples );
		shellInputs_.resize( cfg_.maxShellReliefSamples );
		shellOutputs_.resize( cfg_.maxShellReliefSamples );
	}

	[[nodiscard]] bool isActive() const noexcept { return active_; }
	[[nodiscard]] const MicroFiberGlintsVolumetricsAndShellReliefConfig& config() const noexcept { return cfg_; }

	[[nodiscard]] size_t allocatedCpuBytes() const noexcept {
		return yarnInputs_.capacity() * sizeof( YarnPlyClothEvalInput ) +
			   yarnOutputs_.capacity() * sizeof( YarnPlyClothEvalOutput ) +
			   glintInputs_.capacity() * sizeof( MicroGlintVmfEvalInput ) +
			   glintOutputs_.capacity() * sizeof( MicroGlintVmfEvalOutput ) +
			   volSssInputs_.capacity() * sizeof( CorrelatedVolSssEvalInput ) +
			   volSssOutputs_.capacity() * sizeof( CorrelatedVolSssEvalOutput ) +
			   shellInputs_.capacity() * sizeof( PrismaticShellReliefInput ) +
			   shellOutputs_.capacity() * sizeof( PrismaticShellReliefOutput );
	}

	void setYarnClothInputs( std::span<const YarnPlyClothEvalInput> items ) noexcept {
		if ( !active_ ) {
			activeYarnCount_ = 0u;
			return;
		}
		activeYarnCount_ =
			std::min<uint32_t>( static_cast<uint32_t>( items.size() ), cfg_.maxYarnClothSamples );
		if ( activeYarnCount_ > 0u ) {
			std::memcpy( yarnInputs_.data(), items.data(), activeYarnCount_ * sizeof( YarnPlyClothEvalInput ) );
		}
	}

	void setMicroGlintInputs( std::span<const MicroGlintVmfEvalInput> items ) noexcept {
		if ( !active_ ) {
			activeGlintCount_ = 0u;
			return;
		}
		activeGlintCount_ =
			std::min<uint32_t>( static_cast<uint32_t>( items.size() ), cfg_.maxMicroGlintSamples );
		if ( activeGlintCount_ > 0u ) {
			std::memcpy( glintInputs_.data(), items.data(), activeGlintCount_ * sizeof( MicroGlintVmfEvalInput ) );
		}
	}

	void setVolSssInputs( std::span<const CorrelatedVolSssEvalInput> items ) noexcept {
		if ( !active_ ) {
			activeVolSssCount_ = 0u;
			return;
		}
		activeVolSssCount_ =
			std::min<uint32_t>( static_cast<uint32_t>( items.size() ), cfg_.maxVolSssSamples );
		if ( activeVolSssCount_ > 0u ) {
			std::memcpy( volSssInputs_.data(), items.data(),
						 activeVolSssCount_ * sizeof( CorrelatedVolSssEvalInput ) );
		}
	}

	void setShellReliefInputs( std::span<const PrismaticShellReliefInput> items ) noexcept {
		if ( !active_ ) {
			activeShellCount_ = 0u;
			return;
		}
		activeShellCount_ =
			std::min<uint32_t>( static_cast<uint32_t>( items.size() ), cfg_.maxShellReliefSamples );
		if ( activeShellCount_ > 0u ) {
			std::memcpy( shellInputs_.data(), items.data(),
						 activeShellCount_ * sizeof( PrismaticShellReliefInput ) );
		}
	}

	[[nodiscard]] std::span<const YarnPlyClothEvalInput> yarnClothInputs() const noexcept {
		return { yarnInputs_.data(), activeYarnCount_ };
	}
	[[nodiscard]] std::span<const YarnPlyClothEvalOutput> yarnClothOutputs() const noexcept {
		return { yarnOutputs_.data(), activeYarnCount_ };
	}
	[[nodiscard]] std::span<YarnPlyClothEvalOutput> mutableYarnClothOutputs() noexcept {
		return { yarnOutputs_.data(), yarnOutputs_.size() };
	}
	void setActiveYarnCount( uint32_t n ) noexcept {
		activeYarnCount_ = active_ ? std::min<uint32_t>( n, cfg_.maxYarnClothSamples ) : 0u;
	}

	[[nodiscard]] std::span<const MicroGlintVmfEvalInput> microGlintInputs() const noexcept {
		return { glintInputs_.data(), activeGlintCount_ };
	}
	[[nodiscard]] std::span<const MicroGlintVmfEvalOutput> microGlintOutputs() const noexcept {
		return { glintOutputs_.data(), activeGlintCount_ };
	}
	[[nodiscard]] std::span<MicroGlintVmfEvalOutput> mutableMicroGlintOutputs() noexcept {
		return { glintOutputs_.data(), glintOutputs_.size() };
	}
	void setActiveGlintCount( uint32_t n ) noexcept {
		activeGlintCount_ = active_ ? std::min<uint32_t>( n, cfg_.maxMicroGlintSamples ) : 0u;
	}

	[[nodiscard]] std::span<const CorrelatedVolSssEvalInput> volSssInputs() const noexcept {
		return { volSssInputs_.data(), activeVolSssCount_ };
	}
	[[nodiscard]] std::span<const CorrelatedVolSssEvalOutput> volSssOutputs() const noexcept {
		return { volSssOutputs_.data(), activeVolSssCount_ };
	}
	[[nodiscard]] std::span<CorrelatedVolSssEvalOutput> mutableVolSssOutputs() noexcept {
		return { volSssOutputs_.data(), volSssOutputs_.size() };
	}
	void setActiveVolSssCount( uint32_t n ) noexcept {
		activeVolSssCount_ = active_ ? std::min<uint32_t>( n, cfg_.maxVolSssSamples ) : 0u;
	}

	[[nodiscard]] std::span<const PrismaticShellReliefInput> shellReliefInputs() const noexcept {
		return { shellInputs_.data(), activeShellCount_ };
	}
	[[nodiscard]] std::span<const PrismaticShellReliefOutput> shellReliefOutputs() const noexcept {
		return { shellOutputs_.data(), activeShellCount_ };
	}
	[[nodiscard]] std::span<PrismaticShellReliefOutput> mutableShellReliefOutputs() noexcept {
		return { shellOutputs_.data(), shellOutputs_.size() };
	}
	void setActiveShellCount( uint32_t n ) noexcept {
		activeShellCount_ = active_ ? std::min<uint32_t>( n, cfg_.maxShellReliefSamples ) : 0u;
	}

	void stepYarnClothCpu( YarnPlyClothUniforms u ) noexcept {
		if ( !active_ || !cfg_.enableYarnPlyCloth || activeYarnCount_ == 0u ) {
			return;
		}
		u.sampleCount = activeYarnCount_;
		YarnPlyMicroClothEvaluator eval( u );
		eval.evaluateBatch( { yarnInputs_.data(), activeYarnCount_ }, { yarnOutputs_.data(), activeYarnCount_ } );
	}

	void stepMicroGlintCpu( MicroGlintVmfUniforms u ) noexcept {
		if ( !active_ || !cfg_.enableMicroGlintsVmf || activeGlintCount_ == 0u ) {
			return;
		}
		u.sampleCount = activeGlintCount_;
		MicroGlintVmfEvaluator eval( u );
		eval.evaluateBatch( { glintInputs_.data(), activeGlintCount_ }, { glintOutputs_.data(), activeGlintCount_ } );
	}

	void stepVolSssCpu( CorrelatedVolSssUniforms u ) noexcept {
		if ( !active_ || !cfg_.enableCorrelatedVolumetricsSss || activeVolSssCount_ == 0u ) {
			return;
		}
		u.sampleCount = activeVolSssCount_;
		CorrelatedVolumeAndSpectralSssEvaluator eval( u );
		eval.evaluateBatch( { volSssInputs_.data(), activeVolSssCount_ },
							{ volSssOutputs_.data(), activeVolSssCount_ } );
	}

	void stepShellReliefCpu( PrismaticShellReliefUniforms u ) noexcept {
		if ( !active_ || !cfg_.enablePrismaticShellRelief || activeShellCount_ == 0u ) {
			return;
		}
		u.sampleCount = activeShellCount_;
		PrismaticShellReliefEvaluator eval( u );
		eval.evaluateBatch( { shellInputs_.data(), activeShellCount_ }, { shellOutputs_.data(), activeShellCount_ } );
	}

	void stepAllCpu( const YarnPlyClothUniforms& yarnU, const MicroGlintVmfUniforms& glintU,
					 const CorrelatedVolSssUniforms& volU, const PrismaticShellReliefUniforms& shellU ) noexcept {
		stepYarnClothCpu( yarnU );
		stepMicroGlintCpu( glintU );
		stepVolSssCpu( volU );
		stepShellReliefCpu( shellU );
	}

	[[nodiscard]] bool hasAnyNonFinite() const noexcept {
		if ( !active_ ) {
			return false;
		}
		auto finite4 = []( MfgvsF4 v ) noexcept {
			return std::isfinite( v.x ) && std::isfinite( v.y ) && std::isfinite( v.z ) && std::isfinite( v.w );
		};
		for ( uint32_t i = 0u; i < activeYarnCount_; ++i ) {
			const YarnPlyClothEvalOutput& o = yarnOutputs_[i];
			if ( !finite4( o.totalBrdfCos ) || !finite4( o.diffuseComponent ) || !finite4( o.specularComponent ) ||
				 !finite4( o.flyawaySheenComponent ) ) {
				return true;
			}
		}
		for ( uint32_t i = 0u; i < activeGlintCount_; ++i ) {
			const MicroGlintVmfEvalOutput& o = glintOutputs_[i];
			if ( !finite4( o.ndfAndBrdf ) || !finite4( o.vmfDiagnostics ) || !finite4( o.statDiagnostics ) ) {
				return true;
			}
		}
		for ( uint32_t i = 0u; i < activeVolSssCount_; ++i ) {
			const CorrelatedVolSssEvalOutput& o = volSssOutputs_[i];
			if ( !finite4( o.volTransmittance ) || !finite4( o.sssReflectance4Band ) ||
				 !finite4( o.sssBacklitTrans4Band ) || !finite4( o.sssMfp4BandMm ) ||
				 !finite4( o.sssLinearRgbAndEnergy ) ) {
				return true;
			}
		}
		for ( uint32_t i = 0u; i < activeShellCount_; ++i ) {
			const PrismaticShellReliefOutput& o = shellOutputs_[i];
			if ( !finite4( o.hitUvDepthShadow ) || !finite4( o.perturbedNormalAndDepth ) ||
				 !std::isfinite( o.rayExitParamT ) ) {
				return true;
			}
		}
		return false;
	}
};

// ============================================================================
// Metal 3.1 GPU Compute Engine (Strictly Isolated Under __OBJC__ && __APPLE__)
// ============================================================================
#if defined( __OBJC__ ) && defined( __APPLE__ )

[[nodiscard]] inline std::string
loadMergedMicroFiberGlintsVolumetricsAndShellReliefMetalSource( const std::filesystem::path& orraRoot ) {
	auto readStripPragmaOnce = []( const std::filesystem::path& p ) {
		std::ifstream f( p );
		if ( !f.good() ) {
			throw std::runtime_error(
				"MicroFiberGlintsVolumetricsAndShellRelief: unable to open Metal source " + p.string() );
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
	merged += readStripPragmaOnce( orraRoot / "Engine/Render/Diagnostics/OrraSharedMath.h" );
	merged += "\n";
	merged += readStripPragmaOnce(
		orraRoot / "Engine/Shaders/Frontier/MicroFiberGlintsVolumetricsAndShellRelief.h" );
	merged += "\n#line 1\n";
	merged += readStripPragmaOnce(
		orraRoot / "Engine/Shaders/Frontier/MicroFiberGlintsVolumetricsAndShellRelief.metal" );
	return merged;
}

class MicroFiberGlintsVolumetricsAndShellReliefGpuEngine {
	id<MTLDevice> gpu_ = nil;
	id<MTLCommandQueue> queue_ = nil;
	id<MTLComputePipelineState> pYarnCloth_ = nil;
	id<MTLComputePipelineState> pMicroGlint_ = nil;
	id<MTLComputePipelineState> pVolSss_ = nil;
	id<MTLComputePipelineState> pShellRelief_ = nil;

	id<MTLBuffer> bufYarnIn_ = nil;
	id<MTLBuffer> bufYarnOut_ = nil;
	id<MTLBuffer> bufGlintIn_ = nil;
	id<MTLBuffer> bufGlintOut_ = nil;
	id<MTLBuffer> bufVolSssIn_ = nil;
	id<MTLBuffer> bufVolSssOut_ = nil;
	id<MTLBuffer> bufShellIn_ = nil;
	id<MTLBuffer> bufShellOut_ = nil;

	MicroFiberGlintsVolumetricsAndShellReliefConfig cfg_{};
	uint32_t uploadedYarnCount_ = 0u;
	uint32_t uploadedGlintCount_ = 0u;
	uint32_t uploadedVolSssCount_ = 0u;
	uint32_t uploadedShellCount_ = 0u;
	bool initialized_ = false;

	static id<MTLComputePipelineState> makePipe( id<MTLDevice> dev, id<MTLLibrary> lib, const char* name ) {
		id<MTLFunction> fn = [lib newFunctionWithName:[NSString stringWithUTF8String:name]];
		if ( fn == nil ) {
			throw std::runtime_error(
				std::string( "MicroFiberGlintsVolumetricsAndShellReliefGpuEngine: missing Metal kernel " ) + name );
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

public:
	MicroFiberGlintsVolumetricsAndShellReliefGpuEngine() noexcept = default;
	MicroFiberGlintsVolumetricsAndShellReliefGpuEngine(
		const MicroFiberGlintsVolumetricsAndShellReliefGpuEngine& ) = delete;
	MicroFiberGlintsVolumetricsAndShellReliefGpuEngine&
	operator=( const MicroFiberGlintsVolumetricsAndShellReliefGpuEngine& ) = delete;

	void init( id<MTLDevice> dev, id<MTLCommandQueue> q, id<MTLLibrary> lib,
			   const MicroFiberGlintsVolumetricsAndShellReliefConfig& cfg ) {
		shutdown();
		cfg_ = cfg;
		if ( !cfg.enabled ) {
			return;
		}
		if ( dev == nil || q == nil || lib == nil ) {
			throw std::invalid_argument(
				"MicroFiberGlintsVolumetricsAndShellReliefGpuEngine::init: nil Metal device/queue/library" );
		}

		gpu_ = dev;
		queue_ = q;
		pYarnCloth_ = makePipe( dev, lib, "evalYarnPlyMicroClothKernel" );
		pMicroGlint_ = makePipe( dev, lib, "evalMicroGlintVmfKernel" );
		pVolSss_ = makePipe( dev, lib, "evalCorrelatedVolumeAndSpectralSssKernel" );
		pShellRelief_ = makePipe( dev, lib, "evalPrismaticShellReliefKernel" );

		const MTLResourceOptions shrd = MTLResourceStorageModeShared;
		bufYarnIn_ = [dev newBufferWithLength:static_cast<size_t>( cfg.maxYarnClothSamples ) *
											  sizeof( YarnPlyClothEvalInput )
									  options:shrd];
		bufYarnOut_ = [dev newBufferWithLength:static_cast<size_t>( cfg.maxYarnClothSamples ) *
											   sizeof( YarnPlyClothEvalOutput )
									   options:shrd];
		bufGlintIn_ = [dev newBufferWithLength:static_cast<size_t>( cfg.maxMicroGlintSamples ) *
											   sizeof( MicroGlintVmfEvalInput )
									   options:shrd];
		bufGlintOut_ = [dev newBufferWithLength:static_cast<size_t>( cfg.maxMicroGlintSamples ) *
												sizeof( MicroGlintVmfEvalOutput )
										options:shrd];
		bufVolSssIn_ = [dev newBufferWithLength:static_cast<size_t>( cfg.maxVolSssSamples ) *
												sizeof( CorrelatedVolSssEvalInput )
										options:shrd];
		bufVolSssOut_ = [dev newBufferWithLength:static_cast<size_t>( cfg.maxVolSssSamples ) *
												 sizeof( CorrelatedVolSssEvalOutput )
										 options:shrd];
		bufShellIn_ = [dev newBufferWithLength:static_cast<size_t>( cfg.maxShellReliefSamples ) *
											   sizeof( PrismaticShellReliefInput )
									   options:shrd];
		bufShellOut_ = [dev newBufferWithLength:static_cast<size_t>( cfg.maxShellReliefSamples ) *
												sizeof( PrismaticShellReliefOutput )
										options:shrd];

		if ( bufYarnIn_ == nil || bufYarnOut_ == nil || bufGlintIn_ == nil || bufGlintOut_ == nil ||
			 bufVolSssIn_ == nil || bufVolSssOut_ == nil || bufShellIn_ == nil || bufShellOut_ == nil ) {
			shutdown();
			throw std::runtime_error(
				"MicroFiberGlintsVolumetricsAndShellReliefGpuEngine::init: MTLBuffer allocation failed" );
		}

		bufYarnIn_.label = @"OrraMetal.ShadersFrontier.YarnPlyClothIn";
		bufYarnOut_.label = @"OrraMetal.ShadersFrontier.YarnPlyClothOut";
		bufGlintIn_.label = @"OrraMetal.ShadersFrontier.MicroGlintVmfIn";
		bufGlintOut_.label = @"OrraMetal.ShadersFrontier.MicroGlintVmfOut";
		bufVolSssIn_.label = @"OrraMetal.ShadersFrontier.CorrelatedVolSssIn";
		bufVolSssOut_.label = @"OrraMetal.ShadersFrontier.CorrelatedVolSssOut";
		bufShellIn_.label = @"OrraMetal.ShadersFrontier.PrismaticShellReliefIn";
		bufShellOut_.label = @"OrraMetal.ShadersFrontier.PrismaticShellReliefOut";

		initialized_ = true;
	}

	void shutdown() noexcept {
		gpu_ = nil;
		queue_ = nil;
		pYarnCloth_ = nil;
		pMicroGlint_ = nil;
		pVolSss_ = nil;
		pShellRelief_ = nil;
		bufYarnIn_ = nil;
		bufYarnOut_ = nil;
		bufGlintIn_ = nil;
		bufGlintOut_ = nil;
		bufVolSssIn_ = nil;
		bufVolSssOut_ = nil;
		bufShellIn_ = nil;
		bufShellOut_ = nil;
		uploadedYarnCount_ = 0u;
		uploadedGlintCount_ = 0u;
		uploadedVolSssCount_ = 0u;
		uploadedShellCount_ = 0u;
		initialized_ = false;
	}

	[[nodiscard]] bool isInitialized() const noexcept { return initialized_; }

	[[nodiscard]] size_t residentGpuBytes() const noexcept {
		if ( !initialized_ ) {
			return 0u;
		}
		return static_cast<size_t>( bufYarnIn_.length + bufYarnOut_.length + bufGlintIn_.length + bufGlintOut_.length +
									bufVolSssIn_.length + bufVolSssOut_.length + bufShellIn_.length +
									bufShellOut_.length );
	}

	void uploadFromEngine( const MicroFiberGlintsVolumetricsAndShellReliefEngine& eng ) noexcept {
		if ( !initialized_ || !eng.isActive() ) {
			return;
		}
		const auto yarns = eng.yarnClothInputs();
		uploadedYarnCount_ =
			std::min<uint32_t>( static_cast<uint32_t>( yarns.size() ), cfg_.maxYarnClothSamples );
		if ( uploadedYarnCount_ > 0u ) {
			std::memcpy( bufYarnIn_.contents, yarns.data(), uploadedYarnCount_ * sizeof( YarnPlyClothEvalInput ) );
		}

		const auto glints = eng.microGlintInputs();
		uploadedGlintCount_ =
			std::min<uint32_t>( static_cast<uint32_t>( glints.size() ), cfg_.maxMicroGlintSamples );
		if ( uploadedGlintCount_ > 0u ) {
			std::memcpy( bufGlintIn_.contents, glints.data(),
						 uploadedGlintCount_ * sizeof( MicroGlintVmfEvalInput ) );
		}

		const auto vols = eng.volSssInputs();
		uploadedVolSssCount_ =
			std::min<uint32_t>( static_cast<uint32_t>( vols.size() ), cfg_.maxVolSssSamples );
		if ( uploadedVolSssCount_ > 0u ) {
			std::memcpy( bufVolSssIn_.contents, vols.data(),
						 uploadedVolSssCount_ * sizeof( CorrelatedVolSssEvalInput ) );
		}

		const auto shells = eng.shellReliefInputs();
		uploadedShellCount_ =
			std::min<uint32_t>( static_cast<uint32_t>( shells.size() ), cfg_.maxShellReliefSamples );
		if ( uploadedShellCount_ > 0u ) {
			std::memcpy( bufShellIn_.contents, shells.data(),
						 uploadedShellCount_ * sizeof( PrismaticShellReliefInput ) );
		}
	}

	void downloadToEngine( MicroFiberGlintsVolumetricsAndShellReliefEngine& eng ) const noexcept {
		if ( !initialized_ || !eng.isActive() ) {
			return;
		}
		const uint32_t yCount = std::min<uint32_t>(
			uploadedYarnCount_, static_cast<uint32_t>( eng.mutableYarnClothOutputs().size() ) );
		eng.setActiveYarnCount( yCount );
		if ( yCount > 0u ) {
			std::memcpy( eng.mutableYarnClothOutputs().data(), bufYarnOut_.contents,
						 yCount * sizeof( YarnPlyClothEvalOutput ) );
		}

		const uint32_t gCount = std::min<uint32_t>(
			uploadedGlintCount_, static_cast<uint32_t>( eng.mutableMicroGlintOutputs().size() ) );
		eng.setActiveGlintCount( gCount );
		if ( gCount > 0u ) {
			std::memcpy( eng.mutableMicroGlintOutputs().data(), bufGlintOut_.contents,
						 gCount * sizeof( MicroGlintVmfEvalOutput ) );
		}

		const uint32_t vCount = std::min<uint32_t>(
			uploadedVolSssCount_, static_cast<uint32_t>( eng.mutableVolSssOutputs().size() ) );
		eng.setActiveVolSssCount( vCount );
		if ( vCount > 0u ) {
			std::memcpy( eng.mutableVolSssOutputs().data(), bufVolSssOut_.contents,
						 vCount * sizeof( CorrelatedVolSssEvalOutput ) );
		}

		const uint32_t sCount = std::min<uint32_t>(
			uploadedShellCount_, static_cast<uint32_t>( eng.mutableShellReliefOutputs().size() ) );
		eng.setActiveShellCount( sCount );
		if ( sCount > 0u ) {
			std::memcpy( eng.mutableShellReliefOutputs().data(), bufShellOut_.contents,
						 sCount * sizeof( PrismaticShellReliefOutput ) );
		}
	}

	void encodeYarnPlyMicroCloth( id<MTLComputeCommandEncoder> enc, YarnPlyClothUniforms u ) const noexcept {
		if ( !initialized_ || enc == nil || !cfg_.enableYarnPlyCloth || uploadedYarnCount_ == 0u ) {
			return;
		}
		u.sampleCount = uploadedYarnCount_;
		[enc setComputePipelineState:pYarnCloth_];
		[enc setBuffer:bufYarnIn_ offset:0 atIndex:0];
		[enc setBuffer:bufYarnOut_ offset:0 atIndex:1];
		[enc setBytes:&u length:sizeof( u ) atIndex:2];
		[enc dispatchThreads:MTLSizeMake( uploadedYarnCount_, 1u, 1u )
			threadsPerThreadgroup:makeThreadgroup1D( pYarnCloth_ )];
	}

	void encodeMicroGlintVmf( id<MTLComputeCommandEncoder> enc, MicroGlintVmfUniforms u ) const noexcept {
		if ( !initialized_ || enc == nil || !cfg_.enableMicroGlintsVmf || uploadedGlintCount_ == 0u ) {
			return;
		}
		u.sampleCount = uploadedGlintCount_;
		[enc setComputePipelineState:pMicroGlint_];
		[enc setBuffer:bufGlintIn_ offset:0 atIndex:0];
		[enc setBuffer:bufGlintOut_ offset:0 atIndex:1];
		[enc setBytes:&u length:sizeof( u ) atIndex:2];
		[enc dispatchThreads:MTLSizeMake( uploadedGlintCount_, 1u, 1u )
			threadsPerThreadgroup:makeThreadgroup1D( pMicroGlint_ )];
	}

	void encodeCorrelatedVolumeAndSpectralSss( id<MTLComputeCommandEncoder> enc,
											   CorrelatedVolSssUniforms u ) const noexcept {
		if ( !initialized_ || enc == nil || !cfg_.enableCorrelatedVolumetricsSss || uploadedVolSssCount_ == 0u ) {
			return;
		}
		u.sampleCount = uploadedVolSssCount_;
		[enc setComputePipelineState:pVolSss_];
		[enc setBuffer:bufVolSssIn_ offset:0 atIndex:0];
		[enc setBuffer:bufVolSssOut_ offset:0 atIndex:1];
		[enc setBytes:&u length:sizeof( u ) atIndex:2];
		[enc dispatchThreads:MTLSizeMake( uploadedVolSssCount_, 1u, 1u )
			threadsPerThreadgroup:makeThreadgroup1D( pVolSss_ )];
	}

	void encodePrismaticShellRelief( id<MTLComputeCommandEncoder> enc,
									 PrismaticShellReliefUniforms u ) const noexcept {
		if ( !initialized_ || enc == nil || !cfg_.enablePrismaticShellRelief || uploadedShellCount_ == 0u ) {
			return;
		}
		u.sampleCount = uploadedShellCount_;
		[enc setComputePipelineState:pShellRelief_];
		[enc setBuffer:bufShellIn_ offset:0 atIndex:0];
		[enc setBuffer:bufShellOut_ offset:0 atIndex:1];
		[enc setBytes:&u length:sizeof( u ) atIndex:2];
		[enc dispatchThreads:MTLSizeMake( uploadedShellCount_, 1u, 1u )
			threadsPerThreadgroup:makeThreadgroup1D( pShellRelief_ )];
	}

	double stepAllGpu( const YarnPlyClothUniforms& yarnU, const MicroGlintVmfUniforms& glintU,
					   const CorrelatedVolSssUniforms& volU, const PrismaticShellReliefUniforms& shellU ) {
		if ( !initialized_ ) {
			return 0.0;
		}
		id<MTLCommandBuffer> cmd = [queue_ commandBuffer];
		::engine::render::withEncoder( [cmd computeCommandEncoder], [&]( id<MTLComputeCommandEncoder> enc ) {
			encodeYarnPlyMicroCloth( enc, yarnU );
			encodeMicroGlintVmf( enc, glintU );
			encodeCorrelatedVolumeAndSpectralSss( enc, volU );
			encodePrismaticShellRelief( enc, shellU );
		} );
		[cmd commit];
		[cmd waitUntilCompleted];
		if ( cmd.status != MTLCommandBufferStatusCompleted ) {
			throw std::runtime_error(
				cmd.error != nil ? cmd.error.localizedDescription.UTF8String
								 : "MicroFiberGlintsVolumetricsAndShellReliefGpuEngine: command buffer failed" );
		}
		return ( cmd.GPUEndTime - cmd.GPUStartTime ) * 1000.0;
	}
};

#endif // defined( __OBJC__ ) && defined( __APPLE__ )

} // namespace engine::shaders::frontier

#endif // ORRA_SHADERS_FRONTIER_MICRO_FIBER_GLINTS_VOLUMETRICS_AND_SHELL_RELIEF_HPP
