#pragma once
#ifndef ORRA_SHADER_CHECKER_HPP_INCLUDED
#define ORRA_SHADER_CHECKER_HPP_INCLUDED

// ============================================================================
// OrraShaderChecker.hpp — Exhaustive 7-Gate Shader Verification Pipeline
//
//   Gate 1: < 1 ms Pre-Flight Provenance, Transitive Closure, Lexical Helper
//           Body Verification, ODR/Slot/Config Audit & Recursive OSL Ban
//           (Blender ShaderNodeScript + Maya oslShader / aiOslShader even
//            inside deeply nested node groups / compounds)
//   Gate 2: Strict Metal 3.1 Compile (-std=metal3.1 -Wall -Werror +
//           MTLMathModeSafe) + Bidirectional #line SourceMap Root-Cause
//           Remapper collapsing cascading errors to 1 actionable diagnostic
//   Gate 3: Live GPU Physical Plausibility & Adversarial Corner-Case Fuzzing
//           (White-Furnace MIS energy conservation <= 1.005, Helmholtz
//            reciprocity <= 1e-4, adversarial corner fuzzer with atomic
//            NaN/Inf/negative-radiance traps)
//   Gate 4: 100%-Element CPU <-> Metal Exact Parity (max error < 1e-4 with
//           clang fp contract(off) + MTLMathModeSafe)
//   Gate 5: Apple Silicon TBDR Performance Budget Gate (pipeline reflection,
//           threadExecutionWidth, maxTotalThreadsPerThreadgroup, tile
//           imageblock SRAM <= 32768 B, texture fetch cap, A-F roofline grade)
//   Gate 6: Multi-Light LookDev Golden-Sphere Perceptual Gate (6 lighting
//           presets + live GPU CIEDE2000, local 5x5 SSIM & LDR-FLIP comparator)
//   Gate 7: Binding Provenance & Automated Deliberate Omission-Canary Audit
//
// Compiles cleanly in BOTH pure C++20 (-x c++ -std=c++20 -Wall -Wextra -Werror)
// AND Objective-C++ (-x objective-c++ -std=c++20 -fobjc-arc -Wall -Wextra -Werror).
// 100% engine-generic. Zero project-specific dependencies.
// ============================================================================

#include "Engine/Build/FeatureShaderGraph.hpp"
#include "Engine/Core/Config.hpp"
#include "Engine/Core/Effect.hpp"
#include "Engine/Render/Diagnostics/OrraGpuParityAndSafetyKit.hpp"
#include "Engine/Shaders/OrraShaderChecker.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iomanip>
#include <iterator>
#include <limits>
#include <map>
#include <optional>
#include <set>
#include <span>
#include <sstream>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#ifdef __OBJC__
#import <Availability.h>
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#endif

namespace engine::shaders {

// ============================================================================
// Strict Mirrored Engine-Only Config Schema
//   Engine/Config/Shaders/orra_shader_checker_config.json
// ============================================================================

struct OrraShaderCheckerConfig {
	uint32_t schemaVersion = 1u;
	bool enabled = true;
	uint32_t maxNestedNodeDepth = 64u;
	bool rejectBlenderOslNodes = true;
	bool rejectMayaOslNodes = true;
	bool strictMetalWarningsAsErrors = true;
	bool useSafeMathMode = true;
	uint32_t whiteFurnaceRoughnessSteps = 16u;
	uint32_t whiteFurnaceAngleSteps = 16u;
	uint32_t whiteFurnaceHemisphereSamples = 256u;
	float whiteFurnaceMaxDirectionalAlbedo = 1.005f;
	uint32_t helmholtzPairCount = 512u;
	float helmholtzMaxAbsError = 1.0e-4f;
	uint32_t cornerFuzzCases = 64u;
	uint32_t parityElementCount = 1024u;
	float parityMaxAbsError = 1.0e-4f;
	float parityMaxRelError = 1.0e-4f;
	uint32_t tbdrMaxImageblockBytes = 32768u;
	uint32_t tbdrMaxTextureFetches = 16u;
	uint32_t tbdrMinThreadgroupThreads = 128u;
	std::string tbdrMinRooflineGrade = "C";
	uint32_t lookdevSphereResolution = 64u;
	float lookdevMaxCiede2000Mean = 2.0f;
	float lookdevMinSsim = 0.98f;
	float lookdevMaxFlipMean = 0.05f;
	bool enforceBindingOmissionCanary = true;

	[[nodiscard]] bool operator==( const OrraShaderCheckerConfig& ) const = default;

	[[nodiscard]] char minRooflineGradeChar() const noexcept {
		if ( tbdrMinRooflineGrade.size() == 1u ) {
			const char c = tbdrMinRooflineGrade[0];
			if ( c == 'A' || c == 'B' || c == 'C' || c == 'D' || c == 'F' ) {
				return c;
			}
		}
		return 'C';
	}

	[[nodiscard]] static engine::core::ConfigResult<OrraShaderCheckerConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		OrraShaderCheckerConfig cfg{};
		cfg.schemaVersion = r.requireSchemaVersion( 1u );
		cfg.enabled = r.requireBool( "enabled" );
		cfg.maxNestedNodeDepth = r.requireUintAtLeast( "max_nested_node_depth", 1u );
		cfg.rejectBlenderOslNodes = r.requireBool( "reject_blender_osl_nodes" );
		cfg.rejectMayaOslNodes = r.requireBool( "reject_maya_osl_nodes" );
		cfg.strictMetalWarningsAsErrors = r.requireBool( "strict_metal_warnings_as_errors" );
		cfg.useSafeMathMode = r.requireBool( "use_safe_math_mode" );
		cfg.whiteFurnaceRoughnessSteps = r.requireUint( "white_furnace_roughness_steps", 2u, 256u );
		cfg.whiteFurnaceAngleSteps = r.requireUint( "white_furnace_angle_steps", 2u, 256u );
		cfg.whiteFurnaceHemisphereSamples = r.requireUint( "white_furnace_hemisphere_samples", 16u, 4096u );
		cfg.whiteFurnaceMaxDirectionalAlbedo = r.requireFloat( "white_furnace_max_directional_albedo", 0.5f, 2.0f );
		cfg.helmholtzPairCount = r.requireUint( "helmholtz_pair_count", 16u, 65536u );
		cfg.helmholtzMaxAbsError = r.requireFloat( "helmholtz_max_abs_error", 0.0f, 0.1f );
		cfg.cornerFuzzCases = r.requireUint( "corner_fuzz_cases", 8u, 4096u );
		cfg.parityElementCount = r.requireUint( "parity_element_count", 16u, 1048576u );
		cfg.parityMaxAbsError = r.requireFloat( "parity_max_abs_error", 0.0f, 0.1f );
		cfg.parityMaxRelError = r.requireFloat( "parity_max_rel_error", 0.0f, 0.1f );
		cfg.tbdrMaxImageblockBytes = r.requireUint( "tbdr_max_imageblock_bytes", 1024u, 65536u );
		cfg.tbdrMaxTextureFetches = r.requireUint( "tbdr_max_texture_fetches", 1u, 128u );
		cfg.tbdrMinThreadgroupThreads = r.requireUint( "tbdr_min_threadgroup_threads", 32u, 1024u );
		cfg.tbdrMinRooflineGrade = r.requireString( "tbdr_min_roofline_grade" );
		if ( r.ok() ) {
			const bool validGrade = ( cfg.tbdrMinRooflineGrade.size() == 1u ) &&
									( cfg.tbdrMinRooflineGrade[0] == 'A' || cfg.tbdrMinRooflineGrade[0] == 'B' ||
									  cfg.tbdrMinRooflineGrade[0] == 'C' || cfg.tbdrMinRooflineGrade[0] == 'D' ||
									  cfg.tbdrMinRooflineGrade[0] == 'F' );
			if ( !validGrade ) {
				r.fail( engine::core::ConfigErrorCode::RangeViolation, "tbdr_min_roofline_grade",
						"expected single grade letter in {A, B, C, D, F}" );
			}
		}
		cfg.lookdevSphereResolution = r.requireUint( "lookdev_sphere_resolution", 16u, 512u );
		cfg.lookdevMaxCiede2000Mean = r.requireFloat( "lookdev_max_ciede2000_mean", 0.0f, 100.0f );
		cfg.lookdevMinSsim = r.requireFloat( "lookdev_min_ssim", 0.0f, 1.0f );
		cfg.lookdevMaxFlipMean = r.requireFloat( "lookdev_max_flip_mean", 0.0f, 1.0f );
		cfg.enforceBindingOmissionCanary = r.requireBool( "enforce_binding_omission_canary" );

		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<OrraShaderCheckerConfig>( std::move( st ).error() );
		}
		return engine::core::configOk<OrraShaderCheckerConfig>( std::move( cfg ) );
	}

	[[nodiscard]] static engine::core::ConfigResult<const OrraShaderCheckerConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<OrraShaderCheckerConfig>( "Shaders/OrraShaderChecker" );
	}
};

// ============================================================================
// Private Utility Namespace (Isolated from sibling headers to guarantee 0 ODR)
// ============================================================================

namespace checker_detail {

[[nodiscard]] inline std::string toLowerAscii( std::string_view sv ) {
	std::string out;
	out.reserve( sv.size() );
	for ( const char ch : sv ) {
		out.push_back( static_cast<char>( std::tolower( static_cast<unsigned char>( ch ) ) ) );
	}
	return out;
}

[[nodiscard]] inline bool containsCaseInsensitive( std::string_view haystack, std::string_view needleLower ) {
	if ( needleLower.empty() || haystack.size() < needleLower.size() ) {
		return false;
	}
	const std::string hayLower = toLowerAscii( haystack );
	return hayLower.find( needleLower ) != std::string::npos;
}

[[nodiscard]] inline std::string formatSafeJsonFloat( double v ) {
	if ( !std::isfinite( v ) ) {
		return "null";
	}
	std::ostringstream oss;
	oss << std::setprecision( 7 ) << v;
	return oss.str();
}

[[nodiscard]] inline int rooflineGradeRank( char g ) noexcept {
	switch ( g ) {
		case 'A':
			return 5;
		case 'B':
			return 4;
		case 'C':
			return 3;
		case 'D':
			return 2;
		case 'F':
			return 1;
		default:
			return 0;
	}
}

[[nodiscard]] inline std::string_view lookDevPresetName( uint32_t idx ) noexcept {
	switch ( idx ) {
		case 0u:
			return "midday";
		case 1u:
			return "overcast";
		case 2u:
			return "moonlight";
		case 3u:
			return "candlelight";
		case 4u:
			return "cavity";
		case 5u:
			return "grazing_rim";
		default:
			return "unknown";
	}
}

[[nodiscard]] inline bool readTextFromWorkspaceCandidates( std::string_view relPath, std::string& out ) {
	const std::string p( relPath );
	std::ifstream f( p, std::ios::binary );
	if ( !f ) {
		f.open( std::string( "OrraMetal/" ) + p, std::ios::binary );
	}
	if ( !f ) {
		f.open( std::string( "../" ) + p, std::ios::binary );
	}
	if ( !f ) {
		return false;
	}
	out.assign( std::istreambuf_iterator<char>( f ), std::istreambuf_iterator<char>() );
	return true;
}

[[nodiscard]] inline CheckerMaterialParams makeDefaultCleanMaterial() noexcept {
	CheckerMaterialParams m{};
	m.baseColorMetallic = simd_make_float4( 0.52f, 0.46f, 0.40f, 0.05f );
	m.roughnessIorWetnessAge = simd_make_float4( 0.35f, 1.50f, 0.0f, 0.0f );
	m.sheenCoatParams = simd_make_float4( 0.15f, 0.45f, 0.10f, 0.12f );
	m.energyScale = 1.0f;
	m.asymmetryBias = 0.0f;
	m.faultInjectionMask = 0u;
	m.activeFeatureMask = 0x0Fu;
	return m;
}

[[nodiscard]] inline bool containsOslFileExt( std::string_view lower ) noexcept {
	auto hasExt = [&]( std::string_view ext ) noexcept -> bool {
		size_t pos = 0u;
		while ( ( pos = lower.find( ext, pos ) ) != std::string_view::npos ) {
			const size_t end = pos + ext.size();
			if ( end == lower.size() || !std::isalnum( static_cast<unsigned char>( lower[end] ) ) ) {
				return true;
			}
			pos = end;
		}
		return false;
	};
	return hasExt( ".osl" ) || hasExt( ".oso" );
}

[[nodiscard]] inline bool isBlenderOslToken( std::string_view typeOrPayload ) {
	const std::string low = toLowerAscii( typeOrPayload );
	return low == "shadernodescript" || low == "script" || low == "osl_bytecode" ||
		   low.find( "shadernodescript" ) != std::string::npos ||
		   low.find( "osl_bytecode" ) != std::string::npos || low.find( "info:osl:" ) != std::string::npos ||
		   containsOslFileExt( low );
}

[[nodiscard]] inline bool isMayaOslToken( std::string_view typeOrPayload ) {
	const std::string low = toLowerAscii( typeOrPayload );
	return low == "oslshader" || low == "aioslshader" || low == "pxrosl" || low == "vrayosl" ||
		   low == "mayaoslshader" || low == "genosl" || low == "nd_osl" || low == "osl" ||
		   low.find( "oslshader" ) != std::string::npos || low.find( "aioslshader" ) != std::string::npos ||
		   low.find( "mayaoslshader" ) != std::string::npos || low.find( "pxrosl" ) != std::string::npos ||
		   low.find( "vrayosl" ) != std::string::npos || low.find( "genosl" ) != std::string::npos ||
		   low.find( "nd_osl" ) != std::string::npos || low.find( "osl_bytecode" ) != std::string::npos ||
		   low.find( "info:osl:" ) != std::string::npos || containsOslFileExt( low );
}

[[nodiscard]] inline bool containsForbiddenOslSourceText( std::string_view src, bool checkBlender, bool checkMaya ) {
	const std::string low = toLowerAscii( src );
	if ( checkBlender ) {
		if ( low.find( "shadernodescript" ) != std::string::npos ||
			 low.find( "osl_bytecode" ) != std::string::npos || low.find( "info:osl:" ) != std::string::npos ||
			 containsOslFileExt( low ) ) {
			return true;
		}
	}
	if ( checkMaya ) {
		if ( low.find( "oslshader" ) != std::string::npos || low.find( "aioslshader" ) != std::string::npos ||
			 low.find( "mayaoslshader" ) != std::string::npos || low.find( "pxrosl" ) != std::string::npos ||
			 low.find( "vrayosl" ) != std::string::npos || low.find( "genosl" ) != std::string::npos ||
			 low.find( "nd_osl" ) != std::string::npos || low.find( "osl_bytecode" ) != std::string::npos ||
			 low.find( "info:osl:" ) != std::string::npos || containsOslFileExt( low ) ) {
			return true;
		}
	}
	return false;
}

[[nodiscard]] inline std::vector<HelmholtzPairInput> buildDeterministicHelmholtzPairs( uint32_t pairCount ) {
	std::vector<HelmholtzPairInput> pairs;
	pairs.reserve( pairCount );
	for ( uint32_t i = 0u; i < pairCount; ++i ) {
		const float u1 = ( static_cast<float>( i ) + 0.5f ) / static_cast<float>( std::max( pairCount, 1u ) );
		const float u2 = shkRadicalInverseVdC( i + 17u );
		const float u3 = shkRadicalInverseVdC( i * 3u + 53u );
		const float u4 = shkRadicalInverseVdC( i * 5u + 97u );

		const float cosTi = shkClamp( 0.05f + 0.94f * u1, 0.02f, 0.999f );
		const float sinTi = shkSqrt( shkMax( 1.0f - cosTi * cosTi, 0.0f ) );
		const float phiI = kCheckerTwoPi * u2;

		const float cosTo = shkClamp( 0.05f + 0.94f * u3, 0.02f, 0.999f );
		const float sinTo = shkSqrt( shkMax( 1.0f - cosTo * cosTo, 0.0f ) );
		const float phiO = kCheckerTwoPi * u4;

		const float rough = 0.02f + 0.96f * shkRadicalInverseVdC( i * 7u + 11u );
		const float metallic = ( ( i % 3u ) == 0u ) ? 0.95f : ( ( ( i % 3u ) == 1u ) ? 0.0f : 0.45f );
		const float ior = 1.05f + 1.45f * shkRadicalInverseVdC( i * 11u + 29u );

		HelmholtzPairInput p{};
		p.wiRough = simd_make_float4( sinTi * std::cos( phiI ), sinTi * std::sin( phiI ), cosTi, rough );
		p.woMetallic = simd_make_float4( sinTo * std::cos( phiO ), sinTo * std::sin( phiO ), cosTo, metallic );
		p.baseColorIor = simd_make_float4( 0.72f, 0.58f, 0.44f, ior );
		pairs.push_back( p );
	}
	return pairs;
}

[[nodiscard]] inline std::vector<CornerFuzzCase> buildAdversarialCornerFuzzCases( uint32_t totalCases ) {
	const uint32_t count = std::max<uint32_t>( totalCases, 12u );
	std::vector<CornerFuzzCase> cases;
	cases.reserve( count );

	auto makeCase = []( simd_float3 n, simd_float3 t, simd_float3 v, float cosOverride, simd_float3 l, float rough,
						float ior, float wet, float age, float metal, float tag ) -> CornerFuzzCase {
		CornerFuzzCase c{};
		c.normalAndTag = simd_make_float4( n.x, n.y, n.z, tag );
		c.tangentAndRough = simd_make_float4( t.x, t.y, t.z, rough );
		c.viewAndCosOverride = simd_make_float4( v.x, v.y, v.z, cosOverride );
		c.lightAndIor = simd_make_float4( l.x, l.y, l.z, ior );
		c.wetnessAgeMetallicFault = simd_make_float4( wet, age, metal, 0.0f );
		return c;
	};

	const simd_float3 kZ = simd_make_float3( 0.0f, 0.0f, 1.0f );
	const simd_float3 kX = simd_make_float3( 1.0f, 0.0f, 0.0f );
	const simd_float3 kZero = simd_make_float3( 0.0f, 0.0f, 0.0f );
	const simd_float3 kDiagL = simd_normalize( simd_make_float3( 0.4f, 0.3f, 0.866f ) );

	// Mandatory canonical adversarial corners required by Gate 3:
	// 0: N·V = 0 (exact 90 deg grazing)
	cases.push_back( makeCase( kZ, kX, kX, 0.0f, kDiagL, 0.25f, 1.5f, 0.0f, 0.0f, 0.0f, 0.0f ) );
	// 1: roughness = 0.0 (Dirac mirror limit)
	cases.push_back( makeCase( kZ, kX, kZ, -1.0f, kZ, 0.0f, 1.5f, 0.0f, 0.0f, 1.0f, 1.0f ) );
	// 2: cos = 1e-7 (sub-epsilon grazing)
	cases.push_back( makeCase( kZ, kX, kX, 1.0e-7f, kDiagL, 0.01f, 1.5f, 0.0f, 0.0f, 0.0f, 2.0f ) );
	// 3: IOR = 1.0 (zero dielectric F0)
	cases.push_back( makeCase( kZ, kX, kZ, -1.0f, kDiagL, 0.35f, 1.0f, 0.0f, 0.0f, 0.0f, 3.0f ) );
	// 4: wetness = 1.0 (fully saturated liquid film)
	cases.push_back( makeCase( kZ, kX, kDiagL, -1.0f, kDiagL, 0.45f, 1.333f, 1.0f, 0.0f, 0.0f, 4.0f ) );
	// 5: age = 500 years (extreme weathering/patina)
	cases.push_back( makeCase( kZ, kX, kDiagL, -1.0f, kDiagL, 0.30f, 1.5f, 0.2f, 500.0f, 0.3f, 5.0f ) );
	// 6: zero-length normal (0, 0, 0)
	cases.push_back( makeCase( kZero, kX, kZ, -1.0f, kDiagL, 0.40f, 1.5f, 0.0f, 10.0f, 0.0f, 6.0f ) );
	// 7: zero-length tangent (0, 0, 0)
	cases.push_back( makeCase( kZ, kZero, kDiagL, -1.0f, kDiagL, 0.40f, 1.5f, 0.5f, 25.0f, 0.5f, 7.0f ) );
	// 8: both normal & tangent zero-length + roughness = 0 + cos = 0
	cases.push_back( makeCase( kZero, kZero, kX, 0.0f, kZero, 0.0f, 1.0f, 1.0f, 500.0f, 1.0f, 8.0f ) );
	// 9: antipodal V = -L (H = V + L == 0 singularity!)
	cases.push_back( makeCase( kZ, kX, simd_make_float3( 0.8f, 0.0f, 0.6f ), -1.0f,
							   simd_make_float3( -0.8f, 0.0f, -0.6f ), 0.10f, 1.5f, 0.0f, 0.0f, 0.0f, 9.0f ) );
	// 10: backfacing light N·L = -1
	cases.push_back( makeCase( kZ, kX, kZ, -1.0f, simd_make_float3( 0.0f, 0.0f, -1.0f ), 0.20f, 1.5f, 1.0f, 500.0f,
							   0.0f, 10.0f ) );
	// 11: combined extreme stress: roughness=0, cos=1e-7, IOR=1.0, wetness=1.0, age=500yr, metallic=1.0
	cases.push_back( makeCase( kZ, kZero, kX, 1.0e-7f, kZ, 0.0f, 1.0f, 1.0f, 500.0f, 1.0f, 11.0f ) );

	for ( uint32_t i = 12u; i < count; ++i ) {
		const float u1 = shkRadicalInverseVdC( i + 3u );
		const float u2 = shkRadicalInverseVdC( i * 3u + 19u );
		const float u3 = shkRadicalInverseVdC( i * 5u + 41u );
		const float cosV = ( ( i % 5u ) == 0u ) ? 1.0e-7f : ( 0.001f + 0.998f * u1 );
		const float sinV = shkSqrt( shkMax( 1.0f - cosV * cosV, 0.0f ) );
		const float cosL = ( ( i % 7u ) == 0u ) ? 0.0f : ( 0.001f + 0.998f * u2 );
		const float sinL = shkSqrt( shkMax( 1.0f - cosL * cosL, 0.0f ) );
		const float phi = kCheckerTwoPi * u3;
		const float rough = ( ( i % 4u ) == 0u ) ? 0.0f : ( 0.005f + 0.995f * u1 );
		const float ior = ( ( i % 6u ) == 0u ) ? 1.0f : ( 1.0f + 2.5f * u2 );
		const float wet = ( ( i % 3u ) == 0u ) ? 1.0f : u3;
		const float age = ( ( i % 4u ) == 1u ) ? 500.0f : ( 500.0f * u2 );
		const float metal = ( ( i % 2u ) == 0u ) ? 1.0f : 0.0f;
		cases.push_back( makeCase( kZ, ( i % 9u == 0u ) ? kZero : kX, simd_make_float3( sinV, 0.0f, cosV ), -1.0f,
								   simd_make_float3( sinL * std::cos( phi ), sinL * std::sin( phi ), cosL ), rough, ior,
								   wet, age, metal, static_cast<float>( i ) ) );
	}
	return cases;
}

[[nodiscard]] inline std::vector<ParityEvalInput> buildDeterministicParityInputs( uint32_t count ) {
	std::vector<ParityEvalInput> inputs;
	inputs.reserve( count );
	for ( uint32_t i = 0u; i < count; ++i ) {
		const float t = static_cast<float>( i ) / static_cast<float>( std::max( count, 2u ) - 1u );
		const float u1 = shkRadicalInverseVdC( i + 7u );
		const float u2 = shkRadicalInverseVdC( i * 3u + 31u );
		const float u3 = shkRadicalInverseVdC( i * 7u + 61u );

		const float nz = 0.25f + 0.74f * u1;
		const float nr = shkSqrt( shkMax( 1.0f - nz * nz, 0.0f ) );
		const float nPhi = kCheckerTwoPi * u2;
		const simd_float3 n = simd_normalize( simd_make_float3( nr * std::cos( nPhi ), nr * std::sin( nPhi ), nz ) );

		const simd_float3 v =
			simd_normalize( simd_make_float3( std::sin( 1.3f * t ) * 0.7f, std::cos( 2.1f * t ) * 0.5f, 0.65f + 0.35f * u3 ) );
		const simd_float3 l =
			simd_normalize( simd_make_float3( -std::cos( 1.7f * t ) * 0.6f, std::sin( 2.3f * t ) * 0.6f, 0.55f + 0.45f * u1 ) );

		ParityEvalInput in{};
		in.normalRough = simd_make_float4( n.x, n.y, n.z, 0.02f + 0.96f * t );
		in.viewMetallic = simd_make_float4( v.x, v.y, v.z, ( i % 3u == 0u ) ? 0.92f : ( 0.4f * u2 ) );
		in.lightIor = simd_make_float4( l.x, l.y, l.z, 1.05f + 1.40f * u3 );
		in.baseColorWetness = simd_make_float4( 0.15f + 0.75f * u1, 0.20f + 0.70f * u2, 0.25f + 0.65f * u3,
												 ( i % 4u == 0u ) ? 0.85f : ( 0.3f * t ) );
		inputs.push_back( in );
	}
	return inputs;
}

[[nodiscard]] inline std::string_view cornerTagDescription( uint32_t idx ) noexcept {
	switch ( idx ) {
		case 0u:
			return "N.V=0 exact grazing";
		case 1u:
			return "roughness=0 Dirac limit";
		case 2u:
			return "cos=1e-7 sub-epsilon grazing";
		case 3u:
			return "IOR=1.0 zero dielectric F0";
		case 4u:
			return "wetness=1.0 full liquid saturation";
		case 5u:
			return "age=500yr extreme weathering";
		case 6u:
			return "zero-length normal (0,0,0)";
		case 7u:
			return "zero-length tangent (0,0,0)";
		case 8u:
			return "zero-length N & T + roughness=0 + N.V=0";
		case 9u:
			return "antipodal V=-L (H=0)";
		case 10u:
			return "backfacing N.L=-1";
		case 11u:
			return "combined stress (rough=0, cos=1e-7, IOR=1, wet=1, age=500yr)";
		default:
			return "randomized boundary corner";
	}
}

[[nodiscard]] inline float smithG1GgxCpu( float nDotV, float alpha ) noexcept {
	ORRA_SHK_NO_FP_CONTRACT
	const float a2 = alpha * alpha;
	const float nv = shkMax( nDotV, 1.0e-5f );
	return shkDiv( 2.0f * nv, nv + shkSqrt( ( nv * nv ) * ( 1.0f - a2 ) + a2 ) );
}

[[nodiscard]] inline simd_float3 sampleGgxVndfCpu( simd_float3 v, float alpha, float u1, float u2 ) noexcept {
	ORRA_SHK_NO_FP_CONTRACT
	const simd_float3 vh =
		shkSafeNormalize3( simd_make_float3( alpha * v.x, alpha * v.y, v.z ), simd_make_float3( 0.0f, 0.0f, 1.0f ) );
	const float lensq = vh.x * vh.x + vh.y * vh.y;
	simd_float3 t1 = simd_make_float3( 1.0f, 0.0f, 0.0f );
	if ( lensq > 1.0e-12f ) {
		const float invLen = shkDiv( 1.0f, shkSqrt( lensq ) );
		t1 = simd_make_float3( -vh.y * invLen, vh.x * invLen, 0.0f );
	}
	const simd_float3 t2 =
		simd_make_float3( vh.y * t1.z - vh.z * t1.y, vh.z * t1.x - vh.x * t1.z, vh.x * t1.y - vh.y * t1.x );

	const float r = shkSqrt( shkSaturate( u1 ) );
	const float phi = kCheckerTwoPi * u2;
	const float p1 = r * shkCos( phi );
	const float p2Raw = r * shkSin( phi );
	const float s = 0.5f * ( 1.0f + vh.z );
	const float p2 = ( 1.0f - s ) * shkSqrt( shkMax( 1.0f - p1 * p1, 0.0f ) ) + s * p2Raw;
	const float p3 = shkSqrt( shkMax( 1.0f - p1 * p1 - p2 * p2, 0.0f ) );

	const simd_float3 nh = simd_make_float3( p1 * t1.x + p2 * t2.x + p3 * vh.x, p1 * t1.y + p2 * t2.y + p3 * vh.y,
											 p1 * t1.z + p2 * t2.z + p3 * vh.z );
	return shkSafeNormalize3( simd_make_float3( alpha * nh.x, alpha * nh.y, shkMax( 0.0f, nh.z ) ),
							  simd_make_float3( 0.0f, 0.0f, 1.0f ) );
}

// Exact CPU mirror of orraWhiteFurnaceKernel (Heitz 2018 GGX VNDF + Cosine Balance-Heuristic MIS).
[[nodiscard]] inline WhiteFurnaceCellResult evaluateWhiteFurnaceCellCpu( const WhiteFurnaceParams& params,
																		 const CheckerMaterialParams& baseMat,
																		 uint32_t roughIdx, uint32_t angleIdx ) noexcept {
	ORRA_SHK_NO_FP_CONTRACT
	const float rT = ( params.roughnessSteps > 1u )
						 ? shkDiv( static_cast<float>( roughIdx ), static_cast<float>( params.roughnessSteps - 1u ) )
						 : 0.0f;
	const float aT = ( params.angleSteps > 1u )
						 ? shkDiv( static_cast<float>( angleIdx ), static_cast<float>( params.angleSteps - 1u ) )
						 : 0.0f;

	const float roughness = shkMix( params.minRoughness, params.maxRoughness, rT );
	const float angleDeg = aT * params.maxAngleDeg;
	const float angleRad = angleDeg * kCheckerDegToRad;

	CheckerMaterialParams mat = baseMat;
	mat.roughnessIorWetnessAge.x = roughness;

	const simd_float3 n = simd_make_float3( 0.0f, 0.0f, 1.0f );
	const simd_float3 v = simd_make_float3( shkSin( angleRad ), 0.0f, shkMax( shkCos( angleRad ), 1.0e-5f ) );

	const float wet = shkSaturate( mat.roughnessIorWetnessAge.z );
	const float ageYears = shkMax( mat.roughnessIorWetnessAge.w, 0.0f );
	const float decayMask = 1.0f - shkExp( -shkDiv( ageYears, 120.0f ) );
	const float rawRough = shkClamp( mat.roughnessIorWetnessAge.x, 0.01f, 1.0f );
	const float roughWet = shkClamp( rawRough * ( 1.0f - 0.45f * wet ) + 0.12f * decayMask, 0.01f, 1.0f );
	const float alpha = shkMax( roughWet * roughWet, 0.0001f );
	const float g1Base = smithG1GgxCpu( v.z, alpha );

	const float coatW = shkSaturate( mat.sheenCoatParams.z );
	const float coatRough = shkClamp( mat.sheenCoatParams.w, 0.02f, 1.0f );
	const float coatAlpha = shkMax( coatRough * coatRough, 0.0004f );
	const float g1Coat = smithG1GgxCpu( v.z, coatAlpha );
	const bool hasCoat = ( coatW > 0.001f );

	const uint32_t stratCount = hasCoat ? 3u : 2u;
	const uint32_t perStrat = std::max<uint32_t>( params.hemisphereSamples / stratCount, 16u );
	const uint32_t totalSamples = perStrat * stratCount;
	const float stratProb = shkDiv( 1.0f, static_cast<float>( stratCount ) );
	const float invFourNv = shkDiv( 1.0f, shkMax( 4.0f * v.z, 1.0e-12f ) );

	simd_float3 accum = simd_make_float3( 0.0f, 0.0f, 0.0f );
	uint32_t nanInfFlag = 0u;

	// Strategy 0: Cosine-weighted hemisphere sampling.
	for ( uint32_t k = 0u; k < perStrat; ++k ) {
		const float u1 = shkDiv( static_cast<float>( k ) + 0.5f, static_cast<float>( perStrat ) );
		const float u2 = shkRadicalInverseVdC( k );
		const float rDisk = shkSqrt( shkSaturate( u1 ) );
		const float phi = kCheckerTwoPi * u2;
		const simd_float3 l =
			simd_make_float3( rDisk * shkCos( phi ), rDisk * shkSin( phi ), shkSqrt( shkMax( 1.0f - u1, 0.0f ) ) );

		const float nDotL = l.z;
		if ( nDotL <= 1.0e-6f ) {
			continue;
		}
		const simd_float3 h = shkSafeNormalize3( simd_make_float3( v.x + l.x, v.y + l.y, v.z + l.z ), n );

		const float pDiff = nDotL * kCheckerInvPi;
		const float pVndf = g1Base * shkGgxDistributionNH( n, h, alpha ) * invFourNv;
		float pMix = stratProb * ( pDiff + pVndf );
		if ( hasCoat ) {
			const float pCoat = g1Coat * shkGgxDistributionNH( n, h, coatAlpha ) * invFourNv;
			pMix += stratProb * pCoat;
		}

		const ShkBrdfResult br = shkEvaluateCanonicalBrdf( n, v, l, mat );
		if ( !shkIsFiniteBits( br.totalBrdf.x ) || !shkIsFiniteBits( br.totalBrdf.y ) ||
			 !shkIsFiniteBits( br.totalBrdf.z ) ) {
			nanInfFlag = 1u;
			continue;
		}
		const float w = shkDiv( nDotL, shkMax( pMix, 1.0e-12f ) );
		accum = simd_make_float3( accum.x + br.totalBrdf.x * w, accum.y + br.totalBrdf.y * w,
								  accum.z + br.totalBrdf.z * w );
	}

	// Strategy 1: Heitz 2018 GGX VNDF importance sampling (base specular lobe).
	for ( uint32_t k = 0u; k < perStrat; ++k ) {
		const float u1 = shkDiv( static_cast<float>( k ) + 0.5f, static_cast<float>( perStrat ) );
		const float u2 = shkRadicalInverseVdC( k + 131u );
		const simd_float3 h = sampleGgxVndfCpu( v, alpha, u1, u2 );
		const float vDotH = shkDot3( v, h );
		if ( vDotH <= 1.0e-6f ) {
			continue;
		}
		const simd_float3 l = simd_make_float3( ( 2.0f * vDotH ) * h.x - v.x, ( 2.0f * vDotH ) * h.y - v.y,
												( 2.0f * vDotH ) * h.z - v.z );
		const float nDotL = l.z;
		if ( nDotL <= 1.0e-6f ) {
			continue;
		}

		const float pDiff = nDotL * kCheckerInvPi;
		const float pVndf = g1Base * shkGgxDistributionNH( n, h, alpha ) * invFourNv;
		float pMix = stratProb * ( pDiff + pVndf );
		if ( hasCoat ) {
			const float pCoat = g1Coat * shkGgxDistributionNH( n, h, coatAlpha ) * invFourNv;
			pMix += stratProb * pCoat;
		}

		const ShkBrdfResult br = shkEvaluateCanonicalBrdf( n, v, l, mat );
		if ( !shkIsFiniteBits( br.totalBrdf.x ) || !shkIsFiniteBits( br.totalBrdf.y ) ||
			 !shkIsFiniteBits( br.totalBrdf.z ) ) {
			nanInfFlag = 1u;
			continue;
		}
		const float w = shkDiv( nDotL, shkMax( pMix, 1.0e-12f ) );
		accum = simd_make_float3( accum.x + br.totalBrdf.x * w, accum.y + br.totalBrdf.y * w,
								  accum.z + br.totalBrdf.z * w );
	}

	// Strategy 2 (if clearcoat active): Heitz 2018 GGX VNDF importance sampling (clearcoat lobe).
	if ( hasCoat ) {
		for ( uint32_t k = 0u; k < perStrat; ++k ) {
			const float u1 = shkDiv( static_cast<float>( k ) + 0.5f, static_cast<float>( perStrat ) );
			const float u2 = shkRadicalInverseVdC( k + 263u );
			const simd_float3 h = sampleGgxVndfCpu( v, coatAlpha, u1, u2 );
			const float vDotH = shkDot3( v, h );
			if ( vDotH <= 1.0e-6f ) {
				continue;
			}
			const simd_float3 l = simd_make_float3( ( 2.0f * vDotH ) * h.x - v.x, ( 2.0f * vDotH ) * h.y - v.y,
													( 2.0f * vDotH ) * h.z - v.z );
			const float nDotL = l.z;
			if ( nDotL <= 1.0e-6f ) {
				continue;
			}

			const float pDiff = nDotL * kCheckerInvPi;
			const float pVndf = g1Base * shkGgxDistributionNH( n, h, alpha ) * invFourNv;
			const float pCoat = g1Coat * shkGgxDistributionNH( n, h, coatAlpha ) * invFourNv;
			const float pMix = stratProb * ( pDiff + pVndf + pCoat );

			const ShkBrdfResult br = shkEvaluateCanonicalBrdf( n, v, l, mat );
			if ( !shkIsFiniteBits( br.totalBrdf.x ) || !shkIsFiniteBits( br.totalBrdf.y ) ||
				 !shkIsFiniteBits( br.totalBrdf.z ) ) {
				nanInfFlag = 1u;
				continue;
			}
			const float w = shkDiv( nDotL, shkMax( pMix, 1.0e-12f ) );
			accum = simd_make_float3( accum.x + br.totalBrdf.x * w, accum.y + br.totalBrdf.y * w,
									  accum.z + br.totalBrdf.z * w );
		}
	}

	const float invTotal = shkDiv( 1.0f, static_cast<float>( totalSamples ) );
	const simd_float3 albedo = simd_make_float3( accum.x * invTotal, accum.y * invTotal, accum.z * invTotal );
	const float maxCh = shkMax( albedo.x, shkMax( albedo.y, albedo.z ) );
	if ( !shkIsFiniteBits( albedo.x ) || !shkIsFiniteBits( albedo.y ) || !shkIsFiniteBits( albedo.z ) ) {
		nanInfFlag = 1u;
	}

	WhiteFurnaceCellResult cell{};
	cell.roughness = roughness;
	cell.viewAngleDeg = angleDeg;
	cell.directionalAlbedoR = albedo.x;
	cell.directionalAlbedoG = albedo.y;
	cell.directionalAlbedoB = albedo.z;
	cell.maxChannelAlbedo = maxCh;
	cell.nanInfDetected = nanInfFlag;
	cell.energyViolationDetected = ( nanInfFlag != 0u || maxCh > params.maxAllowedAlbedo ) ? 1u : 0u;
	return cell;
}

} // namespace checker_detail

// ============================================================================
// Gate 1 Contracts: Shader Graph AST & Recursive OSL Ban
// ============================================================================

struct ShaderGraphNode {
	std::string nodeId{};
	std::string nodeType{};
	std::string dccOrigin{}; // "blender", "maya", "materialx", "orra"
	std::string sourceFile{};
	uint32_t sourceLine = 1u;
	std::string scriptPayload{};
	std::vector<ShaderGraphNode> nestedChildren{};
};

struct ShaderGraphDocument {
	std::string graphName{};
	std::string dccOrigin{};
	std::string sourceFile{};
	std::vector<ShaderGraphNode> rootNodes{};
	std::string rawSerializedJson{}; // Optional raw JSON node tree to scan recursively
};

struct OslViolationFinding {
	std::string graphName{};
	std::string dccOrigin{};
	std::string nodeId{};
	std::string nodeType{};
	std::string nestedPath{};
	std::string file{};
	uint32_t line = 1u;
	uint32_t nestingDepth = 0u;
	std::string message{};
	std::string fixHint{};
};

struct Gate1PreFlightReport {
	bool passed = true;
	double elapsedMs = 0.0;
	uint32_t nodesVisited = 0u;
	uint32_t maxNestingDepthSeen = 0u;
	std::vector<OslViolationFinding> oslViolations{};
	engine::build::FeatureGraphDiagnosticReport graphDiagnostics{};
	engine::build::HeaderHygieneReport hygieneReport{};
	std::optional<engine::build::ResolvedFeatureBundle> resolvedBundle{};
};

// ============================================================================
// Gate 2 Contracts: Strict Metal 3.1 Compile + Root-Cause SourceMap Remapper
// ============================================================================

struct Gate2CompileReport {
	bool passed = true;
	double compileElapsedMs = 0.0;
	bool warningsPromotedToError = false;
	uint32_t rawWarningCount = 0u;
	uint32_t rawErrorCount = 0u;
	uint32_t collapsedErrorCount = 0u;
	engine::build::FeatureGraphDiagnosticReport remappedDiagnostics{};
	std::string diagnosticsJson{};
	std::string rawCompilerOutput{};
#ifdef __OBJC__
	id<MTLLibrary> library = nil;
	id<MTLFunction> unspecializedFunction = nil;
	id<MTLFunction> entryFunction = nil;
	id<MTLComputePipelineState> computePipeline = nil;
	MTLComputePipelineReflection* reflection = nil;
#endif
};

// ============================================================================
// Gate 3 Contracts: Physical Plausibility & Adversarial Corner Fuzzing
// ============================================================================

struct Gate3PhysicsFuzzReport {
	bool passed = true;
	bool whiteFurnacePassed = true;
	float whiteFurnaceMaxAlbedo = 0.0f;
	float whiteFurnaceMinAlbedo = 1.0f;
	float worstRoughness = 0.0f;
	float worstAngleDeg = 0.0f;
	uint32_t whiteFurnaceCellsTested = 0u;
	uint32_t whiteFurnaceViolationCount = 0u;
	bool helmholtzPassed = true;
	float helmholtzMaxAbsError = 0.0f;
	uint32_t helmholtzPairsTested = 0u;
	uint32_t helmholtzViolationCount = 0u;
	bool cornerFuzzPassed = true;
	CornerFuzzTrapCounters cornerCounters{};
	std::string worstCornerDescription{};
	double elapsedMs = 0.0;
};

// ============================================================================
// Gate 4 Contracts: 100%-Element CPU <-> Metal Exact Parity
// ============================================================================

struct Gate4ParityReport {
	bool passed = true;
	engine::render::diag::ParityReport brdfReport{};
	engine::render::diag::ParityReport fresnelReport{};
	engine::render::diag::ParityReport lobesReport{};
	double maxOverallAbsErr = 0.0;
	uint32_t elementsVerified = 0u;
	double elapsedMs = 0.0;
};

// ============================================================================
// Gate 5 Contracts: Apple Silicon TBDR Performance Budget Gate
// ============================================================================

struct TbdrBudgetInput {
	uint32_t threadExecutionWidth = 32u;
	uint32_t maxTotalThreadsPerThreadgroup = 1024u;
	uint32_t staticThreadgroupMemoryBytes = 0u;
	uint32_t imageblockMemoryBytes = 4096u;
	uint32_t textureFetchCount = 4u;
	uint32_t bufferBindingCount = 4u;
	uint32_t estimatedAluOpsPerPixel = 96u;
	uint32_t estimatedBytesPerPixel = 32u;
};

struct TbdrBudgetMetrics {
	uint32_t threadExecutionWidth = 0u;
	uint32_t maxTotalThreadsPerThreadgroup = 0u;
	uint32_t staticThreadgroupMemoryBytes = 0u;
	uint32_t imageblockMemoryBytes = 0u;
	uint32_t textureBindingCount = 0u;
	uint32_t bufferBindingCount = 0u;
	uint32_t estimatedAluOpsPerPixel = 0u;
	uint32_t estimatedBytesPerPixel = 0u;
	float arithmeticIntensityOpsPerByte = 0.0f;
	float estimatedOccupancyRatio = 0.0f;
	char rooflineGrade = 'F';
};

struct Gate5TbdrBudgetReport {
	bool passed = true;
	TbdrBudgetMetrics metrics{};
	std::vector<std::string> violations{};
	double elapsedMs = 0.0;
};

// ============================================================================
// Gate 6 Contracts: Multi-Light LookDev Golden-Sphere Perceptual Gate
// ============================================================================

struct LookDevPresetReport {
	LookDevPerceptualMetricsPod metrics{};
	std::string presetName{};
	std::string failureReason{};
};

struct Gate6LookDevReport {
	bool passed = true;
	std::array<LookDevPresetReport, kLookDevPresetCount> presets{};
	float worstCiede2000Mean = 0.0f;
	float worstSsim = 1.0f;
	float worstFlipMean = 0.0f;
	uint32_t totalNanPixels = 0u;
	double elapsedMs = 0.0;
};

// ============================================================================
// Gate 7 Contracts: Binding Provenance & Deliberate Omission-Canary Audit
// ============================================================================

enum class ShaderBindingKind : uint32_t {
	Buffer = 0u,
	Texture = 1u,
	FunctionConstant = 2u,
	Sampler = 3u,
};

[[nodiscard]] constexpr std::string_view shaderBindingKindName( ShaderBindingKind k ) noexcept {
	switch ( k ) {
		case ShaderBindingKind::Buffer:
			return "buffer";
		case ShaderBindingKind::Texture:
			return "texture";
		case ShaderBindingKind::FunctionConstant:
			return "function_constant";
		case ShaderBindingKind::Sampler:
			return "sampler";
	}
	return "unknown";
}

struct ShaderBindingRecord {
	std::string name{};
	std::string stageName{};
	uint32_t slotIndex = 0u;
	ShaderBindingKind kind = ShaderBindingKind::Buffer;
	uint32_t expectedStrideBytes = 0u;
	bool required = true;
	bool activeInShader = true;
	bool overwrittenDownstream = false;

	[[nodiscard]] bool operator==( const ShaderBindingRecord& ) const = default;
};

struct BindingProvenanceDefect {
	std::string defectClass{};
	std::string bindingName{};
	uint32_t slotIndex = 0u;
	ShaderBindingKind kind = ShaderBindingKind::Buffer;
	std::string message{};
	std::string fixHint{};
};

struct Gate7BindingProvenanceReport {
	bool passed = true;
	uint32_t totalExpectedBindings = 0u;
	uint32_t verifiedBoundCount = 0u;
	std::vector<BindingProvenanceDefect> defects{};
	bool omissionCanaryExecuted = false;
	bool omissionCanaryCaughtOmission = false;
	std::string omissionCanaryTargetBinding{};
	double elapsedMs = 0.0;
};

// ============================================================================
// Unified 7-Gate Verification Report
// ============================================================================

struct SevenGateVerificationReport {
	bool allPassed = true;
	bool disabledBypass = false;
	Gate1PreFlightReport gate1{};
	Gate2CompileReport gate2{};
	Gate3PhysicsFuzzReport gate3{};
	Gate4ParityReport gate4{};
	Gate5TbdrBudgetReport gate5{};
	Gate6LookDevReport gate6{};
	Gate7BindingProvenanceReport gate7{};
	CheckerSevenGateSummaryPod summaryPod{};
	double totalElapsedMs = 0.0;

	[[nodiscard]] std::string toSummaryText() const {
		std::ostringstream oss;
		oss << "OrraShaderChecker 7-Gate Report: " << ( allPassed ? "PASS" : "FAIL" )
			<< ( disabledBypass ? " (DISABLED_BYPASS)" : "" ) << " totalMs=" << std::fixed << std::setprecision( 2 )
			<< totalElapsedMs << '\n';
		oss << "  Gate 1 (Pre-Flight + OSL Ban): " << ( gate1.passed ? "PASS" : "FAIL" )
			<< " oslViolations=" << gate1.oslViolations.size()
			<< " graphErrors=" << gate1.graphDiagnostics.errorCount() << '\n';
		oss << "  Gate 2 (Metal 3.1 + #line Remap): " << ( gate2.passed ? "PASS" : "FAIL" )
			<< " errors=" << gate2.collapsedErrorCount << " warnings=" << gate2.rawWarningCount << '\n';
		oss << "  Gate 3 (White-Furnace/Helmholtz/Fuzz): " << ( gate3.passed ? "PASS" : "FAIL" )
			<< " maxAlbedo=" << std::setprecision( 4 ) << gate3.whiteFurnaceMaxAlbedo
			<< " helmholtzMaxErr=" << std::scientific << std::setprecision( 2 ) << gate3.helmholtzMaxAbsError
			<< " fuzzNaNs=" << gate3.cornerCounters.nanCount << '\n';
		oss << "  Gate 4 (CPU<->Metal Parity): " << ( gate4.passed ? "PASS" : "FAIL" )
			<< " scanned=" << gate4.elementsVerified << " maxAbsErr=" << std::scientific << std::setprecision( 2 )
			<< gate4.maxOverallAbsErr << '\n';
		oss << "  Gate 5 (Apple Silicon TBDR Budget): " << ( gate5.passed ? "PASS" : "FAIL" )
			<< " grade=" << gate5.metrics.rooflineGrade << " imgblk=" << gate5.metrics.imageblockMemoryBytes
			<< "B tex=" << gate5.metrics.textureBindingCount << '\n';
		oss << "  Gate 6 (LookDev 6-Preset Perceptual): " << ( gate6.passed ? "PASS" : "FAIL" )
			<< " worstDE00=" << std::fixed << std::setprecision( 3 ) << gate6.worstCiede2000Mean
			<< " worstSSIM=" << std::setprecision( 4 ) << gate6.worstSsim << " worstFLIP=" << gate6.worstFlipMean
			<< '\n';
		oss << "  Gate 7 (Binding Provenance + Canary): " << ( gate7.passed ? "PASS" : "FAIL" )
			<< " bound=" << gate7.verifiedBoundCount << "/" << gate7.totalExpectedBindings
			<< " canaryCaught=" << ( gate7.omissionCanaryCaughtOmission ? "true" : "false" ) << '\n';
		return oss.str();
	}

	// Strict RFC 8259 JSON export (never emits raw NaN/Inf literals).
	[[nodiscard]] std::string toJson() const {
		std::ostringstream oss;
		oss << "{\n";
		oss << "  \"schema_version\": 1,\n";
		oss << "  \"all_passed\": " << ( allPassed ? "true" : "false" ) << ",\n";
		oss << "  \"disabled_bypass\": " << ( disabledBypass ? "true" : "false" ) << ",\n";
		oss << "  \"total_elapsed_ms\": " << checker_detail::formatSafeJsonFloat( totalElapsedMs ) << ",\n";
		oss << "  \"gate1_preflight\": {\n";
		oss << "    \"passed\": " << ( gate1.passed ? "true" : "false" ) << ",\n";
		oss << "    \"elapsed_ms\": " << checker_detail::formatSafeJsonFloat( gate1.elapsedMs ) << ",\n";
		oss << "    \"osl_violation_count\": " << gate1.oslViolations.size() << ",\n";
		oss << "    \"graph_error_count\": " << gate1.graphDiagnostics.errorCount() << ",\n";
		oss << "    \"nodes_visited\": " << gate1.nodesVisited << ",\n";
		oss << "    \"max_nesting_depth\": " << gate1.maxNestingDepthSeen << "\n";
		oss << "  },\n";
		oss << "  \"gate2_metal_compile\": {\n";
		oss << "    \"passed\": " << ( gate2.passed ? "true" : "false" ) << ",\n";
		oss << "    \"elapsed_ms\": " << checker_detail::formatSafeJsonFloat( gate2.compileElapsedMs ) << ",\n";
		oss << "    \"raw_errors\": " << gate2.rawErrorCount << ",\n";
		oss << "    \"collapsed_errors\": " << gate2.collapsedErrorCount << ",\n";
		oss << "    \"raw_warnings\": " << gate2.rawWarningCount << ",\n";
		oss << "    \"warnings_promoted_to_error\": " << ( gate2.warningsPromotedToError ? "true" : "false" ) << "\n";
		oss << "  },\n";
		oss << "  \"gate3_physics_fuzz\": {\n";
		oss << "    \"passed\": " << ( gate3.passed ? "true" : "false" ) << ",\n";
		oss << "    \"white_furnace_passed\": " << ( gate3.whiteFurnacePassed ? "true" : "false" ) << ",\n";
		oss << "    \"white_furnace_max_albedo\": " << checker_detail::formatSafeJsonFloat( gate3.whiteFurnaceMaxAlbedo )
			<< ",\n";
		oss << "    \"helmholtz_passed\": " << ( gate3.helmholtzPassed ? "true" : "false" ) << ",\n";
		oss << "    \"helmholtz_max_abs_err\": " << checker_detail::formatSafeJsonFloat( gate3.helmholtzMaxAbsError )
			<< ",\n";
		oss << "    \"corner_fuzz_passed\": " << ( gate3.cornerFuzzPassed ? "true" : "false" ) << ",\n";
		oss << "    \"corner_nan_count\": " << gate3.cornerCounters.nanCount << ",\n";
		oss << "    \"corner_inf_count\": " << gate3.cornerCounters.infCount << ",\n";
		oss << "    \"corner_negative_count\": " << gate3.cornerCounters.negativeRadianceCount << "\n";
		oss << "  },\n";
		oss << "  \"gate4_parity\": {\n";
		oss << "    \"passed\": " << ( gate4.passed ? "true" : "false" ) << ",\n";
		oss << "    \"elements_verified\": " << gate4.elementsVerified << ",\n";
		oss << "    \"max_abs_err\": " << checker_detail::formatSafeJsonFloat( gate4.maxOverallAbsErr ) << "\n";
		oss << "  },\n";
		oss << "  \"gate5_tbdr_budget\": {\n";
		oss << "    \"passed\": " << ( gate5.passed ? "true" : "false" ) << ",\n";
		oss << "    \"thread_execution_width\": " << gate5.metrics.threadExecutionWidth << ",\n";
		oss << "    \"max_total_threads_per_threadgroup\": " << gate5.metrics.maxTotalThreadsPerThreadgroup << ",\n";
		oss << "    \"imageblock_bytes\": " << gate5.metrics.imageblockMemoryBytes << ",\n";
		oss << "    \"texture_bindings\": " << gate5.metrics.textureBindingCount << ",\n";
		oss << "    \"roofline_grade\": \"" << gate5.metrics.rooflineGrade << "\"\n";
		oss << "  },\n";
		oss << "  \"gate6_lookdev\": {\n";
		oss << "    \"passed\": " << ( gate6.passed ? "true" : "false" ) << ",\n";
		oss << "    \"worst_ciede2000_mean\": " << checker_detail::formatSafeJsonFloat( gate6.worstCiede2000Mean )
			<< ",\n";
		oss << "    \"worst_ssim\": " << checker_detail::formatSafeJsonFloat( gate6.worstSsim ) << ",\n";
		oss << "    \"worst_flip_mean\": " << checker_detail::formatSafeJsonFloat( gate6.worstFlipMean ) << ",\n";
		oss << "    \"total_nan_pixels\": " << gate6.totalNanPixels << "\n";
		oss << "  },\n";
		oss << "  \"gate7_binding_provenance\": {\n";
		oss << "    \"passed\": " << ( gate7.passed ? "true" : "false" ) << ",\n";
		oss << "    \"expected_bindings\": " << gate7.totalExpectedBindings << ",\n";
		oss << "    \"verified_bound\": " << gate7.verifiedBoundCount << ",\n";
		oss << "    \"defect_count\": " << gate7.defects.size() << ",\n";
		oss << "    \"omission_canary_executed\": " << ( gate7.omissionCanaryExecuted ? "true" : "false" ) << ",\n";
		oss << "    \"omission_canary_caught\": " << ( gate7.omissionCanaryCaughtOmission ? "true" : "false" ) << "\n";
		oss << "  }\n";
		oss << "}\n";
		return oss.str();
	}
};

// ============================================================================
// Runtime Metal 3.1 Compiler Helper for OrraShaderChecker.metal
// ============================================================================

#ifdef __OBJC__
[[nodiscard]] inline id<MTLLibrary> compileShaderCheckerMetalLibrary(
	id<MTLDevice> device, std::string& outError,
	std::string_view headerRelPath = "Engine/Shaders/OrraShaderChecker.h",
	std::string_view metalRelPath = "Engine/Shaders/OrraShaderChecker.metal" ) {
	outError.clear();
	if ( device == nil ) {
		outError = "MTLDevice is nil";
		return nil;
	}
	std::string headerSrc;
	std::string metalSrc;
	if ( !checker_detail::readTextFromWorkspaceCandidates( headerRelPath, headerSrc ) ) {
		outError = std::string( "Failed to read checker header: " ) + std::string( headerRelPath );
		return nil;
	}
	if ( !checker_detail::readTextFromWorkspaceCandidates( metalRelPath, metalSrc ) ) {
		outError = std::string( "Failed to read checker metal source: " ) + std::string( metalRelPath );
		return nil;
	}
	if ( headerSrc.starts_with( "#pragma once" ) ) {
		const size_t nl = headerSrc.find( '\n' );
		if ( nl != std::string::npos ) {
			headerSrc.erase( 0u, nl + 1u );
		}
	}
	const std::string combined = headerSrc + "\n#line 1\n" + metalSrc + "\n";

	MTLCompileOptions* opts = [MTLCompileOptions new];
	opts.languageVersion = MTLLanguageVersion3_1;
#if defined( __MAC_15_0 )
	if ( @available( macOS 15.0, * ) ) {
		opts.mathMode = MTLMathModeSafe;
		opts.mathFloatingPointFunctions = MTLMathFloatingPointFunctionsPrecise;
	}
#endif
	NSString* nsSrc = [[NSString alloc] initWithBytes:combined.data()
											   length:combined.size()
											 encoding:NSUTF8StringEncoding];
	NSError* err = nil;
	id<MTLLibrary> lib = [device newLibraryWithSource:nsSrc options:opts error:&err];
	if ( lib == nil ) {
		outError = ( err != nil && err.localizedDescription != nil && err.localizedDescription.UTF8String != nullptr )
					   ? std::string( err.localizedDescription.UTF8String )
					   : std::string( "Unknown Metal 3.1 shader compilation error" );
	}
	return lib;
}
#endif // __OBJC__

// ============================================================================
// OrraShaderChecker — Complete 7-Gate Verification Pipeline
// ============================================================================

class OrraShaderChecker {
	OrraShaderCheckerConfig cfg_{};
#ifdef __OBJC__
	struct CheckerPsoCache {
		id<MTLDevice> device = nil;
		id<MTLLibrary> library = nil;
		id<MTLComputePipelineState> wfPso = nil;
		id<MTLComputePipelineState> hhPso = nil;
		id<MTLComputePipelineState> cfPso = nil;
		id<MTLComputePipelineState> parityPso = nil;
		id<MTLComputePipelineState> spherePso = nil;
		id<MTLComputePipelineState> cmpPso = nil;
	};
	mutable CheckerPsoCache psoCache_{};

	id<MTLComputePipelineState> getOrBuildCheckerPso( id<MTLDevice> device, id<MTLLibrary> checkerLib,
													  NSString* fnName,
													  __strong id<MTLComputePipelineState>& slot ) const {
		if ( psoCache_.device != device || psoCache_.library != checkerLib ) {
			psoCache_.device = device;
			psoCache_.library = checkerLib;
			psoCache_.wfPso = nil;
			psoCache_.hhPso = nil;
			psoCache_.cfPso = nil;
			psoCache_.parityPso = nil;
			psoCache_.spherePso = nil;
			psoCache_.cmpPso = nil;
		}
		if ( slot != nil ) {
			return slot;
		}
		id<MTLFunction> fn = [checkerLib newFunctionWithName:fnName];
		if ( fn == nil ) {
			return nil;
		}
		NSError* err = nil;
		slot = [device newComputePipelineStateWithFunction:fn error:&err];
		return slot;
	}
#endif

	void scanAstNodeRecursive( const ShaderGraphNode& node, const std::string& graphName,
							   const std::string& defaultDcc, const std::string& defaultFile,
							   const std::string& parentPath, uint32_t depth, Gate1PreFlightReport& report ) const {
		++report.nodesVisited;
		report.maxNestingDepthSeen = std::max( report.maxNestingDepthSeen, depth );

		const std::string nodeLabel = node.nodeId.empty() ? node.nodeType : node.nodeId;
		const std::string curPath = parentPath.empty() ? nodeLabel : ( parentPath + " -> " + nodeLabel );
		const std::string dcc = node.dccOrigin.empty() ? defaultDcc : node.dccOrigin;
		const std::string file = node.sourceFile.empty() ? defaultFile : node.sourceFile;

		if ( depth > cfg_.maxNestedNodeDepth ) {
			OslViolationFinding f{};
			f.graphName = graphName;
			f.dccOrigin = dcc;
			f.nodeId = node.nodeId;
			f.nodeType = node.nodeType;
			f.nestedPath = curPath;
			f.file = file;
			f.line = node.sourceLine;
			f.nestingDepth = depth;
			f.message = "Shader graph nesting depth (" + std::to_string( depth ) +
						") exceeds configured max_nested_node_depth (" + std::to_string( cfg_.maxNestedNodeDepth ) +
						")";
			f.fixHint = "Flatten nested shader node groups or raise max_nested_node_depth in config";
			report.oslViolations.push_back( std::move( f ) );
			return;
		}

		const bool blenderViolation =
			cfg_.rejectBlenderOslNodes &&
			( checker_detail::isBlenderOslToken( node.nodeType ) ||
			  checker_detail::isBlenderOslToken( node.scriptPayload ) );
		const bool mayaViolation =
			cfg_.rejectMayaOslNodes &&
			( checker_detail::isMayaOslToken( node.nodeType ) ||
			  checker_detail::isMayaOslToken( node.scriptPayload ) );

		if ( blenderViolation || mayaViolation ) {
			OslViolationFinding f{};
			f.graphName = graphName;
			f.dccOrigin = blenderViolation ? ( dcc.empty() ? std::string( "blender" ) : dcc )
										   : ( dcc.empty() ? std::string( "maya" ) : dcc );
			f.nodeId = node.nodeId;
			f.nodeType = node.nodeType;
			f.nestedPath = curPath;
			f.file = file;
			f.line = node.sourceLine;
			f.nestingDepth = depth;
			f.message = "Forbidden OSL script node '" + node.nodeType + "' detected at nested path '" + curPath +
						"' (depth=" + std::to_string( depth ) + ", dcc=" + f.dccOrigin +
						"); OSL forces CPU fallback and breaks native Metal 3.1 graph generation";
			f.fixHint = "Replace '" + node.nodeType + "' at '" + curPath +
						"' with native GPU math/BSDF/texture shader nodes";
			report.oslViolations.push_back( std::move( f ) );
		}

		for ( const ShaderGraphNode& child : node.nestedChildren ) {
			scanAstNodeRecursive( child, graphName, dcc, file, curPath, depth + 1u, report );
		}
	}

	void scanJsonValueForOslRecursive( const engine::core::ConfigValue& val, const std::string& graphName,
									   const std::string& defaultDcc, const std::string& sourceFile,
									   const std::string& path, uint32_t depth, Gate1PreFlightReport& report ) const {
		++report.nodesVisited;
		report.maxNestingDepthSeen = std::max( report.maxNestingDepthSeen, depth );

		if ( depth > cfg_.maxNestedNodeDepth ) {
			OslViolationFinding f{};
			f.graphName = graphName;
			f.dccOrigin = defaultDcc;
			f.nodeId = path;
			f.nodeType = "<max_depth_exceeded>";
			f.nestedPath = path;
			f.file = sourceFile;
			f.line = val.line();
			f.nestingDepth = depth;
			f.message = "Serialized shader graph JSON nesting exceeded max_nested_node_depth (" +
						std::to_string( cfg_.maxNestedNodeDepth ) + ")";
			f.fixHint = "Flatten shader node group nesting in '" + sourceFile + "'";
			report.oslViolations.push_back( std::move( f ) );
			return;
		}

		if ( val.isString() ) {
			const std::string& s = val.asString();
			const bool bHit = cfg_.rejectBlenderOslNodes && checker_detail::isBlenderOslToken( s );
			const bool mHit = cfg_.rejectMayaOslNodes && checker_detail::isMayaOslToken( s );
			if ( bHit || mHit ) {
				OslViolationFinding f{};
				f.graphName = graphName;
				f.dccOrigin = bHit ? std::string( "blender" ) : std::string( "maya" );
				f.nodeId = path;
				f.nodeType = s;
				f.nestedPath = path;
				f.file = sourceFile;
				f.line = val.line();
				f.nestingDepth = depth;
				f.message = "Forbidden OSL token '" + s + "' found in serialized shader graph at '" + path + "'";
				f.fixHint = "Eliminate OSL node '" + s + "' from nested shader graph '" + graphName + "'";
				report.oslViolations.push_back( std::move( f ) );
			}
			return;
		}

		if ( val.isArray() ) {
			const auto& arr = val.asArray();
			for ( size_t i = 0u; i < arr.size(); ++i ) {
				scanJsonValueForOslRecursive( arr[i], graphName, defaultDcc, sourceFile,
											  path + "[" + std::to_string( i ) + "]", depth + 1u, report );
			}
			return;
		}

		if ( val.isObject() ) {
			const auto& obj = val.asObject();
			std::string nodeLabel;
			if ( const auto* nameVal = obj.find( "name" ); nameVal != nullptr && nameVal->isString() ) {
				nodeLabel = nameVal->asString();
			} else if ( const auto* idVal = obj.find( "id" ); idVal != nullptr && idVal->isString() ) {
				nodeLabel = idVal->asString();
			}
			const std::string curPath =
				nodeLabel.empty() ? path : ( path.empty() ? nodeLabel : ( path + " -> " + nodeLabel ) );
			for ( size_t i = 0u; i < obj.size(); ++i ) {
				const auto& m = obj.memberAt( i );
				const std::string memberPath = curPath.empty() ? m.key : ( curPath + "." + m.key );
				const bool keyBHit = cfg_.rejectBlenderOslNodes && checker_detail::isBlenderOslToken( m.key );
				const bool keyMHit = cfg_.rejectMayaOslNodes && checker_detail::isMayaOslToken( m.key );
				if ( keyBHit || keyMHit ) {
					OslViolationFinding f{};
					f.graphName = graphName;
					f.dccOrigin = keyBHit ? std::string( "blender" ) : std::string( "maya" );
					f.nodeId = memberPath;
					f.nodeType = m.key;
					f.nestedPath = memberPath;
					f.file = sourceFile;
					f.line = m.value.line();
					f.nestingDepth = depth + 1u;
					f.message = "Forbidden OSL key '" + m.key + "' found in serialized shader graph at '" +
								memberPath + "'";
					f.fixHint = "Eliminate OSL node/property '" + m.key + "' from nested shader graph '" +
								graphName + "'";
					report.oslViolations.push_back( std::move( f ) );
				}
				scanJsonValueForOslRecursive( m.value, graphName, defaultDcc, sourceFile, memberPath, depth + 1u,
											  report );
			}
		}
	}

	// Re-roots missing-symbol compiler diagnostics back to the original feature + file:line that owns
	// the deleted helper symbol and collapses all downstream call-site cascades into 1 root diagnostic.
	[[nodiscard]] engine::build::FeatureGraphDiagnosticReport
	collapseAndRootCauseRemap( std::string_view rawCompilerOutput,
							   const engine::build::ResolvedFeatureBundle& bundle ) const {
		engine::build::FeatureShaderGraphConfig fsgCfg{};
		fsgCfg.deduplicateCascadedDiagnostics = true;
		engine::build::DiagnosticRemapper remapper( fsgCfg );
		engine::build::FeatureGraphDiagnosticReport initial =
			remapper.remapMetalCompilerOutput( rawCompilerOutput, bundle );

		engine::build::FeatureGraphDiagnosticReport collapsed{};
		collapsed.totalRawCount = initial.totalRawCount;
		collapsed.deduplicatedCount = initial.deduplicatedCount;
		collapsed.truncatedByMaxDiagnostics = initial.truncatedByMaxDiagnostics;

		std::unordered_map<std::string, size_t> rootedMissingSymIdx;

		for ( auto& d : initial.diagnostics ) {
			const bool missingSym = engine::build::fsg_detail::isMissingSymbolCompilerMessage( d.rawMessage );
			if ( missingSym && !d.symbol.empty() ) {
				const auto ownerIt = bundle.symbolToOwnerFeature.find( d.symbol );
				if ( ownerIt != bundle.symbolToOwnerFeature.end() ) {
					const std::string& ownerFeature = ownerIt->second;
					const std::string callerFeature = d.feature;

					if ( const auto existingIt = rootedMissingSymIdx.find( d.symbol );
						 existingIt != rootedMissingSymIdx.end() ) {
						auto& root = collapsed.diagnostics[existingIt->second];
						++root.collapsedCascadeCount;
						++collapsed.deduplicatedCount;
						if ( callerFeature != ownerFeature ) {
							engine::build::fsg_detail::appendUniqueSorted( root.dependentFeatures, callerFeature );
						}
						continue;
					}

					d.feature = ownerFeature;
					if ( const auto origIt = bundle.featureOrigins.find( ownerFeature );
						 origIt != bundle.featureOrigins.end() ) {
						d.file = origIt->second.first;
						d.line = origIt->second.second;
						d.column = 1u;
					}
					if ( const auto revIt = bundle.reverseDependents.find( ownerFeature );
						 revIt != bundle.reverseDependents.end() ) {
						for ( const auto& dep : revIt->second ) {
							engine::build::fsg_detail::appendUniqueSorted( d.dependentFeatures, dep );
						}
					}
					if ( callerFeature != ownerFeature ) {
						engine::build::fsg_detail::appendUniqueSorted( d.dependentFeatures, callerFeature );
					}
					d.fixHint = "Root cause: helper symbol '" + d.symbol + "' belongs to feature '" + ownerFeature +
								"' (" + d.file + ":" + std::to_string( d.line ) +
								") and is missing its body; restore it to fix all dependent features";
					rootedMissingSymIdx.emplace( d.symbol, collapsed.diagnostics.size() );
					collapsed.diagnostics.push_back( std::move( d ) );
					continue;
				}
			}
			collapsed.diagnostics.push_back( std::move( d ) );
		}

		return collapsed;
	}

	[[nodiscard]] static std::vector<BindingProvenanceDefect>
	auditBindingTables( std::span<const ShaderBindingRecord> expectedBindings,
						std::span<const ShaderBindingRecord> reflectedBindings,
						std::span<const ShaderBindingRecord> liveDispatchedBindings, uint32_t& outVerifiedBound ) {
		std::vector<BindingProvenanceDefect> defects;
		outVerifiedBound = 0u;

		auto matchesSlotKind = []( const ShaderBindingRecord& a, const ShaderBindingRecord& b ) noexcept -> bool {
			if ( a.kind != b.kind || a.slotIndex != b.slotIndex ) {
				return false;
			}
			if ( !a.stageName.empty() && !b.stageName.empty() && a.stageName != b.stageName ) {
				return false;
			}
			return true;
		};

		for ( const auto& exp : expectedBindings ) {
			const ShaderBindingRecord* reflMatch = nullptr;
			for ( const auto& rb : reflectedBindings ) {
				if ( matchesSlotKind( exp, rb ) || ( !exp.name.empty() && exp.name == rb.name && exp.kind == rb.kind ) ) {
					reflMatch = &rb;
					break;
				}
			}

			const ShaderBindingRecord* liveMatch = nullptr;
			for ( const auto& lb : liveDispatchedBindings ) {
				if ( matchesSlotKind( exp, lb ) || ( !exp.name.empty() && exp.name == lb.name && exp.kind == lb.kind ) ) {
					liveMatch = &lb;
					break;
				}
			}

			if ( exp.required && reflMatch == nullptr ) {
				BindingProvenanceDefect d{};
				d.defectClass = "OmittedAtCompile";
				d.bindingName = exp.name;
				d.slotIndex = exp.slotIndex;
				d.kind = exp.kind;
				d.message = "Required " + std::string( shaderBindingKindName( exp.kind ) ) + " binding '" + exp.name +
							"' at slot " + std::to_string( exp.slotIndex ) +
							" was declared in shader manifest but omitted in compiled reflection";
				d.fixHint = "Ensure '" + exp.name + "' is referenced by the shader entry point and not dead-stripped";
				defects.push_back( std::move( d ) );
				continue;
			}

			if ( reflMatch != nullptr && !reflMatch->activeInShader && exp.required ) {
				BindingProvenanceDefect d{};
				d.defectClass = "DeclaredButUnused";
				d.bindingName = exp.name;
				d.slotIndex = exp.slotIndex;
				d.kind = exp.kind;
				d.message = "Required binding '" + exp.name + "' (slot " + std::to_string( exp.slotIndex ) +
							") is inactive/unused in compiled Metal shader";
				d.fixHint = "Consume '" + exp.name + "' in shader evaluation or remove dead binding declaration";
				defects.push_back( std::move( d ) );
			}

			if ( reflMatch != nullptr && exp.kind == ShaderBindingKind::Buffer && exp.expectedStrideBytes > 0u &&
				 reflMatch->expectedStrideBytes > 0u && reflMatch->expectedStrideBytes != exp.expectedStrideBytes ) {
				BindingProvenanceDefect d{};
				d.defectClass = "StrideMismatch";
				d.bindingName = exp.name;
				d.slotIndex = exp.slotIndex;
				d.kind = exp.kind;
				d.message = "Buffer binding '" + exp.name + "' stride mismatch: expected " +
							std::to_string( exp.expectedStrideBytes ) + " B, compiled reflection reports " +
							std::to_string( reflMatch->expectedStrideBytes ) + " B";
				d.fixHint = "Align host POD struct size with Metal shader buffer struct definition";
				defects.push_back( std::move( d ) );
			}

			if ( exp.required && liveMatch == nullptr ) {
				BindingProvenanceDefect d{};
				d.defectClass = "CompiledButUnbound";
				d.bindingName = exp.name;
				d.slotIndex = exp.slotIndex;
				d.kind = exp.kind;
				d.message = "Required " + std::string( shaderBindingKindName( exp.kind ) ) + " binding '" + exp.name +
							"' at slot " + std::to_string( exp.slotIndex ) +
							" is active in compiled shader but UNBOUND in live dispatch table (silent data omission!)";
				d.fixHint = "Bind '" + exp.name + "' to slot " + std::to_string( exp.slotIndex ) +
							" before encoding dispatch";
				defects.push_back( std::move( d ) );
				continue;
			}

			if ( liveMatch != nullptr && liveMatch->overwrittenDownstream ) {
				BindingProvenanceDefect d{};
				d.defectClass = "OverriddenDownstream";
				d.bindingName = exp.name;
				d.slotIndex = exp.slotIndex;
				d.kind = exp.kind;
				d.message = "Binding '" + exp.name + "' at slot " + std::to_string( exp.slotIndex ) +
							" was clobbered/overwritten downstream before draw/dispatch";
				d.fixHint = "Protect slot " + std::to_string( exp.slotIndex ) + " from downstream binding overwrites";
				defects.push_back( std::move( d ) );
				continue;
			}

			if ( liveMatch != nullptr ) {
				++outVerifiedBound;
			}
		}

		return defects;
	}

	[[nodiscard]] static LookDevPerceptualMetricsPod
	reduceLookDevMetrics( uint32_t presetIdx, std::span<const simd_float4> perPixel,
						  std::span<const simd_float4> baselineImg, std::span<const simd_float4> candidateImg,
						  const OrraShaderCheckerConfig& cfg ) noexcept {
		LookDevPerceptualMetricsPod m{};
		m.presetIndex = presetIdx;

		double sumDe00 = 0.0;
		float maxDe00 = 0.0f;
		double sumSsim = 0.0;
		double sumFlip = 0.0;
		float maxFlip = 0.0f;
		double sumMse = 0.0;
		uint32_t validPixels = 0u;
		uint32_t nanPixels = 0u;

		const size_t n = perPixel.size();
		for ( size_t i = 0u; i < n; ++i ) {
			const simd_float4 px = perPixel[i];
			if ( px.w < 0.5f ) {
				continue;
			}
			++validPixels;
			if ( px.w > 1.5f || !std::isfinite( px.x ) || !std::isfinite( px.y ) || !std::isfinite( px.z ) ) {
				++nanPixels;
				continue;
			}
			sumDe00 += static_cast<double>( px.x );
			maxDe00 = std::max( maxDe00, px.x );
			sumSsim += static_cast<double>( px.y );
			sumFlip += static_cast<double>( px.z );
			maxFlip = std::max( maxFlip, px.z );

			if ( i < baselineImg.size() && i < candidateImg.size() ) {
				const simd_float4 b = baselineImg[i];
				const simd_float4 c = candidateImg[i];
				const double dr = static_cast<double>( b.x ) - static_cast<double>( c.x );
				const double dg = static_cast<double>( b.y ) - static_cast<double>( c.y );
				const double db = static_cast<double>( b.z ) - static_cast<double>( c.z );
				sumMse += ( dr * dr + dg * dg + db * db ) / 3.0;
			}
		}

		m.spherePixelCount = validPixels;
		m.nanPixelCount = nanPixels;
		const uint32_t finiteCount = ( validPixels > nanPixels ) ? ( validPixels - nanPixels ) : 0u;
		if ( finiteCount > 0u ) {
			const double inv = 1.0 / static_cast<double>( finiteCount );
			m.ciede2000Mean = static_cast<float>( sumDe00 * inv );
			m.ciede2000Max = maxDe00;
			m.ssim = static_cast<float>( sumSsim * inv );
			m.flipMean = static_cast<float>( sumFlip * inv );
			m.flipMax = maxFlip;
			const double mse = sumMse * inv;
			m.psnrDb = ( mse <= 1.0e-12 ) ? 100.0f : static_cast<float>( 10.0 * std::log10( 1.0 / mse ) );
		} else {
			m.ciede2000Mean = 100.0f;
			m.ciede2000Max = 100.0f;
			m.ssim = 0.0f;
			m.flipMean = 1.0f;
			m.flipMax = 1.0f;
			m.psnrDb = 0.0f;
		}

		const bool ok = ( nanPixels == 0u ) && ( validPixels > 0u ) &&
						( m.ciede2000Mean <= cfg.lookdevMaxCiede2000Mean ) && ( m.ssim >= cfg.lookdevMinSsim ) &&
						( m.flipMean <= cfg.lookdevMaxFlipMean );
		m.passed = ok ? 1u : 0u;
		return m;
	}

public:
	explicit OrraShaderChecker( const OrraShaderCheckerConfig& cfg = {} ) noexcept : cfg_( cfg ) {}

	void configure( const OrraShaderCheckerConfig& cfg ) noexcept { cfg_ = cfg; }
	[[nodiscard]] const OrraShaderCheckerConfig& config() const noexcept { return cfg_; }

	// ========================================================================
	// Gate 1: < 1 ms Pre-Flight Provenance, FeatureGraph Link & Recursive OSL Ban
	// ========================================================================

	[[nodiscard]] Gate1PreFlightReport
	runGate1PreFlight( const engine::build::FeatureCartridgeRegistry& registry,
					   std::span<const std::string> selectedFeatures,
					   const engine::build::FeatureValidationEnvironment& env = {},
					   std::span<const ShaderGraphDocument> shaderGraphs = {},
					   std::span<const engine::build::HeaderHygieneInput> headerInputs = {} ) const {
		Gate1PreFlightReport report{};
		if ( !cfg_.enabled ) {
			report.passed = true;
			return report;
		}

		const uint64_t t0Ns = engine::build::detail::monotonicNowNs();

		// 1A. Recursive OSL rejection across Blender & Maya nested node groups/compounds.
		for ( const ShaderGraphDocument& doc : shaderGraphs ) {
			for ( const ShaderGraphNode& root : doc.rootNodes ) {
				scanAstNodeRecursive( root, doc.graphName, doc.dccOrigin, doc.sourceFile, {}, 0u, report );
			}
			if ( !doc.rawSerializedJson.empty() ) {
				auto parsed = engine::core::parseConfigJson( doc.rawSerializedJson, doc.sourceFile );
				if ( parsed ) {
					scanJsonValueForOslRecursive( parsed.value(), doc.graphName, doc.dccOrigin, doc.sourceFile,
												  doc.graphName, 0u, report );
				} else {
					OslViolationFinding f{};
					f.graphName = doc.graphName;
					f.dccOrigin = doc.dccOrigin;
					f.nodeId = "<json_parse>";
					f.nodeType = "<invalid_json>";
					f.nestedPath = doc.graphName;
					f.file = doc.sourceFile;
					f.line = parsed.error().line;
					f.message = "Failed to parse serialized shader graph JSON: " + parsed.error().format();
					f.fixHint = "Fix RFC 8259 JSON syntax in exported shader graph";
					report.oslViolations.push_back( std::move( f ) );
				}
			}
		}

		// Also scan registered cartridge shaderSource text for embedded OSL script node tokens
		// across BOTH directly selected features AND all resolved transitive dependencies!
		std::unordered_set<std::string> scannedCartridges;
		auto scanCartridgeSourceForOsl = [&]( const std::string& fid ) {
			if ( !scannedCartridges.insert( fid ).second ) {
				return;
			}
			if ( const auto* spec = registry.find( fid ) ) {
				if ( checker_detail::containsForbiddenOslSourceText( spec->shaderSource, cfg_.rejectBlenderOslNodes,
																	 cfg_.rejectMayaOslNodes ) ) {
					OslViolationFinding f{};
					f.graphName = spec->featureId;
					f.dccOrigin = "cartridge";
					f.nodeId = spec->featureId;
					f.nodeType = "embedded_osl_reference";
					f.nestedPath = spec->featureId;
					f.file = spec->sourceFile;
					f.line = spec->sourceLine;
					f.message = "Cartridge '" + spec->featureId +
								"' contains forbidden OSL script node reference in shaderSource";
					f.fixHint = "Replace OSL script references with native Metal 3.1 shader nodes";
					report.oslViolations.push_back( std::move( f ) );
				}
			}
		};
		for ( const std::string& fid : selectedFeatures ) {
			scanCartridgeSourceForOsl( fid );
		}

		// 1B. Transitive closure, lexical helper-body verification, ODR, slot & config audit.
		engine::build::FeatureShaderGraphConfig fsgCfg{};
		fsgCfg.strictSymbolBodyVerification = true;
		fsgCfg.strictSlotCollisionCheck = true;
		fsgCfg.deduplicateCascadedDiagnostics = true;
		engine::build::FeatureGraphResolver resolver( fsgCfg );

		auto resolved = resolver.resolve( registry, selectedFeatures, env );
		if ( resolved ) {
			report.resolvedBundle = std::move( resolved ).value();
			for ( const std::string& fid : report.resolvedBundle->resolvedTopoOrder ) {
				scanCartridgeSourceForOsl( fid );
			}
		} else {
			report.graphDiagnostics = std::move( resolved ).error();
		}

		// 1C. Optional tri-mode header hygiene scan.
		if ( !headerInputs.empty() ) {
			engine::build::HeaderHygieneScanner scanner( fsgCfg );
			report.hygieneReport = scanner.scanFiles( headerInputs );
		}

		report.elapsedMs = static_cast<double>( engine::build::detail::monotonicNowNs() - t0Ns ) * 1e-6;
		report.passed = report.oslViolations.empty() && !report.graphDiagnostics.hasErrors() &&
						report.hygieneReport.clean() && report.resolvedBundle.has_value();
		return report;
	}

	// ========================================================================
	// Gate 2: Strict Metal 3.1 Compile + Bidirectional #line Root-Cause Remapper
	// ========================================================================

	[[nodiscard]] Gate2CompileReport
	runGate2RemapOnly( std::string_view rawCompilerOutput, const engine::build::ResolvedFeatureBundle& bundle ) const {
		Gate2CompileReport rep{};
		if ( !cfg_.enabled ) {
			rep.passed = true;
			return rep;
		}
		rep.rawCompilerOutput = std::string( rawCompilerOutput );
		rep.remappedDiagnostics = collapseAndRootCauseRemap( rawCompilerOutput, bundle );
		rep.rawErrorCount = rep.remappedDiagnostics.totalRawCount;
		for ( const auto& d : rep.remappedDiagnostics.diagnostics ) {
			if ( d.severity == engine::build::FeatureGraphDiagnosticSeverity::Error ) {
				++rep.collapsedErrorCount;
			} else if ( d.severity == engine::build::FeatureGraphDiagnosticSeverity::Warning ) {
				++rep.rawWarningCount;
			}
		}
		if ( cfg_.strictMetalWarningsAsErrors && rep.rawWarningCount > 0u ) {
			rep.warningsPromotedToError = true;
		}
		rep.diagnosticsJson = engine::build::DiagnosticRemapper::formatJson( rep.remappedDiagnostics );
		rep.passed = ( rep.collapsedErrorCount == 0u ) && !rep.warningsPromotedToError;
		return rep;
	}

#ifdef __OBJC__
	[[nodiscard]] Gate2CompileReport
	runGate2MetalCompile( id<MTLDevice> device, const engine::build::ResolvedFeatureBundle& bundle,
						  std::string_view entryPointName,
						  const std::unordered_map<std::string, engine::build::FeatureFunctionConstantValue>&
							  constantOverrides = {} ) const {
		Gate2CompileReport rep{};
		if ( !cfg_.enabled ) {
			rep.passed = true;
			return rep;
		}
		if ( device == nil ) {
			rep.passed = false;
			rep.rawErrorCount = 1u;
			rep.collapsedErrorCount = 1u;
			rep.rawCompilerOutput = "MTLDevice is nil";
			return rep;
		}

		const uint64_t t0Ns = engine::build::detail::monotonicNowNs();

		MTLCompileOptions* opts = [MTLCompileOptions new];
		opts.languageVersion = MTLLanguageVersion3_1;
#if defined( __MAC_15_0 )
		if ( @available( macOS 15.0, * ) ) {
			opts.mathMode = cfg_.useSafeMathMode ? MTLMathModeSafe : MTLMathModeFast;
			opts.mathFloatingPointFunctions = MTLMathFloatingPointFunctionsPrecise;
		}
#endif
		// Enforce strict compiler warning diagnostics on Metal 3.1 runtime compilation without shifting
		// generated line numbers (MTLCompileOptions does not expose -Wall/-Werror CLI flags).
		std::string compileSource = bundle.composedMetalSource;
		{
			const std::string diagAction = cfg_.strictMetalWarningsAsErrors ? "error" : "warning";
			const std::string pragmas =
				" _Pragma(\"clang diagnostic " + diagAction + " \\\"-Wunused-variable\\\"\")" +
				" _Pragma(\"clang diagnostic " + diagAction + " \\\"-Wunused-value\\\"\")" +
				" _Pragma(\"clang diagnostic " + diagAction + " \\\"-Wuninitialized\\\"\")" +
				" _Pragma(\"clang diagnostic " + diagAction + " \\\"-Wreturn-type\\\"\")";
			const std::string_view usingAnchor = "using namespace metal;";
			const size_t usingPos = compileSource.find( usingAnchor );
			if ( usingPos != std::string::npos ) {
				compileSource.insert( usingPos + usingAnchor.size(), pragmas );
			} else {
				const std::string_view incAnchor = "#include <metal_stdlib>";
				const size_t incPos = compileSource.find( incAnchor );
				if ( incPos != std::string::npos ) {
					const size_t eol = compileSource.find( '\n', incPos );
					if ( eol != std::string::npos ) {
						const size_t nextLineNum =
							1u + static_cast<size_t>(
									 std::count( compileSource.begin(),
												 compileSource.begin() + static_cast<std::ptrdiff_t>( eol + 1u ),
												 '\n' ) );
						compileSource.insert( eol + 1u,
											  pragmas + "\n#line " + std::to_string( nextLineNum ) + "\n" );
					} else {
						compileSource += "\n" + pragmas + "\n";
					}
				} else {
					compileSource = pragmas + "\n#line 1\n" + compileSource;
				}
			}
		}

		NSString* nsSrc = [[NSString alloc] initWithBytes:compileSource.data()
												   length:compileSource.size()
												 encoding:NSUTF8StringEncoding];
		NSError* compileErr = nil;
		id<MTLLibrary> lib = [device newLibraryWithSource:nsSrc options:opts error:&compileErr];
		if ( compileErr != nil && compileErr.localizedDescription != nil &&
			 compileErr.localizedDescription.UTF8String != nullptr ) {
			rep.rawCompilerOutput = std::string( compileErr.localizedDescription.UTF8String );
		}

		if ( lib == nil ) {
			rep.remappedDiagnostics = collapseAndRootCauseRemap( rep.rawCompilerOutput, bundle );
			if ( !rep.remappedDiagnostics.hasErrors() ) {
				engine::build::FeatureGraphDiagnostic d{};
				d.severity = engine::build::FeatureGraphDiagnosticSeverity::Error;
				d.code = engine::build::FeatureGraphErrorCode::MetalCompileError;
				d.feature = bundle.resolvedTopoOrder.empty() ? std::string( "<bundle>" ) : bundle.resolvedTopoOrder.back();
				d.rawMessage = rep.rawCompilerOutput.empty() ? std::string( "Metal 3.1 compilation failed" )
															 : rep.rawCompilerOutput;
				d.fixHint = "Inspect Metal 3.1 diagnostics for '" + d.feature + "'";
				rep.remappedDiagnostics.diagnostics.push_back( std::move( d ) );
				++rep.remappedDiagnostics.totalRawCount;
			}
			if ( cfg_.strictMetalWarningsAsErrors ) {
				auto isPromotedWarningMessage = []( std::string_view msg ) noexcept -> bool {
					return msg.find( "[-Werror" ) != std::string_view::npos ||
						   msg.find( "[-W" ) != std::string_view::npos ||
						   msg.find( "unused variable" ) != std::string_view::npos ||
						   msg.find( "expression result unused" ) != std::string_view::npos ||
						   msg.find( "is uninitialized" ) != std::string_view::npos ||
						   msg.find( "may be uninitialized" ) != std::string_view::npos ||
						   msg.find( "non-void function does not return" ) != std::string_view::npos ||
						   msg.find( "control reaches end of non-void" ) != std::string_view::npos;
				};
				uint32_t promotedWarnCnt = 0u;
				for ( const auto& d : rep.remappedDiagnostics.diagnostics ) {
					if ( d.severity == engine::build::FeatureGraphDiagnosticSeverity::Warning ||
						 isPromotedWarningMessage( d.rawMessage ) ) {
						++promotedWarnCnt;
					}
				}
				if ( promotedWarnCnt == 0u &&
					 ( ( compileErr != nil && compileErr.code == MTLLibraryErrorCompileWarning ) ||
					   isPromotedWarningMessage( rep.rawCompilerOutput ) ) ) {
					promotedWarnCnt = 1u;
				}
				if ( promotedWarnCnt > 0u ) {
					rep.rawWarningCount = promotedWarnCnt;
					rep.warningsPromotedToError = true;
				}
			}
			rep.rawErrorCount = rep.remappedDiagnostics.totalRawCount;
			rep.collapsedErrorCount = static_cast<uint32_t>( rep.remappedDiagnostics.errorCount() );
			rep.diagnosticsJson = engine::build::DiagnosticRemapper::formatJson( rep.remappedDiagnostics );
			rep.compileElapsedMs = static_cast<double>( engine::build::detail::monotonicNowNs() - t0Ns ) * 1e-6;
			rep.passed = false;
			return rep;
		}

		// Enforce -Wall -Werror semantics on warnings emitted alongside a non-nil MTLLibrary.
		if ( !rep.rawCompilerOutput.empty() ||
			 ( compileErr != nil && compileErr.code == MTLLibraryErrorCompileWarning ) ) {
			auto warnRep = collapseAndRootCauseRemap( rep.rawCompilerOutput, bundle );
			uint32_t warnCnt = 0u;
			for ( auto& d : warnRep.diagnostics ) {
				if ( d.severity == engine::build::FeatureGraphDiagnosticSeverity::Warning ) {
					++warnCnt;
					if ( cfg_.strictMetalWarningsAsErrors ) {
						d.severity = engine::build::FeatureGraphDiagnosticSeverity::Error;
					}
				}
			}
			if ( warnCnt == 0u &&
				 ( ( compileErr != nil && compileErr.code == MTLLibraryErrorCompileWarning ) ||
				   rep.rawCompilerOutput.find( "warning:" ) != std::string::npos ||
				   rep.rawCompilerOutput.find( "Warning:" ) != std::string::npos ) ) {
				engine::build::FeatureGraphDiagnostic wd{};
				wd.severity = cfg_.strictMetalWarningsAsErrors
								  ? engine::build::FeatureGraphDiagnosticSeverity::Error
								  : engine::build::FeatureGraphDiagnosticSeverity::Warning;
				wd.code = engine::build::FeatureGraphErrorCode::MetalCompileError;
				wd.feature =
					bundle.resolvedTopoOrder.empty() ? std::string( "<bundle>" ) : bundle.resolvedTopoOrder.back();
				wd.rawMessage = rep.rawCompilerOutput.empty() ? std::string( "Metal 3.1 compiler warning" )
															  : rep.rawCompilerOutput;
				wd.fixHint = "Resolve Metal 3.1 compiler warning in '" + wd.feature + "'";
				warnRep.diagnostics.push_back( std::move( wd ) );
				++warnRep.totalRawCount;
				warnCnt = 1u;
			}
			rep.rawWarningCount = warnCnt;
			if ( cfg_.strictMetalWarningsAsErrors && warnCnt > 0u ) {
				rep.warningsPromotedToError = true;
				rep.remappedDiagnostics = std::move( warnRep );
				rep.collapsedErrorCount = static_cast<uint32_t>( rep.remappedDiagnostics.errorCount() );
				rep.diagnosticsJson = engine::build::DiagnosticRemapper::formatJson( rep.remappedDiagnostics );
				rep.compileElapsedMs = static_cast<double>( engine::build::detail::monotonicNowNs() - t0Ns ) * 1e-6;
				rep.passed = false;
				return rep;
			}
		}

		rep.library = lib;

		if ( !entryPointName.empty() ) {
			NSString* fnName = [[NSString alloc] initWithBytes:entryPointName.data()
														length:entryPointName.size()
													  encoding:NSUTF8StringEncoding];
			rep.unspecializedFunction = [lib newFunctionWithName:fnName];
			id<MTLFunction> fn = nil;
			if ( !bundle.activeFunctionConstants.empty() ) {
				MTLFunctionConstantValues* cv =
					engine::build::FeatureMetalRuntimeCompiler::buildFunctionConstantValues( bundle, constantOverrides );
				NSError* fnErr = nil;
				fn = [lib newFunctionWithName:fnName constantValues:cv error:&fnErr];
				if ( fn == nil ) {
					const std::string msg =
						( fnErr != nil && fnErr.localizedDescription != nil && fnErr.localizedDescription.UTF8String != nullptr )
							? std::string( fnErr.localizedDescription.UTF8String )
							: ( "Entry point function '" + std::string( entryPointName ) + "' specialization failed" );
					rep.rawCompilerOutput = msg;
					rep.remappedDiagnostics = collapseAndRootCauseRemap( msg, bundle );
					rep.collapsedErrorCount = std::max<uint32_t>( 1u, static_cast<uint32_t>( rep.remappedDiagnostics.errorCount() ) );
					rep.diagnosticsJson = engine::build::DiagnosticRemapper::formatJson( rep.remappedDiagnostics );
					rep.compileElapsedMs = static_cast<double>( engine::build::detail::monotonicNowNs() - t0Ns ) * 1e-6;
					rep.passed = false;
					return rep;
				}
			} else {
				fn = rep.unspecializedFunction;
				if ( fn == nil ) {
					rep.rawCompilerOutput =
						"Entry point function '" + std::string( entryPointName ) + "' not found in compiled MTLLibrary";
					rep.rawErrorCount = 1u;
					rep.collapsedErrorCount = 1u;
					rep.compileElapsedMs = static_cast<double>( engine::build::detail::monotonicNowNs() - t0Ns ) * 1e-6;
					rep.passed = false;
					return rep;
				}
			}
			rep.entryFunction = fn;

			MTLComputePipelineDescriptor* cpd = [MTLComputePipelineDescriptor new];
			cpd.computeFunction = fn;
			MTLAutoreleasedComputePipelineReflection refl = nil;
			NSError* psoErr = nil;
			const MTLPipelineOption reflOpts = MTLPipelineOptionBindingInfo | MTLPipelineOptionBufferTypeInfo;
			id<MTLComputePipelineState> pso = [device newComputePipelineStateWithDescriptor:cpd
																					options:reflOpts
																				 reflection:&refl
																					  error:&psoErr];
			if ( pso == nil ) {
				const std::string msg =
					( psoErr != nil && psoErr.localizedDescription != nil && psoErr.localizedDescription.UTF8String != nullptr )
						? std::string( psoErr.localizedDescription.UTF8String )
						: std::string( "MTLComputePipelineState creation failed" );
				rep.rawCompilerOutput = msg;
				rep.rawErrorCount = 1u;
				rep.collapsedErrorCount = 1u;
				rep.compileElapsedMs = static_cast<double>( engine::build::detail::monotonicNowNs() - t0Ns ) * 1e-6;
				rep.passed = false;
				return rep;
			}
			rep.computePipeline = pso;
			rep.reflection = refl;
		}

		rep.diagnosticsJson = engine::build::DiagnosticRemapper::formatJson( rep.remappedDiagnostics );
		rep.compileElapsedMs = static_cast<double>( engine::build::detail::monotonicNowNs() - t0Ns ) * 1e-6;
		rep.passed = true;
		return rep;
	}
#endif // __OBJC__

	// ========================================================================
	// Gate 3: Live GPU White-Furnace, Helmholtz Reciprocity & Adversarial Fuzz
	// ========================================================================

	[[nodiscard]] Gate3PhysicsFuzzReport runGate3CpuReference( const CheckerMaterialParams& mat ) const {
		Gate3PhysicsFuzzReport rep{};
		if ( !cfg_.enabled ) {
			rep.passed = true;
			return rep;
		}
		const uint64_t t0Ns = engine::build::detail::monotonicNowNs();

		// 3A. White-Furnace Energy Conservation Integration on CPU (exact mirror of orraWhiteFurnaceKernel).
		WhiteFurnaceParams wfParams{};
		wfParams.roughnessSteps = cfg_.whiteFurnaceRoughnessSteps;
		wfParams.angleSteps = cfg_.whiteFurnaceAngleSteps;
		wfParams.hemisphereSamples = cfg_.whiteFurnaceHemisphereSamples;
		wfParams.reserved = 0u;
		wfParams.minRoughness = 0.01f;
		wfParams.maxRoughness = 1.0f;
		wfParams.maxAngleDeg = 89.0f;
		wfParams.maxAllowedAlbedo = cfg_.whiteFurnaceMaxDirectionalAlbedo;

		const uint32_t cellCount = wfParams.roughnessSteps * wfParams.angleSteps;
		rep.whiteFurnaceCellsTested = cellCount;
		rep.whiteFurnaceMaxAlbedo = 0.0f;
		rep.whiteFurnaceMinAlbedo = ( cellCount > 0u ) ? 1.0e9f : 0.0f;
		for ( uint32_t ay = 0u; ay < wfParams.angleSteps; ++ay ) {
			for ( uint32_t rx = 0u; rx < wfParams.roughnessSteps; ++rx ) {
				const WhiteFurnaceCellResult c =
					checker_detail::evaluateWhiteFurnaceCellCpu( wfParams, mat, rx, ay );
				if ( c.nanInfDetected != 0u || c.energyViolationDetected != 0u ) {
					++rep.whiteFurnaceViolationCount;
				}
				if ( std::isfinite( c.maxChannelAlbedo ) ) {
					if ( c.maxChannelAlbedo > rep.whiteFurnaceMaxAlbedo ) {
						rep.whiteFurnaceMaxAlbedo = c.maxChannelAlbedo;
						rep.worstRoughness = c.roughness;
						rep.worstAngleDeg = c.viewAngleDeg;
					}
					rep.whiteFurnaceMinAlbedo = std::min( rep.whiteFurnaceMinAlbedo, c.maxChannelAlbedo );
				} else {
					rep.whiteFurnaceMaxAlbedo = std::numeric_limits<float>::infinity();
					rep.worstRoughness = c.roughness;
					rep.worstAngleDeg = c.viewAngleDeg;
				}
			}
		}
		rep.whiteFurnacePassed = ( rep.whiteFurnaceViolationCount == 0u ) &&
								 ( rep.whiteFurnaceMaxAlbedo <= cfg_.whiteFurnaceMaxDirectionalAlbedo );

		// 3B. Helmholtz CPU check
		const auto pairs = checker_detail::buildDeterministicHelmholtzPairs( cfg_.helmholtzPairCount );
		rep.helmholtzPairsTested = static_cast<uint32_t>( pairs.size() );
		const simd_float3 n = simd_make_float3( 0.0f, 0.0f, 1.0f );
		for ( const auto& p : pairs ) {
			CheckerMaterialParams m = mat;
			m.baseColorMetallic = simd_make_float4( p.baseColorIor.x, p.baseColorIor.y, p.baseColorIor.z, p.woMetallic.w );
			m.roughnessIorWetnessAge.x = p.wiRough.w;
			m.roughnessIorWetnessAge.y = p.baseColorIor.w;
			const simd_float3 wi = simd_make_float3( p.wiRough.x, p.wiRough.y, p.wiRough.z );
			const simd_float3 wo = simd_make_float3( p.woMetallic.x, p.woMetallic.y, p.woMetallic.z );
			const simd_float3 f1 = shkEvaluateCanonicalBrdf( n, wo, wi, m ).totalBrdf;
			const simd_float3 f2 = shkEvaluateCanonicalBrdf( n, wi, wo, m ).totalBrdf;
			const bool nonFin = !shkIsFiniteBits( f1.x ) || !shkIsFiniteBits( f1.y ) || !shkIsFiniteBits( f1.z ) ||
								!shkIsFiniteBits( f2.x ) || !shkIsFiniteBits( f2.y ) || !shkIsFiniteBits( f2.z );
			const float d = nonFin ? 1.0e9f
								   : std::max( { std::fabs( f1.x - f2.x ), std::fabs( f1.y - f2.y ),
												 std::fabs( f1.z - f2.z ) } );
			rep.helmholtzMaxAbsError = std::max( rep.helmholtzMaxAbsError, d );
			if ( nonFin || d > cfg_.helmholtzMaxAbsError ) {
				++rep.helmholtzViolationCount;
			}
		}
		rep.helmholtzPassed = ( rep.helmholtzViolationCount == 0u );

		// 3C. Corner-case CPU check (exact parity with orraCornerCaseFuzzKernel, including firstFailFlags & overflow)
		const auto cases = checker_detail::buildAdversarialCornerFuzzCases( cfg_.cornerFuzzCases );
		rep.cornerCounters.firstFailCaseIndex = 0xFFFFFFFFu;
		rep.cornerCounters.firstFailFlags = 0u;
		for ( uint32_t i = 0u; i < static_cast<uint32_t>( cases.size() ); ++i ) {
			const auto& fc = cases[i];
			++rep.cornerCounters.casesEvaluated;
			CheckerMaterialParams m = mat;
			m.roughnessIorWetnessAge =
				simd_make_float4( fc.tangentAndRough.w, fc.lightAndIor.w, fc.wetnessAgeMetallicFault.x,
								  fc.wetnessAgeMetallicFault.y );
			m.baseColorMetallic.w = fc.wetnessAgeMetallicFault.z;
			const uint32_t caseFault = ( fc.wetnessAgeMetallicFault.w > 0.5f )
										   ? static_cast<uint32_t>( fc.wetnessAgeMetallicFault.w + 0.5f )
										   : 0u;
			m.faultInjectionMask = mat.faultInjectionMask | caseFault;

			const simd_float3 rawN = simd_make_float3( fc.normalAndTag.x, fc.normalAndTag.y, fc.normalAndTag.z );
			const simd_float3 rawT =
				simd_make_float3( fc.tangentAndRough.x, fc.tangentAndRough.y, fc.tangentAndRough.z );
			const simd_float3 safeN = shkSafeNormalize3( rawN, simd_make_float3( 0.0f, 0.0f, 1.0f ) );
			const float tDotN = shkDot3( rawT, safeN );
			const simd_float3 orthoT = shkSafeNormalize3(
				simd_make_float3( rawT.x - safeN.x * tDotN, rawT.y - safeN.y * tDotN, rawT.z - safeN.z * tDotN ),
				simd_make_float3( 1.0f, 0.0f, 0.0f ) );

			simd_float3 v =
				simd_make_float3( fc.viewAndCosOverride.x, fc.viewAndCosOverride.y, fc.viewAndCosOverride.z );
			if ( fc.viewAndCosOverride.w >= 0.0f ) {
				const float c = shkClamp( fc.viewAndCosOverride.w, 0.0f, 1.0f );
				const float s = shkSqrt( shkMax( 1.0f - c * c, 0.0f ) );
				v = simd_make_float3( safeN.x * c + orthoT.x * s, safeN.y * c + orthoT.y * s,
									  safeN.z * c + orthoT.z * s );
			}
			const simd_float3 l = simd_make_float3( fc.lightAndIor.x, fc.lightAndIor.y, fc.lightAndIor.z );

			const auto br = shkEvaluateCanonicalBrdf( rawN, v, l, m );
			const float nDotL = shkSaturate( shkDot3( safeN, shkSafeNormalize3( l, safeN ) ) );
			const simd_float3 radiance =
				simd_make_float3( br.totalBrdf.x * nDotL, br.totalBrdf.y * nDotL, br.totalBrdf.z * nDotL );

			const bool hasNan = shkIsNanBits( radiance.x ) || shkIsNanBits( radiance.y ) ||
								shkIsNanBits( radiance.z ) || shkIsNanBits( br.totalBrdf.x ) ||
								shkIsNanBits( br.totalBrdf.y ) || shkIsNanBits( br.totalBrdf.z ) ||
								shkIsNanBits( orthoT.x );
			const bool hasInf = shkIsInfBits( radiance.x ) || shkIsInfBits( radiance.y ) ||
								shkIsInfBits( radiance.z ) || shkIsInfBits( br.totalBrdf.x ) ||
								shkIsInfBits( br.totalBrdf.y ) || shkIsInfBits( br.totalBrdf.z );
			const bool hasNeg = ( !hasNan && !hasInf ) &&
								( radiance.x < -1.0e-6f || radiance.y < -1.0e-6f || radiance.z < -1.0e-6f ||
								  br.totalBrdf.x < -1.0e-6f || br.totalBrdf.y < -1.0e-6f ||
								  br.totalBrdf.z < -1.0e-6f );
			// At roughness_min=0.01 (alpha=1e-4), exact analytical GGX mirror peak D*V*NdotL <= 1/(pi*1e-8)*0.5 = 1.592e7.
			// Bound runaway numerical overflow above 5.0e7f so true physical mirror peaks pass while blowups trap.
			const bool hasOverflow = ( !hasNan && !hasInf ) &&
									 ( radiance.x > 5.0e7f || radiance.y > 5.0e7f || radiance.z > 5.0e7f );

			uint32_t flags = 0u;
			if ( hasNan ) {
				++rep.cornerCounters.nanCount;
				flags |= 1u;
			}
			if ( hasInf ) {
				++rep.cornerCounters.infCount;
				flags |= 2u;
			}
			if ( hasNeg ) {
				++rep.cornerCounters.negativeRadianceCount;
				flags |= 4u;
			}
			if ( hasOverflow ) {
				++rep.cornerCounters.energyOverflowCount;
				flags |= 8u;
			}
			if ( flags != 0u && rep.cornerCounters.firstFailCaseIndex == 0xFFFFFFFFu ) {
				rep.cornerCounters.firstFailCaseIndex = i;
				rep.cornerCounters.firstFailFlags = flags;
				rep.worstCornerDescription = std::string( checker_detail::cornerTagDescription( i ) );
			}
		}
		rep.cornerFuzzPassed = ( rep.cornerCounters.casesEvaluated == static_cast<uint32_t>( cases.size() ) ) &&
							   ( rep.cornerCounters.nanCount == 0u ) && ( rep.cornerCounters.infCount == 0u ) &&
							   ( rep.cornerCounters.negativeRadianceCount == 0u ) &&
							   ( rep.cornerCounters.energyOverflowCount == 0u );
		rep.elapsedMs = static_cast<double>( engine::build::detail::monotonicNowNs() - t0Ns ) * 1e-6;
		rep.passed = rep.whiteFurnacePassed && rep.helmholtzPassed && rep.cornerFuzzPassed;
		return rep;
	}

#ifdef __OBJC__
	[[nodiscard]] Gate3PhysicsFuzzReport
	runGate3PhysicsAndCornerFuzzMetal( id<MTLDevice> device, id<MTLCommandQueue> queue, id<MTLLibrary> checkerLib,
									   const CheckerMaterialParams& mat ) const {
		Gate3PhysicsFuzzReport rep{};
		if ( !cfg_.enabled ) {
			rep.passed = true;
			return rep;
		}
		if ( device == nil || queue == nil || checkerLib == nil ) {
			rep.passed = false;
			rep.whiteFurnacePassed = false;
			rep.helmholtzPassed = false;
			rep.cornerFuzzPassed = false;
			return rep;
		}

		const uint64_t t0Ns = engine::build::detail::monotonicNowNs();

		id<MTLComputePipelineState> wfPso =
			getOrBuildCheckerPso( device, checkerLib, @"orraWhiteFurnaceKernel", psoCache_.wfPso );
		id<MTLComputePipelineState> hhPso =
			getOrBuildCheckerPso( device, checkerLib, @"orraHelmholtzReciprocityKernel", psoCache_.hhPso );
		id<MTLComputePipelineState> cfPso =
			getOrBuildCheckerPso( device, checkerLib, @"orraCornerCaseFuzzKernel", psoCache_.cfPso );
		if ( wfPso == nil || hhPso == nil || cfPso == nil ) {
			rep.passed = false;
			rep.whiteFurnacePassed = false;
			rep.helmholtzPassed = false;
			rep.cornerFuzzPassed = false;
			return rep;
		}

		// 3A. White-Furnace Energy Conservation Integration on GPU.
		WhiteFurnaceParams wfParams{};
		wfParams.roughnessSteps = cfg_.whiteFurnaceRoughnessSteps;
		wfParams.angleSteps = cfg_.whiteFurnaceAngleSteps;
		wfParams.hemisphereSamples = cfg_.whiteFurnaceHemisphereSamples;
		wfParams.reserved = 0u;
		wfParams.minRoughness = 0.01f;
		wfParams.maxRoughness = 1.0f;
		wfParams.maxAngleDeg = 89.0f;
		wfParams.maxAllowedAlbedo = cfg_.whiteFurnaceMaxDirectionalAlbedo;

		const uint32_t cellCount = wfParams.roughnessSteps * wfParams.angleSteps;
		id<MTLBuffer> wfOutBuf = [device newBufferWithLength:cellCount * sizeof( WhiteFurnaceCellResult )
													 options:MTLResourceStorageModeShared];

		// 3B. Helmholtz Reciprocity Pairs on GPU.
		const auto hhPairs = checker_detail::buildDeterministicHelmholtzPairs( cfg_.helmholtzPairCount );
		const uint32_t hhCount = static_cast<uint32_t>( hhPairs.size() );
		const float hhTol = cfg_.helmholtzMaxAbsError;
		id<MTLBuffer> hhInBuf = [device newBufferWithBytes:hhPairs.data()
													length:hhPairs.size() * sizeof( HelmholtzPairInput )
												   options:MTLResourceStorageModeShared];
		id<MTLBuffer> hhOutBuf = [device newBufferWithLength:hhCount * sizeof( HelmholtzPairOutput )
													 options:MTLResourceStorageModeShared];

		// 3C. Adversarial Corner-Case Fuzzing with Live Atomic Trap Counters on GPU.
		const auto fuzzCases = checker_detail::buildAdversarialCornerFuzzCases( cfg_.cornerFuzzCases );
		const uint32_t fuzzCount = static_cast<uint32_t>( fuzzCases.size() );
		id<MTLBuffer> fuzzInBuf = [device newBufferWithBytes:fuzzCases.data()
													  length:fuzzCases.size() * sizeof( CornerFuzzCase )
													 options:MTLResourceStorageModeShared];
		CornerFuzzTrapCounters initCounters{};
		initCounters.firstFailCaseIndex = 0xFFFFFFFFu;
		id<MTLBuffer> fuzzCntBuf = [device newBufferWithBytes:&initCounters
													   length:sizeof( CornerFuzzTrapCounters )
													  options:MTLResourceStorageModeShared];
		id<MTLBuffer> fuzzRadBuf = [device newBufferWithLength:fuzzCount * sizeof( simd_float4 )
													   options:MTLResourceStorageModeShared];

		if ( wfOutBuf == nil || hhInBuf == nil || hhOutBuf == nil || fuzzInBuf == nil || fuzzCntBuf == nil ||
			 fuzzRadBuf == nil ) {
			rep.passed = false;
			return rep;
		}

		// Encode all 3 independent physics verification kernels in ONE compute command encoder!
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		if ( cmd == nil ) {
			rep.passed = false;
			return rep;
		}

		{
			id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
			if ( enc == nil ) {
				rep.passed = false;
				return rep;
			}

			// 3A. White-Furnace
			[enc setComputePipelineState:wfPso];
			[enc setBytes:&wfParams length:sizeof( wfParams ) atIndex:0u];
			[enc setBytes:&mat length:sizeof( mat ) atIndex:1u];
			[enc setBuffer:wfOutBuf offset:0u atIndex:2u];
			const NSUInteger tgX = std::min<NSUInteger>( 8u, wfPso.threadExecutionWidth );
			[enc dispatchThreads:MTLSizeMake( wfParams.roughnessSteps, wfParams.angleSteps, 1u )
				threadsPerThreadgroup:MTLSizeMake( tgX, 8u, 1u )];

			// 3B. Helmholtz Reciprocity
			[enc setComputePipelineState:hhPso];
			[enc setBuffer:hhInBuf offset:0u atIndex:0u];
			[enc setBytes:&mat length:sizeof( mat ) atIndex:1u];
			[enc setBytes:&hhCount length:sizeof( hhCount ) atIndex:2u];
			[enc setBytes:&hhTol length:sizeof( hhTol ) atIndex:3u];
			[enc setBuffer:hhOutBuf offset:0u atIndex:4u];
			const NSUInteger hhTg = std::min<NSUInteger>( 128u, hhPso.maxTotalThreadsPerThreadgroup );
			[enc dispatchThreads:MTLSizeMake( hhCount, 1u, 1u ) threadsPerThreadgroup:MTLSizeMake( hhTg, 1u, 1u )];

			// 3C. Corner-Case Fuzzer (uniform 32-multiple TG for SIMD->TG atomic trap reduction)
			[enc setComputePipelineState:cfPso];
			[enc setBuffer:fuzzInBuf offset:0u atIndex:0u];
			[enc setBytes:&mat length:sizeof( mat ) atIndex:1u];
			[enc setBytes:&fuzzCount length:sizeof( fuzzCount ) atIndex:2u];
			[enc setBuffer:fuzzCntBuf offset:0u atIndex:3u];
			[enc setBuffer:fuzzRadBuf offset:0u atIndex:4u];
			const NSUInteger maxCfTg = ( cfPso.maxTotalThreadsPerThreadgroup / 32u ) * 32u;
			const NSUInteger desiredCfTg = std::min<NSUInteger>(
				256u, std::max<NSUInteger>( 64u, ( ( static_cast<NSUInteger>( fuzzCount ) + 31u ) / 32u ) * 32u ) );
			const NSUInteger cfTg = std::max<NSUInteger>( std::min<NSUInteger>( desiredCfTg, maxCfTg ), 32u );
			const NSUInteger cfGroups = ( static_cast<NSUInteger>( fuzzCount ) + cfTg - 1u ) / cfTg;
			[enc dispatchThreadgroups:MTLSizeMake( std::max<NSUInteger>( cfGroups, 1u ), 1u, 1u )
				threadsPerThreadgroup:MTLSizeMake( cfTg, 1u, 1u )];

			[enc endEncoding];
		}

		[cmd commit];
		[cmd waitUntilCompleted];
		if ( cmd.status != MTLCommandBufferStatusCompleted ) {
			rep.passed = false;
			return rep;
		}

		// Reduce White-Furnace results
		const auto* wfCells = static_cast<const WhiteFurnaceCellResult*>( wfOutBuf.contents );
		rep.whiteFurnaceCellsTested = cellCount;
		rep.whiteFurnaceMaxAlbedo = 0.0f;
		rep.whiteFurnaceMinAlbedo = 1.0e9f;
		for ( uint32_t i = 0u; i < cellCount; ++i ) {
			const WhiteFurnaceCellResult& c = wfCells[i];
			if ( c.nanInfDetected != 0u || c.energyViolationDetected != 0u ) {
				++rep.whiteFurnaceViolationCount;
			}
			if ( std::isfinite( c.maxChannelAlbedo ) ) {
				if ( c.maxChannelAlbedo > rep.whiteFurnaceMaxAlbedo ) {
					rep.whiteFurnaceMaxAlbedo = c.maxChannelAlbedo;
					rep.worstRoughness = c.roughness;
					rep.worstAngleDeg = c.viewAngleDeg;
				}
				rep.whiteFurnaceMinAlbedo = std::min( rep.whiteFurnaceMinAlbedo, c.maxChannelAlbedo );
			} else {
				rep.whiteFurnaceMaxAlbedo = std::numeric_limits<float>::infinity();
				rep.worstRoughness = c.roughness;
				rep.worstAngleDeg = c.viewAngleDeg;
			}
		}
		rep.whiteFurnacePassed = ( rep.whiteFurnaceViolationCount == 0u ) &&
								 ( rep.whiteFurnaceMaxAlbedo <= cfg_.whiteFurnaceMaxDirectionalAlbedo );

		// Reduce Helmholtz results
		const auto* hhOut = static_cast<const HelmholtzPairOutput*>( hhOutBuf.contents );
		rep.helmholtzPairsTested = hhCount;
		rep.helmholtzMaxAbsError = 0.0f;
		for ( uint32_t i = 0u; i < hhCount; ++i ) {
			const float d = hhOut[i].fWiWo.w;
			if ( !std::isfinite( d ) || hhOut[i].fWoWi.w > 0.5f || d > cfg_.helmholtzMaxAbsError ) {
				++rep.helmholtzViolationCount;
			}
			if ( std::isfinite( d ) ) {
				rep.helmholtzMaxAbsError = std::max( rep.helmholtzMaxAbsError, d );
			} else {
				rep.helmholtzMaxAbsError = 1.0e9f;
			}
		}
		rep.helmholtzPassed = ( rep.helmholtzViolationCount == 0u );

		// Read GPU atomic corner-fuzz counters
		std::memcpy( &rep.cornerCounters, fuzzCntBuf.contents, sizeof( CornerFuzzTrapCounters ) );
		rep.cornerFuzzPassed = ( rep.cornerCounters.casesEvaluated == fuzzCount ) &&
							   ( rep.cornerCounters.nanCount == 0u ) && ( rep.cornerCounters.infCount == 0u ) &&
							   ( rep.cornerCounters.negativeRadianceCount == 0u ) &&
							   ( rep.cornerCounters.energyOverflowCount == 0u );
		if ( rep.cornerCounters.firstFailCaseIndex != 0xFFFFFFFFu ) {
			rep.worstCornerDescription =
				std::string( checker_detail::cornerTagDescription( rep.cornerCounters.firstFailCaseIndex ) );
		}

		rep.elapsedMs = static_cast<double>( engine::build::detail::monotonicNowNs() - t0Ns ) * 1e-6;
		rep.passed = rep.whiteFurnacePassed && rep.helmholtzPassed && rep.cornerFuzzPassed;
		return rep;
	}

	// Runs Gate 3's adversarial corner-case suite against any custom compiled compute PSO
	// matching the 5-buffer signature (cases, baseMat, caseCount, counters, outRadiance).
	[[nodiscard]] CornerFuzzTrapCounters
	runCornerFuzzWithCustomPsoMetal( id<MTLDevice> device, id<MTLCommandQueue> queue,
									 id<MTLComputePipelineState> customFuzzPso,
									 const CheckerMaterialParams& mat ) const {
		CornerFuzzTrapCounters out{};
		out.firstFailCaseIndex = 0xFFFFFFFFu;
		if ( !cfg_.enabled || device == nil || queue == nil || customFuzzPso == nil ) {
			return out;
		}
		const auto fuzzCases = checker_detail::buildAdversarialCornerFuzzCases( cfg_.cornerFuzzCases );
		const uint32_t fuzzCount = static_cast<uint32_t>( fuzzCases.size() );
		id<MTLBuffer> inBuf = [device newBufferWithBytes:fuzzCases.data()
												  length:fuzzCases.size() * sizeof( CornerFuzzCase )
												 options:MTLResourceStorageModeShared];
		id<MTLBuffer> cntBuf = [device newBufferWithBytes:&out
												   length:sizeof( CornerFuzzTrapCounters )
												  options:MTLResourceStorageModeShared];
		id<MTLBuffer> radBuf = [device newBufferWithLength:fuzzCount * sizeof( simd_float4 )
												   options:MTLResourceStorageModeShared];
		if ( inBuf == nil || cntBuf == nil || radBuf == nil ) {
			return out;
		}
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		if ( cmd == nil ) {
			return out;
		}
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		if ( enc == nil ) {
			return out;
		}
		[enc setComputePipelineState:customFuzzPso];
		[enc setBuffer:inBuf offset:0u atIndex:0u];
		[enc setBytes:&mat length:sizeof( mat ) atIndex:1u];
		[enc setBytes:&fuzzCount length:sizeof( fuzzCount ) atIndex:2u];
		[enc setBuffer:cntBuf offset:0u atIndex:3u];
		[enc setBuffer:radBuf offset:0u atIndex:4u];
		const NSUInteger maxCustomTg = ( customFuzzPso.maxTotalThreadsPerThreadgroup / 32u ) * 32u;
		const NSUInteger desiredCustomTg = std::min<NSUInteger>(
			256u, std::max<NSUInteger>( 64u, ( ( static_cast<NSUInteger>( fuzzCount ) + 31u ) / 32u ) * 32u ) );
		const NSUInteger tg = std::max<NSUInteger>( std::min<NSUInteger>( desiredCustomTg, maxCustomTg ), 32u );
		const NSUInteger groups = ( static_cast<NSUInteger>( fuzzCount ) + tg - 1u ) / tg;
		[enc dispatchThreadgroups:MTLSizeMake( std::max<NSUInteger>( groups, 1u ), 1u, 1u )
			threadsPerThreadgroup:MTLSizeMake( tg, 1u, 1u )];
		[enc endEncoding];
		[cmd commit];
		[cmd waitUntilCompleted];
		if ( cmd.status == MTLCommandBufferStatusCompleted ) {
			std::memcpy( &out, cntBuf.contents, sizeof( CornerFuzzTrapCounters ) );
		}
		return out;
	}

	// ========================================================================
	// Gate 4: 100%-Element CPU <-> Metal Exact Parity
	// ========================================================================

	[[nodiscard]] Gate4ParityReport
	runGate4CpuMetalParityMetal( id<MTLDevice> device, id<MTLCommandQueue> queue, id<MTLLibrary> checkerLib,
								 const CheckerMaterialParams& mat ) const {
		Gate4ParityReport rep{};
		if ( !cfg_.enabled ) {
			rep.passed = true;
			return rep;
		}
		if ( device == nil || queue == nil || checkerLib == nil ) {
			rep.passed = false;
			return rep;
		}

		const uint64_t t0Ns = engine::build::detail::monotonicNowNs();

		id<MTLComputePipelineState> pso =
			getOrBuildCheckerPso( device, checkerLib, @"orraParityEvalKernel", psoCache_.parityPso );
		if ( pso == nil ) {
			rep.passed = false;
			return rep;
		}

		const auto inputs = checker_detail::buildDeterministicParityInputs( cfg_.parityElementCount );
		const uint32_t count = static_cast<uint32_t>( inputs.size() );

		std::vector<simd_float3> cpuBrdf( count );
		std::vector<float> cpuFresnel( count );
		std::vector<simd_float4> cpuLobes( count );
		for ( uint32_t i = 0u; i < count; ++i ) {
			const ParityEvalOutput o = shkEvaluateParitySample( inputs[i], mat );
			cpuBrdf[i] = simd_make_float3( o.brdfAndFresnel.x, o.brdfAndFresnel.y, o.brdfAndFresnel.z );
			cpuFresnel[i] = o.brdfAndFresnel.w;
			cpuLobes[i] = o.lobesAndEnergy;
		}

		id<MTLBuffer> inBuf = [device newBufferWithBytes:inputs.data()
												  length:inputs.size() * sizeof( ParityEvalInput )
												 options:MTLResourceStorageModeShared];
		id<MTLBuffer> outBuf = [device newBufferWithLength:count * sizeof( ParityEvalOutput )
												   options:MTLResourceStorageModeShared];
		if ( inBuf == nil || outBuf == nil ) {
			rep.passed = false;
			return rep;
		}

		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		[enc setComputePipelineState:pso];
		[enc setBuffer:inBuf offset:0u atIndex:0u];
		[enc setBytes:&mat length:sizeof( mat ) atIndex:1u];
		[enc setBytes:&count length:sizeof( count ) atIndex:2u];
		[enc setBuffer:outBuf offset:0u atIndex:3u];
		const NSUInteger tg = std::min<NSUInteger>( 128u, pso.maxTotalThreadsPerThreadgroup );
		[enc dispatchThreads:MTLSizeMake( count, 1u, 1u ) threadsPerThreadgroup:MTLSizeMake( tg, 1u, 1u )];
		[enc endEncoding];
		[cmd commit];
		[cmd waitUntilCompleted];
		if ( cmd.status != MTLCommandBufferStatusCompleted ) {
			rep.passed = false;
			return rep;
		}

		const auto* gpuOut = static_cast<const ParityEvalOutput*>( outBuf.contents );
		std::vector<simd_float3> gpuBrdf( count );
		std::vector<float> gpuFresnel( count );
		std::vector<simd_float4> gpuLobes( count );
		for ( uint32_t i = 0u; i < count; ++i ) {
			gpuBrdf[i] = simd_make_float3( gpuOut[i].brdfAndFresnel.x, gpuOut[i].brdfAndFresnel.y,
										   gpuOut[i].brdfAndFresnel.z );
			gpuFresnel[i] = gpuOut[i].brdfAndFresnel.w;
			gpuLobes[i] = gpuOut[i].lobesAndEnergy;
		}

		engine::render::diag::ParityTolerance tol{};
		tol.absTol = static_cast<double>( cfg_.parityMaxAbsError );
		tol.relTol = static_cast<double>( cfg_.parityMaxRelError );
		tol.maxUlp = 0ull;
		tol.failOnNonFinite = true;

		rep.brdfReport = engine::render::diag::OrraParityHarness::compareSpans( cpuBrdf, gpuBrdf, tol );
		rep.fresnelReport = engine::render::diag::OrraParityHarness::compareSpans( cpuFresnel, gpuFresnel, tol );
		rep.lobesReport = engine::render::diag::OrraParityHarness::compareSpans( cpuLobes, gpuLobes, tol );
		rep.maxOverallAbsErr = std::max( { rep.brdfReport.maxAbsErr, rep.fresnelReport.maxAbsErr,
										   rep.lobesReport.maxAbsErr } );
		rep.elementsVerified = count;
		rep.elapsedMs = static_cast<double>( engine::build::detail::monotonicNowNs() - t0Ns ) * 1e-6;
		rep.passed = rep.brdfReport.passed && rep.fresnelReport.passed && rep.lobesReport.passed;
		return rep;
	}
#endif // __OBJC__

	// ========================================================================
	// Gate 5: Apple Silicon TBDR Performance Budget Gate
	// ========================================================================

	[[nodiscard]] Gate5TbdrBudgetReport runGate5StaticBudget( const TbdrBudgetInput& in ) const {
		Gate5TbdrBudgetReport rep{};
		if ( !cfg_.enabled ) {
			rep.passed = true;
			return rep;
		}
		const uint64_t t0Ns = engine::build::detail::monotonicNowNs();

		TbdrBudgetMetrics& m = rep.metrics;
		m.threadExecutionWidth = in.threadExecutionWidth;
		m.maxTotalThreadsPerThreadgroup = in.maxTotalThreadsPerThreadgroup;
		m.staticThreadgroupMemoryBytes = in.staticThreadgroupMemoryBytes;
		m.imageblockMemoryBytes = in.imageblockMemoryBytes;
		m.textureBindingCount = in.textureFetchCount;
		m.bufferBindingCount = in.bufferBindingCount;
		m.estimatedAluOpsPerPixel = in.estimatedAluOpsPerPixel;
		m.estimatedBytesPerPixel = std::max<uint32_t>( in.estimatedBytesPerPixel, 1u );
		m.arithmeticIntensityOpsPerByte =
			static_cast<float>( m.estimatedAluOpsPerPixel ) / static_cast<float>( m.estimatedBytesPerPixel );
		m.estimatedOccupancyRatio =
			std::min( 1.0f, static_cast<float>( m.maxTotalThreadsPerThreadgroup ) / 1024.0f );

		if ( m.imageblockMemoryBytes > cfg_.tbdrMaxImageblockBytes ) {
			rep.violations.push_back( "TBDR tile imageblock SRAM (" + std::to_string( m.imageblockMemoryBytes ) +
									  " B) exceeds ceiling (" + std::to_string( cfg_.tbdrMaxImageblockBytes ) + " B)" );
		}
		if ( m.textureBindingCount > cfg_.tbdrMaxTextureFetches ) {
			rep.violations.push_back( "Texture fetch/binding count (" + std::to_string( m.textureBindingCount ) +
									  ") exceeds budget (" + std::to_string( cfg_.tbdrMaxTextureFetches ) + ")" );
		}
		if ( m.maxTotalThreadsPerThreadgroup < cfg_.tbdrMinThreadgroupThreads ) {
			rep.violations.push_back( "maxTotalThreadsPerThreadgroup (" +
									  std::to_string( m.maxTotalThreadsPerThreadgroup ) + ") below occupancy floor (" +
									  std::to_string( cfg_.tbdrMinThreadgroupThreads ) + ")" );
		}
		if ( m.threadExecutionWidth == 0u ) {
			rep.violations.push_back( "threadExecutionWidth reported 0" );
		}

		// Compute Apple Silicon TBDR ALU/bandwidth roofline grade A-F.
		// Penalizes SRAM pressure, excessive texture fetches, and low threadgroup occupancy.
		double score = 100.0;
		const double sramRatio =
			static_cast<double>( m.imageblockMemoryBytes ) / static_cast<double>( std::max( cfg_.tbdrMaxImageblockBytes, 1u ) );
		if ( sramRatio > 1.0 ) {
			score -= 55.0;
		} else if ( sramRatio > 0.75 ) {
			score -= 15.0;
		}
		if ( m.textureBindingCount > cfg_.tbdrMaxTextureFetches ) {
			score -= 40.0;
		} else if ( m.textureBindingCount > ( cfg_.tbdrMaxTextureFetches * 3u ) / 4u ) {
			score -= 10.0;
		}
		if ( m.estimatedOccupancyRatio < 0.25f ) {
			score -= 45.0;
		} else if ( m.estimatedOccupancyRatio < 0.50f ) {
			score -= 20.0;
		} else if ( m.estimatedOccupancyRatio < 0.75f ) {
			score -= 8.0;
		}
		if ( m.arithmeticIntensityOpsPerByte < 1.0f ) {
			score -= 12.0; // Bandwidth-starved
		}

		if ( score >= 90.0 ) {
			m.rooflineGrade = 'A';
		} else if ( score >= 78.0 ) {
			m.rooflineGrade = 'B';
		} else if ( score >= 65.0 ) {
			m.rooflineGrade = 'C';
		} else if ( score >= 50.0 ) {
			m.rooflineGrade = 'D';
		} else {
			m.rooflineGrade = 'F';
		}

		if ( checker_detail::rooflineGradeRank( m.rooflineGrade ) <
			 checker_detail::rooflineGradeRank( cfg_.minRooflineGradeChar() ) ) {
			rep.violations.push_back( std::string( "Roofline grade '" ) + m.rooflineGrade +
									  "' is below configured minimum '" + cfg_.minRooflineGradeChar() + "'" );
		}

		rep.elapsedMs = static_cast<double>( engine::build::detail::monotonicNowNs() - t0Ns ) * 1e-6;
		rep.passed = rep.violations.empty();
		return rep;
	}

#ifdef __OBJC__
	[[nodiscard]] Gate5TbdrBudgetReport
	runGate5TbdrBudgetMetal( id<MTLComputePipelineState> pso, MTLComputePipelineReflection* reflection,
							 uint32_t declaredTileImageblockBytes = 0u, uint32_t estimatedAluOpsPerPixel = 96u ) const {
		if ( !cfg_.enabled ) {
			Gate5TbdrBudgetReport bypass{};
			bypass.passed = true;
			return bypass;
		}
		if ( pso == nil ) {
			Gate5TbdrBudgetReport fail{};
			fail.passed = false;
			fail.violations.push_back( "MTLComputePipelineState is nil" );
			return fail;
		}

		TbdrBudgetInput in{};
		in.threadExecutionWidth = static_cast<uint32_t>( pso.threadExecutionWidth );
		in.maxTotalThreadsPerThreadgroup = static_cast<uint32_t>( pso.maxTotalThreadsPerThreadgroup );
		in.staticThreadgroupMemoryBytes = static_cast<uint32_t>( pso.staticThreadgroupMemoryLength );

		const NSUInteger queriedImgBlk = [pso imageblockMemoryLengthForDimensions:MTLSizeMake( 32u, 32u, 1u )];
		in.imageblockMemoryBytes = std::max<uint32_t>( static_cast<uint32_t>( queriedImgBlk ), declaredTileImageblockBytes );
		in.estimatedAluOpsPerPixel = estimatedAluOpsPerPixel;

		uint32_t texCount = 0u;
		uint32_t bufCount = 0u;
		uint32_t estBytesPerPixel = 16u;
		if ( reflection != nil ) {
			if ( @available( macOS 13.0, * ) ) {
				for ( id<MTLBinding> b in reflection.bindings ) {
					if ( !b.used ) {
						continue;
					}
					if ( b.type == MTLBindingTypeTexture ) {
						++texCount;
						estBytesPerPixel += 8u;
					} else if ( b.type == MTLBindingTypeBuffer ) {
						++bufCount;
						estBytesPerPixel += 8u;
					}
				}
			}
		}
		in.textureFetchCount = texCount;
		in.bufferBindingCount = bufCount;
		in.estimatedBytesPerPixel = estBytesPerPixel;
		return runGate5StaticBudget( in );
	}

	// ========================================================================
	// Gate 6: Multi-Light LookDev Golden-Sphere Perceptual Gate (6 Presets)
	// ========================================================================

	[[nodiscard]] Gate6LookDevReport
	runGate6LookDevSphereMetal( id<MTLDevice> device, id<MTLCommandQueue> queue, id<MTLLibrary> checkerLib,
								const CheckerMaterialParams& baselineMat,
								const CheckerMaterialParams& candidateMat ) const {
		Gate6LookDevReport rep{};
		if ( !cfg_.enabled ) {
			rep.passed = true;
			return rep;
		}
		if ( device == nil || queue == nil || checkerLib == nil ) {
			rep.passed = false;
			return rep;
		}

		const uint64_t t0Ns = engine::build::detail::monotonicNowNs();

		id<MTLComputePipelineState> spherePso =
			getOrBuildCheckerPso( device, checkerLib, @"orraLookDevSphereKernel", psoCache_.spherePso );
		id<MTLComputePipelineState> cmpPso =
			getOrBuildCheckerPso( device, checkerLib, @"orraLookDevPerceptualCompareKernel", psoCache_.cmpPso );
		if ( spherePso == nil || cmpPso == nil ||
			 cmpPso.maxTotalThreadsPerThreadgroup <
				 static_cast<NSUInteger>( kCheckerCompareTileDim * kCheckerCompareTileDim ) ) {
			rep.passed = false;
			return rep;
		}

		const uint32_t res = cfg_.lookdevSphereResolution;
		const size_t pixelCount = static_cast<size_t>( res ) * static_cast<size_t>( res );
		const size_t imgBytes = pixelCount * sizeof( simd_float4 );

		id<MTLBuffer> baseBuf = [device newBufferWithLength:imgBytes options:MTLResourceStorageModeShared];
		id<MTLBuffer> candBuf = [device newBufferWithLength:imgBytes options:MTLResourceStorageModeShared];
		id<MTLBuffer> metBuf = [device newBufferWithLength:imgBytes options:MTLResourceStorageModeShared];
		if ( baseBuf == nil || candBuf == nil || metBuf == nil ) {
			rep.passed = false;
			return rep;
		}

		rep.passed = true;
		rep.worstCiede2000Mean = 0.0f;
		rep.worstSsim = 1.0f;
		rep.worstFlipMean = 0.0f;
		rep.totalNanPixels = 0u;

		for ( uint32_t presetIdx = 0u; presetIdx < kLookDevPresetCount; ++presetIdx ) {
			const LookDevSphereParams sp = shkBuildLookDevPreset( presetIdx, res, res );
			id<MTLCommandBuffer> cmd = [queue commandBuffer];
			if ( cmd == nil ) {
				rep.passed = false;
				return rep;
			}

			// Fused 1-encoder pass: render baseline & candidate golden spheres, barrier, then run
			// 20x20 TG-SRAM halo-tiled CIEDE2000 + local 5x5 SSIM + LDR-FLIP comparator!
			{
				id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
				if ( enc == nil ) {
					rep.passed = false;
					return rep;
				}
				const NSUInteger sphereSide =
					( spherePso.maxTotalThreadsPerThreadgroup >= 256u ) ? 16u : 8u;
				const MTLSize sphereGroups = MTLSizeMake( ( res + sphereSide - 1u ) / sphereSide,
														  ( res + sphereSide - 1u ) / sphereSide, 1u );
				const MTLSize sphereTg = MTLSizeMake( sphereSide, sphereSide, 1u );

				// Render baseline golden sphere
				[enc setComputePipelineState:spherePso];
				[enc setBytes:&sp length:sizeof( sp ) atIndex:0u];
				[enc setBytes:&baselineMat length:sizeof( baselineMat ) atIndex:1u];
				[enc setBuffer:baseBuf offset:0u atIndex:2u];
				[enc dispatchThreadgroups:sphereGroups threadsPerThreadgroup:sphereTg];

				// Render candidate golden sphere
				[enc setBytes:&candidateMat length:sizeof( candidateMat ) atIndex:1u];
				[enc setBuffer:candBuf offset:0u atIndex:2u];
				[enc dispatchThreadgroups:sphereGroups threadsPerThreadgroup:sphereTg];

				[enc memoryBarrierWithScope:MTLBarrierScopeBuffers];

				// Live GPU CIEDE2000 + local 5x5 SSIM + LDR-FLIP comparator (16x16 TG + 20x20 SRAM halo)
				const MTLSize cmpGroups =
					MTLSizeMake( ( res + kCheckerCompareTileDim - 1u ) / kCheckerCompareTileDim,
								 ( res + kCheckerCompareTileDim - 1u ) / kCheckerCompareTileDim, 1u );
				const MTLSize cmpTg = MTLSizeMake( kCheckerCompareTileDim, kCheckerCompareTileDim, 1u );
				[enc setComputePipelineState:cmpPso];
				[enc setBuffer:baseBuf offset:0u atIndex:0u];
				[enc setBuffer:candBuf offset:0u atIndex:1u];
				[enc setBytes:&res length:sizeof( res ) atIndex:2u];
				[enc setBytes:&res length:sizeof( res ) atIndex:3u];
				[enc setBuffer:metBuf offset:0u atIndex:4u];
				[enc dispatchThreadgroups:cmpGroups threadsPerThreadgroup:cmpTg];

				[enc endEncoding];
			}

			[cmd commit];
			[cmd waitUntilCompleted];
			if ( cmd.status != MTLCommandBufferStatusCompleted ) {
				rep.passed = false;
				return rep;
			}

			const std::span<const simd_float4> metSpan( static_cast<const simd_float4*>( metBuf.contents ), pixelCount );
			const std::span<const simd_float4> baseSpan( static_cast<const simd_float4*>( baseBuf.contents ), pixelCount );
			const std::span<const simd_float4> candSpan( static_cast<const simd_float4*>( candBuf.contents ), pixelCount );

			LookDevPresetReport& pr = rep.presets[presetIdx];
			pr.presetName = std::string( checker_detail::lookDevPresetName( presetIdx ) );
			pr.metrics = reduceLookDevMetrics( presetIdx, metSpan, baseSpan, candSpan, cfg_ );

			rep.worstCiede2000Mean = std::max( rep.worstCiede2000Mean, pr.metrics.ciede2000Mean );
			rep.worstSsim = std::min( rep.worstSsim, pr.metrics.ssim );
			rep.worstFlipMean = std::max( rep.worstFlipMean, pr.metrics.flipMean );
			rep.totalNanPixels += pr.metrics.nanPixelCount;

			if ( pr.metrics.passed == 0u ) {
				rep.passed = false;
				std::ostringstream reason;
				reason << "Preset '" << pr.presetName << "' perceptual regression: CIEDE2000=" << pr.metrics.ciede2000Mean
					   << " (max " << cfg_.lookdevMaxCiede2000Mean << "), SSIM=" << pr.metrics.ssim << " (min "
					   << cfg_.lookdevMinSsim << "), FLIP=" << pr.metrics.flipMean << " (max " << cfg_.lookdevMaxFlipMean
					   << "), nanPixels=" << pr.metrics.nanPixelCount;
				pr.failureReason = reason.str();
			}
		}

		rep.elapsedMs = static_cast<double>( engine::build::detail::monotonicNowNs() - t0Ns ) * 1e-6;
		return rep;
	}

	// ========================================================================
	// Gate 7 Helper: Extract Live Compiled Bindings from Metal Reflection
	// ========================================================================

	[[nodiscard]] static std::vector<ShaderBindingRecord>
	extractMetalReflectionBindings( MTLComputePipelineReflection* reflection, id<MTLFunction> fn = nil,
									std::string_view stageName = {} ) {
		std::vector<ShaderBindingRecord> out;
		if ( reflection != nil ) {
			if ( @available( macOS 13.0, * ) ) {
				for ( id<MTLBinding> b in reflection.bindings ) {
					ShaderBindingRecord rec{};
					if ( b.name != nil && b.name.UTF8String != nullptr ) {
						rec.name = std::string( b.name.UTF8String );
					}
					rec.stageName = std::string( stageName );
					rec.slotIndex = static_cast<uint32_t>( b.index );
					rec.activeInShader = ( b.used == YES );
					if ( b.type == MTLBindingTypeBuffer ) {
						rec.kind = ShaderBindingKind::Buffer;
						id<MTLBufferBinding> bufB = (id<MTLBufferBinding>)b;
						rec.expectedStrideBytes = static_cast<uint32_t>( bufB.bufferDataSize );
					} else if ( b.type == MTLBindingTypeTexture ) {
						rec.kind = ShaderBindingKind::Texture;
					} else if ( b.type == MTLBindingTypeSampler ) {
						rec.kind = ShaderBindingKind::Sampler;
					} else {
						continue;
					}
					out.push_back( std::move( rec ) );
				}
			}
		}
		if ( fn != nil ) {
			NSDictionary<NSString*, MTLFunctionConstant*>* fcDict = fn.functionConstantsDictionary;
			for ( NSString* key in fcDict ) {
				MTLFunctionConstant* fc = fcDict[key];
				if ( fc == nil ) {
					continue;
				}
				ShaderBindingRecord rec{};
				if ( fc.name != nil && fc.name.UTF8String != nullptr ) {
					rec.name = std::string( fc.name.UTF8String );
				}
				rec.stageName = std::string( stageName );
				rec.slotIndex = static_cast<uint32_t>( fc.index );
				rec.kind = ShaderBindingKind::FunctionConstant;
				rec.required = ( fc.required == YES );
				rec.activeInShader = true;
				out.push_back( std::move( rec ) );
			}
		}
		return out;
	}
#endif // __OBJC__

	// ========================================================================
	// Gate 7: Binding Provenance & Deliberate Omission-Canary Audit
	// ========================================================================

	[[nodiscard]] static std::vector<ShaderBindingRecord>
	extractExpectedBindingsFromBundle( const engine::build::ResolvedFeatureBundle& bundle ) {
		std::vector<ShaderBindingRecord> out;
		out.reserve( bundle.bindingManifest.size() + bundle.activeFunctionConstants.size() );
		for ( const auto& b : bundle.bindingManifest ) {
			ShaderBindingRecord rec{};
			rec.name = b.name;
			rec.stageName = b.stageName;
			rec.slotIndex = b.slotIndex;
			rec.kind = b.isTexture ? ShaderBindingKind::Texture : ShaderBindingKind::Buffer;
			rec.expectedStrideBytes = b.expectedStrideBytes;
			rec.required = true;
			rec.activeInShader = true;
			out.push_back( std::move( rec ) );
		}
		for ( const auto& rfc : bundle.activeFunctionConstants ) {
			ShaderBindingRecord rec{};
			rec.name = rfc.spec.name;
			rec.slotIndex = rfc.spec.index;
			rec.kind = ShaderBindingKind::FunctionConstant;
			rec.required = true;
			rec.activeInShader = true;
			out.push_back( std::move( rec ) );
		}
		return out;
	}

	[[nodiscard]] Gate7BindingProvenanceReport
	runGate7BindingProvenance( std::span<const ShaderBindingRecord> expectedBindings,
							   std::span<const ShaderBindingRecord> reflectedBindings,
							   std::span<const ShaderBindingRecord> liveDispatchedBindings ) const {
		Gate7BindingProvenanceReport rep{};
		if ( !cfg_.enabled ) {
			rep.passed = true;
			return rep;
		}
		const uint64_t t0Ns = engine::build::detail::monotonicNowNs();

		rep.totalExpectedBindings = static_cast<uint32_t>( expectedBindings.size() );
		rep.defects = auditBindingTables( expectedBindings, reflectedBindings, liveDispatchedBindings,
										  rep.verifiedBoundCount );

		// Automated Deliberate Omission-Canary Self-Test:
		// Strip one required binding from a cloned dispatch table and prove Gate 7 catches it!
		if ( cfg_.enforceBindingOmissionCanary ) {
			std::optional<ShaderBindingRecord> canaryTarget;
			for ( const auto& exp : expectedBindings ) {
				if ( exp.required ) {
					canaryTarget = exp;
					break;
				}
			}
			if ( canaryTarget.has_value() ) {
				rep.omissionCanaryExecuted = true;
				rep.omissionCanaryTargetBinding = canaryTarget->name;

				std::vector<ShaderBindingRecord> strippedLive;
				strippedLive.reserve( liveDispatchedBindings.size() );
				for ( const auto& lb : liveDispatchedBindings ) {
					const bool sameSlot = ( lb.kind == canaryTarget->kind && lb.slotIndex == canaryTarget->slotIndex );
					const bool sameName = ( !lb.name.empty() && !canaryTarget->name.empty() &&
											lb.name == canaryTarget->name && lb.kind == canaryTarget->kind );
					if ( !sameSlot && !sameName ) {
						strippedLive.push_back( lb );
					}
				}

				uint32_t canaryBound = 0u;
				const auto canaryDefects =
					auditBindingTables( expectedBindings, reflectedBindings, strippedLive, canaryBound );
				for ( const auto& cd : canaryDefects ) {
					if ( cd.defectClass == "CompiledButUnbound" && cd.slotIndex == canaryTarget->slotIndex &&
						 cd.kind == canaryTarget->kind ) {
						rep.omissionCanaryCaughtOmission = true;
						break;
					}
				}
				if ( !rep.omissionCanaryCaughtOmission ) {
					BindingProvenanceDefect failDef{};
					failDef.defectClass = "CanarySelfTestFailed";
					failDef.bindingName = canaryTarget->name;
					failDef.slotIndex = canaryTarget->slotIndex;
					failDef.kind = canaryTarget->kind;
					failDef.message = "Gate 7 omission-canary self-test failed to catch deliberately stripped binding '" +
									  canaryTarget->name + "'";
					failDef.fixHint = "Audit Gate 7 binding comparison logic immediately";
					rep.defects.push_back( std::move( failDef ) );
				}
			}
		}

		rep.elapsedMs = static_cast<double>( engine::build::detail::monotonicNowNs() - t0Ns ) * 1e-6;
		rep.passed = rep.defects.empty() &&
					 ( !cfg_.enforceBindingOmissionCanary || !rep.omissionCanaryExecuted ||
					   rep.omissionCanaryCaughtOmission );
		return rep;
	}

	// ========================================================================
	// Unified 7-Gate End-to-End Orchestrator (Live Metal 3.1)
	// ========================================================================

#ifdef __OBJC__
	[[nodiscard]] SevenGateVerificationReport
	runAllSevenGatesMetal( id<MTLDevice> device, id<MTLCommandQueue> queue, id<MTLLibrary> checkerLib,
						   const engine::build::FeatureCartridgeRegistry& registry,
						   std::span<const std::string> selectedFeatures, std::string_view entryPointName,
						   const engine::build::FeatureValidationEnvironment& env,
						   const CheckerMaterialParams& baselineMat, const CheckerMaterialParams& candidateMat,
						   std::span<const ShaderGraphDocument> shaderGraphs = {},
						   std::span<const ShaderBindingRecord> liveDispatchedBindingsOverride = {} ) const {
		SevenGateVerificationReport report{};
		if ( !cfg_.enabled ) {
			report.allPassed = true;
			report.disabledBypass = true;
			report.summaryPod.allPassed = 1u;
			report.summaryPod.disabledBypass = 1u;
			return report;
		}

		const uint64_t totalT0Ns = engine::build::detail::monotonicNowNs();

		// Gate 1
		report.gate1 = runGate1PreFlight( registry, selectedFeatures, env, shaderGraphs );

		// Gate 2
		if ( report.gate1.resolvedBundle.has_value() ) {
			report.gate2 = runGate2MetalCompile( device, report.gate1.resolvedBundle.value(), entryPointName );
		} else {
			report.gate2.passed = false;
			report.gate2.rawErrorCount = 1u;
			report.gate2.collapsedErrorCount = 1u;
		}

		// Gate 3
		report.gate3 = runGate3PhysicsAndCornerFuzzMetal( device, queue, checkerLib, candidateMat );

		// Gate 4
		report.gate4 = runGate4CpuMetalParityMetal( device, queue, checkerLib, candidateMat );

		// Gate 5
		if ( report.gate2.computePipeline != nil ) {
			report.gate5 = runGate5TbdrBudgetMetal( report.gate2.computePipeline, report.gate2.reflection, 4096u, 96u );
		} else {
			report.gate5.passed = false;
			report.gate5.violations.push_back( "Gate 2 produced no compute pipeline for TBDR reflection" );
		}

		// Gate 6
		report.gate6 = runGate6LookDevSphereMetal( device, queue, checkerLib, baselineMat, candidateMat );

		// Gate 7
		if ( report.gate1.resolvedBundle.has_value() ) {
			const auto expected = extractExpectedBindingsFromBundle( report.gate1.resolvedBundle.value() );
			id<MTLFunction> fnForFc =
				( report.gate2.unspecializedFunction != nil ) ? report.gate2.unspecializedFunction
															  : report.gate2.entryFunction;
			const auto reflected = extractMetalReflectionBindings( report.gate2.reflection, fnForFc );
			const std::span<const ShaderBindingRecord> liveSpan =
				liveDispatchedBindingsOverride.empty() ? std::span<const ShaderBindingRecord>( expected )
													   : liveDispatchedBindingsOverride;
			report.gate7 = runGate7BindingProvenance( expected, reflected, liveSpan );
		} else {
			report.gate7.passed = false;
		}

		report.totalElapsedMs = static_cast<double>( engine::build::detail::monotonicNowNs() - totalT0Ns ) * 1e-6;
		report.allPassed = report.gate1.passed && report.gate2.passed && report.gate3.passed && report.gate4.passed &&
						   report.gate5.passed && report.gate6.passed && report.gate7.passed;

		// Populate POD summary struct for telemetry & GPU-safe archival.
		auto fillGatePod = [&]( uint32_t idx, bool ok, uint32_t errs, uint32_t warns, float metric, double ms ) {
			CheckerGateStatusPod& g = report.summaryPod.gates[idx];
			g.gateIndex = idx + 1u;
			g.passed = ok ? 1u : 0u;
			g.errorCount = errs;
			g.warningCount = warns;
			g.primaryMetric = metric;
			g.elapsedMs = static_cast<float>( ms );
			if ( ok ) {
				report.summaryPod.passedGateMask |= ( 1u << idx );
			} else {
				report.summaryPod.failedGateMask |= ( 1u << idx );
			}
		};
		fillGatePod( 0u, report.gate1.passed,
					 static_cast<uint32_t>( report.gate1.oslViolations.size() + report.gate1.graphDiagnostics.errorCount() ),
					 0u, static_cast<float>( report.gate1.nodesVisited ), report.gate1.elapsedMs );
		fillGatePod( 1u, report.gate2.passed, report.gate2.collapsedErrorCount, report.gate2.rawWarningCount,
					 static_cast<float>( report.gate2.compileElapsedMs ), report.gate2.compileElapsedMs );
		fillGatePod( 2u, report.gate3.passed,
					 report.gate3.whiteFurnaceViolationCount + report.gate3.helmholtzViolationCount +
						 report.gate3.cornerCounters.nanCount + report.gate3.cornerCounters.infCount,
					 0u, report.gate3.whiteFurnaceMaxAlbedo, report.gate3.elapsedMs );
		fillGatePod( 3u, report.gate4.passed,
					 static_cast<uint32_t>( report.gate4.brdfReport.failureCount + report.gate4.fresnelReport.failureCount +
											report.gate4.lobesReport.failureCount ),
					 0u, static_cast<float>( report.gate4.maxOverallAbsErr ), report.gate4.elapsedMs );
		fillGatePod( 4u, report.gate5.passed, static_cast<uint32_t>( report.gate5.violations.size() ), 0u,
					 static_cast<float>( report.gate5.metrics.imageblockMemoryBytes ), report.gate5.elapsedMs );
		fillGatePod( 5u, report.gate6.passed, report.gate6.totalNanPixels, 0u, report.gate6.worstCiede2000Mean,
					 report.gate6.elapsedMs );
		fillGatePod( 6u, report.gate7.passed, static_cast<uint32_t>( report.gate7.defects.size() ), 0u,
					 static_cast<float>( report.gate7.verifiedBoundCount ), report.gate7.elapsedMs );

		report.summaryPod.allPassed = report.allPassed ? 1u : 0u;
		report.summaryPod.disabledBypass = 0u;
		report.summaryPod.totalElapsedMs = static_cast<float>( report.totalElapsedMs );
		report.summaryPod.rooflineGradeAscii = static_cast<uint32_t>( report.gate5.metrics.rooflineGrade );

		return report;
	}
#endif // __OBJC__
};

} // namespace engine::shaders

#endif // ORRA_SHADER_CHECKER_HPP_INCLUDED
