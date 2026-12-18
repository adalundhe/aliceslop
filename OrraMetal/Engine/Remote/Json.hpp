#pragma once

#include "Engine/Core/Effect.hpp"

#include <charconv>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <limits>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>
#include <xlocale.h>

namespace engine::remote {

// Wire values for the remote protocol. Config files keep their own immutable, position-tagged values in
// engine::core. A protocol has to build and write values as well as read them, so it carries its own.

struct JsonError {
	size_t offset = 0;
	std::string message;
};

class Json {
public:
	enum class Kind : uint8_t { Null, Bool, Int, Number, String, Array, Object };
	using Array = std::vector<Json>;
	using Member = std::pair<std::string, Json>;
	using Object = std::vector<Member>;

	Json() noexcept = default;
	Json( std::nullptr_t ) noexcept {}
	Json( bool value ) noexcept : storage_( value ) {}
	template <class T>
		requires( std::is_integral_v<T> && !std::is_same_v<T, bool> )
	Json( T value ) noexcept {
		if ( std::is_signed_v<T> ||
			 static_cast<uint64_t>( value ) <= static_cast<uint64_t>( std::numeric_limits<int64_t>::max() ) )
			storage_ = static_cast<int64_t>( value );
		else
			storage_ = static_cast<double>( value );
	}
	template <class T>
		requires std::is_floating_point_v<T>
	Json( T value ) noexcept : storage_( static_cast<double>( value ) ) {}
	Json( const char* value ) : storage_( std::string( value ) ) {}
	Json( std::string_view value ) : storage_( std::string( value ) ) {}
	Json( std::string value ) noexcept : storage_( std::move( value ) ) {}
	template <class T> Json( T* ) = delete;

	[[nodiscard]] static Json array() {
		Json out;
		out.storage_ = Array{};
		return out;
	}
	[[nodiscard]] static Json object() {
		Json out;
		out.storage_ = Object{};
		return out;
	}

	[[nodiscard]] Kind kind() const noexcept { return static_cast<Kind>( storage_.index() ); }
	[[nodiscard]] bool isNull() const noexcept { return kind() == Kind::Null; }
	[[nodiscard]] bool isBool() const noexcept { return kind() == Kind::Bool; }
	[[nodiscard]] bool isInt() const noexcept { return kind() == Kind::Int; }
	[[nodiscard]] bool isNumber() const noexcept { return kind() == Kind::Int || kind() == Kind::Number; }
	[[nodiscard]] bool isString() const noexcept { return kind() == Kind::String; }
	[[nodiscard]] bool isArray() const noexcept { return kind() == Kind::Array; }
	[[nodiscard]] bool isObject() const noexcept { return kind() == Kind::Object; }

	[[nodiscard]] bool boolean( bool fallback = false ) const noexcept {
		const bool* value = std::get_if<bool>( &storage_ );
		return value ? *value : fallback;
	}
	// A number with no fractional part reads as an integer, so 4.0 and 4 are the same request.
	[[nodiscard]] int64_t integer( int64_t fallback = 0 ) const noexcept {
		if ( const int64_t* value = std::get_if<int64_t>( &storage_ ) )
			return *value;
		if ( const double* value = std::get_if<double>( &storage_ ) ) {
			if ( std::isfinite( *value ) && std::floor( *value ) == *value && std::fabs( *value ) < 9.0e18 )
				return static_cast<int64_t>( *value );
		}
		return fallback;
	}
	[[nodiscard]] bool isWhole() const noexcept {
		if ( isInt() )
			return true;
		const double* value = std::get_if<double>( &storage_ );
		return value && std::isfinite( *value ) && std::floor( *value ) == *value &&
			   std::fabs( *value ) < 9.0e18;
	}
	[[nodiscard]] double number( double fallback = 0. ) const noexcept {
		if ( const int64_t* value = std::get_if<int64_t>( &storage_ ) )
			return static_cast<double>( *value );
		if ( const double* value = std::get_if<double>( &storage_ ) )
			return *value;
		return fallback;
	}
	[[nodiscard]] std::string_view string() const noexcept {
		const std::string* value = std::get_if<std::string>( &storage_ );
		return value ? std::string_view( *value ) : std::string_view();
	}
	[[nodiscard]] const Array& items() const noexcept;
	[[nodiscard]] const Object& members() const noexcept;
	[[nodiscard]] size_t size() const noexcept;

	// A missing key reads as null, so lookups chain without checks: value.at( "a" ).at( "b" ).number().
	[[nodiscard]] const Json* find( std::string_view key ) const noexcept;
	[[nodiscard]] const Json& at( std::string_view key ) const noexcept;
	[[nodiscard]] bool has( std::string_view key ) const noexcept { return find( key ) != nullptr; }

	Json& set( std::string key, Json value ) &;
	Json&& set( std::string key, Json value ) && {
		set( std::move( key ), std::move( value ) );
		return std::move( *this );
	}
	Json& push( Json value ) &;
	Json&& push( Json value ) && {
		push( std::move( value ) );
		return std::move( *this );
	}

	void write( std::string& out ) const;
	[[nodiscard]] std::string text() const {
		std::string out;
		write( out );
		return out;
	}

	[[nodiscard]] static fx::Result<Json, JsonError> parse( std::string_view text, uint32_t maxDepth = 64 );

private:
	std::variant<std::monostate, bool, int64_t, double, std::string, Array, Object> storage_;
};

inline const Json::Array& Json::items() const noexcept {
	static const Array none;
	const Array* value = std::get_if<Array>( &storage_ );
	return value ? *value : none;
}

inline const Json::Object& Json::members() const noexcept {
	static const Object none;
	const Object* value = std::get_if<Object>( &storage_ );
	return value ? *value : none;
}

inline size_t Json::size() const noexcept {
	if ( const Array* value = std::get_if<Array>( &storage_ ) )
		return value->size();
	if ( const Object* value = std::get_if<Object>( &storage_ ) )
		return value->size();
	return 0;
}

inline const Json* Json::find( std::string_view key ) const noexcept {
	if ( const Object* value = std::get_if<Object>( &storage_ ) ) {
		for ( const Member& member : *value ) {
			if ( member.first == key )
				return &member.second;
		}
	}
	return nullptr;
}

inline const Json& Json::at( std::string_view key ) const noexcept {
	static const Json none;
	const Json* value = find( key );
	return value ? *value : none;
}

inline Json& Json::set( std::string key, Json value ) & {
	if ( !isObject() )
		storage_ = Object{};
	Object& object = std::get<Object>( storage_ );
	for ( Member& member : object ) {
		if ( member.first == key ) {
			member.second = std::move( value );
			return *this;
		}
	}
	object.emplace_back( std::move( key ), std::move( value ) );
	return *this;
}

inline Json& Json::push( Json value ) & {
	if ( !isArray() )
		storage_ = Array{};
	std::get<Array>( storage_ ).push_back( std::move( value ) );
	return *this;
}

namespace detail {

inline void writeJsonString( std::string_view text, std::string& out ) {
	static constexpr char hex[] = "0123456789abcdef";
	out.push_back( '"' );
	for ( const char raw : text ) {
		const unsigned char c = static_cast<unsigned char>( raw );
		switch ( c ) {
			case '"':
				out += "\\\"";
				break;
			case '\\':
				out += "\\\\";
				break;
			case '\n':
				out += "\\n";
				break;
			case '\r':
				out += "\\r";
				break;
			case '\t':
				out += "\\t";
				break;
			default:
				if ( c < 0x20 ) {
					out += "\\u00";
					out.push_back( hex[c >> 4] );
					out.push_back( hex[c & 0xf] );
				} else {
					out.push_back( raw );
				}
		}
	}
	out.push_back( '"' );
}

class JsonParser {
public:
	JsonParser( std::string_view text, uint32_t maxDepth ) : text_( text ), maxDepth_( maxDepth ) {}

	[[nodiscard]] fx::Result<Json, JsonError> document() {
		Json value;
		if ( !parseValue( value, 0 ) )
			return fx::Result<Json, JsonError>::failure( std::move( error_ ) );
		skipSpace();
		if ( at_ != text_.size() ) {
			fail( "unexpected text after the value" );
			return fx::Result<Json, JsonError>::failure( std::move( error_ ) );
		}
		return fx::Result<Json, JsonError>::success( std::move( value ) );
	}

private:
	bool fail( const char* message ) {
		if ( error_.message.empty() ) {
			error_.offset = at_;
			error_.message = message;
		}
		return false;
	}

	void skipSpace() noexcept {
		while ( at_ < text_.size() ) {
			const char c = text_[at_];
			if ( c != ' ' && c != '\t' && c != '\n' && c != '\r' )
				break;
			++at_;
		}
	}

	bool literal( std::string_view word ) {
		if ( text_.substr( at_, word.size() ) != word )
			return fail( "unknown literal" );
		at_ += word.size();
		return true;
	}

	bool parseValue( Json& out, uint32_t depth ) {
		skipSpace();
		if ( at_ >= text_.size() )
			return fail( "unexpected end of text" );
		const char c = text_[at_];
		if ( c == '{' )
			return parseObject( out, depth );
		if ( c == '[' )
			return parseArray( out, depth );
		if ( c == '"' ) {
			std::string value;
			if ( !parseString( value ) )
				return false;
			out = Json( std::move( value ) );
			return true;
		}
		if ( c == 't' ) {
			out = Json( true );
			return literal( "true" );
		}
		if ( c == 'f' ) {
			out = Json( false );
			return literal( "false" );
		}
		if ( c == 'n' ) {
			out = Json();
			return literal( "null" );
		}
		return parseNumber( out );
	}

	bool parseObject( Json& out, uint32_t depth ) {
		if ( depth >= maxDepth_ )
			return fail( "value is nested too deeply" );
		++at_;
		out = Json::object();
		skipSpace();
		if ( at_ < text_.size() && text_[at_] == '}' ) {
			++at_;
			return true;
		}
		for ( ;; ) {
			skipSpace();
			if ( at_ >= text_.size() || text_[at_] != '"' )
				return fail( "expected a member name" );
			std::string key;
			if ( !parseString( key ) )
				return false;
			skipSpace();
			if ( at_ >= text_.size() || text_[at_] != ':' )
				return fail( "expected ':' after a member name" );
			++at_;
			Json value;
			if ( !parseValue( value, depth + 1 ) )
				return false;
			out.set( std::move( key ), std::move( value ) );
			skipSpace();
			if ( at_ >= text_.size() )
				return fail( "unexpected end of text in an object" );
			if ( text_[at_] == ',' ) {
				++at_;
				continue;
			}
			if ( text_[at_] == '}' ) {
				++at_;
				return true;
			}
			return fail( "expected ',' or '}' in an object" );
		}
	}

	bool parseArray( Json& out, uint32_t depth ) {
		if ( depth >= maxDepth_ )
			return fail( "value is nested too deeply" );
		++at_;
		out = Json::array();
		skipSpace();
		if ( at_ < text_.size() && text_[at_] == ']' ) {
			++at_;
			return true;
		}
		for ( ;; ) {
			Json value;
			if ( !parseValue( value, depth + 1 ) )
				return false;
			out.push( std::move( value ) );
			skipSpace();
			if ( at_ >= text_.size() )
				return fail( "unexpected end of text in an array" );
			if ( text_[at_] == ',' ) {
				++at_;
				continue;
			}
			if ( text_[at_] == ']' ) {
				++at_;
				return true;
			}
			return fail( "expected ',' or ']' in an array" );
		}
	}

	bool hex4( uint32_t& out ) {
		if ( at_ + 4 > text_.size() )
			return fail( "incomplete \\u escape" );
		uint32_t value = 0;
		for ( int i = 0; i < 4; ++i ) {
			const char c = text_[at_ + static_cast<size_t>( i )];
			uint32_t digit = 0;
			if ( c >= '0' && c <= '9' )
				digit = static_cast<uint32_t>( c - '0' );
			else if ( c >= 'a' && c <= 'f' )
				digit = static_cast<uint32_t>( c - 'a' ) + 10u;
			else if ( c >= 'A' && c <= 'F' )
				digit = static_cast<uint32_t>( c - 'A' ) + 10u;
			else
				return fail( "invalid \\u escape" );
			value = value * 16u + digit;
		}
		at_ += 4;
		out = value;
		return true;
	}

	static void appendUtf8( uint32_t code, std::string& out ) {
		if ( code < 0x80u ) {
			out.push_back( static_cast<char>( code ) );
		} else if ( code < 0x800u ) {
			out.push_back( static_cast<char>( 0xc0u | ( code >> 6 ) ) );
			out.push_back( static_cast<char>( 0x80u | ( code & 0x3fu ) ) );
		} else if ( code < 0x10000u ) {
			out.push_back( static_cast<char>( 0xe0u | ( code >> 12 ) ) );
			out.push_back( static_cast<char>( 0x80u | ( ( code >> 6 ) & 0x3fu ) ) );
			out.push_back( static_cast<char>( 0x80u | ( code & 0x3fu ) ) );
		} else {
			out.push_back( static_cast<char>( 0xf0u | ( code >> 18 ) ) );
			out.push_back( static_cast<char>( 0x80u | ( ( code >> 12 ) & 0x3fu ) ) );
			out.push_back( static_cast<char>( 0x80u | ( ( code >> 6 ) & 0x3fu ) ) );
			out.push_back( static_cast<char>( 0x80u | ( code & 0x3fu ) ) );
		}
	}

	// Copies one UTF-8 sequence, rejecting overlong forms, surrogates and values past U+10FFFF.
	bool copyUtf8( std::string& out ) {
		const unsigned char lead = static_cast<unsigned char>( text_[at_] );
		size_t length = 0;
		uint32_t code = 0;
		uint32_t least = 0;
		if ( lead < 0x80u ) {
			out.push_back( text_[at_++] );
			return true;
		}
		if ( ( lead & 0xe0u ) == 0xc0u ) {
			length = 2;
			code = lead & 0x1fu;
			least = 0x80u;
		} else if ( ( lead & 0xf0u ) == 0xe0u ) {
			length = 3;
			code = lead & 0x0fu;
			least = 0x800u;
		} else if ( ( lead & 0xf8u ) == 0xf0u ) {
			length = 4;
			code = lead & 0x07u;
			least = 0x10000u;
		} else {
			return fail( "invalid UTF-8 in a string" );
		}
		if ( at_ + length > text_.size() )
			return fail( "invalid UTF-8 in a string" );
		for ( size_t i = 1; i < length; ++i ) {
			const unsigned char next = static_cast<unsigned char>( text_[at_ + i] );
			if ( ( next & 0xc0u ) != 0x80u )
				return fail( "invalid UTF-8 in a string" );
			code = ( code << 6 ) | ( next & 0x3fu );
		}
		if ( code < least || code > 0x10ffffu || ( code >= 0xd800u && code <= 0xdfffu ) )
			return fail( "invalid UTF-8 in a string" );
		out.append( text_.substr( at_, length ) );
		at_ += length;
		return true;
	}

	bool parseString( std::string& out ) {
		++at_;
		for ( ;; ) {
			if ( at_ >= text_.size() )
				return fail( "unterminated string" );
			const unsigned char c = static_cast<unsigned char>( text_[at_] );
			if ( c == '"' ) {
				++at_;
				return true;
			}
			if ( c < 0x20u )
				return fail( "control character in a string" );
			if ( c != '\\' ) {
				if ( !copyUtf8( out ) )
					return false;
				continue;
			}
			if ( ++at_ >= text_.size() )
				return fail( "unterminated escape" );
			const char escape = text_[at_++];
			switch ( escape ) {
				case '"':
					out.push_back( '"' );
					break;
				case '\\':
					out.push_back( '\\' );
					break;
				case '/':
					out.push_back( '/' );
					break;
				case 'b':
					out.push_back( '\b' );
					break;
				case 'f':
					out.push_back( '\f' );
					break;
				case 'n':
					out.push_back( '\n' );
					break;
				case 'r':
					out.push_back( '\r' );
					break;
				case 't':
					out.push_back( '\t' );
					break;
				case 'u': {
					uint32_t code = 0;
					if ( !hex4( code ) )
						return false;
					if ( code >= 0xd800u && code <= 0xdbffu ) {
						uint32_t low = 0;
						if ( at_ + 2 > text_.size() || text_[at_] != '\\' || text_[at_ + 1] != 'u' )
							return fail( "unpaired surrogate in a string" );
						at_ += 2;
						if ( !hex4( low ) )
							return false;
						if ( low < 0xdc00u || low > 0xdfffu )
							return fail( "unpaired surrogate in a string" );
						code = 0x10000u + ( ( code - 0xd800u ) << 10 ) + ( low - 0xdc00u );
					} else if ( code >= 0xdc00u && code <= 0xdfffu ) {
						return fail( "unpaired surrogate in a string" );
					}
					appendUtf8( code, out );
					break;
				}
				default:
					--at_;
					return fail( "unknown escape in a string" );
			}
		}
	}

	bool parseNumber( Json& out ) {
		const size_t start = at_;
		bool whole = true;
		if ( at_ < text_.size() && text_[at_] == '-' )
			++at_;
		if ( at_ >= text_.size() || text_[at_] < '0' || text_[at_] > '9' ) {
			at_ = start;
			return fail( "unexpected character" );
		}
		if ( text_[at_] == '0' ) {
			++at_;
		} else {
			while ( at_ < text_.size() && text_[at_] >= '0' && text_[at_] <= '9' )
				++at_;
		}
		if ( at_ < text_.size() && text_[at_] == '.' ) {
			whole = false;
			++at_;
			if ( at_ >= text_.size() || text_[at_] < '0' || text_[at_] > '9' )
				return fail( "expected digits after the decimal point" );
			while ( at_ < text_.size() && text_[at_] >= '0' && text_[at_] <= '9' )
				++at_;
		}
		if ( at_ < text_.size() && ( text_[at_] == 'e' || text_[at_] == 'E' ) ) {
			whole = false;
			++at_;
			if ( at_ < text_.size() && ( text_[at_] == '+' || text_[at_] == '-' ) )
				++at_;
			if ( at_ >= text_.size() || text_[at_] < '0' || text_[at_] > '9' )
				return fail( "expected digits in the exponent" );
			while ( at_ < text_.size() && text_[at_] >= '0' && text_[at_] <= '9' )
				++at_;
		}
		const std::string_view token = text_.substr( start, at_ - start );
		if ( whole ) {
			int64_t value = 0;
			const auto [end, code] = std::from_chars( token.data(), token.data() + token.size(), value );
			if ( code == std::errc() && end == token.data() + token.size() ) {
				out = Json( value );
				return true;
			}
		}
		const std::string copy( token );
		char* end = nullptr;
		const double value = strtod_l( copy.c_str(), &end, nullptr );
		if ( end != copy.c_str() + copy.size() || !std::isfinite( value ) ) {
			at_ = start;
			return fail( "number is out of range" );
		}
		out = Json( value );
		return true;
	}

	std::string_view text_;
	uint32_t maxDepth_;
	size_t at_ = 0;
	JsonError error_;
};

} // namespace detail

inline void Json::write( std::string& out ) const {
	switch ( kind() ) {
		case Kind::Null:
			out += "null";
			break;
		case Kind::Bool:
			out += std::get<bool>( storage_ ) ? "true" : "false";
			break;
		case Kind::Int: {
			char buffer[24];
			const auto [end, code] =
				std::to_chars( buffer, buffer + sizeof buffer, std::get<int64_t>( storage_ ) );
			(void)code;
			out.append( buffer, end );
			break;
		}
		case Kind::Number: {
			const double value = std::get<double>( storage_ );
			if ( !std::isfinite( value ) ) {
				out += "null";
				break;
			}
			char buffer[40];
			const auto [end, code] = std::to_chars( buffer, buffer + sizeof buffer, value );
			(void)code;
			out.append( buffer, end );
			break;
		}
		case Kind::String:
			detail::writeJsonString( std::get<std::string>( storage_ ), out );
			break;
		case Kind::Array: {
			out.push_back( '[' );
			bool first = true;
			for ( const Json& item : std::get<Array>( storage_ ) ) {
				if ( !first )
					out.push_back( ',' );
				first = false;
				item.write( out );
			}
			out.push_back( ']' );
			break;
		}
		case Kind::Object: {
			out.push_back( '{' );
			bool first = true;
			for ( const Member& member : std::get<Object>( storage_ ) ) {
				if ( !first )
					out.push_back( ',' );
				first = false;
				detail::writeJsonString( member.first, out );
				out.push_back( ':' );
				member.second.write( out );
			}
			out.push_back( '}' );
			break;
		}
	}
}

inline fx::Result<Json, JsonError> Json::parse( std::string_view text, uint32_t maxDepth ) {
	return detail::JsonParser( text, maxDepth ).document();
}

} // namespace engine::remote
