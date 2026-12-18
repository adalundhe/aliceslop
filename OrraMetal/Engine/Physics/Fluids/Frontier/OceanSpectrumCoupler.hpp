#pragma once
// Host C++20 Controller, Strict Config Schema, JONSWAP Diagnostics & VRAM Accounting
// for the Multi-Cascade JONSWAP / Tessendorf GPU FFT Ocean & SWE Shoreline Coupler.

#include "Engine/Core/Config.hpp"
#include "Engine/Physics/Fluids/Frontier/OceanSpectrumCoupler.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string_view>
#include <vector>

namespace engine::physics::fluids::frontier {

struct OceanSpectrumCouplerConfig {
	uint32_t fftDim = 256u;
	uint32_t cascadeCount = 2u;
	uint32_t randomSeed = 1337u;
	uint32_t sweStripWidth = 64u;
	uint32_t sweStripHeight = 64u;

	float nearPatchSizeM = 28.f;
	float swellPatchSizeM = 220.f;
	float cascadeSplitWavelengthM = 6.5f;
	float windSpeedMps = 12.f;
	float windDirectionDeg = 35.f;
	float fetchM = 100000.f;
	float jonswapGamma = 3.3f;
	float swellAlignment = 3.5f;
	float swellBias = 0.35f;
	float choppinessLambda = 1.15f;
	float refWaterDepthM = 80.f;
	float spectrumScale = 1.f;
	float dampShortWavesM = 0.04f;

	float foamJacobianBreak = 0.45f;
	float foamJacobianFull = 0.05f;
	float depthAttenScaleM = 3.5f;
	float shoalingExponent = 0.85f;
	float breakingHeightRatio = 0.78f;
	float shoalBreakStrength = 0.65f;
	float sweCoupleMaxDepthM = 4.5f;
	float sweDxM = 0.5f;

	[[nodiscard]] static engine::core::ConfigResult<OceanSpectrumCouplerConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		OceanSpectrumCouplerConfig c{};
		c.fftDim = r.requireUint( "fft_dim", 16u, 2048u );
		c.cascadeCount = r.requireUint( "cascade_count", 1u, 64u );
		c.randomSeed = r.requireUint( "random_seed", 0u, 0xFFFFFFFFu );
		c.sweStripWidth = r.requireUint( "swe_strip_width", 1u, 16384u );
		c.sweStripHeight = r.requireUint( "swe_strip_height", 1u, 16384u );

		c.nearPatchSizeM = r.requireFloat( "near_patch_size_m", 2.f, 200.f );
		c.swellPatchSizeM = r.requireFloat( "swell_patch_size_m", 20.f, 2000.f );
		c.cascadeSplitWavelengthM = r.requireFloat( "cascade_split_wavelength_m", 0.5f, 100.f );
		c.windSpeedMps = r.requireFloat( "wind_speed_mps", 0.5f, 60.f );
		c.windDirectionDeg = r.requireFloat( "wind_direction_deg", -360.f, 360.f );
		c.fetchM = r.requireFloat( "fetch_m", 500.f, 2000000.f );
		c.jonswapGamma = r.requireFloat( "jonswap_gamma", 1.f, 7.f );
		c.swellAlignment = r.requireFloat( "swell_alignment", 0.5f, 20.f );
		c.swellBias = r.requireFloat( "swell_bias", 0.f, 1.f );
		c.choppinessLambda = r.requireFloat( "choppiness_lambda", 0.f, 3.f );
		c.refWaterDepthM = r.requireFloat( "ref_water_depth_m", 1.f, 5000.f );
		c.spectrumScale = r.requireFloat( "spectrum_scale", 0.05f, 10.f );
		c.dampShortWavesM = r.requireFloat( "damp_short_waves_m", 0.001f, 2.f );

		c.foamJacobianBreak = r.requireFloat( "foam_jacobian_break", -1.f, 1.f );
		c.foamJacobianFull = r.requireFloat( "foam_jacobian_full", -2.f, 0.9f );
		c.depthAttenScaleM = r.requireFloat( "depth_atten_scale_m", 0.1f, 50.f );
		c.shoalingExponent = r.requireFloat( "shoaling_exponent", 0.1f, 4.f );
		c.breakingHeightRatio = r.requireFloat( "breaking_height_ratio", 0.1f, 2.f );
		c.shoalBreakStrength = r.requireFloat( "shoal_break_strength", 0.f, 5.f );
		c.sweCoupleMaxDepthM = r.requireFloat( "swe_couple_max_depth_m", 0.2f, 50.f );
		c.sweDxM = r.requireFloat( "swe_dx_m", 0.05f, 10.f );

		if ( r.ok() && ( c.fftDim & ( c.fftDim - 1u ) ) != 0u ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "fft_dim",
					"fft_dim must be a power of two in [16, 2048]" );
		}
		if ( r.ok() && c.cascadeCount > 1u && c.nearPatchSizeM >= c.swellPatchSizeM ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "near_patch_size_m",
					"near_patch_size_m must be strictly less than swell_patch_size_m" );
		}
		if ( r.ok() && c.foamJacobianFull >= c.foamJacobianBreak ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "foam_jacobian_full",
					"foam_jacobian_full must be strictly less than foam_jacobian_break" );
		}
		if ( auto st = r.finishStrict(); !st )
			return engine::core::configErr<OceanSpectrumCouplerConfig>( std::move( st ).error() );
		return engine::core::configOk<OceanSpectrumCouplerConfig>( c );
	}

	[[nodiscard]] static engine::core::ConfigResult<const OceanSpectrumCouplerConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<OceanSpectrumCouplerConfig>(
			"Physics/Fluids/Frontier/OceanSpectrumCoupler" );
	}
};

struct OceanMemoryFootprint {
	size_t h0SpectrumBytes = 0u;
	size_t fftWorkBytes = 0u;
	size_t rgba16fCascadeBytes = 0u;
	size_t sweCouplerBytes = 0u;
	size_t totalGpuBytes = 0u;
	size_t ueNiagaraOceanBytes = 0u;
	double savingsVsUe = 0.0;
};

[[nodiscard]] inline OceanMemoryFootprint
computeOceanMemoryFootprint( const OceanSpectrumCouplerConfig& cfg ) noexcept {
	OceanMemoryFootprint m{};
	const size_t texelsPerCascade = size_t( cfg.fftDim ) * size_t( cfg.fftDim );
	const size_t nCasc = std::max<size_t>( 1u, cfg.cascadeCount );
	// Initial h0 + omega spectrum: N_cascades * N^2 * 16 B (float4) = 2.0 MiB at 2x 256^2.
	m.h0SpectrumBytes = nCasc * texelsPerCascade * sizeof( OceanVec4 );
	// Transient ping-pong row/column FFT buffers: 2 x 4 packed Hermitian channels * N^2 * 8 B (reused across
	// cascades) = 4.0 MiB at 256^2.
	m.fftWorkBytes = 2u * size_t( kOceanPackedChannels ) * texelsPerCascade * sizeof( OceanVec2 );
	// Compact RGBA16F outputs: dispFoam (8 B) + normalJac (8 B) = 16 B/texel -> 2.0 MiB for 2x 256^2 cascades!
	m.rgba16fCascadeBytes = nCasc * texelsPerCascade * ( sizeof( OceanHalf4 ) * 2u );
	// SWE shoreline handoff strip: W * H * 32 B.
	m.sweCouplerBytes =
		size_t( cfg.sweStripWidth ) * size_t( cfg.sweStripHeight ) * sizeof( OceanSweBoundaryCell );
	m.totalGpuBytes = m.h0SpectrumBytes + m.fftWorkBytes + m.rgba16fCascadeBytes + m.sweCouplerBytes;

	// UE 5.9 Water / Niagara FFT Ocean multi-cascade FP32 RGBA32F butterfly ping-pong + 8 unpacked textures
	// across 2-4 512^2 cascades (~112 MiB).
	m.ueNiagaraOceanBytes = 112u * 1024u * 1024u;
	m.savingsVsUe = m.totalGpuBytes > 0u ? double( m.ueNiagaraOceanBytes ) / double( m.totalGpuBytes ) : 0.0;
	return m;
}

// Analytical JONSWAP significant wave height estimate H_s (meters) for given wind speed U_10 & fetch F
// (Hasselmann et al. 1973 empirical scaling H_s = 0.0016 * U_10 * sqrt(F / g)).
[[nodiscard]] inline float jonswapAnalyticalHsM( float windSpeedMps, float fetchM ) noexcept {
	const float u10 = std::max( 0.5f, windSpeedMps );
	const float f = std::max( 100.f, fetchM );
	return 0.0016f * u10 * std::sqrt( f / kOceanGravityMps2 );
}

[[nodiscard]] inline uint32_t oceanLog2Pow2( uint32_t n ) noexcept {
	uint32_t l = 0u;
	while ( ( 1u << l ) < n && l < 16u )
		++l;
	return l;
}

[[nodiscard]] inline std::vector<OceanSpectrumParams>
makeOceanCascadeParams( const OceanSpectrumCouplerConfig& cfg, float simTimeS ) {
	const uint32_t nCasc = std::max( 1u, cfg.cascadeCount );
	std::vector<OceanSpectrumParams> out( nCasc );
	const uint32_t log2N = oceanLog2Pow2( cfg.fftDim );
	const float windRad = cfg.windDirectionDeg * 0.0174532925f;
	const float kSplit = kOceanTwoPi / std::max( 0.5f, cfg.cascadeSplitWavelengthM );

	for ( uint32_t c = 0u; c < nCasc; ++c ) {
		OceanSpectrumParams& p = out[c];
		const float frac = ( nCasc > 1u ) ? ( float( c ) / float( nCasc - 1u ) ) : 0.f;
		p.fftDim = cfg.fftDim;
		p.fftLog2 = log2N;
		p.cascadeIndex = c;
		p.randomSeed = cfg.randomSeed + c * 9781u;
		p.patchSizeM =
			cfg.nearPatchSizeM * std::pow( cfg.swellPatchSizeM / std::max( 1.e-3f, cfg.nearPatchSizeM ), frac );

		// Non-overlapping band split across arbitrary N cascades:
		// Cascade 0 owns shortest chop -> Cascade N-1 owns longest swell!
		if ( nCasc == 1u ) {
			p.kMinCutRadM = 0.0001f;
			p.kMaxCutRadM = 1.e5f;
		} else if ( nCasc == 2u ) {
			p.kMinCutRadM = ( c == 0u ) ? kSplit : 0.0001f;
			p.kMaxCutRadM = ( c == 0u ) ? 1.e5f : kSplit;
		} else {
			// Geometric wavenumber boundaries matching cascade Nyquist progression.
			const float kHigh = ( c == 0u ) ? 1.e5f : ( kOceanTwoPi / ( p.patchSizeM * 0.25f ) );
			const float nextFrac = float( c + 1u ) / float( nCasc - 1u );
			const float nextPatch =
				cfg.nearPatchSizeM *
				std::pow( cfg.swellPatchSizeM / std::max( 1.e-3f, cfg.nearPatchSizeM ), nextFrac );
			const float kLow = ( c + 1u == nCasc ) ? 0.0001f : ( kOceanTwoPi / ( nextPatch * 0.25f ) );
			p.kMinCutRadM = kLow;
			p.kMaxCutRadM = kHigh;
		}
		p.windSpeedMps = cfg.windSpeedMps;
		p.windDirRad = windRad;
		p.fetchM = cfg.fetchM;
		p.jonswapGamma = cfg.jonswapGamma;
		p.swellAlignment = cfg.swellAlignment;
		p.choppinessLambda = cfg.choppinessLambda;
		p.refWaterDepthM = cfg.refWaterDepthM;
		p.simTimeS = simTimeS;
		p.spectrumScale = cfg.spectrumScale;
		p.foamJacobianBreak = cfg.foamJacobianBreak;
		p.foamJacobianFull = cfg.foamJacobianFull;
		p.dampShortWavesM = cfg.dampShortWavesM;
		p.invScaleOut = 1.f;
		p.fftDirectionSign = 1.f;
		p.channelCount = kOceanPackedChannels;
		p.swellBias = cfg.swellBias;
		p.pad0 = 0.f;
	}
	return out;
}

[[nodiscard]] inline OceanCouplerParams
makeOceanCouplerParams( const OceanSpectrumCouplerConfig& cfg, OceanVec2 sweOriginM, float simTimeS ) noexcept {
	const float windRad = cfg.windDirectionDeg * 0.0174532925f;
	OceanCouplerParams cp{};
	cp.fftDim = cfg.fftDim;
	cp.sweWidth = cfg.sweStripWidth;
	cp.sweHeight = cfg.sweStripHeight;
	cp.cascadeCount = std::max( 1u, cfg.cascadeCount );
	cp.nearPatchSizeM = cfg.nearPatchSizeM;
	cp.swellPatchSizeM = cfg.swellPatchSizeM;
	cp.windDirCos = std::cos( windRad );
	cp.windDirSin = std::sin( windRad );
	cp.depthAttenScaleM = cfg.depthAttenScaleM;
	cp.shoalingExponent = cfg.shoalingExponent;
	cp.breakingHeightRatio = cfg.breakingHeightRatio;
	cp.shoalBreakStrength = cfg.shoalBreakStrength;
	cp.foamJacobianBreak = cfg.foamJacobianBreak;
	cp.foamJacobianFull = cfg.foamJacobianFull;
	cp.refSignificantHeightM = jonswapAnalyticalHsM( cfg.windSpeedMps, cfg.fetchM ) * cfg.spectrumScale;
	cp.sweCoupleMaxDepthM = cfg.sweCoupleMaxDepthM;
	cp.sweOriginXM = sweOriginM.x;
	cp.sweOriginYM = sweOriginM.y;
	cp.sweDxM = cfg.sweDxM;
	cp.simTimeS = simTimeS;
	return cp;
}

} // namespace engine::physics::fluids::frontier
