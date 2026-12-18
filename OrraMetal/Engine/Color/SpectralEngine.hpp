#pragma once

#include "Engine/Color/ColorManagement.hpp"
#include "Engine/Color/SpectralEngine.h"
#include "Engine/Core/AllCoreRuntime.hpp"
#include "Engine/Core/Config.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

#if defined( __ARM_NEON )
#include <arm_neon.h>
#endif

#ifdef __OBJC__
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#endif

namespace engine::color {

// ============================================================================
// Illuminant String Parser & SpectralEngineConfig (Strict Mirrored JSON)
// ============================================================================
[[nodiscard]] inline bool parseIlluminantId( std::string_view name, IlluminantId& out ) noexcept {
	if ( name == "cie_d65" ) {
		out = kIlluminantCieD65;
		return true;
	}
	if ( name == "cie_d50" ) {
		out = kIlluminantCieD50;
		return true;
	}
	if ( name == "cie_a" ) {
		out = kIlluminantCieA;
		return true;
	}
	if ( name == "cie_f11" ) {
		out = kIlluminantCieF11;
		return true;
	}
	if ( name == "sodium_vapor_lps_hps" ) {
		out = kIlluminantSodiumVaporLpsHps;
		return true;
	}
	if ( name == "gas_mantle_welsbach" ) {
		out = kIlluminantGasMantleWelsbach;
		return true;
	}
	if ( name == "mercury_arc" ) {
		out = kIlluminantMercuryArc;
		return true;
	}
	if ( name == "white_led_phosphor" ) {
		out = kIlluminantWhiteLedPhosphor;
		return true;
	}
	if ( name == "candle_flame" ) {
		out = kIlluminantCandleFlame;
		return true;
	}
	if ( name == "planck_blackbody" ) {
		out = kIlluminantPlanckBlackbody;
		return true;
	}
	return false;
}

struct SpectralEngineConfig {
	IlluminantId defaultIlluminant = kIlluminantCieD65;
	ColorSpaceId defaultUpliftSpace = kColorSpaceRec709_sRgb;
	uint32_t quadratureBins = 32u;
	uint32_t seedLutDim = 16u;
	uint32_t gaussNewtonMaxIters = 16u;
	uint32_t gpuPolishIters = 3u;
	float gaussNewtonTolerance = 1e-5f;
	float maxCoeffMagnitude = 180.0f;
	uint32_t defaultMultiBounceCount = 4u;
	bool enableFluorescence = true;
	float defaultFluorescenceQuantumYield = 0.72f;
	bool useAllCoresForLutBuild = true;
	uint32_t defaultGpuBatchCapacity = 4096u;

	[[nodiscard]] static engine::core::ConfigResult<SpectralEngineConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		SpectralEngineConfig cfg{};
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );

		const std::string illumStr = r.requireString( "default_illuminant" );
		if ( !parseIlluminantId( illumStr, cfg.defaultIlluminant ) && r.ok() ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "default_illuminant",
					"unknown illuminant identifier" );
		}

		const std::string csStr = r.requireString( "default_uplift_space" );
		if ( !parseColorSpaceId( csStr, cfg.defaultUpliftSpace ) && r.ok() ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "default_uplift_space",
					"unknown color space identifier" );
		}

		cfg.quadratureBins = r.requireUint( "quadrature_bins", 8u, 1024u );
		cfg.seedLutDim = r.requireUint( "seed_lut_dim", 2u, 256u );
		cfg.gaussNewtonMaxIters = r.requireUint( "gauss_newton_max_iters", 1u, 1024u );
		cfg.gpuPolishIters = r.requireUint( "gpu_polish_iters", 0u, 256u );
		cfg.gaussNewtonTolerance = r.requireFloat( "gauss_newton_tolerance", 1e-8f, 1.0f );
		cfg.maxCoeffMagnitude = r.requireFloat( "max_coeff_magnitude", 1.0f, 100000.0f );
		cfg.defaultMultiBounceCount = r.requireUint( "default_multi_bounce_count", 1u, 1024u );
		cfg.enableFluorescence = r.requireBool( "enable_fluorescence" );
		cfg.defaultFluorescenceQuantumYield =
			r.requireFloat( "default_fluorescence_quantum_yield", 0.0f, 1.0f );
		cfg.useAllCoresForLutBuild = r.requireBool( "use_all_cores_for_lut_build" );
		cfg.defaultGpuBatchCapacity = r.requireUint( "default_gpu_batch_capacity", 1u, 16777216u );

		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<SpectralEngineConfig>( std::move( st ).error() );
		}
		return engine::core::configOk<SpectralEngineConfig>( cfg );
	}

	[[nodiscard]] static engine::core::ConfigResult<const SpectralEngineConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<SpectralEngineConfig>( "Color/SpectralEngine" );
	}
};

// ============================================================================
// High-Resolution 81-Bin Physical Reflectance Curve (380-780 nm @ 5 nm)
// Used for arbitrary measured dye/textile reflectance & true metamerism proofs.
// ============================================================================
struct SpectralCurve81 {
	std::array<float, kSpectralBins81> samples{};
};

// ============================================================================
// Physical Illuminant SPD Table Builder (< 4 KiB Resident Tables!)
// Calibrates CIE_D65 to exact (0.3127, 0.3290) and CIE_D50 to (0.34567, 0.35850)
// and normalizes every illuminant so a flat white reflector yields exact Y = 1.0.
// ============================================================================
namespace spectral_detail {

inline double spdGaussD( double lam, double mu, double sig ) noexcept {
	const double d = ( lam - mu ) / sig;
	return std::exp( -0.5 * d * d );
}

inline double spdPlanckD( double lamNm, double T ) noexcept {
	constexpr double kC2NmK = 14387768.775;
	const double x = kC2NmK / ( lamNm * T );
	const double xRef = kC2NmK / ( 560.0 * T );
	const double ratio = 560.0 / lamNm;
	const double r5 = ratio * ratio * ratio * ratio * ratio;
	return r5 * ( std::exp( xRef ) - 1.0 ) / ( std::exp( x ) - 1.0 );
}

inline std::array<double, kSpectralBins81> buildCalibratedDaylight81( double kelvin, double targetX,
																	  double targetY ) noexcept {
	std::array<double, kSpectralBins81> base{};
	std::array<double, kSpectralBins81> b0{};
	std::array<double, kSpectralBins81> b1{};
	std::array<double, kSpectralBins81> b2{};
	std::array<ColorD3, kSpectralBins81> cmfs{};

	for ( uint32_t i = 0u; i < kSpectralBins81; ++i ) {
		const double lam = 380.0 + 5.0 * double( i );
		const double uv = 0.50 + 0.50 / ( 1.0 + std::exp( -( lam - 405.0 ) / 14.0 ) );
		const double atm = 1.0 - 0.14 * spdGaussD( lam, 760.0, 8.0 ) - 0.08 * spdGaussD( lam, 688.0, 7.0 );
		base[i] = std::max( spdPlanckD( lam, kelvin ) * uv * atm, 1e-4 );
		b0[i] = base[i] * spdGaussD( lam, 455.0, 75.0 );
		b1[i] = base[i] * spdGaussD( lam, 545.0, 75.0 );
		b2[i] = base[i] * spdGaussD( lam, 635.0, 75.0 );
		const ColorF3 c = spectralCie1931Cmf( float( lam ) );
		cmfs[i] = ColorD3{ double( c.x ), double( c.y ), double( c.z ) };
	}

	double sumY = 0.0;
	for ( uint32_t i = 0u; i < kSpectralBins81; ++i ) {
		sumY += base[i] * cmfs[i].y;
	}
	const double invY = 1.0 / sumY;
	double x0[3] = { 0.0, 0.0, 0.0 };
	double A[3][3]{};
	for ( uint32_t i = 0u; i < kSpectralBins81; ++i ) {
		base[i] *= invY;
		b0[i] *= invY;
		b1[i] *= invY;
		b2[i] *= invY;
		const double cv[3] = { cmfs[i].x, cmfs[i].y, cmfs[i].z };
		const double bv[3] = { b0[i], b1[i], b2[i] };
		for ( int r = 0; r < 3; ++r ) {
			x0[r] += base[i] * cv[r];
			for ( int col = 0; col < 3; ++col ) {
				A[r][col] += bv[col] * cv[r];
			}
		}
	}

	const double W[3] = { targetX / targetY, 1.0, ( 1.0 - targetX - targetY ) / targetY };
	const double rhs[3] = { W[0] - x0[0], W[1] - x0[1], W[2] - x0[2] };

	auto det3 = []( const double m[3][3] ) noexcept -> double {
		return m[0][0] * ( m[1][1] * m[2][2] - m[1][2] * m[2][1] ) -
			   m[0][1] * ( m[1][0] * m[2][2] - m[1][2] * m[2][0] ) +
			   m[0][2] * ( m[1][0] * m[2][1] - m[1][1] * m[2][0] );
	};
	const double D = det3( A );
	double w[3] = { 0.0, 0.0, 0.0 };
	for ( int col = 0; col < 3; ++col ) {
		double Aj[3][3];
		std::memcpy( Aj, A, sizeof( A ) );
		for ( int r = 0; r < 3; ++r ) {
			Aj[r][col] = rhs[r];
		}
		w[col] = det3( Aj ) / D;
	}

	std::array<double, kSpectralBins81> out{};
	for ( uint32_t i = 0u; i < kSpectralBins81; ++i ) {
		out[i] = std::max( base[i] + w[0] * b0[i] + w[1] * b1[i] + w[2] * b2[i], 1e-6 );
	}
	return out;
}

inline double evalRawTabulatedSpd( uint32_t illumId, double lam ) noexcept {
	switch ( illumId ) {
		case kIlluminantCieA:
			return spdPlanckD( lam, 2856.0 );
		case kIlluminantCieF11:
			// CIE F11 narrow tri-band fluorescent (436 nm, 544.5 nm, 611.5 nm peaks)
			return 0.04 + 0.42 * spdGaussD( lam, 436.0, 6.5 ) + 0.18 * spdGaussD( lam, 488.0, 7.0 ) +
				   1.00 * spdGaussD( lam, 544.5, 6.0 ) + 0.22 * spdGaussD( lam, 584.0, 7.0 ) +
				   0.96 * spdGaussD( lam, 611.5, 6.5 ) + 0.12 * spdGaussD( lam, 628.0, 7.5 ) +
				   0.06 * spdGaussD( lam, 709.0, 8.0 );
		case kIlluminantSodiumVaporLpsHps:
			// Intense Sodium D-line doublet (589.0 / 589.6 nm) with weak HPS broadening wings
			return 0.0015 + 1.00 * spdGaussD( lam, 589.3, 3.8 ) + 0.075 * spdGaussD( lam, 568.8, 5.2 ) +
				   0.065 * spdGaussD( lam, 615.4, 5.8 );
		case kIlluminantGasMantleWelsbach: {
			// Welsbach 99% ThO2 + 1% CeO2 selective rare-earth incandescent emitter (~2350 K)
			const double em = std::max( 0.05, 0.08 + 0.85 * spdGaussD( lam, 525.0, 48.0 ) +
												  0.42 * spdGaussD( lam, 560.0, 35.0 ) -
												  0.04 * spdGaussD( lam, 680.0, 50.0 ) );
			return spdPlanckD( lam, 2350.0 ) * em;
		}
		case kIlluminantMercuryArc:
			// Classic Hg discharge lines (404.7, 435.8, 546.1, 577.0/579.1 nm)
			return 0.015 + 0.55 * spdGaussD( lam, 404.7, 4.5 ) + 0.92 * spdGaussD( lam, 435.8, 4.5 ) +
				   1.00 * spdGaussD( lam, 546.1, 4.5 ) + 0.82 * spdGaussD( lam, 578.0, 5.0 );
		case kIlluminantWhiteLedPhosphor:
			// InGaN 450 nm blue pump + YAG:Ce broad yellow-green phosphor dome
			return 0.005 + 1.00 * spdGaussD( lam, 450.0, 11.0 ) + 0.72 * spdGaussD( lam, 565.0, 52.0 ) +
				   0.18 * spdGaussD( lam, 608.0, 36.0 );
		case kIlluminantCandleFlame:
			// 1900 K soot blackbody + weak C2 Swan band at 516.5 nm
			return spdPlanckD( lam, 1900.0 ) + 0.04 * spdGaussD( lam, 516.5, 8.0 );
		default:
			return 1.0;
	}
}

} // namespace spectral_detail

inline IlluminantSpdTables buildIlluminantSpdTables() noexcept {
	IlluminantSpdTables t{};
	const auto d65 = spectral_detail::buildCalibratedDaylight81( 6504.0, 0.3127, 0.3290 );
	const auto d50 = spectral_detail::buildCalibratedDaylight81( 5003.0, 0.34567, 0.35850 );

	for ( uint32_t id = 0u; id < kTabulatedIlluminantCount; ++id ) {
		std::array<double, kSpectralBins81> s81{};
		if ( id == kIlluminantCieD65 ) {
			s81 = d65;
		} else if ( id == kIlluminantCieD50 ) {
			s81 = d50;
		} else {
			for ( uint32_t i = 0u; i < kSpectralBins81; ++i ) {
				s81[i] = spectral_detail::evalRawTabulatedSpd( id, 380.0 + 5.0 * double( i ) );
			}
		}

		// Normalize 81-bin curve so sum(s81[i] * cmf_y(lam_i)) == 1.0
		double sumY81 = 0.0;
		for ( uint32_t i = 0u; i < kSpectralBins81; ++i ) {
			sumY81 += s81[i] * double( spectralCie1931Cmf( 380.0f + 5.0f * float( i ) ).y );
		}
		double peak81 = 1e-12;
		for ( uint32_t i = 0u; i < kSpectralBins81; ++i ) {
			s81[i] /= sumY81;
			peak81 = std::max( peak81, s81[i] );
		}
		t.peakScale81[id] = float( peak81 );
		for ( uint32_t i = 0u; i < kSpectralBins81; ++i ) {
			const double norm = std::clamp( s81[i] / peak81, 0.0, 1.0 );
			t.spd81[id][i] = static_cast<uint16_t>( std::lround( norm * 65535.0 ) );
		}

		// Build matching 32-bin quadrature table normalized so sum(s32[b] * cmf_y(lam_b)) == 1.0
		std::array<double, kSpectralBins32> s32{};
		double sumY32 = 0.0;
		for ( uint32_t b = 0u; b < kSpectralBins32; ++b ) {
			const double lam = 380.0 + ( double( b ) + 0.5 ) * ( 400.0 / double( kSpectralBins32 ) );
			const double f = std::clamp( ( lam - 380.0 ) * 0.2, 0.0, 80.0 );
			const uint32_t i0 = std::min<uint32_t>( uint32_t( f ), kSpectralBins81 - 2u );
			const double frac = f - double( i0 );
			s32[b] = s81[i0] * ( 1.0 - frac ) + s81[i0 + 1u] * frac;
			sumY32 += s32[b] * double( spectralCie1931Cmf( float( lam ) ).y );
		}
		double peak32 = 1e-12;
		for ( uint32_t b = 0u; b < kSpectralBins32; ++b ) {
			s32[b] /= sumY32;
			peak32 = std::max( peak32, s32[b] );
		}
		t.peakScale32[id] = float( peak32 );
		for ( uint32_t b = 0u; b < kSpectralBins32; ++b ) {
			const double norm = std::clamp( s32[b] / peak32, 0.0, 1.0 );
			t.spd32[id][b] = static_cast<uint16_t>( std::lround( norm * 65535.0 ) );
		}
	}
	return t;
}

// ============================================================================
// SpectralEngineCpu: 18-Core ARM64 NEON Spectral Uplift, Metamerism & Relight
// ============================================================================
class SpectralEngineCpu {
public:
	SpectralEngineCpu() = default;

	void initialize( const SpectralEngineConfig& cfg, ColorSpaceId upliftSpace ) {
		if ( cfg.quadratureBins < 8u || cfg.quadratureBins > 1024u ) {
			throw std::invalid_argument( "SpectralEngineCpu::initialize: quadratureBins must be in [8, 1024]" );
		}
		cfg_ = cfg;
		upliftSpace_ = upliftSpace;
		tables_ = buildIlluminantSpdTables();
		buildQuadratureWeights( upliftSpace_ );
		buildSeedLut();
	}

	void rebuildForSpace( ColorSpaceId upliftSpace ) {
		upliftSpace_ = upliftSpace;
		buildQuadratureWeights( upliftSpace_ );
		buildSeedLut();
	}

	// Uplifts ANY in-gamut RGB color in `upliftSpace_` to compact 12-byte SpectrumCoeffs.
	[[nodiscard]] SpectrumCoeffs upliftRgb( ColorF3 rgb ) const noexcept {
		const SpectrumCoeffs seed = lookupSeedLutTrilinear( seedLut_.data(), cfg_.seedLutDim, rgb );
		return polishSpectrumCoeffs32( rgb, seed, d65Weights32_.data(), cfg_.gaussNewtonMaxIters,
									   cfg_.maxCoeffMagnitude, cfg_.gaussNewtonTolerance );
	}

	// Batch 18-core parallel RGB -> SpectrumCoeffs uplifting on Apple Silicon CPU.
	void upliftBatchCpu( std::span<const ColorF3> rgbIn, std::span<SpectrumCoeffs> coeffsOut ) const {
		const size_t n = std::min( rgbIn.size(), coeffsOut.size() );
		if ( n == 0u ) {
			return;
		}
		if ( n < 512u ) {
			for ( size_t i = 0u; i < n; ++i ) {
				coeffsOut[i] = upliftRgb( rgbIn[i] );
			}
			return;
		}
		engine::core::allCoreTeam().parallelForRangesDynamic( n, 64u,
															  [&]( size_t begin, size_t end, uint32_t ) {
																  for ( size_t i = begin; i < end; ++i ) {
																	  coeffsOut[i] = upliftRgb( rgbIn[i] );
																  }
															  } );
	}

	// ARM64 NEON 4-wide vectorized D65 round-trip integration back to `upliftSpace_` RGB.
	[[nodiscard]] ColorF3 integrateD65ToUpliftRgbNeon( SpectrumCoeffs c ) const noexcept {
#if defined( __ARM_NEON )
		float32x4_t accR = vdupq_n_f32( 0.0f );
		float32x4_t accG = vdupq_n_f32( 0.0f );
		float32x4_t accB = vdupq_n_f32( 0.0f );
		const float32x4_t vc0 = vdupq_n_f32( c.c0 );
		const float32x4_t vc1 = vdupq_n_f32( c.c1 );
		const float32x4_t vc2 = vdupq_n_f32( c.c2 );
		const float32x4_t vHalf = vdupq_n_f32( 0.5f );
		const float32x4_t vOne = vdupq_n_f32( 1.0f );

		for ( uint32_t i = 0u; i < kSpectralBins32; i += 4u ) {
			const float32x4_t u = vld1q_f32( &u32_[i] );
			const float32x4_t q = vfmaq_f32( vc2, u, vfmaq_f32( vc1, vc0, u ) );
			const float32x4_t denom = vsqrtq_f32( vfmaq_f32( vOne, q, q ) );
			const float32x4_t r = vfmaq_f32( vHalf, vHalf, vdivq_f32( q, denom ) );

			accR = vfmaq_f32( accR, r, vld1q_f32( &wR32_[i] ) );
			accG = vfmaq_f32( accG, r, vld1q_f32( &wG32_[i] ) );
			accB = vfmaq_f32( accB, r, vld1q_f32( &wB32_[i] ) );
		}
		return makeColorF3( vaddvq_f32( accR ), vaddvq_f32( accG ), vaddvq_f32( accB ) );
#else
		ColorF3 rgb = makeColorF3( 0.0f, 0.0f, 0.0f );
		for ( uint32_t i = 0u; i < kSpectralBins32; ++i ) {
			const float r = evalSigmoidReflectanceU( c, d65Weights32_[i].w );
			rgb.x += d65Weights32_[i].x * r;
			rgb.y += d65Weights32_[i].y * r;
			rgb.z += d65Weights32_[i].z * r;
		}
		return rgb;
#endif
	}

	// Integrates an 81-bin arbitrary physical reflectance curve under any illuminant -> CIE XYZ.
	[[nodiscard]] ColorF3 integrateCurve81ToXyz( const SpectralCurve81& curve, IlluminantId illumId,
												 float blackbodyKelvin = 6504.0f ) const noexcept {
		double sumY = 0.0;
		std::array<double, kSpectralBins81> spd{};
		for ( uint32_t i = 0u; i < kSpectralBins81; ++i ) {
			const float lam = 380.0f + 5.0f * float( i );
			spd[i] = double( sampleIlluminantSpd81( tables_, illumId, lam, blackbodyKelvin ) );
			sumY += spd[i] * double( spectralCie1931Cmf( lam ).y );
		}
		const double invY = ( sumY > 1e-12 ) ? ( 1.0 / sumY ) : 1.0;

		double X = 0.0;
		double Y = 0.0;
		double Z = 0.0;
		for ( uint32_t i = 0u; i < kSpectralBins81; ++i ) {
			const float lam = 380.0f + 5.0f * float( i );
			const ColorF3 cmf = spectralCie1931Cmf( lam );
			const double rad = double( curve.samples[i] ) * spd[i] * invY;
			X += rad * double( cmf.x );
			Y += rad * double( cmf.y );
			Z += rad * double( cmf.z );
		}
		return makeColorF3( float( X ), float( Y ), float( Z ) );
	}

	// Integrates a 12-byte SpectrumCoeffs (with k-bounce R(lambda)^k and optional fluorescence) -> CIE XYZ.
	// Uses fast 32-bin table when cfg_.quadratureBins == 32; otherwise integrates at cfg_.quadratureBins bins.
	[[nodiscard]] ColorF3 evalMaterialXyz( const FluorescentMaterial& mat, uint32_t bounceCount,
										   IlluminantId illumId, float blackbodyKelvin = 6504.0f,
										   bool enableFluorescence = true, bool useMonoUv = false,
										   float monoLambdaNm = 390.0f, float monoPower = 1.0f ) const {
		if ( cfg_.quadratureBins == kSpectralBins32 || cmfDynamic_.size() != cfg_.quadratureBins ) {
			return evalSpectralMaterialXyz32( mat, bounceCount, illumId, blackbodyKelvin, enableFluorescence,
											  useMonoUv, monoLambdaNm, monoPower, tables_, cmf32_.data() );
		}
		const uint32_t bins = cfg_.quadratureBins;
		const uint32_t kBounces = bounceCount > 0u ? bounceCount : 1u;
		double sumY = 0.0;
		std::vector<float> spd( bins, 0.0f );
		if ( !useMonoUv ) {
			for ( uint32_t i = 0u; i < bins; ++i ) {
				const float lam = cmfDynamic_[i].w;
				spd[i] = sampleIlluminantSpd81( tables_, illumId, lam, blackbodyKelvin );
				sumY += double( spd[i] ) * double( cmfDynamic_[i].y );
			}
			const float invY = ( sumY > 1e-12 ) ? float( 1.0 / sumY ) : 1.0f;
			for ( uint32_t i = 0u; i < bins; ++i ) {
				spd[i] *= invY;
			}
		}

		float absorbedExEnergy = 0.0f;
		float emNormSum = 0.0f;
		if ( enableFluorescence && mat.quantumYield > 1e-5f ) {
			if ( useMonoUv ) {
				const float rMono = evalSigmoidReflectance( mat.baseReflectance, monoLambdaNm );
				const float exAbs = spectralGaussian( monoLambdaNm, mat.exCenterNm, mat.exSigmaNm );
				absorbedExEnergy = monoPower * colorClamp( 1.0f - rMono, 0.0f, 1.0f ) * exAbs *
								   colorClamp( mat.quantumYield, 0.0f, 1.0f );
			} else {
				for ( uint32_t i = 0u; i < bins; ++i ) {
					const float lam = cmfDynamic_[i].w;
					const float r1 = evalSigmoidReflectance( mat.baseReflectance, lam );
					const float exAbs = spectralGaussian( lam, mat.exCenterNm, mat.exSigmaNm );
					absorbedExEnergy += spd[i] * colorClamp( 1.0f - r1, 0.0f, 1.0f ) * exAbs;
				}
				absorbedExEnergy *= colorClamp( mat.quantumYield, 0.0f, 1.0f );
			}
			for ( uint32_t i = 0u; i < bins; ++i ) {
				const float lam = cmfDynamic_[i].w;
				if ( lam > mat.exCenterNm + 5.0f ) {
					emNormSum += spectralGaussian( lam, mat.emCenterNm, mat.emSigmaNm );
				}
			}
		}
		const float invEmNorm = ( emNormSum > 1e-8f ) ? ( 1.0f / emNormSum ) : 0.0f;

		ColorF3 xyz = makeColorF3( 0.0f, 0.0f, 0.0f );
		for ( uint32_t i = 0u; i < bins; ++i ) {
			const ColorF4 cmf = cmfDynamic_[i];
			const float lam = cmf.w;
			const float r1 = evalSigmoidReflectance( mat.baseReflectance, lam );
			float rk = r1;
			for ( uint32_t b = 1u; b < kBounces; ++b ) {
				rk *= r1;
			}
			const float incident =
				useMonoUv ? ( monoPower * spectralGaussian( lam, monoLambdaNm, 3.5f ) / ( 3.5f * 2.50662827f ) )
						  : spd[i];
			float radiance = rk * incident;
			if ( absorbedExEnergy > 0.0f && lam > mat.exCenterNm + 5.0f ) {
				const float stokesEnergyRatio = colorClamp( mat.exCenterNm / lam, 0.0f, 1.0f );
				const float emPdf = spectralGaussian( lam, mat.emCenterNm, mat.emSigmaNm ) * invEmNorm;
				radiance += absorbedExEnergy * stokesEnergyRatio * emPdf;
			}
			xyz.x += radiance * cmf.x;
			xyz.y += radiance * cmf.y;
			xyz.z += radiance * cmf.z;
		}
		return xyz;
	}

	// Returns exact chromaticity (x, y) of any illuminant SPD in the library.
	[[nodiscard]] ColorF2 illuminantChromaticityXy( IlluminantId illumId,
													float blackbodyKelvin = 6504.0f ) const noexcept {
		SpectralCurve81 flatWhite{};
		flatWhite.samples.fill( 1.0f );
		return xyzToXy( integrateCurve81ToXyz( flatWhite, illumId, blackbodyKelvin ) );
	}

	// Constructs a genuine physically bounded [0, 1] metameric textile pair (swatchA, swatchB):
	//   - Under CIE D65: visually identical (DeltaE2000 < 0.05!)
	//   - Under Sodium Vapor (589 nm) AND Welsbach Gas Mantle (530-560 nm): strongly diverge!
	void constructMetamericPair( ColorF3 targetSrgbD65, SpectralCurve81& outSwatchA,
								 SpectralCurve81& outSwatchB ) const noexcept {
		// Swatch A: smooth broadband Jakob-Hanika reflectance matching targetSrgbD65
		SpectralEngineCpu srgbHelper;
		const bool alreadySrgb = ( upliftSpace_ == kColorSpaceRec709_sRgb );
		const SpectrumCoeffs cA = alreadySrgb ? upliftRgb( targetSrgbD65 ) : [&]() {
			srgbHelper.initialize( cfg_, kColorSpaceRec709_sRgb );
			return srgbHelper.upliftRgb( targetSrgbD65 );
		}();

		for ( uint32_t i = 0u; i < kSpectralBins81; ++i ) {
			outSwatchA.samples[i] = evalSigmoidReflectance( cA, 380.0f + 5.0f * float( i ) );
		}

		// Build 3 D65-weighted CIE CMF basis vectors in R^81
		std::array<std::array<double, kSpectralBins81>, 3> B{};
		for ( uint32_t i = 0u; i < kSpectralBins81; ++i ) {
			const float lam = 380.0f + 5.0f * float( i );
			const double I = double( sampleIlluminantSpd81( tables_, kIlluminantCieD65, lam, 6504.0f ) );
			const ColorF3 cmf = spectralCie1931Cmf( lam );
			B[0][i] = I * double( cmf.x );
			B[1][i] = I * double( cmf.y );
			B[2][i] = I * double( cmf.z );
		}

		// Orthonormalize B via modified Gram-Schmidt
		auto dot81 = []( const std::array<double, kSpectralBins81>& a,
						 const std::array<double, kSpectralBins81>& b ) noexcept -> double {
			double s = 0.0;
			for ( uint32_t i = 0u; i < kSpectralBins81; ++i ) {
				s += a[i] * b[i];
			}
			return s;
		};
		for ( int k = 0; k < 3; ++k ) {
			for ( int j = 0; j < k; ++j ) {
				const double proj = dot81( B[k], B[j] );
				for ( uint32_t i = 0u; i < kSpectralBins81; ++i ) {
					B[k][i] -= proj * B[j][i];
				}
			}
			const double norm = std::sqrt( std::max( dot81( B[k], B[k] ), 1e-20 ) );
			for ( uint32_t i = 0u; i < kSpectralBins81; ++i ) {
				B[k][i] /= norm;
			}
		}

		// Construct dye perturbation with sharp dip at 589 nm (Sodium) & peak at 535 nm (Gas Mantle)
		std::array<double, kSpectralBins81> M{};
		for ( uint32_t i = 0u; i < kSpectralBins81; ++i ) {
			const double lam = 380.0 + 5.0 * double( i );
			M[i] = -1.00 * spectral_detail::spdGaussD( lam, 589.3, 13.0 ) +
				   0.95 * spectral_detail::spdGaussD( lam, 536.0, 14.0 ) +
				   0.55 * spectral_detail::spdGaussD( lam, 632.0, 18.0 ) -
				   0.45 * spectral_detail::spdGaussD( lam, 468.0, 18.0 );
		}

		// Project out exact D65 CMF subspace so integral(M * D65 * CMF) == 0 to ~1e-15!
		for ( int k = 0; k < 3; ++k ) {
			const double proj = dot81( M, B[k] );
			for ( uint32_t i = 0u; i < kSpectralBins81; ++i ) {
				M[i] -= proj * B[k][i];
			}
		}

		// Scale to maximum physical amplitude keeping Swatch B strictly in [0.02, 0.98]
		double maxAlpha = 1e9;
		for ( uint32_t i = 0u; i < kSpectralBins81; ++i ) {
			const double base = double( outSwatchA.samples[i] );
			if ( M[i] > 1e-9 ) {
				maxAlpha = std::min( maxAlpha, ( 0.98 - base ) / M[i] );
			} else if ( M[i] < -1e-9 ) {
				maxAlpha = std::min( maxAlpha, ( base - 0.02 ) / ( -M[i] ) );
			}
		}
		const double alpha = std::max( 0.0, maxAlpha * 0.95 );
		for ( uint32_t i = 0u; i < kSpectralBins81; ++i ) {
			outSwatchB.samples[i] =
				float( std::clamp( double( outSwatchA.samples[i] ) + alpha * M[i], 0.0, 1.0 ) );
		}
	}

	// Evaluates unified spectral optics (Airy thin-film, Beer-Lambert, Kubelka-Munk, Lekner-Dorf)
	// via SpectralOptics.h single source of truth.
	[[nodiscard]] SpectralOpticsBatchResult
	evalOpticsQuery( const SpectralOpticsBatchQuery& q ) const noexcept {
		return evalSpectralOpticsQuery( q );
	}

	void evalOpticsBatchCpu( std::span<const SpectralOpticsBatchQuery> queries,
							 std::span<SpectralOpticsBatchResult> outputs ) const {
		const size_t n = std::min( queries.size(), outputs.size() );
		if ( n == 0u ) {
			return;
		}
		if ( n < 256u ) {
			for ( size_t i = 0u; i < n; ++i ) {
				outputs[i] = evalSpectralOpticsQuery( queries[i] );
			}
			return;
		}
		engine::core::allCoreTeam().parallelForRangesDynamic(
			n, 64u, [&]( size_t begin, size_t end, uint32_t ) {
				for ( size_t i = begin; i < end; ++i ) {
					outputs[i] = evalSpectralOpticsQuery( queries[i] );
				}
			} );
	}

	const SpectralEngineConfig& config() const noexcept { return cfg_; }
	ColorSpaceId upliftSpace() const noexcept { return upliftSpace_; }
	const IlluminantSpdTables& spdTables() const noexcept { return tables_; }
	const std::array<ColorF4, kSpectralBins32>& d65Weights32() const noexcept { return d65Weights32_; }
	const std::array<ColorF4, kSpectralBins32>& cmf32() const noexcept { return cmf32_; }
	const std::vector<SpectrumCoeffs>& seedLut() const noexcept { return seedLut_; }

	[[nodiscard]] size_t residentBytes() const noexcept {
		return sizeof( IlluminantSpdTables ) + seedLut_.size() * sizeof( SpectrumCoeffs ) +
			   sizeof( d65Weights32_ ) + sizeof( cmf32_ );
	}

private:
	void buildQuadratureWeights( ColorSpaceId space ) {
		// Target space XYZ(D65) -> RGB matrix (automatically adapts D65 -> space whitepoint!)
		const ColorF2 d65Xy = standardWhitepointXy( kWhitepointD65 );
		const ColorF3 d65WhiteXyz = xyToXyzWhite( d65Xy );
		const ColorF2 dstWhiteXy = ( space == kColorSpaceCieXyz ) ? d65Xy : colorSpacePrimaries( space ).w;
		const ColorMat3 cat = buildChromaticAdaptationMatrixXy( d65Xy, dstWhiteXy, kAdaptationBradford );
		const ColorMat3 xyzToDst =
			( space == kColorSpaceCieXyz ) ? colorIdentityMat3() : colorSpaceXyzToRgbMatrix( space );
		const ColorMat3 d65XyzToTarget = colorMulMat3( xyzToDst, cat );

		// Compute raw 32-bin D65 XYZ integral and normalize CMF scale to match exact W_D65
		ColorF3 sumXyz = makeColorF3( 0.0f, 0.0f, 0.0f );
		for ( uint32_t i = 0u; i < kSpectralBins32; ++i ) {
			const float lam =
				kSpectralMinNm + ( float( i ) + 0.5f ) * ( kSpectralSpanNm / float( kSpectralBins32 ) );
			const float I = sampleIlluminantSpd32( tables_, kIlluminantCieD65, i, 6504.0f );
			const ColorF3 cmf = spectralCie1931Cmf( lam );
			sumXyz.x += I * cmf.x;
			sumXyz.y += I * cmf.y;
			sumXyz.z += I * cmf.z;
		}
		const ColorF3 cmfScale = makeColorF3( d65WhiteXyz.x / colorMax( sumXyz.x, 1e-8f ),
											  d65WhiteXyz.y / colorMax( sumXyz.y, 1e-8f ),
											  d65WhiteXyz.z / colorMax( sumXyz.z, 1e-8f ) );

		for ( uint32_t i = 0u; i < kSpectralBins32; ++i ) {
			const float lam =
				kSpectralMinNm + ( float( i ) + 0.5f ) * ( kSpectralSpanNm / float( kSpectralBins32 ) );
			const float u = spectralWavelengthToU( lam );
			const float I = sampleIlluminantSpd32( tables_, kIlluminantCieD65, i, 6504.0f );
			const ColorF3 cmf = spectralCie1931Cmf( lam );
			const ColorF3 scaledCmf = makeColorF3( cmf.x * cmfScale.x, cmf.y * cmfScale.y, cmf.z * cmfScale.z );
			cmf32_[i] = makeColorF4( scaledCmf.x, scaledCmf.y, scaledCmf.z, lam );

			const ColorF3 xyzW = makeColorF3( I * scaledCmf.x, I * scaledCmf.y, I * scaledCmf.z );
			const ColorF3 rgbW = colorMulMat3Vec( d65XyzToTarget, xyzW );
			d65Weights32_[i] = makeColorF4( rgbW.x, rgbW.y, rgbW.z, u );

			u32_[i] = u;
			wR32_[i] = rgbW.x;
			wG32_[i] = rgbW.y;
			wB32_[i] = rgbW.z;
		}

		// Populate dynamic quadrature table whenever cfg_.quadratureBins != 32.
		if ( cfg_.quadratureBins != kSpectralBins32 ) {
			const uint32_t bins = cfg_.quadratureBins;
			cmfDynamic_.resize( bins );
			ColorF3 dynSum = makeColorF3( 0.0f, 0.0f, 0.0f );
			for ( uint32_t i = 0u; i < bins; ++i ) {
				const float lam = kSpectralMinNm + ( float( i ) + 0.5f ) * ( kSpectralSpanNm / float( bins ) );
				const float I = sampleIlluminantSpd81( tables_, kIlluminantCieD65, lam, 6504.0f );
				const ColorF3 cmf = spectralCie1931Cmf( lam );
				dynSum.x += I * cmf.x;
				dynSum.y += I * cmf.y;
				dynSum.z += I * cmf.z;
			}
			const ColorF3 dynScale = makeColorF3( d65WhiteXyz.x / colorMax( dynSum.x, 1e-8f ),
												  d65WhiteXyz.y / colorMax( dynSum.y, 1e-8f ),
												  d65WhiteXyz.z / colorMax( dynSum.z, 1e-8f ) );
			for ( uint32_t i = 0u; i < bins; ++i ) {
				const float lam = kSpectralMinNm + ( float( i ) + 0.5f ) * ( kSpectralSpanNm / float( bins ) );
				const ColorF3 cmf = spectralCie1931Cmf( lam );
				cmfDynamic_[i] = makeColorF4( cmf.x * dynScale.x, cmf.y * dynScale.y, cmf.z * dynScale.z, lam );
			}
		} else {
			cmfDynamic_.clear();
		}
	}

	void buildSeedLut() {
		const uint32_t d = cfg_.seedLutDim;
		const size_t total = size_t( d ) * size_t( d ) * size_t( d );
		seedLut_.assign( total, SpectrumCoeffs{ 0.0f, 0.0f, 0.0f } );
		const float invD = 1.0f / float( d - 1u );

		auto fitEntry = [&]( size_t idx ) noexcept {
			const uint32_t x = uint32_t( idx % d );
			const uint32_t y = uint32_t( ( idx / d ) % d );
			const uint32_t z = uint32_t( idx / ( size_t( d ) * size_t( d ) ) );
			const ColorF3 rgb = makeColorF3( float( x ) * invD, float( y ) * invD, float( z ) * invD );
			const float avg = colorClamp( ( rgb.x + rgb.y + rgb.z ) * ( 1.0f / 3.0f ), 1e-4f, 1.0f - 1e-4f );
			const SpectrumCoeffs init{ 0.0f, 0.0f, spectralInvSigmoid( avg ) };
			seedLut_[idx] = polishSpectrumCoeffs32( rgb, init, d65Weights32_.data(), cfg_.gaussNewtonMaxIters,
													cfg_.maxCoeffMagnitude, cfg_.gaussNewtonTolerance );
		};

		if ( cfg_.useAllCoresForLutBuild && total >= 512u ) {
			engine::core::allCoreTeam().parallelForRangesDynamic( total, 64u,
																  [&]( size_t begin, size_t end, uint32_t ) {
																	  for ( size_t i = begin; i < end; ++i ) {
																		  fitEntry( i );
																	  }
																  } );
		} else {
			for ( size_t i = 0u; i < total; ++i ) {
				fitEntry( i );
			}
		}
	}

	SpectralEngineConfig cfg_{};
	ColorSpaceId upliftSpace_ = kColorSpaceRec709_sRgb;
	IlluminantSpdTables tables_{};
	std::array<ColorF4, kSpectralBins32> d65Weights32_{};
	std::array<ColorF4, kSpectralBins32> cmf32_{};
	alignas( 16 ) std::array<float, kSpectralBins32> u32_{};
	alignas( 16 ) std::array<float, kSpectralBins32> wR32_{};
	alignas( 16 ) std::array<float, kSpectralBins32> wG32_{};
	alignas( 16 ) std::array<float, kSpectralBins32> wB32_{};
	std::vector<ColorF4> cmfDynamic_{};
	std::vector<SpectrumCoeffs> seedLut_{};
};

#ifdef __OBJC__

// ============================================================================
// SpectralEngineGpu: 40-Core Metal GPU Spectral Uplifting & Relighting Driver
// ============================================================================
class SpectralEngineGpu {
	static constexpr uint32_t kMaxInFlightFrames = 3u;

	struct RingCursor {
		uint32_t nextSlot = 0u;
		uint32_t lastEncodedSlot = 0u;
		std::array<uint64_t, kMaxInFlightFrames> slotReadyTicket{};
		std::array<const void*, kMaxInFlightFrames> slotCmdPtr{};
	};

public:
	SpectralEngineGpu() = default;

	bool initialize( id<MTLDevice> dev, id<MTLLibrary> lib, const SpectralEngineCpu& cpuEngine,
					 uint32_t initialBatchCapacityOverride = 0u, std::string* errorOut = nullptr ) {
		if ( dev == nil || lib == nil ) {
			setError( errorOut, "SpectralEngineGpu requires valid Metal device and library" );
			return false;
		}
		if ( cpuEngine.config().quadratureBins != kSpectralBins32 ) {
			setError( errorOut, "SpectralEngineGpu requires quadrature_bins == 32 (configured value "
								"unsupported on 32-bin GPU kernels)" );
			return false;
		}
		device_ = dev;
		library_ = lib;
		const uint32_t desired = initialBatchCapacityOverride > 0u ? initialBatchCapacityOverride
																   : cpuEngine.config().defaultGpuBatchCapacity;
		maxBatch_ = std::max( desired, 1u );

		if ( !buildPipeline( @"spectralUpliftBatchKernel", psoUplift_, errorOut ) ) {
			return false;
		}
		if ( !buildPipeline( @"spectralRelightBatchKernel", psoRelight_, errorOut ) ) {
			return false;
		}
		if ( [library_ newFunctionWithName:@"spectralOpticsBatchKernel"] != nil ) {
			if ( !buildPipeline( @"spectralOpticsBatchKernel", psoOptics_, errorOut ) ) {
				return false;
			}
		}

		const MTLResourceOptions shared = MTLResourceStorageModeShared;
		spdTableBuf_ = [device_ newBufferWithBytes:&cpuEngine.spdTables()
											length:sizeof( IlluminantSpdTables )
										   options:shared];
		completionEvent_ = [device_ newSharedEvent];
		if ( completionEvent_ != nil ) {
			completionEvent_.signaledValue = 0ull;
		}
		nextTicket_ = 0ull;
		upliftRing_ = RingCursor{};
		relightRing_ = RingCursor{};
		opticsRing_ = RingCursor{};
		activeSeedLutSlot_ = 0u;
		nextSeedLutSlot_ = 0u;
		seedLutReadyTicket_.fill( 0ull );
		upliftInBufs_.fill( nil );
		upliftOutBufs_.fill( nil );
		relightQueryBufs_.fill( nil );
		relightOutBufs_.fill( nil );
		opticsQueryBufs_.fill( nil );
		opticsOutBufs_.fill( nil );

		const size_t lutBytes = cpuEngine.seedLut().size() * sizeof( SpectrumCoeffs );
		bool lutAllocOk = true;
		for ( uint32_t s = 0u; s < kMaxInFlightFrames; ++s ) {
			seedLutBufs_[s] = [device_ newBufferWithBytes:cpuEngine.seedLut().data()
												   length:lutBytes
												  options:shared];
			if ( seedLutBufs_[s] == nil ) {
				lutAllocOk = false;
			}
		}
		if ( !spdTableBuf_ || !completionEvent_ || !lutAllocOk || !ensureBatchCapacity( maxBatch_, errorOut ) ) {
			setError( errorOut, "Failed allocating SpectralEngineGpu buffers" );
			return false;
		}
		residentBytes_ = sizeof( IlluminantSpdTables ) + kMaxInFlightFrames * lutBytes;
		syncWeights( cpuEngine );
		return true;
	}

	bool ensureBatchCapacity( uint32_t needed, std::string* errorOut = nullptr ) {
		if ( needed <= maxBatch_ && upliftInBufs_[0] != nil && upliftOutBufs_[0] != nil &&
			 relightQueryBufs_[0] != nil && relightOutBufs_[0] != nil && opticsQueryBufs_[0] != nil &&
			 opticsOutBufs_[0] != nil ) {
			return true;
		}
		const uint32_t newCap = std::max( needed, maxBatch_ );
		const MTLResourceOptions shared = MTLResourceStorageModeShared;
		std::array<id<MTLBuffer>, kMaxInFlightFrames> newUpIn{};
		std::array<id<MTLBuffer>, kMaxInFlightFrames> newUpOut{};
		std::array<id<MTLBuffer>, kMaxInFlightFrames> newRelQ{};
		std::array<id<MTLBuffer>, kMaxInFlightFrames> newRelOut{};
		std::array<id<MTLBuffer>, kMaxInFlightFrames> newOptQ{};
		std::array<id<MTLBuffer>, kMaxInFlightFrames> newOptOut{};
		for ( uint32_t s = 0u; s < kMaxInFlightFrames; ++s ) {
			newUpIn[s] = [device_ newBufferWithLength:sizeof( ColorF4 ) * size_t( newCap ) options:shared];
			newUpOut[s] = [device_ newBufferWithLength:sizeof( ColorF4 ) * size_t( newCap ) options:shared];
			newRelQ[s] =
				[device_ newBufferWithLength:sizeof( SpectralRelightQuery ) * size_t( newCap ) options:shared];
			newRelOut[s] = [device_ newBufferWithLength:sizeof( ColorF4 ) * size_t( newCap ) options:shared];
			newOptQ[s] = [device_ newBufferWithLength:sizeof( SpectralOpticsBatchQuery ) * size_t( newCap )
											  options:shared];
			newOptOut[s] = [device_ newBufferWithLength:sizeof( SpectralOpticsBatchResult ) * size_t( newCap )
												options:shared];
			if ( !newUpIn[s] || !newUpOut[s] || !newRelQ[s] || !newRelOut[s] || !newOptQ[s] || !newOptOut[s] ) {
				setError( errorOut, "Failed growing SpectralEngineGpu batch buffers" );
				return false;
			}
		}
		upliftInBufs_ = newUpIn;
		upliftOutBufs_ = newUpOut;
		relightQueryBufs_ = newRelQ;
		relightOutBufs_ = newRelOut;
		opticsQueryBufs_ = newOptQ;
		opticsOutBufs_ = newOptOut;
		upliftRing_.slotReadyTicket.fill( 0ull );
		upliftRing_.slotCmdPtr.fill( nullptr );
		relightRing_.slotReadyTicket.fill( 0ull );
		relightRing_.slotCmdPtr.fill( nullptr );
		opticsRing_.slotReadyTicket.fill( 0ull );
		opticsRing_.slotCmdPtr.fill( nullptr );
		maxBatch_ = newCap;
		return true;
	}

	void syncWeights( const SpectralEngineCpu& cpuEngine ) noexcept {
		seedLutDim_ = cpuEngine.config().seedLutDim;
		gpuPolishIters_ = cpuEngine.config().gpuPolishIters;
		maxCoeffMag_ = cpuEngine.config().maxCoeffMagnitude;
		tol_ = cpuEngine.config().gaussNewtonTolerance;
		upliftSpace_ = cpuEngine.upliftSpace();
		d65Weights32_ = cpuEngine.d65Weights32();
		cmf32_ = cpuEngine.cmf32();
		const size_t lutBytes = cpuEngine.seedLut().size() * sizeof( SpectrumCoeffs );
		const uint32_t slot = nextSeedLutSlot_;
		const uint64_t needed = seedLutReadyTicket_[slot];
		bool slotSafe = true;
		if ( needed > 0ull && completionEvent_ != nil && completionEvent_.signaledValue < needed ) {
			slotSafe = waitForTicket( needed );
		}
		if ( !slotSafe || seedLutBufs_[slot] == nil || seedLutBufs_[slot].length < lutBytes ) {
			id<MTLBuffer> freshBuf = [device_ newBufferWithBytes:cpuEngine.seedLut().data()
														  length:lutBytes
														 options:MTLResourceStorageModeShared];
			if ( freshBuf != nil ) {
				seedLutBufs_[slot] = freshBuf;
				seedLutReadyTicket_[slot] = 0ull;
			}
		} else {
			std::memcpy( seedLutBufs_[slot].contents, cpuEngine.seedLut().data(), lutBytes );
		}
		activeSeedLutSlot_ = slot;
		nextSeedLutSlot_ = ( slot + 1u ) % kMaxInFlightFrames;
		residentBytes_ = sizeof( IlluminantSpdTables ) + kMaxInFlightFrames * lutBytes;
	}

	uint32_t encodeUpliftBatch( id<MTLCommandBuffer> cmd, std::span<const ColorF4> rgbIn ) {
		const uint32_t n = static_cast<uint32_t>( rgbIn.size() );
		const uint32_t lutSlot = activeSeedLutSlot_;
		uint32_t slot = 0u;
		if ( n == 0u || seedLutBufs_[lutSlot] == nil || !ensureBatchCapacity( n ) ||
			 !acquireRingSlot( cmd, upliftRing_, slot ) ) {
			return 0u;
		}
		std::memcpy( upliftInBufs_[slot].contents, rgbIn.data(), size_t( n ) * sizeof( ColorF4 ) );
		SpectralUpliftUniforms u{};
		u.meta = simd_make_uint4( n, seedLutDim_, gpuPolishIters_, static_cast<uint32_t>( upliftSpace_ ) );
		u.solverParams = makeColorF4( maxCoeffMag_, tol_, 1.0f, 6504.0f );
		std::memcpy( u.d65Weights32, d65Weights32_.data(), sizeof( u.d65Weights32 ) );
		std::memcpy( u.cmf32, cmf32_.data(), sizeof( u.cmf32 ) );

		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		enc.label = @"SpectralEngine.UpliftBatch";
		[enc setComputePipelineState:psoUplift_];
		[enc setBytes:&u length:sizeof( u ) atIndex:0];
		[enc setBuffer:seedLutBufs_[lutSlot] offset:0 atIndex:1];
		[enc setBuffer:upliftInBufs_[slot] offset:0 atIndex:2];
		[enc setBuffer:upliftOutBufs_[slot] offset:0 atIndex:3];
		[enc dispatchThreads:MTLSizeMake( n, 1u, 1u ) threadsPerThreadgroup:MTLSizeMake( 64u, 1u, 1u )];
		[enc endEncoding];
		const uint64_t ticket = retireRingSlot( cmd, upliftRing_, slot );
		if ( ticket > seedLutReadyTicket_[lutSlot] ) {
			seedLutReadyTicket_[lutSlot] = ticket;
		}
		return n;
	}

	uint32_t encodeRelightBatch( id<MTLCommandBuffer> cmd, std::span<const SpectralRelightQuery> queries ) {
		const uint32_t n = static_cast<uint32_t>( queries.size() );
		uint32_t slot = 0u;
		if ( n == 0u || !ensureBatchCapacity( n ) || !acquireRingSlot( cmd, relightRing_, slot ) ) {
			return 0u;
		}
		std::memcpy( relightQueryBufs_[slot].contents, queries.data(),
					 size_t( n ) * sizeof( SpectralRelightQuery ) );
		SpectralUpliftUniforms u{};
		u.meta = simd_make_uint4( n, seedLutDim_, gpuPolishIters_, static_cast<uint32_t>( upliftSpace_ ) );
		u.solverParams = makeColorF4( maxCoeffMag_, tol_, 1.0f, 6504.0f );
		std::memcpy( u.d65Weights32, d65Weights32_.data(), sizeof( u.d65Weights32 ) );
		std::memcpy( u.cmf32, cmf32_.data(), sizeof( u.cmf32 ) );

		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		enc.label = @"SpectralEngine.RelightBatch";
		[enc setComputePipelineState:psoRelight_];
		[enc setBytes:&u length:sizeof( u ) atIndex:0];
		[enc setBuffer:spdTableBuf_ offset:0 atIndex:1];
		[enc setBuffer:relightQueryBufs_[slot] offset:0 atIndex:2];
		[enc setBuffer:relightOutBufs_[slot] offset:0 atIndex:3];
		[enc dispatchThreads:MTLSizeMake( n, 1u, 1u ) threadsPerThreadgroup:MTLSizeMake( 64u, 1u, 1u )];
		[enc endEncoding];
		(void)retireRingSlot( cmd, relightRing_, slot );
		return n;
	}

	uint32_t encodeOpticsBatch( id<MTLCommandBuffer> cmd, std::span<const SpectralOpticsBatchQuery> queries ) {
		const uint32_t n = static_cast<uint32_t>( queries.size() );
		uint32_t slot = 0u;
		if ( n == 0u || psoOptics_ == nil || !ensureBatchCapacity( n ) ||
			 !acquireRingSlot( cmd, opticsRing_, slot ) ) {
			return 0u;
		}
		std::memcpy( opticsQueryBufs_[slot].contents, queries.data(),
					 size_t( n ) * sizeof( SpectralOpticsBatchQuery ) );

		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		enc.label = @"SpectralEngine.OpticsBatch";
		[enc setComputePipelineState:psoOptics_];
		[enc setBytes:&n length:sizeof( n ) atIndex:0];
		[enc setBuffer:opticsQueryBufs_[slot] offset:0 atIndex:1];
		[enc setBuffer:opticsOutBufs_[slot] offset:0 atIndex:2];
		[enc dispatchThreads:MTLSizeMake( n, 1u, 1u ) threadsPerThreadgroup:MTLSizeMake( 64u, 1u, 1u )];
		[enc endEncoding];
		(void)retireRingSlot( cmd, opticsRing_, slot );
		return n;
	}

	uint32_t batchCapacity() const noexcept { return maxBatch_; }

	std::span<const SpectralOpticsBatchResult> opticsResults( uint32_t count ) const noexcept {
		id<MTLBuffer> buf = opticsOutBufs_[opticsRing_.lastEncodedSlot];
		if ( buf == nil ) {
			return {};
		}
		return std::span<const SpectralOpticsBatchResult>(
			static_cast<const SpectralOpticsBatchResult*>( buf.contents ), std::min( count, maxBatch_ ) );
	}

	// Output float4 per entry: xyz = (c0, c1, c2), w = round-trip residual norm
	std::span<const ColorF4> upliftResults( uint32_t count ) const noexcept {
		id<MTLBuffer> buf = upliftOutBufs_[upliftRing_.lastEncodedSlot];
		if ( buf == nil ) {
			return {};
		}
		return std::span<const ColorF4>( static_cast<const ColorF4*>( buf.contents ),
										 std::min( count, maxBatch_ ) );
	}

	// Output float4 per entry: xyz = relit color in query dstSpace (or XYZ), w = luminance Y
	std::span<const ColorF4> relightResults( uint32_t count ) const noexcept {
		id<MTLBuffer> buf = relightOutBufs_[relightRing_.lastEncodedSlot];
		if ( buf == nil ) {
			return {};
		}
		return std::span<const ColorF4>( static_cast<const ColorF4*>( buf.contents ),
										 std::min( count, maxBatch_ ) );
	}

	size_t residentCoreBytes() const noexcept { return residentBytes_; }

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
			setError( errorOut, "Missing SpectralEngine Metal function" );
			return false;
		}
		outPso = [device_ newComputePipelineStateWithFunction:fn error:&err];
		if ( outPso == nil ) {
			setError( errorOut, "Failed compiling SpectralEngine pipeline", err );
			return false;
		}
		return true;
	}

	bool waitForTicket( uint64_t needed ) const noexcept {
		if ( completionEvent_ == nil || needed == 0ull || completionEvent_.signaledValue >= needed ) {
			return true;
		}
		if ( @available( macOS 12.0, * ) ) {
			const BOOL ok = [completionEvent_ waitUntilSignaledValue:needed timeoutMS:5000ull];
			return ok || completionEvent_.signaledValue >= needed;
		}
		const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds( 5000 );
		while ( completionEvent_.signaledValue < needed ) {
			if ( std::chrono::steady_clock::now() >= deadline ) {
				return false;
			}
			std::this_thread::yield();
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
			if ( !waitForTicket( needed ) ) {
				return false;
			}
		}
		outSlot = slot;
		return true;
	}

	uint64_t retireRingSlot( id<MTLCommandBuffer> cmd, RingCursor& lane, uint32_t slot ) noexcept {
		const uint64_t ticket = ++nextTicket_;
		[cmd encodeSignalEvent:completionEvent_ value:ticket];
		lane.slotReadyTicket[slot] = ticket;
		lane.slotCmdPtr[slot] = ( __bridge const void* )cmd;
		lane.lastEncodedSlot = slot;
		lane.nextSlot = ( slot + 1u ) % kMaxInFlightFrames;
		return ticket;
	}

	id<MTLDevice> device_ = nil;
	id<MTLLibrary> library_ = nil;
	id<MTLComputePipelineState> psoUplift_ = nil;
	id<MTLComputePipelineState> psoRelight_ = nil;
	id<MTLComputePipelineState> psoOptics_ = nil;
	id<MTLBuffer> spdTableBuf_ = nil;
	std::array<id<MTLBuffer>, kMaxInFlightFrames> seedLutBufs_{};
	std::array<id<MTLBuffer>, kMaxInFlightFrames> upliftInBufs_{};
	std::array<id<MTLBuffer>, kMaxInFlightFrames> upliftOutBufs_{};
	std::array<id<MTLBuffer>, kMaxInFlightFrames> relightQueryBufs_{};
	std::array<id<MTLBuffer>, kMaxInFlightFrames> relightOutBufs_{};
	std::array<id<MTLBuffer>, kMaxInFlightFrames> opticsQueryBufs_{};
	std::array<id<MTLBuffer>, kMaxInFlightFrames> opticsOutBufs_{};
	id<MTLSharedEvent> completionEvent_ = nil;
	uint64_t nextTicket_ = 0ull;
	RingCursor upliftRing_{};
	RingCursor relightRing_{};
	RingCursor opticsRing_{};
	uint32_t activeSeedLutSlot_ = 0u;
	uint32_t nextSeedLutSlot_ = 0u;
	std::array<uint64_t, kMaxInFlightFrames> seedLutReadyTicket_{};
	std::array<ColorF4, kSpectralBins32> d65Weights32_{};
	std::array<ColorF4, kSpectralBins32> cmf32_{};
	ColorSpaceId upliftSpace_ = kColorSpaceRec709_sRgb;
	uint32_t seedLutDim_ = 16u;
	uint32_t gpuPolishIters_ = 3u;
	float maxCoeffMag_ = 180.0f;
	float tol_ = 1e-5f;
	uint32_t maxBatch_ = 0u;
	size_t residentBytes_ = 0u;
};

#endif // __OBJC__

} // namespace engine::color
