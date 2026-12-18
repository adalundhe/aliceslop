#include "Game/Runtime/Shot.hpp"
#include <cassert>
#include <set>

using namespace orra;

namespace {
struct Sample {
	uint64_t stamp = 0, motor = 0, pose = 0, witness = 0;
	bool dashing = false, longJump = false;
	Procession::ReplayState encounter;
	float cameraLevelCm = 0;
	V4 root{}, gait{};
};

struct Take {
	Procession::ReplayState initial;
	std::array<Sample, 2> frames{};
	ShotDigest digest() const { return takeDigest( 207, 2, 3, 4, initial, frames ); }
};
} // namespace

int main() {
	// In the two-beat Answer rite an early reply before recording resets
	// the cue without changing the token, player motion or victory ledger.
	Take waiting;
	waiting.initial.type = waiting.initial.isolated = 1;
	waiting.initial.encounter = 300001;
	waiting.initial.eligible = true;
	waiting.initial.beatSeconds = 1.725f;
	for ( auto& frame : waiting.frames )
		frame.encounter = waiting.initial;
	Take answered = waiting;
	answered.initial.beat = 1;
	answered.initial.eligible = false;
	answered.initial.beatSeconds = .125f;
	for ( auto& frame : answered.frames )
		frame.encounter = answered.initial;
	assert( waiting.digest() != answered.digest() );

	// A single changed field must affect the digest at the opening, the
	// first tick and the final tick. Distinguish all three sample positions.
	const Take base{};
	std::set<ShotDigest> seen{ base.digest() };
	const auto changed = [&]( const Take& take ) {
		const auto digest = take.digest();
		assert( seen.insert( digest ).second );
		assert( digest == take.digest() );
	};
	const auto vary = [&]( auto edit ) {
		Take start = base;
		edit( start.initial );
		changed( start );
		for ( size_t i = 0; i < base.frames.size(); ++i ) {
			Take tick = base;
			edit( tick.frames[i].encounter );
			changed( tick );
		}
	};
	vary( []( auto& s ) { s.campaignDigest = 1; } );
	vary( []( auto& s ) { s.reviewedMask = 1; } );
	vary( []( auto& s ) { s.encounter = 1; } );
	vary( []( auto& s ) { s.type = 1; } );
	vary( []( auto& s ) { s.isolated = 1; } );
	vary( []( auto& s ) { s.beat = 1; } );
	vary( []( auto& s ) { s.eligible = true; } );
	vary( []( auto& s ) { s.campaignVictories = 1; } );
	vary( []( auto& s ) { s.beatSeconds = .25f; } );
	vary( []( auto& s ) { s.pauseSeconds = .25f; } );
	vary( []( auto& s ) { s.pressure = .25f; } );
	for ( size_t axis = 0; axis < 3; ++axis ) {
		vary( [axis]( auto& s ) { s.markCm[axis] = .25f; } );
		vary( [axis]( auto& s ) { s.previousCm[axis] = .25f; } );
	}
	for ( size_t i = 0; i < base.frames.size(); ++i ) {
		Take tick = base;
		tick.frames[i].dashing = true;
		changed( tick );
		tick.frames[i].dashing = false;
		tick.frames[i].longJump = true;
		changed( tick );
	}
}
