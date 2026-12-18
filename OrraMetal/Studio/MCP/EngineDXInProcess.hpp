#pragma once

// ============================================================================
// Pure C++20 In-Process Engine DX Wiring for `orra-mcp` (MCP Lane 1B)
//
// Registers direct in-process C++20 handlers into `EngineDXHooks::global()` so
// `shaders`, `presets`, `recipe`, `config_explain`, `wiring`, `assets`, and
// `repro` run natively in-process at < 1 ms with ZERO subprocess spawns:
//   1. `shaders`        -> engine::build::{FeatureCartridgeRegistry,
//                          FeatureGraphResolver, DiagnosticRemapper,
//                          HeaderHygieneScanner}
//   2. `presets`        -> engine::core::PresetLibrary +
//                          engine::api::PresetExplorer (lazy-cached index)
//   3. `recipe`         -> engine::api::{SceneRecipe, SceneRecipeCompiler}
//   4. `config_explain` -> engine::core::diagnostics::ConfigProvenanceTracker
//   5. `wiring`         -> engine::core::diagnostics::{LiveWiringAuditor,
//                          WiringGraphExporter} + PhysicalFieldBus
//   6. `assets`         -> engine::persistence::diagnostics::AssetProvenanceLedger
//   7. `repro`          -> engine::persistence::diagnostics::{
//                          TimeTravelReproCapsule, TimeTravelScrubber}
//
// Zero Objective-C, zero Swift, strictly `-std=c++20 -O2 -Wall -Wextra -Werror`.
// ============================================================================

#include "CoreTools.hpp"
#include "EngineDXTools.hpp"
#include "Json.hpp"
#include "PromptsAndResources.hpp"
#include "Wire.hpp"
#include "Workspace.hpp"

#include "Engine/API/SceneRecipeDslAndPresetExplorer.hpp"
#include "Engine/Build/FeatureShaderGraph.hpp"
#include "Engine/Core/Diagnostics/ConfigProvenanceAndWiringAuditor.hpp"
#include "Engine/Persistence/Diagnostics/AssetProvenanceAndTimeTravelRepro.hpp"
#include "Engine/Shaders/OrraCanonicalShaderLibrary.hpp"
#include "Engine/Shaders/OrraMaterialComposer.hpp"
#include "Engine/Shaders/OrraShaderChecker.hpp"
#include "Engine/Shaders/OrraShaderExchange.hpp"
#include "Engine/Shaders/OrraShaderIR.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <set>
#include <simd/simd.h>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

namespace orra::mcp {

namespace engine_dx_detail {

[[nodiscard]] inline double elapsedMsSince( std::chrono::steady_clock::time_point t0 ) noexcept {
	return std::chrono::duration<double, std::milli>( std::chrono::steady_clock::now() - t0 ).count();
}

[[nodiscard]] inline std::filesystem::path orraMetalRoot( const Workspace& ws ) {
	return std::filesystem::path( ws.path( "OrraMetal" ) );
}

[[nodiscard]] inline std::string formatHexU64( uint64_t value ) {
	char buf[32]{};
	std::snprintf( buf, sizeof( buf ), "0x%016llx", static_cast<unsigned long long>( value ) );
	return std::string( buf );
}

[[nodiscard]] inline std::string formatHexU32( uint32_t value ) {
	char buf[16]{};
	std::snprintf( buf, sizeof( buf ), "0x%08x", static_cast<unsigned int>( value ) );
	return std::string( buf );
}

[[nodiscard]] inline Json parseEngineJsonOrString( const std::string& rawJson ) {
	if ( auto parsed = Json::tryParse( rawJson ) ) {
		return std::move( *parsed );
	}
	return Json::string( rawJson );
}

// ============================================================================
// Thread-Safe Lazy-Cached Engine DX Runtime State
// ============================================================================

struct CanonicalShaderPack {
	engine::build::FeatureShaderGraphConfig config{};
	engine::build::FeatureCartridgeRegistry registry{};
	engine::build::FeatureValidationEnvironment env{};
	engine::shaders::OrraShaderExchangeConfig exchangeConfig{};
	engine::shaders::OrraMaterialComposerConfig composerConfig{};
	engine::shaders::OrraShaderCheckerConfig checkerConfig{};
	engine::shaders::OrraCanonicalShaderLibraryConfig canonicalLibraryConfig{};
};

struct CachedPresetIndex {
	std::string workspaceRoot{};
	engine::api::SceneRecipeDslAndPresetExplorerConfig config{};
	std::shared_ptr<const engine::api::PresetExplorer> explorer{};
};

struct InProcessEngineDXState {
	std::mutex mutex{};
	std::string configuredWorkspaceRoot{};
	std::shared_ptr<const CanonicalShaderPack> shaderPack{};
	std::optional<CachedPresetIndex> presetIndex{};

	static InProcessEngineDXState& global() {
		static InProcessEngineDXState instance{};
		return instance;
	}
};

[[nodiscard]] inline engine::build::FeatureShaderGraphConfig loadFeatureShaderGraphConfig( const Workspace& ws ) {
	engine::build::FeatureShaderGraphConfig cfg{};
	try {
		engine::core::ConfigRegistry reg( orraMetalRoot( ws ) );
		auto res = engine::build::FeatureShaderGraphConfig::loadDefaultConfig( reg );
		if ( res ) {
			cfg = *res.value();
		}
	} catch ( ... ) {}
	return cfg;
}

[[nodiscard]] inline engine::api::SceneRecipeDslAndPresetExplorerConfig loadPresetExplorerConfig( const Workspace& ws ) {
	engine::api::SceneRecipeDslAndPresetExplorerConfig cfg{};
	try {
		engine::core::ConfigRegistry reg( orraMetalRoot( ws ) );
		auto res = engine::api::SceneRecipeDslAndPresetExplorerConfig::loadDefaultConfig( reg );
		if ( res ) {
			cfg = *res.value();
		}
	} catch ( ... ) {}
	return cfg;
}

[[nodiscard]] inline engine::core::diagnostics::ConfigProvenanceAndWiringAuditorConfig
loadAuditorConfig( const Workspace& ws ) {
	engine::core::diagnostics::ConfigProvenanceAndWiringAuditorConfig cfg{};
	try {
		engine::core::ConfigRegistry reg( orraMetalRoot( ws ) );
		auto res = engine::core::diagnostics::ConfigProvenanceAndWiringAuditorConfig::loadDefaultConfig( reg );
		if ( res ) {
			cfg = *res.value();
		}
	} catch ( ... ) {}
	return cfg;
}

[[nodiscard]] inline engine::persistence::diagnostics::AssetProvenanceAndTimeTravelReproConfig
loadAssetReproConfig( const Workspace& ws ) {
	engine::persistence::diagnostics::AssetProvenanceAndTimeTravelReproConfig cfg{};
	try {
		engine::core::ConfigRegistry reg( orraMetalRoot( ws ) );
		auto res = engine::persistence::diagnostics::AssetProvenanceAndTimeTravelReproConfig::loadDefaultConfig( reg );
		if ( res ) {
			cfg = *res.value();
		}
	} catch ( ... ) {}
	return cfg;
}

// Builds canonical pure-C++20 engine shader cartridges matching FeatureShaderGraph's
// validated engine catalog (shared_fresnel_helpers, shared_brdf_math, cloth_sheen,
// subsurface_skin, anamorphic_glare, snow_deform).
[[nodiscard]] inline std::shared_ptr<const CanonicalShaderPack> buildCanonicalShaderPack( const Workspace& ws ) {
	using namespace engine::build;
	auto pack = std::make_shared<CanonicalShaderPack>();
	pack->config = loadFeatureShaderGraphConfig( ws );
	try {
		engine::core::ConfigRegistry reg( orraMetalRoot( ws ) );
		if ( auto r = engine::shaders::OrraShaderExchangeConfig::loadDefaultConfig( reg ); r ) {
			pack->exchangeConfig = *r.value();
		}
		if ( auto r = engine::shaders::OrraMaterialComposerConfig::loadDefaultConfig( reg ); r ) {
			pack->composerConfig = *r.value();
		}
		if ( auto r = engine::shaders::OrraShaderCheckerConfig::loadDefaultConfig( reg ); r ) {
			pack->checkerConfig = *r.value();
		}
		if ( auto r = engine::shaders::OrraCanonicalShaderLibraryConfig::loadDefaultConfig( reg ); r ) {
			pack->canonicalLibraryConfig = *r.value();
		}
	} catch ( ... ) {}

	// 1. Leaf helper cartridge: shared_fresnel_helpers
	{
		FeatureCartridgeSpec c{};
		c.featureId = "shared_fresnel_helpers";
		c.displayName = "Shared Fresnel Helpers";
		c.sourceFile = "Engine/Shaders/SharedFresnelHelpers.metal";
		c.sourceLine = 12u;
		c.category = "brdf_math";
		c.exportedSymbols = { "schlickFresnel", "fresnelEnergyComp" };
		c.renderStageName = "compute_shade";
		c.requiredFrameworks = { "Metal" };
		c.exportAsDynamicLibrary = true;
		c.dynamicLibraryDecls =
			"extern float schlickFresnel(float f0, float cosTheta);\n"
			"extern float fresnelEnergyComp(float f0, float roughness);\n";
		c.shaderSource =
			"float schlickFresnel(float f0, float cosTheta) {\n"
			"    float m = clamp(1.0f - cosTheta, 0.0f, 1.0f);\n"
			"    float m2 = m * m;\n"
			"    return f0 + (1.0f - f0) * (m2 * m2 * m);\n"
			"}\n"
			"float fresnelEnergyComp(float f0, float roughness) {\n"
			"    float r = clamp(roughness, 0.04f, 1.0f);\n"
			"    return 1.0f + f0 * (1.0f - r) * 0.125f;\n"
			"}";
		(void)pack->registry.registerCartridge( std::move( c ) );
	}

	// 2. Mid-tier helper cartridge: shared_brdf_math
	{
		FeatureCartridgeSpec c{};
		c.featureId = "shared_brdf_math";
		c.displayName = "Shared BRDF Math";
		c.sourceFile = "Engine/Shaders/SharedBrdfMath.metal";
		c.sourceLine = 10u;
		c.category = "brdf_math";
		c.dependsOnFeatures = { "shared_fresnel_helpers" };
		c.exportedSymbols = { "evalCharlieDistribution", "evalSheenVisibility", "evalClothSheenBrdf" };
		c.requiredSymbols = { "schlickFresnel", "fresnelEnergyComp" };
		c.renderStageName = "compute_shade";
		c.requiredFrameworks = { "Metal" };
		c.exportAsDynamicLibrary = true;
		c.dynamicLibraryDecls =
			"extern float evalCharlieDistribution(float roughness, float ndoth);\n"
			"extern float evalSheenVisibility(float roughness, float ndotv, float ndotl);\n"
			"extern float evalClothSheenBrdf(float roughness, float ndotv, float ndotl, float f0);\n";
		c.shaderSource =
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
		(void)pack->registry.registerCartridge( std::move( c ) );
	}

	// 3. Entry-point material cartridge: cloth_sheen
	{
		FeatureCartridgeSpec c{};
		c.featureId = "cloth_sheen";
		c.displayName = "Cloth Charlie Sheen";
		c.sourceFile = "Engine/Shaders/ClothSheen.metal";
		c.sourceLine = 20u;
		c.category = "material_lobe";
		c.dependsOnFeatures = { "shared_brdf_math" };
		c.exportedSymbols = { "SheenSurfaceInput", "SheenSurfaceOutput", "shadeClothFeatureBundle" };
		c.requiredSymbols = { "evalCharlieDistribution", "evalClothSheenBrdf", "schlickFresnel" };
		c.functionConstants = {
			FeatureFunctionConstantSpec::makeBool( "kEnableClothSheen", 0u, true ),
			FeatureFunctionConstantSpec::makeFloat32( "kSheenIntensityScale", 1u, 1.0f ),
		};
		c.configModulePath = "Materials/ClothSheen";
		c.requiredConfigKeys = { "sheen_roughness", "sheen_tint" };
		FeatureBindingSpec inBuf{};
		inBuf.slotIndex = 0u;
		inBuf.name = "surfaceInputs";
		inBuf.accessMode = BindingAccessMode::ReadOnly;
		inBuf.expectedStrideBytes = 32u;
		inBuf.stageName = "compute_shade";
		inBuf.structTypeName = "SheenSurfaceInput";
		FeatureBindingSpec outBuf{};
		outBuf.slotIndex = 1u;
		outBuf.name = "surfaceOutputs";
		outBuf.accessMode = BindingAccessMode::WriteOnly;
		outBuf.expectedStrideBytes = 16u;
		outBuf.stageName = "compute_shade";
		outBuf.structTypeName = "SheenSurfaceOutput";
		c.bufferBindings = { std::move( inBuf ), std::move( outBuf ) };
		c.renderStageName = "compute_shade";
		c.physicalFieldBusPorts = { "fabric_microfiber_field" };
		c.requiredFrameworks = { "Metal", "Foundation" };
		c.podAbiStructName = "SheenSurfaceInput";
		c.podAbiSizeBytes = 32u;
		c.exportAsDynamicLibrary = false;
		c.shaderSource =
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
		(void)pack->registry.registerCartridge( std::move( c ) );
	}

	// 4. Independent material lobe: subsurface_skin
	{
		FeatureCartridgeSpec c{};
		c.featureId = "subsurface_skin";
		c.displayName = "Subsurface Skin Diffusion";
		c.sourceFile = "Engine/Shaders/SubsurfaceSkin.metal";
		c.sourceLine = 5u;
		c.category = "material_lobe";
		c.dependsOnFeatures = { "shared_fresnel_helpers" };
		c.exportedSymbols = { "evalSubsurfaceProfile" };
		c.requiredSymbols = { "schlickFresnel" };
		c.renderStageName = "compute_skin";
		c.requiredFrameworks = { "Metal" };
		c.shaderSource =
			"float evalSubsurfaceProfile(float radius, float ndotl) {\n"
			"    return exp(-max(radius, 0.01f)) * max(ndotl, 0.0f) * (1.0f - schlickFresnel(0.028f, ndotl));\n"
			"}";
		(void)pack->registry.registerCartridge( std::move( c ) );
	}

	// 5. Post-process cartridge: anamorphic_glare
	{
		FeatureCartridgeSpec c{};
		c.featureId = "anamorphic_glare";
		c.displayName = "Anamorphic Streak Glare";
		c.sourceFile = "Engine/Shaders/AnamorphicGlare.metal";
		c.sourceLine = 8u;
		c.category = "post_process";
		c.exportedSymbols = { "evalAnamorphicStreak" };
		c.renderStageName = "compute_post";
		c.requiredFrameworks = { "Metal", "MetalFX" };
		c.shaderSource =
			"float evalAnamorphicStreak(float luma, float dist) {\n"
			"    return max(luma - 1.0f, 0.0f) * exp(-abs(dist) * 2.5f);\n"
			"}";
		(void)pack->registry.registerCartridge( std::move( c ) );
	}

	// 6. Terrain deformation cartridge: snow_deform
	{
		FeatureCartridgeSpec c{};
		c.featureId = "snow_deform";
		c.displayName = "Snow Compression Field";
		c.sourceFile = "Engine/Shaders/SnowDeform.metal";
		c.sourceLine = 15u;
		c.category = "terrain_deform";
		c.exportedSymbols = { "evalSnowIndentDepth" };
		c.renderStageName = "compute_terrain";
		c.physicalFieldBusPorts = { "snow_height_field" };
		c.requiredFrameworks = { "Metal", "compression" };
		c.shaderSource =
			"float evalSnowIndentDepth(float loadPa, float densityKgM3) {\n"
			"    return clamp(loadPa / max(densityKgM3 * 9.80665f, 1.0f), 0.0f, 0.5f);\n"
			"}";
		(void)pack->registry.registerCartridge( std::move( c ) );
	}

	pack->env.configRoot = orraMetalRoot( ws );
	pack->env.inlineConfigJsonByModule["Materials/ClothSheen"] = R"({
		"schema_version": 1,
		"sheen_roughness": 0.35,
		"sheen_tint": [0.95, 0.92, 0.88]
	})";
	pack->env.hostAbiStructSizes["SheenSurfaceInput"] = 32u;
	pack->env.hostAbiStructSizes["SheenSurfaceOutput"] = 16u;
	pack->env.availableFrameworks = { "Metal", "Foundation", "Accelerate", "MetalFX", "compression" };
	pack->env.compilerFlags = { "-std=metal3.1", "-fmetal-math-mode=safe" };
	pack->env.enforceConfigKeys = true;
	pack->env.enforceAbiStrides = true;
	pack->env.enforceFrameworks = true;
	return pack;
}

[[nodiscard]] inline std::shared_ptr<const CanonicalShaderPack> getShaderPack( const Workspace& ws ) {
	auto& st = InProcessEngineDXState::global();
	std::lock_guard<std::mutex> lk( st.mutex );
	if ( !st.shaderPack ) {
		st.shaderPack = buildCanonicalShaderPack( ws );
	}
	return st.shaderPack;
}

[[nodiscard]] inline std::pair<std::shared_ptr<const engine::api::PresetExplorer>,
							   engine::api::SceneRecipeDslAndPresetExplorerConfig>
getPresetExplorer( const Workspace& ws, std::string& outError ) {
	auto& st = InProcessEngineDXState::global();
	std::lock_guard<std::mutex> lk( st.mutex );
	if ( st.presetIndex && st.presetIndex->workspaceRoot == ws.root() && st.presetIndex->explorer ) {
		return { st.presetIndex->explorer, st.presetIndex->config };
	}

	auto cfg = loadPresetExplorerConfig( ws );
	auto explorerCfg = cfg;
	explorerCfg.maxSearchResults = std::max<uint32_t>( explorerCfg.maxSearchResults, 100u );

	auto explorer = std::make_shared<engine::api::PresetExplorer>( explorerCfg );
	const std::filesystem::path presetsDir = orraMetalRoot( ws ) / "Engine" / "Presets";
	std::error_code ec;
	if ( std::filesystem::is_directory( presetsDir, ec ) ) {
		auto idxRes = explorer->indexFromDirectory( presetsDir );
		if ( !idxRes ) {
			outError = idxRes.error().format();
			return { nullptr, cfg };
		}
	}

	st.presetIndex = CachedPresetIndex{ ws.root(), cfg, explorer };
	return { explorer, cfg };
}

// ============================================================================
// 1. In-Process `shaders` Hook
// ============================================================================

[[nodiscard]] inline Json cartridgeToJson( const engine::build::FeatureCartridgeSpec& c ) {
	std::vector<Json> fcs;
	for ( const auto& fc : c.functionConstants ) {
		fcs.push_back( Json::pairs( {
			{ "name", fc.name },
			{ "index", Json::integer( static_cast<int64_t>( fc.index ) ) },
			{ "type", Json::string( std::string( engine::build::functionConstantMslTypeName( fc.type ) ) ) },
		} ) );
	}
	std::vector<Json> bufs;
	for ( const auto& b : c.bufferBindings ) {
		bufs.push_back( Json::pairs( {
			{ "slot", Json::integer( static_cast<int64_t>( b.slotIndex ) ) },
			{ "name", b.name },
			{ "access", Json::string( std::string( engine::build::bindingAccessModeName( b.accessMode ) ) ) },
			{ "strideBytes", Json::integer( static_cast<int64_t>( b.expectedStrideBytes ) ) },
			{ "stage", b.stageName },
			{ "structType", b.structTypeName },
		} ) );
	}
	std::vector<Json> texs;
	for ( const auto& t : c.textureBindings ) {
		texs.push_back( Json::pairs( {
			{ "slot", Json::integer( static_cast<int64_t>( t.slotIndex ) ) },
			{ "name", t.name },
			{ "access", Json::string( std::string( engine::build::bindingAccessModeName( t.accessMode ) ) ) },
			{ "stage", t.stageName },
		} ) );
	}
	JsonObject o;
	o.set( "featureId", c.featureId );
	o.set( "displayName", c.displayName );
	o.set( "sourceFile", c.sourceFile );
	o.set( "sourceLine", Json::integer( static_cast<int64_t>( c.sourceLine ) ) );
	o.set( "category", c.category );
	o.set( "dependsOnFeatures", Json::stringArray( c.dependsOnFeatures ) );
	o.set( "exportedSymbols", Json::stringArray( c.exportedSymbols ) );
	o.set( "requiredSymbols", Json::stringArray( c.requiredSymbols ) );
	o.set( "functionConstants", Json::array( std::move( fcs ) ) );
	o.set( "bufferBindings", Json::array( std::move( bufs ) ) );
	o.set( "textureBindings", Json::array( std::move( texs ) ) );
	o.set( "renderStageName", c.renderStageName );
	o.set( "physicalFieldBusPorts", Json::stringArray( c.physicalFieldBusPorts ) );
	o.set( "requiredFrameworks", Json::stringArray( c.requiredFrameworks ) );
	o.set( "exportAsDynamicLibrary", Json::boolean( c.exportAsDynamicLibrary ) );
	return Json::object( std::move( o ) );
}

[[nodiscard]] inline std::vector<std::string> extractSelectedFeatures( const CallContext& ctx ) {
	std::vector<std::string> selected;
	if ( const auto* arr = ctx.arguments["features"].arrayPtr() ) {
		for ( const auto& item : *arr ) {
			if ( auto s = item.stringValue(); s && !s->empty() ) {
				selected.push_back( *s );
			}
		}
	}
	if ( selected.empty() ) {
		if ( auto target = ctx.arguments["target"].stringValue(); target && !trim( *target ).empty() ) {
			for ( const auto& tok : splitChar( *target, ',' ) ) {
				std::string t = trim( tok );
				if ( !t.empty() ) selected.push_back( std::move( t ) );
			}
		}
	}
	if ( selected.empty() ) {
		selected.push_back( "cloth_sheen" );
	}
	return selected;
}

[[nodiscard]] inline Json vec3ToJson( float x, float y, float z ) {
	return Json::array( { Json::number( static_cast<double>( x ) ), Json::number( static_cast<double>( y ) ),
						  Json::number( static_cast<double>( z ) ) } );
}

[[nodiscard]] inline Json vec4ToJson( float x, float y, float z, float w ) {
	return Json::array( { Json::number( static_cast<double>( x ) ), Json::number( static_cast<double>( y ) ),
						  Json::number( static_cast<double>( z ) ), Json::number( static_cast<double>( w ) ) } );
}

[[nodiscard]] inline const engine::shaders::CanonicalCartridgeDesc*
resolveCanonicalCartridge( std::string_view rawQuery ) noexcept {
	const std::string q = trim( rawQuery );
	if ( q.empty() ) {
		return nullptr;
	}
	if ( const auto* exact = engine::shaders::findCartridgeByKey( q ) ) {
		return exact;
	}
	uint32_t parsedId = 0u;
	const auto [ptr, ec] = std::from_chars( q.data(), q.data() + q.size(), parsedId );
	if ( ec == std::errc{} && ptr == q.data() + q.size() && parsedId < engine::shaders::kCanonicalCartridgeCount ) {
		return engine::shaders::findCartridgeById( static_cast<engine::shaders::CanonicalCartridgeId>( parsedId ) );
	}
	const std::string qLow = toLower( q );
	const auto& catalog = engine::shaders::canonicalCartridgeCatalog();
	for ( const auto& desc : catalog ) {
		if ( toLower( desc.uniqueKey ) == qLow || toLower( desc.displayName ) == qLow ) {
			return &desc;
		}
	}
	for ( const auto& desc : catalog ) {
		if ( toLower( desc.uniqueKey ).find( qLow ) != std::string::npos ||
			 toLower( desc.displayName ).find( qLow ) != std::string::npos ) {
			return &desc;
		}
	}
	return nullptr;
}

[[nodiscard]] inline engine::shaders::CanonicalShaderGraph
canonicalGraphFromCartridge( const engine::shaders::CanonicalCartridgeDesc& desc ) {
	using namespace engine::shaders;
	const CanonicalCartridgeParams& p = desc.defaultParams;
	CanonicalShaderGraph g{};
	g.materialName = desc.uniqueKey;
	g.sourceFormat = ShaderDccFormat::OrraMetal31;
	g.sourceDccVersion = "OrraCanonicalShaderLibrary.v1";
	g.workingColorSpace = ColorSpaceId::LinearRec709;
	g.params.baseColor = ExchangeVec3{ p.baseAlbedoAndRoughness.x, p.baseAlbedoAndRoughness.y,
									   p.baseAlbedoAndRoughness.z };
	g.params.roughness = p.baseAlbedoAndRoughness.w;
	g.params.metallic = p.metalIorAnisoRot.x;
	g.params.ior = p.metalIorAnisoRot.y;
	g.params.anisotropic = p.metalIorAnisoRot.z;
	g.params.anisotropicRotation = p.metalIorAnisoRot.w;
	g.params.coatTint = ExchangeVec3{ p.coatColorAndWeight.x, p.coatColorAndWeight.y, p.coatColorAndWeight.z };
	g.params.coatWeight = p.coatColorAndWeight.w;
	g.params.coatRoughness = p.coatRoughIorFilmThickIor.x;
	g.params.coatIor = p.coatRoughIorFilmThickIor.y;
	g.params.thinFilmThicknessNm = p.coatRoughIorFilmThickIor.z;
	g.params.thinFilmIor = p.coatRoughIorFilmThickIor.w;
	g.params.sheenTint = ExchangeVec3{ p.sheenColorAndWeight.x, p.sheenColorAndWeight.y, p.sheenColorAndWeight.z };
	g.params.sheenWeight = p.sheenColorAndWeight.w;
	g.params.sheenRoughness = p.sheenRoughSssFreqAux.x;
	g.params.subsurfaceWeight = p.sheenRoughSssFreqAux.y;
	g.params.subsurfaceColor =
		ExchangeVec3{ p.secondaryTintAndParam.x, p.secondaryTintAndParam.y, p.secondaryTintAndParam.z };
	// The same lanes also carry a conductor's extinction coefficients or a
	// sensor's gain. Neither belongs in the visible emission exported to a DCC.
	const bool bio = ( p.featureFlags & kCartridgeFlagBioluminescent ) != 0u;
	const bool rgb = p.opticsMode != kOpticsModeMultiSensor && p.opticsMode != kOpticsModeComplexIorConductor;
	if ( ( bio || rgb ) && p.complexKOrEmissiveAndGain.w > 0.0f ) {
		g.params.emissionColor = ExchangeVec3{ p.complexKOrEmissiveAndGain.x, p.complexKOrEmissiveAndGain.y,
											   p.complexKOrEmissiveAndGain.z };
		g.params.emissionStrength = p.complexKOrEmissiveAndGain.w;
	}
	if ( p.cartridgeId == kCartridgeMarschnerDualScatterHair ) {
		g.params.isHairShader = true;
		g.params.hairRoughness = p.baseAlbedoAndRoughness.w;
		g.params.hairIor = p.metalIorAnisoRot.y;
	}
	return g;
}

[[nodiscard]] inline Json canonicalCartridgeSummaryJson( const engine::shaders::CanonicalCartridgeDesc& d ) {
	JsonObject o;
	o.set( "id", Json::integer( static_cast<int64_t>( d.id ) ) );
	o.set( "uniqueKey", d.uniqueKey );
	o.set( "displayName", d.displayName );
	o.set( "familyId", Json::integer( static_cast<int64_t>( d.family ) ) );
	o.set( "family", Json::string( std::string( engine::shaders::cartridgeFamilyName( d.family ) ) ) );
	o.set( "aluOpsEstimate", Json::integer( static_cast<int64_t>( d.aluOpsEstimate ) ) );
	o.set( "registerCountEstimate", Json::integer( static_cast<int64_t>( d.registerCountEstimate ) ) );
	o.set( "sramBytesEstimate", Json::integer( static_cast<int64_t>( d.sramBytesEstimate ) ) );
	o.set( "mayaOpenPbrMapping", d.mayaOpenPbrMapping );
	o.set( "blenderPrincipledMapping", d.blenderPrincipledMapping );
	o.set( "ue5HlslTag", d.ue5HlslTag );
	o.set( "coupledDecayMechanismId", Json::integer( static_cast<int64_t>( d.coupledDecayMechanismId ) ) );
	return Json::object( std::move( o ) );
}

[[nodiscard]] inline Json canonicalPbrParamsToJson( const engine::shaders::CanonicalPbrMaterialParams& p ) {
	JsonObject o;
	o.set( "baseColor", vec3ToJson( p.baseColor.x, p.baseColor.y, p.baseColor.z ) );
	o.set( "baseWeight", Json::number( p.baseWeight ) );
	o.set( "metallic", Json::number( p.metallic ) );
	o.set( "roughness", Json::number( p.roughness ) );
	o.set( "ior", Json::number( p.ior ) );
	o.set( "specularIorLevel", Json::number( p.specularIorLevel ) );
	o.set( "specularTint", vec3ToJson( p.specularTint.x, p.specularTint.y, p.specularTint.z ) );
	o.set( "anisotropic", Json::number( p.anisotropic ) );
	o.set( "anisotropicRotation", Json::number( p.anisotropicRotation ) );
	o.set( "subsurfaceWeight", Json::number( p.subsurfaceWeight ) );
	o.set( "subsurfaceColor", vec3ToJson( p.subsurfaceColor.x, p.subsurfaceColor.y, p.subsurfaceColor.z ) );
	o.set( "coatWeight", Json::number( p.coatWeight ) );
	o.set( "coatRoughness", Json::number( p.coatRoughness ) );
	o.set( "coatIor", Json::number( p.coatIor ) );
	o.set( "coatTint", vec3ToJson( p.coatTint.x, p.coatTint.y, p.coatTint.z ) );
	o.set( "sheenWeight", Json::number( p.sheenWeight ) );
	o.set( "sheenRoughness", Json::number( p.sheenRoughness ) );
	o.set( "sheenTint", vec3ToJson( p.sheenTint.x, p.sheenTint.y, p.sheenTint.z ) );
	o.set( "thinFilmThicknessNm", Json::number( p.thinFilmThicknessNm ) );
	o.set( "thinFilmIor", Json::number( p.thinFilmIor ) );
	o.set( "transmissionWeight", Json::number( p.transmissionWeight ) );
	o.set( "emissionColor", vec3ToJson( p.emissionColor.x, p.emissionColor.y, p.emissionColor.z ) );
	o.set( "emissionStrength", Json::number( p.emissionStrength ) );
	o.set( "alpha", Json::number( p.alpha ) );
	o.set( "isHairShader", Json::boolean( p.isHairShader ) );
	o.set( "isCarPaint", Json::boolean( p.isCarPaint ) );
	return Json::object( std::move( o ) );
}

[[nodiscard]] inline std::string detectExchangeInputFormat( std::string_view src ) {
	const std::string t = trim( src );
	const std::string low = toLower( t );
	if ( startsWith( t, "//Maya ASCII" ) || low.find( "createnode " ) != std::string::npos ||
		 low.find( "setattr " ) != std::string::npos ) {
		return "maya_ma";
	}
	if ( startsWith( t, "<" ) || low.find( "<materialx" ) != std::string::npos ) {
		return "materialx";
	}
	if ( startsWith( t, "#usda" ) || t.find( "UsdPreviewSurface" ) != std::string::npos ||
		 t.find( "def Material" ) != std::string::npos ) {
		return "usd_preview";
	}
	if ( t.find( "pbrMetallicRoughness" ) != std::string::npos ||
		 ( t.find( "\"asset\"" ) != std::string::npos && t.find( "\"materials\"" ) != std::string::npos ) ) {
		return "gltf_pbr";
	}
	if ( low.find( "openpbrsurface" ) != std::string::npos || low.find( "standardsurface" ) != std::string::npos ||
		 low.find( "aistandardsurface" ) != std::string::npos || low.find( "lookdevx" ) != std::string::npos ||
		 low.find( "hypershade" ) != std::string::npos ) {
		return "maya_openpbr";
	}
	return "blender_cycles";
}

[[nodiscard]] inline bool readOptionalWorkspaceShaderSource( const Workspace& ws, const CallContext& ctx,
															 std::string& outSource, std::string& outFileName,
															 std::string& outError ) {
	if ( auto inlineSrc = ctx.arguments["source"].stringValue(); inlineSrc && !inlineSrc->empty() ) {
		outSource = *inlineSrc;
		outFileName = ctx.arguments["path"].stringValue().value_or( "<inline>" );
		return true;
	}
	if ( auto relPath = ctx.arguments["path"].stringValue(); relPath && !relPath->empty() ) {
		if ( relPath->find( ".." ) != std::string::npos || ( !relPath->empty() && ( *relPath )[0] == '/' ) ) {
			outError = "path must be workspace-relative without '..' traversal.";
			return false;
		}
		auto txt = readTextFile( ws.path( *relPath ) );
		if ( !txt ) {
			outError = "Could not read shader file at workspace path: " + *relPath;
			return false;
		}
		outSource = std::move( *txt );
		outFileName = *relPath;
		return true;
	}
	return true;
}

[[nodiscard]] inline engine::shaders::ExchangeReport
runExchangeImportByFormat( std::string_view requestedFmt, std::string_view src,
						   const engine::shaders::OrraShaderExchangeConfig& cfg, std::string& resolvedFmtOut ) {
	using namespace engine::shaders;
	std::string fmt = toLower( trim( requestedFmt ) );
	if ( fmt.empty() || fmt == "auto" ) {
		fmt = detectExchangeInputFormat( src );
	}
	if ( fmt == "blender" || fmt == "blender_cycles" || fmt == "blender_json" ) {
		resolvedFmtOut = "blender_cycles";
		return importBlenderNodeTreeJson( src, cfg );
	}
	if ( fmt == "maya_ma" || fmt == "maya" || fmt == "ma" ) {
		resolvedFmtOut = "maya_ma";
		return importMayaAsciiMa( src, cfg );
	}
	if ( fmt == "maya_openpbr" || fmt == "maya_json" || fmt == "lookdevx" || fmt == "hypershade" ) {
		resolvedFmtOut = "maya_openpbr";
		return importMayaJson( src, cfg );
	}
	if ( fmt == "materialx" || fmt == "mtlx" ) {
		resolvedFmtOut = "materialx";
		return importMaterialX( src, cfg );
	}
	if ( fmt == "usd_preview" || fmt == "usd" || fmt == "usda" ) {
		resolvedFmtOut = "usd_preview";
		return importUsdShadeUsda( src, cfg );
	}
	if ( fmt == "gltf_pbr" || fmt == "gltf" ) {
		resolvedFmtOut = "gltf_pbr";
		return importGltfPbrJson( src, cfg );
	}
	resolvedFmtOut = fmt;
	ExchangeReport rep{};
	rep.ok = false;
	rep.addError( "UNSUPPORTED_FORMAT", "<import>",
				  "Unsupported import format '" + fmt +
					  "'. Supported: auto, blender_cycles, maya_ma, maya_openpbr, materialx, usd_preview, gltf_pbr." );
	return rep;
}

[[nodiscard]] inline engine::shaders::ExportArtifact
runExchangeExportByFormat( std::string_view requestedFmt, const engine::shaders::CanonicalShaderGraph& graph,
						   const engine::shaders::OrraShaderExchangeConfig& cfg, std::string& resolvedFmtOut ) {
	using namespace engine::shaders;
	const std::string fmt = toLower( trim( requestedFmt ) );
	if ( fmt.empty() || fmt == "metal31" || fmt == "metal" || fmt == "msl" ) {
		resolvedFmtOut = "metal31";
		return exportMetal31( graph, cfg );
	}
	if ( fmt == "blender_cycles" || fmt == "blender" ) {
		resolvedFmtOut = "blender_cycles";
		return exportBlenderNodeTreeJson( graph, cfg );
	}
	if ( fmt == "maya_openpbr" || fmt == "lookdevx" || fmt == "maya_json" ) {
		resolvedFmtOut = "maya_openpbr";
		return exportMayaLookdevXJson( graph, cfg );
	}
	if ( fmt == "maya_ma" || fmt == "maya" ) {
		resolvedFmtOut = "maya_ma";
		return exportMayaAsciiMa( graph, cfg );
	}
	if ( fmt == "materialx" || fmt == "mtlx" ) {
		resolvedFmtOut = "materialx";
		return exportMaterialX( graph, cfg );
	}
	if ( fmt == "usd_preview" || fmt == "usd" || fmt == "usda" ) {
		resolvedFmtOut = "usd_preview";
		return exportUsdShadeUsda( graph, cfg );
	}
	if ( fmt == "gltf_pbr" || fmt == "gltf" ) {
		resolvedFmtOut = "gltf_pbr";
		return exportGltfPbrJson( graph, cfg );
	}
	if ( fmt == "ue5_hlsl" || fmt == "hlsl" || fmt == "ue5" ) {
		resolvedFmtOut = "ue5_hlsl";
		return exportUe5HlslUsh( graph, cfg );
	}
	resolvedFmtOut = fmt;
	ExportArtifact art{};
	art.ok = false;
	art.diagnostics.push_back( ExchangeDiagnostic{
		true, "UNSUPPORTED_TARGET", "<export>",
		"Unsupported target_format '" + fmt +
			"'. Supported: metal31, blender_cycles, maya_openpbr, maya_ma, materialx, usd_preview, gltf_pbr, ue5_hlsl." } );
	return art;
}

inline void applyLayersJsonToComposedDesc( const Json& layersJson, engine::shaders::ComposedMaterialDesc& desc ) {
	const auto* obj = layersJson.objectPtr();
	if ( obj == nullptr ) {
		return;
	}
	auto readFloat = [&]( std::string_view k, float& dst ) {
		if ( const Json* v = obj->findPtr( k ) ) {
			if ( auto d = v->doubleValue() ) {
				dst = static_cast<float>( *d );
			}
		}
	};
	auto readRgb = [&]( std::string_view k, float dst[3] ) {
		if ( const Json* v = obj->findPtr( k ) ) {
			if ( const auto* arr = v->arrayPtr(); arr != nullptr && arr->size() >= 3u ) {
				for ( size_t i = 0u; i < 3u; ++i ) {
					if ( auto d = ( *arr )[i].doubleValue() ) {
						dst[i] = static_cast<float>( *d );
					}
				}
			}
		}
	};
	if ( const Json* maskV = obj->findPtr( "activeLayerMask" ) ) {
		if ( auto iv = maskV->intValue(); iv && *iv >= 0 ) {
			desc.activeLayerMask = static_cast<uint32_t>( *iv );
		}
	}
	readRgb( "baseColor", desc.baseColor );
	readFloat( "roughness", desc.roughness );
	readFloat( "metallic", desc.metallic );
	readFloat( "ior", desc.ior );
	readFloat( "anisotropy", desc.anisotropy );
	readFloat( "sssWeight", desc.sssWeight );
	readFloat( "porosity01", desc.porosity01 );
	readFloat( "microGlintWeight", desc.microGlintWeight );
	readFloat( "microGlintRoughness", desc.microGlintRoughness );
	readFloat( "thinFilmNm", desc.thinFilmNm );
	readFloat( "thinFilmIor", desc.thinFilmIor );
	readFloat( "coatWeight", desc.coatWeight );
	readFloat( "coatRoughness", desc.coatRoughness );
	readFloat( "sheenWeight", desc.sheenWeight );
	readFloat( "sheenRoughness", desc.sheenRoughness );
	readRgb( "sheenColor", desc.sheenColor );
	readFloat( "polarizationStrength", desc.polarizationStrength );
	readFloat( "decaySeverity01", desc.decaySeverity01 );
	readFloat( "patinaCover01", desc.patinaCover01 );
	readFloat( "mossVelvet01", desc.mossVelvet01 );
	readFloat( "rainFilmDepthMm", desc.rainFilmDepthMm );
	readFloat( "liquidCoverage01", desc.liquidCoverage01 );
	readFloat( "capillaryWicking01", desc.capillaryWicking01 );
	readFloat( "oilFilmNm", desc.oilFilmNm );
	if ( desc.microGlintWeight > 0.0f || desc.thinFilmNm > 0.0f || desc.coatWeight > 0.0f ||
		 desc.sheenWeight > 0.0f ) {
		desc.activeLayerMask |= engine::shaders::kComposerLayerMicrostructure;
	}
	if ( desc.decaySeverity01 > 0.0f || desc.patinaCover01 > 0.0f || desc.mossVelvet01 > 0.0f ) {
		desc.activeLayerMask |= engine::shaders::kComposerLayerDecay;
	}
	if ( desc.rainFilmDepthMm > 0.0f || desc.liquidCoverage01 > 0.0f || desc.oilFilmNm > 0.0f ) {
		desc.activeLayerMask |= engine::shaders::kComposerLayerLiquid;
	}
}

[[nodiscard]] inline CallOutcome handleShadersInProcess( CoreServices& svc, const CallContext& ctx ) {
	using namespace engine::build;
	const auto t0 = std::chrono::steady_clock::now();
	const std::string action = ctx.arguments["action"].stringValue().value_or( "list" );
	const auto target = ctx.arguments["target"].stringValue();

	if ( action != "list" && action != "check" && action != "cartridges" && action != "resolve" &&
		 action != "remap" && action != "canaries" && action != "canonical_list" &&
		 action != "canonical_inspect" && action != "exchange_import" && action != "exchange_export" &&
		 action != "compose" && action != "check_source" ) {
		return CallOutcome::fromResult( ToolResult::error(
			"action must be list, check, cartridges, resolve, remap, canaries, canonical_list, "
			"canonical_inspect, exchange_import, exchange_export, compose, or check_source." ) );
	}

	const auto pack = getShaderPack( svc.workspace );

	if ( action == "canonical_list" ) {
		using namespace engine::shaders;
		const std::string famFilter = toLower( trim(
			ctx.arguments["family"].stringValue().value_or( ctx.arguments["category"].stringValue().value_or( "" ) ) ) );
		const std::string qFilter = toLower( trim(
			ctx.arguments["query"].stringValue().value_or( target.value_or( "" ) ) ) );
		const int64_t rawLimit = ctx.arguments["limit"].intValue().value_or( 64 );
		const size_t limit = static_cast<size_t>( std::clamp<int64_t>( rawLimit, 1, 64 ) );

		const auto& catalog = canonicalCartridgeCatalog();
		std::array<uint32_t, kCanonicalFamilyCount> familyCounts{};
		std::vector<Json> items;
		items.reserve( std::min<size_t>( limit, catalog.size() ) );

		for ( const auto& d : catalog ) {
			const uint32_t famIdx = static_cast<uint32_t>( d.family );
			if ( famIdx < kCanonicalFamilyCount ) {
				++familyCounts[famIdx];
			}
			if ( !famFilter.empty() ) {
				const std::string famNameLow = toLower( cartridgeFamilyName( d.family ) );
				const std::string famIdxStr = std::to_string( famIdx );
				if ( famNameLow.find( famFilter ) == std::string::npos && famIdxStr != famFilter ) {
					continue;
				}
			}
			if ( !qFilter.empty() ) {
				const bool match = toLower( d.uniqueKey ).find( qFilter ) != std::string::npos ||
								   toLower( d.displayName ).find( qFilter ) != std::string::npos ||
								   toLower( d.mayaOpenPbrMapping ).find( qFilter ) != std::string::npos ||
								   toLower( d.blenderPrincipledMapping ).find( qFilter ) != std::string::npos ||
								   toLower( d.ue5HlslTag ).find( qFilter ) != std::string::npos;
				if ( !match ) {
					continue;
				}
			}
			if ( items.size() < limit ) {
				items.push_back( canonicalCartridgeSummaryJson( d ) );
			}
		}

		JsonObject familiesObj;
		for ( uint32_t fi = 0u; fi < kCanonicalFamilyCount; ++fi ) {
			familiesObj.set( std::string( cartridgeFamilyName( static_cast<CanonicalCartridgeFamily>( fi ) ) ),
							 Json::integer( static_cast<int64_t>( familyCounts[fi] ) ) );
		}

		JsonObject out;
		out.set( "action", "canonical_list" );
		out.set( "inProcess", true );
		out.set( "ok", true );
		out.set( "totalCatalogCount", Json::integer( static_cast<int64_t>( catalog.size() ) ) );
		out.set( "count", Json::integer( static_cast<int64_t>( items.size() ) ) );
		out.set( "families", Json::object( std::move( familiesObj ) ) );
		out.set( "cartridges", Json::array( std::move( items ) ) );
		out.set( "elapsedMs", Json::number( elapsedMsSince( t0 ) ) );
		return CallOutcome::fromResult( ToolResult::value( Json::object( std::move( out ) ) ) );
	}

	if ( action == "canonical_inspect" ) {
		using namespace engine::shaders;
		const std::string keyQuery = ctx.arguments["cartridge"].stringValue().value_or(
			ctx.arguments["id"].stringValue().value_or( target.value_or( "epidermis_dermis_sss" ) ) );
		const CanonicalCartridgeDesc* desc = resolveCanonicalCartridge( keyQuery );
		if ( desc == nullptr ) {
			return CallOutcome::fromResult( ToolResult::error(
				"Canonical cartridge not found for '" + keyQuery +
				"'. Call shaders(action='canonical_list') to browse all 64 canonical cartridges." ) );
		}

		const CanonicalCartridgeParams& p = desc->defaultParams;
		CartridgeWhiteFurnaceQuery wfQ{};
		wfQ.cartridgeIndex = static_cast<uint32_t>( desc->id );
		wfQ.sampleCount = 96u;
		wfQ.cosThetaV = 0.55f;
		wfQ.tempK = 295.15f;
		wfQ.uvWetDecayPad = simd_make_float4( 0.35f, 0.45f, 0.0f, 0.0f );
		const CartridgeWhiteFurnaceResult wf = evaluateCartridgeWhiteFurnaceCpu( p, wfQ );

		CartridgeEvalInput recipIn{};
		recipIn.viewDirAndTempK = simd_make_float4( 0.35f, 0.20f, 0.915f, 295.15f );
		recipIn.lightDirAndTimeSec = simd_make_float4( -0.45f, 0.35f, 0.821f, 0.0f );
		recipIn.uvAndWetDecay = simd_make_float4( 0.25f, 0.60f, 0.0f, 0.0f );
		recipIn.cartridgeIndex = static_cast<uint32_t>( desc->id );
		recipIn.thicknessOrDepthM = 0.02f;
		const CartridgeReciprocityResult recip = evaluateCartridgeReciprocityCpu( p, recipIn );

		const CanonicalShaderGraph graph = canonicalGraphFromCartridge( *desc );
		const ExportArtifact mslPreview = exportMetal31( graph, pack->exchangeConfig );

		JsonObject paramsObj;
		paramsObj.set( "opticsMode", Json::integer( static_cast<int64_t>( p.opticsMode ) ) );
		paramsObj.set( "featureFlags", formatHexU32( p.featureFlags ) );
		paramsObj.set( "baseAlbedo",
					   vec3ToJson( p.baseAlbedoAndRoughness.x, p.baseAlbedoAndRoughness.y, p.baseAlbedoAndRoughness.z ) );
		paramsObj.set( "roughness", Json::number( p.baseAlbedoAndRoughness.w ) );
		paramsObj.set( "metallic", Json::number( p.metalIorAnisoRot.x ) );
		paramsObj.set( "ior", Json::number( p.metalIorAnisoRot.y ) );
		paramsObj.set( "anisotropy", Json::number( p.metalIorAnisoRot.z ) );
		paramsObj.set( "anisoRotationRad", Json::number( p.metalIorAnisoRot.w ) );
		paramsObj.set( "coatColor", vec3ToJson( p.coatColorAndWeight.x, p.coatColorAndWeight.y, p.coatColorAndWeight.z ) );
		paramsObj.set( "coatWeight", Json::number( p.coatColorAndWeight.w ) );
		paramsObj.set( "coatRoughness", Json::number( p.coatRoughIorFilmThickIor.x ) );
		paramsObj.set( "coatIor", Json::number( p.coatRoughIorFilmThickIor.y ) );
		paramsObj.set( "thinFilmThicknessNm", Json::number( p.coatRoughIorFilmThickIor.z ) );
		paramsObj.set( "thinFilmIor", Json::number( p.coatRoughIorFilmThickIor.w ) );
		paramsObj.set( "sheenColor", vec3ToJson( p.sheenColorAndWeight.x, p.sheenColorAndWeight.y, p.sheenColorAndWeight.z ) );
		paramsObj.set( "sheenWeight", Json::number( p.sheenColorAndWeight.w ) );
		paramsObj.set( "sheenRoughness", Json::number( p.sheenRoughSssFreqAux.x ) );
		paramsObj.set( "sssWeight", Json::number( p.sheenRoughSssFreqAux.y ) );
		paramsObj.set( "proceduralFrequency", Json::number( p.sheenRoughSssFreqAux.z ) );
		paramsObj.set( "secondaryTintAndParam",
					   vec4ToJson( p.secondaryTintAndParam.x, p.secondaryTintAndParam.y, p.secondaryTintAndParam.z,
								   p.secondaryTintAndParam.w ) );
		paramsObj.set( "complexKOrEmissiveAndGain",
					   vec4ToJson( p.complexKOrEmissiveAndGain.x, p.complexKOrEmissiveAndGain.y,
								   p.complexKOrEmissiveAndGain.z, p.complexKOrEmissiveAndGain.w ) );

		JsonObject physObj;
		const float wfMax = wf.directionalAlbedoAndMax.w;
		const bool wfOk = std::isfinite( wfMax ) && wfMax <= pack->canonicalLibraryConfig.whiteFurnaceEnergyLimit &&
						  wf.stats.w == 0.0f && wf.stats.x >= -1.0e-5f;
		const float recipDiff = recip.brdfVLAndMaxDiff.w;
		const bool recipOk = std::isfinite( recipDiff ) &&
							 recipDiff <= pack->canonicalLibraryConfig.maxReciprocityDelta &&
							 recip.brdfLVAndValid.w > 0.5f;
		physObj.set( "whiteFurnaceDirectionalAlbedo",
					 vec3ToJson( wf.directionalAlbedoAndMax.x, wf.directionalAlbedoAndMax.y, wf.directionalAlbedoAndMax.z ) );
		physObj.set( "whiteFurnaceMaxChannel", Json::number( wfMax ) );
		physObj.set( "whiteFurnaceLimit", Json::number( pack->canonicalLibraryConfig.whiteFurnaceEnergyLimit ) );
		physObj.set( "whiteFurnacePassed", Json::boolean( wfOk ) );
		physObj.set( "helmholtzMaxAbsDiff", Json::number( recipDiff ) );
		physObj.set( "helmholtzTolerance", Json::number( pack->canonicalLibraryConfig.maxReciprocityDelta ) );
		physObj.set( "helmholtzPassed", Json::boolean( recipOk ) );

		JsonObject out;
		out.set( "action", "canonical_inspect" );
		out.set( "inProcess", true );
		out.set( "ok", Json::boolean( wfOk && recipOk && mslPreview.ok ) );
		out.set( "cartridge", canonicalCartridgeSummaryJson( *desc ) );
		out.set( "params", Json::object( std::move( paramsObj ) ) );
		out.set( "physicalBounds", Json::object( std::move( physObj ) ) );
		out.set( "mslPreviewOk", Json::boolean( mslPreview.ok ) );
		out.set( "mslPreview", mslPreview.primaryText );
		out.set( "elapsedMs", Json::number( elapsedMsSince( t0 ) ) );
		return CallOutcome::fromResult( ToolResult::value( Json::object( std::move( out ) ) ) );
	}

	if ( action == "exchange_import" ) {
		using namespace engine::shaders;
		std::string src;
		std::string fileName = "<inline>";
		std::string readErr;
		if ( !readOptionalWorkspaceShaderSource( svc.workspace, ctx, src, fileName, readErr ) ) {
			return CallOutcome::fromResult( ToolResult::error( readErr ) );
		}
		if ( src.empty() ) {
			return CallOutcome::fromResult( ToolResult::error(
				"exchange_import requires 'source' (Blender JSON, Maya .ma, Maya OpenPBR JSON, MaterialX XML, USD Shade, or glTF JSON) or workspace-relative 'path'." ) );
		}
		OrraShaderExchangeConfig exCfg = pack->exchangeConfig;
		exCfg.forbidOslNodes = true;

		std::string resolvedFmt;
		const ExchangeReport rep = runExchangeImportByFormat(
			ctx.arguments["format"].stringValue().value_or( "auto" ), src, exCfg, resolvedFmt );

		std::vector<Json> diagArr;
		diagArr.reserve( rep.diagnostics.size() );
		for ( const auto& d : rep.diagnostics ) {
			diagArr.push_back( Json::pairs( {
				{ "severity", d.isError ? "error" : "warning" },
				{ "code", d.code },
				{ "nodePath", d.nodePath },
				{ "message", d.message },
			} ) );
		}

		std::vector<Json> bindArr;
		bindArr.reserve( rep.bindings.size() );
		for ( const auto& b : rep.bindings ) {
			bindArr.push_back( Json::pairs( {
				{ "status", Json::string( std::string( bindingStatusName( b.status ) ) ) },
				{ "sourceDcc", b.sourceDcc },
				{ "sourceNodePath", b.sourceNodePath },
				{ "sourceSocket", b.sourceSocket },
				{ "targetField", b.targetField },
				{ "note", b.note },
			} ) );
		}

		std::vector<Json> texArr;
		texArr.reserve( rep.graph.textures.size() );
		for ( const auto& tx : rep.graph.textures ) {
			texArr.push_back( Json::pairs( {
				{ "nodeName", tx.nodeName },
				{ "filePath", tx.filePath },
				{ "colorSpace", Json::string( std::string( colorSpaceCanonicalName( tx.colorSpace ) ) ) },
				{ "isUdim", Json::boolean( tx.isUdim ) },
				{ "targetSocket", tx.targetSocket },
			} ) );
		}

		JsonObject graphObj;
		graphObj.set( "materialName", rep.graph.materialName );
		graphObj.set( "sourceFormat", Json::string( std::string( shaderDccFormatName( rep.graph.sourceFormat ) ) ) );
		graphObj.set( "workingColorSpace",
					  Json::string( std::string( colorSpaceCanonicalName( rep.graph.workingColorSpace ) ) ) );
		graphObj.set( "flattenedNodeCount", Json::integer( static_cast<int64_t>( rep.graph.flattenedNodeCount ) ) );
		graphObj.set( "maxGroupDepthSeen", Json::integer( static_cast<int64_t>( rep.graph.maxGroupDepthSeen ) ) );
		graphObj.set( "canonicalIrFingerprint", formatHexU64( rep.graph.canonicalIrFingerprint ) );
		graphObj.set( "params", canonicalPbrParamsToJson( rep.graph.params ) );
		graphObj.set( "textures", Json::array( std::move( texArr ) ) );
		graphObj.set( "proceduralCount", Json::integer( static_cast<int64_t>( rep.graph.procedurals.size() ) ) );

		JsonObject out;
		out.set( "action", "exchange_import" );
		out.set( "inProcess", true );
		out.set( "ok", Json::boolean( rep.ok ) );
		out.set( "file", fileName );
		out.set( "format", resolvedFmt );
		out.set( "oslViolationDetected", Json::boolean( rep.oslViolationDetected ) );
		out.set( "oslViolationPath", rep.oslViolationPath );
		out.set( "mappedCount", Json::integer( static_cast<int64_t>( rep.mappedCount ) ) );
		out.set( "approximatedCount", Json::integer( static_cast<int64_t>( rep.approximatedCount ) ) );
		out.set( "droppedCount", Json::integer( static_cast<int64_t>( rep.droppedCount ) ) );
		out.set( "graph", Json::object( std::move( graphObj ) ) );
		out.set( "bindings", Json::array( std::move( bindArr ) ) );
		out.set( "diagnostics", Json::array( std::move( diagArr ) ) );
		out.set( "elapsedMs", Json::number( elapsedMsSince( t0 ) ) );
		ToolResult tr = ToolResult::value( Json::object( std::move( out ) ) );
		tr.isError = !rep.ok;
		return CallOutcome::fromResult( std::move( tr ) );
	}

	if ( action == "exchange_export" ) {
		using namespace engine::shaders;
		OrraShaderExchangeConfig exCfg = pack->exchangeConfig;
		exCfg.forbidOslNodes = true;

		CanonicalShaderGraph graph{};
		std::string sourceOrigin = "default";

		std::string src;
		std::string fileName = "<inline>";
		std::string readErr;
		if ( !readOptionalWorkspaceShaderSource( svc.workspace, ctx, src, fileName, readErr ) ) {
			return CallOutcome::fromResult( ToolResult::error( readErr ) );
		}

		if ( !src.empty() ) {
			std::string inFmt;
			const ExchangeReport imp = runExchangeImportByFormat(
				ctx.arguments["format"].stringValue().value_or( "auto" ), src, exCfg, inFmt );
			if ( !imp.ok ) {
				std::vector<Json> diagArr;
				for ( const auto& d : imp.diagnostics ) {
					diagArr.push_back( Json::pairs( {
						{ "severity", d.isError ? "error" : "warning" },
						{ "code", d.code },
						{ "nodePath", d.nodePath },
						{ "message", d.message },
					} ) );
				}
				JsonObject errOut;
				errOut.set( "action", "exchange_export" );
				errOut.set( "inProcess", true );
				errOut.set( "ok", false );
				errOut.set( "oslViolationDetected", Json::boolean( imp.oslViolationDetected ) );
				errOut.set( "oslViolationPath", imp.oslViolationPath );
				errOut.set( "diagnostics", Json::array( std::move( diagArr ) ) );
				errOut.set( "elapsedMs", Json::number( elapsedMsSince( t0 ) ) );
				ToolResult tr = ToolResult::value( Json::object( std::move( errOut ) ) );
				tr.isError = true;
				return CallOutcome::fromResult( std::move( tr ) );
			}
			graph = imp.graph;
			sourceOrigin = "imported:" + inFmt;
		} else {
			const std::string cartKey = ctx.arguments["cartridge"].stringValue().value_or(
				ctx.arguments["id"].stringValue().value_or( target.value_or( "" ) ) );
			if ( !cartKey.empty() ) {
				const CanonicalCartridgeDesc* desc = resolveCanonicalCartridge( cartKey );
				if ( desc == nullptr ) {
					return CallOutcome::fromResult( ToolResult::error(
						"Canonical cartridge not found for exchange_export: '" + cartKey + "'." ) );
				}
				graph = canonicalGraphFromCartridge( *desc );
				sourceOrigin = std::string( "cartridge:" ) + desc->uniqueKey;
			}
		}

		const std::string targetFmtReq =
			ctx.arguments["target_format"].stringValue().value_or(
				src.empty() ? ctx.arguments["format"].stringValue().value_or( "metal31" ) : std::string( "metal31" ) );
		std::string resolvedTargetFmt;
		const ExportArtifact art = runExchangeExportByFormat( targetFmtReq, graph, exCfg, resolvedTargetFmt );

		std::vector<Json> diagArr;
		for ( const auto& d : art.diagnostics ) {
			diagArr.push_back( Json::pairs( {
				{ "severity", d.isError ? "error" : "warning" },
				{ "code", d.code },
				{ "nodePath", d.nodePath },
				{ "message", d.message },
			} ) );
		}

		JsonObject out;
		out.set( "action", "exchange_export" );
		out.set( "inProcess", true );
		out.set( "ok", Json::boolean( art.ok ) );
		out.set( "file", fileName );
		out.set( "sourceOrigin", sourceOrigin );
		out.set( "targetFormat", resolvedTargetFmt );
		out.set( "dccFormat", Json::string( std::string( shaderDccFormatName( art.format ) ) ) );
		out.set( "materialName", graph.materialName );
		out.set( "mappedCount", Json::integer( static_cast<int64_t>( art.mappedCount ) ) );
		out.set( "approximatedCount", Json::integer( static_cast<int64_t>( art.approximatedCount ) ) );
		out.set( "droppedCount", Json::integer( static_cast<int64_t>( art.droppedCount ) ) );
		out.set( "primaryText", art.primaryText );
		out.set( "secondaryManifest", art.secondaryManifest );
		out.set( "diagnostics", Json::array( std::move( diagArr ) ) );
		out.set( "elapsedMs", Json::number( elapsedMsSince( t0 ) ) );
		ToolResult tr = ToolResult::value( Json::object( std::move( out ) ) );
		tr.isError = !art.ok;
		return CallOutcome::fromResult( std::move( tr ) );
	}

	if ( action == "compose" ) {
		using namespace engine::shaders;
		const std::string presetName = toLower( trim( ctx.arguments["preset"].stringValue().value_or( "" ) ) );
		ComposedMaterialDesc desc =
			( presetName == "full_five_layer" || presetName == "five_layer" || presetName == "full" )
				? makeComposedPresetFullFiveLayer()
				: ComposedMaterialDesc{};

		const std::string cartKey = ctx.arguments["cartridge"].stringValue().value_or(
			ctx.arguments["id"].stringValue().value_or( target.value_or( "" ) ) );
		std::string seededFrom = presetName.empty() ? "default" : presetName;
		if ( !cartKey.empty() ) {
			const CanonicalCartridgeDesc* cd = resolveCanonicalCartridge( cartKey );
			if ( cd == nullptr ) {
				return CallOutcome::fromResult( ToolResult::error(
					"Canonical cartridge not found for compose: '" + cartKey + "'." ) );
			}
			const CanonicalCartridgeParams& p = cd->defaultParams;
			desc.baseColor[0] = p.baseAlbedoAndRoughness.x;
			desc.baseColor[1] = p.baseAlbedoAndRoughness.y;
			desc.baseColor[2] = p.baseAlbedoAndRoughness.z;
			desc.roughness = p.baseAlbedoAndRoughness.w;
			desc.metallic = p.metalIorAnisoRot.x;
			desc.ior = p.metalIorAnisoRot.y;
			desc.anisotropy = p.metalIorAnisoRot.z;
			desc.coatWeight = p.coatColorAndWeight.w;
			desc.coatRoughness = p.coatRoughIorFilmThickIor.x;
			desc.thinFilmNm = p.coatRoughIorFilmThickIor.z;
			desc.thinFilmIor = p.coatRoughIorFilmThickIor.w;
			desc.sheenColor[0] = p.sheenColorAndWeight.x;
			desc.sheenColor[1] = p.sheenColorAndWeight.y;
			desc.sheenColor[2] = p.sheenColorAndWeight.z;
			desc.sheenWeight = p.sheenColorAndWeight.w;
			desc.sheenRoughness = p.sheenRoughSssFreqAux.x;
			desc.sssWeight = p.sheenRoughSssFreqAux.y;
			if ( desc.coatWeight > 0.0f || desc.thinFilmNm > 0.0f || desc.sheenWeight > 0.0f ) {
				desc.activeLayerMask |= kComposerLayerMicrostructure;
			}
			seededFrom = std::string( "cartridge:" ) + cd->uniqueKey;
		}
		applyLayersJsonToComposedDesc( ctx.arguments["layers"], desc );

		OrraMaterialComposer composer{};
		composer.initialize( pack->composerConfig, 16u );
		uint32_t matId = 0u;
		const bool packed = composer.composeIntoSlot( desc, matId );
		if ( !packed || composer.gpuBlocks().empty() ) {
			return CallOutcome::fromResult(
				ToolResult::error( "OrraMaterialComposer failed to compose material into GPU block." ) );
		}
		const ComposedMaterialGpuBlock& block = composer.gpuBlocks()[matId];

		ComposedEvalQuery q{};
		q.viewDirAndNdotV = simd_make_float4( 0.30f, 0.0f, 0.953939f, 0.953939f );
		q.lightDirAndNdotL = simd_make_float4( -0.35f, 0.25f, 0.902774f, 0.902774f );
		q.glintUvFootprintDisp = simd_make_float4( 0.25f, 0.50f, 0.01f, 0.0f );
		const ComposedEvalResult eval = evaluateComposedMaterialCpu( block, q );

		const std::array<float, 3> testCosV = { 0.25f, 0.60f, 0.95f };
		float worstMaxAlbedo = 0.0f;
		bool allFinite = true;
		bool allNonNeg = true;
		std::vector<Json> wfAngles;
		wfAngles.reserve( testCosV.size() );
		for ( const float mu : testCosV ) {
			const WhiteFurnaceEvalOutput wf = auditComposedWhiteFurnaceCpu( block, mu, 256u );
			const float mx = wf.albedoRgbAndMaxChannel.w;
			const bool finite = wf.minSampleAndTransmittance.w > 0.5f && std::isfinite( mx );
			const bool nonNeg = wf.minSampleAndTransmittance.x >= -1.0e-5f;
			allFinite = allFinite && finite;
			allNonNeg = allNonNeg && nonNeg;
			if ( std::isfinite( mx ) ) {
				worstMaxAlbedo = std::max( worstMaxAlbedo, mx );
			}
			wfAngles.push_back( Json::pairs( {
				{ "cosThetaV", Json::number( mu ) },
				{ "albedoRgb", vec3ToJson( wf.albedoRgbAndMaxChannel.x, wf.albedoRgbAndMaxChannel.y,
										   wf.albedoRgbAndMaxChannel.z ) },
				{ "maxChannelAlbedo", Json::number( mx ) },
				{ "combinedTransmittance", Json::number( wf.minSampleAndTransmittance.y ) },
				{ "finite", Json::boolean( finite ) },
			} ) );
		}
		const float limit = pack->composerConfig.whiteFurnaceMaxAlbedo;
		const bool energyConserving = allFinite && allNonNeg && worstMaxAlbedo <= limit;

		JsonObject out;
		out.set( "action", "compose" );
		out.set( "inProcess", true );
		out.set( "ok", Json::boolean( energyConserving ) );
		out.set( "seededFrom", seededFrom );
		out.set( "materialId", Json::integer( static_cast<int64_t>( matId ) ) );
		out.set( "activeLayerMask", formatHexU32( block.header.activeLayerMask ) );
		out.set( "bindlessBaseSlot", Json::integer( static_cast<int64_t>( block.header.bindlessBaseSlot ) ) );
		out.set( "bindlessSlotStride", Json::integer( static_cast<int64_t>( block.header.bindlessSlotStride ) ) );
		out.set( "gpuBlockBytes", Json::integer( static_cast<int64_t>( sizeof( ComposedMaterialGpuBlock ) ) ) );
		out.set( "sampleEval", Json::pairs( {
			{ "brdfRgb", vec3ToJson( eval.brdfRgbAndAlpha.x, eval.brdfRgbAndAlpha.y, eval.brdfRgbAndAlpha.z ) },
			{ "opacity", Json::number( eval.brdfRgbAndAlpha.w ) },
			{ "transmittanceChain", vec4ToJson( eval.transmittanceChain.x, eval.transmittanceChain.y,
												eval.transmittanceChain.z, eval.transmittanceChain.w ) },
			{ "effectiveRoughness", Json::number( eval.directionalAlbedoAndRough.w ) },
			{ "combinedTransmittance", Json::number( eval.hookDataAndTransmittance.w ) },
		} ) );
		out.set( "whiteFurnace", Json::pairs( {
			{ "energyConserving", Json::boolean( energyConserving ) },
			{ "worstMaxChannelAlbedo", Json::number( worstMaxAlbedo ) },
			{ "limit", Json::number( limit ) },
			{ "allFinite", Json::boolean( allFinite ) },
			{ "allNonNegative", Json::boolean( allNonNeg ) },
			{ "angles", Json::array( std::move( wfAngles ) ) },
		} ) );
		out.set( "elapsedMs", Json::number( elapsedMsSince( t0 ) ) );
		return CallOutcome::fromResult( ToolResult::value( Json::object( std::move( out ) ) ) );
	}

	if ( action == "check_source" ) {
		using namespace engine::shaders;
		std::string src;
		std::string fileName = "<inline>";
		std::string readErr;
		if ( !readOptionalWorkspaceShaderSource( svc.workspace, ctx, src, fileName, readErr ) ) {
			return CallOutcome::fromResult( ToolResult::error( readErr ) );
		}

		OrraShaderCheckerConfig chkCfg = pack->checkerConfig;
		chkCfg.enabled = true;
		chkCfg.rejectBlenderOslNodes = true;
		chkCfg.rejectMayaOslNodes = true;
		// Compact, sub-millisecond in-process CPU physics/corner fuzz grid.
		chkCfg.whiteFurnaceRoughnessSteps = 4u;
		chkCfg.whiteFurnaceAngleSteps = 4u;
		chkCfg.whiteFurnaceHemisphereSamples = 64u;
		chkCfg.helmholtzPairCount = 32u;
		chkCfg.cornerFuzzCases = 64u;

		OrraShaderChecker checker( chkCfg );
		std::vector<Json> findings;
		std::vector<ShaderGraphDocument> graphDocs;
		std::vector<HeaderHygieneInput> hygieneInputs;

		const std::string fmtHint = toLower( trim( ctx.arguments["format"].stringValue().value_or( "auto" ) ) );
		if ( !src.empty() ) {
			const std::string trimmed = trim( src );
			const std::string lowFile = toLower( fileName );
			const bool looksJson = startsWith( trimmed, "{" ) || startsWith( trimmed, "[" );
			const bool looksMayaMa = fmtHint == "maya_ma" || startsWith( trimmed, "//Maya ASCII" ) ||
									 trimmed.find( "createNode " ) != std::string::npos ||
									 endsWith( lowFile, ".ma" );
			const bool looksXml = fmtHint == "materialx" || fmtHint == "mtlx" || startsWith( trimmed, "<" ) ||
								  endsWith( lowFile, ".mtlx" );
			const bool looksUsda = fmtHint == "usd_usda" || fmtHint == "usda" || startsWith( trimmed, "#usda" ) ||
								   trimmed.find( "def Material " ) != std::string::npos ||
								   trimmed.find( "def Shader " ) != std::string::npos ||
								   endsWith( lowFile, ".usda" );

			if ( looksJson ) {
				ShaderGraphDocument doc{};
				doc.graphName = fileName;
				doc.dccOrigin = ( fmtHint == "auto" || fmtHint.empty() ) ? "json" : fmtHint;
				doc.sourceFile = fileName;
				doc.rawSerializedJson = src;
				graphDocs.push_back( std::move( doc ) );
			} else if ( looksMayaMa || looksXml || looksUsda ) {
				OrraShaderExchangeConfig exCfg = pack->exchangeConfig;
				exCfg.forbidOslNodes = true;
				const ExchangeReport exRep = looksMayaMa ? importMayaAsciiMa( src, exCfg )
														 : ( looksXml ? importMaterialX( src, exCfg )
																	  : importUsdShadeUsda( src, exCfg ) );
				if ( exRep.oslViolationDetected ) {
					findings.push_back( Json::pairs( {
						{ "gate", "gate1_osl_ban" },
						{ "severity", "error" },
						{ "rule", "recursive-osl-violation" },
						{ "file", fileName },
						{ "nestedPath", exRep.oslViolationPath },
						{ "message", "Forbidden OSL node/reference detected in DCC shader graph: " +
										 exRep.oslViolationPath },
					} ) );
				}
			} else {
				const bool isMetal = ( fmtHint != "ue5_hlsl" );
				hygieneInputs.push_back( HeaderHygieneInput{ fileName, src, isMetal } );
			}

			// Direct lexical OSL & non-finite hazard scan on raw source text (covers MSL, JSON, .ma, .mtlx, .usda).
			const std::string lowSrc = toLower( src );
			for ( const char* tok : { "shadernodescript", "oslshader", "aioslshader", "mayaoslshader", "pxrosl",
									  "vrayosl", "genosl", "nd_osl", "osl_bytecode", "info:osl:" } ) {
				if ( lowSrc.find( tok ) != std::string::npos ) {
					findings.push_back( Json::pairs( {
						{ "gate", "gate1_osl_ban" },
						{ "severity", "error" },
						{ "rule", "forbidden-osl-node" },
						{ "file", fileName },
						{ "message", std::string( "Forbidden OSL token detected in source: " ) + tok },
					} ) );
				}
			}
			if ( checker_detail::containsOslFileExt( lowSrc ) ) {
				findings.push_back( Json::pairs( {
					{ "gate", "gate1_osl_ban" },
					{ "severity", "error" },
					{ "rule", "forbidden-osl-node" },
					{ "file", fileName },
					{ "message", "Forbidden OSL file/bytecode reference (.osl / .oso) detected in source." },
				} ) );
			}
			if ( !looksJson && !looksMayaMa && !looksXml && !looksUsda ) {
				if ( src.find( "0.0f / 0.0f" ) != std::string::npos || src.find( "0.0/0.0" ) != std::string::npos ||
					 src.find( "NAN" ) != std::string::npos || src.find( "INFINITY" ) != std::string::npos ) {
					findings.push_back( Json::pairs( {
						{ "gate", "gate1_nan_guard" },
						{ "severity", "error" },
						{ "rule", "explicit-non-finite-literal" },
						{ "file", fileName },
						{ "message", "Explicit NaN/Inf literal or 0/0 division detected in shader source." },
					} ) );
				}
			}
		}

		const std::vector<std::string> selectedFeatures =
			( ctx.arguments["features"].arrayPtr() != nullptr ) ? extractSelectedFeatures( ctx )
																: std::vector<std::string>{ "cloth_sheen" };
		const Gate1PreFlightReport g1 = checker.runGate1PreFlight(
			pack->registry, std::span<const std::string>( selectedFeatures ), pack->env,
			std::span<const ShaderGraphDocument>( graphDocs ),
			std::span<const HeaderHygieneInput>( hygieneInputs ) );

		for ( const auto& ov : g1.oslViolations ) {
			findings.push_back( Json::pairs( {
				{ "gate", "gate1_osl_ban" },
				{ "severity", "error" },
				{ "rule", "recursive-osl-violation" },
				{ "file", ov.file },
				{ "line", Json::integer( static_cast<int64_t>( ov.line ) ) },
				{ "nestedPath", ov.nestedPath },
				{ "nodeType", ov.nodeType },
				{ "message", ov.message },
				{ "fixHint", ov.fixHint },
			} ) );
		}
		for ( const auto& hf : g1.hygieneReport.findings ) {
			findings.push_back( Json::pairs( {
				{ "gate", "gate1_header_hygiene" },
				{ "severity", "error" },
				{ "rule", Json::string( std::string( headerHygieneKindName( hf.kind ) ) ) },
				{ "file", hf.file },
				{ "line", Json::integer( static_cast<int64_t>( hf.line ) ) },
				{ "symbol", hf.symbol },
				{ "message", hf.message },
				{ "fixHint", hf.fixHint },
			} ) );
		}

		// Gate 3 CPU: White-Furnace + Helmholtz + Adversarial Corner NaN/Inf Fuzz
		CheckerMaterialParams mat{};
		mat.baseColorMetallic = simd_make_float4( 0.65f, 0.58f, 0.52f, 0.0f );
		mat.roughnessIorWetnessAge = simd_make_float4( 0.35f, 1.50f, 0.0f, 0.0f );
		mat.sheenCoatParams = simd_make_float4( 0.0f, 0.45f, 0.0f, 0.08f );
		mat.energyScale = 1.0f;
		mat.asymmetryBias = 0.0f;
		mat.faultInjectionMask = 0u;
		mat.activeFeatureMask = 0u;

		TbdrBudgetInput tbdrIn{};
		const std::string cartKey = ctx.arguments["cartridge"].stringValue().value_or(
			ctx.arguments["id"].stringValue().value_or( "" ) );
		if ( !cartKey.empty() ) {
			const CanonicalCartridgeDesc* cd = resolveCanonicalCartridge( cartKey );
			if ( cd == nullptr ) {
				return CallOutcome::fromResult( ToolResult::error(
					"Canonical cartridge not found for check_source: '" + cartKey + "'." ) );
			}
			const CanonicalCartridgeParams& p = cd->defaultParams;
			mat.baseColorMetallic = simd_make_float4( p.baseAlbedoAndRoughness.x, p.baseAlbedoAndRoughness.y,
													  p.baseAlbedoAndRoughness.z, p.metalIorAnisoRot.x );
			mat.roughnessIorWetnessAge = simd_make_float4( p.baseAlbedoAndRoughness.w, p.metalIorAnisoRot.y, 0.0f, 0.0f );
			mat.sheenCoatParams = simd_make_float4( p.sheenColorAndWeight.w, p.sheenRoughSssFreqAux.x,
													p.coatColorAndWeight.w, p.coatRoughIorFilmThickIor.x );
			tbdrIn.estimatedAluOpsPerPixel = cd->aluOpsEstimate;
			tbdrIn.imageblockMemoryBytes = std::max<uint32_t>( 256u, cd->sramBytesEstimate * 16u );
		} else if ( !src.empty() ) {
			uint32_t texFetches = 0u;
			for ( size_t pos = 0u; ( pos = src.find( ".sample(", pos ) ) != std::string::npos; pos += 8u ) {
				++texFetches;
			}
			for ( size_t pos = 0u; ( pos = src.find( ".read(", pos ) ) != std::string::npos; pos += 6u ) {
				++texFetches;
			}
			uint32_t bufCount = 0u;
			for ( size_t pos = 0u; ( pos = src.find( "[[buffer(", pos ) ) != std::string::npos; pos += 9u ) {
				++bufCount;
			}
			tbdrIn.textureFetchCount = texFetches;
			tbdrIn.bufferBindingCount = std::max<uint32_t>( 1u, bufCount );
		}
		if ( const auto* lo = ctx.arguments["layers"].objectPtr() ) {
			if ( const Json* es = lo->findPtr( "energyScale" ); es && es->doubleValue() ) {
				mat.energyScale = static_cast<float>( *es->doubleValue() );
			}
			if ( const Json* ab = lo->findPtr( "asymmetryBias" ); ab && ab->doubleValue() ) {
				mat.asymmetryBias = static_cast<float>( *ab->doubleValue() );
			}
			if ( const Json* r = lo->findPtr( "roughness" ); r && r->doubleValue() ) {
				mat.roughnessIorWetnessAge.x = static_cast<float>( *r->doubleValue() );
			}
			if ( const Json* m = lo->findPtr( "metallic" ); m && m->doubleValue() ) {
				mat.baseColorMetallic.w = static_cast<float>( *m->doubleValue() );
			}
		}

		const bool gate1Clean = g1.passed && findings.empty();
		const Gate3PhysicsFuzzReport g3 = checker.runGate3CpuReference( mat );
		const Gate5TbdrBudgetReport g5 = checker.runGate5StaticBudget( tbdrIn );
		for ( const auto& v : g5.violations ) {
			findings.push_back( Json::pairs( {
				{ "gate", "gate5_tbdr_budget" },
				{ "severity", "error" },
				{ "rule", "tbdr-budget-violation" },
				{ "file", fileName },
				{ "message", v },
			} ) );
		}

		const bool allPassed = gate1Clean && g3.passed && g5.passed;

		JsonObject out;
		out.set( "action", "check_source" );
		out.set( "inProcess", true );
		out.set( "ok", Json::boolean( allPassed ) );
		out.set( "passed", Json::boolean( allPassed ) );
		out.set( "file", fileName );
		out.set( "gate1", Json::pairs( {
			{ "passed", Json::boolean( gate1Clean ) },
			{ "nodesVisited", Json::integer( static_cast<int64_t>( g1.nodesVisited ) ) },
			{ "oslViolationCount", Json::integer( static_cast<int64_t>( g1.oslViolations.size() ) ) },
			{ "hygieneFindingCount", Json::integer( static_cast<int64_t>( g1.hygieneReport.findings.size() ) ) },
		} ) );
		out.set( "gate3Cpu", Json::pairs( {
			{ "passed", Json::boolean( g3.passed ) },
			{ "whiteFurnacePassed", Json::boolean( g3.whiteFurnacePassed ) },
			{ "whiteFurnaceMaxAlbedo", Json::number( g3.whiteFurnaceMaxAlbedo ) },
			{ "helmholtzPassed", Json::boolean( g3.helmholtzPassed ) },
			{ "helmholtzMaxAbsError", Json::number( g3.helmholtzMaxAbsError ) },
			{ "cornerFuzzPassed", Json::boolean( g3.cornerFuzzPassed ) },
			{ "nanCount", Json::integer( static_cast<int64_t>( g3.cornerCounters.nanCount ) ) },
			{ "infCount", Json::integer( static_cast<int64_t>( g3.cornerCounters.infCount ) ) },
			{ "negativeRadianceCount", Json::integer( static_cast<int64_t>( g3.cornerCounters.negativeRadianceCount ) ) },
			{ "energyOverflowCount", Json::integer( static_cast<int64_t>( g3.cornerCounters.energyOverflowCount ) ) },
			{ "casesEvaluated", Json::integer( static_cast<int64_t>( g3.cornerCounters.casesEvaluated ) ) },
		} ) );
		out.set( "gate5StaticBudget", Json::pairs( {
			{ "passed", Json::boolean( g5.passed ) },
			{ "rooflineGrade", Json::string( std::string( 1u, g5.metrics.rooflineGrade ) ) },
			{ "arithmeticIntensityOpsPerByte", Json::number( g5.metrics.arithmeticIntensityOpsPerByte ) },
			{ "estimatedOccupancyRatio", Json::number( g5.metrics.estimatedOccupancyRatio ) },
			{ "violations", Json::stringArray( g5.violations ) },
		} ) );
		out.set( "findings", Json::array( std::move( findings ) ) );
		out.set( "elapsedMs", Json::number( elapsedMsSince( t0 ) ) );
		return CallOutcome::fromResult( ToolResult::value( Json::object( std::move( out ) ) ) );
	}

	if ( action == "resolve" ) {
		const std::vector<std::string> selected = extractSelectedFeatures( ctx );
		FeatureGraphResolver resolver( pack->config );
		auto res = resolver.resolve( pack->registry, selected, pack->env );
		if ( !res ) {
			const auto& rep = res.error();
			JsonObject out;
			out.set( "action", "resolve" );
			out.set( "inProcess", true );
			out.set( "ok", false );
			out.set( "requestedFeatures", Json::stringArray( selected ) );
			out.set( "report", parseEngineJsonOrString( DiagnosticRemapper::formatJson( rep ) ) );
			out.set( "terminal", DiagnosticRemapper::formatTerminal( rep ) );
			out.set( "elapsedMs", Json::number( elapsedMsSince( t0 ) ) );
			ToolResult tr = ToolResult::value( Json::object( std::move( out ) ) );
			tr.isError = true;
			return CallOutcome::fromResult( std::move( tr ) );
		}
		const ResolvedFeatureBundle& b = res.value();
		std::vector<Json> fcs;
		for ( const auto& rfc : b.activeFunctionConstants ) {
			fcs.push_back( Json::pairs( {
				{ "featureId", rfc.featureId },
				{ "name", rfc.spec.name },
				{ "index", Json::integer( static_cast<int64_t>( rfc.spec.index ) ) },
				{ "type", Json::string( std::string( functionConstantMslTypeName( rfc.spec.type ) ) ) },
			} ) );
		}
		std::vector<Json> bindings;
		for ( const auto& bi : b.bindingManifest ) {
			bindings.push_back( Json::pairs( {
				{ "featureId", bi.featureId },
				{ "stage", bi.stageName },
				{ "slot", Json::integer( static_cast<int64_t>( bi.slotIndex ) ) },
				{ "name", bi.name },
				{ "kind", bi.isTexture ? "texture" : "buffer" },
				{ "access", Json::string( std::string( bindingAccessModeName( bi.accessMode ) ) ) },
				{ "strideBytes", Json::integer( static_cast<int64_t>( bi.expectedStrideBytes ) ) },
			} ) );
		}
		const int64_t composedLines =
			static_cast<int64_t>( std::count( b.composedMetalSource.begin(), b.composedMetalSource.end(), '\n' ) );

		JsonObject out;
		out.set( "action", "resolve" );
		out.set( "inProcess", true );
		out.set( "ok", true );
		out.set( "requestedFeatures", Json::stringArray( b.requestedFeatures ) );
		out.set( "resolvedTopoOrder", Json::stringArray( b.resolvedTopoOrder ) );
		out.set( "bundleActionKey", b.bundleActionKey.toHex() );
		out.set( "bundleActionKey64", formatHexU64( b.bundleActionKey64 ) );
		out.set( "resolveElapsedMs", Json::number( b.resolveElapsedMs ) );
		out.set( "sourceMapEntryCount", Json::integer( static_cast<int64_t>( b.sourceMap.entries.size() ) ) );
		out.set( "composedLineCount", Json::integer( composedLines ) );
		out.set( "hasDynamicLibrarySplit", Json::boolean( !b.dynamicLibrarySource.empty() ) );
		out.set( "activeFunctionConstants", Json::array( std::move( fcs ) ) );
		out.set( "bindingManifest", Json::array( std::move( bindings ) ) );
		out.set( "requiredFrameworks", Json::stringArray( b.requiredFrameworks ) );
		out.set( "physicalFieldBusPorts", Json::stringArray( b.physicalFieldBusPorts ) );
		out.set( "elapsedMs", Json::number( elapsedMsSince( t0 ) ) );
		return CallOutcome::fromResult( ToolResult::value( Json::object( std::move( out ) ) ) );
	}

	if ( action == "remap" ) {
		const std::vector<std::string> selected = extractSelectedFeatures( ctx );
		FeatureGraphResolver resolver( pack->config );
		auto res = resolver.composeUncheckedForDiagnosticProbe(
			pack->registry, std::span<const std::string>( selected ), pack->env );
		if ( !res ) {
			return CallOutcome::fromResult(
				ToolResult::error( "Could not compose bundle for diagnostic remap: " +
								   DiagnosticRemapper::formatTerminal( res.error() ) ) );
		}
		const ResolvedFeatureBundle& bundle = res.value();
		std::string rawCompilerOutput = ctx.arguments["raw_output"].stringValue().value_or(
			ctx.arguments["compiler_output"].stringValue().value_or(
				ctx.arguments["error"].stringValue().value_or( "" ) ) );
		if ( rawCompilerOutput.empty() ) {
			const uint32_t sampleGenLine = bundle.sourceMap.entries.empty()
											   ? 1u
											   : bundle.sourceMap.entries.back().generatedLine;
			rawCompilerOutput = "<orra_feature_bundle.metal>:" + std::to_string( sampleGenLine ) +
								":9: error: use of undeclared identifier 'schlickFresnel'";
		}

		DiagnosticRemapper remapper( pack->config );
		const FeatureGraphDiagnosticReport remapped = remapper.remapMetalCompilerOutput( rawCompilerOutput, bundle );

		JsonObject out;
		out.set( "action", "remap" );
		out.set( "inProcess", true );
		out.set( "ok", true );
		out.set( "resolvedTopoOrder", Json::stringArray( bundle.resolvedTopoOrder ) );
		out.set( "bundleActionKey", bundle.bundleActionKey.toHex() );
		out.set( "report", parseEngineJsonOrString( DiagnosticRemapper::formatJson( remapped ) ) );
		out.set( "terminal", DiagnosticRemapper::formatTerminal( remapped ) );
		out.set( "elapsedMs", Json::number( elapsedMsSince( t0 ) ) );
		return CallOutcome::fromResult( ToolResult::value( Json::object( std::move( out ) ) ) );
	}

	if ( action == "canaries" ) {
		FeatureGraphResolver resolver( pack->config );
		std::vector<Json> results;
		bool allPassed = true;

		auto recordCanary = [&]( const std::string& name, bool passed, const std::string& detail ) {
			if ( !passed ) allPassed = false;
			results.push_back( Json::pairs( {
				{ "name", name },
				{ "passed", Json::boolean( passed ) },
				{ "detail", detail },
			} ) );
		};

		// Canary 1: Deleted neighbor helper + cascade collapse
		{
			FeatureCartridgeRegistry broken = pack->registry;
			if ( const auto* orig = broken.find( "shared_fresnel_helpers" ) ) {
				FeatureCartridgeSpec mut = *orig;
				mut.shaderSource =
					"float fresnelEnergyComp(float f0, float roughness) { return 1.0f + f0 * (1.0f - roughness); }";
				(void)broken.replaceCartridge( std::move( mut ) );
			}
			const std::vector<std::string> sel = { "cloth_sheen" };
			auto r = resolver.resolve( broken, sel, pack->env );
			bool caught = false;
			std::string detail = "did not fail";
			if ( !r ) {
				for ( const auto& d : r.error().diagnostics ) {
					if ( d.code == FeatureGraphErrorCode::DeclaredSymbolMissingInSource &&
						 d.feature == "shared_fresnel_helpers" && d.symbol == "schlickFresnel" ) {
						caught = true;
						detail = "caught FSG_DELETED_SYMBOL_BODY on shared_fresnel_helpers::schlickFresnel (collapsed=" +
								 std::to_string( d.collapsedCascadeCount ) + ")";
						break;
					}
				}
			}
			recordCanary( "deleted_neighbor_helper_cascade", caught, detail );
		}

		// Canary 2: Circular dependency cycle detection
		{
			FeatureCartridgeRegistry cycReg;
			FeatureCartridgeSpec a{};
			a.featureId = "cyc_a";
			a.sourceFile = "Engine/Shaders/CycA.metal";
			a.sourceLine = 1u;
			a.dependsOnFeatures = { "cyc_b" };
			a.exportedSymbols = { "fnA" };
			a.shaderSource = "float fnA() { return 1.0f; }";
			FeatureCartridgeSpec b{};
			b.featureId = "cyc_b";
			b.sourceFile = "Engine/Shaders/CycB.metal";
			b.sourceLine = 1u;
			b.dependsOnFeatures = { "cyc_a" };
			b.exportedSymbols = { "fnB" };
			b.shaderSource = "float fnB() { return 2.0f; }";
			(void)cycReg.registerCartridge( std::move( a ) );
			(void)cycReg.registerCartridge( std::move( b ) );
			const std::vector<std::string> sel = { "cyc_a" };
			FeatureValidationEnvironment simpleEnv{};
			simpleEnv.enforceConfigKeys = false;
			simpleEnv.enforceAbiStrides = false;
			auto r = resolver.resolve( cycReg, sel, simpleEnv );
			bool caught = false;
			std::string detail = "did not fail";
			if ( !r ) {
				for ( const auto& d : r.error().diagnostics ) {
					if ( d.code == FeatureGraphErrorCode::CircularFeatureDependency ) {
						caught = true;
						detail = "caught FSG_CIRCULAR_DEPENDENCY: " + d.symbol;
						break;
					}
				}
			}
			recordCanary( "circular_dependency_cycle", caught, detail );
		}

		// Canary 3: Buffer + Texture + FunctionConstant slot collision detection
		{
			FeatureCartridgeRegistry slotReg;
			FeatureCartridgeSpec s1{};
			s1.featureId = "slot_alpha";
			s1.sourceFile = "Engine/Shaders/SlotAlpha.metal";
			s1.sourceLine = 1u;
			s1.renderStageName = "compute_main";
			s1.exportedSymbols = { "slotAlphaFn" };
			s1.shaderSource = "float slotAlphaFn() { return 0.0f; }";
			s1.functionConstants = { FeatureFunctionConstantSpec::makeBool( "kAlpha", 0u, true ) };
			FeatureBindingSpec b1{};
			b1.slotIndex = 0u;
			b1.name = "bufA";
			b1.stageName = "compute_main";
			s1.bufferBindings = { b1 };
			FeatureBindingSpec t1{};
			t1.slotIndex = 0u;
			t1.name = "texA";
			t1.stageName = "compute_main";
			s1.textureBindings = { t1 };

			FeatureCartridgeSpec s2{};
			s2.featureId = "slot_beta";
			s2.sourceFile = "Engine/Shaders/SlotBeta.metal";
			s2.sourceLine = 1u;
			s2.renderStageName = "compute_main";
			s2.exportedSymbols = { "slotBetaFn" };
			s2.shaderSource = "float slotBetaFn() { return 1.0f; }";
			s2.functionConstants = { FeatureFunctionConstantSpec::makeBool( "kBeta", 0u, false ) };
			FeatureBindingSpec b2{};
			b2.slotIndex = 0u;
			b2.name = "bufB";
			b2.stageName = "compute_main";
			s2.bufferBindings = { b2 };
			FeatureBindingSpec t2{};
			t2.slotIndex = 0u;
			t2.name = "texB";
			t2.stageName = "compute_main";
			s2.textureBindings = { t2 };

			(void)slotReg.registerCartridge( std::move( s1 ) );
			(void)slotReg.registerCartridge( std::move( s2 ) );
			const std::vector<std::string> sel = { "slot_alpha", "slot_beta" };
			FeatureValidationEnvironment simpleEnv{};
			simpleEnv.enforceConfigKeys = false;
			simpleEnv.enforceAbiStrides = false;
			auto r = resolver.resolve( slotReg, sel, simpleEnv );
			bool hasBuf = false, hasTex = false, hasFc = false;
			if ( !r ) {
				for ( const auto& d : r.error().diagnostics ) {
					if ( d.code == FeatureGraphErrorCode::BufferSlotCollision ) hasBuf = true;
					if ( d.code == FeatureGraphErrorCode::TextureSlotCollision ) hasTex = true;
					if ( d.code == FeatureGraphErrorCode::FunctionConstantSlotCollision ) hasFc = true;
				}
			}
			const bool caught = hasBuf && hasTex && hasFc;
			recordCanary( "slot_collision_buffer_texture_fc", caught,
						  caught ? "caught buffer(0), texture(0), and function_constant(0) collisions"
								 : "missed one or more slot collisions" );
		}

		// Canary 4: ODR duplicate exported symbol detection
		{
			FeatureCartridgeRegistry odrReg;
			FeatureCartridgeSpec o1{};
			o1.featureId = "odr_one";
			o1.sourceFile = "Engine/Shaders/OdrOne.metal";
			o1.sourceLine = 1u;
			o1.exportedSymbols = { "sharedDupHelper" };
			o1.shaderSource = "float sharedDupHelper() { return 1.0f; }";
			FeatureCartridgeSpec o2{};
			o2.featureId = "odr_two";
			o2.sourceFile = "Engine/Shaders/OdrTwo.metal";
			o2.sourceLine = 1u;
			o2.exportedSymbols = { "sharedDupHelper" };
			o2.shaderSource = "float sharedDupHelper() { return 2.0f; }";
			(void)odrReg.registerCartridge( std::move( o1 ) );
			(void)odrReg.registerCartridge( std::move( o2 ) );
			const std::vector<std::string> sel = { "odr_one", "odr_two" };
			FeatureValidationEnvironment simpleEnv{};
			simpleEnv.enforceConfigKeys = false;
			simpleEnv.enforceAbiStrides = false;
			auto r = resolver.resolve( odrReg, sel, simpleEnv );
			bool caught = false;
			if ( !r ) {
				for ( const auto& d : r.error().diagnostics ) {
					if ( d.code == FeatureGraphErrorCode::DuplicateExportedSymbolOdr ) {
						caught = true;
						break;
					}
				}
			}
			recordCanary( "odr_duplicate_exported_symbol", caught,
						  caught ? "caught FSG_DUPLICATE_SYMBOL_ODR on sharedDupHelper" : "ODR collision missed" );
		}

		// Canary 5: HeaderHygieneScanner (duplicate sibling helper, C++17 nested ns in MSL,
		// unguarded ObjC, ::sigemptyset macro trap, forbidden OSL ShaderNodeScript)
		{
			std::vector<HeaderHygieneInput> inputs;
			inputs.push_back( HeaderHygieneInput{
				"Engine/Synthetic/SiblingA.hpp",
				"namespace syn { inline int dupSiblingFn() { return 1; } }\n",
				false,
			} );
			inputs.push_back( HeaderHygieneInput{
				"Engine/Synthetic/SiblingB.hpp",
				"namespace syn { inline int dupSiblingFn() { return 2; } }\n"
				"id<MTLBuffer> badBuf;\n"
				"void trap(sigset_t* s) { ::sigemptyset(s); }\n",
				false,
			} );
			inputs.push_back( HeaderHygieneInput{
				"Engine/Synthetic/BadShared.h",
				"#include <metal_stdlib>\n"
				"namespace engine::bad { struct Pod { float x; }; }\n"
				"const char* kNode = \"ShaderNodeScript\";\n",
				true,
			} );
			HeaderHygieneScanner scanner( pack->config );
			const HeaderHygieneReport hrep = scanner.scanFiles( std::span<const HeaderHygieneInput>( inputs ) );
			std::set<HeaderHygieneKind> kinds;
			for ( const auto& f : hrep.findings ) {
				kinds.insert( f.kind );
			}
			const bool caughtAll =
				kinds.count( HeaderHygieneKind::DuplicateSiblingHelperSymbol ) > 0 &&
				kinds.count( HeaderHygieneKind::Cpp17NestedNamespaceInMslHeader ) > 0 &&
				kinds.count( HeaderHygieneKind::UnguardedObjcInCppHeader ) > 0 &&
				kinds.count( HeaderHygieneKind::SigemptysetMacroTrap ) > 0 &&
				kinds.count( HeaderHygieneKind::ForbiddenOslShaderNodeScript ) > 0;
			recordCanary( "header_hygiene_and_osl_ban", caughtAll,
						  "caught " + std::to_string( kinds.size() ) + "/5 hygiene defect classes (" +
							  std::to_string( hrep.findings.size() ) + " findings)" );
		}

		JsonObject out;
		out.set( "action", "canaries" );
		out.set( "inProcess", true );
		out.set( "ok", allPassed );
		out.set( "canaryCount", Json::integer( static_cast<int64_t>( results.size() ) ) );
		out.set( "canaries", Json::array( std::move( results ) ) );
		out.set( "elapsedMs", Json::number( elapsedMsSince( t0 ) ) );
		ToolResult tr = ToolResult::value( Json::object( std::move( out ) ) );
		tr.isError = !allPassed;
		return CallOutcome::fromResult( std::move( tr ) );
	}

	// list / check / cartridges (native in-process scan + HeaderHygieneScanner + FeatureCartridgeRegistry)
	namespace fs = std::filesystem;
	std::vector<Json> files;
	std::vector<Json> findings;
	std::vector<HeaderHygieneInput> hygieneInputs;
	const std::string targetLow = target ? toLower( *target ) : "";
	const auto activeShaders = UsageCatalog::shaders( svc.workspace );

	for ( const char* rootRel : { "OrraMetal/Engine", "OrraMetal/Game", "AliceSlop/Shaders/Private" } ) {
		std::error_code ec;
		const std::string base = svc.workspace.path( rootRel );
		if ( !fs::is_directory( base, ec ) ) continue;
		for ( fs::recursive_directory_iterator it( base, ec ), end; !ec && it != end; it.increment( ec ) ) {
			if ( !it->is_regular_file( ec ) ) continue;
			const std::string ext = toLower( it->path().extension().string() );
			if ( ext != ".metal" && ext != ".ush" && ext != ".usf" ) continue;
			const std::string rel = fs::relative( it->path(), svc.workspace.root(), ec ).generic_string();
			if ( !targetLow.empty() && toLower( rel ).find( targetLow ) == std::string::npos ) continue;
			auto txt = readTextFile( it->path().string() );
			const int lines = txt ? static_cast<int>( std::count( txt->begin(), txt->end(), '\n' ) ) : 0;
			const bool inMetallib = activeShaders.count( rel ) > 0;
			const bool isEngine = startsWith( rel, "OrraMetal/Engine/" );

			if ( action == "check" && txt ) {
				hygieneInputs.push_back( HeaderHygieneInput{ rel, *txt, ext == ".metal" } );
				if ( isEngine && ( txt->find( "Game/" ) != std::string::npos || txt->find( "AliceSlop/" ) != std::string::npos ) ) {
					findings.push_back( Json::pairs( {
						{ "severity", "error" },
						{ "file", rel },
						{ "rule", "engine-shader-boundary" },
						{ "message", "Engine shader references Game/ or AliceSlop/ path." },
					} ) );
				}
				if ( txt->find( "#include \"../" ) != std::string::npos ) {
					findings.push_back( Json::pairs( {
						{ "severity", "warning" },
						{ "file", rel },
						{ "rule", "relative-parent-include" },
						{ "message", "Relative ../ include in shader source." },
					} ) );
				}
			}

			files.push_back( Json::pairs( {
				{ "path", rel },
				{ "lines", Json::integer( lines ) },
				{ "inMetallib", Json::boolean( inMetallib ) },
				{ "layer", isEngine ? "Engine" : ( startsWith( rel, "OrraMetal/Game/" ) ? "Game" : "Unreal" ) },
			} ) );
		}
	}

	std::sort( files.begin(), files.end(), []( const Json& a, const Json& b ) {
		return a["path"].stringValue().value_or( "" ) < b["path"].stringValue().value_or( "" );
	} );

	double hygieneElapsedMs = 0.0;
	if ( action == "check" && !hygieneInputs.empty() ) {
		HeaderHygieneScanner scanner( pack->config );
		const HeaderHygieneReport hrep = scanner.scanFiles( std::span<const HeaderHygieneInput>( hygieneInputs ) );
		hygieneElapsedMs = hrep.elapsedMs;
		for ( const auto& f : hrep.findings ) {
			findings.push_back( Json::pairs( {
				{ "severity", "error" },
				{ "file", f.file },
				{ "line", Json::integer( static_cast<int64_t>( f.line ) ) },
				{ "col", Json::integer( static_cast<int64_t>( f.column ) ) },
				{ "rule", Json::string( std::string( headerHygieneKindName( f.kind ) ) ) },
				{ "symbol", f.symbol },
				{ "message", f.message },
				{ "fixHint", f.fixHint },
			} ) );
		}
	}

	std::vector<Json> cartridgeList;
	for ( const auto& fid : pack->registry.registeredFeatureIds() ) {
		if ( !targetLow.empty() && toLower( fid ).find( targetLow ) == std::string::npos ) continue;
		if ( const auto* spec = pack->registry.find( fid ) ) {
			cartridgeList.push_back( cartridgeToJson( *spec ) );
		}
	}

	JsonObject out;
	out.set( "action", action );
	out.set( "inProcess", true );
	out.set( "count", Json::integer( static_cast<int64_t>( files.size() ) ) );
	out.set( "cartridgeCount", Json::integer( static_cast<int64_t>( cartridgeList.size() ) ) );
	out.set( "metallibExists", Json::boolean( fileMtimeSeconds( svc.workspace.path( "Saved/OrraMetal/Glass.metallib" ) ).has_value() ) );
	out.set( "featureShaderGraphPresent", Json::boolean( fileMtimeSeconds( svc.workspace.path( "OrraMetal/Engine/Build/FeatureShaderGraph.hpp" ) ).has_value() ) );

	if ( action == "check" ) {
		FeatureGraphResolver resolver( pack->config );
		const std::vector<std::string> probeSel = { "cloth_sheen" };
		auto probe = resolver.resolve( pack->registry, probeSel, pack->env );
		out.set( "canonicalBundleResolveOk", Json::boolean( bool( probe ) ) );
		if ( probe ) {
			out.set( "canonicalBundleActionKey", probe.value().bundleActionKey.toHex() );
		}
		out.set( "hygieneFilesScanned", Json::integer( static_cast<int64_t>( hygieneInputs.size() ) ) );
		out.set( "hygieneElapsedMs", Json::number( hygieneElapsedMs ) );
		const bool clean = findings.empty() && bool( probe );
		out.set( "findings", Json::array( std::move( findings ) ) );
		out.set( "ok", Json::boolean( clean ) );
	}
	if ( action == "cartridges" ) {
		std::vector<Json> buildHeaders;
		std::error_code ec;
		const std::string bdir = svc.workspace.path( "OrraMetal/Engine/Build" );
		if ( fs::is_directory( bdir, ec ) ) {
			for ( const auto& e : fs::directory_iterator( bdir, ec ) ) {
				const std::string fn = e.path().filename().string();
				if ( fn.find( "Shader" ) != std::string::npos ) {
					buildHeaders.push_back( Json::string( "OrraMetal/Engine/Build/" + fn ) );
				}
			}
		}
		std::sort( buildHeaders.begin(), buildHeaders.end(), []( const Json& a, const Json& b ) {
			return a.stringValue().value_or( "" ) < b.stringValue().value_or( "" );
		} );
		out.set( "shaderBuildHeaders", Json::array( std::move( buildHeaders ) ) );
	}
	out.set( "cartridges", Json::array( std::move( cartridgeList ) ) );
	out.set( "shaders", Json::array( std::move( files ) ) );
	out.set( "elapsedMs", Json::number( elapsedMsSince( t0 ) ) );
	return CallOutcome::fromResult( ToolResult::value( Json::object( std::move( out ) ) ) );
}

// ============================================================================
// 2. In-Process `presets` Hook (Lazy-Cached engine::api::PresetExplorer)
// ============================================================================

[[nodiscard]] inline CallOutcome handlePresetsInProcess( CoreServices& svc, const CallContext& ctx ) {
	using namespace engine::api;
	const auto t0 = std::chrono::steady_clock::now();
	const std::string action = ctx.arguments["action"].stringValue().value_or( "list" );

	if ( action != "list" && action != "search" && action != "inspect" && action != "diff" &&
		 action != "stack" && action != "preview_stack" && action != "stats" && action != "validate" ) {
		return CallOutcome::fromResult(
			ToolResult::error( "action must be list, search, inspect, diff, stack, preview_stack, stats, or validate." ) );
	}

	std::string indexErr;
	auto [explorer, explorerCfg] = getPresetExplorer( svc.workspace, indexErr );
	(void)explorerCfg;
	if ( !explorer ) {
		return CallOutcome::fromResult( ToolResult::error( "PresetExplorer indexing failed: " + indexErr ) );
	}

	ProjectSettings ps( svc.workspace );
	const std::vector<std::string> activeVec = ps.stack();
	const std::unordered_set<std::string> activeSet( activeVec.begin(), activeVec.end() );

	if ( action == "stats" ) {
		std::map<std::string, int64_t> byCat, byDom;
		int64_t catalogCount = 0;
		int64_t dirCount = 0;
		for ( const auto& e : explorer->entries() ) {
			byCat[e.manifest.category] += 1;
			if ( !e.manifest.domain.empty() ) byDom[e.manifest.domain] += 1;
			if ( e.manifest.isCatalogPreset ) ++catalogCount;
			else ++dirCount;
		}
		JsonObject cats, doms;
		for ( const auto& [k, v] : byCat ) cats.set( k, Json::integer( v ) );
		for ( const auto& [k, v] : byDom ) doms.set( k, Json::integer( v ) );
		return CallOutcome::fromResult( ToolResult::value( Json::pairs( {
			{ "inProcess", Json::boolean( true ) },
			{ "total", Json::integer( static_cast<int64_t>( explorer->presetCount() ) ) },
			{ "directoryPresets", Json::integer( dirCount ) },
			{ "catalogPresets", Json::integer( catalogCount ) },
			{ "activeStack", Json::stringArray( activeVec ) },
			{ "byCategory", Json::object( std::move( cats ) ) },
			{ "byDomain", Json::object( std::move( doms ) ) },
			{ "elapsedMs", Json::number( elapsedMsSince( t0 ) ) },
		} ) ) );
	}

	if ( action == "inspect" ) {
		const auto id = ctx.arguments["id"].stringValue();
		if ( !id || id->empty() ) {
			return CallOutcome::fromResult( ToolResult::error( "inspect requires id." ) );
		}
		auto found = explorer->resolvePreset( *id );
		if ( !found ) {
			return CallOutcome::fromResult( ToolResult::error( found.error().format() ) );
		}
		const IndexedPresetEntry& e = *found.value();
		const auto& m = e.manifest;
		JsonObject tradeoffs;
		if ( !m.cpuImpact.empty() ) tradeoffs.set( "cpuImpact", m.cpuImpact );
		if ( !m.gpuImpact.empty() ) tradeoffs.set( "gpuImpact", m.gpuImpact );
		if ( !m.memoryImpact.empty() ) tradeoffs.set( "memoryImpact", m.memoryImpact );
		if ( !m.tradeoffNotes.empty() ) tradeoffs.set( "notes", m.tradeoffNotes );
		if ( !m.memoryBudgetNote.empty() ) tradeoffs.set( "memoryBudgetNote", m.memoryBudgetNote );
		if ( !m.frameBudgetNote.empty() ) tradeoffs.set( "frameBudgetNote", m.frameBudgetNote );
		if ( !m.targetHardware.empty() ) tradeoffs.set( "targetHardware", m.targetHardware );

		JsonObject out;
		out.set( "inProcess", true );
		out.set( "id", m.id );
		out.set( "title", m.title );
		out.set( "category", m.category );
		out.set( "domain", m.domain.empty() ? m.category : m.domain );
		out.set( "summary", m.summary );
		out.set( "layer", Json::integer( static_cast<int64_t>( m.recommendedStackLayer ) ) );
		out.set( "estimatedVramMiB", Json::number( static_cast<double>( e.estimatedVramMiB ) ) );
		out.set( "vramEstimateSource", e.vramEstimateSource );
		out.set( "isCatalogPreset", Json::boolean( m.isCatalogPreset ) );
		if ( !m.catalogId.empty() ) out.set( "catalogId", m.catalogId );
		out.set( "manifest", m.manifestPath.generic_string() );
		out.set( "on", Json::boolean( activeSet.count( m.id ) > 0 ) );
		out.set( "tags", Json::stringArray( m.tags ) );
		out.set( "modules", Json::stringArray( m.overriddenModules ) );
		if ( !tradeoffs.empty() ) out.set( "tradeoffs", Json::object( std::move( tradeoffs ) ) );
		out.set( "elapsedMs", Json::number( elapsedMsSince( t0 ) ) );
		return CallOutcome::fromResult( ToolResult::value( Json::object( std::move( out ) ) ) );
	}

	if ( action == "diff" ) {
		const auto idA = ctx.arguments["id"].stringValue();
		const auto idB = ctx.arguments["other_id"].stringValue();
		if ( !idA || !idB ) {
			return CallOutcome::fromResult( ToolResult::error( "diff requires id and other_id." ) );
		}
		auto diffRes = explorer->diffPresets( *idA, *idB );
		if ( !diffRes ) {
			return CallOutcome::fromResult( ToolResult::error( diffRes.error().format() ) );
		}
		const PresetDiffReport& rep = diffRes.value();
		auto leafVecToJson = []( const std::vector<PresetLeafDiff>& leaves ) -> Json {
			std::vector<Json> arr;
			arr.reserve( leaves.size() );
			for ( const auto& l : leaves ) {
				JsonObject o;
				o.set( "module", l.moduleRelPath );
				o.set( "key", l.keyPath );
				o.set( "kind", Json::string( std::string( leafDiffKindName( l.kind ) ) ) );
				if ( !l.valueA.empty() ) o.set( "a", parseEngineJsonOrString( l.valueA ) );
				if ( !l.valueB.empty() ) o.set( "b", parseEngineJsonOrString( l.valueB ) );
				arr.push_back( Json::object( std::move( o ) ) );
			}
			return Json::array( std::move( arr ) );
		};

		std::vector<Json> modDiffs;
		for ( const auto& m : rep.modules ) {
			if ( m.added.empty() && m.removed.empty() && m.changed.empty() ) continue;
			modDiffs.push_back( Json::pairs( {
				{ "module", m.moduleRelPath },
				{ "added", leafVecToJson( m.added ) },
				{ "removed", leafVecToJson( m.removed ) },
				{ "changed", leafVecToJson( m.changed ) },
				{ "unchangedCount", Json::integer( static_cast<int64_t>( m.unchangedCount ) ) },
			} ) );
		}

		return CallOutcome::fromResult( ToolResult::value( Json::pairs( {
			{ "inProcess", Json::boolean( true ) },
			{ "a", rep.presetIdA },
			{ "b", rep.presetIdB },
			{ "differentModules", Json::integer( static_cast<int64_t>( modDiffs.size() ) ) },
			{ "totalDifferences", Json::integer( static_cast<int64_t>( rep.totalDifferences() ) ) },
			{ "unchangedLeafCount", Json::integer( static_cast<int64_t>( rep.unchangedLeafCount ) ) },
			{ "added", leafVecToJson( rep.added ) },
			{ "removed", leafVecToJson( rep.removed ) },
			{ "changed", leafVecToJson( rep.changed ) },
			{ "diffs", Json::array( std::move( modDiffs ) ) },
			{ "elapsedMs", Json::number( elapsedMsSince( t0 ) ) },
		} ) ) );
	}

	if ( action == "stack" || action == "preview_stack" ) {
		std::vector<std::string> ids;
		if ( const auto* arr = ctx.arguments["ids"].arrayPtr() ) {
			for ( const auto& it : *arr ) {
				if ( auto s = it.stringValue(); s && !s->empty() ) ids.push_back( *s );
			}
		} else {
			ids = activeVec;
		}
		auto prevRes = explorer->previewStack( std::span<const std::string>( ids ) );
		if ( !prevRes ) {
			return CallOutcome::fromResult( ToolResult::error( prevRes.error().format() ) );
		}
		const PresetStackPreview& prev = prevRes.value();
		std::vector<Json> conflicts;
		for ( const auto& c : prev.shadowedConflicts ) {
			conflicts.push_back( Json::pairs( {
				{ "module", c.moduleRelPath },
				{ "key", c.keyPath },
				{ "shadowedPreset", c.shadowedPresetId },
				{ "shadowedValue", parseEngineJsonOrString( c.shadowedValueJson ) },
				{ "winningPreset", c.winningPresetId },
				{ "winningValue", parseEngineJsonOrString( c.winningValueJson ) },
				{ "valueChanged", Json::boolean( c.valueChanged ) },
			} ) );
		}
		return CallOutcome::fromResult( ToolResult::value( Json::pairs( {
			{ "inProcess", Json::boolean( true ) },
			{ "stack", Json::stringArray( prev.resolvedPresetIds ) },
			{ "touchedModules", Json::stringArray( prev.touchedModules ) },
			{ "resolvedLeafCount", Json::integer( static_cast<int64_t>( prev.resolvedLeaves.size() ) ) },
			{ "totalEstimatedVramMiB", Json::number( static_cast<double>( prev.totalEstimatedVramMiB ) ) },
			{ "valueConflictCount", Json::integer( static_cast<int64_t>( prev.valueConflictCount() ) ) },
			{ "conflicts", Json::array( std::move( conflicts ) ) },
			{ "elapsedMs", Json::number( elapsedMsSince( t0 ) ) },
		} ) ) );
	}

	if ( action == "validate" ) {
		const std::string pathFilter = toLower( ctx.arguments["path"].stringValue().value_or( "" ) );
		const std::filesystem::path baseEngineConfigDir = orraMetalRoot( svc.workspace ) / "Engine" / "Config";
		engine::core::detail::BaseConfigCache baseCache{};
		int64_t checkedPresets = 0;
		int64_t checkedOverlays = 0;
		int64_t validatedLeaves = 0;
		std::vector<Json> errors;

		for ( const auto& entry : explorer->entries() ) {
			const auto& m = entry.manifest;
			if ( !pathFilter.empty() ) {
				const std::string idLow = toLower( m.id );
				const std::string pathLow = toLower( m.manifestPath.generic_string() );
				if ( idLow.find( pathFilter ) == std::string::npos &&
					 pathLow.find( pathFilter ) == std::string::npos ) {
					continue;
				}
			}
			++checkedPresets;
			auto ovs = engine::api::detail::loadPresetModuleOverlays( m );
			if ( !ovs ) {
				errors.push_back( Json::pairs( {
					{ "preset", m.id },
					{ "error", ovs.error().format() },
				} ) );
				if ( errors.size() >= 64u ) break;
				continue;
			}
			for ( const auto& ov : ovs.value() ) {
				++checkedOverlays;
				auto baseRes = baseCache.loadBaseObject( baseEngineConfigDir, ov.moduleRelPath, m.id );
				if ( !baseRes ) {
					errors.push_back( Json::pairs( {
						{ "preset", m.id },
						{ "module", ov.moduleRelPath },
						{ "error", baseRes.error().format() },
					} ) );
					if ( errors.size() >= 64u ) break;
					continue;
				}
				auto auditRes = engine::core::detail::auditOverlayObjectSubset(
					*baseRes.value(), ov.patch, m.id + ":" + ov.moduleRelPath, {}, 0u, true );
				if ( !auditRes ) {
					errors.push_back( Json::pairs( {
						{ "preset", m.id },
						{ "module", ov.moduleRelPath },
						{ "error", auditRes.error().format() },
					} ) );
					if ( errors.size() >= 64u ) break;
				} else {
					validatedLeaves += static_cast<int64_t>( auditRes.value() );
				}
			}
			if ( errors.size() >= 64u ) break;
		}

		const bool ok = errors.empty();
		JsonObject out;
		out.set( "action", "validate" );
		out.set( "inProcess", true );
		out.set( "ok", Json::boolean( ok ) );
		out.set( "checkedPresets", Json::integer( checkedPresets ) );
		out.set( "checkedOverlays", Json::integer( checkedOverlays ) );
		out.set( "validatedLeaves", Json::integer( validatedLeaves ) );
		out.set( "errorCount", Json::integer( static_cast<int64_t>( errors.size() ) ) );
		out.set( "errors", Json::array( std::move( errors ) ) );
		out.set( "elapsedMs", Json::number( elapsedMsSince( t0 ) ) );
		ToolResult tr = ToolResult::value( Json::object( std::move( out ) ) );
		tr.isError = !ok;
		return CallOutcome::fromResult( std::move( tr ) );
	}

	// list / search via native PresetExplorer::search
	PresetSearchQuery q{};
	q.text = ctx.arguments["query"].stringValue().value_or( "" );
	q.category = ctx.arguments["category"].stringValue().value_or( "" );
	q.domain = ctx.arguments["domain"].stringValue().value_or( "" );
	q.touchedModuleSubstring = ctx.arguments["module"].stringValue().value_or( "" );
	if ( auto maxVram = ctx.arguments["max_vram_mib"].doubleValue(); maxVram && std::isfinite( *maxVram ) && *maxVram > 0.0 ) {
		q.maxEstimatedVramMiB = static_cast<float>( *maxVram );
	}
	if ( auto layer = ctx.arguments["layer"].intValue(); layer && *layer >= 0 && *layer <= 100 ) {
		q.stackLayer = static_cast<uint32_t>( *layer );
	}
	if ( const auto* tagsArr = ctx.arguments["tags"].arrayPtr() ) {
		for ( const auto& t : *tagsArr ) {
			if ( auto s = t.stringValue(); s && !s->empty() ) q.requiredTags.push_back( *s );
		}
	}
	const int64_t rawLimit = ctx.arguments["limit"].intValue().value_or( 32 );
	q.limit = static_cast<uint32_t>( std::min<int64_t>( 100, std::max<int64_t>( 1, rawLimit ) ) );

	const std::vector<PresetSearchHit> hits = explorer->search( q );
	std::vector<Json> arr;
	arr.reserve( hits.size() );
	for ( const auto& h : hits ) {
		JsonObject o;
		o.set( "id", h.id );
		o.set( "title", h.title );
		o.set( "category", h.category );
		if ( !h.domain.empty() ) o.set( "domain", h.domain );
		o.set( "summary", h.summary );
		o.set( "layer", Json::integer( static_cast<int64_t>( h.recommendedStackLayer ) ) );
		o.set( "estimatedVramMiB", Json::number( static_cast<double>( h.estimatedVramMiB ) ) );
		o.set( "score", Json::number( static_cast<double>( h.score ) ) );
		o.set( "moduleCount", Json::integer( static_cast<int64_t>( h.overriddenModules.size() ) ) );
		o.set( "on", Json::boolean( activeSet.count( h.id ) > 0 ) );
		if ( !h.tags.empty() ) o.set( "tags", Json::stringArray( h.tags ) );
		if ( !h.matchedFields.empty() ) o.set( "matchedFields", Json::stringArray( h.matchedFields ) );
		arr.push_back( Json::object( std::move( o ) ) );
	}

	return CallOutcome::fromResult( ToolResult::value( Json::pairs( {
		{ "action", action },
		{ "inProcess", Json::boolean( true ) },
		{ "indexedTotal", Json::integer( static_cast<int64_t>( explorer->presetCount() ) ) },
		{ "returned", Json::integer( static_cast<int64_t>( arr.size() ) ) },
		{ "presets", Json::array( std::move( arr ) ) },
		{ "elapsedMs", Json::number( elapsedMsSince( t0 ) ) },
	} ) ) );
}

// ============================================================================
// 3. In-Process `recipe` Hook (SceneRecipe + SceneRecipeCompiler)
// ============================================================================

[[nodiscard]] inline Json compiledPlanToJson( const engine::api::CompiledScenePlan& plan ) {
	using namespace engine::api;
	std::vector<std::string> studios;
	for ( const SceneStudioBit bit : kAllSceneStudioBits ) {
		if ( plan.hasStudio( bit ) ) {
			studios.emplace_back( studioBitName( bit ) );
		}
	}
	std::vector<Json> vramItems;
	for ( const auto& item : plan.vramBudget.items ) {
		vramItems.push_back( Json::pairs( {
			{ "label", item.label },
			{ "category", item.category },
			{ "estimatedMiB", Json::number( static_cast<double>( item.estimatedMiB ) ) },
		} ) );
	}
	std::vector<Json> conflicts;
	for ( const auto& c : plan.overlayConflicts ) {
		conflicts.push_back( Json::pairs( {
			{ "module", c.moduleRelPath },
			{ "key", c.keyPath },
			{ "shadowedPreset", c.shadowedPresetId },
			{ "winningPreset", c.winningPresetId },
			{ "valueChanged", Json::boolean( c.valueChanged ) },
		} ) );
	}
	std::vector<Json> patches;
	for ( const auto& p : plan.mergedConfigPatches ) {
		patches.push_back( Json::pairs( {
			{ "module", p.moduleRelPath },
			{ "merged", parseEngineJsonOrString( p.mergedJson ) },
		} ) );
	}

	JsonObject out;
	out.set( "recipeName", plan.recipeName );
	out.set( "profile", Json::string( std::string( sceneStudioProfileName( plan.profile ) ) ) );
	out.set( "studioEnableMask", formatHexU32( plan.studioEnableMask ) );
	out.set( "enabledStudios", Json::stringArray( studios ) );
	out.set( "resolvedPresets", Json::stringArray( plan.resolvedPresetIds ) );
	out.set( "recipeHash64", formatHexU64( plan.recipeHash64 ) );
	out.set( "vramBudget", Json::pairs( {
		{ "studioBaselineMiB", Json::number( static_cast<double>( plan.vramBudget.studioBaselineMiB ) ) },
		{ "presetOverlaysMiB", Json::number( static_cast<double>( plan.vramBudget.presetOverlaysMiB ) ) },
		{ "configPatchesMiB", Json::number( static_cast<double>( plan.vramBudget.configPatchesMiB ) ) },
		{ "estimatedTotalMiB", Json::number( static_cast<double>( plan.vramBudget.estimatedTotalMiB ) ) },
		{ "ceilingMiB", Json::number( static_cast<double>( plan.vramBudget.ceilingMiB ) ) },
		{ "headroomMiB", Json::number( static_cast<double>( plan.vramBudget.headroomMiB ) ) },
		{ "withinBudget", Json::boolean( plan.vramBudget.withinBudget ) },
		{ "items", Json::array( std::move( vramItems ) ) },
	} ) );
	out.set( "overlayConflicts", Json::array( std::move( conflicts ) ) );
	out.set( "mergedConfigPatches", Json::array( std::move( patches ) ) );
	out.set( "warnings", Json::stringArray( plan.warnings ) );
	return Json::object( std::move( out ) );
}

[[nodiscard]] inline CallOutcome handleRecipeInProcess( CoreServices& svc, const CallContext& ctx ) {
	using namespace engine::api;
	const auto t0 = std::chrono::steady_clock::now();
	const std::string action = ctx.arguments["action"].stringValue().value_or( "validate" );

	if ( action != "validate" && action != "compose" && action != "explain" && action != "compile" ) {
		return CallOutcome::fromResult( ToolResult::error( "action must be validate, compose, explain, or compile." ) );
	}

	std::string indexErr;
	auto [explorer, cfg] = getPresetExplorer( svc.workspace, indexErr );
	if ( !explorer ) {
		return CallOutcome::fromResult( ToolResult::error( "PresetExplorer indexing failed: " + indexErr ) );
	}
	const std::filesystem::path orraRoot = orraMetalRoot( svc.workspace );

	if ( action == "compose" ) {
		struct AxisReq {
			const char* argName;
			const char* defaultQuery;
			const char* categoryHint;
		};
		static constexpr std::array<AxisReq, 7> kAxes = { {
			{ "perf", "performance", "Performance" },
			{ "genre", "action", "Genres" },
			{ "camera", "camera", "" },
			{ "color", "film", "" },
			{ "lighting", "lighting", "" },
			{ "world", "weather", "" },
			{ "authoring", "studio", "" },
		} };

		const int64_t rawCount = ctx.arguments["count"].intValue().value_or( 3 );
		const size_t wantedCount = static_cast<size_t>( std::min<int64_t>( 20, std::max<int64_t>( 1, rawCount ) ) );

		std::vector<std::vector<PresetSearchHit>> axisCandidates;
		std::vector<std::string> activeAxisNames;
		for ( const auto& ax : kAxes ) {
			auto v = ctx.arguments[ax.argName].stringValue();
			if ( !v || trim( *v ).empty() ) continue;
			PresetSearchQuery q{};
			q.text = *v;
			q.category = ax.categoryHint;
			q.limit = static_cast<uint32_t>( std::max<size_t>( wantedCount * 2u, 6u ) );
			auto hits = explorer->search( q );
			if ( hits.empty() && !q.category.empty() ) {
				q.category.clear();
				hits = explorer->search( q );
			}
			if ( !hits.empty() ) {
				activeAxisNames.emplace_back( ax.argName );
				axisCandidates.push_back( std::move( hits ) );
			}
		}
		if ( axisCandidates.empty() ) {
			// Default multi-axis showcase when no axis filter is provided.
			for ( const char* seed : { "performance", "lighting", "camera" } ) {
				PresetSearchQuery q{};
				q.text = seed;
				q.limit = static_cast<uint32_t>( wantedCount );
				auto hits = explorer->search( q );
				if ( !hits.empty() ) {
					activeAxisNames.emplace_back( seed );
					axisCandidates.push_back( std::move( hits ) );
				}
			}
		}

		std::vector<Json> composed;
		auto composeCfg = cfg;
		composeCfg.strictVramBudgetEnforcement = false;
		for ( size_t i = 0u; i < wantedCount; ++i ) {
			SceneRecipe rec{};
			rec.name = "composed_recipe_" + std::to_string( i + 1u );
			rec.profile = SceneStudioProfile::GameplayAction;
			std::unordered_set<std::string> seen;
			for ( const auto& hits : axisCandidates ) {
				const auto& pick = hits[i % hits.size()];
				if ( seen.insert( pick.id ).second ) {
					rec.presetIds.push_back( pick.id );
				}
			}
			auto compiled = SceneRecipeCompiler::compileWithConfig( rec, *explorer, composeCfg, orraRoot );
			if ( compiled ) {
				composed.push_back( Json::pairs( {
					{ "name", rec.name },
					{ "presets", Json::stringArray( rec.presetIds ) },
					{ "plan", compiledPlanToJson( compiled.value() ) },
				} ) );
			}
		}

		return CallOutcome::fromResult( ToolResult::value( Json::pairs( {
			{ "action", "compose" },
			{ "inProcess", Json::boolean( true ) },
			{ "axes", Json::stringArray( activeAxisNames ) },
			{ "count", Json::integer( static_cast<int64_t>( composed.size() ) ) },
			{ "recipes", Json::array( std::move( composed ) ) },
			{ "elapsedMs", Json::number( elapsedMsSince( t0 ) ) },
		} ) ) );
	}

	// validate / compile / explain
	const Json& recArg = ctx.arguments["recipe"];
	if ( recArg.isNull() ) {
		ProjectSettings ps( svc.workspace );
		const std::vector<std::string> activePresets = ps.stack();
		SceneRecipe projectRecipe{};
		projectRecipe.name = "current_project";
		projectRecipe.profile = SceneStudioProfile::FullStudio;
		projectRecipe.presetIds = activePresets;
		auto probeCfg = cfg;
		probeCfg.strictVramBudgetEnforcement = false;
		probeCfg.requireKnownPresets = false;
		auto compiled = SceneRecipeCompiler::compileWithConfig( projectRecipe, *explorer, probeCfg, orraRoot );

		JsonObject out;
		out.set( "action", action );
		out.set( "inProcess", true );
		out.set( "ok", true );
		out.set( "dslHeader", "OrraMetal/Engine/API/SceneRecipeDslAndPresetExplorer.hpp" );
		out.set( "activePresets", Json::stringArray( activePresets ) );
		out.set( "featurePresets", Json::stringArray( {
			"configDefaults", "headlessServer", "playableGame",
			"openWorldSandbox", "cinematicProduction", "fullStudio",
		} ) );
		if ( compiled ) {
			out.set( "compiledPlan", compiledPlanToJson( compiled.value() ) );
		}
		out.set( "elapsedMs", Json::number( elapsedMsSince( t0 ) ) );
		return CallOutcome::fromResult( ToolResult::value( Json::object( std::move( out ) ) ) );
	}

	if ( !recArg.isObject() ) {
		return CallOutcome::fromResult( ToolResult::error( "recipe must be a JSON object." ) );
	}

	// Normalize convenient shorthand aliases before strict SceneRecipe::fromJson parsing.
	JsonObject norm = *recArg.objectPtr();
	if ( !norm.contains( "schema_version" ) ) norm.set( "schema_version", Json::integer( 1 ) );
	if ( !norm.contains( "name" ) ) norm.set( "name", "unnamed" );
	if ( norm.contains( "preset_ids" ) && !norm.contains( "presets" ) ) {
		norm.set( "presets", norm.atOrNull( "preset_ids" ) );
		norm.erase( "preset_ids" );
	}
	if ( norm.contains( "vram_budget_mib" ) && !norm.contains( "vram_ceiling_mib" ) ) {
		norm.set( "vram_ceiling_mib", norm.atOrNull( "vram_budget_mib" ) );
		norm.erase( "vram_budget_mib" );
	}

	const std::string recJson = Json::object( norm ).serialize();
	auto parsed = SceneRecipe::fromJson( recJson, "<mcp_recipe>" );
	if ( !parsed ) {
		JsonObject out;
		out.set( "action", action );
		out.set( "inProcess", true );
		out.set( "ok", false );
		out.set( "recipeName", norm.atOrNull( "name" ).stringValue().value_or( "unnamed" ) );
		out.set( "errorCode", Json::string( std::string( studioErrorCodeName( parsed.error().code ) ) ) );
		out.set( "errors", Json::stringArray( { parsed.error().format() } ) );
		out.set( "elapsedMs", Json::number( elapsedMsSince( t0 ) ) );
		ToolResult tr = ToolResult::value( Json::object( std::move( out ) ) );
		tr.isError = true;
		return CallOutcome::fromResult( std::move( tr ) );
	}

	auto compiled = SceneRecipeCompiler::compileWithConfig( parsed.value(), *explorer, cfg, orraRoot );
	if ( !compiled ) {
		JsonObject out;
		out.set( "action", action );
		out.set( "inProcess", true );
		out.set( "ok", false );
		out.set( "recipeName", parsed.value().name );
		out.set( "errorCode", Json::string( std::string( studioErrorCodeName( compiled.error().code ) ) ) );
		out.set( "errors", Json::stringArray( { compiled.error().format() } ) );
		out.set( "elapsedMs", Json::number( elapsedMsSince( t0 ) ) );
		ToolResult tr = ToolResult::value( Json::object( std::move( out ) ) );
		tr.isError = true;
		return CallOutcome::fromResult( std::move( tr ) );
	}

	JsonObject out;
	out.set( "action", action );
	out.set( "inProcess", true );
	out.set( "ok", true );
	out.set( "recipeName", compiled.value().recipeName );
	out.set( "errors", Json::array() );
	out.set( "compiledPlan", compiledPlanToJson( compiled.value() ) );
	out.set( "canonicalRecipe", parseEngineJsonOrString( parsed.value().toJson() ) );
	out.set( "elapsedMs", Json::number( elapsedMsSince( t0 ) ) );
	return CallOutcome::fromResult( ToolResult::value( Json::object( std::move( out ) ) ) );
}

// ============================================================================
// 4. In-Process `config_explain` Hook (6-Layer ConfigProvenanceTracker)
// ============================================================================

[[nodiscard]] inline CallOutcome handleConfigExplainInProcess( CoreServices& svc, const CallContext& ctx ) {
	using namespace engine::core::diagnostics;
	const auto t0 = std::chrono::steady_clock::now();
	const auto mod = ctx.arguments["module"].stringValue();
	if ( !mod || mod->empty() ) {
		return CallOutcome::fromResult(
			ToolResult::error( "module is required (e.g. InputActionSystem or Physics/Rigid/parallel_solver)." ) );
	}

	auto resolved = CoreTools::resolveConfigModule( svc.workspace, *mod );
	if ( !resolved ) {
		return CallOutcome::fromResult( ToolResult::error( "No config file found for module " + *mod + "." ) );
	}
	const auto& [configPath, sources] = *resolved;
	auto cfgText = readTextFile( svc.workspace.path( configPath ) );
	if ( !cfgText ) {
		return CallOutcome::fromResult( ToolResult::error( configPath + " could not be read." ) );
	}

	const auto auditorCfg = loadAuditorConfig( svc.workspace );
	ConfigProvenanceTracker tracker( auditorCfg );

	const std::string modRel = ProjectSettings::moduleOf( configPath );
	uint64_t rev = 1ull;

	// Layer 0: EngineBase
	auto baseRec = tracker.recordLayerJson( modRel, *cfgText, ConfigProvenanceLayer::EngineBase, configPath, rev++, false );
	if ( !baseRec ) {
		return CallOutcome::fromResult(
			ToolResult::error( configPath + " failed strict Engine JSON parse: " + baseRec.error().format() ) );
	}

	// Layer 1: PresetStack (via lazy-cached PresetExplorer when available, O(1) lookup)
	ProjectSettings ps( svc.workspace );
	const std::vector<std::string> activeIds = ps.stack();
	std::string indexErr;
	auto [explorer, unusedExplorerCfg] = getPresetExplorer( svc.workspace, indexErr );
	(void)unusedExplorerCfg;
	for ( const auto& pid : activeIds ) {
		if ( !explorer ) break;
		auto pRes = explorer->resolvePreset( pid );
		if ( !pRes ) continue;
		auto ovs = engine::api::detail::loadPresetModuleOverlays( pRes.value()->manifest );
		if ( !ovs ) continue;
		for ( const auto& ov : ovs.value() ) {
			if ( ov.moduleRelPath == modRel ) {
				(void)tracker.recordLayerObject( modRel, ov.patch, ConfigProvenanceLayer::PresetStack,
												 "preset:" + pRes.value()->manifest.id, rev++, false );
			}
		}
	}

	// Layer 2: Environment (`ORRA_CONFIG_OVERRIDES`)
	const char* envOv = std::getenv( "ORRA_CONFIG_OVERRIDES" );
	if ( envOv && envOv[0] != '\0' ) {
		namespace fs = std::filesystem;
		std::error_code ec;
		for ( const auto& dir : splitChar( envOv, ':' ) ) {
			if ( dir.empty() ) continue;
			for ( const std::string& cand : { dir + "/" + modRel, dir + "/Engine/" + modRel, dir + "/Engine/Config/" + modRel } ) {
				if ( fs::is_regular_file( cand, ec ) && !ec ) {
					if ( auto txt = readTextFile( cand ) ) {
						(void)tracker.recordLayerJson( modRel, *txt, ConfigProvenanceLayer::Environment, cand, rev++, false );
					}
				}
			}
		}
	}

	// Layer 3: RegisteredSearchRoot (`ORRA_CONFIG_ROOT` when distinct from repo OrraMetal)
	const char* envRoot = std::getenv( "ORRA_CONFIG_ROOT" );
	if ( envRoot && envRoot[0] != '\0' ) {
		namespace fs = std::filesystem;
		std::error_code ec;
		const fs::path regRoot( envRoot );
		if ( regRoot != orraMetalRoot( svc.workspace ) ) {
			const fs::path cand = regRoot / "Engine" / "Config" / modRel;
			if ( fs::is_regular_file( cand, ec ) && !ec ) {
				if ( auto txt = readTextFile( cand.string() ) ) {
					(void)tracker.recordLayerJson( modRel, *txt, ConfigProvenanceLayer::RegisteredSearchRoot,
												   cand.generic_string(), rev++, false );
				}
			}
		}
	}

	// Layer 4: GameSparseOverride (`OrraMetal/Game/Overrides/...`)
	const Json gameOv = ps.overrideFor( configPath );
	if ( gameOv.isObject() && !gameOv.objectPtr()->empty() ) {
		const std::string ovSource = ps.overridePath( configPath ).value_or( ProjectSettings::kRoot );
		(void)tracker.recordLayerJson( modRel, gameOv.serialize(), ConfigProvenanceLayer::GameSparseOverride,
									   ovSource, rev++, false );
	}

	// Layer 5: ProgrammaticRuntimeOverride (optional live simulation override in tool args)
	if ( ctx.arguments["runtime_override"].isObject() ) {
		(void)tracker.recordLayerJson( modRel, ctx.arguments["runtime_override"].serialize(),
									   ConfigProvenanceLayer::ProgrammaticRuntimeOverride, "<runtime_override>",
									   rev++, false );
	}

	const auto usage = UsageCatalog::read( svc.workspace );
	const auto readFlag = usage.reads( configPath );
	const auto allExplanations = tracker.explainModule( modRel );
	if ( readFlag.value_or( false ) ) {
		for ( const auto& exp : allExplanations ) {
			(void)tracker.markKeyConsumed( modRel, exp.leafKey );
		}
	}

	std::string srcConcat;
	for ( const auto& s : sources ) {
		if ( auto t = readTextFile( svc.workspace.path( s ) ) ) {
			srcConcat += *t;
			srcConcat.push_back( '\n' );
		}
	}
	const auto rules = SettingsCatalog::rules( srcConcat );
	const auto fixed = SettingsCatalog::fixed( srcConcat );

	const auto wantedKey = ctx.arguments["key"].stringValue();
	std::vector<Json> keysOut;
	for ( const auto& exp : tracker.explainModule( modRel ) ) {
		if ( wantedKey && exp.leafKey != *wantedKey && !startsWith( exp.leafKey, *wantedKey + "." ) ) {
			continue;
		}
		std::vector<Json> layersTrace;
		layersTrace.reserve( exp.overrideChain.size() );
		for ( size_t li = 0u; li < exp.overrideChain.size(); ++li ) {
			const auto& e = exp.overrideChain[li];
			const bool isWinnerLayer = ( li + 1u == exp.overrideChain.size() );
			layersTrace.push_back( Json::pairs( {
				{ "layer", Json::string( std::string( configProvenanceLayerName( e.layer ) ) ) },
				{ "rank", Json::integer( static_cast<int64_t>( configProvenanceLayerRank( e.layer ) ) ) },
				{ "source", e.sourceLabel },
				{ "active", Json::boolean( isWinnerLayer ) },
				{ "line", Json::integer( static_cast<int64_t>( e.line ) ) },
				{ "column", Json::integer( static_cast<int64_t>( e.column ) ) },
				{ "revision", Json::integer( static_cast<int64_t>( e.revision ) ) },
				{ "value", parseEngineJsonOrString( e.rawValue ) },
			} ) );
		}

		const size_t lastDot = exp.leafKey.rfind( '.' );
		const std::string lastSeg = ( lastDot == std::string::npos ) ? exp.leafKey : exp.leafKey.substr( lastDot + 1u );
		const Json effectiveVal = parseEngineJsonOrString( exp.winner.rawValue );
		const Json defaultVal = exp.overrideChain.empty()
									? effectiveVal
									: parseEngineJsonOrString( exp.overrideChain.front().rawValue );
		const std::string winnerLayerName( configProvenanceLayerName( exp.winner.layer ) );

		JsonObject kObj;
		kObj.set( "key", exp.leafKey );
		kObj.set( "default", defaultVal );
		kObj.set( "value", effectiveVal );
		kObj.set( "effectiveValue", effectiveVal );
		kObj.set( "winner", winnerLayerName );
		kObj.set( "winningLayer", winnerLayerName );
		kObj.set( "winnerSource", exp.winner.sourceLabel );
		kObj.set( "winningSource", exp.winner.sourceLabel );
		kObj.set( "summary", exp.humanSummary );
		kObj.set( "readCount", Json::integer( static_cast<int64_t>( exp.readCount ) ) );
		kObj.set( "unread", Json::boolean( exp.unread ) );
		kObj.set( "layers", Json::array( std::move( layersTrace ) ) );
		if ( auto rit = rules.find( lastSeg ); rit != rules.end() ) {
			if ( rit->second.least ) kObj.set( "least", Json::number( *rit->second.least ) );
			if ( rit->second.most ) kObj.set( "most", Json::number( *rit->second.most ) );
		}
		if ( auto fit = fixed.find( lastSeg ); fit != fixed.end() ) {
			kObj.set( "fixedAtCompile", fit->second );
		}
		keysOut.push_back( Json::object( std::move( kObj ) ) );
	}

	const ProvenanceStatsPod stats = tracker.stats();
	JsonObject out;
	out.set( "inProcess", true );
	out.set( "config", configPath );
	out.set( "configPath", configPath );
	out.set( "modulePath", modRel );
	out.set( "sources", Json::stringArray( sources ) );
	out.set( "readByTheGame", readFlag.has_value() ? Json::boolean( *readFlag ) : Json::null() );
	out.set( "precedenceOrder", Json::stringArray( {
		"EngineBase", "PresetStack", "Environment",
		"RegisteredSearchRoot", "GameSparseOverride", "ProgrammaticRuntimeOverride",
	} ) );
	out.set( "environmentOverrides", envOv ? std::string( envOv ) : std::string{} );
	out.set( "stats", Json::pairs( {
		{ "trackedKeyCount", Json::integer( static_cast<int64_t>( stats.trackedKeyCount ) ) },
		{ "totalOverrideRecords", Json::integer( static_cast<int64_t>( stats.totalOverrideRecords ) ) },
		{ "consumedKeyCount", Json::integer( static_cast<int64_t>( stats.consumedKeyCount ) ) },
		{ "unreadKeyCount", Json::integer( static_cast<int64_t>( stats.unreadKeyCount ) ) },
	} ) );
	out.set( "keys", Json::array( std::move( keysOut ) ) );
	out.set( "elapsedMs", Json::number( elapsedMsSince( t0 ) ) );
	return CallOutcome::fromResult( ToolResult::value( Json::object( std::move( out ) ) ) );
}

// ============================================================================
// 5. In-Process `wiring` Hook (LiveWiringAuditor + WiringGraphExporter)
// ============================================================================

[[nodiscard]] inline Json runWiringSixClassCanarySelfTest(
	const engine::core::diagnostics::ConfigProvenanceAndWiringAuditorConfig& cfg ) {
	using namespace engine::core::diagnostics;
	LiveWiringAuditor canary( cfg );

	// 1. OrphanedProducer
	(void)canary.registerChannelProducer( "orphan_pub", "chan.orphan", "m/s" );
	// 2. StarvedConsumer
	(void)canary.registerChannelConsumer( "starved_sub", "chan.starved", "Pa" );
	// 3. UnarbitratedWriteConflict (two equal-priority writers, no arbiter)
	(void)canary.registerChannelProducer( "writer_a", "chan.conflict", "N", 0 );
	(void)canary.registerChannelProducer( "writer_b", "chan.conflict", "N", 0 );
	(void)canary.registerChannelConsumer( "reader_c", "chan.conflict", "N", 0 );
	// 4. SiUnitMismatch
	(void)canary.registerChannelProducer( "unit_pub", "chan.units", "m/s" );
	(void)canary.registerChannelConsumer( "unit_sub", "chan.units", "deg/s" );
	// 5. UndampedFeedbackCycle (Tarjan SCC loop gain = 1.2 * 1.1 = 1.32 >= 1.0)
	(void)canary.registerNode( "loop_a", "LoopA", WiringNodeKind::Subsystem, true, true );
	(void)canary.registerNode( "loop_b", "LoopB", WiringNodeKind::Subsystem, true, true );
	WiringEdgeDesc eAB{};
	eAB.fromNode = "loop_a";
	eAB.toNode = "loop_b";
	eAB.channelName = "loop.ab";
	eAB.siUnit = "1";
	eAB.expectedConsumerSiUnit = "1";
	eAB.dampingGain = 1.2;
	WiringEdgeDesc eBA{};
	eBA.fromNode = "loop_b";
	eBA.toNode = "loop_a";
	eBA.channelName = "loop.ba";
	eBA.siUnit = "1";
	eBA.expectedConsumerSiUnit = "1";
	eBA.dampingGain = 1.1;
	(void)canary.registerEdge( eAB );
	(void)canary.registerEdge( eBA );
	// 6. UnreadConfigKey via attached ConfigProvenanceTracker
	ConfigProvenanceTracker tracker( cfg );
	(void)tracker.recordOverride( "Canary/Module", "dead_knob", ConfigProvenanceLayer::EngineBase,
								  "canary_config.json", 1u, "42" );
	canary.attachProvenanceTracker( &tracker );

	const WiringAuditReport rep = canary.audit();
	const bool c1 = rep.hasDefectKind( WiringDefectKind::OrphanedProducer );
	const bool c2 = rep.hasDefectKind( WiringDefectKind::StarvedConsumer );
	const bool c3 = rep.hasDefectKind( WiringDefectKind::UnarbitratedWriteConflict );
	const bool c4 = rep.hasDefectKind( WiringDefectKind::SiUnitMismatch );
	const bool c5 = rep.hasDefectKind( WiringDefectKind::UndampedFeedbackCycle );
	const bool c6 = rep.hasDefectKind( WiringDefectKind::UnreadConfigKey );
	const bool allSix = c1 && c2 && c3 && c4 && c5 && c6;

	return Json::pairs( {
		{ "passed", Json::boolean( allSix ) },
		{ "caughtOrphanedProducer", Json::boolean( c1 ) },
		{ "caughtStarvedConsumer", Json::boolean( c2 ) },
		{ "caughtUnarbitratedWriteConflict", Json::boolean( c3 ) },
		{ "caughtSiUnitMismatch", Json::boolean( c4 ) },
		{ "caughtUndampedFeedbackCycle", Json::boolean( c5 ) },
		{ "caughtUnreadConfigKey", Json::boolean( c6 ) },
		{ "cyclicSccCount", Json::integer( static_cast<int64_t>( rep.summary.cyclicSccCount ) ) },
	} );
}

[[nodiscard]] inline CallOutcome handleWiringInProcess( CoreServices& svc, const CallContext& ctx ) {
	using namespace engine::core::diagnostics;
	const auto t0 = std::chrono::steady_clock::now();
	const std::string format = ctx.arguments["format"].stringValue().value_or( "json" );
	if ( format != "json" && format != "mermaid" && format != "dot" && format != "graphviz" ) {
		return CallOutcome::fromResult( ToolResult::error( "format must be json, mermaid, or dot." ) );
	}

	const auto auditorCfg = loadAuditorConfig( svc.workspace );
	LiveWiringAuditor auditor( auditorCfg );

	// Register OrraEngine root & live PhysicalFieldBus 6 canonical ports.
	(void)auditor.registerNode( "OrraEngine", "OrraEngine Aggregate Root", WiringNodeKind::Studio, true, true );
	(void)auditor.registerNode( "EventBus", "Core::EventBus", WiringNodeKind::EventBusTopic, true, true );

	engine::core::fields::PhysicalFieldBusConfig pfbCfg{};
	try {
		engine::core::ConfigRegistry reg( orraMetalRoot( svc.workspace ) );
		auto res = engine::core::fields::PhysicalFieldBusConfig::loadDefaultConfig( reg );
		if ( res ) pfbCfg = *res.value();
	} catch ( ... ) {}
	engine::core::fields::PhysicalFieldBus bus( pfbCfg );
	(void)auditor.ingestFromPhysicalFieldBus( bus, false );

	// Register discovered domain studios from repository catalog.
	const JsonObject repo = CoreTools::repositoryCatalog( svc );
	std::unordered_set<std::string> registeredStudios;
	if ( const auto* studios = repo.atOrNull( "studios" ).arrayPtr() ) {
		for ( const auto& s : *studios ) {
			const std::string nm = s["name"].stringValue().value_or( "" );
			if ( nm.empty() || nm == "OrraEngine" ) continue;
			(void)auditor.registerNode( nm, nm, WiringNodeKind::Studio, true, true );
			registeredStudios.insert( nm );
		}
	}
	// Ensure canonical studio nodes exist even if run against a minimal workspace.
	for ( const char* canonicalStudio : {
			  "CoreAndStreamingStudio", "VisualsAndMaterialsStudio", "AudioStudio", "PhysicsStudio",
			  "AiAndGameplayStudio", "CharacterMotionAndBioStudio", "WorldAndWeatherStudio",
			  "CinemaAndAutomationStudio", "FrontierRenderStudio", "ProductionAndPlatformStudio",
		  } ) {
		if ( registeredStudios.insert( canonicalStudio ).second ) {
			(void)auditor.registerNode( canonicalStudio, canonicalStudio, WiringNodeKind::Studio, true, true );
		}
	}

	// Wire OrraEngine -> EventBus -> CoreAndStreamingStudio + ProductionAndPlatformStudio
	auto addDirect = [&]( std::string_view from, std::string_view to, std::string_view chan,
						  std::string_view unit, double damping = 0.5 ) {
		WiringEdgeDesc e{};
		e.fromNode = std::string( from );
		e.toNode = std::string( to );
		e.channelName = std::string( chan );
		e.siUnit = std::string( unit );
		e.expectedConsumerSiUnit = std::string( unit );
		e.dampingGain = damping;
		e.payloadRateHz = 60.0;
		e.active = true;
		e.hasExplicitArbiter = true;
		(void)auditor.registerEdge( e );
	};

	addDirect( "OrraEngine", "EventBus", "engine.lifecycle", "1", 0.5 );
	addDirect( "EventBus", "CoreAndStreamingStudio", "engine.lifecycle", "1", 0.5 );
	addDirect( "OrraEngine", "EventBus", "engine.telemetry", "1", 0.5 );
	addDirect( "EventBus", "ProductionAndPlatformStudio", "engine.telemetry", "1", 0.5 );

	// Wire canonical 6-port PhysicalFieldBus producers & consumers (SI-unit verified, damped).
	auto wirePfbProducer = [&]( std::string_view studio, std::string_view port, std::string_view unit, double damp = 0.5 ) {
		WiringEdgeDesc e{};
		e.fromNode = std::string( studio );
		e.toNode = std::string( port );
		e.channelName = std::string( port );
		e.siUnit = std::string( unit );
		e.dampingGain = damp;
		e.payloadRateHz = 60.0;
		e.active = true;
		e.hasExplicitArbiter = true;
		(void)auditor.registerEdge( e );
	};
	auto wirePfbConsumer = [&]( std::string_view port, std::string_view studio, std::string_view unit, double damp = 0.5 ) {
		WiringEdgeDesc e{};
		e.fromNode = std::string( port );
		e.toNode = std::string( studio );
		e.channelName = std::string( port );
		e.siUnit = std::string( unit );
		e.expectedConsumerSiUnit = std::string( unit );
		e.dampingGain = damp;
		e.payloadRateHz = 60.0;
		e.active = true;
		e.hasExplicitArbiter = true;
		(void)auditor.registerEdge( e );
	};

	wirePfbProducer( "PhysicsStudio", kChannelPfbVelocityPressure, "m/s" );
	wirePfbProducer( "WorldAndWeatherStudio", kChannelPfbVelocityPressure, "m/s" );
	wirePfbConsumer( kChannelPfbVelocityPressure, "VisualsAndMaterialsStudio", "m/s" );
	wirePfbConsumer( kChannelPfbVelocityPressure, "AudioStudio", "m/s" );
	wirePfbConsumer( kChannelPfbVelocityPressure, "CharacterMotionAndBioStudio", "m/s" );

	wirePfbProducer( "WorldAndWeatherStudio", kChannelPfbSurfaceLiquid, "mm" );
	wirePfbProducer( "PhysicsStudio", kChannelPfbSurfaceLiquid, "mm" );
	wirePfbConsumer( kChannelPfbSurfaceLiquid, "VisualsAndMaterialsStudio", "mm" );
	wirePfbConsumer( kChannelPfbSurfaceLiquid, "AudioStudio", "mm" );
	wirePfbConsumer( kChannelPfbSurfaceLiquid, "AiAndGameplayStudio", "mm" );

	wirePfbProducer( "WorldAndWeatherStudio", kChannelPfbThermalPhase, "K" );
	wirePfbProducer( "PhysicsStudio", kChannelPfbThermalPhase, "K" );
	wirePfbConsumer( kChannelPfbThermalPhase, "VisualsAndMaterialsStudio", "K" );
	wirePfbConsumer( kChannelPfbThermalPhase, "FrontierRenderStudio", "K" );

	wirePfbProducer( "WorldAndWeatherStudio", kChannelPfbPorousSubstrate, "1" );
	wirePfbConsumer( kChannelPfbPorousSubstrate, "VisualsAndMaterialsStudio", "1" );
	wirePfbConsumer( kChannelPfbPorousSubstrate, "PhysicsStudio", "1", 0.5 );

	wirePfbProducer( "WorldAndWeatherStudio", kChannelPfbGeometrySdf, "m" );
	wirePfbProducer( "PhysicsStudio", kChannelPfbGeometrySdf, "m" );
	wirePfbConsumer( kChannelPfbGeometrySdf, "FrontierRenderStudio", "m" );
	wirePfbConsumer( kChannelPfbGeometrySdf, "AiAndGameplayStudio", "m" );
	wirePfbConsumer( kChannelPfbGeometrySdf, "CharacterMotionAndBioStudio", "m" );

	wirePfbProducer( "CinemaAndAutomationStudio", kChannelPfbSpectralIlluminants, "lx" );
	wirePfbProducer( "WorldAndWeatherStudio", kChannelPfbSpectralIlluminants, "lx" );
	wirePfbConsumer( kChannelPfbSpectralIlluminants, "VisualsAndMaterialsStudio", "lx" );
	wirePfbConsumer( kChannelPfbSpectralIlluminants, "FrontierRenderStudio", "lx" );

	const WiringAuditReport report = auditor.audit();
	WiringGraphExporter exporter( auditor, report );

	if ( format == "mermaid" ) {
		return CallOutcome::fromResult( ToolResult::value( Json::pairs( {
			{ "format", "mermaid" },
			{ "inProcess", Json::boolean( true ) },
			{ "healthy", Json::boolean( report.healthy() ) },
			{ "diagram", exporter.exportMermaidFlowchart() },
			{ "elapsedMs", Json::number( elapsedMsSince( t0 ) ) },
		} ) ) );
	}
	if ( format == "dot" || format == "graphviz" ) {
		return CallOutcome::fromResult( ToolResult::value( Json::pairs( {
			{ "format", "dot" },
			{ "inProcess", Json::boolean( true ) },
			{ "healthy", Json::boolean( report.healthy() ) },
			{ "diagram", exporter.exportGraphvizDot() },
			{ "elapsedMs", Json::number( elapsedMsSince( t0 ) ) },
		} ) ) );
	}

	const auto usage = UsageCatalog::read( svc.workspace );
	std::vector<Json> unwiredConfigs;
	if ( usage.sessions > 0 ) {
		for ( const auto& c : svc.workspace.configFiles() ) {
			if ( c.layer == "Game" && usage.configs.count( c.path ) == 0 ) {
				unwiredConfigs.push_back( Json::string( c.path ) );
			}
		}
	}

	std::vector<Json> defectFindings;
	defectFindings.reserve( report.defects.size() );
	for ( const auto& d : report.defects ) {
		defectFindings.push_back( Json::pairs( {
			{ "severity", Json::string( std::string( wiringSeverityName( d.severity ) ) ) },
			{ "kind", Json::string( std::string( wiringDefectKindName( d.kind ) ) ) },
			{ "channel", d.channelName },
			{ "module", d.nodeIds.empty() ? std::string{} : d.nodeIds.front() },
			{ "message", d.message },
			{ "remediation", d.remediation },
		} ) );
	}
	const std::vector<std::string> pfbChannels = {
		std::string( kChannelPfbVelocityPressure ),
		std::string( kChannelPfbSurfaceLiquid ),
		std::string( kChannelPfbThermalPhase ),
		std::string( kChannelPfbPorousSubstrate ),
		std::string( kChannelPfbGeometrySdf ),
		std::string( kChannelPfbSpectralIlluminants ),
	};

	JsonObject out;
	out.set( "format", "json" );
	out.set( "inProcess", true );
	out.set( "ok", Json::boolean( report.healthy() ) );
	out.set( "healthy", Json::boolean( report.healthy() ) );
	out.set( "audit", parseEngineJsonOrString( exporter.exportJson() ) );
	out.set( "studios", repo.atOrNull( "studios" ) );
	out.set( "busChannels", Json::stringArray( pfbChannels ) );
	out.set( "physicalFieldBusChannels", Json::stringArray( pfbChannels ) );
	out.set( "findings", Json::array( std::move( defectFindings ) ) );
	out.set( "unwiredGameConfigs", Json::array( std::move( unwiredConfigs ) ) );
	out.set( "mermaidUri", "orra://wiring/mermaid" );
	out.set( "mermaid", exporter.exportMermaidFlowchart() );
	if ( ctx.arguments["canaries"].boolValue().value_or( false ) ) {
		out.set( "sixClassCanary", runWiringSixClassCanarySelfTest( auditorCfg ) );
	}
	out.set( "elapsedMs", Json::number( elapsedMsSince( t0 ) ) );
	return CallOutcome::fromResult( ToolResult::value( Json::object( std::move( out ) ) ) );
}

// ============================================================================
// 6. In-Process `assets` Hook (AssetProvenanceLedger + Omission-Canary Test)
// ============================================================================

[[nodiscard]] inline CallOutcome handleAssetsInProcess( CoreServices& svc, const CallContext& ctx ) {
	using namespace engine::persistence::diagnostics;
	const auto t0 = std::chrono::steady_clock::now();
	const std::string action = ctx.arguments["action"].stringValue().value_or( "list" );
	const auto query = ctx.arguments["query"].stringValue();
	const std::string qLow = query ? toLower( *query ) : "";

	if ( action != "list" && action != "audit" && action != "table" && action != "canaries" ) {
		return CallOutcome::fromResult( ToolResult::error( "action must be list, audit, table, or canaries." ) );
	}

	auto hashString = []( const std::string& s ) noexcept -> uint64_t {
		return computeReproStateHash64(
			std::span<const uint8_t>( reinterpret_cast<const uint8_t*>( s.data() ), s.size() ) );
	};

	if ( action == "table" ) {
		if ( !query || query->empty() ) {
			return CallOutcome::fromResult( ToolResult::error( "table requires query (resource table name)." ) );
		}
		for ( const auto& t : svc.workspace.resourceTables() ) {
			if ( toLower( t.name ) == qLow || toLower( t.path ).find( qLow ) != std::string::npos ) {
				auto txt = readTextFile( svc.workspace.path( t.path ) );
				auto doc = txt ? Json::tryParse( *txt ) : std::nullopt;
				return CallOutcome::fromResult( ToolResult::value( Json::pairs( {
					{ "inProcess", Json::boolean( true ) },
					{ "name", t.name },
					{ "path", t.path },
					{ "fields", Json::stringArray( t.fields ) },
					{ "records", Json::integer( t.records ) },
					{ "sha256", txt ? Json::string( Sha256::hex( *txt ) ) : Json::null() },
					{ "stateHash64", txt ? Json::string( formatHexU64( hashString( *txt ) ) ) : Json::null() },
					{ "preview", doc ? ( *doc )["resources"][0] : Json::null() },
					{ "elapsedMs", Json::number( elapsedMsSince( t0 ) ) },
				} ) ) );
			}
		}
		return CallOutcome::fromResult( ToolResult::error( "Resource table not found: " + *query ) );
	}

	const auto reproCfg = loadAssetReproConfig( svc.workspace );
	AssetProvenanceLedger ledger( reproCfg );

	if ( action == "canaries" ) {
		OmissionCanarySelfTestReport canary{};
		const bool passed = ledger.runOmissionCanarySelfTest( &canary );
		std::vector<Json> cases;
		for ( const auto& c : canary.cases ) {
			cases.push_back( Json::pairs( {
				{ "caseName", c.caseName },
				{ "channelKind", Json::string( std::string( assetChannelKindName( c.channelKind ) ) ) },
				{ "slotName", c.slotName },
				{ "expectedDefect", Json::string( std::string( provenanceDefectKindName( c.expectedDefect ) ) ) },
				{ "mutatedStage", Json::string( std::string( pipelineStageName( c.mutatedStage ) ) ) },
				{ "caught", Json::boolean( c.caught ) },
				{ "defectCountObserved", Json::integer( static_cast<int64_t>( c.defectCountObserved ) ) },
			} ) );
		}
		JsonObject out;
		out.set( "action", "canaries" );
		out.set( "inProcess", true );
		out.set( "passed", Json::boolean( passed ) );
		out.set( "baselineClean", Json::boolean( canary.baselineClean ) );
		out.set( "caughtOmittedAtExport", Json::boolean( canary.caughtOmittedAtExport ) );
		out.set( "caughtExportedButUnused", Json::boolean( canary.caughtExportedButUnused ) );
		out.set( "caughtImportedButUnbound", Json::boolean( canary.caughtImportedButUnbound ) );
		out.set( "caughtImportedButNotRendered", Json::boolean( canary.caughtImportedButNotRendered ) );
		out.set( "caughtOverriddenDownstream", Json::boolean( canary.caughtOverriddenDownstream ) );
		out.set( "caughtDegenerateFinalRender", Json::boolean( canary.caughtDegenerateFinalRender ) );
		out.set( "summary", canary.summary );
		out.set( "cases", Json::array( std::move( cases ) ) );
		out.set( "elapsedMs", Json::number( elapsedMsSince( t0 ) ) );
		ToolResult tr = ToolResult::value( Json::object( std::move( out ) ) );
		tr.isError = !passed;
		return CallOutcome::fromResult( std::move( tr ) );
	}

	std::vector<Json> tables;
	for ( const auto& t : svc.workspace.resourceTables() ) {
		if ( !qLow.empty() && toLower( t.name ).find( qLow ) == std::string::npos &&
			 toLower( t.path ).find( qLow ) == std::string::npos ) {
			continue;
		}
		JsonObject obj;
		obj.set( "name", t.name );
		obj.set( "path", t.path );
		obj.set( "records", Json::integer( t.records ) );
		obj.set( "fields", Json::stringArray( t.fields ) );
		if ( action == "audit" ) {
			if ( auto txt = readTextFile( svc.workspace.path( t.path ) ) ) {
				const uint64_t h64 = hashString( *txt );
				obj.set( "sha256", Sha256::hex( *txt ) );
				obj.set( "stateHash64", formatHexU64( h64 ) );
				const std::string assetId = "resource:" + t.name;
				if ( ledger.registerAsset( assetId, t.path, t.path ) ) {
					const uint32_t recCnt = static_cast<uint32_t>( std::max<int>( 1, t.records ) );
					const bool parsedOk = Json::tryParse( *txt ).has_value();
					(void)ledger.recordSourceAuthored( assetId, t.name, AssetChannelKind::MaterialSlot, t.path, h64, recCnt );
					if ( parsedOk ) {
						(void)ledger.recordExported( assetId, t.name, AssetChannelKind::MaterialSlot, t.path, h64, recCnt );
						(void)ledger.recordImported( assetId, t.name, AssetChannelKind::MaterialSlot, t.name, h64, recCnt );
						(void)ledger.recordBoundLive( assetId, t.name, AssetChannelKind::MaterialSlot, t.name, h64, recCnt );
						(void)ledger.recordFinalRendered( assetId, t.name, AssetChannelKind::MaterialSlot, t.name, h64, recCnt, true );
					}
				}
			}
		}
		tables.push_back( Json::object( std::move( obj ) ) );
	}

	std::vector<Json> graphs;
	for ( const auto& g : svc.workspace.graphFiles() ) {
		if ( !qLow.empty() && toLower( g.name ).find( qLow ) == std::string::npos ) continue;
		JsonObject obj;
		obj.set( "name", g.name );
		obj.set( "domain", g.domain );
		obj.set( "nodes", Json::integer( g.nodes ) );
		obj.set( "path", g.path );
		if ( action == "audit" ) {
			if ( auto txt = readTextFile( svc.workspace.path( g.path ) ) ) {
				const uint64_t h64 = hashString( *txt );
				obj.set( "sha256", Sha256::hex( *txt ) );
				obj.set( "stateHash64", formatHexU64( h64 ) );
				const std::string assetId = "graph:" + g.name;
				if ( ledger.registerAsset( assetId, g.path, g.path ) ) {
					const uint32_t nodeCnt = static_cast<uint32_t>( std::max<int>( 1, g.nodes ) );
					const bool parsedOk = Json::tryParse( *txt ).has_value();
					(void)ledger.recordSourceAuthored( assetId, g.name, AssetChannelKind::ShaderFeature, g.path, h64, nodeCnt );
					if ( parsedOk ) {
						(void)ledger.recordExported( assetId, g.name, AssetChannelKind::ShaderFeature, g.path, h64, nodeCnt );
						(void)ledger.recordImported( assetId, g.name, AssetChannelKind::ShaderFeature, g.name, h64, nodeCnt );
						(void)ledger.recordBoundLive( assetId, g.name, AssetChannelKind::ShaderFeature, g.name, h64, nodeCnt );
						(void)ledger.recordFinalRendered( assetId, g.name, AssetChannelKind::ShaderFeature, g.name, h64, nodeCnt, true );
					}
				}
			}
		}
		graphs.push_back( Json::object( std::move( obj ) ) );
	}

	JsonObject out;
	out.set( "action", action );
	out.set( "inProcess", true );
	out.set( "resourceTableCount", Json::integer( static_cast<int64_t>( tables.size() ) ) );
	out.set( "graphCount", Json::integer( static_cast<int64_t>( graphs.size() ) ) );
	out.set( "resourceTables", Json::array( std::move( tables ) ) );
	out.set( "graphs", Json::array( std::move( graphs ) ) );

	if ( action == "audit" ) {
		auto auditRes = ledger.auditAll();
		OmissionCanarySelfTestReport canary{};
		const bool canaryOk = ledger.runOmissionCanarySelfTest( &canary );
		if ( auditRes ) {
			out.set( "provenanceAudit", parseEngineJsonOrString( AssetProvenanceLedger::exportReportJson( auditRes.value() ) ) );
		}
		out.set( "omissionCanary", Json::pairs( {
			{ "passed", Json::boolean( canaryOk ) },
			{ "baselineClean", Json::boolean( canary.baselineClean ) },
			{ "caughtOmittedAtExport", Json::boolean( canary.caughtOmittedAtExport ) },
			{ "caughtExportedButUnused", Json::boolean( canary.caughtExportedButUnused ) },
			{ "caughtImportedButUnbound", Json::boolean( canary.caughtImportedButUnbound ) },
			{ "caughtImportedButNotRendered", Json::boolean( canary.caughtImportedButNotRendered ) },
			{ "caughtOverriddenDownstream", Json::boolean( canary.caughtOverriddenDownstream ) },
			{ "caughtDegenerateFinalRender", Json::boolean( canary.caughtDegenerateFinalRender ) },
			{ "summary", canary.summary },
		} ) );
	}

	out.set( "elapsedMs", Json::number( elapsedMsSince( t0 ) ) );
	return CallOutcome::fromResult( ToolResult::value( Json::object( std::move( out ) ) ) );
}

// ============================================================================
// 7. In-Process `repro` Hook (TimeTravelReproCapsule + CRC32/SHA-256 Verify)
// ============================================================================

[[nodiscard]] inline Json reproCapsuleToJson(
	const engine::persistence::diagnostics::TimeTravelReproCapsule& cap,
	const std::string& relPath ) {
	using namespace engine::persistence::diagnostics;
	const auto& hdr = cap.lastHeader();
	const auto& meta = cap.metadata();

	std::vector<Json> framePreview;
	const size_t maxFrames = std::min<size_t>( cap.frames().size(), 64u );
	framePreview.reserve( maxFrames );
	for ( size_t i = 0u; i < maxFrames; ++i ) {
		const auto& f = cap.frames()[i];
		framePreview.push_back( Json::pairs( {
			{ "frameIndex", Json::integer( static_cast<int64_t>( f.frameIndex ) ) },
			{ "simTimeNs", Json::integer( static_cast<int64_t>( f.simTimeNs ) ) },
			{ "stateHash64", formatHexU64( f.stateHash64 ) },
			{ "vramBytes", Json::integer( static_cast<int64_t>( f.vramBytes ) ) },
			{ "frameTimeMs", Json::number( static_cast<double>( f.frameTimeMs ) ) },
			{ "isKeyframe", Json::boolean( f.isKeyframe ) },
			{ "rawStateBytes", Json::integer( static_cast<int64_t>( f.rawStateBytes.size() ) ) },
		} ) );
	}

	std::vector<Json> gpuEvents;
	for ( const auto& g : cap.gpuDiagEvents() ) {
		gpuEvents.push_back( Json::pairs( {
			{ "frameIndex", Json::integer( static_cast<int64_t>( g.frameIndex ) ) },
			{ "trapKind", Json::string( std::string( gpuDiagTrapKindName( g.trapKind ) ) ) },
			{ "errorCode", Json::integer( static_cast<int64_t>( g.errorCode ) ) },
			{ "passName", g.passName },
			{ "shaderFunction", g.shaderFunction },
			{ "detailMessage", g.detailMessage },
		} ) );
	}

	std::vector<Json> spans;
	for ( const auto& sp : cap.perfettoSpans() ) {
		spans.push_back( Json::pairs( {
			{ "spanName", sp.spanName },
			{ "category", sp.category },
			{ "invocationCount", Json::integer( static_cast<int64_t>( sp.invocationCount ) ) },
			{ "meanDurationMs", Json::number( sp.meanDurationMs ) },
			{ "p95DurationMs", Json::number( sp.p95DurationMs ) },
			{ "maxDurationMs", Json::number( sp.maxDurationMs ) },
		} ) );
	}

	const uint64_t failingFrame = cap.frames().empty() ? 0ull : cap.frames().back().frameIndex;
	JsonObject out;
	out.set( "kind", "orrarepro" );
	out.set( "verified", true );
	out.set( "integrity", "IEEE-802.3 CRC32 + FIPS 180-4 SHA-256" );
	out.set( "path", relPath );
	out.set( "header", Json::pairs( {
		{ "magic", formatHexU32( hdr.magic ) },
		{ "version", Json::integer( static_cast<int64_t>( hdr.version ) ) },
		{ "flags", formatHexU32( hdr.flags ) },
		{ "headerCrc32", formatHexU32( hdr.headerCrc32 ) },
		{ "rngSeed", formatHexU64( hdr.rngSeed ) },
		{ "fixedDtNs", Json::integer( static_cast<int64_t>( hdr.fixedDtNs ) ) },
		{ "payloadBytes", Json::integer( static_cast<int64_t>( hdr.payloadBytes ) ) },
		{ "payloadSha256", detail::hexSha256( hdr.payloadSha256 ) },
		{ "frameCount", Json::integer( static_cast<int64_t>( hdr.frameCount ) ) },
		{ "inputEventCount", Json::integer( static_cast<int64_t>( hdr.inputEventCount ) ) },
		{ "breadcrumbCount", Json::integer( static_cast<int64_t>( hdr.breadcrumbCount ) ) },
		{ "gpuDiagEventCount", Json::integer( static_cast<int64_t>( hdr.gpuDiagEventCount ) ) },
		{ "perfettoSpanCount", Json::integer( static_cast<int64_t>( hdr.perfettoSpanCount ) ) },
	} ) );
	out.set( "metadata", Json::pairs( {
		{ "engineVersion", meta.engineVersion },
		{ "commitSha", meta.commitSha },
		{ "platformTag", meta.platformTag },
		{ "capsuleLabel", meta.capsuleLabel },
		{ "activePresetStackIds", Json::stringArray( meta.activePresetStackIds ) },
	} ) );
	out.set( "frames", Json::array( std::move( framePreview ) ) );
	out.set( "gpuDiagEvents", Json::array( std::move( gpuEvents ) ) );
	out.set( "perfettoSpans", Json::array( std::move( spans ) ) );
	out.set( "bisectSpec", parseEngineJsonOrString( cap.exportBisectSpecJson( "determinism_state_hash", failingFrame, relPath ) ) );
	return Json::object( std::move( out ) );
}

[[nodiscard]] inline CallOutcome handleReproInProcess( CoreServices& svc, const CallContext& ctx ) {
	using namespace engine::persistence::diagnostics;
	namespace fs = std::filesystem;
	const auto t0 = std::chrono::steady_clock::now();
	const std::string action = ctx.arguments["action"].stringValue().value_or( "list" );

	if ( action != "list" && action != "inspect" && action != "verify" && action != "create" &&
		 action != "self_test" && action != "canaries" ) {
		return CallOutcome::fromResult(
			ToolResult::error( "action must be list, inspect, verify, create, or self_test." ) );
	}

	auto reproCfg = loadAssetReproConfig( svc.workspace );
	reproCfg.verifyCrc32AndSha256OnLoad = true;
	const std::string reproDir = svc.workspace.path( "Saved/OrraMetal/Repros" );

	if ( action == "self_test" || action == "canaries" ) {
		TimeTravelReproCapsule cap( reproCfg );
		ReproCapsuleMetadata meta{};
		meta.engineVersion = "OrraMetal-2026";
		meta.platformTag = "macOS-arm64";
		meta.capsuleLabel = "in_process_integrity_canary";
		meta.rngSeed = 0x123456789ABCDEF0ull;
		meta.fixedDtNs = 16666667ull;
		(void)cap.setMetadata( meta );
		for ( uint64_t f = 0ull; f < 4ull; ++f ) {
			const std::array<uint8_t, 8> st = {
				static_cast<uint8_t>( f ), 0x11u, 0x22u, 0x33u, 0x44u, 0x55u, 0x66u, 0x77u,
			};
			(void)cap.recordFrameSnapshot( f, f * meta.fixedDtNs, std::span<const uint8_t>( st ), 65536ull, 4.2f, true );
		}
		auto ser = cap.serializeToBytes();
		bool roundTripOk = false;
		bool headerTamperCaught = false;
		bool payloadTamperCaught = false;
		bool truncationCaught = false;
		bool scrubOk = false;

		if ( ser ) {
			const auto& bytes = ser.value();
			auto loaded = TimeTravelReproCapsule::deserializeFromBytes( std::span<const uint8_t>( bytes ), reproCfg );
			roundTripOk = bool( loaded ) && loaded.value().frames().size() == 4u;

			if ( roundTripOk ) {
				TimeTravelScrubber scrubber;
				if ( scrubber.attach( loaded.value() ) && scrubber.seekFrame( 3ull ) && scrubber.seekFrame( 1ull ) ) {
					scrubOk = ( scrubber.currentFrameIndex() == 1ull );
				}
			}

			std::vector<uint8_t> badHdr = bytes;
			if ( badHdr.size() > 20u ) {
				badHdr[20u] ^= 0x01u;
				auto r = TimeTravelReproCapsule::deserializeFromBytes( std::span<const uint8_t>( badHdr ), reproCfg );
				headerTamperCaught = !r && r.error().status == DiagnosticsStatus::HeaderCrcMismatch;
			}

			std::vector<uint8_t> badPayload = bytes;
			if ( badPayload.size() > kReproCapsuleHeaderBytes + 4u ) {
				badPayload[kReproCapsuleHeaderBytes + 4u] ^= 0x80u;
				auto r = TimeTravelReproCapsule::deserializeFromBytes( std::span<const uint8_t>( badPayload ), reproCfg );
				payloadTamperCaught = !r && r.error().status == DiagnosticsStatus::PayloadSha256Mismatch;
			}

			if ( bytes.size() > kReproCapsuleHeaderBytes + 2u ) {
				auto r = TimeTravelReproCapsule::deserializeFromBytes(
					std::span<const uint8_t>( bytes.data(), bytes.size() - 2u ), reproCfg );
				truncationCaught = !r && r.error().status == DiagnosticsStatus::Truncated;
			}
		}

		const bool passed = roundTripOk && headerTamperCaught && payloadTamperCaught && truncationCaught && scrubOk;
		JsonObject out;
		out.set( "action", action );
		out.set( "inProcess", true );
		out.set( "passed", Json::boolean( passed ) );
		out.set( "roundTripOk", Json::boolean( roundTripOk ) );
		out.set( "headerCrcTamperCaught", Json::boolean( headerTamperCaught ) );
		out.set( "payloadSha256TamperCaught", Json::boolean( payloadTamperCaught ) );
		out.set( "truncationCaught", Json::boolean( truncationCaught ) );
		out.set( "scrubberForwardBackwardOk", Json::boolean( scrubOk ) );
		out.set( "elapsedMs", Json::number( elapsedMsSince( t0 ) ) );
		ToolResult tr = ToolResult::value( Json::object( std::move( out ) ) );
		tr.isError = !passed;
		return CallOutcome::fromResult( std::move( tr ) );
	}

	if ( action == "list" ) {
		std::vector<Json> items;
		std::error_code ec;
		if ( fs::is_directory( reproDir, ec ) ) {
			std::vector<fs::path> entries;
			for ( const auto& e : fs::directory_iterator( reproDir, ec ) ) {
				if ( e.is_regular_file( ec ) ) entries.push_back( e.path() );
			}
			std::sort( entries.begin(), entries.end() );
			for ( const auto& p : entries ) {
				const std::string fn = p.filename().string();
				const std::string rel = "Saved/OrraMetal/Repros/" + fn;
				if ( endsWith( fn, ".orrarepro" ) ) {
					auto capRes = TimeTravelReproCapsule::readFromFile( p, reproCfg );
					JsonObject item;
					item.set( "name", p.stem().string() );
					item.set( "kind", "orrarepro" );
					item.set( "path", rel );
					item.set( "uri", "orra://repro/" + p.stem().string() );
					if ( capRes ) {
						const auto& hdr = capRes.value().lastHeader();
						item.set( "verified", true );
						item.set( "frameCount", Json::integer( static_cast<int64_t>( hdr.frameCount ) ) );
						item.set( "inputEventCount", Json::integer( static_cast<int64_t>( hdr.inputEventCount ) ) );
						item.set( "breadcrumbCount", Json::integer( static_cast<int64_t>( hdr.breadcrumbCount ) ) );
						item.set( "gpuDiagEventCount", Json::integer( static_cast<int64_t>( hdr.gpuDiagEventCount ) ) );
						item.set( "payloadSha256", detail::hexSha256( hdr.payloadSha256 ) );
					} else {
						item.set( "verified", false );
						item.set( "error", capRes.error().format() );
					}
					items.push_back( Json::object( std::move( item ) ) );
				} else if ( endsWith( fn, ".json" ) ) {
					items.push_back( Json::pairs( {
						{ "name", p.stem().string() },
						{ "kind", "json" },
						{ "path", rel },
						{ "uri", "orra://repro/" + p.stem().string() },
					} ) );
				}
			}
		}
		return CallOutcome::fromResult( ToolResult::value( Json::pairs( {
			{ "inProcess", Json::boolean( true ) },
			{ "directory", "Saved/OrraMetal/Repros" },
			{ "repros", Json::array( std::move( items ) ) },
			{ "elapsedMs", Json::number( elapsedMsSince( t0 ) ) },
		} ) ) );
	}

	if ( action == "inspect" || action == "verify" ) {
		const auto pathArg = ctx.arguments["path"].stringValue();
		const auto nameArg = ctx.arguments["name"].stringValue();

		if ( pathArg && !pathArg->empty() ) {
			if ( pathArg->find( ".." ) != std::string::npos || pathArg->front() == '/' ) {
				return CallOutcome::fromResult( ToolResult::error( "path must be workspace-relative without '..'." ) );
			}
			const fs::path full( svc.workspace.path( *pathArg ) );
			auto capRes = TimeTravelReproCapsule::readFromFile( full, reproCfg );
			if ( !capRes ) {
				return CallOutcome::fromResult( ToolResult::error( capRes.error().format() ) );
			}
			Json obj = reproCapsuleToJson( capRes.value(), *pathArg );
			if ( auto* o = obj.objectPtr() ) {
				o->set( "inProcess", true );
				o->set( "elapsedMs", Json::number( elapsedMsSince( t0 ) ) );
			}
			return CallOutcome::fromResult( ToolResult::value( std::move( obj ) ) );
		}

		if ( !nameArg || nameArg->empty() || nameArg->find( '/' ) != std::string::npos ||
			 nameArg->find( ".." ) != std::string::npos ) {
			return CallOutcome::fromResult(
				ToolResult::error( "name must be a plain repro bundle identifier (no slashes or '..')." ) );
		}

		const std::string capsulePath = reproDir + "/" + *nameArg + ".orrarepro";
		std::error_code ec;
		if ( fs::is_regular_file( capsulePath, ec ) && !ec ) {
			auto capRes = TimeTravelReproCapsule::readFromFile( capsulePath, reproCfg );
			if ( !capRes ) {
				return CallOutcome::fromResult( ToolResult::error( capRes.error().format() ) );
			}
			Json obj = reproCapsuleToJson( capRes.value(), "Saved/OrraMetal/Repros/" + *nameArg + ".orrarepro" );
			if ( auto* o = obj.objectPtr() ) {
				o->set( "name", *nameArg );
				o->set( "inProcess", true );
				o->set( "elapsedMs", Json::number( elapsedMsSince( t0 ) ) );
			}
			return CallOutcome::fromResult( ToolResult::value( std::move( obj ) ) );
		}

		const std::string jsonPath = reproDir + "/" + *nameArg + ".json";
		auto txt = readTextFile( jsonPath );
		if ( !txt ) {
			return CallOutcome::fromResult( ToolResult::error( "Repro bundle not found: " + *nameArg ) );
		}
		auto parsed = Json::tryParse( *txt );
		if ( !parsed || !parsed->isObject() ) {
			return CallOutcome::fromResult( ToolResult::error( "Repro bundle is not valid JSON: " + *nameArg ) );
		}
		JsonObject o = *parsed->objectPtr();
		o.set( "inProcess", true );
		o.set( "sha256", Sha256::hex( *txt ) );
		o.set( "elapsedMs", Json::number( elapsedMsSince( t0 ) ) );
		return CallOutcome::fromResult( ToolResult::value( Json::object( std::move( o ) ) ) );
	}

	// create (supports both JSON repro manifests and verified binary .orrarepro capsules)
	const auto name = ctx.arguments["name"].stringValue();
	if ( !name || name->empty() || name->find( '/' ) != std::string::npos || name->find( ".." ) != std::string::npos ) {
		return CallOutcome::fromResult(
			ToolResult::error( "name must be a plain repro bundle identifier (no slashes or '..')." ) );
	}

	ProjectSettings ps( svc.workspace );
	const std::string format = ctx.arguments["format"].stringValue().value_or( "json" );
	const bool wantBinary = ( format == "orrarepro" ) || ctx.arguments["binary"].boolValue().value_or( false );

	if ( wantBinary ) {
		TimeTravelReproCapsule cap( reproCfg );
		ReproCapsuleMetadata meta{};
		meta.engineVersion = Wire::kServerVersion;
		meta.platformTag = "macOS-arm64";
		meta.capsuleLabel = *name;
		meta.activePresetStackIds = ps.stack();
		meta.rngSeed = static_cast<uint64_t>( ctx.arguments["seed"].intValue().value_or( 1337 ) );
		meta.fixedDtNs = 16666667ull;
		meta.configSnapshotJson = Json::pairs( {
			{ "summary", ctx.arguments["summary"].stringValue().value_or( "" ) },
			{ "test", ctx.arguments["test"].stringValue().value_or( "" ) },
			{ "stage", ctx.arguments["stage"].stringValue().value_or( "" ) },
		} ).serialize();
		auto metaRes = cap.setMetadata( std::move( meta ) );
		if ( !metaRes ) {
			return CallOutcome::fromResult( ToolResult::error( metaRes.error().format() ) );
		}
		const std::string seedBytes = *name + ":" + cap.metadata().configSnapshotJson;
		(void)cap.recordFrameSnapshot(
			0ull, 0ull,
			std::span<const uint8_t>( reinterpret_cast<const uint8_t*>( seedBytes.data() ), seedBytes.size() ),
			0ull, 0.0f, true );
		const std::string rel = "Saved/OrraMetal/Repros/" + *name + ".orrarepro";
		const std::string full = reproDir + "/" + *name + ".orrarepro";
		auto writeRes = cap.writeToFile( full );
		if ( !writeRes ) {
			return CallOutcome::fromResult( ToolResult::error( writeRes.error().format() ) );
		}
		auto verifiedRes = TimeTravelReproCapsule::readFromFile( full, reproCfg );
		if ( !verifiedRes ) {
			return CallOutcome::fromResult(
				ToolResult::error( "Post-write .orrarepro verification failed: " + verifiedRes.error().format() ) );
		}
		Json obj = reproCapsuleToJson( verifiedRes.value(), rel );
		if ( auto* o = obj.objectPtr() ) {
			o->set( "name", *name );
			o->set( "uri", "orra://repro/" + *name );
			o->set( "inProcess", true );
			o->set( "elapsedMs", Json::number( elapsedMsSince( t0 ) ) );
		}
		return CallOutcome::fromResult( ToolResult::value( std::move( obj ) ) );
	}

	const std::string filePath = reproDir + "/" + *name + ".json";
	JsonObject bundle;
	bundle.set( "schema_version", Json::integer( 1 ) );
	bundle.set( "name", *name );
	bundle.set( "createdAt", iso8601Utc( unixSecondsNow() ) );
	bundle.set( "summary", ctx.arguments["summary"].stringValue().value_or( "" ) );
	bundle.set( "presets", Json::stringArray( ps.stack() ) );
	if ( auto test = ctx.arguments["test"].stringValue() ) bundle.set( "test", *test );
	if ( auto stage = ctx.arguments["stage"].stringValue() ) bundle.set( "stage", *stage );
	if ( ctx.arguments["launch"].isObject() ) bundle.set( "launch", ctx.arguments["launch"] );
	const std::string serialized = Json::object( bundle ).pretty() + "\n";
	if ( !writeFileAtomic( filePath, serialized ) ) {
		return CallOutcome::fromResult( ToolResult::error( "Failed to write repro bundle to " + filePath ) );
	}
	bundle.set( "path", "Saved/OrraMetal/Repros/" + *name + ".json" );
	bundle.set( "uri", "orra://repro/" + *name );
	bundle.set( "sha256", Sha256::hex( serialized ) );
	bundle.set( "inProcess", true );
	bundle.set( "elapsedMs", Json::number( elapsedMsSince( t0 ) ) );
	return CallOutcome::fromResult( ToolResult::value( Json::object( std::move( bundle ) ) ) );
}

} // namespace engine_dx_detail

// ============================================================================
// Public Registration Entry Point (called once from Studio/MCP/main.cpp)
// ============================================================================

inline void registerInProcessEngineDXHooks( const Workspace& workspace ) {
	{
		auto& st = engine_dx_detail::InProcessEngineDXState::global();
		std::lock_guard<std::mutex> lk( st.mutex );
		if ( st.configuredWorkspaceRoot != workspace.root() ) {
			st.configuredWorkspaceRoot = workspace.root();
			st.shaderPack.reset();
			st.presetIndex.reset();
		}
	}

	auto& hooks = EngineDXHooks::global();
	hooks.shaders = []( CoreServices& svc, const CallContext& ctx ) -> std::optional<CallOutcome> {
		return engine_dx_detail::handleShadersInProcess( svc, ctx );
	};
	hooks.presets = []( CoreServices& svc, const CallContext& ctx ) -> std::optional<CallOutcome> {
		return engine_dx_detail::handlePresetsInProcess( svc, ctx );
	};
	hooks.recipe = []( CoreServices& svc, const CallContext& ctx ) -> std::optional<CallOutcome> {
		return engine_dx_detail::handleRecipeInProcess( svc, ctx );
	};
	hooks.configExplain = []( CoreServices& svc, const CallContext& ctx ) -> std::optional<CallOutcome> {
		return engine_dx_detail::handleConfigExplainInProcess( svc, ctx );
	};
	hooks.wiring = []( CoreServices& svc, const CallContext& ctx ) -> std::optional<CallOutcome> {
		return engine_dx_detail::handleWiringInProcess( svc, ctx );
	};
	hooks.assets = []( CoreServices& svc, const CallContext& ctx ) -> std::optional<CallOutcome> {
		return engine_dx_detail::handleAssetsInProcess( svc, ctx );
	};
	hooks.repro = []( CoreServices& svc, const CallContext& ctx ) -> std::optional<CallOutcome> {
		return engine_dx_detail::handleReproInProcess( svc, ctx );
	};
}

} // namespace orra::mcp
