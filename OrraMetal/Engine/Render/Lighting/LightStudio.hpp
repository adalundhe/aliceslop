#pragma once
#include <limits>

#include "Engine/Color/SpectralEngine.hpp"
#include "Engine/Core/Config.hpp"
#include "Engine/Core/PhysicalFieldBus.hpp"
#include "Engine/Physics/Thermo/LiquidSpecies.h"
#include "Engine/Render/Lighting/AreaIesGoboLights.hpp"
#include "Engine/Render/Lighting/PhysicalSkyAtmosphere.hpp"
#include "Engine/Render/Lighting/RadianceCascades.h"
#include "Engine/Render/Lighting/RestirGi.h"
#include "Engine/Render/Lighting/SoftCachedShadows.hpp"
#include "Engine/Render/PBR/ClusteredPBR.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace engine::render::lighting {

namespace light_studio_detail {

[[nodiscard]] inline simd_float3 safeNormalize3( simd_float3 v, simd_float3 fallback = simd_float3{
																	0.0f, 0.0f, -1.0f } ) noexcept {
	const float lenSq = simd_length_squared( v );
	if ( !std::isfinite( lenSq ) || lenSq <= 1e-12f ) {
		return fallback;
	}
	return v / std::sqrt( lenSq );
}

} // namespace light_studio_detail

// ============================================================================
// 64-Bit Light Linking & Shadow-Exclusion Channel Masks
// ============================================================================
inline constexpr uint64_t kLightChannelAll = ~uint64_t( 0u );
inline constexpr uint64_t kLightChannelDefault = uint64_t( 1u ) << 0u;
inline constexpr uint64_t kLightChannelHeroBody = uint64_t( 1u ) << 1u;
inline constexpr uint64_t kHeroEyeChannel = uint64_t( 1u ) << 2u;
inline constexpr uint64_t kLightChannelHeroRim = uint64_t( 1u ) << 3u;
inline constexpr uint64_t kLightChannelEnvironment = uint64_t( 1u ) << 4u;
inline constexpr uint64_t kLightChannelFoliage = uint64_t( 1u ) << 5u;
inline constexpr uint64_t kLightChannelVolumetrics = uint64_t( 1u ) << 6u;
inline constexpr uint64_t kLightChannelTransmissive = uint64_t( 1u ) << 7u;

enum class StudioLightType : uint8_t {
	Point = 0u,
	Spot = 1u,
	Directional = 2u,
	RectArea = 3u,
	DiskArea = 4u,
	TubeArea = 5u,
	PolygonArea = 6u,
	IesGoboFixture = 7u,
	EmissiveMesh = 8u,
	SkyPortal = 9u,
	BounceCard = 10u,
	NegativeFillFlag = 11u,
};

enum StudioLightFlags : uint8_t {
	kStudioFlagNone = 0u,
	kStudioFlagCastShadows = 1u << 0,
	kStudioFlagTwoSided = 1u << 1,
	kStudioFlagInvisibleToCamera = 1u << 2,
	kStudioFlagBarnDoors = 1u << 3,
	kStudioFlagTexturedEmitter = 1u << 4,
	kStudioFlagVolumetricGodRays = 1u << 5,
	kStudioFlagEnabled = 1u << 6,
	kStudioFlagHasIlluminantSpd = 1u << 7, // Companion StudioLightSpectralMeta carries calibrated SPD preset
};

// ============================================================================
// Calibrated Physical Illuminant SPD Presets & Metamerism Evaluator
// Reuses engine::color::IlluminantId (SpectralEngine.hpp) and extends with
// calibrated Moonlight (lunar regolith + Rayleigh) and Bioluminescent (505 nm).
// ============================================================================
using engine::color::IlluminantId;

enum class StudioIlluminantPreset : uint8_t {
	DaylightD65 = 0u,		 // CIE D65 Daylight (6504 K)
	Tungsten2856K = 1u,		 // CIE Illuminant A Tungsten incandescent (2856 K)
	Candle1900K = 2u,		 // 1900 K soot blackbody + 516.5 nm C2 Swan band
	HighPressureSodium = 3u, // 589 nm Na-D doublet + HPS broadening wings
	CoolWhiteLed = 4u,		 // 450 nm InGaN blue pump + YAG:Ce yellow-green phosphor
	Moonlight = 5u,			 // Solar D65 * lunar regolith + nocturnal Rayleigh scatter
	Bioluminescent = 6u,	 // Narrow 505 nm marine/fungal luciferin cyan-green band
};

inline constexpr uint32_t kStudioIlluminantPresetCount = 7u;

[[nodiscard]] constexpr std::string_view studioIlluminantPresetName( StudioIlluminantPreset preset ) noexcept {
	switch ( preset ) {
		case StudioIlluminantPreset::DaylightD65:
			return "daylight_d65";
		case StudioIlluminantPreset::Tungsten2856K:
			return "tungsten_2856k";
		case StudioIlluminantPreset::Candle1900K:
			return "candle_1900k";
		case StudioIlluminantPreset::HighPressureSodium:
			return "high_pressure_sodium";
		case StudioIlluminantPreset::CoolWhiteLed:
			return "cool_white_led";
		case StudioIlluminantPreset::Moonlight:
			return "moonlight";
		case StudioIlluminantPreset::Bioluminescent:
			return "bioluminescent";
	}
	return "daylight_d65";
}

[[nodiscard]] constexpr engine::color::IlluminantId
studioIlluminantToColorId( StudioIlluminantPreset preset ) noexcept {
	switch ( preset ) {
		case StudioIlluminantPreset::DaylightD65:
			return engine::color::kIlluminantCieD65;
		case StudioIlluminantPreset::Tungsten2856K:
			return engine::color::kIlluminantCieA;
		case StudioIlluminantPreset::Candle1900K:
			return engine::color::kIlluminantCandleFlame;
		case StudioIlluminantPreset::HighPressureSodium:
			return engine::color::kIlluminantSodiumVaporLpsHps;
		case StudioIlluminantPreset::CoolWhiteLed:
			return engine::color::kIlluminantWhiteLedPhosphor;
		case StudioIlluminantPreset::Moonlight:
		case StudioIlluminantPreset::Bioluminescent:
			return engine::color::kIlluminantPlanckBlackbody;
	}
	return engine::color::kIlluminantCieD65;
}

[[nodiscard]] constexpr float studioIlluminantNominalKelvin( StudioIlluminantPreset preset ) noexcept {
	switch ( preset ) {
		case StudioIlluminantPreset::DaylightD65:
			return 6504.0f;
		case StudioIlluminantPreset::Tungsten2856K:
			return 2856.0f;
		case StudioIlluminantPreset::Candle1900K:
			return 1900.0f;
		case StudioIlluminantPreset::HighPressureSodium:
			return 2100.0f;
		case StudioIlluminantPreset::CoolWhiteLed:
			return 5800.0f;
		case StudioIlluminantPreset::Moonlight:
			return 7400.0f;
		case StudioIlluminantPreset::Bioluminescent:
			return 9200.0f;
	}
	return 6504.0f;
}

[[nodiscard]] constexpr bool studioIlluminantHasUvComponent( StudioIlluminantPreset preset ) noexcept {
	return preset == StudioIlluminantPreset::DaylightD65 || preset == StudioIlluminantPreset::CoolWhiteLed;
}

// Companion 16-byte spectral metadata table entry (1:1 with StudioLightRecord so StudioLightRecord
// stays strictly 64 bytes with zero ABI bloat!).
struct alignas( 16 ) StudioLightSpectralMeta {
	uint32_t colorIlluminantId = engine::color::kIlluminantCieD65;
	uint8_t studioPreset = static_cast<uint8_t>( StudioIlluminantPreset::DaylightD65 );
	uint8_t flags = 0u; // bit 0 = explicit preset authored, bit 1 = has UV component
	uint16_t reserved = 0u;
	float nominalKelvin = 6504.0f;
	float tintDuv = 0.0f;
};
static_assert( sizeof( StudioLightSpectralMeta ) == 16, "StudioLightSpectralMeta must be exactly 16 bytes" );

inline const engine::color::IlluminantSpdTables& studioCachedSpdTables() noexcept {
	static const engine::color::IlluminantSpdTables kTables = engine::color::buildIlluminantSpdTables();
	return kTables;
}

// Evaluates unit-luminance-normalized (sum(I * y_bar) == 1.0) 81-bin SPD over [380..780] nm @ 5 nm.
[[nodiscard]] inline std::array<float, engine::color::kSpectralBins81>
evaluateStudioIlluminantSpd81( StudioIlluminantPreset preset ) noexcept {
	const auto& tables = studioCachedSpdTables();
	std::array<float, engine::color::kSpectralBins81> spd{};
	const auto colorId = studioIlluminantToColorId( preset );
	const float nominalK = studioIlluminantNominalKelvin( preset );

	double sumY = 0.0;
	for ( uint32_t i = 0u; i < engine::color::kSpectralBins81; ++i ) {
		const float lam = engine::color::kSpectralMinNm + 5.0f * float( i );
		float val = 0.0f;
		if ( preset == StudioIlluminantPreset::Moonlight ) {
			const float d65 =
				engine::color::sampleIlluminantSpd81( tables, engine::color::kIlluminantCieD65, lam, 6504.0f );
			const float u = ( lam - 380.0f ) / 400.0f;
			// Lunar regolith slight reddening mixed with nocturnal atmospheric Rayleigh scatter
			const float regolith = 0.72f + 0.28f * u;
			const float rayleigh = std::pow( 550.0f / lam, 2.2f );
			const float uvCutoff = 0.15f + 0.85f / ( 1.0f + std::exp( -( lam - 415.0f ) / 10.0f ) );
			val = std::max( d65 * ( 0.55f * regolith + 0.45f * rayleigh ) * uvCutoff, 1e-6f );
		} else if ( preset == StudioIlluminantPreset::Bioluminescent ) {
			// Narrow marine/fungal luciferin emission band peaking at 505 nm with 472 nm shoulder
			const float dMain = ( lam - 505.0f ) / 24.0f;
			const float dBlue = ( lam - 472.0f ) / 16.0f;
			val = 0.002f + std::exp( -0.5f * dMain * dMain ) + 0.22f * std::exp( -0.5f * dBlue * dBlue );
		} else {
			val =
				engine::color::sampleIlluminantSpd81( tables, static_cast<uint32_t>( colorId ), lam, nominalK );
		}
		spd[i] = val;
		sumY += double( val ) * double( engine::color::spectralCie1931Cmf( lam ).y );
	}
	const float invY = ( sumY > 1e-12 ) ? static_cast<float>( 1.0 / sumY ) : 1.0f;
	for ( float& v : spd ) {
		v *= invY;
	}
	return spd;
}

// Integrates a unit-luminance (Y = 1.0) CIE 1931 XYZ whitepoint for a StudioIlluminantPreset.
[[nodiscard]] inline simd_float3 studioIlluminantWhiteXyz( StudioIlluminantPreset preset ) noexcept {
	const auto spd = evaluateStudioIlluminantSpd81( preset );
	double X = 0.0;
	double Y = 0.0;
	double Z = 0.0;
	for ( uint32_t i = 0u; i < engine::color::kSpectralBins81; ++i ) {
		const float lam = engine::color::kSpectralMinNm + 5.0f * float( i );
		const auto cmf = engine::color::spectralCie1931Cmf( lam );
		const double w = double( spd[i] );
		X += w * double( cmf.x );
		Y += w * double( cmf.y );
		Z += w * double( cmf.z );
	}
	return simd_make_float3( float( X ), float( Y ), float( Z ) );
}

// Returns physically valid non-negative luminance-normalized (Y = 1.0) linear Rec.709 RGB emitter tint.
[[nodiscard]] inline simd_float3 studioIlluminantLinearWhite( StudioIlluminantPreset preset ) noexcept {
	const simd_float3 xyz = studioIlluminantWhiteXyz( preset );
	const auto xyzToRgb = engine::color::colorSpaceXyzToRgbMatrix( engine::color::kColorSpaceRec709_sRgb );
	const auto raw = engine::color::colorMulMat3Vec( xyzToRgb, xyz );
	const simd_float3 clamped =
		simd_make_float3( std::max( raw.x, 0.0f ), std::max( raw.y, 0.0f ), std::max( raw.z, 0.0f ) );
	const float lum = areaLuminance( clamped );
	return ( lum > 1e-6f ) ? ( clamped / lum ) : simd_make_float3( 1.0f, 1.0f, 1.0f );
}

enum class IlluminantStainMaterialKind : uint8_t {
	FreshArterialBlood = 0u,
	AgedOxidizedBlood = 1u,
	CopperVerdigrisPatina = 2u,
	OilThinFilmIridescence = 3u,
	RedWineTannin = 4u,
	NeutralReferenceWhite = 5u,
};

struct IlluminantStainResponse {
	simd_float3 linearRec709Rgb{ 0.0f, 0.0f, 0.0f }; // Scene-referred linear Rec.709 RGB under illuminant
	simd_float3 adaptedD65Rgb{ 0.0f, 0.0f, 0.0f };	 // CAT16 white-balanced Rec.709 RGB (pure metamerism!)
	simd_float3 cieXyz{ 0.0f, 0.0f, 0.0f };			 // CIE 1931 XYZ under illuminant
	simd_float3 cieLabD65{ 0.0f, 0.0f, 0.0f };		 // CIE L*a*b* of CAT16-adapted color vs D65 whitepoint
	simd_float2 chromaticityXy{ 0.3127f, 0.3290f };	 // Unadapted CIE 1931 (x, y) chromaticity
	float luminanceY = 0.0f;						 // Photopic luminance Y under unit-luminance illuminant
	float metamerismDeltaE76 = 0.0f;				 // CIE DeltaE*ab metamerism shift vs D65-lit appearance
	float metamerismDeltaE2000 = 0.0f;				 // Exact CIE DeltaE2000 metamerism shift vs D65
	float chromaShiftFromD65 = 0.0f;				 // Euclidean CIE (x, y) shift from D65-lit chromaticity
};

namespace studio_spectral_detail {

inline float gaussBand( float lam, float mu, float sig ) noexcept {
	const float d = ( lam - mu ) / sig;
	return std::exp( -0.5f * d * d );
}
} // namespace studio_spectral_detail

// Dimensionless spectra sampled at 380,385,...,780 nm. Each stock can
// replace a single population without changing either of the other two.
struct StainAbsorption {
	using Spectrum = std::array<float, engine::color::kSpectralBins81>;
	Spectrum oxygenated{}, methemoglobin{}, hemichrome{};
	static const StainAbsorption& standard() noexcept {
		static const auto data = [] {
			using studio_spectral_detail::gaussBand;
			StainAbsorption out;
			for ( size_t i = 0; i < out.oxygenated.size(); ++i ) {
				const float lam = engine::color::kSpectralMinNm + 5.0f * float( i );
				// Published HbO2 (414/542/576 nm), MetHb (406/500/630 nm), & Hemichrome (536/570/640 nm) bands
				// including the strong Soret-to-Q blue absorption wing (455-458 nm; Prahl 1999 / Zijlstra
				// 2000).
				out.oxygenated[i] =
					0.018f + 2.40f * gaussBand( lam, 414.0f, 22.0f ) + 1.35f * gaussBand( lam, 458.0f, 36.0f ) +
					0.85f * gaussBand( lam, 542.0f, 16.0f ) + 0.95f * gaussBand( lam, 576.0f, 13.0f ) +
					0.35f * gaussBand( lam, 500.0f, 32.0f );
				out.methemoglobin[i] =
					0.065f + 2.20f * gaussBand( lam, 406.0f, 24.0f ) + 1.25f * gaussBand( lam, 455.0f, 38.0f ) +
					0.68f * gaussBand( lam, 505.0f, 32.0f ) + 0.52f * gaussBand( lam, 578.0f, 24.0f ) +
					0.42f * gaussBand( lam, 630.0f, 22.0f );
				out.hemichrome[i] =
					0.140f + 1.95f * gaussBand( lam, 412.0f, 26.0f ) + 1.15f * gaussBand( lam, 458.0f, 40.0f ) +
					0.72f * gaussBand( lam, 536.0f, 28.0f ) + 0.62f * gaussBand( lam, 570.0f, 30.0f ) +
					0.48f * gaussBand( lam, 640.0f, 45.0f );
			}
			return out;
		}();
		return data;
	}
};

namespace studio_spectral_detail {

[[nodiscard]] inline std::array<float, engine::color::kSpectralBins81>
buildStainReflectance81( IlluminantStainMaterialKind material, float ageSec, float filmThicknessNm,
						 float cosTheta, const StainAbsorption& optics ) noexcept {
	std::array<float, engine::color::kSpectralBins81> refl{};
	if ( material == IlluminantStainMaterialKind::NeutralReferenceWhite ) {
		refl.fill( 1.0f );
		return refl;
	}

	const float ageS =
		( material == IlluminantStainMaterialKind::FreshArterialBlood ) ? 0.0f : std::max( ageSec, 0.0f );
	const auto hb = engine::color::optics::evalHemoglobinAging( ageS, 20.0f, 0.55f );

	for ( uint32_t i = 0u; i < engine::color::kSpectralBins81; ++i ) {
		const float lam = engine::color::kSpectralMinNm + 5.0f * float( i );
		float r = 0.5f;
		switch ( material ) {
			case IlluminantStainMaterialKind::FreshArterialBlood:
			case IlluminantStainMaterialKind::AgedOxidizedBlood: {
				const double kTot = double( hb.hbo2 ) * optics.oxygenated[i] +
									double( hb.metHb ) * optics.methemoglobin[i] +
									double( hb.hemichrome ) * optics.hemichrome[i];
				// Reciprocal infinite-layer Kubelka-Munk form avoids cancellation on a dark band.
				const double ks = kTot / 0.16;
				r = std::clamp( float( 1. / ( 1. + ks + std::sqrt( ks * ( ks + 2. ) ) ) ), .01f, .96f );
				break;
			}
			case IlluminantStainMaterialKind::CopperVerdigrisPatina: {
				// Brochantite/malachite Cu2+ patina: 508 nm turquoise-emerald peak, strong red absorption
				r = std::clamp( 0.06f + 0.56f * gaussBand( lam, 508.0f, 44.0f ) +
									0.16f * gaussBand( lam, 465.0f, 34.0f ) -
									0.04f * gaussBand( lam, 680.0f, 60.0f ),
								0.02f, 0.85f );
				break;
			}
			case IlluminantStainMaterialKind::OilThinFilmIridescence: {
				// Exact Airy interference fringes via unified SpectralOptics.h (oil film on wet mineral/metal)
				const float airy = engine::color::optics::evalAiryReflectanceWavelength(
					lam, std::clamp( cosTheta, 0.05f, 1.0f ), std::max( filmThicknessNm, 1.0f ), 1.0f, 1.485f,
					1.80f, 0.25f );
				r = std::clamp( airy, 0.005f, 0.98f );
				break;
			}
			case IlluminantStainMaterialKind::RedWineTannin: {
				// Anthocyanin absorption peak at 522 nm + tannin blue wing; strong crimson > 620 nm
				const float tau =
					0.14f + 2.80f * gaussBand( lam, 522.0f, 44.0f ) + 1.45f * gaussBand( lam, 425.0f, 48.0f );
				r = std::clamp( 0.85f * std::exp( -tau ), 0.01f, 0.90f );
				break;
			}
			case IlluminantStainMaterialKind::NeutralReferenceWhite:
				r = 1.0f;
				break;
		}
		refl[i] = r;
	}
	return refl;
}

[[nodiscard]] inline IlluminantStainResponse evaluateReflectanceCurveUnderIlluminant(
	StudioIlluminantPreset preset, const std::array<float, engine::color::kSpectralBins81>& refl ) noexcept {
	const auto spdIllum = evaluateStudioIlluminantSpd81( preset );
	const auto spdD65 = evaluateStudioIlluminantSpd81( StudioIlluminantPreset::DaylightD65 );
	const auto xyzToRgb = engine::color::colorSpaceXyzToRgbMatrix( engine::color::kColorSpaceRec709_sRgb );
	const auto d65Xy = engine::color::standardWhitepointXy( engine::color::kWhitepointD65 );

	auto integrateXyz = [&]( const std::array<float, engine::color::kSpectralBins81>& spd,
							 bool flatWhite ) noexcept -> simd_float3 {
		double X = 0.0;
		double Y = 0.0;
		double Z = 0.0;
		for ( uint32_t i = 0u; i < engine::color::kSpectralBins81; ++i ) {
			const float lam = engine::color::kSpectralMinNm + 5.0f * float( i );
			const auto cmf = engine::color::spectralCie1931Cmf( lam );
			const double w = double( spd[i] ) * ( flatWhite ? 1.0 : double( refl[i] ) );
			X += w * double( cmf.x );
			Y += w * double( cmf.y );
			Z += w * double( cmf.z );
		}
		return simd_make_float3( float( X ), float( Y ), float( Z ) );
	};

	const simd_float3 xyz = integrateXyz( spdIllum, false );
	const simd_float3 wpXyz = integrateXyz( spdIllum, true );
	const simd_float3 d65RefXyz = integrateXyz( spdD65, false );

	const float wpSum = std::max( wpXyz.x + wpXyz.y + wpXyz.z, 1e-6f );
	const simd_float2 illumWpXy = simd_make_float2( wpXyz.x / wpSum, wpXyz.y / wpSum );

	const float sum = std::max( xyz.x + xyz.y + xyz.z, 1e-6f );
	const simd_float2 xy = simd_make_float2( xyz.x / sum, xyz.y / sum );

	const float refSum = std::max( d65RefXyz.x + d65RefXyz.y + d65RefXyz.z, 1e-6f );
	const simd_float2 refXy = simd_make_float2( d65RefXyz.x / refSum, d65RefXyz.y / refSum );

	// Use CAT16 (strictly positive cones even for narrow-band 589 nm Sodium & 505 nm Bioluminescent!)
	const simd_float3 adaptedXyz =
		engine::color::adaptXyzWhitepoint( xyz, illumWpXy, d65Xy, engine::color::kAdaptationCat16 );
	const simd_float3 safeAdaptedXyz = simd_make_float3(
		std::max( adaptedXyz.x, 0.0f ), std::max( adaptedXyz.y, 0.0f ), std::max( adaptedXyz.z, 0.0f ) );
	const simd_float3 safeRefXyz = simd_make_float3(
		std::max( d65RefXyz.x, 0.0f ), std::max( d65RefXyz.y, 0.0f ), std::max( d65RefXyz.z, 0.0f ) );

	const simd_float3 lab = engine::color::xyzToCieLab( safeAdaptedXyz, d65Xy );
	const simd_float3 refLab = engine::color::xyzToCieLab( safeRefXyz, d65Xy );
	const simd_float3 dLab = lab - refLab;

	IlluminantStainResponse out{};
	out.cieXyz = xyz;
	out.linearRec709Rgb = engine::color::colorMulMat3Vec( xyzToRgb, xyz );
	out.adaptedD65Rgb = engine::color::colorMulMat3Vec( xyzToRgb, adaptedXyz );
	out.cieLabD65 = lab;
	out.chromaticityXy = xy;
	out.luminanceY = xyz.y;
	out.metamerismDeltaE76 = std::sqrt( dLab.x * dLab.x + dLab.y * dLab.y + dLab.z * dLab.z );
	out.metamerismDeltaE2000 = engine::color::cieDeltaE2000( lab, refLab );
	out.chromaShiftFromD65 = std::hypot( xy.x - refXy.x, xy.y - refXy.y );
	return out;
}

} // namespace studio_spectral_detail

// Metamerism-aware spectral illuminant stain evaluator showing how blood, verdigris, oil Airy
// iridescence, and red wine shift under High-Pressure Sodium vs Daylight D65 vs Candle vs Bioluminescent!
[[nodiscard]] inline IlluminantStainResponse
evaluateIlluminantStainResponse( StudioIlluminantPreset preset, IlluminantStainMaterialKind material,
								 float ageSec = 43200.0f, float filmThicknessNm = 420.0f,
								 float cosTheta = 0.85f,
								 const StainAbsorption& optics = StainAbsorption::standard() ) noexcept {
	const auto refl =
		studio_spectral_detail::buildStainReflectance81( material, ageSec, filmThicknessNm, cosTheta, optics );
	return studio_spectral_detail::evaluateReflectanceCurveUnderIlluminant( preset, refl );
}

// Evaluates metamerism response of any LiquidSpeciesGpu film/stain under a calibrated illuminant SPD.
[[nodiscard]] inline IlluminantStainResponse evaluateIlluminantSpeciesResponse(
	StudioIlluminantPreset preset, const engine::physics::thermo::LiquidSpeciesGpu& species,
	float ageSec = 0.0f, float filmThicknessMm = 0.5f, float thinFilmNm = 420.0f, float cosTheta = 0.85f,
	const StainAbsorption& optics = StainAbsorption::standard() ) noexcept {
	if ( ( species.flags & engine::physics::thermo::kLiquidFlagHemoglobinAging ) != 0u ) {
		const auto mat = ( ageSec > 600.0f ) ? IlluminantStainMaterialKind::AgedOxidizedBlood
											 : IlluminantStainMaterialKind::FreshArterialBlood;
		return evaluateIlluminantStainResponse( preset, mat, ageSec, thinFilmNm, cosTheta, optics );
	}
	if ( ( species.flags & engine::physics::thermo::kLiquidFlagThinFilmIridescent ) != 0u ) {
		std::array<float, engine::color::kSpectralBins81> refl{};
		const float nFilm = std::max( species.ior589, 1.05f );
		const float nm = ( thinFilmNm > 1.0f ) ? thinFilmNm : std::max( species.thinFilmMaxNm * 0.65f, 320.0f );
		for ( uint32_t i = 0u; i < engine::color::kSpectralBins81; ++i ) {
			const float lam = engine::color::kSpectralMinNm + 5.0f * float( i );
			refl[i] = std::clamp( engine::color::optics::evalAiryReflectanceWavelength(
									  lam, std::clamp( cosTheta, 0.05f, 1.0f ), nm, 1.0f, nFilm, 1.80f, 0.25f ),
								  0.005f, 0.98f );
		}
		return studio_spectral_detail::evaluateReflectanceCurveUnderIlluminant( preset, refl );
	}
	const auto opt = engine::physics::thermo::evalSpeciesAgeOptics( species, ageSec, 20.0f, 0.55f, 1.0f );
	const float thickM = std::max( filmThicknessMm * 1e-3f, 0.0f );
	std::array<float, engine::color::kSpectralBins81> refl{};
	for ( uint32_t i = 0u; i < engine::color::kSpectralBins81; ++i ) {
		const float lam = engine::color::kSpectralMinNm + 5.0f * float( i );
		const float u = std::clamp( ( lam - 440.0f ) / 210.0f, 0.0f, 1.0f );
		// Smooth spectral interpolation of Beer-Lambert sigma_a from B (450 nm) -> G (550 nm) -> R (650 nm)
		const float sigma =
			( u < 0.5f )
				? ( opt.sigmaAMPerM.z + ( opt.sigmaAMPerM.y - opt.sigmaAMPerM.z ) * ( 2.0f * u ) )
				: ( opt.sigmaAMPerM.y + ( opt.sigmaAMPerM.x - opt.sigmaAMPerM.y ) * ( 2.0f * u - 1.0f ) );
		refl[i] = std::clamp( 0.85f * std::exp( -2.0f * std::max( sigma, 0.0f ) * thickM ), 0.01f, 0.95f );
	}
	return studio_spectral_detail::evaluateReflectanceCurveUnderIlluminant( preset, refl );
}

enum class LightingPreset : uint8_t {
	GoldenHour = 0u,
	BlueHourOzone = 1u,
	OvercastRainStorm = 2u,
	CandlelitInterior = 3u,
	MoonlitHarbor = 4u,
	CaravaggioChiaroscuro = 5u,
	NoirStreetlampFog = 6u,
	Studio3PointLookdev = 7u,
	NeutralWhiteFurnace = 8u,
};

inline constexpr uint32_t kLightingPresetCount = 9u;

[[nodiscard]] constexpr std::string_view lightingPresetName( LightingPreset preset ) noexcept {
	switch ( preset ) {
		case LightingPreset::GoldenHour:
			return "golden_hour";
		case LightingPreset::BlueHourOzone:
			return "blue_hour_ozone";
		case LightingPreset::OvercastRainStorm:
			return "overcast_rain_storm";
		case LightingPreset::CandlelitInterior:
			return "candlelit_interior";
		case LightingPreset::MoonlitHarbor:
			return "moonlit_harbor";
		case LightingPreset::CaravaggioChiaroscuro:
			return "caravaggio_chiaroscuro";
		case LightingPreset::NoirStreetlampFog:
			return "noir_streetlamp_fog";
		case LightingPreset::Studio3PointLookdev:
			return "studio_3point_lookdev";
		case LightingPreset::NeutralWhiteFurnace:
			return "neutral_white_furnace";
	}
	return "studio_3point_lookdev";
}

[[nodiscard]] inline std::optional<LightingPreset> parseLightingPresetName( std::string_view s ) noexcept {
	if ( s == "golden_hour" ) {
		return LightingPreset::GoldenHour;
	}
	if ( s == "blue_hour_ozone" ) {
		return LightingPreset::BlueHourOzone;
	}
	if ( s == "overcast_rain_storm" ) {
		return LightingPreset::OvercastRainStorm;
	}
	if ( s == "candlelit_interior" ) {
		return LightingPreset::CandlelitInterior;
	}
	if ( s == "moonlit_harbor" ) {
		return LightingPreset::MoonlitHarbor;
	}
	if ( s == "caravaggio_chiaroscuro" ) {
		return LightingPreset::CaravaggioChiaroscuro;
	}
	if ( s == "noir_streetlamp_fog" ) {
		return LightingPreset::NoirStreetlampFog;
	}
	if ( s == "studio_3point_lookdev" ) {
		return LightingPreset::Studio3PointLookdev;
	}
	if ( s == "neutral_white_furnace" ) {
		return LightingPreset::NeutralWhiteFurnace;
	}
	return std::nullopt;
}

// ============================================================================
// LightStudioConfig: Strict Fail-Loudly Mirrored Configuration
// ============================================================================
struct LightStudioConfig {
	uint32_t maxStudioLights = 1024u;
	float defaultExposureEv100 = 12.0f;
	float defaultAmbientNits = 1.5f;
	float defaultBounceCardReflectance = 0.85f;
	float defaultNegativeFillAbsorption = 0.78f;
	float defaultSkyPortalGain = 1.0f;
	LightingPreset defaultPreset = LightingPreset::Studio3PointLookdev;
	bool enableLightLinking = true;
	bool enableGafferTools = true;
	StainAbsorption stainAbsorption = StainAbsorption::standard();

	[[nodiscard]] static engine::core::ConfigResult<LightStudioConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		LightStudioConfig cfg{};
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		cfg.maxStudioLights = r.requireUint( "max_studio_lights", 1u, 1000000u );
		cfg.defaultExposureEv100 = r.requireFloat( "default_exposure_ev100", -20.0f, 32.0f );
		cfg.defaultAmbientNits = r.requireFloat( "default_ambient_nits", 0.0f, 10000000.0f );
		cfg.defaultBounceCardReflectance = r.requireFloat( "default_bounce_card_reflectance", 0.01f, 1.0f );
		cfg.defaultNegativeFillAbsorption = r.requireFloat( "default_negative_fill_absorption", 0.01f, 1.0f );
		cfg.defaultSkyPortalGain = r.requireFloat( "default_sky_portal_gain", 0.0f, 1000.0f );

		const std::string presetStr = r.requireString( "default_preset" );
		if ( auto parsed = parseLightingPresetName( presetStr ) ) {
			cfg.defaultPreset = *parsed;
		} else if ( r.ok() ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "default_preset",
					"unknown cinematic lighting preset name" );
		}

		cfg.enableLightLinking = r.requireBool( "enable_light_linking" );
		cfg.enableGafferTools = r.requireBool( "enable_gaffer_tools" );
		auto spectrum = [&]( std::string_view key, StainAbsorption::Spectrum& bins ) {
			if ( obj.contains( key ) )
				r.requireFloatArray( key, bins, 0.f, std::numeric_limits<float>::max() );
		};
		spectrum( "oxygenated_absorption_380_780_5nm", cfg.stainAbsorption.oxygenated );
		spectrum( "methemoglobin_absorption_380_780_5nm", cfg.stainAbsorption.methemoglobin );
		spectrum( "hemichrome_absorption_380_780_5nm", cfg.stainAbsorption.hemichrome );
		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<LightStudioConfig>( std::move( st ).error() );
		}
		return engine::core::configOk<LightStudioConfig>( cfg );
	}

	[[nodiscard]] static engine::core::ConfigResult<const LightStudioConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<LightStudioConfig>( "Render/Lighting/LightStudio" );
	}
};

// ============================================================================
// Compact 64-Byte Unified StudioLightRecord (Cache-Line Tight GPU/Bridge ABI)
// ============================================================================
struct alignas( 16 ) StudioLightRecord {
	simd_float4 posRadiusCm;	 // 16B: xyz = world pos (cm), w = influence radius (cm; <=0 unbounded)
	simd_float4 dirAndConeParam; // 16B: xyz = unit forward/emission dir, w = cosOuter (spot) or goboTanHalfFov
	simd_float4
		colorAndIntensity;		 // 16B: rgb = linear color tint, w = photometric intensity (<0 negative fill!)
	uint64_t channelMask;		 //  8B: 64-bit Light Linking channel mask
	uint32_t typeFlagsAux;		 //  4B: [0..3] type, [4..7] flicker, [8..15] flags, [16..23] ies, [24..31] gobo
	uint32_t shapeExtentsPacked; //  4B: half2(extentA, extentB) in cm (or cosInner/cosOuter)
};
static_assert( sizeof( StudioLightRecord ) == 64, "StudioLightRecord must be exactly 64 bytes" );

[[nodiscard]] inline uint32_t packStudioTypeFlagsAux( StudioLightType type, FlickerWaveform flicker,
													  uint8_t flags, uint8_t iesSlice,
													  uint8_t goboSlice ) noexcept {
	return ( static_cast<uint32_t>( type ) & 0xFu ) | ( ( static_cast<uint32_t>( flicker ) & 0xFu ) << 4u ) |
		   ( static_cast<uint32_t>( flags ) << 8u ) | ( static_cast<uint32_t>( iesSlice ) << 16u ) |
		   ( static_cast<uint32_t>( goboSlice ) << 24u );
}

[[nodiscard]] inline StudioLightType unpackStudioLightType( const StudioLightRecord& r ) noexcept {
	return static_cast<StudioLightType>( r.typeFlagsAux & 0xFu );
}

[[nodiscard]] inline uint8_t unpackStudioLightFlags( const StudioLightRecord& r ) noexcept {
	return static_cast<uint8_t>( ( r.typeFlagsAux >> 8u ) & 0xFFu );
}

[[nodiscard]] inline bool unpackStudioLightHasIlluminantSpd( const StudioLightRecord& r ) noexcept {
	return ( unpackStudioLightFlags( r ) & kStudioFlagHasIlluminantSpd ) != 0u;
}

// ============================================================================
// Full Authored Studio Light Descriptor (CPU Authoring -> 64B Record + Bridges)
// ============================================================================
struct StudioLightDesc {
	std::string name{};
	StudioLightType type = StudioLightType::Point;
	simd_float3 positionCm = simd_float3{ 0.0f, 0.0f, 200.0f };
	simd_float3 tubeEndBCm = simd_float3{ 100.0f, 0.0f, 200.0f };
	simd_float3 direction = simd_float3{ 0.0f, 0.0f, -1.0f };
	simd_float3 upHint = simd_float3{ 0.0f, 0.0f, 1.0f };
	float influenceRadiusCm = 0.0f; // <= 0 unbounded

	// Area & Spot geometry
	float widthCm = 100.0f;
	float heightCm = 100.0f;
	float radiusCm = 30.0f;
	float innerConeDeg = 20.0f;
	float outerConeDeg = 42.0f;
	simd_float4 barnDoorsRad = simd_float4{ 0.0f, 0.0f, 0.0f, 0.0f };
	std::array<simd_float3, kAreaMaxPolyVerts> polygonVerts{};
	uint32_t polygonVertCount = 0u;

	// Photometry & Color
	PhotometricUnit unit = kPhotometricNits;
	float photometricValue = 100.0f;
	float refLuxDistanceM = 2.0f;
	float kelvin = 5600.0f;
	float tintDuv = 0.0f;
	simd_float3 customColorTint = simd_float3{ 1.0f, 1.0f, 1.0f };
	bool useCustomColor = false;
	StudioIlluminantPreset illuminantPreset = StudioIlluminantPreset::DaylightD65;
	bool hasExplicitIlluminant = false;

	// Gaffer tools (BounceCard reflectance, NegativeFill absorption, SkyPortal gain)
	simd_float3 reflectanceRgb = simd_float3{ 0.88f, 0.86f, 0.82f };
	float negativeFillAbsorption = 0.78f;
	float skyPortalGain = 1.0f;

	// IES / Gobo / Emitter texture / Flicker
	uint16_t iesSlice = kAreaInvalidTexSlice;
	uint16_t goboSlice = kAreaInvalidTexSlice;
	uint16_t emitterTexSlice = kAreaInvalidTexSlice;
	float goboFovDeg = 60.0f;
	FlickerWaveform flicker = kFlickerSteady;
	float flickerSeed = 0.0f;

	// 64-bit Light Linking & Shadow Exclusion
	uint64_t channelMask = kLightChannelAll;
	uint64_t shadowExcludeMask = 0ull;
	uint8_t flags = static_cast<uint8_t>( kStudioFlagEnabled | kStudioFlagCastShadows );

	[[nodiscard]] simd_float3 resolvedLinearColor() const noexcept {
		if ( useCustomColor ) {
			return customColorTint;
		}
		const simd_float3 baseRgb = hasExplicitIlluminant ? studioIlluminantLinearWhite( illuminantPreset )
														  : areaKelvinDuvToLinearRgb( kelvin, tintDuv );
		return simd_float3{ baseRgb.x * customColorTint.x, baseRgb.y * customColorTint.y,
							baseRgb.z * customColorTint.z };
	}

	// Emits the 16-byte companion spectral descriptor (keeps StudioLightRecord strictly 64 bytes!).
	[[nodiscard]] StudioLightSpectralMeta toSpectralMeta() const noexcept {
		StudioLightSpectralMeta m{};
		if ( hasExplicitIlluminant ) {
			m.colorIlluminantId = static_cast<uint32_t>( studioIlluminantToColorId( illuminantPreset ) );
			m.studioPreset = static_cast<uint8_t>( illuminantPreset );
			m.flags =
				static_cast<uint8_t>( 1u | ( studioIlluminantHasUvComponent( illuminantPreset ) ? 2u : 0u ) );
			m.nominalKelvin = studioIlluminantNominalKelvin( illuminantPreset );
			m.tintDuv = tintDuv;
		} else {
			engine::color::IlluminantId inferred = engine::color::kIlluminantCieD65;
			StudioIlluminantPreset inferredPreset = StudioIlluminantPreset::DaylightD65;
			if ( kelvin <= 2100.0f ) {
				inferred = engine::color::kIlluminantCandleFlame;
				inferredPreset = StudioIlluminantPreset::Candle1900K;
			} else if ( kelvin <= 3100.0f ) {
				inferred = engine::color::kIlluminantCieA;
				inferredPreset = StudioIlluminantPreset::Tungsten2856K;
			} else if ( kelvin <= 5400.0f ) {
				inferred = engine::color::kIlluminantCieD50;
				inferredPreset = StudioIlluminantPreset::DaylightD65;
			} else if ( kelvin > 7200.0f ) {
				inferred = engine::color::kIlluminantPlanckBlackbody;
				inferredPreset = StudioIlluminantPreset::Moonlight;
			}
			m.colorIlluminantId = static_cast<uint32_t>( inferred );
			m.studioPreset = static_cast<uint8_t>( inferredPreset );
			m.flags = ( kelvin >= 5200.0f ) ? 2u : 0u;
			m.nominalKelvin = kelvin;
			m.tintDuv = tintDuv;
		}
		return m;
	}

	[[nodiscard]] float areaSquareMeters() const noexcept {
		if ( type == StudioLightType::RectArea || type == StudioLightType::SkyPortal ||
			 type == StudioLightType::BounceCard || type == StudioLightType::NegativeFillFlag ) {
			return std::max( ( widthCm * kAreaCmToM ) * ( heightCm * kAreaCmToM ), 1e-4f );
		}
		if ( type == StudioLightType::DiskArea ) {
			const float rM = radiusCm * kAreaCmToM;
			return std::max( kAreaPi * rM * rM, 1e-4f );
		}
		if ( type == StudioLightType::TubeArea ) {
			const float lenM = simd_length( tubeEndBCm - positionCm ) * kAreaCmToM;
			const float rM = radiusCm * kAreaCmToM;
			return std::max( kAreaTwoPi * rM * lenM + 4.0f * kAreaPi * rM * rM, 1e-4f );
		}
		if ( type == StudioLightType::PolygonArea && polygonVertCount >= 3u ) {
			float areaCm2 = 0.0f;
			for ( uint32_t i = 1u; i + 1u < polygonVertCount; ++i ) {
				const simd_float3 e1 = polygonVerts[i] - polygonVerts[0];
				const simd_float3 e2 = polygonVerts[i + 1u] - polygonVerts[0];
				areaCm2 += 0.5f * simd_length( simd_cross( e1, e2 ) );
			}
			return std::max( areaCm2 * ( kAreaCmToM * kAreaCmToM ), 1e-4f );
		}
		return 1.0f;
	}

	// Converts authored photometric unit into canonical nits (for area) or candela (for punctual/IES).
	[[nodiscard]] float resolvedPhotometricStrength( bool isAreaShape ) const noexcept {
		switch ( unit ) {
			case kPhotometricLumens:
				return isAreaShape ? photometricLumensToNitsArea( photometricValue, areaSquareMeters() )
								   : photometricLumensToCandelaIsotropic( photometricValue );
			case kPhotometricCandela:
				return isAreaShape ? ( photometricValue / areaSquareMeters() ) : photometricValue;
			case kPhotometricLux: {
				const float cd = photometricLuxToCandela( photometricValue, refLuxDistanceM );
				return isAreaShape ? ( cd / areaSquareMeters() ) : cd;
			}
			case kPhotometricNits:
				return isAreaShape ? photometricValue : ( photometricValue * areaSquareMeters() );
			case kPhotometricEv100: {
				const float nits = photometricEv100ToNits( photometricValue );
				return isAreaShape ? nits : ( nits * areaSquareMeters() );
			}
		}
		return photometricValue;
	}

	// Packs into the exact 64-byte unified StudioLightRecord ABI!
	[[nodiscard]] StudioLightRecord toRecord() const noexcept {
		const bool isArea = ( type == StudioLightType::RectArea || type == StudioLightType::DiskArea ||
							  type == StudioLightType::TubeArea || type == StudioLightType::PolygonArea ||
							  type == StudioLightType::SkyPortal || type == StudioLightType::BounceCard ||
							  type == StudioLightType::NegativeFillFlag );
		StudioLightRecord rec{};
		rec.posRadiusCm = simd_make_float4( positionCm, influenceRadiusCm );

		const simd_float3 dirN = light_studio_detail::safeNormalize3( direction );
		const float coneOrFov = ( type == StudioLightType::Spot )
									? std::cos( outerConeDeg * ( kAreaPi / 180.0f ) )
									: std::tan( 0.5f * goboFovDeg * ( kAreaPi / 180.0f ) );
		rec.dirAndConeParam = simd_make_float4( dirN, coneOrFov );

		const simd_float3 col =
			( type == StudioLightType::BounceCard ) ? reflectanceRgb : resolvedLinearColor();
		float strength = resolvedPhotometricStrength( isArea );
		if ( type == StudioLightType::NegativeFillFlag ) {
			strength = -std::clamp( negativeFillAbsorption, 0.0f, 1.0f );
		} else if ( type == StudioLightType::SkyPortal ) {
			strength = std::max( skyPortalGain, 0.0f );
		} else if ( type == StudioLightType::BounceCard ) {
			strength = std::max( photometricValue, 0.0f );
		}
		rec.colorAndIntensity = simd_make_float4( col, strength );
		rec.channelMask = channelMask;

		const uint8_t iesByte = ( iesSlice == kAreaInvalidTexSlice ) ? 0xFFu : static_cast<uint8_t>( iesSlice );
		const uint8_t goboByte =
			( goboSlice == kAreaInvalidTexSlice ) ? 0xFFu : static_cast<uint8_t>( goboSlice );
		const uint8_t packedFlags =
			hasExplicitIlluminant ? static_cast<uint8_t>( flags | kStudioFlagHasIlluminantSpd ) : flags;
		rec.typeFlagsAux = packStudioTypeFlagsAux( type, flicker, packedFlags, iesByte, goboByte );

		float extA = 0.5f * widthCm;
		float extB = 0.5f * heightCm;
		if ( type == StudioLightType::DiskArea ) {
			extA = radiusCm;
			extB = radiusCm;
		} else if ( type == StudioLightType::TubeArea ) {
			extA = simd_length( tubeEndBCm - positionCm );
			extB = radiusCm;
		} else if ( type == StudioLightType::Spot ) {
			extA = std::cos( innerConeDeg * ( kAreaPi / 180.0f ) );
			extB = std::cos( outerConeDeg * ( kAreaPi / 180.0f ) );
		}
		const uint32_t hA = areaFloatToHalfBits( extA );
		const uint32_t hB = areaFloatToHalfBits( extB );
		rec.shapeExtentsPacked = hA | ( hB << 16u );
		return rec;
	}
};

struct StudioLightHandle {
	uint32_t index = UINT32_MAX;
	[[nodiscard]] bool valid() const noexcept { return index != UINT32_MAX; }
};

class LightStudio;

// ============================================================================
// Effortless Composable Fluent Light Builder
// ============================================================================
class LightBuilder {
public:
	LightBuilder( LightStudio& studio, StudioLightDesc desc ) noexcept
		: studio_( studio ), desc_( std::move( desc ) ) {}

	LightBuilder& at( simd_float3 posCm ) noexcept {
		desc_.positionCm = posCm;
		return *this;
	}
	LightBuilder& segment( simd_float3 startACm, simd_float3 endBCm ) noexcept {
		desc_.positionCm = startACm;
		desc_.tubeEndBCm = endBCm;
		desc_.direction = light_studio_detail::safeNormalize3(
			endBCm - startACm, light_studio_detail::safeNormalize3( desc_.direction ) );
		return *this;
	}
	LightBuilder& direction( simd_float3 dir ) noexcept {
		desc_.direction = light_studio_detail::safeNormalize3( dir );
		return *this;
	}
	LightBuilder& aimAt( simd_float3 targetCm ) noexcept {
		const simd_float3 d = targetCm - desc_.positionCm;
		const float lenSq = simd_length_squared( d );
		if ( std::isfinite( lenSq ) && lenSq > 1e-6f ) {
			desc_.direction = d / std::sqrt( lenSq );
		}
		return *this;
	}
	LightBuilder& range( float radiusCm ) noexcept {
		desc_.influenceRadiusCm = radiusCm;
		return *this;
	}
	LightBuilder& size( float widthCm, float heightCm ) noexcept {
		desc_.widthCm = std::max( widthCm, 1.0f );
		desc_.heightCm = std::max( heightCm, 1.0f );
		return *this;
	}
	LightBuilder& radius( float radiusCm ) noexcept {
		desc_.radiusCm = std::max( radiusCm, 0.25f );
		return *this;
	}
	LightBuilder& cone( float innerDeg, float outerDeg ) noexcept {
		desc_.innerConeDeg = std::clamp( innerDeg, 0.5f, 89.0f );
		desc_.outerConeDeg = std::clamp( outerDeg, desc_.innerConeDeg + 0.5f, 89.5f );
		return *this;
	}
	LightBuilder& polygon( std::span<const simd_float3> verts ) noexcept {
		const uint32_t n = static_cast<uint32_t>( std::min<size_t>( verts.size(), kAreaMaxPolyVerts ) );
		desc_.polygonVertCount = n;
		simd_float3 centroid{ 0.0f, 0.0f, 0.0f };
		for ( uint32_t i = 0u; i < n; ++i ) {
			desc_.polygonVerts[i] = verts[i];
			centroid += verts[i];
		}
		if ( n >= 3u ) {
			desc_.positionCm = centroid / float( n );
			const simd_float3 nrm = simd_cross( verts[1] - verts[0], verts[2] - verts[0] );
			const float lenSq = simd_length_squared( nrm );
			if ( std::isfinite( lenSq ) && lenSq > 1e-6f ) {
				desc_.direction = nrm / std::sqrt( lenSq );
			}
		}
		return *this;
	}
	LightBuilder& barnDoors( float leftRad, float rightRad, float topRad, float bottomRad ) noexcept {
		desc_.barnDoorsRad = simd_make_float4( leftRad, rightRad, topRad, bottomRad );
		desc_.flags |= kStudioFlagBarnDoors;
		return *this;
	}
	LightBuilder& lumens( float lm ) noexcept {
		desc_.unit = kPhotometricLumens;
		desc_.photometricValue = std::max( lm, 0.0f );
		return *this;
	}
	LightBuilder& candela( float cd ) noexcept {
		desc_.unit = kPhotometricCandela;
		desc_.photometricValue = std::max( cd, 0.0f );
		return *this;
	}
	LightBuilder& lux( float lx, float refDistM = 2.0f ) noexcept {
		desc_.unit = kPhotometricLux;
		desc_.photometricValue = std::max( lx, 0.0f );
		desc_.refLuxDistanceM = std::max( refDistM, 0.05f );
		return *this;
	}
	LightBuilder& nits( float cdPerM2 ) noexcept {
		desc_.unit = kPhotometricNits;
		desc_.photometricValue = std::max( cdPerM2, 0.0f );
		return *this;
	}
	LightBuilder& ev100( float stops ) noexcept {
		desc_.unit = kPhotometricEv100;
		desc_.photometricValue = stops;
		return *this;
	}
	LightBuilder& kelvin( float k, float duv = 0.0f ) noexcept {
		desc_.kelvin = std::clamp( k, 1800.0f, 15000.0f );
		desc_.tintDuv = std::clamp( duv, -0.05f, 0.05f );
		desc_.useCustomColor = false;
		desc_.hasExplicitIlluminant = false;
		desc_.flags &= static_cast<uint8_t>( ~kStudioFlagHasIlluminantSpd );
		return *this;
	}
	LightBuilder& illuminant( StudioIlluminantPreset preset ) noexcept {
		desc_.illuminantPreset = preset;
		desc_.hasExplicitIlluminant = true;
		desc_.kelvin = studioIlluminantNominalKelvin( preset );
		desc_.useCustomColor = false;
		desc_.flags |= kStudioFlagHasIlluminantSpd;
		return *this;
	}
	LightBuilder& color( simd_float3 linearRgb ) noexcept {
		desc_.customColorTint = linearRgb;
		desc_.useCustomColor = true;
		return *this;
	}
	LightBuilder& tint( simd_float3 linearMultiplier ) noexcept {
		desc_.customColorTint = linearMultiplier;
		return *this;
	}
	LightBuilder& reflectance( simd_float3 rgb ) noexcept {
		desc_.reflectanceRgb = simd_make_float3(
			std::clamp( rgb.x, 0.0f, 1.0f ), std::clamp( rgb.y, 0.0f, 1.0f ), std::clamp( rgb.z, 0.0f, 1.0f ) );
		return *this;
	}
	LightBuilder& absorption( float frac ) noexcept {
		desc_.negativeFillAbsorption = std::clamp( frac, 0.0f, 1.0f );
		return *this;
	}
	LightBuilder& portalGain( float gain ) noexcept {
		desc_.skyPortalGain = std::max( gain, 0.0f );
		return *this;
	}
	LightBuilder& ies( uint16_t slice ) noexcept {
		desc_.iesSlice = slice;
		return *this;
	}
	LightBuilder& gobo( uint16_t slice, float fovDeg = 60.0f, bool volumetric = true ) noexcept {
		desc_.goboSlice = slice;
		desc_.goboFovDeg = std::clamp( fovDeg, 5.0f, 150.0f );
		if ( volumetric ) {
			desc_.flags |= kStudioFlagVolumetricGodRays;
		}
		return *this;
	}
	LightBuilder& emitterTexture( uint16_t slice ) noexcept {
		desc_.emitterTexSlice = slice;
		desc_.flags |= kStudioFlagTexturedEmitter;
		return *this;
	}
	LightBuilder& flicker( FlickerWaveform wave, float seed = 0.0f ) noexcept {
		desc_.flicker = wave;
		desc_.flickerSeed = seed;
		return *this;
	}
	LightBuilder& twoSided( bool enable = true ) noexcept {
		if ( enable ) {
			desc_.flags |= kStudioFlagTwoSided;
		} else {
			desc_.flags &= static_cast<uint8_t>( ~kStudioFlagTwoSided );
		}
		return *this;
	}
	LightBuilder& invisibleToCamera( bool enable = true ) noexcept {
		if ( enable ) {
			desc_.flags |= kStudioFlagInvisibleToCamera;
		} else {
			desc_.flags &= static_cast<uint8_t>( ~kStudioFlagInvisibleToCamera );
		}
		return *this;
	}
	LightBuilder& castShadows( bool enable ) noexcept {
		if ( enable ) {
			desc_.flags |= kStudioFlagCastShadows;
		} else {
			desc_.flags &= static_cast<uint8_t>( ~kStudioFlagCastShadows );
		}
		return *this;
	}
	LightBuilder& linkChannel( uint64_t mask ) noexcept {
		desc_.channelMask = mask;
		return *this;
	}
	LightBuilder& addChannel( uint64_t mask ) noexcept {
		desc_.channelMask |= mask;
		return *this;
	}
	LightBuilder& excludeChannel( uint64_t mask ) noexcept {
		desc_.channelMask &= ~mask;
		return *this;
	}
	LightBuilder& excludeShadowChannel( uint64_t mask ) noexcept {
		desc_.shadowExcludeMask |= mask;
		return *this;
	}

	StudioLightHandle commit();

private:
	LightStudio& studio_;
	StudioLightDesc desc_;
};

// ============================================================================
// LightStudio: One Unified Cinematic Lighting Palette & Multi-Backend Bridge
// ============================================================================
class LightStudio {
public:
	explicit LightStudio( const LightStudioConfig& cfg = LightStudioConfig{} )
		: cfg_( cfg ), exposureEv100_( cfg.defaultExposureEv100 ), ambientNits_( cfg.defaultAmbientNits ) {
		lights_.reserve( 64u );
	}

	void clear() noexcept { lights_.clear(); }
	size_t lightCount() const noexcept { return lights_.size(); }
	const LightStudioConfig& config() const noexcept { return cfg_; }
	IlluminantStainResponse stainResponse( StudioIlluminantPreset preset, IlluminantStainMaterialKind surface,
										   float ageSec = 43200.f, float thicknessNm = 420.f,
										   float cosTheta = .85f ) const noexcept {
		return evaluateIlluminantStainResponse( preset, surface, ageSec, thicknessNm, cosTheta,
												cfg_.stainAbsorption );
	}
	IlluminantStainResponse speciesResponse( StudioIlluminantPreset preset,
											 const engine::physics::thermo::LiquidSpeciesGpu& species,
											 float ageSec = 0.f, float thicknessMm = .5f, float filmNm = 420.f,
											 float cosTheta = .85f ) const noexcept {
		return evaluateIlluminantSpeciesResponse( preset, species, ageSec, thicknessMm, filmNm, cosTheta,
												  cfg_.stainAbsorption );
	}
	SkyAtmosphereState& sky() noexcept { return sky_; }
	const SkyAtmosphereState& sky() const noexcept { return sky_; }
	float exposureEv100() const noexcept { return exposureEv100_; }
	float ambientNits() const noexcept { return ambientNits_; }
	void setExposureEv100( float ev ) noexcept { exposureEv100_ = ev; }
	void setAmbientNits( float nits ) noexcept { ambientNits_ = std::max( nits, 0.0f ); }
	LightingPreset activePreset() const noexcept { return activePreset_; }

	void setMaxStudioLights( uint32_t maxLights ) noexcept { cfg_.maxStudioLights = std::max( maxLights, 1u ); }

	StudioLightHandle addDescriptor( StudioLightDesc desc ) {
		if ( lights_.size() >= cfg_.maxStudioLights ) {
			return StudioLightHandle{};
		}
		const uint32_t idx = static_cast<uint32_t>( lights_.size() );
		lights_.push_back( std::move( desc ) );
		return StudioLightHandle{ idx };
	}

	StudioLightDesc* get( StudioLightHandle h ) noexcept {
		return ( h.index < lights_.size() ) ? &lights_[h.index] : nullptr;
	}
	const StudioLightDesc* get( StudioLightHandle h ) const noexcept {
		return ( h.index < lights_.size() ) ? &lights_[h.index] : nullptr;
	}

	// Fluent Light Creators (covering ALL 12 cinema & game lighting forms!)
	LightBuilder addPointLight( std::string name ) {
		return makeBuilder( std::move( name ), StudioLightType::Point );
	}
	LightBuilder addSpotLight( std::string name ) {
		return makeBuilder( std::move( name ), StudioLightType::Spot );
	}
	LightBuilder addDirectionalLight( std::string name ) {
		return makeBuilder( std::move( name ), StudioLightType::Directional );
	}
	LightBuilder addRectLight( std::string name ) {
		return makeBuilder( std::move( name ), StudioLightType::RectArea );
	}
	LightBuilder addDiskLight( std::string name ) {
		return makeBuilder( std::move( name ), StudioLightType::DiskArea );
	}
	LightBuilder addTubeLight( std::string name ) {
		return makeBuilder( std::move( name ), StudioLightType::TubeArea );
	}
	LightBuilder addPolygonLight( std::string name ) {
		return makeBuilder( std::move( name ), StudioLightType::PolygonArea );
	}
	LightBuilder addIesGoboFixture( std::string name ) {
		return makeBuilder( std::move( name ), StudioLightType::IesGoboFixture );
	}
	LightBuilder addEmissiveMesh( std::string name ) {
		return makeBuilder( std::move( name ), StudioLightType::EmissiveMesh );
	}
	LightBuilder addSkyPortal( std::string name ) {
		auto b = makeBuilder( std::move( name ), StudioLightType::SkyPortal );
		b.portalGain( cfg_.defaultSkyPortalGain ).invisibleToCamera( true ).castShadows( false );
		return b;
	}
	LightBuilder addBounceCard( std::string name ) {
		auto b = makeBuilder( std::move( name ), StudioLightType::BounceCard );
		b.reflectance( simd_float3{ cfg_.defaultBounceCardReflectance, cfg_.defaultBounceCardReflectance,
									cfg_.defaultBounceCardReflectance } )
			.invisibleToCamera( true )
			.castShadows( false );
		return b;
	}
	LightBuilder addNegativeFillFlag( std::string name ) {
		auto b = makeBuilder( std::move( name ), StudioLightType::NegativeFillFlag );
		b.absorption( cfg_.defaultNegativeFillAbsorption ).invisibleToCamera( true ).castShadows( false );
		return b;
	}

	// ========================================================================
	// 9 One-Click Cinematic Lighting Presets
	// ========================================================================
	void applyPreset( LightingPreset preset ) {
		clear();
		activePreset_ = preset;
		sky_ = SkyAtmosphereState{};

		switch ( preset ) {
			case LightingPreset::GoldenHour:
				sky_.sunElevationDeg = 7.5f;
				sky_.sunAzimuthDeg = 245.0f;
				sky_.mieTurbidity = 1.6f;
				sky_.ozoneMultiplier = 1.15f;
				sky_.overcastCoverage = 0.08f;
				exposureEv100_ = 12.2f;
				ambientNits_ = 8.0f;
				addDirectionalLight( "GoldenSun" )
					.direction( -skyDirectionFromElevAzDeg( 7.5f, 245.0f ) )
					.lux( 14000.0f )
					.kelvin( 3400.0f )
					.commit();
				addBounceCard( "WarmGroundBounce" )
					.at( { -140.0f, 110.0f, 65.0f } )
					.aimAt( { 0.0f, 0.0f, 140.0f } )
					.size( 220.0f, 140.0f )
					.reflectance( { 0.92f, 0.76f, 0.56f } )
					.nits( 32.0f )
					.commit();
				break;

			case LightingPreset::BlueHourOzone:
				sky_.sunElevationDeg = -4.0f;
				sky_.sunAzimuthDeg = 265.0f;
				sky_.ozoneMultiplier = 1.45f;
				sky_.mieTurbidity = 1.1f;
				sky_.moonElevationDeg = 28.0f;
				sky_.moonPhase01 = 0.35f;
				exposureEv100_ = 4.5f;
				ambientNits_ = 2.4f;
				addSkyPortal( "CobaltTwilightSky" )
					.at( { 0.0f, 0.0f, 380.0f } )
					.aimAt( { 0.0f, 0.0f, 0.0f } )
					.size( 400.0f, 400.0f )
					.kelvin( 9800.0f )
					.portalGain( 1.25f )
					.commit();
				addRectLight( "WarmWindowPractical" )
					.at( { 180.0f, -140.0f, 160.0f } )
					.aimAt( { 0.0f, 0.0f, 130.0f } )
					.size( 85.0f, 120.0f )
					.kelvin( 2400.0f )
					.lumens( 1800.0f )
					.commit();
				break;

			case LightingPreset::OvercastRainStorm:
				sky_.sunElevationDeg = 32.0f;
				sky_.sunAzimuthDeg = 160.0f;
				sky_.overcastCoverage = 0.92f;
				sky_.mieTurbidity = 2.8f;
				exposureEv100_ = 9.5f;
				ambientNits_ = 14.0f;
				addRectLight( "StormCloudSoftbox" )
					.at( { 0.0f, 0.0f, 420.0f } )
					.aimAt( { 0.0f, 0.0f, 0.0f } )
					.size( 500.0f, 500.0f )
					.kelvin( 6900.0f, 0.004f )
					.nits( 65.0f )
					.commit();
				addPointLight( "DistantLightningFlash" )
					.at( { -450.0f, 380.0f, 480.0f } )
					.lumens( 45000.0f )
					.kelvin( 11500.0f )
					.flicker( kFlickerLightningBolt, 0.42f )
					.commit();
				break;

			case LightingPreset::CandlelitInterior:
				sky_.sunElevationDeg = -28.0f;
				sky_.moonPhase01 = 0.0f;
				exposureEv100_ = 2.0f;
				ambientNits_ = 0.35f;
				addPointLight( "TaperCandleKey" )
					.at( { 65.0f, -45.0f, 115.0f } )
					.candela( 14.0f )
					.kelvin( 1900.0f )
					.range( 450.0f )
					.flicker( kFlickerCandleDraft, 0.17f )
					.commit();
				addDiskLight( "HearthEmberGlow" )
					.at( { -160.0f, -90.0f, 75.0f } )
					.aimAt( { 0.0f, 0.0f, 120.0f } )
					.radius( 55.0f )
					.kelvin( 2100.0f )
					.lumens( 900.0f )
					.flicker( kFlickerCandleDraft, 2.71f )
					.commit();
				addSkyPortal( "NightMullionWindow" )
					.at( { 190.0f, 130.0f, 185.0f } )
					.aimAt( { 0.0f, 0.0f, 120.0f } )
					.size( 90.0f, 140.0f )
					.kelvin( 8500.0f )
					.portalGain( 0.45f )
					.commit();
				break;

			case LightingPreset::MoonlitHarbor:
				sky_.sunElevationDeg = -32.0f;
				sky_.moonElevationDeg = 46.0f;
				sky_.moonAzimuthDeg = 210.0f;
				sky_.moonPhase01 = 1.0f;
				sky_.starIntensity = 1.0f;
				sky_.auroraIntensity = 0.35f;
				exposureEv100_ = -1.5f;
				ambientNits_ = 0.08f;
				addDirectionalLight( "FullMoonKey" )
					.direction( -skyDirectionFromElevAzDeg( 46.0f, 210.0f ) )
					.lux( 0.25f )
					.kelvin( 7600.0f )
					.commit();
				addIesGoboFixture( "PierGasLantern" )
					.at( { 170.0f, -120.0f, 260.0f } )
					.aimAt( { 130.0f, -90.0f, 0.0f } )
					.candela( 180.0f )
					.kelvin( 2450.0f )
					.flicker( kFlickerGasMantle, 1.13f )
					.commit();
				break;

			case LightingPreset::CaravaggioChiaroscuro:
				sky_.sunElevationDeg = -25.0f;
				sky_.moonPhase01 = 0.0f;
				exposureEv100_ = 5.5f;
				ambientNits_ = 1.2f;
				addRectLight( "HighSideClerestoryKey" )
					.at( { 155.0f, -125.0f, 245.0f } )
					.aimAt( { 0.0f, 0.0f, 145.0f } )
					.size( 75.0f, 105.0f )
					.kelvin( 3200.0f )
					.lumens( 6200.0f )
					.barnDoors( 0.42f, 0.42f, 0.28f, 0.28f )
					.commit();
				addNegativeFillFlag( "TenebrismShadowFlag" )
					.at( { -95.0f, 95.0f, 145.0f } )
					.aimAt( { 0.0f, 0.0f, 145.0f } )
					.size( 180.0f, 220.0f )
					.absorption( 0.88f )
					.commit();
				addSpotLight( "SubtleEyeCatchlight" )
					.at( { 90.0f, -35.0f, 175.0f } )
					.aimAt( { 0.0f, 0.0f, 165.0f } )
					.candela( 28.0f )
					.kelvin( 4600.0f )
					.linkChannel( kHeroEyeChannel )
					.castShadows( false )
					.commit();
				break;

			case LightingPreset::NoirStreetlampFog:
				sky_.sunElevationDeg = -22.0f;
				sky_.moonElevationDeg = 22.0f;
				sky_.moonPhase01 = 0.4f;
				sky_.mieTurbidity = 3.2f;
				exposureEv100_ = 3.2f;
				ambientNits_ = 0.25f;
				addIesGoboFixture( "AlleyStreetlamp" )
					.at( { 0.0f, -150.0f, 360.0f } )
					.aimAt( { 0.0f, -40.0f, 0.0f } )
					.candela( 2400.0f )
					.kelvin( 2850.0f, -0.004f )
					.gobo( 0u, 58.0f, true )
					.commit();
				addTubeLight( "WetSignageNeon" )
					.segment( { -170.0f, 130.0f, 210.0f }, { -170.0f, 230.0f, 210.0f } )
					.radius( 3.5f )
					.nits( 850.0f )
					.color( { 0.14f, 0.85f, 1.35f } )
					.flicker( kFlickerFluorescentBallast, 0.77f )
					.commit();
				break;

			case LightingPreset::Studio3PointLookdev:
				sky_.sunElevationDeg = 45.0f;
				sky_.overcastCoverage = 0.35f;
				exposureEv100_ = 10.0f;
				ambientNits_ = 4.0f;
				addRectLight( "KeySoftbox45" )
					.at( { 180.0f, -160.0f, 220.0f } )
					.aimAt( { 0.0f, 0.0f, 140.0f } )
					.size( 130.0f, 100.0f )
					.kelvin( 5400.0f )
					.lumens( 9000.0f )
					.commit();
				addBounceCard( "FillReflectorCard" )
					.at( { -155.0f, -120.0f, 150.0f } )
					.aimAt( { 0.0f, 0.0f, 140.0f } )
					.size( 140.0f, 180.0f )
					.reflectance( { 0.88f, 0.90f, 0.94f } )
					.nits( 38.0f )
					.commit();
				addRectLight( "HairShoulderRim" )
					.at( { -135.0f, 175.0f, 255.0f } )
					.aimAt( { 0.0f, 0.0f, 160.0f } )
					.size( 90.0f, 60.0f )
					.kelvin( 6400.0f )
					.lumens( 5500.0f )
					.linkChannel( kLightChannelHeroBody | kLightChannelHeroRim )
					.commit();
				break;

			case LightingPreset::NeutralWhiteFurnace:
				sky_.sunElevationDeg = 90.0f;
				sky_.overcastCoverage = 1.0f;
				exposureEv100_ = 10.0f;
				ambientNits_ = 0.0f;
				// Uniform unit-radiance upper-hemisphere white furnace for exact BRDF energy conservation
				// validation!
				addRectLight( "WhiteFurnaceCanopy" )
					.at( { 0.0f, 0.0f, 80.0f } )
					.direction( { 0.0f, 0.0f, -1.0f } )
					.size( 12000.0f, 12000.0f )
					.color( { 1.0f, 1.0f, 1.0f } )
					.nits( 1.0f )
					.twoSided( true )
					.castShadows( false )
					.commit();
				break;
		}
	}

	// ========================================================================
	// Compact 64B Unified Record Table, Companion Spectral Meta & FieldBus Port
	// ========================================================================
	void buildStudioRecords( std::vector<StudioLightRecord>& out,
							 std::vector<StudioLightSpectralMeta>* outSpectralMeta = nullptr ) const {
		out.clear();
		out.reserve( lights_.size() );
		if ( outSpectralMeta != nullptr ) {
			outSpectralMeta->clear();
			outSpectralMeta->reserve( lights_.size() );
		}
		for ( const auto& l : lights_ ) {
			if ( ( l.flags & kStudioFlagEnabled ) == 0u ) {
				continue;
			}
			out.push_back( l.toRecord() );
			if ( outSpectralMeta != nullptr ) {
				outSpectralMeta->push_back( l.toSpectralMeta() );
			}
		}
	}

	// Zero-allocation registration of active studio lights into PhysicalFieldBus::SpectralIlluminantPort!
	uint32_t publishToSpectralIlluminantPort( engine::core::fields::SpectralIlluminantPort& port,
											  simd_float3 referenceWorldPosCm = simd_float3{
												  0.0f, 0.0f, 0.0f } ) const noexcept {
		port.clear();
		if ( !port.isEnabled() ) {
			return 0u;
		}
		std::array<engine::core::fields::SpectralIlluminantSample,
				   engine::core::fields::kFieldBusMaxActiveIlluminants>
			samples{};
		uint32_t count = 0u;

		for ( const auto& l : lights_ ) {
			if ( ( l.flags & kStudioFlagEnabled ) == 0u || l.type == StudioLightType::NegativeFillFlag ) {
				continue;
			}
			const auto meta = l.toSpectralMeta();
			engine::core::fields::SpectralIlluminantSample s{};
			s.illuminantId = meta.colorIlluminantId;
			s.cctKelvin = meta.nominalKelvin;
			s.tintDuv = meta.tintDuv;

			simd_float3 toLightDir = -light_studio_detail::safeNormalize3( l.direction );
			float lux = 0.0f;
			uint32_t sFlags = engine::core::fields::kIlluminantFlagNone;
			if ( l.type == StudioLightType::Directional ) {
				sFlags |= engine::core::fields::kIlluminantFlagDirectional;
				lux = ( l.unit == kPhotometricLux ) ? std::max( l.photometricValue, 0.0f )
													: std::max( l.resolvedPhotometricStrength( false ), 0.0f );
			} else {
				const simd_float3 deltaCm = l.positionCm - referenceWorldPosCm;
				const float distCm = simd_length( deltaCm );
				if ( distCm > 1e-3f ) {
					toLightDir = deltaCm / distCm;
				}
				const float distM = std::max( distCm * kAreaCmToM, 0.1f );
				const float cd = std::max( l.resolvedPhotometricStrength( false ), 0.0f );
				lux = cd / ( distM * distM );
			}
			if ( ( l.flags & kStudioFlagCastShadows ) != 0u ) {
				sFlags |= engine::core::fields::kIlluminantFlagCastsShadows;
			}
			if ( ( meta.flags & 2u ) != 0u ) {
				sFlags |= engine::core::fields::kIlluminantFlagHasUvComponent;
			}
			s.intensityLux = lux;
			s.dirX = toLightDir.x;
			s.dirY = toLightDir.y;
			s.dirZ = toLightDir.z;
			s.flags = sFlags;

			if ( count < engine::core::fields::kFieldBusMaxActiveIlluminants ) {
				samples[count++] = s;
			} else {
				// Replace weakest slot if this light is brighter at the reference position
				uint32_t minIdx = 0u;
				for ( uint32_t k = 1u; k < count; ++k ) {
					if ( samples[k].intensityLux < samples[minIdx].intensityLux ) {
						minIdx = k;
					}
				}
				if ( s.intensityLux > samples[minIdx].intensityLux ) {
					samples[minIdx] = s;
				}
			}
		}

		if ( count > 0u ) {
			uint32_t domIdx = 0u;
			for ( uint32_t k = 1u; k < count; ++k ) {
				if ( samples[k].intensityLux > samples[domIdx].intensityLux ) {
					domIdx = k;
				}
			}
			samples[domIdx].flags |= engine::core::fields::kIlluminantFlagDominant;
			port.setIlluminants(
				std::span<const engine::core::fields::SpectralIlluminantSample>( samples.data(), count ) );
		}
		return count;
	}

	uint32_t publishToPhysicalFieldBus( engine::core::fields::PhysicalFieldBus& bus,
										simd_float3 referenceWorldPosCm = simd_float3{ 0.0f, 0.0f,
																					   0.0f } ) const noexcept {
		return publishToSpectralIlluminantPort( bus.spectralIlluminants(), referenceWorldPosCm );
	}

	// Bridge 1: Export to AreaIesGoboLights GPU buffers (handles
	// Rect/Disk/Tube/Poly/IES/Gobo/Portal/Bounce/NegFill!)
	void exportToAreaLights( std::vector<AreaLightGpu>& outLights, std::vector<simd_float4>& outPolyVerts,
							 simd_float3 skyPortalRadianceRgb = simd_float3{ 8.0f, 10.0f, 14.0f } ) const {
		outLights.clear();
		outPolyVerts.clear();
		outLights.reserve( lights_.size() );

		// Precompute aggregate key radiance so BounceCards automatically reflect live scene light!
		float keyReferenceNits = std::max( ambientNits_ * 2.0f, 1.0f );
		for ( const auto& l : lights_ ) {
			if ( ( l.flags & kStudioFlagEnabled ) == 0u ) {
				continue;
			}
			if ( l.type == StudioLightType::RectArea || l.type == StudioLightType::DiskArea ||
				 l.type == StudioLightType::Directional ) {
				keyReferenceNits = std::max( keyReferenceNits, l.resolvedPhotometricStrength( true ) * 0.25f );
			}
		}

		for ( const auto& l : lights_ ) {
			if ( ( l.flags & kStudioFlagEnabled ) == 0u ) {
				continue;
			}
			if ( l.type == StudioLightType::Directional ) {
				continue; // Directional sun/moon handled by PhysicalSky + SoftCachedShadows
			}
			if ( !cfg_.enableGafferTools &&
				 ( l.type == StudioLightType::BounceCard || l.type == StudioLightType::NegativeFillFlag ||
				   l.type == StudioLightType::SkyPortal ) ) {
				continue;
			}

			AreaLightGpu g{};
			const simd_float3 fwd = light_studio_detail::safeNormalize3( l.direction );
			simd_float3 t{}, b{};
			areaBuildOrthonormalBasis( fwd, t, b );

			uint32_t shape = kAreaShapeRect;
			uint32_t gpuFlags = kAreaFlagNone;
			if ( ( l.flags & kStudioFlagTwoSided ) != 0u ) {
				gpuFlags |= kAreaFlagTwoSided;
			}
			if ( ( l.flags & kStudioFlagBarnDoors ) != 0u ) {
				gpuFlags |= kAreaFlagBarnDoors;
			}
			if ( ( l.flags & kStudioFlagTexturedEmitter ) != 0u && l.emitterTexSlice != kAreaInvalidTexSlice ) {
				gpuFlags |= kAreaFlagTexturedEmitter;
			}
			if ( l.iesSlice != kAreaInvalidTexSlice ) {
				gpuFlags |= kAreaFlagUseIes;
			}
			if ( l.goboSlice != kAreaInvalidTexSlice ) {
				gpuFlags |= kAreaFlagUseGobo;
			}
			if ( ( l.flags & kStudioFlagVolumetricGodRays ) != 0u ) {
				gpuFlags |= kAreaFlagVolumetricGodRays;
			}

			simd_float3 col = l.resolvedLinearColor();
			float peakStrength = 0.0f;
			float scaleSign = 1.0f;
			uint32_t polyOff = 0u;
			uint32_t polyCnt = 0u;

			switch ( l.type ) {
				case StudioLightType::Point:
				case StudioLightType::EmissiveMesh:
					shape = kAreaShapePoint;
					peakStrength = l.resolvedPhotometricStrength( false );
					break;
				case StudioLightType::Spot:
					shape = kAreaShapeIesSpot;
					if ( ( gpuFlags & kAreaFlagUseIes ) == 0u ) {
						gpuFlags |= kAreaFlagSpotCone;
					}
					peakStrength = l.resolvedPhotometricStrength( false );
					break;
				case StudioLightType::IesGoboFixture:
					shape = kAreaShapeIesSpot;
					peakStrength = l.resolvedPhotometricStrength( false );
					break;
				case StudioLightType::RectArea:
					shape = kAreaShapeRect;
					peakStrength = l.resolvedPhotometricStrength( true );
					break;
				case StudioLightType::DiskArea:
					shape = kAreaShapeDisk;
					peakStrength = l.resolvedPhotometricStrength( true );
					break;
				case StudioLightType::TubeArea:
					shape = kAreaShapeTube;
					peakStrength = l.resolvedPhotometricStrength( true );
					break;
				case StudioLightType::PolygonArea:
					shape = kAreaShapePolygon;
					peakStrength = l.resolvedPhotometricStrength( true );
					polyOff = static_cast<uint32_t>( outPolyVerts.size() );
					polyCnt = std::min( l.polygonVertCount, kAreaMaxPolyVerts );
					for ( uint32_t i = 0u; i < polyCnt; ++i ) {
						outPolyVerts.push_back( simd_make_float4( l.polygonVerts[i], 1.0f ) );
					}
					break;
				case StudioLightType::SkyPortal:
					shape = kAreaShapeRect;
					col = simd_float3{ skyPortalRadianceRgb.x * col.x, skyPortalRadianceRgb.y * col.y,
									   skyPortalRadianceRgb.z * col.z };
					peakStrength = std::max( l.skyPortalGain, 0.0f );
					break;
				case StudioLightType::BounceCard:
					shape = kAreaShapeRect;
					gpuFlags |= kAreaFlagBounceCard;
					col = l.reflectanceRgb;
					peakStrength = ( l.photometricValue > 0.0f ) ? l.photometricValue : keyReferenceNits;
					break;
				case StudioLightType::NegativeFillFlag:
					shape = kAreaShapeRect;
					gpuFlags |= kAreaFlagNegativeFill;
					col = simd_float3{ 0.0f, 0.0f, 0.0f };
					peakStrength = 1.0f;
					scaleSign = -std::clamp( l.negativeFillAbsorption, 0.0f, 1.0f );
					break;
				case StudioLightType::Directional:
					continue;
			}

			if ( shape == kAreaShapeTube ) {
				const simd_float3 axis = l.tubeEndBCm - l.positionCm;
				const float axisLen = simd_length( axis );
				const simd_float3 uAxis =
					( axisLen > 1e-4f ) ? ( axis / axisLen ) : simd_float3{ 1.0f, 0.0f, 0.0f };
				g.posRadiusCm = simd_make_float4( l.positionCm, l.influenceRadiusCm );
				g.tangentHalfW = simd_make_float4( l.tubeEndBCm, l.radiusCm );
				g.bitangentHalfH = simd_make_float4( uAxis, 0.5f * axisLen );
			} else if ( shape == kAreaShapeDisk ) {
				g.posRadiusCm = simd_make_float4( l.positionCm, l.influenceRadiusCm );
				g.tangentHalfW = simd_make_float4( t, l.radiusCm );
				g.bitangentHalfH = simd_make_float4( b, l.radiusCm );
			} else if ( ( gpuFlags & kAreaFlagSpotCone ) != 0u ) {
				const float innerDeg = std::clamp( l.innerConeDeg, 0.5f, 89.0f );
				const float outerDeg = std::clamp( std::max( l.outerConeDeg, innerDeg + 0.5f ), 1.0f, 89.5f );
				const float cosInner = std::cos( innerDeg * ( kAreaPi / 180.0f ) );
				const float cosOuter = std::cos( outerDeg * ( kAreaPi / 180.0f ) );
				g.posRadiusCm = simd_make_float4( l.positionCm, l.influenceRadiusCm );
				g.tangentHalfW = simd_make_float4( t, cosInner );
				g.bitangentHalfH = simd_make_float4( b, cosOuter );
			} else {
				g.posRadiusCm = simd_make_float4( l.positionCm, l.influenceRadiusCm );
				g.tangentHalfW = simd_make_float4( t, 0.5f * l.widthCm );
				g.bitangentHalfH = simd_make_float4( b, 0.5f * l.heightCm );
			}

			g.normalPeak = simd_make_float4( fwd, peakStrength );
			g.colorScale = simd_make_float4( col, scaleSign );
			g.barnDoorsRad = l.barnDoorsRad;
			g.meta = simd_make_uint4(
				( shape & 0xFFu ) | ( gpuFlags << 8u ),
				( uint32_t( l.iesSlice ) & 0xFFFFu ) | ( ( uint32_t( l.goboSlice ) & 0xFFFFu ) << 16u ),
				( polyOff & 0xFFFFFFu ) | ( ( polyCnt & 0xFFu ) << 24u ),
				( uint32_t( l.emitterTexSlice ) & 0xFFFFu ) | ( ( uint32_t( l.flicker ) & 0xFFu ) << 16u ) );
			const uint64_t mask = cfg_.enableLightLinking ? l.channelMask : kLightChannelAll;
			g.channelMaskLo = static_cast<uint32_t>( mask & 0xFFFFFFFFull );
			g.channelMaskHi = static_cast<uint32_t>( mask >> 32u );
			g.goboTanHalfFov = std::tan( 0.5f * l.goboFovDeg * ( kAreaPi / 180.0f ) );
			g.flickerSeed = l.flickerSeed;
			outLights.push_back( g );
		}
	}

	// Bridge 2: Export dynamic emitters cleanly to ReSTIR DI/GI (32-byte RestirLight)
	void exportToRestirLights( std::vector<RestirLight>& out ) const {
		out.clear();
		out.reserve( lights_.size() );
		for ( const auto& l : lights_ ) {
			if ( ( l.flags & kStudioFlagEnabled ) == 0u || l.type == StudioLightType::Directional ||
				 l.type == StudioLightType::NegativeFillFlag ) {
				continue;
			}
			const bool isArea =
				( l.type == StudioLightType::RectArea || l.type == StudioLightType::DiskArea ||
				  l.type == StudioLightType::TubeArea || l.type == StudioLightType::PolygonArea ||
				  l.type == StudioLightType::BounceCard || l.type == StudioLightType::SkyPortal );
			const simd_float3 col =
				( l.type == StudioLightType::BounceCard ) ? l.reflectanceRgb : l.resolvedLinearColor();
			const float maxC = std::max( { col.x, col.y, col.z, 1e-4f } );
			const simd_float3 normCol = col / maxC;
			const float cd = l.resolvedPhotometricStrength( false ) * maxC;

			uint32_t rType = kRestirLightPoint;
			if ( l.type == StudioLightType::Spot || l.type == StudioLightType::IesGoboFixture ) {
				rType = kRestirLightSpot;
			} else if ( isArea || l.type == StudioLightType::EmissiveMesh ) {
				rType = kRestirLightEmissive;
			}

			RestirLight rl{};
			rl.posRadiusCm = simd_make_float4( l.positionCm, l.influenceRadiusCm );
			rl.colorRgba8 = restirPackRgba8( normCol.x, normCol.y, normCol.z, rType );
			rl.intensity = std::max( cd, 0.0f );
			const float cosOuter = std::cos( l.outerConeDeg * ( kAreaPi / 180.0f ) );
			const uint32_t cosPacked =
				static_cast<uint32_t>( std::clamp( cosOuter * 0.5f + 0.5f, 0.0f, 1.0f ) * 65535.0f + 0.5f );
			rl.dirConePacked =
				( restirPackOct16( light_studio_detail::safeNormalize3( l.direction ) ) & 0xFFFFu ) |
				( cosPacked << 16u );
			rl.samplingPower = std::max( restirLuminance( normCol ) * rl.intensity, 1e-6f );
			out.push_back( rl );
		}
	}

	// Bridge 3: Export emissive area/tube/mesh lights cleanly to Radiance Cascades (64-byte RcPrimitive)
	void exportToRadiancePrimitives( std::vector<RcPrimitive>& out ) const {
		out.clear();
		out.reserve( lights_.size() );
		for ( const auto& l : lights_ ) {
			if ( ( l.flags & kStudioFlagEnabled ) == 0u || l.type == StudioLightType::Directional ||
				 l.type == StudioLightType::NegativeFillFlag ) {
				continue;
			}
			const simd_float3 col =
				( l.type == StudioLightType::BounceCard ) ? l.reflectanceRgb : l.resolvedLinearColor();
			const float nits = l.resolvedPhotometricStrength( true );
			RcPrimitive p{};
			if ( l.type == StudioLightType::TubeArea ) {
				p.centerRadius = simd_make_float4( l.positionCm, l.radiusCm );
				p.halfExtentType = simd_make_float4( l.tubeEndBCm, float( kRcPrimCapsule ) );
			} else if ( l.type == StudioLightType::DiskArea || l.type == StudioLightType::Point ) {
				p.centerRadius = simd_make_float4( l.positionCm, std::max( l.radiusCm, 8.0f ) );
				p.halfExtentType =
					simd_make_float4( l.radiusCm, l.radiusCm, l.radiusCm, float( kRcPrimSphere ) );
			} else {
				p.centerRadius = simd_make_float4( l.positionCm, 0.0f );
				p.halfExtentType =
					simd_make_float4( 0.5f * l.widthCm, 0.5f * l.heightCm, 4.0f, float( kRcPrimBox ) );
			}
			p.albedoFlags = simd_make_float4( 0.0f, 0.0f, 0.0f, float( kRcFlagEmissive | kRcFlagDynamic ) );
			p.emissiveRough = simd_make_float4( col * nits, 1.0f );
			out.push_back( p );
		}
	}

	// Bridge 4: Export dynamic local lights cleanly to ClusteredPBR (64-byte ClusterLight)
	void exportToClusterLights( std::vector<engine::render::pbr::ClusterLight>& out ) const {
		out.clear();
		out.reserve( lights_.size() );
		for ( const auto& l : lights_ ) {
			if ( ( l.flags & kStudioFlagEnabled ) == 0u || l.type == StudioLightType::Directional ||
				 l.type == StudioLightType::NegativeFillFlag ) {
				continue;
			}
			engine::render::pbr::ClusterLight cl{};
			const float radius = ( l.influenceRadiusCm > 0.0f ) ? l.influenceRadiusCm : 1200.0f;
			cl.posRadiusCm = simd_make_float4( l.positionCm, radius );
			const simd_float3 col =
				( l.type == StudioLightType::BounceCard ) ? l.reflectanceRgb : l.resolvedLinearColor();
			const float cd = l.resolvedPhotometricStrength( false );
			cl.colorIntensity = simd_make_float4( col, cd );
			const float cosOuter = std::cos( l.outerConeDeg * ( kAreaPi / 180.0f ) );
			const float cosInner = std::cos( l.innerConeDeg * ( kAreaPi / 180.0f ) );
			cl.dirCosOuter = simd_make_float4( light_studio_detail::safeNormalize3( l.direction ), cosOuter );

			uint32_t cType = engine::render::pbr::kClusterLightPoint;
			float sphereRad = 0.0f;
			if ( l.type == StudioLightType::Spot || l.type == StudioLightType::IesGoboFixture ) {
				cType = engine::render::pbr::kClusterLightSpot;
			} else if ( l.type != StudioLightType::Point ) {
				cType = engine::render::pbr::kClusterLightAreaSphere;
				sphereRad = std::max( l.radiusCm, 0.25f * ( l.widthCm + l.heightCm ) );
			}
			cl.spotAreaParams =
				simd_make_float4( cosInner, sphereRad, float( cType ),
								  ( ( l.flags & kStudioFlagCastShadows ) != 0u ) ? 1.0f : 0.0f );
			out.push_back( cl );
		}
	}

private:
	LightBuilder makeBuilder( std::string name, StudioLightType type ) {
		StudioLightDesc d{};
		d.name = std::move( name );
		d.type = type;
		return LightBuilder( *this, std::move( d ) );
	}

	LightStudioConfig cfg_{};
	SkyAtmosphereState sky_{};
	LightingPreset activePreset_ = LightingPreset::Studio3PointLookdev;
	float exposureEv100_ = 12.0f;
	float ambientNits_ = 1.5f;
	std::vector<StudioLightDesc> lights_{};
};

inline StudioLightHandle LightBuilder::commit() {
	return studio_.addDescriptor( std::move( desc_ ) );
}

} // namespace engine::render::lighting
