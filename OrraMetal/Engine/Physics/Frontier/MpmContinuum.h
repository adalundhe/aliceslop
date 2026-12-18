#pragma once
// GPU MLS-MPM Multi-Material Continuum Solver — Shared CPU (C++20) <-> Metal GPU (MSL) ABI.
// Based on Hu et al. (SIGGRAPH 2018) Moving Least Squares Material Point Method with
// 48-byte ultra-lean packed SoA particles, fixed-point associative atomic grid,
// unified 4-law constitutive models (Fixed-Corotated Elastic/Viscoelastic,
// Snow + Drucker-Prager Granular Mud/Sand, Brittle von Mises + Damage Softening,
// Weakly Compressible Tait Liquid/Slurry), and Two-Way Rigid/Character Collider Coupling.

#ifdef __METAL_VERSION__
#include <metal_stdlib>
#else
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <simd/simd.h>
#endif

namespace engine {
namespace physics {
namespace frontier {

#ifdef __METAL_VERSION__
using MpmVec3 = metal::float3;
using MpmVec4 = metal::float4;
using MpmUint4 = metal::uint4;
using MpmInt4 = metal::int4;
#else
using MpmVec3 = simd_float3;
using MpmVec4 = simd_float4;
using MpmUint4 = simd_uint4;
using MpmInt4 = simd_int4;
#endif

// Unified constitutive models supported simultaneously in the same MLS-MPM grid.
enum MpmConstitutiveModel : uint32_t {
	MpmModelElastic = 0u,	   // Fixed-Corotated hyperelastic + optional Kelvin-Voigt viscoelasticity
	MpmModelSnowGranular = 1u, // Stomakhin Snow SVD clamping + Klár Drucker-Prager granular mud/sand
	MpmModelBrittle = 2u,	   // von Mises / Rankine yield + irreversible phase-field damage softening
	MpmModelLiquid = 3u,	   // Weakly compressible Tait EOS liquid/slurry + Newtonian viscosity
};

enum MpmColliderType : uint32_t {
	MpmColliderSphere = 0u,
	MpmColliderCapsule = 1u,
	MpmColliderPlane = 2u,
};

// Packed particle flag bits (3 bits in stream 0.y bits [24..26]).
enum MpmParticleFlagBits : uint32_t {
	MpmParticleInactive = 0u,
	MpmParticleActive = 1u << 0u,
	MpmParticleGranularDp = 1u << 1u, // Within SnowGranular: 0 = cohesive snow, 1 = Drucker-Prager mud/sand
	MpmParticleSticky = 1u << 2u,
};

// Per-material GPU table entry (64 bytes, 16-byte aligned).
// Populated directly from Orra's MaterialTraits (Young's E, Poisson nu, density, yield, toughness, wetness).
struct MpmMaterialGpu {
	float densityKgM3;			 // Rest mass density rho_0
	float lameMuPa;				 // First Lamé parameter mu = E / (2(1+nu))
	float lameLambdaPa;			 // Second Lamé parameter lambda = E*nu / ((1+nu)(1-2*nu))
	float yieldStressPa;		 // von Mises / tensile fracture stress or granular cohesion scale
	float viscosityPaS;			 // Dynamic viscosity (liquid) or Kelvin-Voigt damping (elastic)
	float critCompression;		 // Snow theta_c (e.g. 0.025) or liquid bulk modulus K (Pa)
	float critStretch;			 // Snow theta_s (e.g. 0.0075) or Tait exponent gamma (7.0)
	float hardeningOrFriction;	 // Snow hardening xi (10.0) or Drucker-Prager sin(phi) coefficient alpha_DP
	float cohesionOrSoftening;	 // Granular tension cap strain or brittle damage softening rate
	float wetness01;			 // Pore saturation [0..1] modulating mud cohesion / weight
	float frictionCoeff;		 // Contact friction against boundaries / colliders
	float restitution;			 // Normal bounce restitution against colliders
	uint32_t constitutiveModel;	 // MpmConstitutiveModel (0..3)
	uint32_t subModeFlags;		 // Bit 0: Drucker-Prager granular vs Snow clamp
	float damageThresholdStrain; // Minimum plastic/elastic strain before brittle cracking
	float pad0;
};
static_assert( sizeof( MpmMaterialGpu ) == 64, "MpmMaterialGpu ABI" );

// Two-way rigid body / character foot collider (64 bytes).
struct MpmColliderGpu {
	MpmVec4 p0AndRadiusM; // xyz = sphere center or capsule start (m), w = radius (m)
	MpmVec4 p1AndType;	  // xyz = capsule end or plane normal, w = as_type<float>(MpmColliderType)
	MpmVec4 velAndFric;	  // xyz = collider linear velocity (m/s), w = Coulomb friction coeff
	MpmVec4 extra;		  // x = restitution, y = planeOffsetD, z = active (>0), w = sticky (0/1)
};
static_assert( sizeof( MpmColliderGpu ) == 64, "MpmColliderGpu ABI" );

// Atomic Newton's-3rd-law reaction impulse accumulator per collider (16 bytes).
// Units: micro-Newton-seconds (1e-6 N*s) so integer atomics are associative and overflow-safe.
struct MpmColliderFeedbackGpu {
	int32_t impulseMicroNsX;
	int32_t impulseMicroNsY;
	int32_t impulseMicroNsZ;
	int32_t contactNodeCount;
};
static_assert( sizeof( MpmColliderFeedbackGpu ) == 16, "MpmColliderFeedbackGpu ABI" );

// GPU dispatch & grid uniforms (144 bytes, 16-byte aligned).
struct MpmGridParams {
	uint32_t dimX;
	uint32_t dimY;
	uint32_t dimZ;
	uint32_t particleCount;
	uint32_t colliderCount;
	uint32_t materialCount;
	uint32_t boundaryMargin;
	uint32_t stepIndex;
	float originX;
	float originY;
	float originZ;
	float dxM;
	float invDxM;
	float extentX;
	float extentY;
	float extentZ;
	float invExtentX;
	float invExtentY;
	float invExtentZ;
	float dtS;
	float gravityX;
	float gravityY;
	float gravityZ;
	float particleVol0;		   // Rest volume V_p^0 = dx^3 / particlesPerCellRef
	float massFixedScale;	   // Associative int32 fixed-point mass scale
	float invMassFixedScale;   // 1 / massFixedScale
	float momFixedScale;	   // Associative int32 fixed-point momentum scale
	float invMomFixedScale;	   // 1 / momFixedScale
	float boundaryFriction;	   // Floor/wall Coulomb friction
	float velocityDamping;	   // Per-substep multiplicative damping
	float stylizeSplashGain;   // Exaggeration multiplier on liquid/impact splash (1.0 = physical)
	float stylizeFractureGain; // Exaggeration multiplier on brittle cracking rate (1.0 = physical)
	float picFlipBlend; // 0.0 = pure MLS-MPM/APIC (16 B/node); >0..1 blends FLIP velocity delta (32 B/node)
	float pad0;
	float pad1;
	float pad2;
};
static_assert( sizeof( MpmGridParams ) == 144, "MpmGridParams ABI" );

// Unpacked working representation (registers only — NEVER stored in VRAM).
// VRAM uses 3 x uint4 SoA buffers = EXACTLY 48 bytes/particle!
struct MpmMat3 {
	MpmVec3 c0; // Column 0
	MpmVec3 c1; // Column 1
	MpmVec3 c2; // Column 2
};

struct MpmParticleUnpacked {
	MpmVec3 pos;
	MpmVec3 vel;
	MpmMat3 F;
	MpmMat3 C;
	float jpOrDamage; // Snow/Liquid: Jp or J; Brittle: damage D in [0,1]; Elastic: plastic marker
	uint32_t materialId;
	uint32_t flags;
};

namespace detail {

#ifdef __METAL_VERSION__
inline float mAbs( float x ) {
	return metal::abs( x );
}
inline float mMin( float a, float b ) {
	return metal::min( a, b );
}
inline float mMax( float a, float b ) {
	return metal::max( a, b );
}
inline float mClamp( float x, float lo, float hi ) {
	return metal::clamp( x, lo, hi );
}
inline float mSqrt( float x ) {
	return metal::sqrt( metal::max( 0.f, x ) );
}
inline float mFloor( float x ) {
	return metal::floor( x );
}
inline float mRound( float x ) {
	return metal::rint( x );
}
inline float mLog( float x ) {
	return metal::log( metal::max( 1.e-12f, x ) );
}
inline float mLog2( float x ) {
	return metal::log2( metal::max( 1.e-12f, x ) );
}
inline float mExp( float x ) {
	return metal::exp( x );
}
inline float mExp2( float x ) {
	return metal::exp2( x );
}
inline float mDot( MpmVec3 a, MpmVec3 b ) {
	return metal::dot( a, b );
}
inline uint32_t f32ToBits( float x ) {
	return as_type<uint32_t>( x );
}
inline float bitsToF32( uint32_t b ) {
	return as_type<float>( b );
}
inline uint16_t f32ToHalfBits( float x ) {
	return as_type<uint16_t>( half( x ) );
}
inline float halfBitsToF32( uint16_t h ) {
	return float( as_type<half>( h ) );
}
#else
inline float mAbs( float x ) noexcept {
	return std::abs( x );
}
inline float mMin( float a, float b ) noexcept {
	return std::min( a, b );
}
inline float mMax( float a, float b ) noexcept {
	return std::max( a, b );
}
inline float mClamp( float x, float lo, float hi ) noexcept {
	return std::clamp( x, lo, hi );
}
inline float mSqrt( float x ) noexcept {
	return std::sqrt( std::max( 0.f, x ) );
}
inline float mFloor( float x ) noexcept {
	return std::floor( x );
}
inline float mRound( float x ) noexcept {
	return std::nearbyint( x );
}
inline float mLog( float x ) noexcept {
	return std::log( std::max( 1.e-12f, x ) );
}
inline float mLog2( float x ) noexcept {
	return std::log2( std::max( 1.e-12f, x ) );
}
inline float mExp( float x ) noexcept {
	return std::exp( x );
}
inline float mExp2( float x ) noexcept {
	return std::exp2( x );
}
inline float mDot( MpmVec3 a, MpmVec3 b ) noexcept {
	return simd_dot( a, b );
}
inline uint32_t f32ToBits( float x ) noexcept {
	uint32_t b = 0u;
	std::memcpy( &b, &x, sizeof( b ) );
	return b;
}
inline float bitsToF32( uint32_t b ) noexcept {
	float x = 0.f;
	std::memcpy( &x, &b, sizeof( x ) );
	return x;
}
inline uint16_t f32ToHalfBits( float x ) noexcept {
	const uint32_t bits = f32ToBits( x );
	const uint32_t sign = ( bits >> 16u ) & 0x8000u;
	const int32_t exp = int32_t( ( bits >> 23u ) & 0xFFu ) - 127;
	const uint32_t mant = bits & 0x007FFFFFu;
	if ( exp == 128 )
		return uint16_t( sign | 0x7C00u | ( mant ? 0x0200u : 0u ) );
	if ( exp > 15 )
		return uint16_t( sign | 0x7BFFu ); // Clamp to max finite half
	if ( exp < -25 )
		return uint16_t( sign );
	if ( exp < -14 ) {
		const uint32_t fullMant = 0x00800000u | mant;
		const uint32_t shift = uint32_t( -1 - exp );
		const uint32_t roundBias = ( ( 1u << ( shift - 1u ) ) - 1u ) + ( ( fullMant >> shift ) & 1u );
		return uint16_t( sign | ( ( fullMant + roundBias ) >> shift ) );
	}
	const uint32_t roundBias = 0x00000FFFu + ( ( mant >> 13u ) & 1u );
	const uint32_t rounded = ( uint32_t( exp + 15 ) << 10u ) + ( ( mant + roundBias ) >> 13u );
	if ( rounded >= 0x7C00u )
		return uint16_t( sign | 0x7BFFu );
	return uint16_t( sign | rounded );
}
inline float halfBitsToF32( uint16_t h ) noexcept {
	const uint32_t sign = uint32_t( h & 0x8000u ) << 16u;
	const uint32_t exp = ( h >> 10u ) & 0x1Fu;
	const uint32_t mant = h & 0x03FFu;
	if ( exp == 0u ) {
		if ( mant == 0u )
			return bitsToF32( sign );
		const float v = std::ldexp( float( mant ), -24 );
		return sign ? -v : v;
	}
	if ( exp == 31u )
		return bitsToF32( sign | 0x7F800000u | ( mant << 13u ) );
	return bitsToF32( sign | ( ( exp + 112u ) << 23u ) | ( mant << 13u ) );
}
#endif

// Portable 3x3 matrix helpers (column-major).
inline MpmMat3 mpmIdentity() {
	return { MpmVec3{ 1.f, 0.f, 0.f }, MpmVec3{ 0.f, 1.f, 0.f }, MpmVec3{ 0.f, 0.f, 1.f } };
}

inline MpmMat3 mpmZero() {
	return { MpmVec3{ 0.f, 0.f, 0.f }, MpmVec3{ 0.f, 0.f, 0.f }, MpmVec3{ 0.f, 0.f, 0.f } };
}

inline MpmVec3 mpmMatRow( MpmMat3 m, uint32_t r ) {
	if ( r == 0u )
		return MpmVec3{ m.c0.x, m.c1.x, m.c2.x };
	if ( r == 1u )
		return MpmVec3{ m.c0.y, m.c1.y, m.c2.y };
	return MpmVec3{ m.c0.z, m.c1.z, m.c2.z };
}

inline MpmMat3 mpmFromRows( MpmVec3 r0, MpmVec3 r1, MpmVec3 r2 ) {
	return { MpmVec3{ r0.x, r1.x, r2.x }, MpmVec3{ r0.y, r1.y, r2.y }, MpmVec3{ r0.z, r1.z, r2.z } };
}

inline MpmVec3 mpmMulVec( MpmMat3 m, MpmVec3 v ) {
	return m.c0 * v.x + m.c1 * v.y + m.c2 * v.z;
}

inline MpmMat3 mpmMul( MpmMat3 a, MpmMat3 b ) {
	return { mpmMulVec( a, b.c0 ), mpmMulVec( a, b.c1 ), mpmMulVec( a, b.c2 ) };
}

inline MpmMat3 mpmTranspose( MpmMat3 m ) {
	return { MpmVec3{ m.c0.x, m.c1.x, m.c2.x }, MpmVec3{ m.c0.y, m.c1.y, m.c2.y },
			 MpmVec3{ m.c0.z, m.c1.z, m.c2.z } };
}

inline MpmMat3 mpmAdd( MpmMat3 a, MpmMat3 b ) {
	return { a.c0 + b.c0, a.c1 + b.c1, a.c2 + b.c2 };
}

inline MpmMat3 mpmSub( MpmMat3 a, MpmMat3 b ) {
	return { a.c0 - b.c0, a.c1 - b.c1, a.c2 - b.c2 };
}

inline MpmMat3 mpmScale( MpmMat3 a, float s ) {
	return { a.c0 * s, a.c1 * s, a.c2 * s };
}

inline MpmMat3 mpmOuter( MpmVec3 a, MpmVec3 b ) {
	return { a * b.x, a * b.y, a * b.z };
}

inline float mpmTrace( MpmMat3 m ) {
	return m.c0.x + m.c1.y + m.c2.z;
}

inline float mpmDet( MpmMat3 m ) {
	return m.c0.x * ( m.c1.y * m.c2.z - m.c2.y * m.c1.z ) - m.c1.x * ( m.c0.y * m.c2.z - m.c2.y * m.c0.z ) +
		   m.c2.x * ( m.c0.y * m.c1.z - m.c1.y * m.c0.z );
}

inline float mpmFrobNormSq( MpmMat3 m ) {
	return mDot( m.c0, m.c0 ) + mDot( m.c1, m.c1 ) + mDot( m.c2, m.c2 );
}

// ---------------------------------------------------------------------------
// 48-Byte Ultra-Lean Particle Bit-Packing (Shared Bit-Exact CPU & Metal!)
//
// Stream 0 (16 B): posX_u24|matId8, posY_u24|flags3|exp2_lo5, posZ_u24|jpLo8, velX_f24|jpHi8
// Stream 1 (16 B): velY_f24|exp0_6|r0_hi1|r2_hi1, velZ_f24|exp1_6|r1_hi1|exp2_hi1, dF0_lo32, dF1_lo32
// Stream 2 (16 B): dF2_lo32, C0_9e5, C1_9e5, C2_9e5
// Total = 48.0 bytes/particle (100% coalesced 128-bit uint4 transactions).
// ---------------------------------------------------------------------------
inline uint32_t packFloat24( float x ) {
	uint32_t b = f32ToBits( x );
	if ( ( b & 0x7FFFFFFFu ) < 0x7F7FFF80u )
		b += 0x80u;
	return ( b >> 8u ) & 0xFFFFFFu;
}

inline float unpackFloat24( uint32_t u24 ) {
	return bitsToF32( u24 << 8u );
}

inline uint32_t packPos24( float x, float origin, float invExtent ) {
	const float u = mClamp( ( x - origin ) * invExtent, 0.f, 1.f );
	return uint32_t( mClamp( mRound( u * 16777215.f ), 0.f, 16777215.f ) );
}

inline float unpackPos24( uint32_t q, float origin, float extent ) {
	return origin + ( float( q ) * ( 1.f / 16777215.f ) ) * extent;
}

// Pack 3-vector with shared 6-bit exponent (-31..+31) and 3x 11-bit signed mantissas (FP16-equivalent!).
inline void packRow11E6( MpmVec3 v,
#ifdef __METAL_VERSION__
						 thread uint32_t& outLo32, thread uint32_t& outHi1, thread uint32_t& outExp6
#else
						 uint32_t& outLo32, uint32_t& outHi1, uint32_t& outExp6
#endif
) {
	const float maxAbs = mMax( mMax( mAbs( v.x ), mAbs( v.y ) ), mAbs( v.z ) );
	if ( maxAbs < 1.e-9f ) {
		outLo32 = 0u;
		outHi1 = 0u;
		outExp6 = 0u;
		return;
	}
	int32_t e = int32_t( mFloor( mLog2( maxAbs ) ) ) + 1;
	e = e < -31 ? -31 : ( e > 31 ? 31 : e );
	outExp6 = uint32_t( e + 32 );
	const float invScale = 1023.f * mExp2( float( -e ) );
	const int32_t q0 = int32_t( mClamp( mRound( v.x * invScale ), -1023.f, 1023.f ) );
	const int32_t q1 = int32_t( mClamp( mRound( v.y * invScale ), -1023.f, 1023.f ) );
	const int32_t q2 = int32_t( mClamp( mRound( v.z * invScale ), -1023.f, 1023.f ) );
	const uint32_t u0 = uint32_t( q0 + 1024 ) & 0x7FFu;
	const uint32_t u1 = uint32_t( q1 + 1024 ) & 0x7FFu;
	const uint32_t u2 = uint32_t( q2 + 1024 ) & 0x7FFu;
	outLo32 = u0 | ( u1 << 11u ) | ( ( u2 & 0x3FFu ) << 22u );
	outHi1 = ( u2 >> 10u ) & 1u;
}

inline MpmVec3 unpackRow11E6( uint32_t lo32, uint32_t hi1, uint32_t exp6 ) {
	if ( exp6 == 0u )
		return MpmVec3{ 0.f, 0.f, 0.f };
	const int32_t e = int32_t( exp6 ) - 32;
	const float scale = mExp2( float( e ) ) * ( 1.f / 1023.f );
	const uint32_t u0 = lo32 & 0x7FFu;
	const uint32_t u1 = ( lo32 >> 11u ) & 0x7FFu;
	const uint32_t u2 = ( ( lo32 >> 22u ) & 0x3FFu ) | ( ( hi1 & 1u ) << 10u );
	return MpmVec3{ float( int32_t( u0 ) - 1024 ) * scale, float( int32_t( u1 ) - 1024 ) * scale,
					float( int32_t( u2 ) - 1024 ) * scale };
}

// Pack 3-vector into 32 bits: signed RGB9E5 (3x 9-bit signed mantissas + 5-bit shared exponent).
inline uint32_t packRow9E5( MpmVec3 v ) {
	const float maxAbs = mMax( mMax( mAbs( v.x ), mAbs( v.y ) ), mAbs( v.z ) );
	if ( maxAbs < 1.e-6f )
		return 0u;
	int32_t e = int32_t( mFloor( mLog2( maxAbs ) ) ) + 1;
	e = e < -15 ? -15 : ( e > 15 ? 15 : e );
	const uint32_t exp5 = uint32_t( e + 16 );
	const float invScale = 255.f * mExp2( float( -e ) );
	const int32_t q0 = int32_t( mClamp( mRound( v.x * invScale ), -255.f, 255.f ) );
	const int32_t q1 = int32_t( mClamp( mRound( v.y * invScale ), -255.f, 255.f ) );
	const int32_t q2 = int32_t( mClamp( mRound( v.z * invScale ), -255.f, 255.f ) );
	const uint32_t u0 = uint32_t( q0 + 256 ) & 0x1FFu;
	const uint32_t u1 = uint32_t( q1 + 256 ) & 0x1FFu;
	const uint32_t u2 = uint32_t( q2 + 256 ) & 0x1FFu;
	return u0 | ( u1 << 9u ) | ( u2 << 18u ) | ( exp5 << 27u );
}

inline MpmVec3 unpackRow9E5( uint32_t packed ) {
	const uint32_t exp5 = ( packed >> 27u ) & 0x1Fu;
	if ( exp5 == 0u )
		return MpmVec3{ 0.f, 0.f, 0.f };
	const int32_t e = int32_t( exp5 ) - 16;
	const float scale = mExp2( float( e ) ) * ( 1.f / 255.f );
	const uint32_t u0 = packed & 0x1FFu;
	const uint32_t u1 = ( packed >> 9u ) & 0x1FFu;
	const uint32_t u2 = ( packed >> 18u ) & 0x1FFu;
	return MpmVec3{ float( int32_t( u0 ) - 256 ) * scale, float( int32_t( u1 ) - 256 ) * scale,
					float( int32_t( u2 ) - 256 ) * scale };
}

inline void packParticle48( MpmParticleUnpacked p, MpmGridParams g,
#ifdef __METAL_VERSION__
							thread MpmUint4& s0, thread MpmUint4& s1, thread MpmUint4& s2
#else
							MpmUint4& s0, MpmUint4& s1, MpmUint4& s2
#endif
) {
	const uint32_t px = packPos24( p.pos.x, g.originX, g.invExtentX );
	const uint32_t py = packPos24( p.pos.y, g.originY, g.invExtentY );
	const uint32_t pz = packPos24( p.pos.z, g.originZ, g.invExtentZ );
	const uint32_t vx = packFloat24( p.vel.x );
	const uint32_t vy = packFloat24( p.vel.y );
	const uint32_t vz = packFloat24( p.vel.z );
	const uint16_t jpH = f32ToHalfBits( p.jpOrDamage );

	// Store displacement gradient dF = F - I so tiny elastic strains retain full 10-bit precision.
	const MpmMat3 dF = mpmSub( p.F, mpmIdentity() );
	uint32_t r0Lo = 0u, r0Hi = 0u, e0 = 0u;
	uint32_t r1Lo = 0u, r1Hi = 0u, e1 = 0u;
	uint32_t r2Lo = 0u, r2Hi = 0u, e2 = 0u;
	packRow11E6( mpmMatRow( dF, 0u ), r0Lo, r0Hi, e0 );
	packRow11E6( mpmMatRow( dF, 1u ), r1Lo, r1Hi, e1 );
	packRow11E6( mpmMatRow( dF, 2u ), r2Lo, r2Hi, e2 );

	const uint32_t mat8 = p.materialId & 0xFFu;
	const uint32_t flg3 = p.flags & 0x7u;

	s0 = MpmUint4{ px | ( mat8 << 24u ), py | ( flg3 << 24u ) | ( ( e2 & 0x1Fu ) << 27u ),
				   pz | ( uint32_t( jpH & 0xFFu ) << 24u ), vx | ( uint32_t( ( jpH >> 8u ) & 0xFFu ) << 24u ) };
	s1 = MpmUint4{ vy | ( ( e0 & 0x3Fu ) << 24u ) | ( r0Hi << 30u ) | ( r2Hi << 31u ),
				   vz | ( ( e1 & 0x3Fu ) << 24u ) | ( r1Hi << 30u ) | ( ( ( e2 >> 5u ) & 1u ) << 31u ), r0Lo,
				   r1Lo };
	s2 = MpmUint4{ r2Lo, packRow9E5( mpmMatRow( p.C, 0u ) ), packRow9E5( mpmMatRow( p.C, 1u ) ),
				   packRow9E5( mpmMatRow( p.C, 2u ) ) };
}

inline MpmParticleUnpacked unpackParticle48( MpmUint4 s0, MpmUint4 s1, MpmUint4 s2, MpmGridParams g ) {
	MpmParticleUnpacked p{};
	p.pos = MpmVec3{ unpackPos24( s0.x & 0xFFFFFFu, g.originX, g.extentX ),
					 unpackPos24( s0.y & 0xFFFFFFu, g.originY, g.extentY ),
					 unpackPos24( s0.z & 0xFFFFFFu, g.originZ, g.extentZ ) };
	p.vel = MpmVec3{ unpackFloat24( s0.w & 0xFFFFFFu ), unpackFloat24( s1.x & 0xFFFFFFu ),
					 unpackFloat24( s1.y & 0xFFFFFFu ) };
	p.materialId = ( s0.x >> 24u ) & 0xFFu;
	p.flags = ( s0.y >> 24u ) & 0x7u;
	const uint16_t jpH = uint16_t( ( ( s0.z >> 24u ) & 0xFFu ) | ( ( ( s0.w >> 24u ) & 0xFFu ) << 8u ) );
	p.jpOrDamage = halfBitsToF32( jpH );

	const uint32_t e0 = ( s1.x >> 24u ) & 0x3Fu;
	const uint32_t e1 = ( s1.y >> 24u ) & 0x3Fu;
	const uint32_t e2 = ( ( s0.y >> 27u ) & 0x1Fu ) | ( ( ( s1.y >> 31u ) & 1u ) << 5u );
	const uint32_t r0Hi = ( s1.x >> 30u ) & 1u;
	const uint32_t r1Hi = ( s1.y >> 30u ) & 1u;
	const uint32_t r2Hi = ( s1.x >> 31u ) & 1u;

	const MpmMat3 dF = mpmFromRows( unpackRow11E6( s1.z, r0Hi, e0 ), unpackRow11E6( s1.w, r1Hi, e1 ),
									unpackRow11E6( s2.x, r2Hi, e2 ) );
	p.F = mpmAdd( mpmIdentity(), dF );
	p.C = mpmFromRows( unpackRow9E5( s2.y ), unpackRow9E5( s2.z ), unpackRow9E5( s2.w ) );
	return p;
}

// ---------------------------------------------------------------------------
// Exact Signed 3x3 SVD: F = U * diag(sigma) * V^T with det(U) = det(V) = +1.
// Uses 6 cyclic Jacobi sweeps on symmetric F^T*F + column norm sort + Givens QR.
// Guaranteed NaN-free even for singular, degenerate, or inverted F (det(F) <= 0).
// ---------------------------------------------------------------------------
struct MpmSvd3 {
	MpmMat3 U;
	MpmVec3 sigma;
	MpmMat3 V;
};

inline void jacobiStep3(
#ifdef __METAL_VERSION__
	thread float& app, thread float& aqq, thread float& apq, thread float& apr, thread float& aqr,
	thread MpmVec3& vp, thread MpmVec3& vq
#else
	float& app, float& aqq, float& apq, float& apr, float& aqr, MpmVec3& vp, MpmVec3& vq
#endif
) {
	if ( mAbs( apq ) <= 1.e-12f )
		return;
	const float tau = ( aqq - app ) / ( 2.f * apq );
	const float t = ( tau >= 0.f ? 1.f : -1.f ) / ( mAbs( tau ) + mSqrt( 1.f + tau * tau ) );
	const float c = 1.f / mSqrt( 1.f + t * t );
	const float s = t * c;
	const float newApp = app - t * apq;
	const float newAqq = aqq + t * apq;
	const float newApr = c * apr - s * aqr;
	const float newAqr = s * apr + c * aqr;
	app = newApp;
	aqq = newAqq;
	apq = 0.f;
	apr = newApr;
	aqr = newAqr;
	const MpmVec3 nvp = vp * c - vq * s;
	const MpmVec3 nvq = vp * s + vq * c;
	vp = nvp;
	vq = nvq;
}

inline void qrGivensRows(
#ifdef __METAL_VERSION__
	thread float& rp0, thread float& rp1, thread float& rp2, thread float& rq0, thread float& rq1,
	thread float& rq2, thread MpmVec3& up, thread MpmVec3& uq, float a, float b
#else
	float& rp0, float& rp1, float& rp2, float& rq0, float& rq1, float& rq2, MpmVec3& up, MpmVec3& uq, float a,
	float b
#endif
) {
	const float mag = mSqrt( a * a + b * b );
	if ( mag <= 1.e-12f )
		return;
	const float c = a / mag;
	const float s = -b / mag;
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
	const MpmVec3 nup = up * c - uq * s;
	const MpmVec3 nuq = up * s + uq * c;
	up = nup;
	uq = nuq;
}

inline MpmSvd3 mpmSvd3x3( MpmMat3 F ) {
	// 1. Symmetric Gram matrix A = F^T * F.
	float a00 = mDot( F.c0, F.c0 );
	float a11 = mDot( F.c1, F.c1 );
	float a22 = mDot( F.c2, F.c2 );
	float a01 = mDot( F.c0, F.c1 );
	float a02 = mDot( F.c0, F.c2 );
	float a12 = mDot( F.c1, F.c2 );

	MpmMat3 V = mpmIdentity();
	for ( uint32_t sweep = 0u; sweep < 6u; ++sweep ) {
		jacobiStep3( a00, a11, a01, a02, a12, V.c0, V.c1 );
		jacobiStep3( a00, a22, a02, a01, a12, V.c0, V.c2 );
		jacobiStep3( a11, a22, a12, a01, a02, V.c1, V.c2 );
	}

	// 2. B = F * V with columns sorted by descending norm (preserving det(V) = +1).
	MpmMat3 B = mpmMul( F, V );
	float n0 = mDot( B.c0, B.c0 );
	float n1 = mDot( B.c1, B.c1 );
	float n2 = mDot( B.c2, B.c2 );

	if ( n0 < n1 ) {
		const MpmVec3 tb = B.c0;
		B.c0 = B.c1;
		B.c1 = -tb;
		const MpmVec3 tv = V.c0;
		V.c0 = V.c1;
		V.c1 = -tv;
		const float tn = n0;
		n0 = n1;
		n1 = tn;
	}
	if ( n0 < n2 ) {
		const MpmVec3 tb = B.c0;
		B.c0 = B.c2;
		B.c2 = -tb;
		const MpmVec3 tv = V.c0;
		V.c0 = V.c2;
		V.c2 = -tv;
		const float tn = n0;
		n0 = n2;
		n2 = tn;
	}
	if ( n1 < n2 ) {
		const MpmVec3 tb = B.c1;
		B.c1 = B.c2;
		B.c2 = -tb;
		const MpmVec3 tv = V.c1;
		V.c1 = V.c2;
		V.c2 = -tv;
	}

	// 3. Givens QR on B = U * diag(sigma), keeping det(U) = +1.
	float r00 = B.c0.x, r01 = B.c1.x, r02 = B.c2.x;
	float r10 = B.c0.y, r11 = B.c1.y, r12 = B.c2.y;
	float r20 = B.c0.z, r21 = B.c1.z, r22 = B.c2.z;
	MpmMat3 U = mpmIdentity();

	qrGivensRows( r00, r01, r02, r10, r11, r12, U.c0, U.c1, r00, r10 );
	qrGivensRows( r00, r01, r02, r20, r21, r22, U.c0, U.c2, r00, r20 );
	qrGivensRows( r10, r11, r12, r20, r21, r22, U.c1, U.c2, r11, r21 );

	MpmVec3 s{ r00, r11, r22 };
	if ( s.x < 0.f ) {
		s.x = -s.x;
		s.z = -s.z;
		U.c0 = -U.c0;
		U.c2 = -U.c2;
	}
	if ( s.y < 0.f ) {
		s.y = -s.y;
		s.z = -s.z;
		U.c1 = -U.c1;
		U.c2 = -U.c2;
	}
	return { U, s, V };
}

// ---------------------------------------------------------------------------
// Unified Multi-Material Constitutive Stress & Plasticity Return Map
// Shared identically between Metal GPU kernels and C++20 verification!
// ---------------------------------------------------------------------------
inline MpmMat3 mpmApplyPlasticityAndStress(
#ifdef __METAL_VERSION__
	thread MpmMat3& F, thread float& jpOrDamage,
#else
	MpmMat3& F, float& jpOrDamage,
#endif
	MpmMat3 C, MpmMaterialGpu mat, uint32_t particleFlags, float dtS, float stylizeFractureGain ) {
	const uint32_t model = mat.constitutiveModel;

	// Model 3: Weakly Compressible Liquid / Slurry (Tait EOS + Newtonian Viscosity).
	if ( model == MpmModelLiquid ) {
		const float J = mClamp( jpOrDamage, 0.45f, 2.2f );
		const float bulkK = mMax( 100.f, mat.critCompression );
		const float gamma = mClamp( mat.critStretch, 1.f, 7.f );
		const float invJ = 1.f / J;
		float invJPow = invJ;
		if ( mAbs( gamma - 7.f ) <= 1.e-6f ) {
			const float invJ2 = invJ * invJ;
			const float invJ4 = invJ2 * invJ2;
			invJPow = invJ4 * invJ2 * invJ;
		} else {
			invJPow = mExp( gamma * mLog( invJ ) );
		}
		// Clamp negative pressure to 0 (free-surface cavitation: zero artificial tensile clumping).
		const float pressure = mMax( 0.f, ( bulkK / gamma ) * ( invJPow - 1.f ) );
		// Deviatoric Newtonian viscous stress: tau_visc = mu_v * (C + C^T)
		const MpmMat3 symC = mpmScale( mpmAdd( C, mpmTranspose( C ) ), mat.viscosityPaS );
		MpmMat3 tau = symC;
		tau.c0.x -= pressure;
		tau.c1.y -= pressure;
		tau.c2.z -= pressure;
		return tau;
	}

	// SVD for all solid/elastoplastic/brittle models.
	const MpmSvd3 svd = mpmSvd3x3( F );
	MpmVec3 sigma = svd.sigma;
	MpmMat3 U = svd.U;
	MpmMat3 V = svd.V;

	float mu = mat.lameMuPa;
	float lam = mat.lameLambdaPa;

	// Model 1: Snow SVD Clamping OR Drucker-Prager Granular Mud / Wet Sand.
	if ( model == MpmModelSnowGranular ) {
		const bool isGranularDp =
			( ( mat.subModeFlags & 1u ) != 0u ) || ( ( particleFlags & MpmParticleGranularDp ) != 0u );
		if ( !isGranularDp ) {
			// Stomakhin et al. (2013) Snow SVD singular-value clamping + exponential hardening.
			const float lo = mMax( 0.1f, 1.f - mat.critCompression );
			const float hi = 1.f + mat.critStretch;
			const MpmVec3 oldS{ mMax( 0.05f, sigma.x ), mMax( 0.05f, sigma.y ), mMax( 0.05f, sigma.z ) };
			const MpmVec3 newS{ mClamp( oldS.x, lo, hi ), mClamp( oldS.y, lo, hi ), mClamp( oldS.z, lo, hi ) };
			const float oldDet = oldS.x * oldS.y * oldS.z;
			const float newDet = newS.x * newS.y * newS.z;
			const float jpPrev = jpOrDamage > 0.05f ? jpOrDamage : 1.f;
			const float jpNext = mClamp( jpPrev * ( oldDet / mMax( 1.e-6f, newDet ) ), 0.15f, 12.f );
			jpOrDamage = jpNext;
			sigma = newS;
			const MpmMat3 diagS{ MpmVec3{ sigma.x, 0.f, 0.f }, MpmVec3{ 0.f, sigma.y, 0.f },
								 MpmVec3{ 0.f, 0.f, sigma.z } };
			F = mpmMul( mpmMul( U, diagS ), mpmTranspose( V ) );
			const float hard = mClamp( mExp( mat.hardeningOrFriction * ( 1.f - jpNext ) ), 0.15f, 8.f );
			mu *= hard;
			lam *= hard;
		} else {
			// Klár et al. (2016) Drucker-Prager Granular Mud / Wet Sand + Cam-Clay porous compaction cap.
			const MpmVec3 eps{ mLog( mClamp( sigma.x, 0.05f, 4.f ) ), mLog( mClamp( sigma.y, 0.05f, 4.f ) ),
							   mLog( mClamp( sigma.z, 0.05f, 4.f ) ) };
			const float trEps = eps.x + eps.y + eps.z;
			// Pore water adds modest capillary cohesion while lubricating intergranular friction angle.
			const float cohCap = mat.cohesionOrSoftening * ( 1.f + 0.6f * mat.wetness01 );
			const float alphaDp = mat.hardeningOrFriction * ( 1.f - 0.55f * mat.wetness01 );
			MpmVec3 epsNew = eps;
			if ( trEps > cohCap ) {
				// Tensile separation / granular clumping cap.
				const float cVal = cohCap * ( 1.f / 3.f );
				epsNew = MpmVec3{ cVal, cVal, cVal };
			} else {
				float meanEps = trEps * ( 1.f / 3.f );
				MpmVec3 dev{ eps.x - meanEps, eps.y - meanEps, eps.z - meanEps };
				const float devNorm = mSqrt( mDot( dev, dev ) );
				const float deltaGamma = devNorm + ( ( 3.f * lam + 2.f * mu ) / mMax( 1.f, 2.f * mu ) ) *
													   alphaDp * ( trEps - cohCap );
				if ( deltaGamma > 0.f && devNorm > 1.e-8f ) {
					const float scale = mMax( 0.f, 1.f - deltaGamma / devNorm );
					dev = dev * scale;
				}
				// Wet porous soil / mud volumetric compaction cap (permanent plastic pore collapse).
				if ( mat.critCompression > 1.e-4f ) {
					const float minMean = -mat.critCompression * ( 1.f / 3.f );
					if ( meanEps < minMean ) {
						const float jpPrev = jpOrDamage > 0.05f ? jpOrDamage : 1.f;
						jpOrDamage = mClamp( jpPrev * mExp( 3.f * ( meanEps - minMean ) ), 0.25f, 4.f );
						meanEps = minMean;
					}
				}
				epsNew = MpmVec3{ meanEps + dev.x, meanEps + dev.y, meanEps + dev.z };
			}
			sigma = MpmVec3{ mExp( epsNew.x ), mExp( epsNew.y ), mExp( epsNew.z ) };
			const MpmMat3 diagS{ MpmVec3{ sigma.x, 0.f, 0.f }, MpmVec3{ 0.f, sigma.y, 0.f },
								 MpmVec3{ 0.f, 0.f, sigma.z } };
			F = mpmMul( mpmMul( U, diagS ), mpmTranspose( V ) );
			// Hencky Kirchhoff stress tau = U * diag(2*mu*epsNew + lam*tr(epsNew)) * U^T.
			const float trNew = epsNew.x + epsNew.y + epsNew.z;
			const MpmVec3 tauDiag{ 2.f * mu * epsNew.x + lam * trNew, 2.f * mu * epsNew.y + lam * trNew,
								   2.f * mu * epsNew.z + lam * trNew };
			const MpmMat3 UDiag{ U.c0 * tauDiag.x, U.c1 * tauDiag.y, U.c2 * tauDiag.z };
			return mpmMul( UDiag, mpmTranspose( U ) );
		}
	}

	// Fixed-Corotated hyperelastic Kirchhoff stress:
	// tau = P * F^T = 2*mu*(F - R)*F^T + lambda*(J - 1)*J*I
	const MpmMat3 R = mpmMul( U, mpmTranspose( V ) );
	const float J = mClamp( sigma.x * sigma.y * sigma.z, 0.1f, 6.f );
	MpmMat3 tau = mpmScale( mpmMul( mpmSub( F, R ), mpmTranspose( F ) ), 2.f * mu );
	const float volStress = lam * ( J - 1.f ) * J;
	tau.c0.x += volStress;
	tau.c1.y += volStress;
	tau.c2.z += volStress;

	// Model 2: Brittle Fracturing Solid (von Mises yield + irreversible damage softening).
	if ( model == MpmModelBrittle ) {
		const float meanStress = mpmTrace( tau ) * ( 1.f / 3.f );
		MpmMat3 dev = tau;
		dev.c0.x -= meanStress;
		dev.c1.y -= meanStress;
		dev.c2.z -= meanStress;
		const float vonMises = mSqrt( 1.5f * mpmFrobNormSq( dev ) );
		const float tensileStress = mMax( 0.f, meanStress );
		const float eqStress = mMax( vonMises, tensileStress * 1.4f );
		const float yieldPa = mMax( 100.f, mat.yieldStressPa );
		// Equivalent Hencky elastic strain from principal stretches sigma:
		// brittle cracking requires exceeding BOTH yieldStressPa AND damageThresholdStrain.
		const float e0 = mLog( mMax( 0.05f, sigma.x ) );
		const float e1 = mLog( mMax( 0.05f, sigma.y ) );
		const float e2 = mLog( mMax( 0.05f, sigma.z ) );
		const float eqStrain = mSqrt( ( 2.f / 3.f ) * ( e0 * e0 + e1 * e1 + e2 * e2 ) );
		const float strainThresh = mMax( 0.f, mat.damageThresholdStrain );
		float damage = mClamp( jpOrDamage, 0.f, 1.f );
		if ( eqStress > yieldPa && eqStrain > strainThresh ) {
			const float stressOver = ( eqStress - yieldPa ) / yieldPa;
			const float strainFactor =
				( strainThresh > 1.e-6f ) ? mMin( 1.f, ( eqStrain - strainThresh ) / strainThresh ) : 1.f;
			const float over = stressOver * ( 0.25f + 0.75f * strainFactor );
			const float rate = mMax( 0.1f, mat.cohesionOrSoftening ) * stylizeFractureGain;
			damage = mClamp( damage + over * rate * mMax( 0.05f, dtS * 120.f ), damage, 1.f );
			jpOrDamage = damage;
		}
		if ( damage > 1.e-4f ) {
			// Quadratic phase-field degradation g(D) = (1 - D)^2 + 1e-4 on shear & tension,
			// preserving compressive resistance when J < 1 so cracked chunks still collide!
			const float degrad = ( 1.f - damage ) * ( 1.f - damage ) + 1.e-4f;
			const float compMean = meanStress < 0.f ? meanStress : meanStress * degrad;
			tau = mpmScale( dev, degrad );
			tau.c0.x += compMean;
			tau.c1.y += compMean;
			tau.c2.z += compMean;
			// Relax stored elastic distortion toward pure rotation R so fractured shards separate cleanly.
			const float relax = mClamp( damage * 0.35f, 0.f, 0.85f );
			F = mpmAdd( mpmScale( F, 1.f - relax ), mpmScale( R, relax ) );
		}
	}

	// Optional Kelvin-Voigt viscoelastic damping for elastic/soft-tissue solids.
	if ( model == MpmModelElastic && mat.viscosityPaS > 0.f ) {
		const MpmMat3 visc = mpmScale( mpmAdd( C, mpmTranspose( C ) ), 0.5f * mat.viscosityPaS );
		tau = mpmAdd( tau, visc );
	}

	return tau;
}

} // namespace detail
} // namespace frontier
} // namespace physics
} // namespace engine
