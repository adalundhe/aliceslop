#pragma once

// ============================================================================
// OrraShader Wave 4A: SpectralPolarizedMultiBounceTransport.hpp
//
// Host C++20 / Objective-C++ Configuration, Physical Material Builders,
// Zero-Allocation CPU Batch Evaluators, and Live Metal 3.1 GPU Driver for:
//   - Hero-Wavelength 4-Band Spectral + 4x4 Mueller-Stokes Polarization
//   - Kulla-Conty / Zeltner Multi-Bounce + Belcour/Jakob 6-Slab Adding-Doubling
//   - Bispectral 4x4 Donaldson Fluorescence, Phosphorescence & Planck Blackbody
//
// Compiles cleanly under:
//   - Pure C++20:    -x c++ -std=c++20 -Wall -Wextra -Werror
//   - Objective-C++: -x objective-c++ -std=c++20 -fobjc-arc -Wall -Wextra -Werror
// 100% engine-generic, zero steady-state heap allocations.
// ============================================================================

#include "Engine/Core/Config.hpp"
#include "Engine/Shaders/Frontier/SpectralPolarizedMultiBounceTransport.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <iterator>
#include <simd/simd.h>
#include <span>
#include <string>
#include <string_view>

#ifdef __OBJC__
#import <Availability.h>
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#endif

namespace engine::shaders::frontier {

// ============================================================================
// Strict Engine-Only Configuration Schema
//   Mirrors: Engine/Config/Shaders/Frontier/spectral_polarized_multi_bounce_transport_config.json
// ============================================================================

struct SpectralPolarizedMultiBounceTransportConfig {
	bool enabled = true;
	uint32_t spectralBands = kSpmtSpectralBands;
	float wavelengthMinNm = kSpmtLambdaMinNm;
	float wavelengthMaxNm = kSpmtLambdaMaxNm;
	uint32_t maxAddingDoublingSlabs = kSpmtMaxAddingDoublingSlabs;
	uint32_t lutMuResolution = kSpmtLutMuDim;
	uint32_t lutAlphaResolution = kSpmtLutAlphaDim;
	uint32_t lutVndfSamplesPerDim = 16u;
	uint32_t whiteFurnaceSamplesPerDim = 12u;
	float whiteFurnaceCeiling = 1.005f;
	float cloudeEigenTolerance = 1.0e-4f;
	float defaultAmbientIor = 1.0f;
	float rayleighDepolarizationFactor = 0.96f;
	bool enforceStrictStokesRedshift = true;
	float blackbodyMinTempK = 100.0f;
	float blackbodyMaxTempK = 30000.0f;
	float parityAbsTolerance = 1.0e-4f;
	float parityRelTolerance = 1.0e-4f;
	uint32_t maxBatchCapacity = 4096u;

	[[nodiscard]] bool operator==( const SpectralPolarizedMultiBounceTransportConfig& ) const noexcept = default;

	[[nodiscard]] static engine::core::ConfigResult<SpectralPolarizedMultiBounceTransportConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );

		SpectralPolarizedMultiBounceTransportConfig cfg{};
		cfg.enabled = r.requireBool( "enabled" );
		cfg.spectralBands = r.requireUint( "spectral_bands", kSpmtSpectralBands, kSpmtSpectralBands );
		cfg.wavelengthMinNm = r.requireFloat( "wavelength_min_nm", 300.0f, 450.0f );
		cfg.wavelengthMaxNm = r.requireFloat( "wavelength_max_nm", 650.0f, 900.0f );
		cfg.maxAddingDoublingSlabs =
			r.requireUint( "max_adding_doubling_slabs", 1u, kSpmtMaxAddingDoublingSlabs );
		cfg.lutMuResolution = r.requireUint( "lut_mu_resolution", kSpmtLutMuDim, kSpmtLutMuDim );
		cfg.lutAlphaResolution = r.requireUint( "lut_alpha_resolution", kSpmtLutAlphaDim, kSpmtLutAlphaDim );
		cfg.lutVndfSamplesPerDim = r.requireUint( "lut_vndf_samples_per_dim", 4u, 64u );
		cfg.whiteFurnaceSamplesPerDim = r.requireUint( "white_furnace_samples_per_dim", 4u, 64u );
		cfg.whiteFurnaceCeiling = r.requireFloat( "white_furnace_ceiling", 1.0f, 1.05f );
		cfg.cloudeEigenTolerance = r.requireFloat( "cloude_eigen_tolerance", 1.0e-7f, 1.0e-2f );
		cfg.defaultAmbientIor = r.requireFloat( "default_ambient_ior", 1.0f, 2.0f );
		cfg.rayleighDepolarizationFactor = r.requireFloat( "rayleigh_depolarization_factor", 0.1f, 1.0f );
		cfg.enforceStrictStokesRedshift = r.requireBool( "enforce_strict_stokes_redshift" );
		cfg.blackbodyMinTempK = r.requireFloat( "blackbody_min_temp_k", 10.0f, 1000.0f );
		cfg.blackbodyMaxTempK = r.requireFloat( "blackbody_max_temp_k", 1000.0f, 100000.0f );
		cfg.parityAbsTolerance = r.requireFloat( "parity_abs_tolerance", 0.0f, 1.0e-2f );
		cfg.parityRelTolerance = r.requireFloat( "parity_rel_tolerance", 0.0f, 1.0e-2f );
		cfg.maxBatchCapacity = r.requireUint( "max_batch_capacity", 16u, 1048576u );

		if ( r.ok() && cfg.wavelengthMaxNm <= cfg.wavelengthMinNm + 50.0f ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "wavelength_max_nm",
					"wavelength_max_nm must exceed wavelength_min_nm by at least 50 nm" );
		}
		if ( r.ok() && cfg.blackbodyMaxTempK <= cfg.blackbodyMinTempK ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "blackbody_max_temp_k",
					"blackbody_max_temp_k must exceed blackbody_min_temp_k" );
		}
		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<SpectralPolarizedMultiBounceTransportConfig>( std::move( st ).error() );
		}
		return engine::core::configOk<SpectralPolarizedMultiBounceTransportConfig>( cfg );
	}

	[[nodiscard]] static engine::core::ConfigResult<const SpectralPolarizedMultiBounceTransportConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<SpectralPolarizedMultiBounceTransportConfig>(
			"Shaders/Frontier/SpectralPolarizedMultiBounceTransport" );
	}
};

// ============================================================================
// Pure C++20 Physical Optical Packet, Slab & Emission Builders (Zero Alloc)
// ============================================================================

[[nodiscard]] inline SpectralStokesPacket makeUnpolarizedSpectralPacket(
	simd_float4 wavelengthsNm, simd_float4 intensityPerBand, simd_float3 propDir, simd_float3 refTangentAxis,
	float mediumIor = 1.0f ) noexcept {
	const simd_float3 d = spmt_detail::sNormalize3( propDir );
	const float dDotP = spmt_detail::sDot3( refTangentAxis, d );
	const simd_float3 p = spmt_detail::sNormalize3(
		simd_make_float3( refTangentAxis.x - d.x * dDotP, refTangentAxis.y - d.y * dDotP,
						  refTangentAxis.z - d.z * dDotP ) );

	SpectralStokesPacket pkt{};
	pkt.wavelengthsNm = wavelengthsNm;
	for ( uint32_t b = 0u; b < kSpmtSpectralBands; ++b ) {
		const float iVal = std::max( spmt_detail::sLane( intensityPerBand, b ), 0.0f );
		pkt.stokes[b] = simd_make_float4( iVal, 0.0f, 0.0f, 0.0f );
	}
	pkt.refTangentAxis = simd_make_float4( p.x, p.y, p.z, 1.0f );
	pkt.propagationDir = simd_make_float4( d.x, d.y, d.z, std::max( mediumIor, 1.0f ) );
	pkt.pathLengthM = 0.0f;
	pkt.heroBandIndex = 0u;
	pkt.flags = kSpmtPacketFlagValid;
	pkt.reserved = 0u;
	return pkt;
}

[[nodiscard]] inline SpectralStokesPacket makeHeroSpectralPacket(
	float heroLambdaNm, simd_float4 intensityPerBand, simd_float3 propDir, simd_float3 refTangentAxis,
	float mediumIor = 1.0f ) noexcept {
	return makeUnpolarizedSpectralPacket( generateHeroWavelengthsNm( heroLambdaNm ), intensityPerBand, propDir,
										  refTangentAxis, mediumIor );
}

[[nodiscard]] inline SpectralStokesPacket makeLinearlyPolarizedPacket(
	simd_float4 wavelengthsNm, simd_float4 intensityPerBand, float polAngleRad, simd_float3 propDir,
	simd_float3 refTangentAxis, float mediumIor = 1.0f ) noexcept {
	SpectralStokesPacket pkt =
		makeUnpolarizedSpectralPacket( wavelengthsNm, intensityPerBand, propDir, refTangentAxis, mediumIor );
	const float c2 = std::cos( 2.0f * polAngleRad );
	const float s2 = std::sin( 2.0f * polAngleRad );
	for ( uint32_t b = 0u; b < kSpmtSpectralBands; ++b ) {
		const float iVal = pkt.stokes[b].x;
		pkt.stokes[b] = simd_make_float4( iVal, iVal * c2, iVal * s2, 0.0f );
	}
	pkt.flags |= kSpmtPacketFlagPolarized;
	return pkt;
}

[[nodiscard]] inline SpectralStokesPacket makeCircularlyPolarizedPacket(
	simd_float4 wavelengthsNm, simd_float4 intensityPerBand, float handedness, simd_float3 propDir,
	simd_float3 refTangentAxis, float mediumIor = 1.0f ) noexcept {
	SpectralStokesPacket pkt =
		makeUnpolarizedSpectralPacket( wavelengthsNm, intensityPerBand, propDir, refTangentAxis, mediumIor );
	const float h = ( handedness < 0.0f ) ? -1.0f : 1.0f;
	for ( uint32_t b = 0u; b < kSpmtSpectralBands; ++b ) {
		const float iVal = pkt.stokes[b].x;
		pkt.stokes[b] = simd_make_float4( iVal, 0.0f, 0.0f, iVal * h );
	}
	pkt.flags |= kSpmtPacketFlagPolarized;
	return pkt;
}

[[nodiscard]] inline PolarizerFilterDesc makeLinearPolarizer( float axisAngleRad, float tauMax = 1.0f,
															  float tauMin = 0.0f,
															  float depol = 0.0f ) noexcept {
	PolarizerFilterDesc d{};
	d.axisAngleRad = axisAngleRad;
	d.retardanceRad = 0.0f;
	d.tauMax = std::clamp( tauMax, 0.0f, 1.0f );
	d.tauMin = std::clamp( tauMin, 0.0f, d.tauMax );
	d.handedness = 1.0f;
	d.depolarization = std::clamp( depol, 0.0f, 1.0f );
	d.filterKind = kPolarizerLinear;
	d.flags = 0u;
	return d;
}

[[nodiscard]] inline PolarizerFilterDesc makeCircularPolarizer( bool rightHanded, float tauMax = 1.0f,
																float tauMin = 0.0f,
																float depol = 0.0f ) noexcept {
	PolarizerFilterDesc d{};
	d.axisAngleRad = 0.0f;
	d.retardanceRad = 0.5f * kSpmtPi;
	d.tauMax = std::clamp( tauMax, 0.0f, 1.0f );
	d.tauMin = std::clamp( tauMin, 0.0f, d.tauMax );
	d.handedness = rightHanded ? 1.0f : -1.0f;
	d.depolarization = std::clamp( depol, 0.0f, 1.0f );
	d.filterKind = rightHanded ? kPolarizerRightCircular : kPolarizerLeftCircular;
	d.flags = 0u;
	return d;
}

[[nodiscard]] inline PolarizerFilterDesc makeWaveplateRetarder( float retardanceRad,
																float fastAxisAngleRad = 0.0f ) noexcept {
	PolarizerFilterDesc d{};
	d.axisAngleRad = fastAxisAngleRad;
	d.retardanceRad = retardanceRad;
	d.tauMax = 1.0f;
	d.tauMin = 1.0f;
	d.handedness = 1.0f;
	d.depolarization = 0.0f;
	d.filterKind = kPolarizerWaveplateRetarder;
	d.flags = 0u;
	return d;
}

[[nodiscard]] inline AddingDoublingSlab makeDielectricSlab( simd_float4 iorSpectral, float roughness,
															float thicknessM, simd_float4 sigmaASpectral,
															simd_float4 diffuseAlbedo,
															AddingDoublingSlabKind kind, float coverage = 1.0f,
															float scatteringAlbedo = 0.0f,
															float anisotropyG = 0.0f,
															uint32_t extraFlags = kSlabFlagNone ) noexcept {
	AddingDoublingSlab s{};
	s.iorSpectral = iorSpectral;
	s.kappaSpectral = simd_make_float4( 0.0f, 0.0f, 0.0f, 0.0f );
	s.sigmaASpectral = sigmaASpectral;
	s.diffuseAlbedo = diffuseAlbedo;
	s.roughness = std::clamp( roughness, 0.02f, 1.0f );
	s.thicknessM = std::max( thicknessM, 0.0f );
	s.coverage = std::clamp( coverage, 0.0f, 1.0f );
	s.scatteringAlbedo = std::clamp( scatteringAlbedo, 0.0f, 1.0f );
	s.anisotropyG = std::clamp( anisotropyG, -0.95f, 0.95f );
	s.metallic = 0.0f;
	s.slabKind = static_cast<uint32_t>( kind );
	s.flags = kSlabFlagEnabled | extraFlags;
	return s;
}

[[nodiscard]] inline AddingDoublingSlab makeConductorSlab( simd_float4 iorSpectral, simd_float4 kappaSpectral,
														   float roughness, float coverage = 1.0f ) noexcept {
	AddingDoublingSlab s{};
	s.iorSpectral = iorSpectral;
	s.kappaSpectral = kappaSpectral;
	s.sigmaASpectral = simd_make_float4( 0.0f, 0.0f, 0.0f, 0.0f );
	s.diffuseAlbedo = simd_make_float4( 0.0f, 0.0f, 0.0f, 0.0f );
	s.roughness = std::clamp( roughness, 0.02f, 1.0f );
	s.thicknessM = 0.0f;
	s.coverage = std::clamp( coverage, 0.0f, 1.0f );
	s.scatteringAlbedo = 0.0f;
	s.anisotropyG = 0.0f;
	s.metallic = 1.0f;
	s.slabKind = kSlabKindBaseSubstrate;
	s.flags = kSlabFlagEnabled | kSlabFlagConductor | kSlabFlagOpaqueBase;
	return s;
}

// Johnson & Christy (1972) Gold optical constants at [400, 500, 600, 700] nm.
[[nodiscard]] inline AddingDoublingSlab makeGoldSpectralSlab( float roughness, float coverage = 1.0f ) noexcept {
	return makeConductorSlab( simd_make_float4( 1.66f, 0.92f, 0.24f, 0.13f ),
							  simd_make_float4( 1.95f, 1.84f, 3.09f, 4.10f ), roughness, coverage );
}

// Johnson & Christy (1972) Silver optical constants at [400, 500, 600, 700] nm.
[[nodiscard]] inline AddingDoublingSlab makeSilverSpectralSlab( float roughness, float coverage = 1.0f ) noexcept {
	return makeConductorSlab( simd_make_float4( 0.17f, 0.13f, 0.12f, 0.14f ),
							  simd_make_float4( 1.95f, 2.92f, 3.73f, 4.52f ), roughness, coverage );
}

// Johnson & Christy (1972) Copper optical constants at [400, 500, 600, 700] nm.
[[nodiscard]] inline AddingDoublingSlab makeCopperSpectralSlab( float roughness, float coverage = 1.0f ) noexcept {
	return makeConductorSlab( simd_make_float4( 1.32f, 1.15f, 0.47f, 0.21f ),
							  simd_make_float4( 2.12f, 2.55f, 2.97f, 4.15f ), roughness, coverage );
}

// Ideal White-Furnace conductor (F == 1.0 across all angles & wavelengths).
[[nodiscard]] inline AddingDoublingSlab makeWhiteFurnaceConductorSlab( float roughness ) noexcept {
	return makeConductorSlab( simd_make_float4( 0.001f, 0.001f, 0.001f, 0.001f ),
							  simd_make_float4( 100.0f, 100.0f, 100.0f, 100.0f ), roughness, 1.0f );
}

// Full 6-Slab Belcour/Jakob Physical Stack:
//   [0] Liquid Film -> [1] Patina/Dust -> [2] Clearcoat -> [3] Thin-Film Oxide -> [4] Sheen -> [5] Base Gold
[[nodiscard]] inline AddingDoublingSlabStack makeSixSlabPhysicalStack( float baseRoughness,
																	   bool enableMultiBounce = true ) noexcept {
	AddingDoublingSlabStack stack{};
	stack.slabCount = kSpmtMaxAddingDoublingSlabs;
	stack.ambientIor = 1.0f;
	stack.enableMultiBounce = enableMultiBounce ? 1u : 0u;
	stack.flags = 0u;

	// 0. Liquid Film (water, n ~ 1.333, mild red absorption, 0.25 mm)
	stack.slabs[0] = makeDielectricSlab( simd_make_float4( 1.343f, 1.336f, 1.333f, 1.330f ), 0.04f, 0.00025f,
										 simd_make_float4( 0.02f, 0.03f, 0.25f, 0.65f ),
										 simd_make_float4( 0.0f, 0.0f, 0.0f, 0.0f ), kSlabKindLiquidFilm, 1.0f,
										 0.0f, 0.0f );

	// 1. Patina / Dust (porous mineral dust, partial coverage 0.20, rough 0.78)
	stack.slabs[1] = makeDielectricSlab( simd_make_float4( 1.52f, 1.51f, 1.50f, 1.49f ), 0.78f, 0.00012f,
										 simd_make_float4( 45.0f, 32.0f, 24.0f, 18.0f ),
										 simd_make_float4( 0.34f, 0.32f, 0.29f, 0.26f ), kSlabKindPatinaDust,
										 0.20f, 0.25f, 0.20f );

	// 2. Clearcoat (dielectric lacquer/varnish, n ~ 1.52, smooth 0.08, 0.05 mm)
	stack.slabs[2] = makeDielectricSlab( simd_make_float4( 1.535f, 1.524f, 1.518f, 1.513f ), 0.08f, 0.00005f,
										 simd_make_float4( 0.5f, 0.2f, 0.1f, 0.1f ),
										 simd_make_float4( 0.0f, 0.0f, 0.0f, 0.0f ), kSlabKindClearcoat, 1.0f,
										 0.0f, 0.0f );

	// 3. Thin-Film Oxide (340 nm interference oxide, n ~ 2.10, roughness 0.15)
	stack.slabs[3] = makeDielectricSlab( simd_make_float4( 2.18f, 2.13f, 2.09f, 2.06f ), 0.15f, 340.0e-9f,
										 simd_make_float4( 0.0f, 0.0f, 0.0f, 0.0f ),
										 simd_make_float4( 0.0f, 0.0f, 0.0f, 0.0f ), kSlabKindThinFilmOxide, 0.85f,
										 0.0f, 0.0f, kSlabFlagThinFilmInterference );

	// 4. Sheen (grazing microfiber sheen, roughness 0.45, coverage 0.25)
	stack.slabs[4] = makeDielectricSlab( simd_make_float4( 1.50f, 1.50f, 1.50f, 1.50f ), 0.45f, 0.0f,
										 simd_make_float4( 0.0f, 0.0f, 0.0f, 0.0f ),
										 simd_make_float4( 0.82f, 0.78f, 0.72f, 0.68f ), kSlabKindSheen, 0.25f,
										 0.35f, 0.0f );

	// 5. Base Substrate (rough gold conductor)
	stack.slabs[5] = makeGoldSpectralSlab( baseRoughness, 1.0f );
	return stack;
}

// High-precision golden-section peak finder for Planck blackbody radiance B(lambda, T) [nm].
// Verifies Wien's displacement law lambda_max * T = 2897.771955 um*K to < 0.01% with 0 heap allocs.
[[nodiscard]] inline float findPlanckPeakWavelengthNmCpu( float temperatureK ) noexcept {
	if ( temperatureK <= 1.0f ) {
		return 0.0f;
	}
	// Evaluate CODATA 2018 Planck spectral radiance B(lambda, T) in IEEE-754 float64 so smooth-peak
	// finite-precision noise (~sqrt(eps_f32) ~ 0.035%) cannot stall golden-section localization.
	constexpr double kC1Nm = 119104.29723971884;
	constexpr double kC2UmK = 14387.768775039337;
	constexpr double kWienUmK = 2897.7719551851727;
	constexpr double kInvPhi = 0.6180339887498948482;

	const double temp = static_cast<double>( temperatureK );
	auto evalPlanckDouble = [temp]( double wavelengthNm ) noexcept -> double {
		if ( wavelengthNm <= 1.0 ) {
			return 0.0;
		}
		const double lamUm = wavelengthNm * 1.0e-3;
		const double x = kC2UmK / ( lamUm * temp );
		if ( !( x > 0.0 ) || x > 700.0 ) {
			return 0.0;
		}
		const double lam2 = lamUm * lamUm;
		const double lam5 = lam2 * lam2 * lamUm;
		const double denom = lam5 * std::expm1( x );
		return ( denom > 0.0 ) ? ( kC1Nm / denom ) : 0.0;
	};

	const double approxNm = ( kWienUmK / temp ) * 1000.0;
	double lo = std::max( 50.0, approxNm * 0.5 );
	double hi = std::min( 50000.0, approxNm * 1.8 );
	double c = hi - kInvPhi * ( hi - lo );
	double d = lo + kInvPhi * ( hi - lo );
	double fc = evalPlanckDouble( c );
	double fd = evalPlanckDouble( d );
	for ( uint32_t iter = 0u; iter < 64u; ++iter ) {
		if ( fc < fd ) {
			lo = c;
			c = d;
			fc = fd;
			d = lo + kInvPhi * ( hi - lo );
			fd = evalPlanckDouble( d );
		} else {
			hi = d;
			d = c;
			fd = fc;
			c = hi - kInvPhi * ( hi - lo );
			fc = evalPlanckDouble( c );
		}
	}
	return static_cast<float>( 0.5 * ( lo + hi ) );
}

// ============================================================================
// Zero-Allocation CPU Batch Evaluators (100% Shared Math Parity with GPU)
// ============================================================================

inline void generateMicrofacetAlbedoLutCpu( MicrofacetAlbedoLut& lut, uint32_t samplesPerDim = 16u ) noexcept {
	ORRA_SPMT_NO_FP_CONTRACT
	const uint32_t sDim = std::max( samplesPerDim, 4u );
	for ( uint32_t rIdx = 0u; rIdx < kSpmtLutAlphaDim; ++rIdx ) {
		const float alpha = lutIndexToAlpha( rIdx );
		for ( uint32_t mIdx = 0u; mIdx < kSpmtLutMuDim; ++mIdx ) {
			const float mu = lutIndexToMu( mIdx );
			lut.eDirectional[rIdx * kSpmtLutMuDim + mIdx] = evalGgxSingleScatterAlbedo( mu, alpha, sDim );
		}
	}
	for ( uint32_t rIdx = 0u; rIdx < kSpmtLutAlphaDim; ++rIdx ) {
		lut.eAvg[rIdx] = computeLutRowHemisphericalAvg( &lut, rIdx );
	}
}

inline void evaluatePolarizedBatchCpu( std::span<const SpmtPolarizedQuery> queries,
									   std::span<SpmtPolarizedResult> outputs,
									   float cloudeEigenTol = 1.0e-4f ) noexcept {
	ORRA_SPMT_NO_FP_CONTRACT
	const size_t n = std::min( queries.size(), outputs.size() );
	for ( size_t i = 0u; i < n; ++i ) {
		outputs[i] = evaluatePolarizedTransportSample( queries[i], cloudeEigenTol );
	}
}

inline void evaluateAddingDoublingBatchCpu( std::span<const SpmtAddingDoublingQuery> queries,
											const MicrofacetAlbedoLut& lut,
											std::span<SpmtAddingDoublingResult> outputs,
											float whiteFurnaceCeiling = 1.005f ) noexcept {
	ORRA_SPMT_NO_FP_CONTRACT
	const size_t n = std::min( queries.size(), outputs.size() );
	for ( size_t i = 0u; i < n; ++i ) {
		outputs[i] = evaluateAddingDoublingQuerySample( &queries[i], &lut, whiteFurnaceCeiling );
	}
}

inline void evaluateDonaldsonBatchCpu( std::span<const SpmtDonaldsonQuery> queries,
									   std::span<SpmtDonaldsonResult> outputs ) noexcept {
	ORRA_SPMT_NO_FP_CONTRACT
	const size_t n = std::min( queries.size(), outputs.size() );
	for ( size_t i = 0u; i < n; ++i ) {
		outputs[i] = evaluateDonaldsonEmissionSample( queries[i] );
	}
}

// ============================================================================
// Live Apple Silicon Metal 3.1 Compiler Helper & Zero-Alloc GPU Driver
// ============================================================================

#ifdef __OBJC__

namespace detail {

[[nodiscard]] inline bool readSpmtSourceFile( std::string_view relPath, std::string& out ) {
	const std::string base( relPath );
	const std::array<std::string, 4> candidates = {
		base,
		std::string( "OrraMetal/" ) + base,
		std::string( "../" ) + base,
		std::string( "../OrraMetal/" ) + base,
	};
	for ( const std::string& path : candidates ) {
		std::ifstream f( path, std::ios::binary );
		if ( f ) {
			out.assign( std::istreambuf_iterator<char>( f ), std::istreambuf_iterator<char>() );
			return true;
		}
	}
	return false;
}

inline void stripLeadingPragmaOnce( std::string& src ) {
	if ( src.starts_with( "#pragma once" ) ) {
		const size_t nl = src.find( '\n' );
		if ( nl != std::string::npos ) {
			src.erase( 0u, nl + 1u );
		}
	}
}

} // namespace detail

[[nodiscard]] inline id<MTLLibrary> compileSpectralTransportMetalLibrary(
	id<MTLDevice> device, std::string& outError,
	std::string_view sharedMathRelPath = "Engine/Render/Diagnostics/OrraSharedMath.h",
	std::string_view headerRelPath = "Engine/Shaders/Frontier/SpectralPolarizedMultiBounceTransport.h",
	std::string_view metalRelPath = "Engine/Shaders/Frontier/SpectralPolarizedMultiBounceTransport.metal" ) {
	outError.clear();
	if ( device == nil ) {
		outError = "MTLDevice is nil";
		return nil;
	}
	std::string mathSrc;
	std::string headerSrc;
	std::string metalSrc;
	if ( !detail::readSpmtSourceFile( sharedMathRelPath, mathSrc ) ) {
		outError = "Failed to read shared math header: " + std::string( sharedMathRelPath );
		return nil;
	}
	if ( !detail::readSpmtSourceFile( headerRelPath, headerSrc ) ) {
		outError = "Failed to read transport header: " + std::string( headerRelPath );
		return nil;
	}
	if ( !detail::readSpmtSourceFile( metalRelPath, metalSrc ) ) {
		outError = "Failed to read transport metal shader: " + std::string( metalRelPath );
		return nil;
	}
	detail::stripLeadingPragmaOnce( mathSrc );
	detail::stripLeadingPragmaOnce( headerSrc );

	const std::string combined = mathSrc + "\n#line 1\n" + headerSrc + "\n#line 1\n" + metalSrc + "\n";

	MTLCompileOptions* opts = [MTLCompileOptions new];
	if ( @available( macOS 14.0, * ) ) {
		opts.languageVersion = MTLLanguageVersion3_1;
	}
#if defined( __MAC_15_0 )
	if ( @available( macOS 15.0, * ) ) {
		opts.mathMode = MTLMathModeSafe;
		opts.mathFloatingPointFunctions = MTLMathFloatingPointFunctionsPrecise;
	}
#endif
	NSError* err = nil;
	NSString* nsSrc = [[NSString alloc] initWithBytes:combined.data()
											   length:combined.size()
											 encoding:NSUTF8StringEncoding];
	id<MTLLibrary> lib = [device newLibraryWithSource:nsSrc options:opts error:&err];
	if ( lib == nil ) {
		outError = ( err != nil && err.localizedDescription != nil ) ? err.localizedDescription.UTF8String
																	 : "Unknown Metal 3.1 compilation error";
	}
	return lib;
}

class SpectralPolarizedMultiBounceTransportGpu {
public:
	SpectralPolarizedMultiBounceTransportGpu() = default;
	SpectralPolarizedMultiBounceTransportGpu( const SpectralPolarizedMultiBounceTransportGpu& ) = delete;
	SpectralPolarizedMultiBounceTransportGpu&
	operator=( const SpectralPolarizedMultiBounceTransportGpu& ) = delete;

	void releaseMetalResources() noexcept {
		device_ = nil;
		psoGenerateLut_ = nil;
		psoFinalizeLutAvg_ = nil;
		psoPolarized_ = nil;
		psoAddingDoubling_ = nil;
		psoDonaldson_ = nil;
		lutBuf_ = nil;
		polInBuf_ = nil;
		polOutBuf_ = nil;
		adInBuf_ = nil;
		adOutBuf_ = nil;
		donInBuf_ = nil;
		donOutBuf_ = nil;
		gpuAllocatedBytes_ = 0u;
		initialized_ = false;
	}

	bool initialize( id<MTLDevice> device, id<MTLLibrary> lib,
					 const SpectralPolarizedMultiBounceTransportConfig& cfg,
					 std::string* errorOut = nullptr ) {
		releaseMetalResources();
		cfg_ = cfg;
		if ( !cfg_.enabled ) {
			initialized_ = true;
			return true;
		}
		if ( device == nil || lib == nil ) {
			setError( errorOut, "SpectralPolarizedMultiBounceTransportGpu requires valid MTLDevice and MTLLibrary" );
			return false;
		}
		device_ = device;

		auto makePipe = [&]( NSString* name ) -> id<MTLComputePipelineState> {
			id<MTLFunction> fn = [lib newFunctionWithName:name];
			if ( fn == nil ) {
				setError( errorOut, std::string( "Missing Metal kernel: " ) + name.UTF8String );
				return nil;
			}
			NSError* err = nil;
			id<MTLComputePipelineState> pso = [device_ newComputePipelineStateWithFunction:fn error:&err];
			if ( pso == nil ) {
				setError( errorOut, std::string( "Failed creating PSO for " ) + name.UTF8String + ": " +
										( err ? err.localizedDescription.UTF8String : "unknown" ) );
				return nil;
			}
			return pso;
		};

		psoGenerateLut_ = makePipe( @"spmtGenerateMicrofacetLutKernel" );
		psoFinalizeLutAvg_ = makePipe( @"spmtFinalizeMicrofacetLutAvgKernel" );
		psoPolarized_ = makePipe( @"spmtPolarizedTransportKernel" );
		psoAddingDoubling_ = makePipe( @"spmtAddingDoublingStackKernel" );
		psoDonaldson_ = makePipe( @"spmtDonaldsonEmissionKernel" );
		if ( psoGenerateLut_ == nil || psoFinalizeLutAvg_ == nil || psoPolarized_ == nil ||
			 psoAddingDoubling_ == nil || psoDonaldson_ == nil ) {
			releaseMetalResources();
			return false;
		}

		const size_t cap = static_cast<size_t>( std::max( cfg_.maxBatchCapacity, 16u ) );
		const MTLResourceOptions sharedOpts = MTLResourceStorageModeShared;

		const size_t lutBytes = sizeof( MicrofacetAlbedoLut );
		const size_t polInBytes = cap * sizeof( SpmtPolarizedQuery );
		const size_t polOutBytes = cap * sizeof( SpmtPolarizedResult );
		const size_t adInBytes = cap * sizeof( SpmtAddingDoublingQuery );
		const size_t adOutBytes = cap * sizeof( SpmtAddingDoublingResult );
		const size_t donInBytes = cap * sizeof( SpmtDonaldsonQuery );
		const size_t donOutBytes = cap * sizeof( SpmtDonaldsonResult );

		lutBuf_ = [device_ newBufferWithLength:lutBytes options:sharedOpts];
		polInBuf_ = [device_ newBufferWithLength:polInBytes options:sharedOpts];
		polOutBuf_ = [device_ newBufferWithLength:polOutBytes options:sharedOpts];
		adInBuf_ = [device_ newBufferWithLength:adInBytes options:sharedOpts];
		adOutBuf_ = [device_ newBufferWithLength:adOutBytes options:sharedOpts];
		donInBuf_ = [device_ newBufferWithLength:donInBytes options:sharedOpts];
		donOutBuf_ = [device_ newBufferWithLength:donOutBytes options:sharedOpts];

		if ( lutBuf_ == nil || polInBuf_ == nil || polOutBuf_ == nil || adInBuf_ == nil || adOutBuf_ == nil ||
			 donInBuf_ == nil || donOutBuf_ == nil ) {
			setError( errorOut, "Failed allocating Metal shared buffers for SpectralPolarizedMultiBounceTransport" );
			releaseMetalResources();
			return false;
		}

		std::memset( lutBuf_.contents, 0, lutBytes );
		gpuAllocatedBytes_ =
			lutBytes + polInBytes + polOutBytes + adInBytes + adOutBytes + donInBytes + donOutBytes;
		initialized_ = true;
		return true;
	}

	[[nodiscard]] bool isEnabled() const noexcept { return initialized_ && cfg_.enabled; }
	[[nodiscard]] size_t gpuAllocatedBytes() const noexcept { return gpuAllocatedBytes_; }
	[[nodiscard]] uint32_t maxBatchCapacity() const noexcept {
		return isEnabled() ? std::max( cfg_.maxBatchCapacity, 16u ) : 0u;
	}

	// ---- Zero-Allocation Steady-State GPU Dispatches ----

	void encodeGenerateMicrofacetLut( id<MTLCommandBuffer> cmd ) noexcept {
		if ( !isEnabled() || cmd == nil ) {
			return;
		}
		SpmtBatchUniforms u{};
		u.count = kSpmtLutTotalTexels;
		u.lutSamplesPerDim = cfg_.lutVndfSamplesPerDim;
		u.cloudeEigenTol = cfg_.cloudeEigenTolerance;
		u.whiteFurnaceCeiling = cfg_.whiteFurnaceCeiling;

		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		[enc setComputePipelineState:psoGenerateLut_];
		[enc setBytes:&u length:sizeof( u ) atIndex:0u];
		[enc setBuffer:lutBuf_ offset:0u atIndex:1u];
		[enc dispatchThreads:MTLSizeMake( kSpmtLutMuDim, kSpmtLutAlphaDim, 1u )
			threadsPerThreadgroup:MTLSizeMake( 8u, 8u, 1u )];

		[enc memoryBarrierWithScope:MTLBarrierScopeBuffers];
		[enc setComputePipelineState:psoFinalizeLutAvg_];
		[enc setBuffer:lutBuf_ offset:0u atIndex:0u];
		[enc dispatchThreads:MTLSizeMake( kSpmtLutAlphaDim, 1u, 1u )
			threadsPerThreadgroup:MTLSizeMake( kSpmtLutAlphaDim, 1u, 1u )];
		[enc endEncoding];
	}

	uint32_t uploadPolarizedQueries( std::span<const SpmtPolarizedQuery> queries ) noexcept {
		if ( !isEnabled() ) {
			return 0u;
		}
		const uint32_t n = std::min<uint32_t>( static_cast<uint32_t>( queries.size() ), maxBatchCapacity() );
		if ( n > 0u ) {
			std::memcpy( polInBuf_.contents, queries.data(), static_cast<size_t>( n ) * sizeof( SpmtPolarizedQuery ) );
		}
		return n;
	}

	void encodePolarizedBatch( id<MTLCommandBuffer> cmd, uint32_t count ) noexcept {
		if ( !isEnabled() || cmd == nil || count == 0u ) {
			return;
		}
		const uint32_t safeCount = std::min( count, maxBatchCapacity() );
		SpmtBatchUniforms u{};
		u.count = safeCount;
		u.lutSamplesPerDim = cfg_.lutVndfSamplesPerDim;
		u.cloudeEigenTol = cfg_.cloudeEigenTolerance;
		u.whiteFurnaceCeiling = cfg_.whiteFurnaceCeiling;

		const NSUInteger tg = std::min<NSUInteger>( 64u, psoPolarized_.maxTotalThreadsPerThreadgroup );
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		[enc setComputePipelineState:psoPolarized_];
		[enc setBytes:&u length:sizeof( u ) atIndex:0u];
		[enc setBuffer:polInBuf_ offset:0u atIndex:1u];
		[enc setBuffer:polOutBuf_ offset:0u atIndex:2u];
		[enc dispatchThreads:MTLSizeMake( safeCount, 1u, 1u ) threadsPerThreadgroup:MTLSizeMake( tg, 1u, 1u )];
		[enc endEncoding];
	}

	uint32_t uploadAddingDoublingQueries( std::span<const SpmtAddingDoublingQuery> queries ) noexcept {
		if ( !isEnabled() ) {
			return 0u;
		}
		const uint32_t n = std::min<uint32_t>( static_cast<uint32_t>( queries.size() ), maxBatchCapacity() );
		if ( n > 0u ) {
			std::memcpy( adInBuf_.contents, queries.data(),
						 static_cast<size_t>( n ) * sizeof( SpmtAddingDoublingQuery ) );
		}
		return n;
	}

	void encodeAddingDoublingBatch( id<MTLCommandBuffer> cmd, uint32_t count ) noexcept {
		if ( !isEnabled() || cmd == nil || count == 0u ) {
			return;
		}
		const uint32_t safeCount = std::min( count, maxBatchCapacity() );
		SpmtBatchUniforms u{};
		u.count = safeCount;
		u.lutSamplesPerDim = cfg_.lutVndfSamplesPerDim;
		u.cloudeEigenTol = cfg_.cloudeEigenTolerance;
		u.whiteFurnaceCeiling = cfg_.whiteFurnaceCeiling;

		const NSUInteger tg = std::min<NSUInteger>( 64u, psoAddingDoubling_.maxTotalThreadsPerThreadgroup );
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		[enc setComputePipelineState:psoAddingDoubling_];
		[enc setBytes:&u length:sizeof( u ) atIndex:0u];
		[enc setBuffer:adInBuf_ offset:0u atIndex:1u];
		[enc setBuffer:lutBuf_ offset:0u atIndex:2u];
		[enc setBuffer:adOutBuf_ offset:0u atIndex:3u];
		[enc dispatchThreads:MTLSizeMake( safeCount, 1u, 1u ) threadsPerThreadgroup:MTLSizeMake( tg, 1u, 1u )];
		[enc endEncoding];
	}

	uint32_t uploadDonaldsonQueries( std::span<const SpmtDonaldsonQuery> queries ) noexcept {
		if ( !isEnabled() ) {
			return 0u;
		}
		const uint32_t n = std::min<uint32_t>( static_cast<uint32_t>( queries.size() ), maxBatchCapacity() );
		if ( n > 0u ) {
			std::memcpy( donInBuf_.contents, queries.data(),
						 static_cast<size_t>( n ) * sizeof( SpmtDonaldsonQuery ) );
		}
		return n;
	}

	void encodeDonaldsonBatch( id<MTLCommandBuffer> cmd, uint32_t count ) noexcept {
		if ( !isEnabled() || cmd == nil || count == 0u ) {
			return;
		}
		const uint32_t safeCount = std::min( count, maxBatchCapacity() );
		SpmtBatchUniforms u{};
		u.count = safeCount;
		u.lutSamplesPerDim = cfg_.lutVndfSamplesPerDim;
		u.cloudeEigenTol = cfg_.cloudeEigenTolerance;
		u.whiteFurnaceCeiling = cfg_.whiteFurnaceCeiling;

		const NSUInteger tg = std::min<NSUInteger>( 64u, psoDonaldson_.maxTotalThreadsPerThreadgroup );
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		[enc setComputePipelineState:psoDonaldson_];
		[enc setBytes:&u length:sizeof( u ) atIndex:0u];
		[enc setBuffer:donInBuf_ offset:0u atIndex:1u];
		[enc setBuffer:donOutBuf_ offset:0u atIndex:2u];
		[enc dispatchThreads:MTLSizeMake( safeCount, 1u, 1u ) threadsPerThreadgroup:MTLSizeMake( tg, 1u, 1u )];
		[enc endEncoding];
	}

	[[nodiscard]] const MicrofacetAlbedoLut* lutContents() const noexcept {
		return ( isEnabled() && lutBuf_ != nil )
				   ? static_cast<const MicrofacetAlbedoLut*>( lutBuf_.contents )
				   : nullptr;
	}

	[[nodiscard]] std::span<const SpmtPolarizedResult> polarizedResults( uint32_t count ) const noexcept {
		if ( !isEnabled() || polOutBuf_ == nil ) {
			return {};
		}
		return std::span<const SpmtPolarizedResult>(
			static_cast<const SpmtPolarizedResult*>( polOutBuf_.contents ), std::min( count, maxBatchCapacity() ) );
	}

	[[nodiscard]] std::span<const SpmtAddingDoublingResult>
	addingDoublingResults( uint32_t count ) const noexcept {
		if ( !isEnabled() || adOutBuf_ == nil ) {
			return {};
		}
		return std::span<const SpmtAddingDoublingResult>(
			static_cast<const SpmtAddingDoublingResult*>( adOutBuf_.contents ),
			std::min( count, maxBatchCapacity() ) );
	}

	[[nodiscard]] std::span<const SpmtDonaldsonResult> donaldsonResults( uint32_t count ) const noexcept {
		if ( !isEnabled() || donOutBuf_ == nil ) {
			return {};
		}
		return std::span<const SpmtDonaldsonResult>(
			static_cast<const SpmtDonaldsonResult*>( donOutBuf_.contents ), std::min( count, maxBatchCapacity() ) );
	}

private:
	static void setError( std::string* dst, const std::string& msg ) {
		if ( dst != nullptr ) {
			*dst = msg;
		}
	}

	SpectralPolarizedMultiBounceTransportConfig cfg_{};
	bool initialized_ = false;
	size_t gpuAllocatedBytes_ = 0u;

	id<MTLDevice> device_ = nil;
	id<MTLComputePipelineState> psoGenerateLut_ = nil;
	id<MTLComputePipelineState> psoFinalizeLutAvg_ = nil;
	id<MTLComputePipelineState> psoPolarized_ = nil;
	id<MTLComputePipelineState> psoAddingDoubling_ = nil;
	id<MTLComputePipelineState> psoDonaldson_ = nil;

	id<MTLBuffer> lutBuf_ = nil;
	id<MTLBuffer> polInBuf_ = nil;
	id<MTLBuffer> polOutBuf_ = nil;
	id<MTLBuffer> adInBuf_ = nil;
	id<MTLBuffer> adOutBuf_ = nil;
	id<MTLBuffer> donInBuf_ = nil;
	id<MTLBuffer> donOutBuf_ = nil;
};

#endif // __OBJC__

} // namespace engine::shaders::frontier
