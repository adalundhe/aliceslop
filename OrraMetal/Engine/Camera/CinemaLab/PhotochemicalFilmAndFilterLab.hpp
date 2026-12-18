#pragma once

#include "Engine/Camera/OpticalFiltersAndFilm.hpp"
#include "Engine/Camera/PhysicalLens.hpp"
#include "Engine/Color/SpectralEngine.h"
#include "Engine/Core/Config.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <simd/simd.h>
#include <string>
#include <string_view>
#include <vector>

namespace engine::camera::lab {

// ============================================================================
// Photochemical Film Emulsion Laboratory (3-Layer CMY Spectral Dye-Density) &
// Measured Physical Optical Filter Catalog (32-Band 380-780 nm Transmission)
//
// Zero-allocation compilation from physical matte-box trays and calibrated
// photochemical emulsions directly into OrraMetal's OpticalFilterStack and
// FilmStockState runtime structures.
// ============================================================================

inline constexpr uint32_t kLabSpectralBins = engine::color::kSpectralBins32;

[[nodiscard]] inline constexpr float labBinCenterNm( uint32_t binIdx ) noexcept {
	return engine::color::kSpectralMinNm +
		   ( static_cast<float>( binIdx ) + 0.5f ) *
			   ( engine::color::kSpectralSpanNm / static_cast<float>( kLabSpectralBins ) );
}

[[nodiscard]] inline float sampleSpectrum32( const std::array<float, kLabSpectralBins>& spec,
											 float wavelengthNm ) noexcept {
	const float step = engine::color::kSpectralSpanNm / static_cast<float>( kLabSpectralBins );
	const float f = ( wavelengthNm - ( engine::color::kSpectralMinNm + 0.5f * step ) ) / step;
	const float clamped = std::clamp( f, 0.0f, static_cast<float>( kLabSpectralBins - 1u ) );
	const uint32_t i0 = static_cast<uint32_t>( clamped );
	const uint32_t i1 = std::min( i0 + 1u, kLabSpectralBins - 1u );
	const float t = clamped - static_cast<float>( i0 );
	return spec[i0] + ( spec[i1] - spec[i0] ) * t;
}

// ============================================================================
// 1. Photochemical Film Emulsion Laboratory (3-Layer CMY Spectral Dye Model)
// ============================================================================
enum class ProcessChemistry : uint8_t {
	ECN2_CinemaNeg = 0,
	C41_ColorNeg = 1,
	E6_SlideReversal = 2,
	SilverGelatin_BW = 3,
	Technicolor_3Strip_DyeTransfer = 4,
};

enum class EmulsionStockId : uint32_t {
	KodakVision3_500T_5219 = 0u,
	KodakVision3_250D_5207 = 1u,
	KodakPortra_400_C41 = 2u,
	FujiVelvia_50_E6 = 3u,
	KodakEktachrome_100D_E6 = 4u,
	Technicolor_3Strip_IV = 5u,
	KodakDoubleX_5222_BW = 6u,
	IlfordHP5_Plus_400_BW = 7u,
	BuiltinCount = 8u,
};

struct SilverGrainSpec {
	float fineOctaveAmp = 0.016f;
	float midOctaveAmp = 0.012f;
	float coarseOctaveAmp = 0.006f;
	float clumpSizeUm = 12.0f;
	float referenceGateWidthMm = 24.89f; // Super35 3-perf reference gate

	[[nodiscard]] float formatScaledAmplitude( const SensorGate& gate, float activeIso, float nativeIso,
											   float pushPullStops ) const noexcept {
		// Larger film gates (Full Frame, 65mm, IMAX 70mm) shrink relative grain size & amplitude!
		const float gateScale =
			std::sqrt( std::max( referenceGateWidthMm, 8.0f ) / std::max( gate.widthMm, 4.0f ) );
		const float isoScale = std::sqrt( std::max( activeIso, 25.0f ) / std::max( nativeIso, 25.0f ) );
		const float pushScale = std::exp2( 0.22f * std::clamp( pushPullStops, -2.0f, 2.0f ) );
		const float base = fineOctaveAmp + 0.75f * midOctaveAmp + 0.50f * coarseOctaveAmp;
		return base * std::clamp( gateScale * isoScale * pushScale, 0.25f, 4.0f );
	}
};

struct PhotochemicalEmulsion {
	std::string name{};
	ProcessChemistry chemistry = ProcessChemistry::ECN2_CinemaNeg;
	FilmStockId gpuFallbackStock = FilmStockId::KodakVision3_500T;
	float nativeIso = 500.0f;
	float colorBalanceKelvin = 3200.0f;

	// 3-layer silver-halide spectral sensitivity curves (Blue/Green/Red layers over 380-780 nm)
	std::array<float, kLabSpectralBins> sensitivityBlue32{};
	std::array<float, kLabSpectralBins> sensitivityGreen32{};
	std::array<float, kLabSpectralBins> sensitivityRed32{};

	// Per-layer Hurter-Driffield characteristic curve parameters (R, G, B layers)
	simd_float3 dMinRgb{ 0.04f, 0.04f, 0.05f };
	simd_float3 dMaxRgb{ 2.35f, 2.30f, 2.25f };
	simd_float3 gammaRgb{ 0.68f, 0.70f, 0.72f };
	simd_float3 midLogERgb{ -0.40f, -0.40f, -0.40f };
	simd_float3 toeStrengthRgb{ 0.70f, 0.70f, 0.72f };
	simd_float3 shoulderStrengthRgb{ 0.92f, 0.90f, 0.88f };

	// 3x3 DIR (Development Inhibitor Releasing) dye-coupler inter-image matrix (rows: Cyan, Magenta, Yellow)
	simd_float3 dirRow0{ 1.12f, -0.08f, -0.04f };
	simd_float3 dirRow1{ -0.06f, 1.10f, -0.04f };
	simd_float3 dirRow2{ -0.03f, -0.07f, 1.10f };

	// Subtractive CMY spectral dye absorption cross-sections across 380-780 nm
	std::array<float, kLabSpectralBins> dyeAbsorptionCyan32{};
	std::array<float, kLabSpectralBins> dyeAbsorptionMagenta32{};
	std::array<float, kLabSpectralBins> dyeAbsorptionYellow32{};

	// Lab processing parameters
	float pushPullStops = 0.0f;			// -2.0 .. +2.0 stops
	float bleachBypassMix = 0.0f;		// 0.0 .. 1.0 metallic silver retention
	float wetGateScratchHealing = 0.0f; // 0.0 .. 1.0 perchloroethylene optical scratch immersion
	float baseScratchScatter = 0.06f;	// Inherent dry-gate base scatter attenuated by wet-gate
	float halationStrength = 0.24f;
	float halationThreshold = 1.15f;
	simd_float3 halationRgb{ 1.0f, 0.10f, 0.01f };
	SilverGrainSpec grain{};
};

struct LabProcessOverrides {
	float pushPullStops = 0.0f;
	float bleachBypassMix = 0.0f;
	float wetGateScratchHealing = 0.0f;
	float contrastScale = 1.0f;
	float saturationScale = 1.0f;
	bool useOverrides = false;
};

struct EmulsionEvaluationResult {
	simd_float3 linearRgb{ 0.0f, 0.0f, 0.0f };
	simd_float3 cmyDyeDensities{ 0.0f, 0.0f, 0.0f };
	float silverRetentionDensity = 0.0f;
	float residualScratchScatter = 0.0f;
};

class FilmEmulsionLab {
public:
	FilmEmulsionLab() { initBuiltins(); }

	[[nodiscard]] static const FilmEmulsionLab& defaultLab() {
		static const FilmEmulsionLab kInstance{};
		return kInstance;
	}

	[[nodiscard]] uint32_t stockCount() const noexcept { return static_cast<uint32_t>( stocks_.size() ); }

	// Registers a user-authored photochemical emulsion with zero hard cap.
	[[nodiscard]] uint32_t createCustomEmulsion( PhotochemicalEmulsion emulsion ) {
		const uint32_t handle = static_cast<uint32_t>( stocks_.size() );
		stocks_.push_back( std::move( emulsion ) );
		return handle;
	}

	[[nodiscard]] const PhotochemicalEmulsion& get( uint32_t handle ) const noexcept {
		if ( handle < stocks_.size() ) {
			return stocks_[handle];
		}
		return stocks_[0];
	}

	[[nodiscard]] const PhotochemicalEmulsion& get( EmulsionStockId id ) const noexcept {
		return get( static_cast<uint32_t>( id ) );
	}

	// Evaluates full 3-layer spectral sensitivity -> H&D curve -> 3x3 DIR inter-image coupling ->
	// Beer-Lambert 32-band CMY dye absorption -> bleach-bypass metallic silver retention -> wet-gate healing!
	[[nodiscard]] static EmulsionEvaluationResult
	evaluateSpectralFilmRgb( simd_float3 linearRgb, const PhotochemicalEmulsion& em,
							 const LabProcessOverrides& overrides = {} ) noexcept {
		EmulsionEvaluationResult res{};
		const float pushPull =
			std::clamp( overrides.useOverrides ? overrides.pushPullStops : em.pushPullStops, -2.0f, 2.0f );
		const float bleachMix =
			std::clamp( overrides.useOverrides ? overrides.bleachBypassMix : em.bleachBypassMix, 0.0f, 1.0f );
		const float wetGate = std::clamp(
			overrides.useOverrides ? overrides.wetGateScratchHealing : em.wetGateScratchHealing, 0.0f, 1.0f );
		const float contrastMult =
			overrides.useOverrides ? std::clamp( overrides.contrastScale, 0.25f, 3.0f ) : 1.0f;
		const float satMult =
			overrides.useOverrides ? std::clamp( overrides.saturationScale, 0.0f, 2.5f ) : 1.0f;

		const simd_float3 inRgb = simd_max( linearRgb, simd_float3{ 0.0f, 0.0f, 0.0f } );

		// 1. Reconstruct physically smooth 32-band scene SPD from linear Rec.709 RGB
		std::array<float, kLabSpectralBins> sceneSpd{};
		for ( uint32_t i = 0u; i < kLabSpectralBins; ++i ) {
			const float lam = labBinCenterNm( i );
			const float bBasis = gaussian( lam, 452.0f, 32.0f );
			const float gBasis = gaussian( lam, 542.0f, 38.0f );
			const float rBasis = gaussian( lam, 632.0f, 42.0f );
			sceneSpd[i] = inRgb.x * rBasis + inRgb.y * gBasis + inRgb.z * bBasis;
		}

		// 2. Integrate spectral exposure onto B/G/R silver-halide emulsion layers
		float expR = 0.0f, expG = 0.0f, expB = 0.0f;
		float normR = 0.0f, normG = 0.0f, normB = 0.0f;
		for ( uint32_t i = 0u; i < kLabSpectralBins; ++i ) {
			const float lam = labBinCenterNm( i );
			const float whiteSpd = gaussian( lam, 452.0f, 32.0f ) + gaussian( lam, 542.0f, 38.0f ) +
								   gaussian( lam, 632.0f, 42.0f );
			expR += sceneSpd[i] * em.sensitivityRed32[i];
			expG += sceneSpd[i] * em.sensitivityGreen32[i];
			expB += sceneSpd[i] * em.sensitivityBlue32[i];
			normR += whiteSpd * em.sensitivityRed32[i];
			normG += whiteSpd * em.sensitivityGreen32[i];
			normB += whiteSpd * em.sensitivityBlue32[i];
		}
		const float pushGain = std::exp2( pushPull );
		expR = ( expR / std::max( normR, 1e-6f ) ) * pushGain;
		expG = ( expG / std::max( normG, 1e-6f ) ) * pushGain;
		expB = ( expB / std::max( normB, 1e-6f ) ) * pushGain;

		// 3. Per-layer Hurter-Driffield characteristic density curve (pushing increases gamma & base fog!)
		const float gammaPush = ( 1.0f + 0.14f * pushPull ) * contrastMult;
		const float fogPush = std::max( pushPull, 0.0f ) * 0.015f;

		auto evalHdPositiveDensity = [&]( float exposure, float dMin, float dMax, float gamma, float midLogE,
										  float toe, float shoulder ) noexcept -> float {
			const float logE = std::log2( std::max( exposure, 1e-6f ) ) * kOpticsLog10Of2;
			const float rel = logE - midLogE;
			const float slopeMod = ( rel >= 0.0f ) ? ( 1.0f / ( 1.0f + shoulder * rel * 0.30f ) )
												   : ( 1.0f / ( 1.0f + toe * ( -rel ) * 0.30f ) );
			const float x = std::clamp( rel * gamma * gammaPush * slopeMod * 2.3025851f, -20.0f, 20.0f );
			const float sig = 1.0f / ( 1.0f + std::exp( -x ) );
			// Positive/print optical dye density: high scene exposure -> low dye density (bright)
			const float minD = std::max( dMin + fogPush, 0.0f );
			return minD + ( std::max( dMax, minD + 0.2f ) - minD ) * ( 1.0f - sig );
		};

		float rawDc = evalHdPositiveDensity( expR, em.dMinRgb.x, em.dMaxRgb.x, em.gammaRgb.x, em.midLogERgb.x,
											 em.toeStrengthRgb.x, em.shoulderStrengthRgb.x );
		float rawDm = evalHdPositiveDensity( expG, em.dMinRgb.y, em.dMaxRgb.y, em.gammaRgb.y, em.midLogERgb.y,
											 em.toeStrengthRgb.y, em.shoulderStrengthRgb.y );
		float rawDy = evalHdPositiveDensity( expB, em.dMinRgb.z, em.dMaxRgb.z, em.gammaRgb.z, em.midLogERgb.z,
											 em.toeStrengthRgb.z, em.shoulderStrengthRgb.z );

		if ( em.chemistry == ProcessChemistry::SilverGelatin_BW ) {
			const float monoExp = 0.26f * expR + 0.56f * expG + 0.18f * expB;
			const float dAg =
				evalHdPositiveDensity( monoExp, em.dMinRgb.y, em.dMaxRgb.y, em.gammaRgb.y, em.midLogERgb.y,
									   em.toeStrengthRgb.y, em.shoulderStrengthRgb.y );
			const float tAg = std::pow( 10.0f, -dAg );
			const float veil = em.baseScratchScatter * ( 1.0f - wetGate ) * 0.02f;
			const float outVal = std::clamp( tAg + veil * ( 1.0f - tAg ), 0.0f, 1.5f );
			res.linearRgb = simd_float3{ outVal, outVal, outVal };
			res.cmyDyeDensities = simd_float3{ dAg, dAg, dAg };
			res.silverRetentionDensity = dAg;
			res.residualScratchScatter = em.baseScratchScatter * ( 1.0f - wetGate );
			return res;
		}

		// 4. 3x3 DIR (Development Inhibitor Releasing) Dye-Coupler Inter-Image Matrix
		const simd_float3 rawD{ rawDc, rawDm, rawDy };
		simd_float3 dyeD{
			std::max( simd_dot( em.dirRow0, rawD ), 0.0f ),
			std::max( simd_dot( em.dirRow1, rawD ), 0.0f ),
			std::max( simd_dot( em.dirRow2, rawD ), 0.0f ),
		};

		// Bleach-bypass (ENR / CCE silver retention) keeps neutral metallic silver in developed
		// shadows/midtones alongside attenuated chromatic dye clouds: deepens blacks & boosts
		// physical Beer-Lambert contrast while muting chroma saturation!
		const float meanD = ( dyeD.x + dyeD.y + dyeD.z ) * ( 1.0f / 3.0f );
		const float dMinMean = ( em.dMinRgb.x + em.dMinRgb.y + em.dMinRgb.z ) * ( 1.0f / 3.0f );
		const float silverD = bleachMix * std::max( meanD - ( dMinMean + 0.22f ), 0.0f ) * 1.05f;
		const float dyeScale = 1.0f - 0.45f * bleachMix;
		dyeD *= dyeScale;
		res.cmyDyeDensities = dyeD;
		res.silverRetentionDensity = silverD;

		// 5. Beer-Lambert 32-band spectral dye transmittance integrated with CIE 1931 CMFs under D65!
		double sumX = 0.0, sumY = 0.0, sumZ = 0.0;
		double whiteX = 0.0, whiteY = 0.0, whiteZ = 0.0;
		for ( uint32_t i = 0u; i < kLabSpectralBins; ++i ) {
			const float lam = labBinCenterNm( i );
			const auto cmf = engine::color::spectralCie1931Cmf( lam );
			const float proj = engine::color::spectralPlanckBlackbodyRelative( lam, 6504.0f );
			const float totalD = dyeD.x * em.dyeAbsorptionCyan32[i] + dyeD.y * em.dyeAbsorptionMagenta32[i] +
								 dyeD.z * em.dyeAbsorptionYellow32[i] + silverD;
			const float trans = std::pow( 10.0f, -std::clamp( totalD, 0.0f, 6.0f ) );
			sumX += double( trans * proj * cmf.x );
			sumY += double( trans * proj * cmf.y );
			sumZ += double( trans * proj * cmf.z );
			whiteX += double( proj * cmf.x );
			whiteY += double( proj * cmf.y );
			whiteZ += double( proj * cmf.z );
		}
		// Normalize white projector to D65 Y = 1.0
		const double invY = ( whiteY > 1e-12 ) ? ( 1.0 / whiteY ) : 1.0;
		const double X = sumX * invY;
		const double Y = sumY * invY;
		const double Z = sumZ * invY;

		// CIE XYZ -> Linear Rec.709 (balanced against D65 whitepoint of projector)
		const double wR = 3.2404542 * ( whiteX * invY ) - 1.5371385 * 1.0 - 0.4985314 * ( whiteZ * invY );
		const double wG = -0.9692660 * ( whiteX * invY ) + 1.8760108 * 1.0 + 0.0415560 * ( whiteZ * invY );
		const double wB = 0.0556434 * ( whiteX * invY ) - 0.2040259 * 1.0 + 1.0572252 * ( whiteZ * invY );

		float r = static_cast<float>(
			std::max( ( 3.2404542 * X - 1.5371385 * Y - 0.4985314 * Z ) / std::max( wR, 0.1 ), 0.0 ) );
		float g = static_cast<float>(
			std::max( ( -0.9692660 * X + 1.8760108 * Y + 0.0415560 * Z ) / std::max( wG, 0.1 ), 0.0 ) );
		float b = static_cast<float>(
			std::max( ( 0.0556434 * X - 0.2040259 * Y + 1.0572252 * Z ) / std::max( wB, 0.1 ), 0.0 ) );

		simd_float3 out{ r, g, b };
		// Neutral silver scattering further mutes residual dye chroma in bleach-bypass prints
		if ( bleachMix > 1e-4f ) {
			const float luma = simd_dot( out, simd_float3{ 0.2126f, 0.7152f, 0.0722f } );
			const float desat = 1.0f - 0.45f * bleachMix;
			out = simd_float3{ luma, luma, luma } * ( 1.0f - desat ) + out * desat;
		}

		// Optional user saturation scale
		if ( std::abs( satMult - 1.0f ) > 1e-4f ) {
			const float luma = simd_dot( out, simd_float3{ 0.2126f, 0.7152f, 0.0722f } );
			out = simd_max( simd_float3{ luma, luma, luma } * ( 1.0f - satMult ) + out * satMult,
							simd_float3{ 0.0f, 0.0f, 0.0f } );
		}

		// Wet-gate immersion heals mechanical base scratches & lowers subtle dry-gate veiling scatter!
		res.residualScratchScatter = em.baseScratchScatter * ( 1.0f - wetGate );
		const float veil = res.residualScratchScatter * 0.02f;
		out = out * ( 1.0f - veil ) + simd_float3{ veil, veil, veil };

		res.linearRgb = simd_max( out, simd_float3{ 0.0f, 0.0f, 0.0f } );
		return res;
	}

	// Compiles a calibrated PhotochemicalEmulsion into OrraMetal's zero-alloc FilmStockState!
	[[nodiscard]] static FilmStockState compileToFilmStockState( const PhotochemicalEmulsion& em,
																 const SensorGate& sensor,
																 float activeIso = 800.0f,
																 float blendWeight = 1.0f ) noexcept {
		FilmStockState s = FilmStockState::preset( em.gpuFallbackStock, blendWeight );
		const float push = std::clamp( em.pushPullStops, -2.0f, 2.0f );
		const float bleach = std::clamp( em.bleachBypassMix, 0.0f, 1.0f );
		const float wet = std::clamp( em.wetGateScratchHealing, 0.0f, 1.0f );

		s.midExposureShiftEv = push;
		s.printContrastScale = std::clamp( ( 1.0f + 0.14f * push ) * ( 1.0f + 0.45f * bleach ), 0.35f, 2.8f );
		s.saturationScale = ( em.chemistry == ProcessChemistry::SilverGelatin_BW )
								? 0.0f
								: std::clamp( 1.0f - 0.55f * bleach, 0.1f, 2.2f );
		s.dMinOffset = std::max( push, 0.0f ) * 0.004f + em.baseScratchScatter * ( 1.0f - wet ) * 0.015f;
		s.halationStrength = std::clamp( em.halationStrength * 4.0f, 0.0f, 4.0f );
		s.halationThreshold = std::max( em.halationThreshold, 0.1f );
		s.enableHalation = ( em.halationStrength > 1e-4f ) ? 1u : 0u;

		const float scaledGrain = em.grain.formatScaledAmplitude( sensor, activeIso, em.nativeIso, push );
		s.grainStrength = std::clamp( scaledGrain / 0.030f, 0.0f, 4.0f );
		s.grainScale = std::clamp( ( em.grain.clumpSizeUm / 12.0f ) *
									   ( em.grain.referenceGateWidthMm / std::max( sensor.widthMm, 8.0f ) ),
								   0.5f, 3.5f );
		s.enableGrain = ( s.grainStrength > 1e-4f ) ? 1u : 0u;
		return s;
	}

private:
	[[nodiscard]] static float gaussian( float x, float mu, float sigma ) noexcept {
		const float d = ( x - mu ) / std::max( sigma, 1.0f );
		return std::exp( -0.5f * d * d );
	}

	static void fillStandardAgHalideSensitivities( PhotochemicalEmulsion& em, float bPeak = 445.0f,
												   float gPeak = 545.0f, float rPeak = 640.0f,
												   float bSig = 28.0f, float gSig = 32.0f,
												   float rSig = 30.0f ) noexcept {
		for ( uint32_t i = 0u; i < kLabSpectralBins; ++i ) {
			const float lam = labBinCenterNm( i );
			em.sensitivityBlue32[i] = gaussian( lam, bPeak, bSig );
			em.sensitivityGreen32[i] = gaussian( lam, gPeak, gSig ) + 0.08f * gaussian( lam, 430.0f, 22.0f );
			em.sensitivityRed32[i] = gaussian( lam, rPeak, rSig ) + 0.04f * gaussian( lam, 430.0f, 20.0f );
		}
	}

	static void fillStandardCmyDyes( PhotochemicalEmulsion& em, float sideAbsorptionScale = 1.0f ) noexcept {
		for ( uint32_t i = 0u; i < kLabSpectralBins; ++i ) {
			const float lam = labBinCenterNm( i );
			// Cyan dye absorbs red (~650 nm) with minor blue/green secondary absorption
			em.dyeAbsorptionCyan32[i] = 1.00f * gaussian( lam, 650.0f, 48.0f ) +
										0.10f * sideAbsorptionScale * gaussian( lam, 420.0f, 35.0f );
			// Magenta dye absorbs green (~545 nm) with minor blue secondary absorption
			em.dyeAbsorptionMagenta32[i] = 1.00f * gaussian( lam, 545.0f, 38.0f ) +
										   0.14f * sideAbsorptionScale * gaussian( lam, 430.0f, 28.0f );
			// Yellow dye absorbs blue (~442 nm) very cleanly
			em.dyeAbsorptionYellow32[i] = 1.00f * gaussian( lam, 442.0f, 38.0f ) +
										  0.04f * sideAbsorptionScale * gaussian( lam, 520.0f, 22.0f );
		}
	}

	void initBuiltins() {
		stocks_.clear();
		stocks_.reserve( static_cast<size_t>( EmulsionStockId::BuiltinCount ) );

		// 0: Kodak Vision3 500T 5219 (ECN-2 tungsten cinema negative)
		{
			PhotochemicalEmulsion e{};
			e.name = "KodakVision3_500T_5219";
			e.chemistry = ProcessChemistry::ECN2_CinemaNeg;
			e.gpuFallbackStock = FilmStockId::KodakVision3_500T;
			e.nativeIso = 500.0f;
			e.colorBalanceKelvin = 3200.0f;
			fillStandardAgHalideSensitivities( e, 445.0f, 546.0f, 642.0f );
			fillStandardCmyDyes( e, 0.85f );
			e.dMinRgb = simd_float3{ 0.03f, 0.035f, 0.04f };
			e.dMaxRgb = simd_float3{ 2.30f, 2.26f, 2.22f };
			e.gammaRgb = simd_float3{ 0.68f, 0.70f, 0.72f };
			e.midLogERgb = simd_float3{ -0.42f, -0.42f, -0.42f };
			e.dirRow0 = simd_float3{ 1.12f, -0.08f, -0.04f };
			e.dirRow1 = simd_float3{ -0.05f, 1.10f, -0.05f };
			e.dirRow2 = simd_float3{ -0.03f, -0.06f, 1.09f };
			e.halationStrength = 0.28f;
			e.halationThreshold = 1.10f;
			e.grain = SilverGrainSpec{ 0.018f, 0.014f, 0.008f, 13.5f, 24.89f };
			stocks_.push_back( std::move( e ) );
		}

		// 1: Kodak Vision3 250D 5207 (ECN-2 daylight cinema negative)
		{
			PhotochemicalEmulsion e{};
			e.name = "KodakVision3_250D_5207";
			e.chemistry = ProcessChemistry::ECN2_CinemaNeg;
			e.gpuFallbackStock = FilmStockId::KodakVision3_250D;
			e.nativeIso = 250.0f;
			e.colorBalanceKelvin = 5500.0f;
			fillStandardAgHalideSensitivities( e, 446.0f, 545.0f, 638.0f );
			fillStandardCmyDyes( e, 0.80f );
			e.dMinRgb = simd_float3{ 0.025f, 0.025f, 0.03f };
			e.dMaxRgb = simd_float3{ 2.38f, 2.36f, 2.34f };
			e.gammaRgb = simd_float3{ 0.72f, 0.73f, 0.74f };
			e.midLogERgb = simd_float3{ -0.36f, -0.36f, -0.36f };
			e.dirRow0 = simd_float3{ 1.10f, -0.06f, -0.04f };
			e.dirRow1 = simd_float3{ -0.04f, 1.09f, -0.05f };
			e.dirRow2 = simd_float3{ -0.03f, -0.05f, 1.08f };
			e.halationStrength = 0.16f;
			e.halationThreshold = 1.30f;
			e.grain = SilverGrainSpec{ 0.012f, 0.009f, 0.005f, 10.0f, 24.89f };
			stocks_.push_back( std::move( e ) );
		}

		// 2: Kodak Portra 400 (C-41 fine-grain daylight negative — creamy skin & soft highlights)
		{
			PhotochemicalEmulsion e{};
			e.name = "KodakPortra_400_C41";
			e.chemistry = ProcessChemistry::C41_ColorNeg;
			e.gpuFallbackStock = FilmStockId::FujiEterna_500T;
			e.nativeIso = 400.0f;
			e.colorBalanceKelvin = 5500.0f;
			fillStandardAgHalideSensitivities( e, 444.0f, 542.0f, 634.0f );
			fillStandardCmyDyes( e, 0.90f );
			e.dMinRgb = simd_float3{ 0.04f, 0.045f, 0.045f };
			e.dMaxRgb = simd_float3{ 2.15f, 2.12f, 2.10f };
			e.gammaRgb = simd_float3{ 0.62f, 0.64f, 0.65f };
			e.midLogERgb = simd_float3{ -0.45f, -0.45f, -0.45f };
			e.shoulderStrengthRgb = simd_float3{ 1.15f, 1.12f, 1.10f };
			e.dirRow0 = simd_float3{ 1.06f, -0.04f, -0.02f };
			e.dirRow1 = simd_float3{ -0.03f, 1.07f, -0.04f };
			e.dirRow2 = simd_float3{ -0.02f, -0.04f, 1.06f };
			e.halationStrength = 0.14f;
			e.grain = SilverGrainSpec{ 0.014f, 0.010f, 0.005f, 10.5f, 36.0f };
			stocks_.push_back( std::move( e ) );
		}

		// 3: Fuji Velvia 50 (E-6 reversal slide — steep gamma, deep blacks, hyper-vivid chroma)
		{
			PhotochemicalEmulsion e{};
			e.name = "FujiVelvia_50_E6";
			e.chemistry = ProcessChemistry::E6_SlideReversal;
			e.gpuFallbackStock = FilmStockId::Kodachrome_64;
			e.nativeIso = 50.0f;
			e.colorBalanceKelvin = 5500.0f;
			fillStandardAgHalideSensitivities( e, 442.0f, 544.0f, 644.0f, 24.0f, 26.0f, 24.0f );
			fillStandardCmyDyes( e, 0.45f );
			e.dMinRgb = simd_float3{ 0.015f, 0.015f, 0.015f };
			e.dMaxRgb = simd_float3{ 3.10f, 3.05f, 3.00f };
			e.gammaRgb = simd_float3{ 1.12f, 1.10f, 1.08f };
			e.midLogERgb = simd_float3{ -0.26f, -0.26f, -0.26f };
			e.toeStrengthRgb = simd_float3{ 0.40f, 0.40f, 0.42f };
			e.shoulderStrengthRgb = simd_float3{ 0.55f, 0.55f, 0.55f };
			e.dirRow0 = simd_float3{ 1.28f, -0.16f, -0.12f };
			e.dirRow1 = simd_float3{ -0.10f, 1.24f, -0.14f };
			e.dirRow2 = simd_float3{ -0.08f, -0.12f, 1.22f };
			e.halationStrength = 0.05f;
			e.grain = SilverGrainSpec{ 0.007f, 0.005f, 0.002f, 7.5f, 36.0f };
			stocks_.push_back( std::move( e ) );
		}

		// 4: Kodak Ektachrome 100D (E-6 cinema reversal — crisp, cool neutral highlights)
		{
			PhotochemicalEmulsion e{};
			e.name = "KodakEktachrome_100D_E6";
			e.chemistry = ProcessChemistry::E6_SlideReversal;
			e.gpuFallbackStock = FilmStockId::Kodachrome_64;
			e.nativeIso = 100.0f;
			e.colorBalanceKelvin = 5500.0f;
			fillStandardAgHalideSensitivities( e, 445.0f, 545.0f, 640.0f, 26.0f, 28.0f, 26.0f );
			fillStandardCmyDyes( e, 0.60f );
			e.dMinRgb = simd_float3{ 0.018f, 0.018f, 0.016f };
			e.dMaxRgb = simd_float3{ 2.95f, 2.95f, 2.90f };
			e.gammaRgb = simd_float3{ 1.02f, 1.02f, 1.04f };
			e.midLogERgb = simd_float3{ -0.28f, -0.28f, -0.28f };
			e.dirRow0 = simd_float3{ 1.18f, -0.10f, -0.08f };
			e.dirRow1 = simd_float3{ -0.07f, 1.16f, -0.09f };
			e.dirRow2 = simd_float3{ -0.05f, -0.08f, 1.15f };
			e.halationStrength = 0.06f;
			e.grain = SilverGrainSpec{ 0.009f, 0.006f, 0.003f, 8.5f, 24.89f };
			stocks_.push_back( std::move( e ) );
		}

		// 5: Technicolor 3-Strip Process IV (Imbibition Dye-Transfer — ultra-pure crimson/cyan separation!)
		{
			PhotochemicalEmulsion e{};
			e.name = "Technicolor_3Strip_IV";
			e.chemistry = ProcessChemistry::Technicolor_3Strip_DyeTransfer;
			e.gpuFallbackStock = FilmStockId::Technicolor_3Strip;
			e.nativeIso = 100.0f;
			e.colorBalanceKelvin = 5500.0f;
			// Narrow beam-splitter prism filters isolate red/green/blue matrices cleanly
			fillStandardAgHalideSensitivities( e, 448.0f, 540.0f, 642.0f, 22.0f, 24.0f, 22.0f );
			// Acid imbibition transfer dyes have exceptionally low unwanted side-absorptions!
			fillStandardCmyDyes( e, 0.22f );
			e.dMinRgb = simd_float3{ 0.02f, 0.025f, 0.025f };
			e.dMaxRgb = simd_float3{ 2.85f, 2.75f, 2.80f };
			e.gammaRgb = simd_float3{ 0.96f, 0.92f, 0.94f };
			e.midLogERgb = simd_float3{ -0.32f, -0.32f, -0.32f };
			// Iconic crimson/cyan/gold matrix crosstalk
			e.dirRow0 = simd_float3{ 1.32f, -0.18f, -0.14f };
			e.dirRow1 = simd_float3{ -0.12f, 1.24f, -0.12f };
			e.dirRow2 = simd_float3{ -0.10f, -0.14f, 1.26f };
			e.halationStrength = 0.12f;
			e.halationRgb = simd_float3{ 1.0f, 0.35f, 0.08f };
			e.grain = SilverGrainSpec{ 0.012f, 0.009f, 0.004f, 10.5f, 24.89f };
			stocks_.push_back( std::move( e ) );
		}

		// 6: Kodak Double-X 5222 (Panchromatic Cinema Silver-Gelatin B&W)
		{
			PhotochemicalEmulsion e{};
			e.name = "KodakDoubleX_5222_BW";
			e.chemistry = ProcessChemistry::SilverGelatin_BW;
			e.gpuFallbackStock = FilmStockId::KodakDoubleX_5222;
			e.nativeIso = 250.0f;
			e.colorBalanceKelvin = 5500.0f;
			fillStandardAgHalideSensitivities( e, 440.0f, 545.0f, 628.0f );
			fillStandardCmyDyes( e, 1.0f );
			e.dMinRgb = simd_float3{ 0.02f, 0.02f, 0.02f };
			e.dMaxRgb = simd_float3{ 2.55f, 2.55f, 2.55f };
			e.gammaRgb = simd_float3{ 0.86f, 0.86f, 0.86f };
			e.midLogERgb = simd_float3{ -0.38f, -0.38f, -0.38f };
			e.halationStrength = 0.10f;
			e.halationRgb = simd_float3{ 0.85f, 0.85f, 0.85f };
			e.grain = SilverGrainSpec{ 0.022f, 0.016f, 0.010f, 14.5f, 24.89f };
			stocks_.push_back( std::move( e ) );
		}

		// 7: Ilford HP5 Plus 400 (Wide-latitude classic Silver-Gelatin B&W)
		{
			PhotochemicalEmulsion e{};
			e.name = "IlfordHP5_Plus_400_BW";
			e.chemistry = ProcessChemistry::SilverGelatin_BW;
			e.gpuFallbackStock = FilmStockId::KodakDoubleX_5222;
			e.nativeIso = 400.0f;
			e.colorBalanceKelvin = 5500.0f;
			fillStandardAgHalideSensitivities( e, 442.0f, 545.0f, 635.0f );
			fillStandardCmyDyes( e, 1.0f );
			e.dMinRgb = simd_float3{ 0.035f, 0.035f, 0.035f };
			e.dMaxRgb = simd_float3{ 2.25f, 2.25f, 2.25f };
			e.gammaRgb = simd_float3{ 0.72f, 0.72f, 0.72f };
			e.midLogERgb = simd_float3{ -0.44f, -0.44f, -0.44f };
			e.toeStrengthRgb = simd_float3{ 0.85f, 0.85f, 0.85f };
			e.shoulderStrengthRgb = simd_float3{ 1.05f, 1.05f, 1.05f };
			e.halationStrength = 0.08f;
			e.halationRgb = simd_float3{ 0.85f, 0.85f, 0.85f };
			e.grain = SilverGrainSpec{ 0.024f, 0.018f, 0.011f, 15.5f, 36.0f };
			stocks_.push_back( std::move( e ) );
		}
	}

	std::vector<PhotochemicalEmulsion> stocks_{};
};

// ============================================================================
// 2. Measured Physical Optical Filter Catalog (32-Band Spectral & PSF Models)
// ============================================================================
enum class PhysicalFilterId : uint8_t {
	// Diffusion Glass (Tiffen / Schneider / Lee class)
	BlackProMist_1_8 = 0,
	BlackProMist_1_4 = 1,
	BlackProMist_1_2 = 2,
	BlackProMist_1 = 3,
	WhiteProMist_1_4 = 4,
	WhiteProMist_1_2 = 5,
	Satin_1_2 = 6,
	Glimmerglass_1_2 = 7,
	Pearlescent_1_2 = 8,
	ClassicSoft_1_2 = 9,

	// Spectral / Dichroic / Technical Glass
	DayForNight_Blue = 10,
	IR_720nm = 11,
	IR_850nm = 12,
	UV_365nm = 13,
	Didymium_RedEnhancer = 14, // Sharp 585 nm sodium-line notch!
	VariableCrossPolarizer = 15,
	Diopter_Plus0_5 = 16,
	Diopter_Plus1_0 = 17,
	Diopter_Plus2_0 = 18,
	Diopter_Plus4_0 = 19,
	SplitDiopter = 20,
	AnamorphicStreak_Blue = 21,
	AnamorphicStreak_Amber = 22,
	Starburst_4Pt = 23,
	Starburst_6Pt = 24,
	Starburst_8Pt = 25,
	PrismKaleidoscope = 26,
	NeutralDensity = 27,
	Count = 28,
};

struct PrismEffectParams {
	uint32_t facetCount = 0u;
	float refractionOffsetNdc = 0.0f;
	float dispersionStrength = 0.0f;
	float angleRad = 0.0f;
};

struct PhysicalFilterSpec {
	PhysicalFilterId id = PhysicalFilterId::BlackProMist_1_4;
	std::string_view name{};
	std::array<float, kLabSpectralBins> transmission32{};

	// Diffusion & micro-contrast PSF parameters
	float psfBloomStrength = 0.0f;
	float psfThreshold = 0.85f;
	float psfShadowLift = 0.0f;		   // Low for BlackProMist (preserves blacks!), higher for WhiteProMist!
	float psfMicroContrastLoss = 0.0f; // 0 = razor core, higher = softer micro-contrast
	float psfRadiusScale = 1.0f;

	// Technical optical parameters
	float nominalStopLoss = 0.0f;
	float diopterPower = 0.0f;
	float polarizerEfficiency = 0.94f;
	float streakIntensity = 0.0f;
	uint32_t starPoints = 0u;
	PrismEffectParams prism{};
	bool isDiffusion = false;
	bool isSpectralTint = false;

	[[nodiscard]] float transmissionAtNm( float wavelengthNm ) const noexcept {
		return sampleSpectrum32( transmission32, wavelengthNm );
	}

	// Computes luminous photometric stop loss = -log2(sum(T * D65 * V(lam)) / sum(D65 * V(lam)))
	[[nodiscard]] float computePhotometricStopLoss() const noexcept {
		double num = 0.0, den = 0.0;
		for ( uint32_t i = 0u; i < kLabSpectralBins; ++i ) {
			const float lam = labBinCenterNm( i );
			const float y = engine::color::spectralCie1931Cmf( lam ).y;
			const float d65 = engine::color::spectralPlanckBlackbodyRelative( lam, 6504.0f );
			num += double( transmission32[i] * d65 * y );
			den += double( d65 * y );
		}
		const double tau = std::clamp( num / std::max( den, 1e-12 ), 1e-4, 1.0 );
		return static_cast<float>( -std::log2( tau ) );
	}

	[[nodiscard]] simd_float3 computeLinearRgbTransmission() const noexcept {
		double sumX = 0.0, sumY = 0.0, sumZ = 0.0;
		double wX = 0.0, wY = 0.0, wZ = 0.0;
		for ( uint32_t i = 0u; i < kLabSpectralBins; ++i ) {
			const float lam = labBinCenterNm( i );
			const auto cmf = engine::color::spectralCie1931Cmf( lam );
			const float d65 = engine::color::spectralPlanckBlackbodyRelative( lam, 6504.0f );
			const float t = transmission32[i];
			sumX += double( t * d65 * cmf.x );
			sumY += double( t * d65 * cmf.y );
			sumZ += double( t * d65 * cmf.z );
			wX += double( d65 * cmf.x );
			wY += double( d65 * cmf.y );
			wZ += double( d65 * cmf.z );
		}
		const double invY = ( wY > 1e-12 ) ? ( 1.0 / wY ) : 1.0;
		const double X = sumX * invY, Y = sumY * invY, Z = sumZ * invY;
		const double wr = 3.2404542 * ( wX * invY ) - 1.5371385 - 0.4985314 * ( wZ * invY );
		const double wg = -0.9692660 * ( wX * invY ) + 1.8760108 + 0.0415560 * ( wZ * invY );
		const double wb = 0.0556434 * ( wX * invY ) - 0.2040259 + 1.0572252 * ( wZ * invY );
		return simd_float3{
			static_cast<float>(
				std::max( ( 3.2404542 * X - 1.5371385 * Y - 0.4985314 * Z ) / std::max( wr, 0.1 ), 0.0 ) ),
			static_cast<float>(
				std::max( ( -0.9692660 * X + 1.8760108 * Y + 0.0415560 * Z ) / std::max( wg, 0.1 ), 0.0 ) ),
			static_cast<float>(
				std::max( ( 0.0556434 * X - 0.2040259 * Y + 1.0572252 * Z ) / std::max( wb, 0.1 ), 0.0 ) ),
		};
	}

	// Evaluates how much a dark shadow pixel (darkLuma) is veiled/lifted by bright surroundings (surroundLuma).
	[[nodiscard]] float simulateShadowLuma( float darkLuma, float surroundLuma ) const noexcept {
		return darkLuma + psfShadowLift * 0.22f * std::max( surroundLuma - darkLuma, 0.0f ) +
			   psfBloomStrength * psfShadowLift * 0.08f * surroundLuma;
	}
};

class PhysicalFilterCatalog {
public:
	PhysicalFilterCatalog() { initCatalog(); }

	[[nodiscard]] static const PhysicalFilterCatalog& defaultCatalog() {
		static const PhysicalFilterCatalog kInstance{};
		return kInstance;
	}

	[[nodiscard]] const PhysicalFilterSpec& get( PhysicalFilterId id ) const noexcept {
		const size_t idx =
			std::min<size_t>( static_cast<size_t>( id ), static_cast<size_t>( PhysicalFilterId::Count ) - 1u );
		return specs_[idx];
	}

private:
	static void fillFlat( std::array<float, kLabSpectralBins>& dst, float val ) noexcept {
		for ( auto& v : dst ) {
			v = val;
		}
	}

	static float gauss( float x, float mu, float sigma ) noexcept {
		const float d = ( x - mu ) / std::max( sigma, 1.0f );
		return std::exp( -0.5f * d * d );
	}

	void initCatalog() {
		auto setDiffusion = [&]( PhysicalFilterId id, std::string_view name, float trans, float bloom,
								 float thresh, float shadowLift, float microLoss, float radius ) noexcept {
			auto& s = specs_[static_cast<size_t>( id )];
			s = PhysicalFilterSpec{};
			s.id = id;
			s.name = name;
			fillFlat( s.transmission32, trans );
			s.psfBloomStrength = bloom;
			s.psfThreshold = thresh;
			s.psfShadowLift = shadowLift;
			s.psfMicroContrastLoss = microLoss;
			s.psfRadiusScale = radius;
			s.isDiffusion = true;
			s.nominalStopLoss = s.computePhotometricStopLoss();
		};

		// Diffusion Glass Family:
		// Black Pro-Mist uses black micro-absorbers -> ultra-low shadowLift (preserves blacks!)
		setDiffusion( PhysicalFilterId::BlackProMist_1_8, "BlackProMist_1/8", 0.96f, 0.16f, 0.85f, 0.01f, 0.04f,
					  0.65f );
		setDiffusion( PhysicalFilterId::BlackProMist_1_4, "BlackProMist_1/4", 0.95f, 0.30f, 0.75f, 0.02f, 0.08f,
					  0.85f );
		setDiffusion( PhysicalFilterId::BlackProMist_1_2, "BlackProMist_1/2", 0.93f, 0.50f, 0.65f, 0.04f, 0.14f,
					  1.05f );
		setDiffusion( PhysicalFilterId::BlackProMist_1, "BlackProMist_1", 0.91f, 0.74f, 0.55f, 0.06f, 0.22f,
					  1.30f );
		// White Pro-Mist scatters into shadows -> significantly higher shadowLift & contrast veil!
		setDiffusion( PhysicalFilterId::WhiteProMist_1_4, "WhiteProMist_1/4", 0.94f, 0.32f, 0.62f, 0.22f, 0.18f,
					  0.95f );
		setDiffusion( PhysicalFilterId::WhiteProMist_1_2, "WhiteProMist_1/2", 0.92f, 0.54f, 0.50f, 0.36f, 0.28f,
					  1.20f );
		setDiffusion( PhysicalFilterId::Satin_1_2, "Satin_1/2", 0.94f, 0.38f, 0.68f, 0.09f, 0.12f, 0.90f );
		setDiffusion( PhysicalFilterId::Glimmerglass_1_2, "Glimmerglass_1/2", 0.95f, 0.40f, 0.60f, 0.18f, 0.10f,
					  0.95f );
		setDiffusion( PhysicalFilterId::Pearlescent_1_2, "Pearlescent_1/2", 0.93f, 0.44f, 0.58f, 0.24f, 0.16f,
					  1.10f );
		setDiffusion( PhysicalFilterId::ClassicSoft_1_2, "ClassicSoft_1/2", 0.96f, 0.36f, 0.72f, 0.06f, 0.06f,
					  1.15f );

		// Day-for-Night Blue (cool moonlight cyan-blue glass attenuating warm red wavelengths)
		{
			auto& s = specs_[static_cast<size_t>( PhysicalFilterId::DayForNight_Blue )];
			s.id = PhysicalFilterId::DayForNight_Blue;
			s.name = "DayForNight_Blue";
			s.isSpectralTint = true;
			for ( uint32_t i = 0u; i < kLabSpectralBins; ++i ) {
				const float lam = labBinCenterNm( i );
				const float bluePass = 0.78f * gauss( lam, 455.0f, 65.0f );
				const float redCut = 0.08f * gauss( lam, 640.0f, 55.0f );
				s.transmission32[i] = std::clamp( bluePass + redCut + 0.04f, 0.02f, 0.95f );
			}
			s.nominalStopLoss = s.computePhotometricStopLoss();
		}

		// IR 720 nm (Hoya R72 / Wratten 89B cut-on at 720 nm)
		{
			auto& s = specs_[static_cast<size_t>( PhysicalFilterId::IR_720nm )];
			s.id = PhysicalFilterId::IR_720nm;
			s.name = "IR_720nm";
			for ( uint32_t i = 0u; i < kLabSpectralBins; ++i ) {
				const float lam = labBinCenterNm( i );
				s.transmission32[i] = 0.88f / ( 1.0f + std::exp( -( lam - 720.0f ) * 0.14f ) );
			}
			s.nominalStopLoss = 4.0f;
		}

		// IR 850 nm (deep monochrome near-IR pass; near-zero in visible 380-780 nm)
		{
			auto& s = specs_[static_cast<size_t>( PhysicalFilterId::IR_850nm )];
			s.id = PhysicalFilterId::IR_850nm;
			s.name = "IR_850nm";
			for ( uint32_t i = 0u; i < kLabSpectralBins; ++i ) {
				const float lam = labBinCenterNm( i );
				s.transmission32[i] = 0.02f / ( 1.0f + std::exp( -( lam - 775.0f ) * 0.15f ) );
			}
			s.nominalStopLoss = 5.5f;
		}

		// UV 365 nm (Wood's glass UV pass peaking near 365-390 nm, blocking visible 430-700 nm)
		{
			auto& s = specs_[static_cast<size_t>( PhysicalFilterId::UV_365nm )];
			s.id = PhysicalFilterId::UV_365nm;
			s.name = "UV_365nm";
			for ( uint32_t i = 0u; i < kLabSpectralBins; ++i ) {
				const float lam = labBinCenterNm( i );
				const float uvBand = 0.72f * gauss( lam, 375.0f, 18.0f );
				const float irLeak = 0.04f * gauss( lam, 760.0f, 16.0f );
				s.transmission32[i] = std::clamp( uvBand + irLeak, 0.001f, 0.92f );
			}
			s.nominalStopLoss = 4.5f;
		}

		// Didymium / Neodymium Red-Enhancer (BG20 / Tiffen Enhancing):
		// Sharp 585 nm sodium-D absorption notch (> 82% attenuation) while passing > 86% at 640 nm!
		{
			auto& s = specs_[static_cast<size_t>( PhysicalFilterId::Didymium_RedEnhancer )];
			s.id = PhysicalFilterId::Didymium_RedEnhancer;
			s.name = "Didymium_RedEnhancer";
			s.isSpectralTint = true;
			for ( uint32_t i = 0u; i < kLabSpectralBins; ++i ) {
				const float lam = labBinCenterNm( i );
				// Uncoated/AR base optical glass transmission ~0.92 with rare-earth Nd3+/Pr3+ absorption bands
				const float nd585 = 0.88f * gauss( lam, 585.0f, 12.0f ); // Primary sharp sodium notch!
				const float nd525 = 0.32f * gauss( lam, 524.0f, 8.0f );
				const float nd748 = 0.45f * gauss( lam, 748.0f, 11.0f );
				const float t = 0.92f * std::exp( -( nd585 * 2.15f + nd525 * 0.9f + nd748 * 1.2f ) );
				s.transmission32[i] = std::clamp( t, 0.02f, 0.94f );
			}
			s.nominalStopLoss = s.computePhotometricStopLoss();
		}

		// Variable Cross-Polarizer (dichroic PVA-iodine sheet: subtle cool-green cast + Malus modulation)
		{
			auto& s = specs_[static_cast<size_t>( PhysicalFilterId::VariableCrossPolarizer )];
			s.id = PhysicalFilterId::VariableCrossPolarizer;
			s.name = "VariableCrossPolarizer";
			s.polarizerEfficiency = 0.96f;
			for ( uint32_t i = 0u; i < kLabSpectralBins; ++i ) {
				const float lam = labBinCenterNm( i );
				// Unpolarized baseline transmission ~42% (~1.25 stops) with subtle realistic green-cyan bias
				const float greenCast =
					1.0f + 0.04f * gauss( lam, 535.0f, 55.0f ) - 0.03f * gauss( lam, 670.0f, 50.0f );
				s.transmission32[i] = std::clamp( 0.42f * greenCast, 0.1f, 0.50f );
			}
			s.nominalStopLoss = s.computePhotometricStopLoss();
		}

		// Full-Frame Close-Up Diopters (+0.5, +1.0, +2.0, +4.0)
		auto setDiopter = [&]( PhysicalFilterId id, std::string_view name, float power ) noexcept {
			auto& s = specs_[static_cast<size_t>( id )];
			s.id = id;
			s.name = name;
			fillFlat( s.transmission32, 0.975f );
			s.diopterPower = power;
			s.nominalStopLoss = s.computePhotometricStopLoss();
		};
		setDiopter( PhysicalFilterId::Diopter_Plus0_5, "Diopter_+0.5", 0.5f );
		setDiopter( PhysicalFilterId::Diopter_Plus1_0, "Diopter_+1.0", 1.0f );
		setDiopter( PhysicalFilterId::Diopter_Plus2_0, "Diopter_+2.0", 2.0f );
		setDiopter( PhysicalFilterId::Diopter_Plus4_0, "Diopter_+4.0", 4.0f );

		// Split-Diopter
		{
			auto& s = specs_[static_cast<size_t>( PhysicalFilterId::SplitDiopter )];
			s.id = PhysicalFilterId::SplitDiopter;
			s.name = "SplitDiopter";
			fillFlat( s.transmission32, 0.97f );
			s.diopterPower = 2.0f;
			s.nominalStopLoss = s.computePhotometricStopLoss();
		}

		// Anamorphic Streak & Starburst Glass
		auto setStreak = [&]( PhysicalFilterId id, std::string_view name, float intensity,
							  uint32_t points ) noexcept {
			auto& s = specs_[static_cast<size_t>( id )];
			s.id = id;
			s.name = name;
			fillFlat( s.transmission32, 0.96f );
			s.streakIntensity = intensity;
			s.starPoints = points;
			s.nominalStopLoss = s.computePhotometricStopLoss();
		};
		setStreak( PhysicalFilterId::AnamorphicStreak_Blue, "AnamorphicStreak_Blue", 0.55f, 0u );
		setStreak( PhysicalFilterId::AnamorphicStreak_Amber, "AnamorphicStreak_Amber", 0.55f, 0u );
		setStreak( PhysicalFilterId::Starburst_4Pt, "Starburst_4Pt", 0.45f, 4u );
		setStreak( PhysicalFilterId::Starburst_6Pt, "Starburst_6Pt", 0.48f, 6u );
		setStreak( PhysicalFilterId::Starburst_8Pt, "Starburst_8Pt", 0.52f, 8u );

		// Prism Kaleidoscope (multi-facet glass prism refraction & dispersion)
		{
			auto& s = specs_[static_cast<size_t>( PhysicalFilterId::PrismKaleidoscope )];
			s.id = PhysicalFilterId::PrismKaleidoscope;
			s.name = "PrismKaleidoscope";
			fillFlat( s.transmission32, 0.93f );
			s.prism = PrismEffectParams{ 6u, 0.085f, 0.35f, 0.0f };
			s.nominalStopLoss = s.computePhotometricStopLoss();
		}

		// Neutral Density (base 1-stop ND 0.3, scaled by mounted optical density parameter)
		{
			auto& s = specs_[static_cast<size_t>( PhysicalFilterId::NeutralDensity )];
			s.id = PhysicalFilterId::NeutralDensity;
			s.name = "NeutralDensity";
			fillFlat( s.transmission32, 0.50f );
			s.nominalStopLoss = 1.0f;
		}
	}

	std::array<PhysicalFilterSpec, static_cast<size_t>( PhysicalFilterId::Count )> specs_{};
};

// ============================================================================
// 3. Zero-Allocation Matte-Box PhysicalFilterTray & Spectral Compiler
// ============================================================================
struct MountedPhysicalFilter {
	PhysicalFilterId id = PhysicalFilterId::BlackProMist_1_4;
	uint8_t enabled = 1u;
	uint8_t pad0 = 0u;
	uint8_t pad1 = 0u;
	float strength = 1.0f; // Filter mix or ND stops (for NeutralDensity)
	float param0 = 0.0f;   // Angle (polarizer/streak/prism) or diopter power (SplitDiopter)
	float param1 = 0.0f;   // Split position or facet count (PrismKaleidoscope)
};

struct CompiledFilterTray {
	OpticalFilterStack stack{};
	std::array<float, kLabSpectralBins> combinedTransmission32{};
	simd_float3 combinedRgbTransmission{ 1.0f, 1.0f, 1.0f };
	float totalStopLoss = 0.0f;
	float totalFullDiopterShift = 0.0f;
	float shadowLift = 0.0f;
	float highlightBloom = 0.0f;
	float microContrastFactor = 1.0f;
	PrismEffectParams prism{};
};

class PhysicalFilterTray {
public:
	void clear() noexcept { count_ = 0u; }

	bool mount( PhysicalFilterId id, float strength = 1.0f, float param0 = 0.0f,
				float param1 = 0.0f ) noexcept {
		if ( count_ >= kMaxOpticalFilters ) {
			return false;
		}
		MountedPhysicalFilter m{};
		m.id = id;
		m.enabled = 1u;
		m.strength = std::max( strength, 0.0f );
		m.param0 = param0;
		m.param1 = param1;
		entries_[count_++] = m;
		return true;
	}

	[[nodiscard]] uint32_t count() const noexcept { return count_; }
	[[nodiscard]] const MountedPhysicalFilter& at( uint32_t idx ) const noexcept { return entries_[idx]; }

	// Zero-allocation compiler from physical filter tray -> OpticalFilterStack + 32-band spectral LUT!
	[[nodiscard]] CompiledFilterTray
	compile( const PhysicalFilterCatalog& catalog = PhysicalFilterCatalog::defaultCatalog() ) const noexcept {
		CompiledFilterTray out{};
		for ( auto& t : out.combinedTransmission32 ) {
			t = 1.0f;
		}

		simd_float3 accumTint{ 1.0f, 1.0f, 1.0f };
		bool hasSpectralTint = false;
		float combinedNdOd = 0.0f;

		for ( uint32_t i = 0u; i < count_; ++i ) {
			const MountedPhysicalFilter& m = entries_[i];
			if ( m.enabled == 0u || m.strength <= 1e-5f ) {
				continue;
			}
			const PhysicalFilterSpec& spec = catalog.get( m.id );

			if ( m.id == PhysicalFilterId::NeutralDensity ) {
				const float stops = std::clamp( m.strength, 0.0f, 10.0f );
				const float od = stops * kNdDensityPerStop;
				combinedNdOd += od;
				const float linT = std::exp2( -stops );
				for ( uint32_t b = 0u; b < kLabSpectralBins; ++b ) {
					out.combinedTransmission32[b] *= linT;
				}
				continue;
			}

			if ( m.id == PhysicalFilterId::VariableCrossPolarizer ) {
				const float malus = polarizerMalusTransmission( m.param0, spec.polarizerEfficiency );
				for ( uint32_t b = 0u; b < kLabSpectralBins; ++b ) {
					const float t = spec.transmission32[b] * ( 2.0f * malus );
					out.combinedTransmission32[b] *= std::clamp( t, 0.002f, 1.0f );
				}
				out.stack.push( OpticalFilterSlot::makePolarizer(
					m.param0, std::clamp( spec.polarizerEfficiency * m.strength, 0.0f, 1.0f ) ) );
				continue;
			}

			// Accumulate 32-band spectral transmittance with strength interpolation
			const float mix = std::clamp( m.strength, 0.0f, 1.0f );
			for ( uint32_t b = 0u; b < kLabSpectralBins; ++b ) {
				const float tb = 1.0f + ( spec.transmission32[b] - 1.0f ) * mix;
				out.combinedTransmission32[b] *= std::clamp( tb, 0.0005f, 1.0f );
			}

			if ( spec.isDiffusion ) {
				out.highlightBloom += spec.psfBloomStrength * m.strength;
				out.shadowLift += spec.psfShadowLift * m.strength;
				out.microContrastFactor *=
					std::clamp( 1.0f - spec.psfMicroContrastLoss * m.strength, 0.25f, 1.0f );

				OpticalFilterSlot slot =
					OpticalFilterSlot::makeDiffusion( DiffusionPreset::BlackProMist_1_4, 1.0f );
				slot.p0 = std::clamp( spec.psfBloomStrength * m.strength, 0.0f, 2.0f );
				slot.p1 = spec.psfThreshold;
				slot.p2 = std::clamp( spec.psfShadowLift * m.strength, 0.0f, 1.0f );
				slot.p3 = spec.psfRadiusScale;
				out.stack.push( slot );
			} else if ( spec.isSpectralTint ) {
				const simd_float3 rgbT = spec.computeLinearRgbTransmission();
				const simd_float3 lerped = simd_float3{ 1.0f, 1.0f, 1.0f } * ( 1.0f - mix ) + rgbT * mix;
				accumTint *= lerped;
				hasSpectralTint = true;
			} else if ( m.id == PhysicalFilterId::IR_720nm || m.id == PhysicalFilterId::IR_850nm ||
						m.id == PhysicalFilterId::UV_365nm ) {
				IrUvPreset p = IrUvPreset::IR_720nm_Wood;
				if ( m.id == PhysicalFilterId::IR_850nm ) {
					p = IrUvPreset::IR_850nm_Mono;
				} else if ( m.id == PhysicalFilterId::UV_365nm ) {
					p = IrUvPreset::UV_Pass_365nm;
				}
				out.stack.push( OpticalFilterSlot::makeInfraredUv( p, mix ) );
			} else if ( m.id == PhysicalFilterId::SplitDiopter ) {
				const float power = ( m.param0 > 0.05f ) ? m.param0 : spec.diopterPower;
				out.stack.push( OpticalFilterSlot::makeSplitDiopter( power * mix, m.param1 ) );
			} else if ( spec.diopterPower > 0.0f ) {
				out.totalFullDiopterShift += spec.diopterPower * mix;
			} else if ( spec.streakIntensity > 0.0f ) {
				StreakPreset sp = StreakPreset::AnamorphicBlue;
				if ( m.id == PhysicalFilterId::AnamorphicStreak_Amber )
					sp = StreakPreset::AnamorphicAmber;
				else if ( m.id == PhysicalFilterId::Starburst_4Pt )
					sp = StreakPreset::Starburst4Pt;
				else if ( m.id == PhysicalFilterId::Starburst_6Pt )
					sp = StreakPreset::Starburst6Pt;
				else if ( m.id == PhysicalFilterId::Starburst_8Pt )
					sp = StreakPreset::Starburst8Pt;
				out.stack.push( OpticalFilterSlot::makeStreakOrStarburst( sp, spec.streakIntensity * m.strength,
																		  m.param0 ) );
			} else if ( m.id == PhysicalFilterId::PrismKaleidoscope ) {
				out.prism.facetCount =
					( m.param1 >= 2.0f ) ? static_cast<uint32_t>( m.param1 ) : spec.prism.facetCount;
				out.prism.refractionOffsetNdc = spec.prism.refractionOffsetNdc * m.strength;
				out.prism.dispersionStrength = spec.prism.dispersionStrength * m.strength;
				out.prism.angleRad = m.param0;
			}
		}

		if ( combinedNdOd > 1e-5f ) {
			out.stack.push( OpticalFilterSlot::makeNeutralDensity( combinedNdOd ) );
		}
		if ( hasSpectralTint ) {
			out.stack.push( OpticalFilterSlot::makeCustomColorGel( accumTint, 1.0f ) );
		}

		// Integrate combined 32-band spectrum for exact RGB transmission & photometric stop loss!
		PhysicalFilterSpec combinedProxy{};
		combinedProxy.transmission32 = out.combinedTransmission32;
		out.combinedRgbTransmission = combinedProxy.computeLinearRgbTransmission();
		out.totalStopLoss = combinedProxy.computePhotometricStopLoss();
		return out;
	}

private:
	std::array<MountedPhysicalFilter, kMaxOpticalFilters> entries_{};
	uint32_t count_ = 0u;
};

// ============================================================================
// 4. Strict Mirrored Config:
//    Engine/Config/Camera/CinemaLab/photochemical_film_and_filter_lab_config.json
// ============================================================================
struct PhotochemicalFilmAndFilterLabConfig {
	EmulsionStockId defaultEmulsion = EmulsionStockId::KodakVision3_500T_5219;
	float defaultPushPullStops = 0.0f;
	float defaultBleachBypassMix = 0.0f;
	float defaultWetGateScratchHealing = 0.0f;
	float defaultFilmBlendWeight = 1.0f;
	PhysicalFilterId defaultDiffusionFilter = PhysicalFilterId::BlackProMist_1_4;
	float defaultDiffusionStrength = 0.0f;
	float defaultPolarizerEfficiency = 0.96f;
	uint32_t defaultPrismFacets = 6u;

	[[nodiscard]] static EmulsionStockId parseEmulsionStock( std::string_view s, bool& ok ) noexcept {
		ok = true;
		if ( s == "kodak_vision3_500t_5219" )
			return EmulsionStockId::KodakVision3_500T_5219;
		if ( s == "kodak_vision3_250d_5207" )
			return EmulsionStockId::KodakVision3_250D_5207;
		if ( s == "kodak_portra_400_c41" )
			return EmulsionStockId::KodakPortra_400_C41;
		if ( s == "fuji_velvia_50_e6" )
			return EmulsionStockId::FujiVelvia_50_E6;
		if ( s == "kodak_ektachrome_100d_e6" )
			return EmulsionStockId::KodakEktachrome_100D_E6;
		if ( s == "technicolor_3strip_iv" )
			return EmulsionStockId::Technicolor_3Strip_IV;
		if ( s == "kodak_double_x_5222_bw" )
			return EmulsionStockId::KodakDoubleX_5222_BW;
		if ( s == "ilford_hp5_plus_400_bw" )
			return EmulsionStockId::IlfordHP5_Plus_400_BW;
		ok = false;
		return EmulsionStockId::KodakVision3_500T_5219;
	}

	[[nodiscard]] static PhysicalFilterId parsePhysicalFilter( std::string_view s, bool& ok ) noexcept {
		ok = true;
		if ( s == "black_pro_mist_1_8" )
			return PhysicalFilterId::BlackProMist_1_8;
		if ( s == "black_pro_mist_1_4" )
			return PhysicalFilterId::BlackProMist_1_4;
		if ( s == "black_pro_mist_1_2" )
			return PhysicalFilterId::BlackProMist_1_2;
		if ( s == "black_pro_mist_1" )
			return PhysicalFilterId::BlackProMist_1;
		if ( s == "white_pro_mist_1_4" )
			return PhysicalFilterId::WhiteProMist_1_4;
		if ( s == "white_pro_mist_1_2" )
			return PhysicalFilterId::WhiteProMist_1_2;
		if ( s == "satin_1_2" )
			return PhysicalFilterId::Satin_1_2;
		if ( s == "glimmerglass_1_2" )
			return PhysicalFilterId::Glimmerglass_1_2;
		if ( s == "pearlescent_1_2" )
			return PhysicalFilterId::Pearlescent_1_2;
		if ( s == "classic_soft_1_2" )
			return PhysicalFilterId::ClassicSoft_1_2;
		if ( s == "day_for_night_blue" )
			return PhysicalFilterId::DayForNight_Blue;
		if ( s == "didymium_red_enhancer" )
			return PhysicalFilterId::Didymium_RedEnhancer;
		ok = false;
		return PhysicalFilterId::BlackProMist_1_4;
	}

	[[nodiscard]] static engine::core::ConfigResult<PhotochemicalFilmAndFilterLabConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		PhotochemicalFilmAndFilterLabConfig cfg{};

		r.requireObject( "emulsion_lab", [&]( engine::core::ConfigReader& e ) {
			const std::string stockStr = e.requireString( "default_emulsion" );
			bool stockOk = false;
			cfg.defaultEmulsion = parseEmulsionStock( stockStr, stockOk );
			if ( !stockOk && e.ok() ) {
				e.fail( engine::core::ConfigErrorCode::RangeViolation, "default_emulsion",
						"unknown emulsion stock '" + stockStr + "'" );
			}
			cfg.defaultPushPullStops = e.requireFloat( "push_pull_stops", -2.0f, 2.0f );
			cfg.defaultBleachBypassMix = e.requireFloat( "bleach_bypass_mix", 0.0f, 1.0f );
			cfg.defaultWetGateScratchHealing = e.requireFloat( "wet_gate_scratch_healing", 0.0f, 1.0f );
			cfg.defaultFilmBlendWeight = e.requireFloat( "film_blend_weight", 0.0f, 1.0f );
		} );

		r.requireObject( "filter_catalog", [&]( engine::core::ConfigReader& f ) {
			const std::string diffStr = f.requireString( "default_diffusion_filter" );
			bool diffOk = false;
			cfg.defaultDiffusionFilter = parsePhysicalFilter( diffStr, diffOk );
			if ( !diffOk && f.ok() ) {
				f.fail( engine::core::ConfigErrorCode::RangeViolation, "default_diffusion_filter",
						"unknown diffusion filter '" + diffStr + "'" );
			}
			cfg.defaultDiffusionStrength = f.requireFloat( "default_diffusion_strength", 0.0f, 2.0f );
			cfg.defaultPolarizerEfficiency = f.requireFloat( "default_polarizer_efficiency", 0.0f, 1.0f );
			cfg.defaultPrismFacets = f.requireUint( "default_prism_facets", 2u, 24u );
		} );

		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<PhotochemicalFilmAndFilterLabConfig>( std::move( st ).error() );
		}
		return engine::core::configOk<PhotochemicalFilmAndFilterLabConfig>( std::move( cfg ) );
	}

	[[nodiscard]] static engine::core::ConfigResult<const PhotochemicalFilmAndFilterLabConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<PhotochemicalFilmAndFilterLabConfig>(
			"Camera/CinemaLab/PhotochemicalFilmAndFilterLab" );
	}
};

} // namespace engine::camera::lab
