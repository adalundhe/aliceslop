#pragma once

// What a number is measured in, read from its name.
//
// The engine writes a unit at the end of a name: temperatureK, outTanCmPerSec, posture_regen_delay_sec. This
// table is the whole rule and the only place the bindings keep it. The names of a struct's fields and the keys
// of a config file are read by the same one, word by word, so KgM3 and kg_m3 are the same unit.
//
// A name that says no unit has none, and a name that could be read two ways has none either, unless another
// word in it settles which: torqueNm is newton metres and wavelengthNm is nanometres. A wrong unit beside a
// number is worse than a missing one.

#include <algorithm>
#include <cctype>
#include <cstddef>
#include <initializer_list>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace orra::bench {

struct Measure {
	// The name with the unit taken off, and the unit as it is written beside a number. A share of a whole is
	// written 0..1, as the engine's guides write it.
	std::string stem, unit;
};

namespace detail {

struct Word {
	std::string text; // in lower case
	size_t at = 0;	  // where it begins in the name
};

// "outTanCmPerSec" and "out_tan_cm_per_sec" are both out, tan, cm, per, sec. Capitals that run together are
// one word up to the last of them when a small letter follows: MmHr is mm, hr and KPa is k, pa.
[[nodiscard]] inline std::vector<Word> wordsOf( std::string_view name ) {
	std::vector<Word> out;
	const auto upper = []( char c ) { return c >= 'A' && c <= 'Z'; };
	const auto lower = []( char c ) { return c >= 'a' && c <= 'z'; };
	for ( size_t i = 0; i < name.size(); ++i ) {
		const char c = name[i];
		if ( c == '_' || c == '.' || c == '-' ) {
			if ( !out.empty() && !out.back().text.empty() )
				out.push_back( { {}, i + 1 } );
			continue;
		}
		const bool begins = out.empty() || ( upper( c ) && i && !upper( name[i - 1] ) ) ||
							( upper( c ) && i && upper( name[i - 1] ) && i + 1 < name.size() && lower( name[i + 1] ) );
		if ( begins && ( out.empty() || !out.back().text.empty() ) )
			out.push_back( { {}, i } );
		out.back().text.push_back( char( std::tolower( static_cast<unsigned char>( c ) ) ) );
	}
	if ( !out.empty() && out.back().text.empty() )
		out.pop_back();
	return out;
}

struct Ending {
	// The words the name ends in, one space between them.
	std::string_view words, unit;
	// When given, one of these words has to be somewhere before them.
	std::string_view only = {};
};

[[nodiscard]] inline bool names( std::string_view list, std::string_view word ) noexcept {
	for ( size_t from = 0; from <= list.size(); ) {
		const size_t to = std::min( list.find( ' ', from ), list.size() );
		if ( list.substr( from, to - from ) == word )
			return true;
		from = to + 1;
	}
	return false;
}

// The longer endings first, so that no name is read by the last word of a longer unit.
inline constexpr Ending endings[] = {
	{ "nm per rad", "N·m/rad" },
	{ "kg m2 s", "kg/(m²·s)" },
	{ "kgm2s", "kg/(m²·s)" },
	{ "mm per hr", "mm/h" },
	{ "cm per sec", "cm/s" },
	{ "mm per sec", "mm/s" },
	{ "m per sec", "m/s" },
	{ "rad per sec", "rad/s" },
	{ "deg per sec", "°/s" },
	{ "m per s", "m/s" },
	{ "w per kg", "W/kg" },
	{ "j per kg", "J/kg" },
	{ "w per k", "W/K" },
	{ "k per s", "K/s" },
	{ "per sec", "1/s" },
	{ "per s", "1/s" },
	{ "per m", "1/m" },
	{ "per k", "1/K" },
	{ "cm s2", "cm/s²" },
	{ "kg m3", "kg/m³" },
	{ "kgm3", "kg/m³" },
	{ "kg m2", "kg·m²", "inertia" },
	{ "kg m2", "kg/m²" },
	{ "jkg k", "J/(kg·K)" },
	{ "j kg", "J/kg" },
	{ "jkg", "J/kg" },
	{ "g kg", "g/kg" },
	{ "gkg", "g/kg" },
	{ "mm hr", "mm/h" },
	{ "cm s", "cm/s" },
	{ "rad s", "rad/s" },
	{ "deg s", "°/s" },
	{ "w m2", "W/m²" },
	{ "wm2", "W/m²" },
	{ "j m2", "J/m²" },
	{ "jm2", "J/m²" },
	{ "pa s", "Pa·s" },
	{ "k pa", "kPa" },
	{ "m pa", "MPa" },
	{ "g pa", "GPa" },
	{ "kpa", "kPa" },
	{ "mpa", "MPa" },
	{ "pa", "Pa" },
	{ "mps2", "m/s²" },
	{ "cmps", "cm/s" },
	{ "mps", "m/s" },
	{ "rads", "rad/s", "angular omega spin" },
	{ "seconds", "s" },
	{ "sec", "s" },
	{ "ms", "ms" },
	{ "micros", "µs" },
	{ "us", "µs" },
	{ "ns", "ns", "time duration timestamp start end cpu gpu elapsed budget mean total p50 p95 p99" },
	{ "ns", "N·s", "impulse momentum margin jump push" },
	{ "s", "s", "time dt duration delay age period tau interval window" },
	{ "hr", "h" },
	{ "khz", "kHz" },
	{ "hz", "Hz" },
	{ "fps", "fps" },
	{ "bpm", "bpm" },
	{ "degrees", "°" },
	{ "deg", "°" },
	{ "rad", "rad" },
	{ "kelvin", "K" },
	{ "k", "K", "temp temperature cct boiling freezing dew ambient air surface skin min max reference mean absolute" },
	{ "celsius", "°C" },
	{ "c", "°C", "temp temperature ambient air skin core dew" },
	{ "kg", "kg" },
	{ "nm", "N·m", "torque moment stiffness rigidity" },
	{ "nm", "N/m", "tension" },
	{ "nm", "nm", "wavelength lambda film center sigma peak width step min max first last" },
	{ "um", "µm" },
	{ "mm2", "mm²" },
	{ "cm2", "cm²" },
	{ "m2", "m²", "area" },
	{ "m3", "m³", "volume" },
	{ "mm", "mm" },
	{ "cm", "cm" },
	{ "km", "km" },
	{ "m", "m" },
	{ "ml", "ml" },
	{ "lux", "lx" },
	{ "nits", "cd/m²" },
	{ "lumens", "lm" },
	{ "db", "dB" },
	{ "ev", "EV" },
	{ "px", "px" },
	{ "pct", "%" },
	{ "percent", "%" },
	{ "bytes", "bytes" },
	{ "n", "N", "force thrust load drag lift tension" },
	{ "j", "J" },
	{ "w", "W", "power radiant" },
};

} // namespace detail

[[nodiscard]] inline Measure measureOf( std::string_view name ) {
	// Only the last part of a dotted name says what the number is.
	if ( const size_t dot = name.rfind( '.' ); dot != std::string_view::npos )
		name.remove_prefix( dot + 1 );
	if ( name.size() > 2 && name.ends_with( "01" ) ) {
		std::string_view stem = name.substr( 0, name.size() - 2 );
		while ( stem.ends_with( '_' ) )
			stem.remove_suffix( 1 );
		return { std::string( stem ), "0..1" };
	}
	const std::vector<detail::Word> words = detail::wordsOf( name );
	// A name that is nothing but a unit spelled out, such as kelvin, says what it is measured in by itself.
	if ( words.size() == 1 ) {
		for ( const auto& [word, unit] : { std::pair{ "kelvin", "K" }, std::pair{ "celsius", "°C" },
										   std::pair{ "seconds", "s" }, std::pair{ "degrees", "°" },
										   std::pair{ "radians", "rad" }, std::pair{ "percent", "%" } } ) {
			if ( words.front().text == word )
				return { std::string( name ), unit };
		}
	}
	for ( const detail::Ending& ending : detail::endings ) {
		const size_t count = size_t( 1 + std::count( ending.words.begin(), ending.words.end(), ' ' ) );
		// What the unit is of has to be named too: a field called m is not a metre.
		if ( words.size() <= count )
			continue;
		const size_t first = words.size() - count;
		bool same = true;
		size_t from = 0;
		for ( size_t i = 0; i < count && same; ++i ) {
			const size_t to = std::min( ending.words.find( ' ', from ), ending.words.size() );
			same = words[first + i].text == ending.words.substr( from, to - from );
			from = to + 1;
		}
		if ( !same )
			continue;
		if ( !ending.only.empty() &&
			 std::none_of( words.begin(), words.begin() + std::ptrdiff_t( first ),
						   [&]( const detail::Word& word ) { return detail::names( ending.only, word.text ); } ) )
			continue;
		std::string_view stem = name.substr( 0, words[first].at );
		while ( stem.ends_with( '_' ) )
			stem.remove_suffix( 1 );
		return { std::string( stem ), std::string( ending.unit ) };
	}
	return { std::string( name ), {} };
}

// Whether a unit is one of length, which is what makes three numbers a place and not a speed.
[[nodiscard]] inline bool isLength( std::string_view unit ) noexcept {
	return unit == "cm" || unit == "m" || unit == "mm" || unit == "km";
}

} // namespace orra::bench
