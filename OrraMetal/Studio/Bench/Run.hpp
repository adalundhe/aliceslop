#pragma once

// Runs a binding: one answer, its numbers along an input, one of them over two, or a performance over time. It
// also says what a binding is made of, for a page to make controls and charts from.
//
// Nothing is kept between runs. The same request gives the same answer, apart from what is timed when asked
// for, and apart from how far a run got that had to be stopped. What a person asks for is done by the binding's
// own calls into the engine, and every word about a value that is wrong is the engine's or the schema's.

#include "Bind.hpp"
#include "Measure.hpp"
#include "Project.hpp"

#include "Engine/Remote/Protocol.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <exception>
#include <filesystem>
#include <limits>
#include <map>
#include <set>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace orra::bench {

using Clock = std::chrono::steady_clock;

// How long one run may take, and how much it may answer with.
inline constexpr double longestRun = 2.;
inline constexpr int64_t mostPoints = 400, mostCells = 96;
inline constexpr uint64_t mostFrames = 600, mostSteps = 2'000'000;

// A request that cannot be done as it stands, with why.
struct Wrong : std::runtime_error {
	using std::runtime_error::runtime_error;
};

// Set by busy(): the time a call has spent on something that is not the run's own is not held against it.
inline bool wasBusy = false;

// --- Values by their dotted names --------------------------------------------------------------------

[[nodiscard]] inline const Json& atName( const Json& object, std::string_view name ) {
	const size_t dot = name.find( '.' );
	const Json& head = object.at( name.substr( 0, dot ) );
	return dot == std::string_view::npos ? head : atName( head, name.substr( dot + 1 ) );
}

[[nodiscard]] inline const Json& ruleAt( const Json& rules, std::string_view name ) {
	const size_t dot = name.find( '.' );
	const Json& head = rules.at( "properties" ).at( name.substr( 0, dot ) );
	return dot == std::string_view::npos ? head : ruleAt( head, name.substr( dot + 1 ) );
}

// Every rule of a tree, by its dotted name, as `change` leaves it. One that comes back as nothing is left out.
// What is inside a list is named after the list.
[[nodiscard]] inline Json rewritten( const Json& rules, const std::string& lead,
									 const std::function<Json( const std::string& name, Json rule )>& change ) {
	Json properties = Json::object();
	for ( const auto& [key, was] : rules.at( "properties" ).members() ) {
		const std::string name = lead.empty() ? key : lead + "." + key;
		Json rule = was;
		if ( rule.at( "properties" ).isObject() )
			rule = rewritten( rule, name, change );
		else if ( rule.at( "items" ).at( "properties" ).isObject() )
			rule.set( "items", rewritten( rule.at( "items" ), name, change ) );
		if ( Json next = change( name, std::move( rule ) ); !next.isNull() )
			properties.set( key, std::move( next ) );
	}
	Json out = rules;
	return out.set( "properties", std::move( properties ) );
}

[[nodiscard]] inline bool isNumeric( const Json& rule ) noexcept {
	return rule.at( "type" ).string() == "number" || rule.at( "type" ).string() == "integer";
}

// Two to four numbers that are one quantity.
[[nodiscard]] inline int64_t vectorParts( const Json& rule ) noexcept {
	const int64_t least = rule.at( "minItems" ).integer(), most = rule.at( "maxItems" ).integer();
	return rule.at( "type" ).string() == "array" && rule.at( "items" ).at( "type" ).string() == "number" &&
				   least == most && least >= 2 && least <= 4
			   ? least
			   : 0;
}

// --- What a name says --------------------------------------------------------------------------------

// The engine's names say more than a type does, and this is all that is read out of them besides the unit:
//   a vector whose unit is a length, or that is called a position, is a place, unless the name says it is the
//   size of something or how far it is off;
//   three numbers called a colour, a tint or an albedo, or that end in rgb, are a colour.
[[nodiscard]] inline Json said( const std::string& name, Json rule ) {
	const std::string_view key = std::string_view( name ).substr( name.rfind( '.' ) + 1 );
	const Measure measure = measureOf( key );
	if ( !measure.unit.empty() && ( isNumeric( rule ) || rule.at( "type" ).string() == "array" ) )
		rule.set( "x-stem", measure.stem ).set( "x-unit", measure.unit );
	if ( measure.unit == "0..1" && isNumeric( rule ) ) {
		if ( !rule.has( "minimum" ) )
			rule.set( "minimum", 0 );
		if ( !rule.has( "maximum" ) )
			rule.set( "maximum", 1 );
	}
	const bool list = rule.at( "type" ).string() == "array" && vectorParts( rule.at( "items" ) ) >= 2;
	const int64_t parts = list ? vectorParts( rule.at( "items" ) ) : vectorParts( rule );
	if ( parts < 2 )
		return rule;
	const std::vector<detail::Word> words = detail::wordsOf( key );
	const auto has = [&]( std::string_view any ) {
		return std::any_of( words.begin(), words.end(),
							[&]( const detail::Word& word ) { return detail::names( any, word.text ); } );
	};
	if ( parts >= 3 && ( has( "rgb color colour tint albedo srgb" ) || key.ends_with( "Rgb" ) ) )
		rule.set( "x-colour", has( "display srgb encoded" ) ? "display" : "light" );
	else if ( parts <= 3 && ( isLength( measure.unit ) || ( measure.unit.empty() && has( "pos position" ) ) ) &&
			  !has( "half extent extents size span dims offset delta error margin spacing step radius scale normal" ) )
		rule.set( "x-place", measure.unit );
	return rule;
}

// An enumeration's last name often says only how many there are, such as kIlluminantCount. That is no choice.
[[nodiscard]] inline Json withoutCounts( Json rule ) {
	if ( !rule.at( "enum" ).isArray() || rule.has( "x-names" ) )
		return rule;
	Json names = Json::array();
	for ( const Json& name : rule.at( "enum" ).items() ) {
		const std::string_view text = name.string();
		if ( !text.ends_with( "Count" ) && !text.ends_with( "COUNT" ) && !text.ends_with( "Count_" ) )
			names.push( name );
	}
	return rule.set( "enum", std::move( names ) );
}

// --- Ranges ------------------------------------------------------------------------------------------

struct Range {
	double from = 0., to = 1.;
};

// The range a number is usefully moved over when nobody has said. Its limits, when its value is somewhere among
// them. Limits set only to keep nonsense out, a thousand times the value, would make every chart a flat line, so
// then it is a few times as far from the near end as the value is.
[[nodiscard]] inline Range usualRange( const Json& rule, double value ) {
	const Json &least = rule.at( "minimum" ), &most = rule.at( "maximum" );
	if ( least.isNumber() ) {
		const double low = least.number(), near = value - low;
		if ( most.isNumber() && ( near > 0. ? most.number() - low <= 12. * near : most.number() - low <= 10. ) )
			return { low, most.number() };
		const double reach = near > 0. ? 4. * near : std::max( 4. * std::abs( low ), 10. );
		return { low, most.isNumber() ? std::min( most.number(), low + reach ) : low + reach };
	}
	if ( value == 0. )
		return { -1., 1. };
	return value > 0. ? Range{ 0., 2. * value } : Range{ 2. * value, 0. };
}

// Places along a range. One that spans more than two and a half decades is stepped by equal factors.
struct Places {
	std::vector<double> at;
	bool log = false;
};

[[nodiscard]] inline Places placesAlong( Range range, int64_t count, bool whole ) {
	Places out;
	count = std::clamp<int64_t>( count, 2, mostPoints );
	if ( whole ) {
		range = { std::round( range.from ), std::round( range.to ) };
		count = std::min( count, int64_t( std::min( std::abs( range.to - range.from ), 1.e9 ) ) + 1 );
	}
	out.log = range.from > 0. && range.to / range.from >= 300.;
	for ( int64_t i = 0; i < count; ++i ) {
		const double share = count > 1 ? double( i ) / double( count - 1 ) : 0.;
		double at = out.log ? range.from * std::pow( range.to / range.from, share ) : std::lerp( range.from, range.to, share );
		if ( whole )
			at = std::round( at );
		if ( out.at.empty() || at != out.at.back() )
			out.at.push_back( at );
	}
	return out;
}

// The order a range is worked through: its ends, its middle, the middles between, and so on. A run that has to
// be stopped has then seen all of the range, if not finely, and not only the first part of it.
[[nodiscard]] inline std::vector<size_t> coarseToFine( size_t count ) {
	std::vector<size_t> out;
	out.reserve( count );
	std::vector<bool> taken( count, false );
	size_t stride = 1;
	while ( stride * 2 < count )
		stride *= 2;
	for ( ; stride; stride /= 2 ) {
		for ( size_t i = 0; i < count; i += stride ) {
			if ( !taken[i] ) {
				taken[i] = true;
				out.push_back( i );
			}
		}
		if ( out.size() < count && !taken[count - 1] ) {
			taken[count - 1] = true;
			out.push_back( count - 1 );
		}
	}
	return out;
}

// --- Whoever listens to an answer --------------------------------------------------------------------

// Takes everything, as one object. Answers without a name are laid together.
class Everything final : public Listener {
public:
	Json values = Json::object(), cuts = Json::object(), faults = Json::array();

	[[nodiscard]] bool wantsWhole() const noexcept override { return true; }
	[[nodiscard]] bool wantsNumbers() const noexcept override { return false; }
	void value( const std::string& name, Json given ) override {
		if ( !name.empty() ) {
			values.set( name, std::move( given ) );
			return;
		}
		for ( const auto& [key, each] : given.members() )
			values.set( key, each );
	}
	void number( const std::string&, double ) override {}
	void cut( const std::string& name, size_t count ) override { cuts.set( name, count ); }
	void refused( const std::string& name, std::string why ) override {
		Json fault = Json::object().set( "message", std::move( why ) );
		if ( !name.empty() )
			fault.set( "name", name );
		faults.push( std::move( fault ) );
	}
};

// Takes the numbers, one row for each call and a column for each number.
class Columns final : public Listener {
public:
	explicit Columns( size_t rows ) : rows_( rows ), reasons_( rows ) {}

	void begin( size_t row ) noexcept {
		row_ = row;
		next_ = 0;
	}
	[[nodiscard]] bool wantsWhole() const noexcept override { return false; }
	[[nodiscard]] bool wantsNumbers() const noexcept override { return true; }
	void value( const std::string&, Json ) override {}
	void cut( const std::string&, size_t ) override {}
	void number( const std::string& name, double value ) override {
		// A call tells the same numbers in the same order nearly every time, so the next is tried first.
		if ( next_ < columns_.size() && columns_[next_].first == name ) {
			columns_[next_++].second[row_] = value;
			return;
		}
		const auto [known, fresh] = places_.emplace( name, columns_.size() );
		if ( fresh )
			columns_.emplace_back( name, std::vector<double>( rows_, std::numeric_limits<double>::quiet_NaN() ) );
		columns_[known->second].second[row_] = value;
		next_ = known->second + 1;
	}
	void refused( const std::string&, std::string why ) override { reasons_[row_] = std::move( why ); }

	[[nodiscard]] const std::vector<double>* column( const std::string& name ) const {
		const auto found = places_.find( name );
		return found == places_.end() ? nullptr : &columns_[found->second].second;
	}

	// {name: number | [one for each row]}, over the rows that were reached. A number that is the same in every
	// one of them is sent once, and one the engine did not give is null.
	[[nodiscard]] Json json( const std::vector<size_t>& rows ) const {
		Json out = Json::object();
		for ( const auto& [name, column] : columns_ ) {
			const bool steady = !rows.empty() && std::all_of( rows.begin(), rows.end(), [&, &column = column]( size_t row ) {
				return column[row] == column[rows.front()];
			} );
			if ( steady ) {
				out.set( name, shortened( column[rows.front()] ) );
				continue;
			}
			Json values = Json::array();
			for ( const size_t row : rows )
				values.push( shortened( column[row] ) );
			out.set( name, std::move( values ) );
		}
		return out;
	}

	// Why there is no answer at some of the rows: each reason once, with the first and the last place it holds.
	[[nodiscard]] Json faults( const std::vector<size_t>& rows, const std::vector<double>& at ) const {
		Json out = Json::array();
		for ( size_t i = 0; i < rows.size(); ) {
			const std::string& why = reasons_[rows[i]];
			size_t end = i + 1;
			while ( end < rows.size() && reasons_[rows[end]] == why )
				++end;
			if ( !why.empty() && out.size() < 12 )
				out.push( Json::object()
							  .set( "message", why )
							  .set( "from", shortened( at[rows[i]] ) )
							  .set( "to", shortened( at[rows[end - 1]] ) ) );
			i = end;
		}
		return out;
	}

	// Six or seven figures are more than a chart can show and half of what a double writes.
	[[nodiscard]] static Json shortened( double value ) {
		return std::abs( value ) < double( std::numeric_limits<float>::max() ) ? describe::detail::real( value, 4 )
																			   : Json( value );
	}

private:
	size_t rows_, row_ = 0, next_ = 0;
	std::vector<std::pair<std::string, std::vector<double>>> columns_;
	std::map<std::string, size_t, std::less<>> places_;
	std::vector<std::string> reasons_;
};

// --- One binding, ready to run -----------------------------------------------------------------------

// The engine's id of the header: "OrraMetal/Engine/Graph/Spring.hpp" is "Graph/Spring". A further binding of one
// header has its own name after a "#".
[[nodiscard]] inline std::string idOf( const Card& card ) {
	static constexpr std::string_view root = "OrraMetal/Engine/";
	std::string_view path = card.header;
	if ( path.starts_with( root ) )
		path.remove_prefix( root.size() );
	std::string out( path.substr( 0, path.rfind( '.' ) ) );
	if ( !card.part.empty() ) {
		out += "#";
		for ( const char c : card.part )
			out.push_back( c == ' ' ? '-' : c );
	}
	return out;
}

class Runner {
public:
	Runner( const Card& card, Project& project ) : card_( card ), project_( project ) {
		rules_ = Json::object().set( "type", "object" ).set( "properties", Json::object() );
		for ( const Card::Input& input : card.inputs ) {
			if ( input.name.empty() ) {
				for ( const auto& [key, rule] : input.rules.at( "properties" ).members() )
					detail::placeRule( rules_, key, rule );
			} else {
				Json named = input.rules;
				detail::placeRule( rules_, input.name, std::move( named ) );
			}
		}
		rules_.set( "additionalProperties", false );
		rules_ = rewritten( rules_, {}, [this]( const std::string& name, Json rule ) { return noted( name, std::move( rule ) ); } );
	}

	// What is wrong with the binding, apart from what its config's file may be doing today.
	[[nodiscard]] std::vector<std::string> faults() const {
		std::vector<std::string> out = card_.faults;
		const auto fault = [&]( std::string what ) { out.push_back( std::move( what ) ); };
		if ( !std::filesystem::exists( project_.root().parent_path() / card_.header ) )
			fault( "the header is not there" );
		std::set<Tag> offered;
		if ( card_.config )
			offered.insert( card_.config->tag );
		std::set<std::string> keys;
		for ( const Card::Input& input : card_.inputs ) {
			if ( !offered.insert( input.tag ).second )
				fault( "two inputs are of the type " + input.type + ", which a call could not tell apart" );
			if ( !input.name.empty() ) {
				if ( !keys.insert( input.name ).second )
					fault( "two inputs are called " + input.name );
				continue;
			}
			for ( const auto& [key, rule] : input.rules.at( "properties" ).members() )
				if ( !keys.insert( key ).second )
					fault( "two inputs are called " + key + ": give one of the structs a name" );
		}
		const auto check = [&]( const std::vector<Ask>& asks, std::string_view who, bool mayChange ) {
			for ( const Ask& ask : asks ) {
				if ( ask.time && !card_.step )
					fault( std::string( who ) + " asks for the time, and there is no step" );
				if ( !ask.type )
					continue;
				const bool made = card_.maker && ask.type == card_.maker->tag;
				if ( !offered.contains( ask.type ) && !made )
					fault( std::string( who ) + " asks for " + ask.name + ", which is neither config, input nor made" );
				else if ( ask.changes && !( made && mayChange ) )
					fault( std::string( who ) + " would change the " + ask.name + ": only a step may, and only what was made" );
			}
		};
		if ( card_.maker ) {
			if ( offered.contains( card_.maker->tag ) )
				fault( "what is made is " + card_.maker->type + ", which also goes in" );
			for ( const Ask& ask : card_.maker->asks )
				if ( ask.type == card_.maker->tag )
					fault( "what makes " + ask.name + " asks for one" );
			check( card_.maker->asks, "what makes it", false );
		}
		if ( card_.step ) {
			check( card_.step->asks, "the step", true );
			if ( !card_.maker )
				fault( "there is a step, and nothing is made for it to move on" );
		}
		for ( const Card::Answer& answer : card_.answers )
			check( answer.asks, "an answer", false );
		if ( card_.drawing )
			check( card_.drawing->asks, "the drawing", false );
		const Json told = answerRules();
		if ( !told.at( "properties" ).size() )
			fault( "nothing comes out of it" );
		for ( const Card::Answer* answer : answers() ) {
			const Json rule = answer->rules();
			if ( answer->name.empty() && answer != ( card_.step ? &*card_.step : nullptr ) &&
				 !rule.at( "properties" ).isObject() )
				fault( "an answer that is not a struct needs a name" );
		}
		const auto known = [&]( const std::string& name, std::string_view what ) {
			if ( !name.starts_with( "config." ) && plainRule( name ).isNull() )
				fault( std::string( what ) + " names " + name + ", which is none of its inputs" );
		};
		if ( card_.sweep ) {
			known( card_.sweep->name, "its chart" );
			if ( card_.step )
				fault( "it moves over time, so its chart runs along that: say how long with during, and leave the sweep out" );
		}
		for ( const Card::Span& limit : card_.limits )
			known( limit.name, "a limit" );
		for ( const Card::Words& words : card_.words ) {
			known( words.name, "a list of words" );
			if ( words.words.empty() )
				fault( "there are no words to choose from for " + words.name );
		}
		for ( const Card::Over& over : card_.over ) {
			known( over.name, "an input over time" );
			if ( !card_.step )
				fault( over.name + " is given over time, and there is no step" );
		}
		for ( const Card::Axis& axis : card_.axes )
			if ( ruleAt( told, axis.name ).isNull() )
				fault( "a line is called " + axis.name + ", and no answer is" );
		return out;
	}

	// The line for a list of everything there is.
	[[nodiscard]] Json listed( const std::string& domain ) const {
		Json out = Json::object()
					   .set( "id", idOf( card_ ) )
					   .set( "header", card_.header )
					   .set( "about", card_.about )
					   .set( "state", card_.step.has_value() );
		if ( !domain.empty() )
			out.set( "domain", domain );
		if ( !card_.part.empty() )
			out.set( "part", card_.part );
		if ( !card_.also.empty() ) {
			Json also = Json::array();
			for ( const std::string& header : card_.also )
				also.push( header );
			out.set( "also", std::move( also ) );
		}
		if ( card_.step )
			out.set( "along", "seconds" );
		else if ( card_.sweep )
			out.set( "along", card_.sweep->name );
		if ( !needs().empty() )
			out.set( "needs", needs() );
		if ( const std::vector<std::string> wrong = faults(); !wrong.empty() )
			out.set( "fault", sentence( wrong ) );
		return out;
	}

	// Everything a page needs to make controls, read-outs and charts.
	[[nodiscard]] Json described() {
		Json out = listed( {} );
		Json head = Json::array();
		std::set<std::string> first;
		const auto lead = [&]( const std::string& name ) {
			// A part of a vector is shown with the whole of it.
			const std::string whole = vectorParts( plainRule( parent( name ) ) ) ? parent( name ) : name;
			if ( first.insert( whole ).second )
				head.push( whole );
		};
		if ( card_.sweep )
			lead( card_.sweep->name );
		for ( const Card::Words& words : card_.words )
			lead( words.name );
		for ( const Card::Over& over : card_.over )
			lead( over.name );
		for ( const Card::Span& limit : card_.limits )
			lead( limit.name );
		out.set( "input", rules_ ).set( "answer", answerRules() ).set( "head", std::move( head ) );
		if ( card_.config )
			out.set( "config", describedConfig() );
		if ( card_.sweep )
			out.set( "sweep", Json::object()
								  .set( "name", card_.sweep->name )
								  .set( "from", card_.sweep->least )
								  .set( "to", card_.sweep->most ) );
		if ( card_.step ) {
			out.set( "run", Json::object().set( "seconds", card_.seconds ).set( "rate", card_.rate ) );
			Json over = Json::object();
			for ( const Card::Over& each : card_.over ) {
				Json keys = Json::array();
				for ( const Key& key : each.keys )
					keys.push( Json::object().set( "at", key.at ).set( "value", key.value ) );
				over.set( each.name, std::move( keys ) );
			}
			out.set( "over", std::move( over ) );
		}
		Json axes = Json::object();
		for ( const Card::Axis& axis : card_.axes )
			axes.set( axis.name, Json::object()
									 .set( "along", axis.along )
									 .set( "unit", measureOf( axis.along ).unit )
									 .set( "stem", measureOf( axis.along ).stem )
									 .set( "first", axis.first )
									 .set( "last", axis.last ) );
		if ( axes.size() )
			out.set( "axes", std::move( axes ) );
		return out;
	}

	[[nodiscard]] Json run( const Json& params ) {
		if ( const std::vector<std::string> wrong = faults(); !wrong.empty() )
			throw Wrong( "It cannot be run: " + sentence( wrong ) );
		prepare( params );
		began_ = Clock::now();
		wasBusy = false;
		Json out = Json::object();
		if ( card_.step ) {
			if ( params.has( "along" ) || params.has( "against" ) )
				throw Wrong( "It moves over time, so its chart runs along that" );
			perform( params, out );
		} else {
			answerOnce( out );
			if ( params.has( "along" ) )
				sweep( params, out );
			if ( params.has( "against" ) )
				grid( params, out );
		}
		if ( card_.config )
			out.set( "config", configValues_ );
		if ( params.at( "timed" ).boolean() )
			out.set( "timed", Json::object()
								  .set( "makeMicros", made_ ? describe::detail::real( makeMicros_ / double( made_ ), 4 ) : Json( 0 ) )
								  .set( "callMicros", calls_ ? describe::detail::real( callMicros_ / double( calls_ ), 4 ) : Json( 0 ) )
								  .set( "calls", calls_ ) );
		return out;
	}

private:
	// --- What the binding is ------------------------------------------------------------------------

	[[nodiscard]] static std::string sentence( const std::vector<std::string>& parts ) {
		std::string out;
		for ( const std::string& part : parts )
			out += ( out.empty() ? "" : "; " ) + part;
		return out;
	}

	[[nodiscard]] static std::string parent( const std::string& name ) {
		const size_t dot = name.rfind( '.' );
		return dot == std::string::npos ? std::string() : name.substr( 0, dot );
	}

	// What the machine has to have for it.
	[[nodiscard]] std::string needs() const {
		std::vector<const std::vector<Ask>*> all;
		if ( card_.maker )
			all.push_back( &card_.maker->asks );
		if ( card_.step )
			all.push_back( &card_.step->asks );
		for ( const Card::Answer& answer : card_.answers )
			all.push_back( &answer.asks );
		for ( const std::vector<Ask>* asks : all )
			for ( const Ask& ask : *asks )
				if ( !ask.needs.empty() )
					return ask.needs;
		return {};
	}

	[[nodiscard]] std::vector<const Card::Answer*> answers() const {
		std::vector<const Card::Answer*> out;
		if ( card_.step )
			out.push_back( &*card_.step );
		for ( const Card::Answer& answer : card_.answers )
			out.push_back( &answer );
		return out;
	}

	[[nodiscard]] Json answerRules() const {
		Json out = Json::object().set( "type", "object" ).set( "properties", Json::object() );
		for ( const Card::Answer* answer : answers() ) {
			Json rule = answer->rules();
			if ( rule.isNull() )
				continue;
			if ( !answer->name.empty() ) {
				detail::placeRule( out, answer->name, std::move( rule ) );
				continue;
			}
			for ( const auto& [key, each] : rule.at( "properties" ).members() )
				detail::placeRule( out, key, each );
		}
		return rewritten( out, {}, []( const std::string& name, Json rule ) {
			// What an answer would be if it had not been worked out is nobody's default.
			return said( name, rule.has( "default" ) ? detail::without( rule, "default" ) : std::move( rule ) );
		} );
	}

	// A rule as the binding notes it: closer limits, words for a number, and the range it is usefully moved over.
	[[nodiscard]] Json noted( const std::string& name, Json rule ) const {
		for ( const Card::Words& words : card_.words ) {
			if ( words.name != name || words.words.empty() )
				continue;
			Json list = Json::array();
			for ( const std::string& word : words.words )
				list.push( word );
			const size_t usual = size_t( std::max<int64_t>( 0, rule.at( "default" ).integer() ) );
			return Json::object()
				.set( "type", "string" )
				.set( "enum", std::move( list ) )
				.set( "x-names", true )
				.set( "default", words.words[std::min( usual, words.words.size() - 1 )] );
		}
		rule = withoutCounts( said( name, std::move( rule ) ) );
		for ( const Card::Span& limit : card_.limits ) {
			if ( limit.name == name && isNumeric( rule ) )
				rule.set( "minimum", limit.least ).set( "maximum", limit.most );
			// A limit of a vector holds for each of its parts.
			else if ( limit.name == name && vectorParts( rule ) )
				rule.set( "items", Json( rule.at( "items" ) ).set( "minimum", limit.least ).set( "maximum", limit.most ) );
		}
		if ( isNumeric( rule ) ) {
			const Range range = rangeOf( name, rule, rule.at( "default" ).number() );
			rule.set( "x-span", Json::array().push( Columns::shortened( range.from ) ).push( Columns::shortened( range.to ) ) );
		}
		return rule;
	}

	// The range of one number: what the binding says of it, or else what is usual.
	[[nodiscard]] Range rangeOf( const std::string& name, const Json& rule, double value ) const {
		if ( card_.sweep && card_.sweep->name == name )
			return { card_.sweep->least, card_.sweep->most };
		for ( const Card::Span& limit : card_.limits )
			if ( limit.name == name || limit.name == parent( name ) )
				return { limit.least, limit.most };
		return usualRange( rule, value );
	}

	[[nodiscard]] const Json& plainRule( const std::string& name ) const {
		static const Json none;
		if ( name.empty() )
			return none;
		if ( const Json& rule = ruleAt( rules_, name ); !rule.isNull() )
			return rule;
		// A part of a vector: "windMps.x".
		const size_t dot = name.rfind( '.' );
		if ( dot == std::string::npos || dot + 2 != name.size() )
			return none;
		const Json& whole = ruleAt( rules_, std::string_view( name ).substr( 0, dot ) );
		const size_t part = std::string_view( "xyzw" ).find( name.back() );
		return int64_t( part ) < vectorParts( whole ) ? whole.at( "items" ) : none;
	}

	// --- The config ---------------------------------------------------------------------------------

	[[nodiscard]] const std::string& configFile() {
		if ( configFile_.empty() ) {
			const Card::Config::Located found = card_.config->locate( project_.root() );
			if ( found.file.empty() )
				throw Wrong( "Settings not read: " + found.problem );
			configFile_ = found.file;
		}
		return configFile_;
	}

	[[nodiscard]] static Json parsed( const std::string& text ) {
		auto read = Json::parse( text );
		return read ? std::move( read ).value() : Json::object();
	}

	// The config's keys as rules: what its file holds with the project's layers over it, and for each number the
	// limits its loader gives. Nothing states those anywhere a program can read, so the loader is asked: it is
	// handed a number far out of range and names the range in its refusal.
	[[nodiscard]] Json describedConfig() {
		Json out = Json::object().set( "type", card_.config->type );
		try {
			const std::string& file = configFile();
			out.set( "file", "OrraMetal/" + file );
			const Project::Settings found = project_.settings( file, {}, {} );
			if ( !found.problem.empty() )
				throw Wrong( "Settings not read: " + found.problem );
			configValues_ = parsed( found.text );
			out.set( "rules", configRules() );
			Json presets = Json::array();
			for ( const Project::Preset* preset : project_.presets( file ) )
				presets.push( Json::object().set( "id", preset->id ).set( "title", preset->title ) );
			out.set( "presets", std::move( presets ) );
			if ( !project_.problem().empty() )
				out.set( "fault", "The project's presets are not applied: " + project_.problem() );
		} catch ( const Wrong& problem ) {
			out.set( "fault", problem.what() );
		}
		return out;
	}

	[[nodiscard]] Json configRules() const {
		Json rules = Json::object().set( "type", "object" ).set( "title", card_.config->type );
		rules.set( "properties", configProperties( configValues_, {} ) ).set( "additionalProperties", false );
		// Under the name its keys go by here, so that what the binding notes of them is found.
		return rewritten( rules, "config", [this]( const std::string& name, Json rule ) { return noted( name, std::move( rule ) ); } );
	}

	[[nodiscard]] Json configProperties( const Json& values, const std::string& lead ) const {
		Json out = Json::object();
		for ( const auto& [key, value] : values.members() ) {
			if ( lead.empty() && key == "schema_version" )
				continue;
			const std::string name = lead.empty() ? key : lead + "." + key;
			Json rule = Json::object();
			if ( value.isObject() ) {
				rule.set( "type", "object" ).set( "properties", configProperties( value, name ) );
			} else if ( value.isBool() ) {
				rule.set( "type", "boolean" );
			} else if ( value.isString() ) {
				rule.set( "type", "string" );
			} else if ( value.isNumber() ) {
				rule = askedOf( name, value, {} );
			} else if ( value.isArray() && value.size() >= 2 && value.size() <= 4 &&
						std::all_of( value.items().begin(), value.items().end(),
									 []( const Json& each ) { return each.isNumber(); } ) ) {
				rule.set( "type", "array" )
					.set( "items", askedOf( name, value, 0 ) )
					.set( "minItems", value.size() )
					.set( "maxItems", value.size() );
			} else {
				// A longer list, or one of objects, is the file's to change and not a control's.
				continue;
			}
			out.set( key, std::move( rule ).set( "default", value ) );
		}
		return out;
	}

	// What the loader says of one number when it is handed one it cannot take.
	[[nodiscard]] Json askedOf( const std::string& name, const Json& value, std::optional<size_t> part ) const {
		const auto refusal = [&]( double tried, bool whole ) {
			Json number = whole ? Json( int64_t( tried ) ) : Json( tried );
			if ( part ) {
				Json list = Json::array();
				for ( size_t i = 0; i < value.size(); ++i )
					list.push( i == *part ? number : value.items()[i] );
				number = std::move( list );
			}
			Json values = configValues_;
			describe::detail::place( values, name, std::move( number ) );
			return card_.config->read( values.text(), configFile_ );
		};
		const double now = part ? value.items()[*part].number() : value.number();
		const bool written = part ? value.items()[*part].isInt() : value.isInt();
		// Only a loader that wants a whole number minds a half, and it says so by the type and not the range.
		const bool whole =
			written && refusal( std::floor( now ) + .5, false ).message.find( "expected integer" ) != std::string::npos;
		Json rule = Json::object().set( "type", whole ? "integer" : "number" );
		const std::string message = refusal( whole ? 9.e15 : 1.e300, whole ).message;
		double least = 0., most = 0.;
		const size_t at = message.find( "allowed range [" );
		if ( at != std::string::npos && std::sscanf( message.c_str() + at, "allowed range [%lf, %lf]", &least, &most ) == 2 ) {
			rule.set( "minimum", whole ? Json( int64_t( least ) ) : Json( least ) );
			// The largest number a type holds is no limit anybody chose.
			if ( most < 1.e15 )
				rule.set( "maximum", whole ? Json( int64_t( most ) ) : Json( most ) );
		}
		return rule;
	}

	// --- What goes into a call ----------------------------------------------------------------------

	void prepare( const Json& params ) {
		if ( card_.config ) {
			const std::string& file = configFile();
			std::vector<std::string> presets;
			if ( const Json& preset = params.at( "preset" ); preset.isString() && !preset.string().empty() )
				presets.emplace_back( preset.string() );
			const Json& patch = params.at( "config" );
			if ( !patch.isNull() && !patch.isObject() )
				throw Wrong( "config is a set of named values" );
			const Project::Settings found = project_.settings( file, presets, patch.size() ? patch.text() : std::string() );
			if ( !found.problem.empty() )
				throw Wrong( found.problem );
			configValues_ = parsed( found.text );
			const Card::Config::Reading read = card_.config->read( found.text, file );
			if ( !read.object )
				throw Wrong( read.said );
			config_ = read.object;
		} else if ( params.at( "config" ).size() || params.at( "preset" ).size() ) {
			throw Wrong( "It has no config" );
		}
		Json given = params.at( "input" ).isNull() ? Json::object() : params.at( "input" );
		if ( const std::string wrong = remote::mismatch( rules_, given, "input" ); !wrong.empty() )
			throw Wrong( wrong );
		for ( const Card::Words& words : card_.words ) {
			const Json& word = atName( given, words.name );
			if ( !word.isString() || words.name.starts_with( "config." ) )
				continue;
			const auto place = std::find( words.words.begin(), words.words.end(), word.string() );
			describe::detail::place( given, words.name, Json( int64_t( place - words.words.begin() ) ) );
		}
		inputs_.clear();
		for ( const Card::Input& input : card_.inputs ) {
			std::shared_ptr<void> object = input.fresh();
			Json values = Json::object();
			if ( !input.name.empty() ) {
				if ( given.has( input.name ) )
					values = given.at( input.name );
			} else {
				for ( const auto& [key, value] : given.members() )
					if ( input.rules.at( "properties" ).has( key ) )
						values.set( key, value );
			}
			describe::Problems problems;
			input.write( object.get(), values, problems );
			if ( !problems.empty() )
				throw Wrong( "input." + ( input.name.empty() ? std::string() : input.name + "." ) + problems.front().path +
							 " " + problems.front().message );
			inputs_.push_back( std::move( object ) );
		}
	}

	// One number that goes in, wherever it is kept.
	struct Dial {
		std::string name, field;
		// Which input has it, or none for the config.
		int input = -1;
		bool whole = false, glides = true;
		double value = 0.;
		Json rule;
	};

	[[nodiscard]] Dial dial( const std::string& name, bool onlyNumbers = true ) const {
		Dial out;
		out.name = name;
		const size_t dot = name.rfind( '.' );
		const size_t part = dot == std::string::npos || dot + 2 != name.size() ? std::string::npos
																				   : std::string_view( "xyzw" ).find( name.back() );
		const auto valueIn = [&]( const Json& values, const std::string& field ) {
			if ( const Json& whole = atName( values, field ); !whole.isNull() )
				return whole.isBool() ? ( whole.boolean() ? 1. : 0. ) : whole.number();
			return part == std::string::npos ? 0. : atName( values, parent( field ) ).items()[part].number();
		};
		if ( name.starts_with( "config." ) ) {
			if ( !card_.config )
				throw Wrong( "It has no config, so it has no " + name );
			out.field = name.substr( 7 );
			const Json& value = atName( configValues_, out.field );
			const Json& vector = atName( configValues_, parent( out.field ) );
			if ( !value.isNumber() && !( part != std::string::npos && part < vector.size() && vector.items()[part].isNumber() ) )
				throw Wrong( name + " is no number of its config" );
			out.value = valueIn( configValues_, out.field );
			out.rule = value.isNumber() ? askedOf( out.field, value, {} ) : askedOf( parent( out.field ), vector, part );
			out.whole = out.rule.at( "type" ).string() == "integer";
			return out;
		}
		out.rule = plainRule( name );
		const bool numeric = isNumeric( out.rule );
		if ( out.rule.isNull() || ( onlyNumbers && !numeric ) )
			throw Wrong( name + ( out.rule.isNull() ? " is none of its inputs" : " is not a number" ) );
		out.whole = out.rule.at( "type" ).string() == "integer";
		out.glides = out.rule.at( "type" ).string() == "number";
		for ( size_t i = 0; i < card_.inputs.size(); ++i ) {
			const Card::Input& input = card_.inputs[i];
			if ( input.name.empty() ? !input.rules.at( "properties" ).has( name.substr( 0, name.find( '.' ) ) )
									: !name.starts_with( input.name + "." ) )
				continue;
			out.input = int( i );
			out.field = input.name.empty() ? name : name.substr( input.name.size() + 1 );
			if ( numeric )
				out.value = valueIn( input.read( inputs_[i].get() ), out.field );
			return out;
		}
		throw Wrong( name + " is none of its inputs" );
	}

	// Sets one number for the calls that follow. What was made from it has to be made again.
	void turn( const Dial& dial, double value ) {
		if ( dial.input >= 0 ) {
			const Card::Input& input = card_.inputs[size_t( dial.input )];
			if ( !input.set( inputs_[size_t( dial.input )].get(), dial.field, value ) )
				throw Wrong( dial.name + " cannot be set from here" );
			forget( input.tag );
			return;
		}
		Json number = dial.whole ? Json( int64_t( std::llround( value ) ) ) : Json( value );
		if ( atName( configValues_, dial.field ).isNull() ) {
			const std::string vector = parent( dial.field );
			const size_t part = std::string_view( "xyzw" ).find( dial.field.back() );
			Json list = Json::array();
			for ( size_t i = 0; i < atName( configValues_, vector ).size(); ++i )
				list.push( i == part ? number : atName( configValues_, vector ).items()[i] );
			describe::detail::place( configValues_, vector, std::move( list ) );
		} else {
			describe::detail::place( configValues_, dial.field, std::move( number ) );
		}
		const Card::Config::Reading read = card_.config->read( configValues_.text(), configFile_ );
		// A value the loader will not have is a place without an answer, and not the end of the run.
		config_ = read.object;
		configRefusal_ = read.object ? std::string() : read.message;
		forget( card_.config->tag );
	}

	void forget( Tag changed ) {
		if ( card_.maker && std::any_of( card_.maker->asks.begin(), card_.maker->asks.end(),
										 [&]( const Ask& ask ) { return ask.type == changed; } ) )
			thing_ = {};
	}

	[[nodiscard]] Given given() {
		Given out;
		if ( card_.config )
			out.things.push_back( { card_.config->tag, config_.get() } );
		for ( size_t i = 0; i < card_.inputs.size(); ++i )
			out.things.push_back( { card_.inputs[i].tag, inputs_[i].get() } );
		if ( thing_.object )
			out.things.push_back( { card_.maker->tag, thing_.object.get() } );
		out.moment = moment_;
		out.scratch = &scratch_;
		return out;
	}

	// --- Calling it ---------------------------------------------------------------------------------

	// Runs `call` and says why when it could not: what the engine threw, in its own words.
	[[nodiscard]] std::string attempt( const std::function<void()>& call ) {
		std::string why;
		try {
			call();
		} catch ( const std::exception& problem ) {
			why = problem.what()[0] ? problem.what() : "refused, without a word why";
		} catch ( ... ) {
			why = "refused, with something that says nothing of itself";
		}
		if ( wasBusy ) {
			// Whatever it waited for is not its own doing.
			wasBusy = false;
			began_ = Clock::now();
		}
		return why;
	}

	[[nodiscard]] bool make( Listener& to ) {
		if ( card_.config && !config_ ) {
			to.refused( {}, configRefusal_ );
			return false;
		}
		if ( !card_.maker || thing_.object )
			return true;
		std::string why = attempt( [this] {
			const auto from = Clock::now();
			thing_ = card_.maker->make( given() );
			makeMicros_ += std::chrono::duration<double, std::micro>( Clock::now() - from ).count();
			++made_;
		} );
		if ( why.empty() )
			why = thing_.problem;
		if ( !why.empty() )
			to.refused( {}, why );
		return why.empty();
	}

	void tell( const std::vector<Card::Answer>& answers, Listener& to ) {
		for ( const Card::Answer& answer : answers ) {
			const std::string why = attempt( [&] {
				const Given from = given();
				const auto began = Clock::now();
				answer.tell( from, to );
				callMicros_ += std::chrono::duration<double, std::micro>( Clock::now() - began ).count();
				++calls_;
			} );
			if ( !why.empty() )
				to.refused( answer.name, why );
		}
	}

	[[nodiscard]] double spent() const { return std::chrono::duration<double>( Clock::now() - began_ ).count(); }

	void draw( Json& out ) {
		if ( !card_.drawing || ( card_.maker && !thing_.object ) )
			return;
		std::pair<std::string, Json> drawn;
		const std::string why = attempt( [&] { drawn = card_.drawing->draw( given() ); } );
		if ( why.empty() )
			out.set( drawn.first, std::move( drawn.second ) );
	}

	void put( Json& out, Everything& heard ) {
		out.set( "answer", std::move( heard.values ) );
		if ( heard.cuts.size() )
			out.set( "cut", std::move( heard.cuts ) );
		if ( heard.faults.size() )
			out.set( "faults", std::move( heard.faults ) );
	}

	void answerOnce( Json& out ) {
		Everything heard;
		if ( make( heard ) )
			tell( card_.answers, heard );
		draw( out );
		put( out, heard );
	}

	[[nodiscard]] Range rangeFor( const Dial& dial, const Json& from, const Json& to ) const {
		Range out = rangeOf( dial.name, dial.rule, dial.value );
		if ( from.isNumber() )
			out.from = from.number();
		if ( to.isNumber() )
			out.to = to.number();
		if ( !( out.to > out.from ) )
			throw Wrong( dial.name + " runs from " + Json( out.from ).text() + " to " + Json( out.to ).text() + ", which is nowhere" );
		return out;
	}

	// Every number of the answer along one that goes in.
	void sweep( const Json& params, Json& out ) {
		const Dial dial = this->dial( std::string( params.at( "along" ).string() ) );
		const Json before = configValues_;
		const Places places = placesAlong( rangeFor( dial, params.at( "from" ), params.at( "to" ) ),
										   params.at( "points" ).integer( 160 ), dial.whole );
		Columns heard( places.at.size() );
		std::vector<size_t> reached;
		for ( const size_t i : coarseToFine( places.at.size() ) ) {
			if ( reached.size() > 2 && spent() > longestRun )
				break;
			heard.begin( i );
			turn( dial, places.at[i] );
			if ( make( heard ) )
				tell( card_.answers, heard );
			reached.push_back( i );
		}
		std::sort( reached.begin(), reached.end() );
		restore( dial, before );
		Json x = Json::array();
		for ( const size_t i : reached )
			x.push( Columns::shortened( places.at[i] ) );
		Json curves = Json::object()
						  .set( "along", dial.name )
						  .set( "now", Columns::shortened( dial.value ) )
						  .set( "x", std::move( x ) )
						  .set( "values", heard.json( reached ) );
		if ( places.log )
			curves.set( "log", true );
		if ( Json faults = heard.faults( reached, places.at ); faults.size() )
			curves.set( "faults", std::move( faults ) );
		if ( reached.size() < places.at.size() )
			curves.set( "stopped", Json::object().set( "reached", reached.size() ).set( "of", places.at.size() ) );
		out.set( "curves", std::move( curves ) );
	}

	// One number of the answer over two that go in.
	void grid( const Json& params, Json& out ) {
		if ( !params.has( "along" ) )
			throw Wrong( "A grid is along one input and against another" );
		const Dial across = dial( std::string( params.at( "along" ).string() ) );
		const Dial up = dial( std::string( params.at( "against" ).string() ) );
		if ( across.name == up.name )
			throw Wrong( "A grid is over two inputs, and " + up.name + " is one" );
		const Json before = configValues_;
		const Places columns = placesAlong( rangeFor( across, params.at( "from" ), params.at( "to" ) ),
											std::min( mostCells, params.at( "columns" ).integer( 48 ) ), across.whole );
		const Places rows = placesAlong( rangeFor( up, params.at( "fromAgainst" ), params.at( "toAgainst" ) ),
										 std::min( mostCells, params.at( "rows" ).integer( 48 ) ), up.whole );
		const size_t wide = columns.at.size(), high = rows.at.size();
		Columns heard( wide * high );
		// Every eighth place both ways, then every fourth, and so on. A run that is stopped answers with the finest
		// of these that it finished, so that what is shown is always a whole grid.
		size_t stride = 8, finished = 0, reached = 0;
		while ( stride > 1 && ( wide <= 2 * stride || high <= 2 * stride ) )
			stride /= 2;
		std::vector<bool> done( wide * high, false );
		bool stopped = false;
		for ( ; stride && !stopped; stride /= 2 ) {
			for ( size_t row = 0; row < high && !stopped; row += stride ) {
				bool turned = false;
				for ( size_t column = 0; column < wide; column += stride ) {
					const size_t cell = row * wide + column;
					if ( done[cell] )
						continue;
					if ( finished && spent() > longestRun ) {
						stopped = true;
						break;
					}
					if ( !turned )
						turn( up, rows.at[row] );
					turned = true;
					turn( across, columns.at[column] );
					heard.begin( cell );
					if ( make( heard ) )
						tell( card_.answers, heard );
					done[cell] = true;
					++reached;
				}
			}
			if ( !stopped )
				finished = stride;
		}
		restore( across, before );
		restore( up, before );
		std::string number( params.at( "number" ).string() );
		const std::vector<double>* values = heard.column( number );
		if ( !values )
			throw Wrong( number.empty() ? "Say which number of the answer the grid is of" : number + " is no number of its answer" );
		const auto kept = [&]( const std::vector<double>& places ) {
			Json each = Json::array();
			for ( size_t i = 0; i < places.size(); i += finished )
				each.push( Columns::shortened( places[i] ) );
			return each;
		};
		Json cells = Json::array();
		double least = std::numeric_limits<double>::infinity(), most = -least;
		for ( size_t row = 0; row < high; row += finished ) {
			for ( size_t column = 0; column < wide; column += finished ) {
				const double value = ( *values )[row * wide + column];
				if ( std::isfinite( value ) ) {
					least = std::min( least, value );
					most = std::max( most, value );
				}
				cells.push( Columns::shortened( value ) );
			}
		}
		Json grid = Json::object()
						.set( "along", across.name )
						.set( "against", up.name )
						.set( "number", number )
						.set( "now", Json::array().push( Columns::shortened( across.value ) ).push( Columns::shortened( up.value ) ) )
						.set( "x", kept( columns.at ) )
						.set( "y", kept( rows.at ) )
						.set( "values", std::move( cells ) );
		if ( columns.log )
			grid.set( "logAlong", true );
		if ( rows.log )
			grid.set( "logAgainst", true );
		if ( least <= most )
			grid.set( "least", Columns::shortened( least ) ).set( "most", Columns::shortened( most ) );
		if ( stopped )
			grid.set( "stopped", Json::object().set( "reached", reached ).set( "of", wide * high ) );
		out.set( "grid", std::move( grid ) );
	}

	void restore( const Dial& dial, const Json& config ) {
		if ( dial.input >= 0 ) {
			turn( dial, dial.value );
			return;
		}
		configValues_ = config;
		const Card::Config::Reading read = card_.config->read( configValues_.text(), configFile_ );
		config_ = read.object;
		configRefusal_.clear();
		forget( card_.config->tag );
	}

	// --- Over time ----------------------------------------------------------------------------------

	// An input that changes over a performance.
	struct Lane {
		Dial dial;
		std::vector<Key> keys;

		[[nodiscard]] double at( double seconds ) const {
			const auto after = std::find_if( keys.begin(), keys.end(), [&]( const Key& key ) { return key.at > seconds; } );
			if ( after == keys.begin() )
				return keys.front().value;
			const Key& last = *std::prev( after );
			if ( !dial.glides || after == keys.end() || after->at <= last.at )
				return last.value;
			return std::lerp( last.value, after->value, ( seconds - last.at ) / ( after->at - last.at ) );
		}
	};

	// A key's value, which may be a number, a switch, or a choice by its name.
	[[nodiscard]] static double keyValue( const Dial& dial, const Json& value ) {
		if ( value.isBool() )
			return value.boolean() ? 1. : 0.;
		if ( value.isString() ) {
			double place = 0.;
			for ( const Json& name : dial.rule.at( "enum" ).items() ) {
				if ( name.string() == value.string() )
					return place;
				place += 1.;
			}
		}
		if ( !value.isNumber() )
			throw Wrong( dial.name + " has no " + value.text() );
		return value.number();
	}

	[[nodiscard]] std::vector<Lane> lanes( const Json& given ) const {
		std::vector<Lane> out;
		const auto add = [&]( const std::string& name, std::vector<Key> keys ) {
			if ( keys.empty() )
				return;
			std::stable_sort( keys.begin(), keys.end(), []( const Key& a, const Key& b ) { return a.at < b.at; } );
			out.push_back( { dial( name, false ), std::move( keys ) } );
			if ( out.back().dial.input < 0 )
				throw Wrong( "A config does not change during a performance" );
		};
		if ( given.isNull() ) {
			for ( const Card::Over& over : card_.over )
				add( over.name, over.keys );
			return out;
		}
		for ( const auto& [name, keys] : given.members() ) {
			const Dial dial = this->dial( name, false );
			std::vector<Key> read;
			for ( const Json& key : keys.items() )
				read.push_back( { key.at( "at" ).number(), keyValue( dial, key.at( "value" ) ) } );
			add( name, std::move( read ) );
		}
		return out;
	}

	void perform( const Json& params, Json& out ) {
		const double seconds = params.at( "seconds" ).number( card_.seconds );
		const double rate = params.at( "rate" ).number( card_.rate );
		if ( !( seconds > 0. && rate > 0. ) )
			throw Wrong( "A performance lasts some time and has some steps" );
		const uint64_t steps = std::max<uint64_t>( 1, uint64_t( std::llround( seconds * rate ) ) );
		if ( steps > mostSteps )
			throw Wrong( std::to_string( steps ) + " steps are more than one performance takes, which is " +
						 std::to_string( mostSteps ) );
		const uint64_t every = ( steps + mostFrames - 1 ) / mostFrames;
		const size_t frames = size_t( ( steps + every - 1 ) / every );
		const std::vector<Lane> lanes = this->lanes( params.at( "over" ) );
		// The last interval can be shorter. Pick the nearest recorded step, breaking a tie toward the later one.
		size_t shown = frames - 1;
		if ( params.at( "at" ).isNumber() && frames > 1 ) {
			const double target = std::clamp( params.at( "at" ).number() * rate, 0., double( steps ) );
			const double midpoint = .5 * double( ( frames - 1 ) * every + steps );
			if ( target < midpoint )
				shown = size_t( std::max( 0., std::round( target / double( every ) ) - 1. ) );
		}
		Columns heard( frames );
		Everything whole;
		std::vector<double> at;
		std::vector<size_t> reached;
		// What goes in over time is set before anything is made, since what is made may start from it.
		for ( const Lane& lane : lanes )
			turn( lane.dial, lane.at( 0. ) );
		heard.begin( 0 );
		if ( !make( whole ) ) {
			put( out, whole );
			return;
		}
		moment_.dt = 1. / rate;
		const auto when = [this] { return "At " + describe::detail::real( moment_.seconds, 4 ).text() + " s: "; };
		std::string why, refusal;
		for ( uint64_t step = 0; step < steps && why.empty(); ++step ) {
			moment_.seconds = double( step ) / rate;
			moment_.step = step;
			for ( const Lane& lane : lanes )
				hold( lane.dial, lane.at( moment_.seconds ) );
			const bool kept = ( step + 1 ) % every == 0 || step + 1 == steps;
			const bool full = kept && reached.size() == shown;
			if ( kept )
				heard.begin( reached.size() );
			why = attempt( [&] {
				const Given from = given();
				const auto began = Clock::now();
				// What a step returns is taken in the frames that are kept, and the whole of it in the one whose answer
				// is shown, from the same step: a step cannot be taken twice.
				Both both( heard, whole, kept, full );
				card_.step->tell( from, both );
				callMicros_ += std::chrono::duration<double, std::micro>( Clock::now() - began ).count();
				++calls_;
				if ( refusal.empty() && !both.refusal.empty() && !full )
					refusal = when() + both.refusal;
			} );
			if ( !why.empty() )
				break;
			if ( !kept )
				continue;
			tell( card_.answers, heard );
			if ( full ) {
				tell( card_.answers, whole );
				draw( out );
			}
			reached.push_back( reached.size() );
			at.push_back( double( step + 1 ) / rate );
			if ( spent() > longestRun )
				break;
		}
		if ( !why.empty() )
			whole.refused( {}, when() + why );
		else if ( !refusal.empty() && !whole.faults.size() )
			whole.refused( {}, refusal );
		Json x = Json::array();
		for ( const double each : at )
			x.push( Columns::shortened( each ) );
		Json curves = Json::object().set( "along", "seconds" ).set( "x", std::move( x ) ).set( "values", heard.json( reached ) );
		if ( at.size() < frames )
			curves.set( "stopped", Json::object()
									   .set( "reached", Columns::shortened( at.empty() ? 0. : at.back() ) )
									   .set( "of", Columns::shortened( double( steps ) / rate ) ) );
		if ( at.resize( frames, 0. ); true ) {
			if ( Json faults = heard.faults( reached, at ); faults.size() )
				curves.set( "faults", std::move( faults ) );
		}
		out.set( "curves", std::move( curves ) );
		put( out, whole );
	}

	// Hears a step for the frames, and the whole of the one that is shown.
	class Both final : public Listener {
	public:
		Both( Columns& frames, Everything& shown, bool kept, bool full )
			: frames_( frames ), shown_( shown ), kept_( kept ), full_( full ) {}
		[[nodiscard]] bool wantsWhole() const noexcept override { return full_; }
		[[nodiscard]] bool wantsNumbers() const noexcept override { return kept_; }
		void value( const std::string& name, Json given ) override { shown_.value( name, std::move( given ) ); }
		void number( const std::string& name, double value ) override { frames_.number( name, value ); }
		void cut( const std::string& name, size_t count ) override { shown_.cut( name, count ); }
		void refused( const std::string& name, std::string why ) override {
			if ( refusal.empty() )
				refusal = why;
			if ( full_ )
				shown_.refused( name, why );
			if ( kept_ )
				frames_.refused( name, std::move( why ) );
		}
		// What the step would not do, also in a step that no frame is kept of.
		std::string refusal;

	private:
		Columns& frames_;
		Everything& shown_;
		bool kept_, full_;
	};

	// Sets an input during a performance: what was made goes on as it is.
	void hold( const Dial& dial, double value ) {
		if ( !card_.inputs[size_t( dial.input )].set( inputs_[size_t( dial.input )].get(), dial.field, value ) )
			throw Wrong( dial.name + " cannot be set from here" );
	}

	const Card& card_;
	Project& project_;
	Json rules_;
	std::string configFile_, configRefusal_;
	Json configValues_ = Json::object();
	std::shared_ptr<void> config_;
	std::vector<std::shared_ptr<void>> inputs_;
	Held thing_;
	Moment moment_;
	Scratch scratch_;
	Clock::time_point began_;
	double makeMicros_ = 0., callMicros_ = 0.;
	uint64_t made_ = 0, calls_ = 0;
};

} // namespace orra::bench
