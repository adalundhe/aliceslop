#pragma once
// Obstacle-Aware 3D 2nd-Order MUSCL / Kurganov-Tadmor Compressible Euler Blast & Acoustic Overpressure Solver
// Shared CPU (C++20) <-> Metal 3.1 GPU (MSL) ABI & Analytical Primitive/Flux Helpers.
//
// Physics Foundations:
//   - 3D Compressible Euler conservation laws for ideal polytropic gas (gamma = 1.4):
//       U = (rho, rho*ux, rho*uy, rho*uz, E),  p = (gamma - 1) * (E - 0.5 * rho * |u|^2)
//   - 2nd-order MUSCL primitive reconstruction with TVD generalized minmod slope limiter
//   - Kurganov-Tadmor / Rusanov central-upwind numerical interface flux + SSP-RK2 time integration
//   - Exact reflective slip-wall solid obstacle ghost states producing physical Rankine-Hugoniot
//     reflected overpressure (> 2x incident), ground Mach stems, barrier diffraction shadows,
//     and corridor channeling
//   - Per-cell & probe peak overpressure (Pa), positive-phase impulse (Pa*s), and acoustic SPL (dB)

#ifdef __METAL_VERSION__
#include <metal_stdlib>
#define ORRA_BLAST_CONST static constant constexpr
#define ORRA_BLAST_THREAD thread
#else
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <simd/simd.h>
#include <type_traits>
#define ORRA_BLAST_CONST inline constexpr
#define ORRA_BLAST_THREAD
#endif

namespace engine {
namespace physics {
namespace frontier {

#ifdef __METAL_VERSION__
using BlastVec3 = metal::float3;
using BlastVec4 = metal::float4;
#else
using BlastVec3 = simd_float3;
using BlastVec4 = simd_float4;
#endif

ORRA_BLAST_CONST float kBlastStdAtmPa = 101325.0f;
ORRA_BLAST_CONST float kBlastAmbientAirDensityKgM3 = 1.2041f;
ORRA_BLAST_CONST float kBlastAmbientTempK = 293.15f;
ORRA_BLAST_CONST float kBlastDryAirGasConstant = 287.058f;
ORRA_BLAST_CONST float kBlastGammaAir = 1.4f;
ORRA_BLAST_CONST float kBlastAcousticRefPa = 2.0e-5f;

enum BlastObstacleType : uint32_t {
	BlastObstacleBox = 0u,		 // Axis-aligned box: p0 = center, p1 = halfExtents
	BlastObstacleSphere = 1u,	 // Sphere: p0 = center, p1AndRadius.w = radius
	BlastObstaclePlane = 2u,	 // Half-space solid: dot(n, x) <= d (p1 = unit normal, p1AndRadius.w = d)
	BlastObstacleCylinderZ = 3u, // Vertical pillar: p0 = center, p1.z = halfHeight, p1AndRadius.w = radius
};

enum BlastBoundaryMode : uint32_t {
	BlastBoundaryOpenAll = 0u,		 // Transmissive outflow on all 6 domain faces
	BlastBoundaryRigidFloor = 1u,	 // Rigid reflective ground plane at z == 0, open sides & top (Mach stems)
	BlastBoundaryClosedChamber = 2u, // Rigid reflective walls on all 6 faces
};

enum BlastDetonationProfile : uint32_t {
	BlastProfileGaussian = 0u,
	BlastProfileSedovTopHat = 1u,
};

// Exact 32-byte conservative 3D Euler cell state + cumulative damage/impulse telemetry.
struct alignas( 16 ) BlastCellState {
	BlastVec4 rhoMom;	  // x = rho (kg/m^3), yzw = momentum rho*u (kg/(m^2*s))
	BlastVec4 energyMeta; // x = total energy E (J/m^3), y = peakOverpressurePa, z = positiveImpulsePaS,
						  // w = solidMask01 (>= 0.5 => solid reflective obstacle cell)
};
static_assert( sizeof( BlastCellState ) == 32u, "BlastCellState ABI must be 32 bytes" );

// Exact 48-byte solid obstacle descriptor for shock reflection, diffraction & corridor channeling.
struct alignas( 16 ) BlastObstacleGpu {
	BlastVec4 p0AndType;   // xyz = center (m), w = bitcast<float>(BlastObstacleType)
	BlastVec4 p1AndRadius; // xyz = halfExtents / unit normal, w = radius (m) or plane offset d
	BlastVec4 flags;	   // x = active (>0), y = reflectivity [0..1] (1 = rigid wall), z = pad, w = pad
};
static_assert( sizeof( BlastObstacleGpu ) == 48u, "BlastObstacleGpu ABI must be 48 bytes" );

// Exact 48-byte blast detonation / overpressure energy source descriptor.
struct alignas( 16 ) BlastSourceGpu {
	BlastVec4 posAndRadiusM;		 // xyz = world epicenter (m), w = core radius (m)
	BlastVec4 energyAndOverpressure; // x = peakOverpressurePa, y = fireballTempExcessK,
									 // z = outwardBlastVelMps, w = densityRatio (>= 0.25)
	BlastVec4 flags;				 // x = active (>0), y = BlastDetonationProfile, z = pad, w = pad
};
static_assert( sizeof( BlastSourceGpu ) == 48u, "BlastSourceGpu ABI must be 48 bytes" );

// Exact 32-byte world-space overpressure / shatter / acoustic SPL probe descriptor.
struct alignas( 16 ) BlastProbeGpu {
	BlastVec4 posAndThresholdPa; // xyz = world position (m), w = custom shatter/damage threshold (Pa)
	BlastVec4 normalAndActive;	 // xyz = surface outward normal, w = active (>0)
};
static_assert( sizeof( BlastProbeGpu ) == 32u, "BlastProbeGpu ABI must be 32 bytes" );

// Exact 32-byte probe sample output (overpressure, impulse, acoustic SPL dB, blast wind & temperature).
struct alignas( 16 ) BlastProbeSample {
	float overpressurePa;
	float peakOverpressurePa;
	float positiveImpulsePaS;
	float acousticSplDb;
	float velX;
	float velY;
	float velZ;
	float temperatureK;
};
static_assert( sizeof( BlastProbeSample ) == 32u, "BlastProbeSample ABI must be 32 bytes" );

// Exact 112-byte 3D compressible Euler simulation uniform block.
struct alignas( 16 ) BlastSimParams {
	uint32_t dimX;
	uint32_t dimY;
	uint32_t dimZ;
	uint32_t obstacleCount;

	uint32_t probeCount;
	uint32_t stepIndex;
	uint32_t boundaryMode;
	uint32_t rkStage; // 0 = SSP-RK2 stage 1 (U^n -> U^*), 1 = stage 2 (0.5*U^n + 0.5*(U^* + dt*L(U^*)))

	float originX;
	float originY;
	float originZ;
	float dxM;

	float invDxM;
	float dtS;
	float cflNumber;
	float gamma;

	float ambientPressurePa;
	float ambientDensityKgM3;
	float ambientTempK;
	float gasConstantR;

	float minDensityKgM3;
	float minPressurePa;
	float acousticDampingPerS;
	float slopeLimiterBeta;

	float glassShatterPa;
	float structuralDamagePa;
	float eardrumRupturePa;
	uint32_t useSecondOrderMuscl;
};
static_assert( sizeof( BlastSimParams ) == 112u, "BlastSimParams ABI must be 112 bytes" );

#ifndef __METAL_VERSION__
static_assert( std::is_trivially_copyable_v<BlastCellState> && std::is_standard_layout_v<BlastCellState> );
static_assert( std::is_trivially_copyable_v<BlastObstacleGpu> && std::is_standard_layout_v<BlastObstacleGpu> );
static_assert( std::is_trivially_copyable_v<BlastSourceGpu> && std::is_standard_layout_v<BlastSourceGpu> );
static_assert( std::is_trivially_copyable_v<BlastProbeGpu> && std::is_standard_layout_v<BlastProbeGpu> );
static_assert( std::is_trivially_copyable_v<BlastProbeSample> && std::is_standard_layout_v<BlastProbeSample> );
static_assert( std::is_trivially_copyable_v<BlastSimParams> && std::is_standard_layout_v<BlastSimParams> );
#endif

namespace blast_detail {

struct BlastPrim {
	float rho;
	float ux;
	float uy;
	float uz;
	float p;
};

struct BlastCons {
	float rho;
	float mx;
	float my;
	float mz;
	float E;
};

#ifdef __METAL_VERSION__
inline float bAbs( float x ) {
	return metal::fabs( x );
}
inline float bMin( float a, float b ) {
	return metal::min( a, b );
}
inline float bMax( float a, float b ) {
	return metal::max( a, b );
}
inline float bClamp( float x, float lo, float hi ) {
	return metal::clamp( x, lo, hi );
}
inline float bSqrt( float x ) {
	return metal::sqrt( metal::max( 0.0f, x ) );
}
inline float bExp( float x ) {
	return metal::exp( metal::clamp( x, -60.0f, 60.0f ) );
}
inline float bLog10( float x ) {
	return metal::log10( metal::max( x, 1.0e-30f ) );
}
inline uint32_t bFloatToUintBits( float x ) {
	return as_type<uint32_t>( x );
}
#else
inline float bAbs( float x ) noexcept {
	return std::fabs( x );
}
inline float bMin( float a, float b ) noexcept {
	return std::min( a, b );
}
inline float bMax( float a, float b ) noexcept {
	return std::max( a, b );
}
inline float bClamp( float x, float lo, float hi ) noexcept {
	return std::clamp( x, lo, hi );
}
inline float bSqrt( float x ) noexcept {
	return std::sqrt( std::max( 0.0f, x ) );
}
inline float bExp( float x ) noexcept {
	return std::exp( std::clamp( x, -60.0f, 60.0f ) );
}
inline float bLog10( float x ) noexcept {
	return std::log10( std::max( x, 1.0e-30f ) );
}
inline uint32_t bFloatToUintBits( float x ) noexcept {
	uint32_t bits = 0u;
	std::memcpy( &bits, &x, sizeof( bits ) );
	return bits;
}
#endif

inline uint32_t blastCellIdx( uint32_t x, uint32_t y, uint32_t z, uint32_t dimX, uint32_t dimY ) {
	return ( z * dimY + y ) * dimX + x;
}

inline float blastOverpressureToSplDb( float overpressurePa ) {
	const float magPa = bMax( bAbs( overpressurePa ), kBlastAcousticRefPa );
	return 20.0f * bLog10( magPa / kBlastAcousticRefPa );
}

// Generalized TVD minmod slope limiter (beta == 1.0 -> classical minmod; beta == 2.0 -> MC/superbee bound).
inline float blastMinmod( float dl, float dr, float beta ) {
	if ( dl * dr <= 0.0f ) {
		return 0.0f;
	}
	const float sgn = ( dl > 0.0f ) ? 1.0f : -1.0f;
	const float a = beta * bAbs( dl );
	const float b = beta * bAbs( dr );
	const float c = 0.5f * bAbs( dl + dr );
	return sgn * bMin( bMin( a, b ), c );
}

inline BlastPrim blastConsToPrim( BlastCons U, float gamma, float minRho, float minP ) {
	const float rho = bMax( minRho, U.rho );
	const float invRho = 1.0f / rho;
	const float ux = U.mx * invRho;
	const float uy = U.my * invRho;
	const float uz = U.mz * invRho;
	const float kin = 0.5f * rho * ( ux * ux + uy * uy + uz * uz );
	const float p = bMax( minP, ( gamma - 1.0f ) * ( U.E - kin ) );
	return BlastPrim{ rho, ux, uy, uz, p };
}

inline BlastCons blastPrimToCons( BlastPrim W, float gamma, float minRho, float minP ) {
	const float rho = bMax( minRho, W.rho );
	const float p = bMax( minP, W.p );
	const float kin = 0.5f * rho * ( W.ux * W.ux + W.uy * W.uy + W.uz * W.uz );
	const float E = p / bMax( 1.0e-4f, gamma - 1.0f ) + kin;
	return BlastCons{ rho, rho * W.ux, rho * W.uy, rho * W.uz, E };
}

inline BlastCons blastEulerFluxAxis( BlastPrim W, BlastCons U, uint32_t axis ) {
	if ( axis == 0u ) {
		const float un = W.ux;
		return BlastCons{ U.mx, U.mx * un + W.p, U.my * un, U.mz * un, ( U.E + W.p ) * un };
	}
	if ( axis == 1u ) {
		const float un = W.uy;
		return BlastCons{ U.my, U.mx * un, U.my * un + W.p, U.mz * un, ( U.E + W.p ) * un };
	}
	const float un = W.uz;
	return BlastCons{ U.mz, U.mx * un, U.my * un, U.mz * un + W.p, ( U.E + W.p ) * un };
}

// Positivity-preserving Einfeldt-Roe HLLC 3-wave Riemann numerical flux along axis (0=X, 1=Y, 2=Z).
// Resolves shocks, contact discontinuities, and rigid slip-wall reflections with minimal dissipation
// while preserving exact zero mass/energy flux on symmetric reflective walls (S* == 0).
inline BlastCons blastKtRusanovFlux( BlastPrim WL, BlastPrim WR, uint32_t axis, float gamma, float minRho,
									 float minP ) {
	const BlastCons UL = blastPrimToCons( WL, gamma, minRho, minP );
	const BlastCons UR = blastPrimToCons( WR, gamma, minRho, minP );
	const BlastCons FL = blastEulerFluxAxis( WL, UL, axis );
	const BlastCons FR = blastEulerFluxAxis( WR, UR, axis );

	const float rhoL = bMax( minRho, WL.rho );
	const float rhoR = bMax( minRho, WR.rho );
	const float pL = bMax( minP, WL.p );
	const float pR = bMax( minP, WR.p );
	const float cL = bSqrt( gamma * pL / rhoL );
	const float cR = bSqrt( gamma * pR / rhoR );
	const float uL = ( axis == 0u ) ? WL.ux : ( axis == 1u ? WL.uy : WL.uz );
	const float uR = ( axis == 0u ) ? WR.ux : ( axis == 1u ? WR.uy : WR.uz );

	const float sqL = bSqrt( rhoL );
	const float sqR = bSqrt( rhoR );
	const float invSq = 1.0f / bMax( sqL + sqR, 1.0e-6f );
	const float uxRoe = ( sqL * WL.ux + sqR * WR.ux ) * invSq;
	const float uyRoe = ( sqL * WL.uy + sqR * WR.uy ) * invSq;
	const float uzRoe = ( sqL * WL.uz + sqR * WR.uz ) * invSq;
	const float uRoe = ( axis == 0u ) ? uxRoe : ( axis == 1u ? uyRoe : uzRoe );
	const float hL = ( UL.E + pL ) / rhoL;
	const float hR = ( UR.E + pR ) / rhoR;
	const float hRoe = ( sqL * hL + sqR * hR ) * invSq;
	const float v2Roe = uxRoe * uxRoe + uyRoe * uyRoe + uzRoe * uzRoe;
	const float cRoe = bSqrt( bMax( 1.0f, ( gamma - 1.0f ) * bMax( 1.0f, hRoe - 0.5f * v2Roe ) ) );

	const float sL = bMin( uL - cL, uRoe - cRoe );
	const float sR = bMax( uR + cR, uRoe + cRoe );
	if ( sL >= 0.0f ) {
		return FL;
	}
	if ( sR <= 0.0f ) {
		return FR;
	}

	const float qL = rhoL * ( sL - uL );
	const float qR = rhoR * ( sR - uR );
	const float denom = qL - qR;
	const float safeDenom = ( bAbs( denom ) > 1.0e-6f ) ? denom : ( denom < 0.0f ? -1.0e-6f : 1.0e-6f );
	const float sStar = bClamp( ( pR - pL + uL * qL - uR * qR ) / safeDenom, sL + 1.0e-4f, sR - 1.0e-4f );

	if ( sStar >= 0.0f ) {
		const float rhoStar = qL / ( sL - sStar );
		const float eStar = UL.E / rhoL + ( sStar - uL ) * ( sStar + pL / bMin( qL, -1.0e-6f ) );
		const float mxStar = ( axis == 0u ) ? ( rhoStar * sStar ) : ( rhoStar * WL.ux );
		const float myStar = ( axis == 1u ) ? ( rhoStar * sStar ) : ( rhoStar * WL.uy );
		const float mzStar = ( axis == 2u ) ? ( rhoStar * sStar ) : ( rhoStar * WL.uz );
		return BlastCons{
			FL.rho + sL * ( rhoStar - UL.rho ),		FL.mx + sL * ( mxStar - UL.mx ),
			FL.my + sL * ( myStar - UL.my ),		FL.mz + sL * ( mzStar - UL.mz ),
			FL.E + sL * ( rhoStar * eStar - UL.E ),
		};
	}

	const float rhoStar = qR / ( sR - sStar );
	const float eStar = UR.E / rhoR + ( sStar - uR ) * ( sStar + pR / bMax( qR, 1.0e-6f ) );
	const float mxStar = ( axis == 0u ) ? ( rhoStar * sStar ) : ( rhoStar * WR.ux );
	const float myStar = ( axis == 1u ) ? ( rhoStar * sStar ) : ( rhoStar * WR.uy );
	const float mzStar = ( axis == 2u ) ? ( rhoStar * sStar ) : ( rhoStar * WR.uz );
	return BlastCons{
		FR.rho + sR * ( rhoStar - UR.rho ),		FR.mx + sR * ( mxStar - UR.mx ),
		FR.my + sR * ( myStar - UR.my ),		FR.mz + sR * ( mzStar - UR.mz ),
		FR.E + sR * ( rhoStar * eStar - UR.E ),
	};
}

inline float blastEncodeSolidMask( float reflectivity ) {
	return 1.0f + bClamp( reflectivity, 0.0f, 1.0f );
}

inline float blastSolidReflectivity( BlastCellState s ) {
	return bClamp( s.energyMeta.w - 1.0f, 0.0f, 1.0f );
}

inline BlastPrim blastReflectPrimAxis( BlastPrim W, uint32_t axis, float reflectivity ) {
	BlastPrim R = W;
	const float r = bClamp( reflectivity, 0.0f, 1.0f );
	if ( axis == 0u ) {
		R.ux = -W.ux * r;
	} else if ( axis == 1u ) {
		R.uy = -W.uy * r;
	} else {
		R.uz = -W.uz * r;
	}
	return R;
}

inline float blastEvalObstacleSdf( BlastObstacleGpu ob, BlastVec3 pos ) {
	const uint32_t type = bFloatToUintBits( ob.p0AndType.w );
	if ( type == BlastObstacleBox ) {
		const float dx = bAbs( pos.x - ob.p0AndType.x ) - ob.p1AndRadius.x;
		const float dy = bAbs( pos.y - ob.p0AndType.y ) - ob.p1AndRadius.y;
		const float dz = bAbs( pos.z - ob.p0AndType.z ) - ob.p1AndRadius.z;
		const float ox = bMax( dx, 0.0f );
		const float oy = bMax( dy, 0.0f );
		const float oz = bMax( dz, 0.0f );
		const float outDist = bSqrt( ox * ox + oy * oy + oz * oz );
		const float inDist = bMin( bMax( dx, bMax( dy, dz ) ), 0.0f );
		return outDist + inDist;
	}
	if ( type == BlastObstacleSphere ) {
		const float dx = pos.x - ob.p0AndType.x;
		const float dy = pos.y - ob.p0AndType.y;
		const float dz = pos.z - ob.p0AndType.z;
		return bSqrt( dx * dx + dy * dy + dz * dz ) - ob.p1AndRadius.w;
	}
	if ( type == BlastObstacleCylinderZ ) {
		const float dx = pos.x - ob.p0AndType.x;
		const float dy = pos.y - ob.p0AndType.y;
		const float radial = bSqrt( dx * dx + dy * dy ) - ob.p1AndRadius.w;
		const float axial = bAbs( pos.z - ob.p0AndType.z ) - ob.p1AndRadius.z;
		const float orad = bMax( radial, 0.0f );
		const float oax = bMax( axial, 0.0f );
		return bSqrt( orad * orad + oax * oax ) + bMin( bMax( radial, axial ), 0.0f );
	}
	// Plane: dot(n, pos) - d (solid where <= 0)
	const float nx = ob.p1AndRadius.x;
	const float ny = ob.p1AndRadius.y;
	const float nz = ob.p1AndRadius.z;
	const float invLen = 1.0f / bMax( 1.0e-6f, bSqrt( nx * nx + ny * ny + nz * nz ) );
	return ( nx * pos.x + ny * pos.y + nz * pos.z ) * invLen - ob.p1AndRadius.w;
}

} // namespace blast_detail

} // namespace frontier
} // namespace physics
} // namespace engine

#undef ORRA_BLAST_CONST
#undef ORRA_BLAST_THREAD
