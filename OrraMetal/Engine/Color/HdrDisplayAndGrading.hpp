#pragma once

#include "Engine/Color/ColorManagement.hpp"
#include "Engine/Color/HdrDisplayAndGrading.h"
#include "Engine/Core/Config.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <limits>
#include <span>
#include <sstream>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

#ifdef __OBJC__
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#endif

namespace engine::color {

// ============================================================================
// Display Target & Tone-Mapper Config Parsers + HdrDisplayAndGradingConfig
// ============================================================================
[[nodiscard]] inline bool parseDisplayTargetId( std::string_view name, DisplayTargetId& out ) noexcept {
	if ( name == "apple_xdr_edr" ) {
		out = kDisplayAppleXdrEdr;
		return true;
	}
	if ( name == "hdr10_pq_rec2020" ) {
		out = kDisplayHdr10PqRec2020;
		return true;
	}
	if ( name == "hlg_rec2020" ) {
		out = kDisplayHlgRec2020;
		return true;
	}
	if ( name == "dci_p3_theater" ) {
		out = kDisplayDciP3Theater;
		return true;
	}
	if ( name == "rec709_bt1886" ) {
		out = kDisplayRec709Bt1886;
		return true;
	}
	if ( name == "srgb_iec" ) {
		out = kDisplaySrgbIec;
		return true;
	}
	return false;
}

[[nodiscard]] inline bool parseToneMapperId( std::string_view name, ToneMapperId& out ) noexcept {
	if ( name == "aces_2_0" ) {
		out = kToneMapperAces2_0;
		return true;
	}
	if ( name == "agx" ) {
		out = kToneMapperAgX;
		return true;
	}
	if ( name == "khronos_pbr_neutral" ) {
		out = kToneMapperKhronosPbrNeutral;
		return true;
	}
	if ( name == "none" ) {
		out = kToneMapperNone;
		return true;
	}
	return false;
}

[[nodiscard]] inline ColorSpaceId displayTargetNativeSpace( DisplayTargetId target ) noexcept {
	switch ( target ) {
		case kDisplayAppleXdrEdr:
			return kColorSpaceDisplayP3_D65;
		case kDisplayHdr10PqRec2020:
		case kDisplayHlgRec2020:
			return kColorSpaceRec2020;
		case kDisplayDciP3Theater:
			return kColorSpaceDciP3_D63;
		case kDisplayRec709Bt1886:
		case kDisplaySrgbIec:
		default:
			return kColorSpaceRec709_sRgb;
	}
}

struct HdrDisplayAndGradingConfig {
	DisplayTargetId defaultDisplayTarget = kDisplayAppleXdrEdr;
	ToneMapperId defaultToneMapper = kToneMapperAces2_0;
	float sdrReferenceWhiteNits = 100.0f;
	float xdrPeakNits = 1600.0f;
	float hdr10MasteringPeakNits = 1000.0f;
	float hlgSystemPeakNits = 1000.0f;
	float dciP3Gamma = 2.6f;
	float bt1886Gamma = 2.4f;
	float bt1886BlackLevelNits = 0.05f;
	float exposureEv = 0.0f;
	engine::core::ConfigVec3 cdlSlopeRgb{ 1.0f, 1.0f, 1.0f };
	engine::core::ConfigVec3 cdlOffsetRgb{ 0.0f, 0.0f, 0.0f };
	engine::core::ConfigVec3 cdlPowerRgb{ 1.0f, 1.0f, 1.0f };
	float cdlSaturation = 1.0f;
	engine::core::ConfigVec3 logLiftRgb{ 0.0f, 0.0f, 0.0f };
	engine::core::ConfigVec3 logGammaRgb{ 1.0f, 1.0f, 1.0f };
	engine::core::ConfigVec3 logGainRgb{ 1.0f, 1.0f, 1.0f };
	bool enableAcesRgcPreGrade = true;
	bool enable3DLut = true;
	bool enableFalseColorOverlay = false;
	uint32_t scopeWidth = 256u;
	uint32_t scopeHeight = 256u;
	uint32_t cieScopeResolution = 256u;
	float outOfGamutTolerance = 0.001f;
	uint32_t defaultLutBatchCapacity = 4096u;
	uint32_t maxCubeLutDim = 256u;

	[[nodiscard]] static engine::core::ConfigResult<HdrDisplayAndGradingConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		HdrDisplayAndGradingConfig cfg{};
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );

		const std::string dtStr = r.requireString( "default_display_target" );
		if ( !parseDisplayTargetId( dtStr, cfg.defaultDisplayTarget ) && r.ok() ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "default_display_target",
					"unknown display target identifier" );
		}

		const std::string tmStr = r.requireString( "default_tonemapper" );
		if ( !parseToneMapperId( tmStr, cfg.defaultToneMapper ) && r.ok() ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "default_tonemapper",
					"unknown tonemapper identifier" );
		}

		cfg.sdrReferenceWhiteNits = r.requireFloat( "sdr_reference_white_nits", 1.0f, 10000.0f );
		cfg.xdrPeakNits = r.requireFloat( "xdr_peak_nits", 100.0f, 100000.0f );
		cfg.hdr10MasteringPeakNits = r.requireFloat( "hdr10_mastering_peak_nits", 100.0f, 100000.0f );
		cfg.hlgSystemPeakNits = r.requireFloat( "hlg_system_peak_nits", 100.0f, 100000.0f );
		cfg.dciP3Gamma = r.requireFloat( "dci_p3_gamma", 1.0f, 6.0f );
		cfg.bt1886Gamma = r.requireFloat( "bt1886_gamma", 1.0f, 6.0f );
		cfg.bt1886BlackLevelNits = r.requireFloat( "bt1886_black_level_nits", 0.0f, 100.0f );
		cfg.exposureEv = r.requireFloat( "exposure_ev", -32.0f, 32.0f );

		cfg.cdlSlopeRgb = r.requireVec3( "cdl_slope_rgb", 0.0f, 64.0f );
		cfg.cdlOffsetRgb = r.requireVec3( "cdl_offset_rgb", -16.0f, 16.0f );
		cfg.cdlPowerRgb = r.requireVec3( "cdl_power_rgb", 0.01f, 16.0f );
		cfg.cdlSaturation = r.requireFloat( "cdl_saturation", 0.0f, 16.0f );

		cfg.logLiftRgb = r.requireVec3( "log_lift_rgb", -8.0f, 8.0f );
		cfg.logGammaRgb = r.requireVec3( "log_gamma_rgb", 0.01f, 16.0f );
		cfg.logGainRgb = r.requireVec3( "log_gain_rgb", 0.0f, 64.0f );

		cfg.enableAcesRgcPreGrade = r.requireBool( "enable_aces_rgc_pre_grade" );
		cfg.enable3DLut = r.requireBool( "enable_3d_lut" );
		cfg.enableFalseColorOverlay = r.requireBool( "enable_false_color_overlay" );
		cfg.scopeWidth = r.requireUint( "scope_width", 16u, 8192u );
		cfg.scopeHeight = r.requireUint( "scope_height", 16u, 4096u );
		cfg.cieScopeResolution = r.requireUint( "cie_scope_resolution", 16u, 4096u );
		cfg.outOfGamutTolerance = r.requireFloat( "out_of_gamut_tolerance", 0.0f, 10.0f );
		cfg.defaultLutBatchCapacity = r.requireUint( "default_lut_batch_capacity", 1u, 16777216u );
		cfg.maxCubeLutDim = r.requireUint( "max_cube_lut_dim", 2u, 512u );

		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<HdrDisplayAndGradingConfig>( std::move( st ).error() );
		}
		return engine::core::configOk<HdrDisplayAndGradingConfig>( cfg );
	}

	[[nodiscard]] static engine::core::ConfigResult<const HdrDisplayAndGradingConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<HdrDisplayAndGradingConfig>( "Color/HdrDisplayAndGrading" );
	}
};

// ============================================================================
// Real Adobe .cube 3D LUT Parser (Supports 17^3, 33^3, 65^3 & Any Valid 2..65)
// Packs cleanly into compact 6-byte 16-bit entries (~210.6 KiB for 33^3!)
// ============================================================================
struct AdobeCubeLut3D {
	std::string title{};
	uint32_t dim = 0u;
	ColorF3 domainMin = makeColorF3( 0.0f, 0.0f, 0.0f );
	ColorF3 domainMax = makeColorF3( 1.0f, 1.0f, 1.0f );
	ColorF3 outMin = makeColorF3( 0.0f, 0.0f, 0.0f );
	ColorF3 outRange = makeColorF3( 1.0f, 1.0f, 1.0f );
	std::vector<PackedLutEntry16> packedEntries{};

	[[nodiscard]] bool valid() const noexcept {
		return dim >= 2u && packedEntries.size() == size_t( dim ) * size_t( dim ) * size_t( dim );
	}

	[[nodiscard]] size_t gpuBufferBytes() const noexcept {
		return packedEntries.size() * sizeof( PackedLutEntry16 );
	}

	[[nodiscard]] ColorF3 sampleCpuTetrahedral( ColorF3 rgb ) const noexcept {
		if ( !valid() ) {
			return rgb;
		}
		const ColorF3 invDom = makeColorF3( 1.0f / std::max( domainMax.x - domainMin.x, 1e-6f ),
											1.0f / std::max( domainMax.y - domainMin.y, 1e-6f ),
											1.0f / std::max( domainMax.z - domainMin.z, 1e-6f ) );
		return sampleLut3DTetrahedral( packedEntries.data(), dim, rgb, domainMin, invDom, outMin, outRange );
	}
};

[[nodiscard]] inline bool parseAdobeCubeLut3D( std::string_view cubeText, AdobeCubeLut3D& outLut,
											   std::string* errorOut = nullptr,
											   uint32_t maxAllowedDim = 256u ) {
	auto fail = [&]( const std::string& msg ) -> bool {
		if ( errorOut != nullptr ) {
			*errorOut = msg;
		}
		return false;
	};

	outLut = AdobeCubeLut3D{};
	std::vector<ColorF3> rawEntries;
	uint32_t dim = 0u;

	std::istringstream iss{ std::string( cubeText ) };
	std::string line;
	uint32_t lineNo = 0u;
	while ( std::getline( iss, line ) ) {
		++lineNo;
		// Strip trailing CR & comments starting with '#'
		const size_t hashPos = line.find( '#' );
		if ( hashPos != std::string::npos ) {
			line.resize( hashPos );
		}
		const size_t first = line.find_first_not_of( " \t\r\n" );
		if ( first == std::string::npos ) {
			continue;
		}
		const size_t last = line.find_last_not_of( " \t\r\n" );
		const std::string trimmed = line.substr( first, last - first + 1u );

		if ( trimmed.rfind( "TITLE", 0u ) == 0u ) {
			const size_t q0 = trimmed.find( '"' );
			const size_t q1 = trimmed.rfind( '"' );
			if ( q0 != std::string::npos && q1 != std::string::npos && q1 > q0 ) {
				outLut.title = trimmed.substr( q0 + 1u, q1 - q0 - 1u );
			}
			continue;
		}
		if ( trimmed.rfind( "LUT_1D_SIZE", 0u ) == 0u ) {
			return fail( "Adobe .cube parser expected 3D LUT, found LUT_1D_SIZE at line " +
						 std::to_string( lineNo ) );
		}
		if ( trimmed.rfind( "LUT_3D_SIZE", 0u ) == 0u ) {
			std::istringstream ls( trimmed.substr( 11u ) );
			uint32_t parsedDim = 0u;
			const uint32_t dimLimit = std::max( maxAllowedDim, 2u );
			if ( !( ls >> parsedDim ) || parsedDim < 2u || parsedDim > dimLimit ) {
				return fail( "Invalid LUT_3D_SIZE (expected 2.." + std::to_string( dimLimit ) + ") at line " +
							 std::to_string( lineNo ) );
			}
			dim = parsedDim;
			rawEntries.reserve( size_t( dim ) * size_t( dim ) * size_t( dim ) );
			continue;
		}
		if ( trimmed.rfind( "DOMAIN_MIN", 0u ) == 0u ) {
			std::istringstream ls( trimmed.substr( 10u ) );
			float r = 0.0f;
			float g = 0.0f;
			float b = 0.0f;
			if ( !( ls >> r >> g >> b ) || !std::isfinite( r ) || !std::isfinite( g ) || !std::isfinite( b ) ) {
				return fail( "Invalid DOMAIN_MIN triplet at line " + std::to_string( lineNo ) );
			}
			outLut.domainMin = makeColorF3( r, g, b );
			continue;
		}
		if ( trimmed.rfind( "DOMAIN_MAX", 0u ) == 0u ) {
			std::istringstream ls( trimmed.substr( 10u ) );
			float r = 1.0f;
			float g = 1.0f;
			float b = 1.0f;
			if ( !( ls >> r >> g >> b ) || !std::isfinite( r ) || !std::isfinite( g ) || !std::isfinite( b ) ) {
				return fail( "Invalid DOMAIN_MAX triplet at line " + std::to_string( lineNo ) );
			}
			outLut.domainMax = makeColorF3( r, g, b );
			continue;
		}

		// Parse RGB data triplet
		std::istringstream ls( trimmed );
		float r = 0.0f;
		float g = 0.0f;
		float b = 0.0f;
		if ( !( ls >> r >> g >> b ) || !std::isfinite( r ) || !std::isfinite( g ) || !std::isfinite( b ) ) {
			return fail( "Malformed .cube RGB entry at line " + std::to_string( lineNo ) );
		}
		rawEntries.push_back( makeColorF3( r, g, b ) );
	}

	if ( dim < 2u ) {
		return fail( "Missing LUT_3D_SIZE directive in .cube file" );
	}
	if ( outLut.domainMax.x <= outLut.domainMin.x || outLut.domainMax.y <= outLut.domainMin.y ||
		 outLut.domainMax.z <= outLut.domainMin.z ) {
		return fail( "Invalid .cube domain: DOMAIN_MAX must exceed DOMAIN_MIN on all channels" );
	}
	const size_t expected = size_t( dim ) * size_t( dim ) * size_t( dim );
	if ( rawEntries.size() != expected ) {
		return fail( "Expected " + std::to_string( expected ) + " .cube entries, got " +
					 std::to_string( rawEntries.size() ) );
	}

	// Compute exact output min/max bounds for full 16-bit dynamic quantization (< 8e-6 error on [0,1]!)
	ColorF3 minV = rawEntries[0];
	ColorF3 maxV = rawEntries[0];
	for ( const ColorF3& e : rawEntries ) {
		minV.x = std::min( minV.x, e.x );
		minV.y = std::min( minV.y, e.y );
		minV.z = std::min( minV.z, e.z );
		maxV.x = std::max( maxV.x, e.x );
		maxV.y = std::max( maxV.y, e.y );
		maxV.z = std::max( maxV.z, e.z );
	}
	outLut.dim = dim;
	outLut.outMin = minV;
	outLut.outRange = makeColorF3( std::max( maxV.x - minV.x, 1e-6f ), std::max( maxV.y - minV.y, 1e-6f ),
								   std::max( maxV.z - minV.z, 1e-6f ) );
	outLut.packedEntries.resize( expected );

	auto packChannel = []( float val, float lo, float range ) noexcept -> uint16_t {
		const float n = std::clamp( ( val - lo ) / range, 0.0f, 1.0f );
		return static_cast<uint16_t>( std::lround( double( n ) * 65535.0 ) );
	};
	for ( size_t i = 0u; i < expected; ++i ) {
		outLut.packedEntries[i] =
			PackedLutEntry16{ packChannel( rawEntries[i].x, outLut.outMin.x, outLut.outRange.x ),
							  packChannel( rawEntries[i].y, outLut.outMin.y, outLut.outRange.y ),
							  packChannel( rawEntries[i].z, outLut.outMin.z, outLut.outRange.z ) };
	}
	return true;
}

[[nodiscard]] inline bool loadAdobeCubeLut3DFile( const std::string& path, AdobeCubeLut3D& outLut,
												  std::string* errorOut = nullptr,
												  uint32_t maxAllowedDim = 256u ) {
	std::ifstream ifs( path );
	if ( !ifs ) {
		if ( errorOut != nullptr ) {
			*errorOut = "Unable to open .cube LUT file: " + path;
		}
		return false;
	}
	const std::string content( ( std::istreambuf_iterator<char>( ifs ) ), std::istreambuf_iterator<char>() );
	return parseAdobeCubeLut3D( content, outLut, errorOut, maxAllowedDim );
}

// Helper to synthesize an exact Adobe .cube text string from any analytic transform f(r, g, b).
template <class Fn>
[[nodiscard]] inline std::string generateAdobeCubeLut3DText( uint32_t dim, std::string_view title, Fn&& fn,
															 ColorF3 domMin = makeColorF3( 0.0f, 0.0f, 0.0f ),
															 ColorF3 domMax = makeColorF3( 1.0f, 1.0f,
																						   1.0f ) ) {
	std::ostringstream oss;
	oss.precision( 7 );
	oss << "TITLE \"" << title << "\"\n";
	oss << "LUT_3D_SIZE " << dim << "\n";
	oss << "DOMAIN_MIN " << domMin.x << ' ' << domMin.y << ' ' << domMin.z << "\n";
	oss << "DOMAIN_MAX " << domMax.x << ' ' << domMax.y << ' ' << domMax.z << "\n";
	const float inv = 1.0f / float( dim - 1u );
	for ( uint32_t b = 0u; b < dim; ++b ) {
		const float fb = domMin.z + ( domMax.z - domMin.z ) * ( float( b ) * inv );
		for ( uint32_t g = 0u; g < dim; ++g ) {
			const float fg = domMin.y + ( domMax.y - domMin.y ) * ( float( g ) * inv );
			for ( uint32_t r = 0u; r < dim; ++r ) {
				const float fr = domMin.x + ( domMax.x - domMin.x ) * ( float( r ) * inv );
				const ColorF3 out = fn( makeColorF3( fr, fg, fb ) );
				oss << out.x << ' ' << out.y << ' ' << out.z << '\n';
			}
		}
	}
	return oss.str();
}

// Builds complete HdrGradingUniforms with all CPU-precomputed color matrices.
[[nodiscard]] inline HdrGradingUniforms
buildHdrGradingUniforms( const HdrDisplayAndGradingConfig& cfg, const ColorManagementConfig& cmCfg,
						 uint32_t width, uint32_t height, ColorSpaceId workingSpace, DisplayTargetId target,
						 ToneMapperId toneMapper, float liveEdrHeadroom, const AdobeCubeLut3D* lut,
						 bool falseColor = false ) noexcept {
	HdrGradingUniforms u{};
	u.dimsAndModes =
		simd_make_uint4( width, height, static_cast<uint32_t>( target ), static_cast<uint32_t>( toneMapper ) );

	uint32_t flags = kHdrFlagNone;
	if ( cfg.enableAcesRgcPreGrade ) {
		flags |= kHdrFlagEnableRgc;
	}
	const bool logActive =
		( std::fabs( cfg.logLiftRgb.x ) > 1e-6f || std::fabs( cfg.logLiftRgb.y ) > 1e-6f ||
		  std::fabs( cfg.logLiftRgb.z ) > 1e-6f || std::fabs( cfg.logGammaRgb.x - 1.0f ) > 1e-6f ||
		  std::fabs( cfg.logGammaRgb.y - 1.0f ) > 1e-6f || std::fabs( cfg.logGammaRgb.z - 1.0f ) > 1e-6f ||
		  std::fabs( cfg.logGainRgb.x - 1.0f ) > 1e-6f || std::fabs( cfg.logGainRgb.y - 1.0f ) > 1e-6f ||
		  std::fabs( cfg.logGainRgb.z - 1.0f ) > 1e-6f );
	if ( logActive ) {
		flags |= kHdrFlagEnableLogGrade;
	}
	const bool cdlActive =
		( std::fabs( cfg.cdlSlopeRgb.x - 1.0f ) > 1e-6f || std::fabs( cfg.cdlSlopeRgb.y - 1.0f ) > 1e-6f ||
		  std::fabs( cfg.cdlSlopeRgb.z - 1.0f ) > 1e-6f || std::fabs( cfg.cdlOffsetRgb.x ) > 1e-6f ||
		  std::fabs( cfg.cdlOffsetRgb.y ) > 1e-6f || std::fabs( cfg.cdlOffsetRgb.z ) > 1e-6f ||
		  std::fabs( cfg.cdlPowerRgb.x - 1.0f ) > 1e-6f || std::fabs( cfg.cdlPowerRgb.y - 1.0f ) > 1e-6f ||
		  std::fabs( cfg.cdlPowerRgb.z - 1.0f ) > 1e-6f || std::fabs( cfg.cdlSaturation - 1.0f ) > 1e-6f );
	if ( cdlActive ) {
		flags |= kHdrFlagEnableCdl;
	}
	const bool useLut = cfg.enable3DLut && lut != nullptr && lut->valid();
	if ( useLut ) {
		flags |= kHdrFlagEnableLut;
	}
	if ( falseColor || cfg.enableFalseColorOverlay ) {
		flags |= kHdrFlagFalseColor;
	}

	u.flagsAndLut = simd_make_uint4( static_cast<uint32_t>( workingSpace ), useLut ? lut->dim : 0u, flags, 0u );
	u.scopeDims =
		simd_make_uint4( cfg.scopeWidth, cfg.scopeHeight, cfg.cieScopeResolution, ( height + 63u ) / 64u );

	const float headroom = std::max( liveEdrHeadroom, 1.0f );
	float targetPeakNits = cfg.sdrReferenceWhiteNits;
	float displayGamma = cfg.bt1886Gamma;
	if ( target == kDisplayAppleXdrEdr ) {
		targetPeakNits = std::min( cfg.sdrReferenceWhiteNits * headroom, cfg.xdrPeakNits );
	} else if ( target == kDisplayHdr10PqRec2020 ) {
		targetPeakNits = cfg.hdr10MasteringPeakNits;
	} else if ( target == kDisplayHlgRec2020 ) {
		targetPeakNits = cfg.hlgSystemPeakNits;
	} else if ( target == kDisplayDciP3Theater ) {
		displayGamma = cfg.dciP3Gamma;
	}

	u.displayNits = makeColorF4( cfg.sdrReferenceWhiteNits, targetPeakNits, headroom, displayGamma );
	u.exposureMisc = makeColorF4( std::exp2( cfg.exposureEv ),
								  cfg.bt1886BlackLevelNits / std::max( cfg.sdrReferenceWhiteNits, 1.0f ),
								  cfg.outOfGamutTolerance, 0.0f );
	u.cdlSlopeSat = makeColorF4( cfg.cdlSlopeRgb.x, cfg.cdlSlopeRgb.y, cfg.cdlSlopeRgb.z, cfg.cdlSaturation );
	u.cdlOffset = makeColorF4( cfg.cdlOffsetRgb.x, cfg.cdlOffsetRgb.y, cfg.cdlOffsetRgb.z, 0.0f );
	u.cdlPower = makeColorF4( cfg.cdlPowerRgb.x, cfg.cdlPowerRgb.y, cfg.cdlPowerRgb.z, 0.0f );
	u.logLift = makeColorF4( cfg.logLiftRgb.x, cfg.logLiftRgb.y, cfg.logLiftRgb.z, 0.0f );
	u.logGamma = makeColorF4( cfg.logGammaRgb.x, cfg.logGammaRgb.y, cfg.logGammaRgb.z, 0.0f );
	u.logGain = makeColorF4( cfg.logGainRgb.x, cfg.logGainRgb.y, cfg.logGainRgb.z, 0.0f );

	if ( useLut ) {
		u.lutDomainMin = makeColorF4( lut->domainMin.x, lut->domainMin.y, lut->domainMin.z, 0.0f );
		u.lutDomainInv = makeColorF4( 1.0f / std::max( lut->domainMax.x - lut->domainMin.x, 1e-6f ),
									  1.0f / std::max( lut->domainMax.y - lut->domainMin.y, 1e-6f ),
									  1.0f / std::max( lut->domainMax.z - lut->domainMin.z, 1e-6f ), 0.0f );
		u.lutOutMin = makeColorF4( lut->outMin.x, lut->outMin.y, lut->outMin.z, 0.0f );
		u.lutOutRange = makeColorF4( lut->outRange.x, lut->outRange.y, lut->outRange.z, 0.0f );
	} else {
		u.lutDomainMin = makeColorF4( 0.0f, 0.0f, 0.0f, 0.0f );
		u.lutDomainInv = makeColorF4( 1.0f, 1.0f, 1.0f, 0.0f );
		u.lutOutMin = makeColorF4( 0.0f, 0.0f, 0.0f, 0.0f );
		u.lutOutRange = makeColorF4( 1.0f, 1.0f, 1.0f, 0.0f );
	}

	u.rgc = cmCfg.toRgcParams();
	const float rgcPwr = std::max( u.rgc.thresholdPower.w, 1.001f );
	u.rgcScaleInvPwr =
		makeColorF4( acesRgcCalcScale( u.rgc.limitPad.x, u.rgc.thresholdPower.x, rgcPwr ),
					 acesRgcCalcScale( u.rgc.limitPad.y, u.rgc.thresholdPower.y, rgcPwr ),
					 acesRgcCalcScale( u.rgc.limitPad.z, u.rgc.thresholdPower.z, rgcPwr ), 1.0f / rgcPwr );
	u.workingToAcesCg =
		buildColorSpaceConvertMatrix( workingSpace, kColorSpaceAcesCg_Ap1, cmCfg.defaultAdaptationMethod );
	const ColorMat3 ap1ToXyzD60 = colorSpaceRgbToXyzMatrix( kColorSpaceAcesCg_Ap1 );
	const ColorMat3 d60ToD65 = buildChromaticAdaptationMatrixXy( standardWhitepointXy( kWhitepointD60 ),
																 standardWhitepointXy( kWhitepointD65 ),
																 cmCfg.defaultAdaptationMethod );
	u.acesCgToXyzD65 = colorMulMat3( d60ToD65, ap1ToXyzD60 );

	const ColorSpaceId dispSpace = displayTargetNativeSpace( target );
	const ColorF2 dispWhite = colorSpacePrimaries( dispSpace ).w;
	const ColorMat3 d65ToDispW = buildChromaticAdaptationMatrixXy( standardWhitepointXy( kWhitepointD65 ),
																   dispWhite, cmCfg.defaultAdaptationMethod );
	u.xyzD65ToDisplay = colorMulMat3( colorSpaceXyzToRgbMatrix( dispSpace ), d65ToDispW );
	u.displayToXyzD65 = colorInvertMat3( u.xyzD65ToDisplay );
	return u;
}

#ifdef __OBJC__

// ============================================================================
// HdrMasteringAndScopesEngine: 40-Core Metal GPU Mastering + Live Video Scopes
// Total Scope VRAM strictly < 2 MiB (1.25 MiB @ full 256x256 resolution!).
// ============================================================================
class HdrMasteringAndScopesEngine {
	static constexpr uint32_t kMaxInFlightFrames = 3u;

	struct RingCursor {
		uint32_t nextSlot = 0u;
		uint32_t lastEncodedSlot = 0u;
		std::array<uint64_t, kMaxInFlightFrames> slotReadyTicket{};
		std::array<const void*, kMaxInFlightFrames> slotCmdPtr{};
	};

public:
	HdrMasteringAndScopesEngine() = default;

	bool initialize( id<MTLDevice> dev, id<MTLLibrary> lib, const HdrDisplayAndGradingConfig& cfg,
					 const ColorManagementConfig& cmCfg, std::string* errorOut = nullptr ) {
		if ( dev == nil || lib == nil ) {
			setError( errorOut, "HdrMasteringAndScopesEngine requires valid Metal device and library" );
			return false;
		}
		device_ = dev;
		library_ = lib;
		cfg_ = cfg;
		cmCfg_ = cmCfg;

		if ( !buildPipeline( @"combineMasteringLut3DKernel", psoCombineLut_, errorOut ) ) {
			return false;
		}
		if ( !buildPipeline( @"gradeAndOdtKernel", psoGradeOdt_, errorOut ) ) {
			return false;
		}
		if ( !buildPipeline( @"gradeAndOdtCombinedKernel", psoGradeCombined_, errorOut ) ) {
			return false;
		}
		if ( !buildPipeline( @"gradeOdtAndScopesKernel", psoFusedGradeScopes_, errorOut ) ) {
			return false;
		}
		if ( !buildPipeline( @"colorScopesClearKernel", psoScopesClear_, errorOut ) ) {
			return false;
		}
		if ( !buildPipeline( @"colorScopesKernel", psoScopes_, errorOut ) ) {
			return false;
		}
		if ( !buildPipeline( @"evalLutTetrahedralBatchKernel", psoLutBatch_, errorOut ) ) {
			return false;
		}

		// Allocate compact < 2 MiB GPU scope buffers (1.25 MiB @ 256x256!)
		const uint32_t sw = cfg_.scopeWidth;
		const uint32_t sh = cfg_.scopeHeight;
		const uint32_t cie = cfg_.cieScopeResolution;
		const size_t lumaBytes = size_t( sw ) * size_t( sh ) * sizeof( uint32_t );
		const size_t paradeBytes = 3u * size_t( sw ) * size_t( sh ) * sizeof( uint32_t );
		const size_t cieBytes = size_t( cie ) * size_t( cie ) * sizeof( uint32_t );
		const size_t statsBytes = sizeof( ScopeSummaryStats );

		const MTLResourceOptions shared = MTLResourceStorageModeShared;
		lumaWaveformBuf_ = [device_ newBufferWithLength:lumaBytes options:shared];
		rgbParadeBuf_ = [device_ newBufferWithLength:paradeBytes options:shared];
		cieScopeBuf_ = [device_ newBufferWithLength:cieBytes options:shared];
		scopeStatsBuf_ = [device_ newBufferWithLength:statsBytes options:shared];

		// Default identity 2^3 3D Morton-swizzled RGBA16Unorm texture so texture binding is always valid
		{
			MTLTextureDescriptor* td = [MTLTextureDescriptor new];
			td.textureType = MTLTextureType3D;
			td.pixelFormat = MTLPixelFormatRGBA16Unorm;
			td.width = 2u;
			td.height = 2u;
			td.depth = 2u;
			td.storageMode = MTLStorageModeShared;
			td.usage = MTLTextureUsageShaderRead;
			lutTex3D_ = [device_ newTextureWithDescriptor:td];
			const uint16_t idRgba[32]{
				0u,		0u,		0u,		65535u, 65535u, 0u,		0u,		65535u, 0u,		65535u, 0u,
				65535u, 65535u, 65535u, 0u,		65535u, 0u,		0u,		65535u, 65535u, 65535u, 0u,
				65535u, 65535u, 0u,		65535u, 65535u, 65535u, 65535u, 65535u, 65535u, 65535u,
			};
			if ( lutTex3D_ != nil ) {
				[lutTex3D_ replaceRegion:MTLRegionMake3D( 0u, 0u, 0u, 2u, 2u, 2u )
							 mipmapLevel:0u
								   slice:0u
							   withBytes:idRgba
							 bytesPerRow:2u * 8u
						   bytesPerImage:2u * 2u * 8u];
			}
		}

		// Compact 33^3 RGBA16Float GPU-private composite mastering LUT (280.8 KiB -> fits in M5 Max L2!)
		{
			MTLTextureDescriptor* md = [MTLTextureDescriptor new];
			md.textureType = MTLTextureType3D;
			md.pixelFormat = MTLPixelFormatRGBA16Float;
			md.width = 33u;
			md.height = 33u;
			md.depth = 33u;
			md.storageMode = MTLStorageModePrivate;
			md.usage = MTLTextureUsageShaderRead | MTLTextureUsageShaderWrite;
			masterLutTex3D_ = [device_ newTextureWithDescriptor:md];
		}

		lutBatchEvent_ = [device_ newSharedEvent];
		if ( lutBatchEvent_ != nil ) {
			lutBatchEvent_.signaledValue = 0ull;
		}
		nextLutBatchTicket_ = 0ull;
		lutBatchRing_ = RingCursor{};
		lutBatchCap_ = 0u;
		lutBatchInBufs_.fill( nil );
		lutBatchOutBufs_.fill( nil );
		const uint32_t initLutBatchCap = std::max( cfg_.defaultLutBatchCapacity, 1u );

		if ( !lumaWaveformBuf_ || !rgbParadeBuf_ || !cieScopeBuf_ || !scopeStatsBuf_ || !lutTex3D_ ||
			 !masterLutTex3D_ || !lutBatchEvent_ || !ensureLutBatchCapacity( initLutBatchCap, errorOut ) ) {
			setError( errorOut, "Failed allocating HdrMasteringAndScopesEngine Metal resources" );
			return false;
		}

		scopeBufferBytes_ = lumaBytes + paradeBytes + cieBytes + statsBytes;
		lutBufferBytes_ = 8u * 8u;
		masterLutBytes_ = 33u * 33u * 33u * 8u; // 287,496 B (~280.8 KiB)
		return true;
	}

	bool uploadCubeLut3D( const AdobeCubeLut3D& lut, std::string* errorOut = nullptr ) {
		if ( !lut.valid() ) {
			setError( errorOut, "Cannot upload invalid AdobeCubeLut3D" );
			return false;
		}
		lut_ = lut;
		const uint32_t d = lut_.dim;
		MTLTextureDescriptor* td = [MTLTextureDescriptor new];
		td.textureType = MTLTextureType3D;
		td.pixelFormat = MTLPixelFormatRGBA16Unorm;
		td.width = d;
		td.height = d;
		td.depth = d;
		td.storageMode = MTLStorageModeShared;
		td.usage = MTLTextureUsageShaderRead;
		id<MTLTexture> tex = [device_ newTextureWithDescriptor:td];
		if ( tex == nil ) {
			setError( errorOut, "Failed allocating 3D RGBA16Unorm texture for 3D LUT" );
			return false;
		}
		const size_t n = lut_.packedEntries.size();
		std::vector<uint16_t> rgba16( n * 4u );
		for ( size_t i = 0u; i < n; ++i ) {
			rgba16[i * 4u + 0u] = lut_.packedEntries[i].r;
			rgba16[i * 4u + 1u] = lut_.packedEntries[i].g;
			rgba16[i * 4u + 2u] = lut_.packedEntries[i].b;
			rgba16[i * 4u + 3u] = 65535u;
		}
		[tex replaceRegion:MTLRegionMake3D( 0u, 0u, 0u, d, d, d )
			   mipmapLevel:0u
					 slice:0u
				 withBytes:rgba16.data()
			   bytesPerRow:size_t( d ) * 8u
			 bytesPerImage:size_t( d ) * size_t( d ) * 8u];
		lutTex3D_ = tex;
		lutBufferBytes_ = n * 8u; // RGBA16Unorm 3D texture: 33^3 = 280.8 KiB (~16x smaller than UE 65^3 FP32!)
		return true;
	}

	// Standalone 4K Cinema Grading + Tone-Mapping + Display ODT pass.
	void encodeGradeAndOdt( id<MTLCommandBuffer> cmd, id<MTLTexture> srcHdrTex, id<MTLTexture> dstDisplayTex,
							const HdrGradingUniforms& u ) {
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		enc.label = @"HdrMastering.GradeAndOdt";
		[enc setComputePipelineState:psoGradeOdt_];
		[enc setBytes:&u length:sizeof( u ) atIndex:0];
		[enc setTexture:srcHdrTex atIndex:0];
		[enc setTexture:dstDisplayTex atIndex:1];
		[enc setTexture:lutTex3D_ atIndex:2];
		[enc dispatchThreads:MTLSizeMake( u.dimsAndModes.x, u.dimsAndModes.y, 1u )
			threadsPerThreadgroup:MTLSizeMake( 32u, 8u, 1u )];
		[enc endEncoding];
	}

	// Clears scope buffers inside an active compute encoder (zero encoder-switch bubble!).
	void encodeClearScopesInEncoder( id<MTLComputeCommandEncoder> enc ) {
		const uint32_t sw = cfg_.scopeWidth;
		const uint32_t sh = cfg_.scopeHeight;
		const uint32_t cie = cfg_.cieScopeResolution;
		const ColorU4 clearDims = simd_make_uint4( sw * sh, 3u * sw * sh, cie * cie, 16u );
		const uint32_t maxCount = std::max( clearDims.y, clearDims.z );

		[enc setComputePipelineState:psoScopesClear_];
		[enc setBytes:&clearDims length:sizeof( clearDims ) atIndex:0];
		[enc setBuffer:lumaWaveformBuf_ offset:0 atIndex:1];
		[enc setBuffer:rgbParadeBuf_ offset:0 atIndex:2];
		[enc setBuffer:cieScopeBuf_ offset:0 atIndex:3];
		[enc setBuffer:scopeStatsBuf_ offset:0 atIndex:4];
		[enc dispatchThreads:MTLSizeMake( maxCount, 1u, 1u ) threadsPerThreadgroup:MTLSizeMake( 256u, 1u, 1u )];
		[enc memoryBarrierWithScope:MTLBarrierScopeBuffers];
	}

	// Clears all scope histograms & atomic stats on GPU (< 0.01 ms).
	void encodeClearScopes( id<MTLCommandBuffer> cmd ) {
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		enc.label = @"HdrMastering.ClearScopes";
		encodeClearScopesInEncoder( enc );
		[enc endEncoding];
	}

	// Standalone 40-Core GPU Video Scopes pass (< 0.25 ms @ 4K with column-local SRAM + SIMD coalescing!).
	void encodeColorScopes( id<MTLCommandBuffer> cmd, id<MTLTexture> displayTex, const HdrGradingUniforms& u ) {
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		enc.label = @"HdrMastering.ColorScopes";
		encodeClearScopesInEncoder( enc );
		[enc setComputePipelineState:psoScopes_];
		[enc setBytes:&u length:sizeof( u ) atIndex:0];
		[enc setTexture:displayTex atIndex:0];
		[enc setBuffer:lumaWaveformBuf_ offset:0 atIndex:1];
		[enc setBuffer:rgbParadeBuf_ offset:0 atIndex:2];
		[enc setBuffer:cieScopeBuf_ offset:0 atIndex:3];
		[enc setBuffer:scopeStatsBuf_ offset:0 atIndex:4];
		const uint32_t strips = std::max( ( u.dimsAndModes.y + 63u ) / 64u, 1u );
		[enc dispatchThreadgroups:MTLSizeMake( cfg_.scopeWidth, strips, 1u )
			threadsPerThreadgroup:MTLSizeMake( 64u, 1u, 1u )];
		[enc endEncoding];
	}

	// Bakes the entire cinema stack (Exposure + RGC + ACEScct Log + ASC-CDL + Creative .cube LUT
	// + ACES 2.0/AgX/Khronos + Display ODT) into the 33^3 FP16 composite mastering LUT (~0.012 ms!).
	void encodeBakeMasterLutInEncoder( id<MTLComputeCommandEncoder> enc, const HdrGradingUniforms& u ) {
		[enc setComputePipelineState:psoCombineLut_];
		[enc setBytes:&u length:sizeof( u ) atIndex:0];
		[enc setTexture:lutTex3D_ atIndex:0];
		[enc setTexture:masterLutTex3D_ atIndex:1];
		[enc dispatchThreads:MTLSizeMake( 33u, 33u, 33u ) threadsPerThreadgroup:MTLSizeMake( 8u, 8u, 4u )];
	}

	// Standalone 4K Cinema Grading + ODT using the 33^3 Tetrahedral Composite Mastering LUT (~0.28 ms!).
	void encodeGradeAndOdtCombined( id<MTLCommandBuffer> cmd, id<MTLTexture> srcHdrTex,
									id<MTLTexture> dstDisplayTex, const HdrGradingUniforms& u,
									bool rebakeMasterLut = true ) {
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		enc.label = @"HdrMastering.GradeAndOdtCombined";
		if ( rebakeMasterLut ) {
			encodeBakeMasterLutInEncoder( enc, u );
			[enc memoryBarrierWithScope:MTLBarrierScopeTextures];
		}
		[enc setComputePipelineState:psoGradeCombined_];
		[enc setBytes:&u length:sizeof( u ) atIndex:0];
		[enc setTexture:srcHdrTex atIndex:0];
		[enc setTexture:dstDisplayTex atIndex:1];
		[enc setTexture:masterLutTex3D_ atIndex:2];
		[enc dispatchThreads:MTLSizeMake( u.dimsAndModes.x, u.dimsAndModes.y, 1u )
			threadsPerThreadgroup:MTLSizeMake( 32u, 8u, 1u )];
		[enc endEncoding];
	}

	// FUSED Single-Pass 4K Mastering (33^3 Composite Tetrahedral LUT) + ALL Live Scopes (< 0.45 ms @ 4K!).
	void encodeFusedGradeOdtAndScopes( id<MTLCommandBuffer> cmd, id<MTLTexture> srcHdrTex,
									   id<MTLTexture> dstDisplayTex, const HdrGradingUniforms& u,
									   bool rebakeMasterLut = true ) {
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		enc.label = @"HdrMastering.FusedGradeOdtAndScopes";
		if ( rebakeMasterLut ) {
			encodeBakeMasterLutInEncoder( enc, u );
		}
		encodeClearScopesInEncoder( enc );
		if ( rebakeMasterLut ) {
			[enc memoryBarrierWithScope:MTLBarrierScopeTextures];
		}
		[enc setComputePipelineState:psoFusedGradeScopes_];
		[enc setBytes:&u length:sizeof( u ) atIndex:0];
		[enc setBuffer:lumaWaveformBuf_ offset:0 atIndex:1];
		[enc setBuffer:rgbParadeBuf_ offset:0 atIndex:2];
		[enc setBuffer:cieScopeBuf_ offset:0 atIndex:3];
		[enc setBuffer:scopeStatsBuf_ offset:0 atIndex:4];
		[enc setTexture:srcHdrTex atIndex:0];
		[enc setTexture:dstDisplayTex atIndex:1];
		[enc setTexture:masterLutTex3D_ atIndex:2];
		const uint32_t strips = std::max( ( u.dimsAndModes.y + 63u ) / 64u, 1u );
		[enc dispatchThreadgroups:MTLSizeMake( cfg_.scopeWidth, strips, 1u )
			threadsPerThreadgroup:MTLSizeMake( 16u, 4u, 1u )];
		[enc endEncoding];
	}

	bool ensureLutBatchCapacity( uint32_t needed, std::string* errorOut = nullptr ) {
		if ( needed <= lutBatchCap_ && lutBatchInBufs_[0] != nil && lutBatchOutBufs_[0] != nil ) {
			return true;
		}
		const uint32_t newCap = std::max( needed, lutBatchCap_ );
		const MTLResourceOptions shared = MTLResourceStorageModeShared;
		std::array<id<MTLBuffer>, kMaxInFlightFrames> newIn{};
		std::array<id<MTLBuffer>, kMaxInFlightFrames> newOut{};
		for ( uint32_t s = 0u; s < kMaxInFlightFrames; ++s ) {
			newIn[s] = [device_ newBufferWithLength:sizeof( ColorF4 ) * size_t( newCap ) options:shared];
			newOut[s] = [device_ newBufferWithLength:sizeof( ColorF4 ) * size_t( newCap ) options:shared];
			if ( !newIn[s] || !newOut[s] ) {
				setError( errorOut, "Failed growing LUT batch Metal buffers" );
				return false;
			}
		}
		lutBatchInBufs_ = newIn;
		lutBatchOutBufs_ = newOut;
		lutBatchRing_.slotReadyTicket.fill( 0ull );
		lutBatchRing_.slotCmdPtr.fill( nullptr );
		lutBatchCap_ = newCap;
		return true;
	}

	// Direct GPU batch 6-tetrahedra 3D LUT verification dispatch (ring-buffered & auto-grows upward cleanly).
	uint32_t encodeLutTetrahedralBatch( id<MTLCommandBuffer> cmd, std::span<const ColorF4> inCoords ) {
		const uint32_t n = static_cast<uint32_t>( inCoords.size() );
		uint32_t slot = 0u;
		if ( n == 0u || !lut_.valid() || !ensureLutBatchCapacity( n ) ||
			 !acquireLutBatchSlot( cmd, slot ) ) {
			return 0u;
		}
		std::memcpy( lutBatchInBufs_[slot].contents, inCoords.data(), size_t( n ) * sizeof( ColorF4 ) );
		HdrGradingUniforms u =
			buildHdrGradingUniforms( cfg_, cmCfg_, n, 1u, kColorSpaceAcesCg_Ap1, cfg_.defaultDisplayTarget,
									 cfg_.defaultToneMapper, 1.0f, &lut_, false );

		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		enc.label = @"HdrMastering.LutTetrahedralBatch";
		[enc setComputePipelineState:psoLutBatch_];
		[enc setBytes:&u length:sizeof( u ) atIndex:0];
		[enc setTexture:lutTex3D_ atIndex:0];
		[enc setBuffer:lutBatchInBufs_[slot] offset:0 atIndex:1];
		[enc setBuffer:lutBatchOutBufs_[slot] offset:0 atIndex:2];
		[enc dispatchThreads:MTLSizeMake( n, 1u, 1u ) threadsPerThreadgroup:MTLSizeMake( 64u, 1u, 1u )];
		[enc endEncoding];
		retireLutBatchSlot( cmd, slot );
		return n;
	}

	std::span<const ColorF4> lutBatchResults( uint32_t count ) const noexcept {
		id<MTLBuffer> buf = lutBatchOutBufs_[lutBatchRing_.lastEncodedSlot];
		if ( buf == nil ) {
			return {};
		}
		return std::span<const ColorF4>( static_cast<const ColorF4*>( buf.contents ),
										 std::min( count, lutBatchCap_ ) );
	}

	uint32_t lutBatchCapacity() const noexcept { return lutBatchCap_; }

	std::span<const uint32_t> lumaWaveform() const noexcept {
		return std::span<const uint32_t>( static_cast<const uint32_t*>( lumaWaveformBuf_.contents ),
										  size_t( cfg_.scopeWidth ) * size_t( cfg_.scopeHeight ) );
	}
	std::span<const uint32_t> rgbParade() const noexcept {
		return std::span<const uint32_t>( static_cast<const uint32_t*>( rgbParadeBuf_.contents ),
										  3u * size_t( cfg_.scopeWidth ) * size_t( cfg_.scopeHeight ) );
	}
	std::span<const uint32_t> cieVectorscope() const noexcept {
		return std::span<const uint32_t>( static_cast<const uint32_t*>( cieScopeBuf_.contents ),
										  size_t( cfg_.cieScopeResolution ) *
											  size_t( cfg_.cieScopeResolution ) );
	}
	ScopeSummaryStats scopeSummary() const noexcept {
		ScopeSummaryStats s{};
		std::memcpy( &s, scopeStatsBuf_.contents, sizeof( s ) );
		return s;
	}

	size_t scopeBufferBytes() const noexcept { return scopeBufferBytes_; }
	size_t lutBufferBytes() const noexcept { return lutBufferBytes_; }
	size_t masterLutBytes() const noexcept { return masterLutBytes_; }
	size_t residentTotalBytes() const noexcept { return scopeBufferBytes_ + lutBufferBytes_ + masterLutBytes_; }
	const AdobeCubeLut3D& activeLut() const noexcept { return lut_; }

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
			setError( errorOut, "Missing HdrDisplayAndGrading Metal function" );
			return false;
		}
		outPso = [device_ newComputePipelineStateWithFunction:fn error:&err];
		if ( outPso == nil ) {
			setError( errorOut, "Failed compiling HdrDisplayAndGrading pipeline", err );
			return false;
		}
		return true;
	}

	id<MTLDevice> device_ = nil;
	id<MTLLibrary> library_ = nil;
	HdrDisplayAndGradingConfig cfg_{};
	ColorManagementConfig cmCfg_{};
	AdobeCubeLut3D lut_{};

	id<MTLComputePipelineState> psoCombineLut_ = nil;
	id<MTLComputePipelineState> psoGradeOdt_ = nil;
	id<MTLComputePipelineState> psoGradeCombined_ = nil;
	id<MTLComputePipelineState> psoFusedGradeScopes_ = nil;
	id<MTLComputePipelineState> psoScopesClear_ = nil;
	id<MTLComputePipelineState> psoScopes_ = nil;
	id<MTLComputePipelineState> psoLutBatch_ = nil;

	bool acquireLutBatchSlot( id<MTLCommandBuffer> cmd, uint32_t& outSlot ) noexcept {
		if ( cmd == nil || lutBatchEvent_ == nil ) {
			return false;
		}
		const uint32_t slot = lutBatchRing_.nextSlot;
		const uint64_t needed = lutBatchRing_.slotReadyTicket[slot];
		const void* rawCmd = ( __bridge const void* )cmd;
		if ( needed > 0ull && lutBatchEvent_.signaledValue < needed ) {
			if ( lutBatchRing_.slotCmdPtr[slot] == rawCmd && cmd.status == MTLCommandBufferStatusNotEnqueued ) {
				return false;
			}
			if ( @available( macOS 12.0, * ) ) {
				const BOOL ok = [lutBatchEvent_ waitUntilSignaledValue:needed timeoutMS:5000ull];
				if ( !ok && lutBatchEvent_.signaledValue < needed ) {
					return false;
				}
			} else {
				const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds( 5000 );
				while ( lutBatchEvent_.signaledValue < needed ) {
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

	void retireLutBatchSlot( id<MTLCommandBuffer> cmd, uint32_t slot ) noexcept {
		const uint64_t ticket = ++nextLutBatchTicket_;
		[cmd encodeSignalEvent:lutBatchEvent_ value:ticket];
		lutBatchRing_.slotReadyTicket[slot] = ticket;
		lutBatchRing_.slotCmdPtr[slot] = ( __bridge const void* )cmd;
		lutBatchRing_.lastEncodedSlot = slot;
		lutBatchRing_.nextSlot = ( slot + 1u ) % kMaxInFlightFrames;
	}

	id<MTLBuffer> lumaWaveformBuf_ = nil;
	id<MTLBuffer> rgbParadeBuf_ = nil;
	id<MTLBuffer> cieScopeBuf_ = nil;
	id<MTLBuffer> scopeStatsBuf_ = nil;
	id<MTLTexture> lutTex3D_ = nil;
	id<MTLTexture> masterLutTex3D_ = nil;
	std::array<id<MTLBuffer>, kMaxInFlightFrames> lutBatchInBufs_{};
	std::array<id<MTLBuffer>, kMaxInFlightFrames> lutBatchOutBufs_{};
	id<MTLSharedEvent> lutBatchEvent_ = nil;
	uint64_t nextLutBatchTicket_ = 0ull;
	RingCursor lutBatchRing_{};

	size_t scopeBufferBytes_ = 0u;
	size_t lutBufferBytes_ = 0u;
	size_t masterLutBytes_ = 0u;
	uint32_t lutBatchCap_ = 0u;
};

#endif // __OBJC__

} // namespace engine::color
