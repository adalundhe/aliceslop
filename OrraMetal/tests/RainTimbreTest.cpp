#include "Game/Audio/RainTimbre.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <limits>

namespace {
using orra::ambience::RainTimbre;
constexpr unsigned leftSeed = 0x18d3a469u, rightSeed = 0x779abf15u;
constexpr int frames = 96000;

void check( bool condition, const char* name ) {
	if ( !condition ) {
		std::fprintf( stderr, "Rain timbre check failed, %s\n", name );
		std::abort();
	}
}

struct Input {
	float rate, edge, water, gust, eaves, gain;
};
struct Stats {
	double energy = 0, slope = 0, difference = 0;
	float peak = 0, step = 0;
	double rms() const { return std::sqrt( energy / frames ); }
	double roughness() const { return std::sqrt( slope / energy ); }
};
float bounded( float x, float& previous ) {
	check( std::isfinite( x ) && std::abs( x ) < .043001f, "finite field amplitude" );
	check( std::abs( x - previous ) < .026001f, "field step" );
	previous = x;
	return x;
}
// Match RainVoice's gain, edge, water and crossfeed for this isolated measurement.
// Keep directional transmission out so material changes can be heard separately.
Stats measure( const char* name, Input in ) {
	RainTimbre left( leftSeed ), right( rightSeed ), reference( leftSeed );
	float gain = 0, edge = 0, water = 0, previous = 0, lastL = 0, lastR = 0;
	Stats s;
	double stereo = 0;
	for ( int i = 0; i < frames; ++i ) {
		gain += ( in.gain - gain ) * .00063f;
		edge += ( in.edge - edge ) * .00089f;
		water += ( in.water - water ) * .00057f;
		const float a = bounded( left.next( in.rate, edge, water, in.gust, in.eaves ), lastL );
		const float b = bounded( right.next( in.rate, edge, water, in.gust, in.eaves ), lastR );
		const float base = reference.next( in.rate, edge, 0, 0, 0 );
		const float x = gain * ( a + .26f * b );
		s.energy += x * x;
		s.slope += ( x - previous ) * ( x - previous );
		s.difference += ( a - base ) * ( a - base );
		stereo += ( a - b ) * ( a - b );
		s.peak = std::max( s.peak, std::abs( x ) );
		s.step = std::max( s.step, std::abs( x - previous ) );
		previous = x;
	}
	check( s.rms() > .0001 && s.rms() < .020 && stereo > .001, name );
	check( s.peak < .05419f && s.step < .03277f, "crossfeed bound at fixed cue" );
	std::printf( "%s RMS %.6f, peak %.6f, step %.6f, normalized first difference %.3f\n", name, s.rms(), s.peak,
				 s.step, s.roughness() );
	return s;
}
void silenceAndChanges() {
	RainTimbre a( leftSeed ), duplicate( leftSeed );
	for ( int i = 0; i < frames; ++i )
		check( a.next( 0, .8f, 1, 1, 1 ) == 0, "dry silence" );
	float previous = 0;
	constexpr float nan = std::numeric_limits<float>::quiet_NaN();
	constexpr float inf = std::numeric_limits<float>::infinity();
	for ( int i = 0; i < frames; ++i ) {
		const float t = ( i / 389 ) % 2 ? 1.f : 0.f;
		const float rate = ( i / 541 ) % 2 ? .01f : 1.f;
		const float sample = a.next( rate, t, 1.f - t, t, 1.f - t );
		check( sample == duplicate.next( rate, t, 1.f - t, t, 1.f - t ), "dry calls consumed stream" );
		bounded( sample, previous );
	}
	for ( int i = 0; i < 12000; ++i )
		bounded( a.next( i % 2 ? inf : nan, -inf, nan, inf, -1.f ), previous );
	for ( int i = 0; i < 12000; ++i )
		bounded( a.next( 0, 1, 1, 1, 1 ), previous );
	check( previous == 0, "release reaches exact silence" );
	a.resetTail();
	check( a.next( 0, 0, 0, 0, 0 ) == 0, "no stale ring" );
}
} // namespace
int main() {
	const auto stone = measure( "stone", { 1, .75f, 0, 0, 0, 1 } );
	const auto basin = measure( "water", { 1, .75f, 1, 0, 0, 1 } );
	const auto roof = measure( "roof", { 1, .16f, 0, 0, 1, .45f } );
	const auto shelter = measure( "shelter", { 1, .16f, 0, 0, 0, .45f } );
	const auto gust = measure( "gust", { 1, .75f, 0, 1, 0, 1 } );
	const auto sleet = measure( "sleet", { .76f, 1, 0, 0, 0, .872f } );
	const auto drizzle = measure( "drizzle", { .04f, .75f, 0, 0, 0, .20f } );
	check( stone.rms() > .004 && stone.rms() > 1.7 * std::max( roof.rms(), shelter.rms() ), "cover" );
	check( stone.difference == 0 && basin.difference > .01 && roof.difference > .01 && gust.difference > .01,
		   "surface and gust responses" );
	check( stone.roughness() > roof.roughness() && sleet.roughness() > roof.roughness(), "roof colour" );
	check( basin.rms() > .004 && roof.rms() > .0005 && sleet.rms() > .002, "surface energy" );
	check( drizzle.rms() < .4 * stone.rms(), "lighter rain" );
	silenceAndChanges();
}
