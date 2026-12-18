#pragma once
#include "Game/Characters/Locomotion/Approach.hpp"
#include "Game/Enemies/Procession.hpp"
#include <array>
#include <charconv>
#include <stdexcept>
#include <string_view>

namespace orra {
// Compare the displayed values, never simulation time or unrounded
// distance. An incidental encounter hides distance but keeps a local turn.
struct GuidanceKey {
	EncounterCue cue;
	std::string_view label;
	int objective = -1, heading = -1, distance = 0;
	bool metres = false, review = false, recording = false;
	int gateSeconds = 0;
	bool operator==( const GuidanceKey& ) const = default;
};

// The caller supplies the current XY and the actual support level,
// including during flight. Read after both encounter updates.
inline GuidanceKey guidanceKey( const Cast& cast, const Procession& procession, V3 feet, bool review,
								bool recording ) {
	GuidanceKey key;
	key.recording = recording;
	key.cue = procession.current() >= 0 ? procession.prompt() : cast.prompt();
	const bool announcing = !key.cue.instruction.empty();
	if ( review ) {
		key.review = !announcing;
		return key;
	}
	const int next = cast.objective();
	if ( next < 0 )
		return key;
	const auto waypoint = nextApproach( next, feet );
	const V2 delta = waypoint.point.xy - feet.xy;
	const float cm = simd_length( delta );
	if ( !std::isfinite( cm ) || cm > City::width + City::depth )
		throw std::invalid_argument( "Invalid guidance distance" );
	if ( announcing && ( !waypoint.label || cm < 10.f ) )
		return key;
	if ( waypoint.label )
		key.label = waypoint.label;
	if ( cm >= 10.f )
		key.heading = approachHeading( delta );
	if ( !announcing ) {
		key.objective = next;
		if ( next == Cast::provost && cast.campaignLocked() )
			key.gateSeconds = cast.campaignSeconds();
		key.metres = cm >= 100.f;
		if ( key.heading >= 0 )
			key.distance = int( key.metres ? cm / 100.f : cm );
	}
	return key;
}

// The window consumes UTF-8 through %s. Always reserve the terminator
// and reject an oversized addition instead of cutting a prompt or glyph.
class GuidanceText {
public:
	const char* c_str() const { return bytes.data(); }
	std::string_view view() const { return { bytes.data(), used }; }
	void append( std::string_view part ) {
		if ( part.empty() )
			return;
		if ( part.size() >= bytes.size() - used )
			throw std::length_error( "Guidance text too long" );
		used += part.copy( bytes.data() + used, part.size() );
	}
	void append( int value ) {
		const auto end = std::to_chars( bytes.data() + used, bytes.data() + bytes.size() - 1, value );
		if ( end.ec != std::errc{} )
			throw std::length_error( "Guidance number too long" );
		used = size_t( end.ptr - bytes.data() );
	}
	void append( const EncounterCue& cue ) {
		if ( !cue.name.empty() ) {
			append( cue.name );
			if ( cue.total ) {
				append( cue.apparition ? "   " : "  " );
				append( cue.count );
				append( "/" );
				append( cue.total );
			}
			append( cue.apparition ? "    " : "  ·  " );
		}
		append( cue.instruction );
	}

private:
	std::array<char, 192> bytes{};
	size_t used = 0;
};

inline GuidanceText guidanceText( const GuidanceKey& key ) {
	static constexpr std::array points{ "E", "SE", "S", "SW", "W", "NW", "N", "NE" };
	GuidanceText text;
	if ( key.recording )
		text.append( "REC    " );
	if ( !key.cue.instruction.empty() )
		text.append( key.cue );
	else if ( key.review )
		text.append( "Review    1–7 · places    [ ] · witnesses" );
	else if ( key.objective < 0 )
		text.append( "All the bells are still" );
	else
		text.append( Cast::title( key.objective ) );
	if ( !key.label.empty() ) {
		text.append( "   ·   " );
		text.append( key.label );
	}
	if ( key.heading >= 0 ) {
		if ( key.distance ) {
			text.append( "   " );
			text.append( key.distance );
			text.append( key.metres ? " m" : " cm" );
		}
		text.append( " " );
		text.append( points.at( key.heading ) );
	}
	if ( key.gateSeconds == 7200 )
		text.append( "   ·   Continue exploring until the second hour" );
	else if ( key.gateSeconds ) {
		text.append( "   ·   Active travel required " );
		text.append( key.gateSeconds );
		text.append( " s" );
	}
	return text;
}
} // namespace orra
