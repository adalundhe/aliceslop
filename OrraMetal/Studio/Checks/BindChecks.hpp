#pragma once

// The bindings program, worked as Studio works it. Port of bind-check.py (Saved/OrraMetal/Studio/research/
// python-originals), with its numbers and tolerances: every binding is described and run and held to what a binding
// has to do, and a dozen of them to a number worked out by hand from the engine's own formula or test.
//
// A binding fails when it does not answer, gives two answers to one request, takes a value it should refuse, refuses
// one without saying why, or is longer or larger than it may be. One whose first chart is flat, that answers with
// nothing but zeros, or whose wording is not the app's, fails nothing: somebody should look at it. Its case says so
// beside its name, and the last case counts them as the original's last line does.
//
// main.mm takes no options of a suite's own, so the original's two come from the environment:
//   STUDIO_CHECKS_ONLY="Physics/Thermo AI"   only the bindings of these ids, or of ids that begin so; the worked-out
//                                            values are then left out, as --only leaves them out
//   STUDIO_CHECKS_SHOW=1                     also print what came out, as it comes, for whoever wrote a binding to
//                                            read as somebody who knows the field would

#include "Checks/Check.hpp"

#include <algorithm>
#include <charconv>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <map>
#include <optional>
#include <set>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <wctype.h>
#include <xlocale.h>

namespace orra::studio::checks {

namespace bindcheck {

// What a binding may take, as the original has it: two seconds a run, and a second and a half more for the way there
// and back; 400 places along a chart, a grid of 96 by 96, and 600 frames of a performance.
inline constexpr double longest = 2.0;
inline constexpr size_t points = 400, cells = 96 * 96, frames = 600;

// What is wrong with a binding. The first thing wrong ends its case, as it ends the original's check of it.
struct Problem : std::runtime_error {
	using std::runtime_error::runtime_error;
};

// What a binding needs that this machine has not. Its case is skipped.
struct Missing : std::runtime_error {
	using std::runtime_error::runtime_error;
};

inline void hold( bool holds, const std::string& what ) {
	if ( !holds )
		throw Problem( what );
}

// --- Values as the original reads and writes them, so that the two can be read side by side ------------------------

// Whether a value counts as true where the original asks: nothing, zero, and an empty text, list or record do not.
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
		case Json::Kind::Array:
		case Json::Kind::Object:
			return value.size() != 0;
	}
	return false;
}

// A number, where a switch counts as 0 or 1, as it does in the original's sums.
[[nodiscard]] inline std::optional<double> numberOf( const Json& value ) {
	if ( value.isNumber() )
		return value.number();
	if ( value.isBool() )
		return value.boolean() ? 1. : 0.;
	return std::nullopt;
}

// Whether two values are equal as the original compares them: numbers by value whatever their kind, a switch as 0 or
// 1 beside a number, and records whatever the order of their members.
[[nodiscard]] inline bool same( const Json& a, const Json& b ) {
	const bool aCounts = a.isNumber() || a.isBool(), bCounts = b.isNumber() || b.isBool();
	if ( aCounts && bCounts ) {
		if ( a.isBool() && b.isBool() )
			return a.boolean() == b.boolean();
		if ( a.isInt() && b.isInt() )
			return a.integer() == b.integer();
		return *numberOf( a ) == *numberOf( b );
	}
	if ( a.kind() != b.kind() )
		return false;
	switch ( a.kind() ) {
		case Json::Kind::Null:
			return true;
		case Json::Kind::String:
			return a.string() == b.string();
		case Json::Kind::Array:
			if ( a.size() != b.size() )
				return false;
			for ( size_t at = 0; at < a.size(); ++at )
				if ( !same( a.items()[at], b.items()[at] ) )
					return false;
			return true;
		case Json::Kind::Object:
			if ( a.size() != b.size() )
				return false;
			for ( const auto& [key, value] : a.members() ) {
				const Json* other = b.find( key );
				if ( !other || !same( value, *other ) )
					return false;
			}
			return true;
		default:
			return false;
	}
}

// One character of UTF-8 text, and how many bytes it takes.
[[nodiscard]] inline std::pair<char32_t, size_t> character( std::string_view text, size_t at ) {
	const auto lead = static_cast<unsigned char>( text[at] );
	size_t length = lead < 0x80 ? 1 : ( lead >> 5 ) == 0x6 ? 2 : ( lead >> 4 ) == 0xe ? 3 : ( lead >> 3 ) == 0x1e ? 4 : 1;
	if ( at + length > text.size() )
		length = 1;
	char32_t code = length == 1 ? lead : lead & ( 0x7fu >> length );
	for ( size_t i = 1; i < length; ++i )
		code = ( code << 6 ) | ( static_cast<unsigned char>( text[at + i] ) & 0x3fu );
	return { code, length };
}

// A number that is not whole, as Python writes a float: the fewest digits that read back the same, with a point, and
// with an exponent only when it is very large or very small.
[[nodiscard]] inline std::string decimal( double value ) {
	if ( std::isnan( value ) )
		return "nan";
	if ( std::isinf( value ) )
		return value < 0 ? "-inf" : "inf";
	char buffer[64];
	const auto scientific = std::to_chars( buffer, buffer + sizeof buffer, value, std::chars_format::scientific );
	const std::string_view written( buffer, size_t( scientific.ptr - buffer ) );
	const char* from = written.data() + written.find( 'e' ) + 1;
	if ( *from == '+' )
		++from;
	int exponent = 0;
	(void)std::from_chars( from, written.data() + written.size(), exponent );
	if ( exponent < -4 || exponent >= 16 )
		return std::string( written );
	const auto fixed = std::to_chars( buffer, buffer + sizeof buffer, value, std::chars_format::fixed );
	std::string out( buffer, fixed.ptr );
	if ( out.find( '.' ) == std::string::npos )
		out += ".0";
	return out;
}

[[nodiscard]] inline std::string oneDecimal( double value ) {
	char buffer[64];
	std::snprintf( buffer, sizeof buffer, "%.1f", value );
	return buffer;
}

[[nodiscard]] inline std::string sixFigures( double value ) {
	char buffer[64];
	std::snprintf( buffer, sizeof buffer, "%.6g", value );
	return buffer;
}

// Text in quotes, as Python shows a string inside a list or a record.
inline void quoted( std::string_view text, std::string& out ) {
	const char quote = text.find( '\'' ) != std::string_view::npos && text.find( '"' ) == std::string_view::npos ? '"' : '\'';
	out.push_back( quote );
	for ( size_t at = 0; at < text.size(); ) {
		const auto [code, length] = character( text, at );
		if ( code == char32_t( quote ) || code == U'\\' ) {
			out.push_back( '\\' );
			out.push_back( char( code ) );
		} else if ( code == U'\t' ) {
			out += "\\t";
		} else if ( code == U'\n' ) {
			out += "\\n";
		} else if ( code == U'\r' ) {
			out += "\\r";
		} else if ( code < 0x20 || code == 0x7f || ( code >= 0x80 && code <= 0xa0 ) || code == 0xad ) {
			char buffer[8];
			std::snprintf( buffer, sizeof buffer, "\\x%02x", unsigned( code ) );
			out += buffer;
		} else {
			out.append( text.substr( at, length ) );
		}
		at += length;
	}
	out.push_back( quote );
}

// A value as Python shows it inside a message: None, True, 'text', [1, 2.5], {'key': 'value'}.
inline void represent( const Json& value, std::string& out ) {
	switch ( value.kind() ) {
		case Json::Kind::Null:
			out += "None";
			break;
		case Json::Kind::Bool:
			out += value.boolean() ? "True" : "False";
			break;
		case Json::Kind::Int:
			out += std::to_string( value.integer() );
			break;
		case Json::Kind::Number:
			out += decimal( value.number() );
			break;
		case Json::Kind::String:
			quoted( value.string(), out );
			break;
		case Json::Kind::Array: {
			out.push_back( '[' );
			bool first = true;
			for ( const Json& item : value.items() ) {
				out += first ? "" : ", ";
				first = false;
				represent( item, out );
			}
			out.push_back( ']' );
			break;
		}
		case Json::Kind::Object: {
			out.push_back( '{' );
			bool first = true;
			for ( const auto& [key, each] : value.members() ) {
				out += first ? "" : ", ";
				first = false;
				quoted( key, out );
				out += ": ";
				represent( each, out );
			}
			out.push_back( '}' );
			break;
		}
	}
}

// A value as the original prints it in a sentence: text as itself, and anything else as Python shows it.
[[nodiscard]] inline std::string spoken( const Json& value ) {
	if ( value.isString() )
		return std::string( value.string() );
	std::string out;
	represent( value, out );
	return out;
}

// A value as Python's json.dumps writes it, for what --show prints: spaces after the commas and colons, and only
// ASCII.
inline void dumped( const Json& value, std::string& out ) {
	switch ( value.kind() ) {
		case Json::Kind::Null:
			out += "null";
			break;
		case Json::Kind::Bool:
			out += value.boolean() ? "true" : "false";
			break;
		case Json::Kind::Int:
			out += std::to_string( value.integer() );
			break;
		case Json::Kind::Number:
			out += decimal( value.number() );
			break;
		case Json::Kind::String: {
			const std::string_view text = value.string();
			out.push_back( '"' );
			for ( size_t at = 0; at < text.size(); ) {
				const auto [code, length] = character( text, at );
				at += length;
				const char* escaped = code == U'"'	  ? "\\\""
									  : code == U'\\' ? "\\\\"
									  : code == U'\n' ? "\\n"
									  : code == U'\r' ? "\\r"
									  : code == U'\t' ? "\\t"
									  : code == U'\b' ? "\\b"
									  : code == U'\f' ? "\\f"
													  : nullptr;
				char buffer[16];
				if ( escaped ) {
					out += escaped;
				} else if ( code >= 0x20 && code <= 0x7e ) {
					out.push_back( char( code ) );
				} else if ( code < 0x10000 ) {
					std::snprintf( buffer, sizeof buffer, "\\u%04x", unsigned( code ) );
					out += buffer;
				} else {
					const unsigned past = unsigned( code ) - 0x10000u;
					std::snprintf( buffer, sizeof buffer, "\\u%04x\\u%04x", 0xd800u | ( past >> 10 ), 0xdc00u | ( past & 0x3ffu ) );
					out += buffer;
				}
			}
			out.push_back( '"' );
			break;
		}
		case Json::Kind::Array: {
			out.push_back( '[' );
			bool first = true;
			for ( const Json& item : value.items() ) {
				out += first ? "" : ", ";
				first = false;
				dumped( item, out );
			}
			out.push_back( ']' );
			break;
		}
		case Json::Kind::Object: {
			out.push_back( '{' );
			bool first = true;
			for ( const auto& [key, each] : value.members() ) {
				out += first ? "" : ", ";
				first = false;
				dumped( Json( key ), out );
				out += ": ";
				dumped( each, out );
			}
			out.push_back( '}' );
			break;
		}
	}
}

[[nodiscard]] inline std::string joined( const std::vector<std::string>& parts, std::string_view between, size_t most ) {
	std::string out;
	for ( size_t at = 0; at < parts.size() && at < most; ++at ) {
		if ( at )
			out += between;
		out += parts[at];
	}
	return out;
}

// How many words a purpose has, split where Python's str.split() splits.
[[nodiscard]] inline size_t wordsIn( std::string_view text ) {
	const auto spacing = []( char32_t c ) {
		return ( c >= 0x09 && c <= 0x0d ) || ( c >= 0x1c && c <= 0x20 ) || c == 0x85 || c == 0xa0 || c == 0x1680 ||
			   ( c >= 0x2000 && c <= 0x200a ) || c == 0x2028 || c == 0x2029 || c == 0x202f || c == 0x205f || c == 0x3000;
	};
	size_t count = 0;
	bool inWord = false;
	for ( size_t at = 0; at < text.size(); ) {
		const auto [code, length] = character( text, at );
		at += length;
		if ( spacing( code ) ) {
			inWord = false;
		} else if ( !inWord ) {
			inWord = true;
			++count;
		}
	}
	return count;
}

// Whether a purpose begins with a capital, in any script.
[[nodiscard]] inline bool beginsUpper( std::string_view text ) {
	if ( text.empty() )
		return false;
	const char32_t code = character( text, 0 ).first;
	if ( code < 0x80 )
		return code >= U'A' && code <= U'Z';
	static const locale_t unicode = ::newlocale( LC_CTYPE_MASK, "en_US.UTF-8", nullptr );
	return unicode && ::iswupper_l( static_cast<wint_t>( code ), unicode ) != 0;
}

// --- What a binding says of itself ---------------------------------------------------------------------------------

// Names with the value or rule under each, in the order they came.
using Named = std::vector<std::pair<std::string, const Json*>>;

// Every plain value of an answer, under its dotted name.
inline void leaves( const Json& value, const std::string& name, Named& out ) {
	if ( value.isObject() ) {
		for ( const auto& [key, each] : value.members() )
			leaves( each, name.empty() ? key : name + "." + key, out );
	} else if ( value.isArray() ) {
		for ( size_t at = 0; at < value.size(); ++at )
			leaves( value.items()[at], name + "[" + std::to_string( at ) + "]", out );
	} else {
		out.emplace_back( name, &value );
	}
}

[[nodiscard]] inline Named leavesOf( const Json& value ) {
	Named out;
	leaves( value, "", out );
	return out;
}

inline void walk( const Json& rule, const std::string& lead, bool lists, Named& out, std::map<std::string, size_t>& seen ) {
	for ( const auto& [key, each] : rule.at( "properties" ).members() ) {
		const std::string name = lead.empty() ? key : lead + "." + key;
		if ( each.at( "type" ).string() == "object" ) {
			walk( each, name, lists, out, seen );
			continue;
		}
		if ( const auto [place, fresh] = seen.emplace( name, out.size() ); fresh )
			out.emplace_back( name, &each );
		else
			out[place->second].second = &each;
		if ( lists )
			walk( each.at( "items" ), name, lists, out, seen );
	}
}

// Every input by its dotted name, with its rule, or everything that comes out. What the records of a list hold has no
// name of its own to ask by, and is there only when asked for.
[[nodiscard]] inline Named rules( const Json& described, std::string_view side = "input", bool lists = false ) {
	Named out;
	std::map<std::string, size_t> seen;
	walk( described.at( side ), "", lists, out, seen );
	return out;
}

// {"a": {"b": value}} out of "a.b".
[[nodiscard]] inline Json nested( std::string_view name, Json value ) {
	std::vector<std::string_view> parts;
	for ( size_t from = 0;; ) {
		const size_t dot = name.find( '.', from );
		parts.push_back( name.substr( from, dot == std::string_view::npos ? std::string_view::npos : dot - from ) );
		if ( dot == std::string_view::npos )
			break;
		from = dot + 1;
	}
	for ( auto part = parts.rbegin(); part != parts.rend(); ++part )
		value = Json::object().set( std::string( *part ), std::move( value ) );
	return value;
}

// The least and the most of the numbers in a list, the first of each where two are equal.
[[nodiscard]] inline std::pair<const Json*, const Json*> spread( const Json& values ) {
	const Json *low = nullptr, *high = nullptr;
	for ( const Json& value : values.items() ) {
		const std::optional<double> number = numberOf( value );
		if ( !number )
			continue;
		if ( !low || *number < *numberOf( *low ) )
			low = &value;
		if ( !high || *number > *numberOf( *high ) )
			high = &value;
	}
	return { low, high };
}

// --- The program --------------------------------------------------------------------------------------------------

// The bindings program on a socket of its own, as Studio starts it, and one client of it. A request it leaves
// unanswered ends the case that made it, and the next request starts the program again, so that one binding cannot
// take the rest with it.
class Program {
public:
	struct Reply {
		Json result;
		bool refused = false;
		std::string message;
		double seconds = 0.;
	};

	explicit Program( const Where& where ) : where_( where ) {}

	[[nodiscard]] bool start( std::string& why ) {
		broken_ = true;
		if ( !helper_.start( where_, {}, &why ) )
			return false;
		const JsonRpcResponse hello = helper_.hello();
		if ( !hello.ok() ) {
			why = "rpc.hello: " + whyNot( hello );
			return false;
		}
		broken_ = false;
		return true;
	}

	// What it answered, or what it refused in its own words, and how long that took with the reading of it.
	[[nodiscard]] Reply ask( std::string_view method, const Json& params ) {
		if ( broken_ ) {
			std::string why;
			if ( !start( why ) )
				throw Problem( std::string( method ) + ": the program did not start again: " + why );
		}
		Reply reply;
		const auto began = std::chrono::steady_clock::now();
		const JsonRpcResponse response = helper_.call( method, params.text() );
		if ( response.transportOk && response.hasError ) {
			reply.refused = true;
			reply.message = response.errorMessage;
		} else if ( response.ok() ) {
			auto read = Json::parse( response.rawJson, 256 );
			if ( !read )
				throw Problem( std::string( method ) + ": an answer that does not read: " + read.error().message );
			reply.result = read.value().at( "result" );
		} else {
			broken_ = true;
			// As the original did, with the last of what the program wrote before it went.
			const std::string last = helper_.said();
			throw Problem( std::string( method ) + ": " + whyNot( response ) + ( last.empty() ? "" : " (it said: " + last + ")" ) );
		}
		reply.seconds = std::chrono::duration<double>( std::chrono::steady_clock::now() - began ).count();
		return reply;
	}

	// The same, for a request that has to be answered.
	[[nodiscard]] Json call( std::string_view method, const Json& params, double* seconds = nullptr ) {
		Reply reply = ask( method, params );
		if ( reply.refused )
			throw Problem( std::string( method ) + ": " + reply.message );
		if ( seconds )
			*seconds = reply.seconds;
		return std::move( reply.result );
	}

private:
	const Where& where_;
	Helper helper_;
	bool broken_ = true;
};

// --- One binding ---------------------------------------------------------------------------------------------------

// What --show printed under the line of a binding that passed: each chart that moves, and the start of the answer.
inline void showWhatCameOut( const std::string& name, const Json& told, const Named& moved ) {
	const Json& along = told.at( "curves" );
	const auto& x = along.at( "x" ).items();
	const auto said = []( const Json* value ) { return value ? spoken( *value ) : std::string( "None" ); };
	std::string out = "  show  " + name + "\n";
	for ( const auto& [leaf, values] : moved ) {
		const auto& items = values->items();
		if ( items.empty() )
			continue;
		const auto [low, high] = spread( *values );
		out += "        " + leaf + ": " + spoken( items.front() ) + " to " + spoken( items.back() ) + ", from " + said( low ) +
			   " to " + said( high ) + " along " + spoken( along.at( "along" ) ) + " " +
			   said( x.empty() ? nullptr : &x.front() ) + " to " + said( x.empty() ? nullptr : &x.back() ) + "\n";
	}
	std::string answer;
	dumped( told.at( "answer" ), answer );
	out += "        " + answer.substr( 0, 600 ) + "\n";
	std::cout << out << std::flush;
}

// Holds one binding to what all of them have to do. The first thing wrong is thrown, as is a GPU the machine has not;
// what somebody should look at goes into notes.
inline void examine( Program& program, const Json& card, std::vector<std::string>& notes, bool show ) {
	const std::string name( card.at( "id" ).string() );
	const auto note = [&]( std::string what ) { notes.push_back( std::move( what ) ); };
	const auto request = [&]() { return Json::object().set( "id", name ); };

	hold( !card.has( "fault" ), spoken( card.at( "fault" ) ) );
	const Json described = program.call( "bind.describe", request() );
	hold( !described.at( "config" ).has( "fault" ), spoken( described.at( "config" ).at( "fault" ) ) );
	const Named inputs = rules( described );
	hold( !inputs.empty() || described.has( "config" ), "it has no input and no config, so nothing of it can be tried" );
	for ( const std::string_view side : { "input", "answer" } )
		for ( const auto& [leaf, rule] : rules( described, side, true ) )
			hold( !( rule->at( "enum" ).isArray() && rule->at( "enum" ).size() == 0 ),
				  "has a choice without names to choose from: " + leaf );

	const bool state = truthy( card.at( "state" ) );
	const bool swept = !state && truthy( card.at( "along" ) );
	Json asked = request();
	if ( swept )
		asked.set( "along", card.at( "along" ) ).set( "points", 60 );
	Program::Reply first = program.ask( "bind.run", asked );
	if ( first.refused && first.message.find( "no GPU" ) != std::string::npos )
		throw Missing( "needs a GPU, and this machine has none" );
	hold( !first.refused, "does not run as it stands: " + first.message );
	Json told = std::move( first.result );
	double took = first.seconds;
	hold( !truthy( told.at( "faults" ) ), "is refused as it stands: " + spoken( told.at( "faults" ) ) );
	// A shader that had to be compiled first is not the run's own doing.
	if ( truthy( card.at( "needs" ) ) )
		told = program.call( "bind.run", asked, &took );
	const Json& curves = told.at( "curves" );
	hold( took < longest + 1.5, "took " + oneDecimal( took ) + " s" );
	if ( curves.has( "stopped" ) )
		note( "was stopped after two seconds with " + spoken( curves.at( "stopped" ).at( "reached" ) ) + " of " +
			  spoken( curves.at( "stopped" ).at( "of" ) ) + " done" );
	const Named answer = leavesOf( told.at( "answer" ) );
	hold( told.has( "answer" ) && !answer.empty(), "nothing came out" );
	std::vector<std::string> blank;
	bool numbers = false, notZero = false;
	for ( const auto& [leaf, value] : answer ) {
		if ( value->isNull() )
			blank.push_back( leaf );
		if ( value->isNumber() ) {
			numbers = true;
			notZero = notZero || value->number() != 0.;
		}
	}
	if ( !blank.empty() )
		note( "has no number for " + joined( blank, ", ", 4 ) );
	if ( numbers && !notZero )
		note( "answers with nothing but zeros" );

	// The same request, the same answer. A run that was stopped may have got further the second time.
	if ( !curves.has( "stopped" ) ) {
		const Json again = program.call( "bind.run", asked );
		if ( !same( again, told ) ) {
			std::map<std::string, const Json*> before, after;
			for ( const auto& [leaf, value] : leavesOf( told ) )
				before[leaf] = value;
			for ( const auto& [leaf, value] : leavesOf( again ) )
				after[leaf] = value;
			std::set<std::string> names;
			for ( const auto& each : before )
				names.insert( each.first );
			for ( const auto& each : after )
				names.insert( each.first );
			static const Json nothing;
			std::vector<std::string> differs;
			for ( const std::string& leaf : names ) {
				const auto a = before.find( leaf ), b = after.find( leaf );
				if ( !same( a == before.end() ? nothing : *a->second, b == after.end() ? nothing : *b->second ) )
					differs.push_back( leaf );
			}
			hold( false, "gave two answers to one request, in " + joined( differs, ", ", 4 ) );
		}
	}

	Named moved;
	for ( const auto& [leaf, value] : curves.at( "values" ).members() )
		if ( value.isArray() )
			moved.emplace_back( leaf, &value );
	if ( truthy( curves ) ) {
		const size_t places = curves.at( "x" ).size();
		hold( places <= ( state ? frames : points ), "has " + std::to_string( places ) + " places along its chart" );
		hold( std::all_of( moved.begin(), moved.end(), [&]( const auto& each ) { return each.second->size() == places; } ),
			  "has a curve that is not as long as its axis" );
		if ( moved.empty() )
			note( "has a first chart that is flat, along " +
				  ( truthy( card.at( "along" ) ) ? spoken( card.at( "along" ) ) : std::string( "seconds" ) ) );
	} else {
		// Without a chart of its own, the first number that goes in has to move what comes out.
		const auto numeric = std::find_if( inputs.begin(), inputs.end(), []( const auto& each ) {
			return each.second->at( "type" ).string() == "number" && each.second->has( "x-span" );
		} );
		if ( numeric != inputs.end() ) {
			const auto& [leaf, rule] = *numeric;
			const Json& span = rule->at( "x-span" );
			hold( span.isArray() && span.size() == 2, "has a span for " + leaf + " that is not two numbers" );
			const Json& low = span.items()[0];
			const Json& high = span.items()[1];
			const Json& other = same( rule->at( "default" ), low ) ? high : low;
			const Program::Reply changed = program.ask( "bind.run", request().set( "input", nested( leaf, other ) ) );
			hold( !changed.refused, "does not run with " + leaf + " " + spoken( other ) + ": " + changed.message );
			hold( !same( changed.result.at( "answer" ), told.at( "answer" ) ), "does not change with " + leaf );
		}
	}

	// A bound on how much may be asked for, whatever is asked.
	if ( swept ) {
		const Program::Reply many = program.ask( "bind.run", request().set( "along", card.at( "along" ) ).set( "points", 100000 ) );
		hold( many.refused, "takes a hundred thousand points" );
		const Json most = program.call( "bind.run", request().set( "along", card.at( "along" ) ).set( "points", points ) );
		hold( most.at( "curves" ).at( "x" ).size() <= points, "gave more places than it may" );
	}
	const std::string along( card.at( "along" ).string() );
	const auto second = std::find_if( inputs.begin(), inputs.end(), [&]( const auto& each ) {
		return each.second->at( "type" ).string() == "number" && !( card.at( "along" ).isString() && each.first == along ) &&
			   each.first.find( '[' ) == std::string::npos;
	} );
	if ( !moved.empty() && second != inputs.end() && !second->first.empty() && !state ) {
		const Program::Reply grid = program.ask( "bind.run", request()
																 .set( "along", card.at( "along" ) )
																 .set( "points", 2 )
																 .set( "against", second->first )
																 .set( "number", moved.front().first )
																 .set( "columns", 96 )
																 .set( "rows", 96 ) );
		hold( !grid.refused, "has no grid against " + second->first + ": " + grid.message );
		const Json& made = grid.result.at( "grid" );
		hold( grid.seconds < longest + 1.5, "took " + oneDecimal( grid.seconds ) + " s over a grid" );
		const size_t count = made.at( "values" ).size(), wide = made.at( "x" ).size(), high = made.at( "y" ).size();
		hold( made.isObject() && count == wide * high && wide * high <= cells, "has a grid of the wrong size" );
	}

	// A value of the wrong kind is refused by the name of what it was for.
	bool refused = false;
	for ( const auto& [leaf, rule] : inputs ) {
		const std::string_view type = rule->at( "type" ).string();
		Json wrong;
		if ( type == "number" )
			wrong = "much";
		else if ( type == "integer" )
			wrong = "many";
		else if ( type == "string" && rule->has( "enum" ) )
			wrong = "Nonsense";
		else if ( type == "boolean" )
			wrong = 3;
		else
			continue;
		std::string written;
		represent( wrong, written );
		const Program::Reply reply = program.ask( "bind.run", request().set( "input", nested( leaf, wrong ) ) );
		hold( reply.refused, "takes " + written + " for " + leaf );
		const size_t dot = leaf.rfind( '.' );
		const std::string last = dot == std::string::npos ? leaf : leaf.substr( dot + 1 );
		hold( reply.message.find( last ) != std::string::npos,
			  "refuses " + written + " for " + leaf + " without saying of what: " + reply.message );
		refused = true;
		break;
	}
	const Program::Reply stranger = program.ask( "bind.run", request().set( "input", Json::object().set( "noSuchThing", 1 ) ) );
	hold( stranger.refused, "takes an input it does not have" );
	if ( described.has( "config" ) ) {
		const Program::Reply unknown = program.ask( "bind.run", request().set( "config", Json::object().set( "no_such_key", 1 ) ) );
		hold( unknown.refused, "takes a config key it does not have" );
		const auto& keys = described.at( "config" ).at( "rules" ).at( "properties" ).members();
		const auto limited = std::find_if( keys.begin(), keys.end(), []( const Json::Member& each ) {
			const std::string_view type = each.second.at( "type" ).string();
			return ( type == "number" || type == "integer" ) && each.second.has( "maximum" );
		} );
		if ( limited != keys.end() ) {
			const Json& most = limited->second.at( "maximum" );
			const Json over = most.isInt() && std::llabs( most.integer() ) < ( int64_t( 1 ) << 61 ) ? Json( most.integer() * 2 + 1 )
																									 : Json( most.number() * 2 + 1 );
			const Program::Reply reply = program.ask( "bind.run", request().set( "config", Json::object().set( limited->first, over ) ) );
			hold( reply.refused && reply.message.find( limited->first ) != std::string::npos, "takes " + limited->first + " over its limit" );
			refused = true;
		}
	}
	hold( refused || inputs.empty(), "refuses nothing that could be tried" );

	const std::string about( card.at( "about" ).string() );
	if ( wordsIn( about ) > 9 || ( !about.empty() && about.back() == '.' ) || !beginsUpper( about ) )
		note( "has a purpose that is not a short noun phrase: " + about );
	if ( show )
		showWhatCameOut( name, told, moved );
}

// --- Numbers worked out by hand -------------------------------------------------------------------------------------

// What a binding answered, or what the original makes of it, and the number it should be.
struct Worked {
	Json value;
	double wanted = 0., tolerance = 0.;
};

// A run that has to be answered, of the binding named, with whatever else is asked.
[[nodiscard]] inline Json runOf( Program& program, std::string_view name, const Json& asked = Json::object() ) {
	Json request = Json::object().set( "id", name );
	for ( const auto& [key, value] : asked.members() )
		request.set( key, value );
	return program.call( "bind.run", request );
}

// A sum as the original makes one: whole while every number is, and otherwise from the first that is not.
[[nodiscard]] inline Json addedUp( const std::vector<Json>& values ) {
	int64_t whole = 0;
	double total = 0.;
	bool fractional = false;
	for ( const Json& value : values ) {
		const std::optional<double> number = numberOf( value );
		if ( !number )
			throw Problem( "cannot add " + spoken( value ) + " to the rest" );
		if ( !fractional && !value.isNumber() )
			whole += value.boolean() ? 1 : 0;
		else if ( !fractional && value.isInt() )
			whole += value.integer();
		else {
			if ( !fractional )
				total = double( whole );
			fractional = true;
			total += *number;
		}
	}
	return fractional ? Json( total ) : Json( whole );
}

// The widest difference between two lists of numbers, place by place, as the original finds it.
[[nodiscard]] inline Json widestGap( const Json& left, const Json& right ) {
	const size_t count = std::min( left.size(), right.size() );
	if ( !left.isArray() || !right.isArray() || count == 0 )
		throw Problem( "there is nothing to compare: max() arg is an empty sequence" );
	Json widest;
	double most = 0.;
	for ( size_t at = 0; at < count; ++at ) {
		const Json &a = left.items()[at], &b = right.items()[at];
		const std::optional<double> x = numberOf( a ), y = numberOf( b );
		if ( !x || !y )
			throw Problem( "cannot take " + spoken( b ) + " from " + spoken( a ) );
		const bool whole = ( a.isInt() || a.isBool() ) && ( b.isInt() || b.isBool() );
		const Json gap = whole ? Json( std::llabs( int64_t( *x ) - int64_t( *y ) ) ) : Json( std::abs( *x - *y ) );
		if ( widest.isNull() || gap.number() > most ) {
			widest = gap;
			most = gap.number();
		}
	}
	return widest;
}

// One worked-out number as a case of its own: its line says what it is, what came out and what was wanted.
template <class Work>
void workOut( TestSuiteReport& report, std::set<std::string>& failed, const std::string& name, const std::string& what, Work&& work ) {
	TestCaseResult result = runCase( name, report.suiteName, [&]( InlineCheckContext& context ) {
		try {
			const Worked got = work( context );
			context.note( what + ": " + spoken( got.value ) + " against " + sixFigures( got.wanted ) );
			const std::optional<double> value = numberOf( got.value );
			context.expect( value && near( *value, got.wanted, got.tolerance ),
							spoken( got.value ) + " is not within " + sixFigures( got.tolerance ) + " of " + sixFigures( got.wanted ) );
		} catch ( const Problem& problem ) {
			context.note( what );
			context.fail( problem.what() );
		} catch ( const Missing& missing ) {
			context.note( what );
			context.skip( missing.what() );
		}
	} );
	if ( result.outcome == TestCaseOutcome::Failed )
		failed.insert( name );
	report.addResult( std::move( result ) );
}

// One number of each of the first bindings, worked out by hand from the engine's own formula or test.
inline void workedOut( TestSuiteReport& report, Program& program, std::set<std::string>& failed ) {
	// Each wanted number is worked out as Python works it out, a multiplication and the addition after it rounded
	// apart, so that it reads the same.
#pragma clang fp contract( off )
	workOut( report, failed, "Physics/Thermo/Enthalpy", "half of the heat of fusion taken at the freezing point leaves half of it ice",
			 [&]( InlineCheckContext& ) {
				 const Json input = Json::object().set( "kelvin", 273.1525 ).set( "heatJ", -333550. / 2 );
				 const Json told = runOf( program, "Physics/Thermo/Enthalpy", Json::object().set( "input", input ) );
				 return Worked{ told.at( "answer" ).at( "phase" ).at( "iceKg" ), 0.5, 1e-3 };
			 } );

	workOut( report, failed, "Physics/Thermo/WaveModes", "sqrt( k ( g + sigma k2 / rho ) tanh( k h ) )", [&]( InlineCheckContext& ) {
		const double k = 60., h = 0.05, rho = 998.2, sigma = 0.0728, g = 9.81;
		const Json told = runOf( program, "Physics/Thermo/WaveModes" );
		return Worked{ told.at( "answer" ).at( "restoringPerS" ), std::sqrt( k * ( g + sigma * k * k / rho ) * std::tanh( k * h ) ), 1e-4 };
	} );

	workOut( report, failed, "Graph/Spring", "1 - ( 1 + w t ) exp( -w t ) after a quarter of a second", [&]( InlineCheckContext& context ) {
		const Json spring = runOf( program, "Graph/Spring" ).at( "config" );
		const double omega = spring.at( "default_omega" ).number(), seconds = 0.25;
		context.expect( same( spring.at( "default_zeta" ), Json( 1 ) ), "the project's springs are no longer critically damped" );
		const Json told = runOf( program, "Graph/Spring", Json::object().set( "seconds", seconds ) );
		return Worked{ told.at( "answer" ).at( "value" ), 1. - ( 1. + omega * seconds ) * std::exp( -omega * seconds ), 1e-5 };
	} );

	// Nothing but a fight: the threat bonus is 0.36 + 0.15 for three or more, and the rise is exponential.
	workOut( report, failed, "AI/PacingAndResponse", "the first step towards an intensity of 0.51", [&]( InlineCheckContext& ) {
		const Json pacing = runOf( program, "AI/PacingAndResponse" ).at( "config" );
		const Json told = runOf( program, "AI/PacingAndResponse",
								 Json::object()
									 .set( "seconds", 1. / 30. )
									 .set( "over", Json::object() )
									 .set( "input", Json::object().set( "activeThreatCount", 3 ).set( "inCombat", true ) ) );
		return Worked{ told.at( "answer" ).at( "intensity01" ),
					   0.51 * ( 1. - std::exp( -pacing.at( "intensity_rise_rate" ).number() / 30. ) ), 1e-5 };
	} );

	workOut( report, failed, "Combat/PostureAndClash", "a longsword of 1.52 + 2.40 kg at 14 m/s, 1.38 near the guard", [&]( InlineCheckContext& ) {
		const Json told = runOf( program, "Combat/PostureAndClash" );
		return Worked{ told.at( "answer" ).at( "momentumANs" ), ( 1.52 + 2.40 ) * 14. * 1.38, 1e-3 };
	} );

	workOut( report, failed, "Color/SpectralEngine", "the x of CIE D65", [&]( InlineCheckContext& ) {
		const Json told = runOf( program, "Color/SpectralEngine", Json::object().set( "input", Json::object().set( "illuminant", "kIlluminantCieD65" ) ) );
		const auto& white = told.at( "answer" ).at( "illuminantXy" ).items();
		return Worked{ white.empty() ? Json() : white.front(), 0.3127, 5e-4 };
	} );

	workOut( report, failed, "Geometry/MeshProcessor#Fracture", "eight pieces of a cubic metre of stone weigh 2400 kg together", [&]( InlineCheckContext& ) {
		const Json told = runOf( program, "Geometry/MeshProcessor#Fracture" );
		std::vector<Json> masses;
		for ( const Json& chunk : told.at( "answer" ).at( "chunks" ).items() )
			masses.push_back( chunk.at( "massKg" ) );
		return Worked{ addedUp( masses ), 2400., 2400. * 0.02 };
	} );

	workOut( report, failed, "Navigation/DynamicNavMesh", "10.5 m to the wall, 5 m over it at 1.15 and 12.5 m on", [&]( InlineCheckContext& context ) {
		const std::string_view mesh = "Navigation/DynamicNavMesh";
		const Json shortest = runOf( program, mesh ).at( "answer" ).at( "totalCost" );
		const Json wide = Json::object().set( "filter", Json::object().set( "agentClearanceM", 2.4 ) );
		const Json around = runOf( program, mesh, Json::object().set( "input", wide ) ).at( "answer" ).at( "totalCost" );
		const std::optional<double> a = numberOf( shortest ), b = numberOf( around );
		context.expect( a && b && *a < *b - 8., "a clearance of 2.4 m does not make the way 8 longer: (" + spoken( shortest ) + ", " + spoken( around ) + ")" );
		const Json wall = Json::object()
							  .set( "minM", Json::array().push( 23 ).push( 0 ).push( 0 ) )
							  .set( "maxM", Json::array().push( 25 ).push( 64 ).push( 3 ) );
		const Json sealed = runOf( program, mesh, Json::object().set( "input", Json::object().set( "link", "None" ).set( "wall", wall ) ) );
		const Json& faults = sealed.at( "faults" );
		context.expect( !faults.items().empty() && faults.items().front().at( "message" ).isString() &&
							faults.items().front().at( "message" ).string() == "PathNotFound",
						"a wall with no way over it does not end in PathNotFound: " + spoken( faults ) );
		return Worked{ shortest, 10.5 + 5. * 1.15 + 12.5, 1e-3 };
	} );

	workOut( report, failed, "Audio/HrtfAmbisonics", "from straight ahead both ears hear the same", [&]( InlineCheckContext& ) {
		const Json ears = runOf( program, "Audio/HrtfAmbisonics", Json::object().set( "input", Json::object().set( "azimuthDeg", 0 ) ) ).at( "answer" );
		return Worked{ widestGap( ears.at( "left" ), ears.at( "right" ) ), 0., 1e-6 };
	} );

	workOut( report, failed, "Input/InputActionSystem", "( ( 0.55 - inner ) / ( outer - inner ) ) to the curve's power", [&]( InlineCheckContext& context ) {
		const Json stick = runOf( program, "Input/InputActionSystem" ).at( "config" ).at( "default_stick" );
		const double inner = stick.at( "inner_dead_zone" ).number(), outer = stick.at( "outer_dead_zone" ).number();
		const double share = ( 0.55 - inner ) / ( outer - inner );
		const std::string_view curve = stick.at( "response_curve" ).string();
		double power = 0.;
		if ( curve == "cubic" )
			power = 3.;
		else if ( curve == "linear" )
			power = 1.;
		else if ( curve == "quadratic" )
			power = 2.;
		else if ( curve == "exponential" )
			power = stick.at( "exponent" ).number();
		else
			throw Problem( "a response curve with no power known: " + spoken( stick.at( "response_curve" ) ) );
		context.expect( stick.at( "dead_zone_mode" ).isString() && stick.at( "dead_zone_mode" ).string() == "scaled_radial",
						"the stick's dead zone is no longer scaled radial: " + spoken( stick ) );
		const Json processed = runOf( program, "Input/InputActionSystem" ).at( "answer" ).at( "processed" );
		return Worked{ processed.items().empty() ? Json() : processed.items().front(),
					   std::pow( share, power ) * stick.at( "sensitivity" ).number(), 1e-5 };
	} );

	// 650 kW/m² into 14800 J/(m²K) for a tenth of a second, before anything is lost that would show.
	workOut( report, failed, "Materials/Frontier/ThermomechanicalPhase", "293.15 K and 650 kW/m² for 0.1 s", [&]( InlineCheckContext& ) {
		const Json told = runOf( program, "Materials/Frontier/ThermomechanicalPhase", Json::object().set( "seconds", 0.1 ) );
		return Worked{ told.at( "answer" ).at( "temperatureK" ), 293.15 + 65000. / 14800., 0.05 };
	} );

	workOut( report, failed, "Persistence/Frontier/AtomicSaveJournal", "the third save is damaged, so the second comes back", [&]( InlineCheckContext& context ) {
		const Json saved = runOf( program, "Persistence/Frontier/AtomicSaveJournal" ).at( "answer" );
		context.expect( truthy( saved.at( "recoveredFromBackup" ) ) && same( saved.at( "totalDiskBytes" ), Json( 4096 + 128 ) ),
						"it is not recovered from its backup in 4096 + 128 bytes: " + spoken( saved ) );
		return Worked{ saved.at( "generation" ), 2., 0. };
	} );

	workOut( report, failed, "Render/FramePacer", "nine milliseconds of work wait out the rest of a 60th", [&]( InlineCheckContext& ) {
		const Json paced = runOf( program, "Render/FramePacer", Json::object().set( "seconds", 1 ) ).at( "answer" );
		const Json& target = paced.at( "step" ).at( "targetFrameMs" );
		if ( !numberOf( target ) || *numberOf( target ) == 0. )
			throw Problem( "its frame lasts " + spoken( target ) + " ms" );
		return Worked{ paced.at( "waitedMs" ), *numberOf( target ) - 9., 0.01 };
	} );

	workOut( report, failed, "Render/Lighting/PhysicalSkyAtmosphere", "a clear noon is 80 to 150 thousand lux", [&]( InlineCheckContext& ) {
		const Json input = Json::object().set( "sunElevationDeg", 80 );
		const Program::Reply sky = program.ask( "bind.run", Json::object().set( "id", "Render/Lighting/PhysicalSkyAtmosphere" ).set( "input", input ) );
		if ( sky.refused )
			throw Missing( "does not run here: " + sky.message );
		if ( truthy( sky.result.at( "faults" ) ) )
			throw Missing( "does not run here: " + spoken( sky.result.at( "faults" ) ) );
		return Worked{ sky.result.at( "answer" ).at( "totalHorizontalLux" ), 115000., 35000. };
	} );
}

// The ids asked for in STUDIO_CHECKS_ONLY, apart by spaces or commas.
[[nodiscard]] inline std::vector<std::string> onlyThese( const char* given ) {
	std::vector<std::string> out;
	std::string word;
	for ( const char* at = given ? given : ""; ; ++at ) {
		if ( *at == '\0' || *at == ',' || *at == ' ' || *at == '\t' || *at == '\n' ) {
			if ( !word.empty() )
				out.push_back( std::move( word ) );
			word.clear();
			if ( *at == '\0' )
				break;
		} else {
			word.push_back( *at );
		}
	}
	return out;
}

} // namespace bindcheck

[[nodiscard]] inline TestSuiteReport bindSuite( const Where& where ) {
	using namespace bindcheck;
	TestSuiteReport report{};
	report.suiteName = "StudioBind";
	const std::vector<std::string> only = onlyThese( std::getenv( "STUDIO_CHECKS_ONLY" ) );
	const char* showing = std::getenv( "STUDIO_CHECKS_SHOW" );
	const bool show = showing && *showing && std::string_view( showing ) != "0";
	Program program( where );

	bool started = false;
	report.addResult( runCase( "starts and answers", report.suiteName, [&]( InlineCheckContext& context ) {
		std::string why;
		started = program.start( why );
		if ( !started )
			context.fail( "did not start: " + why );
	} ) );
	if ( !started )
		return report;

	Json listed;
	std::vector<const Json*> cards;
	report.addResult( runCase( "lists its bindings", report.suiteName, [&]( InlineCheckContext& context ) {
		try {
			listed = program.call( "bind.list", Json::object() );
		} catch ( const Problem& problem ) {
			return context.fail( problem.what() );
		}
		std::set<std::string_view> ids;
		for ( const Json& card : listed.at( "bindings" ).items() ) {
			const std::string_view name = card.at( "id" ).string();
			ids.insert( name );
			if ( only.empty() || std::any_of( only.begin(), only.end(), [&]( const std::string& each ) { return name.starts_with( each ); } ) )
				cards.push_back( &card );
		}
		const size_t all = listed.at( "bindings" ).size();
		context.note( only.empty() ? std::to_string( all ) + " bindings" : std::to_string( cards.size() ) + " of " + std::to_string( all ) + " bindings" );
		context.expect( !cards.empty(), "nothing of that name is bound" );
		context.expect( ids.size() == all, "two bindings share an id" );
	} ) );
	if ( cards.empty() )
		return report;

	std::set<std::string> failed;
	for ( const Json& each : listed.at( "missing" ).items() ) {
		const std::string file = spoken( each.at( "file" ) );
		failed.insert( file );
		report.addResult( runCase( file, report.suiteName, [&]( InlineCheckContext& context ) {
			context.fail( "is not in the program: " + spoken( each.at( "problem" ) ) );
		} ) );
	}

	std::vector<std::pair<std::string, std::string>> notes;
	for ( const Json* card : cards ) {
		const std::string name( card->at( "id" ).string() );
		TestCaseResult result = runCase( name, report.suiteName, [&]( InlineCheckContext& context ) {
			std::vector<std::string> heard;
			std::string unmet;
			try {
				examine( program, *card, heard, show );
			} catch ( const Problem& problem ) {
				context.fail( problem.what() );
			} catch ( const Missing& missing ) {
				unmet = missing.what();
				context.skip( unmet );
			}
			if ( !heard.empty() )
				context.note( joined( heard, "; ", heard.size() ) );
			// The original lists a binding it could not run here among those to look at.
			if ( !unmet.empty() )
				heard.insert( heard.begin(), unmet );
			for ( std::string& what : heard )
				notes.emplace_back( name, std::move( what ) );
		} );
		if ( result.outcome == TestCaseOutcome::Failed )
			failed.insert( name );
		report.addResult( std::move( result ) );
	}

	if ( only.empty() )
		workedOut( report, program, failed );
	else
		report.addResult( runCase( "worked-out values", report.suiteName, [&]( InlineCheckContext& context ) {
			context.skip( "left out with STUDIO_CHECKS_ONLY, as the original leaves them out with --only" );
		} ) );

	report.addResult( runCase( "refuses Nowhere/Nothing", report.suiteName, [&]( InlineCheckContext& context ) {
		try {
			const Program::Reply reply = program.ask( "bind.run", Json::object().set( "id", "Nowhere/Nothing" ) );
			context.expect( reply.refused && reply.message.find( "Nowhere/Nothing" ) != std::string::npos,
							reply.refused ? "refuses it without naming it: " + reply.message : std::string( "answers it" ) );
		} catch ( const Problem& problem ) {
			context.fail( problem.what() );
		}
	} ) );

	// The original's last line, and what somebody should look at.
	report.addResult( runCase( "in all", report.suiteName, [&]( InlineCheckContext& context ) {
		std::set<std::string> looked;
		for ( const auto& each : notes )
			looked.insert( each.first );
		context.note( std::to_string( cards.size() ) + " bindings, " + std::to_string( failed.size() ) + " failed, " +
					  std::to_string( looked.size() ) + " to look at" );
		if ( !notes.empty() )
			context.note( "To look at:" );
		for ( const auto& [who, what] : notes )
			context.note( "      " + who + " " + what );
	} ) );
	return report;
}

} // namespace orra::studio::checks
