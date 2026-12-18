// ============================================================================
// OrraShaderCheckerAndDebuggerTest.mm — Live Apple Silicon Metal 3.1
// Verification Suite for OrraShader Wave 1B + Wave 3A:
//   - OrraShaderChecker (All 7 Gates)
//   - OrraPixelDebugger (Click-Any-Pixel Live GPU Capture + Magenta NaN Overlay)
//   - TransactionalShaderHotReloader (< 10 ms Guard + Known-Good Rollback)
//   - OrraPsoGovernance (Dead-Variant Pruning + Binary Archive Warm Hit-Rate +
//     Zero-Hitch Fallback PSO Dispatch)
//
// Compiles cleanly under:
//   -x objective-c++ -std=c++20 -fobjc-arc -Wall -Wextra -Werror
// 100% engine-generic. Zero project-specific dependencies.
// ============================================================================

#import <Foundation/Foundation.h>
#import <Metal/Metal.h>

#include "Engine/Build/FeatureShaderGraph.hpp"
#include "Engine/Core/Config.hpp"
#include "Engine/Shaders/OrraPixelDebuggerAndPsoGovernance.hpp"
#include "Engine/Shaders/OrraShaderChecker.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <simd/simd.h>
#include <span>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace {

using namespace engine::build;
using namespace engine::core;
using namespace engine::shaders;

void require( bool cond, std::string_view msg ) {
	if ( !cond ) {
		std::fprintf( stderr, "[FAIL] OrraShaderCheckerAndDebuggerTest: %.*s\n", static_cast<int>( msg.size() ),
					  msg.data() );
		throw std::runtime_error( std::string( msg ) );
	}
}

void requireNear( float actual, float expected, float tol, std::string_view label ) {
	if ( !std::isfinite( actual ) || std::fabs( actual - expected ) > tol ) {
		std::ostringstream oss;
		oss << label << ": expected=" << expected << " actual=" << actual << " tol=" << tol;
		require( false, oss.str() );
	}
}

std::filesystem::path findOrraMetalRoot() {
	std::error_code ec;
	std::filesystem::path cur = std::filesystem::current_path( ec );
	for ( int depth = 0; depth < 6; ++depth ) {
		if ( std::filesystem::is_directory( cur / "OrraMetal" / "Engine" / "Config", ec ) ) {
			return cur / "OrraMetal";
		}
		if ( std::filesystem::is_directory( cur / "Engine" / "Config", ec ) ) {
			return cur;
		}
		if ( !cur.has_parent_path() || cur.parent_path() == cur ) {
			break;
		}
		cur = cur.parent_path();
	}
	throw std::runtime_error( "Unable to locate OrraMetal root from current working directory" );
}

std::string readTextFileAt( const std::filesystem::path& p ) {
	std::ifstream f( p, std::ios::binary );
	require( bool( f ), "failed to open file for reading" );
	return std::string{ std::istreambuf_iterator<char>( f ), std::istreambuf_iterator<char>() };
}

// Host POD ABI structs matching test feature bundle Metal definitions byte-for-byte.
struct alignas( 16 ) SurfaceEvalInputPod {
	float roughness = 0.35f;
	float nDotH = 0.78f;
	float nDotV = 0.65f;
	float nDotL = 0.80f;
	float albedoR = 0.45f;
	float albedoG = 0.40f;
	float albedoB = 0.36f;
	float f0 = 0.04f;
};
static_assert( sizeof( SurfaceEvalInputPod ) == 32u );

struct alignas( 16 ) SurfaceEvalOutputPod {
	float r = 0.0f;
	float g = 0.0f;
	float b = 0.0f;
	float spec = 0.0f;
};
static_assert( sizeof( SurfaceEvalOutputPod ) == 16u );

struct EngineShaderFixture {
	FeatureCartridgeRegistry registry{};
	FeatureValidationEnvironment env{};
};

EngineShaderFixture buildCleanSurfaceFeatureGraph() {
	EngineShaderFixture fx{};

	// Leaf cartridge: shared_fresnel_core
	FeatureCartridgeSpec fresnel{};
	fresnel.featureId = "shared_fresnel_core";
	fresnel.displayName = "Shared Fresnel Core";
	fresnel.sourceFile = "Engine/Shaders/SharedFresnelCore.metal";
	fresnel.sourceLine = 14u;
	fresnel.category = "brdf_math";
	fresnel.exportedSymbols = { "evalHelperFresnel", "evalEnergyFactor" };
	fresnel.renderStageName = "compute_shade";
	fresnel.requiredFrameworks = { "Metal" };
	fresnel.shaderSource =
		"float evalHelperFresnel(float f0, float cosTheta) {\n"
		"    float m = clamp(1.0f - cosTheta, 0.0f, 1.0f);\n"
		"    float m2 = m * m;\n"
		"    return f0 + (1.0f - f0) * (m2 * m2 * m);\n"
		"}\n"
		"float evalEnergyFactor(float roughness) {\n"
		"    return clamp(1.0f - 0.1f * roughness, 0.5f, 1.0f);\n"
		"}";
	require( bool( fx.registry.registerCartridge( std::move( fresnel ) ) ), "register shared_fresnel_core" );

	// Mid-tier cartridge: microfacet_lobe_core
	FeatureCartridgeSpec lobe{};
	lobe.featureId = "microfacet_lobe_core";
	lobe.displayName = "Microfacet Lobe Core";
	lobe.sourceFile = "Engine/Shaders/MicrofacetLobeCore.metal";
	lobe.sourceLine = 22u;
	lobe.category = "brdf_math";
	lobe.dependsOnFeatures = { "shared_fresnel_core" };
	lobe.exportedSymbols = { "evalMicrofacetSpec" };
	lobe.requiredSymbols = { "evalHelperFresnel", "evalEnergyFactor" };
	lobe.renderStageName = "compute_shade";
	lobe.requiredFrameworks = { "Metal" };
	lobe.shaderSource =
		"float evalMicrofacetSpec(float roughness, float nDotH, float nDotV, float f0) {\n"
		"    float r = clamp(roughness, 0.02f, 1.0f);\n"
		"    float a = r * r;\n"
		"    float a2 = a * a;\n"
		"    float d = (nDotH * nDotH) * (a2 - 1.0f) + 1.0f;\n"
		"    float ndf = a2 / max(3.14159265f * d * d, 1e-6f);\n"
		"    float fr = evalHelperFresnel(f0, nDotV);\n"
		"    return min(ndf * 0.25f * fr * evalEnergyFactor(r), 2.0f);\n"
		"}";
	require( bool( fx.registry.registerCartridge( std::move( lobe ) ) ), "register microfacet_lobe_core" );

	// Entry-point cartridge: surface_uber_eval
	FeatureCartridgeSpec entry{};
	entry.featureId = "surface_uber_eval";
	entry.displayName = "Surface Uber Evaluator";
	entry.sourceFile = "Engine/Shaders/SurfaceUberEval.metal";
	entry.sourceLine = 30u;
	entry.category = "material_entry";
	entry.dependsOnFeatures = { "microfacet_lobe_core" };
	entry.exportedSymbols = { "SurfaceEvalInputPod", "SurfaceEvalOutputPod", "shadeSurfaceKernel" };
	entry.requiredSymbols = { "evalMicrofacetSpec", "evalHelperFresnel" };
	entry.functionConstants = {
		FeatureFunctionConstantSpec::makeBool( "kEnableMicrofacetSpec", 0u, true ),
		FeatureFunctionConstantSpec::makeFloat32( "kSpecExposureScale", 1u, 1.0f ),
	};
	entry.configModulePath = "Materials/SurfaceUber";
	entry.requiredConfigKeys = { "default_roughness", "spec_scale" };
	entry.bufferBindings = {
		FeatureBindingSpec{ 0u, "inputs", BindingAccessMode::ReadOnly, sizeof( SurfaceEvalInputPod ), "compute_shade",
							"SurfaceEvalInputPod" },
		FeatureBindingSpec{ 1u, "outputs", BindingAccessMode::WriteOnly, sizeof( SurfaceEvalOutputPod ),
							"compute_shade", "SurfaceEvalOutputPod" },
	};
	entry.renderStageName = "compute_shade";
	entry.requiredFrameworks = { "Metal" };
	entry.podAbiStructName = "SurfaceEvalInputPod";
	entry.podAbiSizeBytes = sizeof( SurfaceEvalInputPod );
	entry.shaderSource =
		"struct SurfaceEvalInputPod {\n"
		"    float roughness;\n"
		"    float nDotH;\n"
		"    float nDotV;\n"
		"    float nDotL;\n"
		"    float albedoR;\n"
		"    float albedoG;\n"
		"    float albedoB;\n"
		"    float f0;\n"
		"};\n"
		"struct SurfaceEvalOutputPod {\n"
		"    float r;\n"
		"    float g;\n"
		"    float b;\n"
		"    float spec;\n"
		"};\n"
		"kernel void shadeSurfaceKernel(\n"
		"    device const SurfaceEvalInputPod* inputs [[buffer(0)]],\n"
		"    device SurfaceEvalOutputPod* outputs [[buffer(1)]],\n"
		"    uint gid [[thread_position_in_grid]]) {\n"
		"    _Pragma(\"clang fp contract(off)\")\n"
		"    SurfaceEvalInputPod s = inputs[gid];\n"
		"    float specVal = 0.0f;\n"
		"    if (kEnableMicrofacetSpec) {\n"
		"        specVal = evalMicrofacetSpec(s.roughness, s.nDotH, s.nDotV, s.f0) * kSpecExposureScale;\n"
		"    }\n"
		"    float fEdge = evalHelperFresnel(s.f0, s.nDotV);\n"
		"    float diff = max(s.nDotL, 0.0f) * (1.0f - fEdge) * 0.31830989f;\n"
		"    SurfaceEvalOutputPod o;\n"
		"    o.r = s.albedoR * diff + specVal;\n"
		"    o.g = s.albedoG * diff + specVal;\n"
		"    o.b = s.albedoB * diff + specVal;\n"
		"    o.spec = specVal;\n"
		"    outputs[gid] = o;\n"
		"}";
	require( bool( fx.registry.registerCartridge( std::move( entry ) ) ), "register surface_uber_eval" );

	// Extra optional feature cartridges for PSO dead-variant pruning tests
	FeatureCartridgeSpec coat{};
	coat.featureId = "clearcoat_lobe";
	coat.sourceFile = "Engine/Shaders/ClearcoatLobe.metal";
	coat.sourceLine = 5u;
	coat.dependsOnFeatures = { "shared_fresnel_core" };
	coat.exportedSymbols = { "evalClearcoatTerm" };
	coat.requiredSymbols = { "evalHelperFresnel" };
	coat.renderStageName = "compute_shade";
	coat.requiredFrameworks = { "Metal" };
	coat.shaderSource =
		"float evalClearcoatTerm(float cosTheta) {\n"
		"    return evalHelperFresnel(0.04f, cosTheta) * 0.25f;\n"
		"}";
	require( bool( fx.registry.registerCartridge( std::move( coat ) ) ), "register clearcoat_lobe" );

	FeatureCartridgeSpec sheen{};
	sheen.featureId = "sheen_lobe";
	sheen.sourceFile = "Engine/Shaders/SheenLobe.metal";
	sheen.sourceLine = 5u;
	sheen.exportedSymbols = { "evalSheenTerm" };
	sheen.renderStageName = "compute_shade";
	sheen.requiredFrameworks = { "Metal" };
	sheen.shaderSource =
		"float evalSheenTerm(float nDotH) {\n"
		"    return clamp(1.0f - nDotH * nDotH, 0.0f, 1.0f) * 0.15f;\n"
		"}";
	require( bool( fx.registry.registerCartridge( std::move( sheen ) ) ), "register sheen_lobe" );

	FeatureCartridgeSpec trans{};
	trans.featureId = "transmission_lobe";
	trans.sourceFile = "Engine/Shaders/TransmissionLobe.metal";
	trans.sourceLine = 5u;
	trans.exportedSymbols = { "evalTransmissionTerm" };
	trans.renderStageName = "compute_shade";
	trans.requiredFrameworks = { "Metal" };
	trans.shaderSource =
		"float evalTransmissionTerm(float ior) {\n"
		"    return clamp(1.0f / max(ior, 1.0f), 0.1f, 1.0f);\n"
		"}";
	require( bool( fx.registry.registerCartridge( std::move( trans ) ) ), "register transmission_lobe" );

	fx.env.inlineConfigJsonByModule["Materials/SurfaceUber"] = R"({
		"schema_version": 1,
		"default_roughness": 0.35,
		"spec_scale": 1.0
	})";
	fx.env.hostAbiStructSizes["SurfaceEvalInputPod"] = sizeof( SurfaceEvalInputPod );
	fx.env.hostAbiStructSizes["SurfaceEvalOutputPod"] = sizeof( SurfaceEvalOutputPod );
	fx.env.availableFrameworks = { "Metal", "Foundation" };
	fx.env.compilerFlags = { "-std=metal3.1", "-Wall", "-Werror", "-fmetal-math-mode=safe" };
	fx.env.enforceConfigKeys = true;
	fx.env.enforceAbiStrides = true;
	fx.env.enforceFrameworks = true;
	return fx;
}

// ============================================================================
// Suite 0: POD ABI Static Asserts, Strict Engine Configs, Overrides, Negative
//          Controls & Zero-Cost Disabled Path
// ============================================================================
struct LoadedConfigs {
	OrraShaderCheckerConfig checkerCfg{};
	OrraPixelDebuggerAndPsoGovernanceConfig dbgPsoCfg{};
};

LoadedConfigs runSuite0ConfigsAndAbi( const std::filesystem::path& orraRoot ) {
	static_assert( sizeof( CheckerMaterialParams ) == 64u );
	static_assert( sizeof( WhiteFurnaceParams ) == 32u );
	static_assert( sizeof( WhiteFurnaceCellResult ) == 32u );
	static_assert( sizeof( HelmholtzPairInput ) == 48u );
	static_assert( sizeof( HelmholtzPairOutput ) == 32u );
	static_assert( sizeof( CornerFuzzCase ) == 80u );
	static_assert( sizeof( CornerFuzzTrapCounters ) == 32u );
	static_assert( sizeof( ParityEvalInput ) == 64u );
	static_assert( sizeof( ParityEvalOutput ) == 32u );
	static_assert( sizeof( LookDevSphereParams ) == 64u );
	static_assert( sizeof( LookDevPerceptualMetricsPod ) == 48u );
	static_assert( sizeof( CheckerGateStatusPod ) == 32u );
	static_assert( sizeof( CheckerSevenGateSummaryPod ) == 256u );
	static_assert( sizeof( PixelSurfaceInput ) == 64u );
	static_assert( sizeof( PixelDebugCaptureRequest ) == 64u );
	static_assert( sizeof( PixelDebugCapture ) == 176u );
	static_assert( sizeof( PixelOverlayCounters ) == 32u );

	const std::string checkerJson =
		readTextFileAt( orraRoot / "Engine" / "Config" / "Shaders" / "orra_shader_checker_config.json" );
	const std::string dbgPsoJson = readTextFileAt(
		orraRoot / "Engine" / "Config" / "Shaders" / "orra_pixel_debugger_and_pso_governance_config.json" );
	require( !checkerJson.empty() && !dbgPsoJson.empty(), "engine shader config JSONs must exist and be non-empty" );

	ConfigRegistry reg( orraRoot );
	auto chkRes = OrraShaderCheckerConfig::loadDefaultConfig( reg );
	require( bool( chkRes ), "OrraShaderCheckerConfig::loadDefaultConfig failed" );
	auto dbgRes = OrraPixelDebuggerAndPsoGovernanceConfig::loadDefaultConfig( reg );
	require( bool( dbgRes ), "OrraPixelDebuggerAndPsoGovernanceConfig::loadDefaultConfig failed" );

	LoadedConfigs loaded{};
	loaded.checkerCfg = *chkRes.value();
	loaded.dbgPsoCfg = *dbgRes.value();

	require( loaded.checkerCfg.enabled && loaded.checkerCfg.rejectBlenderOslNodes &&
				 loaded.checkerCfg.rejectMayaOslNodes && loaded.checkerCfg.strictMetalWarningsAsErrors,
			 "unexpected checker default toggles" );
	requireNear( loaded.checkerCfg.whiteFurnaceMaxDirectionalAlbedo, 1.005f, 1e-6f, "whiteFurnaceMaxDirectionalAlbedo" );
	requireNear( loaded.checkerCfg.helmholtzMaxAbsError, 1.0e-4f, 1e-7f, "helmholtzMaxAbsError" );
	require( loaded.checkerCfg.tbdrMaxImageblockBytes == 32768u, "tbdrMaxImageblockBytes must be 32768" );
	require( loaded.dbgPsoCfg.enabled && loaded.dbgPsoCfg.highlightNanInfMagenta &&
				 loaded.dbgPsoCfg.psoEnableDeadVariantPruning && loaded.dbgPsoCfg.psoEnforceZeroHitchFallback,
			 "unexpected debugger/pso default toggles" );
	requireNear( loaded.dbgPsoCfg.hotReloadBudgetMs, 10.0f, 1e-5f, "hotReloadBudgetMs" );

	// Working override test
	reg.setEngineOverrideJson( "Shaders/OrraShaderChecker", R"({
		"tbdr_min_roofline_grade": "B",
		"lookdev_sphere_resolution": 96
	})" );
	auto ovChk = OrraShaderCheckerConfig::loadDefaultConfig( reg );
	require( bool( ovChk ) && ovChk.value()->tbdrMinRooflineGrade == "B" &&
				 ovChk.value()->lookdevSphereResolution == 96u,
			 "OrraShaderCheckerConfig override failed to apply" );

	// Strict negative controls
	auto ncSchema = reg.loadFromMemory<OrraShaderCheckerConfig>( "chk_bad_schema", R"({"schema_version": 99})" );
	require( !ncSchema && ncSchema.error().code == ConfigErrorCode::SchemaVersionMismatch,
			 "expected SchemaVersionMismatch on checker config" );

	std::string badGradeJson = checkerJson;
	const std::string_view kGradeNeedle = "\"tbdr_min_roofline_grade\": \"C\"";
	const size_t gp = badGradeJson.find( kGradeNeedle );
	require( gp != std::string::npos, "grade needle missing in checker json" );
	badGradeJson.replace( gp, kGradeNeedle.size(), "\"tbdr_min_roofline_grade\": \"Z\"" );
	auto ncGrade = reg.loadFromMemory<OrraShaderCheckerConfig>( "chk_bad_grade", badGradeJson );
	require( !ncGrade && ncGrade.error().code == ConfigErrorCode::RangeViolation,
			 "expected RangeViolation for invalid roofline grade Z" );

	std::string unkDbgJson = dbgPsoJson;
	const size_t bracePos = unkDbgJson.rfind( '}' );
	require( bracePos != std::string::npos, "closing brace missing in dbgPsoJson" );
	unkDbgJson.insert( bracePos, ", \"bogus_extra_key\": 42\n" );
	auto ncUnk = reg.loadFromMemory<OrraPixelDebuggerAndPsoGovernanceConfig>( "dbg_bad_unk", unkDbgJson );
	require( !ncUnk && ncUnk.error().code == ConfigErrorCode::UnknownKey,
			 "expected UnknownKey on pixel debugger config" );

	// Zero-cost disabled bypass
	OrraShaderCheckerConfig disChk = loaded.checkerCfg;
	disChk.enabled = false;
	OrraShaderChecker disabledChecker( disChk );
	const EngineShaderFixture fx = buildCleanSurfaceFeatureGraph();
	const std::vector<std::string> sel = { "surface_uber_eval" };
	const auto bypassRep = disabledChecker.runGate1PreFlight( fx.registry, sel, fx.env );
	require( bypassRep.passed && bypassRep.nodesVisited == 0u, "disabled checker must bypass with zero work" );

	std::printf( "[PASS] Suite 0: POD ABI static_asserts, strict mirrored Engine configs, overrides, negative "
				 "controls & disabled bypass\n" );
	return loaded;
}

// ============================================================================
// Suite 1 (a): Recursive OSL Rejection (Nested Blender ShaderNodeScript +
//              Nested Maya oslShader / aiOslShader)
// ============================================================================
void runSuite1RecursiveOslRejection( const OrraShaderCheckerConfig& cfg ) {
	const EngineShaderFixture fx = buildCleanSurfaceFeatureGraph();
	const std::vector<std::string> sel = { "surface_uber_eval" };
	OrraShaderChecker checker( cfg );

	// 1a. Deeply nested Blender ShaderNodeScript inside nested ShaderNodeGroup hierarchy (depth 3)
	ShaderGraphDocument blenderDoc{};
	blenderDoc.graphName = "LayeredFabricMaterial";
	blenderDoc.dccOrigin = "blender";
	blenderDoc.sourceFile = "Materials/LayeredFabric.blend.json";

	ShaderGraphNode hiddenBlenderOsl{};
	hiddenBlenderOsl.nodeId = "ProceduralWeaveOsl";
	hiddenBlenderOsl.nodeType = "ShaderNodeScript";
	hiddenBlenderOsl.sourceLine = 188u;
	hiddenBlenderOsl.scriptPayload = "weave_custom.osl";

	ShaderGraphNode innerGroup{};
	innerGroup.nodeId = "MicroWeaveGroup";
	innerGroup.nodeType = "ShaderNodeGroup";
	innerGroup.sourceLine = 120u;
	innerGroup.nestedChildren.push_back( hiddenBlenderOsl );

	ShaderGraphNode outerGroup{};
	outerGroup.nodeId = "SurfaceCoatGroup";
	outerGroup.nodeType = "ShaderNodeGroup";
	outerGroup.sourceLine = 45u;
	outerGroup.nestedChildren.push_back( innerGroup );

	ShaderGraphNode rootMat{};
	rootMat.nodeId = "PrincipledRoot";
	rootMat.nodeType = "ShaderNodeBsdfPrincipled";
	rootMat.sourceLine = 10u;
	rootMat.nestedChildren.push_back( outerGroup );
	blenderDoc.rootNodes.push_back( rootMat );

	// 1b. Deeply nested Maya oslShader AND aiOslShader inside nested Hypershade compounds + JSON!
	ShaderGraphDocument mayaDoc{};
	mayaDoc.graphName = "ArmorShaderNetwork";
	mayaDoc.dccOrigin = "maya";
	mayaDoc.sourceFile = "Materials/ArmorNetwork.ma.json";

	ShaderGraphNode mayaOsl1{};
	mayaOsl1.nodeId = "PatinaOslNode";
	mayaOsl1.nodeType = "oslShader";
	mayaOsl1.sourceLine = 214u;

	ShaderGraphNode mayaOsl2{};
	mayaOsl2.nodeId = "ArnoldScratchesOsl";
	mayaOsl2.nodeType = "aiOslShader";
	mayaOsl2.sourceLine = 247u;

	ShaderGraphNode mayaInnerCompound{};
	mayaInnerCompound.nodeId = "WeatheringSubCompound";
	mayaInnerCompound.nodeType = "compound";
	mayaInnerCompound.nestedChildren.push_back( mayaOsl1 );
	mayaInnerCompound.nestedChildren.push_back( mayaOsl2 );

	ShaderGraphNode mayaOuterCompound{};
	mayaOuterCompound.nodeId = "StandardSurfaceCompound";
	mayaOuterCompound.nodeType = "standardSurface";
	mayaOuterCompound.nestedChildren.push_back( mayaInnerCompound );
	mayaDoc.rootNodes.push_back( mayaOuterCompound );
	mayaDoc.rawSerializedJson = R"({
		"name": "HypershadeRoot",
		"compounds": [
			{
				"name": "NestedLayerGroup",
				"children": [
					{ "name": "SneakyJsonOsl", "node_type": "aiOslShader" },
					{ "name": "SneakyBlenderNode", "bl_idname": "ShaderNodeScript" }
				]
			}
		]
	})";

	const std::array<ShaderGraphDocument, 2> badGraphs = { { blenderDoc, mayaDoc } };
	const Gate1PreFlightReport badRep = checker.runGate1PreFlight( fx.registry, sel, fx.env, badGraphs );
	require( !badRep.passed, "Gate 1 MUST reject nested Blender ShaderNodeScript and Maya oslShader/aiOslShader" );
	require( badRep.oslViolations.size() >= 5u, "expected >= 5 recursive OSL findings across AST and nested JSON" );
	require( badRep.maxNestingDepthSeen >= 3u, "expected nested scan depth >= 3" );

	bool caughtBlenderAst = false;
	bool caughtMayaOsl = false;
	bool caughtMayaAiOsl = false;
	for ( const auto& v : badRep.oslViolations ) {
		if ( v.nodeType == "ShaderNodeScript" && v.nestedPath.find( "MicroWeaveGroup" ) != std::string::npos ) {
			caughtBlenderAst = true;
		}
		if ( v.nodeType == "oslShader" && v.nestedPath.find( "WeatheringSubCompound" ) != std::string::npos ) {
			caughtMayaOsl = true;
		}
		if ( v.nodeType == "aiOslShader" && v.nestedPath.find( "WeatheringSubCompound" ) != std::string::npos ) {
			caughtMayaAiOsl = true;
		}
	}
	require( caughtBlenderAst, "failed to pinpoint deeply nested Blender ShaderNodeScript" );
	require( caughtMayaOsl, "failed to pinpoint deeply nested Maya oslShader" );
	require( caughtMayaAiOsl, "failed to pinpoint deeply nested Maya aiOslShader" );

	// Clean native shader graph passes Gate 1 in < 1 ms!
	ShaderGraphDocument cleanDoc{};
	cleanDoc.graphName = "CleanNativeGraph";
	cleanDoc.dccOrigin = "blender";
	cleanDoc.sourceFile = "Materials/CleanNative.blend.json";
	ShaderGraphNode cleanNode{};
	cleanNode.nodeId = "NativeBsdf";
	cleanNode.nodeType = "ShaderNodeBsdfPrincipled";
	cleanDoc.rootNodes.push_back( cleanNode );
	const std::array<ShaderGraphDocument, 1> cleanGraphs = { { cleanDoc } };

	const Gate1PreFlightReport cleanRep = checker.runGate1PreFlight( fx.registry, sel, fx.env, cleanGraphs );
	require( cleanRep.passed && cleanRep.oslViolations.empty() && cleanRep.resolvedBundle.has_value(),
			 "clean native shader graph should pass Gate 1" );

	std::printf( "[PASS] Suite 1 (a): Gate 1 recursive OSL ban caught nested Blender ShaderNodeScript + Maya "
				 "oslShader/aiOslShader (%zu findings, depth=%u) & clean graph passed in %.3f ms\n",
				 badRep.oslViolations.size(), badRep.maxNestingDepthSeen, cleanRep.elapsedMs );
}

// ============================================================================
// Suite 2 (b): Deleted-Helper Root-Cause Remapping (Gate 1 Pre-Flight + Live
//              Metal 3.1 Gate 2 Cascade Collapse + -Wall -Werror Warning Trap)
// ============================================================================
void runSuite2DeletedHelperRemappingAndWarnings( id<MTLDevice> gpu, const OrraShaderCheckerConfig& cfg ) {
	EngineShaderFixture fx = buildCleanSurfaceFeatureGraph();
	const std::vector<std::string> sel = { "surface_uber_eval" };
	OrraShaderChecker checker( cfg );

	// Delete the definition of `evalHelperFresnel` inside `shared_fresnel_core` while leaving it exported.
	FeatureCartridgeSpec brokenFresnel = *fx.registry.find( "shared_fresnel_core" );
	brokenFresnel.shaderSource =
		"// evalHelperFresnel accidentally deleted!\n"
		"float evalEnergyFactor(float roughness) {\n"
		"    return clamp(1.0f - 0.1f * roughness, 0.5f, 1.0f);\n"
		"}";
	require( fx.registry.replaceCartridge( brokenFresnel ), "replace shared_fresnel_core with deleted helper" );

	// 2a. Gate 1 lexical helper-body verification catches the deleted helper BEFORE Metal runs!
	const Gate1PreFlightReport g1 = checker.runGate1PreFlight( fx.registry, sel, fx.env );
	require( !g1.passed, "Gate 1 MUST catch deleted helper symbol body" );
	require( g1.graphDiagnostics.errorCount() == 1u,
			 "Gate 1 MUST collapse missing-body cascades into 1 root diagnostic" );
	require( g1.graphDiagnostics.diagnostics[0].code == FeatureGraphErrorCode::DeclaredSymbolMissingInSource,
			 "expected DeclaredSymbolMissingInSource" );
	require( g1.graphDiagnostics.diagnostics[0].feature == "shared_fresnel_core",
			 "Gate 1 root feature must be shared_fresnel_core" );
	require( g1.graphDiagnostics.diagnostics[0].file == "Engine/Shaders/SharedFresnelCore.metal" &&
				 g1.graphDiagnostics.diagnostics[0].line == 14u,
			 "Gate 1 root file:line must point to original feature origin" );

	// 2b. Force-compose broken source and run LIVE Metal 3.1 Gate 2 to prove #line SourceMap
	//     root-cause remapper collapses cascading call-site errors from BOTH downstream features
	//     back to 1 actionable root diagnostic pointing to original feature + file:line!
	FeatureGraphResolver rawResolver{};
	auto unchecked = rawResolver.composeUncheckedForDiagnosticProbe( fx.registry, sel, fx.env );
	require( bool( unchecked ), "composeUncheckedForDiagnosticProbe should compose broken source for Metal probe" );

	const Gate2CompileReport g2Broken =
		checker.runGate2MetalCompile( gpu, unchecked.value(), "shadeSurfaceKernel" );
	require( !g2Broken.passed, "Gate 2 MUST fail live Metal 3.1 compile on deleted helper" );
	require( g2Broken.rawErrorCount >= 2u, "expected >= 2 raw cascading compiler errors across downstream features" );
	require( g2Broken.collapsedErrorCount == 1u,
			 "Gate 2 root-cause remapper MUST collapse cascading missing-helper errors into 1 root diagnostic" );

	const auto& rootDiag = g2Broken.remappedDiagnostics.diagnostics[0];
	require( rootDiag.feature == "shared_fresnel_core",
			 "Gate 2 remapped root feature must attribute to shared_fresnel_core" );
	require( rootDiag.file == "Engine/Shaders/SharedFresnelCore.metal" && rootDiag.line == 14u,
			 "Gate 2 remapped root file:line must point to SharedFresnelCore.metal:14" );
	require( rootDiag.symbol == "evalHelperFresnel", "Gate 2 remapped symbol must be evalHelperFresnel" );
	require( rootDiag.dependentFeatures.size() >= 2u, "Gate 2 must list affected downstream features" );
	require( !rootDiag.fixHint.empty(), "Gate 2 must provide actionable fixHint" );

	// Verify diagnosticsJson is strict RFC 8259 JSON!
	auto parsedDiagJson = engine::core::parseConfigJson( g2Broken.diagnosticsJson, "<gate2-diag-json>" );
	require( bool( parsedDiagJson ) && parsedDiagJson.value().isObject(),
			 "Gate 2 diagnosticsJson must be valid RFC 8259 JSON" );

	// 2c. Prove Gate 2 enforces -Wall -Werror (compiler warning promoted to error!).
	EngineShaderFixture warnFx = buildCleanSurfaceFeatureGraph();
	FeatureCartridgeSpec warnEntry = *warnFx.registry.find( "surface_uber_eval" );
	const size_t insertPos = warnEntry.shaderSource.find( "SurfaceEvalInputPod s = inputs[gid];" );
	require( insertPos != std::string::npos, "insert anchor missing in surface_uber_eval" );
	warnEntry.shaderSource.insert( insertPos, "float unusedWarningTrapVar = 1.234f;\n    " );
	require( warnFx.registry.replaceCartridge( warnEntry ), "inject unused variable warning" );

	const Gate1PreFlightReport warnG1 = checker.runGate1PreFlight( warnFx.registry, sel, warnFx.env );
	require( warnG1.passed && warnG1.resolvedBundle.has_value(), "warning fixture should pass Gate 1" );
	const Gate2CompileReport warnG2 =
		checker.runGate2MetalCompile( gpu, warnG1.resolvedBundle.value(), "shadeSurfaceKernel" );
	require( !warnG2.passed && warnG2.warningsPromotedToError && warnG2.rawWarningCount >= 1u,
			 "Gate 2 MUST promote Metal compiler warnings to errors under strict_metal_warnings_as_errors" );

	std::printf( "[PASS] Suite 2 (b): Deleted-helper root-cause remapper collapsed %u raw Metal 3.1 errors -> 1 "
				 "diagnostic (%s at %s:%u) + strict -Werror trapped %u warning(s)\n",
				 g2Broken.rawErrorCount, rootDiag.feature.c_str(), rootDiag.file.c_str(), rootDiag.line,
				 warnG2.rawWarningCount );
}

// ============================================================================
// Suite 3 (c,d,e): Live GPU White-Furnace, Helmholtz Reciprocity, Adversarial
//                  NaN/Inf Corner Fuzzer, 100%-Element Parity & TBDR Budget
// ============================================================================
void runSuite3PhysicsParityAndTbdr( id<MTLDevice> gpu, id<MTLCommandQueue> queue, id<MTLLibrary> checkerLib,
									const OrraShaderCheckerConfig& cfg ) {
	OrraShaderChecker checker( cfg );
	const CheckerMaterialParams cleanMat = checker_detail::makeDefaultCleanMaterial();

	// 3a (c, d, e PASS): Clean energy-conserving, Helmholtz-reciprocal, finite material passes Gate 3!
	const Gate3PhysicsFuzzReport cleanG3 =
		checker.runGate3PhysicsAndCornerFuzzMetal( gpu, queue, checkerLib, cleanMat );
	require( cleanG3.whiteFurnacePassed, "clean PBR shader MUST pass live GPU White-Furnace energy conservation" );
	require( cleanG3.whiteFurnaceMaxAlbedo <= cfg.whiteFurnaceMaxDirectionalAlbedo &&
				 cleanG3.whiteFurnaceMaxAlbedo > 0.1f,
			 "clean White-Furnace max albedo out of physical range" );
	require( cleanG3.helmholtzPassed && cleanG3.helmholtzMaxAbsError <= cfg.helmholtzMaxAbsError,
			 "clean symmetric BRDF MUST pass live GPU Helmholtz reciprocity <= 1e-4" );
	require( cleanG3.cornerFuzzPassed && cleanG3.cornerCounters.nanCount == 0u &&
				 cleanG3.cornerCounters.infCount == 0u && cleanG3.cornerCounters.negativeRadianceCount == 0u,
			 "clean shader MUST pass all adversarial corner fuzz cases with 0 NaN/Inf/negatives" );
	require( cleanG3.passed, "Gate 3 overall must pass on clean material" );

	// 3b (c FAIL): Intentionally broken 2.0x energy-creating shader MUST FAIL White-Furnace!
	CheckerMaterialParams energyCreator = cleanMat;
	energyCreator.baseColorMetallic = simd_make_float4( 0.85f, 0.85f, 0.85f, 0.0f );
	energyCreator.energyScale = 2.0f;
	const Gate3PhysicsFuzzReport badWfG3 =
		checker.runGate3PhysicsAndCornerFuzzMetal( gpu, queue, checkerLib, energyCreator );
	require( !badWfG3.whiteFurnacePassed && badWfG3.whiteFurnaceViolationCount > 0u &&
				 badWfG3.whiteFurnaceMaxAlbedo > 1.3f,
			 "live GPU White-Furnace MUST catch intentionally broken 2.0x energy-creating shader" );

	// 3c (d FAIL): Intentionally asymmetric BRDF MUST FAIL Helmholtz reciprocity!
	CheckerMaterialParams asymmetricMat = cleanMat;
	asymmetricMat.asymmetryBias = 0.65f;
	const Gate3PhysicsFuzzReport badHhG3 =
		checker.runGate3PhysicsAndCornerFuzzMetal( gpu, queue, checkerLib, asymmetricMat );
	require( !badHhG3.helmholtzPassed && badHhG3.helmholtzViolationCount > 0u &&
				 badHhG3.helmholtzMaxAbsError > 1.0e-3f,
			 "live GPU Helmholtz checker MUST catch intentionally asymmetric BRDF" );

	// 3d (e FAIL): Live GPU NaN/Inf fuzzer catches division-by-zero shader (both fault flag AND standalone broken MSL)!
	CheckerMaterialParams divZeroMat = cleanMat;
	divZeroMat.faultInjectionMask = static_cast<uint32_t>( CheckerFaultBit::ForceDivZeroNan );
	const Gate3PhysicsFuzzReport badFuzzG3 =
		checker.runGate3PhysicsAndCornerFuzzMetal( gpu, queue, checkerLib, divZeroMat );
	require( !badFuzzG3.cornerFuzzPassed && badFuzzG3.cornerCounters.nanCount == cfg.cornerFuzzCases,
			 "live GPU NaN/Inf fuzzer MUST catch division-by-zero NaN fault injection" );

	// Also compile a standalone broken Metal 3.1 division-by-zero shader that divides by `roughness`
	// (which hits 0.0 on corner case #1!) and prove Gate 3's custom-PSO fuzzer traps it on GPU!
	const std::string brokenDivZeroMsl = R"ORRA_MSL(
		#include <metal_stdlib>
		using namespace metal;
		struct alignas(16) FuzzCaseLocal {
			float4 normalAndTag;
			float4 tangentAndRough;
			float4 viewAndCosOverride;
			float4 lightAndIor;
			float4 wetnessAgeMetallicFault;
		};
		struct alignas(8) TrapCountersLocal {
			atomic_uint nanCount;
			atomic_uint infCount;
			atomic_uint negativeRadianceCount;
			atomic_uint energyOverflowCount;
			atomic_uint casesEvaluated;
			atomic_uint firstFailCaseIndex;
			atomic_uint firstFailFlags;
			uint32_t reserved;
		};
		kernel void buggyDivZeroShader(
			device const FuzzCaseLocal* cases [[buffer(0)]],
			constant float4* unusedMat [[buffer(1)]],
			constant uint32_t& caseCount [[buffer(2)]],
			device TrapCountersLocal* counters [[buffer(3)]],
			device float4* outRad [[buffer(4)]],
			uint gid [[thread_position_in_grid]]) {
			_Pragma("clang fp contract(off)")
			(void)unusedMat;
			if (gid >= caseCount) return;
			atomic_fetch_add_explicit(&counters->casesEvaluated, 1u, memory_order_relaxed);
			float r = cases[gid].tangentAndRough.w; // 0.0 on adversarial roughness=0 corner!
			float badNan = metal::precise::divide(r, r); // 0.0 / 0.0 -> qNaN when r == 0!
			float badInf = metal::precise::divide(1.0f, r); // 1.0 / 0.0 -> +Inf when r == 0!
			uint32_t bNan = as_type<uint32_t>(badNan);
			uint32_t bInf = as_type<uint32_t>(badInf);
			bool isNan = ((bNan & 0x7F800000u) == 0x7F800000u) && ((bNan & 0x007FFFFFu) != 0u);
			bool isInf = ((bInf & 0x7F800000u) == 0x7F800000u) && ((bInf & 0x007FFFFFu) == 0u);
			uint32_t flags = 0u;
			if (isNan) { atomic_fetch_add_explicit(&counters->nanCount, 1u, memory_order_relaxed); flags |= 1u; }
			if (isInf) { atomic_fetch_add_explicit(&counters->infCount, 1u, memory_order_relaxed); flags |= 2u; }
			if (flags != 0u) {
				atomic_fetch_min_explicit(&counters->firstFailCaseIndex, gid, memory_order_relaxed);
				atomic_fetch_or_explicit(&counters->firstFailFlags, flags, memory_order_relaxed);
			}
			outRad[gid] = float4(badNan, badInf, 0.0f, float(flags));
		}
	)ORRA_MSL";
	MTLCompileOptions* opts = [MTLCompileOptions new];
	opts.languageVersion = MTLLanguageVersion3_1;
#if defined( __MAC_15_0 )
	if ( @available( macOS 15.0, * ) ) {
		opts.mathMode = MTLMathModeSafe;
	}
#endif
	NSString* nsBroken = [[NSString alloc] initWithBytes:brokenDivZeroMsl.data()
												  length:brokenDivZeroMsl.size()
												encoding:NSUTF8StringEncoding];
	NSError* err = nil;
	id<MTLLibrary> brokenLib = [gpu newLibraryWithSource:nsBroken options:opts error:&err];
	require( brokenLib != nil, "standalone buggyDivZeroShader failed to compile" );
	id<MTLFunction> brokenFn = [brokenLib newFunctionWithName:@"buggyDivZeroShader"];
	require( brokenFn != nil, "buggyDivZeroShader function missing" );
	id<MTLComputePipelineState> brokenPso = [gpu newComputePipelineStateWithFunction:brokenFn error:&err];
	require( brokenPso != nil, "buggyDivZeroShader PSO creation failed" );

	const CornerFuzzTrapCounters customTraps =
		checker.runCornerFuzzWithCustomPsoMetal( gpu, queue, brokenPso, cleanMat );
	require( customTraps.casesEvaluated == cfg.cornerFuzzCases && customTraps.nanCount > 0u &&
				 customTraps.infCount > 0u && customTraps.firstFailCaseIndex == 1u,
			 "live GPU fuzzer MUST trap division-by-zero NaN & +Inf on roughness=0 corner (#1)" );

	// 3e (Gate 4): 100%-Element CPU <-> Metal Exact Parity (< 1e-4)
	const Gate4ParityReport g4 = checker.runGate4CpuMetalParityMetal( gpu, queue, checkerLib, cleanMat );
	require( g4.passed && g4.elementsVerified == cfg.parityElementCount &&
				 g4.maxOverallAbsErr < static_cast<double>( cfg.parityMaxAbsError ) &&
				 g4.brdfReport.nonFiniteCount == 0u,
			 "Gate 4 CPU <-> Metal 100%-element parity must pass with maxErr < 1e-4" );

	// 3f (Gate 5): Apple Silicon TBDR Performance Budget (Pass + Over-Budget Reject)
	const EngineShaderFixture fx = buildCleanSurfaceFeatureGraph();
	const std::vector<std::string> sel = { "surface_uber_eval" };
	const Gate1PreFlightReport g1 = checker.runGate1PreFlight( fx.registry, sel, fx.env );
	require( g1.passed && g1.resolvedBundle.has_value(), "clean fixture Gate 1 failed" );
	const Gate2CompileReport g2 = checker.runGate2MetalCompile( gpu, g1.resolvedBundle.value(), "shadeSurfaceKernel" );
	require( g2.passed && g2.computePipeline != nil && g2.reflection != nil, "clean fixture Gate 2 failed" );

	const Gate5TbdrBudgetReport g5Pass =
		checker.runGate5TbdrBudgetMetal( g2.computePipeline, g2.reflection, 4096u, 96u );
	require( g5Pass.passed && g5Pass.metrics.threadExecutionWidth >= 16u &&
				 g5Pass.metrics.imageblockMemoryBytes <= cfg.tbdrMaxImageblockBytes &&
				 ( g5Pass.metrics.rooflineGrade == 'A' || g5Pass.metrics.rooflineGrade == 'B' ),
			 "Gate 5 live Apple Silicon TBDR budget must pass with Grade A/B" );

	TbdrBudgetInput bloated{};
	bloated.threadExecutionWidth = 32u;
	bloated.maxTotalThreadsPerThreadgroup = 64u;
	bloated.imageblockMemoryBytes = 40960u; // Exceeds 32768 B tile SRAM ceiling!
	bloated.textureFetchCount = 24u;        // Exceeds 16 texture fetch ceiling!
	bloated.bufferBindingCount = 8u;
	bloated.estimatedAluOpsPerPixel = 20u;
	bloated.estimatedBytesPerPixel = 64u;
	const Gate5TbdrBudgetReport g5Fail = checker.runGate5StaticBudget( bloated );
	require( !g5Fail.passed && g5Fail.metrics.rooflineGrade == 'F' && g5Fail.violations.size() >= 3u,
			 "Gate 5 MUST reject shader violating TBDR SRAM ceiling, texture cap & occupancy floor" );

	std::printf( "[PASS] Suite 3 (c,d,e + Gates 4,5): White-Furnace clean=%.4f vs 2x=%.4f, Helmholtz clean=%.2e vs "
				 "asym=%.2e, Fuzz div0 trapped NaN=%u Inf=%u, Parity maxErr=%.2e (%u elems), TBDR grade=%c\n",
				 cleanG3.whiteFurnaceMaxAlbedo, badWfG3.whiteFurnaceMaxAlbedo, cleanG3.helmholtzMaxAbsError,
				 badHhG3.helmholtzMaxAbsError, customTraps.nanCount, customTraps.infCount, g4.maxOverallAbsErr,
				 g4.elementsVerified, g5Pass.metrics.rooflineGrade );
}

// ============================================================================
// Suite 4 (f,g): LookDev Golden-Sphere CIEDE2000/SSIM/FLIP + Gate 7 Binding
//                Provenance & Omission-Canary + Full 7-Gate End-to-End Run
// ============================================================================
void runSuite4LookDevBindingCanaryAndAllSevenGates( id<MTLDevice> gpu, id<MTLCommandQueue> queue,
													id<MTLLibrary> checkerLib, const OrraShaderCheckerConfig& cfg ) {
	OrraShaderChecker checker( cfg );
	const CheckerMaterialParams baseMat = checker_detail::makeDefaultCleanMaterial();

	// 4a (f PASS): Identical baseline vs candidate across all 6 lighting presets
	const Gate6LookDevReport g6Pass =
		checker.runGate6LookDevSphereMetal( gpu, queue, checkerLib, baseMat, baseMat );
	require( g6Pass.passed && g6Pass.totalNanPixels == 0u, "identical LookDev golden sphere must pass Gate 6" );
	require( g6Pass.worstCiede2000Mean < 1.0e-3f && g6Pass.worstSsim > 0.999f && g6Pass.worstFlipMean < 1.0e-3f,
			 "identical LookDev sphere should have ~0 CIEDE2000/FLIP and ~1.0 SSIM across all 6 presets" );

	// 4b (f FAIL): Deliberate tint shift MUST be caught by CIEDE2000 / SSIM / FLIP!
	CheckerMaterialParams shiftedMat = baseMat;
	shiftedMat.baseColorMetallic = simd_make_float4( 0.85f, 0.16f, 0.14f, 0.05f );
	const Gate6LookDevReport g6TintFail =
		checker.runGate6LookDevSphereMetal( gpu, queue, checkerLib, baseMat, shiftedMat );
	require( !g6TintFail.passed && g6TintFail.worstCiede2000Mean > 10.0f && g6TintFail.worstFlipMean > 0.15f,
			 "Gate 6 LookDev golden-sphere CIEDE2000/SSIM/FLIP MUST catch deliberate tint shift" );

	// 4c (g + Full 7-Gate End-to-End Orchestrator):
	const EngineShaderFixture fx = buildCleanSurfaceFeatureGraph();
	const std::vector<std::string> sel = { "surface_uber_eval" };
	const SevenGateVerificationReport fullRep =
		checker.runAllSevenGatesMetal( gpu, queue, checkerLib, fx.registry, sel, "shadeSurfaceKernel", fx.env, baseMat,
									   baseMat );
	require( fullRep.allPassed && fullRep.summaryPod.allPassed == 1u && fullRep.summaryPod.passedGateMask == 0x7Fu &&
				 fullRep.summaryPod.failedGateMask == 0u,
			 "full 7-gate end-to-end verification MUST pass on clean fixture" );
	require( fullRep.gate7.passed && fullRep.gate7.omissionCanaryExecuted &&
				 fullRep.gate7.omissionCanaryCaughtOmission,
			 "Gate 7 automated omission-canary self-test MUST execute and catch stripped binding" );

	// Verify strict RFC 8259 JSON export of the full 7-gate report!
	const std::string fullJson = fullRep.toJson();
	auto parsedFull = engine::core::parseConfigJson( fullJson, "<seven-gate-report>" );
	require( bool( parsedFull ) && parsedFull.value().isObject(), "7-gate toJson() must be strict RFC 8259 JSON" );

	// 4d (g FAIL): Explicitly strip a required buffer binding from live dispatch table -> Gate 7 MUST fail!
	const auto expected = OrraShaderChecker::extractExpectedBindingsFromBundle( fullRep.gate1.resolvedBundle.value() );
	id<MTLFunction> fnForFc = ( fullRep.gate2.unspecializedFunction != nil ) ? fullRep.gate2.unspecializedFunction
																			 : fullRep.gate2.entryFunction;
	const auto reflected = OrraShaderChecker::extractMetalReflectionBindings( fullRep.gate2.reflection, fnForFc );
	require( expected.size() >= 2u, "expected at least 2 bindings in bundle" );
	std::vector<ShaderBindingRecord> strippedDispatch( expected.begin() + 1, expected.end() );
	const Gate7BindingProvenanceReport g7Stripped =
		checker.runGate7BindingProvenance( expected, reflected, strippedDispatch );
	require( !g7Stripped.passed && !g7Stripped.defects.empty() &&
				 g7Stripped.defects[0].defectClass == "CompiledButUnbound" &&
				 g7Stripped.defects[0].bindingName == expected[0].name,
			 "Gate 7 MUST catch deliberately stripped required binding as CompiledButUnbound" );

	std::printf( "[PASS] Suite 4 (f,g + All 7 Gates): LookDev clean DE00=%.4f/SSIM=%.4f/FLIP=%.4f vs tint-shift "
				 "DE00=%.2f/FLIP=%.3f, Gate 7 bound=%u/%u canaryCaught=true & stripped caught '%s', 7-Gate mask=0x%02x\n",
				 g6Pass.worstCiede2000Mean, g6Pass.worstSsim, g6Pass.worstFlipMean, g6TintFail.worstCiede2000Mean,
				 g6TintFail.worstFlipMean, fullRep.gate7.verifiedBoundCount, fullRep.gate7.totalExpectedBindings,
				 g7Stripped.defects[0].bindingName.c_str(), fullRep.summaryPod.passedGateMask );
}

// ============================================================================
// Suite 5 (h): Click-Any-Pixel Live GPU Capture + Magenta NaN Overlay +
//              Dead-Variant Pruning + Zero-Hitch Fallback + Transactional
//              Hot-Reload Rollback on Bad Edits
// ============================================================================
void runSuite5PixelDebuggerPsoGovernanceAndHotReload( id<MTLDevice> gpu, id<MTLCommandQueue> queue,
													  id<MTLLibrary> checkerLib, id<MTLLibrary> debugLib,
													  const OrraShaderCheckerConfig& checkerCfg,
													  const OrraPixelDebuggerAndPsoGovernanceConfig& dbgPsoCfg ) {
	// ------------------------------------------------------------------------
	// 5A. Click-Any-Pixel Live GPU Step Debugger + Neon Magenta NaN/Energy Overlay
	// ------------------------------------------------------------------------
	OrraPixelDebugger debugger( dbgPsoCfg );
	constexpr uint32_t kW = 32u;
	constexpr uint32_t kH = 32u;
	std::vector<PixelSurfaceInput> surfaces( kW * kH );
	for ( uint32_t y = 0u; y < kH; ++y ) {
		for ( uint32_t x = 0u; x < kW; ++x ) {
			const float u = static_cast<float>( x ) / static_cast<float>( kW - 1u );
			const float v = static_cast<float>( y ) / static_cast<float>( kH - 1u );
			PixelSurfaceInput s{};
			s.baseColorMetallic = simd_make_float4( 0.25f + 0.50f * u, 0.30f + 0.40f * v, 0.45f, 0.15f + 0.35f * u );
			const simd_float3 n = simd_normalize( simd_make_float3( ( u - 0.5f ) * 0.6f, ( v - 0.5f ) * 0.6f, 0.85f ) );
			s.worldNormalRoughness = simd_make_float4( n.x, n.y, n.z, 0.18f + 0.60f * v );
			s.sheenCoatParams = simd_make_float4( 0.25f, 0.40f, 0.30f, 0.12f );
			s.decayWetIorScale = simd_make_float4( 0.22f * u, 0.65f * v, 1.50f, 1.0f );
			surfaces[y * kW + x] = s;
		}
	}

	// Clean pixel capture at (13, 19) + CPU <-> GPU exact parity check on all structured fields!
	const PixelDebugResult gpuClean = debugger.capturePixelAndOverlayMetal(
		gpu, queue, debugLib, surfaces, kW, kH, 13u, 19u, 0x0Du, 52u, PixelDebugFaultMode::None, 0u, 0u );
	const PixelDebugResult cpuClean = debugger.capturePixelCpuReference(
		surfaces, kW, kH, 13u, 19u, 0x0Du, 52u, PixelDebugFaultMode::None, 0u, 0u );

	require( gpuClean.succeeded && gpuClean.capture.capturedValid == 1u && gpuClean.capture.pixelX == 13u &&
				 gpuClean.capture.pixelY == 19u,
			 "Click-Any-Pixel GPU capture failed at (13, 19)" );
	require( gpuClean.capture.activeFunctionConstantMask == 0x0Du && gpuClean.capture.estimatedRegisters == 52u,
			 "captured metadata mismatch" );
	require( gpuClean.capture.nanInfFlag == 0u && gpuClean.capture.energyViolationFlag == 0u,
			 "clean pixel should have 0 fault flags" );
	require( gpuClean.counters.totalPixelsEvaluated == kW * kH && gpuClean.counters.nanInfPixelCount == 0u &&
				 gpuClean.counters.highlightedMagentaPixelCount == 0u,
			 "clean frame should have 0 magenta fault highlights" );
	requireNear( gpuClean.capture.baseColor.x, cpuClean.capture.baseColor.x, 1.0e-5f, "baseColor.x" );
	requireNear( gpuClean.capture.worldNormal.z, cpuClean.capture.worldNormal.z, 1.0e-5f, "worldNormal.z" );
	requireNear( gpuClean.capture.perceptualRoughness, cpuClean.capture.perceptualRoughness, 1.0e-5f, "roughness" );
	requireNear( gpuClean.capture.metallic, cpuClean.capture.metallic, 1.0e-5f, "metallic" );
	requireNear( gpuClean.capture.sheenLobe.x, cpuClean.capture.sheenLobe.x, 1.0e-4f, "sheenLobe.x" );
	requireNear( gpuClean.capture.coatLobe.x, cpuClean.capture.coatLobe.x, 1.0e-4f, "coatLobe.x" );
	requireNear( gpuClean.capture.fresnel.x, cpuClean.capture.fresnel.x, 1.0e-5f, "fresnel.x" );
	requireNear( gpuClean.capture.decayMask, cpuClean.capture.decayMask, 1.0e-5f, "decayMask" );
	requireNear( gpuClean.capture.wetFilmDepthMm, cpuClean.capture.wetFilmDepthMm, 1.0e-5f, "wetFilmDepthMm" );
	requireNear( gpuClean.capture.diffuseIrradiance.x, cpuClean.capture.diffuseIrradiance.x, 1.0e-4f, "diffuseIrrad" );
	requireNear( gpuClean.capture.specularRadiance.x, cpuClean.capture.specularRadiance.x, 1.0e-4f, "specRad" );
	requireNear( gpuClean.capture.finalRadiance.x, cpuClean.capture.finalRadiance.x, 1.0e-4f, "finalRad" );

	// Planted GPU NaN at (7, 11) -> Click-Any-Pixel captures nanInfFlag==1 AND overlay paints neon magenta (1,0,1,1)!
	const PixelDebugResult gpuNan = debugger.capturePixelAndOverlayMetal(
		gpu, queue, debugLib, surfaces, kW, kH, 7u, 11u, 0x0Fu, 64u, PixelDebugFaultMode::InjectNan, 7u, 11u );
	require( gpuNan.succeeded && gpuNan.capture.nanInfFlag == 1u && std::isnan( gpuNan.capture.finalRadiance.x ),
			 "GPU pixel debugger MUST capture nanInfFlag==1 on planted NaN pixel (7, 11)" );
	require( gpuNan.counters.nanInfPixelCount == 1u && gpuNan.counters.highlightedMagentaPixelCount == 1u &&
				 gpuNan.counters.firstFaultPixelX == 7u && gpuNan.counters.firstFaultPixelY == 11u,
			 "GPU overlay atomic counters must pinpoint planted NaN pixel (7, 11)" );
	require( PixelDebugResult::isNeonMagenta( gpuNan.overlayPixelAt( 7u, 11u ) ),
			 "NaN pixel (7, 11) MUST be highlighted in neon magenta (1, 0, 1, 1)" );
	require( !PixelDebugResult::isNeonMagenta( gpuNan.overlayPixelAt( 8u, 11u ) ),
			 "healthy neighbor pixel (8, 11) must NOT be highlighted magenta" );

	// Strict RFC 8259 JSON export even when finalRadiance contains NaN!
	auto parsedNanJson = engine::core::parseConfigJson( gpuNan.toJson(), "<pixel-debug-nan>" );
	require( bool( parsedNanJson ) && parsedNanJson.value().isObject(),
			 "PixelDebugResult::toJson() must emit strict RFC 8259 JSON (null, never raw NaN)" );

	// Planted Energy Violation at (21, 5) -> energyViolationFlag==1 AND neon magenta highlight!
	const PixelDebugResult gpuEnergy = debugger.capturePixelAndOverlayMetal(
		gpu, queue, debugLib, surfaces, kW, kH, 21u, 5u, 0x0Fu, 64u, PixelDebugFaultMode::InjectEnergyViolation, 21u,
		5u );
	require( gpuEnergy.succeeded && gpuEnergy.capture.energyViolationFlag == 1u && gpuEnergy.capture.nanInfFlag == 0u,
			 "GPU pixel debugger MUST flag energy violation at (21, 5)" );
	require( PixelDebugResult::isNeonMagenta( gpuEnergy.overlayPixelAt( 21u, 5u ) ),
			 "energy-violation pixel (21, 5) MUST be highlighted neon magenta (1, 0, 1, 1)" );

	// ------------------------------------------------------------------------
	// 5B. OrraPsoGovernance: Dead-Variant Pruning, Warm Archive Hit-Rate &
	//     Zero-Hitch Fallback -> Async Specialized Upgrade
	// ------------------------------------------------------------------------
	const EngineShaderFixture fx = buildCleanSurfaceFeatureGraph();
	OrraPsoGovernance governance( dbgPsoCfg );

	// 10 optional boolean axes -> naive 2^10 = 1024 combinatorial variants!
	std::vector<OptionalFeatureAxis> axes;
	for ( uint32_t a = 0u; a < 10u; ++a ) {
		axes.push_back( OptionalFeatureAxis{ "opt_axis_" + std::to_string( a ), 2u } );
	}
	const std::vector<VariantConstraintRule> rules = {
		VariantConstraintRule{ VariantConstraintKind::MutuallyExclusive, "sheen_lobe", "transmission_lobe" },
	};

	std::vector<SceneMaterialFeatureSet> sceneSets;
	// Material 0: Standard surface with spec enabled
	SceneMaterialFeatureSet m0{};
	m0.materialId = "mat_painted_metal";
	m0.entryPointName = "shadeSurfaceKernel";
	m0.selectedFeatures = { "surface_uber_eval", "clearcoat_lobe" };
	m0.constantOverrides["kEnableMicrofacetSpec"] = FeatureFunctionConstantValue{ std::in_place_type<bool>, true };
	m0.constantOverrides["kSpecExposureScale"] = FeatureFunctionConstantValue{ std::in_place_type<float>, 1.0f };
	sceneSets.push_back( m0 );

	// Material 1: Exact duplicate feature/constant signature -> deduplicated alias!
	SceneMaterialFeatureSet m1 = m0;
	m1.materialId = "mat_painted_metal_alias";
	sceneSets.push_back( m1 );

	// Material 2: Fabric with sheen + spec disabled
	SceneMaterialFeatureSet m2{};
	m2.materialId = "mat_woven_fabric";
	m2.entryPointName = "shadeSurfaceKernel";
	m2.selectedFeatures = { "surface_uber_eval", "sheen_lobe" };
	m2.constantOverrides["kEnableMicrofacetSpec"] = FeatureFunctionConstantValue{ std::in_place_type<bool>, false };
	m2.constantOverrides["kSpecExposureScale"] = FeatureFunctionConstantValue{ std::in_place_type<float>, 0.5f };
	sceneSets.push_back( m2 );

	// Material 3: Translucent glass with transmission
	SceneMaterialFeatureSet m3{};
	m3.materialId = "mat_clear_glass";
	m3.entryPointName = "shadeSurfaceKernel";
	m3.selectedFeatures = { "surface_uber_eval", "transmission_lobe" };
	m3.constantOverrides["kEnableMicrofacetSpec"] = FeatureFunctionConstantValue{ std::in_place_type<bool>, true };
	m3.constantOverrides["kSpecExposureScale"] = FeatureFunctionConstantValue{ std::in_place_type<float>, 1.25f };
	sceneSets.push_back( m3 );

	// Material 4: Invalid mutually-exclusive combo (sheen + transmission) -> pruned!
	SceneMaterialFeatureSet m4{};
	m4.materialId = "mat_invalid_sheen_glass";
	m4.entryPointName = "shadeSurfaceKernel";
	m4.selectedFeatures = { "surface_uber_eval", "sheen_lobe", "transmission_lobe" };
	sceneSets.push_back( m4 );

	const VariantPruningReport pruneRep =
		governance.analyzeAndRegisterReachableVariants( fx.registry, sceneSets, axes, rules, fx.env );
	require( pruneRep.succeeded, "variant pruning must succeed" );
	require( pruneRep.naiveCombinatorialVariantCount == 1024ull, "expected 1024 naive combinatorial variants" );
	require( pruneRep.reachableVariantCount == 3ull, "expected exactly 3 unique reachable variants" );
	require( pruneRep.prunedVariantCount == 1021ull, "expected 1021 dead variants pruned" );
	require( pruneRep.deduplicatedAliasCount == 1ull, "expected 1 deduplicated alias" );
	require( pruneRep.rejectedInvalidSceneSetCount == 1ull, "expected 1 mutually-exclusive scene set rejected" );

	// Compile fallback uber PSO + library for variant 0 and prove zero-hitch fallback -> async resident upgrade!
	OrraShaderChecker checker( checkerCfg );
	const Gate2CompileReport fbCompile =
		checker.runGate2MetalCompile( gpu, pruneRep.reachableVariants[0].resolvedBundle, "shadeSurfaceKernel" );
	require( fbCompile.passed && fbCompile.computePipeline != nil && fbCompile.library != nil,
			 "fallback uber PSO compile failed" );
	governance.installFallbackPsoMetal( fbCompile.computePipeline );

	const Digest256 targetKey = pruneRep.reachableVariants[0].archiveKey;
	// First dispatch: unloaded -> MUST immediately serve Tier-0 fallback with 0 main-thread stall and kick async warm!
	const PsoDispatchDecision firstDec =
		governance.dispatchVariantOrFallbackMetal( targetKey, gpu, fbCompile.library );
	require( firstDec.valid && firstDec.usedFallback && !firstDec.stalledMainThread &&
				 firstDec.pipeline == fbCompile.computePipeline,
			 "first dispatch of unloaded variant MUST serve fallback PSO with zero hitch" );

	// Wait for off-thread Metal async completion handler to warm the specialized variant!
	governance.waitForAsyncWarmingIdle();

	// Second dispatch: variant is now Resident -> switches seamlessly to specialized PSO!
	const PsoDispatchDecision secondDec =
		governance.dispatchVariantOrFallbackMetal( targetKey, gpu, fbCompile.library );
	require( secondDec.valid && !secondDec.usedFallback && !secondDec.stalledMainThread &&
				 secondDec.variantState == GovernedPsoState::Resident && secondDec.pipeline != nil,
			 "subsequent dispatch after async warming MUST use resident specialized PSO" );

	// Verify content-addressed warm archive hit-rate tracking
	for ( int k = 0; k < 20; ++k ) {
		require( governance.lookupArchiveWarm( targetKey ), "warmed variant key should hit archive" );
	}
	const PsoGovernanceTelemetry psoTel = governance.telemetry();
	require( psoTel.prunedVariantCount == 1021ull && psoTel.mainThreadStalls == 0ull &&
				 psoTel.fallbackDispatches >= 1ull && psoTel.specializedDispatches >= 1ull &&
				 psoTel.meetsWarmHitTarget && psoTel.warmHitRate >= 0.95,
			 "PSO governance telemetry invariants failed" );
	auto parsedPsoJson = engine::core::parseConfigJson( psoTel.toJson(), "<pso-governance-json>" );
	require( bool( parsedPsoJson ) && parsedPsoJson.value().isObject(),
			 "PsoGovernanceTelemetry::toJson() must be strict RFC 8259 JSON" );

	// ------------------------------------------------------------------------
	// 5C. Transactional < 10 ms Hot-Reload Guard (Rollback on Bad Edits!)
	// ------------------------------------------------------------------------
	EngineShaderFixture hrFx = buildCleanSurfaceFeatureGraph();
	const std::vector<std::string> sel = { "surface_uber_eval" };
	const CheckerMaterialParams cleanMat = checker_detail::makeDefaultCleanMaterial();

	TransactionalShaderHotReloader reloader( dbgPsoCfg, checkerCfg );
	const HotReloadTransactionResult initTx = reloader.installInitialKnownGoodMetal(
		gpu, queue, checkerLib, hrFx.registry, sel, "shadeSurfaceKernel", hrFx.env, cleanMat );
	require( initTx.committed && initTx.activeGeneration == 1ull && reloader.activePipeline() != nil,
			 "initial known-good PSO install failed" );
	id<MTLComputePipelineState> knownGoodPso = reloader.activePipeline();
	const Digest256 knownGoodKey = reloader.activeBundleKey();

	// Bad Edit #1 (Gate 1): Delete helper definition -> fast < 10 ms rollback, known-good PSO stays active!
	EngineShaderFixture badG1Fx = hrFx;
	FeatureCartridgeSpec delHelper = *badG1Fx.registry.find( "shared_fresnel_core" );
	delHelper.shaderSource = "float evalEnergyFactor(float r) { return clamp(1.0f - 0.1f * r, 0.5f, 1.0f); }";
	require( badG1Fx.registry.replaceCartridge( delHelper ), "apply deleted-helper edit" );
	const HotReloadTransactionResult badTx1 = reloader.attemptLiveEditMetal(
		gpu, queue, checkerLib, badG1Fx.registry, sel, "shadeSurfaceKernel", badG1Fx.env, cleanMat );
	require( !badTx1.committed && badTx1.rolledBackToKnownGood && badTx1.failedGate == 1u && badTx1.withinBudget &&
				 reloader.activeGeneration() == 1ull && reloader.activePipeline() == knownGoodPso &&
				 reloader.activeBundleKey() == knownGoodKey && badTx1.file == "Engine/Shaders/SharedFresnelCore.metal" &&
				 badTx1.line == 14u,
			 "Bad Edit #1 MUST roll back in < 10 ms keeping known-good PSO active and reporting exact file:line" );

	// Bad Edit #2 (Gate 2): Inject syntax error inside entry kernel -> Gate 2 rollback, known-good PSO stays active!
	EngineShaderFixture badG2Fx = hrFx;
	FeatureCartridgeSpec syntaxBad = *badG2Fx.registry.find( "surface_uber_eval" );
	const size_t bodyPos = syntaxBad.shaderSource.find( "float specVal = 0.0f;" );
	require( bodyPos != std::string::npos, "anchor missing for syntax edit" );
	syntaxBad.shaderSource.insert( bodyPos, "float brokenSyntax = undeclaredLiveEditVar + ;\n    " );
	require( badG2Fx.registry.replaceCartridge( syntaxBad ), "apply syntax-error edit" );
	const HotReloadTransactionResult badTx2 = reloader.attemptLiveEditMetal(
		gpu, queue, checkerLib, badG2Fx.registry, sel, "shadeSurfaceKernel", badG2Fx.env, cleanMat );
	require( !badTx2.committed && badTx2.rolledBackToKnownGood && badTx2.failedGate == 2u &&
				 reloader.activeGeneration() == 1ull && reloader.activePipeline() == knownGoodPso &&
				 badTx2.file == "Engine/Shaders/SurfaceUberEval.metal" && badTx2.line >= 30u,
			 "Bad Edit #2 MUST roll back at Gate 2 keeping known-good PSO active with exact file:line" );

	// Bad Edit #3 (Gate 3): Material edit breaks energy conservation (2.0x) -> Gate 3 rollback!
	CheckerMaterialParams badEnergyMat = cleanMat;
	badEnergyMat.baseColorMetallic = simd_make_float4( 0.90f, 0.90f, 0.90f, 0.0f );
	badEnergyMat.energyScale = 2.0f;
	const HotReloadTransactionResult badTx3 = reloader.attemptLiveEditMetal(
		gpu, queue, checkerLib, hrFx.registry, sel, "shadeSurfaceKernel", hrFx.env, badEnergyMat );
	require( !badTx3.committed && badTx3.rolledBackToKnownGood && badTx3.failedGate == 3u &&
				 reloader.activeGeneration() == 1ull && reloader.activePipeline() == knownGoodPso,
			 "Bad Edit #3 MUST roll back at Gate 3 keeping known-good PSO active" );

	// Good Edit: Valid refinement -> atomically commits generation 2!
	FeatureCartridgeSpec goodEdit = *hrFx.registry.find( "shared_fresnel_core" );
	goodEdit.shaderSource =
		"float evalHelperFresnel(float f0, float cosTheta) {\n"
		"    float m = clamp(1.0f - cosTheta, 0.0f, 1.0f);\n"
		"    float m2 = m * m;\n"
		"    return f0 + (1.0f - f0) * (m2 * m2 * m);\n"
		"}\n"
		"float evalEnergyFactor(float roughness) {\n"
		"    return clamp(1.0f - 0.08f * roughness, 0.5f, 1.0f);\n"
		"}";
	require( hrFx.registry.replaceCartridge( goodEdit ), "apply valid edit" );
	const HotReloadTransactionResult goodTx = reloader.attemptLiveEditMetal(
		gpu, queue, checkerLib, hrFx.registry, sel, "shadeSurfaceKernel", hrFx.env, cleanMat );
	require( goodTx.committed && !goodTx.rolledBackToKnownGood && goodTx.activeGeneration == 2ull &&
				 reloader.activeGeneration() == 2ull && reloader.commitCount() == 2ull &&
				 reloader.rollbackCount() == 3ull && reloader.activeBundleKey() != knownGoodKey &&
				 reloader.activePipeline() != nil,
			 "valid live edit MUST atomically commit generation 2" );

	std::printf( "[PASS] Suite 5 (h): Click-Any-Pixel GPU capture + magenta NaN/energy overlay, dead-variant "
				 "pruning (%llu/%llu pruned, 0 stalls, warmHit=%.1f%%), & transactional hot-reload (3 rollbacks in "
				 "%.3f ms + atomic gen2 commit)\n",
				 static_cast<unsigned long long>( psoTel.prunedVariantCount ),
				 static_cast<unsigned long long>( psoTel.naiveVariantCount ), psoTel.warmHitRate * 100.0,
				 badTx1.elapsedMs );
}

} // namespace

int main() {
	@autoreleasepool {
		const std::filesystem::path orraRoot = findOrraMetalRoot();
		const LoadedConfigs cfgs = runSuite0ConfigsAndAbi( orraRoot );

		id<MTLDevice> gpu = MTLCreateSystemDefaultDevice();
		require( gpu != nil, "MTLCreateSystemDefaultDevice() returned nil" );
		id<MTLCommandQueue> queue = [gpu newCommandQueue];
		require( queue != nil, "newCommandQueue returned nil" );

		std::string checkerLibErr;
		id<MTLLibrary> checkerLib = compileShaderCheckerMetalLibrary( gpu, checkerLibErr );
		if ( checkerLib == nil ) {
			std::fprintf( stderr, "[FAIL] OrraShaderChecker.metal compile error: %s\n", checkerLibErr.c_str() );
			return 1;
		}

		std::string debugLibErr;
		id<MTLLibrary> debugLib = compilePixelDebuggerMetalLibrary( gpu, debugLibErr );
		if ( debugLib == nil ) {
			std::fprintf( stderr, "[FAIL] OrraPixelDebuggerAndPsoGovernance.metal compile error: %s\n",
						  debugLibErr.c_str() );
			return 1;
		}

		runSuite1RecursiveOslRejection( cfgs.checkerCfg );
		runSuite2DeletedHelperRemappingAndWarnings( gpu, cfgs.checkerCfg );
		runSuite3PhysicsParityAndTbdr( gpu, queue, checkerLib, cfgs.checkerCfg );
		runSuite4LookDevBindingCanaryAndAllSevenGates( gpu, queue, checkerLib, cfgs.checkerCfg );
		runSuite5PixelDebuggerPsoGovernanceAndHotReload( gpu, queue, checkerLib, debugLib, cfgs.checkerCfg,
														 cfgs.dbgPsoCfg );

		std::printf( "\n[ALL PASS] OrraShaderCheckerAndDebuggerTest passed all 7 gates + pixel debugger + PSO "
					 "governance on %s!\n",
					 gpu.name.UTF8String );
		return 0;
	}
}
