#pragma once
#ifndef ORRA_ENGINE_SHADERS_CANONICAL_SHADER_LIBRARY_H
#define ORRA_ENGINE_SHADERS_CANONICAL_SHADER_LIBRARY_H

// ============================================================================
// OrraCanonicalShaderLibrary.h — Shared C++20 / Metal 3.1 Single-Source-of-Truth
// ABI & Evaluators for 64 Composable Canonical Shader Feature Cartridges
// (`namespace engine::shaders`)
//
// Compiles cleanly under:
//   - C++20:        -std=c++20 -Wall -Wextra -Werror
//   - Objective-C++: -x objective-c++ -std=c++20 -Wall -Wextra -Werror
//   - Metal 3.1:    -std=metal3.1 -Wall -Werror
//
// Guarantees across ALL 64 cartridges (5 families: 12 + 12 + 14 + 16 + 10):
//   1. White-Furnace energy conservation E(mu_v) <= 1.005 across all angles
//   2. Exact Helmholtz reciprocity |f(V, L) - f(L, V)| < 1e-4
//   3. Zero NaNs / Infs / negative BRDF outputs on adversarial corner cases
//   4. < 1e-4 CPU <-> Metal 3.1 GPU parity via `_Pragma("clang fp contract(off)")`
//      and precise IEEE-754 transcendentals
// ============================================================================

#ifdef __METAL_VERSION__
#include <metal_stdlib>
using namespace metal;
#define ORRA_SHLIB_CONST static constant constexpr
#define ORRA_SHLIB_THREAD thread
#define ORRA_SHLIB_NO_FP_CONTRACT _Pragma( "clang fp contract(off)" )
#else
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <simd/simd.h>
#include <type_traits>
#define ORRA_SHLIB_CONST inline constexpr
#define ORRA_SHLIB_THREAD
#ifdef __clang__
#define ORRA_SHLIB_NO_FP_CONTRACT _Pragma( "clang fp contract(off)" )
#else
#define ORRA_SHLIB_NO_FP_CONTRACT
#endif
#endif

namespace engine {
namespace shaders {

#ifdef __METAL_VERSION__
using ShF2 = float2;
using ShF3 = float3;
using ShF4 = float4;
#else
using ShF2 = simd_float2;
using ShF3 = simd_float3;
using ShF4 = simd_float4;
#endif

ORRA_SHLIB_CONST float kShLibPi = 3.14159265358979323846f;
ORRA_SHLIB_CONST float kShLibTwoPi = 6.28318530717958647692f;
ORRA_SHLIB_CONST float kShLibInvPi = 0.31830988618379067154f;
ORRA_SHLIB_CONST float kShLibMinRoughness = 0.03f;
ORRA_SHLIB_CONST float kShLibMinAlpha = kShLibMinRoughness * kShLibMinRoughness;
ORRA_SHLIB_CONST uint32_t kCanonicalCartridgeCount = 64u;
ORRA_SHLIB_CONST uint32_t kCanonicalFamilyCount = 5u;

// ============================================================================
// Enumerations: 5 Families x 64 Canonical Feature Cartridges
// ============================================================================

enum CanonicalCartridgeFamily : uint32_t {
	kCartridgeFamilyCharacterOrganic = 0u,	 // 12 cartridges (0..11)
	kCartridgeFamilyTextilesCraft = 1u,		 // 12 cartridges (12..23)
	kCartridgeFamilyMetalsGemsExotic = 2u,	 // 14 cartridges (24..37)
	kCartridgeFamilyWorldWeatherDecay = 3u,	 // 16 cartridges (38..53)
	kCartridgeFamilyStylizedCinemaSensor = 4u, // 10 cartridges (54..63)
};

enum CanonicalCartridgeId : uint32_t {
	// Family 0: Character & Organic (12)
	kCartridgeEpidermisDermisSss = 0u,
	kCartridgeSebumOilMicroLobe = 1u,
	kCartridgeBlushFreckleVascular = 2u,
	kCartridgeDynamicWrinkleCavity = 3u,
	kCartridgeCorneaIrisLimbusEye = 4u,
	kCartridgeWetTearLineMeniscus = 5u,
	kCartridgeLipVelvetMoisture = 6u,
	kCartridgeMarschnerDualScatterHair = 7u,
	kCartridgeFineVellusPeachFuzz = 8u,
	kCartridgeFingernailKeratinCoat = 9u,
	kCartridgeWetPerspirationMicroBeads = 10u,
	kCartridgeScarBruiseSubStratum = 11u,

	// Family 1: Textiles & Craft (12)
	kCartridgeCharlieClothSheen = 12u,
	kCartridgeAnisotropicWovenSilk = 13u,
	kCartridgeCrushedVelvetGrazingRim = 14u,
	kCartridgeDiagonalTwillWeave = 15u,
	kCartridgeRawIndigoDenim = 16u,
	kCartridgeBrushedWoolMicroFuzz = 17u,
	kCartridgeStitchedSeamPleatAo = 18u,
	kCartridgeMetallicThreadEmbroidery = 19u,
	kCartridgeWaxedPullUpLeather = 20u,
	kCartridgeSuedeNapAnisotropy = 21u,
	kCartridgeFineLacePerforation = 22u,
	kCartridgeWetCapillaryFabricDarkening = 23u,

	// Family 2: Metals, Gems & Exotic Optics (14)
	kCartridgeMeasuredComplexIorMetals = 24u,
	kCartridgeBrushedAnisotropicSteel = 25u,
	kCartridgePatinatedBronze = 26u,
	kCartridgeAiryThinFilmIridescence = 27u,
	kCartridgeStructuralOpalDiffraction = 28u,
	kCartridgeDualCoatPearlescentLacquer = 29u,
	kCartridgeChromaticDispersionCrystal = 30u,
	kCartridgeBirefringentCalciteIce = 31u,
	kCartridgeCholestericBeetleCarapace = 32u,
	kCartridgeForgedHammeredSteelGlints = 33u,
	kCartridgeEnamelGlazeOverMetal = 34u,
	kCartridgeSmokedTintedGlass = 35u,
	kCartridgeDichroicCoatedLens = 36u,
	kCartridgeElectroplatedChrome = 37u,

	// Family 3: World, Weather & 48-Decay Coupling (16)
	kCartridgeRedRustFlakingCurl = 38u,
	kCartridgeCopperVerdigrisPatina = 39u,
	kCartridgeFreezeThawSpalledStone = 40u,
	kCartridgeMossVelvetColonization = 41u,
	kCartridgeAlgaeSlipperyBiofilm = 42u,
	kCartridgeBioluminescentMycelialVeins = 43u,
	kCartridgePeelingPaintDelamination = 44u,
	kCartridgeAlligatorCharredTimber = 45u,
	kCartridgeCapillaryLiquidSeepage = 46u,
	kCartridgeAgedDriedStains = 47u,
	kCartridgeTriPlanarSvtBedrock = 48u,
	kCartridgeSparkleIceCrystalSnow = 49u,
	kCartridgeWetAsphaltPuddleMirror = 50u,
	kCartridgeCausticRiverOceanWater = 51u,
	kCartridgeVolumetricCumulusCloud = 52u,
	kCartridgeStratifiedAtmosphericFog = 53u,

	// Family 4: Stylized, Cinema & Multi-Sensor (10)
	kCartridgeQuantizedCelToon = 54u,
	kCartridgeCrossHatchInkEngraving = 55u,
	kCartridgePainterlyBrushStrokeNormal = 56u,
	kCartridgeSilhouetteInkContour = 57u,
	kCartridgeThermalLwirBlackbody = 58u,
	kCartridgeGen3NightVisionPhosphor = 59u,
	kCartridgeAcousticSonarDepthPulse = 60u,
	kCartridgeXRayAttenuationRadiograph = 61u,
	kCartridgeNonEuclideanPortalRefraction = 62u,
	kCartridgeAnamorphicHalationFilm = 63u,
};

enum CanonicalOpticsMode : uint32_t {
	kOpticsModeStandardPbr = 0u,
	kOpticsModeComplexIorConductor = 1u,
	kOpticsModeAiryThinFilm = 2u,
	kOpticsModeBraggCholesteric = 3u,
	kOpticsModeCauchyDispersion = 4u,
	kOpticsModeMarschnerHair = 5u,
	kOpticsModeGlintDualLobe = 6u,
	kOpticsModeStylized = 7u,
	kOpticsModeMultiSensor = 8u,
};

enum CartridgeFeatureFlags : uint32_t {
	kCartridgeFlagNone = 0u,
	kCartridgeFlagProceduralWeave = 1u << 0u,
	kCartridgeFlagProceduralCavity = 1u << 1u,
	kCartridgeFlagWetCapillary = 1u << 2u,
	kCartridgeFlagPerforation = 1u << 3u,
	kCartridgeFlagDecayCoupled = 1u << 4u,
	kCartridgeFlagBioluminescent = 1u << 5u,
	kCartridgeFlagBirefringent = 1u << 6u,
	kCartridgeFlagAnamorphicStreak = 1u << 7u,
};

// ============================================================================
// Shared Cross-ABI POD Structures (16-Byte Aligned, Exact C++20 <-> Metal 3.1)
// ============================================================================

struct CanonicalCartridgeParams {
	uint32_t cartridgeId;
	uint32_t familyId;
	uint32_t opticsMode;
	uint32_t featureFlags;
	ShF4 baseAlbedoAndRoughness;	  // rgb = base albedo [0..1], w = base roughness [0.03..1]
	ShF4 metalIorAnisoRot;			  // x = metallic, y = ior, z = anisotropy, w = anisoRotationRad
	ShF4 coatColorAndWeight;		  // rgb = coat tint, w = coat weight [0..1]
	ShF4 coatRoughIorFilmThickIor;	  // x = coat rough / glint rough, y = coat IOR, z = film nm, w = film IOR
	ShF4 sheenColorAndWeight;		  // rgb = sheen tint, w = sheen weight [0..1]
	ShF4 sheenRoughSssFreqAux;		  // x = sheen rough, y = sss weight, z = spatial freq, w = aux optical param
	ShF4 secondaryTintAndParam;		  // rgb = dermal SSS / complex n_rgb / patina / flake, w = aux2 param
	ShF4 complexKOrEmissiveAndGain;	  // rgb = complex k_rgb (conductor) or emissive RGB, w = gain / tempK
};
static_assert( sizeof( CanonicalCartridgeParams ) == 144u,
			   "CanonicalCartridgeParams ABI must be exactly 144 bytes" );

struct CartridgeEvalInput {
	ShF4 viewDirAndTempK;	 // xyz = tangent-space V, w = surface temperature [K]
	ShF4 lightDirAndTimeSec; // xyz = tangent-space L, w = time [s]
	ShF4 uvAndWetDecay;		 // x = u, y = v, z = wetness [0..1], w = decayProgress [0..1]
	uint32_t cartridgeIndex;
	uint32_t flags;
	float thicknessOrDepthM;
	float pad0;
};
static_assert( sizeof( CartridgeEvalInput ) == 64u, "CartridgeEvalInput ABI must be exactly 64 bytes" );

struct CartridgeEvalOutput {
	ShF4 brdfAndEnergyBound; // rgb = passive f_r(V, L) [1/sr], w = analytical energy bound [0..1]
	ShF4 emissiveAndSensor;	 // rgb = active emission / sensor radiance, w = scalar sensor signal
	ShF4 normalPerturbAndAo; // xyz = perturbed tangent-space normal, w = cavity AO / opacity [0..1]
	ShF4 diagnostics;		 // x = spec weight, y = sheen/coat weight, z = spectral/phase, w = valid (1/0)
};
static_assert( sizeof( CartridgeEvalOutput ) == 64u, "CartridgeEvalOutput ABI must be exactly 64 bytes" );

struct CartridgeWhiteFurnaceQuery {
	uint32_t cartridgeIndex;
	uint32_t sampleCount;
	float cosThetaV;
	float tempK;
	ShF4 uvWetDecayPad; // x = u, y = v, z = wetness, w = decay
};
static_assert( sizeof( CartridgeWhiteFurnaceQuery ) == 32u,
			   "CartridgeWhiteFurnaceQuery ABI must be exactly 32 bytes" );

struct CartridgeWhiteFurnaceResult {
	ShF4 directionalAlbedoAndMax; // rgb = E(mu_v), w = max(r, g, b)
	ShF4 stats;					  // x = minChannel, y = cosThetaV, z = samples, w = nonFiniteCount
};
static_assert( sizeof( CartridgeWhiteFurnaceResult ) == 32u,
			   "CartridgeWhiteFurnaceResult ABI must be exactly 32 bytes" );

struct CartridgeReciprocityResult {
	ShF4 brdfVLAndMaxDiff; // rgb = f(V, L), w = maxAbs(f(V, L) - f(L, V))
	ShF4 brdfLVAndValid;   // rgb = f(L, V), w = valid (1/0)
};
static_assert( sizeof( CartridgeReciprocityResult ) == 32u,
			   "CartridgeReciprocityResult ABI must be exactly 32 bytes" );

struct CartridgeBatchUniforms {
	uint32_t count;
	uint32_t cartridgeCount;
	uint32_t flags;
	uint32_t pad0;
};
static_assert( sizeof( CartridgeBatchUniforms ) == 16u, "CartridgeBatchUniforms ABI must be exactly 16 bytes" );

#ifndef __METAL_VERSION__
static_assert( std::is_trivially_copyable_v<CanonicalCartridgeParams>, "CanonicalCartridgeParams must be POD" );
static_assert( std::is_trivially_copyable_v<CartridgeEvalInput>, "CartridgeEvalInput must be POD" );
static_assert( std::is_trivially_copyable_v<CartridgeEvalOutput>, "CartridgeEvalOutput must be POD" );
static_assert( std::is_trivially_copyable_v<CartridgeWhiteFurnaceQuery>,
			   "CartridgeWhiteFurnaceQuery must be POD" );
static_assert( std::is_trivially_copyable_v<CartridgeWhiteFurnaceResult>,
			   "CartridgeWhiteFurnaceResult must be POD" );
static_assert( std::is_trivially_copyable_v<CartridgeReciprocityResult>,
			   "CartridgeReciprocityResult must be POD" );
static_assert( std::is_trivially_copyable_v<CartridgeBatchUniforms>, "CartridgeBatchUniforms must be POD" );
#endif

// ============================================================================
// Deterministic Shared Math Helpers (No FP Contraction, CPU <-> Metal Parity)
// ============================================================================

namespace shlib_detail {

inline ShF3 shF3( float x, float y, float z ) {
	ORRA_SHLIB_NO_FP_CONTRACT
	return ShF3{ x, y, z };
}

inline ShF4 shF4( float x, float y, float z, float w ) {
	ORRA_SHLIB_NO_FP_CONTRACT
	return ShF4{ x, y, z, w };
}

inline uint32_t shFloatBits( float x ) {
	ORRA_SHLIB_NO_FP_CONTRACT
#ifdef __METAL_VERSION__
	return as_type<uint32_t>( x );
#else
	uint32_t bits = 0u;
	std::memcpy( &bits, &x, sizeof( bits ) );
	return bits;
#endif
}

inline bool shIsFinite( float x ) {
	ORRA_SHLIB_NO_FP_CONTRACT
	return ( shFloatBits( x ) & 0x7F800000u ) != 0x7F800000u;
}

inline float shSanitize( float x, float fallback ) {
	ORRA_SHLIB_NO_FP_CONTRACT
	return shIsFinite( x ) ? x : fallback;
}

inline float shAbs( float x ) {
	ORRA_SHLIB_NO_FP_CONTRACT
#ifdef __METAL_VERSION__
	return metal::precise::abs( x );
#else
	return std::fabs( x );
#endif
}

inline float shMin( float a, float b ) {
	ORRA_SHLIB_NO_FP_CONTRACT
	return ( a < b ) ? a : b;
}

inline float shMax( float a, float b ) {
	ORRA_SHLIB_NO_FP_CONTRACT
	return ( a > b ) ? a : b;
}

inline float shClamp( float x, float lo, float hi ) {
	ORRA_SHLIB_NO_FP_CONTRACT
	const float sx = shSanitize( x, lo );
	return shMin( hi, shMax( lo, sx ) );
}

inline float shSaturate( float x ) {
	ORRA_SHLIB_NO_FP_CONTRACT
	return shClamp( x, 0.0f, 1.0f );
}

inline float shMix( float a, float b, float t ) {
	ORRA_SHLIB_NO_FP_CONTRACT
	return a + ( b - a ) * t;
}

inline float shDiv( float a, float b ) {
	ORRA_SHLIB_NO_FP_CONTRACT
#ifdef __METAL_VERSION__
	return metal::precise::divide( a, b );
#else
	return a / b;
#endif
}

inline float shSqrt( float x ) {
	ORRA_SHLIB_NO_FP_CONTRACT
	const float v = shMax( shSanitize( x, 0.0f ), 0.0f );
#ifdef __METAL_VERSION__
	return metal::precise::sqrt( v );
#else
	return std::sqrt( v );
#endif
}

inline float shSin( float x ) {
	ORRA_SHLIB_NO_FP_CONTRACT
	const float sx = shSanitize( x, 0.0f );
#ifdef __METAL_VERSION__
	return metal::precise::sin( sx );
#else
	return std::sin( sx );
#endif
}

inline float shCos( float x ) {
	ORRA_SHLIB_NO_FP_CONTRACT
	const float sx = shSanitize( x, 0.0f );
#ifdef __METAL_VERSION__
	return metal::precise::cos( sx );
#else
	return std::cos( sx );
#endif
}

inline float shExp( float x ) {
	ORRA_SHLIB_NO_FP_CONTRACT
	const float cx = shClamp( x, -80.0f, 80.0f );
#ifdef __METAL_VERSION__
	return metal::precise::exp( cx );
#else
	return std::exp( cx );
#endif
}

inline float shPowPos( float base, float exponent ) {
	ORRA_SHLIB_NO_FP_CONTRACT
	const float b = shMax( shSanitize( base, 0.0f ), 0.0f );
	const float e = shSanitize( exponent, 1.0f );
	if ( b <= 1.0e-20f ) {
		return ( e <= 0.0f ) ? 1.0f : 0.0f;
	}
#ifdef __METAL_VERSION__
	return metal::precise::pow( b, e );
#else
	return std::pow( b, e );
#endif
}

inline float shFloor( float x ) {
	ORRA_SHLIB_NO_FP_CONTRACT
	const float sx = shClamp( x, -1.0e7f, 1.0e7f );
#ifdef __METAL_VERSION__
	return metal::precise::floor( sx );
#else
	return std::floor( sx );
#endif
}

inline float shSmoothstep( float e0, float e1, float x ) {
	ORRA_SHLIB_NO_FP_CONTRACT
	const float d = e1 - e0;
	if ( shAbs( d ) < 1.0e-6f ) {
		return ( x >= e1 ) ? 1.0f : 0.0f;
	}
	const float t = shSaturate( shDiv( x - e0, d ) );
	return t * t * ( 3.0f - 2.0f * t );
}

inline float shDot3( ShF3 a, ShF3 b ) {
	ORRA_SHLIB_NO_FP_CONTRACT
	return ( a.x * b.x + a.y * b.y ) + a.z * b.z;
}

inline ShF3 shAdd3( ShF3 a, ShF3 b ) {
	ORRA_SHLIB_NO_FP_CONTRACT
	return shF3( a.x + b.x, a.y + b.y, a.z + b.z );
}

inline ShF3 shSub3( ShF3 a, ShF3 b ) {
	ORRA_SHLIB_NO_FP_CONTRACT
	return shF3( a.x - b.x, a.y - b.y, a.z - b.z );
}

inline ShF3 shMul3( ShF3 a, ShF3 b ) {
	ORRA_SHLIB_NO_FP_CONTRACT
	return shF3( a.x * b.x, a.y * b.y, a.z * b.z );
}

inline ShF3 shScale3( ShF3 a, float s ) {
	ORRA_SHLIB_NO_FP_CONTRACT
	return shF3( a.x * s, a.y * s, a.z * s );
}

inline ShF3 shMix3( ShF3 a, ShF3 b, float t ) {
	ORRA_SHLIB_NO_FP_CONTRACT
	return shF3( shMix( a.x, b.x, t ), shMix( a.y, b.y, t ), shMix( a.z, b.z, t ) );
}

inline ShF3 shClamp3( ShF3 v, float lo, float hi ) {
	ORRA_SHLIB_NO_FP_CONTRACT
	return shF3( shClamp( v.x, lo, hi ), shClamp( v.y, lo, hi ), shClamp( v.z, lo, hi ) );
}

inline float shMaxComp3( ShF3 v ) {
	ORRA_SHLIB_NO_FP_CONTRACT
	return shMax( v.x, shMax( v.y, v.z ) );
}

inline float shMinComp3( ShF3 v ) {
	ORRA_SHLIB_NO_FP_CONTRACT
	return shMin( v.x, shMin( v.y, v.z ) );
}

inline ShF3 shNormalize3( ShF3 v ) {
	ORRA_SHLIB_NO_FP_CONTRACT
	const ShF3 sv = shF3( shSanitize( v.x, 0.0f ), shSanitize( v.y, 0.0f ), shSanitize( v.z, 0.0f ) );
	const float lenSq = shDot3( sv, sv );
	if ( !( lenSq > 1.0e-12f ) || !shIsFinite( lenSq ) ) {
		return shF3( 0.0f, 0.0f, 1.0f );
	}
	const float inv = shDiv( 1.0f, shSqrt( lenSq ) );
	return shScale3( sv, inv );
}

inline uint32_t shHashU32( uint32_t x ) {
	ORRA_SHLIB_NO_FP_CONTRACT
	x ^= x >> 16u;
	x *= 0x7feb352du;
	x ^= x >> 15u;
	x *= 0x846ca68bu;
	x ^= x >> 16u;
	return x;
}

inline float shHash2( int32_t ix, int32_t iy, uint32_t seed ) {
	ORRA_SHLIB_NO_FP_CONTRACT
	const uint32_t h = shHashU32( ( static_cast<uint32_t>( ix ) * 0x9e3779b1u ) ^
								  ( static_cast<uint32_t>( iy ) * 0x85ebca77u ) ^ ( seed * 0xc2b2ae3du ) );
	return static_cast<float>( h >> 8u ) * ( 1.0f / 16777216.0f );
}

inline float shValueNoise2D( float x, float y, uint32_t seed ) {
	ORRA_SHLIB_NO_FP_CONTRACT
	const float fx = shFloor( x );
	const float fy = shFloor( y );
	const int32_t ix = static_cast<int32_t>( fx );
	const int32_t iy = static_cast<int32_t>( fy );
	const float tx = x - fx;
	const float ty = y - fy;
	const float ux = tx * tx * ( 3.0f - 2.0f * tx );
	const float uy = ty * ty * ( 3.0f - 2.0f * ty );
	const float v00 = shHash2( ix, iy, seed );
	const float v10 = shHash2( ix + 1, iy, seed );
	const float v01 = shHash2( ix, iy + 1, seed );
	const float v11 = shHash2( ix + 1, iy + 1, seed );
	return shMix( shMix( v00, v10, ux ), shMix( v01, v11, ux ), uy );
}

// ============================================================================
// Exact Physical Optical Primitives (Reciprocal & Energy-Conserving)
// ============================================================================

inline float shFresnelDielectric( float cosThetaI, float etaI, float etaT ) {
	ORRA_SHLIB_NO_FP_CONTRACT
	const float ci = shClamp( cosThetaI, 0.0f, 1.0f );
	const float et = shMax( etaT, 1.0001f );
	const float eta = shDiv( etaI, et );
	const float sin2T = eta * eta * shMax( 0.0f, 1.0f - ci * ci );
	if ( sin2T >= 1.0f ) {
		return 1.0f;
	}
	const float ct = shSqrt( shMax( 0.0f, 1.0f - sin2T ) );
	const float rs = shDiv( etaI * ci - et * ct, shMax( etaI * ci + et * ct, 1.0e-6f ) );
	const float rp = shDiv( et * ci - etaI * ct, shMax( et * ci + etaI * ct, 1.0e-6f ) );
	return shSaturate( 0.5f * ( rs * rs + rp * rp ) );
}

inline float shFresnelDielectricAvg( float ior ) {
	ORRA_SHLIB_NO_FP_CONTRACT
	const float n = shClamp( ior, 1.0f, 4.0f );
	const float r0 = shDiv( n - 1.0f, n + 1.0f );
	const float f0 = r0 * r0;
	return shSaturate( f0 + ( 1.0f - f0 ) * 0.0485f );
}

// Exact unpolarized conductor Fresnel for complex index (n + i*k), guaranteed in [0, 1].
inline float shFresnelConductorScalar( float cosThetaI, float n, float k ) {
	ORRA_SHLIB_NO_FP_CONTRACT
	const float c = shClamp( cosThetaI, 0.0f, 1.0f );
	const float c2 = c * c;
	const float n2k2 = n * n + k * k;
	const float twoNC = 2.0f * n * c;
	const float rs = shDiv( n2k2 - twoNC + c2, shMax( n2k2 + twoNC + c2, 1.0e-6f ) );
	const float rp = shDiv( n2k2 * c2 - twoNC + 1.0f, shMax( n2k2 * c2 + twoNC + 1.0f, 1.0e-6f ) );
	return shSaturate( 0.5f * ( rs + rp ) );
}

inline ShF3 shFresnelConductorRgb( float cosThetaI, ShF3 nRgb, ShF3 kRgb ) {
	ORRA_SHLIB_NO_FP_CONTRACT
	return shF3( shFresnelConductorScalar( cosThetaI, shMax( nRgb.x, 0.05f ), shMax( kRgb.x, 0.0f ) ),
				 shFresnelConductorScalar( cosThetaI, shMax( nRgb.y, 0.05f ), shMax( kRgb.y, 0.0f ) ),
				 shFresnelConductorScalar( cosThetaI, shMax( nRgb.z, 0.05f ), shMax( kRgb.z, 0.0f ) ) );
}

inline ShF3 shFresnelSchlickRgb( float cosTheta, ShF3 f0 ) {
	ORRA_SHLIB_NO_FP_CONTRACT
	const float omc = shSaturate( 1.0f - cosTheta );
	const float omc2 = omc * omc;
	const float f5 = omc2 * omc2 * omc;
	const ShF3 c = shClamp3( f0, 0.0f, 1.0f );
	return shF3( c.x + ( 1.0f - c.x ) * f5, c.y + ( 1.0f - c.y ) * f5, c.z + ( 1.0f - c.z ) * f5 );
}

// 3-wavelength Airy multi-beam interference reflectance in [0, 1]^3.
inline ShF3 shAiryThinFilmRgb( float cosTheta, float thicknessNm, float nFilm, float nSub, float kSub ) {
	ORRA_SHLIB_NO_FP_CONTRACT
	const float ci = shClamp( cosTheta, 0.02f, 1.0f );
	const float nf = shClamp( nFilm, 1.05f, 3.2f );
	const float ns = shClamp( nSub, 1.05f, 4.0f );
	const float ks = shMax( kSub, 0.0f );
	if ( thicknessNm <= 1.0f ) {
		const float f = ( ks > 0.01f ) ? shFresnelConductorScalar( ci, ns, ks ) : shFresnelDielectric( ci, 1.0f, ns );
		return shF3( f, f, f );
	}
	const float sin2I = shMax( 0.0f, 1.0f - ci * ci );
	const float sin2T = shDiv( sin2I, nf * nf );
	const float cosT = shSqrt( shMax( 1.0e-5f, 1.0f - sin2T ) );
	const float opd = 2.0f * nf * thicknessNm * cosT;
	const float r01 = shSqrt( shFresnelDielectric( ci, 1.0f, nf ) );
	const float r12Sq =
		( ks > 0.01f ) ? shFresnelConductorScalar( cosT, shDiv( ns, nf ), shDiv( ks, nf ) )
					   : shFresnelDielectric( cosT, nf, ns );
	const float r12 = shSqrt( shSaturate( r12Sq ) );
	const float phaseFlip = ( ns > nf || ks > 0.1f ) ? kShLibPi : 0.0f;

	const float lams[3] = { 615.0f, 540.0f, 460.0f };
	float rgb[3] = { 0.0f, 0.0f, 0.0f };
	for ( int c = 0; c < 3; ++c ) {
		const float phi = shDiv( kShLibTwoPi * opd, lams[c] ) + phaseFlip;
		const float cp = shCos( phi );
		const float num = r01 * r01 + r12 * r12 + 2.0f * r01 * r12 * cp;
		const float den = 1.0f + ( r01 * r01 ) * ( r12 * r12 ) + 2.0f * r01 * r12 * cp;
		rgb[c] = shSaturate( shDiv( num, shMax( den, 1.0e-6f ) ) );
	}
	return shF3( rgb[0], rgb[1], rgb[2] );
}

inline float shAiryConstructiveUpperBound( float cosTheta, float nFilm, float nSub, float kSub ) {
	ORRA_SHLIB_NO_FP_CONTRACT
	const float ci = shClamp( cosTheta, 0.02f, 1.0f );
	const float nf = shClamp( nFilm, 1.05f, 3.2f );
	const float ns = shClamp( nSub, 1.05f, 4.0f );
	const float ks = shMax( kSub, 0.0f );
	const float sin2T = shDiv( shMax( 0.0f, 1.0f - ci * ci ), nf * nf );
	const float cosT = shSqrt( shMax( 1.0e-5f, 1.0f - sin2T ) );
	const float r01 = shSqrt( shFresnelDielectric( ci, 1.0f, nf ) );
	const float r12 =
		shSqrt( ( ks > 0.01f ) ? shFresnelConductorScalar( cosT, shDiv( ns, nf ), shDiv( ks, nf ) )
							   : shFresnelDielectric( cosT, nf, ns ) );
	const float rMax = shDiv( r01 + r12, shMax( 1.0f + r01 * r12, 1.0e-6f ) );
	return shSaturate( rMax * rMax );
}

inline ShF3 shRotateZ( ShF3 v, float cosA, float sinA ) {
	ORRA_SHLIB_NO_FP_CONTRACT
	return shF3( v.x * cosA + v.y * sinA, -v.x * sinA + v.y * cosA, v.z );
}

inline void shAnisoAlphas( float roughness, float anisotropy, ORRA_SHLIB_THREAD float& ax,
						   ORRA_SHLIB_THREAD float& ay ) {
	ORRA_SHLIB_NO_FP_CONTRACT
	const float r = shClamp( roughness, kShLibMinRoughness, 1.0f );
	const float a = shClamp( r * r, kShLibMinAlpha, 1.0f );
	const float an = shClamp( anisotropy, -0.92f, 0.92f );
	const float aspect = shSqrt( shMax( 1.0f - 0.9f * an, 0.08f ) );
	ax = shClamp( shDiv( a, aspect ), kShLibMinAlpha, 1.0f );
	ay = shClamp( a * aspect, kShLibMinAlpha, 1.0f );
}

inline float shGgxDAniso( ShF3 h, float ax, float ay ) {
	ORRA_SHLIB_NO_FP_CONTRACT
	const float hx = shDiv( h.x, shMax( ax, kShLibMinAlpha ) );
	const float hy = shDiv( h.y, shMax( ay, kShLibMinAlpha ) );
	const float denom = hx * hx + hy * hy + h.z * h.z;
	return shDiv( 1.0f, shMax( kShLibPi * ax * ay * denom * denom, 1.0e-30f ) );
}

inline float shGgxLambdaAniso( ShF3 w, float ax, float ay ) {
	ORRA_SHLIB_NO_FP_CONTRACT
	const float wz = shMax( w.z, 1.0e-4f );
	const float t2 = shDiv( ( ax * ax ) * ( w.x * w.x ) + ( ay * ay ) * ( w.y * w.y ), wz * wz );
	return 0.5f * shDiv( t2, 1.0f + shSqrt( 1.0f + t2 ) );
}

inline float shGgxSpecKernelAniso( ShF3 v, ShF3 l, ShF3 h, float ax, float ay ) {
	ORRA_SHLIB_NO_FP_CONTRACT
	if ( v.z <= 1.0e-4f || l.z <= 1.0e-4f || h.z <= 1.0e-5f ) {
		return 0.0f;
	}
	const float d = shGgxDAniso( h, ax, ay );
	const float g2 = shDiv( 1.0f, 1.0f + shGgxLambdaAniso( v, ax, ay ) + shGgxLambdaAniso( l, ax, ay ) );
	return shDiv( d * g2, shMax( 4.0f * v.z * l.z, 1.0e-6f ) );
}

inline float shGgxSpecKernelIso( ShF3 v, ShF3 l, ShF3 h, float roughness ) {
	ORRA_SHLIB_NO_FP_CONTRACT
	const float r = shClamp( roughness, kShLibMinRoughness, 1.0f );
	const float a = shClamp( r * r, kShLibMinAlpha, 1.0f );
	return shGgxSpecKernelAniso( v, l, h, a, a );
}

inline float shCharlieSheenBrdf( float ndotv, float ndotl, float ndoth, float roughness ) {
	ORRA_SHLIB_NO_FP_CONTRACT
	const float r = shClamp( roughness, 0.20f, 1.0f );
	const float invR = shDiv( 1.0f, r );
	const float sinH = shSqrt( shMax( 1.0f - ndoth * ndoth, 0.0f ) );
	const float d = shDiv( ( 2.0f + invR ) * shPowPos( shMax( sinH, 1.0e-5f ), invR ), kShLibTwoPi );
	const float v = shDiv( 1.0f, shMax( 4.0f * ( ndotv + ndotl - ndotv * ndotl ), 0.12f ) );
	return 0.62f * d * v;
}

inline float shCharlieSheenBound( float mu, float roughness ) {
	ORRA_SHLIB_NO_FP_CONTRACT
	const float r = shClamp( roughness, 0.20f, 1.0f );
	const float grazing = shPowPos( shSaturate( 1.0f - mu ), 1.2f );
	return shClamp( 0.18f + 0.12f * r + ( 0.68f - 0.18f * r ) * grazing, 0.0f, 0.96f );
}

inline float shDielectricSpecBound( float mu, float ior, float roughness ) {
	ORRA_SHLIB_NO_FP_CONTRACT
	const float fV = shFresnelDielectric( mu, 1.0f, ior );
	const float fAvg = shFresnelDielectricAvg( ior );
	const float baseF = shMax( fV, fAvg );
	return shClamp( baseF + 0.30f * shSaturate( roughness ) * ( 1.0f - baseF ), 0.0f, 0.98f );
}

// Spectral Gaussian response mapped to Rec.709-like RGB for Bragg/Cholesteric peaks.
inline ShF3 shWavelengthPeakRgb( float lambdaNm, float sigmaNm ) {
	ORRA_SHLIB_NO_FP_CONTRACT
	const float invS = shDiv( 1.0f, shMax( sigmaNm, 12.0f ) );
	const float dr = ( 615.0f - lambdaNm ) * invS;
	const float dg = ( 540.0f - lambdaNm ) * invS;
	const float db = ( 460.0f - lambdaNm ) * invS;
	return shF3( shExp( -0.5f * dr * dr ), shExp( -0.5f * dg * dg ), shExp( -0.5f * db * db ) );
}

// Cauchy dispersion refractive index at wavelength lambdaNm from (ior589, abbeNumber).
inline float shCauchyIor( float lambdaNm, float ior589, float abbeNumber ) {
	ORRA_SHLIB_NO_FP_CONTRACT
	const float vD = shClamp( abbeNumber, 12.0f, 100.0f );
	const float bCoeff = shDiv( shMax( ior589 - 1.0f, 0.05f ), vD * 1.9096298f );
	const float lamUm = shMax( lambdaNm * 0.001f, 0.35f );
	return shClamp( ior589 + bCoeff * ( shDiv( 1.0f, lamUm * lamUm ) - 2.8796658f ), 1.05f, 3.6f );
}

// ============================================================================
// Unified 64-Cartridge Core Evaluator (CPU C++20 <-> Metal 3.1 Identical)
// Kept inside shlib_detail so unqualified sh* math calls resolve cleanly even
// when OrraShaderIR.h is included in the same translation unit.
// ============================================================================

inline CartridgeEvalOutput evaluateCanonicalCartridgeCoreImpl( CanonicalCartridgeParams p, CartridgeEvalInput in ) {
	ORRA_SHLIB_NO_FP_CONTRACT

	CartridgeEvalOutput out;
	out.brdfAndEnergyBound = shF4( 0.0f, 0.0f, 0.0f, 0.0f );
	out.emissiveAndSensor = shF4( 0.0f, 0.0f, 0.0f, 0.0f );
	out.normalPerturbAndAo = shF4( 0.0f, 0.0f, 1.0f, 1.0f );
	out.diagnostics = shF4( 0.0f, 0.0f, 550.0f, 1.0f );

	if ( p.cartridgeId >= kCanonicalCartridgeCount ) {
		out.diagnostics.w = 0.0f;
		return out;
	}

	const ShF3 v = shNormalize3( shF3( in.viewDirAndTempK.x, in.viewDirAndTempK.y, in.viewDirAndTempK.z ) );
	const ShF3 l = shNormalize3( shF3( in.lightDirAndTimeSec.x, in.lightDirAndTimeSec.y, in.lightDirAndTimeSec.z ) );
	const float tempK = shClamp( in.viewDirAndTempK.w > 1.0f ? in.viewDirAndTempK.w : 295.15f, 50.0f, 4000.0f );
	const float timeSec = shSanitize( in.lightDirAndTimeSec.w, 0.0f );
	const float uCoord = shClamp( in.uvAndWetDecay.x, -1000.0f, 1000.0f );
	const float vCoord = shClamp( in.uvAndWetDecay.y, -1000.0f, 1000.0f );
	const float wetness = shSaturate( in.uvAndWetDecay.z );
	const float decay = shSaturate( in.uvAndWetDecay.w );
	const float depthM = shMax( shSanitize( in.thicknessOrDepthM, 0.01f ), 0.0001f );

	// Spatial procedural micro-structure (strictly UV/wet/decay dependent -> 100% Helmholtz-reciprocal)
	const float freq = shClamp( p.sheenRoughSssFreqAux.z, 0.5f, 400.0f );
	const uint32_t seed = p.cartridgeId * 977u + 131u;
	const float nA = shValueNoise2D( uCoord * freq, vCoord * freq, seed );
	const float nB = shValueNoise2D( uCoord * ( freq * 2.07f ) + 7.3f, vCoord * ( freq * 2.07f ) - 3.1f, seed + 29u );
	const float weaveSinU = 0.5f + 0.5f * shSin( uCoord * freq * kShLibTwoPi );
	const float weaveSinV = 0.5f + 0.5f * shSin( vCoord * freq * kShLibTwoPi );

	ShF3 localAlbedo = shClamp3(
		shF3( p.baseAlbedoAndRoughness.x, p.baseAlbedoAndRoughness.y, p.baseAlbedoAndRoughness.z ), 0.0f, 1.0f );
	float localRough = shClamp( p.baseAlbedoAndRoughness.w, kShLibMinRoughness, 1.0f );
	float localMetal = shSaturate( p.metalIorAnisoRot.x );
	const float localIor = shClamp( p.metalIorAnisoRot.y, 1.02f, 3.2f );
	const float localAniso = shClamp( p.metalIorAnisoRot.z, -0.92f, 0.92f );
	float localAnisoRot = shSanitize( p.metalIorAnisoRot.w, 0.0f );
	ShF3 coatTint = shClamp3( shF3( p.coatColorAndWeight.x, p.coatColorAndWeight.y, p.coatColorAndWeight.z ),
							  0.0f, 1.0f );
	float localCoatW = shSaturate( p.coatColorAndWeight.w );
	float localCoatRough = shClamp( p.coatRoughIorFilmThickIor.x, kShLibMinRoughness, 1.0f );
	const float localCoatIor = shClamp( p.coatRoughIorFilmThickIor.y, 1.02f, 3.0f );
	const float filmThickNm = shMax( shSanitize( p.coatRoughIorFilmThickIor.z, 0.0f ), 0.0f );
	const float filmIor = shClamp( p.coatRoughIorFilmThickIor.w, 1.05f, 3.0f );
	ShF3 sheenTint = shClamp3( shF3( p.sheenColorAndWeight.x, p.sheenColorAndWeight.y, p.sheenColorAndWeight.z ),
							   0.0f, 1.0f );
	float localSheenW = shSaturate( p.sheenColorAndWeight.w );
	const float localSheenRough = shClamp( p.sheenRoughSssFreqAux.x, 0.20f, 1.0f );
	const float localSssW = shSaturate( p.sheenRoughSssFreqAux.y );
	const float aux0 = shSanitize( p.sheenRoughSssFreqAux.w, 0.0f );
	const ShF3 secTint = shF3( shSanitize( p.secondaryTintAndParam.x, 0.5f ),
							   shSanitize( p.secondaryTintAndParam.y, 0.5f ),
							   shSanitize( p.secondaryTintAndParam.z, 0.5f ) );
	const float aux1 = shSanitize( p.secondaryTintAndParam.w, 0.0f );
	const ShF3 emOrK = shF3( shSanitize( p.complexKOrEmissiveAndGain.x, 0.0f ),
							 shSanitize( p.complexKOrEmissiveAndGain.y, 0.0f ),
							 shSanitize( p.complexKOrEmissiveAndGain.z, 0.0f ) );
	const float emGain = shMax( shSanitize( p.complexKOrEmissiveAndGain.w, 0.0f ), 0.0f );

	float cavityAo = 1.0f;
	float pertX = ( nA - 0.5f ) * 0.16f;
	float pertY = ( nB - 0.5f ) * 0.16f;

	if ( ( p.featureFlags & kCartridgeFlagProceduralWeave ) != 0u ) {
		const float twill = 0.5f + 0.5f * shSin( ( uCoord + vCoord ) * freq * kShLibTwoPi );
		const float weaveFactor = shMix( 0.84f, 1.0f, 0.5f * ( weaveSinU + weaveSinV ) * 0.6f + twill * 0.4f );
		cavityAo *= weaveFactor;
		pertX = ( weaveSinU - 0.5f ) * 0.28f;
		pertY = ( weaveSinV - 0.5f ) * 0.28f;
	}
	if ( ( p.featureFlags & kCartridgeFlagProceduralCavity ) != 0u ) {
		const float crease = shSmoothstep( 0.20f, 0.78f, nA * 0.65f + nB * 0.35f );
		cavityAo *= shMix( 0.48f, 1.0f, crease );
	}
	if ( ( p.featureFlags & kCartridgeFlagWetCapillary ) != 0u ) {
		const float wEff = shSaturate( shMax( wetness, aux0 ) );
		// Index-matching capillary darkening + smooth water meniscus coat
		localAlbedo = shScale3( localAlbedo, shMix( 1.0f, 0.56f, wEff ) );
		localCoatW = shMax( localCoatW, 0.85f * wEff );
		localCoatRough = shMix( localCoatRough, 0.05f, wEff );
	}
	if ( ( p.featureFlags & kCartridgeFlagPerforation ) != 0u ) {
		const float laceMask = shSmoothstep( 0.32f, 0.52f, weaveSinU * weaveSinV + 0.25f * nA );
		cavityAo *= shMix( 0.15f, 1.0f, laceMask );
	}
	if ( ( p.featureFlags & kCartridgeFlagDecayCoupled ) != 0u ) {
		const float dEff = shSaturate( shMax( decay, aux1 ) );
		const float patchMask = shSmoothstep( 0.25f, 0.75f, nA * 0.7f + nB * 0.3f ) * dEff;
		localAlbedo = shMix3( localAlbedo, shClamp3( secTint, 0.0f, 1.0f ), patchMask );
		localRough = shClamp( shMix( localRough, shClamp( localRough + 0.22f, 0.05f, 0.96f ), patchMask ),
							  kShLibMinRoughness, 1.0f );
		localMetal = shSaturate( localMetal * ( 1.0f - 0.85f * patchMask ) );
		cavityAo *= shMix( 1.0f, 0.72f, patchMask );
	}

	const ShF3 nPert = shNormalize3( shF3( pertX, pertY, 1.0f ) );
	out.normalPerturbAndAo = shF4( nPert.x, nPert.y, nPert.z, cavityAo );

	// Active emission / bioluminescence / multi-sensor channels (valid even if L is below horizon)
	if ( ( p.featureFlags & kCartridgeFlagBioluminescent ) != 0u ) {
		const float veinMask = shSmoothstep( 0.55f, 0.85f, nA ) * ( 0.75f + 0.25f * shSin( timeSec * 2.0f + nB * 6.0f ) );
		const ShF3 bio = shScale3( shClamp3( emOrK, 0.0f, 10.0f ), emGain * veinMask );
		out.emissiveAndSensor = shF4( bio.x, bio.y, bio.z, veinMask );
	} else if ( p.opticsMode == kOpticsModeMultiSensor ) {
		if ( p.cartridgeId == kCartridgeThermalLwirBlackbody ) {
			const float emis = shClamp( aux0 > 0.01f ? aux0 : 0.92f, 0.05f, 0.99f );
			// Stefan-Boltzmann scaled LWIR radiance normalized around 300 K
			const float tNorm = shDiv( tempK, 300.0f );
			const float lwir = emis * tNorm * tNorm * tNorm * tNorm;
			const float hot = shSaturate( shDiv( tempK - 260.0f, 120.0f ) );
			out.emissiveAndSensor = shF4( lwir * shMix( 0.2f, 1.0f, hot ), lwir * hot * 0.75f,
										  lwir * ( 1.0f - hot ) * 0.45f, lwir );
		} else if ( p.cartridgeId == kCartridgeGen3NightVisionPhosphor ) {
			const float nirGain = shClamp( emGain > 0.01f ? emGain : 4.0f, 0.5f, 20.0f );
			const float shot = 0.92f + 0.16f * nB;
			const float p43 = shSaturate( 0.35f * shot ) * nirGain;
			out.emissiveAndSensor = shF4( p43 * 0.18f, p43 * 0.98f, p43 * 0.24f, p43 );
		} else if ( p.cartridgeId == kCartridgeAcousticSonarDepthPulse ) {
			const float waveFront = shExp( -shAbs( depthM - ( 1.5f + 0.5f * shSin( timeSec ) ) ) * 4.0f );
			out.emissiveAndSensor = shF4( 0.08f * waveFront, 0.72f * waveFront, 0.95f * waveFront, waveFront );
		} else if ( p.cartridgeId == kCartridgeXRayAttenuationRadiograph ) {
			const float muAtten = shMax( aux0 > 0.01f ? aux0 : 2.5f, 0.05f );
			const float trans = shExp( -muAtten * depthM );
			out.emissiveAndSensor = shF4( trans, trans, trans, trans );
		} else if ( p.cartridgeId == kCartridgeNonEuclideanPortalRefraction ) {
			const float warp = 0.5f + 0.5f * shSin( ( uCoord * uCoord + vCoord * vCoord ) * 6.0f + timeSec );
			out.emissiveAndSensor = shF4( 0.25f * warp * emGain, 0.55f * warp * emGain, 0.95f * warp * emGain, warp );
		} else if ( p.cartridgeId == kCartridgeAnamorphicHalationFilm ) {
			const float halo = emGain * ( 0.35f + 0.65f * nA );
			out.emissiveAndSensor = shF4( halo * 0.95f, halo * 0.22f, halo * 0.05f, halo );
		}
	} else if ( p.opticsMode != kOpticsModeComplexIorConductor && emGain > 0.0f ) {
		const ShF3 em = shScale3( shClamp3( emOrK, 0.0f, 10.0f ), emGain );
		out.emissiveAndSensor = shF4( em.x, em.y, em.z, emGain );
	}

	const float ndotv = v.z;
	const float ndotl = l.z;
	if ( ndotv <= 1.0e-4f || ndotl <= 1.0e-4f ) {
		return out;
	}

	const ShF3 h = shNormalize3( shAdd3( v, l ) );
	const float ndoth = shSaturate( h.z );
	const float vdoth = shSaturate( shDot3( v, h ) );

	// ---- Layer 1: Top Coat / Liquid Meniscus / Keratin / Glaze ----
	const float fCoat = shFresnelDielectric( vdoth, 1.0f, localCoatIor );
	const float coatGgx = shGgxSpecKernelIso( v, l, h, localCoatRough );
	const ShF3 coatBrdf = shScale3( coatTint, localCoatW * fCoat * coatGgx );
	const float eCoatV = localCoatW * shDielectricSpecBound( ndotv, localCoatIor, localCoatRough );
	const float eCoatL = localCoatW * shDielectricSpecBound( ndotl, localCoatIor, localCoatRough );
	const float tBelowCoat = ( 1.0f - eCoatV ) * ( 1.0f - eCoatL );

	// ---- Layer 2: Charlie/Estevez Micro-Fiber Sheen ----
	const float sheenS = tBelowCoat * localSheenW * shCharlieSheenBrdf( ndotv, ndotl, ndoth, localSheenRough );
	const ShF3 sheenBrdf = shScale3( sheenTint, sheenS );
	const float eSheenV = localSheenW * shCharlieSheenBound( ndotv, localSheenRough );
	const float eSheenL = localSheenW * shCharlieSheenBound( ndotl, localSheenRough );
	const float tBase = tBelowCoat * ( 1.0f - eSheenV ) * ( 1.0f - eSheenL );

	// ---- Layer 3: Base Substrate Evaluator ----
	float ax = kShLibMinAlpha;
	float ay = kShLibMinAlpha;
	shAnisoAlphas( localRough, localAniso, ax, ay );
	const float cosRot = shCos( localAnisoRot );
	const float sinRot = shSin( localAnisoRot );
	const ShF3 vRot = shRotateZ( v, cosRot, sinRot );
	const ShF3 lRot = shRotateZ( l, cosRot, sinRot );
	const ShF3 hRot = shRotateZ( h, cosRot, sinRot );
	const float ggxBase = shGgxSpecKernelAniso( vRot, lRot, hRot, ax, ay );

	ShF3 baseBrdf = shF3( 0.0f, 0.0f, 0.0f );
	float diagPeakLambda = 550.0f;

	if ( p.opticsMode == kOpticsModeComplexIorConductor ) {
		const ShF3 fCond = shFresnelConductorRgb( vdoth, secTint, emOrK );
		const ShF3 condSpec = shScale3( fCond, ggxBase );
		const float eDielV = shDielectricSpecBound( ndotv, localIor, localRough );
		const float eDielL = shDielectricSpecBound( ndotl, localIor, localRough );
		const ShF3 patinaDiff = shScale3( localAlbedo, ( 1.0f - eDielV ) * ( 1.0f - eDielL ) * kShLibInvPi );
		const ShF3 patinaSpec = shScale3( shF3( 1.0f, 1.0f, 1.0f ),
										  shFresnelDielectric( vdoth, 1.0f, localIor ) * ggxBase );
		baseBrdf = shMix3( shAdd3( patinaDiff, patinaSpec ), condSpec, localMetal );
	} else if ( p.opticsMode == kOpticsModeAiryThinFilm ) {
		const float kSub = ( localMetal > 0.5f ) ? 2.8f : 0.0f;
		const ShF3 airy = shAiryThinFilmRgb( vdoth, filmThickNm, filmIor, localIor, kSub );
		const ShF3 specTerm = shScale3( airy, ggxBase );
		const float aBoundV =
			shClamp( shMax( shAiryConstructiveUpperBound( ndotv, filmIor, localIor, kSub ),
							shDielectricSpecBound( ndotv, shMax( filmIor, localIor ), localRough ) ) +
						 0.20f * localRough,
					 0.0f, 0.98f );
		const float aBoundL =
			shClamp( shMax( shAiryConstructiveUpperBound( ndotl, filmIor, localIor, kSub ),
							shDielectricSpecBound( ndotl, shMax( filmIor, localIor ), localRough ) ) +
						 0.20f * localRough,
					 0.0f, 0.98f );
		const ShF3 diffTerm =
			shScale3( localAlbedo, ( 1.0f - localMetal ) * ( 1.0f - aBoundV ) * ( 1.0f - aBoundL ) * kShLibInvPi );
		baseBrdf = shAdd3( specTerm, diffTerm );
		diagPeakLambda = shClamp( 2.0f * filmIor * filmThickNm, 380.0f, 780.0f );
	} else if ( p.opticsMode == kOpticsModeBraggCholesteric ) {
		const float pitchNm = shClamp( aux0 > 50.0f ? aux0 : 210.0f, 140.0f, 650.0f );
		const float nEff = shClamp( localIor, 1.25f, 2.2f );
		const float sin2H = shMax( 1.0f - vdoth * vdoth, 0.0f );
		const float lamBragg = 2.0f * pitchNm * shSqrt( shMax( nEff * nEff - sin2H, 0.05f ) );
		const float braggStr = shClamp( aux1 > 0.01f ? aux1 : 0.72f, 0.0f, 0.95f );
		const ShF3 braggRgb = shWavelengthPeakRgb( lamBragg, 36.0f );
		const float fBase = shFresnelDielectric( vdoth, 1.0f, nEff );
		const ShF3 refl = shF3( shSaturate( fBase + ( 1.0f - fBase ) * braggStr * braggRgb.x ),
								shSaturate( fBase + ( 1.0f - fBase ) * braggStr * braggRgb.y ),
								shSaturate( fBase + ( 1.0f - fBase ) * braggStr * braggRgb.z ) );
		const ShF3 specTerm = shScale3( refl, ggxBase );
		const float fBoundV = shDielectricSpecBound( ndotv, nEff, localRough );
		const float fBoundL = shDielectricSpecBound( ndotl, nEff, localRough );
		const float bBoundV = shClamp( fBoundV + ( 1.0f - fBoundV ) * braggStr, 0.0f, 0.99f );
		const float bBoundL = shClamp( fBoundL + ( 1.0f - fBoundL ) * braggStr, 0.0f, 0.99f );
		const ShF3 diffTerm =
			shScale3( localAlbedo, ( 1.0f - bBoundV ) * ( 1.0f - bBoundL ) * kShLibInvPi );
		baseBrdf = shAdd3( specTerm, diffTerm );
		diagPeakLambda = shClamp( lamBragg, 380.0f, 780.0f );
	} else if ( p.opticsMode == kOpticsModeCauchyDispersion ) {
		const float abbe = shClamp( aux0 > 5.0f ? aux0 : 42.0f, 12.0f, 95.0f );
		const float nR = shCauchyIor( 656.0f, localIor, abbe );
		const float nG = shCauchyIor( 589.0f, localIor, abbe );
		const float nB = shCauchyIor( 486.0f, localIor, abbe );
		ShF3 fDisp = shF3( shFresnelDielectric( vdoth, 1.0f, nR ), shFresnelDielectric( vdoth, 1.0f, nG ),
						   shFresnelDielectric( vdoth, 1.0f, nB ) );
		if ( ( p.featureFlags & kCartridgeFlagBirefringent ) != 0u ) {
			const float deltaN = shClamp( aux1, 0.01f, 0.35f );
			const ShF3 fExtra = shF3( shFresnelDielectric( vdoth, 1.0f, nR + deltaN ),
									  shFresnelDielectric( vdoth, 1.0f, nG + deltaN ),
									  shFresnelDielectric( vdoth, 1.0f, nB + deltaN ) );
			fDisp = shMix3( fDisp, fExtra, 0.5f );
		}
		const ShF3 specTerm = shScale3( fDisp, ggxBase );
		const float maxN = shMax( nB + ( ( p.featureFlags & kCartridgeFlagBirefringent ) != 0u ? aux1 : 0.0f ),
								  localIor );
		const float eV = shDielectricSpecBound( ndotv, maxN, localRough );
		const float eL = shDielectricSpecBound( ndotl, maxN, localRough );
		const ShF3 bodyScatter = shScale3( localAlbedo, 0.45f * ( 1.0f - eV ) * ( 1.0f - eL ) * kShLibInvPi );
		baseBrdf = shAdd3( specTerm, bodyScatter );
	} else if ( p.opticsMode == kOpticsModeMarschnerHair ) {
		const float fCuticle = shFresnelDielectric( vdoth, 1.0f, localIor );
		const ShF3 rLobe = shScale3( shF3( 1.0f, 1.0f, 1.0f ), 0.45f * fCuticle * ggxBase );
		const float trtGgx = shGgxSpecKernelIso( v, l, h, shClamp( localRough * 1.45f, 0.12f, 0.95f ) );
		const ShF3 trtLobe = shScale3( shMul3( localAlbedo, shClamp3( secTint, 0.0f, 1.0f ) ), 0.30f * trtGgx );
		const ShF3 msLobe = shScale3( localAlbedo, 0.25f * kShLibInvPi );
		baseBrdf = shAdd3( shAdd3( rLobe, trtLobe ), msLobe );
	} else if ( p.opticsMode == kOpticsModeGlintDualLobe ) {
		const float glintMask = shSmoothstep( 0.62f, 0.88f, nB ) * shClamp( aux1 > 0.01f ? aux1 : 0.45f, 0.0f, 0.90f );
		const float glintGgx = shGgxSpecKernelIso( v, l, h, localCoatRough );
		const float fDiel = shFresnelDielectric( vdoth, 1.0f, localIor );
		const ShF3 fMetal = shFresnelSchlickRgb( vdoth, localAlbedo );
		const ShF3 fSpec = shMix3( shF3( fDiel, fDiel, fDiel ), fMetal, localMetal );
		const ShF3 specMix = shScale3( fSpec, shMix( ggxBase, glintGgx, glintMask ) );
		const float eV = shMax( shDielectricSpecBound( ndotv, localIor, localRough ),
								shDielectricSpecBound( ndotv, localIor, localCoatRough ) );
		const float eL = shMax( shDielectricSpecBound( ndotl, localIor, localRough ),
								shDielectricSpecBound( ndotl, localIor, localCoatRough ) );
		const ShF3 diffTerm =
			shScale3( localAlbedo, ( 1.0f - localMetal ) * ( 1.0f - eV ) * ( 1.0f - eL ) * kShLibInvPi );
		baseBrdf = shAdd3( specMix, diffTerm );
	} else {
		// kOpticsModeStandardPbr, kOpticsModeStylized, kOpticsModeMultiSensor passive BRDF
		const float fDielVdh = shFresnelDielectric( vdoth, 1.0f, localIor );
		const ShF3 fMetalVdh = shFresnelSchlickRgb( vdoth, localAlbedo );
		const ShF3 fSpec = shMix3( shF3( fDielVdh, fDielVdh, fDielVdh ), fMetalVdh, localMetal );
		const ShF3 specTerm = shScale3( fSpec, ggxBase );
		const float eV = shDielectricSpecBound( ndotv, localIor, localRough );
		const float eL = shDielectricSpecBound( ndotl, localIor, localRough );

		// Convex reciprocal dermal/epidermal SSS blend
		const ShF3 dermal = shClamp3( secTint, 0.0f, 1.0f );
		const float grazingSym = 0.5f * ( ( 1.0f - ndotv ) + ( 1.0f - ndotl ) );
		const ShF3 effAlbedo = shMix3( localAlbedo, dermal, localSssW * ( 0.35f + 0.65f * grazingSym ) );
		const float sssAtten = shMix( 1.0f, shDiv( 1.0f, 1.0f + 0.25f * ( 1.0f - ndotv ) * ( 1.0f - ndotl ) ),
									  localSssW );
		const ShF3 diffTerm =
			shScale3( effAlbedo, ( 1.0f - localMetal ) * ( 1.0f - eV ) * ( 1.0f - eL ) * kShLibInvPi * sssAtten );
		baseBrdf = shAdd3( specTerm, diffTerm );

		if ( p.opticsMode == kOpticsModeStylized ) {
			if ( p.cartridgeId == kCartridgeQuantizedCelToon ) {
				const float bands = shClamp( aux0 > 1.0f ? aux0 : 4.0f, 2.0f, 8.0f );
				const float symRamp = shSqrt( ndotv * ndotl );
				const float qBand = shDiv( shFloor( symRamp * bands + 0.5f ), bands );
				const float toonScale = shClamp( 0.45f + 0.55f * qBand, 0.15f, 1.0f );
				baseBrdf = shScale3( baseBrdf, toonScale );
			} else if ( p.cartridgeId == kCartridgeCrossHatchInkEngraving ) {
				const float h1 = 0.5f + 0.5f * shSin( ( uCoord + vCoord ) * freq * kShLibTwoPi );
				const float h2 = 0.5f + 0.5f * shSin( ( uCoord - vCoord ) * freq * kShLibTwoPi );
				const float ink = shMix( 0.22f, 1.0f, shSmoothstep( 0.20f, 0.75f, h1 * 0.6f + h2 * 0.4f ) );
				baseBrdf = shScale3( baseBrdf, ink );
			} else if ( p.cartridgeId == kCartridgeSilhouetteInkContour ) {
				const float rimInk = shSmoothstep( 0.12f, 0.38f, shMin( ndotv, ndotl ) );
				baseBrdf = shScale3( baseBrdf, shMix( 0.08f, 1.0f, rimInk ) );
			}
		} else if ( p.opticsMode == kOpticsModeMultiSensor ) {
			if ( p.cartridgeId == kCartridgeThermalLwirBlackbody ) {
				const float emis = shClamp( aux0 > 0.01f ? aux0 : 0.92f, 0.05f, 0.99f );
				baseBrdf = shScale3( baseBrdf, 1.0f - emis );
			} else if ( p.cartridgeId == kCartridgeAcousticSonarDepthPulse ) {
				const float zRatio = shClamp( aux1 > 0.1f ? aux1 : 3.5f, 0.1f, 50.0f );
				const float rAc = shDiv( zRatio - 1.0f, zRatio + 1.0f );
				baseBrdf = shScale3( baseBrdf, rAc * rAc );
			} else if ( p.cartridgeId == kCartridgeXRayAttenuationRadiograph ) {
				baseBrdf = shScale3( baseBrdf, 0.25f );
			}
		}
	}

	const ShF3 combined = shScale3( shAdd3( shAdd3( coatBrdf, sheenBrdf ), shScale3( baseBrdf, tBase ) ), cavityAo );
	const ShF3 safeBrdf = shF3( shMax( shSanitize( combined.x, 0.0f ), 0.0f ),
								shMax( shSanitize( combined.y, 0.0f ), 0.0f ),
								shMax( shSanitize( combined.z, 0.0f ), 0.0f ) );

	out.brdfAndEnergyBound = shF4( safeBrdf.x, safeBrdf.y, safeBrdf.z, 1.0f );
	out.diagnostics = shF4( shMaxComp3( baseBrdf ), shMaxComp3( shAdd3( coatBrdf, sheenBrdf ) ), diagPeakLambda, 1.0f );
	return out;
}

// ============================================================================
// MIS Balance-Heuristic White-Furnace Integrator (CPU C++20 <-> Metal 3.1)
// ============================================================================

inline float shRadicalInverse( uint32_t bits ) {
	ORRA_SHLIB_NO_FP_CONTRACT
	bits = ( bits << 16u ) | ( bits >> 16u );
	bits = ( ( bits & 0x55555555u ) << 1u ) | ( ( bits & 0xAAAAAAAAu ) >> 1u );
	bits = ( ( bits & 0x33333333u ) << 2u ) | ( ( bits & 0xCCCCCCCCu ) >> 2u );
	bits = ( ( bits & 0x0F0F0F0Fu ) << 4u ) | ( ( bits & 0xF0F0F0F0u ) >> 4u );
	bits = ( ( bits & 0x00FF00FFu ) << 8u ) | ( ( bits & 0xFF00FF00u ) >> 8u );
	return static_cast<float>( bits ) * 2.3283064365386963e-10f;
}

inline ShF2 shHammersley( uint32_t i, uint32_t n ) {
	ORRA_SHLIB_NO_FP_CONTRACT
	return ShF2{ shDiv( static_cast<float>( i ) + 0.5f,
						static_cast<float>( n > 0u ? n : 1u ) ),
				 shRadicalInverse( i ) };
}

inline ShF3 shSampleCosineHemi( ShF2 u ) {
	ORRA_SHLIB_NO_FP_CONTRACT
	const float r = shSqrt( shClamp( u.x, 0.0f, 0.999999f ) );
	const float phi = kShLibTwoPi * u.y;
	return shF3( r * shCos( phi ), r * shSin( phi ), shSqrt( shMax( 0.0f, 1.0f - r * r ) ) );
}

inline ShF3 shSampleGgxVndfAniso( ShF3 v, float ax, float ay, ShF2 u ) {
	ORRA_SHLIB_NO_FP_CONTRACT
	const ShF3 vh = shNormalize3( shF3( ax * v.x, ay * v.y, v.z ) );
	const float lenSq = vh.x * vh.x + vh.y * vh.y;
	const ShF3 t1 = ( lenSq > 1.0e-12f ) ? shScale3( shF3( -vh.y, vh.x, 0.0f ), shDiv( 1.0f, shSqrt( lenSq ) ) )
										 : shF3( 1.0f, 0.0f, 0.0f );
	const ShF3 t2 = shF3( vh.y * t1.z - vh.z * t1.y, vh.z * t1.x - vh.x * t1.z, vh.x * t1.y - vh.y * t1.x );
	const float r = shSqrt( shClamp( u.x, 0.0f, 0.999999f ) );
	const float phi = kShLibTwoPi * u.y;
	const float p1 = r * shCos( phi );
	const float s = 0.5f * ( 1.0f + vh.z );
	const float p2 = ( 1.0f - s ) * shSqrt( shMax( 0.0f, 1.0f - p1 * p1 ) ) + s * r * shSin( phi );
	const float p3 = shSqrt( shMax( 0.0f, 1.0f - p1 * p1 - p2 * p2 ) );
	const ShF3 nh = shAdd3( shAdd3( shScale3( t1, p1 ), shScale3( t2, p2 ) ), shScale3( vh, p3 ) );
	return shNormalize3( shF3( ax * nh.x, ay * nh.y, shMax( nh.z, 1.0e-6f ) ) );
}

inline float shPdfGgxVndfAniso( ShF3 v, ShF3 l, float ax, float ay ) {
	ORRA_SHLIB_NO_FP_CONTRACT
	if ( v.z <= 1.0e-4f || l.z <= 1.0e-4f ) {
		return 0.0f;
	}
	const ShF3 h = shNormalize3( shAdd3( v, l ) );
	if ( h.z <= 1.0e-5f ) {
		return 0.0f;
	}
	const float d = shGgxDAniso( h, ax, ay );
	const float g1 = shDiv( 1.0f, 1.0f + shGgxLambdaAniso( v, ax, ay ) );
	return shDiv( d * g1, shMax( 4.0f * v.z, 1.0e-6f ) );
}

inline CartridgeWhiteFurnaceResult integrateCartridgeWhiteFurnaceImpl( CanonicalCartridgeParams p,
																	   CartridgeWhiteFurnaceQuery q ) {
	ORRA_SHLIB_NO_FP_CONTRACT

	const float mu = shClamp( q.cosThetaV, 0.05f, 1.0f );
	const float sinV = shSqrt( shMax( 0.0f, 1.0f - mu * mu ) );
	const ShF3 v = shF3( sinV, 0.0f, mu );
	const uint32_t totalN = q.sampleCount >= 24u ? q.sampleCount : 24u;

	// Match exact local roughness (including decay/wet modulation) & anisotropy of the cartridge
	const float freq = shClamp( p.sheenRoughSssFreqAux.z, 0.5f, 400.0f );
	const uint32_t seed = p.cartridgeId * 977u + 131u;
	const float uCoord = shClamp( q.uvWetDecayPad.x, -1000.0f, 1000.0f );
	const float vCoord = shClamp( q.uvWetDecayPad.y, -1000.0f, 1000.0f );
	const float wetness = shSaturate( q.uvWetDecayPad.z );
	const float decay = shSaturate( q.uvWetDecayPad.w );
	const float nA = shValueNoise2D( uCoord * freq, vCoord * freq, seed );
	const float nB = shValueNoise2D( uCoord * ( freq * 2.07f ) + 7.3f, vCoord * ( freq * 2.07f ) - 3.1f, seed + 29u );

	float effRough = shClamp( p.baseAlbedoAndRoughness.w, kShLibMinRoughness, 1.0f );
	if ( ( p.featureFlags & kCartridgeFlagDecayCoupled ) != 0u ) {
		const float dEff = shSaturate( shMax( decay, shSanitize( p.secondaryTintAndParam.w, 0.0f ) ) );
		const float patchMask = shSmoothstep( 0.25f, 0.75f, nA * 0.7f + nB * 0.3f ) * dEff;
		effRough = shClamp( shMix( effRough, shClamp( effRough + 0.22f, 0.05f, 0.96f ), patchMask ),
							kShLibMinRoughness, 1.0f );
	}
	float effCoatRough = shClamp( p.coatRoughIorFilmThickIor.x, kShLibMinRoughness, 1.0f );
	if ( ( p.featureFlags & kCartridgeFlagWetCapillary ) != 0u ) {
		const float wEff = shSaturate( shMax( wetness, shSanitize( p.sheenRoughSssFreqAux.w, 0.0f ) ) );
		effCoatRough = shMix( effCoatRough, 0.05f, wEff );
	}

	float ax = kShLibMinAlpha;
	float ay = kShLibMinAlpha;
	shAnisoAlphas( effRough, p.metalIorAnisoRot.z, ax, ay );
	const float rot = shSanitize( p.metalIorAnisoRot.w, 0.0f );
	const float cRot = shCos( rot );
	const float sRot = shSin( rot );
	const ShF3 vRot = shRotateZ( v, cRot, sRot );
	const float aCoat = shClamp( effCoatRough * effCoatRough, kShLibMinAlpha, 1.0f );

	const uint32_t nCos = totalN / 3u;
	const uint32_t nGgx1 = totalN / 3u;
	const uint32_t nGgx2 = totalN - nCos - nGgx1;
	const float wCos = shDiv( static_cast<float>( nCos ), static_cast<float>( totalN ) );
	const float wGgx1 = shDiv( static_cast<float>( nGgx1 ), static_cast<float>( totalN ) );
	const float wGgx2 = shDiv( static_cast<float>( nGgx2 ), static_cast<float>( totalN ) );

	ShF3 sumRgb = shF3( 0.0f, 0.0f, 0.0f );
	float minChanSeen = 1.0e9f;
	uint32_t nonFiniteCount = 0u;

	for ( uint32_t s = 0u; s < totalN; ++s ) {
		ShF3 l = shF3( 0.0f, 0.0f, 1.0f );
		if ( s < nCos ) {
			l = shSampleCosineHemi( shHammersley( s, nCos ) );
		} else if ( s < nCos + nGgx1 ) {
			const ShF3 hR = shSampleGgxVndfAniso( vRot, ax, ay, shHammersley( s - nCos, nGgx1 ) );
			const float vh = shDot3( vRot, hR );
			const ShF3 lR = shNormalize3( shSub3( shScale3( hR, 2.0f * vh ), vRot ) );
			// Rotate back by +rot
			l = shRotateZ( lR, cRot, -sRot );
		} else {
			const ShF3 hC = shSampleGgxVndfAniso( v, aCoat, aCoat, shHammersley( s - nCos - nGgx1, nGgx2 ) );
			const float vh = shDot3( v, hC );
			l = shNormalize3( shSub3( shScale3( hC, 2.0f * vh ), v ) );
		}

		if ( l.z <= 1.0e-4f ) {
			continue;
		}
		const ShF3 lRot = shRotateZ( l, cRot, sRot );
		const float pCos = l.z * kShLibInvPi;
		const float pGgx1 = shPdfGgxVndfAniso( vRot, lRot, ax, ay );
		const float pGgx2 = shPdfGgxVndfAniso( v, l, aCoat, aCoat );
		const float pMix = wCos * pCos + wGgx1 * pGgx1 + wGgx2 * pGgx2;
		if ( pMix <= 1.0e-7f || !shIsFinite( pMix ) ) {
			continue;
		}

		CartridgeEvalInput inSample;
		inSample.viewDirAndTempK = shF4( v.x, v.y, v.z, q.tempK );
		inSample.lightDirAndTimeSec = shF4( l.x, l.y, l.z, 0.0f );
		inSample.uvAndWetDecay = q.uvWetDecayPad;
		inSample.cartridgeIndex = q.cartridgeIndex;
		inSample.flags = 0u;
		inSample.thicknessOrDepthM = 0.02f;
		inSample.pad0 = 0.0f;

		const CartridgeEvalOutput ev = evaluateCanonicalCartridgeCoreImpl( p, inSample );
		if ( !shIsFinite( ev.brdfAndEnergyBound.x ) || !shIsFinite( ev.brdfAndEnergyBound.y ) ||
			 !shIsFinite( ev.brdfAndEnergyBound.z ) ) {
			++nonFiniteCount;
			continue;
		}
		const float mChan = shMin( ev.brdfAndEnergyBound.x, shMin( ev.brdfAndEnergyBound.y, ev.brdfAndEnergyBound.z ) );
		minChanSeen = shMin( minChanSeen, mChan );
		const float weight = shDiv( l.z, pMix );
		sumRgb = shAdd3( sumRgb, shScale3( shF3( ev.brdfAndEnergyBound.x, ev.brdfAndEnergyBound.y,
												 ev.brdfAndEnergyBound.z ),
										   weight ) );
	}

	const float invN = shDiv( 1.0f, static_cast<float>( totalN ) );
	const ShF3 albedo = shScale3( sumRgb, invN );
	CartridgeWhiteFurnaceResult res;
	res.directionalAlbedoAndMax = shF4( albedo.x, albedo.y, albedo.z, shMaxComp3( albedo ) );
	res.stats = shF4( minChanSeen < 1.0e8f ? minChanSeen : 0.0f, mu, static_cast<float>( totalN ),
					  static_cast<float>( nonFiniteCount ) );
	return res;
}

inline CartridgeReciprocityResult evaluateCartridgeReciprocityImpl( CanonicalCartridgeParams p,
																	CartridgeEvalInput in ) {
	ORRA_SHLIB_NO_FP_CONTRACT

	const CartridgeEvalOutput evVL = evaluateCanonicalCartridgeCoreImpl( p, in );
	CartridgeEvalInput swapped = in;
	swapped.viewDirAndTempK = shF4( in.lightDirAndTimeSec.x, in.lightDirAndTimeSec.y, in.lightDirAndTimeSec.z,
									in.viewDirAndTempK.w );
	swapped.lightDirAndTimeSec = shF4( in.viewDirAndTempK.x, in.viewDirAndTempK.y, in.viewDirAndTempK.z,
									   in.lightDirAndTimeSec.w );
	const CartridgeEvalOutput evLV = evaluateCanonicalCartridgeCoreImpl( p, swapped );

	const float dx = shAbs( evVL.brdfAndEnergyBound.x - evLV.brdfAndEnergyBound.x );
	const float dy = shAbs( evVL.brdfAndEnergyBound.y - evLV.brdfAndEnergyBound.y );
	const float dz = shAbs( evVL.brdfAndEnergyBound.z - evLV.brdfAndEnergyBound.z );
	const float maxDiff = shMax( dx, shMax( dy, dz ) );

	CartridgeReciprocityResult res;
	res.brdfVLAndMaxDiff = shF4( evVL.brdfAndEnergyBound.x, evVL.brdfAndEnergyBound.y, evVL.brdfAndEnergyBound.z,
								 maxDiff );
	res.brdfLVAndValid = shF4( evLV.brdfAndEnergyBound.x, evLV.brdfAndEnergyBound.y, evLV.brdfAndEnergyBound.z,
							   ( evVL.diagnostics.w > 0.5f && evLV.diagnostics.w > 0.5f ) ? 1.0f : 0.0f );
	return res;
}

} // namespace shlib_detail

namespace furnace_detail {
using shlib_detail::shHammersley;
using shlib_detail::shPdfGgxVndfAniso;
using shlib_detail::shRadicalInverse;
using shlib_detail::shSampleCosineHemi;
using shlib_detail::shSampleGgxVndfAniso;
} // namespace furnace_detail

inline CartridgeEvalOutput evaluateCanonicalCartridgeCore( CanonicalCartridgeParams p, CartridgeEvalInput in ) {
	return shlib_detail::evaluateCanonicalCartridgeCoreImpl( p, in );
}

inline CartridgeWhiteFurnaceResult integrateCartridgeWhiteFurnace( CanonicalCartridgeParams p,
																   CartridgeWhiteFurnaceQuery q ) {
	return shlib_detail::integrateCartridgeWhiteFurnaceImpl( p, q );
}

inline CartridgeReciprocityResult evaluateCartridgeReciprocity( CanonicalCartridgeParams p, CartridgeEvalInput in ) {
	return shlib_detail::evaluateCartridgeReciprocityImpl( p, in );
}

} // namespace shaders
} // namespace engine

#endif // ORRA_ENGINE_SHADERS_CANONICAL_SHADER_LIBRARY_H
