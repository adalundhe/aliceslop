#pragma once
#ifndef ORRA_VIEW_DEPENDENT_STREAMER_H_INCLUDED
#define ORRA_VIEW_DEPENDENT_STREAMER_H_INCLUDED

// Shared CPU / Metal ABI for engine::streaming::ViewDependentStreamer.
// Right-handed Z-up (+Z up, +X forward, cm units), Reversed-Z Metal NDC [0, 1] (near=1, far=0).

#ifdef __METAL_VERSION__
#include <metal_stdlib>
using namespace metal;
#define ORRA_VD_FLOAT2 float2
#define ORRA_VD_FLOAT3 float3
#define ORRA_VD_FLOAT4 float4
#define ORRA_VD_FLOAT4X4 float4x4
#define ORRA_VD_INLINE inline
#else
#include <cmath>
#include <cstdint>
#include <cstring>
#include <simd/simd.h>
#define ORRA_VD_FLOAT2 simd_float2
#define ORRA_VD_FLOAT3 simd_float3
#define ORRA_VD_FLOAT4 simd_float4
#define ORRA_VD_FLOAT4X4 simd_float4x4
#define ORRA_VD_INLINE inline
#endif

namespace engine {
namespace streaming {

enum ViewKind : uint32_t {
	kViewKindPrimary = 0u,
	kViewKindTelephotoPip = 1u,
	kViewKindShadowCascade = 2u,
	kViewKindReflection = 3u,
	kViewKindCinematicCutPrewarm = 4u,
};

// 3-bit urgency tier packed into bits [31:29] of the sortable 32-bit priority word.
enum PageUrgencyTier : uint32_t {
	kUrgencyBackground = 0u,
	kUrgencyRearSafetyShell = 1u,
	kUrgencyAngularSweepOrVelPrefetch = 2u,
	kUrgencyCutPrewarm = 3u,
	kUrgencyVisibleInFrustum = 4u,
	kUrgencyRequiredCutFallback = 5u,
};

enum ViewPageFlag : uint32_t {
	kViewPageNone = 0u,
	kViewPagePinnedRoot = 1u << 0u,
	kViewPageVistaImpostor = 1u << 1u,
	kViewPageCollisionCritical = 1u << 2u,
	kViewPageStaticGeometry = 1u << 3u,
};

enum ViewFlag : uint32_t {
	kViewFlagNone = 0u,
	kViewFlagUseHiZ = 1u << 0u,
	kViewFlagTelephotoBoost = 1u << 1u,
	kViewFlagEnableVelocityLead = 1u << 2u,
	kViewFlagEnableAngularSweep = 1u << 3u,
	kViewFlagDefault = kViewFlagEnableVelocityLead | kViewFlagEnableAngularSweep,
};

enum ViewStreamerConstants : uint32_t {
	kViewInvalidParentPage = 0xFFFFFFFFu,
	kViewMaxActiveViews = 8u, // Matches 8-bit viewMask [7:0] in packed priority word.
	kViewDemandWorkgroupSize = 256u,
	kViewPriorityTierShift = 29u,
	kViewPriorityTierMask = 0x7u,
	kViewPriorityErrShift = 8u,
	kViewPriorityErrMask = 0x1FFFFFu, // 21 bits [28:8]: [0..8191.996] px at 1/256 px precision.
	kViewPriorityViewMask = 0xFFu,
	kViewErrFixedScale = 256u,
	kViewHalfPosInf = 0x7C00u,
	kViewHalfMaxFinite = 0x7BFFu,
};

// 288-byte view descriptor for primary, telephoto PiP, shadow, reflection, and cut-prewarm views.
struct alignas( 16 ) StreamingViewDesc {
	ORRA_VD_FLOAT4 positionAndNearCm;	// xyz = camera world pos cm, w = nearPlaneCm
	ORRA_VD_FLOAT4 forwardAndProjP11;	// xyz = unit forward, w = projP11 (1 / tan(fovY/2))
	ORRA_VD_FLOAT4 rightAndViewportH;	// xyz = unit right, w = viewportHeightPx
	ORRA_VD_FLOAT4 upAndWeight;			// xyz = unit up, w = viewWeight
	ORRA_VD_FLOAT4 linearVelAndCutLead; // xyz = linear velocity cm/s, w = cutLeadSec
	ORRA_VD_FLOAT4 angularVelAndAspect; // xyz = yaw/pitch/roll rad/s, w = aspectRatio
	ORRA_VD_FLOAT4 frustumPlanes[6];	// inward-facing world planes: dot(p, n) + d + r >= 0 inside
	ORRA_VD_FLOAT4X4 viewProj;			// world-to-clip Reversed-Z matrix for optional Hi-Z test
	ORRA_VD_FLOAT4 hiZParams;			// xy = hiZSize (w, h), z = hiZMipCount, w = hiZDepthBias
	uint32_t viewKind;					// ViewKind
	uint32_t viewFlags;					// ViewFlag bitmask
	uint32_t viewId;					// caller view identifier
	float errorScale;					// per-view geometric error multiplier (default 1.0)
};
static_assert( sizeof( StreamingViewDesc ) == 288, "StreamingViewDesc must be exactly 288 bytes" );
static_assert( alignof( StreamingViewDesc ) == 16, "StreamingViewDesc must be 16-byte aligned" );

// 48-byte GPU/CPU streaming page descriptor with topological parent link and texture/PSO ranges.
struct alignas( 16 ) ViewPageDesc {
	ORRA_VD_FLOAT4 centerRadius; // xyz = world center cm, w = bounding sphere radius cm
	uint32_t parentPageId;		 // kViewInvalidParentPage for root / Page 0
	float geometricErrorCm;		 // geometric approximation error in cm
	uint32_t byteSize;			 // resident GPU VRAM footprint in bytes
	uint32_t zoneOrCellId;		 // WorldPartition cell index or streaming zone ID
	uint16_t lodLevel;			 // 0 = finest detail, increasing toward coarse HLOD / Vista
	uint16_t flags;				 // ViewPageFlag bitmask
	uint32_t firstTextureId;	 // first texture ID referenced by this page
	uint16_t textureCount;		 // number of contiguous texture IDs referenced
	uint16_t psoCount;			 // number of contiguous PSO IDs referenced
	uint32_t firstPsoId;		 // first PSO ID referenced by this page
};
static_assert( sizeof( ViewPageDesc ) == 48, "ViewPageDesc must be exactly 48 bytes" );
static_assert( alignof( ViewPageDesc ) == 16, "ViewPageDesc must be 16-byte aligned" );

// 64-byte uniform buffer for GPU view-dependent page demand evaluation.
struct alignas( 16 ) ViewDependentUniforms {
	uint32_t pageCount;
	uint32_t activeViewCount;
	uint32_t frameIndex;
	uint32_t flags;
	float linearLeadSec;
	float angularLeadSec;
	float guardBandAngleRad;
	float backShellRadiusCm;
	float telephotoErrorBoost;
	float telephotoFocalThresholdP11; // Standard 50mm full-frame reference P11 (2 * 50 / 24 = 4.1667)
	float occludedPriorityScale;
	float prefetchErrorRatio;
	float loadPriorityThreshold;
	float evictPriorityThreshold;
	uint32_t pad0;
	uint32_t pad1;
};
static_assert( sizeof( ViewDependentUniforms ) == 64, "ViewDependentUniforms must be exactly 64 bytes" );
static_assert( alignof( ViewDependentUniforms ) == 16, "ViewDependentUniforms must be 16-byte aligned" );

// 32-byte GPU evaluation telemetry counters.
struct alignas( 16 ) ViewDemandStats {
	uint32_t evaluatedPages;
	uint32_t visibleFrustumPages;
	uint32_t cutPrewarmPages;
	uint32_t sweepPrefetchPages;
	uint32_t rearSafetyShellPages;
	uint32_t hiZAttenuatedPages;
	uint32_t pinnedRootPages;
	uint32_t nonZeroDemandPages;
};
static_assert( sizeof( ViewDemandStats ) == 32, "ViewDemandStats must be exactly 32 bytes" );
static_assert( alignof( ViewDemandStats ) == 16, "ViewDemandStats must be 16-byte aligned" );

// ============================================================================
// Shared Bit-Exact Priority Word, FP16, Projection & Swept-Frustum Helpers
// ============================================================================

ORRA_VD_INLINE uint32_t viewPackPriorityWordQuantized( uint32_t urgencyTier, uint32_t quantErrPx,
													   uint32_t viewMask ) {
	return ( ( urgencyTier & kViewPriorityTierMask ) << kViewPriorityTierShift ) |
		   ( ( quantErrPx & kViewPriorityErrMask ) << kViewPriorityErrShift ) |
		   ( viewMask & kViewPriorityViewMask );
}

ORRA_VD_INLINE uint32_t viewPriorityTier( uint32_t word ) {
	return ( word >> kViewPriorityTierShift ) & kViewPriorityTierMask;
}

ORRA_VD_INLINE uint32_t viewPriorityQuantError( uint32_t word ) {
	return ( word >> kViewPriorityErrShift ) & kViewPriorityErrMask;
}

ORRA_VD_INLINE float viewDequantizeErrorPx( uint32_t quantErrPx ) {
	return static_cast<float>( quantErrPx & kViewPriorityErrMask ) * ( 1.0f / 256.0f );
}

ORRA_VD_INLINE float viewPriorityErrorPx( uint32_t word ) {
	return viewDequantizeErrorPx( viewPriorityQuantError( word ) );
}

ORRA_VD_INLINE uint32_t viewPriorityViewMask( uint32_t word ) {
	return word & kViewPriorityViewMask;
}

#ifdef __METAL_VERSION__

ORRA_VD_INLINE uint16_t viewFloatToHalf( float v ) {
	return as_type<uint16_t>( half( v ) );
}

ORRA_VD_INLINE float viewHalfToFloat( uint16_t h ) {
	return float( as_type<half>( h ) );
}

ORRA_VD_INLINE uint32_t viewQuantizeErrorPx( float errPx ) {
	if ( isnan( errPx ) || errPx <= 0.0f ) {
		return 0u;
	}
	if ( isinf( errPx ) ) {
		return kViewPriorityErrMask;
	}
	const float scaled = clamp( errPx * float( kViewErrFixedScale ), 0.0f, float( kViewPriorityErrMask ) );
	return uint32_t( round( scaled ) );
}

ORRA_VD_INLINE uint32_t viewPackPriorityWord( uint32_t urgencyTier, float screenErrPx, uint32_t viewMask ) {
	return viewPackPriorityWordQuantized( urgencyTier, viewQuantizeErrorPx( screenErrPx ), viewMask );
}

ORRA_VD_INLINE float viewProjectErrorPx( float errCm, float distCm, float radiusCm, float nearCm,
										 float viewportHeightPx, float projP11 ) {
	if ( isinf( errCm ) ) {
		return 8191.0f;
	}
	const float safeNear = max( nearCm, 1e-3f );
	const float denom = max( distCm - radiusCm, safeNear );
	return ( max( errCm, 0.0f ) / denom ) * ( viewportHeightPx * 0.5f * max( projP11, 1e-4f ) );
}

ORRA_VD_INLINE float viewTelephotoBoostFactor( float projP11, uint32_t viewKind, uint32_t viewFlags,
											   float telephotoBoost, float telephotoThresholdP11 ) {
	const float clampedBoost = max( telephotoBoost, 1.0f );
	if ( clampedBoost <= 1.0f ) {
		return 1.0f;
	}
	if ( viewKind == kViewKindTelephotoPip || ( viewFlags & kViewFlagTelephotoBoost ) != 0u ) {
		return clampedBoost;
	}
	const float thresh = max( telephotoThresholdP11, 1e-3f );
	if ( projP11 <= thresh ) {
		return 1.0f;
	}
	const float t = saturate( ( projP11 / thresh - 1.0f ) * 0.5f );
	return 1.0f + ( clampedBoost - 1.0f ) * t;
}

// Tests camera-local point (x=right, y=up, z=forward) with sphere radius against asymmetric swept frustum.
// Exact sin/cos half-space test supports whip-pan sweeps past 90 deg without tan() singularity.
ORRA_VD_INLINE bool viewTestSweptFrustumLocal( float3 localPos, float radius, float projP11, float aspect,
											   float nearCm, float guardBandRad, float3 angularVelRadSec,
											   float angularLeadSec, bool enableAngularSweep ) {
	const float safeP11 = max( projP11, 1e-4f );
	const float safeAspect = max( aspect, 1e-3f );
	const float halfFovY = atan( 1.0f / safeP11 );
	const float halfFovX = atan( safeAspect / safeP11 );

	float yawSweep = 0.0f;
	float pitchSweep = 0.0f;
	float rollMargin = 0.0f;
	if ( enableAngularSweep && angularLeadSec > 0.0f ) {
		yawSweep = clamp( angularVelRadSec.x * angularLeadSec, -2.2f, 2.2f );
		pitchSweep = clamp( angularVelRadSec.y * angularLeadSec, -1.4f, 1.4f );
		rollMargin =
			min( abs( angularVelRadSec.z ) * angularLeadSec, 1.2f ) * 0.25f * max( halfFovX, halfFovY );
	}

	constexpr float kMaxAngle = 2.95f;
	const float angR = min( halfFovX + guardBandRad + rollMargin + max( yawSweep, 0.0f ), kMaxAngle );
	const float angL = min( halfFovX + guardBandRad + rollMargin + max( -yawSweep, 0.0f ), kMaxAngle );
	const float angT = min( halfFovY + guardBandRad + rollMargin + max( pitchSweep, 0.0f ), kMaxAngle );
	const float angB = min( halfFovY + guardBandRad + rollMargin + max( -pitchSweep, 0.0f ), kMaxAngle );

	// Conservative forward depths across swept yaw/pitch arcs so sweeps past 90 deg include
	// the full rotated endpoint frustum (including its vertical and near planes).
	const float zMidPitch = localPos.y * sin( 0.5f * pitchSweep ) + localPos.z * cos( 0.5f * pitchSweep );
	const float zEndPitch = localPos.y * sin( pitchSweep ) + localPos.z * cos( pitchSweep );
	const float invCosPitchQuarter = 1.0f / max( cos( 0.25f * abs( pitchSweep ) ), 0.5f );
	const float zHoriz = max( localPos.z, max( zMidPitch, zEndPitch ) * invCosPitchQuarter );

	// Horizontal sector check (convex intersection for < 180 deg, reflex union for >= 180 deg).
	const float dR = -cos( angR ) * localPos.x + sin( angR ) * zHoriz + radius;
	const float dL = cos( angL ) * localPos.x + sin( angL ) * zHoriz + radius;
	const bool inHoriz =
		( angR + angL < 3.14159265f ) ? ( dR >= -0.001f && dL >= -0.001f ) : ( dR >= -0.001f || dL >= -0.001f );
	if ( !inHoriz ) {
		return false;
	}

	const float zMidYaw = localPos.x * sin( 0.5f * yawSweep ) + localPos.z * cos( 0.5f * yawSweep );
	const float zEndYaw = localPos.x * sin( yawSweep ) + localPos.z * cos( yawSweep );
	const float invCosYawQuarter = 1.0f / max( cos( 0.25f * abs( yawSweep ) ), 0.5f );
	const float zVert = max( localPos.z, max( zMidYaw, zEndYaw ) * invCosYawQuarter );

	const float dT = -cos( angT ) * localPos.y + sin( angT ) * zVert + radius;
	const float dB = cos( angB ) * localPos.y + sin( angB ) * zVert + radius;
	const bool inVert =
		( angT + angB < 3.14159265f ) ? ( dT >= -0.001f && dB >= -0.001f ) : ( dT >= -0.001f || dB >= -0.001f );
	if ( !inVert ) {
		return false;
	}

	const float zNearMax = max( zHoriz, zVert );
	if ( zNearMax + radius < nearCm - 0.001f ) {
		return false;
	}
	return true;
}

#else

// Hardware ARM64 __fp16 conversion (FCVT Hn, Sn) with exact carry-propagating IEEE-754 fallback.
ORRA_VD_INLINE uint16_t viewFloatToHalf( float value ) noexcept {
#if defined( __ARM_FP16_FORMAT_IEEE ) || defined( __aarch64__ )
	const __fp16 h = static_cast<__fp16>( value );
	uint16_t bits = 0u;
	std::memcpy( &bits, &h, sizeof( bits ) );
	return bits;
#else
	if ( std::isinf( value ) ) {
		return value >= 0.0f ? static_cast<uint16_t>( kViewHalfPosInf ) : static_cast<uint16_t>( 0xFC00u );
	}
	if ( std::isnan( value ) ) {
		return static_cast<uint16_t>( 0x7E00u );
	}
	uint32_t bits = 0u;
	std::memcpy( &bits, &value, sizeof( bits ) );
	const uint32_t sign = ( bits >> 16u ) & 0x8000u;
	const int32_t exp = static_cast<int32_t>( ( bits >> 23u ) & 0xFFu ) - 127;
	uint32_t mant = bits & 0x007FFFFFu;
	if ( exp > 15 ) {
		return static_cast<uint16_t>( sign | kViewHalfPosInf );
	}
	if ( exp < -14 ) {
		if ( exp < -25 ) {
			return static_cast<uint16_t>( sign );
		}
		mant |= 0x00800000u;
		const uint32_t shift = static_cast<uint32_t>( -14 - exp + 13 );
		const uint32_t halfMant = mant >> shift;
		const uint32_t roundBit = ( mant >> ( shift - 1u ) ) & 1u;
		const uint32_t sticky = ( mant & ( ( 1u << ( shift - 1u ) ) - 1u ) ) != 0u ? 1u : 0u;
		const uint32_t rounded = halfMant + ( ( roundBit && ( sticky || ( halfMant & 1u ) ) ) ? 1u : 0u );
		return static_cast<uint16_t>( sign + rounded );
	}
	const uint32_t roundBit = ( mant >> 12u ) & 1u;
	const uint32_t sticky = ( mant & 0xFFFu ) != 0u ? 1u : 0u;
	uint32_t hMant = mant >> 13u;
	if ( roundBit && ( sticky || ( hMant & 1u ) ) ) {
		++hMant;
		if ( hMant == 0x0400u ) {
			hMant = 0u;
			if ( exp + 1 > 15 ) {
				return static_cast<uint16_t>( sign | kViewHalfPosInf );
			}
			return static_cast<uint16_t>( sign + ( static_cast<uint32_t>( exp + 16 ) << 10u ) );
		}
	}
	return static_cast<uint16_t>( sign + ( static_cast<uint32_t>( exp + 15 ) << 10u ) + hMant );
#endif
}

ORRA_VD_INLINE float viewHalfToFloat( uint16_t bits ) noexcept {
#if defined( __ARM_FP16_FORMAT_IEEE ) || defined( __aarch64__ )
	__fp16 h = static_cast<__fp16>( 0.0f );
	std::memcpy( &h, &bits, sizeof( h ) );
	return static_cast<float>( h );
#else
	const uint32_t sign = static_cast<uint32_t>( bits & 0x8000u ) << 16u;
	const uint32_t exp = ( bits >> 10u ) & 0x1Fu;
	const uint32_t mant = bits & 0x03FFu;
	uint32_t fBits = 0u;
	if ( exp == 0u ) {
		if ( mant == 0u ) {
			fBits = sign;
		} else {
			uint32_t m = mant;
			int32_t e = -14;
			while ( ( m & 0x0400u ) == 0u ) {
				m <<= 1u;
				--e;
			}
			m &= 0x03FFu;
			fBits = sign | ( static_cast<uint32_t>( e + 127 ) << 23u ) | ( m << 13u );
		}
	} else if ( exp == 31u ) {
		fBits = sign | 0x7F800000u | ( mant << 13u );
	} else {
		fBits = sign | ( ( exp + 112u ) << 23u ) | ( mant << 13u );
	}
	float out = 0.0f;
	std::memcpy( &out, &fBits, sizeof( out ) );
	return out;
#endif
}

ORRA_VD_INLINE uint32_t viewQuantizeErrorPx( float errPx ) noexcept {
	if ( std::isnan( errPx ) || errPx <= 0.0f ) {
		return 0u;
	}
	if ( std::isinf( errPx ) ) {
		return kViewPriorityErrMask;
	}
	const float maxF = static_cast<float>( kViewPriorityErrMask );
	const float scaled = errPx * static_cast<float>( kViewErrFixedScale );
	const float clamped = ( scaled < 0.0f ) ? 0.0f : ( scaled > maxF ? maxF : scaled );
	return static_cast<uint32_t>( std::lroundf( clamped ) );
}

ORRA_VD_INLINE uint32_t viewPackPriorityWord( uint32_t urgencyTier, float screenErrPx,
											  uint32_t viewMask ) noexcept {
	return viewPackPriorityWordQuantized( urgencyTier, viewQuantizeErrorPx( screenErrPx ), viewMask );
}

ORRA_VD_INLINE float viewProjectErrorPx( float errCm, float distCm, float radiusCm, float nearCm,
										 float viewportHeightPx, float projP11 ) noexcept {
	if ( std::isinf( errCm ) ) {
		return 8191.0f;
	}
	const float safeNear = ( nearCm > 1e-3f ) ? nearCm : 1e-3f;
	const float rawDenom = distCm - radiusCm;
	const float denom = ( rawDenom > safeNear ) ? rawDenom : safeNear;
	const float safeErr = ( errCm > 0.0f ) ? errCm : 0.0f;
	const float safeP11 = ( projP11 > 1e-4f ) ? projP11 : 1e-4f;
	return ( safeErr / denom ) * ( viewportHeightPx * 0.5f * safeP11 );
}

ORRA_VD_INLINE float viewTelephotoBoostFactor( float projP11, uint32_t viewKind, uint32_t viewFlags,
											   float telephotoBoost, float telephotoThresholdP11 ) noexcept {
	const float clampedBoost = ( telephotoBoost > 1.0f ) ? telephotoBoost : 1.0f;
	if ( clampedBoost <= 1.0f ) {
		return 1.0f;
	}
	if ( viewKind == kViewKindTelephotoPip || ( viewFlags & kViewFlagTelephotoBoost ) != 0u ) {
		return clampedBoost;
	}
	const float thresh = ( telephotoThresholdP11 > 1e-3f ) ? telephotoThresholdP11 : 1e-3f;
	if ( projP11 <= thresh ) {
		return 1.0f;
	}
	float t = ( projP11 / thresh - 1.0f ) * 0.5f;
	t = ( t < 0.0f ) ? 0.0f : ( t > 1.0f ? 1.0f : t );
	return 1.0f + ( clampedBoost - 1.0f ) * t;
}

ORRA_VD_INLINE bool viewTestSweptFrustumLocal( simd_float3 localPos, float radius, float projP11, float aspect,
											   float nearCm, float guardBandRad, simd_float3 angularVelRadSec,
											   float angularLeadSec, bool enableAngularSweep ) noexcept {
	const float safeP11 = ( projP11 > 1e-4f ) ? projP11 : 1e-4f;
	const float safeAspect = ( aspect > 1e-3f ) ? aspect : 1e-3f;
	const float halfFovY = std::atan( 1.0f / safeP11 );
	const float halfFovX = std::atan( safeAspect / safeP11 );

	float yawSweep = 0.0f;
	float pitchSweep = 0.0f;
	float rollMargin = 0.0f;
	if ( enableAngularSweep && angularLeadSec > 0.0f ) {
		const float rawYaw = angularVelRadSec.x * angularLeadSec;
		const float rawPitch = angularVelRadSec.y * angularLeadSec;
		const float rawRoll = std::fabs( angularVelRadSec.z ) * angularLeadSec;
		yawSweep = ( rawYaw < -2.2f ) ? -2.2f : ( rawYaw > 2.2f ? 2.2f : rawYaw );
		pitchSweep = ( rawPitch < -1.4f ) ? -1.4f : ( rawPitch > 1.4f ? 1.4f : rawPitch );
		const float clampedRoll = ( rawRoll > 1.2f ) ? 1.2f : rawRoll;
		const float maxHalf = ( halfFovX > halfFovY ) ? halfFovX : halfFovY;
		rollMargin = clampedRoll * 0.25f * maxHalf;
	}

	constexpr float kMaxAngle = 2.95f;
	const float angR =
		std::fmin( halfFovX + guardBandRad + rollMargin + ( yawSweep > 0.0f ? yawSweep : 0.0f ), kMaxAngle );
	const float angL =
		std::fmin( halfFovX + guardBandRad + rollMargin + ( yawSweep < 0.0f ? -yawSweep : 0.0f ), kMaxAngle );
	const float angT = std::fmin(
		halfFovY + guardBandRad + rollMargin + ( pitchSweep > 0.0f ? pitchSweep : 0.0f ), kMaxAngle );
	const float angB = std::fmin(
		halfFovY + guardBandRad + rollMargin + ( pitchSweep < 0.0f ? -pitchSweep : 0.0f ), kMaxAngle );

	const float zMidPitch =
		localPos.y * std::sin( 0.5f * pitchSweep ) + localPos.z * std::cos( 0.5f * pitchSweep );
	const float zEndPitch = localPos.y * std::sin( pitchSweep ) + localPos.z * std::cos( pitchSweep );
	const float cosPitchQuarter = std::cos( 0.25f * std::fabs( pitchSweep ) );
	const float invCosPitchQuarter = 1.0f / ( cosPitchQuarter > 0.5f ? cosPitchQuarter : 0.5f );
	const float zPitchMax = ( zMidPitch > zEndPitch ? zMidPitch : zEndPitch ) * invCosPitchQuarter;
	const float zHoriz = ( localPos.z > zPitchMax ) ? localPos.z : zPitchMax;

	const float dR = -std::cos( angR ) * localPos.x + std::sin( angR ) * zHoriz + radius;
	const float dL = std::cos( angL ) * localPos.x + std::sin( angL ) * zHoriz + radius;
	const bool inHoriz =
		( angR + angL < 3.14159265f ) ? ( dR >= -0.001f && dL >= -0.001f ) : ( dR >= -0.001f || dL >= -0.001f );
	if ( !inHoriz ) {
		return false;
	}

	const float zMidYaw = localPos.x * std::sin( 0.5f * yawSweep ) + localPos.z * std::cos( 0.5f * yawSweep );
	const float zEndYaw = localPos.x * std::sin( yawSweep ) + localPos.z * std::cos( yawSweep );
	const float cosYawQuarter = std::cos( 0.25f * std::fabs( yawSweep ) );
	const float invCosYawQuarter = 1.0f / ( cosYawQuarter > 0.5f ? cosYawQuarter : 0.5f );
	const float zYawMax = ( zMidYaw > zEndYaw ? zMidYaw : zEndYaw ) * invCosYawQuarter;
	const float zVert = ( localPos.z > zYawMax ) ? localPos.z : zYawMax;

	const float dT = -std::cos( angT ) * localPos.y + std::sin( angT ) * zVert + radius;
	const float dB = std::cos( angB ) * localPos.y + std::sin( angB ) * zVert + radius;
	const bool inVert =
		( angT + angB < 3.14159265f ) ? ( dT >= -0.001f && dB >= -0.001f ) : ( dT >= -0.001f || dB >= -0.001f );
	if ( !inVert ) {
		return false;
	}

	const float zNearMax = ( zHoriz > zVert ) ? zHoriz : zVert;
	if ( zNearMax + radius < nearCm - 0.001f ) {
		return false;
	}
	return true;
}

#endif

} // namespace streaming
} // namespace engine

#undef ORRA_VD_FLOAT2
#undef ORRA_VD_FLOAT3
#undef ORRA_VD_FLOAT4
#undef ORRA_VD_FLOAT4X4
#undef ORRA_VD_INLINE

#endif // ORRA_VIEW_DEPENDENT_STREAMER_H_INCLUDED
