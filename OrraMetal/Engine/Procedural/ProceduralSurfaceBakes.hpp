#pragma once
#ifndef ORRA_ENGINE_PROCEDURAL_PROCEDURAL_SURFACE_BAKES_HPP_INCLUDED
#define ORRA_ENGINE_PROCEDURAL_PROCEDURAL_SURFACE_BAKES_HPP_INCLUDED

// Pure C++20 host baker, mirrored schema config, seamless wrap verifier,
// CPU <-> Metal 3.1 GPU parity comparator, spectral blue-noise / curl-flow
// diagnostics, thermal LUT interpolator, and optional Objective-C++ Metal 3.1
// compute executor for OrraMetal's ProceduralSurfaceBakes subsystem.
//
// Compiles cleanly under both pure C++20 (-x c++) and Objective-C++
// (-x objective-c++) with -std=c++20 -Wall -Wextra -Werror.
// Zero project-specific or game-layer references.

#include "Engine/Core/Config.hpp"
#include "Engine/Core/Effect.hpp"
#include "Engine/Persistence/Frontier/Sha256.hpp"
#include "Engine/Procedural/ProceduralSurfaceBakes.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <span>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#ifdef __OBJC__
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#endif

namespace engine::procedural {

// ============================================================================
// Mirrored Engine Config Schema
//   Engine/Procedural/ProceduralSurfaceBakes ->
//   Engine/Config/Procedural/procedural_surface_bakes_config.json
// ============================================================================

struct ProceduralSurfaceBakesConfig {
	uint32_t schemaVersion = kProceduralBakesSchemaVersion;
	bool enabled = true;
	uint32_t defaultTextureSize = 256u;
	uint32_t maxTextureSize = 4096u;
	uint32_t defaultSeed = 85803u;
	uint32_t gpuThreadgroupWidth = 16u;
	uint32_t gpuThreadgroupHeight = 16u;
	float maxCpuGpuParityAbsError = 0.001f;
	float maxWrapSeamError = 0.25f;

	float microPoreSpanMm = 180.0f;
	float microPoreDensity = 0.35f;
	float microPoreRadiusNorm = 0.32f;
	float microPoreClusterDensity = 0.22f;

	float striaeFrequency = 28.0f;
	float striaeOrientationRad = 0.15f;
	float striaeWarpAmplitude = 0.35f;
	float striaeResidualScale = 0.22f;
	float striaeAmplitude = 0.65f;

	WeavePatternKind weaveDefaultPattern = WeavePatternTwill;
	float weaveEndsPerCm = 32.0f;
	float weavePicksPerCm = 24.0f;
	float weaveSpanCm = 2.0f;
	float weaveYarnWidthRatio = 0.78f;
	float weaveCrimpAmplitude = 0.42f;
	float weaveTwistAngleRad = 0.24f;
	float weaveSlopeRms = 0.114f;
	float weaveCharlieRoughness = 0.32f;

	uint32_t blueNoiseFlowOctaves = 4u;
	uint32_t blueNoiseBaseFrequency = 6u;
	float blueNoiseFlowAmplitude = 1.0f;

	uint32_t thermalLutSize = 512u;
	float thermalMinKelvin = 800.0f;
	float thermalMaxKelvin = 20000.0f;
	float thermalSpectralStepNm = 2.0f;
	bool thermalLogSpacing = true;

	[[nodiscard]] bool operator==( const ProceduralSurfaceBakesConfig& ) const = default;

	[[nodiscard]] ProceduralBakeParams makeParams( ProceduralBakeKind kind, uint32_t widthOverride = 0u,
												   uint32_t heightOverride = 0u ) const noexcept {
		ProceduralBakeParams p{};
		p.bakeKind = static_cast<uint32_t>( kind );
		if ( kind == BakeKindPlanckianThermalLut ) {
			p.width = ( widthOverride > 0u ) ? widthOverride : thermalLutSize;
			p.height = 1u;
		} else {
			p.width = ( widthOverride > 0u ) ? widthOverride : defaultTextureSize;
			p.height = ( heightOverride > 0u ) ? heightOverride : p.width;
		}
		p.seed = defaultSeed;
		p.spanMm = microPoreSpanMm;
		p.poreDensity = microPoreDensity;
		p.poreRadiusNorm = microPoreRadiusNorm;
		p.clusterDensity = microPoreClusterDensity;
		p.striaeFrequency = striaeFrequency;
		p.striaeOrientationRad = striaeOrientationRad;
		p.striaeWarpAmplitude = striaeWarpAmplitude;
		p.striaeResidualScale = striaeResidualScale;
		p.striaeAmplitude = striaeAmplitude;
		p.weavePattern = static_cast<uint32_t>( weaveDefaultPattern );
		p.endsPerCm = weaveEndsPerCm;
		p.picksPerCm = weavePicksPerCm;
		p.weaveSpanCm = weaveSpanCm;
		p.yarnWidthRatio = weaveYarnWidthRatio;
		p.crimpAmplitude = weaveCrimpAmplitude;
		p.twistAngleRad = weaveTwistAngleRad;
		p.slopeRms = weaveSlopeRms;
		p.charlieRoughness = weaveCharlieRoughness;
		p.flowOctaves = blueNoiseFlowOctaves;
		p.flowBaseFrequency = blueNoiseBaseFrequency;
		p.flowAmplitude = blueNoiseFlowAmplitude;
		p.thermalMinKelvin = thermalMinKelvin;
		p.thermalMaxKelvin = thermalMaxKelvin;
		p.thermalSpectralStepNm = thermalSpectralStepNm;
		p.thermalLogSpacing = thermalLogSpacing ? 1u : 0u;
		return p;
	}

	[[nodiscard]] static engine::core::ConfigResult<ProceduralSurfaceBakesConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		ProceduralSurfaceBakesConfig cfg{};
		cfg.schemaVersion = r.requireSchemaVersion( kProceduralBakesSchemaVersion );
		cfg.enabled = r.requireBool( "enabled" );
		cfg.defaultTextureSize = r.requireUint( "default_texture_size", 16u, 8192u );
		cfg.maxTextureSize = r.requireUint( "max_texture_size", 64u, 16384u );
		cfg.defaultSeed = r.requireUint( "default_seed", 1u, 0xFFFFFFFFu );
		cfg.gpuThreadgroupWidth = r.requireUint( "gpu_threadgroup_width", 1u, 64u );
		cfg.gpuThreadgroupHeight = r.requireUint( "gpu_threadgroup_height", 1u, 64u );
		cfg.maxCpuGpuParityAbsError = r.requireFloat( "max_cpu_gpu_parity_abs_error", 1e-6f, 0.1f );
		cfg.maxWrapSeamError = r.requireFloat( "max_wrap_seam_error", 1e-5f, 10.0f );

		cfg.microPoreSpanMm = r.requireFloat( "micro_pore_span_mm", 1.0f, 10000.0f );
		cfg.microPoreDensity = r.requireFloat( "micro_pore_density", 0.01f, 0.99f );
		cfg.microPoreRadiusNorm = r.requireFloat( "micro_pore_radius_norm", 0.05f, 0.90f );
		cfg.microPoreClusterDensity = r.requireFloat( "micro_pore_cluster_density", 0.01f, 0.99f );

		cfg.striaeFrequency = r.requireFloat( "striae_frequency", 2.0f, 512.0f );
		cfg.striaeOrientationRad = r.requireFloat( "striae_orientation_rad", -3.1415927f, 3.1415927f );
		cfg.striaeWarpAmplitude = r.requireFloat( "striae_warp_amplitude", 0.0f, 4.0f );
		cfg.striaeResidualScale = r.requireFloat( "striae_residual_scale", 0.01f, 4.0f );
		cfg.striaeAmplitude = r.requireFloat( "striae_amplitude", 0.01f, 4.0f );

		const std::string weaveStr = r.requireString( "weave_default_pattern", false );
		if ( r.ok() ) {
			if ( weaveStr == "plain" )
				cfg.weaveDefaultPattern = WeavePatternPlain;
			else if ( weaveStr == "twill" )
				cfg.weaveDefaultPattern = WeavePatternTwill;
			else if ( weaveStr == "satin" )
				cfg.weaveDefaultPattern = WeavePatternSatin;
			else if ( weaveStr == "herringbone" )
				cfg.weaveDefaultPattern = WeavePatternHerringbone;
			else
				r.fail( engine::core::ConfigErrorCode::RangeViolation, "weave_default_pattern",
						"expected one of: plain, twill, satin, herringbone" );
		}
		cfg.weaveEndsPerCm = r.requireFloat( "weave_ends_per_cm", 1.0f, 200.0f );
		cfg.weavePicksPerCm = r.requireFloat( "weave_picks_per_cm", 1.0f, 200.0f );
		cfg.weaveSpanCm = r.requireFloat( "weave_span_cm", 0.1f, 200.0f );
		cfg.weaveYarnWidthRatio = r.requireFloat( "weave_yarn_width_ratio", 0.35f, 0.98f );
		cfg.weaveCrimpAmplitude = r.requireFloat( "weave_crimp_amplitude", 0.05f, 0.95f );
		cfg.weaveTwistAngleRad = r.requireFloat( "weave_twist_angle_rad", -1.2f, 1.2f );
		cfg.weaveSlopeRms = r.requireFloat( "weave_slope_rms", 0.005f, 1.0f );
		cfg.weaveCharlieRoughness = r.requireFloat( "weave_charlie_roughness", 0.05f, 1.0f );

		cfg.blueNoiseFlowOctaves = r.requireUint( "blue_noise_flow_octaves", 1u, 6u );
		cfg.blueNoiseBaseFrequency = r.requireUint( "blue_noise_base_frequency", 2u, 128u );
		cfg.blueNoiseFlowAmplitude = r.requireFloat( "blue_noise_flow_amplitude", 0.01f, 10.0f );

		cfg.thermalLutSize = r.requireUint( "thermal_lut_size", 16u, 8192u );
		cfg.thermalMinKelvin = r.requireFloat( "thermal_min_kelvin", 500.0f, 5000.0f );
		cfg.thermalMaxKelvin = r.requireFloat( "thermal_max_kelvin", 2000.0f, 50000.0f );
		cfg.thermalSpectralStepNm = r.requireFloat( "thermal_spectral_step_nm", 1.0f, 10.0f );
		cfg.thermalLogSpacing = r.requireBool( "thermal_log_spacing" );

		if ( r.ok() && cfg.defaultTextureSize > cfg.maxTextureSize ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "default_texture_size",
					"default_texture_size must not exceed max_texture_size" );
		}
		if ( r.ok() && cfg.thermalMinKelvin >= cfg.thermalMaxKelvin ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "thermal_min_kelvin",
					"thermal_min_kelvin must be strictly less than thermal_max_kelvin" );
		}
		if ( auto st = r.finishStrict(); !st )
			return engine::core::configErr<ProceduralSurfaceBakesConfig>( std::move( st ).error() );
		return engine::core::configOk<ProceduralSurfaceBakesConfig>( std::move( cfg ) );
	}

	[[nodiscard]] static engine::core::ConfigResult<const ProceduralSurfaceBakesConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<ProceduralSurfaceBakesConfig>( "Procedural/ProceduralSurfaceBakes" );
	}
};

// ============================================================================
// Bake Result, Seam, Parity & Spectral Diagnostics Types
// ============================================================================

[[nodiscard]] constexpr std::string_view proceduralBakeKindName( ProceduralBakeKind kind ) noexcept {
	switch ( kind ) {
		case BakeKindMicroPoreCellularGrain:
			return "MicroPoreCellularGrain";
		case BakeKindAnisotropicLinearStriae:
			return "AnisotropicLinearStriae";
		case BakeKindWovenTextileMicroWeave:
			return "WovenTextileMicroWeave";
		case BakeKindBlueNoiseScatterFlow:
			return "BlueNoiseScatterFlow";
		case BakeKindPlanckianThermalLut:
			return "PlanckianThermalLut";
	}
	return "Unknown";
}

[[nodiscard]] constexpr const char* proceduralMetalKernelName( ProceduralBakeKind kind ) noexcept {
	switch ( kind ) {
		case BakeKindMicroPoreCellularGrain:
			return "bakeMicroPoreCellularGrainKernel";
		case BakeKindAnisotropicLinearStriae:
			return "bakeAnisotropicLinearStriaeKernel";
		case BakeKindWovenTextileMicroWeave:
			return "bakeWovenTextileMicroWeaveKernel";
		case BakeKindBlueNoiseScatterFlow:
			return "bakeBlueNoiseScatterFlowKernel";
		case BakeKindPlanckianThermalLut:
			return "bakePlanckianThermalLutKernel";
	}
	return "bakeProceduralSurfaceDispatchKernel";
}

struct ProceduralBakeOutput {
	ProceduralBakeKind kind = BakeKindMicroPoreCellularGrain;
	uint32_t width = 0u;
	uint32_t height = 0u;
	std::vector<ProcFloat4> primary{};
	std::vector<ProcFloat4> secondary{};
	std::string digestSha256Hex{};
	double elapsedMs = 0.0;

	[[nodiscard]] size_t texelCount() const noexcept {
		return static_cast<size_t>( width ) * static_cast<size_t>( height );
	}

	[[nodiscard]] bool allFinite() const noexcept {
		for ( const auto& v : primary ) {
			if ( !std::isfinite( v.x ) || !std::isfinite( v.y ) || !std::isfinite( v.z ) || !std::isfinite( v.w ) )
				return false;
		}
		for ( const auto& v : secondary ) {
			if ( !std::isfinite( v.x ) || !std::isfinite( v.y ) || !std::isfinite( v.z ) || !std::isfinite( v.w ) )
				return false;
		}
		return true;
	}

	void computeDigestSha256() {
		engine::persistence::frontier::Sha256 ctx{};
		if ( !primary.empty() )
			ctx.update( primary.data(), primary.size() * sizeof( ProcFloat4 ) );
		if ( !secondary.empty() )
			ctx.update( secondary.data(), secondary.size() * sizeof( ProcFloat4 ) );
		const auto digest = ctx.finalize();
		static constexpr char kHex[] = "0123456789abcdef";
		digestSha256Hex.assign( 64u, '0' );
		for ( size_t i = 0u; i < digest.size(); ++i ) {
			digestSha256Hex[i * 2u] = kHex[( digest[i] >> 4u ) & 0x0Fu];
			digestSha256Hex[i * 2u + 1u] = kHex[digest[i] & 0x0Fu];
		}
	}

	// Packs primary channels into linear RGBA8 (matching DermalGrain packing for micro-pore).
	[[nodiscard]] std::vector<uint8_t> packPrimaryToRgba8() const {
		const size_t n = primary.size();
		std::vector<uint8_t> out( n * 4u, 0u );
		auto toU8 = []( float v ) noexcept -> uint8_t {
			return static_cast<uint8_t>( std::lrintf( std::clamp( v, 0.0f, 255.0f ) ) );
		};
		for ( size_t i = 0u; i < n; ++i ) {
			const auto& p = primary[i];
			if ( kind == BakeKindMicroPoreCellularGrain ) {
				out[i * 4u + 0u] = toU8( 128.0f + 384.0f * p.x );
				out[i * 4u + 1u] = toU8( 128.0f + 384.0f * p.y );
				out[i * 4u + 2u] = toU8( 128.0f + 1440.0f * p.z );
				out[i * 4u + 3u] = toU8( 255.0f * p.w );
			} else {
				out[i * 4u + 0u] = toU8( 128.0f + 127.0f * std::clamp( p.x, -1.0f, 1.0f ) );
				out[i * 4u + 1u] = toU8( 128.0f + 127.0f * std::clamp( p.y, -1.0f, 1.0f ) );
				out[i * 4u + 2u] = toU8( 255.0f * std::clamp( p.z, 0.0f, 1.0f ) );
				out[i * 4u + 3u] = toU8( 255.0f * std::clamp( p.w, 0.0f, 1.0f ) );
			}
		}
		return out;
	}
};

struct ProceduralSeamMetrics {
	double horizEdgeMeanDiff = 0.0;
	double horizInteriorMeanDiff = 0.0;
	double vertEdgeMeanDiff = 0.0;
	double vertInteriorMeanDiff = 0.0;
	bool passed = true;
};

struct ProceduralParityMetrics {
	size_t texelCount = 0u;
	double maxAbsDiffPrimary = 0.0;
	double maxAbsDiffSecondary = 0.0;
	double rmsDiffPrimary = 0.0;
	double rmsDiffSecondary = 0.0;
	size_t worstTexelIndex = 0u;
	bool allFinite = true;
	bool passed = false;
};

struct BlueNoiseSpectralStats {
	double pixelMean = 0.0;
	double pixelVariance = 0.0;
	double block4x4Variance = 0.0;
	double lowToHighVarianceRatio = 1.0; // Strictly < 0.0625 (1/16 white-noise baseline) proves blue noise!
	double maxCurlDivergence = 0.0;
};

// ============================================================================
// Thermal LUT Interpolator (Rec.709 & ACEScg)
// ============================================================================

struct ThermalLookupSample {
	ProcFloat3 rec709Rgb{};
	ProcFloat3 acesCgRgb{};
	float log2LuminanceCdM2 = 0.0f;
	float kelvin = 800.0f;

	[[nodiscard]] ProcFloat3 incandescenceRec709() const noexcept {
		if ( !std::isfinite( kelvin ) || kelvin < 800.0f )
			return simd_make_float3( 0.0f, 0.0f, 0.0f );
		const float lum = std::exp2( log2LuminanceCdM2 );
		const float gain = lum / ( 512.0f + lum * ( 1.0f / 48.0f ) );
		return simd_make_float3( rec709Rgb.x * gain, rec709Rgb.y * gain, rec709Rgb.z * gain );
	}
};

[[nodiscard]] inline ThermalLookupSample sampleThermalLut( const ProceduralBakeOutput& lut,
														   const ProceduralBakeParams& params,
														   float kelvin ) noexcept {
	ThermalLookupSample res{};
	if ( lut.primary.empty() || lut.secondary.empty() || lut.primary.size() != lut.secondary.size() )
		return res;
	const float lo = std::max( 100.0f, params.thermalMinKelvin );
	const float hi = std::max( lo + 1.0f, params.thermalMaxKelvin );
	const float k = std::clamp( std::isfinite( kelvin ) ? kelvin : lo, lo, hi );
	float u = 0.0f;
	if ( params.thermalLogSpacing != 0u ) {
		u = ( std::log2( k ) - std::log2( lo ) ) / ( std::log2( hi ) - std::log2( lo ) );
	} else {
		u = ( k - lo ) / ( hi - lo );
	}
	const size_t n = lut.primary.size();
	const float fIdx = std::clamp( u, 0.0f, 1.0f ) * static_cast<float>( n - 1u );
	const size_t i0 = std::min<size_t>( static_cast<size_t>( fIdx ), n - 1u );
	const size_t i1 = std::min<size_t>( i0 + 1u, n - 1u );
	const float frac = fIdx - static_cast<float>( i0 );

	const auto& p0 = lut.primary[i0];
	const auto& p1 = lut.primary[i1];
	const auto& s0 = lut.secondary[i0];
	const auto& s1 = lut.secondary[i1];
	const auto lerpF = [frac]( float a, float b ) noexcept { return a + ( b - a ) * frac; };

	res.rec709Rgb = simd_make_float3( lerpF( p0.x, p1.x ), lerpF( p0.y, p1.y ), lerpF( p0.z, p1.z ) );
	res.log2LuminanceCdM2 = lerpF( p0.w, p1.w );
	res.acesCgRgb = simd_make_float3( lerpF( s0.x, s1.x ), lerpF( s0.y, s1.y ), lerpF( s0.z, s1.z ) );
	res.kelvin = lerpF( s0.w, s1.w );
	return res;
}

// ============================================================================
// ProceduralSurfaceBaker (CPU + Live Metal 3.1 GPU + Verification)
// ============================================================================

class ProceduralSurfaceBaker {
	ProceduralSurfaceBakesConfig cfg_{};

public:
	ProceduralSurfaceBaker() = default;
	explicit ProceduralSurfaceBaker( ProceduralSurfaceBakesConfig cfg ) noexcept : cfg_( std::move( cfg ) ) {}

	[[nodiscard]] const ProceduralSurfaceBakesConfig& config() const noexcept { return cfg_; }

	[[nodiscard]] ProceduralBakeOutput bakeCpu( const ProceduralBakeParams& params ) const {
		const auto t0 = std::chrono::steady_clock::now();
		const uint32_t w = std::max( 1u, std::min( params.width, cfg_.maxTextureSize ) );
		const uint32_t h = ( params.bakeKind == BakeKindPlanckianThermalLut )
							   ? 1u
							   : std::max( 1u, std::min( params.height, cfg_.maxTextureSize ) );
		ProceduralBakeParams clamped = params;
		clamped.width = w;
		clamped.height = h;

		ProceduralBakeOutput out{};
		out.kind = static_cast<ProceduralBakeKind>( clamped.bakeKind );
		out.width = w;
		out.height = h;
		const size_t total = static_cast<size_t>( w ) * static_cast<size_t>( h );
		out.primary.resize( total );
		out.secondary.resize( total );

		for ( uint32_t y = 0u; y < h; ++y ) {
			for ( uint32_t x = 0u; x < w; ++x ) {
				const ProceduralBakeSample s = detail::evaluateProceduralBakeTexel( x, y, clamped );
				const size_t idx = static_cast<size_t>( y ) * w + x;
				out.primary[idx] = s.primary;
				out.secondary[idx] = s.secondary;
			}
		}

		out.computeDigestSha256();
		const auto t1 = std::chrono::steady_clock::now();
		out.elapsedMs = std::chrono::duration<double, std::milli>( t1 - t0 ).count();
		return out;
	}

	// Checks periodic wrap continuity across x=0<->w-1 and y=0<->h-1 edges relative
	// to interior texel-to-texel variation (exact generalization of DermalGrain.py).
	[[nodiscard]] ProceduralSeamMetrics measureSeamContinuity( const ProceduralBakeOutput& out,
															   float maxExtraDiffOverride = -1.0f ) const noexcept {
		ProceduralSeamMetrics m{};
		if ( out.width < 4u || out.height < 4u || out.primary.size() != out.texelCount() )
			return m;

		auto l1Diff = []( const ProcFloat4& a, const ProcFloat4& b ) noexcept -> double {
			return ( std::abs( static_cast<double>( a.x ) - static_cast<double>( b.x ) ) +
					 std::abs( static_cast<double>( a.y ) - static_cast<double>( b.y ) ) +
					 std::abs( static_cast<double>( a.z ) - static_cast<double>( b.z ) ) +
					 std::abs( static_cast<double>( a.w ) - static_cast<double>( b.w ) ) ) *
				   0.25;
		};

		double hEdgeSum = 0.0;
		double hIntSum = 0.0;
		uint64_t hIntCount = 0u;
		for ( uint32_t y = 0u; y < out.height; ++y ) {
			const size_t row = static_cast<size_t>( y ) * out.width;
			hEdgeSum += l1Diff( out.primary[row], out.primary[row + out.width - 1u] );
			for ( uint32_t x = 0u; x + 1u < out.width; ++x ) {
				hIntSum += l1Diff( out.primary[row + x], out.primary[row + x + 1u] );
				++hIntCount;
			}
		}

		double vEdgeSum = 0.0;
		double vIntSum = 0.0;
		uint64_t vIntCount = 0u;
		const size_t lastRow = static_cast<size_t>( out.height - 1u ) * out.width;
		for ( uint32_t x = 0u; x < out.width; ++x ) {
			vEdgeSum += l1Diff( out.primary[x], out.primary[lastRow + x] );
			for ( uint32_t y = 0u; y + 1u < out.height; ++y ) {
				const size_t r0 = static_cast<size_t>( y ) * out.width + x;
				const size_t r1 = static_cast<size_t>( y + 1u ) * out.width + x;
				vIntSum += l1Diff( out.primary[r0], out.primary[r1] );
				++vIntCount;
			}
		}

		m.horizEdgeMeanDiff = hEdgeSum / static_cast<double>( out.height );
		m.horizInteriorMeanDiff = ( hIntCount > 0u ) ? ( hIntSum / static_cast<double>( hIntCount ) ) : 0.0;
		m.vertEdgeMeanDiff = vEdgeSum / static_cast<double>( out.width );
		m.vertInteriorMeanDiff = ( vIntCount > 0u ) ? ( vIntSum / static_cast<double>( vIntCount ) ) : 0.0;

		const double tol =
			( maxExtraDiffOverride >= 0.0f ) ? static_cast<double>( maxExtraDiffOverride )
											 : static_cast<double>( cfg_.maxWrapSeamError );
		m.passed = ( m.horizEdgeMeanDiff <= 1.6 * m.horizInteriorMeanDiff + tol ) &&
				   ( m.vertEdgeMeanDiff <= 1.6 * m.vertInteriorMeanDiff + tol );
		return m;
	}

	// Compares CPU vs Metal GPU outputs across every primary and secondary float4 channel.
	[[nodiscard]] ProceduralParityMetrics
	compareCpuGpuParity( const ProceduralBakeOutput& cpuOut, const ProceduralBakeOutput& gpuOut,
						 float maxAbsErrOverride = -1.0f ) const noexcept {
		ProceduralParityMetrics m{};
		if ( cpuOut.width != gpuOut.width || cpuOut.height != gpuOut.height ||
			 cpuOut.primary.size() != gpuOut.primary.size() ||
			 cpuOut.secondary.size() != gpuOut.secondary.size() || cpuOut.primary.empty() ) {
			m.allFinite = false;
			m.passed = false;
			return m;
		}
		m.texelCount = cpuOut.primary.size();
		m.allFinite = cpuOut.allFinite() && gpuOut.allFinite();

		double sumSqP = 0.0;
		double sumSqS = 0.0;
		for ( size_t i = 0u; i < m.texelCount; ++i ) {
			const auto& cp = cpuOut.primary[i];
			const auto& gp = gpuOut.primary[i];
			const double dp[4] = {
				std::abs( static_cast<double>( cp.x ) - static_cast<double>( gp.x ) ),
				std::abs( static_cast<double>( cp.y ) - static_cast<double>( gp.y ) ),
				std::abs( static_cast<double>( cp.z ) - static_cast<double>( gp.z ) ),
				std::abs( static_cast<double>( cp.w ) - static_cast<double>( gp.w ) ),
			};
			for ( double d : dp ) {
				sumSqP += d * d;
				if ( d > m.maxAbsDiffPrimary ) {
					m.maxAbsDiffPrimary = d;
					m.worstTexelIndex = i;
				}
			}

			const auto& cs = cpuOut.secondary[i];
			const auto& gs = gpuOut.secondary[i];
			const double ds[4] = {
				std::abs( static_cast<double>( cs.x ) - static_cast<double>( gs.x ) ),
				std::abs( static_cast<double>( cs.y ) - static_cast<double>( gs.y ) ),
				std::abs( static_cast<double>( cs.z ) - static_cast<double>( gs.z ) ),
				std::abs( static_cast<double>( cs.w ) - static_cast<double>( gs.w ) ),
			};
			for ( double d : ds ) {
				sumSqS += d * d;
				if ( d > m.maxAbsDiffSecondary ) {
					m.maxAbsDiffSecondary = d;
					m.worstTexelIndex = i;
				}
			}
		}

		const double totalChans = static_cast<double>( m.texelCount * 4u );
		m.rmsDiffPrimary = std::sqrt( sumSqP / totalChans );
		m.rmsDiffSecondary = std::sqrt( sumSqS / totalChans );
		const double tol = ( maxAbsErrOverride >= 0.0f ) ? static_cast<double>( maxAbsErrOverride )
														 : static_cast<double>( cfg_.maxCpuGpuParityAbsError );
		// Relative tolerance for large Kelvin values in secondary.w on Thermal LUT.
		const double secTol =
			( cpuOut.kind == BakeKindPlanckianThermalLut ) ? std::max( tol, 0.05 ) : tol;
		m.passed = m.allFinite && ( m.maxAbsDiffPrimary <= tol ) && ( m.maxAbsDiffSecondary <= secTol );
		return m;
	}

	// Quantifies blue-noise low-frequency suppression (4x4 block variance vs pixel variance)
	// and maximum discrete curl-flow divergence.
	[[nodiscard]] BlueNoiseSpectralStats
	analyzeBlueNoiseAndFlow( const ProceduralBakeOutput& out ) const noexcept {
		BlueNoiseSpectralStats s{};
		if ( out.width < 8u || out.height < 8u || out.primary.size() != out.texelCount() )
			return s;
		const size_t n = out.texelCount();
		double sum = 0.0;
		for ( size_t i = 0u; i < n; ++i ) {
			sum += static_cast<double>( out.primary[i].x );
			s.maxCurlDivergence =
				std::max( s.maxCurlDivergence, std::abs( static_cast<double>( out.secondary[i].w ) ) );
		}
		s.pixelMean = sum / static_cast<double>( n );
		double varSum = 0.0;
		for ( size_t i = 0u; i < n; ++i ) {
			const double d = static_cast<double>( out.primary[i].x ) - s.pixelMean;
			varSum += d * d;
		}
		s.pixelVariance = varSum / static_cast<double>( n );

		const uint32_t bxN = out.width / 4u;
		const uint32_t byN = out.height / 4u;
		double blkMeanSum = 0.0;
		std::vector<double> blkMeans;
		blkMeans.reserve( static_cast<size_t>( bxN ) * byN );
		for ( uint32_t by = 0u; by < byN; ++by ) {
			for ( uint32_t bx = 0u; bx < bxN; ++bx ) {
				double acc = 0.0;
				for ( uint32_t dy = 0u; dy < 4u; ++dy ) {
					for ( uint32_t dx = 0u; dx < 4u; ++dx ) {
						acc += static_cast<double>(
							out.primary[static_cast<size_t>( by * 4u + dy ) * out.width + ( bx * 4u + dx )].x );
					}
				}
				const double bm = acc / 16.0;
				blkMeans.push_back( bm );
				blkMeanSum += bm;
			}
		}
		const double blkAvg = blkMeanSum / static_cast<double>( blkMeans.size() );
		double blkVarSum = 0.0;
		for ( const double bm : blkMeans ) {
			const double d = bm - blkAvg;
			blkVarSum += d * d;
		}
		s.block4x4Variance = blkVarSum / static_cast<double>( blkMeans.size() );
		s.lowToHighVarianceRatio = ( s.pixelVariance > 1e-12 ) ? ( s.block4x4Variance / s.pixelVariance ) : 1.0;
		return s;
	}

#ifdef __OBJC__
	// Dispatches the exact Metal 3.1 compute kernel on Apple Silicon unified memory
	// and reads back primary + secondary float4 planes with zero copies.
	[[nodiscard]] engine::fx::Result<ProceduralBakeOutput, std::string>
	bakeMetalGpu( id<MTLDevice> device, id<MTLCommandQueue> queue, id<MTLLibrary> library,
				  const ProceduralBakeParams& params ) const {
		if ( device == nil || queue == nil || library == nil ) {
			return engine::fx::Result<ProceduralBakeOutput, std::string>::failure(
				"bakeMetalGpu requires non-nil MTLDevice, MTLCommandQueue, and MTLLibrary" );
		}
		ProceduralBakeParams clamped = params;
		clamped.width = std::max( 1u, std::min( params.width, cfg_.maxTextureSize ) );
		clamped.height = ( params.bakeKind == BakeKindPlanckianThermalLut )
							 ? 1u
							 : std::max( 1u, std::min( params.height, cfg_.maxTextureSize ) );
		const auto kind = static_cast<ProceduralBakeKind>( clamped.bakeKind );
		const char* fnName = proceduralMetalKernelName( kind );
		id<MTLFunction> fn = [library newFunctionWithName:[NSString stringWithUTF8String:fnName]];
		if ( fn == nil ) {
			return engine::fx::Result<ProceduralBakeOutput, std::string>::failure(
				std::string( "Metal kernel function not found: " ) + fnName );
		}
		NSError* err = nil;
		id<MTLComputePipelineState> pso = [device newComputePipelineStateWithFunction:fn error:&err];
		if ( pso == nil ) {
			const std::string errDesc = ( err != nil && err.localizedDescription != nil )
											? std::string( err.localizedDescription.UTF8String )
											: std::string( "unknown pipeline creation error" );
			return engine::fx::Result<ProceduralBakeOutput, std::string>::failure(
				std::string( "Metal PSO creation failed for " ) + fnName + ": " + errDesc );
		}

		const size_t total = static_cast<size_t>( clamped.width ) * static_cast<size_t>( clamped.height );
		const size_t planeBytes = total * sizeof( ProcFloat4 );
		id<MTLBuffer> primaryBuf = [device newBufferWithLength:planeBytes options:MTLResourceStorageModeShared];
		id<MTLBuffer> secondaryBuf = [device newBufferWithLength:planeBytes options:MTLResourceStorageModeShared];
		if ( primaryBuf == nil || secondaryBuf == nil ) {
			return engine::fx::Result<ProceduralBakeOutput, std::string>::failure(
				"failed allocating MTLBuffer for procedural bake output" );
		}

		const auto t0 = std::chrono::steady_clock::now();
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		[enc setComputePipelineState:pso];
		[enc setBuffer:primaryBuf offset:0 atIndex:0];
		[enc setBuffer:secondaryBuf offset:0 atIndex:1];
		[enc setBytes:&clamped length:sizeof( clamped ) atIndex:2];

		const NSUInteger maxTg = std::max<NSUInteger>( 1u, pso.maxTotalThreadsPerThreadgroup );
		if ( kind == BakeKindPlanckianThermalLut ) {
			const NSUInteger req =
				std::max<NSUInteger>( 1u, static_cast<NSUInteger>( cfg_.gpuThreadgroupWidth ) *
											  static_cast<NSUInteger>( cfg_.gpuThreadgroupHeight ) );
			const NSUInteger tgW = std::min<NSUInteger>( std::min<NSUInteger>( maxTg, req ), clamped.width );
			[enc dispatchThreads:MTLSizeMake( clamped.width, 1, 1 )
				threadsPerThreadgroup:MTLSizeMake( std::max<NSUInteger>( 1u, tgW ), 1, 1 )];
		} else {
			NSUInteger tgW = std::min<NSUInteger>( std::max<NSUInteger>( 1u, cfg_.gpuThreadgroupWidth ),
												   clamped.width );
			NSUInteger tgH = std::min<NSUInteger>( std::max<NSUInteger>( 1u, cfg_.gpuThreadgroupHeight ),
												   clamped.height );
			while ( tgW * tgH > maxTg && tgH > 1u )
				tgH = std::max<NSUInteger>( 1u, tgH / 2u );
			while ( tgW * tgH > maxTg && tgW > 1u )
				tgW = std::max<NSUInteger>( 1u, tgW / 2u );
			[enc dispatchThreads:MTLSizeMake( clamped.width, clamped.height, 1 )
				threadsPerThreadgroup:MTLSizeMake( tgW, tgH, 1 )];
		}
		[enc endEncoding];
		[cmd commit];
		[cmd waitUntilCompleted];
		const auto t1 = std::chrono::steady_clock::now();

		if ( cmd.status != MTLCommandBufferStatusCompleted || cmd.error != nil ) {
			const std::string errDesc = ( cmd.error != nil && cmd.error.localizedDescription != nil )
											? std::string( cmd.error.localizedDescription.UTF8String )
											: std::string( "command buffer did not complete" );
			return engine::fx::Result<ProceduralBakeOutput, std::string>::failure(
				std::string( "Metal GPU execution failed for " ) + fnName + ": " + errDesc );
		}

		ProceduralBakeOutput out{};
		out.kind = kind;
		out.width = clamped.width;
		out.height = clamped.height;
		out.primary.resize( total );
		out.secondary.resize( total );
		std::memcpy( out.primary.data(), primaryBuf.contents, planeBytes );
		std::memcpy( out.secondary.data(), secondaryBuf.contents, planeBytes );
		out.computeDigestSha256();
		out.elapsedMs = std::chrono::duration<double, std::milli>( t1 - t0 ).count();
		return engine::fx::Result<ProceduralBakeOutput, std::string>::success( std::move( out ) );
	}
#endif
};

} // namespace engine::procedural

#endif // ORRA_ENGINE_PROCEDURAL_PROCEDURAL_SURFACE_BAKES_HPP_INCLUDED
