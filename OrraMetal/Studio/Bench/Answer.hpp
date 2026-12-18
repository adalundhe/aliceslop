#pragma once

// What comes out of a call, read from the type it returns. A binding writes none of it down.
//
//   a number, a switch, a named choice, text     itself
//   two to four numbers that are one quantity    a vector
//   a list of numbers                            a line
//   a list of records                            a table, and a set of points when its records have a place; a
//                                                list in one of its rows is shown as how long it is
//   a list of bytes                              hexadecimal text, as a digest is written; a fixed array of
//                                                fewer than sixteen is a list of numbers
//   a Picture                                    itself
//   a result of the engine's                     what is in it, or its error as the engine words it
//   something that may be missing                itself, or nothing
//   a record                                     every one of its members, under its own name
//
// Describe.hpp has the plain structs from the compiler, and whatever it can read is read by it, so a struct
// looks the same going in and coming out. What a struct may hold besides plain values, such as a list that
// grows, a string or another result, is found here in the same walk and read by its own type.

#include "Studio/Stage/Describe.hpp"
#include "Engine/Core/Effect.hpp"
#include "Engine/Core/Resource.hpp"
#include "Engine/Remote/Values.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <iterator>
#include <limits>
#include <memory>
#include <optional>
#include <ranges>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

namespace orra::bench {

using describe::Json;

// A list longer than this is cut, and how long it was is said beside it: a line keeps every so many of its
// numbers from end to end, and a table its first records.
inline constexpr size_t longestLine = 2048, longestTable = 500;

// A small picture, at most 256 by 256, a row after a row from the top. Its colours are light that adds up, as
// the engine keeps it, unless they were made ready for a screen. What is brighter than white is shown as white,
// and how bright the brightest was is said beside it.
struct Picture {
	uint32_t width = 0, height = 0;
	std::vector<simd_float4> pixels;
	bool ready = false;

	// With a constructor the compiler hands it over as one thing, wherever in an answer it is.
	Picture() = default;
};
inline constexpr uint32_t largestPicture = 256;

// Whoever hears what a call answered. It wants everything, with the lists, or only the numbers, which is what a
// chart is made of and costs far less, or both.
class Listener {
public:
	virtual ~Listener() = default;
	[[nodiscard]] virtual bool wantsWhole() const noexcept = 0;
	[[nodiscard]] virtual bool wantsNumbers() const noexcept = 0;
	virtual void value( const std::string& name, Json value ) = 0;
	// A switch is 0 or 1, and a choice is the place of its name in the list of them.
	virtual void number( const std::string& name, double value ) = 0;
	virtual void cut( const std::string& name, size_t count ) = 0;
	virtual void refused( const std::string& name, std::string why ) = 0;
};

namespace detail {

// --- The sorts of type there are ---------------------------------------------------------------------

template <class T>
concept Unwraps = requires( const T& result ) {
	typename T::Value;
	typename T::Error;
	static_cast<bool>( result );
	result.value();
	result.error();
};

template <class T> inline constexpr bool maybe = false;
template <class T> inline constexpr bool maybe<std::optional<T>> = true;

template <class T> inline constexpr bool owned = false;
template <class T, class D> inline constexpr bool owned<std::unique_ptr<T, D>> = true;
template <class T> inline constexpr bool owned<std::shared_ptr<T>> = true;

template <class T> inline constexpr bool paired = false;
template <class A, class B> inline constexpr bool paired<std::pair<A, B>> = true;

template <class T, class... Any> inline constexpr bool oneOf = ( std::is_same_v<T, Any> || ... );

template <class T>
concept Written = oneOf<T, std::string, std::string_view, const char*, char*, std::filesystem::path, ::engine::core::Uuid>;

template <class T>
concept Pictured = std::is_same_v<T, Picture>;

template <class T>
concept Numeric = std::is_arithmetic_v<T> || std::is_enum_v<T>;

template <class T>
concept Single = oneOf<T, simd_float2, simd_float3, simd_float4>;
template <class T>
concept Wide = oneOf<T, simd_double2, simd_double3, simd_double4>;
template <class T> inline constexpr uint32_t partsOf = 0;
template <> inline constexpr uint32_t partsOf<simd_float2> = 2;
template <> inline constexpr uint32_t partsOf<simd_float3> = 3;
template <> inline constexpr uint32_t partsOf<simd_float4> = 4;
template <> inline constexpr uint32_t partsOf<simd_double2> = 2;
template <> inline constexpr uint32_t partsOf<simd_double3> = 3;
template <> inline constexpr uint32_t partsOf<simd_double4> = 4;

template <class T>
concept Listed = !Written<T> && !Single<T> && !Wide<T> && std::ranges::input_range<const T>;

template <class T> using Element = std::remove_cvref_t<std::ranges::range_reference_t<const T>>;

template <class T>
concept Bytes = oneOf<T, uint8_t, std::byte>;

// The standard library's own classes are not walked: what is inside one is nobody's quantity.
template <class T>
concept Recorded = std::is_class_v<T> && std::is_default_constructible_v<T> &&
				   ( paired<T> || !describe::detail::spelledType<T>().starts_with( "std::" ) );

// Sixteen bytes or more in a row are a digest, a key or an id, and are written as one. Fewer are numbers.
template <class T> inline constexpr bool digest = false;
template <Bytes B, size_t N> inline constexpr bool digest<B[N]> = N >= 16;
template <Bytes B, size_t N> inline constexpr bool digest<std::array<B, N>> = N >= 16;

// What Describe.hpp reads by itself as a member of a plain struct.
template <class T>
inline constexpr bool known = Numeric<T> || Single<T> || describe::detail::Coordinates<T> ||
							  ( std::is_class_v<T> && std::is_aggregate_v<T> && std::is_trivially_copyable_v<T> );
template <class T, size_t N> inline constexpr bool known<T[N]> = known<T> && !digest<T[N]>;

inline constexpr const char* axes[] = { ".x", ".y", ".z", ".w" };

// How far down an answer a value is.
struct Depth {
	int level = 0;
	// Inside a row of a table, where there is room for how long a list is and not for the list.
	bool row = false;

	// A type may hold itself, as a tree does. Nothing is followed further down than this.
	[[nodiscard]] constexpr bool tooFar() const noexcept { return level > 6; }
	[[nodiscard]] constexpr Depth down() const noexcept { return { level + 1, row }; }
	[[nodiscard]] constexpr Depth inRow() const noexcept { return { level + 1, true }; }
};

[[nodiscard]] inline std::string joined( const std::string& name, const std::string& member ) {
	return name.empty() ? member : member.empty() ? name : name + "." + member;
}

// --- The members of a record that are not plain ------------------------------------------------------

struct Part {
	std::string name;
	uint32_t offset = 0;
	Json ( *rules )( Depth depth ) = nullptr;
	Json ( *read )( const void*, const std::string& name, Listener&, Depth depth ) = nullptr;
	void ( *numbers )( const void*, const std::string& name, Listener&, Depth depth ) = nullptr;
};

struct Shape {
	std::shared_ptr<const describe::Type> plain;
	std::vector<Part> rest;
	// Members Describe.hpp names and cannot read, such as an array of pointers. They are left out.
	std::vector<std::string> blank;
};

template <class T> [[nodiscard]] Json rulesOf( Depth depth );
template <class T> [[nodiscard]] Json read( const T& value, const std::string& name, Listener& to, Depth depth );
template <class T> void numbers( const T& value, const std::string& name, Listener& to, Depth depth );

template <class T>
inline constexpr bool shown =
	Unwraps<T> || maybe<T> || owned<T> || Written<T> || Pictured<T> || Numeric<T> || Single<T> || Wide<T> ||
	Listed<T> || Recorded<T>;

struct RestWalk {
	// Keeps the way into the records inside this one, and the names they lead to.
	describe::detail::Walk way;
	std::vector<Part>& out;

	void operator()( const char* format ) { way( format ); }
	void operator()( const char* format, const char* text ) { way( format, text ); }
	void operator()( const char* format, const char* a, const char* b ) { way( format, a, b ); }
	void operator()( const char* format, const char* a, const char* b, const char* c ) { way( format, a, b, c ); }
	template <class V>
	void operator()( const char* format, const char*, const char*, const char* name, V&& value ) {
		using T = std::remove_cvref_t<V>;
		if constexpr ( std::is_pointer_v<T> ) {
			using P = std::remove_cv_t<std::remove_pointer_t<T>>;
			// A member handed over by its address, and not one that is an address.
			if constexpr ( describe::detail::Sized<P> && !std::is_function_v<P> ) {
				if ( std::strstr( format, "*%p" ) )
					take<P>( name, way.at( value ) );
			}
		} else if constexpr ( Wide<T> ) {
			take<T>( name, way.at( &value ) );
		}
	}

private:
	template <class P> void take( const char* name, uint32_t offset ) {
		if constexpr ( !known<P> && shown<P> ) {
			std::string full = way.named( name );
			// std::array keeps its elements in a member of its own.
			static constexpr std::string_view inner = ".__elems_";
			if ( full.size() > inner.size() && full.ends_with( inner ) )
				full.erase( full.size() - inner.size() );
			out.push_back( { std::move( full ), offset, &rulesOf<P>,
							 []( const void* at, const std::string& called, Listener& to, Depth depth ) {
								 return bench::detail::read( *static_cast<const P*>( at ), called, to, depth );
							 },
							 []( const void* at, const std::string& called, Listener& to, Depth depth ) {
								 bench::detail::numbers( *static_cast<const P*>( at ), called, to, depth );
							 } } );
		}
	}
};

template <class T> [[nodiscard]] const Shape& shapeOf() {
	static const Shape made = [] {
		Shape shape;
		shape.plain = describe::typeOf<T>();
		static const T usual{};
		describe::Type unused;
		RestWalk walk{ { unused, reinterpret_cast<const std::byte*>( &usual ), {}, {}, false }, shape.rest };
		__builtin_dump_struct( &usual, walk );
		for ( const describe::Field& field : shape.plain->fields ) {
			const bool read = std::any_of( shape.rest.begin(), shape.rest.end(),
										   [&]( const Part& part ) { return part.name == field.name; } );
			if ( !read && field.kind == describe::Kind::Array && !field.record &&
				 field.element == describe::Kind::Opaque )
				shape.blank.push_back( field.name );
		}
		return shape;
	}();
	return made;
}

template <class T> [[nodiscard]] const describe::Field& alone() {
	static const describe::Field made = [] {
		describe::Field field;
		describe::detail::element<T>( field, false );
		field.size = sizeof( T );
		return field;
	}();
	return made;
}

[[nodiscard]] inline Json without( const Json& object, const std::string& name ) {
	const size_t dot = name.find( '.' );
	const std::string head = name.substr( 0, dot );
	Json out = Json::object();
	for ( const auto& [key, value] : object.members() ) {
		if ( key != head )
			out.set( key, value );
		else if ( dot != std::string::npos )
			out.set( key, without( value, name.substr( dot + 1 ) ) );
	}
	return out;
}

// Puts a rule under its dotted name among the properties of another.
inline void placeRule( Json& rules, std::string_view name, Json rule ) {
	const size_t dot = name.find( '.' );
	const std::string head( name.substr( 0, dot ) );
	Json properties = rules.at( "properties" ).isObject() ? rules.at( "properties" ) : Json::object();
	if ( dot == std::string_view::npos ) {
		properties.set( head, std::move( rule ) );
	} else {
		Json inner = properties.has( head ) ? properties.at( head ) : Json::object().set( "type", "object" );
		placeRule( inner, name.substr( dot + 1 ), std::move( rule ) );
		properties.set( head, std::move( inner ) );
	}
	rules.set( "properties", std::move( properties ) );
}

// --- Reading -----------------------------------------------------------------------------------------

[[nodiscard]] inline double placeOf( const describe::Field& field, int64_t value ) noexcept {
	if ( field.choices ) {
		for ( size_t i = 0; i < field.choices->names.size(); ++i )
			if ( field.choices->names[i].first == value )
				return double( i );
	}
	return std::numeric_limits<double>::quiet_NaN();
}

[[nodiscard]] inline double numberOf( const describe::Field& field, const std::byte* at ) noexcept {
	switch ( field.kind ) {
		case describe::Kind::Flag:
			// A bool is 0 or 1; a byte named as a switch is whatever number it holds.
			return double( *reinterpret_cast<const uint8_t*>( at ) );
		case describe::Kind::Whole: {
			const int64_t whole = describe::detail::wholeAt( field, at );
			return field.isSigned ? double( whole ) : double( uint64_t( whole ) );
		}
		case describe::Kind::Real:
			return describe::detail::realAt( at, field.size );
		case describe::Kind::Choice:
			return placeOf( field, describe::detail::wholeAt( field, at ) );
		default:
			return std::numeric_limits<double>::quiet_NaN();
	}
}

inline void plainNumbers( const describe::Type& type, const std::byte* object, const std::string& name,
						  Listener& to ) {
	std::string full;
	for ( const describe::Field& field : type.fields ) {
		if ( field.hidden || field.kind == describe::Kind::Opaque || field.kind == describe::Kind::Text )
			continue;
		const std::byte* at = object + field.offset;
		const std::string& called = name.empty() ? field.name : ( full = name + "." + field.name );
		if ( field.kind == describe::Kind::Array ) {
			if ( field.counted >= 0 ) {
				const describe::Field& count = type.fields[size_t( field.counted )];
				to.number( called + ".count", double( describe::detail::wholeAt( count, object + count.offset ) ) );
			} else if ( field.element == describe::Kind::Real && field.count <= 4 ) {
				for ( uint32_t i = 0; i < field.count; ++i )
					to.number( called + axes[i], describe::detail::realAt( at + size_t( i ) * field.stride, field.stride ) );
			}
		} else if ( field.kind == describe::Kind::Vector ) {
			for ( uint32_t i = 0; i < field.count && i < 4; ++i )
				to.number( called + axes[i], describe::detail::realAt( at + size_t( i ) * 4, 4 ) );
		} else {
			to.number( called, numberOf( field, at ) );
		}
	}
}

template <class T> [[nodiscard]] std::string textOf( const T& value ) {
	if constexpr ( std::is_same_v<T, ::engine::core::Uuid> )
		return ::engine::remote::uuidText( value );
	else if constexpr ( std::is_pointer_v<T> )
		return value ? std::string( value ) : std::string();
	else if constexpr ( std::is_same_v<T, std::filesystem::path> )
		return value.string();
	else
		return std::string( value );
}

[[nodiscard]] inline std::string base64( const std::vector<uint8_t>& bytes ) {
	static constexpr char letters[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
	std::string out;
	out.reserve( ( bytes.size() + 2 ) / 3 * 4 );
	for ( size_t i = 0; i < bytes.size(); i += 3 ) {
		const size_t left = bytes.size() - i;
		const uint32_t three = uint32_t( bytes[i] ) << 16 | ( left > 1 ? uint32_t( bytes[i + 1] ) << 8 : 0u ) |
							   ( left > 2 ? uint32_t( bytes[i + 2] ) : 0u );
		out.push_back( letters[three >> 18 & 63] );
		out.push_back( letters[three >> 12 & 63] );
		out.push_back( left > 1 ? letters[three >> 6 & 63] : '=' );
		out.push_back( left > 2 ? letters[three & 63] : '=' );
	}
	return out;
}

// Light that adds up, as a screen takes it.
[[nodiscard]] inline float encoded( float light ) noexcept {
	return light <= .0031308f ? 12.92f * light : 1.055f * std::pow( light, 1.f / 2.4f ) - .055f;
}

[[nodiscard]] inline Json pictured( const Picture& picture ) {
	if ( !picture.width || !picture.height || picture.width > largestPicture || picture.height > largestPicture ||
		 picture.pixels.size() != size_t( picture.width ) * picture.height )
		return {};
	std::vector<uint8_t> bytes;
	bytes.reserve( picture.pixels.size() * 4 );
	float peak = 0.f;
	for ( const simd_float4 pixel : picture.pixels ) {
		for ( int i = 0; i < 4; ++i ) {
			const float value = std::isfinite( pixel[i] ) ? std::max( pixel[i], 0.f ) : 0.f;
			if ( i < 3 )
				peak = std::max( peak, value );
			const float clipped = std::min( value, 1.f );
			bytes.push_back( uint8_t( std::lround( 255.f * ( i == 3 || picture.ready ? clipped : encoded( clipped ) ) ) ) );
		}
	}
	return Json::object()
		.set( "width", picture.width )
		.set( "height", picture.height )
		.set( "peak", describe::detail::real( peak, 4 ) )
		.set( "rgba", base64( bytes ) );
}

template <class T> [[nodiscard]] constexpr size_t fixedCount() noexcept {
	if constexpr ( std::is_array_v<T> )
		return std::extent_v<T>;
	else if constexpr ( requires { std::tuple_size<T>::value; } )
		return std::tuple_size<T>::value;
	else
		return 0;
}

// Two to four numbers in an array of that length are one quantity.
template <class T>
inline constexpr bool few = [] {
	if constexpr ( Listed<T> )
		return std::is_floating_point_v<Element<T>> && fixedCount<T>() >= 2 && fixedCount<T>() <= 4;
	else
		return false;
}();

template <class T> Json rulesOf( Depth depth ) {
	if ( depth.tooFar() )
		return {};
	const auto vector = []( uint32_t parts ) {
		return Json::object()
			.set( "type", "array" )
			.set( "items", Json::object().set( "type", "number" ) )
			.set( "minItems", parts )
			.set( "maxItems", parts );
	};
	if constexpr ( Unwraps<T> ) {
		return rulesOf<std::remove_cvref_t<typename T::Value>>( depth );
	} else if constexpr ( std::is_same_v<T, ::engine::fx::Unit> ) {
		return Json::object().set( "type", "boolean" );
	} else if constexpr ( maybe<T> ) {
		return rulesOf<typename T::value_type>( depth );
	} else if constexpr ( owned<T> ) {
		return rulesOf<std::remove_cv_t<typename T::element_type>>( depth.down() );
	} else if constexpr ( Written<T> ) {
		return Json::object().set( "type", "string" );
	} else if constexpr ( Pictured<T> ) {
		return Json::object().set( "type", "object" ).set( "x-picture", true );
	} else if constexpr ( Numeric<T> || Single<T> ) {
		const describe::Field& field = alone<T>();
		return describe::detail::ruleOf( field.kind, field, field.size, field.count );
	} else if constexpr ( Wide<T> ) {
		return vector( partsOf<T> );
	} else if constexpr ( few<T> ) {
		return vector( uint32_t( fixedCount<T>() ) );
	} else if constexpr ( Listed<T> ) {
		if constexpr ( Bytes<Element<T>> )
			return Json::object().set( "type", "string" );
		if ( depth.row )
			return Json::object().set( "type", "integer" ).set( "x-count", true );
		Json each = rulesOf<Element<T>>( Recorded<Element<T>> ? depth.inRow() : depth.down() );
		if ( each.isNull() )
			return {};
		return Json::object().set( "type", "array" ).set( "items", std::move( each ) );
	} else if constexpr ( Recorded<T> ) {
		const Shape& shape = shapeOf<T>();
		if ( const uint32_t parts = shape.plain->vectorParts() )
			return vector( parts );
		Json rules = describe::detail::rulesOf( *shape.plain, shape.plain->usual.data() );
		for ( const std::string& name : shape.blank ) {
			Json properties = without( rules.at( "properties" ), name );
			rules.set( "properties", std::move( properties ) );
		}
		for ( const Part& part : shape.rest ) {
			if ( Json rule = part.rules( depth.down() ); !rule.isNull() )
				placeRule( rules, part.name, std::move( rule ) );
		}
		return rules;
	} else {
		return {};
	}
}

template <class T> Json read( const T& value, const std::string& name, Listener& to, Depth depth ) {
	if ( depth.tooFar() )
		return {};
	if constexpr ( Unwraps<T> ) {
		if ( value )
			return read( value.value(), name, to, depth );
		return {};
	} else if constexpr ( std::is_same_v<T, ::engine::fx::Unit> ) {
		return Json( true );
	} else if constexpr ( maybe<T> || owned<T> ) {
		if ( value )
			return read( *value, name, to, depth.down() );
		return {};
	} else if constexpr ( Written<T> ) {
		return Json( textOf( value ) );
	} else if constexpr ( Pictured<T> ) {
		return pictured( value );
	} else if constexpr ( Numeric<T> || Single<T> ) {
		const describe::Field& field = alone<T>();
		return describe::detail::readOne( field.kind, field, reinterpret_cast<const std::byte*>( &value ),
										  field.size, field.count );
	} else if constexpr ( Wide<T> ) {
		Json out = Json::array();
		for ( uint32_t i = 0; i < partsOf<T>; ++i )
			out.push( describe::detail::real( value[i], 8 ) );
		return out;
	} else if constexpr ( Listed<T> ) {
		const size_t count = size_t( std::ranges::distance( value ) );
		if constexpr ( Bytes<Element<T>> ) {
			static constexpr char hex[] = "0123456789abcdef";
			std::string text;
			size_t at = 0;
			for ( const auto& each : value ) {
				if ( at++ == 64 ) {
					to.cut( name, count );
					text += "…";
					break;
				}
				text.push_back( hex[uint8_t( each ) >> 4] );
				text.push_back( hex[uint8_t( each ) & 0xf] );
			}
			return Json( std::move( text ) );
		} else {
			if ( depth.row )
				return Json( count );
			// Numbers, and places, are thinned evenly from end to end. Records are a table, read from the top.
			const bool thin = Numeric<Element<T>> || Single<Element<T>> || Wide<Element<T>>;
			const size_t every = thin ? std::max<size_t>( 1, ( count + longestLine - 1 ) / longestLine ) : 1;
			const size_t most = thin ? longestLine : longestTable;
			Json out = Json::array();
			size_t at = 0;
			for ( const auto& each : value ) {
				if ( at++ % every )
					continue;
				if ( out.size() == most )
					break;
				out.push( read<Element<T>>( each, name, to, Recorded<Element<T>> ? depth.inRow() : depth.down() ) );
			}
			if ( count > out.size() )
				to.cut( name, count );
			return out;
		}
	} else if constexpr ( Recorded<T> ) {
		const Shape& shape = shapeOf<T>();
		const auto* bytes = reinterpret_cast<const std::byte*>( &value );
		if ( const uint32_t parts = shape.plain->vectorParts() ) {
			Json out = Json::array();
			for ( uint32_t i = 0; i < parts; ++i )
				out.push( describe::detail::real( describe::detail::realAt( bytes + i * 4, 4 ), 4 ) );
			return out;
		}
		Json out = describe::detail::readRecord( *shape.plain, bytes );
		for ( const std::string& blank : shape.blank )
			out = without( out, blank );
		for ( const Part& part : shape.rest )
			describe::detail::place( out, part.name,
									 part.read( bytes + part.offset, joined( name, part.name ), to, depth.down() ) );
		return out;
	} else {
		return {};
	}
}

template <class T> void numbers( const T& value, const std::string& name, Listener& to, Depth depth ) {
	if ( depth.tooFar() )
		return;
	if constexpr ( Unwraps<T> ) {
		if ( value )
			numbers( value.value(), name, to, depth );
	} else if constexpr ( std::is_same_v<T, ::engine::fx::Unit> ) {
		to.number( name, 1. );
	} else if constexpr ( maybe<T> || owned<T> ) {
		if ( value )
			numbers( *value, name, to, depth.down() );
	} else if constexpr ( Written<T> || Pictured<T> ) {
		return;
	} else if constexpr ( Numeric<T> ) {
		to.number( name, numberOf( alone<T>(), reinterpret_cast<const std::byte*>( &value ) ) );
	} else if constexpr ( Single<T> || Wide<T> ) {
		for ( uint32_t i = 0; i < partsOf<T>; ++i )
			to.number( name + axes[i], double( value[i] ) );
	} else if constexpr ( few<T> ) {
		size_t i = 0;
		for ( const auto& each : value )
			to.number( name + axes[i++], double( each ) );
	} else if constexpr ( Listed<T> ) {
		// What is in a list is no curve. How long it is can be one.
		if constexpr ( fixedCount<T>() == 0 )
			to.number( joined( name, "count" ), double( std::ranges::distance( value ) ) );
	} else if constexpr ( Recorded<T> ) {
		const Shape& shape = shapeOf<T>();
		const auto* bytes = reinterpret_cast<const std::byte*>( &value );
		if ( const uint32_t parts = shape.plain->vectorParts() ) {
			for ( uint32_t i = 0; i < parts; ++i )
				to.number( name + axes[i], describe::detail::realAt( bytes + i * 4, 4 ) );
			return;
		}
		plainNumbers( *shape.plain, bytes, name, to );
		for ( const Part& part : shape.rest )
			part.numbers( bytes + part.offset, joined( name, part.name ), to, depth.down() );
	}
}

// --- Errors, as the engine words them ----------------------------------------------------------------

class Deaf final : public Listener {
public:
	[[nodiscard]] bool wantsWhole() const noexcept override { return true; }
	[[nodiscard]] bool wantsNumbers() const noexcept override { return false; }
	void value( const std::string&, Json ) override {}
	void number( const std::string&, double ) override {}
	void cut( const std::string&, size_t ) override {}
	void refused( const std::string&, std::string ) override {}
};

template <class E> [[nodiscard]] std::string worded( const E& error ) {
	if constexpr ( requires { std::string( error.format() ); } ) {
		return std::string( error.format() );
	} else if constexpr ( std::is_enum_v<E> ) {
		if constexpr ( describe::detail::scoped<E> ) {
			const std::string_view name = describe::choices<E>().name( int64_t( error ) );
			if ( !name.empty() )
				return std::string( name );
		}
		return std::string( describe::detail::unqualified( describe::detail::spelledType<E>() ) ) + " " +
			   std::to_string( int64_t( error ) );
	} else if constexpr ( std::is_convertible_v<const E&, std::string_view> ) {
		return std::string( std::string_view( error ) );
	} else if constexpr ( requires { std::string( error.message ); } ) {
		std::string said( error.message );
		if constexpr ( requires { error.code; } ) {
			if constexpr ( std::is_enum_v<std::remove_cvref_t<decltype( error.code )>> )
				return said.empty() ? worded( error.code ) : "[" + worded( error.code ) + "] " + said;
		}
		return said;
	} else if constexpr ( Recorded<E> ) {
		Deaf deaf;
		return read( error, {}, deaf, {} ).text();
	} else {
		return "refused, with a " + std::string( describe::detail::spelledType<E>() );
	}
}

} // namespace detail

// Hands what a call answered to whoever listens, under a name, or with every member under its own when it has
// none.
template <class T> void deliver( const T& value, const std::string& name, Listener& to ) {
	if constexpr ( detail::Unwraps<T> ) {
		if ( !value )
			return to.refused( name, detail::worded( value.error() ) );
		deliver( value.value(), name, to );
	} else {
		if ( to.wantsWhole() )
			to.value( name, detail::read( value, name, to, {} ) );
		if ( to.wantsNumbers() )
			detail::numbers( value, name, to, {} );
	}
}

} // namespace orra::bench
