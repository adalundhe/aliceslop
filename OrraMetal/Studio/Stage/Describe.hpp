#pragma once

// Describes the engine's plain structs to a client: every field with its name, type, usual value and choices,
// as the compiler has them. Nothing about a struct is written down here or anywhere else. A field that is
// added, renamed or removed in the engine is added, renamed or removed in every editor at the next build, and
// so is an enumerator.
//
// Two things the compiler offers do the work. __builtin_dump_struct walks a record and hands over each member
// with the name it was declared with and its own static type. __PRETTY_FUNCTION__ spells an enumerator.
//
// A described struct is read into JSON and written from it by the names of its fields. The few habits of the
// engine's structs that a client should not have to know are folded away here:
//   a record of floats x, y, z (and w)        one array of numbers
//   an array beside a count of its elements   one array of that length; the count is not shown
//   padding                                   not shown
//   a byte at 0 or 1 named as a yes or no     a switch

#include "Engine/Remote/Json.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <memory>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

#if __has_include( <simd/simd.h> )
#include <simd/simd.h>
#define ORRA_DESCRIBE_SIMD 1
#endif

namespace orra::describe {

using Json = ::engine::remote::Json;

// --- Names from the compiler -------------------------------------------------------------------------

namespace detail {

// "... [Value = engine::core::automation::BlendMode::Override]", or "[Value = (…BlendMode)7]" for a number
// that has no enumerator.
template <auto Value> [[nodiscard]] constexpr std::string_view spelled() noexcept {
	std::string_view text = __PRETTY_FUNCTION__;
	text.remove_prefix( text.find( "Value = " ) + 8 );
	text.remove_suffix( text.size() - text.rfind( ']' ) );
	// An enumerator declared in an anonymous namespace has a name like any other, after a bracket of its own.
	constexpr std::string_view unnamed = "(anonymous namespace)::";
	if ( text.starts_with( unnamed ) )
		text.remove_prefix( unnamed.size() );
	if ( text.empty() || text.front() == '(' || text.front() == '-' ||
		 ( text.front() >= '0' && text.front() <= '9' ) )
		return {};
	const size_t colon = text.rfind( ':' );
	return colon == std::string_view::npos ? text : text.substr( colon + 1 );
}

template <class T> [[nodiscard]] constexpr std::string_view spelledType() noexcept {
	std::string_view text = __PRETTY_FUNCTION__;
	text.remove_prefix( text.find( "T = " ) + 4 );
	text.remove_suffix( text.size() - text.rfind( ']' ) );
	return text;
}

// The last part of a qualified name: "engine::core::automation::BlendMode" is "BlendMode".
[[nodiscard]] constexpr std::string_view unqualified( std::string_view name ) noexcept {
	// A template's arguments may hold colons of their own.
	const size_t angle = name.find( '<' );
	const size_t colon = name.rfind( "::", angle );
	return colon == std::string_view::npos ? name : name.substr( colon + 2 );
}

// An enumeration with a fixed underlying type, so every value of that type may be asked about. A scoped one
// always has one. An old-style one has one when it says so, which is what lets it be made from a number in
// braces; one that does not may not be asked about a value it has no enumerator for.
template <class E>
inline constexpr bool scoped = std::is_enum_v<E> && requires { E{ 0 }; };

inline constexpr size_t batch = 32;

template <class E>
inline constexpr size_t most =
	std::min<uint64_t>( 512u, uint64_t( std::numeric_limits<std::underlying_type_t<E>>::max() ) + 1u );

template <class E, size_t From, size_t... I>
[[nodiscard]] constexpr std::array<std::string_view, sizeof...( I )>
spelledFrom( std::index_sequence<I...> ) noexcept {
	return { ( From + I < most<E> ? spelled<static_cast<E>( From + I < most<E> ? From + I : 0 )>()
								  : std::string_view() )... };
}

template <size_t Count>
[[nodiscard]] constexpr bool anySpelled( const std::array<std::string_view, Count>& names ) noexcept {
	for ( const std::string_view name : names )
		if ( !name.empty() )
			return true;
	return false;
}

} // namespace detail

// The enumerators of one enumeration, in the order of their values.
struct Choices {
	std::string type;
	std::vector<std::pair<int64_t, std::string_view>> names;

	[[nodiscard]] std::string_view name( int64_t value ) const noexcept {
		for ( const auto& [known, text] : names )
			if ( known == value )
				return text;
		return {};
	}
	[[nodiscard]] const int64_t* value( std::string_view name ) const noexcept {
		for ( const auto& [known, text] : names )
			if ( text == name )
				return &known;
		return nullptr;
	}
};

namespace detail {

// Enumerators are asked for a batch at a time, and no further once a whole batch has none: most enumerations
// have a dozen values, and each one asked about is a function the compiler has to make.
template <class E, size_t From> void gather( Choices& out ) {
	static constexpr auto names = spelledFrom<E, From>( std::make_index_sequence<batch>{} );
	for ( size_t i = 0; i < names.size(); ++i ) {
		// A last enumerator named Count says how many there are and is not one of them.
		if ( !names[i].empty() && names[i] != "Count" && names[i] != "COUNT" )
			out.names.emplace_back( int64_t( From + i ), names[i] );
	}
	if constexpr ( anySpelled( names ) && From + batch < most<E> )
		gather<E, From + batch>( out );
}

} // namespace detail

template <class E>
	requires detail::scoped<E>
[[nodiscard]] const Choices& choices() {
	static const Choices made = [] {
		Choices out;
		out.type = std::string( detail::unqualified( detail::spelledType<E>() ) );
		detail::gather<E, 0>( out );
		return out;
	}();
	return made;
}

// --- A described struct ------------------------------------------------------------------------------

enum class Kind : uint8_t {
	Flag,	// a switch
	Whole,	// an integer
	Real,	// a float or a double
	Choice, // an enumerator, by name
	Vector, // two to four floats
	Text,	// characters in a fixed array
	Array,	// elements, each a record or one of the above
	Opaque, // something only code can set, such as a pointer
};

struct Type;

struct Field {
	// As declared. A member of a record inside the struct has the names that lead to it, with dots:
	// "conditioner.attackTimeSec".
	std::string name;
	// As the compiler spells it.
	std::string type;
	Kind kind = Kind::Opaque;
	// What one element of an array is, when it is not a record.
	Kind element = Kind::Opaque;
	// Where one value is, from the start of the struct, and how large.
	uint32_t offset = 0, size = 0;
	// The components of a vector, the characters of a text, the elements an array can hold.
	uint32_t count = 1;
	// From one element of an array to the next, and the components of an element that is a vector.
	uint32_t stride = 0, parts = 1;
	bool isSigned = false;
	const Choices* choices = nullptr;
	std::shared_ptr<const Type> record;
	// The field that says how many elements of this array are in use, when one does.
	int counted = -1;
	// Padding, and a count that an array's length stands for.
	bool hidden = false;
	// A switch the engine keeps in a byte. It can hold any number to 255 all the same, and is read as that number
	// when it does.
	bool byte = false;
};

struct Type {
	std::string name;
	uint32_t size = 0;
	std::vector<Field> fields;
	// The bytes of a value made with no arguments, which is where every field's usual value comes from.
	std::vector<std::byte> usual;

	[[nodiscard]] const Field* find( std::string_view name ) const noexcept {
		for ( const Field& field : fields )
			if ( field.name == name )
				return &field;
		return nullptr;
	}
	// A record that is nothing but floats named x, y, z and w in that order is a vector.
	[[nodiscard]] uint32_t vectorParts() const noexcept {
		static constexpr std::string_view axes[] = { "x", "y", "z", "w" };
		if ( fields.size() < 2 || fields.size() > 4 )
			return 0;
		for ( size_t i = 0; i < fields.size(); ++i ) {
			const Field& field = fields[i];
			if ( field.kind != Kind::Real || field.size != 4 || field.name != axes[i] ||
				 field.offset != i * 4 )
				return 0;
		}
		return uint32_t( fields.size() );
	}
};

template <class T> [[nodiscard]] std::shared_ptr<const Type> typeOf();

namespace detail {

[[nodiscard]] inline std::string_view lastPart( std::string_view name ) noexcept {
	const size_t dot = name.rfind( '.' );
	return dot == std::string_view::npos ? name : name.substr( dot + 1 );
}

[[nodiscard]] inline std::string_view group( std::string_view name ) noexcept {
	const size_t dot = name.rfind( '.' );
	return dot == std::string_view::npos ? std::string_view() : name.substr( 0, dot );
}

[[nodiscard]] inline bool endsWith( std::string_view text, std::string_view end ) noexcept {
	return text.size() >= end.size() && text.substr( text.size() - end.size() ) == end;
}

// The first, the next to last and the last word of a name written in camel case, and how many words it has, found in
// one pass without allocating: "isHardCut" is is, Hard, Cut, and "losClear" is los, Clear. A run of capitals is one
// word ("LOSClear" is LOS, Clear), digits stay with the word before them, and _ ends a word.
struct Words {
	std::string_view first, beforeLast, last;
	size_t count = 0;
};
[[nodiscard]] constexpr Words wordsOf( std::string_view name ) noexcept {
	const auto upper = []( char c ) { return c >= 'A' && c <= 'Z'; };
	Words out;
	size_t start = 0;
	for ( size_t i = 0; i <= name.size(); ++i ) {
		const bool end = i == name.size() || name[i] == '_';
		const bool rise = !end && i > start && upper( name[i] ) &&
						  ( !upper( name[i - 1] ) || ( i + 1 < name.size() && name[i + 1] >= 'a' && name[i + 1] <= 'z' ) );
		if ( end || rise ) {
			if ( i > start ) {
				const std::string_view word = name.substr( start, i - start );
				if ( out.count++ == 0 )
					out.first = word;
				out.beforeLast = out.last;
				out.last = word;
			}
			start = end ? i + 1 : i;
		}
	}
	return out;
}

// Whether a word is one of these, written in small letters, whatever its own case.
template <size_t count>
[[nodiscard]] inline bool among( std::string_view word, const std::string_view ( &words )[count] ) noexcept {
	const auto small = []( char c ) { return c >= 'A' && c <= 'Z' ? char( c - 'A' + 'a' ) : c; };
	return std::any_of( std::begin( words ), std::end( words ), [&]( std::string_view each ) {
		return each.size() == word.size() &&
			   std::equal( word.begin(), word.end(), each.begin(), [&]( char a, char b ) { return small( a ) == b; } );
	} );
}

// A word that ends as a past participle does: enabled, latched, clamped (and not seed or speed).
[[nodiscard]] inline bool participle( std::string_view word ) noexcept {
	const auto small = [&]( size_t back ) {
		const char c = word[word.size() - back];
		return c >= 'A' && c <= 'Z' ? char( c - 'A' + 'a' ) : c;
	};
	return word.size() > 3 && small( 2 ) == 'e' && small( 1 ) == 'd' && small( 3 ) != 'e';
}

// Whether a byte's name says that it holds a yes or no. The engine keeps small numbers in bytes as well (an hour, a
// port, a register, a priority, a kind), and a number shown as a switch is a number lost, so a byte is a number
// unless its name asks a question or tells a state:
//   isHardCut, hasEvent, useSpline, enableGrain, allowFlankEscalation, inPosition      it asks
//   enabled, looping, stormActive, strobeRateClamped, colorFrameFlag, firedThisStep   it tells
//   clampedVelocity, suppressedByCooldown                                               it tells first
// and never when its last word is one that counts, numbers or picks out one of several (a priority, an index, a
// kind, a mask). A name that says neither leaves the byte a number, which can still be set to 0 or 1.
[[nodiscard]] inline bool namesTruth( std::string_view name ) noexcept {
	static constexpr std::string_view asks[] = {
		"is",	  "has",	 "had",	  "have",	   "use",	 "uses",  "enable", "enables", "disable", "allow", "allows",
		"can",	  "should", "must",	  "was",	   "were",	 "did",	  "does",	  "needs",	 "wants",	 "want",  "require",
		"requires", "apply",	 "invert", "lock",	   "skip",	 "keep",  "show",	  "hide",	 "force",	 "emit",  "include",
		"exclude",  "execute", "advance", "any",	   "all",	 "in",	  "on" };
	static constexpr std::string_view tells[] = {
		"active",	 "valid",	  "visible",	  "hidden",	  "ready",	 "dirty",	 "pending",	  "alive",	 "intact",
		"smooth",	 "healthy",	  "clear",	  "open",	  "eligible", "true",	 "once",	  "flag",	 "safe",
		"additive", "bidirectional", "destructible", "looping",   "sliding",  "colliding", "playing", "hit",	 "flip",
		"broken",	 "fallen",	  "overridden",	  "available" };
	static constexpr std::string_view counts[] = {
		"id",	"count", "index", "idx",	  "mask",	 "bits",  "bit",   "slot",	  "level",   "steps", "substeps",
		"octaves", "rank",  "tag",	  "flags", "team",	 "role",  "foot",  "state",   "mode",	 "kind",  "type",
		"priority", "prio",  "port",  "reg",	  "phase", "tier",  "side",  "zone",	  "code",	 "channel", "group",
		"lane",	"cursor", "depth", "weight", "tokens", "hops" };
	static constexpr std::string_view thisOne[] = { "this" }, moments[] = { "tick", "step", "frame" };
	const Words words = wordsOf( lastPart( name ) );
	if ( words.count == 0 || among( words.last, counts ) )
		return false;
	if ( words.count > 1 && among( words.first, asks ) )
		return true;
	if ( among( words.last, tells ) || participle( words.last ) )
		return true;
	if ( words.count > 2 && among( words.beforeLast, thisOne ) && among( words.last, moments ) )
		return true;
	return words.count > 1 && participle( words.first );
}

[[nodiscard]] inline bool isPadding( std::string_view name ) noexcept {
	const std::string_view last = lastPart( name );
	if ( last == "padding" || last == "_padding" || last == "unused" )
		return true;
	if ( last.starts_with( "pad" ) || last.starts_with( "_pad" ) || last.starts_with( "reserved" ) ) {
		const size_t word = last.starts_with( "_pad" ) ? 4 : last.starts_with( "pad" ) ? 3 : 8;
		for ( const char c : last.substr( word ) )
			if ( c < '0' || c > '9' )
				return false;
		return true;
	}
	return false;
}

template <class T> void scalar( Field& field ) {
	field.size = sizeof( T );
	if constexpr ( std::is_same_v<T, bool> ) {
		field.kind = Kind::Flag;
	} else if constexpr ( std::is_enum_v<T> ) {
		field.isSigned = std::is_signed_v<std::underlying_type_t<T>>;
		if constexpr ( scoped<T> ) {
			field.kind = Kind::Choice;
			field.choices = &choices<T>();
		} else {
			field.kind = Kind::Whole;
		}
	} else if constexpr ( std::is_integral_v<T> ) {
		field.kind = Kind::Whole;
		field.isSigned = std::is_signed_v<T>;
	} else if constexpr ( std::is_floating_point_v<T> ) {
		field.kind = Kind::Real;
	} else {
		field.kind = Kind::Opaque;
	}
}

template <class P>
concept Sized = requires { sizeof( P ); };

// A class with a constructor is not walked by the compiler, and one with private members cannot be walked at
// all. The ones worth walking by hand are the small mathematical ones, which show their x and y.
template <class P>
concept Coordinates = std::is_class_v<P> && std::is_trivially_copyable_v<P> &&
					  std::is_default_constructible_v<P> && requires( P value ) {
						  value.x;
						  value.y;
					  };

// What one element of an array, or one member taken by address, is.
template <class P> void element( Field& field, bool inArray ) {
	if constexpr ( !Sized<P> || std::is_function_v<P> ) {
		field.kind = Kind::Opaque;
	}
#if defined( ORRA_DESCRIBE_SIMD )
	else if constexpr ( std::is_same_v<P, simd_float2> || std::is_same_v<P, simd_float3> ||
						std::is_same_v<P, simd_float4> ) {
		const uint32_t parts = std::is_same_v<P, simd_float2> ? 2 : std::is_same_v<P, simd_float3> ? 3 : 4;
		if ( inArray ) {
			field.element = Kind::Vector;
			field.parts = parts;
		} else {
			field.kind = Kind::Vector;
			field.count = parts;
			field.size = sizeof( P );
		}
	}
#endif
	else if constexpr ( Coordinates<P> || ( std::is_aggregate_v<P> && std::is_trivially_copyable_v<P> &&
											 std::is_class_v<P> ) ) {
		std::shared_ptr<const Type> made = typeOf<P>();
		if ( const uint32_t parts = made->vectorParts() ) {
			if ( inArray ) {
				field.element = Kind::Vector;
				field.parts = parts;
			} else {
				field.kind = Kind::Vector;
				field.count = parts;
				field.size = sizeof( P );
			}
		} else {
			field.record = std::move( made );
			if ( !inArray )
				field.kind = Kind::Opaque; // taken apart by the walk below, which sees its members
		}
	} else if constexpr ( std::is_arithmetic_v<P> || std::is_enum_v<P> ) {
		Field one;
		scalar<P>( one );
		if ( inArray ) {
			field.element = one.kind;
			field.choices = one.choices;
			field.isSigned = one.isSigned;
		} else {
			field.kind = one.kind;
			field.choices = one.choices;
			field.isSigned = one.isSigned;
			field.size = one.size;
		}
	} else {
		field.kind = Kind::Opaque;
	}
}

struct Walk {
	Type& out;
	const std::byte* base;
	// The records the walk is inside. A base class is entered without a name.
	std::vector<std::string> inside;
	std::string next;
	bool begun = false;

	[[nodiscard]] std::string named( std::string_view name ) const {
		std::string full;
		for ( const std::string& part : inside ) {
			if ( !part.empty() )
				full += part + ".";
		}
		return full + std::string( name );
	}
	template <class V> [[nodiscard]] uint32_t at( const V* member ) const noexcept {
		return uint32_t( reinterpret_cast<const std::byte*>( member ) - base );
	}

	// " {\n" enters the record just named, and "}\n" leaves the struct.
	void operator()( const char* format ) {
		if ( !std::strchr( format, '{' ) )
			return;
		if ( begun )
			inside.push_back( std::exchange( next, {} ) );
		begun = true;
	}
	// "%s" names the struct, and "%s}\n" leaves a record inside it.
	void operator()( const char* format, const char* text ) {
		if ( std::strchr( format, '}' ) ) {
			if ( !inside.empty() )
				inside.pop_back();
		} else if ( out.name.empty() ) {
			out.name = text;
		}
	}
	// "%s%s": a base class, whose members are the struct's own.
	void operator()( const char*, const char*, const char* ) { next.clear(); }
	// "%s%s %s =": a member that is a record, about to be walked.
	void operator()( const char*, const char*, const char*, const char* name ) { next = name; }

	// "%s%s %s = %d\n" hands a member over by reference. "%s%s %s = *%p\n" hands over the address of one the
	// compiler has no way to print: an array, a vector type, a class with a constructor.
	template <class V>
	void operator()( const char* format, const char*, const char* type, const char* name, V&& value ) {
		using T = std::remove_cvref_t<V>;
		Field field;
		field.name = named( name );
		field.type = type;
		if constexpr ( std::is_array_v<T> ) {
			// Only characters are handed over as an array.
			field.offset = at( &value );
			field.kind = Kind::Text;
			field.count = uint32_t( std::extent_v<T> );
			field.size = sizeof( T );
		} else if constexpr ( std::is_pointer_v<T> ) {
			using P = std::remove_cv_t<std::remove_pointer_t<T>>;
			if ( std::strstr( format, "*%p" ) ) {
				field.offset = at( value );
				if constexpr ( std::is_array_v<P> && std::is_same_v<std::remove_cv_t<std::remove_extent_t<P>>, char> ) {
					// Characters in a fixed array are text, however the compiler hands them over.
					field.kind = Kind::Text;
					field.count = uint32_t( std::extent_v<P> );
					field.size = sizeof( P );
				} else if constexpr ( std::is_array_v<P> ) {
					using Each = std::remove_cv_t<std::remove_extent_t<P>>;
					field.kind = Kind::Array;
					field.count = uint32_t( std::extent_v<P> );
					field.stride = sizeof( Each );
					field.size = sizeof( P );
					element<Each>( field, true );
				} else {
					element<P>( field, false );
					if constexpr ( Sized<P> )
						field.size = field.size ? field.size : uint32_t( sizeof( P ) );
					// A class the compiler would not walk is walked here, and its members become the struct's.
					if ( field.kind == Kind::Opaque && field.record ) {
						for ( Field inner : field.record->fields ) {
							inner.name = field.name + "." + inner.name;
							inner.offset += field.offset;
							out.fields.push_back( std::move( inner ) );
						}
						return;
					}
				}
			} else {
				field.offset = at( &value );
				field.size = sizeof( T );
				field.kind = Kind::Opaque;
			}
		} else if constexpr ( std::is_arithmetic_v<T> || std::is_enum_v<T> ) {
			field.offset = at( &value );
			scalar<T>( field );
		} else {
			// A vector type, which the compiler prints itself and so hands over by reference.
			field.offset = at( &value );
			element<T>( field, false );
		}
		out.fields.push_back( std::move( field ) );
	}
};

[[nodiscard]] inline int64_t wholeAt( const Field& field, const std::byte* at ) noexcept {
	switch ( field.size ) {
		case 1:
			return field.isSigned ? int64_t( *reinterpret_cast<const int8_t*>( at ) )
								  : int64_t( *reinterpret_cast<const uint8_t*>( at ) );
		case 2: {
			uint16_t raw;
			std::memcpy( &raw, at, 2 );
			return field.isSigned ? int64_t( int16_t( raw ) ) : int64_t( raw );
		}
		case 4: {
			uint32_t raw;
			std::memcpy( &raw, at, 4 );
			return field.isSigned ? int64_t( int32_t( raw ) ) : int64_t( raw );
		}
		default: {
			int64_t raw;
			std::memcpy( &raw, at, 8 );
			return raw;
		}
	}
}

inline void setWhole( const Field& field, std::byte* at, int64_t value ) noexcept {
	std::memcpy( at, &value, std::min<size_t>( field.size, 8 ) ); // little-endian, as every machine here is
}

// Tidies what the walk found into what a client should see.
inline void settle( Type& type ) {
	auto& fields = type.fields;
	// std::array keeps its elements in a member of its own, which is not the engine's name for anything.
	for ( Field& field : fields ) {
		static constexpr std::string_view inner = ".__elems_";
		if ( endsWith( field.name, inner ) )
			field.name.erase( field.name.size() - inner.size() );
	}
	// Floats x, y, z (and w) under one name are one vector. So is a quaternion kept as one vector member.
	for ( size_t i = 0; i < fields.size(); ++i ) {
		static constexpr std::string_view axes[] = { "x", "y", "z", "w" };
		const std::string under( group( fields[i].name ) );
		if ( under.empty() )
			continue;
		if ( fields[i].kind == Kind::Vector && lastPart( fields[i].name ) == "vector" ) {
			const bool alone = std::none_of( fields.begin(), fields.end(), [&]( const Field& other ) {
				return &other != &fields[i] && group( other.name ) == under;
			} );
			if ( alone )
				fields[i].name = under;
			continue;
		}
		size_t run = 0;
		while ( run < 4 && i + run < fields.size() && fields[i + run].kind == Kind::Real &&
				fields[i + run].size == 4 && group( fields[i + run].name ) == under &&
				lastPart( fields[i + run].name ) == axes[run] &&
				fields[i + run].offset == fields[i].offset + run * 4 )
			++run;
		const size_t members = size_t( std::count_if( fields.begin(), fields.end(), [&]( const Field& other ) {
			return group( other.name ) == under;
		} ) );
		if ( run >= 2 && run == members ) {
			Field vector = fields[i];
			vector.name = under;
			vector.kind = Kind::Vector;
			vector.count = uint32_t( run );
			vector.size = uint32_t( run * 4 );
			fields.erase( fields.begin() + ptrdiff_t( i ), fields.begin() + ptrdiff_t( i + run ) );
			fields.insert( fields.begin() + ptrdiff_t( i ), std::move( vector ) );
		}
	}
	for ( Field& field : fields ) {
		if ( isPadding( field.name ) )
			field.hidden = true;
	}
	// An array and the count kept beside it: "targets" with "targetCount", "profileA" with "countA".
	for ( size_t a = 0; a < fields.size(); ++a ) {
		if ( fields[a].kind != Kind::Array )
			continue;
		const std::string_view array = lastPart( fields[a].name );
		for ( size_t c = 0; c < fields.size(); ++c ) {
			const Field& count = fields[c];
			if ( count.kind != Kind::Whole || count.hidden || group( count.name ) != group( fields[a].name ) )
				continue;
			const std::string_view name = lastPart( count.name );
			const bool after = endsWith( name, "Count" ) && name.size() > 5 &&
							   array.starts_with( name.substr( 0, name.size() - 5 ) );
			const bool before = name.starts_with( "count" ) && name.size() > 5 && endsWith( array, name.substr( 5 ) );
			if ( after || before ) {
				fields[a].counted = int( c );
				fields[c].hidden = true;
				break;
			}
		}
	}
	// A byte that starts at 0 or 1 and whose name says it holds a yes or no is a switch (namesTruth says which names).
	for ( Field& field : fields ) {
		if ( field.kind != Kind::Whole || field.size != 1 || field.isSigned || field.hidden )
			continue;
		if ( wholeAt( field, type.usual.data() + field.offset ) <= 1 && namesTruth( field.name ) ) {
			field.kind = Kind::Flag;
			field.byte = true;
		}
	}
}

// The shortest number that reads back as the same float: 0.1f is 0.1, not 0.10000000149.
[[nodiscard]] inline Json real( double value, uint32_t size ) {
	if ( !std::isfinite( value ) )
		return {};
	if ( size != 4 )
		return Json( value );
	char text[40];
	const auto [end, failed] = std::to_chars( text, text + sizeof( text ) - 1, float( value ) );
	if ( failed != std::errc() )
		return Json( value );
	*end = 0;
	return Json( std::strtod( text, nullptr ) );
}

[[nodiscard]] inline double realAt( const std::byte* at, uint32_t size ) noexcept {
	if ( size == 4 ) {
		float raw;
		std::memcpy( &raw, at, 4 );
		return double( raw );
	}
	double raw;
	std::memcpy( &raw, at, 8 );
	return raw;
}

inline void setReal( std::byte* at, uint32_t size, double value ) noexcept {
	if ( size == 4 ) {
		const float narrow = float( value );
		std::memcpy( at, &narrow, 4 );
	} else {
		std::memcpy( at, &value, 8 );
	}
}

} // namespace detail

template <class T> std::shared_ptr<const Type> typeOf() {
	// A struct that also holds something that is not plain, such as a list that grows, is described by its
	// plain fields. What is not plain is left to code, and is never read or written through here.
	static_assert( std::is_class_v<T> && std::is_default_constructible_v<T>, "Only structs are described." );
	static const std::shared_ptr<const Type> made = [] {
		auto type = std::make_shared<Type>();
		// With braces and not with memset, so that every member has the value its declaration gives it.
		static const T usual{};
		type->size = sizeof( T );
		type->usual.resize( sizeof( T ) );
		std::memcpy( type->usual.data(), &usual, sizeof( T ) );
		detail::Walk walk{ *type, reinterpret_cast<const std::byte*>( &usual ), {}, {}, false };
		__builtin_dump_struct( &usual, walk );
		type->name = std::string( detail::unqualified( type->name ) );
		detail::settle( *type );
		return type;
	}();
	return made;
}

// --- Reading and writing by name ---------------------------------------------------------------------

struct Problem {
	std::string path, message;
};
using Problems = std::vector<Problem>;

namespace detail {

[[nodiscard]] inline Json readOne( Kind kind, const Field& field, const std::byte* at, uint32_t size,
								   uint32_t parts );

[[nodiscard]] inline Json readRecord( const Type& type, const std::byte* object );

inline Json readOne( Kind kind, const Field& field, const std::byte* at, uint32_t size, uint32_t parts ) {
	switch ( kind ) {
		case Kind::Flag: {
			// A byte named as a switch that holds another number is read as that number, not as true.
			const uint8_t held = *reinterpret_cast<const uint8_t*>( at );
			return held > 1 ? Json( int64_t( held ) ) : Json( held != 0 );
		}
		case Kind::Whole: {
			Field sized = field;
			sized.size = size;
			const int64_t value = wholeAt( sized, at );
			// A 64-bit value that a double cannot hold goes as text, as everywhere on this wire.
			if ( size == 8 && ( value > ( int64_t( 1 ) << 53 ) || value < -( int64_t( 1 ) << 53 ) ) )
				return Json( field.isSigned ? std::to_string( value ) : std::to_string( uint64_t( value ) ) );
			return Json( value );
		}
		case Kind::Real:
			return real( realAt( at, size ), size );
		case Kind::Choice: {
			Field sized = field;
			sized.size = size;
			const int64_t value = wholeAt( sized, at );
			const std::string_view name = field.choices ? field.choices->name( value ) : std::string_view();
			return name.empty() ? Json( value ) : Json( name );
		}
		case Kind::Vector: {
			Json out = Json::array();
			for ( uint32_t i = 0; i < parts; ++i )
				out.push( real( realAt( at + i * 4, 4 ), 4 ) );
			return out;
		}
		case Kind::Text: {
			const char* text = reinterpret_cast<const char*>( at );
			return Json( std::string( text, strnlen( text, size ) ) );
		}
		default:
			return {};
	}
}

// Puts a value under a dotted name, making the objects on the way.
inline void place( Json& into, std::string_view name, Json value ) {
	const size_t dot = name.find( '.' );
	if ( dot == std::string_view::npos ) {
		into.set( std::string( name ), std::move( value ) );
		return;
	}
	const std::string head( name.substr( 0, dot ) );
	Json inner = into.has( head ) ? into.at( head ) : Json::object();
	place( inner, name.substr( dot + 1 ), std::move( value ) );
	into.set( head, std::move( inner ) );
}

inline Json readRecord( const Type& type, const std::byte* object ) {
	Json out = Json::object();
	for ( const Field& field : type.fields ) {
		if ( field.hidden || field.kind == Kind::Opaque )
			continue;
		const std::byte* at = object + field.offset;
		if ( field.kind != Kind::Array ) {
			place( out, field.name, readOne( field.kind, field, at, field.size, field.count ) );
			continue;
		}
		uint32_t used = field.count;
		if ( field.counted >= 0 ) {
			const Field& count = type.fields[size_t( field.counted )];
			used = uint32_t( std::clamp<int64_t>( wholeAt( count, object + count.offset ), 0, field.count ) );
		}
		Json list = Json::array();
		for ( uint32_t i = 0; i < used; ++i ) {
			const std::byte* each = at + size_t( i ) * field.stride;
			if ( field.record )
				list.push( readRecord( *field.record, each ) );
			else
				list.push( readOne( field.element, field, each, field.element == Kind::Vector ? 4 : field.stride,
									field.parts ) );
		}
		place( out, field.name, std::move( list ) );
	}
	return out;
}

inline void writeRecord( const Type& type, std::byte* object, const Json& values, Problems& problems,
						 const std::string& path, std::string_view under );

inline bool writeOne( Kind kind, const Field& field, std::byte* at, uint32_t size, uint32_t parts,
					  const Json& value, Problems& problems, const std::string& path ) {
	const auto refuse = [&]( std::string message ) {
		problems.push_back( { path, std::move( message ) } );
		return false;
	};
	switch ( kind ) {
		case Kind::Flag:
			if ( value.isBool() || ( value.isWhole() && ( value.integer() == 0 || value.integer() == 1 ) ) ) {
				*reinterpret_cast<uint8_t*>( at ) = value.isBool() ? value.boolean() : value.integer() != 0;
				return true;
			}
			// A byte named as a switch takes back any number it was read as, so that what was read can be written.
			if ( field.byte && value.isWhole() && value.integer() >= 0 && value.integer() <= 255 ) {
				*reinterpret_cast<uint8_t*>( at ) = uint8_t( value.integer() );
				return true;
			}
			return refuse( "is a switch: true or false" );
		case Kind::Whole: {
			int64_t whole = 0;
			if ( value.isWhole() ) {
				whole = value.integer();
			} else if ( value.isString() && size == 8 ) {
				const std::string_view text = value.string();
				uint64_t wide = 0;
				const auto [end, failed] = std::from_chars( text.data(), text.data() + text.size(), wide );
				if ( failed != std::errc() || end != text.data() + text.size() )
					return refuse( "is a whole number" );
				whole = int64_t( wide );
			} else {
				return refuse( "is a whole number" );
			}
			if ( size < 8 ) {
				const int64_t least = field.isSigned ? -( int64_t( 1 ) << ( size * 8 - 1 ) ) : 0;
				const int64_t most = field.isSigned ? ( int64_t( 1 ) << ( size * 8 - 1 ) ) - 1
													: ( int64_t( 1 ) << ( size * 8 ) ) - 1;
				if ( whole < least || whole > most )
					return refuse( "must be " + std::to_string( least ) + " to " + std::to_string( most ) );
			}
			Field sized = field;
			sized.size = size;
			setWhole( sized, at, whole );
			return true;
		}
		case Kind::Real:
			if ( !value.isNumber() || !std::isfinite( value.number() ) )
				return refuse( "is a number" );
			setReal( at, size, value.number() );
			return true;
		case Kind::Choice: {
			Field sized = field;
			sized.size = size;
			if ( value.isString() && field.choices ) {
				if ( const int64_t* known = field.choices->value( value.string() ) ) {
					setWhole( sized, at, *known );
					return true;
				}
				std::string choices;
				for ( const auto& [number, name] : field.choices->names )
					choices += ( choices.empty() ? "" : ", " ) + std::string( name );
				return refuse( "is one of " + choices );
			}
			if ( value.isWhole() ) {
				setWhole( sized, at, value.integer() );
				return true;
			}
			return refuse( "is one of its choices, by name" );
		}
		case Kind::Vector: {
			if ( !value.isArray() || value.size() != parts )
				return refuse( "is " + std::to_string( parts ) + " numbers" );
			for ( uint32_t i = 0; i < parts; ++i ) {
				const Json& part = value.items()[i];
				if ( !part.isNumber() || !std::isfinite( part.number() ) )
					return refuse( "is " + std::to_string( parts ) + " numbers" );
				setReal( at + i * 4, 4, part.number() );
			}
			return true;
		}
		case Kind::Text: {
			if ( !value.isString() || value.string().size() >= size )
				return refuse( "is text of fewer than " + std::to_string( size ) + " characters" );
			std::memset( at, 0, size );
			std::memcpy( at, value.string().data(), value.string().size() );
			return true;
		}
		default:
			return refuse( "cannot be set from here" );
	}
}

inline void writeRecord( const Type& type, std::byte* object, const Json& values, Problems& problems,
						 const std::string& path, std::string_view under ) {
	if ( !values.isObject() ) {
		problems.push_back( { path, "is a set of named values" } );
		return;
	}
	for ( const auto& [key, value] : values.members() ) {
		const std::string name = under.empty() ? key : std::string( under ) + "." + key;
		const std::string where = path.empty() ? key : path + "." + key;
		const Field* field = type.find( name );
		if ( !field ) {
			// A name that leads to members: "conditioner" with values of its own.
			const std::string lead = name + ".";
			const bool leads = std::any_of( type.fields.begin(), type.fields.end(), [&]( const Field& each ) {
				return each.name.starts_with( lead );
			} );
			if ( leads )
				writeRecord( type, object, value, problems, where, name );
			else
				problems.push_back( { where, type.name + " has nothing of this name" } );
			continue;
		}
		if ( field->hidden || field->kind == Kind::Opaque ) {
			problems.push_back( { where, "cannot be set from here" } );
			continue;
		}
		std::byte* at = object + field->offset;
		if ( field->kind != Kind::Array ) {
			writeOne( field->kind, *field, at, field->size, field->count, value, problems, where );
			continue;
		}
		if ( !value.isArray() || value.size() > field->count ||
			 ( field->counted < 0 && value.size() != field->count ) ) {
			problems.push_back( { where, field->counted < 0 ? "is a list of " + std::to_string( field->count )
															: "is a list of at most " +
																  std::to_string( field->count ) } );
			continue;
		}
		for ( uint32_t i = 0; i < value.size(); ++i ) {
			std::byte* each = at + size_t( i ) * field->stride;
			const std::string item = where + "[" + std::to_string( i ) + "]";
			if ( field->record ) {
				// Each element starts from the usual values, whatever the slot held before.
				std::memcpy( each, field->record->usual.data(), field->record->size );
				writeRecord( *field->record, each, value.items()[i], problems, item, {} );
			} else {
				writeOne( field->element, *field, each, field->element == Kind::Vector ? 4 : field->stride,
						  field->parts, value.items()[i], problems, item );
			}
		}
		if ( field->counted >= 0 ) {
			const Field& count = type.fields[size_t( field->counted )];
			setWhole( count, object + count.offset, int64_t( value.size() ) );
		}
	}
}

} // namespace detail

template <class T> [[nodiscard]] Json read( const T& value ) {
	return detail::readRecord( *typeOf<T>(), reinterpret_cast<const std::byte*>( &value ) );
}

// Sets the fields that are named and leaves the others as they are. A name the struct does not have, and a
// value of the wrong kind, are each reported and change nothing.
template <class T> void write( T& value, const Json& values, Problems& problems, const std::string& path = {} ) {
	detail::writeRecord( *typeOf<T>(), reinterpret_cast<std::byte*>( &value ), values, problems, path, {} );
}

// --- What a struct is, for a client to build a form from ---------------------------------------------

namespace detail {

[[nodiscard]] inline Json ruleOf( Kind kind, const Field& field, uint32_t size, uint32_t parts ) {
	Json rule = Json::object();
	switch ( kind ) {
		case Kind::Flag:
			rule.set( "type", "boolean" );
			break;
		case Kind::Whole:
			rule.set( "type", "integer" );
			if ( !field.isSigned )
				rule.set( "minimum", 0 );
			if ( size < 4 )
				rule.set( "maximum", field.isSigned ? ( int64_t( 1 ) << ( size * 8 - 1 ) ) - 1
													: ( int64_t( 1 ) << ( size * 8 ) ) - 1 );
			break;
		case Kind::Real:
			rule.set( "type", "number" );
			break;
		case Kind::Choice: {
			Json names = Json::array();
			if ( field.choices ) {
				for ( const auto& [number, name] : field.choices->names )
					names.push( name );
				rule.set( "x-enum", field.choices->type );
			}
			rule.set( "type", "string" ).set( "enum", std::move( names ) );
			break;
		}
		case Kind::Vector:
			rule.set( "type", "array" )
				.set( "items", Json::object().set( "type", "number" ) )
				.set( "minItems", parts )
				.set( "maxItems", parts );
			break;
		case Kind::Text:
			rule.set( "type", "string" ).set( "maxLength", size ? size - 1 : 0 );
			break;
		default:
			break;
	}
	return rule;
}

[[nodiscard]] inline Json rulesOf( const Type& type, const std::byte* usual ) {
	Json properties = Json::object();
	for ( const Field& field : type.fields ) {
		if ( field.hidden || field.kind == Kind::Opaque )
			continue;
		Json rule;
		if ( field.kind == Kind::Array ) {
			Json each = field.record ? rulesOf( *field.record, field.record->usual.data() )
									 : ruleOf( field.element, field,
											   field.element == Kind::Vector ? 4 : field.stride, field.parts );
			rule = Json::object().set( "type", "array" ).set( "items", std::move( each ) ).set( "maxItems", field.count );
			if ( field.counted < 0 ) {
				rule.set( "minItems", field.count );
				// An array that is always full has a usual value, element by element.
				if ( !field.record ) {
					Json all = Json::array();
					for ( uint32_t i = 0; i < field.count; ++i )
						all.push( readOne( field.element, field, usual + field.offset + size_t( i ) * field.stride,
										   field.element == Kind::Vector ? 4 : field.stride, field.parts ) );
					rule.set( "default", std::move( all ) );
				}
			}
		} else {
			rule = ruleOf( field.kind, field, field.size, field.count );
			rule.set( "default", readOne( field.kind, field, usual + field.offset, field.size, field.count ) );
		}
		rule.set( "x-type", field.type );
		// Under its dotted name, as nested objects with rules of their own.
		std::string_view name = field.name;
		Json* into = &properties;
		std::vector<std::string> lead;
		for ( size_t dot = name.find( '.' ); dot != std::string_view::npos; dot = name.find( '.' ) ) {
			lead.emplace_back( name.substr( 0, dot ) );
			name.remove_prefix( dot + 1 );
		}
		if ( lead.empty() ) {
			into->set( std::string( name ), std::move( rule ) );
			continue;
		}
		// Json hands out copies, so the nested objects are rebuilt from the innermost outwards.
		std::vector<Json> chain;
		const Json* at = &properties;
		for ( const std::string& part : lead ) {
			const Json& inner = at->at( part ).at( "properties" );
			chain.push_back( inner.isObject() ? inner : Json::object() );
			at = &chain.back();
		}
		chain.back().set( std::string( name ), std::move( rule ) );
		for ( size_t i = chain.size(); i-- > 1; )
			chain[i - 1].set( lead[i], Json::object()
										   .set( "type", "object" )
										   .set( "properties", std::move( chain[i] ) )
										   .set( "additionalProperties", false ) );
		properties.set( lead[0], Json::object()
									 .set( "type", "object" )
									 .set( "properties", std::move( chain[0] ) )
									 .set( "additionalProperties", false ) );
	}
	return Json::object()
		.set( "type", "object" )
		.set( "title", type.name )
		.set( "properties", std::move( properties ) )
		.set( "additionalProperties", false );
}

} // namespace detail

// A JSON Schema of the struct: its fields in their declared order, each with its usual value. "x-type" is
// the field's type as the engine declares it, and "x-enum" the enumeration a choice is one of.
template <class T> [[nodiscard]] Json rules() {
	const std::shared_ptr<const Type> type = typeOf<T>();
	return detail::rulesOf( *type, type->usual.data() );
}

// The same, with the usual values taken from a value at hand: one a settings file has already been read into.
template <class T> [[nodiscard]] Json rules( const T& usual ) {
	return detail::rulesOf( *typeOf<T>(), reinterpret_cast<const std::byte*>( &usual ) );
}

} // namespace orra::describe
