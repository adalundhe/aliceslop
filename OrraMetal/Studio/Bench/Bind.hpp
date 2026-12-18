#pragma once

// Binds a subsystem of the engine, so that a person can run it in Studio. A binding says which call runs it and
// nothing else: the controls, the read-outs, the charts and the tables are made from the types of that call.
//
//   #include "../Bind.hpp"
//   #include "Engine/Physics/Thermo/WaveModes.hpp"
//
//   static const orra::bench::Bound waves{ []( orra::bench::Bindings& bind ) {
//       bind.at( "OrraMetal/Engine/Physics/Thermo/WaveModes.hpp", "Capillary-gravity wave dispersion and damping" )
//           .input<Ripple>()
//           .answer( []( const Ripple& in ) { return modes::surface( in.wavenumberPerM, ... ); } )
//           .sweep( "wavenumberPerM", 1, 2000 );
//   } };
//
// WHAT GOES IN
//   .config<C>()            The subsystem's config, read by its own loader through the engine's registry, so the
//                           project's overrides and presets apply as they do in a game. Its limits are asked of
//                           the loader. Its keys are called "config.<key>" here, as its file writes them.
//   .input<I>()             Any plain struct: one of the engine's, or a small one of the binding's own when the
//   .input( I{ ... } )      call takes loose arguments. Every field is a control that starts at the value given.
//                           Name the fields as the engine would, units included: temperatureK, posCm, share01.
//   .input( "wind", I{} )   A second one, whose fields are then called "wind.<field>".
//
// WHAT RUNS
//   .answer( call )         The call. What it returns is what comes out: see Answer.hpp for what may.
//   .answer( "hsM", call )  The same under a name, which a single number or a list needs. Give as many as there
//                           are; each adds to what comes out.
//   .make( call )           Makes something from the config and the inputs that the calls after it use.
//   .step( call )           Moves what was made on by one step. With one, a run is a performance over time: the
//                           answers are read after every step, and what the step itself returns is one of them.
//
// A call asks for what it needs by type, in any order: the config, any input, what was made (as M& in a step
// and const M& elsewhere), the time step in seconds (a float), the Moment, or a Scratch folder for a header
// that writes files. In Objective-C++ it may ask for a Gpu: see Gpu.hpp. An engine Result is unwrapped, and an
// error or an exception is shown in its own words.
//
// The engine does the work, always. A call hands over arguments and hands back what it was given. If nothing of
// a subsystem can be called, it is not bound: say why in Bindings/Unbound.json.
//
// WHAT A PAGE SHOULD KNOW
//   .sweep( "heatJ", -6e5, 3e6 )       what the chart runs along until a person picks another
//   .during( 20, 60 )                  how many seconds a performance lasts, and its steps a second
//   .over( "target", { { 0, 0 }, { 1, 5 } } )   an input that changes over a performance: its value at times
//   .limit( "pressurePa", 1e3, 1e7 )   closer limits than the type or the loader gives
//   .names( "liquid", words )          a whole number that stands for one of a list, offered by name
//   .line( "samples", "wavelengthNm", 380, 780 )   what a list of numbers runs along
//   .figure( call )                    a drawing, where a picture says what numbers cannot
//   .also( header )                    a further header of the engine it truly runs
//
// One file for a domain, in Bindings/. It is compiled by itself, its symbols are its own, and adding it adds
// its bindings: nothing lists them.

#include "Answer.hpp"
#include "Bench.hpp"
#include "Engine/Core/Config.hpp"

#include <algorithm>
#include <cmath>
#include <concepts>
#include <cstdint>
#include <cstdlib>
#include <deque>
#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <source_location>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>
#include <tuple>
#include <type_traits>
#include <utility>
#include <vector>

#include <simd/simd.h>
#include <unistd.h>

// What the files of bindings and the program share. Everything else in a file is its own.
#define ORRA_SHARED __attribute__( ( visibility( "default" ) ) )

namespace orra::bench {

// --- What a call may ask for besides what goes in ----------------------------------------------------

// Where a performance is when a step is taken: the seconds gone before it, and how long it lasts.
struct Moment {
	double seconds = 0., dt = 0.;
	uint64_t step = 0;
};

// A folder of a run's own, for a header that writes files. It is made when it is first asked for and is gone
// when the run is over.
class Scratch {
public:
	Scratch() = default;
	Scratch( const Scratch& ) = delete;
	Scratch& operator=( const Scratch& ) = delete;
	~Scratch() {
		std::error_code ignored;
		if ( !folder_.empty() )
			std::filesystem::remove_all( folder_, ignored );
	}
	[[nodiscard]] const std::filesystem::path& folder() {
		if ( folder_.empty() ) {
			std::string path = ( std::filesystem::temp_directory_path() / "orra-bind-XXXXXX" ).string();
			if ( !::mkdtemp( path.data() ) )
				throw std::runtime_error( "No folder could be made for the run" );
			folder_ = path;
		}
		return folder_;
	}

private:
	std::filesystem::path folder_;
};

// Solid boxes in the world, in centimetres, for a drawing of bodies: the same that the rigid-body bench draws.
class Solids {
public:
	Solids& box( simd_float3 atCm, simd_float3 halfCm, simd_float4 rotation = { 0.f, 0.f, 0.f, 1.f },
				 bool moves = true ) {
		shapes_.push( Json::object()
						  .set( "id", std::to_string( shapes_.size() ) )
						  .set( "kind", moves ? "body" : "static" )
						  .set( "shape", "box" )
						  .set( "positionCm", remote::centimetres( atCm ) )
						  .set( "halfCm", remote::centimetres( halfCm ) )
						  .set( "rotation", remote::vector( rotation ) )
						  .set( "asleep", false ) );
		return *this;
	}
	[[nodiscard]] Json json() && { return std::move( shapes_ ); }

private:
	Json shapes_ = Json::array();
};

// One value of an input at one time of a performance. Between two of them a number glides; a switch, a choice
// and a whole number keep the last.
struct Key {
	double at = 0., value = 0.;
};

// Says that a run is busy with something that is not its own doing, such as compiling a shader, so that the
// time it takes is not held against it.
ORRA_SHARED void busy( std::string_view with );

// --- What a binding comes to ------------------------------------------------------------------------
// Plain data and erased calls: what the program runs. Nobody who writes a binding needs any of it.

using Tag = const void*;

struct Given {
	struct Thing {
		Tag type = nullptr;
		void* object = nullptr;
	};
	std::vector<Thing> things;
	Moment moment;
	Scratch* scratch = nullptr;

	[[nodiscard]] void* find( Tag type ) const {
		for ( const Thing& thing : things )
			if ( thing.type == type )
				return thing.object;
		throw std::logic_error( "A call asks for something this binding does not have" );
	}
};

// One thing a call asks for.
struct Ask {
	Tag type = nullptr;
	std::string name;
	// Whether it asks to be let change it, and whether it asks what time it is.
	bool changes = false, time = false;
	// What the machine has to have for it, such as a GPU.
	std::string needs;
};

// Something that was made, or why it was not.
struct Held {
	std::shared_ptr<void> object;
	std::string problem;
};

struct Card {
	struct Config {
		// What its loader said to one reading: the config, or the key it would not take and why.
		struct Reading {
			std::shared_ptr<void> object;
			std::string key, message, said;
		};
		// Which file its loader reads, from the top of the engine's root, or what it said when it could not.
		struct Located {
			std::string file, problem;
		};
		Tag tag = nullptr;
		std::string type;
		std::function<Located( const std::filesystem::path& root )> locate;
		std::function<Reading( const std::string& json, const std::string& file )> read;
	};
	struct Input {
		std::string name, type;
		Tag tag = nullptr;
		// Its fields, each with the value it starts at.
		Json rules;
		std::function<std::shared_ptr<void>()> fresh;
		std::function<void( void*, const Json&, describe::Problems& )> write;
		std::function<Json( const void* )> read;
		// Sets one number by name, or one part of a vector: "windMps.x".
		std::function<bool( void*, std::string_view name, double value )> set;
	};
	struct Maker {
		std::string type;
		Tag tag = nullptr;
		std::vector<Ask> asks;
		std::function<Held( const Given& )> make;
	};
	struct Answer {
		std::string name;
		std::vector<Ask> asks;
		std::function<Json()> rules;
		std::function<void( const Given&, Listener& )> tell;
	};
	struct Drawing {
		std::vector<Ask> asks;
		std::function<std::pair<std::string, Json>( const Given& )> draw;
	};
	struct Span {
		std::string name;
		double least = 0., most = 0.;
	};
	struct Words {
		std::string name;
		std::vector<std::string> words;
	};
	struct Over {
		std::string name;
		std::vector<Key> keys;
	};
	struct Axis {
		std::string name, along;
		double first = 0., last = 0.;
	};

	std::string header, about, part;
	std::vector<std::string> also;
	std::optional<Config> config;
	std::vector<Input> inputs;
	std::optional<Maker> maker;
	// Takes the step, and tells what it returned when it returns something.
	std::optional<Answer> step;
	std::vector<Answer> answers;
	std::optional<Drawing> drawing;
	std::optional<Span> sweep;
	std::vector<Span> limits;
	std::vector<Words> words;
	std::vector<Over> over;
	std::vector<Axis> axes;
	double seconds = 10., rate = 60.;
	// What is wrong with it that the compiler cannot see. One with a fault is listed with it and is not run.
	std::vector<std::string> faults;
};

namespace detail {

template <class T> inline constexpr char tag = 0;
template <class T> [[nodiscard]] constexpr Tag tagOf() noexcept { return &tag<T>; }

template <class T> [[nodiscard]] std::string typeName() {
	return std::string( describe::detail::unqualified( describe::detail::spelledType<T>() ) );
}

// --- What a call takes, and giving it that -------------------------------------------------------------

template <class F> struct Signature {};
template <class R, class C, class... A> struct Signature<R ( C::* )( A... ) const> {
	using Returns = R;
	using Arguments = std::tuple<A...>;
};
template <class R, class C, class... A>
struct Signature<R ( C::* )( A... ) const noexcept> : Signature<R ( C::* )( A... ) const> {};
template <class R, class... A> struct Signature<R ( * )( A... )> {
	using Returns = R;
	using Arguments = std::tuple<A...>;
};
template <class R, class... A> struct Signature<R ( * )( A... ) noexcept> : Signature<R ( * )( A... )> {};

template <class F> struct Takes : Signature<F> {};
template <class F>
	requires requires { &F::operator(); }
struct Takes<F> : Signature<decltype( &F::operator() )> {};

// A call with a signature of its own, which neither says "auto" of what it takes nor keeps anything.
template <class F>
concept Plain = requires { typename Takes<F>::Arguments; };

// Something that can give itself, such as a Gpu.
template <class T>
concept Ready = requires {
	{ T::ready() } -> std::same_as<T&>;
	T::needs;
};

template <class A> [[nodiscard]] Ask askOf() {
	using T = std::remove_cvref_t<A>;
	Ask out;
	out.name = typeName<T>();
	if constexpr ( std::is_same_v<T, Moment> || std::is_floating_point_v<T> ) {
		out.time = true;
	} else if constexpr ( Ready<T> ) {
		out.needs = T::needs;
	} else if constexpr ( !std::is_same_v<T, Scratch> ) {
		out.type = tagOf<T>();
		out.changes = std::is_lvalue_reference_v<A> && !std::is_const_v<std::remove_reference_t<A>>;
	}
	return out;
}

template <class A> [[nodiscard]] decltype( auto ) give( const Given& from ) {
	using T = std::remove_cvref_t<A>;
	static_assert( !std::is_pointer_v<T> && !std::is_rvalue_reference_v<A>,
				   "A call asks for a thing itself, by value or by reference." );
	if constexpr ( std::is_same_v<T, Moment> )
		return ( from.moment );
	else if constexpr ( std::is_floating_point_v<T> )
		return T( from.moment.dt );
	else if constexpr ( Ready<T> )
		return ( T::ready() );
	else if constexpr ( std::is_same_v<T, Scratch> )
		return ( *from.scratch );
	else
		return ( *static_cast<T*>( from.find( tagOf<T>() ) ) );
}

template <class... A> struct Caller;
template <class... A> struct Caller<std::tuple<A...>> {
	[[nodiscard]] static std::vector<Ask> asks() { return { askOf<A>()... }; }
	template <class F> static decltype( auto ) call( const F& call, [[maybe_unused]] const Given& from ) {
		return call( give<A>( from )... );
	}
};
template <class F> using CallerOf = Caller<typename Takes<F>::Arguments>;

// What a maker made, out of whatever it came wrapped in.
template <class R> struct Made {
	using Type = R;
};
template <class T, class D> struct Made<std::unique_ptr<T, D>> {
	using Type = T;
};
template <class T> struct Made<std::shared_ptr<T>> {
	using Type = T;
};
template <class T> struct Made<std::optional<T>> {
	using Type = T;
};
template <class R>
	requires Unwraps<R>
struct Made<R> {
	using Type = typename Made<typename R::Value>::Type;
};

template <class R> [[nodiscard]] Held hold( R&& made ) {
	using T = std::remove_cvref_t<R>;
	if constexpr ( Unwraps<T> ) {
		if ( !made )
			return { nullptr, worded( made.error() ) };
		return hold( std::move( made ).value() );
	} else if constexpr ( owned<T> ) {
		if ( !made )
			return { nullptr, "nothing was made" };
		return { std::shared_ptr<typename Made<T>::Type>( std::move( made ) ), {} };
	} else if constexpr ( maybe<T> ) {
		if ( !made )
			return { nullptr, "nothing was made" };
		return hold( std::move( *made ) );
	} else {
		return { std::make_shared<T>( std::move( made ) ), {} };
	}
}

// A type that is made whole where it is to stay, so that one which can be neither copied nor moved may be made
// by a call that returns it.
template <class T>
inline constexpr bool bare = !Unwraps<T> && !owned<T> && !maybe<T>;

// The answer's own type, out of what it came wrapped in.
template <class T> struct Inside {
	using Type = T;
};
template <class T>
	requires Unwraps<T>
struct Inside<T> {
	using Type = typename Inside<std::remove_cvref_t<typename T::Value>>::Type;
};
template <class T> struct Inside<std::optional<T>> {
	using Type = typename Inside<T>::Type;
};

[[nodiscard]] inline bool setNumber( const describe::Type& type, std::byte* object, std::string_view name,
									 double value ) {
	const auto put = [&]( const describe::Field& field ) {
		std::byte* at = object + field.offset;
		switch ( field.kind ) {
			case describe::Kind::Flag:
				// A bool is true from one half up; a byte named as a switch takes the whole number it is given.
				*reinterpret_cast<uint8_t*>( at ) =
					field.byte ? uint8_t( std::clamp( std::llround( value ), 0LL, 255LL ) ) : uint8_t( value >= .5 );
				return true;
			case describe::Kind::Whole:
				describe::detail::setWhole( field, at, int64_t( std::llround( value ) ) );
				return true;
			case describe::Kind::Real:
				describe::detail::setReal( at, field.size, value );
				return true;
			case describe::Kind::Choice: {
				// By its place among the names, as everywhere a choice is a number.
				const size_t place = size_t( std::max( 0ll, std::llround( value ) ) );
				if ( !field.choices || place >= field.choices->names.size() )
					return false;
				describe::detail::setWhole( field, at, field.choices->names[place].first );
				return true;
			}
			default:
				return false;
		}
	};
	if ( const describe::Field* field = type.find( name ) )
		return !field->hidden && put( *field );
	const size_t dot = name.rfind( '.' );
	if ( dot == std::string_view::npos || dot + 2 != name.size() )
		return false;
	const describe::Field* vector = type.find( name.substr( 0, dot ) );
	const size_t part = std::string_view( "xyzw" ).find( name.back() );
	if ( !vector || vector->kind != describe::Kind::Vector || part >= vector->count )
		return false;
	describe::detail::setReal( object + vector->offset + part * 4, 4, value );
	return true;
}

} // namespace detail

// --- The binding, as it is written --------------------------------------------------------------------

class Binding {
public:
	Binding( std::string_view header, std::string_view about, std::string_view part ) {
		card_.header = header;
		card_.about = about;
		card_.part = part;
	}
	Binding( const Binding& ) = delete;
	Binding& operator=( const Binding& ) = delete;

	// What goes in --------------------------------------------------------------------------------------

	// The config of the subsystem. `module` is only for one the engine gives no loader for and whose file does
	// not go by the header's own name.
	template <class C> Binding& config( std::string module = {} ) {
		static_assert(
			requires( const ::engine::core::ConfigObject& object ) { C::fromConfig( object, std::string_view() ); },
			"A config is read by the engine's own loader, and this type has no fromConfig. Take it as an input." );
		if ( card_.config )
			card_.faults.push_back( "there are two configs, and a page saves and compares one" );
		Card::Config out;
		out.tag = detail::tagOf<C>();
		out.type = detail::typeName<C>();
		if ( module.empty() )
			module = ownModule();
		out.locate = [module]( const std::filesystem::path& root ) -> Card::Config::Located {
			// A registry that keeps account of what it reads says which file a loader went to.
			::engine::core::ConfigRegistry registry( root, []( std::string_view ) { return std::string( "read" ); } );
			const auto problem = [&]() -> std::string {
				if constexpr ( requires { C::loadDefaultConfig( registry ); } ) {
					auto loaded = C::loadDefaultConfig( registry );
					return loaded ? std::string() : loaded.error().format();
				} else {
					auto loaded = registry.loadEngine<C>( module );
					return loaded ? std::string() : loaded.error().format();
				}
			}();
			for ( const auto& source : registry.sourceSnapshot() )
				return { source.module.generic_string(), {} };
			return { {}, problem.empty() ? "its loader reads no file" : problem };
		};
		out.read = []( const std::string& json, const std::string& file ) -> Card::Config::Reading {
			const auto refused = []( const ::engine::core::ConfigError& error ) -> Card::Config::Reading {
				return { nullptr, error.keyPath, error.message, error.format() };
			};
			auto parsed = ::engine::core::parseConfigJson( json, file );
			if ( !parsed )
				return refused( parsed.error() );
			if ( !parsed.value().isObject() )
				return { nullptr, {}, "is a set of named values", "A config is a set of named values" };
			auto read = C::fromConfig( parsed.value().asObject(), file );
			if ( !read )
				return refused( read.error() );
			return { std::make_shared<C>( std::move( read ).value() ), {}, {}, {} };
		};
		card_.config = std::move( out );
		return *this;
	}

	// A plain struct that goes in, with the values it starts at. A second one has a name.
	template <class I> Binding& input() { return taken( {}, I{} ); }
	template <class I> Binding& input( I start ) { return taken( {}, std::move( start ) ); }
	template <class I> Binding& input( std::string_view name, I start = {} ) {
		return taken( name, std::move( start ) );
	}

	// What runs ----------------------------------------------------------------------------------------

	template <class F> Binding& make( F call ) {
		static_assert( detail::Plain<F>, "A call says the types of what it takes, and keeps nothing between runs." );
		using R = typename detail::Takes<F>::Returns;
		static_assert( !std::is_void_v<R>, "What is made is what this returns." );
		using M = typename detail::Made<std::remove_cvref_t<R>>::Type;
		static_assert( std::is_class_v<M>, "What is made is asked for by its type, so it has to have one of its own." );
		if ( card_.maker )
			card_.faults.push_back( "two things are made: make one struct that holds both" );
		Card::Maker out;
		out.type = detail::typeName<M>();
		out.tag = detail::tagOf<M>();
		out.asks = detail::CallerOf<F>::asks();
		out.make = [call]( const Given& from ) -> Held {
			if constexpr ( detail::bare<std::remove_cvref_t<R>> ) {
				// Made where it stays: what the call returns is never copied or moved.
				return { std::shared_ptr<M>( new M( detail::CallerOf<F>::call( call, from ) ) ), {} };
			} else {
				return detail::hold( detail::CallerOf<F>::call( call, from ) );
			}
		};
		card_.maker = std::move( out );
		return *this;
	}

	template <class F> Binding& step( F call ) {
		static_assert( detail::Plain<F>, "A call says the types of what it takes, and keeps nothing between runs." );
		if ( card_.step )
			card_.faults.push_back( "there are two steps: take both in one" );
		using R = typename detail::Takes<F>::Returns;
		if constexpr ( std::is_void_v<R> ) {
			Card::Answer out;
			out.asks = detail::CallerOf<F>::asks();
			out.rules = [] { return Json(); };
			out.tell = [call]( const Given& from, Listener& ) { detail::CallerOf<F>::call( call, from ); };
			card_.step = std::move( out );
		} else {
			card_.step = told( {}, std::move( call ) );
		}
		return *this;
	}

	template <class F>
		requires( !std::is_convertible_v<F, std::string_view> )
	Binding& answer( F call ) {
		card_.answers.push_back( told( {}, std::move( call ) ) );
		return *this;
	}
	template <class F> Binding& answer( std::string_view name, F call ) {
		if ( name.empty() )
			card_.faults.push_back( "an answer has an empty name" );
		card_.answers.push_back( told( std::string( name ), std::move( call ) ) );
		return *this;
	}

	// A drawing: a Figure, in one unit, or Solids, in centimetres.
	template <class F> Binding& figure( F call ) {
		static_assert( detail::Plain<F>, "A call says the types of what it takes, and keeps nothing between runs." );
		using R = std::remove_cvref_t<typename detail::Takes<F>::Returns>;
		static_assert( std::is_same_v<R, Figure> || std::is_same_v<R, Solids>, "A drawing is a Figure or Solids." );
		Card::Drawing out;
		out.asks = detail::CallerOf<F>::asks();
		out.draw = [call]( const Given& from ) -> std::pair<std::string, Json> {
			R drawn = detail::CallerOf<F>::call( call, from );
			return { std::is_same_v<R, Figure> ? "figure" : "shapes", std::move( drawn ).json() };
		};
		card_.drawing = std::move( out );
		return *this;
	}

	// What a page should know ---------------------------------------------------------------------------

	Binding& sweep( std::string name, double from, double to ) {
		card_.sweep = Card::Span{ std::move( name ), from, to };
		return *this;
	}
	Binding& during( double seconds, double rate = 60. ) {
		card_.seconds = seconds;
		card_.rate = rate;
		return *this;
	}
	Binding& over( std::string name, std::vector<Key> keys ) {
		card_.over.push_back( { std::move( name ), std::move( keys ) } );
		return *this;
	}
	Binding& limit( std::string name, double least, double most ) {
		card_.limits.push_back( { std::move( name ), least, most } );
		return *this;
	}
	Binding& names( std::string name, std::vector<std::string> words ) {
		card_.words.push_back( { std::move( name ), std::move( words ) } );
		return *this;
	}
	Binding& line( std::string name, std::string along, double first, double last ) {
		card_.axes.push_back( { std::move( name ), std::move( along ), first, last } );
		return *this;
	}
	Binding& also( std::string_view header ) {
		card_.also.emplace_back( header );
		return *this;
	}

	[[nodiscard]] const Card& card() const noexcept { return card_; }

private:
	// "OrraMetal/Engine/Graph/Spring.hpp" keeps its config as "Graph/Spring", when it keeps one.
	[[nodiscard]] std::string ownModule() const {
		static constexpr std::string_view root = "OrraMetal/Engine/";
		std::string_view path = card_.header;
		if ( path.starts_with( root ) )
			path.remove_prefix( root.size() );
		return std::string( path.substr( 0, path.rfind( '.' ) ) );
	}

	template <class I> Binding& taken( std::string_view name, I start ) {
		static_assert( std::is_class_v<I> && std::is_default_constructible_v<I> && std::is_copy_constructible_v<I>,
					   "An input is a struct that can be made and copied. Put loose arguments in one of your own." );
		Card::Input out;
		out.name = name;
		out.type = detail::typeName<I>();
		out.tag = detail::tagOf<I>();
		out.rules = describe::rules<I>( start );
		out.fresh = [start]() -> std::shared_ptr<void> { return std::make_shared<I>( start ); };
		out.write = []( void* object, const Json& values, describe::Problems& problems ) {
			describe::write( *static_cast<I*>( object ), values, problems );
		};
		out.read = []( const void* object ) { return describe::read( *static_cast<const I*>( object ) ); };
		out.set = []( void* object, std::string_view field, double value ) {
			return detail::setNumber( *describe::typeOf<I>(), static_cast<std::byte*>( object ), field, value );
		};
		card_.inputs.push_back( std::move( out ) );
		return *this;
	}

	template <class F> [[nodiscard]] static Card::Answer told( std::string name, F call ) {
		static_assert( detail::Plain<F>, "A call says the types of what it takes, and keeps nothing between runs." );
		using R = std::remove_cvref_t<typename detail::Takes<F>::Returns>;
		static_assert( !std::is_void_v<R>, "An answer is what the call returns, and this returns nothing." );
		static_assert( detail::shown<typename detail::Inside<R>::Type>,
					   "Nothing can be shown of this type. Return a small struct with what should be." );
		Card::Answer out;
		out.name = name;
		out.asks = detail::CallerOf<F>::asks();
		out.rules = [] { return detail::rulesOf<R>( {} ); };
		out.tell = [call, name]( const Given& from, Listener& to ) {
			deliver<R>( detail::CallerOf<F>::call( call, from ), name, to );
		};
		return out;
	}

	Card card_;
};

// What the files of bindings are handed to write their bindings in.
class Bindings {
public:
	// A binding of the header at this path. `about` is shown in Studio: a short noun phrase in the subsystem's own
	// terms, nine words at most and no full stop, such as "Posture damage, regeneration and clash resolution". A
	// header with more than one thing to show gives each a name of its own in `part`, a word or two.
	Binding& at( std::string_view header, std::string_view about, std::string_view part = {} ) {
		return all.emplace_back( header, about, part );
	}
	std::deque<Binding> all;
};

// One file of bindings. Making one, as a static of the file, is all it takes to have them run.
struct Domain {
	std::string file;
	std::function<void( Bindings& )> tell;
};
[[nodiscard]] ORRA_SHARED std::vector<Domain>& bound();

struct Bound {
	explicit Bound( std::function<void( Bindings& )> tell,
					std::source_location where = std::source_location::current() ) {
		bound().push_back( { where.file_name(), std::move( tell ) } );
	}
};

} // namespace orra::bench
