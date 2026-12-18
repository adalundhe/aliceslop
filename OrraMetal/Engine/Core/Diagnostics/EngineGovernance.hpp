#pragma once
#ifndef ORRA_ENGINE_CORE_DIAGNOSTICS_ENGINE_GOVERNANCE_HPP_INCLUDED
#define ORRA_ENGINE_CORE_DIAGNOSTICS_ENGINE_GOVERNANCE_HPP_INCLUDED

// Pure C++20 Header-Only Engine Governance Suite (`engine::core::governance`).
//
// Native sub-15ms formalization of OrraMetal's repository governance toolchain:
//   1. Mirror & Boundary Auditor (`auditMirrorAndBoundaries`)
//   2. Unified Pre-Flight Linter (`runLint`: ODR, MSL, ObjC, bare-detail, macOS
//      signal macros, OSL ban, non-finite JSON, Mermaid syntax, doc relative links
//      + `#anchors`, and config schema drift)
//   3. JSON Schema Draft 2020-12 Compiler & Verifier (`verifySchemas` / `generateSchemas`)
//   4. Machine-Readable Engine Capability Index Builder (`generateEngineIndex`, < 250 KiB)
//   5. Semantic Explainer (`explainQuery`: error codes, presets, config modules/keys,
//      and 6-layer override precedence)
//   6. Engine Module Scaffolder (`scaffoldModule`)
//   7. Workspace Health Doctor (`runDoctor`) & Serialized Check Planner (`planCheck`)
//
// Zero external dependencies, zero Objective-C/Metal coupling, 100% Engine-generic.
// Built directly on `Engine/Core/Config.hpp` and `Engine/Core/PresetCatalogEngine.hpp`.

#include "Engine/Core/Config.hpp"
#include "Engine/Core/Diagnostics/EngineGovernance.h"
#include "Engine/Core/PresetCatalogEngine.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cctype>
#include <cerrno>
#include <charconv>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <limits>
#include <map>
#include <optional>
#include <set>
#include <sstream>
#include <string>
#include <string_view>
#include <thread>
#include <tuple>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#if !defined( _WIN32 )
#include <fcntl.h>
#include <sys/file.h>
#include <unistd.h>
#endif

#if defined( __APPLE__ )
#include <mach/mach_host.h>
#include <mach/mach_init.h>
#include <mach/mach_port.h>
#include <mach/vm_statistics.h>
#include <sys/sysctl.h>
#endif

namespace engine::core::governance {

// ============================================================================
// Mirrored Config Schema
// (`Engine/Config/Core/Diagnostics/engine_governance_config.json`)
// ============================================================================

struct EngineGovernanceConfig {
	uint32_t schemaVersion = 1u;
	bool enabled = true;
	std::string engineDomainDir = "Engine";
	std::string configSubdir = "Config";
	std::string presetsSubdir = "Presets";
	std::string docsSubdir = "Docs";
	std::string testsSubdir = "tests";
	uint32_t expectedConfigSchemaVersion = 1u;
	uint32_t indexSizeLimitBytes = kDefaultIndexSizeLimitBytes;
	uint32_t maxIndexTopTags = 100u;
	uint32_t maxDiagnosticsPerRun = 16384u;
	float doctorSwapWarningMiB = 4096.0f;
	bool auditSiblingConfigDomains = true;
	bool checkDocRelativeLinks = true;
	bool checkDocAnchors = true;
	bool checkDocMermaid = true;
	bool checkConfigDrift = true;
	bool checkShaderOsl = true;
	uint32_t parallelWorkerThreads = 8u;

	[[nodiscard]] static engine::core::ConfigResult<EngineGovernanceConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		EngineGovernanceConfig cfg{};
		cfg.schemaVersion = r.requireSchemaVersion( 1u );
		cfg.enabled = r.requireBool( "enabled" );
		cfg.engineDomainDir = r.requireString( "engine_domain_dir", false );
		cfg.configSubdir = r.requireString( "config_subdir", false );
		cfg.presetsSubdir = r.requireString( "presets_subdir", false );
		cfg.docsSubdir = r.requireString( "docs_subdir", false );
		cfg.testsSubdir = r.requireString( "tests_subdir", false );
		cfg.expectedConfigSchemaVersion = r.requireUint( "expected_config_schema_version", 1u, 1024u );
		cfg.indexSizeLimitBytes = r.requireUint( "index_size_limit_bytes", 16384u, 16777216u );
		cfg.maxIndexTopTags = r.requireUint( "max_index_top_tags", 1u, 4096u );
		cfg.maxDiagnosticsPerRun = r.requireUint( "max_diagnostics_per_run", 1u, 1048576u );
		cfg.doctorSwapWarningMiB = r.requireFloat( "doctor_swap_warning_mib", 0.0f, 1048576.0f );
		cfg.auditSiblingConfigDomains = r.requireBool( "audit_sibling_config_domains" );
		cfg.checkDocRelativeLinks = r.requireBool( "check_doc_relative_links" );
		cfg.checkDocAnchors = r.requireBool( "check_doc_anchors" );
		cfg.checkDocMermaid = r.requireBool( "check_doc_mermaid" );
		cfg.checkConfigDrift = r.requireBool( "check_config_drift" );
		cfg.checkShaderOsl = r.requireBool( "check_shader_osl" );
		cfg.parallelWorkerThreads = r.requireUint( "parallel_worker_threads", 1u, 64u );
		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<EngineGovernanceConfig>( std::move( st ).error() );
		}
		return engine::core::configOk<EngineGovernanceConfig>( std::move( cfg ) );
	}

	[[nodiscard]] static engine::core::ConfigResult<const EngineGovernanceConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<EngineGovernanceConfig>( "Core/Diagnostics/EngineGovernance" );
	}
};

// ============================================================================
// Canonical Diagnostic & Result Types
// ============================================================================

struct GovernanceDiagnostic {
	DiagnosticSeverity severity = DiagnosticSeverity::Error;
	std::string rule{};
	std::string file{};
	uint32_t line = 0u;
	uint32_t col = 0u;
	std::string symbol{};
	std::string feature{};
	std::string message{};
	std::string fixHint{};

	[[nodiscard]] std::string toJson() const {
		std::string out = "{\"severity\":";
		engine::core::detail::appendJsonEscapedString( out, diagnosticSeverityName( severity ) );
		out.append( ",\"rule\":" );
		engine::core::detail::appendJsonEscapedString( out, rule );
		out.append( ",\"file\":" );
		engine::core::detail::appendJsonEscapedString( out, file );
		out.append( ",\"line\":" );
		out.append( std::to_string( line ) );
		out.append( ",\"col\":" );
		out.append( std::to_string( col ) );
		out.append( ",\"symbol\":" );
		engine::core::detail::appendJsonEscapedString( out, symbol );
		out.append( ",\"feature\":" );
		engine::core::detail::appendJsonEscapedString( out, feature );
		out.append( ",\"message\":" );
		engine::core::detail::appendJsonEscapedString( out, message );
		out.append( ",\"fix_hint\":" );
		engine::core::detail::appendJsonEscapedString( out, fixHint );
		out.push_back( '}' );
		return out;
	}
};

// Exact `to_snake_case` / `toSnakeCaseIdentifier` parity including
// `Relightable4Dgs -> relightable4_dgs`, `QBVH4 -> qbvh4`, `TinyNeuralAI -> tiny_neural_ai`.
[[nodiscard]] inline std::string symbolToSnakeCase( std::string_view name ) {
	std::string out;
	out.reserve( name.size() + 8u );
	for ( size_t i = 0u; i < name.size(); ++i ) {
		const unsigned char ch = static_cast<unsigned char>( name[i] );
		if ( std::isupper( ch ) != 0 ) {
			if ( i > 0u ) {
				const unsigned char prev = static_cast<unsigned char>( name[i - 1u] );
				const bool nextLower =
					( i + 1u < name.size() ) && ( std::islower( static_cast<unsigned char>( name[i + 1u] ) ) != 0 );
				if ( prev != '_' && ( std::islower( prev ) != 0 || std::isdigit( prev ) != 0 || nextLower ) ) {
					out.push_back( '_' );
				}
			}
			out.push_back( static_cast<char>( std::tolower( ch ) ) );
		} else {
			out.push_back( static_cast<char>( ch ) );
		}
	}
	return out;
}

[[nodiscard]] inline std::string modulePathToConfigRel( std::string_view modulePath ) {
	std::string cleaned = engine::core::presets::detail::presets_engine::trimAscii( modulePath );
	for ( char& c : cleaned ) {
		if ( c == '\\' ) {
			c = '/';
		}
	}
	static constexpr std::array<std::string_view, 4> kStripPrefixes = {
		"OrraMetal/Engine/Config/", "Engine/Config/", "OrraMetal/Engine/", "Engine/",
	};
	for ( const std::string_view pfx : kStripPrefixes ) {
		if ( engine::core::presets::detail::presets_engine::startsWith( cleaned, pfx ) ) {
			cleaned.erase( 0u, pfx.size() );
			break;
		}
	}
	std::vector<std::string> parts;
	size_t start = 0u;
	while ( start <= cleaned.size() ) {
		const size_t slash = cleaned.find( '/', start );
		const std::string_view seg = ( slash == std::string_view::npos )
										 ? std::string_view( cleaned ).substr( start )
										 : std::string_view( cleaned ).substr( start, slash - start );
		if ( !seg.empty() ) {
			parts.emplace_back( seg );
		}
		if ( slash == std::string_view::npos ) {
			break;
		}
		start = slash + 1u;
	}
	if ( parts.empty() ) {
		return {};
	}
	std::string leaf = parts.back();
	static constexpr std::array<std::string_view, 5> kCodeExts = { ".hpp", ".h", ".metal", ".cpp", ".mm" };
	for ( const std::string_view ext : kCodeExts ) {
		if ( engine::core::presets::detail::presets_engine::endsWith( leaf, ext ) ) {
			leaf.erase( leaf.size() - ext.size() );
			break;
		}
	}
	std::string cfgName;
	if ( engine::core::presets::detail::presets_engine::endsWith( leaf, "_config.json" ) ) {
		cfgName = symbolToSnakeCase( std::string_view( leaf ).substr( 0u, leaf.size() - 12u ) ) + "_config.json";
	} else {
		if ( engine::core::presets::detail::presets_engine::endsWith( leaf, ".json" ) ) {
			leaf.erase( leaf.size() - 5u );
		}
		cfgName = symbolToSnakeCase( leaf ) + "_config.json";
	}
	if ( parts.size() == 1u ) {
		return cfgName;
	}
	std::string out;
	for ( size_t i = 0u; i + 1u < parts.size(); ++i ) {
		out.append( parts[i] );
		out.push_back( '/' );
	}
	out.append( cfgName );
	return out;
}

// Fast linear C++ comment (and optional string literal body) stripper preserving
// exact line numbers and column offsets.
[[nodiscard]] inline std::string stripCppComments( std::string_view text, bool stripStrings = false ) {
	if ( !stripStrings && text.find( "//" ) == std::string_view::npos &&
		 text.find( "/*" ) == std::string_view::npos ) {
		return std::string( text );
	}
	std::string out;
	out.reserve( text.size() );
	const size_t n = text.size();
	size_t i = 0u;
	while ( i < n ) {
		const char ch = text[i];
		// Raw string literal: R"delim(...)delim"
		if ( ch == 'R' && i + 1u < n && text[i + 1u] == '"' ) {
			const bool prevIdent =
				( i > 0u ) && ( std::isalnum( static_cast<unsigned char>( text[i - 1u] ) ) != 0 ||
								text[i - 1u] == '_' );
			if ( !prevIdent ) {
				const size_t lp = text.find( '(', i + 2u );
				if ( lp != std::string_view::npos && lp - ( i + 2u ) <= 16u ) {
					const std::string_view delim = text.substr( i + 2u, lp - ( i + 2u ) );
					bool validDelim = true;
					for ( const char dc : delim ) {
						if ( std::isspace( static_cast<unsigned char>( dc ) ) != 0 || dc == '\\' || dc == ')' ) {
							validDelim = false;
							break;
						}
					}
					if ( validDelim ) {
						std::string endMarker;
						endMarker.reserve( delim.size() + 2u );
						endMarker.push_back( ')' );
						endMarker.append( delim );
						endMarker.push_back( '"' );
						const size_t closePos = text.find( endMarker, lp + 1u );
						if ( closePos != std::string_view::npos ) {
							const size_t endIdx = closePos + endMarker.size();
							if ( !stripStrings ) {
								out.append( text.substr( i, endIdx - i ) );
							} else {
								out.append( "\"\"" );
								for ( size_t k = i + 2u; k < endIdx; ++k ) {
									out.push_back( text[k] == '\n' ? '\n' : ' ' );
								}
							}
							i = endIdx;
							continue;
						}
					}
				}
			}
		}

		// C++14 numeric digit separator (e.g. 60'000u)
		if ( ch == '\'' && i > 0u && i + 1u < n &&
			 std::isxdigit( static_cast<unsigned char>( text[i - 1u] ) ) != 0 &&
			 std::isxdigit( static_cast<unsigned char>( text[i + 1u] ) ) != 0 &&
			 !( i >= 2u && text[i - 2u] == 'u' && text[i - 1u] == '8' ) ) {
			out.push_back( ch );
			++i;
			continue;
		}

		// Standard string or character literal
		if ( ch == '"' || ch == '\'' ) {
			const char quote = ch;
			out.push_back( quote );
			++i;
			while ( i < n ) {
				const char c2 = text[i];
				if ( c2 == '\\' && i + 1u < n ) {
					if ( !stripStrings ) {
						out.push_back( c2 );
						out.push_back( text[i + 1u] );
					} else {
						out.push_back( ' ' );
						out.push_back( text[i + 1u] == '\n' ? '\n' : ' ' );
					}
					i += 2u;
					continue;
				}
				if ( c2 == quote ) {
					out.push_back( quote );
					++i;
					break;
				}
				out.push_back( ( !stripStrings || c2 == '\n' ) ? c2 : ' ' );
				++i;
			}
			continue;
		}

		// Line comment
		if ( ch == '/' && i + 1u < n && text[i + 1u] == '/' ) {
			while ( i < n && text[i] != '\n' ) {
				out.push_back( ' ' );
				++i;
			}
			continue;
		}

		// Block comment
		if ( ch == '/' && i + 1u < n && text[i + 1u] == '*' ) {
			out.append( "  " );
			i += 2u;
			while ( i < n ) {
				if ( text[i] == '*' && i + 1u < n && text[i + 1u] == '/' ) {
					out.append( "  " );
					i += 2u;
					break;
				}
				out.push_back( text[i] == '\n' ? '\n' : ' ' );
				++i;
			}
			continue;
		}

		out.push_back( ch );
		++i;
	}
	return out;
}

// ============================================================================
// Mirror & Boundary Auditor Types
// ============================================================================

struct MirrorBoundaryOptions {
	std::filesystem::path workspaceRoot{};
	bool checkMirror = true;
	bool checkBoundaries = true;
	bool includeTests = false;
	bool auditSiblingConfigDomains = true;
	std::vector<std::string> extraMirrorDomains{};
	std::vector<std::string> forbiddenIncludePrefixes{};
	std::vector<std::string> forbiddenPathLiterals{};
	std::vector<std::string> forbiddenTemplateCalls{};
	std::vector<std::string> allowlistedEngineApiFiles{ "Engine/Core/Config.hpp" };
	std::vector<std::string> forbiddenSymbols{};
	std::vector<std::string> requiredHandsOffPaths{};
};

struct MirrorBoundaryReport {
	MirrorBoundaryCountsPod counts{};
	std::vector<GovernanceDiagnostic> mirrorViolations{};
	std::vector<GovernanceDiagnostic> boundaryViolations{};
	std::string reportJson{};

	[[nodiscard]] bool ok() const noexcept {
		return mirrorViolations.empty() && boundaryViolations.empty();
	}
};

// ============================================================================
// Unified Linter Types
// ============================================================================

struct LintOptions {
	std::filesystem::path workspaceRoot{};
	std::vector<std::filesystem::path> scanPaths{};
	std::vector<std::string> enabledRuleNames{}; // empty = all enabled per config
	bool includeBoundaries = false;
	bool includeConfigDrift = false;
	bool includeDocLinksAndAnchors = true;
	bool includeMermaid = true;
};

struct LintReport {
	LintCountsPod counts{};
	std::map<std::string, size_t> byRule{};
	std::map<std::string, size_t> mermaidDiagramTypes{};
	std::vector<GovernanceDiagnostic> diagnostics{};
	std::string reportJson{};

	[[nodiscard]] bool ok() const noexcept { return counts.errors == 0u; }
};

// ============================================================================
// JSON Schema Draft 2020-12 Engine Types
// ============================================================================

struct SchemaFieldSpec {
	std::string key{};
	SchemaFieldKind kind = SchemaFieldKind::Null;
	std::string readerMethod{};
	bool optional = false;
	std::optional<int64_t> constInt{};
	std::optional<double> minimum{};
	std::optional<double> maximum{};
	std::optional<int64_t> minItems{};
	std::optional<int64_t> maxItems{};
	std::optional<SchemaFieldKind> itemKind{};
	std::optional<double> itemMin{};
	std::optional<double> itemMax{};
	std::optional<int64_t> minLength{};
	bool powerOfTwo = false;
	std::map<std::string, SchemaFieldSpec> children{};
	std::map<std::string, SchemaFieldSpec> itemChildren{};
	bool hasDynamicChildren = false;
	uint32_t line = 0u;
};

struct ConfigSchemaBinding {
	std::string configRel{};
	std::filesystem::path configPath{};
	std::filesystem::path headerPath{};
	std::string structName{};
	uint32_t fromConfigLine = 0u;
	std::map<std::string, SchemaFieldSpec> fields{};
	bool hasDynamicKeys = false;
};

struct SchemaVerifyReport {
	SchemaVerifyCountsPod counts{};
	std::vector<GovernanceDiagnostic> diagnostics{};
	std::string reportJson{};

	[[nodiscard]] bool ok() const noexcept { return counts.errors == 0u; }
};

struct EmittedSchemaEntry {
	std::string configPath{};
	std::string schemaPath{};
	std::string structName{};
	size_t propertyCount = 0u;
	size_t boundedProperties = 0u;
};

struct SchemaGenerateReport {
	std::filesystem::path outDir{};
	std::filesystem::path manifestPath{};
	size_t schemasEmitted = 0u;
	size_t cppBoundSchemas = 0u;
	size_t inferredFallbackSchemas = 0u;
	size_t totalBoundedProperties = 0u;
	double elapsedMs = 0.0;
	std::vector<EmittedSchemaEntry> emitted{};
	std::vector<GovernanceDiagnostic> diagnostics{};

	[[nodiscard]] bool ok() const noexcept {
		for ( const auto& d : diagnostics ) {
			if ( d.severity == DiagnosticSeverity::Error ) {
				return false;
			}
		}
		return true;
	}
};

// ============================================================================
// Engine Capability Index Types
// ============================================================================

struct IndexedStudioEntry {
	std::string name{};
	std::string header{};
	std::optional<std::string> config{};
	std::vector<std::string> namespaces{};
	std::vector<std::string> hooks{};
	std::vector<std::string> includedSubsystems{};
	std::vector<std::string> tests{};
};

struct IndexedSubsystemEntry {
	std::string id{};
	std::string domain{};
	std::string hpp{};
	std::optional<std::string> h{};
	std::optional<std::string> metal{};
	std::optional<std::string> config{};
	std::vector<std::string> namespaces{};
	std::vector<std::string> hooks{};
	std::vector<std::string> tests{};
	std::vector<std::string> frameworks{};
};

struct EngineIndexReport {
	EngineIndexSummaryPod summary{};
	std::filesystem::path outputPath{};
	bool wroteFile = false;
	std::vector<IndexedStudioEntry> studios{};
	std::vector<IndexedSubsystemEntry> subsystems{};
	std::string indexJson{};
	std::vector<GovernanceDiagnostic> diagnostics{};

	[[nodiscard]] bool ok() const noexcept {
		for ( const auto& d : diagnostics ) {
			if ( d.severity == DiagnosticSeverity::Error ) {
				return false;
			}
		}
		return true;
	}
};

// ============================================================================
// Semantic Explainer Types
// ============================================================================

struct OverridePrecedenceLayer {
	uint32_t layer = 0u;
	std::string precedence{};
	std::string name{};
	std::string mechanism{};
	std::string notes{};
};

struct ExplainedErrorMatch {
	std::string enumName{};
	std::string code{};
	std::string qualified{};
	std::string file{};
	uint32_t line = 0u;
	std::string meaning{};
	std::string recovery{};
	std::vector<std::string> members{};
};

struct ExplainedConfigKey {
	std::string moduleRel{};
	std::string configPath{};
	std::string headerPath{};
	std::string structName{};
	std::string key{};
	std::string defaultValueJson{};
	bool presentInBaseJson = false;
	std::optional<SchemaFieldSpec> cppSpec{};
};

struct ExplainReport {
	bool ok = false;
	ExplainKind kind = ExplainKind::Unknown;
	std::string query{};
	std::vector<ExplainedErrorMatch> errorMatches{};
	std::optional<engine::core::presets::PresetInspectReport> presetInspect{};
	std::vector<ExplainedConfigKey> configMatches{};
	size_t presetsOverridingModuleCount = 0u;
	std::vector<std::string> samplePresets{};
	std::vector<OverridePrecedenceLayer> overridePrecedence{};
	std::vector<GovernanceDiagnostic> diagnostics{};
	std::string reportJson{};
};

// ============================================================================
// Module Scaffolder Types
// ============================================================================

struct ScaffoldOptions {
	std::filesystem::path workspaceRoot{};
	std::string moduleSpec{};
	bool withGpu = false;
	bool withBus = false;
	bool dryRun = false;
	bool force = false;
};

struct ScaffoldedFile {
	std::filesystem::path path{};
	std::string relPath{};
	std::string kind{};
	size_t lineCount = 0u;
	size_t byteSize = 0u;
	bool written = false;
	std::string content{};
};

struct ScaffoldReport {
	bool ok = false;
	bool dryRun = false;
	std::string modulePath{};
	std::string cppNamespace{};
	std::string configRelPath{};
	std::vector<ScaffoldedFile> files{};
	std::vector<GovernanceDiagnostic> diagnostics{};
};

// ============================================================================
// Doctor & Check Planner Types
// ============================================================================

struct DoctorSerialLockInfo {
	std::string lockPath{};
	bool lockExists = false;
	bool lockHeld = false;
	DoctorCheckStatus status = DoctorCheckStatus::Ok;
};

struct DoctorIndexFreshnessInfo {
	std::string path{};
	bool exists = false;
	uint64_t bytes = 0u;
	bool within250KiBBudget = false;
	bool fresh = false;
	std::vector<std::string> drift{};
	DoctorCheckStatus status = DoctorCheckStatus::Ok;
};

struct DoctorReport {
	bool ok = true;
	double elapsedMs = 0.0;
	HostMemoryMetricsPod hostMemory{};
	DoctorCheckStatus hostMemoryStatus = DoctorCheckStatus::Ok;
	DoctorSerialLockInfo serialLock{};
	MirrorBoundaryCountsPod configMirrorCounts{};
	DoctorCheckStatus configMirrorStatus = DoctorCheckStatus::Ok;
	engine::core::presets::PresetValidationCountsPod presetsCounts{};
	DoctorCheckStatus presetsStatus = DoctorCheckStatus::Ok;
	DoctorIndexFreshnessInfo engineIndex{};
	LintCountsPod docsCounts{};
	DoctorCheckStatus docsStatus = DoctorCheckStatus::Ok;
	size_t errors = 0u;
	size_t warnings = 0u;
	std::vector<GovernanceDiagnostic> diagnostics{};
	std::string reportJson{};
};

struct CheckPlanStep {
	uint32_t step = 0u;
	std::string name{};
	bool serialized = false;
	std::string lockWrapper{};
	std::vector<std::string> command{};
	std::string description{};
};

struct CheckPlanReport {
	bool ok = true;
	std::string target{};
	std::string resolvedMakeTarget{};
	std::vector<std::string> runnableBinaries{};
	std::vector<std::string> frameworks{};
	std::string concurrencyPolicy{ "serialized_via_serial_unreal_py" };
	std::vector<CheckPlanStep> plan{};
	double elapsedMs = 0.0;
};

// ============================================================================
// Internal Scanners, Parsers & Evaluators (`namespace detail::governance`)
// ============================================================================

namespace detail::governance {

namespace pe = engine::core::presets::detail::presets_engine;

[[nodiscard]] inline bool isSkipDirName( std::string_view name ) noexcept {
	return name == ".git" || name == "__pycache__" || name == "build" || name == "Saved" ||
		   name == "Atelier" || name == "Studies" || name == ".cache";
}

[[nodiscard]] inline bool isCodeExtension( std::string_view ext ) noexcept {
	return ext == ".hpp" || ext == ".h" || ext == ".cpp" || ext == ".mm" || ext == ".inl" || ext == ".metal" ||
		   ext == ".py";
}

[[nodiscard]] inline bool isCppLikeExtension( std::string_view ext ) noexcept {
	return ext == ".hpp" || ext == ".h" || ext == ".cpp" || ext == ".mm" || ext == ".inl" || ext == ".metal";
}

[[nodiscard]] inline bool isIdentStart( char c ) noexcept {
	const unsigned char u = static_cast<unsigned char>( c );
	return std::isalpha( u ) != 0 || c == '_';
}

[[nodiscard]] inline bool isIdentChar( char c ) noexcept {
	const unsigned char u = static_cast<unsigned char>( c );
	return std::isalnum( u ) != 0 || c == '_';
}

[[nodiscard]] inline bool readFileText( const std::filesystem::path& path, std::string& out ) {
	std::ifstream ifs( path, std::ios::binary );
	if ( !ifs ) {
		return false;
	}
	std::ostringstream oss;
	oss << ifs.rdbuf();
	if ( ifs.bad() ) {
		return false;
	}
	out = std::move( oss ).str();
	return true;
}

[[nodiscard]] inline std::vector<std::string_view> splitLinesView( std::string_view text ) {
	std::vector<std::string_view> lines;
	size_t start = 0u;
	while ( start <= text.size() ) {
		const size_t nl = text.find( '\n', start );
		if ( nl == std::string_view::npos ) {
			lines.push_back( text.substr( start ) );
			break;
		}
		size_t end = nl;
		if ( end > start && text[end - 1u] == '\r' ) {
			--end;
		}
		lines.push_back( text.substr( start, end - start ) );
		start = nl + 1u;
	}
	return lines;
}

[[nodiscard]] inline bool isCpp14DigitSep( std::string_view text, size_t idx ) noexcept {
	return idx > 0u && idx + 1u < text.size() && text[idx] == '\'' &&
		   std::isxdigit( static_cast<unsigned char>( text[idx - 1u] ) ) != 0 &&
		   std::isxdigit( static_cast<unsigned char>( text[idx + 1u] ) ) != 0;
}

[[nodiscard]] inline size_t findMatchingDelim( std::string_view text, size_t openIdx, char openCh,
											   char closeCh ) noexcept {
	int depth = 0;
	bool inStr = false;
	char strCh = '\0';
	const size_t n = text.size();
	for ( size_t i = openIdx; i < n; ++i ) {
		const char ch = text[i];
		if ( inStr ) {
			if ( ch == '\\' && i + 1u < n ) {
				++i;
				continue;
			}
			if ( ch == strCh ) {
				inStr = false;
			}
			continue;
		}
		if ( ch == '\'' && isCpp14DigitSep( text, i ) ) {
			continue;
		}
		if ( ch == '"' || ch == '\'' ) {
			inStr = true;
			strCh = ch;
		} else if ( ch == openCh ) {
			++depth;
		} else if ( ch == closeCh ) {
			--depth;
			if ( depth == 0 ) {
				return i;
			}
		}
	}
	return std::string_view::npos;
}

[[nodiscard]] inline std::vector<std::string> splitTopLevelArgs( std::string_view argStr ) {
	std::vector<std::string> args;
	int depthP = 0;
	int depthB = 0;
	int depthA = 0;
	bool inStr = false;
	char strCh = '\0';
	size_t start = 0u;
	const size_t n = argStr.size();
	for ( size_t i = 0u; i < n; ++i ) {
		const char ch = argStr[i];
		if ( inStr ) {
			if ( ch == '\\' && i + 1u < n ) {
				++i;
				continue;
			}
			if ( ch == strCh ) {
				inStr = false;
			}
			continue;
		}
		if ( ch == '\'' && isCpp14DigitSep( argStr, i ) ) {
			continue;
		}
		if ( ch == '"' || ch == '\'' ) {
			inStr = true;
			strCh = ch;
		} else if ( ch == '(' ) {
			++depthP;
		} else if ( ch == ')' ) {
			depthP = std::max( 0, depthP - 1 );
		} else if ( ch == '{' ) {
			++depthB;
		} else if ( ch == '}' ) {
			depthB = std::max( 0, depthB - 1 );
		} else if ( ch == '<' ) {
			++depthA;
		} else if ( ch == '>' && ( i == 0u || argStr[i - 1u] != '-' ) ) {
			depthA = std::max( 0, depthA - 1 );
		} else if ( ch == ',' && depthP == 0 && depthB == 0 && depthA == 0 ) {
			args.push_back( pe::trimAscii( argStr.substr( start, i - start ) ) );
			start = i + 1u;
		}
	}
	const std::string tail = pe::trimAscii( argStr.substr( start ) );
	if ( !tail.empty() ) {
		args.push_back( tail );
	}
	return args;
}

[[nodiscard]] inline std::optional<std::string> extractQuotedStringLiteral( std::string_view raw ) {
	const std::string t = pe::trimAscii( raw );
	if ( t.size() < 2u || t.front() != '"' || t.back() != '"' ) {
		return std::nullopt;
	}
	std::string out;
	out.reserve( t.size() - 2u );
	for ( size_t i = 1u; i + 1u < t.size(); ++i ) {
		if ( t[i] == '\\' && i + 2u < t.size() ) {
			out.push_back( t[i + 1u] );
			++i;
		} else if ( t[i] == '"' ) {
			return std::nullopt;
		} else {
			out.push_back( t[i] );
		}
	}
	return out;
}

// Extracts `#include "..."`, `#import "..."`, and `__has_include("...")` targets from a line.
inline void extractIncludesOnLine( std::string_view line, std::vector<std::string>& out,
								   bool& isDirectiveLine ) {
	isDirectiveLine = false;
	size_t i = 0u;
	while ( i < line.size() && ( line[i] == ' ' || line[i] == '\t' ) ) {
		++i;
	}
	if ( i < line.size() && line[i] == '#' ) {
		++i;
		while ( i < line.size() && ( line[i] == ' ' || line[i] == '\t' ) ) {
			++i;
		}
		if ( pe::startsWith( line.substr( i ), "include" ) || pe::startsWith( line.substr( i ), "import" ) ) {
			const size_t kwLen = pe::startsWith( line.substr( i ), "include" ) ? 7u : 6u;
			size_t j = i + kwLen;
			if ( j < line.size() && ( line[j] == ' ' || line[j] == '\t' || line[j] == '"' || line[j] == '<' ) ) {
				while ( j < line.size() && ( line[j] == ' ' || line[j] == '\t' ) ) {
					++j;
				}
				if ( j < line.size() && ( line[j] == '"' || line[j] == '<' ) ) {
					const char close = ( line[j] == '"' ) ? '"' : '>';
					const size_t end = line.find( close, j + 1u );
					if ( end != std::string_view::npos ) {
						out.emplace_back( line.substr( j + 1u, end - ( j + 1u ) ) );
						isDirectiveLine = true;
					}
				}
			}
		}
	}

	size_t pos = 0u;
	while ( ( pos = line.find( "__has_include", pos ) ) != std::string_view::npos ) {
		pos += 13u;
		while ( pos < line.size() && std::isspace( static_cast<unsigned char>( line[pos] ) ) != 0 ) {
			++pos;
		}
		if ( pos >= line.size() || line[pos] != '(' ) {
			continue;
		}
		++pos;
		while ( pos < line.size() && std::isspace( static_cast<unsigned char>( line[pos] ) ) != 0 ) {
			++pos;
		}
		if ( pos < line.size() && ( line[pos] == '"' || line[pos] == '<' ) ) {
			const char close = ( line[pos] == '"' ) ? '"' : '>';
			const size_t end = line.find( close, pos + 1u );
			if ( end != std::string_view::npos ) {
				out.emplace_back( line.substr( pos + 1u, end - ( pos + 1u ) ) );
				pos = end + 1u;
			}
		}
	}
}

// Extracts standard "..." and raw R"d(...)d" string literals on a comment-stripped line.
inline void extractCppStringLiteralsOnLine( std::string_view line, std::vector<std::string>& out ) {
	const size_t n = line.size();
	size_t i = 0u;
	while ( i < n ) {
		if ( line[i] == 'R' && i + 1u < n && line[i + 1u] == '"' ) {
			const bool prevIdent = ( i > 0u ) && isIdentChar( line[i - 1u] );
			if ( !prevIdent ) {
				const size_t lp = line.find( '(', i + 2u );
				if ( lp != std::string_view::npos && lp - ( i + 2u ) <= 16u ) {
					const std::string_view delim = line.substr( i + 2u, lp - ( i + 2u ) );
					std::string endMark = ")" + std::string( delim ) + "\"";
					const size_t closePos = line.find( endMark, lp + 1u );
					if ( closePos != std::string_view::npos ) {
						out.emplace_back( line.substr( lp + 1u, closePos - ( lp + 1u ) ) );
						i = closePos + endMark.size();
						continue;
					}
				}
			}
		}
		if ( line[i] == '"' ) {
			const size_t start = i + 1u;
			++i;
			while ( i < n ) {
				if ( line[i] == '\\' && i + 1u < n ) {
					i += 2u;
					continue;
				}
				if ( line[i] == '"' ) {
					out.emplace_back( line.substr( start, i - start ) );
					++i;
					break;
				}
				++i;
			}
			continue;
		}
		++i;
	}
}

// Blanks string literals on a single line for non-string code scans.
[[nodiscard]] inline std::string blankCppStringsOnLine( std::string_view line ) {
	std::string out;
	out.reserve( line.size() );
	const size_t n = line.size();
	size_t i = 0u;
	while ( i < n ) {
		if ( line[i] == '"' ) {
			out.push_back( '"' );
			++i;
			while ( i < n ) {
				if ( line[i] == '\\' && i + 1u < n ) {
					out.append( "  " );
					i += 2u;
					continue;
				}
				if ( line[i] == '"' ) {
					out.push_back( '"' );
					++i;
					break;
				}
				out.push_back( ' ' );
				++i;
			}
			continue;
		}
		out.push_back( line[i] );
		++i;
	}
	return out;
}

// Checks `(.|->|::)\s*(template\s+)?<fnName>\s*<` on a string-stripped code line.
[[nodiscard]] inline bool lineHasMemberTemplateCall( std::string_view codeLine, std::string_view fnName ) noexcept {
	if ( fnName.empty() ) {
		return false;
	}
	size_t pos = 0u;
	while ( ( pos = codeLine.find( fnName, pos ) ) != std::string_view::npos ) {
		const size_t afterName = pos + fnName.size();
		if ( pos > 0u && isIdentChar( codeLine[pos - 1u] ) ) {
			pos = afterName;
			continue;
		}
		if ( afterName < codeLine.size() && isIdentChar( codeLine[afterName] ) ) {
			pos = afterName;
			continue;
		}
		// Check trailing `<`
		size_t k = afterName;
		while ( k < codeLine.size() && ( codeLine[k] == ' ' || codeLine[k] == '\t' ) ) {
			++k;
		}
		if ( k >= codeLine.size() || codeLine[k] != '<' ) {
			pos = afterName;
			continue;
		}
		// Check preceding `.`, `->`, or `::` (optionally after `template`)
		size_t b = pos;
		while ( b > 0u && ( codeLine[b - 1u] == ' ' || codeLine[b - 1u] == '\t' ) ) {
			--b;
		}
		if ( b >= 8u && codeLine.substr( b - 8u, 8u ) == "template" &&
			 ( b == 8u || !isIdentChar( codeLine[b - 9u] ) ) ) {
			b -= 8u;
			while ( b > 0u && ( codeLine[b - 1u] == ' ' || codeLine[b - 1u] == '\t' ) ) {
				--b;
			}
		}
		if ( b >= 1u && codeLine[b - 1u] == '.' ) {
			return true;
		}
		if ( b >= 2u &&
			 ( ( codeLine[b - 2u] == '-' && codeLine[b - 1u] == '>' ) ||
			   ( codeLine[b - 2u] == ':' && codeLine[b - 1u] == ':' ) ) ) {
			return true;
		}
		pos = afterName;
	}
	return false;
}

// Matches forbidden symbols with exact parity to `check-config-mirror.py`:
//   PascalCase: `(?<![A-Z])(Sym)(?=[A-Z0-9_]|\b)`
//   Snake/lower: `(?<![A-Za-z])(tok)(?![A-Za-z])` (case-insensitive)
struct CompiledSymbolMatcher {
	std::vector<std::string> pascalSymbols{};
	std::vector<std::string> snakeTokensLower{};

	explicit CompiledSymbolMatcher( const std::vector<std::string>& symbols ) {
		pascalSymbols = symbols;
		std::set<std::string> toks;
		for ( const auto& s : symbols ) {
			if ( s.empty() ) {
				continue;
			}
			toks.insert( symbolToSnakeCase( s ) );
			toks.insert( pe::toLowerAscii( s ) );
		}
		snakeTokensLower.assign( toks.begin(), toks.end() );
		std::sort( snakeTokensLower.begin(), snakeTokensLower.end(),
				   []( const std::string& a, const std::string& b ) {
					   if ( a.size() != b.size() ) {
						   return a.size() > b.size();
					   }
					   return a < b;
				   } );
	}

	[[nodiscard]] bool empty() const noexcept { return pascalSymbols.empty(); }

	[[nodiscard]] std::vector<std::string> findMatches( std::string_view line ) const {
		if ( pascalSymbols.empty() || line.empty() ) {
			return {};
		}
		std::vector<std::tuple<size_t, size_t, std::string>> spans;
		for ( const auto& sym : pascalSymbols ) {
			if ( sym.empty() ) {
				continue;
			}
			size_t pos = 0u;
			while ( ( pos = line.find( sym, pos ) ) != std::string_view::npos ) {
				const size_t end = pos + sym.size();
				const bool leftOk =
					( pos == 0u ) || ( std::isupper( static_cast<unsigned char>( line[pos - 1u] ) ) == 0 );
				const bool rightOk =
					( end == line.size() ) || ( std::isupper( static_cast<unsigned char>( line[end] ) ) != 0 ) ||
					( std::isdigit( static_cast<unsigned char>( line[end] ) ) != 0 ) || line[end] == '_' ||
					!isIdentChar( line[end] );
				if ( leftOk && rightOk ) {
					spans.emplace_back( pos, end, sym );
				}
				pos = end;
			}
		}

		const std::string lineLow = pe::toLowerAscii( line );
		for ( const auto& tok : snakeTokensLower ) {
			if ( tok.empty() ) {
				continue;
			}
			size_t pos = 0u;
			while ( ( pos = lineLow.find( tok, pos ) ) != std::string_view::npos ) {
				const size_t end = pos + tok.size();
				const bool leftOk =
					( pos == 0u ) || ( std::isalpha( static_cast<unsigned char>( lineLow[pos - 1u] ) ) == 0 );
				const bool rightOk =
					( end == lineLow.size() ) ||
					( std::isalpha( static_cast<unsigned char>( lineLow[end] ) ) == 0 );
				if ( leftOk && rightOk ) {
					bool covered = false;
					for ( const auto& [ms, me, _] : spans ) {
						(void)_;
						if ( ms <= pos && end <= me ) {
							covered = true;
							break;
						}
					}
					if ( !covered ) {
						spans.emplace_back( pos, end, std::string( line.substr( pos, tok.size() ) ) );
					}
				}
				pos = end;
			}
		}

		std::sort( spans.begin(), spans.end(),
				   []( const auto& a, const auto& b ) { return std::get<0>( a ) < std::get<0>( b ); } );
		std::vector<std::string> out;
		out.reserve( spans.size() );
		for ( auto& [s, e, sym] : spans ) {
			(void)s;
			(void)e;
			out.push_back( std::move( sym ) );
		}
		return out;
	}
};

// Strips Python `#` comments outside string literals preserving line count.
[[nodiscard]] inline std::string stripPythonComments( std::string_view raw ) {
	std::string out;
	out.reserve( raw.size() );
	const size_t n = raw.size();
	size_t i = 0u;
	while ( i < n ) {
		const char ch = raw[i];
		if ( ch == '"' || ch == '\'' ) {
			const bool triple = ( i + 2u < n && raw[i + 1u] == ch && raw[i + 2u] == ch );
			if ( triple ) {
				out.append( raw.substr( i, 3u ) );
				i += 3u;
				while ( i < n ) {
					if ( raw[i] == '\\' && i + 1u < n ) {
						out.push_back( raw[i] );
						out.push_back( raw[i + 1u] );
						i += 2u;
						continue;
					}
					if ( i + 2u < n && raw[i] == ch && raw[i + 1u] == ch && raw[i + 2u] == ch ) {
						out.append( raw.substr( i, 3u ) );
						i += 3u;
						break;
					}
					out.push_back( raw[i] );
					++i;
				}
			} else {
				out.push_back( ch );
				++i;
				while ( i < n ) {
					if ( raw[i] == '\\' && i + 1u < n ) {
						out.push_back( raw[i] );
						out.push_back( raw[i + 1u] );
						i += 2u;
						continue;
					}
					out.push_back( raw[i] );
					if ( raw[i] == ch || raw[i] == '\n' ) {
						++i;
						break;
					}
					++i;
				}
			}
			continue;
		}
		if ( ch == '#' ) {
			while ( i < n && raw[i] != '\n' ) {
				out.push_back( ' ' );
				++i;
			}
			continue;
		}
		out.push_back( ch );
		++i;
	}
	return out;
}

// ============================================================================
// C++ Numeric Expression Evaluator (exact parity with `schema_gen.py`)
// ============================================================================

[[nodiscard]] inline std::optional<double> evalCppNumericExpr( std::string_view exprRaw ) {
	std::string s = pe::trimAscii( exprRaw );
	if ( s.empty() ) {
		return std::nullopt;
	}
	while ( s.size() >= 2u && s.front() == '(' && s.back() == ')' ) {
		if ( findMatchingDelim( s, 0u, '(', ')' ) == s.size() - 1u ) {
			s = pe::trimAscii( std::string_view( s ).substr( 1u, s.size() - 2u ) );
		} else {
			break;
		}
	}
	if ( s.find( "numeric_limits" ) != std::string::npos ) {
		std::string compact;
		compact.reserve( s.size() );
		for ( const char c : s ) {
			if ( std::isspace( static_cast<unsigned char>( c ) ) == 0 ) {
				compact.push_back( c );
			}
		}
		if ( compact == "std::numeric_limits<uint32_t>::max()" ) {
			return 4294967295.0;
		}
		if ( compact == "std::numeric_limits<int32_t>::max()" ) {
			return 2147483647.0;
		}
		if ( compact == "std::numeric_limits<int32_t>::min()" ) {
			return -2147483648.0;
		}
		return std::nullopt;
	}

	// Strip static_cast<...>(inner)
	if ( pe::startsWith( s, "static_cast" ) ) {
		const size_t lt = s.find( '<', 11u );
		const size_t gt = ( lt != std::string::npos ) ? findMatchingDelim( s, lt, '<', '>' ) : std::string::npos;
		if ( gt != std::string::npos ) {
			const size_t lp = s.find( '(', gt + 1u );
			if ( lp != std::string::npos && s.back() == ')' && findMatchingDelim( s, lp, '(', ')' ) == s.size() - 1u ) {
				return evalCppNumericExpr( std::string_view( s ).substr( lp + 1u, s.size() - 1u - ( lp + 1u ) ) );
			}
		}
	}

	// Strip C++14 digit separators
	std::string cleaned;
	cleaned.reserve( s.size() );
	for ( size_t i = 0u; i < s.size(); ++i ) {
		if ( s[i] == '\'' && isCpp14DigitSep( s, i ) ) {
			continue;
		}
		cleaned.push_back( s[i] );
	}

	// Bit shift: `a << b`
	if ( const size_t sh = cleaned.find( "<<" ); sh != std::string::npos ) {
		auto lhs = evalCppNumericExpr( std::string_view( cleaned ).substr( 0u, sh ) );
		auto rhs = evalCppNumericExpr( std::string_view( cleaned ).substr( sh + 2u ) );
		if ( lhs.has_value() && rhs.has_value() && *lhs >= 0.0 && *rhs >= 0.0 && *rhs <= 53.0 ) {
			const uint64_t a = static_cast<uint64_t>( *lhs );
			const uint32_t b = static_cast<uint32_t>( *rhs );
			return static_cast<double>( a << b );
		}
		return std::nullopt;
	}

	// Simple constant product: `1024u * 1024u`
	if ( cleaned.find( '*' ) != std::string::npos ) {
		double prod = 1.0;
		size_t start = 0u;
		while ( start <= cleaned.size() ) {
			const size_t star = cleaned.find( '*', start );
			const std::string_view part =
				( star == std::string::npos ) ? std::string_view( cleaned ).substr( start )
											  : std::string_view( cleaned ).substr( start, star - start );
			auto v = evalCppNumericExpr( part );
			if ( !v.has_value() ) {
				return std::nullopt;
			}
			prod *= *v;
			if ( star == std::string::npos ) {
				break;
			}
			start = star + 1u;
		}
		return std::isfinite( prod ) ? std::optional<double>( prod ) : std::nullopt;
	}

	// Strip trailing C++ numeric type suffixes (f, F, u, U, l, L)
	std::string num = pe::trimAscii( cleaned );
	if ( num.empty() ) {
		return std::nullopt;
	}
	bool isHex = false;
	{
		size_t p = ( num[0] == '+' || num[0] == '-' ) ? 1u : 0u;
		if ( p + 2u <= num.size() && num[p] == '0' && ( num[p + 1u] == 'x' || num[p + 1u] == 'X' ) ) {
			isHex = true;
		}
	}
	while ( !num.empty() ) {
		const char back = num.back();
		if ( back == 'u' || back == 'U' || back == 'l' || back == 'L' ||
			 ( !isHex && ( back == 'f' || back == 'F' ) ) ) {
			num.pop_back();
		} else {
			break;
		}
	}
	if ( num.empty() ) {
		return std::nullopt;
	}

	if ( isHex ) {
		size_t p = 0u;
		bool neg = false;
		if ( num[0] == '-' ) {
			neg = true;
			p = 1u;
		} else if ( num[0] == '+' ) {
			p = 1u;
		}
		p += 2u; // skip 0x
		if ( p >= num.size() ) {
			return std::nullopt;
		}
		uint64_t val = 0u;
		for ( ; p < num.size(); ++p ) {
			const char c = num[p];
			uint32_t d = 0u;
			if ( c >= '0' && c <= '9' ) {
				d = static_cast<uint32_t>( c - '0' );
			} else if ( c >= 'a' && c <= 'f' ) {
				d = 10u + static_cast<uint32_t>( c - 'a' );
			} else if ( c >= 'A' && c <= 'F' ) {
				d = 10u + static_cast<uint32_t>( c - 'A' );
			} else {
				return std::nullopt;
			}
			val = ( val << 4u ) | d;
		}
		return neg ? -static_cast<double>( val ) : static_cast<double>( val );
	}

	// Verify pure decimal/float literal syntax before strtod
	size_t idx = ( num[0] == '+' || num[0] == '-' ) ? 1u : 0u;
	bool sawDigit = false;
	while ( idx < num.size() && std::isdigit( static_cast<unsigned char>( num[idx] ) ) != 0 ) {
		sawDigit = true;
		++idx;
	}
	if ( idx < num.size() && num[idx] == '.' ) {
		++idx;
		while ( idx < num.size() && std::isdigit( static_cast<unsigned char>( num[idx] ) ) != 0 ) {
			sawDigit = true;
			++idx;
		}
	}
	if ( !sawDigit ) {
		return std::nullopt;
	}
	if ( idx < num.size() && ( num[idx] == 'e' || num[idx] == 'E' ) ) {
		++idx;
		if ( idx < num.size() && ( num[idx] == '+' || num[idx] == '-' ) ) {
			++idx;
		}
		bool sawExp = false;
		while ( idx < num.size() && std::isdigit( static_cast<unsigned char>( num[idx] ) ) != 0 ) {
			sawExp = true;
			++idx;
		}
		if ( !sawExp ) {
			return std::nullopt;
		}
	}
	if ( idx != num.size() ) {
		return std::nullopt;
	}

	double val = 0.0;
	if ( !engine::core::detail::parseStrictDouble( num, val ) ) {
		return std::nullopt;
	}
	return val;
}

[[nodiscard]] inline uint32_t countNewlines( std::string_view s ) noexcept {
	uint32_t c = 0u;
	for ( const char ch : s ) {
		if ( ch == '\n' ) {
			++c;
		}
	}
	return c;
}

// ============================================================================
// C++ Primary Namespace & Hook Extractor (parity with `common.py` & `index_gen.py`)
// ============================================================================

[[nodiscard]] inline std::vector<std::string> extractPrimaryNamespaces( std::string_view raw ) {
	const std::string stripped = stripCppComments( raw, true );
	std::string code;
	code.reserve( stripped.size() );
	for ( const std::string_view ln : splitLinesView( stripped ) ) {
		size_t b = 0u;
		while ( b < ln.size() && ( ln[b] == ' ' || ln[b] == '\t' ) ) {
			++b;
		}
		if ( b < ln.size() && ln[b] == '#' ) {
			code.push_back( '\n' );
		} else {
			code.append( ln );
			code.push_back( '\n' );
		}
	}

	std::set<std::string> found;
	int braceDepth = 0;
	std::vector<std::pair<int, std::vector<std::string>>> nsStack;
	const size_t n = code.size();
	size_t i = 0u;
	while ( i < n ) {
		const char c = code[i];
		if ( c == '{' ) {
			++braceDepth;
			++i;
			continue;
		}
		if ( c == '}' ) {
			if ( !nsStack.empty() && nsStack.back().first == braceDepth ) {
				nsStack.pop_back();
			}
			braceDepth = std::max( 0, braceDepth - 1 );
			++i;
			continue;
		}
		if ( isIdentStart( c ) ) {
			const size_t start = i;
			while ( i < n && isIdentChar( code[i] ) ) {
				++i;
			}
			const std::string_view tok = std::string_view( code ).substr( start, i - start );
			if ( tok == "using" ) {
				size_t j = i;
				while ( j < n && std::isspace( static_cast<unsigned char>( code[j] ) ) != 0 ) {
					++j;
				}
				if ( pe::startsWith( std::string_view( code ).substr( j ), "namespace" ) &&
					 ( j + 9u >= n || !isIdentChar( code[j + 9u] ) ) ) {
					i = j + 9u;
				}
				continue;
			}
			if ( tok == "namespace" ) {
				size_t j = i;
				while ( j < n && std::isspace( static_cast<unsigned char>( code[j] ) ) != 0 ) {
					++j;
				}
				if ( j < n && code[j] == '{' ) {
					++braceDepth;
					nsStack.emplace_back( braceDepth, std::vector<std::string>{} );
					i = j + 1u;
					continue;
				}
				std::vector<std::string> parts;
				bool okNs = false;
				while ( j < n && isIdentStart( code[j] ) ) {
					const size_t ps = j;
					while ( j < n && isIdentChar( code[j] ) ) {
						++j;
					}
					parts.emplace_back( std::string_view( code ).substr( ps, j - ps ) );
					while ( j < n && std::isspace( static_cast<unsigned char>( code[j] ) ) != 0 ) {
						++j;
					}
					if ( j + 1u < n && code[j] == ':' && code[j + 1u] == ':' ) {
						j += 2u;
						while ( j < n && std::isspace( static_cast<unsigned char>( code[j] ) ) != 0 ) {
							++j;
						}
						continue;
					}
					if ( j < n && code[j] == '{' ) {
						okNs = true;
					}
					break;
				}
				if ( okNs ) {
					++braceDepth;
					nsStack.emplace_back( braceDepth, parts );
					std::vector<std::string> fullParts;
					for ( const auto& [_, segs] : nsStack ) {
						(void)_;
						fullParts.insert( fullParts.end(), segs.begin(), segs.end() );
					}
					bool isInternal = false;
					for ( const auto& seg : fullParts ) {
						if ( seg == "detail" || pe::endsWith( seg, "_detail" ) || seg == "internal" ) {
							isInternal = true;
							break;
						}
					}
					if ( !isInternal && !fullParts.empty() ) {
						std::string joined;
						for ( size_t k = 0u; k < fullParts.size(); ++k ) {
							if ( k > 0u ) {
								joined.append( "::" );
							}
							joined.append( fullParts[k] );
						}
						found.insert( std::move( joined ) );
					}
					i = j + 1u;
					continue;
				}
			}
			continue;
		}
		++i;
	}

	std::vector<std::string> result;
	for ( const auto& ns : found ) {
		const std::string pfx = ns + "::";
		bool isStrictPrefix = false;
		for ( const auto& other : found ) {
			if ( other != ns && pe::startsWith( other, pfx ) ) {
				isStrictPrefix = true;
				break;
			}
		}
		if ( !isStrictPrefix ) {
			result.push_back( ns );
		}
	}
	return result;
}

[[nodiscard]] inline bool hasWholeWord( std::string_view text, std::string_view word ) noexcept {
	size_t pos = 0u;
	while ( ( pos = text.find( word, pos ) ) != std::string_view::npos ) {
		const size_t end = pos + word.size();
		const bool lOk = ( pos == 0u ) || !isIdentChar( text[pos - 1u] );
		const bool rOk = ( end == text.size() ) || !isIdentChar( text[end] );
		if ( lOk && rOk ) {
			return true;
		}
		pos = end;
	}
	return false;
}

// ============================================================================
// Markdown Heading Slug (GFM), Relative Links, `#anchors`, and Mermaid Checks
// ============================================================================

[[nodiscard]] inline std::string stripMarkdownInlineFormatting( std::string_view text ) {
	std::string out;
	out.reserve( text.size() );
	const size_t n = text.size();
	size_t i = 0u;
	while ( i < n ) {
		if ( text[i] == '[' ) {
			const size_t rb = text.find( ']', i + 1u );
			if ( rb != std::string_view::npos && rb + 1u < n && text[rb + 1u] == '(' ) {
				const size_t rp = text.find( ')', rb + 2u );
				if ( rp != std::string_view::npos ) {
					out.append( stripMarkdownInlineFormatting( text.substr( i + 1u, rb - ( i + 1u ) ) ) );
					i = rp + 1u;
					continue;
				}
			}
		}
		if ( text[i] == '`' || text[i] == '*' ) {
			++i;
			continue;
		}
		out.push_back( text[i] );
		++i;
	}
	return out;
}

[[nodiscard]] inline std::string githubHeadingSlug( std::string_view headingRaw, bool collapseDashes = false ) {
	std::string cleaned = stripMarkdownInlineFormatting( pe::trimAscii( headingRaw ) );
	// Strip trailing ATX closing hashes
	while ( !cleaned.empty() && cleaned.back() == '#' ) {
		cleaned.pop_back();
	}
	cleaned = pe::trimAscii( cleaned );

	std::string slug;
	slug.reserve( cleaned.size() );
	for ( const unsigned char ch : cleaned ) {
		if ( std::isalnum( ch ) != 0 ) {
			slug.push_back( static_cast<char>( std::tolower( ch ) ) );
		} else if ( ch == ' ' || ch == '-' ) {
			if ( !collapseDashes || ( !slug.empty() && slug.back() != '-' ) ) {
				slug.push_back( '-' );
			}
		} else if ( ch == '_' ) {
			slug.push_back( '_' );
		}
	}
	if ( collapseDashes ) {
		while ( !slug.empty() && slug.back() == '-' ) {
			slug.pop_back();
		}
	}
	return slug;
}

[[nodiscard]] inline std::unordered_set<std::string> extractMarkdownAnchors( std::string_view mdText ) {
	std::unordered_set<std::string> anchors;
	std::unordered_map<std::string, uint32_t> seenBase;
	bool inFence = false;
	char fenceChar = '`';
	size_t fenceLen = 0u;

	for ( const std::string_view line : splitLinesView( mdText ) ) {
		size_t b = 0u;
		while ( b < line.size() && line[b] == ' ' && b < 3u ) {
			++b;
		}
		const std::string_view trimmed = line.substr( b );
		if ( !trimmed.empty() && ( trimmed[0] == '`' || trimmed[0] == '~' ) ) {
			size_t run = 0u;
			while ( run < trimmed.size() && trimmed[run] == trimmed[0] ) {
				++run;
			}
			if ( run >= 3u ) {
				if ( !inFence ) {
					inFence = true;
					fenceChar = trimmed[0];
					fenceLen = run;
				} else if ( trimmed[0] == fenceChar && run >= fenceLen ) {
					inFence = false;
				}
				continue;
			}
		}
		if ( inFence ) {
			continue;
		}

		// ATX heading: `# ...` through `###### ...`
		if ( !trimmed.empty() && trimmed[0] == '#' ) {
			size_t hashes = 0u;
			while ( hashes < trimmed.size() && hashes < 6u && trimmed[hashes] == '#' ) {
				++hashes;
			}
			if ( hashes >= 1u && hashes <= 6u && hashes < trimmed.size() &&
				 ( trimmed[hashes] == ' ' || trimmed[hashes] == '\t' ) ) {
				const std::string_view title = trimmed.substr( hashes + 1u );
				const std::string exact = githubHeadingSlug( title, false );
				const std::string collapsed = githubHeadingSlug( title, true );
				if ( !exact.empty() ) {
					const uint32_t count = seenBase[exact]++;
					if ( count == 0u ) {
						anchors.insert( exact );
					} else {
						anchors.insert( exact + "-" + std::to_string( count ) );
					}
				}
				if ( !collapsed.empty() ) {
					anchors.insert( collapsed );
				}
			}
		}

		// Explicit HTML anchors: `<a id="...">` or `<a name="...">`
		size_t pos = 0u;
		while ( ( pos = line.find( "<a ", pos ) ) != std::string_view::npos ) {
			const size_t gt = line.find( '>', pos + 3u );
			if ( gt == std::string_view::npos ) {
				break;
			}
			const std::string_view tag = line.substr( pos, gt - pos );
			for ( const std::string_view attr : { std::string_view( "id=\"" ), std::string_view( "name=\"" ) } ) {
				if ( const size_t ap = tag.find( attr ); ap != std::string_view::npos ) {
					const size_t vs = ap + attr.size();
					const size_t ve = tag.find( '"', vs );
					if ( ve != std::string_view::npos ) {
						anchors.insert( pe::toLowerAscii( tag.substr( vs, ve - vs ) ) );
					}
				}
			}
			pos = gt + 1u;
		}
	}
	return anchors;
}

[[nodiscard]] inline bool isExternalLinkScheme( std::string_view target ) noexcept {
	const std::string low = pe::toLowerAscii( target.substr( 0u, std::min<size_t>( target.size(), 16u ) ) );
	return pe::startsWith( low, "http://" ) || pe::startsWith( low, "https://" ) ||
		   pe::startsWith( low, "mailto:" ) || pe::startsWith( low, "file://" ) ||
		   pe::startsWith( low, "orra://" ) || pe::startsWith( low, "data:" ) ||
		   pe::startsWith( low, "tel:" ) || pe::startsWith( low, "javascript:" ) ||
		   pe::startsWith( low, "conversation://" );
}

[[nodiscard]] inline std::string urlDecodeBasic( std::string_view s ) {
	std::string out;
	out.reserve( s.size() );
	for ( size_t i = 0u; i < s.size(); ++i ) {
		if ( s[i] == '%' && i + 2u < s.size() &&
			 std::isxdigit( static_cast<unsigned char>( s[i + 1u] ) ) != 0 &&
			 std::isxdigit( static_cast<unsigned char>( s[i + 2u] ) ) != 0 ) {
			auto hexNib = []( char c ) -> unsigned int {
				if ( c >= '0' && c <= '9' ) {
					return static_cast<unsigned int>( c - '0' );
				}
				if ( c >= 'a' && c <= 'f' ) {
					return 10u + static_cast<unsigned int>( c - 'a' );
				}
				return 10u + static_cast<unsigned int>( c - 'A' );
			};
			out.push_back( static_cast<char>( ( hexNib( s[i + 1u] ) << 4u ) | hexNib( s[i + 2u] ) ) );
			i += 2u;
		} else {
			out.push_back( s[i] );
		}
	}
	return out;
}

[[nodiscard]] inline bool isLineRangeAnchor( std::string_view anchor ) noexcept {
	if ( anchor.size() < 2u || ( anchor[0] != 'L' && anchor[0] != 'l' ) ) {
		return false;
	}
	size_t i = 1u;
	if ( std::isdigit( static_cast<unsigned char>( anchor[i] ) ) == 0 ) {
		return false;
	}
	while ( i < anchor.size() && std::isdigit( static_cast<unsigned char>( anchor[i] ) ) != 0 ) {
		++i;
	}
	if ( i == anchor.size() ) {
		return true;
	}
	if ( anchor[i] == '-' && i + 2u <= anchor.size() ) {
		++i;
		if ( anchor[i] == 'L' || anchor[i] == 'l' ) {
			++i;
		}
		bool sawDigit = false;
		while ( i < anchor.size() && std::isdigit( static_cast<unsigned char>( anchor[i] ) ) != 0 ) {
			sawDigit = true;
			++i;
		}
		return sawDigit && i == anchor.size();
	}
	return false;
}

[[nodiscard]] inline bool isSupportedMermaidType( std::string_view kind ) noexcept {
	return kind == "flowchart" || kind == "graph" || kind == "sequenceDiagram" || kind == "stateDiagram-v2" ||
		   kind == "stateDiagram" || kind == "classDiagram" || kind == "erDiagram" || kind == "xychart-beta";
}

[[nodiscard]] inline bool hasUnescapedSequenceSemicolon( std::string_view labelPart, size_t& outPos ) noexcept {
	const size_t n = labelPart.size();
	for ( size_t i = 0u; i < n; ++i ) {
		if ( labelPart[i] != ';' ) {
			continue;
		}
		// Check if preceded by `#digits`, `&#digits`, `&#xhex`, or `&alnum`
		bool isEntity = false;
		if ( i >= 2u ) {
			size_t b = i;
			while ( b > 0u && std::isalnum( static_cast<unsigned char>( labelPart[b - 1u] ) ) != 0 ) {
				--b;
			}
			if ( b < i ) {
				if ( b >= 1u && labelPart[b - 1u] == '#' ) {
					isEntity = true;
				} else if ( b >= 1u && labelPart[b - 1u] == '&' ) {
					isEntity = true;
				}
			}
		}
		if ( !isEntity ) {
			outPos = i;
			return true;
		}
	}
	return false;
}

// ============================================================================
// C++ `fromConfig(...)` & `ConfigReader::require*` Parser (`schema_gen.py`)
// ============================================================================

[[nodiscard]] inline std::optional<double> cleanSchemaNum( std::optional<double> v, bool isInt ) noexcept {
	if ( !v.has_value() || !std::isfinite( *v ) ) {
		return std::nullopt;
	}
	if ( isInt ) {
		return std::round( *v );
	}
	return *v;
}

inline void parseReaderBody( std::string_view body, std::string_view readerVar, std::string_view objVar,
							 uint32_t baseLine, std::map<std::string, SchemaFieldSpec>& fields,
							 bool& hasDynamic ) {
	hasDynamic = false;
	std::unordered_set<std::string> optionalKeys;

	// Collect keys guarded by `.contains("key")` or `.find("key")`
	auto scanContainsOrFind = [&]( std::string_view method ) {
		size_t pos = 0u;
		while ( ( pos = body.find( method, pos ) ) != std::string_view::npos ) {
			const size_t after = pos + method.size();
			if ( pos == 0u ) {
				pos = after;
				continue;
			}
			size_t b = pos;
			while ( b > 0u && std::isspace( static_cast<unsigned char>( body[b - 1u] ) ) != 0 ) {
				--b;
			}
			if ( b == 0u || body[b - 1u] != '.' ) {
				pos = after;
				continue;
			}
			size_t p = after;
			while ( p < body.size() && std::isspace( static_cast<unsigned char>( body[p] ) ) != 0 ) {
				++p;
			}
			if ( p < body.size() && body[p] == '(' ) {
				const size_t cp = findMatchingDelim( body, p, '(', ')' );
				if ( cp != std::string_view::npos ) {
					if ( auto k = extractQuotedStringLiteral( body.substr( p + 1u, cp - ( p + 1u ) ) );
						 k.has_value() ) {
						optionalKeys.insert( *k );
						// Also detect fallback alias in `if (obj.contains("a")) { ... } else { require*("b") }`
						size_t scan = cp + 1u;
						while ( scan < body.size() && body[scan] != '{' && body[scan] != ';' ) {
							++scan;
						}
						if ( scan < body.size() && body[scan] == '{' ) {
							const size_t closeThen = findMatchingDelim( body, scan, '{', '}' );
							scan = ( closeThen != std::string_view::npos ) ? ( closeThen + 1u ) : body.size();
						} else if ( scan < body.size() && body[scan] == ';' ) {
							++scan;
						}
						while ( scan < body.size() &&
								std::isspace( static_cast<unsigned char>( body[scan] ) ) != 0 ) {
							++scan;
						}
						if ( pe::startsWith( body.substr( scan ), "else" ) &&
							 ( scan + 4u >= body.size() || !isIdentChar( body[scan + 4u] ) ) ) {
							const size_t windowEnd = std::min<size_t>( body.size(), scan + 256u );
							const std::string_view afterElse = body.substr( scan + 4u, windowEnd - ( scan + 4u ) );
							if ( const size_t reqPos = afterElse.find( "require" );
								 reqPos != std::string_view::npos ) {
								const size_t lp2 = afterElse.find( '(', reqPos );
								if ( lp2 != std::string_view::npos ) {
									const size_t cp2 = findMatchingDelim( afterElse, lp2, '(', ')' );
									if ( cp2 != std::string_view::npos ) {
										const auto a2 =
											splitTopLevelArgs( afterElse.substr( lp2 + 1u, cp2 - ( lp2 + 1u ) ) );
										if ( !a2.empty() ) {
											if ( auto altK = extractQuotedStringLiteral( a2[0] ); altK.has_value() ) {
												optionalKeys.insert( *altK );
											}
										}
									}
								}
							}
						}
					}
					pos = cp + 1u;
					continue;
				}
			}
			pos = after;
		}
	};
	scanContainsOrFind( "contains" );
	scanContainsOrFind( "find" );

	// Scan `<readerVar> . require<Method> [<...>] ( ... )`
	size_t pos = 0u;
	while ( ( pos = body.find( readerVar, pos ) ) != std::string_view::npos ) {
		const size_t afterVar = pos + readerVar.size();
		const bool leftOk = ( pos == 0u ) || !isIdentChar( body[pos - 1u] );
		const bool rightOk = ( afterVar == body.size() ) || !isIdentChar( body[afterVar] );
		if ( !leftOk || !rightOk ) {
			pos = afterVar;
			continue;
		}
		size_t p = afterVar;
		while ( p < body.size() && std::isspace( static_cast<unsigned char>( body[p] ) ) != 0 ) {
			++p;
		}
		if ( p >= body.size() || body[p] != '.' ) {
			pos = afterVar;
			continue;
		}
		++p;
		while ( p < body.size() && std::isspace( static_cast<unsigned char>( body[p] ) ) != 0 ) {
			++p;
		}
		const size_t methStart = p;
		while ( p < body.size() && isIdentChar( body[p] ) ) {
			++p;
		}
		const std::string_view method = body.substr( methStart, p - methStart );
		if ( !pe::startsWith( method, "require" ) ) {
			pos = p;
			continue;
		}
		while ( p < body.size() && std::isspace( static_cast<unsigned char>( body[p] ) ) != 0 ) {
			++p;
		}
		if ( p < body.size() && body[p] == '<' ) {
			const size_t gt = findMatchingDelim( body, p, '<', '>' );
			if ( gt == std::string_view::npos ) {
				pos = p + 1u;
				continue;
			}
			p = gt + 1u;
			while ( p < body.size() && std::isspace( static_cast<unsigned char>( body[p] ) ) != 0 ) {
				++p;
			}
		}
		if ( p >= body.size() || body[p] != '(' ) {
			pos = p;
			continue;
		}
		const size_t closeParen = findMatchingDelim( body, p, '(', ')' );
		if ( closeParen == std::string_view::npos ) {
			break;
		}
		const uint32_t callLine = baseLine + countNewlines( body.substr( 0u, pos ) );
		const auto args = splitTopLevelArgs( body.substr( p + 1u, closeParen - ( p + 1u ) ) );
		pos = closeParen + 1u;

		if ( method == "requireSchemaVersion" ) {
			const auto ver = !args.empty() ? evalCppNumericExpr( args[0] ) : std::optional<double>( 1.0 );
			std::string key = "schema_version";
			if ( args.size() >= 2u ) {
				if ( auto k = extractQuotedStringLiteral( args[1] ); k.has_value() ) {
					key = *k;
				}
			}
			const int64_t verInt = ver.has_value() ? static_cast<int64_t>( std::llround( *ver ) ) : 1;
			SchemaFieldSpec sp{};
			sp.key = key;
			sp.kind = SchemaFieldKind::Integer;
			sp.readerMethod = std::string( method );
			sp.optional = false;
			sp.constInt = verInt;
			sp.minimum = static_cast<double>( verInt );
			sp.maximum = static_cast<double>( verInt );
			sp.line = callLine;
			fields[key] = std::move( sp );
			continue;
		}

		if ( args.empty() ) {
			continue;
		}
		const auto keyOpt = extractQuotedStringLiteral( args[0] );
		if ( !keyOpt.has_value() ) {
			hasDynamic = true;
			continue;
		}
		const std::string& key = *keyOpt;
		const bool isOpt = ( optionalKeys.find( key ) != optionalKeys.end() );

		SchemaFieldSpec sp{};
		sp.key = key;
		sp.readerMethod = std::string( method );
		sp.optional = isOpt;
		sp.line = callLine;

		if ( method == "requireBool" ) {
			sp.kind = SchemaFieldKind::Boolean;
			fields[key] = std::move( sp );
		} else if ( method == "requireFloat" || method == "requireDouble" || method == "requireFloatAtLeast" ||
					method == "requireDoubleAtLeast" ) {
			sp.kind = SchemaFieldKind::Number;
			if ( args.size() >= 2u ) {
				sp.minimum = cleanSchemaNum( evalCppNumericExpr( args[1] ), false );
			}
			if ( args.size() >= 3u ) {
				sp.maximum = cleanSchemaNum( evalCppNumericExpr( args[2] ), false );
			}
			fields[key] = std::move( sp );
		} else if ( method == "requireUint" || method == "requireInt" || method == "requireInt64" ) {
			sp.kind = SchemaFieldKind::Integer;
			if ( args.size() >= 2u ) {
				sp.minimum = cleanSchemaNum( evalCppNumericExpr( args[1] ), true );
			}
			if ( args.size() >= 3u ) {
				sp.maximum = cleanSchemaNum( evalCppNumericExpr( args[2] ), true );
			}
			fields[key] = std::move( sp );
		} else if ( method == "requireUintAtLeast" || method == "requireSizeAtLeast" ||
					method == "requireIntAtLeast" || method == "requireInt64AtLeast" ) {
			sp.kind = SchemaFieldKind::Integer;
			sp.minimum =
				( args.size() >= 2u ) ? cleanSchemaNum( evalCppNumericExpr( args[1] ), true ) : std::optional<double>( 0.0 );
			if ( args.size() >= 3u ) {
				sp.maximum = cleanSchemaNum( evalCppNumericExpr( args[2] ), true );
			}
			fields[key] = std::move( sp );
		} else if ( method == "requirePowerOfTwoUint" ) {
			sp.kind = SchemaFieldKind::Integer;
			sp.minimum =
				( args.size() >= 2u ) ? cleanSchemaNum( evalCppNumericExpr( args[1] ), true ) : std::optional<double>( 2.0 );
			sp.maximum = ( args.size() >= 3u ) ? cleanSchemaNum( evalCppNumericExpr( args[2] ), true )
											   : std::optional<double>( static_cast<double>( 1u << 30 ) );
			sp.powerOfTwo = true;
			fields[key] = std::move( sp );
		} else if ( method == "requireString" ) {
			sp.kind = SchemaFieldKind::String;
			const bool allowEmpty = ( args.size() >= 2u && pe::trimAscii( args[1] ) == "true" );
			if ( !allowEmpty ) {
				sp.minLength = 1;
			}
			fields[key] = std::move( sp );
		} else if ( method == "requireVec3" || method == "requireVec3As" ) {
			sp.kind = SchemaFieldKind::Array;
			sp.minItems = 3;
			sp.maxItems = 3;
			sp.itemKind = SchemaFieldKind::Number;
			if ( args.size() >= 2u ) {
				sp.itemMin = cleanSchemaNum( evalCppNumericExpr( args[1] ), false );
			}
			if ( args.size() >= 3u ) {
				sp.itemMax = cleanSchemaNum( evalCppNumericExpr( args[2] ), false );
			}
			fields[key] = std::move( sp );
		} else if ( method == "requireFloatArray" ) {
			sp.kind = SchemaFieldKind::Array;
			sp.itemKind = SchemaFieldKind::Number;
			if ( args.size() >= 3u ) {
				sp.itemMin = cleanSchemaNum( evalCppNumericExpr( args[2] ), false );
			}
			if ( args.size() >= 4u ) {
				sp.itemMax = cleanSchemaNum( evalCppNumericExpr( args[3] ), false );
			}
			fields[key] = std::move( sp );
		} else if ( method == "requireFloatVector" ) {
			sp.kind = SchemaFieldKind::Array;
			sp.itemKind = SchemaFieldKind::Number;
			if ( args.size() >= 2u ) {
				if ( auto v = cleanSchemaNum( evalCppNumericExpr( args[1] ), true ); v.has_value() ) {
					sp.minItems = static_cast<int64_t>( *v );
				}
			}
			if ( args.size() >= 3u ) {
				if ( auto v = cleanSchemaNum( evalCppNumericExpr( args[2] ), true ); v.has_value() ) {
					sp.maxItems = static_cast<int64_t>( *v );
				}
			}
			if ( args.size() >= 4u ) {
				sp.itemMin = cleanSchemaNum( evalCppNumericExpr( args[3] ), false );
			}
			if ( args.size() >= 5u ) {
				sp.itemMax = cleanSchemaNum( evalCppNumericExpr( args[4] ), false );
			}
			fields[key] = std::move( sp );
		} else if ( method == "requireIntVector" ) {
			sp.kind = SchemaFieldKind::Array;
			sp.itemKind = SchemaFieldKind::Integer;
			if ( args.size() >= 2u ) {
				if ( auto v = cleanSchemaNum( evalCppNumericExpr( args[1] ), true ); v.has_value() ) {
					sp.minItems = static_cast<int64_t>( *v );
				}
			}
			if ( args.size() >= 3u ) {
				if ( auto v = cleanSchemaNum( evalCppNumericExpr( args[2] ), true ); v.has_value() ) {
					sp.maxItems = static_cast<int64_t>( *v );
				}
			}
			if ( args.size() >= 4u ) {
				sp.itemMin = cleanSchemaNum( evalCppNumericExpr( args[3] ), true );
			}
			if ( args.size() >= 5u ) {
				sp.itemMax = cleanSchemaNum( evalCppNumericExpr( args[4] ), true );
			}
			fields[key] = std::move( sp );
		} else if ( method == "requireStringVector" ) {
			sp.kind = SchemaFieldKind::Array;
			sp.itemKind = SchemaFieldKind::String;
			if ( args.size() >= 2u ) {
				if ( auto v = cleanSchemaNum( evalCppNumericExpr( args[1] ), true ); v.has_value() ) {
					sp.minItems = static_cast<int64_t>( *v );
				}
			}
			if ( args.size() >= 3u ) {
				if ( auto v = cleanSchemaNum( evalCppNumericExpr( args[2] ), true ); v.has_value() ) {
					sp.maxItems = static_cast<int64_t>( *v );
				}
			}
			fields[key] = std::move( sp );
		} else if ( method == "requireArray" ) {
			sp.kind = SchemaFieldKind::Array;
			if ( args.size() >= 2u ) {
				if ( auto v = cleanSchemaNum( evalCppNumericExpr( args[1] ), true ); v.has_value() ) {
					sp.minItems = static_cast<int64_t>( *v );
				}
			}
			if ( args.size() >= 3u ) {
				if ( auto v = cleanSchemaNum( evalCppNumericExpr( args[2] ), true ); v.has_value() ) {
					sp.maxItems = static_cast<int64_t>( *v );
				}
			}
			fields[key] = std::move( sp );
		} else if ( method == "requireObject" || method == "requireObjectArray" ) {
			const bool isArr = ( method == "requireObjectArray" );
			sp.kind = isArr ? SchemaFieldKind::Array : SchemaFieldKind::Object;
			if ( isArr ) {
				sp.itemKind = SchemaFieldKind::Object;
				if ( args.size() >= 2u ) {
					if ( auto v = cleanSchemaNum( evalCppNumericExpr( args[1] ), true ); v.has_value() ) {
						sp.minItems = static_cast<int64_t>( *v );
					}
				}
				if ( args.size() >= 3u ) {
					if ( auto v = cleanSchemaNum( evalCppNumericExpr( args[2] ), true ); v.has_value() ) {
						sp.maxItems = static_cast<int64_t>( *v );
					}
				}
			}
			const size_t lamIdx = isArr ? 3u : 1u;
			if ( args.size() > lamIdx ) {
				const std::string_view lam = args[lamIdx];
				// Locate lambda parameter `( ... ConfigReader& subVar ) {` or `( ... auto& subVar ) {`
				bool parsedLam = false;
				const size_t lp = lam.find( '(' );
				const size_t rp = ( lp != std::string_view::npos ) ? findMatchingDelim( lam, lp, '(', ')' )
																   : std::string_view::npos;
				if ( rp != std::string_view::npos ) {
					const std::string_view params = lam.substr( lp + 1u, rp - ( lp + 1u ) );
					size_t amp = params.rfind( '&' );
					if ( amp != std::string_view::npos ) {
						size_t vs = amp + 1u;
						while ( vs < params.size() &&
								std::isspace( static_cast<unsigned char>( params[vs] ) ) != 0 ) {
							++vs;
						}
						size_t ve = vs;
						while ( ve < params.size() && isIdentChar( params[ve] ) ) {
							++ve;
						}
						if ( ve > vs ) {
							const std::string_view subVar = params.substr( vs, ve - vs );
							const size_t lb = lam.find( '{', rp + 1u );
							const size_t rb =
								( lb != std::string_view::npos ) ? findMatchingDelim( lam, lb, '{', '}' )
																 : std::string_view::npos;
							if ( rb != std::string_view::npos ) {
								const std::string_view subBody = lam.substr( lb + 1u, rb - ( lb + 1u ) );
								parseReaderBody( subBody, subVar, {}, callLine,
												 isArr ? sp.itemChildren : sp.children, sp.hasDynamicChildren );
								parsedLam = true;
							}
						}
					}
				}
				if ( !parsedLam ) {
					sp.hasDynamicChildren = true;
				}
			}
			fields[key] = std::move( sp );
		}
	}

	// Detect helper function delegation passing `readerVar`: `fnName( ..., readerVar, ... )`
	if ( !hasDynamic ) {
		size_t p = 0u;
		while ( ( p = body.find( readerVar, p ) ) != std::string_view::npos ) {
			const size_t after = p + readerVar.size();
			const bool lOk = ( p == 0u ) || !isIdentChar( body[p - 1u] );
			const bool rOk = ( after == body.size() ) || !isIdentChar( body[after] );
			size_t nextNs = after;
			while ( nextNs < body.size() && std::isspace( static_cast<unsigned char>( body[nextNs] ) ) != 0 ) {
				++nextNs;
			}
			const bool isArgUse = ( nextNs < body.size() ) && ( body[nextNs] == ',' || body[nextNs] == ')' );
			if ( lOk && rOk && isArgUse ) {
				// Walk backward to nearest unclosed `(`
				int depth = 0;
				size_t k = p;
				bool foundOpen = false;
				while ( k > 0u ) {
					--k;
					if ( body[k] == ')' ) {
						++depth;
					} else if ( body[k] == '(' ) {
						if ( depth == 0 ) {
							foundOpen = true;
							break;
						}
						--depth;
					} else if ( body[k] == ';' || body[k] == '{' || body[k] == '}' ) {
						break;
					}
				}
				if ( foundOpen && k > 0u ) {
					size_t endId = k;
					while ( endId > 0u && std::isspace( static_cast<unsigned char>( body[endId - 1u] ) ) != 0 ) {
						--endId;
					}
					size_t startId = endId;
					while ( startId > 0u && isIdentChar( body[startId - 1u] ) ) {
						--startId;
					}
					const std::string_view fn = body.substr( startId, endId - startId );
					if ( !fn.empty() && fn != "ConfigReader" && fn != "if" && fn != "while" && fn != "for" &&
						 fn != "switch" ) {
						hasDynamic = true;
						break;
					}
				}
			}
			p = after;
		}
	}

	if ( !hasDynamic && !objVar.empty() ) {
		const std::string m1 = std::string( objVar ) + ".memberAt(";
		const std::string m2 = std::string( objVar ) + ".size(";
		if ( body.find( m1 ) != std::string_view::npos || body.find( m2 ) != std::string_view::npos ) {
			hasDynamic = true;
		}
	}
}

struct ExtractedFromConfig {
	std::string structName{};
	uint32_t lineNo = 0u;
	std::map<std::string, SchemaFieldSpec> fields{};
	bool hasDynamic = false;
	std::vector<std::string> loadPaths{};
};

[[nodiscard]] inline std::vector<ExtractedFromConfig> extractFromConfigsInText( std::string_view raw ) {
	if ( raw.find( "fromConfig" ) == std::string_view::npos ) {
		return {};
	}
	const std::string stripped = stripCppComments( raw, false );
	const std::string noStrings = stripCppComments( raw, true );

	// Collect file-local string constants (`string_view kPath = "..."` or `char* kPath = "..."`)
	std::unordered_map<std::string, std::string> strConsts;
	{
		size_t pos = 0u;
		while ( ( pos = noStrings.find( '=', pos ) ) != std::string::npos ) {
			size_t rhs = pos + 1u;
			while ( rhs < stripped.size() &&
					std::isspace( static_cast<unsigned char>( stripped[rhs] ) ) != 0 ) {
				++rhs;
			}
			if ( rhs < stripped.size() && stripped[rhs] == '"' ) {
				const size_t endQ = stripped.find( '"', rhs + 1u );
				if ( endQ != std::string::npos && endQ > rhs + 1u ) {
					size_t lhsEnd = pos;
					while ( lhsEnd > 0u &&
							std::isspace( static_cast<unsigned char>( stripped[lhsEnd - 1u] ) ) != 0 ) {
						--lhsEnd;
					}
					size_t lhsStart = lhsEnd;
					while ( lhsStart > 0u && isIdentChar( stripped[lhsStart - 1u] ) ) {
						--lhsStart;
					}
					if ( lhsEnd > lhsStart ) {
						const size_t ctxStart = ( lhsStart > 48u ) ? ( lhsStart - 48u ) : 0u;
						const std::string_view ctx = std::string_view( noStrings ).substr( ctxStart, lhsStart - ctxStart );
						if ( ctx.find( "string_view" ) != std::string_view::npos ||
							 ctx.find( "char" ) != std::string_view::npos ) {
							strConsts[stripped.substr( lhsStart, lhsEnd - lhsStart )] =
								stripped.substr( rhs + 1u, endQ - ( rhs + 1u ) );
						}
					}
				}
			}
			++pos;
		}
	}

	// Collect `loadEngine<Type>("Path")` and `loadEngine<Type>(kConst)` calls
	std::unordered_map<std::string, std::vector<std::string>> loadPathsByStruct;
	{
		size_t pos = 0u;
		while ( ( pos = noStrings.find( "loadEngine", pos ) ) != std::string::npos ) {
			const size_t after = pos + 10u;
			if ( pos > 0u && isIdentChar( noStrings[pos - 1u] ) ) {
				pos = after;
				continue;
			}
			size_t p = after;
			while ( p < stripped.size() && std::isspace( static_cast<unsigned char>( stripped[p] ) ) != 0 ) {
				++p;
			}
			if ( p < stripped.size() && stripped[p] == '<' ) {
				const size_t gt = findMatchingDelim( stripped, p, '<', '>' );
				if ( gt != std::string_view::npos ) {
					std::string stType = pe::trimAscii( std::string_view( stripped ).substr( p + 1u, gt - ( p + 1u ) ) );
					if ( const size_t col = stType.rfind( "::" ); col != std::string::npos ) {
						stType = stType.substr( col + 2u );
					}
					size_t lp = gt + 1u;
					while ( lp < stripped.size() &&
							std::isspace( static_cast<unsigned char>( stripped[lp] ) ) != 0 ) {
						++lp;
					}
					if ( lp < stripped.size() && stripped[lp] == '(' ) {
						const size_t rp = findMatchingDelim( stripped, lp, '(', ')' );
						if ( rp != std::string_view::npos ) {
							const auto args = splitTopLevelArgs(
								std::string_view( stripped ).substr( lp + 1u, rp - ( lp + 1u ) ) );
							if ( !args.empty() ) {
								if ( auto lit = extractQuotedStringLiteral( args[0] ); lit.has_value() ) {
									loadPathsByStruct[stType].push_back( *lit );
								} else {
									std::string sym = pe::trimAscii( args[0] );
									if ( const size_t c2 = sym.rfind( "::" ); c2 != std::string::npos ) {
										sym = sym.substr( c2 + 2u );
									}
									if ( auto it = strConsts.find( sym ); it != strConsts.end() ) {
										loadPathsByStruct[stType].push_back( it->second );
									}
								}
							}
						}
					}
				}
			}
			pos = after;
		}
	}

	std::vector<ExtractedFromConfig> results;
	size_t pos = 0u;
	while ( ( pos = noStrings.find( "fromConfig", pos ) ) != std::string::npos ) {
		const size_t after = pos + 10u;
		if ( ( pos > 0u && isIdentChar( noStrings[pos - 1u] ) ) ||
			 ( after < noStrings.size() && isIdentChar( noStrings[after] ) ) ) {
			pos = after;
			continue;
		}
		size_t p = after;
		while ( p < stripped.size() && std::isspace( static_cast<unsigned char>( stripped[p] ) ) != 0 ) {
			++p;
		}
		if ( p >= stripped.size() || stripped[p] != '(' ) {
			pos = after;
			continue;
		}
		const size_t rp = findMatchingDelim( stripped, p, '(', ')' );
		if ( rp == std::string_view::npos ) {
			pos = after;
			continue;
		}
		const std::string_view params = std::string_view( stripped ).substr( p + 1u, rp - ( p + 1u ) );
		if ( params.find( "ConfigObject" ) == std::string_view::npos ) {
			pos = rp + 1u;
			continue;
		}
		// Extract `objVar` right after `ConfigObject&`
		const size_t coPos = params.find( "ConfigObject" );
		size_t op = coPos + 12u;
		while ( op < params.size() &&
				( std::isspace( static_cast<unsigned char>( params[op] ) ) != 0 || params[op] == '&' ) ) {
			++op;
		}
		const size_t objStart = op;
		while ( op < params.size() && isIdentChar( params[op] ) ) {
			++op;
		}
		const std::string objVar( params.substr( objStart, op - objStart ) );

		// Find opening `{` of function body (skipping optional `noexcept` / whitespace)
		size_t lb = rp + 1u;
		while ( lb < stripped.size() &&
				( std::isspace( static_cast<unsigned char>( stripped[lb] ) ) != 0 ||
				  pe::startsWith( std::string_view( stripped ).substr( lb ), "noexcept" ) ) ) {
			if ( pe::startsWith( std::string_view( stripped ).substr( lb ), "noexcept" ) ) {
				lb += 8u;
			} else {
				++lb;
			}
		}
		if ( lb >= stripped.size() || stripped[lb] != '{' ) {
			pos = rp + 1u;
			continue;
		}
		const size_t rb = findMatchingDelim( stripped, lb, '{', '}' );
		if ( rb == std::string_view::npos ) {
			pos = lb + 1u;
			continue;
		}

		const std::string_view body = std::string_view( stripped ).substr( lb + 1u, rb - ( lb + 1u ) );
		const uint32_t lineNo = 1u + countNewlines( std::string_view( stripped ).substr( 0u, pos ) );

		// Infer struct name by looking backward up to 600 chars for last `ConfigResult<Name>` or `struct Name`
		const size_t lookStart = ( pos > 600u ) ? ( pos - 600u ) : 0u;
		const std::string_view before = std::string_view( stripped ).substr( lookStart, pos - lookStart );
		std::string structName;
		{
			size_t cr = 0u;
			while ( ( cr = before.find( "ConfigResult", cr ) ) != std::string_view::npos ) {
				size_t lt = before.find( '<', cr + 12u );
				if ( lt != std::string_view::npos && lt - ( cr + 12u ) <= 8u ) {
					size_t gt = before.find( '>', lt + 1u );
					if ( gt != std::string_view::npos ) {
						std::string cand = pe::trimAscii( before.substr( lt + 1u, gt - ( lt + 1u ) ) );
						if ( const size_t col = cand.rfind( "::" ); col != std::string::npos ) {
							cand = cand.substr( col + 2u );
						}
						if ( !cand.empty() && isIdentStart( cand[0] ) ) {
							bool allId = true;
							for ( const char c : cand ) {
								if ( !isIdentChar( c ) ) {
									allId = false;
									break;
								}
							}
							if ( allId ) {
								structName = std::move( cand );
							}
						}
					}
				}
				cr += 12u;
			}
		}
		if ( structName.empty() ) {
			for ( const std::string_view kw : { std::string_view( "struct" ), std::string_view( "class" ) } ) {
				size_t sp = 0u;
				while ( ( sp = before.find( kw, sp ) ) != std::string_view::npos ) {
					if ( sp > 0u && isIdentChar( before[sp - 1u] ) ) {
						sp += kw.size();
						continue;
					}
					size_t ns = sp + kw.size();
					if ( ns < before.size() && std::isspace( static_cast<unsigned char>( before[ns] ) ) != 0 ) {
						while ( ns < before.size() &&
								std::isspace( static_cast<unsigned char>( before[ns] ) ) != 0 ) {
							++ns;
						}
						size_t ne = ns;
						while ( ne < before.size() && isIdentChar( before[ne] ) ) {
							++ne;
						}
						if ( ne > ns ) {
							structName = std::string( before.substr( ns, ne - ns ) );
						}
					}
					sp += kw.size();
				}
			}
		}

		// Find `ConfigReader <var>( <objVar>` inside body
		std::string readerVar = "r";
		{
			size_t rPos = 0u;
			while ( ( rPos = body.find( "ConfigReader", rPos ) ) != std::string_view::npos ) {
				size_t vs = rPos + 12u;
				while ( vs < body.size() && std::isspace( static_cast<unsigned char>( body[vs] ) ) != 0 ) {
					++vs;
				}
				size_t ve = vs;
				while ( ve < body.size() && isIdentChar( body[ve] ) ) {
					++ve;
				}
				size_t op2 = ve;
				while ( op2 < body.size() && std::isspace( static_cast<unsigned char>( body[op2] ) ) != 0 ) {
					++op2;
				}
				if ( ve > vs && op2 < body.size() && ( body[op2] == '(' || body[op2] == '{' ) ) {
					readerVar = std::string( body.substr( vs, ve - vs ) );
					break;
				}
				rPos += 12u;
			}
		}

		ExtractedFromConfig item{};
		item.structName = structName;
		item.lineNo = lineNo;
		parseReaderBody( body, readerVar, objVar, lineNo, item.fields, item.hasDynamic );
		if ( auto it = loadPathsByStruct.find( structName ); it != loadPathsByStruct.end() ) {
			item.loadPaths = it->second;
		}
		results.push_back( std::move( item ) );
		pos = rb + 1u;
	}
	return results;
}

// ============================================================================
// ODR Free-Function Extractor for Sibling `.h` Headers (`linter.py`)
// ============================================================================

[[nodiscard]] inline std::string normalizeCppParamSig( std::string_view paramsRaw ) {
	const std::string s = pe::trimAscii( paramsRaw );
	if ( s.empty() || s == "void" ) {
		return "()";
	}
	std::vector<std::string> parts;
	int depthA = 0;
	int depthP = 0;
	size_t start = 0u;
	for ( size_t i = 0u; i < s.size(); ++i ) {
		if ( s[i] == '<' ) {
			++depthA;
		} else if ( s[i] == '>' ) {
			depthA = std::max( 0, depthA - 1 );
		} else if ( s[i] == '(' ) {
			++depthP;
		} else if ( s[i] == ')' ) {
			depthP = std::max( 0, depthP - 1 );
		} else if ( s[i] == ',' && depthA == 0 && depthP == 0 ) {
			parts.push_back( s.substr( start, i - start ) );
			start = i + 1u;
		}
	}
	parts.push_back( s.substr( start ) );

	static const std::unordered_set<std::string_view> kQuals = {
		"const", "volatile", "restrict", "thread",	"device", "constant", "threadgroup",
		"inline", "constexpr", "mutable", "register", "struct", "enum", "class",
	};

	std::string out = "(";
	for ( size_t pi = 0u; pi < parts.size(); ++pi ) {
		std::string p = parts[pi];
		if ( const size_t eq = p.find( '=' ); eq != std::string::npos ) {
			p.erase( eq );
		}
		// Strip C++ attributes `[[...]]`
		while ( true ) {
			const size_t a1 = p.find( "[[" );
			if ( a1 == std::string::npos ) {
				break;
			}
			const size_t a2 = p.find( "]]", a1 + 2u );
			if ( a2 == std::string::npos ) {
				break;
			}
			p.erase( a1, a2 + 2u - a1 );
		}
		std::vector<std::string> toks;
		size_t i = 0u;
		while ( i < p.size() ) {
			if ( isIdentStart( p[i] ) ) {
				const size_t st = i;
				while ( i < p.size() && ( isIdentChar( p[i] ) || p[i] == ':' || p[i] == '<' || p[i] == '>' ) ) {
					++i;
				}
				const std::string t = p.substr( st, i - st );
				if ( kQuals.find( t ) == kQuals.end() && !pe::startsWith( t, "ORRA_" ) ) {
					toks.push_back( t );
				}
			} else if ( p[i] == '*' || p[i] == '&' ) {
				const size_t st = i;
				while ( i < p.size() && ( p[i] == '*' || p[i] == '&' ) ) {
					++i;
				}
				toks.push_back( p.substr( st, i - st ) );
			} else {
				++i;
			}
		}
		if ( toks.size() >= 2u ) {
			const std::string& last = toks.back();
			bool pureId = !last.empty() && isIdentStart( last[0] );
			for ( const char c : last ) {
				if ( !isIdentChar( c ) ) {
					pureId = false;
					break;
				}
			}
			if ( pureId ) {
				toks.pop_back();
			}
		}
		if ( pi > 0u ) {
			out.append( ", " );
		}
		if ( toks.empty() ) {
			out.append( "arg" );
		} else {
			for ( size_t ti = 0u; ti < toks.size(); ++ti ) {
				if ( ti > 0u ) {
					out.push_back( ' ' );
				}
				out.append( toks[ti] );
			}
		}
	}
	out.push_back( ')' );
	return out;
}

struct HeaderFreeFuncDef {
	std::string nsStr{};
	std::string funcName{};
	std::string paramSig{};
	uint32_t line = 0u;
	uint32_t col = 0u;
	std::string qualifiedSym{};
};

[[nodiscard]] inline std::vector<HeaderFreeFuncDef> extractFreeFunctionsFromHeader( std::string_view raw ) {
	const std::string stripped = stripCppComments( raw, true );
	std::string code;
	code.reserve( stripped.size() );
	bool inPpCont = false;
	for ( const std::string_view ln : splitLinesView( stripped ) ) {
		size_t b = 0u;
		while ( b < ln.size() && ( ln[b] == ' ' || ln[b] == '\t' ) ) {
			++b;
		}
		if ( inPpCont || ( b < ln.size() && ln[b] == '#' ) ) {
			size_t e = ln.size();
			while ( e > 0u && ( ln[e - 1u] == ' ' || ln[e - 1u] == '\t' ) ) {
				--e;
			}
			inPpCont = ( e > 0u && ln[e - 1u] == '\\' );
			code.push_back( '\n' );
		} else {
			code.append( ln );
			code.push_back( '\n' );
		}
	}

	std::vector<size_t> lineStarts = { 0u };
	for ( size_t i = 0u; i < code.size(); ++i ) {
		if ( code[i] == '\n' ) {
			lineStarts.push_back( i + 1u );
		}
	}
	auto offsetToLineCol = [&]( size_t off ) -> std::pair<uint32_t, uint32_t> {
		auto it = std::upper_bound( lineStarts.begin(), lineStarts.end(), off );
		const size_t li = ( it == lineStarts.begin() ) ? 0u : static_cast<size_t>( ( it - lineStarts.begin() ) - 1 );
		return { static_cast<uint32_t>( li + 1u ), static_cast<uint32_t>( off - lineStarts[li] + 1u ) };
	};

	static const std::unordered_set<std::string_view> kControlKw = {
		"if",	   "else",	 "for",		"while",	"switch",	"catch",	 "return",
		"sizeof",  "alignof", "alignas", "decltype", "static_assert", "requires", "noexcept",
		"namespace", "struct", "class",	"union",	"enum",		"using",	 "typedef", "template",
	};

	std::vector<HeaderFreeFuncDef> results;
	std::set<std::tuple<std::string, std::string, std::string>> seenKeys;
	std::vector<std::pair<int, std::optional<std::vector<std::string>>>> nsStack;
	std::vector<int> typeDepthStack;
	int braceDepth = 0;
	int skipUntilDepth = -1;
	size_t stmtStart = 0u;

	for ( size_t pos = 0u; pos < code.size(); ++pos ) {
		const char ch = code[pos];
		if ( ch != ';' && ch != '{' && ch != '}' ) {
			continue;
		}
		if ( skipUntilDepth >= 0 ) {
			if ( ch == '{' ) {
				++braceDepth;
			} else if ( ch == '}' ) {
				braceDepth = std::max( 0, braceDepth - 1 );
				if ( braceDepth <= skipUntilDepth ) {
					skipUntilDepth = -1;
					stmtStart = pos + 1u;
				}
			}
			continue;
		}
		if ( ch == ';' ) {
			stmtStart = pos + 1u;
			continue;
		}
		if ( ch == '}' ) {
			if ( !nsStack.empty() && nsStack.back().first == braceDepth ) {
				nsStack.pop_back();
			}
			if ( !typeDepthStack.empty() && typeDepthStack.back() == braceDepth ) {
				typeDepthStack.pop_back();
			}
			braceDepth = std::max( 0, braceDepth - 1 );
			stmtStart = pos + 1u;
			continue;
		}

		// ch == '{'
		const std::string_view headerSeg = std::string_view( code ).substr( stmtStart, pos - stmtStart );
		++braceDepth;

		if ( !typeDepthStack.empty() ) {
			stmtStart = pos + 1u;
			continue;
		}

		// Check namespace opening
		if ( hasWholeWord( headerSeg, "namespace" ) && headerSeg.find( "using" ) == std::string_view::npos ) {
			const size_t npos = headerSeg.rfind( "namespace" );
			std::string tail = pe::trimAscii( headerSeg.substr( npos + 9u ) );
			if ( tail.empty() ) {
				nsStack.emplace_back( braceDepth, std::nullopt );
				stmtStart = pos + 1u;
				continue;
			}
			// Parse `a::b::c`
			std::vector<std::string> parts;
			bool validNs = true;
			size_t idx = 0u;
			while ( idx < tail.size() ) {
				while ( idx < tail.size() && std::isspace( static_cast<unsigned char>( tail[idx] ) ) != 0 ) {
					++idx;
				}
				if ( idx >= tail.size() || !isIdentStart( tail[idx] ) ) {
					validNs = false;
					break;
				}
				const size_t ps = idx;
				while ( idx < tail.size() && isIdentChar( tail[idx] ) ) {
					++idx;
				}
				parts.push_back( tail.substr( ps, idx - ps ) );
				while ( idx < tail.size() && std::isspace( static_cast<unsigned char>( tail[idx] ) ) != 0 ) {
					++idx;
				}
				if ( idx + 1u < tail.size() && tail[idx] == ':' && tail[idx + 1u] == ':' ) {
					idx += 2u;
					continue;
				}
				if ( idx != tail.size() ) {
					validNs = false;
				}
				break;
			}
			if ( validNs && !parts.empty() ) {
				nsStack.emplace_back( braceDepth, std::move( parts ) );
				stmtStart = pos + 1u;
				continue;
			}
		}

		// Strip `alignas(...)` for struct/class/union/enum detection
		std::string hdrNoAlign( headerSeg );
		while ( true ) {
			const size_t ap = hdrNoAlign.find( "alignas" );
			if ( ap == std::string::npos ) {
				break;
			}
			const size_t lp = hdrNoAlign.find( '(', ap + 7u );
			const size_t rp = ( lp != std::string::npos ) ? findMatchingDelim( hdrNoAlign, lp, '(', ')' )
														  : std::string::npos;
			if ( rp == std::string::npos ) {
				break;
			}
			hdrNoAlign.erase( ap, rp + 1u - ap );
		}
		{
			std::string trimmedHdr = pe::trimAscii( hdrNoAlign );
			if ( pe::startsWith( trimmedHdr, "template" ) ) {
				const size_t lt = trimmedHdr.find( '<' );
				const size_t gt = ( lt != std::string::npos ) ? findMatchingDelim( trimmedHdr, lt, '<', '>' )
															  : std::string::npos;
				if ( gt != std::string::npos ) {
					trimmedHdr = pe::trimAscii( std::string_view( trimmedHdr ).substr( gt + 1u ) );
				}
			}
			if ( pe::startsWith( trimmedHdr, "struct " ) || pe::startsWith( trimmedHdr, "struct\t" ) ||
				 pe::startsWith( trimmedHdr, "class " ) || pe::startsWith( trimmedHdr, "class\t" ) ||
				 pe::startsWith( trimmedHdr, "union " ) || pe::startsWith( trimmedHdr, "enum " ) ||
				 trimmedHdr == "struct" || trimmedHdr == "union" || trimmedHdr == "enum" ) {
				typeDepthStack.push_back( braceDepth );
				stmtStart = pos + 1u;
				continue;
			}
		}

		if ( hasWholeWord( headerSeg, "extern" ) && pe::endsWith( pe::trimAscii( headerSeg ), "\"\"" ) ) {
			stmtStart = pos + 1u;
			continue;
		}

		bool inAnonNs = false;
		for ( const auto& [_, pOpt] : nsStack ) {
			(void)_;
			if ( !pOpt.has_value() ) {
				inAnonNs = true;
				break;
			}
		}
		if ( !inAnonNs && hdrNoAlign.find( '(' ) != std::string::npos &&
			 hdrNoAlign.find( ')' ) != std::string::npos ) {
			const size_t closeP = headerSeg.rfind( ')' );
			int dp = 0;
			size_t openP = std::string_view::npos;
			for ( size_t k = closeP + 1u; k > 0u; --k ) {
				const char c = headerSeg[k - 1u];
				if ( c == ')' ) {
					++dp;
				} else if ( c == '(' ) {
					--dp;
					if ( dp == 0 ) {
						openP = k - 1u;
						break;
					}
				}
			}
			if ( openP != std::string_view::npos ) {
				const std::string_view beforeP = headerSeg.substr( 0u, openP );
				const std::string_view afterP = headerSeg.substr( closeP );
				if ( beforeP.find( '=' ) == std::string_view::npos &&
					 afterP.find( "->" ) == std::string_view::npos ) {
					size_t fnEnd = beforeP.size();
					while ( fnEnd > 0u && std::isspace( static_cast<unsigned char>( beforeP[fnEnd - 1u] ) ) != 0 ) {
						--fnEnd;
					}
					size_t fnStart = fnEnd;
					while ( fnStart > 0u && isIdentChar( beforeP[fnStart - 1u] ) ) {
						--fnStart;
					}
					if ( fnEnd > fnStart && isIdentStart( beforeP[fnStart] ) ) {
						const std::string_view fnName = beforeP.substr( fnStart, fnEnd - fnStart );
						const std::string_view prefix = beforeP.substr( 0u, fnStart );
						const bool isStatic = hasWholeWord( prefix, "static" );
						const bool isTemplate = hasWholeWord( prefix, "template" );
						const size_t scStart = ( fnStart > 4u ) ? ( fnStart - 4u ) : 0u;
						const bool isScoped =
							beforeP.substr( scStart, fnStart - scStart ).find( "::" ) != std::string_view::npos;
						if ( kControlKw.find( fnName ) == kControlKw.end() && !isStatic && !isTemplate &&
							 !isScoped && !pe::isWhitespaceOnly( prefix ) ) {
							std::string nsStr;
							for ( const auto& [_, pOpt] : nsStack ) {
								(void)_;
								if ( pOpt.has_value() ) {
									for ( const auto& seg : *pOpt ) {
										if ( !nsStr.empty() ) {
											nsStr.append( "::" );
										}
										nsStr.append( seg );
									}
								}
							}
							const std::string sig =
								normalizeCppParamSig( headerSeg.substr( openP + 1u, closeP - ( openP + 1u ) ) );
							const auto keyTuple = std::make_tuple( nsStr, std::string( fnName ), sig );
							if ( seenKeys.insert( keyTuple ).second ) {
								const auto [ln, col] = offsetToLineCol( stmtStart + fnStart );
								const std::string qsym =
									nsStr.empty() ? std::string( fnName ) : ( nsStr + "::" + std::string( fnName ) );
								results.push_back(
									HeaderFreeFuncDef{ nsStr, std::string( fnName ), sig, ln, col, qsym } );
							}
						}
					}
				}
			}
		}

		skipUntilDepth = braceDepth - 1;
		stmtStart = pos + 1u;
	}
	return results;
}

// ============================================================================
// Makefile Parser (parity with `common.py::parse_makefile_info`)
// ============================================================================

struct MakefileInfo {
	bool exists = false;
	std::set<std::string> testTargets{};
	std::set<std::string> engineCppTests{};
	std::set<std::string> engineMmTests{};
	std::set<std::string> engineCoreCi{};
	std::set<std::string> engineLegacySuites{};
	std::map<std::string, std::vector<std::string>> targetFrameworks{};
};

[[nodiscard]] inline MakefileInfo parseMakefileInfo( const std::filesystem::path& makefilePath ) {
	MakefileInfo info{};
	std::string raw;
	if ( !readFileText( makefilePath, raw ) ) {
		return info;
	}
	info.exists = true;

	// Unwrap backslash line continuations
	std::string unwrapped;
	unwrapped.reserve( raw.size() );
	for ( size_t i = 0u; i < raw.size(); ++i ) {
		if ( raw[i] == '\\' && i + 1u < raw.size() && raw[i + 1u] == '\n' ) {
			unwrapped.push_back( ' ' );
			i += 1u;
			while ( i + 1u < raw.size() && ( raw[i + 1u] == ' ' || raw[i + 1u] == '\t' ) ) {
				++i;
			}
			continue;
		}
		unwrapped.push_back( raw[i] );
	}

	auto splitWs = []( std::string_view s ) -> std::vector<std::string> {
		std::vector<std::string> out;
		size_t i = 0u;
		while ( i < s.size() ) {
			while ( i < s.size() && std::isspace( static_cast<unsigned char>( s[i] ) ) != 0 ) {
				++i;
			}
			const size_t st = i;
			while ( i < s.size() && std::isspace( static_cast<unsigned char>( s[i] ) ) == 0 ) {
				++i;
			}
			if ( i > st ) {
				out.emplace_back( s.substr( st, i - st ) );
			}
		}
		return out;
	};

	auto extractFrameworks = [&]( std::string_view line, std::set<std::string>& dst ) {
		const auto toks = splitWs( line );
		for ( size_t i = 0u; i + 1u < toks.size(); ++i ) {
			if ( toks[i] == "-framework" && !toks[i + 1u].empty() && isIdentStart( toks[i + 1u][0] ) ) {
				dst.insert( toks[i + 1u] );
			}
		}
	};

	std::map<std::string, std::vector<std::string>> varsMap;
	const auto lines = splitLinesView( unwrapped );
	for ( const std::string_view ln : lines ) {
		const std::string s = pe::trimAscii( ln );
		if ( s.empty() || s[0] == '#' ) {
			continue;
		}
		size_t i = 0u;
		while ( i < s.size() && ( std::isupper( static_cast<unsigned char>( s[i] ) ) != 0 ||
								  std::isdigit( static_cast<unsigned char>( s[i] ) ) != 0 || s[i] == '_' ) ) {
			++i;
		}
		if ( i == 0u ) {
			continue;
		}
		const std::string varName = s.substr( 0u, i );
		while ( i < s.size() && ( s[i] == ' ' || s[i] == '\t' ) ) {
			++i;
		}
		bool isAppend = false;
		if ( i + 1u < s.size() && s[i] == '+' && s[i + 1u] == '=' ) {
			isAppend = true;
			i += 2u;
		} else if ( i + 1u < s.size() && s[i] == ':' && s[i + 1u] == '=' ) {
			i += 2u;
		} else if ( i < s.size() && s[i] == '=' ) {
			++i;
		} else {
			continue;
		}
		const auto toks = splitWs( std::string_view( s ).substr( i ) );
		if ( isAppend ) {
			auto& v = varsMap[varName];
			v.insert( v.end(), toks.begin(), toks.end() );
		} else {
			varsMap[varName] = toks;
		}
	}

	auto cleanTargets = []( const std::vector<std::string>& toks ) -> std::set<std::string> {
		std::set<std::string> out;
		for ( const auto& t : toks ) {
			if ( !t.empty() && !pe::startsWith( t, "$(" ) && t[0] != '-' ) {
				out.insert( t );
			}
		}
		return out;
	};

	auto extractAddPrefix = [&]( const std::string& varName ) -> std::set<std::string> {
		auto it = varsMap.find( varName );
		if ( it == varsMap.end() ) {
			return {};
		}
		std::string joined;
		for ( const auto& t : it->second ) {
			if ( !joined.empty() ) {
				joined.push_back( ' ' );
			}
			joined.append( t );
		}
		if ( const size_t ap = joined.find( "$(addprefix $(OUT)/," ); ap != std::string::npos ) {
			const size_t rp = joined.find( ')', ap + 20u );
			if ( rp != std::string::npos ) {
				const auto toks = splitWs( std::string_view( joined ).substr( ap + 20u, rp - ( ap + 20u ) ) );
				return std::set<std::string>( toks.begin(), toks.end() );
			}
		}
		return cleanTargets( it->second );
	};

	info.engineCppTests = cleanTargets( varsMap["ENGINE_CPP_TEST_NAMES"] );
	info.engineMmTests = cleanTargets( varsMap["ENGINE_MM_TEST_NAMES"] );
	const auto legacyTests = cleanTargets( varsMap["TEST_NAMES"] );
	info.engineCoreCi = extractAddPrefix( "ENGINE_CORE_CI_BINS" );
	info.engineLegacySuites = extractAddPrefix( "ENGINE_LEGACY_SUITE_BINS" );

	info.testTargets.insert( info.engineCppTests.begin(), info.engineCppTests.end() );
	info.testTargets.insert( info.engineMmTests.begin(), info.engineMmTests.end() );
	info.testTargets.insert( legacyTests.begin(), legacyTests.end() );
	info.testTargets.insert( info.engineCoreCi.begin(), info.engineCoreCi.end() );
	info.testTargets.insert( info.engineLegacySuites.begin(), info.engineLegacySuites.end() );

	std::map<std::string, std::set<std::string>> fwSets;
	for ( const auto& t : info.engineCppTests ) {
		fwSets[t].insert( "Accelerate" );
	}
	for ( const auto& t : info.engineMmTests ) {
		fwSets[t].insert( "Foundation" );
		fwSets[t].insert( "Metal" );
		fwSets[t].insert( "Accelerate" );
	}

	std::vector<std::string> curTargets;
	for ( const std::string_view ln : lines ) {
		if ( !ln.empty() && ln[0] == '\t' ) {
			if ( !curTargets.empty() && ln.find( "-framework" ) != std::string_view::npos ) {
				for ( const auto& tgt : curTargets ) {
					extractFrameworks( ln, fwSets[tgt] );
				}
			}
			continue;
		}
		const std::string s = pe::trimAscii( ln );
		if ( s.empty() || s[0] == '#' || pe::startsWith( s, "-include" ) || pe::startsWith( s, ".PHONY" ) ) {
			curTargets.clear();
			continue;
		}
		if ( const size_t colon = s.find( ':' ); colon != std::string::npos && ( colon + 1u >= s.size() || s[colon + 1u] != '=' ) ) {
			const std::string_view lhs = std::string_view( s ).substr( 0u, colon );
			const std::string_view rhs = std::string_view( s ).substr( colon + 1u );
			if ( rhs.find( "ENGINE_MM_EXTRA_FRAMEWORKS" ) != std::string_view::npos ||
				 rhs.find( "TEST_FRAMEWORKS" ) != std::string_view::npos ) {
				for ( const auto& tok : splitWs( lhs ) ) {
					std::string nm = tok;
					if ( pe::startsWith( nm, "$(OUT)/" ) ) {
						nm.erase( 0u, 7u );
					}
					if ( !nm.empty() && nm[0] != '$' ) {
						info.testTargets.insert( nm );
						extractFrameworks( rhs, fwSets[nm] );
					}
				}
				curTargets.clear();
				continue;
			}
			curTargets.clear();
			for ( const auto& tok : splitWs( lhs ) ) {
				if ( pe::startsWith( tok, "$(OUT)/" ) && !pe::endsWith( tok, ".o" ) &&
					 tok.find( '%' ) == std::string::npos ) {
					std::string nm = tok.substr( 7u );
					curTargets.push_back( nm );
					if ( pe::endsWith( nm, "Test" ) || pe::endsWith( nm, "Gpu" ) || pe::endsWith( nm, "Bench" ) ) {
						info.testTargets.insert( nm );
					}
				}
			}
		} else {
			curTargets.clear();
		}
	}

	for ( const auto& [k, v] : fwSets ) {
		info.targetFrameworks[k] = std::vector<std::string>( v.begin(), v.end() );
	}
	return info;
}

// ============================================================================
// Curated Error Guidance Tables & 6-Layer Override Precedence (`explain.py`)
// ============================================================================

[[nodiscard]] inline std::pair<std::string, std::string> lookupCuratedErrorGuidance( std::string_view enumName,
																					 std::string_view code ) {
	if ( enumName == "ConfigErrorCode" ) {
		static const std::unordered_map<std::string_view, std::pair<std::string_view, std::string_view>> kCfg = {
			{ "FileNotFound",
			  { "The mirrored base config JSON or an override file could not be found on disk.",
				"Verify ORRA_CONFIG_ROOT / ConfigRegistry root and confirm the mirrored Engine/Config/<Domain>/<snake>_config.json file exists." } },
			{ "ReadError",
			  { "The OS failed to open, stat, or read the config file.",
				"Check file permissions, symlink targets, and filesystem availability." } },
			{ "ParseError",
			  { "Strict RFC 8259 JSON parsing failed (syntax error, trailing comma, comment, NaN/Infinity, lone surrogate, or duplicate key).",
				"Run EngineGovernance::runLint / auditMirrorAndBoundaries and fix the reported line:column." } },
			{ "MissingRequiredKey",
			  { "A key required by the subsystem's T::fromConfig ConfigReader is absent from the merged JSON object.",
				"Add the missing key to the base Engine JSON config or verify no overlay deleted/corrupted the base config." } },
			{ "TypeMismatch",
			  { "A JSON value's strict kind (bool vs int vs number vs string vs array vs object) does not match what ConfigReader::require* expects.",
				"Run explainQuery(<module>.<key>) to inspect the exact C++ expected type and update the JSON value." } },
			{ "RangeViolation",
			  { "A numeric value, string length, array length, or power-of-two constraint violated the bounds enforced in T::fromConfig.",
				"Run explainQuery(<module>.<key>) to inspect the exact [min, max] C++ bounds and bring the value into range." } },
			{ "UnknownKey",
			  { "ConfigReader::finishStrict() detected an unconsumed or misspelled key in the JSON config or override patch.",
				"Check spelling against verifySchemas() or remove obsolete keys from the JSON/overlay." } },
			{ "SchemaVersionMismatch",
			  { "The JSON config or overlay specifies a schema_version that does not match requireSchemaVersion(...).",
				"Set \"schema_version\": 1 (or migrate the config to match the C++ schema version)." } },
			{ "ConcurrentModification",
			  { "The config file changed concurrently during a live hot-reload read.",
				"Retry reloadIfModified / reloadAllModified and write config updates atomically (temp file + rename)." } },
		};
		if ( auto it = kCfg.find( code ); it != kCfg.end() ) {
			return { std::string( it->second.first ), std::string( it->second.second ) };
		}
	}
	if ( enumName == "StudioErrorCode" ) {
		static const std::unordered_map<std::string_view, std::pair<std::string_view, std::string_view>> kStu = {
			{ "NotInitialized",
			  { "A Studio method was called before initialize(...) or OrraEngine::Builder::build(...) completed.",
				"Initialize the Studio (or enable it via Builder) and check the returned StudioResult before calling tick/query methods." } },
			{ "InvalidArgument",
			  { "A caller supplied an out-of-range, non-finite, null, or structurally invalid argument to a Studio API.",
				"Validate input dimensions, finite floats (std::isfinite), handles, and non-empty identifiers before invoking the API." } },
			{ "ConfigFailure",
			  { "Loading or validating one of the Studio's mirrored Engine config schemas failed.",
				"Inspect err.configError->format() and run explainQuery(<ConfigErrorCode>) or verifySchemas()." } },
			{ "PresetFailure",
			  { "Resolving, stacking, or applying one or more presets failed.",
				"Run PresetCatalogEngine::validateCatalog() and search() to verify preset IDs and overlay parity." } },
			{ "StreamingFailure",
			  { "Asset bundle, page streaming, or shader pipeline residency operation failed.",
				"Verify cooked asset bundles and check streaming memory budgets." } },
			{ "PersistenceFailure",
			  { "Atomic save journal, delta store, or replay deserialization failed.",
				"Check journal checksums, disk space, and schema/version headers." } },
			{ "NetworkFailure",
			  { "Encrypted delta replication, rollback netcode, or multiplayer session operation failed.",
				"Check peer state, packet bounds, and rollback history window configs." } },
			{ "GraphFailure",
			  { "Node graph compilation, cycle check, or forbidden OSL node rejection triggered.",
				"Remove cycles and ensure zero forbidden OSL script nodes exist." } },
			{ "AudioFailure",
			  { "Spatial audio DSP graph, voice handle, or hardware RT acoustics pipeline failed.",
				"Check sample rate, voice pool capacity, and finite spatial positions." } },
			{ "MaterialFailure",
			  { "Material substrate graph compilation, BRDF fitting, or weathering field setup failed.",
				"Verify native Metal material nodes and finite optical parameters." } },
			{ "VisualsFailure",
			  { "Rendering visuals, lighting, reflections, or post-process studio step failed.",
				"Check MTLDevice availability, texture descriptors, and render config bounds." } },
			{ "PhysicsFailure",
			  { "Rigid/soft/fluid/ragdoll physics simulation setup or step failed.",
				"Check finite inertia/masses, positive dt, and solver capacity configs." } },
			{ "AiFailure",
			  { "AI archetype, HTN planner, perception, or choreography studio step failed.",
				"Validate archetype parameters, HTN world state bounds, and actor capacity." } },
			{ "MotionFailure",
			  { "Animation graph, motion matching, rigging, or IK solve failed.",
				"Check skeleton bone hierarchy, valid bone indices, and finite targets." } },
			{ "CameraFailure",
			  { "Physical lens, cinema camera track, or framing solver encountered invalid optical/track input.",
				"Verify positive focal length, valid aperture f-stop, and sorted track keyframes." } },
			{ "BiomechanicsFailure",
			  { "Musculoskeletal / tissue biomechanics solver received invalid rig or load inputs.",
				"Verify finite anatomical parameters and positive tissue stiffness/damping." } },
			{ "WorldFailure",
			  { "World partition, landscape, foliage, hydrology, or destruction operation failed.",
				"Check world cell bounds, data layer IDs, and positive terrain dimensions." } },
			{ "WeatherFailure",
			  { "Atmospheric weather, precipitation, or lightning solver encountered invalid state.",
				"Verify finite thermodynamic inputs and enabled weather config flags." } },
			{ "CinemaFailure",
			  { "Autonomous director, editorial, gaffer, or DI color finishing operation failed.",
				"Verify valid camera/light handles, non-empty shot lists, and finite grading parameters." } },
			{ "AutomationFailure",
			  { "Universal automation director or predictive STL controller failed.",
				"Verify finite control targets, valid constraint bounds, and initialized controller." } },
			{ "RenderFailure",
			  { "EngineFrameRenderer, RenderGraph compilation, or Metal GPU pass execution failed.",
				"Check RenderGraph cyclic dependencies, output texture format, and Metal device availability." } },
			{ "CookerFailure",
			  { "Native GPU asset cooker or validator rejected mesh/texture/shader input.",
				"Inspect validation errors (finite vertices, manifold edges, meshlet limits, forbidden OSL)." } },
			{ "EditorFailure",
			  { "Scene editor or prefab graph operation failed (cycle, nesting depth, or unknown node ID).",
				"Check prefab parent references and max nesting/override limits." } },
			{ "DiagnosticsFailure",
			  { "Crash/memory/Perfetto telemetry diagnostics failed.",
				"Check trace output path permissions and ring-buffer capacity." } },
			{ "PlatformFailure",
			  { "Media codec, LiveLink, or platform service operation failed.",
				"Verify required Apple frameworks (VideoToolbox/CoreMedia) and valid stream descriptors." } },
			{ "UiFailure",
			  { "UI engine, SDF text, or diegetic/accessibility UI operation failed.",
				"Check valid layout bounds, UTF-8 text encoding, and initialized UI subsystem." } },
		};
		if ( auto it = kStu.find( code ); it != kStu.end() ) {
			return { std::string( it->second.first ), std::string( it->second.second ) };
		}
	}
	return { {}, {} };
}

[[nodiscard]] inline std::vector<OverridePrecedenceLayer> buildSixLayerPrecedence( std::string_view configRel ) {
	const std::string rel( configRel );
	return {
		{ 1u, "lowest", "Base Mirrored Engine Config JSON", "Engine/Config/" + rel,
		  "Authored canonical Engine defaults; strict RFC 8259 JSON with schema_version == 1." },
		{ 2u, "overrides Layer 1", "Preset Stack Defaults",
		  "ConfigRegistry::replacePresetDefaults(presets) / PresetLibrary::applyDefaults(...)",
		  "Directory manifests and inline *.preset_catalog.json overlays applied in stack order." },
		{ 3u, "overrides Layers 1-2", "Application Data Directory",
		  "ConfigRegistry(applicationRoot) -> <appRoot>/[Engine/[Config/]]" + rel,
		  "Project-wide sparse corrections checked against <dir>/<rel>, <dir>/Engine/<rel>, <dir>/Engine/Config/<rel>." },
		{ 4u, "overrides Layers 1-3", "ORRA_CONFIG_OVERRIDES Environment Directories",
		  "ORRA_CONFIG_OVERRIDES=dirA:dirB (left-to-right; rightmost wins)",
		  "Zero-recompile CLI/CI/artist local partial JSON overlays." },
		{ 5u, "overrides Layers 1-4", "Registered Override Search Roots",
		  "ConfigRegistry::addOverrideSearchRoot(dir) (in registration order)",
		  "Programmatically registered profile/platform/DLC override directories." },
		{ 6u, "highest", "Programmatic Runtime JSON Patch",
		  "ConfigRegistry::setEngineOverrideJson(\"" + rel + "\", jsonPatch)",
		  "Highest precedence; still undergoes strict RFC 8259 + ConfigReader::finishStrict() validation." },
	};
}

// ============================================================================
// Native Host Memory & Serial Lock Checks (`doctor.py` without subprocesses)
// ============================================================================

[[nodiscard]] inline HostMemoryMetricsPod queryNativeHostMemory() noexcept {
	HostMemoryMetricsPod m{};
#if defined( __APPLE__ )
	uint64_t memBytes = 0u;
	size_t memLen = sizeof( memBytes );
	if ( ::sysctlbyname( "hw.memsize", &memBytes, &memLen, nullptr, 0 ) == 0 && memBytes > 0u ) {
		m.totalRamGiB = static_cast<double>( memBytes ) / static_cast<double>( 1ull << 30 );
		m.metricsAvailable = 1u;
	}
	struct xsw_usage swapUsage{};
	size_t swapLen = sizeof( swapUsage );
	if ( ::sysctlbyname( "vm.swapusage", &swapUsage, &swapLen, nullptr, 0 ) == 0 ) {
		m.swapTotalMiB = static_cast<double>( swapUsage.xsu_total ) / static_cast<double>( 1ull << 20 );
		m.swapUsedMiB = static_cast<double>( swapUsage.xsu_used ) / static_cast<double>( 1ull << 20 );
	}
	const mach_port_t hostPort = ::mach_host_self();
	vm_size_t pageSize = 16384u;
	(void)::host_page_size( hostPort, &pageSize );
	vm_statistics64_data_t vmStat{};
	mach_msg_type_number_t count = HOST_VM_INFO64_COUNT;
	if ( ::host_statistics64( hostPort, HOST_VM_INFO64, reinterpret_cast<host_info64_t>( &vmStat ), &count ) ==
		 KERN_SUCCESS ) {
		const double toGiB = static_cast<double>( pageSize ) / static_cast<double>( 1ull << 30 );
		m.freeRamGiB = static_cast<double>( vmStat.free_count ) * toGiB;
		m.activeRamGiB = static_cast<double>( vmStat.active_count ) * toGiB;
		m.wiredRamGiB = static_cast<double>( vmStat.wire_count ) * toGiB;
		m.compressedRamGiB = static_cast<double>( vmStat.compressor_page_count ) * toGiB;
		m.metricsAvailable = 1u;
	}
	(void)::mach_port_deallocate( ::mach_task_self(), hostPort );
#endif
	return m;
}

[[nodiscard]] inline std::filesystem::path discoverSerialLockPath( const std::filesystem::path& repoRoot ) {
	const std::filesystem::path serialPy = repoRoot / "Tools" / "serial-unreal.py";
	std::string raw;
	if ( readFileText( serialPy, raw ) ) {
		for ( const std::string_view line : splitLinesView( raw ) ) {
			if ( line.find( "lock" ) != std::string_view::npos && line.find( '/' ) != std::string_view::npos ) {
				const size_t q1 = line.find_first_of( "'\"" );
				if ( q1 != std::string_view::npos ) {
					const char quote = line[q1];
					const size_t q2 = line.find( quote, q1 + 1u );
					if ( q2 != std::string_view::npos && q2 > q1 + 1u ) {
						const std::string_view rel = line.substr( q1 + 1u, q2 - ( q1 + 1u ) );
						if ( rel.find( "lock" ) != std::string_view::npos ) {
							return repoRoot / std::filesystem::path( rel );
						}
					}
				}
			}
		}
	}
	return repoRoot / "Saved" / "OrraJob.lock";
}

[[nodiscard]] inline bool probeLockHeldNonBlocking( const std::filesystem::path& lockPath ) noexcept {
#if !defined( _WIN32 )
	const int fd = ::open( lockPath.c_str(), O_RDONLY );
	if ( fd < 0 ) {
		return false;
	}
	bool held = false;
	if ( ::flock( fd, LOCK_EX | LOCK_NB ) != 0 ) {
		if ( errno == EWOULDBLOCK || errno == EAGAIN ) {
			held = true;
		}
	} else {
		(void)::flock( fd, LOCK_UN );
	}
	(void)::close( fd );
	return held;
#else
	(void)lockPath;
	return false;
#endif
}

} // namespace detail::governance

// ============================================================================
// EngineGovernance: Native C++20 Repository Governance & Tooling Engine
// ============================================================================

class EngineGovernance {
	EngineGovernanceConfig cfg_{};
	std::filesystem::path workspaceRoot_{};

	[[nodiscard]] std::filesystem::path resolveWorkspaceRoot( const std::filesystem::path& explicitRoot ) const {
		std::error_code ec;
		if ( !explicitRoot.empty() ) {
			const std::filesystem::path abs = std::filesystem::weakly_canonical( explicitRoot, ec );
			const std::filesystem::path root = ec ? explicitRoot : abs;
			if ( std::filesystem::is_directory( root / cfg_.engineDomainDir, ec ) ) {
				return root;
			}
			if ( std::filesystem::is_directory( root / "OrraMetal" / cfg_.engineDomainDir, ec ) ) {
				return root / "OrraMetal";
			}
			if ( root.filename() == cfg_.engineDomainDir && root.has_parent_path() ) {
				return root.parent_path();
			}
			return root;
		}
		if ( !workspaceRoot_.empty() ) {
			return workspaceRoot_;
		}
		return engine::core::detail::discoverConfigRoot( {} );
	}

	[[nodiscard]] std::vector<std::string>
	discoverSiblingConfigDomains( const std::filesystem::path& wsRoot ) const {
		std::vector<std::string> siblings;
		std::error_code ec;
		for ( std::filesystem::directory_iterator it( wsRoot, ec );
			  !ec && it != std::filesystem::directory_iterator(); it.increment( ec ) ) {
			if ( !it->is_directory( ec ) || ec ) {
				continue;
			}
			const std::string name = it->path().filename().generic_string();
			if ( name.empty() || name[0] == '.' || name == cfg_.engineDomainDir ||
				 detail::governance::isSkipDirName( name ) || name == cfg_.testsSubdir ) {
				continue;
			}
			if ( std::filesystem::is_directory( it->path() / cfg_.configSubdir, ec ) && !ec ) {
				siblings.push_back( name );
			}
		}
		std::sort( siblings.begin(), siblings.end() );
		return siblings;
	}

	// ---- Internal Schema Helpers ----

	[[nodiscard]] static SchemaFieldKind configValueToSchemaKind( const ConfigValue& val ) noexcept {
		switch ( val.kind() ) {
			case ConfigValueKind::Bool:
				return SchemaFieldKind::Boolean;
			case ConfigValueKind::Int:
				return SchemaFieldKind::Integer;
			case ConfigValueKind::Double:
				return SchemaFieldKind::Number;
			case ConfigValueKind::String:
				return SchemaFieldKind::String;
			case ConfigValueKind::Array:
				return SchemaFieldKind::Array;
			case ConfigValueKind::Object:
				return SchemaFieldKind::Object;
			case ConfigValueKind::Null:
				return SchemaFieldKind::Null;
		}
		return SchemaFieldKind::Null;
	}

	static void verifyObjectAgainstFields( const ConfigObject& jsonObj,
										   const std::map<std::string, SchemaFieldSpec>& fields, bool hasDynamic,
										   const std::string& cfgDisp, const std::string& hdrDisp,
										   const std::string& structName, std::string_view prefix,
										   std::vector<GovernanceDiagnostic>& diagnostics, uint64_t& missingCount,
										   uint64_t& extraCount, uint64_t& rangeTypeCount ) {
		for ( const auto& [k, spec] : fields ) {
			const std::string fullKey = engine::core::detail::joinConfigKeyPath( prefix, k );
			const ConfigValue* val = jsonObj.find( k );
			if ( val == nullptr ) {
				if ( !spec.optional ) {
					++missingCount;
					diagnostics.push_back( GovernanceDiagnostic{
						DiagnosticSeverity::Error,
						"schema-missing-key",
						cfgDisp,
						1u,
						1u,
						fullKey,
						"config-schema",
						"Key '" + fullKey + "' required by " + structName + "::fromConfig (" + hdrDisp + ":" +
							std::to_string( spec.line ) + ") is missing from Engine JSON config",
						"Add '" + fullKey + "' (" + std::string( schemaFieldKindName( spec.kind ) ) + ") to " +
							cfgDisp + " or guard it with obj.contains(\"" + k + "\") in C++.",
					} );
				}
				continue;
			}

			const SchemaFieldKind actual = configValueToSchemaKind( *val );
			const bool compatible =
				( actual == spec.kind ) ||
				( spec.kind == SchemaFieldKind::Number && actual == SchemaFieldKind::Integer );
			if ( !compatible ) {
				++rangeTypeCount;
				diagnostics.push_back( GovernanceDiagnostic{
					DiagnosticSeverity::Error,
					"schema-type-mismatch",
					cfgDisp,
					val->line(),
					val->column(),
					fullKey,
					"config-schema",
					"Key '" + fullKey + "' has JSON type '" + std::string( schemaFieldKindName( actual ) ) +
						"', but " + structName + "::fromConfig expects '" +
						std::string( schemaFieldKindName( spec.kind ) ) + "' via " + spec.readerMethod,
					"Update '" + fullKey + "' in " + cfgDisp + " to match '" +
						std::string( schemaFieldKindName( spec.kind ) ) + "'.",
				} );
				continue;
			}

			if ( ( spec.kind == SchemaFieldKind::Integer || spec.kind == SchemaFieldKind::Number ) &&
				 val->isNumber() ) {
				const double numVal = val->asNumber();
				if ( spec.minimum.has_value() && numVal < *spec.minimum ) {
					++rangeTypeCount;
					diagnostics.push_back( GovernanceDiagnostic{
						DiagnosticSeverity::Error,
						"schema-range-violation",
						cfgDisp,
						val->line(),
						val->column(),
						fullKey,
						"config-schema",
						"Default value " + std::to_string( numVal ) + " for '" + fullKey +
							"' is below C++ minimum " + std::to_string( *spec.minimum ),
						"Adjust '" + fullKey + "' in " + cfgDisp + " or widen bounds in " + hdrDisp + ":" +
							std::to_string( spec.line ) + ".",
					} );
				}
				if ( spec.maximum.has_value() && numVal > *spec.maximum ) {
					++rangeTypeCount;
					diagnostics.push_back( GovernanceDiagnostic{
						DiagnosticSeverity::Error,
						"schema-range-violation",
						cfgDisp,
						val->line(),
						val->column(),
						fullKey,
						"config-schema",
						"Default value " + std::to_string( numVal ) + " for '" + fullKey +
							"' exceeds C++ maximum " + std::to_string( *spec.maximum ),
						"Adjust '" + fullKey + "' in " + cfgDisp + " or widen bounds in " + hdrDisp + ":" +
							std::to_string( spec.line ) + ".",
					} );
				}
				if ( spec.powerOfTwo && val->isInt() ) {
					const int64_t iv = val->asInt();
					if ( iv <= 0 || ( iv & ( iv - 1 ) ) != 0 ) {
						++rangeTypeCount;
						diagnostics.push_back( GovernanceDiagnostic{
							DiagnosticSeverity::Error,
							"schema-range-violation",
							cfgDisp,
							val->line(),
							val->column(),
							fullKey,
							"config-schema",
							"Default value " + std::to_string( iv ) + " for '" + fullKey +
								"' must be a power of two",
							"Set '" + fullKey + "' to a power of two (e.g. 64, 128, 256).",
						} );
					}
				}
			}

			if ( spec.kind == SchemaFieldKind::Object && val->isObject() && !spec.children.empty() ) {
				verifyObjectAgainstFields( val->asObject(), spec.children, spec.hasDynamicChildren, cfgDisp,
										   hdrDisp, structName, fullKey, diagnostics, missingCount, extraCount,
										   rangeTypeCount );
			}
		}

		if ( !hasDynamic ) {
			std::vector<std::string> keys;
			keys.reserve( jsonObj.size() );
			for ( size_t i = 0u; i < jsonObj.size(); ++i ) {
				keys.push_back( jsonObj.memberAt( i ).key );
			}
			std::sort( keys.begin(), keys.end() );
			for ( const auto& k : keys ) {
				if ( fields.find( k ) == fields.end() ) {
					const std::string fullKey = engine::core::detail::joinConfigKeyPath( prefix, k );
					++extraCount;
					diagnostics.push_back( GovernanceDiagnostic{
						DiagnosticSeverity::Error,
						"schema-extra-key",
						cfgDisp,
						1u,
						1u,
						fullKey,
						"config-schema",
						"Extra key '" + fullKey + "' in Engine JSON config is not consumed by " + structName +
							"::fromConfig (" + hdrDisp + ")",
						"Either read '" + fullKey + "' in " + structName + "::fromConfig or remove it from " +
							cfgDisp + ".",
					} );
				}
			}
		}
	}

	static void appendInferredSchemaJson( std::string& out, const ConfigValue& val, uint32_t depth ) {
		namespace pe = engine::core::presets::detail::presets_engine;
		if ( depth > engine::core::kMaxConfigJsonDepth ) {
			out.append( "{\"type\":\"null\"}" );
			return;
		}
		const SchemaFieldKind k = configValueToSchemaKind( val );
		if ( k == SchemaFieldKind::Object ) {
			const ConfigObject& obj = val.asObject();
			std::vector<std::string> sortedKeys;
			sortedKeys.reserve( obj.size() );
			for ( size_t i = 0u; i < obj.size(); ++i ) {
				sortedKeys.push_back( obj.memberAt( i ).key );
			}
			std::sort( sortedKeys.begin(), sortedKeys.end() );
			out.append( "{\"type\":\"object\",\"additionalProperties\":false,\"required\":[" );
			for ( size_t i = 0u; i < sortedKeys.size(); ++i ) {
				if ( i > 0u ) {
					out.push_back( ',' );
				}
				engine::core::detail::appendJsonEscapedString( out, sortedKeys[i] );
			}
			out.append( "],\"properties\":{" );
			for ( size_t i = 0u; i < sortedKeys.size(); ++i ) {
				if ( i > 0u ) {
					out.push_back( ',' );
				}
				engine::core::detail::appendJsonEscapedString( out, sortedKeys[i] );
				out.push_back( ':' );
				appendInferredSchemaJson( out, *obj.find( sortedKeys[i] ), depth + 1u );
			}
			out.append( "}}" );
			return;
		}
		if ( k == SchemaFieldKind::Array ) {
			out.append( "{\"type\":\"array\"" );
			const ConfigArray& arr = val.asArray();
			if ( !arr.empty() ) {
				out.append( ",\"items\":" );
				appendInferredSchemaJson( out, arr[0u], depth + 1u );
			}
			out.push_back( '}' );
			return;
		}
		out.append( "{\"type\":" );
		engine::core::detail::appendJsonEscapedString( out, schemaFieldKindName( k ) );
		out.append( ",\"default\":" );
		pe::serializeCanonicalSortedInto( out, val, depth + 1u );
		out.push_back( '}' );
	}

	static void appendFieldSpecSchemaJson( std::string& out, const SchemaFieldSpec& spec,
										   const ConfigValue* defaultVal, uint32_t depth ) {
		namespace pe = engine::core::presets::detail::presets_engine;
		if ( spec.kind == SchemaFieldKind::Object ) {
			const ConfigObject* subDef =
				( defaultVal != nullptr && defaultVal->isObject() ) ? &defaultVal->asObject() : nullptr;
			if ( !spec.children.empty() ) {
				appendObjectFieldsSchemaJson( out, spec.children, subDef, spec.hasDynamicChildren, depth + 1u );
				return;
			}
			if ( subDef != nullptr ) {
				appendInferredSchemaJson( out, *defaultVal, depth + 1u );
				return;
			}
		}
		out.append( "{\"type\":" );
		engine::core::detail::appendJsonEscapedString( out, schemaFieldKindName( spec.kind ) );
		if ( spec.constInt.has_value() ) {
			out.append( ",\"const\":" );
			pe::appendInt64Json( out, *spec.constInt );
		}
		if ( spec.minimum.has_value() &&
			 ( spec.kind == SchemaFieldKind::Integer || spec.kind == SchemaFieldKind::Number ) ) {
			out.append( ",\"minimum\":" );
			if ( spec.kind == SchemaFieldKind::Integer ) {
				pe::appendInt64Json( out, static_cast<int64_t>( std::llround( *spec.minimum ) ) );
			} else {
				pe::appendDoubleJson( out, *spec.minimum );
			}
		}
		if ( spec.maximum.has_value() &&
			 ( spec.kind == SchemaFieldKind::Integer || spec.kind == SchemaFieldKind::Number ) ) {
			out.append( ",\"maximum\":" );
			if ( spec.kind == SchemaFieldKind::Integer ) {
				pe::appendInt64Json( out, static_cast<int64_t>( std::llround( *spec.maximum ) ) );
			} else {
				pe::appendDoubleJson( out, *spec.maximum );
			}
		}
		if ( spec.minLength.has_value() && spec.kind == SchemaFieldKind::String ) {
			out.append( ",\"minLength\":" );
			pe::appendInt64Json( out, *spec.minLength );
		}
		if ( spec.powerOfTwo ) {
			out.append( ",\"x-orra-power-of-two\":true" );
		}
		if ( spec.kind == SchemaFieldKind::Array ) {
			if ( spec.minItems.has_value() ) {
				out.append( ",\"minItems\":" );
				pe::appendInt64Json( out, *spec.minItems );
			}
			if ( spec.maxItems.has_value() ) {
				out.append( ",\"maxItems\":" );
				pe::appendInt64Json( out, *spec.maxItems );
			}
			if ( spec.itemKind.has_value() && *spec.itemKind == SchemaFieldKind::Object ) {
				out.append( ",\"items\":" );
				if ( !spec.itemChildren.empty() ) {
					const ConfigObject* elemDef = nullptr;
					if ( defaultVal != nullptr && defaultVal->isArray() && !defaultVal->asArray().empty() &&
						 defaultVal->asArray()[0u].isObject() ) {
						elemDef = &defaultVal->asArray()[0u].asObject();
					}
					appendObjectFieldsSchemaJson( out, spec.itemChildren, elemDef, spec.hasDynamicChildren,
												  depth + 1u );
				} else {
					out.append( "{\"type\":\"object\"}" );
				}
			} else if ( spec.itemKind.has_value() ) {
				out.append( ",\"items\":{\"type\":" );
				engine::core::detail::appendJsonEscapedString( out, schemaFieldKindName( *spec.itemKind ) );
				if ( spec.itemMin.has_value() ) {
					out.append( ",\"minimum\":" );
					if ( *spec.itemKind == SchemaFieldKind::Integer ) {
						pe::appendInt64Json( out, static_cast<int64_t>( std::llround( *spec.itemMin ) ) );
					} else {
						pe::appendDoubleJson( out, *spec.itemMin );
					}
				}
				if ( spec.itemMax.has_value() ) {
					out.append( ",\"maximum\":" );
					if ( *spec.itemKind == SchemaFieldKind::Integer ) {
						pe::appendInt64Json( out, static_cast<int64_t>( std::llround( *spec.itemMax ) ) );
					} else {
						pe::appendDoubleJson( out, *spec.itemMax );
					}
				}
				out.push_back( '}' );
			} else if ( defaultVal != nullptr && defaultVal->isArray() && !defaultVal->asArray().empty() ) {
				out.append( ",\"items\":" );
				appendInferredSchemaJson( out, defaultVal->asArray()[0u], depth + 1u );
			}
		}
		if ( defaultVal != nullptr && spec.kind != SchemaFieldKind::Object ) {
			out.append( ",\"default\":" );
			pe::serializeCanonicalSortedInto( out, *defaultVal, depth + 1u );
		}
		out.push_back( '}' );
	}

	static void appendObjectFieldsSchemaJson( std::string& out,
											  const std::map<std::string, SchemaFieldSpec>& fields,
											  const ConfigObject* jsonObj, bool allowAdditional,
											  uint32_t depth ) {
		std::set<std::string> allKeys;
		for ( const auto& [k, _] : fields ) {
			(void)_;
			allKeys.insert( k );
		}
		if ( jsonObj != nullptr && allowAdditional ) {
			for ( size_t i = 0u; i < jsonObj->size(); ++i ) {
				allKeys.insert( jsonObj->memberAt( i ).key );
			}
		}
		std::vector<std::string> required;
		for ( const auto& k : allKeys ) {
			if ( auto it = fields.find( k ); it != fields.end() ) {
				if ( !it->second.optional ) {
					required.push_back( k );
				}
			} else if ( jsonObj != nullptr && jsonObj->contains( k ) ) {
				required.push_back( k );
			}
		}
		out.append( "{\"type\":\"object\",\"additionalProperties\":false,\"required\":[" );
		for ( size_t i = 0u; i < required.size(); ++i ) {
			if ( i > 0u ) {
				out.push_back( ',' );
			}
			engine::core::detail::appendJsonEscapedString( out, required[i] );
		}
		out.append( "],\"properties\":{" );
		size_t propIdx = 0u;
		for ( const auto& k : allKeys ) {
			if ( propIdx > 0u ) {
				out.push_back( ',' );
			}
			++propIdx;
			engine::core::detail::appendJsonEscapedString( out, k );
			out.push_back( ':' );
			const ConfigValue* defVal = ( jsonObj != nullptr ) ? jsonObj->find( k ) : nullptr;
			if ( auto it = fields.find( k ); it != fields.end() ) {
				std::string fieldJson;
				appendFieldSpecSchemaJson( fieldJson, it->second, defVal, depth + 1u );
				out.append( fieldJson );
			} else if ( defVal != nullptr ) {
				appendInferredSchemaJson( out, *defVal, depth + 1u );
			} else {
				out.append( "{\"type\":\"null\"}" );
			}
		}
		out.append( "}}" );
	}

	// ---- Internal Linter Sub-Checkers ----

	static void checkOdrSiblingHelpers( const std::vector<std::filesystem::path>& hFiles,
										const std::filesystem::path& displayRoot,
										std::unordered_map<std::string, std::string>& textCache,
										std::vector<GovernanceDiagnostic>& diagnostics ) {
		namespace pe = engine::core::presets::detail::presets_engine;
		std::map<std::string, std::vector<std::filesystem::path>> byDir;
		for ( const auto& hp : hFiles ) {
			byDir[hp.parent_path().generic_string()].push_back( hp );
		}
		for ( auto& [_, siblings] : byDir ) {
			(void)_;
			if ( siblings.size() < 2u ) {
				continue;
			}
			std::sort( siblings.begin(), siblings.end(),
					   []( const auto& a, const auto& b ) { return a.filename() < b.filename(); } );
			using Occ = std::tuple<std::filesystem::path, uint32_t, uint32_t, std::string>;
			std::map<std::tuple<std::string, std::string, std::string>, std::vector<Occ>> defs;
			for ( const auto& hp : siblings ) {
				const std::string& raw = textCache[hp.generic_string()];
				if ( raw.empty() ) {
					continue;
				}
				for ( const auto& fn : detail::governance::extractFreeFunctionsFromHeader( raw ) ) {
					defs[{ fn.nsStr, fn.funcName, fn.paramSig }].emplace_back( hp, fn.line, fn.col,
																			   fn.qualifiedSym );
				}
			}
			for ( const auto& [key, occs] : defs ) {
				if ( occs.size() < 2u ) {
					continue;
				}
				const auto& [nsStr, fnName, sig] = key;
				(void)nsStr;
				const std::string firstRel = pe::relDisplay( std::get<0>( occs[0] ), displayRoot );
				const uint32_t firstLn = std::get<1>( occs[0] );
				const std::string& qsym = std::get<3>( occs[0] );
				for ( size_t oi = 1u; oi < occs.size(); ++oi ) {
					diagnostics.push_back( GovernanceDiagnostic{
						DiagnosticSeverity::Error,
						std::string( lintRuleName( LintRuleId::OdrSiblingHelper ) ),
						pe::relDisplay( std::get<0>( occs[oi] ), displayRoot ),
						std::get<1>( occs[oi] ),
						std::get<2>( occs[oi] ),
						qsym + sig,
						"odr-hygiene",
						"Duplicate non-static free function '" + qsym + sig +
							"' in sibling header (also defined at " + firstRel + ":" + std::to_string( firstLn ) +
							")",
						"Move shared helper '" + fnName +
							"' to a common header, mark it 'static', or isolate inside a header-unique detail namespace.",
					} );
				}
			}
		}
	}

	static void checkMslCpp17Namespaces( const std::vector<std::filesystem::path>& hFiles,
										 const std::vector<std::filesystem::path>& metalFiles,
										 const std::vector<std::filesystem::path>& searchBases,
										 const std::filesystem::path& displayRoot,
										 std::unordered_map<std::string, std::string>& textCache,
										 std::vector<GovernanceDiagnostic>& diagnostics ) {
		namespace pe = engine::core::presets::detail::presets_engine;
		std::unordered_set<std::string> metalIncluded;
		std::unordered_set<std::string> visited;
		std::vector<std::filesystem::path> queue = metalFiles;
		std::error_code ec;
		for ( const auto& mp : metalFiles ) {
			const auto c = std::filesystem::weakly_canonical( mp, ec );
			visited.insert( ec ? mp.generic_string() : c.generic_string() );
		}
		while ( !queue.empty() ) {
			const std::filesystem::path cur = queue.back();
			queue.pop_back();
			std::string raw;
			if ( auto it = textCache.find( cur.generic_string() ); it != textCache.end() ) {
				raw = it->second;
			} else {
				(void)detail::governance::readFileText( cur, raw );
			}
			if ( raw.find( "#include" ) == std::string::npos && raw.find( "# include" ) == std::string::npos ) {
				continue;
			}
			for ( const std::string_view ln : detail::governance::splitLinesView( raw ) ) {
				std::vector<std::string> incs;
				bool isDir = false;
				detail::governance::extractIncludesOnLine( ln, incs, isDir );
				if ( !isDir ) {
					continue;
				}
				for ( const auto& inc : incs ) {
					std::vector<std::filesystem::path> cands;
					cands.push_back( cur.parent_path() / inc );
					for ( const auto& base : searchBases ) {
						cands.push_back( base / inc );
					}
					for ( const auto& cand : cands ) {
						if ( std::filesystem::is_regular_file( cand, ec ) && !ec ) {
							const auto rc = std::filesystem::weakly_canonical( cand, ec );
							const std::string key = ec ? cand.generic_string() : rc.generic_string();
							if ( cand.extension() == ".h" ) {
								metalIncluded.insert( key );
							}
							if ( visited.insert( key ).second ) {
								queue.push_back( cand );
							}
							break;
						}
					}
				}
			}
		}

		auto scanOne = [&]( const std::filesystem::path& p ) {
			const std::string& raw = textCache[p.generic_string()];
			if ( raw.empty() || raw.find( "::" ) == std::string::npos ||
				 raw.find( "namespace" ) == std::string::npos ) {
				return;
			}
			const auto rc = std::filesystem::weakly_canonical( p, ec );
			const std::string key = ec ? p.generic_string() : rc.generic_string();
			const bool isMetalVisible = ( p.extension() == ".metal" ) ||
										( metalIncluded.find( key ) != metalIncluded.end() ) ||
										( p.extension() == ".h" && raw.find( "<metal_stdlib>" ) != std::string::npos );
			if ( !isMetalVisible ) {
				return;
			}
			const std::string stripped = stripCppComments( raw, false );
			const auto lines = detail::governance::splitLinesView( stripped );
			std::vector<std::pair<bool, bool>> ppStack; // (isCpuOnly, inElse)
			for ( size_t li = 0u; li < lines.size(); ++li ) {
				const std::string s = pe::trimAscii( lines[li] );
				if ( !s.empty() && s[0] == '#' ) {
					const std::string rest = pe::trimAscii( std::string_view( s ).substr( 1u ) );
					if ( pe::startsWith( rest, "ifndef" ) &&
						 rest.find( "__METAL_VERSION__" ) != std::string::npos ) {
						ppStack.emplace_back( true, false );
					} else if ( pe::startsWith( rest, "if" ) && !pe::startsWith( rest, "ifdef" ) &&
								rest.find( "!defined" ) != std::string::npos &&
								rest.find( "__METAL_VERSION__" ) != std::string::npos ) {
						ppStack.emplace_back( true, false );
					} else if ( pe::startsWith( rest, "if" ) ) {
						ppStack.emplace_back( false, false );
					} else if ( pe::startsWith( rest, "else" ) ) {
						if ( !ppStack.empty() ) {
							ppStack.back().second = true;
						}
					} else if ( pe::startsWith( rest, "elif" ) ) {
						if ( !ppStack.empty() ) {
							const bool cpuOnly = rest.find( "!defined" ) != std::string::npos &&
												 rest.find( "__METAL_VERSION__" ) != std::string::npos;
							ppStack.back() = { cpuOnly, false };
						}
					} else if ( pe::startsWith( rest, "endif" ) ) {
						if ( !ppStack.empty() ) {
							ppStack.pop_back();
						}
					}
					continue;
				}
				bool cpuOnly = false;
				for ( const auto& [c, inE] : ppStack ) {
					if ( c && !inE ) {
						cpuOnly = true;
						break;
					}
				}
				if ( cpuOnly || lines[li].find( "::" ) == std::string_view::npos ||
					 lines[li].find( "namespace" ) == std::string_view::npos ) {
					continue;
				}
				if ( lines[li].find( "using" ) != std::string_view::npos &&
					 detail::governance::hasWholeWord( lines[li], "using" ) ) {
					continue;
				}
				size_t pos = 0u;
				while ( ( pos = lines[li].find( "namespace", pos ) ) != std::string_view::npos ) {
					const size_t after = pos + 9u;
					if ( ( pos > 0u && detail::governance::isIdentChar( lines[li][pos - 1u] ) ) ||
						 ( after < lines[li].size() && detail::governance::isIdentChar( lines[li][after] ) ) ) {
						pos = after;
						continue;
					}
					size_t q = after;
					while ( q < lines[li].size() &&
							std::isspace( static_cast<unsigned char>( lines[li][q] ) ) != 0 ) {
						++q;
					}
					const size_t nsStart = q;
					std::string ns;
					bool hasSep = false;
					while ( q < lines[li].size() && detail::governance::isIdentStart( lines[li][q] ) ) {
						while ( q < lines[li].size() && detail::governance::isIdentChar( lines[li][q] ) ) {
							ns.push_back( lines[li][q] );
							++q;
						}
						size_t sp = q;
						while ( sp < lines[li].size() &&
								std::isspace( static_cast<unsigned char>( lines[li][sp] ) ) != 0 ) {
							++sp;
						}
						if ( sp + 1u < lines[li].size() && lines[li][sp] == ':' && lines[li][sp + 1u] == ':' ) {
							hasSep = true;
							ns.append( "::" );
							q = sp + 2u;
							while ( q < lines[li].size() &&
									std::isspace( static_cast<unsigned char>( lines[li][q] ) ) != 0 ) {
								++q;
							}
							continue;
						}
						break;
					}
					if ( hasSep ) {
						diagnostics.push_back( GovernanceDiagnostic{
							DiagnosticSeverity::Error,
							std::string( lintRuleName( LintRuleId::MslCpp17Namespace ) ),
							pe::relDisplay( p, displayRoot ),
							static_cast<uint32_t>( li + 1u ),
							static_cast<uint32_t>( nsStart + 1u ),
							ns,
							"metal-3.1-compat",
							"C++17 nested namespace 'namespace " + ns + "' is visible to Metal 3.1 MSL",
							"Replace with nested single-segment namespaces for Metal 3.1 compatibility.",
						} );
					}
					pos = after;
				}
			}
		};

		for ( const auto& p : hFiles ) {
			scanOne( p );
		}
		for ( const auto& p : metalFiles ) {
			scanOne( p );
		}
	}

	static void checkObjcLeaksInHpp( const std::vector<std::filesystem::path>& hppFiles,
									 const std::filesystem::path& displayRoot,
									 std::unordered_map<std::string, std::string>& textCache,
									 std::vector<GovernanceDiagnostic>& diagnostics ) {
		namespace pe = engine::core::presets::detail::presets_engine;
		for ( const auto& p : hppFiles ) {
			const std::string& raw = textCache[p.generic_string()];
			if ( raw.empty() ||
				 ( raw.find( "import" ) == std::string::npos && raw.find( "@interface" ) == std::string::npos &&
				   raw.find( "MTL" ) == std::string::npos && raw.find( "NSString" ) == std::string::npos ) ) {
				continue;
			}
			const std::string stripped = stripCppComments( raw, false );
			const auto lines = detail::governance::splitLinesView( stripped );
			std::vector<std::tuple<bool, bool, bool>> ppStack; // (posObjc, negObjc, inElse)
			for ( size_t li = 0u; li < lines.size(); ++li ) {
				const std::string s = pe::trimAscii( lines[li] );
				if ( !s.empty() && s[0] == '#' ) {
					const std::string rest = pe::trimAscii( std::string_view( s ).substr( 1u ) );
					if ( !pe::startsWith( rest, "import" ) ) {
						if ( pe::startsWith( rest, "ifdef" ) &&
							 rest.find( "__OBJC__" ) != std::string::npos ) {
							ppStack.emplace_back( true, false, false );
						} else if ( pe::startsWith( rest, "ifndef" ) &&
									rest.find( "__OBJC__" ) != std::string::npos ) {
							ppStack.emplace_back( false, true, false );
						} else if ( pe::startsWith( rest, "if" ) ) {
							const bool neg = rest.find( "!defined" ) != std::string::npos &&
											 rest.find( "__OBJC__" ) != std::string::npos;
							const bool pos = !neg && rest.find( "defined" ) != std::string::npos &&
											 rest.find( "__OBJC__" ) != std::string::npos;
							ppStack.emplace_back( pos, neg, false );
						} else if ( pe::startsWith( rest, "else" ) ) {
							if ( !ppStack.empty() ) {
								std::get<2>( ppStack.back() ) = true;
							}
						} else if ( pe::startsWith( rest, "elif" ) ) {
							if ( !ppStack.empty() ) {
								const bool neg = rest.find( "!defined" ) != std::string::npos &&
												 rest.find( "__OBJC__" ) != std::string::npos;
								const bool pos = !neg && rest.find( "defined" ) != std::string::npos &&
												 rest.find( "__OBJC__" ) != std::string::npos;
								ppStack.back() = { pos, neg, false };
							}
						} else if ( pe::startsWith( rest, "endif" ) ) {
							if ( !ppStack.empty() ) {
								ppStack.pop_back();
							}
						}
						continue;
					}
				}
				bool inObjc = false;
				for ( const auto& [posO, negO, inE] : ppStack ) {
					if ( ( posO && !inE ) || ( negO && inE ) ) {
						inObjc = true;
						break;
					}
				}
				if ( inObjc ) {
					continue;
				}
				const std::string codeLine = detail::governance::blankCppStringsOnLine( lines[li] );
				std::string badTok;
				uint32_t col = 1u;
				const std::string ts = pe::trimAscii( codeLine );
				if ( !ts.empty() && ts[0] == '#' ) {
					const std::string r = pe::trimAscii( std::string_view( ts ).substr( 1u ) );
					if ( pe::startsWith( r, "import" ) &&
						 ( r.size() == 6u || !detail::governance::isIdentChar( r[6] ) ) ) {
						badTok = "#import";
						col = static_cast<uint32_t>( codeLine.find( '#' ) + 1u );
					}
				}
				if ( badTok.empty() ) {
					if ( const size_t at = codeLine.find( "@interface" ); at != std::string::npos ) {
						if ( at + 10u == codeLine.size() || !detail::governance::isIdentChar( codeLine[at + 10u] ) ) {
							badTok = "@interface";
							col = static_cast<uint32_t>( at + 1u );
						}
					}
				}
				if ( badTok.empty() ) {
					size_t p2 = 0u;
					while ( ( p2 = codeLine.find( "id", p2 ) ) != std::string::npos ) {
						const bool lOk = ( p2 == 0u ) || !detail::governance::isIdentChar( codeLine[p2 - 1u] );
						const bool rOk = ( p2 + 2u == codeLine.size() ) ||
										 !detail::governance::isIdentChar( codeLine[p2 + 2u] );
						if ( lOk && rOk ) {
							size_t q = p2 + 2u;
							while ( q < codeLine.size() && ( codeLine[q] == ' ' || codeLine[q] == '\t' ) ) {
								++q;
							}
							if ( q < codeLine.size() && codeLine[q] == '<' ) {
								++q;
								while ( q < codeLine.size() && ( codeLine[q] == ' ' || codeLine[q] == '\t' ) ) {
									++q;
								}
								if ( pe::startsWith( std::string_view( codeLine ).substr( q ), "MTL" ) ) {
									badTok = "id<MTL...>";
									col = static_cast<uint32_t>( p2 + 1u );
									break;
								}
							}
						}
						p2 += 2u;
					}
				}
				if ( badTok.empty() ) {
					size_t p3 = 0u;
					while ( ( p3 = codeLine.find( "NSString", p3 ) ) != std::string::npos ) {
						const bool lOk = ( p3 == 0u ) || !detail::governance::isIdentChar( codeLine[p3 - 1u] );
						const bool rOk = ( p3 + 8u == codeLine.size() ) ||
										 !detail::governance::isIdentChar( codeLine[p3 + 8u] );
						if ( lOk && rOk ) {
							size_t q = p3 + 8u;
							while ( q < codeLine.size() && ( codeLine[q] == ' ' || codeLine[q] == '\t' ) ) {
								++q;
							}
							if ( q < codeLine.size() && codeLine[q] == '*' ) {
								badTok = "NSString*";
								col = static_cast<uint32_t>( p3 + 1u );
								break;
							}
						}
						p3 += 8u;
					}
				}
				if ( !badTok.empty() ) {
					diagnostics.push_back( GovernanceDiagnostic{
						DiagnosticSeverity::Error,
						std::string( lintRuleName( LintRuleId::ObjcLeakInCppHeader ) ),
						pe::relDisplay( p, displayRoot ),
						static_cast<uint32_t>( li + 1u ),
						col,
						badTok,
						"tri-mode-headers",
						"Unguarded Objective-C++ construct '" + badTok +
							"' outside '#ifdef __OBJC__' in .hpp header",
						"Wrap Objective-C++ imports and Foundation/Metal types inside '#ifdef __OBJC__ ... #endif'.",
					} );
				}
			}
		}
	}

	static void checkBareDetailTestAmbiguity( const std::vector<std::filesystem::path>& testFiles,
											  const std::vector<std::filesystem::path>& headerFiles,
											  const std::filesystem::path& displayRoot,
											  std::unordered_map<std::string, std::string>& textCache,
											  std::vector<GovernanceDiagnostic>& diagnostics ) {
		namespace pe = engine::core::presets::detail::presets_engine;
		std::vector<const std::filesystem::path*> activeTests;
		for ( const auto& tp : testFiles ) {
			const std::string& raw = textCache[tp.generic_string()];
			if ( raw.find( "detail::" ) != std::string::npos && raw.find( "engine::core" ) != std::string::npos ) {
				activeTests.push_back( &tp );
			}
		}
		if ( activeTests.empty() ) {
			return;
		}

		auto collectNsWithDetail = [&]( std::string_view src, std::unordered_set<std::string>& dst ) {
			if ( src.find( "namespace detail" ) == std::string_view::npos ) {
				return;
			}
			const std::string stripped = stripCppComments( src, true );
			int braceDepth = 0;
			std::vector<std::pair<int, std::vector<std::string>>> nsStack;
			size_t i = 0u;
			const size_t n = stripped.size();
			while ( i < n ) {
				const char c = stripped[i];
				if ( c == '{' ) {
					++braceDepth;
					++i;
					continue;
				}
				if ( c == '}' ) {
					if ( !nsStack.empty() && nsStack.back().first == braceDepth ) {
						nsStack.pop_back();
					}
					braceDepth = std::max( 0, braceDepth - 1 );
					++i;
					continue;
				}
				if ( detail::governance::isIdentStart( c ) ) {
					const size_t st = i;
					while ( i < n && detail::governance::isIdentChar( stripped[i] ) ) {
						++i;
					}
					const std::string_view tok = std::string_view( stripped ).substr( st, i - st );
					if ( tok == "using" ) {
						size_t j = i;
						while ( j < n && std::isspace( static_cast<unsigned char>( stripped[j] ) ) != 0 ) {
							++j;
						}
						if ( pe::startsWith( std::string_view( stripped ).substr( j ), "namespace" ) ) {
							i = j + 9u;
						}
						continue;
					}
					if ( tok == "namespace" ) {
						size_t j = i;
						while ( j < n && std::isspace( static_cast<unsigned char>( stripped[j] ) ) != 0 ) {
							++j;
						}
						if ( j < n && stripped[j] == '{' ) {
							++braceDepth;
							nsStack.emplace_back( braceDepth, std::vector<std::string>{} );
							i = j + 1u;
							continue;
						}
						std::vector<std::string> parts;
						bool okNs = false;
						while ( j < n && detail::governance::isIdentStart( stripped[j] ) ) {
							const size_t ps = j;
							while ( j < n && detail::governance::isIdentChar( stripped[j] ) ) {
								++j;
							}
							parts.emplace_back( std::string_view( stripped ).substr( ps, j - ps ) );
							while ( j < n && std::isspace( static_cast<unsigned char>( stripped[j] ) ) != 0 ) {
								++j;
							}
							if ( j + 1u < n && stripped[j] == ':' && stripped[j + 1u] == ':' ) {
								j += 2u;
								while ( j < n && std::isspace( static_cast<unsigned char>( stripped[j] ) ) != 0 ) {
									++j;
								}
								continue;
							}
							if ( j < n && stripped[j] == '{' ) {
								okNs = true;
							}
							break;
						}
						if ( okNs ) {
							++braceDepth;
							if ( !parts.empty() && parts.back() == "detail" ) {
								std::string parent;
								for ( const auto& [_, segs] : nsStack ) {
									(void)_;
									for ( const auto& s : segs ) {
										if ( !parent.empty() ) {
											parent.append( "::" );
										}
										parent.append( s );
									}
								}
								for ( size_t pi = 0u; pi + 1u < parts.size(); ++pi ) {
									if ( !parent.empty() ) {
										parent.append( "::" );
									}
									parent.append( parts[pi] );
								}
								if ( !parent.empty() ) {
									dst.insert( std::move( parent ) );
								}
							}
							nsStack.emplace_back( braceDepth, std::move( parts ) );
							i = j + 1u;
							continue;
						}
					}
					continue;
				}
				++i;
			}
		};

		std::unordered_set<std::string> nsWithDetail = { "engine::core" };
		for ( const auto& hp : headerFiles ) {
			auto it = textCache.find( hp.generic_string() );
			if ( it != textCache.end() ) {
				collectNsWithDetail( it->second, nsWithDetail );
			}
		}

		for ( const std::filesystem::path* tp : activeTests ) {
			const std::string& raw = textCache[tp->generic_string()];
			const std::string stripped = stripCppComments( raw, true );
			std::unordered_set<std::string> localNs = nsWithDetail;
			collectNsWithDetail( stripped, localNs );

			std::vector<size_t> lineStarts = { 0u };
			for ( size_t k = 0u; k < stripped.size(); ++k ) {
				if ( stripped[k] == '\n' ) {
					lineStarts.push_back( k + 1u );
				}
			}
			auto offToLc = [&]( size_t off ) -> std::pair<uint32_t, uint32_t> {
				auto it = std::upper_bound( lineStarts.begin(), lineStarts.end(), off );
				const size_t li =
					( it == lineStarts.begin() ) ? 0u : static_cast<size_t>( ( it - lineStarts.begin() ) - 1 );
				return { static_cast<uint32_t>( li + 1u ), static_cast<uint32_t>( off - lineStarts[li] + 1u ) };
			};

			std::vector<std::set<std::string>> scopeUsings( 1u );
			const size_t n = stripped.size();
			size_t i = 0u;
			while ( i < n ) {
				const char c = stripped[i];
				if ( c == '{' ) {
					scopeUsings.emplace_back();
					++i;
					continue;
				}
				if ( c == '}' ) {
					if ( scopeUsings.size() > 1u ) {
						scopeUsings.pop_back();
					}
					++i;
					continue;
				}
				if ( detail::governance::isIdentStart( c ) ) {
					const size_t st = i;
					while ( i < n && detail::governance::isIdentChar( stripped[i] ) ) {
						++i;
					}
					const std::string_view tok = std::string_view( stripped ).substr( st, i - st );
					if ( tok == "using" ) {
						size_t j = i;
						while ( j < n && std::isspace( static_cast<unsigned char>( stripped[j] ) ) != 0 ) {
							++j;
						}
						if ( pe::startsWith( std::string_view( stripped ).substr( j ), "namespace" ) &&
							 ( j + 9u >= n || !detail::governance::isIdentChar( stripped[j + 9u] ) ) ) {
							j += 9u;
							while ( j < n && std::isspace( static_cast<unsigned char>( stripped[j] ) ) != 0 ) {
								++j;
							}
							const size_t nsSt = j;
							while ( j < n && ( detail::governance::isIdentChar( stripped[j] ) || stripped[j] == ':' ) ) {
								++j;
							}
							std::string ns = stripped.substr( nsSt, j - nsSt );
							while ( !ns.empty() && ns.front() == ':' ) {
								ns.erase( 0u, 1u );
							}
							while ( j < n && std::isspace( static_cast<unsigned char>( stripped[j] ) ) != 0 ) {
								++j;
							}
							if ( j < n && stripped[j] == ';' && !ns.empty() ) {
								scopeUsings.back().insert( std::move( ns ) );
								i = j + 1u;
								continue;
							}
						}
					} else if ( tok == "detail" && ( st == 0u || stripped[st - 1u] != ':' ) ) {
						size_t j = i;
						while ( j < n && std::isspace( static_cast<unsigned char>( stripped[j] ) ) != 0 ) {
							++j;
						}
						if ( j + 1u < n && stripped[j] == ':' && stripped[j + 1u] == ':' ) {
							j += 2u;
							while ( j < n && std::isspace( static_cast<unsigned char>( stripped[j] ) ) != 0 ) {
								++j;
							}
							const size_t fnSt = j;
							while ( j < n && detail::governance::isIdentChar( stripped[j] ) ) {
								++j;
							}
							if ( j > fnSt ) {
								std::set<std::string> active;
								for ( const auto& sc : scopeUsings ) {
									active.insert( sc.begin(), sc.end() );
								}
								if ( active.find( "engine::core" ) != active.end() ) {
									std::vector<std::string> conflicting;
									for ( const auto& ns : active ) {
										if ( ns != "engine::core" && localNs.find( ns ) != localNs.end() ) {
											conflicting.push_back( ns );
										}
									}
									if ( !conflicting.empty() ) {
										const auto [ln, col] = offToLc( st );
										const std::string sym = "detail::" + stripped.substr( fnSt, j - fnSt );
										diagnostics.push_back( GovernanceDiagnostic{
											DiagnosticSeverity::Error,
											std::string( lintRuleName( LintRuleId::BareDetailTestAmbiguity ) ),
											pe::relDisplay( *tp, displayRoot ),
											ln,
											col,
											sym,
											"namespace-hygiene",
											"Ambiguous unqualified '" + sym +
												"' with both 'using namespace engine::core' and 'using namespace " +
												conflicting.front() + "' active in scope",
											"Qualify explicitly as '" + conflicting.front() + "::" + sym +
												"' or 'engine::core::" + sym + "'.",
										} );
									}
								}
								i = j;
								continue;
							}
						}
					}
					continue;
				}
				++i;
			}
		}
	}

	static void checkMacosSigMacros( const std::vector<std::filesystem::path>& codeFiles,
									 const std::filesystem::path& displayRoot,
									 std::unordered_map<std::string, std::string>& textCache,
									 std::vector<GovernanceDiagnostic>& diagnostics ) {
		namespace pe = engine::core::presets::detail::presets_engine;
		static constexpr std::array<std::string_view, 3> kFns = { "sigemptyset", "sigaddset", "sigfillset" };
		for ( const auto& p : codeFiles ) {
			const std::string& raw = textCache[p.generic_string()];
			if ( raw.empty() ||
				 ( raw.find( kFns[0] ) == std::string::npos && raw.find( kFns[1] ) == std::string::npos &&
				   raw.find( kFns[2] ) == std::string::npos ) ) {
				continue;
			}
			const std::string stripped = stripCppComments( raw, true );
			const auto lines = detail::governance::splitLinesView( stripped );
			for ( size_t li = 0u; li < lines.size(); ++li ) {
				for ( const std::string_view fn : kFns ) {
					size_t pos = 0u;
					while ( ( pos = lines[li].find( fn, pos ) ) != std::string_view::npos ) {
						const size_t end = pos + fn.size();
						const bool rOk = ( end == lines[li].size() ) ||
										 !detail::governance::isIdentChar( lines[li][end] );
						if ( rOk ) {
							size_t b = pos;
							while ( b > 0u && ( lines[li][b - 1u] == ' ' || lines[li][b - 1u] == '\t' ) ) {
								--b;
							}
							if ( b >= 2u && lines[li][b - 2u] == ':' && lines[li][b - 1u] == ':' ) {
								diagnostics.push_back( GovernanceDiagnostic{
									DiagnosticSeverity::Error,
									std::string( lintRuleName( LintRuleId::MacosSigemptysetMacro ) ),
									pe::relDisplay( p, displayRoot ),
									static_cast<uint32_t>( li + 1u ),
									static_cast<uint32_t>( b - 1u ),
									"::" + std::string( fn ),
									"macos-sdk-compat",
									"Qualified '::" + std::string( fn ) +
										"' fails to compile on macOS because <signal.h> defines '" +
										std::string( fn ) + "' as a macro",
									"Call '" + std::string( fn ) + "(...)' without the leading '::' scope qualifier.",
								} );
							}
						}
						pos = end;
					}
				}
			}
		}
	}

	static void checkShaderOslForbidden( const std::vector<std::filesystem::path>& shaderFiles,
										 const std::vector<std::filesystem::path>& jsonFiles,
										 const std::filesystem::path& displayRoot,
										 std::unordered_map<std::string, std::string>& textCache,
										 std::vector<GovernanceDiagnostic>& diagnostics ) {
		namespace pe = engine::core::presets::detail::presets_engine;
		const std::string tok1 = "ShaderNodeScript";
		const std::string tok2 = "OslScriptNode";
		const std::string qTok1 = "\"" + tok1 + "\"";
		const std::string qTok2 = "\"" + tok2 + "\"";

		for ( const auto& p : shaderFiles ) {
			const std::string& raw = textCache[p.generic_string()];
			if ( raw.empty() ||
				 ( raw.find( tok1 ) == std::string::npos && raw.find( tok2 ) == std::string::npos ) ) {
				continue;
			}
			const std::string stripped = stripCppComments( raw, false );
			const auto lines = detail::governance::splitLinesView( stripped );
			for ( size_t li = 0u; li < lines.size(); ++li ) {
				for ( const std::string& tok : { tok1, tok2 } ) {
					if ( detail::governance::hasWholeWord( lines[li], tok ) ) {
						const size_t c = lines[li].find( tok );
						diagnostics.push_back( GovernanceDiagnostic{
							DiagnosticSeverity::Error,
							std::string( lintRuleName( LintRuleId::ShaderOslForbidden ) ),
							pe::relDisplay( p, displayRoot ),
							static_cast<uint32_t>( li + 1u ),
							static_cast<uint32_t>( c + 1u ),
							tok,
							"native-metal-shaders",
							"Forbidden OSL reference '" + tok + "' in shader source",
							"Use native Metal / HLSL shader functions; OSL script nodes are forbidden.",
						} );
					}
				}
			}
		}

		for ( const auto& p : jsonFiles ) {
			const std::string fname = p.filename().generic_string();
			if ( fname == "engine_index.json" || pe::endsWith( fname, ".schema.json" ) ) {
				continue;
			}
			const std::string& raw = textCache[p.generic_string()];
			if ( raw.empty() ) {
				continue;
			}
			const std::string low = pe::toLowerAscii( raw );
			if ( low.find( "shadernodescript" ) == std::string::npos && low.find( "osl" ) == std::string::npos ) {
				continue;
			}
			const auto lines = detail::governance::splitLinesView( raw );
			static constexpr std::array<std::string_view, 4> kOslKeys = {
				"\"node_type\"", "\"type\"", "\"shader_type\"", "\"node_class\"",
			};
			for ( size_t li = 0u; li < lines.size(); ++li ) {
				const std::string lnLow = pe::toLowerAscii( lines[li] );
				std::string sym;
				size_t col = 0u;
				if ( const size_t f1 = lnLow.find( pe::toLowerAscii( qTok1 ) ); f1 != std::string::npos ) {
					sym = tok1;
					col = f1 + 1u;
				} else if ( const size_t f2 = lnLow.find( pe::toLowerAscii( qTok2 ) ); f2 != std::string::npos ) {
					sym = tok2;
					col = f2 + 1u;
				} else {
					for ( const std::string_view kk : kOslKeys ) {
						if ( const size_t kp = lnLow.find( kk ); kp != std::string::npos ) {
							size_t cp = kp + kk.size();
							while ( cp < lnLow.size() && ( lnLow[cp] == ' ' || lnLow[cp] == '\t' ) ) {
								++cp;
							}
							if ( cp < lnLow.size() && lnLow[cp] == ':' ) {
								++cp;
								while ( cp < lnLow.size() && ( lnLow[cp] == ' ' || lnLow[cp] == '\t' ) ) {
									++cp;
								}
								if ( pe::startsWith( std::string_view( lnLow ).substr( cp ), "\"osl\"" ) ) {
									sym = "OSL";
									col = kp + 1u;
									break;
								}
							}
						}
					}
				}
				if ( !sym.empty() ) {
					diagnostics.push_back( GovernanceDiagnostic{
						DiagnosticSeverity::Error,
						std::string( lintRuleName( LintRuleId::ShaderOslForbidden ) ),
						pe::relDisplay( p, displayRoot ),
						static_cast<uint32_t>( li + 1u ),
						static_cast<uint32_t>( col ),
						sym,
						"native-metal-shaders",
						"Forbidden OSL / ShaderNodeScript reference in shader or graph config",
						"Replace OSL script nodes with native Metal/Blender shader nodes.",
					} );
				}
			}
		}
	}

	static void checkJsonNonFinite( const std::vector<std::filesystem::path>& jsonFiles,
									const std::filesystem::path& displayRoot,
									std::unordered_map<std::string, std::string>& textCache,
									std::vector<GovernanceDiagnostic>& diagnostics ) {
		namespace pe = engine::core::presets::detail::presets_engine;
		for ( const auto& p : jsonFiles ) {
			const std::string& raw = textCache[p.generic_string()];
			if ( raw.empty() ) {
				continue;
			}
			if ( raw.find( "NaN" ) == std::string::npos && raw.find( "Infinity" ) == std::string::npos &&
				 raw.find( 'e' ) == std::string::npos && raw.find( 'E' ) == std::string::npos ) {
				continue;
			}
			const auto lines = detail::governance::splitLinesView( raw );
			bool foundInFile = false;
			for ( size_t li = 0u; li < lines.size(); ++li ) {
				const std::string_view line = lines[li];
				if ( line.find( "NaN" ) == std::string_view::npos &&
					 line.find( "Infinity" ) == std::string_view::npos &&
					 line.find( 'e' ) == std::string_view::npos && line.find( 'E' ) == std::string_view::npos ) {
					continue;
				}
				const std::string blanked = detail::governance::blankCppStringsOnLine( line );
				size_t i = 0u;
				while ( i < blanked.size() ) {
					const char ch = blanked[i];
					if ( ch == '-' || ch == 'N' || ch == 'I' ||
						 std::isdigit( static_cast<unsigned char>( ch ) ) != 0 ) {
						if ( i > 0u && detail::governance::isIdentChar( blanked[i - 1u] ) ) {
							++i;
							continue;
						}
						const size_t st = i;
						if ( pe::startsWith( std::string_view( blanked ).substr( i ), "NaN" ) ||
							 pe::startsWith( std::string_view( blanked ).substr( i ), "-NaN" ) ||
							 pe::startsWith( std::string_view( blanked ).substr( i ), "Infinity" ) ||
							 pe::startsWith( std::string_view( blanked ).substr( i ), "-Infinity" ) ) {
							if ( blanked[i] == '-' ) {
								++i;
							}
							while ( i < blanked.size() && detail::governance::isIdentChar( blanked[i] ) ) {
								++i;
							}
							const std::string tok( blanked.substr( st, i - st ) );
							if ( tok == "NaN" || tok == "-NaN" || tok == "Infinity" || tok == "-Infinity" ) {
								foundInFile = true;
								diagnostics.push_back( GovernanceDiagnostic{
									DiagnosticSeverity::Error,
									std::string( lintRuleName( LintRuleId::JsonNonFiniteNumber ) ),
									pe::relDisplay( p, displayRoot ),
									static_cast<uint32_t>( li + 1u ),
									static_cast<uint32_t>( st + 1u ),
									tok,
									"strict-rfc8259-json",
									"Non-finite or overflowing JSON numeric token '" + tok + "'",
									"Replace with a finite IEEE-754 double literal (RFC 8259 forbids NaN/Infinity/overflow).",
								} );
								continue;
							}
						}
						// Numeric token with exponent
						size_t j = st;
						if ( blanked[j] == '-' ) {
							++j;
						}
						bool sawDig = false;
						while ( j < blanked.size() && std::isdigit( static_cast<unsigned char>( blanked[j] ) ) != 0 ) {
							sawDig = true;
							++j;
						}
						if ( j < blanked.size() && blanked[j] == '.' ) {
							++j;
							while ( j < blanked.size() &&
									std::isdigit( static_cast<unsigned char>( blanked[j] ) ) != 0 ) {
								sawDig = true;
								++j;
							}
						}
						if ( sawDig && j < blanked.size() && ( blanked[j] == 'e' || blanked[j] == 'E' ) ) {
							++j;
							if ( j < blanked.size() && ( blanked[j] == '+' || blanked[j] == '-' ) ) {
								++j;
							}
							bool sawExp = false;
							while ( j < blanked.size() &&
									std::isdigit( static_cast<unsigned char>( blanked[j] ) ) != 0 ) {
								sawExp = true;
								++j;
							}
							if ( sawExp && ( j == blanked.size() || !detail::governance::isIdentChar( blanked[j] ) ) ) {
								const std::string tok( blanked.substr( st, j - st ) );
								double dval = 0.0;
								if ( !engine::core::detail::parseStrictDouble( tok, dval ) ) {
									foundInFile = true;
									diagnostics.push_back( GovernanceDiagnostic{
										DiagnosticSeverity::Error,
										std::string( lintRuleName( LintRuleId::JsonNonFiniteNumber ) ),
										pe::relDisplay( p, displayRoot ),
										static_cast<uint32_t>( li + 1u ),
										static_cast<uint32_t>( st + 1u ),
										tok,
										"strict-rfc8259-json",
										"Non-finite or overflowing JSON numeric token '" + tok + "'",
										"Replace with a finite IEEE-754 double literal.",
									} );
								}
								i = j;
								continue;
							}
						}
					}
					++i;
				}
			}
			if ( !foundInFile &&
				 ( raw.find( "NaN" ) != std::string::npos || raw.find( "Infinity" ) != std::string::npos ) ) {
				auto parsed = engine::core::parseConfigJson( raw, p.string() );
				if ( !parsed ) {
					const std::string lowMsg = pe::toLowerAscii( parsed.error().message );
					if ( lowMsg.find( "non-finite" ) != std::string::npos ||
						 lowMsg.find( "overflow" ) != std::string::npos ) {
						diagnostics.push_back( GovernanceDiagnostic{
							DiagnosticSeverity::Error,
							std::string( lintRuleName( LintRuleId::JsonNonFiniteNumber ) ),
							pe::relDisplay( p, displayRoot ),
							parsed.error().line > 0u ? parsed.error().line : 1u,
							parsed.error().column > 0u ? parsed.error().column : 1u,
							{},
							"strict-rfc8259-json",
							parsed.error().message,
							"Replace non-finite numeric literal with a finite IEEE-754 double.",
						} );
					}
				}
			}
		}
	}

	static void checkDocsMermaidAndLinks( const std::vector<std::filesystem::path>& mdFiles,
										  const std::filesystem::path& displayRoot, bool checkMermaid,
										  bool checkRelLinks, bool checkAnchors,
										  std::unordered_map<std::string, std::string>& textCache,
										  LintReport& report ) {
		namespace pe = engine::core::presets::detail::presets_engine;
		std::unordered_map<std::string, std::unordered_set<std::string>> anchorCache;

		auto getAnchorsForFile = [&]( const std::filesystem::path& targetMd ) -> const std::unordered_set<std::string>& {
			std::error_code ec;
			const auto canon = std::filesystem::weakly_canonical( targetMd, ec );
			const std::string key = ec ? targetMd.generic_string() : canon.generic_string();
			if ( auto it = anchorCache.find( key ); it != anchorCache.end() ) {
				return it->second;
			}
			std::string content;
			if ( auto cit = textCache.find( targetMd.generic_string() ); cit != textCache.end() ) {
				content = cit->second;
			} else {
				(void)detail::governance::readFileText( targetMd, content );
			}
			auto [insIt, _] = anchorCache.emplace( key, detail::governance::extractMarkdownAnchors( content ) );
			(void)_;
			return insIt->second;
		};

		for ( const auto& mdPath : mdFiles ) {
			const std::string& raw = textCache[mdPath.generic_string()];
			if ( raw.empty() ) {
				continue;
			}
			const std::string rel = pe::relDisplay( mdPath, displayRoot );
			const auto lines = detail::governance::splitLinesView( raw );

			bool inFence = false;
			bool inMermaid = false;
			char fenceChar = '`';
			size_t fenceLen = 0u;
			uint32_t mermaidStartLine = 0u;
			std::vector<std::string_view> mermaidLines;

			for ( size_t li = 0u; li < lines.size(); ++li ) {
				const std::string_view line = lines[li];
				size_t b = 0u;
				while ( b < line.size() && line[b] == ' ' && b < 3u ) {
					++b;
				}
				const std::string_view trimmed = line.substr( b );

				if ( !trimmed.empty() && ( trimmed[0] == '`' || trimmed[0] == '~' ) ) {
					size_t run = 0u;
					while ( run < trimmed.size() && trimmed[run] == trimmed[0] ) {
						++run;
					}
					if ( run >= 3u ) {
						if ( !inFence ) {
							inFence = true;
							fenceChar = trimmed[0];
							fenceLen = run;
							const std::string info = pe::trimAscii( trimmed.substr( run ) );
							if ( checkMermaid && fenceChar == '`' && pe::startsWith( info, "mermaid" ) ) {
								inMermaid = true;
								mermaidStartLine = static_cast<uint32_t>( li + 1u );
								mermaidLines.clear();
							}
							continue;
						}
						if ( trimmed[0] == fenceChar && run >= fenceLen &&
							 pe::isWhitespaceOnly( trimmed.substr( run ) ) ) {
							if ( inMermaid ) {
								++report.counts.mermaidBlocks;
								size_t firstIdx = std::string::npos;
								std::string firstLine;
								for ( size_t mi = 0u; mi < mermaidLines.size(); ++mi ) {
									const std::string ms = pe::trimAscii( mermaidLines[mi] );
									if ( !ms.empty() && !pe::startsWith( ms, "%%" ) ) {
										firstIdx = mi;
										firstLine = ms;
										break;
									}
								}
								if ( firstIdx == std::string::npos ) {
									++report.counts.invalidMermaidTypes;
									report.diagnostics.push_back( GovernanceDiagnostic{
										DiagnosticSeverity::Error,
										std::string( lintRuleName( LintRuleId::DocMermaidSyntax ) ),
										rel,
										mermaidStartLine,
										1u,
										"(empty)",
										"docs-mermaid",
										"Empty Mermaid diagram block",
										"Specify a supported Mermaid diagram type (flowchart, graph, sequenceDiagram, stateDiagram-v2, classDiagram, erDiagram, xychart-beta).",
									} );
								} else {
									const size_t sp = firstLine.find_first_of( " \t" );
									const std::string kind =
										( sp == std::string::npos ) ? firstLine : firstLine.substr( 0u, sp );
									++report.mermaidDiagramTypes[kind];
									if ( !detail::governance::isSupportedMermaidType( kind ) ) {
										++report.counts.invalidMermaidTypes;
										report.diagnostics.push_back( GovernanceDiagnostic{
											DiagnosticSeverity::Error,
											std::string( lintRuleName( LintRuleId::DocMermaidSyntax ) ),
											rel,
											mermaidStartLine + 1u + static_cast<uint32_t>( firstIdx ),
											1u,
											kind,
											"docs-mermaid",
											"Unsupported Mermaid diagram type '" + kind + "'",
											"Use a supported type: classDiagram, erDiagram, flowchart, graph, sequenceDiagram, stateDiagram, stateDiagram-v2, xychart-beta.",
										} );
									} else if ( kind == "sequenceDiagram" ) {
										for ( size_t mi = 0u; mi < mermaidLines.size(); ++mi ) {
											const std::string ms = pe::trimAscii( mermaidLines[mi] );
											if ( ms.empty() || pe::startsWith( ms, "%%" ) ) {
												continue;
											}
											const size_t colon = ms.find( ':' );
											if ( colon == std::string::npos ) {
												continue;
											}
											const std::string_view labelPart =
												std::string_view( ms ).substr( colon + 1u );
											size_t semiPos = 0u;
											if ( detail::governance::hasUnescapedSequenceSemicolon( labelPart,
																									semiPos ) ) {
												++report.counts.sequenceSemicolonWarnings;
												const size_t rawColon = mermaidLines[mi].find( ':' );
												const uint32_t col =
													( rawColon != std::string_view::npos )
														? static_cast<uint32_t>( rawColon + 2u + semiPos )
														: 1u;
												report.diagnostics.push_back( GovernanceDiagnostic{
													DiagnosticSeverity::Warning,
													std::string( lintRuleName( LintRuleId::DocMermaidSyntax ) ),
													rel,
													mermaidStartLine + 1u + static_cast<uint32_t>( mi ),
													col,
													";",
													"docs-mermaid",
													"Unescaped semicolon ';' in Mermaid sequenceDiagram label",
													"Escape semicolons as '#59;' or rephrase with a comma/dash.",
												} );
											}
										}
									}
								}
							}
							inFence = false;
							inMermaid = false;
							mermaidLines.clear();
							continue;
						}
					}
				}

				if ( inMermaid ) {
					mermaidLines.push_back( line );
					continue;
				}
				if ( inFence || ( !checkRelLinks && !checkAnchors ) ) {
					continue;
				}

				// Scan inline Markdown links `[label](target)` skipping inline code spans `` `...` ``
				size_t i = 0u;
				while ( i < line.size() ) {
					if ( line[i] == '`' ) {
						size_t ticks = 0u;
						while ( i + ticks < line.size() && line[i + ticks] == '`' ) {
							++ticks;
						}
						const std::string closeTicks( ticks, '`' );
						const size_t endTicks = line.find( closeTicks, i + ticks );
						if ( endTicks != std::string_view::npos ) {
							i = endTicks + ticks;
							continue;
						}
						i += ticks;
						continue;
					}
					if ( line[i] == '[' ) {
						// Find matching `]` respecting nested brackets and inline code spans
						size_t rb = std::string_view::npos;
						int bDepth = 1;
						for ( size_t k = i + 1u; k < line.size(); ++k ) {
							if ( line[k] == '\\' && k + 1u < line.size() ) {
								++k;
								continue;
							}
							if ( line[k] == '`' ) {
								size_t tk = 0u;
								while ( k + tk < line.size() && line[k + tk] == '`' ) {
									++tk;
								}
								const std::string endTk( tk, '`' );
								const size_t closeTk = line.find( endTk, k + tk );
								if ( closeTk != std::string_view::npos ) {
									k = closeTk + tk - 1u;
									continue;
								}
								k += tk - 1u;
								continue;
							}
							if ( line[k] == '[' ) {
								++bDepth;
							} else if ( line[k] == ']' ) {
								--bDepth;
								if ( bDepth == 0 ) {
									rb = k;
									break;
								}
							}
						}
						if ( rb != std::string_view::npos && rb + 1u < line.size() && line[rb + 1u] == '(' ) {
							// Skip image badges or balanced parens inside URL
							int pDepth = 1;
							size_t rp = rb + 2u;
							while ( rp < line.size() && pDepth > 0 ) {
								if ( line[rp] == '\\' && rp + 1u < line.size() ) {
									rp += 2u;
									continue;
								}
								if ( line[rp] == '(' ) {
									++pDepth;
								} else if ( line[rp] == ')' ) {
									--pDepth;
									if ( pDepth == 0 ) {
										break;
									}
								}
								++rp;
							}
							if ( pDepth == 0 ) {
								std::string rawTarget =
									pe::trimAscii( line.substr( rb + 2u, rp - ( rb + 2u ) ) );
								if ( rawTarget.size() >= 2u && rawTarget.front() == '<' &&
									 rawTarget.back() == '>' ) {
									rawTarget = rawTarget.substr( 1u, rawTarget.size() - 2u );
								} else if ( const size_t sp = rawTarget.find_first_of( " \t" );
											sp != std::string::npos ) {
									rawTarget.erase( sp );
								}

								if ( !rawTarget.empty() && !detail::governance::isExternalLinkScheme( rawTarget ) ) {
									++report.counts.docLinksChecked;
									const size_t hashPos = rawTarget.find( '#' );
									std::string pathPart = ( hashPos == std::string::npos )
															   ? rawTarget
															   : rawTarget.substr( 0u, hashPos );
									std::string anchorPart =
										( hashPos == std::string::npos ) ? std::string{} : rawTarget.substr( hashPos + 1u );
									if ( const size_t qm = pathPart.find( '?' ); qm != std::string::npos ) {
										pathPart.erase( qm );
									}
									pathPart = detail::governance::urlDecodeBasic( pathPart );

									std::filesystem::path resolvedTarget = mdPath;
									bool targetExists = true;
									if ( !pathPart.empty() ) {
										resolvedTarget = mdPath.parent_path() / std::filesystem::path( pathPart );
										std::error_code ec;
										targetExists = std::filesystem::exists( resolvedTarget, ec ) && !ec;
										if ( !targetExists && checkRelLinks ) {
											++report.counts.brokenRelativeLinks;
											report.diagnostics.push_back( GovernanceDiagnostic{
												DiagnosticSeverity::Error,
												std::string( lintRuleName( LintRuleId::DocBrokenRelativeLink ) ),
												rel,
												static_cast<uint32_t>( li + 1u ),
												static_cast<uint32_t>( rb + 3u ),
												rawTarget,
												"docs-links",
												"Broken relative Markdown link '" + rawTarget + "' (target not found)",
												"Fix the relative file path from '" + rel + "' or create the referenced file.",
											} );
										}
									}

									if ( checkAnchors && targetExists && !anchorPart.empty() &&
										 resolvedTarget.extension() == ".md" &&
										 !detail::governance::isLineRangeAnchor( anchorPart ) ) {
										const std::string wantAnchor = pe::toLowerAscii( anchorPart );
										const auto& knownAnchors = getAnchorsForFile( resolvedTarget );
										if ( knownAnchors.find( wantAnchor ) == knownAnchors.end() ) {
											++report.counts.brokenAnchors;
											report.diagnostics.push_back( GovernanceDiagnostic{
												DiagnosticSeverity::Error,
												std::string( lintRuleName( LintRuleId::DocBrokenAnchor ) ),
												rel,
												static_cast<uint32_t>( li + 1u ),
												static_cast<uint32_t>( rb + 3u ),
												"#" + anchorPart,
												"docs-links",
												"Broken Markdown heading anchor '#" + anchorPart + "' in '" +
													pe::relDisplay( resolvedTarget, displayRoot ) + "'",
												"Update the '#anchor' slug to match an existing heading in the target Markdown file.",
											} );
										}
									}
								}
								i = rp + 1u;
								continue;
							}
						}
					}
					++i;
				}
			}
		}
	}

public:
	explicit EngineGovernance( EngineGovernanceConfig cfg = {} )
		: cfg_( std::move( cfg ) ), workspaceRoot_( engine::core::detail::discoverConfigRoot( {} ) ) {}

	EngineGovernance( std::filesystem::path workspaceRoot, EngineGovernanceConfig cfg = {} )
		: cfg_( std::move( cfg ) ), workspaceRoot_{} {
		workspaceRoot_ = resolveWorkspaceRoot( workspaceRoot );
	}

	[[nodiscard]] const EngineGovernanceConfig& config() const noexcept { return cfg_; }
	[[nodiscard]] const std::filesystem::path& workspaceRoot() const noexcept { return workspaceRoot_; }

	// ========================================================================
	// 1. Mirror & Boundary Auditor (`check-config-mirror.py` parity)
	// ========================================================================

	[[nodiscard]] MirrorBoundaryReport auditMirrorAndBoundaries( const MirrorBoundaryOptions& opts = {} ) const {
		namespace pe = engine::core::presets::detail::presets_engine;
		const auto t0 = std::chrono::steady_clock::now();
		const std::filesystem::path wsRoot = resolveWorkspaceRoot( opts.workspaceRoot );
		MirrorBoundaryReport report{};

		std::vector<std::string> siblingDomains;
		if ( opts.auditSiblingConfigDomains && cfg_.auditSiblingConfigDomains ) {
			siblingDomains = discoverSiblingConfigDomains( wsRoot );
		}
		for ( const auto& extra : opts.extraMirrorDomains ) {
			if ( extra != cfg_.engineDomainDir &&
				 std::find( siblingDomains.begin(), siblingDomains.end(), extra ) == siblingDomains.end() ) {
				siblingDomains.push_back( extra );
			}
		}
		std::sort( siblingDomains.begin(), siblingDomains.end() );

		// ---- Part A: Config Mirror Audit ----
		if ( opts.checkMirror ) {
			std::vector<std::string> domains;
			domains.push_back( cfg_.engineDomainDir );
			domains.insert( domains.end(), siblingDomains.begin(), siblingDomains.end() );

			for ( const auto& domain : domains ) {
				const std::filesystem::path domainDir = wsRoot / domain;
				const std::filesystem::path configRoot = domainDir / cfg_.configSubdir;
				std::error_code ec;
				if ( !std::filesystem::is_directory( configRoot, ec ) || ec ) {
					continue;
				}

				// Collect module directories and stems (excluding Config/)
				std::set<std::string> moduleDirs;
				std::unordered_map<std::string, std::unordered_set<std::string>> moduleStems;
				moduleDirs.insert( "" );

				for ( std::filesystem::recursive_directory_iterator it( domainDir, ec );
					  !ec && it != std::filesystem::recursive_directory_iterator(); it.increment( ec ) ) {
					const auto& entry = *it;
					const std::string name = entry.path().filename().generic_string();
					if ( entry.is_directory( ec ) && !ec ) {
						if ( name.empty() || name[0] == '.' || detail::governance::isSkipDirName( name ) ||
							 name == cfg_.configSubdir ) {
							it.disable_recursion_pending();
							continue;
						}
						std::filesystem::path relDir = std::filesystem::relative( entry.path(), domainDir, ec );
						if ( !ec ) {
							const std::string rd = ( relDir == "." ) ? std::string{} : relDir.generic_string();
							moduleDirs.insert( rd );
						}
						continue;
					}
					if ( !entry.is_regular_file( ec ) || ec ) {
						continue;
					}
					const std::string ext = entry.path().extension().generic_string();
					if ( !detail::governance::isCodeExtension( ext ) ) {
						continue;
					}
					std::filesystem::path relDir =
						std::filesystem::relative( entry.path().parent_path(), domainDir, ec );
					const std::string rd = ( ec || relDir == "." ) ? std::string{} : relDir.generic_string();
					moduleDirs.insert( rd );
					const std::string stem = entry.path().stem().generic_string();
					auto& setRef = moduleStems[rd];
					setRef.insert( symbolToSnakeCase( stem ) );
					setRef.insert( pe::toLowerAscii( stem ) );
				}

				std::vector<std::filesystem::path> cfgFiles;
				for ( std::filesystem::recursive_directory_iterator it( configRoot, ec );
					  !ec && it != std::filesystem::recursive_directory_iterator(); it.increment( ec ) ) {
					const auto& entry = *it;
					const std::string name = entry.path().filename().generic_string();
					if ( name.empty() || name[0] == '.' || detail::governance::isSkipDirName( name ) ) {
						if ( entry.is_directory( ec ) ) {
							it.disable_recursion_pending();
						}
						continue;
					}
					if ( entry.is_regular_file( ec ) && !ec ) {
						cfgFiles.push_back( entry.path() );
					}
				}
				std::sort( cfgFiles.begin(), cfgFiles.end() );

				for ( const auto& cfgFile : cfgFiles ) {
					++report.counts.configsChecked;
					if ( domain == cfg_.engineDomainDir ) {
						++report.counts.engineConfigs;
					} else {
						++report.counts.siblingDomainConfigs;
					}
					const std::string relCfg = pe::relDisplay( cfgFile, wsRoot );
					const std::string stem = cfgFile.stem().generic_string();
					const std::string suffix = cfgFile.extension().generic_string();

					if ( !pe::endsWith( stem, "_config" ) || suffix.empty() ) {
						report.mirrorViolations.push_back( GovernanceDiagnostic{
							DiagnosticSeverity::Error,
							"mirror-naming",
							relCfg,
							0u,
							0u,
							cfgFile.filename().generic_string(),
							"config-mirror",
							"config file must follow '<snake_name>_config.<ext>' naming (got '" +
								cfgFile.filename().generic_string() + "')",
							"Rename config file to '<snake_name>_config.json'.",
						} );
						continue;
					}

					const std::string baseName = stem.substr( 0u, stem.size() - 7u );
					if ( baseName.empty() || baseName != symbolToSnakeCase( baseName ) ) {
						report.mirrorViolations.push_back( GovernanceDiagnostic{
							DiagnosticSeverity::Error,
							"mirror-naming",
							relCfg,
							0u,
							0u,
							baseName,
							"config-mirror",
							"config prefix '" + baseName + "' must be snake_case",
							"Rename prefix to '" + symbolToSnakeCase( baseName ) + "'.",
						} );
					}

					if ( suffix == ".json" ) {
						auto doc = engine::core::parseConfigFile( cfgFile );
						if ( !doc ) {
							report.mirrorViolations.push_back( GovernanceDiagnostic{
								DiagnosticSeverity::Error,
								"mirror-json",
								relCfg,
								doc.error().line,
								doc.error().column,
								doc.error().keyPath,
								"config-mirror",
								"strict JSON parse error: " + doc.error().message,
								"Ensure strict RFC 8259 JSON with zero duplicate keys and finite numbers.",
							} );
						} else if ( !doc.value().isObject() ) {
							report.mirrorViolations.push_back( GovernanceDiagnostic{
								DiagnosticSeverity::Error,
								"mirror-json",
								relCfg,
								doc.value().line(),
								doc.value().column(),
								{},
								"config-mirror",
								"root JSON value must be an object",
								"Wrap config keys in a root JSON object.",
							} );
						} else {
							const ConfigValue* sv = doc.value().asObject().find( "schema_version" );
							if ( sv == nullptr ) {
								report.mirrorViolations.push_back( GovernanceDiagnostic{
									DiagnosticSeverity::Error,
									"mirror-json",
									relCfg,
									1u,
									1u,
									"schema_version",
									"config-mirror",
									"missing required 'schema_version' key (expected " +
										std::to_string( cfg_.expectedConfigSchemaVersion ) + ")",
									"Add \"schema_version\": 1 to the root JSON object.",
								} );
							} else if ( !sv->isInt() ||
										sv->asInt() != static_cast<int64_t>( cfg_.expectedConfigSchemaVersion ) ) {
								report.mirrorViolations.push_back( GovernanceDiagnostic{
									DiagnosticSeverity::Error,
									"mirror-json",
									relCfg,
									sv->line(),
									sv->column(),
									"schema_version",
									"config-mirror",
									"expected integer 'schema_version': " +
										std::to_string( cfg_.expectedConfigSchemaVersion ),
									"Set integer \"schema_version\": 1.",
								} );
							}
						}
					}

					std::filesystem::path relSubPath =
						std::filesystem::relative( cfgFile.parent_path(), configRoot, ec );
					const std::string relSub =
						( ec || relSubPath == "." ) ? std::string{} : relSubPath.generic_string();
					if ( moduleDirs.find( relSub ) == moduleDirs.end() ) {
						report.mirrorViolations.push_back( GovernanceDiagnostic{
							DiagnosticSeverity::Error,
							"mirror-orphan-dir",
							relCfg,
							0u,
							0u,
							relSub,
							"config-mirror",
							"no mirrored module directory '" + domain + "/" + relSub + "' exists for this config",
							"Move config under a real mirrored module directory or remove orphaned config.",
						} );
					} else {
						const auto stIt = moduleStems.find( relSub );
						const bool foundStem = ( stIt != moduleStems.end() &&
												 stIt->second.find( baseName ) != stIt->second.end() );
						const std::string dirSnake =
							relSub.empty() ? std::string{} : symbolToSnakeCase( relSubPath.filename().generic_string() );
						if ( !foundStem && baseName != dirSnake ) {
							report.mirrorViolations.push_back( GovernanceDiagnostic{
								DiagnosticSeverity::Error,
								"mirror-orphan-file",
								relCfg,
								0u,
								0u,
								baseName,
								"config-mirror",
								"orphaned config '" + baseName + "_config" + suffix + "': no matching module in '" +
									domain + "/" + relSub + "'",
								"Verify the module filename converts via symbolToSnakeCase() to '" + baseName + "'.",
							} );
						}
					}
				}
			}
			report.counts.mirrorViolations = report.mirrorViolations.size();
		}

		// ---- Part B: Dependency & Symbol Boundary Audit ----
		if ( opts.checkBoundaries ) {
			std::error_code ec;
			for ( const auto& hoRel : opts.requiredHandsOffPaths ) {
				if ( !std::filesystem::exists( wsRoot / hoRel, ec ) || ec ) {
					++report.counts.missingHandsOff;
					report.boundaryViolations.push_back( GovernanceDiagnostic{
						DiagnosticSeverity::Error,
						"hands-off-missing",
						hoRel,
						0u,
						0u,
						hoRel,
						"boundaries",
						"required hands-off path is missing",
						"Restore the protected hands-off path.",
					} );
				}
			}

			std::vector<std::string> effIncPrefixes = opts.forbiddenIncludePrefixes;
			std::vector<std::string> effPathLiterals = opts.forbiddenPathLiterals;
			const std::string wsName = wsRoot.filename().generic_string();
			for ( const auto& sib : siblingDomains ) {
				effIncPrefixes.push_back( sib + "/" );
				effIncPrefixes.push_back( "/" + sib + "/" );
				effPathLiterals.push_back( sib + "/" );
				effPathLiterals.push_back( "/" + sib + "/" );
				if ( !wsName.empty() ) {
					effPathLiterals.push_back( wsName + "/" + sib + "/" );
					effPathLiterals.push_back( "/" + wsName + "/" + sib + "/" );
				}
			}

			const std::unordered_set<std::string> allowlist( opts.allowlistedEngineApiFiles.begin(),
															 opts.allowlistedEngineApiFiles.end() );
			const detail::governance::CompiledSymbolMatcher symMatcher( opts.forbiddenSymbols );

			std::vector<std::filesystem::path> codeFiles;
			for ( std::filesystem::recursive_directory_iterator it( wsRoot, ec );
				  !ec && it != std::filesystem::recursive_directory_iterator(); it.increment( ec ) ) {
				const auto& entry = *it;
				const std::string name = entry.path().filename().generic_string();
				if ( entry.is_directory( ec ) && !ec ) {
					if ( name.empty() || name[0] == '.' || detail::governance::isSkipDirName( name ) ) {
						it.disable_recursion_pending();
						continue;
					}
					if ( !opts.includeTests && entry.path().parent_path() == wsRoot && name == cfg_.testsSubdir ) {
						it.disable_recursion_pending();
						continue;
					}
					continue;
				}
				if ( !entry.is_regular_file( ec ) || ec ) {
					continue;
				}
				const std::string ext = entry.path().extension().generic_string();
				if ( detail::governance::isCodeExtension( ext ) ) {
					codeFiles.push_back( entry.path() );
				}
			}
			std::sort( codeFiles.begin(), codeFiles.end() );

			auto includeMatchesForbidden = [&]( std::string_view inc ) -> bool {
				for ( const auto& pfx : effIncPrefixes ) {
					if ( pfx.empty() ) {
						continue;
					}
					if ( pfx.front() == '/' ) {
						if ( inc.find( pfx ) != std::string_view::npos ) {
							return true;
						}
					} else if ( pe::startsWith( inc, pfx ) || inc.find( "/" + pfx ) != std::string_view::npos ||
								( pfx.find( '/' ) != std::string::npos &&
								  inc.find( pfx ) != std::string_view::npos ) ) {
						return true;
					}
				}
				return false;
			};

			auto literalMatchesForbidden = [&]( std::string_view lit ) -> bool {
				for ( const auto& pfx : effPathLiterals ) {
					if ( !pfx.empty() && pe::startsWith( lit, pfx ) ) {
						return true;
					}
				}
				return false;
			};

			for ( const auto& fpath : codeFiles ) {
				++report.counts.filesScanned;
				const std::string rel = pe::relDisplay( fpath, wsRoot );
				const bool isEngine = pe::startsWith( rel, cfg_.engineDomainDir + "/" );
				if ( isEngine ) {
					++report.counts.engineFiles;
				}

				std::string raw;
				if ( !detail::governance::readFileText( fpath, raw ) ) {
					continue;
				}

				if ( fpath.extension() == ".py" ) {
					if ( !isEngine ) {
						continue;
					}
					const std::string pyClean = detail::governance::stripPythonComments( raw );
					const auto lines = detail::governance::splitLinesView( pyClean );
					for ( size_t li = 0u; li < lines.size(); ++li ) {
						const uint32_t lnNo = static_cast<uint32_t>( li + 1u );
						for ( const auto& pfx : effIncPrefixes ) {
							if ( !pfx.empty() && lines[li].find( pfx ) != std::string_view::npos ) {
								++report.counts.engineToExternalIncludes;
								report.boundaryViolations.push_back( GovernanceDiagnostic{
									DiagnosticSeverity::Error,
									"engine-includes-external",
									rel,
									lnNo,
									1u,
									pfx,
									"boundaries",
									"Engine Python file references forbidden external path '" + pfx + "'",
									"Keep Engine Python tooling 100% engine-generic via configurable root parameters.",
								} );
							}
						}
						for ( const auto& sym : symMatcher.findMatches( lines[li] ) ) {
							++report.counts.engineExternalSymbolLeaks;
							report.boundaryViolations.push_back( GovernanceDiagnostic{
								DiagnosticSeverity::Error,
								"engine-external-symbol",
								rel,
								lnNo,
								1u,
								sym,
								"boundaries",
								"Engine Python file references external/project-specific symbol '" + sym + "'",
								"Remove project-specific symbol references from Engine code.",
							} );
						}
					}
					continue;
				}

				const std::string stripped = stripCppComments( raw, false );
				const auto lines = detail::governance::splitLinesView( stripped );
				const bool isAllowlisted = ( allowlist.find( rel ) != allowlist.end() );

				for ( size_t li = 0u; li < lines.size(); ++li ) {
					const uint32_t lnNo = static_cast<uint32_t>( li + 1u );
					const std::string_view line = lines[li];

					std::vector<std::string> includesOnLine;
					bool isDirLine = false;
					if ( line.find( "include" ) != std::string_view::npos ||
						 line.find( "import" ) != std::string_view::npos ) {
						detail::governance::extractIncludesOnLine( line, includesOnLine, isDirLine );
					}

					for ( const auto& inc : includesOnLine ) {
						if ( pe::startsWith( inc, "../" ) || inc.find( "/../" ) != std::string::npos ) {
							++report.counts.relativeParentIncludes;
							report.boundaryViolations.push_back( GovernanceDiagnostic{
								DiagnosticSeverity::Error,
								"no-parent-include",
								rel,
								lnNo,
								1u,
								inc,
								"boundaries",
								"forbidden relative parent include \"" + inc + "\"",
								"Use canonical workspace-rooted include paths (e.g. \"Engine/...\").",
							} );
						}
						if ( isEngine && includeMatchesForbidden( inc ) ) {
							++report.counts.engineToExternalIncludes;
							report.boundaryViolations.push_back( GovernanceDiagnostic{
								DiagnosticSeverity::Error,
								"engine-includes-external",
								rel,
								lnNo,
								1u,
								inc,
								"boundaries",
								"Engine file must not include external/project header \"" + inc + "\"",
								"Keep Engine headers strictly isolated from project/external layers.",
							} );
						}
					}

					if ( isEngine ) {
						if ( !isAllowlisted ) {
							if ( !opts.forbiddenTemplateCalls.empty() &&
								 line.find( '<' ) != std::string_view::npos ) {
								const std::string codeNoStr = detail::governance::blankCppStringsOnLine( line );
								for ( const auto& fn : opts.forbiddenTemplateCalls ) {
									if ( detail::governance::lineHasMemberTemplateCall( codeNoStr, fn ) ) {
										++report.counts.engineToExternalIncludes;
										report.boundaryViolations.push_back( GovernanceDiagnostic{
											DiagnosticSeverity::Error,
											"engine-loads-external-config",
											rel,
											lnNo,
											1u,
											fn,
											"boundaries",
											"Engine file must not call forbidden template API '" + fn + "<...>'",
											"Use Engine-scoped loader APIs instead.",
										} );
									}
								}
							}
							if ( !isDirLine && !effPathLiterals.empty() &&
								 line.find( '"' ) != std::string_view::npos ) {
								std::vector<std::string> lits;
								detail::governance::extractCppStringLiteralsOnLine( line, lits );
								for ( const auto& lit : lits ) {
									if ( literalMatchesForbidden( lit ) ) {
										++report.counts.engineToExternalIncludes;
										report.boundaryViolations.push_back( GovernanceDiagnostic{
											DiagnosticSeverity::Error,
											"engine-external-path-literal",
											rel,
											lnNo,
											1u,
											lit,
											"boundaries",
											"Engine file must not reference external path literal \"" + lit + "\"",
											"Accept configurable paths via Engine config or API arguments.",
										} );
									}
								}
							}
						}
						if ( !symMatcher.empty() ) {
							for ( const auto& sym : symMatcher.findMatches( line ) ) {
								++report.counts.engineExternalSymbolLeaks;
								report.boundaryViolations.push_back( GovernanceDiagnostic{
									DiagnosticSeverity::Error,
									"engine-external-symbol",
									rel,
									lnNo,
									1u,
									sym,
									"boundaries",
									"Engine file references external/project-specific symbol '" + sym + "'",
									"Remove project-specific identifiers from Engine code.",
								} );
							}
						}
					}
				}
			}
			report.counts.boundaryViolations = report.boundaryViolations.size();
		}

		const auto t1 = std::chrono::steady_clock::now();
		report.counts.elapsedMs = std::chrono::duration<double, std::milli>( t1 - t0 ).count();

		std::string js = "{\n  \"ok\": ";
		js.append( report.ok() ? "true" : "false" );
		js.append( ",\n  \"configs_checked\": " );
		pe::appendUint64Json( js, report.counts.configsChecked );
		js.append( ",\n  \"engine_configs\": " );
		pe::appendUint64Json( js, report.counts.engineConfigs );
		js.append( ",\n  \"sibling_domain_configs\": " );
		pe::appendUint64Json( js, report.counts.siblingDomainConfigs );
		js.append( ",\n  \"mirror_violations\": " );
		pe::appendUint64Json( js, report.counts.mirrorViolations );
		js.append( ",\n  \"files_scanned\": " );
		pe::appendUint64Json( js, report.counts.filesScanned );
		js.append( ",\n  \"boundary_violations\": " );
		pe::appendUint64Json( js, report.counts.boundaryViolations );
		js.append( ",\n  \"elapsed_ms\": " );
		pe::appendDoubleJson( js, report.counts.elapsedMs );
		js.append( "\n}\n" );
		report.reportJson = std::move( js );
		return report;
	}

	// ========================================================================
	// 2. JSON Schema Draft 2020-12 Discovery, Verifier & Compiler (`schema_gen.py`)
	// ========================================================================

	[[nodiscard]] std::pair<std::map<std::string, ConfigSchemaBinding>, std::vector<std::filesystem::path>>
	discoverConfigBindings( const std::filesystem::path& wsRootOverride = {} ) const {
		namespace pe = engine::core::presets::detail::presets_engine;
		const std::filesystem::path wsRoot = resolveWorkspaceRoot( wsRootOverride );
		const std::filesystem::path engineRoot = wsRoot / cfg_.engineDomainDir;
		const std::filesystem::path configRoot = engineRoot / cfg_.configSubdir;

		std::map<std::string, ConfigSchemaBinding> bindings;
		std::vector<std::filesystem::path> unmatched;
		std::error_code ec;
		if ( !std::filesystem::is_directory( configRoot, ec ) || ec ) {
			return { bindings, unmatched };
		}

		std::map<std::string, std::filesystem::path> cfgByRel;
		for ( std::filesystem::recursive_directory_iterator it( configRoot, ec );
			  !ec && it != std::filesystem::recursive_directory_iterator(); it.increment( ec ) ) {
			const auto& entry = *it;
			const std::string name = entry.path().filename().generic_string();
			if ( name.empty() || name[0] == '.' || detail::governance::isSkipDirName( name ) ) {
				if ( entry.is_directory( ec ) ) {
					it.disable_recursion_pending();
				}
				continue;
			}
			if ( entry.is_regular_file( ec ) && !ec && pe::endsWith( name, "_config.json" ) ) {
				const std::filesystem::path rel = std::filesystem::relative( entry.path(), configRoot, ec );
				if ( !ec ) {
					cfgByRel.emplace( rel.generic_string(), entry.path() );
				}
			}
		}

		// Parse Core/ConfigBootstrap.hpp trait registrations: StructShortName -> config_rel
		std::unordered_map<std::string, std::string> bootstrapMap;
		{
			std::string bt;
			if ( detail::governance::readFileText( engineRoot / "Core" / "ConfigBootstrap.hpp", bt ) ) {
				const std::string_view macro = "ORRA_REGISTER_CONFIG_SCHEMA_TRAITS";
				size_t pos = 0u;
				while ( ( pos = bt.find( macro, pos ) ) != std::string::npos ) {
					const size_t lp = bt.find( '(', pos + macro.size() );
					const size_t rp = ( lp != std::string::npos )
										  ? detail::governance::findMatchingDelim( bt, lp, '(', ')' )
										  : std::string::npos;
					if ( rp == std::string::npos ) {
						break;
					}
					const auto args =
						detail::governance::splitTopLevelArgs( std::string_view( bt ).substr( lp + 1u, rp - ( lp + 1u ) ) );
					if ( args.size() >= 2u ) {
						std::string stShort = pe::trimAscii( args[0] );
						if ( const size_t col = stShort.rfind( "::" ); col != std::string::npos ) {
							stShort = stShort.substr( col + 2u );
						}
						if ( auto modLit = detail::governance::extractQuotedStringLiteral( args[1] );
							 modLit.has_value() ) {
							bootstrapMap[stShort] = modulePathToConfigRel( *modLit );
						}
					}
					pos = rp + 1u;
				}
			}
		}

		// Collect Engine .hpp and .h headers excluding Config/Presets/Docs
		std::vector<std::filesystem::path> headers;
		for ( std::filesystem::recursive_directory_iterator it( engineRoot, ec );
			  !ec && it != std::filesystem::recursive_directory_iterator(); it.increment( ec ) ) {
			const auto& entry = *it;
			const std::string name = entry.path().filename().generic_string();
			if ( entry.is_directory( ec ) && !ec ) {
				if ( name.empty() || name[0] == '.' || detail::governance::isSkipDirName( name ) ||
					 ( entry.path().parent_path() == engineRoot &&
					   ( name == cfg_.configSubdir || name == cfg_.presetsSubdir || name == cfg_.docsSubdir ) ) ) {
					it.disable_recursion_pending();
				}
				continue;
			}
			if ( !entry.is_regular_file( ec ) || ec ) {
				continue;
			}
			const std::string ext = entry.path().extension().generic_string();
			if ( ext == ".hpp" || ext == ".h" ) {
				headers.push_back( entry.path() );
			}
		}
		std::sort( headers.begin(), headers.end() );

		// Parallel extraction of fromConfig(...) across all Engine headers
		std::vector<std::vector<detail::governance::ExtractedFromConfig>> perHeader( headers.size() );
		const size_t hw = std::max<size_t>( 1u, std::thread::hardware_concurrency() );
		const size_t numWorkers = std::min<size_t>(
			{ static_cast<size_t>( cfg_.parallelWorkerThreads ), hw, std::max<size_t>( 1u, headers.size() ) } );
		auto scanOne = [&]( size_t idx ) {
			std::string raw;
			if ( detail::governance::readFileText( headers[idx], raw ) ) {
				perHeader[idx] = detail::governance::extractFromConfigsInText( raw );
			}
		};
		if ( numWorkers > 1u && headers.size() >= 16u ) {
			std::atomic<size_t> nextIdx{ 0u };
			std::vector<std::thread> workers;
			workers.reserve( numWorkers );
			pe::ThreadJoinGuard guard{ workers };
			for ( size_t w = 0u; w < numWorkers; ++w ) {
				workers.emplace_back( [&]() {
					while ( true ) {
						const size_t i = nextIdx.fetch_add( 1u, std::memory_order_relaxed );
						if ( i >= headers.size() ) {
							break;
						}
						scanOne( i );
					}
				} );
			}
		} else {
			for ( size_t i = 0u; i < headers.size(); ++i ) {
				scanOne( i );
			}
		}

		struct Candidate {
			std::filesystem::path headerPath;
			std::string structName;
			uint32_t lineNo;
			std::map<std::string, SchemaFieldSpec> fields;
			bool hasDynamic;
		};
		std::map<std::string, std::vector<Candidate>> candsByCfg;

		for ( size_t hi = 0u; hi < headers.size(); ++hi ) {
			if ( perHeader[hi].empty() ) {
				continue;
			}
			const std::filesystem::path relH = std::filesystem::relative( headers[hi], engineRoot, ec );
			const std::string directCfgRel = modulePathToConfigRel( relH.generic_string() );
			for ( auto& fc : perHeader[hi] ) {
				std::vector<std::string> matchedRels;
				for ( const auto& lp : fc.loadPaths ) {
					const std::string cRel = modulePathToConfigRel( lp );
					if ( cfgByRel.find( cRel ) != cfgByRel.end() ) {
						matchedRels.push_back( cRel );
					}
				}
				if ( matchedRels.empty() ) {
					if ( auto bit = bootstrapMap.find( fc.structName );
						 bit != bootstrapMap.end() && cfgByRel.find( bit->second ) != cfgByRel.end() ) {
						matchedRels.push_back( bit->second );
					}
				}
				if ( matchedRels.empty() && cfgByRel.find( directCfgRel ) != cfgByRel.end() ) {
					matchedRels.push_back( directCfgRel );
				}
				for ( const auto& cRel : matchedRels ) {
					candsByCfg[cRel].push_back(
						Candidate{ headers[hi], fc.structName, fc.lineNo, fc.fields, fc.hasDynamic } );
				}
			}
		}

		for ( auto& [cRel, cands] : candsByCfg ) {
			const std::string cfgStem = std::filesystem::path( cRel ).stem().generic_string();
			std::string expectedCompact =
				pe::endsWith( cfgStem, "_config" ) ? cfgStem.substr( 0u, cfgStem.size() - 7u ) : cfgStem;
			expectedCompact.erase( std::remove( expectedCompact.begin(), expectedCompact.end(), '_' ),
								   expectedCompact.end() );
			std::sort( cands.begin(), cands.end(), [&]( const Candidate& a, const Candidate& b ) {
				const int aMatch = ( pe::toLowerAscii( a.structName ).find( expectedCompact ) != std::string::npos ) ? 0 : 1;
				const int bMatch = ( pe::toLowerAscii( b.structName ).find( expectedCompact ) != std::string::npos ) ? 0 : 1;
				if ( aMatch != bMatch ) {
					return aMatch < bMatch;
				}
				if ( a.fields.size() != b.fields.size() ) {
					return a.fields.size() > b.fields.size();
				}
				const int aExt = ( a.headerPath.extension() == ".hpp" ) ? 0 : 1;
				const int bExt = ( b.headerPath.extension() == ".hpp" ) ? 0 : 1;
				return aExt < bExt;
			} );
			auto& best = cands.front();
			bindings.emplace( cRel, ConfigSchemaBinding{
										cRel,
										cfgByRel[cRel],
										best.headerPath,
										best.structName.empty() ? cfgStem : best.structName,
										best.lineNo,
										std::move( best.fields ),
										best.hasDynamic,
									} );
		}

		for ( const auto& [rel, path] : cfgByRel ) {
			if ( bindings.find( rel ) == bindings.end() ) {
				unmatched.push_back( path );
			}
		}
		return { std::move( bindings ), std::move( unmatched ) };
	}

	[[nodiscard]] SchemaVerifyReport verifySchemas( const std::filesystem::path& wsRootOverride = {},
													std::string_view configFilter = {} ) const {
		namespace pe = engine::core::presets::detail::presets_engine;
		const auto t0 = std::chrono::steady_clock::now();
		const std::filesystem::path wsRoot = resolveWorkspaceRoot( wsRootOverride );
		const std::filesystem::path displayRoot =
			wsRoot.has_parent_path() ? wsRoot.parent_path() : wsRoot;
		const std::filesystem::path configRoot = wsRoot / cfg_.engineDomainDir / cfg_.configSubdir;

		auto [bindings, unmatched] = discoverConfigBindings( wsRoot );
		SchemaVerifyReport report{};

		const std::string filterNorm = configFilter.empty() ? std::string{} : modulePathToConfigRel( configFilter );
		const std::string filterLow = pe::toLowerAscii( configFilter );

		for ( const auto& [cRel, binding] : bindings ) {
			if ( !filterNorm.empty() && filterNorm != cRel &&
				 pe::toLowerAscii( cRel ).find( filterLow ) == std::string::npos ) {
				continue;
			}
			++report.counts.configsVerified;
			const std::string cfgDisp = pe::relDisplay( binding.configPath, displayRoot );
			const std::string hdrDisp = pe::relDisplay( binding.headerPath, displayRoot );
			auto doc = engine::core::parseConfigFile( binding.configPath );
			if ( !doc || !doc.value().isObject() ) {
				report.diagnostics.push_back( GovernanceDiagnostic{
					DiagnosticSeverity::Error,
					"schema-json-invalid",
					cfgDisp,
					doc ? doc.value().line() : doc.error().line,
					doc ? doc.value().column() : doc.error().column,
					{},
					"config-schema",
					doc ? "config root must be a JSON object" : doc.error().message,
					"Fix JSON syntax so it parses under strict RFC 8259.",
				} );
				continue;
			}
			verifyObjectAgainstFields( doc.value().asObject(), binding.fields, binding.hasDynamicKeys, cfgDisp,
									   hdrDisp, binding.structName, {}, report.diagnostics,
									   report.counts.missingKeys, report.counts.extraKeys,
									   report.counts.rangeOrTypeViolations );
		}

		std::error_code ec;
		for ( const auto& up : unmatched ) {
			const std::filesystem::path relP = std::filesystem::relative( up, configRoot, ec );
			const std::string cRel = ec ? up.filename().generic_string() : relP.generic_string();
			if ( !filterNorm.empty() && filterNorm != cRel &&
				 pe::toLowerAscii( cRel ).find( filterLow ) == std::string::npos ) {
				continue;
			}
			++report.counts.unmatchedConfigs;
			report.diagnostics.push_back( GovernanceDiagnostic{
				DiagnosticSeverity::Warning,
				"schema-unmatched-config",
				pe::relDisplay( up, displayRoot ),
				1u,
				1u,
				cRel,
				"config-schema",
				"Could not locate matching C++ fromConfig(...) reader for '" + cRel + "'",
				"Ensure the subsystem struct implements fromConfig(const ConfigObject&, std::string_view).",
			} );
		}

		for ( const auto& d : report.diagnostics ) {
			if ( d.severity == DiagnosticSeverity::Error ) {
				++report.counts.errors;
			} else if ( d.severity == DiagnosticSeverity::Warning ) {
				++report.counts.warnings;
			}
		}

		const auto t1 = std::chrono::steady_clock::now();
		report.counts.elapsedMs = std::chrono::duration<double, std::milli>( t1 - t0 ).count();

		std::string js = "{\n  \"ok\": ";
		js.append( report.ok() ? "true" : "false" );
		js.append( ",\n  \"configs_verified\": " );
		pe::appendUint64Json( js, report.counts.configsVerified );
		js.append( ",\n  \"unmatched_configs\": " );
		pe::appendUint64Json( js, report.counts.unmatchedConfigs );
		js.append( ",\n  \"missing_keys\": " );
		pe::appendUint64Json( js, report.counts.missingKeys );
		js.append( ",\n  \"extra_keys\": " );
		pe::appendUint64Json( js, report.counts.extraKeys );
		js.append( ",\n  \"range_or_type_violations\": " );
		pe::appendUint64Json( js, report.counts.rangeOrTypeViolations );
		js.append( ",\n  \"errors\": " );
		pe::appendUint64Json( js, report.counts.errors );
		js.append( ",\n  \"elapsed_ms\": " );
		pe::appendDoubleJson( js, report.counts.elapsedMs );
		js.append( "\n}\n" );
		report.reportJson = std::move( js );
		return report;
	}

	[[nodiscard]] SchemaGenerateReport generateSchemas( const std::filesystem::path& outDir,
														const std::filesystem::path& wsRootOverride = {},
														std::string_view configFilter = {},
														bool writeToDisk = true ) const {
		namespace pe = engine::core::presets::detail::presets_engine;
		const auto t0 = std::chrono::steady_clock::now();
		const std::filesystem::path wsRoot = resolveWorkspaceRoot( wsRootOverride );
		const std::filesystem::path displayRoot =
			wsRoot.has_parent_path() ? wsRoot.parent_path() : wsRoot;
		const std::filesystem::path cfgRoot = wsRoot / cfg_.engineDomainDir / cfg_.configSubdir;

		SchemaGenerateReport report{};
		report.outDir = outDir;

		// Safety guard: refuse to write generated `.schema.json` files inside Engine/Config/
		std::error_code ec1;
		std::error_code ec2;
		const std::filesystem::path canonCfg = std::filesystem::weakly_canonical( cfgRoot, ec1 );
		const std::filesystem::path canonOut = std::filesystem::weakly_canonical( outDir, ec2 );
		const std::string cfgStr = ec1 ? cfgRoot.generic_string() : canonCfg.generic_string();
		const std::string outStr = ec2 ? outDir.generic_string() : canonOut.generic_string();
		if ( !cfgStr.empty() && ( outStr == cfgStr || pe::startsWith( outStr, cfgStr + "/" ) ) ) {
			report.diagnostics.push_back( GovernanceDiagnostic{
				DiagnosticSeverity::Error,
				"schema-output-inside-config",
				pe::relDisplay( outDir, displayRoot ),
				0u,
				0u,
				{},
				"config-schema",
				"Refusing to write generated .schema.json files inside Engine/Config/",
				"Emit schemas to an external directory outside Engine/Config/.",
			} );
			return report;
		}

		auto [bindings, unmatched] = discoverConfigBindings( wsRoot );
		const std::string filterNorm = configFilter.empty() ? std::string{} : modulePathToConfigRel( configFilter );
		const std::string filterLow = pe::toLowerAscii( configFilter );

		auto emitOneDoc = [&]( const std::string& cRel, const std::string& title, const std::string& desc,
							   const std::string& bodySchemaJson, size_t propCount, size_t boundedCount ) {
			const std::string schemaStem =
				pe::endsWith( cRel, ".json" ) ? cRel.substr( 0u, cRel.size() - 5u ) : cRel;
			const std::string schemaRel = schemaStem + ".schema.json";
			std::string doc = "{\"$schema\":";
			engine::core::detail::appendJsonEscapedString( doc, kJsonSchemaDraft202012 );
			doc.append( ",\"$id\":" );
			engine::core::detail::appendJsonEscapedString( doc, "orra://Engine/Config/" + schemaRel );
			doc.append( ",\"title\":" );
			engine::core::detail::appendJsonEscapedString( doc, title );
			doc.append( ",\"description\":" );
			engine::core::detail::appendJsonEscapedString( doc, desc );
			if ( bodySchemaJson.size() >= 2u && bodySchemaJson.front() == '{' ) {
				doc.push_back( ',' );
				doc.append( bodySchemaJson.substr( 1u ) );
			} else {
				doc.push_back( '}' );
			}
			doc.push_back( '\n' );

			const std::filesystem::path outPath = outDir / schemaRel;
			if ( writeToDisk ) {
				std::string wErr;
				if ( !pe::atomicWriteTextFile( outPath, doc, wErr ) ) {
					report.diagnostics.push_back( GovernanceDiagnostic{
						DiagnosticSeverity::Error,
						"schema-write-error",
						pe::relDisplay( outPath, displayRoot ),
						0u,
						0u,
						{},
						"config-schema",
						wErr,
						"Verify write permissions on schema output directory.",
					} );
					return;
				}
			}
			report.emitted.push_back( EmittedSchemaEntry{
				"Engine/Config/" + cRel,
				pe::relDisplay( outPath, displayRoot ),
				title,
				propCount,
				boundedCount,
			} );
			report.totalBoundedProperties += boundedCount;
		};

		for ( const auto& [cRel, binding] : bindings ) {
			if ( !filterNorm.empty() && filterNorm != cRel &&
				 pe::toLowerAscii( cRel ).find( filterLow ) == std::string::npos ) {
				continue;
			}
			auto doc = engine::core::parseConfigFile( binding.configPath );
			if ( !doc || !doc.value().isObject() ) {
				report.diagnostics.push_back( GovernanceDiagnostic{
					DiagnosticSeverity::Error,
					"schema-json-invalid",
					pe::relDisplay( binding.configPath, displayRoot ),
					1u,
					1u,
					{},
					"config-schema",
					doc ? "config root must be a JSON object" : doc.error().message,
					"Fix JSON syntax before emitting schema.",
				} );
				continue;
			}
			const ConfigObject& parsed = doc.value().asObject();
			std::string bodyJson;
			appendObjectFieldsSchemaJson( bodyJson, binding.fields, &parsed, true, 0u );

			size_t propCount = binding.fields.size();
			for ( size_t i = 0u; i < parsed.size(); ++i ) {
				if ( binding.fields.find( parsed.memberAt( i ).key ) == binding.fields.end() ) {
					++propCount;
				}
			}
			size_t bounded = 0u;
			for ( const auto& [_, sp] : binding.fields ) {
				(void)_;
				if ( sp.minimum.has_value() || sp.maximum.has_value() ) {
					++bounded;
				}
			}
			const std::string desc = "Auto-generated Draft 2020-12 JSON Schema for Engine/Config/" + cRel +
									 " (source: " + pe::relDisplay( binding.headerPath, displayRoot ) + ":" +
									 std::to_string( binding.fromConfigLine ) + ")";
			emitOneDoc( cRel, binding.structName, desc, bodyJson, propCount, bounded );
			++report.cppBoundSchemas;
		}

		std::error_code ec;
		for ( const auto& up : unmatched ) {
			const std::filesystem::path relP = std::filesystem::relative( up, cfgRoot, ec );
			const std::string cRel = ec ? up.filename().generic_string() : relP.generic_string();
			if ( !filterNorm.empty() && filterNorm != cRel &&
				 pe::toLowerAscii( cRel ).find( filterLow ) == std::string::npos ) {
				continue;
			}
			auto doc = engine::core::parseConfigFile( up );
			if ( !doc || !doc.value().isObject() ) {
				continue;
			}
			std::string infJson;
			appendInferredSchemaJson( infJson, doc.value(), 0u );
			emitOneDoc( cRel, up.stem().generic_string(),
						"Auto-generated Draft 2020-12 JSON Schema inferred from Engine/Config/" + cRel, infJson,
						doc.value().asObject().size(), 0u );
			++report.inferredFallbackSchemas;
		}

		std::sort( report.emitted.begin(), report.emitted.end(),
				   []( const EmittedSchemaEntry& a, const EmittedSchemaEntry& b ) {
					   return a.configPath < b.configPath;
				   } );
		report.schemasEmitted = report.emitted.size();
		report.manifestPath = outDir / "schemas_manifest.json";

		if ( writeToDisk ) {
			std::string man = "{\n  \"schema_version\": 1,\n  \"generated_by\": \"EngineGovernance::generateSchemas\",\n"
							  "  \"json_schema_draft\": ";
			engine::core::detail::appendJsonEscapedString( man, kJsonSchemaDraft202012 );
			man.append( ",\n  \"count\": " );
			pe::appendUint64Json( man, report.emitted.size() );
			man.append( ",\n  \"schemas\": [" );
			for ( size_t i = 0u; i < report.emitted.size(); ++i ) {
				if ( i > 0u ) {
					man.push_back( ',' );
				}
				const auto& e = report.emitted[i];
				man.append( "\n    {\"config\": " );
				engine::core::detail::appendJsonEscapedString( man, e.configPath );
				man.append( ", \"schema\": " );
				engine::core::detail::appendJsonEscapedString( man, e.schemaPath );
				man.append( ", \"struct\": " );
				engine::core::detail::appendJsonEscapedString( man, e.structName );
				man.append( ", \"property_count\": " );
				pe::appendUint64Json( man, e.propertyCount );
				man.append( ", \"bounded_properties\": " );
				pe::appendUint64Json( man, e.boundedProperties );
				man.push_back( '}' );
			}
			man.append( "\n  ]\n}\n" );
			std::string wErr;
			(void)pe::atomicWriteTextFile( report.manifestPath, man, wErr );
		}

		const auto t1 = std::chrono::steady_clock::now();
		report.elapsedMs = std::chrono::duration<double, std::milli>( t1 - t0 ).count();
		return report;
	}

	// ========================================================================
	// 3. Unified Pre-Flight Linter (`linter.py` + docs links/anchors + drift)
	// ========================================================================

	[[nodiscard]] LintReport runLint( const LintOptions& opts = {} ) const {
		namespace pe = engine::core::presets::detail::presets_engine;
		const auto t0 = std::chrono::steady_clock::now();
		const std::filesystem::path wsRoot = resolveWorkspaceRoot( opts.workspaceRoot );
		const std::filesystem::path engineRoot = wsRoot / cfg_.engineDomainDir;
		const std::filesystem::path displayRoot =
			wsRoot.has_parent_path() ? wsRoot.parent_path() : wsRoot;

		LintReport report{};
		std::unordered_set<std::string> enabled;
		if ( opts.enabledRuleNames.empty() ) {
			enabled.insert( std::string( lintRuleName( LintRuleId::OdrSiblingHelper ) ) );
			enabled.insert( std::string( lintRuleName( LintRuleId::MslCpp17Namespace ) ) );
			enabled.insert( std::string( lintRuleName( LintRuleId::ObjcLeakInCppHeader ) ) );
			enabled.insert( std::string( lintRuleName( LintRuleId::BareDetailTestAmbiguity ) ) );
			enabled.insert( std::string( lintRuleName( LintRuleId::MacosSigemptysetMacro ) ) );
			if ( cfg_.checkShaderOsl ) {
				enabled.insert( std::string( lintRuleName( LintRuleId::ShaderOslForbidden ) ) );
			}
			enabled.insert( std::string( lintRuleName( LintRuleId::JsonNonFiniteNumber ) ) );
			if ( opts.includeMermaid && cfg_.checkDocMermaid ) {
				enabled.insert( std::string( lintRuleName( LintRuleId::DocMermaidSyntax ) ) );
			}
			if ( opts.includeDocLinksAndAnchors && cfg_.checkDocRelativeLinks ) {
				enabled.insert( std::string( lintRuleName( LintRuleId::DocBrokenRelativeLink ) ) );
			}
			if ( opts.includeDocLinksAndAnchors && cfg_.checkDocAnchors ) {
				enabled.insert( std::string( lintRuleName( LintRuleId::DocBrokenAnchor ) ) );
			}
			if ( opts.includeConfigDrift && cfg_.checkConfigDrift ) {
				enabled.insert( std::string( lintRuleName( LintRuleId::ConfigSchemaDrift ) ) );
			}
		} else {
			std::unordered_set<std::string> knownRules;
			for ( size_t ri = 0u; ri < kLintRuleCount; ++ri ) {
				knownRules.insert( std::string( lintRuleName( static_cast<LintRuleId>( ri ) ) ) );
			}
			for ( const auto& rn : opts.enabledRuleNames ) {
				if ( knownRules.find( rn ) == knownRules.end() ) {
					report.diagnostics.push_back( GovernanceDiagnostic{
						DiagnosticSeverity::Error,
						"invalid-lint-rule",
						{},
						0u,
						0u,
						rn,
						"linter",
						"Unknown lint rule '" + rn + "'",
						"Pass a valid LintRuleId name.",
					} );
				} else {
					enabled.insert( rn );
				}
			}
		}

		std::vector<std::filesystem::path> scanRoots;
		std::error_code ec;
		if ( !opts.scanPaths.empty() ) {
			for ( const auto& sp : opts.scanPaths ) {
				if ( std::filesystem::exists( sp, ec ) && !ec ) {
					scanRoots.push_back( sp );
				} else if ( std::filesystem::exists( wsRoot / sp, ec ) && !ec ) {
					scanRoots.push_back( wsRoot / sp );
				} else {
					report.diagnostics.push_back( GovernanceDiagnostic{
						DiagnosticSeverity::Error,
						"lint-path-missing",
						sp.generic_string(),
						0u,
						0u,
						{},
						"linter",
						"Lint target path does not exist: '" + sp.generic_string() + "'",
						"Pass an existing file or directory path.",
					} );
				}
			}
		} else {
			if ( std::filesystem::is_directory( engineRoot, ec ) ) {
				scanRoots.push_back( engineRoot );
			}
			if ( std::filesystem::is_directory( wsRoot / cfg_.testsSubdir, ec ) ) {
				scanRoots.push_back( wsRoot / cfg_.testsSubdir );
			}
			if ( std::filesystem::is_regular_file( wsRoot / "ARCHITECTURE.md", ec ) ) {
				scanRoots.push_back( wsRoot / "ARCHITECTURE.md" );
			}
		}

		// Single-pass bucketed walk
		std::vector<std::filesystem::path> allH;
		std::vector<std::filesystem::path> allHpp;
		std::vector<std::filesystem::path> allMetal;
		std::vector<std::filesystem::path> allShaderExtra;
		std::vector<std::filesystem::path> allCppMm;
		std::vector<std::filesystem::path> allInl;
		std::vector<std::filesystem::path> allJson;
		std::vector<std::filesystem::path> allMd;
		std::unordered_set<std::string> seenFiles;

		auto addFile = [&]( const std::filesystem::path& p ) {
			const std::string ext = p.extension().generic_string();
			if ( ext != ".h" && ext != ".hpp" && ext != ".metal" && ext != ".ush" && ext != ".usf" &&
				 ext != ".cpp" && ext != ".mm" && ext != ".inl" && ext != ".json" && ext != ".md" ) {
				return;
			}
			const std::string key = p.lexically_normal().generic_string();
			if ( !seenFiles.insert( key ).second ) {
				return;
			}
			if ( ext == ".h" ) {
				allH.push_back( p );
			} else if ( ext == ".hpp" ) {
				allHpp.push_back( p );
			} else if ( ext == ".metal" ) {
				allMetal.push_back( p );
			} else if ( ext == ".ush" || ext == ".usf" ) {
				allShaderExtra.push_back( p );
			} else if ( ext == ".cpp" || ext == ".mm" ) {
				allCppMm.push_back( p );
			} else if ( ext == ".inl" ) {
				allInl.push_back( p );
			} else if ( ext == ".json" ) {
				allJson.push_back( p );
			} else if ( ext == ".md" ) {
				allMd.push_back( p );
			}
		};

		for ( const auto& sr : scanRoots ) {
			if ( std::filesystem::is_regular_file( sr, ec ) && !ec ) {
				addFile( sr );
				continue;
			}
			for ( std::filesystem::recursive_directory_iterator it( sr, ec );
				  !ec && it != std::filesystem::recursive_directory_iterator(); it.increment( ec ) ) {
				const auto& entry = *it;
				const std::string name = entry.path().filename().generic_string();
				if ( name.empty() || name[0] == '.' || detail::governance::isSkipDirName( name ) ) {
					if ( entry.is_directory( ec ) ) {
						it.disable_recursion_pending();
					}
					continue;
				}
				if ( entry.is_regular_file( ec ) && !ec ) {
					addFile( entry.path() );
				}
			}
		}

		std::sort( allH.begin(), allH.end() );
		std::sort( allHpp.begin(), allHpp.end() );
		std::sort( allMetal.begin(), allMetal.end() );
		std::sort( allShaderExtra.begin(), allShaderExtra.end() );
		std::sort( allCppMm.begin(), allCppMm.end() );
		std::sort( allInl.begin(), allInl.end() );
		std::sort( allJson.begin(), allJson.end() );
		std::sort( allMd.begin(), allMd.end() );

		report.counts.hFiles = allH.size();
		report.counts.hppFiles = allHpp.size();
		report.counts.metalFiles = allMetal.size();
		report.counts.cppMmFiles = allCppMm.size();
		report.counts.jsonFiles = allJson.size();
		report.counts.mdFiles = allMd.size();

		// Parallel bulk preload of all scanned files into per-run cache (each file read once!)
		std::vector<std::filesystem::path> allFiles;
		allFiles.reserve( allH.size() + allHpp.size() + allMetal.size() + allShaderExtra.size() + allCppMm.size() +
						  allInl.size() + allJson.size() + allMd.size() );
		auto appendAll = [&]( const std::vector<std::filesystem::path>& v ) {
			allFiles.insert( allFiles.end(), v.begin(), v.end() );
		};
		appendAll( allH );
		appendAll( allHpp );
		appendAll( allMetal );
		appendAll( allShaderExtra );
		appendAll( allCppMm );
		appendAll( allInl );
		appendAll( allJson );
		appendAll( allMd );

		std::vector<std::string> loadedTexts( allFiles.size() );
		const size_t hw = std::max<size_t>( 1u, std::thread::hardware_concurrency() );
		const size_t numWorkers = std::min<size_t>(
			{ static_cast<size_t>( cfg_.parallelWorkerThreads ), hw, std::max<size_t>( 1u, allFiles.size() ) } );
		if ( numWorkers > 1u && allFiles.size() >= 16u ) {
			std::atomic<size_t> nextIdx{ 0u };
			std::vector<std::thread> workers;
			workers.reserve( numWorkers );
			pe::ThreadJoinGuard guard{ workers };
			for ( size_t w = 0u; w < numWorkers; ++w ) {
				workers.emplace_back( [&]() {
					while ( true ) {
						const size_t i = nextIdx.fetch_add( 1u, std::memory_order_relaxed );
						if ( i >= allFiles.size() ) {
							break;
						}
						(void)detail::governance::readFileText( allFiles[i], loadedTexts[i] );
					}
				} );
			}
		} else {
			for ( size_t i = 0u; i < allFiles.size(); ++i ) {
				(void)detail::governance::readFileText( allFiles[i], loadedTexts[i] );
			}
		}

		std::unordered_map<std::string, std::string> textCache;
		textCache.reserve( allFiles.size() * 2u + 16u );
		for ( size_t i = 0u; i < allFiles.size(); ++i ) {
			textCache.emplace( allFiles[i].generic_string(), std::move( loadedTexts[i] ) );
		}

		auto ruleOn = [&]( LintRuleId id ) -> bool {
			return enabled.find( std::string( lintRuleName( id ) ) ) != enabled.end();
		};

		if ( ruleOn( LintRuleId::OdrSiblingHelper ) ) {
			checkOdrSiblingHelpers( allH, displayRoot, textCache, report.diagnostics );
		}
		if ( ruleOn( LintRuleId::MslCpp17Namespace ) ) {
			std::vector<std::filesystem::path> searchBases = { wsRoot, engineRoot };
			for ( const auto& sr : scanRoots ) {
				searchBases.push_back( std::filesystem::is_directory( sr, ec ) ? sr : sr.parent_path() );
			}
			checkMslCpp17Namespaces( allH, allMetal, searchBases, displayRoot, textCache, report.diagnostics );
		}
		if ( ruleOn( LintRuleId::ObjcLeakInCppHeader ) ) {
			checkObjcLeaksInHpp( allHpp, displayRoot, textCache, report.diagnostics );
		}
		if ( ruleOn( LintRuleId::BareDetailTestAmbiguity ) ) {
			std::vector<std::filesystem::path> headerPool;
			headerPool.reserve( allH.size() + allHpp.size() );
			headerPool.insert( headerPool.end(), allH.begin(), allH.end() );
			headerPool.insert( headerPool.end(), allHpp.begin(), allHpp.end() );
			checkBareDetailTestAmbiguity( allCppMm, headerPool, displayRoot, textCache, report.diagnostics );
		}
		if ( ruleOn( LintRuleId::MacosSigemptysetMacro ) ) {
			std::vector<std::filesystem::path> allCode;
			allCode.reserve( allH.size() + allHpp.size() + allCppMm.size() + allInl.size() );
			allCode.insert( allCode.end(), allH.begin(), allH.end() );
			allCode.insert( allCode.end(), allHpp.begin(), allHpp.end() );
			allCode.insert( allCode.end(), allCppMm.begin(), allCppMm.end() );
			allCode.insert( allCode.end(), allInl.begin(), allInl.end() );
			checkMacosSigMacros( allCode, displayRoot, textCache, report.diagnostics );
		}
		if ( ruleOn( LintRuleId::ShaderOslForbidden ) ) {
			std::vector<std::filesystem::path> allShaders = allMetal;
			allShaders.insert( allShaders.end(), allShaderExtra.begin(), allShaderExtra.end() );
			checkShaderOslForbidden( allShaders, allJson, displayRoot, textCache, report.diagnostics );
		}
		if ( ruleOn( LintRuleId::JsonNonFiniteNumber ) ) {
			checkJsonNonFinite( allJson, displayRoot, textCache, report.diagnostics );
		}
		if ( ruleOn( LintRuleId::DocMermaidSyntax ) || ruleOn( LintRuleId::DocBrokenRelativeLink ) ||
			 ruleOn( LintRuleId::DocBrokenAnchor ) ) {
			checkDocsMermaidAndLinks( allMd, displayRoot, ruleOn( LintRuleId::DocMermaidSyntax ),
									  ruleOn( LintRuleId::DocBrokenRelativeLink ),
									  ruleOn( LintRuleId::DocBrokenAnchor ), textCache, report );
		}
		if ( ruleOn( LintRuleId::ConfigSchemaDrift ) ) {
			const auto sv = verifySchemas( wsRoot );
			for ( const auto& d : sv.diagnostics ) {
				if ( d.severity == DiagnosticSeverity::Error ) {
					GovernanceDiagnostic copy = d;
					copy.rule = std::string( lintRuleName( LintRuleId::ConfigSchemaDrift ) );
					report.diagnostics.push_back( std::move( copy ) );
				}
			}
		}
		if ( opts.includeBoundaries ) {
			MirrorBoundaryOptions mbOpts{};
			mbOpts.workspaceRoot = wsRoot;
			mbOpts.includeTests = true;
			const auto mb = auditMirrorAndBoundaries( mbOpts );
			for ( const auto& v : mb.mirrorViolations ) {
				GovernanceDiagnostic copy = v;
				copy.rule = "boundary/" + v.rule;
				report.diagnostics.push_back( std::move( copy ) );
			}
			for ( const auto& v : mb.boundaryViolations ) {
				GovernanceDiagnostic copy = v;
				copy.rule = "boundary/" + v.rule;
				report.diagnostics.push_back( std::move( copy ) );
			}
		}

		std::sort( report.diagnostics.begin(), report.diagnostics.end(),
				   []( const GovernanceDiagnostic& a, const GovernanceDiagnostic& b ) {
					   return std::tie( a.file, a.line, a.col, a.rule, a.symbol ) <
							  std::tie( b.file, b.line, b.col, b.rule, b.symbol );
				   } );
		if ( report.diagnostics.size() > cfg_.maxDiagnosticsPerRun ) {
			report.diagnostics.resize( cfg_.maxDiagnosticsPerRun );
		}

		for ( const auto& d : report.diagnostics ) {
			++report.byRule[d.rule];
			if ( d.severity == DiagnosticSeverity::Error ) {
				++report.counts.errors;
			} else if ( d.severity == DiagnosticSeverity::Warning ) {
				++report.counts.warnings;
			}
		}

		const auto t1 = std::chrono::steady_clock::now();
		report.counts.elapsedMs = std::chrono::duration<double, std::milli>( t1 - t0 ).count();

		std::string js = "{\n  \"ok\": ";
		js.append( report.ok() ? "true" : "false" );
		js.append( ",\n  \"elapsed_ms\": " );
		pe::appendDoubleJson( js, report.counts.elapsedMs );
		js.append( ",\n  \"errors\": " );
		pe::appendUint64Json( js, report.counts.errors );
		js.append( ",\n  \"warnings\": " );
		pe::appendUint64Json( js, report.counts.warnings );
		js.append( ",\n  \"doc_links_checked\": " );
		pe::appendUint64Json( js, report.counts.docLinksChecked );
		js.append( ",\n  \"mermaid_blocks\": " );
		pe::appendUint64Json( js, report.counts.mermaidBlocks );
		js.append( "\n}\n" );
		report.reportJson = std::move( js );
		return report;
	}

	// ========================================================================
	// 4. Machine-Readable Engine Capability Index Builder (`index_gen.py`, < 250 KiB)
	// ========================================================================

	[[nodiscard]] EngineIndexReport generateEngineIndex( const std::filesystem::path& wsRootOverride = {},
														 const std::filesystem::path& outputPath = {} ) const {
		namespace pe = engine::core::presets::detail::presets_engine;
		const auto t0 = std::chrono::steady_clock::now();
		const std::filesystem::path wsRoot = resolveWorkspaceRoot( wsRootOverride );
		const std::filesystem::path engineRoot = wsRoot / cfg_.engineDomainDir;
		const std::filesystem::path configRoot = engineRoot / cfg_.configSubdir;
		const std::filesystem::path testsDir = wsRoot / cfg_.testsSubdir;
		const std::filesystem::path displayRoot =
			wsRoot.has_parent_path() ? wsRoot.parent_path() : wsRoot;

		EngineIndexReport report{};
		const auto mkInfo = detail::governance::parseMakefileInfo( wsRoot / "Makefile" );

		// Scan tests directory for `#include "Engine/..."`
		std::map<std::string, std::set<std::string>> headerToTests;
		std::map<std::string, std::string> testRelMap;
		std::set<std::string> allTestNames;
		std::error_code ec;
		if ( std::filesystem::is_directory( testsDir, ec ) && !ec ) {
			std::vector<std::filesystem::path> tfiles;
			for ( std::filesystem::directory_iterator it( testsDir, ec );
				  !ec && it != std::filesystem::directory_iterator(); it.increment( ec ) ) {
				if ( !it->is_regular_file( ec ) || ec ) {
					continue;
				}
				const std::string ext = it->path().extension().generic_string();
				if ( ext != ".mm" && ext != ".cpp" ) {
					continue;
				}
				const std::string st = it->path().stem().generic_string();
				if ( pe::endsWith( st, "Test" ) || pe::endsWith( st, "Bench" ) || pe::endsWith( st, "Audit" ) ) {
					tfiles.push_back( it->path() );
				}
			}
			std::sort( tfiles.begin(), tfiles.end() );
			for ( const auto& tf : tfiles ) {
				const std::string st = tf.stem().generic_string();
				testRelMap[st] = tf.filename().generic_string();
				allTestNames.insert( st );
				std::string raw;
				if ( !detail::governance::readFileText( tf, raw ) ) {
					continue;
				}
				const std::string stripped = stripCppComments( raw, false );
				for ( const std::string_view ln : detail::governance::splitLinesView( stripped ) ) {
					if ( ln.find( "include" ) == std::string_view::npos ) {
						continue;
					}
					std::vector<std::string> incs;
					bool isDir = false;
					detail::governance::extractIncludesOnLine( ln, incs, isDir );
					for ( const auto& inc : incs ) {
						if ( pe::startsWith( inc, cfg_.engineDomainDir + "/" ) ) {
							std::string sub = inc.substr( cfg_.engineDomainDir.size() + 1u );
							if ( pe::endsWith( sub, ".hpp" ) ) {
								sub.erase( sub.size() - 4u );
								headerToTests[sub].insert( st );
							} else if ( pe::endsWith( sub, ".h" ) ) {
								sub.erase( sub.size() - 2u );
								headerToTests[sub].insert( st );
							}
						}
					}
				}
			}
		}

		// Walk Engine directory
		std::vector<std::filesystem::path> hppFiles;
		std::set<std::string> hFiles;
		std::set<std::string> metalFiles;
		std::set<std::string> configFiles;
		uint64_t docCount = 0u;

		for ( std::filesystem::recursive_directory_iterator it( engineRoot, ec );
			  !ec && it != std::filesystem::recursive_directory_iterator(); it.increment( ec ) ) {
			const auto& entry = *it;
			const std::string name = entry.path().filename().generic_string();
			if ( entry.is_directory( ec ) && !ec ) {
				if ( name.empty() || name[0] == '.' || detail::governance::isSkipDirName( name ) ) {
					it.disable_recursion_pending();
				}
				continue;
			}
			if ( !entry.is_regular_file( ec ) || ec ) {
				continue;
			}
			const std::filesystem::path relP = std::filesystem::relative( entry.path(), engineRoot, ec );
			if ( ec || relP.empty() ) {
				continue;
			}
			const std::string relStr = relP.generic_string();
			const std::string top = relP.begin()->generic_string();
			if ( top == cfg_.configSubdir ) {
				if ( pe::endsWith( name, "_config.json" ) ) {
					const std::filesystem::path cfgRel = std::filesystem::relative( entry.path(), configRoot, ec );
					if ( !ec ) {
						configFiles.insert( cfgRel.generic_string() );
					}
				}
				continue;
			}
			if ( top == cfg_.presetsSubdir ) {
				continue;
			}
			if ( top == cfg_.docsSubdir ) {
				if ( entry.path().extension() == ".md" ) {
					++docCount;
				}
				continue;
			}
			const std::string ext = entry.path().extension().generic_string();
			if ( ext == ".hpp" ) {
				hppFiles.push_back( entry.path() );
			} else if ( ext == ".h" ) {
				hFiles.insert( relStr );
			} else if ( ext == ".metal" ) {
				metalFiles.insert( relStr );
			}
		}
		std::sort( hppFiles.begin(), hppFiles.end() );

		static const std::unordered_set<std::string_view> kUbiquitousCore = {
			"Core/Config",		  "Core/ConfigBootstrap", "Core/Units",			   "Core/Effect",
			"Core/FlatHashMap",	  "Core/Entity",		  "Core/EventBus",		   "Core/Jobs",
			"Core/Memory",		  "Core/SystemScheduler", "Core/AllCoreRuntime",   "API/CoreAndStreamingStudio",
		};

		const std::string wsPrefix = wsRoot.filename().empty()
										 ? ( cfg_.engineDomainDir + "/" )
										 : ( wsRoot.filename().generic_string() + "/" + cfg_.engineDomainDir + "/" );

		std::set<std::string> engineTestsRef;
		report.subsystems.reserve( hppFiles.size() );

		for ( const auto& hp : hppFiles ) {
			const std::filesystem::path relP = std::filesystem::relative( hp, engineRoot, ec );
			const std::string relHpp = relP.generic_string();
			const std::string modId = relHpp.substr( 0u, relHpp.size() - 4u );
			const size_t slashPos = relHpp.find( '/' );
			const std::string domain = ( slashPos == std::string::npos ) ? std::string{} : relHpp.substr( 0u, slashPos );
			const std::string stem = hp.stem().generic_string();

			std::string raw;
			(void)detail::governance::readFileText( hp, raw );
			auto namespaces = detail::governance::extractPrimaryNamespaces( raw );
			std::vector<std::string> hooks;
			if ( modId != "Core/ConfigBootstrap" ) {
				if ( detail::governance::hasWholeWord( raw, "PhysicalFieldBus" ) ) {
					hooks.push_back( "PhysicalFieldBus" );
				}
				if ( detail::governance::hasWholeWord( raw, "EngineFrameRenderer" ) ||
					 detail::governance::hasWholeWord( raw, "EngineRenderStage" ) ) {
					hooks.push_back( "EngineFrameRenderer" );
				}
			}

			const std::string hRel = modId + ".h";
			const std::string mRel = modId + ".metal";
			const std::string cfgRel = modulePathToConfigRel( modId );

			std::set<std::string> matchedSet;
			if ( auto it = headerToTests.find( modId ); it != headerToTests.end() ) {
				matchedSet.insert( it->second.begin(), it->second.end() );
			}
			if ( const std::string exactCand = stem + "Test"; allTestNames.find( exactCand ) != allTestNames.end() ) {
				matchedSet.insert( exactCand );
			}
			if ( kUbiquitousCore.find( modId ) != kUbiquitousCore.end() && matchedSet.size() > 8u ) {
				const std::string stemLow = pe::toLowerAscii( stem );
				std::set<std::string> focused;
				for ( const auto& t : matchedSet ) {
					const std::string tl = pe::toLowerAscii( t );
					if ( tl.find( stemLow ) != std::string::npos ||
						 ( stem == "Config" &&
						   ( t.find( "Config" ) != std::string::npos || t.find( "RegistryLayers" ) != std::string::npos ) ) ||
						 ( stem == "EventBus" && t.find( "Event" ) != std::string::npos ) ||
						 ( stem == "SystemScheduler" && t.find( "Scheduler" ) != std::string::npos ) ||
						 ( stem == "Memory" && t.find( "Memory" ) != std::string::npos ) ||
						 ( stem == "Jobs" && ( t.find( "Concurrency" ) != std::string::npos ||
											   t.find( "AllCore" ) != std::string::npos ||
											   t.find( "CoreArchitecture" ) != std::string::npos ) ) ||
						 ( stem == "CoreAndStreamingStudio" && t.find( "Studio" ) != std::string::npos ) ||
						 t == "CoreArchitectureTest" || t == "EngineApiErgonomicsTest" ||
						 t == "FullEngineStudioApiTest" ) {
						focused.insert( t );
					}
				}
				if ( !focused.empty() ) {
					matchedSet = std::move( focused );
				}
			}
			engineTestsRef.insert( matchedSet.begin(), matchedSet.end() );

			std::set<std::string> fws;
			for ( const auto& t : matchedSet ) {
				if ( auto fit = mkInfo.targetFrameworks.find( t ); fit != mkInfo.targetFrameworks.end() ) {
					fws.insert( fit->second.begin(), fit->second.end() );
				}
			}
			const bool hasMetal = ( metalFiles.find( mRel ) != metalFiles.end() );
			if ( hasMetal ) {
				fws.insert( "Metal" );
				fws.insert( "Foundation" );
			}

			std::vector<std::string> testFileNames;
			for ( const auto& t : matchedSet ) {
				if ( auto tit = testRelMap.find( t ); tit != testRelMap.end() ) {
					testFileNames.push_back( tit->second );
				}
			}

			IndexedSubsystemEntry sub{};
			sub.id = modId;
			sub.domain = domain;
			sub.hpp = wsPrefix + relHpp;
			if ( hFiles.find( hRel ) != hFiles.end() ) {
				sub.h = wsPrefix + hRel;
			}
			if ( hasMetal ) {
				sub.metal = wsPrefix + mRel;
			}
			if ( configFiles.find( cfgRel ) != configFiles.end() ) {
				sub.config = wsPrefix + cfg_.configSubdir + "/" + cfgRel;
			}
			sub.namespaces = namespaces;
			sub.hooks = hooks;
			sub.tests = testFileNames;
			sub.frameworks.assign( fws.begin(), fws.end() );
			report.subsystems.push_back( sub );

			if ( domain == "API" ) {
				const std::string stripped = stripCppComments( raw, false );
				std::set<std::string> incSubs;
				for ( const std::string_view ln : detail::governance::splitLinesView( stripped ) ) {
					if ( ln.find( "include" ) == std::string_view::npos ) {
						continue;
					}
					std::vector<std::string> incs;
					bool isDir = false;
					detail::governance::extractIncludesOnLine( ln, incs, isDir );
					for ( const auto& inc : incs ) {
						if ( pe::startsWith( inc, cfg_.engineDomainDir + "/" ) &&
							 !pe::startsWith( inc, cfg_.engineDomainDir + "/Core/Config" ) &&
							 !pe::startsWith( inc, cfg_.engineDomainDir + "/Core/Units" ) ) {
							incSubs.insert( inc.substr( cfg_.engineDomainDir.size() + 1u ) );
						}
					}
				}
				report.studios.push_back( IndexedStudioEntry{
					stem,
					sub.hpp,
					sub.config,
					std::move( namespaces ),
					std::move( hooks ),
					std::vector<std::string>( incSubs.begin(), incSubs.end() ),
					std::move( testFileNames ),
				} );
			}
		}

		// Preset summary via PresetCatalogEngine
		engine::core::presets::PresetCatalogEngine presetEng( wsRoot );
		engine::core::presets::PresetCatalogStats presetStats{};
		if ( std::filesystem::is_directory( engineRoot / cfg_.presetsSubdir, ec ) ) {
			if ( auto disc = presetEng.discover(); disc ) {
				presetStats = presetEng.stats();
			}
		}

		std::set<std::string> totalSuiteNames = engineTestsRef;
		totalSuiteNames.insert( mkInfo.engineCppTests.begin(), mkInfo.engineCppTests.end() );
		totalSuiteNames.insert( mkInfo.engineMmTests.begin(), mkInfo.engineMmTests.end() );
		totalSuiteNames.insert( mkInfo.engineLegacySuites.begin(), mkInfo.engineLegacySuites.end() );

		report.summary.studioCount = report.studios.size();
		report.summary.engineHppCount = hppFiles.size();
		report.summary.engineHCount = hFiles.size();
		report.summary.engineMetalCount = metalFiles.size();
		report.summary.engineConfigCount = configFiles.size();
		report.summary.testSuiteCount = totalSuiteNames.size();
		report.summary.presetCount = presetStats.counts.totalPresets;
		report.summary.docCount = docCount;

		auto renderIndexJson = [&]( bool compact ) -> std::string {
			const std::string_view nl = compact ? "" : "\n";
			const std::string_view ind1 = compact ? "" : "  ";
			const std::string_view ind2 = compact ? "" : "    ";
			const std::string_view ind3 = compact ? "" : "      ";
			const std::string_view sep = compact ? ":" : ": ";

			auto appendStrVec = [&]( std::string& out, const std::vector<std::string>& vec ) {
				out.push_back( '[' );
				for ( size_t i = 0u; i < vec.size(); ++i ) {
					if ( i > 0u ) {
						out.push_back( ',' );
					}
					engine::core::detail::appendJsonEscapedString( out, vec[i] );
				}
				out.push_back( ']' );
			};
			auto appendOptStr = [&]( std::string& out, const std::optional<std::string>& opt ) {
				if ( opt.has_value() ) {
					engine::core::detail::appendJsonEscapedString( out, *opt );
				} else {
					out.append( "null" );
				}
			};
			auto appendCountMap = [&]( std::string& out, const std::map<std::string, size_t>& m ) {
				out.push_back( '{' );
				size_t idx = 0u;
				for ( const auto& [k, v] : m ) {
					if ( idx++ > 0u ) {
						out.push_back( ',' );
					}
					engine::core::detail::appendJsonEscapedString( out, k );
					out.push_back( ':' );
					pe::appendUint64Json( out, v );
				}
				out.push_back( '}' );
			};

			std::string js;
			js.reserve( 196608u );
			js.append( "{" ).append( nl );
			js.append( ind1 ).append( "\"schema_version\"" ).append( sep ).append( "1," ).append( nl );
			js.append( ind1 ).append( "\"generated_by\"" ).append( sep ).append( "\"EngineGovernance::generateEngineIndex\"," ).append( nl );
			js.append( ind1 ).append( "\"summary\"" ).append( sep ).append( "{" ).append( nl );
			js.append( ind2 ).append( "\"studio_count\"" ).append( sep );
			pe::appendUint64Json( js, report.summary.studioCount );
			js.append( "," ).append( nl ).append( ind2 ).append( "\"engine_hpp_count\"" ).append( sep );
			pe::appendUint64Json( js, report.summary.engineHppCount );
			js.append( "," ).append( nl ).append( ind2 ).append( "\"engine_h_count\"" ).append( sep );
			pe::appendUint64Json( js, report.summary.engineHCount );
			js.append( "," ).append( nl ).append( ind2 ).append( "\"engine_metal_count\"" ).append( sep );
			pe::appendUint64Json( js, report.summary.engineMetalCount );
			js.append( "," ).append( nl ).append( ind2 ).append( "\"engine_config_count\"" ).append( sep );
			pe::appendUint64Json( js, report.summary.engineConfigCount );
			js.append( "," ).append( nl ).append( ind2 ).append( "\"test_suite_count\"" ).append( sep );
			pe::appendUint64Json( js, report.summary.testSuiteCount );
			js.append( "," ).append( nl ).append( ind2 ).append( "\"preset_count\"" ).append( sep );
			pe::appendUint64Json( js, report.summary.presetCount );
			js.append( "," ).append( nl ).append( ind2 ).append( "\"doc_count\"" ).append( sep );
			pe::appendUint64Json( js, report.summary.docCount );
			js.append( nl ).append( ind1 ).append( "}," ).append( nl );

			js.append( ind1 ).append( "\"studios\"" ).append( sep ).append( "[" ).append( nl );
			for ( size_t i = 0u; i < report.studios.size(); ++i ) {
				const auto& s = report.studios[i];
				js.append( ind2 ).append( "{\"name\"" ).append( sep );
				engine::core::detail::appendJsonEscapedString( js, s.name );
				js.append( ",\"header\"" ).append( sep );
				engine::core::detail::appendJsonEscapedString( js, s.header );
				js.append( ",\"config\"" ).append( sep );
				appendOptStr( js, s.config );
				js.append( ",\"namespaces\"" ).append( sep );
				appendStrVec( js, s.namespaces );
				js.append( ",\"hooks\"" ).append( sep );
				appendStrVec( js, s.hooks );
				js.append( ",\"included_subsystems\"" ).append( sep );
				appendStrVec( js, s.includedSubsystems );
				js.append( ",\"tests\"" ).append( sep );
				appendStrVec( js, s.tests );
				js.append( "}" );
				if ( i + 1u < report.studios.size() ) {
					js.push_back( ',' );
				}
				js.append( nl );
			}
			js.append( ind1 ).append( "]," ).append( nl );

			js.append( ind1 ).append( "\"subsystems\"" ).append( sep ).append( "[" ).append( nl );
			for ( size_t i = 0u; i < report.subsystems.size(); ++i ) {
				const auto& s = report.subsystems[i];
				js.append( ind2 ).append( "{\"id\"" ).append( sep );
				engine::core::detail::appendJsonEscapedString( js, s.id );
				js.append( ",\"domain\"" ).append( sep );
				engine::core::detail::appendJsonEscapedString( js, s.domain );
				js.append( ",\"hpp\"" ).append( sep );
				engine::core::detail::appendJsonEscapedString( js, s.hpp );
				js.append( ",\"h\"" ).append( sep );
				appendOptStr( js, s.h );
				js.append( ",\"metal\"" ).append( sep );
				appendOptStr( js, s.metal );
				js.append( ",\"config\"" ).append( sep );
				appendOptStr( js, s.config );
				js.append( ",\"namespaces\"" ).append( sep );
				appendStrVec( js, s.namespaces );
				js.append( ",\"hooks\"" ).append( sep );
				appendStrVec( js, s.hooks );
				js.append( ",\"tests\"" ).append( sep );
				appendStrVec( js, s.tests );
				js.append( ",\"frameworks\"" ).append( sep );
				appendStrVec( js, s.frameworks );
				js.append( "}" );
				if ( i + 1u < report.subsystems.size() ) {
					js.push_back( ',' );
				}
				js.append( nl );
			}
			js.append( ind1 ).append( "]," ).append( nl );

			js.append( ind1 ).append( "\"presets\"" ).append( sep ).append( "{" ).append( nl );
			js.append( ind2 ).append( "\"count\"" ).append( sep );
			pe::appendUint64Json( js, presetStats.counts.totalPresets );
			js.append( "," ).append( nl ).append( ind2 ).append( "\"directory_count\"" ).append( sep );
			pe::appendUint64Json( js, presetStats.counts.directoryPresets );
			js.append( "," ).append( nl ).append( ind2 ).append( "\"catalog_count\"" ).append( sep );
			pe::appendUint64Json( js, presetStats.counts.catalogPresets );
			js.append( "," ).append( nl ).append( ind2 ).append( "\"categories\"" ).append( sep );
			appendCountMap( js, presetStats.byCategory );
			js.append( "," ).append( nl ).append( ind2 ).append( "\"domains\"" ).append( sep );
			appendCountMap( js, presetStats.byDomain );
			js.append( "," ).append( nl ).append( ind2 ).append( "\"tag_count\"" ).append( sep );
			pe::appendUint64Json( js, presetStats.topTags.size() );
			js.append( "," ).append( nl ).append( ind2 ).append( "\"top_tags\"" ).append( sep );
			std::vector<std::string> topTags;
			const size_t maxTags = std::min<size_t>( presetStats.topTags.size(), cfg_.maxIndexTopTags );
			topTags.reserve( maxTags );
			for ( size_t ti = 0u; ti < maxTags; ++ti ) {
				topTags.push_back( presetStats.topTags[ti].first );
			}
			appendStrVec( js, topTags );
			js.append( nl ).append( ind1 ).append( "}" ).append( nl );
			js.append( "}\n" );
			(void)ind3;
			return js;
		};

		std::string rendered = renderIndexJson( false );
		if ( rendered.size() >= cfg_.indexSizeLimitBytes ) {
			rendered = renderIndexJson( true );
		}
		report.summary.outputBytes = rendered.size();
		report.summary.within250KiBBudget = ( rendered.size() < cfg_.indexSizeLimitBytes ) ? 1u : 0u;
		if ( report.summary.within250KiBBudget == 0u ) {
			report.diagnostics.push_back( GovernanceDiagnostic{
				DiagnosticSeverity::Warning,
				"index-size-budget",
				outputPath.empty() ? "engine_index.json" : pe::relDisplay( outputPath, displayRoot ),
				1u,
				1u,
				"engine_index.json",
				"index",
				"engine_index.json size (" + std::to_string( rendered.size() ) + " bytes) exceeds budget (" +
					std::to_string( cfg_.indexSizeLimitBytes ) + " bytes)",
				"Prune verbose fields or tighten tag summaries.",
			} );
		}

		if ( !outputPath.empty() ) {
			std::string wErr;
			if ( pe::atomicWriteTextFile( outputPath, rendered, wErr ) ) {
				report.outputPath = outputPath;
				report.wroteFile = true;
			} else {
				report.diagnostics.push_back( GovernanceDiagnostic{
					DiagnosticSeverity::Error,
					"index-write-error",
					pe::relDisplay( outputPath, displayRoot ),
					0u,
					0u,
					{},
					"index",
					wErr,
					"Verify write permissions for index output path.",
				} );
			}
		}

		report.indexJson = std::move( rendered );
		const auto t1 = std::chrono::steady_clock::now();
		report.summary.elapsedMs = std::chrono::duration<double, std::milli>( t1 - t0 ).count();
		return report;
	}

	// ========================================================================
	// 5. Semantic Explainer (`explain.py` parity)
	// ========================================================================

	[[nodiscard]] ExplainReport explainQuery( std::string_view queryRaw,
											  const std::filesystem::path& wsRootOverride = {} ) const {
		namespace pe = engine::core::presets::detail::presets_engine;
		const std::filesystem::path wsRoot = resolveWorkspaceRoot( wsRootOverride );
		const std::filesystem::path engineRoot = wsRoot / cfg_.engineDomainDir;
		const std::filesystem::path configRoot = engineRoot / cfg_.configSubdir;
		const std::filesystem::path displayRoot =
			wsRoot.has_parent_path() ? wsRoot.parent_path() : wsRoot;
		const std::string q = pe::trimAscii( queryRaw );

		auto tryExplainError = [&]() -> std::optional<ExplainReport> {
			std::string enumFilter;
			std::string codeName = q;
			if ( const size_t col = q.rfind( "::" ); col != std::string::npos ) {
				codeName = q.substr( col + 2u );
				const std::string left = q.substr( 0u, col );
				const size_t prevCol = left.rfind( "::" );
				enumFilter = ( prevCol == std::string::npos ) ? left : left.substr( prevCol + 2u );
			}
			const std::string efLow = pe::toLowerAscii( enumFilter );
			const std::string cnLow = pe::toLowerAscii( codeName );

			std::vector<ExplainedErrorMatch> matches;
			std::error_code ec;
			for ( std::filesystem::recursive_directory_iterator it( engineRoot, ec );
				  !ec && it != std::filesystem::recursive_directory_iterator(); it.increment( ec ) ) {
				const auto& entry = *it;
				const std::string name = entry.path().filename().generic_string();
				if ( name.empty() || name[0] == '.' || detail::governance::isSkipDirName( name ) ) {
					if ( entry.is_directory( ec ) ) {
						it.disable_recursion_pending();
					}
					continue;
				}
				if ( !entry.is_regular_file( ec ) || ec || entry.path().extension() != ".hpp" ) {
					continue;
				}
				std::string raw;
				if ( !detail::governance::readFileText( entry.path(), raw ) ) {
					continue;
				}
				if ( raw.find( "Error" ) == std::string::npos || raw.find( "enum class" ) == std::string::npos ) {
					continue;
				}
				const std::string stripped = stripCppComments( raw, false );
				size_t pos = 0u;
				while ( ( pos = stripped.find( "enum class", pos ) ) != std::string::npos ) {
					size_t p = pos + 10u;
					while ( p < stripped.size() && std::isspace( static_cast<unsigned char>( stripped[p] ) ) != 0 ) {
						++p;
					}
					const size_t ns = p;
					while ( p < stripped.size() && detail::governance::isIdentChar( stripped[p] ) ) {
						++p;
					}
					const std::string enumName = stripped.substr( ns, p - ns );
					if ( enumName.find( "Error" ) == std::string::npos ) {
						pos = p;
						continue;
					}
					const size_t lb = stripped.find( '{', p );
					const size_t semi = stripped.find( ';', p );
					if ( lb == std::string::npos || ( semi != std::string::npos && semi < lb ) ) {
						pos = p;
						continue;
					}
					const size_t rb = stripped.find( '}', lb + 1u );
					if ( rb == std::string::npos ) {
						break;
					}
					const uint32_t lineNo =
						1u + detail::governance::countNewlines( std::string_view( stripped ).substr( 0u, pos ) );
					const std::string fileRel = pe::relDisplay( entry.path(), displayRoot );

					std::vector<std::string> members;
					const std::string_view body =
						std::string_view( stripped ).substr( lb + 1u, rb - ( lb + 1u ) );
					size_t ms = 0u;
					while ( ms <= body.size() ) {
						const size_t comma = body.find( ',', ms );
						const std::string_view seg =
							( comma == std::string_view::npos ) ? body.substr( ms ) : body.substr( ms, comma - ms );
						const size_t eq = seg.find( '=' );
						const std::string tok =
							pe::trimAscii( eq == std::string_view::npos ? seg : seg.substr( 0u, eq ) );
						if ( !tok.empty() && detail::governance::isIdentStart( tok[0] ) ) {
							bool okId = true;
							for ( const char c : tok ) {
								if ( !detail::governance::isIdentChar( c ) ) {
									okId = false;
									break;
								}
							}
							if ( okId ) {
								members.push_back( tok );
							}
						}
						if ( comma == std::string_view::npos ) {
							break;
						}
						ms = comma + 1u;
					}

					if ( efLow.empty() || pe::toLowerAscii( enumName ) == efLow ) {
						if ( efLow.empty() && pe::toLowerAscii( enumName ) == cnLow ) {
							matches.push_back( ExplainedErrorMatch{
								enumName,
								"*",
								enumName,
								fileRel,
								lineNo,
								"Engine error taxonomy enum `" + enumName + "` with " +
									std::to_string( members.size() ) + " error codes.",
								"Run explainQuery(\"<EnumName>::<Code>\") for specific error code guidance.",
								members,
							} );
						} else {
							for ( const auto& mem : members ) {
								if ( pe::toLowerAscii( mem ) == cnLow ) {
									auto [meaning, recovery] =
										detail::governance::lookupCuratedErrorGuidance( enumName, mem );
									if ( meaning.empty() ) {
										meaning = "Error enumerator `" + enumName + "::" + mem + "` defined in `" +
												  fileRel + ":" + std::to_string( lineNo ) + "`.";
										recovery = "Inspect `" + fileRel + ":" + std::to_string( lineNo ) +
												   "` for exact trigger conditions.";
									}
									matches.push_back( ExplainedErrorMatch{
										enumName,
										mem,
										enumName + "::" + mem,
										fileRel,
										lineNo,
										std::move( meaning ),
										std::move( recovery ),
										{},
									} );
								}
							}
						}
					}
					pos = rb + 1u;
				}
			}

			if ( matches.empty() ) {
				return std::nullopt;
			}
			std::sort( matches.begin(), matches.end(),
					   []( const ExplainedErrorMatch& a, const ExplainedErrorMatch& b ) {
						   const int ap =
							   ( a.enumName == "ConfigErrorCode" || a.enumName == "StudioErrorCode" ) ? 0 : 1;
						   const int bp =
							   ( b.enumName == "ConfigErrorCode" || b.enumName == "StudioErrorCode" ) ? 0 : 1;
						   return std::tie( ap, a.enumName, a.code ) < std::tie( bp, b.enumName, b.code );
					   } );
			ExplainReport rep{};
			rep.ok = true;
			rep.kind = ExplainKind::ErrorCode;
			rep.query = q;
			rep.errorMatches = std::move( matches );
			return rep;
		};

		auto tryExplainPreset = [&]() -> std::optional<ExplainReport> {
			std::error_code ec;
			if ( !std::filesystem::is_directory( engineRoot / cfg_.presetsSubdir, ec ) ) {
				return std::nullopt;
			}
			engine::core::presets::PresetCatalogEngine pEng( wsRoot );
			if ( !pEng.discover() ) {
				return std::nullopt;
			}
			auto insp = pEng.inspect( q );
			if ( !insp ) {
				return std::nullopt;
			}
			ExplainReport rep{};
			rep.ok = true;
			rep.kind = ExplainKind::Preset;
			rep.query = q;
			rep.presetInspect = std::move( insp ).value();
			return rep;
		};

		auto lookupFieldSpec = []( const std::map<std::string, SchemaFieldSpec>& fields,
								   std::string_view dotKey ) -> std::optional<SchemaFieldSpec> {
			const std::map<std::string, SchemaFieldSpec>* cur = &fields;
			const SchemaFieldSpec* spec = nullptr;
			size_t st = 0u;
			while ( st <= dotKey.size() ) {
				const size_t dot = dotKey.find( '.', st );
				const std::string part(
					dot == std::string_view::npos ? dotKey.substr( st ) : dotKey.substr( st, dot - st ) );
				auto it = cur->find( part );
				if ( it == cur->end() ) {
					return std::nullopt;
				}
				spec = &it->second;
				cur = !spec->children.empty() ? &spec->children : &spec->itemChildren;
				if ( dot == std::string_view::npos ) {
					return *spec;
				}
				st = dot + 1u;
			}
			return std::nullopt;
		};

		auto tryExplainConfig = [&]() -> std::optional<ExplainReport> {
			auto [bindings, unmatched] = discoverConfigBindings( wsRoot );
			std::map<std::string, std::filesystem::path> allCfgs;
			for ( const auto& [rel, b] : bindings ) {
				allCfgs.emplace( rel, b.configPath );
			}
			std::error_code ec;
			for ( const auto& up : unmatched ) {
				const auto relP = std::filesystem::relative( up, configRoot, ec );
				if ( !ec ) {
					allCfgs.emplace( relP.generic_string(), up );
				}
			}

			std::string modPart = q;
			std::string keyPart;
			if ( const size_t hp = q.find( '#' ); hp != std::string::npos ) {
				modPart = q.substr( 0u, hp );
				keyPart = q.substr( hp + 1u );
			} else if ( const size_t cp = q.find( ':' ); cp != std::string::npos && q.find( "::" ) == std::string::npos ) {
				modPart = q.substr( 0u, cp );
				keyPart = q.substr( cp + 1u );
			} else if ( q.find( '.' ) != std::string::npos && !pe::endsWith( q, ".json" ) &&
						!pe::endsWith( q, ".hpp" ) ) {
				if ( const size_t jp = q.find( ".json." ); jp != std::string::npos ) {
					modPart = q.substr( 0u, jp + 5u );
					keyPart = q.substr( jp + 6u );
				} else {
					const size_t dp = q.find( '.' );
					const std::string candMod = q.substr( 0u, dp );
					const std::string normTry = modulePathToConfigRel( candMod );
					const std::string normTryLow = pe::toLowerAscii( normTry );
					bool foundMod = ( allCfgs.find( normTry ) != allCfgs.end() );
					if ( !foundMod ) {
						for ( const auto& [r, _] : allCfgs ) {
							(void)_;
							const std::string rl = pe::toLowerAscii( r );
							if ( rl == normTryLow || pe::endsWith( rl, "/" + normTryLow ) ) {
								foundMod = true;
								break;
							}
						}
					}
					if ( foundMod ) {
						modPart = candMod;
						keyPart = q.substr( dp + 1u );
					}
				}
			}

			const std::string normMod = modulePathToConfigRel( modPart );
			std::string matchedRel;
			if ( allCfgs.find( normMod ) != allCfgs.end() ) {
				matchedRel = normMod;
			} else {
				const std::string lowNorm = pe::toLowerAscii( normMod );
				const std::string lowQ = pe::toLowerAscii( modPart );
				std::vector<std::string> cands;
				for ( const auto& [r, _] : allCfgs ) {
					(void)_;
					const std::string rl = pe::toLowerAscii( r );
					const std::string stLow = pe::toLowerAscii( std::filesystem::path( r ).stem().generic_string() );
					const std::string baseLow =
						pe::endsWith( stLow, "_config" ) ? stLow.substr( 0u, stLow.size() - 7u ) : stLow;
					if ( rl == lowNorm || pe::endsWith( rl, "/" + lowNorm ) || stLow == lowQ || baseLow == lowQ ) {
						cands.push_back( r );
					}
				}
				if ( cands.size() == 1u ) {
					matchedRel = cands.front();
				}
			}

			if ( !matchedRel.empty() ) {
				const auto cfgPath = allCfgs[matchedRel];
				auto doc = engine::core::parseConfigFile( cfgPath );
				const ConfigObject emptyObj{};
				const ConfigObject& parsedObj =
					( doc && doc.value().isObject() ) ? doc.value().asObject() : emptyObj;
				const auto bIt = bindings.find( matchedRel );
				const ConfigSchemaBinding* binding = ( bIt != bindings.end() ) ? &bIt->second : nullptr;

				// Find presets overriding this module
				std::vector<std::string> presetUsers;
				if ( std::filesystem::is_directory( engineRoot / cfg_.presetsSubdir, ec ) ) {
					engine::core::presets::PresetCatalogEngine pEng( wsRoot );
					if ( pEng.discover() ) {
						for ( const auto& pr : pEng.presets() ) {
							if ( std::find( pr.overriddenModules.begin(), pr.overriddenModules.end(), matchedRel ) !=
								 pr.overriddenModules.end() ) {
								presetUsers.push_back( pr.id );
							}
						}
					}
				}

				if ( !keyPart.empty() ) {
					const ConfigValue* valPtr = pe::lookupDotPath( parsedObj, keyPart );
					const auto specOpt =
						( binding != nullptr ) ? lookupFieldSpec( binding->fields, keyPart ) : std::nullopt;
					if ( valPtr == nullptr && !specOpt.has_value() ) {
						return std::nullopt;
					}
					ExplainReport rep{};
					rep.ok = true;
					rep.kind = ExplainKind::ConfigKey;
					rep.query = q;
					rep.configMatches.push_back( ExplainedConfigKey{
						matchedRel,
						pe::relDisplay( cfgPath, displayRoot ),
						binding != nullptr ? pe::relDisplay( binding->headerPath, displayRoot ) : std::string{},
						binding != nullptr ? binding->structName : std::string{},
						keyPart,
						valPtr != nullptr ? pe::serializeValueCompact( *valPtr ) : "null",
						valPtr != nullptr,
						specOpt,
					} );
					rep.presetsOverridingModuleCount = presetUsers.size();
					rep.samplePresets.assign(
						presetUsers.begin(),
						presetUsers.begin() + static_cast<std::ptrdiff_t>( std::min<size_t>( presetUsers.size(), 10u ) ) );
					rep.overridePrecedence = detail::governance::buildSixLayerPrecedence( matchedRel );
					return rep;
				}

				ExplainReport rep{};
				rep.ok = true;
				rep.kind = ExplainKind::ConfigModule;
				rep.query = q;
				for ( const auto& [k, vPtr] : pe::flattenLeavesSorted( parsedObj ) ) {
					rep.configMatches.push_back( ExplainedConfigKey{
						matchedRel,
						pe::relDisplay( cfgPath, displayRoot ),
						binding != nullptr ? pe::relDisplay( binding->headerPath, displayRoot ) : std::string{},
						binding != nullptr ? binding->structName : std::string{},
						k,
						pe::serializeValueCompact( *vPtr ),
						true,
						binding != nullptr ? lookupFieldSpec( binding->fields, k ) : std::nullopt,
					} );
				}
				rep.presetsOverridingModuleCount = presetUsers.size();
				rep.samplePresets.assign(
					presetUsers.begin(),
					presetUsers.begin() + static_cast<std::ptrdiff_t>( std::min<size_t>( presetUsers.size(), 10u ) ) );
				rep.overridePrecedence = detail::governance::buildSixLayerPrecedence( matchedRel );
				return rep;
			}

			// Fallback: bare leaf key search across all Engine JSON configs
			std::vector<ExplainedConfigKey> bareMatches;
			for ( const auto& [cRel, cfgPath] : allCfgs ) {
				auto doc = engine::core::parseConfigFile( cfgPath );
				if ( !doc || !doc.value().isObject() ) {
					continue;
				}
				const auto bIt = bindings.find( cRel );
				const ConfigSchemaBinding* binding = ( bIt != bindings.end() ) ? &bIt->second : nullptr;
				for ( const auto& [lk, vPtr] : pe::flattenLeavesSorted( doc.value().asObject() ) ) {
					if ( lk == q || pe::endsWith( lk, "." + q ) ) {
						bareMatches.push_back( ExplainedConfigKey{
							cRel,
							pe::relDisplay( cfgPath, displayRoot ),
							binding != nullptr ? pe::relDisplay( binding->headerPath, displayRoot ) : std::string{},
							binding != nullptr ? binding->structName : std::string{},
							lk,
							pe::serializeValueCompact( *vPtr ),
							true,
							binding != nullptr ? lookupFieldSpec( binding->fields, lk ) : std::nullopt,
						} );
						if ( bareMatches.size() >= 25u ) {
							break;
						}
					}
				}
				if ( bareMatches.size() >= 25u ) {
					break;
				}
			}

			if ( !bareMatches.empty() ) {
				ExplainReport rep{};
				rep.ok = true;
				rep.kind = ExplainKind::ConfigKeySearch;
				rep.query = q;
				rep.overridePrecedence = detail::governance::buildSixLayerPrecedence( bareMatches.front().moduleRel );
				rep.configMatches = std::move( bareMatches );
				return rep;
			}
			return std::nullopt;
		};

		auto finalizeExplain = []( ExplainReport rep ) -> ExplainReport {
			namespace pe2 = engine::core::presets::detail::presets_engine;
			std::string js = "{\n  \"ok\": ";
			js.append( rep.ok ? "true" : "false" );
			js.append( ",\n  \"kind\": " );
			engine::core::detail::appendJsonEscapedString( js, explainKindName( rep.kind ) );
			js.append( ",\n  \"query\": " );
			engine::core::detail::appendJsonEscapedString( js, rep.query );
			js.append( ",\n  \"error_matches\": " );
			pe2::appendUint64Json( js, rep.errorMatches.size() );
			js.append( ",\n  \"config_matches\": " );
			pe2::appendUint64Json( js, rep.configMatches.size() );
			js.append( ",\n  \"presets_overriding_module\": " );
			pe2::appendUint64Json( js, rep.presetsOverridingModuleCount );
			js.append( ",\n  \"override_precedence_layers\": " );
			pe2::appendUint64Json( js, rep.overridePrecedence.size() );
			js.append( "\n}\n" );
			rep.reportJson = std::move( js );
			return rep;
		};

		if ( q.find( "_config.json" ) != std::string::npos ||
			 ( q.find( '.' ) != std::string::npos && !pe::endsWith( q, ".json" ) ) ) {
			if ( auto r = tryExplainConfig(); r.has_value() ) {
				return finalizeExplain( std::move( *r ) );
			}
		}
		if ( auto r = tryExplainError(); r.has_value() ) {
			return finalizeExplain( std::move( *r ) );
		}
		if ( auto r = tryExplainPreset(); r.has_value() ) {
			return finalizeExplain( std::move( *r ) );
		}
		if ( auto r = tryExplainConfig(); r.has_value() ) {
			return finalizeExplain( std::move( *r ) );
		}

		ExplainReport notFound{};
		notFound.ok = false;
		notFound.kind = ExplainKind::Unknown;
		notFound.query = q;
		notFound.diagnostics.push_back( GovernanceDiagnostic{
			DiagnosticSeverity::Error,
			"explain-not-found",
			{},
			0u,
			0u,
			q,
			"explain",
			"Could not resolve '" + q + "' as an Engine config module/key, preset ID, or Studio/Config error code",
			"Try a config module (e.g. API/OrraEngine), config key (API/OrraEngine.default_fixed_dt_hz), preset ID, or error code (RangeViolation, StudioErrorCode::ConfigFailure).",
		} );
		return finalizeExplain( std::move( notFound ) );
	}

	// ========================================================================
	// 6. Engine Module Scaffolder (`scaffold.py` parity)
	// ========================================================================

	[[nodiscard]] ScaffoldReport scaffoldModule( const ScaffoldOptions& opts ) const {
		namespace pe = engine::core::presets::detail::presets_engine;
		const std::filesystem::path wsRoot = resolveWorkspaceRoot( opts.workspaceRoot );
		const std::filesystem::path engineRoot = wsRoot / cfg_.engineDomainDir;
		const std::filesystem::path displayRoot =
			wsRoot.has_parent_path() ? wsRoot.parent_path() : wsRoot;

		ScaffoldReport report{};
		report.dryRun = opts.dryRun;

		std::string cleaned = pe::trimAscii( opts.moduleSpec );
		for ( char& c : cleaned ) {
			if ( c == '\\' ) {
				c = '/';
			}
		}
		while ( !cleaned.empty() && cleaned.front() == '/' ) {
			cleaned.erase( 0u, 1u );
		}
		while ( !cleaned.empty() && cleaned.back() == '/' ) {
			cleaned.pop_back();
		}
		if ( pe::startsWith( cleaned, "OrraMetal/Engine/" ) ) {
			cleaned.erase( 0u, 17u );
		} else if ( pe::startsWith( cleaned, "Engine/" ) ) {
			cleaned.erase( 0u, 7u );
		}

		auto failSpec = [&]( std::string msg ) -> ScaffoldReport {
			report.ok = false;
			report.diagnostics.push_back( GovernanceDiagnostic{
				DiagnosticSeverity::Error,
				"scaffold-invalid-module",
				{},
				0u,
				0u,
				opts.moduleSpec,
				"scaffold",
				std::move( msg ),
				"Use `<Domain>/<Name>` in PascalCase (e.g. Audio/SpatialReverb or Physics/Frontier/GranularSand).",
			} );
			return report;
		};

		if ( cleaned.empty() || cleaned.find( ".." ) != std::string::npos ) {
			return failSpec( "module path must be relative `<Domain>/<Name>` with no '..' traversal" );
		}
		std::vector<std::string> parts;
		size_t st = 0u;
		while ( st <= cleaned.size() ) {
			const size_t sl = cleaned.find( '/', st );
			const std::string_view seg = ( sl == std::string_view::npos )
											 ? std::string_view( cleaned ).substr( st )
											 : std::string_view( cleaned ).substr( st, sl - st );
			if ( !seg.empty() ) {
				parts.emplace_back( seg );
			}
			if ( sl == std::string_view::npos ) {
				break;
			}
			st = sl + 1u;
		}
		if ( parts.size() < 2u ) {
			return failSpec( "module path must include at least `<Domain>/<Name>` (e.g. `Audio/SpatialReverb`)" );
		}
		for ( const auto& seg : parts ) {
			bool valid = !seg.empty() && std::isupper( static_cast<unsigned char>( seg[0] ) ) != 0;
			for ( const char c : seg ) {
				if ( std::isalnum( static_cast<unsigned char>( c ) ) == 0 ) {
					valid = false;
					break;
				}
			}
			if ( !valid ) {
				return failSpec( "invalid module segment '" + seg +
								 "': use PascalCase alphanumeric segments (e.g. `Physics/GranularSand`)" );
			}
		}

		const std::vector<std::string> domainParts( parts.begin(), parts.end() - 1 );
		const std::string& name = parts.back();
		const std::string snake = symbolToSnakeCase( name );

		std::filesystem::path domainRel;
		std::string domainJoin;
		std::vector<std::string> nsSegs = { "engine" };
		for ( size_t i = 0u; i < domainParts.size(); ++i ) {
			domainRel /= domainParts[i];
			if ( i > 0u ) {
				domainJoin.push_back( '/' );
			}
			domainJoin.append( domainParts[i] );
			nsSegs.push_back( symbolToSnakeCase( domainParts[i] ) );
		}
		const std::string modPath = domainJoin + "/" + name;
		const std::string cfgRel = domainJoin + "/" + snake + "_config.json";
		std::string nsFull;
		std::string openNsNested;
		std::string closeNsNested;
		for ( size_t i = 0u; i < nsSegs.size(); ++i ) {
			if ( i > 0u ) {
				nsFull.append( "::" );
			}
			nsFull.append( nsSegs[i] );
			openNsNested.append( "namespace " + nsSegs[i] + " {\n" );
		}
		for ( size_t i = nsSegs.size(); i > 0u; --i ) {
			closeNsNested.append( "} // namespace " + nsSegs[i - 1u] + "\n" );
		}

		std::string guard = "ORRA_ENGINE";
		for ( const auto& p : parts ) {
			std::string up = symbolToSnakeCase( p );
			for ( char& c : up ) {
				c = static_cast<char>( std::toupper( static_cast<unsigned char>( c ) ) );
			}
			guard.push_back( '_' );
			guard.append( up );
		}
		guard.append( "_H" );

		std::string macroPfx = "ORRA_";
		for ( size_t i = 0u; i < std::min<size_t>( snake.size(), 16u ); ++i ) {
			macroPfx.push_back( static_cast<char>( std::toupper( static_cast<unsigned char>( snake[i] ) ) ) );
		}

		// Render shared `.h` header
		std::string hContent;
		hContent.append( "#pragma once\n#ifndef " + guard + "\n#define " + guard + "\n\n" );
		hContent.append( "// Shared C++20 / Metal 3.1 POD ABI for " + modPath + ".\n\n" );
		hContent.append( "#ifdef __METAL_VERSION__\n#include <metal_stdlib>\nusing namespace metal;\n" );
		hContent.append( "#define " + macroPfx + "_INIT( ... )\n" );
		hContent.append( "#define " + macroPfx + "_NOEXCEPT\n" );
		hContent.append( "#define " + macroPfx + "_NODISCARD\n" );
		hContent.append( "#else\n#include <cstdint>\n" );
		hContent.append( "#define " + macroPfx + "_INIT( ... ) = __VA_ARGS__\n" );
		hContent.append( "#define " + macroPfx + "_NOEXCEPT noexcept\n" );
		hContent.append( "#define " + macroPfx + "_NODISCARD [[nodiscard]]\n#endif\n\n" );
		hContent.append( openNsNested + "\nnamespace " + snake + "_detail {\n\n" );
		hContent.append( macroPfx + "_NODISCARD inline float clampUnit( float x ) " + macroPfx + "_NOEXCEPT {\n" );
		hContent.append( "\treturn ( x < 0.0f ) ? 0.0f : ( ( x > 1.0f ) ? 1.0f : x );\n}\n\n" );
		hContent.append( "} // namespace " + snake + "_detail\n\n" );
		hContent.append( "struct alignas( 16 ) " + name + "UniformsGpu {\n" );
		hContent.append( "\tuint32_t itemCount " + macroPfx + "_INIT( 0u );\n" );
		hContent.append( "\tfloat dtSec " + macroPfx + "_INIT( 0.0f );\n" );
		hContent.append( "\tfloat stepScale " + macroPfx + "_INIT( 1.0f );\n" );
		hContent.append( "\tfloat damping " + macroPfx + "_INIT( 0.05f );\n};\n" );
		hContent.append( "static_assert( sizeof( " + name + "UniformsGpu ) == 16u, \"" + name +
						 "UniformsGpu must be 16 bytes\" );\n\n" );
		hContent.append( "struct alignas( 16 ) " + name + "StateGpu {\n" );
		hContent.append( "\tfloat value " + macroPfx + "_INIT( 0.0f );\n" );
		hContent.append( "\tfloat velocity " + macroPfx + "_INIT( 0.0f );\n" );
		hContent.append( "\tfloat energy " + macroPfx + "_INIT( 0.0f );\n" );
		hContent.append( "\tuint32_t flags " + macroPfx + "_INIT( 0u );\n};\n" );
		hContent.append( "static_assert( sizeof( " + name + "StateGpu ) == 16u, \"" + name +
						 "StateGpu must be 16 bytes\" );\n\n" );
		hContent.append( macroPfx + "_NODISCARD inline " + name + "StateGpu step" + name + "Item( " + name +
						 "StateGpu s, " + name + "UniformsGpu u ) " + macroPfx + "_NOEXCEPT {\n" );
		hContent.append( "\tconst float damp = 1.0f - " + snake + "_detail::clampUnit( u.damping * u.dtSec );\n" );
		hContent.append( "\ts.velocity *= damp;\n\ts.value += s.velocity * u.dtSec * u.stepScale;\n" );
		hContent.append( "\ts.energy = 0.5f * s.velocity * s.velocity;\n\treturn s;\n}\n\n" );
		hContent.append( closeNsNested + "\n#endif // " + guard + "\n" );

		// Render host `.hpp` header
		std::string hppContent;
		hppContent.append( "#pragma once\n\n#include \"Engine/Core/Config.hpp\"\n" );
		hppContent.append( "#include \"Engine/" + modPath + ".h\"\n" );
		if ( opts.withBus ) {
			hppContent.append( "#include \"Engine/Core/PhysicalFieldBus.hpp\"\n" );
		}
		hppContent.append( "\n#include <algorithm>\n#include <cmath>\n#include <cstdint>\n#include <string_view>\n#include <vector>\n\n" );
		hppContent.append( "namespace " + nsFull + " {\n\nstruct " + name + "Config {\n" );
		hppContent.append( "\tuint32_t schemaVersion = 1u;\n\tbool enabled = false;\n" );
		hppContent.append( "\tuint32_t maxItems = 1024u;\n\tfloat stepScale = 1.0f;\n\tfloat damping = 0.05f;\n" );
		if ( opts.withGpu ) {
			hppContent.append( "\tuint32_t threadgroupSize = 64u;\n" );
		}
		if ( opts.withBus ) {
			hppContent.append( "\tbool publishToFieldBus = true;\n" );
		}
		hppContent.append( "\n\t[[nodiscard]] static engine::core::ConfigResult<" + name + "Config>\n" );
		hppContent.append( "\tfrom" "Config( const engine::core::ConfigObject& obj, std::string_view filePath ) {\n" );
		hppContent.append( "\t\tengine::core::Config" "Reader r( obj, filePath );\n\t\t" + name + "Config cfg{};\n" );
		hppContent.append( "\t\tcfg.schemaVersion = r.requireSchemaVersion( 1u );\n" );
		hppContent.append( "\t\tcfg.enabled = r.requireBool( \"enabled\" );\n" );
		hppContent.append( "\t\tcfg.maxItems = r.requireUint( \"max_items\", 1u, 1048576u );\n" );
		hppContent.append( "\t\tcfg.stepScale = r.requireFloat( \"step_scale\", 0.0f, 100.0f );\n" );
		hppContent.append( "\t\tcfg.damping = r.requireFloat( \"damping\", 0.0f, 10.0f );\n" );
		if ( opts.withGpu ) {
			hppContent.append( "\t\tcfg.threadgroupSize = r.requirePowerOfTwoUint( \"threadgroup_size\", 16u, 1024u );\n" );
		}
		if ( opts.withBus ) {
			hppContent.append( "\t\tcfg.publishToFieldBus = r.requireBool( \"publish_to_field_bus\" );\n" );
		}
		hppContent.append( "\t\tif ( auto st = r.finishStrict(); !st ) {\n" );
		hppContent.append( "\t\t\treturn engine::core::configErr<" + name + "Config>( std::move( st ).error() );\n\t\t}\n" );
		hppContent.append( "\t\treturn engine::core::configOk<" + name + "Config>( cfg );\n\t}\n\n" );
		hppContent.append( "\t[[nodiscard]] static engine::core::ConfigResult<const " + name + "Config*>\n" );
		hppContent.append( "\tloadDefaultConfig( engine::core::ConfigRegistry& registry ) {\n" );
		hppContent.append( "\t\treturn registry.load" "Engine<" + name + "Config>( \"" + modPath + "\" );\n\t}\n};\n\n" );
		hppContent.append( "class " + name + "Engine {\n\t" + name + "Config cfg_{};\n\tstd::vector<" + name +
						   "StateGpu> states_{};\n\tbool initialized_ = false;\npublic:\n\tvoid initialize( const " +
						   name + "Config& cfg ) {\n\t\tcfg_ = cfg;\n\t\tstates_.clear();\n" );
		hppContent.append( "\t\tif ( cfg_.enabled ) { states_.reserve( cfg_.maxItems ); }\n\t\tinitialized_ = true;\n\t}\n" );
		hppContent.append( "\t[[nodiscard]] bool isInitialized() const noexcept { return initialized_; }\n" );
		hppContent.append( "\t[[nodiscard]] bool isEnabled() const noexcept { return cfg_.enabled; }\n" );
		hppContent.append( "\t[[nodiscard]] size_t itemCount() const noexcept { return states_.size(); }\n" );
		hppContent.append( "\tbool pushItem( " + name + "StateGpu item ) {\n" );
		hppContent.append( "\t\tif ( !cfg_.enabled || states_.size() >= cfg_.maxItems ) { return false; }\n" );
		hppContent.append( "\t\tstates_.push_back( item );\n\t\treturn true;\n\t}\n" );
		hppContent.append( "\tvoid stepCpu( float dtSec ) noexcept {\n" );
		hppContent.append( "\t\tif ( !cfg_.enabled || !( dtSec > 0.0f ) || !std::isfinite( dtSec ) ) { return; }\n" );
		hppContent.append( "\t\t" + name + "UniformsGpu u{};\n\t\tu.itemCount = static_cast<uint32_t>( states_.size() );\n" );
		hppContent.append( "\t\tu.dtSec = dtSec;\n\t\tu.stepScale = cfg_.stepScale;\n\t\tu.damping = cfg_.damping;\n" );
		hppContent.append( "\t\tfor ( auto& s : states_ ) { s = step" + name + "Item( s, u ); }\n\t}\n" );
		hppContent.append( "};\n\n} // namespace " + nsFull + "\n" );

		// Render mirrored config JSON
		std::string cfgJson = "{\n  \"schema_version\": 1,\n  \"enabled\": false,\n  \"max_items\": 1024,\n"
							  "  \"step_scale\": 1.0,\n  \"damping\": 0.05";
		if ( opts.withGpu ) {
			cfgJson.append( ",\n  \"threadgroup_size\": 64" );
		}
		if ( opts.withBus ) {
			cfgJson.append( ",\n  \"publish_to_field_bus\": true" );
		}
		cfgJson.append( "\n}\n" );

		// Render optional Metal 3.1 compute shader
		std::string metalContent;
		if ( opts.withGpu ) {
			metalContent.append( "#include <metal_stdlib>\n#include \"" + name + ".h\"\n\nusing namespace metal;\n\n" );
			metalContent.append( openNsNested + "\nkernel void " + snake + "StepKernel(\n" );
			metalContent.append( "\tdevice " + name + "StateGpu* states [[buffer( 0 )]],\n" );
			metalContent.append( "\tconstant " + name + "UniformsGpu& uniforms [[buffer( 1 )]],\n" );
			metalContent.append( "\tuint tid [[thread_position_in_grid]] ) {\n" );
			metalContent.append( "\tif ( tid >= uniforms.itemCount ) { return; }\n" );
			metalContent.append( "\tstates[tid] = step" + name + "Item( states[tid], uniforms );\n}\n\n" );
			metalContent.append( closeNsNested );
		}

		// Render verification test suite
		std::string testContent;
		testContent.append( "// Verification suite for Engine/" + modPath + "\n" );
		testContent.append( "#include \"Engine/Core/Config.hpp\"\n#include \"Engine/" + modPath + ".hpp\"\n\n" );
		testContent.append( "#include <cmath>\n#include <iostream>\n\nint main() {\n" );
		testContent.append( "\tengine::core::ConfigRegistry reg;\n\tauto loaded = " + nsFull + "::" + name +
							"Config::loadDefaultConfig( reg );\n\tif ( !loaded || loaded.value()->enabled ) { return 1; }\n" );
		testContent.append( "\tstd::cout << \"[PASS] " + name + "Test\\n\";\n\treturn 0;\n}\n" );

		std::vector<std::tuple<std::filesystem::path, std::string, std::string>> planned = {
			{ engineRoot / domainRel / ( name + ".h" ), "shared_abi_header", std::move( hContent ) },
			{ engineRoot / domainRel / ( name + ".hpp" ), "host_cpp_header", std::move( hppContent ) },
		};
		if ( opts.withGpu ) {
			planned.emplace_back( engineRoot / domainRel / ( name + ".metal" ), "metal_shader",
								  std::move( metalContent ) );
		}
		planned.emplace_back( engineRoot / cfg_.configSubdir / domainRel / ( snake + "_config.json" ),
							  "engine_config_json", std::move( cfgJson ) );
		planned.emplace_back( wsRoot / cfg_.testsSubdir / ( name + "Test.cpp" ), "test_suite",
							  std::move( testContent ) );

		report.modulePath = modPath;
		report.cppNamespace = nsFull;
		report.configRelPath = cfg_.engineDomainDir + "/" + cfg_.configSubdir + "/" + cfgRel;

		std::error_code ec;
		if ( !opts.dryRun && !opts.force ) {
			for ( const auto& [p, k, c] : planned ) {
				(void)k;
				(void)c;
				if ( std::filesystem::exists( p, ec ) ) {
					report.diagnostics.push_back( GovernanceDiagnostic{
						DiagnosticSeverity::Error,
						"scaffold-file-exists",
						pe::relDisplay( p, displayRoot ),
						0u,
						0u,
						name,
						"scaffold",
						"Target file already exists: '" + pe::relDisplay( p, displayRoot ) + "'",
						"Pass force=true to overwrite or choose a new module name.",
					} );
				}
			}
			if ( !report.diagnostics.empty() ) {
				report.ok = false;
				return report;
			}
		}

		for ( auto& [p, kind, content] : planned ) {
			bool wrote = false;
			if ( !opts.dryRun ) {
				std::string wErr;
				if ( !pe::atomicWriteTextFile( p, content, wErr ) ) {
					report.diagnostics.push_back( GovernanceDiagnostic{
						DiagnosticSeverity::Error,
						"scaffold-write-error",
						pe::relDisplay( p, displayRoot ),
						0u,
						0u,
						name,
						"scaffold",
						wErr,
						"Verify output directory permissions.",
					} );
					report.ok = false;
					return report;
				}
				wrote = true;
			}
			const size_t lc = static_cast<size_t>( detail::governance::countNewlines( content ) );
			const size_t bs = content.size();
			report.files.push_back( ScaffoldedFile{
				p,
				pe::relDisplay( p, displayRoot ),
				std::move( kind ),
				lc,
				bs,
				wrote,
				std::move( content ),
			} );
		}
		report.ok = true;
		return report;
	}

	// ========================================================================
	// 7. Workspace Health Doctor (`doctor.py` parity — 100% native, zero subprocesses)
	// ========================================================================

	[[nodiscard]] DoctorReport runDoctor( const std::filesystem::path& wsRootOverride = {} ) const {
		namespace pe = engine::core::presets::detail::presets_engine;
		const auto t0 = std::chrono::steady_clock::now();
		const std::filesystem::path wsRoot = resolveWorkspaceRoot( wsRootOverride );
		const std::filesystem::path repoRoot = wsRoot.has_parent_path() ? wsRoot.parent_path() : wsRoot;
		const std::filesystem::path engineRoot = wsRoot / cfg_.engineDomainDir;

		DoctorReport report{};

		// 1. Native host memory telemetry
		report.hostMemory = detail::governance::queryNativeHostMemory();
		if ( report.hostMemory.metricsAvailable != 0u &&
			 report.hostMemory.swapUsedMiB > static_cast<double>( cfg_.doctorSwapWarningMiB ) ) {
			report.hostMemoryStatus = DoctorCheckStatus::Warning;
			report.diagnostics.push_back( GovernanceDiagnostic{
				DiagnosticSeverity::Warning,
				"doctor-high-swap",
				{},
				0u,
				0u,
				"vm.swapusage",
				"machine-care",
				"Elevated host swap usage (" + std::to_string( report.hostMemory.swapUsedMiB ) + " MiB used)",
				"Avoid concurrent heavy builds or captures; serialize jobs via Tools/serial-unreal.py.",
			} );
		}

		// 2. Native serial lock probe
		std::error_code ec;
		const std::filesystem::path lockPath = detail::governance::discoverSerialLockPath( repoRoot );
		report.serialLock.lockPath = pe::relDisplay( lockPath, repoRoot );
		report.serialLock.lockExists = std::filesystem::exists( lockPath, ec ) && !ec;
		if ( report.serialLock.lockExists ) {
			report.serialLock.lockHeld = detail::governance::probeLockHeldNonBlocking( lockPath );
			if ( report.serialLock.lockHeld ) {
				report.serialLock.status = DoctorCheckStatus::Warning;
				report.diagnostics.push_back( GovernanceDiagnostic{
					DiagnosticSeverity::Warning,
					"doctor-serial-lock-held",
					report.serialLock.lockPath,
					0u,
					0u,
					"serial-lock",
					"machine-care",
					"Shared serial job lock is currently held by another process",
					"Wait for the active build/test/capture job to finish before launching another heavy job.",
				} );
			}
		}

		// 3. Native config mirror & boundary audit
		{
			MirrorBoundaryOptions mbOpts{};
			mbOpts.workspaceRoot = wsRoot;
			mbOpts.checkMirror = true;
			mbOpts.checkBoundaries = true;
			mbOpts.includeTests = false;
			const auto mb = auditMirrorAndBoundaries( mbOpts );
			report.configMirrorCounts = mb.counts;
			if ( !mb.ok() ) {
				report.configMirrorStatus = DoctorCheckStatus::Warning;
				report.diagnostics.push_back( GovernanceDiagnostic{
					DiagnosticSeverity::Warning,
					"doctor-config-mirror-violations",
					{},
					0u,
					0u,
					"config-mirror",
					"config-mirror",
					"Config mirror/boundary check reported mirror_violations=" +
						std::to_string( mb.counts.mirrorViolations ) +
						", boundary_violations=" + std::to_string( mb.counts.boundaryViolations ),
					"Run EngineGovernance::auditMirrorAndBoundaries() to inspect exact line-by-line violations.",
				} );
			}
		}

		// 4. Native preset catalog validation
		if ( std::filesystem::is_directory( engineRoot / cfg_.presetsSubdir, ec ) ) {
			engine::core::presets::PresetCatalogEngine pEng( wsRoot );
			const auto pVal = pEng.validateCatalog();
			report.presetsCounts = pVal.counts;
			if ( !pVal.ok() ) {
				report.presetsStatus = DoctorCheckStatus::Error;
				report.diagnostics.push_back( GovernanceDiagnostic{
					DiagnosticSeverity::Error,
					"doctor-presets-invalid",
					{},
					0u,
					0u,
					"presets",
					"presets",
					"Preset catalog validation failed with " + std::to_string( pVal.counts.errorCount ) +
						" error(s)",
					"Run PresetCatalogEngine::validateCatalog() to inspect invalid preset overlays.",
				} );
			}
		} else {
			report.presetsStatus = DoctorCheckStatus::Skipped;
		}

		// 5. Engine capability index freshness & budget
		{
			const std::filesystem::path idxPath = engineRoot / "engine_index.json";
			report.engineIndex.path = pe::relDisplay( idxPath, repoRoot );
			report.engineIndex.exists = std::filesystem::is_regular_file( idxPath, ec ) && !ec;
			if ( !report.engineIndex.exists ) {
				report.engineIndex.status = DoctorCheckStatus::Warning;
				report.diagnostics.push_back( GovernanceDiagnostic{
					DiagnosticSeverity::Warning,
					"doctor-index-missing",
					report.engineIndex.path,
					0u,
					0u,
					"engine_index.json",
					"index",
					"engine_index.json has not been generated yet",
					"Run EngineGovernance::generateEngineIndex() to generate engine_index.json.",
				} );
			} else {
				const uint64_t sz = std::filesystem::file_size( idxPath, ec );
				report.engineIndex.bytes = ec ? 0u : sz;
				report.engineIndex.within250KiBBudget = ( report.engineIndex.bytes < cfg_.indexSizeLimitBytes );
				auto parsed = engine::core::parseConfigFile( idxPath );
				if ( !parsed || !parsed.value().isObject() ) {
					report.engineIndex.status = DoctorCheckStatus::Error;
					report.diagnostics.push_back( GovernanceDiagnostic{
						DiagnosticSeverity::Error,
						"doctor-index-corrupt",
						report.engineIndex.path,
						1u,
						1u,
						"engine_index.json",
						"index",
						"engine_index.json failed strict RFC 8259 JSON parse",
						"Regenerate engine_index.json cleanly via EngineGovernance::generateEngineIndex().",
					} );
				} else {
					uint64_t liveHpp = 0u;
					uint64_t liveMetal = 0u;
					uint64_t liveCfg = 0u;
					uint64_t liveStudios = 0u;
					for ( std::filesystem::recursive_directory_iterator it( engineRoot, ec );
						  !ec && it != std::filesystem::recursive_directory_iterator(); it.increment( ec ) ) {
						const auto& entry = *it;
						const std::string name = entry.path().filename().generic_string();
						if ( entry.is_directory( ec ) && !ec ) {
							if ( name.empty() || name[0] == '.' || detail::governance::isSkipDirName( name ) ||
								 ( entry.path().parent_path() == engineRoot &&
								   ( name == cfg_.presetsSubdir || name == cfg_.docsSubdir ) ) ) {
								it.disable_recursion_pending();
							}
							continue;
						}
						if ( !entry.is_regular_file( ec ) || ec ) {
							continue;
						}
						const auto rel = std::filesystem::relative( entry.path(), engineRoot, ec );
						const std::string top = ( !ec && !rel.empty() ) ? rel.begin()->generic_string() : std::string{};
						if ( top == cfg_.configSubdir ) {
							if ( pe::endsWith( name, "_config.json" ) ) {
								++liveCfg;
							}
						} else if ( entry.path().extension() == ".hpp" ) {
							++liveHpp;
							if ( top == "API" ) {
								++liveStudios;
							}
						} else if ( entry.path().extension() == ".metal" ) {
							++liveMetal;
						}
					}
					if ( const ConfigValue* sumVal = parsed.value().asObject().find( "summary" );
						 sumVal != nullptr && sumVal->isObject() ) {
						const ConfigObject& sum = sumVal->asObject();
						auto cmpKey = [&]( std::string_view k, uint64_t live ) {
							const ConfigValue* rec = sum.find( k );
							if ( rec == nullptr || !rec->isInt() ||
								 static_cast<uint64_t>( rec->asInt() ) != live ) {
								report.engineIndex.drift.push_back(
									std::string( k ) + ": index=" +
									( ( rec != nullptr && rec->isInt() ) ? std::to_string( rec->asInt() ) : "?" ) +
									" vs live=" + std::to_string( live ) );
							}
						};
						cmpKey( "studio_count", liveStudios );
						cmpKey( "engine_hpp_count", liveHpp );
						cmpKey( "engine_metal_count", liveMetal );
						cmpKey( "engine_config_count", liveCfg );
					}
					report.engineIndex.fresh =
						report.engineIndex.drift.empty() && report.engineIndex.within250KiBBudget;
					if ( !report.engineIndex.fresh ) {
						report.engineIndex.status = DoctorCheckStatus::Warning;
						report.diagnostics.push_back( GovernanceDiagnostic{
							DiagnosticSeverity::Warning,
							"doctor-index-stale",
							report.engineIndex.path,
							0u,
							0u,
							"engine_index.json",
							"index",
							"engine_index.json count drift or size budget exceeded",
							"Regenerate engine_index.json via EngineGovernance::generateEngineIndex().",
						} );
					}
				}
			}
		}

		// 6. Docs Mermaid hygiene
		{
			LintOptions docOpts{};
			docOpts.workspaceRoot = wsRoot;
			if ( std::filesystem::is_directory( engineRoot / cfg_.docsSubdir, ec ) ) {
				docOpts.scanPaths.push_back( engineRoot / cfg_.docsSubdir );
			}
			if ( std::filesystem::is_regular_file( wsRoot / "ARCHITECTURE.md", ec ) ) {
				docOpts.scanPaths.push_back( wsRoot / "ARCHITECTURE.md" );
			}
			docOpts.enabledRuleNames = { std::string( lintRuleName( LintRuleId::DocMermaidSyntax ) ) };
			const auto docLint = runLint( docOpts );
			report.docsCounts = docLint.counts;
			if ( docLint.counts.invalidMermaidTypes > 0u ) {
				report.docsStatus = DoctorCheckStatus::Error;
				for ( const auto& d : docLint.diagnostics ) {
					if ( d.severity == DiagnosticSeverity::Error ) {
						report.diagnostics.push_back( d );
					}
				}
			} else if ( docLint.counts.sequenceSemicolonWarnings > 0u ) {
				report.docsStatus = DoctorCheckStatus::Warning;
				report.diagnostics.push_back( GovernanceDiagnostic{
					DiagnosticSeverity::Warning,
					"doctor-docs-mermaid-semicolons",
					cfg_.engineDomainDir + "/" + cfg_.docsSubdir,
					0u,
					0u,
					"sequenceDiagram",
					"docs-mermaid",
					"Found " + std::to_string( docLint.counts.sequenceSemicolonWarnings ) +
						" unescaped semicolon(s) in Mermaid sequenceDiagram labels",
					"Run EngineGovernance::runLint() with doc-mermaid-syntax to inspect exact lines.",
				} );
			}
		}

		for ( const auto& d : report.diagnostics ) {
			if ( d.severity == DiagnosticSeverity::Error ) {
				++report.errors;
			} else if ( d.severity == DiagnosticSeverity::Warning ) {
				++report.warnings;
			}
		}
		report.ok = ( report.errors == 0u );
		const auto t1 = std::chrono::steady_clock::now();
		report.elapsedMs = std::chrono::duration<double, std::milli>( t1 - t0 ).count();

		std::string js = "{\n  \"ok\": ";
		js.append( report.ok ? "true" : "false" );
		js.append( ",\n  \"elapsed_ms\": " );
		pe::appendDoubleJson( js, report.elapsedMs );
		js.append( ",\n  \"errors\": " );
		pe::appendUint64Json( js, report.errors );
		js.append( ",\n  \"warnings\": " );
		pe::appendUint64Json( js, report.warnings );
		js.append( ",\n  \"total_ram_gib\": " );
		pe::appendDoubleJson( js, report.hostMemory.totalRamGiB );
		js.append( ",\n  \"presets_validated\": " );
		pe::appendUint64Json( js, report.presetsCounts.totalPresets );
		js.append( "\n}\n" );
		report.reportJson = std::move( js );
		return report;
	}

	// ========================================================================
	// 8. Serialized Check Execution Planner (`check_cmd.py` dry-run parity)
	// ========================================================================

	[[nodiscard]] CheckPlanReport planCheck( std::string_view target = {},
											 const std::filesystem::path& wsRootOverride = {},
											 bool skipLint = false, bool skipMirror = false,
											 bool skipPresets = false ) const {
		namespace pe = engine::core::presets::detail::presets_engine;
		const auto t0 = std::chrono::steady_clock::now();
		const std::filesystem::path wsRoot = resolveWorkspaceRoot( wsRootOverride );
		const auto mk = detail::governance::parseMakefileInfo( wsRoot / "Makefile" );

		CheckPlanReport report{};
		report.target = target.empty() ? "check-engine" : std::string( target );
		std::string makeTarget = "check-engine";

		if ( !target.empty() && target != "engine" && target != "check-engine" && target != "all-engine" ) {
			std::string cleaned = pe::trimAscii( target );
			if ( pe::startsWith( cleaned, "Saved/OrraMetal/" ) ) {
				cleaned.erase( 0u, 16u );
			}
			if ( mk.testTargets.find( cleaned ) != mk.testTargets.end() ) {
				makeTarget = "Saved/OrraMetal/" + cleaned;
				report.runnableBinaries.push_back( makeTarget );
				if ( auto it = mk.targetFrameworks.find( cleaned ); it != mk.targetFrameworks.end() ) {
					report.frameworks = it->second;
				}
			} else if ( const std::string candTest = cleaned + "Test";
						mk.testTargets.find( candTest ) != mk.testTargets.end() ) {
				makeTarget = "Saved/OrraMetal/" + candTest;
				report.runnableBinaries.push_back( makeTarget );
				if ( auto it = mk.targetFrameworks.find( candTest ); it != mk.targetFrameworks.end() ) {
					report.frameworks = it->second;
				}
			} else {
				makeTarget = cleaned;
			}
		}
		report.resolvedMakeTarget = makeTarget;

		auto pushStep = [&]( std::string name, bool serialized, std::string lockWrapper,
							 std::vector<std::string> cmd, std::string desc ) {
			report.plan.push_back( CheckPlanStep{
				static_cast<uint32_t>( report.plan.size() + 1u ),
				std::move( name ),
				serialized,
				std::move( lockWrapper ),
				std::move( cmd ),
				std::move( desc ),
			} );
		};

		if ( !skipLint ) {
			pushStep( "preflight-lint", false, {}, { "EngineGovernance::runLint" },
					  "Fast static tri-mode/ODR/MSL/ObjC/OSL/Mermaid/Docs pre-flight lint" );
		}
		if ( !skipMirror ) {
			pushStep( "config-mirror-boundaries", false, {}, { "EngineGovernance::auditMirrorAndBoundaries" },
					  "Verify mirrored configs and strict Engine isolation boundaries" );
		}
		if ( !skipPresets ) {
			pushStep( "presets-validate", false, {}, { "PresetCatalogEngine::validateCatalog" },
					  "Validate all directory & catalog presets against live Engine base schemas" );
		}
		pushStep( "serialized-make-build", true, "Tools/serial-unreal.py",
				  { "python3", "-B", "Tools/serial-unreal.py", "make", "-f", "OrraMetal/Makefile", makeTarget },
				  "Serialized Makefile build for target '" + makeTarget + "'" );
		for ( const auto& bin : report.runnableBinaries ) {
			pushStep( "serialized-run-" + std::filesystem::path( bin ).filename().string(), true,
					  "Tools/serial-unreal.py", { "python3", "-B", "Tools/serial-unreal.py", bin },
					  "Serialized execution of test binary '" + bin + "'" );
		}

		const auto t1 = std::chrono::steady_clock::now();
		report.elapsedMs = std::chrono::duration<double, std::milli>( t1 - t0 ).count();
		return report;
	}
};

} // namespace engine::core::governance

#endif // ORRA_ENGINE_CORE_DIAGNOSTICS_ENGINE_GOVERNANCE_HPP_INCLUDED
