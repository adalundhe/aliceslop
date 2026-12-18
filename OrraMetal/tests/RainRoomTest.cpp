#include "Game/Audio/Sound.hpp"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <type_traits>

using namespace orra;
using ambience::RainCue;
using ambience::RainRoom;
using ambience::RainVoice;

namespace {
void reversed( RainCue a, RainCue b ) {
	assert( a.level == b.level && a.rate == b.rate && a.tone == b.tone && a.roof == b.roof );
	assert( a.water == b.water && a.otherWater == b.otherWater );
	assert( a.water == a.otherWater || a.rightWetter != b.rightWetter );
	assert( a.leftLoss == b.rightLoss && a.rightLoss == b.leftLoss );
	assert( a.leftGust == b.rightGust && a.rightGust == b.leftGust );
}
void printCue( const char* place, RainCue cue ) {
	std::printf( "%s L/R loss %u %u, gust %u %u, water %u %u, roof %u\n", place, unsigned( cue.leftLoss ),
				 unsigned( cue.rightLoss ), unsigned( cue.leftGust ), unsigned( cue.rightGust ),
				 unsigned( cue.rightWetter ? cue.otherWater : cue.water ),
				 unsigned( cue.rightWetter ? cue.water : cue.otherWater ), unsigned( cue.roof ) );
}
void stereo( RainCue a, RainCue b ) {
	// Keep the same dry stream and start it after a different number of
	// initial silent callbacks. Compare every sample including tails.
	RainVoice early, late;
	for ( int i = 0; i < 4096; ++i ) {
		float l = .125f, r = -.5f;
		early.add( {}, l, r );
		assert( l == .125f && r == -.5f );
	}
	float lastL = 0, lastR = 0;
	for ( auto cue : { a, b, RainCue{} } ) {
		double left = 0, right = 0;
		for ( int i = 0; i < 96000; ++i ) {
			float l = 0, r = 0, u = 0, v = 0;
			early.add( cue, l, r );
			late.add( cue, u, v );
			assert( l == u && r == v );
			assert( std::abs( l ) < .05419f && std::abs( r ) < .05419f );
			assert( std::abs( l - lastL ) < .033f && std::abs( r - lastR ) < .033f );
			lastL = l;
			lastR = r;
			if ( i >= 24000 ) {
				left += l * l;
				right += r * r;
			}
		}
		std::printf( "L/R after settling %.6f %.6f\n", std::sqrt( left / 72000 ), std::sqrt( right / 72000 ) );
		if ( cue.level )
			assert( cue.leftLoss > cue.rightLoss ? left < right : left > right );
		else
			assert( !early.active( cue ) && left == 0 && right == 0 );
	}
}
} // namespace

int main() {
	static_assert( std::is_trivially_copyable_v<SoundMix> &&
				   sizeof( SoundMix ) == 40 + sizeof( combat::ImpactMix ) + sizeof( ambience::FilterMix ) );
	City city;
	city.stream( V3{} );
	weather::Climate air;
	air.rain = 1;
	const V2 east{ 1, 0 };
	auto hear = [&]( V3 ear, V2 side ) {
		return RainRoom::hear( city, ear, side, air, city.shelteredAt( ear ) );
	};
	// Exact negative tile seam east of the Bell gate, then the tall
	// western wall on the next block. Neither is a render-space point.
	const V3 gate{ -600, 0, 152 }, west{ -600, 2300, 152 };
	const auto shade = hear( gate, east );
	printCue( "gate", shade );
	reversed( shade, hear( gate, -east ) );
	assert( shade.leftLoss > shade.rightLoss );
	const auto wall = hear( west, east ), turned = hear( west, -east );
	printCue( "western wall", wall );
	reversed( wall, turned );
	assert( wall.leftLoss > wall.rightLoss && !wall.water );
	assert( hear( V3{ west.x, west.y, 5000 }, east ).leftLoss < wall.leftLoss );
	stereo( wall, turned );
	const auto awning = hear( V3{ 1110, -415, 152 }, east );
	assert( awning.roof && awning.level < wall.level );
	air.windMps = { 13, 0, 0 };
	const auto gust = hear( V3{ 0, 0, 152 }, east );
	printCue( "gust", gust );
	reversed( gust, hear( V3{ 0, 0, 152 }, -east ) );
	assert( gust.leftGust > gust.rightGust );
	assert( hear( V3{ 0, 0, -360 }, east ) == RainCue{} );
	try {
		(void)hear( gate, V2{ NAN, 0 } );
		assert( false );
	} catch ( const std::invalid_argument& ) {
	}
	ListenerSnapshots snapshots;
	SoundMix send;
	send.live = true;
	send.rain = gust;
	snapshots.publish( send );
	assert( snapshots.read() == send );
	send.rain = turned;
	snapshots.publish( send );
	assert( snapshots.read() == send );
	const V3 quay{ 3 * City::block + 2657, 2570, 152 };
	city.stream( V3{ quay.x, quay.y, 0 } );
	const auto basin = hear( quay, east );
	printCue( "east rail", basin );
	assert( basin.rightWetter && basin.water > basin.otherWater );
	reversed( basin, hear( quay, -east ) );
	assert( !hear( V3{ quay.x, quay.y, 1000 }, east ).water );
	air.rain = 0;
	air.snow = 1;
	assert( hear( quay, east ) == RainCue{} );
	city.stream( V3{} );
	air = {};
	air.rain = 1;
	assert( hear( gate, east ) == shade && hear( west, east ) == wall );
}
