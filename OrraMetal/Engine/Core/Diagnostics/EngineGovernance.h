#pragma once
#ifndef ORRA_ENGINE_CORE_DIAGNOSTICS_ENGINE_GOVERNANCE_H_INCLUDED
#define ORRA_ENGINE_CORE_DIAGNOSTICS_ENGINE_GOVERNANCE_H_INCLUDED

// Pure C++20 trivially-copyable PODs, enums, ABI constants, and constexpr name
// helpers for OrraMetal's Native Engine Governance Suite (`engine::core::governance`):
//   - Mirror & Boundary Auditor
//   - Unified Pre-Flight Linter (ODR, MSL, ObjC, OSL, JSON, Mermaid, Docs Links/Anchors, Drift)
//   - JSON Schema Draft 2020-12 Compiler & Verifier
//   - Machine-Readable Engine Capability Index Builder (< 250 KiB)
//   - Semantic Explainer (Errors, Presets, Config Modules/Keys, 6-Layer Precedence)
//   - Engine Module Scaffolder
//   - Workspace Health Doctor & Serialized Check Planner
//
// Zero external dependencies, zero Objective-C/Metal coupling, 100% Engine-generic.
// Compiles cleanly under pure C++20 (-std=c++20 -Wall -Wextra -Werror).

#include <cstddef>
#include <cstdint>
#include <string_view>
#include <type_traits>

namespace engine {
namespace core {
namespace governance {

inline constexpr uint32_t kGovernanceSchemaVersion = 1u;
inline constexpr uint32_t kDefaultIndexSizeLimitBytes = 250u * 1024u;
inline constexpr std::string_view kJsonSchemaDraft202012 = "https://json-schema.org/draft/2020-12/schema";

enum class DiagnosticSeverity : uint8_t {
	Info = 0u,
	Warning = 1u,
	Error = 2u,
};

[[nodiscard]] constexpr std::string_view diagnosticSeverityName( DiagnosticSeverity sev ) noexcept {
	switch ( sev ) {
		case DiagnosticSeverity::Info:
			return "info";
		case DiagnosticSeverity::Warning:
			return "warning";
		case DiagnosticSeverity::Error:
			return "error";
	}
	return "unknown";
}

enum class LintRuleId : uint8_t {
	OdrSiblingHelper = 0u,
	MslCpp17Namespace = 1u,
	ObjcLeakInCppHeader = 2u,
	BareDetailTestAmbiguity = 3u,
	MacosSigemptysetMacro = 4u,
	ShaderOslForbidden = 5u,
	JsonNonFiniteNumber = 6u,
	DocMermaidSyntax = 7u,
	DocBrokenRelativeLink = 8u,
	DocBrokenAnchor = 9u,
	ConfigSchemaDrift = 10u,
};

inline constexpr size_t kLintRuleCount = 11u;

[[nodiscard]] constexpr std::string_view lintRuleName( LintRuleId rule ) noexcept {
	switch ( rule ) {
		case LintRuleId::OdrSiblingHelper:
			return "odr-sibling-helper";
		case LintRuleId::MslCpp17Namespace:
			return "msl-cpp17-namespace";
		case LintRuleId::ObjcLeakInCppHeader:
			return "objc-leak-in-cpp-header";
		case LintRuleId::BareDetailTestAmbiguity:
			return "bare-detail-test-ambiguity";
		case LintRuleId::MacosSigemptysetMacro:
			return "macos-sigemptyset-macro";
		case LintRuleId::ShaderOslForbidden:
			return "shader-osl-forbidden";
		case LintRuleId::JsonNonFiniteNumber:
			return "json-non-finite-number";
		case LintRuleId::DocMermaidSyntax:
			return "doc-mermaid-syntax";
		case LintRuleId::DocBrokenRelativeLink:
			return "doc-broken-relative-link";
		case LintRuleId::DocBrokenAnchor:
			return "doc-broken-anchor";
		case LintRuleId::ConfigSchemaDrift:
			return "config-schema-drift";
	}
	return "unknown";
}

enum class ExplainKind : uint8_t {
	Unknown = 0u,
	ErrorCode = 1u,
	Preset = 2u,
	ConfigKey = 3u,
	ConfigModule = 4u,
	ConfigKeySearch = 5u,
};

[[nodiscard]] constexpr std::string_view explainKindName( ExplainKind kind ) noexcept {
	switch ( kind ) {
		case ExplainKind::Unknown:
			return "unknown";
		case ExplainKind::ErrorCode:
			return "error_code";
		case ExplainKind::Preset:
			return "preset";
		case ExplainKind::ConfigKey:
			return "config_key";
		case ExplainKind::ConfigModule:
			return "config_module";
		case ExplainKind::ConfigKeySearch:
			return "config_key_search";
	}
	return "unknown";
}

enum class DoctorCheckStatus : uint8_t {
	Ok = 0u,
	Warning = 1u,
	Error = 2u,
	Skipped = 3u,
};

[[nodiscard]] constexpr std::string_view doctorCheckStatusName( DoctorCheckStatus status ) noexcept {
	switch ( status ) {
		case DoctorCheckStatus::Ok:
			return "ok";
		case DoctorCheckStatus::Warning:
			return "warning";
		case DoctorCheckStatus::Error:
			return "error";
		case DoctorCheckStatus::Skipped:
			return "skipped";
	}
	return "unknown";
}

enum class SchemaFieldKind : uint8_t {
	Boolean = 0u,
	Integer = 1u,
	Number = 2u,
	String = 3u,
	Array = 4u,
	Object = 5u,
	Null = 6u,
};

[[nodiscard]] constexpr std::string_view schemaFieldKindName( SchemaFieldKind kind ) noexcept {
	switch ( kind ) {
		case SchemaFieldKind::Boolean:
			return "boolean";
		case SchemaFieldKind::Integer:
			return "integer";
		case SchemaFieldKind::Number:
			return "number";
		case SchemaFieldKind::String:
			return "string";
		case SchemaFieldKind::Array:
			return "array";
		case SchemaFieldKind::Object:
			return "object";
		case SchemaFieldKind::Null:
			return "null";
	}
	return "null";
}

struct MirrorBoundaryCountsPod {
	uint64_t configsChecked = 0u;
	uint64_t engineConfigs = 0u;
	uint64_t siblingDomainConfigs = 0u;
	uint64_t mirrorViolations = 0u;
	uint64_t filesScanned = 0u;
	uint64_t engineFiles = 0u;
	uint64_t relativeParentIncludes = 0u;
	uint64_t engineToExternalIncludes = 0u;
	uint64_t engineExternalSymbolLeaks = 0u;
	uint64_t missingHandsOff = 0u;
	uint64_t boundaryViolations = 0u;
	double elapsedMs = 0.0;
};
static_assert( std::is_trivially_copyable_v<MirrorBoundaryCountsPod>,
			   "MirrorBoundaryCountsPod must be trivially copyable" );

struct LintCountsPod {
	uint64_t hFiles = 0u;
	uint64_t hppFiles = 0u;
	uint64_t metalFiles = 0u;
	uint64_t cppMmFiles = 0u;
	uint64_t jsonFiles = 0u;
	uint64_t mdFiles = 0u;
	uint64_t mermaidBlocks = 0u;
	uint64_t invalidMermaidTypes = 0u;
	uint64_t sequenceSemicolonWarnings = 0u;
	uint64_t docLinksChecked = 0u;
	uint64_t brokenRelativeLinks = 0u;
	uint64_t brokenAnchors = 0u;
	uint64_t errors = 0u;
	uint64_t warnings = 0u;
	double elapsedMs = 0.0;
};
static_assert( std::is_trivially_copyable_v<LintCountsPod>, "LintCountsPod must be trivially copyable" );

struct SchemaVerifyCountsPod {
	uint64_t configsVerified = 0u;
	uint64_t unmatchedConfigs = 0u;
	uint64_t missingKeys = 0u;
	uint64_t extraKeys = 0u;
	uint64_t rangeOrTypeViolations = 0u;
	uint64_t errors = 0u;
	uint64_t warnings = 0u;
	double elapsedMs = 0.0;
};
static_assert( std::is_trivially_copyable_v<SchemaVerifyCountsPod>,
			   "SchemaVerifyCountsPod must be trivially copyable" );

struct EngineIndexSummaryPod {
	uint64_t studioCount = 0u;
	uint64_t engineHppCount = 0u;
	uint64_t engineHCount = 0u;
	uint64_t engineMetalCount = 0u;
	uint64_t engineConfigCount = 0u;
	uint64_t testSuiteCount = 0u;
	uint64_t presetCount = 0u;
	uint64_t docCount = 0u;
	uint64_t outputBytes = 0u;
	uint8_t within250KiBBudget = 0u;
	double elapsedMs = 0.0;
};
static_assert( std::is_trivially_copyable_v<EngineIndexSummaryPod>,
			   "EngineIndexSummaryPod must be trivially copyable" );

struct HostMemoryMetricsPod {
	double totalRamGiB = 0.0;
	double freeRamGiB = 0.0;
	double activeRamGiB = 0.0;
	double wiredRamGiB = 0.0;
	double compressedRamGiB = 0.0;
	double swapUsedMiB = 0.0;
	double swapTotalMiB = 0.0;
	uint8_t metricsAvailable = 0u;
};
static_assert( std::is_trivially_copyable_v<HostMemoryMetricsPod>,
			   "HostMemoryMetricsPod must be trivially copyable" );

} // namespace governance
} // namespace core
} // namespace engine

#endif // ORRA_ENGINE_CORE_DIAGNOSTICS_ENGINE_GOVERNANCE_H_INCLUDED
