#pragma once
#ifndef ORRA_ENGINE_PHYSICS_FLUIDS_FRONTIER_SURFACE_LIQUID_FIELD_H
#define ORRA_ENGINE_PHYSICS_FLUIDS_FRONTIER_SURFACE_LIQUID_FIELD_H

// Shared C++20 / Metal 3.1 ABI and single-source-of-truth physics kernels for OrraMetal's
// 3D surface liquid transport, porous seepage/chromatography, Penman drying, Deegan coffee-ring,
// chemical aging/acid etching, and spectral stain/optics resolve.
//
// Compact 32 B surface-cell ABI (alignas(16), two 128-bit coalesced GPU loads/stores):
//   [ 0.. 3] float    hFilmM       Free surface film thickness [m] (FP32 exact conservation)
//   [ 4.. 7] float    hSubM        Subsurface infiltrated liquid column V_sub/A [m]
//   [ 8..11] float    ageSec       First-moment mean residence age tau_age [s] (Rayson/Lucas)
//   [12..15] float    soluteMassM  Mobile solute/pigment column c*h [m] (FP32 conservation)
//   [16..19] uint32_t speciesPack  [0..11] primaryId, [12..23] secondaryId, [24..31] mixFrac
//   [20..23] uint32_t velPack      2 x IEEE FP16 tangent rivulet velocity (vx, vy) [m/s]
//   [24..27] uint32_t residuePack0 [0..21] stainDeposit (unorm22 -> [0,8]), [22..31] crustLo10
//   [28..31] uint32_t residuePack1 [0..10] crustHi11 (unorm21 -> [0,1]), [11..31] etch (unorm21)

#ifndef ORRA_ENGINE_COLOR_SPECTRAL_OPTICS_H
#include "Engine/Color/SpectralOptics.h"
#endif
#ifndef ORRA_ENGINE_PHYSICS_THERMO_LIQUID_SPECIES_H
#include "Engine/Physics/Thermo/LiquidSpecies.h"
#endif

#ifdef __METAL_VERSION__
#include <metal_stdlib>
using namespace metal;
#define ORRA_SLF_CONST static constant constexpr
#define ORRA_SLF_THREAD thread
#else
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <simd/simd.h>
#include <type_traits>
#define ORRA_SLF_CONST inline constexpr
#define ORRA_SLF_THREAD
#endif

namespace engine {
namespace physics {
namespace fluids {
namespace frontier {

using SlfF2 = engine::color::optics::OpticsF2;
using SlfF3 = engine::color::optics::OpticsF3;
using SlfF4 = engine::color::optics::OpticsF4;

ORRA_SLF_CONST uint32_t kSurfaceLiquidSpeciesNone = 0xFFFu;
ORRA_SLF_CONST uint32_t kSurfaceLiquidMaxSpeciesSlots = 0xFFEu;

ORRA_SLF_CONST float kSlfPi = 3.14159265358979323846f;
ORRA_SLF_CONST float kSlfTwoPi = 6.28318530717958647692f;
ORRA_SLF_CONST float kSlfDegToRad = 0.01745329251994329577f;
ORRA_SLF_CONST float kSlfStdGravityMps2 = 9.80665f;
ORRA_SLF_CONST float kSlfStdAtmPa = 101325.0f;
ORRA_SLF_CONST float kSlfAirDensityKgM3 = 1.2041f;
ORRA_SLF_CONST float kSlfZeroCelsiusK = 273.15f;

ORRA_SLF_CONST float kSlfStainMaxOptical = 8.0f;
ORRA_SLF_CONST float kSlfGeomGravScaleMps2 = 20.0f;
ORRA_SLF_CONST float kSlfMaxGravityMps2 = 50.0f;
ORRA_SLF_CONST float kSlfMinActiveDepthM = 1.0e-8f;
ORRA_SLF_CONST float kSlfFaceDonorCflCap = 0.24f;

enum SurfaceLiquidFeatureFlags : uint32_t {
	kSlfFeatureNone = 0u,
	kSlfFeatureRivuletTransport = 1u << 0u,
	kSlfFeaturePorousSeepage = 1u << 1u,
	kSlfFeatureEvapAndAging = 1u << 2u,
	kSlfFeatureCoffeeRing = 1u << 3u,
	kSlfFeatureAiryIridescence = 1u << 4u,
	kSlfFeatureAcidEtching = 1u << 5u,
};

enum SurfaceCellGeomFlags : uint32_t {
	kSlfGeomInactive = 0u,
	kSlfGeomActive = 1u << 0u,
	kSlfGeomOpenBoundary = 1u << 1u,
	kSlfGeomCeiling = 1u << 2u,
	kSlfGeomWideGravity = 1u << 3u, // All three signed components use the extended range.
};

enum PorousSubstrateKind : uint32_t {
	kSubstrateImpermeableGlass = 0u,
	kSubstratePolishedStone = 1u,
	kSubstrateRoughSandstone = 2u,
	kSubstrateOakWoodGrain = 3u,
	kSubstrateWovenLinen = 4u,
	kSubstrateRawLeather = 5u,
	kSubstrateLimestoneReactive = 6u,
	kSubstrateClaySoil = 7u,
	kSubstratePaintedMetal = 8u,
	kSubstrateBuiltinCount = 9u,
};

// Exact 32-byte (alignas(16)) compact surface liquid cell state.
struct alignas( 16 ) SurfaceLiquidCell {
	float hFilmM;
	float hSubM;
	float ageSec;
	float soluteMassM;
	uint32_t speciesPack;
	uint32_t velPack;
	uint32_t residuePack0;
	uint32_t residuePack1;
};

static_assert( sizeof( SurfaceLiquidCell ) == 32u, "SurfaceLiquidCell must be exactly 32 bytes" );
static_assert( alignof( SurfaceLiquidCell ) == 16u, "SurfaceLiquidCell must be 16-byte aligned" );

// Exact 64-byte (alignas(16)) porous substrate microstructural & chemical descriptor.
struct alignas( 16 ) PorousSubstrateDesc {
	uint32_t substrateId;
	float porosity01;
	float poreRadiusM;
	float maxPenetrationDepthM;

	float permeabilityUM2;
	float permeabilityVM2;
	float vanGenuchtenAlphaPerM;
	float vanGenuchtenN;

	float baseContactAngleDeg;
	float coatingBarrier01;
	float acidReactivity01;
	float clayShrinkSwell01;

	float solidIor;
	float baseRoughness01;
	float baseFriction;
	float sorptionMultiplier;
};

static_assert( sizeof( PorousSubstrateDesc ) == 64u, "PorousSubstrateDesc must be exactly 64 bytes" );
static_assert( alignof( PorousSubstrateDesc ) == 16u, "PorousSubstrateDesc must be 16-byte aligned" );

// Exact 16-byte (alignas(16)) per-cell 3D surface geometry, slope projection, grain angle & albedo.
struct alignas( 16 ) SurfaceCellGeometry {
	uint32_t dryAlbedoSubPack; // [0..7] R, [8..15] G, [16..23] B, [24..31] substrateId
	uint32_t tangentGravPack;  // [0..15] gTanU snorm16, [16..31] gTanV snorm16 (see geomGravityScale)
	uint32_t normalGrainPack;  // [0..15] gNorm snorm16, [16..31] grainAngle unorm16 [0, 2*pi)
	uint32_t elevMaskPack;	   // [0..15] elevM fp16, [16..23] porosityScale unorm8 [0,2], [24..31] geomFlags
};

static_assert( sizeof( SurfaceCellGeometry ) == 16u, "SurfaceCellGeometry must be exactly 16 bytes" );
static_assert( alignof( SurfaceCellGeometry ) == 16u, "SurfaceCellGeometry must be 16-byte aligned" );

// Exact 16-byte (alignas(16)) per-cell aerodynamic & thermal forcing sampled from PhysicalFieldBus.
struct alignas( 16 ) SurfaceCellForcing {
	float windTanUMps;
	float windTanVMps;
	float tempC;
	float relativeHumidity01;
};

static_assert( sizeof( SurfaceCellForcing ) == 16u, "SurfaceCellForcing must be exactly 16 bytes" );
static_assert( alignof( SurfaceCellForcing ) == 16u, "SurfaceCellForcing must be 16-byte aligned" );

// Exact 48-byte (alignas(16)) per-cell resolved spectral optics & friction material state.
struct alignas( 16 ) SurfaceLiquidOpticalState {
	float albedoR;
	float albedoG;
	float albedoB;
	float clearcoatWeight01;

	float iridescenceSpecR;
	float iridescenceSpecG;
	float iridescenceSpecB;
	float roughness01;

	float effectiveIor;
	float meniscusSlopeU;
	float meniscusSlopeV;
	float frictionMultiplier;
};

static_assert( sizeof( SurfaceLiquidOpticalState ) == 48u, "SurfaceLiquidOpticalState must be 48 bytes" );
static_assert( alignof( SurfaceLiquidOpticalState ) == 16u, "SurfaceLiquidOpticalState must be 16B aligned" );

// Exact 128-byte (alignas(16)) simulation uniform parameter block.
struct alignas( 16 ) SurfaceLiquidSimParams {
	uint32_t dimX;
	uint32_t dimY;
	uint32_t speciesCount;
	uint32_t substrateCount;

	uint32_t featureFlags;
	uint32_t stepIndex;
	uint32_t padU0;
	uint32_t padU1;

	float cellSizeM;
	float invCellSizeM;
	float dtS;
	float gravityMps2;

	float maxRivuletSpeedMps;
	float contactPinningScale;
	float capillarySpreadScale;
	float windShearDragCoeff;

	float evaporationRateScale;
	float subsurfaceEvapRatio;
	float boilingEvapBoost;
	float coffeeRingOutflowGain;

	float coffeeRingEdgeEvapBoost;
	float soluteToStainOpticalScale;
	float sorptionBindingRatePerS;
	float maxAcidEtchDepthMm;

	float defaultAmbientTempC;
	float defaultRelativeHumidity;
	float resolveViewCosTheta;
	float airDensityKgM3;

	float padF0;
	float padF1;
	float padF2;
	float padF3;
};

static_assert( sizeof( SurfaceLiquidSimParams ) == 128u, "SurfaceLiquidSimParams must be 128 bytes" );
static_assert( alignof( SurfaceLiquidSimParams ) == 16u, "SurfaceLiquidSimParams must be 16B aligned" );

#ifndef __METAL_VERSION__
static_assert( std::is_trivially_copyable_v<SurfaceLiquidCell> &&
			   std::is_standard_layout_v<SurfaceLiquidCell> );
static_assert( std::is_trivially_copyable_v<PorousSubstrateDesc> &&
			   std::is_standard_layout_v<PorousSubstrateDesc> );
static_assert( std::is_trivially_copyable_v<SurfaceCellGeometry> &&
			   std::is_standard_layout_v<SurfaceCellGeometry> );
static_assert( std::is_trivially_copyable_v<SurfaceCellForcing> &&
			   std::is_standard_layout_v<SurfaceCellForcing> );
static_assert( std::is_trivially_copyable_v<SurfaceLiquidOpticalState> &&
			   std::is_standard_layout_v<SurfaceLiquidOpticalState> );
static_assert( std::is_trivially_copyable_v<SurfaceLiquidSimParams> &&
			   std::is_standard_layout_v<SurfaceLiquidSimParams> );
#endif

namespace slf_detail {

inline float sAbs( float x ) {
#ifdef __METAL_VERSION__
	return fabs( x );
#else
	return std::fabs( x );
#endif
}

inline float sMin( float a, float b ) {
	return a < b ? a : b;
}

inline float sMax( float a, float b ) {
	return a > b ? a : b;
}

inline float sClamp( float x, float lo, float hi ) {
	return sMin( sMax( x, lo ), hi );
}

inline float sSaturate( float x ) {
	return sClamp( x, 0.0f, 1.0f );
}

inline float sMix( float a, float b, float t ) {
	return a + ( b - a ) * t;
}

inline float sSqrt( float x ) {
#ifdef __METAL_VERSION__
	return sqrt( x > 0.0f ? x : 0.0f );
#else
	return std::sqrt( x > 0.0f ? x : 0.0f );
#endif
}

inline float sExp( float x ) {
	const float cx = sClamp( x, -80.0f, 80.0f );
#ifdef __METAL_VERSION__
	return exp( cx );
#else
	return std::exp( cx );
#endif
}

inline float sSin( float x ) {
#ifdef __METAL_VERSION__
	return sin( x );
#else
	return std::sin( x );
#endif
}

inline float sCos( float x ) {
#ifdef __METAL_VERSION__
	return cos( x );
#else
	return std::cos( x );
#endif
}

inline float sPowPos( float base, float exponent ) {
	const float b = sMax( base, 0.0f );
	if ( b <= 1.0e-20f ) {
		return exponent <= 0.0f ? 1.0f : 0.0f;
	}
#ifdef __METAL_VERSION__
	return pow( b, exponent );
#else
	return std::pow( b, exponent );
#endif
}

inline float sFloor( float x ) {
#ifdef __METAL_VERSION__
	return floor( x );
#else
	return std::floor( x );
#endif
}

inline bool sIsFinite( float x ) {
#ifdef __METAL_VERSION__
	return isfinite( x );
#else
	return std::isfinite( x );
#endif
}

inline float sFiniteOr( float x, float fallback ) {
	return sIsFinite( x ) ? x : fallback;
}

inline uint16_t slfF32ToHalfBits( float x ) {
	const float safe = sFiniteOr( x, 0.0f );
#ifdef __METAL_VERSION__
	return as_type<uint16_t>( half( sClamp( safe, -65504.0f, 65504.0f ) ) );
#else
	uint32_t bits = 0u;
	const float clamped = sClamp( safe, -65504.0f, 65504.0f );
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

inline float slfHalfBitsToF32( uint16_t h ) {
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
	const float scaled = sSaturate( sFiniteOr( v01, 0.0f ) ) * static_cast<float>( maxInt );
	return static_cast<uint32_t>( sFloor( scaled + 0.5f ) );
}

inline float unpackUnormN( uint32_t raw, uint32_t bits ) {
	const uint32_t maxInt = ( 1u << bits ) - 1u;
	return static_cast<float>( raw & maxInt ) / static_cast<float>( maxInt );
}

inline uint16_t packSnorm16( float vNeg1To1 ) {
	const float clamped = sClamp( sFiniteOr( vNeg1To1, 0.0f ), -1.0f, 1.0f );
	const int32_t q = static_cast<int32_t>( sFloor( clamped * 32767.0f + 0.5f ) );
	const int32_t c = q < -32767 ? -32767 : ( q > 32767 ? 32767 : q );
	return static_cast<uint16_t>( static_cast<int16_t>( c ) );
}

inline float unpackSnorm16( uint16_t raw ) {
	const int16_t s = static_cast<int16_t>( raw );
	return sClamp( static_cast<float>( s ) / 32767.0f, -1.0f, 1.0f );
}

} // namespace slf_detail

// ----------------------------------------------------------------------------
// Cell, Geometry & Residue Bit-Packing Accessors (Identical CPU & Metal 3.1)
// ----------------------------------------------------------------------------

inline uint32_t packCellSpecies( uint32_t primaryId, uint32_t secondaryId, float secondaryFrac01 ) {
	const uint32_t p0 = primaryId > kSurfaceLiquidMaxSpeciesSlots ? kSurfaceLiquidSpeciesNone : primaryId;
	const uint32_t p1 = ( secondaryId > kSurfaceLiquidMaxSpeciesSlots || secondaryId == p0 )
							? kSurfaceLiquidSpeciesNone
							: secondaryId;
	const float frac = ( p1 == kSurfaceLiquidSpeciesNone ) ? 0.0f : slf_detail::sSaturate( secondaryFrac01 );
	const uint32_t f8 = slf_detail::packUnormN( frac, 8u );
	return ( p0 & 0xFFFu ) | ( ( p1 & 0xFFFu ) << 12u ) | ( ( f8 & 0xFFu ) << 24u );
}

inline uint32_t cellPrimarySpecies( SurfaceLiquidCell c ) {
	return c.speciesPack & 0xFFFu;
}

inline uint32_t cellSecondarySpecies( SurfaceLiquidCell c ) {
	return ( c.speciesPack >> 12u ) & 0xFFFu;
}

inline float cellSecondaryFrac( SurfaceLiquidCell c ) {
	return slf_detail::unpackUnormN( c.speciesPack >> 24u, 8u );
}

inline uint32_t packCellVelocity( float vx, float vy ) {
	const uint32_t lo = static_cast<uint32_t>( slf_detail::slfF32ToHalfBits( vx ) );
	const uint32_t hi = static_cast<uint32_t>( slf_detail::slfF32ToHalfBits( vy ) );
	return lo | ( hi << 16u );
}

inline SlfF2 unpackCellVelocity( SurfaceLiquidCell c ) {
	const float vx = slf_detail::slfHalfBitsToF32( static_cast<uint16_t>( c.velPack & 0xFFFFu ) );
	const float vy = slf_detail::slfHalfBitsToF32( static_cast<uint16_t>( ( c.velPack >> 16u ) & 0xFFFFu ) );
	return SlfF2{ vx, vy };
}

inline void packCellResidues( ORRA_SLF_THREAD SurfaceLiquidCell& c, float stainDeposit, float crustProgress01,
							  float acidEtch01 ) {
	const uint32_t stain22 = slf_detail::packUnormN( stainDeposit / kSlfStainMaxOptical, 22u );
	const uint32_t crust21 = slf_detail::packUnormN( crustProgress01, 21u );
	const uint32_t etch21 = slf_detail::packUnormN( acidEtch01, 21u );
	c.residuePack0 = ( stain22 & 0x3FFFFFu ) | ( ( crust21 & 0x3FFu ) << 22u );
	c.residuePack1 = ( ( crust21 >> 10u ) & 0x7FFu ) | ( ( etch21 & 0x1FFFFFu ) << 11u );
}

inline float cellStainDeposit( SurfaceLiquidCell c ) {
	return slf_detail::unpackUnormN( c.residuePack0 & 0x3FFFFFu, 22u ) * kSlfStainMaxOptical;
}

inline float cellCrustProgress( SurfaceLiquidCell c ) {
	const uint32_t lo10 = ( c.residuePack0 >> 22u ) & 0x3FFu;
	const uint32_t hi11 = c.residuePack1 & 0x7FFu;
	return slf_detail::unpackUnormN( lo10 | ( hi11 << 10u ), 21u );
}

inline float cellAcidEtch01( SurfaceLiquidCell c ) {
	return slf_detail::unpackUnormN( ( c.residuePack1 >> 11u ) & 0x1FFFFFu, 21u );
}

inline SurfaceLiquidCell makeEmptySurfaceLiquidCell() {
	SurfaceLiquidCell c;
	c.hFilmM = 0.0f;
	c.hSubM = 0.0f;
	c.ageSec = 0.0f;
	c.soluteMassM = 0.0f;
	c.speciesPack = packCellSpecies( kSurfaceLiquidSpeciesNone, kSurfaceLiquidSpeciesNone, 0.0f );
	c.velPack = packCellVelocity( 0.0f, 0.0f );
	c.residuePack0 = 0u;
	c.residuePack1 = 0u;
	return c;
}

inline SurfaceCellGeometry makeSurfaceCellGeometry( SlfF3 dryAlbedoRgb, uint32_t substrateId, float gTanUMps2,
													float gTanVMps2, float gNormMps2, float grainAngleRad,
													float elevationM, float porosityScale,
													uint32_t geomFlags ) {
	using namespace slf_detail;
	SurfaceCellGeometry g;
	const uint32_t r8 = packUnormN( dryAlbedoRgb.x, 8u );
	const uint32_t g8 = packUnormN( dryAlbedoRgb.y, 8u );
	const uint32_t b8 = packUnormN( dryAlbedoRgb.z, 8u );
	const uint32_t sub8 = substrateId & 0xFFu;
	g.dryAlbedoSubPack = r8 | ( g8 << 8u ) | ( b8 << 16u ) | ( sub8 << 24u );

	// Keep sub-millimetre/s² precision at normal gravity. A single bit extends
	// the range to all accelerations supported by the field configuration.
	const bool wide =
		sMax( sMax( sAbs( gTanUMps2 ), sAbs( gTanVMps2 ) ), sAbs( gNormMps2 ) ) > kSlfGeomGravScaleMps2;
	const float scale = wide ? kSlfMaxGravityMps2 : kSlfGeomGravScaleMps2;
	geomFlags =
		( geomFlags & ~uint32_t( kSlfGeomWideGravity ) ) | ( wide ? uint32_t( kSlfGeomWideGravity ) : 0u );
	const uint32_t gu16 = packSnorm16( gTanUMps2 / scale );
	const uint32_t gv16 = packSnorm16( gTanVMps2 / scale );
	g.tangentGravPack = gu16 | ( gv16 << 16u );

	float wrappedAngle = grainAngleRad - kSlfTwoPi * sFloor( grainAngleRad / kSlfTwoPi );
	if ( wrappedAngle < 0.0f ) {
		wrappedAngle += kSlfTwoPi;
	}
	const uint32_t gn16 = packSnorm16( gNormMps2 / scale );
	const uint32_t ang16 = packUnormN( wrappedAngle / kSlfTwoPi, 16u );
	g.normalGrainPack = gn16 | ( ang16 << 16u );

	const uint32_t elev16 = static_cast<uint32_t>( slfF32ToHalfBits( elevationM ) );
	const uint32_t por8 = packUnormN( porosityScale * 0.5f, 8u );
	g.elevMaskPack = elev16 | ( por8 << 16u ) | ( ( geomFlags & 0xFFu ) << 24u );
	return g;
}

inline SlfF3 geomDryAlbedo( SurfaceCellGeometry g ) {
	return SlfF3{
		slf_detail::unpackUnormN( g.dryAlbedoSubPack, 8u ),
		slf_detail::unpackUnormN( g.dryAlbedoSubPack >> 8u, 8u ),
		slf_detail::unpackUnormN( g.dryAlbedoSubPack >> 16u, 8u ),
	};
}

inline uint32_t geomSubstrateId( SurfaceCellGeometry g ) {
	return ( g.dryAlbedoSubPack >> 24u ) & 0xFFu;
}

inline float geomGravityScale( SurfaceCellGeometry g ) {
	return ( ( g.elevMaskPack >> 24u ) & kSlfGeomWideGravity ) != 0u ? kSlfMaxGravityMps2
																	 : kSlfGeomGravScaleMps2;
}

inline SlfF2 geomTangentGravity( SurfaceCellGeometry g ) {
	return SlfF2{
		slf_detail::unpackSnorm16( static_cast<uint16_t>( g.tangentGravPack & 0xFFFFu ) ) *
			geomGravityScale( g ),
		slf_detail::unpackSnorm16( static_cast<uint16_t>( ( g.tangentGravPack >> 16u ) & 0xFFFFu ) ) *
			geomGravityScale( g ),
	};
}

inline float geomNormalGravity( SurfaceCellGeometry g ) {
	return slf_detail::unpackSnorm16( static_cast<uint16_t>( g.normalGrainPack & 0xFFFFu ) ) *
		   geomGravityScale( g );
}

inline float geomGrainAngleRad( SurfaceCellGeometry g ) {
	return slf_detail::unpackUnormN( ( g.normalGrainPack >> 16u ) & 0xFFFFu, 16u ) * kSlfTwoPi;
}

inline float geomElevationM( SurfaceCellGeometry g ) {
	return slf_detail::slfHalfBitsToF32( static_cast<uint16_t>( g.elevMaskPack & 0xFFFFu ) );
}

inline float geomPorosityScale( SurfaceCellGeometry g ) {
	return slf_detail::unpackUnormN( ( g.elevMaskPack >> 16u ) & 0xFFu, 8u ) * 2.0f;
}

inline uint32_t geomFlags( SurfaceCellGeometry g ) {
	return ( g.elevMaskPack >> 24u ) & 0xFFu;
}

// ----------------------------------------------------------------------------
// Scientifically Calibrated Built-In Porous Substrate Presets
// ----------------------------------------------------------------------------

inline PorousSubstrateDesc makeBuiltinPorousSubstrate( uint32_t kind ) {
	PorousSubstrateDesc s;
	s.substrateId = kSubstrateImpermeableGlass;
	s.porosity01 = 0.0f;
	s.poreRadiusM = 1.0e-6f;
	s.maxPenetrationDepthM = 0.0f;
	s.permeabilityUM2 = 0.0f;
	s.permeabilityVM2 = 0.0f;
	s.vanGenuchtenAlphaPerM = 1.0f;
	s.vanGenuchtenN = 2.0f;
	s.baseContactAngleDeg = 32.0f;
	s.coatingBarrier01 = 1.0f;
	s.acidReactivity01 = 0.02f;
	s.clayShrinkSwell01 = 0.0f;
	s.solidIor = 1.52f;
	s.baseRoughness01 = 0.06f;
	s.baseFriction = 0.55f;
	s.sorptionMultiplier = 0.0f;

	switch ( kind ) {
		case kSubstrateImpermeableGlass:
			return s;

		case kSubstratePolishedStone:
			s.substrateId = kSubstratePolishedStone;
			s.porosity01 = 0.04f;
			s.poreRadiusM = 2.0e-6f;
			s.maxPenetrationDepthM = 0.005f;
			s.permeabilityUM2 = 2.0e-13f;
			s.permeabilityVM2 = 2.0e-13f;
			s.vanGenuchtenAlphaPerM = 0.6f;
			s.vanGenuchtenN = 1.8f;
			s.baseContactAngleDeg = 42.0f;
			s.coatingBarrier01 = 0.25f;
			s.acidReactivity01 = 0.18f;
			s.clayShrinkSwell01 = 0.05f;
			s.solidIor = 1.54f;
			s.baseRoughness01 = 0.28f;
			s.baseFriction = 0.72f;
			s.sorptionMultiplier = 0.35f;
			return s;

		case kSubstrateRoughSandstone:
			s.substrateId = kSubstrateRoughSandstone;
			s.porosity01 = 0.22f;
			s.poreRadiusM = 1.2e-5f;
			s.maxPenetrationDepthM = 0.025f;
			s.permeabilityUM2 = 1.8e-11f;
			s.permeabilityVM2 = 1.8e-11f;
			s.vanGenuchtenAlphaPerM = 1.8f;
			s.vanGenuchtenN = 2.1f;
			s.baseContactAngleDeg = 28.0f;
			s.coatingBarrier01 = 0.0f;
			s.acidReactivity01 = 0.30f;
			s.clayShrinkSwell01 = 0.10f;
			s.solidIor = 1.54f;
			s.baseRoughness01 = 0.74f;
			s.baseFriction = 0.88f;
			s.sorptionMultiplier = 0.75f;
			return s;

		case kSubstrateOakWoodGrain:
			// Strongly anisotropic longitudinal vessels (k_u = 8 * k_v along wood grain)
			s.substrateId = kSubstrateOakWoodGrain;
			s.porosity01 = 0.42f;
			s.poreRadiusM = 1.8e-5f;
			s.maxPenetrationDepthM = 0.015f;
			s.permeabilityUM2 = 9.6e-11f;
			s.permeabilityVM2 = 1.2e-11f;
			s.vanGenuchtenAlphaPerM = 2.2f;
			s.vanGenuchtenN = 1.9f;
			s.baseContactAngleDeg = 35.0f;
			s.coatingBarrier01 = 0.0f;
			s.acidReactivity01 = 0.40f;
			s.clayShrinkSwell01 = 0.35f;
			s.solidIor = 1.53f;
			s.baseRoughness01 = 0.58f;
			s.baseFriction = 0.78f;
			s.sorptionMultiplier = 1.25f;
			return s;

		case kSubstrateWovenLinen:
			// Warp/weft fibrous capillary weave (k_u = 2.6 * k_v, rapid chromatographic wicking)
			s.substrateId = kSubstrateWovenLinen;
			s.porosity01 = 0.62f;
			s.poreRadiusM = 2.5e-5f;
			s.maxPenetrationDepthM = 0.004f;
			s.permeabilityUM2 = 2.6e-10f;
			s.permeabilityVM2 = 1.0e-10f;
			s.vanGenuchtenAlphaPerM = 3.0f;
			s.vanGenuchtenN = 2.2f;
			s.baseContactAngleDeg = 22.0f;
			s.coatingBarrier01 = 0.0f;
			s.acidReactivity01 = 0.55f;
			s.clayShrinkSwell01 = 0.25f;
			s.solidIor = 1.54f;
			s.baseRoughness01 = 0.82f;
			s.baseFriction = 0.85f;
			s.sorptionMultiplier = 1.50f;
			return s;

		case kSubstrateRawLeather:
			s.substrateId = kSubstrateRawLeather;
			s.porosity01 = 0.28f;
			s.poreRadiusM = 8.0e-6f;
			s.maxPenetrationDepthM = 0.006f;
			s.permeabilityUM2 = 1.4e-11f;
			s.permeabilityVM2 = 1.1e-11f;
			s.vanGenuchtenAlphaPerM = 1.5f;
			s.vanGenuchtenN = 1.7f;
			s.baseContactAngleDeg = 48.0f;
			s.coatingBarrier01 = 0.15f;
			s.acidReactivity01 = 0.50f;
			s.clayShrinkSwell01 = 0.40f;
			s.solidIor = 1.53f;
			s.baseRoughness01 = 0.52f;
			s.baseFriction = 0.80f;
			s.sorptionMultiplier = 1.30f;
			return s;

		case kSubstrateLimestoneReactive:
			// Calcium carbonate stone: high acid reactivity for rapid chemical pit-etching
			s.substrateId = kSubstrateLimestoneReactive;
			s.porosity01 = 0.18f;
			s.poreRadiusM = 7.0e-6f;
			s.maxPenetrationDepthM = 0.020f;
			s.permeabilityUM2 = 8.5e-12f;
			s.permeabilityVM2 = 8.5e-12f;
			s.vanGenuchtenAlphaPerM = 1.4f;
			s.vanGenuchtenN = 1.85f;
			s.baseContactAngleDeg = 34.0f;
			s.coatingBarrier01 = 0.0f;
			s.acidReactivity01 = 0.95f;
			s.clayShrinkSwell01 = 0.10f;
			s.solidIor = 1.58f;
			s.baseRoughness01 = 0.42f;
			s.baseFriction = 0.82f;
			s.sorptionMultiplier = 0.80f;
			return s;

		case kSubstrateClaySoil:
			s.substrateId = kSubstrateClaySoil;
			s.porosity01 = 0.46f;
			s.poreRadiusM = 4.0e-6f;
			s.maxPenetrationDepthM = 0.040f;
			s.permeabilityUM2 = 6.0e-12f;
			s.permeabilityVM2 = 6.0e-12f;
			s.vanGenuchtenAlphaPerM = 0.9f;
			s.vanGenuchtenN = 1.45f;
			s.baseContactAngleDeg = 26.0f;
			s.coatingBarrier01 = 0.0f;
			s.acidReactivity01 = 0.35f;
			s.clayShrinkSwell01 = 0.92f;
			s.solidIor = 1.56f;
			s.baseRoughness01 = 0.88f;
			s.baseFriction = 0.90f;
			s.sorptionMultiplier = 1.15f;
			return s;

		case kSubstratePaintedMetal:
			s.substrateId = kSubstratePaintedMetal;
			s.porosity01 = 0.0f;
			s.poreRadiusM = 1.0e-6f;
			s.maxPenetrationDepthM = 0.0f;
			s.permeabilityUM2 = 0.0f;
			s.permeabilityVM2 = 0.0f;
			s.vanGenuchtenAlphaPerM = 1.0f;
			s.vanGenuchtenN = 2.0f;
			s.baseContactAngleDeg = 64.0f;
			s.coatingBarrier01 = 0.92f;
			s.acidReactivity01 = 0.65f;
			s.clayShrinkSwell01 = 0.0f;
			s.solidIor = 1.50f;
			s.baseRoughness01 = 0.22f;
			s.baseFriction = 0.62f;
			s.sorptionMultiplier = 0.08f;
			return s;

		default:
			return s;
	}
}

// ----------------------------------------------------------------------------
// Shared Core Physics Helpers (Identical C++20 CPU Reference & Metal 3.1 GPU)
// ----------------------------------------------------------------------------

inline uint32_t mergeSpeciesPack( uint32_t dstPack, float dstMass, uint32_t srcPack, float srcMass ) {
	if ( srcMass <= 1.0e-12f ) {
		return dstPack;
	}
	const uint32_t s0 = srcPack & 0xFFFu;
	if ( s0 == kSurfaceLiquidSpeciesNone ) {
		return dstPack;
	}
	if ( dstMass <= 1.0e-12f || ( dstPack & 0xFFFu ) == kSurfaceLiquidSpeciesNone ) {
		return srcPack;
	}

	const uint32_t d0 = dstPack & 0xFFFu;
	const uint32_t d1 = ( dstPack >> 12u ) & 0xFFFu;
	const float df1 = slf_detail::unpackUnormN( dstPack >> 24u, 8u );
	const uint32_t s1 = ( srcPack >> 12u ) & 0xFFFu;
	const float sf1 = slf_detail::unpackUnormN( srcPack >> 24u, 8u );

	uint32_t ids[4] = { d0, d1, s0, s1 };
	float w[4] = {
		dstMass * ( 1.0f - df1 ),
		( d1 != kSurfaceLiquidSpeciesNone ) ? ( dstMass * df1 ) : 0.0f,
		srcMass * ( 1.0f - sf1 ),
		( s1 != kSurfaceLiquidSpeciesNone ) ? ( srcMass * sf1 ) : 0.0f,
	};

	// Fold duplicate species IDs into their first slot.
	for ( int i = 0; i < 4; ++i ) {
		if ( ids[i] == kSurfaceLiquidSpeciesNone || w[i] <= 0.0f ) {
			w[i] = 0.0f;
			continue;
		}
		for ( int j = i + 1; j < 4; ++j ) {
			if ( ids[j] == ids[i] ) {
				w[i] += w[j];
				w[j] = 0.0f;
				ids[j] = kSurfaceLiquidSpeciesNone;
			}
		}
	}

	uint32_t best0 = kSurfaceLiquidSpeciesNone;
	uint32_t best1 = kSurfaceLiquidSpeciesNone;
	float w0 = 0.0f;
	float w1 = 0.0f;
	for ( int i = 0; i < 4; ++i ) {
		if ( ids[i] == kSurfaceLiquidSpeciesNone || w[i] <= 0.0f ) {
			continue;
		}
		if ( w[i] > w0 ) {
			best1 = best0;
			w1 = w0;
			best0 = ids[i];
			w0 = w[i];
		} else if ( w[i] > w1 ) {
			best1 = ids[i];
			w1 = w[i];
		}
	}
	if ( best0 == kSurfaceLiquidSpeciesNone ) {
		return packCellSpecies( kSurfaceLiquidSpeciesNone, kSurfaceLiquidSpeciesNone, 0.0f );
	}
	const float frac1 =
		( best1 != kSurfaceLiquidSpeciesNone && ( w0 + w1 ) > 1.0e-12f ) ? ( w1 / ( w0 + w1 ) ) : 0.0f;
	return packCellSpecies( best0, best1, frac1 );
}

inline float evalEffectiveSurfaceTensionNm( engine::physics::thermo::LiquidSpeciesGpu sp, float tempC ) {
	const float dT = ( tempC + kSlfZeroCelsiusK ) - engine::physics::thermo::kLiquidRefTempK;
	return slf_detail::sMax( 0.005f, sp.surfaceTensionNm + sp.dSigmaDtNmK * dT );
}

inline float slfPermAlongAxis( PorousSubstrateDesc s, float angleRad, uint32_t axis ) {
	const float ca = slf_detail::sCos( angleRad );
	const float sa = slf_detail::sSin( angleRad );
	const float c2 = ca * ca;
	const float s2 = sa * sa;
	return ( axis == 0u ) ? ( s.permeabilityUM2 * c2 + s.permeabilityVM2 * s2 )
						  : ( s.permeabilityUM2 * s2 + s.permeabilityVM2 * c2 );
}

inline float evalContactPinningStressPa( engine::physics::thermo::LiquidSpeciesGpu sp, PorousSubstrateDesc sub,
										 float tempC, float gravityMps2, float pinningScale ) {
	using namespace slf_detail;
	if ( pinningScale <= 0.0f ) {
		return 0.0f;
	}
	const float sigma = evalEffectiveSurfaceTensionNm( sp, tempC );
	const float g = sMax( gravityMps2, 0.1f );
	// Characteristic Furmidge drop footprint length L = 2 * l_c (capillary length).
	const float capLen = sSqrt( sigma / sMax( sp.densityKgM3 * g, 1.0f ) );

	// Subtle substrate shift preserves 0 <= thetaRec <= thetaAdv <= 180.
	const float subBias = ( sub.baseContactAngleDeg - 38.0f ) * 0.25f;
	const float thAdvDeg = sClamp( sp.contactAngleAdvDeg + subBias, 2.0f, 178.0f );
	const float thRecDeg = sClamp( sp.contactAngleRecDeg + subBias * 0.6f, 0.0f, thAdvDeg );
	const float cosDiff = sMax( 0.0f, sCos( thRecDeg * kSlfDegToRad ) - sCos( thAdvDeg * kSlfDegToRad ) );
	return pinningScale * ( 0.5f * sigma / sMax( capLen, 1.0e-4f ) ) * cosDiff;
}

inline float evalWaterSatVaporPressurePa( float tempC ) {
	const float tc = slf_detail::sClamp( tempC, -50.0f, 150.0f );
	return 611.2f * slf_detail::sExp( ( 17.62f * tc ) / ( 243.12f + tc ) );
}

inline float evalSpeciesEvapRateMps( engine::physics::thermo::LiquidSpeciesGpu sp, float tempC, float rh01,
									 float windSpeedMps, SurfaceLiquidSimParams p ) {
	using namespace slf_detail;
	if ( sp.volatilityScale <= 0.0f || sp.vaporPressure20CPa <= 0.0f || p.evaporationRateScale <= 0.0f ) {
		return 0.0f;
	}
	const float eWaterT = evalWaterSatVaporPressurePa( tempC );
	const float eSpT = sp.vaporPressure20CPa * ( eWaterT / 2338.8f );
	const bool isAqueous = ( ( sp.flags & engine::physics::thermo::kLiquidFlagHydrophobicOil ) == 0u ) &&
						   ( ( sp.flags & engine::physics::thermo::kLiquidFlagSolventDegreaser ) == 0u ||
							 sp.speciesId == engine::physics::thermo::kLiquidSpeciesSurfactantSoap );
	const float effRh = isAqueous ? sSaturate( rh01 ) : 0.0f;
	const float vpdPa = sMax( 0.0f, eSpT * ( 1.0f - effRh ) );

	const float windFactor = 1.0f + 0.55f * sMax( windSpeedMps, 0.0f );
	const float tempK = tempC + kSlfZeroCelsiusK;
	const float superHeatK = sMax( 0.0f, tempK - ( sp.boilingTempK - 2.0f ) );
	const float boilFactor = 1.0f + p.boilingEvapBoost * ( superHeatK * 0.1f );
	const float rhoRel = sMax( sp.densityKgM3 * 0.001f, 0.25f );

	return p.evaporationRateScale * sp.volatilityScale * ( vpdPa / kSlfStdAtmPa ) * windFactor * boilFactor /
		   rhoRel;
}

struct ThinFilmFaceFlux {
	float volM;	   // Signed film column transferred L -> R in dt [m]
	float soluteM; // Signed solute column transferred L -> R in dt [m]
	float velMps;  // Signed face rivulet velocity [m/s]
};

inline ThinFilmFaceFlux computeThinFilmFaceFlux( SurfaceLiquidCell cL, SurfaceLiquidCell cR,
												 SurfaceCellGeometry gL, SurfaceCellGeometry gR,
												 SurfaceCellForcing fL, SurfaceCellForcing fR,
												 engine::physics::thermo::LiquidSpeciesGpu spL,
												 engine::physics::thermo::LiquidSpeciesGpu spR,
												 PorousSubstrateDesc subL, PorousSubstrateDesc subR,
												 uint32_t axis, SurfaceLiquidSimParams p ) {
	using namespace slf_detail;
	using namespace engine::physics::thermo;

	ThinFilmFaceFlux out{ 0.0f, 0.0f, 0.0f };
	if ( ( geomFlags( gL ) & kSlfGeomActive ) == 0u || ( geomFlags( gR ) & kSlfGeomActive ) == 0u ) {
		return out;
	}
	if ( cL.hFilmM <= kSlfMinActiveDepthM && cR.hFilmM <= kSlfMinActiveDepthM ) {
		return out;
	}

	const SlfF2 gTanL = geomTangentGravity( gL );
	const SlfF2 gTanR = geomTangentGravity( gR );
	const float gTan = 0.5f * ( ( axis == 0u ) ? ( gTanL.x + gTanR.x ) : ( gTanL.y + gTanR.y ) );
	const float gPress = sMax( 0.0f, -0.5f * ( geomNormalGravity( gL ) + geomNormalGravity( gR ) ) );

	const float elevL = geomElevationM( gL );
	const float elevR = geomElevationM( gR );
	const float dhHead = ( cR.hFilmM + elevR ) - ( cL.hFilmM + elevL );
	const float dhFilm = cR.hFilmM - cL.hFilmM;

	const float tempC = 0.5f * ( fL.tempC + fR.tempC );
	const float windAxis =
		0.5f * ( ( axis == 0u ) ? ( fL.windTanUMps + fR.windTanUMps ) : ( fL.windTanVMps + fR.windTanVMps ) );
	const float windU = 0.5f * ( fL.windTanUMps + fR.windTanUMps );
	const float windV = 0.5f * ( fL.windTanVMps + fR.windTanVMps );
	const float windMag = sSqrt( windU * windU + windV * windV );

	const float hFace = sMax( 0.5f * ( cL.hFilmM + cR.hFilmM ), 0.5f * sMax( cL.hFilmM, cR.hFilmM ) );
	const LiquidSpeciesGpu spInit = ( cL.hFilmM >= cR.hFilmM ) ? spL : spR;
	float rho = sMax( spInit.densityKgM3, 100.0f );
	float sigma = evalEffectiveSurfaceTensionNm( spInit, tempC );

	// Tangential body + hydrostatic leveling + capillary smoothing + wind shear stress [Pa].
	float tauGrav = rho * hFace * gTan;
	float tauHydro = -rho * hFace * gPress * ( dhHead * p.invCellSizeM );
	float tauCap = -p.capillarySpreadScale * sigma * hFace * hFace *
				   ( dhFilm * p.invCellSizeM * p.invCellSizeM ) * p.invCellSizeM;
	const float tauWind = p.airDensityKgM3 * p.windShearDragCoeff * windMag * windAxis;
	float tauDrive = tauGrav + tauHydro + tauCap + tauWind;

	const bool donorIsLeft = ( tauDrive >= 0.0f );
	const SurfaceLiquidCell donor = donorIsLeft ? cL : cR;
	if ( donor.hFilmM <= kSlfMinActiveDepthM ) {
		return out;
	}

	const LiquidSpeciesGpu spDonor = donorIsLeft ? spL : spR;
	const PorousSubstrateDesc subDonor = donorIsLeft ? subL : subR;
	if ( spDonor.speciesId != spInit.speciesId ) {
		rho = sMax( spDonor.densityKgM3, 100.0f );
		sigma = evalEffectiveSurfaceTensionNm( spDonor, tempC );
		tauGrav = rho * hFace * gTan;
		tauHydro = -rho * hFace * gPress * ( dhHead * p.invCellSizeM );
		tauCap = -p.capillarySpreadScale * sigma * hFace * hFace *
				 ( dhFilm * p.invCellSizeM * p.invCellSizeM ) * p.invCellSizeM;
		tauDrive = tauGrav + tauHydro + tauCap + tauWind;
		if ( ( donorIsLeft && tauDrive <= 0.0f ) || ( !donorIsLeft && tauDrive >= 0.0f ) ) {
			return out;
		}
	}

	const float gelFrac =
		( ( spDonor.flags & kLiquidFlagCoagulates ) != 0u ) ? cellCrustProgress( donor ) : 0.0f;
	const float tauPin =
		evalContactPinningStressPa( spDonor, subDonor, tempC, p.gravityMps2, p.contactPinningScale );
	const float tauYield = evalYieldStressPa( spDonor, gelFrac );
	const float tauThresh = tauPin + tauYield;

	const float absDrive = sAbs( tauDrive );
	if ( absDrive <= tauThresh ) {
		return out;
	}
	const float tauExcess = ( tauDrive >= 0.0f ? 1.0f : -1.0f ) * ( absDrive - tauThresh );

	const SlfF2 vL = unpackCellVelocity( cL );
	const SlfF2 vR = unpackCellVelocity( cR );
	const float vPrev = 0.5f * ( ( axis == 0u ) ? ( vL.x + vR.x ) : ( vL.y + vR.y ) );

	// Two-step Picard evaluation for Carreau-Yasuda shear-thinning viscosity coupling.
	const float hEff = sMax( donor.hFilmM, 1.0e-5f );
	float muEff = evalEffectiveViscosityPaS( spDonor, sAbs( vPrev ) / hEff, gelFrac, tempC );
	const float gamma1 = sMax( sAbs( vPrev ) / hEff, sAbs( tauExcess ) / sMax( muEff, 1.0e-5f ) );
	muEff = evalEffectiveViscosityPaS( spDonor, gamma1, gelFrac, tempC );

	// Nusselt laminar free-surface film terminal velocity u_eq = h * tau / (3 * mu).
	const float uEq = sClamp( ( hEff * tauExcess ) / ( 3.0f * sMax( muEff, 1.0e-6f ) ), -p.maxRivuletSpeedMps,
							  p.maxRivuletSpeedMps );
	const float viscRate = ( 3.0f * muEff ) / sMax( rho * hEff * hEff, 1.0e-8f );
	const float decay = sExp( -viscRate * p.dtS );
	const float uFace = sClamp( uEq + ( vPrev - uEq ) * decay, -p.maxRivuletSpeedMps, p.maxRivuletSpeedMps );

	const float rawVol = uFace * donor.hFilmM * p.dtS * p.invCellSizeM;
	const float maxTransfer = kSlfFaceDonorCflCap * donor.hFilmM;
	const float vol = sClamp( rawVol, -maxTransfer, maxTransfer );
	// Ensure flux sign matches donor cell so donor never receives negative outflow.
	if ( ( donorIsLeft && vol <= 0.0f ) || ( !donorIsLeft && vol >= 0.0f ) ) {
		return out;
	}

	const float donorTotal = sMax( donor.hFilmM + donor.hSubM, 1.0e-9f );
	const float cDonor = donor.soluteMassM / donorTotal;
	const float rawSol = cDonor * vol;
	const float maxSol = kSlfFaceDonorCflCap * donor.soluteMassM;
	out.volM = vol;
	out.soluteM = sClamp( rawSol, -maxSol, maxSol );
	out.velMps = uFace;
	return out;
}

inline float computeVerticalImbibitionM( SurfaceLiquidCell c, SurfaceCellGeometry g, SurfaceCellForcing f,
										 engine::physics::thermo::LiquidSpeciesGpu sp, PorousSubstrateDesc sub,
										 SurfaceLiquidSimParams p ) {
	using namespace slf_detail;
	using namespace engine::physics::thermo;

	if ( c.hFilmM <= kSlfMinActiveDepthM ) {
		return 0.0f;
	}
	const float phi = sub.porosity01 * geomPorosityScale( g ) * ( 1.0f - sub.coatingBarrier01 );
	if ( phi <= 1.0e-5f || sub.maxPenetrationDepthM <= 1.0e-6f ) {
		return 0.0f;
	}
	const float hSubCap = phi * sub.maxPenetrationDepthM;
	if ( c.hSubM >= hSubCap ) {
		return 0.0f;
	}

	const float sat = sSaturate( c.hSubM / sMax( hSubCap, 1.0e-6f ) );
	const float zPen = c.hSubM / sMax( phi, 1.0e-4f );
	const float zInit = sMax( sub.poreRadiusM * 20.0f, 2.0e-4f );

	const float sigma = evalEffectiveSurfaceTensionNm( sp, f.tempC );
	const float effAngleRad =
		sClamp( 0.5f * ( sp.contactAngleAdvDeg + sub.baseContactAngleDeg ), 2.0f, 175.0f ) * kSlfDegToRad;
	const float cosTh = sMax( 0.0f, sCos( effAngleRad ) );
	const float pLaplace = ( 2.0f * sigma * cosTh ) / sMax( sub.poreRadiusM, 1.0e-7f );
	const float pVg =
		( sp.densityKgM3 * sMax( p.gravityMps2, 0.1f ) ) / sMax( sub.vanGenuchtenAlphaPerM, 1.0e-3f );
	const float unsat = sPowPos( sMax( 1.0f - sat, 0.0f ), 1.0f / sMax( sub.vanGenuchtenN, 1.05f ) );
	const float pCap = sMin( pLaplace, pVg * 8.0f ) * unsat;

	const float gPress = sMax( 0.0f, -geomNormalGravity( g ) );
	const float pHydro = sp.densityKgM3 * gPress * c.hFilmM;

	const float kVert = sSqrt( sMax( sub.permeabilityUM2, 0.0f ) * sMax( sub.permeabilityVM2, 0.0f ) );
	const float gelFrac = ( ( sp.flags & kLiquidFlagCoagulates ) != 0u ) ? cellCrustProgress( c ) : 0.0f;
	const float muEff = evalEffectiveViscosityPaS( sp, 1.0f, gelFrac, f.tempC );
	const float qImb = ( kVert * ( pCap + pHydro ) ) / sMax( muEff * ( zPen + zInit ), 1.0e-12f );

	return sClamp( qImb * p.dtS, 0.0f, sMin( c.hFilmM, 0.5f * sMax( hSubCap - c.hSubM, 0.0f ) ) );
}

struct PorousWickFaceFlux {
	float volM;	   // Signed subsurface solvent column L -> R in dt [m]
	float soluteM; // Signed retarded pigment/solute column L -> R in dt [m]
};

inline PorousWickFaceFlux computePorousWickFaceFlux( SurfaceLiquidCell cL, SurfaceLiquidCell cR,
													 SurfaceCellGeometry gL, SurfaceCellGeometry gR,
													 SurfaceCellForcing fL, SurfaceCellForcing fR,
													 engine::physics::thermo::LiquidSpeciesGpu spL,
													 engine::physics::thermo::LiquidSpeciesGpu spR,
													 PorousSubstrateDesc subL, PorousSubstrateDesc subR,
													 uint32_t axis, SurfaceLiquidSimParams p ) {
	using namespace slf_detail;
	using namespace engine::physics::thermo;

	PorousWickFaceFlux out{ 0.0f, 0.0f };
	if ( ( geomFlags( gL ) & kSlfGeomActive ) == 0u || ( geomFlags( gR ) & kSlfGeomActive ) == 0u ) {
		return out;
	}
	if ( cL.hSubM <= kSlfMinActiveDepthM && cR.hSubM <= kSlfMinActiveDepthM ) {
		return out;
	}

	const float phiL = subL.porosity01 * geomPorosityScale( gL ) * ( 1.0f - subL.coatingBarrier01 );
	const float phiR = subR.porosity01 * geomPorosityScale( gR ) * ( 1.0f - subR.coatingBarrier01 );
	if ( phiL <= 1.0e-5f || phiR <= 1.0e-5f || subL.maxPenetrationDepthM <= 1.0e-6f ||
		 subR.maxPenetrationDepthM <= 1.0e-6f ) {
		return out;
	}

	const float capL = phiL * subL.maxPenetrationDepthM;
	const float capR = phiR * subR.maxPenetrationDepthM;
	const float satL = sSaturate( cL.hSubM / sMax( capL, 1.0e-6f ) );
	const float satR = sSaturate( cR.hSubM / sMax( capR, 1.0e-6f ) );

	const float kL = slfPermAlongAxis( subL, geomGrainAngleRad( gL ), axis );
	const float kR = slfPermAlongAxis( subR, geomGrainAngleRad( gR ), axis );
	// Harmonic mean permeability across heterogeneous substrate interface.
	const float kFace = ( kL > 0.0f && kR > 0.0f ) ? ( 2.0f * kL * kR / ( kL + kR ) ) : 0.0f;
	if ( kFace <= 0.0f ) {
		return out;
	}

	const LiquidSpeciesGpu spInit = ( cL.hSubM >= cR.hSubM ) ? spL : spR;
	const float tempC = 0.5f * ( fL.tempC + fR.tempC );
	const float sigmaInit = evalEffectiveSurfaceTensionNm( spInit, tempC );
	const float rPore = 0.5f * ( subL.poreRadiusM + subR.poreRadiusM );
	const float baseAng = 0.5f * ( subL.baseContactAngleDeg + subR.baseContactAngleDeg );
	const float effAngleInit =
		sClamp( 0.5f * ( spInit.contactAngleAdvDeg + baseAng ), 2.0f, 175.0f ) * kSlfDegToRad;
	const float pLaplaceInit =
		( 2.0f * sigmaInit * sMax( 0.0f, sCos( effAngleInit ) ) ) / sMax( rPore, 1.0e-7f );
	const float alphaAvg = 0.5f * ( subL.vanGenuchtenAlphaPerM + subR.vanGenuchtenAlphaPerM );
	const float pVgInit = ( spInit.densityKgM3 * sMax( p.gravityMps2, 0.1f ) ) / sMax( alphaAvg, 1.0e-3f );
	const float pCapInit = sMin( pLaplaceInit, pVgInit * 6.0f );

	const SlfF2 gTanL = geomTangentGravity( gL );
	const SlfF2 gTanR = geomTangentGravity( gR );
	const float gTan = 0.5f * ( ( axis == 0u ) ? ( gTanL.x + gTanR.x ) : ( gTanL.y + gTanR.y ) );

	// Capillary matric-suction gradient pulls solvent from wetter to drier pores.
	const float gradPInit = pCapInit * ( satL - satR ) * p.invCellSizeM + spInit.densityKgM3 * gTan;
	const bool donorIsLeft = ( gradPInit >= 0.0f );
	const SurfaceLiquidCell donor = donorIsLeft ? cL : cR;
	const SurfaceLiquidCell recv = donorIsLeft ? cR : cL;
	const float recvCap = donorIsLeft ? capR : capL;
	const float satDonor = donorIsLeft ? satL : satR;
	const PorousSubstrateDesc subDonor = donorIsLeft ? subL : subR;
	const LiquidSpeciesGpu spDonor = donorIsLeft ? spL : spR;

	if ( donor.hSubM <= kSlfMinActiveDepthM || recv.hSubM >= recvCap ) {
		return out;
	}

	const float sigma = evalEffectiveSurfaceTensionNm( spDonor, tempC );
	const float effAngleRad =
		sClamp( 0.5f * ( spDonor.contactAngleAdvDeg + baseAng ), 2.0f, 175.0f ) * kSlfDegToRad;
	const float pLaplace = ( 2.0f * sigma * sMax( 0.0f, sCos( effAngleRad ) ) ) / sMax( rPore, 1.0e-7f );
	const float pVg = ( spDonor.densityKgM3 * sMax( p.gravityMps2, 0.1f ) ) / sMax( alphaAvg, 1.0e-3f );
	const float pCapScale = sMin( pLaplace, pVg * 6.0f );
	const float gradP = pCapScale * ( satL - satR ) * p.invCellSizeM + spDonor.densityKgM3 * gTan;
	if ( ( donorIsLeft && gradP <= 0.0f ) || ( !donorIsLeft && gradP >= 0.0f ) ) {
		return out;
	}

	const float vgN = sMax( subDonor.vanGenuchtenN, 1.05f );
	const float vgM = 1.0f - ( 1.0f / vgN );
	const float sTerm = sPowPos( satDonor, 1.0f / vgM );
	const float oneMinusS = 1.0f - sPowPos( sMax( 1.0f - sTerm, 0.0f ), vgM );
	const float kRel = sClamp( 0.18f * satDonor + sSqrt( satDonor ) * oneMinusS * oneMinusS, 0.0f, 1.0f );

	const float gelFrac =
		( ( spDonor.flags & kLiquidFlagCoagulates ) != 0u ) ? cellCrustProgress( donor ) : 0.0f;
	const float muEff = evalEffectiveViscosityPaS( spDonor, 0.5f, gelFrac, tempC );

	// 2D slab Richards Darcy flux: kRel(satDonor) already encodes unsaturated conductivity
	// averaged across the porous layer thickness, avoiding triple-counting saturation.
	const float zSlab = sMax( 0.5f * ( subL.maxPenetrationDepthM + subR.maxPenetrationDepthM ), rPore * 15.0f );

	const float qDarcy = ( kFace * kRel / sMax( muEff, 1.0e-6f ) ) * gradP;
	const float rawVol = qDarcy * zSlab * p.dtS * p.invCellSizeM;

	const float maxDonor = kSlfFaceDonorCflCap * donor.hSubM;
	const float maxRecv = 0.12f * sMax( recvCap - recv.hSubM, 0.0f );
	const float volMag = sMin( sAbs( rawVol ), sMin( maxDonor, maxRecv ) );
	const float vol = donorIsLeft ? volMag : -volMag;

	// Chromatographic retardation R_f: solvent front outruns pigment/dye/blood-cell front.
	const float rfEff = sClamp(
		spDonor.chromaRetardationRf / sMax( 0.5f + 0.5f * subDonor.sorptionMultiplier, 0.5f ), 0.04f, 1.0f );
	const float donorTotal = sMax( donor.hFilmM + donor.hSubM, 1.0e-9f );
	const float cDonor = donor.soluteMassM / donorTotal;
	const float rawSol = rfEff * cDonor * vol;
	const float maxSol = kSlfFaceDonorCflCap * donor.soluteMassM;
	out.volM = vol;
	out.soluteM = sClamp( rawSol, -maxSol, maxSol );
	return out;
}

struct CoffeeRingFaceFlux {
	float volM;	   // Signed film capillary compensation column L -> R [m]
	float soluteM; // Signed solute swept toward pinned contact line L -> R [m]
};

inline CoffeeRingFaceFlux computeCoffeeRingFaceFlux( SurfaceLiquidCell cL, SurfaceLiquidCell cR, float dryFracL,
													 float dryFracR, float evapRateL, float evapRateR,
													 engine::physics::thermo::LiquidSpeciesGpu spL,
													 engine::physics::thermo::LiquidSpeciesGpu spR,
													 SurfaceLiquidSimParams p ) {
	using namespace slf_detail;
	CoffeeRingFaceFlux out{ 0.0f, 0.0f };
	if ( ( p.featureFlags & kSlfFeatureCoffeeRing ) == 0u || p.coffeeRingOutflowGain <= 0.0f ) {
		return out;
	}
	if ( cL.hFilmM <= kSlfMinActiveDepthM || cR.hFilmM <= kSlfMinActiveDepthM ) {
		return out;
	}
	const float evapAvg = 0.5f * ( evapRateL + evapRateR );
	if ( evapAvg <= 0.0f ) {
		return out;
	}

	// Deegan radial capillary replenishment: flows from thicker/interior wet cells toward
	// thinner/pinned-rim wet cells during evaporation without spilling across dry boundaries.
	const float hMin = sMin( cL.hFilmM, cR.hFilmM );
	const float hAvg = 0.5f * ( cL.hFilmM + cR.hFilmM );
	const float driveM = ( cL.hFilmM - cR.hFilmM ) + 0.35f * hMin * ( dryFracR - dryFracL );
	if ( sAbs( driveM ) <= 1.0e-10f ) {
		return out;
	}

	const bool donorIsLeft = ( driveM > 0.0f );
	const SurfaceLiquidCell donor = donorIsLeft ? cL : cR;
	const engine::physics::thermo::LiquidSpeciesGpu spDonor = donorIsLeft ? spL : spR;
	if ( spDonor.coffeeRingAffinity01 <= 0.0f ) {
		return out;
	}

	const float evapActivity = sClamp( ( evapAvg * p.dtS ) / sMax( hAvg * 0.05f, 1.0e-6f ), 0.0f, 1.0f );
	const float rawVol = p.coffeeRingOutflowGain * spDonor.coffeeRingAffinity01 * driveM * evapActivity;
	const float maxVol = 0.20f * donor.hFilmM;
	const float vol = sClamp( rawVol, -maxVol, maxVol );

	const float donorTotal = sMax( donor.hFilmM + donor.hSubM, 1.0e-9f );
	const float cDonor = donor.soluteMassM / donorTotal;
	const float rawSol = cDonor * vol;
	const float maxSol = 0.20f * donor.soluteMassM;
	out.volM = vol;
	out.soluteM = sClamp( rawSol, -maxSol, maxSol );
	return out;
}

// Single-source-of-truth Pass 3 drying, precipitation, aging, crust & acid-etch update.
inline SurfaceLiquidCell
evalSurfaceLiquidDryAgeCell( SurfaceLiquidCell c, SurfaceCellGeometry g, SurfaceCellForcing f,
							 engine::physics::thermo::LiquidSpeciesGpu sp0, bool hasPrimary,
							 float stainWashoutSolubility01, PorousSubstrateDesc sub, float dryNeighborFrac,
							 float coffeeFilmDeltaM, float coffeeSoluteDeltaM, float coffeeAgeMomIn,
							 float coffeeVolIn, float coffeeVolOut, uint32_t incomingSpeciesPack,
							 SurfaceLiquidSimParams p ) {
	using namespace slf_detail;
	using namespace engine::physics::thermo;

	SurfaceLiquidCell out = c;
	const float oldStain = cellStainDeposit( c );
	const float oldCrust = cellCrustProgress( c );
	const float oldEtch = cellAcidEtch01( c );

	const float hFilmMid = sMax( 0.0f, c.hFilmM + coffeeFilmDeltaM );
	const float solMid = sMax( 0.0f, c.soluteMassM + coffeeSoluteDeltaM );
	const float remainMass = sMax( 0.0f, ( c.hFilmM - coffeeVolOut ) + c.hSubM );
	const float totalMid = hFilmMid + c.hSubM;

	float ageMid = c.ageSec;
	if ( totalMid > 1.0e-10f ) {
		ageMid = ( c.ageSec * remainMass + coffeeAgeMomIn ) / sMax( remainMass + coffeeVolIn, 1.0e-10f );
	}
	uint32_t spPack = c.speciesPack;
	if ( coffeeVolIn > 1.0e-10f ) {
		spPack = mergeSpeciesPack( spPack, remainMass, incomingSpeciesPack, coffeeVolIn );
	}

	if ( !hasPrimary && ( spPack & 0xFFFu ) == kSurfaceLiquidSpeciesNone ) {
		out.hFilmM = 0.0f;
		out.hSubM = 0.0f;
		out.ageSec = 0.0f;
		out.soluteMassM = 0.0f;
		out.speciesPack = packCellSpecies( kSurfaceLiquidSpeciesNone, kSurfaceLiquidSpeciesNone, 0.0f );
		out.velPack = packCellVelocity( 0.0f, 0.0f );
		packCellResidues( out, oldStain, oldCrust, oldEtch );
		return out;
	}

	float hFilmAfter = hFilmMid;
	float hSubAfter = c.hSubM;
	if ( ( p.featureFlags & kSlfFeatureEvapAndAging ) != 0u && hasPrimary ) {
		const float windMag = sSqrt( f.windTanUMps * f.windTanUMps + f.windTanVMps * f.windTanVMps );
		float evapFilmRate = evalSpeciesEvapRateMps( sp0, f.tempC, f.relativeHumidity01, windMag, p );
		if ( ( p.featureFlags & kSlfFeatureCoffeeRing ) != 0u && sp0.coffeeRingAffinity01 > 0.0f ) {
			evapFilmRate *= ( 1.0f + p.coffeeRingEdgeEvapBoost * dryNeighborFrac * sp0.coffeeRingAffinity01 );
		}
		const float dhEvapFilm = sMin( hFilmMid, evapFilmRate * p.dtS );
		hFilmAfter = sMax( 0.0f, hFilmMid - dhEvapFilm );

		const float evapSubRate = evapFilmRate * p.subsurfaceEvapRatio * ( 1.0f - sub.coatingBarrier01 );
		const float dhEvapSub = ( hFilmAfter < 2.0e-5f ) ? sMin( c.hSubM, evapSubRate * p.dtS ) : 0.0f;
		hSubAfter = sMax( 0.0f, c.hSubM - dhEvapSub );
	}

	const float hTotalAfter = hFilmAfter + hSubAfter;

	// Precipitation into dried Kubelka-Munk stain deposit + fiber sorption + slow washout.
	float precipSolM = 0.0f;
	float washStainDelta = 0.0f;
	if ( hasPrimary ) {
		if ( hTotalAfter <= 1.0e-7f ) {
			precipSolM = solMid;
		} else {
			const float cMaxMobile = 3.0f;
			const float overSatM = sMax( 0.0f, solMid - cMaxMobile * hTotalAfter );
			const float availM = sMax( 0.0f, solMid - overSatM );
			const float sorbRate = sp0.stainKRgbSorption.w * sub.sorptionMultiplier * p.sorptionBindingRatePerS;
			const float sorbM = availM * sClamp( sorbRate * p.dtS, 0.0f, 0.5f );
			precipSolM = overSatM + sorbM;

			if ( hFilmAfter > 1.0e-5f && oldStain > 1.0e-5f &&
				 ( sp0.flags & ( kLiquidFlagWashableSoluble | kLiquidFlagSolventDegreaser ) ) != 0u ) {
				const float effWash = sSaturate( stainWashoutSolubility01 );
				const float washFrac = sClamp( effWash * 0.02f * p.dtS, 0.0f, 0.2f );
				washStainDelta = oldStain * washFrac;
			}
		}
	}

	const float scaleOpt = sMax( p.soluteToStainOpticalScale, 1.0f );
	const uint32_t oldStain22 = c.residuePack0 & 0x3FFFFFu;
	const float netStainDelta = precipSolM * scaleOpt - washStainDelta;
	const float stainCand = sClamp( oldStain + netStainDelta, 0.0f, kSlfStainMaxOptical );
	uint32_t stain22 = packUnormN( stainCand / kSlfStainMaxOptical, 22u );
	if ( netStainDelta >= 0.0f ) {
		if ( stain22 < oldStain22 ) {
			stain22 = oldStain22;
		}
		if ( stain22 > oldStain22 ) {
			const float maxStainDelta = solMid * scaleOpt;
			if ( unpackUnormN( stain22, 22u ) * kSlfStainMaxOptical - oldStain > maxStainDelta ) {
				--stain22;
			}
		}
	} else if ( stain22 > oldStain22 ) {
		stain22 = oldStain22;
	}
	const float newStain = unpackUnormN( stain22, 22u ) * kSlfStainMaxOptical;
	const float committedDeltaStain = newStain - oldStain;
	const float solAfter = sMax( 0.0f, solMid - ( committedDeltaStain / scaleOpt ) );

	// Mean residence age advance (d(m*tau)/dt = m - div(u*m*tau)) while liquid or stain/crust exists.
	float ageAfter = ageMid;
	const bool hasPersistentMatter = ( hTotalAfter > 1.0e-9f || newStain > 1.0e-6f || oldCrust > 1.0e-5f );
	if ( ( p.featureFlags & kSlfFeatureEvapAndAging ) != 0u && hasPersistentMatter ) {
		ageAfter = ageMid + p.dtS;
	} else if ( !hasPersistentMatter ) {
		ageAfter = 0.0f;
	}

	// Coagulation, halite efflorescence, and mud/blood desiccation crust evolution.
	float newCrust = oldCrust;
	float newEtch = oldEtch;
	if ( hasPrimary && ( p.featureFlags & kSlfFeatureEvapAndAging ) != 0u ) {
		const float phi = sub.porosity01 * geomPorosityScale( g ) * ( 1.0f - sub.coatingBarrier01 );
		const float hSubCap = phi * sub.maxPenetrationDepthM;
		const float poreSat = ( hSubCap > 1.0e-6f ) ? sSaturate( hSubAfter / hSubCap ) : 0.0f;
		const float wetnessAfter = sSaturate( sSaturate( hFilmAfter / 2.5e-5f ) * 0.85f + poreSat );
		const SpeciesAgeOptics aged =
			evalSpeciesAgeOptics( sp0, ageAfter, f.tempC, f.relativeHumidity01, wetnessAfter );

		const float crackTerm = aged.desiccationCrack01 * ( 0.4f + 0.6f * sub.clayShrinkSwell01 );
		const float targetCrust =
			sSaturate( sMax( aged.gelFrac01, sMax( aged.efflorescenceCover01, crackTerm ) ) );
		if ( targetCrust >= oldCrust ) {
			newCrust = targetCrust;
		} else {
			const float soften = sClamp( p.dtS * 0.05f * sp0.stainSRgbWashout.w * wetnessAfter, 0.0f, 0.25f );
			newCrust = sMix( oldCrust, targetCrust, soften );
		}

		// Cumulative irreversible chemical acid pit-etching.
		if ( ( p.featureFlags & kSlfFeatureAcidEtching ) != 0u &&
			 ( sp0.flags & kLiquidFlagCorrosiveEtch ) != 0u && hTotalAfter > 1.0e-7f &&
			 sub.acidReactivity01 > 0.0f && sp0.corrosiveEtchRatePerHr > 0.0f ) {
			const float fTemp = sExp( 0.06931472f * sClamp( f.tempC - 20.0f, -35.0f, 60.0f ) );
			const float wetFactor = sClamp( hTotalAfter / 1.0e-4f, 0.15f, 1.0f );
			const float dEtch = ( sp0.corrosiveEtchRatePerHr * ( 1.0f / 3600.0f ) ) * fTemp *
								sub.acidReactivity01 * wetFactor * p.dtS;
			const float maxEtch01 = sSaturate( sMax( 0.0f, p.maxAcidEtchDepthMm ) * ( 1.0f / 5.0f ) );
			newEtch = sMin( sSaturate( oldEtch + dEtch ), maxEtch01 );
		}
	}

	if ( hTotalAfter <= 1.0e-9f && newStain <= 1.0e-6f && newCrust <= 1.0e-5f && solAfter <= 1.0e-12f ) {
		spPack = packCellSpecies( kSurfaceLiquidSpeciesNone, kSurfaceLiquidSpeciesNone, 0.0f );
		ageAfter = 0.0f;
	}

	out.hFilmM = hFilmAfter;
	out.hSubM = hSubAfter;
	out.ageSec = ageAfter;
	out.soluteMassM = solAfter;
	out.speciesPack = spPack;
	if ( hFilmAfter <= kSlfMinActiveDepthM ) {
		out.velPack = packCellVelocity( 0.0f, 0.0f );
	}
	packCellResidues( out, newStain, newCrust, newEtch );
	return out;
}

inline engine::color::optics::OpticsF3
evalSurfaceSpeciesSpecularRgb( engine::physics::thermo::LiquidSpeciesGpu sp,
							   engine::physics::thermo::SpeciesAgeOptics agedSp, float hFilmM, float cosV,
							   float nUnder, float kUnder, uint32_t featureFlags ) {
	using namespace slf_detail;
	using namespace engine::color::optics;
	using namespace engine::physics::thermo;
	if ( hFilmM <= 1.0e-8f ) {
		return OpticsF3{ 0.0f, 0.0f, 0.0f };
	}
	const bool isIridescent = ( ( featureFlags & kSlfFeatureAiryIridescence ) != 0u ) &&
							  ( ( sp.flags & kLiquidFlagThinFilmIridescent ) != 0u );
	if ( isIridescent ) {
		const float maxNm = sp.thinFilmMaxNm > 10.0f ? sp.thinFilmMaxNm : 1200.0f;
		const float dNm = sClamp( hFilmM * 1.0e9f, 5.0f, maxNm );
		return evalAiryThinFilmRgb( cosV, dNm, 1.0f, agedSp.effectiveIor, nUnder, kUnder );
	}
	const float fSpec = fresnelDielectricScalar( cosV, 1.0f, agedSp.effectiveIor );
	return OpticsF3{ fSpec, fSpec, fSpec };
}

inline float evalSurfaceSpeciesFrictionFactor( engine::physics::thermo::LiquidSpeciesGpu sp,
											   engine::physics::thermo::SpeciesAgeOptics agedSp,
											   float filmCover, float filmMm, float poreSat,
											   float dryCrustCover ) {
	using namespace slf_detail;
	using namespace engine::physics::thermo;
	if ( ( sp.flags & kLiquidFlagHydrophobicOil ) != 0u && ( sp.flags & kLiquidFlagCoagulates ) == 0u ) {
		// Stribeck boundary -> mixed -> hydrodynamic oil lubrication:
		// continuous asperity-covering film (filmCover -> 1 at 25 um) enters wet-slip, while
		// thicker hydrodynamic slicks reach full slip and dry/thin oil residues keep boundary slip.
		const float oilFactor = sClamp( 0.70f * filmCover + filmMm * 2.0f + poreSat * 0.5f, 0.25f, 1.0f );
		return ( 1.0f - 0.65f * oilFactor );
	}
	if ( ( sp.flags & kLiquidFlagCoagulates ) != 0u && ( sp.flags & kLiquidFlagHydrophobicOil ) != 0u ) {
		return 1.28f; // Sticky pine resin sap
	}
	if ( ( sp.flags & kLiquidFlagHemoglobinAging ) != 0u ) {
		if ( agedSp.gelFrac01 >= 0.85f && filmMm < 0.15f ) {
			return 1.16f;
		}
		return ( 0.45f + 0.60f * agedSp.gelFrac01 ) / ( 1.0f + 0.35f * filmMm );
	}
	if ( ( sp.flags & kLiquidFlagDesiccationCracks ) != 0u && filmMm > 0.05f ) {
		return 0.48f; // Slippery mud / ash slurry
	}
	if ( dryCrustCover > 0.45f && filmMm < 0.10f ) {
		return 1.15f; // Rough dried salt / mud crust
	}
	if ( filmMm > 0.01f ) {
		return 1.0f / ( 1.0f + 0.35f * filmMm );
	}
	if ( poreSat > 0.05f ) {
		return ( 1.0f - 0.15f * poreSat );
	}
	return 1.0f;
}

// Evaluates per-cell spectral optical & friction material state using SpectralOptics.h.
// Pass viewCosThetaOverride > 0 for per-fragment/per-sample N.V evaluation; <= 0 falls back to
// p.resolveViewCosTheta for headless/offline evaluation.
inline SurfaceLiquidOpticalState
evalSurfaceLiquidOpticalCell( SurfaceLiquidCell c, SurfaceCellGeometry g, SurfaceCellForcing f,
							  engine::physics::thermo::LiquidSpeciesGpu sp0,
							  engine::physics::thermo::LiquidSpeciesGpu sp1, bool hasPrimary, bool hasSecondary,
							  PorousSubstrateDesc sub, float meniscusSlopeU, float meniscusSlopeV,
							  SurfaceLiquidSimParams p, float viewCosThetaOverride = -1.0f ) {
	using namespace slf_detail;
	using namespace engine::color::optics;
	using namespace engine::physics::thermo;

	const SlfF3 dryAlbedo = geomDryAlbedo( g );
	const float etch01 = cellAcidEtch01( c );
	const float stainLoad = cellStainDeposit( c );
	const float crust01 = cellCrustProgress( c );
	const float baseRoughEtched = sClamp( sub.baseRoughness01 + 0.45f * etch01, 0.02f, 0.99f );

	SurfaceLiquidOpticalState out;
	out.albedoR = dryAlbedo.x;
	out.albedoG = dryAlbedo.y;
	out.albedoB = dryAlbedo.z;
	out.clearcoatWeight01 = 0.0f;
	out.iridescenceSpecR = 0.0f;
	out.iridescenceSpecG = 0.0f;
	out.iridescenceSpecB = 0.0f;
	out.roughness01 = baseRoughEtched;
	out.effectiveIor = sub.solidIor;
	out.meniscusSlopeU = meniscusSlopeU;
	out.meniscusSlopeV = meniscusSlopeV;
	out.frictionMultiplier = 1.0f + 0.14f * etch01;

	const float hTotal = c.hFilmM + c.hSubM;
	if ( !hasPrimary || ( hTotal <= 1.0e-9f && stainLoad <= 1.0e-6f && crust01 <= 1.0e-5f ) ) {
		return out;
	}

	const float phi = sub.porosity01 * geomPorosityScale( g ) * ( 1.0f - sub.coatingBarrier01 );
	const float hSubCap = phi * sub.maxPenetrationDepthM;
	const float poreSat = ( hSubCap > 1.0e-6f ) ? sSaturate( c.hSubM / hSubCap ) : 0.0f;
	const float filmCover = sSaturate( c.hFilmM / 2.5e-5f );
	const float wetness01 = sSaturate( filmCover * 0.85f + poreSat );

	const SpeciesAgeOptics aged0 =
		evalSpeciesAgeOptics( sp0, c.ageSec, f.tempC, f.relativeHumidity01, wetness01 );
	SpeciesAgeOptics aged = aged0;
	SpeciesAgeOptics aged1 = aged0;
	const float mixFrac = hasSecondary ? cellSecondaryFrac( c ) : 0.0f;
	const bool blendSecondary = ( hasSecondary && mixFrac > 0.004f );
	if ( blendSecondary ) {
		aged1 = evalSpeciesAgeOptics( sp1, c.ageSec, f.tempC, f.relativeHumidity01, wetness01 );
		aged.sigmaAMPerM = optics_detail::oMix3( aged0.sigmaAMPerM, aged1.sigmaAMPerM, mixFrac );
		aged.stainK = optics_detail::oMix3( aged0.stainK, aged1.stainK, mixFrac );
		aged.stainS = optics_detail::oMix3( aged0.stainS, aged1.stainS, mixFrac );
		aged.crustTintRgb = optics_detail::oMix3( aged0.crustTintRgb, aged1.crustTintRgb, mixFrac );
		aged.gelFrac01 = sMix( aged0.gelFrac01, aged1.gelFrac01, mixFrac );
		aged.oxidationFrac01 = sMix( aged0.oxidationFrac01, aged1.oxidationFrac01, mixFrac );
		aged.crustRoughness = sMix( aged0.crustRoughness, aged1.crustRoughness, mixFrac );
		aged.effectiveIor = sMix( aged0.effectiveIor, aged1.effectiveIor, mixFrac );
		aged.efflorescenceCover01 = sMix( aged0.efflorescenceCover01, aged1.efflorescenceCover01, mixFrac );
		aged.desiccationCrack01 = sMix( aged0.desiccationCrack01, aged1.desiccationCrack01, mixFrac );
	}

	// 1. Kubelka-Munk adsorbed/dried stain + Lekner-Dorf porous wet darkening & oil index matching.
	const float mobileOptical = c.soluteMassM * p.soluteToStainOpticalScale;
	const float effectiveStainC = stainLoad + mobileOptical * 0.45f;
	SlfF3 stainedDry = dryAlbedo;
	if ( effectiveStainC > 1.0e-6f ) {
		const SlfF3 kSub = kubelkaMunkFromAlbedo( dryAlbedo );
		const SlfF3 kMix = SlfF3{
			kSub.x + effectiveStainC * sMax( aged.stainK.x, 0.0f ),
			kSub.y + effectiveStainC * sMax( aged.stainK.y, 0.0f ),
			kSub.z + effectiveStainC * sMax( aged.stainK.z, 0.0f ),
		};
		const SlfF3 sMixV = SlfF3{
			1.0f + effectiveStainC * sMax( aged.stainS.x, 0.0f ),
			1.0f + effectiveStainC * sMax( aged.stainS.y, 0.0f ),
			1.0f + effectiveStainC * sMax( aged.stainS.z, 0.0f ),
		};
		stainedDry = kubelkaMunkReflectance( kMix, sMixV );
	}
	// Apply Lekner-Dorf wet darkening using substrate solid IOR (captures oil > water index-matching
	// darkening).
	const float wetDarkSat = sMax( poreSat, filmCover * ( phi > 0.01f ? 0.85f : 0.25f ) );
	const float effPorForOptics = ( phi > 0.01f ) ? phi : 0.12f;
	SlfF3 finalAlbedo =
		evalLeknerDorfWetAlbedo( stainedDry, wetDarkSat, effPorForOptics, aged.effectiveIor, sub.solidIor );

	// 2. Two-way Beer-Lambert absorption + turbid back-scatter through free surface liquid film.
	const float rawCosV = ( viewCosThetaOverride > 0.0f ) ? viewCosThetaOverride : p.resolveViewCosTheta;
	const float cosV = sClamp( rawCosV, 0.05f, 1.0f );
	if ( c.hFilmM > 1.0e-8f ) {
		const SlfF3 trans =
			evalTwoWayFilmTransmittance( aged.sigmaAMPerM, c.hFilmM, cosV, cosV, aged.effectiveIor );
		// Chromatic back-scattered body radiance for turbid media (blood, mud, ash), blended across species.
		const float effTurbidity =
			blendSecondary ? sMix( sp0.turbidityScatterM, sp1.turbidityScatterM, mixFrac )
						   : sp0.turbidityScatterM;
		const float turbOptDepth = sClamp( effTurbidity * c.hFilmM, 0.0f, 6.0f );
		const float scatterW = 1.0f - sExp( -turbOptDepth );
		const SlfF3 bodyScatter = SlfF3{
			0.45f * trans.x * sMax( 0.15f, aged.crustTintRgb.x * 2.5f + 0.12f ),
			0.45f * trans.y * sMax( 0.15f, aged.crustTintRgb.y * 2.5f + 0.12f ),
			0.45f * trans.z * sMax( 0.15f, aged.crustTintRgb.z * 2.5f + 0.12f ),
		};
		finalAlbedo = SlfF3{
			sSaturate( finalAlbedo.x * trans.x + scatterW * bodyScatter.x * ( 1.0f - trans.x * 0.5f ) ),
			sSaturate( finalAlbedo.y * trans.y + scatterW * bodyScatter.y * ( 1.0f - trans.y * 0.5f ) ),
			sSaturate( finalAlbedo.z * trans.z + scatterW * bodyScatter.z * ( 1.0f - trans.z * 0.5f ) ),
		};
	}

	// 3. Dried crust / salt efflorescence / oxidized blood scab overlay.
	const float dryCrustCover = sSaturate( crust01 * ( 1.0f - filmCover * 0.75f ) *
										   sSaturate( stainLoad * 1.4f + aged.efflorescenceCover01 ) );
	if ( dryCrustCover > 1.0e-5f ) {
		finalAlbedo = optics_detail::oMix3( finalAlbedo, aged.crustTintRgb, dryCrustCover * 0.85f );
	}

	// 4. Airy thin-film spectral interference & dielectric Fresnel specular blended continuously across
	// carried species weights (eliminating 50% primary-species ownership snaps).
	SlfF3 specRgb = SlfF3{ 0.0f, 0.0f, 0.0f };
	if ( c.hFilmM > 1.0e-8f ) {
		const float kUnder = ( sub.substrateId == kSubstratePaintedMetal ) ? 0.55f : 0.0f;
		const float baseUnder = ( poreSat > 0.05f ) ? sMix( sub.solidIor, 1.333f, poreSat * 0.75f ) : sub.solidIor;
		const float nUnder0 = blendSecondary ? sMix( baseUnder, sp1.ior589, sSaturate( mixFrac * 2.0f ) )
											 : baseUnder;
		const SlfF3 spec0 =
			evalSurfaceSpeciesSpecularRgb( sp0, aged0, c.hFilmM, cosV, nUnder0, kUnder, p.featureFlags );
		if ( blendSecondary ) {
			const float nUnder1 = sMix( baseUnder, sp0.ior589, sSaturate( ( 1.0f - mixFrac ) * 2.0f ) );
			const SlfF3 spec1 =
				evalSurfaceSpeciesSpecularRgb( sp1, aged1, c.hFilmM, cosV, nUnder1, kUnder, p.featureFlags );
			specRgb = optics_detail::oMix3( spec0, spec1, mixFrac );
		} else {
			specRgb = spec0;
		}
	}

	// 5. Clearcoat, roughness & continuous species-blended Stribeck wet-slip friction override.
	const float clearcoat = filmCover * ( 1.0f - 0.85f * sMax( crust01, aged.gelFrac01 ) );
	const float effBaseVisc =
		blendSecondary ? sMix( sp0.baseViscosityPaS, sp1.baseViscosityPaS, mixFrac ) : sp0.baseViscosityPaS;
	const float wetGlossRough = sClamp( 0.03f + 0.04f * sMin( effBaseVisc, 1.5f ), 0.025f, 0.18f );
	float rough = sMix( baseRoughEtched, wetGlossRough, clearcoat );
	rough = sMix( rough, aged.crustRoughness, dryCrustCover );
	rough = sClamp( rough + 0.12f * aged.desiccationCrack01 * ( 0.4f + 0.6f * sub.clayShrinkSwell01 ), 0.02f,
					0.99f );

	float fricMult = 1.0f + 0.14f * etch01;
	const float filmMm = c.hFilmM * 1000.0f;
	const float fric0 = evalSurfaceSpeciesFrictionFactor( sp0, aged0, filmCover, filmMm, poreSat, dryCrustCover );
	if ( blendSecondary ) {
		const float fric1 =
			evalSurfaceSpeciesFrictionFactor( sp1, aged1, filmCover, filmMm, poreSat, dryCrustCover );
		fricMult *= sMix( fric0, fric1, mixFrac );
	} else {
		fricMult *= fric0;
	}

	out.albedoR = sSaturate( finalAlbedo.x );
	out.albedoG = sSaturate( finalAlbedo.y );
	out.albedoB = sSaturate( finalAlbedo.z );
	out.clearcoatWeight01 = sSaturate( clearcoat );
	out.iridescenceSpecR = sSaturate( specRgb.x );
	out.iridescenceSpecG = sSaturate( specRgb.y );
	out.iridescenceSpecB = sSaturate( specRgb.z );
	out.roughness01 = rough;
	out.effectiveIor = aged.effectiveIor;
	out.meniscusSlopeU = meniscusSlopeU;
	out.meniscusSlopeV = meniscusSlopeV;
	out.frictionMultiplier = sClamp( fricMult, 0.05f, 1.50f );
	return out;
}

// Per-sample / per-fragment view-dependent surface liquid optical evaluation computing exact |N . V|
// from the receiver surface normal and camera view vector (falling back to p.resolveViewCosTheta if
// either vector is degenerate).
inline SurfaceLiquidOpticalState evalSurfaceLiquidOpticalCellAtView(
	SurfaceLiquidCell c, SurfaceCellGeometry g, SurfaceCellForcing f,
	engine::physics::thermo::LiquidSpeciesGpu sp0, engine::physics::thermo::LiquidSpeciesGpu sp1,
	bool hasPrimary, bool hasSecondary, PorousSubstrateDesc sub, float meniscusSlopeU, float meniscusSlopeV,
	SurfaceLiquidSimParams p, SlfF3 surfaceNormal, SlfF3 viewDirToCamera ) {
	using namespace slf_detail;
	const float nLen = sSqrt( surfaceNormal.x * surfaceNormal.x + surfaceNormal.y * surfaceNormal.y +
							  surfaceNormal.z * surfaceNormal.z );
	const float vLen = sSqrt( viewDirToCamera.x * viewDirToCamera.x +
							  viewDirToCamera.y * viewDirToCamera.y +
							  viewDirToCamera.z * viewDirToCamera.z );
	float cosV = -1.0f;
	if ( nLen > 1.0e-5f && vLen > 1.0e-5f ) {
		const float ndv = ( surfaceNormal.x * viewDirToCamera.x + surfaceNormal.y * viewDirToCamera.y +
							surfaceNormal.z * viewDirToCamera.z ) /
						  ( nLen * vLen );
		cosV = sClamp( ndv >= 0.0f ? ndv : -ndv, 0.05f, 1.0f );
	}
	return evalSurfaceLiquidOpticalCell( c, g, f, sp0, sp1, hasPrimary, hasSecondary, sub, meniscusSlopeU,
										 meniscusSlopeV, p, cosV );
}

} // namespace frontier
} // namespace fluids
} // namespace physics
} // namespace engine

#undef ORRA_SLF_CONST
#undef ORRA_SLF_THREAD

#endif // ORRA_ENGINE_PHYSICS_FLUIDS_FRONTIER_SURFACE_LIQUID_FIELD_H
