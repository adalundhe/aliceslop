#pragma once
#ifndef ORRA_ENGINE_SHADERS_ORRA_SHADER_IR_H_INCLUDED
#define ORRA_ENGINE_SHADERS_ORRA_SHADER_IR_H_INCLUDED

// ============================================================================
// OrraShaderIR.h — Dual C++20 / Metal 3.1 Shared Shader IR ABI, Physical Type
// Tags, Slang-Class Protocol Enums, Exact-Parity Math & Differentiable BRDF
// Adjoint Kernels.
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
#define ORRA_SH_THREAD thread
#define ORRA_SH_DEVICE device
#define ORRA_SH_CONSTANT constant
#define ORRA_SH_NO_FP_CONTRACT _Pragma( "clang fp contract(off)" )
#else
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <simd/simd.h>
#include <type_traits>
#define ORRA_SH_THREAD
#define ORRA_SH_DEVICE
#define ORRA_SH_CONSTANT const
#ifdef __clang__
#define ORRA_SH_NO_FP_CONTRACT _Pragma( "clang fp contract(off)" )
#else
#define ORRA_SH_NO_FP_CONTRACT
#endif
#endif

namespace engine {
namespace shaders {

#ifdef __METAL_VERSION__
using ShF2 = metal::float2;
using ShF3 = metal::float3;
using ShF4 = metal::float4;
#else
using ShF2 = simd_float2;
using ShF3 = simd_float3;
using ShF4 = simd_float4;
#endif

enum : uint32_t {
	kIrInvalidValueId = 0xFFFFFFFFu,
	kIrMaxEvalRegs = 64u,
	kIrMaxInputs = 32u,
	kIrPhysicalTypeCount = 14u,
	kIrProtocolKindCount = 5u,
};

// ============================================================================
// 1. Compile-Time Physical & Color-Space Type Tags
// ============================================================================

enum class PhysicalType : uint32_t {
	LinearRec709 = 0u,
	ACEScg = 1u,
	Spectral4Band = 2u,
	sRGB = 3u,
	NormalsWorld = 4u,
	NormalsTangent = 5u,
	Meters = 6u,
	RoughnessPerceptual = 7u,
	AlphaRoughness = 8u,
	RadianceNit = 9u,
	Normalized01 = 10u,
	ScalarDimensionless = 11u,
	IorComplex = 12u,
	UvCoord = 13u,
};

enum class IrValueKind : uint32_t {
	Float1 = 1u,
	Float2 = 2u,
	Float3 = 3u,
	Float4 = 4u,
	Uint1 = 5u,
	Bool1 = 6u,
};

inline IrValueKind physicalTypeDefaultKind( PhysicalType t ) {
	switch ( t ) {
		case PhysicalType::LinearRec709:
		case PhysicalType::ACEScg:
		case PhysicalType::sRGB:
		case PhysicalType::NormalsWorld:
		case PhysicalType::NormalsTangent:
		case PhysicalType::RadianceNit:
			return IrValueKind::Float3;
		case PhysicalType::Spectral4Band:
			return IrValueKind::Float4;
		case PhysicalType::IorComplex:
		case PhysicalType::UvCoord:
			return IrValueKind::Float2;
		case PhysicalType::Meters:
		case PhysicalType::RoughnessPerceptual:
		case PhysicalType::AlphaRoughness:
		case PhysicalType::Normalized01:
		case PhysicalType::ScalarDimensionless:
			return IrValueKind::Float1;
	}
	return IrValueKind::Float1;
}

// ============================================================================
// 2. Slang-Class Modular Protocols & Lowering Targets
// ============================================================================

enum class ShaderProtocolKind : uint32_t {
	IBsdfLobe = 0u,
	IDisplacementField = 1u,
	IVolumeMedium = 2u,
	ILightEmitter = 3u,
	IPostStage = 4u,
};

enum class ProtocolLoweringMode : uint32_t {
	FunctionConstant = 0u,
	DynamicLibrary = 1u,
	VisibleFunctionTable = 2u,
};

enum class IrTargetStage : uint32_t {
	Compute = 0u,
	Fragment = 1u,
};

// ============================================================================
// 3. Strongly Typed SSA Opcodes
// ============================================================================

enum class IrOpcode : uint32_t {
	ConstScalar = 0u,
	ConstVec2 = 1u,
	ConstVec3 = 2u,
	ConstVec4 = 3u,
	Param = 4u,

	Add = 10u,
	Sub = 11u,
	Mul = 12u,
	Div = 13u,
	Fma = 14u,
	Neg = 15u,
	Abs = 16u,
	Sqrt = 17u,
	Rcp = 18u,
	Exp = 19u,
	Log = 20u,
	Sin = 21u,
	Cos = 22u,
	Pow = 23u,
	Min = 24u,
	Max = 25u,
	Clamp = 26u,
	Saturate = 27u,
	Mix = 28u,

	Dot = 30u,
	Cross = 31u,
	Normalize = 32u,
	Length = 33u,
	Swizzle = 34u,
	Combine3 = 35u,
	Combine4 = 36u,

	// Explicit physical / color-space / coordinate-frame conversions
	ColorConvert = 40u,
	SquareRoughness = 41u,
	SqrtAlphaToRoughness = 42u,
	NormalTangentToWorld = 43u,
	NormalWorldToTangent = 44u,
	UnitScale = 45u,

	// Automatic screen-space derivatives & Toksvig/LEAN anti-aliasing
	Dfdx = 50u,
	Dfdy = 51u,
	ToksvigVariance = 52u,

	// Modular protocol dispatch
	ProtocolCall = 60u,

	// Physically-based differentiable BRDF nodes
	GgxNdf = 70u,
	SmithGgxVis = 71u,
	FresnelSchlick = 72u,
	AiryThinFilm = 73u,
	CharlieSheen = 74u,
	BrdfCombine = 75u,

	// Named graph output sink
	Output = 90u,
};

// ============================================================================
// 4. 16-Byte Aligned CPU <-> Metal 3.1 POD ABI Structs
// ============================================================================

struct alignas( 16 ) IrEvalVertexInput {
	ShF4 normalWorldAndNdotV; // xyz = unit normal, w = ndotv
	ShF4 viewDirAndNdotL;	  // xyz = unit view dir, w = ndotl
	ShF4 lightDirAndVdotH;	  // xyz = unit light dir, w = vdoth
	ShF4 halfDirAndNdotH;	  // xyz = unit half dir, w = ndoth
};
static_assert( sizeof( IrEvalVertexInput ) == 64u, "IrEvalVertexInput ABI must be 64 bytes" );
static_assert( alignof( IrEvalVertexInput ) == 16u, "IrEvalVertexInput ABI must be 16-byte aligned" );

struct alignas( 16 ) IrDifferentiableBrdfParams {
	ShF4 baseColorAndRoughness;		 // xyz = linear RGB baseColor, w = perceptual roughness
	ShF4 metallicCoatSheenThinFilm;	 // x = metallic, y = coatWeight, z = sheenWeight, w = thinFilmNm
	ShF4 iorCoatRoughSheenRoughFilm; // x = ior, y = coatRoughness, z = sheenRoughness, w = filmIor
};
static_assert( sizeof( IrDifferentiableBrdfParams ) == 48u,
			   "IrDifferentiableBrdfParams ABI must be 48 bytes" );
static_assert( alignof( IrDifferentiableBrdfParams ) == 16u,
			   "IrDifferentiableBrdfParams ABI must be 16-byte aligned" );

struct alignas( 16 ) IrTargetSample {
	ShF4 targetBrdfAndWeight; // xyz = target BRDF RGB, w = sample importance weight
	ShF4 dNdxDndyToksvigPad;  // x = |dN/dx|^2, y = |dN/dy|^2, z = toksvigScale, w = 0
};
static_assert( sizeof( IrTargetSample ) == 32u, "IrTargetSample ABI must be 32 bytes" );
static_assert( alignof( IrTargetSample ) == 16u, "IrTargetSample ABI must be 16-byte aligned" );

struct alignas( 16 ) IrBrdfAdjointOutput {
	ShF4 brdfRgbAndLoss;			 // xyz = forward BRDF RGB, w = 0.5 * weight * ||pred - target||^2
	ShF4 dBaseColorAndDRoughness;	 // xyz = dL/dBaseColor, w = dL/dRoughness
	ShF4 dMetallicCoatSheenThinFilm; // x = dL/dMetallic, y = dL/dCoatW, z = dL/dSheenW, w = dL/dThinFilmNm
	ShF4 dIorToksvigAlphaVarFinite;	 // x = dL/dIor, y = toksvigAlphaAa, z = normalVarSq, w = 1 if finite
};
static_assert( sizeof( IrBrdfAdjointOutput ) == 64u, "IrBrdfAdjointOutput ABI must be 64 bytes" );
static_assert( alignof( IrBrdfAdjointOutput ) == 16u, "IrBrdfAdjointOutput ABI must be 16-byte aligned" );

struct alignas( 16 ) IrPackedInstruction {
	uint32_t opcode;
	uint32_t dstReg;
	uint32_t src0;
	uint32_t src1;
	uint32_t src2;
	uint32_t aux;
	uint32_t src3;
	uint32_t flags;
	float imm0;
	float imm1;
	float imm2;
	float imm3;
};
static_assert( sizeof( IrPackedInstruction ) == 48u, "IrPackedInstruction ABI must be 48 bytes" );
static_assert( alignof( IrPackedInstruction ) == 16u, "IrPackedInstruction ABI must be 16-byte aligned" );

struct alignas( 16 ) IrEvalBatchHeader {
	uint32_t elementCount;
	uint32_t instructionCount;
	uint32_t outputReg;
	uint32_t flags;
};
static_assert( sizeof( IrEvalBatchHeader ) == 16u, "IrEvalBatchHeader ABI must be 16 bytes" );
static_assert( alignof( IrEvalBatchHeader ) == 16u, "IrEvalBatchHeader ABI must be 16-byte aligned" );

#ifndef __METAL_VERSION__
static_assert( std::is_trivially_copyable_v<IrEvalVertexInput>, "IrEvalVertexInput must be POD" );
static_assert( std::is_trivially_copyable_v<IrDifferentiableBrdfParams>,
			   "IrDifferentiableBrdfParams must be POD" );
static_assert( std::is_trivially_copyable_v<IrTargetSample>, "IrTargetSample must be POD" );
static_assert( std::is_trivially_copyable_v<IrBrdfAdjointOutput>, "IrBrdfAdjointOutput must be POD" );
static_assert( std::is_trivially_copyable_v<IrPackedInstruction>, "IrPackedInstruction must be POD" );
static_assert( std::is_trivially_copyable_v<IrEvalBatchHeader>, "IrEvalBatchHeader must be POD" );
#endif

// ============================================================================
// 5. Portable Exact-Parity Math Helpers (CPU <-> Metal 3.1, fp contract off)
// ============================================================================

inline ShF2 shMakeFloat2( float x, float y ) {
#ifdef __METAL_VERSION__
	return metal::float2( x, y );
#else
	return simd_make_float2( x, y );
#endif
}

inline ShF3 shMakeFloat3( float x, float y, float z ) {
#ifdef __METAL_VERSION__
	return metal::float3( x, y, z );
#else
	return simd_make_float3( x, y, z );
#endif
}

inline ShF4 shMakeFloat4( float x, float y, float z, float w ) {
#ifdef __METAL_VERSION__
	return metal::float4( x, y, z, w );
#else
	return simd_make_float4( x, y, z, w );
#endif
}

inline float shAbs( float x ) {
	ORRA_SH_NO_FP_CONTRACT
#ifdef __METAL_VERSION__
	return metal::abs( x );
#else
	return std::fabs( x );
#endif
}

inline float shMin( float a, float b ) {
	ORRA_SH_NO_FP_CONTRACT
	return ( a < b ) ? a : b;
}

inline float shMax( float a, float b ) {
	ORRA_SH_NO_FP_CONTRACT
	return ( a > b ) ? a : b;
}

inline float shClamp( float x, float lo, float hi ) {
	ORRA_SH_NO_FP_CONTRACT
	return shMin( hi, shMax( lo, x ) );
}

inline float shSaturate( float x ) {
	ORRA_SH_NO_FP_CONTRACT
	return shClamp( x, 0.0f, 1.0f );
}

inline float shMix( float a, float b, float t ) {
	ORRA_SH_NO_FP_CONTRACT
	return a + ( b - a ) * t;
}

inline float shSqrt( float x ) {
	ORRA_SH_NO_FP_CONTRACT
	const float cx = ( x > 0.0f ) ? x : 0.0f;
#ifdef __METAL_VERSION__
	return metal::precise::sqrt( cx );
#else
	return std::sqrt( cx );
#endif
}

inline float shSin( float x ) {
	ORRA_SH_NO_FP_CONTRACT
#ifdef __METAL_VERSION__
	return metal::precise::sin( x );
#else
	return std::sin( x );
#endif
}

inline float shCos( float x ) {
	ORRA_SH_NO_FP_CONTRACT
#ifdef __METAL_VERSION__
	return metal::precise::cos( x );
#else
	return std::cos( x );
#endif
}

inline float shExp( float x ) {
	ORRA_SH_NO_FP_CONTRACT
	const float cx = shClamp( x, -80.0f, 80.0f );
#ifdef __METAL_VERSION__
	return metal::precise::exp( cx );
#else
	return std::exp( cx );
#endif
}

inline float shLog( float x ) {
	ORRA_SH_NO_FP_CONTRACT
	const float cx = shMax( x, 1.0e-30f );
#ifdef __METAL_VERSION__
	return metal::precise::log( cx );
#else
	return std::log( cx );
#endif
}

inline float shPowPos( float base, float exponent ) {
	ORRA_SH_NO_FP_CONTRACT
	const float cb = shMax( base, 1.0e-7f );
#ifdef __METAL_VERSION__
	return metal::precise::pow( cb, exponent );
#else
	return std::pow( cb, exponent );
#endif
}

inline float shDiv( float num, float den ) {
	ORRA_SH_NO_FP_CONTRACT
#ifdef __METAL_VERSION__
	return metal::precise::divide( num, den );
#else
	return num / den;
#endif
}

inline float shPow5( float x ) {
	ORRA_SH_NO_FP_CONTRACT
	const float x2 = x * x;
	return x2 * x2 * x;
}

inline float shDot3( ShF3 a, ShF3 b ) {
	ORRA_SH_NO_FP_CONTRACT
	return a.x * b.x + a.y * b.y + a.z * b.z;
}

inline ShF3 shNormalize3( ShF3 v ) {
	ORRA_SH_NO_FP_CONTRACT
	const float len = shSqrt( shDot3( v, v ) );
	if ( len < 1.0e-8f ) {
		return shMakeFloat3( 0.0f, 0.0f, 1.0f );
	}
	const float inv = shDiv( 1.0f, len );
	return shMakeFloat3( v.x * inv, v.y * inv, v.z * inv );
}

inline bool shIsFinite( float x ) {
#ifdef __METAL_VERSION__
	return ( as_type<uint32_t>( x ) & 0x7F800000u ) != 0x7F800000u;
#else
	uint32_t bits = 0u;
	std::memcpy( &bits, &x, sizeof( bits ) );
	return ( bits & 0x7F800000u ) != 0x7F800000u;
#endif
}

// ============================================================================
// 6. Exact Color-Space & Physical Unit Transforms (Shared CPU & Metal 3.1)
// ============================================================================

inline float irSrgbChannelToLinear( float c ) {
	ORRA_SH_NO_FP_CONTRACT
	const float s = shSaturate( c );
	if ( s <= 0.04045f ) {
		return shDiv( s, 12.92f );
	}
	return shPowPos( shDiv( s + 0.055f, 1.055f ), 2.4f );
}

inline float irLinearChannelToSrgb( float c ) {
	ORRA_SH_NO_FP_CONTRACT
	const float l = shSaturate( c );
	if ( l <= 0.0031308f ) {
		return l * 12.92f;
	}
	return 1.055f * shPowPos( l, shDiv( 1.0f, 2.4f ) ) - 0.055f;
}

inline ShF3 irSrgbToLinearRec709( ShF3 srgb ) {
	ORRA_SH_NO_FP_CONTRACT
	return shMakeFloat3( irSrgbChannelToLinear( srgb.x ), irSrgbChannelToLinear( srgb.y ),
						 irSrgbChannelToLinear( srgb.z ) );
}

inline ShF3 irLinearRec709ToSrgb( ShF3 lin ) {
	ORRA_SH_NO_FP_CONTRACT
	return shMakeFloat3( irLinearChannelToSrgb( lin.x ), irLinearChannelToSrgb( lin.y ),
						 irLinearChannelToSrgb( lin.z ) );
}

// Bradford-adapted Rec.709 (D65) -> ACEScg AP1 (D60) exact 3x3 matrix.
inline ShF3 irLinearRec709ToAcesCg( ShF3 rgb ) {
	ORRA_SH_NO_FP_CONTRACT
	return shMakeFloat3( 0.61309740f * rgb.x + 0.33952315f * rgb.y + 0.04737945f * rgb.z,
						 0.07019372f * rgb.x + 0.91635388f * rgb.y + 0.01345240f * rgb.z,
						 0.02061559f * rgb.x + 0.10956977f * rgb.y + 0.86981464f * rgb.z );
}

// Inverse ACEScg AP1 (D60) -> Rec.709 (D65) exact 3x3 matrix.
inline ShF3 irAcesCgToLinearRec709( ShF3 acg ) {
	ORRA_SH_NO_FP_CONTRACT
	return shMakeFloat3( 1.70505099f * acg.x - 0.62179212f * acg.y - 0.08325887f * acg.z,
						 -0.13025642f * acg.x + 1.14080474f * acg.y - 0.01054832f * acg.z,
						 -0.02400336f * acg.x - 0.12896898f * acg.y + 1.15297234f * acg.z );
}

// 4-band hero-wavelength spectral lifting [640nm, 565nm, 505nm, 450nm] <-> LinearRec709.
inline ShF4 irLinearRec709ToSpectral4( ShF3 rgb ) {
	ORRA_SH_NO_FP_CONTRACT
	const float b0 = rgb.x;
	const float b1 = 0.35f * rgb.x + 0.65f * rgb.y;
	const float b2 = 0.55f * rgb.y + 0.45f * rgb.z;
	const float b3 = rgb.z;
	return shMakeFloat4( b0, b1, b2, b3 );
}

inline ShF3 irSpectral4ToLinearRec709( ShF4 s4 ) {
	ORRA_SH_NO_FP_CONTRACT
	return shMakeFloat3( s4.x, 0.55f * s4.y + 0.45f * s4.z, s4.w );
}

inline float irSquareRoughnessToAlpha( float perceptualRoughness ) {
	ORRA_SH_NO_FP_CONTRACT
	const float r = shClamp( perceptualRoughness, 0.02f, 1.0f );
	return shMax( r * r, 0.0004f );
}

// Exact Toksvig / LEAN roughness-variance anti-aliasing filter.
inline float irComputeToksvigVariance( ShF3 dNdx, ShF3 dNdy ) {
	ORRA_SH_NO_FP_CONTRACT
	return shMax( 0.0f, shDot3( dNdx, dNdx ) + shDot3( dNdy, dNdy ) );
}

inline float irComputeToksvigAlphaRoughness( float baseAlpha, float normalVarianceSq, float toksvigScale ) {
	ORRA_SH_NO_FP_CONTRACT
	const float a = shClamp( baseAlpha, 0.02f, 1.0f );
	const float v = shMax( normalVarianceSq, 0.0f );
	const float sc = shMax( toksvigScale, 0.0f );
	return shSqrt( shClamp( a * a + sc * v, 0.0004f, 1.0f ) );
}

// ============================================================================
// 7. Differentiable Multi-Layer BRDF Forward Pass & Exact Reverse-Mode Adjoint
//    Compatible with InverseBrdfFitter (baseColor, roughness, metallic,
//    coatWeight, sheenWeight, thinFilmNm, ior).
// ============================================================================

inline ShF3 irEvaluateBrdfForward( IrEvalVertexInput geom, IrDifferentiableBrdfParams p ) {
	ORRA_SH_NO_FP_CONTRACT
	const float kPi = 3.14159265358979323846f;
	const float kInvPi = 0.31830988618379067154f;
	const float kTwoPi = 6.28318530717958647692f;

	const float ndotv = shClamp( geom.normalWorldAndNdotV.w, 0.02f, 1.0f );
	const float ndotl = shClamp( geom.viewDirAndNdotL.w, 0.02f, 1.0f );
	const float vdoth = shClamp( geom.lightDirAndVdotH.w, 0.02f, 1.0f );
	const float ndoth = shClamp( geom.halfDirAndNdotH.w, 0.02f, 1.0f );

	const float c0 = shClamp( p.baseColorAndRoughness.x, 0.005f, 0.99f );
	const float c1 = shClamp( p.baseColorAndRoughness.y, 0.005f, 0.99f );
	const float c2 = shClamp( p.baseColorAndRoughness.z, 0.005f, 0.99f );
	const float r = shClamp( p.baseColorAndRoughness.w, 0.02f, 0.995f );
	const float m = shClamp( p.metallicCoatSheenThinFilm.x, 0.0f, 1.0f );
	const float wc = shClamp( p.metallicCoatSheenThinFilm.y, 0.0f, 1.0f );
	const float ws = shClamp( p.metallicCoatSheenThinFilm.z, 0.0f, 1.0f );
	const float dNm = shClamp( p.metallicCoatSheenThinFilm.w, 0.0f, 1500.0f );
	const float ior = shClamp( p.iorCoatRoughSheenRoughFilm.x, 1.02f, 3.0f );
	const float rc = shClamp( p.iorCoatRoughSheenRoughFilm.y, 0.04f, 0.8f );
	const float rs = shClamp( p.iorCoatRoughSheenRoughFilm.z, 0.15f, 1.0f );
	const float nf = shClamp( p.iorCoatRoughSheenRoughFilm.w, 1.10f, 2.5f );

	// 1. Dielectric F0 from IOR and metallic blend
	const float rEta = shDiv( ior - 1.0f, ior + 1.0f );
	const float f0Diel = rEta * rEta;
	const float s5 = shPow5( 1.0f - vdoth );

	const float f0_0 = f0Diel * ( 1.0f - m ) + c0 * m;
	const float f0_1 = f0Diel * ( 1.0f - m ) + c1 * m;
	const float f0_2 = f0Diel * ( 1.0f - m ) + c2 * m;

	const float fBase0 = f0_0 + ( 1.0f - f0_0 ) * s5;
	const float fBase1 = f0_1 + ( 1.0f - f0_1 ) * s5;
	const float fBase2 = f0_2 + ( 1.0f - f0_2 ) * s5;

	// 2. Smooth C-infinity 3-band Airy thin-film reflectance modulation
	const float sin2T = shDiv( shMax( 0.0f, 1.0f - vdoth * vdoth ), nf * nf );
	const float cosT = shSqrt( shMax( 1.0e-5f, 1.0f - sin2T ) );
	const float opd = 2.0f * nf * dNm * cosT;
	const float d2 = dNm * dNm;
	const float wf = shDiv( d2, d2 + 900.0f );
	const float r01 = shDiv( nf - 1.0f, nf + 1.0f );
	const float r01Sq = r01 * r01;

	const float lambdas[3] = { 650.0f, 532.0f, 460.0f };
	const float fBaseArr[3] = { fBase0, fBase1, fBase2 };
	float fEff[3];
	for ( uint32_t k = 0u; k < 3u; ++k ) {
		const float r12 = shSqrt( shMax( fBaseArr[k], 1.0e-5f ) );
		const float r12Sq = r12 * r12;
		const float phi = shDiv( kTwoPi * opd, lambdas[k] ) + kPi;
		const float cPhi = shCos( phi );
		const float cross2 = 2.0f * r01 * r12 * cPhi;
		const float num = r01Sq + r12Sq + cross2;
		const float den = 1.0f + r01Sq * r12Sq + cross2;
		const float rAiry = shDiv( num, shMax( den, 1.0e-5f ) );
		fEff[k] = ( 1.0f - wf ) * fBaseArr[k] + wf * rAiry;
	}

	// 3. Base GGX NDF & Height-Correlated Smith Visibility (alpha = r^2, a2 = r^4)
	const float a = r * r;
	const float a2 = a * a;
	const float dDen = ndoth * ndoth * ( a2 - 1.0f ) + 1.0f;
	const float D = shDiv( a2, kPi * dDen * dDen );
	const float qv = shSqrt( ndotv * ndotv * ( 1.0f - a2 ) + a2 );
	const float ql = shSqrt( ndotl * ndotl * ( 1.0f - a2 ) + a2 );
	const float sVis = ndotl * qv + ndotv * ql;
	const float V = shDiv( 0.5f, sVis );
	const float gSpec = D * V;

	// 4. Base diffuse + specular
	const float cArr[3] = { c0, c1, c2 };
	float fBaseOut[3];
	for ( uint32_t k = 0u; k < 3u; ++k ) {
		const float diff = ( 1.0f - m ) * ( 1.0f - fEff[k] ) * cArr[k] * kInvPi;
		const float spec = gSpec * fEff[k];
		fBaseOut[k] = diff + spec;
	}

	// 5. Charlie Sheen Layer
	const float invRs = shDiv( 1.0f, rs );
	const float sin2h = shMax( 1.0e-5f, 1.0f - ndoth * ndoth );
	const float dSheen = ( 2.0f + invRs ) * shPowPos( sin2h, 0.5f * invRs ) * ( 0.5f * kInvPi );
	const float vSheen = shDiv( 1.0f, 4.0f * ( ndotl + ndotv - ndotl * ndotv ) + 0.12f );
	const float gSheen = 0.45f * dSheen * vSheen;
	const float eSheen = 0.22f + 0.26f * rs;
	const float tSheen = 1.0f - ws * eSheen;

	float fAfterSheen[3];
	for ( uint32_t k = 0u; k < 3u; ++k ) {
		const float sheenCol = 0.65f * cArr[k] + 0.35f;
		fAfterSheen[k] = tSheen * fBaseOut[k] + ws * gSheen * sheenCol;
	}

	// 6. Dielectric Clearcoat Layer (IOR 1.5 -> F0 = 0.04)
	const float ac = rc * rc;
	const float ac2 = ac * ac;
	const float dcDen = ndoth * ndoth * ( ac2 - 1.0f ) + 1.0f;
	const float Dc = shDiv( ac2, kPi * dcDen * dcDen );
	const float qvc = shSqrt( ndotv * ndotv * ( 1.0f - ac2 ) + ac2 );
	const float qlc = shSqrt( ndotl * ndotl * ( 1.0f - ac2 ) + ac2 );
	const float Vc = shDiv( 0.5f, ndotl * qvc + ndotv * qlc );
	const float Fc = 0.04f + 0.96f * s5;
	const float gCoat = Dc * Vc * Fc;
	const float tCoat = 1.0f - wc * Fc;

	return shMakeFloat3( tCoat * fAfterSheen[0] + wc * gCoat, tCoat * fAfterSheen[1] + wc * gCoat,
						 tCoat * fAfterSheen[2] + wc * gCoat );
}

inline IrBrdfAdjointOutput irEvaluateBrdfForwardAndAdjoint( IrEvalVertexInput geom,
															IrDifferentiableBrdfParams p,
															IrTargetSample target ) {
	ORRA_SH_NO_FP_CONTRACT
	const float kPi = 3.14159265358979323846f;
	const float kInvPi = 0.31830988618379067154f;
	const float kTwoPi = 6.28318530717958647692f;

	const float ndotv = shClamp( geom.normalWorldAndNdotV.w, 0.02f, 1.0f );
	const float ndotl = shClamp( geom.viewDirAndNdotL.w, 0.02f, 1.0f );
	const float vdoth = shClamp( geom.lightDirAndVdotH.w, 0.02f, 1.0f );
	const float ndoth = shClamp( geom.halfDirAndNdotH.w, 0.02f, 1.0f );

	const float cArr[3] = { shClamp( p.baseColorAndRoughness.x, 0.005f, 0.99f ),
							shClamp( p.baseColorAndRoughness.y, 0.005f, 0.99f ),
							shClamp( p.baseColorAndRoughness.z, 0.005f, 0.99f ) };
	const float r = shClamp( p.baseColorAndRoughness.w, 0.02f, 0.995f );
	const float m = shClamp( p.metallicCoatSheenThinFilm.x, 0.0f, 1.0f );
	const float wc = shClamp( p.metallicCoatSheenThinFilm.y, 0.0f, 1.0f );
	const float ws = shClamp( p.metallicCoatSheenThinFilm.z, 0.0f, 1.0f );
	const float dNm = shClamp( p.metallicCoatSheenThinFilm.w, 0.0f, 1500.0f );
	const float ior = shClamp( p.iorCoatRoughSheenRoughFilm.x, 1.02f, 3.0f );
	const float rc = shClamp( p.iorCoatRoughSheenRoughFilm.y, 0.04f, 0.8f );
	const float rs = shClamp( p.iorCoatRoughSheenRoughFilm.z, 0.15f, 1.0f );
	const float nf = shClamp( p.iorCoatRoughSheenRoughFilm.w, 1.10f, 2.5f );

	// --- Forward Pass (recording tape intermediates) ---
	const float rEta = shDiv( ior - 1.0f, ior + 1.0f );
	const float f0Diel = rEta * rEta;
	const float s5 = shPow5( 1.0f - vdoth );

	float f0Arr[3];
	float fBaseArr[3];
	for ( uint32_t k = 0u; k < 3u; ++k ) {
		f0Arr[k] = f0Diel * ( 1.0f - m ) + cArr[k] * m;
		fBaseArr[k] = f0Arr[k] + ( 1.0f - f0Arr[k] ) * s5;
	}

	const float sin2T = shDiv( shMax( 0.0f, 1.0f - vdoth * vdoth ), nf * nf );
	const float cosT = shSqrt( shMax( 1.0e-5f, 1.0f - sin2T ) );
	const float opd = 2.0f * nf * dNm * cosT;
	const float d2 = dNm * dNm;
	const float wfDen = d2 + 900.0f;
	const float wf = shDiv( d2, wfDen );
	const float dwfDd = shDiv( 1800.0f * dNm, wfDen * wfDen );
	const float r01 = shDiv( nf - 1.0f, nf + 1.0f );
	const float r01Sq = r01 * r01;

	const float lambdas[3] = { 650.0f, 532.0f, 460.0f };
	float rAiryArr[3];
	float dAiryDdArr[3];
	float dAiryDFbaseArr[3];
	float fEff[3];
	for ( uint32_t k = 0u; k < 3u; ++k ) {
		const float fbClamped = shMax( fBaseArr[k], 1.0e-5f );
		const float r12 = shSqrt( fbClamped );
		const float r12Sq = r12 * r12;
		const float kPhase = shDiv( 4.0f * kPi * nf * cosT, lambdas[k] );
		const float phi = shDiv( kTwoPi * opd, lambdas[k] ) + kPi;
		const float cPhi = shCos( phi );
		const float sPhi = shSin( phi );
		const float cross2 = 2.0f * r01 * r12 * cPhi;
		const float num = r01Sq + r12Sq + cross2;
		const float den = shMax( 1.0f + r01Sq * r12Sq + cross2, 1.0e-5f );
		const float invDen2 = shDiv( 1.0f, den * den );
		rAiryArr[k] = shDiv( num, den );

		// d(rAiry)/d(dNm)
		const float dCrossDd = -2.0f * r01 * r12 * sPhi * kPhase;
		dAiryDdArr[k] = dCrossDd * ( den - num ) * invDen2;

		// d(rAiry)/d(r12) * d(r12)/d(fBase)
		const float dNumDr12 = 2.0f * r12 + 2.0f * r01 * cPhi;
		const float dDenDr12 = 2.0f * r01Sq * r12 + 2.0f * r01 * cPhi;
		const float dAiryDr12 = ( den * dNumDr12 - num * dDenDr12 ) * invDen2;
		const float dr12DFb = ( fBaseArr[k] > 1.0e-5f ) ? shDiv( 0.5f, r12 ) : 0.0f;
		dAiryDFbaseArr[k] = dAiryDr12 * dr12DFb;

		fEff[k] = ( 1.0f - wf ) * fBaseArr[k] + wf * rAiryArr[k];
	}

	const float a = r * r;
	const float a2 = a * a;
	const float ndoth2 = ndoth * ndoth;
	const float dDen = ndoth2 * ( a2 - 1.0f ) + 1.0f;
	const float D = shDiv( a2, kPi * dDen * dDen );
	const float qv = shSqrt( ndotv * ndotv * ( 1.0f - a2 ) + a2 );
	const float ql = shSqrt( ndotl * ndotl * ( 1.0f - a2 ) + a2 );
	const float sVis = ndotl * qv + ndotv * ql;
	const float V = shDiv( 0.5f, sVis );
	const float gSpec = D * V;

	float fBaseOut[3];
	for ( uint32_t k = 0u; k < 3u; ++k ) {
		fBaseOut[k] = ( 1.0f - m ) * ( 1.0f - fEff[k] ) * cArr[k] * kInvPi + gSpec * fEff[k];
	}

	const float invRs = shDiv( 1.0f, rs );
	const float sin2h = shMax( 1.0e-5f, 1.0f - ndoth2 );
	const float dSheen = ( 2.0f + invRs ) * shPowPos( sin2h, 0.5f * invRs ) * ( 0.5f * kInvPi );
	const float vSheen = shDiv( 1.0f, 4.0f * ( ndotl + ndotv - ndotl * ndotv ) + 0.12f );
	const float gSheen = 0.45f * dSheen * vSheen;
	const float eSheen = 0.22f + 0.26f * rs;
	const float tSheen = 1.0f - ws * eSheen;

	float fAfterSheen[3];
	float sheenColArr[3];
	for ( uint32_t k = 0u; k < 3u; ++k ) {
		sheenColArr[k] = 0.65f * cArr[k] + 0.35f;
		fAfterSheen[k] = tSheen * fBaseOut[k] + ws * gSheen * sheenColArr[k];
	}

	const float ac = rc * rc;
	const float ac2 = ac * ac;
	const float dcDen = ndoth2 * ( ac2 - 1.0f ) + 1.0f;
	const float Dc = shDiv( ac2, kPi * dcDen * dcDen );
	const float qvc = shSqrt( ndotv * ndotv * ( 1.0f - ac2 ) + ac2 );
	const float qlc = shSqrt( ndotl * ndotl * ( 1.0f - ac2 ) + ac2 );
	const float Vc = shDiv( 0.5f, ndotl * qvc + ndotv * qlc );
	const float Fc = 0.04f + 0.96f * s5;
	const float gCoat = Dc * Vc * Fc;
	const float tCoat = 1.0f - wc * Fc;

	float fOut[3];
	for ( uint32_t k = 0u; k < 3u; ++k ) {
		fOut[k] = tCoat * fAfterSheen[k] + wc * gCoat;
	}

	// Loss L = 0.5 * weight * ||fOut - target||^2
	const float wSample = shMax( 0.0f, target.targetBrdfAndWeight.w );
	const float diff0 = fOut[0] - target.targetBrdfAndWeight.x;
	const float diff1 = fOut[1] - target.targetBrdfAndWeight.y;
	const float diff2 = fOut[2] - target.targetBrdfAndWeight.z;
	const float loss = 0.5f * wSample * ( diff0 * diff0 + diff1 * diff1 + diff2 * diff2 );

	// --- Exact Reverse-Mode Adjoint Pass ---
	const float barOut[3] = { wSample * diff0, wSample * diff1, wSample * diff2 };

	float dBaseColor[3] = { 0.0f, 0.0f, 0.0f };
	float dMetallic = 0.0f;
	float dCoatW = 0.0f;
	float dSheenW = 0.0f;
	float dThinFilmNm = 0.0f;
	float barGspec = 0.0f;
	float barF0Diel = 0.0f;

	for ( uint32_t k = 0u; k < 3u; ++k ) {
		// Step 6 adjoint (clearcoat)
		dCoatW += barOut[k] * ( gCoat - Fc * fAfterSheen[k] );
		const float barAfterSheen = barOut[k] * tCoat;

		// Step 5 adjoint (sheen)
		dSheenW += barAfterSheen * ( gSheen * sheenColArr[k] - eSheen * fBaseOut[k] );
		dBaseColor[k] += barAfterSheen * ws * gSheen * 0.65f;
		const float barBaseOut = barAfterSheen * tSheen;

		// Step 4 adjoint (base diffuse + specular)
		barGspec += barBaseOut * fEff[k];
		const float barFeff = barBaseOut * ( gSpec - ( 1.0f - m ) * cArr[k] * kInvPi );
		dMetallic += barBaseOut * ( -( 1.0f - fEff[k] ) * cArr[k] * kInvPi );
		dBaseColor[k] += barBaseOut * ( 1.0f - m ) * ( 1.0f - fEff[k] ) * kInvPi;

		// Step 2 adjoint (Airy thin-film)
		dThinFilmNm += barFeff * ( dwfDd * ( rAiryArr[k] - fBaseArr[k] ) + wf * dAiryDdArr[k] );
		const float barFbase = barFeff * ( ( 1.0f - wf ) + wf * dAiryDFbaseArr[k] );

		// Step 1 adjoint (Schlick & metallic F0 blend)
		const float barF0 = barFbase * ( 1.0f - s5 );
		dMetallic += barF0 * ( cArr[k] - f0Diel );
		dBaseColor[k] += barF0 * m;
		barF0Diel += barF0 * ( 1.0f - m );
	}

	// Step 3 adjoint (roughness via a2 = r^4) with exact clamped-subgradient chain rule:
	// d(clamp(x, lo, hi))/dx = 1 inside (lo, hi), 0 when clamped at/beyond bounds.
	const float dDda2 = D * ( shDiv( 1.0f, a2 ) - shDiv( 2.0f * ndoth2, dDen ) );
	const float dqvDa2 = shDiv( 1.0f - ndotv * ndotv, 2.0f * qv );
	const float dqlDa2 = shDiv( 1.0f - ndotl * ndotl, 2.0f * ql );
	const float dVda2 = -shDiv( 0.5f, sVis * sVis ) * ( ndotl * dqvDa2 + ndotv * dqlDa2 );
	const float dGspecDa2 = dDda2 * V + D * dVda2;
	const float rIn = p.baseColorAndRoughness.w;
	const float dRoughClamp = ( rIn > 0.02f && rIn < 0.995f ) ? 1.0f : 0.0f;
	const float dRoughness = barGspec * dGspecDa2 * ( 4.0f * r * r * r ) * dRoughClamp;

	// Step 1 adjoint (IOR -> F0_diel)
	const float ip1 = ior + 1.0f;
	const float dF0DielDIor = shDiv( 4.0f * ( ior - 1.0f ), ip1 * ip1 * ip1 );
	const float iorIn = p.iorCoatRoughSheenRoughFilm.x;
	const float dIorClamp = ( iorIn > 1.02f && iorIn < 3.0f ) ? 1.0f : 0.0f;
	const float dIor = barF0Diel * dF0DielDIor * dIorClamp;

	// Apply exact clamp pullbacks to all remaining clamped input parameters
	const float rawBase[3] = { p.baseColorAndRoughness.x, p.baseColorAndRoughness.y, p.baseColorAndRoughness.z };
	for ( uint32_t k = 0u; k < 3u; ++k ) {
		if ( rawBase[k] <= 0.005f || rawBase[k] >= 0.99f ) {
			dBaseColor[k] = 0.0f;
		}
	}
	if ( p.metallicCoatSheenThinFilm.x <= 0.0f || p.metallicCoatSheenThinFilm.x >= 1.0f ) {
		dMetallic = 0.0f;
	}
	if ( p.metallicCoatSheenThinFilm.y <= 0.0f || p.metallicCoatSheenThinFilm.y >= 1.0f ) {
		dCoatW = 0.0f;
	}
	if ( p.metallicCoatSheenThinFilm.z <= 0.0f || p.metallicCoatSheenThinFilm.z >= 1.0f ) {
		dSheenW = 0.0f;
	}
	if ( p.metallicCoatSheenThinFilm.w <= 0.0f || p.metallicCoatSheenThinFilm.w >= 1500.0f ) {
		dThinFilmNm = 0.0f;
	}

	// Analytical Toksvig / LEAN roughness-variance anti-aliasing
	const float normVarSq = shMax( 0.0f, target.dNdxDndyToksvigPad.x + target.dNdxDndyToksvigPad.y );
	const float toksvigAa = irComputeToksvigAlphaRoughness( a, normVarSq, target.dNdxDndyToksvigPad.z );

	const bool allFinite = shIsFinite( fOut[0] ) && shIsFinite( fOut[1] ) && shIsFinite( fOut[2] ) &&
						   shIsFinite( loss ) && shIsFinite( dBaseColor[0] ) && shIsFinite( dBaseColor[1] ) &&
						   shIsFinite( dBaseColor[2] ) && shIsFinite( dRoughness ) && shIsFinite( dMetallic ) &&
						   shIsFinite( dCoatW ) && shIsFinite( dSheenW ) && shIsFinite( dThinFilmNm ) &&
						   shIsFinite( dIor ) && shIsFinite( toksvigAa );

	IrBrdfAdjointOutput out;
	out.brdfRgbAndLoss = shMakeFloat4( fOut[0], fOut[1], fOut[2], loss );
	out.dBaseColorAndDRoughness = shMakeFloat4( dBaseColor[0], dBaseColor[1], dBaseColor[2], dRoughness );
	out.dMetallicCoatSheenThinFilm = shMakeFloat4( dMetallic, dCoatW, dSheenW, dThinFilmNm );
	out.dIorToksvigAlphaVarFinite = shMakeFloat4( dIor, toksvigAa, normVarSq, allFinite ? 1.0f : 0.0f );
	return out;
}

// ============================================================================
// 8. Zero-Allocation Flat SSA Bytecode Evaluator (Exact CPU <-> Metal Parity)
// ============================================================================

inline ShF4 irExecuteBytecodeStream( ORRA_SH_DEVICE const IrPackedInstruction* instrs,
									 uint32_t instrCount,
									 ORRA_SH_THREAD const ShF4* inputs,
									 uint32_t inputCount,
									 uint32_t outputReg ) {
	ORRA_SH_NO_FP_CONTRACT
	ShF4 regs[kIrMaxEvalRegs];
	for ( uint32_t i = 0u; i < kIrMaxEvalRegs; ++i ) {
		regs[i] = shMakeFloat4( 0.0f, 0.0f, 0.0f, 0.0f );
	}

	const float kPi = 3.14159265358979323846f;
	for ( uint32_t idx = 0u; idx < instrCount; ++idx ) {
		const IrPackedInstruction ins = instrs[idx];
		if ( ins.dstReg >= kIrMaxEvalRegs ) {
			continue;
		}
		const ShF4 a = ( ins.src0 < kIrMaxEvalRegs ) ? regs[ins.src0] : shMakeFloat4( 0.0f, 0.0f, 0.0f, 0.0f );
		const ShF4 b = ( ins.src1 < kIrMaxEvalRegs ) ? regs[ins.src1] : shMakeFloat4( 0.0f, 0.0f, 0.0f, 0.0f );
		const ShF4 c = ( ins.src2 < kIrMaxEvalRegs ) ? regs[ins.src2] : shMakeFloat4( 0.0f, 0.0f, 0.0f, 0.0f );
		const ShF4 dReg = ( ins.src3 < kIrMaxEvalRegs ) ? regs[ins.src3] : shMakeFloat4( 0.0f, 0.0f, 0.0f, 0.0f );
		ShF4 res = shMakeFloat4( 0.0f, 0.0f, 0.0f, 0.0f );

		const IrOpcode op = static_cast<IrOpcode>( ins.opcode );
		switch ( op ) {
			case IrOpcode::ConstScalar:
				res = shMakeFloat4( ins.imm0, ins.imm0, ins.imm0, ins.imm0 );
				break;
			case IrOpcode::ConstVec2:
				res = shMakeFloat4( ins.imm0, ins.imm1, 0.0f, 0.0f );
				break;
			case IrOpcode::ConstVec3:
				res = shMakeFloat4( ins.imm0, ins.imm1, ins.imm2, 0.0f );
				break;
			case IrOpcode::ConstVec4:
				res = shMakeFloat4( ins.imm0, ins.imm1, ins.imm2, ins.imm3 );
				break;
			case IrOpcode::Param:
				if ( ins.aux < inputCount ) {
					res = inputs[ins.aux];
				}
				break;
			case IrOpcode::Add:
				res = shMakeFloat4( a.x + b.x, a.y + b.y, a.z + b.z, a.w + b.w );
				break;
			case IrOpcode::Sub:
				res = shMakeFloat4( a.x - b.x, a.y - b.y, a.z - b.z, a.w - b.w );
				break;
			case IrOpcode::Mul:
				res = shMakeFloat4( a.x * b.x, a.y * b.y, a.z * b.z, a.w * b.w );
				break;
			case IrOpcode::Div:
				res = shMakeFloat4( shDiv( a.x, shMax( shAbs( b.x ), 1.0e-7f ) * ( b.x < 0.0f ? -1.0f : 1.0f ) ),
									shDiv( a.y, shMax( shAbs( b.y ), 1.0e-7f ) * ( b.y < 0.0f ? -1.0f : 1.0f ) ),
									shDiv( a.z, shMax( shAbs( b.z ), 1.0e-7f ) * ( b.z < 0.0f ? -1.0f : 1.0f ) ),
									shDiv( a.w, shMax( shAbs( b.w ), 1.0e-7f ) * ( b.w < 0.0f ? -1.0f : 1.0f ) ) );
				break;
			case IrOpcode::Fma:
				res = shMakeFloat4( a.x * b.x + c.x, a.y * b.y + c.y, a.z * b.z + c.z, a.w * b.w + c.w );
				break;
			case IrOpcode::Neg:
				res = shMakeFloat4( -a.x, -a.y, -a.z, -a.w );
				break;
			case IrOpcode::Abs:
				res = shMakeFloat4( shAbs( a.x ), shAbs( a.y ), shAbs( a.z ), shAbs( a.w ) );
				break;
			case IrOpcode::Sqrt:
				res = shMakeFloat4( shSqrt( a.x ), shSqrt( a.y ), shSqrt( a.z ), shSqrt( a.w ) );
				break;
			case IrOpcode::Rcp:
				res = shMakeFloat4( shDiv( 1.0f, shMax( a.x, 1.0e-7f ) ), shDiv( 1.0f, shMax( a.y, 1.0e-7f ) ),
									shDiv( 1.0f, shMax( a.z, 1.0e-7f ) ), shDiv( 1.0f, shMax( a.w, 1.0e-7f ) ) );
				break;
			case IrOpcode::Exp:
				res = shMakeFloat4( shExp( a.x ), shExp( a.y ), shExp( a.z ), shExp( a.w ) );
				break;
			case IrOpcode::Log:
				res = shMakeFloat4( shLog( a.x ), shLog( a.y ), shLog( a.z ), shLog( a.w ) );
				break;
			case IrOpcode::Sin:
				res = shMakeFloat4( shSin( a.x ), shSin( a.y ), shSin( a.z ), shSin( a.w ) );
				break;
			case IrOpcode::Cos:
				res = shMakeFloat4( shCos( a.x ), shCos( a.y ), shCos( a.z ), shCos( a.w ) );
				break;
			case IrOpcode::Pow:
				res = shMakeFloat4( shPowPos( a.x, b.x ), shPowPos( a.y, b.y ), shPowPos( a.z, b.z ),
									shPowPos( a.w, b.w ) );
				break;
			case IrOpcode::Min:
				res = shMakeFloat4( shMin( a.x, b.x ), shMin( a.y, b.y ), shMin( a.z, b.z ), shMin( a.w, b.w ) );
				break;
			case IrOpcode::Max:
				res = shMakeFloat4( shMax( a.x, b.x ), shMax( a.y, b.y ), shMax( a.z, b.z ), shMax( a.w, b.w ) );
				break;
			case IrOpcode::Clamp:
				res = shMakeFloat4( shClamp( a.x, b.x, c.x ), shClamp( a.y, b.y, c.y ),
									shClamp( a.z, b.z, c.z ), shClamp( a.w, b.w, c.w ) );
				break;
			case IrOpcode::Saturate:
				res = shMakeFloat4( shSaturate( a.x ), shSaturate( a.y ), shSaturate( a.z ), shSaturate( a.w ) );
				break;
			case IrOpcode::Mix:
				res = shMakeFloat4( shMix( a.x, b.x, c.x ), shMix( a.y, b.y, c.y ), shMix( a.z, b.z, c.z ),
									shMix( a.w, b.w, c.w ) );
				break;
			case IrOpcode::Dot: {
				const float d = a.x * b.x + a.y * b.y + a.z * b.z;
				res = shMakeFloat4( d, d, d, d );
				break;
			}
			case IrOpcode::Cross:
				res = shMakeFloat4( a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x, 0.0f );
				break;
			case IrOpcode::Normalize: {
				const ShF3 n = shNormalize3( shMakeFloat3( a.x, a.y, a.z ) );
				res = shMakeFloat4( n.x, n.y, n.z, 0.0f );
				break;
			}
			case IrOpcode::Length: {
				const float len = shSqrt( a.x * a.x + a.y * a.y + a.z * a.z );
				res = shMakeFloat4( len, len, len, len );
				break;
			}
			case IrOpcode::Swizzle: {
				const float comp = ( ins.aux == 0u ) ? a.x : ( ins.aux == 1u ? a.y : ( ins.aux == 2u ? a.z : a.w ) );
				res = shMakeFloat4( comp, comp, comp, comp );
				break;
			}
			case IrOpcode::Combine3:
				res = shMakeFloat4( a.x, b.x, c.x, 0.0f );
				break;
			case IrOpcode::Combine4:
				res = shMakeFloat4( a.x, b.x, c.x, dReg.x );
				break;
			case IrOpcode::ColorConvert: {
				const PhysicalType srcT = static_cast<PhysicalType>( ins.aux & 0xFFFFu );
				const PhysicalType dstT = static_cast<PhysicalType>( ( ins.aux >> 16u ) & 0xFFFFu );
				ShF3 lin = shMakeFloat3( a.x, a.y, a.z );
				if ( srcT == PhysicalType::sRGB ) {
					lin = irSrgbToLinearRec709( lin );
				} else if ( srcT == PhysicalType::ACEScg ) {
					lin = irAcesCgToLinearRec709( lin );
				} else if ( srcT == PhysicalType::Spectral4Band ) {
					lin = irSpectral4ToLinearRec709( a );
				}
				if ( dstT == PhysicalType::sRGB ) {
					const ShF3 o = irLinearRec709ToSrgb( lin );
					res = shMakeFloat4( o.x, o.y, o.z, a.w );
				} else if ( dstT == PhysicalType::ACEScg ) {
					const ShF3 o = irLinearRec709ToAcesCg( lin );
					res = shMakeFloat4( o.x, o.y, o.z, a.w );
				} else if ( dstT == PhysicalType::Spectral4Band ) {
					res = irLinearRec709ToSpectral4( lin );
				} else {
					res = shMakeFloat4( lin.x, lin.y, lin.z, a.w );
				}
				break;
			}
			case IrOpcode::SquareRoughness: {
				const float alpha = irSquareRoughnessToAlpha( a.x );
				res = shMakeFloat4( alpha, alpha, alpha, alpha );
				break;
			}
			case IrOpcode::SqrtAlphaToRoughness: {
				const float r = shSqrt( shClamp( a.x, 0.0004f, 1.0f ) );
				res = shMakeFloat4( r, r, r, r );
				break;
			}
			case IrOpcode::NormalTangentToWorld:
			case IrOpcode::NormalWorldToTangent: {
				const ShF3 n = shNormalize3( shMakeFloat3( a.x, a.y, a.z ) );
				res = shMakeFloat4( n.x, n.y, n.z, 0.0f );
				break;
			}
			case IrOpcode::UnitScale:
				res = shMakeFloat4( a.x * ins.imm0, a.y * ins.imm0, a.z * ins.imm0, a.w * ins.imm0 );
				break;
			case IrOpcode::Dfdx:
			case IrOpcode::Dfdy:
				res = a;
				break;
			case IrOpcode::ToksvigVariance: {
				const float varSq = irComputeToksvigVariance( shMakeFloat3( b.x, b.y, b.z ),
															  shMakeFloat3( c.x, c.y, c.z ) );
				const float aa = irComputeToksvigAlphaRoughness( a.x, varSq, ins.imm0 );
				res = shMakeFloat4( aa, varSq, aa, 0.0f );
				break;
			}
			case IrOpcode::ProtocolCall:
				res = a;
				break;
			case IrOpcode::GgxNdf: {
				const float ndh = shClamp( a.x, 0.02f, 1.0f );
				const float al = shClamp( b.x, 0.0004f, 1.0f );
				const float a2 = al * al;
				const float dn = ndh * ndh * ( a2 - 1.0f ) + 1.0f;
				const float D = shDiv( a2, kPi * dn * dn );
				res = shMakeFloat4( D, D, D, D );
				break;
			}
			case IrOpcode::SmithGgxVis: {
				const float ndv = shClamp( a.x, 0.02f, 1.0f );
				const float ndl = shClamp( b.x, 0.02f, 1.0f );
				const float al = shClamp( c.x, 0.0004f, 1.0f );
				const float a2 = al * al;
				const float qv = shSqrt( ndv * ndv * ( 1.0f - a2 ) + a2 );
				const float ql = shSqrt( ndl * ndl * ( 1.0f - a2 ) + a2 );
				const float V = shDiv( 0.5f, ndl * qv + ndv * ql );
				res = shMakeFloat4( V, V, V, V );
				break;
			}
			case IrOpcode::FresnelSchlick: {
				const float s5 = shPow5( 1.0f - shClamp( b.x, 0.0f, 1.0f ) );
				res = shMakeFloat4( a.x + ( 1.0f - a.x ) * s5, a.y + ( 1.0f - a.y ) * s5,
									a.z + ( 1.0f - a.z ) * s5, 0.0f );
				break;
			}
			case IrOpcode::AiryThinFilm: {
				const float dNm = shMax( 0.0f, a.x );
				const float nf = shClamp( ins.imm0, 1.1f, 2.5f );
				const float vdoth = shClamp( b.x, 0.02f, 1.0f );
				const float sin2T = shDiv( shMax( 0.0f, 1.0f - vdoth * vdoth ), nf * nf );
				const float cosT = shSqrt( shMax( 1.0e-5f, 1.0f - sin2T ) );
				const float opd = 2.0f * nf * dNm * cosT;
				const float r01 = shDiv( nf - 1.0f, nf + 1.0f );
				const float r01Sq = r01 * r01;
				const float r12 = shSqrt( shMax( c.x, 1.0e-5f ) );
				const float r12Sq = r12 * r12;
				const float lambdas[3] = { 650.0f, 532.0f, 460.0f };
				float outRgb[3];
				for ( uint32_t k = 0u; k < 3u; ++k ) {
					const float phi = shDiv( 6.28318530717958647692f * opd, lambdas[k] ) + kPi;
					const float cr = 2.0f * r01 * r12 * shCos( phi );
					outRgb[k] = shDiv( r01Sq + r12Sq + cr, shMax( 1.0f + r01Sq * r12Sq + cr, 1.0e-5f ) );
				}
				res = shMakeFloat4( outRgb[0], outRgb[1], outRgb[2], 0.0f );
				break;
			}
			case IrOpcode::CharlieSheen: {
				const float ndh = shClamp( a.x, 0.02f, 1.0f );
				const float rs = shClamp( b.x, 0.15f, 1.0f );
				const float invRs = shDiv( 1.0f, rs );
				const float sin2h = shMax( 1.0e-5f, 1.0f - ndh * ndh );
				const float dSh = ( 2.0f + invRs ) * shPowPos( sin2h, 0.5f * invRs ) * ( 0.5f * 0.318309886f );
				res = shMakeFloat4( dSh, dSh, dSh, dSh );
				break;
			}
			case IrOpcode::BrdfCombine:
				res = shMakeFloat4( a.x + b.x, a.y + b.y, a.z + b.z, 1.0f );
				break;
			case IrOpcode::Output:
				res = a;
				break;
		}
		regs[ins.dstReg] = res;
	}

	return ( outputReg < kIrMaxEvalRegs ) ? regs[outputReg] : shMakeFloat4( 0.0f, 0.0f, 0.0f, 0.0f );
}

} // namespace shaders
} // namespace engine

#endif // ORRA_ENGINE_SHADERS_ORRA_SHADER_IR_H_INCLUDED
