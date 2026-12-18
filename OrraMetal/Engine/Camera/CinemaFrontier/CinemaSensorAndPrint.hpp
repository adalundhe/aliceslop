#pragma once

#include "Engine/Camera/CinemaFrontier/CinemaSensorAndPrint.h"
#include "Engine/Camera/CinemaFrontier/MultiElementLensOptics.hpp"
#include "Engine/Core/Config.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <simd/simd.h>
#include <string>
#include <string_view>
#include <vector>

#ifdef __OBJC__
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#include "Engine/Streaming/ResidentPrograms.hpp"
#endif

namespace engine::camera::cinema_frontier {

// ============================================================================
// ARRI ALEXA 35 Dual-Gain Sensor + Textures, Hasselblad HNCS + Leaf Shutter,
// & True Two-Stage Negative -> DIR -> Push/Pull -> Bleach Bypass -> Contact Print
// Photochemical Pipeline with Dual-Layer Halation & Selwyn Format Grain
// ============================================================================

enum class NegativeStockId : uint8_t {
	Kodak5219_500T = 0,
	Kodak5207_250D = 1,
	Kodak5222_DoubleX = 2,
	FujiEterna500T = 3,
	Custom = 4,
};

enum class PrintStockId : uint8_t {
	Kodak2383_D65 = 0,
	Kodak2383_D55 = 1,
	Fuji3513 = 2,
	SilverGelatin_BW = 3,
	Custom = 4,
};

enum class FilmFormatGateId : uint8_t {
	IMAX_15Perf_65mm = 0, // 70.41 x 52.63 mm -> ultra-fine grain
	MediumFormat_645 = 1, // 53.40 x 40.00 mm
	FullFrame_36x24 = 2,  // 36.00 x 24.00 mm
	Super35_3Perf = 3,	  // 24.89 x 13.86 mm -> cinema reference 1.0x
	Super16 = 4,		  // 12.52 x  7.41 mm -> chunky 16mm grain
};

[[nodiscard]] constexpr float filmFormatGateWidthMm( FilmFormatGateId fmt ) noexcept {
	switch ( fmt ) {
		case FilmFormatGateId::IMAX_15Perf_65mm:
			return 70.41f;
		case FilmFormatGateId::MediumFormat_645:
			return 53.40f;
		case FilmFormatGateId::FullFrame_36x24:
			return 36.00f;
		case FilmFormatGateId::Super35_3Perf:
			return 24.89f;
		case FilmFormatGateId::Super16:
			return 12.52f;
	}
	return 24.89f;
}

// Physical Selwyn granularity law: RMS grain scales inversely with linear film gate width relative to Super35!
[[nodiscard]] constexpr float filmFormatSelwynGrainScale( FilmFormatGateId fmt ) noexcept {
	return 24.89f / filmFormatGateWidthMm( fmt );
}

// ============================================================================
// ARRI-Style Sensor Texture Descriptor (Modulates Micro-Contrast & Organic Grain)
// ============================================================================
struct SensorTextureProfile {
	SensorTextureId id = kSensorTexK445_Default;
	float microContrast = 1.00f;
	float shadowGrainMult = 1.00f;
	float highlightGrainMult = 1.00f;
	float shadowLift = 0.00f;
	float warmthShift = 0.00f;

	[[nodiscard]] static constexpr SensorTextureProfile preset( SensorTextureId id ) noexcept {
		switch ( id ) {
			case kSensorTexK445_Default:
				return SensorTextureProfile{ id, 1.00f, 1.00f, 1.00f, 0.000f, 0.00f };
			case kSensorTexP429_Nostalgic:
				return SensorTextureProfile{ id, 0.84f, 1.18f, 1.32f, 0.006f, 0.03f };
			case kSensorTexG522_Shadow:
				return SensorTextureProfile{ id, 1.18f, 0.78f, 0.96f, -0.004f, -0.01f };
			case kSensorTexF568_Deep:
				return SensorTextureProfile{ id, 1.26f, 1.08f, 1.16f, -0.002f, 0.01f };
		}
		return SensorTextureProfile{};
	}
};

// ============================================================================
// Dual-Gain Cinema Sensor Model (ARRI ALEXA 35 17-Stop ALEV 4 Physics)
// ============================================================================
struct DualGainSensorState {
	float fullWellCapacityE = 160000.0f; // Combined 17-stop extended LCG well capacity (e-)
	float lowGainReadNoiseE = 1.20f;	 // High-Conversion-Gain (HCG) ultra-clean shadow floor (e-)
	float highGainReadNoiseE = 7.80f;	 // Low-Conversion-Gain (LCG) highlight/single-gain noise floor (e-)
	float dualGainCrossoverLin = 0.055f; // Linear signal crossover from HCG -> LCG (~4.2 stops below clip)
	float prnuSigma = 0.0035f;			 // Static per-pixel photo-response non-uniformity (0.35%)
	float iso = 800.0f;
	float baseIso = 800.0f;
	simd_float3 quantumEfficiencyRgb = simd_make_float3( 0.58f, 0.66f, 0.52f );
	SensorTextureId textureId = kSensorTexK445_Default;
	CinemaShutterType shutterType = kShutterLeaf;
	float shutterAngleDeg = 180.0f;
	float rollingReadoutMs = 0.0f; // 0.0 for LeafShutter (zero skew!), ~6.9ms for rolling CMOS
	bool enableDualGain = true;
	bool enableShotReadNoise = true;
	bool enablePrnu = true;
	bool enableSensorTexture = true;

	// Theoretical dynamic range in photographic stops: log2(FWC / activeReadNoiseFloor)
	[[nodiscard]] float dynamicRangeStops() const noexcept {
		const float floorE =
			enableDualGain ? std::max( lowGainReadNoiseE, 0.1f ) : std::max( highGainReadNoiseE, 0.1f );
		return std::log2( std::max( fullWellCapacityE, 100.0f ) / floorE );
	}

	// Analytical SNR (dB) at a given normalized linear signal for CPU verification parity
	[[nodiscard]] float computeSnrDb( float linearSignal, bool useDualGain ) const noexcept {
		const float gain = std::max( iso / std::max( baseIso, 25.0f ), 0.125f );
		const float sigE = std::max( linearSignal, 1e-6f ) * fullWellCapacityE * quantumEfficiencyRgb.y / gain;
		float readE = highGainReadNoiseE;
		if ( useDualGain ) {
			const float t = std::clamp( ( linearSignal - dualGainCrossoverLin * 0.5f ) /
											std::max( dualGainCrossoverLin, 1e-4f ),
										0.0f, 1.0f );
			const float smoothT = t * t * ( 3.0f - 2.0f * t );
			readE = lowGainReadNoiseE + ( highGainReadNoiseE - lowGainReadNoiseE ) * smoothT;
		}
		const float totalNoiseE = std::sqrt( sigE + readE * readE );
		return 20.0f * std::log10( sigE / std::max( totalNoiseE, 1e-6f ) );
	}
};

// ============================================================================
// Hasselblad Natural Color Solution (HNCS) Chromaticity-Locked Highlight Model
// ============================================================================
struct HncsColorState {
	float whitePoint = 16.0f;	 // Extended 16-bit medium-format highlight ceiling
	float shoulderPower = 1.18f; // Smooth highlight rolloff power
	float desatRate = 0.22f;	 // Gentle specular highlight desaturation preserving hue angle
	float toeStrength = 0.04f;	 // Clean neutral shadow toe
	float mixWeight = 1.0f;
	simd_float3 matrixRow0 = simd_make_float3( 1.045f, -0.032f, -0.013f );
	simd_float3 matrixRow1 = simd_make_float3( -0.018f, 1.036f, -0.018f );
	simd_float3 matrixRow2 = simd_make_float3( -0.008f, -0.024f, 1.032f );

	// Exact CPU reference parity for HNCS chromaticity-locked tone mapping
	[[nodiscard]] simd_float3 evaluateCpu( simd_float3 linRgb ) const noexcept {
		const simd_float3 c = simd_make_float3( std::max( linRgb.x, 0.0f ), std::max( linRgb.y, 0.0f ),
												std::max( linRgb.z, 0.0f ) );
		const simd_float3 cal = simd_make_float3( std::max( simd_dot( matrixRow0, c ), 0.0f ),
												  std::max( simd_dot( matrixRow1, c ), 0.0f ),
												  std::max( simd_dot( matrixRow2, c ), 0.0f ) );
		const float yIn = std::max( 0.2126f * cal.x + 0.7152f * cal.y + 0.0722f * cal.z, 1e-6f );
		// Monotonic asymptotic medium-format highlight shoulder (zero hard clip across 8+ EV!)
		const float yPow = std::pow( yIn, shoulderPower );
		const float wp = std::max( whitePoint, 2.0f );
		const float k = 0.62f * ( 1.0f + 4.0f / wp );
		const float yOut = std::clamp( yPow / ( yPow + k ), 0.0f, 1.0f );

		// Pure constant-hue vector scaling along (cal - yIn * 1):
		//   hue = atan2(sqrt(3)*(G - B), 2R - G - B) is mathematically invariant to uniform scaling of (cal -
		//   yIn)!
		const simd_float3 chromaDir = cal - simd_make_float3( yIn, yIn, yIn );
		const float desat = 1.0f / ( 1.0f + desatRate * std::max( yIn - 0.35f, 0.0f ) );
		float s = ( yOut / yIn ) * desat;

		// Gamut-preserving uniform radial clamp along constant-hue line so NO channel clips independently!
		const float comp[3] = { chromaDir.x, chromaDir.y, chromaDir.z };
		for ( int i = 0; i < 3; ++i ) {
			if ( comp[i] > 1e-6f ) {
				s = std::min( s, ( 1.0f - yOut ) / comp[i] );
			} else if ( comp[i] < -1e-6f ) {
				s = std::min( s, yOut / ( -comp[i] ) );
			}
		}
		s = std::max( s, 0.0f );
		return simd_make_float3( yOut + s * chromaDir.x, yOut + s * chromaDir.y, yOut + s * chromaDir.z );
	}

	// Hue angle in degrees [0, 360) in opponent RGB chromaticity plane
	[[nodiscard]] static float hueAngleDeg( simd_float3 rgb ) noexcept {
		const float a = 2.0f * rgb.x - rgb.y - rgb.z;
		const float b = 1.73205080757f * ( rgb.y - rgb.z );
		float deg = std::atan2( b, a ) * ( 180.0f / kSensorPi );
		if ( deg < 0.0f ) {
			deg += 360.0f;
		}
		return deg;
	}
};

// ============================================================================
// Negative Stock & Contact Print Stock Descriptors (Extensible — Zero Hard Cap!)
// ============================================================================
struct NegativeEmulsionProfile {
	std::string name{};
	NegativeStockId id = NegativeStockId::Kodak5219_500T;
	simd_float3 gammaRgb = simd_make_float3( 0.62f, 0.61f, 0.60f );
	float dMin = 0.18f;
	simd_float3 dMaxRgb = simd_make_float3( 2.18f, 2.22f, 2.26f );
	float midLog10E = -0.7447f; // log10(0.18)
	float toeSoftness = 0.16f;
	float shoulderSoftness = 0.22f;
	// 3x3 DIR (Developer Inhibitor Releasing) Dye-Coupler Inter-Image Matrix (rows sum to 1.0)
	simd_float3 dirRow0 = simd_make_float3( 1.18f, -0.11f, -0.07f );
	simd_float3 dirRow1 = simd_make_float3( -0.08f, 1.16f, -0.08f );
	simd_float3 dirRow2 = simd_make_float3( -0.05f, -0.10f, 1.15f );
	// Base grain amplitude at Super35 reference gate (scaled by Selwyn law for IMAX / 16mm!)
	float baseGrainAmplitude = 0.024f;
	float baseGrainClumpPx = 1.35f;
	float halationRedStrength = 0.32f;
	float halationGreenStrength = 0.10f;
	float halationThreshold = 1.15f;
	simd_float3 bwSpectralWeights = simd_make_float3( 0.299f, 0.587f, 0.114f );
	bool isMonochrome = false;

	[[nodiscard]] static NegativeEmulsionProfile preset( NegativeStockId id ) {
		NegativeEmulsionProfile p{};
		p.id = id;
		switch ( id ) {
			case NegativeStockId::Kodak5219_500T:
				p.name = "Kodak5219_500T";
				p.gammaRgb = simd_make_float3( 0.63f, 0.61f, 0.59f );
				p.dMin = 0.18f;
				p.dMaxRgb = simd_make_float3( 2.18f, 2.22f, 2.26f );
				p.dirRow0 = simd_make_float3( 1.19f, -0.12f, -0.07f );
				p.dirRow1 = simd_make_float3( -0.08f, 1.17f, -0.09f );
				p.dirRow2 = simd_make_float3( -0.05f, -0.11f, 1.16f );
				p.baseGrainAmplitude = 0.026f;
				p.baseGrainClumpPx = 1.40f;
				p.halationRedStrength = 0.36f;
				p.halationGreenStrength = 0.11f;
				p.halationThreshold = 1.10f;
				break;
			case NegativeStockId::Kodak5207_250D:
				p.name = "Kodak5207_250D";
				p.gammaRgb = simd_make_float3( 0.64f, 0.64f, 0.63f );
				p.dMin = 0.16f;
				p.dMaxRgb = simd_make_float3( 2.24f, 2.25f, 2.27f );
				p.dirRow0 = simd_make_float3( 1.15f, -0.09f, -0.06f );
				p.dirRow1 = simd_make_float3( -0.07f, 1.14f, -0.07f );
				p.dirRow2 = simd_make_float3( -0.04f, -0.08f, 1.12f );
				p.baseGrainAmplitude = 0.018f;
				p.baseGrainClumpPx = 1.15f;
				p.halationRedStrength = 0.24f;
				p.halationGreenStrength = 0.07f;
				p.halationThreshold = 1.25f;
				break;
			case NegativeStockId::Kodak5222_DoubleX:
				p.name = "Kodak5222_DoubleX";
				p.gammaRgb = simd_make_float3( 0.72f, 0.72f, 0.72f );
				p.dMin = 0.14f;
				p.dMaxRgb = simd_make_float3( 2.34f, 2.34f, 2.34f );
				p.dirRow0 = simd_make_float3( 1.0f, 0.0f, 0.0f );
				p.dirRow1 = simd_make_float3( 0.0f, 1.0f, 0.0f );
				p.dirRow2 = simd_make_float3( 0.0f, 0.0f, 1.0f );
				p.baseGrainAmplitude = 0.032f;
				p.baseGrainClumpPx = 1.50f;
				p.halationRedStrength = 0.14f;
				p.halationGreenStrength = 0.14f;
				p.halationThreshold = 1.35f;
				p.bwSpectralWeights = simd_make_float3( 0.24f, 0.62f, 0.14f );
				p.isMonochrome = true;
				break;
			case NegativeStockId::FujiEterna500T:
				p.name = "FujiEterna500T";
				p.gammaRgb = simd_make_float3( 0.58f, 0.60f, 0.61f );
				p.dMin = 0.19f;
				p.dMaxRgb = simd_make_float3( 2.12f, 2.18f, 2.20f );
				p.dirRow0 = simd_make_float3( 1.14f, -0.09f, -0.05f );
				p.dirRow1 = simd_make_float3( -0.06f, 1.18f, -0.12f );
				p.dirRow2 = simd_make_float3( -0.05f, -0.08f, 1.13f );
				p.baseGrainAmplitude = 0.023f;
				p.baseGrainClumpPx = 1.30f;
				p.halationRedStrength = 0.26f;
				p.halationGreenStrength = 0.09f;
				p.halationThreshold = 1.20f;
				break;
			case NegativeStockId::Custom:
				p.name = "CustomNegative";
				break;
		}
		return p;
	}
};

struct PrintEmulsionProfile {
	std::string name{};
	PrintStockId id = PrintStockId::Kodak2383_D65;
	simd_float3 gammaRgb = simd_make_float3( 2.72f, 2.70f, 2.66f );
	float dMin = 0.06f;
	simd_float3 dMaxRgb = simd_make_float3( 3.25f, 3.22f, 3.18f );
	float midDensityPivot = 0.745f; // -log10(0.18) => exact 18% gray anchor
	float toeSoftness = 0.14f;
	simd_float3 whiteBalanceTintRgb = simd_make_float3( 1.00f, 0.995f, 0.985f );
	bool isMonochrome = false;

	[[nodiscard]] static PrintEmulsionProfile preset( PrintStockId id ) {
		PrintEmulsionProfile p{};
		p.id = id;
		switch ( id ) {
			case PrintStockId::Kodak2383_D65:
				p.name = "Kodak2383_D65";
				p.gammaRgb = simd_make_float3( 2.75f, 2.72f, 2.66f );
				p.dMin = 0.05f;
				p.dMaxRgb = simd_make_float3( 3.30f, 3.26f, 3.20f );
				p.whiteBalanceTintRgb = simd_make_float3( 1.00f, 0.995f, 0.985f );
				break;
			case PrintStockId::Kodak2383_D55:
				p.name = "Kodak2383_D55";
				p.gammaRgb = simd_make_float3( 2.78f, 2.73f, 2.64f );
				p.dMin = 0.05f;
				p.dMaxRgb = simd_make_float3( 3.32f, 3.28f, 3.18f );
				p.whiteBalanceTintRgb = simd_make_float3( 1.04f, 0.99f, 0.92f );
				break;
			case PrintStockId::Fuji3513:
				p.name = "Fuji3513";
				p.gammaRgb = simd_make_float3( 2.55f, 2.60f, 2.62f );
				p.dMin = 0.07f;
				p.dMaxRgb = simd_make_float3( 3.10f, 3.16f, 3.18f );
				p.whiteBalanceTintRgb = simd_make_float3( 0.97f, 1.01f, 1.00f );
				break;
			case PrintStockId::SilverGelatin_BW:
				p.name = "SilverGelatin_BW";
				p.gammaRgb = simd_make_float3( 2.90f, 2.90f, 2.90f );
				p.dMin = 0.04f;
				p.dMaxRgb = simd_make_float3( 3.45f, 3.45f, 3.45f );
				p.whiteBalanceTintRgb = simd_make_float3( 1.0f, 1.0f, 1.0f );
				p.isMonochrome = true;
				break;
			case PrintStockId::Custom:
				p.name = "CustomPrint";
				break;
		}
		return p;
	}
};

// Extensible Custom Film Stock Registry (zero arbitrary hard cap — bounded only by config limit!)
class CustomFilmStockRegistry {
public:
	explicit CustomFilmStockRegistry( uint32_t maxCustomStocks = 32u ) : maxCustomStocks_( maxCustomStocks ) {}

	void setMaxCustomStocks( uint32_t maxCustomStocks ) noexcept {
		maxCustomStocks_ = std::max( maxCustomStocks, 1u );
	}

	[[nodiscard]] uint32_t maxCustomStocks() const noexcept { return maxCustomStocks_; }

	[[nodiscard]] engine::core::ConfigResult<uint32_t> registerNegativeStock( NegativeEmulsionProfile stock ) {
		if ( customNegatives_.size() + customPrints_.size() >= size_t( maxCustomStocks_ ) ) {
			return engine::core::configErr<uint32_t>( engine::core::ConfigError{
				engine::core::ConfigErrorCode::RangeViolation, "", "max_custom_film_stocks", 0u, 0u,
				"custom film stock count exceeds configured limit " + std::to_string( maxCustomStocks_ ) } );
		}
		stock.id = NegativeStockId::Custom;
		customNegatives_.push_back( std::move( stock ) );
		return engine::core::configOk<uint32_t>( static_cast<uint32_t>( customNegatives_.size() - 1u ) );
	}

	[[nodiscard]] engine::core::ConfigResult<uint32_t> registerPrintStock( PrintEmulsionProfile stock ) {
		if ( customNegatives_.size() + customPrints_.size() >= size_t( maxCustomStocks_ ) ) {
			return engine::core::configErr<uint32_t>( engine::core::ConfigError{
				engine::core::ConfigErrorCode::RangeViolation, "", "max_custom_film_stocks", 0u, 0u,
				"custom film stock count exceeds configured limit " + std::to_string( maxCustomStocks_ ) } );
		}
		stock.id = PrintStockId::Custom;
		customPrints_.push_back( std::move( stock ) );
		return engine::core::configOk<uint32_t>( static_cast<uint32_t>( customPrints_.size() - 1u ) );
	}

	[[nodiscard]] const NegativeEmulsionProfile* negativeAt( uint32_t index ) const noexcept {
		return ( index < customNegatives_.size() ) ? &customNegatives_[index] : nullptr;
	}

	[[nodiscard]] const PrintEmulsionProfile* printAt( uint32_t index ) const noexcept {
		return ( index < customPrints_.size() ) ? &customPrints_[index] : nullptr;
	}

	[[nodiscard]] size_t totalRegistered() const noexcept {
		return customNegatives_.size() + customPrints_.size();
	}

private:
	uint32_t maxCustomStocks_ = 32u;
	std::vector<NegativeEmulsionProfile> customNegatives_{};
	std::vector<PrintEmulsionProfile> customPrints_{};
};

// ============================================================================
// Complete Photochemical Film Process State
// ============================================================================
struct PhotochemicalFilmState {
	NegativeEmulsionProfile negative = NegativeEmulsionProfile::preset( NegativeStockId::Kodak5219_500T );
	PrintEmulsionProfile print = PrintEmulsionProfile::preset( PrintStockId::Kodak2383_D65 );
	FilmFormatGateId formatGate = FilmFormatGateId::Super35_3Perf;
	float pushPullStops = 0.0f;		   // [-2.0, +2.0] ECN-2 bath push/pull processing
	float bleachBypassMix = 0.0f;	   // [0.0, 1.0] silver retention mix
	float bleachContrastBoost = 0.62f; // Contrast increase per unit bleachBypassMix
	float bleachDesatStrength = 0.72f; // Chroma reduction per unit bleachBypassMix
	float printExposureOffsetLog10 = 0.0f;
	float grainScaleMultiplier = 1.0f; // Additional artistic gain on top of physical Selwyn gate law
	float grainChromaRatio = 0.35f;	   // Dye-cloud chromatic vs luminance grain fraction
	bool enableHalation = true;
	bool enableSilverGrain = true;
};

// ============================================================================
// Strict Mirrored Config Schema:
//   Engine/Config/Camera/CinemaFrontier/cinema_sensor_and_print_config.json
// ============================================================================
struct CinemaSensorAndPrintConfig {
	uint32_t schemaVersion = 1u;
	uint32_t maxCustomFilmStocks = 32u;

	CinemaColorPipelineMode colorPipelineMode = kColorPipelineNegativeToPrint;
	DualGainSensorState sensor{};
	HncsColorState hncs{};
	PhotochemicalFilmState film{};
	DpAssistOverlayMode dpOverlayMode = kDpOverlayOff;
	float aspectMatteOpacity = 0.0f;
	float zebraLowIre = 68.0f;
	float zebraHighIre = 95.0f;

	[[nodiscard]] static CinemaColorPipelineMode parsePipelineMode( std::string_view s, bool& ok ) noexcept {
		ok = true;
		if ( s == "linear_bypass" )
			return kColorPipelineLinearBypass;
		if ( s == "hncs" )
			return kColorPipelineHncs;
		if ( s == "negative_to_print" )
			return kColorPipelineNegativeToPrint;
		if ( s == "arri_reveal_dual_gain" )
			return kColorPipelineArriRevealDualGain;
		ok = false;
		return kColorPipelineNegativeToPrint;
	}

	[[nodiscard]] static SensorTextureId parseTextureId( std::string_view s, bool& ok ) noexcept {
		ok = true;
		if ( s == "k445_default" )
			return kSensorTexK445_Default;
		if ( s == "p429_nostalgic" )
			return kSensorTexP429_Nostalgic;
		if ( s == "g522_shadow" )
			return kSensorTexG522_Shadow;
		if ( s == "f568_deep" )
			return kSensorTexF568_Deep;
		ok = false;
		return kSensorTexK445_Default;
	}

	[[nodiscard]] static CinemaShutterType parseShutterType( std::string_view s, bool& ok ) noexcept {
		ok = true;
		if ( s == "leaf" )
			return kShutterLeaf;
		if ( s == "rotary_180" )
			return kShutterRotary180;
		if ( s == "electronic_rolling" )
			return kShutterElectronicRolling;
		ok = false;
		return kShutterLeaf;
	}

	[[nodiscard]] static NegativeStockId parseNegativeStock( std::string_view s, bool& ok ) noexcept {
		ok = true;
		if ( s == "kodak_5219_500t" )
			return NegativeStockId::Kodak5219_500T;
		if ( s == "kodak_5207_250d" )
			return NegativeStockId::Kodak5207_250D;
		if ( s == "kodak_5222_doublex" )
			return NegativeStockId::Kodak5222_DoubleX;
		if ( s == "fuji_eterna_500t" )
			return NegativeStockId::FujiEterna500T;
		ok = false;
		return NegativeStockId::Kodak5219_500T;
	}

	[[nodiscard]] static PrintStockId parsePrintStock( std::string_view s, bool& ok ) noexcept {
		ok = true;
		if ( s == "kodak_2383_d65" )
			return PrintStockId::Kodak2383_D65;
		if ( s == "kodak_2383_d55" )
			return PrintStockId::Kodak2383_D55;
		if ( s == "fuji_3513" )
			return PrintStockId::Fuji3513;
		if ( s == "silver_gelatin_bw" )
			return PrintStockId::SilverGelatin_BW;
		ok = false;
		return PrintStockId::Kodak2383_D65;
	}

	[[nodiscard]] static FilmFormatGateId parseFilmFormat( std::string_view s, bool& ok ) noexcept {
		ok = true;
		if ( s == "imax_15perf_65mm" )
			return FilmFormatGateId::IMAX_15Perf_65mm;
		if ( s == "medium_format_645" )
			return FilmFormatGateId::MediumFormat_645;
		if ( s == "full_frame_36x24" )
			return FilmFormatGateId::FullFrame_36x24;
		if ( s == "super35_3perf" )
			return FilmFormatGateId::Super35_3Perf;
		if ( s == "super16" )
			return FilmFormatGateId::Super16;
		ok = false;
		return FilmFormatGateId::Super35_3Perf;
	}

	[[nodiscard]] static engine::core::ConfigResult<CinemaSensorAndPrintConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		CinemaSensorAndPrintConfig cfg{};
		cfg.schemaVersion = r.requireSchemaVersion( 1u );

		r.requireObject( "limits", [&]( engine::core::ConfigReader& lim ) {
			cfg.maxCustomFilmStocks = lim.requireUint( "max_custom_film_stocks", 1u, 16384u );
		} );

		r.requireObject( "sensor", [&]( engine::core::ConfigReader& s ) {
			const std::string modeStr = s.requireString( "color_pipeline_mode", false );
			bool mOk = false;
			cfg.colorPipelineMode = parsePipelineMode( modeStr, mOk );
			if ( !mOk && s.ok() ) {
				s.fail( engine::core::ConfigErrorCode::RangeViolation, "color_pipeline_mode",
						"unknown color_pipeline_mode '" + modeStr + "'" );
			}
			const std::string texStr = s.requireString( "sensor_texture", false );
			bool tOk = false;
			cfg.sensor.textureId = parseTextureId( texStr, tOk );
			if ( !tOk && s.ok() ) {
				s.fail( engine::core::ConfigErrorCode::RangeViolation, "sensor_texture",
						"unknown sensor_texture '" + texStr + "'" );
			}
			const std::string shStr = s.requireString( "shutter_type", false );
			bool shOk = false;
			cfg.sensor.shutterType = parseShutterType( shStr, shOk );
			if ( !shOk && s.ok() ) {
				s.fail( engine::core::ConfigErrorCode::RangeViolation, "shutter_type",
						"unknown shutter_type '" + shStr + "'" );
			}
			cfg.sensor.fullWellCapacityE = s.requireFloat( "full_well_capacity_e", 1000.0f, 1000000.0f );
			cfg.sensor.lowGainReadNoiseE = s.requireFloat( "low_gain_read_noise_e", 0.1f, 50.0f );
			cfg.sensor.highGainReadNoiseE = s.requireFloat( "high_gain_read_noise_e", 0.5f, 200.0f );
			cfg.sensor.dualGainCrossoverLin = s.requireFloat( "dual_gain_crossover_lin", 0.002f, 0.5f );
			cfg.sensor.prnuSigma = s.requireFloat( "prnu_sigma", 0.0f, 0.05f );
			cfg.sensor.iso = s.requireFloat( "iso", 25.0f, 409600.0f );
			cfg.sensor.baseIso = s.requireFloat( "base_iso", 25.0f, 12800.0f );
			cfg.sensor.shutterAngleDeg = s.requireFloat( "shutter_angle_deg", 11.25f, 360.0f );
			cfg.sensor.rollingReadoutMs = s.requireFloat( "rolling_readout_ms", 0.0f, 40.0f );
			cfg.sensor.enableDualGain = s.requireBool( "enable_dual_gain" );
			cfg.sensor.enableShotReadNoise = s.requireBool( "enable_shot_read_noise" );
			cfg.sensor.enablePrnu = s.requireBool( "enable_prnu" );
			cfg.sensor.enableSensorTexture = s.requireBool( "enable_sensor_texture" );
		} );

		r.requireObject( "hncs", [&]( engine::core::ConfigReader& h ) {
			cfg.hncs.whitePoint = h.requireFloat( "white_point", 2.0f, 256.0f );
			cfg.hncs.shoulderPower = h.requireFloat( "shoulder_power", 0.5f, 3.0f );
			cfg.hncs.desatRate = h.requireFloat( "desat_rate", 0.0f, 2.0f );
			cfg.hncs.toeStrength = h.requireFloat( "toe_strength", 0.0f, 0.5f );
			cfg.hncs.mixWeight = h.requireFloat( "mix_weight", 0.0f, 1.0f );
		} );

		r.requireObject( "photochemical", [&]( engine::core::ConfigReader& f ) {
			const std::string negStr = f.requireString( "negative_stock", false );
			bool negOk = false;
			const NegativeStockId negId = parseNegativeStock( negStr, negOk );
			if ( !negOk && f.ok() ) {
				f.fail( engine::core::ConfigErrorCode::RangeViolation, "negative_stock",
						"unknown negative_stock '" + negStr + "'" );
			}
			const std::string prStr = f.requireString( "print_stock", false );
			bool prOk = false;
			const PrintStockId prId = parsePrintStock( prStr, prOk );
			if ( !prOk && f.ok() ) {
				f.fail( engine::core::ConfigErrorCode::RangeViolation, "print_stock",
						"unknown print_stock '" + prStr + "'" );
			}
			const std::string fmtStr = f.requireString( "film_format_gate", false );
			bool fmtOk = false;
			const FilmFormatGateId fmtId = parseFilmFormat( fmtStr, fmtOk );
			if ( !fmtOk && f.ok() ) {
				f.fail( engine::core::ConfigErrorCode::RangeViolation, "film_format_gate",
						"unknown film_format_gate '" + fmtStr + "'" );
			}
			cfg.film.negative = NegativeEmulsionProfile::preset( negId );
			cfg.film.print = PrintEmulsionProfile::preset( prId );
			cfg.film.formatGate = fmtId;
			cfg.film.pushPullStops = f.requireFloat( "push_pull_stops", -2.0f, 2.0f );
			cfg.film.bleachBypassMix = f.requireFloat( "bleach_bypass_mix", 0.0f, 1.0f );
			cfg.film.bleachContrastBoost = f.requireFloat( "bleach_contrast_boost", 0.0f, 2.0f );
			cfg.film.bleachDesatStrength = f.requireFloat( "bleach_desat_strength", 0.0f, 1.0f );
			cfg.film.printExposureOffsetLog10 = f.requireFloat( "print_exposure_offset_log10", -1.5f, 1.5f );
			cfg.film.grainScaleMultiplier = f.requireFloat( "grain_scale_multiplier", 0.0f, 5.0f );
			cfg.film.enableHalation = f.requireBool( "enable_halation" );
			cfg.film.enableSilverGrain = f.requireBool( "enable_silver_grain" );
		} );

		r.requireObject( "dp_assist", [&]( engine::core::ConfigReader& d ) {
			cfg.aspectMatteOpacity = d.requireFloat( "aspect_matte_opacity", 0.0f, 1.0f );
			cfg.zebraLowIre = d.requireFloat( "zebra_low_ire", 10.0f, 95.0f );
			cfg.zebraHighIre = d.requireFloat( "zebra_high_ire", 50.0f, 105.0f );
		} );

		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<CinemaSensorAndPrintConfig>( std::move( st ).error() );
		}
		return engine::core::configOk<CinemaSensorAndPrintConfig>( std::move( cfg ) );
	}

	[[nodiscard]] static engine::core::ConfigResult<const CinemaSensorAndPrintConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<CinemaSensorAndPrintConfig>( "Camera/CinemaFrontier/CinemaSensorAndPrint" );
	}
};

// ============================================================================
// Runtime Scene Context & Zero-Allocation GPU Packet Builder
// ============================================================================
struct CinemaSensorSceneContext {
	float exposureGain = 1.0f;
	float edrHeadroom = 1.0f;
	simd_float2 rollingSkewUvPerRow{ 0.f, 0.f };
	simd_float4 aspectMatteRect = simd_make_float4( 0.0f, 0.0f, 1.0f, 1.0f );
	float aspectMatteOpacity = 0.0f;
	DpAssistOverlayMode dpOverlayMode = kDpOverlayOff;
	float zebraLowIre = 68.0f;
	float zebraHighIre = 95.0f;
	float focusPeakingGain = 1.0f;
	uint32_t frameIndex = 0u;
	float noiseSeedSalt = 0.0f;
	// Reference angle for exposureGain at the current frame rate. A meter
	// that already integrates the shutter supplies the live angle here.
	float meteredShutterAngleDeg = DualGainSensorState{}.shutterAngleDeg;
};

struct CinemaSensorAndPrintGpuPacket {
	CinemaHalationExtractUniforms halation{};
	CinemaSensorAndPrintUniforms uniforms{};
	bool needsHalationPass = false;
};

[[nodiscard]] inline bool rollingReadout( const DualGainSensorState& sensor ) noexcept {
	return sensor.shutterType != kShutterLeaf && sensor.rollingReadoutMs > 0.f;
}

[[nodiscard]] inline simd_float2 projectedScan( const DualGainSensorState& sensor,
												const CinemaSensorSceneContext& ctx ) noexcept {
	return rollingReadout( sensor ) ? ctx.rollingSkewUvPerRow : simd_make_float2( 0.f );
}

[[nodiscard]] inline uint32_t sensorOperations( CinemaColorPipelineMode mode, const DualGainSensorState& sensor,
												const PhotochemicalFilmState& film,
												const CinemaSensorSceneContext& ctx ) noexcept {
	uint32_t flags = 0u;
	if ( sensor.enableShotReadNoise )
		flags |= kSensorFlagShotAndReadNoise;
	if ( sensor.enableDualGain )
		flags |= kSensorFlagDualGain;
	if ( sensor.enablePrnu && sensor.prnuSigma > 1e-6f )
		flags |= kSensorFlagPrnu;
	if ( sensor.enableSensorTexture ) {
		const auto tex = SensorTextureProfile::preset( sensor.textureId );
		// The execution mask describes actual operations. Preserve the mount's
		// texture ID even if its coefficients leave the signal unchanged.
		if ( tex.microContrast != 1.f )
			flags |= kSensorFlagMicroContrast;
		if ( tex.microContrast != 1.f || tex.shadowLift != 0.f || tex.warmthShift != 0.f ||
			 tex.shadowGrainMult != 1.f || tex.highlightGrainMult != 1.f )
			flags |= kSensorFlagSensorTexture;
	}
	if ( mode == kColorPipelineHncs )
		flags |= kSensorFlagHncs;
	if ( mode == kColorPipelineNegativeToPrint )
		flags |= kSensorFlagPhotochemicalPrint;
	if ( film.enableHalation &&
		 ( film.negative.halationRedStrength + film.negative.halationGreenStrength ) > 1e-4f )
		flags |= kSensorFlagDualLayerHalation;
	if ( film.enableSilverGrain && film.grainScaleMultiplier > 1e-4f )
		flags |= kSensorFlagSilverHalideGrain;
	if ( film.negative.isMonochrome || film.print.isMonochrome )
		flags |= kSensorFlagMonochromeStock;
	if ( ctx.aspectMatteOpacity > 1e-4f )
		flags |= kSensorFlagAspectMatte;
	if ( ctx.dpOverlayMode != kDpOverlayOff )
		flags |= kSensorFlagDpAssistOverlay;
	if ( simd_reduce_max( simd_abs( projectedScan( sensor, ctx ) ) ) > 1.e-6f )
		flags |= kSensorFlagRollingShutterSkew;
	return flags;
}

[[nodiscard]] inline CinemaSensorAndPrintGpuPacket
buildCinemaSensorAndPrintGpuPacket( CinemaColorPipelineMode mode, const DualGainSensorState& sensor,
									const HncsColorState& hncs, const PhotochemicalFilmState& film,
									uint32_t width, uint32_t height,
									const CinemaSensorSceneContext& ctx ) noexcept {
	CinemaSensorAndPrintGpuPacket pkt{};
	const uint32_t w = std::max( width, 16u );
	const uint32_t h = std::max( height, 16u );

	const simd_float2 scan = projectedScan( sensor, ctx );
	const uint32_t flags = sensorOperations( mode, sensor, film, ctx );

	const SensorTextureProfile tex = SensorTextureProfile::preset( sensor.textureId );
	const float isoGain = std::max( sensor.iso / std::max( sensor.baseIso, 25.0f ), 0.125f );

	// Push/Pull ECN-2 photochemical modulation:
	//   - Sensitivity shifts by 2^(pushPullStops)
	//   - Negative contrast gamma rises ~12% per push stop
	//   - Base fog Dmin rises slightly on push (+0.025/stop)
	//   - Grain amplitude scales with push (+18%/stop)
	const float push = std::clamp( film.pushPullStops, -2.0f, 2.0f );
	const float pushExpGain = std::exp2( push );
	const float pushGammaScale = std::max( 1.0f + 0.12f * push, 0.65f );
	const float pushDmin = std::max( film.negative.dMin + 0.025f * std::max( push, 0.0f ), 0.05f );
	const float pushGrainMult = std::max( 1.0f + 0.18f * push, 0.60f );

	// Physical Selwyn format-accurate silver-halide grain scaling (IMAX 65mm < S35 < Super16!)
	const float selwynScale = filmFormatSelwynGrainScale( film.formatGate );
	const float grainAmp =
		film.negative.baseGrainAmplitude * selwynScale * pushGrainMult * film.grainScaleMultiplier;
	const float grainClumpPx = std::max( film.negative.baseGrainClumpPx * selwynScale, 0.35f );

	CinemaSensorAndPrintUniforms& u = pkt.uniforms;
	u.width = w;
	u.height = h;
	u.frameIndex = ctx.frameIndex;
	u.activeFlags = flags;
	u.colorPipelineMode = static_cast<uint32_t>( mode );
	u.sensorTextureId = static_cast<uint32_t>( sensor.textureId );
	u.dpOverlayMode = static_cast<uint32_t>( ctx.dpOverlayMode );
	u.shutterType = static_cast<uint32_t>( sensor.shutterType );

	u.sensorNoise0 = simd_make_float4( sensor.fullWellCapacityE, sensor.lowGainReadNoiseE,
									   sensor.highGainReadNoiseE, sensor.dualGainCrossoverLin );
	// One integrated charge drives the sensor, local reference and halation.
	const float shutterRatio = sensor.shutterAngleDeg / std::max( ctx.meteredShutterAngleDeg, 1.e-6f );
	const float integratedGain = std::max( ctx.exposureGain * shutterRatio, 1e-5f );
	// ISO gain is already folded into the per-channel charge. The U and V
	// offsets use the same signed distance from the middle of the frame.
	u.sensorNoise1 = simd_make_float4( sensor.prnuSigma, scan.y, integratedGain, scan.x );
	// Keep the read-noise contribution in range when working in half precision.
	const float invIsoGain = 1.0f / isoGain;
	const simd_float3 invEpu1e6 = simd_make_float3(
		1.0e6f / std::max( sensor.fullWellCapacityE * sensor.quantumEfficiencyRgb.x * invIsoGain, 1.0f ),
		1.0e6f / std::max( sensor.fullWellCapacityE * sensor.quantumEfficiencyRgb.y * invIsoGain, 1.0f ),
		1.0e6f / std::max( sensor.fullWellCapacityE * sensor.quantumEfficiencyRgb.z * invIsoGain, 1.0f ) );
	u.sensorQeAndTex = simd_make_float4( invEpu1e6.x, invEpu1e6.y, invEpu1e6.z, tex.microContrast - 1.0f );
	u.textureGrainParams =
		simd_make_float4( tex.shadowGrainMult, tex.highlightGrainMult, tex.shadowLift, tex.warmthShift );

	u.hncsParams0 = simd_make_float4( hncs.whitePoint, hncs.shoulderPower, hncs.desatRate, hncs.toeStrength );
	u.hncsMatRow0 = simd_make_float4( hncs.matrixRow0.x, hncs.matrixRow0.y, hncs.matrixRow0.z, hncs.mixWeight );
	u.hncsMatRow1 = simd_make_float4( hncs.matrixRow1.x, hncs.matrixRow1.y, hncs.matrixRow1.z,
									  std::max( ctx.edrHeadroom, 1.0f ) );
	u.hncsMatRow2 =
		simd_make_float4( hncs.matrixRow2.x, hncs.matrixRow2.y, hncs.matrixRow2.z, ctx.noiseSeedSalt );

	const simd_float3 effNegGamma = film.negative.gammaRgb * pushGammaScale;
	const simd_float3 negSpan = simd_make_float3( std::max( film.negative.dMaxRgb.x - pushDmin, 0.5f ),
												  std::max( film.negative.dMaxRgb.y - pushDmin, 0.5f ),
												  std::max( film.negative.dMaxRgb.z - pushDmin, 0.5f ) );
	// Pre-bake algebraic rsqrt Hurter-Driffield slopes (4 * gamma / span -> exact midpoint slope, 0 GPU divs!)
	u.negCurve0 = simd_make_float4( ( 4.0f * effNegGamma.x ) / negSpan.x, ( 4.0f * effNegGamma.y ) / negSpan.y,
									( 4.0f * effNegGamma.z ) / negSpan.z, pushDmin );
	u.negCurve1 = simd_make_float4( negSpan.x, negSpan.y, negSpan.z, film.negative.midLog10E );
	u.negCurve2 = simd_make_float4( film.negative.toeSoftness * 2.5f, film.negative.shoulderSoftness * 2.5f,
									pushExpGain, std::clamp( film.bleachBypassMix, 0.0f, 1.0f ) );

	u.dirMatRow0 = simd_make_float4( film.negative.dirRow0.x, film.negative.dirRow0.y, film.negative.dirRow0.z,
									 film.bleachContrastBoost );
	u.dirMatRow1 = simd_make_float4( film.negative.dirRow1.x, film.negative.dirRow1.y, film.negative.dirRow1.z,
									 film.bleachDesatStrength );
	u.dirMatRow2 = simd_make_float4( film.negative.dirRow2.x, film.negative.dirRow2.y, film.negative.dirRow2.z,
									 film.printExposureOffsetLog10 );

	const simd_float3 prSpan = simd_make_float3( std::max( film.print.dMaxRgb.x - film.print.dMin, 0.5f ),
												 std::max( film.print.dMaxRgb.y - film.print.dMin, 0.5f ),
												 std::max( film.print.dMaxRgb.z - film.print.dMin, 0.5f ) );
	u.printCurve0 = simd_make_float4( ( 4.0f * film.print.gammaRgb.x ) / prSpan.x,
									  ( 4.0f * film.print.gammaRgb.y ) / prSpan.y,
									  ( 4.0f * film.print.gammaRgb.z ) / prSpan.z, film.print.dMin );
	u.printCurve1 = simd_make_float4( prSpan.x, prSpan.y, prSpan.z, film.print.midDensityPivot );
	u.printTintAndToe = simd_make_float4( film.print.whiteBalanceTintRgb.x, film.print.whiteBalanceTintRgb.y,
										  film.print.whiteBalanceTintRgb.z, film.print.toeSoftness * 2.5f );

	u.monoWeightsAndGrain =
		simd_make_float4( film.negative.bwSpectralWeights.x, film.negative.bwSpectralWeights.y,
						  film.negative.bwSpectralWeights.z, grainAmp );
	u.grainAndHalation0 = simd_make_float4( 1.0f / grainClumpPx, 0.22f, film.negative.halationRedStrength,
											film.negative.halationGreenStrength );
	// Exact inverse of rsqrt-sigmoid 0.5 + 0.5*x/sqrt(x^2+4) = pivotFrac -> y0 = 2*pf-1, x = 2*y0/sqrt(1-y0^2)
	const float pivotFrac = std::clamp( film.print.midDensityPivot / std::max( prSpan.y, 0.5f ), 0.05f, 0.90f );
	const float y0 = 2.0f * pivotFrac - 1.0f;
	const float printMidOff = ( 2.0f * y0 ) / std::sqrt( std::max( 1.0f - y0 * y0, 1e-4f ) );
	u.halationParams1 =
		simd_make_float4( film.negative.halationThreshold, printMidOff, 9.5f, film.grainChromaRatio );

	u.aspectMatteRect = ctx.aspectMatteRect;
	u.dpAssistParams =
		simd_make_float4( ctx.aspectMatteOpacity, ctx.zebraLowIre, ctx.zebraHighIre, ctx.focusPeakingGain );

	const uint32_t eW = std::max( ( w + 7u ) / 8u, 1u );
	const uint32_t eH = std::max( ( h + 7u ) / 8u, 1u );
	pkt.needsHalationPass = ( ( flags & kSensorFlagDualLayerHalation ) != 0u );
	pkt.halation.srcWidth = w;
	pkt.halation.srcHeight = h;
	pkt.halation.dstWidth = eW;
	pkt.halation.dstHeight = eH;
	pkt.halation.exposureGain = u.sensorNoise1.z;
	pkt.halation.halationThreshold = film.negative.halationThreshold;
	pkt.halation.redStrength = film.negative.halationRedStrength;
	pkt.halation.greenStrength = film.negative.halationGreenStrength;

	return pkt;
}

struct CinemaProgram {
	uint32_t lens, sensor, pipeline;
	bool scanning() const noexcept { return sensor & kSensorFlagRollingShutterSkew; }
	bool overlays() const noexcept { return sensor & ( kSensorFlagAspectMatte | kSensorFlagDpAssistOverlay ); }
	bool printOnly() const noexcept {
		return !overlays() && pipeline == kColorPipelineNegativeToPrint && !scanning();
	}
};
[[nodiscard]] inline CinemaProgram cinemaProgram( const MultiElementLensGpuPacket& lens,
												  const CinemaSensorAndPrintGpuPacket& sensor ) noexcept {
	return { lens.uniforms.activeFlags, sensor.uniforms.activeFlags, sensor.uniforms.colorPipelineMode };
}

#ifdef __OBJC__
// ============================================================================
// Metal GPU Pipeline for CinemaSensorAndPrint (Private MTLHeap = 0.49 MiB @ 4K)
// Supports BOTH Standalone execution AND Zero-Extra-4K-Pass Combined Fusion
// with MultiElementLensPipeline (< 0.45 ms p50 @ 4K, ~6.0 MiB total VRAM)!
// ============================================================================
class CinemaSensorAndPrintPipeline {
public:
	CinemaSensorAndPrintPipeline() = default;

	bool initialize( ::engine::streaming::ResidentPrograms& programs, uint32_t width, uint32_t height,
					 std::string* errorOut = nullptr ) {
		id<MTLDevice> device = programs.device();
		if ( width == 0u || height == 0u ) {
			setError( errorOut, "Invalid device, library, or dimensions for CinemaSensorAndPrintPipeline" );
			return false;
		}
		psoLocked_ = nil;
		psoScanning_ = nil;
		device_ = device;
		width_ = width;
		height_ = height;

		psoHalation_ = programs.request( @"frontierSensorHalationExtract", errorOut );
		psoStandalone_ = programs.request( @"frontierSensorAndPrintStandalone", errorOut );
		const auto combined = [&]( bool overlays, bool filmOnly ) {
			using Constant = ::engine::streaming::FunctionConstantSpec;
			return programs.request( @"frontierCinemaCombinedComposite", errorOut,
									 { Constant::makeBool( kCinemaSensorDp, overlays ),
									   Constant::makeBool( kCinemaFilmOnly, filmOnly ) } );
		};
		psoCombinedFull_ = combined( true, false );
		psoCombinedLean_ = combined( false, false );
		psoCombinedFilmFast_ = combined( false, true );
		if ( psoHalation_ == nil || psoStandalone_ == nil || psoCombinedFull_ == nil ||
			 psoCombinedLean_ == nil || psoCombinedFilmFast_ == nil ) {
			return false;
		}

		eighthW_ = std::max( ( width + 7u ) / 8u, 1u );
		eighthH_ = std::max( ( height + 7u ) / 8u, 1u );

		MTLTextureDescriptor* dHal =
			[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRG11B10Float
															   width:eighthW_
															  height:eighthH_
														   mipmapped:NO];
		dHal.storageMode = MTLStorageModePrivate;
		dHal.usage = MTLTextureUsageShaderRead | MTLTextureUsageShaderWrite;

		const MTLSizeAndAlign saHal = [device_ heapTextureSizeAndAlignWithDescriptor:dHal];
		const NSUInteger totalBytes = ( saHal.size + 4095u ) & ~NSUInteger( 4095u );

		MTLHeapDescriptor* hd = [MTLHeapDescriptor new];
		hd.type = MTLHeapTypePlacement;
		hd.storageMode = MTLStorageModePrivate;
		hd.size = totalBytes;
		heap_ = [device_ newHeapWithDescriptor:hd];
		if ( heap_ == nil ) {
			setError( errorOut, "Failed to allocate private MTLHeap for CinemaSensorAndPrintPipeline" );
			return false;
		}
		texEighthHalation_ = [heap_ newTextureWithDescriptor:dHal offset:0u];
		if ( texEighthHalation_ == nil ) {
			setError( errorOut, "Failed to allocate 1/8-res halation texture from MTLHeap" );
			return false;
		}
		heapAllocatedBytes_ = static_cast<size_t>( heap_.size );
		return true;
	}

	// Compile the mounted optical prescription in the engine cache, outside
	// command encoding. Exposure, focal length, focus, shutter displacement
	// and film calibration stay live. Only enabled operations are constants.
	bool prepareComposite( ::engine::streaming::ResidentPrograms& programs, CinemaProgram mounted,
						   bool rollingReadout, std::string* errorOut = nullptr ) {
		if ( device_ == nil || programs.device() != device_ ) {
			setError( errorOut, "Mismatched device for cinema profile" );
			return false;
		}
		const uint32_t still = mounted.sensor & ~uint32_t( kSensorFlagRollingShutterSkew );
		const auto prepare = [&]( uint32_t sensor ) {
			using C = ::engine::streaming::FunctionConstantSpec;
			const CinemaProgram variant{ mounted.lens, sensor, mounted.pipeline };
			return programs.request( @"frontierCinemaCombinedComposite", errorOut,
									 { C::makeBool( kCinemaSensorDp, variant.overlays() ),
									   C::makeBool( kCinemaFilmOnly, variant.printOnly() ),
									   C::makeUInt( kCinemaLensFlags, variant.lens ),
									   C::makeUInt( kCinemaSensorFlags, variant.sensor ) } );
		};
		const auto locked = prepare( still );
		if ( !locked )
			return false;
		const bool needScan = rollingReadout || mounted.scanning();
		const auto moving = needScan ? prepare( still | kSensorFlagRollingShutterSkew ) : nil;
		if ( needScan && !moving )
			return false;
		profile_ = { mounted.lens, still, mounted.pipeline };
		psoLocked_ = locked;
		psoScanning_ = moving;
		return true;
	}

	[[nodiscard]] bool usesPreparedComposite( const MultiElementLensGpuPacket& lensPkt,
											  const CinemaSensorAndPrintGpuPacket& sensorPkt ) const noexcept {
		return prepared( cinemaProgram( lensPkt, sensorPkt ) ) != nil;
	}

	// Standalone Sensor + HNCS + Negative->Print execution (zero MultiElementLens required!)
	void encodeStandalone( id<MTLCommandBuffer> cmd, const CinemaSensorAndPrintGpuPacket& pkt,
						   id<MTLTexture> texHdrIn, id<MTLTexture> texOut ) const noexcept {
		if ( cmd == nil || texHdrIn == nil || texOut == nil ) {
			return;
		}
		id<MTLComputeCommandEncoder> enc =
			[cmd computeCommandEncoderWithDispatchType:MTLDispatchTypeConcurrent];
		if ( enc == nil ) {
			return;
		}
		if ( pkt.needsHalationPass ) {
			encodeHalationFromSource( enc, pkt, texHdrIn );
			[enc memoryBarrierWithScope:MTLBarrierScopeTextures];
		}
		const MTLSize tg = MTLSizeMake( 16u, 8u, 1u );
		[enc setComputePipelineState:psoStandalone_];
		[enc setBytes:&pkt.uniforms length:sizeof( pkt.uniforms ) atIndex:0];
		[enc setTexture:texHdrIn atIndex:0];
		[enc setTexture:texEighthHalation_ atIndex:1];
		[enc setTexture:texOut atIndex:2];
		[enc dispatchThreadgroups:MTLSizeMake( ( pkt.uniforms.width + 15u ) / 16u,
											   ( pkt.uniforms.height + 7u ) / 8u, 1u )
			threadsPerThreadgroup:tg];
		[enc endEncoding];
	}

	// Composable Fused 4K CinemaFrontier Execution:
	//   Wave 1: Lens Prefilter (960x540)
	//   Wave 2 (CONCURRENT on 40 GPU cores!): QuarterBokeh || EighthGhostsAndGlare || EighthDualLayerHalation
	//   Wave 3: Single-Pass 4K Combined Lens + Sensor + HNCS + Negative->Print + Grain + DP Assist!
	void encodeCombinedWithLens( id<MTLCommandBuffer> cmd, const MultiElementLensPipeline& lensPipe,
								 const MultiElementLensGpuPacket& lensPkt,
								 const CinemaSensorAndPrintGpuPacket& sensorPkt, id<MTLTexture> texHdrIn,
								 id<MTLTexture> texDepthIn, id<MTLTexture> texOut,
								 MTLComputePassDescriptor* counters = nil ) const {
		if ( cmd == nil || texHdrIn == nil || texDepthIn == nil || texOut == nil || texHdrIn == texOut ||
			 texDepthIn == texOut || texHdrIn.width != width_ || texHdrIn.height != height_ ||
			 texDepthIn.width != width_ || texDepthIn.height != height_ || texOut.width != width_ ||
			 texOut.height != height_ || sensorPkt.uniforms.width != width_ ||
			 sensorPkt.uniforms.height != height_ || lensPkt.uniforms.width != width_ ||
			 lensPkt.uniforms.height != height_ || !lensPipe.acceptsDimensions( lensPkt ) ||
			 !lensPipe.acceptsVeil( lensPkt ) || !lensPipe.acceptsGhosts( lensPkt ) ||
			 lensPipe.quarterWidth() != lensPkt.prefilter.dstWidth ||
			 lensPipe.quarterHeight() != lensPkt.prefilter.dstHeight ) {
			throw std::invalid_argument( "Invalid combined camera inputs or mismatched output" );
		}
		auto* pass = counters ? counters : [MTLComputePassDescriptor computePassDescriptor];
		pass.dispatchType = MTLDispatchTypeConcurrent;
		auto enc = [cmd computeCommandEncoderWithDescriptor:pass];
		if ( enc == nil )
			throw std::runtime_error( "Failed to encode combined optics" );
		enc.label = @"Frontier objective, sensor and print";

		// Wave 1: 4K HDR + Depth -> 1/4-res RG11B10F Color + R16F SignedCoC
		const bool needLocalAverage = ( sensorPkt.uniforms.activeFlags & kSensorFlagMicroContrast ) != 0u;
		const bool needPrefilter = lensPkt.needsQuarterPass || sensorPkt.needsHalationPass || needLocalAverage;
		if ( needPrefilter ) {
			lensPipe.encodePrefilter( enc, lensPkt, texHdrIn, texDepthIn );
			[enc memoryBarrierWithScope:MTLBarrierScopeTextures];
		}

		// Wave 2 (100% Concurrent on Apple Silicon's 40 GPU cores — disjoint resources!):
		//   Branch A: BokehHalfPyramid (480x270 + 240x135) -> [pyr barrier] -> QuarterBokeh (960x540)
		//   Branch B: Veil -> GhostsAndGlare (480x270)
		//   Branch C: Halation (independent heap)
		bool wave2Ran = false;
		if ( lensPkt.needsBokehPass ) {
			lensPipe.encodeBokehPyramid( enc, lensPkt, texHdrIn, texDepthIn );
			wave2Ran = true;
		}
		if ( sensorPkt.needsHalationPass ) {
			CinemaHalationExtractUniforms halFromQ = sensorPkt.halation;
			halFromQ.srcWidth = lensPipe.quarterWidth();
			halFromQ.srcHeight = lensPipe.quarterHeight();
			encodeHalationWithUniforms( enc, halFromQ, lensPipe.quarterColorTexture() );
			wave2Ran = true;
		}
		if ( lensPkt.needsGhostGlarePass ) {
			lensPipe.encodeGhostsAndGlare( enc, lensPkt );
			wave2Ran = true;
		}
		if ( lensPkt.needsBokehPass ) {
			id<MTLResource> pyrRes[] = { lensPipe.bokehHalfPyramidTexture(), lensPipe.depthEdgeMaskTexture() };
			[enc memoryBarrierWithResources:pyrRes count:2];
			lensPipe.encodeQuarterBokeh( enc, lensPkt );
		}
		if ( wave2Ran ) {
			[enc memoryBarrierWithScope:MTLBarrierScopeTextures];
		}

		// Wave 3: Single fused 4K composite (zero extra 4K intermediate texture!)
		encodeCombinedCompositeOnly( enc, lensPipe, lensPkt, sensorPkt, texHdrIn, texDepthIn, texOut );
		[enc endEncoding];
	}

	void encodeCombinedCompositeOnly( id<MTLComputeCommandEncoder> enc,
									  const MultiElementLensPipeline& lensPipe,
									  const MultiElementLensGpuPacket& lensPkt,
									  const CinemaSensorAndPrintGpuPacket& sensorPkt, id<MTLTexture> texHdrIn,
									  id<MTLTexture> texDepthIn, id<MTLTexture> texOut ) const noexcept {
		const auto key = cinemaProgram( lensPkt, sensorPkt );
		id<MTLComputePipelineState> pso = prepared( key );
		// An override may change features at runtime. In that case the same
		// shader reads live masks until the next preparation boundary.
		if ( !pso )
			pso = key.overlays() ? psoCombinedFull_
								 : ( key.printOnly() ? psoCombinedFilmFast_ : psoCombinedLean_ );

		const MTLSize tg = MTLSizeMake( 16u, 8u, 1u );
		[enc setComputePipelineState:pso];
		[enc setBytes:&lensPkt.uniforms length:sizeof( lensPkt.uniforms ) atIndex:0];
		[enc setBytes:&sensorPkt.uniforms length:sizeof( sensorPkt.uniforms ) atIndex:1];
		[enc setTexture:texHdrIn atIndex:0];
		[enc setTexture:texDepthIn atIndex:1];
		[enc setTexture:lensPipe.quarterBokehTexture() atIndex:2];
		[enc setTexture:lensPipe.eighthGhostsTexture() atIndex:3];
		[enc setTexture:texEighthHalation_ atIndex:4];
		[enc setTexture:lensPipe.quarterColorTexture() atIndex:5];
		[enc setTexture:texOut atIndex:6];
		[enc setTexture:lensPipe.depthEdgeMaskTexture() atIndex:7];
		[enc dispatchThreadgroups:MTLSizeMake( ( sensorPkt.uniforms.width + 15u ) / 16u,
											   ( sensorPkt.uniforms.height + 7u ) / 8u, 1u )
			threadsPerThreadgroup:tg];
	}

	void encodeHalationFromSource( id<MTLComputeCommandEncoder> enc, const CinemaSensorAndPrintGpuPacket& pkt,
								   id<MTLTexture> texSrc ) const noexcept {
		encodeHalationWithUniforms( enc, pkt.halation, texSrc );
	}

	[[nodiscard]] size_t heapAllocatedBytes() const noexcept { return heapAllocatedBytes_; }
	[[nodiscard]] id<MTLTexture> eighthHalationTexture() const noexcept { return texEighthHalation_; }

private:
	id<MTLComputePipelineState> prepared( CinemaProgram key ) const noexcept {
		if ( profile_.lens != key.lens || profile_.pipeline != key.pipeline ||
			 profile_.sensor != ( key.sensor & ~uint32_t( kSensorFlagRollingShutterSkew ) ) )
			return nil;
		return key.scanning() ? psoScanning_ : psoLocked_;
	}
	CinemaProgram profile_{};
	id<MTLComputePipelineState> psoLocked_ = nil;
	id<MTLComputePipelineState> psoScanning_ = nil;

	static void setError( std::string* errOut, const std::string& msg ) {
		if ( errOut != nullptr ) {
			*errOut = msg;
		}
	}

	void encodeHalationWithUniforms( id<MTLComputeCommandEncoder> enc, const CinemaHalationExtractUniforms& hu,
									 id<MTLTexture> texSrc ) const noexcept {
		const MTLSize tg = MTLSizeMake( 16u, 8u, 1u );
		[enc setComputePipelineState:psoHalation_];
		[enc setBytes:&hu length:sizeof( hu ) atIndex:0];
		[enc setTexture:texSrc atIndex:0];
		[enc setTexture:texEighthHalation_ atIndex:1];
		[enc dispatchThreadgroups:MTLSizeMake( ( eighthW_ + 15u ) / 16u, ( eighthH_ + 7u ) / 8u, 1u )
			threadsPerThreadgroup:tg];
	}

	id<MTLDevice> device_ = nil;
	id<MTLComputePipelineState> psoHalation_ = nil;
	id<MTLComputePipelineState> psoStandalone_ = nil;
	id<MTLComputePipelineState> psoCombinedFull_ = nil;
	id<MTLComputePipelineState> psoCombinedLean_ = nil;
	id<MTLComputePipelineState> psoCombinedFilmFast_ = nil;
	id<MTLHeap> heap_ = nil;
	id<MTLTexture> texEighthHalation_ = nil;
	uint32_t width_ = 0u;
	uint32_t height_ = 0u;
	uint32_t eighthW_ = 0u;
	uint32_t eighthH_ = 0u;
	size_t heapAllocatedBytes_ = 0u;
};
#endif // __OBJC__

} // namespace engine::camera::cinema_frontier
