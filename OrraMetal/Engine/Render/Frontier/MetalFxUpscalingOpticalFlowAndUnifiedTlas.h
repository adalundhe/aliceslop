#pragma once
#ifndef ORRA_RENDER_FRONTIER_METALFX_OPTICAL_FLOW_UNIFIED_TLAS_H
#define ORRA_RENDER_FRONTIER_METALFX_OPTICAL_FLOW_UNIFIED_TLAS_H

// ============================================================================
// Render Lane 3: Native Apple MetalFX Upscaling (Temporal & Spatial) +
//                Optical-Flow 120 Hz Frame Extrapolation / Inpainting +
//                Unified Scene Hardware Raytracing TLAS/BLAS Manager
//
// Shared C++20 / Metal 3.1 POD ABI & Bit-Consistent Portable Math.
// 100% engine-generic (zero project/game symbols, zero hardcoded policy caps).
// ============================================================================

#ifdef __METAL_VERSION__
#include <metal_stdlib>
#define ORRA_FRONTIER_NOEXCEPT
#else
#include <algorithm>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <simd/simd.h>
#define ORRA_FRONTIER_NOEXCEPT noexcept
#endif

namespace engine {
namespace render {
namespace frontier {

#ifdef __METAL_VERSION__
using Float2 = metal::float2;
using Float3 = metal::float3;
using Float4 = metal::float4;
using UInt2 = metal::uint2;
using UInt4 = metal::uint4;
#else
using Float2 = simd_float2;
using Float3 = simd_float3;
using Float4 = simd_float4;
using UInt2 = simd_uint2;
using UInt4 = simd_uint4;
#endif

// ============================================================================
// 1. Shared Engine Enums & 8-Bit Hardware RT Consumer Raymask Bits
// ============================================================================
enum UpscalerBackendKind : uint32_t {
	kUpscalerMetalFxTemporal = 0u,
	kUpscalerMetalFxSpatial = 1u,
	kUpscalerOrraTemporalFallback = 2u,
};

// Shared 8-bit hardware raytracing mask vocabulary across ALL engine consumers.
// Fits directly into Apple Silicon MTLAccelerationStructureInstanceDescriptor::mask (8-bit).
enum RaytraceMaskBits : uint32_t {
	kRayMaskNone = 0u,
	kRayMaskOpaqueGeometry = 1u << 0u,
	kRayMaskAlphaTested = 1u << 1u,
	kRayMaskHeroCharacter = 1u << 2u,
	kRayMaskReflection = 1u << 3u,
	kRayMaskShadowCaster = 1u << 4u,
	kRayMaskGiBounce = 1u << 5u,
	kRayMaskCausticRefractor = 1u << 6u,
	kRayMaskWeatherShelter = 1u << 7u,
	kRayMaskAll = 0xFFu,
};

enum RaytraceConsumerChannel : uint32_t {
	kRayConsumerHybridReflections = 0u,
	kRayConsumerRestirGi = 1u,
	kRayConsumerSoftCachedShadows = 2u,
	kRayConsumerSpectralCaustics = 3u,
	kRayConsumerWeatherShelter = 4u,
	kRayConsumerCount = 5u,
};

enum TlasInstanceFlags : uint32_t {
	kTlasInstanceFlagNone = 0u,
	kTlasInstanceFlagOpaque = 1u << 0u,
	kTlasInstanceFlagDisableCulling = 1u << 1u,
	kTlasInstanceFlagDynamic = 1u << 2u,
	kTlasInstanceFlagHidden = 1u << 3u,
};

enum OpticalFlowFlags : uint32_t {
	kOpticalFlowFlagNone = 0u,
	kOpticalFlowFlagDepthReversed = 1u << 0u,
	kOpticalFlowFlagUseMotionPrior = 1u << 1u,
	kOpticalFlowFlagEnableInpaint = 1u << 2u,
	kOpticalFlowFlagBidirectionalCheck = 1u << 3u,
	kOpticalFlowFlagExtrapolateForward = 1u << 4u,
	kOpticalFlowFlagUseCoarseFlowPrior = 1u << 5u,
};

enum DisocclusionReasonBits : uint32_t {
	kDisocclusionNone = 0u,
	kDisocclusionDepth = 1u << 0u,
	kDisocclusionNormal = 1u << 1u,
	kDisocclusionMotion = 1u << 2u,
	kDisocclusionOutOfBounds = 1u << 3u,
};

enum RayQueryFlags : uint32_t {
	kRayQueryFlagNone = 0u,
	kRayQueryFlagAnyHit = 1u << 0u,
	kRayQueryFlagOpaqueOnly = 1u << 1u,
};

enum FrameGenTelemetryFlags : uint32_t {
	kTelemetryFlagNone = 0u,
	kTelemetryFlagMetalFxTemporalActive = 1u << 0u,
	kTelemetryFlagMetalFxSpatialActive = 1u << 1u,
	kTelemetryFlagComputeFallbackActive = 1u << 2u,
	kTelemetryFlagFrameGenEnabled = 1u << 3u,
	kTelemetryFlagTlasHardwareRtActive = 1u << 4u,
	kTelemetryFlagDisabledNoOp = 1u << 5u,
};

enum TemporalFallbackFlags : uint32_t {
	kTemporalFallbackFlagNone = 0u,
	kTemporalFallbackFlagHasDepth = 1u << 0u,
	kTemporalFallbackFlagHasPrevDepth = 1u << 1u,
};

// Fixed-point scale for atomic GPU accumulation of flow magnitude sum (1/64 px resolution).
enum : uint32_t {
	kFlowMagFixedScaleShift = 6u,
	kFlowMagFixedScaleInt = 64u,
	kInvalidTlasIndex = 0xFFFFFFFFu,
};

// ============================================================================
// 2. Shared GPU POD Structs (Exact Size & Alignment ABI Assertions)
// ============================================================================

// Unified TLAS instance descriptor metadata (64 bytes, 4-byte aligned).
// transformCol0..3 match MTLPackedFloat4x3 column-major 3x4 affine layout (48 bytes):
//   col0 = local +X axis in world, col1 = +Y, col2 = +Z, col3 = world translation.
struct UnifiedTlasInstanceGpu {
	float transformCol0[3];
	float transformCol1[3];
	float transformCol2[3];
	float transformCol3[3];
	uint32_t blasHandle;
	uint32_t instanceMask;
	uint32_t materialId;
	uint32_t flags;
};
static_assert( sizeof( UnifiedTlasInstanceGpu ) == 64u, "UnifiedTlasInstanceGpu must be exactly 64 bytes" );

// Optical-flow & 120 Hz frame extrapolation uniforms (96 bytes, 8-byte aligned).
struct OpticalFlowUniforms {
	uint32_t width;
	uint32_t height;
	uint32_t searchRadiusPx;
	uint32_t pyramidLevel;

	float motionWeight;
	float depthDisocclusionThresh;
	float extrapolationAlpha;
	uint32_t blockRadiusPx;

	Float2 jitterXY;
	Float2 invJitterXY;

	float normalDisocclusionThresh;
	float motionDisocclusionThreshPx;
	float maxMotionPx;
	uint32_t inpaintRadiusPx;

	uint32_t outputWidth;
	uint32_t outputHeight;
	float nearPlaneCm;
	float farPlaneCm;

	float mipLodBias;
	uint32_t frameIndex;
	uint32_t flags;
	uint32_t pyramidLevelCount; // Number of coarse-to-fine pyramid levels (0/1 = single level, 2..4 = multi-level)
};
static_assert( sizeof( OpticalFlowUniforms ) == 96u, "OpticalFlowUniforms must be exactly 96 bytes" );

// Unified frame-generation & TLAS quality telemetry snapshot (32 bytes).
struct FrameGenQualityTelemetry {
	uint32_t disoccludedPixelCount;
	uint32_t clampedMotionCount;
	float meanFlowMagPx;
	uint32_t tlasInstanceCount;
	uint32_t tlasRefitCount;
	uint32_t tlasRebuildCount;
	uint32_t compactedBytesSaved;
	uint32_t flags;
};
static_assert( sizeof( FrameGenQualityTelemetry ) == 32u, "FrameGenQualityTelemetry must be exactly 32 bytes" );

// GPU atomic-friendly optical-flow & disocclusion counter block (16 bytes).
struct OpticalFlowStatsGpu {
	uint32_t disoccludedPixelCount;
	uint32_t clampedMotionCount;
	uint32_t flowMagSumQ6;
	uint32_t validPixelCount;
};
static_assert( sizeof( OpticalFlowStatsGpu ) == 16u, "OpticalFlowStatsGpu must be exactly 16 bytes" );

// Extended 32-byte GPU counter layout with wrap-free 64-bit Q6 flow-magnitude sum
// (required for 4K+ frames where 8.3M px * 16 px * 64 = 8.5e9 > UINT32_MAX).
// Bytes 0..15 remain binary-identical to OpticalFlowStatsGpu.
struct OpticalFlowStatsGpuExtended {
	OpticalFlowStatsGpu base;
	uint32_t flowMagSumQ6Lo;
	uint32_t flowMagSumQ6Hi;
	uint32_t executedPyramidLevels;
	uint32_t reserved0;
};
static_assert( sizeof( OpticalFlowStatsGpuExtended ) == 32u,
			   "OpticalFlowStatsGpuExtended must be exactly 32 bytes" );

// Unified hardware raytracing batch query input (48 bytes).
struct UnifiedRayQueryGpu {
	float originX;
	float originY;
	float originZ;
	float tMin;

	float dirX;
	float dirY;
	float dirZ;
	float tMax;

	uint32_t rayMask;
	uint32_t queryFlags;
	uint32_t consumerChannel;
	uint32_t userTag;
};
static_assert( sizeof( UnifiedRayQueryGpu ) == 48u, "UnifiedRayQueryGpu must be exactly 48 bytes" );

// Unified hardware raytracing batch query hit output (32 bytes).
struct UnifiedRayHitGpu {
	uint32_t hit;
	float distance;
	uint32_t instanceId;
	uint32_t primitiveId;
	float baryU;
	float baryV;
	uint32_t materialId;
	uint32_t flags; // Bit 0 = front-facing, bits 8..15 = matched instanceMask
};
static_assert( sizeof( UnifiedRayHitGpu ) == 32u, "UnifiedRayHitGpu must be exactly 32 bytes" );

// Dispatch uniforms for unifiedTlasQueryBatch (16 bytes).
struct UnifiedRayQueryUniforms {
	uint32_t rayCount;
	uint32_t instanceCount;
	uint32_t defaultRayMask;
	uint32_t flags;
};
static_assert( sizeof( UnifiedRayQueryUniforms ) == 16u, "UnifiedRayQueryUniforms must be exactly 16 bytes" );

// High-quality Metal compute fallback upscaler uniforms (64 bytes).
struct TemporalFallbackUniforms {
	uint32_t inputWidth;
	uint32_t inputHeight;
	uint32_t outputWidth;
	uint32_t outputHeight;

	Float2 jitterPx;
	Float2 motionScale;

	float depthDisocclusionThresh;
	float historyBlendMax;
	float exposure;
	float sharpness;

	uint32_t resetHistory;
	uint32_t depthReversed;
	uint32_t flags;
	float prevExposure; // Previous frame exposure used to keep history in consistent exposure space
};
static_assert( sizeof( TemporalFallbackUniforms ) == 64u, "TemporalFallbackUniforms must be exactly 64 bytes" );

// Tight 24-byte axis-aligned bounding box (binary-compatible with MTLAxisAlignedBoundingBox).
struct TlasAabb {
	float minX;
	float minY;
	float minZ;
	float maxX;
	float maxY;
	float maxZ;
};
static_assert( sizeof( TlasAabb ) == 24u, "TlasAabb must be exactly 24 bytes" );

// ============================================================================
// 3. Portable CPU <-> Metal Math Helpers
// ============================================================================
namespace frontier_math {

inline Float2 makeFloat2( float x, float y ) ORRA_FRONTIER_NOEXCEPT {
#ifdef __METAL_VERSION__
	return metal::float2( x, y );
#else
	return simd_make_float2( x, y );
#endif
}

inline Float3 makeFloat3( float x, float y, float z ) ORRA_FRONTIER_NOEXCEPT {
#ifdef __METAL_VERSION__
	return metal::float3( x, y, z );
#else
	return simd_make_float3( x, y, z );
#endif
}

inline float fMin( float a, float b ) ORRA_FRONTIER_NOEXCEPT {
#ifdef __METAL_VERSION__
	return metal::min( a, b );
#else
	return ( a < b ) ? a : b;
#endif
}

inline float fMax( float a, float b ) ORRA_FRONTIER_NOEXCEPT {
#ifdef __METAL_VERSION__
	return metal::max( a, b );
#else
	return ( a > b ) ? a : b;
#endif
}

inline float fClamp( float x, float lo, float hi ) ORRA_FRONTIER_NOEXCEPT {
	return fMin( fMax( x, lo ), hi );
}

inline float fAbs( float x ) ORRA_FRONTIER_NOEXCEPT {
#ifdef __METAL_VERSION__
	return metal::abs( x );
#else
	return std::fabs( x );
#endif
}

inline float fSqrt( float x ) ORRA_FRONTIER_NOEXCEPT {
#ifdef __METAL_VERSION__
	return metal::sqrt( fMax( x, 0.0f ) );
#else
	return std::sqrt( fMax( x, 0.0f ) );
#endif
}

inline float fLog2( float x ) ORRA_FRONTIER_NOEXCEPT {
#ifdef __METAL_VERSION__
	return metal::log2( fMax( x, 1e-20f ) );
#else
	return std::log2( fMax( x, 1e-20f ) );
#endif
}

inline bool fIsFinite( float x ) ORRA_FRONTIER_NOEXCEPT {
#ifdef __METAL_VERSION__
	return metal::isfinite( x );
#else
	return std::isfinite( x );
#endif
}

inline uint32_t uPopcount( uint32_t v ) ORRA_FRONTIER_NOEXCEPT {
#ifdef __METAL_VERSION__
	return metal::popcount( v );
#else
	return static_cast<uint32_t>( std::popcount( v ) );
#endif
}

// Rec.709 linear luminance.
inline float lumaRec709( Float3 rgb ) ORRA_FRONTIER_NOEXCEPT {
	return rgb.x * 0.2126f + rgb.y * 0.7152f + rgb.z * 0.0722f;
}

// ============================================================================
// 3A. Halton (2, 3) Sub-Pixel Camera Jitter & Exact MetalFX Mip-LOD Bias
// ============================================================================

// Exact 1-based radical inverse in base b (b >= 2), returning values strictly in (0, 1).
inline float haltonRadicalInverse( uint32_t oneBasedIndex, uint32_t base ) ORRA_FRONTIER_NOEXCEPT {
	if ( base < 2u ) {
		return 0.5f;
	}
	float result = 0.0f;
	float f = 1.0f / static_cast<float>( base );
	uint32_t i = oneBasedIndex;
	while ( i > 0u ) {
		const uint32_t digit = i % base;
		result += f * static_cast<float>( digit );
		i /= base;
		f /= static_cast<float>( base );
	}
	return result;
}

// Halton (2, 3) sub-pixel jitter in [-0.5, +0.5) pixel units matching MetalFX jitterOffsetX/Y.
inline Float2 haltonJitterPx( uint32_t frameIndex, uint32_t sequenceLength ) ORRA_FRONTIER_NOEXCEPT {
	const uint32_t period = ( sequenceLength > 0u ) ? sequenceLength : 1u;
	const uint32_t sampleIndex = ( frameIndex % period ) + 1u;
	const float jx = haltonRadicalInverse( sampleIndex, 2u ) - 0.5f;
	const float jy = haltonRadicalInverse( sampleIndex, 3u ) - 0.5f;
	return makeFloat2( jx, jy );
}

// Converts sub-pixel jitter (px, Metal +Y down) into clip-space projection NDC offset (+Y up)
// matching Apple's MTLFXTemporalScaler.jitterOffsetX/Y and orraTemporalUpscaleFallback's
// un-jitter (`inPos = uv * inDims - 0.5 - jitterPx`) so projection shift cancels sample offset.
inline Float2 jitterPxToNdc( Float2 jitterPx, uint32_t width, uint32_t height ) ORRA_FRONTIER_NOEXCEPT {
	const float invW = ( width > 0u ) ? ( -2.0f / static_cast<float>( width ) ) : 0.0f;
	const float invH = ( height > 0u ) ? ( 2.0f / static_cast<float>( height ) ) : 0.0f;
	return makeFloat2( jitterPx.x * invW, jitterPx.y * invH );
}

// Exact MetalFX Temporal Scaler texture mip-LOD bias:
//   delta_LOD = clamp( log2(W_in / W_out), clampMin, clampMax )
inline float computeMetalFxMipLodBias( uint32_t inputWidth, uint32_t outputWidth, float clampMin,
									   float clampMax ) ORRA_FRONTIER_NOEXCEPT {
	if ( inputWidth == 0u || outputWidth == 0u ) {
		return 0.0f;
	}
	const float ratio = static_cast<float>( inputWidth ) / static_cast<float>( outputWidth );
	const float rawBias = fLog2( ratio );
	const float lo = fMin( clampMin, clampMax );
	const float hi = fMax( clampMin, clampMax );
	return fClamp( rawBias, lo, hi );
}

// ============================================================================
// 3B. Depth Linearization, 24-Bit Census Hamming & 2x2 Lucas-Kanade Solver
// ============================================================================

inline float depthSampleToLinearCm( float z, float nearCm, float farCm,
									bool depthReversed ) ORRA_FRONTIER_NOEXCEPT {
	const float safeNear = fMax( nearCm, 1e-3f );
	const float safeFar = fMax( farCm, safeNear + 1.0f );
	const float zClamped = fIsFinite( z ) ? fClamp( z, 0.0f, 1.0f ) : ( depthReversed ? 0.0f : 1.0f );
	if ( depthReversed ) {
		// Reversed-Z: z = near*(far - d) / (d*(far - near)) => d = (near*far) / (z*(far - near) + near)
		const float denom = fMax( zClamped * ( safeFar - safeNear ) + safeNear, 1e-5f );
		return ( safeNear * safeFar ) / denom;
	}
	// Standard-Z: z = far*(d - near) / (d*(far - near)) => d = (near*far) / (far - z*(far - near))
	const float denom = fMax( safeFar - zClamped * ( safeFar - safeNear ), 1e-5f );
	return ( safeNear * safeFar ) / denom;
}

// Normalized 24-bit 5x5 Census Hamming distance in [0, 1].
inline float censusHammingNormalized24( uint32_t descA, uint32_t descB ) ORRA_FRONTIER_NOEXCEPT {
	const uint32_t diff = ( descA ^ descB ) & 0x00FFFFFFu;
	return static_cast<float>( uPopcount( diff ) ) * ( 1.0f / 24.0f );
}

// Regularized 2x2 Lucas-Kanade normal-equation step solver:
//   [a00 + reg, a01      ] [du] = [b0]
//   [a01,       a11 + reg] [dv]   [b1]
inline Float2 solveLucasKanadeStep2x2( float a00, float a01, float a11, float b0, float b1,
									   float maxStepPx ) ORRA_FRONTIER_NOEXCEPT {
	const float trace = a00 + a11;
	if ( !fIsFinite( trace ) || trace <= 1e-5f ) {
		return makeFloat2( 0.0f, 0.0f );
	}
	const float reg = fMax( 1e-4f, trace * 1e-3f );
	const float d00 = a00 + reg;
	const float d11 = a11 + reg;
	const float det = d00 * d11 - a01 * a01;
	if ( !fIsFinite( det ) || det <= 1e-7f ) {
		return makeFloat2( 0.0f, 0.0f );
	}
	const float invDet = 1.0f / det;
	const float du = ( d11 * b0 - a01 * b1 ) * invDet;
	const float dv = ( d00 * b1 - a01 * b0 ) * invDet;
	if ( !fIsFinite( du ) || !fIsFinite( dv ) ) {
		return makeFloat2( 0.0f, 0.0f );
	}
	const float lim = fMax( maxStepPx, 0.05f );
	return makeFloat2( fClamp( du, -lim, lim ), fClamp( dv, -lim, lim ) );
}

// Evaluates 3-factor disocclusion mask:
//   1. Depth consistency: warped pair |dCurr - dPrev|, anchor jump |dCenterCurr - dCurr|,
//      and physical background uncovering (dCenterCurr > dCenterPrev * (1 + depthThresh)).
//   2. Normal consistency: dot(nCurr, nPrev) < normalThresh.
//   3. Bidirectional / spatial motion jump: |mv - mvAtCurr| > motionThreshPx.
inline uint32_t evaluateDisocclusionMask( float dCurrLinCm, float dPrevLinCm, float dCenterCurrLinCm,
										  float dCenterPrevLinCm, float normalDot, bool hasValidNormals,
										  float motionJumpPx, float depthThresh, float normalThresh,
										  float motionThreshPx, bool inCurr,
										  bool inPrev ) ORRA_FRONTIER_NOEXCEPT {
	uint32_t mask = kDisocclusionNone;
	if ( !inCurr || !inPrev ) {
		mask |= kDisocclusionOutOfBounds;
	}
	const float minPair = fMax( fMin( dCurrLinCm, dPrevLinCm ), 1e-3f );
	const float relPairDiff = fAbs( dCurrLinCm - dPrevLinCm ) / minPair;
	const float minAnchor = fMax( fMin( dCenterCurrLinCm, dCurrLinCm ), 1e-3f );
	const float relAnchorDiff = fAbs( dCenterCurrLinCm - dCurrLinCm ) / minAnchor;
	const bool uncoveredBackground = ( dCenterCurrLinCm > dCenterPrevLinCm * ( 1.0f + depthThresh ) );
	if ( !fIsFinite( relPairDiff ) || relPairDiff > depthThresh || !fIsFinite( relAnchorDiff ) ||
		 relAnchorDiff > depthThresh || uncoveredBackground ) {
		mask |= kDisocclusionDepth;
	}
	if ( hasValidNormals && ( !fIsFinite( normalDot ) || normalDot < normalThresh ) ) {
		mask |= kDisocclusionNormal;
	}
	if ( !fIsFinite( motionJumpPx ) || motionJumpPx > motionThreshPx ) {
		mask |= kDisocclusionMotion;
	}
	return mask;
}

// ============================================================================
// 3C. Unified TLAS AABB & SAH Quality Degradation Metric (Refit vs Rebuild)
// ============================================================================

inline TlasAabb makeEmptyTlasAabb() ORRA_FRONTIER_NOEXCEPT {
	TlasAabb b;
	b.minX = 1e30f;
	b.minY = 1e30f;
	b.minZ = 1e30f;
	b.maxX = -1e30f;
	b.maxY = -1e30f;
	b.maxZ = -1e30f;
	return b;
}

inline bool isTlasAabbValid( TlasAabb b ) ORRA_FRONTIER_NOEXCEPT {
	return ( b.minX <= b.maxX ) && ( b.minY <= b.maxY ) && ( b.minZ <= b.maxZ );
}

inline TlasAabb unionTlasAabb( TlasAabb a, TlasAabb b ) ORRA_FRONTIER_NOEXCEPT {
	if ( !isTlasAabbValid( a ) ) {
		return b;
	}
	if ( !isTlasAabbValid( b ) ) {
		return a;
	}
	TlasAabb u;
	u.minX = fMin( a.minX, b.minX );
	u.minY = fMin( a.minY, b.minY );
	u.minZ = fMin( a.minZ, b.minZ );
	u.maxX = fMax( a.maxX, b.maxX );
	u.maxY = fMax( a.maxY, b.maxY );
	u.maxZ = fMax( a.maxZ, b.maxZ );
	return u;
}

inline float aabbSurfaceArea( TlasAabb b ) ORRA_FRONTIER_NOEXCEPT {
	if ( !isTlasAabbValid( b ) ) {
		return 0.0f;
	}
	const float ex = fMax( b.maxX - b.minX, 0.0f );
	const float ey = fMax( b.maxY - b.minY, 0.0f );
	const float ez = fMax( b.maxZ - b.minZ, 0.0f );
	return 2.0f * ( ex * ey + ey * ez + ez * ex );
}

// Exact Arvo transformed AABB for column-major 3x4 affine matrix stored in UnifiedTlasInstanceGpu.
inline TlasAabb transformTlasAabb( TlasAabb localB, UnifiedTlasInstanceGpu inst ) ORRA_FRONTIER_NOEXCEPT {
	if ( !isTlasAabbValid( localB ) ) {
		return makeEmptyTlasAabb();
	}
	const float cx = 0.5f * ( localB.minX + localB.maxX );
	const float cy = 0.5f * ( localB.minY + localB.maxY );
	const float cz = 0.5f * ( localB.minZ + localB.maxZ );
	const float hx = 0.5f * ( localB.maxX - localB.minX );
	const float hy = 0.5f * ( localB.maxY - localB.minY );
	const float hz = 0.5f * ( localB.maxZ - localB.minZ );

	const float wx = inst.transformCol0[0] * cx + inst.transformCol1[0] * cy + inst.transformCol2[0] * cz +
					 inst.transformCol3[0];
	const float wy = inst.transformCol0[1] * cx + inst.transformCol1[1] * cy + inst.transformCol2[1] * cz +
					 inst.transformCol3[1];
	const float wz = inst.transformCol0[2] * cx + inst.transformCol1[2] * cy + inst.transformCol2[2] * cz +
					 inst.transformCol3[2];

	const float ex = fAbs( inst.transformCol0[0] ) * hx + fAbs( inst.transformCol1[0] ) * hy +
					 fAbs( inst.transformCol2[0] ) * hz;
	const float ey = fAbs( inst.transformCol0[1] ) * hx + fAbs( inst.transformCol1[1] ) * hy +
					 fAbs( inst.transformCol2[1] ) * hz;
	const float ez = fAbs( inst.transformCol0[2] ) * hx + fAbs( inst.transformCol1[2] ) * hy +
					 fAbs( inst.transformCol2[2] ) * hz;

	TlasAabb out;
	out.minX = wx - ex;
	out.minY = wy - ey;
	out.minZ = wz - ez;
	out.maxX = wx + ex;
	out.maxY = wy + ey;
	out.maxZ = wz + ez;
	return out;
}

// Computes SAH surface-area inflation ratio under dynamic transforms:
//   ratio = (sum_i SA(union(buildAabb_i, currAabb_i)) + SA(currRootAabb)) /
//           max(sum_i SA(buildAabb_i) + SA(buildRootAabb), eps)
// Equals 1.0 immediately after a clean rebuild, rises monotonically as instances translate/rotate/scale,
// and triggers automatic rebuild + compaction when ratio >= cfg.tlasRefitDegradationRatio.
inline float computeSahDegradationRatio( float sumUnionInstanceArea, float currRootArea,
										 float sumBuildInstanceArea,
										 float buildRootArea ) ORRA_FRONTIER_NOEXCEPT {
	const float denom = sumBuildInstanceArea + buildRootArea;
	if ( !fIsFinite( denom ) || denom <= 1e-4f ) {
		return 1.0f;
	}
	const float numer = fMax( sumUnionInstanceArea + currRootArea, denom );
	const float ratio = numer / denom;
	return fIsFinite( ratio ) ? fMax( ratio, 1.0f ) : 1.0f;
}

} // namespace frontier_math

#ifdef __METAL_VERSION__
namespace reconstruction {
using namespace metal;

inline float3 sanitizeRgb( float3 c ) {
	return float3( isfinite( c.x ) ? max( c.x, 0.0f ) : 0.0f,
				   isfinite( c.y ) ? max( c.y, 0.0f ) : 0.0f,
				   isfinite( c.z ) ? max( c.z, 0.0f ) : 0.0f );
}

template <typename Source>
inline float3 readRgbClamped( Source tex, int2 coord, int2 dims ) {
	const int2 c = clamp( coord, int2( 0 ), max( dims - int2( 1 ), int2( 0 ) ) );
	return sanitizeRgb( float3( tex.read( uint2( c ) ).rgb ) );
}

// Catmull-Rom 1D cubic weight for t in [0, 1].
inline float4 catmullRomWeights( float f ) {
	const float f2 = f * f;
	const float f3 = f2 * f;
	return float4( -0.5f * f3 + f2 - 0.5f * f,
				   1.5f * f3 - 2.5f * f2 + 1.0f,
				   -1.5f * f3 + 2.0f * f2 + 0.5f * f,
				   0.5f * f3 - 0.5f * f2 );
}

// Pixel coordinates use integer texel centers. For an unjittered output site
// use displayUv * float2( dims ) - 0.5f - jitterPx, paired with jitterPxToNdc.
// A source can be a read or sample texture, or an adapter exposing read(uint2)
// for per-texel radiance composition. Coverage and depth never enter this filter.
template <typename Source>
inline float3 sampleCatmullRomRgb( Source tex, float2 pos, int2 dims ) {
	const float2 clamped = clamp( pos, float2( 0.0f ), float2( dims - int2( 1 ) ) );
	const int2 base = int2( floor( clamped ) );
	const float2 f = clamped - float2( base );
	const float4 wx = catmullRomWeights( f.x );
	const float4 wy = catmullRomWeights( f.y );

	float3 sum = float3( 0.0f );
	float3 minNeighbor = float3( 1e30f );
	float3 maxNeighbor = float3( 0.0f );

	for ( int j = -1; j <= 2; ++j ) {
		const float wyj = wy[j + 1];
		float3 row = float3( 0.0f );
		for ( int i = -1; i <= 2; ++i ) {
			const float3 c = readRgbClamped( tex, base + int2( i, j ), dims );
			row += c * wx[i + 1];
			if ( i >= 0 && i <= 1 && j >= 0 && j <= 1 ) {
				minNeighbor = min( minNeighbor, c );
				maxNeighbor = max( maxNeighbor, c );
			}
		}
		sum += row * wyj;
	}
	// Anti-ringing clamp against local 2x2 support box.
	return clamp( sanitizeRgb( sum ), minNeighbor, maxNeighbor );
}

struct CatmullRomNeighborhood {
	float3 rgb;
	float3 lo;
	float3 hi;
	float4 diagLuma;
};

inline float3 tapCatmullRomGrid4x4( const thread float3 grid[4][4], float2 p ) {
	const float2 q = clamp( p, float2( 0.0f ), float2( 2.9999f ) );
	const int2 q0 = int2( floor( q ) );
	const float2 t = q - float2( q0 );
	const float3 r0 = mix( grid[q0.y][q0.x], grid[q0.y][q0.x + 1], t.x );
	const float3 r1 = mix( grid[q0.y + 1][q0.x], grid[q0.y + 1][q0.x + 1], t.x );
	return mix( r0, r1, t.y );
}

// Reconstructs Catmull-Rom RGB AND computes the 8-tap neighborhood clamp box (lo/hi)
// plus the 4 diagonal regional luminances at (+-0.848528, +-0.848528) directly from
// the already-fetched 4x4 register grid (eliminates 8 redundant multi-texture taps/px).
template <typename Source>
inline CatmullRomNeighborhood sampleCatmullRomRgbWithNeighborhood( Source tex, float2 pos, int2 dims ) {
	const float2 clamped = clamp( pos, float2( 0.0f ), float2( dims - int2( 1 ) ) );
	const int2 base = int2( floor( clamped ) );
	const float2 f = clamped - float2( base );
	const float4 wx = catmullRomWeights( f.x );
	const float4 wy = catmullRomWeights( f.y );

	float3 grid[4][4];
	float3 sum = float3( 0.0f );
	float3 min2x2 = float3( 1e30f );
	float3 max2x2 = float3( 0.0f );

	for ( int j = -1; j <= 2; ++j ) {
		const float wyj = wy[j + 1];
		float3 row = float3( 0.0f );
		for ( int i = -1; i <= 2; ++i ) {
			const float3 c = readRgbClamped( tex, base + int2( i, j ), dims );
			grid[j + 1][i + 1] = c;
			row += c * wx[i + 1];
			if ( i >= 0 && i <= 1 && j >= 0 && j <= 1 ) {
				min2x2 = min( min2x2, c );
				max2x2 = max( max2x2, c );
			}
		}
		sum += row * wyj;
	}

	const float3 rgb = clamp( sanitizeRgb( sum ), min2x2, max2x2 );

	const float2 centerLocal = f + float2( 1.0f );
	constexpr float kDiag = 0.84852814f; // 1.2 * cos(pi/4) — exact match to 8-tap ring radius 1.2
	constexpr float kCard = 1.0f;		 // strictly inside [0, 3] for all f in [0, 1)
	constexpr float3 kLuma = float3( 0.2126f, 0.7152f, 0.0722f );

	const float3 n0 = tapCatmullRomGrid4x4( grid, centerLocal + float2( kCard, 0.0f ) );
	const float3 n1 = tapCatmullRomGrid4x4( grid, centerLocal + float2( kDiag, kDiag ) );
	const float3 n2 = tapCatmullRomGrid4x4( grid, centerLocal + float2( 0.0f, kCard ) );
	const float3 n3 = tapCatmullRomGrid4x4( grid, centerLocal + float2( -kDiag, kDiag ) );
	const float3 n4 = tapCatmullRomGrid4x4( grid, centerLocal + float2( -kCard, 0.0f ) );
	const float3 n5 = tapCatmullRomGrid4x4( grid, centerLocal + float2( -kDiag, -kDiag ) );
	const float3 n6 = tapCatmullRomGrid4x4( grid, centerLocal + float2( 0.0f, -kCard ) );
	const float3 n7 = tapCatmullRomGrid4x4( grid, centerLocal + float2( kDiag, -kDiag ) );

	float3 lo = min( rgb, min( min( min( n0, n1 ), min( n2, n3 ) ), min( min( n4, n5 ), min( n6, n7 ) ) ) );
	float3 hi = max( rgb, max( max( max( n0, n1 ), max( n2, n3 ) ), max( max( n4, n5 ), max( n6, n7 ) ) ) );

	CatmullRomNeighborhood out;
	out.rgb = rgb;
	out.lo = lo;
	out.hi = hi;
	out.diagLuma = float4( dot( n1, kLuma ), dot( n3, kLuma ), dot( n5, kLuma ), dot( n7, kLuma ) );
	return out;
}

} // namespace reconstruction
#endif

} // namespace frontier
} // namespace render
} // namespace engine

#endif // ORRA_RENDER_FRONTIER_METALFX_OPTICAL_FLOW_UNIFIED_TLAS_H
