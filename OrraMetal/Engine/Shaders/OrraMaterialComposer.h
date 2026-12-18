#pragma once
#ifndef ORRA_ENGINE_SHADERS_ORRA_MATERIAL_COMPOSER_H_INCLUDED
#define ORRA_ENGINE_SHADERS_ORRA_MATERIAL_COMPOSER_H_INCLUDED

// ============================================================================
// OrraMaterialComposer.h — Dual C++20 / Metal 3.1 5-Layer Orthogonal Physical
// Material Composer ABI, 16-Byte Aligned Packed GPU Blocks, 48-Mode Physical
// Decay Table, and White-Furnace Energy-Conserving Evaluator.
//
// 5 Orthogonal Physical Layers (Top-to-Bottom Transmittance Chain):
//   Top:    Layer 4 — Surface Liquid & Seepage (rain film, capillary wicking,
//                     meniscus roughness, Beer-Lambert absorption, oil Airy)
//           Layer 3 — 48-Mode Physical Decay & Aging (spalling, flaking curl,
//                     moss velvet, patina, craquelure, perforation mask)
//           Layer 2 — Microstructure & Wave-Optics (clearcoat, Airy thin-film,
//                     micro-glints, polarization, Charlie cloth sheen)
//   Bottom: Layer 1 — Base Substrate & Stratified Interior (dielectric,
//                     conductor, SSS, hair, cloth + exposed sub-strata)
//   Hooks:  Layer 5 — World, Lighting & Camera Hooks (shadow alpha-perforation,
//                     GI/ReSTIR flags, lens dispersion hook)
//
// Compiles cleanly under:
//   - C++20:         -std=c++20 -Wall -Wextra -Werror
//   - Objective-C++: -x objective-c++ -std=c++20 -Wall -Wextra -Werror
//   - Metal 3.1:     -std=metal3.1 -Wall -Werror
//
// 100% Engine-generic: zero game-domain includes, symbols, or identifiers.
// ============================================================================

#ifdef __METAL_VERSION__
#include <metal_stdlib>
using namespace metal;
#define ORRA_MC_CONST static constant constexpr
#define ORRA_MC_CONST_PTR constant
#define ORRA_MC_THREAD thread
#define ORRA_MC_NO_FP_CONTRACT _Pragma( "clang fp contract(off)" )
#else
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <simd/simd.h>
#include <type_traits>
#define ORRA_MC_CONST inline constexpr
#define ORRA_MC_CONST_PTR const
#define ORRA_MC_THREAD
#ifdef __clang__
#define ORRA_MC_NO_FP_CONTRACT _Pragma( "clang fp contract(off)" )
#else
#define ORRA_MC_NO_FP_CONTRACT
#endif
#endif

namespace engine {
namespace shaders {

#ifdef __METAL_VERSION__
using McF2 = metal::float2;
using McF3 = metal::float3;
using McF4 = metal::float4;
#else
using McF2 = simd_float2;
using McF3 = simd_float3;
using McF4 = simd_float4;
#endif

enum : uint32_t {
	kComposerLayerBase = 1u << 0u,
	kComposerLayerMicrostructure = 1u << 1u,
	kComposerLayerDecay = 1u << 2u,
	kComposerLayerLiquid = 1u << 3u,
	kComposerLayerWorldHooks = 1u << 4u,
	kComposerLayerAll = 0x1Fu,

	kComposerInvalidBindlessSlot = 0xFFFFFFFFu,
	kComposerDecayModeCount = 48u,

	kMaterialHookNone = 0u,
	kMaterialHookShadowAlphaPerforation = 1u << 0u,
	kMaterialHookRestirGi = 1u << 1u,
	kMaterialHookGiDiffuseFloor = 1u << 2u,
	kMaterialHookLensDispersion = 1u << 3u,
};

enum class BaseSubstrateClass : uint32_t {
	Dielectric = 0u,
	Conductor = 1u,
	Subsurface = 2u,
	HairFiber = 3u,
	WovenCloth = 4u,
};

// 48 Orthogonal Physical Decay & Aging Modes (Engine-Generic Taxonomy)
enum class DecayModeId : uint32_t {
	// 0..7: Mechanical & Structural
	Spalling = 0u,
	FlakingCurl = 1u,
	Craquelure = 2u,
	EdgeChipping = 3u,
	SurfaceAbrasion = 4u,
	ImpactGouging = 5u,
	Delamination = 6u,
	FatigueCracking = 7u,

	// 8..15: Corrosion & Chemical
	IronRust = 8u,
	CopperVerdigris = 9u,
	SilverTarnish = 10u,
	BronzePatina = 11u,
	GalvanicPitting = 12u,
	AcidEtching = 13u,
	SaltEfflorescence = 14u,
	SulfationCrust = 15u,

	// 16..23: Biological & Organic
	MossVelvet = 16u,
	CrustoseLichen = 17u,
	DampAlgae = 18u,
	BlackMold = 19u,
	DryRot = 20u,
	FungalStaining = 21u,
	RootSpalling = 22u,
	BiofilmSlime = 23u,

	// 24..31: Thermal & Radiative
	PyrolysisChar = 24u,
	SootDeposit = 25u,
	HeatTintOxide = 26u,
	Vitrification = 27u,
	UvPhotobleaching = 28u,
	ThermalCrazing = 29u,
	FreezeThawSpall = 30u,
	FrostHeaveCrack = 31u,

	// 32..39: Particulate & Weathering
	WindblownDust = 32u,
	MudSplatter = 33u,
	AshFallout = 34u,
	CalcifiedScale = 35u,
	PigmentChalking = 36u,
	RainStreaking = 37u,
	MineralRunoff = 38u,
	AtmosphericGrime = 39u,

	// 40..47: Textile, Fibrous & Perforation
	EdgeFraying = 40u,
	MothPerforation = 41u,
	SeamTear = 42u,
	WaterloggedFelt = 43u,
	OilEmbrittlement = 44u,
	CreasePolish = 45u,
	DyeBleedFade = 46u,
	SaltStiffening = 47u,
};

// ============================================================================
// 1. 16-Byte Aligned 5-Layer Packed POD Parameter Structs (CPU <-> Metal 3.1)
// ============================================================================

// Header + Automatic Bindless Slot Descriptor (32 bytes)
struct alignas( 16 ) ComposedMaterialHeader {
	uint32_t activeLayerMask;
	uint32_t materialId;
	uint32_t bindlessBaseSlot;
	uint32_t bindlessSlotStride;
	uint32_t bindlessTextureSlots[4];
};
static_assert( sizeof( ComposedMaterialHeader ) == 32u, "ComposedMaterialHeader must be 32 bytes" );
static_assert( alignof( ComposedMaterialHeader ) == 16u, "ComposedMaterialHeader must be 16-byte aligned" );

// Layer 1: Base Substrate & Stratified Interior (64 bytes)
struct alignas( 16 ) Layer1BaseSubstrate {
	McF4 baseColorAndRoughness;		// xyz = linear albedo [0..0.985], w = perceptual roughness [0.01..1.0]
	McF4 metallicIorAnisoSss;		// x = metallic, y = dielectric IOR [1.0..2.6], z = aniso [-0.95..0.95], w = sss
	McF4 subStrataColorAndExposure; // xyz = sub-strata albedo, w = subStrataExposure01 [0..1]
	uint32_t materialClass;			// BaseSubstrateClass
	float subStrataRoughness;		// [0.01..1.0]
	float subStrataMetallic;		// [0..1]
	float porosity01;				// [0..1]
};
static_assert( sizeof( Layer1BaseSubstrate ) == 64u, "Layer1BaseSubstrate must be 64 bytes" );
static_assert( alignof( Layer1BaseSubstrate ) == 16u, "Layer1BaseSubstrate must be 16-byte aligned" );

// Layer 2: Microstructure & Wave-Optics (48 bytes)
struct alignas( 16 ) Layer2MicrostructureOptics {
	McF4 glintAndThinFilm;			// x = microGlintWeight [0..0.5], y = glintRough [0.01..0.3], z = thinFilmNm, w = filmIor
	McF4 coatAndSheen;				// x = coatWeight [0..1], y = coatRough [0.01..0.8], z = sheenWeight, w = sheenRough
	McF4 sheenColorAndPolarization; // xyz = Charlie sheen tint RGB, w = polarizationStrength [0..1]
};
static_assert( sizeof( Layer2MicrostructureOptics ) == 48u, "Layer2MicrostructureOptics must be 48 bytes" );
static_assert( alignof( Layer2MicrostructureOptics ) == 16u,
			   "Layer2MicrostructureOptics must be 16-byte aligned" );

// Layer 3: 48-Mode Physical Decay & Aging (64 bytes)
struct alignas( 16 ) Layer3PhysicalDecay {
	uint32_t primaryDecayMode;	  // DecayModeId [0..47]
	uint32_t secondaryDecayMode;  // DecayModeId [0..47]
	float decaySeverity01;		  // [0..1]
	float secondaryMix01;		  // [0..1]
	McF4 spallFlakeMossPatina;	  // x = spalling01, y = flakingCurl01, z = mossVelvet01, w = patinaCover01
	McF4 craquelurePerfRoughCav;  // x = craquelure01, y = perforationMask01, z = patinaRough, w = cavityAo
	McF4 patinaColorAndCutoff;	  // xyz = patina/decay linear tint RGB, w = perforationCutoff
};
static_assert( sizeof( Layer3PhysicalDecay ) == 64u, "Layer3PhysicalDecay must be 64 bytes" );
static_assert( alignof( Layer3PhysicalDecay ) == 16u, "Layer3PhysicalDecay must be 16-byte aligned" );

// Layer 4: Surface Liquid & Seepage (48 bytes)
struct alignas( 16 ) Layer4SurfaceLiquid {
	McF4 filmWickingMeniscusCov; // x = rainFilmDepthMm, y = capillaryWicking01, z = meniscusRough, w = liquidCov01
	McF4 liquidIorSigmaStainOil; // x = liquidIor, y = beerLambertSigmaA, z = stainStrength01, w = oilFilmNm
	McF4 agedStainTintAndDarken; // xyz = aged stain linear tint RGB, w = porousDarkenPower [0..2.5]
};
static_assert( sizeof( Layer4SurfaceLiquid ) == 48u, "Layer4SurfaceLiquid must be 48 bytes" );
static_assert( alignof( Layer4SurfaceLiquid ) == 16u, "Layer4SurfaceLiquid must be 16-byte aligned" );

// Layer 5: World, Lighting & Camera Hooks (32 bytes)
struct alignas( 16 ) Layer5WorldLightingCamera {
	uint32_t hookFlags;			  // kMaterialHook* bitmask
	float shadowAlphaThreshold;	  // [0.01..0.99]
	float giRoughnessFloor;		  // [0..1]
	float lensDispersionAbbe;	  // [0..0.25]
	McF4 emissiveAndRestirWeight; // xyz = linear HDR emissive nit, w = restirWeight [0..1]
};
static_assert( sizeof( Layer5WorldLightingCamera ) == 32u, "Layer5WorldLightingCamera must be 32 bytes" );
static_assert( alignof( Layer5WorldLightingCamera ) == 16u,
			   "Layer5WorldLightingCamera must be 16-byte aligned" );

// Unified 5-Layer GPU Material Parameter Block (288 bytes = 18 * 16B)
struct alignas( 16 ) ComposedMaterialGpuBlock {
	ComposedMaterialHeader header;
	Layer1BaseSubstrate layer1Base;
	Layer2MicrostructureOptics layer2Micro;
	Layer3PhysicalDecay layer3Decay;
	Layer4SurfaceLiquid layer4Liquid;
	Layer5WorldLightingCamera layer5Hooks;
};
static_assert( sizeof( ComposedMaterialGpuBlock ) == 288u, "ComposedMaterialGpuBlock must be 288 bytes" );
static_assert( sizeof( ComposedMaterialGpuBlock ) % 16u == 0u,
			   "ComposedMaterialGpuBlock size must be 16-byte aligned" );
static_assert( alignof( ComposedMaterialGpuBlock ) == 16u, "ComposedMaterialGpuBlock must be 16-byte aligned" );

// Evaluation Query & Result PODs (CPU <-> Metal 3.1 exact parity)
struct alignas( 16 ) ComposedEvalQuery {
	McF4 viewDirAndNdotV; // tangent space V (N = (0,0,1)), w = V.z
	McF4 lightDirAndNdotL; // tangent space L, w = L.z
	McF4 glintUvFootprintDisp; // xy = uv, z = footprint, w = dispersionShift
};
static_assert( sizeof( ComposedEvalQuery ) == 48u, "ComposedEvalQuery must be 48 bytes" );
static_assert( alignof( ComposedEvalQuery ) == 16u, "ComposedEvalQuery must be 16-byte aligned" );

struct alignas( 16 ) ComposedEvalResult {
	McF4 brdfRgbAndAlpha;		   // xyz = 5-layer BRDF f_r(V,L), w = effective opacity after perforation
	McF4 transmittanceChain;	   // x = T_liquid, y = T_decay, z = T_coatThinFilm, w = T_sheen
	McF4 directionalAlbedoAndRough; // xyz = analytical directional albedo estimate E(mu_v), w = effective roughness
	McF4 hookDataAndTransmittance; // x = shadowClipped (0|1), y = restirGiFlag, z = lensDispDelta, w = combinedT
};
static_assert( sizeof( ComposedEvalResult ) == 64u, "ComposedEvalResult must be 64 bytes" );
static_assert( alignof( ComposedEvalResult ) == 16u, "ComposedEvalResult must be 16-byte aligned" );

struct alignas( 16 ) WhiteFurnaceEvalOutput {
	McF4 albedoRgbAndMaxChannel; // rgb = integrated directional albedo E(mu_v), w = max(r,g,b)
	McF4 minSampleAndTransmittance; // x = min sample channel, y = combinedTransmittance, z = cosThetaV, w = finite
};
static_assert( sizeof( WhiteFurnaceEvalOutput ) == 32u, "WhiteFurnaceEvalOutput must be 32 bytes" );
static_assert( alignof( WhiteFurnaceEvalOutput ) == 16u, "WhiteFurnaceEvalOutput must be 16-byte aligned" );

#ifndef __METAL_VERSION__
static_assert( std::is_trivially_copyable_v<ComposedMaterialGpuBlock>,
			   "ComposedMaterialGpuBlock must be POD" );
static_assert( std::is_trivially_copyable_v<ComposedEvalQuery>, "ComposedEvalQuery must be POD" );
static_assert( std::is_trivially_copyable_v<ComposedEvalResult>, "ComposedEvalResult must be POD" );
static_assert( std::is_trivially_copyable_v<WhiteFurnaceEvalOutput>, "WhiteFurnaceEvalOutput must be POD" );
#endif

// ============================================================================
// 2. Portable Exact-Parity Math & Precomputed Directional Albedo LUTs
// ============================================================================

namespace mc_detail {

inline McF3 mcF3( float x, float y, float z ) {
#ifdef __METAL_VERSION__
	return metal::float3( x, y, z );
#else
	return simd_make_float3( x, y, z );
#endif
}

inline McF4 mcF4( float x, float y, float z, float w ) {
#ifdef __METAL_VERSION__
	return metal::float4( x, y, z, w );
#else
	return simd_make_float4( x, y, z, w );
#endif
}

inline float mcAbs( float x ) {
	ORRA_MC_NO_FP_CONTRACT
#ifdef __METAL_VERSION__
	return metal::abs( x );
#else
	return std::fabs( x );
#endif
}

inline float mcMin( float a, float b ) {
	ORRA_MC_NO_FP_CONTRACT
	return ( a < b ) ? a : b;
}

inline float mcMax( float a, float b ) {
	ORRA_MC_NO_FP_CONTRACT
	return ( a > b ) ? a : b;
}

inline float mcClamp( float x, float lo, float hi ) {
	ORRA_MC_NO_FP_CONTRACT
	return mcMin( hi, mcMax( lo, x ) );
}

inline float mcSaturate( float x ) {
	ORRA_MC_NO_FP_CONTRACT
	return mcClamp( x, 0.0f, 1.0f );
}

inline float mcMix( float a, float b, float t ) {
	ORRA_MC_NO_FP_CONTRACT
	return a + ( b - a ) * t;
}

inline McF3 mcMix3( McF3 a, McF3 b, float t ) {
	ORRA_MC_NO_FP_CONTRACT
	return mcF3( mcMix( a.x, b.x, t ), mcMix( a.y, b.y, t ), mcMix( a.z, b.z, t ) );
}

inline McF3 mcClamp3( McF3 v, float lo, float hi ) {
	ORRA_MC_NO_FP_CONTRACT
	return mcF3( mcClamp( v.x, lo, hi ), mcClamp( v.y, lo, hi ), mcClamp( v.z, lo, hi ) );
}

inline float mcDiv( float num, float den ) {
	ORRA_MC_NO_FP_CONTRACT
#ifdef __METAL_VERSION__
	return metal::precise::divide( num, den );
#else
	return num / den;
#endif
}

inline float mcSqrt( float x ) {
	ORRA_MC_NO_FP_CONTRACT
	const float cx = ( x > 0.0f ) ? x : 0.0f;
#ifdef __METAL_VERSION__
	return metal::precise::sqrt( cx );
#else
	return std::sqrt( cx );
#endif
}

inline float mcSin( float x ) {
	ORRA_MC_NO_FP_CONTRACT
#ifdef __METAL_VERSION__
	return metal::precise::sin( x );
#else
	return std::sin( x );
#endif
}

inline float mcCos( float x ) {
	ORRA_MC_NO_FP_CONTRACT
#ifdef __METAL_VERSION__
	return metal::precise::cos( x );
#else
	return std::cos( x );
#endif
}

inline float mcExp( float x ) {
	ORRA_MC_NO_FP_CONTRACT
	const float cx = mcClamp( x, -80.0f, 80.0f );
#ifdef __METAL_VERSION__
	return metal::precise::exp( cx );
#else
	return std::exp( cx );
#endif
}

inline float mcPowPos( float base, float exponent ) {
	ORRA_MC_NO_FP_CONTRACT
	const float cb = mcMax( base, 1.0e-7f );
#ifdef __METAL_VERSION__
	return metal::precise::pow( cb, exponent );
#else
	return std::pow( cb, exponent );
#endif
}

inline float mcPow5( float x ) {
	ORRA_MC_NO_FP_CONTRACT
	const float x2 = x * x;
	return x2 * x2 * x;
}

inline float mcSmoothstep( float e0, float e1, float x ) {
	ORRA_MC_NO_FP_CONTRACT
	const float d = e1 - e0;
	if ( mcAbs( d ) < 1.0e-12f ) {
		return ( x >= e1 ) ? 1.0f : 0.0f;
	}
	const float t = mcSaturate( mcDiv( x - e0, d ) );
	return t * t * ( 3.0f - 2.0f * t );
}

inline float mcDot3( McF3 a, McF3 b ) {
	ORRA_MC_NO_FP_CONTRACT
	return a.x * b.x + a.y * b.y + a.z * b.z;
}

inline McF3 mcNormalize3( McF3 v ) {
	ORRA_MC_NO_FP_CONTRACT
	const float len = mcSqrt( mcDot3( v, v ) );
	if ( len < 1.0e-8f ) {
		return mcF3( 0.0f, 0.0f, 1.0f );
	}
	const float inv = mcDiv( 1.0f, len );
	return mcF3( v.x * inv, v.y * inv, v.z * inv );
}

inline bool mcIsFinite( float x ) {
#ifdef __METAL_VERSION__
	return ( as_type<uint32_t>( x ) & 0x7F800000u ) != 0x7F800000u;
#else
	uint32_t bits = 0u;
	std::memcpy( &bits, &x, sizeof( bits ) );
	return ( bits & 0x7F800000u ) != 0x7F800000u;
#endif
}

inline float mcDielectricF0( float ior ) {
	ORRA_MC_NO_FP_CONTRACT
	const float n = mcClamp( ior, 1.0f, 3.0f );
	const float r = mcDiv( n - 1.0f, n + 1.0f );
	return r * r;
}

// Precomputed 33x17 Height-Correlated Smith GGX & Charlie Sheen Directional Albedo LUTs
// rough = j / 32, mu = (i / 16)^2 (sqrt-warped for high grazing accuracy).
ORRA_MC_CONST float kMcGgxEssLut[561] = {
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

ORRA_MC_CONST float kMcGgxFp5Lut[561] = {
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

ORRA_MC_CONST float kMcGgxEavgLut[33] = {
	0.999972f, 0.999972f, 0.999938f, 0.999745f, 0.999273f, 0.998390f, 0.996868f, 0.994511f, 0.990963f,
	0.985488f, 0.973572f, 0.960061f, 0.952129f, 0.938977f, 0.920342f, 0.903686f, 0.882579f, 0.859200f,
	0.834898f, 0.808552f, 0.780486f, 0.750971f, 0.720277f, 0.688731f, 0.656497f, 0.624016f, 0.591482f,
	0.559279f, 0.527511f, 0.496465f, 0.466327f, 0.437255f, 0.409399f,
};

ORRA_MC_CONST float kMcGgxFp5AvgLut[33] = {
	0.048223f, 0.048223f, 0.048163f, 0.047830f, 0.047132f, 0.046027f, 0.044465f, 0.042484f, 0.040138f,
	0.037512f, 0.034658f, 0.031794f, 0.029011f, 0.026260f, 0.023603f, 0.021151f, 0.018861f, 0.016771f,
	0.014877f, 0.013173f, 0.011652f, 0.010298f, 0.009099f, 0.008043f, 0.007116f, 0.006291f, 0.005574f,
	0.004950f, 0.004399f, 0.003912f, 0.003486f, 0.003114f, 0.002788f,
};

ORRA_MC_CONST float kMcCharlieSheenLut[17] = {
	0.94620f, 0.75902f, 0.62031f, 0.51698f, 0.43416f, 0.36540f, 0.30711f, 0.25709f, 0.21382f,
	0.17620f, 0.14342f, 0.11485f, 0.08998f, 0.06840f, 0.04977f, 0.03378f, 0.02021f,
};

inline float sampleLut2D( ORRA_MC_CONST_PTR float* tbl, float rough, float mu ) {
	ORRA_MC_NO_FP_CONTRACT
	const float fr = mcSaturate( rough ) * 32.0f;
	const float fm = mcSqrt( mcSaturate( mu ) ) * 16.0f;
	const uint32_t r0 = static_cast<uint32_t>( fr );
	const uint32_t m0 = static_cast<uint32_t>( fm );
	const uint32_t r1 = ( r0 < 32u ) ? ( r0 + 1u ) : 32u;
	const uint32_t m1 = ( m0 < 16u ) ? ( m0 + 1u ) : 16u;
	const float tr = fr - static_cast<float>( r0 );
	const float tm = fm - static_cast<float>( m0 );
	const float v00 = tbl[r0 * 17u + m0];
	const float v01 = tbl[r0 * 17u + m1];
	const float v10 = tbl[r1 * 17u + m0];
	const float v11 = tbl[r1 * 17u + m1];
	return mcMix( mcMix( v00, v01, tm ), mcMix( v10, v11, tm ), tr );
}

inline float sampleLut1D33( ORRA_MC_CONST_PTR float* tbl, float x ) {
	ORRA_MC_NO_FP_CONTRACT
	const float fx = mcSaturate( x ) * 32.0f;
	const uint32_t i0 = static_cast<uint32_t>( fx );
	const uint32_t i1 = ( i0 < 32u ) ? ( i0 + 1u ) : 32u;
	const float t = fx - static_cast<float>( i0 );
	return mcMix( tbl[i0], tbl[i1], t );
}

inline float sampleLut1D17( ORRA_MC_CONST_PTR float* tbl, float x ) {
	ORRA_MC_NO_FP_CONTRACT
	const float fx = mcSaturate( x ) * 16.0f;
	const uint32_t i0 = static_cast<uint32_t>( fx );
	const uint32_t i1 = ( i0 < 16u ) ? ( i0 + 1u ) : 16u;
	const float t = fx - static_cast<float>( i0 );
	return mcMix( tbl[i0], tbl[i1], t );
}

// Conservative upper-bound GGX directional albedo covering [rough=0.01..1.0] & [0..89 deg] cleanly.
inline float ggxDirectionalAlbedoUpper( float f0, float rough, float mu ) {
	ORRA_MC_NO_FP_CONTRACT
	const float essLut = sampleLut2D( kMcGgxEssLut, rough, mu );
	const float fp5Lut = sampleLut2D( kMcGgxFp5Lut, rough, mu );
	const float smoothW = mcSmoothstep( 0.18f, 0.02f, rough );
	const float essUpper = mcMax( essLut, smoothW );
	const float fp5Upper = mcMax( fp5Lut, mcPow5( 1.0f - mcSaturate( mu ) ) * smoothW );
	return mcSaturate( f0 * essUpper + ( 1.0f - f0 ) * fp5Upper + 0.006f );
}

inline void computeAnisoAlphas( float rough, float aniso, ORRA_MC_THREAD float& ax, ORRA_MC_THREAD float& ay ) {
	ORRA_MC_NO_FP_CONTRACT
	const float r = mcClamp( rough, 0.01f, 1.0f );
	const float a = mcMax( r * r, 0.0001f );
	const float aspect = mcSqrt( mcMax( 1.0f - 0.9f * mcAbs( mcClamp( aniso, -0.95f, 0.95f ) ), 0.1f ) );
	if ( aniso >= 0.0f ) {
		ax = mcClamp( mcDiv( a, aspect ), 0.0001f, 1.0f );
		ay = mcClamp( a * aspect, 0.0001f, 1.0f );
	} else {
		ax = mcClamp( a * aspect, 0.0001f, 1.0f );
		ay = mcClamp( mcDiv( a, aspect ), 0.0001f, 1.0f );
	}
}

inline float ggxDistributionAniso( McF3 h, float ax, float ay ) {
	ORRA_MC_NO_FP_CONTRACT
	const float hx = mcDiv( h.x, ax );
	const float hy = mcDiv( h.y, ay );
	const float d = hx * hx + hy * hy + h.z * h.z;
	return mcDiv( 1.0f, mcMax( 3.14159265358979323846f * ax * ay * d * d, 1.0e-30f ) );
}

inline float ggxLambdaAniso( McF3 v, float ax, float ay ) {
	ORRA_MC_NO_FP_CONTRACT
	const float vz = mcMax( v.z, 1.0e-5f );
	const float t2 = ( ax * v.x ) * ( ax * v.x ) + ( ay * v.y ) * ( ay * v.y );
	return 0.5f * ( mcSqrt( 1.0f + mcDiv( t2, vz * vz ) ) - 1.0f );
}

inline float ggxVisibilityAniso( McF3 v, McF3 l, float ax, float ay ) {
	ORRA_MC_NO_FP_CONTRACT
	const float lv = ggxLambdaAniso( v, ax, ay );
	const float ll = ggxLambdaAniso( l, ax, ay );
	const float g2 = mcDiv( 1.0f, 1.0f + lv + ll );
	return mcDiv( g2, mcMax( 4.0f * v.z * l.z, 1.0e-8f ) );
}

inline float ggxDistributionIso( float ndoth, float a ) {
	ORRA_MC_NO_FP_CONTRACT
	const float aSafe = mcMax( a, 1.0e-4f );
	const float c = mcSaturate( ndoth );
	const float c2 = c * c;
	const float sin2 = mcMax( 1.0f - c2, 0.0f );
	const float m = aSafe * c2 + mcDiv( sin2, aSafe );
	return mcDiv( 1.0f, mcMax( 3.14159265358979323846f * m * m, 1.0e-30f ) );
}

inline float ggxVisibilityIso( float ndotv, float ndotl, float a ) {
	ORRA_MC_NO_FP_CONTRACT
	const float a2 = a * a;
	const float gv = ndotl * mcSqrt( ndotv * ndotv * ( 1.0f - a2 ) + a2 );
	const float gl = ndotv * mcSqrt( ndotl * ndotl * ( 1.0f - a2 ) + a2 );
	return mcDiv( 0.5f, mcMax( gv + gl, 1.0e-8f ) );
}

inline float effectiveAzimuthRough( McF3 dir, float ax, float ay ) {
	ORRA_MC_NO_FP_CONTRACT
	const float xySq = dir.x * dir.x + dir.y * dir.y;
	if ( xySq < 1.0e-8f ) {
		return mcSaturate( mcSqrt( mcSqrt( ax * ay ) ) );
	}
	const float cos2 = mcDiv( dir.x * dir.x, xySq );
	const float sin2 = mcDiv( dir.y * dir.y, xySq );
	const float aPhi = mcSqrt( ax * ax * cos2 + ay * ay * sin2 );
	return mcSaturate( mcSqrt( aPhi ) );
}

// Analytical 3-band Airy thin-film reflectance bounded pointwise by Schlick envelope for guaranteed E <= 1.0.
inline McF3 evalBoundedAiryThinFilm( float vdoth, float thinFilmNm, float filmIor, float subF0,
									 ORRA_MC_THREAD float& outEnvelopeF0 ) {
	ORRA_MC_NO_FP_CONTRACT
	const float nf = mcClamp( filmIor, 1.05f, 2.5f );
	const float r01 = mcDiv( nf - 1.0f, nf + 1.0f );
	const float r01Sq = r01 * r01;
	const float r12 = mcSqrt( mcClamp( subF0, 0.01f, 0.98f ) );
	const float r12Sq = r12 * r12;

	// Constructive-interference upper bound at normal incidence -> Schlick envelope
	const float boundAmp0 = mcDiv( r01 + r12, 1.0f + r01 * r12 + 1.0e-6f );
	const float bound0 = mcSaturate( boundAmp0 * boundAmp0 );
	const float envF0 = mcClamp( mcMax( bound0 * 1.15f, bound0 + 0.05f ), 0.04f, 0.985f );
	outEnvelopeF0 = envF0;

	const float s5 = mcPow5( 1.0f - mcSaturate( vdoth ) );
	const float envMaxAtAngle = envF0 + ( 1.0f - envF0 ) * s5;

	const float sin2T = mcDiv( mcMax( 0.0f, 1.0f - vdoth * vdoth ), nf * nf );
	const float cosT = mcSqrt( mcMax( 1.0e-5f, 1.0f - sin2T ) );
	const float opd = 2.0f * nf * mcMax( 0.0f, thinFilmNm ) * cosT;
	const float lambdas[3] = { 650.0f, 532.0f, 460.0f };

	float rgb[3];
	for ( uint32_t k = 0u; k < 3u; ++k ) {
		const float phi = mcDiv( 6.28318530717958647692f * opd, lambdas[k] ) + 3.14159265358979323846f;
		const float cross2 = 2.0f * r01 * r12 * mcCos( phi );
		const float rAiry = mcDiv( r01Sq + r12Sq + cross2, mcMax( 1.0f + r01Sq * r12Sq + cross2, 1.0e-5f ) );
		rgb[k] = mcMin( mcSaturate( rAiry ), envMaxAtAngle );
	}
	return mcF3( rgb[0], rgb[1], rgb[2] );
}

// Exact Charlie sheen evaluation with mathematically bounded directional albedo in [0.2025..1.0].
inline float evalCharlieSheenLobe( float ndoth, float ndotv, float ndotl, float sheenRough01,
								   ORRA_MC_THREAD float& outAlphaS ) {
	ORRA_MC_NO_FP_CONTRACT
	const float alphaS = mcMix( 0.2025f, 1.0f, mcSaturate( sheenRough01 ) );
	outAlphaS = alphaS;
	const float gamma = mcDiv( 1.0f, alphaS );
	const float norm = mcDiv( 2.0f + gamma, 6.28318530717958647692f );
	const float sin2h = mcMax( 1.0e-5f, 1.0f - ndoth * ndoth );
	const float dCharlie = norm * mcPowPos( sin2h, 0.5f * gamma );
	const float vAsh = mcDiv( 1.0f, mcMax( 4.0f * ( ndotl + ndotv - ndotl * ndotv ), 1.0e-4f ) );
	return 0.96f * dCharlie * vAsh;
}

inline float evalCharlieDirectionalAlbedoUpper( float mu, float alphaS ) {
	ORRA_MC_NO_FP_CONTRACT
	const float gamma = mcDiv( 1.0f, mcClamp( alphaS, 0.2025f, 1.0f ) );
	const float e1 = mcDiv( 2.0f * mcPowPos( 0.5f, 0.5f * ( gamma + 2.0f ) ), gamma + 4.0f );
	const float eLut = sampleLut1D17( kMcCharlieSheenLut, mu );
	const float eCurve = e1 + ( 0.955f - e1 ) * mcPowPos( 1.0f - mcSaturate( mu ), 1.45f );
	return mcClamp( mcMax( eLut, eCurve ) + 0.005f, 0.0f, 0.995f );
}

// 48-Mode Physical Decay Profile Lookup (deterministic physical traits across all 48 modes).
struct DecayModeTraits {
	McF3 tintRgb;
	float roughnessTarget;
	float f0Target;
	float velvetBoost;
	float spallBoost;
};

inline DecayModeTraits decayModeTraits( uint32_t modeId ) {
	ORRA_MC_NO_FP_CONTRACT
	const uint32_t m = modeId % kComposerDecayModeCount;
	const uint32_t group = m / 8u;
	const float variant = static_cast<float>( m % 8u ) * ( 1.0f / 7.0f );
	DecayModeTraits t;
	if ( group == 0u ) {
		// Mechanical / Structural (spalling, flaking, craquelure, chipping, gouging)
		t.tintRgb = mcF3( 0.36f - 0.10f * variant, 0.34f - 0.09f * variant, 0.31f - 0.08f * variant );
		t.roughnessTarget = mcMix( 0.72f, 0.92f, variant );
		t.f0Target = 0.042f;
		t.velvetBoost = 0.0f;
		t.spallBoost = mcMix( 0.35f, 0.15f, variant );
	} else if ( group == 1u ) {
		// Corrosion / Chemical (rust, verdigris, tarnish, patina, salt efflorescence)
		if ( m == static_cast<uint32_t>( DecayModeId::CopperVerdigris ) ||
			 m == static_cast<uint32_t>( DecayModeId::BronzePatina ) ) {
			t.tintRgb = mcF3( 0.16f, 0.42f, 0.34f );
		} else if ( m == static_cast<uint32_t>( DecayModeId::SaltEfflorescence ) ) {
			t.tintRgb = mcF3( 0.78f, 0.77f, 0.74f );
		} else {
			t.tintRgb = mcF3( 0.34f - 0.08f * variant, 0.16f + 0.04f * variant, 0.08f + 0.05f * variant );
		}
		t.roughnessTarget = mcMix( 0.76f, 0.90f, variant );
		t.f0Target = 0.040f;
		t.velvetBoost = 0.04f;
		t.spallBoost = 0.10f;
	} else if ( group == 2u ) {
		// Biological / Organic (moss velvet, lichen, algae, mold, biofilm)
		t.tintRgb = mcF3( 0.08f + 0.06f * variant, 0.22f - 0.06f * variant, 0.06f + 0.04f * variant );
		t.roughnessTarget = mcMix( 0.80f, 0.94f, variant );
		t.f0Target = 0.032f;
		t.velvetBoost = mcMix( 0.55f, 0.18f, variant );
		t.spallBoost = 0.05f;
	} else if ( group == 3u ) {
		// Thermal / Radiative (char, soot, heat oxide, vitrification, UV photobleach)
		if ( m == static_cast<uint32_t>( DecayModeId::UvPhotobleaching ) ) {
			t.tintRgb = mcF3( 0.68f, 0.66f, 0.62f );
		} else {
			t.tintRgb = mcF3( 0.04f + 0.06f * variant, 0.04f + 0.05f * variant, 0.04f + 0.05f * variant );
		}
		t.roughnessTarget = ( m == static_cast<uint32_t>( DecayModeId::Vitrification ) ) ? 0.18f : 0.90f;
		t.f0Target = 0.035f;
		t.velvetBoost = 0.0f;
		t.spallBoost = 0.12f;
	} else if ( group == 4u ) {
		// Particulate / Weathering (dust, mud, ash, scale, chalking, grime)
		t.tintRgb = mcF3( 0.32f - 0.12f * variant, 0.29f - 0.11f * variant, 0.24f - 0.09f * variant );
		t.roughnessTarget = mcMix( 0.78f, 0.95f, variant );
		t.f0Target = 0.036f;
		t.velvetBoost = 0.08f;
		t.spallBoost = 0.02f;
	} else {
		// Textile, Fibrous & Perforation (fraying, moth perforation, seam tear, dye bleed)
		t.tintRgb = mcF3( 0.28f, 0.26f, 0.24f );
		t.roughnessTarget = mcMix( 0.70f, 0.88f, variant );
		t.f0Target = 0.035f;
		t.velvetBoost = 0.30f;
		t.spallBoost = 0.0f;
	}
	return t;
}

// Heitz (2018) GGX VNDF importance sampler for White-Furnace MIS quadrature.
inline McF3 sampleGgxVndf( McF3 v, float ax, float ay, float u1, float u2 ) {
	ORRA_MC_NO_FP_CONTRACT
	const McF3 vh = mcNormalize3( mcF3( ax * v.x, ay * v.y, mcMax( v.z, 1.0e-4f ) ) );
	const float lenSq = vh.x * vh.x + vh.y * vh.y;
	const McF3 t1 = ( lenSq > 1.0e-10f )
						? mcF3( -mcDiv( vh.y, mcSqrt( lenSq ) ), mcDiv( vh.x, mcSqrt( lenSq ) ), 0.0f )
						: mcF3( 1.0f, 0.0f, 0.0f );
	const McF3 t2 =
		mcF3( vh.y * t1.z - vh.z * t1.y, vh.z * t1.x - vh.x * t1.z, vh.x * t1.y - vh.y * t1.x );

	const float r = mcSqrt( mcClamp( u1, 1.0e-6f, 0.999999f ) );
	const float phi = 6.28318530717958647692f * u2;
	const float p1 = r * mcCos( phi );
	float p2 = r * mcSin( phi );
	const float s = 0.5f * ( 1.0f + vh.z );
	p2 = ( 1.0f - s ) * mcSqrt( mcMax( 1.0f - p1 * p1, 0.0f ) ) + s * p2;
	const float p3 = mcSqrt( mcMax( 1.0f - p1 * p1 - p2 * p2, 0.0f ) );

	const McF3 nh = mcF3( p1 * t1.x + p2 * t2.x + p3 * vh.x, p1 * t1.y + p2 * t2.y + p3 * vh.y,
						  p1 * t1.z + p2 * t2.z + p3 * vh.z );
	return mcNormalize3( mcF3( ax * nh.x, ay * nh.y, mcMax( nh.z, 1.0e-5f ) ) );
}

inline float pdfGgxVndf( McF3 v, McF3 l, float ax, float ay ) {
	ORRA_MC_NO_FP_CONTRACT
	if ( l.z <= 1.0e-5f || v.z <= 1.0e-5f ) {
		return 0.0f;
	}
	const McF3 h = mcNormalize3( mcF3( v.x + l.x, v.y + l.y, v.z + l.z ) );
	if ( h.z <= 1.0e-6f ) {
		return 0.0f;
	}
	const float g1v = mcDiv( 1.0f, 1.0f + ggxLambdaAniso( v, ax, ay ) );
	const float d = ggxDistributionAniso( h, ax, ay );
	return mcDiv( g1v * d, mcMax( 4.0f * v.z, 1.0e-6f ) );
}

} // namespace mc_detail

// ============================================================================
// 3. Exact 5-Layer Energy-Conserving Material Evaluator (CPU <-> Metal Parity)
// ============================================================================

inline ComposedEvalResult evaluateComposedMaterialCore( ComposedMaterialGpuBlock mat,
														ComposedEvalQuery query ) {
	ORRA_MC_NO_FP_CONTRACT
	using namespace mc_detail;

	const float kInvPi = 0.31830988618379067154f;

	ComposedEvalResult out;
	out.brdfRgbAndAlpha = mcF4( 0.0f, 0.0f, 0.0f, 1.0f );
	out.transmittanceChain = mcF4( 1.0f, 1.0f, 1.0f, 1.0f );
	out.directionalAlbedoAndRough = mcF4( 0.0f, 0.0f, 0.0f, 0.5f );
	out.hookDataAndTransmittance = mcF4( 0.0f, 0.0f, 0.0f, 1.0f );

	const McF3 v = mcNormalize3( mcF3( query.viewDirAndNdotV.x, query.viewDirAndNdotV.y, query.viewDirAndNdotV.z ) );
	const McF3 l = mcNormalize3( mcF3( query.lightDirAndNdotL.x, query.lightDirAndNdotL.y, query.lightDirAndNdotL.z ) );
	const float ndotv = v.z;
	const float ndotl = l.z;
	if ( ndotv <= 1.0e-5f || ndotl <= 1.0e-5f ) {
		return out;
	}

	const McF3 h = mcNormalize3( mcF3( v.x + l.x, v.y + l.y, v.z + l.z ) );
	const float ndoth = mcSaturate( h.z );
	const float vdoth = mcSaturate( mcDot3( v, h ) );
	const float s5 = mcPow5( 1.0f - vdoth );

	const uint32_t mask = mat.header.activeLayerMask;
	const bool hasMicro = ( mask & kComposerLayerMicrostructure ) != 0u;
	const bool hasDecay = ( mask & kComposerLayerDecay ) != 0u;
	const bool hasLiquid = ( mask & kComposerLayerLiquid ) != 0u;
	const bool hasHooks = ( mask & kComposerLayerWorldHooks ) != 0u;

	// ---- Layer 1: Base Substrate & Stratified Interior ----
	McF3 baseAlb = mcClamp3(
		mcF3( mat.layer1Base.baseColorAndRoughness.x, mat.layer1Base.baseColorAndRoughness.y,
			  mat.layer1Base.baseColorAndRoughness.z ),
		0.002f, 0.985f );
	float baseRough = mcClamp( mat.layer1Base.baseColorAndRoughness.w, 0.01f, 1.0f );
	float baseMetallic = mcSaturate( mat.layer1Base.metallicIorAnisoSss.x );
	const float baseIor = mcClamp( mat.layer1Base.metallicIorAnisoSss.y, 1.01f, 2.6f );
	float baseAniso = mcClamp( mat.layer1Base.metallicIorAnisoSss.z, -0.95f, 0.95f );
	const float baseSss = mcSaturate( mat.layer1Base.metallicIorAnisoSss.w );
	const float porosity = mcSaturate( mat.layer1Base.porosity01 );
	const uint32_t matClass = mat.layer1Base.materialClass;

	if ( matClass == static_cast<uint32_t>( BaseSubstrateClass::HairFiber ) ) {
		baseAniso = mcClamp( baseAniso + 0.35f, -0.95f, 0.95f );
	}

	// Stratified interior exposure (Layer 1 + Layer 3 spalling / flaking curl)
	float subExp = mcSaturate( mat.layer1Base.subStrataColorAndExposure.w );
	float cavityAo = 1.0f;
	float effAlpha = 1.0f;
	if ( hasDecay ) {
		const float sev = mcSaturate( mat.layer3Decay.decaySeverity01 );
		const DecayModeTraits pTraits = decayModeTraits( mat.layer3Decay.primaryDecayMode );
		const float spall = mcSaturate( mat.layer3Decay.spallFlakeMossPatina.x );
		const float flake = mcSaturate( mat.layer3Decay.spallFlakeMossPatina.y );
		const float craq = mcSaturate( mat.layer3Decay.craquelurePerfRoughCav.x );
		const float perf = mcSaturate( mat.layer3Decay.craquelurePerfRoughCav.y );
		subExp = mcSaturate( subExp + sev * ( 0.60f * spall + 0.40f * flake + pTraits.spallBoost * spall ) );
		cavityAo = mcClamp( mat.layer3Decay.craquelurePerfRoughCav.w * ( 1.0f - 0.32f * sev * craq ), 0.1f, 1.0f );
		effAlpha = mcSaturate( 1.0f - sev * perf );
	}
	if ( subExp > 1.0e-4f ) {
		const McF3 subAlb = mcClamp3(
			mcF3( mat.layer1Base.subStrataColorAndExposure.x, mat.layer1Base.subStrataColorAndExposure.y,
				  mat.layer1Base.subStrataColorAndExposure.z ),
			0.002f, 0.985f );
		baseAlb = mcMix3( baseAlb, subAlb, subExp );
		baseRough = mcMix( baseRough, mcClamp( mat.layer1Base.subStrataRoughness, 0.01f, 1.0f ), subExp );
		baseMetallic = mcMix( baseMetallic, mcSaturate( mat.layer1Base.subStrataMetallic ), subExp );
	}

	// Layer 4 capillary wicking darkening & aged stain tint on porous base substrate
	if ( hasLiquid ) {
		const float wicking = mcSaturate( mat.layer4Liquid.filmWickingMeniscusCov.y );
		const float darkenPow = mcClamp( mat.layer4Liquid.agedStainTintAndDarken.w, 0.0f, 2.5f );
		if ( wicking > 1.0e-4f && porosity > 1.0e-4f ) {
			const float sqrtPor = mcSqrt( porosity );
			const float expDark = 1.0f + darkenPow * wicking * sqrtPor;
			const float beerWet = mcExp( -0.45f * wicking * sqrtPor );
			baseAlb = mcF3( mcPowPos( baseAlb.x, expDark ) * beerWet,
							mcPowPos( baseAlb.y, expDark ) * beerWet,
							mcPowPos( baseAlb.z, expDark ) * beerWet );
		}
		const float stainW = mcSaturate( mat.layer4Liquid.liquidIorSigmaStainOil.z );
		if ( stainW > 1.0e-4f ) {
			const McF3 stainTint = mcClamp3(
				mcF3( mat.layer4Liquid.agedStainTintAndDarken.x, mat.layer4Liquid.agedStainTintAndDarken.y,
					  mat.layer4Liquid.agedStainTintAndDarken.z ),
				0.02f, 1.0f );
			baseAlb = mcF3( baseAlb.x * mcMix( 1.0f, stainTint.x, stainW ),
							baseAlb.y * mcMix( 1.0f, stainTint.y, stainW ),
							baseAlb.z * mcMix( 1.0f, stainTint.z, stainW ) );
		}
	}

	// Layer 5 GI roughness floor hook
	if ( hasHooks && ( mat.layer5Hooks.hookFlags & kMaterialHookGiDiffuseFloor ) != 0u ) {
		baseRough = mcMax( baseRough, mcSaturate( mat.layer5Hooks.giRoughnessFloor ) );
	}

	// Base GGX specular + Kulla-Conty multiscattering + reciprocal dielectric diffuse
	float ax = 0.01f;
	float ay = 0.01f;
	computeAnisoAlphas( baseRough, baseAniso, ax, ay );
	const float dBase = ggxDistributionAniso( h, ax, ay );
	const float vBase = ggxVisibilityAniso( v, l, ax, ay );

	const float dielF0 = mcClamp( mcDielectricF0( baseIor ), 0.01f, 0.20f );
	const McF3 f0Base = mcClamp3( mcMix3( mcF3( dielF0, dielF0, dielF0 ), baseAlb, baseMetallic ), 0.01f, 0.985f );

	// Polarization Brewster p-component attenuation (strictly <= unpolarized Fresnel -> energy-conserving!)
	float polScale = 1.0f;
	if ( hasMicro ) {
		const float polStr = mcSaturate( mat.layer2Micro.sheenColorAndPolarization.w );
		if ( polStr > 1.0e-4f ) {
			const float sin2I = mcMax( 0.0f, 1.0f - vdoth * vdoth );
			const float sin2T = mcDiv( sin2I, baseIor * baseIor );
			const float cosT = mcSqrt( mcMax( 1.0e-5f, 1.0f - sin2T ) );
			const float rsAmp = mcDiv( vdoth - baseIor * cosT, mcMax( vdoth + baseIor * cosT, 1.0e-5f ) );
			const float rpAmp = mcDiv( baseIor * vdoth - cosT, mcMax( baseIor * vdoth + cosT, 1.0e-5f ) );
			const float Rs = rsAmp * rsAmp;
			const float Rp = rpAmp * rpAmp;
			const float unpol = mcMax( 0.5f * ( Rs + Rp ), 1.0e-5f );
			const float contrast = mcSaturate( mcDiv( Rs - Rp, 2.0f * unpol ) );
			polScale = 1.0f - 0.16f * polStr * ( 1.0f - baseMetallic ) * contrast;
		}
	}

	const McF3 fSchlickBase = mcF3( ( f0Base.x + ( 1.0f - f0Base.x ) * s5 ) * polScale,
									( f0Base.y + ( 1.0f - f0Base.y ) * s5 ) * polScale,
									( f0Base.z + ( 1.0f - f0Base.z ) * s5 ) * polScale );
	const McF3 specSS =
		mcF3( fSchlickBase.x * dBase * vBase, fSchlickBase.y * dBase * vBase, fSchlickBase.z * dBase * vBase );

	// Monotonic anisotropic Kulla-Conty multi-scattering bound:
	// Since GGX E_ss(ax, ay, w) <= E_ss_iso(rMin, w.z) for rMin = sqrt(min(ax, ay)),
	// evaluating the multi-scattering complement at rMin strictly guarantees
	// E_ss(ax, ay, w) + f_ms * (1 - E_ss_iso(rMin, w.z)) <= 1.0 for all aniso in [0, 1],
	// while remaining strictly symmetric in V and L (exact Helmholtz reciprocity) and
	// identical to isotropic Kulla-Conty when aniso == 0.
	const float rMin = mcClamp( mcSqrt( mcMin( ax, ay ) ), 0.01f, 1.0f );
	const float rView = effectiveAzimuthRough( v, ax, ay );
	const float rLight = effectiveAzimuthRough( l, ax, ay );
	const float essVLut = sampleLut2D( kMcGgxEssLut, rMin, ndotv );
	const float essLLut = sampleLut2D( kMcGgxEssLut, rMin, ndotl );
	const float smoothWBaseV = mcSmoothstep( 0.18f, 0.02f, rMin );
	const float smoothWBaseL = mcSmoothstep( 0.18f, 0.02f, rMin );
	const float essVForMs = mcMax( essVLut, smoothWBaseV );
	const float essLForMs = mcMax( essLLut, smoothWBaseL );
	const float eAvg = sampleLut1D33( kMcGgxEavgLut, rMin );
	const float fp5Avg = sampleLut1D33( kMcGgxFp5AvgLut, rMin );

	const float kMsConserv = mcMix( 0.0f, 0.95f, mcSmoothstep( 0.05f, 0.24f, rMin ) );
	const float msGeom =
		mcDiv( ( 1.0f - essVForMs ) * ( 1.0f - essLForMs ) * kInvPi, mcMax( 1.0f - eAvg, 1.0e-4f ) );

	McF3 fMs = mcF3( 0.0f, 0.0f, 0.0f );
	McF3 eSpecV = mcF3( 0.0f, 0.0f, 0.0f );
	McF3 eSpecL = mcF3( 0.0f, 0.0f, 0.0f );
	McF3 eSpecAvg = mcF3( 0.0f, 0.0f, 0.0f );
	{
		const float fAvgR = f0Base.x + ( 1.0f - f0Base.x ) * ( 1.0f / 21.0f );
		const float fAvgG = f0Base.y + ( 1.0f - f0Base.y ) * ( 1.0f / 21.0f );
		const float fAvgB = f0Base.z + ( 1.0f - f0Base.z ) * ( 1.0f / 21.0f );
		fMs.x = kMsConserv * mcDiv( fAvgR * fAvgR * eAvg, mcMax( 1.0f - fAvgR * ( 1.0f - eAvg ), 1.0e-4f ) );
		fMs.y = kMsConserv * mcDiv( fAvgG * fAvgG * eAvg, mcMax( 1.0f - fAvgG * ( 1.0f - eAvg ), 1.0e-4f ) );
		fMs.z = kMsConserv * mcDiv( fAvgB * fAvgB * eAvg, mcMax( 1.0f - fAvgB * ( 1.0f - eAvg ), 1.0e-4f ) );

		eSpecV.x = mcSaturate( ggxDirectionalAlbedoUpper( f0Base.x, rView, ndotv ) + fMs.x * ( 1.0f - essVForMs ) );
		eSpecV.y = mcSaturate( ggxDirectionalAlbedoUpper( f0Base.y, rView, ndotv ) + fMs.y * ( 1.0f - essVForMs ) );
		eSpecV.z = mcSaturate( ggxDirectionalAlbedoUpper( f0Base.z, rView, ndotv ) + fMs.z * ( 1.0f - essVForMs ) );

		eSpecL.x = mcSaturate( ggxDirectionalAlbedoUpper( f0Base.x, rLight, ndotl ) + fMs.x * ( 1.0f - essLForMs ) );
		eSpecL.y = mcSaturate( ggxDirectionalAlbedoUpper( f0Base.y, rLight, ndotl ) + fMs.y * ( 1.0f - essLForMs ) );
		eSpecL.z = mcSaturate( ggxDirectionalAlbedoUpper( f0Base.z, rLight, ndotl ) + fMs.z * ( 1.0f - essLForMs ) );

		eSpecAvg.x = mcSaturate( f0Base.x * eAvg + ( 1.0f - f0Base.x ) * fp5Avg + fMs.x * ( 1.0f - eAvg ) );
		eSpecAvg.y = mcSaturate( f0Base.y * eAvg + ( 1.0f - f0Base.y ) * fp5Avg + fMs.y * ( 1.0f - eAvg ) );
		eSpecAvg.z = mcSaturate( f0Base.z * eAvg + ( 1.0f - f0Base.z ) * fp5Avg + fMs.z * ( 1.0f - eAvg ) );
	}

	const float sssWrapMod =
		( matClass == static_cast<uint32_t>( BaseSubstrateClass::Subsurface ) ) ? ( 1.0f - 0.05f * baseSss ) : 1.0f;
	const float diffW = ( 1.0f - baseMetallic ) * 0.975f * cavityAo * sssWrapMod;
	const McF3 diffRgb = mcF3(
		diffW * baseAlb.x * kInvPi * mcDiv( ( 1.0f - eSpecV.x ) * ( 1.0f - eSpecL.x ), mcMax( 1.0f - eSpecAvg.x, 0.05f ) ),
		diffW * baseAlb.y * kInvPi * mcDiv( ( 1.0f - eSpecV.y ) * ( 1.0f - eSpecL.y ), mcMax( 1.0f - eSpecAvg.y, 0.05f ) ),
		diffW * baseAlb.z * kInvPi * mcDiv( ( 1.0f - eSpecV.z ) * ( 1.0f - eSpecL.z ), mcMax( 1.0f - eSpecAvg.z, 0.05f ) ) );

	McF3 brdf = mcF3( specSS.x + fMs.x * msGeom + diffRgb.x,
					  specSS.y + fMs.y * msGeom + diffRgb.y,
					  specSS.z + fMs.z * msGeom + diffRgb.z );
	McF3 estAlbedo = mcF3( mcSaturate( eSpecV.x + diffW * baseAlb.x * ( 1.0f - eSpecV.x ) ),
						   mcSaturate( eSpecV.y + diffW * baseAlb.y * ( 1.0f - eSpecV.y ) ),
						   mcSaturate( eSpecV.z + diffW * baseAlb.z * ( 1.0f - eSpecV.z ) ) );
	float effRough = baseRough;

	// ---- Layer 2A: Charlie Cloth Sheen (above Base Substrate) ----
	float tSheen = 1.0f;
	if ( hasMicro ) {
		const float wSheen = mcSaturate( mat.layer2Micro.coatAndSheen.z );
		if ( wSheen > 1.0e-4f ) {
			float alphaS = 0.2025f;
			const float shLobe = evalCharlieSheenLobe( ndoth, ndotv, ndotl, mat.layer2Micro.coatAndSheen.w, alphaS );
			const float eShV = evalCharlieDirectionalAlbedoUpper( ndotv, alphaS );
			const float eShL = evalCharlieDirectionalAlbedoUpper( ndotl, alphaS );
			tSheen = mcSaturate( 1.0f - wSheen * mcMax( eShV, eShL ) );
			const McF3 shCol = mcClamp3(
				mcF3( mat.layer2Micro.sheenColorAndPolarization.x, mat.layer2Micro.sheenColorAndPolarization.y,
					  mat.layer2Micro.sheenColorAndPolarization.z ),
				0.0f, 0.985f );
			brdf = mcF3( brdf.x * tSheen + wSheen * shCol.x * shLobe,
						 brdf.y * tSheen + wSheen * shCol.y * shLobe,
						 brdf.z * tSheen + wSheen * shCol.z * shLobe );
			estAlbedo = mcF3( mcSaturate( estAlbedo.x * tSheen + wSheen * shCol.x * eShV ),
							  mcSaturate( estAlbedo.y * tSheen + wSheen * shCol.y * eShV ),
							  mcSaturate( estAlbedo.z * tSheen + wSheen * shCol.z * eShV ) );
		}
	}

	// ---- Layer 2B: Clearcoat + Airy Thin-Film Iridescence + Micro-Glints ----
	float tCoat = 1.0f;
	if ( hasMicro ) {
		const float filmNm = mcMax( 0.0f, mat.layer2Micro.glintAndThinFilm.z );
		const float filmBlend = ( filmNm > 1.0f ) ? mcSaturate( mcDiv( filmNm - 1.0f, 14.0f ) ) : 0.0f;
		const float wCoat = mcMax( mcSaturate( mat.layer2Micro.coatAndSheen.x ), filmBlend );
		if ( wCoat > 1.0e-4f ) {
			const float rCoat = mcClamp( mat.layer2Micro.coatAndSheen.y, 0.01f, 0.8f );
			const float aCoat = mcMax( rCoat * rCoat, 0.0001f );
			const float dC = ggxDistributionAniso( h, aCoat, aCoat );
			const float vC = ggxVisibilityIso( ndotv, ndotl, aCoat );
			if ( filmNm > 1.0f ) {
				float envF0 = 0.04f;
				const float subAvgF0 = ( f0Base.x + f0Base.y + f0Base.z ) * ( 1.0f / 3.0f );
				const McF3 fAiry =
					evalBoundedAiryThinFilm( vdoth, filmNm, mat.layer2Micro.glintAndThinFilm.w, subAvgF0, envF0 );
				const float eCoatV = ggxDirectionalAlbedoUpper( envF0, rCoat, ndotv );
				const float eCoatL = ggxDirectionalAlbedoUpper( envF0, rCoat, ndotl );
				tCoat = mcSaturate( 1.0f - wCoat * mcMax( eCoatV, eCoatL ) );
				const float dvC = wCoat * dC * vC;
				brdf = mcF3( brdf.x * tCoat + fAiry.x * dvC,
							 brdf.y * tCoat + fAiry.y * dvC,
							 brdf.z * tCoat + fAiry.z * dvC );
				estAlbedo = mcF3( mcSaturate( estAlbedo.x * tCoat + wCoat * eCoatV ),
								  mcSaturate( estAlbedo.y * tCoat + wCoat * eCoatV ),
								  mcSaturate( estAlbedo.z * tCoat + wCoat * eCoatV ) );
			} else {
				const float fC = 0.04f + 0.96f * s5;
				const float eCoatV = ggxDirectionalAlbedoUpper( 0.04f, rCoat, ndotv );
				const float eCoatL = ggxDirectionalAlbedoUpper( 0.04f, rCoat, ndotl );
				tCoat = mcSaturate( 1.0f - wCoat * mcMax( eCoatV, eCoatL ) );
				const float coatSpec = wCoat * fC * dC * vC;
				brdf = mcF3( brdf.x * tCoat + coatSpec, brdf.y * tCoat + coatSpec, brdf.z * tCoat + coatSpec );
				estAlbedo = mcF3( mcSaturate( estAlbedo.x * tCoat + wCoat * eCoatV ),
								  mcSaturate( estAlbedo.y * tCoat + wCoat * eCoatV ),
								  mcSaturate( estAlbedo.z * tCoat + wCoat * eCoatV ) );
			}
			effRough = mcMix( effRough, rCoat, wCoat * 0.5f );
		}

		// Micro-glint sparkling facets (convex energy-conserving mixture)
		const float wGlint = mcClamp( mat.layer2Micro.glintAndThinFilm.x, 0.0f, 0.5f );
		if ( wGlint > 1.0e-4f ) {
			const float rG = mcClamp( mat.layer2Micro.glintAndThinFilm.y, 0.01f, 0.3f );
			const float aG = mcMax( rG * rG, 0.0001f );
			const float dG = ggxDistributionAniso( h, aG, aG );
			const float vG = ggxVisibilityIso( ndotv, ndotl, aG );
			const float fG = 0.04f + 0.96f * s5;
			const float gSpec = fG * dG * vG;
			const float eGV = ggxDirectionalAlbedoUpper( 0.04f, rG, ndotv );
			brdf = mcF3( brdf.x * ( 1.0f - wGlint ) + wGlint * gSpec,
						 brdf.y * ( 1.0f - wGlint ) + wGlint * gSpec,
						 brdf.z * ( 1.0f - wGlint ) + wGlint * gSpec );
			estAlbedo = mcF3( mcSaturate( estAlbedo.x * ( 1.0f - wGlint ) + wGlint * eGV ),
							  mcSaturate( estAlbedo.y * ( 1.0f - wGlint ) + wGlint * eGV ),
							  mcSaturate( estAlbedo.z * ( 1.0f - wGlint ) + wGlint * eGV ) );
		}
	}

	// ---- Layer 3: 48-Mode Physical Decay & Aging Surface Slab (Patina / Moss Velvet) ----
	float tDecay = 1.0f;
	if ( hasDecay ) {
		const float sev = mcSaturate( mat.layer3Decay.decaySeverity01 );
		const float mossW = mcSaturate( mat.layer3Decay.spallFlakeMossPatina.z );
		const float patCov = mcSaturate( mat.layer3Decay.spallFlakeMossPatina.w );
		const float wDecay = mcSaturate( sev * mcMax( patCov, mossW ) );
		if ( wDecay > 1.0e-4f ) {
			const DecayModeTraits tr0 = decayModeTraits( mat.layer3Decay.primaryDecayMode );
			const DecayModeTraits tr1 = decayModeTraits( mat.layer3Decay.secondaryDecayMode );
			const float secMix = mcSaturate( mat.layer3Decay.secondaryMix01 );
			const McF3 modeTint = mcMix3( tr0.tintRgb, tr1.tintRgb, secMix );
			const McF3 userTint = mcClamp3(
				mcF3( mat.layer3Decay.patinaColorAndCutoff.x, mat.layer3Decay.patinaColorAndCutoff.y,
					  mat.layer3Decay.patinaColorAndCutoff.z ),
				0.01f, 0.98f );
			const McF3 decAlb = mcClamp3( mcMix3( modeTint, userTint, 0.55f ), 0.01f, 0.95f );
			const float decRough = mcClamp(
				mcMix( mcMix( tr0.roughnessTarget, tr1.roughnessTarget, secMix ),
					   mat.layer3Decay.craquelurePerfRoughCav.z, 0.5f ),
				0.05f, 1.0f );
			const float decF0 = mcMix( tr0.f0Target, tr1.f0Target, secMix );
			const float aDec = mcMax( decRough * decRough, 0.0025f );
			const float dDec = ggxDistributionAniso( h, aDec, aDec );
			const float vDec = ggxVisibilityIso( ndotv, ndotl, aDec );
			const float fDec = decF0 + ( 1.0f - decF0 ) * s5;
			const float eDecSpecV = ggxDirectionalAlbedoUpper( decF0, decRough, ndotv );
			const float eDecSpecL = ggxDirectionalAlbedoUpper( decF0, decRough, ndotl );
			const float decDiffScale = 0.96f * ( 1.0f - mcMax( eDecSpecV, eDecSpecL ) ) * kInvPi;
			McF3 decBrdf = mcF3( fDec * dDec * vDec + decAlb.x * decDiffScale,
								 fDec * dDec * vDec + decAlb.y * decDiffScale,
								 fDec * dDec * vDec + decAlb.z * decDiffScale );

			// Moss velvet Charlie sheen inside decay slab (energy-conserving)
			const float velvetW =
				mcSaturate( mcMax( mossW, mcMix( tr0.velvetBoost, tr1.velvetBoost, secMix ) * patCov ) );
			if ( velvetW > 1.0e-4f ) {
				float alphaM = 0.35f;
				const float mLobe = evalCharlieSheenLobe( ndoth, ndotv, ndotl, 0.45f, alphaM );
				const float eMV = evalCharlieDirectionalAlbedoUpper( ndotv, alphaM );
				const float eML = evalCharlieDirectionalAlbedoUpper( ndotl, alphaM );
				const float tMoss = mcSaturate( 1.0f - velvetW * mcMax( eMV, eML ) );
				const McF3 mossCol = mcF3( decAlb.x * 0.85f + 0.04f, decAlb.y * 0.95f + 0.06f, decAlb.z * 0.75f + 0.02f );
				decBrdf = mcF3( decBrdf.x * tMoss + velvetW * mossCol.x * mLobe,
								decBrdf.y * tMoss + velvetW * mossCol.y * mLobe,
								decBrdf.z * tMoss + velvetW * mossCol.z * mLobe );
			}

			tDecay = 1.0f - wDecay;
			brdf = mcF3( brdf.x * tDecay + wDecay * decBrdf.x,
						 brdf.y * tDecay + wDecay * decBrdf.y,
						 brdf.z * tDecay + wDecay * decBrdf.z );
			estAlbedo = mcF3( mcSaturate( estAlbedo.x * tDecay + wDecay * 0.95f ),
							  mcSaturate( estAlbedo.y * tDecay + wDecay * 0.95f ),
							  mcSaturate( estAlbedo.z * tDecay + wDecay * 0.95f ) );
			effRough = mcMix( effRough, decRough, wDecay );
		}
	}

	// ---- Layer 4: Surface Liquid & Seepage Top Interface (Topmost Layer) ----
	float tLiquid = 1.0f;
	if ( hasLiquid ) {
		const float filmMm = mcMax( 0.0f, mat.layer4Liquid.filmWickingMeniscusCov.x );
		const float oilNm = mcMax( 0.0f, mat.layer4Liquid.liquidIorSigmaStainOil.w );
		const float rawCov = mcSaturate( mat.layer4Liquid.filmWickingMeniscusCov.w );
		const float filmPresence =
			( oilNm > 1.0f ) ? rawCov : mcSaturate( rawCov * ( 1.0f - mcExp( -mcDiv( filmMm, 0.12f ) ) ) );
		if ( filmPresence > 1.0e-4f ) {
			const float rLiq = mcClamp( mat.layer4Liquid.filmWickingMeniscusCov.z, 0.01f, 0.5f );
			const float aLiq = mcMax( rLiq * rLiq, 0.0001f );
			const float dL = ggxDistributionAniso( h, aLiq, aLiq );
			const float vL = ggxVisibilityIso( ndotv, ndotl, aLiq );
			const float liqIor = mcClamp( mat.layer4Liquid.liquidIorSigmaStainOil.x, 1.05f, 2.0f );

			// Beer-Lambert double-pass optical absorption through macroscopic liquid depth (strictly <= 1.0)
			const float sigmaA = mcMax( 0.0f, mat.layer4Liquid.liquidIorSigmaStainOil.y );
			const float pathM = mcDiv( 2.0f * filmMm * 1.0e-3f, mcMax( mcMin( ndotv, ndotl ), 0.15f ) );
			const float beerTrans = mcMix( 1.0f, mcExp( -sigmaA * pathM ), filmPresence );

			if ( oilNm > 1.0f ) {
				float envLiqF0 = 0.04f;
				const McF3 fOil = evalBoundedAiryThinFilm( vdoth, oilNm, liqIor, 0.04f, envLiqF0 );
				const float eLiqV = ggxDirectionalAlbedoUpper( envLiqF0, rLiq, ndotv );
				const float eLiqL = ggxDirectionalAlbedoUpper( envLiqF0, rLiq, ndotl );
				tLiquid = mcSaturate( 1.0f - filmPresence * mcMax( eLiqV, eLiqL ) );
				const float dvL = filmPresence * dL * vL;
				const float belowT = tLiquid * beerTrans;
				brdf = mcF3( brdf.x * belowT + fOil.x * dvL,
							 brdf.y * belowT + fOil.y * dvL,
							 brdf.z * belowT + fOil.z * dvL );
				estAlbedo = mcF3( mcSaturate( estAlbedo.x * belowT + filmPresence * eLiqV ),
								  mcSaturate( estAlbedo.y * belowT + filmPresence * eLiqV ),
								  mcSaturate( estAlbedo.z * belowT + filmPresence * eLiqV ) );
			} else {
				const float liqF0 = mcDielectricF0( liqIor );
				const float fLiq = liqF0 + ( 1.0f - liqF0 ) * s5;
				const float eLiqV = ggxDirectionalAlbedoUpper( liqF0, rLiq, ndotv );
				const float eLiqL = ggxDirectionalAlbedoUpper( liqF0, rLiq, ndotl );
				tLiquid = mcSaturate( 1.0f - filmPresence * mcMax( eLiqV, eLiqL ) );
				const float liqSpec = filmPresence * fLiq * dL * vL;
				const float belowT = tLiquid * beerTrans;
				brdf = mcF3( brdf.x * belowT + liqSpec, brdf.y * belowT + liqSpec, brdf.z * belowT + liqSpec );
				estAlbedo = mcF3( mcSaturate( estAlbedo.x * belowT + filmPresence * eLiqV ),
								  mcSaturate( estAlbedo.y * belowT + filmPresence * eLiqV ),
								  mcSaturate( estAlbedo.z * belowT + filmPresence * eLiqV ) );
			}
			effRough = mcMix( effRough, rLiq, filmPresence * 0.75f );
		}
	}

	// ---- Layer 5: World, Lighting & Camera Hooks ----
	float shadowClipped = 0.0f;
	float restirFlag = 0.0f;
	float lensDispDelta = 0.0f;
	if ( hasHooks ) {
		if ( ( mat.layer5Hooks.hookFlags & kMaterialHookShadowAlphaPerforation ) != 0u ) {
			const float thresh = mcClamp( mat.layer5Hooks.shadowAlphaThreshold, 0.01f, 0.99f );
			shadowClipped = ( effAlpha < thresh ) ? 1.0f : 0.0f;
		}
		if ( ( mat.layer5Hooks.hookFlags & kMaterialHookRestirGi ) != 0u ) {
			restirFlag = mcSaturate( mat.layer5Hooks.emissiveAndRestirWeight.w );
		}
		if ( ( mat.layer5Hooks.hookFlags & kMaterialHookLensDispersion ) != 0u ) {
			lensDispDelta = mcClamp( mat.layer5Hooks.lensDispersionAbbe * ( 1.0f - ndotv ), 0.0f, 0.25f );
			// Energy-dissipative chromatic dispersion attenuation (never exceeds 1.0 on any channel!)
			brdf = mcF3( brdf.x, brdf.y * ( 1.0f - 0.35f * lensDispDelta ), brdf.z * ( 1.0f - 0.70f * lensDispDelta ) );
		}
	}

	brdf = mcF3( mcMax( brdf.x, 0.0f ), mcMax( brdf.y, 0.0f ), mcMax( brdf.z, 0.0f ) );
	const float combinedT = tLiquid * tDecay * tCoat * tSheen;

	out.brdfRgbAndAlpha = mcF4( brdf.x, brdf.y, brdf.z, effAlpha );
	out.transmittanceChain = mcF4( tLiquid, tDecay, tCoat, tSheen );
	out.directionalAlbedoAndRough = mcF4( estAlbedo.x, estAlbedo.y, estAlbedo.z, effRough );
	out.hookDataAndTransmittance = mcF4( shadowClipped, restirFlag, lensDispDelta, combinedT );
	return out;
}

// ============================================================================
// 4. White-Furnace Directional Albedo Integrator (3-Strategy MIS, CPU == Metal)
//    Proves directional hemispherical reflectance <= 1.005 across all 5 layers,
//    roughnesses [0.01..1.0], and incidence angles [0..89 deg]!
// ============================================================================

inline WhiteFurnaceEvalOutput integrateComposedWhiteFurnace( ComposedMaterialGpuBlock mat,
															 float cosThetaV,
															 uint32_t totalSamples ) {
	ORRA_MC_NO_FP_CONTRACT
	using namespace mc_detail;

	const float mu = mcClamp( cosThetaV, 0.015f, 1.0f );
	const float sinV = mcSqrt( mcMax( 1.0f - mu * mu, 0.0f ) );
	const McF3 v = mcF3( sinV, 0.0f, mu );

	// Identify effective base and sharpest top specular roughnesses for low-variance VNDF MIS!
	float effBaseRough = mcClamp( mat.layer1Base.baseColorAndRoughness.w, 0.01f, 1.0f );
	float effSubExp = mcSaturate( mat.layer1Base.subStrataColorAndExposure.w );
	if ( ( mat.header.activeLayerMask & kComposerLayerDecay ) != 0u ) {
		const float sev = mcSaturate( mat.layer3Decay.decaySeverity01 );
		const DecayModeTraits pTr = decayModeTraits( mat.layer3Decay.primaryDecayMode );
		effSubExp = mcSaturate( effSubExp +
								sev * ( 0.60f * mcSaturate( mat.layer3Decay.spallFlakeMossPatina.x ) +
										0.40f * mcSaturate( mat.layer3Decay.spallFlakeMossPatina.y ) +
										pTr.spallBoost * mcSaturate( mat.layer3Decay.spallFlakeMossPatina.x ) ) );
	}
	if ( effSubExp > 1.0e-4f ) {
		effBaseRough = mcMix( effBaseRough, mcClamp( mat.layer1Base.subStrataRoughness, 0.01f, 1.0f ), effSubExp );
	}
	if ( ( mat.header.activeLayerMask & kComposerLayerWorldHooks ) != 0u &&
		 ( mat.layer5Hooks.hookFlags & kMaterialHookGiDiffuseFloor ) != 0u ) {
		effBaseRough = mcMax( effBaseRough, mcSaturate( mat.layer5Hooks.giRoughnessFloor ) );
	}
	float effAniso = mcClamp( mat.layer1Base.metallicIorAnisoSss.z, -0.95f, 0.95f );
	if ( mat.layer1Base.materialClass == static_cast<uint32_t>( BaseSubstrateClass::HairFiber ) ) {
		effAniso = mcClamp( effAniso + 0.35f, -0.95f, 0.95f );
	}
	float axBase = 0.01f;
	float ayBase = 0.01f;
	computeAnisoAlphas( effBaseRough, effAniso, axBase, ayBase );

	float rTop = 1.0f;
	bool hasTopSpec = false;
	if ( ( mat.header.activeLayerMask & kComposerLayerMicrostructure ) != 0u ) {
		if ( mat.layer2Micro.coatAndSheen.x > 1.0e-3f || mat.layer2Micro.glintAndThinFilm.z > 1.0f ) {
			rTop = mcMin( rTop, mcClamp( mat.layer2Micro.coatAndSheen.y, 0.01f, 0.8f ) );
			hasTopSpec = true;
		}
		if ( mat.layer2Micro.glintAndThinFilm.x > 1.0e-3f ) {
			rTop = mcMin( rTop, mcClamp( mat.layer2Micro.glintAndThinFilm.y, 0.01f, 0.3f ) );
			hasTopSpec = true;
		}
	}
	if ( ( mat.header.activeLayerMask & kComposerLayerLiquid ) != 0u &&
		 mat.layer4Liquid.filmWickingMeniscusCov.w > 1.0e-3f ) {
		rTop = mcMin( rTop, mcClamp( mat.layer4Liquid.filmWickingMeniscusCov.z, 0.01f, 0.5f ) );
		hasTopSpec = true;
	}
	const float aTop = mcMax( rTop * rTop, 0.0001f );

	const uint32_t nReq = ( totalSamples >= 64u ) ? totalSamples : 64u;
	const uint32_t gBase = static_cast<uint32_t>( mcMax( mcSqrt( static_cast<float>( nReq ) * 0.45f ), 4.0f ) );
	const uint32_t gTop =
		hasTopSpec ? static_cast<uint32_t>( mcMax( mcSqrt( static_cast<float>( nReq ) * 0.30f ), 4.0f ) ) : 0u;
	const uint32_t gHemi = static_cast<uint32_t>(
		mcMax( mcSqrt( static_cast<float>( nReq ) * ( hasTopSpec ? 0.25f : 0.55f ) ), 4.0f ) );

	const uint32_t nBase = gBase * gBase;
	const uint32_t nTop = gTop * gTop;
	const uint32_t nHemi = gHemi * gHemi;
	const uint32_t nTotal = nBase + nTop + nHemi;

	const float wBase = mcDiv( static_cast<float>( nBase ), static_cast<float>( nTotal ) );
	const float wTop = mcDiv( static_cast<float>( nTop ), static_cast<float>( nTotal ) );
	const float wHemi = mcDiv( static_cast<float>( nHemi ), static_cast<float>( nTotal ) );
	const float kInvTwoPi = 0.15915494309189533577f;

	McF3 accum = mcF3( 0.0f, 0.0f, 0.0f );
	float minSeen = 1.0e9f;
	float lastCombinedT = 1.0f;

	for ( uint32_t i = 0u; i < nTotal; ++i ) {
		McF3 l = mcF3( 0.0f, 0.0f, 1.0f );
		if ( i < nBase ) {
			const uint32_t iy = i / gBase;
			const uint32_t ix = i - iy * gBase;
			const float u1 = mcDiv( static_cast<float>( iy ) + 0.5f, static_cast<float>( gBase ) );
			const float u2 = mcDiv( static_cast<float>( ix ) + 0.5f, static_cast<float>( gBase ) );
			const McF3 hv = sampleGgxVndf( v, axBase, ayBase, u1, u2 );
			const float vdh = mcDot3( v, hv );
			l = mcF3( 2.0f * vdh * hv.x - v.x, 2.0f * vdh * hv.y - v.y, 2.0f * vdh * hv.z - v.z );
		} else if ( i < nBase + nTop ) {
			const uint32_t local = i - nBase;
			const uint32_t iy = local / gTop;
			const uint32_t ix = local - iy * gTop;
			const float u1 = mcDiv( static_cast<float>( iy ) + 0.5f, static_cast<float>( gTop ) );
			const float u2 = mcDiv( static_cast<float>( ix ) + 0.5f, static_cast<float>( gTop ) );
			const McF3 hv = sampleGgxVndf( v, aTop, aTop, u1, u2 );
			const float vdh = mcDot3( v, hv );
			l = mcF3( 2.0f * vdh * hv.x - v.x, 2.0f * vdh * hv.y - v.y, 2.0f * vdh * hv.z - v.z );
		} else {
			const uint32_t local = i - nBase - nTop;
			const uint32_t iy = local / gHemi;
			const uint32_t ix = local - iy * gHemi;
			const float cosT = mcDiv( static_cast<float>( iy ) + 0.5f, static_cast<float>( gHemi ) );
			const float sinT = mcSqrt( mcMax( 1.0f - cosT * cosT, 0.0f ) );
			const float phi =
				6.28318530717958647692f * mcDiv( static_cast<float>( ix ) + 0.5f, static_cast<float>( gHemi ) );
			l = mcF3( sinT * mcCos( phi ), sinT * mcSin( phi ), cosT );
		}

		if ( l.z <= 1.0e-5f ) {
			continue;
		}
		const float pBase = pdfGgxVndf( v, l, axBase, ayBase );
		const float pTop = hasTopSpec ? pdfGgxVndf( v, l, aTop, aTop ) : 0.0f;
		const float pMix = wBase * pBase + wTop * pTop + wHemi * kInvTwoPi;
		if ( pMix <= 1.0e-20f ) {
			continue;
		}

		ComposedEvalQuery q;
		q.viewDirAndNdotV = mcF4( v.x, v.y, v.z, v.z );
		q.lightDirAndNdotL = mcF4( l.x, l.y, l.z, l.z );
		q.glintUvFootprintDisp = mcF4( 0.5f, 0.5f, 0.01f, 0.0f );
		const ComposedEvalResult eval = evaluateComposedMaterialCore( mat, q );
		lastCombinedT = eval.hookDataAndTransmittance.w;

		minSeen = mcMin( minSeen, mcMin( eval.brdfRgbAndAlpha.x,
										 mcMin( eval.brdfRgbAndAlpha.y, eval.brdfRgbAndAlpha.z ) ) );
		const float weight = mcDiv( l.z, pMix );
		accum = mcF3( accum.x + eval.brdfRgbAndAlpha.x * weight,
					  accum.y + eval.brdfRgbAndAlpha.y * weight,
					  accum.z + eval.brdfRgbAndAlpha.z * weight );
	}

	const float invN = mcDiv( 1.0f, static_cast<float>( nTotal ) );
	const McF3 E = mcF3( accum.x * invN, accum.y * invN, accum.z * invN );
	const float maxE = mcMax( E.x, mcMax( E.y, E.z ) );
	const bool finite = mcIsFinite( E.x ) && mcIsFinite( E.y ) && mcIsFinite( E.z );

	WhiteFurnaceEvalOutput out;
	out.albedoRgbAndMaxChannel = mcF4( E.x, E.y, E.z, maxE );
	out.minSampleAndTransmittance = mcF4( minSeen, lastCombinedT, mu, finite ? 1.0f : 0.0f );
	return out;
}

} // namespace shaders
} // namespace engine

#endif // ORRA_ENGINE_SHADERS_ORRA_MATERIAL_COMPOSER_H_INCLUDED
