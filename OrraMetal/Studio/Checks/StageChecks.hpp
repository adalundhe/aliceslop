#pragma once

// The stage host, worked as Studio works it. Port of stage-check.py, its final version: see
// Saved/OrraMetal/Studio/research/python-originals. The host is started on a socket of its own and asked what a
// stage can hold and what the shipped stages and stages made here do, in the original's order and with its numbers:
// the kinds and their rules, the Archway, faults, the Courtyard's people, lights and camera, a formation and a
// changing of the guard, objects, terrain, a figure the engine solves, fields and their layers, the Brazier, shapes,
// looks, studio lights, the modern kinds, StormyCinema, the STL and WCAG audits. Then it is told to quit, and a
// second host, given a folder of settings of its own, sees an override added, changed, broken, put right and taken
// away.
//
// Each case is one ok line of the original and notes the same sentence with what it measured, when everything the
// line stood for held. Answers are read as the original read them: a key or a frame that is not there fails the
// case, as it raised there, and two answers are the same when Python calls them equal (members in any order, 1 and
// 1.0 alike).

#include "Checks/Check.hpp"

#include <sys/proc.h>
#include <sys/sysctl.h>
#include <sys/types.h>

#include <algorithm>
#include <array>
#include <cerrno>
#include <charconv>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <iterator>
#include <limits>
#include <map>
#include <numbers>
#include <optional>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>
#include <thread>
#include <type_traits>
#include <utility>
#include <vector>

namespace orra::studio::checks {

namespace stagecheck {

// ---- Saying what was found, with the original's numbers

[[noreturn]] inline void lacking( const std::string& what ) {
	throw std::runtime_error( what );
}

// A value's JSON, cut short for a line.
[[nodiscard]] inline std::string brief( const Json& value, size_t limit = 240 ) {
	std::string out = value.text();
	if ( out.size() > limit )
		out = out.substr( 0, limit ) + "...";
	return out;
}

// A number as Python prints one: a whole float keeps its ".0".
[[nodiscard]] inline std::string shown( double value ) {
	if ( std::isnan( value ) )
		return "nan";
	if ( std::isinf( value ) )
		return value < 0 ? "-inf" : "inf";
	char buffer[40];
	const auto [end, code] = std::to_chars( buffer, buffer + sizeof buffer, value );
	(void)code;
	std::string out( buffer, end );
	if ( out.find_first_of( ".e" ) == std::string::npos )
		out += ".0";
	return out;
}

// A value as Python's str() gives it.
[[nodiscard]] inline std::string shown( const Json& value ) {
	switch ( value.kind() ) {
		case Json::Kind::Null:
			return "None";
		case Json::Kind::Bool:
			return value.boolean() ? "True" : "False";
		case Json::Kind::Int:
			return std::to_string( value.integer() );
		case Json::Kind::Number:
			return shown( value.number() );
		case Json::Kind::String:
			return std::string( value.string() );
		default:
			return brief( value );
	}
}

// A number to so many places, as an f-string's :.2f gives it.
[[nodiscard]] inline std::string fixed( double value, int places ) {
	char buffer[64];
	std::snprintf( buffer, sizeof buffer, "%.*f", places, value );
	return buffer;
}

inline void put( std::string& out, std::string_view words ) {
	out += words;
}
template <class Number>
	requires( std::is_arithmetic_v<Number> && !std::is_same_v<Number, bool> && !std::is_same_v<Number, char> )
inline void put( std::string& out, Number value ) {
	if constexpr ( std::is_floating_point_v<Number> )
		out += shown( static_cast<double>( value ) );
	else
		out += std::to_string( value );
}
template <class Value>
	requires std::is_same_v<Value, Json>
inline void put( std::string& out, const Value& value ) {
	out += shown( value );
}

// Words, numbers and values run together into a line.
template <class... Parts> [[nodiscard]] std::string say( const Parts&... parts ) {
	std::string out;
	( put( out, parts ), ... );
	return out;
}

// ---- Reading an answer as the original reads it

// told["a"]["b"]: the value there, or the case fails saying which key was not.
[[nodiscard]] inline const Json& dig( const Json& from, std::initializer_list<std::string_view> path ) {
	const Json* at = &from;
	std::string walked;
	for ( const std::string_view key : path ) {
		if ( !walked.empty() )
			walked += " > ";
		walked += key;
		const Json* next = at->find( key );
		if ( !next )
			lacking( "no " + walked );
		at = next;
	}
	return *at;
}

[[nodiscard]] inline const Json& listOf( const Json& value ) {
	if ( !value.isArray() )
		lacking( "not a list: " + brief( value ) );
	return value;
}

// list[at], counting from the end when at is below nought, as Python does.
[[nodiscard]] inline const Json& item( const std::vector<Json>& list, int64_t at ) {
	const int64_t size = static_cast<int64_t>( list.size() );
	const int64_t real = at < 0 ? at + size : at;
	if ( real < 0 || real >= size )
		lacking( say( "no item ", at, " in a list of ", size ) );
	return list[static_cast<size_t>( real )];
}
[[nodiscard]] inline const Json& item( const Json& list, int64_t at ) {
	return item( listOf( list ).items(), at );
}

// A number, or the case fails, as Python's comparison raised for what is none.
[[nodiscard]] inline double num( const Json& value ) {
	if ( value.isNumber() )
		return value.number();
	if ( value.isBool() )
		return value.boolean() ? 1. : 0.;
	lacking( "not a number: " + brief( value ) );
}

[[nodiscard]] inline std::string text( const Json& value ) {
	if ( !value.isString() )
		lacking( "not text: " + brief( value ) );
	return std::string( value.string() );
}

// value == "words", which is never so for what is not text.
[[nodiscard]] inline bool is( const Json& value, std::string_view words ) {
	return value.isString() && value.string() == words;
}
[[nodiscard]] inline bool isTrue( const Json& value ) {
	return value.isBool() && value.boolean();
}
[[nodiscard]] inline bool isFalse( const Json& value ) {
	return value.isBool() && !value.boolean();
}

// Python's truth: nothing, nought, false and an empty text, list or object are false.
[[nodiscard]] inline bool truthy( const Json& value ) {
	switch ( value.kind() ) {
		case Json::Kind::Null:
			return false;
		case Json::Kind::Bool:
			return value.boolean();
		case Json::Kind::Int:
			return value.integer() != 0;
		case Json::Kind::Number:
			return value.number() != 0.;
		case Json::Kind::String:
			return !value.string().empty();
		default:
			return value.size() != 0;
	}
}

// "words" in value: within a text, among a list, a key of an object.
[[nodiscard]] inline bool holds( const Json& value, std::string_view words ) {
	if ( value.isString() )
		return value.string().find( words ) != std::string_view::npos;
	if ( value.isArray() ) {
		for ( const Json& each : value.items() )
			if ( is( each, words ) )
				return true;
		return false;
	}
	if ( value.isObject() )
		return value.has( words );
	lacking( say( "nothing to look for ", words, " in: ", brief( value ) ) );
}

// a == b as Python has it for what JSON reads into: members in any order, and 1, 1.0 and True alike.
[[nodiscard]] inline bool same( const Json& a, const Json& b ) {
	const auto whole = []( const Json& value, int64_t& out ) {
		if ( value.isBool() ) {
			out = value.boolean() ? 1 : 0;
			return true;
		}
		if ( value.isInt() ) {
			out = value.integer();
			return true;
		}
		return false;
	};
	const bool numberA = a.isNumber() || a.isBool(), numberB = b.isNumber() || b.isBool();
	if ( numberA || numberB ) {
		if ( !numberA || !numberB )
			return false;
		int64_t i = 0, j = 0;
		const bool wholeA = whole( a, i ), wholeB = whole( b, j );
		if ( wholeA && wholeB )
			return i == j;
		if ( !wholeA && !wholeB )
			return a.number() == b.number();
		const double real = wholeA ? b.number() : a.number();
		const int64_t counted = wholeA ? i : j;
		return std::isfinite( real ) && std::fabs( real ) < 9.2e18 && std::floor( real ) == real &&
			   static_cast<int64_t>( real ) == counted;
	}
	if ( a.kind() != b.kind() )
		return false;
	switch ( a.kind() ) {
		case Json::Kind::String:
			return a.string() == b.string();
		case Json::Kind::Array: {
			if ( a.size() != b.size() )
				return false;
			for ( size_t i = 0; i < a.size(); ++i )
				if ( !same( a.items()[i], b.items()[i] ) )
					return false;
			return true;
		}
		case Json::Kind::Object: {
			const Json::Object& left = a.members();
			const Json::Object& right = b.members();
			if ( left.size() != right.size() )
				return false;
			for ( size_t i = 0; i < left.size(); ++i ) {
				const Json* other = right[i].first == left[i].first ? &right[i].second : b.find( left[i].first );
				if ( !other || !same( left[i].second, *other ) )
					return false;
			}
			return true;
		}
		default:
			return true;
	}
}

// JSON written in the check, as the original wrote its dicts and lists.
[[nodiscard]] inline Json lit( std::string_view written ) {
	auto parsed = Json::parse( written, 1024 );
	if ( !parsed )
		lacking( say( "the check's own JSON does not read (", parsed.error().message, "): ", written ) );
	return std::move( parsed ).value();
}

// A value used as a key, as the original keys by it: text as itself, anything else apart from all text.
[[nodiscard]] inline std::string keyOf( const Json& value ) {
	return value.isString() ? std::string( value.string() ) : "\x01" + value.text();
}

// The names of an object, for a line.
[[nodiscard]] inline std::string names( const Json& value ) {
	std::string out;
	for ( const auto& [name, member] : value.members() )
		out += ( out.empty() ? "" : ", " ) + name;
	return out.size() > 240 ? out.substr( 0, 240 ) + "..." : out;
}

// JSON on one line, as a request is framed. A line break in JSON is only ever room between its parts.
[[nodiscard]] inline std::string oneLine( std::string_view written ) {
	std::string out( written );
	for ( char& each : out )
		if ( each == '\n' || each == '\r' || each == '\t' )
			each = ' ';
	return out;
}

[[nodiscard]] inline std::string readText( const std::filesystem::path& file ) {
	std::ifstream in( file, std::ios::binary );
	if ( !in )
		lacking( "cannot read " + file.string() );
	std::ostringstream out;
	out << in.rdbuf();
	return out.str();
}

// document["items"] + [...]: a shipped stage's items and then those written here, as the original added them.
[[nodiscard]] inline Json joined( const Json& document, std::string_view more ) {
	Json items = Json::array();
	for ( const Json& each : listOf( dig( document, { "items" } ) ).items() )
		items.push( each );
	const Json added = lit( oneLine( more ) );
	for ( const Json& each : listOf( added ).items() )
		items.push( each );
	return items;
}

// ---- What a list of values comes to

using Series = std::vector<Json>;

// max(list) and min(list): the list must be there and hold numbers.
[[nodiscard]] inline double most( const Series& list ) {
	if ( list.empty() )
		lacking( "an empty list has no largest" );
	double out = num( list.front() );
	for ( const Json& each : list )
		out = std::max( out, num( each ) );
	return out;
}
[[nodiscard]] inline double least( const Series& list ) {
	if ( list.empty() )
		lacking( "an empty list has no smallest" );
	double out = num( list.front() );
	for ( const Json& each : list )
		out = std::min( out, num( each ) );
	return out;
}
[[nodiscard]] inline double most( const Json& list ) {
	return most( listOf( list ).items() );
}
[[nodiscard]] inline double least( const Json& list ) {
	return least( listOf( list ).items() );
}

// set(list) == {value}
[[nodiscard]] inline bool only( const Series& list, const Json& value ) {
	if ( list.empty() )
		return false;
	for ( const Json& each : list )
		if ( !same( each, value ) )
			return false;
	return true;
}

// [frame for frame, on in enumerate(list) if on]
[[nodiscard]] inline std::vector<int64_t> on( const Series& list ) {
	std::vector<int64_t> out;
	for ( size_t frame = 0; frame < list.size(); ++frame )
		if ( truthy( list[frame] ) )
			out.push_back( static_cast<int64_t>( frame ) );
	return out;
}

// list(range(from, to))
[[nodiscard]] inline std::vector<int64_t> range( int64_t from, int64_t to ) {
	std::vector<int64_t> out;
	for ( int64_t each = from; each < to; ++each )
		out.push_back( each );
	return out;
}

[[nodiscard]] inline std::string listed( const std::vector<int64_t>& list ) {
	std::string out = "[";
	for ( size_t i = 0; i < list.size() && i < 40; ++i )
		out += ( i ? ", " : "" ) + std::to_string( list[i] );
	return out + ( list.size() > 40 ? ", ...]" : "]" );
}

// len(set(list))
[[nodiscard]] inline size_t distinct( const Series& list ) {
	std::set<double> numbers;
	std::set<std::string> words;
	bool none = false;
	for ( const Json& each : list ) {
		if ( each.isNumber() || each.isBool() )
			numbers.insert( num( each ) );
		else if ( each.isString() )
			words.insert( std::string( each.string() ) );
		else if ( each.isNull() )
			none = true;
		else
			lacking( "a list or an object is not told apart from another: " + brief( each ) );
	}
	return numbers.size() + words.size() + ( none ? 1u : 0u );
}

// ---- What the host answered

// One performance, read as the original reads one: when each thing happened, and each value at a moment.
struct Shot {
	Json told;
	double rate = 0.;
	int64_t frames = 0;
	// (kind, thing): the frame of the last such event, as the original's dict keeps it.
	std::map<std::pair<std::string, std::string>, Json> happened;

	explicit Shot( Json answer ) : told( std::move( answer ) ) {
		rate = num( dig( told, { "rate" } ) );
		frames = static_cast<int64_t>( num( dig( told, { "frames" } ) ) );
		for ( const Json& event : listOf( dig( told, { "events" } ) ).items() ) {
			const Json& frame = dig( event, { "frame" } );
			(void)num( frame );
			happened[{ keyOf( dig( event, { "kind" } ) ), keyOf( dig( event, { "thing" } ) ) }] = frame;
		}
	}

	[[nodiscard]] const Json& faults() const { return dig( told, { "faults" } ); }
	[[nodiscard]] const Json& events() const { return listOf( dig( told, { "events" } ) ); }
	[[nodiscard]] bool has( std::string_view kind, std::string_view thing ) const {
		return happened.count( { std::string( kind ), std::string( thing ) } ) != 0;
	}
	[[nodiscard]] const Json& frameOf( std::string_view kind, std::string_view thing ) const {
		const auto found = happened.find( { std::string( kind ), std::string( thing ) } );
		if ( found == happened.end() )
			lacking( say( "no ", kind, " of ", thing, " among the events" ) );
		return found->second;
	}
	[[nodiscard]] double frame( std::string_view kind, std::string_view thing ) const { return num( frameOf( kind, thing ) ); }
	[[nodiscard]] double when( std::string_view kind, std::string_view thing ) const { return frame( kind, thing ) / rate; }
	[[nodiscard]] const Json& value( std::string_view thing, std::string_view name ) const {
		return dig( told, { "things", thing, "values", name } );
	}
	// value[round(seconds * rate)], or the one value it holds through the shot.
	[[nodiscard]] double at( std::string_view thing, std::string_view name, double seconds ) const {
		const Json& found = value( thing, name );
		if ( !found.isArray() )
			return num( found );
		return num( item( found, static_cast<int64_t>( std::nearbyint( seconds * rate ) ) ) );
	}
	// The same, never past the last frame.
	[[nodiscard]] double of( std::string_view thing, std::string_view name, double seconds ) const {
		const Json& found = value( thing, name );
		if ( !found.isArray() )
			return num( found );
		return num( item( found, std::min( static_cast<int64_t>( std::nearbyint( seconds * rate ) ), frames - 1 ) ) );
	}
	// One value per frame: the list, or the one value as many times as there are frames.
	[[nodiscard]] Series through( std::string_view thing, std::string_view name ) const {
		const Json& found = value( thing, name );
		if ( found.isArray() )
			return found.items();
		return Series( static_cast<size_t>( std::max<int64_t>( frames, 0 ) ), found );
	}
	// One of them at a moment, never past the last of them.
	[[nodiscard]] double seriesAt( std::string_view thing, std::string_view name, double seconds ) const {
		const Series series = through( thing, name );
		return num( item( series, std::min( static_cast<int64_t>( std::nearbyint( seconds * rate ) ),
											 static_cast<int64_t>( series.size() ) - 1 ) ) );
	}
};

// What a stage can hold, with each kind by its name: of two with one name the later, as the original's dict keeps it.
struct Kinds {
	Json told;
	std::map<std::string, size_t, std::less<>> by;

	explicit Kinds( Json answer ) : told( std::move( answer ) ) {
		const Json& kinds = listOf( dig( told, { "kinds" } ) );
		for ( size_t index = 0; index < kinds.size(); ++index )
			by[keyOf( dig( kinds.items()[index], { "kind" } ) )] = index;
	}

	[[nodiscard]] bool has( std::string_view name ) const { return by.find( name ) != by.end(); }
	[[nodiscard]] const Json& kind( std::string_view name ) const {
		const auto found = by.find( name );
		if ( found == by.end() )
			lacking( say( "no kind ", name ) );
		return dig( told, { "kinds" } ).items()[found->second];
	}
	[[nodiscard]] const Json& rules( std::string_view name ) const { return dig( kind( name ), { "rules" } ); }
};

// Every field of a kind's rules by its dotted name, as the original's fields() walks them: into objects, and into
// lists of objects with "[]." between.
using Fields = std::map<std::string, const Json*, std::less<>>;

inline void walk( const Json& rules, const std::string& lead, Fields& out ) {
	if ( !rules.isObject() )
		lacking( say( "the rules at ", lead.empty() ? std::string( "the top" ) : lead, " are no object" ) );
	const Json* properties = rules.find( "properties" );
	if ( !properties )
		return;
	if ( !properties->isObject() )
		lacking( say( "the properties at ", lead, " are no object" ) );
	for ( const auto& [name, rule] : properties->members() ) {
		const std::string path = lead + name;
		out[path] = &rule;
		if ( !rule.isObject() )
			lacking( say( path, " is no object" ) );
		if ( is( rule.at( "type" ), "object" ) )
			walk( rule, path + ".", out );
		if ( is( rule.at( "type" ), "array" ) ) {
			const Json& items = dig( rule, { "items" } );
			if ( !items.isObject() )
				lacking( say( "the items of ", path, " are no object" ) );
			if ( is( items.at( "type" ), "object" ) )
				walk( items, path + "[].", out );
		}
	}
}

[[nodiscard]] inline Fields fieldsOf( const Json& rules ) {
	Fields out;
	walk( rules, "", out );
	return out;
}

[[nodiscard]] inline const Json& fieldOf( const Fields& known, std::string_view name ) {
	const auto found = known.find( name );
	if ( found == known.end() )
		lacking( say( "no field ", name ) );
	return *found->second;
}

// The original's note(kind, name, shape): what a field's rule says of its shape in the world, or nothing.
[[nodiscard]] inline Json noteOf( const Kinds& kinds, std::string_view kind, std::string_view name,
								  std::string_view shape ) {
	const Fields known = fieldsOf( kinds.rules( kind ) );
	return fieldOf( known, name ).at( "x-" + std::string( shape ) );
}

// What an answer's faults say, by item and path, as the original's {(item, path): message}.
class Said {
public:
	explicit Said( const Json& answer, bool withMessages = true ) {
		for ( const Json& fault : listOf( dig( answer, { "faults" } ) ).items() ) {
			std::pair<std::string, std::string> key{ keyOf( dig( fault, { "item" } ) ), keyOf( dig( fault, { "path" } ) ) };
			said_[std::move( key )] = withMessages ? dig( fault, { "message" } ) : Json();
		}
	}

	[[nodiscard]] bool has( std::string_view item, std::string_view path ) const {
		return said_.count( { std::string( item ), std::string( path ) } ) != 0;
	}
	// "words" in faults[(item, path)]; where the pair was not said, the original's lookup raised.
	[[nodiscard]] bool says( std::string_view item, std::string_view path, std::string_view words ) const {
		const auto found = said_.find( { std::string( item ), std::string( path ) } );
		return found != said_.end() && holds( found->second, words );
	}
	// faults[(item, path)] == "words"
	[[nodiscard]] bool reads( std::string_view item, std::string_view path, std::string_view words ) const {
		const auto found = said_.find( { std::string( item ), std::string( path ) } );
		return found != said_.end() && is( found->second, words );
	}
	[[nodiscard]] size_t size() const { return said_.size(); }
	[[nodiscard]] std::string all() const {
		std::string out;
		for ( const auto& [key, message] : said_ )
			out += say( out.empty() ? "" : "; ", key.first, " ", key.second, ": ", message );
		return out.size() > 600 ? out.substr( 0, 600 ) + "..." : out;
	}

private:
	std::map<std::pair<std::string, std::string>, Json> said_;
};

// What a call answered, or the case fails with why, as the original's call() asserted no error came back.
[[nodiscard]] inline Json answer( const JsonRpcResponse& response, std::string_view method ) {
	if ( !response.ok() )
		lacking( std::string( method ) + ": " + whyNot( response ) );
	auto parsed = Json::parse( response.rawJson, 1024 );
	if ( !parsed )
		lacking( std::string( method ) + ": the answer does not read: " + parsed.error().message );
	const Json* result = parsed.value().find( "result" );
	if ( !result )
		lacking( std::string( method ) + ": the answer has no result" );
	return *result;
}

// Something worked out once and kept for the cases after: what was made, or why it could not be.
template <class Kept> class Once {
public:
	template <class Make> [[nodiscard]] const Kept& get( Make&& make ) {
		if ( !tried_ ) {
			tried_ = true;
			try {
				kept_.emplace( make() );
			} catch ( const std::exception& thrown ) {
				why_ = thrown.what();
			}
		}
		if ( !kept_ )
			lacking( why_ );
		return *kept_;
	}

private:
	bool tried_ = false;
	std::optional<Kept> kept_;
	std::string why_;
};

// A shipped stage: its file on one line, as it is sent, and as it reads, to make others from.
struct Document {
	std::string line;
	Json json;
};

// The host the original starts first, and what it answered that more than one section reads.
class Stage {
public:
	explicit Stage( const Where& where ) : where_( where ) {}

	[[nodiscard]] bool start( std::string& why ) {
		if ( !helper_.start( where_, {}, &why ) ) {
			why_ = "the host did not start: " + why;
			why = why_;
			return false;
		}
		started_ = true;
		try {
			const Json hello = answer( helper_.hello( "stage-check" ), "rpc.hello" );
			if ( const Json& pid = hello.at( "about" ).at( "pid" ); pid.isInt() )
				pid_ = pid.integer();
		} catch ( const std::exception& thrown ) {
			why = thrown.what();
			return false;
		}
		return true;
	}

	[[nodiscard]] Json ask( std::string_view method, const std::string& params = "{}" ) {
		if ( !started_ )
			lacking( why_ );
		return answer( helper_.call( method, params ), method );
	}
	[[nodiscard]] Json perform( const std::string& params ) { return ask( "stage.perform", params ); }

	[[nodiscard]] const Kinds& kinds() {
		return kinds_.get( [&] { return Kinds( ask( "stage.kinds" ) ); } );
	}

	[[nodiscard]] const Document& document( const std::string& name ) {
		return documents_[name].get( [&] {
			const std::filesystem::path file =
				where_.root / "OrraMetal" / "Studio" / "Stage" / "Stages" / ( name + ".stage.json" );
			const std::string written = readText( file );
			auto parsed = Json::parse( written, 1024 );
			if ( !parsed )
				lacking( say( file.string(), " does not read: ", parsed.error().message ) );
			return Document{ oneLine( written ), std::move( parsed ).value() };
		} );
	}

	// The Courtyard as it is shipped.
	[[nodiscard]] const Shot& court() {
		return court_.get( [&] { return Shot( perform( "{\"document\":" + document( "Courtyard" ).line + "}" ) ); } );
	}

	// The Courtyard with what works its camera: a lane on the lens, a marker that racks focus, a zone that rolls
	// it and a rule that jolts it on the arrival.
	[[nodiscard]] const Shot& worked() {
		return worked_.get( [&] {
			const Json whole = Json::object().set( "seconds", 12 ).set( "rate", 30 ).set( "items", joined( document( "Courtyard" ).json, R"json([
				{"id": "push", "kind": "camera.lane", "name": "", "values": {"param": "FocalLengthMm", "driverDomain": "ElapsedTimeSec", "keys": [{"domain": 0, "value": 28}, {"domain": 10, "value": 70}]}},
				{"id": "halfway", "kind": "camera.marker", "name": "", "values": {"domain": "NormalizedTrackU", "triggerValue": 0.5}},
				{"id": "rack", "kind": "camera.rule", "name": "", "values": {"triggerKind": "OnTrackMarker", "sourceId": "halfway", "actionKind": "RackFocusPull", "targetValue": 9, "durationSec": 1}},
				{"id": "gate", "kind": "camera.zone", "name": "", "values": {"shape": "Sphere", "centerCm": [300, -560, 170], "radiusCm": 150, "featherMarginCm": 100, "overrides": [{"param": "DutchRollDeg", "targetValue": 8, "enabled": true}]}},
				{"id": "jolt", "kind": "camera.rule", "name": "", "values": {"triggerKind": "OnNamedEvent", "sourceId": "post", "actionKind": "AdsrParamPulse", "targetParam": "HandheldTraumaAmplitude", "targetValue": 1.2, "attackSec": 0.05, "decaySec": 0.2, "sustainLevel": 0.4, "releaseSec": 0.6, "durationSec": 0.4}}
			])json" ) );
			return Shot( perform( Json::object().set( "document", whole ).text() ) );
		} );
	}

	[[nodiscard]] int64_t pid() const { return pid_; }

private:
	const Where& where_;
	Helper helper_;
	bool started_ = false;
	std::string why_ = "the host was not started";
	int64_t pid_ = 0;
	Once<Kinds> kinds_;
	std::map<std::string, Once<Document>> documents_;
	Once<Shot> court_;
	Once<Shot> worked_;
};

// Whether a process has ended: gone, or dead and waiting for its parent to see it.
[[nodiscard]] inline bool ended( int64_t pid ) {
	int asked[4] = { CTL_KERN, KERN_PROC, KERN_PROC_PID, static_cast<int>( pid ) };
	struct kinfo_proc found {};
	size_t size = sizeof found;
	if ( ::sysctl( asked, 4, &found, &size, nullptr, 0 ) != 0 )
		return false;
	return size == 0 || found.kp_proc.p_stat == SZOMB;
}

// A folder of its own under the system's temporary folder, as tempfile.mkdtemp makes one.
[[nodiscard]] inline std::filesystem::path temporaryFolder( std::string_view prefix ) {
	std::string pattern = ( std::filesystem::temp_directory_path() / ( std::string( prefix ) + "XXXXXX" ) ).string();
	if ( !::mkdtemp( pattern.data() ) )
		lacking( say( "no temporary folder: ", std::strerror( errno ) ) );
	return pattern;
}

// Takes a folder away when the case is done with it.
struct Removed {
	std::filesystem::path folder;
	~Removed() {
		std::error_code ignored;
		(void)std::filesystem::remove_all( folder, ignored );
	}
};

inline void noFaults( InlineCheckContext& context, const Json& answer, std::string_view what ) {
	const Json& faults = dig( answer, { "faults" } );
	context.expect( !truthy( faults ), say( what, " has faults: ", brief( faults, 600 ) ) );
}

// The original's ok line, noted when everything above it held, as it printed it only then.
inline void ok( InlineCheckContext& context, std::string_view sentence ) {
	if ( context.failures.empty() )
		context.note( sentence );
}
template <class Sentence>
	requires std::is_invocable_r_v<std::string, Sentence>
inline void ok( InlineCheckContext& context, Sentence&& sentence ) {
	if ( context.failures.empty() )
		context.note( sentence() );
}

[[nodiscard]] inline TestSuiteReport suite( const Where& where ) {
	TestSuiteReport report{};
	report.suiteName = "StudioStage";
	Stage stage( where );
	const auto add = [&]( std::string name, auto&& check ) {
		report.addResult( runCase( std::move( name ), report.suiteName, check ) );
	};

	// The original starts the host on a socket of its own and greets it.
	add( "starts and answers", [&]( InlineCheckContext& context ) {
		std::string why;
		if ( !stage.start( why ) )
			context.fail( why );
	} );

	// What a stage can hold: each kind one of the engine's structs, with notes on what is a place, a choice, a curve
	// and which choices a field matters for; the values to drive; nothing a note names that the engine has not.
	add( "kinds", [&]( InlineCheckContext& context ) {
		const Kinds& kinds = stage.kinds();
		const Json& faults = dig( kinds.told, { "faults" } );
		context.expect( !truthy( faults ), "the settings were refused: " + brief( faults ) );
		std::string noted;
		for ( const Json& kind : listOf( dig( kinds.told, { "kinds" } ) ).items() )
			if ( truthy( kind.at( "fault" ) ) )
				noted += say( noted.empty() ? "" : "; ", kind.at( "fault" ) );
		context.expect( noted.empty(), "a note names a field the engine no longer has: " + noted );
		for ( const char* needed : { "show.zone", "show.rule", "show.lane", "show.route", "show.goal", "show.cue",
									 "camera.rail", "camera.camera", "try.signal", "try.event" } )
			context.expect( kinds.has( needed ), say( "no kind ", needed ) );
		const Json& zone = dig( kinds.rules( "show.zone" ), { "properties" } );
		context.expect( !zone.has( "volumeId" ) && !zone.has( "pad0" ) && !zone.has( "corridorPointCount" ) &&
							!zone.has( "targetCount" ),
						"show.zone offers what the engine keeps to itself: " + names( zone ) );
		context.expect( is( item( dig( zone, { "shape", "enum" } ), 0 ), "Sphere" ) &&
							is( dig( zone, { "enabled", "type" } ), "boolean" ) &&
							isTrue( dig( zone, { "centerCm", "x-point" } ) ),
						"show.zone's first shape is not Sphere, enabled no boolean or centerCm no point" );
		context.expect( same( dig( zone, { "radiusCm", "x-when" } ),
							  lit( R"json({"shape": ["Sphere", "Capsule", "SplineCorridor"]})json" ) ),
						"show.zone's radiusCm is for " + brief( dig( zone, { "radiusCm", "x-when" } ) ) );
		context.expect( is( dig( kinds.rules( "show.rule" ), { "properties", "sourceId", "type" } ), "string" ),
						"show.rule's sourceId is no string" );
		context.expect( is( dig( kinds.rules( "show.lane" ), { "properties", "keys", "x-curve", "x" } ), "domain" ),
						"show.lane's keys are no curve over domain" );
		context.expect( isTrue( dig( kinds.rules( "camera.rail" ),
									 { "properties", "knots", "items", "properties", "positionCm", "x-point" } ) ),
						"camera.rail's knots' positionCm is no point" );
		const Json& groups = listOf( dig( kinds.told, { "params", "show", "groups" } ) );
		std::set<std::string> distinctNames;
		size_t params = 0;
		for ( const Json& group : groups.items() )
			for ( const Json& param : listOf( dig( group, { "params" } ) ).items() ) {
				distinctNames.insert( keyOf( dig( param, { "name" } ) ) );
				++params;
			}
		context.expect( params > 50 && distinctNames.size() == params,
						say( params, " values to drive, ", distinctNames.size(), " of them different; wanted more than 50, all different" ) );
		ok( context, [&] {
			return say( kinds.by.size(), " kinds, ", params, " values to drive in ", groups.size(), " groups, ",
						dig( kinds.told, { "inputs" } ).size(), " inputs" );
		} );
	} );

	// The example stage: the camera rides its rail into the zone and out again and the light is warm only inside it,
	// a marker fires the rule that shakes the camera, a cue and a lane drive the show, a rehearsed event and blast
	// are heard, and the same stage gives the same answer.
	add( "perform", [&]( InlineCheckContext& context ) {
		const std::string params = "{\"document\":" + stage.document( "Archway" ).line + "}";
		const Shot shot( stage.perform( params ) );
		noFaults( context, shot.told, "the Archway" );
		const auto at = [&]( std::string_view name, double seconds ) { return shot.at( "show", name, seconds ); };
		const double entered = shot.when( "enter", "arch" ), left = shot.when( "leave", "arch" );
		context.expect( 1.0 < entered && entered < 2.0 && 2.0 < left && left < 4.0,
						say( "the camera enters the arch at ", entered, " s and leaves at ", left, " s; wanted 1 to 2 s and 2 to 4 s" ) );
		const double cold = at( "LightingCctKelvin", 0 ), warm = at( "LightingCctKelvin", 2.3 ),
					 after = at( "LightingCctKelvin", 5.9 );
		context.expect( cold == 5600 && warm == 2800 && after == 5600,
						say( "the light is ", cold, ", ", warm, " and ", after, " K; wanted 5600, 2800 inside the arch, 5600" ) );
		const double marker = shot.when( "marker", "step" ), shake = shot.when( "rule", "shake" );
		context.expect( std::fabs( marker - 1.5 ) < 0.1 && shake == marker,
						say( "the marker at three metres is at ", marker, " s and the shake at ", shake, " s" ) );
		const double shaken = at( "CameraHandheldTrauma01", marker + 0.3 ), still = at( "CameraHandheldTrauma01", 0 );
		context.expect( shaken > 0.7 && still == 0, say( "the camera shakes ", shaken, " after the marker and ", still, " at the start" ) );
		const double cue = shot.when( "cue", "drop" ), quiet = at( "MusicIntensity01", 1.9 ), loud = at( "MusicIntensity01", 2.6 );
		context.expect( cue == 2.0 && quiet == 0 && loud == 1,
						say( "the cue goes at ", cue, " s and the music is ", quiet, " before and ", loud, " after" ) );
		const double clouds0 = at( "NubisCloudCoverage01", 0 ), clouds3 = at( "NubisCloudCoverage01", 3 ),
					 clouds6 = at( "NubisCloudCoverage01", 6 );
		context.expect( clouds0 == 0.2 && std::fabs( clouds3 - 0.9 ) < 1e-3 && std::fabs( clouds6 - 0.4 ) < 1e-3,
						say( "the lane is ", clouds0, ", ", clouds3, ", ", clouds6, "; wanted the curve drawn, 0.2, 0.9, 0.4" ) );
		const double dim = shot.when( "rule", "dim" ), dimmed = at( "LightingKeyDimmer01", 4.5 ), back = at( "LightingKeyDimmer01", 5.9 );
		context.expect( dim == 4.0 && dimmed < 0.3 && back == 1,
						say( "the rehearsed event reaches the rule at ", dim, " s and the key is ", dimmed, " then ", back ) );
		const double blast = at( "BlastShockwaveFanout01", 5.0 ), peak = most( shot.value( "show", "AudioMasterPeakSplDb" ) );
		context.expect( blast > 0.5 && peak <= 98.0001 && shot.has( "held", "show" ),
						say( "the blast is felt at ", blast, " and the loudest is ", peak, " dB, held by the limiter: ",
							 shot.has( "held", "show" ) ? "yes" : "no" ) );
		const Json& rode = dig( shot.told, { "things", "camera", "values", "positionCm.x" } );
		context.expect( is( dig( shot.told, { "camera" } ), "camera" ) && num( item( rode, 0 ) ) == 0 && num( item( rode, -1 ) ) == 900,
						say( "the camera rides from ", item( rode, 0 ), " to ", item( rode, -1 ), " cm; wanted 0 to 900" ) );
		const Json& edge = listOf( dig( item( dig( shot.told, { "things", "arch", "shapes" } ), 0 ), { "points" } ) );
		double nearest = std::numeric_limits<double>::infinity(), farthest = -nearest;
		for ( const Json& point : edge.items() ) {
			const double far = std::hypot( num( item( point, 0 ) ) - 450, num( item( point, 1 ) ) - 50, num( item( point, 2 ) ) - 150 );
			nearest = std::min( nearest, far );
			farthest = std::max( farthest, far );
		}
		context.expect( edge.size() > 0 && 119 < nearest && farthest < 120.5,
						say( "the zone's edge is ", nearest, " to ", farthest, " cm from its middle; wanted 119 to 120.5" ) );
		context.expect( is( dig( item( dig( shot.told, { "things", "door", "shapes" } ), 0 ), { "form" } ), "line" ),
						"the door is not drawn as a line" );
		context.expect( same( stage.perform( params ), shot.told ), "the same stage gave another answer" );
		ok( context, [&] {
			return say( dig( shot.told, { "frames" } ), " frames; entered at ", fixed( entered, 2 ), " s, marker at ", fixed( marker, 2 ),
						" s, cue at ", fixed( cue, 2 ), " s, left at ", fixed( left, 2 ), " s; the zone's edge is ", fixed( nearest, 1 ),
						" to ", fixed( farthest, 1 ), " cm from its middle" );
		} );
	} );

	// What the engine will not take is said, and the item is left out and not guessed at.
	add( "faults", [&]( InlineCheckContext& context ) {
		const Document& archway = stage.document( "Archway" );
		Json wrong = archway.json;
		wrong.set( "items", joined( archway.json, R"json([
			{"id": "bad", "kind": "show.zone", "name": "", "values": {"shape": "Round", "nope": 1}},
			{"id": "ghost", "kind": "ghost.thing", "name": "", "values": {}},
			{"id": "arch", "kind": "show.zone", "name": "", "values": {}}
		])json" ) );
		const std::string params = Json::object().set( "document", wrong ).text();
		const Said faults( stage.perform( params ) );
		context.expect( faults.says( "bad", "shape", "Sphere" ) && faults.has( "bad", "nope" ) && faults.has( "ghost", "" ) &&
							faults.says( "arch", "", "shares" ),
						"wanted a shape that is none, a field that is none, a kind that is none and an id used twice said: " + faults.all() );
		context.expect( !dig( stage.perform( params ), { "things" } ).has( "bad" ), "the item with a wrong value is not left out" );
		ok( context, [&] { return say( faults.size(), " said, and the item with a wrong value is left out" ); } );
	} );

	// People, lights and a camera together: the guard walks, signals at the corner, a rule sends the second to the
	// post, and the arrival there is heard by the show and by the lights.
	add( "people", [&]( InlineCheckContext& context ) {
		const Kinds& kinds = stage.kinds();
		for ( const char* needed : { "people.path", "people.mark", "people.actor", "people.beat", "people.rule",
									 "people.formation", "people.pair", "light.light", "light.lane", "light.zone",
									 "light.rule", "light.binding", "light.cue" } )
			context.expect( kinds.has( needed ), say( "no kind ", needed ) );
		const Json& condition = dig( kinds.rules( "people.rule" ), { "properties", "conditions", "items", "properties" } );
		const Json& after = dig( condition, { "param0", "x-as", "roles", "AfterDelaySec" } );
		context.expect( same( after, lit( R"json({"title": "After", "unit": "s"})json" ) ),
						"a condition's param0 is, after a delay, " + brief( after ) );
		context.expect( same( dig( condition, { "targetHash", "x-as", "roles", "BlockingMarkReached", "names" } ), lit( R"json(["people.mark"])json" ) ),
						"a condition's targetHash does not name a mark when a mark is reached" );
		context.expect( is( dig( condition, { "kind", "x-needs", "SightSpotted" } ), "senses" ) &&
							isTrue( dig( condition, { "volume", "properties", "centerCm", "x-point" } ) ),
						"being spotted does not need senses, or a condition's volume has no place" );
		const Json& action = dig( kinds.rules( "people.rule" ), { "properties", "actions", "items", "properties" } );
		context.expect( holds( dig( action, { "paramInt0", "x-as", "roles", "SetGait", "enum" } ), "Sprint" ),
						"setting a gait offers no Sprint" );
		const Json& actor = dig( kinds.rules( "people.actor" ), { "properties" } );
		context.expect( is( dig( actor, { "socialRank", "type" } ), "integer" ) &&
							same( dig( actor, { "initialPathHash", "x-ref" } ), lit( R"json(["people.path"])json" ) ),
						"an actor's rank is no integer or its path names no path" );
		const Json& rig = dig( kinds.rules( "light.light" ), { "properties" } );
		context.expect( same( dig( rig, { "craneBaseArmCm", "x-when" } ), lit( R"json({"rigKind": ["CondorCraneBoomRig"]})json" ) ) &&
							isTrue( dig( rig, { "basePositionCm", "x-point" } ) ),
						"a light's crane arm is not for the crane alone, or its base has no place" );
		context.expect( is( dig( kinds.told, { "params", "light", "target" } ), "targetRigId" ) &&
							dig( item( dig( kinds.told, { "params", "light", "groups" } ), 0 ), { "params" } ).size() > 20,
						"the lights' values are not driven by targetRigId, or are 20 or fewer" );

		const Shot& court = stage.court();
		noFaults( context, court.told, "the Courtyard" );
		const double corner = court.when( "signal", "corner" ), arrival = court.when( "arrive", "second" ),
					 send = court.when( "rule", "send" );
		context.expect( 3 < corner && corner < 4.5 && send == corner,
						say( "the guard signals at ", corner, " s and the rule sends at ", send, " s; wanted 3 to 4.5 s, together" ) );
		const double waiting = court.of( "second", "positionCm.x", corner - 0.1 );
		context.expect( waiting == 1000 && corner + 2 < arrival && arrival < 9,
						say( "the second is at ", waiting, " cm before the signal and on the post at ", arrival, " s" ) );
		const double x = court.of( "second", "positionCm.x", 11.9 ), y = court.of( "second", "positionCm.y", 11.9 );
		context.expect( std::fabs( x - 900 ) < 30 && std::fabs( y - 400 ) < 30,
						say( "the second ends at ", x, ", ", y, " cm; wanted within 30 of the post at 900, 400" ) );
		const double still = court.of( "guard", "speedCmps", corner + 0.5 ), guardY = court.of( "guard", "positionCm.y", 11.9 );
		context.expect( still == 0 && std::fabs( guardY - 400 ) < 5,
						say( "the guard moves at ", still, " cm/s while he waits and ends at y ", guardY, " cm" ) );
		ok( context, [&] {
			return say( "the guard signals at ", fixed( corner, 2 ), " s, waits a second, and the second is on the post at ",
						fixed( arrival, 2 ), " s" );
		} );
	} );

	add( "the arrival is heard", [&]( InlineCheckContext& context ) {
		const Shot& court = stage.court();
		const double arrival = court.when( "arrive", "second" );
		const double swell = court.when( "rule", "swell" ), loud = court.of( "show", "MusicIntensity01", arrival + 1 ),
					 quiet = court.of( "show", "MusicIntensity01", arrival - 0.1 );
		context.expect( swell == arrival && loud > 0.85 && quiet == 0,
						say( "the show swells at ", swell, " s for an arrival at ", arrival, " s, the music ", quiet, " then ", loud ) );
		const double lights = court.when( "rule", "lit" ), up = court.of( "key", "dimmerCommand01", arrival - 0.1 ),
					 down = court.of( "key", "dimmerCommand01", 11.9 );
		context.expect( lights == arrival && up == 1 && std::fabs( down - 0.3 ) < 0.01,
						say( "the lights' rule fires at ", lights, " s, the key ", up, " then ", down, "; wanted 1 then 0.3" ) );
		const double warmth = court.of( "key", "colorTemperatureK", 11.9 );
		context.expect( warmth == 2600, say( "the key ends at ", warmth, " K; wanted 2600" ) );
		ok( context, "the show swells the music and the lights drop the key to 0.3 at 2600 K" );
	} );

	// Who made each thing happen: the people's system signals and arrives, the show and the lights fire their own
	// rules, and every system that ran is listed in order with what its steps took, but only when asked.
	add( "who spoke", [&]( InlineCheckContext& context ) {
		const Shot& court = stage.court();
		std::map<std::pair<std::string, std::string>, std::string> said;
		for ( const Json& event : court.events().items() ) {
			const Json* from = event.find( "from" );
			said[{ keyOf( dig( event, { "kind" } ) ), keyOf( dig( event, { "thing" } ) ) }] = from ? keyOf( *from ) : "";
		}
		const auto by = [&]( std::string_view kind, std::string_view thing ) {
			const auto found = said.find( { std::string( kind ), std::string( thing ) } );
			if ( found == said.end() )
				lacking( say( "no ", kind, " of ", thing, " among the events" ) );
			return found->second;
		};
		context.expect( by( "signal", "corner" ) == "People" && by( "arrive", "second" ) == "People",
						"the signal is put down to " + by( "signal", "corner" ) + " and the arrival to " + by( "arrive", "second" ) );
		context.expect( by( "rule", "swell" ) == "Show" && by( "rule", "lit" ) == "Lights",
						"the swell is put down to " + by( "rule", "swell" ) + " and the lights' rule to " + by( "rule", "lit" ) );
		std::vector<std::string> ran;
		for ( const Json& each : listOf( dig( court.told, { "systems" } ) ).items() )
			ran.push_back( keyOf( dig( each, { "name" } ) ) );
		const auto place = [&]( std::string_view name ) {
			const auto found = std::find( ran.begin(), ran.end(), name );
			if ( found == ran.end() )
				lacking( say( name, " is not among the systems that ran" ) );
			return found - ran.begin();
		};
		context.expect( place( "People" ) < place( "Show" ) && place( "Show" ) < place( "Lights" ),
						"the people, the show and the lights did not run in that order" );
		bool known = true;
		for ( const Json& event : court.events().items() ) {
			const Json* from = event.find( "from" );
			const std::string who = from ? keyOf( *from ) : "";
			known = known && ( who.empty() || std::find( ran.begin(), ran.end(), who ) != ran.end() );
		}
		context.expect( known, "an event from nobody that ran" );
		bool bare = true;
		for ( const Json& each : listOf( dig( court.told, { "systems" } ) ).items() )
			bare = bare && each.isObject() && each.size() == 1 && each.has( "name" );
		context.expect( bare, "the systems say more than their names when no times were asked for: " + brief( dig( court.told, { "systems" } ) ) );
		const Json timed = stage.perform( "{\"document\":" + stage.document( "Courtyard" ).line + ",\"timed\":true}" );
		bool steady = true;
		for ( const Json& each : listOf( dig( timed, { "systems" } ) ).items() ) {
			const double micros = num( dig( each, { "micros" } ) ), peak = num( dig( each, { "peakMicros" } ) );
			steady = steady && micros >= peak && peak >= 0;
		}
		context.expect( steady, "a system took less in all than at worst, or less than nothing: " + brief( dig( timed, { "systems" } ) ) );
		double total = 0.;
		for ( const Json& each : listOf( dig( timed, { "systems" } ) ).items() )
			total += num( dig( each, { "micros" } ) );
		context.expect( total > 0 && same( dig( timed, { "events" } ), dig( court.told, { "events" } ) ),
						say( "the systems took ", total, " µs in all, and timing ", same( dig( timed, { "events" } ), dig( court.told, { "events" } ) ) ? "kept" : "changed", " the events" ) );
		ok( context, [&] {
			return say( ran.size(), " systems ran in order, each of ", court.events().size(),
						" events is put down to the one that raised it, and times come when asked" );
		} );
	} );

	// What each kind of happening is, said by the systems that raise it: every kind that happened here is described,
	// and leaving is said to end entering.
	add( "what happened is worded by the systems", [&]( InlineCheckContext& context ) {
		const Shot& court = stage.court();
		const Json& sayings = dig( court.told, { "sayings" } );
		if ( !sayings.isObject() )
			lacking( "the sayings are no object: " + brief( sayings ) );
		std::set<std::string> unsaid;
		for ( const Json& event : court.events().items() ) {
			const std::string kind = keyOf( dig( event, { "kind" } ) );
			if ( !sayings.has( kind ) )
				unsaid.insert( kind );
		}
		std::string missing;
		for ( const std::string& kind : unsaid )
			missing += ( missing.empty() ? "" : ", " ) + kind;
		context.expect( unsaid.empty(), "kinds of happening no system describes: " + missing );
		context.expect( same( dig( sayings, { "arrive" } ), lit( R"json({"reads": "arrived at", "sort": "reach"})json" ) ) &&
							is( dig( sayings, { "leave", "ends" } ), "enter" ),
						"arriving is said as " + brief( dig( sayings, { "arrive" } ) ) + ", and leaving does not end entering" );
		bool sorted = true;
		for ( const auto& [kind, saying] : sayings.members() ) {
			const Json& sort = dig( saying, { "sort" } );
			bool any = false;
			for ( const char* each : { "where", "when", "decide", "reach", "tell", "command", "alarm" } )
				any = any || is( sort, each );
			sorted = sorted && any;
		}
		context.expect( sorted, "a kind of happening is of no sort the timeline knows: " + brief( sayings ) );
		ok( context, [&] { return say( sayings.size(), " kinds described" ); } );
	} );

	// The key follows whoever the camera attends to, and the camera turns to keep him.
	add( "the key light and the camera", [&]( InlineCheckContext& context ) {
		const Shot& court = stage.court();
		const double aimed = court.of( "key", "aimTargetCm.x", 11.9 ), guard = court.of( "guard", "positionCm.x", 11.9 ),
					 first = court.of( "key", "aimTargetCm.x", 0 );
		context.expect( std::fabs( aimed - guard ) < 1 && first < 0,
						say( "the key aims at ", aimed, " for the guard at ", guard, ", and at ", first, " at the start" ) );
		for ( const double seconds : { 0., 4., 8., 11.9 } ) {
			const double eye[3] = { court.of( "camera", "positionCm.x", seconds ), court.of( "camera", "positionCm.y", seconds ),
									court.of( "camera", "positionCm.z", seconds ) };
			const double to[3] = { court.of( "guard", "positionCm.x", seconds ) - eye[0],
								   court.of( "guard", "positionCm.y", seconds ) - eye[1], 150 - eye[2] };
			double squares = 0.;
			for ( const double part : to )
				squares += part * part;
			const double far = std::pow( squares, 0.5 );
			double along = 0.;
			const char* forward[3] = { "forward.x", "forward.y", "forward.z" };
			for ( int axis = 0; axis < 3; ++axis )
				along += court.of( "camera", forward[axis], seconds ) * to[axis] / far;
			context.expect( along > 0.9999, say( "at ", seconds, " s the camera looks ", along, " along the way to the guard" ) );
		}
		const Json& walk = item( dig( court.told, { "things", "walk", "shapes" } ), 0 );
		context.expect( is( dig( walk, { "form" } ), "line" ) && dig( walk, { "points" } ).size() == 3,
						"the guard's walk is not drawn as a line of three points: " + brief( walk ) );
		ok( context, "follow the guard" );
	} );

	// What works a camera: a lane on its lens, a marker that racks its focus, a zone that rolls it, and a rule that
	// jolts it when somebody arrives.
	add( "the camera is worked", [&]( InlineCheckContext& context ) {
		const Kinds& kinds = stage.kinds();
		for ( const char* needed : { "camera.lane", "camera.zone", "camera.marker", "camera.rule", "camera.binding" } )
			context.expect( kinds.has( needed ), say( "no kind ", needed ) );
		const Json& camera = dig( kinds.told, { "params", "camera" } );
		context.expect( is( dig( camera, { "target" } ), "camera" ) && dig( item( dig( camera, { "groups" } ), 0 ), { "params" } ).size() == 21,
						"the camera's values are not driven by camera, or are not 21" );
		context.expect( same( dig( kinds.rules( "camera.zone" ), { "properties", "overrides", "items", "x-fresh" } ), lit( R"json({"enabled": true})json" ) ),
						"a camera zone's new override is not enabled" );
		context.expect( same( dig( kinds.rules( "show.zone" ), { "properties", "targets", "items", "x-fresh" } ), lit( R"json({"enabled": true})json" ) ),
						"a show zone's new target is not enabled" );
		const double arrival = stage.court().when( "arrive", "second" );
		const Shot& worked = stage.worked();
		noFaults( context, worked.told, "the Courtyard with its camera worked" );
		const double wide = worked.of( "camera", "focalLengthMm", 0 ), middle = worked.of( "camera", "focalLengthMm", 5 ),
					 longest = worked.of( "camera", "focalLengthMm", 11.9 );
		context.expect( wide == 28 && std::fabs( middle - 49 ) < 0.5 && longest == 70,
						say( "the lens is ", wide, ", ", middle, " and ", longest, " mm; wanted 28, 49, 70" ) );
		const double crossed = worked.when( "marker", "halfway" );
		const double before = worked.of( "camera", "focusDistanceM", crossed - 0.1 ),
					 racked = worked.of( "camera", "focusDistanceM", crossed + 1.5 );
		context.expect( std::fabs( before - 3.5 ) < 0.2 && std::fabs( racked - 9 ) < 0.5,
						say( "focus is ", before, " m before the marker at ", crossed, " s and ", racked, " m after; wanted 3.5 then 9" ) );
		const double in = worked.when( "enter", "gate" ), out = worked.when( "leave", "gate" ),
					 level = worked.of( "camera", "dutchRollDeg", 0 ), rolled = worked.of( "camera", "dutchRollDeg", crossed );
		context.expect( in < crossed && crossed < out && level == 0 && std::fabs( rolled - 8 ) < 0.01,
						say( "the gate is entered at ", in, " s and left at ", out, " s, the roll ", level, " then ", rolled, " degrees" ) );
		const double calm = worked.of( "camera", "handheldTraumaAmplitude", arrival - 0.1 ),
					 jolt = most( worked.value( "camera", "handheldTraumaAmplitude" ) );
		context.expect( calm == 0 && jolt > 1, say( "the camera shakes ", calm, " before the arrival and at most ", jolt ) );
		context.expect( is( dig( item( dig( worked.told, { "things", "gate", "shapes" } ), 0 ), { "form" } ), "segments" ),
						"the gate is not drawn as segments" );
		ok( context, [&] {
			return say( "the lens goes 28 to 70 mm, focus racks to 9 m at the marker (", fixed( crossed, 2 ),
						" s), the gate rolls it 8 degrees, the arrival jolts it" );
		} );
	} );

	// People who keep together: a wedge behind its leader, and a changing of the guard.
	add( "keeping together", [&]( InlineCheckContext& context ) {
		const Json squad = stage.perform( oneLine( R"json({"document": {"seconds": 10, "rate": 30, "items": [
			{"id": "road", "kind": "people.path", "name": "", "values": {"mode": "LinearOneShot", "waypoints": [{"posCm": [0, 0, 0]}, {"posCm": [1200, 0, 0]}]}},
			{"id": "lead", "kind": "people.actor", "name": "", "values": {"posCm": [0, 0, 0], "initialPathHash": "road"}},
			{"id": "left", "kind": "people.actor", "name": "", "values": {"posCm": [-300, 200, 0]}},
			{"id": "right", "kind": "people.actor", "name": "", "values": {"posCm": [-300, -200, 0]}},
			{"id": "squad", "kind": "people.formation", "name": "", "values": {"leaderActorId": "lead", "preset": "Wedge", "spacingCm": 150, "members": [{"actorId": "left"}, {"actorId": "right"}]}},
			{"id": "post", "kind": "people.mark", "name": "", "values": {"posCm": [300, 600, 0]}},
			{"id": "old", "kind": "people.actor", "name": "", "values": {"posCm": [300, 600, 0]}},
			{"id": "new", "kind": "people.actor", "name": "", "values": {"posCm": [300, 1100, 0]}},
			{"id": "away", "kind": "people.path", "name": "", "values": {"mode": "LinearOneShot", "waypoints": [{"posCm": [300, 600, 0]}, {"posCm": [900, 900, 0]}]}},
			{"id": "change", "kind": "people.pair", "name": "", "values": {"kind": "ChangingOfTheGuardHandover", "actorAId": "new", "actorBId": "old", "targetMarkHash": "post", "offDutyPathHash": "away", "emitOnCompleteSignalHash": "relieved", "handoverDurationSec": 1.5}},
			{"id": "heard", "kind": "light.rule", "name": "", "values": {"kind": "OnNamedEvent", "eventOrCueId": "relieved", "action": "EmitCueEvent"}},
			{"id": "alone", "kind": "people.formation", "name": "", "values": {"members": [{"actorId": "ghost"}]}}
		]}})json" ) );
		const int64_t last = static_cast<int64_t>( num( dig( squad, { "frames" } ) ) ) - 1;
		const auto at = [&]( std::string_view who, std::string_view axis ) {
			const Json& value = dig( squad, { "things", who, "values", "positionCm." + std::string( axis ) } );
			return value.isArray() ? num( item( value, last ) ) : num( value );
		};
		const double leadX = at( "lead", "x" ), leftX = at( "left", "x" ), leftY = at( "left", "y" ), rightY = at( "right", "y" );
		context.expect( leadX == 1200 && 150 < leadX - leftX && leadX - leftX < 250 && std::fabs( std::fabs( leftY ) - std::fabs( rightY ) ) < 2 &&
							std::fabs( leftY ) > 100,
						say( "the leader ends at ", leadX, " cm and the left at ", leftX, ", ", leftY, ", the right at y ", rightY ) );
		std::vector<double> relieved;
		for ( const Json& event : listOf( dig( squad, { "events" } ) ).items() )
			if ( is( dig( event, { "kind" } ), "signal" ) && is( dig( event, { "thing" } ), "relieved" ) )
				relieved.push_back( num( dig( event, { "frame" } ) ) / num( dig( squad, { "rate" } ) ) );
		const double newY = at( "new", "y" ), oldX = at( "old", "x" );
		context.expect( !relieved.empty() && 3 < relieved[0] && relieved[0] < 6 && newY == 600 && oldX == 900,
						say( "the guard is relieved at ", relieved.empty() ? std::string( "no time" ) : shown( relieved[0] ),
							 "; the new one ends at y ", newY, " and the old at x ", oldX ) );
		const Said said( squad, false );
		context.expect( said.has( "alone", "leaderActorId" ) && said.has( "alone", "members[0].actorId" ),
						"a formation with no leader and a member who is nobody are not said: " + brief( dig( squad, { "faults" } ) ) );
		ok( context, [&] {
			return say( "a wedge keeps ", fixed( leadX - leftX, 0 ), " cm behind its leader; the guard is relieved at ",
						fixed( relieved.at( 0 ), 2 ), " s and walks off; a formation with nobody is said" );
		} );
	} );

	// Things laid down: the engine reads the model, and the stage says how big it stands and where.
	add( "objects", [&]( InlineCheckContext& context ) {
		const Json& object = dig( stage.kinds().rules( "world.object" ), { "properties" } );
		context.expect( same( dig( object, { "file", "x-file" } ), lit( R"json(["glb", "gltf", "usda"])json" ) ) &&
							isTrue( dig( object, { "positionCm", "x-point" } ) ),
						"an object's file is not one of glb, gltf and usda, or its position is no place" );
		const Shot& worked = stage.worked();
		const Json& crate = dig( worked.told, { "things", "crate" } );
		const Json& stack = dig( worked.told, { "things", "stack" } );
		context.expect( same( dig( crate, { "values", "triangles" } ), 12 ) && same( dig( crate, { "values", "corners" } ), 24 ),
						"the crate is not 12 triangles of 24 corners: " + brief( dig( crate, { "values" } ) ) );
		const auto size = [&]( const Json& thing ) {
			return Json::array()
				.push( dig( thing, { "values", "sizeCm.x" } ) )
				.push( dig( thing, { "values", "sizeCm.y" } ) )
				.push( dig( thing, { "values", "sizeCm.z" } ) );
		};
		context.expect( same( size( crate ), lit( "[200, 50, 100]" ) ) && same( size( stack ), lit( "[120, 30, 150]" ) ),
						"the crate stands " + brief( size( crate ) ) + " and the stack " + brief( size( stack ) ) + "; wanted 200 by 50 by 100 and 120 by 30 by 150" );
		const Json& mesh = dig( crate, { "texts", "mesh" } );
		const bool shared = same( mesh, dig( stack, { "texts", "mesh" } ) );
		std::uintmax_t bytes = 0;
		std::error_code error;
		if ( shared ) {
			std::filesystem::path file( text( mesh ) );
			if ( file.is_relative() )
				file = where.root / file;
			bytes = std::filesystem::file_size( file, error );
		}
		context.expect( shared && !error && bytes == std::uintmax_t( 20 + 24 * 24 + 36 * 4 + 32 ),
						say( "the two do not share one mesh of 772 bytes: ", mesh, ", ", error ? error.message() : std::to_string( bytes ) + " bytes" ) );
		double low[3], high[3];
		for ( int axis = 0; axis < 3; ++axis ) {
			low[axis] = std::numeric_limits<double>::infinity();
			high[axis] = -low[axis];
		}
		size_t corners = 0;
		for ( const Json& shape : listOf( dig( stack, { "shapes" } ) ).items() )
			for ( const Json& point : listOf( dig( shape, { "points" } ) ).items() ) {
				for ( int axis = 0; axis < 3; ++axis ) {
					low[axis] = std::min( low[axis], num( item( point, axis ) ) );
					high[axis] = std::max( high[axis], num( item( point, axis ) ) );
				}
				++corners;
			}
		context.expect( corners > 0 && low[0] == 190 && low[1] == 235 && low[2] == 0 && high[0] == 310 && high[1] == 265 && high[2] == 150,
						say( "the stack's corners run from ", low[0], ", ", low[1], ", ", low[2], " to ", high[0], ", ", high[1], ", ", high[2],
							 "; wanted 190, 235, 0 to 310, 265, 150" ) );
		ok( context, "the engine reads the crate, 12 triangles; it stands 200 by 50 by 100 cm, and the scaled one 120 by 30 by 150" );
	} );

	// Ground the engine sculpts: what is drawn is the surface it reports, place by place.
	add( "terrain", [&]( InlineCheckContext& context ) {
		const Kinds& kinds = stage.kinds();
		context.expect( is( item( dig( kinds.rules( "world.terrain" ), { "properties", "shape", "enum" } ), 4 ), "SdfShapeCrater" ) &&
							isTrue( dig( kinds.kind( "world.ground" ), { "single" } ) ),
						"the fifth shape of terrain is not a crater, or the ground is not single" );
		const Json& hole = dig( stage.worked().told, { "things", "hole" } );
		const double lowest = num( dig( hole, { "values", "lowestCm" } ) ), highest = num( dig( hole, { "values", "highestCm" } ) );
		context.expect( std::fabs( lowest + 60 ) < 1 && 10 < highest && highest < 15 && dig( hole, { "shapes" } ).size() == 50,
						say( "the crater goes from ", lowest, " to ", highest, " cm in ", dig( hole, { "shapes" } ).size(), " lines; wanted -60, a rim of 10 to 15, 50 lines" ) );
		const Json dug = stage.perform( oneLine( R"json({"document": {"seconds": 1, "rate": 30, "items": [
			{"id": "ground", "kind": "world.ground", "name": "", "values": {"baseHeightCm": 40}},
			{"id": "pit", "kind": "world.terrain", "name": "", "values": {"atCm": [0, 0, 40], "radiusCm": 200}},
			{"id": "mound", "kind": "world.terrain", "name": "", "values": {"op": "SdfOpSmoothUnion", "atCm": [1000, 0, 40], "radiusCm": 150}},
			{"id": "far", "kind": "world.terrain", "name": "", "values": {"atCm": [900000, 0, 0]}}
		]}})json" ) );
		const double pitLow = num( dig( dug, { "things", "pit", "values", "lowestCm" } ) ),
					 pitHigh = num( dig( dug, { "things", "pit", "values", "highestCm" } ) );
		context.expect( std::fabs( pitLow + 160 ) < 1 && std::fabs( pitHigh - 40 ) < 1,
						say( "the pit goes from ", pitLow, " to ", pitHigh, " cm; wanted -160 to 40" ) );
		const double mound = num( dig( dug, { "things", "mound", "values", "highestCm" } ) );
		context.expect( std::fabs( mound - 190 ) < 1 && holds( dig( item( dig( dug, { "faults" } ), 0 ), { "message" } ), "outside the ground" ),
						say( "the mound reaches ", mound, " cm, and the stroke off the ground is said as: ", brief( dig( dug, { "faults" } ) ) ) );
		ok( context, "a crater 60 cm deep with a 14 cm rim; on ground at 40 cm a pit reaches -160 and a mound 190; a stroke off the sculpted ground is said" );
	} );

	// A body the engine builds, posed by its solver and keyed on its track.
	add( "a figure", [&]( InlineCheckContext& context ) {
		const Kinds& kinds = stage.kinds();
		const Json& bones = dig( kinds.rules( "figure.pose" ), { "properties", "goals", "items", "properties", "bone", "enum" } );
		context.expect( holds( bones, "R_hand" ) && holds( bones, "pelvis" ) &&
							isTrue( dig( kinds.rules( "figure.pose" ), { "properties", "seconds", "x-time" } ) ),
						"a pose's bones lack R_hand or pelvis, or its seconds are no time: " + brief( bones ) );
		const Shot& worked = stage.worked();
		const Json& watcher = dig( worked.told, { "things", "watcher" } );
		const double boneCount = num( dig( watcher, { "values", "boneCount" } ) );
		context.expect( holds( dig( watcher, { "texts", "bones" } ), "R_hand>" ) && boneCount > 40,
						say( "the engine builds ", boneCount, " bones, R_hand ", holds( dig( watcher, { "texts", "bones" } ), "R_hand>" ) ? "among them" : "not among them" ) );
		const auto hand = [&]( double seconds ) {
			return std::array<double, 3>{ worked.of( "watcher", "j.R_hand.x", seconds ), worked.of( "watcher", "j.R_hand.y", seconds ),
										  worked.of( "watcher", "j.R_hand.z", seconds ) };
		};
		const auto close = []( const std::array<double, 3>& here, const std::array<double, 3>& there ) {
			double most = 0.;
			for ( size_t axis = 0; axis < 3; ++axis )
				most = std::max( most, std::fabs( here[axis] - there[axis] ) );
			return most < 0.1;
		};
		const auto start = hand( 0 ), leaning = hand( 8 ), held = hand( 11.9 );
		context.expect( close( start, { 679, 560, 89 } ) && close( leaning, { 690, 505, 104 } ) && held[2] > 103,
						say( "the right hand is at ", start[0], ", ", start[1], ", ", start[2], " and at 8 s ", leaning[0], ", ", leaning[1], ", ",
							 leaning[2], ", held at a height of ", held[2], "; wanted 679, 560, 89 and the crate at 690, 505, 104" ) );
		const double pelvis = worked.of( "watcher", "j.pelvis.z", 0 ), toe = worked.of( "watcher", "j.L_toe.z", 8 );
		context.expect( pelvis == 94 && toe < 3, say( "the pelvis stands at ", pelvis, " cm and the left toe at ", toe, " cm at 8 s" ) );
		const Json& lean = dig( worked.told, { "things", "lean" } );
		context.expect( num( dig( lean, { "values", "missCm" } ) ) < 0.1 && is( dig( item( dig( lean, { "shapes" } ), 0 ), { "form" } ), "dots" ),
						say( "the lean misses by ", dig( lean, { "values", "missCm" } ), " cm, or its goal is not drawn as dots" ) );
		ok( context, [&] {
			return say( "the engine builds ", fixed( boneCount, 0 ),
						" bones, its solver puts the right hand on the crate at 8 s, and its audit finds nothing wrong" );
		} );
	} );

	// A path that is not there, a gait the engine has not, a trolley with no rail, a file that is not there or that
	// the engine cannot read, a hand that cannot reach and a bone that is none are each said.
	add( "what the engine cannot take", [&]( InlineCheckContext& context ) {
		const Json lost = Json::object().set( "seconds", 2 ).set( "rate", 30 ).set( "items", joined( stage.document( "Courtyard" ).json, R"json([
			{"id": "lost", "kind": "people.actor", "name": "", "values": {"initialPathHash": "nowhere"}},
			{"id": "odd", "kind": "people.rule", "name": "", "values": {"conditions": [{"kind": "AfterDelaySec", "param0": "soon"}], "actions": [{"kind": "SetGait", "paramInt0": "Gallop"}]}},
			{"id": "dark", "kind": "light.light", "name": "", "values": {"rigKind": "TimeSpeedTrolley"}},
			{"id": "gone", "kind": "world.object", "name": "", "values": {"file": "nowhere.glb"}},
			{"id": "reach", "kind": "figure.pose", "name": "", "values": {"figure": "watcher", "seconds": 1, "goals": [{"bone": "R_hand", "targetPos": [700, 0, 150], "active": true}]}},
			{"id": "limb", "kind": "figure.pose", "name": "", "values": {"figure": "watcher", "seconds": 1.5, "goals": [{"bone": "third_arm"}]}},
			{"id": "text", "kind": "world.object", "name": "", "values": {"file": "OrraMetal/Studio/README.md"}}
		])json" ) );
		const Said faults( stage.perform( Json::object().set( "document", lost ).text() ) );
		context.expect( faults.says( "lost", "initialPathHash", "not on the stage" ) && faults.has( "odd", "conditions[0].param0" ) &&
							faults.says( "odd", "actions[0].paramInt0", "MovementGait" ) && faults.says( "dark", "rail", "rail" ),
						"a path not there, a time that is no number, a gait not had or a trolley with no rail is not said: " + faults.all() );
		context.expect( faults.reads( "gone", "file", "is not there" ) && faults.says( "text", "file", "no reader" ),
						"a file not there or one with no reader is not said: " + faults.all() );
		context.expect( faults.says( "reach", "goals", "cm short" ) && faults.says( "limb", "goals[0].bone", "not a bone" ),
						"a reach short of its goal or a bone that is none is not said: " + faults.all() );
		ok( context, "a path that is not there, a gait the engine has not, a trolley with no rail and a file the engine cannot read are each said" );
	} );

	// Fields: the engine's physical field bus, fed by hand and read. A source is one of the bus's own sample records
	// held over a region, a deposit and an impulse are its two events, and a probe asks every port every frame. The
	// kinds are the engine's records as the compiler describes them.
	add( "fields", [&]( InlineCheckContext& context ) {
		const Kinds& kinds = stage.kinds();
		for ( const char* needed : { "fields.velocityPressure", "fields.surfaceLiquid", "fields.thermalPhase",
									 "fields.porousSubstrate", "fields.deposit", "fields.impulse", "fields.probe" } )
			context.expect( kinds.has( needed ), say( "no kind ", needed ) );
		const Json& heat = kinds.kind( "fields.thermalPhase" );
		const Json& heatRules = dig( heat, { "rules" } );
		context.expect( is( dig( heat, { "type" } ), "ThermalSample" ) && isTrue( dig( heatRules, { "properties", "centerCm", "x-point" } ) ) &&
							isTrue( dig( heatRules, { "properties", "fromSec", "x-time" } ) ),
						"a heat source is not a ThermalSample with a place and a time" );
		context.expect( same( dig( heatRules, { "properties", "sample", "properties", "temperatureK", "default" } ), 293.15 ) &&
							holds( dig( heatRules, { "description" } ), "by nothing else" ),
						"a heat source's usual temperature is not 293.15 K, or its description is not the engine's" );
		// What the engine packs into one number is offered by the engine's own names, and never as the number.
		const Json& packed = dig( kinds.rules( "fields.deposit" ), { "properties", "event", "properties" } );
		context.expect( !packed.has( "speciesAndFlags" ) && !packed.has( "worldX" ) && same( dig( packed, { "tempC", "default" } ), 20 ),
						"a deposit offers packed numbers or its usual warmth is not 20: " + names( packed ) );
		context.expect( is( dig( packed, { "speciesId", "x-enum" } ), "LiquidSpeciesId" ) &&
							is( item( dig( packed, { "speciesId", "enum" } ), 1 ), "kLiquidSpeciesFreshWater" ) &&
							is( item( dig( packed, { "sourceKind", "enum" } ), 4 ), "kDepositSourceRain" ),
						"a deposit's species and source are not the engine's names" );
		context.expect( same( dig( packed, { "flags", "properties", "kDepositFlagHotThermal" } ), lit( R"json({"type": "boolean", "default": false})json" ) ),
						"a deposit's flags are not switches" );
		context.expect( !dig( kinds.rules( "fields.impulse" ), { "properties", "event", "properties" } ).has( "sourceAndFlags" ),
						"an impulse offers its packed source and flags" );
		const Json& wet = dig( kinds.rules( "fields.surfaceLiquid" ), { "properties", "sample", "properties" } );
		const Json& flags = dig( wet, { "surfaceFlags", "properties" } );
		context.expect( is( item( dig( wet, { "primarySpeciesId", "enum" } ), 5 ), "kLiquidSpeciesLampOil" ) && flags.isObject() &&
							flags.size() > 0 && flags.members().back().first == "kSurfFlagFrozenIce",
						"a liquid's sixth species is not lamp oil, or its last flag is not frozen ice: " + names( flags ) );
		// What can be a layer: every number of every port that answers by place, with the unit its name ends in.
		std::map<std::pair<std::string, std::string>, Json> units;
		Json ports = Json::array();
		for ( const Json& port : listOf( dig( kinds.told, { "fields" } ) ).items() ) {
			for ( const Json& member : listOf( dig( port, { "members" } ) ).items() )
				units[{ keyOf( dig( port, { "port" } ) ), keyOf( dig( member, { "name" } ) ) }] = dig( member, { "unit" } );
			ports.push( dig( port, { "port" } ) );
		}
		context.expect( same( ports, lit( R"json(["velocityPressure", "surfaceLiquid", "thermalPhase", "porousSubstrate", "geometrySdf"])json" ) ),
						"the ports are " + brief( ports ) );
		const std::array<std::array<const char*, 3>, 13> wanted{ {
			{ "thermalPhase", "temperatureK", "K" },
			{ "thermalPhase", "heatFluxWm2", "W/m²" },
			{ "thermalPhase", "rainRateMmHr", "mm/hr" },
			{ "thermalPhase", "ambientWindMps", "m/s" },
			{ "thermalPhase", "relativeHumidity01", "0..1" },
			{ "velocityPressure", "overpressurePa", "Pa" },
			{ "velocityPressure", "densityKgM3", "kg/m³" },
			{ "velocityPressure", "vorticityMagPerS", "1/s" },
			{ "surfaceLiquid", "filmThicknessMm", "mm" },
			{ "surfaceLiquid", "ageSec", "s" },
			{ "geometrySdf", "signedDistanceM", "m" },
			{ "velocityPressure", "velX", "" },
			{ "geometrySdf", "normal.z", "" },
		} };
		for ( const auto& [port, member, unit] : wanted ) {
			const auto found = units.find( { port, member } );
			context.expect( found != units.end() && is( found->second, unit ),
							say( port, ".", member, " is in ", found == units.end() ? std::string( "nothing" ) : brief( found->second ), "; wanted \"", unit, "\"" ) );
		}

		const std::string warmth = oneLine( R"json({"seconds": 4, "rate": 30, "items": [
			{"id": "warm", "kind": "fields.thermalPhase", "name": "", "values": {"centerCm": [300, 0, 0], "radiusCm": 200, "featherCm": 100, "fromSec": 1, "untilSec": 3, "sample": {"temperatureK": 350}}},
			{"id": "inside", "kind": "fields.probe", "name": "", "values": {"atCm": [300, 0, 0]}},
			{"id": "edge", "kind": "fields.probe", "name": "", "values": {"atCm": [550, 0, 0]}},
			{"id": "outside", "kind": "fields.probe", "name": "", "values": {"atCm": [900, 0, 0]}},
			{"id": "splash", "kind": "fields.deposit", "name": "", "values": {"atCm": [100, 100, 0], "atSec": 2, "event": {"volumeMl": 250, "tempC": 60, "speciesId": "kLiquidSpeciesFreshWater", "sourceKind": "kDepositSourceCustom", "flags": {"kDepositFlagHotThermal": true}}}},
			{"id": "bang", "kind": "fields.impulse", "name": "", "values": {"atCm": [0, 0, 100], "atSec": 2.5, "event": {"overpressurePa": 5000, "impulseDirZ": 1, "sourceKind": "kPressureSourceBlastShock"}}}
		]})json" );
		const std::string asked = "{\"document\":" + warmth + ",\"layers\":[{\"port\": \"thermalPhase\", \"member\": \"temperatureK\"}]}";
		const Shot told( stage.perform( asked ) );
		noFaults( context, told.told, "the warmth" );
		context.expect( same( stage.perform( asked ), told.told ), "the same stage and layers gave another answer" );
		context.expect( !stage.perform( "{\"document\":" + warmth + "}" ).has( "layers" ), "layers came that were not asked for" );
		// The probe inside the source reads what the source holds while it lasts, and the engine's ambient before
		// and after. Half way across the soft edge it reads half way between. Outside, ambient.
		const Series inside = told.through( "inside", "thermalPhase.temperatureK" );
		context.expect( same( item( inside, 29 ), 293.15 ) && same( item( inside, 30 ), 350 ) && same( item( inside, 90 ), 350 ) &&
							same( item( inside, 91 ), 293.15 ),
						say( "inside reads ", item( inside, 29 ), ", ", item( inside, 30 ), " and ", item( inside, 90 ), ", ", item( inside, 91 ),
							 " K about frames 30 and 90; wanted 293.15, 350 and 350, 293.15" ) );
		const double halfWay = num( item( told.through( "edge", "thermalPhase.temperatureK" ), 60 ) );
		context.expect( std::fabs( halfWay - ( 293.15 + 350 ) / 2 ) < 0.01 && only( told.through( "outside", "thermalPhase.temperatureK" ), 293.15 ),
						say( "half way across the edge reads ", halfWay, " K, or outside is not ambient throughout" ) );
		const std::vector<int64_t> warmFrames = on( told.through( "warm", "weight" ) );
		context.expect( warmFrames == range( 30, 91 ), "the source holds in frames " + listed( warmFrames ) + "; wanted 30 to 90" );
		// Every port is read, the ones nothing feeds as well: they answer with the engine's usual values.
		context.expect( same( item( told.through( "inside", "velocityPressure.densityKgM3" ), 0 ), 1.2041 ) &&
							same( item( told.through( "inside", "porousSubstrate.baseContactAngleDeg" ), 0 ), 65 ),
						"the air is not 1.2041 kg/m³ or the ground's contact angle not 65 degrees where nothing feeds them" );
		context.expect( same( item( told.through( "inside", "geometrySdf.valid" ), 0 ), 0 ) &&
							same( item( told.through( "inside", "spectralIlluminants.cctKelvin" ), 0 ), 6504 ) &&
							same( item( told.through( "inside", "effectiveFootingFriction" ), 0 ), 1 ),
						"the unfed geometry, light or footing does not answer with the engine's usual values" );
		// The deposit and the impulse are on the bus in the frame of their moment and in no other, by the bus's own
		// count of what was published. Nothing drains them here.
		const double deposited = told.frame( "deposit", "splash" ), banged = told.frame( "impulse", "bang" );
		context.expect( deposited == 60 && banged == 75, say( "the deposit is in frame ", deposited, " and the impulse in ", banged, "; wanted 60 and 75" ) );
		const Series deposits = told.through( "fields", "surfaceDepositPublishedCount" );
		context.expect( on( deposits ) == std::vector<int64_t>{ 60 } && same( item( deposits, 60 ), 1 ),
						"deposits are published in frames " + listed( on( deposits ) ) + "; wanted one in frame 60" );
		const Series impulses = told.through( "fields", "pressureImpulsePublishedCount" );
		context.expect( on( impulses ) == std::vector<int64_t>{ 75 } && same( item( impulses, 75 ), 1 ),
						"impulses are published in frames " + listed( on( impulses ) ) + "; wanted one in frame 75" );
		context.expect( only( told.through( "fields", "surfaceDepositDroppedThisFrame" ), 0 ) &&
							same( item( told.through( "fields", "thermalPhase.producerCount" ), 0 ), 1 ) &&
							same( item( told.through( "fields", "velocityPressure.producerCount" ), 0 ), 0 ),
						"deposits were dropped, or the producers are not one of heat and none of air" );
		// The layer: a grid over everything that has a place, sampled through the shot. A grid the same as the one
		// before is sent as nothing. Its hottest cells are the ones inside the source, while it lasts.
		const Json& layer = item( dig( told.told, { "layers" } ), 0 );
		context.expect( is( dig( layer, { "unit" } ), "K" ) && same( dig( layer, { "least" } ), 293.15 ) && same( dig( layer, { "most" } ), 350 ) &&
							same( dig( layer, { "columns" } ), 32 ) && same( dig( layer, { "rows" } ), 32 ) && same( dig( layer, { "groundCm" } ), 0 ) &&
							!layer.has( "cut" ),
						"the layer is not 32 by 32 in K from 293.15 to 350 on level ground, uncut" );
		const Json& grids = listOf( dig( layer, { "grids" } ) );
		size_t sent = 0;
		for ( const Json& grid : grids.items() )
			sent += grid.isNull() ? 0u : 1u;
		const double every = num( dig( layer, { "every" } ) );
		context.expect( static_cast<double>( grids.size() ) == std::floor( static_cast<double>( told.frames - 1 ) / every ) + 1 &&
							item( grids, 1 ).isNull() && sent == 3,
						say( "the layer has ", grids.size(), " grids every ", every, " frames, ", sent, " of them sent; wanted three sent and the second not" ) );
		const auto gridAt = [&]( const Json& found, int64_t frame ) -> const Json& {
			int64_t index = static_cast<int64_t>( std::floor( static_cast<double>( frame ) / num( dig( found, { "every" } ) ) ) );
			while ( item( dig( found, { "grids" } ), index ).isNull() )
				--index;
			return item( dig( found, { "grids" } ), index );
		};
		const auto cell = [&]( const Json& found, int64_t index ) {
			const int64_t columns = static_cast<int64_t>( num( dig( found, { "columns" } ) ) );
			if ( columns <= 0 )
				lacking( say( "a layer of ", columns, " columns" ) );
			const int64_t row = index / columns, column = index % columns;
			const Json& from = dig( found, { "fromCm" } );
			const Json& to = dig( found, { "toCm" } );
			const double rows = num( dig( found, { "rows" } ) );
			return std::pair<double, double>{
				num( item( from, 0 ) ) + ( num( item( to, 0 ) ) - num( item( from, 0 ) ) ) * static_cast<double>( column ) / ( static_cast<double>( columns ) - 1 ),
				num( item( from, 1 ) ) + ( num( item( to, 1 ) ) - num( item( from, 1 ) ) ) * static_cast<double>( row ) / ( rows - 1 ) };
		};
		const auto fromMiddle = [&]( int64_t index ) {
			const auto [x, y] = cell( layer, index );
			return std::hypot( x - 300, y - 0 );
		};
		context.expect( only( listOf( gridAt( layer, 0 ) ).items(), 293.15 ) && only( listOf( gridAt( layer, 100 ) ).items(), 293.15 ),
						"the layer is not ambient before and after the source" );
		const Json::Array& hot = listOf( gridAt( layer, 60 ) ).items();
		std::vector<int64_t> hottest;
		int64_t nearest = -1;
		double nearestFar = std::numeric_limits<double>::infinity();
		bool ambient = true;
		for ( size_t index = 0; index < hot.size(); ++index ) {
			const int64_t at = static_cast<int64_t>( index );
			if ( same( hot[index], 350 ) )
				hottest.push_back( at );
			const double far = fromMiddle( at );
			if ( far < nearestFar ) {
				nearestFar = far;
				nearest = at;
			}
			if ( far >= 300.01 )
				ambient = ambient && same( hot[index], 293.15 );
		}
		bool within = true;
		for ( const int64_t index : hottest )
			within = within && fromMiddle( index ) <= 200.01;
		context.expect( !hottest.empty() && std::find( hottest.begin(), hottest.end(), nearest ) != hottest.end() && within,
						say( hottest.size(), " cells are hottest, the one nearest the middle ", nearest, " among them: ",
							 std::find( hottest.begin(), hottest.end(), nearest ) != hottest.end() ? "yes" : "no", ", all within 200 cm: ", within ? "yes" : "no" ) );
		context.expect( ambient, "a cell 3 m or more from the source is not ambient" );
		ok( context, [&] {
			return say( "a source holds 350 K from 1 to 3 s where its probe stands, ", fixed( halfWay, 1 ),
						" K half way across its soft edge and ambient beyond; the deposit is on the bus in frame ", told.frameOf( "deposit", "splash" ),
						" and the impulse in frame ", told.frameOf( "impulse", "bang" ), "; the layer's ", hottest.size(), " hottest cells of ", hot.size(),
						" are inside the source" );
		} );
	} );

	// Names go to the engine as the numbers they stand for, the bus's own read-outs follow from them, and what the
	// engine does not have is said. A layer is held to what a layer may be, and says so. A time typed in tenths of a
	// second lands on its own frame. Then the example stage, and a field read on sculpted ground: the stage's own
	// terrain answers the bus for where the ground is, so the layer lies in the hollow and on its rim.
	add( "Brazier", [&]( InlineCheckContext& context ) {
		std::string sources;
		for ( int number = 0; number < 17; ++number )
			sources += say( R"json(, {"id": "h)json", number, R"json(", "kind": "fields.thermalPhase", "name": "", "values": {}})json" );
		const Json refused = stage.perform( oneLine( R"json({"document": {"seconds": 1, "rate": 30, "items": [
			{"id": "slick", "kind": "fields.surfaceLiquid", "name": "", "values": {"sample": {"filmThicknessMm": 0.5, "scentVolatility01": 0.8, "primarySpeciesId": "kLiquidSpeciesLampOil", "surfaceFlags": {"kSurfFlagFlammableOil": true}}}},
			{"id": "on", "kind": "fields.probe", "name": "", "values": {"baseFriction": 0.8}},
			{"id": "treacle", "kind": "fields.surfaceLiquid", "name": "", "values": {"sample": {"primarySpeciesId": "Treacle", "surfaceFlags": {"kSurfFlagSticky": true}}}},
			{"id": "late", "kind": "fields.deposit", "name": "", "values": {"atSec": 9}},
			{"id": "inward", "kind": "fields.thermalPhase", "name": "", "values": {"radiusCm": -5}})json" ) +
											 sources + oneLine( R"json(]}, "layers": [
			{"port": "nowhere", "member": "x"}, {"port": "thermalPhase", "member": "nope"},
			{"port": "velocityPressure", "member": "velX", "fromCm": [-400, -400], "toCm": [400, 400], "columns": 500, "rows": 3},
			{"port": "geometrySdf", "member": "signedDistanceM"}]})json" ) );
		const Json& probe = dig( refused, { "things", "on", "values" } );
		const double friction = num( dig( probe, { "effectiveFootingFriction" } ) );
		context.expect( same( dig( probe, { "surfaceLiquid.primarySpeciesId" } ), 5 ) && same( dig( probe, { "surfaceLiquid.surfaceFlags" } ), 16 ) &&
							same( dig( probe, { "sensoryTrail.smellChemicalClass" } ), 5 ) && 0 < friction && friction < 0.8,
						"oil does not go to the bus as species 5 and flag 16, smell of class 5 and less grip: " + brief( probe ) );
		const Said said( refused );
		context.expect( said.says( "treacle", "sample.primarySpeciesId", "kLiquidSpeciesFreshWater" ) &&
							said.says( "treacle", "sample.surfaceFlags.kSurfFlagSticky", "is none of" ),
						"a liquid and a flag the engine has not are not said: " + said.all() );
		context.expect( said.says( "late", "atSec", "never happens" ) && said.has( "inward", "radiusCm" ) && said.says( "h16", "", "16 producers" ) &&
							said.size() == 5,
						"a deposit after the shot, a radius inward or a seventeenth source is not said, or more is: " + said.all() );
		const Json& layers = dig( refused, { "layers" } );
		context.expect( !dig( refused, { "things" } ).has( "treacle" ) && holds( dig( item( layers, 0 ), { "fault" } ), "they are velocityPressure" ) &&
							holds( dig( item( layers, 1 ), { "fault" } ), "it has temperatureK" ),
						"the liquid the engine has not is performed, or a layer of no port or no member is not said: " + brief( layers ) );
		const Json& cut = item( layers, 2 );
		context.expect( same( dig( cut, { "columns" } ), 128 ) && same( dig( cut, { "rows" } ), 3 ) && holds( dig( cut, { "cut" } ), "128 by 3" ) &&
							is( dig( cut, { "unit" } ), "" ),
						"a layer too fine is not cut to 128 by 3 and said: " + brief( cut ) );
		// With no ground on the stage the port says it has no answer, and that is no number and not a huge one.
		const Json& none = item( layers, 3 );
		const Json& noneGrids = listOf( dig( none, { "grids" } ) );
		bool more = false;
		for ( size_t index = 1; index < noneGrids.size(); ++index )
			more = more || truthy( noneGrids.items()[index] );
		context.expect( dig( none, { "least" } ).isNull() && only( listOf( item( noneGrids, 0 ) ).items(), Json() ) && !more,
						"the geometry with no ground answers with numbers: least " + brief( dig( none, { "least" } ) ) );
		// A time typed in tenths of a second is no exact float, and still lands on its own frame.
		std::string tenths;
		for ( int tenth = 1; tenth < 40; ++tenth )
			tenths += say( tenth > 1 ? ", " : "", R"json({"id": "t)json", tenth, R"json(", "kind": "fields.deposit", "name": "", "values": {"atSec": )json",
						   tenth / 10, ".", tenth % 10, "}}" );
		const Json landed = stage.perform( "{\"document\": {\"seconds\": 4, \"rate\": 30, \"items\": [" + tenths +
										   R"json(, {"id": "span", "kind": "fields.thermalPhase", "name": "", "values": {"fromSec": 0.7, "untilSec": 1.1}}]}})json" );
		std::string missed;
		size_t events = 0;
		for ( const Json& event : listOf( dig( landed, { "events" } ) ).items() ) {
			++events;
			const std::string thing = text( dig( event, { "thing" } ) );
			int64_t number = 0;
			const std::string_view digits = std::string_view( thing ).substr( std::min<size_t>( 1, thing.size() ) );
			const auto [end, code] = std::from_chars( digits.data(), digits.data() + digits.size(), number );
			if ( code != std::errc() || end != digits.data() + digits.size() )
				lacking( "an event of " + thing + ", which is no deposit made here" );
			if ( !same( dig( event, { "frame" } ), 3 * number ) )
				missed += say( missed.empty() ? "" : ", ", thing, " in frame ", dig( event, { "frame" } ) );
		}
		context.expect( missed.empty() && events == 39, say( events, " deposits of 39 happened, missing their frames: ", missed ) );
		const std::vector<int64_t> spanned = on( listOf( dig( landed, { "things", "span", "values", "weight" } ) ).items() );
		context.expect( spanned == range( 21, 34 ), "a source from 0.7 to 1.1 s holds in frames " + listed( spanned ) + "; wanted 21 to 33" );

		const std::string asked = "{\"document\":" + stage.document( "Brazier" ).line +
								  R"json(,"layers":[{"port": "thermalPhase", "member": "temperatureK"}, {"port": "geometrySdf", "member": "signedDistanceM", "heightCm": 100}]})json";
		const Shot told( stage.perform( asked ) );
		noFaults( context, told.told, "the Brazier" );
		context.expect( same( stage.perform( asked ), told.told ), "Brazier gave another answer" );
		const Json& ground = dig( item( dig( told.told, { "layers" } ), 0 ), { "groundCm" } );
		const bool listedGround = ground.isArray() && ground.size() == 32 * 32;
		const double low = listedGround ? least( ground ) : 0., high = listedGround ? most( ground ) : 0.;
		context.expect( listedGround && -41 < low && low < -25 && 5 < high && high < 11,
						say( "the layer lies on ground from ", low, " to ", high, " cm; wanted a list of 1024 from -41 to -25 at least and 5 to 11 at most" ) );
		// The geometry port itself is read on the level asked for: a metre up, the hollow is farther down.
		const Json& sdf = item( dig( told.told, { "layers" } ), 1 );
		context.expect( same( dig( sdf, { "groundCm" } ), 0 ) && is( dig( sdf, { "unit" } ), "m" ) && 1.25 < num( dig( sdf, { "most" } ) ) &&
							num( dig( sdf, { "most" } ) ) < 1.41 && 0.89 < num( dig( sdf, { "least" } ) ) && num( dig( sdf, { "least" } ) ) < 0.95,
						say( "the geometry a metre up is ", dig( sdf, { "least" } ), " to ", dig( sdf, { "most" } ), " ", dig( sdf, { "unit" } ),
							 "; wanted 0.89 to 0.95 and 1.25 to 1.41 m" ) );
		context.expect( same( item( told.through( "doorway", "geometrySdf.signedDistanceM" ), 0 ), 1.5 ) &&
							same( item( told.through( "doorway", "geometrySdf.valid" ), 0 ), 1 ) &&
							same( item( told.through( "fields", "geometrySdf.producerCount" ), 0 ), 1 ),
						"the doorway is not 1.5 m above the sculpted ground, or the terrain does not answer for the ground" );
		const Series fire = told.through( "fireside", "thermalPhase.temperatureK" );
		context.expect( most( fire ) == 420 && same( item( fire, 0 ), 293.15 ),
						say( "by the fire it is ", item( fire, 0 ), " K at first and ", most( fire ), " K at most; wanted 293.15 and 420" ) );
		const Series film = told.through( "slick", "surfaceLiquid.filmThicknessMm" ), grip = told.through( "slick", "effectiveFootingFriction" );
		context.expect( same( item( film, 89 ), 0 ) && same( item( film, 90 ), 0.6 ) && num( item( grip, 90 ) ) < num( item( grip, 89 ) ) &&
							same( item( grip, 89 ), 0.8 ),
						say( "the oil is ", item( film, 89 ), " then ", item( film, 90 ), " mm and the grip ", item( grip, 89 ), " then ", item( grip, 90 ) ) );
		std::set<std::pair<double, std::string>> moments;
		for ( const Json& event : told.events().items() )
			moments.insert( { num( dig( event, { "frame" } ) ), keyOf( dig( event, { "kind" } ) ) } );
		context.expect( same( item( told.through( "slick", "porousSubstrate.porosity01" ), 0 ), 0.12 ) &&
							same( item( told.through( "doorway", "velocityPressure.velX" ), 0 ), 0 ) &&
							moments == std::set<std::pair<double, std::string>>{ { 90., "deposit" }, { 150., "impulse" } },
						"the flagstones are not 0.12 porous, the doorway is not still, or the events are not a deposit at 90 and an impulse at 150: " +
							brief( dig( told.told, { "events" } ) ) );
		// The two events say what they are, so the timeline words them and knows no field event itself.
		const Json& sayings = dig( told.told, { "sayings" } );
		context.expect( sayings.has( "deposit" ) && sayings.has( "impulse" ) && is( dig( sayings, { "deposit", "sort" } ), "tell" ),
						"a deposit and an impulse do not say what they are: " + brief( sayings ) );
		bool worded = true;
		for ( const Json& event : told.events().items() )
			worded = worded && sayings.has( keyOf( dig( event, { "kind" } ) ) );
		context.expect( worded, "an event no system words: " + brief( dig( told.told, { "events" } ) ) );
		ok( context, [&] {
			return say( dig( told.told, { "frames" } ), " frames, 0 faults; the layer lies on ground from ", fixed( low, 0 ), " to ", fixed( high, 0 ),
						" cm, oil underfoot grips ", fixed( num( item( grip, 90 ) ), 2 ),
						" of 0.8, and a liquid the engine does not have, a deposit after the shot, a seventeenth source and a layer of no port are each said" );
		} );
	} );

	// What shape a number is in the world, said by the kind, so that it can be taken hold of in the picture.
	add( "shapes", [&]( InlineCheckContext& context ) {
		const Kinds& kinds = stage.kinds();
		const auto note = [&]( std::string_view kind, std::string_view name, std::string_view shape ) { return noteOf( kinds, kind, name, shape ); };
		for ( const char* zone : { "show.zone", "camera.zone", "light.zone" } ) {
			context.expect( same( note( zone, "radiusCm", "reach" ), lit( R"json([{"unit": "cm"}])json" ) ) &&
								same( note( zone, "featherMarginCm", "reach" ), lit( R"json([{"past": "radiusCm", "unit": "cm"}])json" ) ),
							say( zone, "'s radius and feather are not reaches in cm, the feather past the radius" ) );
			context.expect( same( note( zone, "halfExtentsOrEndCm", "size" ), lit( R"json([{"about": "rotation", "when": {"shape": ["Box"]}, "unit": "cm"}])json" ) ),
							say( zone, "'s half extents are not a box's size about its rotation" ) );
			context.expect( same( note( zone, "halfExtentsOrEndCm", "end" ), lit( R"json([{"when": {"shape": ["Capsule"]}, "unit": "cm"}])json" ) ) &&
								isTrue( note( zone, "rotation", "turn" ) ),
							say( zone, "'s half extents are not a capsule's end, or its rotation no turn" ) );
		}
		context.expect( same( note( "show.zone", "minAltitudeCm", "level" ), lit( R"json([{"unit": "cm"}])json" ) ) &&
							same( note( "show.landmark", "influenceRadiusCm", "reach" ), lit( R"json([{"unit": "cm"}])json" ) ),
						"a zone's least altitude is no level, or a landmark's influence no reach" );
		context.expect( same( note( "camera.rail", "knots[].lookAtHintCm", "aim" ), lit( R"json([{"unit": "cm"}])json" ) ) &&
							same( note( "camera.camera", "subjectHeightCm", "level" ), lit( R"json([{"from": "subject", "unit": "cm"}])json" ) ),
						"a knot's look-at is no aim, or a camera's subject height no level from the subject" );
		// One number is a ring in metres for one choice and a height in centimetres for another: the note says which.
		context.expect( is( dig( item( note( "camera.rule", "thresholdValue", "reach" ), 0 ), { "unit" } ), "m" ) &&
							same( dig( item( note( "camera.rule", "thresholdValue", "level" ), 0 ), { "when" } ), lit( R"json({"thresholdDomain": ["CameraAltitudeCm"]})json" ) ),
						"a camera rule's threshold is not a reach in metres and a level for altitude" );
		context.expect( same( note( "light.light", "baseSpotOuterConeDeg", "cone" ), lit( R"json([{"inner": "baseSpotInnerConeDeg", "about": "baseAimTargetCm", "unit": "deg"}])json" ) ),
						"a light's outer cone is not a cone about its aim with its inner cone" );
		context.expect( same( note( "people.path", "waypoints[].scanArcDeg", "cone" ), lit( R"json([{"whole": true, "about": "fixedYawRad", "unit": "deg"}])json" ) ) &&
							same( note( "people.actor", "yawRad", "aim" ), lit( R"json([{"unit": "rad"}])json" ) ),
						"a waypoint's scan is not a whole cone about its yaw, or an actor's yaw no aim" );
		context.expect( same( note( "people.rule", "conditions[].volume.halfConeAngleRad", "cone" ),
							  lit( R"json([{"from": "volume.centerCm", "about": "volume.forwardDir", "unit": "rad"}])json" ) ),
						"a condition's half cone is not a cone from the volume's middle about its forward" );
		context.expect( same( note( "world.object", "halfExtentsCm", "size" ), lit( R"json([{"about": "rotation", "by": "scale", "unit": "cm"}])json" ) ) &&
							same( note( "world.ground", "baseHeightCm", "level" ), lit( R"json([{"unit": "cm"}])json" ) ),
						"an object's half extents are no size by its scale, or the ground's height no level" );
		context.expect( same( note( "world.terrain", "depthCm", "level" ), lit( R"json([{"down": true, "from": "atCm", "unit": "cm"}])json" ) ) &&
							same( note( "world.terrain", "endCm", "end" ), lit( R"json([{"unit": "cm"}])json" ) ),
						"a stroke's depth is no level down from it, or its end no end" );
		context.expect( same( note( "figure.body", "yawRad", "aim" ), lit( R"json([{"unit": "rad"}])json" ) ), "a body's yaw is no aim" );
		// Every shape has a unit or is a direction, and goes by fields that are there.
		size_t shaped = 0;
		for ( const Json& kind : listOf( dig( kinds.told, { "kinds" } ) ).items() ) {
			const Fields known = fieldsOf( dig( kind, { "rules" } ) );
			for ( const auto& [name, rule] : known ) {
				const size_t split = name.rfind( "[]." );
				const std::string lead = split == std::string::npos || split == 0 ? std::string() : name.substr( 0, split ) + "[].";
				for ( const char* shape : { "reach", "cone", "size", "aim", "end", "level" } ) {
					const Json* notes = rule->find( std::string( "x-" ) + shape );
					if ( !notes )
						continue;
					for ( const Json& said : listOf( *notes ).items() ) {
						++shaped;
						const std::string place = say( keyOf( dig( kind, { "kind" } ) ), " ", name, " says ", brief( said ) );
						if ( !said.isObject() )
							lacking( place + ", which is no object" );
						context.expect( said.has( "unit" ) || is( dig( *rule, { "type" } ), "array" ), place + " with no unit" );
						for ( const char* part : { "from", "about", "past", "by", "inner", "outer", "beside" } )
							context.expect( !said.has( part ) || known.count( lead + text( dig( said, { part } ) ) ) != 0,
											say( place, ", and its ", part, " is no field" ) );
						bool there = true;
						for ( const auto& [other, choices] : said.at( "when" ).members() )
							there = there && known.count( lead + other ) != 0;
						context.expect( there, place + ", and goes by a field that is not there" );
					}
				}
			}
		}
		// What the engine holds a light to is found by asking it, for both of its kinds of light.
		const Fields rig = fieldsOf( kinds.rules( "light.light" ) );
		context.expect( same( dig( fieldOf( rig, "baseSpotInnerConeDeg" ), { "minimum" } ), 0.5 ) &&
							same( dig( fieldOf( rig, "baseSpotInnerConeDeg" ), { "maximum" } ), 89 ) &&
							same( dig( fieldOf( rig, "baseSoftboxWidthCm" ), { "minimum" } ), 1 ) && !fieldOf( rig, "baseSoftboxWidthCm" ).has( "maximum" ),
						"the engine does not hold a spot's inner cone to 0.5 to 89, or a softbox to 1 cm and no most" );
		context.expect( is( dig( fieldOf( rig, "baseAimTargetCm" ), { "x-recorded" } ), "aimTargetCm" ) &&
							same( dig( fieldOf( rig, "cranePivotCm" ), { "x-when" } ),
								  lit( R"json({"rigKind": ["CondorCraneBoomRig"], "craneAnchorToSubject": ["false"]})json" ) ),
						"the aim is not recorded as aimTargetCm, or the crane's pivot is not for a crane anchored to nothing" );
		// Every setting of one way a rig can move belongs to that way, the last of them as much as the first.
		const std::pair<const char*, const char*> ways[] = { { "searchlightPredictiveLeadSec", "SearchlightSweepRig" },
															 { "negativeFillAbsorption01", "GafferFlagOrBounceRig" },
															 { "scrimDistanceFraction01", "GafferFlagOrBounceRig" } };
		for ( const auto& [name, way] : ways )
			context.expect( same( dig( fieldOf( rig, name ), { "x-when" } ), Json::object().set( "rigKind", Json::array().push( way ) ) ),
							say( name, " is not for the ", way, " alone" ) );
		ok( context, [&] { return say( shaped, " of the kinds' numbers are shapes in the world, each with its unit and what it goes by" ); } );
	} );

	// What each kind is and the tone it is drawn in, in the few words Kind::looks lists.
	add( "looks", [&]( InlineCheckContext& context ) {
		const Kinds& kinds = stage.kinds();
		const std::set<std::string> sorts{ "spot", "region", "path", "moment", "cue", "rule", "curve", "mapping", "goal", "check", "clock", "signal",
										   "camera", "picture", "light", "person", "link", "body", "pose", "object", "ground", "weather", "water" };
		const std::set<std::string> tones{ "first", "second", "third", "fourth", "fifth", "solid", "glass", "quiet" };
		std::map<std::string, std::pair<Json, Json>> said;
		for ( const auto& [name, index] : kinds.by ) {
			const Json& kind = dig( kinds.told, { "kinds" } ).items()[index];
			if ( kind.has( "sort" ) )
				said[name] = { dig( kind, { "sort" } ), dig( kind, { "tone" } ) };
		}
		std::string odd;
		for ( const auto& [name, looks] : said )
			if ( !looks.first.isString() || !sorts.count( std::string( looks.first.string() ) ) || !looks.second.isString() ||
				 !tones.count( std::string( looks.second.string() ) ) )
				odd += say( odd.empty() ? "" : ", ", name, " ", looks.first, " ", looks.second );
		context.expect( odd.empty(), "kinds of a sort or a tone that is none: " + odd );
		const auto looksLike = [&]( std::string_view name, std::string_view sort, std::string_view tone ) {
			const auto found = said.find( std::string( name ) );
			if ( found == said.end() )
				lacking( say( name, " says no sort" ) );
			return is( found->second.first, sort ) && is( found->second.second, tone );
		};
		context.expect( looksLike( "show.zone", "region", "first" ) && looksLike( "camera.rail", "path", "second" ) &&
							looksLike( "people.actor", "person", "third" ) && looksLike( "light.studio_light", "light", "fourth" ),
						"a zone, a rail, an actor or a studio light does not look as it should" );
		for ( const char* owner : { "people", "figure", "try", "camera", "light" } ) {
			std::string plain;
			for ( const auto& [name, index] : kinds.by )
				if ( name.substr( 0, name.find( '.' ) ) == owner && !said.count( name ) )
					plain += ( plain.empty() ? "" : ", " ) + name;
			context.expect( plain.empty(), say( "of ", owner, ", these say no sort: ", plain ) );
		}
		context.expect( same( dig( kinds.kind( "light.light" ), { "shine" } ),
							  lit( R"json({"beam": "baseSpotOuterConeDeg", "colour": "resolvedLinearColorRgb", "strength": "intensityScalar"})json" ) ),
						"a light does not say what is its beam, colour and strength" );
		ok( context, [&] { return say( said.size(), " of ", kinds.by.size(), " kinds say what sort of thing they are, of ", sorts.size(), " sorts" ); } );
	} );

	// A light that is set by hand, built by the engine's LightStudio: one of each type, and what it made of them.
	add( "studio lights", [&]( InlineCheckContext& context ) {
		const Kinds& kinds = stage.kinds();
		const Fields light = fieldsOf( kinds.rules( "light.studio_light" ) );
		const Json& types = listOf( dig( fieldOf( light, "type" ), { "enum" } ) );
		bool every = true;
		for ( const char* each : { "Spot", "RectArea", "TubeArea", "PolygonArea", "SkyPortal", "BounceCard", "NegativeFillFlag" } )
			every = every && holds( types, each );
		context.expect( types.size() == 12 && every, "the types of light are " + brief( types ) );
		// The bits of the engine's one number of switches are switches, by the engine's names for them.
		context.expect( !light.count( "flags" ) && same( fieldOf( light, "castShadows" ), lit( R"json({"type": "boolean", "default": true})json" ) ) &&
							isFalse( dig( fieldOf( light, "twoSided" ), { "default" } ) ) && !light.count( "hasIlluminantSpd" ),
						"a studio light offers its packed flags, or its switches are not the engine's" );
		context.expect( same( dig( fieldOf( light, "outerConeDeg" ), { "minimum" } ), 1 ) && same( dig( fieldOf( light, "outerConeDeg" ), { "maximum" } ), 89.5 ) &&
							same( dig( fieldOf( light, "goboFovDeg" ), { "minimum" } ), 5 ) && same( dig( fieldOf( light, "goboFovDeg" ), { "maximum" } ), 150 ) &&
							same( dig( fieldOf( light, "radiusCm" ), { "minimum" } ), 0.25 ),
						"the engine's limits on a cone, a gobo or a radius are not what it holds a light to" );
		Json abouts = Json::array();
		for ( const Json& how : listOf( dig( fieldOf( light, "radiusCm" ), { "x-reach" } ) ).items() )
			abouts.push( how.at( "about" ) );
		context.expect( same( abouts, lit( R"json([null, "direction", "tubeEndBCm"])json" ) ) &&
							is( dig( item( dig( fieldOf( light, "widthCm" ), { "x-size" } ), 0 ), { "across" } ), "tangentDir" ),
						"a light's radius reaches about " + brief( abouts ) + ", or its width is not across its tangent" );

		Json items = lit( oneLine( R"json([
			{"id": "track", "kind": "camera.rail", "name": "", "values": {"knots": [{"positionCm": [-400, 0, 150]}, {"positionCm": [-300, 0, 150]}]}},
			{"id": "eye", "kind": "camera.camera", "name": "", "values": {"rail": "track", "subject": "walker"}},
			{"id": "way", "kind": "people.path", "name": "", "values": {"mode": "LinearOneShot", "waypoints": [{"posCm": [0, 0, 0]}, {"posCm": [300, 0, 0]}]}},
			{"id": "walker", "kind": "people.actor", "name": "", "values": {"posCm": [0, 0, 0], "initialPathHash": "way"}},
			{"id": "lamp", "kind": "light.studio_light", "name": "", "values": {"type": "Point", "positionCm": [0, 0, 200], "unit": "kPhotometricCandela", "photometricValue": 400, "flicker": "kFlickerCandleDraft"}},
			{"id": "spot", "kind": "light.studio_light", "name": "", "values": {"type": "Spot", "positionCm": [100, 0, 300], "direction": [0, 0, -2], "innerConeDeg": 30, "outerConeDeg": 20}},
			{"id": "panel", "kind": "light.studio_light", "name": "", "values": {"type": "RectArea", "positionCm": [0, -300, 200], "direction": [0, 1, 0], "widthCm": 100, "heightCm": 50, "unit": "kPhotometricLumens", "photometricValue": 1000, "twoSided": true}},
			{"id": "tube", "kind": "light.studio_light", "name": "", "values": {"type": "TubeArea", "positionCm": [-170, 130, 210], "tubeEndBCm": [-170, 230, 210], "radiusCm": 0.01}},
			{"id": "face", "kind": "light.studio_light", "name": "", "values": {"type": "PolygonArea", "polygonVerts": [[0, 0, 100], [100, 0, 100], [100, 100, 100], [0, 100, 100]]}},
			{"id": "off", "kind": "light.studio_light", "name": "", "values": {"type": "RectArea", "enabled": false}},
			{"id": "flag", "kind": "light.studio_light", "name": "", "values": {"type": "NegativeFillFlag"}}
		])json" ) );
		const Json corners = lit( "[[0, 0, 100], [100, 0, 100], [100, 100, 100], [0, 100, 100]]" );
		for ( const Json& each : types.items() ) {
			Json values = Json::object().set( "type", each );
			if ( is( each, "PolygonArea" ) )
				values.set( "polygonVerts", corners );
			items.push( Json::object()
							.set( "id", "every " + text( each ) )
							.set( "kind", "light.studio_light" )
							.set( "name", "" )
							.set( "values", std::move( values ) ) );
		}
		const std::string rigged = "{\"document\":" + Json::object().set( "seconds", 2 ).set( "rate", 30 ).set( "items", items ).text() + "}";
		const Json shone = stage.perform( rigged );
		noFaults( context, shone, "the studio lights" );
		bool studio = false;
		for ( const Json& each : listOf( dig( shone, { "systems" } ) ).items() )
			studio = studio || is( dig( each, { "name" } ), "StudioLights" );
		context.expect( same( stage.perform( rigged ), shone ) && studio, "the lights gave another answer, or the LightStudio did not run" );
		const auto made = [&]( std::string_view thing, std::string_view name ) -> const Json& {
			return dig( shone, { "things", thing, "values" } ).at( name );
		};
		const auto three = [&]( std::string_view thing, std::string_view name ) {
			Json out = Json::array();
			for ( const char* axis : { ".x", ".y", ".z" } )
				out.push( made( thing, std::string( name ) + axis ) );
			return out;
		};
		std::string dark;
		for ( const Json& each : types.items() ) {
			const std::string id = "every " + text( each );
			if ( !holds( dig( shone, { "things", id, "texts" } ), "illuminant" ) || !( num( made( id, "resolvedLinearColorRgb.x" ) ) > 0 ) )
				dark += ( dark.empty() ? "" : ", " ) + id;
		}
		context.expect( dark.empty(), "built with no illuminant or no colour: " + dark );
		// The engine's own builder holds each to what a light can have: the way is made one long, the outer angle is
		// kept outside the inner, a tube has some thickness.
		context.expect( same( three( "spot", "direction" ), lit( "[0, 0, -1]" ) ) && same( made( "spot", "innerConeDeg" ), 30 ) &&
							same( made( "spot", "outerConeDeg" ), 30.5 ) && same( made( "tube", "radiusCm" ), 0.25 ),
						say( "the spot points ", brief( three( "spot", "direction" ) ), " with cones ", made( "spot", "innerConeDeg" ), " and ",
							 made( "spot", "outerConeDeg" ), ", the tube ", made( "tube", "radiusCm" ), " cm thick" ) );
		Json closed = corners;
		closed.push( item( corners, 0 ) );
		context.expect( same( three( "tube", "direction" ), lit( "[0, 1, 0]" ) ) && same( three( "face", "positionCm" ), lit( "[50, 50, 100]" ) ) &&
							same( dig( item( dig( shone, { "things", "face", "shapes" } ), 0 ), { "points" } ), closed ),
						"the tube does not run along y, or the polygon does not stand at its middle drawn round its corners" );
		// A thousand lumens over half a square metre, by Lambert's law, and the way the engine lays the panel.
		const double nits = num( made( "panel", "luminanceNits" ) );
		context.expect( std::fabs( nits - 1000 / ( std::numbers::pi * 0.5 ) ) < 0.01 && same( made( "panel", "areaM2" ), 0.5 ) && made( "panel", "twoSided" ).isNull(),
						say( "the panel is ", nits, " nits over ", made( "panel", "areaM2" ), " m²; wanted 636.62 over 0.5" ) );
		context.expect( same( three( "panel", "tangentDir" ), lit( "[-1, 0, 0]" ) ) && same( three( "panel", "bitangentDir" ), lit( "[0, 0, 1]" ) ),
						"the panel is laid " + brief( three( "panel", "tangentDir" ) ) + " by " + brief( three( "panel", "bitangentDir" ) ) );
		// What reaches whoever the shot attends to falls with the square of how far they have walked from under the lamp.
		const Json& walked = made( "walker", "positionCm.x" );
		const Json& lux = made( "lamp", "subjectLux" );
		for ( const int frame : { 1, 30, 59 } ) {
			const double reached = num( item( lux, frame ) ), away = num( item( walked, frame ) );
			const double lambert = 400 / ( std::pow( away / 100, 2. ) + 4 );
			context.expect( std::fabs( reached - lambert ) < 0.01, say( "in frame ", frame, " the walker at ", away, " cm has ", reached, " lux; wanted ", lambert ) );
		}
		const Json& flicker = made( "lamp", "flickerScale" );
		context.expect( most( flicker ) > least( flicker ) && same( made( "spot", "flickerScale" ), 1 ), "the candle does not flicker, or the spot does" );
		// One that is switched off and one that takes light away give none, and both still stand where they were put.
		context.expect( made( "off", "subjectLux" ).isNull() && made( "flag", "subjectLux" ).isNull() && same( three( "off", "tangentDir" ), lit( "[0, 1, 0]" ) ),
						"a light switched off or a flag gives light, or the one switched off is not laid down" );
		const Json wrong = stage.perform( oneLine( R"json({"document": {"seconds": 1, "rate": 30, "items": [
			{"id": "thin", "kind": "light.studio_light", "name": "", "values": {"type": "PolygonArea", "polygonVerts": [[0, 0, 100], [100, 0, 100]]}},
			{"id": "odd", "kind": "light.studio_light", "name": "", "values": {"castShadows": 3}},
			{"id": "laser", "kind": "light.studio_light", "name": "", "values": {"type": "Laser"}},
			{"id": "plain", "kind": "light.studio_light", "name": "", "values": {"type": "Point"}}
		]}})json" ) );
		const Said refused( wrong );
		context.expect( refused.says( "thin", "polygonVerts", "three corners" ) && refused.says( "odd", "castShadows", "switch" ) &&
							refused.says( "laser", "type", "RectArea" ) && refused.size() == 3,
						"a polygon of two corners, a switch of 3 or a laser is not said, or more is: " + refused.all() );
		const Json& things = dig( wrong, { "things" } );
		context.expect( things.has( "plain" ) && !things.has( "thin" ) && !things.has( "odd" ) && !things.has( "laser" ),
						"the lights refused are performed, or the plain one is not: " + names( things ) );
		ok( context, [&] {
			return say( "one of each of ", types.size(), " types built by the engine's LightStudio; 1000 lm over half a square metre is ",
						fixed( nits, 1 ), " nits, and the walker has ", fixed( num( item( lux, 1 ) ), 0 ), " lux, then ", fixed( num( item( lux, 59 ) ), 0 ) );
		} );
	} );

	// Modern Cinema, Gaffer/DI, Autonomous Editorial, Predictive MPC/STL/Intent, Frontier Weather/Hydrology/48-Mode
	// Decay, and Virtual Production LiveLink kinds.
	add( "modern stage kinds", [&]( InlineCheckContext& context ) {
		const Kinds& kinds = stage.kinds();
		const char* const modern[] = { "lens.wave_optics", "sensor.photochem", "gaffer.rig", "gaffer.negative_fill", "di.power_window",
									   "director.editorial", "show.mpc_goal", "show.stl_spec", "show.intent", "world.weather_front",
									   "world.hydrology", "world.decay_zone", "vp.livelink" };
		for ( const char* needed : modern )
			context.expect( kinds.has( needed ), say( "no kind ", needed ) );
		context.expect( holds( dig( kinds.rules( "lens.wave_optics" ), { "properties", "coatingPreset", "enum" } ), "SuperMultiCoat" ), "no SuperMultiCoat lens coating" );
		context.expect( holds( dig( kinds.rules( "sensor.photochem" ), { "properties", "stockId", "enum" } ), "Kodak5219_500T" ), "no Kodak5219_500T stock" );
		for ( const char* preset : { "Rembrandt", "Chiaroscuro", "Butterfly", "HighKey" } )
			context.expect( holds( dig( kinds.rules( "gaffer.rig" ), { "properties", "portraitPreset", "enum" } ), preset ), say( "no ", preset, " portrait preset" ) );
		for ( const char* intent : { "NoirClimax", "PastoralDawn", "SuperstormDread" } )
			context.expect( holds( dig( kinds.rules( "show.intent" ), { "properties", "intentName", "enum" } ), intent ), say( "no ", intent, " intent" ) );
		ok( context, [&] { return say( "all ", std::size( modern ), " cinema, weather/world, predictive, and VP kinds described cleanly" ); } );
	} );

	// The StormyCinema showcase, combining all the modern kinds in one shot.
	add( "StormyCinema", [&]( InlineCheckContext& context ) {
		const std::string params = "{\"document\":" + stage.document( "StormyCinema" ).line + "}";
		const Shot st( stage.perform( params ) );
		noFaults( context, st.told, "StormyCinema" );
		context.expect( same( stage.perform( params ), st.told ), "StormyCinema gave a non-deterministic result" );
		const auto series = [&]( std::string_view thing, std::string_view name ) { return st.through( thing, name ); };
		const auto at = [&]( std::string_view thing, std::string_view name, double seconds ) { return st.seriesAt( thing, name, seconds ); };
		const auto saw = [&]( std::string_view kind, std::string_view thing, std::string_view words ) {
			for ( const Json& event : st.events().items() )
				if ( is( dig( event, { "kind" } ), kind ) && is( dig( event, { "thing" } ), thing ) && ( words.empty() || is( event.at( "text" ), words ) ) )
					return true;
			return false;
		};
		// Wave-optics lens and photochemical sensor telemetry.
		context.expect( at( "lens", "focusDistanceM", 0 ) > at( "lens", "focusDistanceM", 7.9 ),
						say( "the lens focuses at ", at( "lens", "focusDistanceM", 0 ), " m and then ", at( "lens", "focusDistanceM", 7.9 ), "; wanted it to close in" ) );
		context.expect( most( series( "lens", "bokehCocMm" ) ) > 0 && at( "lens", "diffractionSpikes", 0 ) == 18,
						say( "no bokeh, or ", at( "lens", "diffractionSpikes", 0 ), " diffraction spikes; wanted 18" ) );
		const double mtf10 = at( "lens", "mtf10LpMm", 0 ), mtf30 = at( "lens", "mtf30LpMm", 0 ), mtf50 = at( "lens", "mtf50LpMm", 0 );
		context.expect( mtf10 > mtf30 && mtf30 > mtf50 && mtf50 > 0, say( "the MTF at 10, 30 and 50 lp/mm is ", mtf10, ", ", mtf30, ", ", mtf50 ) );
		context.expect( most( series( "lens", "contaminationBlurPx" ) ) > 0, "the lens shows no contamination blur" );
		context.expect( least( series( "stock", "dynamicRangeStops" ) ) > 8 && most( series( "stock", "grainRmsSigma" ) ) > 0,
						say( "the stock holds ", least( series( "stock", "dynamicRangeStops" ) ), " stops at least, or has no grain" ) );
		const double rolloff = at( "stock", "highlightRolloff01", 4 );
		context.expect( 0 < rolloff && rolloff < 2, say( "the highlight rolloff is ", rolloff ) );
		context.expect( distinct( series( "stock", "gateWeavePx.x" ) ) > 5, say( "the gate weaves through ", distinct( series( "stock", "gateWeavePx.x" ) ), " places" ) );
		// Master gaffer rig, negative-fill occlusion, and DI power window.
		context.expect( least( series( "gaffer", "achievedKeyLux" ) ) > 0 && least( series( "gaffer", "achievedFillLux" ) ) > 0, "the key or the fill goes dark" );
		context.expect( at( "gaffer", "achievedKeyToFillRatio", 4 ) > 1.5, say( "the key is ", at( "gaffer", "achievedKeyToFillRatio", 4 ), " times the fill" ) );
		context.expect( at( "gaffer", "achievedKeyLux", 0 ) > at( "gaffer", "achievedKeyLux", 7.9 ),
						say( "the key is ", at( "gaffer", "achievedKeyLux", 0 ), " lux and then ", at( "gaffer", "achievedKeyLux", 7.9 ) ) );
		context.expect( least( series( "floppy", "fillOcclusion01" ) ) > 0.05, "the floppy takes away too little fill" );
		context.expect( least( series( "floppy", "contrastGainRatio" ) ) > 1.0, "the floppy gains no contrast" );
		context.expect( at( "floppy", "deepenedContrastRatio", 4 ) > at( "floppy", "baseContrastRatio", 4 ), "the floppy does not deepen the contrast" );
		context.expect( at( "grade", "windowMask01", 4 ) > 0.99 && at( "grade", "ireDelta", 4 ) > 0,
						say( "the power window is ", at( "grade", "windowMask01", 4 ), " and lifts ", at( "grade", "ireDelta", 4 ), " IRE" ) );
		// Autonomous multi-cam editorial director.
		context.expect( most( series( "director", "cameraCutIndex" ) ) >= 1, "the director never cuts" );
		context.expect( least( series( "director", "compliant180" ) ) == 1, "the director crosses the line" );
		context.expect( most( series( "director", "salience01" ) ) > 0.5, "nothing is salient to the director" );
		context.expect( saw( "cut", "director", "" ), "no cut by the director among the events" );
		// Directing by intent, MPC pre-adaptation, and STL quantitative robustness.
		context.expect( saw( "intent", "mood", "SuperstormDread" ), "no SuperstormDread intent among the events" );
		context.expect( at( "mood", "bindingCount", 0 ) >= 8 && at( "mood", "valid", 0 ) == 1,
						say( "the intent binds ", at( "mood", "bindingCount", 0 ), " values, valid ", at( "mood", "valid", 0 ) ) );
		context.expect( at( "mood", "CameraExposureBiasEv", 0 ) == 0 && at( "mood", "CameraExposureBiasEv", 4 ) < -0.8,
						say( "the exposure goes from ", at( "mood", "CameraExposureBiasEv", 0 ), " to ", at( "mood", "CameraExposureBiasEv", 4 ), " EV" ) );
		context.expect( at( "mood", "LightingCctKelvin", 0 ) == 5600 && at( "mood", "LightingCctKelvin", 4 ) > 6800,
						say( "the light goes from ", at( "mood", "LightingCctKelvin", 0 ), " to ", at( "mood", "LightingCctKelvin", 4 ), " K" ) );
		context.expect( at( "mpc", "value", 0 ) > 0.95 && at( "mpc", "value", 1.8 ) < 0.99,
						say( "the MPC goal is ", at( "mpc", "value", 0 ), " and then ", at( "mpc", "value", 1.8 ), " before its start" ) );
		context.expect( std::fabs( at( "mpc", "value", 7.9 ) - 0.65 ) < 0.08 && most( series( "mpc", "peakOvershoot" ) ) < 0.15,
						say( "the MPC settles to ", at( "mpc", "value", 7.9 ), " overshooting ", most( series( "mpc", "peakOvershoot" ) ) ) );
		context.expect( least( series( "guard_ev", "robustness" ) ) > 0 && most( series( "guard_ev", "violated" ) ) == 0, "the exposure corridor is violated" );
		// Frontier weather front, hydrology channel, and 48-mode physical decay zone.
		context.expect( least( series( "storm", "ablWindSpeedMps" ) ) > 0 && least( series( "storm", "fogExtinctionPerM" ) ) > 0, "the storm has no wind or no fog" );
		const double visibility = at( "storm", "visibilityM", 4 );
		context.expect( 0 < visibility && visibility < 100000 && most( series( "storm", "shelter01" ) ) > 0,
						say( "the storm's visibility is ", visibility, " m, or nothing shelters from it" ) );
		context.expect( least( series( "channel", "waterDepthM" ) ) > 0 && least( series( "channel", "flowSpeedMps" ) ) > 0, "the channel runs dry or still" );
		context.expect( least( series( "bulkhead", "decayDepthMm" ) ) > 0 && least( series( "bulkhead", "roughnessShift" ) ) > 0, "the bulkhead does not decay" );
		context.expect( least( series( "bulkhead", "structuralKt" ) ) > 1.0 && truthy( dig( st.told, { "things", "bulkhead", "texts", "mechanism" } ) ),
						"the bulkhead concentrates no stress, or names no mechanism" );
		// Virtual production: SMPTE 12M timecode and the sACN DMX512 dimmer bridge.
		const Series timecode = series( "livelink", "smpteFrameNumber" );
		bool rising = true;
		for ( size_t frame = 1; frame < timecode.size(); ++frame )
			rising = rising && num( timecode[frame] ) >= num( timecode[frame - 1] );
		context.expect( num( item( timecode, -1 ) ) - num( item( timecode, 0 ) ) > 200 && rising,
						say( "the timecode runs from frame ", item( timecode, 0 ), " to ", item( timecode, -1 ), rising ? "" : ", not always forward" ) );
		context.expect( least( series( "livelink", "sacnPacketBytes" ) ) > 100, "an sACN packet of 100 bytes or fewer" );
		context.expect( at( "livelink", "dmxKeyDimmerCh", 0 ) > 240 && at( "livelink", "dmxKeyDimmerCh", 7.9 ) < 180,
						say( "the DMX key goes from ", at( "livelink", "dmxKeyDimmerCh", 0 ), " to ", at( "livelink", "dmxKeyDimmerCh", 7.9 ) ) );
		context.expect( text( dig( st.told, { "things", "livelink", "texts", "startTimecode" } ) ).starts_with( "01:00:00;" ),
						"the timecode starts at " + text( dig( st.told, { "things", "livelink", "texts", "startTimecode" } ) ) );
		ok( context, [&] {
			return say( dig( st.told, { "frames" } ), " frames, 0 faults; ", fixed( most( series( "director", "cameraCutIndex" ) ), 0 ),
						" 180-deg-compliant cuts, MPC settled to ", fixed( at( "mpc", "value", 7.9 ), 2 ), ", DMX key ",
						fixed( at( "livelink", "dmxKeyDimmerCh", 0 ), 0 ), "->", fixed( at( "livelink", "dmxKeyDimmerCh", 7.9 ), 0 ) );
		} );
	} );

	// A deliberate STL corridor violation: it must raise an stl_violation event and a fault.
	add( "STL robustness monitor", [&]( InlineCheckContext& context ) {
		const Json bad = stage.perform( oneLine( R"json({"document": {"seconds": 3, "rate": 30, "items": [
			{"id": "push_ev", "kind": "show.lane", "name": "", "values": {
				"targetParam": "CameraExposureBiasEv",
				"keys": [{"domain": 0, "value": 0.0}, {"domain": 1.5, "value": 3.0}, {"domain": 3.0, "value": 3.0}]}},
			{"id": "ev_spec", "kind": "show.stl_spec", "name": "", "values": {
				"signalParam": "CameraExposureBiasEv", "lowerBound": -1.0, "upperBound": 1.0, "dwellSec": 0.0}}
		]}})json" ) );
		const Said faults( bad );
		context.expect( faults.has( "ev_spec", "signalParam" ) && faults.says( "ev_spec", "signalParam", "STL" ),
						"the corridor violation is not said as STL: " + faults.all() );
		bool event = false;
		for ( const Json& each : listOf( dig( bad, { "events" } ) ).items() )
			event = event || ( is( dig( each, { "kind" } ), "stl_violation" ) && is( dig( each, { "thing" } ), "ev_spec" ) );
		context.expect( event, "no stl_violation of ev_spec among the events: " + brief( dig( bad, { "events" } ) ) );
		context.expect( least( dig( bad, { "things", "ev_spec", "values", "robustness" } ) ) < 0, "the robustness never goes below nought" );
		ok( context, "flags corridor violation with event and fault" );
	} );

	// Deliberate WCAG 2.3.1 / ITU-R BT.1702 violations: a flash above 3 Hz, a strobe above 3 Hz with reduced motion
	// asked for, and a camera roll and lens warp in one frame with reduced motion off.
	add( "WCAG 2.3.1 / ITU-R BT.1702 safety audit", [&]( InlineCheckContext& context ) {
		std::string keys;
		for ( int i = 0; i < 21; ++i )
			keys += say( i ? ", " : "", R"json({"domain": )json", i / 10, ".", i % 10, R"json(, "value": )json", i % 2 ? "1.0" : "0.0", "}" );
		const Json flash = stage.perform( oneLine( R"json({"document": {"seconds": 2, "rate": 30, "items": [
			{"id": "flasher", "kind": "light.light", "name": "Unsafe Flasher", "values": {
				"rigKind": "StaticFixture", "emitterTech": "LedSolidState", "groupId": "Key",
				"baseLuminousFluxLm": 8000, "baseIntensityScalar": 1.0}},
			{"id": "flash_lane", "kind": "light.lane", "name": "", "values": {
				"targetRigId": "flasher", "param": "IntensityScalar", "driver": "ElapsedTimeSec",
				"interp": "Step", "keys": [)json" ) + keys + "]}}]}}" );
		const Said flashed( flash );
		context.expect( flashed.has( "flasher", "safety.wcag_flash" ) && flashed.says( "flasher", "safety.wcag_flash", "WCAG 2.3.1" ),
						"a flash above 3 Hz is not said as WCAG 2.3.1: " + flashed.all() );
		bool flashEvent = false;
		for ( const Json& each : listOf( dig( flash, { "events" } ) ).items() )
			flashEvent = flashEvent || ( is( dig( each, { "kind" } ), "safety" ) && is( dig( each, { "thing" } ), "flasher" ) && is( each.at( "text" ), "wcag_flash" ) );
		context.expect( flashEvent, "no wcag_flash safety event of the flasher: " + brief( dig( flash, { "events" } ) ) );

		const Json comfort = stage.perform( oneLine( R"json({"document": {"seconds": 2, "rate": 30, "items": [
			{"id": "safety_rm", "kind": "show.safety", "name": "", "values": {"reducedMotionEnabled": 1}},
			{"id": "strober", "kind": "light.light", "name": "Fast Strobe", "values": {
				"rigKind": "StaticFixture", "emitterTech": "LedSolidState"}},
			{"id": "strobe_lane", "kind": "light.lane", "name": "", "values": {
				"targetRigId": "strober", "param": "StrobeRateHz", "driver": "ElapsedTimeSec",
				"keys": [{"domain": 0, "value": 8.0}, {"domain": 2, "value": 8.0}]}},
			{"id": "srail", "kind": "camera.rail", "name": "", "values": {"knots": [
				{"positionCm": [0, 0, 150]}, {"positionCm": [300, 0, 150]}]}},
			{"id": "shaky", "kind": "camera.camera", "name": "", "values": {"rail": "srail", "speedCmPerSec": 100}},
			{"id": "roll_lane", "kind": "camera.lane", "name": "", "values": {
				"camera": "shaky", "param": "DutchRollDeg", "driverDomain": "ElapsedTimeSec",
				"keys": [{"domain": 0, "value": 0}, {"domain": 1, "value": 12}, {"domain": 2, "value": 12}]}},
			{"id": "fov_lane", "kind": "camera.lane", "name": "", "values": {
				"camera": "shaky", "param": "FocalLengthMm", "driverDomain": "ElapsedTimeSec",
				"keys": [{"domain": 0, "value": 24}, {"domain": 1, "value": 70}, {"domain": 2, "value": 70}]}}
		]}})json" ) );
		const Said uneasy( comfort );
		context.expect( uneasy.has( "strober", "safety.strobe_rate" ), "a strobe above 3 Hz is not said: " + uneasy.all() );
		context.expect( uneasy.has( "shaky", "safety.camera_roll" ), "a roll with reduced motion asked for is not said: " + uneasy.all() );
		context.expect( uneasy.has( "shaky", "safety.fov_warp" ), "a lens warp with reduced motion asked for is not said: " + uneasy.all() );
		bool strobeEvent = false, shakyEvent = false;
		for ( const Json& each : listOf( dig( comfort, { "events" } ) ).items() ) {
			strobeEvent = strobeEvent || ( is( dig( each, { "kind" } ), "safety" ) && is( dig( each, { "thing" } ), "strober" ) );
			shakyEvent = shakyEvent || ( is( dig( each, { "kind" } ), "safety" ) && is( dig( each, { "thing" } ), "shaky" ) );
		}
		context.expect( strobeEvent, "no safety event of the strobe" );
		context.expect( shakyEvent, "no safety event of the camera" );

		const Json snap = stage.perform( oneLine( R"json({"document": {"seconds": 2, "rate": 30, "items": [
			{"id": "srail2", "kind": "camera.rail", "name": "", "values": {"knots": [
				{"positionCm": [0, 0, 150]}, {"positionCm": [300, 0, 150]}]}},
			{"id": "snapcam", "kind": "camera.camera", "name": "", "values": {"rail": "srail2", "speedCmPerSec": 100}},
			{"id": "roll_snap", "kind": "camera.lane", "name": "", "values": {
				"camera": "snapcam", "param": "DutchRollDeg", "driverDomain": "ElapsedTimeSec",
				"keys": [{"domain": 0, "value": 0}, {"domain": 0.96, "value": 0}, {"domain": 1.0, "value": 25}, {"domain": 2, "value": 25}]}},
			{"id": "fov_snap", "kind": "camera.lane", "name": "", "values": {
				"camera": "snapcam", "param": "FocalLengthMm", "driverDomain": "ElapsedTimeSec",
				"keys": [{"domain": 0, "value": 24}, {"domain": 0.96, "value": 24}, {"domain": 1.0, "value": 70}, {"domain": 2, "value": 70}]}}
		]}})json" ) );
		const Said snapped( snap );
		context.expect( snapped.has( "snapcam", "safety.camera_roll" ) && snapped.has( "snapcam", "safety.fov_warp" ),
						"a roll and a lens warp in one frame are not said: " + snapped.all() );
		ok( context, "flags >3 Hz flash, >3 Hz strobe, reduced-motion, and single-frame roll/FOV spikes" );
	} );

	add( "modern kind validation", [&]( InlineCheckContext& context ) {
		const Said faults( stage.perform( oneLine( R"json({"document": {"seconds": 1, "rate": 30, "items": [
			{"id": "bad_decay", "kind": "world.decay_zone", "name": "", "values": {"mechanismId": 99}},
			{"id": "bad_vp", "kind": "vp.livelink", "name": "", "values": {"sacnUniverse": 0}},
			{"id": "bad_intent", "kind": "show.intent", "name": "", "values": {"intentName": "NotARealIntent"}}
		]}})json" ) ) );
		context.expect( faults.has( "bad_decay", "mechanismId" ) && faults.has( "bad_vp", "sacnUniverse" ) && faults.has( "bad_intent", "intentName" ),
						"a mechanism, an sACN universe or an intent that is none is not said: " + faults.all() );
		ok( context, "rejects invalid mechanismId, sACN universe, and intentName" );
	} );

	// The original ends its host with stage.quit and waits five seconds for it to go.
	add( "quits", [&]( InlineCheckContext& context ) {
		if ( stage.pid() <= 0 || ended( stage.pid() ) )
			context.fail( say( "rpc.hello gave pid ", stage.pid(), ", which is no running host, so its end cannot be seen" ) );
		(void)stage.ask( "stage.quit" );
		if ( !context.failures.empty() )
			return;
		const auto until = std::chrono::steady_clock::now() + std::chrono::seconds( 5 );
		while ( !ended( stage.pid() ) && std::chrono::steady_clock::now() < until )
			std::this_thread::sleep_for( std::chrono::milliseconds( 20 ) );
		context.expect( ended( stage.pid() ), "the host had not ended five seconds after stage.quit" );
	} );

	// A helper keeps the settings it read and the kinds described by them, and makes both again when a file
	// changes: an override that is put there, changed, broken, put right and taken away is seen at once each time.
	add( "settings", [&]( InlineCheckContext& context ) {
		const std::filesystem::path folder = temporaryFolder( "orra-override-" );
		const Removed removed{ folder };
		const std::filesystem::path file =
			folder / "Engine" / "Cinematics" / "CinemaFrontier" / "autonomous_director_and_multi_cam_editorial_config.json";
		(void)std::filesystem::create_directories( file.parent_path() );
		Helper host;
		std::string why;
		if ( !host.start( where, { { "ORRA_CONFIG_OVERRIDES", folder.string() } }, &why ) )
			return context.fail( "the second host did not start: " + why );
		const auto ask = [&]( std::string_view method, const std::string& params ) { return answer( host.call( method, params ), method ); };
		(void)answer( host.hello( "stage-check" ), "rpc.hello" );
		// The least angle of a cut, as the kind starts it, and whether the settings were refused.
		const auto angle = [&] {
			const Json kinds = ask( "stage.kinds", "{}" );
			const Json* rules = nullptr;
			for ( const Json& kind : listOf( dig( kinds, { "kinds" } ) ).items() )
				if ( is( dig( kind, { "kind" } ), "director.editorial" ) ) {
					rules = &dig( kind, { "rules" } );
					break;
				}
			if ( !rules )
				lacking( "no kind director.editorial" );
			return std::pair<Json, bool>{ dig( *rules, { "properties", "minCutAngleDeg", "default" } ), truthy( dig( kinds, { "faults" } ) ) };
		};
		// Written beside and renamed, as an editor does it, with a time of its own.
		const auto write = [&]( std::string_view written ) {
			const std::filesystem::path next = file.string() + ".next";
			std::ofstream out( next, std::ios::binary | std::ios::trunc );
			out << written;
			out.close();
			if ( !out )
				lacking( "cannot write " + next.string() );
			std::filesystem::rename( next, file );
		};
		const std::string empty = R"json({"document": {"seconds": 1, "rate": 30, "items": []}})json";
		const auto usual = angle();
		write( R"json({"film_grammar": {"min_cut_angle_deg": 41}})json" );
		const auto added = angle();
		write( R"json({"film_grammar": {"min_cut_angle_deg": 42.5}})json" );
		const auto changed = angle();
		const Json before = ask( "stage.perform", empty );
		write( R"json({"film_grammar": {"min_cut_angle_deg": )json" );
		const auto broken = angle();
		const Json said = dig( ask( "stage.perform", empty ), { "faults" } );
		write( R"json({"film_grammar": {"min_cut_angle_deg": 35}})json" );
		const auto mended = angle();
		(void)std::filesystem::remove( file );
		const auto gone = angle();
		const auto was = []( const std::pair<Json, bool>& found, const Json& wanted ) { return same( found.first, wanted ) && !found.second; };
		const auto told = []( const std::pair<Json, bool>& found ) { return say( found.first, found.second ? " refused" : "" ); };
		context.expect( was( usual, 30 ) && was( added, 41 ) && was( changed, 42.5 ),
						"the least cut angle is " + told( usual ) + ", then " + told( added ) + ", then " + told( changed ) + "; wanted 30, 41, 42.5" );
		bool named = false;
		for ( const Json& fault : listOf( said ).items() )
			named = named || holds( dig( fault, { "path" } ), "AutonomousDirector" ) || holds( dig( fault, { "message" } ), "AutonomousDirector" );
		context.expect( broken.second && named, "the broken settings are not refused and said: " + told( broken ) + "; " + brief( said ) );
		context.expect( was( mended, 35 ) && same( gone.first, usual.first ) && gone.second == usual.second,
						"put right the angle is " + told( mended ) + " and taken away " + told( gone ) + "; wanted 35 and the usual" );
		context.expect( !truthy( dig( before, { "faults" } ) ) && same( ask( "stage.perform", empty ), before ),
						"the empty stage has faults, or answers otherwise once the settings are put back" );
		ok( context, [&] {
			return say( "an override is seen when it is added (", added.first, "), changed (", changed.first, "), broken (said), put right (",
						mended.first, ") and taken away (", gone.first, "), with no new helper" );
		} );
	} );

	return report;
}

} // namespace stagecheck

[[nodiscard]] inline TestSuiteReport stageSuite( const Where& where ) {
	return stagecheck::suite( where );
}

} // namespace orra::studio::checks
