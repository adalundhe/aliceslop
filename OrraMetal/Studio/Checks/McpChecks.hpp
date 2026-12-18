#pragma once

// The MCP server, worked the way a client works it: over stdio in both protocol eras, through its tools, skills,
// prompts, resources, completions and error paths, and through the bench and the stage host where they are built.
// Port of mcp-check.py (Saved/OrraMetal/Studio/research/python-originals). Each `ok` line the original prints is a
// case here, named by the words before its first colon and noting the rest of the sentence with the numbers this run
// measured, printed as Python prints them. Every assertion the original makes is made here with the same numbers.
//
// The live phase, the original's --with-game, drives the game and stops it. It runs only when asked for with
// STUDIO_CHECKS_WITH_GAME=1, and only beside a game that is already running: this check never starts the game. A test
// cannot run while the game holds the shared job lock, so the test as a task comes last, after the game has stopped.
// STUDIO_CHECKS_SAVE=DIR keeps the live phase's samples and pictures there, as --save did.

#include "Checks/Check.hpp"

#include <CommonCrypto/CommonDigest.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <limits>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <thread>
#include <unistd.h>

namespace orra::studio::checks::mcp {

using Clock = std::chrono::steady_clock;
using Context = InlineCheckContext;

inline constexpr std::string_view kModern = "2026-07-28";
inline constexpr std::string_view kSubscription = "io.modelcontextprotocol/subscriptionId";
inline constexpr std::string_view kServerInfo = "io.modelcontextprotocol/serverInfo";
inline constexpr std::string_view kTasksExtension = "io.modelcontextprotocol/tasks";
inline constexpr std::string_view kSkillsExtension = "io.modelcontextprotocol/skills";
inline constexpr std::string_view kTasks = R"({"extensions":{"io.modelcontextprotocol/tasks":{}}})";
inline constexpr uint32_t kWait = 30000u; // how long the original waits for any answer
inline constexpr uint32_t kDepth = 512u;
inline constexpr uint32_t kLongestLine = 64u << 20;

// The server's own tools, in the order tools/list gives them, before any the game adds.
[[nodiscard]] inline const std::vector<std::string>& staticTools() {
	static const std::vector<std::string> names = {
		"status", "search", "execute", "capture", "build", "test", "launch", "stop", "job", "settings", "graph", "bench", "stage",
		"shaders", "lint", "doctor", "presets", "recipe", "config_explain", "wiring", "assets", "repro", "scaffold", "dag", "suite",
		"import_asset", "compile_material_graph", "compile_script", "inspect_font" };
	return names;
}

// A failure after which the rest of a case means nothing, as an assert ended the original.
struct Stop : std::runtime_error {
	using std::runtime_error::runtime_error;
};

[[nodiscard]] inline double seconds( Clock::time_point since ) {
	return std::chrono::duration<double>( Clock::now() - since ).count();
}

[[nodiscard]] inline bool has( std::string_view text, std::string_view part ) { return text.find( part ) != std::string_view::npos; }
[[nodiscard]] inline bool startsWith( std::string_view text, std::string_view head ) { return text.substr( 0, head.size() ) == head; }
[[nodiscard]] inline bool endsWith( std::string_view text, std::string_view tail ) {
	return text.size() >= tail.size() && text.substr( text.size() - tail.size() ) == tail;
}

// What Python's len gives for a str: characters, not bytes.
[[nodiscard]] inline size_t chars( std::string_view text ) {
	size_t count = 0;
	for ( const char c : text )
		count += ( static_cast<unsigned char>( c ) & 0xC0u ) != 0x80u;
	return count;
}

[[nodiscard]] inline std::string excerpt( std::string_view text, size_t most = 400 ) {
	return text.size() <= most ? std::string( text ) : std::string( text.substr( 0, most ) ) + "...";
}

[[nodiscard]] inline std::string env( const char* name ) {
	const char* value = std::getenv( name );
	return value ? value : "";
}

// ---- JSON as the original reads it ----

// JSON written as text, the way the original writes its dicts.
[[nodiscard]] inline Json json( std::string_view text ) {
	auto parsed = Json::parse( text, kDepth );
	if ( !parsed )
		throw Stop( "this check's own JSON does not parse: " + std::string( text ) );
	return std::move( parsed ).value();
}

[[nodiscard]] inline bool isTrue( const Json& value ) { return value.isBool() && value.boolean(); }
[[nodiscard]] inline bool isFalse( const Json& value ) { return value.isBool() && !value.boolean(); }

// Python's truth: nothing, false, zero and empty are false.
[[nodiscard]] inline bool truthy( const Json& value ) {
	switch ( value.kind() ) {
		case Json::Kind::Null:
			return false;
		case Json::Kind::Bool:
			return value.boolean();
		case Json::Kind::Int:
		case Json::Kind::Number:
			return value.number() != 0.;
		case Json::Kind::String:
			return !value.string().empty();
		case Json::Kind::Array:
		case Json::Kind::Object:
			return value.size() > 0;
	}
	return false;
}

// Python's ==: objects whatever their order, and numbers by value, a bool among them.
[[nodiscard]] inline bool same( const Json& a, const Json& b ) {
	const auto numeric = []( const Json& v ) { return v.isNumber() || v.isBool(); };
	if ( numeric( a ) && numeric( b ) ) {
		if ( a.isInt() && b.isInt() )
			return a.integer() == b.integer();
		const auto value = []( const Json& v ) { return v.isBool() ? ( v.boolean() ? 1. : 0. ) : v.number(); };
		return value( a ) == value( b );
	}
	if ( a.kind() != b.kind() )
		return false;
	if ( a.isString() )
		return a.string() == b.string();
	if ( a.isArray() ) {
		if ( a.size() != b.size() )
			return false;
		for ( size_t i = 0; i < a.size(); ++i ) {
			if ( !same( a.items()[i], b.items()[i] ) )
				return false;
		}
		return true;
	}
	if ( a.isObject() ) {
		if ( a.size() != b.size() )
			return false;
		for ( const auto& member : a.members() ) {
			const Json* other = b.find( member.first );
			if ( !other || !same( member.second, *other ) )
				return false;
		}
	}
	return true;
}

// Python's in: a key of an object, a string among a list, or a part of a string.
[[nodiscard]] inline bool contains( const Json& container, std::string_view key ) {
	if ( container.isObject() )
		return container.has( key );
	if ( container.isString() )
		return has( container.string(), key );
	for ( const Json& each : container.items() ) {
		if ( each.isString() && each.string() == key )
			return true;
	}
	return false;
}

[[nodiscard]] inline const Json& item( const Json& items, size_t index ) {
	static const Json none;
	return index < items.items().size() ? items.items()[index] : none;
}

// The first item whose key is the value given, as next(...) finds it.
[[nodiscard]] inline const Json* first( const Json& items, std::string_view key, std::string_view value ) {
	for ( const Json& each : items.items() ) {
		if ( each.at( key ).isString() && each.at( key ).string() == value )
			return &each;
	}
	return nullptr;
}

// The last one, as a dict built from the list keeps it.
[[nodiscard]] inline const Json& last( const Json& items, std::string_view key, std::string_view value ) {
	static const Json none;
	const Json* found = &none;
	for ( const Json& each : items.items() ) {
		if ( each.at( key ).isString() && each.at( key ).string() == value )
			found = &each;
	}
	return *found;
}

[[nodiscard]] inline std::vector<std::string> stringsOf( const Json& items, std::string_view key = {} ) {
	std::vector<std::string> out;
	for ( const Json& each : items.items() )
		out.emplace_back( key.empty() ? each.string() : each.at( key ).string() );
	return out;
}

[[nodiscard]] inline std::vector<std::string> keysOf( const Json& object ) {
	std::vector<std::string> out;
	for ( const auto& member : object.members() )
		out.push_back( member.first );
	return out;
}

[[nodiscard]] inline bool among( const std::vector<std::string>& names, std::string_view name ) {
	return std::find( names.begin(), names.end(), name ) != names.end();
}

[[nodiscard]] inline bool beginsWith( const std::vector<std::string>& names, const std::vector<std::string>& head ) {
	return names.size() >= head.size() && std::equal( head.begin(), head.end(), names.begin() );
}

// ---- printed as Python prints it ----

// repr of a float: the shortest digits that read back, written out between 1e-4 and 1e16.
[[nodiscard]] inline std::string pyFloat( double value ) {
	if ( std::isnan( value ) )
		return "nan";
	if ( std::isinf( value ) )
		return value < 0 ? "-inf" : "inf";
	char buffer[64];
	const auto [end, code] = std::to_chars( buffer, buffer + sizeof buffer, value, std::chars_format::scientific );
	if ( code != std::errc() )
		return std::to_string( value );
	std::string_view text( buffer, static_cast<size_t>( end - buffer ) );
	const bool negative = text.front() == '-';
	if ( negative )
		text.remove_prefix( 1 );
	const size_t e = text.find( 'e' );
	std::string digits;
	for ( const char c : text.substr( 0, e ) ) {
		if ( c != '.' )
			digits.push_back( c );
	}
	std::string_view power = text.substr( e + 1 );
	const bool below = power.front() == '-';
	power.remove_prefix( 1 );
	int magnitude = 0;
	(void)std::from_chars( power.data(), power.data() + power.size(), magnitude );
	const int exponent = below ? -magnitude : magnitude;
	std::string out;
	if ( exponent >= 16 || exponent < -4 ) {
		out = digits.substr( 0, 1 );
		if ( digits.size() > 1 )
			out += "." + digits.substr( 1 );
		char tail[16];
		std::snprintf( tail, sizeof tail, "e%c%02d", exponent < 0 ? '-' : '+', std::abs( exponent ) );
		out += tail;
	} else if ( exponent >= 0 ) {
		const size_t whole = static_cast<size_t>( exponent ) + 1;
		out = digits.size() <= whole ? digits + std::string( whole - digits.size(), '0' ) + ".0"
									 : digits.substr( 0, whole ) + "." + digits.substr( whole );
	} else {
		out = "0." + std::string( static_cast<size_t>( -exponent - 1 ), '0' ) + digits;
	}
	return negative ? "-" + out : out;
}

// repr of a str.
[[nodiscard]] inline std::string pyQuote( std::string_view text ) {
	const char quote = has( text, "'" ) && !has( text, "\"" ) ? '"' : '\'';
	std::string out( 1, quote );
	for ( const char c : text ) {
		const unsigned char byte = static_cast<unsigned char>( c );
		if ( c == quote || c == '\\' ) {
			out.push_back( '\\' );
			out.push_back( c );
		} else if ( c == '\n' ) {
			out += "\\n";
		} else if ( c == '\r' ) {
			out += "\\r";
		} else if ( c == '\t' ) {
			out += "\\t";
		} else if ( byte < 0x20u || byte == 0x7Fu ) {
			char escaped[8];
			std::snprintf( escaped, sizeof escaped, "\\x%02x", byte );
			out += escaped;
		} else {
			out.push_back( c );
		}
	}
	out.push_back( quote );
	return out;
}

// repr of what json.loads makes of a value.
[[nodiscard]] inline std::string repr( const Json& value ) {
	switch ( value.kind() ) {
		case Json::Kind::Null:
			return "None";
		case Json::Kind::Bool:
			return value.boolean() ? "True" : "False";
		case Json::Kind::Int:
			return std::to_string( value.integer() );
		case Json::Kind::Number:
			return pyFloat( value.number() );
		case Json::Kind::String:
			return pyQuote( value.string() );
		case Json::Kind::Array: {
			std::string out = "[";
			for ( size_t i = 0; i < value.size(); ++i )
				out += ( i ? ", " : "" ) + repr( value.items()[i] );
			return out + "]";
		}
		case Json::Kind::Object: {
			std::string out = "{";
			bool later = false;
			for ( const auto& member : value.members() ) {
				out += ( later ? ", " : "" ) + pyQuote( member.first ) + ": " + repr( member.second );
				later = true;
			}
			return out + "}";
		}
	}
	return "None";
}

[[nodiscard]] inline std::string repr( const std::vector<std::string>& names ) {
	std::string out = "[";
	for ( size_t i = 0; i < names.size(); ++i )
		out += ( i ? ", " : "" ) + pyQuote( names[i] );
	return out + "]";
}

// str: a string as it is, anything else as repr gives it.
[[nodiscard]] inline std::string str( const Json& value ) {
	return value.isString() ? std::string( value.string() ) : repr( value );
}

[[nodiscard]] inline std::string wholeNumber( double value ) {
	char buffer[64];
	std::snprintf( buffer, sizeof buffer, "%.0f", value );
	return buffer;
}

[[nodiscard]] inline std::string twoFigures( double value ) {
	char buffer[64];
	std::snprintf( buffer, sizeof buffer, "%.2g", value );
	return buffer;
}

// json.dumps of a str, with ensure_ascii off.
[[nodiscard]] inline std::string jsonQuote( std::string_view text ) {
	std::string out = "\"";
	for ( const char c : text ) {
		const unsigned char byte = static_cast<unsigned char>( c );
		if ( c == '"' || c == '\\' ) {
			out.push_back( '\\' );
			out.push_back( c );
		} else if ( c == '\n' ) {
			out += "\\n";
		} else if ( c == '\r' ) {
			out += "\\r";
		} else if ( c == '\t' ) {
			out += "\\t";
		} else if ( c == '\b' ) {
			out += "\\b";
		} else if ( c == '\f' ) {
			out += "\\f";
		} else if ( byte < 0x20u ) {
			char escaped[8];
			std::snprintf( escaped, sizeof escaped, "\\u%04x", byte );
			out += escaped;
		} else {
			out.push_back( c );
		}
	}
	return out + "\"";
}

// json.dumps with indent=2, for the samples the live phase keeps. Text beyond ASCII is kept as it is.
inline void prettyInto( const Json& value, std::string& out, size_t depth ) {
	const std::string inner( ( depth + 1 ) * 2, ' ' ), outer( depth * 2, ' ' );
	if ( value.isArray() || value.isObject() ) {
		if ( value.size() == 0 ) {
			out += value.isArray() ? "[]" : "{}";
			return;
		}
		out += value.isArray() ? "[\n" : "{\n";
		for ( size_t i = 0; i < value.size(); ++i ) {
			out += ( i ? ",\n" : "" ) + inner;
			if ( value.isObject() )
				out += jsonQuote( value.members()[i].first ) + ": ";
			prettyInto( value.isArray() ? value.items()[i] : value.members()[i].second, out, depth + 1 );
		}
		out += "\n" + outer + ( value.isArray() ? "]" : "}" );
	} else if ( value.isString() ) {
		out += jsonQuote( value.string() );
	} else if ( value.kind() == Json::Kind::Number ) {
		out += pyFloat( value.number() );
	} else {
		out += value.text();
	}
}

// ---- bytes ----

[[nodiscard]] inline std::string sha256Hex( std::string_view bytes ) {
	CC_SHA256_CTX state;
	CC_SHA256_Init( &state );
	for ( size_t at = 0; at < bytes.size(); ) {
		const size_t take = std::min<size_t>( bytes.size() - at, size_t( 1 ) << 30 );
		CC_SHA256_Update( &state, bytes.data() + at, static_cast<CC_LONG>( take ) );
		at += take;
	}
	unsigned char digest[CC_SHA256_DIGEST_LENGTH];
	CC_SHA256_Final( digest, &state );
	static constexpr char hex[] = "0123456789abcdef";
	std::string out;
	for ( const unsigned char byte : digest ) {
		out.push_back( hex[byte >> 4] );
		out.push_back( hex[byte & 15u] );
	}
	return out;
}

// What base64.b64decode gives: what is not of the alphabet is passed over, and padding ends it.
[[nodiscard]] inline std::string fromBase64( std::string_view text ) {
	std::string out;
	uint32_t held = 0;
	int bits = 0;
	for ( const char c : text ) {
		int value = -1;
		if ( c >= 'A' && c <= 'Z' )
			value = c - 'A';
		else if ( c >= 'a' && c <= 'z' )
			value = c - 'a' + 26;
		else if ( c >= '0' && c <= '9' )
			value = c - '0' + 52;
		else if ( c == '+' )
			value = 62;
		else if ( c == '/' )
			value = 63;
		else if ( c == '=' )
			break;
		if ( value < 0 )
			continue;
		held = ( held << 6 ) | static_cast<uint32_t>( value );
		bits += 6;
		if ( bits >= 8 ) {
			bits -= 8;
			out.push_back( static_cast<char>( ( held >> bits ) & 0xFFu ) );
		}
	}
	return out;
}

[[nodiscard]] inline std::optional<std::string> readFile( const std::filesystem::path& path ) {
	std::ifstream in( path, std::ios::binary );
	if ( !in )
		return std::nullopt;
	std::ostringstream text;
	text << in.rdbuf();
	return text.str();
}

inline void keep( Context& context, const std::filesystem::path& folder, const std::string& name, std::string_view bytes ) {
	std::error_code made;
	std::filesystem::create_directories( folder, made );
	std::ofstream out( folder / name, std::ios::binary | std::ios::trunc );
	out.write( bytes.data(), static_cast<std::streamsize>( bytes.size() ) );
	if ( !out )
		context.fail( "could not keep " + ( folder / name ).string() );
}

// ---- tool results ----

// The text of a tool's result: its text blocks, joined.
[[nodiscard]] inline std::string textOf( const Json& result ) {
	std::string out;
	for ( const Json& block : result.at( "content" ).items() ) {
		if ( block.at( "type" ).string() == "text" )
			out += block.at( "text" ).string();
	}
	return out;
}

[[nodiscard]] inline bool failed( const Json& result ) { return truthy( result.at( "isError" ) ); }

// What a tool answered, read as JSON; a tool that failed ends the case with what it said.
[[nodiscard]] inline Json valueOf( const Json& result ) {
	const std::string text = textOf( result );
	if ( failed( result ) )
		throw Stop( "the tool failed: " + excerpt( text ) );
	auto parsed = Json::parse( text, kDepth );
	if ( !parsed )
		throw Stop( "the tool's text is not JSON: " + excerpt( text ) );
	return std::move( parsed ).value();
}

// A number the original compares, which it must be: anything else ended the original with a TypeError.
[[nodiscard]] inline double num( const Json& value, std::string_view what = "a value" ) {
	if ( !value.isNumber() )
		throw Stop( std::string( what ) + " is not a number: " + repr( value ) );
	return value.number();
}

// ---- the client ----

// What came back for one request: the whole message, or why nothing did.
struct Reply {
	std::string failure;
	Json message;

	[[nodiscard]] bool answered() const noexcept { return failure.empty(); }
	[[nodiscard]] const Json& error() const noexcept { return message.at( "error" ); }
	[[nodiscard]] int64_t code() const noexcept { return error().at( "code" ).integer(); }
	[[nodiscard]] std::string_view said() const noexcept { return error().at( "message" ).string(); }
};

// One server, on the engine's stdio client. Modern requests carry the per-request metadata; plain ones carry none.
class Session {
public:
	Session() { client_.configureModernIdentity( std::string( kModern ), "studio-checks", "1" ); }
	Session( const Session& ) = delete;
	Session& operator=( const Session& ) = delete;

	[[nodiscard]] bool start( const Where& where, std::string& why ) {
		engine::testing::SubprocessOptions options{};
		options.workingDir = where.root;
		began_ = Clock::now();
		started_ = client_.start( where.program, {}, options, engine::testing::JsonRpcFraming::NewlineDelimited, kLongestLine,
								  &why );
		return started_;
	}
	[[nodiscard]] bool started() const noexcept { return started_; }
	[[nodiscard]] double secondsSinceStart() const { return seconds( began_ ); }

	[[nodiscard]] Reply modern( std::string_view method, const Json& params = Json::object(), uint32_t timeoutMs = kWait,
								std::string_view capabilities = "{}", std::string_view requestId = {} ) {
		return reply( client_.requestModern( method, params.text(), timeoutMs, capabilities, requestId ) );
	}
	[[nodiscard]] Reply plain( std::string_view method, const Json& params = Json(), uint32_t timeoutMs = kWait ) {
		return reply( client_.request( method, params.isNull() ? std::string() : params.text(), timeoutMs ) );
	}
	// A line that is no request, and the answer it gets, which has no id to give.
	[[nodiscard]] Reply unreadable( std::string_view line ) {
		return reply( client_.sendCorruptPayloadAndExpectNullId( line, kWait ) );
	}
	void notify( std::string_view method ) {
		std::string why;
		if ( !client_.sendNotification( method, "", 5000u, &why ) )
			throw Stop( "could not send " + std::string( method ) + ": " + why );
	}
	// A message sent as it is, whose answer this does not wait for.
	void send( const Json& message ) {
		std::string why;
		if ( !client_.sendFramedPayload( message.text(), 5000u, why ) )
			throw Stop( "could not send " + message.text() + ": " + why );
	}

	[[nodiscard]] static Json call( std::string_view name, const Json& arguments ) {
		return Json::object().set( "name", name ).set( "arguments", arguments );
	}
	// The result of a request, or the case ends with the error that came instead.
	[[nodiscard]] static Json need( std::string_view method, const Reply& reply ) {
		if ( !reply.answered() )
			throw Stop( std::string( method ) + ": " + reply.failure );
		if ( !reply.message.has( "result" ) )
			throw Stop( std::string( method ) + " failed: " + reply.error().text() );
		return reply.message.at( "result" );
	}
	[[nodiscard]] Json result( std::string_view method, const Json& params = Json::object(), uint32_t timeoutMs = kWait,
							   std::string_view capabilities = "{}" ) {
		return need( method, modern( method, params, timeoutMs, capabilities ) );
	}
	[[nodiscard]] Json tool( std::string_view name, const Json& arguments = Json::object(), uint32_t timeoutMs = kWait ) {
		return result( "tools/call", call( name, arguments ), timeoutMs );
	}

	// The first notification of a method that came and was not yet taken, waiting for it as long as given. The engine's
	// client reads only while it waits for an answer, so the wait is a ping now and then.
	[[nodiscard]] std::optional<Json> waitNotification( std::string_view method, double most ) {
		const auto began = Clock::now();
		for ( ;; ) {
			const std::vector<std::string>& kept = client_.notifications();
			taken_.resize( kept.size(), false );
			for ( size_t i = 0; i < kept.size(); ++i ) {
				if ( taken_[i] )
					continue;
				auto parsed = Json::parse( kept[i], kDepth );
				if ( parsed && parsed.value().at( "method" ).string() == method ) {
					taken_[i] = true;
					return std::move( parsed ).value();
				}
			}
			const double left = most - seconds( began );
			if ( left <= 0 )
				return std::nullopt;
			std::this_thread::sleep_for( std::chrono::duration<double>( std::min( left, 0.1 ) ) );
			const Reply pong = modern( "ping", Json::object(), 5000u );
			if ( !pong.answered() )
				throw Stop( "waiting for " + std::string( method ) + ": " + pong.failure );
		}
	}

	// The server's input closed, as a client that is done closes it: how the server ended, and how long it took.
	std::pair<engine::testing::SubprocessExitInfo, double> close() {
		const auto began = Clock::now();
		const engine::testing::SubprocessExitInfo ended = client_.close( 10000u );
		return { ended, seconds( began ) };
	}
	[[nodiscard]] const std::string& serverErrors() const noexcept { return client_.capturedStderr(); }

private:
	[[nodiscard]] static Reply reply( const engine::testing::JsonRpcResponse& response ) {
		Reply out;
		if ( !response.transportOk || !response.transportError.empty() ) {
			out.failure = response.transportError.empty() ? std::string( "no answer" ) : response.transportError;
			if ( !response.rawJson.empty() )
				out.failure += ": " + excerpt( response.rawJson, 300 );
			return out;
		}
		auto parsed = Json::parse( response.rawJson, kDepth );
		if ( !parsed ) {
			out.failure = "the answer does not read as JSON: " + parsed.error().message;
			return out;
		}
		out.message = std::move( parsed ).value();
		return out;
	}

	engine::testing::StdioJsonRpcClient client_{};
	std::vector<bool> taken_{};
	bool started_ = false;
	Clock::time_point began_{};
};

// An error answer with the code given, and words in its message when asked for.
inline void expectError( Context& context, const Reply& reply, int64_t code, std::string_view what,
						 std::string_view words = {} ) {
	if ( !reply.answered() )
		return context.fail( std::string( what ) + ": " + reply.failure );
	context.expect( reply.code() == code && has( reply.said(), words ),
					std::string( what ) + ": wanted error " + std::to_string( code ) +
						( words.empty() ? std::string() : " naming " + std::string( words ) ) + ", got " + reply.message.text() );
}

// What one run of the suite shares between its cases.
struct Run {
	Run( const Where& at, TestSuiteReport& into, Session& session ) : where( at ), report( into ), client( session ) {}

	const Where& where;
	TestSuiteReport& report;
	Session& client;
	std::string notStarted = "the server did not start";
	bool gameRunning = false;
	Json tests{}, configs{}; // what the search case counted, which later cases compare with
	std::string liveSkip{};
};

template <class Body> void section( TestSuiteReport& report, std::string name, Body&& body ) {
	report.addResult( runCase( std::move( name ), report.suiteName, [&]( Context& context ) {
		try {
			body( context );
		} catch ( const Stop& stopped ) {
			context.fail( stopped.what() );
		}
	} ) );
}

// A case on the modern session, which has nothing to talk to when the server did not start.
template <class Body> void modernCase( Run& run, std::string name, Body&& body ) {
	section( run.report, std::move( name ), [&]( Context& context ) {
		if ( !run.client.started() )
			return context.fail( run.notStarted );
		body( context );
	} );
}

// The checks that need the game stopped, as it is unless someone is playing.
template <class Body> void stoppedCase( Run& run, std::string name, Body&& body ) {
	modernCase( run, std::move( name ), [&]( Context& context ) {
		if ( run.gameRunning )
			return context.skip( "the game is already running, so the stopped-game checks are skipped" );
		body( context );
	} );
}

// ---- modern era (2026-07-28) ----

inline void modernEra( Run& run ) {
	Session& client = run.client;
	section( run.report, "server/discover", [&]( Context& context ) {
		std::string why;
		if ( !client.start( run.where, why ) ) {
			run.notStarted = "the server did not start: " + why;
			throw Stop( run.notStarted );
		}
		const Json found =
			Session::need( "server/discover", client.modern( "server/discover", Json::object(), kWait, "{}", "discover-1" ) );
		const double startup = client.secondsSinceStart();
		context.expect( found.at( "resultType" ).string() == "complete" && contains( found.at( "supportedVersions" ), kModern ),
						"resultType or supportedVersions: " + excerpt( found.text() ) );
		const Json& capabilities = found.at( "capabilities" );
		context.expect( isTrue( capabilities.at( "tools" ).at( "listChanged" ) ) &&
							isTrue( capabilities.at( "resources" ).at( "listChanged" ) ),
						"tools and resources must say listChanged true" );
		context.expect( contains( capabilities.at( "extensions" ), kSkillsExtension ) &&
							contains( capabilities.at( "extensions" ), kTasksExtension ),
						"the skills and tasks extensions must be declared" );
		const std::string_view scope = found.at( "cacheScope" ).string();
		context.expect( num( found.at( "ttlMs" ), "ttlMs" ) > 0 && ( scope == "public" || scope == "private" ),
						"ttlMs or cacheScope: " + str( found.at( "ttlMs" ) ) + ", " + str( found.at( "cacheScope" ) ) );
		const Json& server = found.at( "_meta" ).at( kServerInfo );
		context.expect( server.at( "name" ).string() == "orra" && server.at( "version" ).string() == "0.2.0",
						"serverInfo: " + server.text() );
		const size_t instructions = chars( found.at( "instructions" ).string() );
		context.expect( 200 < instructions && instructions <= 4096,
						"instructions are " + std::to_string( instructions ) + " characters" );
		context.note( repr( found.at( "supportedVersions" ) ) + ", skills and tasks declared, answered " +
					  wholeNumber( startup * 1000 ) + " ms after start" );
	} );

	modernCase( run, "errors", [&]( Context& context ) {
		const Reply wrong = client.plain( "server/discover", json( R"({"_meta": {"io.modelcontextprotocol/protocolVersion": "2027-01-01",
			"io.modelcontextprotocol/clientCapabilities": {}}})" ) );
		expectError( context, wrong, -32022, "an unsupported version" );
		context.expect( same( wrong.error().at( "data" ), json( R"({"supported": ["2026-07-28"], "requested": "2027-01-01"})" ) ),
						"an unsupported version's data: " + wrong.error().at( "data" ).text() );
		expectError( context, client.plain( "server/discover" ), -32602, "discover with no metadata", kModern );
		expectError( context, client.plain( "tools/list", json( R"({"_meta": {"io.modelcontextprotocol/protocolVersion": "2026-07-28"}})" ) ),
					 -32602, "a request with no capabilities", "clientCapabilities" );
		expectError( context, client.modern( "no/such_method" ), -32601, "an unknown method" );
		expectError( context, client.unreadable( "{not json" ), -32700, "a line that is not JSON" );
		expectError( context, client.unreadable( "[1,2]" ), -32600, "a batch" );
		client.notify( "notifications/whatever" );
		const Json after = Session::need( "server/discover", client.modern( "server/discover" ) );
		context.expect( after.at( "resultType" ).string() == "complete", "a notification must get no reply" );
		context.note(
			"unsupported version -32022 with data, missing metadata -32602, unknown method -32601, parse -32700, batch -32600" );
	} );

	modernCase( run, "tools/list", [&]( Context& context ) {
		const Json listed = client.result( "tools/list" );
		const Json& tools = listed.at( "tools" );
		const std::vector<std::string> names = stringsOf( tools, "name" );
		context.expect( beginsWith( names, staticTools() ), "the server's own tools must come first, in order: " + repr( names ) );
		const Json* launch = first( tools, "name", "launch" );
		context.expect( launch && same( launch->at( "inputSchema" ).at( "properties" ).at( "samples" ).at( "enum" ), json( "[1, 2, 4, 8]" ) ),
						"launch's samples are not 1, 2, 4 or 8" );
		const Json* build = first( tools, "name", "build" );
		std::vector<std::string> options = build ? keysOf( build->at( "inputSchema" ).at( "properties" ) ) : std::vector<std::string>{};
		std::sort( options.begin(), options.end() );
		context.expect( options == std::vector<std::string>{ "queue", "wait_seconds" }, "build's options are " + repr( options ) );
		context.expect( listed.at( "resultType" ).string() == "complete" && num( listed.at( "ttlMs" ), "ttlMs" ) > 0 &&
							listed.at( "cacheScope" ).string() == "private",
						"resultType, ttlMs or cacheScope" );
		std::vector<std::string> unfit, unannotated, always;
		for ( const Json& tool : tools.items() ) {
			const std::string name( tool.at( "name" ).string() );
			if ( tool.at( "inputSchema" ).at( "type" ).string() != "object" || !tool.at( "description" ).isString() ||
				 chars( tool.at( "description" ).string() ) > 4096 )
				unfit.push_back( name );
			const Json& annotations = tool.at( "annotations" );
			if ( !annotations.has( "readOnlyHint" ) || !annotations.has( "destructiveHint" ) || !annotations.has( "openWorldHint" ) )
				unannotated.push_back( name );
			if ( truthy( tool.at( "_meta" ).at( "anthropic/alwaysLoad" ) ) )
				always.push_back( name );
		}
		context.expect( unfit.empty(), "no object schema, or no description up to 4096 characters: " + repr( unfit ) );
		context.expect( unannotated.empty(), "without the three hints: " + repr( unannotated ) );
		context.expect( always == std::vector<std::string>{ "status", "search", "execute", "capture" }, repr( always ) );
		context.note( std::to_string( names.size() ) + " tools, always loaded: " + repr( always ) );
	} );
}

// ---- the game stopped ----

inline constexpr const char* kSpec =
	"async () => ({ skills: spec.skills.map(s => s.name), tools: spec.tools.map(t => t.name), tests: spec.tests.length, "
	"resources: spec.resources.length, graphs: spec.graphs.length, configs: spec.configs.length, studios: spec.studios.length, "
	"engineIndex: spec.engineIndex, features: spec.features, game: spec.game, launch: Object.keys(spec.launch) })";
inline constexpr const char* kManual = "async () => {\n"
									   "      const hits = await docs.find({ text: 'override preset', limit: 5 });\n"
									   "      const section = await docs.read({ ...hits[0], limit: 2000 });\n"
									   "      const file = hits[0].path.split('/').pop();\n"
									   "      const outline = await docs.read({ guide: file });\n"
									   "      return { guides: spec.guides.length, hits, section, file, parts: outline.parts.length, path: "
									   "outline.path };\n"
									   "    }";
inline constexpr const char* kShelf =
	"async () => ({\n"
	"      manual: await docs.find({ text: 'rain', guide: 'Engine/Docs', limit: 20 }), notes: await docs.find({ text: 'rain', guide: "
	"'OrraMetal/Game', limit: 20 }),\n"
	"      groups: [...new Set(spec.guides.map(g => g.group))], first: spec.guides[0].path })";

inline void stoppedGame( Run& run ) {
	Session& client = run.client;
	stoppedCase( run, "status", [&]( Context& context ) {
		const Json raw = client.tool( "status" );
		const Json status = valueOf( raw );
		context.expect( same( raw.at( "structuredContent" ), status ), "status must include matching structuredContent" );
		const Json* leftOut = status.find( "skillsLeftOut" );
		context.expect( !leftOut || same( *leftOut, Json::array() ), "unexpected skillsLeftOut: " + ( leftOut ? leftOut->text() : "" ) );
		const Json& machine = status.at( "machine" );
		context.expect( isFalse( status.at( "game" ).at( "running" ) ) &&
							( machine.at( "lock" ).string() == "free" || machine.at( "lock" ).string() == "held" ),
						"game or lock: " + excerpt( status.text() ) );
		context.expect( status.has( "next" ) && status.at( "jobs" ).isArray(), "next or jobs: " + excerpt( status.text() ) );
		context.note( "game stopped, lock " + str( machine.at( "lock" ) ) + ", " + str( machine.at( "jobsWaiting" ) ) +
					  " waiting, skillsLeftOut=[]; next: " + str( status.at( "next" ) ) );
	} );

	stoppedCase( run, "search", [&]( Context& context ) {
		const Json found = valueOf( client.tool( "search", Json::object().set( "code", kSpec ) ) );
		run.tests = found.at( "tests" );
		run.configs = found.at( "configs" );
		context.expect( isFalse( found.at( "game" ).at( "running" ) ) && beginsWith( stringsOf( found.at( "tools" ) ), staticTools() ),
						"spec.game or spec.tools: " + repr( found.at( "tools" ) ) );
		context.expect( num( found.at( "studios" ), "studios" ) >= 10 && found.at( "engineIndex" ).isObject() &&
							contains( found.at( "features" ), "presets" ),
						"studios, engineIndex or features" );
		const Json remote =
			valueOf( client.tool( "search", Json::object().set( "code", "async () => spec.tests.filter(n => n.startsWith('Remote'))" ) ) );
		context.expect( contains( found.at( "skills" ), "engine-api" ) && num( run.tests, "tests" ) > 100 &&
							has( remote.text(), "RemoteProtocolTest" ),
						"skills, tests or RemoteProtocolTest: " + remote.text() );
		context.expect( num( found.at( "resources" ), "resources" ) > 50 && num( found.at( "graphs" ), "graphs" ) > 20 &&
							num( run.configs, "configs" ) > 50,
						"resources, graphs or configs" );
		// A system's parts, as the Systems editor shows them: every module belongs to exactly one, and a Frontier part is opt-in.
		const Json parts = valueOf( client.tool(
			"search", Json::object().set( "truncate", false ).set( "code", "async () => ({ parts: spec.parts, modules: spec.modules.length })" ) ) );
		size_t held = 0;
		bool inGame = true, frontierNamed = true;
		std::vector<const Json*> frontier;
		for ( const Json& part : parts.at( "parts" ).items() ) {
			held += part.at( "modules" ).size();
			inGame = inGame && num( part.at( "inGame" ), "inGame" ) <= static_cast<double>( part.at( "modules" ).size() );
			if ( truthy( part.at( "optIn" ) ) ) {
				frontier.push_back( &part );
				const std::string_view area = part.at( "area" ).string();
				frontierNamed = frontierNamed && endsWith( area.substr( area.rfind( '/' ) + 1 ), "Frontier" );
			}
		}
		context.expect( static_cast<double>( held ) == num( parts.at( "modules" ), "modules" ) && inGame,
						"modules held by parts: " + std::to_string( held ) + " of " + str( parts.at( "modules" ) ) );
		context.expect( !frontier.empty() && frontierNamed, "an opt-in part is not a Frontier one" );
		const Json* rigid = first( parts.at( "parts" ), "area", "Engine/Physics/Rigid" );
		if ( !rigid )
			throw Stop( "no part is Engine/Physics/Rigid" );
		context.expect( rigid->at( "system" ).string() == "Physics" && isFalse( rigid->at( "optIn" ) ) &&
							contains( rigid->at( "modules" ), "ParallelSolver" ),
						"Engine/Physics/Rigid: " + excerpt( rigid->text() ) );
		context.note( str( run.tests ) + " tests, " + str( found.at( "resources" ) ) + " resource tables, " + str( found.at( "graphs" ) ) +
					  " graphs, " + str( run.configs ) + " configs, " + std::to_string( found.at( "skills" ).size() ) + " skills; " +
					  str( parts.at( "modules" ) ) + " modules in " + std::to_string( parts.at( "parts" ).size() ) + " parts, " +
					  std::to_string( frontier.size() ) + " of them opt-in; catalog is " + str( found.at( "game" ).at( "catalog" ) ) );
	} );

	// The manual: listed in the catalog, searched by section, read a section at a time, with no file access.
	stoppedCase( run, "docs", [&]( Context& context ) {
		const Json manual = valueOf( client.tool( "search", Json::object().set( "code", kManual ) ) );
		const std::string file( manual.at( "file" ).string() );
		const Json& hits = manual.at( "hits" );
		// Guides are renamed and moved as the engine's manual grows, so the one read here is whichever answers best.
		context.expect( num( manual.at( "guides" ), "guides" ) > 50 && endsWith( manual.at( "path" ).string(), "/" + file ) &&
							num( manual.at( "parts" ), "parts" ) > 3,
						str( manual.at( "path" ) ) );
		std::vector<std::string> paths = stringsOf( hits, "path" );
		context.expect( hits.size() == 5 && startsWith( item( hits, 0 ).at( "path" ).string(), "OrraMetal/Engine/Docs/" ), repr( paths ) );
		// The project's own notes are on the same shelf, after the manual, and either can be kept to.
		const Json kept = valueOf( client.tool( "search", Json::object().set( "code", kShelf ) ) );
		bool manualOnly = truthy( kept.at( "manual" ) ), notesOnly = truthy( kept.at( "notes" ) );
		for ( const Json& hit : kept.at( "manual" ).items() )
			manualOnly = manualOnly && has( hit.at( "path" ).string(), "/Engine/Docs/" );
		for ( const Json& hit : kept.at( "notes" ).items() )
			notesOnly = notesOnly && has( hit.at( "path" ).string(), "/Game/" );
		context.expect( manualOnly && notesOnly, "a guide kept to one shelf found another's" );
		const std::vector<std::string> groups = stringsOf( kept.at( "groups" ) );
		const auto place = [&]( std::string_view group ) {
			return static_cast<size_t>( std::find( groups.begin(), groups.end(), group ) - groups.begin() );
		};
		context.expect( endsWith( kept.at( "first" ).string(), "Docs/README.md" ) && place( "Game" ) < groups.size() &&
							place( "Foundations" ) < place( "Cookbooks" ) && place( "Cookbooks" ) < place( "Game" ),
						repr( kept.at( "groups" ) ) );
		context.expect( same( manual.at( "section" ).at( "section" ), item( hits, 0 ).at( "section" ) ) &&
							startsWith( manual.at( "section" ).at( "text" ).string(), "#" ),
						"the section read is not the one found" );
		const std::pair<std::string, std::string_view> refusals[] = {
			{ "async () => docs.find({})", "text" },
			{ "async () => docs.read({ guide: 'nowhere.md' })", "No guide" },
			{ "async () => docs.read({ guide: " + pyQuote( file ) + ", section: 'zzz' })", "has no section" } };
		for ( const auto& [code, reason] : refusals ) {
			const Json refused = client.tool( "search", Json::object().set( "code", code ) );
			context.expect( failed( refused ) && has( textOf( refused ), reason ), textOf( refused ) );
		}
		context.note( str( manual.at( "guides" ) ) + " guides; 'override preset' is best answered by " +
					  repr( item( hits, 0 ).at( "section" ) ) + " in " + repr( item( hits, 0 ).at( "guide" ) ) +
					  "; a missing word, guide or section is explained" );
	} );

	stoppedCase( run, "search, cut to fit", [&]( Context& context ) {
		const Json big =
			client.tool( "search", Json::object().set( "code", "async () => spec.configs.concat(spec.resources).concat(spec.graphs)" ) );
		const std::string text = textOf( big );
		context.expect( has( text, "--- TRUNCATED ---" ) && chars( text ) < 40000 && has( text, "cut to fit" ),
						"the large result was not cut to fit: " + std::to_string( chars( text ) ) + " characters" );
		const size_t cut = text.find( "\n\nThe result was cut" );
		if ( cut == std::string::npos )
			throw Stop( "the large result does not say where it was cut" );
		context.expect( bool( Json::parse( std::string_view( text ).substr( 0, cut ), kDepth ) ), "what was kept is not JSON" );
		const Json whole = client.tool( "search", Json::object().set( "code", "async () => spec.configs" ).set( "truncate", false ) );
		const auto all = Json::parse( textOf( whole ), kDepth );
		if ( !all )
			throw Stop( "truncate false did not give JSON: " + excerpt( textOf( whole ) ) );
		context.expect( static_cast<double>( all.value().size() ) == num( run.configs, "the configs the search case counted" ),
						"truncate false gave " + std::to_string( all.value().size() ) + " configs" );
		context.note( "a large result is cut to " + std::to_string( chars( text ) ) +
					  " characters of valid JSON with a marker; truncate false returns all of it" );
	} );

	stoppedCase( run, "search, scripts", [&]( Context& context ) {
		const Json logged =
			client.tool( "search", Json::object().set( "code", "async () => { console.log('counted', spec.tests.length); return null; }" ) );
		context.expect( has( textOf( logged ), "console:\ncounted " + str( run.tests ) ), "console output: " + textOf( logged ) );
		const Json broken = client.tool( "search", Json::object().set( "code", "async () => { return spec.nope.deeper; }" ) );
		context.expect( failed( broken ) && has( textOf( broken ), "TypeError" ), textOf( broken ) );
		const Json syntax = client.tool( "search", Json::object().set( "code", "async () => {" ) );
		context.expect( failed( syntax ) && has( textOf( syntax ), "SyntaxError" ), textOf( syntax ) );
		const Json refused = client.tool( "search", Json::object().set( "code", "async () => typeof orra" ) );
		const auto told = Json::parse( textOf( refused ), kDepth );
		context.expect( told && told.value().isString() && told.value().string() == "undefined", "typeof orra: " + textOf( refused ) );
		context.note( "console output is returned, script errors come back as isError text, and it has no engine API" );
	} );

	stoppedCase( run, "execute and capture", [&]( Context& context ) {
		const std::pair<std::string_view, Json> calls[] = {
			{ "execute", Json::object().set( "code", "async () => orra.engine.status()" ) }, { "capture", Json::object() } };
		for ( const auto& [name, arguments] : calls ) {
			const Json result = client.tool( name, arguments );
			context.expect( failed( result ) && has( textOf( result ), "launch" ), std::string( name ) + ": " + textOf( result ) );
		}
		expectError( context, client.modern( "tools/call", Session::call( "no_such_tool", Json::object() ) ), -32602, "an unknown tool",
					 "no_such_tool" );
		// A method this server's own tool stands in front of is never a tool by its own name.
		const std::pair<std::string_view, std::string_view> covered[] = {
			{ "engine_status", "status" }, { "frame_capture", "capture" }, { "engine_quit", "stop" } };
		for ( const auto& [name, front] : covered ) {
			const Json told = client.tool( name );
			const std::string text = textOf( told );
			context.expect( failed( told ) && has( text, "the " + std::string( front ) + " tool" ) && !has( text, "not running" ),
							std::string( name ) + ": " + text );
		}
		context.note( "with the game stopped they say so and name the launch tool; an unknown tool is a protocol error; a method a "
					  "built-in tool covers names that tool" );
	} );

	stoppedCase( run, "test, launch and job", [&]( Context& context ) {
		const Json bad = client.tool( "test", json( R"({"name": "RemoteProtocol"})" ) );
		context.expect( failed( bad ) && has( textOf( bad ), "RemoteProtocolTest" ), "test RemoteProtocol: " + textOf( bad ) );
		const Json bypass = client.tool( "build", json( R"({"guard": false})" ) );
		context.expect( failed( bypass ) && has( textOf( bypass ), "Unknown build option" ), "build guard: " + textOf( bypass ) );
		// Each of these must be refused before anything starts. Should one not be, the game it began is stopped at once.
		const auto refusedLaunch = [&]( const Json& arguments, std::string_view reason ) {
			const Json rejected = client.tool( "launch", arguments );
			if ( !failed( rejected ) ) {
				(void)client.modern( "tools/call", Session::call( "stop", Json::object() ) );
				return context.fail( "launch " + arguments.text() + " was not refused, and what it started was stopped: " +
									 excerpt( textOf( rejected ) ) );
			}
			context.expect( has( textOf( rejected ), reason ), "launch " + arguments.text() + ": " + textOf( rejected ) );
		};
		refusedLaunch( json( R"({"session": "preview"})" ), "session" );
		refusedLaunch( json( R"({"width": "wide"})" ), "width" );
		refusedLaunch( json( R"j({"inspect": "film' $(false)"})j" ), "inspect" );
		refusedLaunch( json( R"({"site": -1})" ), "site" );
		refusedLaunch( json( R"({"samples": 3})" ), "samples" );
		refusedLaunch( json( R"({"session": "campaign", "site": 2})" ), "review" );
		const Json jobs = valueOf( client.tool( "job" ) );
		context.expect( jobs.at( "jobs" ).isArray(), "job lists no jobs: " + excerpt( jobs.text() ) );
		const Json nojob = client.tool( "job", json( R"({"job": "nope"})" ) );
		context.expect( failed( nojob ), "job nope: " + textOf( nojob ) );
		context.note( "a near-miss test name is corrected, bad launch options are refused with the reason, " +
					  std::to_string( jobs.at( "jobs" ).size() ) + " recent jobs listed" );
	} );
}

// ---- settings, presets and graphs: what is there, what is refused, and that nothing is left changed ----

inline void project( Run& run ) {
	Session& client = run.client;
	modernCase( run, "settings", [&]( Context& context ) {
		const Json before = valueOf( client.tool( "settings" ) );
		context.expect( before.at( "presets" ).isArray() && before.at( "changed" ).isArray(), "presets or changed: " + excerpt( before.text() ) );
		const Json stick = valueOf( client.tool( "settings", json( R"({"module": "InputActionSystem"})" ) ) );
		context.expect( isTrue( stick.at( "readByTheGame" ) ) && endsWith( stick.at( "config" ).string(), "input_action_system_config.json" ),
						"readByTheGame or config: " + str( stick.at( "config" ) ) );
		const Json* curve = first( stick.at( "settings" ), "key", "default_stick.response_curve" );
		if ( !curve )
			throw Stop( "InputActionSystem has no default_stick.response_curve" );
		bool known = false;
		for ( const Json& word : curve->at( "words" ).items() )
			known = known || same( word, curve->at( "value" ) );
		context.expect( contains( curve->at( "words" ), "cubic" ) && known, "the curve: " + curve->text() );
		const std::pair<std::string_view, std::string_view> refused[] = {
			{ R"({"module": "InputActionSystem", "key": "default_stick.response_curve", "value": "wobbly"})", "must be one of" },
			{ R"({"module": "InputActionSystem", "key": "default_stick.exponent", "value": 900})", "at most" },
			{ R"({"module": "InputActionSystem", "key": "nope", "value": 1})", "has no setting" },
			{ R"({"module": "Runtime/shared", "key": "crown_side", "value": 64})", "fixed when the code is compiled" },
			{ R"({"module": "NoSuchModule"})", "has settings" },
			{ R"({"presets": ["No/Such/Preset"]})", "There is no preset" },
			{ R"({"presets": ["biomechanics.ballet_dancer_athletic"]})", "would not start" } };
		for ( const auto& [arguments, reason] : refused ) {
			const Json result = client.tool( "settings", json( arguments ) );
			context.expect( failed( result ) && has( textOf( result ), reason ), std::string( arguments ) + ": " + textOf( result ) );
		}
		context.expect( same( valueOf( client.tool( "settings" ) ), before ), "a refused change was kept" );
		context.note( std::to_string( before.at( "presets" ).size() ) + " presets on, " + std::to_string( before.at( "changed" ).size() ) +
					  " values changed here; the stick's curve is one of " + repr( curve->at( "words" ) ) + "; " +
					  std::to_string( std::size( refused ) ) + " bad changes refused with the reason and nothing was written" );
	} );

	modernCase( run, "graph", [&]( Context& context ) {
		const Json checked = valueOf( client.tool( "graph", json( R"({"name": "EffortExpression"})" ) ) );
		context.expect( truthy( checked.at( "order" ) ) && truthy( checked.at( "outputs" ) ), "EffortExpression has no order or outputs" );
		// A trace compiles a small program behind the machine's job lock, so it may have to be given up.
		const Json ran = client.tool( "graph", json( R"({"name": "EffortExpression", "action": "trace"})" ), 120000u );
		std::string said;
		if ( failed( ran ) ) {
			context.expect( has( textOf( ran ), "machine is busy" ), "the trace: " + excerpt( textOf( ran ), 600 ) );
			said = "a trace says the machine is busy";
		} else {
			const Json traced = valueOf( ran );
			context.expect( num( traced.at( "samples" ), "samples" ) > 10 && truthy( traced.at( "values" ) ), "the trace: " + excerpt( traced.text() ) );
			Json shown = Json::array();
			const Json& values = traced.at( "values" );
			for ( size_t i = 0; i < values.size() && i < 4; ++i )
				shown.push( values.isObject() ? Json( values.members()[i].first ) : values.items()[i] );
			said = "a trace gives " + str( traced.at( "samples" ) ) + " samples of " + repr( shown );
		}
		// Graph validity alone must never stand in for a linked game shader.
		const Json cpu = client.tool( "graph", json( R"({"name": "EffortExpression", "action": "check_shader"})" ) );
		context.expect( failed( cpu ) && has( textOf( cpu ), "no Metal" ), "check_shader: " + textOf( cpu ) );
		const Json mismatch = client.tool( "graph", json( R"({"name": "Brocade", "action": "check_shader", "source": {"name": "Other"}})" ) );
		context.expect( failed( mismatch ) && has( textOf( mismatch ), "draft graph" ), "check_shader of another draft: " + textOf( mismatch ) );
		const Json wrongSave = client.tool( "graph", json( R"({"name": "Brocade", "action": "publish", "source": {"name": "Other"}})" ) );
		context.expect( failed( wrongSave ) && has( textOf( wrongSave ), "draft graph" ), "publish of another draft: " + textOf( wrongSave ) );
		const Json missing = client.tool( "graph", json( R"({"name": "Efort"})" ) );
		context.expect( failed( missing ) && has( textOf( missing ), "no graph called" ), "Efort: " + textOf( missing ) );
		context.note( "EffortExpression checks, " + std::to_string( checked.at( "order" ).size() ) + " nodes in order; " + said );
	} );
}

// ---- the bench: every lab runs, answers to its settings, refuses what is out of bounds, and makes sense ----

inline void bench( Run& run ) {
	Session& client = run.client;
	modernCase( run, "bench", [&]( Context& context ) {
		if ( ::access( ( run.where.root / "Saved/OrraMetal/Studio/orra-bench" ).c_str(), X_OK ) != 0 )
			return context.skip( "not built here, skipped" );
		const auto set = [&]( std::string_view lab, const Json& settings ) {
			return valueOf( client.tool( "bench", Json::object().set( "lab", lab ).set( "set", settings ) ) );
		};
		const auto step = [&]( std::string_view lab, int64_t frames ) {
			return valueOf( client.tool( "bench", Json::object().set( "lab", lab ).set( "do", "step" ).set( "with", Json::object().set( "frames", frames ) ) ) );
		};
		const Json listed = valueOf( client.tool( "bench" ) ).at( "labs" );
		const std::vector<std::string> owners = stringsOf( listed, "owner" );
		bool every = true;
		for ( const char* owner : { "rigid", "joints", "routes", "lens", "film", "room", "foley", "arena" } )
			every = every && among( owners, owner );
		context.expect( every, "labs: " + repr( owners ) );
		std::vector<std::pair<std::string, Json>> before;
		for ( const Json& lab : listed.items() ) {
			const std::string owner( lab.at( "owner" ).string() );
			context.expect( std::filesystem::exists( run.where.root / std::string( lab.at( "module" ).string() ) ), "no module: " + lab.text() );
			const Json told = valueOf( client.tool( "bench", Json::object().set( "lab", owner ).set( "settings", true ) ) );
			Json settings = Json::object();
			bool described = truthy( told.at( "settings" ) );
			for ( const auto& rule : told.at( "settings" ).members() ) {
				const Json* now = told.at( "results" ).find( rule.first );
				if ( !now )
					throw Stop( owner + "'s results do not show its setting " + rule.first );
				settings.set( rule.first, *now );
				described = described && truthy( rule.second.at( "description" ) );
			}
			before.emplace_back( owner, std::move( settings ) );
			context.expect( described, owner );
			const Json* problem = told.at( "results" ).find( "problem" );
			context.expect( same( told.at( "module" ), lab.at( "module" ) ) && ( !problem || problem->isNull() ),
							owner + ": " + ( problem ? problem->text() : told.at( "module" ).text() ) );
		}

		// A wide body cannot use the gaps a narrow one does, so its way is longer, until there is none.
		// Someone may have left it on settings of their own, so each lab is told everything a check relies on.
		const Json routes = set( "routes", json( R"({"culvertCm": 30, "alleyCm": 120, "avenueCm": 400, "startM": 8, "goalM": 8})" ) ).at( "routes" );
		const Json& rat = last( routes, "name", "Rat" ).at( "lengthM" );
		const Json& giant = last( routes, "name", "Giant" ).at( "lengthM" );
		const double person = num( last( routes, "name", "Person" ).at( "lengthM" ), "Person's lengthM" );
		context.expect( num( rat, "Rat's lengthM" ) <= person && person <= num( giant, "Giant's lengthM" ), "routes: " + routes.text() );
		const Json shut = set( "routes", json( R"({"avenueCm": 100, "alleyCm": 40})" ) ).at( "routes" );
		context.expect( isFalse( last( shut, "name", "Giant" ).at( "found" ) ) && isTrue( last( shut, "name", "Rat" ).at( "found" ) ),
						"routes when shut: " + shut.text() );

		// Closing the aperture of a simple lens takes out most of its spherical blur, and diffraction then takes over.
		const Json wide = set( "lens", json( R"({"design": "singlet", "fNumber": 2.0, "decentreMm": 0, "tiltDeg": 0, "haze": 0})" ) );
		const Json narrow = set( "lens", json( R"({"fNumber": 8.0})" ) );
		const double focal = num( narrow.at( "focalLengthMm" ), "focalLengthMm" );
		context.expect( num( narrow.at( "spotUm" ), "spotUm" ) < num( wide.at( "spotUm" ), "spotUm" ) && 40 < focal && focal < 60,
						"lens: " + str( wide.at( "spotUm" ) ) + ", " + str( narrow.at( "spotUm" ) ) + ", " + str( narrow.at( "focalLengthMm" ) ) );
		const Json doublet = set( "lens", json( R"({"design": "doublet", "fNumber": 4.0})" ) );
		const Json singlet = set( "lens", json( R"({"design": "singlet"})" ) );
		context.expect( std::abs( num( doublet.at( "chromaticMm" ), "chromaticMm" ) ) < std::abs( num( singlet.at( "chromaticMm" ), "chromaticMm" ) ),
						"chromatic: " + str( doublet.at( "chromaticMm" ) ) + ", " + str( singlet.at( "chromaticMm" ) ) );

		const Json grey = set( "film", json( R"({"bleachBypass": 0, "exposureStops": 0, "filter": "none"})" ) );
		context.expect( grey.at( "swatches" ).size() == 12 && num( grey.at( "iso" ), "iso" ) > 0 && grey.at( "charts" ).size() >= 2,
						"film: " + repr( keysOf( grey ) ) );
		const Json filtered = set( "film", json( R"({"filter": "Didymium_RedEnhancer"})" ) );
		context.expect( num( filtered.at( "filterStopsLost" ), "filterStopsLost" ) > 0 && filtered.at( "charts" ).size() == 3,
						"filter: " + str( filtered.at( "filterStopsLost" ) ) );

		const Json stone = set( "room", json( R"({"walls": "stone", "floor": "stone", "divided": true, "doorOpen": 1.0, "levelDb": 80})" ) );
		const Json wool = set( "room", json( R"({"walls": "wool drapery"})" ) );
		context.expect( num( wool.at( "ringsSeconds" ), "ringsSeconds" ) < num( stone.at( "ringsSeconds" ), "ringsSeconds" ),
						"rings: " + str( wool.at( "ringsSeconds" ) ) + ", " + str( stone.at( "ringsSeconds" ) ) );
		const Json closed = set( "room", json( R"({"walls": "stone", "doorOpen": 0.0})" ) );
		context.expect( num( closed.at( "levelHeardDb" ), "levelHeardDb" ) < num( stone.at( "levelHeardDb" ), "levelHeardDb" ),
						"heard: " + str( closed.at( "levelHeardDb" ) ) + ", " + str( stone.at( "levelHeardDb" ) ) );

		const Json fights = set( "arena", json( R"({"scenario": "SquadSkirmish", "fights": 128, "enemies": 2, "enemyLife": 45,
			"enemyDamage": 11, "playerLife": 100, "playerDps": 26})" ) );
		const Json many = set( "arena", json( R"({"enemies": 10, "enemyDamage": 30})" ) );
		const Json again = valueOf( client.tool( "bench", json( R"({"lab": "arena"})" ) ) );
		context.expect( num( many.at( "playerWinsPercent" ), "playerWinsPercent" ) <= num( fights.at( "playerWinsPercent" ), "playerWinsPercent" ) &&
							again.has( "halfOverBySeconds" ) && many.has( "halfOverBySeconds" ) &&
							same( again.at( "halfOverBySeconds" ), many.at( "halfOverBySeconds" ) ),
						"wins: " + str( fights.at( "playerWinsPercent" ) ) + ", " + str( many.at( "playerWinsPercent" ) ) );

		// A tower stands, sleeps, and is knocked over.
		(void)client.tool( "bench", json( R"({"lab": "rigid", "set": {"scene": "tower", "blocks": 10, "running": false, "sleeping": true}})" ) );
		const Json stood = step( "rigid", 240 );
		const double standing = num( stood.at( "highestCm" ), "highestCm" );
		context.expect( std::abs( standing - 475 ) < 3 && num( stood.at( "bodiesAsleep" ), "bodiesAsleep" ) == 10,
						"tower: " + str( stood.at( "highestCm" ) ) + ", " + str( stood.at( "bodiesAsleep" ) ) );
		(void)client.tool( "bench", json( R"({"lab": "rigid", "do": "blast", "with": {"strengthNs": 3000}})" ) );
		const Json fallen = step( "rigid", 240 );
		context.expect( num( fallen.at( "highestCm" ), "highestCm" ) < standing - 50, "fallen: " + str( fallen.at( "highestCm" ) ) );
		// The thin wall stops the fast shot only when it is swept.
		(void)client.tool( "bench", json( R"({"lab": "rigid", "set": {"scene": "shot", "continuous": true}})" ) );
		const Json swept = step( "rigid", 30 );
		(void)client.tool( "bench", json( R"({"lab": "rigid", "set": {"continuous": false}})" ) );
		const Json missed = step( "rigid", 30 );
		const auto bodyAt = [&]( const Json& told ) {
			const Json* body = first( told.at( "shapes" ), "kind", "body" );
			if ( !body )
				throw Stop( "no body among the shapes" );
			return num( item( body->at( "positionCm" ), 0 ), "positionCm" );
		};
		const double sweptAt = bodyAt( swept ), missedAt = bodyAt( missed );
		context.expect( sweptAt < 0 && 0 < missedAt, "the shot: " + pyFloat( sweptAt ) + ", " + pyFloat( missedAt ) );

		// The truer method loses less energy, and neither lets a joint open.
		double drift[2] = { 0., 0. };
		const char* methods[2] = { "euler", "rk4" };
		for ( size_t m = 0; m < 2; ++m ) {
			(void)client.tool( "bench", Json::object().set( "lab", "joints" ).set( "set", json( R"({"links": 3, "startDeg": 90, "damping": 0, "running": false})" ).set( "method", methods[m] ) ) );
			(void)client.tool( "bench", json( R"({"lab": "joints", "do": "reset"})" ) );
			const Json swung = step( "joints", 300 );
			context.expect( std::abs( num( swung.at( "jointGapMm" ), "jointGapMm" ) ) < 0.01 && num( swung.at( "seconds" ), "seconds" ) == 5,
							std::string( methods[m] ) + ": " + str( swung.at( "jointGapMm" ) ) + ", " + str( swung.at( "seconds" ) ) );
			const Json& points = item( item( swung.at( "charts" ), 0 ).at( "series" ), 0 ).at( "points" );
			if ( points.size() == 0 )
				throw Stop( std::string( methods[m] ) + "'s chart has no points" );
			for ( const Json& point : points.items() )
				drift[m] = std::max( drift[m], std::abs( num( item( point, 1 ), "a point" ) ) );
		}
		context.expect( drift[1] < drift[0] && drift[1] < 0.1, "drift: rk4 " + pyFloat( drift[1] ) + ", euler " + pyFloat( drift[0] ) );
		(void)client.tool( "bench", json( R"({"lab": "joints", "set": {"links": 8, "running": true}})" ) );

		// A thin edge whistles higher than a thick one, by the law it is built on, and the sound is there to play.
		const Json thin = set( "foley", json( R"({"sound": "swing", "swingWidthMm": 5, "swingSpeedMps": 30})" ) );
		const Json thick = set( "foley", json( R"({"swingWidthMm": 20})" ) );
		context.expect( std::abs( num( thin.at( "expectedHz" ), "expectedHz" ) - 4 * num( thick.at( "expectedHz" ), "expectedHz" ) ) < 8 &&
							num( thin.at( "loudestHz" ), "loudestHz" ) > 1.5 * num( thick.at( "loudestHz" ), "loudestHz" ),
						"whistles: " + str( thin.at( "expectedHz" ) ) + ", " + str( thin.at( "loudestHz" ) ) + ", " + str( thick.at( "loudestHz" ) ) );
		const Json dragged = set( "foley", json( R"({"sound": "drag"})" ) );
		std::error_code unreadable;
		const auto sound = std::filesystem::file_size( run.where.root / std::string( dragged.at( "soundFile" ).string() ), unreadable );
		context.expect( num( dragged.at( "peak" ), "peak" ) > 0.001 && !unreadable && sound > 50000,
						"drag: peak " + str( dragged.at( "peak" ) ) + ", " + str( dragged.at( "soundFile" ) ) );

		const std::pair<std::string_view, std::string_view> refusals[] = {
			{ R"({"lab": "nothing"})", "nothing called" },
			{ R"({"lab": "lens", "set": {"fNumber": 400}})", "at most" },
			{ R"({"lab": "lens", "set": {"colour": 1}})", "colour" },
			{ R"({"lab": "rigid", "do": "dance"})", "dance" } };
		for ( const auto& [arguments, reason] : refusals ) {
			const Json result = client.tool( "bench", json( arguments ) );
			context.expect( failed( result ) && has( textOf( result ), reason ), std::string( arguments ) + ": " + textOf( result ) );
		}
		// Left as it was found, for whoever looks at it next.
		for ( const auto& [owner, settings] : before ) {
			const Json put = set( owner, settings );
			Json now = Json::object();
			for ( const auto& member : settings.members() )
				now.set( member.first, put.at( member.first ) );
			context.expect( same( now, settings ), owner + " was not left as it was found" );
		}
		context.note( std::to_string( listed.size() ) + " labs; a giant takes " + str( giant ) + " m where a rat takes " + str( rat ) +
					  "; the lens blurs " + str( wide.at( "spotUm" ) ) + " um at f/2 and " + str( narrow.at( "spotUm" ) ) +
					  " at f/8; stone rings " + str( stone.at( "ringsSeconds" ) ) + " s and wool " + str( wool.at( "ringsSeconds" ) ) +
					  "; the player wins " + str( fights.at( "playerWinsPercent" ) ) + " percent of fights with 2 and " +
					  str( many.at( "playerWinsPercent" ) ) + " with 10; a tower of 10 stands at " + str( stood.at( "highestCm" ) ) +
					  " cm and falls to " + str( fallen.at( "highestCm" ) ) +
					  "; a fast shot passes the wall only unswept; a chain drifts " + twoFigures( drift[1] ) + " percent by rk4 and " +
					  twoFigures( drift[0] ) + " by euler; a 5 mm edge whistles at " + str( thin.at( "loudestHz" ) ) +
					  " Hz and a 20 mm one at " + str( thick.at( "loudestHz" ) ) );
	} );
}

// ---- the stage: listed, read, performed, changed by typed edits and left as it was found ----

// Takes away the stage this check made, and the folder it made for it, however the case ends.
struct MadeStage {
	std::filesystem::path folder;
	bool hadFolder = false;
	std::string name;
	std::filesystem::path made;

	~MadeStage() {
		std::error_code ignored;
		if ( !made.empty() ) {
			std::filesystem::remove( made, ignored );
		} else if ( std::filesystem::is_directory( folder, ignored ) ) {
			// The server named no file, but it may have written one before it failed.
			for ( const auto& entry : std::filesystem::directory_iterator( folder, ignored ) ) {
				if ( startsWith( entry.path().filename().string(), name + "." ) )
					std::filesystem::remove( entry.path(), ignored );
			}
		}
		if ( !hadFolder && std::filesystem::is_directory( folder, ignored ) && std::filesystem::is_empty( folder, ignored ) )
			std::filesystem::remove( folder, ignored );
	}
};

inline void stage( Run& run ) {
	Session& client = run.client;
	modernCase( run, "stage", [&]( Context& context ) {
		if ( ::access( ( run.where.root / "Saved/OrraMetal/Studio/orra-stage" ).c_str(), X_OK ) != 0 )
			return context.skip( "not built here, skipped" );
		const Json listed = valueOf( client.tool( "stage" ) );
		const std::vector<std::string> kinds = stringsOf( listed.at( "kinds" ), "kind" );
		context.expect( contains( listed.at( "stages" ), "OrraMetal/Studio/Stage/Stages/Courtyard.stage.json" ) && !truthy( listed.at( "problems" ) ),
						repr( listed.at( "stages" ) ) );
		for ( const char* needed : { "camera.camera", "light.light", "people.rule", "figure.pose", "world.object", "show.zone" } )
			context.expect( among( kinds, needed ), needed );
		const Json rule = valueOf( client.tool( "stage", json( R"({"kind": "people.rule"})" ) ) );
		context.expect( rule.at( rule.has( "is" ) ? "is" : "type" ).string() == "TriggerRuleDesc" &&
							contains( rule.at( "rules" ).at( "properties" ), "conditions" ),
						repr( keysOf( rule ) ) );
		context.expect( failed( client.tool( "stage", json( R"({"kind": "no.such"})" ) ) ), "kind no.such was not refused" );
		const Json court = valueOf( client.tool(
			"stage", json( R"({"stage": "Courtyard", "sample": [{"thing": "second", "value": "positionCm.x", "at": [0, 11.9]}]})" ) ) );
		context.expect( !truthy( court.at( "wrong" ) ) && num( court.at( "frames" ), "frames" ) == 361, court.at( "wrong" ).text() );
		const auto happened = [&]( std::string_view what, std::string_view thing ) {
			const Json* at = nullptr;
			for ( const Json& each : court.at( "happened" ).items() ) {
				if ( each.at( "what" ).string() == what && each.at( "thing" ).string() == thing )
					at = &each.at( "at" );
			}
			if ( !at )
				throw Stop( "the courtyard never had " + std::string( what ) + " of " + std::string( thing ) + ": " + excerpt( court.at( "happened" ).text() ) );
			return num( *at, "at" );
		};
		const double signal = happened( "signal", "corner" ), arrive = happened( "arrive", "second" );
		context.expect( 3 < signal && signal < arrive && arrive < 9, "signal " + pyFloat( signal ) + ", arrive " + pyFloat( arrive ) );
		const Json& dimmer = court.at( "moved" ).at( "key" ).at( "dimmerCommand01" );
		if ( !dimmer.isArray() || dimmer.size() != 4 )
			throw Stop( "the key's dimmer moved as " + dimmer.text() );
		context.expect( num( item( dimmer, 0 ) ) == 1 && std::abs( num( item( dimmer, 3 ) ) - 0.3 ) < 0.01,
						court.at( "moved" ).at( "key" ).text() );
		const Json& sampled = item( court.at( "sampled" ), 0 ).at( "is" );
		context.expect( num( item( sampled, 0 ) ) == 1000 && std::abs( num( item( sampled, 1 ) ) - 900 ) < 30, court.at( "sampled" ).text() );
		const Json watcher = valueOf( client.tool( "stage", json( R"({"stage": "Courtyard", "thing": "watcher"})" ) ) );
		std::vector<std::string> values = keysOf( watcher.at( "values" ) );
		values.resize( std::min<size_t>( values.size(), 6 ) );
		context.expect( watcher.at( "item" ).at( "kind" ).string() == "figure.body" && contains( watcher.at( "values" ), "j.R_hand.z" ) &&
							contains( watcher.at( "said" ), "bones" ),
						repr( values ) );
		context.expect( failed( client.tool( "stage", json( R"({"stage": "No such stage"})" ) ) ), "No such stage was not refused" );

		// A stage of its own: made, added to, changed and performed, and then taken away again.
		MadeStage mine;
		mine.folder = run.where.root / "OrraMetal/Game/Stages";
		std::error_code ignored;
		mine.hadFolder = std::filesystem::is_directory( mine.folder, ignored );
		mine.name = "MCP check " + std::to_string( ::getpid() );
		const Json made = valueOf( client.tool( "stage", Json::object().set( "stage", mine.name ).set( "create", true ).set( "edit", json( R"([
			{"length": 4},
			{"add": {"kind": "people.mark", "id": "door", "name": "Door", "values": {"posCm": [300, 0, 0]}}},
			{"add": {"kind": "people.actor", "id": "porter", "values": {"posCm": [0, 0, 0], "initialMarkHash": "door", "initialGait": "Walk"}}}])" ) ) ) );
		mine.made = run.where.root / std::string( made.at( "stage" ).string() );
		bool arrived = false;
		for ( const Json& each : made.at( "happened" ).items() )
			arrived = arrived || ( each.at( "what" ).string() == "arrive" && each.at( "thing" ).string() == "porter" );
		context.expect( num( made.at( "written" ), "written" ) == 3 && !truthy( made.at( "wrong" ) ) && arrived, excerpt( made.text() ) );
		const Json moved = valueOf( client.tool( "stage", Json::object().set( "stage", mine.name ).set( "edit", json( R"([
			{"set": {"id": "door", "path": "posCm", "value": [0, 200, 0]}}, {"rename": {"id": "porter", "name": "Porter"}}])" ) ).set( "sample", json( R"([
			{"thing": "porter", "value": "positionCm.y", "at": [3.9]}])" ) ) ) );
		context.expect( std::abs( num( item( item( moved.at( "sampled" ), 0 ).at( "is" ), 0 ) ) - 200 ) < 30 &&
							last( moved.at( "things" ), "id", "porter" ).at( "name" ).string() == "Porter",
						moved.at( "sampled" ).text() );
		const std::optional<std::string> text = readFile( mine.made );
		if ( !text )
			throw Stop( "the stage made is not at " + mine.made.string() );
		const Json refused = client.tool( "stage", Json::object().set( "stage", mine.name ).set( "edit", json( R"([
			{"remove": "door"}, {"set": {"id": "nobody", "path": "posCm", "value": [1, 2, 3]}}])" ) ) );
		context.expect( failed( refused ) && has( textOf( refused ), "Step 2" ) && readFile( mine.made ) == text, textOf( refused ) );
		context.expect( failed( client.tool( "stage", Json::object().set( "stage", mine.name ).set( "edit", json( R"([
			{"set": {"id": "door", "path": "posCm[", "value": 1}}])" ) ) ) ),
						"a broken path was not refused" );
		const Json wrong = valueOf( client.tool( "stage", Json::object().set( "stage", mine.name ).set( "edit", json( R"([
			{"set": {"id": "door", "path": "posture", "value": "Floating"}}])" ) ) ) );
		const Json& firstWrong = item( wrong.at( "wrong" ), 0 );
		context.expect( truthy( wrong.at( "wrong" ) ) && firstWrong.at( "thing" ).string() == "door" && firstWrong.at( "at" ).string() == "posture",
						wrong.at( "wrong" ).text() );
		context.note( std::to_string( kinds.size() ) +
					  " kinds; the courtyard performs with nothing wrong; a stage is made, changed by typed edits, refused whole when one "
					  "step is wrong, and taken away" );
	} );
}

// ---- skills, read back over MCP with their digests recomputed from the bytes served ----

inline void skills( Run& run ) {
	Session& client = run.client;
	modernCase( run, "skills", [&]( Context& context ) {
		const Json listed = client.result( "skills/list" );
		context.expect( listed.at( "resultType" ).string() == "complete" && num( listed.at( "ttlMs" ), "ttlMs" ) > 0, "resultType or ttlMs" );
		std::vector<std::string> names;
		size_t files = 0;
		for ( const Json& skill : listed.at( "skills" ).items() ) {
			const std::string name( skill.at( "frontmatter" ).at( "name" ).string() );
			names.push_back( name );
			const std::string uri( skill.at( "uri" ).string() );
			const size_t described = chars( skill.at( "frontmatter" ).at( "description" ).string() );
			context.expect( uri == "skill://" + name + "/SKILL.md" && 1 <= described && described <= 1024, name + ": its uri or description" );
			context.expect( among( stringsOf( skill.at( "resources" ), "uri" ), uri ), name + ": SKILL.md is not among its resources" );
			context.expect( skill.at( "resources" ).size() <= 512, name + ": more than 512 resources" );
			for ( const Json& entry : skill.at( "resources" ).items() ) {
				const Json read = client.result( "resources/read", Json::object().set( "uri", entry.at( "uri" ) ) );
				const Json& content = item( read.at( "contents" ), 0 );
				const std::string data = content.has( "text" ) ? std::string( content.at( "text" ).string() )
															   : fromBase64( content.at( "blob" ).string() );
				const std::string where( entry.at( "uri" ).string() );
				context.expect( static_cast<double>( data.size() ) == num( entry.at( "size" ), "size" ), where + ": its size" );
				context.expect( "sha256:" + sha256Hex( data ) == entry.at( "digest" ).string(), where + ": its digest" );
				context.expect( num( read.at( "ttlMs" ), "ttlMs" ) > 0, where + ": its ttlMs" );
				++files;
			}
			const Json got = client.result( "skills/get", Json::object().set( "uri", uri ) ).at( "skill" );
			context.expect( same( got, skill ), name + ": skills/get is not what skills/list gave" );
			// The frontmatter served must be what the file says, member for member.
			const std::string body( item( client.result( "resources/read", Json::object().set( "uri", uri ) ).at( "contents" ), 0 ).at( "text" ).string() );
			const size_t opened = body.find( "---\n" );
			if ( opened == std::string::npos )
				throw Stop( name + ": SKILL.md has no frontmatter" );
			const size_t closed = body.find( "---\n", opened + 4 );
			const std::string_view block =
				std::string_view( body ).substr( opened + 4, closed == std::string::npos ? std::string::npos : closed - opened - 4 );
			for ( const auto& member : skill.at( "frontmatter" ).members() ) {
				if ( !member.second.isString() )
					continue;
				// As it stands, or quoted, where a quote inside is written with a backslash before it.
				const std::string key = member.first + ": ";
				context.expect( has( block, key + std::string( member.second.string() ) + "\n" ) ||
									has( block, key + jsonQuote( member.second.string() ) + "\n" ),
								name + ": " + member.first );
			}
		}
		for ( const char* expected : { "engine-api", "build-and-launch", "frame-capture", "extending-the-remote-api" } )
			context.expect( among( names, expected ), std::string( expected ) + " is not among " + repr( names ) );
		context.expect( std::is_sorted( names.begin(), names.end() ), "not sorted: " + repr( names ) );
		expectError( context, client.modern( "skills/get", json( R"({"uri": "skill://nope/SKILL.md"})" ) ), -32602, "an unknown skill" );
		expectError( context, client.modern( "resources/read", json( R"({"uri": "skill://engine-api/../../AGENTS.md"})" ) ), -32602,
					 "a path outside a skill" );
		const std::vector<std::string> listedUris = stringsOf( client.result( "resources/list" ).at( "resources" ), "uri" );
		for ( const Json& skill : listed.at( "skills" ).items() )
			context.expect( among( listedUris, skill.at( "uri" ).string() ), "resources/list lacks " + str( skill.at( "uri" ) ) );
		for ( const char* fixed : { "orra://index", "orra://studios", "orra://wiring/mermaid" } )
			context.expect( among( listedUris, fixed ), std::string( "resources/list lacks " ) + fixed );
		const Json templates = client.result( "resources/templates/list" ).at( "resourceTemplates" );
		const std::vector<std::string> patterns = stringsOf( templates, "uriTemplate" );
		for ( const char* expected : { "orra://config/{module}", "orra://preset/{id}", "orra://guide/{path}", "orra://stage/{name}",
									   "orra://repro/{name}", "orra://job/{id}/log" } )
			context.expect( among( patterns, expected ), std::string( expected ) + " is not among " + repr( patterns ) );
		context.note( repr( names ) + "; " + std::to_string( files ) + " files read back and every digest and size matches; " +
					  std::to_string( templates.size() ) + " orra:// templates registered; unknown skills and paths outside one are refused" );
	} );
}

// ---- prompts, orra:// resources, completion, logging and the DX tools ----

inline void dxAndProtocol( Run& run ) {
	Session& client = run.client;
	modernCase( run, "dx & protocol", [&]( Context& context ) {
		const Json prompts = client.result( "prompts/list" ).at( "prompts" );
		const std::vector<std::string> promptNames = stringsOf( prompts, "name" );
		for ( const char* needed : { "debug-shader-failure", "compose-cinematic-shot", "audit-asset-provenance", "triage-perf-or-vram",
									 "scaffold-engine-module", "bisect-regression" } )
			context.expect( among( promptNames, needed ), std::string( needed ) + " is not among " + repr( promptNames ) );
		const Json gotPrompt =
			client.result( "prompts/get", json( R"({"name": "scaffold-engine-module", "arguments": {"domain": "Physics", "name": "DemoModule"}})" ) );
		context.expect( truthy( gotPrompt.at( "messages" ) ) &&
							has( item( gotPrompt.at( "messages" ), 0 ).at( "content" ).at( "text" ).string(), "Physics" ),
						"scaffold-engine-module does not speak of Physics" );
		expectError( context, client.modern( "prompts/get", json( R"({"name": "scaffold-engine-module", "arguments": {}})" ) ), -32602,
					 "a prompt without its arguments" );
		expectError( context, client.modern( "prompts/get", json( R"({"name": "no-such-prompt"})" ) ), -32602, "an unknown prompt" );

		const auto readText = [&]( std::string_view uri ) {
			return std::string( item( client.result( "resources/read", Json::object().set( "uri", uri ) ).at( "contents" ), 0 ).at( "text" ).string() );
		};
		const auto indexed = Json::parse( readText( "orra://index" ), kDepth );
		context.expect( indexed && indexed.value().isObject(), "orra://index is no object" );
		const auto studios = Json::parse( readText( "orra://studios" ), kDepth );
		context.expect( studios && studios.value().size() >= 10, "orra://studios has fewer than 10" );
		const std::string mermaid = readText( "orra://wiring/mermaid" );
		context.expect( has( mermaid, "flowchart LR" ) && has( mermaid, "PhysicalFieldBus" ), "orra://wiring/mermaid: " + excerpt( mermaid ) );
		const auto config = Json::parse( readText( "orra://config/InputActionSystem" ), kDepth );
		context.expect( config && endsWith( config.value().at( "config" ).string(), "input_action_system_config.json" ),
						"orra://config/InputActionSystem" );
		const auto courtyard = Json::parse( readText( "orra://stage/Courtyard" ), kDepth );
		context.expect( courtyard && contains( courtyard.value(), "items" ), "orra://stage/Courtyard has no items" );
		expectError( context, client.modern( "resources/read", json( R"({"uri": "orra://config/../../AGENTS.md"})" ) ), -32602,
					 "a config path outside the project" );

		const Json modules = client.result( "completion/complete", json( R"({"ref": {"type": "ref/resource", "uri": "orra://config/{module}"},
			"argument": {"name": "module", "value": ""}})" ) ).at( "completion" );
		context.expect( 0 < modules.at( "values" ).size() && modules.at( "values" ).size() <= 50 && modules.at( "hasMore" ).isBool(),
						"module completion: " + excerpt( modules.text() ) );
		const Json domains = client.result( "completion/complete", json( R"({"ref": {"type": "ref/prompt", "name": "scaffold-engine-module"},
			"argument": {"name": "domain", "value": "Ph"}})" ) ).at( "completion" );
		context.expect( contains( domains.at( "values" ), "Physics" ), domains.text() );

		(void)client.result( "logging/setLevel", json( R"({"level": "info"})" ) );
		const std::optional<Json> logged = client.waitNotification( "notifications/message", 2. );
		context.expect( logged && logged->at( "params" ).at( "level" ).string() == "info",
						logged ? logged->text() : "no notifications/message within 2 s" );
		expectError( context, client.modern( "logging/setLevel", json( R"({"level": "verbose"})" ) ), -32602, "an unknown log level" );

		// Every DX tool, none of which changes anything or needs the game, gives structuredContent matching its text.
		const std::pair<std::string_view, std::string_view> tools[] = {
			{ "doctor", "{}" },
			{ "shaders", R"({"action": "list"})" },
			{ "shaders", R"({"action": "check"})" },
			{ "presets", R"({"action": "stats"})" },
			{ "presets", R"({"action": "search", "query": "physics", "limit": 5})" },
			{ "recipe", R"({"action": "validate"})" },
			{ "config_explain", R"({"module": "InputActionSystem"})" },
			{ "wiring", R"({"format": "json"})" },
			{ "wiring", R"({"format": "mermaid"})" },
			{ "assets", R"({"action": "list"})" },
			{ "repro", R"({"action": "list"})" },
			{ "dag", R"({"action": "status"})" },
			{ "suite", R"({"action": "list"})" } };
		for ( const auto& [name, arguments] : tools ) {
			try {
				const Json raw = client.tool( name, json( arguments ) );
				context.expect( same( raw.at( "structuredContent" ), valueOf( raw ) ),
								std::string( name ) + " missing matching structuredContent" );
			} catch ( const Stop& stopped ) {
				context.fail( std::string( name ) + " " + std::string( arguments ) + ": " + stopped.what() );
			}
		}
		// scaffold's dry run is the default, and writes nothing.
		const Json scaffold = valueOf( client.tool( "scaffold", json( R"({"domain": "Core", "name": "McpDryRunCheck"})" ) ) );
		bool unwritten = true;
		for ( const Json& file : scaffold.at( "files" ).items() )
			unwritten = unwritten && !truthy( file.at( "written" ) );
		context.expect( isTrue( scaffold.at( "dry_run" ) ) && unwritten, "scaffold wrote: " + excerpt( scaffold.text() ) );
		context.expect( !std::filesystem::exists( run.where.root / "OrraMetal/Engine/Core/McpDryRunCheck.hpp" ),
						"scaffold's dry run left OrraMetal/Engine/Core/McpDryRunCheck.hpp" );
		context.note( std::to_string( prompts.size() ) +
					  " prompts, orra:// resources, completion/complete (<=50), logging/setLevel, structuredContent, and all DX tools verified" );
	} );
}

inline void listen( Run& run ) {
	Session& client = run.client;
	modernCase( run, "subscriptions/listen", [&]( Context& context ) {
		client.send( json( R"({"jsonrpc": "2.0", "id": "listen-1", "method": "subscriptions/listen", "params": {
			"_meta": {"io.modelcontextprotocol/protocolVersion": "2026-07-28", "io.modelcontextprotocol/clientCapabilities": {}},
			"notifications": {"toolsListChanged": true, "promptsListChanged": true}}})" ) );
		const std::optional<Json> acknowledged = client.waitNotification( "notifications/subscriptions/acknowledged", 5. );
		if ( !acknowledged )
			throw Stop( "no notifications/subscriptions/acknowledged within 5 s" );
		const Json& params = acknowledged->at( "params" );
		context.expect( params.at( "_meta" ).at( kSubscription ).string() == "listen-1", "acknowledged as " + params.text() );
		context.expect( same( params.at( "notifications" ), json( R"({"toolsListChanged": true})" ) ),
						"only what the server will send is acknowledged: " + params.at( "notifications" ).text() );
		context.note( "acknowledged with the request id, naming only tool-list changes" );
	} );
}

// ---- the live game, beside a game already running ----

inline constexpr const char* kEverything = "async () => {\n"
										   "      const out = {};\n"
										   "      for (const m of ['engine.status', 'player.get', 'camera.get', 'world.places', 'world.here', "
										   "'world.actors',\n"
										   "                       'render.get', 'frame.stats', 'rpc.clients']) {\n"
										   "        out[m] = await orra.call(m, {});\n"
										   "      }\n"
										   "      return out;\n"
										   "    }";
inline constexpr const char* kAngles = "async () => {\n"
									   "      await orra.sim.pause();\n"
									   "      const start = await orra.camera.get();\n"
									   "      const paths = [];\n"
									   "      for (const yaw of [start.yaw - 0.5, start.yaw, start.yaw + 0.5]) {\n"
									   "        await orra.camera.set({ yaw, cut: true });\n"
									   "        await orra.sleep({ seconds: 0.5 });\n"
									   "        const shot = await orra.frame.capture();\n"
									   "        await orra.attach({ path: shot.path });\n"
									   "        paths.push(shot.path);\n"
									   "      }\n"
									   "      await orra.camera.set({ yaw: start.yaw, cut: true });\n"
									   "      const before = (await orra.engine.status()).ticks;\n"
									   "      await orra.sim.step({ ticks: 60 });\n"
									   "      const after = (await orra.engine.status()).ticks;\n"
									   "      await orra.sim.resume();\n"
									   "      console.log('stepped', after - before);\n"
									   "      return { paths, stepped: after - before };\n"
									   "    }";

[[nodiscard]] inline std::vector<const Json*> imagesOf( const Json& result ) {
	std::vector<const Json*> out;
	for ( const Json& block : result.at( "content" ).items() ) {
		if ( block.at( "type" ).string() == "image" )
			out.push_back( &block );
	}
	return out;
}

inline void liveGame( Run& run ) {
	Session& client = run.client;
	const std::filesystem::path save = env( "STUDIO_CHECKS_SAVE" );
	const auto running = [&]() {
		try {
			return truthy( valueOf( client.tool( "status" ) ).at( "game" ).at( "running" ) );
		} catch ( const Stop& ) {
			return false;
		}
	};
	if ( env( "STUDIO_CHECKS_WITH_GAME" ) != "1" )
		run.liveSkip = "game stopped: the live phase drives the game and stops it, so it runs only with STUDIO_CHECKS_WITH_GAME=1 "
					   "beside a game already running";
	else if ( !run.client.started() )
		run.liveSkip = run.notStarted;
	else if ( !running() )
		run.liveSkip = "game stopped: the game is not running, and this check never starts it";
	if ( !run.liveSkip.empty() ) {
		section( run.report, "live game", [&]( Context& context ) { context.skip( run.liveSkip ); } );
		return;
	}
	const auto liveCase = [&]( std::string name, auto&& body ) {
		modernCase( run, std::move( name ), [&]( Context& context ) {
			if ( !run.liveSkip.empty() )
				return context.skip( run.liveSkip );
			body( context );
		} );
	};

	liveCase( "launch", [&]( Context& context ) {
		const auto began = Clock::now();
		const Json launched = client.result( "tools/call", Session::call( "launch", json( R"({"width": 1280})" ) ), kWait, kTasks );
		if ( launched.at( "resultType" ).string() == "task" ) {
			// The game had stopped after all, and the server began to start it, which this check never does.
			(void)client.modern( "tasks/cancel", Json::object().set( "taskId", launched.at( "taskId" ) ), kWait, kTasks );
			run.liveSkip = "the game stopped during the live phase, and this check never starts it";
			throw Stop( "the game was not running, so launch began " + str( launched.at( "taskId" ) ) + ", which was cancelled" );
		}
		const Json up = valueOf( launched );
		context.expect( isTrue( up.at( "game" ).at( "running" ) ), "launch says the game is not running" );
		Json engineTools = Json::array();
		for ( size_t i = 0; i < up.at( "engineTools" ).size() && i < 4; ++i )
			engineTools.push( up.at( "engineTools" ).items()[i] );
		context.note( "the game was already running; the game answered after " + wholeNumber( seconds( began ) ) + " s; engine tools " +
					  repr( engineTools ) + "..." );
	} );

	// The original launched the game itself and waited here for list_changed on the listen stream. The game ran before
	// this session began, so its tools were listed from the start, and no list_changed is due.
	liveCase( "dynamic tools", [&]( Context& context ) {
		const Json listed = client.result( "tools/list" );
		const std::vector<std::string> names = stringsOf( listed.at( "tools" ), "name" );
		const std::vector<std::string> engine( names.begin() + static_cast<std::ptrdiff_t>( std::min( names.size(), staticTools().size() ) ),
											   names.end() );
		context.expect( beginsWith( names, staticTools() ) && std::is_sorted( engine.begin(), engine.end() ) && engine.size() >= 15,
						repr( names ) );
		for ( const char* expected : { "camera_get", "camera_set", "sim_pause", "sim_step", "world_goto", "player_get", "render_set" } )
			context.expect( among( engine, expected ), std::string( expected ) + " is not among " + repr( engine ) );
		bool hidden = true;
		for ( const std::string& name : engine )
			hidden = hidden && !startsWith( name, "rpc_" ) && name != "frame_capture" && name != "engine_quit" && name != "engine_status" &&
					 name != "config_reload";
		context.expect( hidden, "an rpc_ method, one a built-in tool covers, or config_reload is listed: " + repr( engine ) );
		const Json& tools = listed.at( "tools" );
		context.expect( num( last( tools, "name", "sim_step" ).at( "inputSchema" ).at( "properties" ).at( "ticks" ).at( "maximum" ), "ticks' maximum" ) == 1200,
						"sim_step's ticks do not go to 1200" );
		context.expect( isTrue( last( tools, "name", "camera_get" ).at( "annotations" ).at( "readOnlyHint" ) ), "camera_get is not read-only" );
		context.expect( isFalse( last( tools, "name", "camera_set" ).at( "annotations" ).at( "readOnlyHint" ) ), "camera_set is read-only" );
		const Json requested = json( R"(["Game/Runtime/FrameStats", "Game/Runtime/StudioProfiles"])" );
		const Json config = valueOf( client.tool( "config_status", Json::object().set( "keys", requested ) ) );
		context.expect( same( config.at( "loaded" ), requested ) && config.at( "projectOverrides" ).string() == "Game/Overrides",
						"config_status: " + excerpt( config.text() ) );
		context.expect( isFalse( config.at( "reloadable" ) ) && isTrue( config.at( "requiresRelaunch" ) ) && config.at( "presets" ).isArray(),
						"config_status: " + excerpt( config.text() ) );
		context.expect( config.at( "overrideEnvironment" ).isString() &&
							config.at( "overrideEnvironment" ).string() == env( "ORRA_CONFIG_OVERRIDES" ),
						"overrideEnvironment: " + config.at( "overrideEnvironment" ).text() );
		if ( !truthy( config.at( "overrideEnvironment" ) ) && env( "ORRA_CONFIG_ROOT" ).empty() )
			context.expect( same( config.at( "presets" ),
								  valueOf( client.tool( "search", Json::object().set( "code", "async () => spec.project.presetsOn" ) ) ) ),
							"the game's presets are not the project's" );
		context.note( "no list_changed was due, the game having run before this session began; tools/list now has " +
					  std::to_string( engine.size() ) + " engine tools with the game's own schemas" );
	} );

	liveCase( "engine tools", [&]( Context& context ) {
		const Json camera = valueOf( client.tool( "camera_get" ) );
		const Json refused = client.tool( "camera_set", json( R"({"pitch": 9})" ) );
		context.expect( failed( refused ) && has( textOf( refused ), "pitch" ), "camera_set pitch 9: " + textOf( refused ) );
		const Json extra = client.tool( "camera_set", json( R"({"nonsense": 1})" ) );
		context.expect( failed( extra ), "camera_set nonsense: " + textOf( extra ) );
		const Json covered = client.tool( "engine_status" );
		const std::string text = textOf( covered );
		context.expect( failed( covered ) && has( text, "the status tool" ) && !has( text, "not running" ), text );
		context.note( "camera_get -> yaw " + str( camera.at( "yaw" ) ) + ", pitch " + str( camera.at( "pitch" ) ) +
					  "; a bad value comes back as: " + textOf( refused ) + "; engine_status points at the status tool" );
	} );

	liveCase( "execute", [&]( Context& context ) {
		const Json samples = valueOf( client.tool( "execute", Json::object().set( "truncate", false ).set( "code", kEverything ) ) );
		context.expect( isFalse( samples.at( "engine.status" ).at( "paused" ) ) && truthy( samples.at( "player.get" ).at( "name" ) ),
						"engine.status or player.get: " + excerpt( samples.text() ) );
		const Json live = valueOf( client.tool(
			"search", Json::object().set( "truncate", false ).set( "code", "async () => ({ game: spec.game, methods: spec.methods, topics: spec.topics })" ) ) );
		context.expect( isTrue( live.at( "game" ).at( "running" ) ) && live.at( "game" ).at( "catalog" ).string() == "live" &&
							live.at( "methods" ).size() >= 20,
						"the live catalog: " + live.at( "game" ).text() );
		if ( !save.empty() ) {
			std::string text;
			prettyInto( samples, text, 0 );
			keep( context, save, "engine-samples.json", text );
			text.clear();
			prettyInto( live, text, 0 );
			keep( context, save, "engine-catalog.json", text );
		}
		Json clients = Json::array();
		for ( const Json& each : samples.at( "rpc.clients" ).at( "clients" ).items() )
			clients.push( each.at( "name" ) );
		context.note( "one script read " + std::to_string( samples.size() ) + " methods; clients attached: " + repr( clients ) );
	} );

	liveCase( "execute, pictures", [&]( Context& context ) {
		const Json shots = client.tool( "execute", Json::object().set( "timeout_seconds", 60 ).set( "code", kAngles ) );
		if ( failed( shots ) )
			throw Stop( textOf( shots ) );
		const std::vector<const Json*> images = imagesOf( shots );
		const std::string body = textOf( shots );
		const size_t console = body.find( "\n\nconsole:" );
		if ( console == std::string::npos )
			throw Stop( "the script's console is missing: " + excerpt( body ) );
		const auto told = Json::parse( std::string_view( body ).substr( 0, console ), kDepth );
		if ( !told )
			throw Stop( "the script's result is not JSON: " + excerpt( body ) );
		context.expect( images.size() == 3 && num( told.value().at( "stepped" ), "stepped" ) == 60 && has( body, "stepped 60" ), excerpt( body ) );
		bool jpeg = true;
		for ( const Json* image : images )
			jpeg = jpeg && image->at( "mimeType" ).string() == "image/jpeg";
		context.expect( jpeg, "an image is not a JPEG" );
		Json sizes = Json::array();
		for ( size_t i = 0; i < images.size(); ++i ) {
			const std::string_view data = images[i]->at( "data" ).string();
			sizes.push( static_cast<int64_t>( data.size() * 3 / 4 ) );
			if ( !save.empty() )
				keep( context, save, "execute-angle-" + std::to_string( i + 1 ) + ".jpg", fromBase64( data ) );
		}
		context.note( "paused, took 3 angles with attach, stepped exactly 60 ticks and resumed; images " + repr( sizes ) + " bytes" );
	} );

	liveCase( "execute, refusals", [&]( Context& context ) {
		const Json quit = client.tool( "execute", json( R"j({"code": "async () => orra.engine.quit()"})j" ) );
		context.expect( failed( quit ) && has( textOf( quit ), "stop tool" ) && has( textOf( quit ), "destructive" ), textOf( quit ) );
		const Json thrown =
			client.tool( "execute", json( R"({"code": "async () => { await orra.sim.pause(); await orra.camera.set({ zoom: 99 }); }"})" ) );
		context.expect( failed( thrown ) && has( textOf( thrown ), "camera.set" ) && has( textOf( thrown ), "1 call had succeeded" ), textOf( thrown ) );
		(void)client.tool( "execute", json( R"j({"code": "async () => orra.sim.resume()"})j" ) );
		const Json runaway = client.tool( "execute", json( R"({"timeout_seconds": 2, "code": "async () => { for (;;) {} }"})" ) );
		context.expect( failed( runaway ) && has( textOf( runaway ), "ran longer than 2 s" ), textOf( runaway ) );
		const Json unknown = client.tool( "execute", json( R"j({"code": "async () => orra.call('nope.method', {})"})j" ) );
		context.expect( failed( unknown ) && has( textOf( unknown ), "no method of that name" ), textOf( unknown ) );
		context.note( "a destructive method is refused and names the stop tool; a failed call reports the calls already made; a runaway "
					  "script is stopped" );
	} );

	liveCase( "capture", [&]( Context& context ) {
		const Json shot = client.tool( "capture", json( R"({"max_edge": 960})" ) );
		if ( failed( shot ) )
			throw Stop( textOf( shot ) );
		const auto parsed = Json::parse( textOf( shot ), kDepth );
		const std::vector<const Json*> pictures = imagesOf( shot );
		if ( !parsed || pictures.empty() )
			throw Stop( "capture gave no picture: " + excerpt( textOf( shot ) ) );
		const Json& info = parsed.value();
		const Json& shown = info.at( "shown" );
		context.expect( std::filesystem::exists( run.where.root / std::string( info.at( "path" ).string() ) ) &&
							std::max( num( shown.at( "width" ), "width" ), num( shown.at( "height" ), "height" ) ) == 960,
						excerpt( info.text() ) );
		if ( !save.empty() )
			keep( context, save, "capture.jpg", fromBase64( pictures.front()->at( "data" ).string() ) );
		context.note( str( info.at( "width" ) ) + "x" + str( info.at( "height" ) ) + " saved at " + str( info.at( "path" ) ) + ", shown at " +
					  str( shown.at( "width" ) ) + "x" + str( shown.at( "height" ) ) );
	} );

	// Asked only while the game holds the lock: without it, build would build and launch would start the game.
	liveCase( "build and launch", [&]( Context& context ) {
		const std::string gone = "the game stopped, and this check never builds or starts it";
		if ( !running() )
			return context.skip( gone );
		const Json blocked = client.tool( "build" );
		context.expect( failed( blocked ) && has( textOf( blocked ), "holds the shared job lock" ), textOf( blocked ) );
		if ( !running() )
			return context.skip( gone );
		const Json again = valueOf( client.tool( "launch" ) );
		context.expect( has( again.at( "note" ).string(), "already running" ), "a second launch: " + excerpt( again.text() ) );
		context.note( "build is refused while the game holds the lock, and a second launch reports the running game" );
	} );

	liveCase( "stop", [&]( Context& context ) {
		const Json stopped = client.tool( "stop" );
		context.expect( !failed( stopped ) && has( textOf( stopped ), "stopped" ), textOf( stopped ) );
		context.expect( client.waitNotification( "notifications/tools/list_changed", 15. ).has_value(), "no list_changed after the game stopped" );
		const std::vector<std::string> names = stringsOf( client.result( "tools/list" ).at( "tools" ), "name" );
		context.expect( names == staticTools(), repr( names ) );
		context.expect( isFalse( valueOf( client.tool( "status" ) ).at( "game" ).at( "running" ) ), "status says the game still runs" );
		const Json late = client.tool( "camera_get" );
		context.expect( failed( late ) && has( textOf( late ), "not running" ), textOf( late ) );
		context.note( "the game quit, list_changed arrived, the engine tools are gone and calling one says the game is not running" );
	} );

	// The original ran this first, before it launched the game; with the game running, the server refuses a test.
	liveCase( "test as a task", [&]( Context& context ) {
		if ( running() )
			return context.skip( "the game still runs and holds the shared job lock, so no test can run beside it" );
		const auto began = Clock::now();
		Json task = client.result( "tools/call", Session::call( "test", json( R"({"name": "RemoteProtocolTest"})" ) ), kWait, kTasks );
		context.expect( task.at( "resultType" ).string() == "task" && task.at( "status" ).string() == "working" && task.has( "ttlMs" ) &&
							task.at( "ttlMs" ).isNull(),
						"the task: " + excerpt( task.text() ) );
		std::vector<std::string> progress;
		Json said;
		while ( task.at( "status" ).string() == "working" ) {
			if ( seconds( began ) >= 1500 )
				throw Stop( "the test did not finish within 25 minutes" );
			std::this_thread::sleep_for( std::chrono::seconds( 2 ) );
			task = client.result( "tasks/get", Json::object().set( "taskId", task.at( "taskId" ) ), kWait, kTasks );
			if ( task.at( "resultType" ).string() != "complete" )
				throw Stop( "tasks/get: " + excerpt( task.text() ) );
			if ( !same( task.at( "statusMessage" ), said ) ) {
				said = task.at( "statusMessage" );
				char elapsed[32];
				std::snprintf( elapsed, sizeof elapsed, "%5.0f s  ", seconds( began ) );
				progress.push_back( elapsed + str( truthy( said ) ? said : task.at( "status" ) ) );
			}
		}
		context.expect( task.at( "status" ).string() == "completed" && !failed( task.at( "result" ) ), excerpt( task.text() ) );
		context.expect( has( textOf( task.at( "result" ) ), "RemoteProtocolTest: ALL PASSED" ), excerpt( textOf( task.at( "result" ) ) ) );
		const Json plain = client.tool( "job", Json::object().set( "job", task.at( "taskId" ) ) );
		context.expect( has( textOf( plain ), "succeeded" ) && has( textOf( plain ), "ALL PASSED" ), excerpt( textOf( plain ) ) );
		expectError( context, client.modern( "tasks/get", json( R"({"taskId": "nope"})" ) ), -32602, "an unknown task" );
		expectError( context,
					 client.modern( "tasks/update", Json::object().set( "taskId", task.at( "taskId" ) ).set( "inputResponses", Json::object() ) ),
					 -32602, "a task that waits for nothing" );
		context.note( "RemoteProtocolTest went through the machine lock and passed after " + wholeNumber( seconds( began ) ) +
					  " s; the job tool shows the same result" );
		for ( const std::string& line : progress )
			context.note( line );
	} );
}

// ---- the end of the modern session, and the legacy era (2025-11-25) ----

inline void closing( Run& run ) {
	section( run.report, "modern era exit", [&]( Context& context ) {
		if ( !run.client.started() )
			return context.fail( run.notStarted );
		const auto [ended, took] = run.client.close();
		context.expect( ended.exitCode == 0 && ended.terminationSignal == 0 && !ended.timedOut && took < 3,
						"exit " + std::to_string( ended.exitCode ) + " after " + pyFloat( took ) + " s" );
		context.note( "exits " + wholeNumber( took * 1000 ) + " ms after stdin closes" );
		if ( !run.client.serverErrors().empty() )
			context.note( "server stderr:\n" + run.client.serverErrors() );
	} );
}

inline void legacyEra( Run& run ) {
	section( run.report, "legacy era", [&]( Context& context ) {
		Session legacy;
		std::string why;
		if ( !legacy.start( run.where, why ) )
			throw Stop( "the server did not start: " + why );
		const Json opened = Session::need(
			"initialize",
			legacy.plain( "initialize", json( R"({"protocolVersion": "2025-11-25", "capabilities": {}, "clientInfo": {"name": "studio-checks", "version": "1"}})" ) ) );
		context.expect( opened.at( "protocolVersion" ).string() == "2025-11-25" && opened.at( "serverInfo" ).at( "name" ).string() == "orra",
						"initialize: " + excerpt( opened.text() ) );
		context.expect( isTrue( opened.at( "capabilities" ).at( "tools" ).at( "listChanged" ) ) && !opened.at( "capabilities" ).has( "extensions" ),
						"capabilities: " + opened.at( "capabilities" ).text() );
		context.expect( !opened.has( "resultType" ), "initialize gave a resultType" );
		legacy.notify( "notifications/initialized" );
		const Json pong = Session::need( "ping", legacy.plain( "ping" ) );
		context.expect( same( pong, Json::object() ), "ping: " + pong.text() );
		const Json listed = Session::need( "tools/list", legacy.plain( "tools/list" ) );
		context.expect( beginsWith( stringsOf( listed.at( "tools" ), "name" ), staticTools() ) && !listed.has( "resultType" ) && !listed.has( "ttlMs" ),
						"tools/list: " + repr( stringsOf( listed.at( "tools" ), "name" ) ) );
		const Json status = Session::need( "tools/call", legacy.plain( "tools/call", Session::call( "status", Json::object() ) ) );
		context.expect( !status.has( "resultType" ) && contains( valueOf( status ), "game" ), "status: " + excerpt( status.text() ) );
		const Json later = Session::need( "initialize", legacy.plain( "initialize", json( R"({"protocolVersion": "1999-01-01", "capabilities": {}})" ) ) );
		context.expect( later.at( "protocolVersion" ).string() == "2025-11-25", "an unknown version got " + later.at( "protocolVersion" ).text() );
		expectError( context, legacy.plain( "skills/list" ), -32602, "skills/list with no metadata" );
		const auto [ended, took] = legacy.close();
		context.expect( ended.exitCode == 0 && ended.terminationSignal == 0 && !ended.timedOut && took < 3,
						"exit " + std::to_string( ended.exitCode ) + " after " + pyFloat( took ) + " s" );
		context.note( "initialize, ping, tools/list and tools/call work without per-request metadata; exits " + wholeNumber( took * 1000 ) +
					  " ms after stdin closes" );
	} );
}

[[nodiscard]] inline TestSuiteReport suite( const Where& where ) {
	TestSuiteReport report{};
	report.suiteName = "StudioMcp";
	Session client;
	Run run( where, report, client );
	modernEra( run );
	// Whether the game is running decides whether the stopped-game checks run.
	if ( client.started() ) {
		try {
			run.gameRunning = truthy( valueOf( client.tool( "status" ) ).at( "game" ).at( "running" ) );
		} catch ( const Stop& ) {
			// The status case says what went wrong.
		}
	}
	stoppedGame( run );
	project( run );
	bench( run );
	stage( run );
	skills( run );
	dxAndProtocol( run );
	listen( run );
	liveGame( run );
	closing( run );
	legacyEra( run );
	return report;
}

} // namespace orra::studio::checks::mcp

namespace orra::studio::checks {

[[nodiscard]] inline TestSuiteReport mcpSuite( const Where& where ) { return mcp::suite( where ); }

} // namespace orra::studio::checks
