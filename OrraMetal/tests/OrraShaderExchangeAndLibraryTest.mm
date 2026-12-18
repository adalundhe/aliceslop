// ============================================================================
// OrraShaderExchangeAndLibraryTest.mm
// Live Apple Silicon Metal 3.1 GPU + C++20 Verification Suite for:
//   - OrraShaderExchange (Blender Cycles Metal JSON, Autodesk Maya .ma +
//     Hypershade/LookdevX JSON, MaterialX v1.39 .mtlx, OpenUSD UsdShade .usda,
//     glTF 2.0 PBR + 9 KHR extensions, Metal 3.1 + #line SourceMaps, UE5 HLSL
//     .ush + Parameter Manifest, Recursive OSL Ban, Zero-Silent-Drops, 4-Way
//     Cross-DCC Parity Harness with Lobe Attribution)
//   - OrraCanonicalShaderLibrary (All 64 Composable Feature Cartridges across
//     5 Families: White-Furnace <= 1.005, Helmholtz Reciprocity < 1e-4, Zero
//     NaN/Inf Corner-Case Fuzz, and Live CPU <-> Metal 3.1 GPU Parity < 1e-4)
//
// 100% Engine-Generic — zero game-specific dependencies or symbols.
// ============================================================================

#import <Foundation/Foundation.h>
#import <Metal/Metal.h>

#include "Engine/Core/Config.hpp"
#include "Engine/Shaders/OrraCanonicalShaderLibrary.hpp"
#include "Engine/Shaders/OrraShaderExchange.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <limits>
#include <stdexcept>
#include <string>
#include <unordered_set>
#include <vector>

namespace {

using namespace engine::core;
using namespace engine::shaders;

void need( bool ok, const std::string& msg, NSError* err = nil ) {
	if ( !ok ) {
		std::string full = "OrraShaderExchangeAndLibraryTest FAILED: " + msg;
		if ( err != nil ) {
			full += ": ";
			full += err.localizedDescription.UTF8String;
		}
		throw std::runtime_error( full );
	}
}

bool approxEq( float a, float b, float tol = 1.0e-3f ) noexcept {
	return std::isfinite( a ) && std::isfinite( b ) && std::fabs( a - b ) <= tol;
}

bool approxVec3( ExchangeVec3 a, ExchangeVec3 b, float tol = 1.0e-3f ) noexcept {
	return approxEq( a.x, b.x, tol ) && approxEq( a.y, b.y, tol ) && approxEq( a.z, b.z, tol );
}

bool allFinite4( ShF4 v ) noexcept {
	return std::isfinite( v.x ) && std::isfinite( v.y ) && std::isfinite( v.z ) && std::isfinite( v.w );
}

float maxAbsDiff3( ShF4 a, ShF4 b ) noexcept {
	return std::max( { std::fabs( a.x - b.x ), std::fabs( a.y - b.y ), std::fabs( a.z - b.z ) } );
}

std::string readTextFile( const std::string& path ) {
	std::ifstream file( path );
	need( bool( file ), "Unable to open file: " + path );
	return std::string{ std::istreambuf_iterator<char>( file ), std::istreambuf_iterator<char>() };
}

std::string stripPragmaOnce( std::string s ) {
	const std::string tag = "#pragma once";
	size_t pos = s.find( tag );
	while ( pos != std::string::npos ) {
		const size_t eol = s.find( '\n', pos );
		s.erase( pos, ( eol == std::string::npos ) ? ( s.size() - pos ) : ( eol - pos + 1u ) );
		pos = s.find( tag );
	}
	return s;
}

std::string concatMetalSources( const std::vector<std::string>& paths ) {
	std::string combined;
	for ( const std::string& p : paths ) {
		combined += "\n// --- " + p + " ---\n";
		combined += stripPragmaOnce( readTextFile( p ) );
		combined += "\n";
	}
	return combined;
}

id<MTLLibrary> compileMetalStrict( id<MTLDevice> gpu, const std::string& src, const char* label ) {
	MTLCompileOptions* opts = [MTLCompileOptions new];
	opts.languageVersion = MTLLanguageVersion3_1;
	opts.mathMode = MTLMathModeSafe;
	opts.mathFloatingPointFunctions = MTLMathFloatingPointFunctionsPrecise;
	NSError* err = nil;
	id<MTLLibrary> lib = [gpu newLibraryWithSource:[NSString stringWithUTF8String:src.c_str()]
										   options:opts
											 error:&err];
	need( lib != nil, std::string( "Metal 3.1 compile failed for " ) + label, err );
	need( err == nil, std::string( "Metal 3.1 compiler emitted warning (-Werror) for " ) + label, err );
	return lib;
}

ShF3 unitFromAngles( float thetaRad, float phiRad ) noexcept {
	const float st = std::sin( thetaRad );
	const float ct = std::cos( thetaRad );
	return ShF3{ st * std::cos( phiRad ), st * std::sin( phiRad ), ct };
}

// ============================================================================
// Suite 0: Strict Mirrored Config Validation & Negative Controls
// ============================================================================

struct LoadedConfigs {
	OrraShaderExchangeConfig exchangeCfg{};
	OrraCanonicalShaderLibraryConfig libraryCfg{};
};

LoadedConfigs testMirroredConfigs() {
	ConfigRegistry reg;
	auto exRes = OrraShaderExchangeConfig::loadDefaultConfig( reg );
	need( bool( exRes ), "Failed loading orra_shader_exchange_config.json: " +
							 ( exRes ? std::string{} : exRes.error().format() ) );
	const OrraShaderExchangeConfig exCfg = *exRes.value();
	need( exCfg.strictZeroSilentDrops && exCfg.forbidOslNodes && exCfg.preserveUdimTokens,
		  "Exchange config must default to strict zero-silent-drops, OSL ban, and UDIM preservation" );

	auto libRes = OrraCanonicalShaderLibraryConfig::loadDefaultConfig( reg );
	need( bool( libRes ), "Failed loading orra_canonical_shader_library_config.json: " +
							  ( libRes ? std::string{} : libRes.error().format() ) );
	const OrraCanonicalShaderLibraryConfig libCfg = *libRes.value();
	need( libCfg.enableCanonicalLibrary && libCfg.strictWhiteFurnaceGate &&
			  libCfg.whiteFurnaceEnergyLimit <= 1.0051f && libCfg.maxActiveCartridges == 64u,
		  "Canonical library config must default to strict white-furnace gate <= 1.005 and 64 cartridges" );

	// Negative control 1: unknown key rejected loudly on exchange config
	auto badExKey = reg.loadFromMemory<OrraShaderExchangeConfig>(
		"Test/ExBadKey",
		R"({"schema_version":1,"strict_zero_silent_drops":true,"forbid_osl_nodes":true,
		"max_group_flatten_depth":32,"max_nodes_per_graph":4096,"preserve_udim_tokens":true,
		"emit_metal_source_maps":true,"emit_ue5_manifest":true,"default_working_color_space":"linear_rec709",
		"default_maya_ocio_space":"ACEScg","parity_max_rms":0.035,"parity_max_ciede2000":3.0,
		"parity_min_ssim":0.96,"parity_max_centroid_shift_deg":2.5,"parity_max_white_furnace_delta":0.03,
		"parity_swatch_samples":64,"white_furnace_energy_limit":1.005,"unexpected_extra_key":true})" );
	need( !badExKey && badExKey.error().code == ConfigErrorCode::UnknownKey,
		  "Exchange config must reject unknown keys" );

	// Negative control 2: wrong schema version on library config
	auto badLibSchema = reg.loadFromMemory<OrraCanonicalShaderLibraryConfig>(
		"Test/LibBadSchema",
		R"({"schema_version":99,"enable_canonical_library":true,"strict_white_furnace_gate":true,
		"white_furnace_energy_limit":1.005,"white_furnace_samples":512,"max_cpu_gpu_parity_delta":0.0001,
		"max_reciprocity_delta":0.0001,"max_active_cartridges":64,"default_gpu_batch_capacity":4096,
		"gpu_threadgroup_size":64,"default_ambient_temp_k":295.15,"min_roughness_clamp":0.03,
		"enable_decay_coupling":true,"enable_stylized_and_sensor_family":true})" );
	need( !badLibSchema && badLibSchema.error().code == ConfigErrorCode::SchemaVersionMismatch,
		  "Library config must reject schema_version mismatch" );

	// Negative control 3: out-of-range white_furnace_energy_limit on library config
	auto badLibRange = reg.loadFromMemory<OrraCanonicalShaderLibraryConfig>(
		"Test/LibBadRange",
		R"({"schema_version":1,"enable_canonical_library":true,"strict_white_furnace_gate":true,
		"white_furnace_energy_limit":1.5,"white_furnace_samples":512,"max_cpu_gpu_parity_delta":0.0001,
		"max_reciprocity_delta":0.0001,"max_active_cartridges":64,"default_gpu_batch_capacity":4096,
		"gpu_threadgroup_size":64,"default_ambient_temp_k":295.15,"min_roughness_clamp":0.03,
		"enable_decay_coupling":true,"enable_stylized_and_sensor_family":true})" );
	need( !badLibRange && badLibRange.error().code == ConfigErrorCode::RangeViolation,
		  "Library config must reject out-of-range white_furnace_energy_limit" );

	std::printf( "[PASS] Suite 0: Mirrored configs loaded & strict negative controls verified.\n" );
	return LoadedConfigs{ exCfg, libCfg };
}

// ============================================================================
// Suite 1: Blender Principled v4 + Nested ShaderNodeGroup Round-Trip (0 Drops)
// ============================================================================

CanonicalShaderGraph testBlenderPrincipledRoundTrip( const OrraShaderExchangeConfig& cfg ) {
	const std::string blenderJson = R"({
	  "name": "HeroCoatFabric",
	  "working_color_space": "linear_rec709",
	  "nodes": [
	    {
	      "name": "OuterCoatGroup",
	      "type": "ShaderNodeGroup",
	      "node_tree": {
	        "name": "OuterTree",
	        "nodes": [
	          {
	            "name": "MidDetailGroup",
	            "type": "ShaderNodeGroup",
	            "node_tree": {
	              "name": "MidTree",
	              "nodes": [
	                {
	                  "name": "InnerSurfaceGroup",
	                  "type": "ShaderNodeGroup",
	                  "node_tree": {
	                    "name": "InnerTree",
	                    "nodes": [
	                      {
	                        "name": "AlbedoUDIM",
	                        "type": "ShaderNodeTexImage",
	                        "filepath": "textures/cloth_albedo.<UDIM>.exr",
	                        "colorspace": "sRGB",
	                        "is_udim": true,
	                        "udim_tiles": [1001, 1002, 1011]
	                      },
	                      {
	                        "name": "WeaveNoise",
	                        "type": "ShaderNodeTexNoise",
	                        "inputs": {"Scale": 18.5, "Detail": 4.0, "Roughness": 0.62, "Distortion": 0.15}
	                      },
	                      {
	                        "name": "VoronoiPores",
	                        "type": "ShaderNodeTexVoronoi",
	                        "inputs": {"Scale": 32.0}
	                      },
	                      {
	                        "name": "WaveGrain",
	                        "type": "ShaderNodeTexWave",
	                        "inputs": {"Scale": 10.0, "Distortion": 1.2}
	                      },
	                      {
	                        "name": "GaborAniso",
	                        "type": "ShaderNodeTexGabor",
	                        "inputs": {"Scale": 14.0}
	                      },
	                      {
	                        "name": "ToneRamp",
	                        "type": "ShaderNodeValToRGB",
	                        "stops": [
	                          {"position": 0.0, "color": [0.1, 0.1, 0.12, 1.0]},
	                          {"position": 1.0, "color": [0.85, 0.80, 0.76, 1.0]}
	                        ]
	                      },
	                      {
	                        "name": "MicroBump",
	                        "type": "ShaderNodeBump",
	                        "inputs": {"Strength": 0.42, "Distance": 0.008}
	                      },
	                      {
	                        "name": "NormalDetail",
	                        "type": "ShaderNodeNormalMap",
	                        "inputs": {"Strength": 0.85}
	                      },
	                      {
	                        "name": "SurfaceDisp",
	                        "type": "ShaderNodeDisplacement",
	                        "inputs": {"Scale": 0.015}
	                      },
	                      {
	                        "name": "Principled BSDF",
	                        "type": "ShaderNodeBsdfPrincipled",
	                        "inputs": {
	                          "Base Color": [0.42, 0.19, 0.24, 1.0],
	                          "Metallic": 0.12,
	                          "Roughness": 0.36,
	                          "IOR": 1.54,
	                          "Alpha": 0.98,
	                          "Normal": [0.0, 0.0, 1.0],
	                          "Subsurface Weight": 0.18,
	                          "Subsurface Radius": [0.95, 0.32, 0.18],
	                          "Subsurface Scale": 0.035,
	                          "Subsurface Anisotropy": 0.25,
	                          "Specular IOR Level": 0.55,
	                          "Specular Tint": [0.96, 0.92, 0.90, 1.0],
	                          "Anisotropic": 0.48,
	                          "Anisotropic Rotation": 0.32,
	                          "Coat Weight": 0.44,
	                          "Coat Roughness": 0.09,
	                          "Coat IOR": 1.52,
	                          "Coat Tint": [0.98, 0.96, 0.94, 1.0],
	                          "Coat Normal": [0.0, 0.0, 1.0],
	                          "Sheen Weight": 0.68,
	                          "Sheen Roughness": 0.38,
	                          "Sheen Tint": [0.92, 0.78, 0.82, 1.0],
	                          "Emission Color": [0.02, 0.01, 0.03, 1.0],
	                          "Emission Strength": 0.15,
	                          "Thin Film Thickness": 340.0,
	                          "Thin Film IOR": 1.46,
	                          "Transmission Weight": 0.05
	                        }
	                      }
	                    ],
	                    "links": [
	                      {"from_node": "AlbedoUDIM", "from_socket": "Color", "to_node": "Principled BSDF", "to_socket": "Base Color"},
	                      {"from_node": "WeaveNoise", "from_socket": "Fac", "to_node": "Principled BSDF", "to_socket": "Roughness"}
	                    ]
	                  }
	                }
	              ],
	              "links": []
	            }
	          }
	        ],
	        "links": []
	      }
	    },
	    {"name": "MixPass", "type": "ShaderNodeMixShader", "inputs": {"Fac": 0.25}},
	    {"name": "Material Output", "type": "ShaderNodeOutputMaterial"}
	  ],
	  "links": []
	})";

	const ExchangeReport imp1 = importBlenderNodeTreeJson( blenderJson, cfg );
	need( imp1.ok, "Blender Principled v4 nested ShaderNodeGroup import must succeed" );
	need( !imp1.oslViolationDetected, "Clean Blender graph must not trigger OSL violation" );
	need( imp1.droppedCount == 0u,
		  "Expected 0 dropped sockets on Blender Principled v4 import, got " + std::to_string( imp1.droppedCount ) );
	need( imp1.graph.maxGroupDepthSeen == 3u && imp1.graph.flattenedGroupStack.size() == 3u,
		  "Expected recursive flattening of 3 nested ShaderNodeGroups" );
	need( imp1.graph.textures.size() == 1u && imp1.graph.textures[0].isUdim &&
			  imp1.graph.textures[0].udimTiles.size() == 3u &&
			  imp1.graph.textures[0].targetSocket == "Base Color",
		  "UDIM texture tracking and target socket wiring failed on Blender import" );
	need( imp1.graph.procedurals.size() == 8u, "Expected 8 Blender procedural/relief nodes flattened" );

	// Export back to native Blender Cycles Metal JSON (ZERO OSL)
	const ExportArtifact exp = exportBlenderNodeTreeJson( imp1.graph, cfg );
	need( exp.ok && !exp.primaryText.empty(), "Blender JSON export failed" );
	need( exp.primaryText.find( "ShaderNodeScript" ) == std::string::npos,
		  "Exported Blender JSON must NEVER contain ShaderNodeScript (OSL)" );

	// Re-import exported Blender JSON and verify lossless round-trip parity!
	const ExchangeReport imp2 = importBlenderNodeTreeJson( exp.primaryText, cfg );
	need( imp2.ok && imp2.droppedCount == 0u,
		  "Blender round-trip re-import failed or dropped sockets" );
	need( approxVec3( imp1.graph.params.baseColor, imp2.graph.params.baseColor ) &&
			  approxEq( imp1.graph.params.metallic, imp2.graph.params.metallic ) &&
			  approxEq( imp1.graph.params.roughness, imp2.graph.params.roughness ) &&
			  approxEq( imp1.graph.params.ior, imp2.graph.params.ior ) &&
			  approxEq( imp1.graph.params.coatWeight, imp2.graph.params.coatWeight ) &&
			  approxEq( imp1.graph.params.coatRoughness, imp2.graph.params.coatRoughness ) &&
			  approxEq( imp1.graph.params.sheenWeight, imp2.graph.params.sheenWeight ) &&
			  approxEq( imp1.graph.params.sheenRoughness, imp2.graph.params.sheenRoughness ) &&
			  approxEq( imp1.graph.params.thinFilmThicknessNm, imp2.graph.params.thinFilmThicknessNm ) &&
			  approxEq( imp1.graph.params.thinFilmIor, imp2.graph.params.thinFilmIor ) &&
			  approxEq( imp1.graph.params.subsurfaceWeight, imp2.graph.params.subsurfaceWeight ) &&
			  approxEq( imp1.graph.params.transmissionWeight, imp2.graph.params.transmissionWeight ) &&
			  approxEq( imp1.graph.params.anisotropic, imp2.graph.params.anisotropic ),
		  "Blender Principled v4 round-trip parameter mismatch" );
	need( imp2.graph.textures.size() == 1u && imp2.graph.textures[0].isUdim &&
			  imp2.graph.textures[0].udimTiles.size() == 3u,
		  "Blender round-trip lost UDIM tile metadata" );

	// Hair Principled round-trip check
	const std::string hairJson = R"({
	  "name": "StrandHairMat",
	  "nodes": [
	    {
	      "name": "HairBSDF",
	      "type": "ShaderNodeBsdfHairPrincipled",
	      "inputs": {
	        "Color": [0.28, 0.16, 0.10, 1.0],
	        "Melanin": 0.72,
	        "Melanin Redness": 0.45,
	        "Roughness": 0.24,
	        "Radial Roughness": 0.31,
	        "Coat": 0.2,
	        "IOR": 1.55,
	        "Offset": 2.5
	      }
	    }
	  ],
	  "links": []
	})";
	const ExchangeReport hairImp = importBlenderNodeTreeJson( hairJson, cfg );
	need( hairImp.ok && hairImp.droppedCount == 0u && hairImp.graph.params.isHairShader &&
			  approxEq( hairImp.graph.params.hairMelanin, 0.72f ),
		  "Blender Hair Principled import failed" );
	const ExportArtifact hairExp = exportBlenderNodeTreeJson( hairImp.graph, cfg );
	const ExchangeReport hairReImp = importBlenderNodeTreeJson( hairExp.primaryText, cfg );
	need( hairReImp.ok && hairReImp.droppedCount == 0u &&
			  approxEq( hairReImp.graph.params.hairMelanin, 0.72f ),
		  "Blender Hair Principled round-trip failed" );

	// Zero-silent-drops negative control: unknown socket must fail in strict mode
	const std::string droppedSocketJson = R"({
	  "name": "StrictDropTest",
	  "nodes": [
	    {
	      "name": "Principled BSDF",
	      "type": "ShaderNodeBsdfPrincipled",
	      "inputs": {"Base Color": [0.5, 0.5, 0.5, 1.0], "UnsupportedLegacySocket": 0.77}
	    }
	  ],
	  "links": []
	})";
	const ExchangeReport dropRep = importBlenderNodeTreeJson( droppedSocketJson, cfg );
	need( !dropRep.ok && dropRep.droppedCount == 1u,
		  "Strict zero-silent-drops must fail loudly on unrecognized Blender socket" );

	std::printf( "[PASS] Suite 1: Blender Principled v4 + 3-deep ShaderNodeGroup + Hair round-trip (0 drops, "
				 "mapped=%u, strict-drop negative control verified).\n",
				 imp1.mappedCount );
	return imp1.graph;
}

// ============================================================================
// Suite 2: Recursive OSL Ban (Blender ShaderNodeScript + Maya oslShader/aiOslShader)
// ============================================================================

void testRecursiveOslBan( const OrraShaderExchangeConfig& cfg ) {
	// 2a. Blender ShaderNodeScript nested 3 levels deep inside ShaderNodeGroup
	const std::string nestedBlenderOsl = R"({
	  "name": "BadBlenderOslMat",
	  "nodes": [
	    {
	      "name": "GroupL1",
	      "type": "ShaderNodeGroup",
	      "node_tree": {
	        "nodes": [
	          {
	            "name": "GroupL2",
	            "type": "ShaderNodeGroup",
	            "node_tree": {
	              "nodes": [
	                {
	                  "name": "GroupL3",
	                  "type": "ShaderNodeGroup",
	                  "node_tree": {
	                    "nodes": [
	                      {"name": "SneakyOslScript", "type": "ShaderNodeScript"}
	                    ]
	                  }
	                }
	              ]
	            }
	          }
	        ]
	      }
	    }
	  ]
	})";
	const ExchangeReport bOsl = importBlenderNodeTreeJson( nestedBlenderOsl, cfg );
	need( !bOsl.ok && bOsl.oslViolationDetected,
		  "Must HARD FAIL on deeply nested Blender ShaderNodeScript" );
	need( bOsl.oslViolationPath.find( "GroupL1/GroupL2/GroupL3/SneakyOslScript" ) != std::string::npos,
		  "Blender OSL violation must report full nested ShaderNodeGroup stack path, got: " +
			  bOsl.oslViolationPath );

	// 2b. Maya ASCII .ma oslShader inside nested container hierarchy
	const std::string mayaMaOsl = R"(
		//Maya ASCII 2025 scene
		createNode container -n "OuterLookContainer";
		createNode container -n "InnerProcContainer" -p "OuterLookContainer";
		createNode oslShader -n "ForbiddenMayaOsl" -p "InnerProcContainer";
	)";
	const ExchangeReport mOsl1 = importMayaAsciiMa( mayaMaOsl, cfg );
	need( !mOsl1.ok && mOsl1.oslViolationDetected &&
			  mOsl1.oslViolationPath.find( "OuterLookContainer/InnerProcContainer/ForbiddenMayaOsl" ) !=
				  std::string::npos,
		  "Must HARD FAIL on nested Maya .ma oslShader with full container stack path" );

	// 2c. Maya ASCII .ma Arnold aiOslShader inside nested container
	const std::string mayaMaAiOsl = R"(
		createNode container -n "ArnoldGraphBox";
		createNode aiOslShader -n "HiddenArnoldOsl" -p "ArnoldGraphBox";
	)";
	const ExchangeReport mOsl2 = importMayaAsciiMa( mayaMaAiOsl, cfg );
	need( !mOsl2.ok && mOsl2.oslViolationDetected &&
			  mOsl2.oslViolationPath.find( "ArnoldGraphBox/HiddenArnoldOsl" ) != std::string::npos,
		  "Must HARD FAIL on nested Maya .ma aiOslShader with full container stack path" );

	// 2d. Maya LookdevX JSON aiOslShader inside nested compound
	const std::string mayaJsonOsl = R"({
	  "name": "BadLookdevX",
	  "nodes": [
	    {
	      "name": "LdxCompoundA",
	      "type": "compound",
	      "compound": {
	        "nodes": [
	          {
	            "name": "LdxCompoundB",
	            "type": "nodegraph",
	            "nodegraph": {
	              "nodes": [
	                {"name": "NestedAiOsl", "type": "aiOslShader"}
	              ]
	            }
	          }
	        ]
	      }
	    }
	  ]
	})";
	const ExchangeReport mOsl3 = importMayaJson( mayaJsonOsl, cfg );
	need( !mOsl3.ok && mOsl3.oslViolationDetected &&
			  mOsl3.oslViolationPath.find( "LdxCompoundA/LdxCompoundB/NestedAiOsl" ) != std::string::npos,
		  "Must HARD FAIL on nested Maya LookdevX aiOslShader with full compound stack path" );

	std::printf( "[PASS] Suite 2: Recursive OSL ban caught Blender ShaderNodeScript + Maya oslShader & "
				 "aiOslShader at deep nesting with full stack paths.\n" );
}

// ============================================================================
// Suite 3: Autodesk Maya ASCII .ma + LookdevX JSON Round-Trip
// ============================================================================

void testMayaAsciiAndLookdevXRoundTrip( const OrraShaderExchangeConfig& cfg ) {
	const std::string mayaMa = R"(
		//Maya ASCII 2025 scene
		requires maya "2025";
		createNode container -n "CharacterAssetContainer";
		createNode shadingEngine -n "HeroArmorSG";
		createNode openPBRSurface -n "HeroArmorMat" -p "CharacterAssetContainer";
			setAttr ".baseWeight" 0.95;
			setAttr ".baseColor" -type "float3" 0.34 0.42 0.56;
			setAttr ".baseMetalness" 0.25;
			setAttr ".specularWeight" 1.0;
			setAttr ".specularRoughness" 0.28;
			setAttr ".specularIOR" 1.56;
			setAttr ".specularRoughnessAnisotropy" 0.35;
			setAttr ".coatWeight" 0.62;
			setAttr ".coatRoughness" 0.08;
			setAttr ".coatIOR" 1.54;
			setAttr ".coatColor" -type "float3" 0.98 0.97 0.95;
			setAttr ".fuzzWeight" 0.32;
			setAttr ".fuzzRoughness" 0.44;
			setAttr ".fuzzColor" -type "float3" 0.85 0.88 0.94;
			setAttr ".subsurfaceWeight" 0.14;
			setAttr ".subsurfaceRadius" -type "float3" 0.8 0.3 0.2;
			setAttr ".subsurfaceRadiusScale" 0.04;
			setAttr ".transmissionWeight" 0.08;
			setAttr ".emissionLuminance" 0.05;
			setAttr ".emissionColor" -type "float3" 0.1 0.2 0.3;
			setAttr ".geometryOpacity" 0.99;
		createNode standardSurface -n "LegacyCheckMat";
			setAttr ".sheen" 0.32;
			setAttr ".sheenRoughness" 0.44;
		createNode aiStandardSurface -n "ArnoldCheckMat";
			setAttr ".specularIOR" 1.56;
		createNode place2dTexture -n "albedoPlace2d";
			setAttr ".repeatU" 2.5;
			setAttr ".repeatV" 2.5;
			setAttr ".offsetU" 0.1;
			setAttr ".offsetV" -0.05;
			setAttr ".rotateUV" 15.0;
		createNode file -n "albedoFile" -p "CharacterAssetContainer";
			setAttr ".fileTextureName" -type "string" "assets/textures/armor_base.<UDIM>.exr";
			setAttr ".colorSpace" -type "string" "ACEScg";
			setAttr ".uvTilingMode" 3;
		createNode bump2d -n "microBump";
			setAttr ".bumpDepth" 0.35;
			setAttr ".bumpInterp" 0;
		createNode aiNormalMap -n "detailNormal";
			setAttr ".strength" 0.8;
		createNode remapValue -n "roughRemap";
			setAttr ".inputMin" 0.0;
			setAttr ".inputMax" 1.0;
			setAttr ".outputMin" 0.15;
			setAttr ".outputMax" 0.65;
		createNode ramp -n "wearRamp";
			setAttr ".colorEntryList[0].position" 0.0;
			setAttr ".colorEntryList[0].color" -type "float3" 0.1 0.1 0.1;
			setAttr ".colorEntryList[1].position" 1.0;
			setAttr ".colorEntryList[1].color" -type "float3" 0.9 0.9 0.9;
		createNode aiNoise -n "patinaNoise";
			setAttr ".scale" 12.0;
			setAttr ".octaves" 5;
			setAttr ".distortion" 0.3;
		createNode aiThinFilm -n "oxideFilm";
			setAttr ".thickness" 380.0;
			setAttr ".ior" 1.48;
		connectAttr "albedoPlace2d.outUV" "albedoFile.uvCoord";
		connectAttr "albedoFile.outColor" "HeroArmorMat.baseColor";
		connectAttr "microBump.outNormal" "HeroArmorMat.geometryNormal";
		connectAttr "HeroArmorMat.outColor" "HeroArmorSG.surfaceShader";
	)";

	const ExchangeReport imp = importMayaAsciiMa( mayaMa, cfg );
	need( imp.ok && imp.droppedCount == 0u,
		  "Maya ASCII .ma import failed or dropped attributes (dropped=" + std::to_string( imp.droppedCount ) + ")" );
	need( imp.graph.textures.size() == 1u && imp.graph.textures[0].colorSpace == ColorSpaceId::AcesCg &&
			  imp.graph.textures[0].isUdim &&
			  imp.graph.textures[0].filePath.find( "<UDIM>" ) != std::string::npos &&
			  approxEq( imp.graph.textures[0].repeatU, 2.5f ) &&
			  approxEq( imp.graph.textures[0].rotateUvDeg, 15.0f ),
		  "Maya .ma file texture OCIO ACEScg / <UDIM> / place2dTexture wiring failed" );
	need( approxEq( imp.graph.params.thinFilmThicknessNm, 380.0f ) &&
			  approxEq( imp.graph.params.thinFilmIor, 1.48f ) &&
			  approxEq( imp.graph.params.coatWeight, 0.62f ) &&
			  approxEq( imp.graph.params.sheenWeight, 0.32f ),
		  "Maya .ma physical parameter extraction mismatch" );

	// Export back to Maya ASCII .ma and re-import
	const ExportArtifact maExp = exportMayaAsciiMa( imp.graph, cfg );
	need( maExp.ok && maExp.primaryText.find( "createNode openPBRSurface" ) != std::string::npos &&
			  maExp.primaryText.find( "ACEScg" ) != std::string::npos &&
			  maExp.primaryText.find( "<UDIM>" ) != std::string::npos &&
			  maExp.primaryText.find( "oslShader" ) == std::string::npos,
		  "Exported Maya .ma missing required openPBRSurface/ACEScg/<UDIM> or contains OSL" );

	const ExchangeReport maReImp = importMayaAsciiMa( maExp.primaryText, cfg );
	need( maReImp.ok && maReImp.droppedCount == 0u, "Maya .ma round-trip re-import failed" );
	need( approxVec3( imp.graph.params.baseColor, maReImp.graph.params.baseColor ) &&
			  approxEq( imp.graph.params.metallic, maReImp.graph.params.metallic ) &&
			  approxEq( imp.graph.params.roughness, maReImp.graph.params.roughness ) &&
			  approxEq( imp.graph.params.ior, maReImp.graph.params.ior ) &&
			  approxEq( imp.graph.params.coatWeight, maReImp.graph.params.coatWeight ) &&
			  approxEq( imp.graph.params.sheenWeight, maReImp.graph.params.sheenWeight ) &&
			  approxEq( imp.graph.params.thinFilmThicknessNm, maReImp.graph.params.thinFilmThicknessNm ) &&
			  maReImp.graph.textures.size() == 1u && maReImp.graph.textures[0].colorSpace == ColorSpaceId::AcesCg &&
			  maReImp.graph.textures[0].isUdim,
		  "Maya .ma round-trip lost parameter, OCIO ACEScg, or UDIM parity" );

	// Export to Maya LookdevX JSON and re-import
	const ExportArtifact ldxExp = exportMayaLookdevXJson( imp.graph, cfg );
	need( ldxExp.ok && ldxExp.primaryText.find( "openPBRSurface" ) != std::string::npos &&
			  ldxExp.primaryText.find( "ACEScg" ) != std::string::npos,
		  "Maya LookdevX JSON export failed" );
	const ExchangeReport ldxReImp = importMayaJson( ldxExp.primaryText, cfg );
	need( ldxReImp.ok && ldxReImp.droppedCount == 0u &&
			  approxEq( imp.graph.params.coatWeight, ldxReImp.graph.params.coatWeight ) &&
			  ldxReImp.graph.textures.size() == 1u &&
			  ldxReImp.graph.textures[0].colorSpace == ColorSpaceId::AcesCg && ldxReImp.graph.textures[0].isUdim,
		  "Maya LookdevX JSON round-trip failed" );

	// Test Arnold aiStandardHair + aiCarPaint + aiLayerShader + aiMixShader
	const std::string arnoldExtras = R"(
		createNode aiCarPaint -n "MetallicLacquer";
			setAttr ".baseColor" -type "float3" 0.08 0.16 0.42;
			setAttr ".baseRoughness" 0.22;
			setAttr ".specularFlakeColor" -type "float3" 0.72 0.84 1.0;
			setAttr ".specularFlakeRoughness" 0.16;
			setAttr ".flakeDensity" 0.75;
			setAttr ".coat" 0.95;
			setAttr ".coatRoughness" 0.04;
			setAttr ".coatIOR" 1.56;
		createNode aiLayerShader -n "TopLayerMix";
			setAttr ".enable1" yes;
			setAttr ".mix1" 0.4;
		createNode aiMixShader -n "BlendNode";
			setAttr ".mix" 0.35;
			setAttr ".mode" 0;
	)";
	const ExchangeReport carRep = importMayaAsciiMa( arnoldExtras, cfg );
	need( carRep.ok && carRep.droppedCount == 0u && carRep.graph.params.isCarPaint &&
			  approxEq( carRep.graph.params.flakeDensity, 0.75f ),
		  "Arnold aiCarPaint / aiLayerShader / aiMixShader import failed" );

	std::printf( "[PASS] Suite 3: Autodesk Maya .ma (standardSurface/openPBRSurface/aiStandardSurface/aiCarPaint/"
				 "file+ACEScg+UDIM/bump2d/aiNormalMap/remapValue/ramp/aiNoise/aiThinFilm) & LookdevX JSON "
				 "round-trip verified (0 drops).\n" );
}

// ============================================================================
// Suite 4: Multi-Target Open Standards & Live-Compiled Metal 3.1 + UE5 HLSL
// ============================================================================

void testMultiTargetStandardsAndCodegen( id<MTLDevice> gpu, const CanonicalShaderGraph& canonical,
										 const OrraShaderExchangeConfig& cfg ) {
	// 4a. MaterialX v1.39 (.mtlx) round-trip
	const ExportArtifact mtlx = exportMaterialX( canonical, cfg );
	need( mtlx.ok && mtlx.primaryText.find( "version=\"1.39\"" ) != std::string::npos &&
			  mtlx.primaryText.find( "<open_pbr_surface" ) != std::string::npos,
		  "MaterialX v1.39 export failed" );
	const ExchangeReport mtlxImp = importMaterialX( mtlx.primaryText, cfg );
	need( mtlxImp.ok && mtlxImp.droppedCount == 0u &&
			  approxVec3( canonical.params.baseColor, mtlxImp.graph.params.baseColor ) &&
			  approxEq( canonical.params.roughness, mtlxImp.graph.params.roughness ) &&
			  approxEq( canonical.params.coatWeight, mtlxImp.graph.params.coatWeight ) &&
			  approxEq( canonical.params.sheenWeight, mtlxImp.graph.params.sheenWeight ) &&
			  approxEq( canonical.params.thinFilmThicknessNm, mtlxImp.graph.params.thinFilmThicknessNm ),
		  "MaterialX v1.39 round-trip parity failed" );

	// 4b. OpenUSD UsdShade (.usda) round-trip
	const ExportArtifact usda = exportUsdShadeUsda( canonical, cfg );
	need( usda.ok && usda.primaryText.find( "#usda 1.0" ) != std::string::npos &&
			  usda.primaryText.find( "UsdPreviewSurface" ) != std::string::npos &&
			  usda.primaryText.find( "ND_open_pbr_surface_surfaceshader" ) != std::string::npos &&
			  usda.primaryText.find( "outputs:mtlx:surface" ) != std::string::npos,
		  "OpenUSD UsdShade .usda export failed" );
	const ExchangeReport usdaImp = importUsdShadeUsda( usda.primaryText, cfg );
	need( usdaImp.ok && approxVec3( canonical.params.baseColor, usdaImp.graph.params.baseColor ) &&
			  approxEq( canonical.params.coatWeight, usdaImp.graph.params.coatWeight ) &&
			  approxEq( canonical.params.sheenWeight, usdaImp.graph.params.sheenWeight ) &&
			  approxEq( canonical.params.thinFilmThicknessNm, usdaImp.graph.params.thinFilmThicknessNm ),
		  "OpenUSD UsdShade .usda round-trip parity failed" );

	// 4c. glTF 2.0 PBR (+ all 9 KHR_materials_* extensions) round-trip
	const ExportArtifact gltf = exportGltfPbrJson( canonical, cfg );
	need( gltf.ok, "glTF 2.0 PBR export failed" );
	const std::array<const char*, 9> reqExts{ {
		"KHR_materials_sheen",
		"KHR_materials_clearcoat",
		"KHR_materials_iridescence",
		"KHR_materials_transmission",
		"KHR_materials_volume",
		"KHR_materials_anisotropy",
		"KHR_materials_dispersion",
		"KHR_materials_ior",
		"KHR_materials_specular",
	} };
	for ( const char* ext : reqExts ) {
		need( gltf.primaryText.find( ext ) != std::string::npos,
			  std::string( "glTF 2.0 export missing extension: " ) + ext );
	}
	const ExchangeReport gltfImp = importGltfPbrJson( gltf.primaryText, cfg );
	need( gltfImp.ok && approxVec3( canonical.params.baseColor, gltfImp.graph.params.baseColor ) &&
			  approxEq( canonical.params.coatWeight, gltfImp.graph.params.coatWeight ) &&
			  approxEq( canonical.params.ior, gltfImp.graph.params.ior ) &&
			  approxEq( canonical.params.thinFilmThicknessNm, gltfImp.graph.params.thinFilmThicknessNm ) &&
			  approxEq( canonical.params.anisotropic, gltfImp.graph.params.anisotropic ),
		  "glTF 2.0 PBR round-trip parity failed" );

	// 4d. Metal 3.1 export with #line SourceMaps + LIVE strict -Werror GPU compilation!
	const ExportArtifact msl = exportMetal31( canonical, cfg );
	need( msl.ok && msl.primaryText.find( "#line " ) != std::string::npos && !msl.secondaryManifest.empty(),
		  "Metal 3.1 export missing #line SourceMaps or sidecar manifest" );
	auto smParsed = parseConfigJson( msl.secondaryManifest, "<metal_sourcemap>" );
	need( bool( smParsed ) && smParsed.value().isObject(), "Metal SourceMap JSON manifest is invalid" );
	id<MTLLibrary> exportedLib = compileMetalStrict( gpu, msl.primaryText, "ExportedMetal31Shader" );
	need( exportedLib != nil, "Exported Metal 3.1 shader failed live Metal 3.1 -Werror compilation" );

	// 4e. UE5 HLSL .ush + strict JSON Material Function Parameter Manifest
	const ExportArtifact ue5 = exportUe5HlslUsh( canonical, cfg );
	need( ue5.ok && ue5.primaryText.find( "FOrraUe5_" ) != std::string::npos &&
			  ue5.primaryText.find( "OrraEvaluateUe5_" ) != std::string::npos && !ue5.secondaryManifest.empty(),
		  "UE5 HLSL .ush export missing struct/function or parameter manifest" );
	auto ue5Man = parseConfigJson( ue5.secondaryManifest, "<ue5_manifest>" );
	need( bool( ue5Man ) && ue5Man.value().isObject(), "UE5 Material Function parameter manifest JSON is invalid" );

	std::printf( "[PASS] Suite 4: MaterialX v1.39, OpenUSD .usda, glTF 2.0 (9 KHR extensions), live-compiled "
				 "Metal 3.1 (#line SourceMaps), and UE5 HLSL (.ush + manifest) verified.\n" );
}

// ============================================================================
// Suite 5: 4-Way Cross-DCC Parity Harness & Automated Lobe Attribution
// ============================================================================

void testCrossDccParityHarness( const CanonicalShaderGraph& canonical, const OrraShaderExchangeConfig& cfg ) {
	// 5a. Unified matched material across all 4 backends must PASS all parity gates
	const CrossDccParityReport baseline = CrossDccParityHarness::evaluateFourWayUnified( canonical, cfg );
	need( baseline.allPassed, "Matched 4-way cross-DCC parity failed: " + baseline.summary );
	need( baseline.pairs.size() == 6u, "Expected 6 pairwise comparisons across 4 DCC backends" );
	need( baseline.whiteFurnaceBlender <= cfg.whiteFurnaceEnergyLimit &&
			  baseline.whiteFurnaceMaya <= cfg.whiteFurnaceEnergyLimit &&
			  baseline.whiteFurnaceOrraMetal <= cfg.whiteFurnaceEnergyLimit &&
			  baseline.whiteFurnaceUe5Hlsl <= cfg.whiteFurnaceEnergyLimit,
		  "All 4 cross-DCC reference evaluators must obey White-Furnace <= 1.005" );

	// 5b. Synthetic Sheen mismatch on Maya -> must detect mismatch and pinpoint ParityLobeKind::Sheen
	CanonicalPbrMaterialParams badSheen = canonical.params;
	badSheen.sheenWeight = 0.0f;
	const PairwiseParityMetrics sheenPair = CrossDccParityHarness::comparePair(
		ParityBackendKind::OrraMetal31, canonical.params, ParityBackendKind::MayaOpenPbr, badSheen, cfg );
	need( !sheenPair.passedThresholds && sheenPair.dominantMismatchLobe == ParityLobeKind::Sheen,
		  "Parity harness failed to pinpoint synthetic Sheen mismatch (attributed: " +
			  std::string( parityLobeName( sheenPair.dominantMismatchLobe ) ) + ")" );

	// 5c. Synthetic GGX Roughness mismatch on UE5 -> must pinpoint ParityLobeKind::GgxSpecular
	CanonicalPbrMaterialParams specBase = canonical.params;
	specBase.thinFilmThicknessNm = 0.0f;
	specBase.coatWeight = 0.0f;
	specBase.sheenWeight = 0.0f;
	specBase.metallic = 0.85f;
	specBase.roughness = 0.20f;
	CanonicalPbrMaterialParams badRough = specBase;
	badRough.roughness = 0.82f;
	const PairwiseParityMetrics roughPair = CrossDccParityHarness::comparePair(
		ParityBackendKind::OrraMetal31, specBase, ParityBackendKind::Ue5Hlsl, badRough, cfg );
	need( !roughPair.passedThresholds && roughPair.dominantMismatchLobe == ParityLobeKind::GgxSpecular,
		  "Parity harness failed to pinpoint synthetic GGX Roughness mismatch (attributed: " +
			  std::string( parityLobeName( roughPair.dominantMismatchLobe ) ) + ")" );

	// 5d. Synthetic Clearcoat mismatch -> must pinpoint ParityLobeKind::Clearcoat
	CanonicalPbrMaterialParams coatBase = canonical.params;
	coatBase.sheenWeight = 0.0f;
	coatBase.thinFilmThicknessNm = 0.0f;
	coatBase.coatWeight = 0.95f;
	coatBase.coatRoughness = 0.22f;
	CanonicalPbrMaterialParams badCoat = coatBase;
	badCoat.coatWeight = 0.0f;
	const PairwiseParityMetrics coatPair = CrossDccParityHarness::comparePair(
		ParityBackendKind::BlenderCyclesMetal, coatBase, ParityBackendKind::OrraMetal31, badCoat, cfg );
	need( !coatPair.passedThresholds && coatPair.dominantMismatchLobe == ParityLobeKind::Clearcoat,
		  "Parity harness failed to pinpoint synthetic Clearcoat mismatch (attributed: " +
			  std::string( parityLobeName( coatPair.dominantMismatchLobe ) ) + ")" );

	// 5e. Synthetic Thin-Film mismatch -> must pinpoint ParityLobeKind::ThinFilm
	CanonicalPbrMaterialParams filmBase = canonical.params;
	filmBase.coatWeight = 0.0f;
	filmBase.sheenWeight = 0.0f;
	filmBase.roughness = 0.24f;
	filmBase.thinFilmThicknessNm = 420.0f;
	filmBase.thinFilmIor = 1.65f;
	CanonicalPbrMaterialParams badFilm = filmBase;
	badFilm.thinFilmThicknessNm = 180.0f;
	const PairwiseParityMetrics filmPair = CrossDccParityHarness::comparePair(
		ParityBackendKind::OrraMetal31, filmBase, ParityBackendKind::MayaOpenPbr, badFilm, cfg );
	need( !filmPair.passedThresholds && filmPair.dominantMismatchLobe == ParityLobeKind::ThinFilm,
		  "Parity harness failed to pinpoint synthetic Thin-Film mismatch (attributed: " +
			  std::string( parityLobeName( filmPair.dominantMismatchLobe ) ) + ")" );

	// 5f. Synthetic Diffuse Albedo mismatch -> must pinpoint ParityLobeKind::DiffuseAlbedo
	CanonicalPbrMaterialParams diffBase = canonical.params;
	diffBase.metallic = 0.0f;
	diffBase.subsurfaceWeight = 0.0f;
	diffBase.baseColor = ExchangeVec3{ 0.85f, 0.12f, 0.12f };
	CanonicalPbrMaterialParams badDiff = diffBase;
	badDiff.baseColor = ExchangeVec3{ 0.12f, 0.82f, 0.25f };
	const PairwiseParityMetrics diffPair = CrossDccParityHarness::comparePair(
		ParityBackendKind::BlenderCyclesMetal, diffBase, ParityBackendKind::OrraMetal31, badDiff, cfg );
	need( !diffPair.passedThresholds && diffPair.dominantMismatchLobe == ParityLobeKind::DiffuseAlbedo,
		  "Parity harness failed to pinpoint synthetic Diffuse Albedo mismatch (attributed: " +
			  std::string( parityLobeName( diffPair.dominantMismatchLobe ) ) + ")" );

	// 5g. Synthetic Subsurface mismatch -> must pinpoint ParityLobeKind::Subsurface
	CanonicalPbrMaterialParams sssBase = canonical.params;
	sssBase.metallic = 0.0f;
	sssBase.coatWeight = 0.0f;
	sssBase.sheenWeight = 0.0f;
	sssBase.subsurfaceWeight = 0.90f;
	sssBase.subsurfaceColor = ExchangeVec3{ 0.92f, 0.24f, 0.16f };
	CanonicalPbrMaterialParams badSss = sssBase;
	badSss.subsurfaceColor = ExchangeVec3{ 0.08f, 0.12f, 0.20f };
	const PairwiseParityMetrics sssPair = CrossDccParityHarness::comparePair(
		ParityBackendKind::OrraMetal31, sssBase, ParityBackendKind::Ue5Hlsl, badSss, cfg );
	need( !sssPair.passedThresholds && sssPair.dominantMismatchLobe == ParityLobeKind::Subsurface,
		  "Parity harness failed to pinpoint synthetic Subsurface mismatch (attributed: " +
			  std::string( parityLobeName( sssPair.dominantMismatchLobe ) ) + ")" );

	std::printf( "[PASS] Suite 5: 4-Way Cross-DCC Parity Harness verified (baseline PASS + 6/6 synthetic "
				 "lobe-attribution proofs: Sheen, GgxSpecular, Clearcoat, ThinFilm, DiffuseAlbedo, Subsurface).\n" );
}

// ============================================================================
// Suite 6: Live Metal 3.1 GPU Evaluation of ALL 64 Canonical Cartridges
// ============================================================================

void testAll64CanonicalCartridgesGpuAndCpu( id<MTLDevice> gpu, id<MTLCommandQueue> queue,
											const OrraCanonicalShaderLibraryConfig& libCfg ) {
	const auto& catalog = canonicalCartridgeCatalog();
	need( catalog.size() == 64u, "Canonical library must contain exactly 64 cartridges" );

	std::array<uint32_t, kCanonicalFamilyCount> famCounts{};
	std::unordered_set<std::string> seenKeys;
	for ( uint32_t i = 0u; i < kCanonicalCartridgeCount; ++i ) {
		const auto& desc = catalog[i];
		need( static_cast<uint32_t>( desc.id ) == i, "Cartridge IDs must be dense sequential 0..63" );
		need( desc.family < kCanonicalFamilyCount, "Invalid cartridge family enum" );
		++famCounts[desc.family];
		need( desc.uniqueKey != nullptr && desc.uniqueKey[0] != '\0', "Empty cartridge uniqueKey" );
		need( seenKeys.insert( desc.uniqueKey ).second,
			  std::string( "Duplicate cartridge uniqueKey: " ) + desc.uniqueKey );
		need( desc.displayName != nullptr && desc.displayName[0] != '\0', "Empty cartridge displayName" );
		need( desc.mayaOpenPbrMapping != nullptr && desc.mayaOpenPbrMapping[0] != '\0',
			  "Missing Maya OpenPBR mapping" );
		need( desc.blenderPrincipledMapping != nullptr && desc.blenderPrincipledMapping[0] != '\0',
			  "Missing Blender Principled mapping" );
		need( desc.ue5HlslTag != nullptr && desc.ue5HlslTag[0] != '\0', "Missing UE5 HLSL tag" );
		need( desc.aluOpsEstimate > 0u && desc.registerCountEstimate > 0u && desc.sramBytesEstimate == 144u,
			  "Invalid cartridge hardware budget estimate" );
	}
	need( famCounts[kCartridgeFamilyCharacterOrganic] == 12u && famCounts[kCartridgeFamilyTextilesCraft] == 12u &&
			  famCounts[kCartridgeFamilyMetalsGemsExotic] == 14u &&
			  famCounts[kCartridgeFamilyWorldWeatherDecay] == 16u &&
			  famCounts[kCartridgeFamilyStylizedCinemaSensor] == 10u,
		  "Cartridge family counts must be 12 + 12 + 14 + 16 + 10 = 64" );

	// Compile OrraCanonicalShaderLibrary.h + OrraCanonicalShaderLibrary.metal under strict Metal 3.1 -Werror
	const std::string metalSrc = concatMetalSources( {
		"OrraMetal/Engine/Shaders/OrraCanonicalShaderLibrary.h",
		"OrraMetal/Engine/Shaders/OrraCanonicalShaderLibrary.metal",
	} );
	id<MTLLibrary> lib = compileMetalStrict( gpu, metalSrc, "OrraCanonicalShaderLibrary.metal" );

	OrraCanonicalShaderLibraryGpuEngine gpuEngine;
	std::string errMsg;
	need( gpuEngine.initialize( gpu, lib, libCfg, 128u, 4096u, &errMsg ),
		  "OrraCanonicalShaderLibraryGpuEngine initialize failed: " + errMsg );

	const auto tableArr = buildCanonicalCartridgeGpuTable();
	std::vector<CanonicalCartridgeParams> cartridges( tableArr.begin(), tableArr.end() );

	// Also append 3 composed multi-cartridge layers to prove composition preserves White-Furnace <= 1.005!
	cartridges.push_back( composeCartridges( tableArr[kCartridgeEpidermisDermisSss],
											 tableArr[kCartridgeWetPerspirationMicroBeads], 0.5f ) );
	cartridges.push_back( composeCartridges( tableArr[kCartridgeBrushedAnisotropicSteel],
											 tableArr[kCartridgeRedRustFlakingCurl], 0.45f ) );
	cartridges.push_back( composeCartridges( tableArr[kCartridgeRawIndigoDenim],
											 tableArr[kCartridgeWetCapillaryFabricDarkening], 0.6f ) );

	// 6a. White-Furnace Gate (<= 1.005) & CPU <-> GPU Parity (< 1e-4) across ALL 64 cartridges + 3 composed x 6 angles
	const std::array<float, 6> cosAngles{ { 0.08f, 0.18f, 0.35f, 0.55f, 0.78f, 0.98f } };
	std::vector<CartridgeWhiteFurnaceQuery> wfQueries;
	wfQueries.reserve( cartridges.size() * cosAngles.size() );
	for ( uint32_t ci = 0u; ci < static_cast<uint32_t>( cartridges.size() ); ++ci ) {
		for ( float mu : cosAngles ) {
			CartridgeWhiteFurnaceQuery q{};
			q.cartridgeIndex = ci;
			q.sampleCount = libCfg.whiteFurnaceSamples;
			q.cosThetaV = mu;
			q.tempK = 310.0f;
			q.uvWetDecayPad = ShF4{ 0.37f, 0.61f, 0.35f, 0.45f };
			wfQueries.push_back( q );
		}
	}

	std::vector<CartridgeWhiteFurnaceResult> wfCpu( wfQueries.size() );
	const uint32_t wfCpuInvalid = evaluateWhiteFurnaceBatchCpu( cartridges, wfQueries, wfCpu );
	need( wfCpuInvalid == 0u, "CPU White-Furnace batch reported invalid cartridge index" );

	id<MTLCommandBuffer> wfCmd = [queue commandBuffer];
	const uint32_t wfDispatched = gpuEngine.encodeWhiteFurnaceBatchGpu( wfCmd, cartridges, wfQueries );
	need( wfDispatched == wfQueries.size(), "GPU White-Furnace dispatch count mismatch" );
	[wfCmd commit];
	[wfCmd waitUntilCompleted];
	need( wfCmd.status == MTLCommandBufferStatusCompleted, "GPU White-Furnace command buffer failed", wfCmd.error );
	const auto wfGpu = gpuEngine.whiteFurnaceOutputs( wfDispatched );

	float maxWfCpu = 0.0f;
	float maxWfGpu = 0.0f;
	float maxWfParity = 0.0f;
	for ( size_t i = 0u; i < wfQueries.size(); ++i ) {
		const uint32_t ci = wfQueries[i].cartridgeIndex;
		need( allFinite4( wfCpu[i].directionalAlbedoAndMax ) && allFinite4( wfGpu[i].directionalAlbedoAndMax ),
			  "Non-finite White-Furnace result for cartridge " + std::to_string( ci ) );
		need( wfCpu[i].stats.w == 0.0f && wfGpu[i].stats.w == 0.0f,
			  "White-Furnace recorded non-finite sample for cartridge " + std::to_string( ci ) );
		need( wfCpu[i].stats.x >= -1.0e-6f && wfGpu[i].stats.x >= -1.0e-6f,
			  "White-Furnace recorded negative BRDF for cartridge " + std::to_string( ci ) );

		const float eCpu = wfCpu[i].directionalAlbedoAndMax.w;
		const float eGpu = wfGpu[i].directionalAlbedoAndMax.w;
		const float diff = maxAbsDiff3( wfCpu[i].directionalAlbedoAndMax, wfGpu[i].directionalAlbedoAndMax );
		maxWfCpu = std::max( maxWfCpu, eCpu );
		maxWfGpu = std::max( maxWfGpu, eGpu );
		maxWfParity = std::max( maxWfParity, diff );

		need( eCpu <= libCfg.whiteFurnaceEnergyLimit,
			  "CPU White-Furnace energy violation > " + std::to_string( libCfg.whiteFurnaceEnergyLimit ) +
				  " on cartridge " + std::to_string( ci ) + " (E=" + std::to_string( eCpu ) + ")" );
		need( eGpu <= libCfg.whiteFurnaceEnergyLimit,
			  "GPU White-Furnace energy violation > " + std::to_string( libCfg.whiteFurnaceEnergyLimit ) +
				  " on cartridge " + std::to_string( ci ) + " (E=" + std::to_string( eGpu ) + ")" );
		need( diff < libCfg.maxCpuGpuParityDelta,
			  "White-Furnace CPU<->GPU parity mismatch (" + std::to_string( diff ) + ") on cartridge " +
				  std::to_string( ci ) );
	}

	// 6b. Point BRDF, Helmholtz Reciprocity & Corner-Case Zero-NaN Fuzz across ALL 64 cartridges (CPU + Metal GPU)
	const std::array<std::pair<ShF3, ShF3>, 6> testDirs{ {
		{ unitFromAngles( 0.25f, 0.10f ), unitFromAngles( 0.25f, 3.24f ) }, // near-mirror specular
		{ unitFromAngles( 0.65f, 0.40f ), unitFromAngles( 1.15f, 2.30f ) }, // oblique asymmetric (reciprocity!)
		{ unitFromAngles( 1.48f, 0.00f ), unitFromAngles( 1.45f, 3.14f ) }, // extreme grazing rim
		{ ShF3{ 0.0f, 0.0f, 1.0f }, ShF3{ 0.0f, 0.0f, 1.0f } },				// exact normal incidence
		{ ShF3{ 0.0f, 0.0f, 0.0f }, ShF3{ 0.0f, 0.0f, -1.0f } },			// degenerate zero V & below-horizon L
		{ ShF3{ std::numeric_limits<float>::quiet_NaN(), 0.2f, 0.9f }, ShF3{ 0.3f, 0.4f, 0.86f } }, // NaN corner guard
	} };

	std::vector<CartridgeEvalInput> evalInputs;
	evalInputs.reserve( cartridges.size() * testDirs.size() );
	for ( uint32_t ci = 0u; ci < static_cast<uint32_t>( cartridges.size() ); ++ci ) {
		for ( size_t d = 0u; d < testDirs.size(); ++d ) {
			CartridgeEvalInput inp{};
			const ShF3 v = testDirs[d].first;
			const ShF3 l = testDirs[d].second;
			inp.viewDirAndTempK = ShF4{ v.x, v.y, v.z, 315.0f };
			inp.lightDirAndTimeSec = ShF4{ l.x, l.y, l.z, 1.25f };
			inp.uvAndWetDecay = ShF4{ 0.42f + 0.11f * static_cast<float>( d ), 0.73f, 0.50f, 0.60f };
			inp.cartridgeIndex = ci;
			inp.flags = 0u;
			inp.thicknessOrDepthM = 0.05f;
			inp.pad0 = 0.0f;
			evalInputs.push_back( inp );
		}
	}

	std::vector<CartridgeEvalOutput> evalCpu( evalInputs.size() );
	std::vector<CartridgeReciprocityResult> recipCpu( evalInputs.size() );
	need( evaluateCartridgeBatchCpu( cartridges, evalInputs, evalCpu ) == 0u, "CPU eval batch had invalid index" );
	need( evaluateReciprocityBatchCpu( cartridges, evalInputs, recipCpu ) == 0u,
		  "CPU reciprocity batch had invalid index" );

	const uint64_t allocsBeforeSteady = gpuEngine.bufferAllocationCount();
	id<MTLCommandBuffer> evalCmd = [queue commandBuffer];
	const uint32_t evalDispatched = gpuEngine.encodeEvaluateBatchGpu( evalCmd, cartridges, evalInputs );
	const uint32_t recipDispatched = gpuEngine.encodeReciprocityBatchGpu( evalCmd, cartridges, evalInputs );
	need( evalDispatched == evalInputs.size() && recipDispatched == evalInputs.size(),
		  "GPU eval/reciprocity dispatch count mismatch" );
	[evalCmd commit];
	[evalCmd waitUntilCompleted];
	need( evalCmd.status == MTLCommandBufferStatusCompleted, "GPU eval/reciprocity command failed", evalCmd.error );
	need( gpuEngine.bufferAllocationCount() == allocsBeforeSteady,
		  "Steady-state GPU batch evaluation must perform 0 buffer reallocations" );

	const auto evalGpu = gpuEngine.evalOutputs( evalDispatched );
	const auto recipGpu = gpuEngine.reciprocityOutputs( recipDispatched );

	float maxPointParity = 0.0f;
	float maxRecipCpu = 0.0f;
	float maxRecipGpu = 0.0f;
	for ( size_t i = 0u; i < evalInputs.size(); ++i ) {
		const uint32_t ci = evalInputs[i].cartridgeIndex;
		need( allFinite4( evalCpu[i].brdfAndEnergyBound ) && allFinite4( evalCpu[i].emissiveAndSensor ) &&
				  allFinite4( evalCpu[i].normalPerturbAndAo ) && allFinite4( evalGpu[i].brdfAndEnergyBound ) &&
				  allFinite4( evalGpu[i].emissiveAndSensor ) && allFinite4( evalGpu[i].normalPerturbAndAo ),
			  "NaN/Inf detected on cartridge " + std::to_string( ci ) );
		need( evalCpu[i].brdfAndEnergyBound.x >= 0.0f && evalCpu[i].brdfAndEnergyBound.y >= 0.0f &&
				  evalCpu[i].brdfAndEnergyBound.z >= 0.0f && evalGpu[i].brdfAndEnergyBound.x >= 0.0f &&
				  evalGpu[i].brdfAndEnergyBound.y >= 0.0f && evalGpu[i].brdfAndEnergyBound.z >= 0.0f,
			  "Negative BRDF output detected on cartridge " + std::to_string( ci ) );

		const float pDiff = std::max( maxAbsDiff3( evalCpu[i].brdfAndEnergyBound, evalGpu[i].brdfAndEnergyBound ),
									  maxAbsDiff3( evalCpu[i].emissiveAndSensor, evalGpu[i].emissiveAndSensor ) );
		maxPointParity = std::max( maxPointParity, pDiff );
		need( pDiff < libCfg.maxCpuGpuParityDelta,
			  "Point CPU<->GPU parity mismatch (" + std::to_string( pDiff ) + ") on cartridge " +
				  std::to_string( ci ) );

		// Skip reciprocity check on the deliberate NaN-in-V / valid-L asymmetric sanitizer test (d == 5)
		const size_t dirIdx = i % testDirs.size();
		if ( dirIdx < 4u ) {
			maxRecipCpu = std::max( maxRecipCpu, recipCpu[i].brdfVLAndMaxDiff.w );
			maxRecipGpu = std::max( maxRecipGpu, recipGpu[i].brdfVLAndMaxDiff.w );
			need( recipCpu[i].brdfVLAndMaxDiff.w < libCfg.maxReciprocityDelta &&
					  recipGpu[i].brdfVLAndMaxDiff.w < libCfg.maxReciprocityDelta,
				  "Helmholtz reciprocity violation on cartridge " + std::to_string( ci ) );
		}
	}

	std::printf( "[PASS] Suite 6: All 64 Canonical Cartridges (+3 composed) verified on Live Metal 3.1 GPU!\n"
				 "       MaxWhiteFurnace(CPU=%.5f, GPU=%.5f <= %.3f) | MaxParity(WF=%.2e, Point=%.2e < 1e-4) |\n"
				 "       MaxReciprocity(CPU=%.2e, GPU=%.2e < 1e-4) | 0 NaN/Inf | 0 steady-state GPU allocs.\n",
				 maxWfCpu, maxWfGpu, libCfg.whiteFurnaceEnergyLimit, maxWfParity, maxPointParity, maxRecipCpu,
				 maxRecipGpu );
}

} // namespace

int main() {
	@autoreleasepool {
		try {
			const LoadedConfigs cfgs = testMirroredConfigs();

			id<MTLDevice> gpu = MTLCreateSystemDefaultDevice();
			need( gpu != nil, "No Metal GPU device available" );
			id<MTLCommandQueue> queue = [gpu newCommandQueue];
			need( queue != nil, "Failed creating Metal command queue" );

			std::printf( "[INFO] Live Metal GPU: %s\n", gpu.name.UTF8String );

			const CanonicalShaderGraph canonical = testBlenderPrincipledRoundTrip( cfgs.exchangeCfg );
			testRecursiveOslBan( cfgs.exchangeCfg );
			testMayaAsciiAndLookdevXRoundTrip( cfgs.exchangeCfg );
			testMultiTargetStandardsAndCodegen( gpu, canonical, cfgs.exchangeCfg );
			testCrossDccParityHarness( canonical, cfgs.exchangeCfg );
			testAll64CanonicalCartridgesGpuAndCpu( gpu, queue, cfgs.libraryCfg );

			std::printf( "[ALL PASS] OrraShaderExchangeAndLibraryTest: all 7 suites passed cleanly!\n" );
			return 0;
		} catch ( const std::exception& ex ) {
			std::fprintf( stderr, "[FAIL] %s\n", ex.what() );
			return 1;
		}
	}
}
