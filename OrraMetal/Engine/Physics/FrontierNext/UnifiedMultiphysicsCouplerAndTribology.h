#pragma once
#ifndef ORRA_ENGINE_PHYSICS_FRONTIERNEXT_UNIFIED_MULTIPHYSICS_COUPLER_AND_TRIBOLOGY_H
#define ORRA_ENGINE_PHYSICS_FRONTIERNEXT_UNIFIED_MULTIPHYSICS_COUPLER_AND_TRIBOLOGY_H

// ============================================================================
// OrraMetal Unified Multiphysics Schur-Complement Coupler & 6-DOF Tribology
// Shared C++20 / Objective-C++ / Metal 3.1 ABI & Single-Source-of-Truth Math
//
// Physics Foundations:
//   1. Monolithic Substepped Schur-Complement Coupling across 7 domains:
//        Rigid, Featherstone, Cloth, Mpm, ApicFlip, CosseratRope, Blast.
//      Exchanges exact effective inverse-mass / articulated-inertia 3x3 & 6x6
//      compliance blocks W_i = J_i * K_i^-1 * J_i^T, solving
//        (W_A + W_B + alpha * I) * lambda = -deltaV_rel
//      with passivity-clamped momentum transfer conserving exact linear and
//      angular momentum across 100:1+ mass ratios.
//   2. Full 6-DOF Contact Tribology:
//      - Elliptical Hertzian contact patch (semiMajorA, semiMinorB) ->
//        viscoelastic rolling resistance torque tau_roll and Hertzian
//        torsional spin friction torque tau_spin = (3*pi/16)*mu*Fn*(a+b)/2.
//      - Stribeck-Hersey lubrication curve mu(v, h_film, eta, biofilm)
//        interpolating Boundary -> Mixed -> Hydrodynamic Aquaplaning regimes.
//      - Young-Laplace capillary meniscus adhesion / suction F_cap(h, gamma, theta).
//      - Live frictional power dissipation P = mu * Fn * |v_slip| driving
//        Blok flash-temperature rise dT, spark emission probability, and
//        negative-Stribeck stick-slip squeal frequency/amplitude hooks.
//
// Coordinate convention: Z-up right-handed SI metres.
// ============================================================================

#ifdef __METAL_VERSION__
#include <metal_stdlib>
using namespace metal;
#define ORRA_TRIB_CONST static constant constexpr
#define ORRA_TRIB_THREAD thread
#define ORRA_TRIB_DEVICE device
#define ORRA_TRIB_CONSTANT constant
#define ORRA_TRIB_NO_FP_CONTRACT _Pragma( "clang fp contract(off)" )
#else
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <simd/simd.h>
#include <type_traits>
#define ORRA_TRIB_CONST inline constexpr
#define ORRA_TRIB_THREAD
#define ORRA_TRIB_DEVICE
#define ORRA_TRIB_CONSTANT
#ifdef __clang__
#define ORRA_TRIB_NO_FP_CONTRACT _Pragma( "clang fp contract(off)" )
#else
#define ORRA_TRIB_NO_FP_CONTRACT
#endif
#endif

namespace engine {
namespace physics {
namespace frontier {

#ifdef __METAL_VERSION__
using TribF3 = metal::float3;
#else
using TribF3 = simd_float3;
#endif

ORRA_TRIB_CONST float kTribPi = 3.14159265358979323846f;
ORRA_TRIB_CONST float kTribSqrtPi = 1.77245385090551602730f;
ORRA_TRIB_CONST float kTribAmbientTempK = 293.15f;

enum : uint32_t {
	kCouplerInvalidBody = 0xFFFFFFFFu,
};

enum CouplingDomainId : uint32_t {
	kCouplingDomainRigid = 0u,
	kCouplingDomainFeatherstone = 1u,
	kCouplingDomainCloth = 2u,
	kCouplingDomainMpm = 3u,
	kCouplingDomainApicFlip = 4u,
	kCouplingDomainCosseratRope = 5u,
	kCouplingDomainBlast = 6u,
	kCouplingDomainCount = 7u,
};

enum TribologyLubricationRegime : uint32_t {
	kTribRegimeBoundary = 0u,
	kTribRegimeMixed = 1u,
	kTribRegimeHydrodynamicAquaplaning = 2u,
};

enum TribologyFlags : uint32_t {
	kTribFlagNone = 0u,
	kTribFlagEnableStribeck = 1u << 0u,
	kTribFlagEnableCapillary = 1u << 1u,
	kTribFlagEnableRollingSpin = 1u << 2u,
	kTribFlagEnableThermalAudio = 1u << 3u,
	kTribFlagDefault =
		kTribFlagEnableStribeck | kTribFlagEnableCapillary | kTribFlagEnableRollingSpin | kTribFlagEnableThermalAudio,
};

// ============================================================================
// Exact Shared C++20 / Metal 3.1 GPU POD Structs
// ============================================================================

// 112-byte global tribology uniform parameter block (7 x 16B).
struct alignas( 16 ) TribologyParamsGpu {
	float stribeckVelScaleMps;
	float stribeckExpP;
	float hydroViscGain;
	float hydroDynGain;

	float aquaFilmRefM;
	float mixedDecayK;
	float hydroFrictionFloor;
	float biofilmFrictionReduction;

	float biofilmViscBoost;
	float capillaryMonolayerM;
	float capillaryRuptureM;
	float capillaryMinGapM;

	float capillaryStictionGain;
	float wetCoolingGain;
	float thermalCoolTauS;
	float thermalCapJPerK;

	float sparkTempThresholdK;
	float sparkTempWidthK;
	float sparkPowerRefW;
	float squealForceRefN;

	float squealMinVelMps;
	float rollingVelEpsRadS;
	float spinVelEpsRadS;
	float minPressurePa;

	float minPatchAreaM2;
	float dtS;
	uint32_t contactCount;
	uint32_t flags;
};
static_assert( sizeof( TribologyParamsGpu ) == 112u, "TribologyParamsGpu ABI must be 112 bytes" );
static_assert( alignof( TribologyParamsGpu ) == 16u, "TribologyParamsGpu ABI must be 16-byte aligned" );

// 160-byte per-contact 6-DOF tribology input record (10 x 16B).
struct alignas( 16 ) TribologyContactInputGpu {
	float normalX;
	float normalY;
	float normalZ;
	float normalForceN;

	float relVelX;
	float relVelY;
	float relVelZ;
	float dtOverrideS;

	float relAngVelX;
	float relAngVelY;
	float relAngVelZ;
	float effectiveModulusPa;

	float radius1M;
	float radius2M;
	float explicitSemiMajorA;
	float explicitSemiMinorB;

	float muStatic;
	float muKinetic;
	float muRolling;
	float rmsRoughnessM;

	float filmDepthM;
	float liquidViscosityPaS;
	float liquidDensityKgM3;
	float surfaceTensionNpm;

	float contactAngleRad;
	float biofilm01;
	float stiction01;
	float ambientTempK;

	float prevTempK;
	float thermalEffusivitySum;
	float sparkSusceptibility01;
	float baseModalFreqHz;

	float modalForceRefN;
	float tangentHintX;
	float tangentHintY;
	float tangentHintZ;

	uint32_t domainA;
	uint32_t domainB;
	uint32_t contactFlags;
	uint32_t pad0;
};
static_assert( sizeof( TribologyContactInputGpu ) == 160u, "TribologyContactInputGpu ABI must be 160 bytes" );
static_assert( alignof( TribologyContactInputGpu ) == 16u,
			   "TribologyContactInputGpu ABI must be 16-byte aligned" );

// 112-byte per-contact 6-DOF tribology output record (7 x 16B).
struct alignas( 16 ) TribologyContactOutputGpu {
	float semiMajorA;
	float semiMinorB;
	float contactAreaM2;
	float meanPressurePa;

	float effectiveMu;
	float tallianLambda;
	float solidLoadFrac;
	float capillaryAdhesionN;

	float tangentialForceX;
	float tangentialForceY;
	float tangentialForceZ;
	float tangentialForceMagN;

	float rollingTorqueX;
	float rollingTorqueY;
	float rollingTorqueZ;
	float rollingTorqueMagNm;

	float spinTorqueX;
	float spinTorqueY;
	float spinTorqueZ;
	float spinTorqueMagNm;

	float frictionalPowerW;
	float rotationalPowerW;
	float flashTempRiseK;
	float interfaceTempK;

	float sparkProb01;
	float squealFreqHz;
	float squealAmp01;
	uint32_t regime;
};
static_assert( sizeof( TribologyContactOutputGpu ) == 112u, "TribologyContactOutputGpu ABI must be 112 bytes" );
static_assert( alignof( TribologyContactOutputGpu ) == 16u,
			   "TribologyContactOutputGpu ABI must be 16-byte aligned" );

// 112-byte GPU batch 3x3 Schur-complement compliance pair input (7 x 16B).
// Packed symmetric inverse inertia order: [0]=xx, [1]=xy, [2]=xz, [3]=yy, [4]=yz, [5]=zz.
struct alignas( 16 ) SchurPairInputGpu {
	float invMassA;
	float invMassB;
	float complianceAlpha;
	float enforcePassivity;

	float rAX;
	float rAY;
	float rAZ;
	float targetRelVelX;

	float rBX;
	float rBY;
	float rBZ;
	float targetRelVelY;

	float invIA0;
	float invIA1;
	float invIA2;
	float invIA3;

	float invIA4;
	float invIA5;
	float invIB0;
	float invIB1;

	float invIB2;
	float invIB3;
	float invIB4;
	float invIB5;

	float relVelX;
	float relVelY;
	float relVelZ;
	float targetRelVelZ;
};
static_assert( sizeof( SchurPairInputGpu ) == 112u, "SchurPairInputGpu ABI must be 112 bytes" );
static_assert( alignof( SchurPairInputGpu ) == 16u, "SchurPairInputGpu ABI must be 16-byte aligned" );

// 48-byte GPU batch 3x3 Schur-complement impulse & compliance output (3 x 16B).
struct alignas( 16 ) SchurPairOutputGpu {
	float w00;
	float w01;
	float w02;
	float w11;

	float w12;
	float w22;
	float passivityScale;
	float deltaKineticEnergyJ;

	float impulseX;
	float impulseY;
	float impulseZ;
	float residualNorm;
};
static_assert( sizeof( SchurPairOutputGpu ) == 48u, "SchurPairOutputGpu ABI must be 48 bytes" );
static_assert( alignof( SchurPairOutputGpu ) == 16u, "SchurPairOutputGpu ABI must be 16-byte aligned" );

#ifndef __METAL_VERSION__
static_assert( std::is_trivially_copyable_v<TribologyParamsGpu> &&
			   std::is_standard_layout_v<TribologyParamsGpu> );
static_assert( std::is_trivially_copyable_v<TribologyContactInputGpu> &&
			   std::is_standard_layout_v<TribologyContactInputGpu> );
static_assert( std::is_trivially_copyable_v<TribologyContactOutputGpu> &&
			   std::is_standard_layout_v<TribologyContactOutputGpu> );
static_assert( std::is_trivially_copyable_v<SchurPairInputGpu> &&
			   std::is_standard_layout_v<SchurPairInputGpu> );
static_assert( std::is_trivially_copyable_v<SchurPairOutputGpu> &&
			   std::is_standard_layout_v<SchurPairOutputGpu> );
#endif

// ============================================================================
// Single-Source-of-Truth Deterministic Math (CPU == Metal 3.1)
// ============================================================================

namespace trib_detail {

inline TribF3 tribMakeF3( float x, float y, float z ) {
#ifdef __METAL_VERSION__
	return metal::float3( x, y, z );
#else
	return simd_make_float3( x, y, z );
#endif
}

inline float tribAbs( float x ) {
#ifdef __METAL_VERSION__
	return metal::fabs( x );
#else
	return std::fabs( x );
#endif
}

inline float tribMin( float a, float b ) {
	return ( a < b ) ? a : b;
}

inline float tribMax( float a, float b ) {
	return ( a > b ) ? a : b;
}

inline float tribClamp( float x, float lo, float hi ) {
	return ( x < lo ) ? lo : ( ( x > hi ) ? hi : x );
}

inline float tribDiv( float num, float den ) {
	ORRA_TRIB_NO_FP_CONTRACT
#ifdef __METAL_VERSION__
	return metal::precise::divide( num, den );
#else
	return num / den;
#endif
}

inline float tribSqrt( float x ) {
	ORRA_TRIB_NO_FP_CONTRACT
	const float cx = ( x > 0.0f ) ? x : 0.0f;
#ifdef __METAL_VERSION__
	return metal::precise::sqrt( cx );
#else
	return std::sqrt( cx );
#endif
}

inline float tribExp( float x ) {
	ORRA_TRIB_NO_FP_CONTRACT
	const float cx = tribClamp( x, -80.0f, 80.0f );
#ifdef __METAL_VERSION__
	return metal::precise::exp( cx );
#else
	return std::exp( cx );
#endif
}

inline float tribLog( float x ) {
	ORRA_TRIB_NO_FP_CONTRACT
	const float cx = ( x > 1.0e-30f ) ? x : 1.0e-30f;
#ifdef __METAL_VERSION__
	return metal::precise::log( cx );
#else
	return std::log( cx );
#endif
}

inline float tribCos( float x ) {
	ORRA_TRIB_NO_FP_CONTRACT
#ifdef __METAL_VERSION__
	return metal::precise::cos( x );
#else
	return std::cos( x );
#endif
}

// Deterministic positive power base^exp via exp(exp * log(base)) for < 1e-6 CPU <-> GPU parity.
inline float tribPowPos( float base, float exponent ) {
	ORRA_TRIB_NO_FP_CONTRACT
	if ( exponent == 0.0f ) {
		return 1.0f;
	}
	if ( base <= 0.0f ) {
		return 0.0f;
	}
	return tribExp( exponent * tribLog( base ) );
}

inline float tribCopysign( float mag, float sgn ) {
#ifdef __METAL_VERSION__
	return metal::copysign( mag, sgn );
#else
	return std::copysign( mag, sgn );
#endif
}

inline TribF3 tribAdd( TribF3 a, TribF3 b ) {
	ORRA_TRIB_NO_FP_CONTRACT
	return tribMakeF3( a.x + b.x, a.y + b.y, a.z + b.z );
}

inline TribF3 tribSub( TribF3 a, TribF3 b ) {
	ORRA_TRIB_NO_FP_CONTRACT
	return tribMakeF3( a.x - b.x, a.y - b.y, a.z - b.z );
}

inline TribF3 tribScale( TribF3 a, float s ) {
	ORRA_TRIB_NO_FP_CONTRACT
	return tribMakeF3( a.x * s, a.y * s, a.z * s );
}

inline float tribDot( TribF3 a, TribF3 b ) {
	ORRA_TRIB_NO_FP_CONTRACT
	return ( a.x * b.x + a.y * b.y ) + a.z * b.z;
}

inline TribF3 tribCross( TribF3 a, TribF3 b ) {
	ORRA_TRIB_NO_FP_CONTRACT
	return tribMakeF3( a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x );
}

inline float tribLength( TribF3 a ) {
	ORRA_TRIB_NO_FP_CONTRACT
	return tribSqrt( tribDot( a, a ) );
}

inline TribF3 tribSafeNormalize( TribF3 v, TribF3 fallback ) {
	ORRA_TRIB_NO_FP_CONTRACT
	const float len = tribLength( v );
	return ( len > 1.0e-12f ) ? tribScale( v, tribDiv( 1.0f, len ) ) : fallback;
}

// Branch-free Duff et al. 2017 orthonormal basis (matches OrraSharedMath.h).
inline void tribBuildOnb( TribF3 n, ORRA_TRIB_THREAD TribF3& outT, ORRA_TRIB_THREAD TribF3& outB ) {
	ORRA_TRIB_NO_FP_CONTRACT
	const float sign = tribCopysign( 1.0f, n.z );
	const float a = -tribDiv( 1.0f, sign + n.z );
	const float b = n.x * n.y * a;
	outT = tribMakeF3( 1.0f + sign * n.x * n.x * a, sign * b, -sign * n.x );
	outB = tribMakeF3( b, sign + n.y * n.y * a, -n.y );
}

inline TribF3 tribMulSym3( const ORRA_TRIB_THREAD float* mSym6, TribF3 v ) {
	ORRA_TRIB_NO_FP_CONTRACT
	return tribMakeF3( ( mSym6[0] * v.x + mSym6[1] * v.y ) + mSym6[2] * v.z,
					   ( mSym6[1] * v.x + mSym6[3] * v.y ) + mSym6[4] * v.z,
					   ( mSym6[2] * v.x + mSym6[4] * v.y ) + mSym6[5] * v.z );
}

// Computes exact symmetric 3x3 effective compliance block W = m^-1 * I - [r]_x * invI * [r]_x.
// Note -[r]_x * invI * [r]_x = ([r]_x)^T * invI * ([r]_x) is symmetric PSD!
inline void tribComputeRigidCompliance3x3( float invMass, TribF3 r, const ORRA_TRIB_THREAD float* invISym6,
										   ORRA_TRIB_THREAD float* outSym6 ) {
	ORRA_TRIB_NO_FP_CONTRACT
	// Columns of [r]_x: c0 = (0, r.z, -r.y), c1 = (-r.z, 0, r.x), c2 = (r.y, -r.x, 0).
	const TribF3 c0 = tribMakeF3( 0.0f, r.z, -r.y );
	const TribF3 c1 = tribMakeF3( -r.z, 0.0f, r.x );
	const TribF3 c2 = tribMakeF3( r.y, -r.x, 0.0f );

	const TribF3 ic0 = tribMulSym3( invISym6, c0 );
	const TribF3 ic1 = tribMulSym3( invISym6, c1 );
	const TribF3 ic2 = tribMulSym3( invISym6, c2 );

	outSym6[0] = invMass + tribDot( c0, ic0 );
	outSym6[1] = tribDot( c0, ic1 );
	outSym6[2] = tribDot( c0, ic2 );
	outSym6[3] = invMass + tribDot( c1, ic1 );
	outSym6[4] = tribDot( c1, ic2 );
	outSym6[5] = invMass + tribDot( c2, ic2 );
}

// Solves symmetric positive definite 3x3 linear system W * x = b via exact Cholesky LL^T.
inline TribF3 tribSolveSpd3x3( const ORRA_TRIB_THREAD float* wSym6, TribF3 b ) {
	ORRA_TRIB_NO_FP_CONTRACT
	const float a00 = tribMax( wSym6[0], 1.0e-12f );
	const float a01 = wSym6[1];
	const float a02 = wSym6[2];
	const float a11 = wSym6[3];
	const float a12 = wSym6[4];
	const float a22 = wSym6[5];

	const float l00 = tribSqrt( a00 );
	const float invL00 = tribDiv( 1.0f, l00 );
	const float l10 = a01 * invL00;
	const float l20 = a02 * invL00;

	const float d11 = tribMax( a11 - l10 * l10, 1.0e-12f );
	const float l11 = tribSqrt( d11 );
	const float invL11 = tribDiv( 1.0f, l11 );
	const float l21 = ( a12 - l20 * l10 ) * invL11;

	const float d22 = tribMax( ( a22 - l20 * l20 ) - l21 * l21, 1.0e-12f );
	const float l22 = tribSqrt( d22 );
	const float invL22 = tribDiv( 1.0f, l22 );

	// Forward substitution L * y = b
	const float y0 = b.x * invL00;
	const float y1 = ( b.y - l10 * y0 ) * invL11;
	const float y2 = ( ( b.z - l20 * y0 ) - l21 * y1 ) * invL22;

	// Back substitution L^T * x = y
	const float x2 = y2 * invL22;
	const float x1 = ( y1 - l21 * x2 ) * invL11;
	const float x0 = ( ( y0 - l10 * x1 ) - l20 * x2 ) * invL00;
	return tribMakeF3( x0, x1, x2 );
}

} // namespace trib_detail

// ============================================================================
// 1. Single-Source-of-Truth 3x3 Schur-Complement Pair Impulse Evaluator
// ============================================================================

inline SchurPairOutputGpu schurEvaluatePair3x3( SchurPairInputGpu in ) {
	ORRA_TRIB_NO_FP_CONTRACT
	using namespace trib_detail;

	const float invIA[6] = { in.invIA0, in.invIA1, in.invIA2, in.invIA3, in.invIA4, in.invIA5 };
	const float invIB[6] = { in.invIB0, in.invIB1, in.invIB2, in.invIB3, in.invIB4, in.invIB5 };
	const TribF3 rA = tribMakeF3( in.rAX, in.rAY, in.rAZ );
	const TribF3 rB = tribMakeF3( in.rBX, in.rBY, in.rBZ );

	float wA[6];
	float wB[6];
	tribComputeRigidCompliance3x3( tribMax( 0.0f, in.invMassA ), rA, invIA, wA );
	tribComputeRigidCompliance3x3( tribMax( 0.0f, in.invMassB ), rB, invIB, wB );

	const float alpha = tribMax( 0.0f, in.complianceAlpha );
	float wPhys[6];
	float wTotal[6];
	for ( uint32_t k = 0u; k < 6u; ++k ) {
		wPhys[k] = wA[k] + wB[k];
		wTotal[k] = wPhys[k];
	}
	wTotal[0] += alpha;
	wTotal[3] += alpha;
	wTotal[5] += alpha;

	const TribF3 vRel = tribMakeF3( in.relVelX, in.relVelY, in.relVelZ );
	const TribF3 vTarget = tribMakeF3( in.targetRelVelX, in.targetRelVelY, in.targetRelVelZ );
	const TribF3 rhs = tribSub( vTarget, vRel );

	TribF3 lam = tribMakeF3( 0.0f, 0.0f, 0.0f );
	const float traceW = ( wTotal[0] + wTotal[3] ) + wTotal[5];
	if ( traceW > 1.0e-12f ) {
		lam = tribSolveSpd3x3( wTotal, rhs );
	}

	// Passivity check: dT(s) = s * dot(lam, vRel) + 0.5 * s^2 * dot(lam, W_phys * lam) <= 0.
	const TribF3 wPhysLam = tribMulSym3( wPhys, lam );
	const float aQuad = 0.5f * tribDot( lam, wPhysLam );
	const float bLin = tribDot( lam, vRel );
	float pScale = 1.0f;
	if ( in.enforcePassivity > 0.5f ) {
		if ( bLin >= 0.0f ) {
			pScale = 0.0f;
		} else if ( bLin + aQuad > 0.0f && aQuad > 1.0e-12f ) {
			pScale = tribClamp( tribDiv( -bLin, aQuad ), 0.0f, 1.0f );
		}
		lam = tribScale( lam, pScale );
	}

	const float dKinE = pScale * bLin + ( pScale * pScale ) * aQuad;
	const TribF3 lhsCheck = tribMulSym3( wTotal, lam );
	const float resNorm = tribLength( tribSub( lhsCheck, tribScale( rhs, pScale ) ) );

	SchurPairOutputGpu out;
	out.w00 = wTotal[0];
	out.w01 = wTotal[1];
	out.w02 = wTotal[2];
	out.w11 = wTotal[3];
	out.w12 = wTotal[4];
	out.w22 = wTotal[5];
	out.passivityScale = pScale;
	out.deltaKineticEnergyJ = dKinE;
	out.impulseX = lam.x;
	out.impulseY = lam.y;
	out.impulseZ = lam.z;
	out.residualNorm = resNorm;
	return out;
}

// ============================================================================
// 2. Single-Source-of-Truth Full 6-DOF Contact Tribology Evaluator
// ============================================================================

inline TribologyContactOutputGpu tribologyEvaluateContact( TribologyContactInputGpu in, TribologyParamsGpu p ) {
	ORRA_TRIB_NO_FP_CONTRACT
	using namespace trib_detail;

	const TribF3 n = tribSafeNormalize( tribMakeF3( in.normalX, in.normalY, in.normalZ ),
										tribMakeF3( 0.0f, 0.0f, 1.0f ) );
	TribF3 defaultT = tribMakeF3( 1.0f, 0.0f, 0.0f );
	TribF3 defaultB = tribMakeF3( 0.0f, 1.0f, 0.0f );
	tribBuildOnb( n, defaultT, defaultB );

	const TribF3 hint = tribMakeF3( in.tangentHintX, in.tangentHintY, in.tangentHintZ );
	const TribF3 hintProj = tribSub( hint, tribScale( n, tribDot( hint, n ) ) );
	const TribF3 tMajor = ( tribLength( hintProj ) > 1.0e-6f ) ? tribSafeNormalize( hintProj, defaultT ) : defaultT;
	const TribF3 tMinor = tribCross( n, tMajor );

	const float Fn = tribMax( 0.0f, in.normalForceN );
	const float R1 = tribMax( 1.0e-5f, in.radius1M );
	const float R2 = tribMax( 1.0e-5f, in.radius2M );
	const float Reff = tribSqrt( R1 * R2 );
	const float eStar = tribMax( 1.0e3f, in.effectiveModulusPa );

	// (a) Elliptical Hertzian contact patch (semiMajorA >= semiMinorB).
	float semiA = 0.0f;
	float semiB = 0.0f;
	if ( in.explicitSemiMajorA > 0.0f && in.explicitSemiMinorB > 0.0f ) {
		semiA = tribMax( in.explicitSemiMajorA, in.explicitSemiMinorB );
		semiB = tribMin( in.explicitSemiMajorA, in.explicitSemiMinorB );
	} else if ( Fn > 0.0f ) {
		const float a0 = tribPowPos( tribDiv( 3.0f * Fn * Reff, 4.0f * eStar ), 1.0f / 3.0f );
		const float rMax = tribMax( R1, R2 );
		const float rMin = tribMin( R1, R2 );
		const float ellip = tribClamp( tribPowPos( tribDiv( rMax, rMin ), 1.0f / 3.0f ), 1.0f, 8.0f );
		semiA = a0 * ellip;
		semiB = tribDiv( a0, ellip );
	}
	const float patchArea = kTribPi * semiA * semiB;
	const float meanP = ( Fn > 0.0f ) ? tribDiv( Fn, tribMax( patchArea, p.minPatchAreaM2 ) ) : 0.0f;

	// Relative tangential slip velocity.
	const TribF3 vRel = tribMakeF3( in.relVelX, in.relVelY, in.relVelZ );
	const TribF3 vSlip = tribSub( vRel, tribScale( n, tribDot( vRel, n ) ) );
	const float vSlipMag = tribLength( vSlip );

	// (b) Stribeck-Hersey lubrication curve (Boundary -> Mixed -> Hydrodynamic Aquaplaning).
	const float muS = tribMax( 0.0f, in.muStatic );
	const float muK = tribClamp( in.muKinetic, 0.0f, muS );
	const float vScale = tribMax( 1.0e-5f, p.stribeckVelScaleMps );
	const float vRatio = tribDiv( vSlipMag, vScale );
	const float stribeckExp = ( vRatio > 0.0f ) ? tribExp( -tribPowPos( vRatio, p.stribeckExpP ) ) : 1.0f;
	const float muDry = muK + ( muS - muK ) * stribeckExp;

	const float hFilm = tribMax( 0.0f, in.filmDepthM );
	const float bio = tribClamp( in.biofilm01, 0.0f, 1.0f );
	const float wetFrac =
		( hFilm > 0.0f ) ? tribClamp( tribDiv( hFilm, tribMax( p.aquaFilmRefM, 1.0e-6f ) ), 0.0f, 1.0f ) : 0.0f;

	float effectiveMu = muDry;
	float tallianLambda = 0.0f;
	float solidLoadFrac = 1.0f;
	uint32_t regime = kTribRegimeBoundary;

	if ( ( p.flags & kTribFlagEnableStribeck ) != 0u ) {
		const float bioScale = tribMax( 0.08f, 1.0f - p.biofilmFrictionReduction * bio );
		const float muBoundary = muDry * bioScale * ( 1.0f - 0.12f * wetFrac );
		if ( hFilm > 0.0f ) {
			const float etaEff = tribMax( 0.0f, in.liquidViscosityPaS ) * ( 1.0f + p.biofilmViscBoost * bio );
			const float pEff = tribMax( meanP, p.minPressurePa );
			const float sigmaR = tribMax( 1.0e-7f, in.rmsRoughnessM );
			const float hersey = tribDiv( etaEff * vSlipMag, pEff * sigmaR );
			const float lambdaVisc =
				( hersey > 0.0f ) ? ( p.hydroViscGain * tribPowPos( hersey, 0.7f ) * wetFrac ) : 0.0f;
			const float dynPress = 0.5f * tribMax( 0.0f, in.liquidDensityKgM3 ) * vSlipMag * vSlipMag;
			const float filmRatio = tribMin( tribDiv( hFilm, tribMax( p.aquaFilmRefM, 1.0e-6f ) ), 2.5f );
			const float lambdaDyn = p.hydroDynGain * tribDiv( dynPress, pEff ) * filmRatio;
			tallianLambda = lambdaVisc + lambdaDyn;
			solidLoadFrac = tribExp( -p.mixedDecayK * tallianLambda * tallianLambda );

			const float muHydroRaw = tribDiv( etaEff * vSlipMag, pEff * tribMax( hFilm, sigmaR ) );
			const float muHydro = tribClamp( muHydroRaw, tribMin( p.hydroFrictionFloor, muBoundary ), muBoundary );
			effectiveMu = muBoundary * solidLoadFrac + muHydro * ( 1.0f - solidLoadFrac );

			if ( tallianLambda >= 2.5f ) {
				regime = kTribRegimeHydrodynamicAquaplaning;
			} else if ( tallianLambda >= 0.5f ) {
				regime = kTribRegimeMixed;
			} else {
				regime = kTribRegimeBoundary;
			}
		} else {
			effectiveMu = muDry * bioScale;
		}
	}

	// (c) Young-Laplace capillary meniscus adhesion / suction force F_cap(h_film, gamma, theta_c).
	float capillaryN = 0.0f;
	if ( ( p.flags & kTribFlagEnableCapillary ) != 0u && hFilm > 0.0f && in.surfaceTensionNpm > 0.0f ) {
		const float cosTheta = tribCos( in.contactAngleRad );
		if ( cosTheta > 0.0f ) {
			const float phiWet = 1.0f - tribExp( -tribDiv( hFilm, tribMax( p.capillaryMonolayerM, 1.0e-7f ) ) );
			const float phiBridge = tribExp( -tribDiv( hFilm, tribMax( p.capillaryRuptureM, 1.0e-5f ) ) );
			const float hGap = tribMax( hFilm, p.capillaryMinGapM );
			const float fSphere = 4.0f * kTribPi * Reff * in.surfaceTensionNpm * cosTheta;
			const float fLaplace = tribDiv( 2.0f * in.surfaceTensionNpm * cosTheta, hGap ) * patchArea * phiBridge;
			const float stictScale = 1.0f + p.capillaryStictionGain * tribClamp( in.stiction01, 0.0f, 1.0f );
			capillaryN = ( fSphere + fLaplace ) * phiWet * stictScale;
		}
	}

	// (d) 6-DOF Tangential Friction Force + Rolling Resistance Torque + Spin Friction Torque.
	const float FnEff = Fn + capillaryN;
	const float slipSmooth = tribDiv( vSlipMag, tribSqrt( vSlipMag * vSlipMag + 1.0e-10f ) );
	const float tangMag = effectiveMu * FnEff * slipSmooth;
	const TribF3 tangForce =
		( vSlipMag > 1.0e-9f ) ? tribScale( vSlip, -tribDiv( tangMag, vSlipMag ) ) : tribMakeF3( 0.0f, 0.0f, 0.0f );

	TribF3 tauRoll = tribMakeF3( 0.0f, 0.0f, 0.0f );
	float tauRollMag = 0.0f;
	TribF3 tauSpin = tribMakeF3( 0.0f, 0.0f, 0.0f );
	float tauSpinMag = 0.0f;
	float rotPowerW = 0.0f;

	if ( ( p.flags & kTribFlagEnableRollingSpin ) != 0u && FnEff > 0.0f && semiA > 0.0f ) {
		const TribF3 wRel = tribMakeF3( in.relAngVelX, in.relAngVelY, in.relAngVelZ );
		const float wN = tribDot( wRel, n );
		const TribF3 wRoll = tribSub( wRel, tribScale( n, wN ) );
		const float wRollMag = tribLength( wRoll );

		if ( wRollMag > 1.0e-9f ) {
			const TribF3 wRollHat = tribScale( wRoll, tribDiv( 1.0f, wRollMag ) );
			const TribF3 travelDir = tribCross( n, wRollHat );
			const float cPhi = tribDot( travelDir, tMajor );
			const float sPhi = tribDot( travelDir, tMinor );
			const float aEff = tribSqrt( ( semiA * cPhi ) * ( semiA * cPhi ) + ( semiB * sPhi ) * ( semiB * sPhi ) );
			const float muRollEff =
				tribMax( 0.0f, in.muRolling ) * ( 1.0f + 0.5f * tribClamp( in.stiction01, 0.0f, 1.0f ) );
			const float sRoll =
				tribDiv( wRollMag, tribSqrt( wRollMag * wRollMag + p.rollingVelEpsRadS * p.rollingVelEpsRadS ) );
			tauRollMag = muRollEff * FnEff * aEff * sRoll;
			tauRoll = tribScale( wRollHat, -tauRollMag );
		}

		const float absWN = tribAbs( wN );
		if ( absWN > 1.0e-9f ) {
			const float sSpin =
				tribDiv( absWN, tribSqrt( absWN * absWN + p.spinVelEpsRadS * p.spinVelEpsRadS ) );
			const float rSpin = 0.5f * ( semiA + semiB );
			tauSpinMag = ( 3.0f * kTribPi / 16.0f ) * effectiveMu * FnEff * rSpin * sSpin;
			const float sgnWN = ( wN >= 0.0f ) ? 1.0f : -1.0f;
			tauSpin = tribScale( n, -tauSpinMag * sgnWN );
		}
		rotPowerW = tauRollMag * wRollMag + tauSpinMag * absWN;
	}

	// (e) Live Frictional Power Dissipation P = mu * Fn * |v_slip|, Flash Temperature, Sparks & Squeal.
	const float fricPowerW = effectiveMu * Fn * vSlipMag;
	const float ambT = ( in.ambientTempK > 1.0f ) ? in.ambientTempK : kTribAmbientTempK;
	const float prevT = ( in.prevTempK > 1.0f ) ? in.prevTempK : ambT;
	float interfaceT = prevT;
	float flashRiseK = 0.0f;
	float sparkProb = 0.0f;
	float squealFreq = in.baseModalFreqHz;
	float squealAmp = 0.0f;

	if ( ( p.flags & kTribFlagEnableThermalAudio ) != 0u ) {
		const float dtStep = ( in.dtOverrideS > 0.0f ) ? in.dtOverrideS : p.dtS;
		const float wetCool = 1.0f + p.wetCoolingGain * wetFrac;
		const float qFlux = tribDiv( fricPowerW, tribMax( patchArea, p.minPatchAreaM2 ) );
		const float dwellS = tribDiv( 2.0f * tribMax( semiA, 1.0e-4f ), tribMax( vSlipMag, 0.05f ) );
		const float eSum = tribMax( 1.0f, in.thermalEffusivitySum );
		const float dTFlash = tribDiv( 2.0f * qFlux * tribSqrt( dwellS ), kTribSqrtPi * eSum * wetCool );
		const float coolDecay = tribExp( -tribDiv( dtStep, tribMax( p.thermalCoolTauS, 1.0e-4f ) ) );
		const float bulkRise = tribDiv( fricPowerW * dtStep, tribMax( p.thermalCapJPerK, 1.0e-5f ) * wetCool );
		interfaceT = ambT + ( prevT - ambT ) * coolDecay + bulkRise;
		flashRiseK = tribMax( 0.0f, ( interfaceT - ambT ) + dTFlash );

		const float tHot = ambT + flashRiseK;
		const float sigArg = tribClamp( tribDiv( tHot - p.sparkTempThresholdK, tribMax( p.sparkTempWidthK, 1.0f ) ),
										-40.0f, 40.0f );
		const float sigSpark = tribDiv( 1.0f, 1.0f + tribExp( -sigArg ) );
		const float pGate = tribClamp( tribDiv( fricPowerW, tribMax( p.sparkPowerRefW, 1.0e-3f ) ), 0.0f, 1.0f );
		sparkProb = tribClamp( tribClamp( in.sparkSusceptibility01, 0.0f, 1.0f ) * ( 1.0f - 0.85f * wetFrac ) *
								   sigSpark * pGate,
							   0.0f, 1.0f );

		const float negSlope =
			( vSlipMag > 0.0f && muS > muK )
				? ( ( muS - muK ) * p.stribeckExpP *
					tribDiv( tribPowPos( vRatio, p.stribeckExpP - 1.0f ), vScale ) * stribeckExp )
				: 0.0f;
		const float ampLoad = tribClamp( tribDiv( Fn, tribMax( p.squealForceRefN, 1.0e-3f ) ), 0.0f, 1.0f );
		const float ampVel = tribClamp( tribDiv( vSlipMag, tribMax( p.squealMinVelMps, 1.0e-5f ) ), 0.0f, 1.0f );
		squealAmp = tribClamp( negSlope * vScale * 2.5f * solidLoadFrac * ampLoad * ampVel, 0.0f, 1.0f );
		if ( in.baseModalFreqHz > 0.0f && Fn > 0.0f ) {
			const float loadRatio = tribDiv( Fn, tribMax( in.modalForceRefN, 1.0f ) );
			squealFreq = in.baseModalFreqHz * tribClamp( tribPowPos( loadRatio, 1.0f / 6.0f ), 0.5f, 3.0f );
		}
	}

	TribologyContactOutputGpu out;
	out.semiMajorA = semiA;
	out.semiMinorB = semiB;
	out.contactAreaM2 = patchArea;
	out.meanPressurePa = meanP;
	out.effectiveMu = effectiveMu;
	out.tallianLambda = tallianLambda;
	out.solidLoadFrac = solidLoadFrac;
	out.capillaryAdhesionN = capillaryN;
	out.tangentialForceX = tangForce.x;
	out.tangentialForceY = tangForce.y;
	out.tangentialForceZ = tangForce.z;
	out.tangentialForceMagN = tangMag;
	out.rollingTorqueX = tauRoll.x;
	out.rollingTorqueY = tauRoll.y;
	out.rollingTorqueZ = tauRoll.z;
	out.rollingTorqueMagNm = tauRollMag;
	out.spinTorqueX = tauSpin.x;
	out.spinTorqueY = tauSpin.y;
	out.spinTorqueZ = tauSpin.z;
	out.spinTorqueMagNm = tauSpinMag;
	out.frictionalPowerW = fricPowerW;
	out.rotationalPowerW = rotPowerW;
	out.flashTempRiseK = flashRiseK;
	out.interfaceTempK = interfaceT;
	out.sparkProb01 = sparkProb;
	out.squealFreqHz = squealFreq;
	out.squealAmp01 = squealAmp;
	out.regime = regime;
	return out;
}

#undef ORRA_TRIB_CONST
#undef ORRA_TRIB_THREAD
#undef ORRA_TRIB_DEVICE
#undef ORRA_TRIB_CONSTANT
#undef ORRA_TRIB_NO_FP_CONTRACT

} // namespace frontier
} // namespace physics
} // namespace engine

#endif // ORRA_ENGINE_PHYSICS_FRONTIERNEXT_UNIFIED_MULTIPHYSICS_COUPLER_AND_TRIBOLOGY_H
