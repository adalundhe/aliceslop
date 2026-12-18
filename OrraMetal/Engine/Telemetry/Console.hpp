#pragma once

#include "Engine/Core/Config.hpp"
#include "Engine/Core/FlatHashMap.hpp"
#include "Engine/Core/Effect.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cctype>
#include <cerrno>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <limits>
#include <memory>
#include <mutex>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace engine::telemetry {

// ============================================================================
// Typed CVar & Live Command Console
//
// Features:
//   - Type-safe CVars: bool, int32_t, float, string
//   - Automatic [min, max] clamping + non-finite float rejection
//   - Zero-allocation hot-path CVar<T>::get() via direct relaxed atomic load
//   - Dirty / modified tracking, change callbacks, reset-to-default
//   - Prefix autocomplete across CVars & commands (lexicographically sorted)
//   - Bounded command history + typed fx::Result<std::string, ConsoleError>
// ============================================================================

enum class CVarType : uint8_t {
	Bool,
	Int,
	Float,
	String,
};

enum class ConsoleError : uint8_t {
	EmptyCommand,
	UnknownSymbol,
	DuplicateSymbol,
	InvalidArgument,
	NonFiniteFloat,
	CommandFailed,
	TypeMismatch,
};

struct ConsoleConfig {
	size_t maxHistoryEntries = 256u;
	size_t initialCvarCapacity = 128u;
	size_t initialCommandCapacity = 64u;
	uint32_t maxStringCvarBytes = 127u;

	[[nodiscard]] static engine::core::ConfigResult<ConsoleConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		ConsoleConfig cfg{};
		cfg.maxHistoryEntries = static_cast<size_t>( r.requireInt64( "max_history_entries", 8, 16384 ) );
		cfg.initialCvarCapacity = static_cast<size_t>( r.requireInt64( "initial_cvar_capacity", 8, 65536 ) );
		cfg.initialCommandCapacity =
			static_cast<size_t>( r.requireInt64( "initial_command_capacity", 8, 16384 ) );
		cfg.maxStringCvarBytes = r.requireUint( "max_string_cvar_bytes", 16u, 1024u );
		if ( auto st = r.finishStrict(); !st )
			return engine::core::configErr<ConsoleConfig>( std::move( st ).error() );
		return engine::core::configOk<ConsoleConfig>( std::move( cfg ) );
	}

	[[nodiscard]] static engine::core::ConfigResult<const ConsoleConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<ConsoleConfig>( "Telemetry/Console" );
	}
};

namespace detail {
struct StringViewHash {
	size_t operator()( std::string_view s ) const noexcept {
		uint64_t h = 14695981039346656037ull;
		for ( char c : s ) {
			h ^= uint8_t( c );
			h *= 1099511628211ull;
		}
		return size_t( h );
	}
};

struct CVarSlotBase {
	std::string name;
	std::string help;
	CVarType type = CVarType::Bool;
	std::atomic<bool> modified{ false };
	std::atomic<uint64_t> changeGeneration{ 0 };

	virtual ~CVarSlotBase() = default;
	virtual std::string formatValue() const = 0;
	virtual fx::Result<std::string, ConsoleError> parseAndSet( std::string_view text ) = 0;
	virtual void resetToDefault() = 0;
};

template <class T> struct TypedCVarSlot final : CVarSlotBase {
	static_assert( std::is_same_v<T, bool> || std::is_same_v<T, int32_t> || std::is_same_v<T, float> );

	std::atomic<T> value{};
	T defaultValue{};
	T minValue{};
	T maxValue{};
	std::function<void( T, T )> onChange{};

	T clampValue( T v ) const noexcept {
		if constexpr ( std::is_same_v<T, bool> ) {
			return v;
		} else {
			return std::clamp( v, minValue, maxValue );
		}
	}

	bool setTyped( T requested ) {
		if constexpr ( std::is_same_v<T, float> ) {
			if ( !std::isfinite( requested ) )
				return false;
		}
		const T clamped = clampValue( requested );
		const T prev = value.exchange( clamped, std::memory_order_acq_rel );
		modified.store( clamped != defaultValue, std::memory_order_release );
		if ( clamped != prev ) {
			changeGeneration.fetch_add( 1u, std::memory_order_relaxed );
			if ( onChange )
				onChange( prev, clamped );
		}
		return true;
	}

	std::string formatValue() const override {
		const T v = value.load( std::memory_order_relaxed );
		if constexpr ( std::is_same_v<T, bool> ) {
			return v ? "true" : "false";
		} else if constexpr ( std::is_same_v<T, int32_t> ) {
			char buf[64];
			std::snprintf( buf, sizeof( buf ), "%d", int( v ) );
			return std::string( buf );
		} else {
			char buf[64];
			std::snprintf( buf, sizeof( buf ), "%.6g", double( v ) );
			return std::string( buf );
		}
	}

	fx::Result<std::string, ConsoleError> parseAndSet( std::string_view text ) override {
		if ( text.empty() || text.size() >= 63u )
			return fx::Result<std::string, ConsoleError>::failure( ConsoleError::InvalidArgument );
		char buf[64];
		std::memcpy( buf, text.data(), text.size() );
		buf[text.size()] = '\0';

		if constexpr ( std::is_same_v<T, bool> ) {
			for ( size_t i = 0; i < text.size(); ++i )
				buf[i] = char( std::tolower( static_cast<unsigned char>( buf[i] ) ) );
			const std::string_view lower( buf, text.size() );
			bool parsed = false;
			if ( lower == "1" || lower == "true" || lower == "on" || lower == "yes" )
				parsed = true;
			else if ( lower == "0" || lower == "false" || lower == "off" || lower == "no" )
				parsed = false;
			else
				return fx::Result<std::string, ConsoleError>::failure( ConsoleError::InvalidArgument );
			setTyped( parsed );
			return fx::Result<std::string, ConsoleError>::success( formatValue() );
		} else if constexpr ( std::is_same_v<T, int32_t> ) {
			char* endPtr = nullptr;
			const long parsed = std::strtol( buf, &endPtr, 10 );
			if ( !endPtr || endPtr == buf || *endPtr != '\0' )
				return fx::Result<std::string, ConsoleError>::failure( ConsoleError::InvalidArgument );
			const int32_t clampedLong = int32_t( std::clamp<long>( parsed, std::numeric_limits<int32_t>::min(),
																   std::numeric_limits<int32_t>::max() ) );
			setTyped( clampedLong );
			return fx::Result<std::string, ConsoleError>::success( formatValue() );
		} else {
			char* endPtr = nullptr;
			errno = 0;
			const float parsed = std::strtof( buf, &endPtr );
			if ( !endPtr || endPtr == buf || *endPtr != '\0' )
				return fx::Result<std::string, ConsoleError>::failure( ConsoleError::InvalidArgument );
			if ( !std::isfinite( parsed ) ) {
				// Finite numeric literals that overflow float32 (e.g. "1e39", "-1e39") set ERANGE and
				// clamp to [minValue, maxValue] consistently with integer overflow, while explicit
				// nan/inf literals remain rejected as NonFiniteFloat.
				const char* p = buf;
				while ( *p != '\0' && std::isspace( static_cast<unsigned char>( *p ) ) )
					++p;
				if ( *p == '+' || *p == '-' )
					++p;
				const bool numericOverflow =
					( errno == ERANGE ) && std::isinf( parsed ) &&
					( std::isdigit( static_cast<unsigned char>( *p ) ) || *p == '.' );
				if ( !numericOverflow )
					return fx::Result<std::string, ConsoleError>::failure( ConsoleError::NonFiniteFloat );
				const float clampedExtremum = std::signbit( parsed ) ? std::numeric_limits<float>::lowest()
																	 : std::numeric_limits<float>::max();
				setTyped( clampedExtremum );
				return fx::Result<std::string, ConsoleError>::success( formatValue() );
			}
			setTyped( parsed );
			return fx::Result<std::string, ConsoleError>::success( formatValue() );
		}
	}

	void resetToDefault() override { setTyped( defaultValue ); }
};

struct StringCVarSlot final : CVarSlotBase {
	static constexpr size_t kInlineMax = 127u;
	size_t maxBytes = kInlineMax;
	std::atomic<const std::string*> current{ nullptr };
	mutable std::mutex writeMutex{};
	std::vector<std::unique_ptr<std::string>> versions{};
	std::string defaultValue;
	std::function<void( std::string_view, std::string_view )> onChange{};

	void initValue( std::string_view initial, size_t limitBytes ) {
		maxBytes = std::max<size_t>( limitBytes, 1u );
		const size_t n = std::min<size_t>( initial.size(), maxBytes );
		defaultValue.assign( initial.data(), n );
		auto box = std::make_unique<std::string>( defaultValue );
		const std::string* raw = box.get();
		versions.push_back( std::move( box ) );
		current.store( raw, std::memory_order_release );
	}

	std::string_view view() const noexcept {
		const std::string* ptr = current.load( std::memory_order_acquire );
		return ptr ? std::string_view( *ptr ) : std::string_view{};
	}

	std::string copyValue() const {
		const std::string* ptr = current.load( std::memory_order_acquire );
		return ptr ? *ptr : std::string{};
	}

	void setString( std::string_view next ) {
		std::function<void( std::string_view, std::string_view )> cbCopy;
		std::string prevVal;
		std::string newVal;
		bool changed = false;
		{
			std::lock_guard<std::mutex> lock( writeMutex );
			const size_t n = std::min<size_t>( next.size(), maxBytes );
			const std::string_view truncated = next.substr( 0u, n );
			const std::string* curPtr = current.load( std::memory_order_acquire );
			const std::string_view curView = curPtr ? std::string_view( *curPtr ) : std::string_view{};
			changed = ( curView != truncated );
			if ( changed ) {
				prevVal.assign( curView );
				auto box = std::make_unique<std::string>( truncated );
				const std::string* raw = box.get();
				newVal = *raw;
				versions.push_back( std::move( box ) );
				current.store( raw, std::memory_order_release );
				changeGeneration.fetch_add( 1u, std::memory_order_relaxed );
				cbCopy = onChange;
			}
			modified.store( truncated != defaultValue, std::memory_order_release );
		}
		if ( changed && cbCopy )
			cbCopy( prevVal, newVal );
	}

	std::string formatValue() const override { return copyValue(); }

	fx::Result<std::string, ConsoleError> parseAndSet( std::string_view text ) override {
		setString( text );
		return fx::Result<std::string, ConsoleError>::success( formatValue() );
	}

	void resetToDefault() override { setString( defaultValue ); }
};

} // namespace detail

// ============================================================================
// Lightweight Non-Owning CVar<T> Handle
// Hot-path get() performs a SINGLE relaxed atomic load (0 allocs, ~0.5 ns).
// ============================================================================
template <class T> class CVar {
	detail::TypedCVarSlot<T>* slot = nullptr;

public:
	CVar() = default;
	explicit CVar( detail::TypedCVarSlot<T>* s ) noexcept : slot( s ) {}

	explicit operator bool() const noexcept { return slot != nullptr; }

	// Zero-alloc hot-path read!
	T get() const noexcept { return slot ? slot->value.load( std::memory_order_relaxed ) : T{}; }

	// Zero-alloc clamped write (returns false if non-finite float or unbound).
	bool set( T v ) const { return slot ? slot->setTyped( v ) : false; }

	T defaultValue() const noexcept { return slot ? slot->defaultValue : T{}; }
	T minValue() const noexcept { return slot ? slot->minValue : T{}; }
	T maxValue() const noexcept { return slot ? slot->maxValue : T{}; }
	bool isModified() const noexcept { return slot && slot->modified.load( std::memory_order_acquire ); }
	uint64_t generation() const noexcept {
		return slot ? slot->changeGeneration.load( std::memory_order_relaxed ) : 0;
	}
	std::string_view name() const noexcept {
		return slot ? std::string_view( slot->name ) : std::string_view{};
	}
	void reset() const {
		if ( slot )
			slot->resetToDefault();
	}
};

template <> class CVar<std::string> {
	detail::StringCVarSlot* slot = nullptr;

public:
	CVar() = default;
	explicit CVar( detail::StringCVarSlot* s ) noexcept : slot( s ) {}

	explicit operator bool() const noexcept { return slot != nullptr; }

	// Zero-alloc hot-path string_view read!
	std::string_view view() const noexcept { return slot ? slot->view() : std::string_view{}; }
	std::string get() const { return slot ? slot->copyValue() : std::string{}; }

	void set( std::string_view v ) const {
		if ( slot )
			slot->setString( v );
	}
	bool isModified() const noexcept { return slot && slot->modified.load( std::memory_order_acquire ); }
	std::string_view name() const noexcept {
		return slot ? std::string_view( slot->name ) : std::string_view{};
	}
	void reset() const {
		if ( slot )
			slot->resetToDefault();
	}
};

// ============================================================================
// Live Console: CVar Registry, Typed Commands, Autocomplete & History
// ============================================================================
class Console {
public:
	using CommandFn = std::function<fx::Result<std::string, ConsoleError>( std::span<const std::string_view> )>;

private:
	struct CommandEntry {
		std::string name;
		std::string help;
		CommandFn handler;
	};

	std::vector<std::unique_ptr<detail::CVarSlotBase>> cvarStorage;
	core::FlatHashMap<std::string_view, detail::CVarSlotBase*, detail::StringViewHash> cvarIndex;
	std::vector<std::unique_ptr<CommandEntry>> cmdStorage;
	core::FlatHashMap<std::string_view, CommandEntry*, detail::StringViewHash> cmdIndex;

	// Bounded command history
	std::vector<std::string> historyRing;
	size_t maxHistoryEntries = 256u;
	size_t historyCursor = 0;
	size_t maxStringCvarBytes_ = detail::StringCVarSlot::kInlineMax;

	static void tokenize( std::string_view line, std::vector<std::string_view>& outTokens ) {
		outTokens.clear();
		size_t i = 0;
		const size_t n = line.size();
		while ( i < n ) {
			while ( i < n && std::isspace( static_cast<unsigned char>( line[i] ) ) )
				++i;
			if ( i >= n )
				break;
			if ( line[i] == '#' || ( line[i] == '/' && i + 1u < n && line[i + 1u] == '/' ) )
				break;
			if ( line[i] == '"' ) {
				++i;
				const size_t start = i;
				while ( i < n && line[i] != '"' )
					++i;
				outTokens.push_back( line.substr( start, i - start ) );
				if ( i < n && line[i] == '"' )
					++i;
			} else {
				const size_t start = i;
				while ( i < n && !std::isspace( static_cast<unsigned char>( line[i] ) ) )
					++i;
				outTokens.push_back( line.substr( start, i - start ) );
			}
		}
	}

	bool symbolExists( std::string_view name ) const noexcept {
		return cvarIndex.contains( name ) || cmdIndex.contains( name );
	}

public:
	explicit Console( size_t maxHistory = 256u ) : maxHistoryEntries( std::max<size_t>( maxHistory, 8u ) ) {
		cvarIndex.reserve( 128u );
		cmdIndex.reserve( 64u );
		historyRing.reserve( maxHistoryEntries );
	}

	explicit Console( const ConsoleConfig& cfg )
		: maxHistoryEntries( std::max<size_t>( cfg.maxHistoryEntries, 8u ) ),
		  maxStringCvarBytes_( std::max<size_t>( cfg.maxStringCvarBytes, 1u ) ) {
		cvarIndex.reserve( cfg.initialCvarCapacity );
		cmdIndex.reserve( cfg.initialCommandCapacity );
		historyRing.reserve( maxHistoryEntries );
	}

	fx::Result<CVar<bool>, ConsoleError> registerBool( std::string_view name, bool defaultVal,
													   std::string_view help = {},
													   std::function<void( bool, bool )> onChange = {} ) {
		if ( name.empty() )
			return fx::Result<CVar<bool>, ConsoleError>::failure( ConsoleError::InvalidArgument );
		if ( symbolExists( name ) )
			return fx::Result<CVar<bool>, ConsoleError>::failure( ConsoleError::DuplicateSymbol );
		auto slot = std::make_unique<detail::TypedCVarSlot<bool>>();
		slot->name = std::string( name );
		slot->help = std::string( help );
		slot->type = CVarType::Bool;
		slot->value.store( defaultVal, std::memory_order_relaxed );
		slot->defaultValue = defaultVal;
		slot->minValue = false;
		slot->maxValue = true;
		slot->onChange = std::move( onChange );
		auto* raw = slot.get();
		cvarStorage.push_back( std::move( slot ) );
		cvarIndex.insert_or_assign( std::string_view( raw->name ), raw );
		return fx::Result<CVar<bool>, ConsoleError>::success( CVar<bool>( raw ) );
	}

	fx::Result<CVar<int32_t>, ConsoleError>
	registerInt( std::string_view name, int32_t defaultVal, int32_t minVal, int32_t maxVal,
				 std::string_view help = {}, std::function<void( int32_t, int32_t )> onChange = {} ) {
		if ( name.empty() || minVal > maxVal )
			return fx::Result<CVar<int32_t>, ConsoleError>::failure( ConsoleError::InvalidArgument );
		if ( symbolExists( name ) )
			return fx::Result<CVar<int32_t>, ConsoleError>::failure( ConsoleError::DuplicateSymbol );
		auto slot = std::make_unique<detail::TypedCVarSlot<int32_t>>();
		slot->name = std::string( name );
		slot->help = std::string( help );
		slot->type = CVarType::Int;
		const int32_t clamped = std::clamp( defaultVal, minVal, maxVal );
		slot->value.store( clamped, std::memory_order_relaxed );
		slot->defaultValue = clamped;
		slot->minValue = minVal;
		slot->maxValue = maxVal;
		slot->onChange = std::move( onChange );
		auto* raw = slot.get();
		cvarStorage.push_back( std::move( slot ) );
		cvarIndex.insert_or_assign( std::string_view( raw->name ), raw );
		return fx::Result<CVar<int32_t>, ConsoleError>::success( CVar<int32_t>( raw ) );
	}

	fx::Result<CVar<float>, ConsoleError> registerFloat( std::string_view name, float defaultVal, float minVal,
														 float maxVal, std::string_view help = {},
														 std::function<void( float, float )> onChange = {} ) {
		if ( name.empty() || !std::isfinite( defaultVal ) || !std::isfinite( minVal ) ||
			 !std::isfinite( maxVal ) || minVal > maxVal ) {
			return fx::Result<CVar<float>, ConsoleError>::failure( ConsoleError::InvalidArgument );
		}
		if ( symbolExists( name ) )
			return fx::Result<CVar<float>, ConsoleError>::failure( ConsoleError::DuplicateSymbol );
		auto slot = std::make_unique<detail::TypedCVarSlot<float>>();
		slot->name = std::string( name );
		slot->help = std::string( help );
		slot->type = CVarType::Float;
		const float clamped = std::clamp( defaultVal, minVal, maxVal );
		slot->value.store( clamped, std::memory_order_relaxed );
		slot->defaultValue = clamped;
		slot->minValue = minVal;
		slot->maxValue = maxVal;
		slot->onChange = std::move( onChange );
		auto* raw = slot.get();
		cvarStorage.push_back( std::move( slot ) );
		cvarIndex.insert_or_assign( std::string_view( raw->name ), raw );
		return fx::Result<CVar<float>, ConsoleError>::success( CVar<float>( raw ) );
	}

	fx::Result<CVar<std::string>, ConsoleError>
	registerString( std::string_view name, std::string_view defaultVal, std::string_view help = {},
					std::function<void( std::string_view, std::string_view )> onChange = {} ) {
		if ( name.empty() )
			return fx::Result<CVar<std::string>, ConsoleError>::failure( ConsoleError::InvalidArgument );
		if ( symbolExists( name ) )
			return fx::Result<CVar<std::string>, ConsoleError>::failure( ConsoleError::DuplicateSymbol );
		auto slot = std::make_unique<detail::StringCVarSlot>();
		slot->name = std::string( name );
		slot->help = std::string( help );
		slot->type = CVarType::String;
		slot->initValue( defaultVal, maxStringCvarBytes_ );
		slot->onChange = std::move( onChange );
		auto* raw = slot.get();
		cvarStorage.push_back( std::move( slot ) );
		cvarIndex.insert_or_assign( std::string_view( raw->name ), raw );
		return fx::Result<CVar<std::string>, ConsoleError>::success( CVar<std::string>( raw ) );
	}

	fx::Result<fx::Unit, ConsoleError> registerCommand( std::string_view name, std::string_view help,
														CommandFn handler ) {
		if ( name.empty() || !handler )
			return fx::Result<fx::Unit, ConsoleError>::failure( ConsoleError::InvalidArgument );
		if ( symbolExists( name ) )
			return fx::Result<fx::Unit, ConsoleError>::failure( ConsoleError::DuplicateSymbol );
		auto entry = std::make_unique<CommandEntry>();
		entry->name = std::string( name );
		entry->help = std::string( help );
		entry->handler = std::move( handler );
		auto* raw = entry.get();
		cmdStorage.push_back( std::move( entry ) );
		cmdIndex.insert_or_assign( std::string_view( raw->name ), raw );
		return fx::Result<fx::Unit, ConsoleError>::success( fx::Unit{} );
	}

	template <class T>
		requires( std::is_same_v<T, bool> || std::is_same_v<T, int32_t> || std::is_same_v<T, float> ||
				  std::is_same_v<T, std::string> )
	fx::Result<CVar<T>, ConsoleError> findCVar( std::string_view name ) const noexcept {
		auto* const* p = cvarIndex.findPtr( name );
		if ( !p || !*p )
			return fx::Result<CVar<T>, ConsoleError>::failure( ConsoleError::UnknownSymbol );
		if constexpr ( std::is_same_v<T, bool> ) {
			if ( ( *p )->type != CVarType::Bool )
				return fx::Result<CVar<T>, ConsoleError>::failure( ConsoleError::TypeMismatch );
			return fx::Result<CVar<T>, ConsoleError>::success(
				CVar<bool>( static_cast<detail::TypedCVarSlot<bool>*>( *p ) ) );
		} else if constexpr ( std::is_same_v<T, int32_t> ) {
			if ( ( *p )->type != CVarType::Int )
				return fx::Result<CVar<T>, ConsoleError>::failure( ConsoleError::TypeMismatch );
			return fx::Result<CVar<T>, ConsoleError>::success(
				CVar<int32_t>( static_cast<detail::TypedCVarSlot<int32_t>*>( *p ) ) );
		} else if constexpr ( std::is_same_v<T, float> ) {
			if ( ( *p )->type != CVarType::Float )
				return fx::Result<CVar<T>, ConsoleError>::failure( ConsoleError::TypeMismatch );
			return fx::Result<CVar<T>, ConsoleError>::success(
				CVar<float>( static_cast<detail::TypedCVarSlot<float>*>( *p ) ) );
		} else {
			if ( ( *p )->type != CVarType::String )
				return fx::Result<CVar<T>, ConsoleError>::failure( ConsoleError::TypeMismatch );
			return fx::Result<CVar<T>, ConsoleError>::success(
				CVar<std::string>( static_cast<detail::StringCVarSlot*>( *p ) ) );
		}
	}

	// Execute console command line (`cvar`, `cvar value`, `set cvar value`, `reset cvar`, `help`, `cmd
	// args...`).
	fx::Result<std::string, ConsoleError> execute( std::string_view line ) {
		std::vector<std::string_view> tokens;
		tokenize( line, tokens );
		if ( tokens.empty() )
			return fx::Result<std::string, ConsoleError>::failure( ConsoleError::EmptyCommand );

		// Record in bounded command history
		if ( historyRing.size() >= maxHistoryEntries )
			historyRing.erase( historyRing.begin() );
		historyRing.emplace_back( line );
		historyCursor = historyRing.size();

		const std::string_view head = tokens[0];
		if ( head == "set" && tokens.size() >= 3u ) {
			auto* const* p = cvarIndex.findPtr( tokens[1] );
			if ( !p || !*p )
				return fx::Result<std::string, ConsoleError>::failure( ConsoleError::UnknownSymbol );
			return ( *p )->parseAndSet( tokens[2] );
		}
		if ( head == "reset" && tokens.size() >= 2u ) {
			auto* const* p = cvarIndex.findPtr( tokens[1] );
			if ( !p || !*p )
				return fx::Result<std::string, ConsoleError>::failure( ConsoleError::UnknownSymbol );
			( *p )->resetToDefault();
			return fx::Result<std::string, ConsoleError>::success( ( *p )->formatValue() );
		}
		if ( head == "resetall" ) {
			resetAllToDefaults();
			return fx::Result<std::string, ConsoleError>::success( "ok" );
		}
		if ( head == "list" ) {
			const std::string_view prefix = tokens.size() >= 2u ? tokens[1] : std::string_view{};
			const auto matches = autocomplete( prefix );
			std::string joined;
			for ( size_t i = 0; i < matches.size(); ++i ) {
				if ( i != 0 )
					joined.push_back( '\n' );
				joined.append( matches[i] );
			}
			return fx::Result<std::string, ConsoleError>::success( std::move( joined ) );
		}
		if ( head == "help" ) {
			if ( tokens.size() >= 2u ) {
				if ( auto* const* p = cvarIndex.findPtr( tokens[1] ); p && *p )
					return fx::Result<std::string, ConsoleError>::success(
						( *p )->name + " = " + ( *p )->formatValue() + " : " + ( *p )->help );
				if ( auto* const* c = cmdIndex.findPtr( tokens[1] ); c && *c )
					return fx::Result<std::string, ConsoleError>::success( ( *c )->name + " : " +
																		   ( *c )->help );
				return fx::Result<std::string, ConsoleError>::failure( ConsoleError::UnknownSymbol );
			}
			return fx::Result<std::string, ConsoleError>::success(
				"Commands: set, reset, resetall, help, list + registered CVars/commands" );
		}

		// Direct CVar query or assignment (`r.shadowBias` or `r.shadowBias 0.002`)
		if ( auto* const* p = cvarIndex.findPtr( head ); p && *p ) {
			if ( tokens.size() == 1u )
				return fx::Result<std::string, ConsoleError>::success( ( *p )->formatValue() );
			return ( *p )->parseAndSet( tokens[1] );
		}

		// Custom registered command
		if ( auto* const* c = cmdIndex.findPtr( head ); c && *c ) {
			const std::span<const std::string_view> args =
				tokens.size() > 1u ? std::span<const std::string_view>( tokens.data() + 1u, tokens.size() - 1u )
								   : std::span<const std::string_view>{};
			return ( *c )->handler( args );
		}

		return fx::Result<std::string, ConsoleError>::failure( ConsoleError::UnknownSymbol );
	}

	// Deterministic lexicographical prefix autocomplete across all CVars & commands.
	size_t autocomplete( std::string_view prefix, std::span<std::string_view> outBuffer ) const noexcept {
		size_t count = 0;
		auto tryMatch = [&]( std::string_view candidate ) {
			if ( candidate.size() >= prefix.size() && candidate.substr( 0, prefix.size() ) == prefix ) {
				if ( count < outBuffer.size() )
					outBuffer[count++] = candidate;
			}
		};
		for ( const auto& cv : cvarStorage )
			tryMatch( cv->name );
		for ( const auto& cm : cmdStorage )
			tryMatch( cm->name );
		std::sort( outBuffer.data(), outBuffer.data() + count );
		return count;
	}

	std::vector<std::string_view> autocomplete( std::string_view prefix ) const {
		std::vector<std::string_view> out;
		out.reserve( cvarStorage.size() + cmdStorage.size() );
		for ( const auto& cv : cvarStorage ) {
			if ( std::string_view( cv->name ).starts_with( prefix ) )
				out.emplace_back( cv->name );
		}
		for ( const auto& cm : cmdStorage ) {
			if ( std::string_view( cm->name ).starts_with( prefix ) )
				out.emplace_back( cm->name );
		}
		std::sort( out.begin(), out.end() );
		return out;
	}

	std::vector<std::string_view> modifiedCVars() const {
		std::vector<std::string_view> out;
		for ( const auto& cv : cvarStorage ) {
			if ( cv->modified.load( std::memory_order_acquire ) )
				out.emplace_back( cv->name );
		}
		std::sort( out.begin(), out.end() );
		return out;
	}

	void resetAllToDefaults() {
		for ( auto& cv : cvarStorage )
			cv->resetToDefault();
	}

	std::span<const std::string> history() const noexcept { return historyRing; }

	std::string_view historyPrev() noexcept {
		if ( historyRing.empty() )
			return {};
		if ( historyCursor > 0 )
			--historyCursor;
		return historyRing[historyCursor];
	}

	std::string_view historyNext() noexcept {
		if ( historyRing.empty() )
			return {};
		if ( historyCursor + 1u < historyRing.size() ) {
			++historyCursor;
			return historyRing[historyCursor];
		}
		historyCursor = historyRing.size();
		return {};
	}
};

} // namespace engine::telemetry
