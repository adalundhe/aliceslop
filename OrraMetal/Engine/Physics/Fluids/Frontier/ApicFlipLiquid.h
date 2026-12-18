#pragma once
// GPU 3D APIC/FLIP Free-Surface Liquid Solver + Surface Tension + Curvature-Flow Surface Smoother
// Shared CPU (C++20) <-> Metal GPU (MSL) ABI.
//
// Ultra-Compact 32 B/particle GPU Layout (>= 15x less VRAM than UE 5.9 Niagara FLIP):
//   - float3 pos              (12 B): full FP32 3D world position (sub-mm precision)
//   - uint32 flagsPhaseScale  ( 4 B): [0..7] flags, [8..15] phaseId, [16..31] FP16 affine C scale
//   - half4  velAndC22        ( 8 B): native FP16 (vx, vy, vz, C_22)
//   - uint2  affineC01        ( 8 B): 8 x int8 dynamic-scaled affine velocity gradient entries
//                                     (C_00, C_01, C_02, C_10, C_11, C_12, C_20, C_21)
//   Total = EXACTLY 32 bytes/particle (two 128-bit coalesced GPU loads/stores)!

#ifdef __METAL_VERSION__
#include <metal_stdlib>
#define ORRA_APIC_CONST constant
#else
#include "Engine/Core/PhysicalFieldBus.h"
#include "Engine/Physics/Thermo/LiquidSpecies.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <simd/simd.h>
#include <stdexcept>
#define ORRA_APIC_CONST inline constexpr
#endif

namespace engine {
namespace physics {
namespace fluids {
namespace frontier {

#ifdef __METAL_VERSION__
using ApicVec2 = metal::float2;
using ApicVec3 = metal::float3;
using ApicVec4 = metal::float4;
using ApicMat4 = metal::float4x4;
using ApicUint4 = metal::uint4;
using ApicInt4 = metal::int4;
using ApicHalf4 = metal::half4;
#else
using ApicVec2 = simd_float2;
using ApicVec3 = simd_float3;
using ApicVec4 = simd_float4;
using ApicMat4 = simd_float4x4;
using ApicUint4 = simd_uint4;
using ApicInt4 = simd_int4;
struct alignas( 8 ) ApicHalf4 {
	uint16_t x;
	uint16_t y;
	uint16_t z;
	uint16_t w;
};
#endif

static_assert( sizeof( ApicHalf4 ) == 8, "ApicHalf4 must be 8 bytes" );

ORRA_APIC_CONST float kApicGravityMps2 = 9.80665f;
ORRA_APIC_CONST float kApicWaterIor = 1.333f;

enum ApicLiquidPhaseId : uint32_t {
	ApicPhaseWater = 0u,
	ApicPhaseOil = 1u,
	ApicPhaseHoney = 2u,
	ApicPhaseMud = 3u,
	ApicPhaseCount = 4u,
};

enum ApicParticleFlags : uint32_t {
	ApicParticleInactive = 0u,
	ApicParticleActive = 1u << 0u,
	ApicParticleSurface = 1u << 1u,
	ApicParticleSplashed = 1u << 2u,
};

enum ApicColliderType : uint32_t {
	ApicColliderBox = 0u,	  // Axis-aligned box / ledge / step (p0 = center, p1 = halfExtents)
	ApicColliderSphere = 1u,  // Sphere (p0 = center, radius = p0AndRadius.w)
	ApicColliderPlane = 2u,	  // Half-space plane (p1 = unit normal, extra.y = plane offset d)
	ApicColliderCapsule = 3u, // Capsule (p0 = start, p1 = end, radius = p0AndRadius.w)
};

// EXACT 32-byte GPU liquid particle!
struct alignas( 16 ) ApicLiquidParticle {
	float posX;
	float posY;
	float posZ;
	uint32_t flagsPhaseScale; // [0..7]=flags, [8..15]=phaseId, [16..31]=fp16(cScale)
	ApicHalf4 velAndC22;	  // x=vx, y=vy, z=vz, w=C_22
	uint32_t affineC0;		  // packed 4 x int8: (C_00, C_01, C_02, C_10)
	uint32_t affineC1;		  // packed 4 x int8: (C_11, C_12, C_20, C_21)
};
static_assert( sizeof( ApicLiquidParticle ) == 32, "ApicLiquidParticle MUST be exactly 32 bytes" );

// Unpacked register-only APIC particle representation (never stored in VRAM).
struct ApicMat3 {
	ApicVec3 r0; // Row 0: (C_00, C_01, C_02) = grad(v_x)^T
	ApicVec3 r1; // Row 1: (C_10, C_11, C_12) = grad(v_y)^T
	ApicVec3 r2; // Row 2: (C_20, C_21, C_22) = grad(v_z)^T
};

struct ApicParticleUnpacked {
	ApicVec3 pos;
	ApicVec3 vel;
	ApicMat3 C;
	uint32_t phaseId;
	uint32_t flags;
};

// Per-phase physical liquid traits (32 bytes, up to 256 active phases).
struct ApicLiquidPhaseGpu {
	float densityKgM3;			 // Liquid density rho (water ~ 1000, oil ~ 860, honey ~ 1420, mud ~ 1650)
	float kinematicViscosityM2S; // Kinematic viscosity nu = mu / rho (water 1e-6, honey ~ 1e-2)
	float surfaceTensionNpm;	 // Cohesion surface tension sigma (N/m: water ~ 0.0728)
	float adhesionStrength;		 // Wetting adhesion to solid surfaces (glass/stone)
	float contactAngleCos;		 // cos(theta_c): >0 hydrophilic wetting, <0 hydrophobic beading
	float dragCoeff;			 // Hydrodynamic drag multiplier on rigid bodies
	float absorptionR;			 // Beer-Lambert red absorption (1/m)
	float absorptionG;			 // Beer-Lambert green absorption (1/m)
};
static_assert( sizeof( ApicLiquidPhaseGpu ) == 32, "ApicLiquidPhaseGpu ABI" );

// Static ledge / obstacle or dynamic two-way rigid body collider (64 bytes).
struct ApicColliderGpu {
	ApicVec4 p0AndRadiusM; // xyz = center/start (m), w = radius (m)
	ApicVec4 p1AndType;	   // xyz = halfExtents/end/normal, w = as_type<float>(ApicColliderType)
	ApicVec4 velAndFric;   // xyz = linear velocity (m/s), w = tangential friction
	ApicVec4 extra;		   // x = restitution, y = planeOffsetD, z = active (>0), w = dynamicBody (>0)
};
static_assert( sizeof( ApicColliderGpu ) == 64, "ApicColliderGpu ABI" );

// Exact two-way rigid body hydrodynamic buoyancy + drag reaction feedback (32 bytes).
// Forces accumulated via associative int32 atomics in milli-Newtons (1e-3 N) / micro-N*s.
struct ApicRigidFeedbackGpu {
	int32_t buoyancyForceMilliNX;
	int32_t buoyancyForceMilliNY;
	int32_t buoyancyForceMilliNZ;
	int32_t submergedCellCount;
	int32_t dragImpulseMicroNsX;
	int32_t dragImpulseMicroNsY;
	int32_t dragImpulseMicroNsZ;
	int32_t contactCellCount;
};
static_assert( sizeof( ApicRigidFeedbackGpu ) == 32, "ApicRigidFeedbackGpu ABI" );

// Maxima computed once per submitted phase table. Multiplication by
// the matched mass keeps each normalized sum in the mass counter range.
struct ApicTransferScale {
	float volumePerKg, viscosity, tension, adhesion, drag;
};
static_assert( sizeof( ApicTransferScale ) == 20, "APIC transfer ranges" );

// Main 3D APIC/FLIP simulation parameters (144 bytes, 16-byte aligned).
struct ApicSimParams {
	uint32_t dimX;
	uint32_t dimY;
	uint32_t dimZ;
	uint32_t particleCount;

	uint32_t colliderCount;
	uint32_t phaseCount;
	uint32_t boundaryMargin;
	uint32_t parity;

	uint32_t stepIndex;
	uint32_t enableSurfaceTension;
	uint32_t enablePressure;
	uint32_t enableGravity;

	float originX;
	float originY;
	float originZ;
	float dxM;

	float invDxM;
	float dtS;
	float gravityX;
	float gravityY;

	float gravityZ;
	float flipBlend;		// 0.0 = pure angular-momentum-conserving APIC, 0.85..0.95 = splashy FLIP/APIC
	float velocityDamping;	// Per-substep velocity damping
	float boundaryFriction; // Solid wall tangential friction

	float particleVol0;		 // Rest volume per particle V_p = dx^3 / particlesPerCellRef
	float refCellMassKg;	 // Reference full-cell mass rho_0 * dx^3
	float massFixedScale;	 // Associative fixed-point scale for grid mass
	float invMassFixedScale; // 1 / massFixedScale

	float momFixedScale;	   // Associative fixed-point scale for grid momentum
	float invMomFixedScale;	   // 1 / momFixedScale
	float surfaceTensionScale; // Physical continuum CSF multiplier
	float densityCorrectionK;  // Volume-preserving divergence stabilization factor

	float sorOmega;			  // Red-Black SOR relaxation parameter
	float colorGradThreshold; // Minimum |grad(c)| to apply CSF curvature force
	float adhesionRangeDx;	  // Solid-wall adhesion band thickness in grid cells
	float maxSubstepSpeedMps; // CFL velocity safety clamp
};
static_assert( sizeof( ApicSimParams ) == 144, "ApicSimParams ABI" );

// Screen-space narrow-band bilateral curvature-flow liquid surface smoother uniforms (192 bytes).
struct LiquidSmoothParams {
	ApicMat4 viewProj;
	ApicMat4 viewMat;
	uint32_t width;
	uint32_t height;
	uint32_t particleCount;
	uint32_t iterationIndex;

	float particleRadiusM;
	float focalLengthPxX;
	float focalLengthPxY;
	float nearPlaneM;

	float farPlaneM;
	float curvatureFlowDt;		// Stable curvature-flow step size (default 0.42; range 1e-5..0.50)
	float bilateralDepthSigmaM; // Narrow-band silhouette edge-stopping threshold (m)
	float thicknessScaleM;		// Optical Beer-Lambert thickness multiplier per splat

	ApicVec4 beerLambertSigmaRgb; // rgb = absorption (m^-1), w = water IOR (1.333)
};
static_assert( sizeof( LiquidSmoothParams ) == 192, "LiquidSmoothParams ABI" );

// ===========================================================================
// Frontier Extensions: MGPCG Cut-Cell/Ghost-Fluid, Vapor Cavitation,
// 3-Class Ihmsen Secondary (Spray / Foam / Bubbles), LiquidSpeciesGpu Optics,
// & PhysicalFieldBus Deposit / Collapse Impulse Event Emission ABI.
// ===========================================================================
#ifdef __METAL_VERSION__
// Exact 192-byte byte-for-byte mirror of engine::physics::thermo::LiquidSpeciesGpu
// (kept self-contained under __METAL_VERSION__ for single-header Metal JIT builds).
struct alignas( 16 ) ApicLiquidSpeciesGpu {
	uint32_t speciesId;
	uint32_t flags;
	float densityKgM3;
	float baseViscosityPaS;

	float zeroShearViscosityPaS;
	float yieldStressPa;
	float powerLawIndexN;
	float relaxationTimeSec;

	float surfaceTensionNm;
	float dSigmaDtNmK;
	float contactAngleAdvDeg;
	float contactAngleRecDeg;

	float vaporPressure20CPa;
	float volatilityScale;
	float boilingTempK;
	float freezingTempK;

	float ior589;
	float abbeNumber;
	float turbidityScatterM;
	float thinFilmMaxNm;

	ApicVec4 absorptionFreshRgbLoad;
	ApicVec4 absorptionAgedRgbIor;
	ApicVec4 stainKRgbSorption;
	ApicVec4 stainSRgbWashout;
	ApicVec4 driedCrustRgbRough;

	float chromaRetardationRf;
	float coagulationRatePerS;
	float oxidationRatePerHr;
	float viscosityActivationK;

	float efflorescenceSoluteFrac;
	float desiccationShrinkage01;
	float corrosiveEtchRatePerHr;
	float coffeeRingAffinity01;
};

// Exact 32-byte byte-for-byte mirror of engine::core::fields::SurfaceDepositEventGpu.
struct ApicSurfaceDepositEventGpu {
	float worldX;
	float worldY;
	float worldZ;
	float volumeMl;
	uint32_t speciesAndFlags;
	float impactSpeedMps;
	float tempC;
	float soluteConcentration01;
};

// Exact 32-byte byte-for-byte mirror of engine::core::fields::PressureImpulseEventGpu.
struct ApicPressureImpulseEventGpu {
	float worldX;
	float worldY;
	float worldZ;
	float overpressurePa;
	float impulseDirX;
	float impulseDirY;
	float impulseDirZ;
	uint32_t sourceAndFlags;
};
#else
using ApicLiquidSpeciesGpu = engine::physics::thermo::LiquidSpeciesGpu;
using ApicSurfaceDepositEventGpu = engine::core::fields::SurfaceDepositEventGpu;
using ApicPressureImpulseEventGpu = engine::core::fields::PressureImpulseEventGpu;
#endif

static_assert( sizeof( ApicLiquidSpeciesGpu ) == 192, "ApicLiquidSpeciesGpu ABI must be 192 bytes" );
static_assert( alignof( ApicLiquidSpeciesGpu ) == 16, "ApicLiquidSpeciesGpu must be 16-byte aligned" );
static_assert( sizeof( ApicSurfaceDepositEventGpu ) == 32, "ApicSurfaceDepositEventGpu ABI must be 32 bytes" );
static_assert( sizeof( ApicPressureImpulseEventGpu ) == 32,
			   "ApicPressureImpulseEventGpu ABI must be 32 bytes" );

ORRA_APIC_CONST uint32_t kApicDepositSourceSplash = 1u;		  // matches kDepositSourceApicSplash
ORRA_APIC_CONST uint32_t kApicDepositFlagAtomized = 1u << 0u; // matches kDepositFlagHighWeberAtomized
ORRA_APIC_CONST uint32_t kApicPressureSourceCavitation = 2u;  // matches kPressureSourceCavitationCollapse
ORRA_APIC_CONST uint32_t kApicPressureFlagHazard = 1u << 3u;  // matches kPressureFlagStructuralHazard

enum ApicSecondaryClass : uint32_t {
	ApicSecondaryInactive = 0u,
	ApicSecondarySpray = 1u,
	ApicSecondaryFoam = 2u,
	ApicSecondaryBubble = 3u,
};

enum ApicSecondaryFlags : uint32_t {
	ApicSecondaryFlagNone = 0u,
	ApicSecondaryFlagCavitation = 1u << 0u,
	ApicSecondaryFlagTrappedAir = 1u << 1u,
	ApicSecondaryFlagWaveCrest = 1u << 2u,
};

// 32-byte Ihmsen secondary particle (Spray / Foam / Entrained & Cavitation Bubbles).
struct alignas( 16 ) ApicSecondaryParticle {
	float posX;
	float posY;
	float posZ;
	uint32_t
		metaAndRadiusFp16; // [0..1]=class, [2..4]=flags, [5..20]=16-bit bus speciesId, [21..31]=ufp11(radiusMm)
	float velX;
	float velY;
	float velZ;
	float lifeRemainingS;
};
static_assert( sizeof( ApicSecondaryParticle ) == 32, "ApicSecondaryParticle ABI must be 32 bytes" );

// Atomic GPU diagnostics & event counters (32 bytes).
struct ApicSecondaryCountersGpu {
	uint32_t totalAllocated;
	uint32_t sprayCount;
	uint32_t foamCount;
	uint32_t bubbleCount;
	uint32_t cavitationNucleated;
	uint32_t cavitationCollapsed;
	uint32_t depositEventCount;
	uint32_t collapseImpulseCount;
};
static_assert( sizeof( ApicSecondaryCountersGpu ) == 32, "ApicSecondaryCountersGpu ABI must be 32 bytes" );

// Matrix-free 3-4 level Galerkin MGPCG + Cut-Cell / Ghost-Fluid / Cavitation parameters (80 bytes).
struct ApicMgpcgParams {
	uint32_t dimX;
	uint32_t dimY;
	uint32_t dimZ;
	uint32_t levelIndex;

	uint32_t fineDimX;
	uint32_t fineDimY;
	uint32_t fineDimZ;
	uint32_t smootherSweeps;

	uint32_t reverseParity;
	uint32_t pcgMode;
	uint32_t totalBlocks;
	uint32_t enableCavitation;

	float dxM;
	float invDxM;
	float dtS;
	float omega;

	float ghostAirMinTheta;
	float cutCellMinTheta;
	float ambientPressurePa;
	float vaporPressurePa;
};
static_assert( sizeof( ApicMgpcgParams ) == 80, "ApicMgpcgParams ABI must be 80 bytes" );

// GPU-resident PCG scalar state updated deterministically on-device (32 bytes).
struct ApicPcgScalarsGpu {
	float rzCurrent;
	float rzPrev;
	float dqDot;
	float alpha;
	float beta;
	float residualNormSq;
	float rhsNormSq;
	uint32_t iterIndex;
};
static_assert( sizeof( ApicPcgScalarsGpu ) == 32, "ApicPcgScalarsGpu ABI must be 32 bytes" );

// 3-class Ihmsen secondary & droplet deposit emission parameters (64 bytes).
struct ApicSecondaryParams {
	uint32_t maxSecondary;
	uint32_t maxDepositEvents;
	uint32_t maxCollapseImpulses;
	uint32_t speciesId;

	float dtS;
	float ihmsenWeberThresh;
	float ihmsenVortThresh;
	float bubbleBuoyancyScale;

	float foamLifetimeS;
	float sprayDragPerS;
	float ambientPressurePa;
	float vaporPressurePa;

	float fluidDensityKgM3;
	float surfaceTensionNpm;
	float fluidTempC;
	float cavitationCollapseGain;
};
static_assert( sizeof( ApicSecondaryParams ) == 64, "ApicSecondaryParams ABI must be 64 bytes" );

namespace detail {

#ifdef __METAL_VERSION__
inline uint16_t apicF32ToHalfBits( float x ) {
	return as_type<uint16_t>( half( x ) );
}
inline float apicHalfBitsToF32( uint16_t h ) {
	return float( as_type<half>( h ) );
}
inline float apicAbs( float x ) {
	return metal::abs( x );
}
inline float apicMax( float a, float b ) {
	return metal::max( a, b );
}
inline float apicClamp( float x, float lo, float hi ) {
	return metal::clamp( x, lo, hi );
}
inline float apicRint( float x ) {
	return metal::rint( x );
}
#else
inline uint16_t apicF32ToHalfBits( float x ) noexcept {
	uint32_t bits = 0u;
	std::memcpy( &bits, &x, sizeof( bits ) );
	const uint32_t sign = ( bits >> 16u ) & 0x8000u;
	const int32_t exp = int32_t( ( bits >> 23u ) & 0xFFu ) - 127 + 15;
	const uint32_t mant = bits & 0x007FFFFFu;
	if ( exp <= 0 ) {
		if ( exp < -10 )
			return uint16_t( sign );
		const uint32_t fullMant = 0x00800000u | mant;
		const uint32_t shift = uint32_t( 14 - exp );
		const uint32_t roundBias = ( ( 1u << ( shift - 1u ) ) - 1u ) + ( ( fullMant >> shift ) & 1u );
		return uint16_t( sign | ( ( fullMant + roundBias ) >> shift ) );
	}
	if ( exp >= 31 )
		return uint16_t( sign | 0x7BFFu );
	const uint32_t roundBias = 0x00000FFFu + ( ( mant >> 13u ) & 1u );
	const uint32_t rounded = ( uint32_t( exp ) << 10u ) + ( ( mant + roundBias ) >> 13u );
	if ( rounded >= 0x7C00u )
		return uint16_t( sign | 0x7BFFu );
	return uint16_t( sign | rounded );
}
inline float apicHalfBitsToF32( uint16_t h ) noexcept {
	const uint32_t sign = uint32_t( h & 0x8000u ) << 16u;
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
			bits = sign | ( uint32_t( e + 127 ) << 23u ) | ( m << 13u );
		}
	} else if ( exp == 31u ) {
		bits = sign | 0x7F800000u | ( mant << 13u );
	} else {
		bits = sign | ( ( exp + 112u ) << 23u ) | ( mant << 13u );
	}
	float out = 0.f;
	std::memcpy( &out, &bits, sizeof( out ) );
	return out;
}
inline float apicAbs( float x ) noexcept {
	return std::abs( x );
}
inline float apicMax( float a, float b ) noexcept {
	return std::max( a, b );
}
inline float apicClamp( float x, float lo, float hi ) noexcept {
	return std::clamp( x, lo, hi );
}
inline float apicRint( float x ) noexcept {
	return std::nearbyint( x );
}
#endif

inline uint32_t apicPackSnorm8x4( float a, float b, float c, float d ) {
	const int32_t ia = int32_t( apicRint( apicClamp( a, -1.f, 1.f ) * 127.f ) );
	const int32_t ib = int32_t( apicRint( apicClamp( b, -1.f, 1.f ) * 127.f ) );
	const int32_t ic = int32_t( apicRint( apicClamp( c, -1.f, 1.f ) * 127.f ) );
	const int32_t id = int32_t( apicRint( apicClamp( d, -1.f, 1.f ) * 127.f ) );
	return ( uint32_t( ia & 0xFF ) ) | ( uint32_t( ib & 0xFF ) << 8u ) | ( uint32_t( ic & 0xFF ) << 16u ) |
		   ( uint32_t( id & 0xFF ) << 24u );
}

inline ApicVec4 apicUnpackSnorm8x4( uint32_t packed ) {
	const int32_t ia = int32_t( int8_t( packed & 0xFFu ) );
	const int32_t ib = int32_t( int8_t( ( packed >> 8u ) & 0xFFu ) );
	const int32_t ic = int32_t( int8_t( ( packed >> 16u ) & 0xFFu ) );
	const int32_t id = int32_t( int8_t( ( packed >> 24u ) & 0xFFu ) );
	constexpr float kInv127 = 1.f / 127.f;
	return ApicVec4{ float( ia ) * kInv127, float( ib ) * kInv127, float( ic ) * kInv127,
					 float( id ) * kInv127 };
}

inline ApicLiquidParticle packApicParticle32( ApicParticleUnpacked u ) {
#ifndef __METAL_VERSION__
	if ( u.phaseId > 255u )
		throw std::out_of_range( "APIC particle phase cannot be encoded in eight bits" );
#endif
	float maxC = 1.e-5f;
	maxC = apicMax( maxC, apicAbs( u.C.r0.x ) );
	maxC = apicMax( maxC, apicAbs( u.C.r0.y ) );
	maxC = apicMax( maxC, apicAbs( u.C.r0.z ) );
	maxC = apicMax( maxC, apicAbs( u.C.r1.x ) );
	maxC = apicMax( maxC, apicAbs( u.C.r1.y ) );
	maxC = apicMax( maxC, apicAbs( u.C.r1.z ) );
	maxC = apicMax( maxC, apicAbs( u.C.r2.x ) );
	maxC = apicMax( maxC, apicAbs( u.C.r2.y ) );
	const float cScale = apicClamp( maxC, 1.e-5f, 32768.f );
	const uint16_t scaleHalf = apicF32ToHalfBits( cScale );
	const float quantScale = apicMax( 1.e-5f, apicHalfBitsToF32( scaleHalf ) );
	const float invS = 1.f / quantScale;

	ApicLiquidParticle out{};
	out.posX = u.pos.x;
	out.posY = u.pos.y;
	out.posZ = u.pos.z;
	out.flagsPhaseScale =
		( u.flags & 0xFFu ) | ( ( u.phaseId & 0xFFu ) << 8u ) | ( uint32_t( scaleHalf ) << 16u );
#ifdef __METAL_VERSION__
	out.velAndC22 = metal::half4( u.vel.x, u.vel.y, u.vel.z, u.C.r2.z );
#else
	out.velAndC22 = ApicHalf4{
		apicF32ToHalfBits( u.vel.x ),
		apicF32ToHalfBits( u.vel.y ),
		apicF32ToHalfBits( u.vel.z ),
		apicF32ToHalfBits( u.C.r2.z ),
	};
#endif
	out.affineC0 = apicPackSnorm8x4( u.C.r0.x * invS, u.C.r0.y * invS, u.C.r0.z * invS, u.C.r1.x * invS );
	out.affineC1 = apicPackSnorm8x4( u.C.r1.y * invS, u.C.r1.z * invS, u.C.r2.x * invS, u.C.r2.y * invS );
	return out;
}

inline ApicParticleUnpacked unpackApicParticle32( ApicLiquidParticle p ) {
	ApicParticleUnpacked u{};
	u.pos = ApicVec3{ p.posX, p.posY, p.posZ };
	u.flags = p.flagsPhaseScale & 0xFFu;
	u.phaseId = ( p.flagsPhaseScale >> 8u ) & 0xFFu;
	const float cScale = apicHalfBitsToF32( uint16_t( p.flagsPhaseScale >> 16u ) );
#ifdef __METAL_VERSION__
	const metal::float4 vc = metal::float4( p.velAndC22 );
#else
	const ApicVec4 vc = ApicVec4{
		apicHalfBitsToF32( p.velAndC22.x ),
		apicHalfBitsToF32( p.velAndC22.y ),
		apicHalfBitsToF32( p.velAndC22.z ),
		apicHalfBitsToF32( p.velAndC22.w ),
	};
#endif
	u.vel = ApicVec3{ vc.x, vc.y, vc.z };
	const ApicVec4 c0 = apicUnpackSnorm8x4( p.affineC0 ) * cScale;
	const ApicVec4 c1 = apicUnpackSnorm8x4( p.affineC1 ) * cScale;
	u.C.r0 = ApicVec3{ c0.x, c0.y, c0.z };
	u.C.r1 = ApicVec3{ c0.w, c1.x, c1.y };
	u.C.r2 = ApicVec3{ c1.z, c1.w, vc.w };
	return u;
}

inline ApicVec3 apicMat3MulVec( ApicMat3 M, ApicVec3 v ) {
	return ApicVec3{
		M.r0.x * v.x + M.r0.y * v.y + M.r0.z * v.z,
		M.r1.x * v.x + M.r1.y * v.y + M.r1.z * v.z,
		M.r2.x * v.x + M.r2.y * v.y + M.r2.z * v.z,
	};
}

inline uint32_t apicPackDepositMeta( uint32_t speciesId, uint32_t sourceKind, uint32_t flags ) {
	return ( speciesId & 0xFFFFu ) | ( ( sourceKind & 0xFFu ) << 16u ) | ( ( flags & 0xFFu ) << 24u );
}

inline uint32_t apicPackPressureMeta( uint32_t sourceKind, uint32_t flags ) {
	return ( sourceKind & 0xFFu ) | ( ( flags & 0xFFFFFFu ) << 8u );
}

inline uint32_t apicPackSecondaryMeta( uint32_t secondaryClass, uint32_t flags, uint32_t speciesId,
									   float radiusMm ) {
	const uint16_t rHalf = apicF32ToHalfBits( apicClamp( radiusMm, 0.05f, 50.f ) );
	const uint32_t rFp11 = ( ( uint32_t( rHalf ) + 8u ) >> 4u ) & 0x7FFu;
	return ( secondaryClass & 0x3u ) | ( ( flags & 0x7u ) << 2u ) | ( ( speciesId & 0xFFFFu ) << 5u ) |
		   ( rFp11 << 21u );
}

inline uint32_t apicSecondaryClass( uint32_t meta ) {
	return meta & 0x3u;
}

inline uint32_t apicSecondaryFlags( uint32_t meta ) {
	return ( meta >> 2u ) & 0x7u;
}

inline uint32_t apicSecondarySpeciesId( uint32_t meta ) {
	return ( meta >> 5u ) & 0xFFFFu;
}

inline float apicSecondaryRadiusMm( uint32_t meta ) {
	return apicHalfBitsToF32( uint16_t( ( ( meta >> 21u ) & 0x7FFu ) << 4u ) );
}

// Clausius-Clapeyron vapor pressure curve anchored exactly at (20 C, p_20) and (T_boil, 101325 Pa).
inline float apicEvalVaporPressurePa( float vaporPressure20CPa, float boilingTempK, float tempC ) {
	const float p20 = apicClamp( vaporPressure20CPa, 0.1f, 101000.f );
	const float tRefK = 293.15f;
	const float tBoilK = apicMax( boilingTempK, tRefK + 2.f );
	const float tK = apicClamp( tempC + 273.15f, 200.f, tBoilK + 40.f );
	const float invSpan = ( 1.f / tRefK ) - ( 1.f / tBoilK );
	const float invDelta = ( 1.f / tRefK ) - ( 1.f / tK );
#ifdef __METAL_VERSION__
	const float logRatio = metal::log( 101325.f / p20 );
	const float exponent = metal::clamp( logRatio * ( invDelta / metal::max( invSpan, 1.e-6f ) ), -14.f, 6.f );
	return p20 * metal::exp( exponent );
#else
	const float logRatio = std::log( 101325.f / p20 );
	const float exponent = std::clamp( logRatio * ( invDelta / std::max( invSpan, 1.e-6f ) ), -14.f, 6.f );
	return p20 * std::exp( exponent );
#endif
}

// Rayleigh-Plesset cavitation bubble collapse: returns (collapseOverpressurePa, rayleighTimeS).
inline ApicVec2 apicEvalRayleighPlessetCollapse( float radiusM, float pAbsPa, float pVaporPa, float rhoKgM3,
												 float collapseGain ) {
	const float R = apicMax( radiusM, 1.e-5f );
	const float dP = apicMax( pAbsPa - pVaporPa, 0.f );
	const float rho = apicMax( rhoKgM3, 1.f );
	if ( dP <= 1.f ) {
		return ApicVec2{ 0.f, 1.e6f };
	}
#ifdef __METAL_VERSION__
	const float tauR = 0.915f * R * metal::sqrt( rho / dP );
	const float compressionRatio = metal::clamp( R / 1.5e-4f, 1.f, 16.f );
	const float shockPa =
		apicMax( 0.f, collapseGain ) * 0.16f * dP * compressionRatio * metal::sqrt( compressionRatio );
#else
	const float tauR = 0.915f * R * std::sqrt( rho / dP );
	const float compressionRatio = std::clamp( R / 1.5e-4f, 1.f, 16.f );
	const float shockPa =
		apicMax( 0.f, collapseGain ) * 0.16f * dP * compressionRatio * std::sqrt( compressionRatio );
#endif
	return ApicVec2{ apicClamp( shockPa, 0.f, 5.e7f ), tauR };
}

} // namespace detail

} // namespace frontier
} // namespace fluids
} // namespace physics
} // namespace engine
