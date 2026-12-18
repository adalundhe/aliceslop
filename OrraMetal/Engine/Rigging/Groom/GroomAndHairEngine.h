#pragma once
#ifndef ORRA_ENGINE_RIGGING_GROOM_GROOM_AND_HAIR_ENGINE_H
#define ORRA_ENGINE_RIGGING_GROOM_GROOM_AND_HAIR_ENGINE_H

// ============================================================================
// OrraMetal Dedicated GPU Strand Hair, Fur & Groom Physics + Guide-to-Strand
// Interpolation + Wetness Clumping + 4-Harmonic Fourier Opacity Mapping (FOM)
// + Energy-Conserving Marschner Dual-Scattering
//
// Shared C++20 / Metal 3.1 POD ABI & Single-Source-of-Truth Math Kernels.
// Coordinate convention: Z-up right-handed SI metres.
// ============================================================================

#ifdef __METAL_VERSION__
#include <metal_stdlib>
using namespace metal;
#define ORRA_GROOM_CONST static constant constexpr
#define ORRA_GROOM_THREAD thread
#define ORRA_GROOM_DEVICE device
#define ORRA_GROOM_CONSTANT constant
#define ORRA_GROOM_NO_FP_CONTRACT _Pragma( "clang fp contract(off)" )
#else
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <simd/simd.h>
#include <type_traits>
#define ORRA_GROOM_CONST inline constexpr
#define ORRA_GROOM_THREAD
#define ORRA_GROOM_DEVICE
#define ORRA_GROOM_CONSTANT
#ifdef __clang__
#define ORRA_GROOM_NO_FP_CONTRACT _Pragma( "clang fp contract(off)" )
#else
#define ORRA_GROOM_NO_FP_CONTRACT
#endif
#endif

namespace engine {
namespace rigging {
namespace groom {

#ifdef __METAL_VERSION__
using GroomF2 = float2;
using GroomF3 = float3;
using GroomF4 = float4;
#else
using GroomF2 = simd_float2;
using GroomF3 = simd_float3;
using GroomF4 = simd_float4;
#endif

// Immutable mathematical & SI physical constants (CODATA 2018 / NIST).
ORRA_GROOM_CONST float kGroomPi = 3.14159265358979323846f;
ORRA_GROOM_CONST float kGroomTwoPi = 6.28318530717958647692f;
ORRA_GROOM_CONST float kGroomInvFourPi = 0.07957747154594766788f;
ORRA_GROOM_CONST float kGroomStdGravityMps2 = 9.80665f;
ORRA_GROOM_CONST float kGroomGoldenAngleRad = 2.39996322972865332223f;
ORRA_GROOM_CONST float kGroomFomEmptyDepthSentinel = 1.0e30f;
ORRA_GROOM_CONST uint32_t kGroomInvalidIndex = 0xFFFFFFFFu;
// Thread-local XPBD Lagrange multiplier capacity per guide strand (covers up to 64 verts/strand in registers).
enum : uint32_t { kGroomXpbdLocalLambdaCap = 64u };
// Fixed-point quantization scale (2^17) for bit-exact commutative clump & voxel reduction across CPU & Metal 3.1.
ORRA_GROOM_CONST float kGroomFixedAccumScale = 131072.0f;
ORRA_GROOM_CONST float kGroomInvFixedAccumScale = 1.0f / 131072.0f;

// Lanczos sigma factors for N = 4 Fourier harmonics: sin(pi * k / 4) / (pi * k / 4).
ORRA_GROOM_CONST float kGroomLanczosSigma1 = 0.9003163161571060f;
ORRA_GROOM_CONST float kGroomLanczosSigma2 = 0.6366197723675814f;
ORRA_GROOM_CONST float kGroomLanczosSigma3 = 0.3001054387190353f;

// Feature flags in GroomSimUniforms::flags.
enum GroomSimFlags : uint32_t {
	kGroomFlagNone = 0u,
	kGroomFlagWetnessClumping = 1u << 0u,
	kGroomFlagSelfCollision = 1u << 1u,
	kGroomFlagFomShadows = 1u << 2u,
	kGroomFlagDualScattering = 1u << 3u,
	// When set, GroomSimUniforms::viewDir{X,Y,Z} carries camera world position for per-vertex perspective V.
	kGroomFlagPerspectiveView = 1u << 4u,
	kGroomFlagAllDefault =
		kGroomFlagWetnessClumping | kGroomFlagSelfCollision | kGroomFlagFomShadows | kGroomFlagDualScattering,
};

// Per-rendered-vertex flags packed into top 8 bits of GroomRenderedStrandVertexGpu::covColorFlagsPack.
enum GroomRenderVertexFlags : uint32_t {
	kGroomRenderFlagNone = 0u,
	kGroomRenderFlagActive = 1u << 0u,
	kGroomRenderFlagRoot = 1u << 1u,
	kGroomRenderFlagTip = 1u << 2u,
	kGroomRenderFlagFlyaway = 1u << 3u,
	kGroomRenderFlagWet = 1u << 4u,
};

// ============================================================================
// Exact Shared C++20 / Metal 3.1 GPU POD Structs
// ============================================================================

// Simulated guide strand vertex (48 bytes exact, alignas(16) -> 3 x 128-bit coalesced loads).
// Stores full FP32 pos, prevPos, vel plus IEEE-FP16/UNORM16/bitfield-packed invMass,
// restLength, twistAngle, wetness01, strandId (20-bit, up to 1M guides), vertexIndex (12-bit, up to 4095).
struct alignas( 16 ) GroomStrandVertexGpu {
	float posX;
	float posY;
	float posZ;
	uint32_t invMassRestLenPack; // [0..15] fp16 invMass [1/kg], [16..31] fp16 restLength [m]

	float prevPosX;
	float prevPosY;
	float prevPosZ;
	uint32_t twistWetPack; // [0..15] fp16 twistAngle [rad], [16..31] unorm16 wetness01 [0..1]

	float velX;
	float velY;
	float velZ;
	uint32_t strandVertPack; // [0..19] strandId, [20..31] vertexIndex
};
static_assert( sizeof( GroomStrandVertexGpu ) == 48u, "GroomStrandVertexGpu ABI must be 48 bytes" );
static_assert( alignof( GroomStrandVertexGpu ) == 16u, "GroomStrandVertexGpu ABI must be 16-byte aligned" );

// Guide strand header metadata (32 bytes exact, alignas(16)).
struct alignas( 16 ) GroomGuideHeaderGpu {
	uint32_t firstVertex;
	uint32_t vertexCount;
	uint32_t rootBoneIndex;
	uint32_t clumpId;

	float thicknessRootM;
	float thicknessTipM;
	float melanin01;
	float pheomelanin01;
};
static_assert( sizeof( GroomGuideHeaderGpu ) == 32u, "GroomGuideHeaderGpu ABI must be 32 bytes" );
static_assert( alignof( GroomGuideHeaderGpu ) == 16u, "GroomGuideHeaderGpu ABI must be 16-byte aligned" );

// Expanded rendered strand vertex (32 bytes exact, alignas(16)).
// Stores full FP32 worldPos, widthM, tangent + packed coverageAlpha, hairColorWeight, flags.
struct alignas( 16 ) GroomRenderedStrandVertexGpu {
	float worldPosX;
	float worldPosY;
	float worldPosZ;
	float widthM;

	float tangentX;
	float tangentY;
	float tangentZ;
	uint32_t covColorFlagsPack; // [0..11] unorm12 coverageAlpha, [12..23] unorm12 hairColorWeight, [24..31] flags
};
static_assert( sizeof( GroomRenderedStrandVertexGpu ) == 32u,
			   "GroomRenderedStrandVertexGpu ABI must be 32 bytes" );
static_assert( alignof( GroomRenderedStrandVertexGpu ) == 16u,
			   "GroomRenderedStrandVertexGpu ABI must be 16-byte aligned" );

// Tapered head / neck / collar / shoulder collision capsule (32 bytes exact, alignas(16)).
struct alignas( 16 ) GroomCollisionCapsuleGpu {
	float p0X;
	float p0Y;
	float p0Z;
	float radius0;

	float p1X;
	float p1Y;
	float p1Z;
	float radius1;
};
static_assert( sizeof( GroomCollisionCapsuleGpu ) == 32u, "GroomCollisionCapsuleGpu ABI must be 32 bytes" );
static_assert( alignof( GroomCollisionCapsuleGpu ) == 16u, "GroomCollisionCapsuleGpu ABI must be 16-byte aligned" );

// 4-Harmonic Fourier Opacity Map (FOM) shadow texel (32 bytes exact, alignas(16)).
struct alignas( 16 ) GroomFomTexelGpu {
	float a0;
	float a1;
	float b1;
	float a2;

	float b2;
	float a3;
	float b3;
	float depthMin;
};
static_assert( sizeof( GroomFomTexelGpu ) == 32u, "GroomFomTexelGpu ABI must be 32 bytes" );
static_assert( alignof( GroomFomTexelGpu ) == 16u, "GroomFomTexelGpu ABI must be 16-byte aligned" );

// Simulation, interpolation & projection uniform block (160 bytes exact, alignas(16)).
struct alignas( 16 ) GroomSimUniforms {
	float dt;
	uint32_t substeps;
	float windGustAmp;
	float windDragCoeff;

	float gravityX;
	float gravityY;
	float gravityZ;
	float velocityDampingPerS;

	float windX;
	float windY;
	float windZ;
	float simTimeSec;

	float wetnessClumpStrength;
	float wetMassMultiplier;
	float stretchCompliance;
	float bendCompliance;

	float selfCollisionRadiusM;
	float selfCollisionStiffness;
	float clumpRadiusM;
	float wetDampingBoost;

	uint32_t guideCount;
	uint32_t renderStrandsPerGuide;
	uint32_t capsuleCount;
	uint32_t flags;

	uint32_t fomWidth;
	uint32_t fomHeight;
	uint32_t voxelGridDim;
	uint32_t maxVertsPerStrand;

	float lightDirX;
	float lightDirY;
	float lightDirZ;
	float groomBoundsRadiusM;

	float groomBoundsCenterX;
	float groomBoundsCenterY;
	float groomBoundsCenterZ;
	float curlAmplitudeM;

	float viewDirX;
	float viewDirY;
	float viewDirZ;
	float frizzAmplitudeM;
};
static_assert( sizeof( GroomSimUniforms ) == 160u, "GroomSimUniforms ABI must be 160 bytes" );
static_assert( alignof( GroomSimUniforms ) == 16u, "GroomSimUniforms ABI must be 16-byte aligned" );

// Rest-pose guide vertex position + twist reference (16 bytes exact, alignas(16)).
struct alignas( 16 ) GroomRestVertexGpu {
	float restPosX;
	float restPosY;
	float restPosZ;
	float restTwistRad;
};
static_assert( sizeof( GroomRestVertexGpu ) == 16u, "GroomRestVertexGpu ABI must be 16 bytes" );
static_assert( alignof( GroomRestVertexGpu ) == 16u, "GroomRestVertexGpu ABI must be 16-byte aligned" );

// Per-clump per-level centroid accumulator for capillary wetness clumping (16 bytes exact, alignas(16)).
struct alignas( 16 ) GroomClumpCentroidGpu {
	float posX;
	float posY;
	float posZ;
	float weightSum;
};
static_assert( sizeof( GroomClumpCentroidGpu ) == 16u, "GroomClumpCentroidGpu ABI must be 16 bytes" );
static_assert( alignof( GroomClumpCentroidGpu ) == 16u, "GroomClumpCentroidGpu ABI must be 16-byte aligned" );

// Voxel density & centroid cell for hair-to-hair self-collision (16 bytes exact, alignas(16)).
struct alignas( 16 ) GroomVoxelCellGpu {
	float sumPosX;
	float sumPosY;
	float sumPosZ;
	float density;
};
static_assert( sizeof( GroomVoxelCellGpu ) == 16u, "GroomVoxelCellGpu ABI must be 16 bytes" );
static_assert( alignof( GroomVoxelCellGpu ) == 16u, "GroomVoxelCellGpu ABI must be 16-byte aligned" );

// Marschner Dual-Scattering, FOM & Interpolation extra tuning parameters (64 bytes exact, alignas(16)).
struct alignas( 16 ) GroomShadingParamsGpu {
	float hairIor;
	float hairRoughness;
	float cuticleShiftRad;
	float glintWeight;

	float fomExtinctionScale;
	float fomOpacityScale;
	float dualScatterForwardGain;
	float dualScatterBackGain;

	float wetRoughnessScale;
	float wetDarkeningScale;
	float curlFrequencyRadPerM;
	float flyawayFraction;

	float twistCompliance;
	float capsuleFriction;
	uint32_t constraintIterations;
	uint32_t clumpCount;
};
static_assert( sizeof( GroomShadingParamsGpu ) == 64u, "GroomShadingParamsGpu ABI must be 64 bytes" );
static_assert( alignof( GroomShadingParamsGpu ) == 16u, "GroomShadingParamsGpu ABI must be 16-byte aligned" );

// Dual-scattering + FOM shaded vertex output (32 bytes exact, alignas(16)).
struct alignas( 16 ) GroomShadedVertexGpu {
	float scatterR;
	float scatterG;
	float scatterB;
	float transmittance;

	float lobeRLum;
	float lobeTTLum;
	float lobeTRTLum;
	float energyBound;
};
static_assert( sizeof( GroomShadedVertexGpu ) == 32u, "GroomShadedVertexGpu ABI must be 32 bytes" );
static_assert( alignof( GroomShadedVertexGpu ) == 16u, "GroomShadedVertexGpu ABI must be 16-byte aligned" );

#ifndef __METAL_VERSION__
static_assert( std::is_trivially_copyable_v<GroomStrandVertexGpu> &&
			   std::is_standard_layout_v<GroomStrandVertexGpu> );
static_assert( std::is_trivially_copyable_v<GroomGuideHeaderGpu> &&
			   std::is_standard_layout_v<GroomGuideHeaderGpu> );
static_assert( std::is_trivially_copyable_v<GroomRenderedStrandVertexGpu> &&
			   std::is_standard_layout_v<GroomRenderedStrandVertexGpu> );
static_assert( std::is_trivially_copyable_v<GroomCollisionCapsuleGpu> &&
			   std::is_standard_layout_v<GroomCollisionCapsuleGpu> );
static_assert( std::is_trivially_copyable_v<GroomFomTexelGpu> && std::is_standard_layout_v<GroomFomTexelGpu> );
static_assert( std::is_trivially_copyable_v<GroomSimUniforms> && std::is_standard_layout_v<GroomSimUniforms> );
static_assert( std::is_trivially_copyable_v<GroomRestVertexGpu> &&
			   std::is_standard_layout_v<GroomRestVertexGpu> );
static_assert( std::is_trivially_copyable_v<GroomClumpCentroidGpu> &&
			   std::is_standard_layout_v<GroomClumpCentroidGpu> );
static_assert( std::is_trivially_copyable_v<GroomVoxelCellGpu> &&
			   std::is_standard_layout_v<GroomVoxelCellGpu> );
static_assert( std::is_trivially_copyable_v<GroomShadingParamsGpu> &&
			   std::is_standard_layout_v<GroomShadingParamsGpu> );
static_assert( std::is_trivially_copyable_v<GroomShadedVertexGpu> &&
			   std::is_standard_layout_v<GroomShadedVertexGpu> );
#endif

// ============================================================================
// Portable Scalar, Vector, Packing & Deterministic Hash Primitives
// ============================================================================

namespace groom_detail {

inline GroomF3 makeF3( float x, float y, float z ) {
#ifdef __METAL_VERSION__
	return float3( x, y, z );
#else
	return simd_make_float3( x, y, z );
#endif
}

inline float gAbs( float x ) {
#ifdef __METAL_VERSION__
	return metal::precise::abs( x );
#else
	return std::fabs( x );
#endif
}

inline float gMin( float a, float b ) {
	return a < b ? a : b;
}

inline float gMax( float a, float b ) {
	return a > b ? a : b;
}

inline float gClamp( float x, float lo, float hi ) {
	return gMin( gMax( x, lo ), hi );
}

inline float gSaturate( float x ) {
	return gClamp( x, 0.0f, 1.0f );
}

inline float gMix( float a, float b, float t ) {
	ORRA_GROOM_NO_FP_CONTRACT
	return a + ( b - a ) * t;
}

inline float gFloor( float x ) {
#ifdef __METAL_VERSION__
	return metal::precise::floor( x );
#else
	return std::floor( x );
#endif
}

inline bool gIsFinite( float x ) {
#ifdef __METAL_VERSION__
	return isfinite( x );
#else
	return std::isfinite( x );
#endif
}

inline float gFiniteOr( float x, float fallback ) {
	return gIsFinite( x ) ? x : fallback;
}

inline float gSqrt( float x ) {
#ifdef __METAL_VERSION__
	return metal::precise::sqrt( x > 0.0f ? x : 0.0f );
#else
	return std::sqrt( x > 0.0f ? x : 0.0f );
#endif
}

inline float gExp( float x ) {
	const float cx = gClamp( x, -80.0f, 80.0f );
#ifdef __METAL_VERSION__
	return metal::precise::exp( cx );
#else
	return std::exp( cx );
#endif
}

// Cancellation-free 1 - exp(-x) using degree-6 Horner polynomial on [0, 0.25] (bit-exact across CPU & Metal 3.1).
inline float gOneMinusExpNeg( float x ) {
	ORRA_GROOM_NO_FP_CONTRACT
	if ( x >= 0.0f && x <= 0.25f ) {
		return x * ( 1.0f - x * ( 0.5f - x * ( ( 1.0f / 6.0f ) -
											   x * ( ( 1.0f / 24.0f ) -
													 x * ( ( 1.0f / 120.0f ) - x * ( 1.0f / 720.0f ) ) ) ) ) );
	}
	return 1.0f - gExp( -x );
}

inline float gLog( float x ) {
	const float sx = gMax( x, 1.0e-20f );
#ifdef __METAL_VERSION__
	return metal::precise::log( sx );
#else
	return std::log( sx );
#endif
}

// Deterministic Cody-Waite quadrant-reduced sin/cos (bit-exact IEEE-754 across ARM64 C++20 & Metal 3.1).
inline float gSinCosCore( float x, bool isCos ) {
	ORRA_GROOM_NO_FP_CONTRACT
	if ( !gIsFinite( x ) ) {
		return isCos ? 1.0f : 0.0f;
	}
	if ( gAbs( x ) > 1.0e4f ) {
#ifdef __METAL_VERSION__
		return isCos ? metal::precise::cos( x ) : metal::precise::sin( x );
#else
		return isCos ? std::cos( x ) : std::sin( x );
#endif
	}
	const float kInvHalfPi = 0.63661977236758134308f;
	const float kC1 = 1.5703125f;
	const float kC2 = 4.837512969970703125e-4f;
	const float kC3 = 7.549789948768648e-8f;
	const float kf = gFloor( x * kInvHalfPi + 0.5f );
	const int32_t k = static_cast<int32_t>( kf );
	const float r = ( ( x - kf * kC1 ) - kf * kC2 ) - kf * kC3;
	const float r2 = r * r;

	const uint32_t q = ( static_cast<uint32_t>( k ) + ( isCos ? 1u : 0u ) ) & 3u;
	float val = 0.0f;
	if ( ( q & 1u ) == 0u ) {
		val = r * ( 1.0f + r2 * ( -1.66666667e-1f +
								  r2 * ( 8.33333333e-3f + r2 * ( -1.98412698e-4f + r2 * 2.75573192e-6f ) ) ) );
	} else {
		val = 1.0f +
			  r2 * ( -0.5f + r2 * ( 4.16666667e-2f + r2 * ( -1.38888889e-3f + r2 * 2.48015873e-5f ) ) );
	}
	return ( ( q & 2u ) != 0u ) ? -val : val;
}

inline float gSin( float x ) {
	return gSinCosCore( x, false );
}

inline float gCos( float x ) {
	return gSinCosCore( x, true );
}

inline float gAsin( float x ) {
	const float cx = gClamp( x, -1.0f, 1.0f );
#ifdef __METAL_VERSION__
	return metal::precise::asin( cx );
#else
	return std::asin( cx );
#endif
}

inline float gAcos( float x ) {
	const float cx = gClamp( x, -1.0f, 1.0f );
#ifdef __METAL_VERSION__
	return metal::precise::acos( cx );
#else
	return std::acos( cx );
#endif
}

inline float gDot( GroomF3 a, GroomF3 b ) {
	ORRA_GROOM_NO_FP_CONTRACT
	return a.x * b.x + a.y * b.y + a.z * b.z;
}

inline GroomF3 gCross( GroomF3 a, GroomF3 b ) {
	ORRA_GROOM_NO_FP_CONTRACT
	return makeF3( a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x );
}

inline float gLenSq( GroomF3 v ) {
	return gDot( v, v );
}

inline float gLen( GroomF3 v ) {
	return gSqrt( gLenSq( v ) );
}

inline GroomF3 gSafeNorm( GroomF3 v, GroomF3 fallback ) {
	ORRA_GROOM_NO_FP_CONTRACT
	const float l2 = gLenSq( v );
	if ( l2 <= 1.0e-12f ) {
		return fallback;
	}
	const float invL = 1.0f / gSqrt( l2 );
	return makeF3( v.x * invL, v.y * invL, v.z * invL );
}

inline GroomF3 gMix3( GroomF3 a, GroomF3 b, float t ) {
	return makeF3( gMix( a.x, b.x, t ), gMix( a.y, b.y, t ), gMix( a.z, b.z, t ) );
}

// Deterministic Duff/Frisvad orthonormal basis around unit vector N.
inline void buildOrthonormalBasis( GroomF3 n, ORRA_GROOM_THREAD GroomF3& tOut, ORRA_GROOM_THREAD GroomF3& bOut ) {
	ORRA_GROOM_NO_FP_CONTRACT
	const float s = ( n.z >= 0.0f ) ? 1.0f : -1.0f;
	const float a = -1.0f / ( s + n.z );
	const float b = n.x * n.y * a;
	tOut = makeF3( 1.0f + s * n.x * n.x * a, s * b, -s * n.x );
	bOut = makeF3( b, s + n.y * n.y * a, -n.y );
}

// Parallel-transport vector v from unit tangent tPrev to unit tangent tCur (minimum-twist Bishop step).
// Smooth C^inf quaternion transport around d = +1 (zero threshold cliff near aligned tangents).
inline GroomF3 rotateVectorBetweenUnitDirs( GroomF3 fromDir, GroomF3 toDir, GroomF3 v ) {
	ORRA_GROOM_NO_FP_CONTRACT
	const float d = gClamp( gDot( fromDir, toDir ), -1.0f, 1.0f );
	if ( d < -0.99999f ) {
		GroomF3 orthoT = makeF3( 1.0f, 0.0f, 0.0f );
		GroomF3 orthoB = makeF3( 0.0f, 1.0f, 0.0f );
		buildOrthonormalBasis( fromDir, orthoT, orthoB );
		const float proj = gDot( v, orthoT );
		return makeF3( 2.0f * proj * orthoT.x - v.x, 2.0f * proj * orthoT.y - v.y, 2.0f * proj * orthoT.z - v.z );
	}
	const GroomF3 axis = gCross( fromDir, toDir );
	const float s = gSqrt( ( 1.0f + d ) * 2.0f );
	const float invS = 1.0f / gMax( s, 1.0e-7f );
	const float qx = axis.x * invS;
	const float qy = axis.y * invS;
	const float qz = axis.z * invS;
	const float qw = 0.5f * s;

	const GroomF3 qv = makeF3( qx, qy, qz );
	const GroomF3 t = gCross( qv, v );
	const GroomF3 t2 = makeF3( 2.0f * t.x, 2.0f * t.y, 2.0f * t.z );
	const GroomF3 qt = gCross( qv, t2 );
	return makeF3( v.x + qw * t2.x + qt.x, v.y + qw * t2.y + qt.y, v.z + qw * t2.z + qt.z );
}

// Deterministic PCG/Wang hash identical on C++20 and Metal 3.1.
inline uint32_t hashU32( uint32_t x ) {
	x = ( x ^ 61u ) ^ ( x >> 16u );
	x = x + ( x << 3u );
	x = x ^ ( x >> 4u );
	x = x * 0x27d4eb2du;
	x = x ^ ( x >> 15u );
	return x;
}

inline float hashFloat01( uint32_t a, uint32_t b ) {
	const uint32_t h = hashU32( a * 0x9e3779b1u ^ hashU32( b + 0x85ebca77u ) );
	return static_cast<float>( h & 0x00FFFFFFu ) * ( 1.0f / 16777216.0f );
}

// Bit-exact IEEE-754 binary32 <-> binary16 conversion matching Metal half.
inline uint16_t f32ToHalfBits( float x ) {
	const float safe = gFiniteOr( x, 0.0f );
#ifdef __METAL_VERSION__
	return as_type<uint16_t>( half( gClamp( safe, -65504.0f, 65504.0f ) ) );
#else
	uint32_t bits = 0u;
	const float clamped = gClamp( safe, -65504.0f, 65504.0f );
	std::memcpy( &bits, &clamped, sizeof( bits ) );
	const uint32_t sign = ( bits >> 16u ) & 0x8000u;
	const int32_t exp = static_cast<int32_t>( ( bits >> 23u ) & 0xFFu ) - 127 + 15;
	const uint32_t mant = bits & 0x007FFFFFu;
	if ( exp <= 0 ) {
		if ( exp < -10 ) {
			return static_cast<uint16_t>( sign );
		}
		const uint32_t fullMant = 0x00800000u | mant;
		const uint32_t shift = static_cast<uint32_t>( 14 - exp );
		const uint32_t roundBias = ( ( 1u << ( shift - 1u ) ) - 1u ) + ( ( fullMant >> shift ) & 1u );
		return static_cast<uint16_t>( sign | ( ( fullMant + roundBias ) >> shift ) );
	}
	if ( exp >= 31 ) {
		return static_cast<uint16_t>( sign | 0x7BFFu );
	}
	const uint32_t roundBias = 0x00000FFFu + ( ( mant >> 13u ) & 1u );
	const uint32_t rounded = ( static_cast<uint32_t>( exp ) << 10u ) + ( ( mant + roundBias ) >> 13u );
	if ( rounded >= 0x7C00u ) {
		return static_cast<uint16_t>( sign | 0x7BFFu );
	}
	return static_cast<uint16_t>( sign | rounded );
#endif
}

inline float halfBitsToF32( uint16_t h ) {
#ifdef __METAL_VERSION__
	return float( as_type<half>( h ) );
#else
	const uint32_t sign = static_cast<uint32_t>( h & 0x8000u ) << 16u;
	const uint32_t exp = ( h >> 10u ) & 0x1Fu;
	const uint32_t mant = h & 0x03FFu;
	uint32_t bits = 0u;
	if ( exp == 0u ) {
		if ( mant == 0u ) {
			bits = sign;
		} else {
			uint32_t m = mant;
			int32_t e = -14;
			while ( ( m & 0x0400u ) == 0u ) {
				m <<= 1u;
				--e;
			}
			m &= 0x03FFu;
			bits = sign | ( static_cast<uint32_t>( e + 127 ) << 23u ) | ( m << 13u );
		}
	} else if ( exp == 31u ) {
		bits = sign | 0x7F800000u | ( mant << 13u );
	} else {
		bits = sign | ( ( exp + 112u ) << 23u ) | ( mant << 13u );
	}
	float out = 0.0f;
	std::memcpy( &out, &bits, sizeof( out ) );
	return out;
#endif
}

inline uint32_t packUnormN( float v01, uint32_t bits ) {
	const uint32_t maxInt = ( 1u << bits ) - 1u;
	const float scaled = gSaturate( gFiniteOr( v01, 0.0f ) ) * static_cast<float>( maxInt );
	return static_cast<uint32_t>( gFloor( scaled + 0.5f ) );
}

inline float unpackUnormN( uint32_t raw, uint32_t bits ) {
	const uint32_t maxInt = ( 1u << bits ) - 1u;
	return static_cast<float>( raw & maxInt ) / static_cast<float>( maxInt );
}

// Exact unpolarized dielectric Fresnel reflectance R_F(cosThetaI, n1, n2).
inline float fresnelDielectric( float cosThetaI, float etaI, float etaT ) {
	const float ci = gClamp( cosThetaI, 0.0f, 1.0f );
	const float sin2I = gMax( 0.0f, 1.0f - ci * ci );
	const float ratio = etaI / gMax( etaT, 1.0e-4f );
	const float sin2T = ratio * ratio * sin2I;
	if ( sin2T >= 1.0f ) {
		return 1.0f;
	}
	const float ct = gSqrt( gMax( 0.0f, 1.0f - sin2T ) );
	const float rs = ( etaI * ci - etaT * ct ) / gMax( etaI * ci + etaT * ct, 1.0e-7f );
	const float rp = ( etaT * ci - etaI * ct ) / gMax( etaT * ci + etaI * ct, 1.0e-7f );
	return gSaturate( 0.5f * ( rs * rs + rp * rp ) );
}

inline float logisticCdf( float x, float s ) {
	return 1.0f / ( 1.0f + gExp( gClamp( -x / gMax( s, 1.0e-4f ), -40.0f, 40.0f ) ) );
}

inline float logisticPdf( float x, float s ) {
	const float ax = gAbs( x );
	const float e = gExp( gClamp( -ax / gMax( s, 1.0e-4f ), -40.0f, 0.0f ) );
	const float d = 1.0f + e;
	return e / gMax( s * d * d, 1.0e-7f );
}

inline float trimmedLogisticPdf( float x, float s, float a, float b ) {
	const float norm = gMax( logisticCdf( b, s ) - logisticCdf( a, s ), 1.0e-5f );
	return logisticPdf( x, s ) / norm;
}

inline float groomLuminance( GroomF3 c ) {
	return 0.2126f * c.x + 0.7152f * c.y + 0.0722f * c.z;
}

inline GroomF3 groomSampleBarycentricGuidePos( uint32_t base0, uint32_t base1, uint32_t base2, float w0, float w1,
											   float w2, uint32_t k,
											   ORRA_GROOM_DEVICE const GroomStrandVertexGpu* guideVerts ) {
	ORRA_GROOM_NO_FP_CONTRACT
	const GroomStrandVertexGpu v0 = guideVerts[base0 + k];
	const GroomStrandVertexGpu v1 = guideVerts[base1 + k];
	const GroomStrandVertexGpu v2 = guideVerts[base2 + k];
	return groom_detail::makeF3( w0 * v0.posX + w1 * v1.posX + w2 * v2.posX,
								 w0 * v0.posY + w1 * v1.posY + w2 * v2.posY,
								 w0 * v0.posZ + w1 * v1.posZ + w2 * v2.posZ );
}

} // namespace groom_detail

// ============================================================================
// Portable POD Field Accessors & Factories (Bit-Identical CPU & Metal 3.1)
// ============================================================================

inline GroomF3 groomVertexPos( GroomStrandVertexGpu v ) {
	return groom_detail::makeF3( v.posX, v.posY, v.posZ );
}

inline GroomF3 groomVertexPrevPos( GroomStrandVertexGpu v ) {
	return groom_detail::makeF3( v.prevPosX, v.prevPosY, v.prevPosZ );
}

inline GroomF3 groomVertexVel( GroomStrandVertexGpu v ) {
	return groom_detail::makeF3( v.velX, v.velY, v.velZ );
}

inline float groomVertexInvMass( GroomStrandVertexGpu v ) {
	return groom_detail::halfBitsToF32( static_cast<uint16_t>( v.invMassRestLenPack & 0xFFFFu ) );
}

inline float groomVertexRestLength( GroomStrandVertexGpu v ) {
	return groom_detail::halfBitsToF32( static_cast<uint16_t>( ( v.invMassRestLenPack >> 16u ) & 0xFFFFu ) );
}

inline float groomVertexTwistAngle( GroomStrandVertexGpu v ) {
	return groom_detail::halfBitsToF32( static_cast<uint16_t>( v.twistWetPack & 0xFFFFu ) );
}

inline float groomVertexWetness( GroomStrandVertexGpu v ) {
	return groom_detail::unpackUnormN( ( v.twistWetPack >> 16u ) & 0xFFFFu, 16u );
}

inline uint32_t groomVertexStrandId( GroomStrandVertexGpu v ) {
	return v.strandVertPack & 0xFFFFFu;
}

inline uint32_t groomVertexIndex( GroomStrandVertexGpu v ) {
	return ( v.strandVertPack >> 20u ) & 0xFFFu;
}

inline uint32_t packGroomInvMassRestLen( float invMass, float restLength ) {
	const uint32_t lo = static_cast<uint32_t>( groom_detail::f32ToHalfBits( groom_detail::gMax( invMass, 0.0f ) ) );
	const uint32_t hi =
		static_cast<uint32_t>( groom_detail::f32ToHalfBits( groom_detail::gMax( restLength, 0.0f ) ) );
	return lo | ( hi << 16u );
}

inline uint32_t packGroomTwistWet( float twistAngle, float wetness01 ) {
	const uint32_t lo = static_cast<uint32_t>( groom_detail::f32ToHalfBits( twistAngle ) );
	const uint32_t hi = groom_detail::packUnormN( wetness01, 16u );
	return lo | ( hi << 16u );
}

inline uint32_t packGroomStrandVert( uint32_t strandId, uint32_t vertexIndex ) {
	return ( strandId & 0xFFFFFu ) | ( ( vertexIndex & 0xFFFu ) << 20u );
}

inline GroomStrandVertexGpu makeGroomStrandVertex( GroomF3 pos, GroomF3 prevPos, GroomF3 vel, float invMass,
												   float restLength, float twistAngle, float wetness01,
												   uint32_t strandId, uint32_t vertexIndex ) {
	GroomStrandVertexGpu v;
	v.posX = pos.x;
	v.posY = pos.y;
	v.posZ = pos.z;
	v.invMassRestLenPack = packGroomInvMassRestLen( invMass, restLength );
	v.prevPosX = prevPos.x;
	v.prevPosY = prevPos.y;
	v.prevPosZ = prevPos.z;
	v.twistWetPack = packGroomTwistWet( twistAngle, wetness01 );
	v.velX = vel.x;
	v.velY = vel.y;
	v.velZ = vel.z;
	v.strandVertPack = packGroomStrandVert( strandId, vertexIndex );
	return v;
}

inline uint32_t packGroomRenderCovColorFlags( float coverageAlpha, float hairColorWeight, uint32_t flags ) {
	const uint32_t cov12 = groom_detail::packUnormN( coverageAlpha, 12u );
	const uint32_t col12 = groom_detail::packUnormN( hairColorWeight, 12u );
	return ( cov12 & 0xFFFu ) | ( ( col12 & 0xFFFu ) << 12u ) | ( ( flags & 0xFFu ) << 24u );
}

inline float groomRenderCoverageAlpha( GroomRenderedStrandVertexGpu v ) {
	return groom_detail::unpackUnormN( v.covColorFlagsPack & 0xFFFu, 12u );
}

inline float groomRenderHairColorWeight( GroomRenderedStrandVertexGpu v ) {
	return groom_detail::unpackUnormN( ( v.covColorFlagsPack >> 12u ) & 0xFFFu, 12u );
}

inline uint32_t groomRenderFlags( GroomRenderedStrandVertexGpu v ) {
	return ( v.covColorFlagsPack >> 24u ) & 0xFFu;
}

inline GroomF3 groomRenderWorldPos( GroomRenderedStrandVertexGpu v ) {
	return groom_detail::makeF3( v.worldPosX, v.worldPosY, v.worldPosZ );
}

inline GroomF3 groomRenderTangent( GroomRenderedStrandVertexGpu v ) {
	return groom_detail::makeF3( v.tangentX, v.tangentY, v.tangentZ );
}

inline GroomFomTexelGpu makeEmptyFomTexel() {
	GroomFomTexelGpu t;
	t.a0 = 0.0f;
	t.a1 = 0.0f;
	t.b1 = 0.0f;
	t.a2 = 0.0f;
	t.b2 = 0.0f;
	t.a3 = 0.0f;
	t.b3 = 0.0f;
	t.depthMin = kGroomFomEmptyDepthSentinel;
	return t;
}

inline GroomCollisionCapsuleGpu makeGroomCapsule( GroomF3 p0, float radius0, GroomF3 p1, float radius1 ) {
	GroomCollisionCapsuleGpu c;
	c.p0X = p0.x;
	c.p0Y = p0.y;
	c.p0Z = p0.z;
	c.radius0 = radius0;
	c.p1X = p1.x;
	c.p1Y = p1.y;
	c.p1Z = p1.z;
	c.radius1 = radius1;
	return c;
}

// ============================================================================
// Portable Physics: Capsule SDF, Voxel Self-Collision, XPBD + Wetness Clumping
// ============================================================================

// Exact signed distance from point p to tapered swept-capsule / round cone (negative = inside).
// Accounts for exact frustum cone slope sin(alpha) = (r0 - r1) / h and picks an axis-perpendicular
// fallback normal for centerline contacts (never parallel to vertical capsule axes!).
inline float groomCapsuleSignedDistance( GroomF3 p, GroomCollisionCapsuleGpu cap,
										 ORRA_GROOM_THREAD GroomF3& outNormal,
										 ORRA_GROOM_THREAD GroomF3& outSurfacePoint ) {
	ORRA_GROOM_NO_FP_CONTRACT
	using namespace groom_detail;
	const GroomF3 p0 = makeF3( cap.p0X, cap.p0Y, cap.p0Z );
	const GroomF3 p1 = makeF3( cap.p1X, cap.p1Y, cap.p1Z );
	const float r0 = gMax( cap.radius0, 0.0f );
	const float r1 = gMax( cap.radius1, 0.0f );
	const GroomF3 ab = makeF3( p1.x - p0.x, p1.y - p0.y, p1.z - p0.z );
	const float h = gLen( ab );

	// Degenerate sphere cases: zero-length segment or one end sphere fully encloses the other.
	if ( h <= 1.0e-6f || ( r0 - r1 ) >= h ) {
		const float rad = ( h <= 1.0e-6f ) ? gMax( r0, r1 ) : r0;
		const GroomF3 diff = makeF3( p.x - p0.x, p.y - p0.y, p.z - p0.z );
		const float dist = gLen( diff );
		outNormal = gSafeNorm( diff, makeF3( 1.0f, 0.0f, 0.0f ) );
		outSurfacePoint = makeF3( p0.x + outNormal.x * rad, p0.y + outNormal.y * rad, p0.z + outNormal.z * rad );
		return dist - rad;
	}
	if ( ( r1 - r0 ) >= h ) {
		const GroomF3 diff = makeF3( p.x - p1.x, p.y - p1.y, p.z - p1.z );
		const float dist = gLen( diff );
		outNormal = gSafeNorm( diff, makeF3( 1.0f, 0.0f, 0.0f ) );
		outSurfacePoint = makeF3( p1.x + outNormal.x * r1, p1.y + outNormal.y * r1, p1.z + outNormal.z * r1 );
		return dist - r1;
	}

	const float invH = 1.0f / h;
	const GroomF3 axis = makeF3( ab.x * invH, ab.y * invH, ab.z * invH );
	const float b = ( r0 - r1 ) * invH;						 // sin(alpha) in (-1, 1)
	const float a = gSqrt( gMax( 0.0f, 1.0f - b * b ) );	 // cos(alpha) > 0

	const GroomF3 v = makeF3( p.x - p0.x, p.y - p0.y, p.z - p0.z );
	const float y = gDot( v, axis );
	const GroomF3 vPerp = makeF3( v.x - axis.x * y, v.y - axis.y * y, v.z - axis.z * y );
	const float x = gLen( vPerp );

	GroomF3 rHat = makeF3( 1.0f, 0.0f, 0.0f );
	if ( x > 1.0e-7f ) {
		const float invX = 1.0f / x;
		rHat = makeF3( vPerp.x * invX, vPerp.y * invX, vPerp.z * invX );
	} else {
		// Centerline contact: choose strictly axis-perpendicular unit direction via orthonormal basis.
		GroomF3 orthoT = makeF3( 1.0f, 0.0f, 0.0f );
		GroomF3 orthoB = makeF3( 0.0f, 1.0f, 0.0f );
		buildOrthonormalBasis( axis, orthoT, orthoB );
		rHat = orthoT;
	}

	const float k = -b * x + a * y;
	float sd = 0.0f;
	if ( k < 0.0f ) {
		// Lower spherical cap around p0.
		const float dist = gSqrt( x * x + y * y );
		outNormal = gSafeNorm( v, makeF3( -axis.x, -axis.y, -axis.z ) );
		sd = dist - r0;
	} else if ( k > a * h ) {
		// Upper spherical cap around p1.
		const GroomF3 v1 = makeF3( p.x - p1.x, p.y - p1.y, p.z - p1.z );
		const float dist = gLen( v1 );
		outNormal = gSafeNorm( v1, axis );
		sd = dist - r1;
	} else {
		// Tapered lateral frustum cone wall (exact Euclidean distance & tilted surface normal).
		sd = x * a + y * b - r0;
		outNormal = makeF3( rHat.x * a + axis.x * b, rHat.y * a + axis.y * b, rHat.z * a + axis.z * b );
	}

	outSurfacePoint = makeF3( p.x - outNormal.x * sd, p.y - outNormal.y * sd, p.z - outNormal.z * sd );
	return sd;
}

// Map world position into voxel self-collision grid index [0, voxelDim - 1]^3.
inline bool groomWorldToVoxelCoord( GroomF3 worldPos, GroomF3 boundsCenter, float boundsRadiusM,
									uint32_t voxelDim, ORRA_GROOM_THREAD uint32_t& vx,
									ORRA_GROOM_THREAD uint32_t& vy, ORRA_GROOM_THREAD uint32_t& vz ) {
	ORRA_GROOM_NO_FP_CONTRACT
	using namespace groom_detail;
	if ( voxelDim == 0u || boundsRadiusM <= 1.0e-5f ) {
		vx = 0u;
		vy = 0u;
		vz = 0u;
		return false;
	}
	const float invSpan = 0.5f / boundsRadiusM;
	const float u = ( worldPos.x - boundsCenter.x ) * invSpan + 0.5f;
	const float v = ( worldPos.y - boundsCenter.y ) * invSpan + 0.5f;
	const float w = ( worldPos.z - boundsCenter.z ) * invSpan + 0.5f;
	if ( u < 0.0f || u >= 1.0f || v < 0.0f || v >= 1.0f || w < 0.0f || w >= 1.0f ) {
		vx = 0u;
		vy = 0u;
		vz = 0u;
		return false;
	}
	const float dimF = static_cast<float>( voxelDim );
	const uint32_t maxIdx = voxelDim - 1u;
	vx = static_cast<uint32_t>( gClamp( gFloor( u * dimF ), 0.0f, static_cast<float>( maxIdx ) ) );
	vy = static_cast<uint32_t>( gClamp( gFloor( v * dimF ), 0.0f, static_cast<float>( maxIdx ) ) );
	vz = static_cast<uint32_t>( gClamp( gFloor( w * dimF ), 0.0f, static_cast<float>( maxIdx ) ) );
	return true;
}

inline uint32_t groomVoxelLinearIdx( uint32_t vx, uint32_t vy, uint32_t vz, uint32_t dim ) {
	return ( vz * dim + vy ) * dim + vx;
}

// Fixed-point quantization helpers for bit-exact commutative clump & voxel reduction across CPU & Metal 3.1.
// Bounds-normalized offset in [-2, +2] scaled by 2^17 (131,072) gives <= 3.4 um precision at 0.45 m radius
// and remains int32 overflow-free up to 8,191 vertices in a single clump slot or voxel cell.
inline int32_t groomQuantizeCoordOffset( float pos, float center, float invRadius ) {
	ORRA_GROOM_NO_FP_CONTRACT
	using namespace groom_detail;
	const float norm = gClamp( ( pos - center ) * invRadius, -2.0f, 2.0f );
	return static_cast<int32_t>( gFloor( norm * kGroomFixedAccumScale + 0.5f ) );
}

inline GroomClumpCentroidGpu groomDequantizeClumpCentroid( int32_t sumQx, int32_t sumQy, int32_t sumQz,
														   int32_t count, GroomSimUniforms u ) {
	ORRA_GROOM_NO_FP_CONTRACT
	GroomClumpCentroidGpu out;
	if ( count <= 0 ) {
		out.posX = 0.0f;
		out.posY = 0.0f;
		out.posZ = 0.0f;
		out.weightSum = 0.0f;
		return out;
	}
	const float countF = static_cast<float>( count );
	const float rad = groom_detail::gMax( u.groomBoundsRadiusM, 1.0e-5f );
	const float scale = ( kGroomInvFixedAccumScale / countF ) * rad;
	out.posX = u.groomBoundsCenterX + static_cast<float>( sumQx ) * scale;
	out.posY = u.groomBoundsCenterY + static_cast<float>( sumQy ) * scale;
	out.posZ = u.groomBoundsCenterZ + static_cast<float>( sumQz ) * scale;
	out.weightSum = countF;
	return out;
}

inline GroomVoxelCellGpu groomDequantizeVoxelCell( int32_t sumQx, int32_t sumQy, int32_t sumQz, int32_t count,
												   GroomSimUniforms u ) {
	ORRA_GROOM_NO_FP_CONTRACT
	GroomVoxelCellGpu out;
	if ( count <= 0 ) {
		out.sumPosX = 0.0f;
		out.sumPosY = 0.0f;
		out.sumPosZ = 0.0f;
		out.density = 0.0f;
		return out;
	}
	const float countF = static_cast<float>( count );
	const float rad = groom_detail::gMax( u.groomBoundsRadiusM, 1.0e-5f );
	const float scale = kGroomInvFixedAccumScale * rad;
	out.sumPosX = countF * u.groomBoundsCenterX + static_cast<float>( sumQx ) * scale;
	out.sumPosY = countF * u.groomBoundsCenterY + static_cast<float>( sumQy ) * scale;
	out.sumPosZ = countF * u.groomBoundsCenterZ + static_cast<float>( sumQz ) * scale;
	out.density = countF;
	return out;
}

// Compute voxel-density hair-to-hair self-collision repulsion displacement for one strand vertex.
// Subtracts the vertex's own contribution strictly from the cell where `scatteredPos` (substep start) was
// accumulated, avoiding false self-repulsion when a vertex crosses a voxel face during prediction/clumping.
// Evaluates the full 3x3x3 voxel neighborhood so vertices straddling voxel boundaries repel seamlessly.
inline GroomF3 groomEvalVoxelSelfCollisionPushAt( GroomF3 pos, GroomF3 scatteredPos, float wetness01,
												  GroomSimUniforms u,
												  ORRA_GROOM_DEVICE const GroomVoxelCellGpu* voxelGrid ) {
	ORRA_GROOM_NO_FP_CONTRACT
	using namespace groom_detail;
	if ( ( u.flags & kGroomFlagSelfCollision ) == 0u || u.voxelGridDim < 2u ||
		 u.selfCollisionStiffness <= 0.0f || u.selfCollisionRadiusM <= 0.0f ) {
		return makeF3( 0.0f, 0.0f, 0.0f );
	}
	uint32_t vx = 0u;
	uint32_t vy = 0u;
	uint32_t vz = 0u;
	const GroomF3 center = makeF3( u.groomBoundsCenterX, u.groomBoundsCenterY, u.groomBoundsCenterZ );
	if ( !groomWorldToVoxelCoord( pos, center, u.groomBoundsRadiusM, u.voxelGridDim, vx, vy, vz ) ) {
		return makeF3( 0.0f, 0.0f, 0.0f );
	}
	uint32_t svx = 0u;
	uint32_t svy = 0u;
	uint32_t svz = 0u;
	const bool hasScatteredCell =
		groomWorldToVoxelCoord( scatteredPos, center, u.groomBoundsRadiusM, u.voxelGridDim, svx, svy, svz );

	const uint32_t dim = u.voxelGridDim;
	const uint32_t xLo = vx > 0u ? ( vx - 1u ) : 0u;
	const uint32_t xHi = ( vx + 1u < dim ) ? ( vx + 1u ) : ( dim - 1u );
	const uint32_t yLo = vy > 0u ? ( vy - 1u ) : 0u;
	const uint32_t yHi = ( vy + 1u < dim ) ? ( vy + 1u ) : ( dim - 1u );
	const uint32_t zLo = vz > 0u ? ( vz - 1u ) : 0u;
	const uint32_t zHi = ( vz + 1u < dim ) ? ( vz + 1u ) : ( dim - 1u );

	// Wet capillary films suppress dry hair-to-hair static puff repulsion.
	const float dryWeight = 1.0f - 0.75f * gSaturate( wetness01 );
	GroomF3 pushSum = makeF3( 0.0f, 0.0f, 0.0f );
	float pushWeightSum = 0.0f;
	float ownOverlap = 0.0f;

	for ( uint32_t nz = zLo; nz <= zHi; ++nz ) {
		for ( uint32_t ny = yLo; ny <= yHi; ++ny ) {
			for ( uint32_t nx = xLo; nx <= xHi; ++nx ) {
				const GroomVoxelCellGpu c = voxelGrid[groomVoxelLinearIdx( nx, ny, nz, dim )];
				const bool isScatteredCell = hasScatteredCell && ( nx == svx && ny == svy && nz == svz );
				const float otherCount = isScatteredCell ? ( c.density - 1.0f ) : c.density;
				if ( otherCount <= 1.0e-3f ) {
					continue;
				}
				const float invCount = 1.0f / otherCount;
				const float avgX = ( isScatteredCell ? ( c.sumPosX - scatteredPos.x ) : c.sumPosX ) * invCount;
				const float avgY = ( isScatteredCell ? ( c.sumPosY - scatteredPos.y ) : c.sumPosY ) * invCount;
				const float avgZ = ( isScatteredCell ? ( c.sumPosZ - scatteredPos.z ) : c.sumPosZ ) * invCount;
				const GroomF3 diff = makeF3( pos.x - avgX, pos.y - avgY, pos.z - avgZ );
				const float dist = gLen( diff );
				if ( dist < u.selfCollisionRadiusM ) {
					if ( isScatteredCell ) {
						ownOverlap = gMax( 0.0f, 1.0f - dist / u.selfCollisionRadiusM );
					}
					if ( dist > 1.0e-6f ) {
						const float mag = ( u.selfCollisionRadiusM - dist ) * u.selfCollisionStiffness * dryWeight;
						const float scale = ( mag / dist ) * otherCount;
						pushSum = makeF3( pushSum.x + diff.x * scale, pushSum.y + diff.y * scale,
										  pushSum.z + diff.z * scale );
						pushWeightSum += otherCount;
					}
				}
			}
		}
	}

	GroomF3 push = makeF3( 0.0f, 0.0f, 0.0f );
	if ( pushWeightSum > 1.0e-5f ) {
		const float invW = 1.0f / pushWeightSum;
		push = makeF3( pushSum.x * invW, pushSum.y * invW, pushSum.z * invW );
	}

	// Smoothly ramp negative density gradient only when co-located vertices overlap within selfCollisionRadiusM.
	if ( ownOverlap > 1.0e-4f ) {
		const float gx = voxelGrid[groomVoxelLinearIdx( xHi, vy, vz, dim )].density -
						 voxelGrid[groomVoxelLinearIdx( xLo, vy, vz, dim )].density;
		const float gy = voxelGrid[groomVoxelLinearIdx( vx, yHi, vz, dim )].density -
						 voxelGrid[groomVoxelLinearIdx( vx, yLo, vz, dim )].density;
		const float gz = voxelGrid[groomVoxelLinearIdx( vx, vy, zHi, dim )].density -
						 voxelGrid[groomVoxelLinearIdx( vx, vy, zLo, dim )].density;
		const GroomF3 negGrad = makeF3( -gx, -gy, -gz );
		const float gNorm = gLen( negGrad );
		if ( gNorm > 1.0e-5f ) {
			const float gradMag = 0.15f * u.selfCollisionRadiusM * ownOverlap * u.selfCollisionStiffness * dryWeight;
			const float s = gradMag / gNorm;
			push = makeF3( push.x + negGrad.x * s, push.y + negGrad.y * s, push.z + negGrad.z * s );
		}
	}
	return push;
}

inline GroomF3 groomEvalVoxelSelfCollisionPush( GroomF3 pos, float wetness01, GroomSimUniforms u,
												ORRA_GROOM_DEVICE const GroomVoxelCellGpu* voxelGrid ) {
	return groomEvalVoxelSelfCollisionPushAt( pos, pos, wetness01, u, voxelGrid );
}

// Single substep of Cosserat/XPBD guide strand physics + wetness clumping + self-collision + capsule collision.
// Executed identically by C++20 reference and Metal 3.1 compute kernel `groomStepGuidePhysics` (1 thread = 1 guide).
inline void groomStepSingleGuideStrand( uint32_t guideIdx, GroomSimUniforms u, GroomShadingParamsGpu sp,
										ORRA_GROOM_DEVICE GroomStrandVertexGpu* vertices,
										ORRA_GROOM_DEVICE const GroomRestVertexGpu* restVertices,
										ORRA_GROOM_DEVICE const GroomGuideHeaderGpu* headers,
										ORRA_GROOM_DEVICE const GroomCollisionCapsuleGpu* capsules,
										ORRA_GROOM_DEVICE const GroomClumpCentroidGpu* clumpCentroids,
										ORRA_GROOM_DEVICE const GroomVoxelCellGpu* voxelGrid ) {
	ORRA_GROOM_NO_FP_CONTRACT
	using namespace groom_detail;
	if ( guideIdx >= u.guideCount ) {
		return;
	}
	const GroomGuideHeaderGpu hdr = headers[guideIdx];
	const uint32_t vc = hdr.vertexCount;
	if ( vc < 2u ) {
		return;
	}
	const uint32_t base = hdr.firstVertex;
	const float subDt = u.dt;
	if ( subDt <= 0.0f ) {
		return;
	}
	const float subDt2 = subDt * subDt;
	const float invSubDt = 1.0f / subDt;
	const float alphaStretch = u.stretchCompliance / gMax( subDt2, 1.0e-12f );
	const float alphaBend = u.bendCompliance / gMax( subDt2, 1.0e-12f );
	const float alphaTwist = sp.twistCompliance / gMax( subDt2, 1.0e-12f );
	const GroomF3 gravity = makeF3( u.gravityX, u.gravityY, u.gravityZ );
	const GroomF3 windBase = makeF3( u.windX, u.windY, u.windZ );
	const float invSegCount = 1.0f / static_cast<float>( vc - 1u );

	// 1. Symplectic Euler prediction with wetness mass scaling, exponential drag & wind gusts.
	for ( uint32_t k = 1u; k < vc; ++k ) {
		GroomStrandVertexGpu v = vertices[base + k];
		const float invMass = groomVertexInvMass( v );
		if ( invMass <= 0.0f ) {
			v.prevPosX = v.posX;
			v.prevPosY = v.posY;
			v.prevPosZ = v.posZ;
			v.velX = 0.0f;
			v.velY = 0.0f;
			v.velZ = 0.0f;
			vertices[base + k] = v;
			continue;
		}
		const float wet = groomVertexWetness( v );
		const float massScale = 1.0f + u.wetMassMultiplier * wet;
		const float dampFactor = 1.0f - gOneMinusExpNeg( ( u.velocityDampingPerS + u.wetDampingBoost * wet ) * subDt );

		// Deterministic spatially varying aerodynamic wind gust.
		const float gustPhase =
			u.simTimeSec * 4.7f + static_cast<float>( guideIdx ) * 0.37f + static_cast<float>( k ) * 0.51f;
		const float gustMul = 1.0f + u.windGustAmp * gSin( gustPhase );
		const GroomF3 windLocal = makeF3( windBase.x * gustMul, windBase.y * gustMul, windBase.z * gustMul );

		GroomF3 vel = groomVertexVel( v );
		vel = makeF3( vel.x * dampFactor + gravity.x * subDt, vel.y * dampFactor + gravity.y * subDt,
					  vel.z * dampFactor + gravity.z * subDt );

		const float dragAlpha = gOneMinusExpNeg( ( u.windDragCoeff / massScale ) * subDt );
		vel = makeF3( vel.x + ( windLocal.x - vel.x ) * dragAlpha,
					  vel.y + ( windLocal.y - vel.y ) * dragAlpha,
					  vel.z + ( windLocal.z - vel.z ) * dragAlpha );

		v.prevPosX = v.posX;
		v.prevPosY = v.posY;
		v.prevPosZ = v.posZ;
		v.posX += vel.x * subDt;
		v.posY += vel.y * subDt;
		v.posZ += vel.z * subDt;
		v.velX = vel.x;
		v.velY = vel.y;
		v.velZ = vel.z;
		vertices[base + k] = v;
	}

	// 2. Wetness capillary surface-tension clumping attraction toward clump centroid.
	if ( ( u.flags & kGroomFlagWetnessClumping ) != 0u && u.wetnessClumpStrength > 0.0f &&
		 hdr.clumpId < sp.clumpCount ) {
		for ( uint32_t k = 1u; k < vc; ++k ) {
			GroomStrandVertexGpu v = vertices[base + k];
			const float invMass = groomVertexInvMass( v );
			const float wet = groomVertexWetness( v );
			if ( invMass <= 0.0f || wet <= 1.0e-4f || k >= u.maxVertsPerStrand ) {
				continue;
			}
			const uint32_t cIdx = hdr.clumpId * u.maxVertsPerStrand + k;
			const GroomClumpCentroidGpu c = clumpCentroids[cIdx];
			if ( c.weightSum <= 1.0e-5f ) {
				continue;
			}
			const float sTip = static_cast<float>( k ) * invSegCount;
			const float pullRate = wet * u.wetnessClumpStrength * ( 0.25f + 0.75f * sTip );
			const float alphaClump = gOneMinusExpNeg( pullRate * subDt );
			v.posX += ( c.posX - v.posX ) * alphaClump;
			v.posY += ( c.posY - v.posY ) * alphaClump;
			v.posZ += ( c.posZ - v.posZ ) * alphaClump;
			vertices[base + k] = v;
		}
	}

	// 3. Voxel density hair-to-hair self-collision repulsion (scaled per substep, applied before bend smoothing).
	if ( ( u.flags & kGroomFlagSelfCollision ) != 0u && u.voxelGridDim >= 2u ) {
		const float subStepScale = 1.0f / static_cast<float>( u.substeps > 0u ? u.substeps : 1u );
		for ( uint32_t k = 1u; k < vc; ++k ) {
			GroomStrandVertexGpu v = vertices[base + k];
			if ( groomVertexInvMass( v ) <= 0.0f ) {
				continue;
			}
			const GroomF3 push = groomEvalVoxelSelfCollisionPushAt(
				groomVertexPos( v ), groomVertexPrevPos( v ), groomVertexWetness( v ), u, voxelGrid );
			v.posX += push.x * subStepScale;
			v.posY += push.y * subStepScale;
			v.posZ += push.z * subStepScale;
			vertices[base + k] = v;
		}
	}

	// 4. Cosserat bend & twist elastic restoring pass (wet massScale reduces wEff -> wet hair hangs heavier!).
	for ( uint32_t k = 1u; k < vc; ++k ) {
		GroomStrandVertexGpu v = vertices[base + k];
		const float invMass = groomVertexInvMass( v );
		if ( invMass <= 0.0f ) {
			continue;
		}
		const float wet = groomVertexWetness( v );
		const float massScale = 1.0f + u.wetMassMultiplier * wet;
		const float wEff = invMass / massScale;

		const GroomF3 pPrev = groomVertexPos( vertices[base + k - 1u] );
		const GroomRestVertexGpu rPrev = restVertices[base + k - 1u];
		const GroomRestVertexGpu rCur = restVertices[base + k];
		const GroomF3 restSeg =
			makeF3( rCur.restPosX - rPrev.restPosX, rCur.restPosY - rPrev.restPosY, rCur.restPosZ - rPrev.restPosZ );

		GroomF3 desiredSeg = restSeg;
		if ( k >= 2u ) {
			const GroomF3 pPrev2 = groomVertexPos( vertices[base + k - 2u] );
			const GroomRestVertexGpu rPrev2 = restVertices[base + k - 2u];
			const GroomF3 restParentDir =
				gSafeNorm( makeF3( rPrev.restPosX - rPrev2.restPosX, rPrev.restPosY - rPrev2.restPosY,
								   rPrev.restPosZ - rPrev2.restPosZ ),
						   makeF3( 0.0f, 0.0f, -1.0f ) );
			const GroomF3 curParentDir = gSafeNorm(
				makeF3( pPrev.x - pPrev2.x, pPrev.y - pPrev2.y, pPrev.z - pPrev2.z ), restParentDir );
			desiredSeg = rotateVectorBetweenUnitDirs( restParentDir, curParentDir, restSeg );
		}

		const GroomF3 targetPos = makeF3( pPrev.x + desiredSeg.x, pPrev.y + desiredSeg.y, pPrev.z + desiredSeg.z );
		const float bendWeight = gMin( wEff / gMax( wEff + alphaBend, 1.0e-9f ), 0.85f );
		v.posX += ( targetPos.x - v.posX ) * bendWeight;
		v.posY += ( targetPos.y - v.posY ) * bendWeight;
		v.posZ += ( targetPos.z - v.posZ ) * bendWeight;

		// Cosserat twist angle relaxation toward parent + rest twist.
		const float prevTwist = groomVertexTwistAngle( vertices[base + k - 1u] );
		const float curTwist = groomVertexTwistAngle( v );
		const float targetTwist = prevTwist + ( rCur.restTwistRad - rPrev.restTwistRad );
		const float twistWeight = gMin( wEff / gMax( wEff + alphaTwist, 1.0e-9f ), 0.85f );
		const float nextTwist = curTwist + ( targetTwist - curTwist ) * twistWeight;
		v.twistWetPack = packGroomTwistWet( nextTwist, wet );
		vertices[base + k] = v;
	}

	// 5. Iterative XPBD inextensibility distance + tapered head/collar/shoulder capsule collision solver.
	// Per-segment Lagrange multiplier accumulator (Macklin et al. 2016) makes stretchCompliance
	// strictly iteration-independent within each substep. For standard strands (vc <= 64), solves the
	// exact coupled SPD tridiagonal XPBD Schur system (J W J^T + alpha I) dLambda = -C - alpha * lambda
	// in O(vc) per iteration via Thomas elimination (provably positive pivots d'_i >= w_{i+1} + alpha).
	float stretchLambdas[kGroomXpbdLocalLambdaCap];
	const uint32_t lambdaCount = vc < kGroomXpbdLocalLambdaCap ? vc : kGroomXpbdLocalLambdaCap;
	for ( uint32_t k = 0u; k < lambdaCount; ++k ) {
		stretchLambdas[k] = 0.0f;
	}
	float wEffArr[kGroomXpbdLocalLambdaCap];
	if ( vc <= kGroomXpbdLocalLambdaCap ) {
		for ( uint32_t k = 0u; k < vc; ++k ) {
			const GroomStrandVertexGpu vk = vertices[base + k];
			const float invM = groomVertexInvMass( vk );
			wEffArr[k] = invM / ( 1.0f + u.wetMassMultiplier * groomVertexWetness( vk ) );
		}
	}
	const uint32_t iters = sp.constraintIterations > 0u ? sp.constraintIterations : 1u;
	for ( uint32_t it = 0u; it < iters; ++it ) {
		if ( vc <= kGroomXpbdLocalLambdaCap ) {
			const uint32_t segCount = vc - 1u;
			float segNX[kGroomXpbdLocalLambdaCap];
			float segNY[kGroomXpbdLocalLambdaCap];
			float segNZ[kGroomXpbdLocalLambdaCap];
			float cPrime[kGroomXpbdLocalLambdaCap];
			float dPrime[kGroomXpbdLocalLambdaCap];
			float diagArr[kGroomXpbdLocalLambdaCap];
			float rhsArr[kGroomXpbdLocalLambdaCap];

			for ( uint32_t i = 0u; i < segCount; ++i ) {
				const GroomStrandVertexGpu v0 = vertices[base + i];
				const GroomStrandVertexGpu v1 = vertices[base + i + 1u];
				const float wSum = wEffArr[i] + wEffArr[i + 1u];
				const float dx = v1.posX - v0.posX;
				const float dy = v1.posY - v0.posY;
				const float dz = v1.posZ - v0.posZ;
				const float dist = gSqrt( dx * dx + dy * dy + dz * dz );
				if ( wSum <= 0.0f || dist <= 1.0e-8f ) {
					segNX[i] = 0.0f;
					segNY[i] = 0.0f;
					segNZ[i] = 0.0f;
					diagArr[i] = 1.0f;
					rhsArr[i] = 0.0f;
				} else {
					const float invDist = 1.0f / dist;
					segNX[i] = dx * invDist;
					segNY[i] = dy * invDist;
					segNZ[i] = dz * invDist;
					const float cErr = dist - groomVertexRestLength( v1 );
					diagArr[i] = wSum + alphaStretch;
					rhsArr[i] = -cErr - alphaStretch * stretchLambdas[i];
				}
			}

			// Forward Thomas elimination (symmetric off-diagonal = -w_{i+1} * dot(n_i, n_{i+1})).
			float prevUpper = 0.0f;
			for ( uint32_t i = 0u; i < segCount; ++i ) {
				const float lower = ( i > 0u ) ? prevUpper : 0.0f;
				const float upper =
					( i + 1u < segCount )
						? ( -wEffArr[i + 1u] * ( segNX[i] * segNX[i + 1u] + segNY[i] * segNY[i + 1u] +
												 segNZ[i] * segNZ[i + 1u] ) )
						: 0.0f;
				float denom = diagArr[i];
				float num = rhsArr[i];
				if ( i > 0u ) {
					denom -= lower * cPrime[i - 1u];
					num -= lower * dPrime[i - 1u];
				}
				const float invDenom = 1.0f / gMax( denom, 1.0e-6f );
				cPrime[i] = upper * invDenom;
				dPrime[i] = num * invDenom;
				prevUpper = upper;
			}

			// Back-substitution into dPrime[i] = dLambda_i and accumulate stretchLambdas[i].
			for ( uint32_t rev = segCount; rev > 0u; --rev ) {
				const uint32_t i = rev - 1u;
				if ( i + 1u < segCount ) {
					dPrime[i] -= cPrime[i] * dPrime[i + 1u];
				}
				stretchLambdas[i] += dPrime[i];
			}

			// Apply coupled XPBD position updates: dp_k = w_k * (dLambda_{k-1} * n_{k-1} - dLambda_k * n_k).
			for ( uint32_t k = 0u; k < vc; ++k ) {
				const float wk = wEffArr[k];
				if ( wk <= 0.0f ) {
					continue;
				}
				float dpx = 0.0f;
				float dpy = 0.0f;
				float dpz = 0.0f;
				if ( k > 0u ) {
					const float dlPrev = dPrime[k - 1u];
					dpx += dlPrev * segNX[k - 1u];
					dpy += dlPrev * segNY[k - 1u];
					dpz += dlPrev * segNZ[k - 1u];
				}
				if ( k < segCount ) {
					const float dlCur = dPrime[k];
					dpx -= dlCur * segNX[k];
					dpy -= dlCur * segNY[k];
					dpz -= dlCur * segNZ[k];
				}
				GroomStrandVertexGpu vk = vertices[base + k];
				vk.posX += wk * dpx;
				vk.posY += wk * dpy;
				vk.posZ += wk * dpz;
				vertices[base + k] = vk;
			}
		} else {
			// Fallback symmetric Gauss-Seidel for ultra-long strands (> 64 vertices).
			for ( uint32_t k = 1u; k < vc; ++k ) {
				GroomStrandVertexGpu v0 = vertices[base + k - 1u];
				GroomStrandVertexGpu v1 = vertices[base + k];
				const float w0Raw = groomVertexInvMass( v0 );
				const float w1Raw = groomVertexInvMass( v1 );
				const float w0 = w0Raw / ( 1.0f + u.wetMassMultiplier * groomVertexWetness( v0 ) );
				const float w1 = w1Raw / ( 1.0f + u.wetMassMultiplier * groomVertexWetness( v1 ) );
				const float wSum = w0 + w1;
				if ( wSum <= 0.0f ) {
					continue;
				}
				const float restLen = groomVertexRestLength( v1 );
				const float dx = v1.posX - v0.posX;
				const float dy = v1.posY - v0.posY;
				const float dz = v1.posZ - v0.posZ;
				const float dist = gSqrt( dx * dx + dy * dy + dz * dz );
				if ( dist <= 1.0e-8f ) {
					continue;
				}
				const float cErr = dist - restLen;
				const float prevLambda = ( k < kGroomXpbdLocalLambdaCap ) ? stretchLambdas[k] : 0.0f;
				const float dLambda = ( -cErr - alphaStretch * prevLambda ) / ( wSum + alphaStretch );
				if ( k < kGroomXpbdLocalLambdaCap ) {
					stretchLambdas[k] = prevLambda + dLambda;
				}
				const float invDist = 1.0f / dist;
				const float nx = dx * invDist;
				const float ny = dy * invDist;
				const float nz = dz * invDist;
				if ( w0 > 0.0f ) {
					v0.posX -= w0 * dLambda * nx;
					v0.posY -= w0 * dLambda * ny;
					v0.posZ -= w0 * dLambda * nz;
					vertices[base + k - 1u] = v0;
				}
				if ( w1 > 0.0f ) {
					v1.posX += w1 * dLambda * nx;
					v1.posY += w1 * dLambda * ny;
					v1.posZ += w1 * dLambda * nz;
					vertices[base + k] = v1;
				}
			}

			for ( uint32_t idx = vc - 1u; idx >= 1u; --idx ) {
				GroomStrandVertexGpu v0 = vertices[base + idx - 1u];
				GroomStrandVertexGpu v1 = vertices[base + idx];
				const float w0Raw = groomVertexInvMass( v0 );
				const float w1Raw = groomVertexInvMass( v1 );
				const float w0 = w0Raw / ( 1.0f + u.wetMassMultiplier * groomVertexWetness( v0 ) );
				const float w1 = w1Raw / ( 1.0f + u.wetMassMultiplier * groomVertexWetness( v1 ) );
				const float wSum = w0 + w1;
				if ( wSum <= 0.0f ) {
					continue;
				}
				const float restLen = groomVertexRestLength( v1 );
				const float dx = v1.posX - v0.posX;
				const float dy = v1.posY - v0.posY;
				const float dz = v1.posZ - v0.posZ;
				const float dist = gSqrt( dx * dx + dy * dy + dz * dz );
				if ( dist <= 1.0e-8f ) {
					continue;
				}
				const float cErr = dist - restLen;
				const float prevLambda = ( idx < kGroomXpbdLocalLambdaCap ) ? stretchLambdas[idx] : 0.0f;
				const float dLambda = ( -cErr - alphaStretch * prevLambda ) / ( wSum + alphaStretch );
				if ( idx < kGroomXpbdLocalLambdaCap ) {
					stretchLambdas[idx] = prevLambda + dLambda;
				}
				const float invDist = 1.0f / dist;
				const float nx = dx * invDist;
				const float ny = dy * invDist;
				const float nz = dz * invDist;
				if ( w0 > 0.0f ) {
					v0.posX -= w0 * dLambda * nx;
					v0.posY -= w0 * dLambda * ny;
					v0.posZ -= w0 * dLambda * nz;
					vertices[base + idx - 1u] = v0;
				}
				if ( w1 > 0.0f ) {
					v1.posX += w1 * dLambda * nx;
					v1.posY += w1 * dLambda * ny;
					v1.posZ += w1 * dLambda * nz;
					vertices[base + idx] = v1;
				}
			}
		}

		// Head / neck / collar / shoulder capsule collision projection with sliding friction.
		if ( u.capsuleCount > 0u ) {
			for ( uint32_t k = 1u; k < vc; ++k ) {
				GroomStrandVertexGpu v = vertices[base + k];
				if ( groomVertexInvMass( v ) <= 0.0f ) {
					continue;
				}
				const float s = static_cast<float>( k ) * invSegCount;
				const float strandRadius = 0.5f * gMix( hdr.thicknessRootM, hdr.thicknessTipM, s );
				GroomF3 pos = groomVertexPos( v );
				bool collided = false;
				GroomF3 hitNormal = makeF3( 0.0f, 0.0f, 1.0f );
				for ( uint32_t ci = 0u; ci < u.capsuleCount; ++ci ) {
					GroomF3 n = makeF3( 0.0f, 0.0f, 1.0f );
					GroomF3 surfPt = pos;
					const float sd = groomCapsuleSignedDistance( pos, capsules[ci], n, surfPt );
					if ( sd < strandRadius ) {
						pos = makeF3( surfPt.x + n.x * strandRadius, surfPt.y + n.y * strandRadius,
									  surfPt.z + n.z * strandRadius );
						hitNormal = n;
						collided = true;
					}
				}
				if ( collided ) {
					// Damp tangential slip along the capsule surface via prevPos adjustment.
					const GroomF3 prev = groomVertexPrevPos( v );
					const GroomF3 disp = makeF3( pos.x - prev.x, pos.y - prev.y, pos.z - prev.z );
					const float vn = gDot( disp, hitNormal );
					const GroomF3 tang = makeF3( disp.x - vn * hitNormal.x, disp.y - vn * hitNormal.y,
												 disp.z - vn * hitNormal.z );
					const float fric = gSaturate( sp.capsuleFriction );
					v.prevPosX = prev.x + tang.x * fric;
					v.prevPosY = prev.y + tang.y * fric;
					v.prevPosZ = prev.z + tang.z * fric;
					v.posX = pos.x;
					v.posY = pos.y;
					v.posZ = pos.z;
					vertices[base + k] = v;
				}
			}
		}
	}

	// 6. Final XPBD velocity update (with strict finite/speed sanity guard).
	for ( uint32_t k = 1u; k < vc; ++k ) {
		GroomStrandVertexGpu v = vertices[base + k];
		if ( groomVertexInvMass( v ) <= 0.0f ) {
			v.velX = 0.0f;
			v.velY = 0.0f;
			v.velZ = 0.0f;
		} else {
			float vx = ( v.posX - v.prevPosX ) * invSubDt;
			float vy = ( v.posY - v.prevPosY ) * invSubDt;
			float vz = ( v.posZ - v.prevPosZ ) * invSubDt;
			const float spSq = vx * vx + vy * vy + vz * vz;
			if ( spSq > 2500.0f ) {
				const float sc = 50.0f / gSqrt( spSq );
				vx *= sc;
				vy *= sc;
				vz *= sc;
			}
			v.velX = gFiniteOr( vx, 0.0f );
			v.velY = gFiniteOr( vy, 0.0f );
			v.velZ = gFiniteOr( vz, 0.0f );
		}
		vertices[base + k] = v;
	}
}

// ============================================================================
// Portable Barycentric / Clump-Helix Guide-to-Rendered-Strand Interpolation
// ============================================================================

// Shared deterministic O(1) barycentric neighbor & weight discovery for child strand (guideIdx, childIdx).
// Used identically by interpolation and dual-scattering shading so child wetness matches geometry!
inline void groomComputeChildBarycentricGuides( uint32_t guideIdx, uint32_t childIdx, uint32_t perGuide,
												GroomSimUniforms u, GroomGuideHeaderGpu h0,
												ORRA_GROOM_DEVICE const GroomStrandVertexGpu* guideVerts,
												ORRA_GROOM_DEVICE const GroomGuideHeaderGpu* headers,
												ORRA_GROOM_THREAD uint32_t& outBase0,
												ORRA_GROOM_THREAD uint32_t& outBase1,
												ORRA_GROOM_THREAD uint32_t& outBase2,
												ORRA_GROOM_THREAD float& outW0,
												ORRA_GROOM_THREAD float& outW1,
												ORRA_GROOM_THREAD float& outW2,
												ORRA_GROOM_THREAD float& outRNorm,
												ORRA_GROOM_THREAD float& outTheta ) {
	ORRA_GROOM_NO_FP_CONTRACT
	using namespace groom_detail;
	const uint32_t vc = h0.vertexCount;
	const GroomF3 root0 = groomVertexPos( guideVerts[h0.firstVertex] );
	uint32_t g1 = guideIdx;
	uint32_t g2 = guideIdx;
	const float maxNeighborDist2 = ( 4.0f * u.clumpRadiusM ) * ( 4.0f * u.clumpRadiusM );
	if ( u.guideCount > 1u ) {
		const uint32_t cand1 = ( guideIdx + 1u ) % u.guideCount;
		const GroomGuideHeaderGpu hc1 = headers[cand1];
		if ( hc1.clumpId == h0.clumpId && hc1.vertexCount == vc ) {
			const GroomF3 r1 = groomVertexPos( guideVerts[hc1.firstVertex] );
			const GroomF3 d1 = makeF3( r1.x - root0.x, r1.y - root0.y, r1.z - root0.z );
			if ( gLenSq( d1 ) <= maxNeighborDist2 ) {
				g1 = cand1;
			}
		}
	}
	if ( u.guideCount > 2u ) {
		const uint32_t cand2 = ( guideIdx + u.guideCount - 1u ) % u.guideCount;
		const GroomGuideHeaderGpu hc2 = headers[cand2];
		if ( cand2 != g1 && hc2.clumpId == h0.clumpId && hc2.vertexCount == vc ) {
			const GroomF3 r2 = groomVertexPos( guideVerts[hc2.firstVertex] );
			const GroomF3 d2 = makeF3( r2.x - root0.x, r2.y - root0.y, r2.z - root0.z );
			if ( gLenSq( d2 ) <= maxNeighborDist2 ) {
				g2 = cand2;
			}
		}
	}

	const float rNorm = gSqrt( ( static_cast<float>( childIdx ) + 0.5f ) / static_cast<float>( perGuide ) );
	const float seedAng = hashFloat01( guideIdx, 13u ) * kGroomTwoPi;
	const float theta = static_cast<float>( childIdx ) * kGroomGoldenAngleRad + seedAng;

	const float w1 = ( g1 != guideIdx ) ? ( 0.22f * rNorm * gSaturate( 0.5f + 0.5f * gCos( theta ) ) ) : 0.0f;
	const float w2 = ( g2 != guideIdx ) ? ( 0.18f * rNorm * gSaturate( 0.5f + 0.5f * gSin( theta ) ) ) : 0.0f;
	const float w0 = 1.0f - w1 - w2;

	outBase0 = h0.firstVertex;
	outBase1 = headers[g1].firstVertex;
	outBase2 = headers[g2].firstVertex;
	outW0 = w0;
	outW1 = w1;
	outW2 = w2;
	outRNorm = rNorm;
	outTheta = theta;
}

inline void groomInterpolateSingleRenderedStrand( uint32_t renderedStrandIdx, uint32_t maxExpandedVertices,
												  GroomSimUniforms u, GroomShadingParamsGpu sp,
												  ORRA_GROOM_DEVICE const GroomStrandVertexGpu* guideVerts,
												  ORRA_GROOM_DEVICE const GroomGuideHeaderGpu* headers,
												  ORRA_GROOM_DEVICE GroomRenderedStrandVertexGpu* outVerts ) {
	ORRA_GROOM_NO_FP_CONTRACT
	using namespace groom_detail;
	const uint32_t perGuide = u.renderStrandsPerGuide;
	if ( perGuide == 0u || u.guideCount == 0u ) {
		return;
	}
	const uint32_t guideIdx = renderedStrandIdx / perGuide;
	const uint32_t childIdx = renderedStrandIdx % perGuide;
	if ( guideIdx >= u.guideCount ) {
		return;
	}
	const GroomGuideHeaderGpu h0 = headers[guideIdx];
	const uint32_t vc = h0.vertexCount;
	if ( vc < 2u ) {
		return;
	}
	const uint32_t outBase = ( h0.firstVertex * perGuide ) + childIdx * vc;
	if ( outBase + vc > maxExpandedVertices ) {
		return;
	}

	uint32_t base0 = h0.firstVertex;
	uint32_t base1 = h0.firstVertex;
	uint32_t base2 = h0.firstVertex;
	float w0 = 1.0f;
	float w1 = 0.0f;
	float w2 = 0.0f;
	float rNorm = 0.0f;
	float theta = 0.0f;
	groomComputeChildBarycentricGuides( guideIdx, childIdx, perGuide, u, h0, guideVerts, headers, base0, base1,
										base2, w0, w1, w2, rNorm, theta );

	const float flyHash = hashFloat01( renderedStrandIdx, 29u );
	const float colorVar = hashFloat01( renderedStrandIdx, 53u );
	const float frizzPhase = hashFloat01( renderedStrandIdx, 97u ) * kGroomTwoPi;
	const bool isFlyaway = ( childIdx > 0u ) && ( flyHash < sp.flyawayFraction );

	// Build initial Bishop parallel-transport frame at root.
	const GroomF3 gPos0 = groomSampleBarycentricGuidePos( base0, base1, base2, w0, w1, w2, 0u, guideVerts );
	const GroomF3 gPos1 = groomSampleBarycentricGuidePos( base0, base1, base2, w0, w1, w2, 1u, guideVerts );
	GroomF3 prevT = gSafeNorm( makeF3( gPos1.x - gPos0.x, gPos1.y - gPos0.y, gPos1.z - gPos0.z ),
							   makeF3( 0.0f, 0.0f, -1.0f ) );
	GroomF3 frameN = makeF3( 1.0f, 0.0f, 0.0f );
	GroomF3 frameB = makeF3( 0.0f, 1.0f, 0.0f );
	buildOrthonormalBasis( prevT, frameN, frameB );

	const float invSegCount = 1.0f / static_cast<float>( vc - 1u );
	float arcLenM = 0.0f;
	GroomF3 prevGuideP = gPos0;

	// Pass A: Compute world positions along the Bishop frame with curl helix, frizz, flyaway & wetness collapse.
	for ( uint32_t k = 0u; k < vc; ++k ) {
		const GroomF3 curGuideP = groomSampleBarycentricGuidePos( base0, base1, base2, w0, w1, w2, k, guideVerts );
		if ( k > 0u ) {
			arcLenM += gLen( makeF3( curGuideP.x - prevGuideP.x, curGuideP.y - prevGuideP.y,
									 curGuideP.z - prevGuideP.z ) );
		}
		const GroomF3 pBefore =
			( k > 0u ) ? groomSampleBarycentricGuidePos( base0, base1, base2, w0, w1, w2, k - 1u, guideVerts )
					   : curGuideP;
		const GroomF3 pAfter =
			( k + 1u < vc ) ? groomSampleBarycentricGuidePos( base0, base1, base2, w0, w1, w2, k + 1u, guideVerts )
							: curGuideP;
		const GroomF3 curT =
			gSafeNorm( makeF3( pAfter.x - pBefore.x, pAfter.y - pBefore.y, pAfter.z - pBefore.z ), prevT );

		if ( k > 0u ) {
			frameN = gSafeNorm( rotateVectorBetweenUnitDirs( prevT, curT, frameN ), frameN );
			frameB = gSafeNorm( gCross( curT, frameN ), frameB );
			frameN = gSafeNorm( gCross( frameB, curT ), frameN );
		}

		const float wet0 = groomVertexWetness( guideVerts[base0 + k] );
		const float wet1 = groomVertexWetness( guideVerts[base1 + k] );
		const float wet2 = groomVertexWetness( guideVerts[base2 + k] );
		const float wet = gSaturate( w0 * wet0 + w1 * wet1 + w2 * wet2 );
		const float twist = w0 * groomVertexTwistAngle( guideVerts[base0 + k] ) +
							w1 * groomVertexTwistAngle( guideVerts[base1 + k] ) +
							w2 * groomVertexTwistAngle( guideVerts[base2 + k] );

		const float s = static_cast<float>( k ) * invSegCount;
		// Wetness capillary collapse draws child tips tightly toward the guide centerline.
		const float wetCollapse = gMix( 1.0f, 0.22f, wet * ( 0.30f + 0.70f * s ) );
		const float flyBoost = isFlyaway ? gMix( 1.85f, 1.10f, wet ) : 1.0f;

		const float clumpRad = u.clumpRadiusM * rNorm * ( 0.35f + 0.65f * s ) * wetCollapse * flyBoost;
		const float curlAngle = theta + twist + arcLenM * sp.curlFrequencyRadPerM;
		const float curlRad = u.curlAmplitudeM * s * ( 1.0f - 0.55f * wet ) * ( isFlyaway ? 1.35f : 1.0f );

		const float frizzEnv = u.frizzAmplitudeM * s * ( 1.0f - 0.65f * wet ) * flyBoost;
		const float frizzU = frizzEnv * gSin( s * kGroomTwoPi * 1.5f + frizzPhase );
		const float frizzV = frizzEnv * gCos( s * kGroomTwoPi * 1.25f + frizzPhase * 1.37f );

		const float offN = clumpRad * gCos( theta ) + curlRad * gCos( curlAngle ) + frizzU;
		const float offB = clumpRad * gSin( theta ) + curlRad * gSin( curlAngle ) + frizzV;

		const GroomF3 worldP = makeF3( curGuideP.x + frameN.x * offN + frameB.x * offB,
									   curGuideP.y + frameN.y * offN + frameB.y * offB,
									   curGuideP.z + frameN.z * offN + frameB.z * offB );

		const float widthM = gMax( 1.0e-6f, gMix( h0.thicknessRootM, h0.thicknessTipM, s ) );
		const float covAlpha = gSaturate( gMix( 0.92f, 0.62f, s * s ) );
		uint32_t vFlags = kGroomRenderFlagActive;
		if ( k == 0u ) {
			vFlags |= kGroomRenderFlagRoot;
		}
		if ( k + 1u == vc ) {
			vFlags |= kGroomRenderFlagTip;
		}
		if ( isFlyaway ) {
			vFlags |= kGroomRenderFlagFlyaway;
		}
		if ( wet > 0.25f ) {
			vFlags |= kGroomRenderFlagWet;
		}

		GroomRenderedStrandVertexGpu rv;
		rv.worldPosX = worldP.x;
		rv.worldPosY = worldP.y;
		rv.worldPosZ = worldP.z;
		rv.widthM = widthM;
		rv.tangentX = curT.x;
		rv.tangentY = curT.y;
		rv.tangentZ = curT.z;
		rv.covColorFlagsPack = packGroomRenderCovColorFlags( covAlpha, colorVar, vFlags );
		outVerts[outBase + k] = rv;

		prevGuideP = curGuideP;
		prevT = curT;
	}

	// Pass B: Recompute exact central-difference geometric tangents along the expanded rendered strand.
	for ( uint32_t k = 0u; k < vc; ++k ) {
		const uint32_t kPrev = ( k > 0u ) ? ( k - 1u ) : 0u;
		const uint32_t kNext = ( k + 1u < vc ) ? ( k + 1u ) : ( vc - 1u );
		const GroomF3 pPrev = groomRenderWorldPos( outVerts[outBase + kPrev] );
		const GroomF3 pNext = groomRenderWorldPos( outVerts[outBase + kNext] );
		const GroomF3 fallbackT = groomRenderTangent( outVerts[outBase + k] );
		const GroomF3 exactT =
			gSafeNorm( makeF3( pNext.x - pPrev.x, pNext.y - pPrev.y, pNext.z - pPrev.z ), fallbackT );
		outVerts[outBase + k].tangentX = exactT.x;
		outVerts[outBase + k].tangentY = exactT.y;
		outVerts[outBase + k].tangentZ = exactT.z;
	}
}

// ============================================================================
// Portable 4-Harmonic Fourier Opacity Map (FOM) Projection & Transmittance
// ============================================================================

// Project world position into continuous light-space texel-center coordinates (fxF, fyF, depth01)
// for 2x2 bilinear FOM splatting and 2x2 bilinear PCF transmittance evaluation.
inline bool groomProjectToFomLightSpaceContinuous( GroomF3 worldPos, GroomSimUniforms u,
												   ORRA_GROOM_THREAD float& outFxF,
												   ORRA_GROOM_THREAD float& outFyF,
												   ORRA_GROOM_THREAD float& outDepth01 ) {
	ORRA_GROOM_NO_FP_CONTRACT
	using namespace groom_detail;
	if ( u.fomWidth == 0u || u.fomHeight == 0u || u.groomBoundsRadiusM <= 1.0e-5f ) {
		outFxF = 0.0f;
		outFyF = 0.0f;
		outDepth01 = 0.0f;
		return false;
	}
	const GroomF3 lightDir = gSafeNorm( makeF3( u.lightDirX, u.lightDirY, u.lightDirZ ), makeF3( 0.0f, 0.0f, 1.0f ) );
	GroomF3 lightRight = makeF3( 1.0f, 0.0f, 0.0f );
	GroomF3 lightUp = makeF3( 0.0f, 1.0f, 0.0f );
	buildOrthonormalBasis( lightDir, lightRight, lightUp );

	const GroomF3 rel = makeF3( worldPos.x - u.groomBoundsCenterX, worldPos.y - u.groomBoundsCenterY,
								worldPos.z - u.groomBoundsCenterZ );
	const float invDiameter = 0.5f / u.groomBoundsRadiusM;
	const float uCoord = gDot( rel, lightRight ) * invDiameter + 0.5f;
	const float vCoord = gDot( rel, lightUp ) * invDiameter + 0.5f;
	// Larger dot(rel, lightDir) is closer to the light -> smaller depth01.
	const float depth01 = gSaturate( 0.5f - gDot( rel, lightDir ) * invDiameter );

	if ( uCoord < 0.0f || uCoord >= 1.0f || vCoord < 0.0f || vCoord >= 1.0f ) {
		outFxF = 0.0f;
		outFyF = 0.0f;
		outDepth01 = depth01;
		return false;
	}
	const float maxX = static_cast<float>( u.fomWidth - 1u );
	const float maxY = static_cast<float>( u.fomHeight - 1u );
	outFxF = gClamp( uCoord * static_cast<float>( u.fomWidth ) - 0.5f, 0.0f, maxX );
	outFyF = gClamp( vCoord * static_cast<float>( u.fomHeight ) - 0.5f, 0.0f, maxY );
	outDepth01 = depth01;
	return true;
}

// Project world position into normalized light-space (u, v, depth01), where depth01 = 0 is closest to light.
inline bool groomProjectToFomLightSpace( GroomF3 worldPos, GroomSimUniforms u,
										 ORRA_GROOM_THREAD uint32_t& outFx, ORRA_GROOM_THREAD uint32_t& outFy,
										 ORRA_GROOM_THREAD float& outDepth01 ) {
	ORRA_GROOM_NO_FP_CONTRACT
	using namespace groom_detail;
	float fxF = 0.0f;
	float fyF = 0.0f;
	if ( !groomProjectToFomLightSpaceContinuous( worldPos, u, fxF, fyF, outDepth01 ) ) {
		outFx = 0u;
		outFy = 0u;
		return false;
	}
	const float maxX = static_cast<float>( u.fomWidth - 1u );
	const float maxY = static_cast<float>( u.fomHeight - 1u );
	outFx = static_cast<uint32_t>( gClamp( gFloor( fxF + 0.5f ), 0.0f, maxX ) );
	outFy = static_cast<uint32_t>( gClamp( gFloor( fyF + 0.5f ), 0.0f, maxY ) );
	return true;
}

// Resolution-independent physical strand optical depth tau = -ln(1 - areaCoverage) for 4-harmonic FOM.
inline float groomComputeFomSampleTau( GroomRenderedStrandVertexGpu rv, GroomSimUniforms u, GroomShadingParamsGpu sp ) {
	using namespace groom_detail;
	const float fomW = gMax( 1.0f, static_cast<float>( u.fomWidth ) );
	const float texelSizeM = gMax( ( 2.0f * u.groomBoundsRadiusM ) / fomW, 1.0e-5f );
	const float areaFrac =
		gSaturate( ( rv.widthM / texelSizeM ) * 4.0f * groomRenderCoverageAlpha( rv ) * sp.fomOpacityScale );
	return -gLog( gMax( 1.0f - areaFrac, 0.05f ) );
}

// Fixed-point quantization helpers for lock-free associative/commutative 4-harmonic FOM accumulation
// (eliminates software FP32 CAS spin loops while preserving bit-exact CPU <-> Metal 3.1 parity).
inline int32_t groomQuantizeFomCoeff( float coeff ) {
	ORRA_GROOM_NO_FP_CONTRACT
	using namespace groom_detail;
	const float safe = gClamp( gFiniteOr( coeff, 0.0f ), -16.0f, 16.0f );
	return static_cast<int32_t>( gFloor( safe * kGroomFixedAccumScale + 0.5f ) );
}

inline GroomFomTexelGpu groomDequantizeFomTexel( int32_t qA0, int32_t qA1, int32_t qB1, int32_t qA2, int32_t qB2,
												 int32_t qA3, int32_t qB3, float depthMin ) {
	ORRA_GROOM_NO_FP_CONTRACT
	GroomFomTexelGpu out;
	out.a0 = static_cast<float>( qA0 ) * kGroomInvFixedAccumScale;
	out.a1 = static_cast<float>( qA1 ) * kGroomInvFixedAccumScale;
	out.b1 = static_cast<float>( qB1 ) * kGroomInvFixedAccumScale;
	out.a2 = static_cast<float>( qA2 ) * kGroomInvFixedAccumScale;
	out.b2 = static_cast<float>( qB2 ) * kGroomInvFixedAccumScale;
	out.a3 = static_cast<float>( qA3 ) * kGroomInvFixedAccumScale;
	out.b3 = static_cast<float>( qB3 ) * kGroomInvFixedAccumScale;
	out.depthMin = depthMin;
	return out;
}

// Reconstruct smooth, ringing-free optical depth & transmittance from a 4-harmonic FOM texel.
// Integrates the Lanczos-3 damped Fourier density strictly over the definite interval [zMinF, zF]
// starting at the frontmost strand surface (eliminating spurious pre-ringing ahead of depthMin).
inline float groomEvaluateFomTransmittance( GroomFomTexelGpu fom, float depth01, float fomExtinctionScale ) {
	ORRA_GROOM_NO_FP_CONTRACT
	using namespace groom_detail;
	if ( fom.a0 <= 1.0e-6f || fom.depthMin >= 1.0e20f ) {
		return 1.0f;
	}
	const float depthBias = 0.0025f;
	if ( depth01 <= fom.depthMin + depthBias ) {
		return 1.0f;
	}
	// Map [0, 1] into interior Fourier interval [0.1, 0.9] to eliminate periodic wrap-around artifacts.
	const float zF = 0.1f + 0.8f * gSaturate( depth01 );
	const float zMinF = 0.1f + 0.8f * gSaturate( fom.depthMin );
	const float w1 = kGroomTwoPi * zF;
	const float w2 = 2.0f * w1;
	const float w3 = 3.0f * w1;
	const float wm1 = kGroomTwoPi * zMinF;
	const float wm2 = 2.0f * wm1;
	const float wm3 = 3.0f * wm1;

	float tau = 0.5f * fom.a0 * ( zF - zMinF );
	tau += kGroomLanczosSigma1 * ( fom.a1 * ( gSin( w1 ) - gSin( wm1 ) ) + fom.b1 * ( gCos( wm1 ) - gCos( w1 ) ) ) /
		   kGroomTwoPi;
	tau += kGroomLanczosSigma2 * ( fom.a2 * ( gSin( w2 ) - gSin( wm2 ) ) + fom.b2 * ( gCos( wm2 ) - gCos( w2 ) ) ) /
		   ( 2.0f * kGroomTwoPi );
	tau += kGroomLanczosSigma3 * ( fom.a3 * ( gSin( w3 ) - gSin( wm3 ) ) + fom.b3 * ( gCos( wm3 ) - gCos( w3 ) ) ) /
		   ( 3.0f * kGroomTwoPi );

	tau = gClamp( tau, 0.0f, 0.5f * fom.a0 );
	const float frontRamp = gSaturate( ( depth01 - fom.depthMin ) / 0.02f );
	const float effTau = gMax( 0.0f, tau * frontRamp * gMax( fomExtinctionScale, 0.0f ) );
	return gExp( -effTau );
}

// ============================================================================
// Portable Energy-Conserving Marschner Hair BSDF + Zinke Dual-Scattering
// ============================================================================

// Physical melanin/pheomelanin RGB absorption cross-section (d'Eon 2011 / Chiang 2016).
inline GroomF3 groomMelaninAbsorptionSigmaA( float melanin01, float pheomelanin01, float wetness01,
											 float wetDarkeningScale ) {
	using namespace groom_detail;
	const float m = gSaturate( melanin01 );
	const float p = gSaturate( pheomelanin01 );
	// Eumelanin & pheomelanin concentration scaling (white hair at 0,0 -> sigmaA = 0).
	const float cEu = 8.0f * m * m;
	const float cPh = 4.5f * p * p;
	const float wetBoost = 1.0f + gSaturate( wetness01 ) * gMax( wetDarkeningScale, 0.0f );
	return makeF3( ( cEu * 0.419f + cPh * 0.187f ) * wetBoost, ( cEu * 0.697f + cPh * 0.400f ) * wetBoost,
				   ( cEu * 1.370f + cPh * 1.050f ) * wetBoost );
}

// Evaluate energy-conserving Marschner R, TT, TRT + Zinke Dual-Scattering attenuated by FOM transmittance.
// Returns radiance * cos(theta_i) directly; exact spherical integral over d(sinThetaI)*d(phi) is <= 1.0!
inline GroomShadedVertexGpu groomEvaluateMarschnerDualScatter( GroomF3 tangent, GroomF3 viewDir, GroomF3 lightDir,
															   float melanin01, float pheomelanin01, float wetness01,
															   float fomTransmittance, GroomShadingParamsGpu sp,
															   uint32_t flags ) {
	using namespace groom_detail;
	const GroomF3 T = gSafeNorm( tangent, makeF3( 0.0f, 0.0f, -1.0f ) );
	const GroomF3 V = gSafeNorm( viewDir, makeF3( 0.0f, 1.0f, 0.0f ) );
	const GroomF3 L = gSafeNorm( lightDir, makeF3( 0.0f, 0.0f, 1.0f ) );

	const float sinThetaO = gClamp( gDot( V, T ), -0.999f, 0.999f );
	const float sinThetaI = gClamp( gDot( L, T ), -0.999f, 0.999f );
	const float thetaO = gAsin( sinThetaO );
	const float thetaI = gAsin( sinThetaI );
	const float thetaD = 0.5f * ( thetaO - thetaI );
	const float cosThetaD = gMax( gCos( thetaD ), 1.0e-3f );

	// Azimuthal angle phi in [0, pi] perpendicular to strand tangent T.
	const GroomF3 vPerp = makeF3( V.x - T.x * sinThetaO, V.y - T.y * sinThetaO, V.z - T.z * sinThetaO );
	const GroomF3 lPerp = makeF3( L.x - T.x * sinThetaI, L.y - T.y * sinThetaI, L.z - T.z * sinThetaI );
	const float vPerpLen2 = gLenSq( vPerp );
	const float lPerpLen2 = gLenSq( lPerp );
	const float cosPhi = ( vPerpLen2 > 1.0e-6f && lPerpLen2 > 1.0e-6f )
							 ? gClamp( gDot( vPerp, lPerp ) / gSqrt( vPerpLen2 * lPerpLen2 ), -1.0f, 1.0f )
							 : 1.0f;
	const float phi = gAcos( cosPhi );

	// Wetness smooths surface cuticle roughness while darkening shaft absorption.
	const float wet = gSaturate( wetness01 );
	const float effRough = gSaturate( gMix( sp.hairRoughness, sp.hairRoughness * sp.wetRoughnessScale, wet ) );

	const float shiftR = -2.0f * sp.cuticleShiftRad;
	const float shiftTT = 1.0f * sp.cuticleShiftRad;
	const float shiftTRT = 3.5f * sp.cuticleShiftRad;

	const float sR = gMax( 0.25f * effRough * effRough + 0.04f, 0.04f );
	const float sTT = gMax( 0.5f * sR, 0.03f );
	const float sTRT = gMax( 2.0f * sR, 0.08f );

	const float u0R = gSin( gClamp( -thetaO + shiftR, -1.55f, 1.55f ) );
	const float u0TT = gSin( gClamp( -thetaO + shiftTT, -1.55f, 1.55f ) );
	const float u0TRT = gSin( gClamp( -thetaO + shiftTRT, -1.55f, 1.55f ) );

	// Longitudinal lobes M_p normalized strictly over sin(theta_i) in [-1, 1].
	const float mR = trimmedLogisticPdf( sinThetaI - u0R, sR, -1.0f - u0R, 1.0f - u0R );
	const float mTT = trimmedLogisticPdf( sinThetaI - u0TT, sTT, -1.0f - u0TT, 1.0f - u0TT );
	const float mTRT = trimmedLogisticPdf( sinThetaI - u0TRT, sTRT, -1.0f - u0TRT, 1.0f - u0TRT );

	// Azimuthal lobes N_p normalized strictly over phi in [-pi, pi].
	const float nR = 0.25f * gCos( 0.5f * phi );
	const float azimS = gMax( 0.35f * effRough + 0.12f, 0.12f );
	const float nTT = 0.5f * trimmedLogisticPdf( kGroomPi - phi, azimS, 0.0f, kGroomPi );

	const float phiCaustic = 0.65f;
	const float sGlint = gMax( 0.15f * effRough + 0.06f, 0.06f );
	const float nGlint = 0.5f * trimmedLogisticPdf( phi - phiCaustic, sGlint, -phiCaustic, kGroomPi - phiCaustic );
	const float gw = gSaturate( sp.glintWeight );
	const float nTRT = ( 1.0f - gw ) * ( 1.0f / kGroomTwoPi ) + gw * nGlint;

	// Energy-conserving dielectric Fresnel + melanin/pheomelanin shaft transmittance.
	const float ior = gMax( sp.hairIor, 1.05f );
	const float F = fresnelDielectric( cosThetaD, 1.0f, ior );
	const float oneMinusF = 1.0f - F;
	const GroomF3 sigmaA = groomMelaninAbsorptionSigmaA( melanin01, pheomelanin01, wet, sp.wetDarkeningScale );
	const float sinThetaT = gSin( thetaD ) / ior;
	const float cosThetaT = gSqrt( gMax( 1.0f - sinThetaT * sinThetaT, 0.1f ) );
	const float pathLen = 2.0f / cosThetaT;
	const GroomF3 tShaft =
		makeF3( gExp( -sigmaA.x * pathLen ), gExp( -sigmaA.y * pathLen ), gExp( -sigmaA.z * pathLen ) );

	// Exact algebraic bound: aR + aTT + aTRT <= 1.0 per channel!
	const GroomF3 aR = makeF3( F, F, F );
	const GroomF3 aTT = makeF3( oneMinusF * oneMinusF * tShaft.x, oneMinusF * oneMinusF * tShaft.y,
								oneMinusF * oneMinusF * tShaft.z );
	const GroomF3 aTRT = makeF3( oneMinusF * oneMinusF * F * tShaft.x * tShaft.x,
								 oneMinusF * oneMinusF * F * tShaft.y * tShaft.y,
								 oneMinusF * oneMinusF * F * tShaft.z * tShaft.z );

	const float wR = mR * nR;
	const float wTT = mTT * nTT;
	const float wTRT = mTRT * nTRT;

	const GroomF3 directR = makeF3( aR.x * wR, aR.y * wR, aR.z * wR );
	const GroomF3 directTT = makeF3( aTT.x * wTT, aTT.y * wTT, aTT.z * wTT );
	const GroomF3 directTRT = makeF3( aTRT.x * wTRT, aTRT.y * wTRT, aTRT.z * wTRT );

	const float trans = ( ( flags & kGroomFlagFomShadows ) != 0u ) ? gSaturate( fomTransmittance ) : 1.0f;

	// Single-scattering channel albedo A_ss <= 1.0.
	const GroomF3 aSs = makeF3( gSaturate( aR.x + aTT.x + aTRT.x ), gSaturate( aR.y + aTT.y + aTRT.y ),
								gSaturate( aR.z + aTT.z + aTRT.z ) );

	// Dual-scattering multi-bounce lobe: strictly bounded by (1 - trans) * A_ss / (4 * pi) so total albedo <= A_ss <= 1!
	GroomF3 multiScatter = makeF3( 0.0f, 0.0f, 0.0f );
	if ( ( flags & kGroomFlagDualScattering ) != 0u && trans < 0.9999f ) {
		const float tau = -gLog( gMax( trans, 1.0e-4f ) );
		const float multiDecay = gExp( -0.35f * tau );
		const float fwdGain = gSaturate( sp.dualScatterForwardGain );
		const float backGain = gSaturate( sp.dualScatterBackGain );
		const GroomF3 aFwd = aTT;
		const GroomF3 aBack = makeF3( aR.x + aTRT.x, aR.y + aTRT.y, aR.z + aTRT.z );
		const GroomF3 rawMulti = makeF3( aFwd.x * fwdGain + aBack.x * backGain,
										 aFwd.y * fwdGain + aBack.y * backGain,
										 aFwd.z * fwdGain + aBack.z * backGain );
		// Enforce strict channel-wise cap <= aSs so trans * A_ss + (1 - trans) * multi <= A_ss <= 1.0.
		const GroomF3 cappedMulti =
			makeF3( gMin( rawMulti.x, aSs.x ), gMin( rawMulti.y, aSs.y ), gMin( rawMulti.z, aSs.z ) );
		const float msScale = ( 1.0f - trans ) * multiDecay * kGroomInvFourPi;
		multiScatter = makeF3( cappedMulti.x * msScale, cappedMulti.y * msScale, cappedMulti.z * msScale );
	}

	const GroomF3 totalScatter =
		makeF3( trans * ( directR.x + directTT.x + directTRT.x ) + multiScatter.x,
				trans * ( directR.y + directTT.y + directTRT.y ) + multiScatter.y,
				trans * ( directR.z + directTT.z + directTRT.z ) + multiScatter.z );

	GroomShadedVertexGpu out;
	out.scatterR = gFiniteOr( totalScatter.x, 0.0f );
	out.scatterG = gFiniteOr( totalScatter.y, 0.0f );
	out.scatterB = gFiniteOr( totalScatter.z, 0.0f );
	out.transmittance = trans;
	out.lobeRLum = gFiniteOr( trans * groomLuminance( directR ), 0.0f );
	out.lobeTTLum = gFiniteOr( trans * groomLuminance( directTT ), 0.0f );
	out.lobeTRTLum = gFiniteOr( trans * groomLuminance( directTRT ), 0.0f );
	out.energyBound = gMax( aSs.x, gMax( aSs.y, aSs.z ) );
	return out;
}

// Shade every vertex of one expanded rendered strand via 4-Harmonic FOM + Marschner Dual-Scattering.
// Executed identically by C++20 reference and Metal 3.1 compute kernel `groomEvalDualScatterShading`.
inline void groomShadeSingleRenderedStrand( uint32_t renderedStrandIdx, uint32_t maxExpandedVertices,
											GroomSimUniforms u, GroomShadingParamsGpu sp,
											ORRA_GROOM_DEVICE const GroomStrandVertexGpu* guideVerts,
											ORRA_GROOM_DEVICE const GroomGuideHeaderGpu* headers,
											ORRA_GROOM_DEVICE const GroomRenderedStrandVertexGpu* renderedVerts,
											ORRA_GROOM_DEVICE const GroomFomTexelGpu* fomGrid,
											ORRA_GROOM_DEVICE GroomShadedVertexGpu* outShaded ) {
	using namespace groom_detail;
	const uint32_t perGuide = u.renderStrandsPerGuide;
	if ( perGuide == 0u || u.guideCount == 0u ) {
		return;
	}
	const uint32_t guideIdx = renderedStrandIdx / perGuide;
	const uint32_t childIdx = renderedStrandIdx % perGuide;
	if ( guideIdx >= u.guideCount ) {
		return;
	}
	const GroomGuideHeaderGpu hdr = headers[guideIdx];
	const uint32_t vc = hdr.vertexCount;
	if ( vc < 2u ) {
		return;
	}
	const uint32_t outBase = ( hdr.firstVertex * perGuide ) + childIdx * vc;
	if ( outBase + vc > maxExpandedVertices ) {
		return;
	}

	uint32_t base0 = hdr.firstVertex;
	uint32_t base1 = hdr.firstVertex;
	uint32_t base2 = hdr.firstVertex;
	float w0 = 1.0f;
	float w1 = 0.0f;
	float w2 = 0.0f;
	float rNormUnused = 0.0f;
	float thetaUnused = 0.0f;
	groomComputeChildBarycentricGuides( guideIdx, childIdx, perGuide, u, hdr, guideVerts, headers, base0, base1,
										base2, w0, w1, w2, rNormUnused, thetaUnused );
	(void)rNormUnused;
	(void)thetaUnused;

	const bool usePerspectiveView = ( ( u.flags & kGroomFlagPerspectiveView ) != 0u );
	const GroomF3 viewUniform = makeF3( u.viewDirX, u.viewDirY, u.viewDirZ );
	const GroomF3 lightDir = makeF3( u.lightDirX, u.lightDirY, u.lightDirZ );

	for ( uint32_t k = 0u; k < vc; ++k ) {
		const GroomRenderedStrandVertexGpu rv = renderedVerts[outBase + k];
		const GroomF3 worldP = groomRenderWorldPos( rv );
		const GroomF3 tangent = groomRenderTangent( rv );
		// Barycentrically interpolated child wetness matching groomInterpolateSingleRenderedStrand.
		const float wet0 = groomVertexWetness( guideVerts[base0 + k] );
		const float wet1 = groomVertexWetness( guideVerts[base1 + k] );
		const float wet2 = groomVertexWetness( guideVerts[base2 + k] );
		const float wet = gSaturate( w0 * wet0 + w1 * wet1 + w2 * wet2 );
		const float colorVar = groomRenderHairColorWeight( rv );
		const float effMelanin = gSaturate( hdr.melanin01 * ( 0.94f + 0.12f * colorVar ) );
		const float effPheo = gSaturate( hdr.pheomelanin01 * ( 0.94f + 0.12f * colorVar ) );

		// Per-vertex perspective view vector normalize(camPos - worldP) when kGroomFlagPerspectiveView is set;
		// falls back cleanly to directional viewDir for orthographic / headless reference evaluation.
		const GroomF3 viewDir = usePerspectiveView
									? gSafeNorm( makeF3( viewUniform.x - worldP.x, viewUniform.y - worldP.y,
														 viewUniform.z - worldP.z ),
												 makeF3( 0.0f, 1.0f, 0.0f ) )
									: viewUniform;

		// 2x2 bilinear PCF evaluation across FOM shadow texels (each evaluated in its own depthMin frame).
		float transmittance = 1.0f;
		if ( ( u.flags & kGroomFlagFomShadows ) != 0u && u.fomWidth > 0u && u.fomHeight > 0u ) {
			float fxF = 0.0f;
			float fyF = 0.0f;
			float depth01 = 0.0f;
			if ( groomProjectToFomLightSpaceContinuous( worldP, u, fxF, fyF, depth01 ) ) {
				const uint32_t x0 = static_cast<uint32_t>( gFloor( fxF ) );
				const uint32_t y0 = static_cast<uint32_t>( gFloor( fyF ) );
				const uint32_t x1 = ( x0 + 1u < u.fomWidth ) ? ( x0 + 1u ) : x0;
				const uint32_t y1 = ( y0 + 1u < u.fomHeight ) ? ( y0 + 1u ) : y0;
				const float tx = ( x1 != x0 ) ? gSaturate( fxF - static_cast<float>( x0 ) ) : 0.0f;
				const float ty = ( y1 != y0 ) ? gSaturate( fyF - static_cast<float>( y0 ) ) : 0.0f;
				const float t00 = groomEvaluateFomTransmittance( fomGrid[y0 * u.fomWidth + x0], depth01,
																 sp.fomExtinctionScale );
				const float t10 = groomEvaluateFomTransmittance( fomGrid[y0 * u.fomWidth + x1], depth01,
																 sp.fomExtinctionScale );
				const float t01 = groomEvaluateFomTransmittance( fomGrid[y1 * u.fomWidth + x0], depth01,
																 sp.fomExtinctionScale );
				const float t11 = groomEvaluateFomTransmittance( fomGrid[y1 * u.fomWidth + x1], depth01,
																 sp.fomExtinctionScale );
				transmittance = gMix( gMix( t00, t10, tx ), gMix( t01, t11, tx ), ty );
			}
		}

		outShaded[outBase + k] = groomEvaluateMarschnerDualScatter(
			tangent, viewDir, lightDir, effMelanin, effPheo, wet, transmittance, sp, u.flags );
	}
}

#undef ORRA_GROOM_CONST
#undef ORRA_GROOM_THREAD
#undef ORRA_GROOM_DEVICE
#undef ORRA_GROOM_CONSTANT
#undef ORRA_GROOM_NO_FP_CONTRACT

} // namespace groom
} // namespace rigging
} // namespace engine

#endif // ORRA_ENGINE_RIGGING_GROOM_GROOM_AND_HAIR_ENGINE_H
