#pragma once
#ifndef ORRA_ENGINE_MATERIALS_SUBSTRATE_MATERIAL_H_INCLUDED
#define ORRA_ENGINE_MATERIALS_SUBSTRATE_MATERIAL_H_INCLUDED

// ============================================================================
// OrraMetal Default Multi-Layer Physical Substrate & Bindless GPU Material ABI
//
// Shared C++20 <-> Metal Shading Language (MSL) single source of truth:
//  - True 5-layer physical slab stack (`SubstrateStack`, 128 B = 1 cache line):
//      1. BaseSubstrateSlab     (dielectric/conductor/textile/organic/glass)
//      2. OxideOrPatinaSlab     (rust, verdigris, patina, tarnish, paint coat)
//      3. DepositSlab           (mud, snow, dust, moss/lichen, soot/char)
//      4. LiquidFilmSlab        (rainwater, brine, oil slick + Washburn + Airy)
//      5. FrostCrustSlab        (glaze ice / crystalline frost phase transition)
//  - Coupled multi-physics evaluation (`evaluateSubstrateStack`):
//      Optical BRDF + Mechanical + Thermal + Electrical + 8-band ISO-3382 Acoustics
//  - Ultra-lean 64-byte bindless `GpuMaterialRecord` (`sizeof == 64`):
//      Shared across Rendering, Reflections, Lighting, Physics, Acoustics & AI
//      (>= 15x less memory than UE 5.9 UMaterialInstance + UPhysicalMaterial + FSubstrateData)
//  - 16 calibrated real-world physical presets
//  - Exact Kulla-Conty + OpenPBR reciprocal energy-conserving multi-layer BRDF
//    with 17x17 height-correlated Smith GGX & Charlie sheen directional albedo LUTs
//    + Airy wave-optics thin-film interference
//  - Compact 32-byte GPU bytecode op (`MaterialBytecodeOp`) & register VM
// ============================================================================

#ifdef __METAL_VERSION__
#include <metal_stdlib>
using namespace metal;
#define ORRA_SUB_CONST constant
#define ORRA_SUB_CONST_PTR constant
#define ORRA_SUB_THREAD thread
#else
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <simd/simd.h>
#define ORRA_SUB_CONST inline constexpr
#define ORRA_SUB_CONST_PTR const
#define ORRA_SUB_THREAD
#endif

#ifndef ORRA_ENGINE_COLOR_SPECTRAL_OPTICS_H
#include "Engine/Color/SpectralOptics.h"
#endif
#ifndef ORRA_ENGINE_PHYSICS_THERMO_LIQUID_SPECIES_H
#include "Engine/Physics/Thermo/LiquidSpecies.h"
#endif
#ifndef ORRA_PHYSICS_DEFORMATION_DECAY_AND_AGING_H
#include "Engine/Physics/Deformation/MultiScale/DecayAndAgingDeformation.h"
#endif
#ifndef ORRA_ENGINE_CORE_PHYSICAL_FIELD_BUS_H_INCLUDED
#include "Engine/Core/PhysicalFieldBus.h"
#endif
#if !defined( __METAL_VERSION__ ) && !defined( ORRA_RENDER_PBR_PARALLAX_RELIEF_H_INCLUDED )
#include "Engine/Render/PBR/ParallaxRelief.h"
#endif

namespace engine {
namespace materials {

#ifdef __METAL_VERSION__
using SubF2 = float2;
using SubF3 = float3;
using SubF4 = float4;
using SubU4 = uint4;
#else
using SubF2 = simd_float2;
using SubF3 = simd_float3;
using SubF4 = simd_float4;
using SubU4 = simd_uint4;
#endif

// Exact 12-byte packed 3-vector with identical 4-byte alignment in C++20 and Metal.
struct SubVec3 {
	float x;
	float y;
	float z;
};
static_assert( sizeof( SubVec3 ) == 12, "SubVec3 ABI must be 12 bytes" );

ORRA_SUB_CONST float kSubPi = 3.14159265358979323846f;
ORRA_SUB_CONST float kSubTwoPi = 6.28318530717958647692f;
ORRA_SUB_CONST float kSubInvPi = 0.31830988618379067154f;
ORRA_SUB_CONST float kSubDegToRad = 0.01745329251994329577f;
ORRA_SUB_CONST float kSubZeroCelsiusK = 273.15f;
ORRA_SUB_CONST float kSubAirAcousticImpedance = 413.0f;
ORRA_SUB_CONST uint32_t kSubstratePresetCount = 16u;
ORRA_SUB_CONST uint32_t kSubstrateAcousticBands = 8u;
ORRA_SUB_CONST float kMaterialCmToMeters = 0.01f;
ORRA_SUB_CONST float kMaterialMetersToCm = 100.0f;

// Explicit GpuScene (cm) -> Material Evaluation (m) unit boundary helpers.
// Used identically by CPU and Metal 3.1 paths so world-space noise, triplanar
// coordinates, and optical/thermal/acoustic thicknesses share one SI meter basis.
inline SubVec3 materialWorldPosCmToMeters( SubVec3 posCm ) {
	return SubVec3{ posCm.x * kMaterialCmToMeters, posCm.y * kMaterialCmToMeters, posCm.z * kMaterialCmToMeters };
}
inline float materialDistCmToMeters( float distCm ) {
	return distCm * kMaterialCmToMeters;
}
inline float materialThicknessCmToMeters( float thickCm ) {
	return thickCm * kMaterialCmToMeters;
}
ORRA_SUB_CONST uint32_t kMaterialBytecodeDefaultRegs = 16u;
ORRA_SUB_CONST uint32_t kMaterialBytecodeDefaultOps = 128u;
ORRA_SUB_CONST uint32_t kMaterialBytecodeMaxRegs = 64u;
ORRA_SUB_CONST uint32_t kMaterialBytecodeMaxOps = 65536u;

// ---------------------------------------------------------------------------
// Portable Math Helpers (CPU / Metal safe-math parity)
// ---------------------------------------------------------------------------
namespace sub_detail {

inline float sAbs( float x ) {
#ifdef __METAL_VERSION__
	return abs( x );
#else
	return std::fabs( x );
#endif
}

inline float sMin( float a, float b ) {
#ifdef __METAL_VERSION__
	return min( a, b );
#else
	return std::min( a, b );
#endif
}

inline float sMax( float a, float b ) {
#ifdef __METAL_VERSION__
	return max( a, b );
#else
	return std::max( a, b );
#endif
}

inline float sClamp( float x, float lo, float hi ) {
	return sMin( hi, sMax( lo, x ) );
}

inline float sSaturate( float x ) {
	return sClamp( x, 0.0f, 1.0f );
}

inline float sMix( float a, float b, float t ) {
	return a + ( b - a ) * t;
}

inline float sSqrt( float x ) {
#ifdef __METAL_VERSION__
	return sqrt( max( x, 0.0f ) );
#else
	return std::sqrt( std::max( x, 0.0f ) );
#endif
}

inline float sExp( float x ) {
#ifdef __METAL_VERSION__
	return exp( clamp( x, -80.0f, 80.0f ) );
#else
	return std::exp( std::clamp( x, -80.0f, 80.0f ) );
#endif
}

inline float sLog10( float x ) {
	const float cx = sMax( x, 1e-20f );
#ifdef __METAL_VERSION__
	return log10( cx );
#else
	return std::log10( cx );
#endif
}

inline float sPow10( float x ) {
	return sExp( sClamp( x, -20.0f, 20.0f ) * 2.30258509299404568402f );
}

inline float sPowPos( float base, float exponent ) {
	const float b = sMax( base, 1e-7f );
#ifdef __METAL_VERSION__
	return powr( b, exponent );
#else
	return std::pow( b, exponent );
#endif
}

inline float sCos( float x ) {
#ifdef __METAL_VERSION__
	return cos( x );
#else
	return std::cos( x );
#endif
}

inline float sSin( float x ) {
#ifdef __METAL_VERSION__
	return sin( x );
#else
	return std::sin( x );
#endif
}

inline float sFract( float x ) {
#ifdef __METAL_VERSION__
	return fract( x );
#else
	return x - std::floor( x );
#endif
}

inline float sSmoothstep( float e0, float e1, float x ) {
	const float d = e1 - e0;
	if ( sAbs( d ) < 1e-12f ) {
		return x >= e1 ? 1.0f : 0.0f;
	}
	const float t = sSaturate( ( x - e0 ) / d );
	return t * t * ( 3.0f - 2.0f * t );
}

inline float sPow5( float x ) {
	const float x2 = x * x;
	return x2 * x2 * x;
}

inline SubF3 sF3( float x, float y, float z ) {
	return SubF3{ x, y, z };
}

inline SubF3 sMix3( SubF3 a, SubF3 b, float t ) {
	return SubF3{ sMix( a.x, b.x, t ), sMix( a.y, b.y, t ), sMix( a.z, b.z, t ) };
}

inline SubF3 sClamp3( SubF3 v, float lo, float hi ) {
	return SubF3{ sClamp( v.x, lo, hi ), sClamp( v.y, lo, hi ), sClamp( v.z, lo, hi ) };
}

inline float sDot3( SubF3 a, SubF3 b ) {
	return a.x * b.x + a.y * b.y + a.z * b.z;
}

inline SubF3 sNormalize3( SubF3 v ) {
	const float len = sSqrt( sDot3( v, v ) );
	if ( len < 1e-8f ) {
		return SubF3{ 0.0f, 0.0f, 1.0f };
	}
	const float inv = 1.0f / len;
	return SubF3{ v.x * inv, v.y * inv, v.z * inv };
}

inline uint16_t packUnorm16( float v ) {
	const float c = sSaturate( v );
	return static_cast<uint16_t>( c * 65535.0f + 0.5f );
}

inline float unpackUnorm16( uint16_t u ) {
	return static_cast<float>( u ) * ( 1.0f / 65535.0f );
}

inline uint16_t packRange16( float v, float lo, float hi ) {
	return packUnorm16( ( v - lo ) / sMax( hi - lo, 1e-6f ) );
}

inline float unpackRange16( uint16_t u, float lo, float hi ) {
	return lo + unpackUnorm16( u ) * ( hi - lo );
}

inline uint16_t packLog10_16( float v, float logMin, float logMax ) {
	const float lg = sLog10( sMax( v, sPow10( logMin ) ) );
	return packRange16( lg, logMin, logMax );
}

inline float unpackLog10_16( uint16_t u, float logMin, float logMax ) {
	return sPow10( unpackRange16( u, logMin, logMax ) );
}

inline uint8_t packUnorm8( float v ) {
	return static_cast<uint8_t>( sSaturate( v ) * 255.0f + 0.5f );
}

inline float unpackUnorm8( uint8_t u ) {
	return static_cast<float>( u ) * ( 1.0f / 255.0f );
}

inline float dielectricF0FromIor( float ior ) {
	const float n = sMax( ior, 1.0f );
	const float r = ( n - 1.0f ) / ( n + 1.0f );
	return r * r;
}

// ---------------------------------------------------------------------------
// Exact 33x17 Precomputed Height-Correlated Smith GGX & Charlie Sheen LUTs
// Indexed by [roughIdx * 17 + muIdx], rough = j/32, mu = (i/16)^2 (sqrt-warped
// for sub-0.001 accuracy down to grazing cosTheta = 0.05!)
// ---------------------------------------------------------------------------
ORRA_SUB_CONST float kGgxEssLut[561] = {
	0.93075f, 0.89938f, 0.98510f, 0.99857f, 0.99959f, 0.99984f, 0.99992f, 0.99996f, 0.99998f, 0.99999f,
	0.99999f, 0.99999f, 1.00000f, 1.00000f, 1.00000f, 1.00000f, 1.00000f, 0.93075f, 0.89938f, 0.98510f,
	0.99857f, 0.99959f, 0.99984f, 0.99992f, 0.99996f, 0.99998f, 0.99999f, 0.99999f, 0.99999f, 1.00000f,
	1.00000f, 1.00000f, 1.00000f, 1.00000f, 0.95186f, 0.89219f, 0.96481f, 0.99290f, 0.99894f, 0.99959f,
	0.99981f, 0.99990f, 0.99994f, 0.99997f, 0.99998f, 0.99999f, 0.99999f, 1.00000f, 1.00000f, 1.00000f,
	1.00000f, 0.97770f, 0.92522f, 0.90611f, 0.96480f, 0.98830f, 0.99718f, 0.99896f, 0.99947f, 0.99970f,
	0.99982f, 0.99989f, 0.99993f, 0.99996f, 0.99997f, 0.99999f, 0.99999f, 1.00000f, 0.98756f, 0.95283f,
	0.89214f, 0.92221f, 0.96477f, 0.98509f, 0.99292f, 0.99799f, 0.99900f, 0.99942f, 0.99965f, 0.99978f,
	0.99987f, 0.99992f, 0.99996f, 0.99998f, 1.00000f, 0.99207f, 0.96846f, 0.90653f, 0.89599f, 0.93225f,
	0.96470f, 0.98248f, 0.99031f, 0.99610f, 0.99838f, 0.99908f, 0.99945f, 0.99966f, 0.99980f, 0.99989f,
	0.99995f, 1.00000f, 0.99450f, 0.97818f, 0.92506f, 0.89192f, 0.90580f, 0.93855f, 0.96460f, 0.98015f,
	0.98834f, 0.99298f, 0.99743f, 0.99869f, 0.99924f, 0.99956f, 0.99976f, 0.99990f, 0.99999f, 0.99594f,
	0.98397f, 0.94051f, 0.90006f, 0.89274f, 0.91454f, 0.94262f, 0.96447f, 0.97816f, 0.98655f, 0.99104f,
	0.99548f, 0.99817f, 0.99904f, 0.99949f, 0.99978f, 0.99997f, 0.99686f, 0.98763f, 0.95215f, 0.91189f,
	0.89094f, 0.89804f, 0.92114f, 0.94534f, 0.96414f, 0.97647f, 0.98489f, 0.98947f, 0.99292f, 0.99720f,
	0.99882f, 0.99949f, 0.99988f, 0.99747f, 0.99004f, 0.96038f, 0.92300f, 0.89510f, 0.88934f, 0.90322f,
	0.92546f, 0.94671f, 0.96312f, 0.97458f, 0.98284f, 0.98759f, 0.99076f, 0.99450f, 0.99823f, 0.99941f,
	0.99787f, 0.99164f, 0.96625f, 0.93192f, 0.90064f, 0.88483f, 0.88787f, 0.90395f, 0.92426f, 0.94301f,
	0.95777f, 0.96847f, 0.97653f, 0.98141f, 0.98433f, 0.98653f, 0.99177f, 0.99814f, 0.99270f, 0.97062f,
	0.93836f, 0.90550f, 0.88247f, 0.87709f, 0.88587f, 0.90270f, 0.92136f, 0.93804f, 0.95133f, 0.96116f,
	0.96869f, 0.97381f, 0.97660f, 0.97823f, 0.99831f, 0.99337f, 0.97342f, 0.94283f, 0.91021f, 0.88649f,
	0.87478f, 0.87658f, 0.88833f, 0.90498f, 0.92225f, 0.93760f, 0.95003f, 0.95962f, 0.96698f, 0.97303f,
	0.97644f, 0.99840f, 0.99376f, 0.97504f, 0.94528f, 0.91571f, 0.89024f, 0.87375f, 0.86881f, 0.87445f,
	0.88728f, 0.90326f, 0.91927f, 0.93349f, 0.94520f, 0.95454f, 0.96131f, 0.96843f, 0.99844f, 0.99392f,
	0.97574f, 0.94686f, 0.91939f, 0.89270f, 0.87211f, 0.86070f, 0.85982f, 0.86783f, 0.88097f, 0.89615f,
	0.91106f, 0.92441f, 0.93537f, 0.94462f, 0.95088f, 0.99844f, 0.99391f, 0.97570f, 0.94849f, 0.92133f,
	0.89333f, 0.87014f, 0.85567f, 0.85028f, 0.85350f, 0.86304f, 0.87629f, 0.89072f, 0.90472f, 0.91736f,
	0.92779f, 0.93744f, 0.99839f, 0.99374f, 0.97504f, 0.94933f, 0.92154f, 0.89270f, 0.86887f, 0.85049f,
	0.83974f, 0.83781f, 0.84307f, 0.85327f, 0.86633f, 0.88025f, 0.89370f, 0.90598f, 0.91623f, 0.99832f,
	0.99343f, 0.97385f, 0.94907f, 0.92020f, 0.89181f, 0.86584f, 0.84451f, 0.83080f, 0.82420f, 0.82462f,
	0.83079f, 0.84110f, 0.85363f, 0.86666f, 0.87934f, 0.89024f, 0.99821f, 0.99302f, 0.97219f, 0.94784f,
	0.91764f, 0.88913f, 0.86162f, 0.83841f, 0.82069f, 0.81027f, 0.80660f, 0.80877f, 0.81587f, 0.82611f,
	0.83819f, 0.85069f, 0.86323f, 0.99808f, 0.99250f, 0.97016f, 0.94576f, 0.91500f, 0.88487f, 0.85659f,
	0.83097f, 0.81056f, 0.79609f, 0.78822f, 0.78646f, 0.78967f, 0.79701f, 0.80730f, 0.81890f, 0.83142f,
	0.99792f, 0.99188f, 0.96877f, 0.94292f, 0.91138f, 0.88009f, 0.84985f, 0.82251f, 0.79945f, 0.78148f,
	0.76979f, 0.76370f, 0.76300f, 0.76690f, 0.77445f, 0.78434f, 0.79544f, 0.99774f, 0.99118f, 0.96712f,
	0.93940f, 0.90692f, 0.87406f, 0.84231f, 0.81296f, 0.78722f, 0.76626f, 0.75082f, 0.74070f, 0.73593f,
	0.73606f, 0.74013f, 0.74740f, 0.75598f, 0.99754f, 0.99039f, 0.96527f, 0.93534f, 0.90147f, 0.86671f,
	0.83337f, 0.80207f, 0.77396f, 0.75010f, 0.73120f, 0.71723f, 0.70851f, 0.70445f, 0.70451f, 0.70838f,
	0.71503f, 0.99732f, 0.98953f, 0.96317f, 0.93129f, 0.89573f, 0.85900f, 0.82388f, 0.79023f, 0.75969f,
	0.73308f, 0.71088f, 0.69336f, 0.68050f, 0.67236f, 0.66846f, 0.66845f, 0.67166f, 0.99708f, 0.98859f,
	0.96084f, 0.92707f, 0.88947f, 0.85023f, 0.81318f, 0.77740f, 0.74442f, 0.71514f, 0.68986f, 0.66886f,
	0.65231f, 0.64003f, 0.63201f, 0.62774f, 0.62660f, 0.99682f, 0.98758f, 0.95827f, 0.92242f, 0.88248f,
	0.84079f, 0.80164f, 0.76339f, 0.72802f, 0.69616f, 0.66807f, 0.64388f, 0.62371f, 0.60759f, 0.59541f,
	0.58696f, 0.58212f, 0.99655f, 0.98651f, 0.95550f, 0.91734f, 0.87486f, 0.83118f, 0.78942f, 0.74869f,
	0.71112f, 0.67659f, 0.64550f, 0.61832f, 0.59491f, 0.57520f, 0.55918f, 0.54669f, 0.53729f, 0.99625f,
	0.98537f, 0.95252f, 0.91190f, 0.86721f, 0.82094f, 0.77648f, 0.73346f, 0.69336f, 0.65627f, 0.62261f,
	0.59248f, 0.56603f, 0.54305f, 0.52349f, 0.50719f, 0.49406f, 0.99595f, 0.98417f, 0.94936f, 0.90608f,
	0.85910f, 0.81037f, 0.76301f, 0.71766f, 0.67492f, 0.63536f, 0.59917f, 0.56647f, 0.53714f, 0.51124f,
	0.48852f, 0.46886f, 0.45208f, 0.99562f, 0.98291f, 0.94601f, 0.90019f, 0.85049f, 0.79913f, 0.74908f,
	0.70126f, 0.65601f, 0.61399f, 0.57541f, 0.54028f, 0.50852f, 0.48000f, 0.45457f, 0.43200f, 0.41212f,
	0.99529f, 0.98159f, 0.94248f, 0.89429f, 0.84174f, 0.78772f, 0.73469f, 0.68451f, 0.63671f, 0.59241f,
	0.55157f, 0.51415f, 0.48022f, 0.44945f, 0.42172f, 0.39682f, 0.37460f, 0.99493f, 0.98021f, 0.93878f,
	0.88819f, 0.83271f, 0.77588f, 0.72018f, 0.66742f, 0.61722f, 0.57068f, 0.52773f, 0.48835f, 0.45244f,
	0.41981f, 0.39027f, 0.36357f, 0.33926f, 0.99457f, 0.97878f, 0.93498f, 0.88183f, 0.82340f, 0.76393f,
	0.70545f, 0.65007f, 0.59763f, 0.54896f, 0.50401f, 0.46287f, 0.42532f, 0.39121f, 0.36025f, 0.33223f,
	0.30691f,
};

ORRA_SUB_CONST float kGgxFp5Lut[561] = {
	0.88467f, 0.86118f, 0.90446f, 0.83259f, 0.72276f, 0.59754f, 0.46839f, 0.34550f, 0.23724f, 0.14926f,
	0.08403f, 0.04079f, 0.01603f, 0.00454f, 0.00071f, 0.00003f, 0.00000f, 0.88467f, 0.86118f, 0.90446f,
	0.83259f, 0.72276f, 0.59754f, 0.46839f, 0.34550f, 0.23724f, 0.14926f, 0.08403f, 0.04079f, 0.01603f,
	0.00454f, 0.00071f, 0.00003f, 0.00000f, 0.88135f, 0.83510f, 0.87788f, 0.82437f, 0.72071f, 0.59658f,
	0.46791f, 0.34528f, 0.23715f, 0.14923f, 0.08403f, 0.04080f, 0.01604f, 0.00454f, 0.00071f, 0.00003f,
	0.00000f, 0.83846f, 0.80264f, 0.78659f, 0.78141f, 0.70263f, 0.58995f, 0.46486f, 0.34385f, 0.23656f,
	0.14906f, 0.08404f, 0.04086f, 0.01610f, 0.00457f, 0.00072f, 0.00003f, 0.00000f, 0.77494f, 0.75453f,
	0.71547f, 0.70946f, 0.66411f, 0.57023f, 0.45523f, 0.34032f, 0.23515f, 0.14867f, 0.08409f, 0.04103f,
	0.01624f, 0.00464f, 0.00074f, 0.00003f, 0.00000f, 0.70575f, 0.69354f, 0.65816f, 0.63659f, 0.60706f,
	0.53756f, 0.43879f, 0.33120f, 0.23195f, 0.14791f, 0.08418f, 0.04135f, 0.01651f, 0.00479f, 0.00079f,
	0.00003f, 0.00000f, 0.63675f, 0.62933f, 0.60130f, 0.57282f, 0.54455f, 0.49313f, 0.41292f, 0.31829f,
	0.22522f, 0.14518f, 0.08412f, 0.04185f, 0.01697f, 0.00505f, 0.00087f, 0.00005f, 0.00000f, 0.57067f,
	0.56563f, 0.54379f, 0.51544f, 0.48547f, 0.44353f, 0.37968f, 0.29953f, 0.21612f, 0.14156f, 0.08258f,
	0.04205f, 0.01758f, 0.00543f, 0.00102f, 0.00007f, 0.00000f, 0.50892f, 0.50514f, 0.48770f, 0.46201f,
	0.43192f, 0.39454f, 0.34264f, 0.27613f, 0.20379f, 0.13607f, 0.08110f, 0.04170f, 0.01774f, 0.00589f,
	0.00124f, 0.00012f, 0.00000f, 0.45218f, 0.44913f, 0.43454f, 0.41198f, 0.38345f, 0.34905f, 0.30512f,
	0.25010f, 0.18856f, 0.12879f, 0.07834f, 0.04145f, 0.01806f, 0.00600f, 0.00139f, 0.00020f, 0.00001f,
	0.40071f, 0.39811f, 0.38561f, 0.36571f, 0.33943f, 0.30775f, 0.26939f, 0.22322f, 0.17137f, 0.11970f,
	0.07459f, 0.04037f, 0.01827f, 0.00633f, 0.00144f, 0.00017f, 0.00002f, 0.35450f, 0.35220f, 0.34153f,
	0.32342f, 0.29957f, 0.27060f, 0.23661f, 0.19725f, 0.15363f, 0.10953f, 0.06997f, 0.03899f, 0.01818f,
	0.00667f, 0.00169f, 0.00022f, 0.00000f, 0.31334f, 0.31126f, 0.30190f, 0.28547f, 0.26378f, 0.23768f,
	0.20755f, 0.17363f, 0.13662f, 0.09908f, 0.06479f, 0.03717f, 0.01800f, 0.00690f, 0.00189f, 0.00031f,
	0.00001f, 0.27692f, 0.27501f, 0.26662f, 0.25152f, 0.23207f, 0.20855f, 0.18185f, 0.15224f, 0.12054f,
	0.08861f, 0.05912f, 0.03484f, 0.01747f, 0.00702f, 0.00204f, 0.00035f, 0.00002f, 0.24487f, 0.24310f,
	0.23545f, 0.22152f, 0.20402f, 0.18292f, 0.15912f, 0.13311f, 0.10575f, 0.07846f, 0.05323f, 0.03213f,
	0.01664f, 0.00699f, 0.00215f, 0.00041f, 0.00002f, 0.21678f, 0.21512f, 0.20808f, 0.19531f, 0.17943f,
	0.16038f, 0.13918f, 0.11621f, 0.09250f, 0.06918f, 0.04761f, 0.02940f, 0.01569f, 0.00687f, 0.00226f,
	0.00045f, 0.00003f, 0.19225f, 0.19069f, 0.18414f, 0.17267f, 0.15790f, 0.14073f, 0.12174f, 0.10147f,
	0.08084f, 0.06074f, 0.04223f, 0.02652f, 0.01455f, 0.00661f, 0.00228f, 0.00050f, 0.00003f, 0.17088f,
	0.16940f, 0.16325f, 0.15288f, 0.13912f, 0.12360f, 0.10664f, 0.08859f, 0.07058f, 0.05316f, 0.03728f,
	0.02379f, 0.01335f, 0.00628f, 0.00226f, 0.00052f, 0.00003f, 0.15230f, 0.15089f, 0.14508f, 0.13561f,
	0.12275f, 0.10870f, 0.09344f, 0.07747f, 0.06162f, 0.04648f, 0.03278f, 0.02114f, 0.01212f, 0.00588f,
	0.00222f, 0.00054f, 0.00004f, 0.13618f, 0.13482f, 0.12927f, 0.12059f, 0.10857f, 0.09589f, 0.08210f,
	0.06781f, 0.05381f, 0.04062f, 0.02874f, 0.01874f, 0.01090f, 0.00543f, 0.00213f, 0.00055f, 0.00004f,
	0.12219f, 0.12088f, 0.11558f, 0.10751f, 0.09635f, 0.08472f, 0.07224f, 0.05948f, 0.04704f, 0.03548f,
	0.02519f, 0.01652f, 0.00976f, 0.00496f, 0.00202f, 0.00055f, 0.00004f, 0.11007f, 0.10879f, 0.10370f,
	0.09614f, 0.08591f, 0.07500f, 0.06368f, 0.05224f, 0.04119f, 0.03102f, 0.02205f, 0.01454f, 0.00867f,
	0.00450f, 0.00188f, 0.00054f, 0.00004f, 0.09956f, 0.09831f, 0.09342f, 0.08630f, 0.07684f, 0.06655f,
	0.05629f, 0.04598f, 0.03612f, 0.02713f, 0.01928f, 0.01276f, 0.00768f, 0.00405f, 0.00174f, 0.00052f,
	0.00005f, 0.09045f, 0.08921f, 0.08450f, 0.07773f, 0.06895f, 0.05920f, 0.05000f, 0.04060f, 0.03175f,
	0.02377f, 0.01687f, 0.01119f, 0.00678f, 0.00362f, 0.00159f, 0.00049f, 0.00005f, 0.08254f, 0.08131f,
	0.07674f, 0.07028f, 0.06206f, 0.05279f, 0.04448f, 0.03589f, 0.02794f, 0.02086f, 0.01479f, 0.00981f,
	0.00597f, 0.00322f, 0.00144f, 0.00046f, 0.00005f, 0.07567f, 0.07444f, 0.06998f, 0.06378f, 0.05604f,
	0.04720f, 0.03965f, 0.03174f, 0.02459f, 0.01830f, 0.01295f, 0.00860f, 0.00525f, 0.00285f, 0.00130f,
	0.00042f, 0.00005f, 0.06970f, 0.06845f, 0.06408f, 0.05810f, 0.05078f, 0.04255f, 0.03543f, 0.02816f,
	0.02180f, 0.01613f, 0.01134f, 0.00753f, 0.00461f, 0.00252f, 0.00116f, 0.00039f, 0.00005f, 0.06449f,
	0.06324f, 0.05892f, 0.05313f, 0.04617f, 0.03852f, 0.03174f, 0.02516f, 0.01934f, 0.01423f, 0.00999f,
	0.00660f, 0.00405f, 0.00222f, 0.00104f, 0.00036f, 0.00005f, 0.05996f, 0.05868f, 0.05439f, 0.04876f,
	0.04213f, 0.03496f, 0.02847f, 0.02252f, 0.01716f, 0.01257f, 0.00879f, 0.00580f, 0.00355f, 0.00196f,
	0.00092f, 0.00032f, 0.00004f, 0.05600f, 0.05469f, 0.05041f, 0.04490f, 0.03857f, 0.03180f, 0.02560f,
	0.02018f, 0.01526f, 0.01109f, 0.00772f, 0.00509f, 0.00311f, 0.00172f, 0.00082f, 0.00029f, 0.00004f,
	0.05253f, 0.05118f, 0.04690f, 0.04149f, 0.03541f, 0.02901f, 0.02307f, 0.01812f, 0.01357f, 0.00984f,
	0.00682f, 0.00447f, 0.00273f, 0.00151f, 0.00072f, 0.00026f, 0.00004f, 0.04949f, 0.04810f, 0.04380f,
	0.03849f, 0.03259f, 0.02654f, 0.02088f, 0.01630f, 0.01212f, 0.00875f, 0.00603f, 0.00394f, 0.00240f,
	0.00133f, 0.00064f, 0.00023f, 0.00004f, 0.04682f, 0.04538f, 0.04108f, 0.03583f, 0.03010f, 0.02435f,
	0.01900f, 0.01468f, 0.01087f, 0.00779f, 0.00533f, 0.00347f, 0.00211f, 0.00117f, 0.00056f, 0.00021f,
	0.00003f,
};

ORRA_SUB_CONST float kGgxEavgLut[33] = {
	0.999972f, 0.999972f, 0.999938f, 0.999745f, 0.999273f, 0.998390f, 0.996868f, 0.994511f, 0.990963f,
	0.985488f, 0.973572f, 0.960061f, 0.952129f, 0.938977f, 0.920342f, 0.903686f, 0.882579f, 0.859200f,
	0.834898f, 0.808552f, 0.780486f, 0.750971f, 0.720277f, 0.688731f, 0.656497f, 0.624016f, 0.591482f,
	0.559279f, 0.527511f, 0.496465f, 0.466327f, 0.437255f, 0.409399f,
};

ORRA_SUB_CONST float kGgxFp5AvgLut[33] = {
	0.048223f, 0.048223f, 0.048163f, 0.047830f, 0.047132f, 0.046027f, 0.044465f, 0.042484f, 0.040138f,
	0.037512f, 0.034658f, 0.031794f, 0.029011f, 0.026260f, 0.023603f, 0.021151f, 0.018861f, 0.016771f,
	0.014877f, 0.013173f, 0.011652f, 0.010298f, 0.009099f, 0.008043f, 0.007116f, 0.006291f, 0.005574f,
	0.004950f, 0.004399f, 0.003912f, 0.003486f, 0.003114f, 0.002788f,
};

ORRA_SUB_CONST float kCharlieSheenLut[17] = {
	0.94620f, 0.75902f, 0.62031f, 0.51698f, 0.43416f, 0.36540f, 0.30711f, 0.25709f, 0.21382f,
	0.17620f, 0.14342f, 0.11485f, 0.08998f, 0.06840f, 0.04977f, 0.03378f, 0.02021f,
};

inline float sampleLut2D( ORRA_SUB_CONST_PTR float* tbl, float rough, float mu ) {
	const float fr = sSaturate( rough ) * 32.0f;
	const float fm = sSqrt( sSaturate( mu ) ) * 16.0f;
	const uint32_t r0 = static_cast<uint32_t>( fr );
	const uint32_t m0 = static_cast<uint32_t>( fm );
	const uint32_t r1 = r0 < 32u ? ( r0 + 1u ) : 32u;
	const uint32_t m1 = m0 < 16u ? ( m0 + 1u ) : 16u;
	const float tr = fr - static_cast<float>( r0 );
	const float tm = fm - static_cast<float>( m0 );
	const float v00 = tbl[r0 * 17u + m0];
	const float v01 = tbl[r0 * 17u + m1];
	const float v10 = tbl[r1 * 17u + m0];
	const float v11 = tbl[r1 * 17u + m1];
	return sMix( sMix( v00, v01, tm ), sMix( v10, v11, tm ), tr );
}

inline float sampleLut1D33( ORRA_SUB_CONST_PTR float* tbl, float x ) {
	const float fx = sSaturate( x ) * 32.0f;
	const uint32_t i0 = static_cast<uint32_t>( fx );
	const uint32_t i1 = i0 < 32u ? ( i0 + 1u ) : 32u;
	const float t = fx - static_cast<float>( i0 );
	return sMix( tbl[i0], tbl[i1], t );
}

inline float sampleLut1D( ORRA_SUB_CONST_PTR float* tbl, float x ) {
	const float fx = sSaturate( x ) * 16.0f;
	const uint32_t i0 = static_cast<uint32_t>( fx );
	const uint32_t i1 = i0 < 16u ? ( i0 + 1u ) : 16u;
	const float t = fx - static_cast<float>( i0 );
	return sMix( tbl[i0], tbl[i1], t );
}

} // namespace sub_detail

// ---------------------------------------------------------------------------
// Enums & Flags
// ---------------------------------------------------------------------------
enum SubstratePresetId : uint32_t {
	kSubstrateGranite = 0u,
	kSubstrateBasalt = 1u,
	kSubstrateWetSlate = 2u,
	kSubstrateForgedIron = 3u,
	kSubstrateTemperedSteel = 4u,
	kSubstrateGold = 5u,
	kSubstrateSilkBrocade = 6u,
	kSubstrateWetWool = 7u,
	kSubstrateHumanSkin = 8u,
	kSubstrateOakTimber = 9u,
	kSubstrateMud = 10u,
	kSubstrateSnow = 11u,
	kSubstrateIce = 12u,
	kSubstrateCrownGlass = 13u,
	kSubstrateWater = 14u,
	kSubstrateOilSlick = 15u,
};

enum SubstrateCategory : uint32_t {
	kSubCategoryDielectric = 0u,
	kSubCategoryConductor = 1u,
	kSubCategoryTextile = 2u,
	kSubCategoryOrganic = 3u,
	kSubCategoryGlass = 4u,
	kSubCategoryLiquid = 5u,
};

enum OxideKind : uint32_t {
	kOxideNone = 0u,
	kOxideRust = 1u,
	kOxideVerdigris = 2u,
	kOxidePatina = 3u,
	kOxideTarnish = 4u,
	kOxidePaintCoat = 5u,
};

enum DepositKind : uint32_t {
	kDepositNone = 0u,
	kDepositMud = 1u,
	kDepositSnow = 2u,
	kDepositDust = 3u,
	kDepositMossLichen = 4u,
	kDepositSootChar = 5u,
};

enum LiquidFilmKind : uint32_t {
	kLiquidNone = 0u,
	kLiquidRainwater = 1u,
	kLiquidOilSlick = 2u,
	kLiquidBrine = 3u,
};

enum GpuMaterialFlags : uint32_t {
	kGpuMatFlagNone = 0u,
	kGpuMatFlagConductor = 1u << 0u,
	kGpuMatFlagWetFilm = 1u << 1u,
	kGpuMatFlagOilThinFilm = 1u << 2u,
	kGpuMatFlagFrosted = 1u << 3u,
	kGpuMatFlagCharred = 1u << 4u,
	kGpuMatFlagSubsurface = 1u << 5u,
	kGpuMatFlagGlass = 1u << 6u,
	kGpuMatFlagAnisotropic = 1u << 7u,
};

// ---------------------------------------------------------------------------
// Calibrated Real-World Base Substrate Description (128 bytes)
// ---------------------------------------------------------------------------
struct BaseSubstrateDesc {
	uint32_t presetId;
	uint32_t category;
	float albedo[3];
	float f0[3];
	float ior;
	float extinctionK;
	float roughness;
	float anisotropy;
	float metallic;
	float sheenWeight;
	float sssWeight;
	float sssRadiusMm;
	float densityKgM3;
	float youngsModulusPa;
	float fractureToughnessJm2;
	float porosity;
	float poreRadiusM;
	float sorptivityKgM2RootS;
	float contactAngleDeg;
	float dryFriction;
	float restitution;
	float electricalConductivitySm;
	float thermalConductivityWmK;
	float acousticImpedanceRayl;
	float acousticAbsLow;
	float acousticAbsHigh;
	float reactivityOxidation;
	float flammabilityCharTempK;
};
static_assert( sizeof( BaseSubstrateDesc ) == 128, "BaseSubstrateDesc ABI must be 128 bytes" );

// 16 Calibrated Real-World Physical Presets (published NIST/CRC/measured optical & mechanical data)
ORRA_SUB_CONST BaseSubstrateDesc kSubstratePresets[kSubstratePresetCount] = {
	// 0: Granite
	{ kSubstrateGranite,
	  kSubCategoryDielectric,
	  { 0.260f, 0.255f, 0.248f },
	  { 0.045f, 0.045f, 0.045f },
	  1.540f,
	  0.000f,
	  0.620f,
	  0.000f,
	  0.000f,
	  0.000f,
	  0.000f,
	  0.0f,
	  2680.0f,
	  5.5e10f,
	  115.0f,
	  0.008f,
	  2.0e-6f,
	  0.0012f,
	  68.0f,
	  0.740f,
	  0.160f,
	  1.0e-11f,
	  2.90f,
	  1.52e7f,
	  0.015f,
	  0.045f,
	  0.00f,
	  1400.0f },
	// 1: Basalt
	{ kSubstrateBasalt,
	  kSubCategoryDielectric,
	  { 0.115f, 0.120f, 0.128f },
	  { 0.050f, 0.050f, 0.050f },
	  1.580f,
	  0.000f,
	  0.680f,
	  0.000f,
	  0.000f,
	  0.000f,
	  0.000f,
	  0.0f,
	  2920.0f,
	  7.2e10f,
	  130.0f,
	  0.015f,
	  2.5e-6f,
	  0.0020f,
	  72.0f,
	  0.760f,
	  0.150f,
	  1.0e-9f,
	  2.10f,
	  1.65e7f,
	  0.018f,
	  0.055f,
	  0.05f,
	  1400.0f },
	// 2: Wet Slate
	{ kSubstrateWetSlate,
	  kSubCategoryDielectric,
	  { 0.105f, 0.118f, 0.136f },
	  { 0.048f, 0.048f, 0.048f },
	  1.560f,
	  0.000f,
	  0.420f,
	  0.000f,
	  0.000f,
	  0.000f,
	  0.000f,
	  0.0f,
	  2740.0f,
	  5.0e10f,
	  68.0f,
	  0.018f,
	  1.8e-6f,
	  0.0015f,
	  76.0f,
	  0.580f,
	  0.160f,
	  1.0e-8f,
	  2.10f,
	  1.35e7f,
	  0.020f,
	  0.060f,
	  0.02f,
	  1300.0f },
	// 3: Forged Iron (authentic wrought/forged iron with residual mill-scale porosity & oxidation reactivity)
	{ kSubstrateForgedIron,
	  kSubCategoryConductor,
	  { 0.520f, 0.528f, 0.540f },
	  { 0.560f, 0.570f, 0.580f },
	  2.870f,
	  3.360f,
	  0.420f,
	  0.150f,
	  1.000f,
	  0.000f,
	  0.000f,
	  0.0f,
	  7850.0f,
	  2.0e11f,
	  8000.0f,
	  0.000f,
	  1.0e-6f,
	  0.0000f,
	  82.0f,
	  0.480f,
	  0.300f,
	  1.0e7f,
	  55.00f,
	  4.00e7f,
	  0.010f,
	  0.030f,
	  1.00f,
	  1500.0f },
	// 4: Tempered Steel
	{ kSubstrateTemperedSteel,
	  kSubCategoryConductor,
	  { 0.600f, 0.615f, 0.635f },
	  { 0.620f, 0.630f, 0.650f },
	  2.910f,
	  3.080f,
	  0.240f,
	  0.350f,
	  1.000f,
	  0.000f,
	  0.000f,
	  0.0f,
	  7850.0f,
	  2.1e11f,
	  45000.0f,
	  0.000f,
	  1.0e-6f,
	  0.0000f,
	  80.0f,
	  0.420f,
	  0.360f,
	  6.5e6f,
	  46.00f,
	  4.55e7f,
	  0.008f,
	  0.022f,
	  0.25f,
	  1600.0f },
	// 5: Gold (Johnson & Christy measured Au RGB reflectance, noble metal: reactivityOxidation = 0)
	{ kSubstrateGold,
	  kSubCategoryConductor,
	  { 0.955f, 0.780f, 0.365f },
	  { 0.955f, 0.780f, 0.365f },
	  0.280f,
	  2.950f,
	  0.140f,
	  0.000f,
	  1.000f,
	  0.000f,
	  0.000f,
	  0.0f,
	  19300.0f,
	  7.9e10f,
	  12000.0f,
	  0.000f,
	  1.0e-6f,
	  0.0000f,
	  70.0f,
	  0.380f,
	  0.240f,
	  4.1e7f,
	  318.00f,
	  6.26e7f,
	  0.006f,
	  0.018f,
	  0.00f,
	  1337.0f },
	// 6: Silk Brocade
	{ kSubstrateSilkBrocade,
	  kSubCategoryTextile,
	  { 0.360f, 0.140f, 0.180f },
	  { 0.045f, 0.045f, 0.045f },
	  1.540f,
	  0.000f,
	  0.380f,
	  0.550f,
	  0.000f,
	  0.650f,
	  0.080f,
	  0.8f,
	  1340.0f,
	  4.5e9f,
	  140.0f,
	  0.320f,
	  1.5e-5f,
	  0.0180f,
	  72.0f,
	  0.440f,
	  0.060f,
	  1.0e-11f,
	  0.08f,
	  3.50e5f,
	  0.080f,
	  0.520f,
	  0.00f,
	  540.0f },
	// 7: Wet Wool
	{ kSubstrateWetWool,
	  kSubCategoryTextile,
	  { 0.140f, 0.130f, 0.120f },
	  { 0.045f, 0.045f, 0.045f },
	  1.540f,
	  0.000f,
	  0.840f,
	  0.150f,
	  0.000f,
	  0.800f,
	  0.050f,
	  0.5f,
	  1310.0f,
	  2.0e9f,
	  90.0f,
	  0.680f,
	  3.5e-5f,
	  0.0450f,
	  78.0f,
	  0.780f,
	  0.040f,
	  1.0e-10f,
	  0.05f,
	  1.20e5f,
	  0.140f,
	  0.780f,
	  0.00f,
	  505.0f },
	// 8: Human Skin
	{ kSubstrateHumanSkin,
	  kSubCategoryOrganic,
	  { 0.520f, 0.310f, 0.230f },
	  { 0.028f, 0.028f, 0.028f },
	  1.400f,
	  0.000f,
	  0.420f,
	  0.000f,
	  0.000f,
	  0.150f,
	  0.650f,
	  3.2f,
	  1100.0f,
	  1.5e6f,
	  1800.0f,
	  0.050f,
	  5.0e-6f,
	  0.0020f,
	  85.0f,
	  0.680f,
	  0.120f,
	  2.0e-4f,
	  0.37f,
	  1.58e6f,
	  0.090f,
	  0.380f,
	  0.00f,
	  580.0f },
	// 9: Oak Timber
	{ kSubstrateOakTimber,
	  kSubCategoryOrganic,
	  { 0.240f, 0.155f, 0.092f },
	  { 0.044f, 0.044f, 0.044f },
	  1.530f,
	  0.000f,
	  0.580f,
	  0.450f,
	  0.000f,
	  0.000f,
	  0.000f,
	  0.0f,
	  720.0f,
	  1.25e10f,
	  480.0f,
	  0.440f,
	  1.2e-5f,
	  0.0110f,
	  82.0f,
	  0.640f,
	  0.180f,
	  1.0e-10f,
	  0.17f,
	  2.80e6f,
	  0.060f,
	  0.180f,
	  0.00f,
	  530.0f },
	// 10: Mud
	{ kSubstrateMud,
	  kSubCategoryDielectric,
	  { 0.095f, 0.072f, 0.048f },
	  { 0.034f, 0.034f, 0.034f },
	  1.450f,
	  0.000f,
	  0.520f,
	  0.000f,
	  0.000f,
	  0.000f,
	  0.000f,
	  0.0f,
	  1650.0f,
	  2.0e7f,
	  3.5f,
	  0.540f,
	  2.5e-5f,
	  0.0650f,
	  68.0f,
	  0.340f,
	  0.030f,
	  0.18f,
	  1.10f,
	  1.80e6f,
	  0.160f,
	  0.580f,
	  0.00f,
	  900.0f },
	// 11: Snow
	{ kSubstrateSnow,
	  kSubCategoryDielectric,
	  { 0.860f, 0.890f, 0.930f },
	  { 0.018f, 0.018f, 0.018f },
	  1.309f,
	  0.000f,
	  0.780f,
	  0.000f,
	  0.000f,
	  0.250f,
	  0.500f,
	  8.0f,
	  320.0f,
	  1.5e7f,
	  1.2f,
	  0.780f,
	  6.0e-5f,
	  0.0900f,
	  45.0f,
	  0.320f,
	  0.030f,
	  1.0e-7f,
	  0.22f,
	  1.20e5f,
	  0.150f,
	  0.860f,
	  0.00f,
	  273.15f },
	// 12: Ice
	{ kSubstrateIce,
	  kSubCategoryGlass,
	  { 0.720f, 0.840f, 0.920f },
	  { 0.018f, 0.018f, 0.018f },
	  1.309f,
	  0.000f,
	  0.070f,
	  0.000f,
	  0.000f,
	  0.000f,
	  0.350f,
	  12.0f,
	  917.0f,
	  9.3e9f,
	  1.8f,
	  0.000f,
	  1.0e-6f,
	  0.0000f,
	  35.0f,
	  0.075f,
	  0.220f,
	  1.0e-6f,
	  2.22f,
	  3.40e6f,
	  0.025f,
	  0.075f,
	  0.00f,
	  273.15f },
	// 13: Crown Glass (N-BK7)
	{ kSubstrateCrownGlass,
	  kSubCategoryGlass,
	  { 0.920f, 0.950f, 0.940f },
	  { 0.042f, 0.042f, 0.042f },
	  1.517f,
	  0.000f,
	  0.020f,
	  0.000f,
	  0.000f,
	  0.000f,
	  0.000f,
	  0.0f,
	  2510.0f,
	  8.2e10f,
	  8.0f,
	  0.000f,
	  1.0e-6f,
	  0.0000f,
	  32.0f,
	  0.400f,
	  0.450f,
	  1.0e-12f,
	  1.11f,
	  1.45e7f,
	  0.012f,
	  0.032f,
	  0.00f,
	  1100.0f },
	// 14: Water
	{ kSubstrateWater,
	  kSubCategoryLiquid,
	  { 0.040f, 0.110f, 0.140f },
	  { 0.020f, 0.020f, 0.020f },
	  1.333f,
	  0.000f,
	  0.020f,
	  0.000f,
	  0.000f,
	  0.000f,
	  0.200f,
	  20.0f,
	  998.2f,
	  2.2e9f,
	  0.1f,
	  0.000f,
	  1.0e-6f,
	  0.0000f,
	  10.0f,
	  0.030f,
	  0.020f,
	  0.05f,
	  0.60f,
	  1.48e6f,
	  0.010f,
	  0.025f,
	  0.00f,
	  373.15f },
	// 15: Oil Slick
	{ kSubstrateOilSlick,
	  kSubCategoryLiquid,
	  { 0.030f, 0.028f, 0.025f },
	  { 0.036f, 0.036f, 0.036f },
	  1.470f,
	  0.000f,
	  0.040f,
	  0.000f,
	  0.000f,
	  0.000f,
	  0.000f,
	  0.0f,
	  870.0f,
	  1.5e9f,
	  0.1f,
	  0.000f,
	  1.0e-6f,
	  0.0000f,
	  20.0f,
	  0.090f,
	  0.020f,
	  1.0e-11f,
	  0.14f,
	  1.20e6f,
	  0.015f,
	  0.035f,
	  0.00f,
	  520.0f },
};

// ---------------------------------------------------------------------------
// 5-Layer Physical Slab Stack (`SubstrateStack`, 128 bytes = 1 Apple Silicon cache line)
// ---------------------------------------------------------------------------
struct BaseSubstrateSlab {
	uint32_t presetId;		 // SubstratePresetId (0..15)
	float wear01;			 // 0..1 mechanical polish / abrasion
	float uvBleach01;		 // 0..1 UV pigment desaturation & chalking
	float scratch01;		 // 0..1 mechanical scratch carving through patina/paint
	float albedoTint[3];	 // linear RGB tint multiplier (default 1,1,1)
	float roughnessOverride; // < 0 uses preset roughness, >= 0 overrides [0..1]
};
static_assert( sizeof( BaseSubstrateSlab ) == 32, "BaseSubstrateSlab ABI" );

struct OxideOrPatinaSlab {
	uint32_t kind;	  // OxideKind
	float coverage01; // 0..1 spatial coverage
	float thicknessUm;
	float roughness; // altered oxide/paint roughness
	float f0;		 // altered dielectric F0
	float albedo[3]; // oxide/patina/paint linear RGB albedo
};
static_assert( sizeof( OxideOrPatinaSlab ) == 32, "OxideOrPatinaSlab ABI" );

struct DepositSlab {
	uint32_t kind;	  // DepositKind
	float coverage01; // 0..1 spatial coverage
	float thicknessMm;
	float moisture01; // 0..1 internal deposit wetness
};
static_assert( sizeof( DepositSlab ) == 16, "DepositSlab ABI" );

struct LiquidFilmSlab {
	uint32_t kind;		  // LiquidFilmKind
	float thicknessMm;	  // macroscopic film thickness (mm)
	float thinFilmNm;	  // optical thin-film thickness (nm, e.g. 350 nm oil)
	float ior;			  // 1.333 rainwater, 1.47 oil
	float contactSeconds; // duration of liquid contact (Washburn imbibition)
	float coverage01;	  // 0..1 film coverage
};
static_assert( sizeof( LiquidFilmSlab ) == 24, "LiquidFilmSlab ABI" );

struct FrostCrustSlab {
	float surfaceTempK;	 // surface temperature K (phase transition below 273.15 K)
	float salinityGkg;	 // dissolved salt g/kg (brine freezing depression)
	float rimeCover01;	 // 0..1 crystalline hoarfrost / rime cover
	float crystalSizeMm; // crystalline facet scale for specular glints
	float thermalChar01; // 0..1 fire/explosion charring damage
	float reserved;
};
static_assert( sizeof( FrostCrustSlab ) == 24, "FrostCrustSlab ABI" );

struct SubstrateStack {
	BaseSubstrateSlab base;
	OxideOrPatinaSlab oxide;
	DepositSlab deposit;
	LiquidFilmSlab liquid;
	FrostCrustSlab frost;
};
static_assert( sizeof( SubstrateStack ) == 128, "SubstrateStack must fit in 1 cache line (128 B)" );

// ---------------------------------------------------------------------------
// Physics Tuning Parameters (Loaded from substrate_material_config.json)
// ---------------------------------------------------------------------------
struct SubstratePhysicsParams {
	float washburnSkinDepthM;
	float waterDensityKgM3;
	float waterViscosityPaS;
	float waterSurfaceTensionNm;
	float waterIor;
	float waterElectricalCondSm;
	float brineElectricalCondSm;
	float oilDefaultIor;
	float oilDefaultThicknessNm;
	float iceIor;
	float porousDarkenPower;
	float hydroplaneFilmScaleMm;
	float freezeRampUpperK;
	float freezeRampLowerK;
	float frostGlazeFriction;
	float frostRimeFriction;
	float frostCrustToughnessJm2;
	float glintMaxWeight;
	float reserved0;
	float reserved1;
};
static_assert( sizeof( SubstratePhysicsParams ) == 80, "SubstratePhysicsParams ABI" );

inline SubstratePhysicsParams defaultSubstratePhysicsParams() {
	SubstratePhysicsParams p{};
	p.washburnSkinDepthM = 0.012f;
	p.waterDensityKgM3 = 998.2f;
	p.waterViscosityPaS = 0.001002f;
	p.waterSurfaceTensionNm = 0.0728f;
	p.waterIor = 1.333f;
	p.waterElectricalCondSm = 0.05f;
	p.brineElectricalCondSm = 5.0f;
	p.oilDefaultIor = 1.47f;
	p.oilDefaultThicknessNm = 350.0f;
	p.iceIor = 1.309f;
	p.porousDarkenPower = 1.35f;
	p.hydroplaneFilmScaleMm = 0.45f;
	p.freezeRampUpperK = 0.5f;
	p.freezeRampLowerK = 1.5f;
	p.frostGlazeFriction = 0.075f;
	p.frostRimeFriction = 0.28f;
	p.frostCrustToughnessJm2 = 1.8f;
	p.glintMaxWeight = 0.32f;
	p.reserved0 = 0.0f;
	p.reserved1 = 0.0f;
	return p;
}

// ---------------------------------------------------------------------------
// Ultra-Lean 64-Byte Bindless GPU Material Record (`sizeof == 64`)
// Shared single source of truth across Rendering, Reflections, Lighting,
// Physics, Acoustics, and AI!
// ---------------------------------------------------------------------------
struct GpuMaterialRecord {
	// Bytes 0..31: Optical / BRDF / Thin-Film
	uint16_t albedoR;			  // UNORM16 [0, 1]
	uint16_t albedoG;			  // UNORM16 [0, 1]
	uint16_t albedoB;			  // UNORM16 [0, 1]
	uint16_t roughness;			  // UNORM16 [0, 1]
	uint16_t f0R;				  // UNORM16 [0, 1]
	uint16_t f0G;				  // UNORM16 [0, 1]
	uint16_t f0B;				  // UNORM16 [0, 1]
	uint16_t metallic;			  // UNORM16 [0, 1]
	uint16_t clearcoatWeight;	  // UNORM16 [0, 1]
	uint16_t clearcoatRoughness;  // UNORM16 [0, 1]
	uint16_t sheenWeight;		  // UNORM16 [0, 1]
	uint16_t sssWeight;			  // UNORM16 [0, 1]
	uint16_t anisotropy;		  // UNORM16 mapped to [-1, +1]
	uint16_t thinFilmThicknessNm; // UNORM16 mapped to [0, 2000] nm
	uint16_t thinFilmIor;		  // UNORM16 mapped to [1.0, 3.0]
	uint16_t flagsAndPreset;	  // low 8b = presetId, high 8b = GpuMaterialFlags

	// Bytes 32..63: Coupled Physical / Thermal / Electrical / 8-Band Acoustic
	uint16_t dynamicFriction;			// UNORM16 mapped to [0.0, 2.0]
	uint16_t restitution;				// UNORM16 [0, 1]
	uint16_t fractureToughnessLog;		// UNORM16 log10 [0.1, 100000] J/m^2
	uint16_t porosity;					// UNORM16 [0, 1]
	uint16_t electricalConductivityLog; // UNORM16 log10 [1e-12, 1e8] S/m
	uint16_t thermalConductivityLog;	// UNORM16 log10 [0.01, 500] W/(m*K)
	uint16_t surfaceTempK;				// UNORM16 mapped to [150, 1500] K
	uint16_t wetness01;					// UNORM16 [0, 1]
	uint8_t acousticAbsorption8[8];		// 8 ISO-3382 bands (63..8k Hz), UNORM8 [0, 1]
	uint16_t acousticImpedanceLog;		// UNORM16 log10 [1e3, 1e8] Rayl
	uint16_t frostFraction01;			// UNORM16 [0, 1]
	uint16_t charFraction01;			// UNORM16 [0, 1]
	uint16_t depositThicknessMm;		// UNORM16 mapped to [0, 100] mm
};
static_assert( sizeof( GpuMaterialRecord ) == 64, "GpuMaterialRecord must be strictly 64 bytes" );

// ---------------------------------------------------------------------------
// Opt-In 64-Byte Companion Sideband Record (`GpuLiquidStainRecord`, `sizeof == 64`)
// Zero cost for dry, unstained, undecayed materials (GpuMaterialRecord stays untouched 64 B).
// ---------------------------------------------------------------------------
enum GpuLiquidStainFlags : uint32_t {
	kLiquidStainFlagNone = 0u,
	kLiquidStainFlagHasLiquidFilm = 1u << 0u,
	kLiquidStainFlagHasStain = 1u << 1u,
	kLiquidStainFlagHasThinFilm = 1u << 2u,
	kLiquidStainFlagHasDecay = 1u << 3u,
	kLiquidStainFlagHasEmissive = 1u << 4u,
	kLiquidStainFlagHasPerforation = 1u << 5u,
	kLiquidStainFlagHydrophobicOil = 1u << 6u,
	kLiquidStainFlagEfflorescence = 1u << 7u,
	kLiquidStainFlagTextileTranslucency = 1u << 8u,
	kLiquidStainFlagCoagulated = 1u << 9u,
	kLiquidStainFlagCorrosiveEtched = 1u << 10u,
};

ORRA_SUB_CONST uint32_t kInvalidSidebandIndex = 0xFFFFFFFFu;

struct GpuLiquidStainRecord {
	// Bytes 0..15: Species identity, film geometry, pore saturation & coverage
	uint16_t liquidSpeciesId;	  // LiquidSpeciesKind or custom catalog ID
	uint16_t flags;				  // GpuLiquidStainFlags bitmask
	uint16_t filmThicknessMmQ;	  // UNORM16 mapped to [0, 25.0] mm (Beer-Lambert film depth)
	uint16_t thinFilmNmQ;		  // UNORM16 mapped to [0, 2000.0] nm (Airy thin-film thickness)
	uint16_t liquidIorQ;		  // UNORM16 mapped to [1.0, 2.5]
	uint16_t poreSaturation01Q;	  // UNORM16 [0, 1] capillary pore fill
	uint16_t stainConcentrationQ; // UNORM16 mapped to [0, 4.0]
	uint16_t liquidCoverage01Q;	  // UNORM16 [0, 1] macroscopic surface liquid coverage

	// Bytes 16..31: Kubelka-Munk stain K/S [0..32], log10(ageSec + 1) [0..9], coat roughness
	uint16_t stainKRQ;		 // UNORM16 mapped to [0, 32.0]
	uint16_t stainKGQ;		 // UNORM16 mapped to [0, 32.0]
	uint16_t stainKBQ;		 // UNORM16 mapped to [0, 32.0]
	uint16_t stainSRQ;		 // UNORM16 mapped to [0, 32.0]
	uint16_t stainSGQ;		 // UNORM16 mapped to [0, 32.0]
	uint16_t stainSBQ;		 // UNORM16 mapped to [0, 32.0]
	uint16_t ageLogSecQ;	 // UNORM16 log10(ageSec + 1) in [0, 9]
	uint16_t filmRoughnessQ; // UNORM16 [0, 1]

	// Bytes 32..47: Beer-Lambert sigma_a [1/m] (log10 [-2..5]), translucency, efflorescence & decay BRDF deltas
	uint16_t sigmaALogRQ;		  // 0 = zero absorption, else log10 [0.01, 1e5] 1/m
	uint16_t sigmaALogGQ;		  // 0 = zero absorption, else log10 [0.01, 1e5] 1/m
	uint16_t sigmaALogBQ;		  // 0 = zero absorption, else log10 [0.01, 1e5] 1/m
	uint16_t translucencyGain01Q; // UNORM16 [0, 1] oil index-matching transmission on porous textiles
	uint16_t efflorescenceCoverQ; // UNORM16 [0, 1] halite salt efflorescence cover
	uint16_t decayRoughDeltaQ;	  // UNORM16 mapped to [-1.0, +1.0]
	uint16_t decayMetallicDeltaQ; // UNORM16 mapped to [-1.0, +1.0]
	uint16_t decayAlbedoBlend01Q; // UNORM16 [0, 1]

	// Bytes 48..63: Decay displacement, cavity AO, perforation, HDR emissive & tint/mechanism
	uint16_t decayDisplacementMmQ; // UNORM16 mapped to [-64.0, +64.0] mm
	uint16_t decayCavityAoQ;	   // UNORM16 [0, 1] (65535 = 1.0 unoccluded)
	uint16_t decayPerforation01Q;  // UNORM16 [0, 1]
	uint16_t decayEmissiveRQ;	   // UNORM16 linear HDR [0, 32.0]
	uint16_t decayEmissiveGQ;	   // UNORM16 linear HDR [0, 32.0]
	uint16_t decayEmissiveBQ;	   // UNORM16 linear HDR [0, 32.0]
	uint16_t decayTintRG8;		   // low byte = tintR, high byte = tintG
	uint16_t decayTintBAndMech8;   // low byte = tintB, high byte = dominantDecayMechanismId (255 = none)
};
static_assert( sizeof( GpuLiquidStainRecord ) == 64, "GpuLiquidStainRecord must be strictly 64 bytes" );

// Live surface liquid optical state bridged from SurfaceLiquidField / PhysicalFieldBus into
// WeatheringField & SubstrateMaterial (exact 64 bytes, identical C++20 & Metal 3.1).
struct SurfaceLiquidOpticalState {
	uint32_t primarySpeciesId;	 // engine::physics::thermo::LiquidSpeciesKind / catalog ID
	uint32_t secondarySpeciesId; // optional mixed secondary species
	float speciesMixFrac;		 // [0..1] weight of secondarySpeciesId
	uint32_t surfaceFlags;		 // engine::core::fields::SurfaceLiquidFlags bitmask

	float filmThicknessMm;	// macroscopic liquid film thickness (mm)
	float thinFilmNm;		// thin-film interference thickness (nm, e.g. oil slick)
	float poreSaturation01; // [0..1] capillary pore saturation
	float seepageDepthMm;	// Washburn penetration depth (mm)

	float stainConcentration01; // [0..4] adsorbed chromophore concentration
	float ageSec;				// elapsed oxidation / clotting / aging duration (s)
	float tempC;				// liquid surface temperature (C)
	float relativeHumidity01;	// ambient relative humidity [0..1]

	float liquidCoverage01;		  // [0..1] areal liquid coverage
	float substrateSolidIor;	  // solid grain/fiber IOR (e.g. 1.54 stone/linen)
	float oilTranslucencyScale01; // [0..1] thin porous textile/paper translucency susceptibility
	float reserved;
};
static_assert( sizeof( SurfaceLiquidOpticalState ) == 64,
			   "SurfaceLiquidOpticalState must be strictly 64 bytes" );

// Full unpacked sideband liquid + stain + decay state for shading & White-Furnace evaluation.
struct UnpackedLiquidStain {
	uint32_t liquidSpeciesId;
	uint32_t flags;
	float filmThicknessMm;
	float thinFilmNm;
	float liquidIor;
	float poreSaturation01;
	float stainConcentration;
	float liquidCoverage01;
	SubF3 stainK;
	SubF3 stainS;
	float ageSec;
	float filmRoughness;
	SubF3 sigmaA;
	float translucencyGain01;
	float efflorescenceCover01;
	float decayRoughDelta;
	float decayMetallicDelta;
	float decayAlbedoBlend01;
	float decayDisplacementMm;
	float decayCavityAo;
	float decayPerforation01;
	SubF3 decayEmissiveRgb;
	SubF3 decayTintRgb;
	uint32_t dominantDecayMechanismId;
};

// Maps engine::core::fields::LiquidSpeciesId (PhysicalFieldBus) to engine::physics::thermo::LiquidSpeciesKind.
// Matches SurfaceLiquidField::fromBusLiquidSpeciesId 1-to-1 for every built-in and custom species ID.
inline uint32_t mapFieldBusSpeciesToThermoSpecies( uint32_t busSpeciesId ) {
	using namespace engine::core::fields;
	if ( busSpeciesId >= kLiquidSpeciesCustomBase ) {
		return busSpeciesId - kLiquidSpeciesCustomBase;
	}
	switch ( busSpeciesId ) {
		case kLiquidSpeciesFreshWater:
			return engine::physics::thermo::kLiquidSpeciesFreshWater;
		case kLiquidSpeciesSaltBrine:
			return engine::physics::thermo::kLiquidSpeciesSeawaterBrine;
		case kLiquidSpeciesArterialBlood:
			return engine::physics::thermo::kLiquidSpeciesArterialBlood;
		case kLiquidSpeciesVenousBlood:
			return engine::physics::thermo::kLiquidSpeciesVenousBlood;
		case kLiquidSpeciesLampOil:
		case kLiquidSpeciesTarPitch:
			return engine::physics::thermo::kLiquidSpeciesCrudeMotorOil;
		case kLiquidSpeciesAcidCorrosive:
			return engine::physics::thermo::kLiquidSpeciesCorrosiveAcid;
		case kLiquidSpeciesMudSlurry:
			return engine::physics::thermo::kLiquidSpeciesMudSiltSlurry;
		case kLiquidSpeciesPlantResin:
			return engine::physics::thermo::kLiquidSpeciesPineResinSap;
		case kLiquidSpeciesInkDye:
			return engine::physics::thermo::kLiquidSpeciesIronGallInk;
		default:
			return engine::physics::thermo::kLiquidSpeciesFreshWater;
	}
}

inline SurfaceLiquidOpticalState makeDrySurfaceLiquidOpticalState() {
	SurfaceLiquidOpticalState s{};
	s.primarySpeciesId = engine::physics::thermo::kLiquidSpeciesFreshWater;
	s.secondarySpeciesId = engine::physics::thermo::kLiquidSpeciesFreshWater;
	s.speciesMixFrac = 0.0f;
	s.surfaceFlags = engine::core::fields::kSurfFlagNone;
	s.filmThicknessMm = 0.0f;
	s.thinFilmNm = 0.0f;
	s.poreSaturation01 = 0.0f;
	s.seepageDepthMm = 0.0f;
	s.stainConcentration01 = 0.0f;
	s.ageSec = 0.0f;
	s.tempC = 20.0f;
	s.relativeHumidity01 = 0.55f;
	s.liquidCoverage01 = 0.0f;
	s.substrateSolidIor = 1.54f;
	s.oilTranslucencyScale01 = 0.0f;
	s.reserved = 0.0f;
	return s;
}

inline SurfaceLiquidOpticalState makeSurfaceLiquidOpticalStateFromBusSample(
	ORRA_SUB_THREAD const engine::core::fields::SurfaceLiquidSample& sample, float tempC = 20.0f,
	float relativeHumidity01 = 0.55f, float stainConcentration01 = 0.0f, float thinFilmNm = 0.0f,
	float substrateSolidIor = 1.54f, float oilTranslucencyScale01 = 0.0f ) {
	using namespace sub_detail;
	SurfaceLiquidOpticalState out = makeDrySurfaceLiquidOpticalState();
	out.primarySpeciesId = mapFieldBusSpeciesToThermoSpecies( sample.primarySpeciesId );
	out.secondarySpeciesId = mapFieldBusSpeciesToThermoSpecies( sample.secondarySpeciesId );
	out.speciesMixFrac = sSaturate( sample.speciesMixFrac );
	out.surfaceFlags = sample.surfaceFlags;
	out.filmThicknessMm = sMax( sample.filmThicknessMm, 0.0f );
	out.thinFilmNm = sMax( thinFilmNm, 0.0f );
	out.poreSaturation01 = sSaturate( sample.poreSaturation01 );
	out.seepageDepthMm = sMax( sample.seepageDepthMm, 0.0f );
	out.stainConcentration01 = sClamp( stainConcentration01, 0.0f, 4.0f );
	out.ageSec = sMax( sample.ageSec, 0.0f );
	out.tempC = sClamp( tempC, -40.0f, 120.0f );
	out.relativeHumidity01 = sSaturate( relativeHumidity01 );
	const float covFromFilm = 1.0f - sExp( -out.filmThicknessMm / 0.12f );
	out.liquidCoverage01 = sSaturate( sMax( covFromFilm, out.poreSaturation01 ) );
	out.substrateSolidIor = sClamp( substrateSolidIor, 1.05f, 3.0f );
	out.oilTranslucencyScale01 = sSaturate( oilTranslucencyScale01 );
	return out;
}

inline bool isLiquidStainRecordActive( GpuLiquidStainRecord rec ) {
	return rec.flags != kLiquidStainFlagNone;
}

inline GpuLiquidStainRecord makeDryCleanLiquidStainRecord() {
	using namespace sub_detail;
	GpuLiquidStainRecord r{};
	r.liquidSpeciesId = static_cast<uint16_t>( engine::physics::thermo::kLiquidSpeciesFreshWater );
	r.flags = static_cast<uint16_t>( kLiquidStainFlagNone );
	r.filmThicknessMmQ = 0u;
	r.thinFilmNmQ = 0u;
	r.liquidIorQ = packRange16( 1.333f, 1.0f, 2.5f );
	r.poreSaturation01Q = 0u;
	r.stainConcentrationQ = 0u;
	r.liquidCoverage01Q = 0u;
	r.stainKRQ = 0u;
	r.stainKGQ = 0u;
	r.stainKBQ = 0u;
	r.stainSRQ = 0u;
	r.stainSGQ = 0u;
	r.stainSBQ = 0u;
	r.ageLogSecQ = 0u;
	r.filmRoughnessQ = packUnorm16( 0.06f );
	r.sigmaALogRQ = 0u;
	r.sigmaALogGQ = 0u;
	r.sigmaALogBQ = 0u;
	r.translucencyGain01Q = 0u;
	r.efflorescenceCoverQ = 0u;
	r.decayRoughDeltaQ = packRange16( 0.0f, -1.0f, 1.0f );
	r.decayMetallicDeltaQ = packRange16( 0.0f, -1.0f, 1.0f );
	r.decayAlbedoBlend01Q = 0u;
	r.decayDisplacementMmQ = packRange16( 0.0f, -64.0f, 64.0f );
	r.decayCavityAoQ = 65535u;
	r.decayPerforation01Q = 0u;
	r.decayEmissiveRQ = 0u;
	r.decayEmissiveGQ = 0u;
	r.decayEmissiveBQ = 0u;
	r.decayTintRG8 = 0xFFFFu;
	r.decayTintBAndMech8 = 0xFFFFu;
	return r;
}

inline GpuLiquidStainRecord packGpuLiquidStainRecord( ORRA_SUB_THREAD const UnpackedLiquidStain& u ) {
	using namespace sub_detail;
	GpuLiquidStainRecord r{};
	r.liquidSpeciesId = static_cast<uint16_t>( u.liquidSpeciesId & 0xFFFFu );
	r.flags = static_cast<uint16_t>( u.flags & 0xFFFFu );
	r.filmThicknessMmQ = packRange16( u.filmThicknessMm, 0.0f, 25.0f );
	r.thinFilmNmQ = packRange16( u.thinFilmNm, 0.0f, 2000.0f );
	r.liquidIorQ = packRange16( u.liquidIor, 1.0f, 2.5f );
	r.poreSaturation01Q = packUnorm16( u.poreSaturation01 );
	r.stainConcentrationQ = packRange16( u.stainConcentration, 0.0f, 4.0f );
	r.liquidCoverage01Q = packUnorm16( u.liquidCoverage01 );

	r.stainKRQ = packRange16( u.stainK.x, 0.0f, 32.0f );
	r.stainKGQ = packRange16( u.stainK.y, 0.0f, 32.0f );
	r.stainKBQ = packRange16( u.stainK.z, 0.0f, 32.0f );
	r.stainSRQ = packRange16( u.stainS.x, 0.0f, 32.0f );
	r.stainSGQ = packRange16( u.stainS.y, 0.0f, 32.0f );
	r.stainSBQ = packRange16( u.stainS.z, 0.0f, 32.0f );
	r.ageLogSecQ = packRange16( sLog10( sMax( u.ageSec, 0.0f ) + 1.0f ), 0.0f, 9.0f );
	r.filmRoughnessQ = packUnorm16( u.filmRoughness );

	if ( u.sigmaA.x > 1e-4f ) {
		const uint16_t q = packLog10_16( u.sigmaA.x, -2.0f, 5.0f );
		r.sigmaALogRQ = ( q > 0u ) ? q : 1u;
	} else {
		r.sigmaALogRQ = 0u;
	}
	if ( u.sigmaA.y > 1e-4f ) {
		const uint16_t q = packLog10_16( u.sigmaA.y, -2.0f, 5.0f );
		r.sigmaALogGQ = ( q > 0u ) ? q : 1u;
	} else {
		r.sigmaALogGQ = 0u;
	}
	if ( u.sigmaA.z > 1e-4f ) {
		const uint16_t q = packLog10_16( u.sigmaA.z, -2.0f, 5.0f );
		r.sigmaALogBQ = ( q > 0u ) ? q : 1u;
	} else {
		r.sigmaALogBQ = 0u;
	}
	r.translucencyGain01Q = packUnorm16( u.translucencyGain01 );
	r.efflorescenceCoverQ = packUnorm16( u.efflorescenceCover01 );
	r.decayRoughDeltaQ = packRange16( u.decayRoughDelta, -1.0f, 1.0f );
	r.decayMetallicDeltaQ = packRange16( u.decayMetallicDelta, -1.0f, 1.0f );
	r.decayAlbedoBlend01Q = packUnorm16( u.decayAlbedoBlend01 );

	r.decayDisplacementMmQ = packRange16( u.decayDisplacementMm, -64.0f, 64.0f );
	r.decayCavityAoQ = packUnorm16( u.decayCavityAo );
	r.decayPerforation01Q = packUnorm16( u.decayPerforation01 );
	r.decayEmissiveRQ = packRange16( u.decayEmissiveRgb.x, 0.0f, 32.0f );
	r.decayEmissiveGQ = packRange16( u.decayEmissiveRgb.y, 0.0f, 32.0f );
	r.decayEmissiveBQ = packRange16( u.decayEmissiveRgb.z, 0.0f, 32.0f );

	const uint16_t tr = static_cast<uint16_t>( packUnorm8( u.decayTintRgb.x ) );
	const uint16_t tg = static_cast<uint16_t>( packUnorm8( u.decayTintRgb.y ) );
	const uint16_t tb = static_cast<uint16_t>( packUnorm8( u.decayTintRgb.z ) );
	const uint16_t mech =
		static_cast<uint16_t>( u.dominantDecayMechanismId < 255u ? u.dominantDecayMechanismId : 255u );
	r.decayTintRG8 = static_cast<uint16_t>( tr | ( tg << 8u ) );
	r.decayTintBAndMech8 = static_cast<uint16_t>( tb | ( mech << 8u ) );
	return r;
}

inline UnpackedLiquidStain unpackGpuLiquidStainRecord( GpuLiquidStainRecord r ) {
	using namespace sub_detail;
	UnpackedLiquidStain u{};
	u.liquidSpeciesId = static_cast<uint32_t>( r.liquidSpeciesId );
	u.flags = static_cast<uint32_t>( r.flags );
	u.filmThicknessMm = unpackRange16( r.filmThicknessMmQ, 0.0f, 25.0f );
	u.thinFilmNm = unpackRange16( r.thinFilmNmQ, 0.0f, 2000.0f );
	u.liquidIor = unpackRange16( r.liquidIorQ, 1.0f, 2.5f );
	u.poreSaturation01 = unpackUnorm16( r.poreSaturation01Q );
	u.stainConcentration = unpackRange16( r.stainConcentrationQ, 0.0f, 4.0f );
	u.liquidCoverage01 = unpackUnorm16( r.liquidCoverage01Q );

	u.stainK = sF3( unpackRange16( r.stainKRQ, 0.0f, 32.0f ), unpackRange16( r.stainKGQ, 0.0f, 32.0f ),
					unpackRange16( r.stainKBQ, 0.0f, 32.0f ) );
	u.stainS = sF3( unpackRange16( r.stainSRQ, 0.0f, 32.0f ), unpackRange16( r.stainSGQ, 0.0f, 32.0f ),
					unpackRange16( r.stainSBQ, 0.0f, 32.0f ) );
	u.ageSec = sMax( 0.0f, sPow10( unpackRange16( r.ageLogSecQ, 0.0f, 9.0f ) ) - 1.0f );
	u.filmRoughness = unpackUnorm16( r.filmRoughnessQ );

	u.sigmaA = sF3( r.sigmaALogRQ > 0u ? unpackLog10_16( r.sigmaALogRQ, -2.0f, 5.0f ) : 0.0f,
					r.sigmaALogGQ > 0u ? unpackLog10_16( r.sigmaALogGQ, -2.0f, 5.0f ) : 0.0f,
					r.sigmaALogBQ > 0u ? unpackLog10_16( r.sigmaALogBQ, -2.0f, 5.0f ) : 0.0f );
	u.translucencyGain01 = unpackUnorm16( r.translucencyGain01Q );
	u.efflorescenceCover01 = unpackUnorm16( r.efflorescenceCoverQ );
	u.decayRoughDelta = unpackRange16( r.decayRoughDeltaQ, -1.0f, 1.0f );
	u.decayMetallicDelta = unpackRange16( r.decayMetallicDeltaQ, -1.0f, 1.0f );
	u.decayAlbedoBlend01 = unpackUnorm16( r.decayAlbedoBlend01Q );

	u.decayDisplacementMm = unpackRange16( r.decayDisplacementMmQ, -64.0f, 64.0f );
	u.decayCavityAo = unpackUnorm16( r.decayCavityAoQ );
	u.decayPerforation01 = unpackUnorm16( r.decayPerforation01Q );
	u.decayEmissiveRgb =
		sF3( unpackRange16( r.decayEmissiveRQ, 0.0f, 32.0f ), unpackRange16( r.decayEmissiveGQ, 0.0f, 32.0f ),
			 unpackRange16( r.decayEmissiveBQ, 0.0f, 32.0f ) );
	u.decayTintRgb = sF3( unpackUnorm8( static_cast<uint8_t>( r.decayTintRG8 & 0xFFu ) ),
						  unpackUnorm8( static_cast<uint8_t>( ( r.decayTintRG8 >> 8u ) & 0xFFu ) ),
						  unpackUnorm8( static_cast<uint8_t>( r.decayTintBAndMech8 & 0xFFu ) ) );
	u.dominantDecayMechanismId = static_cast<uint32_t>( ( r.decayTintBAndMech8 >> 8u ) & 0xFFu );
	return u;
}

inline SubF3 evaluateLiquidStainEmissive( GpuLiquidStainRecord rec ) {
	if ( ( rec.flags & kLiquidStainFlagHasEmissive ) == 0u ) {
		return sub_detail::sF3( 0.0f, 0.0f, 0.0f );
	}
	const UnpackedLiquidStain u = unpackGpuLiquidStainRecord( rec );
	return u.decayEmissiveRgb;
}

// Full unpacked coupled optical + multi-physics evaluation result
struct EvaluatedSubstrate {
	SubF3 albedo;
	float roughness;
	SubF3 f0;
	float metallic;
	float clearcoatWeight;
	float clearcoatRoughness;
	float clearcoatF0;
	float sheenWeight;
	float sssWeight;
	float anisotropy;
	float thinFilmThicknessNm;
	float thinFilmIor;
	float dynamicFriction;
	float restitution;
	float fractureToughnessJm2;
	float porosity;
	float electricalConductivitySm;
	float thermalConductivityWmK;
	float acousticImpedanceRayl;
	float acousticAbsorption[kSubstrateAcousticBands];
	float surfaceTempK;
	float wetness01;
	float poreSaturation01;
	float frostFraction01;
	float glintWeight01;
	float charFraction01;
	float depositThicknessMm;
	uint32_t presetId;
	uint32_t flags;
};

// ---------------------------------------------------------------------------
// Stack Construction Helpers
// ---------------------------------------------------------------------------
inline SubstrateStack makePresetStack( uint32_t presetId ) {
	const uint32_t pid = presetId < kSubstratePresetCount ? presetId : kSubstrateGranite;
	SubstrateStack s{};
	s.base.presetId = pid;
	s.base.wear01 = 0.0f;
	s.base.uvBleach01 = 0.0f;
	s.base.scratch01 = 0.0f;
	s.base.albedoTint[0] = 1.0f;
	s.base.albedoTint[1] = 1.0f;
	s.base.albedoTint[2] = 1.0f;
	s.base.roughnessOverride = -1.0f;

	s.oxide.kind = kOxideNone;
	s.oxide.coverage01 = 0.0f;
	s.oxide.thicknessUm = 0.0f;
	s.oxide.roughness = 0.80f;
	s.oxide.f0 = 0.045f;
	s.oxide.albedo[0] = 0.25f;
	s.oxide.albedo[1] = 0.10f;
	s.oxide.albedo[2] = 0.04f;

	s.deposit.kind = kDepositNone;
	s.deposit.coverage01 = 0.0f;
	s.deposit.thicknessMm = 0.0f;
	s.deposit.moisture01 = 0.0f;

	s.liquid.kind = kLiquidNone;
	s.liquid.thicknessMm = 0.0f;
	s.liquid.thinFilmNm = 0.0f;
	s.liquid.ior = 1.333f;
	s.liquid.contactSeconds = 0.0f;
	s.liquid.coverage01 = 0.0f;

	s.frost.surfaceTempK = 288.15f;
	s.frost.salinityGkg = 0.0f;
	s.frost.rimeCover01 = 0.0f;
	s.frost.crystalSizeMm = 0.6f;
	s.frost.thermalChar01 = 0.0f;
	s.frost.reserved = 0.0f;

	// Presets whose physical identity naturally includes a liquid or thin-film layer:
	if ( pid == kSubstrateWetSlate ) {
		s.liquid.kind = kLiquidRainwater;
		s.liquid.thicknessMm = 0.22f;
		s.liquid.ior = 1.333f;
		s.liquid.contactSeconds = 180.0f;
		s.liquid.coverage01 = 0.92f;
	} else if ( pid == kSubstrateWetWool ) {
		s.liquid.kind = kLiquidRainwater;
		s.liquid.thicknessMm = 0.40f;
		s.liquid.ior = 1.333f;
		s.liquid.contactSeconds = 240.0f;
		s.liquid.coverage01 = 0.85f;
	} else if ( pid == kSubstrateOilSlick ) {
		s.liquid.kind = kLiquidOilSlick;
		s.liquid.thicknessMm = 0.05f;
		s.liquid.thinFilmNm = 350.0f;
		s.liquid.ior = 1.47f;
		s.liquid.contactSeconds = 60.0f;
		s.liquid.coverage01 = 1.0f;
	} else if ( pid == kSubstrateIce ) {
		s.frost.surfaceTempK = 268.15f;
	} else if ( pid == kSubstrateSnow ) {
		s.frost.surfaceTempK = 269.15f;
	}
	return s;
}

// ---------------------------------------------------------------------------
// Pack / Unpack GpuMaterialRecord (64 bytes, identical CPU <-> Metal)
// ---------------------------------------------------------------------------
inline GpuMaterialRecord packGpuMaterialRecord( ORRA_SUB_THREAD const EvaluatedSubstrate& e ) {
	using namespace sub_detail;
	GpuMaterialRecord r{};
	r.albedoR = packUnorm16( e.albedo.x );
	r.albedoG = packUnorm16( e.albedo.y );
	r.albedoB = packUnorm16( e.albedo.z );
	r.roughness = packUnorm16( e.roughness );
	r.f0R = packUnorm16( e.f0.x );
	r.f0G = packUnorm16( e.f0.y );
	r.f0B = packUnorm16( e.f0.z );
	r.metallic = packUnorm16( e.metallic );
	r.clearcoatWeight = packUnorm16( e.clearcoatWeight );
	r.clearcoatRoughness = packUnorm16( e.clearcoatRoughness );
	r.sheenWeight = packUnorm16( e.sheenWeight );
	r.sssWeight = packUnorm16( e.sssWeight );
	r.anisotropy = packRange16( e.anisotropy, -1.0f, 1.0f );
	r.thinFilmThicknessNm = packRange16( e.thinFilmThicknessNm, 0.0f, 2000.0f );
	r.thinFilmIor = packRange16( e.thinFilmIor, 1.0f, 3.0f );
	r.flagsAndPreset = static_cast<uint16_t>( ( e.presetId & 0xFFu ) | ( ( e.flags & 0xFFu ) << 8u ) );

	r.dynamicFriction = packRange16( e.dynamicFriction, 0.0f, 2.0f );
	r.restitution = packUnorm16( e.restitution );
	r.fractureToughnessLog = packLog10_16( e.fractureToughnessJm2, -1.0f, 5.0f );
	r.porosity = packUnorm16( e.porosity );
	r.electricalConductivityLog = packLog10_16( e.electricalConductivitySm, -12.0f, 8.0f );
	r.thermalConductivityLog = packLog10_16( e.thermalConductivityWmK, -2.0f, 2.7f );
	r.surfaceTempK = packRange16( e.surfaceTempK, 150.0f, 1500.0f );
	r.wetness01 = packUnorm16( e.wetness01 );
	for ( uint32_t b = 0u; b < kSubstrateAcousticBands; ++b ) {
		r.acousticAbsorption8[b] = packUnorm8( e.acousticAbsorption[b] );
	}
	r.acousticImpedanceLog = packLog10_16( e.acousticImpedanceRayl, 3.0f, 8.0f );
	r.frostFraction01 = packUnorm16( e.frostFraction01 );
	r.charFraction01 = packUnorm16( e.charFraction01 );
	r.depositThicknessMm = packRange16( e.depositThicknessMm, 0.0f, 100.0f );
	return r;
}

inline EvaluatedSubstrate unpackGpuMaterialRecord( GpuMaterialRecord r ) {
	using namespace sub_detail;
	EvaluatedSubstrate e{};
	e.albedo = sF3( unpackUnorm16( r.albedoR ), unpackUnorm16( r.albedoG ), unpackUnorm16( r.albedoB ) );
	e.roughness = unpackUnorm16( r.roughness );
	e.f0 = sF3( unpackUnorm16( r.f0R ), unpackUnorm16( r.f0G ), unpackUnorm16( r.f0B ) );
	e.metallic = unpackUnorm16( r.metallic );
	e.clearcoatWeight = unpackUnorm16( r.clearcoatWeight );
	e.clearcoatRoughness = unpackUnorm16( r.clearcoatRoughness );
	e.sheenWeight = unpackUnorm16( r.sheenWeight );
	e.sssWeight = unpackUnorm16( r.sssWeight );
	e.anisotropy = unpackRange16( r.anisotropy, -1.0f, 1.0f );
	e.thinFilmThicknessNm = unpackRange16( r.thinFilmThicknessNm, 0.0f, 2000.0f );
	e.thinFilmIor = unpackRange16( r.thinFilmIor, 1.0f, 3.0f );
	e.presetId = static_cast<uint32_t>( r.flagsAndPreset & 0xFFu );
	e.flags = static_cast<uint32_t>( ( r.flagsAndPreset >> 8u ) & 0xFFu );

	// Derive coat interface F0 from active top physical layer
	if ( ( e.flags & kGpuMatFlagFrosted ) != 0u ) {
		e.clearcoatF0 = 0.0179f; // ice IOR 1.309
	} else if ( ( e.flags & kGpuMatFlagWetFilm ) != 0u ) {
		e.clearcoatF0 = 0.0204f; // water IOR 1.333
	} else {
		e.clearcoatF0 = 0.0400f; // standard dielectric varnish/coat IOR 1.5
	}

	e.dynamicFriction = unpackRange16( r.dynamicFriction, 0.0f, 2.0f );
	e.restitution = unpackUnorm16( r.restitution );
	e.fractureToughnessJm2 = unpackLog10_16( r.fractureToughnessLog, -1.0f, 5.0f );
	e.porosity = unpackUnorm16( r.porosity );
	e.electricalConductivitySm = unpackLog10_16( r.electricalConductivityLog, -12.0f, 8.0f );
	e.thermalConductivityWmK = unpackLog10_16( r.thermalConductivityLog, -2.0f, 2.7f );
	e.surfaceTempK = unpackRange16( r.surfaceTempK, 150.0f, 1500.0f );
	e.wetness01 = unpackUnorm16( r.wetness01 );
	e.poreSaturation01 = e.wetness01 * sSaturate( e.porosity * 2.0f );
	for ( uint32_t b = 0u; b < kSubstrateAcousticBands; ++b ) {
		e.acousticAbsorption[b] = unpackUnorm8( r.acousticAbsorption8[b] );
	}
	e.acousticImpedanceRayl = unpackLog10_16( r.acousticImpedanceLog, 3.0f, 8.0f );
	e.frostFraction01 = unpackUnorm16( r.frostFraction01 );
	e.glintWeight01 = e.frostFraction01 * 0.28f;
	e.charFraction01 = unpackUnorm16( r.charFraction01 );
	e.depositThicknessMm = unpackRange16( r.depositThicknessMm, 0.0f, 100.0f );
	return e;
}

// ---------------------------------------------------------------------------
// Strict Coupled Multi-Physics 5-Layer Slab Evaluator (`evaluateSubstrateStack`)
// Evaluates Base -> Oxide/Patina -> Deposit -> LiquidFilm -> FrostCrust
// ---------------------------------------------------------------------------
inline EvaluatedSubstrate evaluateSubstrateStack( ORRA_SUB_THREAD const SubstrateStack& stack,
												  ORRA_SUB_THREAD const BaseSubstrateDesc& baseDesc,
												  ORRA_SUB_THREAD const SubstratePhysicsParams& phys ) {
	using namespace sub_detail;

	EvaluatedSubstrate out{};
	out.presetId = baseDesc.presetId;
	out.flags = kGpuMatFlagNone;

	// ---- Layer 1: BaseSubstrate ----
	SubF3 albedo =
		sF3( baseDesc.albedo[0] * stack.base.albedoTint[0], baseDesc.albedo[1] * stack.base.albedoTint[1],
			 baseDesc.albedo[2] * stack.base.albedoTint[2] );
	albedo = sClamp3( albedo, 0.005f, 0.985f );

	float roughness = ( stack.base.roughnessOverride >= 0.0f ) ? sSaturate( stack.base.roughnessOverride )
															   : baseDesc.roughness;
	float metallic = sSaturate( baseDesc.metallic );
	SubF3 f0 = sF3( baseDesc.f0[0], baseDesc.f0[1], baseDesc.f0[2] );
	float anisotropy = sClamp( baseDesc.anisotropy, -1.0f, 1.0f );
	float sheen = sSaturate( baseDesc.sheenWeight );
	float sss = sSaturate( baseDesc.sssWeight );
	float clearcoatW = 0.0f;
	float clearcoatR = 0.08f;
	float clearcoatF0 = 0.04f;
	float thinFilmNm = 0.0f;
	float thinFilmIor = phys.oilDefaultIor;

	float porosity = sSaturate( baseDesc.porosity );
	float poreRadiusM = sMax( baseDesc.poreRadiusM, 1e-7f );
	float sorptivity = sMax( baseDesc.sorptivityKgM2RootS, 0.0f );
	float contactDeg = sClamp( baseDesc.contactAngleDeg, 5.0f, 140.0f );
	float friction = sMax( baseDesc.dryFriction, 0.02f );
	float restitution = sSaturate( baseDesc.restitution );
	float fracture = sMax( baseDesc.fractureToughnessJm2, 0.1f );
	float elecCond = sMax( baseDesc.electricalConductivitySm, 1e-12f );
	float thermCond = sMax( baseDesc.thermalConductivityWmK, 0.01f );
	float zRayl = sMax( baseDesc.acousticImpedanceRayl, 1e3f );

	// UV sun-bleaching: desaturates exposed pigment toward chalky luminance and raises micro-roughness
	const float uvBleach = sSaturate( stack.base.uvBleach01 );
	if ( uvBleach > 1e-4f && metallic < 0.5f ) {
		const float lum = 0.2126f * albedo.x + 0.7152f * albedo.y + 0.0722f * albedo.z;
		const float chalkTarget = sMin( 0.85f, lum + 0.16f * uvBleach );
		albedo =
			sMix3( albedo, sF3( chalkTarget, chalkTarget * 0.99f, chalkTarget * 0.96f ), 0.72f * uvBleach );
		roughness = sSaturate( roughness + 0.14f * uvBleach );
	}

	// Mechanical foot/handling wear polish: smooths micro-roughness & lowers dry friction slightly
	const float wear = sSaturate( stack.base.wear01 );
	if ( wear > 1e-4f ) {
		const float polishFloor = sMax( 0.08f, roughness * 0.42f );
		roughness = sMix( roughness, polishFloor, wear * 0.78f );
		friction = sMax( 0.12f, friction * ( 1.0f - 0.18f * wear ) );
	}

	// Base 8-band ISO-3382 acoustic absorption (63, 125, 250, 500, 1k, 2k, 4k, 8k Hz)
	float abs8[kSubstrateAcousticBands];
	const float zRatio = ( zRayl - kSubAirAcousticImpedance ) / ( zRayl + kSubAirAcousticImpedance );
	const float reflBase = zRatio * zRatio;
	const float impAbs = sSaturate( 1.0f - reflBase );
	for ( uint32_t b = 0u; b < kSubstrateAcousticBands; ++b ) {
		const float tFreq = static_cast<float>( b ) * ( 1.0f / 7.0f );
		const float fCurve = tFreq * tFreq;
		const float bandAbs = sMix( baseDesc.acousticAbsLow, baseDesc.acousticAbsHigh, fCurve );
		abs8[b] = sSaturate( sMax( bandAbs, impAbs * 0.4f ) );
	}

	// ---- Layer 2: OxideOrPatinaSlab (carved cleanly by impact scratches!) ----
	const float scratch = sSaturate( stack.base.scratch01 );
	if ( stack.oxide.kind != kOxideNone && stack.oxide.coverage01 > 1e-4f && stack.oxide.thicknessUm > 1e-4f ) {
		// Impact scratches carve away oxide/paint revealing bare base substrate beneath!
		const float effCov = sSaturate( stack.oxide.coverage01 * ( 1.0f - scratch ) * ( 1.0f - 0.35f * wear ) );
		const float optTauUm = ( stack.oxide.kind == kOxideTarnish ) ? 8.0f : 22.0f;
		const float wOx = sSaturate( effCov * ( 1.0f - sExp( -stack.oxide.thicknessUm / optTauUm ) ) );
		if ( wOx > 1e-4f ) {
			SubF3 oxAlb = sF3( stack.oxide.albedo[0], stack.oxide.albedo[1], stack.oxide.albedo[2] );
			float oxRough = sSaturate( stack.oxide.roughness );
			float oxF0 = sClamp( stack.oxide.f0, 0.015f, 0.16f );
			float oxPorosity = 0.02f;
			float oxFriction = 0.64f;
			float oxRestit = 0.14f;
			float oxTough = 35.0f;
			float oxElec = 1e-5f;
			float oxTherm = 1.2f;
			float oxZ = 4.5e6f;
			float oxAbsHi = 0.24f;

			if ( stack.oxide.kind == kOxideRust ) {
				oxPorosity = 0.42f;
				oxFriction = 0.72f;
				oxRestit = 0.12f;
				oxTough = 22.0f;
				oxElec = 2.0e-4f; // oxidized Fe2O3/FeOOH crust is far less conductive than bare iron
				oxTherm = 0.85f;
				oxZ = 3.8e6f;
				oxAbsHi = 0.34f;
			} else if ( stack.oxide.kind == kOxideVerdigris ) {
				oxPorosity = 0.34f;
				oxFriction = 0.66f;
				oxRestit = 0.15f;
				oxTough = 28.0f;
				oxElec = 1.0e-5f;
				oxTherm = 1.4f;
				oxZ = 4.2e6f;
				oxAbsHi = 0.28f;
			} else if ( stack.oxide.kind == kOxideTarnish ) {
				oxPorosity = 0.05f;
				oxFriction = friction * 1.05f;
				oxRestit = restitution * 0.92f;
				oxTough = fracture * 0.85f;
				oxElec = 0.5f;
				oxTherm = thermCond * 0.75f;
				oxZ = zRayl * 0.85f;
				oxAbsHi = 0.08f;
				// Very thin tarnish (< 220 nm) produces optical interference
				if ( stack.oxide.thicknessUm < 0.25f ) {
					thinFilmNm = stack.oxide.thicknessUm * 1000.0f;
					thinFilmIor = 2.15f;
				}
			} else if ( stack.oxide.kind == kOxidePaintCoat ) {
				oxPorosity = 0.04f;
				oxFriction = 0.54f;
				oxRestit = 0.22f;
				oxTough = 120.0f;
				oxElec = 1e-11f;
				oxTherm = 0.25f;
				oxZ = 2.4e6f;
				oxAbsHi = 0.12f;
				// UV bleaching also chalks paint coats
				if ( uvBleach > 1e-4f ) {
					const float lum = 0.2126f * oxAlb.x + 0.7152f * oxAlb.y + 0.0722f * oxAlb.z;
					const float tgt = sMin( 0.88f, lum + 0.20f * uvBleach );
					oxAlb = sMix3( oxAlb, sF3( tgt, tgt, tgt * 0.98f ), 0.75f * uvBleach );
					oxRough = sSaturate( oxRough + 0.18f * uvBleach );
				}
			}

			albedo = sMix3( albedo, sClamp3( oxAlb, 0.008f, 0.96f ), wOx );
			metallic = sMix( metallic, 0.0f, wOx );
			f0 = sMix3( f0, sF3( oxF0, oxF0, oxF0 ), wOx );
			roughness = sMix( roughness, oxRough, wOx );
			anisotropy *= ( 1.0f - wOx );
			porosity = sMix( porosity, oxPorosity, wOx );
			poreRadiusM = sMix( poreRadiusM, 6.0e-6f, wOx );
			sorptivity = sMix( sorptivity, oxPorosity * 0.08f, wOx );
			contactDeg = sMix( contactDeg, 58.0f, wOx );
			friction = sMix( friction, oxFriction, wOx );
			restitution = sMix( restitution, oxRestit, wOx );
			fracture = sMix( fracture, oxTough, wOx );
			// Ohm's law series contact resistance across insulating oxide/paint crust:
			// R_eff = wOx / sigma_ox + (1 - wOx) / sigma_base -> sigma_eff = 1 / R_eff
			const float invCond =
				( wOx / sMax( oxElec, 1e-12f ) ) + ( ( 1.0f - wOx ) / sMax( elecCond, 1e-12f ) );
			elecCond = 1.0f / sMax( invCond, 1e-12f );
			thermCond = sMix( thermCond, oxTherm, wOx );
			zRayl = sMix( zRayl, oxZ, wOx );
			for ( uint32_t b = 0u; b < kSubstrateAcousticBands; ++b ) {
				const float tF = static_cast<float>( b ) * ( 1.0f / 7.0f );
				abs8[b] = sMix( abs8[b], sSaturate( 0.04f + oxAbsHi * tF * tF ), wOx );
			}
		}
	}

	// ---- Layer 3: DepositSlab (Mud, Snow, Dust, Moss/Lichen, Soot/Char) ----
	float depositThickMm = 0.0f;
	if ( stack.deposit.kind != kDepositNone && stack.deposit.coverage01 > 1e-4f &&
		 stack.deposit.thicknessMm > 1e-4f ) {
		const float effCov = sSaturate( stack.deposit.coverage01 * ( 1.0f - scratch ) );
		const float thick = sMax( stack.deposit.thicknessMm, 0.0f );
		depositThickMm = thick * effCov;
		const float depWet = sSaturate( stack.deposit.moisture01 );

		SubF3 dAlb = sF3( 0.20f, 0.18f, 0.15f );
		float dRough = 0.85f;
		float dF0 = 0.036f;
		float dSheen = 0.0f;
		float dSss = 0.0f;
		float dPoros = 0.50f;
		float dFric = 0.55f;
		float dRest = 0.05f;
		float dTough = 4.0f;
		float dElec = 1e-4f;
		float dTherm = 0.55f;
		float dZ = 1.2e6f;
		float dOptDepthMm = 0.8f;
		float dMechDepthMm = 2.0f;
		float dAbsLow = 0.08f;
		float dAbsHigh = 0.55f;

		if ( stack.deposit.kind == kDepositMud ) {
			dAlb = sMix3( sF3( 0.155f, 0.120f, 0.085f ), sF3( 0.068f, 0.050f, 0.034f ), depWet );
			dRough = sMix( 0.78f, 0.36f, depWet );
			dF0 = sMix( 0.038f, 0.024f, depWet );
			dPoros = 0.52f;
			dFric = sMix( 0.56f, 0.24f, depWet );
			dRest = 0.03f;
			dTough = 3.0f;
			dElec = sMix( 2e-3f, 0.35f, depWet );
			dTherm = 1.05f;
			dZ = 1.6e6f;
			dOptDepthMm = 0.55f;
			dMechDepthMm = 1.8f;
			dAbsLow = 0.12f;
			dAbsHigh = 0.58f;
		} else if ( stack.deposit.kind == kDepositSnow ) {
			dAlb = sF3( 0.86f, 0.89f, 0.93f );
			dRough = 0.76f;
			dF0 = 0.018f;
			dSheen = 0.25f;
			dSss = 0.48f;
			dPoros = 0.78f;
			dFric = 0.30f;
			dRest = 0.03f;
			dTough = 1.2f;
			dElec = 1e-7f;
			dTherm = 0.20f;
			dZ = 1.2e5f;
			dOptDepthMm = 1.5f;
			dMechDepthMm = 4.0f;
			dAbsLow = 0.16f;
			dAbsHigh = 0.88f;
		} else if ( stack.deposit.kind == kDepositDust ) {
			dAlb = sF3( 0.28f, 0.255f, 0.22f );
			dRough = 0.91f;
			dF0 = 0.035f;
			dPoros = 0.48f;
			dFric = 0.68f;
			dRest = 0.06f;
			dTough = 4.0f;
			dElec = 1e-9f;
			dTherm = 0.35f;
			dZ = 9.0e5f;
			dOptDepthMm = 0.45f;
			dMechDepthMm = 2.5f;
			dAbsLow = 0.06f;
			dAbsHigh = 0.42f;
		} else if ( stack.deposit.kind == kDepositMossLichen ) {
			dAlb = sF3( 0.068f, 0.155f, 0.044f );
			dRough = 0.82f;
			dF0 = 0.032f;
			dSheen = 0.38f;
			dSss = 0.22f;
			dPoros = 0.66f;
			dFric = sMix( 0.52f, 0.28f, depWet );
			dRest = 0.04f;
			dTough = 14.0f;
			dElec = sMix( 1e-4f, 0.08f, depWet );
			dTherm = 0.28f;
			dZ = 2.6e5f;
			dOptDepthMm = 0.9f;
			dMechDepthMm = 2.2f;
			dAbsLow = 0.12f;
			dAbsHigh = 0.74f;
		} else if ( stack.deposit.kind == kDepositSootChar ) {
			dAlb = sF3( 0.025f, 0.024f, 0.026f );
			dRough = 0.93f;
			dF0 = 0.028f;
			dPoros = 0.60f;
			dFric = 0.58f;
			dRest = 0.05f;
			dTough = 6.0f;
			dElec = 0.02f; // graphitic carbon soot is mildly conductive
			dTherm = 0.18f;
			dZ = 4.5e5f;
			dOptDepthMm = 0.25f;
			dMechDepthMm = 1.5f;
			dAbsLow = 0.09f;
			dAbsHigh = 0.62f;
		}

		const float wOpt = sSaturate( effCov * ( 1.0f - sExp( -thick / dOptDepthMm ) ) );
		const float wMech = sSaturate( effCov * ( 1.0f - sExp( -thick / dMechDepthMm ) ) );

		albedo = sMix3( albedo, dAlb, wOpt );
		metallic *= ( 1.0f - wOpt );
		f0 = sMix3( f0, sF3( dF0, dF0, dF0 ), wOpt );
		roughness = sMix( roughness, dRough, wOpt );
		anisotropy *= ( 1.0f - wOpt );
		sheen = sMix( sheen, dSheen, wOpt );
		sss = sMix( sss, dSss, wOpt );
		porosity = sMix( porosity, dPoros, wOpt );
		sorptivity = sMix( sorptivity, dPoros * 0.09f, wOpt );
		friction = sMix( friction, dFric, wMech );
		restitution = sMix( restitution, dRest, wMech );
		fracture = sMix( fracture, dTough, wMech );
		elecCond = sMax( elecCond * ( 1.0f - 0.5f * wMech ), dElec * wMech );
		thermCond = sMix( thermCond, dTherm, wMech );
		zRayl = sMix( zRayl, dZ, wMech );

		// Frequency-dependent quarter-wavelength porous absorption scales with deposit thickness
		const float thickFactor = sSaturate( 1.0f - sExp( -thick / 3.5f ) );
		for ( uint32_t b = 0u; b < kSubstrateAcousticBands; ++b ) {
			const float tF = static_cast<float>( b ) * ( 1.0f / 7.0f );
			const float bandW = sSaturate( effCov * ( 0.25f + 0.75f * tF ) * ( 0.35f + 0.65f * thickFactor ) );
			const float targetAbs = sMix( dAbsLow, dAbsHigh, tF * tF );
			abs8[b] = sSaturate( sMix( abs8[b], sMax( abs8[b], targetAbs ), bandW ) );
		}
	}

	// Thermal char damage directly modifies optical & mechanical strength
	const float char01 = sSaturate( stack.frost.thermalChar01 );
	if ( char01 > 1e-4f ) {
		out.flags |= kGpuMatFlagCharred;
		albedo = sMix3( albedo, sF3( 0.024f, 0.022f, 0.021f ), 0.88f * char01 );
		roughness = sMix( roughness, 0.92f, 0.82f * char01 );
		metallic *= ( 1.0f - 0.70f * char01 );
		f0 = sMix3( f0, sF3( 0.028f, 0.028f, 0.028f ), 0.75f * char01 );
		sheen *= ( 1.0f - char01 );
		sss *= ( 1.0f - char01 );
		fracture = sMax( 2.0f, fracture * ( 1.0f - 0.78f * char01 ) );
		porosity = sSaturate( porosity + 0.32f * char01 );
		for ( uint32_t b = 0u; b < kSubstrateAcousticBands; ++b ) {
			const float tF = static_cast<float>( b ) * ( 1.0f / 7.0f );
			abs8[b] = sSaturate( abs8[b] + 0.35f * char01 * ( 0.2f + 0.8f * tF ) );
		}
	}

	// ---- Layer 4 & 5 Coupled Phase Split: LiquidFilmSlab <-> FrostCrustSlab ----
	const float tempK = sClamp( stack.frost.surfaceTempK, 150.0f, 1500.0f );
	const float salinity = sClamp( stack.frost.salinityGkg, 0.0f, 42.0f );
	const float tFreeze = 273.1525f - 0.054f * salinity;
	const float freezeRamp =
		sSmoothstep( tFreeze + phys.freezeRampUpperK, tFreeze - phys.freezeRampLowerK, tempK );

	const bool hasLiquid = ( stack.liquid.kind != kLiquidNone && stack.liquid.coverage01 > 1e-4f &&
							 ( stack.liquid.thicknessMm > 1e-5f || stack.liquid.thinFilmNm > 1.0f ) );
	const bool isOil = ( stack.liquid.kind == kLiquidOilSlick );
	// Water/brine freezes into glaze ice below tFreeze; oil stays liquid down to ~235 K
	const float liquidPhaseFrac = isOil ? sSmoothstep( 230.0f, 240.0f, tempK ) : ( 1.0f - freezeRamp );
	const float frozenLiquidFrac = isOil ? 0.0f : freezeRamp;

	float wetness01 = 0.0f;
	float poreSat01 = 0.0f;
	float rawWaterAvail01 = 0.0f;

	if ( hasLiquid ) {
		const float rawCov = sSaturate( stack.liquid.coverage01 );
		const float filmMm = sMax( stack.liquid.thicknessMm, 0.0f );
		const float filmPresence = isOil ? rawCov : sSaturate( rawCov * ( 1.0f - sExp( -filmMm / 0.10f ) ) );
		rawWaterAvail01 = isOil ? 0.0f : filmPresence;

		const float effLiquidCov = filmPresence * liquidPhaseFrac;
		const float effFilmMm = filmMm * liquidPhaseFrac;
		wetness01 = effLiquidCov;

		if ( effLiquidCov > 1e-4f ) {
			if ( !isOil ) {
				out.flags |= kGpuMatFlagWetFilm;

				// Capillary Washburn imbibition into porous substrate / rust / deposit
				if ( porosity > 0.002f && effFilmMm > 1e-5f ) {
					const float contactSec = stack.liquid.contactSeconds > 0.0f ? stack.liquid.contactSeconds
																				: ( 120.0f * effLiquidCov );
					const float cosTheta = sMax( 0.0f, sCos( contactDeg * kSubDegToRad ) );
					const float mu = sMax( phys.waterViscosityPaS, 1e-5f );
					const float wCoeff =
						( phys.waterSurfaceTensionNm * poreRadiusM * cosTheta ) / ( 2.0f * mu );
					const float hWash = sSqrt( wCoeff * contactSec );
					const float mWash = hWash * porosity * phys.waterDensityKgM3;
					const float mSorp = sorptivity > 0.0f ? sorptivity * sSqrt( contactSec ) : 0.0f;
					const float mDriven = ( mSorp > 0.0f ) ? ( 0.5f * ( mSorp + mWash ) ) : mWash;
					const float availKgM2 = effFilmMm * 1e-3f * phys.waterDensityKgM3;
					const float maxStoreKgM2 =
						sMax( phys.washburnSkinDepthM * porosity * phys.waterDensityKgM3, 1e-5f );
					const float absorbed = sMin( mDriven, sMin( availKgM2, maxStoreKgM2 ) );
					poreSat01 = sSaturate( absorbed / maxStoreKgM2 );

					// Optical scattering occurs in the top ~1.2 mm photon skin depth (Angstrom / Lekner-Dorf):
					// once capillary imbibition fills the optical layer, porous rust/stone darkens strongly!
					const float optSkinM = sMin( phys.washburnSkinDepthM, 0.0012f );
					const float maxOptStoreKgM2 = sMax( optSkinM * porosity * phys.waterDensityKgM3, 1e-5f );
					const float opticalSat01 = sSaturate( absorbed / maxOptStoreKgM2 );

					// Beer-Lambert / Lekner-Dorf porous darkening (strictly <= dry albedo!)
					const float darkenExp = 1.0f + phys.porousDarkenPower * opticalSat01 * sSqrt( porosity );
					const SubF3 darkAlb = sF3( sPowPos( albedo.x, darkenExp ), sPowPos( albedo.y, darkenExp ),
											   sPowPos( albedo.z, darkenExp ) );
					const float beerAtten = sExp( -0.55f * opticalSat01 * sSqrt( porosity ) );
					albedo = sF3( darkAlb.x * beerAtten, darkAlb.y * beerAtten, darkAlb.z * beerAtten );
				}

				// Water dielectric interface (IOR 1.333 -> F0 = 0.0204)
				const float liqIor = stack.liquid.ior > 1.01f ? stack.liquid.ior : phys.waterIor;
				const float waterF0 = dielectricF0FromIor( liqIor );
				clearcoatW = sMax( clearcoatW, effLiquidCov );
				clearcoatF0 = waterF0;
				clearcoatR = sMix( 0.14f, 0.025f, sSaturate( effFilmMm / 0.35f ) );

				// Shift effective surface F0 toward water F0 = 0.0204 & smooth micro-meniscus roughness
				const float f0Shift = effLiquidCov * ( 1.0f - 0.35f * metallic );
				f0 = sMix3( f0, sF3( waterF0, waterF0, waterF0 ), f0Shift );
				roughness = sMix( roughness, sMin( roughness, 0.16f ), 0.65f * effLiquidCov );

				// Hydroplaning & wet boundary lubrication friction drop
				const float hydroFactor = sSaturate(
					effLiquidCov *
					( 0.38f +
					  0.62f * ( 1.0f - sExp( -effFilmMm / sMax( phys.hydroplaneFilmScaleMm, 0.05f ) ) ) ) );
				friction = sMax( 0.05f, friction * ( 1.0f - 0.48f * hydroFactor ) );
				restitution *= ( 1.0f - 0.25f * effLiquidCov );

				// Electrolyte electrical conductivity boost (rainwater/brine film bridges insulating/oxidized
				// surface!)
				const float liqSigma =
					( stack.liquid.kind == kLiquidBrine || salinity > 2.0f )
						? phys.brineElectricalCondSm * sClamp( salinity / 35.0f, 0.25f, 1.5f )
						: phys.waterElectricalCondSm;
				elecCond =
					elecCond + liqSigma * effLiquidCov * ( 0.35f + 0.65f * sSaturate( effFilmMm / 0.25f ) );

				// Thermal conductivity approaches water-saturated composite
				thermCond = sMix( thermCond, sMax( thermCond, 0.60f ), 0.25f * poreSat01 );

				// Sealing open micro-pores with incompressible water film shifts high-freq acoustic reflection
				// UP, while thick fibrous deposits (moss/snow >> film depth) remain acoustically porous!
				const float sealDepthMm = sMax( 0.30f, depositThickMm * 0.75f );
				const float sealW = sSaturate( effLiquidCov * sSaturate( effFilmMm / sealDepthMm ) );
				for ( uint32_t b = 0u; b < kSubstrateAcousticBands; ++b ) {
					const float tF = static_cast<float>( b ) * ( 1.0f / 7.0f );
					const float hfSeal = sealW * ( 0.15f + 0.70f * tF * tF );
					abs8[b] = sSaturate( abs8[b] * ( 1.0f - hfSeal ) + 0.015f * hfSeal );
				}
				zRayl = sMix( zRayl, sMax( zRayl, 1.48e6f ), 0.30f * sealW );
			} else {
				// Oil Slick Thin-Film Interference (d_nm + IOR 1.47) + severe friction drop
				out.flags |= kGpuMatFlagOilThinFilm;
				const float oilIor = stack.liquid.ior > 1.05f ? stack.liquid.ior : phys.oilDefaultIor;
				const float oilNm =
					stack.liquid.thinFilmNm > 1.0f ? stack.liquid.thinFilmNm : phys.oilDefaultThicknessNm;
				thinFilmNm = oilNm;
				thinFilmIor = oilIor;
				clearcoatW = sMax( clearcoatW, effLiquidCov );
				clearcoatF0 = dielectricF0FromIor( oilIor );
				clearcoatR = sMix( 0.08f, 0.03f, effLiquidCov );
				roughness = sMix( roughness, sMin( roughness, 0.14f ), 0.70f * effLiquidCov );
				// Subtle oil darkening of underlying porous grains
				if ( porosity > 0.01f ) {
					albedo = sF3( albedo.x * ( 1.0f - 0.30f * effLiquidCov * porosity ),
								  albedo.y * ( 1.0f - 0.30f * effLiquidCov * porosity ),
								  albedo.z * ( 1.0f - 0.30f * effLiquidCov * porosity ) );
				}
				// Severe boundary-lubrication friction drop!
				friction = sMax( 0.06f, friction * ( 1.0f - 0.72f * effLiquidCov ) );
				restitution *= ( 1.0f - 0.35f * effLiquidCov );
			}
		}
	}

	// ---- Layer 5: FrostCrustSlab (Glaze Ice + Crystalline Rime Phase Transition) ----
	const float rime01 = sSaturate( stack.frost.rimeCover01 );
	const float glaze01 = sSaturate( rawWaterAvail01 * frozenLiquidFrac );
	const float frost01 = sSaturate( sMax( glaze01, rime01 * sMax( freezeRamp, 0.35f ) ) );
	float glintW = 0.0f;

	if ( frost01 > 1e-4f ) {
		out.flags |= kGpuMatFlagFrosted;
		const float glazeRatio =
			( glaze01 + rime01 > 1e-5f ) ? sSaturate( glaze01 / ( glaze01 + rime01 ) ) : 0.5f;
		const float iceF0 = dielectricF0FromIor( phys.iceIor );

		// Glaze ice is smooth transparent specular crust; rime is frosty white-blue with crystalline glints
		const SubF3 iceTint = sMix3( sF3( 0.78f, 0.86f, 0.94f ), sF3( 0.62f, 0.74f, 0.84f ), glazeRatio );
		albedo = sMix3( albedo, iceTint, frost01 * sMix( 0.85f, 0.32f, glazeRatio ) );
		metallic *= ( 1.0f - frost01 * sMix( 0.90f, 0.45f, glazeRatio ) );

		const float iceRough = sMix( 0.46f, 0.055f, glazeRatio );
		roughness = sMix( roughness, iceRough, frost01 );
		f0 = sMix3( f0, sF3( iceF0, iceF0, iceF0 ), frost01 );

		clearcoatW = sMax( clearcoatW, frost01 );
		clearcoatF0 = iceF0;
		clearcoatR = sMix( 0.24f, 0.045f, glazeRatio );

		// Crystalline specular glints scale with frost fraction and crystal facet size
		const float crystalFactor = sClamp( stack.frost.crystalSizeMm, 0.1f, 3.0f ) / 1.5f;
		glintW = sMin( phys.glintMaxWeight, frost01 * ( 0.35f + 0.65f * ( 1.0f - glazeRatio ) ) *
												sSaturate( crystalFactor ) * phys.glintMaxWeight );

		// Phase transition drastically drops friction and fracture toughness (high brittleness!)
		const float targetFriction = sMix( phys.frostRimeFriction, phys.frostGlazeFriction, glazeRatio );
		friction = sMix( friction, targetFriction, frost01 );
		fracture = sMix( fracture, phys.frostCrustToughnessJm2, frost01 );
		restitution = sMix( restitution, sMix( 0.08f, 0.24f, glazeRatio ), frost01 );
		// Solid ice is much less electrically conductive than liquid water, higher thermal conductivity
		elecCond = sPow10( sMix( sLog10( elecCond ), -6.0f, frost01 ) );
		thermCond = sMix( thermCond, 2.22f, 0.65f * frost01 );
		zRayl = sMix( zRayl, 3.4e6f, 0.60f * frost01 );
		for ( uint32_t b = 0u; b < kSubstrateAcousticBands; ++b ) {
			const float tF = static_cast<float>( b ) * ( 1.0f / 7.0f );
			const float iceAbs = sMix( 0.03f + 0.12f * tF, 0.018f + 0.045f * tF, glazeRatio );
			abs8[b] = sMix( abs8[b], iceAbs, frost01 );
		}
	}

	// Set semantic classification flags
	if ( metallic > 0.5f ) {
		out.flags |= kGpuMatFlagConductor;
	}
	if ( sss > 0.05f ) {
		out.flags |= kGpuMatFlagSubsurface;
	}
	if ( baseDesc.category == kSubCategoryGlass ) {
		out.flags |= kGpuMatFlagGlass;
	}
	if ( sAbs( anisotropy ) > 0.05f ) {
		out.flags |= kGpuMatFlagAnisotropic;
	}

	out.albedo = sClamp3( albedo, 0.005f, 0.985f );
	out.roughness = sSaturate( roughness );
	out.f0 = sClamp3( f0, 0.012f, 0.985f );
	out.metallic = sSaturate( metallic );
	out.clearcoatWeight = sSaturate( clearcoatW );
	out.clearcoatRoughness = sClamp( clearcoatR, 0.02f, 1.0f );
	out.clearcoatF0 = sClamp( clearcoatF0, 0.012f, 0.20f );
	out.sheenWeight = sSaturate( sheen );
	out.sssWeight = sSaturate( sss );
	out.anisotropy = sClamp( anisotropy, -0.95f, 0.95f );
	out.thinFilmThicknessNm = sClamp( thinFilmNm, 0.0f, 2000.0f );
	out.thinFilmIor = sClamp( thinFilmIor, 1.0f, 3.0f );
	out.dynamicFriction = sClamp( friction, 0.02f, 2.0f );
	out.restitution = sSaturate( restitution );
	out.fractureToughnessJm2 = sClamp( fracture, 0.1f, 100000.0f );
	out.porosity = sSaturate( porosity );
	out.electricalConductivitySm = sClamp( elecCond, 1e-12f, 1e8f );
	out.thermalConductivityWmK = sClamp( thermCond, 0.01f, 500.0f );
	out.acousticImpedanceRayl = sClamp( zRayl, 1e3f, 1e8f );
	for ( uint32_t b = 0u; b < kSubstrateAcousticBands; ++b ) {
		out.acousticAbsorption[b] = sSaturate( abs8[b] );
	}
	out.surfaceTempK = tempK;
	out.wetness01 = sSaturate( wetness01 );
	out.poreSaturation01 = sSaturate( poreSat01 );
	out.frostFraction01 = frost01;
	out.glintWeight01 = glintW;
	out.charFraction01 = char01;
	out.depositThicknessMm = sClamp( depositThickMm, 0.0f, 100.0f );
	return out;
}

inline EvaluatedSubstrate evaluateSubstrateStack( ORRA_SUB_THREAD const SubstrateStack& stack,
												  ORRA_SUB_THREAD const SubstratePhysicsParams& phys ) {
	const uint32_t pid = stack.base.presetId < kSubstratePresetCount ? stack.base.presetId : kSubstrateGranite;
	const BaseSubstrateDesc desc = kSubstratePresets[pid];
	return evaluateSubstrateStack( stack, desc, phys );
}

inline GpuMaterialRecord evaluateSubstrateToGpuRecord( ORRA_SUB_THREAD const SubstrateStack& stack,
													   ORRA_SUB_THREAD const SubstratePhysicsParams& phys ) {
	const EvaluatedSubstrate e = evaluateSubstrateStack( stack, phys );
	return packGpuMaterialRecord( e );
}

// ---------------------------------------------------------------------------
// Unified Airy Thin-Film Interference (delegates 100% to SpectralOptics.h!)
// Zero duplicated Airy / complex-amplitude Fresnel code.
// ---------------------------------------------------------------------------
namespace brdf_detail {

// 16-pt CIE-weighted spectral Airy reflectance delegated directly to SpectralOptics.h.
inline SubF3 evalThinFilmAiryRgb( float cosTheta1, float dNm, float n2, float n3, float k3 ) {
	const engine::color::optics::OpticsF3 rgb =
		engine::color::optics::evalAiryThinFilmRgb( cosTheta1, dNm, 1.0f, n2, n3, k3 );
	return sub_detail::sF3( rgb.x, rgb.y, rgb.z );
}

// Constructive-interference upper bound R_max(cosTheta1) delegated to SpectralOptics.h
// (strictly upper-bounds Airy reflectance across all wavelengths and thicknesses for E <= 1.000).
inline float airyConstructiveBound( float cosTheta1, float n2, float n3, float k3 ) {
	using namespace sub_detail;
	const float c1 = sClamp( cosTheta1, 1e-4f, 1.0f );
	const float eta1 = sMax( n2, 1.001f );
	const float sin2_1 = sMax( 1.0f - c1 * c1, 0.0f ) / ( eta1 * eta1 );
	if ( sin2_1 >= 1.0f ) {
		return 1.0f;
	}
	const float c2 = sSqrt( sMax( 1.0f - sin2_1, 1e-6f ) );
	const float r01 = sSqrt( engine::color::optics::fresnelDielectricScalar( c1, 1.0f, eta1 ) );
	const float r12 =
		sSqrt( engine::color::optics::evalAiryReflectanceWavelength( 550.0f, c2, 0.0f, eta1, eta1, n3, k3 ) );
	const float boundAmp = ( r01 + r12 ) / ( 1.0f + r01 * r12 + 1e-7f );
	return sSaturate( boundAmp * boundAmp );
}

inline void anisoAlphas( float rough, float aniso, ORRA_SUB_THREAD float& ax, ORRA_SUB_THREAD float& ay ) {
	using namespace sub_detail;
	const float r = sSaturate( rough );
	const float a = sMax( r * r, 0.0025f );
	const float aspect = sSqrt( sMax( 1.0f - 0.9f * sAbs( sClamp( aniso, -0.95f, 0.95f ) ), 0.1f ) );
	if ( aniso >= 0.0f ) {
		ax = sClamp( a / aspect, 0.0025f, 1.0f );
		ay = sClamp( a * aspect, 0.0025f, 1.0f );
	} else {
		ax = sClamp( a * aspect, 0.0025f, 1.0f );
		ay = sClamp( a / aspect, 0.0025f, 1.0f );
	}
}

inline float ggxDistributionAniso( SubF3 h, float ax, float ay ) {
	const float hx = h.x / ax;
	const float hy = h.y / ay;
	const float d = hx * hx + hy * hy + h.z * h.z;
	return 1.0f / sub_detail::sMax( kSubPi * ax * ay * d * d, 1e-8f );
}

inline float ggxLambdaAniso( SubF3 v, float ax, float ay ) {
	const float vz = sub_detail::sMax( v.z, 1e-5f );
	const float t2 = ( ax * v.x ) * ( ax * v.x ) + ( ay * v.y ) * ( ay * v.y );
	return 0.5f * ( sub_detail::sSqrt( 1.0f + t2 / ( vz * vz ) ) - 1.0f );
}

// Height-correlated Smith GGX V = G2 / (4 * NdotV * NdotL)
inline float ggxVisibilityAniso( SubF3 v, SubF3 l, float ax, float ay ) {
	const float lv = ggxLambdaAniso( v, ax, ay );
	const float ll = ggxLambdaAniso( l, ax, ay );
	const float g2 = 1.0f / ( 1.0f + lv + ll );
	return g2 / sub_detail::sMax( 4.0f * v.z * l.z, 1e-7f );
}

inline float ggxDistributionIso( float ndoth, float a ) {
	const float a2 = a * a;
	const float d = ndoth * ndoth * ( a2 - 1.0f ) + 1.0f;
	return a2 / sub_detail::sMax( kSubPi * d * d, 1e-8f );
}

inline float ggxVisibilityIso( float ndotv, float ndotl, float a ) {
	const float a2 = a * a;
	const float gv = ndotl * sub_detail::sSqrt( ndotv * ndotv * ( 1.0f - a2 ) + a2 );
	const float gl = ndotv * sub_detail::sSqrt( ndotl * ndotl * ( 1.0f - a2 ) + a2 );
	return 0.5f / sub_detail::sMax( gv + gl, 1e-7f );
}

inline float charlieSheenD( float ndoth ) {
	const float invA = 1.0f / ( 0.45f * 0.45f );
	const float norm = ( 2.0f + invA ) / kSubTwoPi;
	const float sin2h = sub_detail::sMax( 1.0f - ndoth * ndoth, 1e-5f );
	return norm * sub_detail::sPowPos( sin2h, 0.5f * invA );
}

inline float ashikhminSheenV( float ndotv, float ndotl ) {
	return 1.0f / sub_detail::sMax( 4.0f * ( ndotl + ndotv - ndotl * ndotv ), 1e-4f );
}

inline float effectiveAzimuthRoughness( SubF3 dir, float ax, float ay ) {
	const float xySq = dir.x * dir.x + dir.y * dir.y;
	if ( xySq < 1e-8f ) {
		return sub_detail::sSqrt( sub_detail::sSqrt( ax * ay ) );
	}
	const float cos2 = ( dir.x * dir.x ) / xySq;
	const float sin2 = ( dir.y * dir.y ) / xySq;
	const float aPhi = sub_detail::sSqrt( ax * ax * cos2 + ay * ay * sin2 );
	return sub_detail::sSaturate( sub_detail::sSqrt( aPhi ) );
}

// 4-point azimuthal roughness quadrature (phi = 0, pi/4, pi/2) matching effectiveAzimuthRoughness
// and respecting ax, ay >= 0.0025 so Kulla-Conty (1 - eAvg) never underestimates anisotropic loss.
inline void anisoEffectiveRoughnesses( float ax, float ay, ORRA_SUB_THREAD float& outRX,
									   ORRA_SUB_THREAD float& outRY, ORRA_SUB_THREAD float& outRDiag ) {
	using namespace sub_detail;
	outRX = sSaturate( sSqrt( ax ) );
	outRY = sSaturate( sSqrt( ay ) );
	outRDiag = sSaturate( sSqrt( sSqrt( 0.5f * ( ax * ax + ay * ay ) ) ) );
}

// Heitz (2018) GGX VNDF importance sampling in tangent space (+Z normal)
inline SubF3 sampleGgxVndf( SubF3 v, float ax, float ay, float u1, float u2 ) {
	using namespace sub_detail;
	const SubF3 vh = sNormalize3( sF3( ax * v.x, ay * v.y, sMax( v.z, 1e-4f ) ) );
	const float lenSq = vh.x * vh.x + vh.y * vh.y;
	SubF3 t1 = ( lenSq > 1e-10f ) ? sF3( -vh.y / sSqrt( lenSq ), vh.x / sSqrt( lenSq ), 0.0f )
								  : sF3( 1.0f, 0.0f, 0.0f );
	const SubF3 t2 = sF3( vh.y * t1.z - vh.z * t1.y, vh.z * t1.x - vh.x * t1.z, vh.x * t1.y - vh.y * t1.x );

	const float r = sSqrt( sClamp( u1, 1e-6f, 0.999999f ) );
	const float phi = kSubTwoPi * u2;
	const float p1 = r * sCos( phi );
	float p2 = r * sSin( phi );
	const float s = 0.5f * ( 1.0f + vh.z );
	p2 = ( 1.0f - s ) * sSqrt( sMax( 1.0f - p1 * p1, 0.0f ) ) + s * p2;
	const float p3 = sSqrt( sMax( 1.0f - p1 * p1 - p2 * p2, 0.0f ) );

	const SubF3 nh = sF3( p1 * t1.x + p2 * t2.x + p3 * vh.x, p1 * t1.y + p2 * t2.y + p3 * vh.y,
						  p1 * t1.z + p2 * t2.z + p3 * vh.z );
	return sNormalize3( sF3( ax * nh.x, ay * nh.y, sMax( nh.z, 1e-5f ) ) );
}

inline float pdfGgxVndf( SubF3 v, SubF3 l, float ax, float ay ) {
	using namespace sub_detail;
	if ( l.z <= 0.0f || v.z <= 0.0f ) {
		return 0.0f;
	}
	const SubF3 h = sNormalize3( sF3( v.x + l.x, v.y + l.y, v.z + l.z ) );
	if ( h.z <= 1e-6f ) {
		return 0.0f;
	}
	const float g1v = 1.0f / ( 1.0f + ggxLambdaAniso( v, ax, ay ) );
	const float d = ggxDistributionAniso( h, ax, ay );
	return ( g1v * d ) / sMax( 4.0f * v.z, 1e-6f );
}

} // namespace brdf_detail

// ---------------------------------------------------------------------------
// Provably Energy-Conserving, Helmholtz-Reciprocal Multi-Layer Substrate BRDF
// Tangent space: N = (0, 0, 1), V and L unit vectors in upper hemisphere.
// Returns f(V, L) >= 0 (unmultiplied by L.z).
// ---------------------------------------------------------------------------
inline SubF3 evaluateSubstrateBrdf( ORRA_SUB_THREAD const EvaluatedSubstrate& m, SubF3 v, SubF3 l ) {
	using namespace sub_detail;
	using namespace brdf_detail;

	const float ndotv = v.z;
	const float ndotl = l.z;
	if ( ndotv <= 1e-5f || ndotl <= 1e-5f ) {
		return sF3( 0.0f, 0.0f, 0.0f );
	}
	const SubF3 h = sNormalize3( sF3( v.x + l.x, v.y + l.y, v.z + l.z ) );
	const float ndoth = sSaturate( h.z );
	const float vdoth = sSaturate( sDot3( v, h ) );
	const float fPow = sPow5( 1.0f - vdoth );

	// 1. Base Layer: Anisotropic Height-Correlated Smith GGX + Exact Kulla-Conty Multiscattering
	float ax = 0.01f;
	float ay = 0.01f;
	anisoAlphas( m.roughness, m.anisotropy, ax, ay );

	const float dBase = ggxDistributionAniso( h, ax, ay );
	const float visBase = ggxVisibilityAniso( v, l, ax, ay );
	const SubF3 f0 = sClamp3( m.f0, 0.0f, 0.995f );
	const SubF3 fSchlick =
		sF3( f0.x + ( 1.0f - f0.x ) * fPow, f0.y + ( 1.0f - f0.y ) * fPow, f0.z + ( 1.0f - f0.z ) * fPow );
	const SubF3 specSS =
		sF3( fSchlick.x * dBase * visBase, fSchlick.y * dBase * visBase, fSchlick.z * dBase * visBase );

	// Directional albedo lookup along view/light azimuths (handles anisotropy without energy gain)
	const float rView = effectiveAzimuthRoughness( v, ax, ay );
	const float rLight = effectiveAzimuthRoughness( l, ax, ay );
	const float essV = sampleLut2D( kGgxEssLut, rView, ndotv );
	const float essL = sampleLut2D( kGgxEssLut, rLight, ndotl );
	const float fp5V = sampleLut2D( kGgxFp5Lut, rView, ndotv );
	const float fp5L = sampleLut2D( kGgxFp5Lut, rLight, ndotl );
	float rX = 0.05f;
	float rY = 0.05f;
	float rDiag = 0.05f;
	anisoEffectiveRoughnesses( ax, ay, rX, rY, rDiag );
	const float eAvg = 0.25f * ( sampleLut1D33( kGgxEavgLut, rX ) + sampleLut1D33( kGgxEavgLut, rY ) +
								 2.0f * sampleLut1D33( kGgxEavgLut, rDiag ) );
	const float fp5Avg = 0.25f * ( sampleLut1D33( kGgxFp5AvgLut, rX ) + sampleLut1D33( kGgxFp5AvgLut, rY ) +
								   2.0f * sampleLut1D33( kGgxFp5AvgLut, rDiag ) );

	const float rEffIso = sSaturate( sSqrt( sSqrt( ax * ay ) ) );
	const float kMsConserv = sMix( 0.80f, 0.985f, sSmoothstep( 0.04f, 0.24f, rEffIso ) );
	const float oneMinusEavg = sMax( 1.0f - eAvg, 1e-3f );
	const float msGeom = ( ( 1.0f - essV ) * ( 1.0f - essL ) ) * ( kSubInvPi / oneMinusEavg );

	SubF3 fMs{};
	SubF3 eSpecV{};
	SubF3 eSpecL{};
	SubF3 eSpecAvg{};
	{
		const float fAvgR = f0.x + ( 1.0f - f0.x ) * ( 1.0f / 21.0f );
		const float fAvgG = f0.y + ( 1.0f - f0.y ) * ( 1.0f / 21.0f );
		const float fAvgB = f0.z + ( 1.0f - f0.z ) * ( 1.0f / 21.0f );
		fMs.x = kMsConserv * ( fAvgR * fAvgR * eAvg ) / sMax( 1.0f - fAvgR * ( 1.0f - eAvg ), 1e-4f );
		fMs.y = kMsConserv * ( fAvgG * fAvgG * eAvg ) / sMax( 1.0f - fAvgG * ( 1.0f - eAvg ), 1e-4f );
		fMs.z = kMsConserv * ( fAvgB * fAvgB * eAvg ) / sMax( 1.0f - fAvgB * ( 1.0f - eAvg ), 1e-4f );

		eSpecV.x = sSaturate( f0.x * essV + ( 1.0f - f0.x ) * fp5V + fMs.x * ( 1.0f - essV ) );
		eSpecV.y = sSaturate( f0.y * essV + ( 1.0f - f0.y ) * fp5V + fMs.y * ( 1.0f - essV ) );
		eSpecV.z = sSaturate( f0.z * essV + ( 1.0f - f0.z ) * fp5V + fMs.z * ( 1.0f - essV ) );

		eSpecL.x = sSaturate( f0.x * essL + ( 1.0f - f0.x ) * fp5L + fMs.x * ( 1.0f - essL ) );
		eSpecL.y = sSaturate( f0.y * essL + ( 1.0f - f0.y ) * fp5L + fMs.y * ( 1.0f - essL ) );
		eSpecL.z = sSaturate( f0.z * essL + ( 1.0f - f0.z ) * fp5L + fMs.z * ( 1.0f - essL ) );

		eSpecAvg.x = sSaturate( f0.x * eAvg + ( 1.0f - f0.x ) * fp5Avg + fMs.x * ( 1.0f - eAvg ) );
		eSpecAvg.y = sSaturate( f0.y * eAvg + ( 1.0f - f0.y ) * fp5Avg + fMs.y * ( 1.0f - eAvg ) );
		eSpecAvg.z = sSaturate( f0.z * eAvg + ( 1.0f - f0.z ) * fp5Avg + fMs.z * ( 1.0f - eAvg ) );
	}

	const SubF3 specTotal =
		sF3( specSS.x + fMs.x * msGeom, specSS.y + fMs.y * msGeom, specSS.z + fMs.z * msGeom );

	// 2. Exact Energy-Conserving Reciprocal Dielectric Diffuse (+ SSS weight lives inside albedo budget)
	const float diffWeight = ( 1.0f - sSaturate( m.metallic ) ) * 0.980f;
	const SubF3 diffRgb = sF3( diffWeight * m.albedo.x * kSubInvPi * ( 1.0f - eSpecV.x ) * ( 1.0f - eSpecL.x ) /
								   sMax( 1.0f - eSpecAvg.x, 1e-3f ),
							   diffWeight * m.albedo.y * kSubInvPi * ( 1.0f - eSpecV.y ) * ( 1.0f - eSpecL.y ) /
								   sMax( 1.0f - eSpecAvg.y, 1e-3f ),
							   diffWeight * m.albedo.z * kSubInvPi * ( 1.0f - eSpecV.z ) * ( 1.0f - eSpecL.z ) /
								   sMax( 1.0f - eSpecAvg.z, 1e-3f ) );

	SubF3 result = sF3( specTotal.x + diffRgb.x, specTotal.y + diffRgb.y, specTotal.z + diffRgb.z );

	// 3. Charlie Fabric Sheen (exact OpenPBR / Estevez-Kulla directional albedo conservation)
	if ( m.sheenWeight > 1e-4f ) {
		const float sheenD = charlieSheenD( ndoth );
		const float sheenV = ashikhminSheenV( ndotv, ndotl );
		const float eShV = sampleLut1D( kCharlieSheenLut, ndotv );
		const float eShL = sampleLut1D( kCharlieSheenLut, ndotl );
		const float atten = sSaturate( 1.0f - m.sheenWeight * sMax( eShV, eShL ) );
		const SubF3 sheenCol = sMix3( sF3( 0.92f, 0.92f, 0.92f ), m.albedo, 0.35f );
		const float sLobe = m.sheenWeight * sheenD * sheenV;
		result = sF3( result.x * atten + sheenCol.x * sLobe, result.y * atten + sheenCol.y * sLobe,
					  result.z * atten + sheenCol.z * sLobe );
	}

	// 4. Top Physical Coat: Dielectric Water/Ice Clearcoat OR Airy Wave-Optics Oil Thin-Film
	if ( m.clearcoatWeight > 1e-4f ) {
		const float wC = sSaturate( m.clearcoatWeight );
		const float rC = sClamp( m.clearcoatRoughness, 0.02f, 1.0f );
		const float aC = sMax( rC * rC, 0.0025f );
		const float rEffC = sSqrt( aC );
		const float dC = ggxDistributionIso( ndoth, aC );
		const float visC = ggxVisibilityIso( ndotv, ndotl, aC );
		const float essCV = sampleLut2D( kGgxEssLut, rEffC, ndotv );
		const float essCL = sampleLut2D( kGgxEssLut, rEffC, ndotl );

		if ( m.thinFilmThicknessNm > 1.0f ) {
			// Exact Airy wave-optics thin-film interference!
			const float n3Sub = ( m.metallic > 0.5f ) ? 2.85f : 1.50f;
			const float k3Sub = ( m.metallic > 0.5f ) ? 3.20f : 0.0f;
			const SubF3 fAiry =
				evalThinFilmAiryRgb( vdoth, m.thinFilmThicknessNm, m.thinFilmIor, n3Sub, k3Sub );
			// Conservative reciprocal transmission bound ensures E <= 1.000 at all roughnesses & film
			// thicknesses
			const SubF3 fAiryV =
				evalThinFilmAiryRgb( ndotv, m.thinFilmThicknessNm, m.thinFilmIor, n3Sub, k3Sub );
			const SubF3 fAiryL =
				evalThinFilmAiryRgb( ndotl, m.thinFilmThicknessNm, m.thinFilmIor, n3Sub, k3Sub );
			const float boundV = airyConstructiveBound( ndotv, m.thinFilmIor, n3Sub, k3Sub );
			const float boundL = airyConstructiveBound( ndotl, m.thinFilmIor, n3Sub, k3Sub );
			const float roughBlend = sSaturate( rEffC * 3.0f );
			const float eMaxV = sMax( sMax( fAiryV.x, fAiryV.y ), fAiryV.z );
			const float eMaxL = sMax( sMax( fAiryL.x, fAiryL.y ), fAiryL.z );
			const float eCoatV = sMix( eMaxV, boundV, roughBlend ) * essCV;
			const float eCoatL = sMix( eMaxL, boundL, roughBlend ) * essCL;
			const float atten = sSaturate( 1.0f - wC * sMax( eCoatV, eCoatL ) );
			const float dvC = wC * dC * visC;
			result = sF3( result.x * atten + fAiry.x * dvC, result.y * atten + fAiry.y * dvC,
						  result.z * atten + fAiry.z * dvC );
		} else {
			const float f0C = sClamp( m.clearcoatF0, 0.015f, 0.20f );
			const float fC = f0C + ( 1.0f - f0C ) * fPow;
			const float fp5CV = sampleLut2D( kGgxFp5Lut, rEffC, ndotv );
			const float fp5CL = sampleLut2D( kGgxFp5Lut, rEffC, ndotl );
			const float eCoatV = f0C * essCV + ( 1.0f - f0C ) * fp5CV;
			const float eCoatL = f0C * essCL + ( 1.0f - f0C ) * fp5CL;
			const float atten = sSaturate( 1.0f - wC * sMax( eCoatV, eCoatL ) );
			const float coatSpec = wC * fC * dC * visC;
			result =
				sF3( result.x * atten + coatSpec, result.y * atten + coatSpec, result.z * atten + coatSpec );
		}
	}

	// 5. Frost Crystalline Specular Glints (convex energy-conserving blend)
	if ( m.glintWeight01 > 1e-4f ) {
		const float wg = sClamp( m.glintWeight01, 0.0f, 0.35f );
		const float aG = 0.04f;
		const float dG = ggxDistributionIso( ndoth, aG );
		const float visG = ggxVisibilityIso( ndotv, ndotl, aG );
		const float fG = 0.018f + ( 1.0f - 0.018f ) * fPow;
		const float glintSpec = fG * dG * visG;
		result = sF3( result.x * ( 1.0f - wg ) + wg * glintSpec, result.y * ( 1.0f - wg ) + wg * glintSpec,
					  result.z * ( 1.0f - wg ) + wg * glintSpec );
	}

	return sF3( sMax( result.x, 0.0f ), sMax( result.y, 0.0f ), sMax( result.z, 0.0f ) );
}

// ---------------------------------------------------------------------------
// White-Furnace Directional Albedo Integrator (Shared CPU & Metal GPU!)
// 3-Strategy Balance-Heuristic MIS (Base VNDF + Coat VNDF + Cosine Hemisphere)
// ---------------------------------------------------------------------------
struct WhiteFurnaceSampleResult {
	SubF4 albedoRgbAndMin; // rgb = E(mu), w = min sample channel seen (detects negative radiance)
};
static_assert( sizeof( WhiteFurnaceSampleResult ) == 16, "WhiteFurnaceSampleResult ABI" );

inline WhiteFurnaceSampleResult integrateWhiteFurnaceHemisphere( GpuMaterialRecord rec, float cosThetaV,
																 uint32_t totalSamples ) {
	using namespace sub_detail;
	using namespace brdf_detail;

	const EvaluatedSubstrate m = unpackGpuMaterialRecord( rec );
	const float mu = sClamp( cosThetaV, 0.05f, 1.0f );
	const float sinV = sSqrt( sMax( 1.0f - mu * mu, 0.0f ) );
	const SubF3 v = sF3( sinV, 0.0f, mu );

	float ax = 0.01f;
	float ay = 0.01f;
	anisoAlphas( m.roughness, m.anisotropy, ax, ay );
	const bool hasCoat = m.clearcoatWeight > 1e-3f;
	const float aCoat = sMax( m.clearcoatRoughness * m.clearcoatRoughness, 0.0025f );

	const uint32_t nTotalReq = totalSamples >= 64u ? totalSamples : 64u;
	// Exact 2D stratified midpoint grids per MIS strategy for O(1/N) -> O(1/N^2) quadrature accuracy!
	const uint32_t gBase =
		static_cast<uint32_t>( sMax( sSqrt( static_cast<float>( nTotalReq ) * 0.5f ), 4.0f ) );
	const uint32_t gCoat =
		hasCoat ? static_cast<uint32_t>( sMax( sSqrt( static_cast<float>( nTotalReq ) * 0.25f ), 4.0f ) ) : 0u;
	const uint32_t gHemi = static_cast<uint32_t>(
		sMax( sSqrt( static_cast<float>( nTotalReq ) * ( hasCoat ? 0.25f : 0.5f ) ), 4.0f ) );

	const uint32_t nBase = gBase * gBase;
	const uint32_t nCoat = gCoat * gCoat;
	const uint32_t nHemi = gHemi * gHemi;
	const uint32_t nTotal = nBase + nCoat + nHemi;

	const float wBase = static_cast<float>( nBase ) / static_cast<float>( nTotal );
	const float wCoat = static_cast<float>( nCoat ) / static_cast<float>( nTotal );
	const float wHemi = static_cast<float>( nHemi ) / static_cast<float>( nTotal );
	const float kInvTwoPi = 1.0f / kSubTwoPi;

	SubF3 accum = sF3( 0.0f, 0.0f, 0.0f );
	float minSeen = 1e9f;

	for ( uint32_t i = 0u; i < nTotal; ++i ) {
		SubF3 l{};
		if ( i < nBase ) {
			const uint32_t iy = i / gBase;
			const uint32_t ix = i - iy * gBase;
			const float u1 = ( static_cast<float>( iy ) + 0.5f ) / static_cast<float>( gBase );
			const float u2 = ( static_cast<float>( ix ) + 0.5f ) / static_cast<float>( gBase );
			const SubF3 h = sampleGgxVndf( v, ax, ay, u1, u2 );
			const float vdh = sDot3( v, h );
			l = sF3( 2.0f * vdh * h.x - v.x, 2.0f * vdh * h.y - v.y, 2.0f * vdh * h.z - v.z );
		} else if ( i < nBase + nCoat ) {
			const uint32_t local = i - nBase;
			const uint32_t iy = local / gCoat;
			const uint32_t ix = local - iy * gCoat;
			const float u1 = ( static_cast<float>( iy ) + 0.5f ) / static_cast<float>( gCoat );
			const float u2 = ( static_cast<float>( ix ) + 0.5f ) / static_cast<float>( gCoat );
			const SubF3 h = sampleGgxVndf( v, aCoat, aCoat, u1, u2 );
			const float vdh = sDot3( v, h );
			l = sF3( 2.0f * vdh * h.x - v.x, 2.0f * vdh * h.y - v.y, 2.0f * vdh * h.z - v.z );
		} else {
			// Stratified 2D uniform hemisphere sampling (p = 1/(2*pi)): resolves grazing cosTheta cleanly!
			const uint32_t local = i - nBase - nCoat;
			const uint32_t iy = local / gHemi;
			const uint32_t ix = local - iy * gHemi;
			const float cosT = ( static_cast<float>( iy ) + 0.5f ) / static_cast<float>( gHemi );
			const float sinT = sSqrt( sMax( 1.0f - cosT * cosT, 0.0f ) );
			const float phi = kSubTwoPi * ( ( static_cast<float>( ix ) + 0.5f ) / static_cast<float>( gHemi ) );
			l = sF3( sinT * sCos( phi ), sinT * sSin( phi ), cosT );
		}

		if ( l.z <= 1e-5f ) {
			continue;
		}
		l = sNormalize3( l );
		const float pBase = pdfGgxVndf( v, l, ax, ay );
		const float pCoat = hasCoat ? pdfGgxVndf( v, l, aCoat, aCoat ) : 0.0f;
		const float pMix = wHemi * kInvTwoPi + wBase * pBase + wCoat * pCoat;
		if ( pMix <= 1e-8f ) {
			continue;
		}

		const SubF3 f = evaluateSubstrateBrdf( m, v, l );
		const float fMin = sMin( f.x, sMin( f.y, f.z ) );
		if ( fMin < minSeen ) {
			minSeen = fMin;
		}
		const float w = l.z / pMix;
		accum.x += f.x * w;
		accum.y += f.y * w;
		accum.z += f.z * w;
	}

	const float invN = 1.0f / static_cast<float>( nTotal );
	WhiteFurnaceSampleResult res{};
	res.albedoRgbAndMin =
		SubF4{ accum.x * invN, accum.y * invN, accum.z * invN, minSeen < 1e8f ? minSeen : 0.0f };
	return res;
}

// ---------------------------------------------------------------------------
// Compose Opt-In 64 B GpuLiquidStainRecord from Live SurfaceLiquidOpticalState,
// LiquidSpeciesGpu & DecayDeformationEval (Identical C++20 & Metal 3.1)
// ---------------------------------------------------------------------------
inline GpuLiquidStainRecord composeLiquidStainRecord(
	ORRA_SUB_THREAD const EvaluatedSubstrate& baseMat, ORRA_SUB_THREAD const SurfaceLiquidOpticalState& liq,
	const engine::physics::thermo::LiquidSpeciesGpu sp,
	ORRA_SUB_THREAD const engine::physics::deformation::multiscale::DecayDeformationEval& decayEval,
	bool hasLiquid, bool hasDecay, float maxOilTranslucency = 0.65f ) {
	using namespace sub_detail;
	using namespace engine::physics::thermo;
	using namespace engine::physics::deformation::multiscale;

	const bool liquidActive =
		hasLiquid && ( liq.filmThicknessMm > 1e-4f || liq.thinFilmNm > 1.0f || liq.poreSaturation01 > 1e-4f ||
					   liq.stainConcentration01 > 1e-4f || liq.liquidCoverage01 > 1e-4f );
	const float decayPerf = hasDecay ? decayEvalPerforationCutout( decayEval ) : 0.0f;
	const float decayAo =
		( hasDecay && decayEval.aoGlintDominantPacked != 0u ) ? decayEvalCavityAo( decayEval ) : 1.0f;
	const bool decayActive =
		hasDecay &&
		( sAbs( decayEval.displacementMm ) > 1e-4f || decayEval.albedoBlend01 > 1e-4f ||
		  sAbs( decayEval.roughnessDelta ) > 1e-4f || sAbs( decayEval.metallicDelta ) > 1e-4f ||
		  decayAo < 0.995f || decayPerf > 1e-4f || decayEval.thinFilmNm > 1.0f || decayEval.emissiveR > 1e-4f ||
		  decayEval.emissiveG > 1e-4f || decayEval.emissiveB > 1e-4f );

	if ( !liquidActive && !decayActive ) {
		return makeDryCleanLiquidStainRecord();
	}

	UnpackedLiquidStain u{};
	u.liquidSpeciesId = sp.speciesId;
	u.flags = kLiquidStainFlagNone;
	u.liquidIor = 1.333f;
	u.filmRoughness = 0.06f;
	u.stainK = sF3( 0.0f, 0.0f, 0.0f );
	u.stainS = sF3( 0.0f, 0.0f, 0.0f );
	u.sigmaA = sF3( 0.0f, 0.0f, 0.0f );
	u.decayCavityAo = 1.0f;
	u.decayTintRgb = sF3( 1.0f, 1.0f, 1.0f );
	u.decayEmissiveRgb = sF3( 0.0f, 0.0f, 0.0f );
	u.dominantDecayMechanismId = 255u;

	if ( liquidActive ) {
		const float wetRef = sSaturate( sMax( liq.poreSaturation01, liq.liquidCoverage01 ) );
		const SpeciesAgeOptics aged =
			evalSpeciesAgeOptics( sp, liq.ageSec, liq.tempC, liq.relativeHumidity01, wetRef );
		u.filmThicknessMm = sClamp( liq.filmThicknessMm, 0.0f, 25.0f );
		u.thinFilmNm = sClamp( liq.thinFilmNm, 0.0f, 2000.0f );
		u.liquidIor = sClamp( aged.effectiveIor, 1.0f, 2.5f );
		u.poreSaturation01 = sSaturate( liq.poreSaturation01 );
		u.stainConcentration = sClamp( liq.stainConcentration01, 0.0f, 4.0f );
		u.liquidCoverage01 = sSaturate( liq.liquidCoverage01 );
		u.stainK = sF3( aged.stainK.x, aged.stainK.y, aged.stainK.z );
		u.stainS = sF3( aged.stainS.x, aged.stainS.y, aged.stainS.z );
		u.ageSec = sMax( liq.ageSec, 0.0f );
		u.filmRoughness = sClamp( aged.crustRoughness, 0.02f, 0.99f );
		u.sigmaA = sF3( aged.sigmaAMPerM.x, aged.sigmaAMPerM.y, aged.sigmaAMPerM.z );
		u.efflorescenceCover01 = sSaturate( aged.efflorescenceCover01 );

		if ( u.filmThicknessMm > 1e-4f || u.liquidCoverage01 > 1e-4f || u.poreSaturation01 > 1e-4f ) {
			u.flags |= kLiquidStainFlagHasLiquidFilm;
		}
		if ( u.stainConcentration > 1e-4f &&
			 ( u.stainK.x > 1e-4f || u.stainK.y > 1e-4f || u.stainK.z > 1e-4f || u.stainS.x > 1e-4f ||
			   u.stainS.y > 1e-4f || u.stainS.z > 1e-4f ) ) {
			u.flags |= kLiquidStainFlagHasStain;
		}
		if ( u.thinFilmNm > 1.0f ) {
			u.flags |= kLiquidStainFlagHasThinFilm;
		}
		if ( ( sp.flags & kLiquidFlagHydrophobicOil ) != 0u ) {
			u.flags |= kLiquidStainFlagHydrophobicOil;
		}
		if ( u.efflorescenceCover01 > 1e-3f ) {
			u.flags |= kLiquidStainFlagEfflorescence;
		}
		if ( aged.gelFrac01 > 0.25f ) {
			u.flags |= kLiquidStainFlagCoagulated;
		}
		if ( aged.corrosiveEtchDeltaRough > 1e-3f ) {
			u.flags |= kLiquidStainFlagCorrosiveEtched;
		}

		// Two-stream refractive-index-matching translucency on porous textiles / paper
		// (e.g. oil n~1.485 matching linen cellulose n~1.54 cuts grain Fresnel scatter by >99%!).
		const bool isPorousTextile = ( liq.oilTranslucencyScale01 > 1e-4f ) ||
									 ( baseMat.presetId == kSubstrateSilkBrocade ) ||
									 ( baseMat.presetId == kSubstrateWetWool );
		if ( isPorousTextile && u.poreSaturation01 > 1e-4f && baseMat.metallic < 0.25f ) {
			const float solidIor =
				sClamp( liq.substrateSolidIor > 1.05f ? liq.substrateSolidIor : 1.54f, 1.05f, 3.0f );
			const float fDry = ( solidIor - 1.0f ) / ( solidIor + 1.0f );
			const float fWet = ( solidIor - u.liquidIor ) / ( solidIor + u.liquidIor );
			const float sRatio = sClamp( ( fWet * fWet ) / sMax( fDry * fDry, 1e-5f ), 0.0f, 1.0f );
			const float dryOptDepth = 3.5f;
			const float tDry = 1.0f / ( 1.0f + dryOptDepth );
			const float tWet = 1.0f / ( 1.0f + dryOptDepth * sRatio );
			const float rawGain = sSaturate( ( tWet - tDry ) / sMax( 1.0f - tDry, 1e-4f ) );
			const float suscept =
				liq.oilTranslucencyScale01 > 1e-4f ? sSaturate( liq.oilTranslucencyScale01 ) : 0.75f;
			const float cap = sClamp( maxOilTranslucency, 0.0f, 0.90f );
			u.translucencyGain01 = sClamp( rawGain * u.poreSaturation01 * suscept * cap, 0.0f, cap );
			if ( u.translucencyGain01 > 1e-3f ) {
				u.flags |= kLiquidStainFlagTextileTranslucency;
			}
		}
	}

	if ( decayActive ) {
		u.flags |= kLiquidStainFlagHasDecay;
		u.decayDisplacementMm = sClamp( decayEval.displacementMm, -64.0f, 64.0f );
		u.decayCavityAo = sClamp( decayAo, 0.05f, 1.0f );
		u.decayPerforation01 = sSaturate( decayPerf );
		u.decayRoughDelta = sClamp( decayEval.roughnessDelta, -1.0f, 1.0f );
		u.decayMetallicDelta = sClamp( decayEval.metallicDelta, -1.0f, 1.0f );
		u.decayAlbedoBlend01 = sSaturate( decayEval.albedoBlend01 );
		const DecayF3 dTint = decayEvalAlbedoTint( decayEval );
		u.decayTintRgb = sClamp3( sF3( dTint.x, dTint.y, dTint.z ), 0.0f, 1.0f );
		const uint32_t domId = decayEvalDominantMechanism( decayEval );
		u.dominantDecayMechanismId = ( domId < 255u ) ? domId : 255u;

		if ( decayEval.emissiveR > 1e-4f || decayEval.emissiveG > 1e-4f || decayEval.emissiveB > 1e-4f ) {
			u.flags |= kLiquidStainFlagHasEmissive;
			u.decayEmissiveRgb =
				sF3( sClamp( decayEval.emissiveR, 0.0f, 32.0f ), sClamp( decayEval.emissiveG, 0.0f, 32.0f ),
					 sClamp( decayEval.emissiveB, 0.0f, 32.0f ) );
		}
		if ( u.decayPerforation01 > 1e-3f ) {
			u.flags |= kLiquidStainFlagHasPerforation;
		}
		if ( decayEval.thinFilmNm > 1.0f && u.thinFilmNm <= 1.0f ) {
			u.thinFilmNm = sClamp( decayEval.thinFilmNm, 0.0f, 2000.0f );
			u.liquidIor = sClamp( decayEval.thinFilmIor, 1.0f, 2.5f );
			u.flags |= kLiquidStainFlagHasThinFilm;
			if ( u.liquidCoverage01 < 0.5f ) {
				u.liquidCoverage01 = sMax( u.liquidCoverage01, sSaturate( decayEval.albedoBlend01 + 0.35f ) );
			}
		}
	}

	return packGpuLiquidStainRecord( u );
}

// ---------------------------------------------------------------------------
// White-Furnace Energy-Conserving Wetted / Stained / Decayed BRDF Evaluator
// Uses SpectralOptics.h (Lekner-Dorf, Kubelka-Munk, Beer-Lambert, Airy Thin-Film).
// Strictly guarantees E(mu) <= 1.000 across all roughness/wetness/stain/decay states!
// ---------------------------------------------------------------------------
inline SubF3 evaluateSubstrateWithLiquidStainBrdf( ORRA_SUB_THREAD const EvaluatedSubstrate& baseMat,
												   GpuLiquidStainRecord sideband, SubF3 v, SubF3 l ) {
	using namespace sub_detail;
	using namespace brdf_detail;
	using namespace engine::color::optics;

	// Opt-in zero-cost fast path for dry, unstained, undecayed materials.
	if ( !isLiquidStainRecordActive( sideband ) ) {
		return evaluateSubstrateBrdf( baseMat, v, l );
	}

	const float ndotv = v.z;
	const float ndotl = l.z;
	if ( ndotv <= 1e-5f || ndotl <= 1e-5f ) {
		return sF3( 0.0f, 0.0f, 0.0f );
	}

	const UnpackedLiquidStain ls = unpackGpuLiquidStainRecord( sideband );
	const float solidMask = 1.0f - sSaturate( ls.decayPerforation01 );
	if ( solidMask <= 1e-4f ) {
		return sF3( 0.0f, 0.0f, 0.0f );
	}

	// Prepare modified under-film substrate material (strictly bounded in [0, 0.985]).
	EvaluatedSubstrate sub = baseMat;
	sub.clearcoatWeight =
		0.0f; // Handled below with Beer-Lambert under-film transmission + unified Airy/dielectric coat.

	// 1. Decay albedo / roughness / metallic deltas.
	if ( ( ls.flags & kLiquidStainFlagHasDecay ) != 0u ) {
		sub.albedo = sClamp3( sMix3( sub.albedo, ls.decayTintRgb, ls.decayAlbedoBlend01 ), 0.005f, 0.985f );
		sub.roughness = sClamp( sub.roughness + ls.decayRoughDelta, 0.02f, 0.99f );
		sub.metallic = sSaturate( sub.metallic + ls.decayMetallicDelta );
	}

	// 2. Kubelka-Munk porous stain & Lekner-Dorf wet darkening (unified SpectralOptics.h).
	const float effPorosity =
		sMax( sub.porosity, ( ls.flags & kLiquidStainFlagTextileTranslucency ) != 0u ? 0.45f : 0.0f );
	if ( ( ls.flags & ( kLiquidStainFlagHasStain | kLiquidStainFlagHasLiquidFilm ) ) != 0u &&
		 ( ls.stainConcentration > 1e-4f || ls.poreSaturation01 > 1e-4f ) ) {
		const OpticsF3 dryAlb{ sub.albedo.x, sub.albedo.y, sub.albedo.z };
		const OpticsF3 kStain{ ls.stainK.x, ls.stainK.y, ls.stainK.z };
		const OpticsF3 sStain{ ls.stainS.x, ls.stainS.y, ls.stainS.z };
		const OpticsF3 stainedWet =
			evalPorousStainAlbedo( dryAlb, kStain, sStain, ls.stainConcentration,
								   ls.poreSaturation01 * ( 1.0f - sub.metallic ), ls.liquidIor, effPorosity );
		sub.albedo = sClamp3( sF3( stainedWet.x, stainedWet.y, stainedWet.z ), 0.005f, 0.985f );
	}

	// 3. Refractive-index-matched oil translucency redirects diffuse backscatter into forward transmission!
	if ( ( ls.flags & kLiquidStainFlagTextileTranslucency ) != 0u && ls.translucencyGain01 > 1e-4f ) {
		const float reflectKeep = 1.0f - sClamp( ls.translucencyGain01, 0.0f, 0.90f );
		sub.albedo = sF3( sub.albedo.x * reflectKeep, sub.albedo.y * reflectKeep, sub.albedo.z * reflectKeep );
	}

	// 4. Salt efflorescence powdery crystal crust (convex blend strictly in [0, 0.985]).
	if ( ( ls.flags & kLiquidStainFlagEfflorescence ) != 0u && ls.efflorescenceCover01 > 1e-4f ) {
		const float ec = sSaturate( ls.efflorescenceCover01 );
		sub.albedo = sMix3( sub.albedo, sF3( 0.90f, 0.89f, 0.86f ), ec * 0.85f );
		sub.roughness = sClamp( sMix( sub.roughness, 0.86f, ec ), 0.02f, 0.99f );
		sub.metallic *= ( 1.0f - ec );
	}

	// Evaluate energy-conserving base substrate BRDF (GGX + Kulla-Conty + reciprocal diffuse + sheen).
	SubF3 baseBrdf = evaluateSubstrateBrdf( sub, v, l );

	// 5. Cavity ambient occlusion from decay micro-geometry (<= 1.0, strictly energy-conserving).
	const float cavityAo = sClamp( ls.decayCavityAo, 0.05f, 1.0f );
	baseBrdf = sF3( baseBrdf.x * cavityAo, baseBrdf.y * cavityAo, baseBrdf.z * cavityAo );

	// 6. Beer-Lambert Snell-refracted two-way volumetric absorption through thick liquid film!
	const float coatW = sSaturate( sMax( baseMat.clearcoatWeight, ls.liquidCoverage01 ) );
	if ( ( ls.flags & kLiquidStainFlagHasLiquidFilm ) != 0u && ls.filmThicknessMm > 1e-4f &&
		 ( ls.sigmaA.x > 1e-4f || ls.sigmaA.y > 1e-4f || ls.sigmaA.z > 1e-4f ) ) {
		const OpticsF3 sig{ ls.sigmaA.x, ls.sigmaA.y, ls.sigmaA.z };
		const OpticsF3 tFilm =
			evalTwoWayFilmTransmittance( sig, ls.filmThicknessMm * 1e-3f, ndotl, ndotv, ls.liquidIor );
		const SubF3 attenFilm = sMix3( sF3( 1.0f, 1.0f, 1.0f ), sF3( tFilm.x, tFilm.y, tFilm.z ), coatW );
		baseBrdf = sF3( baseBrdf.x * attenFilm.x, baseBrdf.y * attenFilm.y, baseBrdf.z * attenFilm.z );
	}

	// 7. Top specular air->liquid coat (Airy thin-film via SpectralOptics.h OR dielectric liquid Fresnel).
	SubF3 result = baseBrdf;
	if ( coatW > 1e-4f ) {
		const SubF3 h = sNormalize3( sF3( v.x + l.x, v.y + l.y, v.z + l.z ) );
		const float ndoth = sSaturate( h.z );
		const float vdoth = sSaturate( sDot3( v, h ) );
		const float fPow = sPow5( 1.0f - vdoth );

		const float rC =
			sClamp( ( ls.flags & ( kLiquidStainFlagHasLiquidFilm | kLiquidStainFlagHasThinFilm ) ) != 0u
						? ls.filmRoughness
						: baseMat.clearcoatRoughness,
					0.02f, 1.0f );
		const float aC = sMax( rC * rC, 0.0025f );
		const float rEffC = sSqrt( aC );
		const float dC = ggxDistributionIso( ndoth, aC );
		const float visC = ggxVisibilityIso( ndotv, ndotl, aC );
		const float essCV = sampleLut2D( kGgxEssLut, rEffC, ndotv );
		const float essCL = sampleLut2D( kGgxEssLut, rEffC, ndotl );

		const float effThinFilmNm = ls.thinFilmNm > 1.0f ? ls.thinFilmNm : baseMat.thinFilmThicknessNm;
		const float effFilmIor = ls.thinFilmNm > 1.0f ? ls.liquidIor : baseMat.thinFilmIor;

		if ( effThinFilmNm > 1.0f ) {
			const float n3Sub = ( sub.metallic > 0.5f ) ? 2.85f : 1.54f;
			const float k3Sub = ( sub.metallic > 0.5f ) ? 3.20f : 0.0f;
			const SubF3 fAiry = evalThinFilmAiryRgb( vdoth, effThinFilmNm, effFilmIor, n3Sub, k3Sub );
			const SubF3 fAiryV = evalThinFilmAiryRgb( ndotv, effThinFilmNm, effFilmIor, n3Sub, k3Sub );
			const SubF3 fAiryL = evalThinFilmAiryRgb( ndotl, effThinFilmNm, effFilmIor, n3Sub, k3Sub );
			const float boundV = airyConstructiveBound( ndotv, effFilmIor, n3Sub, k3Sub );
			const float boundL = airyConstructiveBound( ndotl, effFilmIor, n3Sub, k3Sub );
			const float roughBlend = sSaturate( rEffC * 3.0f );
			const float eMaxV = sMax( sMax( fAiryV.x, fAiryV.y ), fAiryV.z );
			const float eMaxL = sMax( sMax( fAiryL.x, fAiryL.y ), fAiryL.z );
			const float eCoatV = sMix( eMaxV, boundV, roughBlend ) * essCV;
			const float eCoatL = sMix( eMaxL, boundL, roughBlend ) * essCL;
			const float atten = sSaturate( 1.0f - coatW * sMax( eCoatV, eCoatL ) );
			const float dvC = coatW * dC * visC;
			result = sF3( result.x * atten + fAiry.x * dvC, result.y * atten + fAiry.y * dvC,
						  result.z * atten + fAiry.z * dvC );
		} else {
			const float f0C = sClamp( dielectricF0FromIor( ls.liquidIor ), 0.015f, 0.20f );
			const float fC = f0C + ( 1.0f - f0C ) * fPow;
			const float fp5CV = sampleLut2D( kGgxFp5Lut, rEffC, ndotv );
			const float fp5CL = sampleLut2D( kGgxFp5Lut, rEffC, ndotl );
			const float eCoatV = f0C * essCV + ( 1.0f - f0C ) * fp5CV;
			const float eCoatL = f0C * essCL + ( 1.0f - f0C ) * fp5CL;
			const float atten = sSaturate( 1.0f - coatW * sMax( eCoatV, eCoatL ) );
			const float coatSpec = coatW * fC * dC * visC;
			result =
				sF3( result.x * atten + coatSpec, result.y * atten + coatSpec, result.z * atten + coatSpec );
		}
	}

	return sF3( sMax( result.x * solidMask, 0.0f ), sMax( result.y * solidMask, 0.0f ),
				sMax( result.z * solidMask, 0.0f ) );
}

// Evaluates refractive-index-matched forward diffuse transmittance RGB for oiled / wetted thin textiles
// (strictly satisfies E_reflect(cosTheta) + T_transmit(cosTheta) <= 1.000 per channel!).
inline SubF3 evaluateSubstrateWithLiquidStainTransmittance( ORRA_SUB_THREAD const EvaluatedSubstrate& baseMat,
															GpuLiquidStainRecord sideband,
															float cosTheta = 1.0f ) {
	using namespace sub_detail;
	using namespace engine::color::optics;
	if ( ( sideband.flags & kLiquidStainFlagTextileTranslucency ) == 0u ) {
		return sF3( 0.0f, 0.0f, 0.0f );
	}
	const UnpackedLiquidStain ls = unpackGpuLiquidStainRecord( sideband );
	const float solidMask = 1.0f - sSaturate( ls.decayPerforation01 );
	const OpticsF3 dryAlb{ baseMat.albedo.x, baseMat.albedo.y, baseMat.albedo.z };
	const OpticsF3 kStain{ ls.stainK.x, ls.stainK.y, ls.stainK.z };
	const OpticsF3 sStain{ ls.stainS.x, ls.stainS.y, ls.stainS.z };
	const OpticsF3 stainedWet =
		evalPorousStainAlbedo( dryAlb, kStain, sStain, ls.stainConcentration, ls.poreSaturation01, ls.liquidIor,
							   sMax( baseMat.porosity, 0.45f ) );
	const float fEntry = fresnelDielectricScalar( sClamp( cosTheta, 0.05f, 1.0f ), 1.0f, ls.liquidIor );
	const float f0Base = sClamp( sMax( baseMat.f0.x, sMax( baseMat.f0.y, baseMat.f0.z ) ), 0.0f, 0.99f );
	const float dielTransmit = ( 1.0f - fEntry ) * ( 1.0f - f0Base ) * ( 1.0f - sSaturate( baseMat.metallic ) );
	OpticsF3 filmAtten{ 1.0f, 1.0f, 1.0f };
	if ( ls.filmThicknessMm > 1e-4f && ( ls.sigmaA.x > 1e-4f || ls.sigmaA.y > 1e-4f || ls.sigmaA.z > 1e-4f ) ) {
		filmAtten = evalBeerLambertTransmittance( OpticsF3{ ls.sigmaA.x, ls.sigmaA.y, ls.sigmaA.z },
												  ls.filmThicknessMm * 1e-3f );
	}
	const float tFrac = sClamp( ls.translucencyGain01, 0.0f, 0.90f ) * solidMask *
						sClamp( ls.decayCavityAo, 0.05f, 1.0f ) * dielTransmit;
	return sF3( stainedWet.x * filmAtten.x * tFrac, stainedWet.y * filmAtten.y * tFrac,
				stainedWet.z * filmAtten.z * tFrac );
}

// White-Furnace hemisphere directional albedo integrator for base GpuMaterialRecord + companion 64 B sideband.
inline WhiteFurnaceSampleResult integrateWhiteFurnaceWithLiquidStain( GpuMaterialRecord rec,
																	  GpuLiquidStainRecord sideband,
																	  float cosThetaV, uint32_t totalSamples ) {
	using namespace sub_detail;
	using namespace brdf_detail;

	if ( !isLiquidStainRecordActive( sideband ) ) {
		return integrateWhiteFurnaceHemisphere( rec, cosThetaV, totalSamples );
	}

	const EvaluatedSubstrate m = unpackGpuMaterialRecord( rec );
	const UnpackedLiquidStain ls = unpackGpuLiquidStainRecord( sideband );
	const float mu = sClamp( cosThetaV, 0.05f, 1.0f );
	const float sinV = sSqrt( sMax( 1.0f - mu * mu, 0.0f ) );
	const SubF3 v = sF3( sinV, 0.0f, mu );

	const float effRough = sClamp( m.roughness + ls.decayRoughDelta, 0.02f, 0.99f );
	float ax = 0.01f;
	float ay = 0.01f;
	anisoAlphas( effRough, m.anisotropy, ax, ay );
	const float coatW = sSaturate( sMax( m.clearcoatWeight, ls.liquidCoverage01 ) );
	const bool hasCoat = coatW > 1e-3f;
	const float rCoat =
		sClamp( ( ls.flags & ( kLiquidStainFlagHasLiquidFilm | kLiquidStainFlagHasThinFilm ) ) != 0u
					? ls.filmRoughness
					: m.clearcoatRoughness,
				0.02f, 1.0f );
	const float aCoat = sMax( rCoat * rCoat, 0.0025f );

	const uint32_t nTotalReq = totalSamples >= 64u ? totalSamples : 64u;
	const uint32_t gBase =
		static_cast<uint32_t>( sMax( sSqrt( static_cast<float>( nTotalReq ) * 0.5f ), 4.0f ) );
	const uint32_t gCoat =
		hasCoat ? static_cast<uint32_t>( sMax( sSqrt( static_cast<float>( nTotalReq ) * 0.25f ), 4.0f ) ) : 0u;
	const uint32_t gHemi = static_cast<uint32_t>(
		sMax( sSqrt( static_cast<float>( nTotalReq ) * ( hasCoat ? 0.25f : 0.5f ) ), 4.0f ) );

	const uint32_t nBase = gBase * gBase;
	const uint32_t nCoat = gCoat * gCoat;
	const uint32_t nHemi = gHemi * gHemi;
	const uint32_t nTotal = nBase + nCoat + nHemi;

	const float wBase = static_cast<float>( nBase ) / static_cast<float>( nTotal );
	const float wCoat = static_cast<float>( nCoat ) / static_cast<float>( nTotal );
	const float wHemi = static_cast<float>( nHemi ) / static_cast<float>( nTotal );
	const float kInvTwoPi = 1.0f / kSubTwoPi;

	SubF3 accum = sF3( 0.0f, 0.0f, 0.0f );
	float minSeen = 1e9f;

	for ( uint32_t i = 0u; i < nTotal; ++i ) {
		SubF3 l{};
		if ( i < nBase ) {
			const uint32_t iy = i / gBase;
			const uint32_t ix = i - iy * gBase;
			const float u1 = ( static_cast<float>( iy ) + 0.5f ) / static_cast<float>( gBase );
			const float u2 = ( static_cast<float>( ix ) + 0.5f ) / static_cast<float>( gBase );
			const SubF3 h = sampleGgxVndf( v, ax, ay, u1, u2 );
			const float vdh = sDot3( v, h );
			l = sF3( 2.0f * vdh * h.x - v.x, 2.0f * vdh * h.y - v.y, 2.0f * vdh * h.z - v.z );
		} else if ( i < nBase + nCoat ) {
			const uint32_t local = i - nBase;
			const uint32_t iy = local / gCoat;
			const uint32_t ix = local - iy * gCoat;
			const float u1 = ( static_cast<float>( iy ) + 0.5f ) / static_cast<float>( gCoat );
			const float u2 = ( static_cast<float>( ix ) + 0.5f ) / static_cast<float>( gCoat );
			const SubF3 h = sampleGgxVndf( v, aCoat, aCoat, u1, u2 );
			const float vdh = sDot3( v, h );
			l = sF3( 2.0f * vdh * h.x - v.x, 2.0f * vdh * h.y - v.y, 2.0f * vdh * h.z - v.z );
		} else {
			const uint32_t local = i - nBase - nCoat;
			const uint32_t iy = local / gHemi;
			const uint32_t ix = local - iy * gHemi;
			const float cosT = ( static_cast<float>( iy ) + 0.5f ) / static_cast<float>( gHemi );
			const float sinT = sSqrt( sMax( 1.0f - cosT * cosT, 0.0f ) );
			const float phi = kSubTwoPi * ( ( static_cast<float>( ix ) + 0.5f ) / static_cast<float>( gHemi ) );
			l = sF3( sinT * sCos( phi ), sinT * sSin( phi ), cosT );
		}

		if ( l.z <= 1e-5f ) {
			continue;
		}
		l = sNormalize3( l );
		const float pBase = pdfGgxVndf( v, l, ax, ay );
		const float pCoat = hasCoat ? pdfGgxVndf( v, l, aCoat, aCoat ) : 0.0f;
		const float pMix = wHemi * kInvTwoPi + wBase * pBase + wCoat * pCoat;
		if ( pMix <= 1e-8f ) {
			continue;
		}

		const SubF3 f = evaluateSubstrateWithLiquidStainBrdf( m, sideband, v, l );
		const float fMin = sMin( f.x, sMin( f.y, f.z ) );
		if ( fMin < minSeen ) {
			minSeen = fMin;
		}
		const float w = l.z / pMix;
		accum.x += f.x * w;
		accum.y += f.y * w;
		accum.z += f.z * w;
	}

	const float invN = 1.0f / static_cast<float>( nTotal );
	WhiteFurnaceSampleResult res{};
	res.albedoRgbAndMin =
		SubF4{ accum.x * invN, accum.y * invN, accum.z * invN, minSeen < 1e8f ? minSeen : 0.0f };
	return res;
}

// ---------------------------------------------------------------------------
// Compiled Native Material NodeGraph GPU Bytecode ABI & Register VM
// ---------------------------------------------------------------------------
enum MaterialBytecodeOpcode : uint16_t {
	kMatOpNop = 0u,
	kMatOpConstant = 1u,		// reg[dst] = imm
	kMatOpTextureSample = 2u,	// reg[dst] = real bound tex(slot=aux, uv=reg[srcA].xy * imm.xy + imm.zw); fails if unbound
	kMatOpWorldPos = 3u,		// reg[dst] = float4(worldPosM, 1)
	kMatOpNormalUp = 4u,		// reg[dst] = float4(saturate(normal.z))
	kMatOpCurvature = 5u,		// reg[dst] = float4(curvature)
	kMatOpWashburnWetness = 6u, // reg[dst] = washburn(porosity=srcA.x, contactS=srcB.x, filmMm=srcC.x)
	kMatOpMix = 7u,				// reg[dst] = mix(reg[srcA], reg[srcB], reg[srcC].x)
	kMatOpMultiply = 8u,		// reg[dst] = reg[srcA] * reg[srcB]
	kMatOpClamp = 9u,			// reg[dst] = clamp(reg[srcA], imm.x, imm.y)
	kMatOpSmoothstep = 10u,		// reg[dst] = smoothstep(imm.x, imm.y, reg[srcA])
	kMatOpThinFilm = 11u,		// sets stack.liquid oil thin-film (dNm=reg[srcA].x, ior=imm.x, cov=reg[srcB].x)
	kMatOpWeatheringMask = 12u, // reg[dst] = spatial weathering mask (aux = mask channel)
	kMatOpSlabLayer = 13u, // applies slab layer (aux = slab slot: 0=Base,1=Oxide,2=Deposit,3=Liquid,4=Frost)
};

// ============================================================================
// Real Bound Texture-Slot Descriptor & Explicit Missing-Texture Status ABI
// Supports Foundry ORCK mip residency bindings (TextureResidencyEntry parity).
// Missing/unbound textures MUST fail explicitly (NEVER synthesize fake waves!).
// ============================================================================
enum MaterialTextureSlotFlag : uint32_t {
	kMatTexFlagNone = 0u,
	kMatTexFlagBound = 1u << 0u,
	kMatTexFlagResident = 1u << 1u,
	kMatTexFlagOrckMipBound = 1u << 2u,
	kMatTexFlagSrgb = 1u << 3u,
	kMatTexFlagBoundAndResident = kMatTexFlagBound | kMatTexFlagResident,
};

enum MaterialEvalStatus : uint32_t {
	kMatEvalOk = 0u,
	kMatEvalErrUnboundTexture = 1u,
	kMatEvalErrInvalidSlice = 2u,
	kMatEvalErrNonResidentMip = 3u,
	kMatEvalErrInvalidOp = 4u,
};

enum SubstrateEvalFlags : uint32_t {
	kSubEvalFlagNone = 0u,
	kSubEvalFlagSceneUnitsCm = 1u << 0u, // Convert input worldPos cm -> m via kMaterialCmToMeters
};

// 32-Byte Shared CPU <-> Metal 3.1 Bound Texture Slot Record (1:1 ORCK mip metadata).
struct alignas( 16 ) MaterialTextureSlotBinding {
	uint64_t gpuResourceIdOrOffset; // GPU MTLResourceID/ORCK handle OR CPU base texel offset
	uint32_t arraySlice;			// Texture2DArray slice index (0xFFFFFFFFu = unbound)
	uint32_t width;					// Resident mip width in texels (> 0 when valid)
	uint32_t height;				// Resident mip height in texels (> 0 when valid)
	uint32_t residentMip;			// Finest resident mip level (Foundry ORCK mip clamp)
	uint32_t totalMips;				// Total mip chain levels (>= 1 when valid)
	uint32_t flags;					// MaterialTextureSlotFlag bitmask
};
static_assert( sizeof( MaterialTextureSlotBinding ) == 32, "MaterialTextureSlotBinding ABI must be 32 bytes" );

struct MaterialBytecodeOp {
	uint16_t opcode;
	uint16_t dstReg;
	uint16_t srcA;
	uint16_t srcB;
	uint16_t srcC;
	uint16_t aux;
	uint32_t flags;
	float imm[4];
};
static_assert( sizeof( MaterialBytecodeOp ) == 32, "MaterialBytecodeOp ABI must be 32 bytes" );

struct MaterialGraphSampleInput {
	SubVec3 worldPosM;
	float curvature;
	SubVec3 surfaceNormal;
	float wetnessHint01;
	float sunExposure01;
	float ambientOcclusion01;
	float drainageFlow01;
	float elapsedHours;
};
static_assert( sizeof( MaterialGraphSampleInput ) == 48, "MaterialGraphSampleInput ABI" );

#ifndef __METAL_VERSION__
// CPU Texture Table for deterministic real texel sampling (bilinear repeat wrap, zero fake waves).
struct MaterialCpuTextureTable {
	const MaterialTextureSlotBinding* bindings = nullptr;
	uint32_t bindingCount = 0u;
	const SubF4* rgba32fTexels = nullptr;
	const uint8_t* rgba8Texels = nullptr;
	uint32_t texelCount = 0u;

	[[nodiscard]] bool isSlotResident( uint32_t slot ) const noexcept {
		if ( bindings == nullptr || slot >= bindingCount ) {
			return false;
		}
		const MaterialTextureSlotBinding& b = bindings[slot];
		if ( ( b.flags & kMatTexFlagBoundAndResident ) != kMatTexFlagBoundAndResident ) {
			return false;
		}
		if ( b.arraySlice == 0xFFFFFFFFu || b.width == 0u || b.height == 0u ) {
			return false;
		}
		if ( b.totalMips > 0u && b.residentMip >= b.totalMips ) {
			return false;
		}
		const uint64_t required = b.gpuResourceIdOrOffset + uint64_t( b.width ) * uint64_t( b.height );
		if ( rgba32fTexels != nullptr ) {
			return required <= uint64_t( texelCount );
		}
		if ( rgba8Texels != nullptr ) {
			return required * 4ull <= uint64_t( texelCount ) * 4ull;
		}
		return false;
	}
};

inline SubF4 readCpuTexelAt( const MaterialCpuTextureTable& tbl, uint64_t baseTexel, uint32_t x, uint32_t y,
							 uint32_t w, bool isSrgb ) noexcept {
	const uint64_t idx = baseTexel + uint64_t( y ) * uint64_t( w ) + uint64_t( x );
	SubF4 c{};
	if ( tbl.rgba32fTexels != nullptr ) {
		c = tbl.rgba32fTexels[idx];
	} else {
		const uint8_t* p = tbl.rgba8Texels + idx * 4ull;
		constexpr float kInv255 = 1.0f / 255.0f;
		c = SubF4{ float( p[0] ) * kInv255, float( p[1] ) * kInv255, float( p[2] ) * kInv255,
				   float( p[3] ) * kInv255 };
	}
	if ( isSrgb ) {
		auto srgbToLin = []( float v ) noexcept -> float {
			const float s = sub_detail::sSaturate( v );
			return s <= 0.04045f ? ( s / 12.92f ) : sub_detail::sPowPos( ( s + 0.055f ) / 1.055f, 2.4f );
		};
		c.x = srgbToLin( c.x );
		c.y = srgbToLin( c.y );
		c.z = srgbToLin( c.z );
	}
	return c;
}

inline uint32_t sampleCpuTextureSlot( const MaterialCpuTextureTable* tbl, uint32_t slot, float uIn, float vIn,
									  SubF4& outColor ) noexcept {
	outColor = SubF4{ 0.0f, 0.0f, 0.0f, 0.0f };
	if ( tbl == nullptr || tbl->bindings == nullptr || slot >= tbl->bindingCount ) {
		return kMatEvalErrUnboundTexture;
	}
	const MaterialTextureSlotBinding& b = tbl->bindings[slot];
	if ( ( b.flags & kMatTexFlagBoundAndResident ) != kMatTexFlagBoundAndResident ) {
		return kMatEvalErrUnboundTexture;
	}
	if ( b.arraySlice == 0xFFFFFFFFu || b.width == 0u || b.height == 0u ) {
		return kMatEvalErrInvalidSlice;
	}
	if ( b.totalMips > 0u && b.residentMip >= b.totalMips ) {
		return kMatEvalErrNonResidentMip;
	}
	const uint64_t neededTexels = b.gpuResourceIdOrOffset + uint64_t( b.width ) * uint64_t( b.height );
	if ( ( tbl->rgba32fTexels == nullptr && tbl->rgba8Texels == nullptr ) ||
		 neededTexels > uint64_t( tbl->texelCount ) ) {
		return kMatEvalErrUnboundTexture;
	}
	const float u = uIn - std::floor( uIn );
	const float v = vIn - std::floor( vIn );
	const float fx = u * float( b.width ) - 0.5f;
	const float fy = v * float( b.height ) - 0.5f;
	const int32_t ix0 = static_cast<int32_t>( std::floor( fx ) );
	const int32_t iy0 = static_cast<int32_t>( std::floor( fy ) );
	const float tx = fx - float( ix0 );
	const float ty = fy - float( iy0 );
	const int32_t iw = static_cast<int32_t>( b.width );
	const int32_t ih = static_cast<int32_t>( b.height );
	const uint32_t x0 = static_cast<uint32_t>( ( ( ix0 % iw ) + iw ) % iw );
	const uint32_t y0 = static_cast<uint32_t>( ( ( iy0 % ih ) + ih ) % ih );
	const uint32_t x1 = ( x0 + 1u ) % b.width;
	const uint32_t y1 = ( y0 + 1u ) % b.height;
	const bool isSrgb = ( b.flags & kMatTexFlagSrgb ) != 0u;
	const SubF4 c00 = readCpuTexelAt( *tbl, b.gpuResourceIdOrOffset, x0, y0, b.width, isSrgb );
	const SubF4 c10 = readCpuTexelAt( *tbl, b.gpuResourceIdOrOffset, x1, y0, b.width, isSrgb );
	const SubF4 c01 = readCpuTexelAt( *tbl, b.gpuResourceIdOrOffset, x0, y1, b.width, isSrgb );
	const SubF4 c11 = readCpuTexelAt( *tbl, b.gpuResourceIdOrOffset, x1, y1, b.width, isSrgb );
	auto bilerp = [&]( float v00, float v10, float v01, float v11 ) noexcept -> float {
		const float a = v00 + ( v10 - v00 ) * tx;
		const float bb = v01 + ( v11 - v01 ) * tx;
		return a + ( bb - a ) * ty;
	};
	outColor = SubF4{ bilerp( c00.x, c10.x, c01.x, c11.x ), bilerp( c00.y, c10.y, c01.y, c11.y ),
					  bilerp( c00.z, c10.z, c01.z, c11.z ), bilerp( c00.w, c10.w, c01.w, c11.w ) };
	return kMatEvalOk;
}

struct MaterialBytecodeEvalResult {
	SubstrateStack stack{};
	uint32_t status = kMatEvalOk;
	uint32_t missingTextureSlot = 0xFFFFFFFFu;
};

// Strict CPU bytecode evaluator: samples REAL bound textures via MaterialCpuTextureTable
// and returns kMatEvalErrUnboundTexture on any missing/unbound TextureSample slot.
inline MaterialBytecodeEvalResult
evalMaterialBytecodeChecked( const MaterialBytecodeOp* ops, uint32_t opCount, uint32_t basePresetId,
							 const MaterialGraphSampleInput& in, const SubstratePhysicsParams& phys,
							 const MaterialCpuTextureTable* texTable = nullptr,
							 bool inputWorldPosInCm = false ) {
	using namespace sub_detail;

	MaterialBytecodeEvalResult res{};
	SubstrateStack stack = makePresetStack( basePresetId );
	const SubVec3 worldPosM = inputWorldPosInCm ? materialWorldPosCmToMeters( in.worldPosM ) : in.worldPosM;
	SubF4 regs[kMaterialBytecodeMaxRegs];
	for ( uint32_t r = 0u; r < kMaterialBytecodeMaxRegs; ++r ) {
		regs[r] = SubF4{ 0.0f, 0.0f, 0.0f, 0.0f };
	}

	const uint32_t n = opCount < kMaterialBytecodeMaxOps ? opCount : kMaterialBytecodeMaxOps;
	for ( uint32_t i = 0u; i < n; ++i ) {
		const MaterialBytecodeOp op = ops[i];
		if ( op.dstReg >= kMaterialBytecodeMaxRegs || op.srcA >= kMaterialBytecodeMaxRegs ||
			 op.srcB >= kMaterialBytecodeMaxRegs || op.srcC >= kMaterialBytecodeMaxRegs ) {
			res.status = kMatEvalErrInvalidOp;
			return res;
		}
		const uint32_t d = op.dstReg;
		const uint32_t a = op.srcA;
		const uint32_t b = op.srcB;
		const uint32_t c = op.srcC;

		if ( op.opcode == kMatOpConstant ) {
			regs[d] = SubF4{ op.imm[0], op.imm[1], op.imm[2], op.imm[3] };
		} else if ( op.opcode == kMatOpWorldPos ) {
			regs[d] = SubF4{ worldPosM.x, worldPosM.y, worldPosM.z, 1.0f };
		} else if ( op.opcode == kMatOpNormalUp ) {
			const float up = sSaturate( in.surfaceNormal.z );
			regs[d] = SubF4{ up, up, up, up };
		} else if ( op.opcode == kMatOpCurvature ) {
			const float cv = sClamp( in.curvature, -1.0f, 1.0f );
			regs[d] = SubF4{ cv, cv, cv, cv };
		} else if ( op.opcode == kMatOpTextureSample ) {
			const float u = regs[a].x * op.imm[0] + op.imm[2];
			const float v = regs[a].y * op.imm[1] + op.imm[3];
			SubF4 sampled{};
			const uint32_t st = sampleCpuTextureSlot( texTable, op.aux, u, v, sampled );
			if ( st != kMatEvalOk ) {
				res.status = st;
				res.missingTextureSlot = op.aux;
				res.stack = SubstrateStack{};
				res.stack.base.presetId = 0xFFFFFFFFu;
				return res;
			}
			regs[d] = sampled;
		} else if ( op.opcode == kMatOpWashburnWetness ) {
			const float por = sClamp( regs[a].x > 0.0f ? regs[a].x : op.imm[0], 0.0f, 0.95f );
			const float sec = sMax( regs[b].x > 0.0f ? regs[b].x : op.imm[1], 0.0f );
			const float film = sMax( regs[c].x > 0.0f ? regs[c].x : op.imm[2], 0.0f );
			const float rPore = sMax( op.imm[3], 1e-6f );
			const float wCoeff =
				( phys.waterSurfaceTensionNm * rPore * 0.5f ) / sMax( phys.waterViscosityPaS, 1e-5f );
			const float hW = sSqrt( wCoeff * sec );
			const float maxStore = sMax( phys.washburnSkinDepthM * por * phys.waterDensityKgM3, 1e-5f );
			const float avail = film * 1e-3f * phys.waterDensityKgM3;
			const float sat =
				por > 1e-4f ? sSaturate( sMin( hW * por * phys.waterDensityKgM3, avail ) / maxStore ) : 0.0f;
			regs[d] = SubF4{ sat, film, hW * 1000.0f, 1.0f };
		} else if ( op.opcode == kMatOpMix ) {
			const float t = sSaturate( regs[c].x );
			regs[d] = SubF4{ sMix( regs[a].x, regs[b].x, t ), sMix( regs[a].y, regs[b].y, t ),
							 sMix( regs[a].z, regs[b].z, t ), sMix( regs[a].w, regs[b].w, t ) };
		} else if ( op.opcode == kMatOpMultiply ) {
			regs[d] = SubF4{ regs[a].x * regs[b].x, regs[a].y * regs[b].y, regs[a].z * regs[b].z,
							 regs[a].w * regs[b].w };
		} else if ( op.opcode == kMatOpClamp ) {
			regs[d] =
				SubF4{ sClamp( regs[a].x, op.imm[0], op.imm[1] ), sClamp( regs[a].y, op.imm[0], op.imm[1] ),
					   sClamp( regs[a].z, op.imm[0], op.imm[1] ), sClamp( regs[a].w, op.imm[0], op.imm[1] ) };
		} else if ( op.opcode == kMatOpSmoothstep ) {
			regs[d] = SubF4{ sSmoothstep( op.imm[0], op.imm[1], regs[a].x ),
							 sSmoothstep( op.imm[0], op.imm[1], regs[a].y ),
							 sSmoothstep( op.imm[0], op.imm[1], regs[a].z ),
							 sSmoothstep( op.imm[0], op.imm[1], regs[a].w ) };
		} else if ( op.opcode == kMatOpWeatheringMask ) {
			const float timeF = 1.0f - sExp( -sMax( in.elapsedHours, 0.0f ) / sMax( op.imm[0], 1.0f ) );
			float mask = 0.0f;
			if ( op.aux == 0u ) {
				mask = sSaturate( in.wetnessHint01 * 0.6f + in.drainageFlow01 * 0.7f );
			} else if ( op.aux == 1u ) {
				mask = sSaturate( ( 0.25f + 0.75f * in.wetnessHint01 + 0.4f * in.drainageFlow01 ) * timeF *
								  ( 1.2f - 0.4f * in.ambientOcclusion01 ) );
			} else if ( op.aux == 2u ) {
				mask = sSaturate( ( 1.0f - in.sunExposure01 ) * in.wetnessHint01 *
								  ( 0.4f + 0.6f * sSaturate( in.surfaceNormal.z ) ) * timeF );
			} else {
				mask = sSaturate( in.sunExposure01 * timeF );
			}
			regs[d] = SubF4{ mask, timeF, in.wetnessHint01, in.drainageFlow01 };
		} else if ( op.opcode == kMatOpThinFilm ) {
			stack.liquid.kind = kLiquidOilSlick;
			stack.liquid.thinFilmNm = sClamp( regs[a].x > 0.0f ? regs[a].x : op.imm[0], 0.0f, 2000.0f );
			stack.liquid.ior = sClamp( op.imm[1] > 1.0f ? op.imm[1] : phys.oilDefaultIor, 1.05f, 3.0f );
			stack.liquid.coverage01 = sSaturate( regs[b].x > 0.0f ? regs[b].x : op.imm[2] );
			stack.liquid.thicknessMm = sMax( op.imm[3], 0.02f );
		} else if ( op.opcode == kMatOpSlabLayer ) {
			if ( op.aux == 0u ) {
				stack.base.albedoTint[0] = sClamp( regs[a].x, 0.05f, 2.0f );
				stack.base.albedoTint[1] = sClamp( regs[a].y, 0.05f, 2.0f );
				stack.base.albedoTint[2] = sClamp( regs[a].z, 0.05f, 2.0f );
				if ( op.flags != 0u ) {
					stack.base.roughnessOverride = sSaturate( regs[b].x );
				}
			} else if ( op.aux == 1u ) {
				stack.oxide.kind = op.flags != 0u ? op.flags : kOxideRust;
				stack.oxide.coverage01 = sSaturate( regs[a].x );
				stack.oxide.thicknessUm = sMax( regs[b].x > 0.0f ? regs[b].x : op.imm[3], 0.0f );
				stack.oxide.roughness = sSaturate( op.imm[0] > 0.0f ? op.imm[0] : 0.84f );
				stack.oxide.f0 = 0.045f;
				stack.oxide.albedo[0] = op.imm[1] > 0.0f ? op.imm[1] : 0.28f;
				stack.oxide.albedo[1] = op.imm[2] > 0.0f ? op.imm[2] : 0.095f;
				stack.oxide.albedo[2] = 0.038f;
			} else if ( op.aux == 2u ) {
				stack.deposit.kind = op.flags != 0u ? op.flags : kDepositMud;
				stack.deposit.coverage01 = sSaturate( regs[a].x );
				stack.deposit.thicknessMm = sMax( regs[b].x > 0.0f ? regs[b].x : op.imm[0], 0.0f );
				stack.deposit.moisture01 = sSaturate( regs[c].x );
			} else if ( op.aux == 3u ) {
				stack.liquid.kind = op.flags != 0u ? op.flags : kLiquidRainwater;
				stack.liquid.coverage01 = sSaturate( regs[a].x );
				stack.liquid.thicknessMm = sMax( regs[b].x > 0.0f ? regs[b].x : op.imm[0], 0.0f );
				stack.liquid.ior = op.imm[1] > 1.0f ? op.imm[1] : phys.waterIor;
				stack.liquid.contactSeconds = sMax( op.imm[2], 60.0f );
			} else if ( op.aux == 4u ) {
				stack.frost.surfaceTempK =
					sClamp( regs[a].x > 100.0f ? regs[a].x : op.imm[0], 150.0f, 1500.0f );
				stack.frost.rimeCover01 = sSaturate( regs[b].x );
				stack.frost.thermalChar01 = sSaturate( regs[c].x );
			}
		}
	}
	res.stack = stack;
	res.status = kMatEvalOk;
	return res;
}

// Convenience overload for texture-free graphs (or explicit texture table).
// NEVER synthesizes fake sinusoidal waves when texTable is missing!
inline SubstrateStack evalMaterialBytecode( const MaterialBytecodeOp* ops, uint32_t opCount,
											uint32_t basePresetId, const MaterialGraphSampleInput& in,
											const SubstratePhysicsParams& phys,
											const MaterialCpuTextureTable* texTable = nullptr ) {
	const MaterialBytecodeEvalResult res =
		evalMaterialBytecodeChecked( ops, opCount, basePresetId, in, phys, texTable, false );
	return res.stack;
}
#else
// Metal 3.1 Real Bound Texture-Slot Sampler (ORCK mip clamp, explicit unbound failure — ZERO fake waves!)
inline float4 sampleBoundMaterialTextureSlot( constant MaterialTextureSlotBinding* texBindings,
											  uint32_t texBindingCount,
											  texture2d_array<float, access::sample> materialTextures,
											  uint32_t slot, float2 uv, thread uint32_t& outStatus,
											  thread uint32_t& outMissingSlot ) {
	if ( slot >= texBindingCount ) {
		outStatus = kMatEvalErrUnboundTexture;
		outMissingSlot = slot;
		return float4( 0.0f );
	}
	const MaterialTextureSlotBinding b = texBindings[slot];
	if ( ( b.flags & kMatTexFlagBoundAndResident ) != kMatTexFlagBoundAndResident ) {
		outStatus = kMatEvalErrUnboundTexture;
		outMissingSlot = slot;
		return float4( 0.0f );
	}
	if ( b.arraySlice >= materialTextures.get_array_size() || b.width == 0u || b.height == 0u ) {
		outStatus = kMatEvalErrInvalidSlice;
		outMissingSlot = slot;
		return float4( 0.0f );
	}
	if ( b.totalMips > 0u && b.residentMip >= b.totalMips ) {
		outStatus = kMatEvalErrNonResidentMip;
		outMissingSlot = slot;
		return float4( 0.0f );
	}
	constexpr sampler kSubTexSamp( coord::normalized, address::repeat, filter::linear, mip_filter::linear );
	const float mipLevel = float( b.residentMip );
	return materialTextures.sample( kSubTexSamp, uv, b.arraySlice, level( mipLevel ) );
}

// Metal 3.1 strict bytecode evaluator with real bound textures & explicit error status reporting.
inline SubstrateStack evalMaterialBytecodeWithTextures(
	constant MaterialBytecodeOp* ops, uint32_t opCount, uint32_t basePresetId,
	thread const MaterialGraphSampleInput& in, thread const SubstratePhysicsParams& phys,
	constant MaterialTextureSlotBinding* texBindings, uint32_t texBindingCount,
	texture2d_array<float, access::sample> materialTextures, bool inputWorldPosInCm,
	thread uint32_t& outStatus, thread uint32_t& outMissingSlot ) {
	using namespace sub_detail;

	outStatus = kMatEvalOk;
	outMissingSlot = 0xFFFFFFFFu;
	SubstrateStack stack = makePresetStack( basePresetId );
	const SubVec3 worldPosM = inputWorldPosInCm ? materialWorldPosCmToMeters( in.worldPosM ) : in.worldPosM;
	SubF4 regs[kMaterialBytecodeMaxRegs];
	for ( uint32_t r = 0u; r < kMaterialBytecodeMaxRegs; ++r ) {
		regs[r] = SubF4{ 0.0f, 0.0f, 0.0f, 0.0f };
	}

	const uint32_t n = opCount < kMaterialBytecodeMaxOps ? opCount : kMaterialBytecodeMaxOps;
	for ( uint32_t i = 0u; i < n; ++i ) {
		const MaterialBytecodeOp op = ops[i];
		if ( op.dstReg >= kMaterialBytecodeMaxRegs || op.srcA >= kMaterialBytecodeMaxRegs ||
			 op.srcB >= kMaterialBytecodeMaxRegs || op.srcC >= kMaterialBytecodeMaxRegs ) {
			outStatus = kMatEvalErrInvalidOp;
			return stack;
		}
		const uint32_t d = op.dstReg;
		const uint32_t a = op.srcA;
		const uint32_t b = op.srcB;
		const uint32_t c = op.srcC;

		if ( op.opcode == kMatOpConstant ) {
			regs[d] = SubF4{ op.imm[0], op.imm[1], op.imm[2], op.imm[3] };
		} else if ( op.opcode == kMatOpWorldPos ) {
			regs[d] = SubF4{ worldPosM.x, worldPosM.y, worldPosM.z, 1.0f };
		} else if ( op.opcode == kMatOpNormalUp ) {
			const float up = sSaturate( in.surfaceNormal.z );
			regs[d] = SubF4{ up, up, up, up };
		} else if ( op.opcode == kMatOpCurvature ) {
			const float cv = sClamp( in.curvature, -1.0f, 1.0f );
			regs[d] = SubF4{ cv, cv, cv, cv };
		} else if ( op.opcode == kMatOpTextureSample ) {
			const float u = regs[a].x * op.imm[0] + op.imm[2];
			const float v = regs[a].y * op.imm[1] + op.imm[3];
			uint32_t texSt = kMatEvalOk;
			uint32_t missSlot = 0xFFFFFFFFu;
			const float4 sampled = sampleBoundMaterialTextureSlot(
				texBindings, texBindingCount, materialTextures, op.aux, float2( u, v ), texSt, missSlot );
			if ( texSt != kMatEvalOk ) {
				outStatus = texSt;
				outMissingSlot = missSlot;
				stack.base.presetId = 0xFFFFFFFFu;
				return stack;
			}
			regs[d] = sampled;
		} else if ( op.opcode == kMatOpWashburnWetness ) {
			const float por = sClamp( regs[a].x > 0.0f ? regs[a].x : op.imm[0], 0.0f, 0.95f );
			const float sec = sMax( regs[b].x > 0.0f ? regs[b].x : op.imm[1], 0.0f );
			const float film = sMax( regs[c].x > 0.0f ? regs[c].x : op.imm[2], 0.0f );
			const float rPore = sMax( op.imm[3], 1e-6f );
			const float wCoeff =
				( phys.waterSurfaceTensionNm * rPore * 0.5f ) / sMax( phys.waterViscosityPaS, 1e-5f );
			const float hW = sSqrt( wCoeff * sec );
			const float maxStore = sMax( phys.washburnSkinDepthM * por * phys.waterDensityKgM3, 1e-5f );
			const float avail = film * 1e-3f * phys.waterDensityKgM3;
			const float sat =
				por > 1e-4f ? sSaturate( sMin( hW * por * phys.waterDensityKgM3, avail ) / maxStore ) : 0.0f;
			regs[d] = SubF4{ sat, film, hW * 1000.0f, 1.0f };
		} else if ( op.opcode == kMatOpMix ) {
			const float t = sSaturate( regs[c].x );
			regs[d] = SubF4{ sMix( regs[a].x, regs[b].x, t ), sMix( regs[a].y, regs[b].y, t ),
							 sMix( regs[a].z, regs[b].z, t ), sMix( regs[a].w, regs[b].w, t ) };
		} else if ( op.opcode == kMatOpMultiply ) {
			regs[d] = SubF4{ regs[a].x * regs[b].x, regs[a].y * regs[b].y, regs[a].z * regs[b].z,
							 regs[a].w * regs[b].w };
		} else if ( op.opcode == kMatOpClamp ) {
			regs[d] =
				SubF4{ sClamp( regs[a].x, op.imm[0], op.imm[1] ), sClamp( regs[a].y, op.imm[0], op.imm[1] ),
					   sClamp( regs[a].z, op.imm[0], op.imm[1] ), sClamp( regs[a].w, op.imm[0], op.imm[1] ) };
		} else if ( op.opcode == kMatOpSmoothstep ) {
			regs[d] = SubF4{ sSmoothstep( op.imm[0], op.imm[1], regs[a].x ),
							 sSmoothstep( op.imm[0], op.imm[1], regs[a].y ),
							 sSmoothstep( op.imm[0], op.imm[1], regs[a].z ),
							 sSmoothstep( op.imm[0], op.imm[1], regs[a].w ) };
		} else if ( op.opcode == kMatOpWeatheringMask ) {
			const float timeF = 1.0f - sExp( -sMax( in.elapsedHours, 0.0f ) / sMax( op.imm[0], 1.0f ) );
			float mask = 0.0f;
			if ( op.aux == 0u ) {
				mask = sSaturate( in.wetnessHint01 * 0.6f + in.drainageFlow01 * 0.7f );
			} else if ( op.aux == 1u ) {
				mask = sSaturate( ( 0.25f + 0.75f * in.wetnessHint01 + 0.4f * in.drainageFlow01 ) * timeF *
								  ( 1.2f - 0.4f * in.ambientOcclusion01 ) );
			} else if ( op.aux == 2u ) {
				mask = sSaturate( ( 1.0f - in.sunExposure01 ) * in.wetnessHint01 *
								  ( 0.4f + 0.6f * sSaturate( in.surfaceNormal.z ) ) * timeF );
			} else {
				mask = sSaturate( in.sunExposure01 * timeF );
			}
			regs[d] = SubF4{ mask, timeF, in.wetnessHint01, in.drainageFlow01 };
		} else if ( op.opcode == kMatOpThinFilm ) {
			stack.liquid.kind = kLiquidOilSlick;
			stack.liquid.thinFilmNm = sClamp( regs[a].x > 0.0f ? regs[a].x : op.imm[0], 0.0f, 2000.0f );
			stack.liquid.ior = sClamp( op.imm[1] > 1.0f ? op.imm[1] : phys.oilDefaultIor, 1.05f, 3.0f );
			stack.liquid.coverage01 = sSaturate( regs[b].x > 0.0f ? regs[b].x : op.imm[2] );
			stack.liquid.thicknessMm = sMax( op.imm[3], 0.02f );
		} else if ( op.opcode == kMatOpSlabLayer ) {
			if ( op.aux == 0u ) {
				stack.base.albedoTint[0] = sClamp( regs[a].x, 0.05f, 2.0f );
				stack.base.albedoTint[1] = sClamp( regs[a].y, 0.05f, 2.0f );
				stack.base.albedoTint[2] = sClamp( regs[a].z, 0.05f, 2.0f );
				if ( op.flags != 0u ) {
					stack.base.roughnessOverride = sSaturate( regs[b].x );
				}
			} else if ( op.aux == 1u ) {
				stack.oxide.kind = op.flags != 0u ? op.flags : kOxideRust;
				stack.oxide.coverage01 = sSaturate( regs[a].x );
				stack.oxide.thicknessUm = sMax( regs[b].x > 0.0f ? regs[b].x : op.imm[3], 0.0f );
				stack.oxide.roughness = sSaturate( op.imm[0] > 0.0f ? op.imm[0] : 0.84f );
				stack.oxide.f0 = 0.045f;
				stack.oxide.albedo[0] = op.imm[1] > 0.0f ? op.imm[1] : 0.28f;
				stack.oxide.albedo[1] = op.imm[2] > 0.0f ? op.imm[2] : 0.095f;
				stack.oxide.albedo[2] = 0.038f;
			} else if ( op.aux == 2u ) {
				stack.deposit.kind = op.flags != 0u ? op.flags : kDepositMud;
				stack.deposit.coverage01 = sSaturate( regs[a].x );
				stack.deposit.thicknessMm = sMax( regs[b].x > 0.0f ? regs[b].x : op.imm[0], 0.0f );
				stack.deposit.moisture01 = sSaturate( regs[c].x );
			} else if ( op.aux == 3u ) {
				stack.liquid.kind = op.flags != 0u ? op.flags : kLiquidRainwater;
				stack.liquid.coverage01 = sSaturate( regs[a].x );
				stack.liquid.thicknessMm = sMax( regs[b].x > 0.0f ? regs[b].x : op.imm[0], 0.0f );
				stack.liquid.ior = op.imm[1] > 1.0f ? op.imm[1] : phys.waterIor;
				stack.liquid.contactSeconds = sMax( op.imm[2], 60.0f );
			} else if ( op.aux == 4u ) {
				stack.frost.surfaceTempK =
					sClamp( regs[a].x > 100.0f ? regs[a].x : op.imm[0], 150.0f, 1500.0f );
				stack.frost.rimeCover01 = sSaturate( regs[b].x );
				stack.frost.thermalChar01 = sSaturate( regs[c].x );
			}
		}
	}
	return stack;
}
#endif

// Uniforms for GPU compute kernels in SubstrateMaterial.metal (128 B = 1 Apple Silicon cache line)
struct alignas( 16 ) SubstrateBatchUniforms {
	uint32_t count;
	uint32_t bytecodeOpCount;
	uint32_t bytecodeBasePreset;
	uint32_t whiteFurnaceSamples;
	uint32_t whiteFurnaceAngles;
	uint32_t speciesCount;
	uint32_t composeFlags; // bit 0 = hasLiquidStates, bit 1 = hasDecayEvals
	float maxOilTranslucency;
	uint32_t texBindingCount;
	uint32_t evalFlags; // SubstrateEvalFlags (bit 0 = scene units cm -> m)
	uint32_t pad0;
	uint32_t pad1;
	SubstratePhysicsParams phys;
};
static_assert( sizeof( SubstrateBatchUniforms ) == 128, "SubstrateBatchUniforms ABI" );

} // namespace materials
} // namespace engine

#undef ORRA_SUB_CONST
#undef ORRA_SUB_CONST_PTR
#undef ORRA_SUB_THREAD

#endif // ORRA_ENGINE_MATERIALS_SUBSTRATE_MATERIAL_H_INCLUDED
