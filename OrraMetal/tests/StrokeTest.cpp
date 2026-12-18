// Run from the repository root with the same objects as ProcessionTest.
// These checks cover simulation inputs, sight changes and CPU poses only.
#include "Game/Enemies/Procession.hpp"
#include "Game/City/City.hpp"
#include "Game/Enemies/Widow.hpp"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <source_location>

namespace {
using namespace orra;
constexpr float dt = 1.f / 120;
// Independent expected listen, answer (seconds) and response count.
struct Beat {
	float listen, answer;
	int rounds;
};
constexpr Beat beats[] = { { 2.35f, 1.65f, 1 }, { 1.65f, .95f, 2 }, { 1.55f, .90f, 2 },	 { 2.40f, .90f, 1 },
						   { 1.43f, .97f, 2 },	{ 1.05f, .75f, 2 }, { 2.18f, .82f, 1 },	 { 1.84f, .96f, 2 },
						   { 1.22f, .88f, 1 },	{ 2.f, .85f, 2 },	{ 2.08f, 1.07f, 1 }, { 2.06f, 1.29f, 1 },
						   { 1.1f, .68f, 2 } };
constexpr int widow = 12;
constexpr uint32_t galleryKey = 1 + 2 * ( 240 + 220 * 400 );

struct Trial {
	int action, cut, gap;
	void check( bool ok, int tick, std::source_location loc = std::source_location::current() ) const {
		if ( !ok ) {
			std::fprintf( stderr, "StrokeTest line %u action %d cut %d gap %d tick %d\n",
						  unsigned( loc.line() ), action, cut, gap, tick );
			std::exit( EXIT_FAILURE );
		}
	}
	// At 120 Hz, even a regrouped 1.05 s preparation has more than 50 ticks
	// to cover 0.65 of a stroke. Allow the join at bind in either direction.
	void join( float prior, float current, int tick ) const {
		check( current >= 0 && current <= ( action == widow || action == 7 || action == 9 ? 2 : 1 ), tick );
		check( std::abs( std::remainder( current - prior, 1.f ) ) < .014f, tick );
	}
};

// Sweep every possible interruption tick. Inspect withdrawal separately from
// carry-through, including a return after only one lost tick and after settling.
void sweep( int action ) {
	const Beat b = beats[action];
	const bool bell = action == widow;
	const int period = int( std::round( ( b.listen + b.answer ) * 120 ) );
	for ( int cut = 1; cut < period; ++cut ) {
		Stroke original;
		original.advance( 7, cut * dt, b.listen, b.answer, bell, dt );
		for ( int gap : { 1, 17, 90 } ) {
			const Trial t{ action, cut, gap };
			auto s = original;
			for ( int k = 0; k < gap; ++k ) {
				float before = s.phase;
				s.release( dt, bell ? b.answer : .52f );
				t.join( before, s.phase, k );
				if ( before > 0 )
					t.check( before < .65f ? s.phase < before : s.phase > before || !s.instance, k );
			}
			if ( gap == 90 )
				t.check( !s.instance && !s.digest() && s.frame() == 0, gap );
			// A different encounter can never inherit the interrupted pose.
			auto other = s;
			other.advance( 11, dt, b.listen, b.answer, false, dt );
			t.check( other.instance == 11 && other.frame() > 0 && other.frame() < .006f, 1 );
			bool rested = s.instance == 0;
			for ( int k = 1;; ++k ) {
				float before = s.frame();
				float age = k * dt;
				s.advance( 7, age, b.listen, b.answer, false, dt );
				t.join( before, s.frame(), k );
				if ( !rested && s.phase == 0 )
					rested = true;
				if ( age >= b.listen ) {
					t.check( rested && s.frame() >= .65f && s.frame() < .655f, k );
					break;
				}
				if ( rested )
					t.check( !s.second && s.phase < .650001f, k );
			}
		}
	}
}

// Cross the real eligibility boundaries independently of prompt text.
V3 mark( int action, int round ) {
	switch ( action ) {
		case 0:
		case 9:
			return V3{ -80.f * ( round + 1 ), 0, 0 };
		case 3:
			return V3{ 80, 0, 0 };
		case 4:
			return V3{ 380, 0, 0 };
		case 1:
		case 6:
		case 7:
		case 11:
			return V3{ 0, round ? -80.f : 80.f, 0 };
		case 10:
			return V3{ 0, -80, 0 };
		default:
			return V3{};
	}
}

void mechanical( Procession& game, Trial t, int delay ) {
	const int type = t.action + 12;
	const Beat b = beats[t.action];
	game.RestoreCampaignVictories( {} );
	game.review( type );
	game.step( 0, {} );
	float last = 0;
	auto step = [&]( int tick, V3 p ) {
		game.step( dt, p );
		t.check( game.visible.size() == 1, tick );
		const auto& actor = game.visible.front();
		t.check( actor.action == type && actor.count > 0, tick );
		t.join( last, actor.phase, tick );
		last = actor.phase;
	};
	if ( t.gap ) {
		for ( int i = 1; i <= t.cut; ++i )
			step( i, mark( t.action, 0 ) );
		t.check( ( last >= .65f ) == ( t.cut * dt > b.listen ), t.cut );
		const bool committed = ( type == 12 && kiln::seconds( last ) >= 1.46f ) ||
							   ( type == 22 && last >= .414f ) || ( type == 23 && last >= .406f );
		// Outside the selection radius but still rendered and in range of the same mesh.
		for ( int k = 1; k <= t.gap; ++k ) {
			const float before = last;
			step( k, V3{ -400, 0, 0 } );
			if ( committed )
				t.check( last > before || last == 0, k );
			t.check( game.current() == -1 && game.visible.front().glow == 0 && !game.interact( {} ), k );
		}
		if ( committed ) {
			// The fall or bow has started. Re-enter during the miss and
			// let it finish at full length before starting the next listen.
			const int left = std::max( 0, int( std::round( ( b.listen + b.answer ) / dt ) ) - t.cut - t.gap );
			int waited = 0;
			while ( last > 0 ) {
				++waited;
				t.check( waited <= left + 1, waited );
				const float before = last;
				step( waited, {} );
				const auto state = game.Snapshot();
				t.check( ( last == 0 || last > before ) && state.type == type && state.beatSeconds == 0 &&
							 !state.eligible && !game.struckPlayer() && !game.incoming().count &&
							 !game.interact( {} ),
						 waited );
			}
			t.check( std::abs( left - waited ) <= 1, waited );
		} else if ( type == 12 ) {
			// Interrupting during preparation backs out under the same
			// gearing. Reacquisition cannot restore a live stroke.
			for ( int i = 0; last > 0 && i <= t.cut; ++i ) {
				const float before = last;
				step( i, {} );
				t.check( last < before && !game.Snapshot().eligible && !game.incoming().count, i );
			}
			t.check( last == 0, t.gap );
		} else if ( t.gap == 90 )
			t.check( last == 0 && game.motionDigest() == 0, t.gap );
	}
	for ( int round = 0; round < b.rounds; ++round ) {
		const V3 p = mark( t.action, round );
		int opened = 0;
		for ( int k = 1;; ++k ) {
			// Begin reacquisition at the bind mark before moving to the requested side.
			step( k, t.gap && round == 0 && k == 1 ? V3{} : p );
			const auto state = game.Snapshot();
			t.check( state.type == type && state.beat == round, k );
			t.check( ( game.visible.front().glow == 1 ) == state.eligible, k );
			if ( !state.eligible ) {
				t.check( !opened && k * dt < b.listen + dt && !game.interact( p ), k );
				continue;
			}
			if ( !opened ) {
				t.check( std::abs( k * dt - b.listen ) <= dt + .00001f, k );
				const float target = .65f + ( type == 19 || type == 21 ? float( round ) : 0.f );
				t.check( last >= target && last < target + .005f, k );
				if ( type == 19 ) {
					const auto links = Procession::pose( 19, last );
					auto south = simd_mul( links[1], V4{ 0, -102, 208, 1 } );
					auto north = simd_mul( links[2], V4{ 0, 102, 236, 1 } );
					t.check( ( north.z - south.z ) * ( round ? -1 : 1 ) > 40.f, k );
					t.check( cosf( game.visible.front().yaw ) * south.y > 0, k );
				}
				opened = k;
			}
			if ( k == opened + delay ) {
				t.check( game.interact( p ) && !game.interact( p ), k );
				break;
			}
		}
	}
	t.check( game.visible.empty() && game.motionDigest() == 0, 0 );
	t.check( bool( game.afterimage() ) ==
				 ( type == 12 || type == 19 || type == 21 || type == 22 || type == 23 ),
			 0 );
	if ( type == 12 || type == 19 || type == 21 || type == 22 || type == 23 ) {
		const float answered = last;
		const auto* image = game.afterimage();
		t.check( image->actor.phase == last && image->elapsed == 0 && image->actor.glow == 0, 0 );
		auto stamp = game.dismissalDigest();
		game.step( 0, {} );
		t.check( stamp && game.dismissalDigest() == stamp, 0 );
		for ( int k = 1; k <= Procession::dismissalTicks; k++ ) {
			game.step( dt, {} );
			image = game.afterimage();
			t.check( bool( image ) == ( k < Procession::dismissalTicks ), k );
			t.check( game.dismissalDigest() != stamp && !game.interact( {} ) && game.visible.empty(), k );
			stamp = game.dismissalDigest();
			if ( image ) {
				t.join( last, image->actor.phase, k );
				t.check( last <= image->actor.phase && image->elapsed < 1.f, k );
				last = image->actor.phase;
			}
		}
		t.check( last == ( type == 22					  ? answered
						   : ( type == 12 || type == 23 ) ? 1.f
														  : 2.f ) &&
					 !game.dismissalDigest(),
				 0 );
	}
	game.step( dt, {} );
	t.check( game.visible.empty() && game.motionDigest() == 0 && game.victories() == 1, 0 );
}

void gallery( Cast& cast, const City& city, Trial t, int round, int delay ) {
	cast.setReview( false );
	cast.setReview( true );
	const V3 p = Cast::sight( Cast::bellWidow );
	const V3 below = p - V3{ 0, 0, 1 };
	float last = 0;
	const V4 rim{ 48, -27, 106, 1 };
	auto track = [&]( int tick, float phase ) {
		t.join( last, phase, tick );
		const auto a = simd_mul( widowPose( last )[2], rim );
		const auto b = simd_mul( widowPose( phase )[2], rim );
		t.check( simd_distance( a, b ) < 4.f, tick );
		last = phase;
	};
	auto step = [&]( int tick, V3 input ) {
		cast.step( dt, input, city );
		auto it = std::find_if( cast.visible.begin(), cast.visible.end(),
								[]( const Actor& a ) { return a.instance == galleryKey; } );
		t.check( it != cast.visible.end() && it->bellCue && ( it->action == WidowAction || it->phase == 0 ),
				 tick );
		track( tick, it->phase );
		t.check( ( it->glow == 1 ) == cast.awaitingReply( Cast::bellWidow ), tick );
	};
	auto answer = [&]( int count, int elapsed, int lag ) {
		int k = elapsed;
		while ( !cast.awaitingReply( Cast::bellWidow ) ) {
			t.check( k < 134, k );
			step( ++k, p );
		}
		t.check( k >= 132 && k <= 133 && last >= count + .65f && last < count + .655f, k );
		for ( int j = 0; j < lag; ++j )
			step( ++k, p );
		t.check( cast.interact( p ) && !cast.interact( p ), k );
	};
	if ( round == 1 )
		answer( 0, 0, 0 );
	for ( int k = 1; k <= t.cut; ++k )
		step( k, p );
	float held = last;
	for ( int k = 1; k <= t.gap; ++k ) {
		step( k, below );
		t.check( !cast.interact( below ) && !cast.awaitingReply( Cast::bellWidow ), k );
		if ( k <= 83 )
			t.check( last == held, k );
	}
	int resumed = 0;
	if ( t.gap >= 86 ) {
		if ( t.gap >= 180 )
			t.check( last == 0, t.gap );
		round = 0;
	} else if ( t.gap ) {
		step( t.cut + 1, p );
		if ( t.cut > 133 ) {
			t.check( cast.interact( p ), t.cut + 1 );
			++round;
		} else
			resumed = t.cut + 1;
	}
	for ( ; round < 2; ++round ) {
		answer( round, resumed, delay );
		resumed = 0;
	}
	const auto* echo = cast.afterimage();
	t.check( echo && echo->actor.phase == last && echo->actor.action == WidowAction, 0 );
	for ( int k = 1; k <= Cast::afterimageTicks; ++k ) {
		cast.step( dt, p, city );
		const auto* image = cast.afterimage();
		t.check( bool( image ) == ( k < Cast::afterimageTicks ), k );
		if ( image )
			track( k, image->actor.phase );
	}
	t.check( last == 2 && !cast.dirty(), Cast::afterimageTicks );
}

} // namespace
int main() {
	{
		Procession game;
		game.load();
		for ( int i = 0; i < widow; ++i ) {
			sweep( i );
			for ( int delay : { 0, 30, int( beats[i].answer * 120 ) - 2 } )
				mechanical( game, { i, 0, 0 }, delay );
			for ( int cut : { int( beats[i].listen * 120 ) - 3, int( beats[i].listen * 120 ) + 5 } )
				for ( int gap : { 1, 17, 90 } )
					mechanical( game, { i, cut, gap }, 0 );
		}
	}
	sweep( widow );
	City city;
	Cast cast;
	cast.load();
	city.stream( Cast::sight( Cast::bellWidow ) );
	for ( int delay : { 0, 30, 79 } )
		gallery( cast, city, { widow, 0, 0 }, 0, delay );
	for ( int round : { 0, 1 } )
		for ( int cut : { 120, 141 } )
			for ( int gap : { 1, 83, 86, 180 } )
				gallery( cast, city, { widow, cut, gap }, round, 0 );
}
