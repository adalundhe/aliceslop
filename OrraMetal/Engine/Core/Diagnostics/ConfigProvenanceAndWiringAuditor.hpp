#pragma once
#ifndef ORRA_ENGINE_CORE_DIAGNOSTICS_CONFIG_PROVENANCE_AND_WIRING_AUDITOR_HPP_INCLUDED
#define ORRA_ENGINE_CORE_DIAGNOSTICS_CONFIG_PROVENANCE_AND_WIRING_AUDITOR_HPP_INCLUDED

// Pure C++20 header-only implementation of OrraMetal's DX Pillars #5 & #6:
//   - ConfigProvenanceAndWiringAuditorConfig (strict Engine-only mirrored schema)
//   - ConfigProvenanceTracker (6-layer precedence tracing, explainKey() human/JSON,
//     zero-alloc read-consumption tracking, automatic unread-key detection)
//   - TransactionalConfigReloader<T> (strict staging against ConfigRegistry,
//     custom invariant checks, exact ConfigFieldDiff, monotonic generation history,
//     instant bit-exact rollback, zero-corruption failure preservation)
//   - LiveWiringAuditor (static & live topology audit detecting all 6 silent-disconnect
//     defect classes + direct PhysicalFieldBus live-port ingestion)
//   - WiringGraphExporter (Mermaid flowchart LR, Graphviz DOT, strict RFC 8259 JSON)
//
// Zero Objective-C, Metal, or project-specific dependencies. Compiles cleanly under
// both pure C++20 (-x c++) and Objective-C++ (-x objective-c++) with -Wall -Wextra -Werror.

#include "Engine/Core/Config.hpp"
#include "Engine/Core/Diagnostics/ConfigProvenanceAndWiringAuditor.h"
#include "Engine/Core/PhysicalFieldBus.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <deque>
#include <filesystem>
#include <fstream>
#include <functional>
#include <limits>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

namespace engine::core::diagnostics {

// ============================================================================
// Internal Deterministic Hashing, RFC 8259 JSON & Graph Sanitization Helpers
// ============================================================================

namespace detail::auditor {

inline constexpr uint64_t kFnvOffsetBasis64 = 14695981039346656037ull;
inline constexpr uint64_t kFnvPrime64 = 1099511628211ull;
inline constexpr uint32_t kMaxCycleDfsStepsPerScc = 8192u;
inline constexpr double kCycleGainCompareEps = 1.0e-12;

[[nodiscard]] inline uint64_t hashString64( std::string_view text ) noexcept {
	uint64_t h = kFnvOffsetBasis64;
	for ( const unsigned char ch : text ) {
		h ^= static_cast<uint64_t>( ch );
		h *= kFnvPrime64;
	}
	h ^= static_cast<uint64_t>( text.size() ) * 0x9e3779b97f4a7c15ull;
	h ^= h >> 33u;
	h *= 0xff51afd7ed558ccdull;
	h ^= h >> 33u;
	return h;
}

[[nodiscard]] inline uint64_t hashPair64( std::string_view first, std::string_view second ) noexcept {
	uint64_t h = kFnvOffsetBasis64;
	for ( const unsigned char ch : first ) {
		h ^= static_cast<uint64_t>( ch );
		h *= kFnvPrime64;
	}
	h ^= 0xFFull;
	h *= kFnvPrime64;
	for ( const unsigned char ch : second ) {
		h ^= static_cast<uint64_t>( ch );
		h *= kFnvPrime64;
	}
	h ^= static_cast<uint64_t>( first.size() ^ ( second.size() << 16u ) ) * 0x9e3779b97f4a7c15ull;
	h ^= h >> 33u;
	h *= 0xff51afd7ed558ccdull;
	h ^= h >> 33u;
	return h;
}

inline void appendJsonEscapedString( std::string& out, std::string_view text ) {
	out.push_back( '"' );
	static constexpr char kHexDigits[16] = {
		'0', '1', '2', '3', '4', '5', '6', '7', '8', '9', 'a', 'b', 'c', 'd', 'e', 'f',
	};
	for ( const unsigned char ch : text ) {
		switch ( ch ) {
			case '"':
				out.append( "\\\"" );
				break;
			case '\\':
				out.append( "\\\\" );
				break;
			case '\b':
				out.append( "\\b" );
				break;
			case '\f':
				out.append( "\\f" );
				break;
			case '\n':
				out.append( "\\n" );
				break;
			case '\r':
				out.append( "\\r" );
				break;
			case '\t':
				out.append( "\\t" );
				break;
			default:
				if ( ch < 0x20u ) {
					out.append( "\\u00" );
					out.push_back( kHexDigits[( ch >> 4u ) & 0xFu] );
					out.push_back( kHexDigits[ch & 0xFu] );
				} else {
					out.push_back( static_cast<char>( ch ) );
				}
				break;
		}
	}
	out.push_back( '"' );
}

inline void appendInt64Json( std::string& out, int64_t value ) {
	std::array<char, 32> buf{};
	const auto [ptr, ec] = std::to_chars( buf.data(), buf.data() + buf.size(), value );
	if ( ec == std::errc{} ) {
		out.append( buf.data(), static_cast<size_t>( ptr - buf.data() ) );
	} else {
		out.append( "0" );
	}
}

inline void appendUint64Json( std::string& out, uint64_t value ) {
	std::array<char, 32> buf{};
	const auto [ptr, ec] = std::to_chars( buf.data(), buf.data() + buf.size(), value );
	if ( ec == std::errc{} ) {
		out.append( buf.data(), static_cast<size_t>( ptr - buf.data() ) );
	} else {
		out.append( "0" );
	}
}

inline void appendDoubleJson( std::string& out, double value, bool forceDecimalPoint = false ) {
	if ( !std::isfinite( value ) ) {
		out.append( "null" );
		return;
	}
	const double normalized = ( value == 0.0 ) ? 0.0 : value;
	std::array<char, 64> buf{};
	const auto [ptr, ec] =
		std::to_chars( buf.data(), buf.data() + buf.size(), normalized, std::chars_format::general );
	if ( ec != std::errc{} ) {
		out.append( forceDecimalPoint ? "0.0" : "0" );
		return;
	}
	const std::string_view token( buf.data(), static_cast<size_t>( ptr - buf.data() ) );
	out.append( token );
	if ( forceDecimalPoint && token.find_first_of( ".eE" ) == std::string_view::npos ) {
		out.append( ".0" );
	}
}

[[nodiscard]] inline std::string formatDoubleCompact( double value ) {
	if ( !std::isfinite( value ) ) {
		return "non-finite";
	}
	std::string out;
	appendDoubleJson( out, value, false );
	return out;
}

[[nodiscard]] inline engine::core::ConfigResult<engine::fx::Unit>
serializeConfigValueInto( std::string& out, const engine::core::ConfigValue& val, uint32_t depth ) {
	if ( depth > engine::core::kMaxConfigJsonDepth ) {
		return engine::core::configErr<engine::fx::Unit>( engine::core::ConfigError{
			engine::core::ConfigErrorCode::ParseError,
			{},
			{},
			val.line(),
			val.column(),
			"config JSON serialization depth exceeds maximum allowed depth",
		} );
	}
	switch ( val.kind() ) {
		case engine::core::ConfigValueKind::Null:
			out.append( "null" );
			return engine::core::configOk<engine::fx::Unit>( engine::fx::Unit{} );
		case engine::core::ConfigValueKind::Bool:
			out.append( val.asBool() ? "true" : "false" );
			return engine::core::configOk<engine::fx::Unit>( engine::fx::Unit{} );
		case engine::core::ConfigValueKind::Int:
			appendInt64Json( out, val.asInt() );
			return engine::core::configOk<engine::fx::Unit>( engine::fx::Unit{} );
		case engine::core::ConfigValueKind::Double: {
			const double d = val.asNumber();
			if ( !std::isfinite( d ) ) {
				return engine::core::configErr<engine::fx::Unit>( engine::core::ConfigError{
					engine::core::ConfigErrorCode::ParseError,
					{},
					{},
					val.line(),
					val.column(),
					"cannot serialize non-finite floating-point value to RFC 8259 JSON",
				} );
			}
			appendDoubleJson( out, d, true );
			return engine::core::configOk<engine::fx::Unit>( engine::fx::Unit{} );
		}
		case engine::core::ConfigValueKind::String:
			appendJsonEscapedString( out, val.asString() );
			return engine::core::configOk<engine::fx::Unit>( engine::fx::Unit{} );
		case engine::core::ConfigValueKind::Array: {
			const engine::core::ConfigArray& arr = val.asArray();
			out.push_back( '[' );
			for ( size_t i = 0u; i < arr.size(); ++i ) {
				if ( i > 0u ) {
					out.push_back( ',' );
				}
				if ( auto st = serializeConfigValueInto( out, arr[i], depth + 1u ); !st ) {
					return st;
				}
			}
			out.push_back( ']' );
			return engine::core::configOk<engine::fx::Unit>( engine::fx::Unit{} );
		}
		case engine::core::ConfigValueKind::Object: {
			const engine::core::ConfigObject& obj = val.asObject();
			out.push_back( '{' );
			for ( size_t i = 0u; i < obj.size(); ++i ) {
				if ( i > 0u ) {
					out.push_back( ',' );
				}
				const engine::core::ConfigMember& m = obj.memberAt( i );
				appendJsonEscapedString( out, m.key );
				out.push_back( ':' );
				if ( auto st = serializeConfigValueInto( out, m.value, depth + 1u ); !st ) {
					return st;
				}
			}
			out.push_back( '}' );
			return engine::core::configOk<engine::fx::Unit>( engine::fx::Unit{} );
		}
	}
	out.append( "null" );
	return engine::core::configOk<engine::fx::Unit>( engine::fx::Unit{} );
}

[[nodiscard]] inline engine::core::ConfigResult<std::string>
serializeConfigObjectJson( const engine::core::ConfigObject& obj ) {
	std::string out;
	out.reserve( 256u );
	out.push_back( '{' );
	for ( size_t i = 0u; i < obj.size(); ++i ) {
		if ( i > 0u ) {
			out.push_back( ',' );
		}
		const engine::core::ConfigMember& m = obj.memberAt( i );
		appendJsonEscapedString( out, m.key );
		out.push_back( ':' );
		if ( auto st = serializeConfigValueInto( out, m.value, 1u ); !st ) {
			return engine::core::configErr<std::string>( std::move( st ).error() );
		}
	}
	out.push_back( '}' );
	return engine::core::configOk<std::string>( std::move( out ) );
}

[[nodiscard]] inline std::string formatConfigValueForDisplay( const engine::core::ConfigValue& val ) {
	if ( val.isDouble() ) {
		return formatDoubleCompact( val.asNumber() );
	}
	std::string out;
	if ( auto st = serializeConfigValueInto( out, val, 0u ); !st ) {
		return "<unserializable>";
	}
	return out;
}

inline void stampSourceFileIfEmpty( engine::core::ConfigObject& obj, std::string_view sourceFile,
									uint32_t depth = 0u ) {
	if ( sourceFile.empty() || depth > engine::core::kMaxConfigJsonDepth ) {
		return;
	}
	for ( size_t i = 0u; i < obj.size(); ++i ) {
		engine::core::ConfigMember& m = obj.memberAtMutable( i );
		if ( m.sourceFile.empty() ) {
			m.sourceFile = std::string( sourceFile );
		}
		if ( m.value.isObject() ) {
			stampSourceFileIfEmpty( m.value.asObjectMutable(), sourceFile, depth + 1u );
		}
	}
}

[[nodiscard]] inline const engine::core::ConfigMember*
lookupNestedConfigMember( const engine::core::ConfigObject& root, std::string_view dottedPath ) noexcept {
	if ( dottedPath.empty() ) {
		return nullptr;
	}
	const engine::core::ConfigObject* current = &root;
	size_t pos = 0u;
	while ( pos <= dottedPath.size() ) {
		const size_t dot = dottedPath.find( '.', pos );
		const std::string_view segment =
			( dot == std::string_view::npos ) ? dottedPath.substr( pos ) : dottedPath.substr( pos, dot - pos );
		const uint32_t idx = current->findIndex( segment );
		if ( idx == engine::core::kInvalidConfigSlot ) {
			return nullptr;
		}
		const engine::core::ConfigMember& member = current->memberAt( idx );
		if ( dot == std::string_view::npos ) {
			return &member;
		}
		if ( !member.value.isObject() ) {
			return nullptr;
		}
		current = &member.value.asObject();
		pos = dot + 1u;
	}
	return nullptr;
}

struct FlattenedLeaf {
	std::string keyPath{};
	std::string formattedValue{};
	std::string sourceFile{};
	uint32_t line = 0u;
	uint32_t column = 0u;
};

inline void flattenConfigObjectLeaves( const engine::core::ConfigObject& obj, std::string_view prefixPath,
									   std::string_view defaultSourceFile, std::vector<FlattenedLeaf>& out,
									   uint32_t depth = 0u ) {
	if ( depth > engine::core::kMaxConfigJsonDepth ) {
		return;
	}
	for ( size_t i = 0u; i < obj.size(); ++i ) {
		const engine::core::ConfigMember& m = obj.memberAt( i );
		const std::string childPath = engine::core::detail::joinConfigKeyPath( prefixPath, m.key );
		const std::string_view effSource =
			m.sourceFile.empty() ? defaultSourceFile : std::string_view( m.sourceFile );
		if ( m.value.isObject() && !m.value.asObject().empty() ) {
			flattenConfigObjectLeaves( m.value.asObject(), childPath, effSource, out, depth + 1u );
		} else {
			out.push_back( FlattenedLeaf{
				childPath,
				formatConfigValueForDisplay( m.value ),
				std::string( effSource ),
				m.value.line(),
				m.value.column(),
			} );
		}
	}
}

[[nodiscard]] inline std::string sanitizeMermaidNodeId( std::string_view raw, size_t fallbackIndex ) {
	std::string out;
	out.reserve( raw.size() + 4u );
	for ( const unsigned char ch : raw ) {
		const bool isAlpha = ( ch >= 'a' && ch <= 'z' ) || ( ch >= 'A' && ch <= 'Z' );
		const bool isDigit = ( ch >= '0' && ch <= '9' );
		if ( isAlpha || isDigit || ch == '_' ) {
			out.push_back( static_cast<char>( ch ) );
		} else {
			out.push_back( '_' );
		}
	}
	if ( out.empty() ) {
		out = "node_" + std::to_string( fallbackIndex );
	} else {
		const unsigned char first = static_cast<unsigned char>( out.front() );
		if ( first >= '0' && first <= '9' ) {
			out.insert( out.begin(), '_' );
			out.insert( out.begin(), 'n' );
		}
	}
	// Avoid Mermaid reserved keywords as bare node IDs.
	if ( out == "end" || out == "subgraph" || out == "class" || out == "classDef" || out == "style" ||
		 out == "click" || out == "linkStyle" ) {
		out.insert( 0u, "n_" );
	}
	return out;
}

// Strips HTML delimiters (<, >), semicolons (;), pipes (|), and replaces double quotes
// so every Mermaid node & edge label is strictly valid, quoted, and HTML/semicolon-free.
[[nodiscard]] inline std::string sanitizeMermaidLabel( std::string_view raw ) {
	std::string out;
	out.reserve( raw.size() );
	for ( const unsigned char ch : raw ) {
		if ( ch == '<' || ch == '>' ) {
			continue;
		}
		if ( ch == ';' ) {
			out.push_back( ',' );
			continue;
		}
		if ( ch == '|' ) {
			out.push_back( '/' );
			continue;
		}
		if ( ch == '"' ) {
			out.push_back( '\'' );
			continue;
		}
		if ( ch == '\r' || ch == '\n' || ch == '\t' ) {
			out.push_back( ' ' );
			continue;
		}
		if ( ch >= 0x20u && ch <= 0x7Eu ) {
			out.push_back( static_cast<char>( ch ) );
		}
	}
	return out;
}

[[nodiscard]] inline std::string escapeDotString( std::string_view raw ) {
	std::string out;
	out.reserve( raw.size() + 8u );
	for ( const char ch : raw ) {
		switch ( ch ) {
			case '\\':
				out.append( "\\\\" );
				break;
			case '"':
				out.append( "\\\"" );
				break;
			case '\n':
				out.append( "\\n" );
				break;
			case '\r':
				break;
			default:
				out.push_back( ch );
				break;
		}
	}
	return out;
}

} // namespace detail::auditor

// ============================================================================
// 1. Strict Mirrored Engine-Only Config Schema:
//    OrraMetal/Engine/Config/Core/Diagnostics/config_provenance_and_wiring_auditor_config.json
// ============================================================================

struct ConfigProvenanceAndWiringAuditorConfig {
	uint32_t schemaVersion = kAuditorSchemaVersion;
	bool enabled = true;
	uint32_t maxProvenanceEntries = 16384u;
	uint32_t maxHistoryGenerations = 64u;
	uint32_t maxWiringNodes = 4096u;
	uint32_t maxWiringEdges = 16384u;
	bool flagOrphanedProducers = true;
	bool flagStarvedConsumers = true;
	bool flagUnreadConfigKeys = true;
	bool flagUnitMismatches = true;
	bool flagUndampedCycles = true;
	double maxAllowedCycleGain = 1.0;

	[[nodiscard]] bool operator==( const ConfigProvenanceAndWiringAuditorConfig& ) const noexcept = default;

	[[nodiscard]] constexpr bool isValid() const noexcept {
		return schemaVersion == kAuditorSchemaVersion && maxProvenanceEntries >= 1u &&
			   maxHistoryGenerations >= 1u && maxWiringNodes >= 1u && maxWiringEdges >= 1u &&
			   maxAllowedCycleGain > 0.0 && maxAllowedCycleGain <= 1.0e6;
	}

	[[nodiscard]] static engine::core::ConfigResult<ConfigProvenanceAndWiringAuditorConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		ConfigProvenanceAndWiringAuditorConfig cfg{};
		cfg.schemaVersion = r.requireSchemaVersion( kAuditorSchemaVersion );
		cfg.enabled = r.requireBool( "enabled" );
		cfg.maxProvenanceEntries = r.requireUint( "max_provenance_entries", 1u, 1048576u );
		cfg.maxHistoryGenerations = r.requireUint( "max_history_generations", 1u, 65536u );
		cfg.maxWiringNodes = r.requireUint( "max_wiring_nodes", 1u, 1048576u );
		cfg.maxWiringEdges = r.requireUint( "max_wiring_edges", 1u, 4194304u );
		cfg.flagOrphanedProducers = r.requireBool( "flag_orphaned_producers" );
		cfg.flagStarvedConsumers = r.requireBool( "flag_starved_consumers" );
		cfg.flagUnreadConfigKeys = r.requireBool( "flag_unread_config_keys" );
		cfg.flagUnitMismatches = r.requireBool( "flag_unit_mismatches" );
		cfg.flagUndampedCycles = r.requireBool( "flag_undamped_cycles" );
		cfg.maxAllowedCycleGain = r.requireDouble( "max_allowed_cycle_gain", 1.0e-6, 1.0e6 );
		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<ConfigProvenanceAndWiringAuditorConfig>( std::move( st ).error() );
		}
		return engine::core::configOk<ConfigProvenanceAndWiringAuditorConfig>( cfg );
	}

	[[nodiscard]] static engine::core::ConfigResult<const ConfigProvenanceAndWiringAuditorConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<ConfigProvenanceAndWiringAuditorConfig>(
			"Core/Diagnostics/ConfigProvenanceAndWiringAuditor" );
	}
};

// ============================================================================
// 2. 6-Layer Configuration Provenance Tracer (`ConfigProvenanceTracker`)
// ============================================================================

struct ProvenanceOverrideEntry {
	ConfigProvenanceLayer layer = ConfigProvenanceLayer::EngineBase;
	std::string sourceLabel{};
	uint32_t line = 0u;
	uint32_t column = 0u;
	std::string rawValue{};
	uint64_t revision = 0ull;
	uint64_t sequenceOrder = 0ull;
};

struct KeyProvenanceExplanation {
	bool found = false;
	std::string modulePath{};
	std::string leafKey{};
	std::string fullKeyPath{};
	ProvenanceOverrideEntry winner{};
	// Ordered ascending by precedence (lowest layer first, winner last).
	std::vector<ProvenanceOverrideEntry> overrideChain{};
	// Ordered descending immediately below the winner (highest overridden first).
	std::vector<ProvenanceOverrideEntry> overriddenEntries{};
	uint64_t readCount = 0ull;
	bool unread = false;
	std::string humanSummary{};
	std::string json{};
};

struct UnreadConfigKeyRecord {
	std::string modulePath{};
	std::string leafKey{};
	std::string fullKeyPath{};
	ProvenanceOverrideEntry winner{};
};

class ConfigProvenanceTracker {
	struct TrackedKeyEntry {
		std::string modulePath{};
		std::string leafKey{};
		std::vector<ProvenanceOverrideEntry> chain{};
		uint64_t readCount = 0ull;
		uint32_t nextInBucket = kInvalidAuditorIndex;
	};

	ConfigProvenanceAndWiringAuditorConfig config_{};
	std::vector<TrackedKeyEntry> entries_{};
	engine::core::FlatHashMap<uint64_t, uint32_t> keyBuckets_{};
	uint64_t nextAutoRevision_ = 0ull;
	uint64_t nextSequenceOrder_ = 0ull;
	uint32_t totalOverrideRecords_ = 0u;
	uint32_t droppedKeyCount_ = 0u;

	[[nodiscard]] static bool overridePrecedes( const ProvenanceOverrideEntry& lhs,
												const ProvenanceOverrideEntry& rhs ) noexcept {
		const uint8_t lhsRank = configProvenanceLayerRank( lhs.layer );
		const uint8_t rhsRank = configProvenanceLayerRank( rhs.layer );
		if ( lhsRank != rhsRank ) {
			return lhsRank < rhsRank;
		}
		if ( lhs.revision != rhs.revision ) {
			return lhs.revision < rhs.revision;
		}
		return lhs.sequenceOrder < rhs.sequenceOrder;
	}

	[[nodiscard]] uint32_t findEntryIndex( std::string_view modulePath,
										   std::string_view leafKey ) const noexcept {
		const uint64_t h = detail::auditor::hashPair64( modulePath, leafKey );
		const uint32_t* head = keyBuckets_.findPtr( h );
		if ( head == nullptr ) {
			return kInvalidAuditorIndex;
		}
		uint32_t idx = *head;
		while ( idx != kInvalidAuditorIndex ) {
			const TrackedKeyEntry& e = entries_[idx];
			if ( e.modulePath == modulePath && e.leafKey == leafKey ) {
				return idx;
			}
			idx = e.nextInBucket;
		}
		return kInvalidAuditorIndex;
	}

	static void appendEntryJson( std::string& out, const ProvenanceOverrideEntry& e ) {
		out.append( "{\"layer\":" );
		detail::auditor::appendJsonEscapedString( out, configProvenanceLayerName( e.layer ) );
		out.append( ",\"layer_rank\":" );
		detail::auditor::appendUint64Json( out, configProvenanceLayerRank( e.layer ) );
		out.append( ",\"source\":" );
		detail::auditor::appendJsonEscapedString( out, e.sourceLabel );
		out.append( ",\"line\":" );
		detail::auditor::appendUint64Json( out, e.line );
		out.append( ",\"column\":" );
		detail::auditor::appendUint64Json( out, e.column );
		out.append( ",\"value\":" );
		detail::auditor::appendJsonEscapedString( out, e.rawValue );
		out.append( ",\"revision\":" );
		detail::auditor::appendUint64Json( out, e.revision );
		out.push_back( '}' );
	}

	size_t recordObjectRecursive( std::string_view modulePath, const engine::core::ConfigObject& obj,
								  std::string_view prefixPath, ConfigProvenanceLayer layer,
								  std::string_view sourceLabel, uint64_t effRevision,
								  bool includeSchemaVersion, uint32_t depth ) {
		if ( depth > engine::core::kMaxConfigJsonDepth ) {
			return 0u;
		}
		size_t recorded = 0u;
		for ( size_t i = 0u; i < obj.size(); ++i ) {
			const engine::core::ConfigMember& m = obj.memberAt( i );
			if ( depth == 0u && !includeSchemaVersion && m.key == "schema_version" ) {
				continue;
			}
			const std::string childPath = engine::core::detail::joinConfigKeyPath( prefixPath, m.key );
			const std::string_view effSource =
				m.sourceFile.empty() ? sourceLabel : std::string_view( m.sourceFile );
			if ( m.value.isObject() && !m.value.asObject().empty() ) {
				recorded += recordObjectRecursive( modulePath, m.value.asObject(), childPath, layer, effSource,
												   effRevision, includeSchemaVersion, depth + 1u );
			} else {
				const std::string rawVal = detail::auditor::formatConfigValueForDisplay( m.value );
				if ( recordOverride( modulePath, childPath, layer, effSource, m.value.line(), rawVal,
									 effRevision, m.value.column() ) ) {
					++recorded;
				}
			}
		}
		return recorded;
	}

public:
	ConfigProvenanceTracker() = default;
	explicit ConfigProvenanceTracker( const ConfigProvenanceAndWiringAuditorConfig& cfg ) : config_( cfg ) {}

	void configure( const ConfigProvenanceAndWiringAuditorConfig& cfg ) {
		config_ = cfg;
		if ( !config_.enabled ) {
			clear();
		}
	}

	void clear() noexcept {
		entries_.clear();
		keyBuckets_.clear();
		nextAutoRevision_ = 0ull;
		nextSequenceOrder_ = 0ull;
		totalOverrideRecords_ = 0u;
		droppedKeyCount_ = 0u;
	}

	[[nodiscard]] const ConfigProvenanceAndWiringAuditorConfig& config() const noexcept { return config_; }
	[[nodiscard]] bool isEnabled() const noexcept { return config_.enabled; }

	bool recordOverride( std::string_view modulePath, std::string_view leafKey, ConfigProvenanceLayer layer,
						 std::string_view sourceLabel, uint32_t line, std::string_view rawValue,
						 uint64_t revision = 0ull, uint32_t column = 0u ) {
		if ( !config_.enabled || modulePath.empty() || leafKey.empty() ) {
			return false;
		}
		uint32_t idx = findEntryIndex( modulePath, leafKey );
		if ( idx == kInvalidAuditorIndex ) {
			if ( entries_.size() >= static_cast<size_t>( config_.maxProvenanceEntries ) ) {
				++droppedKeyCount_;
				return false;
			}
			const uint64_t h = detail::auditor::hashPair64( modulePath, leafKey );
			uint32_t prevHead = kInvalidAuditorIndex;
			if ( const uint32_t* existingHead = keyBuckets_.findPtr( h ) ) {
				prevHead = *existingHead;
			}
			idx = static_cast<uint32_t>( entries_.size() );
			TrackedKeyEntry entry{};
			entry.modulePath = std::string( modulePath );
			entry.leafKey = std::string( leafKey );
			entry.nextInBucket = prevHead;
			entries_.push_back( std::move( entry ) );
			keyBuckets_.insert_or_assign( h, idx );
		}

		const uint64_t effRevision = ( revision == 0ull ) ? ( ++nextAutoRevision_ ) : revision;
		if ( effRevision > nextAutoRevision_ ) {
			nextAutoRevision_ = effRevision;
		}
		const uint64_t seq = ++nextSequenceOrder_;

		TrackedKeyEntry& target = entries_[idx];
		target.chain.push_back( ProvenanceOverrideEntry{
			layer,
			std::string( sourceLabel ),
			line,
			column,
			std::string( rawValue ),
			effRevision,
			seq,
		} );
		std::sort( target.chain.begin(), target.chain.end(), overridePrecedes );
		++totalOverrideRecords_;
		return true;
	}

	size_t recordLayerObject( std::string_view modulePath, const engine::core::ConfigObject& obj,
							  ConfigProvenanceLayer layer, std::string_view sourceLabel,
							  uint64_t revision = 0ull, bool includeSchemaVersion = false ) {
		if ( !config_.enabled || modulePath.empty() ) {
			return 0u;
		}
		const uint64_t effRevision = ( revision == 0ull ) ? ( ++nextAutoRevision_ ) : revision;
		if ( effRevision > nextAutoRevision_ ) {
			nextAutoRevision_ = effRevision;
		}
		return recordObjectRecursive( modulePath, obj, {}, layer, sourceLabel, effRevision,
									  includeSchemaVersion, 0u );
	}

	[[nodiscard]] engine::core::ConfigResult<size_t>
	recordLayerJson( std::string_view modulePath, std::string_view jsonText, ConfigProvenanceLayer layer,
					 std::string_view sourceLabel, uint64_t revision = 0ull,
					 bool includeSchemaVersion = false ) {
		if ( !config_.enabled ) {
			return engine::core::configOk<size_t>( 0u );
		}
		auto parsed = engine::core::parseConfigJson( jsonText, sourceLabel );
		if ( !parsed ) {
			return engine::core::configErr<size_t>( std::move( parsed ).error() );
		}
		if ( !parsed.value().isObject() ) {
			return engine::core::configErr<size_t>( engine::core::ConfigError{
				engine::core::ConfigErrorCode::TypeMismatch,
				std::string( sourceLabel ),
				std::string( modulePath ),
				parsed.value().line(),
				parsed.value().column(),
				"provenance layer root JSON value must be an object",
			} );
		}
		const size_t count = recordLayerObject( modulePath, parsed.value().asObject(), layer, sourceLabel,
												revision, includeSchemaVersion );
		return engine::core::configOk<size_t>( count );
	}

	// Zero-allocation read-access mark for steady-state runtime consumption checks.
	bool markKeyConsumed( std::string_view modulePath, std::string_view leafKey ) noexcept {
		if ( !config_.enabled ) {
			return false;
		}
		const uint32_t idx = findEntryIndex( modulePath, leafKey );
		if ( idx == kInvalidAuditorIndex ) {
			return false;
		}
		++entries_[idx].readCount;
		return true;
	}

	[[nodiscard]] bool hasKey( std::string_view modulePath, std::string_view leafKey ) const noexcept {
		if ( !config_.enabled ) {
			return false;
		}
		return findEntryIndex( modulePath, leafKey ) != kInvalidAuditorIndex;
	}

	[[nodiscard]] uint64_t keyReadCount( std::string_view modulePath,
										 std::string_view leafKey ) const noexcept {
		if ( !config_.enabled ) {
			return 0ull;
		}
		const uint32_t idx = findEntryIndex( modulePath, leafKey );
		return idx == kInvalidAuditorIndex ? 0ull : entries_[idx].readCount;
	}

	[[nodiscard]] KeyProvenanceExplanation explainKey( std::string_view modulePath,
													   std::string_view leafKey ) const {
		KeyProvenanceExplanation out{};
		out.modulePath = std::string( modulePath );
		out.leafKey = std::string( leafKey );
		out.fullKeyPath = engine::core::detail::joinConfigKeyPath( modulePath, leafKey );

		const uint32_t idx = config_.enabled ? findEntryIndex( modulePath, leafKey ) : kInvalidAuditorIndex;
		if ( idx == kInvalidAuditorIndex || entries_[idx].chain.empty() ) {
			out.found = false;
			out.humanSummary = out.fullKeyPath + " = <untracked>";
			std::string js;
			js.append( "{\"found\":false,\"module_path\":" );
			detail::auditor::appendJsonEscapedString( js, out.modulePath );
			js.append( ",\"leaf_key\":" );
			detail::auditor::appendJsonEscapedString( js, out.leafKey );
			js.append( ",\"full_key_path\":" );
			detail::auditor::appendJsonEscapedString( js, out.fullKeyPath );
			js.append( ",\"read_count\":0,\"unread\":false,\"chain\":[],\"summary\":" );
			detail::auditor::appendJsonEscapedString( js, out.humanSummary );
			js.push_back( '}' );
			out.json = std::move( js );
			return out;
		}

		const TrackedKeyEntry& entry = entries_[idx];
		out.found = true;
		out.overrideChain = entry.chain;
		out.winner = entry.chain.back();
		out.readCount = entry.readCount;
		out.unread = ( entry.readCount == 0ull );
		if ( entry.chain.size() > 1u ) {
			out.overriddenEntries.reserve( entry.chain.size() - 1u );
			for ( size_t i = entry.chain.size() - 1u; i > 0u; --i ) {
				out.overriddenEntries.push_back( entry.chain[i - 1u] );
			}
		}

		std::ostringstream oss;
		oss << out.fullKeyPath << " = " << out.winner.rawValue
			<< " (winner: " << configProvenanceLayerName( out.winner.layer ) << " @ rev "
			<< out.winner.revision;
		if ( !out.overriddenEntries.empty() ) {
			oss << "; overrode ";
			for ( size_t i = 0u; i < out.overriddenEntries.size(); ++i ) {
				if ( i > 0u ) {
					oss << ", ";
				}
				oss << configProvenanceLayerName( out.overriddenEntries[i].layer ) << '='
					<< out.overriddenEntries[i].rawValue;
			}
		}
		oss << ')';
		out.humanSummary = oss.str();

		std::string js;
		js.reserve( 256u );
		js.append( "{\"found\":true,\"module_path\":" );
		detail::auditor::appendJsonEscapedString( js, out.modulePath );
		js.append( ",\"leaf_key\":" );
		detail::auditor::appendJsonEscapedString( js, out.leafKey );
		js.append( ",\"full_key_path\":" );
		detail::auditor::appendJsonEscapedString( js, out.fullKeyPath );
		js.append( ",\"value\":" );
		detail::auditor::appendJsonEscapedString( js, out.winner.rawValue );
		js.append( ",\"read_count\":" );
		detail::auditor::appendUint64Json( js, out.readCount );
		js.append( ",\"unread\":" );
		js.append( out.unread ? "true" : "false" );
		js.append( ",\"winner\":" );
		appendEntryJson( js, out.winner );
		js.append( ",\"chain\":[" );
		for ( size_t i = 0u; i < out.overrideChain.size(); ++i ) {
			if ( i > 0u ) {
				js.push_back( ',' );
			}
			appendEntryJson( js, out.overrideChain[i] );
		}
		js.append( "],\"summary\":" );
		detail::auditor::appendJsonEscapedString( js, out.humanSummary );
		js.push_back( '}' );
		out.json = std::move( js );
		return out;
	}

	[[nodiscard]] std::vector<UnreadConfigKeyRecord> findUnreadKeys() const {
		std::vector<UnreadConfigKeyRecord> out;
		if ( !config_.enabled ) {
			return out;
		}
		for ( const TrackedKeyEntry& entry : entries_ ) {
			if ( entry.readCount == 0ull && !entry.chain.empty() ) {
				out.push_back( UnreadConfigKeyRecord{
					entry.modulePath,
					entry.leafKey,
					engine::core::detail::joinConfigKeyPath( entry.modulePath, entry.leafKey ),
					entry.chain.back(),
				} );
			}
		}
		std::sort( out.begin(), out.end(),
				   []( const UnreadConfigKeyRecord& a, const UnreadConfigKeyRecord& b ) {
					   if ( a.modulePath != b.modulePath ) {
						   return a.modulePath < b.modulePath;
					   }
					   return a.leafKey < b.leafKey;
				   } );
		return out;
	}

	[[nodiscard]] std::vector<KeyProvenanceExplanation> explainModule( std::string_view modulePath ) const {
		std::vector<KeyProvenanceExplanation> out;
		if ( !config_.enabled ) {
			return out;
		}
		std::vector<size_t> matching;
		for ( size_t i = 0u; i < entries_.size(); ++i ) {
			if ( entries_[i].modulePath == modulePath ) {
				matching.push_back( i );
			}
		}
		std::sort( matching.begin(), matching.end(), [&]( size_t a, size_t b ) {
			return entries_[a].leafKey < entries_[b].leafKey;
		} );
		out.reserve( matching.size() );
		for ( const size_t idx : matching ) {
			out.push_back( explainKey( entries_[idx].modulePath, entries_[idx].leafKey ) );
		}
		return out;
	}

	[[nodiscard]] std::string exportAllJson() const {
		std::vector<size_t> order( entries_.size() );
		for ( size_t i = 0u; i < entries_.size(); ++i ) {
			order[i] = i;
		}
		std::sort( order.begin(), order.end(), [&]( size_t a, size_t b ) {
			if ( entries_[a].modulePath != entries_[b].modulePath ) {
				return entries_[a].modulePath < entries_[b].modulePath;
			}
			return entries_[a].leafKey < entries_[b].leafKey;
		} );
		const ProvenanceStatsPod st = stats();
		std::string js;
		js.reserve( 256u + entries_.size() * 192u );
		js.append( "{\"schema_version\":1,\"enabled\":" );
		js.append( st.enabled != 0u ? "true" : "false" );
		js.append( ",\"tracked_key_count\":" );
		detail::auditor::appendUint64Json( js, st.trackedKeyCount );
		js.append( ",\"unread_key_count\":" );
		detail::auditor::appendUint64Json( js, st.unreadKeyCount );
		js.append( ",\"keys\":[" );
		for ( size_t i = 0u; i < order.size(); ++i ) {
			if ( i > 0u ) {
				js.push_back( ',' );
			}
			const auto& e = entries_[order[i]];
			js.append( explainKey( e.modulePath, e.leafKey ).json );
		}
		js.append( "]}" );
		return js;
	}

	[[nodiscard]] ProvenanceStatsPod stats() const noexcept {
		ProvenanceStatsPod pod{};
		pod.enabled = config_.enabled ? 1u : 0u;
		pod.trackedKeyCount = static_cast<uint32_t>( entries_.size() );
		pod.totalOverrideRecords = totalOverrideRecords_;
		pod.droppedKeyCount = droppedKeyCount_;
		pod.latestRevision = nextAutoRevision_;
		for ( const TrackedKeyEntry& entry : entries_ ) {
			if ( entry.readCount > 0ull ) {
				++pod.consumedKeyCount;
			} else {
				++pod.unreadKeyCount;
			}
		}
		return pod;
	}
};

// ============================================================================
// 3. Transactional Hot-Reload Diff & Auto-Rollback (`TransactionalConfigReloader<T>`)
// ============================================================================

struct ConfigFieldDiffEntry {
	ConfigFieldChangeKind kind = ConfigFieldChangeKind::Modified;
	std::string keyPath{};
	std::string oldValue{};
	std::string newValue{};
	std::string sourceFile{};
	uint32_t line = 0u;
	uint32_t column = 0u;
};

struct ConfigFieldDiff {
	std::vector<ConfigFieldDiffEntry> changes{};

	[[nodiscard]] bool empty() const noexcept { return changes.empty(); }
	[[nodiscard]] size_t size() const noexcept { return changes.size(); }

	[[nodiscard]] std::string formatHuman() const {
		if ( changes.empty() ) {
			return "no field changes";
		}
		std::ostringstream oss;
		for ( size_t i = 0u; i < changes.size(); ++i ) {
			if ( i > 0u ) {
				oss << "; ";
			}
			const ConfigFieldDiffEntry& c = changes[i];
			oss << c.keyPath << ": ";
			switch ( c.kind ) {
				case ConfigFieldChangeKind::Added:
					oss << "<absent> -> " << c.newValue;
					break;
				case ConfigFieldChangeKind::Modified:
					oss << c.oldValue << " -> " << c.newValue;
					break;
				case ConfigFieldChangeKind::Removed:
					oss << c.oldValue << " -> <removed>";
					break;
			}
		}
		return oss.str();
	}

	[[nodiscard]] std::string toJson() const {
		std::string out;
		out.reserve( 64u + changes.size() * 96u );
		out.append( "{\"change_count\":" );
		detail::auditor::appendUint64Json( out, changes.size() );
		out.append( ",\"changes\":[" );
		for ( size_t i = 0u; i < changes.size(); ++i ) {
			if ( i > 0u ) {
				out.push_back( ',' );
			}
			const ConfigFieldDiffEntry& c = changes[i];
			out.append( "{\"kind\":" );
			detail::auditor::appendJsonEscapedString( out, configFieldChangeKindName( c.kind ) );
			out.append( ",\"key_path\":" );
			detail::auditor::appendJsonEscapedString( out, c.keyPath );
			out.append( ",\"old_value\":" );
			detail::auditor::appendJsonEscapedString( out, c.oldValue );
			out.append( ",\"new_value\":" );
			detail::auditor::appendJsonEscapedString( out, c.newValue );
			out.append( ",\"source_file\":" );
			detail::auditor::appendJsonEscapedString( out, c.sourceFile );
			out.append( ",\"line\":" );
			detail::auditor::appendUint64Json( out, c.line );
			out.append( ",\"column\":" );
			detail::auditor::appendUint64Json( out, c.column );
			out.push_back( '}' );
		}
		out.append( "]}" );
		return out;
	}
};

struct TransactionalInvariantFailure {
	std::string keyPath{};
	std::string message{};
};

struct TransactionalReloadResult {
	bool committed = false;
	RollbackStatus rollbackStatus = RollbackStatus::PreservedLiveSnapshot;
	engine::core::ConfigErrorCode errorCode = engine::core::ConfigErrorCode::ParseError;
	std::string file{};
	uint32_t line = 0u;
	uint32_t column = 0u;
	std::string keyPath{};
	std::string message{};
	uint64_t previousGeneration = 0ull;
	uint64_t activeGeneration = 0ull;
	ConfigFieldDiff diff{};

	[[nodiscard]] bool ok() const noexcept { return committed; }

	[[nodiscard]] std::string formatDiagnostic() const {
		std::ostringstream oss;
		oss << '[' << rollbackStatusName( rollbackStatus ) << "] ";
		if ( committed ) {
			oss << "gen " << previousGeneration << " -> " << activeGeneration << " (" << diff.formatHuman()
				<< ')';
			return oss.str();
		}
		oss << '[' << engine::core::configErrorCodeName( errorCode ) << "] ";
		if ( !file.empty() ) {
			oss << file;
			if ( line > 0u ) {
				oss << ':' << line;
				if ( column > 0u ) {
					oss << ':' << column;
				}
			}
			oss << ": ";
		}
		if ( !keyPath.empty() ) {
			oss << "key '" << keyPath << "': ";
		}
		oss << message << " (live generation " << activeGeneration << " preserved)";
		return oss.str();
	}

	[[nodiscard]] std::string toJson() const {
		std::string out;
		out.reserve( 256u );
		out.append( "{\"committed\":" );
		out.append( committed ? "true" : "false" );
		out.append( ",\"rollback_status\":" );
		detail::auditor::appendJsonEscapedString( out, rollbackStatusName( rollbackStatus ) );
		out.append( ",\"error_code\":" );
		detail::auditor::appendJsonEscapedString( out, engine::core::configErrorCodeName( errorCode ) );
		out.append( ",\"file\":" );
		detail::auditor::appendJsonEscapedString( out, file );
		out.append( ",\"line\":" );
		detail::auditor::appendUint64Json( out, line );
		out.append( ",\"col\":" );
		detail::auditor::appendUint64Json( out, column );
		out.append( ",\"key_path\":" );
		detail::auditor::appendJsonEscapedString( out, keyPath );
		out.append( ",\"message\":" );
		detail::auditor::appendJsonEscapedString( out, message );
		out.append( ",\"previous_generation\":" );
		detail::auditor::appendUint64Json( out, previousGeneration );
		out.append( ",\"active_generation\":" );
		detail::auditor::appendUint64Json( out, activeGeneration );
		out.append( ",\"diff\":" );
		out.append( diff.toJson() );
		out.push_back( '}' );
		return out;
	}
};

template <engine::core::ConfigSchema T>
	requires std::copy_constructible<T>
class TransactionalConfigReloader {
public:
	using InvariantFn = std::function<std::optional<TransactionalInvariantFailure>( const T& )>;

private:
	struct GenerationSnapshot {
		uint64_t generation = 0ull;
		T value;
		engine::core::ConfigObject object{};
		std::string canonicalJson{};
		std::string sourceLabel{};
		ConfigFieldDiff diffFromPrevious{};
	};

	ConfigProvenanceAndWiringAuditorConfig auditorConfig_{};
	engine::core::ConfigRegistry* registry_ = nullptr;
	ConfigProvenanceTracker* provenanceTracker_ = nullptr;
	std::string registryKey_{};
	std::string provenanceModulePath_{};
	InvariantFn invariantFn_{};

	bool initialized_ = false;
	std::optional<T> liveValue_{};
	engine::core::ConfigObject liveObject_{};
	std::string liveSourceLabel_{};
	uint64_t activeGeneration_ = 0ull;
	uint64_t nextGenerationId_ = 0ull;
	std::deque<GenerationSnapshot> history_{};

	[[nodiscard]] static ConfigFieldDiff computeObjectDiff( const engine::core::ConfigObject& beforeObj,
															std::string_view beforeSource,
															const engine::core::ConfigObject& afterObj,
															std::string_view afterSource ) {
		std::vector<detail::auditor::FlattenedLeaf> beforeLeaves;
		std::vector<detail::auditor::FlattenedLeaf> afterLeaves;
		detail::auditor::flattenConfigObjectLeaves( beforeObj, {}, beforeSource, beforeLeaves );
		detail::auditor::flattenConfigObjectLeaves( afterObj, {}, afterSource, afterLeaves );

		auto byKey = []( const detail::auditor::FlattenedLeaf& a, const detail::auditor::FlattenedLeaf& b ) {
			return a.keyPath < b.keyPath;
		};
		std::sort( beforeLeaves.begin(), beforeLeaves.end(), byKey );
		std::sort( afterLeaves.begin(), afterLeaves.end(), byKey );

		ConfigFieldDiff diff{};
		size_t i = 0u;
		size_t j = 0u;
		while ( i < beforeLeaves.size() || j < afterLeaves.size() ) {
			if ( j >= afterLeaves.size() ||
				 ( i < beforeLeaves.size() && beforeLeaves[i].keyPath < afterLeaves[j].keyPath ) ) {
				const auto& b = beforeLeaves[i++];
				diff.changes.push_back( ConfigFieldDiffEntry{
					ConfigFieldChangeKind::Removed,
					b.keyPath,
					b.formattedValue,
					{},
					b.sourceFile,
					b.line,
					b.column,
				} );
			} else if ( i >= beforeLeaves.size() || afterLeaves[j].keyPath < beforeLeaves[i].keyPath ) {
				const auto& a = afterLeaves[j++];
				diff.changes.push_back( ConfigFieldDiffEntry{
					ConfigFieldChangeKind::Added,
					a.keyPath,
					{},
					a.formattedValue,
					a.sourceFile,
					a.line,
					a.column,
				} );
			} else {
				const auto& b = beforeLeaves[i++];
				const auto& a = afterLeaves[j++];
				if ( b.formattedValue != a.formattedValue ) {
					diff.changes.push_back( ConfigFieldDiffEntry{
						ConfigFieldChangeKind::Modified,
						a.keyPath,
						b.formattedValue,
						a.formattedValue,
						a.sourceFile,
						a.line,
						a.column,
					} );
				}
			}
		}
		return diff;
	}

	[[nodiscard]] TransactionalReloadResult makeFailure( const engine::core::ConfigError& err,
														 RollbackStatus status ) const {
		TransactionalReloadResult res{};
		res.committed = false;
		res.rollbackStatus = status;
		res.errorCode = err.code;
		res.file = err.filePath;
		res.line = err.line;
		res.column = err.column;
		res.keyPath = err.keyPath;
		res.message = err.message;
		res.previousGeneration = activeGeneration_;
		res.activeGeneration = activeGeneration_;
		return res;
	}

	[[nodiscard]] engine::core::ConfigResult<engine::fx::Unit>
	commitToRegistryAtomically( engine::core::ConfigRegistry& registry, std::string_view key,
								std::string_view canonicalJson, std::string_view sourcePath ) {
		auto staging = registry.createValidationStaging();
		auto loadRes = staging->template loadFromMemory<T>( key, canonicalJson, sourcePath );
		if ( !loadRes ) {
			return engine::core::configErr<engine::fx::Unit>( std::move( loadRes ).error() );
		}
		return registry.commitValidatedStaging( *staging );
	}

	void pushHistorySnapshot( uint64_t gen, const T& val, const engine::core::ConfigObject& obj,
							  std::string canonicalJson, std::string sourceLabel, ConfigFieldDiff diff ) {
		history_.push_back( GenerationSnapshot{
			gen,
			val,
			obj.clone(),
			std::move( canonicalJson ),
			std::move( sourceLabel ),
			std::move( diff ),
		} );
		const size_t maxHist = std::max<size_t>( 1u, static_cast<size_t>( auditorConfig_.maxHistoryGenerations ) );
		while ( history_.size() > maxHist ) {
			history_.pop_front();
		}
	}

	void recordDiffProvenance( const ConfigFieldDiff& diff, ConfigProvenanceLayer layer,
							   std::string_view fallbackSource, uint64_t revision ) {
		if ( provenanceTracker_ == nullptr || !provenanceTracker_->isEnabled() ) {
			return;
		}
		const std::string_view modPath =
			provenanceModulePath_.empty() ? std::string_view( registryKey_ ) : std::string_view( provenanceModulePath_ );
		for ( const ConfigFieldDiffEntry& change : diff.changes ) {
			if ( change.kind == ConfigFieldChangeKind::Removed ) {
				continue;
			}
			const std::string_view src =
				change.sourceFile.empty() ? fallbackSource : std::string_view( change.sourceFile );
			(void)provenanceTracker_->recordOverride( modPath, change.keyPath, layer, src, change.line,
													  change.newValue, revision, change.column );
		}
	}

public:
	TransactionalConfigReloader() = default;
	explicit TransactionalConfigReloader( const ConfigProvenanceAndWiringAuditorConfig& auditorCfg )
		: auditorConfig_( auditorCfg ) {}

	void configure( const ConfigProvenanceAndWiringAuditorConfig& auditorCfg ) {
		auditorConfig_ = auditorCfg;
		const size_t maxHist = std::max<size_t>( 1u, static_cast<size_t>( auditorConfig_.maxHistoryGenerations ) );
		while ( history_.size() > maxHist ) {
			history_.pop_front();
		}
	}

	void setInvariantValidator( InvariantFn fn ) { invariantFn_ = std::move( fn ); }

	void attachProvenanceTracker( ConfigProvenanceTracker* tracker, std::string_view modulePath = {} ) {
		provenanceTracker_ = tracker;
		provenanceModulePath_ = std::string( modulePath );
	}

	[[nodiscard]] TransactionalReloadResult initializeFromJson( engine::core::ConfigRegistry& registry,
																std::string_view registryKey,
																std::string_view baseJson,
																std::string_view sourcePath = "<memory>" ) {
		auto doc = engine::core::parseConfigJson( baseJson, sourcePath );
		if ( !doc ) {
			return makeFailure( doc.error(), RollbackStatus::PreservedLiveSnapshot );
		}
		if ( !doc.value().isObject() ) {
			return makeFailure(
				engine::core::ConfigError{
					engine::core::ConfigErrorCode::TypeMismatch,
					std::string( sourcePath ),
					std::string( registryKey ),
					doc.value().line(),
					doc.value().column(),
					"config root JSON value must be an object",
				},
				RollbackStatus::PreservedLiveSnapshot );
		}

		const engine::core::ConfigObject& rootObj = doc.value().asObject();
		auto parsed = T::fromConfig( rootObj, sourcePath );
		if ( !parsed ) {
			return makeFailure( parsed.error(), RollbackStatus::PreservedLiveSnapshot );
		}

		if ( invariantFn_ ) {
			if ( auto invFail = invariantFn_( parsed.value() ); invFail.has_value() ) {
				uint32_t errLine = 1u;
				uint32_t errCol = 1u;
				std::string errFile( sourcePath );
				if ( const auto* mem = detail::auditor::lookupNestedConfigMember( rootObj, invFail->keyPath ) ) {
					errLine = mem->value.line();
					errCol = mem->value.column();
					if ( !mem->sourceFile.empty() ) {
						errFile = mem->sourceFile;
					}
				}
				return makeFailure(
					engine::core::ConfigError{
						engine::core::ConfigErrorCode::RangeViolation,
						std::move( errFile ),
						std::move( invFail->keyPath ),
						errLine,
						errCol,
						std::move( invFail->message ),
					},
					RollbackStatus::PreservedLiveSnapshot );
			}
		}

		auto canonicalRes = detail::auditor::serializeConfigObjectJson( rootObj );
		if ( !canonicalRes ) {
			return makeFailure( canonicalRes.error(), RollbackStatus::PreservedLiveSnapshot );
		}

		auto commitRes = commitToRegistryAtomically( registry, registryKey, canonicalRes.value(), sourcePath );
		if ( !commitRes ) {
			return makeFailure( commitRes.error(), RollbackStatus::PreservedLiveSnapshot );
		}

		registry_ = &registry;
		registryKey_ = std::string( registryKey );
		if ( provenanceModulePath_.empty() ) {
			provenanceModulePath_ = registryKey_;
		}
		liveValue_.emplace( std::move( parsed ).value() );
		liveObject_ = rootObj.clone();
		detail::auditor::stampSourceFileIfEmpty( liveObject_, sourcePath );
		liveSourceLabel_ = std::string( sourcePath );
		initialized_ = true;
		history_.clear();
		nextGenerationId_ = 1ull;
		activeGeneration_ = 1ull;

		pushHistorySnapshot( activeGeneration_, *liveValue_, liveObject_, std::move( canonicalRes ).value(),
							 liveSourceLabel_, ConfigFieldDiff{} );

		if ( provenanceTracker_ != nullptr && provenanceTracker_->isEnabled() ) {
			(void)provenanceTracker_->recordLayerObject( provenanceModulePath_, liveObject_,
														 ConfigProvenanceLayer::EngineBase, sourcePath,
														 activeGeneration_, false );
		}

		TransactionalReloadResult okRes{};
		okRes.committed = true;
		okRes.rollbackStatus = RollbackStatus::Committed;
		okRes.file = std::string( sourcePath );
		okRes.previousGeneration = 0ull;
		okRes.activeGeneration = activeGeneration_;
		return okRes;
	}

	[[nodiscard]] TransactionalReloadResult initializeFromEngineModule( engine::core::ConfigRegistry& registry,
																		std::string_view engineModulePath ) {
		std::filesystem::path resolvedPath;
		try {
			resolvedPath = engine::core::resolveEngineConfigPath( engineModulePath, registry.rootOverride() );
		} catch ( const engine::core::ConfigException& ex ) {
			return makeFailure( ex.error(), RollbackStatus::PreservedLiveSnapshot );
		}
		std::error_code ec;
		if ( !std::filesystem::exists( resolvedPath, ec ) ) {
			return makeFailure(
				engine::core::ConfigError{
					engine::core::ConfigErrorCode::FileNotFound,
					resolvedPath.string(),
					std::string( engineModulePath ),
					0u,
					0u,
					"engine config file does not exist",
				},
				RollbackStatus::PreservedLiveSnapshot );
		}
		std::ifstream inFile( resolvedPath, std::ios::binary );
		if ( !inFile ) {
			return makeFailure(
				engine::core::ConfigError{
					engine::core::ConfigErrorCode::ReadError,
					resolvedPath.string(),
					std::string( engineModulePath ),
					0u,
					0u,
					"failed to open engine config file for reading",
				},
				RollbackStatus::PreservedLiveSnapshot );
		}
		std::ostringstream rawBuf;
		rawBuf << inFile.rdbuf();
		if ( inFile.bad() ) {
			return makeFailure(
				engine::core::ConfigError{
					engine::core::ConfigErrorCode::ReadError,
					resolvedPath.string(),
					std::string( engineModulePath ),
					0u,
					0u,
					"I/O error while reading engine config file",
				},
				RollbackStatus::PreservedLiveSnapshot );
		}
		std::string regKey;
		regKey.reserve( 7u + engineModulePath.size() );
		regKey.append( "Engine/" );
		regKey.append( engineModulePath );
		if ( provenanceModulePath_.empty() ) {
			provenanceModulePath_ = std::string( engineModulePath );
		}
		return initializeFromJson( registry, regKey, rawBuf.str(), resolvedPath.string() );
	}

	[[nodiscard]] TransactionalReloadResult stageAndCommitPatch( std::string_view jsonPatch,
																 std::string_view patchSourceFile = "<patch>" ) {
		if ( !initialized_ || registry_ == nullptr || !liveValue_.has_value() ) {
			return makeFailure(
				engine::core::ConfigError{
					engine::core::ConfigErrorCode::FileNotFound,
					std::string( patchSourceFile ),
					registryKey_,
					0u,
					0u,
					"TransactionalConfigReloader is not initialized",
				},
				RollbackStatus::RollbackFailed );
		}

		auto patchDoc = engine::core::parseConfigJson( jsonPatch, patchSourceFile );
		if ( !patchDoc ) {
			return makeFailure( patchDoc.error(), RollbackStatus::PreservedLiveSnapshot );
		}
		if ( !patchDoc.value().isObject() ) {
			return makeFailure(
				engine::core::ConfigError{
					engine::core::ConfigErrorCode::TypeMismatch,
					std::string( patchSourceFile ),
					registryKey_,
					patchDoc.value().line(),
					patchDoc.value().column(),
					"staged config patch root JSON value must be an object",
				},
				RollbackStatus::PreservedLiveSnapshot );
		}

		auto mergedRes =
			engine::core::mergeConfigObject( liveObject_, patchDoc.value().asObject(), patchSourceFile );
		if ( !mergedRes ) {
			return makeFailure( mergedRes.error(), RollbackStatus::PreservedLiveSnapshot );
		}
		engine::core::ConfigObject mergedObj = std::move( mergedRes ).value();

		auto parsed = T::fromConfig( mergedObj, patchSourceFile );
		if ( !parsed ) {
			return makeFailure( parsed.error(), RollbackStatus::PreservedLiveSnapshot );
		}

		if ( invariantFn_ ) {
			if ( auto invFail = invariantFn_( parsed.value() ); invFail.has_value() ) {
				uint32_t errLine = patchDoc.value().line();
				uint32_t errCol = patchDoc.value().column();
				std::string errFile( patchSourceFile );
				if ( const auto* mem =
						 detail::auditor::lookupNestedConfigMember( mergedObj, invFail->keyPath ) ) {
					errLine = mem->value.line();
					errCol = mem->value.column();
					if ( !mem->sourceFile.empty() ) {
						errFile = mem->sourceFile;
					}
				}
				return makeFailure(
					engine::core::ConfigError{
						engine::core::ConfigErrorCode::RangeViolation,
						std::move( errFile ),
						std::move( invFail->keyPath ),
						errLine,
						errCol,
						std::move( invFail->message ),
					},
					RollbackStatus::PreservedLiveSnapshot );
			}
		}

		ConfigFieldDiff diff = computeObjectDiff( liveObject_, liveSourceLabel_, mergedObj, patchSourceFile );
		if ( diff.empty() ) {
			TransactionalReloadResult unchanged{};
			unchanged.committed = true;
			unchanged.rollbackStatus = RollbackStatus::Unchanged;
			unchanged.file = std::string( patchSourceFile );
			unchanged.previousGeneration = activeGeneration_;
			unchanged.activeGeneration = activeGeneration_;
			return unchanged;
		}

		auto canonicalRes = detail::auditor::serializeConfigObjectJson( mergedObj );
		if ( !canonicalRes ) {
			return makeFailure( canonicalRes.error(), RollbackStatus::PreservedLiveSnapshot );
		}

		auto commitRes =
			commitToRegistryAtomically( *registry_, registryKey_, canonicalRes.value(), patchSourceFile );
		if ( !commitRes ) {
			return makeFailure( commitRes.error(), RollbackStatus::PreservedLiveSnapshot );
		}

		const uint64_t prevGen = activeGeneration_;
		const uint64_t nextGen = ++nextGenerationId_;
		liveValue_.emplace( std::move( parsed ).value() );
		liveObject_ = std::move( mergedObj );
		liveSourceLabel_ = std::string( patchSourceFile );
		activeGeneration_ = nextGen;

		pushHistorySnapshot( activeGeneration_, *liveValue_, liveObject_, std::move( canonicalRes ).value(),
							 liveSourceLabel_, diff );
		recordDiffProvenance( diff, ConfigProvenanceLayer::ProgrammaticRuntimeOverride, patchSourceFile,
							  activeGeneration_ );

		TransactionalReloadResult res{};
		res.committed = true;
		res.rollbackStatus = RollbackStatus::Committed;
		res.file = std::string( patchSourceFile );
		res.previousGeneration = prevGen;
		res.activeGeneration = activeGeneration_;
		res.diff = std::move( diff );
		return res;
	}

	[[nodiscard]] TransactionalReloadResult rollbackToGeneration( uint64_t targetGeneration ) {
		if ( !initialized_ || registry_ == nullptr || !liveValue_.has_value() ) {
			return makeFailure(
				engine::core::ConfigError{
					engine::core::ConfigErrorCode::FileNotFound,
					{},
					registryKey_,
					0u,
					0u,
					"cannot rollback uninitialized TransactionalConfigReloader",
				},
				RollbackStatus::RollbackFailed );
		}

		const GenerationSnapshot* target = nullptr;
		for ( const GenerationSnapshot& snap : history_ ) {
			if ( snap.generation == targetGeneration ) {
				target = &snap;
				break;
			}
		}
		if ( target == nullptr ) {
			return makeFailure(
				engine::core::ConfigError{
					engine::core::ConfigErrorCode::FileNotFound,
					{},
					registryKey_,
					0u,
					0u,
					"requested rollback generation " + std::to_string( targetGeneration ) +
						" not found in history",
				},
				RollbackStatus::GenerationNotFound );
		}

		const std::string rollbackLabel = "<rollback:gen_" + std::to_string( targetGeneration ) + ">";
		ConfigFieldDiff diff = computeObjectDiff( liveObject_, liveSourceLabel_, target->object, rollbackLabel );

		auto commitRes =
			commitToRegistryAtomically( *registry_, registryKey_, target->canonicalJson, rollbackLabel );
		if ( !commitRes ) {
			return makeFailure( commitRes.error(), RollbackStatus::RollbackFailed );
		}

		const uint64_t prevGen = activeGeneration_;
		liveValue_.emplace( target->value );
		liveObject_ = target->object.clone();
		liveSourceLabel_ = target->sourceLabel;
		activeGeneration_ = target->generation;

		const uint64_t provenanceRev = ++nextGenerationId_;
		recordDiffProvenance( diff, ConfigProvenanceLayer::ProgrammaticRuntimeOverride, rollbackLabel,
							  provenanceRev );

		TransactionalReloadResult res{};
		res.committed = true;
		res.rollbackStatus = RollbackStatus::RolledBack;
		res.file = rollbackLabel;
		res.previousGeneration = prevGen;
		res.activeGeneration = activeGeneration_;
		res.diff = std::move( diff );
		return res;
	}

	[[nodiscard]] bool isInitialized() const noexcept { return initialized_ && liveValue_.has_value(); }
	[[nodiscard]] const T& current() const { return *liveValue_; }
	[[nodiscard]] const T* currentPtr() const noexcept { return liveValue_.has_value() ? &( *liveValue_ ) : nullptr; }
	[[nodiscard]] uint64_t activeGeneration() const noexcept { return activeGeneration_; }
	[[nodiscard]] size_t historySize() const noexcept { return history_.size(); }
	[[nodiscard]] const std::string& registryKey() const noexcept { return registryKey_; }

	[[nodiscard]] std::vector<uint64_t> availableGenerations() const {
		std::vector<uint64_t> gens;
		gens.reserve( history_.size() );
		for ( const GenerationSnapshot& snap : history_ ) {
			gens.push_back( snap.generation );
		}
		return gens;
	}

	[[nodiscard]] std::optional<T> snapshotAtGeneration( uint64_t targetGeneration ) const {
		for ( const GenerationSnapshot& snap : history_ ) {
			if ( snap.generation == targetGeneration ) {
				return snap.value;
			}
		}
		return std::nullopt;
	}
};

// ============================================================================
// 4. Static & Live Dead-Wire Signal-Flow Auditor (`LiveWiringAuditor`)
// ============================================================================

struct WiringNodeDesc {
	std::string nodeId{};
	std::string label{};
	WiringNodeKind kind = WiringNodeKind::Subsystem;
	bool active = true;
	bool hasExplicitArbiter = false;
};

struct WiringEdgeDesc {
	std::string fromNode{};
	std::string toNode{};
	std::string channelName{};
	std::string siUnit{};
	std::string expectedConsumerSiUnit{};
	int32_t priority = 0;
	double dampingGain = 1.0;
	double payloadRateHz = 60.0;
	bool active = true;
	bool hasExplicitArbiter = false;
};

struct WiringDefect {
	WiringDefectKind kind = WiringDefectKind::OrphanedProducer;
	WiringSeverity severity = WiringSeverity::Error;
	std::string channelName{};
	std::vector<std::string> nodeIds{};
	std::vector<uint32_t> edgeIndices{};
	std::vector<std::string> cyclePath{};
	double measuredLoopGain = 0.0;
	std::string producerUnit{};
	std::string consumerUnit{};
	std::string message{};
	std::string remediation{};
};

struct WiringAuditReport {
	WiringAuditSummaryPod summary{};
	std::vector<WiringDefect> defects{};
	std::vector<std::vector<std::string>> cyclicSccs{};

	[[nodiscard]] bool healthy() const noexcept { return defects.empty(); }

	[[nodiscard]] bool hasDefectKind( WiringDefectKind kind ) const noexcept {
		for ( const WiringDefect& d : defects ) {
			if ( d.kind == kind ) {
				return true;
			}
		}
		return false;
	}

	[[nodiscard]] uint32_t countDefectKind( WiringDefectKind kind ) const noexcept {
		uint32_t count = 0u;
		for ( const WiringDefect& d : defects ) {
			if ( d.kind == kind ) {
				++count;
			}
		}
		return count;
	}

	[[nodiscard]] std::string formatHumanSummary() const {
		std::ostringstream oss;
		if ( summary.auditorEnabled == 0u ) {
			oss << "LiveWiringAuditor disabled (0 defects evaluated).";
			return oss.str();
		}
		oss << "Wiring Audit: " << ( healthy() ? "HEALTHY" : "DEFECTIVE" ) << " | nodes=" << summary.nodeCount
			<< " (active=" << summary.activeNodeCount << "), edges=" << summary.edgeCount
			<< " (active=" << summary.activeEdgeCount << "), defects=" << summary.totalDefectCount;
		if ( summary.dampedCycleCount > 0u ) {
			oss << ", damped_cycles=" << summary.dampedCycleCount;
		}
		for ( size_t i = 0u; i < defects.size(); ++i ) {
			const WiringDefect& d = defects[i];
			oss << "\n  [" << wiringSeverityName( d.severity ) << "][" << wiringDefectKindName( d.kind )
				<< "] " << d.message;
			if ( !d.remediation.empty() ) {
				oss << " -> " << d.remediation;
			}
		}
		return oss.str();
	}

	[[nodiscard]] std::string toJson() const {
		std::string out;
		out.reserve( 256u + defects.size() * 256u );
		out.append( "{\"schema_version\":1,\"auditor_enabled\":" );
		out.append( summary.auditorEnabled != 0u ? "true" : "false" );
		out.append( ",\"healthy\":" );
		out.append( healthy() ? "true" : "false" );
		out.append( ",\"summary\":{\"node_count\":" );
		detail::auditor::appendUint64Json( out, summary.nodeCount );
		out.append( ",\"active_node_count\":" );
		detail::auditor::appendUint64Json( out, summary.activeNodeCount );
		out.append( ",\"edge_count\":" );
		detail::auditor::appendUint64Json( out, summary.edgeCount );
		out.append( ",\"active_edge_count\":" );
		detail::auditor::appendUint64Json( out, summary.activeEdgeCount );
		out.append( ",\"defect_count\":" );
		detail::auditor::appendUint64Json( out, summary.totalDefectCount );
		out.append( ",\"orphaned_producer_count\":" );
		detail::auditor::appendUint64Json( out, summary.orphanedProducerCount );
		out.append( ",\"starved_consumer_count\":" );
		detail::auditor::appendUint64Json( out, summary.starvedConsumerCount );
		out.append( ",\"unarbitrated_write_conflict_count\":" );
		detail::auditor::appendUint64Json( out, summary.unarbitratedWriteConflictCount );
		out.append( ",\"si_unit_mismatch_count\":" );
		detail::auditor::appendUint64Json( out, summary.siUnitMismatchCount );
		out.append( ",\"undamped_feedback_cycle_count\":" );
		detail::auditor::appendUint64Json( out, summary.undampedFeedbackCycleCount );
		out.append( ",\"unread_config_key_count\":" );
		detail::auditor::appendUint64Json( out, summary.unreadConfigKeyCount );
		out.append( ",\"damped_cycle_count\":" );
		detail::auditor::appendUint64Json( out, summary.dampedCycleCount );
		out.append( ",\"cyclic_scc_count\":" );
		detail::auditor::appendUint64Json( out, summary.cyclicSccCount );
		out.append( "},\"defects\":[" );
		for ( size_t i = 0u; i < defects.size(); ++i ) {
			if ( i > 0u ) {
				out.push_back( ',' );
			}
			const WiringDefect& d = defects[i];
			out.append( "{\"kind\":" );
			detail::auditor::appendJsonEscapedString( out, wiringDefectKindName( d.kind ) );
			out.append( ",\"severity\":" );
			detail::auditor::appendJsonEscapedString( out, wiringSeverityName( d.severity ) );
			out.append( ",\"channel_name\":" );
			detail::auditor::appendJsonEscapedString( out, d.channelName );
			out.append( ",\"node_ids\":[" );
			for ( size_t n = 0u; n < d.nodeIds.size(); ++n ) {
				if ( n > 0u ) {
					out.push_back( ',' );
				}
				detail::auditor::appendJsonEscapedString( out, d.nodeIds[n] );
			}
			out.append( "],\"edge_indices\":[" );
			for ( size_t e = 0u; e < d.edgeIndices.size(); ++e ) {
				if ( e > 0u ) {
					out.push_back( ',' );
				}
				detail::auditor::appendUint64Json( out, d.edgeIndices[e] );
			}
			out.append( "],\"cycle_path\":[" );
			for ( size_t c = 0u; c < d.cyclePath.size(); ++c ) {
				if ( c > 0u ) {
					out.push_back( ',' );
				}
				detail::auditor::appendJsonEscapedString( out, d.cyclePath[c] );
			}
			out.append( "],\"measured_loop_gain\":" );
			detail::auditor::appendDoubleJson( out, d.measuredLoopGain, true );
			out.append( ",\"producer_unit\":" );
			detail::auditor::appendJsonEscapedString( out, d.producerUnit );
			out.append( ",\"consumer_unit\":" );
			detail::auditor::appendJsonEscapedString( out, d.consumerUnit );
			out.append( ",\"message\":" );
			detail::auditor::appendJsonEscapedString( out, d.message );
			out.append( ",\"remediation\":" );
			detail::auditor::appendJsonEscapedString( out, d.remediation );
			out.push_back( '}' );
		}
		out.append( "]}" );
		return out;
	}
};

class LiveWiringAuditor {
	ConfigProvenanceAndWiringAuditorConfig config_{};
	std::vector<WiringNodeDesc> nodes_{};
	std::vector<uint32_t> nextNodeInBucket_{};
	engine::core::FlatHashMap<uint64_t, uint32_t> nodeBuckets_{};
	std::vector<WiringEdgeDesc> edges_{};
	std::vector<std::string> explicitArbitratedChannels_{};
	const ConfigProvenanceTracker* attachedProvenanceTracker_ = nullptr;

	[[nodiscard]] bool isChannelExplicitlyArbitrated( std::string_view channelName ) const noexcept {
		for ( const std::string& ch : explicitArbitratedChannels_ ) {
			if ( ch == channelName ) {
				return true;
			}
		}
		return false;
	}

	struct ProducerBinding {
		std::string fromNode{};
		uint32_t edgeIdx = 0u;
		std::string siUnit{};
		int32_t priority = 0;
		bool hasExplicitArbiter = false;
	};

	struct ConsumerBinding {
		std::string toNode{};
		uint32_t edgeIdx = 0u;
		std::string expectedSiUnit{};
		int32_t priority = 0;
	};

	struct HubChannelGroup {
		std::string hubNodeId{};
		std::string channelName{};
		bool hubHasExplicitArbiter = false;
		std::vector<ProducerBinding> producers{};
		std::vector<ConsumerBinding> consumers{};
	};

	struct DirectTargetGroup {
		std::string targetNodeId{};
		std::string channelName{};
		bool targetHasExplicitArbiter = false;
		std::vector<ProducerBinding> writers{};
	};

	struct ActiveAdjEdge {
		uint32_t toActiveIdx = 0u;
		uint32_t edgeIdx = 0u;
		double absGain = 1.0;
		bool nonFiniteGain = false;
	};

	struct CycleResult {
		bool found = false;
		bool nonFinite = false;
		double loopGain = 0.0;
		std::vector<uint32_t> activeVertices{};
		std::vector<uint32_t> edgeIndices{};
	};

	[[nodiscard]] static CycleResult findMaxGainElementaryCycleInScc(
		const std::vector<uint32_t>& sccActiveIndices,
		const std::vector<std::vector<ActiveAdjEdge>>& globalAdj ) {
		CycleResult best{};
		const size_t k = sccActiveIndices.size();
		if ( k == 0u ) {
			return best;
		}

		std::vector<int32_t> globalToLocal( globalAdj.size(), -1 );
		for ( size_t i = 0u; i < k; ++i ) {
			globalToLocal[sccActiveIndices[i]] = static_cast<int32_t>( i );
		}

		struct LocalEdge {
			uint32_t toLocal = 0u;
			uint32_t edgeIdx = 0u;
			double absGain = 1.0;
			bool nonFiniteGain = false;
		};
		std::vector<std::vector<LocalEdge>> localAdj( k );

		auto considerBetter = [&]( bool nonFinite, double gain, std::vector<uint32_t> verts,
								   std::vector<uint32_t> edgeIdxs ) {
			const bool better =
				!best.found || ( nonFinite && !best.nonFinite ) || ( !best.nonFinite && gain > best.loopGain );
			if ( better ) {
				best.found = true;
				best.nonFinite = nonFinite;
				best.loopGain = gain;
				best.activeVertices = std::move( verts );
				best.edgeIndices = std::move( edgeIdxs );
			}
		};

		// Collapse parallel edges inside the SCC to the maximum-gain edge per ordered pair (u, v).
		for ( size_t uLocal = 0u; uLocal < k; ++uLocal ) {
			const uint32_t uGlobal = sccActiveIndices[uLocal];
			for ( const ActiveAdjEdge& e : globalAdj[uGlobal] ) {
				const int32_t vLocalSigned = globalToLocal[e.toActiveIdx];
				if ( vLocalSigned < 0 ) {
					continue;
				}
				const uint32_t vLocal = static_cast<uint32_t>( vLocalSigned );
				if ( vLocal == static_cast<uint32_t>( uLocal ) ) {
					// Self-loop elementary cycle: [uGlobal, uGlobal].
					considerBetter( e.nonFiniteGain,
									e.nonFiniteGain ? std::numeric_limits<double>::infinity() : e.absGain,
									{ uGlobal }, { e.edgeIdx } );
					continue;
				}
				bool merged = false;
				for ( LocalEdge& existing : localAdj[uLocal] ) {
					if ( existing.toLocal == vLocal ) {
						const bool stronger =
							( e.nonFiniteGain && !existing.nonFiniteGain ) ||
							( !existing.nonFiniteGain && e.absGain > existing.absGain );
						if ( stronger ) {
							existing.edgeIdx = e.edgeIdx;
							existing.absGain = e.absGain;
							existing.nonFiniteGain = e.nonFiniteGain;
						}
						merged = true;
						break;
					}
				}
				if ( !merged ) {
					localAdj[uLocal].push_back( LocalEdge{ vLocal, e.edgeIdx, e.absGain, e.nonFiniteGain } );
				}
			}
			std::sort( localAdj[uLocal].begin(), localAdj[uLocal].end(),
					   []( const LocalEdge& a, const LocalEdge& b ) { return a.toLocal < b.toLocal; } );
		}

		if ( k < 2u ) {
			return best;
		}

		struct DfsFrame {
			uint32_t uLocal = 0u;
			size_t edgeCursor = 0u;
			double gainSoFar = 1.0;
			bool nonFiniteSoFar = false;
			uint32_t incomingEdgeIdx = kInvalidAuditorIndex;
		};

		std::vector<uint8_t> inPath( k, 0u );
		std::vector<DfsFrame> stack;
		stack.reserve( k );
		uint32_t totalSteps = 0u;

		for ( uint32_t startLocal = 0u; startLocal < static_cast<uint32_t>( k ); ++startLocal ) {
			if ( totalSteps >= detail::auditor::kMaxCycleDfsStepsPerScc ) {
				break;
			}
			std::fill( inPath.begin(), inPath.end(), 0u );
			stack.clear();
			inPath[startLocal] = 1u;
			stack.push_back( DfsFrame{ startLocal, 0u, 1.0, false, kInvalidAuditorIndex } );

			while ( !stack.empty() && totalSteps < detail::auditor::kMaxCycleDfsStepsPerScc ) {
				++totalSteps;
				const uint32_t uLocal = stack.back().uLocal;
				const size_t cursor = stack.back().edgeCursor;
				if ( cursor >= localAdj[uLocal].size() ) {
					inPath[uLocal] = 0u;
					stack.pop_back();
					continue;
				}
				stack.back().edgeCursor = cursor + 1u;
				const double gainSoFar = stack.back().gainSoFar;
				const bool nonFiniteSoFar = stack.back().nonFiniteSoFar;
				const LocalEdge edge = localAdj[uLocal][cursor];

				const bool nextNonFinite = nonFiniteSoFar || edge.nonFiniteGain;
				const double nextGain = nextNonFinite ? std::numeric_limits<double>::infinity()
													  : ( gainSoFar * edge.absGain );

				if ( edge.toLocal == startLocal && stack.size() >= 2u ) {
					std::vector<uint32_t> verts;
					std::vector<uint32_t> edgeIdxs;
					verts.reserve( stack.size() );
					edgeIdxs.reserve( stack.size() );
					for ( size_t s = 0u; s < stack.size(); ++s ) {
						verts.push_back( sccActiveIndices[stack[s].uLocal] );
						if ( s > 0u ) {
							edgeIdxs.push_back( stack[s].incomingEdgeIdx );
						}
					}
					edgeIdxs.push_back( edge.edgeIdx );
					considerBetter( nextNonFinite, nextGain, std::move( verts ), std::move( edgeIdxs ) );
				} else if ( edge.toLocal > startLocal && inPath[edge.toLocal] == 0u ) {
					inPath[edge.toLocal] = 1u;
					stack.push_back( DfsFrame{ edge.toLocal, 0u, nextGain, nextNonFinite, edge.edgeIdx } );
				}
			}
		}

		return best;
	}

	static void addDefectToSummary( WiringAuditSummaryPod& summary, WiringDefectKind kind ) noexcept {
		++summary.totalDefectCount;
		switch ( kind ) {
			case WiringDefectKind::OrphanedProducer:
				++summary.orphanedProducerCount;
				break;
			case WiringDefectKind::StarvedConsumer:
				++summary.starvedConsumerCount;
				break;
			case WiringDefectKind::UnarbitratedWriteConflict:
				++summary.unarbitratedWriteConflictCount;
				break;
			case WiringDefectKind::SiUnitMismatch:
				++summary.siUnitMismatchCount;
				break;
			case WiringDefectKind::UndampedFeedbackCycle:
				++summary.undampedFeedbackCycleCount;
				break;
			case WiringDefectKind::UnreadConfigKey:
				++summary.unreadConfigKeyCount;
				break;
		}
	}

public:
	LiveWiringAuditor() = default;
	explicit LiveWiringAuditor( const ConfigProvenanceAndWiringAuditorConfig& cfg ) : config_( cfg ) {}

	void configure( const ConfigProvenanceAndWiringAuditorConfig& cfg ) {
		config_ = cfg;
		if ( !config_.enabled ) {
			clear();
		}
	}

	void clear() noexcept {
		nodes_.clear();
		nextNodeInBucket_.clear();
		nodeBuckets_.clear();
		edges_.clear();
		explicitArbitratedChannels_.clear();
	}

	void attachProvenanceTracker( const ConfigProvenanceTracker* tracker ) noexcept {
		attachedProvenanceTracker_ = tracker;
	}

	[[nodiscard]] const ConfigProvenanceAndWiringAuditorConfig& config() const noexcept { return config_; }
	[[nodiscard]] bool isEnabled() const noexcept { return config_.enabled; }
	[[nodiscard]] const std::vector<WiringNodeDesc>& nodes() const noexcept { return nodes_; }
	[[nodiscard]] const std::vector<WiringEdgeDesc>& edges() const noexcept { return edges_; }

	[[nodiscard]] uint32_t findNodeIndex( std::string_view nodeId ) const noexcept {
		const uint64_t h = detail::auditor::hashString64( nodeId );
		const uint32_t* head = nodeBuckets_.findPtr( h );
		if ( head == nullptr ) {
			return kInvalidAuditorIndex;
		}
		uint32_t idx = *head;
		while ( idx != kInvalidAuditorIndex ) {
			if ( nodes_[idx].nodeId == nodeId ) {
				return idx;
			}
			idx = nextNodeInBucket_[idx];
		}
		return kInvalidAuditorIndex;
	}

	bool registerNode( const WiringNodeDesc& desc ) {
		if ( !config_.enabled || desc.nodeId.empty() ) {
			return false;
		}
		WiringNodeDesc copy = desc;
		if ( copy.label.empty() ) {
			copy.label = copy.nodeId;
		}
		const uint32_t existing = findNodeIndex( copy.nodeId );
		if ( existing != kInvalidAuditorIndex ) {
			nodes_[existing] = std::move( copy );
			return true;
		}
		if ( nodes_.size() >= static_cast<size_t>( config_.maxWiringNodes ) ) {
			return false;
		}
		const uint64_t h = detail::auditor::hashString64( copy.nodeId );
		uint32_t prevHead = kInvalidAuditorIndex;
		if ( const uint32_t* head = nodeBuckets_.findPtr( h ) ) {
			prevHead = *head;
		}
		const uint32_t newIdx = static_cast<uint32_t>( nodes_.size() );
		nodes_.push_back( std::move( copy ) );
		nextNodeInBucket_.push_back( prevHead );
		nodeBuckets_.insert_or_assign( h, newIdx );
		return true;
	}

	bool registerNode( std::string_view nodeId, std::string_view label, WiringNodeKind kind,
					   bool active = true, bool hasExplicitArbiter = false ) {
		if ( !config_.enabled || nodeId.empty() ) {
			return false;
		}
		return registerNode( WiringNodeDesc{
			std::string( nodeId ),
			label.empty() ? std::string( nodeId ) : std::string( label ),
			kind,
			active,
			hasExplicitArbiter,
		} );
	}

	bool setNodeActive( std::string_view nodeId, bool active ) noexcept {
		if ( !config_.enabled ) {
			return false;
		}
		const uint32_t idx = findNodeIndex( nodeId );
		if ( idx == kInvalidAuditorIndex ) {
			return false;
		}
		nodes_[idx].active = active;
		return true;
	}

	bool setNodeExplicitArbiter( std::string_view nodeId, bool hasExplicitArbiter ) noexcept {
		if ( !config_.enabled ) {
			return false;
		}
		const uint32_t idx = findNodeIndex( nodeId );
		if ( idx == kInvalidAuditorIndex ) {
			return false;
		}
		nodes_[idx].hasExplicitArbiter = hasExplicitArbiter;
		return true;
	}

	bool registerEdge( const WiringEdgeDesc& desc ) {
		if ( !config_.enabled || desc.fromNode.empty() || desc.toNode.empty() ) {
			return false;
		}
		if ( edges_.size() >= static_cast<size_t>( config_.maxWiringEdges ) ) {
			return false;
		}
		edges_.push_back( desc );
		return true;
	}

	bool setEdgeActive( size_t edgeIndex, bool active ) noexcept {
		if ( !config_.enabled || edgeIndex >= edges_.size() ) {
			return false;
		}
		edges_[edgeIndex].active = active;
		return true;
	}

	bool registerChannelArbiter( std::string_view channelName ) {
		if ( !config_.enabled || channelName.empty() ) {
			return false;
		}
		if ( !isChannelExplicitlyArbitrated( channelName ) ) {
			explicitArbitratedChannels_.emplace_back( channelName );
		}
		return true;
	}

	bool registerChannelProducer( std::string_view producerNodeId, std::string_view channelName,
								  std::string_view siUnit = {}, int32_t priority = 0,
								  double dampingGain = 1.0, double payloadRateHz = 60.0, bool active = true,
								  WiringNodeKind hubKind = WiringNodeKind::EventBusTopic ) {
		if ( !config_.enabled || producerNodeId.empty() || channelName.empty() ) {
			return false;
		}
		if ( findNodeIndex( producerNodeId ) == kInvalidAuditorIndex ) {
			if ( !registerNode( producerNodeId, producerNodeId, WiringNodeKind::Subsystem, active, false ) ) {
				return false;
			}
		}
		if ( findNodeIndex( channelName ) == kInvalidAuditorIndex ) {
			if ( !registerNode( channelName, channelName, hubKind, true, false ) ) {
				return false;
			}
		}
		return registerEdge( WiringEdgeDesc{
			std::string( producerNodeId ),
			std::string( channelName ),
			std::string( channelName ),
			std::string( siUnit ),
			{},
			priority,
			dampingGain,
			payloadRateHz,
			active,
			false,
		} );
	}

	bool registerChannelConsumer( std::string_view consumerNodeId, std::string_view channelName,
								  std::string_view expectedSiUnit = {}, int32_t priority = 0,
								  double dampingGain = 1.0, double payloadRateHz = 60.0, bool active = true,
								  WiringNodeKind hubKind = WiringNodeKind::EventBusTopic ) {
		if ( !config_.enabled || consumerNodeId.empty() || channelName.empty() ) {
			return false;
		}
		if ( findNodeIndex( consumerNodeId ) == kInvalidAuditorIndex ) {
			if ( !registerNode( consumerNodeId, consumerNodeId, WiringNodeKind::Subsystem, active, false ) ) {
				return false;
			}
		}
		if ( findNodeIndex( channelName ) == kInvalidAuditorIndex ) {
			if ( !registerNode( channelName, channelName, hubKind, true, false ) ) {
				return false;
			}
		}
		return registerEdge( WiringEdgeDesc{
			std::string( channelName ),
			std::string( consumerNodeId ),
			std::string( channelName ),
			std::string( expectedSiUnit ),
			std::string( expectedSiUnit ),
			priority,
			dampingGain,
			payloadRateHz,
			active,
			false,
		} );
	}

	// Direct live read-only introspection of OrraMetal's 6-port PhysicalFieldBus.
	PhysicalFieldBusIngestionSummaryPod
	ingestFromPhysicalFieldBus( const engine::core::fields::PhysicalFieldBus& bus,
								bool includeBuiltInSynergyConsumers = false ) {
		PhysicalFieldBusIngestionSummaryPod summary{};
		summary.busInitialized = bus.isInitialized() ? 1u : 0u;
		summary.auditorEnabled = config_.enabled ? 1u : 0u;
		if ( !config_.enabled ) {
			return summary;
		}

		auto ingestPort = [&]( std::string_view portChannel, std::string_view portLabel,
							   std::string_view portSiUnit, bool portEnabled, uint32_t producerCount,
							   bool hasGpuResources ) {
			if ( registerNode( portChannel, portLabel, WiringNodeKind::PhysicalFieldBusPort, portEnabled,
							   /*hasExplicitArbiter=*/true ) ) {
				++summary.portNodesRegistered;
			}
			if ( portEnabled ) {
				++summary.activePortCount;
			}
			if ( hasGpuResources ) {
				++summary.gpuBoundPortCount;
			}
			for ( uint32_t i = 0u; i < producerCount; ++i ) {
				const std::string prodId = std::string( portChannel ) + ".producer_" + std::to_string( i );
				const std::string prodLabel = std::string( portLabel ) + " Producer " + std::to_string( i );
				if ( registerNode( prodId, prodLabel, WiringNodeKind::Subsystem, portEnabled, false ) &&
					 registerEdge( WiringEdgeDesc{
						 prodId,
						 std::string( portChannel ),
						 std::string( portChannel ),
						 std::string( portSiUnit ),
						 {},
						 0,
						 1.0,
						 60.0,
						 portEnabled,
						 true,
					 } ) ) {
					++summary.activeProducerBindings;
				}
			}
		};

		const auto& velPort = bus.velocityPressure();
		ingestPort( kChannelPfbVelocityPressure, "PhysicalFieldBus::VelocityAndPressure", "m/s",
					velPort.isEnabled(), velPort.producerCount(), velPort.hasGpuResources() );
		summary.pressureImpulsePublished = velPort.pressureImpulsePublishedCount();

		const auto& surfPort = bus.surfaceLiquid();
		ingestPort( kChannelPfbSurfaceLiquid, "PhysicalFieldBus::SurfaceDepositAndLiquid", "mm",
					surfPort.isEnabled(), surfPort.producerCount(), surfPort.hasGpuResources() );
		summary.surfaceDepositPublished = surfPort.surfaceDepositPublishedCount();

		const auto& thermalPort = bus.thermalPhase();
		ingestPort( kChannelPfbThermalPhase, "PhysicalFieldBus::ThermalAndPhase", "K", thermalPort.isEnabled(),
					thermalPort.producerCount(), thermalPort.hasGpuResources() );

		const auto& porousPort = bus.porousSubstrate();
		ingestPort( kChannelPfbPorousSubstrate, "PhysicalFieldBus::PorousSubstrate", "1",
					porousPort.isEnabled(), porousPort.producerCount(), porousPort.hasGpuResources() );
		if ( porousPort.isEnabled() && porousPort.hasFeedbackReceivers() ) {
			const std::string fbId = "pfb.porous_substrate.feedback_receiver";
			if ( registerNode( fbId, "PorousSubstrate FeedbackReceiver", WiringNodeKind::Subsystem, true,
							   false ) &&
				 registerEdge( WiringEdgeDesc{
					 std::string( kChannelPfbPorousSubstrate ),
					 fbId,
					 std::string( kChannelPfbPorousSubstrate ),
					 "1",
					 "1",
					 0,
					 1.0,
					 60.0,
					 true,
					 false,
				 } ) ) {
				++summary.feedbackReceiverBindings;
			}
		}

		const auto& geomPort = bus.geometrySdf();
		ingestPort( kChannelPfbGeometrySdf, "PhysicalFieldBus::UnifiedGeometryAndSdf", "m",
					geomPort.isEnabled(), geomPort.producerCount(), geomPort.hasGpuResources() );

		const auto& specPort = bus.spectralIlluminants();
		ingestPort( kChannelPfbSpectralIlluminants, "PhysicalFieldBus::SpectralIlluminants", "lx",
					specPort.isEnabled(), specPort.count(), false );

		if ( includeBuiltInSynergyConsumers && surfPort.isEnabled() ) {
			if ( bus.config().enableAudioAcousticsSynergy ) {
				const std::string audioNode = "pfb.synergy.audio_acoustics";
				if ( registerNode( audioNode, "PhysicalFieldBus::AudioAcousticsSynergy",
								   WiringNodeKind::Subsystem, true, false ) &&
					 registerEdge( WiringEdgeDesc{
						 std::string( kChannelPfbSurfaceLiquid ),
						 audioNode,
						 std::string( kChannelPfbSurfaceLiquid ),
						 "mm",
						 "mm",
						 0,
						 1.0,
						 60.0,
						 true,
						 false,
					 } ) ) {
					++summary.synergyConsumerBindings;
				}
			}
			if ( bus.config().enableAiSensesSynergy ) {
				const std::string aiNode = "pfb.synergy.ai_senses";
				if ( registerNode( aiNode, "PhysicalFieldBus::AiSensesSynergy", WiringNodeKind::Subsystem, true,
								   false ) &&
					 registerEdge( WiringEdgeDesc{
						 std::string( kChannelPfbSurfaceLiquid ),
						 aiNode,
						 std::string( kChannelPfbSurfaceLiquid ),
						 "mm",
						 "mm",
						 0,
						 1.0,
						 60.0,
						 true,
						 false,
					 } ) ) {
					++summary.synergyConsumerBindings;
				}
			}
		}

		return summary;
	}

	// Deterministic full-graph audit checking all 6 silent-disconnect defect classes.
	[[nodiscard]] WiringAuditReport audit( const ConfigProvenanceTracker* overrideTracker = nullptr ) const {
		WiringAuditReport report{};
		if ( !config_.enabled ) {
			report.summary.auditorEnabled = 0u;
			report.summary.healthy = 1u;
			return report;
		}

		report.summary.auditorEnabled = 1u;
		report.summary.nodeCount = static_cast<uint32_t>( nodes_.size() );
		report.summary.edgeCount = static_cast<uint32_t>( edges_.size() );

		// Build deterministic sorted index of active nodes for SCC / cycle analysis.
		std::vector<uint32_t> activeNodeOrigIndices;
		activeNodeOrigIndices.reserve( nodes_.size() );
		for ( uint32_t i = 0u; i < static_cast<uint32_t>( nodes_.size() ); ++i ) {
			if ( nodes_[i].active ) {
				activeNodeOrigIndices.push_back( i );
			}
		}
		std::sort( activeNodeOrigIndices.begin(), activeNodeOrigIndices.end(),
				   [&]( uint32_t a, uint32_t b ) { return nodes_[a].nodeId < nodes_[b].nodeId; } );
		report.summary.activeNodeCount = static_cast<uint32_t>( activeNodeOrigIndices.size() );

		std::vector<uint32_t> origToActiveIdx( nodes_.size(), kInvalidAuditorIndex );
		for ( uint32_t activeIdx = 0u; activeIdx < static_cast<uint32_t>( activeNodeOrigIndices.size() );
			  ++activeIdx ) {
			origToActiveIdx[activeNodeOrigIndices[activeIdx]] = activeIdx;
		}

		std::vector<std::vector<ActiveAdjEdge>> activeAdj( activeNodeOrigIndices.size() );
		std::vector<HubChannelGroup> hubGroups;
		std::vector<DirectTargetGroup> directGroups;

		auto findOrCreateHubGroup = [&]( std::string_view hubNodeId, std::string_view channelName,
										 bool hubHasArbiter ) -> HubChannelGroup& {
			for ( HubChannelGroup& g : hubGroups ) {
				if ( g.hubNodeId == hubNodeId && g.channelName == channelName ) {
					return g;
				}
			}
			hubGroups.push_back( HubChannelGroup{
				std::string( hubNodeId ),
				std::string( channelName ),
				hubHasArbiter,
				{},
				{},
			} );
			return hubGroups.back();
		};

		auto findOrCreateDirectGroup = [&]( std::string_view targetNodeId, std::string_view channelName,
											bool targetHasArbiter ) -> DirectTargetGroup& {
			for ( DirectTargetGroup& g : directGroups ) {
				if ( g.targetNodeId == targetNodeId && g.channelName == channelName ) {
					return g;
				}
			}
			directGroups.push_back( DirectTargetGroup{
				std::string( targetNodeId ),
				std::string( channelName ),
				targetHasArbiter,
				{},
			} );
			return directGroups.back();
		};

		for ( uint32_t edgeIdx = 0u; edgeIdx < static_cast<uint32_t>( edges_.size() ); ++edgeIdx ) {
			const WiringEdgeDesc& e = edges_[edgeIdx];
			if ( !e.active ) {
				continue;
			}
			++report.summary.activeEdgeCount;

			const uint32_t fromOrig = findNodeIndex( e.fromNode );
			const uint32_t toOrig = findNodeIndex( e.toNode );
			const bool fromActive = ( fromOrig != kInvalidAuditorIndex && nodes_[fromOrig].active );
			const bool toActive = ( toOrig != kInvalidAuditorIndex && nodes_[toOrig].active );
			const bool fromIsHub =
				( fromOrig != kInvalidAuditorIndex && isChannelMediatingNodeKind( nodes_[fromOrig].kind ) );
			const bool toIsHub =
				( toOrig != kInvalidAuditorIndex && isChannelMediatingNodeKind( nodes_[toOrig].kind ) );

			const std::string effChannel = !e.channelName.empty()
											   ? e.channelName
											   : ( toIsHub ? e.toNode : ( fromIsHub ? e.fromNode : e.toNode ) );

			// Inactive endpoint detection on active edges.
			if ( fromActive && !toActive ) {
				if ( config_.flagOrphanedProducers ) {
					report.defects.push_back( WiringDefect{
						WiringDefectKind::OrphanedProducer,
						WiringSeverity::Warning,
						effChannel,
						{ e.fromNode, e.toNode },
						{ edgeIdx },
						{},
						0.0,
						e.siUnit,
						{},
						"Active producer '" + e.fromNode + "' writes channel '" + effChannel +
							"' into inactive/unregistered sink '" + e.toNode + "'",
						"Activate target node '" + e.toNode + "' or remove dead wire.",
					} );
					addDefectToSummary( report.summary, WiringDefectKind::OrphanedProducer );
				}
				continue;
			}
			if ( !fromActive && toActive ) {
				if ( config_.flagStarvedConsumers ) {
					const std::string expUnit =
						!e.expectedConsumerSiUnit.empty() ? e.expectedConsumerSiUnit : e.siUnit;
					report.defects.push_back( WiringDefect{
						WiringDefectKind::StarvedConsumer,
						WiringSeverity::Error,
						effChannel,
						{ e.fromNode, e.toNode },
						{ edgeIdx },
						{},
						0.0,
						{},
						expUnit,
						"Active consumer '" + e.toNode + "' reads channel '" + effChannel +
							"' from inactive/unregistered source '" + e.fromNode + "'",
						"Activate source node '" + e.fromNode + "' or connect an active producer.",
					} );
					addDefectToSummary( report.summary, WiringDefectKind::StarvedConsumer );
				}
				continue;
			}
			if ( !fromActive || !toActive ) {
				continue;
			}

			// Add to directed active graph for Tarjan SCC / cycle analysis.
			const uint32_t uActive = origToActiveIdx[fromOrig];
			const uint32_t vActive = origToActiveIdx[toOrig];
			const bool gainFinite = std::isfinite( e.dampingGain );
			activeAdj[uActive].push_back( ActiveAdjEdge{
				vActive,
				edgeIdx,
				gainFinite ? std::abs( e.dampingGain ) : std::numeric_limits<double>::infinity(),
				!gainFinite,
			} );

			// Direct-edge SI unit mismatch check (producer siUnit vs explicit expectedConsumerSiUnit).
			if ( config_.flagUnitMismatches && !e.siUnit.empty() && !e.expectedConsumerSiUnit.empty() &&
				 e.siUnit != e.expectedConsumerSiUnit ) {
				report.defects.push_back( WiringDefect{
					WiringDefectKind::SiUnitMismatch,
					WiringSeverity::Error,
					effChannel,
					{ e.fromNode, e.toNode },
					{ edgeIdx },
					{},
					0.0,
					e.siUnit,
					e.expectedConsumerSiUnit,
					"SI unit mismatch on direct wire '" + effChannel + "' (" + e.fromNode + " -> " + e.toNode +
						"): producer emits [" + e.siUnit + "] but consumer expects [" +
						e.expectedConsumerSiUnit + "]",
					"Convert signal at producer/consumer boundary or align SI units.",
				} );
				addDefectToSummary( report.summary, WiringDefectKind::SiUnitMismatch );
			}

			if ( toIsHub ) {
				HubChannelGroup& grp =
					findOrCreateHubGroup( e.toNode, effChannel, nodes_[toOrig].hasExplicitArbiter );
				grp.producers.push_back( ProducerBinding{
					e.fromNode,
					edgeIdx,
					e.siUnit,
					e.priority,
					e.hasExplicitArbiter || nodes_[toOrig].hasExplicitArbiter,
				} );
			}
			if ( fromIsHub ) {
				HubChannelGroup& grp =
					findOrCreateHubGroup( e.fromNode, effChannel, nodes_[fromOrig].hasExplicitArbiter );
				const std::string expUnit =
					!e.expectedConsumerSiUnit.empty() ? e.expectedConsumerSiUnit : e.siUnit;
				grp.consumers.push_back( ConsumerBinding{
					e.toNode,
					edgeIdx,
					expUnit,
					e.priority,
				} );
			}
			if ( !fromIsHub && !toIsHub && !e.channelName.empty() ) {
				DirectTargetGroup& dgrp =
					findOrCreateDirectGroup( e.toNode, e.channelName, nodes_[toOrig].hasExplicitArbiter );
				dgrp.writers.push_back( ProducerBinding{
					e.fromNode,
					edgeIdx,
					e.siUnit,
					e.priority,
					e.hasExplicitArbiter || nodes_[toOrig].hasExplicitArbiter,
				} );
			}
		}

		// Deterministic ordering of hub & direct groups.
		std::sort( hubGroups.begin(), hubGroups.end(), []( const HubChannelGroup& a, const HubChannelGroup& b ) {
			if ( a.hubNodeId != b.hubNodeId ) {
				return a.hubNodeId < b.hubNodeId;
			}
			return a.channelName < b.channelName;
		} );
		std::sort( directGroups.begin(), directGroups.end(),
				   []( const DirectTargetGroup& a, const DirectTargetGroup& b ) {
					   if ( a.targetNodeId != b.targetNodeId ) {
						   return a.targetNodeId < b.targetNodeId;
					   }
					   return a.channelName < b.channelName;
				   } );

		// Audit Bug Classes #1 (OrphanedProducer), #2 (StarvedConsumer),
		// #3 (UnarbitratedWriteConflict), and #4 (SiUnitMismatch) on hub channels.
		for ( const HubChannelGroup& grp : hubGroups ) {
			if ( config_.flagOrphanedProducers && !grp.producers.empty() && grp.consumers.empty() ) {
				std::vector<std::string> involvedNodes;
				std::vector<uint32_t> involvedEdges;
				involvedNodes.reserve( grp.producers.size() + 1u );
				involvedEdges.reserve( grp.producers.size() );
				for ( const ProducerBinding& p : grp.producers ) {
					involvedNodes.push_back( p.fromNode );
					involvedEdges.push_back( p.edgeIdx );
				}
				involvedNodes.push_back( grp.hubNodeId );
				report.defects.push_back( WiringDefect{
					WiringDefectKind::OrphanedProducer,
					WiringSeverity::Warning,
					grp.channelName,
					std::move( involvedNodes ),
					std::move( involvedEdges ),
					{},
					0.0,
					grp.producers.front().siUnit,
					{},
					"Orphaned producer(s) publishing on channel '" + grp.channelName + "' via '" +
						grp.hubNodeId + "' with 0 active consumers",
					"Wire an active consumer to channel '" + grp.channelName +
						"' or disable unused publication.",
				} );
				addDefectToSummary( report.summary, WiringDefectKind::OrphanedProducer );
			}

			if ( config_.flagStarvedConsumers && grp.producers.empty() && !grp.consumers.empty() ) {
				std::vector<std::string> involvedNodes;
				std::vector<uint32_t> involvedEdges;
				involvedNodes.reserve( grp.consumers.size() + 1u );
				involvedEdges.reserve( grp.consumers.size() );
				involvedNodes.push_back( grp.hubNodeId );
				for ( const ConsumerBinding& c : grp.consumers ) {
					involvedNodes.push_back( c.toNode );
					involvedEdges.push_back( c.edgeIdx );
				}
				report.defects.push_back( WiringDefect{
					WiringDefectKind::StarvedConsumer,
					WiringSeverity::Error,
					grp.channelName,
					std::move( involvedNodes ),
					std::move( involvedEdges ),
					{},
					0.0,
					{},
					grp.consumers.front().expectedSiUnit,
					"Starved consumer(s) reading channel '" + grp.channelName + "' via '" + grp.hubNodeId +
						"' with 0 active producers",
					"Attach an active producer to channel '" + grp.channelName + "'.",
				} );
				addDefectToSummary( report.summary, WiringDefectKind::StarvedConsumer );
			}

			// Bug Class #3: Unarbitrated equal-priority write conflict on hub channel.
			if ( grp.producers.size() >= 2u && !grp.hubHasExplicitArbiter &&
				 !isChannelExplicitlyArbitrated( grp.channelName ) ) {
				std::vector<ProducerBinding> unarbitrated;
				for ( const ProducerBinding& p : grp.producers ) {
					if ( !p.hasExplicitArbiter ) {
						unarbitrated.push_back( p );
					}
				}
				std::sort( unarbitrated.begin(), unarbitrated.end(),
						   []( const ProducerBinding& a, const ProducerBinding& b ) {
							   if ( a.priority != b.priority ) {
								   return a.priority < b.priority;
							   }
							   return a.fromNode < b.fromNode;
						   } );
				size_t i = 0u;
				while ( i < unarbitrated.size() ) {
					size_t j = i + 1u;
					while ( j < unarbitrated.size() && unarbitrated[j].priority == unarbitrated[i].priority ) {
						++j;
					}
					if ( j - i >= 2u ) {
						std::vector<std::string> involvedNodes;
						std::vector<uint32_t> involvedEdges;
						std::ostringstream writersStr;
						for ( size_t k = i; k < j; ++k ) {
							if ( k > i ) {
								writersStr << ", ";
							}
							writersStr << unarbitrated[k].fromNode;
							involvedNodes.push_back( unarbitrated[k].fromNode );
							involvedEdges.push_back( unarbitrated[k].edgeIdx );
						}
						involvedNodes.push_back( grp.hubNodeId );
						report.defects.push_back( WiringDefect{
							WiringDefectKind::UnarbitratedWriteConflict,
							WiringSeverity::Error,
							grp.channelName,
							std::move( involvedNodes ),
							std::move( involvedEdges ),
							{},
							0.0,
							{},
							{},
							"Unarbitrated write conflict on channel '" + grp.channelName + "' (target '" +
								grp.hubNodeId + "'): " + std::to_string( j - i ) +
								" active producers [" + writersStr.str() + "] write at equal priority " +
								std::to_string( unarbitrated[i].priority ) + " without an explicit arbiter",
							"Assign distinct priorities or mark target/channel with an explicit arbiter/combiner.",
						} );
						addDefectToSummary( report.summary, WiringDefectKind::UnarbitratedWriteConflict );
					}
					i = j;
				}
			}

			// Bug Class #4: Producer vs consumer SI unit mismatch across hub channel.
			if ( config_.flagUnitMismatches && !grp.producers.empty() && !grp.consumers.empty() ) {
				for ( const ProducerBinding& p : grp.producers ) {
					if ( p.siUnit.empty() ) {
						continue;
					}
					for ( const ConsumerBinding& c : grp.consumers ) {
						if ( c.expectedSiUnit.empty() ) {
							continue;
						}
						if ( p.siUnit != c.expectedSiUnit ) {
							report.defects.push_back( WiringDefect{
								WiringDefectKind::SiUnitMismatch,
								WiringSeverity::Error,
								grp.channelName,
								{ p.fromNode, grp.hubNodeId, c.toNode },
								{ p.edgeIdx, c.edgeIdx },
								{},
								0.0,
								p.siUnit,
								c.expectedSiUnit,
								"SI unit mismatch on channel '" + grp.channelName + "': producer '" +
									p.fromNode + "' emits [" + p.siUnit + "] but consumer '" + c.toNode +
									"' expects [" + c.expectedSiUnit + "]",
								"Insert an explicit SI unit conversion adapter or align producer/consumer units.",
							} );
							addDefectToSummary( report.summary, WiringDefectKind::SiUnitMismatch );
						}
					}
				}
			}
		}

		// Audit Bug Class #3 (UnarbitratedWriteConflict) on direct non-hub targets.
		for ( const DirectTargetGroup& dgrp : directGroups ) {
			if ( dgrp.writers.size() < 2u || dgrp.targetHasExplicitArbiter ||
				 isChannelExplicitlyArbitrated( dgrp.channelName ) ) {
				continue;
			}
			std::vector<ProducerBinding> unarbitrated;
			for ( const ProducerBinding& w : dgrp.writers ) {
				if ( !w.hasExplicitArbiter ) {
					unarbitrated.push_back( w );
				}
			}
			std::sort( unarbitrated.begin(), unarbitrated.end(),
					   []( const ProducerBinding& a, const ProducerBinding& b ) {
						   if ( a.priority != b.priority ) {
							   return a.priority < b.priority;
						   }
						   return a.fromNode < b.fromNode;
					   } );
			size_t i = 0u;
			while ( i < unarbitrated.size() ) {
				size_t j = i + 1u;
				while ( j < unarbitrated.size() && unarbitrated[j].priority == unarbitrated[i].priority ) {
					++j;
				}
				if ( j - i >= 2u ) {
					std::vector<std::string> involvedNodes;
					std::vector<uint32_t> involvedEdges;
					std::ostringstream writersStr;
					for ( size_t k = i; k < j; ++k ) {
						if ( k > i ) {
							writersStr << ", ";
						}
						writersStr << unarbitrated[k].fromNode;
						involvedNodes.push_back( unarbitrated[k].fromNode );
						involvedEdges.push_back( unarbitrated[k].edgeIdx );
					}
					involvedNodes.push_back( dgrp.targetNodeId );
					report.defects.push_back( WiringDefect{
						WiringDefectKind::UnarbitratedWriteConflict,
						WiringSeverity::Error,
						dgrp.channelName,
						std::move( involvedNodes ),
						std::move( involvedEdges ),
						{},
						0.0,
						{},
						{},
						"Unarbitrated write conflict on direct channel '" + dgrp.channelName + "' into '" +
							dgrp.targetNodeId + "': " + std::to_string( j - i ) + " writers [" +
							writersStr.str() + "] at equal priority " +
							std::to_string( unarbitrated[i].priority ),
						"Assign distinct priorities or mark target node with hasExplicitArbiter = true.",
					} );
					addDefectToSummary( report.summary, WiringDefectKind::UnarbitratedWriteConflict );
				}
				i = j;
			}
		}

		// Bug Class #5: Iterative Tarjan SCC + Elementary Cycle Loop Gain Check.
		const size_t nActive = activeNodeOrigIndices.size();
		for ( size_t u = 0u; u < nActive; ++u ) {
			std::sort( activeAdj[u].begin(), activeAdj[u].end(),
					   []( const ActiveAdjEdge& a, const ActiveAdjEdge& b ) {
						   if ( a.toActiveIdx != b.toActiveIdx ) {
							   return a.toActiveIdx < b.toActiveIdx;
						   }
						   return a.edgeIdx < b.edgeIdx;
					   } );
		}

		std::vector<uint32_t> disc( nActive, kInvalidAuditorIndex );
		std::vector<uint32_t> low( nActive, 0u );
		std::vector<uint8_t> onStack( nActive, 0u );
		std::vector<uint32_t> tarjanStack;
		tarjanStack.reserve( nActive );
		uint32_t nextDisc = 0u;

		struct TarjanFrame {
			uint32_t u = 0u;
			size_t edgeCursor = 0u;
		};
		std::vector<TarjanFrame> callStack;
		callStack.reserve( nActive );
		std::vector<std::vector<uint32_t>> sccs;

		for ( uint32_t start = 0u; start < static_cast<uint32_t>( nActive ); ++start ) {
			if ( disc[start] != kInvalidAuditorIndex ) {
				continue;
			}
			disc[start] = nextDisc;
			low[start] = nextDisc;
			++nextDisc;
			tarjanStack.push_back( start );
			onStack[start] = 1u;
			callStack.push_back( TarjanFrame{ start, 0u } );

			while ( !callStack.empty() ) {
				const uint32_t u = callStack.back().u;
				const size_t cursor = callStack.back().edgeCursor;
				if ( cursor < activeAdj[u].size() ) {
					callStack.back().edgeCursor = cursor + 1u;
					const uint32_t v = activeAdj[u][cursor].toActiveIdx;
					if ( disc[v] == kInvalidAuditorIndex ) {
						disc[v] = nextDisc;
						low[v] = nextDisc;
						++nextDisc;
						tarjanStack.push_back( v );
						onStack[v] = 1u;
						callStack.push_back( TarjanFrame{ v, 0u } );
					} else if ( onStack[v] != 0u ) {
						low[u] = std::min( low[u], disc[v] );
					}
				} else {
					callStack.pop_back();
					if ( !callStack.empty() ) {
						const uint32_t parent = callStack.back().u;
						low[parent] = std::min( low[parent], low[u] );
					}
					if ( low[u] == disc[u] ) {
						std::vector<uint32_t> comp;
						while ( !tarjanStack.empty() ) {
							const uint32_t w = tarjanStack.back();
							tarjanStack.pop_back();
							onStack[w] = 0u;
							comp.push_back( w );
							if ( w == u ) {
								break;
							}
						}
						std::sort( comp.begin(), comp.end() );
						sccs.push_back( std::move( comp ) );
					}
				}
			}
		}

		std::sort( sccs.begin(), sccs.end(),
				   []( const std::vector<uint32_t>& a, const std::vector<uint32_t>& b ) {
					   return a.front() < b.front();
				   } );

		for ( const std::vector<uint32_t>& comp : sccs ) {
			bool isCyclic = ( comp.size() >= 2u );
			if ( !isCyclic && comp.size() == 1u ) {
				const uint32_t u = comp[0];
				for ( const ActiveAdjEdge& e : activeAdj[u] ) {
					if ( e.toActiveIdx == u ) {
						isCyclic = true;
						break;
					}
				}
			}
			if ( !isCyclic ) {
				continue;
			}

			++report.summary.cyclicSccCount;
			std::vector<std::string> sccNodeIds;
			sccNodeIds.reserve( comp.size() );
			for ( const uint32_t activeIdx : comp ) {
				sccNodeIds.push_back( nodes_[activeNodeOrigIndices[activeIdx]].nodeId );
			}
			report.cyclicSccs.push_back( sccNodeIds );

			const CycleResult cycle = findMaxGainElementaryCycleInScc( comp, activeAdj );
			if ( !cycle.found ) {
				continue;
			}

			const bool undamped =
				cycle.nonFinite ||
				( cycle.loopGain >= config_.maxAllowedCycleGain - detail::auditor::kCycleGainCompareEps );
			if ( undamped ) {
				if ( config_.flagUndampedCycles ) {
					std::vector<std::string> cyclePath;
					std::vector<std::string> uniqueNodes;
					cyclePath.reserve( cycle.activeVertices.size() + 1u );
					uniqueNodes.reserve( cycle.activeVertices.size() );
					std::ostringstream pathStr;
					for ( size_t i = 0u; i < cycle.activeVertices.size(); ++i ) {
						const std::string& nid = nodes_[activeNodeOrigIndices[cycle.activeVertices[i]]].nodeId;
						cyclePath.push_back( nid );
						uniqueNodes.push_back( nid );
						if ( i > 0u ) {
							pathStr << " -> ";
						}
						pathStr << nid;
					}
					if ( !cyclePath.empty() ) {
						cyclePath.push_back( cyclePath.front() );
						pathStr << " -> " << cyclePath.front();
					}

					report.defects.push_back( WiringDefect{
						WiringDefectKind::UndampedFeedbackCycle,
						WiringSeverity::Error,
						"feedback_cycle",
						std::move( uniqueNodes ),
						cycle.edgeIndices,
						std::move( cyclePath ),
						cycle.nonFinite ? std::numeric_limits<double>::infinity() : cycle.loopGain,
						{},
						{},
						"Undamped feedback cycle detected: " + pathStr.str() + " (loop gain = " +
							detail::auditor::formatDoubleCompact( cycle.loopGain ) + " >= max_allowed " +
							detail::auditor::formatDoubleCompact( config_.maxAllowedCycleGain ) + ")",
						"Insert damping below max_allowed_cycle_gain or break the algebraic feedback loop.",
					} );
					addDefectToSummary( report.summary, WiringDefectKind::UndampedFeedbackCycle );
				}
			} else {
				++report.summary.dampedCycleCount;
			}
		}

		// Bug Class #6: UnreadConfigKey audit via attached or passed ConfigProvenanceTracker.
		const ConfigProvenanceTracker* tracker =
			( overrideTracker != nullptr ) ? overrideTracker : attachedProvenanceTracker_;
		if ( config_.flagUnreadConfigKeys && tracker != nullptr && tracker->isEnabled() ) {
			const auto unreadKeys = tracker->findUnreadKeys();
			for ( const UnreadConfigKeyRecord& u : unreadKeys ) {
				report.defects.push_back( WiringDefect{
					WiringDefectKind::UnreadConfigKey,
					WiringSeverity::Warning,
					u.fullKeyPath,
					{ u.modulePath },
					{},
					{},
					0.0,
					{},
					{},
					"Unread config key '" + u.fullKeyPath + "' = " + u.winner.rawValue + " (winner: " +
						std::string( configProvenanceLayerName( u.winner.layer ) ) + " from '" +
						u.winner.sourceLabel + "' line " + std::to_string( u.winner.line ) +
						") has 0 registered runtime consumers",
					"Wire runtime consumer read via ConfigProvenanceTracker::markKeyConsumed() or prune dead key.",
				} );
				addDefectToSummary( report.summary, WiringDefectKind::UnreadConfigKey );
			}
		}

		std::sort( report.defects.begin(), report.defects.end(),
				   []( const WiringDefect& a, const WiringDefect& b ) {
					   if ( a.kind != b.kind ) {
						   return static_cast<uint8_t>( a.kind ) < static_cast<uint8_t>( b.kind );
					   }
					   if ( a.channelName != b.channelName ) {
						   return a.channelName < b.channelName;
					   }
					   return a.message < b.message;
				   } );

		report.summary.healthy = report.defects.empty() ? 1u : 0u;
		return report;
	}
};

// ============================================================================
// 5. Topology & Diagnostics Exporter (`WiringGraphExporter`)
//    - Mermaid flowchart LR (strictly quoted labels, 0 HTML tags, 0 semicolons)
//    - Graphviz DOT digraph
//    - Strict RFC 8259 JSON
// ============================================================================

class WiringGraphExporter {
	const LiveWiringAuditor* auditor_ = nullptr;
	std::optional<WiringAuditReport> cachedReport_{};

	struct NodeAnnotation {
		bool hasError = false;
		bool hasWarning = false;
		std::vector<WiringDefectKind> defectKinds{};
	};

	struct EdgeAnnotation {
		bool hasError = false;
		bool hasWarning = false;
		std::vector<WiringDefectKind> defectKinds{};
	};

	static void addUniqueKind( std::vector<WiringDefectKind>& list, WiringDefectKind kind ) {
		if ( std::find( list.begin(), list.end(), kind ) == list.end() ) {
			list.push_back( kind );
		}
	}

	static void buildAnnotations( const LiveWiringAuditor& auditor, const WiringAuditReport& report,
								  std::vector<NodeAnnotation>& outNodes,
								  std::vector<EdgeAnnotation>& outEdges ) {
		outNodes.assign( auditor.nodes().size(), NodeAnnotation{} );
		outEdges.assign( auditor.edges().size(), EdgeAnnotation{} );

		for ( const WiringDefect& d : report.defects ) {
			const bool isErr = ( d.severity == WiringSeverity::Error );
			const bool isWarn = ( d.severity == WiringSeverity::Warning );
			for ( const std::string& nid : d.nodeIds ) {
				const uint32_t idx = auditor.findNodeIndex( nid );
				if ( idx != kInvalidAuditorIndex ) {
					outNodes[idx].hasError = outNodes[idx].hasError || isErr;
					outNodes[idx].hasWarning = outNodes[idx].hasWarning || isWarn;
					addUniqueKind( outNodes[idx].defectKinds, d.kind );
				}
			}
			for ( const std::string& nid : d.cyclePath ) {
				const uint32_t idx = auditor.findNodeIndex( nid );
				if ( idx != kInvalidAuditorIndex ) {
					outNodes[idx].hasError = outNodes[idx].hasError || isErr;
					outNodes[idx].hasWarning = outNodes[idx].hasWarning || isWarn;
					addUniqueKind( outNodes[idx].defectKinds, d.kind );
				}
			}
			for ( const uint32_t eIdx : d.edgeIndices ) {
				if ( eIdx < outEdges.size() ) {
					outEdges[eIdx].hasError = outEdges[eIdx].hasError || isErr;
					outEdges[eIdx].hasWarning = outEdges[eIdx].hasWarning || isWarn;
					addUniqueKind( outEdges[eIdx].defectKinds, d.kind );
				}
			}
		}
	}

	[[nodiscard]] static std::string joinDefectKinds( const std::vector<WiringDefectKind>& kinds ) {
		std::string out;
		for ( size_t i = 0u; i < kinds.size(); ++i ) {
			if ( i > 0u ) {
				out.append( ", " );
			}
			out.append( wiringDefectKindName( kinds[i] ) );
		}
		return out;
	}

public:
	explicit WiringGraphExporter( const LiveWiringAuditor& auditor ) : auditor_( &auditor ) {}

	WiringGraphExporter( const LiveWiringAuditor& auditor, WiringAuditReport precomputedReport )
		: auditor_( &auditor ), cachedReport_( std::move( precomputedReport ) ) {}

	[[nodiscard]] std::string exportMermaidFlowchart() const {
		if ( auditor_ == nullptr ) {
			return "flowchart LR\n";
		}
		if ( cachedReport_.has_value() ) {
			return exportMermaidFlowchart( *auditor_, *cachedReport_ );
		}
		return exportMermaidFlowchart( *auditor_ );
	}

	[[nodiscard]] std::string exportGraphvizDot() const {
		if ( auditor_ == nullptr ) {
			return "digraph OrraWiringTopology {\n  rankdir=LR;\n}\n";
		}
		if ( cachedReport_.has_value() ) {
			return exportGraphvizDot( *auditor_, *cachedReport_ );
		}
		return exportGraphvizDot( *auditor_ );
	}

	[[nodiscard]] std::string exportJson() const {
		if ( auditor_ == nullptr ) {
			return "{\"schema_version\":1,\"auditor_enabled\":false,\"healthy\":true,\"nodes\":[],\"edges\":[],\"defects\":[]}";
		}
		if ( cachedReport_.has_value() ) {
			return exportJson( *auditor_, *cachedReport_ );
		}
		return exportJson( *auditor_ );
	}

	[[nodiscard]] static std::string exportMermaidFlowchart( const LiveWiringAuditor& auditor ) {
		const WiringAuditReport report = auditor.audit();
		return exportMermaidFlowchart( auditor, report );
	}

	[[nodiscard]] static std::string exportMermaidFlowchart( const LiveWiringAuditor& auditor,
															 const WiringAuditReport& report ) {
		std::vector<NodeAnnotation> nodeAnn;
		std::vector<EdgeAnnotation> edgeAnn;
		buildAnnotations( auditor, report, nodeAnn, edgeAnn );

		const auto& nodes = auditor.nodes();
		const auto& edges = auditor.edges();

		// Assign collision-free sanitized Mermaid IDs for every registered node.
		std::vector<std::string> mermaidIds( nodes.size() );
		std::vector<std::string> usedIds;
		usedIds.reserve( nodes.size() + 8u );

		auto allocateUniqueMermaidId = [&]( std::string_view raw, size_t fallbackIdx ) -> std::string {
			std::string base = detail::auditor::sanitizeMermaidNodeId( raw, fallbackIdx );
			std::string cand = base;
			uint32_t suffix = 1u;
			while ( std::find( usedIds.begin(), usedIds.end(), cand ) != usedIds.end() ) {
				cand = base + "_" + std::to_string( suffix++ );
			}
			usedIds.push_back( cand );
			return cand;
		};

		for ( size_t i = 0u; i < nodes.size(); ++i ) {
			mermaidIds[i] = allocateUniqueMermaidId( nodes[i].nodeId, i );
		}

		// Collect any unregistered endpoint IDs referenced by edges so output stays valid.
		std::vector<std::pair<std::string, std::string>> extraEndpoints;
		auto resolveMermaidId = [&]( std::string_view rawNodeId ) -> std::string {
			const uint32_t idx = auditor.findNodeIndex( rawNodeId );
			if ( idx != kInvalidAuditorIndex ) {
				return mermaidIds[idx];
			}
			for ( const auto& kv : extraEndpoints ) {
				if ( kv.first == rawNodeId ) {
					return kv.second;
				}
			}
			std::string allocated =
				allocateUniqueMermaidId( rawNodeId, nodes.size() + extraEndpoints.size() );
			extraEndpoints.emplace_back( std::string( rawNodeId ), allocated );
			return allocated;
		};

		std::ostringstream oss;
		oss << "flowchart LR\n";
		oss << "  classDef healthy fill:#e8f5e9,stroke:#2e7d32,color:#1b5e20\n";
		oss << "  classDef warning fill:#fff8e1,stroke:#f57f17,color:#e65100\n";
		oss << "  classDef defect fill:#ffebee,stroke:#c62828,color:#b71c1c\n";
		oss << "  classDef inactive fill:#eceff1,stroke:#607d8b,color:#37474f\n";

		for ( size_t i = 0u; i < nodes.size(); ++i ) {
			const WiringNodeDesc& n = nodes[i];
			const NodeAnnotation& ann = nodeAnn[i];
			std::string status = "healthy";
			if ( !n.active ) {
				status = "inactive";
			} else if ( ann.hasError ) {
				status = "DEFECT: " + joinDefectKinds( ann.defectKinds );
			} else if ( ann.hasWarning ) {
				status = "WARNING: " + joinDefectKinds( ann.defectKinds );
			}
			const std::string safeLabel = detail::auditor::sanitizeMermaidLabel(
				n.label + " (" + std::string( wiringNodeKindName( n.kind ) ) + ", " + status + ")" );
			oss << "  " << mermaidIds[i] << "[\"" << safeLabel << "\"]\n";
		}

		// Pre-resolve edges to ensure any unregistered nodes are declared before edges.
		std::vector<std::pair<std::string, std::string>> resolvedEdgeEnds;
		resolvedEdgeEnds.reserve( edges.size() );
		for ( const WiringEdgeDesc& e : edges ) {
			resolvedEdgeEnds.emplace_back( resolveMermaidId( e.fromNode ), resolveMermaidId( e.toNode ) );
		}
		for ( const auto& extra : extraEndpoints ) {
			const std::string safeLabel =
				detail::auditor::sanitizeMermaidLabel( extra.first + " (Unregistered, DEFECT)" );
			oss << "  " << extra.second << "[\"" << safeLabel << "\"]\n";
		}

		for ( size_t i = 0u; i < edges.size(); ++i ) {
			const WiringEdgeDesc& e = edges[i];
			const EdgeAnnotation& ann = edgeAnn[i];
			const bool defectiveEdge = ann.hasError || ann.hasWarning;
			const std::string arrow = ( !e.active || defectiveEdge ) ? "-.->" : "-->";

			std::string meta = e.channelName.empty() ? "signal" : e.channelName;
			meta.append( " (" );
			if ( !e.siUnit.empty() ) {
				meta.append( e.siUnit );
				if ( !e.expectedConsumerSiUnit.empty() && e.expectedConsumerSiUnit != e.siUnit ) {
					meta.append( " != " );
					meta.append( e.expectedConsumerSiUnit );
				}
				meta.append( ", " );
			}
			meta.append( "g=" );
			meta.append( detail::auditor::formatDoubleCompact( e.dampingGain ) );
			if ( !e.active ) {
				meta.append( ", inactive" );
			} else if ( ann.hasError ) {
				meta.append( ", DEFECT: " );
				meta.append( joinDefectKinds( ann.defectKinds ) );
			} else if ( ann.hasWarning ) {
				meta.append( ", WARNING: " );
				meta.append( joinDefectKinds( ann.defectKinds ) );
			} else {
				meta.append( ", healthy" );
			}
			meta.push_back( ')' );

			const std::string safeEdgeLabel = detail::auditor::sanitizeMermaidLabel( meta );
			oss << "  " << resolvedEdgeEnds[i].first << ' ' << arrow << "|\"" << safeEdgeLabel << "\"| "
				<< resolvedEdgeEnds[i].second << '\n';
		}

		for ( size_t i = 0u; i < nodes.size(); ++i ) {
			const char* cls = "healthy";
			if ( !nodes[i].active ) {
				cls = "inactive";
			} else if ( nodeAnn[i].hasError ) {
				cls = "defect";
			} else if ( nodeAnn[i].hasWarning ) {
				cls = "warning";
			}
			oss << "  class " << mermaidIds[i] << ' ' << cls << '\n';
		}
		for ( const auto& extra : extraEndpoints ) {
			oss << "  class " << extra.second << " defect\n";
		}

		return oss.str();
	}

	[[nodiscard]] static std::string exportGraphvizDot( const LiveWiringAuditor& auditor ) {
		const WiringAuditReport report = auditor.audit();
		return exportGraphvizDot( auditor, report );
	}

	[[nodiscard]] static std::string exportGraphvizDot( const LiveWiringAuditor& auditor,
														const WiringAuditReport& report ) {
		std::vector<NodeAnnotation> nodeAnn;
		std::vector<EdgeAnnotation> edgeAnn;
		buildAnnotations( auditor, report, nodeAnn, edgeAnn );

		const auto& nodes = auditor.nodes();
		const auto& edges = auditor.edges();

		std::ostringstream oss;
		oss << "digraph OrraWiringTopology {\n";
		oss << "  rankdir=LR;\n";
		oss << "  node [shape=box, style=\"rounded,filled\", fontname=\"Helvetica\"];\n";
		oss << "  edge [fontname=\"Helvetica\"];\n";

		for ( size_t i = 0u; i < nodes.size(); ++i ) {
			const WiringNodeDesc& n = nodes[i];
			const NodeAnnotation& ann = nodeAnn[i];
			const char* fill = "#e8f5e9";
			const char* stroke = "#2e7d32";
			std::string status = "healthy";
			if ( !n.active ) {
				fill = "#eceff1";
				stroke = "#607d8b";
				status = "inactive";
			} else if ( ann.hasError ) {
				fill = "#ffebee";
				stroke = "#c62828";
				status = "DEFECT: " + joinDefectKinds( ann.defectKinds );
			} else if ( ann.hasWarning ) {
				fill = "#fff8e1";
				stroke = "#f57f17";
				status = "WARNING: " + joinDefectKinds( ann.defectKinds );
			}
			const std::string lbl =
				n.label + "\n(" + std::string( wiringNodeKindName( n.kind ) ) + " | " + status + ")";
			oss << "  \"" << detail::auditor::escapeDotString( n.nodeId ) << "\" [label=\""
				<< detail::auditor::escapeDotString( lbl ) << "\", fillcolor=\"" << fill << "\", color=\""
				<< stroke << "\"];\n";
		}

		for ( size_t i = 0u; i < edges.size(); ++i ) {
			const WiringEdgeDesc& e = edges[i];
			const EdgeAnnotation& ann = edgeAnn[i];
			const char* color = "#2e7d32";
			const char* style = "solid";
			std::string status = "healthy";
			if ( !e.active ) {
				color = "#607d8b";
				style = "dotted";
				status = "inactive";
			} else if ( ann.hasError ) {
				color = "#c62828";
				style = "dashed";
				status = "DEFECT: " + joinDefectKinds( ann.defectKinds );
			} else if ( ann.hasWarning ) {
				color = "#f57f17";
				style = "dashed";
				status = "WARNING: " + joinDefectKinds( ann.defectKinds );
			}

			std::string edgeLabel = e.channelName.empty() ? "signal" : e.channelName;
			edgeLabel.append( " [" );
			if ( !e.siUnit.empty() ) {
				edgeLabel.append( e.siUnit );
				edgeLabel.append( ", " );
			}
			edgeLabel.append( "p=" + std::to_string( e.priority ) + ", g=" +
							  detail::auditor::formatDoubleCompact( e.dampingGain ) + ", " +
							  detail::auditor::formatDoubleCompact( e.payloadRateHz ) + "Hz, " + status + "]" );

			oss << "  \"" << detail::auditor::escapeDotString( e.fromNode ) << "\" -> \""
				<< detail::auditor::escapeDotString( e.toNode ) << "\" [label=\""
				<< detail::auditor::escapeDotString( edgeLabel ) << "\", color=\"" << color << "\", style=\""
				<< style << "\"];\n";
		}

		oss << "}\n";
		return oss.str();
	}

	[[nodiscard]] static std::string exportJson( const LiveWiringAuditor& auditor ) {
		const WiringAuditReport report = auditor.audit();
		return exportJson( auditor, report );
	}

	[[nodiscard]] static std::string exportJson( const LiveWiringAuditor& auditor,
												 const WiringAuditReport& report ) {
		std::vector<NodeAnnotation> nodeAnn;
		std::vector<EdgeAnnotation> edgeAnn;
		buildAnnotations( auditor, report, nodeAnn, edgeAnn );

		const auto& nodes = auditor.nodes();
		const auto& edges = auditor.edges();

		std::string out;
		out.reserve( 512u + nodes.size() * 128u + edges.size() * 160u + report.defects.size() * 256u );
		out.append( "{\"schema_version\":1,\"auditor_enabled\":" );
		out.append( report.summary.auditorEnabled != 0u ? "true" : "false" );
		out.append( ",\"healthy\":" );
		out.append( report.healthy() ? "true" : "false" );

		out.append( ",\"summary\":{\"node_count\":" );
		detail::auditor::appendUint64Json( out, report.summary.nodeCount );
		out.append( ",\"active_node_count\":" );
		detail::auditor::appendUint64Json( out, report.summary.activeNodeCount );
		out.append( ",\"edge_count\":" );
		detail::auditor::appendUint64Json( out, report.summary.edgeCount );
		out.append( ",\"active_edge_count\":" );
		detail::auditor::appendUint64Json( out, report.summary.activeEdgeCount );
		out.append( ",\"defect_count\":" );
		detail::auditor::appendUint64Json( out, report.summary.totalDefectCount );
		out.append( ",\"orphaned_producer_count\":" );
		detail::auditor::appendUint64Json( out, report.summary.orphanedProducerCount );
		out.append( ",\"starved_consumer_count\":" );
		detail::auditor::appendUint64Json( out, report.summary.starvedConsumerCount );
		out.append( ",\"unarbitrated_write_conflict_count\":" );
		detail::auditor::appendUint64Json( out, report.summary.unarbitratedWriteConflictCount );
		out.append( ",\"si_unit_mismatch_count\":" );
		detail::auditor::appendUint64Json( out, report.summary.siUnitMismatchCount );
		out.append( ",\"undamped_feedback_cycle_count\":" );
		detail::auditor::appendUint64Json( out, report.summary.undampedFeedbackCycleCount );
		out.append( ",\"unread_config_key_count\":" );
		detail::auditor::appendUint64Json( out, report.summary.unreadConfigKeyCount );
		out.append( ",\"damped_cycle_count\":" );
		detail::auditor::appendUint64Json( out, report.summary.dampedCycleCount );
		out.append( ",\"cyclic_scc_count\":" );
		detail::auditor::appendUint64Json( out, report.summary.cyclicSccCount );

		out.append( "},\"nodes\":[" );
		for ( size_t i = 0u; i < nodes.size(); ++i ) {
			if ( i > 0u ) {
				out.push_back( ',' );
			}
			const WiringNodeDesc& n = nodes[i];
			const NodeAnnotation& ann = nodeAnn[i];
			const bool nodeHealthy = !ann.hasError && !ann.hasWarning;
			out.append( "{\"id\":" );
			detail::auditor::appendJsonEscapedString( out, n.nodeId );
			out.append( ",\"label\":" );
			detail::auditor::appendJsonEscapedString( out, n.label );
			out.append( ",\"kind\":" );
			detail::auditor::appendJsonEscapedString( out, wiringNodeKindName( n.kind ) );
			out.append( ",\"active\":" );
			out.append( n.active ? "true" : "false" );
			out.append( ",\"has_explicit_arbiter\":" );
			out.append( n.hasExplicitArbiter ? "true" : "false" );
			out.append( ",\"healthy\":" );
			out.append( nodeHealthy ? "true" : "false" );
			out.append( ",\"defect_kinds\":[" );
			for ( size_t k = 0u; k < ann.defectKinds.size(); ++k ) {
				if ( k > 0u ) {
					out.push_back( ',' );
				}
				detail::auditor::appendJsonEscapedString( out, wiringDefectKindName( ann.defectKinds[k] ) );
			}
			out.append( "]}" );
		}

		out.append( "],\"edges\":[" );
		for ( size_t i = 0u; i < edges.size(); ++i ) {
			if ( i > 0u ) {
				out.push_back( ',' );
			}
			const WiringEdgeDesc& e = edges[i];
			const EdgeAnnotation& ann = edgeAnn[i];
			const bool edgeHealthy = !ann.hasError && !ann.hasWarning;
			out.append( "{\"from_node\":" );
			detail::auditor::appendJsonEscapedString( out, e.fromNode );
			out.append( ",\"to_node\":" );
			detail::auditor::appendJsonEscapedString( out, e.toNode );
			out.append( ",\"channel_name\":" );
			detail::auditor::appendJsonEscapedString( out, e.channelName );
			out.append( ",\"si_unit\":" );
			detail::auditor::appendJsonEscapedString( out, e.siUnit );
			out.append( ",\"expected_consumer_si_unit\":" );
			detail::auditor::appendJsonEscapedString( out, e.expectedConsumerSiUnit );
			out.append( ",\"priority\":" );
			detail::auditor::appendInt64Json( out, e.priority );
			out.append( ",\"damping_gain\":" );
			detail::auditor::appendDoubleJson( out, e.dampingGain, true );
			out.append( ",\"payload_rate_hz\":" );
			detail::auditor::appendDoubleJson( out, e.payloadRateHz, true );
			out.append( ",\"active\":" );
			out.append( e.active ? "true" : "false" );
			out.append( ",\"has_explicit_arbiter\":" );
			out.append( e.hasExplicitArbiter ? "true" : "false" );
			out.append( ",\"healthy\":" );
			out.append( edgeHealthy ? "true" : "false" );
			out.append( ",\"defect_kinds\":[" );
			for ( size_t k = 0u; k < ann.defectKinds.size(); ++k ) {
				if ( k > 0u ) {
					out.push_back( ',' );
				}
				detail::auditor::appendJsonEscapedString( out, wiringDefectKindName( ann.defectKinds[k] ) );
			}
			out.append( "]}" );
		}

		out.append( "],\"defects\":[" );
		for ( size_t i = 0u; i < report.defects.size(); ++i ) {
			if ( i > 0u ) {
				out.push_back( ',' );
			}
			const WiringDefect& d = report.defects[i];
			out.append( "{\"kind\":" );
			detail::auditor::appendJsonEscapedString( out, wiringDefectKindName( d.kind ) );
			out.append( ",\"severity\":" );
			detail::auditor::appendJsonEscapedString( out, wiringSeverityName( d.severity ) );
			out.append( ",\"channel_name\":" );
			detail::auditor::appendJsonEscapedString( out, d.channelName );
			out.append( ",\"node_ids\":[" );
			for ( size_t n = 0u; n < d.nodeIds.size(); ++n ) {
				if ( n > 0u ) {
					out.push_back( ',' );
				}
				detail::auditor::appendJsonEscapedString( out, d.nodeIds[n] );
			}
			out.append( "],\"edge_indices\":[" );
			for ( size_t eIdx = 0u; eIdx < d.edgeIndices.size(); ++eIdx ) {
				if ( eIdx > 0u ) {
					out.push_back( ',' );
				}
				detail::auditor::appendUint64Json( out, d.edgeIndices[eIdx] );
			}
			out.append( "],\"cycle_path\":[" );
			for ( size_t c = 0u; c < d.cyclePath.size(); ++c ) {
				if ( c > 0u ) {
					out.push_back( ',' );
				}
				detail::auditor::appendJsonEscapedString( out, d.cyclePath[c] );
			}
			out.append( "],\"measured_loop_gain\":" );
			detail::auditor::appendDoubleJson( out, d.measuredLoopGain, true );
			out.append( ",\"producer_unit\":" );
			detail::auditor::appendJsonEscapedString( out, d.producerUnit );
			out.append( ",\"consumer_unit\":" );
			detail::auditor::appendJsonEscapedString( out, d.consumerUnit );
			out.append( ",\"message\":" );
			detail::auditor::appendJsonEscapedString( out, d.message );
			out.append( ",\"remediation\":" );
			detail::auditor::appendJsonEscapedString( out, d.remediation );
			out.push_back( '}' );
		}
		out.append( "]}" );
		return out;
	}
};

} // namespace engine::core::diagnostics

#endif // ORRA_ENGINE_CORE_DIAGNOSTICS_CONFIG_PROVENANCE_AND_WIRING_AUDITOR_HPP_INCLUDED
