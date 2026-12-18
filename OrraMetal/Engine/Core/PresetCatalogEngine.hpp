#pragma once
#ifndef ORRA_ENGINE_CORE_PRESET_CATALOG_ENGINE_HPP_INCLUDED
#define ORRA_ENGINE_CORE_PRESET_CATALOG_ENGINE_HPP_INCLUDED

// Pure C++20 Header-Only Full Preset Catalog Engine (`engine::core::presets`).
//
// Native sub-15ms formalization of OrraMetal's preset discovery, fuzzy search,
// inspection, statistics, strict catalog/directory validation, multi-layer
// stack merging with leaf-key conflict detection + materialization/export,
// exact leaf-level preset diffing, and 7-axis combinatorial recipe composer.
//
// Zero external dependencies, zero Objective-C/Metal coupling, 100% Engine-generic.
// Built directly on `Engine/Core/Config.hpp` and `Engine/Core/PresetLibrary.hpp`.

#include "Engine/Core/Config.hpp"
#include "Engine/Core/PresetCatalogEngine.h"
#include "Engine/Core/PresetLibrary.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cctype>
#include <charconv>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <limits>
#include <map>
#include <memory>
#include <optional>
#include <random>
#include <set>
#include <span>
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
#include <unistd.h>
#endif

namespace engine::core::presets {

// ============================================================================
// Mirrored Config Schema (`Engine/Config/Core/preset_catalog_engine_config.json`)
// ============================================================================

struct PresetCatalogEngineConfig {
	uint32_t schemaVersion = 1u;
	bool enabled = true;
	std::string defaultPresetsRelativeDir = "Engine/Presets";
	std::string defaultConfigRelativeDir = "Engine/Config";
	std::string manifestFilename = "preset_manifest.json";
	std::string catalogFileSuffix = ".preset_catalog.json";
	uint32_t expectedManifestSchemaVersion = 1u;
	uint32_t maxDiscoveryDepth = 8u;
	uint32_t maxStackDepth = 32u;
	uint32_t maxPresetsDiscovered = 16384u;
	uint32_t maxSearchResults = 200u;
	uint32_t maxComposeRecipes = 256u;
	uint32_t defaultComposeSeed = 42u;
	float fuzzyMinSimilarityRatio = 0.58f;
	bool allowNumericIntToDoubleWidening = true;
	bool checkDuplicateOverrideSignatures = true;
	uint32_t parallelWorkerThreads = 8u;

	[[nodiscard]] static engine::core::ConfigResult<PresetCatalogEngineConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		PresetCatalogEngineConfig cfg{};
		cfg.schemaVersion = r.requireSchemaVersion( 1u );
		cfg.enabled = r.requireBool( "enabled" );
		cfg.defaultPresetsRelativeDir = r.requireString( "default_presets_relative_dir", false );
		cfg.defaultConfigRelativeDir = r.requireString( "default_config_relative_dir", false );
		cfg.manifestFilename = r.requireString( "manifest_filename", false );
		cfg.catalogFileSuffix = r.requireString( "catalog_file_suffix", false );
		cfg.expectedManifestSchemaVersion = r.requireUint( "expected_manifest_schema_version", 1u, 1024u );
		cfg.maxDiscoveryDepth = r.requireUint( "max_discovery_depth", 1u, 64u );
		cfg.maxStackDepth = r.requireUint( "max_stack_depth", 1u, 1024u );
		cfg.maxPresetsDiscovered = r.requireUint( "max_presets_discovered", 1u, 1048576u );
		cfg.maxSearchResults = r.requireUint( "max_search_results", 1u, 65536u );
		cfg.maxComposeRecipes = r.requireUint( "max_compose_recipes", 1u, 65536u );
		cfg.defaultComposeSeed = r.requireUint( "default_compose_seed", 0u, 2147483647u );
		cfg.fuzzyMinSimilarityRatio = r.requireFloat( "fuzzy_min_similarity_ratio", 0.0f, 1.0f );
		cfg.allowNumericIntToDoubleWidening = r.requireBool( "allow_numeric_int_to_double_widening" );
		cfg.checkDuplicateOverrideSignatures = r.requireBool( "check_duplicate_override_signatures" );
		cfg.parallelWorkerThreads = r.requireUint( "parallel_worker_threads", 1u, 64u );
		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<PresetCatalogEngineConfig>( std::move( st ).error() );
		}
		return engine::core::configOk<PresetCatalogEngineConfig>( std::move( cfg ) );
	}

	[[nodiscard]] static engine::core::ConfigResult<const PresetCatalogEngineConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<PresetCatalogEngineConfig>( "Core/PresetCatalogEngine" );
	}
};

// ============================================================================
// Rich Catalog, Search, Inspect, Validation, Stack, Diff & Compose Types
// ============================================================================

struct PresetTradeoffs {
	std::string cpuImpact{};
	std::string gpuImpact{};
	std::string memoryImpact{};
	std::string notes{};

	[[nodiscard]] bool empty() const noexcept {
		return cpuImpact.empty() && gpuImpact.empty() && memoryImpact.empty() && notes.empty();
	}
};

struct PresetEntry {
	std::string id{};
	std::string category{};
	std::string domain{};
	std::string title{};
	std::string summary{};
	uint32_t recommendedStackLayer = 5u;
	std::string recommendedStackLayerLabel{ "Subsystem Override" };
	std::vector<std::string> tags{};
	std::vector<std::string> overriddenModules{};
	PresetTradeoffs tradeoffs{};
	std::string targetHardware{};
	std::string memoryBudgetNote{};
	std::string frameBudgetNote{};
	std::filesystem::path directory{};
	std::filesystem::path manifestPath{};
	std::string relDir{};
	bool isCatalog = false;
	std::string catalogId{};
	std::shared_ptr<const engine::core::CatalogOverrideList> inlineOverrides{};

	[[nodiscard]] PresetSourceKind sourceKind() const noexcept {
		return isCatalog ? PresetSourceKind::Catalog : PresetSourceKind::Directory;
	}

	[[nodiscard]] std::string sourceRel( const std::filesystem::path& baseRoot ) const {
		std::error_code ec;
		if ( isCatalog ) {
			std::filesystem::path rel = std::filesystem::relative( manifestPath, baseRoot, ec );
			std::string base = ( !ec && !rel.empty() ) ? rel.generic_string() : manifestPath.generic_string();
			return base + "#" + id;
		}
		std::filesystem::path rel = std::filesystem::relative( directory, baseRoot, ec );
		return ( !ec && !rel.empty() ) ? rel.generic_string() : directory.generic_string();
	}
};

struct PresetFilterQuery {
	std::string category{};
	std::string domain{};
	std::string catalog{};
	std::string tag{};
	std::vector<std::string> tags{};
	std::string search{};
	size_t limit = 0u;
};

struct PresetSearchHit {
	size_t presetIndex = 0u;
	std::string id{};
	double score = 0.0;
	std::string title{};
	std::string summary{};
	std::string category{};
	std::string domain{};
	uint32_t stackLayer = 5u;
	std::string stackLayerLabel{};
	std::vector<std::string> tags{};
	std::vector<std::string> overriddenModules{};
	std::string sourceRel{};
	bool isCatalog = false;
};

struct PresetSearchReport {
	std::string query{};
	size_t totalPresets = 0u;
	size_t totalMatches = 0u;
	std::vector<PresetSearchHit> hits{};
	double elapsedMs = 0.0;
};

struct PresetLeafInspectEntry {
	std::string key{};
	std::string baseJson{};
	std::string presetJson{};
	bool hasBase = false;
	bool changed = false;
};

struct PresetModuleInspect {
	std::string moduleRel{};
	std::vector<PresetLeafInspectEntry> entries{};
};

struct PresetInspectReport {
	PresetEntry entry{};
	std::string sourceRel{};
	std::vector<PresetModuleInspect> modules{};
	size_t totalLeafKeys = 0u;
	size_t changedLeafKeys = 0u;
	std::string reportJson{};
};

struct PresetCatalogStats {
	PresetCatalogCountsPod counts{};
	std::map<std::string, size_t> byCategory{};
	std::map<std::string, size_t> byCatalog{};
	std::map<std::string, size_t> byDomain{};
	std::map<uint32_t, size_t> byStackLayer{};
	std::vector<std::pair<std::string, size_t>> topTags{};
	std::map<std::string, size_t> modulesTouched{};
	std::string reportJson{};
};

struct PresetValidationError {
	std::string filePath{};
	std::string keyPath{};
	PresetValidationCode code = PresetValidationCode::ParseError;
	std::string message{};
	uint32_t line = 0u;
	uint32_t column = 0u;

	[[nodiscard]] std::string format() const {
		std::ostringstream oss;
		oss << '[' << presetValidationCodeName( code ) << "] " << filePath;
		if ( !keyPath.empty() ) {
			oss << " :: " << keyPath;
		}
		if ( line > 0u ) {
			oss << " (line " << line;
			if ( column > 0u ) {
				oss << ':' << column;
			}
			oss << ')';
		}
		oss << " — " << message;
		return oss.str();
	}
};

struct PresetValidationReport {
	std::string targetLabel{};
	PresetValidationCountsPod counts{};
	std::vector<PresetValidationError> errors{};
	std::string reportJson{};

	[[nodiscard]] bool ok() const noexcept { return errors.empty(); }
};

struct StackLeafWriter {
	uint32_t layerIndex = 0u;
	std::string presetId{};
	std::string valueJson{};
	engine::core::ConfigValueKind valueKind = engine::core::ConfigValueKind::Null;
};

struct StackLeafConflict {
	std::string moduleRel{};
	std::string key{};
	std::string baseJson{};
	bool identicalValues = false;
	std::vector<StackLeafWriter> writers{};
	uint32_t winnerLayerIndex = 0u;
	std::string winnerPresetId{};
	std::string winnerValueJson{};
};

struct StackEffectiveLeaf {
	std::string moduleRel{};
	std::string key{};
	std::string baseJson{};
	std::string effectiveJson{};
	std::string winnerPresetId{};
};

struct StackMergeOptions {
	std::vector<std::string> presetIds{};
	std::filesystem::path exportDir{};
	bool materializeToDisk = false;
	bool allowShorthandResolution = true;
};

struct StackMergeReport {
	std::vector<std::string> resolvedIds{};
	std::vector<PresetEntry> resolvedEntries{};
	bool containsCatalogPresets = false;
	std::filesystem::path materializedDir{};
	std::vector<std::string> modulesTouched{};
	size_t totalLeafOverrides = 0u;
	std::vector<StackLeafConflict> conflicts{};
	size_t nonIdenticalConflictCount = 0u;
	std::vector<StackEffectiveLeaf> effectiveLeaves{};
	std::map<std::string, std::string> mergedModuleOverlaysJson{};
	std::string envExport{};
	std::string cppExport{};
	std::string reportJson{};
	double elapsedMs = 0.0;
};

struct PresetLeafDiff {
	std::string moduleRel{};
	std::string key{};
	PresetLeafDiffKind kind = PresetLeafDiffKind::Changed;
	std::string baseJson{};
	std::string valueAJson{};
	std::string valueBJson{};
	bool hasBase = false;
};

struct PresetMetadataDiff {
	std::string categoryA{};
	std::string categoryB{};
	bool categorySame = false;
	std::string domainA{};
	std::string domainB{};
	bool domainSame = false;
	uint32_t stackLayerA = 5u;
	uint32_t stackLayerB = 5u;
	bool stackLayerSame = false;
	std::vector<std::string> tagsOnlyInA{};
	std::vector<std::string> tagsOnlyInB{};
	std::vector<std::string> tagsShared{};
};

struct PresetDiffReport {
	PresetEntry presetA{};
	PresetEntry presetB{};
	size_t modulesCompared = 0u;
	size_t changedKeys = 0u;
	size_t onlyInAKeys = 0u;
	size_t onlyInBKeys = 0u;
	size_t identicalOverriddenKeys = 0u;
	PresetMetadataDiff metadataDiff{};
	std::vector<PresetLeafDiff> leafDiffs{};
	std::vector<PresetLeafDiff> identicalLeaves{};
	std::string reportJson{};
	double elapsedMs = 0.0;
};

struct ComposeRecipeOptions {
	std::string perf{};
	std::string genre{};
	std::string camera{};
	std::string color{};
	std::string lighting{};
	std::string world{};
	std::string authoring{};
	bool includeAuthoringAxis = false;
	uint32_t count = 5u;
	uint64_t seed = 42ull;
};

struct ComposedRecipe {
	std::vector<std::string> stack{};
	std::vector<std::string> titles{};
	size_t modulesTouched = 0u;
	size_t leafOverrides = 0u;
	size_t keyOverlaps = 0u;
	std::string cppExport{};
};

struct ComposeRecipeReport {
	std::array<size_t, kComposeAxisCount> axisCounts{};
	std::vector<ComposeAxis> activeAxes{};
	std::vector<ComposeAxis> sampleAxes{};
	uint64_t combinatorialRecipeSpace = 0u;
	bool recipeSpaceSaturated = false;
	uint64_t seed = 42ull;
	std::vector<ComposedRecipe> recipes{};
	std::string reportJson{};
	double elapsedMs = 0.0;
};

// ============================================================================
// Internal Helpers (namespace detail::presets_engine — zero bare-detail leaks)
// ============================================================================

namespace detail::presets_engine {

struct ThreadJoinGuard {
	std::vector<std::thread>& threads;
	~ThreadJoinGuard() noexcept {
		for ( auto& th : threads ) {
			if ( th.joinable() ) {
				th.join();
			}
		}
	}
};

[[nodiscard]] inline std::string toLowerAscii( std::string_view s ) {
	std::string out;
	out.reserve( s.size() );
	for ( const unsigned char ch : s ) {
		out.push_back( static_cast<char>( std::tolower( ch ) ) );
	}
	return out;
}

[[nodiscard]] inline std::string trimAscii( std::string_view s ) {
	size_t b = 0u;
	while ( b < s.size() && std::isspace( static_cast<unsigned char>( s[b] ) ) != 0 ) {
		++b;
	}
	size_t e = s.size();
	while ( e > b && std::isspace( static_cast<unsigned char>( s[e - 1u] ) ) != 0 ) {
		--e;
	}
	return std::string( s.substr( b, e - b ) );
}

[[nodiscard]] inline bool isWhitespaceOnly( std::string_view s ) noexcept {
	for ( const unsigned char ch : s ) {
		if ( std::isspace( ch ) == 0 ) {
			return false;
		}
	}
	return true;
}

[[nodiscard]] inline bool startsWith( std::string_view s, std::string_view prefix ) noexcept {
	return s.size() >= prefix.size() && s.compare( 0u, prefix.size(), prefix ) == 0;
}

[[nodiscard]] inline bool endsWith( std::string_view s, std::string_view suffix ) noexcept {
	return s.size() >= suffix.size() && s.compare( s.size() - suffix.size(), suffix.size(), suffix ) == 0;
}

[[nodiscard]] inline std::string normalizeOverlayRelStr( std::string_view raw ) {
	std::string gen( raw );
	for ( char& ch : gen ) {
		if ( ch == '\\' ) {
			ch = '/';
		}
	}
	if ( startsWith( gen, "OrraMetal/Engine/Config/" ) ) {
		return gen.substr( 24u );
	}
	if ( startsWith( gen, "Engine/Config/" ) ) {
		return gen.substr( 14u );
	}
	if ( startsWith( gen, "OrraMetal/Engine/" ) ) {
		return gen.substr( 17u );
	}
	if ( startsWith( gen, "Engine/" ) ) {
		return gen.substr( 7u );
	}
	return gen;
}

[[nodiscard]] inline std::string relDisplay( const std::filesystem::path& path,
											 const std::filesystem::path& base ) {
	if ( !base.empty() ) {
		std::error_code ec;
		std::filesystem::path rel = std::filesystem::relative( path, base, ec );
		if ( !ec && !rel.empty() ) {
			const std::string s = rel.generic_string();
			if ( !startsWith( s, ".." ) ) {
				return s;
			}
		}
	}
	return path.generic_string();
}

[[nodiscard]] inline std::pair<uint32_t, std::string> inferStackLayerFromValue( const ConfigValue* raw ) {
	if ( raw == nullptr ) {
		return { 5u, std::string( presetStackLayerLabel( 5u ) ) };
	}
	if ( raw->isInt() ) {
		const int64_t v = raw->asInt();
		const uint32_t clamped =
			( v < 0 ) ? 0u : ( ( v > 100 ) ? 100u : static_cast<uint32_t>( v ) );
		return { clamped, std::string( presetStackLayerLabel( clamped ) ) };
	}
	if ( raw->isString() ) {
		const std::string& lbl = raw->asString();
		const std::string low = toLowerAscii( lbl );
		if ( low.find( "perf" ) != std::string::npos || low.find( "hard" ) != std::string::npos ) {
			return { 1u, lbl };
		}
		if ( low.find( "genre" ) != std::string::npos ) {
			return { 2u, lbl };
		}
		if ( low.find( "look" ) != std::string::npos ) {
			return { 3u, lbl };
		}
		if ( low.find( "author" ) != std::string::npos ) {
			return { 4u, lbl };
		}
		return { 5u, lbl };
	}
	return { 5u, std::string( presetStackLayerLabel( 5u ) ) };
}

[[nodiscard]] inline std::string inferDomainFromManifest( const ConfigObject& obj,
														  const std::filesystem::path& relDir ) {
	if ( const ConfigValue* dv = obj.find( "domain" ); dv != nullptr && dv->isString() ) {
		const std::string t = trimAscii( dv->asString() );
		if ( !t.empty() ) {
			return t;
		}
	}
	std::vector<std::string> parts;
	for ( const auto& p : relDir ) {
		const std::string s = p.generic_string();
		if ( !s.empty() && s != "." ) {
			parts.push_back( s );
		}
	}
	if ( parts.size() >= 3u && parts[0] == "Packs" ) {
		return parts[2];
	}
	if ( parts.size() >= 2u && parts[0] == "Subsystems" ) {
		return parts[1];
	}
	if ( !parts.empty() ) {
		return parts[0];
	}
	return {};
}

inline void appendDoubleJson( std::string& out, double d ) {
	if ( !std::isfinite( d ) ) {
		out.append( "null" );
		return;
	}
	if ( d == 0.0 ) {
		out.append( "0.0" );
		return;
	}
	std::array<char, 64> buf{};
	auto [ptr, ec] = std::to_chars( buf.data(), buf.data() + buf.size(), d, std::chars_format::general );
	if ( ec != std::errc{} ) {
		out.append( "0.0" );
		return;
	}
	const std::string_view tok( buf.data(), static_cast<size_t>( ptr - buf.data() ) );
	out.append( tok );
	if ( tok.find_first_of( ".eE" ) == std::string_view::npos ) {
		out.append( ".0" );
	}
}

inline void appendInt64Json( std::string& out, int64_t v ) {
	std::array<char, 32> buf{};
	auto [ptr, ec] = std::to_chars( buf.data(), buf.data() + buf.size(), v );
	if ( ec == std::errc{} ) {
		out.append( buf.data(), static_cast<size_t>( ptr - buf.data() ) );
	} else {
		out.push_back( '0' );
	}
}

inline void appendUint64Json( std::string& out, uint64_t v ) {
	std::array<char, 32> buf{};
	auto [ptr, ec] = std::to_chars( buf.data(), buf.data() + buf.size(), v );
	if ( ec == std::errc{} ) {
		out.append( buf.data(), static_cast<size_t>( ptr - buf.data() ) );
	} else {
		out.push_back( '0' );
	}
}

inline void serializeCanonicalSortedInto( std::string& out, const ConfigValue& val, uint32_t depth ) {
	if ( depth > kMaxPresetCatalogJsonDepth ) {
		out.append( "null" );
		return;
	}
	switch ( val.kind() ) {
		case ConfigValueKind::Null:
			out.append( "null" );
			return;
		case ConfigValueKind::Bool:
			out.append( val.asBool() ? "true" : "false" );
			return;
		case ConfigValueKind::Int:
			appendInt64Json( out, val.asInt() );
			return;
		case ConfigValueKind::Double:
			appendDoubleJson( out, val.asNumber() );
			return;
		case ConfigValueKind::String:
			engine::core::detail::appendJsonEscapedString( out, val.asString() );
			return;
		case ConfigValueKind::Array: {
			const ConfigArray& arr = val.asArray();
			out.push_back( '[' );
			for ( size_t i = 0u; i < arr.size(); ++i ) {
				if ( i > 0u ) {
					out.push_back( ',' );
				}
				serializeCanonicalSortedInto( out, arr[i], depth + 1u );
			}
			out.push_back( ']' );
			return;
		}
		case ConfigValueKind::Object: {
			const ConfigObject& obj = val.asObject();
			std::vector<size_t> order( obj.size() );
			for ( size_t i = 0u; i < obj.size(); ++i ) {
				order[i] = i;
			}
			std::sort( order.begin(), order.end(), [&]( size_t a, size_t b ) {
				return obj.memberAt( a ).key < obj.memberAt( b ).key;
			} );
			out.push_back( '{' );
			for ( size_t i = 0u; i < order.size(); ++i ) {
				if ( i > 0u ) {
					out.push_back( ',' );
				}
				const ConfigMember& m = obj.memberAt( order[i] );
				engine::core::detail::appendJsonEscapedString( out, m.key );
				out.push_back( ':' );
				serializeCanonicalSortedInto( out, m.value, depth + 1u );
			}
			out.push_back( '}' );
			return;
		}
	}
}

[[nodiscard]] inline std::string serializeValueCompact( const ConfigValue& val ) {
	std::string out;
	out.reserve( 64u );
	serializeCanonicalSortedInto( out, val, 0u );
	return out;
}

inline void serializePrettyInto( std::string& out, const ConfigValue& val, uint32_t indent, uint32_t depth ) {
	if ( depth > kMaxPresetCatalogJsonDepth ) {
		out.append( "null" );
		return;
	}
	switch ( val.kind() ) {
		case ConfigValueKind::Null:
			out.append( "null" );
			return;
		case ConfigValueKind::Bool:
			out.append( val.asBool() ? "true" : "false" );
			return;
		case ConfigValueKind::Int:
			appendInt64Json( out, val.asInt() );
			return;
		case ConfigValueKind::Double:
			appendDoubleJson( out, val.asNumber() );
			return;
		case ConfigValueKind::String:
			engine::core::detail::appendJsonEscapedString( out, val.asString() );
			return;
		case ConfigValueKind::Array: {
			const ConfigArray& arr = val.asArray();
			if ( arr.empty() ) {
				out.append( "[]" );
				return;
			}
			out.append( "[\n" );
			for ( size_t i = 0u; i < arr.size(); ++i ) {
				out.append( static_cast<size_t>( indent + 2u ), ' ' );
				serializePrettyInto( out, arr[i], indent + 2u, depth + 1u );
				if ( i + 1u < arr.size() ) {
					out.push_back( ',' );
				}
				out.push_back( '\n' );
			}
			out.append( static_cast<size_t>( indent ), ' ' );
			out.push_back( ']' );
			return;
		}
		case ConfigValueKind::Object: {
			const ConfigObject& obj = val.asObject();
			if ( obj.empty() ) {
				out.append( "{}" );
				return;
			}
			out.append( "{\n" );
			for ( size_t i = 0u; i < obj.size(); ++i ) {
				const ConfigMember& m = obj.memberAt( i );
				out.append( static_cast<size_t>( indent + 2u ), ' ' );
				engine::core::detail::appendJsonEscapedString( out, m.key );
				out.append( ": " );
				serializePrettyInto( out, m.value, indent + 2u, depth + 1u );
				if ( i + 1u < obj.size() ) {
					out.push_back( ',' );
				}
				out.push_back( '\n' );
			}
			out.append( static_cast<size_t>( indent ), ' ' );
			out.push_back( '}' );
			return;
		}
	}
}

[[nodiscard]] inline std::string serializeObjectPretty( const ConfigObject& obj ) {
	std::string out;
	out.reserve( 256u );
	if ( obj.empty() ) {
		return "{}\n";
	}
	out.append( "{\n" );
	for ( size_t i = 0u; i < obj.size(); ++i ) {
		const ConfigMember& m = obj.memberAt( i );
		out.append( "  " );
		engine::core::detail::appendJsonEscapedString( out, m.key );
		out.append( ": " );
		serializePrettyInto( out, m.value, 2u, 1u );
		if ( i + 1u < obj.size() ) {
			out.push_back( ',' );
		}
		out.push_back( '\n' );
	}
	out.append( "}\n" );
	return out;
}

[[nodiscard]] inline bool configValuesStrictlyEqual( const ConfigValue& a, const ConfigValue& b ) noexcept {
	if ( a.kind() != b.kind() ) {
		return false;
	}
	switch ( a.kind() ) {
		case ConfigValueKind::Null:
			return true;
		case ConfigValueKind::Bool:
			return a.asBool() == b.asBool();
		case ConfigValueKind::Int:
			return a.asInt() == b.asInt();
		case ConfigValueKind::Double:
			return a.asNumber() == b.asNumber();
		case ConfigValueKind::String:
			return a.asString() == b.asString();
		case ConfigValueKind::Array: {
			const ConfigArray& aa = a.asArray();
			const ConfigArray& ba = b.asArray();
			if ( aa.size() != ba.size() ) {
				return false;
			}
			for ( size_t i = 0u; i < aa.size(); ++i ) {
				if ( !configValuesStrictlyEqual( aa[i], ba[i] ) ) {
					return false;
				}
			}
			return true;
		}
		case ConfigValueKind::Object: {
			const ConfigObject& ao = a.asObject();
			const ConfigObject& bo = b.asObject();
			if ( ao.size() != bo.size() ) {
				return false;
			}
			for ( size_t i = 0u; i < ao.size(); ++i ) {
				const ConfigMember& m = ao.memberAt( i );
				const ConfigValue* bv = bo.find( m.key );
				if ( bv == nullptr || !configValuesStrictlyEqual( m.value, *bv ) ) {
					return false;
				}
			}
			return true;
		}
	}
	return false;
}

inline void flattenLeavesImpl( const ConfigObject& obj, std::string_view prefix,
							   std::vector<std::pair<std::string, const ConfigValue*>>& out ) {
	for ( size_t i = 0u; i < obj.size(); ++i ) {
		const ConfigMember& m = obj.memberAt( i );
		const std::string path = engine::core::detail::joinConfigKeyPath( prefix, m.key );
		if ( m.value.isObject() ) {
			flattenLeavesImpl( m.value.asObject(), path, out );
		} else {
			out.emplace_back( path, &m.value );
		}
	}
}

[[nodiscard]] inline std::vector<std::pair<std::string, const ConfigValue*>>
flattenLeavesSorted( const ConfigObject& obj ) {
	std::vector<std::pair<std::string, const ConfigValue*>> out;
	flattenLeavesImpl( obj, {}, out );
	std::sort( out.begin(), out.end(),
			   []( const auto& a, const auto& b ) { return a.first < b.first; } );
	return out;
}

[[nodiscard]] inline size_t countLeavesRecursive( const ConfigObject& obj ) noexcept {
	size_t n = 0u;
	for ( size_t i = 0u; i < obj.size(); ++i ) {
		const ConfigMember& m = obj.memberAt( i );
		if ( m.value.isObject() ) {
			n += countLeavesRecursive( m.value.asObject() );
		} else {
			++n;
		}
	}
	return n;
}

[[nodiscard]] inline const ConfigValue* lookupDotPath( const ConfigObject& obj,
													   std::string_view dotPath ) noexcept {
	const ConfigObject* cur = &obj;
	size_t start = 0u;
	while ( start <= dotPath.size() ) {
		const size_t dot = dotPath.find( '.', start );
		const std::string_view part =
			( dot == std::string_view::npos ) ? dotPath.substr( start ) : dotPath.substr( start, dot - start );
		const ConfigValue* v = cur->find( part );
		if ( v == nullptr ) {
			return nullptr;
		}
		if ( dot == std::string_view::npos ) {
			return v;
		}
		if ( !v->isObject() ) {
			return nullptr;
		}
		cur = &v->asObject();
		start = dot + 1u;
	}
	return nullptr;
}

[[nodiscard]] inline std::vector<std::pair<std::string, std::filesystem::path>>
collectStaticOverlayFiles( const std::filesystem::path& directory ) {
	std::vector<std::pair<std::string, std::filesystem::path>> overlays;
	std::error_code ec;
	for ( std::filesystem::recursive_directory_iterator it( directory, ec );
		  !ec && it != std::filesystem::recursive_directory_iterator(); it.increment( ec ) ) {
		const auto& entry = *it;
		const std::string name = entry.path().filename().generic_string();
		if ( name.empty() || name[0] == '.' ) {
			if ( entry.is_directory( ec ) ) {
				it.disable_recursion_pending();
			}
			continue;
		}
		if ( !entry.is_regular_file( ec ) || ec ) {
			continue;
		}
		if ( !endsWith( name, "_config.json" ) ) {
			continue;
		}
		std::filesystem::path rel = std::filesystem::relative( entry.path(), directory, ec );
		if ( ec ) {
			continue;
		}
		overlays.emplace_back( normalizeOverlayRelStr( rel.generic_string() ), entry.path() );
	}
	std::sort( overlays.begin(), overlays.end(),
			   []( const auto& a, const auto& b ) { return a.first < b.first; } );
	return overlays;
}

inline void discoverSourcesRecursive( const std::filesystem::path& cur, uint32_t depth, uint32_t maxDepth,
									  std::string_view manifestFilename, std::string_view catalogSuffix,
									  std::vector<std::filesystem::path>& manifests,
									  std::vector<std::filesystem::path>& catalogs ) {
	if ( depth > maxDepth ) {
		return;
	}
	std::vector<std::filesystem::directory_entry> entries;
	std::error_code ec;
	for ( std::filesystem::directory_iterator it( cur, ec );
		  !ec && it != std::filesystem::directory_iterator(); it.increment( ec ) ) {
		entries.push_back( *it );
	}
	if ( ec ) {
		return;
	}
	std::sort( entries.begin(), entries.end(),
			   []( const std::filesystem::directory_entry& a, const std::filesystem::directory_entry& b ) {
				   return a.path().filename().generic_string() < b.path().filename().generic_string();
			   } );
	for ( const auto& entry : entries ) {
		const std::string name = entry.path().filename().generic_string();
		if ( name.empty() || name[0] == '.' ) {
			continue;
		}
		std::error_code eec;
		if ( entry.is_regular_file( eec ) && !eec ) {
			if ( name == manifestFilename ) {
				manifests.push_back( entry.path() );
			} else if ( endsWith( name, catalogSuffix ) ) {
				catalogs.push_back( entry.path() );
			}
		} else if ( entry.is_directory( eec ) && !eec ) {
			discoverSourcesRecursive( entry.path(), depth + 1u, maxDepth, manifestFilename, catalogSuffix,
									  manifests, catalogs );
		}
	}
}

// CamelCase / alphanumeric word splitter matching `[A-Z]?[a-z]+|[A-Z]+(?=[A-Z][a-z]|\b)|[0-9]+`.
[[nodiscard]] inline std::unordered_set<std::string> splitCamelWordsLower( std::string_view text ) {
	std::unordered_set<std::string> words;
	size_t i = 0u;
	const size_t n = text.size();
	while ( i < n ) {
		const unsigned char c = static_cast<unsigned char>( text[i] );
		if ( std::isdigit( c ) != 0 ) {
			const size_t start = i;
			while ( i < n && std::isdigit( static_cast<unsigned char>( text[i] ) ) != 0 ) {
				++i;
			}
			words.emplace( text.substr( start, i - start ) );
		} else if ( std::isupper( c ) != 0 ) {
			const size_t start = i;
			if ( i + 1u < n && std::islower( static_cast<unsigned char>( text[i + 1u] ) ) != 0 ) {
				++i;
				while ( i < n && std::islower( static_cast<unsigned char>( text[i] ) ) != 0 ) {
					++i;
				}
			} else {
				++i;
				while ( i < n && std::isupper( static_cast<unsigned char>( text[i] ) ) != 0 ) {
					if ( i + 1u < n && std::islower( static_cast<unsigned char>( text[i + 1u] ) ) != 0 ) {
						break;
					}
					++i;
				}
			}
			words.insert( toLowerAscii( text.substr( start, i - start ) ) );
		} else if ( std::islower( c ) != 0 ) {
			const size_t start = i;
			while ( i < n && std::islower( static_cast<unsigned char>( text[i] ) ) != 0 ) {
				++i;
			}
			words.emplace( text.substr( start, i - start ) );
		} else {
			++i;
		}
	}
	return words;
}

// Ratcliff/Obershelp recursive longest-common-substring similarity matching `difflib.SequenceMatcher.ratio()`.
inline size_t sequenceMatchSum( std::string_view a, std::string_view b, uint32_t depth ) noexcept {
	if ( a.empty() || b.empty() || depth > 24u ) {
		return 0u;
	}
	size_t bestLen = 0u;
	size_t bestA = 0u;
	size_t bestB = 0u;
	const size_t na = std::min<size_t>( a.size(), 160u );
	const size_t nb = std::min<size_t>( b.size(), 160u );
	std::vector<uint16_t> prev( nb + 1u, 0u );
	std::vector<uint16_t> curr( nb + 1u, 0u );
	for ( size_t i = 0u; i < na; ++i ) {
		for ( size_t j = 0u; j < nb; ++j ) {
			if ( a[i] == b[j] ) {
				const uint16_t len = static_cast<uint16_t>( prev[j] + 1u );
				curr[j + 1u] = len;
				if ( len > bestLen ) {
					bestLen = len;
					bestA = i + 1u - len;
					bestB = j + 1u - len;
				}
			} else {
				curr[j + 1u] = 0u;
			}
		}
		std::swap( prev, curr );
	}
	if ( bestLen == 0u ) {
		return 0u;
	}
	return bestLen + sequenceMatchSum( a.substr( 0u, bestA ), b.substr( 0u, bestB ), depth + 1u ) +
		   sequenceMatchSum( a.substr( bestA + bestLen ), b.substr( bestB + bestLen ), depth + 1u );
}

[[nodiscard]] inline double sequenceSimilarityRatio( std::string_view a, std::string_view b ) noexcept {
	const size_t total = a.size() + b.size();
	if ( total == 0u ) {
		return 1.0;
	}
	const size_t matches = sequenceMatchSum( a, b, 0u );
	return ( 2.0 * static_cast<double>( matches ) ) / static_cast<double>( total );
}

[[nodiscard]] inline std::vector<std::string> tokenizeQuery( std::string_view q ) {
	std::vector<std::string> tokens;
	std::string cur;
	for ( const unsigned char ch : q ) {
		if ( std::isspace( ch ) != 0 || ch == '/' || ch == '_' || ch == '.' || ch == ':' || ch == ',' ||
			 ch == '-' ) {
			if ( !cur.empty() ) {
				tokens.push_back( std::move( cur ) );
				cur.clear();
			}
		} else {
			cur.push_back( static_cast<char>( std::tolower( ch ) ) );
		}
	}
	if ( !cur.empty() ) {
		tokens.push_back( std::move( cur ) );
	}
	return tokens;
}

[[nodiscard]] inline std::string formatApplyStackCpp( const std::vector<std::string>& presetIds ) {
	std::string out = "if ( auto res = engine::core::PresetLibrary::applyStack({";
	for ( size_t i = 0u; i < presetIds.size(); ++i ) {
		if ( i > 0u ) {
			out.append( ", " );
		}
		engine::core::detail::appendJsonEscapedString( out, presetIds[i] );
	}
	out.append( "}); !res ) { throw std::runtime_error( res.error().format() ); }" );
	return out;
}

[[nodiscard]] inline bool atomicWriteTextFile( const std::filesystem::path& dest, std::string_view content,
											   std::string& errOut ) {
	std::error_code ec;
	std::filesystem::create_directories( dest.parent_path(), ec );
	if ( ec ) {
		errOut = "failed to create parent directory '" + dest.parent_path().string() + "': " + ec.message();
		return false;
	}
	static std::atomic<uint64_t> sTmpSeq{ 0u };
	const uint64_t seq = sTmpSeq.fetch_add( 1u, std::memory_order_relaxed );
#if !defined( _WIN32 )
	const long pid = static_cast<long>( ::getpid() );
#else
	const long pid = 0L;
#endif
	const std::filesystem::path tmp =
		dest.parent_path() /
		( "." + dest.filename().string() + "." + std::to_string( pid ) + "." + std::to_string( seq ) + ".tmp" );
	{
		std::ofstream ofs( tmp, std::ios::binary | std::ios::trunc );
		if ( !ofs ) {
			errOut = "failed to open temp file for writing: " + tmp.string();
			return false;
		}
		ofs.write( content.data(), static_cast<std::streamsize>( content.size() ) );
		ofs.flush();
		if ( !ofs ) {
			errOut = "failed writing temp file: " + tmp.string();
			std::filesystem::remove( tmp, ec );
			return false;
		}
	}
	std::filesystem::rename( tmp, dest, ec );
	if ( ec ) {
		errOut = "failed atomic rename to '" + dest.string() + "': " + ec.message();
		std::filesystem::remove( tmp, ec );
		return false;
	}
	return true;
}

[[nodiscard]] inline size_t auditOverlayObjectCollecting( const ConfigObject& baseObj,
														  const ConfigObject& overlayObj,
														  const std::string& overlayLabel,
														  std::string_view prefix, uint32_t depth,
														  bool allowIntToDouble,
														  std::vector<PresetValidationError>& errors ) {
	if ( depth > kMaxPresetCatalogJsonDepth ) {
		errors.push_back( PresetValidationError{
			overlayLabel,
			std::string( prefix ),
			PresetValidationCode::MaxDepthExceeded,
			"overlay JSON nesting exceeds maximum depth (" + std::to_string( kMaxPresetCatalogJsonDepth ) + ")",
			0u,
			0u,
		} );
		return 0u;
	}

	size_t validatedLeaves = 0u;
	for ( size_t i = 0u; i < overlayObj.size(); ++i ) {
		const ConfigMember& om = overlayObj.memberAt( i );
		const std::string keyPath = engine::core::detail::joinConfigKeyPath( prefix, om.key );

		if ( depth == 0u && om.key == "schema_version" ) {
			if ( !om.value.isInt() ) {
				errors.push_back( PresetValidationError{
					overlayLabel,
					keyPath,
					PresetValidationCode::TypeMismatch,
					"expected integer schema_version, got " +
						std::string( configValueKindName( om.value.kind() ) ),
					om.value.line(),
					om.value.column(),
				} );
				continue;
			}
			const ConfigValue* baseVer = baseObj.find( "schema_version" );
			if ( baseVer == nullptr || !baseVer->isInt() ) {
				errors.push_back( PresetValidationError{
					overlayLabel,
					keyPath,
					PresetValidationCode::SchemaVersionMismatch,
					"base config does not define an integer schema_version",
					om.value.line(),
					om.value.column(),
				} );
				continue;
			}
			if ( baseVer->asInt() != om.value.asInt() ) {
				errors.push_back( PresetValidationError{
					overlayLabel,
					keyPath,
					PresetValidationCode::SchemaVersionMismatch,
					"overlay schema_version " + std::to_string( om.value.asInt() ) +
						" != base schema_version " + std::to_string( baseVer->asInt() ),
					om.value.line(),
					om.value.column(),
				} );
				continue;
			}
			++validatedLeaves;
			continue;
		}

		const ConfigValue* baseVal = baseObj.find( om.key );
		if ( baseVal == nullptr ) {
			errors.push_back( PresetValidationError{
				overlayLabel,
				keyPath,
				PresetValidationCode::UnknownKey,
				"overlay key '" + keyPath + "' does not exist in base Engine/Config file",
				om.keyLine,
				om.keyColumn,
			} );
			continue;
		}

		if ( baseVal->isObject() ) {
			if ( !om.value.isObject() ) {
				errors.push_back( PresetValidationError{
					overlayLabel,
					keyPath,
					PresetValidationCode::TypeMismatch,
					"expected object to match base config, got " +
						std::string( configValueKindName( om.value.kind() ) ),
					om.value.line(),
					om.value.column(),
				} );
				continue;
			}
			validatedLeaves += auditOverlayObjectCollecting( baseVal->asObject(), om.value.asObject(),
															 overlayLabel, keyPath, depth + 1u,
															 allowIntToDouble, errors );
			continue;
		}

		if ( !engine::core::detail::isOverlayKindCompatible( baseVal->kind(), om.value.kind(),
															 allowIntToDouble ) ) {
			errors.push_back( PresetValidationError{
				overlayLabel,
				keyPath,
				PresetValidationCode::TypeMismatch,
				"expected " + std::string( configValueKindName( baseVal->kind() ) ) +
					" to match base config, got " + std::string( configValueKindName( om.value.kind() ) ),
				om.value.line(),
				om.value.column(),
			} );
			continue;
		}

		if ( baseVal->isArray() && om.value.isArray() ) {
			const ConfigArray& baseArr = baseVal->asArray();
			const ConfigArray& ovArr = om.value.asArray();
			if ( !baseArr.empty() && !ovArr.empty() ) {
				const ConfigValueKind firstKind = baseArr[0u].kind();
				bool singleKind = true;
				for ( size_t bi = 1u; bi < baseArr.size(); ++bi ) {
					if ( baseArr[bi].kind() != firstKind ) {
						singleKind = false;
						break;
					}
				}
				if ( singleKind ) {
					for ( size_t oi = 0u; oi < ovArr.size(); ++oi ) {
						const ConfigValue& elem = ovArr[oi];
						const std::string elemPath = engine::core::detail::joinConfigIndexPath( keyPath, oi );
						if ( !engine::core::detail::isOverlayKindCompatible( firstKind, elem.kind(),
																			 allowIntToDouble ) ) {
							errors.push_back( PresetValidationError{
								overlayLabel,
								elemPath,
								PresetValidationCode::TypeMismatch,
								"array element type mismatch: expected " +
									std::string( configValueKindName( firstKind ) ) + ", got " +
									std::string( configValueKindName( elem.kind() ) ),
								elem.line(),
								elem.column(),
							} );
						} else if ( firstKind == ConfigValueKind::Object ) {
							(void)auditOverlayObjectCollecting( baseArr[0u].asObject(), elem.asObject(),
																overlayLabel, elemPath, depth + 1u,
																allowIntToDouble, errors );
						}
					}
				}
			}
		}

		++validatedLeaves;
	}

	return validatedLeaves;
}

struct PreloadedBaseConfig {
	std::optional<ConfigValue> doc{};
	std::string parseError{};
	std::string relDisplayPath{};
};

} // namespace detail::presets_engine

// ============================================================================
// PresetCatalogEngine: High-Speed Native C++20 Catalog Loader & Tooling API
// ============================================================================

class PresetCatalogEngine {
	PresetCatalogEngineConfig cfg_{};
	std::filesystem::path workspaceRoot_{};
	std::filesystem::path presetsRoot_{};
	std::filesystem::path configRoot_{};
	std::vector<PresetEntry> presets_{};
	engine::core::FlatHashMap<uint64_t, uint32_t> idBuckets_{};
	std::vector<uint32_t> idNext_{};
	double lastLoadMs_ = 0.0;
	bool loaded_ = false;

	void rebuildIdIndex() {
		idBuckets_.clear();
		idNext_.assign( presets_.size(), engine::core::kInvalidConfigSlot );
		for ( size_t i = 0u; i < presets_.size(); ++i ) {
			const uint64_t h = engine::core::detail::hashConfigKey64( presets_[i].id );
			uint32_t prev = engine::core::kInvalidConfigSlot;
			if ( const uint32_t* head = idBuckets_.findPtr( h ) ) {
				prev = *head;
			}
			idNext_[i] = prev;
			idBuckets_.insert_or_assign( h, static_cast<uint32_t>( i ) );
		}
	}

	[[nodiscard]] std::optional<size_t> findExactIdIndex( std::string_view presetId ) const noexcept {
		const uint64_t h = engine::core::detail::hashConfigKey64( presetId );
		const uint32_t* head = idBuckets_.findPtr( h );
		if ( head == nullptr ) {
			return std::nullopt;
		}
		uint32_t idx = *head;
		while ( idx != engine::core::kInvalidConfigSlot ) {
			if ( presets_[idx].id == presetId ) {
				return static_cast<size_t>( idx );
			}
			idx = idNext_[idx];
		}
		return std::nullopt;
	}

	void resolveRootsFromHint( const std::filesystem::path& explicitRoot ) {
		std::error_code ec;
		if ( !explicitRoot.empty() ) {
			const std::filesystem::path abs = std::filesystem::weakly_canonical( explicitRoot, ec );
			const std::filesystem::path root = ec ? explicitRoot : abs;
			if ( std::filesystem::is_directory( root / "Engine" / "Presets", ec ) ) {
				workspaceRoot_ = root;
				presetsRoot_ = root / cfg_.defaultPresetsRelativeDir;
				configRoot_ = root / cfg_.defaultConfigRelativeDir;
				return;
			}
			if ( std::filesystem::is_directory( root / "OrraMetal" / "Engine" / "Presets", ec ) ) {
				workspaceRoot_ = root / "OrraMetal";
				presetsRoot_ = workspaceRoot_ / cfg_.defaultPresetsRelativeDir;
				configRoot_ = workspaceRoot_ / cfg_.defaultConfigRelativeDir;
				return;
			}
			if ( root.filename() == "Engine" && std::filesystem::is_directory( root / "Presets", ec ) ) {
				workspaceRoot_ = root.parent_path();
				presetsRoot_ = root / "Presets";
				configRoot_ = root / "Config";
				return;
			}
			if ( root.filename() == "Presets" &&
				 std::filesystem::is_directory( root.parent_path() / "Config", ec ) ) {
				workspaceRoot_ = root.parent_path().parent_path();
				presetsRoot_ = root;
				configRoot_ = root.parent_path() / "Config";
				return;
			}
			workspaceRoot_ = root;
			presetsRoot_ = root;
			configRoot_ = engine::core::detail::discoverConfigRoot( {} ) / cfg_.defaultConfigRelativeDir;
			return;
		}
		workspaceRoot_ = engine::core::detail::discoverConfigRoot( {} );
		presetsRoot_ = workspaceRoot_ / cfg_.defaultPresetsRelativeDir;
		configRoot_ = workspaceRoot_ / cfg_.defaultConfigRelativeDir;
	}

	[[nodiscard]] engine::core::ConfigResult<std::map<std::string, ConfigObject>>
	loadOverlaysForEntry( const PresetEntry& entry ) const {
		std::map<std::string, ConfigObject> out;
		if ( entry.isCatalog ) {
			if ( entry.inlineOverrides != nullptr ) {
				for ( const auto& ov : *entry.inlineOverrides ) {
					out.emplace( ov.moduleRelPath, ov.patch.clone() );
				}
			}
			return engine::core::configOk<std::map<std::string, ConfigObject>>( std::move( out ) );
		}
		const auto files = detail::presets_engine::collectStaticOverlayFiles( entry.directory );
		for ( const auto& [modRel, ovPath] : files ) {
			auto doc = engine::core::parseConfigFile( ovPath );
			if ( !doc ) {
				return engine::core::configErr<std::map<std::string, ConfigObject>>( std::move( doc ).error() );
			}
			if ( !doc.value().isObject() ) {
				return engine::core::configErr<std::map<std::string, ConfigObject>>( ConfigError{
					ConfigErrorCode::TypeMismatch,
					ovPath.string(),
					modRel,
					doc.value().line(),
					doc.value().column(),
					"overlay JSON root must be an object",
				} );
			}
			ConfigValue val = std::move( doc ).value();
			out.emplace( modRel, std::move( val.asObjectMutable() ) );
		}
		return engine::core::configOk<std::map<std::string, ConfigObject>>( std::move( out ) );
	}

	[[nodiscard]] engine::core::ConfigResult<PresetEntry>
	parseDirectoryManifestEntry( const std::filesystem::path& mpath ) const {
		auto doc = engine::core::parseConfigFile( mpath );
		if ( !doc ) {
			return engine::core::configErr<PresetEntry>( std::move( doc ).error() );
		}
		if ( !doc.value().isObject() ) {
			return engine::core::configErr<PresetEntry>( ConfigError{
				ConfigErrorCode::TypeMismatch,
				mpath.string(),
				{},
				doc.value().line(),
				doc.value().column(),
				"preset manifest root must be a JSON object",
			} );
		}
		const ConfigObject& obj = doc.value().asObject();
		std::error_code ec;
		const std::filesystem::path relDirPath = std::filesystem::relative( mpath.parent_path(), presetsRoot_, ec );
		const std::string relDirStr = ec ? mpath.parent_path().filename().generic_string() : relDirPath.generic_string();

		PresetEntry e{};
		e.directory = mpath.parent_path();
		e.manifestPath = mpath;
		e.relDir = relDirStr;
		e.isCatalog = false;

		if ( const ConfigValue* v = obj.find( "id" ); v != nullptr && v->isString() ) {
			e.id = v->asString();
		} else {
			e.id = relDirStr;
		}
		if ( const ConfigValue* v = obj.find( "category" ); v != nullptr && v->isString() ) {
			e.category = v->asString();
		} else if ( !relDirPath.empty() ) {
			e.category = relDirPath.begin()->generic_string();
		}
		e.domain = detail::presets_engine::inferDomainFromManifest( obj, relDirPath );
		if ( const ConfigValue* v = obj.find( "title" ); v != nullptr && v->isString() ) {
			e.title = v->asString();
		}
		if ( const ConfigValue* v = obj.find( "summary" ); v != nullptr && v->isString() ) {
			e.summary = v->asString();
		}
		const auto [lyr, lyrLbl] =
			detail::presets_engine::inferStackLayerFromValue( obj.find( "recommended_stack_layer" ) );
		e.recommendedStackLayer = lyr;
		e.recommendedStackLayerLabel = lyrLbl;

		if ( const ConfigValue* tv = obj.find( "tags" ); tv != nullptr && tv->isArray() ) {
			const ConfigArray& arr = tv->asArray();
			e.tags.reserve( arr.size() );
			for ( size_t i = 0u; i < arr.size(); ++i ) {
				if ( arr[i].isString() ) {
					e.tags.push_back( arr[i].asString() );
				}
			}
		}
		if ( const ConfigValue* trv = obj.find( "tradeoffs" ); trv != nullptr && trv->isObject() ) {
			const ConfigObject& tr = trv->asObject();
			if ( const ConfigValue* v = tr.find( "cpu_impact" ); v != nullptr && v->isString() ) {
				e.tradeoffs.cpuImpact = v->asString();
			}
			if ( const ConfigValue* v = tr.find( "gpu_impact" ); v != nullptr && v->isString() ) {
				e.tradeoffs.gpuImpact = v->asString();
			}
			if ( const ConfigValue* v = tr.find( "memory_impact" ); v != nullptr && v->isString() ) {
				e.tradeoffs.memoryImpact = v->asString();
			}
			if ( const ConfigValue* v = tr.find( "notes" ); v != nullptr && v->isString() ) {
				e.tradeoffs.notes = v->asString();
			}
		}
		if ( const ConfigValue* v = obj.find( "target_hardware" ); v != nullptr && v->isString() ) {
			e.targetHardware = v->asString();
		}
		if ( const ConfigValue* v = obj.find( "memory_budget_note" ); v != nullptr && v->isString() ) {
			e.memoryBudgetNote = v->asString();
		}
		if ( const ConfigValue* v = obj.find( "frame_budget_note" ); v != nullptr && v->isString() ) {
			e.frameBudgetNote = v->asString();
		}

		if ( const ConfigValue* om = obj.find( "overridden_modules" ); om != nullptr && om->isArray() ) {
			const ConfigArray& arr = om->asArray();
			std::set<std::string> uniq;
			for ( size_t i = 0u; i < arr.size(); ++i ) {
				if ( arr[i].isString() ) {
					uniq.insert( detail::presets_engine::normalizeOverlayRelStr( arr[i].asString() ) );
				}
			}
			e.overriddenModules.assign( uniq.begin(), uniq.end() );
		} else {
			const auto files = detail::presets_engine::collectStaticOverlayFiles( mpath.parent_path() );
			e.overriddenModules.reserve( files.size() );
			for ( const auto& [rel, _] : files ) {
				(void)_;
				e.overriddenModules.push_back( rel );
			}
		}
		return engine::core::configOk<PresetEntry>( std::move( e ) );
	}

	[[nodiscard]] engine::core::ConfigResult<std::vector<PresetEntry>>
	parseCatalogEntries( const std::filesystem::path& cpath ) const {
		PresetLibraryConfig libCfg{};
		libCfg.expectedManifestSchemaVersion = cfg_.expectedManifestSchemaVersion;
		libCfg.maxDiscoveryDepth = cfg_.maxDiscoveryDepth;
		libCfg.maxStackDepth = cfg_.maxStackDepth;
		libCfg.maxPresetsDiscovered = cfg_.maxPresetsDiscovered;
		libCfg.allowNumericIntToDoubleWidening = cfg_.allowNumericIntToDoubleWidening;

		auto parsed = engine::core::PresetLibrary::parseCatalogFile( cpath, libCfg );
		if ( !parsed ) {
			return engine::core::configErr<std::vector<PresetEntry>>( std::move( parsed ).error() );
		}
		std::vector<PresetEntry> entries;
		entries.reserve( parsed.value().size() );
		for ( auto& m : parsed.value() ) {
			PresetEntry e{};
			e.id = std::move( m.id );
			e.category = std::move( m.category );
			e.domain = std::move( m.domain );
			e.title = std::move( m.title );
			e.summary = std::move( m.summary );
			e.recommendedStackLayer = m.recommendedStackLayer;
			e.recommendedStackLayerLabel = std::move( m.recommendedStackLayerLabel );
			e.tags = std::move( m.tags );
			e.overriddenModules = std::move( m.overriddenModules );
			e.tradeoffs.cpuImpact = std::move( m.cpuImpact );
			e.tradeoffs.gpuImpact = std::move( m.gpuImpact );
			e.tradeoffs.memoryImpact = std::move( m.memoryImpact );
			e.tradeoffs.notes = std::move( m.tradeoffNotes );
			e.directory = std::move( m.directory );
			e.manifestPath = std::move( m.manifestPath );
			e.relDir = e.id;
			e.isCatalog = true;
			e.catalogId = std::move( m.catalogId );
			e.inlineOverrides = std::move( m.catalogOverrides );
			entries.push_back( std::move( e ) );
		}
		return engine::core::configOk<std::vector<PresetEntry>>( std::move( entries ) );
	}

	[[nodiscard]] double computeFuzzyScore( std::string_view query,
											const std::vector<std::string>& queryTokens,
											const PresetEntry& preset ) const {
		if ( query.empty() ) {
			return 1.0;
		}
		const std::string q = detail::presets_engine::toLowerAscii( query );
		const std::string pid = detail::presets_engine::toLowerAscii( preset.id );
		const std::string title = detail::presets_engine::toLowerAscii( preset.title );
		const std::string summary = detail::presets_engine::toLowerAscii( preset.summary );
		const std::string domain = detail::presets_engine::toLowerAscii( preset.domain );
		const std::string cat = detail::presets_engine::toLowerAscii( preset.category );

		std::vector<std::string> tagsLow;
		tagsLow.reserve( preset.tags.size() );
		std::unordered_set<std::string> tagWords;
		for ( const auto& t : preset.tags ) {
			std::string tl = detail::presets_engine::toLowerAscii( t );
			tagWords.insert( tl );
			for ( const auto& w : detail::presets_engine::splitCamelWordsLower( t ) ) {
				tagWords.insert( w );
			}
			tagsLow.push_back( std::move( tl ) );
		}
		std::vector<std::string> modsLow;
		modsLow.reserve( preset.overriddenModules.size() );
		for ( const auto& m : preset.overriddenModules ) {
			modsLow.push_back( detail::presets_engine::toLowerAscii( m ) );
		}

		const auto pidWords = detail::presets_engine::splitCamelWordsLower( preset.id );
		const auto titleWords = detail::presets_engine::splitCamelWordsLower( preset.title );

		double score = 0.0;
		if ( pid == q ) {
			score += 1000.0;
		} else if ( detail::presets_engine::startsWith( pid, q ) ) {
			score += 400.0;
		} else if ( pid.find( q ) != std::string::npos ) {
			score += 240.0;
		}

		if ( title == q ) {
			score += 600.0;
		} else if ( title.find( q ) != std::string::npos ) {
			score += 180.0;
		}

		bool exactTag = false;
		bool substrTag = false;
		for ( const auto& tl : tagsLow ) {
			if ( tl == q ) {
				exactTag = true;
				break;
			}
			if ( tl.find( q ) != std::string::npos ) {
				substrTag = true;
			}
		}
		if ( exactTag ) {
			score += 220.0;
		} else if ( substrTag ) {
			score += 110.0;
		}

		if ( domain.find( q ) != std::string::npos ) {
			score += 90.0;
		}
		if ( cat.find( q ) != std::string::npos ) {
			score += 50.0;
		}
		if ( summary.find( q ) != std::string::npos ) {
			score += 60.0;
		}
		for ( const auto& ml : modsLow ) {
			if ( ml.find( q ) != std::string::npos ) {
				score += 75.0;
				break;
			}
		}

		size_t matchedTokens = 0u;
		size_t exactWordTokens = 0u;
		for ( const auto& tok : queryTokens ) {
			double tokHit = 0.0;
			bool exactWord = false;
			if ( pidWords.find( tok ) != pidWords.end() ) {
				tokHit = std::max( tokHit, 110.0 );
				exactWord = true;
			} else if ( pid.find( tok ) != std::string::npos ) {
				tokHit = std::max( tokHit, 45.0 );
			}
			if ( titleWords.find( tok ) != titleWords.end() ) {
				tokHit = std::max( tokHit, 95.0 );
				exactWord = true;
			} else if ( title.find( tok ) != std::string::npos ) {
				tokHit = std::max( tokHit, 35.0 );
			}
			if ( tagWords.find( tok ) != tagWords.end() ) {
				tokHit = std::max( tokHit, 100.0 );
				exactWord = true;
			} else {
				for ( const auto& tl : tagsLow ) {
					if ( tl.find( tok ) != std::string::npos ) {
						tokHit = std::max( tokHit, 30.0 );
						break;
					}
				}
			}
			if ( domain.find( tok ) != std::string::npos ) {
				tokHit = std::max( tokHit, 35.0 );
			}
			if ( summary.find( tok ) != std::string::npos ) {
				tokHit = std::max( tokHit, 20.0 );
			}
			for ( const auto& ml : modsLow ) {
				if ( ml.find( tok ) != std::string::npos ) {
					tokHit = std::max( tokHit, 25.0 );
					break;
				}
			}
			if ( tokHit > 0.0 ) {
				++matchedTokens;
				if ( exactWord ) {
					++exactWordTokens;
				}
				score += tokHit;
			}
		}
		if ( !queryTokens.empty() && matchedTokens == queryTokens.size() ) {
			score += 80.0 + ( exactWordTokens == queryTokens.size() ? 60.0 : 0.0 );
		}

		if ( score == 0.0 ) {
			const size_t slash = pid.rfind( '/' );
			const std::string_view tail =
				( slash == std::string::npos ) ? std::string_view( pid ) : std::string_view( pid ).substr( slash + 1u );
			const double rTail = detail::presets_engine::sequenceSimilarityRatio( q, tail );
			const double rTitle =
				title.empty() ? 0.0 : detail::presets_engine::sequenceSimilarityRatio( q, title );
			const double ratio = std::max( rTail, rTitle );
			if ( ratio >= static_cast<double>( cfg_.fuzzyMinSimilarityRatio ) ) {
				score = ratio * 45.0;
			}
		}
		return score;
	}

	[[nodiscard]] std::unordered_map<std::string, detail::presets_engine::PreloadedBaseConfig>
	preloadAllBaseConfigs() const {
		std::vector<std::filesystem::path> cfgFiles;
		std::error_code ec;
		if ( std::filesystem::is_directory( configRoot_, ec ) ) {
			for ( std::filesystem::recursive_directory_iterator it( configRoot_, ec );
				  !ec && it != std::filesystem::recursive_directory_iterator(); it.increment( ec ) ) {
				const auto& entry = *it;
				const std::string name = entry.path().filename().generic_string();
				if ( name.empty() || name[0] == '.' ) {
					if ( entry.is_directory( ec ) ) {
						it.disable_recursion_pending();
					}
					continue;
				}
				if ( entry.is_regular_file( ec ) && !ec && detail::presets_engine::endsWith( name, "_config.json" ) ) {
					cfgFiles.push_back( entry.path() );
				}
			}
		}
		std::sort( cfgFiles.begin(), cfgFiles.end() );

		std::vector<std::pair<std::string, detail::presets_engine::PreloadedBaseConfig>> slots( cfgFiles.size() );
		const size_t hw = std::max<size_t>( 1u, std::thread::hardware_concurrency() );
		const size_t workersCount = std::min<size_t>(
			{ static_cast<size_t>( cfg_.parallelWorkerThreads ), hw, std::max<size_t>( 1u, cfgFiles.size() ) } );

		auto workerFn = [&]( size_t idx ) {
			const auto& p = cfgFiles[idx];
			std::error_code rec;
			std::filesystem::path rel = std::filesystem::relative( p, configRoot_, rec );
			const std::string key = rec ? p.filename().generic_string() : rel.generic_string();
			detail::presets_engine::PreloadedBaseConfig slot{};
			slot.relDisplayPath = detail::presets_engine::relDisplay( p, workspaceRoot_.parent_path() );
			auto doc = engine::core::parseConfigFile( p );
			if ( !doc ) {
				slot.parseError = doc.error().format();
			} else if ( !doc.value().isObject() ) {
				slot.parseError = "base config root JSON value must be an object";
			} else {
				slot.doc.emplace( std::move( doc ).value() );
			}
			slots[idx] = { key, std::move( slot ) };
		};

		if ( workersCount > 1u && cfgFiles.size() >= 8u ) {
			std::atomic<size_t> nextIdx{ 0u };
			std::vector<std::thread> workers;
			workers.reserve( workersCount );
			detail::presets_engine::ThreadJoinGuard guard{ workers };
			for ( size_t w = 0u; w < workersCount; ++w ) {
				workers.emplace_back( [&]() {
					while ( true ) {
						const size_t i = nextIdx.fetch_add( 1u, std::memory_order_relaxed );
						if ( i >= cfgFiles.size() ) {
							break;
						}
						workerFn( i );
					}
				} );
			}
		} else {
			for ( size_t i = 0u; i < cfgFiles.size(); ++i ) {
				workerFn( i );
			}
		}

		std::unordered_map<std::string, detail::presets_engine::PreloadedBaseConfig> map;
		map.reserve( slots.size() * 2u + 16u );
		for ( auto& [k, v] : slots ) {
			map.emplace( std::move( k ), std::move( v ) );
		}
		return map;
	}

	static void validateDirectoryManifestFields( const ConfigObject& data, const std::string& manifestRel,
												 const std::filesystem::path& presetDir,
												 const std::vector<std::string>& diskOverlays,
												 uint32_t expectedSchemaVer,
												 std::vector<PresetValidationError>& errors,
												 std::optional<std::string>& outPresetId ) {
		if ( const ConfigValue* sv = data.find( "schema_version" ) ) {
			if ( !sv->isInt() ) {
				errors.push_back( PresetValidationError{
					manifestRel,
					"schema_version",
					PresetValidationCode::TypeMismatch,
					"expected int schema_version, got " + std::string( configValueKindName( sv->kind() ) ),
					sv->line(),
					sv->column(),
				} );
			} else if ( sv->asInt() != static_cast<int64_t>( expectedSchemaVer ) ) {
				errors.push_back( PresetValidationError{
					manifestRel,
					"schema_version",
					PresetValidationCode::SchemaVersionMismatch,
					"expected schema_version " + std::to_string( expectedSchemaVer ) + ", got " +
						std::to_string( sv->asInt() ),
					sv->line(),
					sv->column(),
				} );
			}
		}

		static constexpr std::array<std::string_view, 4> kReqStrs = { "id", "category", "title", "summary" };
		for ( const std::string_view rk : kReqStrs ) {
			const ConfigValue* v = data.find( rk );
			if ( v == nullptr ) {
				errors.push_back( PresetValidationError{
					manifestRel,
					std::string( rk ),
					PresetValidationCode::MissingRequiredKey,
					"missing required key '" + std::string( rk ) + "'",
					0u,
					0u,
				} );
			} else if ( !v->isString() ) {
				errors.push_back( PresetValidationError{
					manifestRel,
					std::string( rk ),
					PresetValidationCode::TypeMismatch,
					"expected string, got " + std::string( configValueKindName( v->kind() ) ),
					v->line(),
					v->column(),
				} );
			} else if ( detail::presets_engine::isWhitespaceOnly( v->asString() ) ) {
				errors.push_back( PresetValidationError{
					manifestRel,
					std::string( rk ),
					PresetValidationCode::RangeViolation,
					"'" + std::string( rk ) + "' must not be empty",
					v->line(),
					v->column(),
				} );
			}
		}

		if ( const ConfigValue* dom = data.find( "domain" ) ) {
			if ( !dom->isString() || detail::presets_engine::isWhitespaceOnly( dom->asString() ) ) {
				errors.push_back( PresetValidationError{
					manifestRel,
					"domain",
					PresetValidationCode::TypeMismatch,
					"domain must be a non-empty string",
					dom->line(),
					dom->column(),
				} );
			}
		}

		if ( const ConfigValue* lv = data.find( "recommended_stack_layer" ) ) {
			if ( lv->isInt() ) {
				if ( lv->asInt() < 0 || lv->asInt() > 100 ) {
					errors.push_back( PresetValidationError{
						manifestRel,
						"recommended_stack_layer",
						PresetValidationCode::RangeViolation,
						"recommended_stack_layer " + std::to_string( lv->asInt() ) +
							" out of allowed range [0, 100]",
						lv->line(),
						lv->column(),
					} );
				}
			} else if ( lv->isString() ) {
				if ( detail::presets_engine::isWhitespaceOnly( lv->asString() ) ) {
					errors.push_back( PresetValidationError{
						manifestRel,
						"recommended_stack_layer",
						PresetValidationCode::RangeViolation,
						"recommended_stack_layer string must not be empty",
						lv->line(),
						lv->column(),
					} );
				}
			} else {
				errors.push_back( PresetValidationError{
					manifestRel,
					"recommended_stack_layer",
					PresetValidationCode::TypeMismatch,
					"expected int or string for recommended_stack_layer, got " +
						std::string( configValueKindName( lv->kind() ) ),
					lv->line(),
					lv->column(),
				} );
			}
		}

		if ( const ConfigValue* tv = data.find( "tags" ) ) {
			if ( !tv->isArray() ) {
				errors.push_back( PresetValidationError{
					manifestRel,
					"tags",
					PresetValidationCode::TypeMismatch,
					"expected array, got " + std::string( configValueKindName( tv->kind() ) ),
					tv->line(),
					tv->column(),
				} );
			} else {
				const ConfigArray& arr = tv->asArray();
				if ( arr.size() > 64u ) {
					errors.push_back( PresetValidationError{
						manifestRel,
						"tags",
						PresetValidationCode::RangeViolation,
						"tags count " + std::to_string( arr.size() ) + " exceeds 64",
						tv->line(),
						tv->column(),
					} );
				}
				for ( size_t i = 0u; i < arr.size(); ++i ) {
					if ( !arr[i].isString() || detail::presets_engine::isWhitespaceOnly( arr[i].asString() ) ) {
						errors.push_back( PresetValidationError{
							manifestRel,
							engine::core::detail::joinConfigIndexPath( "tags", i ),
							PresetValidationCode::TypeMismatch,
							"tag must be a non-empty string",
							arr[i].line(),
							arr[i].column(),
						} );
					}
				}
			}
		}

		if ( const ConfigValue* tr = data.find( "tradeoffs" ) ) {
			if ( !tr->isObject() ) {
				errors.push_back( PresetValidationError{
					manifestRel,
					"tradeoffs",
					PresetValidationCode::TypeMismatch,
					"expected object, got " + std::string( configValueKindName( tr->kind() ) ),
					tr->line(),
					tr->column(),
				} );
			} else {
				const ConfigObject& trObj = tr->asObject();
				for ( size_t i = 0u; i < trObj.size(); ++i ) {
					const ConfigMember& m = trObj.memberAt( i );
					if ( !m.value.isString() || detail::presets_engine::isWhitespaceOnly( m.value.asString() ) ) {
						errors.push_back( PresetValidationError{
							manifestRel,
							"tradeoffs." + m.key,
							PresetValidationCode::TypeMismatch,
							"tradeoffs." + m.key + " must be a non-empty string",
							m.value.line(),
							m.value.column(),
						} );
					}
				}
			}
		}

		if ( const ConfigValue* om = data.find( "overridden_modules" ) ) {
			if ( !om->isArray() ) {
				errors.push_back( PresetValidationError{
					manifestRel,
					"overridden_modules",
					PresetValidationCode::TypeMismatch,
					"expected array, got " + std::string( configValueKindName( om->kind() ) ),
					om->line(),
					om->column(),
				} );
			} else {
				const ConfigArray& arr = om->asArray();
				if ( arr.empty() ) {
					errors.push_back( PresetValidationError{
						manifestRel,
						"overridden_modules",
						PresetValidationCode::RangeViolation,
						"overridden_modules must not be empty",
						om->line(),
						om->column(),
					} );
				}
				std::set<std::string> declSet;
				for ( size_t i = 0u; i < arr.size(); ++i ) {
					if ( !arr[i].isString() || detail::presets_engine::isWhitespaceOnly( arr[i].asString() ) ) {
						errors.push_back( PresetValidationError{
							manifestRel,
							engine::core::detail::joinConfigIndexPath( "overridden_modules", i ),
							PresetValidationCode::TypeMismatch,
							"module entry must be a non-empty string",
							arr[i].line(),
							arr[i].column(),
						} );
					} else {
						const std::string norm = detail::presets_engine::normalizeOverlayRelStr( arr[i].asString() );
						if ( !declSet.insert( norm ).second ) {
							errors.push_back( PresetValidationError{
								manifestRel,
								engine::core::detail::joinConfigIndexPath( "overridden_modules", i ),
								PresetValidationCode::DuplicateEntry,
								"duplicate module '" + norm + "' in overridden_modules",
								arr[i].line(),
								arr[i].column(),
							} );
						}
					}
				}
				const std::set<std::string> diskSet( diskOverlays.begin(), diskOverlays.end() );
				for ( const auto& d : declSet ) {
					if ( diskSet.find( d ) == diskSet.end() ) {
						errors.push_back( PresetValidationError{
							manifestRel,
							"overridden_modules",
							PresetValidationCode::FileNotFound,
							"declared module '" + d + "' has no overlay file under '" +
								presetDir.filename().string() + "'",
							0u,
							0u,
						} );
					}
				}
				for ( const auto& disk : diskSet ) {
					if ( declSet.find( disk ) == declSet.end() ) {
						errors.push_back( PresetValidationError{
							manifestRel,
							"overridden_modules",
							PresetValidationCode::UndeclaredOverlay,
							"on-disk overlay '" + disk + "' is missing from manifest overridden_modules",
							0u,
							0u,
						} );
					}
				}
			}
		}

		if ( const ConfigValue* pid = data.find( "id" );
			 pid != nullptr && pid->isString() && !detail::presets_engine::isWhitespaceOnly( pid->asString() ) ) {
			outPresetId = pid->asString();
		}
	}

	struct SingleManifestValResult {
		uint64_t overlays = 0u;
		uint64_t leaves = 0u;
		std::optional<std::string> presetId{};
		std::string manifestRel{};
		std::vector<PresetValidationError> errors{};
	};

	struct SingleCatalogValResult {
		uint64_t presets = 0u;
		uint64_t overlays = 0u;
		uint64_t leaves = 0u;
		std::vector<std::tuple<std::string, std::string, std::string>> definedIds{}; // (id, file, keyPath)
		std::vector<PresetValidationError> errors{};
	};

	[[nodiscard]] SingleManifestValResult validateOneDirectoryManifest(
		const std::filesystem::path& mpath,
		const std::unordered_map<std::string, detail::presets_engine::PreloadedBaseConfig>& baseMap ) const {
		SingleManifestValResult res{};
		const std::filesystem::path presetDir = mpath.parent_path();
		const std::filesystem::path displayRoot =
			workspaceRoot_.has_parent_path() ? workspaceRoot_.parent_path() : workspaceRoot_;
		res.manifestRel = detail::presets_engine::relDisplay( mpath, displayRoot );

		std::vector<std::filesystem::path> overlayPaths;
		std::error_code ec;
		for ( std::filesystem::recursive_directory_iterator it( presetDir, ec );
			  !ec && it != std::filesystem::recursive_directory_iterator(); it.increment( ec ) ) {
			const auto& entry = *it;
			const std::string name = entry.path().filename().generic_string();
			if ( name.empty() || name[0] == '.' ) {
				if ( entry.is_directory( ec ) ) {
					it.disable_recursion_pending();
				}
				continue;
			}
			if ( !entry.is_regular_file( ec ) || ec ) {
				continue;
			}
			if ( entry.path() == mpath ) {
				continue;
			}
			if ( !detail::presets_engine::endsWith( name, ".json" ) ) {
				continue;
			}
			if ( !detail::presets_engine::endsWith( name, "_config.json" ) ) {
				res.errors.push_back( PresetValidationError{
					detail::presets_engine::relDisplay( entry.path(), displayRoot ),
					name,
					PresetValidationCode::UnexpectedJsonFile,
					"unexpected non-config JSON file inside preset directory (expected '*_config.json')",
					0u,
					0u,
				} );
				continue;
			}
			overlayPaths.push_back( entry.path() );
		}
		std::sort( overlayPaths.begin(), overlayPaths.end() );

		if ( overlayPaths.empty() ) {
			res.errors.push_back( PresetValidationError{
				detail::presets_engine::relDisplay( presetDir, displayRoot ),
				{},
				PresetValidationCode::EmptyPreset,
				"preset directory contains zero '*_config.json' overlay files",
				0u,
				0u,
			} );
		}

		std::vector<std::string> diskOverlayRels;
		diskOverlayRels.reserve( overlayPaths.size() );
		for ( const auto& ovp : overlayPaths ) {
			std::filesystem::path rel = std::filesystem::relative( ovp, presetDir, ec );
			diskOverlayRels.push_back(
				detail::presets_engine::normalizeOverlayRelStr( ec ? ovp.filename().generic_string()
																   : rel.generic_string() ) );
		}
		std::sort( diskOverlayRels.begin(), diskOverlayRels.end() );

		auto mDoc = engine::core::parseConfigFile( mpath );
		if ( !mDoc ) {
			res.errors.push_back( PresetValidationError{
				res.manifestRel,
				mDoc.error().keyPath,
				PresetValidationCode::ParseError,
				mDoc.error().message,
				mDoc.error().line,
				mDoc.error().column,
			} );
		} else if ( !mDoc.value().isObject() ) {
			res.errors.push_back( PresetValidationError{
				res.manifestRel,
				{},
				PresetValidationCode::ParseError,
				"root JSON value must be an object",
				mDoc.value().line(),
				mDoc.value().column(),
			} );
		} else {
			validateDirectoryManifestFields( mDoc.value().asObject(), res.manifestRel, presetDir, diskOverlayRels,
											 cfg_.expectedManifestSchemaVersion, res.errors, res.presetId );
		}

		for ( const auto& ovPath : overlayPaths ) {
			++res.overlays;
			const std::string ovRelDisplay = detail::presets_engine::relDisplay( ovPath, displayRoot );
			std::filesystem::path rawRel = std::filesystem::relative( ovPath, presetDir, ec );
			const std::string modRel = detail::presets_engine::normalizeOverlayRelStr(
				ec ? ovPath.filename().generic_string() : rawRel.generic_string() );

			const auto baseIt = baseMap.find( modRel );
			if ( baseIt == baseMap.end() ) {
				res.errors.push_back( PresetValidationError{
					ovRelDisplay,
					modRel,
					PresetValidationCode::MissingBaseConfig,
					"overlay does not map to any base config under " + configRoot_.string(),
					0u,
					0u,
				} );
				continue;
			}
			if ( !baseIt->second.parseError.empty() || !baseIt->second.doc.has_value() ) {
				res.errors.push_back( PresetValidationError{
					baseIt->second.relDisplayPath,
					{},
					PresetValidationCode::BaseParseError,
					baseIt->second.parseError,
					0u,
					0u,
				} );
				continue;
			}

			auto ovDoc = engine::core::parseConfigFile( ovPath );
			if ( !ovDoc ) {
				res.errors.push_back( PresetValidationError{
					ovRelDisplay,
					ovDoc.error().keyPath,
					PresetValidationCode::ParseError,
					ovDoc.error().message,
					ovDoc.error().line,
					ovDoc.error().column,
				} );
				continue;
			}
			if ( !ovDoc.value().isObject() ) {
				res.errors.push_back( PresetValidationError{
					ovRelDisplay,
					{},
					PresetValidationCode::ParseError,
					"overlay root JSON value must be an object",
					ovDoc.value().line(),
					ovDoc.value().column(),
				} );
				continue;
			}

			res.leaves += detail::presets_engine::auditOverlayObjectCollecting(
				baseIt->second.doc->asObject(), ovDoc.value().asObject(), ovRelDisplay, {}, 0u,
				cfg_.allowNumericIntToDoubleWidening, res.errors );
		}
		return res;
	}

	[[nodiscard]] SingleCatalogValResult validateOneCatalogBundle(
		const std::filesystem::path& cpath,
		const std::unordered_map<std::string, detail::presets_engine::PreloadedBaseConfig>& baseMap ) const {
		SingleCatalogValResult res{};
		const std::filesystem::path displayRoot =
			workspaceRoot_.has_parent_path() ? workspaceRoot_.parent_path() : workspaceRoot_;
		const std::string catRel = detail::presets_engine::relDisplay( cpath, displayRoot );

		auto doc = engine::core::parseConfigFile( cpath );
		if ( !doc ) {
			res.errors.push_back( PresetValidationError{
				catRel,
				doc.error().keyPath,
				PresetValidationCode::ParseError,
				doc.error().message,
				doc.error().line,
				doc.error().column,
			} );
			return res;
		}
		if ( !doc.value().isObject() ) {
			res.errors.push_back( PresetValidationError{
				catRel,
				{},
				PresetValidationCode::ParseError,
				"catalog root JSON value must be an object",
				doc.value().line(),
				doc.value().column(),
			} );
			return res;
		}

		const ConfigObject& cdata = doc.value().asObject();
		static constexpr std::array<std::string_view, 6> kRootKeys = {
			"schema_version", "catalog_id", "category", "domain", "description", "presets",
		};
		for ( size_t i = 0u; i < cdata.size(); ++i ) {
			const ConfigMember& m = cdata.memberAt( i );
			if ( std::find( kRootKeys.begin(), kRootKeys.end(), m.key ) == kRootKeys.end() ) {
				res.errors.push_back( PresetValidationError{
					catRel,
					m.key,
					PresetValidationCode::UnknownKey,
					"unexpected catalog root key '" + m.key + "'",
					m.keyLine,
					m.keyColumn,
				} );
			}
		}

		const ConfigValue* sv = cdata.find( "schema_version" );
		if ( sv == nullptr ) {
			res.errors.push_back( PresetValidationError{
				catRel, "schema_version", PresetValidationCode::MissingRequiredKey, "missing schema_version", 0u, 0u } );
		} else if ( !sv->isInt() ) {
			res.errors.push_back( PresetValidationError{
				catRel,
				"schema_version",
				PresetValidationCode::TypeMismatch,
				"expected int, got " + std::string( configValueKindName( sv->kind() ) ),
				sv->line(),
				sv->column(),
			} );
		} else if ( sv->asInt() != static_cast<int64_t>( cfg_.expectedManifestSchemaVersion ) ) {
			res.errors.push_back( PresetValidationError{
				catRel,
				"schema_version",
				PresetValidationCode::SchemaVersionMismatch,
				"expected schema_version " + std::to_string( cfg_.expectedManifestSchemaVersion ) + ", got " +
					std::to_string( sv->asInt() ),
				sv->line(),
				sv->column(),
			} );
		}

		static constexpr std::array<std::string_view, 4> kReqRoot = { "catalog_id", "category", "domain",
																	  "description" };
		for ( const std::string_view rk : kReqRoot ) {
			const ConfigValue* v = cdata.find( rk );
			if ( v == nullptr ) {
				res.errors.push_back( PresetValidationError{
					catRel, std::string( rk ), PresetValidationCode::MissingRequiredKey,
					"missing required key '" + std::string( rk ) + "'", 0u, 0u } );
			} else if ( !v->isString() || detail::presets_engine::isWhitespaceOnly( v->asString() ) ) {
				res.errors.push_back( PresetValidationError{
					catRel, std::string( rk ), PresetValidationCode::TypeMismatch,
					"'" + std::string( rk ) + "' must be a non-empty string", v->line(), v->column() } );
			}
		}

		const ConfigValue* presetsVal = cdata.find( "presets" );
		if ( presetsVal == nullptr ) {
			res.errors.push_back( PresetValidationError{
				catRel, "presets", PresetValidationCode::MissingRequiredKey, "missing required 'presets' array", 0u,
				0u } );
			return res;
		}
		if ( !presetsVal->isArray() || presetsVal->asArray().empty() ) {
			res.errors.push_back( PresetValidationError{
				catRel, "presets", PresetValidationCode::RangeViolation, "'presets' must be a non-empty array",
				presetsVal->line(), presetsVal->column() } );
			return res;
		}

		static constexpr std::array<std::string_view, 9> kEntryKeys = {
			"id",	  "title",	   "summary",  "category", "domain", "recommended_stack_layer",
			"tags", "tradeoffs", "overrides",
		};
		static constexpr std::array<std::string_view, 4> kTradeoffKeys = {
			"cpu_impact", "gpu_impact", "memory_impact", "notes",
		};

		const ConfigArray& entries = presetsVal->asArray();
		std::unordered_map<std::string, std::string> seenSignatures;
		seenSignatures.reserve( entries.size() * 2u + 8u );

		for ( size_t idx = 0u; idx < entries.size(); ++idx ) {
			const std::string ep = engine::core::detail::joinConfigIndexPath( "presets", idx );
			const ConfigValue& entryVal = entries[idx];
			if ( !entryVal.isObject() ) {
				res.errors.push_back( PresetValidationError{
					catRel, ep, PresetValidationCode::TypeMismatch, "preset entry must be an object",
					entryVal.line(), entryVal.column() } );
				continue;
			}
			++res.presets;
			const ConfigObject& entry = entryVal.asObject();

			for ( size_t mi = 0u; mi < entry.size(); ++mi ) {
				const ConfigMember& m = entry.memberAt( mi );
				if ( std::find( kEntryKeys.begin(), kEntryKeys.end(), m.key ) == kEntryKeys.end() ) {
					res.errors.push_back( PresetValidationError{
						catRel, ep + "." + m.key, PresetValidationCode::UnknownKey,
						"unexpected catalog preset key '" + m.key + "'", m.keyLine, m.keyColumn } );
				}
			}

			static constexpr std::array<std::string_view, 3> kReqEntry = { "id", "title", "summary" };
			for ( const std::string_view rk : kReqEntry ) {
				const ConfigValue* v = entry.find( rk );
				if ( v == nullptr ) {
					res.errors.push_back( PresetValidationError{
						catRel, ep + "." + std::string( rk ), PresetValidationCode::MissingRequiredKey,
						"missing required key '" + std::string( rk ) + "'", 0u, 0u } );
				} else if ( !v->isString() || detail::presets_engine::isWhitespaceOnly( v->asString() ) ) {
					res.errors.push_back( PresetValidationError{
						catRel, ep + "." + std::string( rk ), PresetValidationCode::TypeMismatch,
						"'" + std::string( rk ) + "' must be a non-empty string", v->line(), v->column() } );
				}
			}

			std::string labelId = ep;
			if ( const ConfigValue* pidVal = entry.find( "id" );
				 pidVal != nullptr && pidVal->isString() &&
				 !detail::presets_engine::isWhitespaceOnly( pidVal->asString() ) ) {
				labelId = pidVal->asString();
				res.definedIds.emplace_back( labelId, catRel, ep + ".id" );
			}

			for ( const std::string_view optStr : { std::string_view( "category" ), std::string_view( "domain" ) } ) {
				if ( const ConfigValue* v = entry.find( optStr ) ) {
					if ( !v->isString() || detail::presets_engine::isWhitespaceOnly( v->asString() ) ) {
						res.errors.push_back( PresetValidationError{
							catRel, ep + "." + std::string( optStr ), PresetValidationCode::TypeMismatch,
							"'" + std::string( optStr ) + "' must be a non-empty string", v->line(), v->column() } );
					}
				}
			}

			if ( const ConfigValue* lv = entry.find( "recommended_stack_layer" ) ) {
				if ( lv->isInt() ) {
					if ( lv->asInt() < 0 || lv->asInt() > 100 ) {
						res.errors.push_back( PresetValidationError{
							catRel, ep + ".recommended_stack_layer", PresetValidationCode::RangeViolation,
							"recommended_stack_layer " + std::to_string( lv->asInt() ) + " out of [0, 100]",
							lv->line(), lv->column() } );
					}
				} else if ( lv->isString() ) {
					if ( detail::presets_engine::isWhitespaceOnly( lv->asString() ) ) {
						res.errors.push_back( PresetValidationError{
							catRel, ep + ".recommended_stack_layer", PresetValidationCode::RangeViolation,
							"must not be empty", lv->line(), lv->column() } );
					}
				} else {
					res.errors.push_back( PresetValidationError{
						catRel, ep + ".recommended_stack_layer", PresetValidationCode::TypeMismatch,
						"expected int or string, got " + std::string( configValueKindName( lv->kind() ) ),
						lv->line(), lv->column() } );
				}
			}

			if ( const ConfigValue* tv = entry.find( "tags" ) ) {
				if ( !tv->isArray() ) {
					res.errors.push_back( PresetValidationError{
						catRel, ep + ".tags", PresetValidationCode::TypeMismatch, "tags must be an array",
						tv->line(), tv->column() } );
				} else {
					const ConfigArray& tArr = tv->asArray();
					if ( tArr.size() > 64u ) {
						res.errors.push_back( PresetValidationError{
							catRel, ep + ".tags", PresetValidationCode::RangeViolation, "tags exceeds 64 entries",
							tv->line(), tv->column() } );
					}
					for ( size_t ti = 0u; ti < tArr.size(); ++ti ) {
						if ( !tArr[ti].isString() ||
							 detail::presets_engine::isWhitespaceOnly( tArr[ti].asString() ) ) {
							res.errors.push_back( PresetValidationError{
								catRel, ep + ".tags[" + std::to_string( ti ) + "]",
								PresetValidationCode::TypeMismatch, "tag must be non-empty string",
								tArr[ti].line(), tArr[ti].column() } );
						}
					}
				}
			}

			if ( const ConfigValue* trv = entry.find( "tradeoffs" ) ) {
				if ( !trv->isObject() ) {
					res.errors.push_back( PresetValidationError{
						catRel, ep + ".tradeoffs", PresetValidationCode::TypeMismatch, "tradeoffs must be object",
						trv->line(), trv->column() } );
				} else {
					const ConfigObject& trObj = trv->asObject();
					for ( size_t ti = 0u; ti < trObj.size(); ++ti ) {
						const ConfigMember& tm = trObj.memberAt( ti );
						if ( std::find( kTradeoffKeys.begin(), kTradeoffKeys.end(), tm.key ) ==
							 kTradeoffKeys.end() ) {
							res.errors.push_back( PresetValidationError{
								catRel, ep + ".tradeoffs." + tm.key, PresetValidationCode::UnknownKey,
								"unknown tradeoffs key '" + tm.key + "'", tm.keyLine, tm.keyColumn } );
						} else if ( !tm.value.isString() ||
									detail::presets_engine::isWhitespaceOnly( tm.value.asString() ) ) {
							res.errors.push_back( PresetValidationError{
								catRel, ep + ".tradeoffs." + tm.key, PresetValidationCode::TypeMismatch,
								"tradeoffs." + tm.key + " must be a non-empty string", tm.value.line(),
								tm.value.column() } );
						}
					}
				}
			}

			const ConfigValue* ovVal = entry.find( "overrides" );
			if ( ovVal == nullptr ) {
				res.errors.push_back( PresetValidationError{
					catRel, ep + ".overrides", PresetValidationCode::MissingRequiredKey,
					"missing required 'overrides' object", 0u, 0u } );
				continue;
			}
			if ( !ovVal->isObject() || ovVal->asObject().empty() ) {
				res.errors.push_back( PresetValidationError{
					catRel, ep + ".overrides", PresetValidationCode::RangeViolation,
					"'overrides' must be a non-empty object", ovVal->line(), ovVal->column() } );
				continue;
			}

			if ( cfg_.checkDuplicateOverrideSignatures ) {
				std::string canonicalSig;
				canonicalSig.reserve( 256u );
				detail::presets_engine::serializeCanonicalSortedInto( canonicalSig, *ovVal, 0u );
				auto [itSig, inserted] = seenSignatures.emplace( std::move( canonicalSig ), labelId );
				if ( !inserted ) {
					res.errors.push_back( PresetValidationError{
						catRel,
						ep + ".overrides",
						PresetValidationCode::DuplicateOverridesSignature,
						"preset '" + labelId + "' has identical overrides to '" + itSig->second + "'",
						ovVal->line(),
						ovVal->column(),
					} );
				}
			}

			const ConfigObject& ovObj = ovVal->asObject();
			for ( size_t oi = 0u; oi < ovObj.size(); ++oi ) {
				const ConfigMember& om = ovObj.memberAt( oi );
				if ( om.key.empty() || om.key.front() == '/' || om.key.front() == '\\' ||
					 om.key.find( ".." ) != std::string::npos ) {
					res.errors.push_back( PresetValidationError{
						catRel, ep + ".overrides." + om.key, PresetValidationCode::RangeViolation,
						"invalid module path '" + om.key + "'", om.keyLine, om.keyColumn } );
					continue;
				}
				const std::string modRel = detail::presets_engine::normalizeOverlayRelStr( om.key );
				if ( !detail::presets_engine::endsWith( modRel, "_config.json" ) ) {
					res.errors.push_back( PresetValidationError{
						catRel, ep + ".overrides." + om.key, PresetValidationCode::UnexpectedJsonFile,
						"override module path must end with '_config.json' (got '" + modRel + "')", om.keyLine,
						om.keyColumn } );
					continue;
				}
				if ( !om.value.isObject() || om.value.asObject().empty() ) {
					res.errors.push_back( PresetValidationError{
						catRel, ep + ".overrides." + om.key, PresetValidationCode::TypeMismatch,
						"module override value must be a non-empty JSON object", om.value.line(),
						om.value.column() } );
					continue;
				}

				++res.overlays;
				const auto baseIt = baseMap.find( modRel );
				if ( baseIt == baseMap.end() ) {
					res.errors.push_back( PresetValidationError{
						catRel, ep + ".overrides." + modRel, PresetValidationCode::MissingBaseConfig,
						"overlay does not map to any base config under " + configRoot_.string(), om.keyLine,
						om.keyColumn } );
					continue;
				}
				if ( !baseIt->second.parseError.empty() || !baseIt->second.doc.has_value() ) {
					res.errors.push_back( PresetValidationError{
						baseIt->second.relDisplayPath, {}, PresetValidationCode::BaseParseError,
						baseIt->second.parseError, 0u, 0u } );
					continue;
				}

				res.leaves += detail::presets_engine::auditOverlayObjectCollecting(
					baseIt->second.doc->asObject(), om.value.asObject(), catRel + "#" + labelId + "::" + modRel,
					{}, 0u, cfg_.allowNumericIntToDoubleWidening, res.errors );
			}
		}
		return res;
	}

	static void materializeStackToDir( const std::filesystem::path& outDir,
									   const std::vector<PresetEntry>& resolved,
									   const std::map<std::string, ConfigObject>& mergedOverlays,
									   const std::map<std::string, ConfigObject>& baseByModule,
									   const PresetCatalogEngineConfig& cfg, std::string& errOut ) {
		std::error_code ec;
		std::filesystem::create_directories( outDir, ec );
		const std::filesystem::path outRoot = std::filesystem::weakly_canonical( outDir, ec );
		const std::filesystem::path manifestPath = outDir / cfg.manifestFilename;

		std::set<std::string> prevOwned;
		if ( std::filesystem::is_regular_file( manifestPath, ec ) ) {
			auto prevDoc = engine::core::parseConfigFile( manifestPath );
			if ( prevDoc && prevDoc.value().isObject() ) {
				if ( const ConfigValue* pm = prevDoc.value().asObject().find( "overridden_modules" );
					 pm != nullptr && pm->isArray() ) {
					const ConfigArray& arr = pm->asArray();
					for ( size_t i = 0u; i < arr.size(); ++i ) {
						if ( arr[i].isString() ) {
							const std::string& item = arr[i].asString();
							if ( detail::presets_engine::endsWith( item, "_config.json" ) && !item.empty() &&
								 item.front() != '/' && item.front() != '\\' &&
								 item.find( ".." ) == std::string::npos ) {
								prevOwned.insert( item );
							}
						}
					}
				}
			}
		}

		std::vector<std::string> writtenModules;
		writtenModules.reserve( mergedOverlays.size() );
		for ( const auto& [modRel, ovObj] : mergedOverlays ) {
			ConfigObject payload{};
			if ( const auto bIt = baseByModule.find( modRel ); bIt != baseByModule.end() ) {
				if ( const ConfigValue* bv = bIt->second.find( "schema_version" );
					 bv != nullptr && bv->isInt() ) {
					payload.setOrInsert( "schema_version", 1u, 1u, ConfigValue::makeInt( bv->asInt(), 1u, 1u ) );
				}
			}
			(void)engine::core::detail::mergeConfigObjectInPlace( payload, ovObj, "<materialized>", {}, 0u );
			const std::string pretty = detail::presets_engine::serializeObjectPretty( payload );
			if ( !detail::presets_engine::atomicWriteTextFile( outDir / modRel, pretty, errOut ) ) {
				return;
			}
			writtenModules.push_back( modRel );
		}

		const std::set<std::string> writtenSet( writtenModules.begin(), writtenModules.end() );
		for ( const auto& staleRel : prevOwned ) {
			if ( writtenSet.find( staleRel ) != writtenSet.end() ) {
				continue;
			}
			const std::filesystem::path stalePath = std::filesystem::weakly_canonical( outDir / staleRel, ec );
			const std::string spStr = stalePath.generic_string();
			const std::string rootStr = outRoot.generic_string();
			if ( !ec && detail::presets_engine::startsWith( spStr, rootStr ) &&
				 std::filesystem::is_regular_file( stalePath, ec ) ) {
				std::filesystem::remove( stalePath, ec );
				std::filesystem::path parent = stalePath.parent_path();
				while ( parent != outRoot &&
						detail::presets_engine::startsWith( parent.generic_string(), rootStr ) ) {
					if ( !std::filesystem::is_empty( parent, ec ) || ec ) {
						break;
					}
					std::filesystem::remove( parent, ec );
					parent = parent.parent_path();
				}
			}
		}

		std::set<std::string> mergedTags;
		uint32_t maxLayer = 5u;
		bool hasLayer = false;
		std::string summary = "Auto-materialized from: ";
		for ( size_t i = 0u; i < resolved.size(); ++i ) {
			if ( i > 0u ) {
				summary.append( " + " );
			}
			summary.append( resolved[i].id );
			if ( !hasLayer || resolved[i].recommendedStackLayer > maxLayer ) {
				maxLayer = resolved[i].recommendedStackLayer;
				hasLayer = true;
			}
			for ( const auto& t : resolved[i].tags ) {
				mergedTags.insert( t );
			}
		}

		std::string mJson = "{\n";
		mJson.append( "  \"schema_version\": " );
		detail::presets_engine::appendUint64Json( mJson, cfg.expectedManifestSchemaVersion );
		mJson.append( ",\n  \"id\": " );
		engine::core::detail::appendJsonEscapedString( mJson, "Materialized/" + outDir.filename().string() );
		mJson.append( ",\n  \"category\": \"Materialized\",\n  \"title\": " );
		engine::core::detail::appendJsonEscapedString(
			mJson, "Materialized Preset Stack (" + std::to_string( resolved.size() ) + " layers)" );
		mJson.append( ",\n  \"summary\": " );
		engine::core::detail::appendJsonEscapedString( mJson, summary );
		mJson.append( ",\n  \"recommended_stack_layer\": " );
		detail::presets_engine::appendUint64Json( mJson, maxLayer );
		mJson.append( ",\n  \"tags\": [" );
		size_t tagCount = 0u;
		for ( const auto& t : mergedTags ) {
			if ( tagCount >= 32u ) {
				break;
			}
			if ( tagCount > 0u ) {
				mJson.append( ", " );
			}
			engine::core::detail::appendJsonEscapedString( mJson, t );
			++tagCount;
		}
		mJson.append( "],\n  \"overridden_modules\": [" );
		for ( size_t i = 0u; i < writtenModules.size(); ++i ) {
			if ( i > 0u ) {
				mJson.append( ", " );
			}
			engine::core::detail::appendJsonEscapedString( mJson, writtenModules[i] );
		}
		mJson.append( "]\n}\n" );
		(void)detail::presets_engine::atomicWriteTextFile( manifestPath, mJson, errOut );
	}

public:
	explicit PresetCatalogEngine( PresetCatalogEngineConfig cfg = {} ) : cfg_( std::move( cfg ) ) {
		resolveRootsFromHint( {} );
	}

	PresetCatalogEngine( std::filesystem::path workspaceOrPresetsRoot, PresetCatalogEngineConfig cfg = {} )
		: cfg_( std::move( cfg ) ) {
		resolveRootsFromHint( workspaceOrPresetsRoot );
	}

	PresetCatalogEngine( std::filesystem::path presetsRoot, std::filesystem::path configRoot,
						 PresetCatalogEngineConfig cfg = {} )
		: cfg_( std::move( cfg ) ), workspaceRoot_( presetsRoot.parent_path().parent_path() ),
		  presetsRoot_( std::move( presetsRoot ) ), configRoot_( std::move( configRoot ) ) {}

	[[nodiscard]] const PresetCatalogEngineConfig& config() const noexcept { return cfg_; }
	[[nodiscard]] const std::filesystem::path& workspaceRoot() const noexcept { return workspaceRoot_; }
	[[nodiscard]] const std::filesystem::path& presetsRoot() const noexcept { return presetsRoot_; }
	[[nodiscard]] const std::filesystem::path& configRoot() const noexcept { return configRoot_; }
	[[nodiscard]] const std::vector<PresetEntry>& presets() const noexcept { return presets_; }
	[[nodiscard]] bool isLoaded() const noexcept { return loaded_; }
	[[nodiscard]] double lastLoadMs() const noexcept { return lastLoadMs_; }

	// High-speed parallel discovery of BOTH directory presets (`preset_manifest.json`)
	// AND compact multi-preset `*.preset_catalog.json` bundles.
	[[nodiscard]] engine::core::ConfigResult<size_t> discover( const std::filesystem::path& rootOverride = {} ) {
		const auto t0 = std::chrono::steady_clock::now();
		if ( !rootOverride.empty() ) {
			resolveRootsFromHint( rootOverride );
		}
		std::error_code ec;
		if ( !std::filesystem::exists( presetsRoot_, ec ) || !std::filesystem::is_directory( presetsRoot_, ec ) ) {
			return engine::core::configErr<size_t>( ConfigError{
				ConfigErrorCode::FileNotFound,
				presetsRoot_.string(),
				{},
				0u,
				0u,
				"presets root directory does not exist",
			} );
		}

		std::vector<std::filesystem::path> manifestPaths;
		std::vector<std::filesystem::path> catalogPaths;
		detail::presets_engine::discoverSourcesRecursive( presetsRoot_, 0u, cfg_.maxDiscoveryDepth,
														  cfg_.manifestFilename, cfg_.catalogFileSuffix,
														  manifestPaths, catalogPaths );

		const size_t hw = std::max<size_t>( 1u, std::thread::hardware_concurrency() );
		const size_t numWorkers =
			std::min<size_t>( { static_cast<size_t>( cfg_.parallelWorkerThreads ), hw, 16u } );

		// Parse directory manifests in parallel.
		std::vector<std::optional<ConfigResult<PresetEntry>>> dirSlots( manifestPaths.size() );
		if ( numWorkers > 1u && manifestPaths.size() >= 8u ) {
			std::atomic<size_t> nextDir{ 0u };
			std::vector<std::thread> workers;
			workers.reserve( std::min( numWorkers, manifestPaths.size() ) );
			detail::presets_engine::ThreadJoinGuard guard{ workers };
			for ( size_t w = 0u; w < std::min( numWorkers, manifestPaths.size() ); ++w ) {
				workers.emplace_back( [&]() {
					while ( true ) {
						const size_t i = nextDir.fetch_add( 1u, std::memory_order_relaxed );
						if ( i >= manifestPaths.size() ) {
							break;
						}
						dirSlots[i].emplace( parseDirectoryManifestEntry( manifestPaths[i] ) );
					}
				} );
			}
		} else {
			for ( size_t i = 0u; i < manifestPaths.size(); ++i ) {
				dirSlots[i].emplace( parseDirectoryManifestEntry( manifestPaths[i] ) );
			}
		}

		// Parse catalog bundles in parallel.
		std::vector<std::optional<ConfigResult<std::vector<PresetEntry>>>> catSlots( catalogPaths.size() );
		if ( numWorkers > 1u && catalogPaths.size() >= 2u ) {
			std::atomic<size_t> nextCat{ 0u };
			std::vector<std::thread> workers;
			workers.reserve( std::min( numWorkers, catalogPaths.size() ) );
			detail::presets_engine::ThreadJoinGuard guard{ workers };
			for ( size_t w = 0u; w < std::min( numWorkers, catalogPaths.size() ); ++w ) {
				workers.emplace_back( [&]() {
					while ( true ) {
						const size_t i = nextCat.fetch_add( 1u, std::memory_order_relaxed );
						if ( i >= catalogPaths.size() ) {
							break;
						}
						catSlots[i].emplace( parseCatalogEntries( catalogPaths[i] ) );
					}
				} );
			}
		} else {
			for ( size_t i = 0u; i < catalogPaths.size(); ++i ) {
				catSlots[i].emplace( parseCatalogEntries( catalogPaths[i] ) );
			}
		}

		size_t estTotal = manifestPaths.size();
		for ( size_t i = 0u; i < dirSlots.size(); ++i ) {
			if ( !dirSlots[i].has_value() ) {
				return engine::core::configErr<size_t>( ConfigError{
					ConfigErrorCode::ReadError,
					manifestPaths[i].string(),
					{},
					0u,
					0u,
					"internal error: empty manifest parse slot",
				} );
			}
			if ( !*dirSlots[i] ) {
				return engine::core::configErr<size_t>( std::move( *dirSlots[i] ).error() );
			}
		}
		for ( size_t i = 0u; i < catSlots.size(); ++i ) {
			if ( !catSlots[i].has_value() ) {
				return engine::core::configErr<size_t>( ConfigError{
					ConfigErrorCode::ReadError,
					catalogPaths[i].string(),
					{},
					0u,
					0u,
					"internal error: empty catalog parse slot",
				} );
			}
			if ( !*catSlots[i] ) {
				return engine::core::configErr<size_t>( std::move( *catSlots[i] ).error() );
			}
			estTotal += catSlots[i]->value().size();
		}

		std::vector<PresetEntry> nextPresets;
		nextPresets.reserve( estTotal );
		for ( auto& slot : dirSlots ) {
			if ( nextPresets.size() >= cfg_.maxPresetsDiscovered ) {
				return engine::core::configErr<size_t>( ConfigError{
					ConfigErrorCode::RangeViolation,
					slot->value().manifestPath.string(),
					"max_presets_discovered",
					0u,
					0u,
					"discovered presets exceed max_presets_discovered",
				} );
			}
			nextPresets.push_back( std::move( *slot ).value() );
		}
		for ( auto& slot : catSlots ) {
			for ( auto& entry : slot->value() ) {
				if ( nextPresets.size() >= cfg_.maxPresetsDiscovered ) {
					return engine::core::configErr<size_t>( ConfigError{
						ConfigErrorCode::RangeViolation,
						entry.manifestPath.string(),
						"max_presets_discovered",
						0u,
						0u,
						"discovered presets exceed max_presets_discovered",
					} );
				}
				nextPresets.push_back( std::move( entry ) );
			}
		}

		std::sort( nextPresets.begin(), nextPresets.end(), []( const PresetEntry& a, const PresetEntry& b ) {
			if ( a.recommendedStackLayer != b.recommendedStackLayer ) {
				return a.recommendedStackLayer < b.recommendedStackLayer;
			}
			return a.id < b.id;
		} );

		presets_ = std::move( nextPresets );
		rebuildIdIndex();
		loaded_ = true;
		const auto t1 = std::chrono::steady_clock::now();
		lastLoadMs_ = std::chrono::duration<double, std::milli>( t1 - t0 ).count();
		return engine::core::configOk<size_t>( presets_.size() );
	}

	// 3-stage preset ID resolution (exact ID -> relative dir -> unique case-insensitive suffix).
	[[nodiscard]] engine::core::ConfigResult<const PresetEntry*> resolvePreset( std::string_view query ) const {
		if ( auto exactIdx = findExactIdIndex( query ); exactIdx.has_value() ) {
			return engine::core::configOk<const PresetEntry*>( &presets_[*exactIdx] );
		}
		std::string cleaned = detail::presets_engine::trimAscii( query );
		while ( !cleaned.empty() && cleaned.back() == '/' ) {
			cleaned.pop_back();
		}
		if ( detail::presets_engine::startsWith( cleaned, "OrraMetal/Engine/Presets/" ) ) {
			cleaned.erase( 0u, 25u );
		} else if ( detail::presets_engine::startsWith( cleaned, "Engine/Presets/" ) ) {
			cleaned.erase( 0u, 15u );
		}
		if ( auto exactClean = findExactIdIndex( cleaned ); exactClean.has_value() ) {
			return engine::core::configOk<const PresetEntry*>( &presets_[*exactClean] );
		}
		for ( const auto& p : presets_ ) {
			if ( p.relDir == cleaned ) {
				return engine::core::configOk<const PresetEntry*>( &p );
			}
		}

		const std::string qLow = detail::presets_engine::toLowerAscii( cleaned );
		std::vector<const PresetEntry*> exactCi;
		for ( const auto& p : presets_ ) {
			if ( detail::presets_engine::toLowerAscii( p.id ) == qLow ||
				 detail::presets_engine::toLowerAscii( p.relDir ) == qLow ) {
				exactCi.push_back( &p );
			}
		}
		if ( exactCi.size() == 1u ) {
			return engine::core::configOk<const PresetEntry*>( exactCi.front() );
		}

		const std::string slashQ = "/" + qLow;
		std::vector<const PresetEntry*> suffixMatches;
		for ( const auto& p : presets_ ) {
			const std::string pidLow = detail::presets_engine::toLowerAscii( p.id );
			if ( detail::presets_engine::endsWith( pidLow, slashQ ) ||
				 ( !p.isCatalog &&
				   detail::presets_engine::toLowerAscii( p.directory.filename().generic_string() ) == qLow ) ) {
				suffixMatches.push_back( &p );
			}
		}
		if ( suffixMatches.size() == 1u ) {
			return engine::core::configOk<const PresetEntry*>( suffixMatches.front() );
		}
		if ( suffixMatches.size() > 1u ) {
			std::string sample;
			for ( size_t i = 0u; i < std::min<size_t>( suffixMatches.size(), 6u ); ++i ) {
				if ( i > 0u ) {
					sample.append( ", " );
				}
				sample.append( suffixMatches[i]->id );
			}
			return engine::core::configErr<const PresetEntry*>( ConfigError{
				ConfigErrorCode::RangeViolation,
				{},
				std::string( query ),
				0u,
				0u,
				"ambiguous preset '" + std::string( query ) + "' (" + std::to_string( suffixMatches.size() ) +
					" matches, e.g. " + sample + ")",
			} );
		}
		return engine::core::configErr<const PresetEntry*>( ConfigError{
			ConfigErrorCode::FileNotFound,
			{},
			std::string( query ),
			0u,
			0u,
			"unknown preset id '" + std::string( query ) + "'",
		} );
	}

	// Filtered listing matching `orra-presets.py list`.
	[[nodiscard]] std::vector<const PresetEntry*> list( const PresetFilterQuery& filter = {} ) const {
		const std::string catQ = detail::presets_engine::toLowerAscii( filter.category );
		const std::string domQ = detail::presets_engine::toLowerAscii( filter.domain );
		const std::string catIdQ = detail::presets_engine::toLowerAscii( filter.catalog );
		const std::string singleTagQ = detail::presets_engine::toLowerAscii( filter.tag );
		const std::string searchQ = detail::presets_engine::toLowerAscii( filter.search );

		std::vector<std::string> multiTags;
		if ( !singleTagQ.empty() ) {
			multiTags.push_back( singleTagQ );
		}
		for ( const auto& t : filter.tags ) {
			const std::string lt = detail::presets_engine::toLowerAscii( detail::presets_engine::trimAscii( t ) );
			if ( !lt.empty() ) {
				multiTags.push_back( lt );
			}
		}

		std::vector<const PresetEntry*> matched;
		for ( const auto& p : presets_ ) {
			if ( !catQ.empty() && detail::presets_engine::toLowerAscii( p.category ).find( catQ ) == std::string::npos ) {
				continue;
			}
			if ( !domQ.empty() && detail::presets_engine::toLowerAscii( p.domain ).find( domQ ) == std::string::npos ) {
				continue;
			}
			if ( !catIdQ.empty() &&
				 ( !p.isCatalog ||
				   detail::presets_engine::toLowerAscii( p.catalogId ).find( catIdQ ) == std::string::npos ) ) {
				continue;
			}
			if ( !multiTags.empty() ) {
				bool allTagsOk = true;
				for ( const auto& tf : multiTags ) {
					bool hit = false;
					for ( const auto& pt : p.tags ) {
						if ( detail::presets_engine::toLowerAscii( pt ).find( tf ) != std::string::npos ) {
							hit = true;
							break;
						}
					}
					if ( !hit ) {
						allTagsOk = false;
						break;
					}
				}
				if ( !allTagsOk ) {
					continue;
				}
			}
			if ( !searchQ.empty() ) {
				bool hit = detail::presets_engine::toLowerAscii( p.id ).find( searchQ ) != std::string::npos ||
						   detail::presets_engine::toLowerAscii( p.category ).find( searchQ ) != std::string::npos ||
						   detail::presets_engine::toLowerAscii( p.domain ).find( searchQ ) != std::string::npos ||
						   detail::presets_engine::toLowerAscii( p.catalogId ).find( searchQ ) != std::string::npos ||
						   detail::presets_engine::toLowerAscii( p.title ).find( searchQ ) != std::string::npos ||
						   detail::presets_engine::toLowerAscii( p.summary ).find( searchQ ) != std::string::npos;
				if ( !hit ) {
					for ( const auto& t : p.tags ) {
						if ( detail::presets_engine::toLowerAscii( t ).find( searchQ ) != std::string::npos ) {
							hit = true;
							break;
						}
					}
				}
				if ( !hit ) {
					for ( const auto& m : p.overriddenModules ) {
						if ( detail::presets_engine::toLowerAscii( m ).find( searchQ ) != std::string::npos ) {
							hit = true;
							break;
						}
					}
				}
				if ( !hit ) {
					continue;
				}
			}
			matched.push_back( &p );
		}

		if ( filter.limit > 0u && matched.size() > filter.limit ) {
			matched.resize( filter.limit );
		}
		return matched;
	}

	// Ranked fuzzy search matching `orra_cli/presets_cli.py search_presets`.
	[[nodiscard]] PresetSearchReport search( std::string_view query, const PresetFilterQuery& filters = {} ) const {
		const auto t0 = std::chrono::steady_clock::now();
		const std::string q = detail::presets_engine::trimAscii( query );
		const auto qTokens = detail::presets_engine::tokenizeQuery( q );
		const std::string domF = detail::presets_engine::toLowerAscii( detail::presets_engine::trimAscii( filters.domain ) );
		const std::string catF = detail::presets_engine::toLowerAscii( detail::presets_engine::trimAscii( filters.category ) );

		std::vector<std::string> tagFilters;
		if ( !filters.tag.empty() ) {
			tagFilters.push_back( detail::presets_engine::toLowerAscii( detail::presets_engine::trimAscii( filters.tag ) ) );
		}
		for ( const auto& t : filters.tags ) {
			std::string lt = detail::presets_engine::toLowerAscii( detail::presets_engine::trimAscii( t ) );
			if ( !lt.empty() ) {
				tagFilters.push_back( std::move( lt ) );
			}
		}

		std::vector<std::pair<double, size_t>> scored;
		scored.reserve( 64u );
		for ( size_t i = 0u; i < presets_.size(); ++i ) {
			const PresetEntry& p = presets_[i];
			if ( !domF.empty() && detail::presets_engine::toLowerAscii( p.domain ).find( domF ) == std::string::npos ) {
				continue;
			}
			if ( !catF.empty() && detail::presets_engine::toLowerAscii( p.category ).find( catF ) == std::string::npos ) {
				continue;
			}
			if ( !tagFilters.empty() ) {
				bool ok = true;
				for ( const auto& tf : tagFilters ) {
					bool hit = false;
					for ( const auto& pt : p.tags ) {
						if ( detail::presets_engine::toLowerAscii( pt ).find( tf ) != std::string::npos ) {
							hit = true;
							break;
						}
					}
					if ( !hit ) {
						ok = false;
						break;
					}
				}
				if ( !ok ) {
					continue;
				}
			}
			const double sc = computeFuzzyScore( q, qTokens, p );
			if ( sc > 0.0 ) {
				scored.emplace_back( sc, i );
			}
		}

		std::sort( scored.begin(), scored.end(), [&]( const auto& a, const auto& b ) {
			if ( a.first != b.first ) {
				return a.first > b.first;
			}
			const PresetEntry& pa = presets_[a.second];
			const PresetEntry& pb = presets_[b.second];
			if ( pa.recommendedStackLayer != pb.recommendedStackLayer ) {
				return pa.recommendedStackLayer < pb.recommendedStackLayer;
			}
			return pa.id < pb.id;
		} );

		const size_t effectiveLimit =
			( filters.limit > 0u ) ? std::min<size_t>( filters.limit, cfg_.maxSearchResults ) : 20u;
		const size_t take = std::min( scored.size(), effectiveLimit );
		const std::filesystem::path displayRoot =
			workspaceRoot_.has_parent_path() ? workspaceRoot_.parent_path() : workspaceRoot_;

		PresetSearchReport report{};
		report.query = q;
		report.totalPresets = presets_.size();
		report.totalMatches = scored.size();
		report.hits.reserve( take );
		for ( size_t i = 0u; i < take; ++i ) {
			const size_t idx = scored[i].second;
			const PresetEntry& p = presets_[idx];
			report.hits.push_back( PresetSearchHit{
				idx,
				p.id,
				scored[i].first,
				p.title,
				p.summary,
				p.category,
				p.domain,
				p.recommendedStackLayer,
				p.recommendedStackLayerLabel,
				p.tags,
				p.overriddenModules,
				p.sourceRel( displayRoot ),
				p.isCatalog,
			} );
		}
		const auto t1 = std::chrono::steady_clock::now();
		report.elapsedMs = std::chrono::duration<double, std::milli>( t1 - t0 ).count();
		return report;
	}

	// Inspects a preset's metadata and exact base -> preset leaf diffs.
	[[nodiscard]] engine::core::ConfigResult<PresetInspectReport> inspect( std::string_view presetId ) const {
		auto resolved = resolvePreset( presetId );
		if ( !resolved ) {
			return engine::core::configErr<PresetInspectReport>( std::move( resolved ).error() );
		}
		const PresetEntry& entry = *resolved.value();
		auto overlaysRes = loadOverlaysForEntry( entry );
		if ( !overlaysRes ) {
			return engine::core::configErr<PresetInspectReport>( std::move( overlaysRes ).error() );
		}

		const std::filesystem::path displayRoot =
			workspaceRoot_.has_parent_path() ? workspaceRoot_.parent_path() : workspaceRoot_;
		PresetInspectReport report{};
		report.entry = entry;
		report.sourceRel = entry.sourceRel( displayRoot );

		for ( const auto& [modRel, ovObj] : overlaysRes.value() ) {
			const std::filesystem::path basePath = configRoot_ / modRel;
			auto baseDoc = engine::core::parseConfigFile( basePath );
			if ( !baseDoc ) {
				return engine::core::configErr<PresetInspectReport>( std::move( baseDoc ).error() );
			}
			if ( !baseDoc.value().isObject() ) {
				return engine::core::configErr<PresetInspectReport>( ConfigError{
					ConfigErrorCode::TypeMismatch,
					basePath.string(),
					modRel,
					baseDoc.value().line(),
					baseDoc.value().column(),
					"base config root must be an object",
				} );
			}
			const ConfigObject& baseObj = baseDoc.value().asObject();

			PresetModuleInspect modInspect{};
			modInspect.moduleRel = modRel;
			const auto leaves = detail::presets_engine::flattenLeavesSorted( ovObj );
			for ( const auto& [dotKey, ovValPtr] : leaves ) {
				if ( dotKey == "schema_version" ) {
					continue;
				}
				const ConfigValue* baseValPtr = detail::presets_engine::lookupDotPath( baseObj, dotKey );
				const bool hasBase = ( baseValPtr != nullptr );
				const bool changed = !hasBase || !detail::presets_engine::configValuesStrictlyEqual( *baseValPtr, *ovValPtr );
				modInspect.entries.push_back( PresetLeafInspectEntry{
					dotKey,
					hasBase ? detail::presets_engine::serializeValueCompact( *baseValPtr ) : std::string( "\"<MISSING>\"" ),
					detail::presets_engine::serializeValueCompact( *ovValPtr ),
					hasBase,
					changed,
				} );
				++report.totalLeafKeys;
				if ( changed ) {
					++report.changedLeafKeys;
				}
			}
			report.modules.push_back( std::move( modInspect ) );
		}

		std::string js = "{\n  \"id\": ";
		engine::core::detail::appendJsonEscapedString( js, entry.id );
		js.append( ",\n  \"source_kind\": " );
		engine::core::detail::appendJsonEscapedString( js, presetSourceKindName( entry.sourceKind() ) );
		js.append( ",\n  \"source\": " );
		engine::core::detail::appendJsonEscapedString( js, report.sourceRel );
		js.append( ",\n  \"total_leaf_keys\": " );
		detail::presets_engine::appendUint64Json( js, report.totalLeafKeys );
		js.append( ",\n  \"changed_leaf_keys\": " );
		detail::presets_engine::appendUint64Json( js, report.changedLeafKeys );
		js.append( ",\n  \"modules\": [" );
		for ( size_t mi = 0u; mi < report.modules.size(); ++mi ) {
			if ( mi > 0u ) {
				js.push_back( ',' );
			}
			js.append( "\n    {\"module\": " );
			engine::core::detail::appendJsonEscapedString( js, report.modules[mi].moduleRel );
			js.append( ", \"entries\": [" );
			for ( size_t ei = 0u; ei < report.modules[mi].entries.size(); ++ei ) {
				if ( ei > 0u ) {
					js.push_back( ',' );
				}
				const auto& e = report.modules[mi].entries[ei];
				js.append( "{\"key\": " );
				engine::core::detail::appendJsonEscapedString( js, e.key );
				js.append( ", \"base\": " );
				js.append( e.baseJson );
				js.append( ", \"preset\": " );
				js.append( e.presetJson );
				js.append( ", \"changed\": " );
				js.append( e.changed ? "true" : "false" );
				js.push_back( '}' );
			}
			js.append( "]}" );
		}
		js.append( "\n  ]\n}\n" );
		report.reportJson = std::move( js );
		return engine::core::configOk<PresetInspectReport>( std::move( report ) );
	}

	// Computes library statistics matching `orra-presets.py stats`.
	[[nodiscard]] PresetCatalogStats stats( std::span<const PresetEntry* const> subset ) const {
		PresetCatalogStats out{};
		out.counts.totalPresets = presets_.size();
		out.counts.matchedPresets = subset.size();
		out.counts.loadTimeMs = lastLoadMs_;

		std::map<std::string, size_t> tagCounts;
		for ( const PresetEntry* p : subset ) {
			if ( p == nullptr ) {
				continue;
			}
			if ( p->isCatalog ) {
				++out.counts.catalogPresets;
				++out.byCatalog[p->catalogId];
				if ( p->inlineOverrides != nullptr ) {
					for ( const auto& ov : *p->inlineOverrides ) {
						out.counts.catalogLeafOverrides += detail::presets_engine::countLeavesRecursive( ov.patch );
					}
				}
			} else {
				++out.counts.directoryPresets;
			}
			++out.byCategory[p->category];
			if ( !p->domain.empty() ) {
				++out.byDomain[p->domain];
			}
			++out.byStackLayer[p->recommendedStackLayer];
			for ( const auto& t : p->tags ) {
				++tagCounts[t];
			}
			for ( const auto& m : p->overriddenModules ) {
				++out.modulesTouched[m];
			}
		}
		out.counts.catalogFiles = out.byCatalog.size();
		out.counts.uniqueModulesTouched = out.modulesTouched.size();

		out.topTags.assign( tagCounts.begin(), tagCounts.end() );
		std::sort( out.topTags.begin(), out.topTags.end(), []( const auto& a, const auto& b ) {
			if ( a.second != b.second ) {
				return a.second > b.second;
			}
			return a.first < b.first;
		} );

		std::string js = "{\n  \"matched_presets\": ";
		detail::presets_engine::appendUint64Json( js, out.counts.matchedPresets );
		js.append( ",\n  \"total_presets\": " );
		detail::presets_engine::appendUint64Json( js, out.counts.totalPresets );
		js.append( ",\n  \"directory_presets\": " );
		detail::presets_engine::appendUint64Json( js, out.counts.directoryPresets );
		js.append( ",\n  \"catalog_presets\": " );
		detail::presets_engine::appendUint64Json( js, out.counts.catalogPresets );
		js.append( ",\n  \"catalog_files\": " );
		detail::presets_engine::appendUint64Json( js, out.counts.catalogFiles );
		js.append( ",\n  \"unique_modules_touched\": " );
		detail::presets_engine::appendUint64Json( js, out.counts.uniqueModulesTouched );
		js.append( ",\n  \"catalog_leaf_overrides\": " );
		detail::presets_engine::appendUint64Json( js, out.counts.catalogLeafOverrides );
		js.append( ",\n  \"load_time_ms\": " );
		detail::presets_engine::appendDoubleJson( js, out.counts.loadTimeMs );
		js.append( "\n}\n" );
		out.reportJson = std::move( js );
		return out;
	}

	[[nodiscard]] PresetCatalogStats stats() const {
		std::vector<const PresetEntry*> all;
		all.reserve( presets_.size() );
		for ( const auto& p : presets_ ) {
			all.push_back( &p );
		}
		return stats( all );
	}

	// Strictly validates ALL directory presets AND `.preset_catalog.json` bundles
	// against live `Engine/Config/**` schemas in parallel across worker threads.
	[[nodiscard]] PresetValidationReport validateCatalog( const std::filesystem::path& optionalSubpath = {} ) const {
		const auto t0 = std::chrono::steady_clock::now();
		PresetValidationReport report{};
		const std::filesystem::path displayRoot =
			workspaceRoot_.has_parent_path() ? workspaceRoot_.parent_path() : workspaceRoot_;

		std::vector<std::filesystem::path> manifestPaths;
		std::vector<std::filesystem::path> catalogPaths;
		std::error_code ec;

		if ( !optionalSubpath.empty() ) {
			std::string rawSub = detail::presets_engine::trimAscii( optionalSubpath.generic_string() );
			while ( !rawSub.empty() && rawSub.back() == '/' ) {
				rawSub.pop_back();
			}
			if ( detail::presets_engine::startsWith( rawSub, "OrraMetal/Engine/Presets/" ) ) {
				rawSub.erase( 0u, 25u );
			} else if ( detail::presets_engine::startsWith( rawSub, "Engine/Presets/" ) ) {
				rawSub.erase( 0u, 15u );
			}
			std::filesystem::path candidate = presetsRoot_ / rawSub;
			if ( !std::filesystem::exists( candidate, ec ) ) {
				if ( std::filesystem::exists( optionalSubpath, ec ) ) {
					candidate = optionalSubpath;
				}
			}
			report.targetLabel = detail::presets_engine::relDisplay( candidate, displayRoot );
			if ( std::filesystem::is_regular_file( candidate, ec ) ) {
				const std::string fname = candidate.filename().generic_string();
				if ( detail::presets_engine::endsWith( fname, cfg_.catalogFileSuffix ) ) {
					catalogPaths.push_back( candidate );
				} else if ( fname == cfg_.manifestFilename ) {
					manifestPaths.push_back( candidate );
				} else {
					report.errors.push_back( PresetValidationError{
						report.targetLabel,
						{},
						PresetValidationCode::UnexpectedJsonFile,
						"file is neither '" + cfg_.manifestFilename + "' nor '*" + cfg_.catalogFileSuffix + "'",
						0u,
						0u,
					} );
					report.counts.errorCount = report.errors.size();
					return report;
				}
			} else if ( std::filesystem::is_directory( candidate, ec ) ) {
				detail::presets_engine::discoverSourcesRecursive( candidate, 0u, cfg_.maxDiscoveryDepth,
																  cfg_.manifestFilename, cfg_.catalogFileSuffix,
																  manifestPaths, catalogPaths );
			} else {
				report.errors.push_back( PresetValidationError{
					report.targetLabel,
					{},
					PresetValidationCode::FileNotFound,
					"validation path does not exist",
					0u,
					0u,
				} );
				report.counts.errorCount = report.errors.size();
				return report;
			}
		} else {
			report.targetLabel = detail::presets_engine::relDisplay( presetsRoot_, displayRoot );
			detail::presets_engine::discoverSourcesRecursive( presetsRoot_, 0u, cfg_.maxDiscoveryDepth,
															  cfg_.manifestFilename, cfg_.catalogFileSuffix,
															  manifestPaths, catalogPaths );
		}

		if ( manifestPaths.empty() && catalogPaths.empty() ) {
			report.errors.push_back( PresetValidationError{
				report.targetLabel,
				{},
				PresetValidationCode::FileNotFound,
				"zero '" + cfg_.manifestFilename + "' or '*" + cfg_.catalogFileSuffix + "' files discovered",
				0u,
				0u,
			} );
			report.counts.errorCount = report.errors.size();
			return report;
		}

		// Preload all base Engine/Config/** schemas once into an immutable map for lock-free reads.
		const auto baseMap = preloadAllBaseConfigs();

		const size_t hw = std::max<size_t>( 1u, std::thread::hardware_concurrency() );
		const size_t numWorkers =
			std::min<size_t>( { static_cast<size_t>( cfg_.parallelWorkerThreads ), hw, 16u } );

		std::vector<SingleManifestValResult> dirResults( manifestPaths.size() );
		if ( numWorkers > 1u && manifestPaths.size() >= 8u ) {
			std::atomic<size_t> nextDir{ 0u };
			std::vector<std::thread> workers;
			workers.reserve( std::min( numWorkers, manifestPaths.size() ) );
			detail::presets_engine::ThreadJoinGuard guard{ workers };
			for ( size_t w = 0u; w < std::min( numWorkers, manifestPaths.size() ); ++w ) {
				workers.emplace_back( [&]() {
					while ( true ) {
						const size_t i = nextDir.fetch_add( 1u, std::memory_order_relaxed );
						if ( i >= manifestPaths.size() ) {
							break;
						}
						dirResults[i] = validateOneDirectoryManifest( manifestPaths[i], baseMap );
					}
				} );
			}
		} else {
			for ( size_t i = 0u; i < manifestPaths.size(); ++i ) {
				dirResults[i] = validateOneDirectoryManifest( manifestPaths[i], baseMap );
			}
		}

		std::vector<SingleCatalogValResult> catResults( catalogPaths.size() );
		if ( numWorkers > 1u && catalogPaths.size() >= 2u ) {
			std::atomic<size_t> nextCat{ 0u };
			std::vector<std::thread> workers;
			workers.reserve( std::min( numWorkers, catalogPaths.size() ) );
			detail::presets_engine::ThreadJoinGuard guard{ workers };
			for ( size_t w = 0u; w < std::min( numWorkers, catalogPaths.size() ); ++w ) {
				workers.emplace_back( [&]() {
					while ( true ) {
						const size_t i = nextCat.fetch_add( 1u, std::memory_order_relaxed );
						if ( i >= catalogPaths.size() ) {
							break;
						}
						catResults[i] = validateOneCatalogBundle( catalogPaths[i], baseMap );
					}
				} );
			}
		} else {
			for ( size_t i = 0u; i < catalogPaths.size(); ++i ) {
				catResults[i] = validateOneCatalogBundle( catalogPaths[i], baseMap );
			}
		}

		// Deterministic merge + global duplicate preset ID check.
		std::unordered_map<std::string, std::string> seenIds;
		seenIds.reserve( 8192u );

		report.counts.directoryPresets = manifestPaths.size();
		report.counts.catalogFiles = catalogPaths.size();

		for ( auto& dr : dirResults ) {
			report.counts.overlaysValidated += dr.overlays;
			report.counts.leafKeysValidated += dr.leaves;
			if ( dr.presetId.has_value() ) {
				auto [it, inserted] = seenIds.emplace( *dr.presetId, dr.manifestRel );
				if ( !inserted ) {
					report.errors.push_back( PresetValidationError{
						dr.manifestRel,
						"id",
						PresetValidationCode::DuplicatePresetId,
						"duplicate preset id '" + *dr.presetId + "' (already defined in " + it->second + ")",
						0u,
						0u,
					} );
				}
			}
			for ( auto& e : dr.errors ) {
				report.errors.push_back( std::move( e ) );
			}
		}

		for ( auto& cr : catResults ) {
			report.counts.catalogPresets += cr.presets;
			report.counts.overlaysValidated += cr.overlays;
			report.counts.leafKeysValidated += cr.leaves;
			for ( const auto& [pid, cfile, kp] : cr.definedIds ) {
				auto [it, inserted] = seenIds.emplace( pid, cfile + "#" + kp );
				if ( !inserted ) {
					report.errors.push_back( PresetValidationError{
						cfile,
						kp,
						PresetValidationCode::DuplicatePresetId,
						"duplicate preset id '" + pid + "' (already defined in " + it->second + ")",
						0u,
						0u,
					} );
				}
			}
			for ( auto& e : cr.errors ) {
				report.errors.push_back( std::move( e ) );
			}
		}

		report.counts.totalPresets = report.counts.directoryPresets + report.counts.catalogPresets;
		report.counts.errorCount = report.errors.size();
		const auto t1 = std::chrono::steady_clock::now();
		report.counts.elapsedMs = std::chrono::duration<double, std::milli>( t1 - t0 ).count();

		std::string js = "{\n  \"ok\": ";
		js.append( report.counts.errorCount == 0u ? "true" : "false" );
		js.append( ",\n  \"target\": " );
		engine::core::detail::appendJsonEscapedString( js, report.targetLabel );
		js.append( ",\n  \"presets_validated\": " );
		detail::presets_engine::appendUint64Json( js, report.counts.totalPresets );
		js.append( ",\n  \"directory_presets_validated\": " );
		detail::presets_engine::appendUint64Json( js, report.counts.directoryPresets );
		js.append( ",\n  \"catalog_files_validated\": " );
		detail::presets_engine::appendUint64Json( js, report.counts.catalogFiles );
		js.append( ",\n  \"catalog_presets_validated\": " );
		detail::presets_engine::appendUint64Json( js, report.counts.catalogPresets );
		js.append( ",\n  \"overlays_validated\": " );
		detail::presets_engine::appendUint64Json( js, report.counts.overlaysValidated );
		js.append( ",\n  \"leaf_keys_validated\": " );
		detail::presets_engine::appendUint64Json( js, report.counts.leafKeysValidated );
		js.append( ",\n  \"elapsed_ms\": " );
		detail::presets_engine::appendDoubleJson( js, report.counts.elapsedMs );
		js.append( ",\n  \"error_count\": " );
		detail::presets_engine::appendUint64Json( js, report.counts.errorCount );
		js.append( "\n}\n" );
		report.reportJson = std::move( js );
		return report;
	}

	// Deep-merges an ordered stack of presets, detects multi-layer leaf conflicts,
	// optionally materializes to disk, and generates JSON / C++20 / env exports.
	[[nodiscard]] engine::core::ConfigResult<StackMergeReport> stackMerge( const StackMergeOptions& opts ) const {
		const auto t0 = std::chrono::steady_clock::now();
		if ( opts.presetIds.empty() ) {
			return engine::core::configErr<StackMergeReport>( ConfigError{
				ConfigErrorCode::RangeViolation,
				{},
				"preset_ids",
				0u,
				0u,
				"preset stack must contain at least one preset ID",
			} );
		}
		if ( opts.presetIds.size() > cfg_.maxStackDepth ) {
			return engine::core::configErr<StackMergeReport>( ConfigError{
				ConfigErrorCode::RangeViolation,
				{},
				"preset_ids",
				0u,
				0u,
				"preset stack size " + std::to_string( opts.presetIds.size() ) + " exceeds max_stack_depth (" +
					std::to_string( cfg_.maxStackDepth ) + ")",
			} );
		}

		StackMergeReport report{};
		report.resolvedIds.reserve( opts.presetIds.size() );
		report.resolvedEntries.reserve( opts.presetIds.size() );

		for ( const auto& q : opts.presetIds ) {
			const PresetEntry* found = nullptr;
			if ( opts.allowShorthandResolution ) {
				auto r = resolvePreset( q );
				if ( !r ) {
					return engine::core::configErr<StackMergeReport>( std::move( r ).error() );
				}
				found = r.value();
			} else {
				auto idx = findExactIdIndex( q );
				if ( !idx.has_value() ) {
					return engine::core::configErr<StackMergeReport>( ConfigError{
						ConfigErrorCode::FileNotFound,
						{},
						q,
						0u,
						0u,
						"unknown preset id '" + q + "'",
					} );
				}
				found = &presets_[*idx];
			}
			report.resolvedIds.push_back( found->id );
			report.resolvedEntries.push_back( *found );
			if ( found->isCatalog ) {
				report.containsCatalogPresets = true;
			}
		}

		std::map<std::string, ConfigObject> baseByModule;
		std::map<std::string, ConfigObject> mergedByModule;
		std::map<std::string, ConfigObject> mergedOverlaysOnly;
		std::map<std::pair<std::string, std::string>, std::vector<StackLeafWriter>> leafWriters;

		for ( size_t li = 0u; li < report.resolvedEntries.size(); ++li ) {
			const PresetEntry& preset = report.resolvedEntries[li];
			const uint32_t layerNum = static_cast<uint32_t>( li + 1u );
			auto ovsRes = loadOverlaysForEntry( preset );
			if ( !ovsRes ) {
				return engine::core::configErr<StackMergeReport>( std::move( ovsRes ).error() );
			}
			for ( const auto& [modRel, ovObj] : ovsRes.value() ) {
				if ( baseByModule.find( modRel ) == baseByModule.end() ) {
					const std::filesystem::path basePath = configRoot_ / modRel;
					auto baseDoc = engine::core::parseConfigFile( basePath );
					if ( !baseDoc ) {
						return engine::core::configErr<StackMergeReport>( std::move( baseDoc ).error() );
					}
					if ( !baseDoc.value().isObject() ) {
						return engine::core::configErr<StackMergeReport>( ConfigError{
							ConfigErrorCode::TypeMismatch,
							basePath.string(),
							modRel,
							baseDoc.value().line(),
							baseDoc.value().column(),
							"base config root must be an object",
						} );
					}
					ConfigValue bv = std::move( baseDoc ).value();
					mergedByModule.emplace( modRel, bv.asObject().clone() );
					baseByModule.emplace( modRel, std::move( bv.asObjectMutable() ) );
					mergedOverlaysOnly.emplace( modRel, ConfigObject{} );
				}

				auto m1 = engine::core::detail::mergeConfigObjectInPlace( mergedByModule[modRel], ovObj,
																		 preset.id, {}, 0u );
				if ( !m1 ) {
					return engine::core::configErr<StackMergeReport>( std::move( m1 ).error() );
				}
				auto m2 = engine::core::detail::mergeConfigObjectInPlace( mergedOverlaysOnly[modRel], ovObj,
																		 preset.id, {}, 0u );
				if ( !m2 ) {
					return engine::core::configErr<StackMergeReport>( std::move( m2 ).error() );
				}

				const auto leaves = detail::presets_engine::flattenLeavesSorted( ovObj );
				for ( const auto& [dotKey, valPtr] : leaves ) {
					if ( dotKey == "schema_version" ) {
						continue;
					}
					leafWriters[{ modRel, dotKey }].push_back( StackLeafWriter{
						layerNum,
						preset.id,
						detail::presets_engine::serializeValueCompact( *valPtr ),
						valPtr->kind(),
					} );
				}
			}
		}

		for ( const auto& [modRel, ovObj] : mergedOverlaysOnly ) {
			report.modulesTouched.push_back( modRel );
			report.mergedModuleOverlaysJson.emplace( modRel,
													 detail::presets_engine::serializeObjectPretty( ovObj ) );
		}
		report.totalLeafOverrides = leafWriters.size();

		for ( const auto& [keyPair, writers] : leafWriters ) {
			const auto& [modRel, dotKey] = keyPair;
			const ConfigValue* baseValPtr = detail::presets_engine::lookupDotPath( baseByModule[modRel], dotKey );
			const std::string baseJson =
				( baseValPtr != nullptr ) ? detail::presets_engine::serializeValueCompact( *baseValPtr ) : "null";
			const StackLeafWriter& winner = writers.back();

			report.effectiveLeaves.push_back( StackEffectiveLeaf{
				modRel,
				dotKey,
				baseJson,
				winner.valueJson,
				winner.presetId,
			} );

			if ( writers.size() > 1u ) {
				bool allEqual = true;
				for ( const auto& w : writers ) {
					if ( w.valueKind != winner.valueKind || w.valueJson != winner.valueJson ) {
						allEqual = false;
						break;
					}
				}
				if ( !allEqual ) {
					++report.nonIdenticalConflictCount;
				}
				report.conflicts.push_back( StackLeafConflict{
					modRel,
					dotKey,
					baseJson,
					allEqual,
					writers,
					winner.layerIndex,
					winner.presetId,
					winner.valueJson,
				} );
			}
		}

		if ( opts.materializeToDisk && !opts.exportDir.empty() ) {
			std::string matErr;
			materializeStackToDir( opts.exportDir, report.resolvedEntries, mergedOverlaysOnly, baseByModule, cfg_,
								   matErr );
			if ( !matErr.empty() ) {
				return engine::core::configErr<StackMergeReport>( ConfigError{
					ConfigErrorCode::ReadError,
					opts.exportDir.string(),
					{},
					0u,
					0u,
					matErr,
				} );
			}
			std::error_code ec;
			const std::filesystem::path absOut = std::filesystem::weakly_canonical( opts.exportDir, ec );
			report.materializedDir = ec ? opts.exportDir : absOut;
		}

		const std::filesystem::path displayRoot =
			workspaceRoot_.has_parent_path() ? workspaceRoot_.parent_path() : workspaceRoot_;
		if ( !report.materializedDir.empty() ) {
			report.envExport = "ORRA_CONFIG_OVERRIDES=" + report.materializedDir.generic_string();
		} else if ( !report.containsCatalogPresets ) {
			report.envExport = "ORRA_CONFIG_OVERRIDES=";
			for ( size_t i = 0u; i < report.resolvedEntries.size(); ++i ) {
				if ( i > 0u ) {
					report.envExport.push_back( ':' );
				}
				report.envExport.append(
					detail::presets_engine::relDisplay( report.resolvedEntries[i].directory, displayRoot ) );
			}
		} else {
			report.envExport = "# Stack contains catalog preset(s): pass exportDir + materializeToDisk=true to "
							   "materialize an ORRA_CONFIG_OVERRIDES directory, or use cppExport.";
		}
		report.cppExport = detail::presets_engine::formatApplyStackCpp( report.resolvedIds );

		std::string js = "{\n  \"stack\": [";
		for ( size_t i = 0u; i < report.resolvedIds.size(); ++i ) {
			if ( i > 0u ) {
				js.append( ", " );
			}
			engine::core::detail::appendJsonEscapedString( js, report.resolvedIds[i] );
		}
		js.append( "],\n  \"contains_catalog_presets\": " );
		js.append( report.containsCatalogPresets ? "true" : "false" );
		js.append( ",\n  \"modules_touched_count\": " );
		detail::presets_engine::appendUint64Json( js, report.modulesTouched.size() );
		js.append( ",\n  \"total_leaf_overrides\": " );
		detail::presets_engine::appendUint64Json( js, report.totalLeafOverrides );
		js.append( ",\n  \"conflict_count\": " );
		detail::presets_engine::appendUint64Json( js, report.conflicts.size() );
		js.append( ",\n  \"non_identical_conflict_count\": " );
		detail::presets_engine::appendUint64Json( js, report.nonIdenticalConflictCount );
		js.append( ",\n  \"env\": " );
		engine::core::detail::appendJsonEscapedString( js, report.envExport );
		js.append( ",\n  \"cpp\": " );
		engine::core::detail::appendJsonEscapedString( js, report.cppExport );
		js.append( ",\n  \"conflicts\": [" );
		for ( size_t ci = 0u; ci < report.conflicts.size(); ++ci ) {
			if ( ci > 0u ) {
				js.push_back( ',' );
			}
			const auto& c = report.conflicts[ci];
			js.append( "\n    {\"module\": " );
			engine::core::detail::appendJsonEscapedString( js, c.moduleRel );
			js.append( ", \"key\": " );
			engine::core::detail::appendJsonEscapedString( js, c.key );
			js.append( ", \"base\": " );
			js.append( c.baseJson );
			js.append( ", \"identical_values\": " );
			js.append( c.identicalValues ? "true" : "false" );
			js.append( ", \"winner_preset\": " );
			engine::core::detail::appendJsonEscapedString( js, c.winnerPresetId );
			js.append( ", \"winner_value\": " );
			js.append( c.winnerValueJson );
			js.push_back( '}' );
		}
		js.append( "\n  ]\n}\n" );
		report.reportJson = std::move( js );

		const auto t1 = std::chrono::steady_clock::now();
		report.elapsedMs = std::chrono::duration<double, std::milli>( t1 - t0 ).count();
		return engine::core::configOk<StackMergeReport>( std::move( report ) );
	}

	// Exact leaf-level diff between two presets matching `orra_cli/presets_cli.py diff_presets`.
	[[nodiscard]] engine::core::ConfigResult<PresetDiffReport> diffPresets( std::string_view idA,
																			std::string_view idB ) const {
		const auto t0 = std::chrono::steady_clock::now();
		auto ra = resolvePreset( idA );
		if ( !ra ) {
			return engine::core::configErr<PresetDiffReport>( std::move( ra ).error() );
		}
		auto rb = resolvePreset( idB );
		if ( !rb ) {
			return engine::core::configErr<PresetDiffReport>( std::move( rb ).error() );
		}
		const PresetEntry& pa = *ra.value();
		const PresetEntry& pb = *rb.value();

		auto ovaRes = loadOverlaysForEntry( pa );
		if ( !ovaRes ) {
			return engine::core::configErr<PresetDiffReport>( std::move( ovaRes ).error() );
		}
		auto ovbRes = loadOverlaysForEntry( pb );
		if ( !ovbRes ) {
			return engine::core::configErr<PresetDiffReport>( std::move( ovbRes ).error() );
		}

		std::set<std::string> allMods;
		for ( const auto& [m, _] : ovaRes.value() ) {
			(void)_;
			allMods.insert( m );
		}
		for ( const auto& [m, _] : ovbRes.value() ) {
			(void)_;
			allMods.insert( m );
		}

		PresetDiffReport report{};
		report.presetA = pa;
		report.presetB = pb;
		report.modulesCompared = allMods.size();

		for ( const auto& mod : allMods ) {
			ConfigObject emptyObj{};
			const ConfigObject* baseObjPtr = &emptyObj;
			std::optional<ConfigValue> baseDocHolder;
			if ( auto baseDoc = engine::core::parseConfigFile( configRoot_ / mod );
				 baseDoc && baseDoc.value().isObject() ) {
				baseDocHolder.emplace( std::move( baseDoc ).value() );
				baseObjPtr = &baseDocHolder->asObject();
			}

			std::map<std::string, const ConfigValue*> leavesA;
			if ( auto itA = ovaRes.value().find( mod ); itA != ovaRes.value().end() ) {
				for ( const auto& [k, v] : detail::presets_engine::flattenLeavesSorted( itA->second ) ) {
					leavesA.emplace( k, v );
				}
			}
			std::map<std::string, const ConfigValue*> leavesB;
			if ( auto itB = ovbRes.value().find( mod ); itB != ovbRes.value().end() ) {
				for ( const auto& [k, v] : detail::presets_engine::flattenLeavesSorted( itB->second ) ) {
					leavesB.emplace( k, v );
				}
			}

			std::set<std::string> allKeys;
			for ( const auto& [k, _] : leavesA ) {
				(void)_;
				allKeys.insert( k );
			}
			for ( const auto& [k, _] : leavesB ) {
				(void)_;
				allKeys.insert( k );
			}

			for ( const auto& key : allKeys ) {
				if ( key == "schema_version" ) {
					continue;
				}
				const auto itA = leavesA.find( key );
				const auto itB = leavesB.find( key );
				const bool inA = ( itA != leavesA.end() );
				const bool inB = ( itB != leavesB.end() );
				const ConfigValue* basePtr = detail::presets_engine::lookupDotPath( *baseObjPtr, key );
				const bool hasBase = ( basePtr != nullptr );
				const std::string baseJson =
					hasBase ? detail::presets_engine::serializeValueCompact( *basePtr ) : "null";

				if ( inA && !inB ) {
					++report.onlyInAKeys;
					report.leafDiffs.push_back( PresetLeafDiff{
						mod,
						key,
						PresetLeafDiffKind::OnlyInA,
						baseJson,
						detail::presets_engine::serializeValueCompact( *itA->second ),
						baseJson,
						hasBase,
					} );
				} else if ( inB && !inA ) {
					++report.onlyInBKeys;
					report.leafDiffs.push_back( PresetLeafDiff{
						mod,
						key,
						PresetLeafDiffKind::OnlyInB,
						baseJson,
						baseJson,
						detail::presets_engine::serializeValueCompact( *itB->second ),
						hasBase,
					} );
				} else if ( !detail::presets_engine::configValuesStrictlyEqual( *itA->second, *itB->second ) ) {
					++report.changedKeys;
					report.leafDiffs.push_back( PresetLeafDiff{
						mod,
						key,
						PresetLeafDiffKind::Changed,
						baseJson,
						detail::presets_engine::serializeValueCompact( *itA->second ),
						detail::presets_engine::serializeValueCompact( *itB->second ),
						hasBase,
					} );
				} else {
					++report.identicalOverriddenKeys;
					const std::string vJson = detail::presets_engine::serializeValueCompact( *itA->second );
					report.identicalLeaves.push_back( PresetLeafDiff{
						mod,
						key,
						PresetLeafDiffKind::Identical,
						baseJson,
						vJson,
						vJson,
						hasBase,
					} );
				}
			}
		}

		report.metadataDiff.categoryA = pa.category;
		report.metadataDiff.categoryB = pb.category;
		report.metadataDiff.categorySame = ( pa.category == pb.category );
		report.metadataDiff.domainA = pa.domain;
		report.metadataDiff.domainB = pb.domain;
		report.metadataDiff.domainSame = ( pa.domain == pb.domain );
		report.metadataDiff.stackLayerA = pa.recommendedStackLayer;
		report.metadataDiff.stackLayerB = pb.recommendedStackLayer;
		report.metadataDiff.stackLayerSame = ( pa.recommendedStackLayer == pb.recommendedStackLayer );

		const std::set<std::string> tagsA( pa.tags.begin(), pa.tags.end() );
		const std::set<std::string> tagsB( pb.tags.begin(), pb.tags.end() );
		for ( const auto& t : tagsA ) {
			if ( tagsB.find( t ) == tagsB.end() ) {
				report.metadataDiff.tagsOnlyInA.push_back( t );
			} else {
				report.metadataDiff.tagsShared.push_back( t );
			}
		}
		for ( const auto& t : tagsB ) {
			if ( tagsA.find( t ) == tagsA.end() ) {
				report.metadataDiff.tagsOnlyInB.push_back( t );
			}
		}

		std::string js = "{\n  \"preset_a\": ";
		engine::core::detail::appendJsonEscapedString( js, pa.id );
		js.append( ",\n  \"preset_b\": " );
		engine::core::detail::appendJsonEscapedString( js, pb.id );
		js.append( ",\n  \"modules_compared\": " );
		detail::presets_engine::appendUint64Json( js, report.modulesCompared );
		js.append( ",\n  \"changed_keys\": " );
		detail::presets_engine::appendUint64Json( js, report.changedKeys );
		js.append( ",\n  \"only_in_a_keys\": " );
		detail::presets_engine::appendUint64Json( js, report.onlyInAKeys );
		js.append( ",\n  \"only_in_b_keys\": " );
		detail::presets_engine::appendUint64Json( js, report.onlyInBKeys );
		js.append( ",\n  \"identical_overridden_keys\": " );
		detail::presets_engine::appendUint64Json( js, report.identicalOverriddenKeys );
		js.append( "\n}\n" );
		report.reportJson = std::move( js );

		const auto t1 = std::chrono::steady_clock::now();
		report.elapsedMs = std::chrono::duration<double, std::milli>( t1 - t0 ).count();
		return engine::core::configOk<PresetDiffReport>( std::move( report ) );
	}

	// 7-Axis Combinatorial Multi-Layer Recipe Explorer matching `orra-presets.py compose`.
	[[nodiscard]] engine::core::ConfigResult<ComposeRecipeReport>
	composeRecipe( const ComposeRecipeOptions& opts = {} ) const {
		const auto t0 = std::chrono::steady_clock::now();
		const uint32_t requestedCount =
			std::min<uint32_t>( std::max<uint32_t>( 1u, opts.count ), cfg_.maxComposeRecipes );

		std::array<std::vector<const PresetEntry*>, kComposeAxisCount> pools{};
		for ( const auto& p : presets_ ) {
			const std::string domLow = detail::presets_engine::toLowerAscii( p.domain );
			const bool isSub = detail::presets_engine::startsWith( p.category, "Subsystems" );
			if ( p.category == "Performance" ) {
				pools[static_cast<size_t>( ComposeAxis::Perf )].push_back( &p );
			}
			if ( p.category == "Genre" ) {
				pools[static_cast<size_t>( ComposeAxis::Genre )].push_back( &p );
			}
			if ( p.domain == "CinemaLensesAndGates" || ( isSub && domLow.find( "camera" ) != std::string::npos ) ) {
				pools[static_cast<size_t>( ComposeAxis::Camera )].push_back( &p );
			}
			if ( p.domain == "FilmStocksFiltersAndColor" ||
				 ( isSub && domLow.find( "color" ) != std::string::npos ) ) {
				pools[static_cast<size_t>( ComposeAxis::Color )].push_back( &p );
			}
			if ( p.domain == "LightingSkyAndAtmosphere" ||
				 ( isSub && domLow.find( "lighting" ) != std::string::npos ) ) {
				pools[static_cast<size_t>( ComposeAxis::Lighting )].push_back( &p );
			}
			if ( p.domain == "WorldBiomesTerrainAndWeather" ||
				 ( isSub && domLow.find( "world" ) != std::string::npos ) ) {
				pools[static_cast<size_t>( ComposeAxis::World )].push_back( &p );
			}
			if ( p.category == "Authoring" ) {
				pools[static_cast<size_t>( ComposeAxis::Authoring )].push_back( &p );
			}
		}

		const std::array<std::string_view, kComposeAxisCount> queries = {
			opts.perf, opts.genre, opts.camera, opts.color, opts.lighting, opts.world, opts.authoring,
		};

		auto matchesAxisQuery = []( const PresetEntry& p, std::string_view qRaw ) -> bool {
			if ( qRaw.empty() ) {
				return true;
			}
			const std::string q = detail::presets_engine::toLowerAscii( qRaw );
			if ( detail::presets_engine::toLowerAscii( p.id ).find( q ) != std::string::npos ||
				 detail::presets_engine::toLowerAscii( p.title ).find( q ) != std::string::npos ||
				 detail::presets_engine::toLowerAscii( p.summary ).find( q ) != std::string::npos ||
				 detail::presets_engine::toLowerAscii( p.domain ).find( q ) != std::string::npos ||
				 detail::presets_engine::toLowerAscii( p.catalogId ).find( q ) != std::string::npos ) {
				return true;
			}
			for ( const auto& t : p.tags ) {
				if ( detail::presets_engine::toLowerAscii( t ).find( q ) != std::string::npos ) {
					return true;
				}
			}
			return false;
		};

		ComposeRecipeReport report{};
		report.seed = opts.seed;

		std::array<std::vector<const PresetEntry*>, kComposeAxisCount> filtered{};
		for ( size_t ax = 0u; ax < kComposeAxisCount; ++ax ) {
			const auto axisEnum = static_cast<ComposeAxis>( ax );
			for ( const PresetEntry* p : pools[ax] ) {
				if ( matchesAxisQuery( *p, queries[ax] ) ) {
					filtered[ax].push_back( p );
				}
			}
			if ( !queries[ax].empty() && filtered[ax].empty() ) {
				return engine::core::configErr<ComposeRecipeReport>( ConfigError{
					ConfigErrorCode::FileNotFound,
					{},
					std::string( composeAxisName( axisEnum ) ),
					0u,
					0u,
					"no presets matched --" + std::string( composeAxisName( axisEnum ) ) + " '" +
						std::string( queries[ax] ) + "'",
				} );
			}
			report.axisCounts[ax] = filtered[ax].size();
			if ( !filtered[ax].empty() ) {
				report.activeAxes.push_back( axisEnum );
			}
		}

		for ( size_t ax = 0u; ax < static_cast<size_t>( ComposeAxis::Authoring ); ++ax ) {
			if ( !filtered[ax].empty() ) {
				report.sampleAxes.push_back( static_cast<ComposeAxis>( ax ) );
			}
		}
		if ( ( opts.includeAuthoringAxis || !opts.authoring.empty() ) &&
			 !filtered[static_cast<size_t>( ComposeAxis::Authoring )].empty() ) {
			report.sampleAxes.push_back( ComposeAxis::Authoring );
		}

		uint64_t space = report.sampleAxes.empty() ? 0u : 1u;
		bool saturated = false;
		for ( const ComposeAxis ax : report.sampleAxes ) {
			const uint64_t sz = static_cast<uint64_t>( filtered[static_cast<size_t>( ax )].size() );
			if ( sz > 0u && space > std::numeric_limits<uint64_t>::max() / sz ) {
				space = std::numeric_limits<uint64_t>::max();
				saturated = true;
			} else {
				space *= sz;
			}
		}
		report.combinatorialRecipeSpace = space;
		report.recipeSpaceSaturated = saturated;

		if ( !report.sampleAxes.empty() ) {
			std::mt19937_64 rng( opts.seed );
			std::set<std::vector<std::string>> seenStacks;
			const uint32_t maxAttempts = std::max<uint32_t>( requestedCount * 20u, 50u );
			uint32_t attempts = 0u;
			while ( report.recipes.size() < requestedCount && attempts < maxAttempts ) {
				++attempts;
				std::vector<const PresetEntry*> chosen;
				chosen.reserve( report.sampleAxes.size() );
				std::vector<std::string> stackIds;
				stackIds.reserve( report.sampleAxes.size() );
				std::vector<std::string> titles;
				titles.reserve( report.sampleAxes.size() );

				for ( const ComposeAxis ax : report.sampleAxes ) {
					const auto& pool = filtered[static_cast<size_t>( ax )];
					const size_t pick = static_cast<size_t>( rng() % pool.size() );
					chosen.push_back( pool[pick] );
					stackIds.push_back( pool[pick]->id );
					titles.push_back( pool[pick]->title );
				}
				if ( !seenStacks.insert( stackIds ).second ) {
					continue;
				}

				std::set<std::string> modules;
				std::map<std::pair<std::string, std::string>, uint32_t> leafCounts;
				for ( const PresetEntry* p : chosen ) {
					auto ovsRes = loadOverlaysForEntry( *p );
					if ( !ovsRes ) {
						continue;
					}
					for ( const auto& [modRel, ovObj] : ovsRes.value() ) {
						modules.insert( modRel );
						for ( const auto& [dotKey, _] : detail::presets_engine::flattenLeavesSorted( ovObj ) ) {
							(void)_;
							if ( dotKey != "schema_version" ) {
								++leafCounts[{ modRel, dotKey }];
							}
						}
					}
				}
				size_t overlaps = 0u;
				for ( const auto& [_, cnt] : leafCounts ) {
					(void)_;
					if ( cnt > 1u ) {
						++overlaps;
					}
				}

				ComposedRecipe rec{};
				rec.cppExport = detail::presets_engine::formatApplyStackCpp( stackIds );
				rec.stack = std::move( stackIds );
				rec.titles = std::move( titles );
				rec.modulesTouched = modules.size();
				rec.leafOverrides = leafCounts.size();
				rec.keyOverlaps = overlaps;
				report.recipes.push_back( std::move( rec ) );
			}
		}

		std::string js = "{\n  \"combinatorial_recipe_space\": ";
		detail::presets_engine::appendUint64Json( js, report.combinatorialRecipeSpace );
		js.append( ",\n  \"seed\": " );
		detail::presets_engine::appendUint64Json( js, report.seed );
		js.append( ",\n  \"axis_counts\": {" );
		for ( size_t i = 0u; i < report.activeAxes.size(); ++i ) {
			if ( i > 0u ) {
				js.append( ", " );
			}
			const ComposeAxis ax = report.activeAxes[i];
			engine::core::detail::appendJsonEscapedString( js, composeAxisName( ax ) );
			js.append( ": " );
			detail::presets_engine::appendUint64Json( js, report.axisCounts[static_cast<size_t>( ax )] );
		}
		js.append( "},\n  \"recipe_count\": " );
		detail::presets_engine::appendUint64Json( js, report.recipes.size() );
		js.append( "\n}\n" );
		report.reportJson = std::move( js );

		const auto t1 = std::chrono::steady_clock::now();
		report.elapsedMs = std::chrono::duration<double, std::milli>( t1 - t0 ).count();
		return engine::core::configOk<ComposeRecipeReport>( std::move( report ) );
	}
};

} // namespace engine::core::presets

#endif // ORRA_ENGINE_CORE_PRESET_CATALOG_ENGINE_HPP_INCLUDED
