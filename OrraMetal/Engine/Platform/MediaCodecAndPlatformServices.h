#pragma once
#ifndef ORRA_ENGINE_PLATFORM_MEDIA_CODEC_AND_PLATFORM_SERVICES_H
#define ORRA_ENGINE_PLATFORM_MEDIA_CODEC_AND_PLATFORM_SERVICES_H

// ============================================================================
// Shared C++20 / Metal 3.1 POD ABI & Color/Transfer Math for Cutting-Edge Pillar 10:
//   - Native Apple VideoToolbox + CVMetalTextureCache Hardware Video Codec
//     (H.264 / HEVC / ProRes 422, exact 60 fps PTS, Rec.709 & Rec.2020/PQ)
//   - Apple Silicon Thermal / Battery / ProMotion Governor Quality Budgets
//   - Unified Gamepad, DualSense Adaptive Trigger & Gyro/IMU State ABI
//   - Fixed 8-Peer Cloud-Save Vector Clock & Exact Causal Ordering
//
// 100% engine-generic. Zero Objective-C dependencies. Exact byte-for-byte
// struct layouts and ITU-R BT.709 / BT.2020 / ST-2084 PQ math across ARM64
// C++20 CPU and Apple Silicon Metal 3.1 GPU.
// ============================================================================

#ifdef __METAL_VERSION__
#include <metal_stdlib>
#define ORRA_PLAT_CONST static constant constexpr
#define ORRA_PLAT_INIT( x )
#else
#include <cmath>
#include <cstddef>
#include <cstdint>
#define ORRA_PLAT_CONST inline constexpr
#define ORRA_PLAT_INIT( x ) = x
#endif

namespace engine {
namespace platform {

// ============================================================================
// Enumerations & Bit Flags
// ============================================================================

enum VideoCodecKind : uint32_t {
	kVideoH264 = 0u,
	kVideoHevc = 1u,
	kVideoProRes422 = 2u,
	kVideoCodecKindCount = 3u,
};

enum VideoColorMatrix : uint32_t {
	kMatrixRec709Limited = 0u,
	kMatrixRec709Full = 1u,
	kMatrixRec2020Pq = 2u,
	kVideoColorMatrixCount = 3u,
};

enum VideoTransferKind : uint32_t {
	kTransferRec709 = 0u,
	kTransferSrgb = 1u,
	kTransferSt2084Pq = 2u,
	kTransferLinear = 3u,
	kVideoTransferKindCount = 4u,
};

enum VideoColorConvertFlags : uint32_t {
	kVideoFlagNone = 0u,
	kVideoFlagEnabled = 1u << 0u,
	kVideoFlagApplyEotf = 1u << 1u,
	kVideoFlagClampGamut = 1u << 2u,
	kVideoFlagChromaCenterCosited = 1u << 3u,
};

enum ThermalStateLevel : uint32_t {
	kThermalNominal = 0u,
	kThermalFair = 1u,
	kThermalSerious = 2u,
	kThermalCritical = 3u,
	kThermalStateCount = 4u,
};

enum PlatformQualityFlags : uint32_t {
	kQualityFlagNone = 0u,
	kQualityFlagEnabled = 1u << 0u,
	kQualityFlagProMotionActive = 1u << 1u,
	kQualityFlagThermalThrottled = 1u << 2u,
	kQualityFlagBatterySaver = 1u << 3u,
	kQualityFlagFrameTimePressure = 1u << 4u,
	kQualityFlagHysteresisHolding = 1u << 5u,
};

enum GamepadDeviceKind : uint8_t {
	kPadDualSense = 0u,
	kPadXbox = 1u,
	kPadGeneric = 2u,
	kPadKeyboardMouse = 3u,
	kPadDeviceKindCount = 4u,
};

enum GamepadButtonMask : uint32_t {
	kPadBtnNone = 0u,
	kPadBtnSouth = 1u << 0u,
	kPadBtnEast = 1u << 1u,
	kPadBtnWest = 1u << 2u,
	kPadBtnNorth = 1u << 3u,
	kPadBtnL1 = 1u << 4u,
	kPadBtnR1 = 1u << 5u,
	kPadBtnL3 = 1u << 6u,
	kPadBtnR3 = 1u << 7u,
	kPadBtnDpadUp = 1u << 8u,
	kPadBtnDpadDown = 1u << 9u,
	kPadBtnDpadLeft = 1u << 10u,
	kPadBtnDpadRight = 1u << 11u,
	kPadBtnOptions = 1u << 12u,
	kPadBtnCreate = 1u << 13u,
	kPadBtnHome = 1u << 14u,
	kPadBtnTouchpad = 1u << 15u,
};

enum class CloudCausalOrder : uint32_t {
	Equal = 0u,
	Before = 1u,
	After = 2u,
	ConcurrentConflict = 3u,
};

enum : uint32_t {
	kCloudVectorClockMaxPeers = 8u,
	kCloudInvalidPeerId = 0u,
};

// ============================================================================
// Exact-Size Shared CPU / Metal 3.1 POD ABI Structs
// ============================================================================

// Shared uniforms for NV12 <-> Linear RGB Metal 3.1 color conversion (64 bytes).
struct VideoColorConvertUniforms {
	uint32_t width ORRA_PLAT_INIT( 0u );
	uint32_t height ORRA_PLAT_INIT( 0u );
	uint32_t colorMatrix ORRA_PLAT_INIT( kMatrixRec709Limited );
	uint32_t transferKind ORRA_PLAT_INIT( kTransferRec709 );
	float exposureScale ORRA_PLAT_INIT( 1.0f );
	uint32_t flags ORRA_PLAT_INIT( kVideoFlagNone );
	float sdrReferenceNits ORRA_PLAT_INIT( 100.0f );
	float pqPeakNits ORRA_PLAT_INIT( 10000.0f );
	uint32_t padding[8] ORRA_PLAT_INIT( {} );
};
static_assert( sizeof( VideoColorConvertUniforms ) == 64, "VideoColorConvertUniforms ABI must be 64 bytes" );

// Thermal / Battery / ProMotion governor output quality budget (32 bytes).
struct PlatformQualityBudget {
	uint32_t targetRefreshHz ORRA_PLAT_INIT( 60u );
	float renderScaleFactor ORRA_PLAT_INIT( 1.0f );
	uint32_t shadowTier ORRA_PLAT_INIT( 3u );
	uint32_t giTier ORRA_PLAT_INIT( 3u );
	float particleBudgetScale ORRA_PLAT_INIT( 1.0f );
	uint32_t thermalState ORRA_PLAT_INIT( kThermalNominal );
	uint32_t onBattery ORRA_PLAT_INIT( 0u );
	uint32_t flags ORRA_PLAT_INIT( kQualityFlagNone );
};
static_assert( sizeof( PlatformQualityBudget ) == 32, "PlatformQualityBudget ABI must be 32 bytes" );

// Unified gamepad + DualSense adaptive trigger + IMU state (64 bytes, full FP32 precision).
struct GamepadDeviceState {
	uint16_t deviceId ORRA_PLAT_INIT( 0u );
	uint8_t deviceKind ORRA_PLAT_INIT( kPadGeneric );
	uint8_t connected ORRA_PLAT_INIT( 0u );
	uint32_t buttonsMask ORRA_PLAT_INIT( 0u );
	float sticks[4] ORRA_PLAT_INIT( {} );	// [LX, LY, RX, RY] shaped in [-1, 1]
	float triggers[2] ORRA_PLAT_INIT( {} ); // [L2, R2] shaped in [0, 1]
	float gyroRps[3] ORRA_PLAT_INIT( {} );	// [pitch, yaw, roll] rad/s
	float accelG[3] ORRA_PLAT_INIT( {} );	// [ax, ay, az] in g
	float leftTriggerResistance01 ORRA_PLAT_INIT( 0.0f );
	float rightTriggerResistance01 ORRA_PLAT_INIT( 0.0f );
};
static_assert( sizeof( GamepadDeviceState ) == 64, "GamepadDeviceState ABI must be 64 bytes" );

// Single (peerId, revision) entry in a fixed 8-peer cloud-save vector clock (8 bytes).
struct CloudVectorClockPeer {
	uint32_t peerId ORRA_PLAT_INIT( 0u );
	uint32_t revision ORRA_PLAT_INIT( 0u );
};
static_assert( sizeof( CloudVectorClockPeer ) == 8, "CloudVectorClockPeer ABI must be 8 bytes" );

// Fixed 8-peer (peerId, revision) vector clock (64 bytes).
struct CloudSaveVectorClock {
	CloudVectorClockPeer peers[kCloudVectorClockMaxPeers] ORRA_PLAT_INIT( {} );
};
static_assert( sizeof( CloudSaveVectorClock ) == 64, "CloudSaveVectorClock ABI must be 64 bytes" );

// ============================================================================
// Portable Scalar & Color / Transfer Functions (CPU / Metal 3.1 Parity)
// Published ITU-R BT.709-6, ITU-R BT.2020-2, IEC 61966-2-1, and SMPTE ST-2084 PQ.
// ============================================================================

struct VideoRgb3 {
	float r;
	float g;
	float b;
};

struct VideoYCbCr3 {
	float y;
	float cb;
	float cr;
};

namespace detail {

// ITU-R BT.709-6 luma & matrix coefficients (exact algebraic inverses).
ORRA_PLAT_CONST float kBt709Kr = 0.2126f;
ORRA_PLAT_CONST float kBt709Kg = 0.7152f;
ORRA_PLAT_CONST float kBt709Kb = 0.0722f;
ORRA_PLAT_CONST float kBt709CbDiv = 2.0f * ( 1.0f - kBt709Kb ); // 1.8556
ORRA_PLAT_CONST float kBt709CrDiv = 2.0f * ( 1.0f - kBt709Kr ); // 1.5748
ORRA_PLAT_CONST float kBt709GCb = ( 2.0f * kBt709Kb * ( 1.0f - kBt709Kb ) ) / kBt709Kg;
ORRA_PLAT_CONST float kBt709GCr = ( 2.0f * kBt709Kr * ( 1.0f - kBt709Kr ) ) / kBt709Kg;

// ITU-R BT.2020-2 non-constant luminance coefficients (exact algebraic inverses).
ORRA_PLAT_CONST float kBt2020Kr = 0.2627f;
ORRA_PLAT_CONST float kBt2020Kg = 0.6780f;
ORRA_PLAT_CONST float kBt2020Kb = 0.0593f;
ORRA_PLAT_CONST float kBt2020CbDiv = 2.0f * ( 1.0f - kBt2020Kb ); // 1.8814
ORRA_PLAT_CONST float kBt2020CrDiv = 2.0f * ( 1.0f - kBt2020Kr ); // 1.4746
ORRA_PLAT_CONST float kBt2020GCb = ( 2.0f * kBt2020Kb * ( 1.0f - kBt2020Kb ) ) / kBt2020Kg;
ORRA_PLAT_CONST float kBt2020GCr = ( 2.0f * kBt2020Kr * ( 1.0f - kBt2020Kr ) ) / kBt2020Kg;

// 8-bit ITU-R limited (video) range quantization constants (Y: 16..235, CbCr: 16..240 around 128).
ORRA_PLAT_CONST float kVideoLimitedYOffset = 16.0f / 255.0f;
ORRA_PLAT_CONST float kVideoLimitedYRange = 219.0f / 255.0f;
ORRA_PLAT_CONST float kVideoLimitedYInvRange = 255.0f / 219.0f;
ORRA_PLAT_CONST float kVideoLimitedYMax = 235.0f / 255.0f;
ORRA_PLAT_CONST float kVideoChromaCenter = 128.0f / 255.0f;
ORRA_PLAT_CONST float kVideoLimitedCRange = 224.0f / 255.0f;
ORRA_PLAT_CONST float kVideoLimitedCInvRange = 255.0f / 224.0f;
ORRA_PLAT_CONST float kVideoLimitedCMin = 16.0f / 255.0f;
ORRA_PLAT_CONST float kVideoLimitedCMax = 240.0f / 255.0f;

// SMPTE ST-2084 (PQ) perceptual quantizer published constants (ITU-R BT.2100 fixed 10,000-nit reference).
ORRA_PLAT_CONST float kSt2084ReferenceMaxNits = 10000.0f;
ORRA_PLAT_CONST float kSt2084M1 = 2610.0f / 16384.0f;
ORRA_PLAT_CONST float kSt2084M2 = ( 2523.0f / 4096.0f ) * 128.0f;
ORRA_PLAT_CONST float kSt2084C1 = 3424.0f / 4096.0f;
ORRA_PLAT_CONST float kSt2084C2 = ( 2413.0f / 4096.0f ) * 32.0f;
ORRA_PLAT_CONST float kSt2084C3 = ( 2392.0f / 4096.0f ) * 32.0f;

inline float platClamp( float x, float lo, float hi ) {
#ifdef __METAL_VERSION__
	return metal::clamp( x, lo, hi );
#else
	return x < lo ? lo : ( x > hi ? hi : x );
#endif
}

inline float platMax( float a, float b ) {
	return a > b ? a : b;
}

inline float platPow( float base, float expVal ) {
	if ( base <= 0.0f ) {
		return 0.0f;
	}
#ifdef __METAL_VERSION__
	return metal::pow( base, expVal );
#else
	return std::pow( base, expVal );
#endif
}

inline bool platIsFinite( float x ) {
#ifdef __METAL_VERSION__
	return metal::isfinite( x );
#else
	return std::isfinite( x );
#endif
}

inline float sanitizeFinite( float x ) {
	return platIsFinite( x ) ? x : 0.0f;
}

inline float rec709OetfScalar( float linearVal ) {
	const float l = platClamp( linearVal, 0.0f, 1.0f );
	if ( l < 0.018f ) {
		return 4.5f * l;
	}
	return 1.099f * platPow( l, 0.45f ) - 0.099f;
}

inline float rec709EotfScalar( float encodedVal ) {
	const float e = platClamp( encodedVal, 0.0f, 1.0f );
	if ( e < 0.081f ) {
		return e / 4.5f;
	}
	return platPow( ( e + 0.099f ) / 1.099f, 1.0f / 0.45f );
}

inline float srgbOetfScalar( float linearVal ) {
	const float l = platClamp( linearVal, 0.0f, 1.0f );
	if ( l <= 0.0031308f ) {
		return 12.92f * l;
	}
	return 1.055f * platPow( l, 1.0f / 2.4f ) - 0.055f;
}

inline float srgbEotfScalar( float encodedVal ) {
	const float e = platClamp( encodedVal, 0.0f, 1.0f );
	if ( e <= 0.04045f ) {
		return e / 12.92f;
	}
	return platPow( ( e + 0.055f ) / 1.055f, 2.4f );
}

inline float pqOetfScalar( float linearScene, float sdrRefNits, float peakNits ) {
	const float safePeak = platClamp( peakNits, 1.0f, kSt2084ReferenceMaxNits );
	const float safeRef = platMax( sdrRefNits, 1.0f );
	// Apply mastering peak limit, then normalize against the fixed 10,000-nit SMPTE ST 2084 reference.
	const float nits = platClamp( linearScene * safeRef, 0.0f, safePeak );
	const float normLum = platClamp( nits / kSt2084ReferenceMaxNits, 0.0f, 1.0f );
	if ( normLum <= 0.0f ) {
		return 0.0f;
	}
	const float lm1 = platPow( normLum, kSt2084M1 );
	const float num = kSt2084C1 + kSt2084C2 * lm1;
	const float den = 1.0f + kSt2084C3 * lm1;
	return platClamp( platPow( num / platMax( den, 1.0e-7f ), kSt2084M2 ), 0.0f, 1.0f );
}

inline float pqEotfScalar( float pqCode, float sdrRefNits, float peakNits ) {
	(void)peakNits; // ITU-R BT.2100 ST 2084 EOTF maps [0,1] -> [0,10000] nits; peak clipping is applied in gamut clamp.
	const float e = platClamp( pqCode, 0.0f, 1.0f );
	if ( e <= 0.0f ) {
		return 0.0f;
	}
	const float safeRef = platMax( sdrRefNits, 1.0f );
	const float em2 = platPow( e, 1.0f / kSt2084M2 );
	const float num = platMax( em2 - kSt2084C1, 0.0f );
	const float den = platMax( kSt2084C2 - kSt2084C3 * em2, 1.0e-7f );
	const float normLum = platPow( num / den, 1.0f / kSt2084M1 );
	return ( normLum * kSt2084ReferenceMaxNits ) / safeRef;
}

inline float applyEotfScalar( float code, uint32_t transferKind, float sdrRefNits, float peakNits ) {
	switch ( transferKind ) {
		case kTransferRec709:
			return rec709EotfScalar( code );
		case kTransferSrgb:
			return srgbEotfScalar( code );
		case kTransferSt2084Pq:
			return pqEotfScalar( code, sdrRefNits, peakNits );
		case kTransferLinear:
		default:
			return platMax( code, 0.0f );
	}
}

inline float applyOetfScalar( float linearVal, uint32_t transferKind, float sdrRefNits, float peakNits ) {
	switch ( transferKind ) {
		case kTransferRec709:
			return rec709OetfScalar( linearVal );
		case kTransferSrgb:
			return srgbOetfScalar( linearVal );
		case kTransferSt2084Pq:
			return pqOetfScalar( linearVal, sdrRefNits, peakNits );
		case kTransferLinear:
		default:
			return platClamp( linearVal, 0.0f, 1.0f );
	}
}

} // namespace detail

// Convert normalized UNORM NV12 (yTex, cbTex, crTex in [0, 1]) -> Linear RGB (or signal RGB if EOTF flag unset).
inline VideoRgb3 ycbcrNormalizedToLinearRgb( float yTex, float cbTex, float crTex,
											 VideoColorConvertUniforms u ) {
	const bool isFullRange = ( u.colorMatrix == kMatrixRec709Full );
	const bool isBt2020 = ( u.colorMatrix == kMatrixRec2020Pq );

	const float yNorm =
		isFullRange ? detail::platClamp( yTex, 0.0f, 1.0f )
					: ( yTex - detail::kVideoLimitedYOffset ) * detail::kVideoLimitedYInvRange;
	const float cbNorm =
		isFullRange ? ( cbTex - detail::kVideoChromaCenter )
					: ( cbTex - detail::kVideoChromaCenter ) * detail::kVideoLimitedCInvRange;
	const float crNorm =
		isFullRange ? ( crTex - detail::kVideoChromaCenter )
					: ( crTex - detail::kVideoChromaCenter ) * detail::kVideoLimitedCInvRange;

	float rPrime = 0.0f;
	float gPrime = 0.0f;
	float bPrime = 0.0f;
	if ( isBt2020 ) {
		rPrime = yNorm + detail::kBt2020CrDiv * crNorm;
		gPrime = yNorm - detail::kBt2020GCb * cbNorm - detail::kBt2020GCr * crNorm;
		bPrime = yNorm + detail::kBt2020CbDiv * cbNorm;
	} else {
		rPrime = yNorm + detail::kBt709CrDiv * crNorm;
		gPrime = yNorm - detail::kBt709GCb * cbNorm - detail::kBt709GCr * crNorm;
		bPrime = yNorm + detail::kBt709CbDiv * cbNorm;
	}

	rPrime = detail::platClamp( detail::sanitizeFinite( rPrime ), 0.0f, 1.0f );
	gPrime = detail::platClamp( detail::sanitizeFinite( gPrime ), 0.0f, 1.0f );
	bPrime = detail::platClamp( detail::sanitizeFinite( bPrime ), 0.0f, 1.0f );

	float rOut = rPrime;
	float gOut = gPrime;
	float bOut = bPrime;
	if ( ( u.flags & kVideoFlagApplyEotf ) != 0u ) {
		rOut = detail::applyEotfScalar( rPrime, u.transferKind, u.sdrReferenceNits, u.pqPeakNits );
		gOut = detail::applyEotfScalar( gPrime, u.transferKind, u.sdrReferenceNits, u.pqPeakNits );
		bOut = detail::applyEotfScalar( bPrime, u.transferKind, u.sdrReferenceNits, u.pqPeakNits );
	}

	const float exposure = detail::platMax( detail::sanitizeFinite( u.exposureScale ), 1.0e-6f );
	rOut = detail::sanitizeFinite( rOut * exposure );
	gOut = detail::sanitizeFinite( gOut * exposure );
	bOut = detail::sanitizeFinite( bOut * exposure );

	if ( ( u.flags & kVideoFlagClampGamut ) != 0u ) {
		const float maxVal =
			( u.transferKind == kTransferSt2084Pq )
				? ( detail::platMax( u.pqPeakNits, 1.0f ) / detail::platMax( u.sdrReferenceNits, 1.0f ) )
				: 1.0f;
		rOut = detail::platClamp( rOut, 0.0f, maxVal );
		gOut = detail::platClamp( gOut, 0.0f, maxVal );
		bOut = detail::platClamp( bOut, 0.0f, maxVal );
	}

	VideoRgb3 out{};
	out.r = rOut;
	out.g = gOut;
	out.b = bOut;
	return out;
}

// Convert Linear RGB -> normalized UNORM NV12 (yTex, cbTex, crTex in [0, 1]) (exact inverse!).
inline VideoYCbCr3 linearRgbToYcbcrNormalized( VideoRgb3 rgb, VideoColorConvertUniforms u ) {
	const float exposure = detail::platMax( detail::sanitizeFinite( u.exposureScale ), 1.0e-6f );
	const float invExposure = 1.0f / exposure;

	float rLin = detail::platMax( detail::sanitizeFinite( rgb.r ) * invExposure, 0.0f );
	float gLin = detail::platMax( detail::sanitizeFinite( rgb.g ) * invExposure, 0.0f );
	float bLin = detail::platMax( detail::sanitizeFinite( rgb.b ) * invExposure, 0.0f );

	float rPrime = rLin;
	float gPrime = gLin;
	float bPrime = bLin;
	if ( ( u.flags & kVideoFlagApplyEotf ) != 0u ) {
		rPrime = detail::applyOetfScalar( rLin, u.transferKind, u.sdrReferenceNits, u.pqPeakNits );
		gPrime = detail::applyOetfScalar( gLin, u.transferKind, u.sdrReferenceNits, u.pqPeakNits );
		bPrime = detail::applyOetfScalar( bLin, u.transferKind, u.sdrReferenceNits, u.pqPeakNits );
	} else {
		rPrime = detail::platClamp( rLin, 0.0f, 1.0f );
		gPrime = detail::platClamp( gLin, 0.0f, 1.0f );
		bPrime = detail::platClamp( bLin, 0.0f, 1.0f );
	}

	const bool isFullRange = ( u.colorMatrix == kMatrixRec709Full );
	const bool isBt2020 = ( u.colorMatrix == kMatrixRec2020Pq );

	float yNorm = 0.0f;
	float cbNorm = 0.0f;
	float crNorm = 0.0f;
	if ( isBt2020 ) {
		yNorm = detail::kBt2020Kr * rPrime + detail::kBt2020Kg * gPrime + detail::kBt2020Kb * bPrime;
		cbNorm = ( bPrime - yNorm ) / detail::kBt2020CbDiv;
		crNorm = ( rPrime - yNorm ) / detail::kBt2020CrDiv;
	} else {
		yNorm = detail::kBt709Kr * rPrime + detail::kBt709Kg * gPrime + detail::kBt709Kb * bPrime;
		cbNorm = ( bPrime - yNorm ) / detail::kBt709CbDiv;
		crNorm = ( rPrime - yNorm ) / detail::kBt709CrDiv;
	}

	VideoYCbCr3 out{};
	if ( isFullRange ) {
		out.y = detail::platClamp( yNorm, 0.0f, 1.0f );
		out.cb = detail::platClamp( cbNorm + detail::kVideoChromaCenter, 0.0f, 1.0f );
		out.cr = detail::platClamp( crNorm + detail::kVideoChromaCenter, 0.0f, 1.0f );
	} else {
		out.y = detail::platClamp( yNorm * detail::kVideoLimitedYRange + detail::kVideoLimitedYOffset,
								   detail::kVideoLimitedYOffset, detail::kVideoLimitedYMax );
		out.cb = detail::platClamp( cbNorm * detail::kVideoLimitedCRange + detail::kVideoChromaCenter,
									detail::kVideoLimitedCMin, detail::kVideoLimitedCMax );
		out.cr = detail::platClamp( crNorm * detail::kVideoLimitedCRange + detail::kVideoChromaCenter,
									detail::kVideoLimitedCMin, detail::kVideoLimitedCMax );
	}
	return out;
}

// ============================================================================
// Pure Vector-Clock Causal Algebra (C++20 Host Helpers)
// ============================================================================

#ifndef __METAL_VERSION__

[[nodiscard]] inline uint32_t vectorClockRevisionFor( const CloudSaveVectorClock& clk,
													  uint32_t peerId ) noexcept {
	if ( peerId == kCloudInvalidPeerId ) {
		return 0u;
	}
	for ( uint32_t i = 0u; i < kCloudVectorClockMaxPeers; ++i ) {
		if ( clk.peers[i].peerId == peerId ) {
			return clk.peers[i].revision;
		}
	}
	return 0u;
}

[[nodiscard]] inline uint32_t vectorClockActivePeerCount( const CloudSaveVectorClock& clk ) noexcept {
	uint32_t count = 0u;
	for ( uint32_t i = 0u; i < kCloudVectorClockMaxPeers; ++i ) {
		if ( clk.peers[i].peerId != kCloudInvalidPeerId ) {
			++count;
		}
	}
	return count;
}

[[nodiscard]] inline bool vectorClockIsWellFormed( const CloudSaveVectorClock& clk ) noexcept {
	for ( uint32_t i = 0u; i < kCloudVectorClockMaxPeers; ++i ) {
		const uint32_t pid = clk.peers[i].peerId;
		if ( pid == kCloudInvalidPeerId ) {
			continue;
		}
		for ( uint32_t j = i + 1u; j < kCloudVectorClockMaxPeers; ++j ) {
			if ( clk.peers[j].peerId == pid ) {
				return false;
			}
		}
	}
	return true;
}

[[nodiscard]] inline bool vectorClockSetRevision( CloudSaveVectorClock& clk, uint32_t peerId,
												  uint32_t revision,
												  uint32_t maxPeers = kCloudVectorClockMaxPeers ) noexcept {
	if ( peerId == kCloudInvalidPeerId || !vectorClockIsWellFormed( clk ) ) {
		return false;
	}
	const uint32_t limit = maxPeers < kCloudVectorClockMaxPeers ? maxPeers : kCloudVectorClockMaxPeers;
	uint32_t activeCount = 0u;
	uint32_t freeSlot = kCloudVectorClockMaxPeers;
	// Always scan all kCloudVectorClockMaxPeers slots first so maxPeers < 8 can never create duplicate peer IDs.
	for ( uint32_t i = 0u; i < kCloudVectorClockMaxPeers; ++i ) {
		if ( clk.peers[i].peerId == peerId ) {
			clk.peers[i].revision = revision;
			return true;
		}
		if ( clk.peers[i].peerId != kCloudInvalidPeerId ) {
			++activeCount;
		} else if ( freeSlot == kCloudVectorClockMaxPeers ) {
			freeSlot = i;
		}
	}
	if ( activeCount < limit && freeSlot < kCloudVectorClockMaxPeers ) {
		clk.peers[freeSlot].peerId = peerId;
		clk.peers[freeSlot].revision = revision;
		return true;
	}
	return false;
}

[[nodiscard]] inline bool vectorClockIncrement( CloudSaveVectorClock& clk, uint32_t peerId,
												uint32_t maxPeers = kCloudVectorClockMaxPeers ) noexcept {
	if ( peerId == kCloudInvalidPeerId || !vectorClockIsWellFormed( clk ) ) {
		return false;
	}
	const uint32_t cur = vectorClockRevisionFor( clk, peerId );
	if ( cur == 0xFFFFFFFFu ) {
		return false;
	}
	return vectorClockSetRevision( clk, peerId, cur + 1u, maxPeers );
}

[[nodiscard]] inline CloudCausalOrder compareVectorClocks( const CloudSaveVectorClock& a,
														   const CloudSaveVectorClock& b ) noexcept {
	if ( !vectorClockIsWellFormed( a ) || !vectorClockIsWellFormed( b ) ) {
		return CloudCausalOrder::ConcurrentConflict;
	}
	bool hasLess = false;
	bool hasGreater = false;

	for ( uint32_t i = 0u; i < kCloudVectorClockMaxPeers; ++i ) {
		const uint32_t pid = a.peers[i].peerId;
		if ( pid == kCloudInvalidPeerId ) {
			continue;
		}
		const uint32_t ra = a.peers[i].revision;
		const uint32_t rb = vectorClockRevisionFor( b, pid );
		if ( ra < rb ) {
			hasLess = true;
		} else if ( ra > rb ) {
			hasGreater = true;
		}
	}

	for ( uint32_t i = 0u; i < kCloudVectorClockMaxPeers; ++i ) {
		const uint32_t pid = b.peers[i].peerId;
		if ( pid == kCloudInvalidPeerId ) {
			continue;
		}
		const uint32_t ra = vectorClockRevisionFor( a, pid );
		const uint32_t rb = b.peers[i].revision;
		if ( ra < rb ) {
			hasLess = true;
		} else if ( ra > rb ) {
			hasGreater = true;
		}
	}

	if ( hasLess && hasGreater ) {
		return CloudCausalOrder::ConcurrentConflict;
	}
	if ( hasLess ) {
		return CloudCausalOrder::Before;
	}
	if ( hasGreater ) {
		return CloudCausalOrder::After;
	}
	return CloudCausalOrder::Equal;
}

[[nodiscard]] inline bool mergeVectorClocks( const CloudSaveVectorClock& a, const CloudSaveVectorClock& b,
											 CloudSaveVectorClock& outMerged,
											 uint32_t maxPeers = kCloudVectorClockMaxPeers ) noexcept {
	outMerged = CloudSaveVectorClock{};
	if ( !vectorClockIsWellFormed( a ) || !vectorClockIsWellFormed( b ) ) {
		return false;
	}
	for ( uint32_t i = 0u; i < kCloudVectorClockMaxPeers; ++i ) {
		const uint32_t pid = a.peers[i].peerId;
		if ( pid == kCloudInvalidPeerId ) {
			continue;
		}
		const uint32_t ra = a.peers[i].revision;
		const uint32_t rb = vectorClockRevisionFor( b, pid );
		if ( !vectorClockSetRevision( outMerged, pid, ra >= rb ? ra : rb, maxPeers ) ) {
			return false;
		}
	}
	for ( uint32_t i = 0u; i < kCloudVectorClockMaxPeers; ++i ) {
		const uint32_t pid = b.peers[i].peerId;
		if ( pid == kCloudInvalidPeerId ) {
			continue;
		}
		const uint32_t existing = vectorClockRevisionFor( outMerged, pid );
		const uint32_t rb = b.peers[i].revision;
		if ( !vectorClockSetRevision( outMerged, pid, rb >= existing ? rb : existing, maxPeers ) ) {
			return false;
		}
	}
	return true;
}

#endif // !__METAL_VERSION__

} // namespace platform
} // namespace engine

#endif // ORRA_ENGINE_PLATFORM_MEDIA_CODEC_AND_PLATFORM_SERVICES_H
