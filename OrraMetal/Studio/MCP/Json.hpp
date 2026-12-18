#pragma once

#include <algorithm>
#include <array>
#include <cerrno>
#include <charconv>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <initializer_list>
#include <limits>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace orra::mcp {

class Json;

struct JsonParseError : std::runtime_error {
	size_t offset = 0;
	JsonParseError( size_t off, const std::string& msg )
		: std::runtime_error( "invalid JSON at byte " + std::to_string( off ) + ": " + msg )
		, offset( off ) {}
};

// Insertion-order-preserving JSON object so serialization is 100% deterministic.
class JsonObject {
public:
	struct Member {
		std::string key;
		std::unique_ptr<Json> valPtr;

		Member( std::string k, Json v );
		Member( const Member& other );
		Member& operator=( const Member& other );
		Member( Member&& ) noexcept;
		Member& operator=( Member&& ) noexcept;
		~Member();

		[[nodiscard]] const Json& value() const noexcept;
		[[nodiscard]] Json& value() noexcept;
	};

private:
	std::vector<Member> members_;

public:
	JsonObject() = default;

	[[nodiscard]] bool empty() const noexcept { return members_.empty(); }
	[[nodiscard]] size_t size() const noexcept { return members_.size(); }
	[[nodiscard]] const std::vector<Member>& members() const noexcept { return members_; }
	[[nodiscard]] std::vector<Member>& members() noexcept { return members_; }

	[[nodiscard]] std::vector<std::string> keys() const {
		std::vector<std::string> out;
		out.reserve( members_.size() );
		for ( const auto& m : members_ ) out.push_back( m.key );
		return out;
	}

	[[nodiscard]] bool contains( std::string_view key ) const noexcept {
		return findPtr( key ) != nullptr;
	}

	[[nodiscard]] const Json* findPtr( std::string_view key ) const noexcept {
		for ( const auto& m : members_ ) {
			if ( m.key == key ) return m.valPtr.get();
		}
		return nullptr;
	}

	[[nodiscard]] Json* findPtr( std::string_view key ) noexcept {
		for ( auto& m : members_ ) {
			if ( m.key == key ) return m.valPtr.get();
		}
		return nullptr;
	}

	void set( std::string key, Json value );
	bool erase( std::string_view key );

	Json& operator[]( const std::string& key );
	const Json& atOrNull( std::string_view key ) const noexcept;

	[[nodiscard]] bool operator==( const JsonObject& other ) const noexcept;
	[[nodiscard]] bool operator!=( const JsonObject& other ) const noexcept { return !( *this == other ); }
};

class Json {
public:
	enum class Kind : uint8_t {
		Null = 0,
		Bool,
		Int64,
		Double,
		String,
		Array,
		Object,
	};

private:
	Kind kind_ = Kind::Null;
	bool bool_ = false;
	int64_t int_ = 0;
	double double_ = 0.0;
	std::string string_{};
	std::vector<Json> array_{};
	JsonObject object_{};

public:
	Json() = default;
	Json( std::nullptr_t ) : kind_( Kind::Null ) {}
	Json( bool v ) : kind_( Kind::Bool ), bool_( v ) {}
	Json( int v ) : kind_( Kind::Int64 ), int_( static_cast<int64_t>( v ) ) {}
	Json( unsigned int v ) : kind_( Kind::Int64 ), int_( static_cast<int64_t>( v ) ) {}
	Json( int64_t v ) : kind_( Kind::Int64 ), int_( v ) {}
	Json( size_t v ) : kind_( Kind::Int64 ), int_( static_cast<int64_t>( v ) ) {}
	Json( double v ) {
		if ( std::isfinite( v ) ) {
			kind_ = Kind::Double;
			double_ = v;
		} else {
			kind_ = Kind::Null;
		}
	}
	Json( const char* s ) : kind_( Kind::String ), string_( s ? s : "" ) {}
	Json( std::string s ) : kind_( Kind::String ), string_( std::move( s ) ) {}
	Json( std::vector<Json> arr ) : kind_( Kind::Array ), array_( std::move( arr ) ) {}
	Json( JsonObject obj ) : kind_( Kind::Object ), object_( std::move( obj ) ) {}

	[[nodiscard]] static Json null() noexcept { return Json(); }
	[[nodiscard]] static Json boolean( bool v ) noexcept { return Json( v ); }
	[[nodiscard]] static Json integer( int64_t v ) noexcept { return Json( v ); }
	[[nodiscard]] static Json number( double v ) noexcept { return Json( v ); }
	[[nodiscard]] static Json string( std::string s ) { return Json( std::move( s ) ); }
	[[nodiscard]] static Json array( std::vector<Json> items = {} ) { return Json( std::move( items ) ); }
	[[nodiscard]] static Json stringArray( const std::vector<std::string>& items ) {
		std::vector<Json> out;
		out.reserve( items.size() );
		for ( const auto& s : items ) out.emplace_back( s );
		return Json( std::move( out ) );
	}
	[[nodiscard]] static Json object( JsonObject obj = {} ) { return Json( std::move( obj ) ); }
	[[nodiscard]] static Json pairs( std::initializer_list<std::pair<std::string, Json>> list );

	[[nodiscard]] Kind kind() const noexcept { return kind_; }
	[[nodiscard]] bool isNull() const noexcept { return kind_ == Kind::Null; }
	[[nodiscard]] bool isBool() const noexcept { return kind_ == Kind::Bool; }
	[[nodiscard]] bool isInt() const noexcept { return kind_ == Kind::Int64; }
	[[nodiscard]] bool isDouble() const noexcept { return kind_ == Kind::Double; }
	[[nodiscard]] bool isNumber() const noexcept { return kind_ == Kind::Int64 || kind_ == Kind::Double; }
	[[nodiscard]] bool isString() const noexcept { return kind_ == Kind::String; }
	[[nodiscard]] bool isArray() const noexcept { return kind_ == Kind::Array; }
	[[nodiscard]] bool isObject() const noexcept { return kind_ == Kind::Object; }

	[[nodiscard]] std::optional<bool> boolValue() const noexcept {
		if ( kind_ == Kind::Bool ) return bool_;
		return std::nullopt;
	}

	// Whole doubles read as integers too, matching OrraKit/JSON.swift (4.0 == 4).
	[[nodiscard]] std::optional<int64_t> intValue() const noexcept {
		if ( kind_ == Kind::Int64 ) return int_;
		if ( kind_ == Kind::Double && std::isfinite( double_ ) && std::trunc( double_ ) == double_ &&
			 std::abs( double_ ) < 9.0e18 ) {
			return static_cast<int64_t>( double_ );
		}
		return std::nullopt;
	}

	[[nodiscard]] std::optional<double> doubleValue() const noexcept {
		if ( kind_ == Kind::Int64 ) return static_cast<double>( int_ );
		if ( kind_ == Kind::Double ) return double_;
		return std::nullopt;
	}

	[[nodiscard]] std::optional<std::string> stringValue() const {
		if ( kind_ == Kind::String ) return string_;
		return std::nullopt;
	}

	[[nodiscard]] const std::string* stringPtr() const noexcept {
		return kind_ == Kind::String ? &string_ : nullptr;
	}

	[[nodiscard]] const std::vector<Json>* arrayPtr() const noexcept {
		return kind_ == Kind::Array ? &array_ : nullptr;
	}

	[[nodiscard]] std::vector<Json>* arrayPtr() noexcept {
		return kind_ == Kind::Array ? &array_ : nullptr;
	}

	[[nodiscard]] const JsonObject* objectPtr() const noexcept {
		return kind_ == Kind::Object ? &object_ : nullptr;
	}

	[[nodiscard]] JsonObject* objectPtr() noexcept {
		return kind_ == Kind::Object ? &object_ : nullptr;
	}

	[[nodiscard]] const Json& operator[]( std::string_view key ) const noexcept {
		static const Json kNull{};
		if ( kind_ != Kind::Object ) return kNull;
		return object_.atOrNull( key );
	}

	[[nodiscard]] const Json& operator[]( size_t index ) const noexcept {
		static const Json kNull{};
		if ( kind_ != Kind::Array || index >= array_.size() ) return kNull;
		return array_[index];
	}

	[[nodiscard]] const Json& operator[]( int index ) const noexcept {
		static const Json kNull{};
		if ( index < 0 ) return kNull;
		return ( *this )[static_cast<size_t>( index )];
	}

	[[nodiscard]] bool operator==( const Json& other ) const noexcept {
		if ( kind_ != other.kind_ ) return false;
		switch ( kind_ ) {
			case Kind::Null: return true;
			case Kind::Bool: return bool_ == other.bool_;
			case Kind::Int64: return int_ == other.int_;
			case Kind::Double: return double_ == other.double_;
			case Kind::String: return string_ == other.string_;
			case Kind::Array: return array_ == other.array_;
			case Kind::Object: return object_ == other.object_;
		}
		return false;
	}
	[[nodiscard]] bool operator!=( const Json& other ) const noexcept { return !( *this == other ); }

	[[nodiscard]] std::string serialize() const {
		std::string out;
		out.reserve( 128 );
		writeTo( out, nullptr, 0 );
		return out;
	}

	[[nodiscard]] std::string pretty() const {
		std::string out;
		out.reserve( 256 );
		writeTo( out, "  ", 0 );
		return out;
	}

	static void writeEscapedString( std::string_view s, std::string& out ) {
		out.push_back( '"' );
		for ( unsigned char c : s ) {
			switch ( c ) {
				case '"': out.append( "\\\"" ); break;
				case '\\': out.append( "\\\\" ); break;
				case '\b': out.append( "\\b" ); break;
				case '\f': out.append( "\\f" ); break;
				case '\n': out.append( "\\n" ); break;
				case '\r': out.append( "\\r" ); break;
				case '\t': out.append( "\\t" ); break;
				default:
					if ( c < 0x20 ) {
						char buf[8];
						std::snprintf( buf, sizeof( buf ), "\\u%04x", static_cast<unsigned int>( c ) );
						out.append( buf );
					} else {
						out.push_back( static_cast<char>( c ) );
					}
					break;
			}
		}
		out.push_back( '"' );
	}

	static void formatDouble( double v, std::string& out ) {
		if ( !std::isfinite( v ) ) {
			out.append( "null" );
			return;
		}
		if ( v == 0.0 ) {
			out.push_back( '0' );
			return;
		}
		if ( std::trunc( v ) == v && std::abs( v ) < 1.0e15 ) {
			out.append( std::to_string( static_cast<int64_t>( v ) ) );
			return;
		}
		char buf[64];
		std::snprintf( buf, sizeof( buf ), "%.15g", v );
		char* end = nullptr;
		double back = std::strtod( buf, &end );
		if ( back != v ) {
			std::snprintf( buf, sizeof( buf ), "%.17g", v );
		}
		out.append( buf );
	}

private:
	static void writeIndent( std::string& out, const char* indent, int depth ) {
		if ( !indent ) return;
		out.push_back( '\n' );
		for ( int i = 0; i < depth; ++i ) out.append( indent );
	}

	void writeTo( std::string& out, const char* indent, int depth ) const {
		switch ( kind_ ) {
			case Kind::Null:
				out.append( "null" );
				return;
			case Kind::Bool:
				out.append( bool_ ? "true" : "false" );
				return;
			case Kind::Int64:
				out.append( std::to_string( int_ ) );
				return;
			case Kind::Double:
				formatDouble( double_, out );
				return;
			case Kind::String:
				writeEscapedString( string_, out );
				return;
			case Kind::Array:
				if ( array_.empty() ) {
					out.append( "[]" );
					return;
				}
				out.push_back( '[' );
				for ( size_t i = 0; i < array_.size(); ++i ) {
					if ( i > 0 ) out.push_back( ',' );
					writeIndent( out, indent, depth + 1 );
					array_[i].writeTo( out, indent, depth + 1 );
				}
				writeIndent( out, indent, depth );
				out.push_back( ']' );
				return;
			case Kind::Object:
				if ( object_.empty() ) {
					out.append( "{}" );
					return;
				}
				out.push_back( '{' );
				const auto& members = object_.members();
				for ( size_t i = 0; i < members.size(); ++i ) {
					if ( i > 0 ) out.push_back( ',' );
					writeIndent( out, indent, depth + 1 );
					writeEscapedString( members[i].key, out );
					out.append( indent ? ": " : ":" );
					members[i].value().writeTo( out, indent, depth + 1 );
				}
				writeIndent( out, indent, depth );
				out.push_back( '}' );
				return;
		}
	}

	struct Parser {
		const unsigned char* data = nullptr;
		size_t size = 0;
		size_t at = 0;

		[[noreturn]] void fail( const std::string& msg ) const {
			throw JsonParseError( at, msg );
		}

		void skipSpace() noexcept {
			while ( at < size ) {
				unsigned char c = data[at];
				if ( c == ' ' || c == '\t' || c == '\n' || c == '\r' ) {
					++at;
				} else {
					break;
				}
			}
		}

		Json parseLiteral( std::string_view word, Json val ) {
			if ( at + word.size() > size || std::memcmp( data + at, word.data(), word.size() ) != 0 ) {
				fail( "unknown literal" );
			}
			at += word.size();
			return val;
		}

		uint32_t parseHex4() {
			if ( at + 4 > size ) fail( "incomplete \\u escape" );
			uint32_t code = 0;
			for ( int i = 0; i < 4; ++i ) {
				unsigned char c = data[at++];
				uint32_t digit = 0;
				if ( c >= '0' && c <= '9' ) digit = static_cast<uint32_t>( c - '0' );
				else if ( c >= 'a' && c <= 'f' ) digit = static_cast<uint32_t>( c - 'a' ) + 10u;
				else if ( c >= 'A' && c <= 'F' ) digit = static_cast<uint32_t>( c - 'A' ) + 10u;
				else fail( "invalid \\u escape" );
				code = ( code << 4u ) | digit;
			}
			return code;
		}

		static void appendUtf8( uint32_t cp, std::string& out ) {
			if ( cp <= 0x7Fu ) {
				out.push_back( static_cast<char>( cp ) );
			} else if ( cp <= 0x7FFu ) {
				out.push_back( static_cast<char>( 0xC0u | ( cp >> 6u ) ) );
				out.push_back( static_cast<char>( 0x80u | ( cp & 0x3Fu ) ) );
			} else if ( cp <= 0xFFFFu ) {
				out.push_back( static_cast<char>( 0xE0u | ( cp >> 12u ) ) );
				out.push_back( static_cast<char>( 0x80u | ( ( cp >> 6u ) & 0x3Fu ) ) );
				out.push_back( static_cast<char>( 0x80u | ( cp & 0x3Fu ) ) );
			} else {
				out.push_back( static_cast<char>( 0xF0u | ( cp >> 18u ) ) );
				out.push_back( static_cast<char>( 0x80u | ( ( cp >> 12u ) & 0x3Fu ) ) );
				out.push_back( static_cast<char>( 0x80u | ( ( cp >> 6u ) & 0x3Fu ) ) );
				out.push_back( static_cast<char>( 0x80u | ( cp & 0x3Fu ) ) );
			}
		}

		static bool isValidUtf8( std::string_view s ) noexcept {
			size_t i = 0;
			const size_t n = s.size();
			while ( i < n ) {
				unsigned char b0 = static_cast<unsigned char>( s[i] );
				if ( b0 < 0x80u ) {
					++i;
				} else if ( ( b0 & 0xE0u ) == 0xC0u ) {
					if ( i + 1 >= n ) return false;
					unsigned char b1 = static_cast<unsigned char>( s[i + 1] );
					if ( ( b1 & 0xC0u ) != 0x80u ) return false;
					uint32_t cp = ( static_cast<uint32_t>( b0 & 0x1Fu ) << 6u ) | ( b1 & 0x3Fu );
					if ( cp < 0x80u ) return false;
					i += 2;
				} else if ( ( b0 & 0xF0u ) == 0xE0u ) {
					if ( i + 2 >= n ) return false;
					unsigned char b1 = static_cast<unsigned char>( s[i + 1] );
					unsigned char b2 = static_cast<unsigned char>( s[i + 2] );
					if ( ( b1 & 0xC0u ) != 0x80u || ( b2 & 0xC0u ) != 0x80u ) return false;
					uint32_t cp = ( static_cast<uint32_t>( b0 & 0x0Fu ) << 12u ) |
								  ( static_cast<uint32_t>( b1 & 0x3Fu ) << 6u ) |
								  ( b2 & 0x3Fu );
					if ( cp < 0x800u || ( cp >= 0xD800u && cp <= 0xDFFFu ) ) return false;
					i += 3;
				} else if ( ( b0 & 0xF8u ) == 0xF0u ) {
					if ( i + 3 >= n ) return false;
					unsigned char b1 = static_cast<unsigned char>( s[i + 1] );
					unsigned char b2 = static_cast<unsigned char>( s[i + 2] );
					unsigned char b3 = static_cast<unsigned char>( s[i + 3] );
					if ( ( b1 & 0xC0u ) != 0x80u || ( b2 & 0xC0u ) != 0x80u || ( b3 & 0xC0u ) != 0x80u ) return false;
					uint32_t cp = ( static_cast<uint32_t>( b0 & 0x07u ) << 18u ) |
								  ( static_cast<uint32_t>( b1 & 0x3Fu ) << 12u ) |
								  ( static_cast<uint32_t>( b2 & 0x3Fu ) << 6u ) |
								  ( b3 & 0x3Fu );
					if ( cp < 0x10000u || cp > 0x10FFFFu ) return false;
					i += 4;
				} else {
					return false;
				}
			}
			return true;
		}

		std::string parseString() {
			++at; // skip '"'
			std::string out;
			while ( true ) {
				if ( at >= size ) fail( "unterminated string" );
				unsigned char c = data[at];
				if ( c == '"' ) {
					++at;
					if ( !isValidUtf8( out ) ) fail( "invalid UTF-8 in a string" );
					return out;
				}
				if ( c < 0x20u ) fail( "control character in a string" );
				if ( c != '\\' ) {
					out.push_back( static_cast<char>( c ) );
					++at;
					continue;
				}
				++at;
				if ( at >= size ) fail( "unterminated escape" );
				unsigned char esc = data[at++];
				switch ( esc ) {
					case '"': out.push_back( '"' ); break;
					case '\\': out.push_back( '\\' ); break;
					case '/': out.push_back( '/' ); break;
					case 'b': out.push_back( '\b' ); break;
					case 'f': out.push_back( '\f' ); break;
					case 'n': out.push_back( '\n' ); break;
					case 'r': out.push_back( '\r' ); break;
					case 't': out.push_back( '\t' ); break;
					case 'u': {
						uint32_t code = parseHex4();
						if ( code >= 0xD800u && code <= 0xDBFFu ) {
							if ( at + 2 > size || data[at] != '\\' || data[at + 1] != 'u' ) {
								fail( "unpaired surrogate in a string" );
							}
							at += 2;
							uint32_t low = parseHex4();
							if ( low < 0xDC00u || low > 0xDFFFu ) fail( "unpaired surrogate in a string" );
							code = 0x10000u + ( ( code - 0xD800u ) << 10u ) + ( low - 0xDC00u );
						} else if ( code >= 0xDC00u && code <= 0xDFFFu ) {
							fail( "unpaired surrogate in a string" );
						}
						appendUtf8( code, out );
						break;
					}
					default:
						fail( "unknown escape in a string" );
				}
			}
		}

		bool isDigit( size_t idx ) const noexcept {
			return idx < size && data[idx] >= '0' && data[idx] <= '9';
		}

		Json parseNumber() {
			const size_t start = at;
			bool whole = true;
			if ( at < size && data[at] == '-' ) ++at;
			if ( !isDigit( at ) ) {
				at = start;
				fail( "unexpected character" );
			}
			if ( data[at] == '0' ) {
				++at;
			} else {
				while ( isDigit( at ) ) ++at;
			}
			if ( at < size && data[at] == '.' ) {
				whole = false;
				++at;
				if ( !isDigit( at ) ) fail( "expected digits after the decimal point" );
				while ( isDigit( at ) ) ++at;
			}
			if ( at < size && ( data[at] == 'e' || data[at] == 'E' ) ) {
				whole = false;
				++at;
				if ( at < size && ( data[at] == '+' || data[at] == '-' ) ) ++at;
				if ( !isDigit( at ) ) fail( "expected digits in the exponent" );
				while ( isDigit( at ) ) ++at;
			}
			std::string token( reinterpret_cast<const char*>( data + start ), at - start );
			if ( whole ) {
				int64_t val = 0;
				const char* first = token.data();
				const char* last = first + token.size();
				auto [ptr, ec] = std::from_chars( first, last, val );
				if ( ec == std::errc() && ptr == last ) {
					return Json::integer( val );
				}
			}
			errno = 0;
			char* endPtr = nullptr;
			double d = std::strtod( token.c_str(), &endPtr );
			if ( endPtr != token.c_str() + token.size() || !std::isfinite( d ) || errno == ERANGE ) {
				// Allow normal subnormal underflow to 0.0 when finite, reject overflow (HUGE_VAL / inf).
				if ( !std::isfinite( d ) || std::abs( d ) >= std::numeric_limits<double>::max() ) {
					at = start;
					fail( "number is out of range" );
				}
			}
			if ( !std::isfinite( d ) ) {
				at = start;
				fail( "number is out of range" );
			}
			return Json::number( d );
		}

		Json parseValue( int depth ) {
			skipSpace();
			if ( at >= size ) fail( "unexpected end of text" );
			if ( depth >= 128 ) fail( "value is nested too deeply" );
			switch ( data[at] ) {
				case '{': {
					++at;
					JsonObject obj;
					skipSpace();
					if ( at < size && data[at] == '}' ) {
						++at;
						return Json::object( std::move( obj ) );
					}
					while ( true ) {
						skipSpace();
						if ( at >= size || data[at] != '"' ) fail( "expected a member name" );
						std::string key = parseString();
						skipSpace();
						if ( at >= size || data[at] != ':' ) fail( "expected ':' after a member name" );
						++at;
						obj.set( std::move( key ), parseValue( depth + 1 ) );
						skipSpace();
						if ( at >= size ) fail( "unexpected end of text in an object" );
						if ( data[at] == ',' ) {
							++at;
							continue;
						}
						if ( data[at] == '}' ) {
							++at;
							return Json::object( std::move( obj ) );
						}
						fail( "expected ',' or '}' in an object" );
					}
				}
				case '[': {
					++at;
					std::vector<Json> items;
					skipSpace();
					if ( at < size && data[at] == ']' ) {
						++at;
						return Json::array( std::move( items ) );
					}
					while ( true ) {
						items.push_back( parseValue( depth + 1 ) );
						skipSpace();
						if ( at >= size ) fail( "unexpected end of text in an array" );
						if ( data[at] == ',' ) {
							++at;
							continue;
						}
						if ( data[at] == ']' ) {
							++at;
							return Json::array( std::move( items ) );
						}
						fail( "expected ',' or ']' in an array" );
					}
				}
				case '"':
					return Json::string( parseString() );
				case 't':
					return parseLiteral( "true", Json::boolean( true ) );
				case 'f':
					return parseLiteral( "false", Json::boolean( false ) );
				case 'n':
					return parseLiteral( "null", Json::null() );
				default:
					return parseNumber();
			}
		}
	};

public:
	static Json parse( std::string_view text ) {
		Parser p{ reinterpret_cast<const unsigned char*>( text.data() ), text.size(), 0 };
		Json value = p.parseValue( 0 );
		p.skipSpace();
		if ( p.at != p.size ) p.fail( "unexpected text after the value" );
		return value;
	}

	static std::optional<Json> tryParse( std::string_view text ) noexcept {
		try {
			return parse( text );
		} catch ( ... ) {
			return std::nullopt;
		}
	}
};

// Out-of-line JsonObject definitions that require complete Json type.
inline JsonObject::Member::Member( std::string k, Json v )
	: key( std::move( k ) )
	, valPtr( std::make_unique<Json>( std::move( v ) ) ) {}

inline JsonObject::Member::Member( const Member& other )
	: key( other.key )
	, valPtr( other.valPtr ? std::make_unique<Json>( *other.valPtr ) : std::make_unique<Json>() ) {}

inline JsonObject::Member& JsonObject::Member::operator=( const Member& other ) {
	if ( this != &other ) {
		key = other.key;
		valPtr = other.valPtr ? std::make_unique<Json>( *other.valPtr ) : std::make_unique<Json>();
	}
	return *this;
}

inline JsonObject::Member::Member( Member&& ) noexcept = default;
inline JsonObject::Member& JsonObject::Member::operator=( Member&& ) noexcept = default;
inline JsonObject::Member::~Member() = default;

inline const Json& JsonObject::Member::value() const noexcept {
	return *valPtr;
}

inline Json& JsonObject::Member::value() noexcept {
	return *valPtr;
}

inline void JsonObject::set( std::string key, Json value ) {
	for ( auto& m : members_ ) {
		if ( m.key == key ) {
			*m.valPtr = std::move( value );
			return;
		}
	}
	members_.emplace_back( std::move( key ), std::move( value ) );
}

inline bool JsonObject::erase( std::string_view key ) {
	for ( auto it = members_.begin(); it != members_.end(); ++it ) {
		if ( it->key == key ) {
			members_.erase( it );
			return true;
		}
	}
	return false;
}

inline Json& JsonObject::operator[]( const std::string& key ) {
	for ( auto& m : members_ ) {
		if ( m.key == key ) return *m.valPtr;
	}
	members_.emplace_back( key, Json::null() );
	return *members_.back().valPtr;
}

inline const Json& JsonObject::atOrNull( std::string_view key ) const noexcept {
	static const Json kNull{};
	const Json* p = findPtr( key );
	return p ? *p : kNull;
}

inline bool JsonObject::operator==( const JsonObject& other ) const noexcept {
	if ( members_.size() != other.members_.size() ) return false;
	for ( size_t i = 0; i < members_.size(); ++i ) {
		if ( members_[i].key != other.members_[i].key ) return false;
		if ( members_[i].value() != other.members_[i].value() ) return false;
	}
	return true;
}

inline Json Json::pairs( std::initializer_list<std::pair<std::string, Json>> list ) {
	JsonObject obj;
	for ( const auto& kv : list ) {
		obj.set( kv.first, kv.second );
	}
	return Json( std::move( obj ) );
}

// ============================================================================
// Structural JSON Truncation (100% parity with OrraKit/Truncation.swift)
// ============================================================================
struct Truncation {
	static constexpr const char* kMarker = "--- TRUNCATED ---";
	static constexpr int kDefaultCharacters = 24000;
	static constexpr int kStringLimit = 2000;
	static constexpr int kFloorMembers = 4;

	struct Result {
		Json value;
		bool truncated = false;
	};

	static Result fit( const Json& value, int characters = kDefaultCharacters ) {
		if ( static_cast<int>( value.serialize().size() ) <= characters ) {
			return { value, false };
		}
		int budget = characters;
		bool truncated = false;
		Json out = shrink( value, budget, truncated, 0 );
		return { std::move( out ), truncated };
	}

private:
	// Truncate UTF-8 safely without splitting a multi-byte sequence.
	static std::string utf8Prefix( const std::string& text, size_t maxCodePoints, size_t& totalCodePoints ) {
		totalCodePoints = 0;
		size_t cutByte = text.size();
		for ( size_t i = 0; i < text.size(); ) {
			unsigned char b = static_cast<unsigned char>( text[i] );
			size_t len = 1;
			if ( ( b & 0xE0u ) == 0xC0u ) len = 2;
			else if ( ( b & 0xF0u ) == 0xE0u ) len = 3;
			else if ( ( b & 0xF8u ) == 0xF0u ) len = 4;
			if ( i + len > text.size() ) len = text.size() - i;
			if ( totalCodePoints == maxCodePoints ) cutByte = i;
			++totalCodePoints;
			i += len;
		}
		return text.substr( 0, cutByte );
	}

	static Json shrink( const Json& value, int& budget, bool& truncated, int depth ) {
		switch ( value.kind() ) {
			case Json::Kind::String: {
				const std::string& text = *value.stringPtr();
				const int allowed = std::max( 40, std::min( kStringLimit, budget ) );
				size_t totalChars = 0;
				std::string kept = utf8Prefix( text, static_cast<size_t>( allowed ), totalChars );
				if ( static_cast<int>( totalChars ) > allowed ) {
					truncated = true;
					budget -= allowed + 40;
					return Json::string( kept + " " + kMarker + " (" +
										 std::to_string( totalChars - static_cast<size_t>( allowed ) ) + " more characters)" );
				}
				budget -= static_cast<int>( totalChars ) + 2;
				return value;
			}
			case Json::Kind::Array: {
				const auto& items = *value.arrayPtr();
				std::vector<Json> kept;
				budget -= 2;
				for ( size_t i = 0; i < items.size(); ++i ) {
					if ( budget <= 0 ) {
						truncated = true;
						kept.push_back( Json::string( std::string( kMarker ) + " (" +
													  std::to_string( items.size() - i ) + " more items)" ) );
						break;
					}
					kept.push_back( shrink( items[i], budget, truncated, depth + 1 ) );
					budget -= 1;
				}
				return Json::array( std::move( kept ) );
			}
			case Json::Kind::Object: {
				const auto& obj = *value.objectPtr();
				JsonObject kept;
				budget -= 2;
				const auto& members = obj.members();
				for ( size_t i = 0; i < members.size(); ++i ) {
					if ( budget <= 0 && static_cast<int>( i ) >= kFloorMembers ) {
						truncated = true;
						kept.set( kMarker, Json::string( std::to_string( members.size() - i ) + " more members" ) );
						break;
					}
					budget -= static_cast<int>( members[i].key.size() ) + 3;
					int inner = std::max( budget, 200 );
					const int spare = inner;
					kept.set( members[i].key, shrink( members[i].value(), inner, truncated, depth + 1 ) );
					budget -= ( spare - inner );
				}
				return Json::object( std::move( kept ) );
			}
			default:
				budget -= static_cast<int>( value.serialize().size() );
				return value;
		}
	}
};

// ============================================================================
// In-place Formatting-Preserving JSON Editor (parity with OrraKit/JSONText.swift)
// ============================================================================
class JsonText {
public:
	struct Step {
		bool isIndex = false;
		std::string key{};
		size_t index = 0;

		static Step fromKey( std::string k ) { return Step{ false, std::move( k ), 0 }; }
		static Step fromIndex( size_t idx ) { return Step{ true, {}, idx }; }

		bool operator==( const Step& o ) const noexcept {
			return isIndex == o.isIndex && ( isIndex ? index == o.index : key == o.key );
		}
	};

	struct Error : std::runtime_error {
		using std::runtime_error::runtime_error;
	};

private:
	struct Node {
		enum class Kind { Scalar, Array, Object } kind = Kind::Scalar;
		size_t start = 0;
		size_t end = 0;
		struct Member {
			std::string key;
			size_t keyStart = 0;
			size_t keyEnd = 0;
			std::shared_ptr<Node> value;
		};
		std::vector<std::shared_ptr<Node>> items;
		std::vector<Member> members;
	};

	std::string text_;
	std::shared_ptr<Node> root_;

	struct Scanner {
		const std::string& bytes;
		size_t at = 0;

		void skip() {
			while ( at < bytes.size() && ( bytes[at] == ' ' || bytes[at] == '\t' || bytes[at] == '\n' || bytes[at] == '\r' ) ) ++at;
		}

		void skipString() {
			++at;
			while ( at < bytes.size() && bytes[at] != '"' ) {
				at += ( bytes[at] == '\\' ) ? 2 : 1;
			}
			if ( at < bytes.size() ) ++at;
		}

		std::shared_ptr<Node> node() {
			skip();
			auto n = std::make_shared<Node>();
			n->start = at;
			if ( at >= bytes.size() ) {
				n->end = at;
				return n;
			}
			char c = bytes[at];
			if ( c == '{' ) {
				n->kind = Node::Kind::Object;
				++at;
				skip();
				if ( at < bytes.size() && bytes[at] == '}' ) {
					++at;
					n->end = at;
					return n;
				}
				while ( at < bytes.size() ) {
					skip();
					size_t ks = at;
					skipString();
					size_t ke = at;
					std::string k = Json::parse( std::string_view( bytes ).substr( ks, ke - ks ) ).stringValue().value_or( "" );
					skip();
					if ( at < bytes.size() && bytes[at] == ':' ) ++at;
					auto val = node();
					n->members.push_back( Node::Member{ std::move( k ), ks, ke, std::move( val ) } );
					skip();
					bool more = ( at < bytes.size() && bytes[at] == ',' );
					if ( at < bytes.size() ) ++at;
					if ( !more ) break;
				}
				n->end = at;
				return n;
			}
			if ( c == '[' ) {
				n->kind = Node::Kind::Array;
				++at;
				skip();
				if ( at < bytes.size() && bytes[at] == ']' ) {
					++at;
					n->end = at;
					return n;
				}
				while ( at < bytes.size() ) {
					n->items.push_back( node() );
					skip();
					bool more = ( at < bytes.size() && bytes[at] == ',' );
					if ( at < bytes.size() ) ++at;
					if ( !more ) break;
				}
				n->end = at;
				return n;
			}
			if ( c == '"' ) {
				n->kind = Node::Kind::Scalar;
				skipString();
				n->end = at;
				return n;
			}
			n->kind = Node::Kind::Scalar;
			while ( at < bytes.size() ) {
				char ch = bytes[at];
				if ( ch == ',' || ch == ']' || ch == '}' || ch == ' ' || ch == '\t' || ch == '\n' || ch == '\r' ) break;
				++at;
			}
			n->end = at;
			return n;
		}
	};

	std::shared_ptr<Node> find( const std::vector<Step>& path ) const {
		auto cur = root_;
		for ( const auto& step : path ) {
			if ( !step.isIndex && cur->kind == Node::Kind::Object ) {
				bool found = false;
				for ( const auto& m : cur->members ) {
					if ( m.key == step.key ) {
						cur = m.value;
						found = true;
						break;
					}
				}
				if ( !found ) throw Error( "no member named " + step.key );
			} else if ( step.isIndex && cur->kind == Node::Kind::Array ) {
				if ( step.index >= cur->items.size() ) throw Error( "no element " + std::to_string( step.index ) );
				cur = cur->items[step.index];
			} else {
				throw Error( "the path does not match the document" );
			}
		}
		return cur;
	}

	std::string lineIndent( size_t offset ) const {
		size_t s = offset;
		while ( s > 0 && text_[s - 1] != '\n' ) --s;
		size_t e = s;
		while ( e < text_.size() && ( text_[e] == ' ' || text_[e] == '\t' ) ) ++e;
		return text_.substr( s, e - s );
	}

	std::string indentUnit() const {
		for ( size_t i = 0; i < text_.size(); ++i ) {
			if ( text_[i] == '\n' ) {
				size_t e = i + 1;
				while ( e < text_.size() && ( text_[e] == ' ' || text_[e] == '\t' ) ) ++e;
				if ( e > i + 1 && e < text_.size() && text_[e] != '\n' && text_[e] != '\r' ) {
					return text_.substr( i + 1, e - ( i + 1 ) );
				}
			}
		}
		return "  ";
	}

	static std::string render( const Json& value, const std::string& indent, const std::string& unit ) {
		if ( value.isArray() ) {
			const auto& items = *value.arrayPtr();
			if ( items.empty() ) return "[]";
			bool flat = true;
			for ( const auto& it : items ) {
				if ( it.isArray() || it.isObject() ) {
					flat = false;
					break;
				}
			}
			if ( flat ) {
				std::string inlineStr = "[";
				for ( size_t i = 0; i < items.size(); ++i ) {
					if ( i > 0 ) inlineStr += ", ";
					inlineStr += items[i].serialize();
				}
				inlineStr += "]";
				if ( inlineStr.size() <= 80 ) return inlineStr;
			}
			std::string inner = indent + unit;
			std::string out = "[\n";
			for ( size_t i = 0; i < items.size(); ++i ) {
				if ( i > 0 ) out += ",\n";
				out += inner + render( items[i], inner, unit );
			}
			out += "\n" + indent + "]";
			return out;
		}
		if ( value.isObject() ) {
			const auto& obj = *value.objectPtr();
			if ( obj.empty() ) return "{}";
			std::string inner = indent + unit;
			std::string out = "{\n";
			const auto& members = obj.members();
			for ( size_t i = 0; i < members.size(); ++i ) {
				if ( i > 0 ) out += ",\n";
				out += inner + Json::string( members[i].key ).serialize() + ": " + render( members[i].value(), inner, unit );
			}
			out += "\n" + indent + "}";
			return out;
		}
		return value.serialize();
	}

	void replaceRange( size_t start, size_t end, const std::string& replacement ) {
		std::string next = text_;
		next.replace( start, end - start, replacement );
		if ( !Json::tryParse( next ).has_value() ) {
			throw Error( "the edit would not leave valid JSON" );
		}
		text_ = std::move( next );
		Scanner sc{ text_, 0 };
		root_ = sc.node();
	}

	template <typename Fn>
	void addChild( size_t cStart, size_t cEnd, const std::vector<size_t>& childEnds,
				   const std::vector<size_t>& firstStarts, Fn&& makeText ) {
		const size_t closing = cEnd - 1;
		const std::string unit = indentUnit();
		if ( !childEnds.empty() && !firstStarts.empty() ) {
			const size_t firstStart = firstStarts.front();
			const size_t lastEnd = childEnds.back();
			bool multiline = text_.find( '\n', cStart + 1 ) < firstStart;
			if ( multiline ) {
				std::string ind = lineIndent( firstStart );
				replaceRange( lastEnd, lastEnd, ",\n" + ind + makeText( ind ) );
			} else {
				std::string sep = ( childEnds.size() > 1 )
					? text_.substr( childEnds[childEnds.size() - 2], firstStarts[firstStarts.size() - 1] - childEnds[childEnds.size() - 2] )
					: ", ";
				replaceRange( lastEnd, lastEnd, sep + makeText( lineIndent( cStart ) ) );
			}
			return;
		}
		std::string outer = lineIndent( cStart );
		std::string inner = outer + unit;
		replaceRange( cStart + 1, closing, "\n" + inner + makeText( inner ) + "\n" + outer );
	}

public:
	explicit JsonText( std::string text ) : text_( std::move( text ) ) {
		(void)Json::parse( text_ );
		Scanner sc{ text_, 0 };
		root_ = sc.node();
	}

	[[nodiscard]] const std::string& text() const noexcept { return text_; }
	[[nodiscard]] Json value() const { return Json::tryParse( text_ ).value_or( Json::null() ); }

	void set( const std::vector<Step>& path, const Json& val ) {
		auto n = find( path );
		Json written = val;
		if ( val.isDouble() && n->kind == Node::Kind::Scalar ) {
			double d = *val.doubleValue();
			if ( std::trunc( d ) == d && std::abs( d ) < 9.0e15 ) {
				auto slice = std::string_view( text_ ).substr( n->start, n->end - n->start );
				if ( slice.find_first_of( ".eE" ) == std::string_view::npos ) {
					written = Json::integer( static_cast<int64_t>( d ) );
				}
			}
		}
		replaceRange( n->start, n->end, render( written, lineIndent( n->start ), indentUnit() ) );
	}

	void insert( const std::vector<Step>& path, const std::string& key, const Json& val ) {
		auto n = find( path );
		if ( n->kind != Node::Kind::Object ) throw Error( "not an object" );
		for ( const auto& m : n->members ) {
			if ( m.key == key ) throw Error( "the key " + key + " is already there" );
		}
		std::string name = Json::string( key ).serialize();
		std::string colon = n->members.empty()
			? ": "
			: text_.substr( n->members.front().keyEnd, n->members.front().value->start - n->members.front().keyEnd );
		const std::string unit = indentUnit();
		std::vector<size_t> ends, starts;
		for ( const auto& m : n->members ) {
			ends.push_back( m.value->end );
			starts.push_back( m.keyStart );
		}
		addChild( n->start, n->end, ends, starts, [&]( const std::string& ind ) {
			return name + colon + render( val, ind, unit );
		} );
	}

	void append( const std::vector<Step>& path, const Json& val ) {
		auto n = find( path );
		if ( n->kind != Node::Kind::Array ) throw Error( "not an array" );
		const std::string unit = indentUnit();
		std::vector<size_t> ends, starts;
		for ( const auto& it : n->items ) {
			ends.push_back( it->end );
			starts.push_back( it->start );
		}
		addChild( n->start, n->end, ends, starts, [&]( const std::string& ind ) {
			return render( val, ind, unit );
		} );
	}

	void remove( const std::vector<Step>& path ) {
		if ( path.empty() ) throw Error( "the document itself cannot be removed" );
		std::vector<Step> parentPath( path.begin(), path.end() - 1 );
		const Step& last = path.back();
		auto parent = find( parentPath );
		std::vector<size_t> starts, ends;
		size_t pos = 0;
		if ( !last.isIndex && parent->kind == Node::Kind::Object ) {
			bool found = false;
			for ( size_t i = 0; i < parent->members.size(); ++i ) {
				starts.push_back( parent->members[i].keyStart );
				ends.push_back( parent->members[i].value->end );
				if ( parent->members[i].key == last.key ) {
					pos = i;
					found = true;
				}
			}
			if ( !found ) throw Error( "no member named " + last.key );
		} else if ( last.isIndex && parent->kind == Node::Kind::Array ) {
			if ( last.index >= parent->items.size() ) throw Error( "no element " + std::to_string( last.index ) );
			pos = last.index;
			for ( const auto& it : parent->items ) {
				starts.push_back( it->start );
				ends.push_back( it->end );
			}
		} else {
			throw Error( "the path does not match the document" );
		}
		size_t cutStart = 0;
		size_t cutEnd = 0;
		if ( starts.size() == 1 ) {
			cutStart = parent->start + 1;
			cutEnd = parent->end - 1;
		} else if ( pos + 1 < starts.size() ) {
			cutStart = starts[pos];
			cutEnd = starts[pos + 1];
		} else {
			cutStart = ends[pos - 1];
			cutEnd = ends[pos];
		}
		replaceRange( cutStart, cutEnd, "" );
	}
};

} // namespace orra::mcp
