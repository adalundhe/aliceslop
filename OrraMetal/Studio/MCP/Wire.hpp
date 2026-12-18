#pragma once

#include "Json.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cstdint>
#include <functional>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace orra::mcp {

// ============================================================================
// Base64 Encoding (RFC 4648)
// ============================================================================
inline std::string base64Encode( const uint8_t* data, size_t len ) {
	static constexpr char kAlphabet[] =
		"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
	std::string out;
	out.reserve( ( ( len + 2u ) / 3u ) * 4u );
	size_t i = 0;
	while ( i + 3u <= len ) {
		uint32_t v = ( static_cast<uint32_t>( data[i] ) << 16u ) |
					 ( static_cast<uint32_t>( data[i + 1u] ) << 8u ) |
					 static_cast<uint32_t>( data[i + 2u] );
		out.push_back( kAlphabet[( v >> 18u ) & 0x3Fu] );
		out.push_back( kAlphabet[( v >> 12u ) & 0x3Fu] );
		out.push_back( kAlphabet[( v >> 6u ) & 0x3Fu] );
		out.push_back( kAlphabet[v & 0x3Fu] );
		i += 3u;
	}
	if ( i + 1u == len ) {
		uint32_t v = static_cast<uint32_t>( data[i] ) << 16u;
		out.push_back( kAlphabet[( v >> 18u ) & 0x3Fu] );
		out.push_back( kAlphabet[( v >> 12u ) & 0x3Fu] );
		out.push_back( '=' );
		out.push_back( '=' );
	} else if ( i + 2u == len ) {
		uint32_t v = ( static_cast<uint32_t>( data[i] ) << 16u ) |
					 ( static_cast<uint32_t>( data[i + 1u] ) << 8u );
		out.push_back( kAlphabet[( v >> 18u ) & 0x3Fu] );
		out.push_back( kAlphabet[( v >> 12u ) & 0x3Fu] );
		out.push_back( kAlphabet[( v >> 6u ) & 0x3Fu] );
		out.push_back( '=' );
	}
	return out;
}

inline std::string base64Encode( const std::vector<uint8_t>& bytes ) {
	return base64Encode( bytes.data(), bytes.size() );
}

// ============================================================================
// Image Preview Payload (filled by ImageIO in Workspace.hpp)
// ============================================================================
struct ImagePreview {
	std::vector<uint8_t> data;
	std::string mimeType = "image/jpeg";
	int width = 0;
	int height = 0;
	int sourceWidth = 0;
	int sourceHeight = 0;
};

// ============================================================================
// Wire Protocol Constants & Dynamic Instructions
// ============================================================================
struct Wire {
	static constexpr const char* kModern = "2026-07-28";
	static constexpr std::array<const char*, 4> kLegacy = {
		"2025-11-25",
		"2025-06-18",
		"2025-03-26",
		"2024-11-05",
	};

	static constexpr const char* kServerName = "orra";
	static constexpr const char* kServerTitle = "Orra";
	static constexpr const char* kServerVersion = "0.2.0";

	static constexpr const char* kProtocolVersionKey = "io.modelcontextprotocol/protocolVersion";
	static constexpr const char* kClientCapabilitiesKey = "io.modelcontextprotocol/clientCapabilities";
	static constexpr const char* kClientInfoKey = "io.modelcontextprotocol/clientInfo";
	static constexpr const char* kServerInfoKey = "io.modelcontextprotocol/serverInfo";
	static constexpr const char* kSubscriptionKey = "io.modelcontextprotocol/subscriptionId";
	static constexpr const char* kSkillsExtension = "io.modelcontextprotocol/skills";
	static constexpr const char* kTasksExtension = "io.modelcontextprotocol/tasks";

	[[nodiscard]] static bool isLegacyVersion( std::string_view v ) noexcept {
		for ( const char* ver : kLegacy ) {
			if ( v == ver ) return true;
		}
		return false;
	}

	[[nodiscard]] static Json serverInfo() {
		return Json::pairs( {
			{ "name", Json::string( kServerName ) },
			{ "title", Json::string( kServerTitle ) },
			{ "version", Json::string( kServerVersion ) },
		} );
	}

	// Dynamically constructed from live discovered skills and registered tools so instructions never drift stale.
	[[nodiscard]] static std::string buildInstructions(
		const std::vector<std::string>& skillNames,
		const std::vector<std::string>& toolNames ) {
		std::string out =
			"Orra is the pure C++20 tooling server for the OrraMetal engine and the Saint Orra game in this repository. "
			"It builds, lints, tests, and launches the game, drives the running game over its remote protocol, "
			"returns frames as images, and provides engine DX diagnostics, presets, recipes, shader inspection, and workflows.\n\n"
			"status reports the game, machine job lock, recent jobs, and next step. search and execute are code mode "
			"(sandboxed JavaScriptCore async arrow functions): search queries `spec` (methods, topics, tools, skills, "
			"studios, engineIndex, features, modules, parts, presets, project, resources, graphs, configs, guides, launch) "
			"plus `docs.find`/`docs.read`; execute drives the running game via `orra.<owner>.<verb>({...})`. "
			"capture returns the live frame as an image. build, test, launch, stop, job, and suite serialize heavy work "
			"through Tools/orra lock. settings, graph, bench, and stage inspect and author configs, node graphs, "
			"opt-in labs, and performed stages.\n\n"
			"Engine tools such as camera_set or sim_step are generated dynamically from the running game's catalog while "
			"it runs; prompts/* offers guided workflows and orra:// resources expose live engine indexes, configs, presets, "
			"guides, wiring diagrams, stages, repros, and job logs.\n\n";

		if ( !toolNames.empty() ) {
			out += "Static tools (" + std::to_string( toolNames.size() ) + "): ";
			for ( size_t i = 0; i < toolNames.size(); ++i ) {
				if ( i > 0 ) out += ", ";
				out += toolNames[i];
			}
			out += ".\n\n";
		}

		if ( !skillNames.empty() ) {
			out += "Skills served at skill://<name>/SKILL.md: ";
			for ( size_t i = 0; i < skillNames.size(); ++i ) {
				if ( i > 0 ) out += ", ";
				out += skillNames[i];
			}
			out += ".";
		}

		if ( out.size() > 4000 ) {
			out.resize( 3997 );
			out += "...";
		}
		return out;
	}
};

// ============================================================================
// MCP Logging Levels (RFC 5424)
// ============================================================================
enum class LogLevel : int {
	Debug = 0,
	Info = 1,
	Notice = 2,
	Warning = 3,
	Error = 4,
	Critical = 5,
	Alert = 6,
	Emergency = 7,
};

inline std::optional<LogLevel> parseLogLevel( std::string_view s ) noexcept {
	if ( s == "debug" ) return LogLevel::Debug;
	if ( s == "info" ) return LogLevel::Info;
	if ( s == "notice" ) return LogLevel::Notice;
	if ( s == "warning" ) return LogLevel::Warning;
	if ( s == "error" ) return LogLevel::Error;
	if ( s == "critical" ) return LogLevel::Critical;
	if ( s == "alert" ) return LogLevel::Alert;
	if ( s == "emergency" ) return LogLevel::Emergency;
	return std::nullopt;
}

inline const char* logLevelName( LogLevel level ) noexcept {
	switch ( level ) {
		case LogLevel::Debug: return "debug";
		case LogLevel::Info: return "info";
		case LogLevel::Notice: return "notice";
		case LogLevel::Warning: return "warning";
		case LogLevel::Error: return "error";
		case LogLevel::Critical: return "critical";
		case LogLevel::Alert: return "alert";
		case LogLevel::Emergency: return "emergency";
	}
	return "info";
}

// ============================================================================
// JSON-RPC Protocol Failure
// ============================================================================
struct Failure : std::runtime_error {
	int code = kInternalError;
	Json data = Json::null();

	static constexpr int kParseError = -32700;
	static constexpr int kInvalidRequest = -32600;
	static constexpr int kMethodNotFound = -32601;
	static constexpr int kInvalidParams = -32602;
	static constexpr int kInternalError = -32603;
	static constexpr int kUnsupportedVersion = -32022;

	Failure( int c, const std::string& msg, Json d = Json::null() )
		: std::runtime_error( msg )
		, code( c )
		, data( std::move( d ) ) {}

	[[nodiscard]] static Failure methodNotFound( const std::string& method ) {
		return Failure( kMethodNotFound, "Method not found: " + method );
	}

	[[nodiscard]] static Failure invalidParams( const std::string& msg, Json d = Json::null() ) {
		return Failure( kInvalidParams, msg, std::move( d ) );
	}

	[[nodiscard]] Json toJson() const {
		JsonObject out;
		out.set( "code", Json::integer( code ) );
		out.set( "message", Json::string( what() ) );
		if ( !data.isNull() ) out.set( "data", data );
		return Json::object( std::move( out ) );
	}
};

// ============================================================================
// Remote Engine / Subprocess Error
// ============================================================================
struct RemoteError : std::runtime_error {
	int code = kConnectionLost;
	Json data = Json::null();

	static constexpr int kMethodNotFound = -32601;
	static constexpr int kInvalidParams = -32602;
	static constexpr int kUnavailable = -32001;
	static constexpr int kBusy = -32002;
	static constexpr int kRefused = -32003;
	static constexpr int kCancelled = -32004;

	static constexpr int kNotRunning = -1;
	static constexpr int kTimedOut = -2;
	static constexpr int kConnectionLost = -3;

	RemoteError( int c, const std::string& msg, Json d = Json::null() )
		: std::runtime_error( msg )
		, code( c )
		, data( std::move( d ) ) {}
};

// ============================================================================
// JSON Schema Builders for Tool Definitions
// ============================================================================
struct Schema {
	[[nodiscard]] static Json string( std::string description ) {
		return Json::pairs( { { "type", "string" }, { "description", std::move( description ) } } );
	}

	[[nodiscard]] static Json boolean( std::string description ) {
		return Json::pairs( { { "type", "boolean" }, { "description", std::move( description ) } } );
	}

	[[nodiscard]] static Json integer( int64_t least, int64_t most, std::string description ) {
		return Json::pairs( {
			{ "type", "integer" },
			{ "minimum", Json::integer( least ) },
			{ "maximum", Json::integer( most ) },
			{ "description", std::move( description ) },
		} );
	}

	[[nodiscard]] static Json number( std::string description ) {
		return Json::pairs( { { "type", "number" }, { "description", std::move( description ) } } );
	}

	[[nodiscard]] static Json choice( const std::vector<std::string>& values, std::string description ) {
		return Json::pairs( {
			{ "type", "string" },
			{ "enum", Json::stringArray( values ) },
			{ "description", std::move( description ) },
		} );
	}

	[[nodiscard]] static Json stringArray( std::string description, int64_t maxItems = -1 ) {
		JsonObject out;
		out.set( "type", "array" );
		out.set( "items", Json::pairs( { { "type", "string" } } ) );
		if ( maxItems > 0 ) out.set( "maxItems", Json::integer( maxItems ) );
		out.set( "description", std::move( description ) );
		return Json::object( std::move( out ) );
	}

	[[nodiscard]] static Json object(
		std::initializer_list<std::pair<std::string, Json>> properties,
		std::vector<std::string> required = {} ) {
		JsonObject out;
		out.set( "type", "object" );
		out.set( "properties", Json::pairs( properties ) );
		if ( !required.empty() ) out.set( "required", Json::stringArray( required ) );
		out.set( "additionalProperties", false );
		return Json::object( std::move( out ) );
	}

	[[nodiscard]] static Json defineTool(
		std::string name,
		std::string title,
		std::string description,
		Json inputSchema,
		bool readOnly = false,
		bool destructive = false,
		bool alwaysLoad = false ) {
		JsonObject out;
		out.set( "name", std::move( name ) );
		out.set( "title", title );
		out.set( "description", std::move( description ) );
		out.set( "inputSchema", std::move( inputSchema ) );
		out.set( "annotations", Json::pairs( {
			{ "title", std::move( title ) },
			{ "readOnlyHint", readOnly },
			{ "destructiveHint", destructive },
			{ "openWorldHint", false },
		} ) );
		if ( alwaysLoad ) {
			out.set( "_meta", Json::pairs( { { "anthropic/alwaysLoad", true } } ) );
		}
		return Json::object( std::move( out ) );
	}
};

// ============================================================================
// Tool Call Result (content + MCP structuredContent)
// ============================================================================
struct ToolResult {
	std::vector<Json> content;
	std::optional<Json> structuredContent;
	bool isError = false;

	[[nodiscard]] static ToolResult text( std::string s ) {
		ToolResult r;
		r.addText( std::move( s ) );
		return r;
	}

	[[nodiscard]] static ToolResult value( const Json& v ) {
		ToolResult r;
		r.addText( v.pretty() );
		if ( v.isObject() ) {
			r.structuredContent = v;
		}
		return r;
	}

	[[nodiscard]] static ToolResult error( std::string s ) {
		ToolResult r;
		r.addText( std::move( s ) );
		r.isError = true;
		return r;
	}

	void addText( std::string s ) {
		content.push_back( Json::pairs( { { "type", "text" }, { "text", std::move( s ) } } ) );
	}

	void addImage( const ImagePreview& img ) {
		content.push_back( Json::pairs( {
			{ "type", "image" },
			{ "data", base64Encode( img.data ) },
			{ "mimeType", img.mimeType },
		} ) );
	}

	[[nodiscard]] JsonObject toJson() const {
		JsonObject out;
		out.set( "content", Json::array( content ) );
		if ( structuredContent.has_value() && structuredContent->isObject() ) {
			out.set( "structuredContent", *structuredContent );
		}
		out.set( "isError", isError );
		return out;
	}
};

// ============================================================================
// Thread-Safe Cancellation Flag
// ============================================================================
class CancelFlag {
	std::atomic<bool> cancelled_{ false };

public:
	void set() noexcept { cancelled_.store( true, std::memory_order_release ); }
	[[nodiscard]] bool isSet() const noexcept { return cancelled_.load( std::memory_order_acquire ); }
};

} // namespace orra::mcp
