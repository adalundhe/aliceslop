#pragma once

#include "Engine/Core/FlatHashMap.hpp"
#include "Engine/Core/Effect.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cctype>
#include <cerrno>
#include <charconv>
#include <cmath>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <filesystem>
#include <fstream>
#include <limits>
#include <memory>
#include <mutex>
#include <optional>
#include <shared_mutex>
#include <span>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <sys/stat.h>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>

#if defined( __APPLE__ )
#include <xlocale.h>
#endif

namespace engine::core {

// ============================================================================
// Fail-Loudly, Zero-Hot-Path-Allocation Configuration Engine
//
// Design invariants:
//   1. Minimal, strict RFC 8259 JSON parser (zero external deps, exact 1-based
//      line & column diagnostics, rejects NaN/Inf, trailing garbage, comments,
//      trailing commas, lone UTF-16 surrogates, and duplicate object keys).
//   2. Declarative schema binding via ConfigReader: strict required-key checks,
//      type & range validation, schema_version verification, and finishStrict()
//      rejecting unexpected or misspelled keys. Never silently falls back to
//      hardcoded defaults.
//   3. Zero runtime JSON parsing on hot paths: every subsystem parses its JSON
//      once at load/cook/hot-reload into an immutable 128-byte cache-line-aligned
//      POD struct stored in a versioned ConfigRegistry. Hot-path get<T>() and
//      get<T>(key) perform zero heap allocations and zero mutex locks.
//   4. Mirrored config path resolution:
//        Engine/<module>/<File> -> <root>/Engine/Config/<module>/<file>_config.json
//        Game/<module>/<File>   -> <root>/Game/Config/<module>/<file>_config.json
//   5. Atomic live hot-reload: reloadIfModified(key) checks file mtime/size/inode
//      and atomically swaps the validated POD only if 100% of parsing & schema
//      checks succeed; invalid edits keep the previous valid generation intact
//      and surface the typed ConfigError.
// ============================================================================

inline constexpr size_t kConfigCacheLineBytes = 128;
inline constexpr uint32_t kMaxConfigJsonDepth = 128;
inline constexpr uint32_t kInvalidConfigSlot = std::numeric_limits<uint32_t>::max();

enum class ConfigErrorCode : uint8_t {
	FileNotFound,
	ReadError,
	ParseError,
	MissingRequiredKey,
	TypeMismatch,
	RangeViolation,
	UnknownKey,
	SchemaVersionMismatch,
	ConcurrentModification,
};

[[nodiscard]] constexpr std::string_view configErrorCodeName( ConfigErrorCode code ) noexcept {
	switch ( code ) {
		case ConfigErrorCode::FileNotFound:
			return "FileNotFound";
		case ConfigErrorCode::ReadError:
			return "ReadError";
		case ConfigErrorCode::ParseError:
			return "ParseError";
		case ConfigErrorCode::MissingRequiredKey:
			return "MissingRequiredKey";
		case ConfigErrorCode::TypeMismatch:
			return "TypeMismatch";
		case ConfigErrorCode::RangeViolation:
			return "RangeViolation";
		case ConfigErrorCode::UnknownKey:
			return "UnknownKey";
		case ConfigErrorCode::SchemaVersionMismatch:
			return "SchemaVersionMismatch";
		case ConfigErrorCode::ConcurrentModification:
			return "ConcurrentModification";
	}
	return "Unknown";
}

struct ConfigError {
	ConfigErrorCode code = ConfigErrorCode::ParseError;
	std::string filePath{};
	std::string keyPath{};
	uint32_t line = 0;
	uint32_t column = 0;
	std::string message{};

	[[nodiscard]] std::string format() const {
		std::ostringstream oss;
		oss << '[' << configErrorCodeName( code ) << "] ";
		if ( !filePath.empty() ) {
			oss << filePath;
			if ( line > 0 ) {
				oss << ':' << line;
				if ( column > 0 )
					oss << ':' << column;
			}
			oss << ": ";
		} else if ( line > 0 ) {
			oss << "line " << line;
			if ( column > 0 )
				oss << ':' << column;
			oss << ": ";
		}
		if ( !keyPath.empty() )
			oss << "key '" << keyPath << "': ";
		oss << message;
		return oss.str();
	}
};

template <class T> using ConfigResult = engine::fx::Result<T, ConfigError>;

template <class T> [[nodiscard]] inline ConfigResult<T> configOk( T value ) {
	return ConfigResult<T>::success( std::move( value ) );
}

template <class T> [[nodiscard]] inline ConfigResult<T> configErr( ConfigError error ) {
	return ConfigResult<T>::failure( std::move( error ) );
}

class ConfigException : public std::runtime_error {
	ConfigError error_{};

public:
	explicit ConfigException( ConfigError err )
		: std::runtime_error( err.format() ), error_( std::move( err ) ) {}

	[[nodiscard]] const ConfigError& error() const noexcept { return error_; }
};

// Startup-boundary helper: unwraps a ConfigResult or throws ConfigException loudly.
template <class T> [[nodiscard]] inline T requireConfigOrThrow( ConfigResult<T> result ) {
	if ( !result )
		throw ConfigException( std::move( result ).error() );
	return std::move( result ).value();
}

// Lightweight portable 3D vector POD returned by ConfigReader::requireVec3.
struct ConfigVec3 {
	float x = 0.f;
	float y = 0.f;
	float z = 0.f;

	[[nodiscard]] constexpr float operator[]( size_t index ) const noexcept {
		return index == 0u ? x : ( index == 1u ? y : z );
	}
	[[nodiscard]] constexpr bool operator==( const ConfigVec3& ) const noexcept = default;
};

namespace detail {

[[nodiscard]] inline uint64_t hashConfigKey64( std::string_view key ) noexcept {
	uint64_t h = 14695981039346656037ull;
	for ( const unsigned char ch : key ) {
		h ^= static_cast<uint64_t>( ch );
		h *= 1099511628211ull;
	}
	h ^= static_cast<uint64_t>( key.size() ) * 0x9e3779b97f4a7c15ull;
	h ^= h >> 33;
	h *= 0xff51afd7ed558ccdull;
	h ^= h >> 33;
	return h;
}

[[nodiscard]] inline std::string joinConfigKeyPath( std::string_view prefix, std::string_view leaf ) {
	if ( prefix.empty() )
		return std::string( leaf );
	std::string out;
	out.reserve( prefix.size() + 1u + leaf.size() );
	out.append( prefix );
	out.push_back( '.' );
	out.append( leaf );
	return out;
}

[[nodiscard]] inline std::string joinConfigIndexPath( std::string_view prefix, size_t index ) {
	std::string out;
	out.reserve( prefix.size() + 16u );
	out.append( prefix );
	out.push_back( '[' );
	out.append( std::to_string( index ) );
	out.push_back( ']' );
	return out;
}

[[nodiscard]] inline size_t nextConfigTypeIndex() noexcept {
	static std::atomic<size_t> counter{ 0u };
	return counter.fetch_add( 1u, std::memory_order_relaxed );
}

template <class T> [[nodiscard]] inline size_t configTypeIndex() noexcept {
	static const size_t id = nextConfigTypeIndex();
	return id;
}

} // namespace detail

// ============================================================================
// JSON Value Model (Move-Only, Exact Line/Column Provenance)
// ============================================================================

struct ConfigArray;
class ConfigObject;

struct ConfigArrayDeleter {
	void operator()( ConfigArray* ptr ) const noexcept;
};

struct ConfigObjectDeleter {
	void operator()( ConfigObject* ptr ) const noexcept;
};

using ConfigArrayPtr = std::unique_ptr<ConfigArray, ConfigArrayDeleter>;
using ConfigObjectPtr = std::unique_ptr<ConfigObject, ConfigObjectDeleter>;

enum class ConfigValueKind : uint8_t {
	Null,
	Bool,
	Int,
	Double,
	String,
	Array,
	Object,
};

[[nodiscard]] constexpr std::string_view configValueKindName( ConfigValueKind kind ) noexcept {
	switch ( kind ) {
		case ConfigValueKind::Null:
			return "null";
		case ConfigValueKind::Bool:
			return "bool";
		case ConfigValueKind::Int:
			return "int";
		case ConfigValueKind::Double:
			return "number";
		case ConfigValueKind::String:
			return "string";
		case ConfigValueKind::Array:
			return "array";
		case ConfigValueKind::Object:
			return "object";
	}
	return "unknown";
}

class ConfigValue {
	using Storage =
		std::variant<std::nullptr_t, bool, int64_t, double, std::string, ConfigArrayPtr, ConfigObjectPtr>;

	Storage storage_{ nullptr };
	uint32_t line_ = 1;
	uint32_t column_ = 1;

public:
	ConfigValue() noexcept;
	ConfigValue( const ConfigValue& ) = delete;
	ConfigValue& operator=( const ConfigValue& ) = delete;
	ConfigValue( ConfigValue&& ) noexcept;
	ConfigValue& operator=( ConfigValue&& ) noexcept;
	~ConfigValue() noexcept;

	static ConfigValue makeNull( uint32_t line, uint32_t column );
	static ConfigValue makeBool( bool value, uint32_t line, uint32_t column );
	static ConfigValue makeInt( int64_t value, uint32_t line, uint32_t column );
	static ConfigValue makeDouble( double value, uint32_t line, uint32_t column );
	static ConfigValue makeString( std::string value, uint32_t line, uint32_t column );
	static ConfigValue makeArray( ConfigArrayPtr value, uint32_t line, uint32_t column );
	static ConfigValue makeObject( ConfigObjectPtr value, uint32_t line, uint32_t column );

	[[nodiscard]] uint32_t line() const noexcept { return line_; }
	[[nodiscard]] uint32_t column() const noexcept { return column_; }

	[[nodiscard]] ConfigValueKind kind() const noexcept {
		switch ( storage_.index() ) {
			case 0:
				return ConfigValueKind::Null;
			case 1:
				return ConfigValueKind::Bool;
			case 2:
				return ConfigValueKind::Int;
			case 3:
				return ConfigValueKind::Double;
			case 4:
				return ConfigValueKind::String;
			case 5:
				return ConfigValueKind::Array;
			case 6:
				return ConfigValueKind::Object;
			default:
				return ConfigValueKind::Null;
		}
	}

	[[nodiscard]] bool isNull() const noexcept { return std::holds_alternative<std::nullptr_t>( storage_ ); }
	[[nodiscard]] bool isBool() const noexcept { return std::holds_alternative<bool>( storage_ ); }
	[[nodiscard]] bool isInt() const noexcept { return std::holds_alternative<int64_t>( storage_ ); }
	[[nodiscard]] bool isDouble() const noexcept { return std::holds_alternative<double>( storage_ ); }
	[[nodiscard]] bool isNumber() const noexcept { return isInt() || isDouble(); }
	[[nodiscard]] bool isString() const noexcept { return std::holds_alternative<std::string>( storage_ ); }
	[[nodiscard]] bool isArray() const noexcept { return std::holds_alternative<ConfigArrayPtr>( storage_ ); }
	[[nodiscard]] bool isObject() const noexcept { return std::holds_alternative<ConfigObjectPtr>( storage_ ); }

	[[nodiscard]] bool asBool() const { return std::get<bool>( storage_ ); }
	[[nodiscard]] int64_t asInt() const { return std::get<int64_t>( storage_ ); }
	[[nodiscard]] double asNumber() const {
		if ( const auto* i = std::get_if<int64_t>( &storage_ ) )
			return static_cast<double>( *i );
		return std::get<double>( storage_ );
	}
	[[nodiscard]] const std::string& asString() const { return std::get<std::string>( storage_ ); }
	[[nodiscard]] const ConfigArray& asArray() const;
	[[nodiscard]] ConfigArray& asArrayMutable();
	[[nodiscard]] const ConfigObject& asObject() const;
	[[nodiscard]] ConfigObject& asObjectMutable();
	[[nodiscard]] ConfigValue clone() const;
};

struct ConfigArray {
	std::vector<ConfigValue> elements{};

	[[nodiscard]] size_t size() const noexcept { return elements.size(); }
	[[nodiscard]] bool empty() const noexcept { return elements.empty(); }
	[[nodiscard]] const ConfigValue& operator[]( size_t index ) const noexcept { return elements[index]; }
	[[nodiscard]] ConfigArray clone() const;
};

struct ConfigMember {
	std::string key{};
	uint32_t keyLine = 1;
	uint32_t keyColumn = 1;
	ConfigValue value{};
	std::string sourceFile{};
};

class ConfigObject {
	std::vector<ConfigMember> members_{};
	FlatHashMap<uint64_t, uint32_t> buckets_{};
	std::vector<uint32_t> nextInBucket_{};

public:
	ConfigObject() = default;
	ConfigObject( const ConfigObject& ) = delete;
	ConfigObject& operator=( const ConfigObject& ) = delete;
	ConfigObject( ConfigObject&& ) noexcept = default;
	ConfigObject& operator=( ConfigObject&& ) noexcept = default;

	[[nodiscard]] size_t size() const noexcept { return members_.size(); }
	[[nodiscard]] bool empty() const noexcept { return members_.empty(); }
	[[nodiscard]] const ConfigMember& memberAt( size_t index ) const noexcept { return members_[index]; }
	[[nodiscard]] ConfigMember& memberAtMutable( size_t index ) noexcept { return members_[index]; }

	// Returns index into members_ or kInvalidConfigSlot if absent (zero heap allocs).
	[[nodiscard]] uint32_t findIndex( std::string_view key ) const noexcept {
		const uint64_t h = detail::hashConfigKey64( key );
		const uint32_t* head = buckets_.findPtr( h );
		if ( !head )
			return kInvalidConfigSlot;
		uint32_t idx = *head;
		while ( idx != kInvalidConfigSlot ) {
			if ( members_[idx].key == key )
				return idx;
			idx = nextInBucket_[idx];
		}
		return kInvalidConfigSlot;
	}

	[[nodiscard]] const ConfigValue* find( std::string_view key ) const noexcept {
		const uint32_t idx = findIndex( key );
		return idx == kInvalidConfigSlot ? nullptr : &members_[idx].value;
	}

	[[nodiscard]] ConfigValue* findMutable( std::string_view key ) noexcept {
		const uint32_t idx = findIndex( key );
		return idx == kInvalidConfigSlot ? nullptr : &members_[idx].value;
	}

	[[nodiscard]] bool contains( std::string_view key ) const noexcept {
		return findIndex( key ) != kInvalidConfigSlot;
	}

	// Inserts a member; returns false if the key already exists (duplicate key).
	[[nodiscard]] bool emplaceUnique( std::string key, uint32_t keyLine, uint32_t keyColumn, ConfigValue value,
									  std::string sourceFile = {} ) {
		const uint64_t h = detail::hashConfigKey64( key );
		if ( const uint32_t* head = buckets_.findPtr( h ) ) {
			uint32_t idx = *head;
			while ( idx != kInvalidConfigSlot ) {
				if ( members_[idx].key == key )
					return false;
				idx = nextInBucket_[idx];
			}
			const uint32_t newIdx = static_cast<uint32_t>( members_.size() );
			members_.push_back( ConfigMember{ std::move( key ), keyLine, keyColumn, std::move( value ),
											  std::move( sourceFile ) } );
			nextInBucket_.push_back( *head );
			buckets_.insert_or_assign( h, newIdx );
			return true;
		}
		const uint32_t newIdx = static_cast<uint32_t>( members_.size() );
		members_.push_back(
			ConfigMember{ std::move( key ), keyLine, keyColumn, std::move( value ), std::move( sourceFile ) } );
		nextInBucket_.push_back( kInvalidConfigSlot );
		buckets_.insert_or_assign( h, newIdx );
		return true;
	}

	// Replaces an existing member's value & provenance or inserts it if absent.
	void setOrInsert( std::string key, uint32_t keyLine, uint32_t keyColumn, ConfigValue value,
					  std::string sourceFile = {} ) {
		const uint32_t idx = findIndex( key );
		if ( idx != kInvalidConfigSlot ) {
			ConfigMember& m = members_[idx];
			m.keyLine = keyLine;
			m.keyColumn = keyColumn;
			m.value = std::move( value );
			m.sourceFile = std::move( sourceFile );
			return;
		}
		(void)emplaceUnique( std::move( key ), keyLine, keyColumn, std::move( value ),
							 std::move( sourceFile ) );
	}

	[[nodiscard]] ConfigObject clone() const;
};

inline void ConfigArrayDeleter::operator()( ConfigArray* ptr ) const noexcept {
	delete ptr;
}

inline void ConfigObjectDeleter::operator()( ConfigObject* ptr ) const noexcept {
	delete ptr;
}

inline ConfigValue::ConfigValue() noexcept = default;
inline ConfigValue::ConfigValue( ConfigValue&& ) noexcept = default;
inline ConfigValue& ConfigValue::operator=( ConfigValue&& ) noexcept = default;
inline ConfigValue::~ConfigValue() noexcept = default;

inline const ConfigArray& ConfigValue::asArray() const {
	return *std::get<ConfigArrayPtr>( storage_ );
}

inline ConfigArray& ConfigValue::asArrayMutable() {
	return *std::get<ConfigArrayPtr>( storage_ );
}

inline const ConfigObject& ConfigValue::asObject() const {
	return *std::get<ConfigObjectPtr>( storage_ );
}

inline ConfigObject& ConfigValue::asObjectMutable() {
	return *std::get<ConfigObjectPtr>( storage_ );
}

inline ConfigArray ConfigArray::clone() const {
	ConfigArray out;
	out.elements.reserve( elements.size() );
	for ( const ConfigValue& elem : elements )
		out.elements.push_back( elem.clone() );
	return out;
}

inline ConfigObject ConfigObject::clone() const {
	ConfigObject out;
	out.members_.reserve( members_.size() );
	out.nextInBucket_.reserve( members_.size() );
	for ( const ConfigMember& m : members_ ) {
		(void)out.emplaceUnique( m.key, m.keyLine, m.keyColumn, m.value.clone(), m.sourceFile );
	}
	return out;
}

inline ConfigValue ConfigValue::clone() const {
	switch ( kind() ) {
		case ConfigValueKind::Null:
			return makeNull( line_, column_ );
		case ConfigValueKind::Bool:
			return makeBool( asBool(), line_, column_ );
		case ConfigValueKind::Int:
			return makeInt( asInt(), line_, column_ );
		case ConfigValueKind::Double:
			return makeDouble( std::get<double>( storage_ ), line_, column_ );
		case ConfigValueKind::String:
			return makeString( asString(), line_, column_ );
		case ConfigValueKind::Array: {
			ConfigArrayPtr arr( new ConfigArray( asArray().clone() ) );
			return makeArray( std::move( arr ), line_, column_ );
		}
		case ConfigValueKind::Object: {
			ConfigObjectPtr obj( new ConfigObject( asObject().clone() ) );
			return makeObject( std::move( obj ), line_, column_ );
		}
	}
	return makeNull( line_, column_ );
}

inline ConfigValue ConfigValue::makeNull( uint32_t line, uint32_t column ) {
	ConfigValue v;
	v.storage_ = nullptr;
	v.line_ = line;
	v.column_ = column;
	return v;
}

inline ConfigValue ConfigValue::makeBool( bool value, uint32_t line, uint32_t column ) {
	ConfigValue v;
	v.storage_ = value;
	v.line_ = line;
	v.column_ = column;
	return v;
}

inline ConfigValue ConfigValue::makeInt( int64_t value, uint32_t line, uint32_t column ) {
	ConfigValue v;
	v.storage_ = value;
	v.line_ = line;
	v.column_ = column;
	return v;
}

inline ConfigValue ConfigValue::makeDouble( double value, uint32_t line, uint32_t column ) {
	ConfigValue v;
	v.storage_ = value;
	v.line_ = line;
	v.column_ = column;
	return v;
}

inline ConfigValue ConfigValue::makeString( std::string value, uint32_t line, uint32_t column ) {
	ConfigValue v;
	v.storage_ = std::move( value );
	v.line_ = line;
	v.column_ = column;
	return v;
}

inline ConfigValue ConfigValue::makeArray( ConfigArrayPtr value, uint32_t line, uint32_t column ) {
	ConfigValue v;
	v.storage_ = std::move( value );
	v.line_ = line;
	v.column_ = column;
	return v;
}

inline ConfigValue ConfigValue::makeObject( ConfigObjectPtr value, uint32_t line, uint32_t column ) {
	ConfigValue v;
	v.storage_ = std::move( value );
	v.line_ = line;
	v.column_ = column;
	return v;
}

// ============================================================================
// Strict RFC 8259 JSON Parser
// ============================================================================

namespace detail {

inline bool parseStrictDouble( std::string_view token, double& out ) noexcept {
	std::array<char, 128> stackBuf{};
	std::string heapBuf;
	const char* cstr = nullptr;
	if ( token.size() < stackBuf.size() ) {
		std::memcpy( stackBuf.data(), token.data(), token.size() );
		stackBuf[token.size()] = '\0';
		cstr = stackBuf.data();
	} else {
		heapBuf.assign( token );
		cstr = heapBuf.c_str();
	}

	char* endPtr = nullptr;
	errno = 0;
#if defined( __APPLE__ )
	const double val = ::strtod_l( cstr, &endPtr, LC_C_LOCALE );
#else
	const double val = std::strtod( cstr, &endPtr );
#endif
	if ( endPtr != cstr + token.size() )
		return false;
	if ( !std::isfinite( val ) )
		return false;
	if ( errno == ERANGE && val != 0.0 )
		return false;
	out = val;
	return true;
}

// The configuration language is decimal. Directly promoting a binary32
// limit such as 0.1f to double makes the JSON literal 0.1 fail at its own
// lower bound. Match the shortest round-tripping decimal for that endpoint
// using the same parser as the document. Keep the authored number in double
// until after the comparison so a neighbouring out-of-range value fails.
inline double decimalEndpoint( float value ) {
	if ( !std::isfinite( value ) || value == std::trunc( value ) )
		return static_cast<double>( value );
	std::array<char, 48> spelling;
	auto [end, error] =
		std::to_chars( spelling.data(), spelling.data() + spelling.size(), value, std::chars_format::general );
	double decimal;
	if ( error != std::errc{} ||
		 !parseStrictDouble( { spelling.data(), size_t( end - spelling.data() ) }, decimal ) )
		throw std::logic_error( "Cannot express a finite config bound as JSON" );
	return decimal;
}

class StrictJsonParser {
	std::string_view src_;
	std::string filePath_;
	size_t pos_ = 0;
	uint32_t line_ = 1;
	uint32_t col_ = 1;

	[[nodiscard]] bool eof() const noexcept { return pos_ >= src_.size(); }
	[[nodiscard]] char peek() const noexcept { return eof() ? '\0' : src_[pos_]; }

	char advance() noexcept {
		const char ch = src_[pos_++];
		if ( ch == '\n' ) {
			++line_;
			col_ = 1;
		} else {
			++col_;
		}
		return ch;
	}

	void skipWhitespace() noexcept {
		while ( !eof() ) {
			const char ch = src_[pos_];
			if ( ch == ' ' || ch == '\t' || ch == '\r' || ch == '\n' )
				advance();
			else
				break;
		}
	}

	[[nodiscard]] ConfigError makeError( std::string msg, std::string keyPath = {}, uint32_t errLine = 0,
										 uint32_t errCol = 0 ) const {
		return ConfigError{
			ConfigErrorCode::ParseError, filePath_,		   std::move( keyPath ), errLine > 0 ? errLine : line_,
			errCol > 0 ? errCol : col_,	 std::move( msg ),
		};
	}

	static bool hexDigit( char ch, uint32_t& out ) noexcept {
		if ( ch >= '0' && ch <= '9' ) {
			out = static_cast<uint32_t>( ch - '0' );
			return true;
		}
		if ( ch >= 'a' && ch <= 'f' ) {
			out = 10u + static_cast<uint32_t>( ch - 'a' );
			return true;
		}
		if ( ch >= 'A' && ch <= 'F' ) {
			out = 10u + static_cast<uint32_t>( ch - 'A' );
			return true;
		}
		return false;
	}

	static void appendUtf8( std::string& out, uint32_t cp ) {
		if ( cp <= 0x7Fu ) {
			out.push_back( static_cast<char>( cp ) );
		} else if ( cp <= 0x7FFu ) {
			out.push_back( static_cast<char>( 0xC0u | ( cp >> 6 ) ) );
			out.push_back( static_cast<char>( 0x80u | ( cp & 0x3Fu ) ) );
		} else if ( cp <= 0xFFFFu ) {
			out.push_back( static_cast<char>( 0xE0u | ( cp >> 12 ) ) );
			out.push_back( static_cast<char>( 0x80u | ( ( cp >> 6 ) & 0x3Fu ) ) );
			out.push_back( static_cast<char>( 0x80u | ( cp & 0x3Fu ) ) );
		} else {
			out.push_back( static_cast<char>( 0xF0u | ( cp >> 18 ) ) );
			out.push_back( static_cast<char>( 0x80u | ( ( cp >> 12 ) & 0x3Fu ) ) );
			out.push_back( static_cast<char>( 0x80u | ( ( cp >> 6 ) & 0x3Fu ) ) );
			out.push_back( static_cast<char>( 0x80u | ( cp & 0x3Fu ) ) );
		}
	}

	ConfigResult<uint32_t> parseHex4( uint32_t escLine, uint32_t escCol ) {
		uint32_t value = 0;
		for ( int i = 0; i < 4; ++i ) {
			if ( eof() )
				return configErr<uint32_t>( makeError( "unterminated \\uXXXX escape", {}, escLine, escCol ) );
			uint32_t nibble = 0;
			const char ch = advance();
			if ( !hexDigit( ch, nibble ) )
				return configErr<uint32_t>(
					makeError( "invalid hex digit in \\uXXXX escape", {}, escLine, escCol ) );
			value = ( value << 4 ) | nibble;
		}
		return configOk<uint32_t>( value );
	}

	ConfigResult<std::string> parseRawString() {
		const uint32_t startLine = line_;
		const uint32_t startCol = col_;
		if ( eof() || advance() != '"' )
			return configErr<std::string>(
				makeError( "expected '\"' to start string", {}, startLine, startCol ) );

		std::string out;
		while ( !eof() ) {
			const uint32_t chLine = line_;
			const uint32_t chCol = col_;
			const unsigned char uch = static_cast<unsigned char>( advance() );
			if ( uch == '"' )
				return configOk<std::string>( std::move( out ) );
			if ( uch < 0x20u ) {
				return configErr<std::string>(
					makeError( "unescaped control character inside string literal", {}, chLine, chCol ) );
			}
			if ( uch != '\\' ) {
				out.push_back( static_cast<char>( uch ) );
				continue;
			}
			if ( eof() )
				return configErr<std::string>( makeError( "unterminated escape sequence", {}, chLine, chCol ) );
			const char esc = advance();
			switch ( esc ) {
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
					auto first = parseHex4( chLine, chCol );
					if ( !first )
						return configErr<std::string>( std::move( first ).error() );
					uint32_t cp = first.value();
					if ( cp >= 0xD800u && cp <= 0xDBFFu ) {
						if ( pos_ + 2u > src_.size() || src_[pos_] != '\\' || src_[pos_ + 1u] != 'u' ) {
							return configErr<std::string>(
								makeError( "unpaired UTF-16 high surrogate in string", {}, chLine, chCol ) );
						}
						advance();
						advance();
						auto second = parseHex4( chLine, chCol );
						if ( !second )
							return configErr<std::string>( std::move( second ).error() );
						const uint32_t low = second.value();
						if ( low < 0xDC00u || low > 0xDFFFu ) {
							return configErr<std::string>(
								makeError( "invalid UTF-16 low surrogate in string", {}, chLine, chCol ) );
						}
						cp = 0x10000u + ( ( ( cp - 0xD800u ) << 10 ) | ( low - 0xDC00u ) );
					} else if ( cp >= 0xDC00u && cp <= 0xDFFFu ) {
						return configErr<std::string>(
							makeError( "unexpected UTF-16 low surrogate in string", {}, chLine, chCol ) );
					}
					appendUtf8( out, cp );
					break;
				}
				default:
					return configErr<std::string>( makeError(
						std::string( "invalid escape sequence '\\" ) + esc + "'", {}, chLine, chCol ) );
			}
		}
		return configErr<std::string>( makeError( "unterminated string literal", {}, startLine, startCol ) );
	}

	ConfigResult<ConfigValue> parseNumber() {
		const size_t startPos = pos_;
		const uint32_t startLine = line_;
		const uint32_t startCol = col_;

		if ( !eof() && peek() == '-' )
			advance();

		if ( eof() )
			return configErr<ConfigValue>( makeError( "expected digit after '-'", {}, startLine, startCol ) );

		if ( peek() == '0' ) {
			advance();
			if ( !eof() && std::isdigit( static_cast<unsigned char>( peek() ) ) ) {
				return configErr<ConfigValue>(
					makeError( "leading zeros are forbidden in JSON numbers", {}, startLine, startCol ) );
			}
		} else if ( peek() >= '1' && peek() <= '9' ) {
			while ( !eof() && std::isdigit( static_cast<unsigned char>( peek() ) ) )
				advance();
		} else {
			return configErr<ConfigValue>( makeError( "invalid JSON number token", {}, startLine, startCol ) );
		}

		bool isFloat = false;
		if ( !eof() && peek() == '.' ) {
			isFloat = true;
			advance();
			if ( eof() || !std::isdigit( static_cast<unsigned char>( peek() ) ) ) {
				return configErr<ConfigValue>(
					makeError( "expected digit after decimal point", {}, line_, col_ ) );
			}
			while ( !eof() && std::isdigit( static_cast<unsigned char>( peek() ) ) )
				advance();
		}

		if ( !eof() && ( peek() == 'e' || peek() == 'E' ) ) {
			isFloat = true;
			advance();
			if ( !eof() && ( peek() == '+' || peek() == '-' ) )
				advance();
			if ( eof() || !std::isdigit( static_cast<unsigned char>( peek() ) ) ) {
				return configErr<ConfigValue>( makeError( "expected digit in exponent", {}, line_, col_ ) );
			}
			while ( !eof() && std::isdigit( static_cast<unsigned char>( peek() ) ) )
				advance();
		}

		// Reject immediately adjoining identifier characters (e.g. "123abc", "0x10").
		if ( !eof() ) {
			const unsigned char next = static_cast<unsigned char>( peek() );
			if ( std::isalnum( next ) || next == '_' || next == '.' ) {
				return configErr<ConfigValue>(
					makeError( "unexpected character trailing JSON number", {}, line_, col_ ) );
			}
		}

		const std::string_view token = src_.substr( startPos, pos_ - startPos );
		if ( !isFloat ) {
			int64_t ival = 0;
			const auto [ptr, ec] = std::from_chars( token.data(), token.data() + token.size(), ival );
			if ( ec == std::errc{} && ptr == token.data() + token.size() )
				return configOk<ConfigValue>( ConfigValue::makeInt( ival, startLine, startCol ) );
		}

		double dval = 0.0;
		if ( !parseStrictDouble( token, dval ) ) {
			return configErr<ConfigValue>( makeError( "JSON number is non-finite or overflows IEEE-754 double",
													  {}, startLine, startCol ) );
		}
		return configOk<ConfigValue>( ConfigValue::makeDouble( dval, startLine, startCol ) );
	}

	bool consumeLiteral( std::string_view lit ) noexcept {
		if ( pos_ + lit.size() > src_.size() )
			return false;
		if ( src_.substr( pos_, lit.size() ) != lit )
			return false;
		if ( pos_ + lit.size() < src_.size() ) {
			const unsigned char next = static_cast<unsigned char>( src_[pos_ + lit.size()] );
			if ( std::isalnum( next ) || next == '_' )
				return false;
		}
		for ( size_t i = 0; i < lit.size(); ++i )
			advance();
		return true;
	}

	ConfigResult<ConfigValue> parseArray( uint32_t depth, std::string_view keyPath ) {
		if ( depth > kMaxConfigJsonDepth ) {
			return configErr<ConfigValue>(
				makeError( "JSON nesting exceeds maximum allowed depth", std::string( keyPath ) ) );
		}
		const uint32_t startLine = line_;
		const uint32_t startCol = col_;
		advance(); // '['
		skipWhitespace();

		ConfigArrayPtr arr( new ConfigArray() );
		if ( !eof() && peek() == ']' ) {
			advance();
			return configOk<ConfigValue>( ConfigValue::makeArray( std::move( arr ), startLine, startCol ) );
		}

		while ( true ) {
			skipWhitespace();
			if ( eof() )
				return configErr<ConfigValue>(
					makeError( "unterminated JSON array", std::string( keyPath ), startLine, startCol ) );

			const std::string elemPath = joinConfigIndexPath( keyPath, arr->elements.size() );
			auto elem = parseValue( depth + 1u, elemPath );
			if ( !elem )
				return configErr<ConfigValue>( std::move( elem ).error() );
			arr->elements.push_back( std::move( elem ).value() );

			skipWhitespace();
			if ( eof() )
				return configErr<ConfigValue>(
					makeError( "unterminated JSON array", std::string( keyPath ), startLine, startCol ) );
			if ( peek() == ']' ) {
				advance();
				return configOk<ConfigValue>( ConfigValue::makeArray( std::move( arr ), startLine, startCol ) );
			}
			if ( peek() != ',' ) {
				return configErr<ConfigValue>(
					makeError( "expected ',' or ']' in JSON array", std::string( keyPath ) ) );
			}
			advance();
			skipWhitespace();
			if ( !eof() && peek() == ']' ) {
				return configErr<ConfigValue>(
					makeError( "trailing comma is forbidden in JSON array", std::string( keyPath ) ) );
			}
		}
	}

	ConfigResult<ConfigValue> parseObject( uint32_t depth, std::string_view keyPath ) {
		if ( depth > kMaxConfigJsonDepth ) {
			return configErr<ConfigValue>(
				makeError( "JSON nesting exceeds maximum allowed depth", std::string( keyPath ) ) );
		}
		const uint32_t startLine = line_;
		const uint32_t startCol = col_;
		advance(); // '{'
		skipWhitespace();

		ConfigObjectPtr obj( new ConfigObject() );
		if ( !eof() && peek() == '}' ) {
			advance();
			return configOk<ConfigValue>( ConfigValue::makeObject( std::move( obj ), startLine, startCol ) );
		}

		while ( true ) {
			skipWhitespace();
			if ( eof() )
				return configErr<ConfigValue>(
					makeError( "unterminated JSON object", std::string( keyPath ), startLine, startCol ) );
			if ( peek() != '"' ) {
				return configErr<ConfigValue>(
					makeError( "expected string key in JSON object", std::string( keyPath ) ) );
			}
			const uint32_t keyLine = line_;
			const uint32_t keyCol = col_;
			auto keyRes = parseRawString();
			if ( !keyRes )
				return configErr<ConfigValue>( std::move( keyRes ).error() );
			std::string memberKey = std::move( keyRes ).value();
			const std::string childPath = joinConfigKeyPath( keyPath, memberKey );

			skipWhitespace();
			if ( eof() || peek() != ':' )
				return configErr<ConfigValue>( makeError( "expected ':' after object key", childPath ) );
			advance();

			skipWhitespace();
			auto valRes = parseValue( depth + 1u, childPath );
			if ( !valRes )
				return configErr<ConfigValue>( std::move( valRes ).error() );

			if ( !obj->emplaceUnique( std::move( memberKey ), keyLine, keyCol, std::move( valRes ).value() ) ) {
				return configErr<ConfigValue>(
					makeError( "duplicate key in JSON object", childPath, keyLine, keyCol ) );
			}

			skipWhitespace();
			if ( eof() )
				return configErr<ConfigValue>(
					makeError( "unterminated JSON object", std::string( keyPath ), startLine, startCol ) );
			if ( peek() == '}' ) {
				advance();
				return configOk<ConfigValue>(
					ConfigValue::makeObject( std::move( obj ), startLine, startCol ) );
			}
			if ( peek() != ',' ) {
				return configErr<ConfigValue>(
					makeError( "expected ',' or '}' in JSON object", std::string( keyPath ) ) );
			}
			advance();
			skipWhitespace();
			if ( !eof() && peek() == '}' ) {
				return configErr<ConfigValue>(
					makeError( "trailing comma is forbidden in JSON object", std::string( keyPath ) ) );
			}
		}
	}

	ConfigResult<ConfigValue> parseValue( uint32_t depth, std::string_view keyPath ) {
		skipWhitespace();
		if ( eof() )
			return configErr<ConfigValue>(
				makeError( "unexpected end of JSON input", std::string( keyPath ) ) );

		const uint32_t startLine = line_;
		const uint32_t startCol = col_;
		const char ch = peek();
		switch ( ch ) {
			case '{':
				return parseObject( depth, keyPath );
			case '[':
				return parseArray( depth, keyPath );
			case '"': {
				auto strRes = parseRawString();
				if ( !strRes )
					return configErr<ConfigValue>( std::move( strRes ).error() );
				return configOk<ConfigValue>(
					ConfigValue::makeString( std::move( strRes ).value(), startLine, startCol ) );
			}
			case 't':
				if ( consumeLiteral( "true" ) )
					return configOk<ConfigValue>( ConfigValue::makeBool( true, startLine, startCol ) );
				return configErr<ConfigValue>( makeError( "invalid literal (expected 'true')",
														  std::string( keyPath ), startLine, startCol ) );
			case 'f':
				if ( consumeLiteral( "false" ) )
					return configOk<ConfigValue>( ConfigValue::makeBool( false, startLine, startCol ) );
				return configErr<ConfigValue>( makeError( "invalid literal (expected 'false')",
														  std::string( keyPath ), startLine, startCol ) );
			case 'n':
				if ( consumeLiteral( "null" ) )
					return configOk<ConfigValue>( ConfigValue::makeNull( startLine, startCol ) );
				return configErr<ConfigValue>( makeError( "invalid literal (expected 'null')",
														  std::string( keyPath ), startLine, startCol ) );
			default:
				if ( ch == '-' || ( ch >= '0' && ch <= '9' ) )
					return parseNumber();
				return configErr<ConfigValue>(
					makeError( std::string( "unexpected token starting with '" ) + ch + "'",
							   std::string( keyPath ), startLine, startCol ) );
		}
	}

public:
	StrictJsonParser( std::string_view text, std::string filePath ) noexcept
		: src_( text ), filePath_( std::move( filePath ) ) {}

	ConfigResult<ConfigValue> parseDocument() {
		auto root = parseValue( 0u, {} );
		if ( !root )
			return root;
		skipWhitespace();
		if ( !eof() ) {
			return configErr<ConfigValue>(
				makeError( "unexpected trailing characters after JSON document", {}, line_, col_ ) );
		}
		return root;
	}
};

} // namespace detail

[[nodiscard]] inline ConfigResult<ConfigValue> parseConfigJson( std::string_view jsonText,
																std::string_view filePath = "<memory>" ) {
	detail::StrictJsonParser parser( jsonText, std::string( filePath ) );
	return parser.parseDocument();
}

// Optional cold-path accounting. The application may fingerprint exactly
// the bytes parsed, including partial overrides, without reopening files.
using ConfigFingerprint = std::string ( * )( std::string_view );
struct ConfigInput {
	std::filesystem::path file;
	std::string fingerprint;
};
// A disk preset and a compact catalog entry are two transports for a
// single ordered layer. A catalog patch is immutable until the stack is
// replaced. Changing a sparse project file still hot reloads normally.
struct ConfigPresetModule {
	std::string moduleRelPath;
	ConfigObject patch;
};
struct ConfigPresetLayer {
	std::string id;
	ConfigInput manifest;
	std::shared_ptr<const std::vector<ConfigPresetModule>> modules;
};
using ConfigPresetStack = std::shared_ptr<const std::vector<ConfigPresetLayer>>;

struct ConfigSources {
	std::string key;
	std::filesystem::path module;
	std::vector<ConfigInput> inputs;
};
[[nodiscard]] inline ConfigResult<ConfigValue> parseConfigFile( const std::filesystem::path& filePath,
																ConfigFingerprint identify,
																std::vector<ConfigInput>& sources ) {
	const std::string pathStr = filePath.string();
	std::error_code ec;
	if ( !std::filesystem::exists( filePath, ec ) ) {
		return configErr<ConfigValue>(
			ConfigError{ ConfigErrorCode::FileNotFound, pathStr, {}, 0, 0, "config file does not exist" } );
	}
	if ( ec || !std::filesystem::is_regular_file( filePath, ec ) ) {
		return configErr<ConfigValue>(
			ConfigError{ ConfigErrorCode::ReadError, pathStr, {}, 0, 0, "config path is not a regular file" } );
	}
	std::ifstream file( filePath, std::ios::binary );
	if ( !file ) {
		return configErr<ConfigValue>( ConfigError{
			ConfigErrorCode::ReadError, pathStr, {}, 0, 0, "failed to open config file for reading" } );
	}
	std::ostringstream buffer;
	buffer << file.rdbuf();
	if ( file.bad() ) {
		return configErr<ConfigValue>( ConfigError{
			ConfigErrorCode::ReadError, pathStr, {}, 0, 0, "I/O error while reading config file" } );
	}
	const auto bytes = std::move( buffer ).str();
	if ( identify )
		sources.push_back( { filePath, identify( bytes ) } );
	return parseConfigJson( bytes, pathStr );
}
[[nodiscard]] inline ConfigResult<ConfigValue> parseConfigFile( const std::filesystem::path& path ) {
	std::vector<ConfigInput> unused;
	return parseConfigFile( path, nullptr, unused );
}

// ============================================================================
// Deep JSON Overlay Merging (Partial Patch Overrides With Strict Safety)
// ============================================================================
// Merges `overlay` on top of `base` recursively:
//   - Nested objects present in both `base` and `overlay` are deep-merged key-by-key,
//     so an external user can override a single nested leaf without duplicating siblings.
//   - Scalars, arrays, and kind replacements overwrite `base` while preserving exact
//     overlay provenance (file path, line, column).
//   - Keys absent from `base` are inserted into the merged object so strict schema
//     validation (`ConfigReader::finishStrict()`) catches typos loudly (`UnknownKey`).
//   - Root `schema_version` is optional in partial overlays (inherited from `base` when
//     omitted; verified for type and version equality when explicitly specified).

namespace detail {

[[nodiscard]] inline ConfigResult<engine::fx::Unit>
mergeConfigObjectInPlace( ConfigObject& target, const ConfigObject& overlay, std::string_view overlayFilePath,
						  std::string_view prefixPath, uint32_t depth ) {
	if ( depth > kMaxConfigJsonDepth ) {
		return configErr<engine::fx::Unit>( ConfigError{
			ConfigErrorCode::ParseError,
			std::string( overlayFilePath ),
			std::string( prefixPath ),
			0,
			0,
			"JSON overlay merge nesting exceeds maximum allowed depth",
		} );
	}

	for ( size_t i = 0; i < overlay.size(); ++i ) {
		const ConfigMember& om = overlay.memberAt( i );
		const std::string childPath = joinConfigKeyPath( prefixPath, om.key );
		const std::string_view effSource =
			om.sourceFile.empty() ? overlayFilePath : std::string_view( om.sourceFile );

		if ( depth == 0u && om.key == "schema_version" ) {
			if ( !om.value.isInt() ) {
				return configErr<engine::fx::Unit>( ConfigError{
					ConfigErrorCode::TypeMismatch,
					std::string( effSource ),
					childPath,
					om.value.line(),
					om.value.column(),
					"expected integer schema_version in config override, got " +
						std::string( configValueKindName( om.value.kind() ) ),
				} );
			}
			if ( const ConfigValue* baseVer = target.find( "schema_version" );
				 baseVer != nullptr && baseVer->isInt() && baseVer->asInt() != om.value.asInt() ) {
				return configErr<engine::fx::Unit>( ConfigError{
					ConfigErrorCode::SchemaVersionMismatch,
					std::string( effSource ),
					childPath,
					om.value.line(),
					om.value.column(),
					"override schema_version " + std::to_string( om.value.asInt() ) +
						" does not match base schema_version " + std::to_string( baseVer->asInt() ),
				} );
			}
			target.setOrInsert( om.key, om.keyLine, om.keyColumn, om.value.clone(), std::string( effSource ) );
			continue;
		}

		const uint32_t existingIdx = target.findIndex( om.key );
		if ( existingIdx != kInvalidConfigSlot ) {
			ConfigMember& bm = target.memberAtMutable( existingIdx );
			if ( bm.value.isObject() && om.value.isObject() ) {
				auto sub = mergeConfigObjectInPlace( bm.value.asObjectMutable(), om.value.asObject(), effSource,
													 childPath, depth + 1u );
				if ( !sub )
					return sub;
				continue;
			}
			bm.keyLine = om.keyLine;
			bm.keyColumn = om.keyColumn;
			bm.value = om.value.clone();
			bm.sourceFile = std::string( effSource );
		} else {
			(void)target.emplaceUnique( om.key, om.keyLine, om.keyColumn, om.value.clone(),
										std::string( effSource ) );
		}
	}
	return configOk<engine::fx::Unit>( engine::fx::Unit{} );
}

} // namespace detail

[[nodiscard]] inline ConfigResult<ConfigObject>
mergeConfigObject( const ConfigObject& base, const ConfigObject& overlay,
				   std::string_view overlayFilePath = "<override>" ) {
	ConfigObject merged = base.clone();
	auto status = detail::mergeConfigObjectInPlace( merged, overlay, overlayFilePath, {}, 0u );
	if ( !status )
		return configErr<ConfigObject>( std::move( status ).error() );
	return configOk<ConfigObject>( std::move( merged ) );
}

// ============================================================================
// Declarative Strict Schema Reader (ConfigReader)
// ============================================================================

class ConfigReader {
	const ConfigObject& obj_;
	std::string filePath_;
	std::string prefixPath_;
	std::vector<uint8_t> consumed_;
	std::optional<ConfigError> firstError_{};

	void recordError( ConfigError err ) {
		if ( !firstError_.has_value() )
			firstError_ = std::move( err );
	}

	[[nodiscard]] const std::string& effectiveFilePath( const ConfigMember& member ) const noexcept {
		return member.sourceFile.empty() ? filePath_ : member.sourceFile;
	}

	const ConfigMember* lookupRequiredMember( std::string_view key ) {
		const uint32_t idx = obj_.findIndex( key );
		if ( idx == kInvalidConfigSlot ) {
			recordError( ConfigError{
				ConfigErrorCode::MissingRequiredKey,
				filePath_,
				detail::joinConfigKeyPath( prefixPath_, key ),
				0,
				0,
				"missing required config key",
			} );
			return nullptr;
		}
		consumed_[idx] = 1u;
		return &obj_.memberAt( idx );
	}

	void recordTypeMismatch( std::string_view key, const ConfigValue& val, std::string_view expected,
							 const std::string& sourceFile ) {
		recordError( ConfigError{
			ConfigErrorCode::TypeMismatch,
			sourceFile,
			detail::joinConfigKeyPath( prefixPath_, key ),
			val.line(),
			val.column(),
			std::string( "expected " ) + std::string( expected ) + ", got " +
				std::string( configValueKindName( val.kind() ) ),
		} );
	}

	const ConfigArray* requireArrayWithSource( std::string_view key, size_t minLen, size_t maxLen,
											   std::string& outSourceFile ) {
		const ConfigMember* member = lookupRequiredMember( key );
		if ( !member )
			return nullptr;
		outSourceFile = effectiveFilePath( *member );
		const ConfigValue& val = member->value;
		if ( !val.isArray() ) {
			recordTypeMismatch( key, val, "array", outSourceFile );
			return nullptr;
		}
		const ConfigArray& arr = val.asArray();
		if ( arr.size() < minLen || arr.size() > maxLen ) {
			std::ostringstream oss;
			oss << "array length " << arr.size() << " out of allowed range [" << minLen << ", " << maxLen
				<< ']';
			recordError( ConfigError{
				ConfigErrorCode::RangeViolation,
				outSourceFile,
				detail::joinConfigKeyPath( prefixPath_, key ),
				val.line(),
				val.column(),
				oss.str(),
			} );
			return nullptr;
		}
		return &arr;
	}

public:
	ConfigReader( const ConfigObject& obj, std::string_view filePath, std::string_view prefixPath = {} )
		: obj_( obj ), filePath_( filePath ), prefixPath_( prefixPath ), consumed_( obj.size(), 0u ) {}

	[[nodiscard]] bool ok() const noexcept { return !firstError_.has_value(); }
	[[nodiscard]] const std::optional<ConfigError>& error() const noexcept { return firstError_; }
	[[nodiscard]] std::string_view filePath() const noexcept { return filePath_; }
	[[nodiscard]] std::string_view prefixPath() const noexcept { return prefixPath_; }

	void fail( ConfigErrorCode code, std::string_view key, std::string message, uint32_t line = 0,
			   uint32_t col = 0 ) {
		std::string errFile = filePath_;
		if ( !key.empty() ) {
			const uint32_t idx = obj_.findIndex( key );
			if ( idx != kInvalidConfigSlot ) {
				const ConfigMember& m = obj_.memberAt( idx );
				errFile = effectiveFilePath( m );
				if ( line == 0u ) {
					line = m.value.line();
					col = m.value.column();
				}
			}
		}
		recordError( ConfigError{
			code,
			std::move( errFile ),
			key.empty() ? prefixPath_ : detail::joinConfigKeyPath( prefixPath_, key ),
			line,
			col,
			std::move( message ),
		} );
	}

	[[nodiscard]] uint32_t requireSchemaVersion( uint32_t expectedVersion,
												 std::string_view key = "schema_version" ) {
		const ConfigMember* member = lookupRequiredMember( key );
		if ( !member )
			return 0u;
		const ConfigValue& val = member->value;
		const std::string& srcFile = effectiveFilePath( *member );
		if ( !val.isInt() ) {
			recordTypeMismatch( key, val, "integer schema_version", srcFile );
			return 0u;
		}
		const int64_t raw = val.asInt();
		if ( raw < 0 || static_cast<uint64_t>( raw ) != static_cast<uint64_t>( expectedVersion ) ) {
			recordError( ConfigError{
				ConfigErrorCode::SchemaVersionMismatch,
				srcFile,
				detail::joinConfigKeyPath( prefixPath_, key ),
				val.line(),
				val.column(),
				"expected schema_version " + std::to_string( expectedVersion ) + ", got " +
					std::to_string( raw ),
			} );
			return 0u;
		}
		return expectedVersion;
	}

	[[nodiscard]] double requireDouble( std::string_view key, double minVal, double maxVal ) {
		const ConfigMember* member = lookupRequiredMember( key );
		if ( !member )
			return 0.0;
		const ConfigValue& val = member->value;
		const std::string& srcFile = effectiveFilePath( *member );
		if ( !val.isNumber() ) {
			recordTypeMismatch( key, val, "number", srcFile );
			return 0.0;
		}
		const double num = val.asNumber();
		if ( !std::isfinite( num ) || num < minVal || num > maxVal ) {
			std::ostringstream oss;
			oss << "value " << num << " out of allowed range [" << minVal << ", " << maxVal << ']';
			recordError( ConfigError{
				ConfigErrorCode::RangeViolation,
				srcFile,
				detail::joinConfigKeyPath( prefixPath_, key ),
				val.line(),
				val.column(),
				oss.str(),
			} );
			return 0.0;
		}
		return num;
	}

	[[nodiscard]] double requireDoubleAtLeast( std::string_view key, double minVal,
											   double maxVal = std::numeric_limits<double>::max() ) {
		return requireDouble( key, minVal, maxVal );
	}

	[[nodiscard]] float requireFloat( std::string_view key, float minVal, float maxVal ) {
		const double num =
			requireDouble( key, detail::decimalEndpoint( minVal ), detail::decimalEndpoint( maxVal ) );
		if ( !ok() )
			return 0.f;
		constexpr double kMaxFloat = static_cast<double>( std::numeric_limits<float>::max() );
		if ( !std::isfinite( num ) || std::abs( num ) > kMaxFloat ) {
			fail( ConfigErrorCode::RangeViolation, key, "value is not representable as finite float" );
			return 0.f;
		}
		return static_cast<float>( num );
	}

	[[nodiscard]] float requireFloatAtLeast( std::string_view key, float minVal,
											 float maxVal = std::numeric_limits<float>::max() ) {
		return requireFloat( key, minVal, maxVal );
	}

	[[nodiscard]] int64_t requireInt64( std::string_view key, int64_t minVal, int64_t maxVal ) {
		const ConfigMember* member = lookupRequiredMember( key );
		if ( !member )
			return 0;
		const ConfigValue& val = member->value;
		const std::string& srcFile = effectiveFilePath( *member );
		if ( !val.isInt() ) {
			recordTypeMismatch( key, val, "integer", srcFile );
			return 0;
		}
		const int64_t num = val.asInt();
		if ( num < minVal || num > maxVal ) {
			std::ostringstream oss;
			oss << "value " << num << " out of allowed range [" << minVal << ", " << maxVal << ']';
			recordError( ConfigError{
				ConfigErrorCode::RangeViolation,
				srcFile,
				detail::joinConfigKeyPath( prefixPath_, key ),
				val.line(),
				val.column(),
				oss.str(),
			} );
			return 0;
		}
		return num;
	}

	[[nodiscard]] int64_t requireInt64AtLeast( std::string_view key, int64_t minVal = 0,
											   int64_t maxVal = std::numeric_limits<int64_t>::max() ) {
		return requireInt64( key, minVal, maxVal );
	}

	[[nodiscard]] int32_t requireInt( std::string_view key, int32_t minVal, int32_t maxVal ) {
		const int64_t num = requireInt64( key, static_cast<int64_t>( minVal ), static_cast<int64_t>( maxVal ) );
		return ok() ? static_cast<int32_t>( num ) : 0;
	}

	[[nodiscard]] int32_t requireIntAtLeast( std::string_view key, int32_t minVal = 0,
											 int32_t maxVal = std::numeric_limits<int32_t>::max() ) {
		return requireInt( key, minVal, maxVal );
	}

	[[nodiscard]] uint32_t requireUint( std::string_view key, uint32_t minVal, uint32_t maxVal ) {
		const int64_t num = requireInt64( key, static_cast<int64_t>( minVal ), static_cast<int64_t>( maxVal ) );
		return ok() ? static_cast<uint32_t>( num ) : 0u;
	}

	// Generous lower-bounded unsigned integer helper so subsystems avoid artificial ceilings.
	[[nodiscard]] uint32_t requireUintAtLeast( std::string_view key, uint32_t minVal = 0u,
											   uint32_t maxVal = std::numeric_limits<uint32_t>::max() ) {
		return requireUint( key, minVal, maxVal );
	}

	[[nodiscard]] size_t
	requireSizeAtLeast( std::string_view key, size_t minVal = 0u,
						size_t maxVal = static_cast<size_t>( std::numeric_limits<int64_t>::max() ) ) {
		constexpr size_t kMaxI64 = static_cast<size_t>( std::numeric_limits<int64_t>::max() );
		const int64_t lo = static_cast<int64_t>( std::min( minVal, kMaxI64 ) );
		const int64_t hi = static_cast<int64_t>( std::min( maxVal, kMaxI64 ) );
		const int64_t num = requireInt64( key, lo, hi );
		return ok() ? static_cast<size_t>( num ) : 0u;
	}

	[[nodiscard]] uint32_t requirePowerOfTwoUint( std::string_view key, uint32_t minVal = 2u,
												  uint32_t maxVal = ( 1u << 30 ) ) {
		const uint32_t v = requireUint( key, std::max<uint32_t>( 1u, minVal ), maxVal );
		if ( ok() && ( v == 0u || ( v & ( v - 1u ) ) != 0u ) ) {
			fail( ConfigErrorCode::RangeViolation, key,
				  "value " + std::to_string( v ) + " must be a power of two" );
			return 0u;
		}
		return v;
	}

	[[nodiscard]] bool requireBool( std::string_view key ) {
		const ConfigMember* member = lookupRequiredMember( key );
		if ( !member )
			return false;
		const ConfigValue& val = member->value;
		if ( !val.isBool() ) {
			recordTypeMismatch( key, val, "bool", effectiveFilePath( *member ) );
			return false;
		}
		return val.asBool();
	}

	[[nodiscard]] std::string requireString( std::string_view key, bool allowEmpty = false ) {
		const ConfigMember* member = lookupRequiredMember( key );
		if ( !member )
			return {};
		const ConfigValue& val = member->value;
		const std::string& srcFile = effectiveFilePath( *member );
		if ( !val.isString() ) {
			recordTypeMismatch( key, val, "string", srcFile );
			return {};
		}
		if ( !allowEmpty && val.asString().empty() ) {
			recordError( ConfigError{
				ConfigErrorCode::RangeViolation,
				srcFile,
				detail::joinConfigKeyPath( prefixPath_, key ),
				val.line(),
				val.column(),
				"string must not be empty",
			} );
			return {};
		}
		return val.asString();
	}

	[[nodiscard]] ConfigVec3 requireVec3( std::string_view key,
										  float minElem = -std::numeric_limits<float>::max(),
										  float maxElem = std::numeric_limits<float>::max() ) {
		const ConfigMember* member = lookupRequiredMember( key );
		if ( !member )
			return {};
		const ConfigValue& val = member->value;
		const std::string& srcFile = effectiveFilePath( *member );
		if ( !val.isArray() ) {
			recordTypeMismatch( key, val, "vec3 array [x, y, z]", srcFile );
			return {};
		}
		const ConfigArray& arr = val.asArray();
		if ( arr.size() != 3u ) {
			recordError( ConfigError{
				ConfigErrorCode::RangeViolation,
				srcFile,
				detail::joinConfigKeyPath( prefixPath_, key ),
				val.line(),
				val.column(),
				"vec3 array must have exactly 3 elements, got " + std::to_string( arr.size() ),
			} );
			return {};
		}
		std::array<float, 3> elems{};
		const double lower = detail::decimalEndpoint( minElem );
		const double upper = detail::decimalEndpoint( maxElem );
		const std::string basePath = detail::joinConfigKeyPath( prefixPath_, key );
		for ( size_t i = 0; i < 3u; ++i ) {
			const ConfigValue& item = arr[i];
			if ( !item.isNumber() ) {
				recordError( ConfigError{
					ConfigErrorCode::TypeMismatch,
					srcFile,
					detail::joinConfigIndexPath( basePath, i ),
					item.line(),
					item.column(),
					"vec3 element must be a number",
				} );
				return {};
			}
			const double d = item.asNumber();
			constexpr double kMaxFloat = static_cast<double>( std::numeric_limits<float>::max() );
			if ( !std::isfinite( d ) || std::abs( d ) > kMaxFloat || d < lower || d > upper ) {
				std::ostringstream oss;
				oss << "vec3 component " << d << " out of allowed range [" << minElem << ", " << maxElem << ']';
				recordError( ConfigError{
					ConfigErrorCode::RangeViolation,
					srcFile,
					detail::joinConfigIndexPath( basePath, i ),
					item.line(),
					item.column(),
					oss.str(),
				} );
				return {};
			}
			elems[i] = static_cast<float>( d );
		}
		return ConfigVec3{ elems[0], elems[1], elems[2] };
	}

	template <class Vec3T>
	[[nodiscard]] Vec3T requireVec3As( std::string_view key, float minElem = -std::numeric_limits<float>::max(),
									   float maxElem = std::numeric_limits<float>::max() ) {
		const ConfigVec3 v = requireVec3( key, minElem, maxElem );
		return Vec3T{ v.x, v.y, v.z };
	}

	[[nodiscard]] const ConfigArray* requireArray( std::string_view key, size_t minLen = 0u,
												   size_t maxLen = std::numeric_limits<size_t>::max() ) {
		std::string srcFile;
		return requireArrayWithSource( key, minLen, maxLen, srcFile );
	}

	void requireFloatArray( std::string_view key, std::span<float> out, float minVal, float maxVal ) {
		std::string srcFile;
		const ConfigArray* arr = requireArrayWithSource( key, out.size(), out.size(), srcFile );
		if ( !arr )
			return;
		const double lower = detail::decimalEndpoint( minVal );
		const double upper = detail::decimalEndpoint( maxVal );
		const std::string basePath = detail::joinConfigKeyPath( prefixPath_, key );
		for ( size_t i = 0; i < arr->size(); ++i ) {
			const ConfigValue& item = ( *arr )[i];
			if ( !item.isNumber() ) {
				recordError( ConfigError{
					ConfigErrorCode::TypeMismatch,
					srcFile,
					detail::joinConfigIndexPath( basePath, i ),
					item.line(),
					item.column(),
					"expected numeric array element",
				} );
				return;
			}
			const double d = item.asNumber();
			constexpr double kMaxFloat = static_cast<double>( std::numeric_limits<float>::max() );
			if ( !std::isfinite( d ) || std::abs( d ) > kMaxFloat || d < lower || d > upper ) {
				std::ostringstream oss;
				oss << "array element " << d << " out of allowed range [" << minVal << ", " << maxVal << ']';
				recordError( ConfigError{
					ConfigErrorCode::RangeViolation,
					srcFile,
					detail::joinConfigIndexPath( basePath, i ),
					item.line(),
					item.column(),
					oss.str(),
				} );
				return;
			}
			out[i] = static_cast<float>( d );
		}
	}

	[[nodiscard]] std::vector<float> requireFloatVector( std::string_view key, size_t minLen, size_t maxLen,
														 float minVal, float maxVal ) {
		std::string srcFile;
		const ConfigArray* arr = requireArrayWithSource( key, minLen, maxLen, srcFile );
		if ( !arr )
			return {};
		std::vector<float> out( arr->size(), 0.f );
		const double lower = detail::decimalEndpoint( minVal );
		const double upper = detail::decimalEndpoint( maxVal );
		const std::string basePath = detail::joinConfigKeyPath( prefixPath_, key );
		for ( size_t i = 0; i < arr->size(); ++i ) {
			const ConfigValue& item = ( *arr )[i];
			if ( !item.isNumber() ) {
				recordError( ConfigError{
					ConfigErrorCode::TypeMismatch,
					srcFile,
					detail::joinConfigIndexPath( basePath, i ),
					item.line(),
					item.column(),
					"expected numeric array element",
				} );
				return {};
			}
			const double d = item.asNumber();
			constexpr double kMaxFloat = static_cast<double>( std::numeric_limits<float>::max() );
			if ( !std::isfinite( d ) || std::abs( d ) > kMaxFloat || d < lower || d > upper ) {
				std::ostringstream oss;
				oss << "array element " << d << " out of allowed range [" << minVal << ", " << maxVal << ']';
				recordError( ConfigError{
					ConfigErrorCode::RangeViolation,
					srcFile,
					detail::joinConfigIndexPath( basePath, i ),
					item.line(),
					item.column(),
					oss.str(),
				} );
				return {};
			}
			out[i] = static_cast<float>( d );
		}
		return out;
	}

	[[nodiscard]] std::vector<int32_t> requireIntVector( std::string_view key, size_t minLen, size_t maxLen,
														 int32_t minVal, int32_t maxVal ) {
		std::string srcFile;
		const ConfigArray* arr = requireArrayWithSource( key, minLen, maxLen, srcFile );
		if ( !arr )
			return {};
		std::vector<int32_t> out( arr->size(), 0 );
		const std::string basePath = detail::joinConfigKeyPath( prefixPath_, key );
		for ( size_t i = 0; i < arr->size(); ++i ) {
			const ConfigValue& item = ( *arr )[i];
			if ( !item.isInt() ) {
				recordError( ConfigError{
					ConfigErrorCode::TypeMismatch,
					srcFile,
					detail::joinConfigIndexPath( basePath, i ),
					item.line(),
					item.column(),
					"expected integer array element",
				} );
				return {};
			}
			const int64_t v = item.asInt();
			if ( v < static_cast<int64_t>( minVal ) || v > static_cast<int64_t>( maxVal ) ) {
				std::ostringstream oss;
				oss << "array element " << v << " out of allowed range [" << minVal << ", " << maxVal << ']';
				recordError( ConfigError{
					ConfigErrorCode::RangeViolation,
					srcFile,
					detail::joinConfigIndexPath( basePath, i ),
					item.line(),
					item.column(),
					oss.str(),
				} );
				return {};
			}
			out[i] = static_cast<int32_t>( v );
		}
		return out;
	}

	[[nodiscard]] std::vector<std::string> requireStringVector( std::string_view key, size_t minLen,
																size_t maxLen, bool allowEmptyItems = false ) {
		std::string srcFile;
		const ConfigArray* arr = requireArrayWithSource( key, minLen, maxLen, srcFile );
		if ( !arr )
			return {};
		std::vector<std::string> out;
		out.reserve( arr->size() );
		const std::string basePath = detail::joinConfigKeyPath( prefixPath_, key );
		for ( size_t i = 0; i < arr->size(); ++i ) {
			const ConfigValue& item = ( *arr )[i];
			if ( !item.isString() ) {
				recordError( ConfigError{
					ConfigErrorCode::TypeMismatch,
					srcFile,
					detail::joinConfigIndexPath( basePath, i ),
					item.line(),
					item.column(),
					"expected string array element",
				} );
				return {};
			}
			if ( !allowEmptyItems && item.asString().empty() ) {
				recordError( ConfigError{
					ConfigErrorCode::RangeViolation,
					srcFile,
					detail::joinConfigIndexPath( basePath, i ),
					item.line(),
					item.column(),
					"string array element must not be empty",
				} );
				return {};
			}
			out.push_back( item.asString() );
		}
		return out;
	}

	// Parses a required nested object with automatic finishStrict() enforcement.
	template <class Fn> void requireObject( std::string_view key, Fn&& readerFn ) {
		const ConfigMember* member = lookupRequiredMember( key );
		if ( !member )
			return;
		const ConfigValue& val = member->value;
		const std::string& srcFile = effectiveFilePath( *member );
		if ( !val.isObject() ) {
			recordTypeMismatch( key, val, "object", srcFile );
			return;
		}
		const std::string childPath = detail::joinConfigKeyPath( prefixPath_, key );
		ConfigReader child( val.asObject(), srcFile, childPath );
		readerFn( child );
		if ( auto status = child.finishStrict(); !status )
			recordError( std::move( status ).error() );
	}

	// Parses a required array of objects with per-element ConfigReader + finishStrict().
	template <class Fn>
	void requireObjectArray( std::string_view key, size_t minLen, size_t maxLen, Fn&& elemFn ) {
		std::string srcFile;
		const ConfigArray* arr = requireArrayWithSource( key, minLen, maxLen, srcFile );
		if ( !arr )
			return;
		const std::string basePath = detail::joinConfigKeyPath( prefixPath_, key );
		for ( size_t i = 0; i < arr->size(); ++i ) {
			const ConfigValue& item = ( *arr )[i];
			const std::string elemPath = detail::joinConfigIndexPath( basePath, i );
			if ( !item.isObject() ) {
				recordError( ConfigError{
					ConfigErrorCode::TypeMismatch,
					srcFile,
					elemPath,
					item.line(),
					item.column(),
					"expected object element in array",
				} );
				return;
			}
			ConfigReader child( item.asObject(), srcFile, elemPath );
			elemFn( i, child );
			if ( auto status = child.finishStrict(); !status ) {
				recordError( std::move( status ).error() );
				return;
			}
		}
	}

	// Rejects any unexpected or misspelled keys not consumed by require* calls.
	[[nodiscard]] ConfigResult<engine::fx::Unit> finishStrict() const {
		if ( firstError_.has_value() )
			return configErr<engine::fx::Unit>( *firstError_ );
		for ( size_t i = 0; i < obj_.size(); ++i ) {
			if ( consumed_[i] == 0u ) {
				const ConfigMember& m = obj_.memberAt( i );
				return configErr<engine::fx::Unit>( ConfigError{
					ConfigErrorCode::UnknownKey,
					effectiveFilePath( m ),
					detail::joinConfigKeyPath( prefixPath_, m.key ),
					m.keyLine,
					m.keyColumn,
					"unexpected/unknown config key '" + m.key + "'",
				} );
			}
		}
		return configOk<engine::fx::Unit>( engine::fx::Unit{} );
	}
};

// ============================================================================
// Mirrored Config Path Resolver
// ============================================================================

namespace detail {

[[nodiscard]] inline std::string toSnakeCaseIdentifier( std::string_view input ) {
	std::string out;
	out.reserve( input.size() + 8u );
	for ( size_t i = 0; i < input.size(); ++i ) {
		const unsigned char ch = static_cast<unsigned char>( input[i] );
		if ( std::isupper( ch ) ) {
			if ( i > 0u ) {
				const unsigned char prev = static_cast<unsigned char>( input[i - 1u] );
				const bool prevLowerOrDigit = std::islower( prev ) || std::isdigit( prev );
				const bool nextLower =
					( i + 1u < input.size() ) && std::islower( static_cast<unsigned char>( input[i + 1u] ) );
				if ( prev != '_' && ( prevLowerOrDigit || nextLower ) )
					out.push_back( '_' );
			}
			out.push_back( static_cast<char>( std::tolower( ch ) ) );
		} else {
			out.push_back( static_cast<char>( ch ) );
		}
	}
	return out;
}

[[nodiscard]] inline std::filesystem::path discoverConfigRoot( const std::filesystem::path& explicitRoot ) {
	if ( !explicitRoot.empty() ) {
		std::error_code ec;
		if ( !std::filesystem::is_directory( explicitRoot / "Engine" / "Config", ec ) &&
			 !std::filesystem::is_directory( explicitRoot / "Game" / "Config", ec ) &&
			 explicitRoot.filename() == "Config" &&
			 ( explicitRoot.parent_path().filename() == "Engine" ||
			   explicitRoot.parent_path().filename() == "Game" ) &&
			 std::filesystem::is_directory( explicitRoot, ec ) ) {
			return explicitRoot.parent_path().parent_path();
		}
		return explicitRoot;
	}
	if ( const char* envRoot = std::getenv( "ORRA_CONFIG_ROOT" ); envRoot != nullptr && *envRoot != '\0' )
		return std::filesystem::path( envRoot );

	std::error_code ec;
	std::filesystem::path cur = std::filesystem::current_path( ec );
	if ( !ec ) {
		for ( int depth = 0; depth < 5; ++depth ) {
			if ( std::filesystem::is_directory( cur / "OrraMetal" / "Engine" / "Config", ec ) ||
				 std::filesystem::is_directory( cur / "OrraMetal" / "Game" / "Config", ec ) ) {
				return cur / "OrraMetal";
			}
			if ( std::filesystem::is_directory( cur / "Engine" / "Config", ec ) ||
				 std::filesystem::is_directory( cur / "Game" / "Config", ec ) ) {
				return cur;
			}
			if ( !cur.has_parent_path() || cur.parent_path() == cur )
				break;
			cur = cur.parent_path();
		}
	}
	return std::filesystem::path( "OrraMetal" );
}

[[nodiscard]] inline ConfigResult<std::filesystem::path>
normalizeMirroredRelativeConfigPath( std::string_view modulePath ) {
	if ( modulePath.empty() ) {
		return configErr<std::filesystem::path>(
			ConfigError{ ConfigErrorCode::FileNotFound, {}, {}, 0, 0, "empty config module path" } );
	}
	if ( modulePath.front() == '/' || modulePath.front() == '\\' ||
		 modulePath.find( ".." ) != std::string_view::npos ) {
		return configErr<std::filesystem::path>( ConfigError{
			ConfigErrorCode::FileNotFound,
			std::string( modulePath ),
			{},
			0,
			0,
			"invalid config module path (absolute paths and '..' traversal are forbidden)",
		} );
	}

	const size_t slash = modulePath.find_last_of( '/' );
	const std::string_view dirPart =
		( slash == std::string_view::npos ) ? std::string_view{} : modulePath.substr( 0u, slash );
	std::string_view leafPart =
		( slash == std::string_view::npos ) ? modulePath : modulePath.substr( slash + 1u );
	if ( leafPart.empty() ) {
		return configErr<std::filesystem::path>( ConfigError{
			ConfigErrorCode::FileNotFound,
			std::string( modulePath ),
			{},
			0,
			0,
			"config module path must end with a module filename",
		} );
	}

	constexpr std::string_view kSuffix = "_config.json";
	std::string fileName;
	if ( leafPart.size() > kSuffix.size() && leafPart.substr( leafPart.size() - kSuffix.size() ) == kSuffix ) {
		fileName = toSnakeCaseIdentifier( leafPart.substr( 0u, leafPart.size() - kSuffix.size() ) );
		fileName.append( kSuffix );
	} else {
		if ( leafPart.size() > 5u && leafPart.substr( leafPart.size() - 5u ) == ".json" )
			leafPart = leafPart.substr( 0u, leafPart.size() - 5u );
		fileName = toSnakeCaseIdentifier( leafPart );
		fileName.append( kSuffix );
	}

	std::filesystem::path out;
	if ( !dirPart.empty() )
		out /= std::filesystem::path( dirPart );
	out /= fileName;
	return configOk<std::filesystem::path>( std::move( out ) );
}

[[nodiscard]] inline ConfigResult<std::filesystem::path>
resolveMirroredConfigPathResult( std::string_view domainFolder, std::string_view modulePath,
								 const std::filesystem::path& explicitRoot ) {
	auto rel = normalizeMirroredRelativeConfigPath( modulePath );
	if ( !rel )
		return rel;
	return configOk<std::filesystem::path>( discoverConfigRoot( explicitRoot ) / domainFolder / "Config" /
											rel.value() );
}

[[nodiscard]] inline std::vector<std::filesystem::path> parseOverrideEnvDirs() {
	std::vector<std::filesystem::path> dirs;
	const char* raw = std::getenv( "ORRA_CONFIG_OVERRIDES" );
	if ( raw == nullptr || *raw == '\0' )
		return dirs;
	const std::string_view view( raw );
	size_t pos = 0u;
	while ( pos <= view.size() ) {
		const size_t sep = view.find( ':', pos );
		const std::string_view item =
			( sep == std::string_view::npos ) ? view.substr( pos ) : view.substr( pos, sep - pos );
		if ( !item.empty() )
			dirs.emplace_back( item );
		if ( sep == std::string_view::npos )
			break;
		pos = sep + 1u;
	}
	return dirs;
}

// Collects matching external override patch files in ascending precedence order:
//   1. Optional application data directory
//   2. ORRA_CONFIG_OVERRIDES env directories (colon-separated, left-to-right)
//   3. Programmatically registered override search roots (in registration order)
// Within each directory `dir`, checks (lowest -> highest specificity):
//   - <dir>/<Subdir>/<snake>_config.json
//   - <dir>/<Domain>/<Subdir>/<snake>_config.json
//   - <dir>/<Domain>/Config/<Subdir>/<snake>_config.json
[[nodiscard]] inline std::vector<std::filesystem::path> collectOverrideFilesFor(
	std::string_view domainFolder, const std::filesystem::path& mirroredRelPath,
	const std::filesystem::path& basePath, const std::vector<std::filesystem::path>& registeredRoots,
	const std::filesystem::path& applicationRoot = {}, const ConfigPresetStack& presets = {},
	std::vector<std::pair<size_t, const ConfigPresetLayer*>>* inlineLayers = nullptr ) {
	std::vector<std::filesystem::path> result;
	if ( mirroredRelPath.empty() )
		return result;

	auto appendDirCandidates = [&]( const std::filesystem::path& dir ) {
		if ( dir.empty() )
			return;
		std::array<std::filesystem::path, 3> candidates = {
			dir / mirroredRelPath,
			domainFolder.empty() ? std::filesystem::path{} : ( dir / domainFolder / mirroredRelPath ),
			domainFolder.empty() ? std::filesystem::path{}
								 : ( dir / domainFolder / "Config" / mirroredRelPath ),
		};
		for ( const auto& cand : candidates ) {
			if ( cand.empty() )
				continue;
			std::error_code ec;
			if ( !std::filesystem::exists( cand, ec ) || ec )
				continue;
			if ( !basePath.empty() ) {
				std::error_code eqEc;
				if ( std::filesystem::equivalent( cand, basePath, eqEc ) && !eqEc )
					continue;
			}
			result.push_back( cand );
		}
	};

	// Presets provide authored starting values. The project's sparse
	// corrections and all higher-precedence session layers remain overrideable.
	if ( presets ) {
		for ( const auto& layer : *presets ) {
			if ( !layer.modules )
				appendDirCandidates( layer.manifest.file.parent_path() );
			else if ( inlineLayers && domainFolder == "Engine" )
				inlineLayers->emplace_back( result.size(), &layer );
		}
	}
	appendDirCandidates( applicationRoot );
	const auto envDirs = parseOverrideEnvDirs();
	for ( const auto& dir : envDirs )
		appendDirCandidates( dir );
	for ( const auto& dir : registeredRoots )
		appendDirCandidates( dir );
	return result;
}

[[nodiscard]] inline std::string canonicalOverrideKey( std::string_view domainFolder,
													   std::string_view moduleRelPath ) {
	auto rel = normalizeMirroredRelativeConfigPath( moduleRelPath );
	std::string out;
	if ( !domainFolder.empty() ) {
		out.append( domainFolder );
		out.push_back( '/' );
	}
	if ( rel )
		out.append( rel.value().generic_string() );
	else
		out.append( moduleRelPath );
	return out;
}

[[nodiscard]] inline std::string canonicalOverrideKeyFromLoadKey( std::string_view key ) {
	if ( key.size() > 7u && key.substr( 0u, 7u ) == "Engine/" )
		return canonicalOverrideKey( "Engine", key.substr( 7u ) );
	if ( key.size() > 5u && key.substr( 0u, 5u ) == "Game/" )
		return canonicalOverrideKey( "Game", key.substr( 5u ) );
	return std::string( key );
}

} // namespace detail

// Deterministic search order:
//   1. explicitRoot (if non-empty)
//   2. ORRA_CONFIG_ROOT environment variable (if set and non-empty)
//   3. Repo-relative path (OrraMetal/Engine/Config or Engine/Config)
[[nodiscard]] inline std::filesystem::path
resolveEngineConfigPath( std::string_view modulePath, const std::filesystem::path& explicitRoot = {} ) {
	return requireConfigOrThrow(
		detail::resolveMirroredConfigPathResult( "Engine", modulePath, explicitRoot ) );
}

[[nodiscard]] inline std::filesystem::path
resolveGameConfigPath( std::string_view modulePath, const std::filesystem::path& explicitRoot = {} ) {
	return requireConfigOrThrow( detail::resolveMirroredConfigPathResult( "Game", modulePath, explicitRoot ) );
}

// ============================================================================
// Versioned, Cache-Line-Aligned, Zero-Allocation-Read ConfigRegistry
// ============================================================================

template <class T>
concept ConfigSchema =
	std::is_move_constructible_v<T> && requires( const ConfigObject& obj, std::string_view path ) {
		{ T::fromConfig( obj, path ) } -> std::same_as<ConfigResult<T>>;
	};

enum class ReloadStatus : uint8_t {
	Unchanged,
	Reloaded,
};

struct ReloadAllSummary {
	size_t checked = 0;
	size_t reloaded = 0;
	std::vector<ConfigError> errors{};
};

class ConfigRegistry {
	template <class T> struct alignas( kConfigCacheLineBytes ) AlignedBox {
		T value;
	};

	struct FileStamp {
		int64_t mtimeSec = 0;
		int64_t mtimeNsec = 0;
		uint64_t sizeBytes = 0;
		uint64_t inode = 0;
		bool valid = false;

		[[nodiscard]] bool operator==( const FileStamp& ) const noexcept = default;
	};

	struct BoxOwner {
		void* ptr = nullptr;
		void ( *destroy )( void* ) noexcept = nullptr;

		BoxOwner() = default;
		BoxOwner( void* p, void ( *d )( void* ) noexcept ) noexcept : ptr( p ), destroy( d ) {}
		BoxOwner( const BoxOwner& ) = delete;
		BoxOwner& operator=( const BoxOwner& ) = delete;
		BoxOwner( BoxOwner&& other ) noexcept
			: ptr( std::exchange( other.ptr, nullptr ) ), destroy( std::exchange( other.destroy, nullptr ) ) {}
		BoxOwner& operator=( BoxOwner&& other ) noexcept {
			if ( this != &other ) {
				reset();
				ptr = std::exchange( other.ptr, nullptr );
				destroy = std::exchange( other.destroy, nullptr );
			}
			return *this;
		}
		~BoxOwner() noexcept { reset(); }

		void reset() noexcept {
			if ( ptr != nullptr && destroy != nullptr )
				destroy( ptr );
			ptr = nullptr;
			destroy = nullptr;
		}

		[[nodiscard]] void* release() noexcept {
			destroy = nullptr;
			return std::exchange( ptr, nullptr );
		}
	};

	struct OverlayFileStamp {
		std::filesystem::path path{};
		FileStamp stamp{};

		[[nodiscard]] bool operator==( const OverlayFileStamp& ) const noexcept = default;
	};

	struct Slot {
		std::string key{};
		std::filesystem::path filePath{};
		std::string domainFolder{};
		std::filesystem::path mirroredRelPath{};
		size_t typeId = 0;
		uint32_t nextInBucket = kInvalidConfigSlot;
		FileStamp lastStamp{};
		std::vector<OverlayFileStamp> overlayStamps{};
		std::vector<ConfigInput> inputs{};
		uint64_t appliedOverrideRevision = 0u;
		std::atomic<void*> currentPtr{ nullptr };
		std::atomic<uint64_t> generation{ 0u };
		ConfigResult<BoxOwner> ( *parseBox )( const ConfigObject&, std::string_view ) = nullptr;
		void ( *destroyBox )( void* ) noexcept = nullptr;
	};

	static uint64_t nextInstanceId() noexcept {
		static std::atomic<uint64_t> counter{ 1u };
		return counter.fetch_add( 1u, std::memory_order_relaxed );
	}

public:
	using DestroyHook = void ( * )( uint64_t instanceId ) noexcept;

private:
	static std::array<std::atomic<DestroyHook>, 8>& destroyHooks() noexcept {
		static std::array<std::atomic<DestroyHook>, 8> hooks{};
		return hooks;
	}

	const uint64_t instanceId_ = nextInstanceId();
	const std::filesystem::path applicationRoot_;
	ConfigFingerprint identify_ = nullptr;
	std::filesystem::path rootOverride_{};
	ConfigPresetStack presetDefaults_{};
	std::vector<std::filesystem::path> overrideSearchRoots_{};
	std::vector<std::pair<std::string, std::string>> programmaticOverrides_{};
	std::atomic<uint64_t> overrideRevision_{ 0u };
	std::deque<Slot> slots_{};
	FlatHashMap<uint64_t, uint32_t> keyBuckets_{};
	std::vector<uint32_t> typePrimarySlots_{};
	std::vector<BoxOwner> retiredBoxes_{};
	std::atomic<uint64_t> generation_{ 0u };
	mutable std::shared_mutex writeMutex_{};

	struct ResolvedOverlayState {
		ConfigPresetStack presetDefaults{};
		std::vector<std::filesystem::path> searchRoots{};
		std::optional<std::string> programmaticPatch{};
		uint64_t overrideRevision = 0u;
	};

	[[nodiscard]] ResolvedOverlayState
	captureOverlayState( std::string_view key, std::string_view domainFolder,
						 const std::filesystem::path& mirroredRelPath ) const {
		std::shared_lock<std::shared_mutex> lock( writeMutex_ );
		ResolvedOverlayState state{};
		state.presetDefaults = presetDefaults_;
		state.searchRoots = overrideSearchRoots_;
		state.overrideRevision = overrideRevision_.load( std::memory_order_acquire );

		const std::string canonicalKey =
			!mirroredRelPath.empty()
				? ( domainFolder.empty()
						? mirroredRelPath.generic_string()
						: ( std::string( domainFolder ) + "/" + mirroredRelPath.generic_string() ) )
				: detail::canonicalOverrideKeyFromLoadKey( key );
		for ( const auto& [k, patch] : programmaticOverrides_ ) {
			if ( k == canonicalKey || k == key ) {
				state.programmaticPatch = patch;
				break;
			}
		}
		return state;
	}

	// Applies multi-layer overrides on top of `targetObj` in strict ascending precedence:
	//   1. Base config object and optional application data (lowest)
	//   2. ORRA_CONFIG_OVERRIDES env directories (colon-separated, left-to-right)
	//   3. ConfigRegistry::addOverrideSearchRoot(dir) directories (in registration order)
	//   4. Programmatic runtime JSON patch (`setEngineOverrideJson` / `setGameOverrideJson`) (highest)
	[[nodiscard]] ConfigResult<engine::fx::Unit>
	applyOverlayLayersInPlace( ConfigObject& targetObj, std::string_view key, std::string_view domainFolder,
							   const std::filesystem::path& mirroredRelPath,
							   const std::filesystem::path& basePath, const ResolvedOverlayState& overlayState,
							   std::vector<OverlayFileStamp>& outOverlayStamps,
							   std::vector<ConfigInput>& inputs ) const {
		outOverlayStamps.clear();
		std::vector<std::pair<size_t, const ConfigPresetLayer*>> inlineLayers;
		const auto overlayFiles =
			detail::collectOverrideFilesFor( domainFolder, mirroredRelPath, basePath, overlayState.searchRoots,
											 applicationRoot_, overlayState.presetDefaults, &inlineLayers );

		// Insert catalog entries at their selected position, including
		// consecutive entries and stacks with no matching files. The source
		// bytes are already recorded once, on the selected preset itself.
		size_t patch = 0;
		for ( size_t i = 0;; ++i ) {
			while ( patch < inlineLayers.size() && inlineLayers[patch].first == i ) {
				const auto& layer = *inlineLayers[patch++].second;
				const auto& entries = *layer.modules;
				const auto module = mirroredRelPath.generic_string();
				auto it = std::lower_bound(
					entries.begin(), entries.end(), module,
					[]( const auto& entry, const auto& target ) { return entry.moduleRelPath < target; } );
				if ( it == entries.end() || it->moduleRelPath != module )
					continue;
				auto st = detail::mergeConfigObjectInPlace(
					targetObj, it->patch, layer.manifest.file.string() + "#" + layer.id, {}, 0u );
				if ( !st )
					return st;
			}
			if ( i == overlayFiles.size() )
				break;
			const auto& ovPath = overlayFiles[i];
			auto stamp = readFileStamp( ovPath );
			if ( !stamp )
				return configErr<engine::fx::Unit>( std::move( stamp ).error() );
			auto ovDoc = parseConfigFile( ovPath, identify_, inputs );
			if ( !ovDoc )
				return configErr<engine::fx::Unit>( std::move( ovDoc ).error() );
			if ( !ovDoc.value().isObject() ) {
				return configErr<engine::fx::Unit>( ConfigError{
					ConfigErrorCode::TypeMismatch,
					ovPath.string(),
					std::string( key ),
					ovDoc.value().line(),
					ovDoc.value().column(),
					"config override root JSON value must be an object",
				} );
			}
			auto st = detail::mergeConfigObjectInPlace( targetObj, ovDoc.value().asObject(), ovPath.string(),
														{}, 0u );
			if ( !st )
				return st;
			outOverlayStamps.push_back( OverlayFileStamp{ ovPath, stamp.value() } );
		}

		if ( overlayState.programmaticPatch.has_value() ) {
			const std::string virtualSource = "<override:" + std::string( key ) + ">";
			if ( identify_ )
				inputs.push_back( { {}, identify_( *overlayState.programmaticPatch ) } );
			auto patchDoc = parseConfigJson( *overlayState.programmaticPatch, virtualSource );
			if ( !patchDoc )
				return configErr<engine::fx::Unit>( std::move( patchDoc ).error() );
			if ( !patchDoc.value().isObject() ) {
				return configErr<engine::fx::Unit>( ConfigError{
					ConfigErrorCode::TypeMismatch,
					virtualSource,
					std::string( key ),
					patchDoc.value().line(),
					patchDoc.value().column(),
					"programmatic config override root JSON value must be an object",
				} );
			}
			auto st = detail::mergeConfigObjectInPlace( targetObj, patchDoc.value().asObject(), virtualSource,
														{}, 0u );
			if ( !st )
				return st;
		}

		return configOk<engine::fx::Unit>( engine::fx::Unit{} );
	}

	static ConfigResult<FileStamp> readFileStamp( const std::filesystem::path& path ) {
		struct stat st{};
		if ( ::stat( path.c_str(), &st ) != 0 ) {
			const ConfigErrorCode code = ( errno == ENOENT || errno == ENOTDIR ) ? ConfigErrorCode::FileNotFound
																				 : ConfigErrorCode::ReadError;
			return configErr<FileStamp>(
				ConfigError{ code, path.string(), {}, 0, 0, "failed to stat config file" } );
		}
		FileStamp stamp{};
#if defined( __APPLE__ )
		stamp.mtimeSec = static_cast<int64_t>( st.st_mtimespec.tv_sec );
		stamp.mtimeNsec = static_cast<int64_t>( st.st_mtimespec.tv_nsec );
#else
		stamp.mtimeSec = static_cast<int64_t>( st.st_mtim.tv_sec );
		stamp.mtimeNsec = static_cast<int64_t>( st.st_mtim.tv_nsec );
#endif
		stamp.sizeBytes = static_cast<uint64_t>( st.st_size );
		stamp.inode = static_cast<uint64_t>( st.st_ino );
		stamp.valid = true;
		return configOk<FileStamp>( stamp );
	}

	template <ConfigSchema T> static void destroyBoxForType( void* ptr ) noexcept {
		delete static_cast<AlignedBox<T>*>( ptr );
	}

	template <ConfigSchema T>
	static ConfigResult<BoxOwner> parseBoxForType( const ConfigObject& obj, std::string_view path ) {
		auto parsed = T::fromConfig( obj, path );
		if ( !parsed )
			return configErr<BoxOwner>( std::move( parsed ).error() );
		auto* box = new AlignedBox<T>{ std::move( parsed ).value() };
		return configOk<BoxOwner>( BoxOwner( static_cast<void*>( box ), &destroyBoxForType<T> ) );
	}

	[[nodiscard]] uint32_t findSlotIndex( std::string_view key ) const noexcept {
		const uint64_t h = detail::hashConfigKey64( key );
		const uint32_t* head = keyBuckets_.findPtr( h );
		if ( !head )
			return kInvalidConfigSlot;
		uint32_t idx = *head;
		while ( idx != kInvalidConfigSlot ) {
			if ( slots_[idx].key == key )
				return idx;
			idx = slots_[idx].nextInBucket;
		}
		return kInvalidConfigSlot;
	}

	template <ConfigSchema T>
	ConfigResult<const T*>
	commitLoadedBox( std::string_view key, const std::filesystem::path& filePath, FileStamp stamp,
					 BoxOwner newBox, std::string domainFolder = {}, std::filesystem::path mirroredRelPath = {},
					 std::vector<OverlayFileStamp> overlayStamps = {}, uint64_t appliedOverrideRev = 0u,
					 std::vector<ConfigInput> inputs = {} ) {
		std::unique_lock<std::shared_mutex> lock( writeMutex_ );
		const size_t tid = detail::configTypeIndex<T>();

		uint32_t idx = findSlotIndex( key );
		if ( idx != kInvalidConfigSlot ) {
			Slot& slot = slots_[idx];
			if ( slot.typeId != tid ) {
				return configErr<const T*>( ConfigError{
					ConfigErrorCode::TypeMismatch,
					filePath.string(),
					std::string( key ),
					0,
					0,
					"config key already registered with a different schema type",
				} );
			}
			retiredBoxes_.reserve( retiredBoxes_.size() + 1u );
			void* rawNew = newBox.release();
			void* oldBox = slot.currentPtr.exchange( rawNew, std::memory_order_acq_rel );
			if ( oldBox != nullptr )
				retiredBoxes_.emplace_back( oldBox, slot.destroyBox );
			slot.filePath = filePath;
			slot.domainFolder = std::move( domainFolder );
			slot.mirroredRelPath = std::move( mirroredRelPath );
			slot.lastStamp = stamp;
			slot.overlayStamps = std::move( overlayStamps );
			slot.inputs = std::move( inputs );
			slot.appliedOverrideRevision = appliedOverrideRev;
			slot.generation.fetch_add( 1u, std::memory_order_release );
			generation_.fetch_add( 1u, std::memory_order_release );
			return configOk<const T*>( &static_cast<const AlignedBox<T>*>( rawNew )->value );
		}

		idx = static_cast<uint32_t>( slots_.size() );
		const uint64_t h = detail::hashConfigKey64( key );
		uint32_t prevHead = kInvalidConfigSlot;
		if ( const uint32_t* existingHead = keyBuckets_.findPtr( h ) )
			prevHead = *existingHead;

		if ( tid >= typePrimarySlots_.size() )
			typePrimarySlots_.resize( tid + 1u, kInvalidConfigSlot );

		Slot& slot = slots_.emplace_back();
		slot.key = std::string( key );
		slot.filePath = filePath;
		slot.domainFolder = std::move( domainFolder );
		slot.mirroredRelPath = std::move( mirroredRelPath );
		slot.typeId = tid;
		slot.nextInBucket = prevHead;
		slot.lastStamp = stamp;
		slot.overlayStamps = std::move( overlayStamps );
		slot.inputs = std::move( inputs );
		slot.appliedOverrideRevision = appliedOverrideRev;
		slot.parseBox = &parseBoxForType<T>;
		slot.destroyBox = &destroyBoxForType<T>;

		keyBuckets_.insert_or_assign( h, idx );
		if ( typePrimarySlots_[tid] == kInvalidConfigSlot )
			typePrimarySlots_[tid] = idx;

		void* rawNew = newBox.release();
		slot.currentPtr.store( rawNew, std::memory_order_release );
		slot.generation.store( 1u, std::memory_order_release );
		generation_.fetch_add( 1u, std::memory_order_release );
		return configOk<const T*>( &static_cast<const AlignedBox<T>*>( rawNew )->value );
	}

	template <ConfigSchema T>
	[[nodiscard]] ConfigResult<const T*>
	loadFileWithOverlays( std::string_view key, const std::filesystem::path& filePath,
						  std::string_view domainFolder, const std::filesystem::path& mirroredRelPath ) {
		auto stamp = readFileStamp( filePath );
		if ( !stamp )
			return configErr<const T*>( std::move( stamp ).error() );

		std::vector<ConfigInput> inputs;
		auto doc = parseConfigFile( filePath, identify_, inputs );
		if ( !doc )
			return configErr<const T*>( std::move( doc ).error() );
		if ( !doc.value().isObject() ) {
			return configErr<const T*>( ConfigError{
				ConfigErrorCode::TypeMismatch,
				filePath.string(),
				{},
				doc.value().line(),
				doc.value().column(),
				"config root JSON value must be an object",
			} );
		}

		ConfigValue rootVal = std::move( doc ).value();
		const ResolvedOverlayState overlayState = captureOverlayState( key, domainFolder, mirroredRelPath );
		std::vector<OverlayFileStamp> overlayStamps{};
		auto mergedRes =
			applyOverlayLayersInPlace( rootVal.asObjectMutable(), key, domainFolder, mirroredRelPath, filePath,
									   overlayState, overlayStamps, inputs );
		if ( !mergedRes )
			return configErr<const T*>( std::move( mergedRes ).error() );

		auto boxed = parseBoxForType<T>( rootVal.asObject(), filePath.string() );
		if ( !boxed )
			return configErr<const T*>( std::move( boxed ).error() );
		return commitLoadedBox<T>( key, filePath, stamp.value(), std::move( boxed ).value(),
								   std::string( domainFolder ), mirroredRelPath, std::move( overlayStamps ),
								   overlayState.overrideRevision, std::move( inputs ) );
	}

	struct StagingTag {};
	ConfigRegistry( StagingTag, std::filesystem::path appRoot, ConfigFingerprint identify,
					std::filesystem::path rootOverride )
		: applicationRoot_( std::move( appRoot ) ), identify_( identify ),
		  rootOverride_( std::move( rootOverride ) ) {}

public:
	explicit ConfigRegistry( std::filesystem::path rootOverride = {}, ConfigFingerprint identify = nullptr,
							 std::filesystem::path applicationOverrides = {} )
		: applicationRoot_( applicationOverrides.empty()
								? std::filesystem::path{}
								: detail::discoverConfigRoot( rootOverride ) / applicationOverrides ),
		  identify_( identify ), rootOverride_( std::move( rootOverride ) ) {}

	[[nodiscard]] std::unique_ptr<ConfigRegistry> createValidationStaging() const {
		std::shared_lock<std::shared_mutex> lock( writeMutex_ );
		std::unique_ptr<ConfigRegistry> staging(
			new ConfigRegistry( StagingTag{}, applicationRoot_, identify_, rootOverride_ ) );
		staging->presetDefaults_ = presetDefaults_;
		staging->overrideSearchRoots_ = overrideSearchRoots_;
		staging->programmaticOverrides_ = programmaticOverrides_;
		staging->overrideRevision_.store( overrideRevision_.load( std::memory_order_acquire ),
										  std::memory_order_release );
		return staging;
	}

	// Atomically validates all staged slots against live slot types and override revision,
	// then publishes every staged entry in one lock-protected transaction (zero partial commits).
	// Invariant: if the live override revision changed since staging was created, commit is
	// ALWAYS rejected (even when staleOverrideRevisionOut == nullptr), leaving all live slots
	// intact and returning ConfigErrorCode::ConcurrentModification.
	[[nodiscard]] ConfigResult<engine::fx::Unit>
	commitValidatedStaging( ConfigRegistry& staging, bool* staleOverrideRevisionOut = nullptr ) {
		std::unique_lock<std::shared_mutex> lock( writeMutex_ );
		if ( staleOverrideRevisionOut != nullptr )
			*staleOverrideRevisionOut = false;

		const uint64_t liveOverrideRev = overrideRevision_.load( std::memory_order_acquire );
		const uint64_t stagedOverrideRev = staging.overrideRevision_.load( std::memory_order_acquire );
		if ( liveOverrideRev != stagedOverrideRev ) {
			if ( staleOverrideRevisionOut != nullptr )
				*staleOverrideRevisionOut = true;
			return configErr<engine::fx::Unit>( ConfigError{
				ConfigErrorCode::ConcurrentModification,
				{},
				{},
				0u,
				0u,
				"staged config bundle override revision is stale; concurrent override modification detected",
			} );
		}

		size_t maxTypeId = 0u;
		size_t existingCount = 0u;
		for ( const Slot& st : staging.slots_ ) {
			const uint32_t liveIdx = findSlotIndex( st.key );
			if ( liveIdx != kInvalidConfigSlot ) {
				if ( slots_[liveIdx].typeId != st.typeId ) {
					return configErr<engine::fx::Unit>( ConfigError{
						ConfigErrorCode::TypeMismatch,
						st.filePath.string(),
						st.key,
						0,
						0,
						"config key already registered with a different schema type",
					} );
				}
				++existingCount;
			}
			if ( st.typeId > maxTypeId )
				maxTypeId = st.typeId;
		}

		if ( staging.slots_.empty() )
			return configOk<engine::fx::Unit>( engine::fx::Unit{} );

		retiredBoxes_.reserve( retiredBoxes_.size() + existingCount );
		if ( maxTypeId >= typePrimarySlots_.size() )
			typePrimarySlots_.resize( maxTypeId + 1u, kInvalidConfigSlot );

		for ( Slot& st : staging.slots_ ) {
			void* rawNew = st.currentPtr.exchange( nullptr, std::memory_order_acq_rel );
			if ( rawNew == nullptr )
				continue;

			uint32_t idx = findSlotIndex( st.key );
			if ( idx != kInvalidConfigSlot ) {
				Slot& slot = slots_[idx];
				void* oldBox = slot.currentPtr.exchange( rawNew, std::memory_order_acq_rel );
				if ( oldBox != nullptr )
					retiredBoxes_.emplace_back( oldBox, slot.destroyBox );
				slot.filePath = std::move( st.filePath );
				slot.domainFolder = std::move( st.domainFolder );
				slot.mirroredRelPath = std::move( st.mirroredRelPath );
				slot.lastStamp = st.lastStamp;
				slot.overlayStamps = std::move( st.overlayStamps );
				slot.inputs = std::move( st.inputs );
				slot.appliedOverrideRevision = st.appliedOverrideRevision;
				slot.generation.fetch_add( 1u, std::memory_order_release );
				generation_.fetch_add( 1u, std::memory_order_release );
				continue;
			}

			idx = static_cast<uint32_t>( slots_.size() );
			const uint64_t h = detail::hashConfigKey64( st.key );
			uint32_t prevHead = kInvalidConfigSlot;
			if ( const uint32_t* existingHead = keyBuckets_.findPtr( h ) )
				prevHead = *existingHead;

			Slot& slot = slots_.emplace_back();
			slot.key = std::move( st.key );
			slot.filePath = std::move( st.filePath );
			slot.domainFolder = std::move( st.domainFolder );
			slot.mirroredRelPath = std::move( st.mirroredRelPath );
			slot.typeId = st.typeId;
			slot.nextInBucket = prevHead;
			slot.lastStamp = st.lastStamp;
			slot.overlayStamps = std::move( st.overlayStamps );
			slot.inputs = std::move( st.inputs );
			slot.appliedOverrideRevision = st.appliedOverrideRevision;
			slot.parseBox = st.parseBox;
			slot.destroyBox = st.destroyBox;

			keyBuckets_.insert_or_assign( h, idx );
			if ( typePrimarySlots_[slot.typeId] == kInvalidConfigSlot )
				typePrimarySlots_[slot.typeId] = idx;

			slot.currentPtr.store( rawNew, std::memory_order_release );
			slot.generation.store( 1u, std::memory_order_release );
			generation_.fetch_add( 1u, std::memory_order_release );
		}

		return configOk<engine::fx::Unit>( engine::fx::Unit{} );
	}

	// Publication is paired with the typed value. A rejected replacement
	// leaves both the value and its previous ordered source list intact.
	[[nodiscard]] std::vector<ConfigSources> sourceSnapshot() const {
		std::shared_lock<std::shared_mutex> lock( writeMutex_ );
		std::vector<ConfigSources> result;
		if ( !identify_ )
			return result;
		result.reserve( slots_.size() );
		for ( const auto& slot : slots_ ) {
			std::filesystem::path relative;
			if ( !slot.domainFolder.empty() )
				relative = std::filesystem::path( slot.domainFolder ) / "Config" / slot.mirroredRelPath;
			result.push_back( { slot.key, std::move( relative ), slot.inputs } );
		}
		return result;
	}
	ConfigRegistry( const ConfigRegistry& ) = delete;
	ConfigRegistry& operator=( const ConfigRegistry& ) = delete;
	ConfigRegistry( ConfigRegistry&& ) = delete;
	ConfigRegistry& operator=( ConfigRegistry&& ) = delete;

	~ConfigRegistry() noexcept {
		for ( auto& hookSlot : destroyHooks() ) {
			if ( DestroyHook hook = hookSlot.load( std::memory_order_acquire ) )
				hook( instanceId_ );
		}
		for ( Slot& slot : slots_ ) {
			void* ptr = slot.currentPtr.exchange( nullptr, std::memory_order_acq_rel );
			if ( ptr != nullptr && slot.destroyBox != nullptr )
				slot.destroyBox( ptr );
		}
		retiredBoxes_.clear();
	}

	static void registerDestroyHook( DestroyHook hook ) noexcept {
		if ( !hook )
			return;
		for ( auto& hookSlot : destroyHooks() ) {
			DestroyHook existing = hookSlot.load( std::memory_order_acquire );
			if ( existing == hook )
				return;
			if ( existing == nullptr &&
				 hookSlot.compare_exchange_strong( existing, hook, std::memory_order_acq_rel,
												   std::memory_order_acquire ) ) {
				return;
			}
			if ( existing == hook )
				return;
		}
	}

	[[nodiscard]] uint64_t instanceId() const noexcept { return instanceId_; }
	[[nodiscard]] const std::filesystem::path& rootOverride() const noexcept { return rootOverride_; }
	[[nodiscard]] uint64_t generation() const noexcept { return generation_.load( std::memory_order_acquire ); }

	[[nodiscard]] uint64_t keyGeneration( std::string_view key ) const noexcept {
		std::shared_lock<std::shared_mutex> lock( writeMutex_ );
		const uint32_t idx = findSlotIndex( key );
		return idx == kInvalidConfigSlot ? 0u : slots_[idx].generation.load( std::memory_order_acquire );
	}

	[[nodiscard]] bool contains( std::string_view key ) const noexcept {
		std::shared_lock<std::shared_mutex> lock( writeMutex_ );
		return findSlotIndex( key ) != kInvalidConfigSlot;
	}

	[[nodiscard]] size_t size() const noexcept {
		std::shared_lock<std::shared_mutex> lock( writeMutex_ );
		return slots_.size();
	}

	// ========================================================================
	// External & Programmatic Partial-Override Layering API
	// Precedence (highest wins):
	//   1. Programmatic JSON patch (`setEngineOverrideJson` / `setGameOverrideJson` / `setOverrideJson`)
	//   2. Registered override directories (`addOverrideSearchRoot`, later-added wins)
	//   3. `ORRA_CONFIG_OVERRIDES` env directories (`:`-separated, later entry wins)
	//   4. Base mirrored defaults (`Engine/Config/...` and `Game/Config/...`)
	// ========================================================================

	// A stack is published as one revision. ConfigRegistry clients opt into
	// this layer through PresetLibrary, leaving session search roots intact.
	[[nodiscard]] ConfigFingerprint fingerprintFunction() const noexcept { return identify_; }
	[[nodiscard]] ConfigPresetStack presetLayers() const {
		std::shared_lock<std::shared_mutex> lock( writeMutex_ );
		return presetDefaults_;
	}
	[[nodiscard]] ConfigPresetStack replacePresetDefaults( ConfigPresetStack next ) {
		std::unique_lock<std::shared_mutex> lock( writeMutex_ );
		next.swap( presetDefaults_ );
		overrideRevision_.fetch_add( 1u, std::memory_order_release );
		return next;
	}

	void addOverrideSearchRoot( std::filesystem::path dir ) {
		if ( dir.empty() )
			return;
		std::unique_lock<std::shared_mutex> lock( writeMutex_ );
		overrideSearchRoots_.push_back( std::move( dir ) );
		overrideRevision_.fetch_add( 1u, std::memory_order_release );
	}

	void clearOverrideSearchRoots() {
		std::unique_lock<std::shared_mutex> lock( writeMutex_ );
		overrideSearchRoots_.clear();
		overrideRevision_.fetch_add( 1u, std::memory_order_release );
	}

	[[nodiscard]] std::vector<std::filesystem::path> overrideSearchRoots() const {
		std::shared_lock<std::shared_mutex> lock( writeMutex_ );
		return overrideSearchRoots_;
	}

	[[nodiscard]] std::vector<std::pair<std::string, std::string>> programmaticOverridesSnapshot() const {
		std::shared_lock<std::shared_mutex> lock( writeMutex_ );
		return programmaticOverrides_;
	}

	void replaceOverrides( std::vector<std::filesystem::path> searchRoots,
						   std::vector<std::pair<std::string, std::string>> programmaticOverrides ) {
		std::unique_lock<std::shared_mutex> lock( writeMutex_ );
		overrideSearchRoots_ = std::move( searchRoots );
		programmaticOverrides_ = std::move( programmaticOverrides );
		overrideRevision_.fetch_add( 1u, std::memory_order_release );
	}

	void setOverrideJson( std::string_view key, std::string jsonPatch ) {
		const std::string canonical = detail::canonicalOverrideKeyFromLoadKey( key );
		std::unique_lock<std::shared_mutex> lock( writeMutex_ );
		for ( auto& [k, existing] : programmaticOverrides_ ) {
			if ( k == canonical ) {
				existing = std::move( jsonPatch );
				overrideRevision_.fetch_add( 1u, std::memory_order_release );
				return;
			}
		}
		programmaticOverrides_.emplace_back( canonical, std::move( jsonPatch ) );
		overrideRevision_.fetch_add( 1u, std::memory_order_release );
	}

	void setEngineOverrideJson( std::string_view moduleRelPath, std::string jsonPatch ) {
		const std::string canonical = detail::canonicalOverrideKey( "Engine", moduleRelPath );
		std::unique_lock<std::shared_mutex> lock( writeMutex_ );
		for ( auto& [k, existing] : programmaticOverrides_ ) {
			if ( k == canonical ) {
				existing = std::move( jsonPatch );
				overrideRevision_.fetch_add( 1u, std::memory_order_release );
				return;
			}
		}
		programmaticOverrides_.emplace_back( canonical, std::move( jsonPatch ) );
		overrideRevision_.fetch_add( 1u, std::memory_order_release );
	}

	void setGameOverrideJson( std::string_view moduleRelPath, std::string jsonPatch ) {
		const std::string canonical = detail::canonicalOverrideKey( "Game", moduleRelPath );
		std::unique_lock<std::shared_mutex> lock( writeMutex_ );
		for ( auto& [k, existing] : programmaticOverrides_ ) {
			if ( k == canonical ) {
				existing = std::move( jsonPatch );
				overrideRevision_.fetch_add( 1u, std::memory_order_release );
				return;
			}
		}
		programmaticOverrides_.emplace_back( canonical, std::move( jsonPatch ) );
		overrideRevision_.fetch_add( 1u, std::memory_order_release );
	}

	void clearProgrammaticOverrides() {
		std::unique_lock<std::shared_mutex> lock( writeMutex_ );
		programmaticOverrides_.clear();
		overrideRevision_.fetch_add( 1u, std::memory_order_release );
	}

	void clearOverrides() {
		std::unique_lock<std::shared_mutex> lock( writeMutex_ );
		programmaticOverrides_.clear();
		overrideSearchRoots_.clear();
		overrideRevision_.fetch_add( 1u, std::memory_order_release );
	}

	template <ConfigSchema T>
	[[nodiscard]] ConfigResult<const T*> loadFromMemory( std::string_view key, std::string_view jsonText,
														 std::string_view virtualPath = "<memory>" ) {
		std::vector<ConfigInput> inputs;
		if ( identify_ )
			inputs.push_back( { {}, identify_( jsonText ) } );
		auto doc = parseConfigJson( jsonText, virtualPath );
		if ( !doc )
			return configErr<const T*>( std::move( doc ).error() );
		if ( !doc.value().isObject() ) {
			return configErr<const T*>( ConfigError{
				ConfigErrorCode::TypeMismatch,
				std::string( virtualPath ),
				{},
				doc.value().line(),
				doc.value().column(),
				"config root JSON value must be an object",
			} );
		}
		ConfigValue rootVal = std::move( doc ).value();
		const ResolvedOverlayState overlayState = captureOverlayState( key, {}, {} );
		std::vector<OverlayFileStamp> overlayStamps{};
		auto mergedRes = applyOverlayLayersInPlace( rootVal.asObjectMutable(), key, {}, {}, {}, overlayState,
													overlayStamps, inputs );
		if ( !mergedRes )
			return configErr<const T*>( std::move( mergedRes ).error() );
		auto boxed = parseBoxForType<T>( rootVal.asObject(), virtualPath );
		if ( !boxed )
			return configErr<const T*>( std::move( boxed ).error() );
		return commitLoadedBox<T>( key, {}, FileStamp{}, std::move( boxed ).value(), {}, {}, {},
								   overlayState.overrideRevision, std::move( inputs ) );
	}

	template <ConfigSchema T>
	[[nodiscard]] ConfigResult<const T*> loadFile( std::string_view key,
												   const std::filesystem::path& filePath ) {
		return loadFileWithOverlays<T>( key, filePath, {}, {} );
	}

	template <ConfigSchema T> [[nodiscard]] ConfigResult<const T*> loadEngine( std::string_view modulePath ) {
		auto relRes = detail::normalizeMirroredRelativeConfigPath( modulePath );
		if ( !relRes )
			return configErr<const T*>( std::move( relRes ).error() );
		const std::filesystem::path basePath =
			detail::discoverConfigRoot( rootOverride_ ) / "Engine" / "Config" / relRes.value();
		std::string key;
		key.reserve( 7u + modulePath.size() );
		key.append( "Engine/" );
		key.append( modulePath );
		return loadFileWithOverlays<T>( key, basePath, "Engine", relRes.value() );
	}

	template <ConfigSchema T> [[nodiscard]] ConfigResult<const T*> loadGame( std::string_view modulePath ) {
		auto relRes = detail::normalizeMirroredRelativeConfigPath( modulePath );
		if ( !relRes )
			return configErr<const T*>( std::move( relRes ).error() );
		const std::filesystem::path basePath =
			detail::discoverConfigRoot( rootOverride_ ) / "Game" / "Config" / relRes.value();
		std::string key;
		key.reserve( 5u + modulePath.size() );
		key.append( "Game/" );
		key.append( modulePath );
		return loadFileWithOverlays<T>( key, basePath, "Game", relRes.value() );
	}

	// O(1), zero-allocation, thread-safe singleton lookup by config schema type.
	template <ConfigSchema T> [[nodiscard]] const T* tryGet() const noexcept {
		std::shared_lock<std::shared_mutex> lock( writeMutex_ );
		const size_t tid = detail::configTypeIndex<T>();
		if ( tid >= typePrimarySlots_.size() )
			return nullptr;
		const uint32_t idx = typePrimarySlots_[tid];
		if ( idx == kInvalidConfigSlot )
			return nullptr;
		const void* ptr = slots_[idx].currentPtr.load( std::memory_order_acquire );
		return ptr ? &static_cast<const AlignedBox<T>*>( ptr )->value : nullptr;
	}

	// O(1), zero-allocation, thread-safe named lookup by string_view key.
	template <ConfigSchema T> [[nodiscard]] const T* tryGet( std::string_view key ) const noexcept {
		std::shared_lock<std::shared_mutex> lock( writeMutex_ );
		const uint32_t idx = findSlotIndex( key );
		if ( idx == kInvalidConfigSlot )
			return nullptr;
		const Slot& slot = slots_[idx];
		if ( slot.typeId != detail::configTypeIndex<T>() )
			return nullptr;
		const void* ptr = slot.currentPtr.load( std::memory_order_acquire );
		return ptr ? &static_cast<const AlignedBox<T>*>( ptr )->value : nullptr;
	}

	// O(1), zero-allocation, thread-safe hot-path access. Fails loudly if unregistered.
	template <ConfigSchema T> [[nodiscard]] const T& get() const {
		const T* ptr = tryGet<T>();
		if ( ptr == nullptr ) {
			throw ConfigException( ConfigError{
				ConfigErrorCode::FileNotFound,
				{},
				{},
				0,
				0,
				"requested config type is not loaded in ConfigRegistry",
			} );
		}
		return *ptr;
	}

	// O(1), zero-allocation, thread-safe named access. Fails loudly on missing or wrong type.
	template <ConfigSchema T> [[nodiscard]] const T& get( std::string_view key ) const {
		std::shared_lock<std::shared_mutex> lock( writeMutex_ );
		const uint32_t idx = findSlotIndex( key );
		if ( idx == kInvalidConfigSlot ) {
			throw ConfigException( ConfigError{
				ConfigErrorCode::FileNotFound,
				{},
				std::string( key ),
				0,
				0,
				"requested config key is not loaded in ConfigRegistry",
			} );
		}
		const Slot& slot = slots_[idx];
		if ( slot.typeId != detail::configTypeIndex<T>() ) {
			throw ConfigException( ConfigError{
				ConfigErrorCode::TypeMismatch,
				slot.filePath.string(),
				std::string( key ),
				0,
				0,
				"requested config key does not match the registered schema type",
			} );
		}
		const void* ptr = slot.currentPtr.load( std::memory_order_acquire );
		if ( ptr == nullptr ) {
			throw ConfigException( ConfigError{
				ConfigErrorCode::FileNotFound,
				slot.filePath.string(),
				std::string( key ),
				0,
				0,
				"config slot has no loaded value",
			} );
		}
		return static_cast<const AlignedBox<T>*>( ptr )->value;
	}

	// Live hot-reload: validates base & override file stamps + programmatic override
	// revision and atomically swaps the immutable POD only if full JSON parsing,
	// overlay merging, and strict schema validation pass.
	// On any error, preserves the previous valid POD & generation untouched.
	[[nodiscard]] ConfigResult<ReloadStatus> reloadIfModified( std::string_view key ) {
		std::filesystem::path pathCopy;
		for ( uint32_t attempt = 0u; attempt < 64u; ++attempt ) {
			uint32_t idx = kInvalidConfigSlot;
			std::string domainCopy;
			std::filesystem::path relCopy;
			FileStamp prevStamp{};
			std::vector<OverlayFileStamp> prevOverlays{};
			uint64_t prevOverrideRev = 0u;
			uint64_t prevSlotGen = 0u;
			ConfigResult<BoxOwner> ( *parseFn )( const ConfigObject&, std::string_view ) = nullptr;
			{
				std::shared_lock<std::shared_mutex> lock( writeMutex_ );
				idx = findSlotIndex( key );
				if ( idx == kInvalidConfigSlot ) {
					return configErr<ReloadStatus>( ConfigError{
						ConfigErrorCode::FileNotFound,
						{},
						std::string( key ),
						0,
						0,
						"cannot reload unregistered config key",
					} );
				}
				const Slot& slot = slots_[idx];
				if ( slot.filePath.empty() )
					return configOk<ReloadStatus>( ReloadStatus::Unchanged );
				pathCopy = slot.filePath;
				domainCopy = slot.domainFolder;
				relCopy = slot.mirroredRelPath;
				prevStamp = slot.lastStamp;
				prevOverlays = slot.overlayStamps;
				prevOverrideRev = slot.appliedOverrideRevision;
				prevSlotGen = slot.generation.load( std::memory_order_acquire );
				parseFn = slot.parseBox;
			}

			auto currentStamp = readFileStamp( pathCopy );
			if ( !currentStamp )
				return configErr<ReloadStatus>( std::move( currentStamp ).error() );

			const ResolvedOverlayState overlayState = captureOverlayState( key, domainCopy, relCopy );
			const auto activeOverlayFiles =
				detail::collectOverrideFilesFor( domainCopy, relCopy, pathCopy, overlayState.searchRoots,
												 applicationRoot_, overlayState.presetDefaults );

			bool overlaysChanged = ( overlayState.overrideRevision != prevOverrideRev ) ||
								   ( activeOverlayFiles.size() != prevOverlays.size() );
			if ( !overlaysChanged ) {
				for ( size_t i = 0; i < activeOverlayFiles.size(); ++i ) {
					if ( activeOverlayFiles[i] != prevOverlays[i].path ) {
						overlaysChanged = true;
						break;
					}
					auto st = readFileStamp( activeOverlayFiles[i] );
					if ( !st )
						return configErr<ReloadStatus>( std::move( st ).error() );
					if ( !prevOverlays[i].stamp.valid || !( st.value() == prevOverlays[i].stamp ) ) {
						overlaysChanged = true;
						break;
					}
				}
			}

			if ( prevStamp.valid && currentStamp.value() == prevStamp && !overlaysChanged )
				return configOk<ReloadStatus>( ReloadStatus::Unchanged );

			std::vector<ConfigInput> inputs;
			auto doc = parseConfigFile( pathCopy, identify_, inputs );
			if ( !doc )
				return configErr<ReloadStatus>( std::move( doc ).error() );
			if ( !doc.value().isObject() ) {
				return configErr<ReloadStatus>( ConfigError{
					ConfigErrorCode::TypeMismatch,
					pathCopy.string(),
					std::string( key ),
					doc.value().line(),
					doc.value().column(),
					"config root JSON value must be an object",
				} );
			}

			ConfigValue rootVal = std::move( doc ).value();
			std::vector<OverlayFileStamp> newOverlayStamps{};
			auto mergedRes = applyOverlayLayersInPlace( rootVal.asObjectMutable(), key, domainCopy, relCopy,
														pathCopy, overlayState, newOverlayStamps, inputs );
			if ( !mergedRes )
				return configErr<ReloadStatus>( std::move( mergedRes ).error() );

			auto newBox = parseFn( rootVal.asObject(), pathCopy.string() );
			if ( !newBox )
				return configErr<ReloadStatus>( std::move( newBox ).error() );

			bool staleParse = false;
			{
				std::unique_lock<std::shared_mutex> lock( writeMutex_ );
				const uint32_t liveIdx = findSlotIndex( key );
				if ( liveIdx == kInvalidConfigSlot ) {
					return configErr<ReloadStatus>( ConfigError{
						ConfigErrorCode::FileNotFound,
						{},
						std::string( key ),
						0,
						0,
						"cannot reload unregistered config key",
					} );
				}
				Slot& slot = slots_[liveIdx];
				const uint64_t liveSlotGen = slot.generation.load( std::memory_order_acquire );
				const uint64_t liveOverrideRev = overrideRevision_.load( std::memory_order_acquire );
				if ( liveSlotGen != prevSlotGen || liveOverrideRev != overlayState.overrideRevision ) {
					staleParse = true;
				} else {
					retiredBoxes_.reserve( retiredBoxes_.size() + 1u );
					void* rawNew = std::move( newBox ).value().release();
					void* oldBox = slot.currentPtr.exchange( rawNew, std::memory_order_acq_rel );
					if ( oldBox != nullptr )
						retiredBoxes_.emplace_back( oldBox, slot.destroyBox );
					slot.lastStamp = currentStamp.value();
					slot.overlayStamps = std::move( newOverlayStamps );
					slot.inputs = std::move( inputs );
					slot.appliedOverrideRevision = overlayState.overrideRevision;
					slot.generation.fetch_add( 1u, std::memory_order_release );
					generation_.fetch_add( 1u, std::memory_order_release );
				}
			}
			if ( !staleParse )
				return configOk<ReloadStatus>( ReloadStatus::Reloaded );
		}
		return configErr<ReloadStatus>( ConfigError{
			ConfigErrorCode::ConcurrentModification,
			pathCopy.string(),
			std::string( key ),
			0u,
			0u,
			"reloadIfModified aborted after 64 concurrent modification conflicts; live slot preserved",
		} );
	}

	[[nodiscard]] ReloadAllSummary reloadAllModified() {
		ReloadAllSummary summary{};
		std::vector<std::string> keys;
		{
			std::shared_lock<std::shared_mutex> lock( writeMutex_ );
			keys.reserve( slots_.size() );
			for ( const Slot& slot : slots_ ) {
				if ( !slot.filePath.empty() )
					keys.push_back( slot.key );
			}
		}
		for ( const std::string& keyCopy : keys ) {
			++summary.checked;
			auto res = reloadIfModified( keyCopy );
			if ( !res )
				summary.errors.push_back( std::move( res ).error() );
			else if ( res.value() == ReloadStatus::Reloaded )
				++summary.reloaded;
		}
		return summary;
	}
};

// Pure algebraic effect helper binding ConfigRegistry into fx::Effect pipelines.
struct ConfigService {
	const ConfigRegistry* registry = nullptr;
};

template <ConfigSchema T>
	requires std::copy_constructible<T>
[[nodiscard]] inline auto readConfigEffect( std::string key ) {
	return engine::fx::defer<T, ConfigError, ConfigService>(
		[k = std::move( key )]( const ConfigService& svc ) {
			if ( svc.registry == nullptr ) {
				return configErr<T>( ConfigError{
					ConfigErrorCode::FileNotFound, {}, k, 0, 0, "ConfigService has null registry" } );
			}
			const T* ptr = svc.registry->tryGet<T>( k );
			if ( ptr == nullptr ) {
				return configErr<T>( ConfigError{
					ConfigErrorCode::FileNotFound, {}, k, 0, 0, "config key not loaded in registry" } );
			}
			return configOk<T>( *ptr );
		} );
}

} // namespace engine::core
