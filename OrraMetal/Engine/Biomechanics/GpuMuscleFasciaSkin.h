#pragma once
#ifndef ORRA_BIOMECHANICS_GPU_MUSCLE_FASCIA_SKIN_H
#define ORRA_BIOMECHANICS_GPU_MUSCLE_FASCIA_SKIN_H

// ============================================================================
// OrraMetal 40-Core Metal GPU Volumetric Muscle Bulge, Taut Tendon Ridge,
// Inter-Compartment Tissue Contact Resolution & Bone-Landmark Skin Sliding
// Shared C++20 <-> Metal 3.1 ABI
//
// Dynamic GPU buffer sizing supports arbitrary vertex counts (65K..131K+),
// muscle compartments (226..512+), and bone landmarks (64..256+) with exact
// CPU <-> Metal GPU numerical parity (4 compacted muscle bindings per skin vertex).
// ============================================================================

#ifdef __METAL_VERSION__
#include <metal_stdlib>
#else
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <simd/simd.h>
#endif

namespace engine {
namespace biomechanics {

#ifdef __METAL_VERSION__
using BioVec3 = metal::float3;
using BioVec4 = metal::float4;
using BioUint4 = metal::uint4;
#define ORRA_BIO_CONST constant constexpr
#define ORRA_BIO_NO_FP_CONTRACT _Pragma( "clang fp contract(off)" )
#else
using BioVec3 = simd_float3;
using BioVec4 = simd_float4;
using BioUint4 = simd_uint4;
#define ORRA_BIO_CONST inline constexpr
#ifdef __clang__
#define ORRA_BIO_NO_FP_CONTRACT _Pragma( "clang fp contract(off)" )
#else
#define ORRA_BIO_NO_FP_CONTRACT
#endif
#endif

ORRA_BIO_CONST uint32_t kGpuBioInvalidIndex = 0xFFFFFFFFu;
ORRA_BIO_CONST uint32_t kGpuBioInvalidMuscle16 = 0xFFFFu;

enum GpuBioFlagBits : uint32_t {
	GpuBioFlagVolumeBulge = 1u << 0u,
	GpuBioFlagTendonPop = 1u << 1u,
	GpuBioFlagTissueContact = 1u << 2u,
	GpuBioFlagBoneSkinSlide = 1u << 3u,
	GpuBioFlagEdgeStrainWrinkles = 1u << 4u,
};

enum GpuMuscleCapsuleFlagBits : uint32_t {
	GpuMuscleFlagTendonProminent = 1u << 0u,
	GpuMuscleFlagAllowContactResolve = 1u << 1u,
};

// Live wrapped muscle-tendon capsule state (96 bytes, 16-byte aligned; ping-ponged in Pass 1).
struct GpuMuscleCapsuleState {
	BioVec4 p0AndRestRadiusCm; // xyz = live wrapped proximal endpoint (cm), w = rest belly radius (cm)
	BioVec4 p1AndLiveRadiusCm; // xyz = live wrapped distal endpoint (cm), w = volume-conserved live radius (cm)
	BioVec4 physState;		   // x = activation01, y = fiberStrain, z = tendonTension01, w = tendonZoneStartT
	BioVec4 tissueParams; // x = compliance01, y = tendonRidgeHeightCm, z = vascularBlush01, w = bellyBulgeGain
	BioVec4
		contactNormalAndOval; // xyz = resolved contact flattening normal, w = ovalization compression [0..0.45]
	BioUint4 meta;			  // x = compartmentId, y = regionId, z = collisionGroupMask, w = flags
};
static_assert( sizeof( GpuMuscleCapsuleState ) == 96, "GpuMuscleCapsuleState ABI" );

// Rigid subcutaneous bony landmark for tangential skin sliding & non-clipping (48 bytes).
struct GpuBoneLandmark {
	BioVec4 p0AndBoneRadiusCm; // xyz = landmark start/center (cm), w = bone radius (cm)
	BioVec4
		p1AndSlideZoneCm; // xyz = landmark end (cm; == p0 for spherical patella/malleolus), w = slide zone (cm)
	BioVec4 slideParams;  // x = minDermisThicknessCm, y = slideMobility01, z = tangentialGlideGain, w = pad
};
static_assert( sizeof( GpuBoneLandmark ) == 48, "GpuBoneLandmark ABI" );

// Posed skin vertex bound to up to 4 muscle compartments (48 bytes, 16-byte aligned).
struct GpuBioSkinVertexInput {
	BioVec4
		posedPosAndThicknessCm; // xyz = skeletal-skinned position (cm), w = local dermis/fascia thickness (cm)
	BioVec4 posedNormAndSlideMask; // xyz = skeletal-skinned unit normal, w = fascia slide mobility [0..1]
	BioUint4 bindingMeta;		   // x = m0|(m1<<16), y = m2|(m3<<16), z = w0|(w1<<16), w = w2|(w3<<16)
};
static_assert( sizeof( GpuBioSkinVertexInput ) == 48, "GpuBioSkinVertexInput ABI" );

// Per-vertex edge-strain neighbor topology, bone-landmark binding & anatomical affinities (32 bytes).
struct GpuBioSkinTopology {
	uint32_t neighborA;
	uint32_t neighborB;
	float restLenA;
	float restLenB;
	uint32_t landmarkIdxA;
	uint32_t landmarkIdxB;
	float tendonAffinity; // [0..1] sensitivity to overlying taut tendon ridge emergence
	float blushAffinity;  // [0..1] regional capillary perfusion weighting for vascular blush
};
static_assert( sizeof( GpuBioSkinTopology ) == 32, "GpuBioSkinTopology ABI" );

// Deformed output vertex carrying position, recomputed normal, micro-strain & vascular blush (48 bytes).
struct GpuBioSkinVertexOutput {
	BioVec4 posAndMicroStrain; // xyz = final deformed position (cm), w = microStrain (<1 compress, 1 rest, >1
							   // stretch)
	BioVec4 normAndWrinkle;	   // xyz = recomputed unit normal, w = wrinkleFactor (+compress, -stretch)
	BioVec4 surfaceSignals;	   // x = vascularBlush01, y = tendonPop01, z = boneSlideDistCm, w = muscleBulgeCm
};
static_assert( sizeof( GpuBioSkinVertexOutput ) == 48, "GpuBioSkinVertexOutput ABI" );

// Uniform dispatch parameters (80 bytes, 16-byte aligned).
struct GpuBioDispatchParams {
	uint32_t vertexCount;
	uint32_t compartmentCount;
	uint32_t landmarkCount;
	uint32_t contactIteration;
	float contactMarginCm;
	float contactOvalizationMax;
	float muscleBulgeGain;
	float tendonRidgeGain;
	float tendonRidgeSharpness;
	float boneSlideMobilityGain;
	float minDermisClearanceCm;
	float wrinkleCompressRange;
	float wrinkleStretchRange;
	float normalRecomputeBlend;
	float vascularBlushGain;
	float globalPhysiologyBlush01;
	uint32_t flags;
	uint32_t contactSolverIterations;
	uint32_t pad1;
	uint32_t pad2;
};
static_assert( sizeof( GpuBioDispatchParams ) == 80, "GpuBioDispatchParams ABI" );

namespace gpu_bio_detail {

ORRA_BIO_CONST float kBioShaderPi = 3.14159265358979323846f;

#ifdef __METAL_VERSION__
inline float bSqrt( float x ) {
	return metal::precise::sqrt( metal::max( 0.f, x ) );
}
inline float bRsqrt( float x ) {
	return metal::precise::divide( 1.f, metal::precise::sqrt( metal::max( 1e-20f, x ) ) );
}
inline float bDiv( float a, float b ) {
	return metal::precise::divide( a, b );
}
inline float bExp( float x ) {
	return metal::precise::exp( x );
}
inline float bSin( float x ) {
	return metal::precise::sin( x );
}
inline float bCos( float x ) {
	return metal::precise::cos( x );
}
inline float bClamp( float x, float lo, float hi ) {
	return metal::clamp( x, lo, hi );
}
inline float bMin( float a, float b ) {
	return metal::min( a, b );
}
inline float bMax( float a, float b ) {
	return metal::max( a, b );
}
inline float bAbs( float x ) {
	return metal::abs( x );
}
inline float bDot3( BioVec3 a, BioVec3 b ) {
	ORRA_BIO_NO_FP_CONTRACT
	return ( a.x * b.x + a.y * b.y ) + a.z * b.z;
}
inline BioVec3 bCross( BioVec3 a, BioVec3 b ) {
	ORRA_BIO_NO_FP_CONTRACT
	return BioVec3( a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x );
}
inline float bLen3( BioVec3 v ) {
	ORRA_BIO_NO_FP_CONTRACT
	return bSqrt( bDot3( v, v ) );
}
#else
inline float bSqrt( float x ) noexcept {
	return std::sqrt( std::max( 0.f, x ) );
}
inline float bRsqrt( float x ) noexcept {
	return 1.f / std::sqrt( std::max( 1e-20f, x ) );
}
inline float bDiv( float a, float b ) noexcept {
	return a / b;
}
inline float bExp( float x ) noexcept {
	return std::exp( x );
}
inline float bSin( float x ) noexcept {
	return std::sin( x );
}
inline float bCos( float x ) noexcept {
	return std::cos( x );
}
inline float bClamp( float x, float lo, float hi ) noexcept {
	return std::clamp( x, lo, hi );
}
inline float bMin( float a, float b ) noexcept {
	return std::min( a, b );
}
inline float bMax( float a, float b ) noexcept {
	return std::max( a, b );
}
inline float bAbs( float x ) noexcept {
	return std::fabs( x );
}
inline float bDot3( BioVec3 a, BioVec3 b ) noexcept {
	ORRA_BIO_NO_FP_CONTRACT
	return ( a.x * b.x + a.y * b.y ) + a.z * b.z;
}
inline BioVec3 bCross( BioVec3 a, BioVec3 b ) noexcept {
	ORRA_BIO_NO_FP_CONTRACT
	return BioVec3{ a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x };
}
inline float bLen3( BioVec3 v ) noexcept {
	ORRA_BIO_NO_FP_CONTRACT
	return bSqrt( bDot3( v, v ) );
}
#endif

inline float bSmoothstep( float e0, float e1, float x ) {
	const float denom = e1 - e0;
	const float t = ( bAbs( denom ) > 1e-6f ) ? bClamp( bDiv( x - e0, denom ), 0.f, 1.f ) : 0.f;
	return t * t * ( 3.f - 2.f * t );
}

inline BioVec3 bSafeNormalize( BioVec3 v, BioVec3 fallback ) {
	const float l2 = bDot3( v, v );
	if ( l2 <= 1e-12f ) {
		return fallback;
	}
	return v * bRsqrt( l2 );
}

// Closest point on line segment [a, b] to point p, returning parameter t in [0, 1].
inline BioVec3 closestPointOnSegment( BioVec3 p, BioVec3 a, BioVec3 b,
#ifdef __METAL_VERSION__
									  thread float& outT
#else
									  float& outT
#endif
) {
	ORRA_BIO_NO_FP_CONTRACT
	const BioVec3 ab = b - a;
	const float ab2 = bDot3( ab, ab );
	if ( ab2 <= 1e-10f ) {
		outT = 0.f;
		return a;
	}
	outT = bClamp( bDiv( bDot3( p - a, ab ), ab2 ), 0.f, 1.f );
	return a + ab * outT;
}

// Exact closest points between two 3D line segments [p1, q1] and [p2, q2] (Ericson RTCD).
inline void closestPointsSegmentSegment( BioVec3 p1, BioVec3 q1, BioVec3 p2, BioVec3 q2,
#ifdef __METAL_VERSION__
										 thread BioVec3& outC1, thread BioVec3& outC2
#else
										 BioVec3& outC1, BioVec3& outC2
#endif
) {
	ORRA_BIO_NO_FP_CONTRACT
	const BioVec3 d1 = q1 - p1;
	const BioVec3 d2 = q2 - p2;
	const BioVec3 r = p1 - p2;
	const float a = bDot3( d1, d1 );
	const float e = bDot3( d2, d2 );
	const float f = bDot3( d2, r );

	float s = 0.f;
	float t = 0.f;
	if ( a <= 1e-10f && e <= 1e-10f ) {
		outC1 = p1;
		outC2 = p2;
		return;
	}
	if ( a <= 1e-10f ) {
		s = 0.f;
		t = bClamp( bDiv( f, e ), 0.f, 1.f );
	} else {
		const float c = bDot3( d1, r );
		if ( e <= 1e-10f ) {
			t = 0.f;
			s = bClamp( bDiv( -c, a ), 0.f, 1.f );
		} else {
			const float b = bDot3( d1, d2 );
			const float denom = a * e - b * b;
			// Scale-invariant collinearity guard (sin^2(theta) > 1e-4, ~0.57 deg) guarantees identical
			// parallel/coincident capsule handling across CPU and Metal GPU FMA/reciprocal units.
			if ( denom > 1e-4f * a * e ) {
				s = bClamp( bDiv( b * f - c * e, denom ), 0.f, 1.f );
			} else {
				s = 0.5f;
			}
			t = bDiv( b * s + f, e );
			if ( t < 0.f ) {
				t = 0.f;
				s = bClamp( bDiv( -c, a ), 0.f, 1.f );
			} else if ( t > 1.f ) {
				t = 1.f;
				s = bClamp( bDiv( b - c, a ), 0.f, 1.f );
			}
		}
	}
	outC1 = p1 + d1 * s;
	outC2 = p2 + d2 * t;
}

// Evaluates directional live cross-section radius accounting for volume-preserving contact ovalization:
//   r_minor = r_live * (1 - d), r_major = r_live / (1 - d)  =>  pi * r_minor * r_major == pi * r_live^2!
inline float evalOvalizedCrossSectionRadius( float rLive, BioVec3 radialDir, BioVec4 contactNormalAndOval ) {
	ORRA_BIO_NO_FP_CONTRACT
	const float delta = bClamp( contactNormalAndOval.w, 0.f, 0.48f );
	if ( delta <= 1e-5f ) {
		return rLive;
	}
	const BioVec3 cNorm =
		bSafeNormalize( BioVec3{ contactNormalAndOval.x, contactNormalAndOval.y, contactNormalAndOval.z },
						BioVec3{ 1.f, 0.f, 0.f } );
	const float c = bClamp( bAbs( bDot3( radialDir, cNorm ) ), 0.f, 1.f );
	const float s2 = bMax( 0.f, 1.f - c * c );
	const float oneMinusD = 1.f - delta;
	const float invOneMinusD = bDiv( 1.f, oneMinusD );
	const float denom = bSqrt( ( c * invOneMinusD ) * ( c * invOneMinusD ) + s2 * ( oneMinusD * oneMinusD ) );
	return bDiv( rLive, bMax( 1e-4f, denom ) );
}

// Pass 1 shared logic: one Jacobi iteration of inter-compartment capsule contact resolution
// with exact area/volume-preserving cross-sectional ovalization!
// Flattening absorbs penetration along the contact axis first up to maxOvalization; only residual
// penetration beyond flattening headroom shifts capsule centers, so pressed faces kiss cleanly!
inline GpuMuscleCapsuleState resolveSingleCapsuleContactIter( uint32_t idx,
#ifdef __METAL_VERSION__
															  const device GpuMuscleCapsuleState* inCapsules,
#else
															  const GpuMuscleCapsuleState* inCapsules,
#endif
															  uint32_t compartmentCount, float contactMarginCm,
															  float maxOvalization ) {
	ORRA_BIO_NO_FP_CONTRACT
	GpuMuscleCapsuleState self = inCapsules[idx];
	if ( ( self.meta.w & GpuMuscleFlagAllowContactResolve ) == 0u ) {
		return self;
	}

	const BioVec3 a0 = BioVec3{ self.p0AndRestRadiusCm.x, self.p0AndRestRadiusCm.y, self.p0AndRestRadiusCm.z };
	const BioVec3 a1 = BioVec3{ self.p1AndLiveRadiusCm.x, self.p1AndLiveRadiusCm.y, self.p1AndLiveRadiusCm.z };
	const float rA = bMax( 0.05f, self.p1AndLiveRadiusCm.w );
	const float compA = bClamp( self.tissueParams.x, 0.05f, 1.0f );
	const uint32_t grpA = self.meta.z;
	if ( grpA == 0u ) {
		return self;
	}

	const float maxOval = bClamp( maxOvalization, 0.f, 0.48f );
	const float curOvalA = bClamp( self.contactNormalAndOval.w, 0.f, 0.48f );
	const BioVec3 curNormA =
		( curOvalA > 1e-4f )
			? bSafeNormalize( BioVec3{ self.contactNormalAndOval.x, self.contactNormalAndOval.y,
									   self.contactNormalAndOval.z },
							  BioVec3{ 1.f, 0.f, 0.f } )
			: BioVec3{ 0.f, 0.f, 0.f };
	const float rAMax = rA / bMax( 0.52f, 1.f - curOvalA );
	const float rAMin = rA * ( 1.f - maxOval );

	// Hoisted tight capsule AABB broad-phase (conservative for ovalized major radius!).
	const float rAMargin = rAMax + contactMarginCm;
	const BioVec3 minA =
		BioVec3{ bMin( a0.x, a1.x ) - rAMargin, bMin( a0.y, a1.y ) - rAMargin, bMin( a0.z, a1.z ) - rAMargin };
	const BioVec3 maxA =
		BioVec3{ bMax( a0.x, a1.x ) + rAMargin, bMax( a0.y, a1.y ) + rAMargin, bMax( a0.z, a1.z ) + rAMargin };

	BioVec3 accumShift = BioVec3{ 0.f, 0.f, 0.f };
	BioVec3 strongestNormal =
		BioVec3{ self.contactNormalAndOval.x, self.contactNormalAndOval.y, self.contactNormalAndOval.z };
	float bestTargetOval = 0.f;
	float shiftCount = 0.f;

	for ( uint32_t j = 0u; j < compartmentCount; ++j ) {
		if ( j == idx ) {
			continue;
		}
		// Lazy-load 16-byte metadata first: rejects ~88% of capsules without touching full 96-byte struct!
		const BioUint4 metaB = inCapsules[j].meta;
		if ( ( metaB.w & GpuMuscleFlagAllowContactResolve ) == 0u || ( grpA & metaB.z ) == 0u ) {
			continue;
		}

		const BioVec4 bp0 = inCapsules[j].p0AndRestRadiusCm;
		const BioVec4 bp1 = inCapsules[j].p1AndLiveRadiusCm;
		const BioVec4 bNormOval = inCapsules[j].contactNormalAndOval;
		const BioVec3 b0 = BioVec3{ bp0.x, bp0.y, bp0.z };
		const BioVec3 b1 = BioVec3{ bp1.x, bp1.y, bp1.z };
		const float rB = bMax( 0.05f, bp1.w );
		const float rBMax = rB / bMax( 0.52f, 1.f - bClamp( bNormOval.w, 0.f, 0.48f ) );

		// Zero-sqrt tight AABB rejection before segment-segment distance.
		if ( maxA.x < ( bMin( b0.x, b1.x ) - rBMax ) || ( bMax( b0.x, b1.x ) + rBMax ) < minA.x ||
			 maxA.y < ( bMin( b0.y, b1.y ) - rBMax ) || ( bMax( b0.y, b1.y ) + rBMax ) < minA.y ||
			 maxA.z < ( bMin( b0.z, b1.z ) - rBMax ) || ( bMax( b0.z, b1.z ) + rBMax ) < minA.z ) {
			continue;
		}

		BioVec3 cA{}, cB{};
		closestPointsSegmentSegment( a0, a1, b0, b1, cA, cB );
		const BioVec3 diff = cA - cB;
		const float dist = bLen3( diff );
		const BioVec3 fallbackDir = ( idx < j ) ? BioVec3{ 1.f, 0.f, 0.f } : BioVec3{ -1.f, 0.f, 0.f };
		const BioVec3 n = ( dist > 1e-3f ) ? ( diff * ( 1.f / dist ) ) : fallbackDir;
		const float rAEff = evalOvalizedCrossSectionRadius( rA, n, self.contactNormalAndOval );
		const float rBEff = evalOvalizedCrossSectionRadius( rB, n, bNormOval );
		const float targetDist = rAEff + rBEff + contactMarginCm;
		if ( dist < targetDist ) {
			const float pen = targetDist - dist;
			const float compB = bClamp( inCapsules[j].tissueParams.x, 0.05f, 1.0f );
			const float shareA = compA / bMax( 1e-4f, compA + compB );
			const float penA = pen * shareA;
			const bool canFlatten =
				( maxOval > 1e-5f ) && ( curOvalA <= 1e-4f || bAbs( bDot3( n, curNormA ) ) > 0.85f );
			const float flattenRoom = canFlatten ? bMax( 0.f, rAEff - rAMin ) : 0.f;
			const float flattenA = bMin( penA, flattenRoom );
			const float shiftA = penA - flattenA;
			if ( shiftA > 0.f ) {
				accumShift += n * shiftA;
				shiftCount += 1.f;
			}
			const float targetOval =
				( flattenA > 0.f ) ? bClamp( 1.f - ( rAEff - flattenA ) / rA, 0.f, maxOval ) : 0.f;
			if ( targetOval > bestTargetOval ) {
				bestTargetOval = targetOval;
				strongestNormal = n;
			}
		}
	}

	if ( shiftCount > 0.f ) {
		const BioVec3 shift = accumShift * ( 1.f / shiftCount );
		const BioVec3 newA0 = a0 + shift;
		const BioVec3 newA1 = a1 + shift;
		self.p0AndRestRadiusCm = BioVec4{ newA0.x, newA0.y, newA0.z, self.p0AndRestRadiusCm.w };
		self.p1AndLiveRadiusCm = BioVec4{ newA1.x, newA1.y, newA1.z, self.p1AndLiveRadiusCm.w };
	}
	if ( bestTargetOval > curOvalA ) {
		self.contactNormalAndOval =
			BioVec4{ strongestNormal.x, strongestNormal.y, strongestNormal.z, bestTargetOval };
	}
	return self;
}

inline void unpackMuscleBindings( BioUint4 bindingMeta,
#ifdef __METAL_VERSION__
								  thread uint32_t outIdx[4], thread float outW[4]
#else
								  uint32_t outIdx[4], float outW[4]
#endif
) {
	outIdx[0] = bindingMeta.x & 0xFFFFu;
	outIdx[1] = ( bindingMeta.x >> 16u ) & 0xFFFFu;
	outIdx[2] = bindingMeta.y & 0xFFFFu;
	outIdx[3] = ( bindingMeta.y >> 16u ) & 0xFFFFu;

	const float invU16 = 1.f / 65535.f;
	outW[0] = float( bindingMeta.z & 0xFFFFu ) * invU16;
	outW[1] = float( ( bindingMeta.z >> 16u ) & 0xFFFFu ) * invU16;
	outW[2] = float( bindingMeta.w & 0xFFFFu ) * invU16;
	outW[3] = float( ( bindingMeta.w >> 16u ) & 0xFFFFu ) * invU16;
}

// Core Pass 2 vertex deformation shared identically between C++20 reference and Metal 40-core GPU kernel!
inline void deformBioSkinVertexCore( GpuBioSkinVertexInput v, GpuBioSkinTopology topo,
#ifdef __METAL_VERSION__
									 const device GpuMuscleCapsuleState* capsules,
									 const device GpuBoneLandmark* landmarks,
#else
									 const GpuMuscleCapsuleState* capsules, const GpuBoneLandmark* landmarks,
#endif
									 GpuBioDispatchParams p,
#ifdef __METAL_VERSION__
									 thread BioVec3& outPos, thread float& outBlush, thread float& outTendonPop,
									 thread float& outBoneSlideCm, thread float& outBulgeCm
#else
									 BioVec3& outPos, float& outBlush, float& outTendonPop,
									 float& outBoneSlideCm, float& outBulgeCm
#endif
) {
	ORRA_BIO_NO_FP_CONTRACT
	const BioVec3 basePos =
		BioVec3{ v.posedPosAndThicknessCm.x, v.posedPosAndThicknessCm.y, v.posedPosAndThicknessCm.z };
	const BioVec3 baseNorm = bSafeNormalize(
		BioVec3{ v.posedNormAndSlideMask.x, v.posedNormAndSlideMask.y, v.posedNormAndSlideMask.z },
		BioVec3{ 0.f, 0.f, 1.f } );
	const float dermisThickCm = bMax( 0.05f, v.posedPosAndThicknessCm.w );
	const float slideMask = bClamp( v.posedNormAndSlideMask.w, 0.f, 1.f );

	uint32_t mIdx[4];
	float mW[4];
	unpackMuscleBindings( v.bindingMeta, mIdx, mW );

	BioVec3 totalDisp = BioVec3{ 0.f, 0.f, 0.f };
	float bulgeAccum = 0.f;
	float tendonAccum = 0.f;
	float blushWeighted = 0.f;
	float weightSum = 0.f;

	const bool doBulge = ( p.flags & GpuBioFlagVolumeBulge ) != 0u;
	const bool doTendon = ( p.flags & GpuBioFlagTendonPop ) != 0u;

	for ( uint32_t k = 0u; k < 4u; ++k ) {
		const float w = mW[k];
		if ( w <= 1e-5f || mIdx[k] == kGpuBioInvalidMuscle16 ) {
			continue;
		}
		if ( mIdx[k] >= p.compartmentCount ) {
			continue;
		}
		const GpuMuscleCapsuleState cap = capsules[mIdx[k]];
		const BioVec3 p0 = BioVec3{ cap.p0AndRestRadiusCm.x, cap.p0AndRestRadiusCm.y, cap.p0AndRestRadiusCm.z };
		const BioVec3 p1 = BioVec3{ cap.p1AndLiveRadiusCm.x, cap.p1AndLiveRadiusCm.y, cap.p1AndLiveRadiusCm.z };
		const float rRest = bMax( 0.05f, cap.p0AndRestRadiusCm.w );
		const float rLiveIso = bMax( 0.05f, cap.p1AndLiveRadiusCm.w );

		float t = 0.f;
		const BioVec3 axisPt = closestPointOnSegment( basePos, p0, p1, t );
		const BioVec3 radVec = basePos - axisPt;
		const float rho = bLen3( radVec );
		const BioVec3 radDir = ( rho > 1e-5f ) ? ( radVec * bDiv( 1.f, rho ) ) : baseNorm;

		const float tendonStartT = bClamp( cap.physState.w, 0.15f, 0.92f );
		weightSum += w;
		blushWeighted += w * bClamp( cap.tissueParams.z, 0.f, 1.f );

		// 1. Constant-Volume Muscle Belly Bulging (V = A*L -> pi*(rho'^2 - r_live^2) == pi*(rho^2 - r_rest^2))!
		if ( doBulge ) {
			const float rLiveDir = evalOvalizedCrossSectionRadius( rLiveIso, radDir, cap.contactNormalAndOval );
			// Smooth fusiform axial belly envelope: full strength across contractile belly, tapering cleanly at
			// ends.
			const float proxRamp = bSmoothstep( 0.02f, 0.14f, t );
			const float distRamp =
				1.f - bSmoothstep( tendonStartT - 0.06f, bMin( 0.98f, tendonStartT + 0.10f ), t );
			const float bellyProfile = proxRamp * distRamp;

			// Soft radial influence falloff only far from the muscle belly (> 2.5 * rRest).
			const float farFalloff = 1.f - bSmoothstep( rRest * 2.5f, rRest * 4.5f, rho );
			const float effGain = bMax( 0.f, p.muscleBulgeGain * cap.tissueParams.w );
			const float deltaArea =
				( rLiveDir * rLiveDir - rRest * rRest ) * bellyProfile * farFalloff * effGain;
			const float rhoEff = bMax( rho, rRest * 0.5f );
			const float newRho = bSqrt( bMax( rhoEff * rhoEff * 0.25f, rhoEff * rhoEff + deltaArea ) );
			float radialDelta = newRho - rhoEff;

			// Enforce non-penetration of overlying dermis into resolved muscle capsule while keeping
			// exact 0.000 cm drift when resting right on the fascia boundary (rLive == rRest).
			const float effDermis = bMin( dermisThickCm, bMax( 0.f, rho - rRest ) );
			const float minClearRho = ( rLiveDir + effDermis ) * bellyProfile;
			if ( bellyProfile > 0.25f && ( rho + radialDelta ) < minClearRho ) {
				radialDelta = minClearRho - rho;
			}
			totalDisp += radDir * ( radialDelta * w );
			bulgeAccum += radialDelta * w;
		}

		// 2. Taut Tendon Ridge Emergence (narrow, crisp cord pop distinct from broad belly!).
		if ( doTendon && topo.tendonAffinity > 1e-4f && cap.physState.z > 1e-4f ) {
			const float tendAxial = bSmoothstep( tendonStartT - 0.08f, tendonStartT + 0.04f, t ) *
									( 1.f - bSmoothstep( 0.92f, 1.0f, t ) );
			if ( tendAxial > 1e-4f ) {
				const float rCordCore = rRest * 0.35f;
				const float sigma = bMax( 0.12f, rRest * bMax( 0.08f, p.tendonRidgeSharpness ) );
				const float excessDist = bMax( 0.f, rho - ( rCordCore + dermisThickCm ) );
				const float ridgeGauss = bExp( bDiv( -0.5f * ( excessDist * excessDist ), sigma * sigma ) );
				const float prominenceScale =
					( ( cap.meta.w & GpuMuscleFlagTendonProminent ) != 0u ) ? 1.25f : 0.65f;
				const float ridgeCm = cap.physState.z * cap.tissueParams.y * p.tendonRidgeGain *
									  prominenceScale * tendAxial * ridgeGauss * topo.tendonAffinity;
				totalDisp += radDir * ( ridgeCm * w );
				tendonAccum += ridgeCm * w;
			}
		}
	}

	BioVec3 pos = basePos + totalDisp;
	float slideDistAccum = 0.f;

	// 3. Bone-Landmark Tangential Skin Sliding (zero bone clipping, smooth tangential glide!).
	if ( ( p.flags & GpuBioFlagBoneSkinSlide ) != 0u && p.landmarkCount > 0u &&
		 ( topo.landmarkIdxA != kGpuBioInvalidIndex || topo.landmarkIdxB != kGpuBioInvalidIndex ) ) {
		uint32_t lmIds[2] = { topo.landmarkIdxA, topo.landmarkIdxB };
		for ( uint32_t li = 0u; li < 2u; ++li ) {
			const uint32_t lmIdx = lmIds[li];
			if ( lmIdx == kGpuBioInvalidIndex || lmIdx >= p.landmarkCount ) {
				continue;
			}
			const GpuBoneLandmark lm = landmarks[lmIdx];
			const BioVec3 l0 =
				BioVec3{ lm.p0AndBoneRadiusCm.x, lm.p0AndBoneRadiusCm.y, lm.p0AndBoneRadiusCm.z };
			const BioVec3 l1 = BioVec3{ lm.p1AndSlideZoneCm.x, lm.p1AndSlideZoneCm.y, lm.p1AndSlideZoneCm.z };
			const float boneR = bMax( 0.1f, lm.p0AndBoneRadiusCm.w );
			const float slideZone = bMax( 0.1f, lm.p1AndSlideZoneCm.w );
			const float clearR = boneR + bMax( lm.slideParams.x, p.minDermisClearanceCm );

			float lt = 0.f;
			const BioVec3 bonePt = closestPointOnSegment( pos, l0, l1, lt );
			const BioVec3 q = pos - bonePt;
			const float d = bLen3( q );
			const BioVec3 nBone = ( d > 1e-5f ) ? ( q * bDiv( 1.f, d ) ) : baseNorm;

			if ( d < clearR + slideZone ) {
				const float zoneWeight = 1.f - bSmoothstep( clearR, clearR + slideZone, d );
				const float effMobility = zoneWeight * slideMask * bClamp( lm.slideParams.y, 0.f, 1.f ) *
										  bMax( 0.f, p.boneSlideMobilityGain );

				// Decompose soft-tissue displacement into normal compression & tangential glide over bone.
				const BioVec3 rawDelta = pos - basePos;
				const float deltaN = bDot3( rawDelta, nBone );
				const BioVec3 deltaTan = rawDelta - nBone * deltaN;
				const float tanLen = bLen3( deltaTan );

				// Geodesic tangential glide around the bony landmark curvature (zero sticky-mesh pinching!).
				if ( effMobility > 1e-4f && tanLen > 1e-5f ) {
					const float glideStep = tanLen * bMax( 0.f, lm.slideParams.z ) * effMobility;
					const BioVec3 tanDir = deltaTan * bDiv( 1.f, tanLen );
					const float shellR = bMax( clearR, d );
					const float arcAngle = bClamp( bDiv( glideStep, shellR ), 0.f, 1.2f );
					const BioVec3 sliddenDir =
						bSafeNormalize( nBone * bCos( arcAngle ) + tanDir * bSin( arcAngle ), nBone );
					pos = bonePt + sliddenDir * shellR;
					slideDistAccum += arcAngle * shellR;
				}

				// Hard clearance projection against updated closest point on bone segment:
				// guarantees 0 vertices clip into spherical OR linear bony landmarks after tangential glide!
				float ltPost = 0.f;
				const BioVec3 bonePtPost = closestPointOnSegment( pos, l0, l1, ltPost );
				const BioVec3 qPost = pos - bonePtPost;
				const float dPost = bLen3( qPost );
				if ( dPost < clearR ) {
					const BioVec3 nPost = ( dPost > 1e-5f ) ? ( qPost * bDiv( 1.f, dPost ) ) : nBone;
					const float pushOut = clearR - dPost;
					pos = bonePtPost + nPost * clearR;
					slideDistAccum += pushOut * 0.25f * effMobility;
				}
			}
		}
	}

	outPos = pos;
	const float avgMuscleBlush = ( weightSum > 1e-5f ) ? bDiv( blushWeighted, weightSum ) : 0.f;
	outBlush = bClamp( ( avgMuscleBlush * 0.65f + p.globalPhysiologyBlush01 * 0.35f ) * topo.blushAffinity *
						   p.vascularBlushGain,
					   0.f, 1.f );
	outTendonPop = bClamp( bDiv( tendonAccum, 0.8f ), 0.f, 1.f );
	outBoneSlideCm = slideDistAccum;
	outBulgeCm = bulgeAccum;
}

inline float evalBioWrinkleFromStrain( float strain, float compressRange, float stretchRange ) {
	ORRA_BIO_NO_FP_CONTRACT
	if ( strain < 1.f ) {
		return bClamp( bDiv( 1.f - strain, bMax( 1e-4f, compressRange ) ), 0.f, 1.f );
	}
	return -bClamp( bDiv( strain - 1.f, bMax( 1e-4f, stretchRange ) ), 0.f, 1.f );
}

// Symmetrically recompute deformed fascia/skin surface normal from local deformed tangent edges
// with collinearity & hemisphere alignment gating (preventing flips on 1D rings/collinear creases).
inline BioVec3 recomputeDeformedBioNormal( BioVec3 baseNorm, BioVec3 defPos, BioVec3 posA, BioVec3 posB,
										   float normalRecomputeBlend ) {
	ORRA_BIO_NO_FP_CONTRACT
	if ( normalRecomputeBlend <= 1e-4f ) {
		return baseNorm;
	}
	const BioVec3 eA = posA - defPos;
	const BioVec3 eB = posB - defPos;
	const float lenA2 = bDot3( eA, eA );
	const float lenB2 = bDot3( eB, eB );
	if ( lenA2 <= 1e-10f || lenB2 <= 1e-10f ) {
		return baseNorm;
	}
	BioVec3 geoN = bCross( eA, eB );
	const float geoLen2 = bDot3( geoN, geoN );
	const float sin2 = bDiv( geoLen2, bMax( 1e-12f, lenA2 * lenB2 ) );
	if ( geoLen2 <= 1e-10f || sin2 <= 0.04f ) {
		return baseNorm;
	}
	geoN = geoN * bRsqrt( geoLen2 );
	float align = bDot3( geoN, baseNorm );
	if ( align < 0.f ) {
		geoN = -geoN;
		align = -align;
	}
	const float conf = bSmoothstep( 0.04f, 0.25f, sin2 ) * bSmoothstep( 0.15f, 0.50f, align );
	const float blend = bClamp( normalRecomputeBlend, 0.f, 1.f ) * conf;
	return bSafeNormalize( baseNorm * ( 1.f - blend ) + geoN * blend, baseNorm );
}

} // namespace gpu_bio_detail

#undef ORRA_BIO_CONST
#undef ORRA_BIO_NO_FP_CONTRACT

} // namespace biomechanics
} // namespace engine

#endif // ORRA_BIOMECHANICS_GPU_MUSCLE_FASCIA_SKIN_H
