// Live Native Self-Test for EngineGovernance & PresetCatalogEngine.
// Pure C++20 (-std=c++20 -Wall -Wextra -Werror), zero external dependencies,
// zero Objective-C/Metal coupling. Exercises BOTH live `OrraMetal/Engine/`
// governance + full 3,600+ preset catalog AND synthetic negative suites in
// isolated temporary directories (zero repo files modified).

#include "Engine/Core/Config.hpp"
#include "Engine/Core/Diagnostics/EngineGovernance.hpp"
#include "Engine/Core/PresetCatalogEngine.hpp"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <exception>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <unistd.h>
#include <vector>

namespace {

namespace core = engine::core;
namespace presets = engine::core::presets;
namespace gov = engine::core::governance;

void expect( bool cond, const std::string& msg ) {
	if ( !cond ) {
		throw std::runtime_error( "EngineGovernanceAndPresetsNativeTest failure: " + msg );
	}
}

struct TempDirGuard {
	std::filesystem::path path{};

	explicit TempDirGuard( std::string_view tag ) {
		path = std::filesystem::temp_directory_path() /
			   ( std::string( "orra_gov_presets_native_test_" ) + std::string( tag ) + "_" +
				 std::to_string( static_cast<long>( ::getpid() ) ) );
		std::error_code ec;
		std::filesystem::remove_all( path, ec );
		std::filesystem::create_directories( path );
	}

	~TempDirGuard() {
		std::error_code ec;
		std::filesystem::remove_all( path, ec );
	}
};

void writeTextFile( const std::filesystem::path& filePath, std::string_view content ) {
	std::filesystem::create_directories( filePath.parent_path() );
	std::ofstream ofs( filePath, std::ios::binary | std::ios::trunc );
	expect( static_cast<bool>( ofs ), "failed to open temp file for writing: " + filePath.string() );
	ofs.write( content.data(), static_cast<std::streamsize>( content.size() ) );
	ofs.flush();
	expect( static_cast<bool>( ofs ), "failed to write temp file: " + filePath.string() );
}

std::string readTextFile( const std::filesystem::path& filePath ) {
	std::ifstream ifs( filePath, std::ios::binary );
	expect( static_cast<bool>( ifs ), "failed to open file for reading: " + filePath.string() );
	std::ostringstream oss;
	oss << ifs.rdbuf();
	return oss.str();
}

void assertStrictJson( std::string_view jsonText, std::string_view label ) {
	auto parsed = core::parseConfigJson( jsonText, label );
	expect( static_cast<bool>( parsed ),
			"strict RFC 8259 JSON parse failed for " + std::string( label ) + ": " +
				( parsed ? std::string{} : parsed.error().format() ) );
}

bool hasDiagRule( const std::vector<gov::GovernanceDiagnostic>& diags, std::string_view rule ) {
	for ( const auto& d : diags ) {
		if ( d.rule == rule ) {
			return true;
		}
	}
	return false;
}

bool hasPresetValCode( const std::vector<presets::PresetValidationError>& errs,
					   presets::PresetValidationCode code ) {
	for ( const auto& e : errs ) {
		if ( e.code == code ) {
			return true;
		}
	}
	return false;
}

// ============================================================================
// Suite 1: Mirrored Config Schemas, Overrides & Negative Validation
// ============================================================================

void testMirroredConfigs() {
	core::ConfigRegistry reg;

	auto govCfg = gov::EngineGovernanceConfig::loadDefaultConfig( reg );
	expect( static_cast<bool>( govCfg ),
			"EngineGovernanceConfig::loadDefaultConfig failed: " +
				( govCfg ? std::string{} : govCfg.error().format() ) );
	expect( govCfg.value()->schemaVersion == 1u, "governance config schema_version must be 1" );
	expect( govCfg.value()->enabled, "governance config enabled must be true" );
	expect( govCfg.value()->indexSizeLimitBytes == 256000u, "index_size_limit_bytes must be 256000" );

	auto presetCfg = presets::PresetCatalogEngineConfig::loadDefaultConfig( reg );
	expect( static_cast<bool>( presetCfg ),
			"PresetCatalogEngineConfig::loadDefaultConfig failed: " +
				( presetCfg ? std::string{} : presetCfg.error().format() ) );
	expect( presetCfg.value()->schemaVersion == 1u, "preset catalog engine config schema_version must be 1" );
	expect( presetCfg.value()->maxPresetsDiscovered >= 16384u, "max_presets_discovered must be >= 16384" );

	// Programmatic override round-trip
	core::ConfigRegistry regOv;
	regOv.setEngineOverrideJson( "Core/Diagnostics/EngineGovernance",
								 R"({"max_index_top_tags": 42, "parallel_worker_threads": 4})" );
	auto ovLoaded = gov::EngineGovernanceConfig::loadDefaultConfig( regOv );
	expect( static_cast<bool>( ovLoaded ), "override load failed" );
	expect( ovLoaded.value()->maxIndexTopTags == 42u, "override max_index_top_tags not applied" );
	expect( ovLoaded.value()->parallelWorkerThreads == 4u, "override parallel_worker_threads not applied" );

	// Negative: unknown key rejected strictly
	{
		core::ConfigRegistry regBad;
		regBad.setEngineOverrideJson( "Core/Diagnostics/EngineGovernance", R"({"bogus_key": 1})" );
		auto bad = gov::EngineGovernanceConfig::loadDefaultConfig( regBad );
		expect( !bad && bad.error().code == core::ConfigErrorCode::UnknownKey,
				"unknown key must fail with UnknownKey" );
	}
	// Negative: range violation rejected strictly
	{
		core::ConfigRegistry regBad;
		regBad.setEngineOverrideJson( "Core/PresetCatalogEngine", R"({"fuzzy_min_similarity_ratio": 1.5})" );
		auto bad = presets::PresetCatalogEngineConfig::loadDefaultConfig( regBad );
		expect( !bad && bad.error().code == core::ConfigErrorCode::RangeViolation,
				"out-of-range fuzzy_min_similarity_ratio must fail with RangeViolation" );
	}

	std::printf( "[PASS] Suite 1: Mirrored Config Schemas & Strict Override Validation\n" );
}

// ============================================================================
// Suite 2: Exact `symbolToSnakeCase` & `modulePathToConfigRel` Parity
// ============================================================================

void testSymbolToSnakeCaseParity() {
	expect( gov::symbolToSnakeCase( "Relightable4Dgs" ) == "relightable4_dgs",
			"Relightable4Dgs -> relightable4_dgs" );
	expect( gov::symbolToSnakeCase( "QBVH4" ) == "qbvh4", "QBVH4 -> qbvh4" );
	expect( gov::symbolToSnakeCase( "TinyNeuralAI" ) == "tiny_neural_ai", "TinyNeuralAI -> tiny_neural_ai" );
	expect( gov::symbolToSnakeCase( "HTMLParser" ) == "html_parser", "HTMLParser -> html_parser" );
	expect( gov::symbolToSnakeCase( "EngineGovernance" ) == "engine_governance",
			"EngineGovernance -> engine_governance" );
	expect( gov::symbolToSnakeCase( "PresetCatalogEngine" ) == "preset_catalog_engine",
			"PresetCatalogEngine -> preset_catalog_engine" );
	expect( gov::symbolToSnakeCase( "XMLHttpRequest" ) == "xml_http_request",
			"XMLHttpRequest -> xml_http_request" );

	expect( gov::modulePathToConfigRel( "OrraMetal/Engine/Core/Diagnostics/EngineGovernance.hpp" ) ==
				"Core/Diagnostics/engine_governance_config.json",
			"modulePathToConfigRel EngineGovernance.hpp" );
	expect( gov::modulePathToConfigRel( "API/OrraEngine" ) == "API/orra_engine_config.json",
			"modulePathToConfigRel API/OrraEngine" );
	expect( gov::modulePathToConfigRel( "Engine/Config/Core/preset_catalog_engine_config.json" ) ==
				"Core/preset_catalog_engine_config.json",
			"modulePathToConfigRel passthrough" );

	std::printf( "[PASS] Suite 2: symbolToSnakeCase & modulePathToConfigRel Parity\n" );
}

// ============================================================================
// Suite 3: Live Mirror & Boundary Auditor + Synthetic Negative Tests
// ============================================================================

void testMirrorAndBoundaries() {
	const std::filesystem::path wsRoot = core::detail::discoverConfigRoot( {} );
	gov::EngineGovernance engineGov( wsRoot );

	gov::MirrorBoundaryOptions liveOpts{};
	liveOpts.workspaceRoot = wsRoot;
	liveOpts.checkMirror = true;
	liveOpts.checkBoundaries = true;
	liveOpts.includeTests = true;
	const auto liveRep = engineGov.auditMirrorAndBoundaries( liveOpts );

	if ( !liveRep.ok() ) {
		for ( const auto& v : liveRep.mirrorViolations ) {
			std::fprintf( stderr, "  [MIRROR VIOLATION] %s: %s (%s)\n", v.file.c_str(), v.message.c_str(),
						  v.rule.c_str() );
		}
		for ( const auto& v : liveRep.boundaryViolations ) {
			std::fprintf( stderr, "  [BOUNDARY VIOLATION] %s:%u: %s (%s)\n", v.file.c_str(), v.line,
						  v.message.c_str(), v.rule.c_str() );
		}
	}
	expect( liveRep.counts.mirrorViolations == 0u,
			"live mirrorViolations must be 0, got " + std::to_string( liveRep.counts.mirrorViolations ) );
	expect( liveRep.counts.boundaryViolations == 0u,
			"live boundaryViolations must be 0, got " + std::to_string( liveRep.counts.boundaryViolations ) );
	expect( liveRep.counts.engineConfigs >= 290u,
			"expected >= 290 live Engine configs checked, got " +
				std::to_string( liveRep.counts.engineConfigs ) );
	assertStrictJson( liveRep.reportJson, "MirrorBoundaryReport.reportJson" );

	// Synthetic negative mirror & boundary tests in isolated TempDirGuard
	TempDirGuard tmp( "mirror_neg" );
	writeTextFile( tmp.path / "Engine" / "Demo" / "GoodMod.hpp",
				   "#pragma once\nnamespace engine::demo { int ok() { return 1; } }\n" );
	writeTextFile( tmp.path / "Engine" / "Config" / "Demo" / "good_mod_config.json",
				   "{\n  \"schema_version\": 1,\n  \"enabled\": true\n}\n" );
	// Bad naming + non-snake + duplicate key + wrong schema_version + orphan file + orphan dir
	writeTextFile( tmp.path / "Engine" / "Config" / "Demo" / "BadNaming.json",
				   "{\n  \"schema_version\": 1\n}\n" );
	writeTextFile( tmp.path / "Engine" / "Config" / "Demo" / "BadCamel_config.json",
				   "{\n  \"schema_version\": 1\n}\n" );
	writeTextFile( tmp.path / "Engine" / "Config" / "Demo" / "dup_key_config.json",
				   "{\n  \"schema_version\": 1,\n  \"x\": 1,\n  \"x\": 2\n}\n" );
	writeTextFile( tmp.path / "Engine" / "Config" / "Demo" / "bad_ver_config.json",
				   "{\n  \"schema_version\": 2\n}\n" );
	writeTextFile( tmp.path / "Engine" / "Config" / "GhostDir" / "orphan_config.json",
				   "{\n  \"schema_version\": 1\n}\n" );
	// Sibling external domain + boundary violations in Engine/
	writeTextFile( tmp.path / "Project" / "Config" / "Hero" / "hero_config.json",
				   "{\n  \"schema_version\": 1\n}\n" );
	writeTextFile( tmp.path / "Project" / "Hero" / "Hero.hpp", "#pragma once\n" );
	writeTextFile( tmp.path / "Engine" / "Demo" / "BadBoundary.hpp",
				   "#pragma once\n"
				   "#inc" "lude \"../ParentEscape.hpp\"\n"
				   "#inc" "lude \"Project/Hero/Hero.hpp\"\n"
				   "inline const char* kBadPath = \"Project/Hero/data.bin\";\n"
				   "inline void leakSymbol( int ExternalHeroId ) { (void)ExternalHeroId; }\n"
				   "inline void leakSnake() { int external_hero_hp = 10; (void)external_hero_hp; }\n"
				   "template <class T> void badCall( T& reg ) { reg.template loadExternal<int>( \"x\" ); }\n" );

	gov::MirrorBoundaryOptions negOpts{};
	negOpts.workspaceRoot = tmp.path;
	negOpts.checkMirror = true;
	negOpts.checkBoundaries = true;
	negOpts.forbiddenTemplateCalls = { "loadExternal" };
	negOpts.forbiddenSymbols = { "ExternalHero" };
	negOpts.requiredHandsOffPaths = { "Missing/Protected.hpp" };
	const auto negRep = engineGov.auditMirrorAndBoundaries( negOpts );

	expect( !negRep.ok(), "synthetic negative workspace must fail mirror/boundary audit" );
	expect( hasDiagRule( negRep.mirrorViolations, "mirror-naming" ), "must detect mirror-naming" );
	expect( hasDiagRule( negRep.mirrorViolations, "mirror-json" ), "must detect duplicate key & bad schema_version" );
	expect( hasDiagRule( negRep.mirrorViolations, "mirror-orphan-dir" ), "must detect mirror-orphan-dir" );
	expect( hasDiagRule( negRep.mirrorViolations, "mirror-orphan-file" ), "must detect mirror-orphan-file" );
	expect( hasDiagRule( negRep.boundaryViolations, "no-parent-include" ), "must detect ../ parent include" );
	expect( hasDiagRule( negRep.boundaryViolations, "engine-includes-external" ),
			"must detect Engine -> sibling include" );
	expect( hasDiagRule( negRep.boundaryViolations, "engine-external-path-literal" ),
			"must detect Engine -> sibling path literal" );
	expect( hasDiagRule( negRep.boundaryViolations, "engine-loads-external-config" ),
			"must detect forbidden template call" );
	expect( negRep.counts.engineExternalSymbolLeaks >= 2u,
			"must detect both PascalCase and snake_case external symbol leaks" );
	expect( hasDiagRule( negRep.boundaryViolations, "hands-off-missing" ), "must detect missing hands-off path" );

	std::printf( "[PASS] Suite 3: Mirror & Boundaries (live: %llu Engine configs, %llu files, 0 errors in %.2f ms)\n",
				 static_cast<unsigned long long>( liveRep.counts.engineConfigs ),
				 static_cast<unsigned long long>( liveRep.counts.filesScanned ), liveRep.counts.elapsedMs );
}

// ============================================================================
// Suite 4: JSON Schema Draft 2020-12 Engine (Live + Negative Drift)
// ============================================================================

void testSchemaEngine() {
	const std::filesystem::path wsRoot = core::detail::discoverConfigRoot( {} );
	gov::EngineGovernance engineGov( wsRoot );

	const auto verifyRep = engineGov.verifySchemas( wsRoot );
	if ( !verifyRep.ok() ) {
		for ( const auto& d : verifyRep.diagnostics ) {
			if ( d.severity == gov::DiagnosticSeverity::Error ) {
				std::fprintf( stderr, "  [SCHEMA ERROR] %s:%u %s — %s\n", d.file.c_str(), d.line, d.rule.c_str(),
							  d.message.c_str() );
			}
		}
	}
	expect( verifyRep.counts.configsVerified >= 290u,
			"expected >= 290 schemas verified, got " + std::to_string( verifyRep.counts.configsVerified ) );
	expect( verifyRep.ok(),
			"live verifySchemas must have 0 errors, got " + std::to_string( verifyRep.counts.errors ) );
	assertStrictJson( verifyRep.reportJson, "SchemaVerifyReport.reportJson" );

	// Safety guard: refuse emitting schemas inside Engine/Config/
	const auto refused = engineGov.generateSchemas( wsRoot / "Engine" / "Config" / "Sub", wsRoot, {}, true );
	expect( !refused.ok() && hasDiagRule( refused.diagnostics, "schema-output-inside-config" ),
			"generateSchemas must refuse writing inside Engine/Config/" );

	// Emit all Draft 2020-12 schemas to TempDirGuard
	TempDirGuard schemaTmp( "schemas_out" );
	const auto genRep = engineGov.generateSchemas( schemaTmp.path, wsRoot, {}, true );
	expect( genRep.ok(), "live generateSchemas must succeed" );
	expect( genRep.schemasEmitted >= 290u,
			"expected >= 290 schemas emitted, got " + std::to_string( genRep.schemasEmitted ) );
	expect( std::filesystem::is_regular_file( genRep.manifestPath ), "schemas_manifest.json must exist" );
	assertStrictJson( readTextFile( genRep.manifestPath ), "schemas_manifest.json" );

	const std::filesystem::path govSchemaPath =
		schemaTmp.path / "Core" / "Diagnostics" / "engine_governance_config.schema.json";
	expect( std::filesystem::is_regular_file( govSchemaPath ),
			"emitted engine_governance_config.schema.json must exist" );
	const std::string govSchemaText = readTextFile( govSchemaPath );
	assertStrictJson( govSchemaText, "engine_governance_config.schema.json" );
	expect( govSchemaText.find( std::string( gov::kJsonSchemaDraft202012 ) ) != std::string::npos,
			"emitted schema must declare Draft 2020-12 $schema" );

	// Synthetic schema drift negative test (missing key + extra key + range + power-of-two)
	TempDirGuard driftTmp( "schema_drift" );
	writeTextFile( driftTmp.path / "Engine" / "Audio" / "DriftMod.hpp",
				   "#pragma once\n"
				   "#include \"Engine/Core/Config.hpp\"\n"
				   "namespace engine::audio {\n"
				   "struct DriftModConfig {\n"
				   "  static engine::core::ConfigResult<DriftModConfig> fromConfig( const engine::core::ConfigObject& obj, std::string_view p ) {\n"
				   "    engine::core::ConfigReader r( obj, p );\n"
				   "    (void)r.requireSchemaVersion( 1u );\n"
				   "    (void)r.requireBool( \"enabled\" );\n"
				   "    (void)r.requireFloat( \"gain\", 0.0f, 2.0f );\n"
				   "    (void)r.requirePowerOfTwoUint( \"fft_size\", 16u, 4096u );\n"
				   "    return engine::core::configOk<DriftModConfig>( DriftModConfig{} );\n"
				   "  }\n"
				   "  static engine::core::ConfigResult<const DriftModConfig*> loadDefaultConfig( engine::core::ConfigRegistry& reg ) {\n"
				   "    return reg.loadEngine<DriftModConfig>( \"Audio/DriftMod\" );\n"
				   "  }\n"
				   "};\n"
				   "}\n" );
	writeTextFile( driftTmp.path / "Engine" / "Config" / "Audio" / "drift_mod_config.json",
				   "{\n"
				   "  \"schema_version\": 1,\n"
				   "  \"gain\": 9.5,\n"
				   "  \"fft_size\": 300,\n"
				   "  \"unexpected_extra\": true\n"
				   "}\n" );
	const auto driftRep = engineGov.verifySchemas( driftTmp.path );
	expect( !driftRep.ok(), "synthetic schema drift must fail" );
	expect( driftRep.counts.missingKeys == 1u, "must catch 1 missing key (enabled)" );
	expect( driftRep.counts.extraKeys == 1u, "must catch 1 extra key (unexpected_extra)" );
	expect( driftRep.counts.rangeOrTypeViolations >= 2u, "must catch out-of-range gain + non-power-of-two fft_size" );

	std::printf( "[PASS] Suite 4: Schema Draft 2020-12 Engine (verified %llu configs in %.2f ms, emitted %zu schemas in %.2f ms)\n",
				 static_cast<unsigned long long>( verifyRep.counts.configsVerified ), verifyRep.counts.elapsedMs,
				 genRep.schemasEmitted, genRep.elapsedMs );
}

// ============================================================================
// Suite 5: Machine-Readable Engine Index Builder (< 250 KiB)
// ============================================================================

void testEngineIndexBuilder() {
	const std::filesystem::path wsRoot = core::detail::discoverConfigRoot( {} );
	gov::EngineGovernance engineGov( wsRoot );

	TempDirGuard idxTmp( "index_out" );
	const std::filesystem::path outPath = idxTmp.path / "engine_index.json";
	const auto idxRep = engineGov.generateEngineIndex( wsRoot, outPath );

	expect( idxRep.ok(), "generateEngineIndex must succeed with 0 errors" );
	expect( idxRep.wroteFile && std::filesystem::is_regular_file( outPath ), "engine_index.json must be written" );
	expect( idxRep.summary.outputBytes < gov::kDefaultIndexSizeLimitBytes,
			"engine_index.json must stay < 250 KiB, got " + std::to_string( idxRep.summary.outputBytes ) + " B" );
	expect( idxRep.summary.within250KiBBudget == 1u, "within250KiBBudget flag must be 1" );
	expect( idxRep.summary.studioCount >= 10u,
			"expected >= 10 studios, got " + std::to_string( idxRep.summary.studioCount ) );
	expect( idxRep.summary.engineConfigCount >= 290u,
			"expected >= 290 configs, got " + std::to_string( idxRep.summary.engineConfigCount ) );
	expect( idxRep.summary.presetCount >= 3600u,
			"expected >= 3600 presets in index, got " + std::to_string( idxRep.summary.presetCount ) );
	assertStrictJson( idxRep.indexJson, "generated engine_index.json" );

	std::printf( "[PASS] Suite 5: Engine Index Builder (%llu studios, %llu hpp, %llu configs, %llu presets, %llu B < 250 KiB in %.2f ms)\n",
				 static_cast<unsigned long long>( idxRep.summary.studioCount ),
				 static_cast<unsigned long long>( idxRep.summary.engineHppCount ),
				 static_cast<unsigned long long>( idxRep.summary.engineConfigCount ),
				 static_cast<unsigned long long>( idxRep.summary.presetCount ),
				 static_cast<unsigned long long>( idxRep.summary.outputBytes ), idxRep.summary.elapsedMs );
}

// ============================================================================
// Suite 6: Unified Pre-Flight Linter (Live + Every Rule Negative/Positive)
// ============================================================================

void testUnifiedLinter() {
	const std::filesystem::path wsRoot = core::detail::discoverConfigRoot( {} );
	gov::EngineGovernance engineGov( wsRoot );

	// Live C++/Metal/JSON/Mermaid pre-flight lint on OrraMetal/
	gov::LintOptions liveOpts{};
	liveOpts.workspaceRoot = wsRoot;
	liveOpts.enabledRuleNames = {
		std::string( gov::lintRuleName( gov::LintRuleId::OdrSiblingHelper ) ),
		std::string( gov::lintRuleName( gov::LintRuleId::MslCpp17Namespace ) ),
		std::string( gov::lintRuleName( gov::LintRuleId::ObjcLeakInCppHeader ) ),
		std::string( gov::lintRuleName( gov::LintRuleId::BareDetailTestAmbiguity ) ),
		std::string( gov::lintRuleName( gov::LintRuleId::MacosSigemptysetMacro ) ),
		std::string( gov::lintRuleName( gov::LintRuleId::ShaderOslForbidden ) ),
		std::string( gov::lintRuleName( gov::LintRuleId::JsonNonFiniteNumber ) ),
		std::string( gov::lintRuleName( gov::LintRuleId::DocMermaidSyntax ) ),
	};
	const auto liveLint = engineGov.runLint( liveOpts );
	if ( !liveLint.ok() ) {
		for ( const auto& d : liveLint.diagnostics ) {
			if ( d.severity == gov::DiagnosticSeverity::Error ) {
				std::fprintf( stderr, "  [LIVE LINT ERROR] %s:%u [%s] %s\n", d.file.c_str(), d.line, d.rule.c_str(),
							  d.message.c_str() );
			}
		}
	}
	expect( liveLint.ok(), "live runLint (C++/Metal/JSON/Mermaid) must report 0 errors, got " +
							   std::to_string( liveLint.counts.errors ) );
	assertStrictJson( liveLint.reportJson, "LintReport.reportJson" );

	// Live relative links + anchors on OrraMetal/ARCHITECTURE.md
	gov::LintOptions archOpts{};
	archOpts.workspaceRoot = wsRoot;
	archOpts.scanPaths = { wsRoot / "ARCHITECTURE.md" };
	archOpts.enabledRuleNames = {
		std::string( gov::lintRuleName( gov::LintRuleId::DocBrokenRelativeLink ) ),
		std::string( gov::lintRuleName( gov::LintRuleId::DocBrokenAnchor ) ),
	};
	const auto archLint = engineGov.runLint( archOpts );
	expect( archLint.ok(), "ARCHITECTURE.md relative links & anchors must pass with 0 errors" );
	expect( archLint.counts.docLinksChecked >= 5u, "ARCHITECTURE.md must check >= 5 doc links" );

	// Exhaustive synthetic negative & positive tests for EVERY lint rule
	TempDirGuard lintTmp( "lint_neg" );
	// 1. ODR sibling helper: non-static duplicate vs static safe
	writeTextFile( lintTmp.path / "Engine" / "Odr" / "A.h",
				   "namespace engine { namespace odr {\n"
				   "inline float dupFn( float x ) { return x; }\n"
				   "static inline float safeStaticFn( float x ) { return x; }\n"
				   "} }\n" );
	writeTextFile( lintTmp.path / "Engine" / "Odr" / "B.h",
				   "namespace engine { namespace odr {\n"
				   "inline float dupFn( float y ) { return y * 2.0f; }\n"
				   "static inline float safeStaticFn( float y ) { return y * 2.0f; }\n"
				   "} }\n" );
	// 2. MSL C++17 namespace in .metal and Metal-included .h (plus #ifndef __METAL_VERSION__ safe branch)
	writeTextFile( lintTmp.path / "Engine" / "Gpu" / "BadShared.h",
				   "#pragma once\n"
				   "#ifndef __METAL_VERSION__\n"
				   "namespace cpu::only { int ok(); }\n"
				   "#endif\n"
				   "namespace bad::msl { struct S { int v; }; }\n" );
	writeTextFile( lintTmp.path / "Engine" / "Gpu" / "Kernel.metal",
				   "#include <metal_stdlib>\n"
				   "#include \"BadShared.h\"\n"
				   "namespace shader::cpp17 { kernel void k() {} }\n" );
	// 3. ObjC leak in .hpp (unguarded vs guarded inside #ifdef __OBJC__)
	writeTextFile( lintTmp.path / "Engine" / "Objc" / "Leak.hpp",
				   "#pragma once\n"
				   "#ifdef __OBJC__\n"
				   "@interface GuardedSafe : NSObject @end\n"
				   "#endif\n"
				   "@interface UnguardedBad : NSObject @end\n"
				   "void badPtr( NSString * s );\n" );
	// 4. Bare detail:: ambiguity in tests
	writeTextFile( lintTmp.path / "Engine" / "Amb" / "Amb.hpp",
				   "#pragma once\nnamespace engine::amb { namespace detail { inline int h() { return 1; } } }\n" );
	writeTextFile( lintTmp.path / "tests" / "AmbTest.cpp",
				   "using namespace engine::core;\n"
				   "using namespace engine::amb;\n"
				   "int f() { return detail::h(); }\n" );
	// 5. macOS sigemptyset macro scope qualification
	writeTextFile( lintTmp.path / "Engine" / "Posix" / "Sig.hpp",
				   "#pragma once\nvoid f( void* s ) { ::" "sigemptyset( s ); }\n" );
	// 6. Forbidden OSL in .metal and .json
	writeTextFile( lintTmp.path / "Engine" / "Shad" / "Osl.metal",
				   "void f() { int x = Shader" "NodeScript; (void)x; }\n" );
	writeTextFile( lintTmp.path / "Engine" / "Shad" / "graph.json",
				   "{\n  \"node_type\": \"osl\",\n  \"node_class\": \"Shader" "NodeScript\"\n}\n" );
	// 7. Non-finite JSON numbers
	writeTextFile( lintTmp.path / "Engine" / "Num" / "bad.json",
				   "{\n  \"a\": NaN,\n  \"b\": 1e309\n}\n" );
	// 8. Docs: valid & broken relative links, valid & broken #anchors, valid & invalid Mermaid + sequence ';'
	writeTextFile( lintTmp.path / "Engine" / "Docs" / "Target.md",
				   "# Target Guide\n\n## Alpha Section\n\nBody.\n" );
	writeTextFile( lintTmp.path / "Engine" / "Docs" / "Index.md",
				   "# Index\n\n"
				   "[Valid Link](Target.md#alpha-section)\n"
				   "[Valid Line Ref](Target.md#L1-L3)\n"
				   "[Broken File](MissingDoc.md)\n"
				   "[Broken Anchor](Target.md#no-such-heading)\n\n"
				   "```mermaid\nflowchart TD\n  A --> B\n```\n\n"
				   "```mermaid\ngantt\n  title Unsupported\n```\n\n"
				   "```mermaid\nsequenceDiagram\n  A->>B: bad; unescaped\n  A->>B: safe#59; escaped\n```\n" );

	gov::LintOptions negLintOpts{};
	negLintOpts.workspaceRoot = lintTmp.path;
	negLintOpts.includeDocLinksAndAnchors = true;
	negLintOpts.includeMermaid = true;
	const auto negLint = engineGov.runLint( negLintOpts );

	expect( !negLint.ok(), "synthetic negative lint must fail" );
	expect( hasDiagRule( negLint.diagnostics, "odr-sibling-helper" ), "must catch odr-sibling-helper" );
	expect( hasDiagRule( negLint.diagnostics, "msl-cpp17-namespace" ), "must catch msl-cpp17-namespace" );
	expect( hasDiagRule( negLint.diagnostics, "objc-leak-in-cpp-header" ), "must catch objc-leak-in-cpp-header" );
	expect( hasDiagRule( negLint.diagnostics, "bare-detail-test-ambiguity" ),
			"must catch bare-detail-test-ambiguity" );
	expect( hasDiagRule( negLint.diagnostics, "macos-sigemptyset-macro" ), "must catch macos-sigemptyset-macro" );
	expect( hasDiagRule( negLint.diagnostics, "shader-osl-forbidden" ), "must catch shader-osl-forbidden" );
	expect( hasDiagRule( negLint.diagnostics, "json-non-finite-number" ), "must catch json-non-finite-number" );
	expect( negLint.counts.invalidMermaidTypes == 1u, "must catch exactly 1 invalid Mermaid type (gantt)" );
	expect( negLint.counts.sequenceSemicolonWarnings == 1u,
			"must catch exactly 1 unescaped sequenceDiagram semicolon" );
	expect( negLint.counts.brokenRelativeLinks == 1u, "must catch exactly 1 broken relative link" );
	expect( negLint.counts.brokenAnchors == 1u, "must catch exactly 1 broken #anchor" );

	// Verify positive controls did NOT trigger false positives
	for ( const auto& d : negLint.diagnostics ) {
		expect( d.symbol.find( "safeStaticFn" ) == std::string::npos, "static helper must not trigger ODR" );
		expect( d.symbol.find( "cpu::only" ) == std::string::npos, "#ifndef __METAL_VERSION__ must not trigger MSL" );
		expect( d.symbol.find( "GuardedSafe" ) == std::string::npos, "#ifdef __OBJC__ must not trigger ObjC leak" );
	}

	std::printf( "[PASS] Suite 6: Unified Pre-Flight Linter (live: %llu h, %llu hpp, %llu metal, %llu json, %llu md, 0 errors in %.2f ms)\n",
				 static_cast<unsigned long long>( liveLint.counts.hFiles ),
				 static_cast<unsigned long long>( liveLint.counts.hppFiles ),
				 static_cast<unsigned long long>( liveLint.counts.metalFiles ),
				 static_cast<unsigned long long>( liveLint.counts.jsonFiles ),
				 static_cast<unsigned long long>( liveLint.counts.mdFiles ), liveLint.counts.elapsedMs );
}

// ============================================================================
// Suite 7: Semantic Explainer (`explainQuery`)
// ============================================================================

void testSemanticExplainer() {
	const std::filesystem::path wsRoot = core::detail::discoverConfigRoot( {} );
	gov::EngineGovernance engineGov( wsRoot );

	// 1. Bare ConfigErrorCode
	const auto e1 = engineGov.explainQuery( "RangeViolation", wsRoot );
	expect( e1.ok && e1.kind == gov::ExplainKind::ErrorCode && !e1.errorMatches.empty(),
			"explainQuery(RangeViolation) must resolve to ErrorCode" );
	expect( e1.errorMatches.front().qualified == "ConfigErrorCode::RangeViolation",
			"RangeViolation must prioritize ConfigErrorCode::RangeViolation" );
	assertStrictJson( e1.reportJson, "explain(RangeViolation)" );

	// 2. Qualified StudioErrorCode
	const auto e2 = engineGov.explainQuery( "StudioErrorCode::ConfigFailure", wsRoot );
	expect( e2.ok && e2.kind == gov::ExplainKind::ErrorCode && e2.errorMatches.size() == 1u,
			"explainQuery(StudioErrorCode::ConfigFailure) must resolve uniquely" );

	// 3. Config module
	const auto e3 = engineGov.explainQuery( "Core/PresetLibrary", wsRoot );
	expect( e3.ok && e3.kind == gov::ExplainKind::ConfigModule && !e3.configMatches.empty(),
			"explainQuery(Core/PresetLibrary) must resolve to ConfigModule" );
	expect( e3.overridePrecedence.size() == 6u, "ConfigModule explanation must include 6-layer precedence" );

	// 4. Config dotted key
	const auto e4 = engineGov.explainQuery( "API/OrraEngine.default_fixed_dt_hz", wsRoot );
	expect( e4.ok && e4.kind == gov::ExplainKind::ConfigKey && e4.configMatches.size() == 1u,
			"explainQuery(API/OrraEngine.default_fixed_dt_hz) must resolve to ConfigKey" );
	expect( e4.configMatches.front().defaultValueJson == "60.0",
			"default_fixed_dt_hz default must be 60.0, got " + e4.configMatches.front().defaultValueJson );
	expect( e4.overridePrecedence.size() == 6u, "ConfigKey explanation must include 6-layer precedence" );

	// 5. Preset ID
	const auto e5 = engineGov.explainQuery( "Performance/M5Max_4K60_Ultra", wsRoot );
	expect( e5.ok && e5.kind == gov::ExplainKind::Preset && e5.presetInspect.has_value(),
			"explainQuery(Performance/M5Max_4K60_Ultra) must resolve to Preset" );
	expect( e5.presetInspect->modules.size() >= 8u, "M5Max_4K60_Ultra inspect must have >= 8 modules" );

	// 6. Negative unknown query
	const auto e6 = engineGov.explainQuery( "NonExistent_Symbol_XYZ_999", wsRoot );
	expect( !e6.ok && e6.kind == gov::ExplainKind::Unknown && hasDiagRule( e6.diagnostics, "explain-not-found" ),
			"unknown explainQuery must return explain-not-found" );

	std::printf( "[PASS] Suite 7: Semantic Explainer (errors, modules, keys, 6-layer precedence, presets, negative)\n" );
}

// ============================================================================
// Suite 8: Engine Module Scaffolder (`scaffoldModule`) + Round-Trip Governance
// ============================================================================

void testModuleScaffolder() {
	TempDirGuard scTmp( "scaffold_ws" );
	gov::EngineGovernance engineGov( scTmp.path );

	// Dry-run first
	gov::ScaffoldOptions dryOpts{};
	dryOpts.workspaceRoot = scTmp.path;
	dryOpts.moduleSpec = "Audio/SpatialReverb";
	dryOpts.withGpu = true;
	dryOpts.withBus = true;
	dryOpts.dryRun = true;
	const auto dryRep = engineGov.scaffoldModule( dryOpts );
	expect( dryRep.ok && dryRep.dryRun && dryRep.files.size() == 5u,
			"scaffold dry-run withGpu+withBus must plan 5 files" );
	for ( const auto& f : dryRep.files ) {
		expect( !f.written && !std::filesystem::exists( f.path ), "dry-run must write 0 files to disk" );
	}

	// Live write into TempDirGuard
	gov::ScaffoldOptions liveOpts = dryOpts;
	liveOpts.dryRun = false;
	const auto liveRep = engineGov.scaffoldModule( liveOpts );
	expect( liveRep.ok && !liveRep.dryRun && liveRep.files.size() == 5u, "live scaffold must write 5 files" );
	expect( liveRep.cppNamespace == "engine::audio", "namespace must be engine::audio" );
	expect( liveRep.configRelPath == "Engine/Config/Audio/spatial_reverb_config.json",
			"configRelPath must mirror Audio/SpatialReverb" );
	for ( const auto& f : liveRep.files ) {
		expect( f.written && std::filesystem::is_regular_file( f.path ),
				"scaffolded file missing on disk: " + f.relPath );
	}

	// Round-trip self-verification: scaffolded workspace MUST pass mirror, boundary, schema & lint with 0 errors!
	gov::MirrorBoundaryOptions mbOpts{};
	mbOpts.workspaceRoot = scTmp.path;
	mbOpts.includeTests = true;
	const auto mbRep = engineGov.auditMirrorAndBoundaries( mbOpts );
	expect( mbRep.ok(), "scaffolded workspace must pass auditMirrorAndBoundaries with 0 errors" );

	const auto svRep = engineGov.verifySchemas( scTmp.path );
	expect( svRep.ok() && svRep.counts.configsVerified == 1u,
			"scaffolded workspace must pass verifySchemas with 1 verified config and 0 errors" );

	gov::LintOptions scLintOpts{};
	scLintOpts.workspaceRoot = scTmp.path;
	scLintOpts.includeConfigDrift = true;
	scLintOpts.includeBoundaries = true;
	const auto scLintRep = engineGov.runLint( scLintOpts );
	expect( scLintRep.ok(), "scaffolded workspace must pass full runLint with 0 errors" );

	// Negative tests: duplicate without force, traversal, lowercase
	const auto dupRep = engineGov.scaffoldModule( liveOpts );
	expect( !dupRep.ok && hasDiagRule( dupRep.diagnostics, "scaffold-file-exists" ),
			"duplicate scaffold without force must fail with scaffold-file-exists" );

	gov::ScaffoldOptions badTrav{};
	badTrav.workspaceRoot = scTmp.path;
	badTrav.moduleSpec = "../Escape/Bad";
	expect( !engineGov.scaffoldModule( badTrav ).ok, "path traversal moduleSpec must fail" );

	gov::ScaffoldOptions badCase{};
	badCase.workspaceRoot = scTmp.path;
	badCase.moduleSpec = "audio/bad_snake";
	expect( !engineGov.scaffoldModule( badCase ).ok, "non-PascalCase moduleSpec must fail" );

	std::printf( "[PASS] Suite 8: Module Scaffolder (5 files + round-trip mirror/schema/lint 0 errors + negatives)\n" );
}

// ============================================================================
// Suite 9: Workspace Health Doctor & Serialized Check Planner
// ============================================================================

void testDoctorAndCheckPlanner() {
	const std::filesystem::path wsRoot = core::detail::discoverConfigRoot( {} );
	gov::EngineGovernance engineGov( wsRoot );

	const auto docRep = engineGov.runDoctor( wsRoot );
#if defined( __APPLE__ )
	expect( docRep.hostMemory.metricsAvailable == 1u && docRep.hostMemory.totalRamGiB > 0.0,
			"macOS native host memory telemetry must report totalRamGiB > 0" );
#endif
	expect( docRep.configMirrorCounts.mirrorViolations == 0u, "doctor mirror violations must be 0" );
	expect( docRep.presetsCounts.totalPresets >= 3600u && docRep.presetsCounts.errorCount == 0u,
			"doctor preset validation must pass >= 3600 presets with 0 errors" );
	assertStrictJson( docRep.reportJson, "DoctorReport.reportJson" );

	const auto plan = engineGov.planCheck( "PresetCatalogScaleTest", wsRoot );
	expect( plan.ok, "planCheck must succeed" );
	expect( plan.resolvedMakeTarget == "Saved/OrraMetal/PresetCatalogScaleTest",
			"planCheck target resolution mismatch: " + plan.resolvedMakeTarget );
	expect( plan.plan.size() >= 4u, "planCheck must emit preflight + serialized make + run steps" );
	bool sawSerializedLock = false;
	for ( const auto& step : plan.plan ) {
		if ( step.serialized && step.lockWrapper == "Tools/serial-unreal.py" ) {
			sawSerializedLock = true;
		}
	}
	expect( sawSerializedLock, "planCheck must enforce Tools/serial-unreal.py lock wrapper" );

	std::printf( "[PASS] Suite 9: Doctor (RAM=%.1f GiB, presets=%llu, %.2f ms) & Check Planner\n",
				 docRep.hostMemory.totalRamGiB,
				 static_cast<unsigned long long>( docRep.presetsCounts.totalPresets ), docRep.elapsedMs );
}

// ============================================================================
// Suite 10: Full Preset Catalog Engine (3,600+ Presets, Validate, Search,
//           Inspect, Stack Conflict Detection, Diff, 7-Axis Compose, Negatives)
// ============================================================================

void testFullPresetCatalogEngine() {
	const std::filesystem::path wsRoot = core::detail::discoverConfigRoot( {} );
	presets::PresetCatalogEngine engine( wsRoot );

	// 1. Discover all directory + catalog presets
	const auto discRes = engine.discover();
	expect( static_cast<bool>( discRes ),
			"PresetCatalogEngine::discover failed: " + ( discRes ? std::string{} : discRes.error().format() ) );
	expect( discRes.value() >= 3600u,
			"expected >= 3600 discovered presets, got " + std::to_string( discRes.value() ) );

	// 2. Validate ALL presets & leaf keys against live Engine/Config/**
	const auto valRep = engine.validateCatalog();
	if ( !valRep.ok() ) {
		for ( size_t i = 0u; i < std::min<size_t>( valRep.errors.size(), 10u ); ++i ) {
			std::fprintf( stderr, "  [PRESET VAL ERROR] %s\n", valRep.errors[i].format().c_str() );
		}
	}
	expect( valRep.ok(),
			"validateCatalog must pass with 0 errors, got " + std::to_string( valRep.counts.errorCount ) );
	expect( valRep.counts.totalPresets >= 3600u,
			"expected >= 3600 validated presets, got " + std::to_string( valRep.counts.totalPresets ) );
	expect( valRep.counts.directoryPresets >= 300u, "expected >= 300 directory presets" );
	expect( valRep.counts.catalogPresets >= 3000u, "expected >= 3000 catalog presets" );
	expect( valRep.counts.leafKeysValidated >= 70000u,
			"expected >= 70000 leaf keys validated, got " +
				std::to_string( valRep.counts.leafKeysValidated ) );
	assertStrictJson( valRep.reportJson, "PresetValidationReport.reportJson" );

	// 3. Stats & List & Ranked Fuzzy Search
	const auto st = engine.stats();
	expect( st.counts.totalPresets == discRes.value(), "stats totalPresets mismatch" );
	expect( st.counts.catalogFiles >= 10u, "expected >= 10 catalog bundles" );
	expect( !st.topTags.empty(), "stats topTags must not be empty" );
	assertStrictJson( st.reportJson, "PresetCatalogStats.reportJson" );

	presets::PresetFilterQuery perfFilter{};
	perfFilter.category = "Performance";
	const auto perfList = engine.list( perfFilter );
	expect( !perfList.empty(), "list(category=Performance) must return results" );

	const auto anamSearch = engine.search( "anamorphic" );
	expect( anamSearch.totalMatches >= 10u && !anamSearch.hits.empty(),
			"search(anamorphic) must find >= 10 matches" );
	const auto kodakSearch = engine.search( "kodak" );
	expect( kodakSearch.totalMatches >= 10u && !kodakSearch.hits.empty(), "search(kodak) must find >= 10 matches" );

	// 4. Inspect both directory preset and catalog preset
	const std::string_view kCatLens =
		"Catalog/CinemaLensesAndGates/PanavisionCSeriesAnam_40mm_T2_Super35_WideOpen";
	const std::string_view kDirLook = "LookDev/StudioPortrait_Softbox_XDR";
	const std::string_view kCatPrime =
		"Catalog/CinemaLensesAndGates/ArriMasterPrime_18mm_T1_3_Super35_WideOpen";

	const auto inspDir = engine.inspect( kDirLook );
	expect( static_cast<bool>( inspDir ) && !inspDir.value().entry.isCatalog && inspDir.value().totalLeafKeys > 0u,
			"inspect(directory preset) failed" );
	assertStrictJson( inspDir.value().reportJson, "inspect(directory).reportJson" );

	const auto inspCat = engine.inspect( kCatLens );
	expect( static_cast<bool>( inspCat ) && inspCat.value().entry.isCatalog && inspCat.value().totalLeafKeys > 0u,
			"inspect(catalog preset) failed" );
	assertStrictJson( inspCat.value().reportJson, "inspect(catalog).reportJson" );

	// 5. Stack Merge with leaf-key conflict detection + disk materialization + JSON/C++/env export
	TempDirGuard stackTmp( "stack_export" );
	presets::StackMergeOptions stackOpts{};
	stackOpts.presetIds = { std::string( kCatLens ), std::string( kDirLook ) };
	stackOpts.exportDir = stackTmp.path / "MaterializedMix";
	stackOpts.materializeToDisk = true;

	const auto stackRes = engine.stackMerge( stackOpts );
	expect( static_cast<bool>( stackRes ),
			"stackMerge failed: " + ( stackRes ? std::string{} : stackRes.error().format() ) );
	const auto& sm = stackRes.value();
	expect( sm.containsCatalogPresets, "stackMerge must mark containsCatalogPresets" );
	expect( sm.nonIdenticalConflictCount >= 1u, "stackMerge must detect non-identical leaf-key conflicts" );
	bool foundFocalConflict = false;
	for ( const auto& c : sm.conflicts ) {
		if ( c.moduleRel == "Camera/physical_lens_config.json" && c.key == "optics.focal_length_mm" ) {
			foundFocalConflict = true;
			expect( !c.identicalValues, "optics.focal_length_mm conflict must be non-identical" );
			expect( c.winnerPresetId == kDirLook, "later layer StudioPortrait_Softbox_XDR must win conflict" );
			expect( c.winnerValueJson == "85.0",
					"expected winner focal_length_mm == 85.0, got " + c.winnerValueJson );
		}
	}
	expect( foundFocalConflict, "must detect leaf conflict on Camera/physical_lens_config.json :: optics.focal_length_mm" );
	expect( sm.cppExport.find( "PresetLibrary::applyStack" ) != std::string::npos,
			"cppExport must contain PresetLibrary::applyStack" );
	expect( sm.envExport.find( "ORRA_CONFIG_OVERRIDES=" ) == 0u,
			"materialized envExport must start with ORRA_CONFIG_OVERRIDES=" );
	expect( std::filesystem::is_regular_file( stackOpts.exportDir / "preset_manifest.json" ),
			"materialized preset_manifest.json must exist on disk" );
	assertStrictJson( sm.reportJson, "StackMergeReport.reportJson" );

	// Validate the materialized stack directory itself against live Engine/Config/**
	const auto matVal = engine.validateCatalog( stackOpts.exportDir );
	expect( matVal.ok() && matVal.counts.directoryPresets == 1u,
			"materialized preset directory must pass validateCatalog with 0 errors" );

	// 6. Diff two presets
	const auto diffRes = engine.diffPresets( kCatPrime, kDirLook );
	expect( static_cast<bool>( diffRes ), "diffPresets failed" );
	expect( diffRes.value().changedKeys >= 1u && diffRes.value().onlyInAKeys >= 1u &&
				diffRes.value().onlyInBKeys >= 1u,
			"diffPresets must classify changed, only_in_a, and only_in_b leaves" );
	assertStrictJson( diffRes.value().reportJson, "PresetDiffReport.reportJson" );

	// 7. 7-Axis Combinatorial Recipe Composer (6-axis default, explicit 7-axis, deterministic seed, filter, negative)
	presets::ComposeRecipeOptions comp6{};
	comp6.count = 5u;
	comp6.seed = 42ull;
	const auto r6a = engine.composeRecipe( comp6 );
	const auto r6b = engine.composeRecipe( comp6 );
	expect( static_cast<bool>( r6a ) && static_cast<bool>( r6b ), "6-axis composeRecipe failed" );
	expect( r6a.value().sampleAxes.size() == 6u, "default compose must sample 6 axes" );
	expect( r6a.value().combinatorialRecipeSpace > 1000000ull,
			"6-axis combinatorial recipe space must exceed 1,000,000" );
	expect( r6a.value().recipes.size() == 5u, "must emit 5 recipes" );
	expect( r6a.value().recipes[0].stack == r6b.value().recipes[0].stack,
			"composeRecipe with identical seed must be deterministic" );
	assertStrictJson( r6a.value().reportJson, "ComposeRecipeReport6.reportJson" );

	presets::ComposeRecipeOptions comp7{};
	comp7.includeAuthoringAxis = true;
	comp7.count = 3u;
	comp7.seed = 77ull;
	const auto r7 = engine.composeRecipe( comp7 );
	expect( static_cast<bool>( r7 ), "7-axis composeRecipe failed" );
	expect( r7.value().sampleAxes.size() == 7u, "explicit 7-axis compose must sample all 7 axes" );
	expect( r7.value().recipes.size() == 3u && r7.value().recipes[0].stack.size() == 7u,
			"each 7-axis recipe stack must contain 7 presets" );

	presets::ComposeRecipeOptions compBad{};
	compBad.camera = "NonExistentCameraLens_XYZ_999";
	const auto rBad = engine.composeRecipe( compBad );
	expect( !rBad && rBad.error().code == core::ConfigErrorCode::FileNotFound,
			"impossible compose filter must fail with FileNotFound" );

	// 8. Synthetic Preset Validation Negative Suite in TempDirGuard
	TempDirGuard pNeg( "preset_val_neg" );
	const std::filesystem::path pBaseCfg = pNeg.path / "Engine" / "Config";
	const std::filesystem::path pPreRoot = pNeg.path / "Engine" / "Presets";
	writeTextFile( pBaseCfg / "Demo" / "mod_config.json",
				   "{\n  \"schema_version\": 1,\n  \"gain\": 1.0,\n  \"enabled\": true\n}\n" );
	// Directory preset with UnknownKey + TypeMismatch + UndeclaredOverlay
	writeTextFile( pPreRoot / "Custom" / "BadDir" / "preset_manifest.json",
				   "{\n"
				   "  \"schema_version\": 1,\n"
				   "  \"id\": \"Custom/BadDir\",\n"
				   "  \"category\": \"Custom\",\n"
				   "  \"title\": \"Bad Dir\",\n"
				   "  \"summary\": \"Negative test\",\n"
				   "  \"overridden_modules\": [\"Demo/mod_config.json\"]\n"
				   "}\n" );
	writeTextFile( pPreRoot / "Custom" / "BadDir" / "Demo" / "mod_config.json",
				   "{\n  \"schema_version\": 2,\n  \"gain\": \"not_a_number\",\n  \"no_such_key\": 42\n}\n" );
	writeTextFile( pPreRoot / "Custom" / "BadDir" / "Demo" / "ghost_config.json",
				   "{\n  \"schema_version\": 1\n}\n" );
	// Catalog bundle with DuplicatePresetId + DuplicateOverridesSignature
	writeTextFile( pPreRoot / "Catalogs" / "Bad.preset_catalog.json",
				   "{\n"
				   "  \"schema_version\": 1,\n"
				   "  \"catalog_id\": \"Bad\",\n"
				   "  \"category\": \"Catalog\",\n"
				   "  \"domain\": \"Demo\",\n"
				   "  \"description\": \"Negative catalog\",\n"
				   "  \"presets\": [\n"
				   "    {\"id\": \"Custom/BadDir\", \"title\": \"DupId\", \"summary\": \"Dup\", \"overrides\": {\"Demo/mod_config.json\": {\"gain\": 0.5}}},\n"
				   "    {\"id\": \"Catalog/Bad/DupSig\", \"title\": \"DupSig\", \"summary\": \"Dup\", \"overrides\": {\"Demo/mod_config.json\": {\"gain\": 0.5}}}\n"
				   "  ]\n"
				   "}\n" );
	presets::PresetCatalogEngine negEngine( pPreRoot, pBaseCfg );
	const auto negVal = negEngine.validateCatalog();
	expect( !negVal.ok(), "synthetic negative preset catalog must fail validation" );
	expect( hasPresetValCode( negVal.errors, presets::PresetValidationCode::SchemaVersionMismatch ),
			"must catch SchemaVersionMismatch" );
	expect( hasPresetValCode( negVal.errors, presets::PresetValidationCode::TypeMismatch ),
			"must catch TypeMismatch" );
	expect( hasPresetValCode( negVal.errors, presets::PresetValidationCode::UnknownKey ),
			"must catch UnknownKey" );
	expect( hasPresetValCode( negVal.errors, presets::PresetValidationCode::MissingBaseConfig ),
			"must catch MissingBaseConfig" );
	expect( hasPresetValCode( negVal.errors, presets::PresetValidationCode::UndeclaredOverlay ),
			"must catch UndeclaredOverlay" );
	expect( hasPresetValCode( negVal.errors, presets::PresetValidationCode::DuplicatePresetId ),
			"must catch DuplicatePresetId" );
	expect( hasPresetValCode( negVal.errors, presets::PresetValidationCode::DuplicateOverridesSignature ),
			"must catch DuplicateOverridesSignature" );

	std::printf( "[PASS] Suite 10: Preset Catalog Engine (discover=%zu in %.2f ms, validate=%llu presets / %llu leaves / 0 errors in %.2f ms, 7-axis compose=%.2f ms)\n",
				 discRes.value(), engine.lastLoadMs(),
				 static_cast<unsigned long long>( valRep.counts.totalPresets ),
				 static_cast<unsigned long long>( valRep.counts.leafKeysValidated ), valRep.counts.elapsedMs,
				 r7.value().elapsedMs );
}

} // namespace

int main() {
	const auto tStart = std::chrono::steady_clock::now();
	try {
		testMirroredConfigs();
		testSymbolToSnakeCaseParity();
		testMirrorAndBoundaries();
		testSchemaEngine();
		testEngineIndexBuilder();
		testUnifiedLinter();
		testSemanticExplainer();
		testModuleScaffolder();
		testDoctorAndCheckPlanner();
		testFullPresetCatalogEngine();
	} catch ( const std::exception& ex ) {
		std::fprintf( stderr, "[FAIL] %s\n", ex.what() );
		return 1;
	}
	const auto tEnd = std::chrono::steady_clock::now();
	const double totalMs = std::chrono::duration<double, std::milli>( tEnd - tStart ).count();
	std::printf( "\n[PASS] EngineGovernanceAndPresetsNativeTest — ALL 10 SUITES PASSED (total wall-clock: %.2f ms)\n",
				 totalMs );
	return 0;
}
