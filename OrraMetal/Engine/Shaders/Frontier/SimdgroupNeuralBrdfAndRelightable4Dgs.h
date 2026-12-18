#pragma once
#ifndef ORRA_ENGINE_SHADERS_FRONTIER_SIMDGROUP_NEURAL_BRDF_AND_RELIGHTABLE_4DGS_H
#define ORRA_ENGINE_SHADERS_FRONTIER_SIMDGROUP_NEURAL_BRDF_AND_RELIGHTABLE_4DGS_H

// ============================================================================
// OrraShader Wave 4C: SimdgroupNeuralBrdfAndRelightable4Dgs.h
//   1. Apple Silicon Metal 3.1 simdgroup_half8x8 Real-Time Neural BRDF / BTF
//      Material Field Evaluator (8 -> 16 -> 16 -> 8 quantized FP16 MLP)
//   2. Relightable BRDF-Decomposed 4D Gaussian Splats (dynamic directional /
//      point / area lights, shadow occlusion, GGX specular, wet-film Fresnel
//      darkening & coat boost, decay modulation, wrap subsurface scattering)
//   3. Live GPU Differentiable Relighting & LookDev Auto-Matcher (exact
//      analytical reverse-mode adjoint + deterministic GPU/CPU Adam)
//
// Shared Dual C++20 / Objective-C++ / Metal 3.1 16-Byte Aligned POD ABI &
// Exact-Parity Math.
//
// Compiles cleanly under:
//   - C++20:         -std=c++20 -Wall -Wextra -Werror
//   - Objective-C++: -x objective-c++ -std=c++20 -Wall -Wextra -Werror
//   - Metal 3.1:     -std=metal3.1 -Wall -Werror
//
// 100% Engine-generic: zero game-domain includes, symbols, or literals.
// ============================================================================

#ifdef __METAL_VERSION__
#include <metal_stdlib>
#include <metal_simdgroup_matrix>
using namespace metal;
#define ORRA_SF4C_CONST static constant constexpr
#define ORRA_SF4C_INLINE inline
#define ORRA_SF4C_THREAD thread
#define ORRA_SF4C_DEVICE device
#define ORRA_SF4C_CONSTANT constant
#define ORRA_SF4C_NODISCARD
#define ORRA_SF4C_NOEXCEPT
#define ORRA_SF4C_NO_FP_CONTRACT _Pragma( "clang fp contract(off)" )
#else
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <simd/simd.h>
#include <type_traits>
#define ORRA_SF4C_CONST inline constexpr
#define ORRA_SF4C_INLINE inline
#define ORRA_SF4C_THREAD
#define ORRA_SF4C_DEVICE
#define ORRA_SF4C_CONSTANT const
#define ORRA_SF4C_NODISCARD [[nodiscard]]
#define ORRA_SF4C_NOEXCEPT noexcept
#ifdef __clang__
#define ORRA_SF4C_NO_FP_CONTRACT _Pragma( "clang fp contract(off)" )
#else
#define ORRA_SF4C_NO_FP_CONTRACT
#endif
#endif

namespace engine {
namespace shaders {
namespace frontier {

#ifdef __METAL_VERSION__
using Sf4cF3 = metal::float3;
using Sf4cF4 = metal::float4;
#else
using Sf4cF3 = simd_float3;
using Sf4cF4 = simd_float4;
#endif

// ============================================================================
// Structural Architecture Constants (MLP Dimensions & Hardware Tile Sizes)
// ============================================================================

ORRA_SF4C_CONST float kSf4cPi = 3.14159265358979323846f;
ORRA_SF4C_CONST float kSf4cInvPi = 0.31830988618379067154f;

// 3-layer quantized Neural BRDF MLP: 8 -> 16 -> 16 -> 8
ORRA_SF4C_CONST uint32_t kNeuralBrdfInDim = 8u;
ORRA_SF4C_CONST uint32_t kNeuralBrdfHiddenDim = 16u;
ORRA_SF4C_CONST uint32_t kNeuralBrdfOutDim = 8u;
ORRA_SF4C_CONST uint32_t kNeuralBrdfBatchTile = 8u;
ORRA_SF4C_CONST uint32_t kNeuralBrdfSimdWidth = 32u;
ORRA_SF4C_CONST uint32_t kNeuralBrdfSimdGroupsPerTg = 4u; // 128 threads/TG = 32 samples/TG, 4x weight reuse

ORRA_SF4C_CONST uint32_t kNeuralBrdfW0Count = kNeuralBrdfInDim * kNeuralBrdfHiddenDim;     // 128
ORRA_SF4C_CONST uint32_t kNeuralBrdfB0Count = kNeuralBrdfHiddenDim;                        // 16
ORRA_SF4C_CONST uint32_t kNeuralBrdfW1Count = kNeuralBrdfHiddenDim * kNeuralBrdfHiddenDim; // 256
ORRA_SF4C_CONST uint32_t kNeuralBrdfB1Count = kNeuralBrdfHiddenDim;                        // 16
ORRA_SF4C_CONST uint32_t kNeuralBrdfW2Count = kNeuralBrdfHiddenDim * kNeuralBrdfOutDim;    // 128
ORRA_SF4C_CONST uint32_t kNeuralBrdfB2Count = kNeuralBrdfOutDim;                           // 8
ORRA_SF4C_CONST uint32_t kNeuralBrdfTotalParams =
	kNeuralBrdfW0Count + kNeuralBrdfB0Count + kNeuralBrdfW1Count + kNeuralBrdfB1Count + kNeuralBrdfW2Count +
	kNeuralBrdfB2Count; // 552

ORRA_SF4C_CONST uint32_t kMaxRelightDynamicLights = 16u;
ORRA_SF4C_CONST uint32_t kLookdevParamCount = 6u; // albedoR, albedoG, albedoB, roughness, metallic, coat
ORRA_SF4C_CONST uint32_t kLookdevReduceGroupSize = 256u;
ORRA_SF4C_CONST uint32_t kLookdevAdamGroupSize = 64u; // 2 SIMD groups; eliminates 1x1x1 Adam dispatch

enum DynamicLightType : uint32_t {
	kLightTypeDirectional = 0u,
	kLightTypePoint = 1u,
	kLightTypeArea = 2u,
};

enum DynamicLightFlags : uint32_t {
	kLightFlagNone = 0u,
	kLightFlagEnabled = 1u << 0u,
};

enum Relightable4DgsSplatFlags : uint32_t {
	kSplatFlagNone = 0u,
	kSplatFlagActive = 1u << 0u,
	kSplatFlagRotateNormalByQuat = 1u << 1u,
};

enum Relight4DgsFlags : uint32_t {
	kRelightFlagNone = 0u,
	kRelightFlagEnableWetness = 1u << 0u,
	kRelightFlagEnableDecay = 1u << 1u,
	kRelightFlagEnableSss = 1u << 2u,
};

// ============================================================================
// 16-Byte Aligned Shared CPU <-> Metal 3.1 POD ABI Structs
// ============================================================================

// 1120-byte quantized FP16 MLP weight block for 8 -> 16 -> 16 -> 8 Neural BRDF.
// Weights are stored row-major [inDim][outDim] as IEEE-754 binary16 bit patterns
// so both C++20 and Metal 3.1 simdgroup_half8x8 tiles interpret them identically.
struct alignas( 16 ) NeuralBrdfMlpWeights {
	uint16_t w0[kNeuralBrdfW0Count]; //   0..255: Layer 0 weights [8 x 16] (binary16)
	uint16_t b0[kNeuralBrdfB0Count]; // 256..287: Layer 0 biases  [16]     (binary16)
	uint16_t w1[kNeuralBrdfW1Count]; // 288..799: Layer 1 weights [16 x 16](binary16)
	uint16_t b1[kNeuralBrdfB1Count]; // 800..831: Layer 1 biases  [16]     (binary16)
	uint16_t w2[kNeuralBrdfW2Count]; // 832..1087:Layer 2 weights [16 x 8] (binary16)
	uint16_t b2[kNeuralBrdfB2Count]; // 1088..1103:Layer 2 biases [8]      (binary16)
	uint32_t version;                // 1104..1107: ABI version (1)
	uint32_t materialClassId;        // 1108..1111: material family tag
	float outputScale;               // 1112..1115: specular output dynamic range multiplier
	uint32_t flags;                  // 1116..1119: reserved flags
};
static_assert( sizeof( NeuralBrdfMlpWeights ) == 1120, "NeuralBrdfMlpWeights must be exactly 1120 bytes" );
static_assert( alignof( NeuralBrdfMlpWeights ) == 16, "NeuralBrdfMlpWeights must be 16-byte aligned" );

// 32-byte Neural BRDF shading input: 4 Rusinkiewicz coordinates + 4 latent codes.
struct alignas( 16 ) NeuralBrdfSampleInput {
	float cosThetaH; //  0..3:  cos(theta_h) in [0, 1]
	float sinThetaH; //  4..7:  sin(theta_h) in [0, 1]
	float cosThetaD; //  8..11: cos(theta_d) in [0, 1]
	float cosPhiD;   // 12..15: cos(phi_d)   in [-1, 1]
	float latent[4]; // 16..31: 4 learned latent material appearance codes
};
static_assert( sizeof( NeuralBrdfSampleInput ) == 32, "NeuralBrdfSampleInput must be exactly 32 bytes" );
static_assert( alignof( NeuralBrdfSampleInput ) == 16, "NeuralBrdfSampleInput must be 16-byte aligned" );

// 32-byte Neural BRDF shading output: RGB diffuse, RGB specular, roughness, energy scale.
struct alignas( 16 ) NeuralBrdfSampleOutput {
	float diffuseRgb[3];  //  0..11: RGB diffuse reflectance
	float specularRgb[3]; // 12..23: RGB specular reflectance
	float roughness;      // 24..27: effective roughness in [0.04, 1.0]
	float energyScale;    // 28..31: energy conservation scale in [0, 1]
};
static_assert( sizeof( NeuralBrdfSampleOutput ) == 32, "NeuralBrdfSampleOutput must be exactly 32 bytes" );
static_assert( alignof( NeuralBrdfSampleOutput ) == 16, "NeuralBrdfSampleOutput must be 16-byte aligned" );

// 16-byte Neural BRDF compute dispatch uniforms.
struct alignas( 16 ) NeuralBrdfDispatchUniforms {
	uint32_t sampleCount; //  0..3: active shading sample count
	uint32_t batchCount8; //  4..7: number of 8-sample simdgroup batches
	uint32_t flags;       //  8..11: dispatch flags
	uint32_t reserved;    // 12..15: explicit 16-byte pad
};
static_assert( sizeof( NeuralBrdfDispatchUniforms ) == 16, "NeuralBrdfDispatchUniforms must be exactly 16 bytes" );
static_assert( alignof( NeuralBrdfDispatchUniforms ) == 16, "NeuralBrdfDispatchUniforms must be 16-byte aligned" );

// 112-byte Relightable BRDF-Decomposed 4D Gaussian Splat primitive.
struct alignas( 16 ) Relightable4DgsSplat {
	float centerPos[3];    //   0..11: world-space 3D center (m)
	float opacity;         //  12..15: evaluated temporal opacity in [0, 1]
	float cov3dScale[3];   //  16..27: 3D Gaussian semi-axis scales (m)
	float roughness;       //  28..31: perceptual GGX roughness in [0.04, 1.0]
	float rotQuat[4];      //  32..47: unit orientation quaternion (x, y, z, w)
	float baseAlbedo[3];   //  48..59: linear RGB base albedo in [0, 1]
	float metallic;        //  60..63: metallic conductor factor in [0, 1]
	float normalWorld[3];  //  64..75: world-space unit surface normal
	float sssWeight;       //  76..79: subsurface wrap scattering weight in [0, 1]
	float residualSh0[3];  //  80..91: view-independent residual SH0 RGB term
	float wetFilmDepthMm;  //  92..95: liquid film thickness on surface (mm) [0..5]
	float decayMask;       //  96..99: weathering/decay progression mask [0..1]
	float shadowOcclusion; // 100..103: live dynamic shadow occlusion [0=lit .. 1=occluded]
	uint32_t flags;        // 104..107: Relightable4DgsSplatFlags bitmask
	uint32_t materialId;   // 108..111: optional material cluster tag
};
static_assert( sizeof( Relightable4DgsSplat ) == 112, "Relightable4DgsSplat must be exactly 112 bytes" );
static_assert( alignof( Relightable4DgsSplat ) == 16, "Relightable4DgsSplat must be 16-byte aligned" );

// 64-byte Dynamic Light Prompt supporting directional, point, and area emitters.
struct alignas( 16 ) DynamicLightPrompt {
	float positionOrDir[3]; //  0..11: world position (point/area) or unit dir TO light (directional)
	uint32_t lightType;     // 12..15: DynamicLightType
	float radianceRgb[3];   // 16..27: linear RGB radiance / luminous intensity
	float rangeOrRadius;    // 28..31: attenuation range (point) or emitter radius (area) in meters
	float areaNormal[3];    // 32..43: unit emission normal for area lights
	float areaHalfWidth;    // 44..47: emitter half-width (m) for area-light roughness widening
	float shadowOcclusion;  // 48..51: per-light shadow occlusion factor [0=lit .. 1=occluded]
	float ambientScale;     // 52..55: optional sky/bounce fill scale
	uint32_t flags;         // 56..59: DynamicLightFlags bitmask
	uint32_t reserved;      // 60..63: explicit 16-byte pad
};
static_assert( sizeof( DynamicLightPrompt ) == 64, "DynamicLightPrompt must be exactly 64 bytes" );
static_assert( alignof( DynamicLightPrompt ) == 16, "DynamicLightPrompt must be 16-byte aligned" );

// 48-byte Relit 4DGS splat shading breakdown for live rendering and verification.
struct alignas( 16 ) Relit4DgsSplatOutput {
	float totalRgb[3];     //  0..11: final relit linear RGB
	float effectiveRough;  // 12..15: post-decay & post-wetness effective roughness
	float diffuseRgb[3];   // 16..27: direct diffuse + wrap subsurface contribution
	float wetCoatFactor;   // 28..31: effective liquid clearcoat strength in [0, 1]
	float specularRgb[3];  // 32..43: direct substrate GGX + wet clearcoat specular
	float ndotlPrimary;    // 44..47: primary light cos(N, L) in [0, 1]
};
static_assert( sizeof( Relit4DgsSplatOutput ) == 48, "Relit4DgsSplatOutput must be exactly 48 bytes" );
static_assert( alignof( Relit4DgsSplatOutput ) == 16, "Relit4DgsSplatOutput must be 16-byte aligned" );

// 48-byte Relightable 4DGS compute pass uniforms.
struct alignas( 16 ) Relight4DgsUniforms {
	float cameraPos[3];       //  0..11: world camera position
	uint32_t splatCount;      // 12..15: active splat count
	float ambientRgb[3];      // 16..27: scene ambient irradiance RGB
	uint32_t lightCount;      // 28..31: active light count (<= kMaxRelightDynamicLights)
	float globalWetnessScale; // 32..35: global wetness depth multiplier
	float globalDecayScale;   // 36..39: global decay mask multiplier
	float residualShWeight;   // 40..43: residual SH0 blend weight
	uint32_t flags;           // 44..47: Relight4DgsFlags bitmask
};
static_assert( sizeof( Relight4DgsUniforms ) == 48, "Relight4DgsUniforms must be exactly 48 bytes" );
static_assert( alignof( Relight4DgsUniforms ) == 16, "Relight4DgsUniforms must be 16-byte aligned" );

// 80-byte LookDev Swatch / Shaderball reference pixel for differentiable fitting.
struct alignas( 16 ) LookdevSwatchPixel {
	float normal[3];    //  0..11: unit surface normal N
	float weight;       // 12..15: pixel mask weight (0 = ignored background)
	float viewDir[3];   // 16..27: unit view vector V
	float ambientIrr;   // 28..31: neutral studio ambient fill irradiance
	float lightDir[3];  // 32..43: unit primary light direction L
	float pad0;         // 44..47: explicit pad
	float lightRgb[3];  // 48..59: linear primary light radiance RGB
	float pad1;         // 60..63: explicit pad
	float targetRgb[3]; // 64..75: target reference linear RGB
	float pad2;         // 76..79: explicit pad
};
static_assert( sizeof( LookdevSwatchPixel ) == 80, "LookdevSwatchPixel must be exactly 80 bytes" );
static_assert( alignof( LookdevSwatchPixel ) == 16, "LookdevSwatchPixel must be 16-byte aligned" );

// 32-byte value-passed material parameter vector for address-space-clean MSL/C++ sharing.
struct alignas( 16 ) LookdevMaterialParams {
	float p[8]; // [0..2]=albedoRGB, [3]=roughness, [4]=metallic, [5]=coat, [6..7]=0
};
static_assert( sizeof( LookdevMaterialParams ) == 32, "LookdevMaterialParams must be exactly 32 bytes" );
static_assert( alignof( LookdevMaterialParams ) == 16, "LookdevMaterialParams must be 16-byte aligned" );

// 160-byte GPU/CPU Differentiable LookDev Adam Optimization State.
struct alignas( 16 ) DiffLookdevFitState {
	float params[8];    //   0..31: [0..2]=albedoRGB, [3]=roughness, [4]=metallic, [5]=coat, [6..7]=0
	float grad[8];      //  32..63: [0..5]=mean dL/dp, [6]=lossSum, [7]=weightSum
	float adamM[8];     //  64..95: Adam first moment estimates m_t[0..5]
	float adamV[8];     //  96..127: Adam second moment estimates v_t[0..5]
	float currentMse;   // 128..131: most recently evaluated weighted RGB MSE
	float initialMse;   // 132..135: iteration-0 baseline weighted RGB MSE
	float learningRate; // 136..139: Adam base step size
	float adamBeta1;    // 140..143: Adam beta1
	float adamBeta2;    // 144..147: Adam beta2
	float adamEps;      // 148..151: Adam epsilon
	uint32_t iteration; // 152..155: completed Adam optimization iterations
	uint32_t converged; // 156..159: 1 once MSE <= targetMse, else 0
};
static_assert( sizeof( DiffLookdevFitState ) == 160, "DiffLookdevFitState must be exactly 160 bytes" );
static_assert( alignof( DiffLookdevFitState ) == 16, "DiffLookdevFitState must be 16-byte aligned" );

// 32-byte Differentiable LookDev dispatch uniforms.
struct alignas( 16 ) DiffLookdevUniforms {
	uint32_t pixelCount;      //  0..3: active swatch pixel count
	uint32_t numGroups;       //  4..7: reduction threadgroup count
	uint32_t maxIterations;   //  8..11: maximum allowed optimization iterations
	float targetMse;          // 12..15: convergence MSE threshold
	uint32_t applyAdamUpdate; // 16..19: 1 = run Adam update, 0 = eval MSE & gradients only
	float lrDecayPerIter;     // 20..23: smooth inverse decay: lr / (1 + lrDecayPerIter * iter)
	uint32_t flags;           // 24..27: reserved flags
	uint32_t reserved;        // 28..31: explicit 16-byte pad
};
static_assert( sizeof( DiffLookdevUniforms ) == 32, "DiffLookdevUniforms must be exactly 32 bytes" );
static_assert( alignof( DiffLookdevUniforms ) == 16, "DiffLookdevUniforms must be 16-byte aligned" );

#ifndef __METAL_VERSION__
static_assert( std::is_trivially_copyable_v<NeuralBrdfMlpWeights> &&
			   std::is_standard_layout_v<NeuralBrdfMlpWeights> );
static_assert( std::is_trivially_copyable_v<NeuralBrdfSampleInput> &&
			   std::is_standard_layout_v<NeuralBrdfSampleInput> );
static_assert( std::is_trivially_copyable_v<NeuralBrdfSampleOutput> &&
			   std::is_standard_layout_v<NeuralBrdfSampleOutput> );
static_assert( std::is_trivially_copyable_v<NeuralBrdfDispatchUniforms> &&
			   std::is_standard_layout_v<NeuralBrdfDispatchUniforms> );
static_assert( std::is_trivially_copyable_v<Relightable4DgsSplat> &&
			   std::is_standard_layout_v<Relightable4DgsSplat> );
static_assert( std::is_trivially_copyable_v<DynamicLightPrompt> &&
			   std::is_standard_layout_v<DynamicLightPrompt> );
static_assert( std::is_trivially_copyable_v<Relit4DgsSplatOutput> &&
			   std::is_standard_layout_v<Relit4DgsSplatOutput> );
static_assert( std::is_trivially_copyable_v<Relight4DgsUniforms> &&
			   std::is_standard_layout_v<Relight4DgsUniforms> );
static_assert( std::is_trivially_copyable_v<LookdevSwatchPixel> &&
			   std::is_standard_layout_v<LookdevSwatchPixel> );
static_assert( std::is_trivially_copyable_v<LookdevMaterialParams> &&
			   std::is_standard_layout_v<LookdevMaterialParams> );
static_assert( std::is_trivially_copyable_v<DiffLookdevFitState> &&
			   std::is_standard_layout_v<DiffLookdevFitState> );
static_assert( std::is_trivially_copyable_v<DiffLookdevUniforms> &&
			   std::is_standard_layout_v<DiffLookdevUniforms> );
#endif

// ============================================================================
// Portable Precise Math & IEEE-754 Binary16 Helpers (CPU <-> Metal 3.1)
// ============================================================================

ORRA_SF4C_NODISCARD ORRA_SF4C_INLINE float sf4cClamp( float x, float lo, float hi ) ORRA_SF4C_NOEXCEPT {
#ifdef __METAL_VERSION__
	return clamp( x, lo, hi );
#else
	return std::clamp( x, lo, hi );
#endif
}

ORRA_SF4C_NODISCARD ORRA_SF4C_INLINE float sf4cMax( float a, float b ) ORRA_SF4C_NOEXCEPT {
	return ( a > b ) ? a : b;
}

ORRA_SF4C_NODISCARD ORRA_SF4C_INLINE float sf4cMin( float a, float b ) ORRA_SF4C_NOEXCEPT {
	return ( a < b ) ? a : b;
}

ORRA_SF4C_NODISCARD ORRA_SF4C_INLINE float sf4cSqrt( float x ) ORRA_SF4C_NOEXCEPT {
	const float v = ( x > 0.0f ) ? x : 0.0f;
#ifdef __METAL_VERSION__
	return metal::precise::sqrt( v );
#else
	return std::sqrt( v );
#endif
}

ORRA_SF4C_NODISCARD ORRA_SF4C_INLINE float sf4cExp( float x ) ORRA_SF4C_NOEXCEPT {
	const float cx = sf4cClamp( x, -80.0f, 80.0f );
#ifdef __METAL_VERSION__
	return metal::precise::exp( cx );
#else
	return std::exp( cx );
#endif
}

ORRA_SF4C_NODISCARD ORRA_SF4C_INLINE float sf4cCos( float x ) ORRA_SF4C_NOEXCEPT {
#ifdef __METAL_VERSION__
	return metal::precise::cos( x );
#else
	return std::cos( x );
#endif
}

ORRA_SF4C_NODISCARD ORRA_SF4C_INLINE float sf4cPow( float base, float exponent ) ORRA_SF4C_NOEXCEPT {
	if ( base <= 0.0f ) {
		return ( exponent == 0.0f ) ? 1.0f : 0.0f;
	}
#ifdef __METAL_VERSION__
	return metal::precise::pow( base, exponent );
#else
	return std::pow( base, exponent );
#endif
}

ORRA_SF4C_NODISCARD ORRA_SF4C_INLINE bool sf4cIsFinite( float x ) ORRA_SF4C_NOEXCEPT {
#ifdef __METAL_VERSION__
	return isfinite( x );
#else
	return std::isfinite( x );
#endif
}

ORRA_SF4C_NODISCARD ORRA_SF4C_INLINE Sf4cF3 sf4cMakeF3( float x, float y, float z ) ORRA_SF4C_NOEXCEPT {
#ifdef __METAL_VERSION__
	return metal::float3( x, y, z );
#else
	return simd_make_float3( x, y, z );
#endif
}

ORRA_SF4C_NODISCARD ORRA_SF4C_INLINE float sf4cDot3( Sf4cF3 a, Sf4cF3 b ) ORRA_SF4C_NOEXCEPT {
	ORRA_SF4C_NO_FP_CONTRACT
	return ( a.x * b.x + a.y * b.y ) + a.z * b.z;
}

ORRA_SF4C_NODISCARD ORRA_SF4C_INLINE Sf4cF3 sf4cNormalize3( Sf4cF3 v, Sf4cF3 fallback ) ORRA_SF4C_NOEXCEPT {
	ORRA_SF4C_NO_FP_CONTRACT
	const float len2 = sf4cDot3( v, v );
	if ( len2 > 1.0e-12f && sf4cIsFinite( len2 ) ) {
		const float inv = 1.0f / sf4cSqrt( len2 );
		return sf4cMakeF3( v.x * inv, v.y * inv, v.z * inv );
	}
	return fallback;
}

ORRA_SF4C_NODISCARD ORRA_SF4C_INLINE Sf4cF3 sf4cQuatRotate3( float qx, float qy, float qz, float qw,
															 Sf4cF3 v ) ORRA_SF4C_NOEXCEPT {
	ORRA_SF4C_NO_FP_CONTRACT
	const float len2 = ( qx * qx + qy * qy ) + ( qz * qz + qw * qw );
	if ( len2 <= 1.0e-12f || !sf4cIsFinite( len2 ) ) {
		return v;
	}
	const float inv = 1.0f / sf4cSqrt( len2 );
	const float x = qx * inv;
	const float y = qy * inv;
	const float z = qz * inv;
	const float w = qw * inv;
	const float tx = 2.0f * ( y * v.z - z * v.y );
	const float ty = 2.0f * ( z * v.x - x * v.z );
	const float tz = 2.0f * ( x * v.y - y * v.x );
	return sf4cMakeF3( v.x + w * tx + ( y * tz - z * ty ), v.y + w * ty + ( z * tx - x * tz ),
					   v.z + w * tz + ( x * ty - y * tx ) );
}

// IEEE-754 binary16 round-to-nearest-even conversion (bit-identical CPU <-> Metal half).
ORRA_SF4C_NODISCARD ORRA_SF4C_INLINE uint16_t sf4cFloatToHalfBits( float v ) ORRA_SF4C_NOEXCEPT {
#ifdef __METAL_VERSION__
	return as_type<uint16_t>( half( v ) );
#else
	uint32_t f = 0u;
	std::memcpy( &f, &v, sizeof( f ) );
	const uint32_t sign = ( f >> 16u ) & 0x8000u;
	const int32_t exp = static_cast<int32_t>( ( f >> 23u ) & 0xFFu ) - 127 + 15;
	const uint32_t mant = f & 0x007FFFFFu;
	if ( exp <= 0 ) {
		if ( exp < -10 ) {
			return static_cast<uint16_t>( sign );
		}
		const uint32_t shifted = mant | 0x00800000u;
		const uint32_t shift = static_cast<uint32_t>( 14 - exp );
		const uint32_t halfBit = 1u << ( shift - 1u );
		const uint32_t rem = shifted & ( ( 1u << shift ) - 1u );
		uint32_t rounded = shifted >> shift;
		if ( rem > halfBit || ( rem == halfBit && ( rounded & 1u ) != 0u ) ) {
			++rounded;
		}
		return static_cast<uint16_t>( sign | rounded );
	}
	if ( exp >= 31 || ( exp == 30 && mant >= 0x007FF000u ) ) {
		return static_cast<uint16_t>( sign | 0x7BFFu );
	}
	return static_cast<uint16_t>(
		sign |
		( ( static_cast<uint32_t>( exp ) << 10u ) +
		  ( ( mant + 0x00000FFFu + ( ( mant >> 13u ) & 1u ) ) >> 13u ) ) );
#endif
}

ORRA_SF4C_NODISCARD ORRA_SF4C_INLINE float sf4cHalfBitsToFloat( uint16_t h ) ORRA_SF4C_NOEXCEPT {
#ifdef __METAL_VERSION__
	return float( as_type<half>( h ) );
#else
	const uint32_t sign = static_cast<uint32_t>( h & 0x8000u ) << 16u;
	const uint32_t exp = static_cast<uint32_t>( ( h >> 10u ) & 0x1Fu );
	const uint32_t mant = static_cast<uint32_t>( h & 0x03FFu );
	uint32_t f = 0u;
	if ( exp == 0u ) {
		if ( mant == 0u ) {
			f = sign;
		} else {
			int32_t e = -14;
			uint32_t m = mant;
			while ( ( m & 0x0400u ) == 0u ) {
				m <<= 1u;
				--e;
			}
			m &= 0x03FFu;
			f = sign | ( static_cast<uint32_t>( e + 127 ) << 23u ) | ( m << 13u );
		}
	} else if ( exp == 31u ) {
		f = sign | 0x7F800000u | ( mant << 13u );
	} else {
		f = sign | ( ( exp + 112u ) << 23u ) | ( mant << 13u );
	}
	float out = 0.0f;
	std::memcpy( &out, &f, sizeof( out ) );
	return out;
#endif
}

ORRA_SF4C_NODISCARD ORRA_SF4C_INLINE float sf4cRoundHalfFloat( float v ) ORRA_SF4C_NOEXCEPT {
	return sf4cHalfBitsToFloat( sf4cFloatToHalfBits( v ) );
}

ORRA_SF4C_NODISCARD ORRA_SF4C_INLINE float sf4cSilu( float x ) ORRA_SF4C_NOEXCEPT {
	ORRA_SF4C_NO_FP_CONTRACT
	const float cx = sf4cClamp( x, -16.0f, 16.0f );
	return cx / ( 1.0f + sf4cExp( -cx ) );
}

ORRA_SF4C_NODISCARD ORRA_SF4C_INLINE float sf4cSigmoid( float x ) ORRA_SF4C_NOEXCEPT {
	ORRA_SF4C_NO_FP_CONTRACT
	const float cx = sf4cClamp( x, -16.0f, 16.0f );
	return 1.0f / ( 1.0f + sf4cExp( -cx ) );
}

// ============================================================================
// Pillar 1 Ground-Truth Anisotropic & Iridescent Material Field Oracle
// (Rusinkiewicz cosThetaH, sinThetaH, cosThetaD, cosPhiD + 4 latent codes)
// ============================================================================

ORRA_SF4C_NODISCARD ORRA_SF4C_INLINE NeuralBrdfSampleOutput
evalGroundTruthAnisoIridescentBrdf( NeuralBrdfSampleInput in ) ORRA_SF4C_NOEXCEPT {
	ORRA_SF4C_NO_FP_CONTRACT
	const float cth = sf4cClamp( in.cosThetaH, 0.0f, 1.0f );
	const float sth = sf4cClamp( in.sinThetaH, 0.0f, 1.0f );
	const float ctd = sf4cClamp( in.cosThetaD, 0.0f, 1.0f );
	const float cpd = sf4cClamp( in.cosPhiD, -1.0f, 1.0f );

	const float u0 = 0.5f * sf4cClamp( in.latent[0], -1.0f, 1.0f ) + 0.5f;
	const float u1 = 0.5f * sf4cClamp( in.latent[1], -1.0f, 1.0f ) + 0.5f;
	const float u2 = 0.5f * sf4cClamp( in.latent[2], -1.0f, 1.0f ) + 0.5f;
	const float u3 = 0.5f * sf4cClamp( in.latent[3], -1.0f, 1.0f ) + 0.5f;

	// Anisotropic tangent/bitangent roughness modulation along difference azimuth phi_d.
	const float baseRough = 0.28f + 0.36f * u3;
	const float anisoAmt = 0.35f * u1;
	const float rx = sf4cClamp( baseRough * ( 1.0f + anisoAmt ), 0.14f, 0.88f );
	const float ry = sf4cClamp( baseRough * ( 1.0f - anisoAmt ), 0.14f, 0.85f );
	const float cpd2 = cpd * cpd;
	const float rEff = sf4cClamp( rx * cpd2 + ry * ( 1.0f - cpd2 ), 0.14f, 0.88f );

	// Smooth anisotropic microfacet specular envelope (well-conditioned in [0, 0.95]).
	const float r2 = sf4cMax( rEff * rEff, 0.08f );
	const float denom = cth * cth + ( sth * sth ) / r2;
	const float lobe = 1.0f / ( denom * denom );
	const float specEnv = sf4cClamp( 0.88f * lobe * ( 0.35f + 0.65f * ctd ), 0.0f, 0.95f );

	// Schlick Fresnel grazing rise + thin-film Airy-like spectral iridescence phase.
	const float om = 1.0f - ctd;
	const float om2 = om * om;
	const float fresnel = 0.16f + 0.84f * ( om2 * om2 * om );
	const float opd = ( 1.35f + 1.45f * u2 ) * ( 0.25f + 0.75f * ctd );
	const float iridR = 0.52f + 0.38f * sf4cCos( opd * 2.0f + 0.20f );
	const float iridG = 0.52f + 0.38f * sf4cCos( opd * 2.0f + 2.29f );
	const float iridB = 0.52f + 0.38f * sf4cCos( opd * 2.0f + 4.39f );
	const float specAmp = specEnv * ( 0.42f + 0.58f * fresnel );

	const float baseR = 0.18f + 0.54f * u0;
	const float baseG = 0.22f + 0.36f * ( 1.0f - u0 );
	const float baseB = 0.28f + 0.42f * ( 1.0f - 0.5f * u0 );
	const float diffAtten = ( 1.0f - 0.32f * fresnel ) * ( 0.72f + 0.28f * ctd );

	NeuralBrdfSampleOutput out;
	out.diffuseRgb[0] = sf4cClamp( baseR * diffAtten, 0.02f, 0.96f );
	out.diffuseRgb[1] = sf4cClamp( baseG * diffAtten, 0.02f, 0.96f );
	out.diffuseRgb[2] = sf4cClamp( baseB * diffAtten, 0.02f, 0.96f );
	out.specularRgb[0] = sf4cClamp( specAmp * iridR, 0.01f, 0.96f );
	out.specularRgb[1] = sf4cClamp( specAmp * iridG, 0.01f, 0.96f );
	out.specularRgb[2] = sf4cClamp( specAmp * iridB, 0.01f, 0.96f );
	out.roughness = rEff;
	out.energyScale = sf4cClamp( 0.94f - 0.24f * specEnv * fresnel - 0.08f * sth, 0.20f, 0.96f );
	return out;
}

// ============================================================================
// Pillar 2: Exact CPU <-> Metal 3.1 Relightable BRDF-Decomposed 4DGS Shading
// ============================================================================

ORRA_SF4C_NODISCARD ORRA_SF4C_INLINE Relit4DgsSplatOutput
relight4DgsSplat( Relightable4DgsSplat splat, Relight4DgsUniforms u,
				  const ORRA_SF4C_DEVICE DynamicLightPrompt* lights ) ORRA_SF4C_NOEXCEPT {
	ORRA_SF4C_NO_FP_CONTRACT
	Relit4DgsSplatOutput out;
	out.totalRgb[0] = 0.0f;
	out.totalRgb[1] = 0.0f;
	out.totalRgb[2] = 0.0f;
	out.effectiveRough = 0.5f;
	out.diffuseRgb[0] = 0.0f;
	out.diffuseRgb[1] = 0.0f;
	out.diffuseRgb[2] = 0.0f;
	out.wetCoatFactor = 0.0f;
	out.specularRgb[0] = 0.0f;
	out.specularRgb[1] = 0.0f;
	out.specularRgb[2] = 0.0f;
	out.ndotlPrimary = 0.0f;

	if ( ( splat.flags & kSplatFlagActive ) == 0u || splat.opacity <= 0.0f ) {
		return out;
	}

	Sf4cF3 N = sf4cNormalize3(
		sf4cMakeF3( splat.normalWorld[0], splat.normalWorld[1], splat.normalWorld[2] ),
		sf4cMakeF3( 0.0f, 1.0f, 0.0f ) );
	if ( ( splat.flags & kSplatFlagRotateNormalByQuat ) != 0u ) {
		N = sf4cNormalize3(
			sf4cQuatRotate3( splat.rotQuat[0], splat.rotQuat[1], splat.rotQuat[2], splat.rotQuat[3], N ),
			sf4cMakeF3( 0.0f, 1.0f, 0.0f ) );
	}

	const Sf4cF3 pos = sf4cMakeF3( splat.centerPos[0], splat.centerPos[1], splat.centerPos[2] );
	const Sf4cF3 V = sf4cNormalize3(
		sf4cMakeF3( u.cameraPos[0] - pos.x, u.cameraPos[1] - pos.y, u.cameraPos[2] - pos.z ),
		sf4cMakeF3( 0.0f, 0.0f, 1.0f ) );
	const float ndotv = sf4cMax( sf4cDot3( N, V ), 1.0e-4f );

	// 1. Decay / weathering modulation (darkens & desaturates albedo, roughens microsurface).
	const float decayRaw = ( ( u.flags & kRelightFlagEnableDecay ) != 0u )
							   ? sf4cClamp( splat.decayMask * u.globalDecayScale, 0.0f, 1.0f )
							   : 0.0f;
	float albR = sf4cClamp( splat.baseAlbedo[0], 0.0f, 1.0f );
	float albG = sf4cClamp( splat.baseAlbedo[1], 0.0f, 1.0f );
	float albB = sf4cClamp( splat.baseAlbedo[2], 0.0f, 1.0f );
	if ( decayRaw > 0.0f ) {
		const float keep = 1.0f - 0.38f * decayRaw;
		albR = sf4cClamp( albR * keep + 0.035f * decayRaw, 0.0f, 1.0f );
		albG = sf4cClamp( albG * keep + 0.030f * decayRaw, 0.0f, 1.0f );
		albB = sf4cClamp( albB * keep + 0.024f * decayRaw, 0.0f, 1.0f );
	}
	const float baseRough = sf4cClamp( splat.roughness, 0.04f, 1.0f );
	const float decayedRough = sf4cClamp( baseRough + 0.32f * decayRaw * ( 1.0f - baseRough ), 0.04f, 1.0f );
	const float effMetal = sf4cClamp( splat.metallic, 0.0f, 1.0f ) * ( 1.0f - 0.35f * decayRaw );

	// 2. Wet-film optical response: porous dielectric internal-reflection darkening +
	//    microsurface smoothing + crisp water-film Fresnel clearcoat (IOR 1.333, F0 = 0.02037).
	const float wetMm = ( ( u.flags & kRelightFlagEnableWetness ) != 0u )
							? sf4cClamp( splat.wetFilmDepthMm * u.globalWetnessScale, 0.0f, 5.0f )
							: 0.0f;
	const float wetFactor = ( wetMm > 0.0f ) ? sf4cClamp( 1.0f - sf4cExp( -wetMm * 1.25f ), 0.0f, 1.0f ) : 0.0f;
	const float darkenPow = 1.0f + 0.85f * wetFactor * ( 1.0f - effMetal );
	if ( wetFactor > 0.0f ) {
		albR = sf4cPow( sf4cMax( albR, 1.0e-5f ), darkenPow );
		albG = sf4cPow( sf4cMax( albG, 1.0e-5f ), darkenPow );
		albB = sf4cPow( sf4cMax( albB, 1.0e-5f ), darkenPow );
	}
	const float effRough = sf4cClamp( decayedRough * ( 1.0f - 0.45f * wetFactor ), 0.04f, 1.0f );
	const float wetCoat = wetFactor * 0.90f;

	const float f0R = 0.04f + ( albR - 0.04f ) * effMetal;
	const float f0G = 0.04f + ( albG - 0.04f ) * effMetal;
	const float f0B = 0.04f + ( albB - 0.04f ) * effMetal;
	const float splatVis = 1.0f - sf4cClamp( splat.shadowOcclusion, 0.0f, 1.0f );
	const float sssW =
		( ( u.flags & kRelightFlagEnableSss ) != 0u ) ? sf4cClamp( splat.sssWeight, 0.0f, 1.0f ) : 0.0f;

	float diffAccumR = 0.0f;
	float diffAccumG = 0.0f;
	float diffAccumB = 0.0f;
	float specAccumR = 0.0f;
	float specAccumG = 0.0f;
	float specAccumB = 0.0f;
	float ambExtraR = 0.0f;
	float ambExtraG = 0.0f;
	float ambExtraB = 0.0f;
	float primaryNdotL = 0.0f;

	uint32_t lightCount =
		( u.lightCount <= kMaxRelightDynamicLights ) ? u.lightCount : kMaxRelightDynamicLights;
#ifndef __METAL_VERSION__
	if ( lights == nullptr ) {
		lightCount = 0u;
	}
#endif

	for ( uint32_t li = 0u; li < lightCount; ++li ) {
		const DynamicLightPrompt light = lights[li];
		if ( ( light.flags & kLightFlagEnabled ) == 0u ) {
			continue;
		}

		Sf4cF3 L = sf4cMakeF3( 0.0f, 1.0f, 0.0f );
		float atten = 1.0f;
		float alphaSpec = effRough * effRough;
		float areaSpecNorm = 1.0f;

		if ( light.lightType == kLightTypeDirectional ) {
			L = sf4cNormalize3(
				sf4cMakeF3( light.positionOrDir[0], light.positionOrDir[1], light.positionOrDir[2] ),
				sf4cMakeF3( 0.0f, 1.0f, 0.0f ) );
			atten = 1.0f;
		} else if ( light.lightType == kLightTypePoint ) {
			const Sf4cF3 toL = sf4cMakeF3( light.positionOrDir[0] - pos.x, light.positionOrDir[1] - pos.y,
										   light.positionOrDir[2] - pos.z );
			const float dist2 = sf4cDot3( toL, toL );
			const float dist = sf4cSqrt( sf4cMax( dist2, 1.0e-8f ) );
			const float invDist = 1.0f / dist;
			L = sf4cMakeF3( toL.x * invDist, toL.y * invDist, toL.z * invDist );
			const float range = sf4cMax( light.rangeOrRadius, 0.05f );
			const float ratio = dist / range;
			const float r2 = ratio * ratio;
			const float win = sf4cClamp( 1.0f - r2 * r2, 0.0f, 1.0f );
			atten = ( win * win ) / ( dist2 + 0.01f );
		} else {
			// Area disc/rect emitter with emitter-cosine + solid-angle attenuation + MRP roughness widening.
			const Sf4cF3 toL = sf4cMakeF3( light.positionOrDir[0] - pos.x, light.positionOrDir[1] - pos.y,
										   light.positionOrDir[2] - pos.z );
			const float dist2 = sf4cDot3( toL, toL );
			const float dist = sf4cSqrt( sf4cMax( dist2, 1.0e-8f ) );
			const float invDist = 1.0f / dist;
			L = sf4cMakeF3( toL.x * invDist, toL.y * invDist, toL.z * invDist );
			const Sf4cF3 emitN = sf4cNormalize3(
				sf4cMakeF3( light.areaNormal[0], light.areaNormal[1], light.areaNormal[2] ),
				sf4cMakeF3( -L.x, -L.y, -L.z ) );
			const float emitCos = sf4cMax( sf4cDot3( emitN, sf4cMakeF3( -L.x, -L.y, -L.z ) ), 0.0f );
			const float radius = sf4cMax( light.rangeOrRadius, 0.05f );
			const float rad2 = radius * radius;
			atten = emitCos * ( rad2 / ( dist2 + rad2 ) );
			const float baseA = effRough * effRough;
			const float widen = sf4cMax( radius, light.areaHalfWidth ) / ( 2.0f * sf4cMax( dist, 0.1f ) );
			alphaSpec = sf4cClamp( baseA + widen, 0.0016f, 1.0f );
			const float normRatio = baseA / alphaSpec;
			areaSpecNorm = normRatio * normRatio;
		}

		const float rawNdotL = sf4cDot3( N, L );
		const float ndotl = sf4cMax( rawNdotL, 0.0f );
		if ( li == 0u ) {
			primaryNdotL = ndotl;
		}

		if ( light.ambientScale > 0.0f ) {
			ambExtraR += light.radianceRgb[0] * light.ambientScale;
			ambExtraG += light.radianceRgb[1] * light.ambientScale;
			ambExtraB += light.radianceRgb[2] * light.ambientScale;
		}

		const float lightVis = 1.0f - sf4cClamp( light.shadowOcclusion, 0.0f, 1.0f );
		const float directVis = splatVis * lightVis;
		if ( directVis <= 0.0f || atten <= 0.0f ) {
			continue;
		}

		const float irrR = light.radianceRgb[0] * atten * directVis;
		const float irrG = light.radianceRgb[1] * atten * directVis;
		const float irrB = light.radianceRgb[2] * atten * directVis;

		if ( ndotl > 0.0f ) {
			const Sf4cF3 H = sf4cNormalize3( sf4cMakeF3( L.x + V.x, L.y + V.y, L.z + V.z ), N );
			const float ndoth = sf4cMax( sf4cDot3( N, H ), 0.0f );
			const float vdoth = sf4cMax( sf4cDot3( V, H ), 0.0f );

			const float om = 1.0f - vdoth;
			const float om2 = om * om;
			const float s5 = om2 * om2 * om;

			const float fR = f0R + ( 1.0f - f0R ) * s5;
			const float fG = f0G + ( 1.0f - f0G ) * s5;
			const float fB = f0B + ( 1.0f - f0B ) * s5;

			// Substrate GGX NDF & height-correlated Smith visibility.
			const float a2 = alphaSpec * alphaSpec;
			const float dDen = ndoth * ndoth * ( a2 - 1.0f ) + 1.0f;
			const float D = a2 / sf4cMax( kSf4cPi * dDen * dDen, 1.0e-7f );
			const float gV = sf4cSqrt( ndotv * ndotv * ( 1.0f - a2 ) + a2 );
			const float gL = sf4cSqrt( ndotl * ndotl * ( 1.0f - a2 ) + a2 );
			const float Vis = 0.5f / ( ndotl * gV + ndotv * gL + 1.0e-5f );
			const float dvSub = D * Vis * areaSpecNorm;

			// Wet-film crisp dielectric clearcoat (water IOR 1.333 -> F0 = 0.02037, alpha_c = 0.12).
			float coatSpec = 0.0f;
			float coatAtten = 1.0f;
			if ( wetCoat > 0.0f ) {
				const float fWater = 0.02037f + ( 1.0f - 0.02037f ) * s5;
				const float ac2 = 0.0144f; // 0.12^2
				const float dcDen = ndoth * ndoth * ( ac2 - 1.0f ) + 1.0f;
				const float Dc = ac2 / sf4cMax( kSf4cPi * dcDen * dcDen, 1.0e-7f );
				const float gcV = sf4cSqrt( ndotv * ndotv * ( 1.0f - ac2 ) + ac2 );
				const float gcL = sf4cSqrt( ndotl * ndotl * ( 1.0f - ac2 ) + ac2 );
				const float Vc = 0.5f / ( ndotl * gcV + ndotv * gcL + 1.0e-5f );
				coatSpec = wetCoat * Dc * Vc * fWater;
				coatAtten = 1.0f - wetCoat * fWater;
			}

			const float kdScale = ( 1.0f - effMetal ) * coatAtten * kSf4cInvPi * ndotl;
			diffAccumR += kdScale * ( 1.0f - fR ) * albR * irrR;
			diffAccumG += kdScale * ( 1.0f - fG ) * albG * irrG;
			diffAccumB += kdScale * ( 1.0f - fB ) * albB * irrB;

			specAccumR += ( coatAtten * dvSub * fR + coatSpec ) * ndotl * irrR;
			specAccumG += ( coatAtten * dvSub * fG + coatSpec ) * ndotl * irrG;
			specAccumB += ( coatAtten * dvSub * fB + coatSpec ) * ndotl * irrB;
		}

		// Wrap subsurface scattering for translucent organic / cloth splats.
		if ( sssW > 0.0f ) {
			const float wrapNdotL = sf4cMax( ( rawNdotL + 0.45f ) / 1.45f, 0.0f );
			const float sssTerm = sf4cMax( wrapNdotL - ndotl, 0.0f );
			if ( sssTerm > 0.0f ) {
				const float sssScale = sssW * ( 1.0f - effMetal ) * kSf4cInvPi * 0.40f * sssTerm;
				diffAccumR += sssScale * albR * irrR;
				diffAccumG += sssScale * albG * irrG;
				diffAccumB += sssScale * albB * irrB;
			}
		}
	}

	const float ambFactor = 1.0f - 0.5f * effMetal;
	const float ambR = ( u.ambientRgb[0] + ambExtraR ) * albR * ambFactor;
	const float ambG = ( u.ambientRgb[1] + ambExtraG ) * albG * ambFactor;
	const float ambB = ( u.ambientRgb[2] + ambExtraB ) * albB * ambFactor;
	const float resW = sf4cClamp( u.residualShWeight, 0.0f, 1.0f );

	out.diffuseRgb[0] = sf4cMax( diffAccumR, 0.0f );
	out.diffuseRgb[1] = sf4cMax( diffAccumG, 0.0f );
	out.diffuseRgb[2] = sf4cMax( diffAccumB, 0.0f );
	out.specularRgb[0] = sf4cMax( specAccumR, 0.0f );
	out.specularRgb[1] = sf4cMax( specAccumG, 0.0f );
	out.specularRgb[2] = sf4cMax( specAccumB, 0.0f );
	out.totalRgb[0] = sf4cMax( out.diffuseRgb[0] + out.specularRgb[0] + ambR + splat.residualSh0[0] * resW, 0.0f );
	out.totalRgb[1] = sf4cMax( out.diffuseRgb[1] + out.specularRgb[1] + ambG + splat.residualSh0[1] * resW, 0.0f );
	out.totalRgb[2] = sf4cMax( out.diffuseRgb[2] + out.specularRgb[2] + ambB + splat.residualSh0[2] * resW, 0.0f );
	out.effectiveRough = effRough;
	out.wetCoatFactor = wetCoat;
	out.ndotlPrimary = primaryNdotL;
	return out;
}

// ============================================================================
// Pillar 3: Exact Analytical Forward & Reverse-Mode Adjoint LookDev Model +
//           Deterministic GPU / CPU Bias-Corrected Adam Optimizer
// ============================================================================

ORRA_SF4C_INLINE void evalLookdevPixelForward( LookdevSwatchPixel px, LookdevMaterialParams mp,
											   ORRA_SF4C_THREAD float* outRgb ) ORRA_SF4C_NOEXCEPT {
	ORRA_SF4C_NO_FP_CONTRACT
	if ( px.weight <= 0.0f ) {
		outRgb[0] = 0.0f;
		outRgb[1] = 0.0f;
		outRgb[2] = 0.0f;
		return;
	}

	const float a0 = sf4cClamp( mp.p[0], 0.01f, 0.99f );
	const float a1 = sf4cClamp( mp.p[1], 0.01f, 0.99f );
	const float a2 = sf4cClamp( mp.p[2], 0.01f, 0.99f );
	const float r = sf4cClamp( mp.p[3], 0.06f, 0.98f );
	const float m = sf4cClamp( mp.p[4], 0.0f, 1.0f );
	const float c = sf4cClamp( mp.p[5], 0.0f, 1.0f );

	const Sf4cF3 N = sf4cNormalize3( sf4cMakeF3( px.normal[0], px.normal[1], px.normal[2] ),
									 sf4cMakeF3( 0.0f, 0.0f, 1.0f ) );
	const Sf4cF3 V = sf4cNormalize3( sf4cMakeF3( px.viewDir[0], px.viewDir[1], px.viewDir[2] ),
									 sf4cMakeF3( 0.0f, 0.0f, 1.0f ) );
	const Sf4cF3 L = sf4cNormalize3( sf4cMakeF3( px.lightDir[0], px.lightDir[1], px.lightDir[2] ),
									 sf4cMakeF3( 0.0f, 0.0f, 1.0f ) );

	const float nl = sf4cMax( sf4cDot3( N, L ), 0.0f );
	const float nv = sf4cMax( sf4cDot3( N, V ), 1.0e-4f );
	const Sf4cF3 H = sf4cNormalize3( sf4cMakeF3( L.x + V.x, L.y + V.y, L.z + V.z ), N );
	const float nh = sf4cMax( sf4cDot3( N, H ), 0.0f );
	const float vh = sf4cMax( sf4cDot3( V, H ), 0.0f );

	const float om = 1.0f - vh;
	const float om2 = om * om;
	const float s5 = om2 * om2 * om;
	const float Fc = 0.04f + 0.96f * s5;
	const float tc = 1.0f - c * Fc;

	float DV = 0.0f;
	float Sc = 0.0f;
	if ( nl > 0.0f ) {
		const float alpha = r * r;
		const float q = alpha * alpha;
		const float uDen = nh * nh * ( q - 1.0f ) + 1.0f;
		const float D = q / ( kSf4cPi * uDen * uDen );
		const float gv = sf4cSqrt( nv * nv * ( 1.0f - q ) + q );
		const float gl = sf4cSqrt( nl * nl * ( 1.0f - q ) + q );
		const float denV = nl * gv + nv * gl + 1.0e-5f;
		const float Vis = 0.5f / denV;
		DV = D * Vis;

		// Fixed crisp dielectric clearcoat lobe (alpha_c^2 = qc = 0.0020, ~10-15x sharper than mid-rough substrate).
		const float qc = 0.0020f;
		const float uc = nh * nh * ( qc - 1.0f ) + 1.0f;
		const float Dc = qc / ( kSf4cPi * uc * uc );
		const float gcv = sf4cSqrt( nv * nv * ( 1.0f - qc ) + qc );
		const float gcl = sf4cSqrt( nl * nl * ( 1.0f - qc ) + qc );
		const float Vc = 0.5f / ( nl * gcv + nv * gcl + 1.0e-5f );
		Sc = Dc * Vc * Fc;
	}

	const float aVec[3] = { a0, a1, a2 };
	for ( uint32_t k = 0u; k < 3u; ++k ) {
		const float f0 = 0.04f + m * ( aVec[k] - 0.04f );
		const float F = f0 * ( 1.0f - s5 ) + s5;
		const float diff = ( 1.0f - m ) * ( 1.0f - F ) * aVec[k] * kSf4cInvPi;
		const float spec = DV * F;
		const float sub = diff + spec;
		const float E = px.lightRgb[k] * nl;
		const float amb = tc * ( 1.0f - 0.5f * m ) * aVec[k] * px.ambientIrr;
		outRgb[k] = ( tc * sub + c * Sc ) * E + amb;
	}
}

// Computes exact per-pixel loss and reverse-mode analytical adjoint gradients:
//   outAccum8[0..2] = dL / d(albedo[0..2])
//   outAccum8[3]    = dL / d(roughness)
//   outAccum8[4]    = dL / d(metallic)
//   outAccum8[5]    = dL / d(coat)
//   outAccum8[6]    = weighted RGB MSE loss contribution
//   outAccum8[7]    = pixel weight
ORRA_SF4C_INLINE void evalLookdevPixelAdjoint( LookdevSwatchPixel px, LookdevMaterialParams mp,
											   ORRA_SF4C_THREAD float* outAccum8 ) ORRA_SF4C_NOEXCEPT {
	ORRA_SF4C_NO_FP_CONTRACT
	for ( uint32_t i = 0u; i < 8u; ++i ) {
		outAccum8[i] = 0.0f;
	}
	if ( px.weight <= 0.0f ) {
		return;
	}

	const float a0 = sf4cClamp( mp.p[0], 0.01f, 0.99f );
	const float a1 = sf4cClamp( mp.p[1], 0.01f, 0.99f );
	const float a2 = sf4cClamp( mp.p[2], 0.01f, 0.99f );
	const float r = sf4cClamp( mp.p[3], 0.06f, 0.98f );
	const float m = sf4cClamp( mp.p[4], 0.0f, 1.0f );
	const float c = sf4cClamp( mp.p[5], 0.0f, 1.0f );

	const Sf4cF3 N = sf4cNormalize3( sf4cMakeF3( px.normal[0], px.normal[1], px.normal[2] ),
									 sf4cMakeF3( 0.0f, 0.0f, 1.0f ) );
	const Sf4cF3 V = sf4cNormalize3( sf4cMakeF3( px.viewDir[0], px.viewDir[1], px.viewDir[2] ),
									 sf4cMakeF3( 0.0f, 0.0f, 1.0f ) );
	const Sf4cF3 L = sf4cNormalize3( sf4cMakeF3( px.lightDir[0], px.lightDir[1], px.lightDir[2] ),
									 sf4cMakeF3( 0.0f, 0.0f, 1.0f ) );

	const float nl = sf4cMax( sf4cDot3( N, L ), 0.0f );
	const float nv = sf4cMax( sf4cDot3( N, V ), 1.0e-4f );
	const Sf4cF3 H = sf4cNormalize3( sf4cMakeF3( L.x + V.x, L.y + V.y, L.z + V.z ), N );
	const float nh = sf4cMax( sf4cDot3( N, H ), 0.0f );
	const float vh = sf4cMax( sf4cDot3( V, H ), 0.0f );

	const float om = 1.0f - vh;
	const float om2 = om * om;
	const float s5 = om2 * om2 * om;
	const float oneMinusS5 = 1.0f - s5;
	const float Fc = 0.04f + 0.96f * s5;
	const float tc = 1.0f - c * Fc;

	float DV = 0.0f;
	float dDV_dr = 0.0f;
	float Sc = 0.0f;

	if ( nl > 0.0f ) {
		const float r2 = r * r;
		const float q = r2 * r2;
		const float dq_dr = 4.0f * r2 * r;
		const float nh2 = nh * nh;
		const float uDen = nh2 * ( q - 1.0f ) + 1.0f;
		const float invU = 1.0f / uDen;
		const float D = q * kSf4cInvPi * invU * invU;
		const float dD_dq = ( uDen - 2.0f * q * nh2 ) * kSf4cInvPi * invU * invU * invU;

		const float nv2 = nv * nv;
		const float nl2 = nl * nl;
		const float gv = sf4cSqrt( nv2 * ( 1.0f - q ) + q );
		const float gl = sf4cSqrt( nl2 * ( 1.0f - q ) + q );
		const float denV = nl * gv + nv * gl + 1.0e-5f;
		const float Vis = 0.5f / denV;

		const float dgv_dq = ( 1.0f - nv2 ) / ( 2.0f * gv );
		const float dgl_dq = ( 1.0f - nl2 ) / ( 2.0f * gl );
		const float dDenV_dq = nl * dgv_dq + nv * dgl_dq;
		const float dVis_dq = -( Vis / denV ) * dDenV_dq;

		DV = D * Vis;
		dDV_dr = ( dD_dq * Vis + D * dVis_dq ) * dq_dr;

		// Fixed crisp dielectric clearcoat lobe (alpha_c^2 = qc = 0.0020, ~10-15x sharper than mid-rough substrate).
		const float qc = 0.0020f;
		const float uc = nh2 * ( qc - 1.0f ) + 1.0f;
		const float Dc = qc / ( kSf4cPi * uc * uc );
		const float gcv = sf4cSqrt( nv2 * ( 1.0f - qc ) + qc );
		const float gcl = sf4cSqrt( nl2 * ( 1.0f - qc ) + qc );
		const float Vc = 0.5f / ( nl * gcv + nv * gcl + 1.0e-5f );
		Sc = Dc * Vc * Fc;
	}

	const float aVec[3] = { a0, a1, a2 };
	const float wThird = px.weight * ( 1.0f / 3.0f );
	const float adjScale = 2.0f * wThird;

	float lossPix = 0.0f;
	float gradA[3] = { 0.0f, 0.0f, 0.0f };
	float gradDV = 0.0f;
	float gradM = 0.0f;
	float gradC = 0.0f;

	for ( uint32_t k = 0u; k < 3u; ++k ) {
		const float ak = aVec[k];
		const float f0 = 0.04f + m * ( ak - 0.04f );
		const float F = f0 * oneMinusS5 + s5;
		const float diff = ( 1.0f - m ) * ( 1.0f - F ) * ak * kSf4cInvPi;
		const float spec = DV * F;
		const float sub = diff + spec;
		const float E = px.lightRgb[k] * nl;
		const float ambBase = ( 1.0f - 0.5f * m ) * ak * px.ambientIrr;
		const float pred = ( tc * sub + c * Sc ) * E + tc * ambBase;

		const float err = pred - px.targetRgb[k];
		lossPix += wThird * ( err * err );

		// Reverse-mode adjoint propagation from dL / d(pred) = adjScale * err.
		const float yBar = adjScale * err;
		const float tcBar = yBar * ( sub * E + ambBase );
		gradC += yBar * ( Sc * E ) - Fc * tcBar;

		// Ambient term derivatives w.r.t. a_k and m.
		gradA[k] += yBar * tc * ( 1.0f - 0.5f * m ) * px.ambientIrr;
		gradM += yBar * tc * ( -0.5f * ak * px.ambientIrr );

		// Substrate direct lighting derivatives.
		const float subBar = yBar * tc * E;
		gradDV += subBar * F;

		const float fBar = subBar * ( DV - ( 1.0f - m ) * ak * kSf4cInvPi );
		const float f0Bar = fBar * oneMinusS5;

		gradA[k] += subBar * ( ( 1.0f - m ) * ( 1.0f - F ) * kSf4cInvPi ) + f0Bar * m;
		gradM += subBar * ( -( 1.0f - F ) * ak * kSf4cInvPi ) + f0Bar * ( ak - 0.04f );
	}

	outAccum8[0] = gradA[0];
	outAccum8[1] = gradA[1];
	outAccum8[2] = gradA[2];
	outAccum8[3] = gradDV * dDV_dr;
	outAccum8[4] = gradM;
	outAccum8[5] = gradC;
	outAccum8[6] = lossPix;
	outAccum8[7] = px.weight;
}

// Applies deterministic bias-corrected Adam step directly on GPU or CPU DiffLookdevFitState.
ORRA_SF4C_INLINE void applyLookdevAdamStep( ORRA_SF4C_DEVICE DiffLookdevFitState* state,
											const ORRA_SF4C_THREAD float* totalGrad, float lossSum,
											float weightSum, DiffLookdevUniforms u ) ORRA_SF4C_NOEXCEPT {
	ORRA_SF4C_NO_FP_CONTRACT
	const float wSum = sf4cMax( weightSum, 1.0e-6f );
	const float invW = 1.0f / wSum;
	const float mse = lossSum * invW;

	state->currentMse = mse;
	if ( state->iteration == 0u && state->initialMse <= 0.0f ) {
		state->initialMse = mse;
	}
	for ( uint32_t k = 0u; k < kLookdevParamCount; ++k ) {
		state->grad[k] = totalGrad[k] * invW;
	}
	state->grad[6] = lossSum;
	state->grad[7] = weightSum;

	if ( u.applyAdamUpdate == 0u ) {
		if ( mse <= u.targetMse ) {
			state->converged = 1u;
		}
		return;
	}

	if ( state->converged != 0u || mse <= u.targetMse ) {
		state->converged = 1u;
		return;
	}

	const uint32_t nextIter = state->iteration + 1u;
	state->iteration = nextIter;

	// Short-horizon deterministic full-batch Adam moments (preserving Kingma & Ba beta1 / sqrt(beta2) < 1)
	// with O'Donoghue-Candes adaptive momentum restart on gradient sign reversals so coupled high-metal
	// albedo/metallic valleys adapt quickly after large early-iteration specular gradients.
	const float beta1 = sf4cClamp( state->adamBeta1, 0.0f, 0.70f );
	const float minStableBeta2 = beta1 * beta1 + 0.04f;
	const float beta2 = sf4cClamp( sf4cMin( state->adamBeta2, 0.62f ), minStableBeta2, 0.9999f );
	const float eps = sf4cMax( state->adamEps, 1.0e-10f );
	const float b1Pow = sf4cPow( beta1, static_cast<float>( nextIter ) );
	const float b2Pow = sf4cPow( beta2, static_cast<float>( nextIter ) );
	const float invBias1 = 1.0f / sf4cMax( 1.0f - b1Pow, 1.0e-6f );
	const float invBias2 = 1.0f / sf4cMax( 1.0f - b2Pow, 1.0e-6f );
	const float effLr =
		state->learningRate / ( 1.0f + sf4cMax( u.lrDecayPerIter, 0.0f ) * static_cast<float>( nextIter - 1u ) );

	const float loBounds[6] = { 0.01f, 0.01f, 0.01f, 0.06f, 0.0f, 0.0f };
	const float hiBounds[6] = { 0.99f, 0.99f, 0.99f, 0.98f, 1.0f, 1.0f };

	for ( uint32_t k = 0u; k < kLookdevParamCount; ++k ) {
		const float g = state->grad[k];
		const float oldM = state->adamM[k];
		const float oldV = state->adamV[k];
		const bool signFlip = ( g * oldM ) < -1.0e-12f;
		const float mPrev = signFlip ? 0.0f : oldM;
		const float vPrev = signFlip ? ( 0.5f * oldV ) : oldV;
		const float mNew = beta1 * mPrev + ( 1.0f - beta1 ) * g;
		const float vNew = beta2 * vPrev + ( 1.0f - beta2 ) * ( g * g );
		state->adamM[k] = mNew;
		state->adamV[k] = vNew;

		const float mHat = mNew * invBias1;
		const float vHat = vNew * invBias2;
		const float step = effLr * mHat / ( sf4cSqrt( sf4cMax( vHat, 0.0f ) ) + eps );
		const float updated = state->params[k] - step;
		state->params[k] = sf4cClamp( sf4cIsFinite( updated ) ? updated : state->params[k], loBounds[k], hiBounds[k] );
	}
}

} // namespace frontier
} // namespace shaders
} // namespace engine

#endif // ORRA_ENGINE_SHADERS_FRONTIER_SIMDGROUP_NEURAL_BRDF_AND_RELIGHTABLE_4DGS_H
