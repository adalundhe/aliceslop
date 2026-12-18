#pragma once

// The bench runs parts of the engine that no game uses yet, so that they can be tried with live controls.
//
// Each lab drives one subsystem through the engine's own interface and publishes it over the same remote
// protocol the game speaks: <lab>.get, <lab>.set and whatever it can be made to do. Nothing here is a model
// of a subsystem. What a lab reports is what the subsystem worked out.

#include "Engine/Remote/Protocol.hpp"
#include "Engine/Remote/Values.hpp"

#include <array>
#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

namespace orra::bench {

namespace remote = ::engine::remote;
namespace schema = remote::schema;
using remote::Access;
using remote::Call;
using remote::Json;
using remote::Method;
using remote::Registry;
using remote::rounded;

// A lab's settings. Each is a value the lab owns, with the limits a client may move it within. One table is
// the schema, the reader and the writer, so the three cannot disagree.
class Knobs {
public:
	Knobs& number( std::string name, double& value, double least, double most, std::string_view about ) {
		return add( std::move( name ), schema::number( least, most, about ), &value );
	}
	Knobs& whole( std::string name, int64_t& value, int64_t least, int64_t most, std::string_view about ) {
		return add( std::move( name ), schema::integer( least, most, about ), &value );
	}
	Knobs& flag( std::string name, bool& value, std::string_view about ) {
		return add( std::move( name ), schema::boolean( about ), &value );
	}
	Knobs& choice( std::string name, std::string& value, const std::vector<std::string>& words,
				   std::string_view about ) {
		Json options = Json::array();
		for ( const std::string& word : words )
			options.push( word );
		Json rule = Json::object().set( "type", "string" ).set( "enum", std::move( options ) );
		return add( std::move( name ), schema::described( std::move( rule ), about ), &value );
	}

	// Every setting may be left out of a call, which leaves it as it is.
	[[nodiscard]] Json rule() const {
		Json properties = Json::object();
		for ( const Knob& knob : knobs_ )
			properties.set( knob.name, knob.rule );
		return Json::object()
			.set( "type", "object" )
			.set( "properties", std::move( properties ) )
			.set( "additionalProperties", false );
	}

	void write( Json& out ) const {
		for ( const Knob& knob : knobs_ )
			out.set( knob.name, std::visit(
									[]( const auto* value ) {
										if constexpr ( std::is_same_v<decltype( value ), const double*> )
											return rounded( *value );
										else
											return Json( *value );
									},
									read( knob.value ) ) );
	}

	// The registry has already held the parameters to rule(), so a value that is here is one that fits.
	void take( const Json& params ) {
		for ( Knob& knob : knobs_ ) {
			const Json* given = params.find( knob.name );
			if ( !given )
				continue;
			if ( auto* const* value = std::get_if<double*>( &knob.value ) )
				**value = given->number();
			else if ( auto* const* value = std::get_if<int64_t*>( &knob.value ) )
				**value = given->integer();
			else if ( auto* const* value = std::get_if<bool*>( &knob.value ) )
				**value = given->boolean();
			else if ( auto* const* value = std::get_if<std::string*>( &knob.value ) )
				**value = std::string( given->string() );
		}
	}

private:
	using Value = std::variant<double*, int64_t*, bool*, std::string*>;
	using View = std::variant<const double*, const int64_t*, const bool*, const std::string*>;
	struct Knob {
		std::string name;
		Json rule;
		Value value;
	};
	Knobs& add( std::string name, Json rule, Value value ) {
		knobs_.push_back( { std::move( name ), std::move( rule ), value } );
		return *this;
	}
	[[nodiscard]] static View read( const Value& value ) {
		return std::visit( []( auto* held ) { return View( held ); }, value );
	}
	std::vector<Knob> knobs_;
};

// A parameter with a value to start from, for a client that shows it before anyone has chosen one.
[[nodiscard]] inline Json from( Json rule, double usual ) { return rule.set( "default", usual ); }

// --- What an answer may hold for a client to draw ----------------------------------------------------

using Point = std::array<double, 2>;

struct Curve {
	std::string name;
	std::vector<Point> points;
	// One of a figure's tones, or red, green or blue for a line about that colour. Without one, the lines of a
	// chart are told apart in order.
	std::string_view tone = {};
};

// Lines over one pair of axes. An answer's "charts" is a list of these.
[[nodiscard]] inline Json chart( std::string_view title, std::string_view x, std::string_view y,
								 const std::vector<Curve>& curves ) {
	Json series = Json::array();
	for ( const Curve& curve : curves ) {
		Json points = Json::array();
		for ( const Point& at : curve.points )
			points.push( Json::array().push( rounded( at[0], 1.e5 ) ).push( rounded( at[1], 1.e5 ) ) );
		Json each = Json::object().set( "name", curve.name ).set( "points", std::move( points ) );
		if ( !curve.tone.empty() )
			each.set( "tone", curve.tone );
		series.push( std::move( each ) );
	}
	return Json::object()
		.set( "title", title )
		.set( "x", x )
		.set( "y", y )
		.set( "series", std::move( series ) );
}

// The same against pitch. Its points are in octaves from 1 kHz, evenly spaced as they are heard, and a client
// writes the hertz they stand for.
[[nodiscard]] inline Json pitchChart( std::string_view title, std::string_view y,
									  const std::vector<Curve>& curves ) {
	return chart( title, "Hertz", y, curves ).set( "pitch", true );
}

// One thing with an upper and a lower edge, such as a wave, filled in between.
[[nodiscard]] inline Json bandChart( std::string_view title, std::string_view x, std::string_view y,
									 const Curve& high, const Curve& low ) {
	return chart( title, x, y, { high, low } ).set( "filled", true );
}

// A flat drawing in one unit: areas, lines and dots, each with the tone it should have. An answer's "figure"
// is one of these. The tones are ground, solid, glass, quiet, and first to fifth for things told apart.
class Figure {
public:
	explicit Figure( std::string_view unit ) : unit_( unit ) {}
	Figure& area( std::string_view tone, const std::vector<Point>& points, std::string_view name = {} ) {
		return add( "area", tone, points, name );
	}
	Figure& line( std::string_view tone, const std::vector<Point>& points, std::string_view name = {} ) {
		return add( "line", tone, points, name );
	}
	Figure& dot( std::string_view tone, Point at, std::string_view name = {} ) {
		return add( "dot", tone, { at }, name );
	}
	Figure& box( std::string_view tone, Point low, Point high, std::string_view name = {} ) {
		return area( tone, { low, { high[0], low[1] }, high, { low[0], high[1] } }, name );
	}
	[[nodiscard]] Json json() && {
		return Json::object().set( "unit", unit_ ).set( "marks", std::move( marks_ ) );
	}

private:
	Figure& add( std::string_view shape, std::string_view tone, const std::vector<Point>& points,
				 std::string_view name ) {
		Json list = Json::array();
		for ( const Point& at : points )
			list.push( Json::array().push( rounded( at[0], 1000. ) ).push( rounded( at[1], 1000. ) ) );
		Json mark = Json::object().set( "shape", shape ).set( "tone", tone ).set( "points", std::move( list ) );
		if ( !name.empty() )
			mark.set( "name", name );
		marks_.push( std::move( mark ) );
		return *this;
	}
	std::string unit_;
	Json marks_ = Json::array();
};

// --- A lab -------------------------------------------------------------------------------------------

class Lab {
public:
	// What a client needs to put a lab where it belongs: the methods it owns, what to call it, and the module
	// of the engine it runs.
	struct Card {
		std::string owner, title, summary, module;
	};

	Lab() = default;
	Lab( const Lab& ) = delete;
	Lab& operator=( const Lab& ) = delete;
	virtual ~Lab() = default;

	[[nodiscard]] virtual Card card() const = 0;

	// Registers <owner>.get and <owner>.set over the lab's settings, and whatever else it can do.
	void publish( Registry& methods ) {
		const Card about = card();
		describe( knobs_ );
		changed();
		methods.add( Method{ about.owner + ".get", "Reads the settings and results of " + about.summary,
							 Access::Read, schema::nothing(), schema::any(),
							 [this]( const Json&, Call& ) { return remote::ok( state() ); } } );
		methods.add( Method{ about.owner + ".set",
							 "Changes any of the settings and answers with the results. " + about.summary,
							 Access::Write, knobs_.rule(), schema::any(), [this]( const Json& params, Call& ) {
								 knobs_.take( params );
								 changed();
								 return remote::ok( state() );
							 } } );
		actions( methods, about.owner );
	}

	// Moves whatever runs by itself on by this much time. Says whether anything does.
	virtual bool advance( double ) { return false; }

protected:
	virtual void describe( Knobs& knobs ) = 0;
	// Works the results out again after a setting has changed.
	virtual void changed() {}
	virtual void results( Json& out ) const = 0;
	virtual void actions( Registry&, const std::string& ) {}

	[[nodiscard]] Json state() const {
		Json out = Json::object();
		knobs_.write( out );
		results( out );
		return out;
	}

private:
	Knobs knobs_;
};

} // namespace orra::bench
