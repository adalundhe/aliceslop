#pragma once

#include "Engine/Build/OrraDag.h"

#include <algorithm>
#include <array>
#include <compare>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <limits>
#include <optional>
#include <span>
#include <sstream>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>

namespace engine::build {

// ============================================================================
// Pure C++20 Domain Contracts for OrraMetal FeatureShaderGraph:
//   1. Atomic Feature Cartridges (FeatureCartridgeSpec)
//   2. < 1 ms Pre-Compile Feature, Symbol, Slot, Config & ABI Linker
//   3. Bidirectional #line SourceMap & Compiler Diagnostic Remapper
//   4. Tri-Mode Header Hygiene & ODR Pre-Flight Analyzer
//   5. Strict Mirrored Engine Config Schema (Build/FeatureShaderGraph)
// ============================================================================

enum class FeatureGraphDiagnosticSeverity : uint8_t {
	Info = 0u,
	Warning = 1u,
	Error = 2u,
};

[[nodiscard]] constexpr std::string_view
featureGraphSeverityName( FeatureGraphDiagnosticSeverity severity ) noexcept {
	switch ( severity ) {
		case FeatureGraphDiagnosticSeverity::Info:
			return "info";
		case FeatureGraphDiagnosticSeverity::Warning:
			return "warning";
		case FeatureGraphDiagnosticSeverity::Error:
			return "error";
	}
	return "error";
}

enum class FeatureGraphErrorCode : uint16_t {
	None = 0u,
	InvalidSpec = 1u,
	FeatureLimitExceeded = 2u,
	SymbolLimitExceeded = 3u,
	BindingLimitExceeded = 4u,
	DuplicateFeatureRegistration = 5u,
	MissingFeatureDependency = 6u,
	CircularFeatureDependency = 7u,
	MissingRequiredSymbol = 8u,
	DeclaredSymbolMissingInSource = 9u,
	DuplicateExportedSymbolOdr = 10u,
	BufferSlotCollision = 11u,
	TextureSlotCollision = 12u,
	FunctionConstantSlotCollision = 13u,
	MissingRequiredConfigKey = 14u,
	ConfigParseOrTypeError = 15u,
	AbiStrideMismatch = 16u,
	MissingRequiredFramework = 17u,
	MetalCompileError = 18u,
	MetalDynamicLibraryError = 19u,
	MetalPipelineError = 20u,
	HeaderHygieneViolation = 21u,
};

[[nodiscard]] constexpr std::string_view featureGraphErrorCodeName( FeatureGraphErrorCode code ) noexcept {
	switch ( code ) {
		case FeatureGraphErrorCode::None:
			return "FSG_OK";
		case FeatureGraphErrorCode::InvalidSpec:
			return "FSG_INVALID_SPEC";
		case FeatureGraphErrorCode::FeatureLimitExceeded:
			return "FSG_FEATURE_LIMIT_EXCEEDED";
		case FeatureGraphErrorCode::SymbolLimitExceeded:
			return "FSG_SYMBOL_LIMIT_EXCEEDED";
		case FeatureGraphErrorCode::BindingLimitExceeded:
			return "FSG_BINDING_LIMIT_EXCEEDED";
		case FeatureGraphErrorCode::DuplicateFeatureRegistration:
			return "FSG_DUPLICATE_FEATURE";
		case FeatureGraphErrorCode::MissingFeatureDependency:
			return "FSG_MISSING_FEATURE";
		case FeatureGraphErrorCode::CircularFeatureDependency:
			return "FSG_CIRCULAR_DEPENDENCY";
		case FeatureGraphErrorCode::MissingRequiredSymbol:
			return "FSG_MISSING_SYMBOL";
		case FeatureGraphErrorCode::DeclaredSymbolMissingInSource:
			return "FSG_DELETED_SYMBOL_BODY";
		case FeatureGraphErrorCode::DuplicateExportedSymbolOdr:
			return "FSG_DUPLICATE_SYMBOL_ODR";
		case FeatureGraphErrorCode::BufferSlotCollision:
			return "FSG_BUFFER_SLOT_COLLISION";
		case FeatureGraphErrorCode::TextureSlotCollision:
			return "FSG_TEXTURE_SLOT_COLLISION";
		case FeatureGraphErrorCode::FunctionConstantSlotCollision:
			return "FSG_FUNCTION_CONSTANT_COLLISION";
		case FeatureGraphErrorCode::MissingRequiredConfigKey:
			return "FSG_MISSING_CONFIG_KEY";
		case FeatureGraphErrorCode::ConfigParseOrTypeError:
			return "FSG_CONFIG_PARSE_ERROR";
		case FeatureGraphErrorCode::AbiStrideMismatch:
			return "FSG_ABI_STRIDE_MISMATCH";
		case FeatureGraphErrorCode::MissingRequiredFramework:
			return "FSG_MISSING_FRAMEWORK";
		case FeatureGraphErrorCode::MetalCompileError:
			return "FSG_METAL_COMPILE_ERROR";
		case FeatureGraphErrorCode::MetalDynamicLibraryError:
			return "FSG_METAL_DYLIB_ERROR";
		case FeatureGraphErrorCode::MetalPipelineError:
			return "FSG_METAL_PIPELINE_ERROR";
		case FeatureGraphErrorCode::HeaderHygieneViolation:
			return "FSG_HEADER_HYGIENE";
	}
	return "FSG_UNKNOWN";
}

struct FeatureGraphDiagnostic {
	FeatureGraphDiagnosticSeverity severity = FeatureGraphDiagnosticSeverity::Error;
	FeatureGraphErrorCode code = FeatureGraphErrorCode::None;
	std::string feature{};
	std::vector<std::string> dependentFeatures{};
	std::string file{};
	uint32_t line = 0u;
	uint32_t column = 0u;
	std::string symbol{};
	std::string rawMessage{};
	std::string fixHint{};
	uint32_t collapsedCascadeCount = 0u;
	uint32_t generatedLine = 0u;

	[[nodiscard]] bool operator==( const FeatureGraphDiagnostic& ) const = default;
};

struct FeatureGraphDiagnosticReport {
	std::vector<FeatureGraphDiagnostic> diagnostics{};
	uint32_t totalRawCount = 0u;
	uint32_t deduplicatedCount = 0u;
	bool truncatedByMaxDiagnostics = false;
	bool disabledBypass = false;

	[[nodiscard]] bool empty() const noexcept { return diagnostics.empty(); }

	[[nodiscard]] bool hasErrors() const noexcept {
		for ( const auto& d : diagnostics ) {
			if ( d.severity == FeatureGraphDiagnosticSeverity::Error )
				return true;
		}
		return false;
	}

	[[nodiscard]] size_t errorCount() const noexcept {
		size_t n = 0u;
		for ( const auto& d : diagnostics ) {
			if ( d.severity == FeatureGraphDiagnosticSeverity::Error )
				++n;
		}
		return n;
	}
};

// ============================================================================
// Atomic Feature Cartridge Specification
// ============================================================================

enum class FunctionConstantType : uint8_t {
	Bool = 0u,
	Int32 = 1u,
	UInt32 = 2u,
	Float32 = 3u,
};

[[nodiscard]] constexpr std::string_view functionConstantMslTypeName( FunctionConstantType type ) noexcept {
	switch ( type ) {
		case FunctionConstantType::Bool:
			return "bool";
		case FunctionConstantType::Int32:
			return "int";
		case FunctionConstantType::UInt32:
			return "uint";
		case FunctionConstantType::Float32:
			return "float";
	}
	return "bool";
}

using FeatureFunctionConstantValue = std::variant<bool, int32_t, uint32_t, float>;

struct FeatureFunctionConstantSpec {
	std::string name{};
	uint32_t index = 0u;
	FunctionConstantType type = FunctionConstantType::Bool;
	FeatureFunctionConstantValue defaultValue{ std::in_place_type<bool>, false };

	[[nodiscard]] bool operator==( const FeatureFunctionConstantSpec& ) const = default;

	[[nodiscard]] static FeatureFunctionConstantSpec makeBool( std::string nameIn, uint32_t idx,
															   bool defaultVal ) {
		FeatureFunctionConstantSpec spec{};
		spec.name = std::move( nameIn );
		spec.index = idx;
		spec.type = FunctionConstantType::Bool;
		spec.defaultValue = FeatureFunctionConstantValue{ std::in_place_type<bool>, defaultVal };
		return spec;
	}

	[[nodiscard]] static FeatureFunctionConstantSpec makeInt32( std::string nameIn, uint32_t idx,
																int32_t defaultVal ) {
		FeatureFunctionConstantSpec spec{};
		spec.name = std::move( nameIn );
		spec.index = idx;
		spec.type = FunctionConstantType::Int32;
		spec.defaultValue = FeatureFunctionConstantValue{ std::in_place_type<int32_t>, defaultVal };
		return spec;
	}

	[[nodiscard]] static FeatureFunctionConstantSpec makeUInt32( std::string nameIn, uint32_t idx,
																 uint32_t defaultVal ) {
		FeatureFunctionConstantSpec spec{};
		spec.name = std::move( nameIn );
		spec.index = idx;
		spec.type = FunctionConstantType::UInt32;
		spec.defaultValue = FeatureFunctionConstantValue{ std::in_place_type<uint32_t>, defaultVal };
		return spec;
	}

	[[nodiscard]] static FeatureFunctionConstantSpec makeFloat32( std::string nameIn, uint32_t idx,
																  float defaultVal ) {
		FeatureFunctionConstantSpec spec{};
		spec.name = std::move( nameIn );
		spec.index = idx;
		spec.type = FunctionConstantType::Float32;
		spec.defaultValue = FeatureFunctionConstantValue{ std::in_place_type<float>, defaultVal };
		return spec;
	}
};

enum class BindingAccessMode : uint8_t {
	ReadOnly = 0u,
	WriteOnly = 1u,
	ReadWrite = 2u,
	Sample = 3u,
};

[[nodiscard]] constexpr std::string_view bindingAccessModeName( BindingAccessMode mode ) noexcept {
	switch ( mode ) {
		case BindingAccessMode::ReadOnly:
			return "read";
		case BindingAccessMode::WriteOnly:
			return "write";
		case BindingAccessMode::ReadWrite:
			return "read_write";
		case BindingAccessMode::Sample:
			return "sample";
	}
	return "read";
}

struct FeatureBindingSpec {
	uint32_t slotIndex = 0u;
	std::string name{};
	BindingAccessMode accessMode = BindingAccessMode::ReadOnly;
	uint32_t expectedStrideBytes = 0u;
	std::string stageName{};
	std::string structTypeName{};

	[[nodiscard]] bool operator==( const FeatureBindingSpec& ) const = default;
};

struct FeatureCartridgeSpec {
	std::string featureId{};
	std::string displayName{};
	std::string sourceFile{};
	uint32_t sourceLine = 1u;
	std::string category{};
	std::string shaderSource{};
	std::vector<std::string> exportedSymbols{};
	std::vector<std::string> requiredSymbols{};
	std::vector<std::string> dependsOnFeatures{};
	std::vector<FeatureFunctionConstantSpec> functionConstants{};
	std::string configModulePath{};
	std::vector<std::string> requiredConfigKeys{};
	std::vector<FeatureBindingSpec> bufferBindings{};
	std::vector<FeatureBindingSpec> textureBindings{};
	std::string renderStageName{};
	std::vector<std::string> physicalFieldBusPorts{};
	std::vector<std::string> requiredFrameworks{};
	std::string podAbiStructName{};
	uint32_t podAbiSizeBytes = 0u;
	bool exportAsDynamicLibrary = false;
	std::string dynamicLibraryDecls{};

	[[nodiscard]] bool operator==( const FeatureCartridgeSpec& ) const = default;
};

// ============================================================================
// Validation Environment (Configs, Host POD ABI Strides, Available Frameworks)
// ============================================================================

struct FeatureValidationEnvironment {
	std::filesystem::path configRoot{};
	std::unordered_map<std::string, std::string> inlineConfigJsonByModule{};
	std::unordered_map<std::string, uint32_t> hostAbiStructSizes{};
	std::unordered_set<std::string> availableFrameworks{};
	std::vector<std::string> compilerFlags{};
	bool enforceConfigKeys = true;
	bool enforceAbiStrides = true;
	bool enforceFrameworks = false;
};

// ============================================================================
// Bidirectional #line SourceMap & Resolved Bundle Contracts
// ============================================================================

struct SourceMapEntry {
	uint32_t generatedLine = 0u; // 1-based line in composed Metal source
	std::string featureId{};
	std::string originalFile{};
	uint32_t originalLine = 0u; // 1-based line in original feature source
	std::string symbolHint{};

	[[nodiscard]] bool operator==( const SourceMapEntry& ) const = default;
};

struct SourceMap {
	std::string virtualGeneratedFile{};
	std::vector<SourceMapEntry> entries{};

	[[nodiscard]] const SourceMapEntry* mapGeneratedLine( uint32_t generatedLine ) const noexcept {
		if ( generatedLine == 0u || entries.empty() )
			return nullptr;
		const auto it = std::lower_bound(
			entries.begin(), entries.end(), generatedLine,
			[]( const SourceMapEntry& e, uint32_t target ) { return e.generatedLine < target; } );
		if ( it != entries.end() && it->generatedLine == generatedLine )
			return &*it;
		if ( it != entries.begin() ) {
			const auto prev = std::prev( it );
			if ( prev->generatedLine <= generatedLine )
				return &*prev;
		}
		return nullptr;
	}

	[[nodiscard]] const SourceMapEntry* findByOriginalLocation( std::string_view originalFile,
																uint32_t originalLine ) const noexcept {
		const SourceMapEntry* nearestInFile = nullptr;
		uint32_t nearestDelta = std::numeric_limits<uint32_t>::max();
		for ( const auto& e : entries ) {
			if ( e.originalFile != originalFile )
				continue;
			if ( e.originalLine == originalLine )
				return &e;
			const uint32_t delta =
				( e.originalLine > originalLine ) ? ( e.originalLine - originalLine ) : ( originalLine - e.originalLine );
			if ( delta < nearestDelta ) {
				nearestDelta = delta;
				nearestInFile = &e;
			}
		}
		return nearestInFile;
	}

	[[nodiscard]] uint32_t mapOriginalLocation( std::string_view originalFile,
												uint32_t originalLine ) const noexcept {
		for ( const auto& e : entries ) {
			if ( e.originalFile == originalFile && e.originalLine == originalLine )
				return e.generatedLine;
		}
		return 0u;
	}

	[[nodiscard]] uint32_t mapFeatureLine( std::string_view featureId, uint32_t originalLine ) const noexcept {
		for ( const auto& e : entries ) {
			if ( e.featureId == featureId && e.originalLine == originalLine )
				return e.generatedLine;
		}
		return 0u;
	}
};

struct ResolvedBindingEntry {
	std::string featureId{};
	std::string stageName{};
	uint32_t slotIndex = 0u;
	std::string name{};
	BindingAccessMode accessMode = BindingAccessMode::ReadOnly;
	uint32_t expectedStrideBytes = 0u;
	std::string structTypeName{};
	bool isTexture = false;

	[[nodiscard]] bool operator==( const ResolvedBindingEntry& ) const = default;
};

struct ResolvedFunctionConstant {
	std::string featureId{};
	FeatureFunctionConstantSpec spec{};

	[[nodiscard]] bool operator==( const ResolvedFunctionConstant& ) const = default;
};

struct ResolvedFeatureBundle {
	std::vector<std::string> requestedFeatures{};
	std::vector<std::string> resolvedTopoOrder{};
	std::unordered_map<std::string, std::vector<std::string>> reverseDependents{};
	std::unordered_map<std::string, std::string> symbolToOwnerFeature{};
	std::unordered_map<std::string, std::pair<std::string, uint32_t>> featureOrigins{};
	std::string composedMetalSource{};
	std::string dynamicLibrarySource{};
	std::string entryPointLinkSource{};
	SourceMap sourceMap{};
	Digest256 bundleActionKey{};
	uint64_t bundleActionKey64 = 0ull;
	std::vector<std::string> requiredFrameworks{};
	std::vector<std::pair<std::string, std::string>> requiredConfigKeys{};
	std::vector<ResolvedFunctionConstant> activeFunctionConstants{};
	std::vector<ResolvedBindingEntry> bindingManifest{};
	std::vector<std::string> physicalFieldBusPorts{};
	double resolveElapsedMs = 0.0;
	bool disabledBypass = false;
};

using FeatureResolveResult = engine::fx::Result<ResolvedFeatureBundle, FeatureGraphDiagnosticReport>;

// ============================================================================
// Tri-Mode Header Hygiene & ODR Pre-Flight Contracts
// ============================================================================

enum class HeaderHygieneKind : uint8_t {
	DuplicateSiblingHelperSymbol = 0u,
	Cpp17NestedNamespaceInMslHeader = 1u,
	UnguardedObjcInCppHeader = 2u,
	SigemptysetMacroTrap = 3u,
	ForbiddenOslShaderNodeScript = 4u,
};

[[nodiscard]] constexpr std::string_view headerHygieneKindName( HeaderHygieneKind kind ) noexcept {
	switch ( kind ) {
		case HeaderHygieneKind::DuplicateSiblingHelperSymbol:
			return "duplicate_sibling_helper_symbol";
		case HeaderHygieneKind::Cpp17NestedNamespaceInMslHeader:
			return "cpp17_nested_namespace_in_msl_header";
		case HeaderHygieneKind::UnguardedObjcInCppHeader:
			return "unguarded_objc_in_cpp_header";
		case HeaderHygieneKind::SigemptysetMacroTrap:
			return "sigemptyset_macro_trap";
		case HeaderHygieneKind::ForbiddenOslShaderNodeScript:
			return "forbidden_osl_shader_node_script";
	}
	return "unknown";
}

struct HeaderHygieneInput {
	std::string filePath{};
	std::string content{};
	bool isMslSharedHeader = false;
};

struct HeaderHygieneFinding {
	HeaderHygieneKind kind = HeaderHygieneKind::DuplicateSiblingHelperSymbol;
	std::string file{};
	uint32_t line = 0u;
	uint32_t column = 0u;
	std::string secondaryFile{};
	uint32_t secondaryLine = 0u;
	std::string symbol{};
	std::string message{};
	std::string fixHint{};

	[[nodiscard]] bool operator==( const HeaderHygieneFinding& ) const = default;
};

struct HeaderHygieneReport {
	std::vector<HeaderHygieneFinding> findings{};
	uint32_t filesScanned = 0u;
	double elapsedMs = 0.0;
	bool disabledBypass = false;

	[[nodiscard]] bool clean() const noexcept { return findings.empty(); }

	[[nodiscard]] FeatureGraphDiagnosticReport toDiagnostics() const {
		FeatureGraphDiagnosticReport rep{};
		rep.disabledBypass = disabledBypass;
		rep.totalRawCount = static_cast<uint32_t>( findings.size() );
		rep.diagnostics.reserve( findings.size() );
		for ( const auto& f : findings ) {
			FeatureGraphDiagnostic d{};
			d.severity = FeatureGraphDiagnosticSeverity::Error;
			d.code = FeatureGraphErrorCode::HeaderHygieneViolation;
			d.feature = std::string( headerHygieneKindName( f.kind ) );
			if ( !f.secondaryFile.empty() ) {
				d.dependentFeatures.push_back( f.secondaryFile + ":" + std::to_string( f.secondaryLine ) );
			}
			d.file = f.file;
			d.line = f.line;
			d.column = f.column;
			d.symbol = f.symbol;
			d.rawMessage = f.message;
			d.fixHint = f.fixHint;
			rep.diagnostics.push_back( std::move( d ) );
		}
		return rep;
	}
};

// ============================================================================
// Strict Mirrored Engine-Only Config Schema (Build/FeatureShaderGraph)
// ============================================================================

struct FeatureShaderGraphConfig {
	uint32_t schemaVersion = 1u;
	bool enabled = true;
	uint32_t maxFeatures = 256u;
	uint32_t maxSymbolsPerFeature = 128u;
	uint32_t maxBindingsPerFeature = 64u;
	bool enableSourceMapLineDirectives = true;
	bool enableFunctionConstantSpecialization = true;
	bool enableDynamicLibraryLinking = true;
	bool deduplicateCascadedDiagnostics = true;
	bool strictSymbolBodyVerification = true;
	bool strictSlotCollisionCheck = true;
	uint32_t maxDiagnosticsEmitted = 64u;

	[[nodiscard]] bool operator==( const FeatureShaderGraphConfig& ) const noexcept = default;

	[[nodiscard]] static engine::core::ConfigResult<FeatureShaderGraphConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		FeatureShaderGraphConfig cfg{};
		cfg.schemaVersion = r.requireSchemaVersion( 1u );
		cfg.enabled = r.requireBool( "enabled" );
		cfg.maxFeatures = r.requireUintAtLeast( "max_features", 1u );
		cfg.maxSymbolsPerFeature = r.requireUintAtLeast( "max_symbols_per_feature", 1u );
		cfg.maxBindingsPerFeature = r.requireUintAtLeast( "max_bindings_per_feature", 1u );
		cfg.enableSourceMapLineDirectives = r.requireBool( "enable_source_map_line_directives" );
		cfg.enableFunctionConstantSpecialization = r.requireBool( "enable_function_constant_specialization" );
		cfg.enableDynamicLibraryLinking = r.requireBool( "enable_dynamic_library_linking" );
		cfg.deduplicateCascadedDiagnostics = r.requireBool( "deduplicate_cascaded_diagnostics" );
		cfg.strictSymbolBodyVerification = r.requireBool( "strict_symbol_body_verification" );
		cfg.strictSlotCollisionCheck = r.requireBool( "strict_slot_collision_check" );
		cfg.maxDiagnosticsEmitted = r.requireUintAtLeast( "max_diagnostics_emitted", 1u );

		if ( auto st = r.finishStrict(); !st )
			return engine::core::configErr<FeatureShaderGraphConfig>( std::move( st ).error() );
		return engine::core::configOk<FeatureShaderGraphConfig>( std::move( cfg ) );
	}

	[[nodiscard]] static engine::core::ConfigResult<const FeatureShaderGraphConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<FeatureShaderGraphConfig>( "Build/FeatureShaderGraph" );
	}
};

} // namespace engine::build
