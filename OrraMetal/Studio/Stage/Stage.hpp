#pragma once

// The stage: a scene a person lays out and directs, performed by the engine's own systems.
//
// A stage is a document of items. Each item is of a kind, and a kind is one of the engine's own structs,
// described by the compiler (Describe.hpp) with a few notes on how an editor should treat it. The host knows
// which system takes which kind. It does not know what any struct holds, and neither does the editor: a
// field added to the engine arrives in both with the next build.
//
// The host keeps no state between calls. stage.perform takes a document, builds the systems from it, runs
// the whole shot at a fixed rate and answers with what the engine did: every driven value as a curve over
// the shot, where each moving thing was, and what fired when. An editor scrubs that answer. An edit is
// another call, so what is shown always follows from the document alone.

#include "Describe.hpp"
#include "Engine/Core/Config.hpp"
#include "Engine/Remote/Protocol.hpp"
#include "Engine/Remote/Values.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <initializer_list>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace orra::stage {

namespace remote = ::engine::remote;
using describe::Json;
using remote::rounded;

struct V3 {
	double x = 0, y = 0, z = 0;
};

[[nodiscard]] inline V3 v3( simd_float3 v ) noexcept {
	return { v.x, v.y, v.z };
}

[[nodiscard]] inline Json point( V3 at ) {
	return Json::array().push( rounded( at.x, 100. ) ).push( rounded( at.y, 100. ) ).push( rounded( at.z, 100. ) );
}

[[nodiscard]] inline bool readPoint( const Json& value, V3& out ) noexcept {
	if ( !value.isArray() || value.size() != 3 )
		return false;
	out = { value.items()[0].number(), value.items()[1].number(), value.items()[2].number() };
	return std::isfinite( out.x ) && std::isfinite( out.y ) && std::isfinite( out.z );
}

// --- The document ------------------------------------------------------------------------------------

struct Item {
	std::string id, kind, name;
	Json values = Json::object();
};

struct Document {
	double seconds = 10.;
	double rate = 30.;
	std::vector<Item> items;

	[[nodiscard]] const Item* find( std::string_view id ) const noexcept {
		for ( const Item& item : items )
			if ( item.id == id )
				return &item;
		return nullptr;
	}
};

// Something about one item that the engine would not take, in words for the person who made it.
struct Fault {
	std::string item, path, message;
};
using Faults = std::vector<Fault>;

inline void take( Faults& faults, const std::string& item, const describe::Problems& problems ) {
	for ( const describe::Problem& problem : problems )
		faults.push_back( { item, problem.path, problem.message } );
}

// --- Kinds -------------------------------------------------------------------------------------------

namespace detail {

[[nodiscard]] inline Json without( const Json& object, std::string_view key ) {
	Json out = Json::object();
	for ( const auto& [name, value] : object.members() )
		if ( name != key )
			out.set( name, value );
	return out;
}

// Changes one property of a schema, by its dotted name. Says whether there is one.
inline bool edit( Json& rules, std::string_view name, const std::function<Json( Json )>& change ) {
	const size_t dot = name.find( '.' );
	const std::string head( name.substr( 0, dot ) );
	const Json& properties = rules.at( "properties" );
	if ( !properties.has( head ) )
		return false;
	Json property = properties.at( head );
	if ( dot == std::string_view::npos ) {
		property = change( std::move( property ) );
	} else if ( !edit( property, name.substr( dot + 1 ), change ) ) {
		return false;
	}
	Json changed = property.isNull() ? without( properties, head ) : Json( properties );
	if ( !property.isNull() )
		changed.set( head, std::move( property ) );
	rules.set( "properties", std::move( changed ) );
	return true;
}

// The unit a number's name ends in, for a length or an angle.
[[nodiscard]] inline std::string_view unitOf( std::string_view name ) noexcept {
	for ( const auto& [ending, unit] : { std::pair<std::string_view, std::string_view>{ "Cm", "cm" },
										 { "Mm", "mm" },
										 { "M", "m" },
										 { "Deg", "deg" },
										 { "Rad", "rad" } } )
		if ( name.ends_with( ending ) )
			return unit;
	return {};
}

} // namespace detail

// How a shape is laid, for the notes that say a number is one: Kind::reach and those after it. Each names another
// field of the same struct by its dotted name. What is left out is the plain case: a shape is measured from the
// place the struct itself keeps, and is about nothing.
struct Laid {
	// The place it is measured from. A field that names another item stands for where that item is.
	std::string_view from = {};
	// What it is about: a direction, a place looked at, an angle about the upright, or a turn.
	std::string_view about = {};
	// The distance it goes on from, for one that begins where another ends.
	std::string_view past = {};
	// What the engine multiplies it by.
	std::string_view by = {};
	// What a performance records of the way a panel's width runs, and its height. Only the engine knows how it
	// turns a panel that it points somewhere.
	std::string_view across = {}, up = {};
	// Its unit, where its name does not end in one: cm, m, mm, deg or rad.
	std::string_view unit = {};
	// An angle from one side to the other, where the usual one is from the middle out.
	bool whole = false;
	// A height that is counted downwards.
	bool down = false;
	// Only while `other` has one of `values`, for a field that is one thing for one choice and another for the
	// next.
	std::string_view other = {};
	std::initializer_list<std::string_view> values = {};
};

// What a thing of one kind is, and what an editor needs to know to present it. The values are the engine's
// struct. The notes are the few things a struct cannot say about itself: which of its numbers is a place,
// which names another thing, which only matter for one choice of another.
class Kind {
public:
	// "show.zone": the system that takes it, and the part it plays.
	std::string kind, owner, role;
	// The engine's name for the struct.
	std::string type;
	// What it does to a parameter, when it drives one: where, when, time, from or keep. And which of its
	// fields names the parameter.
	std::string pillar, param;
	// One per stage, such as the clock.
	bool single = false;
	Json rules = Json::object();
	Json head = Json::array();
	// A note that names a field the engine no longer has. The kind is still offered, and says so.
	std::string fault;
	// What sort of thing it is and the tone it is drawn in, and for one that gives light, where its light is.
	std::string sort, tone;
	Json shine;

	template <class T> [[nodiscard]] static Kind of( std::string owner, std::string role ) {
		Kind out;
		out.kind = owner + "." + role;
		out.owner = std::move( owner );
		out.role = std::move( role );
		out.type = describe::typeOf<T>()->name;
		out.rules = describe::rules<T>();
		return out;
	}

	// A field the host fills in itself, such as the number an item is known to the engine by.
	Kind& own( std::string_view name ) {
		return note( name, []( Json ) { return Json(); } );
	}
	// A field that names another item. The engine keeps a number; the document keeps the item's id, or any
	// name a person gives an event, and the host turns it into the number.
	Kind& names( std::string_view name, std::initializer_list<std::string_view> kinds ) {
		Json list = Json::array();
		for ( const std::string_view kind : kinds )
			list.push( kind );
		return note( name, [list]( Json was ) {
			Json rule = Json::object().set( "type", "string" ).set( "default", "" ).set( "x-ref", list );
			for ( const char* kept : { "x-when", "x-unless", "x-type" } )
				if ( was.has( kept ) )
					rule.set( kept, was.at( kept ) );
			return rule;
		} );
	}
	// A name of another item that is no field of the struct: the host makes the connection in code.
	Kind& link( std::string name, std::initializer_list<std::string_view> kinds ) {
		Json list = Json::array();
		for ( const std::string_view kind : kinds )
			list.push( kind );
		Json properties = rules.at( "properties" );
		properties.set( std::move( name ),
						Json::object().set( "type", "string" ).set( "default", "" ).set( "x-ref", std::move( list ) ) );
		rules.set( "properties", std::move( properties ) );
		return *this;
	}
	// A list kept beside the struct, such as the keys of a lane.
	Kind& list( std::string name, Json each, uint32_t most ) {
		// What is wrong with the notes on an entry is wrong with the kind that keeps the list.
		if ( fault.empty() )
			fault = std::string( each.at( "x-fault" ).string() );
		Json properties = rules.at( "properties" );
		properties.set( std::move( name ), Json::object()
											   .set( "type", "array" )
											   .set( "items", std::move( each ) )
											   .set( "maxItems", most ) );
		rules.set( "properties", std::move( properties ) );
		return *this;
	}
	// What a new entry of a list starts as, where that is not what the struct starts as: the engine's own way
	// of adding one, such as a zone's target that it adds switched on though the struct begins switched off.
	Kind& fresh( std::string_view list, Json values ) {
		const Json& members = rules.at( "properties" ).at( list ).at( "items" ).at( "properties" );
		for ( const auto& [name, value] : values.members() ) {
			if ( !members.has( name ) ) {
				missing( std::string( list ) + "." + name );
				return *this;
			}
		}
		return note( list, [&values]( Json rule ) {
			Json each = rule.at( "items" );
			each.set( "x-fresh", values );
			return rule.set( "items", std::move( each ) );
		} );
	}
	// One of a list of names that is not an enumeration of the engine's: the list was made from something
	// else the engine has, such as the fields of a struct.
	Kind& choose( std::string name, const std::vector<std::string>& values ) {
		Json list = Json::array();
		for ( const std::string& value : values )
			list.push( value );
		Json properties = rules.at( "properties" );
		properties.set( std::move( name ), Json::object()
											   .set( "type", "string" )
											   .set( "enum", std::move( list ) )
											   .set( "default", values.empty() ? std::string() : values.front() ) );
		rules.set( "properties", std::move( properties ) );
		return *this;
	}
	// A list that is a curve: each entry a point, with one field for where along and one for how much. While
	// `other` has one of `values` the curve runs along the shot's own time; with no such field it always does.
	Kind& curve( std::string_view name, std::string_view along, std::string_view amount, std::string_view other = {},
				 std::initializer_list<std::string_view> values = {} ) {
		Json how = Json::object().set( "x", along ).set( "y", amount );
		if ( !other.empty() ) {
			Json list = Json::array();
			for ( const std::string_view value : values )
				list.push( value );
			how.set( "shotWhen", Json::object().set( std::string( other ), std::move( list ) ) );
		}
		return mark( name, "x-curve", std::move( how ) );
	}
	// A struct whose slots mean something different for each value of one of its fields. The notes say, value
	// by value, which slots are used and what each then is: its title and unit, the kinds of thing it names,
	// or which of the engine's enumerations it is one of. A slot is shown only for the values that use it. A
	// value the notes do not mention shows every slot under the engine's own name.
	Kind& parts( std::string_view by, const Json& notes, const std::function<Json( std::string_view )>& enumerated,
				 const std::string& inside = {} ) {
		if ( !has( inside + std::string( by ) ) ) {
			missing( by );
			return *this;
		}
		Json known = Json::array(), needs = Json::object();
		std::map<std::string, Json> roles;
		for ( const auto& [value, said] : notes.members() ) {
			known.push( value );
			if ( said.at( "needs" ).isString() )
				needs.set( value, said.at( "needs" ) );
			for ( const auto& [slot, role] : said.at( "slots" ).members() ) {
				Json given = role.isObject() ? Json( role ) : Json::object();
				if ( role.at( "enum" ).isString() ) {
					Json names = enumerated( role.at( "enum" ).string() );
					if ( names.isNull() ) {
						fault = "notes name " + std::string( role.at( "enum" ).string() ) + ", which the engine does not have";
						continue;
					}
					given.set( "x-enum", role.at( "enum" ) ).set( "enum", std::move( names ) );
				}
				Json& into = roles[slot];
				if ( into.isNull() )
					into = Json::object();
				into.set( value, std::move( given ) );
			}
		}
		for ( const auto& [slot, each] : roles ) {
			const Json as = Json::object().set( "by", inside + std::string( by ) ).set( "roles", each ).set( "known", known );
			note( inside + slot, [&as]( Json was ) { return was.set( "x-as", as ); } );
		}
		if ( needs.size() )
			note( inside + std::string( by ), [&needs]( Json was ) { return was.set( "x-needs", needs ); } );
		return *this;
	}
	// The path of a file that is no field of the struct, of one of these kinds: the host reads it.
	Kind& file( std::string name, std::initializer_list<std::string_view> extensions ) {
		Json list = Json::array();
		for ( const std::string_view each : extensions )
			list.push( each );
		Json properties = rules.at( "properties" );
		properties.set( std::move( name ),
						Json::object().set( "type", "string" ).set( "default", "" ).set( "x-file", std::move( list ) ) );
		rules.set( "properties", std::move( properties ) );
		return *this;
	}
	// A place in the world, in centimetres, that can be put somewhere by hand.
	Kind& place( std::string_view name ) { return mark( name, "x-point", true ); }
	// A turn kept as a quaternion, its real part last: shown as three angles.
	Kind& turn( std::string_view name ) { return mark( name, "x-turn", true ); }
	// A time on the shot, in seconds.
	Kind& time( std::string_view name ) { return mark( name, "x-time", true ); }

	// What shape in the world a field is, so that the picture draws it where the thing stands and a person takes
	// hold of it there. Nothing is drawn while the field means nothing, or while what it is measured from does.
	//
	// A distance from a place: a ring, square to what it is about. About nothing it is level, and stands for a
	// ball.
	Kind& reach( std::string_view name, const Laid& how = {} ) { return shape( name, "x-reach", how, 1 ); }
	// An angle about a way: an inner one, an outer one, or both.
	Kind& cone( std::string_view inner, std::string_view outer, const Laid& how ) {
		const auto one = [&]( std::string_view name, const char* which, std::string_view beside ) {
			if ( name.empty() )
				return;
			Json says = Json::object();
			if ( !beside.empty() )
				says.set( which, beside );
			if ( how.whole )
				says.set( "whole", true );
			shape( name, "x-cone", how, 1, std::move( says ) );
		};
		one( inner, "outer", outer );
		one( outer, "inner", inner );
		return *this;
	}
	// A width and a height from edge to edge, for a panel about its place.
	Kind& size( std::string_view width, std::string_view height, const Laid& how ) {
		const auto one = [&]( std::string_view name, const char* side, std::string_view beside ) {
			if ( how.across.empty() || how.up.empty() )
				wrong( name, "is a side of a panel and nothing says what is recorded of the way it runs" );
			shape( name, "x-size", how, 1,
				   Json::object().set( "side", side ).set( "beside", beside ).set( "across", how.across ).set( "up", how.up ) );
		};
		one( width, "across", height );
		one( height, "up", width );
		return *this;
	}
	// Half of a volume's size each way, in three numbers, turned with what it is about.
	Kind& size( std::string_view halves, const Laid& how = {} ) { return shape( halves, "x-size", how, 3 ); }
	// The way a thing points: a direction, an angle about the upright, or, where the field is noted as a place
	// too, that place.
	Kind& aim( std::string_view name, const Laid& how = {} ) { return shape( name, "x-aim", how, 0 ); }
	// A second place, which makes a line with the first: a tube, a beam, a rope.
	Kind& end( std::string_view name, const Laid& how = {} ) { return shape( name, "x-end", how, 3 ); }
	// A height above the ground, or above the place it is measured from.
	Kind& level( std::string_view name, const Laid& how = {} ) {
		return shape( name, "x-level", how, 1, how.down ? Json::object().set( "down", true ) : Json::object() );
	}
	// What a performance calls a field as the shot runs, where that is not the field's own name: the engine moves
	// a thing on from where it was set.
	Kind& recorded( std::string_view name, std::string_view as ) { return mark( name, "x-recorded", as ); }
	// The least and the most the engine takes a number to be. Null where it sets no bound.
	Kind& within( std::string_view name, const Json& least, const Json& most ) {
		return note( name, [&]( Json rule ) {
			if ( !least.isNull() )
				rule.set( "minimum", least );
			if ( !most.isNull() )
				rule.set( "maximum", most );
			return rule;
		} );
	}
	// What sort of thing it is, and the tone it is drawn in, so that an editor lists and draws it and knows no
	// kind by name. The sorts are few, and none is the name of an icon: spot (a place that matters), region (a part
	// of the world where something holds), path (a run of places), moment (something at one time), cue (values
	// sent out together), rule (waits for something, then acts), curve (a value over time), mapping (one value
	// made from another), goal (a value to reach or to keep), check (watches, and says), clock, signal (something
	// measured, or sent), camera, picture (what a picture goes through: a lens, a film, a grade), light, person,
	// link (several kept together), body, pose, object, ground, weather and water. The tones are a Shape's. A kind
	// that says nothing is shown by a plain mark.
	Kind& looks( std::string_view what, std::string_view in ) {
		sort = std::string( what );
		tone = std::string( in );
		return *this;
	}
	// A thing that gives light: the angle its beam opens to, and what a performance records of the light's colour
	// and, from nothing to full, of its strength.
	Kind& shines( std::string_view beam, std::string_view colour, std::string_view strength ) {
		if ( !has( beam ) )
			missing( beam );
		shine = Json::object().set( "beam", beam ).set( "colour", colour ).set( "strength", strength );
		return *this;
	}
	// Only means something while another field has one of these values.
	Kind& when( std::string_view name, std::string_view other, std::initializer_list<std::string_view> values ) {
		return depends( name, "x-when", other, values );
	}
	Kind& unless( std::string_view name, std::string_view other, std::initializer_list<std::string_view> values ) {
		return depends( name, "x-unless", other, values );
	}
	// The fields to show first, in this order. The rest are a step away.
	Kind& first( std::initializer_list<std::string_view> names ) {
		for ( const std::string_view name : names ) {
			if ( !has( name ) )
				missing( name );
			head.push( name );
		}
		return *this;
	}
	Kind& drives( std::string_view field, std::string_view how ) {
		if ( !field.empty() && !has( field ) )
			missing( field );
		param = std::string( field );
		pillar = std::string( how );
		return *this;
	}
	Kind& only() {
		single = true;
		return *this;
	}

	[[nodiscard]] bool has( std::string_view name ) const {
		Json copy = rules;
		return detail::edit( copy, name, []( Json same ) { return same; } );
	}

	[[nodiscard]] Json json() const {
		Json out = Json::object()
					   .set( "kind", kind )
					   .set( "owner", owner )
					   .set( "role", role )
					   .set( "type", type )
					   .set( "single", single )
					   .set( "head", head )
					   .set( "rules", rules );
		if ( !pillar.empty() )
			out.set( "pillar", pillar ).set( "param", param );
		if ( !sort.empty() )
			out.set( "sort", sort ).set( "tone", tone );
		if ( !shine.isNull() )
			out.set( "shine", shine );
		if ( !fault.empty() )
			out.set( "fault", fault );
		return out;
	}

private:
	Kind& note( std::string_view name, const std::function<Json( Json )>& change ) {
		if ( !detail::edit( rules, name, change ) )
			missing( name );
		return *this;
	}
	Kind& mark( std::string_view name, const char* key, Json value ) {
		return note( name, [key, value]( Json rule ) {
			rule.set( key, value );
			return rule;
		} );
	}
	// The rule of a field by its dotted name, or null.
	[[nodiscard]] const Json& ruleOf( std::string_view name ) const {
		const Json* found = &rules;
		while ( !name.empty() ) {
			const size_t dot = name.find( '.' );
			found = &found->at( "properties" ).at( name.substr( 0, dot ) );
			name = dot == std::string_view::npos ? std::string_view() : name.substr( dot + 1 );
		}
		return *found;
	}
	// Marks a field as a shape, and holds the note against the struct: every field it names must be there, the
	// field must be as many numbers as the shape is made of, one or three (nought is either), and one number must
	// have a unit, in its name or said. A mark is a list, since a field may be laid one way for one choice of
	// another field and another way for the next: each is said by a note of its own.
	Kind& shape( std::string_view name, const char* key, const Laid& how, int64_t made, Json says = Json::object() ) {
		const Json& rule = ruleOf( name );
		const bool there = !rule.isNull(), one = rule.at( "type" ).string() == "number";
		const int64_t least = rule.at( "minItems" ).integer(), most = rule.at( "maxItems" ).integer();
		const int64_t numbers = one ? 1 : least == most ? most : 0;
		const std::string_view unit = how.unit.empty() ? detail::unitOf( name ) : how.unit;
		for ( const auto& [part, field] : { std::pair<const char*, std::string_view>{ "from", how.from },
											{ "about", how.about },
											{ "past", how.past },
											{ "by", how.by } } ) {
			if ( field.empty() )
				continue;
			if ( ruleOf( field ).isNull() )
				missing( field );
			says.set( part, field );
		}
		if ( !how.other.empty() ) {
			if ( ruleOf( how.other ).isNull() )
				missing( how.other );
			Json list = Json::array();
			for ( const std::string_view value : how.values )
				list.push( value );
			says.set( "when", Json::object().set( std::string( how.other ), std::move( list ) ) );
		}
		if ( !unit.empty() )
			says.set( "unit", unit );
		if ( there && numbers == 0 )
			wrong( name, "is noted as a shape and is no number" );
		else if ( there && ( made ? numbers != made : numbers != 1 && numbers != 3 ) )
			wrong( name, "is noted as a shape that is not made of " + std::to_string( numbers ) );
		else if ( there && one && unit.empty() )
			wrong( name, "is noted as a shape and nothing says its unit" );
		Json all = ruleOf( name ).at( key );
		return mark( name, key, std::move( all.push( std::move( says ) ) ) );
	}
	Kind& depends( std::string_view name, const char* key, std::string_view other,
				   std::initializer_list<std::string_view> values ) {
		Json list = Json::array();
		for ( const std::string_view value : values )
			list.push( value );
		const std::string field( other );
		return note( name, [key, field, list]( Json rule ) {
			// Said of two other fields, both must hold.
			Json all = rule.at( key );
			all.set( field, list );
			rule.set( key, std::move( all ) );
			return rule;
		} );
	}
	void missing( std::string_view name ) {
		if ( fault.empty() )
			fault = type + " has no " + std::string( name ) + " any more";
		// Kept in the rules too, which are all that goes with the entries of a list.
		rules.set( "x-fault", fault );
	}
	void wrong( std::string_view name, std::string_view why ) {
		if ( fault.empty() )
			fault = type + ": " + std::string( name ) + " " + std::string( why );
		rules.set( "x-fault", fault );
	}
};

// --- What a performance answers with -----------------------------------------------------------------

// Lines and dots in the world, in centimetres, for a thing that has a shape of its own. The tones are the
// ones every figure in Studio uses.
struct Shape {
	// segments: pairs of points. line: points joined in order. dots: points.
	std::string form, tone;
	std::vector<V3> points;
};

class Recorder {
public:
	explicit Recorder( uint32_t frames ) : frames_( frames ) {}

	// One number this frame. A value that is not given in a frame keeps the one before.
	void value( const std::string& thing, const std::string& name, double value ) {
		std::vector<float>& curve = values_[thing][name];
		if ( curve.empty() )
			curve.reserve( frames_ );
		// A frame that was missed is filled with what came before, or with this first value.
		while ( curve.size() < frame_ )
			curve.push_back( curve.empty() ? float( value ) : curve.back() );
		if ( curve.size() == frame_ )
			curve.push_back( float( value ) );
		else
			curve.back() = float( value );
	}
	void place( const std::string& thing, const std::string& name, V3 at ) {
		value( thing, name + ".x", at.x );
		value( thing, name + ".y", at.y );
		value( thing, name + ".z", at.z );
	}
	void shape( const std::string& thing, Shape shape ) { shapes_[thing].push_back( std::move( shape ) ); }
	[[nodiscard]] bool shaped( const std::string& thing ) const { return shapes_.contains( thing ); }
	// Something said about a thing in words, such as where its model was written.
	void text( const std::string& thing, std::string name, std::string value ) {
		texts_[thing][std::move( name )] = std::move( value );
	}
	void event( std::string kind, std::string thing, std::string text = {} ) {
		events_.push_back( { frame_, std::move( kind ), std::move( thing ), std::move( text ), speaker_ } );
	}
	void eventAt( uint32_t frame, std::string kind, std::string thing, std::string text = {} ) {
		const uint32_t clamped = frames_ ? std::min( frame, frames_ - 1u ) : 0u;
		events_.push_back( { clamped, std::move( kind ), std::move( thing ), std::move( text ), speaker_ } );
	}
	// Who is speaking. The host names a system before it runs, and what is then recorded as having happened
	// is put down to that system, so a system need not know what it is called.
	void speaker( std::string name ) { speaker_ = std::move( name ); }
	// What a kind of happening is, said once by a system that raises it: how it reads after the name of the
	// thing it happened to ("arrived at"), what sort of happening it is, and the kind it brings to an end
	// when it ends one. An editor words and draws what happened from this and knows no system's events itself.
	// The sorts are few: where (something came into or left a place), when (a moment was passed), decide (a
	// rule fired), reach (something got where it was going), tell (one system told the others), command
	// (something was ordered to go) and alarm (something must not be let pass).
	void says( std::string kind, std::string reads, std::string sort, std::string ends = {} ) {
		sayings_[std::move( kind )] = { std::move( reads ), std::move( sort ), std::move( ends ) };
	}
	void next() { ++frame_; }
	[[nodiscard]] uint32_t frame() const noexcept { return frame_; }
	[[nodiscard]] uint32_t frameCount() const noexcept { return frames_; }
	[[nodiscard]] const std::map<std::string, std::map<std::string, std::vector<float>>>&
	recordedValues() const noexcept {
		return values_;
	}

	// {things:{id:{values:{name: number | [per frame]}, shapes:[...]}}, events:[...]}. A value that never
	// changes is sent once.
	[[nodiscard]] Json json() const {
		Json things = Json::object();
		for ( const auto& [thing, curves] : values_ ) {
			Json values = Json::object();
			for ( const auto& [name, curve] : curves ) {
				bool steady = true;
				for ( const float each : curve )
					steady = steady && each == curve.front();
				if ( steady ) {
					values.set( name, rounded( curve.empty() ? 0. : curve.front(), 1.e4 ) );
					continue;
				}
				Json samples = Json::array();
				for ( uint32_t i = 0; i < frames_; ++i )
					samples.push( rounded( i < curve.size() ? curve[i] : curve.back(), 1.e4 ) );
				values.set( name, std::move( samples ) );
			}
			things.set( thing, Json::object().set( "values", std::move( values ) ) );
		}
		for ( const auto& [thing, shapes] : shapes_ ) {
			Json list = Json::array();
			for ( const Shape& shape : shapes ) {
				Json points = Json::array();
				for ( const V3 at : shape.points )
					points.push( point( at ) );
				list.push( Json::object()
							   .set( "form", shape.form )
							   .set( "tone", shape.tone )
							   .set( "points", std::move( points ) ) );
			}
			Json entry = things.has( thing ) ? things.at( thing ) : Json::object();
			entry.set( "shapes", std::move( list ) );
			things.set( thing, std::move( entry ) );
		}
		for ( const auto& [thing, texts] : texts_ ) {
			Json said = Json::object();
			for ( const auto& [name, value] : texts )
				said.set( name, value );
			Json entry = things.has( thing ) ? things.at( thing ) : Json::object();
			entry.set( "texts", std::move( said ) );
			things.set( thing, std::move( entry ) );
		}
		Json events = Json::array();
		for ( const Event& event : events_ ) {
			Json each = Json::object().set( "frame", event.frame ).set( "kind", event.kind ).set( "thing", event.thing );
			if ( !event.text.empty() )
				each.set( "text", event.text );
			if ( !event.from.empty() )
				each.set( "from", event.from );
			events.push( std::move( each ) );
		}
		Json out = Json::object().set( "things", std::move( things ) ).set( "events", std::move( events ) );
		if ( !sayings_.empty() ) {
			Json said = Json::object();
			for ( const auto& [kind, saying] : sayings_ ) {
				Json each = Json::object().set( "reads", saying.reads ).set( "sort", saying.sort );
				if ( !saying.ends.empty() )
					each.set( "ends", saying.ends );
				said.set( kind, std::move( each ) );
			}
			out.set( "sayings", std::move( said ) );
		}
		return out;
	}

private:
	struct Event {
		uint32_t frame;
		std::string kind, thing, text, from;
	};
	struct Saying {
		std::string reads, sort, ends;
	};
	uint32_t frames_ = 0, frame_ = 0;
	std::string speaker_;
	std::map<std::string, Saying> sayings_;
	std::map<std::string, std::map<std::string, std::vector<float>>> values_;
	std::map<std::string, std::vector<Shape>> shapes_;
	std::map<std::string, std::map<std::string, std::string>> texts_;
	std::vector<Event> events_;
};

// What several systems say in the same words. Each system that raises one of these declares it through the
// same function, so the words cannot drift apart between them.
inline void saysOfZones( Recorder& record ) {
	record.says( "enter", "entered", "where" );
	record.says( "leave", "left", "where", "enter" );
}
inline void saysOfMarkers( Recorder& record ) {
	record.says( "marker", "passed", "when" );
}
inline void saysOfRules( Recorder& record ) {
	record.says( "rule", "fired", "decide" );
}
inline void saysOfCues( Recorder& record ) {
	record.says( "cue", "went", "command" );
}

// --- One frame, shared by the systems ----------------------------------------------------------------

// The engine's shared machinery that a performance owns, such as its field bus. See World.hpp.
class World;

struct Frame {
	uint32_t index = 0;
	double seconds = 0.;
	float dt = 0.f;
	// Where the stage's camera and the thing it attends to are. Each is the place the system that moves it
	// worked out this frame, or last frame for a system that ran before it.
	V3 cameraCm{ 0., 0., 150. }, cameraForward{ 1., 0., 0. }, subjectCm{ 350., 0., 150. };
	std::string camera, subject;
	// How far along its track the camera is.
	double trackArcCm = 0., trackU = 0.;
	// Live primary camera optical state (0 when no camera has stepped yet).
	double cameraFocalLengthMm = 0., cameraApertureFStop = 0., cameraFocusDistanceM = 0.;
	// Live frontier weather telemetry published by world.weather_front for optical/decay coupling.
	double weatherRainRateMmHr = 0., weatherFogExtinctionPerM = 0., weatherWindSpeedMps = 0.;
	bool hasWeather = false;
	// What the rehearsal feeds in this frame, by the engine's own name for each input.
	std::map<std::string, double, std::less<>> signals;
	// What happened this frame, for any system that listens: the engine's name for the kind of event, and
	// the id of the item it is about or a name a person gave.
	struct Event {
		std::string kind, name;
		double amount = 1.;
		// The system that raised it, which does not need telling.
		std::string from;
	};
	// Everything that has happened in the performance so far, in order. Each system keeps its own place in
	// the list, so each hears every event once: in the frame it was raised if the system runs later in the
	// frame, and in the next frame if not.
	std::vector<Event> heard;
	// What the show has made each of its values this frame, for a system the show drives.
	std::map<std::string, double, std::less<>> shown;
	// Where each thing that has a place is now, for a system that follows one.
	std::map<std::string, V3, std::less<>> places;
	// The engine's shared machinery for this performance. What one system knows of the air, the wet, the heat
	// or the ground at a place is asked of its field bus, and is not one more field here.
	World* world = nullptr;
};

// What a system is given to build itself.
struct Setting {
	const Document& document;
	::engine::core::ConfigRegistry& configs;
	Faults& faults;
	// The same machinery, for a system that feeds it from the start of the shot.
	World* world = nullptr;
};

// One of the engine's systems, built anew for every performance.
class System {
public:
	System() = default;
	System( const System& ) = delete;
	System& operator=( const System& ) = delete;
	virtual ~System() = default;

	// Takes its items from the document. What the engine refuses is a fault and is left out.
	virtual void build( Setting& setting, Recorder& record ) = 0;
	// Moves on by one frame, reads what the others left in the frame, and leaves its own.
	virtual void step( Frame& frame, Recorder& record ) = 0;
	// Optional end-of-shot pass after all frames have run, for temporal audits and summary faults.
	virtual void finish( Faults&, Recorder& ) {}
};

// Where the engine's settings are read from. Perform.hpp keeps the registry that reads them.
[[nodiscard]] inline std::filesystem::path configRoot( const std::filesystem::path& repository ) {
	return repository / "OrraMetal";
}

// Every number and place of a struct, each as a value of its own under the field's name.
template <class T> void recordAll( Recorder& record, const std::string& thing, const T& value ) {
	const auto type = describe::typeOf<T>();
	const auto* bytes = reinterpret_cast<const std::byte*>( &value );
	for ( const describe::Field& field : type->fields ) {
		if ( field.hidden )
			continue;
		const std::byte* at = bytes + field.offset;
		switch ( field.kind ) {
			case describe::Kind::Real:
				record.value( thing, field.name, describe::detail::realAt( at, field.size ) );
				break;
			case describe::Kind::Flag:
				record.value( thing, field.name, *reinterpret_cast<const uint8_t*>( at ) ? 1. : 0. );
				break;
			case describe::Kind::Vector: {
				static constexpr const char* parts[] = { ".x", ".y", ".z", ".w" };
				for ( uint32_t i = 0; i < field.count && i < 4; ++i )
					record.value( thing, field.name + parts[i], describe::detail::realAt( at + i * 4, 4 ) );
				break;
			}
			default:
				break;
		}
	}
}

template <class Config>
[[nodiscard]] Config configured( Setting& setting, std::string_view what ) {
	auto loaded = Config::loadDefaultConfig( setting.configs );
	if ( loaded )
		return *loaded.value();
	// The engine's own defaults stand in, and the person is told their settings were not read.
	setting.faults.push_back( { "", std::string( what ), "settings not read: " + loaded.error().format() } );
	return Config{};
}

} // namespace orra::stage
