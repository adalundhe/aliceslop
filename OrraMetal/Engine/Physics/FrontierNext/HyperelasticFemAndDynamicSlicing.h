#pragma once
#ifndef ORRA_ENGINE_PHYSICS_FRONTIER_NEXT_HYPERELASTIC_FEM_AND_DYNAMIC_SLICING_H
#define ORRA_ENGINE_PHYSICS_FRONTIER_NEXT_HYPERELASTIC_FEM_AND_DYNAMIC_SLICING_H

// ============================================================================
// HyperelasticFemAndDynamicSlicing.h — Shared CPU (C++20) <-> Metal 3.1 ABI
//
// Provides single-source-of-truth constitutive physics & POD ABI for:
//   1. Smith et al. (2018) Inversion-Safe Stable Neo-Hookean Hyperelasticity:
//        Psi_SNH(F) = (mu/2)(I_C - 3) - mu(J - 1) + (lambda/2)(J - 1)^2
//   2. Holzapfel-Gasser-Ogden (HGO) Anisotropic Fiber Reinforcement:
//        Psi_fiber(F) = (k1 / (2*k2)) * (exp(k2 * max(0, I_4 - 1)^2) - 1)
//   3. Multiplicative Elastoplasticity (F = F_e * F_p) with Isotropic Work
//      Hardening:
//        - von Mises J2 return-mapping (isochoric ductile metal denting)
//        - Drucker-Prager pressure-sensitive yield (brittle stone / clay)
//   4. Per-tetrahedron First Piola-Kirchhoff stress, pull-back to reference
//      frame P_total = J_p * P(F_e) * F_p^{-T}, and exact nodal forces.
// ============================================================================

#ifdef __METAL_VERSION__
#include <metal_stdlib>
using namespace metal;
#define ORRA_FEM_THREAD thread
#define ORRA_FEM_DEVICE device
#define ORRA_FEM_NO_FP_CONTRACT _Pragma( "clang fp contract(off)" )
#else
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <simd/simd.h>
#include <type_traits>
#define ORRA_FEM_THREAD
#define ORRA_FEM_DEVICE
#ifdef __clang__
#define ORRA_FEM_NO_FP_CONTRACT _Pragma( "clang fp contract(off)" )
#else
#define ORRA_FEM_NO_FP_CONTRACT
#endif
#endif

namespace engine {
namespace physics {
namespace frontier {

#ifdef __METAL_VERSION__
using FemVec3 = metal::float3;
using FemVec4 = metal::float4;
using FemUint4 = metal::uint4;
#else
using FemVec3 = simd_float3;
using FemVec4 = simd_float4;
using FemUint4 = simd_uint4;
#endif

enum FemPlasticityModel : uint32_t {
	FemPlasticityNone = 0u,
	FemPlasticityVonMises = 1u,
	FemPlasticityDruckerPrager = 2u,
};

enum FemMaterialFlags : uint32_t {
	FemMaterialFlagNone = 0u,
	FemMaterialFlagAnisotropicPrimary = 1u << 0u,
	FemMaterialFlagAnisotropicSecondary = 1u << 1u,
};

// 64-byte per-material constitutive law entry (exact CPU <-> Metal 3.1 ABI).
struct alignas( 16 ) FemMaterialGpu {
	float densityKgM3;        // Rest mass density rho_0 (kg/m^3)
	float lameMuPa;           // First Lame parameter mu = E / (2*(1+nu))
	float lameLambdaPa;       // Second Lame parameter lambda = E*nu / ((1+nu)*(1-2*nu))
	float fiberK1Pa;          // HGO primary fiber stress-like stiffness k1 (Pa)
	float fiberK2;            // HGO primary fiber dimensionless nonlinearity k2
	float fiberK1BPa;         // HGO secondary fiber family stiffness k1_B (Pa, 0 = disabled)
	float fiberK2B;           // HGO secondary fiber family nonlinearity k2_B
	float yieldStressPa;      // Initial yield stress sigma_y0 (von Mises) or cohesion c_0 (Drucker-Prager)
	float hardeningModulusPa; // Linear isotropic hardening H (Pa; >= 0 for hardening, < 0 for softening)
	float druckerPragerAlpha; // Drucker-Prager friction slope beta_DP = sqrt(6) * alpha_DP
	float minCohesionPa;      // Residual cohesion floor during softening (Pa)
	float rayleighDamping;    // Per-material velocity damping multiplier
	uint32_t plasticityModel; // FemPlasticityModel (0=None, 1=von Mises, 2=Drucker-Prager)
	uint32_t flags;           // FemMaterialFlags bitmask
	float maxFiberExpArg;     // Exponent cap u_max for finite HGO continuation under extreme stretch
	float pad0;
};
static_assert( sizeof( FemMaterialGpu ) == 64u, "FemMaterialGpu ABI must be 64 bytes" );
static_assert( alignof( FemMaterialGpu ) == 16u, "FemMaterialGpu ABI must be 16-byte aligned" );

// 48-byte FEM mesh node (exact CPU <-> Metal 3.1 ABI).
struct alignas( 16 ) FemNodeGpu {
	FemVec4 posInvMass;  // xyz = position (m), w = inverse mass (1/kg; 0 = pinned)
	FemVec4 velDamp;     // xyz = velocity (m/s), w = local damping factor
	FemVec4 extForcePad; // xyz = external nodal force (N), w = reserved
};
static_assert( sizeof( FemNodeGpu ) == 48u, "FemNodeGpu ABI must be 48 bytes" );
static_assert( alignof( FemNodeGpu ) == 16u, "FemNodeGpu ABI must be 16-byte aligned" );

// 112-byte tetrahedron topology, rest inverse shape matrix Dm^{-1}, and material fiber axes.
struct alignas( 16 ) FemTetTopologyGpu {
	FemUint4 verts;       // Vertex indices (i0, i1, i2, i3) with positive rest orientation
	FemVec4 dmInvCol0Vol; // xyz = column 0 of Dm^{-1}, w = rest volume V_0 (m^3)
	FemVec4 dmInvCol1Pad; // xyz = column 1 of Dm^{-1}, w = 0
	FemVec4 dmInvCol2Pad; // xyz = column 2 of Dm^{-1}, w = 0
	FemVec4 fiberDirAPad; // xyz = unit material fiber direction a0_A, w = 0
	FemVec4 fiberDirBPad; // xyz = unit material fiber direction a0_B, w = 0
	uint32_t materialId;  // Index into FemMaterialGpu table
	uint32_t active;      // 1 = active, 0 = inactive/removed
	uint32_t pad0;
	uint32_t pad1;
};
static_assert( sizeof( FemTetTopologyGpu ) == 112u, "FemTetTopologyGpu ABI must be 112 bytes" );
static_assert( alignof( FemTetTopologyGpu ) == 16u, "FemTetTopologyGpu ABI must be 16-byte aligned" );

// 48-byte per-tetrahedron multiplicative elastoplastic internal state (F_p^{-1}, alpha_p, J_p).
struct alignas( 16 ) FemTetPlasticStateGpu {
	FemVec4 fpInvCol0Alpha; // xyz = column 0 of F_p^{-1}, w = equivalent plastic strain alpha_p >= 0
	FemVec4 fpInvCol1Jp;    // xyz = column 1 of F_p^{-1}, w = plastic determinant J_p = det(F_p)
	FemVec4 fpInvCol2Pad;   // xyz = column 2 of F_p^{-1}, w = yielded last step (0 or 1)
};
static_assert( sizeof( FemTetPlasticStateGpu ) == 48u, "FemTetPlasticStateGpu ABI must be 48 bytes" );
static_assert( alignof( FemTetPlasticStateGpu ) == 16u, "FemTetPlasticStateGpu ABI must be 16-byte aligned" );

// 80-byte per-tetrahedron evaluated nodal forces and constitutive diagnostics.
struct alignas( 16 ) FemTetForceOutputGpu {
	FemVec4 force0DetF;     // xyz = nodal force on v0 (N), w = det(F_total)
	FemVec4 force1Energy;   // xyz = nodal force on v1 (N), w = strain energy V_0 * Psi (J)
	FemVec4 force2VmStress; // xyz = nodal force on v2 (N), w = von Mises stress q_VM (Pa)
	FemVec4 force3Alpha;    // xyz = nodal force on v3 (N), w = updated plastic strain alpha_p
	FemVec4 diagStressPad;  // x = fiber I_4, y = mean Kirchhoff pressure p (Pa), z = yielded, w = inverted
};
static_assert( sizeof( FemTetForceOutputGpu ) == 80u, "FemTetForceOutputGpu ABI must be 80 bytes" );
static_assert( alignof( FemTetForceOutputGpu ) == 16u, "FemTetForceOutputGpu ABI must be 16-byte aligned" );

// 8-byte CSR incident-tet entry for lock-free deterministic node force gathering.
struct alignas( 8 ) FemNodeIncidentEntryGpu {
	uint32_t tetIndex;
	uint32_t localCorner; // 0..3
};
static_assert( sizeof( FemNodeIncidentEntryGpu ) == 8u, "FemNodeIncidentEntryGpu ABI must be 8 bytes" );
static_assert( alignof( FemNodeIncidentEntryGpu ) == 8u, "FemNodeIncidentEntryGpu ABI must be 8-byte aligned" );

// 64-byte simulation uniform parameters.
struct alignas( 16 ) FemSimParamsGpu {
	uint32_t nodeCount;
	uint32_t tetCount;
	uint32_t materialCount;
	uint32_t stepIndex;
	float dtS;
	float gravityX;
	float gravityY;
	float gravityZ;
	float globalDamping;
	float floorZ;
	float floorFriction;
	float floorRestitution;
	uint32_t enableFloor;
	uint32_t enablePlasticity;
	uint32_t pad0;
	uint32_t pad1;
};
static_assert( sizeof( FemSimParamsGpu ) == 64u, "FemSimParamsGpu ABI must be 64 bytes" );
static_assert( alignof( FemSimParamsGpu ) == 16u, "FemSimParamsGpu ABI must be 16-byte aligned" );

#ifndef __METAL_VERSION__
static_assert( std::is_trivially_copyable_v<FemMaterialGpu>, "FemMaterialGpu must be POD" );
static_assert( std::is_trivially_copyable_v<FemNodeGpu>, "FemNodeGpu must be POD" );
static_assert( std::is_trivially_copyable_v<FemTetTopologyGpu>, "FemTetTopologyGpu must be POD" );
static_assert( std::is_trivially_copyable_v<FemTetPlasticStateGpu>, "FemTetPlasticStateGpu must be POD" );
static_assert( std::is_trivially_copyable_v<FemTetForceOutputGpu>, "FemTetForceOutputGpu must be POD" );
static_assert( std::is_trivially_copyable_v<FemNodeIncidentEntryGpu>, "FemNodeIncidentEntryGpu must be POD" );
static_assert( std::is_trivially_copyable_v<FemSimParamsGpu>, "FemSimParamsGpu must be POD" );
#endif

// Register-only 3x3 column-major matrix and SVD container (never stored directly in GPU buffers).
struct FemMat3 {
	FemVec3 c0;
	FemVec3 c1;
	FemVec3 c2;
};

struct FemSvd3 {
	FemMat3 U;
	FemVec3 sigma;
	FemMat3 V;
};

struct FemConstitutiveEval {
	FemMat3 P;          // First Piola-Kirchhoff stress P(F_e)
	float energyDensity; // Strain energy density Psi(F_e) (J/m^3)
	float detFe;        // det(F_e)
	float fiberI4;      // Primary fiber stretch squared I_4 = ||F_e * a0||^2
};

namespace fem_detail {

inline FemVec3 makeF3( float x, float y, float z ) {
#ifdef __METAL_VERSION__
	return metal::float3( x, y, z );
#else
	return simd_make_float3( x, y, z );
#endif
}

inline FemVec4 makeF4( float x, float y, float z, float w ) {
#ifdef __METAL_VERSION__
	return metal::float4( x, y, z, w );
#else
	return simd_make_float4( x, y, z, w );
#endif
}

inline float fAbs( float x ) {
	ORRA_FEM_NO_FP_CONTRACT
	return x < 0.0f ? -x : x;
}

inline float fMin( float a, float b ) {
	ORRA_FEM_NO_FP_CONTRACT
	return a < b ? a : b;
}

inline float fMax( float a, float b ) {
	ORRA_FEM_NO_FP_CONTRACT
	return a > b ? a : b;
}

inline float fClamp( float x, float lo, float hi ) {
	ORRA_FEM_NO_FP_CONTRACT
	return x < lo ? lo : ( x > hi ? hi : x );
}

inline float fSqrt( float x ) {
	ORRA_FEM_NO_FP_CONTRACT
	const float cx = fMax( 0.0f, x );
#ifdef __METAL_VERSION__
	return metal::precise::sqrt( cx );
#else
	return std::sqrt( cx );
#endif
}

inline float fExp( float x ) {
	ORRA_FEM_NO_FP_CONTRACT
	const float cx = fClamp( x, -80.0f, 80.0f );
#ifdef __METAL_VERSION__
	return metal::precise::exp( cx );
#else
	return std::exp( cx );
#endif
}

inline float fLog( float x ) {
	ORRA_FEM_NO_FP_CONTRACT
	const float cx = fMax( 1.0e-30f, x );
#ifdef __METAL_VERSION__
	return metal::precise::log( cx );
#else
	return std::log( cx );
#endif
}

inline float fDiv( float a, float b ) {
	ORRA_FEM_NO_FP_CONTRACT
#ifdef __METAL_VERSION__
	return metal::precise::divide( a, b );
#else
	return a / b;
#endif
}

inline float fDot( FemVec3 a, FemVec3 b ) {
	ORRA_FEM_NO_FP_CONTRACT
	return a.x * b.x + a.y * b.y + a.z * b.z;
}

inline FemVec3 fCross( FemVec3 a, FemVec3 b ) {
	ORRA_FEM_NO_FP_CONTRACT
	return makeF3( a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x );
}

inline FemMat3 matIdentity() {
	ORRA_FEM_NO_FP_CONTRACT
	FemMat3 m;
	m.c0 = makeF3( 1.0f, 0.0f, 0.0f );
	m.c1 = makeF3( 0.0f, 1.0f, 0.0f );
	m.c2 = makeF3( 0.0f, 0.0f, 1.0f );
	return m;
}

inline FemMat3 matZero() {
	ORRA_FEM_NO_FP_CONTRACT
	FemMat3 m;
	m.c0 = makeF3( 0.0f, 0.0f, 0.0f );
	m.c1 = makeF3( 0.0f, 0.0f, 0.0f );
	m.c2 = makeF3( 0.0f, 0.0f, 0.0f );
	return m;
}

inline FemVec3 matMulVec( FemMat3 m, FemVec3 v ) {
	ORRA_FEM_NO_FP_CONTRACT
	return makeF3( m.c0.x * v.x + m.c1.x * v.y + m.c2.x * v.z,
				   m.c0.y * v.x + m.c1.y * v.y + m.c2.y * v.z,
				   m.c0.z * v.x + m.c1.z * v.y + m.c2.z * v.z );
}

inline FemMat3 matMul( FemMat3 a, FemMat3 b ) {
	ORRA_FEM_NO_FP_CONTRACT
	FemMat3 out;
	out.c0 = matMulVec( a, b.c0 );
	out.c1 = matMulVec( a, b.c1 );
	out.c2 = matMulVec( a, b.c2 );
	return out;
}

inline FemMat3 matTranspose( FemMat3 m ) {
	ORRA_FEM_NO_FP_CONTRACT
	FemMat3 out;
	out.c0 = makeF3( m.c0.x, m.c1.x, m.c2.x );
	out.c1 = makeF3( m.c0.y, m.c1.y, m.c2.y );
	out.c2 = makeF3( m.c0.z, m.c1.z, m.c2.z );
	return out;
}

inline FemMat3 matAdd( FemMat3 a, FemMat3 b ) {
	ORRA_FEM_NO_FP_CONTRACT
	FemMat3 out;
	out.c0 = a.c0 + b.c0;
	out.c1 = a.c1 + b.c1;
	out.c2 = a.c2 + b.c2;
	return out;
}

inline FemMat3 matScale( FemMat3 m, float s ) {
	ORRA_FEM_NO_FP_CONTRACT
	FemMat3 out;
	out.c0 = m.c0 * s;
	out.c1 = m.c1 * s;
	out.c2 = m.c2 * s;
	return out;
}

inline FemMat3 matOuter( FemVec3 a, FemVec3 b ) {
	ORRA_FEM_NO_FP_CONTRACT
	FemMat3 out;
	out.c0 = a * b.x;
	out.c1 = a * b.y;
	out.c2 = a * b.z;
	return out;
}

inline FemMat3 matCofactor( FemMat3 m ) {
	ORRA_FEM_NO_FP_CONTRACT
	FemMat3 out;
	out.c0 = fCross( m.c1, m.c2 );
	out.c1 = fCross( m.c2, m.c0 );
	out.c2 = fCross( m.c0, m.c1 );
	return out;
}

inline float matDet( FemMat3 m ) {
	ORRA_FEM_NO_FP_CONTRACT
	return fDot( m.c0, fCross( m.c1, m.c2 ) );
}

inline float matFrobNormSq( FemMat3 m ) {
	ORRA_FEM_NO_FP_CONTRACT
	return fDot( m.c0, m.c0 ) + fDot( m.c1, m.c1 ) + fDot( m.c2, m.c2 );
}

inline float matTrace( FemMat3 m ) {
	ORRA_FEM_NO_FP_CONTRACT
	return m.c0.x + m.c1.y + m.c2.z;
}

// ---------------------------------------------------------------------------
// Signed 3x3 SVD: F = U * diag(sigma) * V^T with det(U) = det(V) = +1.
// Guaranteed finite for degenerate, singular, and inverted deformation gradients.
// ---------------------------------------------------------------------------
inline void jacobiStep3( ORRA_FEM_THREAD float& app, ORRA_FEM_THREAD float& aqq, ORRA_FEM_THREAD float& apq,
						 ORRA_FEM_THREAD float& apr, ORRA_FEM_THREAD float& aqr, ORRA_FEM_THREAD FemVec3& vp,
						 ORRA_FEM_THREAD FemVec3& vq ) {
	ORRA_FEM_NO_FP_CONTRACT
	if ( fAbs( apq ) <= 1.0e-12f ) {
		return;
	}
	const float tau = fDiv( aqq - app, 2.0f * apq );
	const float signTau = ( tau >= 0.0f ) ? 1.0f : -1.0f;
	const float t = fDiv( signTau, fAbs( tau ) + fSqrt( 1.0f + tau * tau ) );
	const float c = fDiv( 1.0f, fSqrt( 1.0f + t * t ) );
	const float s = t * c;
	const float newApp = app - t * apq;
	const float newAqq = aqq + t * apq;
	const float newApr = c * apr - s * aqr;
	const float newAqr = s * apr + c * aqr;
	app = newApp;
	aqq = newAqq;
	apq = 0.0f;
	apr = newApr;
	aqr = newAqr;
	const FemVec3 nvp = vp * c - vq * s;
	const FemVec3 nvq = vp * s + vq * c;
	vp = nvp;
	vq = nvq;
}

inline void qrGivensRows( ORRA_FEM_THREAD float& rp0, ORRA_FEM_THREAD float& rp1, ORRA_FEM_THREAD float& rp2,
						  ORRA_FEM_THREAD float& rq0, ORRA_FEM_THREAD float& rq1, ORRA_FEM_THREAD float& rq2,
						  ORRA_FEM_THREAD FemVec3& up, ORRA_FEM_THREAD FemVec3& uq, float a, float b ) {
	ORRA_FEM_NO_FP_CONTRACT
	const float mag = fSqrt( a * a + b * b );
	if ( mag <= 1.0e-12f ) {
		return;
	}
	const float c = fDiv( a, mag );
	const float s = fDiv( -b, mag );
	const float np0 = c * rp0 - s * rq0;
	const float nq0 = s * rp0 + c * rq0;
	const float np1 = c * rp1 - s * rq1;
	const float nq1 = s * rp1 + c * rq1;
	const float np2 = c * rp2 - s * rq2;
	const float nq2 = s * rp2 + c * rq2;
	rp0 = np0;
	rq0 = nq0;
	rp1 = np1;
	rq1 = nq1;
	rp2 = np2;
	rq2 = nq2;
	const FemVec3 nup = up * c - uq * s;
	const FemVec3 nuq = up * s + uq * c;
	up = nup;
	uq = nuq;
}

inline FemSvd3 femSvd3x3( FemMat3 F ) {
	ORRA_FEM_NO_FP_CONTRACT
	float a00 = fDot( F.c0, F.c0 );
	float a11 = fDot( F.c1, F.c1 );
	float a22 = fDot( F.c2, F.c2 );
	float a01 = fDot( F.c0, F.c1 );
	float a02 = fDot( F.c0, F.c2 );
	float a12 = fDot( F.c1, F.c2 );

	FemMat3 V = matIdentity();
	for ( uint32_t sweep = 0u; sweep < 6u; ++sweep ) {
		jacobiStep3( a00, a11, a01, a02, a12, V.c0, V.c1 );
		jacobiStep3( a00, a22, a02, a01, a12, V.c0, V.c2 );
		jacobiStep3( a11, a22, a12, a01, a02, V.c1, V.c2 );
	}

	FemMat3 B = matMul( F, V );
	float n0 = fDot( B.c0, B.c0 );
	float n1 = fDot( B.c1, B.c1 );
	float n2 = fDot( B.c2, B.c2 );

	if ( n0 < n1 ) {
		const FemVec3 tb = B.c0;
		B.c0 = B.c1;
		B.c1 = -tb;
		const FemVec3 tv = V.c0;
		V.c0 = V.c1;
		V.c1 = -tv;
		const float tn = n0;
		n0 = n1;
		n1 = tn;
	}
	if ( n0 < n2 ) {
		const FemVec3 tb = B.c0;
		B.c0 = B.c2;
		B.c2 = -tb;
		const FemVec3 tv = V.c0;
		V.c0 = V.c2;
		V.c2 = -tv;
		const float tn = n0;
		n0 = n2;
		n2 = tn;
	}
	if ( n1 < n2 ) {
		const FemVec3 tb = B.c1;
		B.c1 = B.c2;
		B.c2 = -tb;
		const FemVec3 tv = V.c1;
		V.c1 = V.c2;
		V.c2 = -tv;
	}

	float r00 = B.c0.x;
	float r01 = B.c1.x;
	float r02 = B.c2.x;
	float r10 = B.c0.y;
	float r11 = B.c1.y;
	float r12 = B.c2.y;
	float r20 = B.c0.z;
	float r21 = B.c1.z;
	float r22 = B.c2.z;
	FemMat3 U = matIdentity();

	qrGivensRows( r00, r01, r02, r10, r11, r12, U.c0, U.c1, r00, r10 );
	qrGivensRows( r00, r01, r02, r20, r21, r22, U.c0, U.c2, r00, r20 );
	qrGivensRows( r10, r11, r12, r20, r21, r22, U.c1, U.c2, r11, r21 );

	FemVec3 s = makeF3( r00, r11, r22 );
	if ( s.x < 0.0f ) {
		s.x = -s.x;
		s.z = -s.z;
		U.c0 = -U.c0;
		U.c2 = -U.c2;
	}
	if ( s.y < 0.0f ) {
		s.y = -s.y;
		s.z = -s.z;
		U.c1 = -U.c1;
		U.c2 = -U.c2;
	}
	FemSvd3 svd;
	svd.U = U;
	svd.sigma = s;
	svd.V = V;
	return svd;
}

// ---------------------------------------------------------------------------
// Inversion-Safe Smith et al. (2018) Stable Neo-Hookean + HGO Fiber Stress
//
// Matching classical linear elasticity (mu, lambda) at F = I via Smith et al. (2018) Eq. (17):
//   lambda_SNH   = lambda + mu
//   Psi_SNH(F)   = (mu/2)*(I_C - 3) - mu*(J - 1) + (lambda_SNH/2)*(J - 1)^2
//   P_SNH(F)     = mu * F + (lambda_SNH*(J - 1) - mu) * cof(F)
// Psi_fiber(F) = (k1 / (2*k2)) * (exp(k2 * max(0, I_4 - 1)^2) - 1)
// P_fiber(F)   = 2 * k1 * e4 * exp(k2 * e4^2) * ((F * a0) outer a0)
//                (with C^1 finite linear continuation above maxFiberExpArg)
// ---------------------------------------------------------------------------
#ifndef __METAL_VERSION__
inline void accumulateHgoFiberEnergyDouble( FemMat3 F, FemVec3 a0, float k1, float k2, float maxExpArg,
											double& psiD ) {
	const double ax = static_cast<double>( a0.x );
	const double ay = static_cast<double>( a0.y );
	const double az = static_cast<double>( a0.z );
	const double a0LenSq = ax * ax + ay * ay + az * az;
	if ( k1 <= 0.0f || a0LenSq <= 1.0e-8 ) {
		return;
	}
	const double fax = static_cast<double>( F.c0.x ) * ax + static_cast<double>( F.c1.x ) * ay +
					   static_cast<double>( F.c2.x ) * az;
	const double fay = static_cast<double>( F.c0.y ) * ax + static_cast<double>( F.c1.y ) * ay +
					   static_cast<double>( F.c2.y ) * az;
	const double faz = static_cast<double>( F.c0.z ) * ax + static_cast<double>( F.c1.z ) * ay +
					   static_cast<double>( F.c2.z ) * az;
	const double I4 = fax * fax + fay * fay + faz * faz;
	const double e4 = I4 - 1.0;
	if ( e4 <= 0.0 ) {
		return;
	}
	const double e4Sq = e4 * e4;
	const double k1D = static_cast<double>( k1 );
	const double k2D = static_cast<double>( k2 );
	if ( k2 <= 1.0e-7f ) {
		psiD += 0.5 * k1D * e4Sq;
	} else {
		const double uCap = std::max( 1.0, static_cast<double>( maxExpArg ) );
		const double u = k2D * e4Sq;
		if ( u <= uCap ) {
			psiD += ( k1D / ( 2.0 * k2D ) ) * std::expm1( u );
		} else {
			const double expCap = std::exp( uCap );
			const double du = u - uCap;
			psiD += ( k1D / ( 2.0 * k2D ) ) * ( expCap * ( 1.0 + du ) - 1.0 );
		}
	}
}
#endif

inline void accumulateHgoFiber( FemMat3 F, FemVec3 a0, float k1, float k2, float maxExpArg,
								ORRA_FEM_THREAD FemMat3& P, ORRA_FEM_THREAD float& psi,
								ORRA_FEM_THREAD float& outI4 ) {
	ORRA_FEM_NO_FP_CONTRACT
	const float a0LenSq = fDot( a0, a0 );
	if ( k1 <= 0.0f || a0LenSq <= 1.0e-8f ) {
		outI4 = 1.0f;
		return;
	}
	const FemVec3 fa = matMulVec( F, a0 );
	const float I4 = fDot( fa, fa );
	outI4 = I4;
	const float e4 = I4 - 1.0f;
	if ( e4 <= 0.0f ) {
		return;
	}
	const float e4Sq = e4 * e4;
	float dPsi_dI4 = 0.0f;
	if ( k2 <= 1.0e-7f ) {
		psi += 0.5f * k1 * e4Sq;
		dPsi_dI4 = k1 * e4;
	} else {
		const float uCap = fMax( 1.0f, maxExpArg );
		const float u = k2 * e4Sq;
		if ( u <= uCap ) {
			const float expU = fExp( u );
			psi += fDiv( k1, 2.0f * k2 ) * ( expU - 1.0f );
			dPsi_dI4 = k1 * e4 * expU;
		} else {
			const float expCap = fExp( uCap );
			const float du = u - uCap;
			// Smooth C^1 quadratic-linear continuation beyond uCap so stress never overflows to Inf.
			psi += fDiv( k1, 2.0f * k2 ) * ( expCap * ( 1.0f + du ) - 1.0f );
			dPsi_dI4 = k1 * e4 * expCap;
		}
	}
	const FemMat3 fiberP = matScale( matOuter( fa, a0 ), 2.0f * dPsi_dI4 );
	P = matAdd( P, fiberP );
}

inline FemConstitutiveEval evalStableNeoHookeanHgo( FemMat3 Fe, FemMaterialGpu mat, FemVec3 fiberA,
													FemVec3 fiberB ) {
	ORRA_FEM_NO_FP_CONTRACT
	const float Ic = matFrobNormSq( Fe );
	const float J = matDet( Fe );
	const FemMat3 cofF = matCofactor( Fe );
	const float jm1 = J - 1.0f;
	// Smith et al. (2018) Eq. (17) Lamé conversion: lambda_SNH = lambda + mu recovers exact Hookean (E, nu) at F = I.
	const float lamSnh = mat.lameLambdaPa + mat.lameMuPa;

	float psi = 0.5f * mat.lameMuPa * ( Ic - 3.0f ) - mat.lameMuPa * jm1 + 0.5f * lamSnh * jm1 * jm1;
	const float cofCoeff = lamSnh * jm1 - mat.lameMuPa;
	FemMat3 P = matAdd( matScale( Fe, mat.lameMuPa ), matScale( cofF, cofCoeff ) );

	float i4A = 1.0f;
	if ( ( mat.flags & FemMaterialFlagAnisotropicPrimary ) != 0u || mat.fiberK1Pa > 0.0f ) {
		accumulateHgoFiber( Fe, fiberA, mat.fiberK1Pa, mat.fiberK2, mat.maxFiberExpArg, P, psi, i4A );
	}
	float i4B = 1.0f;
	if ( ( mat.flags & FemMaterialFlagAnisotropicSecondary ) != 0u && mat.fiberK1BPa > 0.0f ) {
		accumulateHgoFiber( Fe, fiberB, mat.fiberK1BPa, mat.fiberK2B, mat.maxFiberExpArg, P, psi, i4B );
	}

#ifndef __METAL_VERSION__
	// Accumulate scalar strain energy in FP64 on host CPU to avoid FP32 intermediate cancellation
	// while keeping P(F) bit-identical to the Metal 3.1 compute kernel.
	{
		const double c0x = static_cast<double>( Fe.c0.x );
		const double c0y = static_cast<double>( Fe.c0.y );
		const double c0z = static_cast<double>( Fe.c0.z );
		const double c1x = static_cast<double>( Fe.c1.x );
		const double c1y = static_cast<double>( Fe.c1.y );
		const double c1z = static_cast<double>( Fe.c1.z );
		const double c2x = static_cast<double>( Fe.c2.x );
		const double c2y = static_cast<double>( Fe.c2.y );
		const double c2z = static_cast<double>( Fe.c2.z );
		const double icD = ( c0x * c0x + c0y * c0y + c0z * c0z ) + ( c1x * c1x + c1y * c1y + c1z * c1z ) +
						   ( c2x * c2x + c2y * c2y + c2z * c2z );
		const double jD = c0x * ( c1y * c2z - c1z * c2y ) + c0y * ( c1z * c2x - c1x * c2z ) +
						  c0z * ( c1x * c2y - c1y * c2x );
		const double jm1D = jD - 1.0;
		const double muD = static_cast<double>( mat.lameMuPa );
		const double lamSnhD = static_cast<double>( mat.lameLambdaPa ) + muD;
		double psiD = 0.5 * muD * ( icD - 3.0 ) - muD * jm1D + 0.5 * lamSnhD * jm1D * jm1D;
		if ( ( mat.flags & FemMaterialFlagAnisotropicPrimary ) != 0u || mat.fiberK1Pa > 0.0f ) {
			accumulateHgoFiberEnergyDouble( Fe, fiberA, mat.fiberK1Pa, mat.fiberK2, mat.maxFiberExpArg, psiD );
		}
		if ( ( mat.flags & FemMaterialFlagAnisotropicSecondary ) != 0u && mat.fiberK1BPa > 0.0f ) {
			accumulateHgoFiberEnergyDouble( Fe, fiberB, mat.fiberK1BPa, mat.fiberK2B, mat.maxFiberExpArg, psiD );
		}
		psi = static_cast<float>( psiD );
	}
#endif

	FemConstitutiveEval res;
	res.P = P;
	res.energyDensity = psi;
	res.detFe = J;
	res.fiberI4 = ( mat.fiberK1Pa > 0.0f || ( mat.flags & FemMaterialFlagAnisotropicPrimary ) != 0u ) ? i4A : i4B;
	return res;
}

// ---------------------------------------------------------------------------
// Multiplicative Elastoplasticity Return Map (F = F_e * F_p)
// Supports:
//   - FemPlasticityVonMises (J2 isochoric yield + linear isotropic hardening)
//   - FemPlasticityDruckerPrager (pressure-sensitive cone + tensile apex cap)
// ---------------------------------------------------------------------------
inline void applyMultiplicativePlasticity( FemMat3 Ftotal, FemMaterialGpu mat,
										   ORRA_FEM_THREAD FemMat3& fpInv,
										   ORRA_FEM_THREAD float& plasticAlpha,
										   ORRA_FEM_THREAD float& jpDet, ORRA_FEM_THREAD FemMat3& outFe,
										   ORRA_FEM_THREAD float& outVonMisesPa,
										   ORRA_FEM_THREAD float& outMeanPressurePa,
										   ORRA_FEM_THREAD float& outYielded ) {
	ORRA_FEM_NO_FP_CONTRACT
	FemMat3 FeTrial = matMul( Ftotal, fpInv );
	outFe = FeTrial;
	outYielded = 0.0f;

	const float mu = mat.lameMuPa;
	const float lam = mat.lameLambdaPa;
	const float detTrial = matDet( FeTrial );

	// If inverted or singular, bypass return mapping so Stable Neo-Hookean smoothly recovers inversion.
	if ( detTrial <= 1.0e-4f ) {
		outVonMisesPa = 0.0f;
		outMeanPressurePa = 0.0f;
		return;
	}

	const FemSvd3 svd = femSvd3x3( FeTrial );
	const FemVec3 sig = svd.sigma;
	if ( sig.x <= 1.0e-4f || sig.y <= 1.0e-4f || sig.z <= 1.0e-4f ) {
		outVonMisesPa = 0.0f;
		outMeanPressurePa = 0.0f;
		return;
	}

	const FemVec3 eps = makeF3( fLog( sig.x ), fLog( sig.y ), fLog( sig.z ) );
	const float trEps = eps.x + eps.y + eps.z;
	const float meanEps = trEps * ( 1.0f / 3.0f );
	const FemVec3 devEps = makeF3( eps.x - meanEps, eps.y - meanEps, eps.z - meanEps );
	const float devEpsNorm = fSqrt( fDot( devEps, devEps ) );

	const float bulkK = lam + ( 2.0f / 3.0f ) * mu;
	const float meanP = bulkK * trEps;
	const float devStressNorm = 2.0f * mu * devEpsNorm;
	const float kSqrt3Over2 = 1.22474487139f; // sqrt(3/2)
	const float kSqrt2Over3 = 0.81649658093f; // sqrt(2/3)
	float qVm = kSqrt3Over2 * devStressNorm;

	outMeanPressurePa = meanP;
	outVonMisesPa = qVm;

	if ( mat.plasticityModel == FemPlasticityNone ) {
		return;
	}

	FemVec3 epsNew = eps;
	bool yielded = false;

	if ( mat.plasticityModel == FemPlasticityVonMises ) {
		const float H = mat.hardeningModulusPa;
		const float sigY = fMax( mat.minCohesionPa, mat.yieldStressPa + H * plasticAlpha );
		const float fYield = qVm - sigY;
		if ( fYield > 0.0f && qVm > 1.0e-9f ) {
			const float denom = fMax( 1.0e-6f, 3.0f * mu + fMax( 0.0f, H ) );
			const float dGamma = fMin( fDiv( fYield, denom ), fDiv( qVm, fMax( 1.0e-6f, 3.0f * mu ) ) );
			const float eta = fClamp( 1.0f - fDiv( 3.0f * mu * dGamma, qVm ), 0.0f, 1.0f );
			epsNew = makeF3( meanEps + eta * devEps.x, meanEps + eta * devEps.y, meanEps + eta * devEps.z );
			plasticAlpha += dGamma;
			qVm *= eta;
			yielded = true;
		}
	} else if ( mat.plasticityModel == FemPlasticityDruckerPrager ) {
		// f(s, p) = ||s|| + beta_DP * p_mean - k_c <= 0
		// At p_mean = 0, ||s|| = sqrt(2/3) * sigma_y <=> q_VM = sigma_y.
		// Compression (p_mean < 0) increases shear yield strength; tension (p_mean > 0) lowers it.
		const float H = mat.hardeningModulusPa;
		const float coh = fMax( mat.minCohesionPa, mat.yieldStressPa + H * plasticAlpha );
		const float kc = kSqrt2Over3 * coh;
		const float betaDp = fMax( 0.0f, mat.druckerPragerAlpha );

		if ( betaDp > 1.0e-5f && meanP >= fDiv( kc, betaDp ) ) {
			// Tensile apex projection.
			const float pApex = fDiv( kc, betaDp );
			const float epsApex = fDiv( pApex, fMax( 1.0e-6f, 3.0f * bulkK ) );
			epsNew = makeF3( epsApex, epsApex, epsApex );
			const FemVec3 dEpsP = eps - epsNew;
			plasticAlpha += kSqrt2Over3 * fSqrt( fDot( dEpsP, dEpsP ) );
			qVm = 0.0f;
			outMeanPressurePa = pApex;
			yielded = true;
		} else {
			const float fYield = devStressNorm + betaDp * meanP - kc;
			if ( fYield > 0.0f && devStressNorm > 1.0e-9f ) {
				const float denom = fMax( 1.0e-6f, 2.0f * mu + ( 2.0f / 3.0f ) * fMax( 0.0f, H ) );
				const float dGamma =
					fMin( fDiv( fYield, denom ), fDiv( devStressNorm, fMax( 1.0e-6f, 2.0f * mu ) ) );
				const float eta = fClamp( 1.0f - fDiv( 2.0f * mu * dGamma, devStressNorm ), 0.0f, 1.0f );
				epsNew = makeF3( meanEps + eta * devEps.x, meanEps + eta * devEps.y, meanEps + eta * devEps.z );
				plasticAlpha += kSqrt2Over3 * ( 1.0f - eta ) * devEpsNorm;
				qVm *= eta;
				yielded = true;
			}
		}
	}

	outVonMisesPa = qVm;
	if ( !yielded ) {
		return;
	}

	outYielded = 1.0f;
	const FemVec3 sigNew = makeF3( fExp( epsNew.x ), fExp( epsNew.y ), fExp( epsNew.z ) );
	const FemVec3 ratio = makeF3( fDiv( sigNew.x, sig.x ), fDiv( sigNew.y, sig.y ), fDiv( sigNew.z, sig.z ) );

	// F_e^{new} = U * diag(sigNew) * V^T
	FemMat3 uDiag;
	uDiag.c0 = svd.U.c0 * sigNew.x;
	uDiag.c1 = svd.U.c1 * sigNew.y;
	uDiag.c2 = svd.U.c2 * sigNew.z;
	outFe = matMul( uDiag, matTranspose( svd.V ) );

	// F_p^{-1,new} = F_p^{-1,old} * V * diag(sigNew / sigOld) * V^T
	FemMat3 vDiag;
	vDiag.c0 = svd.V.c0 * ratio.x;
	vDiag.c1 = svd.V.c1 * ratio.y;
	vDiag.c2 = svd.V.c2 * ratio.z;
	const FemMat3 deltaFpInv = matMul( vDiag, matTranspose( svd.V ) );
	fpInv = matMul( fpInv, deltaFpInv );

	// Keep J_p = 1 / det(F_p^{-1}) clamped safely (identically 1.0 for isochoric von Mises).
	const float detFpInv = matDet( fpInv );
	if ( detFpInv > 1.0e-4f ) {
		jpDet = fClamp( fDiv( 1.0f, detFpInv ), 0.25f, 4.0f );
	}
}

// ---------------------------------------------------------------------------
// Complete Per-Tetrahedron Stress, Plasticity & Nodal Force Evaluation
// Shared bit-identically between CPU reference and Metal 3.1 compute kernel!
// ---------------------------------------------------------------------------
inline void evaluateTetStressAndForces( FemTetTopologyGpu tet, FemMaterialGpu mat, FemVec3 x0, FemVec3 x1,
										FemVec3 x2, FemVec3 x3, uint32_t enablePlasticity,
										ORRA_FEM_THREAD FemTetPlasticStateGpu& plasticState,
										ORRA_FEM_THREAD FemTetForceOutputGpu& outForce ) {
	ORRA_FEM_NO_FP_CONTRACT
	if ( tet.active == 0u ) {
		outForce.force0DetF = makeF4( 0.0f, 0.0f, 0.0f, 1.0f );
		outForce.force1Energy = makeF4( 0.0f, 0.0f, 0.0f, 0.0f );
		outForce.force2VmStress = makeF4( 0.0f, 0.0f, 0.0f, 0.0f );
		outForce.force3Alpha = makeF4( 0.0f, 0.0f, 0.0f, plasticState.fpInvCol0Alpha.w );
		outForce.diagStressPad = makeF4( 1.0f, 0.0f, 0.0f, 0.0f );
		return;
	}

	FemMat3 Ds;
	Ds.c0 = x1 - x0;
	Ds.c1 = x2 - x0;
	Ds.c2 = x3 - x0;

	FemMat3 DmInv;
	DmInv.c0 = makeF3( tet.dmInvCol0Vol.x, tet.dmInvCol0Vol.y, tet.dmInvCol0Vol.z );
	DmInv.c1 = makeF3( tet.dmInvCol1Pad.x, tet.dmInvCol1Pad.y, tet.dmInvCol1Pad.z );
	DmInv.c2 = makeF3( tet.dmInvCol2Pad.x, tet.dmInvCol2Pad.y, tet.dmInvCol2Pad.z );
	const float vol0 = tet.dmInvCol0Vol.w;

	const FemMat3 Ftotal = matMul( Ds, DmInv );
	const float detFtotal = matDet( Ftotal );

	FemMat3 fpInv;
	fpInv.c0 = makeF3( plasticState.fpInvCol0Alpha.x, plasticState.fpInvCol0Alpha.y,
					   plasticState.fpInvCol0Alpha.z );
	fpInv.c1 = makeF3( plasticState.fpInvCol1Jp.x, plasticState.fpInvCol1Jp.y, plasticState.fpInvCol1Jp.z );
	fpInv.c2 =
		makeF3( plasticState.fpInvCol2Pad.x, plasticState.fpInvCol2Pad.y, plasticState.fpInvCol2Pad.z );
	float plasticAlpha = plasticState.fpInvCol0Alpha.w;
	float jpDet = ( plasticState.fpInvCol1Jp.w > 1.0e-4f ) ? plasticState.fpInvCol1Jp.w : 1.0f;

	FemMaterialGpu effMat = mat;
	if ( enablePlasticity == 0u ) {
		effMat.plasticityModel = FemPlasticityNone;
	}

	FemMat3 Fe = matMul( Ftotal, fpInv );
	float vmStressPa = 0.0f;
	float meanPressurePa = 0.0f;
	float yielded = 0.0f;
	applyMultiplicativePlasticity( Ftotal, effMat, fpInv, plasticAlpha, jpDet, Fe, vmStressPa, meanPressurePa,
								   yielded );

	const FemVec3 fiberA = makeF3( tet.fiberDirAPad.x, tet.fiberDirAPad.y, tet.fiberDirAPad.z );
	const FemVec3 fiberB = makeF3( tet.fiberDirBPad.x, tet.fiberDirBPad.y, tet.fiberDirBPad.z );
	const FemConstitutiveEval ev = evalStableNeoHookeanHgo( Fe, effMat, fiberA, fiberB );

	// Pull back P(F_e) to reference configuration: P_total = J_p * P(F_e) * F_p^{-T}.
	const FemMat3 Ptotal = matScale( matMul( ev.P, matTranspose( fpInv ) ), jpDet );

	// Nodal forces: H = -V_0 * P_total * Dm^{-T}; f1=H.c0, f2=H.c1, f3=H.c2, f0=-(f1+f2+f3).
	const FemMat3 H = matScale( matMul( Ptotal, matTranspose( DmInv ) ), -vol0 );
	const FemVec3 f1 = H.c0;
	const FemVec3 f2 = H.c1;
	const FemVec3 f3 = H.c2;
	const FemVec3 f0 = -( f1 + f2 + f3 );

	plasticState.fpInvCol0Alpha = makeF4( fpInv.c0.x, fpInv.c0.y, fpInv.c0.z, plasticAlpha );
	plasticState.fpInvCol1Jp = makeF4( fpInv.c1.x, fpInv.c1.y, fpInv.c1.z, jpDet );
	plasticState.fpInvCol2Pad = makeF4( fpInv.c2.x, fpInv.c2.y, fpInv.c2.z, yielded );

	const float energyJ = vol0 * jpDet * ev.energyDensity;
	outForce.force0DetF = makeF4( f0.x, f0.y, f0.z, detFtotal );
	outForce.force1Energy = makeF4( f1.x, f1.y, f1.z, energyJ );
	outForce.force2VmStress = makeF4( f2.x, f2.y, f2.z, vmStressPa );
	outForce.force3Alpha = makeF4( f3.x, f3.y, f3.z, plasticAlpha );
	outForce.diagStressPad = makeF4( ev.fiberI4, meanPressurePa, yielded, detFtotal <= 0.0f ? 1.0f : 0.0f );
}

// ---------------------------------------------------------------------------
// Deterministic Lock-Free Node Integration (Shared CPU <-> Metal 3.1)
// ---------------------------------------------------------------------------
inline void integrateFemNode( uint32_t nodeIdx, FemSimParamsGpu params,
							  ORRA_FEM_DEVICE FemNodeGpu* nodes,
							  ORRA_FEM_DEVICE const uint32_t* incidentOffsets,
							  ORRA_FEM_DEVICE const FemNodeIncidentEntryGpu* incidentEntries,
							  ORRA_FEM_DEVICE const FemTetForceOutputGpu* tetForces ) {
	ORRA_FEM_NO_FP_CONTRACT
	FemNodeGpu n = nodes[nodeIdx];
	const float invMass = n.posInvMass.w;
	if ( invMass <= 0.0f ) {
		n.velDamp.x = 0.0f;
		n.velDamp.y = 0.0f;
		n.velDamp.z = 0.0f;
		nodes[nodeIdx] = n;
		return;
	}

	FemVec3 fSum = makeF3( n.extForcePad.x, n.extForcePad.y, n.extForcePad.z );
	const uint32_t beg = incidentOffsets[nodeIdx];
	const uint32_t end = incidentOffsets[nodeIdx + 1u];
	for ( uint32_t k = beg; k < end; ++k ) {
		const FemNodeIncidentEntryGpu entry = incidentEntries[k];
		const FemTetForceOutputGpu tf = tetForces[entry.tetIndex];
		if ( entry.localCorner == 0u ) {
			fSum = fSum + makeF3( tf.force0DetF.x, tf.force0DetF.y, tf.force0DetF.z );
		} else if ( entry.localCorner == 1u ) {
			fSum = fSum + makeF3( tf.force1Energy.x, tf.force1Energy.y, tf.force1Energy.z );
		} else if ( entry.localCorner == 2u ) {
			fSum = fSum + makeF3( tf.force2VmStress.x, tf.force2VmStress.y, tf.force2VmStress.z );
		} else {
			fSum = fSum + makeF3( tf.force3Alpha.x, tf.force3Alpha.y, tf.force3Alpha.z );
		}
	}

	const FemVec3 grav = makeF3( params.gravityX, params.gravityY, params.gravityZ );
	const FemVec3 acc = fSum * invMass + grav;
	const float damp = fClamp( params.globalDamping * n.velDamp.w, 0.0f, 1.0f );
	FemVec3 vel = ( makeF3( n.velDamp.x, n.velDamp.y, n.velDamp.z ) + acc * params.dtS ) * damp;
	FemVec3 pos = makeF3( n.posInvMass.x, n.posInvMass.y, n.posInvMass.z ) + vel * params.dtS;

	if ( params.enableFloor != 0u && pos.z < params.floorZ ) {
		pos.z = params.floorZ;
		if ( vel.z < 0.0f ) {
			vel.z = -vel.z * params.floorRestitution;
		}
		const float slipScale = fClamp( 1.0f - params.floorFriction, 0.0f, 1.0f );
		vel.x *= slipScale;
		vel.y *= slipScale;
	}

	n.posInvMass = makeF4( pos.x, pos.y, pos.z, invMass );
	n.velDamp = makeF4( vel.x, vel.y, vel.z, n.velDamp.w );
	nodes[nodeIdx] = n;
}

} // namespace fem_detail
} // namespace frontier
} // namespace physics
} // namespace engine

#undef ORRA_FEM_THREAD
#undef ORRA_FEM_DEVICE
#undef ORRA_FEM_NO_FP_CONTRACT

#endif // ORRA_ENGINE_PHYSICS_FRONTIER_NEXT_HYPERELASTIC_FEM_AND_DYNAMIC_SLICING_H
