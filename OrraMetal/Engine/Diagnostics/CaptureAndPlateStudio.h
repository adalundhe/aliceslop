#pragma once
#ifndef ORRA_ENGINE_DIAGNOSTICS_CAPTURE_AND_PLATE_STUDIO_H_INCLUDED
#define ORRA_ENGINE_DIAGNOSTICS_CAPTURE_AND_PLATE_STUDIO_H_INCLUDED

// ============================================================================
// CaptureAndPlateStudio.h — Shared C++20 / Objective-C++ / Metal 3.1 ABI,
// Mirrored Configuration Schema, Declarative Shot Specification, Exact
// Rational Plate Cadence, and Generic Optical / Motion Audit Contracts.
//
// Compiles cleanly under:
//   - Pure C++20:    -x c++ -std=c++20 -Wall -Wextra -Werror
//   - Objective-C++: -x objective-c++ -std=c++20 -fobjc-arc -Wall -Wextra -Werror
//   - Metal 3.1:     -std=metal3.1 -fmetal-math-mode=safe -Wall -Werror
//
// 100% engine-generic. Zero project-specific or scene-specific dependencies.
// ============================================================================

#ifdef __METAL_VERSION__
#include <metal_stdlib>
#define ORRA_CPS_CONST static constant constexpr
#define ORRA_CPS_INLINE inline
#define ORRA_CPS_NODISCARD
#define ORRA_CPS_INIT( x )
#define ORRA_CPS_NO_FP_CONTRACT _Pragma( "clang fp contract(off)" )
#else
#include "Engine/Core/Config.hpp"
#include "Engine/Core/Effect.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <numeric>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

#define ORRA_CPS_CONST inline constexpr
#define ORRA_CPS_INLINE inline
#define ORRA_CPS_NODISCARD [[nodiscard]]
#define ORRA_CPS_INIT( x ) = x
#ifdef __clang__
#define ORRA_CPS_NO_FP_CONTRACT _Pragma( "clang fp contract(off)" )
#else
#define ORRA_CPS_NO_FP_CONTRACT
#endif
#endif

namespace engine {
namespace diagnostics {
namespace capture {

// ============================================================================
// Immutable Mathematical, Colorimetric & Hardware ABI Constants
// ============================================================================

ORRA_CPS_CONST uint32_t kMaxReduceSimdGroups = 32u;

// Immutable mathematical normalization factor for 2nd-difference temporal noise:
// Var(X[t-1] - 2*X[t] + X[t+1]) = (1 + 4 + 1) * sigma^2 = 6 * sigma^2.
ORRA_CPS_CONST float kInvSqrt6F = 0.4082482904638630f;

// Published ITU-R BT.709 (Rec.709) photopic luma coefficients.
ORRA_CPS_CONST float kRec709LumaR = 0.2126390059f;
ORRA_CPS_CONST float kRec709LumaG = 0.7151686788f;
ORRA_CPS_CONST float kRec709LumaB = 0.0721923154f;

// Published SMPTE ST 2065-1 AP1 (ACEScg) photopic luma coefficients.
ORRA_CPS_CONST float kAcesCgLumaR = 0.2722287168f;
ORRA_CPS_CONST float kAcesCgLumaG = 0.6740817658f;
ORRA_CPS_CONST float kAcesCgLumaB = 0.0536895174f;

// ============================================================================
// Shared C++20 / Metal 3.1 Enumerations & Bit Flags
// ============================================================================

enum PlateColorSpace : uint32_t {
	kPlateColorSpaceRec709 = 0u,
	kPlateColorSpaceAcesCg = 1u,
};

enum PlateCompositeFlags : uint32_t {
	kPlateFlagNone = 0u,
	kPlateFlagCenterSplitLine = 1u << 0u,
	kPlateFlagRoiLoupeInset = 1u << 1u,
	kPlateFlagAmplifiedHeatmapPanel = 1u << 2u,
	kPlateFlagLinearInput = 1u << 3u,
	kPlateFlagHighlightRoiBox = 1u << 4u,
};

enum PlateRoiReduceFlags : uint32_t {
	kRoiReduceFlagNone = 0u,
	kRoiReduceFlagScale255 = 1u << 0u,
	kRoiReduceFlagIncludeEdges = 1u << 1u,
};

enum PlateShimmerFlags : uint32_t {
	kShimmerFlagNone = 0u,
	kShimmerFlagScale255 = 1u << 0u,
	kShimmerFlagApplyMotionOffset = 1u << 1u,
	kShimmerFlagWriteDebugMap = 1u << 2u,
};

// ============================================================================
// Shared C++20 / Metal 3.1 POD Structs (Exact Byte-for-Byte Cross-Boundary ABI)
// ============================================================================

struct PlateRgb3 {
	float r;
	float g;
	float b;
};

struct alignas( 16 ) RoiRect {
	uint32_t x ORRA_CPS_INIT( 0u );
	uint32_t y ORRA_CPS_INIT( 0u );
	uint32_t width ORRA_CPS_INIT( 0u );
	uint32_t height ORRA_CPS_INIT( 0u );

#ifndef __METAL_VERSION__
	[[nodiscard]] constexpr bool empty() const noexcept { return width == 0u || height == 0u; }
	[[nodiscard]] constexpr uint32_t right() const noexcept { return x + width; }
	[[nodiscard]] constexpr uint32_t bottom() const noexcept { return y + height; }
	[[nodiscard]] constexpr uint64_t pixelCount() const noexcept {
		return static_cast<uint64_t>( width ) * static_cast<uint64_t>( height );
	}
	[[nodiscard]] constexpr bool operator==( const RoiRect& ) const noexcept = default;

	[[nodiscard]] constexpr RoiRect clamped( uint32_t maxWidth, uint32_t maxHeight ) const noexcept {
		if ( x >= maxWidth || y >= maxHeight || width == 0u || height == 0u ) {
			return RoiRect{ 0u, 0u, 0u, 0u };
		}
		const uint32_t availW = maxWidth - x;
		const uint32_t availH = maxHeight - y;
		return RoiRect{ x, y, width < availW ? width : availW, height < availH ? height : availH };
	}

	[[nodiscard]] constexpr RoiRect padded( uint32_t padPx, uint32_t maxWidth,
											uint32_t maxHeight ) const noexcept {
		if ( empty() || maxWidth == 0u || maxHeight == 0u ) {
			return RoiRect{ 0u, 0u, 0u, 0u };
		}
		const uint32_t nx = ( x > padPx ) ? ( x - padPx ) : 0u;
		const uint32_t ny = ( y > padPx ) ? ( y - padPx ) : 0u;
		const uint64_t r64 = static_cast<uint64_t>( x ) + static_cast<uint64_t>( width ) + padPx;
		const uint64_t b64 = static_cast<uint64_t>( y ) + static_cast<uint64_t>( height ) + padPx;
		const uint32_t nr = ( r64 < static_cast<uint64_t>( maxWidth ) ) ? static_cast<uint32_t>( r64 ) : maxWidth;
		const uint32_t nb =
			( b64 < static_cast<uint64_t>( maxHeight ) ) ? static_cast<uint32_t>( b64 ) : maxHeight;
		if ( nr <= nx || nb <= ny ) {
			return RoiRect{ 0u, 0u, 0u, 0u };
		}
		return RoiRect{ nx, ny, nr - nx, nb - ny };
	}
#endif
};
static_assert( sizeof( RoiRect ) == 16u, "RoiRect ABI must be 16 bytes" );
static_assert( alignof( RoiRect ) == 16u, "RoiRect ABI must be 16-byte aligned" );

// Shared uniform packet for side-by-side plate composition (112 bytes).
struct alignas( 16 ) PlateCompositeUniforms {
	uint32_t panelWidth ORRA_CPS_INIT( 0u );
	uint32_t panelHeight ORRA_CPS_INIT( 0u );
	uint32_t outputWidth ORRA_CPS_INIT( 0u );
	uint32_t outputHeight ORRA_CPS_INIT( 0u );
	uint32_t flags ORRA_CPS_INIT( kPlateFlagCenterSplitLine );
	uint32_t colorSpace ORRA_CPS_INIT( kPlateColorSpaceRec709 );
	uint32_t splitLineWidthPx ORRA_CPS_INIT( 2u );
	uint32_t loupeZoom ORRA_CPS_INIT( 2u );
	float heatmapGain ORRA_CPS_INIT( 8.0f );
	uint32_t referenceFrameIndex ORRA_CPS_INIT( 0u );
	uint32_t engineFrameIndex ORRA_CPS_INIT( 0u );
	uint32_t reserved0 ORRA_CPS_INIT( 0u );
	RoiRect loupeSourceRoi ORRA_CPS_INIT( {} );
	RoiRect loupeDestLeft ORRA_CPS_INIT( {} );
	RoiRect loupeDestRight ORRA_CPS_INIT( {} );
	float splitLineR ORRA_CPS_INIT( 1.0f );
	float splitLineG ORRA_CPS_INIT( 1.0f );
	float splitLineB ORRA_CPS_INIT( 1.0f );
	float splitLineA ORRA_CPS_INIT( 1.0f );
};
static_assert( sizeof( PlateCompositeUniforms ) == 112u, "PlateCompositeUniforms ABI must be 112 bytes" );
static_assert( alignof( PlateCompositeUniforms ) == 16u,
			   "PlateCompositeUniforms ABI must be 16-byte aligned" );

// Shared uniform packet for threadgroup-reduced ROI pixel error auditing (48 bytes).
struct alignas( 16 ) PlateRoiReduceUniforms {
	uint32_t imageWidth ORRA_CPS_INIT( 0u );
	uint32_t imageHeight ORRA_CPS_INIT( 0u );
	uint32_t colorSpace ORRA_CPS_INIT( kPlateColorSpaceRec709 );
	uint32_t flags ORRA_CPS_INIT( kRoiReduceFlagIncludeEdges );
	RoiRect roi ORRA_CPS_INIT( {} );
	float valueScale ORRA_CPS_INIT( 1.0f );
	float exactMatchTolerance ORRA_CPS_INIT( 1.0e-6f );
	uint32_t tileGridX ORRA_CPS_INIT( 0u );
	uint32_t tileGridY ORRA_CPS_INIT( 0u );
};
static_assert( sizeof( PlateRoiReduceUniforms ) == 48u, "PlateRoiReduceUniforms ABI must be 48 bytes" );
static_assert( alignof( PlateRoiReduceUniforms ) == 16u,
			   "PlateRoiReduceUniforms ABI must be 16-byte aligned" );

// Per-threadgroup reduction tile output for ROI error & shared edge energy (128 bytes).
// 32 SIMD-group slots in threadgroup SRAM = 4096 B (4.0 KiB <= 8 KiB budget).
struct alignas( 16 ) PlateRoiReduceTileResult {
	float sumAbsErrR ORRA_CPS_INIT( 0.0f );
	float sumAbsErrG ORRA_CPS_INIT( 0.0f );
	float sumAbsErrB ORRA_CPS_INIT( 0.0f );
	float sumAbsErrLuma ORRA_CPS_INIT( 0.0f );

	float sumSqErrR ORRA_CPS_INIT( 0.0f );
	float sumSqErrG ORRA_CPS_INIT( 0.0f );
	float sumSqErrB ORRA_CPS_INIT( 0.0f );
	float sumSqErrLuma ORRA_CPS_INIT( 0.0f );

	float sumLR ORRA_CPS_INIT( 0.0f );
	float sumLG ORRA_CPS_INIT( 0.0f );
	float sumLB ORRA_CPS_INIT( 0.0f );
	float sumLumaL ORRA_CPS_INIT( 0.0f );

	float sumRR ORRA_CPS_INIT( 0.0f );
	float sumRG ORRA_CPS_INIT( 0.0f );
	float sumRB ORRA_CPS_INIT( 0.0f );
	float sumLumaR ORRA_CPS_INIT( 0.0f );

	float sumLumaLSq ORRA_CPS_INIT( 0.0f );
	float sumLumaRSq ORRA_CPS_INIT( 0.0f );
	float sumLumaLR ORRA_CPS_INIT( 0.0f );
	float sharedEdgeEnergySum ORRA_CPS_INIT( 0.0f );

	float maxAbsErrRgb ORRA_CPS_INIT( 0.0f );
	float maxAbsErrLuma ORRA_CPS_INIT( 0.0f );
	float minLumaL ORRA_CPS_INIT( 0.0f );
	float maxLumaL ORRA_CPS_INIT( 0.0f );

	float minLumaR ORRA_CPS_INIT( 0.0f );
	float maxLumaR ORRA_CPS_INIT( 0.0f );
	float sumSignedDiffR ORRA_CPS_INIT( 0.0f );
	float sumSignedDiffG ORRA_CPS_INIT( 0.0f );

	float sumSignedDiffB ORRA_CPS_INIT( 0.0f );
	uint32_t pixelCount ORRA_CPS_INIT( 0u );
	uint32_t exactPixelCount ORRA_CPS_INIT( 0u );
	uint32_t edgePixelCount ORRA_CPS_INIT( 0u );
};
static_assert( sizeof( PlateRoiReduceTileResult ) == 128u, "PlateRoiReduceTileResult ABI must be 128 bytes" );
static_assert( alignof( PlateRoiReduceTileResult ) == 16u,
			   "PlateRoiReduceTileResult ABI must be 16-byte aligned" );

// Shared uniform packet for 3-frame temporal shimmer & shared gradient energy (64 bytes).
struct alignas( 16 ) PlateTemporalShimmerUniforms {
	uint32_t imageWidth ORRA_CPS_INIT( 0u );
	uint32_t imageHeight ORRA_CPS_INIT( 0u );
	uint32_t colorSpace ORRA_CPS_INIT( kPlateColorSpaceRec709 );
	uint32_t flags ORRA_CPS_INIT( kShimmerFlagNone );
	RoiRect roi ORRA_CPS_INIT( {} );
	float prevMotionOffsetX ORRA_CPS_INIT( 0.0f );
	float prevMotionOffsetY ORRA_CPS_INIT( 0.0f );
	float nextMotionOffsetX ORRA_CPS_INIT( 0.0f );
	float nextMotionOffsetY ORRA_CPS_INIT( 0.0f );
	float valueScale ORRA_CPS_INIT( 1.0f );
	uint32_t tileGridX ORRA_CPS_INIT( 0u );
	uint32_t tileGridY ORRA_CPS_INIT( 0u );
	uint32_t reserved0 ORRA_CPS_INIT( 0u );
};
static_assert( sizeof( PlateTemporalShimmerUniforms ) == 64u,
			   "PlateTemporalShimmerUniforms ABI must be 64 bytes" );
static_assert( alignof( PlateTemporalShimmerUniforms ) == 16u,
			   "PlateTemporalShimmerUniforms ABI must be 16-byte aligned" );

// Per-threadgroup reduction tile output for temporal shimmer analysis (48 bytes).
// 32 SIMD-group slots in threadgroup SRAM = 1536 B (1.5 KiB <= 8 KiB budget).
struct alignas( 16 ) PlateTemporalShimmerTileResult {
	float sumShimmer ORRA_CPS_INIT( 0.0f );
	float maxShimmer ORRA_CPS_INIT( 0.0f );
	float sumAlignedDiff ORRA_CPS_INIT( 0.0f );
	float sumRawDiff ORRA_CPS_INIT( 0.0f );

	float sumSharedEdgeEnergy ORRA_CPS_INIT( 0.0f );
	float sumLuma ORRA_CPS_INIT( 0.0f );
	float minLuma ORRA_CPS_INIT( 0.0f );
	float maxLuma ORRA_CPS_INIT( 0.0f );

	uint32_t pixelCount ORRA_CPS_INIT( 0u );
	uint32_t edgePixelCount ORRA_CPS_INIT( 0u );
	uint32_t reserved0 ORRA_CPS_INIT( 0u );
	uint32_t reserved1 ORRA_CPS_INIT( 0u );
};
static_assert( sizeof( PlateTemporalShimmerTileResult ) == 48u,
			   "PlateTemporalShimmerTileResult ABI must be 48 bytes" );
static_assert( alignof( PlateTemporalShimmerTileResult ) == 16u,
			   "PlateTemporalShimmerTileResult ABI must be 16-byte aligned" );

// ============================================================================
// Portable Dual C++20 / Metal 3.1 Colorimetric & Heatmap Math
// ============================================================================

ORRA_CPS_NODISCARD ORRA_CPS_INLINE float cpsClampF( float x, float lo, float hi ) {
	return ( x < lo ) ? lo : ( ( x > hi ) ? hi : x );
}

ORRA_CPS_NODISCARD ORRA_CPS_INLINE float cpsAbsF( float x ) {
	return ( x < 0.0f ) ? -x : x;
}

ORRA_CPS_NODISCARD ORRA_CPS_INLINE float cpsMaxF( float a, float b ) {
	return ( a > b ) ? a : b;
}

ORRA_CPS_NODISCARD ORRA_CPS_INLINE float cpsMinF( float a, float b ) {
	return ( a < b ) ? a : b;
}

ORRA_CPS_NODISCARD ORRA_CPS_INLINE float cpsLuma( float r, float g, float b, uint32_t colorSpace ) {
	ORRA_CPS_NO_FP_CONTRACT
	if ( colorSpace == kPlateColorSpaceAcesCg ) {
		return ( r * kAcesCgLumaR ) + ( g * kAcesCgLumaG ) + ( b * kAcesCgLumaB );
	}
	return ( r * kRec709LumaR ) + ( g * kRec709LumaG ) + ( b * kRec709LumaB );
}

// Monotonic 5-stop perceptual heatmap ramp (0.0 -> pure black, 1.0 -> hot yellow-white).
ORRA_CPS_NODISCARD ORRA_CPS_INLINE PlateRgb3 cpsPerceptualHeatmapRgb( float normalizedErr ) {
	ORRA_CPS_NO_FP_CONTRACT
	const float t = cpsClampF( normalizedErr, 0.0f, 1.0f );
	PlateRgb3 out;
	if ( t <= 0.25f ) {
		const float u = t * 4.0f;
		out.r = 0.20f * u;
		out.g = 0.05f * u;
		out.b = 0.55f * u;
	} else if ( t <= 0.50f ) {
		const float u = ( t - 0.25f ) * 4.0f;
		out.r = 0.20f + ( 0.68f * u );
		out.g = 0.05f + ( 0.12f * u );
		out.b = 0.55f - ( 0.20f * u );
	} else if ( t <= 0.75f ) {
		const float u = ( t - 0.50f ) * 4.0f;
		out.r = 0.88f + ( 0.12f * u );
		out.g = 0.17f + ( 0.48f * u );
		out.b = 0.35f - ( 0.30f * u );
	} else {
		const float u = ( t - 0.75f ) * 4.0f;
		out.r = 1.00f;
		out.g = 0.65f + ( 0.35f * u );
		out.b = 0.05f + ( 0.85f * u );
	}
	return out;
}

// ============================================================================
// Pure C++20 Host Contracts, Mirrored Config, Cadence & Audit Data Structures
// ============================================================================

#ifndef __METAL_VERSION__

inline constexpr uint32_t kCaptureStudioSchemaVersion = 1u;
inline constexpr uint32_t kMaxReduceThreadgroupThreads = 256u;
inline constexpr float kSqrt6F = 2.4494897427831781f;

static_assert( std::is_trivially_copyable_v<RoiRect>, "RoiRect must be trivially copyable" );
static_assert( std::is_trivially_copyable_v<PlateCompositeUniforms>,
			   "PlateCompositeUniforms must be trivially copyable" );
static_assert( std::is_trivially_copyable_v<PlateRoiReduceUniforms>,
			   "PlateRoiReduceUniforms must be trivially copyable" );
static_assert( std::is_trivially_copyable_v<PlateRoiReduceTileResult>,
			   "PlateRoiReduceTileResult must be trivially copyable" );
static_assert( std::is_trivially_copyable_v<PlateTemporalShimmerUniforms>,
			   "PlateTemporalShimmerUniforms must be trivially copyable" );
static_assert( std::is_trivially_copyable_v<PlateTemporalShimmerTileResult>,
			   "PlateTemporalShimmerTileResult must be trivially copyable" );

// ============================================================================
// Status Codes & Typed Result Model
// ============================================================================

enum class CaptureStudioStatus : uint8_t {
	Ok = 0u,
	InvalidArgument,
	PolicyRejected,
	DisabledByConfig,
	IoError,
	CadenceError,
	GpuUnavailable,
	GpuCompileError,
	GpuExecutionError,
	AuditFailed,
};

[[nodiscard]] constexpr std::string_view captureStudioStatusName( CaptureStudioStatus status ) noexcept {
	switch ( status ) {
		case CaptureStudioStatus::Ok:
			return "Ok";
		case CaptureStudioStatus::InvalidArgument:
			return "InvalidArgument";
		case CaptureStudioStatus::PolicyRejected:
			return "PolicyRejected";
		case CaptureStudioStatus::DisabledByConfig:
			return "DisabledByConfig";
		case CaptureStudioStatus::IoError:
			return "IoError";
		case CaptureStudioStatus::CadenceError:
			return "CadenceError";
		case CaptureStudioStatus::GpuUnavailable:
			return "GpuUnavailable";
		case CaptureStudioStatus::GpuCompileError:
			return "GpuCompileError";
		case CaptureStudioStatus::GpuExecutionError:
			return "GpuExecutionError";
		case CaptureStudioStatus::AuditFailed:
			return "AuditFailed";
	}
	return "Unknown";
}

struct CaptureStudioError {
	CaptureStudioStatus status = CaptureStudioStatus::Ok;
	std::string context{};
	std::string message{};

	[[nodiscard]] std::string format() const {
		std::ostringstream oss;
		oss << '[' << captureStudioStatusName( status ) << ']';
		if ( !context.empty() ) {
			oss << ' ' << context << ':';
		}
		if ( !message.empty() ) {
			oss << ' ' << message;
		}
		return oss.str();
	}
};

template <class T> using CaptureStudioResult = engine::fx::Result<T, CaptureStudioError>;

template <class T> [[nodiscard]] inline CaptureStudioResult<T> captureOk( T value ) {
	return CaptureStudioResult<T>::success( std::move( value ) );
}

template <class T> [[nodiscard]] inline CaptureStudioResult<T> captureErr( CaptureStudioError error ) {
	return CaptureStudioResult<T>::failure( std::move( error ) );
}

template <class T>
[[nodiscard]] inline CaptureStudioResult<T> captureErr( CaptureStudioStatus status, std::string context,
														std::string message ) {
	return CaptureStudioResult<T>::failure(
		CaptureStudioError{ status, std::move( context ), std::move( message ) } );
}

// ============================================================================
// Declarative Capture Modes & Enum String Helpers
// ============================================================================

enum class CaptureCameraRigMode : uint8_t {
	LockedSingleAngle = 0u,
	MultiAngleTurntable = 1u,
	OrthographicTrueSide = 2u,
	OrbitInspect = 3u,
	TrackingFollow = 4u,
};

[[nodiscard]] constexpr std::string_view captureCameraRigModeName( CaptureCameraRigMode mode ) noexcept {
	switch ( mode ) {
		case CaptureCameraRigMode::LockedSingleAngle:
			return "locked_single_angle";
		case CaptureCameraRigMode::MultiAngleTurntable:
			return "multi_angle_turntable";
		case CaptureCameraRigMode::OrthographicTrueSide:
			return "orthographic_true_side";
		case CaptureCameraRigMode::OrbitInspect:
			return "orbit_inspect";
		case CaptureCameraRigMode::TrackingFollow:
			return "tracking_follow";
	}
	return "unknown";
}

enum class CaptureColorMode : uint8_t {
	DryLinearRgb = 0u,
	DryDisplaySrgb = 1u,
	DryDisplayRec709 = 2u,
	ExplicitGradedFixture = 3u,
	ExplicitWetFixture = 4u,
};

[[nodiscard]] constexpr bool isDryUngradedColorMode( CaptureColorMode mode ) noexcept {
	return mode == CaptureColorMode::DryLinearRgb || mode == CaptureColorMode::DryDisplaySrgb ||
		   mode == CaptureColorMode::DryDisplayRec709;
}

[[nodiscard]] constexpr std::string_view captureColorModeName( CaptureColorMode mode ) noexcept {
	switch ( mode ) {
		case CaptureColorMode::DryLinearRgb:
			return "dry_linear_rgb";
		case CaptureColorMode::DryDisplaySrgb:
			return "dry_display_srgb";
		case CaptureColorMode::DryDisplayRec709:
			return "dry_display_rec709";
		case CaptureColorMode::ExplicitGradedFixture:
			return "explicit_graded_fixture";
		case CaptureColorMode::ExplicitWetFixture:
			return "explicit_wet_fixture";
	}
	return "unknown";
}

enum class CaptureOutputFormat : uint8_t {
	ProRes4444 = 0u,
	PngSequence = 1u,
	ExrLinearSequence = 2u,
};

[[nodiscard]] constexpr std::string_view captureOutputFormatName( CaptureOutputFormat fmt ) noexcept {
	switch ( fmt ) {
		case CaptureOutputFormat::ProRes4444:
			return "prores4444";
		case CaptureOutputFormat::PngSequence:
			return "png";
		case CaptureOutputFormat::ExrLinearSequence:
			return "exr";
	}
	return "unknown";
}

[[nodiscard]] constexpr std::string_view plateColorSpaceName( PlateColorSpace cs ) noexcept {
	switch ( cs ) {
		case kPlateColorSpaceRec709:
			return "rec709";
		case kPlateColorSpaceAcesCg:
			return "acescg";
	}
	return "unknown";
}

// ============================================================================
// Generic 3D Vector & Motion / Contact Audit Thresholds
// ============================================================================

struct Vec3f {
	float x = 0.0f;
	float y = 0.0f;
	float z = 0.0f;

	[[nodiscard]] constexpr bool operator==( const Vec3f& ) const noexcept = default;
	[[nodiscard]] constexpr Vec3f operator+( const Vec3f& rhs ) const noexcept {
		return Vec3f{ x + rhs.x, y + rhs.y, z + rhs.z };
	}
	[[nodiscard]] constexpr Vec3f operator-( const Vec3f& rhs ) const noexcept {
		return Vec3f{ x - rhs.x, y - rhs.y, z - rhs.z };
	}
	[[nodiscard]] constexpr Vec3f operator*( float s ) const noexcept {
		return Vec3f{ x * s, y * s, z * s };
	}
	[[nodiscard]] static constexpr double dot( const Vec3f& a, const Vec3f& b ) noexcept {
		return static_cast<double>( a.x ) * static_cast<double>( b.x ) +
			   static_cast<double>( a.y ) * static_cast<double>( b.y ) +
			   static_cast<double>( a.z ) * static_cast<double>( b.z );
	}
	[[nodiscard]] double length() const noexcept {
		return std::sqrt( dot( *this, *this ) );
	}
	[[nodiscard]] double lengthXy() const noexcept {
		return std::hypot( static_cast<double>( x ), static_cast<double>( y ) );
	}
};
static_assert( std::is_trivially_copyable_v<Vec3f>, "Vec3f must be trivially copyable" );

struct MotionAuditThresholds {
	double sampleRateHz = 60.0;
	double maxContactSlipCm = 1.0;
	double maxFloorPenetrationCm = 0.5;
	double maxAngularSnapDegPerFrame = 25.0;
	double minContralateralCorrelation = 0.5;
	double maxIpsilateralCorrelation = -0.35;
	double maxTransitionPositionJumpCm = 1.5;
	double maxTransitionVelocityJumpCmPerSec = 45.0;
	uint32_t minSteadySpanFrames = 30u;
	double minTravelSpeedCmPerSec = 40.0;
	double maxVerticalFlightSpeedCmPerSec = 30.0;

	[[nodiscard]] bool operator==( const MotionAuditThresholds& ) const noexcept = default;
};

// ============================================================================
// Strict Mirrored Engine Configuration Schema
//   Engine/Diagnostics/CaptureAndPlateStudio ->
//   Engine/Config/Diagnostics/capture_and_plate_studio_config.json
// ============================================================================

struct CaptureAndPlateStudioConfig {
	uint32_t schemaVersion = kCaptureStudioSchemaVersion;
	bool enabled = true;
	uint32_t targetFps = 60u;
	uint32_t referenceHoldFps = 24u;
	bool dryRgbLinear = false;
	bool dryRgbDisplay = true;
	bool requireDryUngradedDefault = true;
	bool allowWetOrGradedFixtureOverride = false;
	PlateColorSpace defaultColorSpace = kPlateColorSpaceRec709;
	CaptureOutputFormat defaultOutputFormat = CaptureOutputFormat::PngSequence;
	bool enableProRes4444Output = true;
	bool enablePngOutput = true;
	bool enableExrOutput = true;
	uint32_t archivePreviousCount = 1u;
	std::string archiveDirectoryName = "Previous";
	uint32_t roiCropPaddingPx = 8u;
	uint32_t splitLineWidthPx = 2u;
	uint32_t loupeZoomFactor = 2u;
	float heatmapGain = 8.0f;
	double maxTemporalFlickerIndex = 2.5;
	double minSharedEdgeEnergy = 0.01;
	uint32_t ssimWindowRadius = 3u;
	double ssimK1 = 0.01;
	double ssimK2 = 0.03;
	double ssimPassThreshold = 0.985;
	double psnrPassDb = 40.0;
	double maxMae = 0.015;
	double maxRmse = 0.025;
	double maxP99AbsDiff = 0.04;
	double maxAbsDiff = 0.08;
	double maxContactSlipCm = 1.0;
	double maxFloorPenetrationCm = 0.5;
	double maxAngularSnapDegPerFrame = 25.0;
	double minContralateralPhaseCorrelation = 0.5;
	double maxIpsilateralPhaseCorrelation = -0.35;
	double maxTransitionPositionJumpCm = 1.5;
	double maxTransitionVelocityJumpCmPerSec = 45.0;
	uint32_t minSteadySpanFrames = 30u;
	uint32_t gpuThreadgroupWidth = 16u;
	uint32_t gpuThreadgroupHeight = 16u;

	[[nodiscard]] bool operator==( const CaptureAndPlateStudioConfig& ) const = default;

	[[nodiscard]] MotionAuditThresholds toMotionAuditThresholds() const noexcept {
		MotionAuditThresholds t{};
		t.sampleRateHz = static_cast<double>( targetFps > 0u ? targetFps : 60u );
		t.maxContactSlipCm = maxContactSlipCm;
		t.maxFloorPenetrationCm = maxFloorPenetrationCm;
		t.maxAngularSnapDegPerFrame = maxAngularSnapDegPerFrame;
		t.minContralateralCorrelation = minContralateralPhaseCorrelation;
		t.maxIpsilateralCorrelation = maxIpsilateralPhaseCorrelation;
		t.maxTransitionPositionJumpCm = maxTransitionPositionJumpCm;
		t.maxTransitionVelocityJumpCmPerSec = maxTransitionVelocityJumpCmPerSec;
		t.minSteadySpanFrames = minSteadySpanFrames;
		return t;
	}

	[[nodiscard]] bool isOutputFormatEnabled( CaptureOutputFormat fmt ) const noexcept {
		switch ( fmt ) {
			case CaptureOutputFormat::ProRes4444:
				return enableProRes4444Output;
			case CaptureOutputFormat::PngSequence:
				return enablePngOutput;
			case CaptureOutputFormat::ExrLinearSequence:
				return enableExrOutput;
		}
		return false;
	}

	[[nodiscard]] static engine::core::ConfigResult<CaptureAndPlateStudioConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		CaptureAndPlateStudioConfig cfg{};
		cfg.schemaVersion = r.requireSchemaVersion( kCaptureStudioSchemaVersion );
		cfg.enabled = r.requireBool( "enabled" );
		cfg.targetFps = r.requireUint( "target_fps", 1u, 1000u );
		cfg.referenceHoldFps = r.requireUint( "reference_hold_fps", 1u, 1000u );
		cfg.dryRgbLinear = r.requireBool( "dry_rgb_linear" );
		cfg.dryRgbDisplay = r.requireBool( "dry_rgb_display" );
		cfg.requireDryUngradedDefault = r.requireBool( "require_dry_ungraded_default" );
		cfg.allowWetOrGradedFixtureOverride = r.requireBool( "allow_wet_or_graded_fixture_override" );

		const std::string csStr = r.requireString( "default_color_space", false );
		if ( r.ok() ) {
			if ( csStr == "rec709" ) {
				cfg.defaultColorSpace = kPlateColorSpaceRec709;
			} else if ( csStr == "acescg" ) {
				cfg.defaultColorSpace = kPlateColorSpaceAcesCg;
			} else {
				r.fail( engine::core::ConfigErrorCode::RangeViolation, "default_color_space",
						"expected 'rec709' or 'acescg'" );
			}
		}

		const std::string fmtStr = r.requireString( "default_output_format", false );
		if ( r.ok() ) {
			if ( fmtStr == "prores4444" ) {
				cfg.defaultOutputFormat = CaptureOutputFormat::ProRes4444;
			} else if ( fmtStr == "png" ) {
				cfg.defaultOutputFormat = CaptureOutputFormat::PngSequence;
			} else if ( fmtStr == "exr" ) {
				cfg.defaultOutputFormat = CaptureOutputFormat::ExrLinearSequence;
			} else {
				r.fail( engine::core::ConfigErrorCode::RangeViolation, "default_output_format",
						"expected 'prores4444', 'png', or 'exr'" );
			}
		}

		cfg.enableProRes4444Output = r.requireBool( "enable_prores4444_output" );
		cfg.enablePngOutput = r.requireBool( "enable_png_output" );
		cfg.enableExrOutput = r.requireBool( "enable_exr_output" );
		cfg.archivePreviousCount = r.requireUint( "archive_previous_count", 0u, 64u );
		cfg.archiveDirectoryName = r.requireString( "archive_directory_name", false );
		if ( r.ok() ) {
			const bool unsafeDir = cfg.archiveDirectoryName.find( '/' ) != std::string::npos ||
								   cfg.archiveDirectoryName.find( '\\' ) != std::string::npos ||
								   cfg.archiveDirectoryName.find( ".." ) != std::string::npos ||
								   cfg.archiveDirectoryName == ".";
			if ( unsafeDir ) {
				r.fail( engine::core::ConfigErrorCode::RangeViolation, "archive_directory_name",
						"must be a single relative directory name without path separators or '..'" );
			}
		}

		cfg.roiCropPaddingPx = r.requireUint( "roi_crop_padding_px", 0u, 512u );
		cfg.splitLineWidthPx = r.requireUint( "split_line_width_px", 0u, 32u );
		cfg.loupeZoomFactor = r.requireUint( "loupe_zoom_factor", 1u, 16u );
		cfg.heatmapGain = r.requireFloat( "heatmap_gain", 0.25f, 256.0f );
		cfg.maxTemporalFlickerIndex = r.requireDouble( "max_temporal_flicker_index", 0.0, 255.0 );
		cfg.minSharedEdgeEnergy = r.requireDouble( "min_shared_edge_energy", 0.0, 1000.0 );
		cfg.ssimWindowRadius = r.requireUint( "ssim_window_radius", 1u, 15u );
		cfg.ssimK1 = r.requireDouble( "ssim_k1", 1.0e-6, 1.0 );
		cfg.ssimK2 = r.requireDouble( "ssim_k2", 1.0e-6, 1.0 );
		cfg.ssimPassThreshold = r.requireDouble( "ssim_pass_threshold", 0.0, 1.0 );
		cfg.psnrPassDb = r.requireDouble( "psnr_pass_db", 0.0, 999.0 );
		cfg.maxMae = r.requireDouble( "max_mae", 0.0, 255.0 );
		cfg.maxRmse = r.requireDouble( "max_rmse", 0.0, 255.0 );
		cfg.maxP99AbsDiff = r.requireDouble( "max_p99_abs_diff", 0.0, 255.0 );
		cfg.maxAbsDiff = r.requireDouble( "max_abs_diff", 0.0, 255.0 );
		cfg.maxContactSlipCm = r.requireDouble( "max_contact_slip_cm", 0.0, 1000.0 );
		cfg.maxFloorPenetrationCm = r.requireDouble( "max_floor_penetration_cm", 0.0, 1000.0 );
		cfg.maxAngularSnapDegPerFrame = r.requireDouble( "max_angular_snap_deg_per_frame", 0.0, 360.0 );
		cfg.minContralateralPhaseCorrelation =
			r.requireDouble( "min_contralateral_phase_correlation", -1.0, 1.0 );
		cfg.maxIpsilateralPhaseCorrelation =
			r.requireDouble( "max_ipsilateral_phase_correlation", -1.0, 1.0 );
		cfg.maxTransitionPositionJumpCm = r.requireDouble( "max_transition_position_jump_cm", 0.0, 1000.0 );
		cfg.maxTransitionVelocityJumpCmPerSec =
			r.requireDouble( "max_transition_velocity_jump_cm_per_sec", 0.0, 100000.0 );
		cfg.minSteadySpanFrames = r.requireUint( "min_steady_span_frames", 4u, 100000u );
		cfg.gpuThreadgroupWidth = r.requireUint( "gpu_threadgroup_width", 1u, 32u );
		cfg.gpuThreadgroupHeight = r.requireUint( "gpu_threadgroup_height", 1u, 32u );

		if ( r.ok() && cfg.enabled && !cfg.dryRgbLinear && !cfg.dryRgbDisplay ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "dry_rgb_display",
					"at least one of dry_rgb_linear or dry_rgb_display must be enabled" );
		}
		if ( r.ok() && ( cfg.gpuThreadgroupWidth * cfg.gpuThreadgroupHeight ) > kMaxReduceThreadgroupThreads ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "gpu_threadgroup_width",
					"gpu_threadgroup_width * gpu_threadgroup_height must be <= 256 to respect threadgroup SRAM" );
		}
		if ( r.ok() && cfg.minContralateralPhaseCorrelation < cfg.maxIpsilateralPhaseCorrelation ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "min_contralateral_phase_correlation",
					"min_contralateral_phase_correlation must be >= max_ipsilateral_phase_correlation" );
		}
		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<CaptureAndPlateStudioConfig>( std::move( st ).error() );
		}
		return engine::core::configOk<CaptureAndPlateStudioConfig>( std::move( cfg ) );
	}

	[[nodiscard]] static engine::core::ConfigResult<const CaptureAndPlateStudioConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<CaptureAndPlateStudioConfig>( "Diagnostics/CaptureAndPlateStudio" );
	}
};

// ============================================================================
// Declarative Capture Shot Specification & Synchronized Telemetry Contract
// ============================================================================

struct CaptureCameraPose {
	std::string angleLabel = "main";
	Vec3f positionCm{ 0.0f, -250.0f, 140.0f };
	Vec3f targetCm{ 0.0f, 0.0f, 120.0f };
	Vec3f upAxis{ 0.0f, 0.0f, 1.0f };
	float verticalFovDeg = 35.0f;
	bool orthographic = false;
};

struct NamedRoiCrop {
	std::string name{};
	RoiRect rect{};
};

struct CaptureShotSpec {
	std::string shotName{};
	std::string subjectId{};
	CaptureCameraRigMode cameraRigMode = CaptureCameraRigMode::LockedSingleAngle;
	CaptureColorMode colorMode = CaptureColorMode::DryDisplaySrgb;
	CaptureOutputFormat outputFormat = CaptureOutputFormat::PngSequence;
	PlateColorSpace colorSpace = kPlateColorSpaceRec709;
	bool explicitFixtureOverride = false;
	std::string fixtureName{};
	uint32_t width = 1024u;
	uint32_t height = 1024u;
	uint32_t targetFps = 60u;
	uint32_t referenceFps = 24u;
	uint32_t referenceFrameStart = 0u;
	uint32_t referenceFrameCount = 0u;
	uint32_t engineFrameCount = 0u;
	bool recordSynchronizedTelemetry = true;
	bool rotatePreviousArchive = true;
	uint32_t archivePreviousCount = 1u;
	std::vector<CaptureCameraPose> cameraAngles{};
	std::vector<NamedRoiCrop> roiCrops{};
	std::string outputDirectory{};
	std::string referenceSequenceDir{};
	std::string engineSequenceDir{};
};

struct SynchronizedFrameTelemetryRecord {
	uint32_t engineFrameIndex = 0u;
	uint32_t referenceFrameIndex = 0u;
	double presentationTimeSec = 0.0;
	uint32_t cameraAngleIndex = 0u;
	Vec3f subjectRootPositionCm{};
	Vec3f subjectRootVelocityCmPerSec{};
	std::string stateLabel{};
	bool isTransitionBoundary = false;
};

// ============================================================================
// Exact Rational Presentation-Time Plate Cadence Mapper (e.g., 24 fps on 60 fps)
// ============================================================================

struct PlateCadenceEntry {
	uint32_t outputFrameIndex = 0u;
	uint32_t referenceFrameIndex = 0u;
	uint32_t holdStepIndex = 0u;
	uint32_t holdDurationFrames = 1u;
	uint64_t ptsNum = 0u;
	uint64_t ptsDen = 60u;
	double presentationTimeSec = 0.0;
	double referencePresentationTimeSec = 0.0;
	bool isNewReferenceExposure = true;

	[[nodiscard]] bool operator==( const PlateCadenceEntry& ) const noexcept = default;
};

struct PlateCadenceMapper {
	uint32_t referenceFps = 24u;
	uint32_t targetFps = 60u;
	uint32_t referenceFrameStart = 0u;
	uint32_t referenceFrameCount = 0u;

	[[nodiscard]] constexpr bool valid() const noexcept {
		return referenceFps > 0u && targetFps > 0u;
	}

	// Exact rational hold mapping: refIdx = floor((outIdx * refFps) / targetFps), zero drift, zero blend.
	[[nodiscard]] constexpr uint32_t mapOutputToRawReferenceIndex( uint32_t outIdx ) const noexcept {
		if ( !valid() ) {
			return 0u;
		}
		const uint64_t raw =
			( static_cast<uint64_t>( outIdx ) * static_cast<uint64_t>( referenceFps ) ) /
			static_cast<uint64_t>( targetFps );
		if ( referenceFrameCount > 0u && raw >= static_cast<uint64_t>( referenceFrameCount ) ) {
			return referenceFrameCount - 1u;
		}
		return static_cast<uint32_t>( raw );
	}

	[[nodiscard]] constexpr uint32_t mapOutputToReferenceIndex( uint32_t outIdx ) const noexcept {
		return referenceFrameStart + mapOutputToRawReferenceIndex( outIdx );
	}

	[[nodiscard]] constexpr uint32_t expectedOutputFrameCount( uint32_t refFrames ) const noexcept {
		if ( !valid() || refFrames == 0u ) {
			return 0u;
		}
		return static_cast<uint32_t>(
			( static_cast<uint64_t>( refFrames ) * static_cast<uint64_t>( targetFps ) ) /
			static_cast<uint64_t>( referenceFps ) );
	}

	[[nodiscard]] PlateCadenceEntry entryAt( uint32_t outIdx ) const noexcept {
		PlateCadenceEntry entry{};
		entry.outputFrameIndex = outIdx;
		if ( !valid() ) {
			return entry;
		}
		const uint64_t refFps64 = static_cast<uint64_t>( referenceFps );
		const uint64_t tgtFps64 = static_cast<uint64_t>( targetFps );
		const uint64_t rawRef = ( static_cast<uint64_t>( outIdx ) * refFps64 ) / tgtFps64;
		const uint32_t clampedRaw =
			( referenceFrameCount > 0u && rawRef >= static_cast<uint64_t>( referenceFrameCount ) )
				? ( referenceFrameCount - 1u )
				: static_cast<uint32_t>( rawRef );

		// Closed-form rational span [firstOut, nextOut) that maps to rawRef.
		const uint64_t firstOut = ( rawRef * tgtFps64 + refFps64 - 1ull ) / refFps64;
		const uint64_t nextOut = ( ( rawRef + 1ull ) * tgtFps64 + refFps64 - 1ull ) / refFps64;
		const uint64_t holdSpan = ( nextOut > firstOut ) ? ( nextOut - firstOut ) : 1ull;
		const uint64_t stepInHold =
			( static_cast<uint64_t>( outIdx ) >= firstOut ) ? ( static_cast<uint64_t>( outIdx ) - firstOut ) : 0ull;

		const uint64_t g = std::gcd( static_cast<uint64_t>( outIdx ), tgtFps64 );
		entry.referenceFrameIndex = referenceFrameStart + clampedRaw;
		entry.holdStepIndex = static_cast<uint32_t>( stepInHold );
		entry.holdDurationFrames = static_cast<uint32_t>( holdSpan );
		entry.ptsNum = ( g > 0ull ) ? ( static_cast<uint64_t>( outIdx ) / g ) : static_cast<uint64_t>( outIdx );
		entry.ptsDen = ( g > 0ull ) ? ( tgtFps64 / g ) : tgtFps64;
		entry.presentationTimeSec = static_cast<double>( outIdx ) / static_cast<double>( targetFps );
		entry.referencePresentationTimeSec =
			static_cast<double>( clampedRaw ) / static_cast<double>( referenceFps );
		entry.isNewReferenceExposure = ( stepInHold == 0ull );
		return entry;
	}

	[[nodiscard]] std::vector<PlateCadenceEntry> buildSchedule( uint32_t outputFrameCount ) const {
		std::vector<PlateCadenceEntry> schedule;
		schedule.reserve( outputFrameCount );
		for ( uint32_t i = 0u; i < outputFrameCount; ++i ) {
			schedule.push_back( entryAt( i ) );
		}
		return schedule;
	}

	// Returns maximum timing drift at exact rational cycle-sync frames (0.0 for drift-free mapping).
	[[nodiscard]] double maxCycleSyncDriftSeconds( uint32_t outputFrameCount ) const noexcept {
		if ( !valid() ) {
			return std::numeric_limits<double>::infinity();
		}
		const uint64_t refFps64 = static_cast<uint64_t>( referenceFps );
		const uint64_t tgtFps64 = static_cast<uint64_t>( targetFps );
		const uint64_t g = std::gcd( refFps64, tgtFps64 );
		const uint64_t cycleOutFrames = tgtFps64 / g;
		const double denom = static_cast<double>( tgtFps64 ) * static_cast<double>( refFps64 );
		double maxDrift = 0.0;
		for ( uint32_t outIdx = 0u; outIdx < outputFrameCount; outIdx += static_cast<uint32_t>( cycleOutFrames ) ) {
			const uint64_t rawRef = static_cast<uint64_t>( mapOutputToRawReferenceIndex( outIdx ) );
			const uint64_t lhs = static_cast<uint64_t>( outIdx ) * refFps64;
			const uint64_t rhs = rawRef * tgtFps64;
			const uint64_t absNum = ( lhs >= rhs ) ? ( lhs - rhs ) : ( rhs - lhs );
			const double drift = static_cast<double>( absNum ) / denom;
			if ( drift > maxDrift ) {
				maxDrift = drift;
			}
		}
		return maxDrift;
	}
};

// ============================================================================
// Generic Motion & Contact Audit Structs
// ============================================================================

enum class LimbChainRole : uint8_t {
	Generic = 0u,
	LeftArm = 1u,
	RightArm = 2u,
	LeftLeg = 3u,
	RightLeg = 4u,
	Spine = 5u,
	Appendage = 6u,
};

struct JointChainSample {
	uint32_t frameIndex = 0u;
	uint32_t chainId = 0u;
	LimbChainRole role = LimbChainRole::Generic;
	Vec3f rootPositionCm{};
	Vec3f midPositionCm{};
	Vec3f tipPositionCm{};
	float primaryJointAngleDeg = 0.0f;
	bool hasExplicitJointAngle = false;
	uint32_t clipSegmentId = 0u;
	bool isTransitionBoundary = false;
};

struct ContactSample {
	uint32_t frameIndex = 0u;
	uint32_t effectorId = 0u;
	Vec3f worldPositionCm{};
	float supportSurfaceHeightCm = 0.0f;
	bool inContact = false;
	bool isTransitionBoundary = false;
};

struct MotionAnomaly {
	std::string category{};
	uint32_t frameIndex = 0u;
	uint32_t entityOrChainId = 0u;
	double measuredValue = 0.0;
	double thresholdValue = 0.0;
	std::string detail{};
};

struct MotionAuditReport {
	bool passed = false;
	uint32_t totalFramesAudited = 0u;
	uint32_t steadySpanCount = 0u;

	double maxContactSlipCm = 0.0;
	uint32_t maxContactSlipFrame = 0u;
	uint32_t maxContactSlipEffectorId = 0u;

	double maxFloorPenetrationCm = 0.0;
	uint32_t maxFloorPenetrationFrame = 0u;
	uint32_t maxFloorPenetrationEffectorId = 0u;

	double maxAngularVelocityDegPerFrame = 0.0;
	uint32_t maxAngularSnapFrame = 0u;
	uint32_t maxAngularSnapChainId = 0u;

	bool hasLimbPhaseMetrics = false;
	double leftArmRightLegCorrelation = 0.0;
	double rightArmLeftLegCorrelation = 0.0;
	double leftArmLeftLegCorrelation = 0.0;
	double rightArmRightLegCorrelation = 0.0;

	uint32_t transitionSeamCount = 0u;
	double maxTransitionPositionJumpCm = 0.0;
	uint32_t maxTransitionPositionJumpFrame = 0u;
	double maxTransitionVelocityJumpCmPerSec = 0.0;
	uint32_t maxTransitionVelocityJumpFrame = 0u;

	std::vector<MotionAnomaly> anomalies{};
};

// ============================================================================
// Generic Optical & Temporal Pixel Audit Structs & Unified Scorecard
// ============================================================================

struct ChannelStats {
	double mean = 0.0;
	double minVal = 0.0;
	double maxVal = 0.0;
	double stdDev = 0.0;
};

struct PixelRoiMetrics {
	std::string roiName{};
	RoiRect roi{};
	PlateColorSpace colorSpace = kPlateColorSpaceRec709;
	double valueScale = 1.0;
	uint64_t pixelCount = 0u;
	uint64_t exactPixelCount = 0u;

	ChannelStats lumaLeft{};
	ChannelStats lumaRight{};
	std::array<ChannelStats, 3> rgbLeft{};
	std::array<ChannelStats, 3> rgbRight{};
	std::array<double, 3> meanSignedDiffRgb{ 0.0, 0.0, 0.0 };
	std::array<double, 3> maeRgb{ 0.0, 0.0, 0.0 };

	double mae = 0.0;
	double maeLuma = 0.0;
	double rmse = 0.0;
	double rmseLuma = 0.0;
	double p99AbsDiff = 0.0;
	double maxAbsDiff = 0.0;
	double psnrDb = 0.0;
	double ssim = 1.0;
	double sharedEdgeEnergyRms = 0.0;
	bool passed = false;
};

struct TemporalShimmerReport {
	std::string roiName{};
	RoiRect roi{};
	PlateColorSpace colorSpace = kPlateColorSpaceRec709;
	double valueScale = 1.0;
	uint32_t frameTriplesEvaluated = 0u;
	uint64_t pixelCount = 0u;
	double meanLuma = 0.0;
	double minLuma = 0.0;
	double maxLuma = 0.0;
	double meanRawFrameDiff = 0.0;
	double meanAlignedFrameDiff = 0.0;
	double meanShimmer = 0.0;
	double maxShimmer = 0.0;
	double sharedEdgeEnergyRms = 0.0;
	std::array<float, 2> estimatedPrevMotionPx{ 0.0f, 0.0f };
	std::array<float, 2> estimatedNextMotionPx{ 0.0f, 0.0f };
	bool passed = false;
};

struct ArchiveRotationReceipt {
	bool rotatedExisting = false;
	bool skippedIdentical = false;
	std::string publishedPath{};
	std::string archivedPreviousPath{};
	uint32_t prunedArchiveCount = 0u;
};

struct PlateComparisonScorecard {
	std::string shotName{};
	std::string subjectId{};
	CaptureColorMode colorMode = CaptureColorMode::DryDisplaySrgb;
	PlateColorSpace colorSpace = kPlateColorSpaceRec709;
	uint32_t referenceFps = 24u;
	uint32_t targetFps = 60u;
	uint32_t framesEvaluated = 0u;
	bool cadenceVerified = false;
	bool allRoisPassed = false;
	bool temporalShimmerPassed = false;
	bool motionAuditPassed = true;
	bool overallPassed = false;
	double maxCycleSyncDriftSec = 0.0;
	std::vector<PixelRoiMetrics> roiMetrics{};
	std::vector<TemporalShimmerReport> shimmerReports{};
	std::optional<MotionAuditReport> motionReport{};
	std::optional<ArchiveRotationReceipt> archiveReceipt{};
};

#endif // !__METAL_VERSION__

} // namespace capture
} // namespace diagnostics
} // namespace engine

#endif // ORRA_ENGINE_DIAGNOSTICS_CAPTURE_AND_PLATE_STUDIO_H_INCLUDED
