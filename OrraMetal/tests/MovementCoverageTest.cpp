#include "Game/Runtime/Observe.hpp"
#include "Game/Characters/Nell/SkeletonBind.hpp"
#include "Game/Combat/Combat.hpp"
#include "Game/Combat/ReceivingSkin.hpp"
#include "Game/Characters/Nell/Nell.hpp"
#include "Game/Characters/Nell/Groom.hpp"
#include "Game/Characters/Garments/DressMotion.hpp"
#include "Game/City/Tape.hpp"
#include "Game/Combat/ParryRoute.hpp"
#include "Game/Characters/Nell/PlayerRoute.hpp"
#include "Game/Characters/Garments/Sole.hpp"
#include "Game/Runtime/Residency.hpp"
#include <array>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <memory>
#include <stdexcept>
#include <vector>
using namespace orra;
namespace {
constexpr float dt = 1.f / 120.f;
void require( bool ok, const char* message, int i = -1 ) {
	if ( !ok )
		throw std::runtime_error( std::string( message ) + " at tick " + std::to_string( i ) );
}
struct InputSink {
	bool portrait = false;
	float yaw = 0, pitch = 0, zoom = 1;
	void setPortrait( bool value ) { portrait = value; }
	void reviewMark( uint16_t ) { throw std::logic_error( "F moved the actor" ); }
	void answer() { throw std::logic_error( "F supplied E" ); }
};
// Timestamps are whole simulation steps, not pose keys. The first four
// cases use the real controls, proximity and interaction in the loaded street.
// The remaining cases isolate transfer without awarding any contact.
struct Trial {
	const char* name;
	int duration;
	bool street;
	bool opposed = false;
};
constexpr Trial routes[] = {
	{ "phrasing", 1200, true },		 { "guards", 840, true },		{ "return", 720, true, true },
	{ "primary", 720, true, true },	 { "walk-in", 1200, false },	{ "walk-out", 1200, false },
	{ "offers", 1080, false },		 { "repeat", 840, false },		{ "stop", 1200, false },
	{ "fast-in", 1200, false },		 { "still", 366, false },		{ "notice-left", 366, false },
	{ "notice-right", 366, false },	 { "notice-high", 366, false }, { "seen", 366, false },
	{ "primed", 366, false },		 { "glimpse", 366, false },		{ "replaced", 366, false },
	{ "occluded", 366, false },		 { "command", 366, false },		{ "blind", 366, false },
	{ "small", 366, false },		 { "switch", 366, false },		{ "fixed", 366, false },
	{ "early-primary", 366, false }, { "early-side", 366, false } };
enum NoticeCase : unsigned {
	Still = 10,
	Left,
	Right,
	High,
	Seen,
	Primed,
	Glimpse,
	Replaced,
	Occluded,
	Command,
	Blind,
	Small,
	Switch,
	Fixed,
	EarlyPrimary,
	EarlySide
};
static_assert( std::size( routes ) == EarlySide + 1 );
constexpr int taps[] = { 72, 270, 478, 722, 949 };
constexpr int offers[] = { 142, 468, 781 };
void enqueue( unsigned route, Controls& c ) {
	if ( route < 3 ) {
		PlayerRoute( routes[route].name ).enqueue( c );
		return;
	}
	if ( route == 3 ) {
		ParryRoute::enqueue( c );
		return;
	}
	auto at = []( int t ) { return ( double( t ) + .5 ) / 120.; };
	auto key = [&]( int t, uint16_t binding, int held = 2 ) {
		c.key( at( t ), binding, true );
		c.key( at( t + held ), binding, false );
	};
	auto act = [&]( int t, ActionKey k, int held = 2 ) { key( t, c.profile.actionBindings[unsigned( k )], held ); };
	c.start( 0, 0 );
	using enum ActionKey;
	if ( route >= Still ) {
		if ( route == Command || route == Blind )
			act( 96, GuardLeft );
		if ( route == EarlyPrimary )
			key( 96, 3 );
		if ( route == EarlySide )
			act( 96, GuardRight );
		return;
	}
	if ( route == 6 ) {
		key( 21, 3 ); // Nobody visible.
		key( offers[0], 3 );
		act( offers[1], GuardLeft );
		act( offers[2], GuardRight );
		for ( auto t : offers ) {
			c.stick( at( t + 10 ), .2f, .43f );
			c.stick( at( t + 100 ), 0, 0 );
		}
		return;
	}
	if ( route == 7 ) {
		act( 60, Cut );
		act( 126, BackCut );
		act( 216, Sweep );
		act( 415, GuardLeft, 86 );
		act( 477, GuardRight, 79 );
		act( 592, Point );
		act( 649, Lunge );
		return;
	}
	// Same five directed edges as the recorded route. Preserve their
	// contact windows and compare a walking entry and a walking exit.
	PlayerRoute( "phrasing" ).enqueue( c );
	for ( int i = 0; i < 5; ++i ) {
		const int ahead[] = { 11, 28, 48, 69, 60 };
		const int t = taps[i];
		const int rise = route == 5 ? t + ahead[i] : t - 62;
		const int clear = route == 8 ? t - 3 : t + 93;
		c.stick( at( rise ), i % 2 ? .21f : -.21f, route == 9 ? .96f : .48f );
		c.stick( at( clear ), 0, 0 );
		if ( route == 9 ) {
			c.shift( at( rise ), true );
			c.shift( at( clear ), false );
		}
	}
}
Perception sight( unsigned route, int step, const Rig& r ) {
	if ( route >= Still ) {
		if ( route == Still || route == Blind || step > ( route >= EarlyPrimary ? 150 : 196 ) )
			return {};
		const bool distant = route == Seen || route == Primed;
		const int age = step - 94;
		if ( age < ( distant ? -52 : 0 ) || ( route == Glimpse && age > 2 ) ||
			 ( route == Occluded && age >= 28 && age < 32 ) )
			return {};
		const bool changed = ( route == Replaced && age >= 7 ) || ( route == Switch && age >= 48 );
		Perception cue{};
		cue.target = cue.challenger = changed ? 902 : 901;
		cue.interest = .96f;
		const bool warn = route != Seen && age >= 0;
		cue.breadth = warn ? ( route == High ? .67f : route == Small ? .31f : .92f ) : 0.f;
		cue.arrival = route == Right || route == EarlySide || changed ? -.83f : .83f;
		cue.crossing = -cue.arrival;
		cue.fixed = route == Fixed;
		cue.warning = warn ? .91f : 0.f;
		cue.overhead = route == High ? .54f : 0.f;
		cue.markCm = r.position +
					 V3{ 210.f - .41f * age, -83.f * cue.arrival + .35f * age, 147.f + 73.f * cue.overhead };
		return cue;
	}
	if ( route == 6 )
		for ( int k = 0; k < 3; ++k ) {
			const auto age = step - offers[k];
			if ( age < -48 || age > ( k == 1 ? 15 : 54 ) )
				continue;
			// A visible, moving caller without an award. The second
			// sighting disappears during an open offer.
			Perception cue{};
			cue.target = cue.challenger = 901 + k;
			cue.interest = .96f;
			cue.breadth = k == 1 ? .67f : .92f;
			cue.arrival = k == 2 ? -.85f : .83f;
			cue.crossing = -cue.arrival;
			cue.warning = .91f;
			cue.overhead = k == 1 ? .54f : 0.f;
			cue.markCm = r.position + V3{ 210.f - .41f * age, -83.f * cue.arrival + .35f * age,
										  147.f + 73.f * cue.overhead };
			return cue;
		}
	return {};
}
struct Study {
	std::shared_ptr<Nell> fixture = std::make_shared<Nell>();
	std::shared_ptr<const combat::ReceivingSkin> surfaces;
	std::shared_ptr<EyeStudy> eye = std::make_shared<EyeStudy>();
	std::shared_ptr<const StrandStudy> strands;
	Study() {
		auto& nell = *fixture;
		nell.load();
		eye->baseline = nell.prepareEyes( eye.get() );
		surfaces = combat::ReceivingSkin::fit( fixture );
		Groom groom;
		groom.load( nell.mesh );
		strands = groom.study;
	}
};
struct Pose {
	V3 gaze{}, head{}, hip{}, wrist[2]{}, knee[2]{};
	float orient = 0, floor[2]{}, speed = 0;
	std::array<V4, 6> arms;
	explicit Pose( const Rig& r ) {
		auto point = [&]( int k, V3 p ) { return simd_mul( r.bones[k], simd_make_float4( p, 1.f ) ).xyz; };
		head = r.bones[2].columns[0].xyz;
		hip = point( 0, skeleton::centre<>.hipCentre );
		gaze =
			simd_mul( r.bones[2], simd_make_float4( ( r.eyes.axis[0].xyz + r.eyes.axis[1].xyz ) * .5f, 0.f ) )
				.xyz;
		orient = r.face.gate.w;
		speed = r.speed;
		for ( int k = 0; k < 6; ++k )
			arms[k] = simd_quaternion( r.bones[k + 3] ).vector;
		for ( int i : { 0, 1 } ) {
			const auto& bind = skeleton::side( i );
			const int arm = 3 + 3 * i, leg = 10 + 3 * i;
			wrist[i] = point( arm + 2, bind.wrist );
			knee[i] = point( leg, bind.knee );
			require( simd_distance( point( arm, bind.elbow ), point( arm + 1, bind.elbow ) ) < .003f &&
						 simd_distance( wrist[i], point( arm + 1, bind.wrist ) ) < .003f,
					 "Separated arm chain" );
			floor[i] = 1.e5f;
			for ( const auto& a : boot::tread ) {
				const V3 q{ float( a.x ), i ? a.right : a.left, float( a.z ) };
				const auto height = point( leg + 1, q ).z;
				require( std::isfinite( height ), "Invalid boot" );
				floor[i] = std::min( floor[i], height );
			}
		}
	}
	bool same( const Pose& q ) const {
		if ( orient != q.orient || simd_distance( gaze, q.gaze ) > 1.e-6f ||
			 simd_distance( head, q.head ) > 1.e-6f || simd_distance( hip, q.hip ) > 1.e-4f )
			return false;
		for ( int i : { 0, 1 } )
			if ( simd_distance( wrist[i], q.wrist[i] ) > 1.e-4f ||
				 simd_distance( knee[i], q.knee[i] ) > 1.e-4f || std::abs( floor[i] - q.floor[i] ) > 1.e-4f )
				return false;
		return true;
	}
};
struct TrialResult {
	std::vector<Pose> poses;
	std::array<int, 6> active{};
	uint64_t last = 0;
	unsigned receipts = 0;
	float turn = 0, wrist = 0, knee = 0;
	bool valid = true;
	void sample( const Rig& r, unsigned route, int t ) {
		const auto action = r.combatSample();
		if ( route == Command || route == Blind || route >= EarlyPrimary ) {
			const auto first = route == EarlyPrimary ? combat::Command::Return
							   : route == EarlySide	 ? combat::Command::SideReturn
													 : combat::Command::HighReturn;
			const auto plan = combat::plan( first );
			if ( t == 96 )
				require( action.move == first, "Visual processing delayed the player", t );
			if ( t == 96 + plan.open - 1 )
				require( r.parryTarget() == ( route == Blind ? 0u : 901u ), "Gave or withheld authority", t );
		}
		if ( route == 1 || route == Still || route == Glimpse || route == Blind )
			require( !r.parryTarget(), "Empty request acquired eligibility", t );
		if ( action.active() )
			++active.at( unsigned( action.move ) );
		const auto hit = r.guardImpact();
		if ( hit.serial ) {
			require( hit.serial > last && hit.load > 0 && hit.site, "No fresh contact", t );
			last = hit.serial;
			++receipts;
		}
		if ( route == 0 || route == 4 || route == 5 || route == 8 || route == 9 ) {
			for ( int k = 0; k < 5; ++k ) {
				const int age = t - taps[k] + 1;
				const auto move = combat::Command( k + 1 );
				const auto limits = combat::plan( move );
				if ( age >= 1 && age <= limits.close )
					require( action.move == move && action.active() == ( age >= limits.open ),
							 "Wrong command or contact window", t );
			}
		}
		poses.emplace_back( r );
		const auto& p = poses.back();
		if ( !t )
			return;
		const auto& prev = poses[t - 1];
		for ( int i : { 0, 1 } ) {
			auto delta = simd_distance( p.knee[i], prev.knee[i] );
			auto travel = simd_distance( p.wrist[i], prev.wrist[i] );
			require( std::isfinite( delta ) && std::isfinite( travel ), "Invalid limb", t );
			knee = std::max( knee, delta );
			wrist = std::max( wrist, travel );
		}
		for ( int i = 0; i < 6; ++i ) {
			auto a = prev.arms[i], b = p.arms[i];
			float d = std::abs( simd_dot( a, b ) );
			require( std::isfinite( d ), "Invalid arm", t );
			turn = std::max( turn, float( 360. / M_PI ) * std::acos( std::min( 1.f, d ) ) );
		}
		if ( t + 1 == routes[route].duration ) {
			require( !r.parryTarget() && !action.guard && !action.active() &&
						 action.move == combat::Command::None && p.speed < 1.f,
					 "Unreleased input", t );
			require( std::abs( p.floor[0] ) < .08f && std::abs( p.floor[1] ) < .08f, "Boot still raised", t );
			require( receipts == ( routes[route].opposed ? 4u : 0u ), "Phantom or missed response", t );
			if ( route == 0 || route == 4 || route == 5 || route == 8 || route == 9 )
				for ( int i = 1; i <= 5; ++i ) {
					const auto limits = combat::plan( combat::Command( i ) );
					require( active.at( i ) == limits.close - limits.open + 1, "Repeated stroke", t );
				}
			std::printf( "%s %d samples %u receipts peak turn %.3f deg wrist %.3f cm knee %.3f cm\n",
						 routes[route].name, t + 1, receipts, turn, wrist, knee );
			valid = turn < 12.f && wrist < 5.4f && knee < 5.2f;
		}
	}
};
using Collection = std::array<TrialResult, std::size( routes )>;
void inspect( const Collection& all ) {
	auto first = [&]( unsigned route, unsigned control, int at ) {
		const auto& r = all[route].poses;
		const auto& c = all[control].poses;
		require( r.size() == c.size(), "Missing paired control" );
		for ( int i = 0; i < int( r.size() ); ++i )
			if ( !r[i].same( c[i] ) )
				return i - at;
		return int( r.size() ) - at;
	};
	int count = 0;
	for ( unsigned i = 0; i < Still; ++i )
		count += int( all[i].poses.size() );
	require( count == 10200, "Partial command fixture" );
	for ( unsigned i = Still; i <= EarlySide; ++i )
		require( all[i].poses.size() == 366, "Missing sight fixture", i );
	// A genuine glimpse vanishes before registration. A deliberate command
	// is paid immediately even when visual evidence is still incomplete.
	require( first( Glimpse, Still, 0 ) == 366, "Glimpse changed the pose" );
	require( first( Blind, Still, 96 ) >= 0 && first( Blind, Still, 96 ) < 8,
			 "Unseen voluntary preparation lost" );
	// An actual command can use a visible target before autonomous
	// preparation. The blind command can only take a voluntary stance.
	require( first( Command, Blind, 94 ) >= 2, "Uncommanded pose before the input" );
	for ( unsigned r : { EarlyPrimary, EarlySide } )
		require( first( r, Still, 94 ) == 2, "Early input before its edge or delayed", int( r ) );
	for ( unsigned r : { Left, Right, High, Small } ) {
		const int fresh = first( r, Still, 94 );
		require( fresh >= 12 && fresh < 36, "Missing or premature onset", int( r ) );
		const int side = r == Right ? 0 : 1;
		auto rise = [&]( int k ) {
			const auto& frames = all[r].poses;
			for ( int i = 94; i < 180; ++i )
				if ( frames[i].floor[k] > .2f )
					return i - 94;
			return 86;
		};
		require( rise( side ) > fresh && rise( side ) < 60 && rise( 1 - side ) == 86,
				 "Invalid support transfer", int( r ) );
	}
	require( first( Replaced, Still, 101 ) >= 12 && first( Replaced, Still, 101 ) < 36,
			 "Transferred unseen target" );
	require( first( Primed, Seen, 94 ) > 4 && first( Primed, Seen, 94 ) < first( Left, Still, 94 ),
			 "Established attention lost" );
	require( first( Fixed, Still, 94 ) == 0, "Deliberate fixation delayed" );
}

void run( unsigned route, const Study& fit, TrialResult& score ) {
	const auto& trial = routes[route];
	Registry world;
	Residency residents;
	Entity player, camera;
	residents.initialize( world, player, camera );
	Rig r;
	r.attachEyes( fit.eye );
	r.attachDress( fit.fixture->dress );
	r.attachSettings( fit.fixture->settings );
	r.attachSurfaces( fit.surfaces );
	if ( !trial.opposed && route != 1 )
		r.position.x = -765.f;
	r.attachStrands( fit.strands );
	City city;
	city.stream( r.position );
	Cast cast;
	Procession game;
	if ( trial.street ) {
		cast.load();
		game.load();
		game.prepareContact( *fit.surfaces );
		game.review( trial.opposed ? 21 : -1 );
		game.step( 0, r.position, {}, nullptr, nullptr, nullptr, &world );
		cast.step( 0, r.position, city );
		residents.publish( world, cast, game );
		game.RegisterContact( cast );
	}
	Controls controls;
	InputSink sink;
	enqueue( route, controls );
	uint32_t focus = 0;
	score.poses.reserve( trial.duration );
	for ( int i = 0; i < trial.duration; ++i ) {
		require( controls.due( double( i + 1 ) / 120., i ) == uint64_t( i + 1 ), "Control stream", i );
		const auto cmd = controls.consume( i, sink );
		if ( !cmd.focus )
			focus = 0;
		auto cue = trial.street ? perceive( r, city, cast, game, focus ) : sight( route, i, r );
		if ( cmd.focus && !focus && cue.interest > 0.f ) {
			focus = cue.target;
			cue = perceive( r, city, cast, game, focus );
		}
		r.stepTick( worldWish( 0, cmd.forward, cmd.side ), cmd.sprint, city, cast, cmd.jump, cmd.dash, cue,
					cmd.parry, cmd.intent, &world );
		if ( trial.street ) {
			game.step( dt, r.position, receiver( r, r.parryTarget() ), nullptr, &city, nullptr, &world );
			cast.step( dt, r.position, city );
			residents.publish( world, cast, game );
			game.RegisterContact( cast );
		}
		score.sample( r, route, i );
	}
}
} // namespace
int main() {
	try {
		Study study;
		Collection all;
		bool valid = true;
		for ( unsigned route = 0; route < all.size(); ++route ) {
			run( route, study, all[route] );
			valid &= all[route].valid;
		}
		inspect( all );
		return valid ? 0 : 1;
	} catch ( const std::exception& e ) {
		std::fprintf( stderr, "MovementCoverage %s\n", e.what() );
		return 1;
	}
}
