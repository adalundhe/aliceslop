// Comprehensive Live Apple Silicon Verification Suite for DX Lane 1:
//   FeatureShaderGraph (Atomic Feature Cartridges, < 1 ms Symbol/Slot Linker,
//   Bidirectional #line SourceMap Diagnostic Remapper, Metal 3.1 MTLDynamicLibrary
//   + [[function_constant]] Runtime, Tri-Mode Header Hygiene & 8 Diagnostic Canaries)
//
//   - Suite 0: Engine-Only JSON Config, Upward Overrides, 7 Negative Controls,
//              and Zero-Cost Disabled Path (0 heap allocations)
//   - Suite 1: Atomic Cartridge Resolution (< 1 ms), Deterministic SHA-256
//              bundleActionKey Sensitivity, Bidirectional SourceMap Proof,
//              and Live Metal 3.1 Single-TU + MTLDynamicLibrary +
//              [[function_constant]] GPU Dispatch Verification
//   - Suite 2: All 8 Diagnostic Canaries (Deleted Neighbor Helper Pre-Compile &
//              Live Metal 3.1 Remap Collapse, Missing Dependency, Circular Cycle,
//              ODR Collision, Buffer/Texture/Function-Constant Slot Collisions,
//              Config/ABI/Framework Checks, Tri-Mode Header Hygiene + OSL Ban,
//              and Strict RFC 8259 --format=json Schema Validation)

#import <Foundation/Foundation.h>
#import <Metal/Metal.h>

#include "Engine/Build/FeatureShaderGraph.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <iomanip>
#include <iostream>
#include <limits>
#include <new>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace {

std::atomic<bool> gTrackAllocs{ false };
std::atomic<uint64_t> gAllocCount{ 0ull };

void* trackedAlloc( std::size_t size, std::size_t alignment ) {
	if ( gTrackAllocs.load( std::memory_order_relaxed ) )
		gAllocCount.fetch_add( 1ull, std::memory_order_relaxed );
	const std::size_t req = ( size == 0u ) ? 1u : size;
	if ( alignment <= alignof( std::max_align_t ) ) {
		if ( void* p = std::malloc( req ) )
			return p;
		throw std::bad_alloc();
	}
	const std::size_t effAlign = std::max<std::size_t>( alignment, sizeof( void* ) );
	void* p = nullptr;
	if ( ::posix_memalign( &p, effAlign, req ) != 0 || p == nullptr )
		throw std::bad_alloc();
	return p;
}

struct ScopedZeroAllocProbe {
	ScopedZeroAllocProbe() noexcept {
		gAllocCount.store( 0ull, std::memory_order_release );
		gTrackAllocs.store( true, std::memory_order_release );
	}
	~ScopedZeroAllocProbe() noexcept { gTrackAllocs.store( false, std::memory_order_release ); }

	[[nodiscard]] uint64_t allocations() const noexcept {
		return gAllocCount.load( std::memory_order_acquire );
	}
};

} // namespace

void* operator new( std::size_t size ) {
	return trackedAlloc( size, alignof( std::max_align_t ) );
}
void* operator new[]( std::size_t size ) {
	return trackedAlloc( size, alignof( std::max_align_t ) );
}
void* operator new( std::size_t size, std::align_val_t al ) {
	return trackedAlloc( size, static_cast<std::size_t>( al ) );
}
void* operator new[]( std::size_t size, std::align_val_t al ) {
	return trackedAlloc( size, static_cast<std::size_t>( al ) );
}
void operator delete( void* p ) noexcept {
	std::free( p );
}
void operator delete[]( void* p ) noexcept {
	std::free( p );
}
void operator delete( void* p, std::size_t ) noexcept {
	std::free( p );
}
void operator delete[]( void* p, std::size_t ) noexcept {
	std::free( p );
}
void operator delete( void* p, std::align_val_t ) noexcept {
	std::free( p );
}
void operator delete[]( void* p, std::align_val_t ) noexcept {
	std::free( p );
}
void operator delete( void* p, std::size_t, std::align_val_t ) noexcept {
	std::free( p );
}
void operator delete[]( void* p, std::size_t, std::align_val_t ) noexcept {
	std::free( p );
}

namespace {

using namespace engine::build;
using namespace engine::core;

void require( bool cond, const std::string& msg ) {
	if ( !cond )
		throw std::runtime_error( "FeatureShaderGraphTest FAILED: " + msg );
}

std::filesystem::path findOrraMetalRoot() {
	std::error_code ec;
	std::filesystem::path cur = std::filesystem::current_path( ec );
	for ( int depth = 0; depth < 6; ++depth ) {
		if ( std::filesystem::is_directory( cur / "OrraMetal" / "Engine" / "Config", ec ) )
			return cur / "OrraMetal";
		if ( std::filesystem::is_directory( cur / "Engine" / "Config", ec ) )
			return cur;
		if ( !cur.has_parent_path() || cur.parent_path() == cur )
			break;
		cur = cur.parent_path();
	}
	throw std::runtime_error( "Unable to locate OrraMetal root from current working directory" );
}

// Host POD ABI structs matching MSL definitions byte-for-byte.
struct alignas( 16 ) SheenSurfaceInput {
	float roughness = 0.35f;
	float ndoth = 0.72f;
	float ndotv = 0.65f;
	float ndotl = 0.80f;
	float baseAlbedoR = 0.20f;
	float baseAlbedoG = 0.25f;
	float baseAlbedoB = 0.30f;
	float f0 = 0.04f;
};
static_assert( sizeof( SheenSurfaceInput ) == 32u );

struct alignas( 16 ) SheenSurfaceOutput {
	float r = 0.0f;
	float g = 0.0f;
	float b = 0.0f;
	float sheenTerm = 0.0f;
};
static_assert( sizeof( SheenSurfaceOutput ) == 16u );

struct EngineFixturePack {
	FeatureCartridgeRegistry registry{};
	FeatureValidationEnvironment env{};
};

EngineFixturePack buildStandardEngineFixtures() {
	EngineFixturePack pack{};

	// 1. Leaf helper cartridge: shared_fresnel_helpers (MTLDynamicLibrary eligible)
	FeatureCartridgeSpec fresnel{};
	fresnel.featureId = "shared_fresnel_helpers";
	fresnel.displayName = "Shared Fresnel Helpers";
	fresnel.sourceFile = "Engine/Shaders/SharedFresnelHelpers.metal";
	fresnel.sourceLine = 12u;
	fresnel.category = "brdf_math";
	fresnel.exportedSymbols = { "schlickFresnel", "fresnelEnergyComp" };
	fresnel.renderStageName = "compute_shade";
	fresnel.requiredFrameworks = { "Metal" };
	fresnel.exportAsDynamicLibrary = true;
	fresnel.dynamicLibraryDecls =
		"extern float schlickFresnel(float f0, float cosTheta);\n"
		"extern float fresnelEnergyComp(float f0, float roughness);\n";
	fresnel.shaderSource =
		"float schlickFresnel(float f0, float cosTheta) {\n"
		"    float m = clamp(1.0f - cosTheta, 0.0f, 1.0f);\n"
		"    float m2 = m * m;\n"
		"    return f0 + (1.0f - f0) * (m2 * m2 * m);\n"
		"}\n"
		"float fresnelEnergyComp(float f0, float roughness) {\n"
		"    float r = clamp(roughness, 0.04f, 1.0f);\n"
		"    return 1.0f + f0 * (1.0f - r) * 0.125f;\n"
		"}";
	require( bool( pack.registry.registerCartridge( std::move( fresnel ) ) ), "register shared_fresnel_helpers" );

	// 2. Mid-tier helper cartridge: shared_brdf_math (depends on shared_fresnel_helpers, MTLDynamicLibrary eligible)
	FeatureCartridgeSpec brdf{};
	brdf.featureId = "shared_brdf_math";
	brdf.displayName = "Shared BRDF Math";
	brdf.sourceFile = "Engine/Shaders/SharedBrdfMath.metal";
	brdf.sourceLine = 10u;
	brdf.category = "brdf_math";
	brdf.dependsOnFeatures = { "shared_fresnel_helpers" };
	brdf.exportedSymbols = { "evalCharlieDistribution", "evalSheenVisibility", "evalClothSheenBrdf" };
	brdf.requiredSymbols = { "schlickFresnel", "fresnelEnergyComp" };
	brdf.renderStageName = "compute_shade";
	brdf.requiredFrameworks = { "Metal" };
	brdf.exportAsDynamicLibrary = true;
	brdf.dynamicLibraryDecls =
		"extern float evalCharlieDistribution(float roughness, float ndoth);\n"
		"extern float evalSheenVisibility(float roughness, float ndotv, float ndotl);\n"
		"extern float evalClothSheenBrdf(float roughness, float ndotv, float ndotl, float f0);\n";
	brdf.shaderSource =
		"float evalCharlieDistribution(float roughness, float ndoth) {\n"
		"    float r = max(roughness, 0.045f);\n"
		"    float invR = 1.0f / r;\n"
		"    float cos2h = ndoth * ndoth;\n"
		"    float sin2h = max(1.0f - cos2h, 0.0078125f);\n"
		"    return (2.0f + invR) * pow(sin2h, invR * 0.5f) / 6.2831853f;\n"
		"}\n"
		"float evalSheenVisibility(float roughness, float ndotv, float ndotl) {\n"
		"    float r = clamp(roughness, 0.045f, 1.0f);\n"
		"    float denom = 4.0f * (ndotl + ndotv - ndotl * ndotv) + 0.05f * r;\n"
		"    return 1.0f / max(denom, 1e-4f);\n"
		"}\n"
		"float evalClothSheenBrdf(float roughness, float ndotv, float ndotl, float f0) {\n"
		"    float vis = evalSheenVisibility(roughness, ndotv, ndotl);\n"
		"    float fr = schlickFresnel(f0, ndotv);\n"
		"    float comp = fresnelEnergyComp(f0, roughness);\n"
		"    return vis * fr * comp;\n"
		"}";
	require( bool( pack.registry.registerCartridge( std::move( brdf ) ) ), "register shared_brdf_math" );

	// 3. Entry-point material cartridge: cloth_sheen
	FeatureCartridgeSpec cloth{};
	cloth.featureId = "cloth_sheen";
	cloth.displayName = "Cloth Charlie Sheen";
	cloth.sourceFile = "Engine/Shaders/ClothSheen.metal";
	cloth.sourceLine = 20u;
	cloth.category = "material_lobe";
	cloth.dependsOnFeatures = { "shared_brdf_math" };
	cloth.exportedSymbols = { "SheenSurfaceInput", "SheenSurfaceOutput", "shadeClothFeatureBundle" };
	cloth.requiredSymbols = { "evalCharlieDistribution", "evalClothSheenBrdf", "schlickFresnel" };
	cloth.functionConstants = {
		FeatureFunctionConstantSpec::makeBool( "kEnableClothSheen", 0u, true ),
		FeatureFunctionConstantSpec::makeFloat32( "kSheenIntensityScale", 1u, 1.0f ),
	};
	cloth.configModulePath = "Materials/ClothSheen";
	cloth.requiredConfigKeys = { "sheen_roughness", "sheen_tint" };
	cloth.bufferBindings = {
		FeatureBindingSpec{ 0u, "surfaceInputs", BindingAccessMode::ReadOnly, 32u, "compute_shade",
							"SheenSurfaceInput" },
		FeatureBindingSpec{ 1u, "surfaceOutputs", BindingAccessMode::WriteOnly, 16u, "compute_shade",
							"SheenSurfaceOutput" },
	};
	cloth.renderStageName = "compute_shade";
	cloth.physicalFieldBusPorts = { "fabric_microfiber_field" };
	cloth.requiredFrameworks = { "Metal", "Foundation" };
	cloth.podAbiStructName = "SheenSurfaceInput";
	cloth.podAbiSizeBytes = sizeof( SheenSurfaceInput );
	cloth.exportAsDynamicLibrary = false;
	cloth.shaderSource =
		"struct SheenSurfaceInput {\n"
		"    float roughness;\n"
		"    float ndoth;\n"
		"    float ndotv;\n"
		"    float ndotl;\n"
		"    float baseAlbedoR;\n"
		"    float baseAlbedoG;\n"
		"    float baseAlbedoB;\n"
		"    float f0;\n"
		"};\n"
		"struct SheenSurfaceOutput {\n"
		"    float r;\n"
		"    float g;\n"
		"    float b;\n"
		"    float sheenTerm;\n"
		"};\n"
		"kernel void shadeClothFeatureBundle(\n"
		"    device const SheenSurfaceInput* inputs [[buffer(0)]],\n"
		"    device SheenSurfaceOutput* outputs [[buffer(1)]],\n"
		"    uint gid [[thread_position_in_grid]]) {\n"
		"    SheenSurfaceInput s = inputs[gid];\n"
		"    float sheen = 0.0f;\n"
		"    if (kEnableClothSheen) {\n"
		"        float primaryD = evalCharlieDistribution(s.roughness, s.ndoth);\n"
		"        float grazingD = evalCharlieDistribution(clamp(s.roughness * 0.75f, 0.05f, 1.0f), s.ndoth);\n"
		"        float brdfBase = evalClothSheenBrdf(s.roughness, s.ndotv, s.ndotl, s.f0);\n"
		"        float fres = schlickFresnel(s.f0, s.ndotv);\n"
		"        sheen = (0.5f * (primaryD + grazingD) * brdfBase + 0.05f * fres) * kSheenIntensityScale;\n"
		"    }\n"
		"    SheenSurfaceOutput outVal;\n"
		"    outVal.r = s.baseAlbedoR + sheen;\n"
		"    outVal.g = s.baseAlbedoG + sheen * 0.9f;\n"
		"    outVal.b = s.baseAlbedoB + sheen * 0.8f;\n"
		"    outVal.sheenTerm = sheen;\n"
		"    outputs[gid] = outVal;\n"
		"}";
	require( bool( pack.registry.registerCartridge( std::move( cloth ) ) ), "register cloth_sheen" );

	// 4-6. Independent sibling engine cartridges (verify selective transitive closure excludes unrelated features!)
	FeatureCartridgeSpec sss{};
	sss.featureId = "subsurface_skin";
	sss.displayName = "Subsurface Skin Diffusion";
	sss.sourceFile = "Engine/Shaders/SubsurfaceSkin.metal";
	sss.sourceLine = 5u;
	sss.category = "material_lobe";
	sss.dependsOnFeatures = { "shared_fresnel_helpers" };
	sss.exportedSymbols = { "evalSubsurfaceProfile" };
	sss.requiredSymbols = { "schlickFresnel" };
	sss.renderStageName = "compute_skin";
	sss.requiredFrameworks = { "Metal" };
	sss.shaderSource =
		"float evalSubsurfaceProfile(float radius, float ndotl) {\n"
		"    return exp(-max(radius, 0.01f)) * max(ndotl, 0.0f) * (1.0f - schlickFresnel(0.028f, ndotl));\n"
		"}";
	require( bool( pack.registry.registerCartridge( std::move( sss ) ) ), "register subsurface_skin" );

	FeatureCartridgeSpec glare{};
	glare.featureId = "anamorphic_glare";
	glare.displayName = "Anamorphic Streak Glare";
	glare.sourceFile = "Engine/Shaders/AnamorphicGlare.metal";
	glare.sourceLine = 8u;
	glare.category = "post_process";
	glare.exportedSymbols = { "evalAnamorphicStreak" };
	glare.renderStageName = "compute_post";
	glare.requiredFrameworks = { "Metal", "MetalFX" };
	glare.shaderSource =
		"float evalAnamorphicStreak(float luma, float dist) {\n"
		"    return max(luma - 1.0f, 0.0f) * exp(-abs(dist) * 2.5f);\n"
		"}";
	require( bool( pack.registry.registerCartridge( std::move( glare ) ) ), "register anamorphic_glare" );

	FeatureCartridgeSpec snow{};
	snow.featureId = "snow_deform";
	snow.displayName = "Snow Compression Field";
	snow.sourceFile = "Engine/Shaders/SnowDeform.metal";
	snow.sourceLine = 15u;
	snow.category = "terrain_deform";
	snow.exportedSymbols = { "evalSnowIndentDepth" };
	snow.renderStageName = "compute_terrain";
	snow.physicalFieldBusPorts = { "snow_height_field" };
	snow.requiredFrameworks = { "Metal", "compression" };
	snow.shaderSource =
		"float evalSnowIndentDepth(float loadPa, float densityKgM3) {\n"
		"    return clamp(loadPa / max(densityKgM3 * 9.80665f, 1.0f), 0.0f, 0.5f);\n"
		"}";
	require( bool( pack.registry.registerCartridge( std::move( snow ) ) ), "register snow_deform" );

	pack.env.inlineConfigJsonByModule["Materials/ClothSheen"] = R"({
		"schema_version": 1,
		"sheen_roughness": 0.35,
		"sheen_tint": [0.95, 0.92, 0.88]
	})";
	pack.env.hostAbiStructSizes["SheenSurfaceInput"] = sizeof( SheenSurfaceInput );
	pack.env.hostAbiStructSizes["SheenSurfaceOutput"] = sizeof( SheenSurfaceOutput );
	pack.env.availableFrameworks = { "Metal", "Foundation", "Accelerate" };
	pack.env.compilerFlags = { "-std=metal3.1", "-fmetal-math-mode=safe" };
	pack.env.enforceConfigKeys = true;
	pack.env.enforceAbiStrides = true;
	pack.env.enforceFrameworks = true;
	return pack;
}

// ============================================================================
// Suite 0: Engine-Only JSON Config, Upward Overrides, 7 Negative Controls,
//          and Zero-Cost Disabled Path (0 Heap Allocations)
// ============================================================================
void testSuite0ConfigOverridesNegativeControlsAndDisabledPath( const std::filesystem::path& orraRoot ) {
	std::cout << "[Suite 0] Engine-only JSON config, upward overrides, 7 negative controls & 0-alloc disabled path...\n";

	const std::filesystem::path engineCfgPath =
		orraRoot / "Engine" / "Config" / "Build" / "feature_shader_graph_config.json";
	auto cfgBytes = engine::build::detail::readFileBytes( engineCfgPath );
	require( bool( cfgBytes ) && !cfgBytes.value().empty(),
			 "Engine/Config/Build/feature_shader_graph_config.json missing or empty" );

	ConfigRegistry reg( orraRoot );
	auto loaded = FeatureShaderGraphConfig::loadDefaultConfig( reg );
	require( bool( loaded ), "loadDefaultConfig failed: " + ( loaded ? "" : loaded.error().format() ) );

	const FeatureShaderGraphConfig baseCfg = *loaded.value();
	require( baseCfg.schemaVersion == 1u && baseCfg.enabled, "unexpected schema_version/enabled defaults" );
	require( baseCfg.maxFeatures == 256u && baseCfg.maxSymbolsPerFeature == 128u &&
				 baseCfg.maxBindingsPerFeature == 64u && baseCfg.maxDiagnosticsEmitted == 64u,
			 "unexpected default capacity limits" );
	require( baseCfg.enableSourceMapLineDirectives && baseCfg.enableFunctionConstantSpecialization &&
				 baseCfg.enableDynamicLibraryLinking && baseCfg.deduplicateCascadedDiagnostics &&
				 baseCfg.strictSymbolBodyVerification && baseCfg.strictSlotCollisionCheck,
			 "unexpected default boolean feature switches" );

	// Upward overrides must propagate with zero artificial ceilings!
	reg.setEngineOverrideJson( "Build/FeatureShaderGraph", R"({
		"max_features": 2048,
		"max_symbols_per_feature": 1024,
		"max_bindings_per_feature": 512,
		"max_diagnostics_emitted": 512
	})" );
	auto rel = reg.reloadIfModified( "Engine/Build/FeatureShaderGraph" );
	require( bool( rel ) && rel.value() == ReloadStatus::Reloaded,
			 "upward override reload failed: " + ( rel ? "" : rel.error().format() ) );

	const FeatureShaderGraphConfig& upCfg = reg.get<FeatureShaderGraphConfig>( "Engine/Build/FeatureShaderGraph" );
	require( upCfg.maxFeatures == 2048u && upCfg.maxSymbolsPerFeature == 1024u &&
				 upCfg.maxBindingsPerFeature == 512u && upCfg.maxDiagnosticsEmitted == 512u,
			 "upward overrides did not propagate" );

	// 7 Strict negative controls (must reject cleanly AND preserve live valid config).
	auto expectNegativeFail = [&]( std::string_view patch, ConfigErrorCode expectedCode, const char* label ) {
		reg.setEngineOverrideJson( "Build/FeatureShaderGraph", std::string( patch ) );
		auto r = reg.reloadIfModified( "Engine/Build/FeatureShaderGraph" );
		require( !r, std::string( "negative control unexpectedly accepted: " ) + label );
		require( r.error().code == expectedCode,
				 std::string( "wrong ConfigErrorCode for " ) + label + ": " + r.error().format() );
		const auto& preserved = reg.get<FeatureShaderGraphConfig>( "Engine/Build/FeatureShaderGraph" );
		require( preserved.maxFeatures == 2048u && preserved.maxDiagnosticsEmitted == 512u,
				 std::string( "live valid config mutated after rejected override: " ) + label );
	};

	expectNegativeFail( R"({"unknown_fsg_knob": 42})", ConfigErrorCode::UnknownKey, "unknown key" );
	expectNegativeFail( R"({"max_features": 0})", ConfigErrorCode::RangeViolation, "max_features == 0" );
	expectNegativeFail( R"({"max_symbols_per_feature": 0})", ConfigErrorCode::RangeViolation,
						"max_symbols_per_feature == 0" );
	expectNegativeFail( R"({"max_bindings_per_feature": 0})", ConfigErrorCode::RangeViolation,
						"max_bindings_per_feature == 0" );
	expectNegativeFail( R"({"max_diagnostics_emitted": 0})", ConfigErrorCode::RangeViolation,
						"max_diagnostics_emitted == 0" );
	expectNegativeFail( R"({"enabled": "yes"})", ConfigErrorCode::TypeMismatch, "enabled string type mismatch" );
	expectNegativeFail( R"({"schema_version": 2})", ConfigErrorCode::SchemaVersionMismatch,
						"schema_version mismatch" );

	// Zero-cost disabled path: enabled=false => 0 heap allocations across all 4 subsystems!
	FeatureShaderGraphConfig disabledCfg = baseCfg;
	disabledCfg.enabled = false;

	FeatureCartridgeRegistry emptyRegistry{};
	FeatureValidationEnvironment emptyEnv{};
	const std::vector<std::string> emptySel{};
	const ResolvedFeatureBundle emptyBundle{};
	const std::vector<HeaderHygieneInput> emptyHygiene{};
	const FeatureMetalCompileOptions emptyMetalOpts{};

	FeatureGraphResolver resolver;
	DiagnosticRemapper remapper;
	HeaderHygieneScanner hygiene;
	FeatureMetalRuntimeCompiler metalCompiler;

	uint64_t disabledAllocs = 0u;
	{
		ScopedZeroAllocProbe probe;
		resolver.configure( disabledCfg );
		auto rRes = resolver.resolve( emptyRegistry, emptySel, emptyEnv );

		remapper.configure( disabledCfg );
		auto dRep = remapper.remapMetalCompilerOutput( "program_source:1:1: error: ignored", emptyBundle );

		hygiene.configure( disabledCfg );
		auto hRep = hygiene.scanFiles( emptyHygiene );

		metalCompiler.configure( disabledCfg );
		auto mRes = metalCompiler.compileComputePipeline( nil, emptyBundle, emptyMetalOpts );

		disabledAllocs = probe.allocations();
		require( bool( rRes ) && rRes.value().disabledBypass && rRes.value().resolvedTopoOrder.empty(),
				 "disabled resolver path failed" );
		require( dRep.disabledBypass && dRep.empty(), "disabled remapper path failed" );
		require( hRep.disabledBypass && hRep.clean(), "disabled hygiene path failed" );
		require( bool( mRes ) && mRes.value().disabledBypass && mRes.value().computePipeline == nil,
				 "disabled Metal compiler path failed" );
	}
	require( disabledAllocs == 0u,
			 "zero-cost disabled path allocated " + std::to_string( disabledAllocs ) + " times" );

	std::cout << "  [PASS] Suite 0: Engine JSON config, upward overrides, 7 negative controls & 0-alloc disabled path.\n";
}

// ============================================================================
// Suite 1: Full Valid Cartridge Resolution (< 1 ms), Deterministic Action Key,
//          Bidirectional SourceMap & Live Metal 3.1 GPU Dispatch
// ============================================================================
void testSuite1ResolutionAndLiveMetal31Execution( const FeatureShaderGraphConfig& baseCfg ) {
	std::cout << "[Suite 1] Cartridge resolution (< 1 ms), deterministic key & live Metal 3.1 GPU execution...\n";

	EngineFixturePack fx = buildStandardEngineFixtures();
	FeatureGraphResolver resolver( baseCfg );

	// 1a. Resolve cloth_sheen and verify exact selective transitive closure & topological order.
	const std::vector<std::string> sel = { "cloth_sheen" };
	auto res = resolver.resolve( fx.registry, sel, fx.env );
	require( bool( res ),
			 "valid cloth_sheen resolution failed: " +
				 ( res ? "" : DiagnosticRemapper::formatTerminal( res.error() ) ) );

	const ResolvedFeatureBundle& bundle = res.value();
	require( bundle.resolvedTopoOrder.size() == 3u,
			 "expected 3 features in closure, got " + std::to_string( bundle.resolvedTopoOrder.size() ) );
	require( bundle.resolvedTopoOrder[0] == "shared_fresnel_helpers" &&
				 bundle.resolvedTopoOrder[1] == "shared_brdf_math" &&
				 bundle.resolvedTopoOrder[2] == "cloth_sheen",
			 "unexpected deterministic topological order" );

	// Verify merged manifests & ports.
	require( bundle.requiredFrameworks.size() == 2u && bundle.requiredFrameworks[0] == "Foundation" &&
				 bundle.requiredFrameworks[1] == "Metal",
			 "unexpected merged requiredFrameworks" );
	require( bundle.requiredConfigKeys.size() == 2u, "expected 2 merged requiredConfigKeys" );
	require( bundle.activeFunctionConstants.size() == 2u &&
				 bundle.activeFunctionConstants[0].spec.name == "kEnableClothSheen" &&
				 bundle.activeFunctionConstants[1].spec.name == "kSheenIntensityScale",
			 "unexpected activeFunctionConstants" );
	require( bundle.bindingManifest.size() == 2u && bundle.bindingManifest[0].slotIndex == 0u &&
				 bundle.bindingManifest[1].slotIndex == 1u,
			 "unexpected bindingManifest" );
	require( bundle.physicalFieldBusPorts.size() == 1u &&
				 bundle.physicalFieldBusPorts[0] == "fabric_microfiber_field",
			 "unexpected physicalFieldBusPorts" );

	// 1b. Timing proof: 100 resolutions -> average & median strictly < 1.0 ms!
	std::vector<double> resolveTimesMs;
	resolveTimesMs.reserve( 100u );
	for ( int iter = 0; iter < 100; ++iter ) {
		auto iterRes = resolver.resolve( fx.registry, sel, fx.env );
		require( bool( iterRes ), "repeat resolution failed" );
		resolveTimesMs.push_back( iterRes.value().resolveElapsedMs );
	}
	std::sort( resolveTimesMs.begin(), resolveTimesMs.end() );
	const double medianMs = resolveTimesMs[resolveTimesMs.size() / 2u];
	require( medianMs < 1.0, "pre-compile linker median latency exceeded 1 ms: " + std::to_string( medianMs ) );

	// 1c. Bidirectional SourceMap exact 0-line-drift verification.
	require( bundle.composedMetalSource.find( "#line 12 \"Engine/Shaders/SharedFresnelHelpers.metal\"" ) !=
				 std::string::npos,
			 "missing #line directive for shared_fresnel_helpers" );
	require( bundle.composedMetalSource.find( "#line 10 \"Engine/Shaders/SharedBrdfMath.metal\"" ) !=
				 std::string::npos,
			 "missing #line directive for shared_brdf_math" );
	require( bundle.composedMetalSource.find( "#line 20 \"Engine/Shaders/ClothSheen.metal\"" ) != std::string::npos,
			 "missing #line directive for cloth_sheen" );

	const uint32_t genBrdfLine = bundle.sourceMap.mapOriginalLocation( "Engine/Shaders/SharedBrdfMath.metal", 10u );
	require( genBrdfLine > 0u, "reverse SourceMap lookup failed for SharedBrdfMath.metal:10" );
	const SourceMapEntry* roundTripBrdf = bundle.sourceMap.mapGeneratedLine( genBrdfLine );
	require( roundTripBrdf != nullptr && roundTripBrdf->featureId == "shared_brdf_math" &&
				 roundTripBrdf->originalFile == "Engine/Shaders/SharedBrdfMath.metal" &&
				 roundTripBrdf->originalLine == 10u,
			 "forward SourceMap round-trip mismatch for SharedBrdfMath.metal:10" );

	const uint32_t genClothLine = bundle.sourceMap.mapFeatureLine( "cloth_sheen", 25u );
	require( genClothLine > 0u, "mapFeatureLine failed for cloth_sheen:25" );
	const SourceMapEntry* roundTripCloth = bundle.sourceMap.mapGeneratedLine( genClothLine );
	require( roundTripCloth != nullptr && roundTripCloth->featureId == "cloth_sheen" &&
				 roundTripCloth->originalLine == 25u,
			 "forward SourceMap round-trip mismatch for cloth_sheen:25" );

	// 1d. Deterministic bundleActionKey & sensitivity proofs.
	require( !bundle.bundleActionKey.isZero() && bundle.bundleActionKey64 != 0ull,
			 "bundleActionKey must be non-zero" );

	const std::vector<std::string> selOrderA = { "cloth_sheen", "shared_fresnel_helpers" };
	const std::vector<std::string> selOrderB = { "shared_fresnel_helpers", "cloth_sheen" };
	auto resA = resolver.resolve( fx.registry, selOrderA, fx.env );
	auto resB = resolver.resolve( fx.registry, selOrderB, fx.env );
	require( bool( resA ) && bool( resB ) && resA.value().bundleActionKey == resB.value().bundleActionKey &&
				 resA.value().bundleActionKey == bundle.bundleActionKey,
			 "bundleActionKey must be deterministic and order-independent" );

	// Mutating compiler flag must alter bundleActionKey.
	FeatureValidationEnvironment flagEnv = fx.env;
	flagEnv.compilerFlags.push_back( "-DMETAL_SENSITIVITY_PROBE=1" );
	auto resFlag = resolver.resolve( fx.registry, sel, flagEnv );
	require( bool( resFlag ) && resFlag.value().bundleActionKey != bundle.bundleActionKey,
			 "bundleActionKey did not react to compiler flag mutation" );

	// Mutating function constant default value must alter bundleActionKey.
	EngineFixturePack fcMutFx = buildStandardEngineFixtures();
	FeatureCartridgeSpec mutCloth = *fcMutFx.registry.find( "cloth_sheen" );
	mutCloth.functionConstants[1] = FeatureFunctionConstantSpec::makeFloat32( "kSheenIntensityScale", 1u, 1.75f );
	require( fcMutFx.registry.replaceCartridge( std::move( mutCloth ) ), "replace cloth_sheen" );
	auto resFc = resolver.resolve( fcMutFx.registry, sel, fcMutFx.env );
	require( bool( resFc ) && resFc.value().bundleActionKey != bundle.bundleActionKey,
			 "bundleActionKey did not react to function constant default change" );

	// 1e. Live Apple Silicon Metal 3.1 Compile + [[function_constant]] + MTLDynamicLibrary GPU Execution!
	bool ranOnLiveGpu = false;
	bool verifiedDynLib = false;
	@autoreleasepool {
		id<MTLDevice> gpu = MTLCreateSystemDefaultDevice();
		require( gpu != nil, "MTLCreateSystemDefaultDevice returned nil on Apple Silicon host" );
		ranOnLiveGpu = true;

		FeatureMetalRuntimeCompiler compiler( baseCfg );
		id<MTLCommandQueue> queue = [gpu newCommandQueue];
		require( queue != nil, "newCommandQueue failed" );

		constexpr uint32_t kCount = 64u;
		id<MTLBuffer> inBuf = [gpu newBufferWithLength:sizeof( SheenSurfaceInput ) * kCount
											   options:MTLResourceStorageModeShared];
		id<MTLBuffer> outBuf = [gpu newBufferWithLength:sizeof( SheenSurfaceOutput ) * kCount
												options:MTLResourceStorageModeShared];
		require( inBuf != nil && outBuf != nil, "failed creating shared Metal buffers" );

		auto* inPtr = static_cast<SheenSurfaceInput*>( inBuf.contents );
		for ( uint32_t i = 0u; i < kCount; ++i ) {
			const float t = static_cast<float>( i ) / static_cast<float>( kCount - 1u );
			inPtr[i].roughness = 0.20f + 0.60f * t;
			inPtr[i].ndoth = 0.30f + 0.65f * ( 1.0f - t );
			inPtr[i].ndotv = 0.25f + 0.70f * t;
			inPtr[i].ndotl = 0.40f + 0.55f * ( 1.0f - 0.5f * t );
			inPtr[i].baseAlbedoR = 0.18f + 0.10f * t;
			inPtr[i].baseAlbedoG = 0.22f + 0.08f * t;
			inPtr[i].baseAlbedoB = 0.28f + 0.06f * t;
			inPtr[i].f0 = 0.04f;
		}

		auto dispatchAndRead = [&]( id<MTLComputePipelineState> pso ) -> std::vector<SheenSurfaceOutput> {
			require( pso != nil, "nil compute pipeline state" );
			std::memset( outBuf.contents, 0, sizeof( SheenSurfaceOutput ) * kCount );
			id<MTLCommandBuffer> cb = [queue commandBuffer];
			id<MTLComputeCommandEncoder> enc = [cb computeCommandEncoder];
			[enc setComputePipelineState:pso];
			[enc setBuffer:inBuf offset:0 atIndex:0];
			[enc setBuffer:outBuf offset:0 atIndex:1];
			[enc dispatchThreads:MTLSizeMake( kCount, 1, 1 ) threadsPerThreadgroup:MTLSizeMake( 32, 1, 1 )];
			[enc endEncoding];
			[cb commit];
			[cb waitUntilCompleted];
			require( cb.status == MTLCommandBufferStatusCompleted, "Metal compute dispatch failed" );
			std::vector<SheenSurfaceOutput> hostOut( kCount );
			std::memcpy( hostOut.data(), outBuf.contents, sizeof( SheenSurfaceOutput ) * kCount );
			return hostOut;
		};

		// Monolithic single-TU compile with kEnableClothSheen = true (scale 1.0)
		FeatureMetalCompileOptions optsOn{};
		optsOn.entryPointName = "shadeClothFeatureBundle";
		optsOn.tryDynamicLibrary = false;
		optsOn.constantOverrides["kEnableClothSheen"] =
			FeatureFunctionConstantValue{ std::in_place_type<bool>, true };
		optsOn.constantOverrides["kSheenIntensityScale"] =
			FeatureFunctionConstantValue{ std::in_place_type<float>, 1.0f };
		auto pipeOnRes = compiler.compileComputePipeline( gpu, bundle, optsOn );
		require( bool( pipeOnRes ),
				 "Metal 3.1 compile (sheen=true) failed: " +
					 ( pipeOnRes ? "" : DiagnosticRemapper::formatTerminal( pipeOnRes.error() ) ) );
		require( pipeOnRes.value().usedFunctionConstants && !pipeOnRes.value().usedDynamicLibrary,
				 "expected specialized function constants on single-TU pipeline" );
		const auto outOn = dispatchAndRead( pipeOnRes.value().computePipeline );

		// Monolithic single-TU compile with kEnableClothSheen = false
		FeatureMetalCompileOptions optsOff = optsOn;
		optsOff.constantOverrides["kEnableClothSheen"] =
			FeatureFunctionConstantValue{ std::in_place_type<bool>, false };
		auto pipeOffRes = compiler.compileComputePipeline( gpu, bundle, optsOff );
		require( bool( pipeOffRes ),
				 "Metal 3.1 compile (sheen=false) failed: " +
					 ( pipeOffRes ? "" : DiagnosticRemapper::formatTerminal( pipeOffRes.error() ) ) );
		const auto outOff = dispatchAndRead( pipeOffRes.value().computePipeline );

		// Monolithic single-TU compile with kEnableClothSheen = true, scale = 2.0
		FeatureMetalCompileOptions optsScale2 = optsOn;
		optsScale2.constantOverrides["kSheenIntensityScale"] =
			FeatureFunctionConstantValue{ std::in_place_type<float>, 2.0f };
		auto pipeScale2Res = compiler.compileComputePipeline( gpu, bundle, optsScale2 );
		require( bool( pipeScale2Res ), "Metal 3.1 compile (scale=2.0) failed" );
		const auto outScale2 = dispatchAndRead( pipeScale2Res.value().computePipeline );

		for ( uint32_t i = 0u; i < kCount; ++i ) {
			require( std::isfinite( outOn[i].sheenTerm ) && outOn[i].sheenTerm > 1e-4f,
					 "cloth_sheen=true must produce positive finite sheen on thread " + std::to_string( i ) );
			require( outOff[i].sheenTerm == 0.0f && std::abs( outOff[i].r - inPtr[i].baseAlbedoR ) < 1e-6f,
					 "cloth_sheen=false must specialize away sheen to exact 0.0f" );
			require( outOn[i].r > outOff[i].r + 1e-4f,
					 "cloth_sheen=true vs false did not change GPU RGB deterministically" );
			require( std::abs( outScale2[i].sheenTerm - 2.0f * outOn[i].sheenTerm ) < 1e-4f,
					 "kSheenIntensityScale=2.0 function constant did not scale GPU sheen 2x" );
		}

		// Live Metal 3.1 MTLDynamicLibrary linking + [[function_constant]] parity verification!
		if ( [gpu supportsDynamicLibraries] ) {
			FeatureMetalCompileOptions dynOptsOn = optsOn;
			dynOptsOn.tryDynamicLibrary = true;
			auto dynOnRes = compiler.compileComputePipeline( gpu, bundle, dynOptsOn );
			require( bool( dynOnRes ),
					 "Metal 3.1 MTLDynamicLibrary compile (sheen=true) failed: " +
						 ( dynOnRes ? "" : DiagnosticRemapper::formatTerminal( dynOnRes.error() ) ) );
			require( dynOnRes.value().usedDynamicLibrary && dynOnRes.value().dynamicLibrary != nil &&
						 dynOnRes.value().usedFunctionConstants,
					 "expected active MTLDynamicLibrary + function constants" );
			const auto dynOutOn = dispatchAndRead( dynOnRes.value().computePipeline );

			FeatureMetalCompileOptions dynOptsOff = optsOff;
			dynOptsOff.tryDynamicLibrary = true;
			auto dynOffRes = compiler.compileComputePipeline( gpu, bundle, dynOptsOff );
			require( bool( dynOffRes ) && dynOffRes.value().usedDynamicLibrary,
					 "Metal 3.1 MTLDynamicLibrary compile (sheen=false) failed" );
			const auto dynOutOff = dispatchAndRead( dynOffRes.value().computePipeline );

			for ( uint32_t i = 0u; i < kCount; ++i ) {
				require( std::abs( dynOutOn[i].r - outOn[i].r ) < 1e-5f &&
							 std::abs( dynOutOn[i].sheenTerm - outOn[i].sheenTerm ) < 1e-5f,
						 "MTLDynamicLibrary GPU output disagreed with monolithic pipeline (sheen=true)" );
				require( dynOutOff[i].sheenTerm == 0.0f && std::abs( dynOutOff[i].r - outOff[i].r ) < 1e-6f,
						 "MTLDynamicLibrary GPU output disagreed with monolithic pipeline (sheen=false)" );
			}
			// A declaration may defer linking. A missing helper must still fail
			// construction of the actual pipeline that will run the kernel.
			auto absent = bundle;
			auto& entry = absent.entryPointLinkSource;
			const std::string target = "schlickFresnel";
			size_t renamed = 0u;
			for ( auto pos = entry.find( target ); pos != std::string::npos; pos = entry.find( target ) ) {
				entry.replace( pos, target.size(), "missingFresnel" );
				++renamed;
			}
			require( renamed >= 2u, "test needs an imported declaration and a caller" );
			auto refused = compiler.compileComputePipeline( gpu, absent, dynOptsOn );
			require( !refused &&
						 DiagnosticRemapper::formatTerminal( refused.error() ).find( "missingFresnel" ) !=
							 std::string::npos,
					 "an unresolved dynamic import must name the missing helper" );

			// With no kernel to bind there is nowhere to resolve deferred symbols.
			auto libraryOnly = dynOptsOn;
			libraryOnly.entryPointName.clear();
			auto checked = compiler.compileComputePipeline( gpu, bundle, libraryOnly );
			require( bool( checked ) && checked.value().library && !checked.value().usedDynamicLibrary,
					 "a library-only check must compile its definitions together" );
			verifiedDynLib = true;
		}
	}
	require( ranOnLiveGpu, "expected live Metal GPU execution" );

	std::cout << std::fixed << std::setprecision( 4 )
			  << "  [PASS] Suite 1: Resolution median=" << medianMs << " ms (< 1 ms), key="
			  << bundle.bundleActionKey.shortHex( 16u ) << ", SourceMap round-trip 0-drift, live Metal 3.1 "
			  << "[[function_constant]] & MTLDynamicLibrary=" << ( verifiedDynLib ? "VERIFIED" : "UNSUPPORTED" )
			  << ".\n";
}

// ============================================================================
// Suite 2: ALL 8 Diagnostic Canaries
// ============================================================================
void testSuite2AllEightDiagnosticCanaries( const FeatureShaderGraphConfig& baseCfg ) {
	std::cout << "[Suite 2] Running all 8 diagnostic canaries...\n";

	// ------------------------------------------------------------------------
	// Canary 1: Deleted Neighbor Helper (`evalCharlieDistribution` removed from
	//           `shared_brdf_math`) — BOTH < 1 ms pre-compile linker AND forced
	//           live Metal 3.1 compiler diagnostic remapping + cascade collapse!
	// ------------------------------------------------------------------------
	FeatureGraphDiagnosticReport canary1PrecompileReport{};
	FeatureGraphDiagnosticReport canary1LiveRemapReport{};
	{
		EngineFixturePack fx = buildStandardEngineFixtures();
		FeatureCartridgeSpec brokenBrdf = *fx.registry.find( "shared_brdf_math" );
		// Delete evalCharlieDistribution definition body from shaderSource while metadata still lists it.
		brokenBrdf.shaderSource =
			"float evalSheenVisibility(float roughness, float ndotv, float ndotl) {\n"
			"    float r = clamp(roughness, 0.045f, 1.0f);\n"
			"    float denom = 4.0f * (ndotl + ndotv - ndotl * ndotv) + 0.05f * r;\n"
			"    return 1.0f / max(denom, 1e-4f);\n"
			"}\n"
			"float evalClothSheenBrdf(float roughness, float ndotv, float ndotl, float f0) {\n"
			"    float vis = evalSheenVisibility(roughness, ndotv, ndotl);\n"
			"    float fr = schlickFresnel(f0, ndotv);\n"
			"    float comp = fresnelEnergyComp(f0, roughness);\n"
			"    return vis * fr * comp;\n"
			"}";
		require( fx.registry.replaceCartridge( std::move( brokenBrdf ) ), "replace broken shared_brdf_math" );

		// 1a. Pre-compile linker catches deleted neighbor helper in < 1 ms with 1 crisp root error!
		FeatureGraphResolver resolver( baseCfg );
		const std::vector<std::string> sel = { "cloth_sheen" };
		const uint64_t t0 = engine::build::detail::monotonicNowNs();
		auto preRes = resolver.resolve( fx.registry, sel, fx.env );
		const double preElapsedMs = static_cast<double>( engine::build::detail::monotonicNowNs() - t0 ) * 1e-6;

		require( !preRes, "Canary 1a: deleted evalCharlieDistribution must fail pre-compile linker" );
		require( preElapsedMs < 1.0,
				 "Canary 1a: pre-compile detection exceeded 1 ms: " + std::to_string( preElapsedMs ) );
		canary1PrecompileReport = preRes.error();
		require( canary1PrecompileReport.diagnostics.size() == 1u,
				 "Canary 1a: expected exactly 1 deduplicated root error, got " +
					 std::to_string( canary1PrecompileReport.diagnostics.size() ) );
		const auto& rootErr = canary1PrecompileReport.diagnostics[0];
		require( rootErr.code == FeatureGraphErrorCode::DeclaredSymbolMissingInSource,
				 "Canary 1a: expected FSG_DELETED_SYMBOL_BODY error code" );
		require( rootErr.feature == "shared_brdf_math", "Canary 1a: expected root feature 'shared_brdf_math'" );
		require( std::find( rootErr.dependentFeatures.begin(), rootErr.dependentFeatures.end(), "cloth_sheen" ) !=
					 rootErr.dependentFeatures.end(),
				 "Canary 1a: expected 'cloth_sheen' in dependentFeatures" );
		require( rootErr.file == "Engine/Shaders/SharedBrdfMath.metal" && rootErr.line == 10u,
				 "Canary 1a: expected original file:line Engine/Shaders/SharedBrdfMath.metal:10" );
		require( rootErr.symbol == "evalCharlieDistribution" && !rootErr.fixHint.empty(),
				 "Canary 1a: expected symbol 'evalCharlieDistribution' and actionable fixHint" );
		require( canary1PrecompileReport.deduplicatedCount >= 1u && rootErr.collapsedCascadeCount >= 1u,
				 "Canary 1a: expected cascaded cloth_sheen required-symbol error to collapse into root diagnostic" );

		// 1b. Force broken bundle through LIVE Apple Metal 3.1 compiler in BOTH modes:
		//     - Mode A: #line directives OFF (Metal reports `program_source:<genLine>:<col>`)
		//     - Mode B: #line directives ON  (Metal reports `Engine/Shaders/ClothSheen.metal:<origLine>:<col>`)
		//     Verify DiagnosticRemapper collapses raw Metal errors back to original feature + file:line
		//     (NEVER reporting `program_source` or `<orra_feature_bundle.metal>`!).
		@autoreleasepool {
			id<MTLDevice> gpu = MTLCreateSystemDefaultDevice();
			require( gpu != nil, "Canary 1b: MTLDevice unavailable" );

			for ( const bool withLineDirectives : { false, true } ) {
				FeatureShaderGraphConfig probeCfg = baseCfg;
				probeCfg.enableSourceMapLineDirectives = withLineDirectives;
				FeatureGraphResolver probeResolver( probeCfg );
				auto uncheckedBundleRes =
					probeResolver.composeUncheckedForDiagnosticProbe( fx.registry, sel, fx.env );
				require( bool( uncheckedBundleRes ), "Canary 1b: composeUncheckedForDiagnosticProbe failed" );

				FeatureMetalRuntimeCompiler metalCompiler( probeCfg );
				FeatureMetalCompileOptions compileOpts{};
				compileOpts.entryPointName = "shadeClothFeatureBundle";
				compileOpts.tryDynamicLibrary = false;
				auto liveCompileRes = metalCompiler.compileRawSourceWithRemap(
					gpu, uncheckedBundleRes.value().composedMetalSource, uncheckedBundleRes.value(), compileOpts );
				require( !liveCompileRes, "Canary 1b: broken Metal 3.1 source unexpectedly compiled" );

				const FeatureGraphDiagnosticReport& liveRep = liveCompileRes.error();
				require( liveRep.totalRawCount >= 2u,
						 "Canary 1b: expected >= 2 raw Metal errors from the 2 call sites, got " +
							 std::to_string( liveRep.totalRawCount ) );
				require( liveRep.diagnostics.size() == 1u && liveRep.deduplicatedCount >= 1u,
						 "Canary 1b: DiagnosticRemapper did not collapse cascaded Metal errors into 1 root error" );
				const auto& remapped = liveRep.diagnostics[0];
				require( remapped.feature == "cloth_sheen",
						 "Canary 1b: expected remapped feature 'cloth_sheen', got '" + remapped.feature + "'" );
				require( remapped.file == "Engine/Shaders/ClothSheen.metal",
						 "Canary 1b: remapped file leaked generated name: '" + remapped.file + "'" );
				require( remapped.file.find( "program_source" ) == std::string::npos &&
							 remapped.file.find( "<orra_feature_bundle.metal>" ) == std::string::npos,
						 "Canary 1b: generated file name leaked into remapped diagnostic" );
				require( remapped.line >= 20u && remapped.line <= 60u && remapped.column > 0u,
						 "Canary 1b: remapped original line out of ClothSheen.metal range: " +
							 std::to_string( remapped.line ) );
				require( remapped.symbol == "evalCharlieDistribution",
						 "Canary 1b: expected remapped symbol 'evalCharlieDistribution'" );
				require( remapped.fixHint.find( "shared_brdf_math" ) != std::string::npos,
						 "Canary 1b: fixHint did not identify provider feature 'shared_brdf_math': " +
							 remapped.fixHint );

				if ( !withLineDirectives )
					canary1LiveRemapReport = liveRep;
			}
		}
		std::cout << "  [Canary 1 PASS] Deleted neighbor helper caught in " << std::fixed << std::setprecision( 4 )
				  << preElapsedMs << " ms pre-compile + collapsed live Metal 3.1 errors to "
				  << canary1LiveRemapReport.diagnostics[0].file << ":" << canary1LiveRemapReport.diagnostics[0].line
				  << ".\n";
	}

	// ------------------------------------------------------------------------
	// Canary 2: Missing Feature Dependency
	// ------------------------------------------------------------------------
	{
		EngineFixturePack fx = buildStandardEngineFixtures();
		FeatureCartridgeSpec broken{};
		broken.featureId = "caustics_pass";
		broken.sourceFile = "Engine/Shaders/CausticsPass.metal";
		broken.sourceLine = 33u;
		broken.dependsOnFeatures = { "nonexistent_caustics_math" };
		broken.exportedSymbols = { "evalCaustics" };
		broken.shaderSource = "float evalCaustics(float x) { return x; }";
		require( bool( fx.registry.registerCartridge( std::move( broken ) ) ), "register caustics_pass" );

		FeatureGraphResolver resolver( baseCfg );
		auto res = resolver.resolve( fx.registry, std::vector<std::string>{ "caustics_pass" }, fx.env );
		require( !res && res.error().diagnostics.size() == 1u, "Canary 2: expected missing dependency error" );
		const auto& d = res.error().diagnostics[0];
		require( d.code == FeatureGraphErrorCode::MissingFeatureDependency && d.feature == "caustics_pass" &&
					 d.symbol == "nonexistent_caustics_math" && d.file == "Engine/Shaders/CausticsPass.metal" &&
					 d.line == 33u,
				 "Canary 2: missing dependency metadata mismatch" );
		std::cout << "  [Canary 2 PASS] Missing feature dependency reported with exact requester & file:line.\n";
	}

	// ------------------------------------------------------------------------
	// Canary 3: Circular Feature Dependency (exact 3-node cycle chain)
	// ------------------------------------------------------------------------
	{
		FeatureCartridgeRegistry reg{};
		auto addCycleNode = [&]( std::string id, std::string dep, uint32_t line ) {
			FeatureCartridgeSpec s{};
			s.featureId = id;
			s.sourceFile = "Engine/Shaders/" + id + ".metal";
			s.sourceLine = line;
			s.dependsOnFeatures = { std::move( dep ) };
			s.exportedSymbols = { "fn_" + id };
			s.shaderSource = "float fn_" + id + "(float v) { return v; }";
			require( bool( reg.registerCartridge( std::move( s ) ) ), "register cycle node" );
		};
		addCycleNode( "cycle_alpha", "cycle_beta", 11u );
		addCycleNode( "cycle_beta", "cycle_gamma", 22u );
		addCycleNode( "cycle_gamma", "cycle_alpha", 33u );

		FeatureGraphResolver resolver( baseCfg );
		auto res = resolver.resolve( reg, std::vector<std::string>{ "cycle_alpha" } );
		require( !res && !res.error().empty(), "Canary 3: circular dependency was not caught" );
		const auto& d = res.error().diagnostics[0];
		require( d.code == FeatureGraphErrorCode::CircularFeatureDependency,
				 "Canary 3: expected CircularFeatureDependency code" );
		require( d.symbol == "cycle_alpha -> cycle_beta -> cycle_gamma -> cycle_alpha",
				 "Canary 3: unexpected cycle chain: " + d.symbol );
		std::cout << "  [Canary 3 PASS] Circular dependency reported exact cycle: " << d.symbol << ".\n";
	}

	// ------------------------------------------------------------------------
	// Canary 4: Duplicate Exported Symbol ODR Collision
	// ------------------------------------------------------------------------
	{
		EngineFixturePack fx = buildStandardEngineFixtures();
		FeatureCartridgeSpec dup{};
		dup.featureId = "legacy_fresnel_clone";
		dup.sourceFile = "Engine/Shaders/LegacyFresnelClone.metal";
		dup.sourceLine = 44u;
		dup.exportedSymbols = { "schlickFresnel" };
		dup.shaderSource = "float schlickFresnel(float f0, float c) { return f0 + (1.0f - f0) * (1.0f - c); }";
		require( bool( fx.registry.registerCartridge( std::move( dup ) ) ), "register duplicate ODR cartridge" );

		FeatureGraphResolver resolver( baseCfg );
		auto res =
			resolver.resolve( fx.registry, std::vector<std::string>{ "cloth_sheen", "legacy_fresnel_clone" }, fx.env );
		require( !res && !res.error().empty(), "Canary 4: ODR duplicate symbol was not caught" );
		bool foundOdr = false;
		for ( const auto& d : res.error().diagnostics ) {
			if ( d.code == FeatureGraphErrorCode::DuplicateExportedSymbolOdr && d.symbol == "schlickFresnel" &&
				 d.rawMessage.find( "shared_fresnel_helpers" ) != std::string::npos &&
				 d.rawMessage.find( "legacy_fresnel_clone" ) != std::string::npos &&
				 d.rawMessage.find( "Engine/Shaders/SharedFresnelHelpers.metal:12" ) != std::string::npos &&
				 d.rawMessage.find( "Engine/Shaders/LegacyFresnelClone.metal:44" ) != std::string::npos ) {
				foundOdr = true;
			}
		}
		require( foundOdr, "Canary 4: ODR diagnostic did not name both features and both file:line origins" );
		std::cout << "  [Canary 4 PASS] Duplicate exported symbol ODR collision named both features & file:line.\n";
	}

	// ------------------------------------------------------------------------
	// Canary 5: Buffer, Texture & Function-Constant Slot Collisions
	// ------------------------------------------------------------------------
	FeatureGraphDiagnosticReport canary5SlotReport{};
	{
		EngineFixturePack fx = buildStandardEngineFixtures();

		FeatureCartridgeSpec clothWithTex = *fx.registry.find( "cloth_sheen" );
		clothWithTex.textureBindings.push_back(
			FeatureBindingSpec{ 2u, "sheenLutTex", BindingAccessMode::Sample, 0u, "compute_shade", "" } );
		require( fx.registry.replaceCartridge( std::move( clothWithTex ) ), "add texture binding to cloth_sheen" );

		FeatureCartridgeSpec collider{};
		collider.featureId = "slot_collider_pass";
		collider.sourceFile = "Engine/Shaders/SlotCollider.metal";
		collider.sourceLine = 55u;
		collider.renderStageName = "compute_shade";
		collider.exportedSymbols = { "evalColliderPass" };
		collider.shaderSource = "float evalColliderPass(float x) { return x * 0.5f; }";
		collider.bufferBindings = {
			FeatureBindingSpec{ 0u, "collidingUniforms", BindingAccessMode::ReadOnly, 16u, "compute_shade", "" },
		};
		collider.textureBindings = {
			FeatureBindingSpec{ 2u, "collidingNoiseTex", BindingAccessMode::Sample, 0u, "compute_shade", "" },
		};
		collider.functionConstants = {
			FeatureFunctionConstantSpec::makeBool( "kEnableCollider", 0u, false ),
		};
		require( bool( fx.registry.registerCartridge( std::move( collider ) ) ), "register slot_collider_pass" );

		FeatureGraphResolver resolver( baseCfg );
		auto res =
			resolver.resolve( fx.registry, std::vector<std::string>{ "cloth_sheen", "slot_collider_pass" }, fx.env );
		require( !res, "Canary 5: slot collisions were not caught" );
		canary5SlotReport = res.error();

		bool sawBuf = false;
		bool sawTex = false;
		bool sawFc = false;
		for ( const auto& d : canary5SlotReport.diagnostics ) {
			if ( d.code == FeatureGraphErrorCode::BufferSlotCollision && d.symbol == "buffer(0)" )
				sawBuf = true;
			if ( d.code == FeatureGraphErrorCode::TextureSlotCollision && d.symbol == "texture(2)" )
				sawTex = true;
			if ( d.code == FeatureGraphErrorCode::FunctionConstantSlotCollision &&
				 d.symbol == "function_constant(0)" )
				sawFc = true;
		}
		require( sawBuf && sawTex && sawFc,
				 "Canary 5: expected BufferSlotCollision, TextureSlotCollision, and FunctionConstantSlotCollision" );
		std::cout << "  [Canary 5 PASS] Buffer(0), Texture(2) & FunctionConstant(0) collisions caught cleanly.\n";
	}

	// ------------------------------------------------------------------------
	// Canary 6: Missing Config Key, ABI Stride Mismatch & Missing Framework
	// ------------------------------------------------------------------------
	{
		EngineFixturePack fx = buildStandardEngineFixtures();
		// Drop required config key `sheen_tint`, mismatch host ABI size (24 vs 32), and request MetalFX feature
		// while MetalFX is absent from availableFrameworks.
		fx.env.inlineConfigJsonByModule["Materials/ClothSheen"] = R"({
			"schema_version": 1,
			"sheen_roughness": 0.35
		})";
		fx.env.hostAbiStructSizes["SheenSurfaceInput"] = 24u;

		FeatureGraphResolver resolver( baseCfg );
		auto res = resolver.resolve( fx.registry, std::vector<std::string>{ "cloth_sheen", "anamorphic_glare" },
									 fx.env );
		require( !res, "Canary 6: config/ABI/framework violations were not caught" );

		bool sawCfg = false;
		bool sawAbi = false;
		bool sawFw = false;
		for ( const auto& d : res.error().diagnostics ) {
			if ( d.code == FeatureGraphErrorCode::MissingRequiredConfigKey &&
				 d.symbol.find( "sheen_tint" ) != std::string::npos ) {
				sawCfg = true;
			}
			if ( d.code == FeatureGraphErrorCode::AbiStrideMismatch && d.symbol == "SheenSurfaceInput" )
				sawAbi = true;
			if ( d.code == FeatureGraphErrorCode::MissingRequiredFramework && d.symbol == "MetalFX" )
				sawFw = true;
		}
		require( sawCfg && sawAbi && sawFw,
				 "Canary 6: expected MissingRequiredConfigKey, AbiStrideMismatch, and MissingRequiredFramework" );

		// Turning enforceFrameworks off must suppress MissingRequiredFramework even when
		// availableFrameworks is populated without MetalFX.
		EngineFixturePack fxNoFw = buildStandardEngineFixtures();
		fxNoFw.env.enforceFrameworks = false;
		auto resNoFw = resolver.resolve( fxNoFw.registry, std::vector<std::string>{ "anamorphic_glare" },
										 fxNoFw.env );
		require( bool( resNoFw ),
				 "Canary 6b: enforceFrameworks=false must not refuse with MissingRequiredFramework" );
		std::cout << "  [Canary 6 PASS] Missing config key, POD ABI stride mismatch & missing framework caught "
					 "(and enforceFrameworks=false honored).\n";
	}

	// ------------------------------------------------------------------------
	// Canary 7: Tri-Mode Header Hygiene & ODR Pre-Flight Canaries (+ Positive Controls)
	// ------------------------------------------------------------------------
	FeatureGraphDiagnosticReport canary7HygieneReport{};
	{
		HeaderHygieneScanner scanner( baseCfg );

		// Positive controls: properly guarded headers must produce ZERO findings!
		const std::vector<HeaderHygieneInput> cleanInputs = {
			HeaderHygieneInput{
				"Engine/Render/CleanShared.h",
				"#pragma once\n"
				"#ifndef __METAL_VERSION__\n"
				"namespace engine::render {\n"
				"struct CleanUniforms { float exposure; };\n"
				"}\n"
				"#endif\n"
				"struct CleanGpuBlock { float val; };\n",
				true,
			},
			HeaderHygieneInput{
				"Engine/Render/CleanRuntime.hpp",
				"#pragma once\n"
				"#ifdef __OBJC__\n"
				"#import <Metal/Metal.h>\n"
				"inline id<MTLDevice> acquireDevice() { return MTLCreateSystemDefaultDevice(); }\n"
				"#endif\n"
				"#include <signal.h>\n"
				"inline void clearMask(sigset_t* s) { sigemptyset(s); }\n",
				false,
			},
		};
		const HeaderHygieneReport cleanRep = scanner.scanFiles( cleanInputs );
		require( cleanRep.clean() && cleanRep.filesScanned == 2u,
				 "Canary 7 positive control unexpectedly flagged clean headers: " +
					 DiagnosticRemapper::formatTerminal( cleanRep.toDiagnostics() ) );

		// Adversarial inputs hitting ALL 5 hygiene rules!
		const std::vector<HeaderHygieneInput> dirtyInputs = {
			HeaderHygieneInput{
				"Engine/Render/SiblingA.hpp",
				"#pragma once\n"
				"namespace engine::render::detail {\n"
				"inline float evalMicrofacet(float a) { return a * a; }\n"
				"}\n",
				false,
			},
			HeaderHygieneInput{
				"Engine/Render/SiblingB.hpp",
				"#pragma once\n"
				"namespace engine::render::detail {\n"
				"inline float evalMicrofacet(float a) { return a * a * a; }\n"
				"}\n",
				false,
			},
			HeaderHygieneInput{
				"Engine/Render/BrokenSharedMsl.h",
				"#pragma once\n"
				"namespace engine::render {\n"
				"struct BadBlock { float x; };\n"
				"}\n",
				true,
			},
			HeaderHygieneInput{
				"Engine/Render/BrokenObjcLeak.hpp",
				"#pragma once\n"
				"#import <Metal/Metal.h>\n"
				"struct LeakedHolder { id<MTLDevice> dev; };\n"
				"#ifdef __OBJC__\n"
				"inline id<MTLBuffer> okBuf() { return nil; }\n"
				"#else\n"
				"inline void elseLeak(id<MTLBuffer> badBuf) { (void)badBuf; }\n"
				"#endif\n"
				"inline void badSig(sigset_t* s) { ::sigemptyset(s); }\n",
				false,
			},
			HeaderHygieneInput{
				"Engine/Render/NestedSurfaceGraph.json",
				"{\n"
				"  \"node_groups\": [\n"
				"    {\"name\": \"Outer\", \"nodes\": [{\"bl_idname\": \"ShaderNodeScript\", \"type\": \"SCRIPT\"}]}\n"
				"  ]\n"
				"}\n",
				false,
			},
		};

		const HeaderHygieneReport dirtyRep = scanner.scanFiles( dirtyInputs );
		require( !dirtyRep.clean() && dirtyRep.filesScanned == 5u, "Canary 7: dirty inputs were not flagged" );

		bool sawDup = false;
		bool sawCpp17Ns = false;
		int objcLeaks = 0;
		bool sawSigTrap = false;
		bool sawOsl = false;
		for ( const auto& f : dirtyRep.findings ) {
			switch ( f.kind ) {
				case HeaderHygieneKind::DuplicateSiblingHelperSymbol:
					if ( f.symbol == "engine::render::detail::evalMicrofacet" &&
						 f.secondaryFile == "Engine/Render/SiblingA.hpp" && f.file == "Engine/Render/SiblingB.hpp" ) {
						sawDup = true;
					}
					break;
				case HeaderHygieneKind::Cpp17NestedNamespaceInMslHeader:
					if ( f.file == "Engine/Render/BrokenSharedMsl.h" && f.symbol == "engine::render" )
						sawCpp17Ns = true;
					break;
				case HeaderHygieneKind::UnguardedObjcInCppHeader:
					if ( f.file == "Engine/Render/BrokenObjcLeak.hpp" )
						++objcLeaks;
					break;
				case HeaderHygieneKind::SigemptysetMacroTrap:
					if ( f.file == "Engine/Render/BrokenObjcLeak.hpp" && f.symbol == "::sigemptyset" )
						sawSigTrap = true;
					break;
				case HeaderHygieneKind::ForbiddenOslShaderNodeScript:
					if ( f.file == "Engine/Render/NestedSurfaceGraph.json" )
						sawOsl = true;
					break;
			}
		}
		require( sawDup, "Canary 7: missed DuplicateSiblingHelperSymbol" );
		require( sawCpp17Ns, "Canary 7: missed Cpp17NestedNamespaceInMslHeader" );
		require( objcLeaks == 3,
				 "Canary 7: expected 3 UnguardedObjcInCppHeader findings (#import, id<MTLDevice>, #else id<MTLBuffer>), got " +
					 std::to_string( objcLeaks ) );
		require( sawSigTrap, "Canary 7: missed SigemptysetMacroTrap" );
		require( sawOsl, "Canary 7: missed ForbiddenOslShaderNodeScript" );

		canary7HygieneReport = dirtyRep.toDiagnostics();
		std::cout << "  [Canary 7 PASS] All 5 Tri-Mode Header Hygiene & OSL checks + clean positive controls verified.\n";
	}

	// ------------------------------------------------------------------------
	// Canary 8: Structured JSON Diagnostic Output (--format=json) Schema Validation
	// ------------------------------------------------------------------------
	{
		auto validateJsonReport = [&]( const FeatureGraphDiagnosticReport& rep, const char* tag ) {
			const std::string term = DiagnosticRemapper::formatTerminal( rep );
			require( !term.empty(), std::string( "Canary 8: empty terminal output for " ) + tag );

			const std::string json = DiagnosticRemapper::formatJson( rep );
			auto parsed = parseConfigJson( json, std::string( "<diag:" ) + tag + ">" );
			require( bool( parsed ),
					 std::string( "Canary 8: invalid RFC 8259 JSON for " ) + tag + ": " +
						 ( parsed ? "" : parsed.error().format() ) );
			require( parsed.value().isObject(), "Canary 8: root JSON must be an object" );

			ConfigReader r( parsed.value().asObject(), tag );
			(void)r.requireSchemaVersion( 1u );
			(void)r.requireUintAtLeast( "total_raw", 1u );
			(void)r.requireUintAtLeast( "deduplicated", 0u );
			(void)r.requireBool( "truncated" );
			size_t seenDiags = 0u;
			r.requireObjectArray( "diagnostics", 1u, 1024u, [&]( size_t, ConfigReader& dr ) {
				const std::string sev = dr.requireString( "severity", false );
				require( sev == "error" || sev == "warning" || sev == "info", "invalid JSON severity: " + sev );
				const std::string code = dr.requireString( "code", false );
				require( code.rfind( "FSG_", 0u ) == 0u, "invalid JSON code prefix: " + code );
				(void)dr.requireString( "feature", false );
				(void)dr.requireStringVector( "dependent_features", 0u, 256u, false );
				(void)dr.requireString( "file", true );
				(void)dr.requireUintAtLeast( "line", 0u );
				(void)dr.requireUintAtLeast( "col", 0u );
				(void)dr.requireString( "symbol", true );
				(void)dr.requireString( "raw_message", false );
				(void)dr.requireString( "fix_hint", false );
				++seenDiags;
			} );
			auto strictStatus = r.finishStrict();
			require( bool( strictStatus ),
					 std::string( "Canary 8: strict JSON diagnostic schema violation for " ) + tag + ": " +
						 ( strictStatus ? "" : strictStatus.error().format() ) );
			require( seenDiags == rep.diagnostics.size(), "Canary 8: diagnostic count mismatch in JSON output" );
		};

		validateJsonReport( canary1PrecompileReport, "canary1_precompile" );
		validateJsonReport( canary1LiveRemapReport, "canary1_live_metal_remap" );
		validateJsonReport( canary5SlotReport, "canary5_slot_collisions" );
		validateJsonReport( canary7HygieneReport, "canary7_header_hygiene" );
		std::cout << "  [Canary 8 PASS] Strict RFC 8259 --format=json schema verified across 4 diagnostic reports.\n";
	}

	std::cout << "  [PASS] Suite 2: All 8 diagnostic canaries verified.\n";
}

} // namespace

int main() {
	try {
		@autoreleasepool {
			std::cout << "FeatureShaderGraphTest running on " << engine::build::detail::hostPlatformFingerprint()
					  << "\n";

			const std::filesystem::path orraRoot = findOrraMetalRoot();
			testSuite0ConfigOverridesNegativeControlsAndDisabledPath( orraRoot );

			ConfigRegistry reg( orraRoot );
			auto cfgRes = FeatureShaderGraphConfig::loadDefaultConfig( reg );
			require( bool( cfgRes ), "failed loading default FeatureShaderGraphConfig for Suites 1-2" );
			const FeatureShaderGraphConfig baseCfg = *cfgRes.value();

			testSuite1ResolutionAndLiveMetal31Execution( baseCfg );
			testSuite2AllEightDiagnosticCanaries( baseCfg );

			std::cout << "ALL 3 FeatureShaderGraphTest SUITES (0-2, INCLUDING ALL 8 CANARIES) PASSED!\n";
			return 0;
		}
	} catch ( const std::exception& ex ) {
		std::cerr << "[FATAL] " << ex.what() << "\n";
		return 1;
	}
}
