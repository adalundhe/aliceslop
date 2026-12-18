#include "Game/Characters/Locomotion/Traverse.hpp"
#include <cassert>
#include <cmath>
#include <bit>
#include <cstdio>
#include <span>
#include <type_traits>
#include <stdexcept>

using namespace orra;
using Form = TravelSurface::Form;
using P = Traversal::Phase;
namespace {
struct Ground {
	TravelSurface sites[4]{ { 1, Form::Cap, { 1494.5f, 2076, 82.5f }, { 1, 0 }, 157, 31, 0, 0 },
							{ 2, Form::Lip, { 2900, 2115, 202 }, { 1, 0 }, 235, 220, 0, 0, { 6, 130, 152 } },
							{ 3, Form::Lip, { 3120, 2115, 384 }, { 1, 0 }, 235, 250, 202, 0, { 6, 130, 152 } },
							{ 4, Form::Ladder, { 3104, 2720, 384 }, { 1, 0 }, 36, 16, 0, 32 } };
	bool sealed = false, loaded = true, upperBar = false;
	float overhead = 50000;
	mutable unsigned queries = 0;
	std::span<const TravelSurface> supports() const {
		++queries;
		return loaded ? std::span( sites, 4 ) : std::span<const TravelSurface>{};
	}
	float ceiling( V3 feet, float ) const {
		++queries;
		return feet.z + overhead;
	}
	float floor( V3 p ) const {
		++queries;
		if ( p.x >= 3120 && p.z >= 360 )
			return 384;
		if ( p.x >= 2900 && p.x < 3120 && p.y >= 1880 && p.y <= 2350 && p.z > 184 )
			return 202;
		return 0;
	}
	bool room( V3 p, float, float ) const {
		++queries;
		return !sealed || p.x < 2900;
	}
	V3 collide( V3 from, V3 to, float ) const {
		++queries;
		if ( upperBar && from.x < 1544.f && to.x >= 1544.f && from.z > 82.f )
			to.x = 1543.f;
		return to;
	}
};
uint64_t hash( const Traversal& t ) {
	uint64_t v = 0xcbf29ce484222325ULL;
	t.visit( [&]( double d ) { v = ( v ^ std::bit_cast<uint64_t>( d ) ) * 0x100000001b3ULL; } );
	return v;
}
constexpr auto X = PlayerIntent::bit( ActionKey::Crouch ), V = PlayerIntent::bit( ActionKey::Traverse );
using Command = TraverseCommand<Ground, Ground>;
struct Trial {
	Traversal::Profile profile{};
	Traversal::Clearance clearance() const { return Traversal::Clearance( profile ); }
	Ground ground;
	Traversal t;
	Registry world;
	Entity player = world.create();
	Traversal::Request q{};
	unsigned count = 0;
	float peak = 0, peakTurn = 0, peakSlip = 0;
	int hits = 0;
	bool trace = false;
	Trial( V3 p, float yaw = 0 ) {
		assert( world.attach( player, TraversalComponent{} ) );
		q.old = p;
		q.yaw = yaw;
		q.freeHands = 3;
		q.grounded = q.allow = true;
		q.legs = q.hand[0] = q.hand[1] = 1;
	}
	bool step( V2 wish = {}, uint16_t keys = 0, bool jump = false, uint16_t tap = 0 ) {
		q.wish = wish;
		q.jump = jump;
		q.intent = { tap, keys };
		auto prior = t.phase;
		auto old = t.shape();
		bool own = t.step( ground, ground, q, resources::NellTraversal::Dancer.data, clearance() );
		const auto result =
			player.send( Command{ q } ).run( Context<Command::Services>{ world, { ground, ground, clearance() } } );
		assert( result && result.value().ownsRoot == own && result.value().changes() == t.changes() );
		assert( hash( t ) == hash( result.value().next.actor.state ) );
		assert( world.replace( player, result.value().next ) );
		if ( own ) {
			assert( std::isfinite( simd_length_squared( t.position ) + simd_length_squared( t.velocity ) +
								   t.yaw ) );
			peak = std::max( peak, simd_distance( q.old, t.position ) );
			peakTurn = std::max( peakTurn, std::abs( q.yaw - t.yaw ) );
			if ( trace && prior != t.phase )
				printf( "tick %u %u -> %u, (%.2f %.2f %.2f) yaw %.3f\n", count, unsigned( prior ),
						unsigned( t.phase ), t.position.x, t.position.y, t.position.z, t.yaw );
			const auto& p = t.shape();
			if ( p.releaseSteps ) {
				assert( p.releaseSteps == old.releaseSteps + 1 );
				assert( !t.changes().grip );
				for ( int i = 0; i < 2; ++i ) {
					assert( p.hand[i].load == 0 && p.hand[i].weight <= old.hand[i].weight + 1.e-6f );
					assert( simd_distance( p.hand[i].at, old.hand[i].at ) < 1.6f );
				}
			}
			for ( int i = 0; i < 2; ++i ) {
				assert( p.hand[i].load >= 0 && p.hand[i].load <= 1.01f );
				if ( old.hand[i].load > .005f && p.hand[i].load > .005f )
					peakSlip = std::max( peakSlip, simd_distance( old.hand[i].at, p.hand[i].at ) );
			}
			if ( t.mantling() ) {
				const bool down = t.phase == P::Lower || t.phase == P::Board;
				const float u = down ? 1 - t.fraction() : t.fraction();
				if ( u < .87f )
					assert( std::max( { p.hand[0].load, p.hand[1].load, p.foot[0].load, p.foot[1].load } ) >
							.02f );
			}
			if ( t.phase == P::Climb ) {
				unsigned support = 0;
				for ( int i = 0; i < 2; ++i )
					support += ( p.hand[i].load > .1f ) + ( p.foot[i].load > .1f );
				assert( support >= 3 );
			}
			q.old = t.position;
			q.yaw = t.yaw;
			q.velocity = t.velocity;
			q.grounded = t.grounded();
			q.airborne = false;
			hits += int( t.landed );
		}
		++count;
		return own;
	}
	void seek( P target, V2 wish = {}, uint16_t keys = 0, unsigned budget = 900 ) {
		while ( t.phase != target && budget-- )
			step( wish, keys );
		assert( t.phase == target );
	}
	void summary( const char* name ) const {
		assert( peakSlip < .02f );
		printf( "%s %u ticks, peak root %.3f cm, yaw %.3f rad/tick, loaded target slip %.3f cm\n", name, count,
				peak, peakTurn, peakSlip );
	}
};
void capHeight() {
	const auto& motion = resources::NellTraversal::Dancer.data;
	auto compressed = motion;
	compressed.vaultYieldCm = -1;
	assert( !validTraversal( compressed ) );
	Trial low( V3{ 1390, 2076, 0 } ), high( V3{ 1390, 2076, 0 } );
	low.ground.sites[0].origin.z = 52;
	high.ground.sites[0].origin.z = 99;
	low.q.velocity = high.q.velocity = V3{ 460, 0, 0 };
	unsigned loaded = 0;
	do {
		low.step( V2{ 1, 0 }, V );
		high.step( V2{ 1, 0 }, V );
		assert( low.t.phase == high.t.phase );
		const auto& l = low.t.shape();
		const auto& h = high.t.shape();
		if ( l.hand[0].load > .02f ) {
			++loaded;
			assert( l.hand[0].weight == 1 && h.hand[0].weight == 1 );
			assert( l.hand[0].at.z == 52 && h.hand[0].at.z == 99 );
			assert( std::abs( h.shift.z - l.shift.z - 47 ) < .001f );
		}
	} while ( low.t.engaged() && low.count < 150 );
	assert( loaded >= 4 && low.t.landed && high.t.landed );
	assert( std::abs( low.t.shape().shift.z - high.t.shape().shift.z ) < .001f );
}

// A brief press during a flight belongs to a specific cap and the
// incoming heel. Test both leads and the same command as a jump edge.
void runningContact() {
	for ( int mirror : { -1, 1 } ) {
		const unsigned side = mirror > 0 ? 1u : 0u;
		const unsigned foot = 1u << side;
		for ( float height : { 52.f, 82.5f, 99.f } ) {
			Trial run( V3{ 1359, 2076, 0 } );
			run.ground.sites[0].origin.z = height;
			run.q.velocity = V3{ 540, 0, 0 };
			run.q.run = { {}, .8185f, .3091f, .3532f, 1 - side, false };
			const bool jump = mirror > 0;
			assert( !run.step( { 1, 0 }, 0, jump, jump ? 0 : V ) );
			assert( run.t.waitingForFoot() && run.t.awake( {}, false ) && !run.t.engaged() );
			assert( run.t.grounded() && !run.t.launched && !run.t.changes().any() );
			std::swap( run.ground.sites[0], run.ground.sites[2] );
			for ( int i = 1; i < 8; i++ ) {
				run.q.old.x += 4.5f;
				run.q.run.through += .023593f;
				assert( !run.step( { 1, 0 } ) && run.t.waitingForFoot() );
				assert( run.t.approachSpeed() > 0 && !run.t.changes().any() );
			}
			run.q.old.x += 4.5f;
			const V3 mark{ run.q.old.x + 16.f, 2076.f + 7.f * mirror, 10.6f };
			run.q.run = { mark, .0073f, .3091f, .3532f, side, true };
			assert( run.step( { .93f, .35f * mirror } ) );
			const auto grip = mirror > 0 ? 1u : 2u;
			assert( run.t.entered && !run.t.launched && run.t.grounded() && run.t.hands() == grip );
			assert( !run.t.waitingForFoot() && run.t.approachSpeed() == 0 );
			assert( run.t.shape().foot[side].load > 0 && !run.t.changes().plant );
			run.q.run = {};
			unsigned presses = 0, lifts = 0, release = 0, lands = 0, loaded = 0;
			for ( int i = 0; run.t.engaged() && i < 180; i++ ) {
				if ( run.t.grounded() ) {
					assert( simd_distance( run.t.shape().foot[side].at, mark ) < .001f );
					++loaded;
				}
				run.step( { 1, 0 } );
				const auto e = run.t.changes();
				assert( run.t.launched == ( e.lift != 0 ) );
				if ( e.lift ) {
					assert( e.lift == foot && !run.t.grounded() );
					++lifts;
				}
				if ( e.grip ) {
					assert( e.grip == grip && lifts == 1 );
					++presses;
				}
				if ( e.letGo ) {
					assert( e.letGo == grip );
					++release;
				}
				if ( e.plant ) {
					assert( run.t.landed && run.t.grounded() && e.plant == ( 1u << run.t.leadingFoot() ) );
					++lands;
				}
			}
			assert( loaded >= 4 && lifts == 1 && presses == 1 && release == 1 && lands == 1 && run.hits == 1 );
		}
	}
	// An earlier approach needs less speed, while a late one must
	// stay in ordinary locomotion if no supported launch is possible.
	Trial early( V3{ 1302, 2076, 0 } );
	early.q.velocity = { 530, 0, 0 };
	early.q.run = { {}, .33f, .31f, .354f, 0, false };
	assert( !early.step( { 1, 0 }, V ) && early.t.waitingForFoot() );
	assert( early.t.approachSpeed() > 0 && early.t.approachSpeed() < 530 );
	early.t.reset();
	assert( !early.t.waitingForFoot() && !early.t.awake( {}, false ) );
	Trial late( V3{ 1445, 2076, 0 } );
	late.q.velocity = { 540, 0, 0 };
	late.q.run = { { 1461, 2069, 10 }, .02f, .31f, .354f, 0, true };
	assert( !late.step( { 1, 0 }, V ) && !late.t.waitingForFoot() && !late.t.changes().any() );
	auto cancel = []( auto change, V2 direction = V2{ 1, 0 } ) {
		Trial t( V3{ 1359, 2076, 0 } );
		t.q.velocity = { 540, 0, 0 };
		t.q.run = { {}, .82f, .31f, .354f, 1, false };
		assert( !t.step( { 1, 0 }, 0, false, V ) && t.t.waitingForFoot() );
		change( t );
		assert( !t.step( direction ) );
		assert( !t.t.waitingForFoot() && !t.t.changes().any() && !t.t.awake( {}, false ) );
	};
	for ( float side : { -1.f, 1.f } )
		cancel( []( Trial& ) {}, V2{ -.71f, .71f * side } );
	cancel( []( Trial& t ) { t.q.interrupt = true; } );
	cancel( []( Trial& t ) { t.q.freeHands = 0; } );
	cancel( []( Trial& t ) { t.q.allow = false; } );
	cancel( []( Trial& t ) { t.q.run = {}; } );
	cancel( []( Trial& t ) { t.ground.upperBar = true; } );
	cancel( []( Trial& t ) { t.ground.loaded = false; } );
	cancel( []( Trial& t ) { t.ground.sites[0].id++; } );
	cancel( []( Trial& t ) { t.ground.sites[0].origin.z++; } );
	cancel( []( Trial& t ) { t.q.old.z += 2; } );
}

void effects() {
	static_assert(
		!std::is_assignable_v<decltype( ( std::declval<TraversalReply>().next ) ), TraversalComponent> );
	using namespace resources::NellTraversal;
	static_assert( find( Dancer.uuid ) == &Dancer );
	static_assert( validTraversal( Dancer.data ) );
	Registry world;
	const auto player = world.create();
	Trial source( V3{ 2845, 2115, 0 } );
	auto q = source.q;
	q.intent.pressed = V;
	const Context<Command::Services> context{ world, { source.ground, source.ground, source.clearance() } };
	const auto plan = player.send( Command{ q } );
	q.freeHands = 7;
	assert( !source.ground.queries );
	auto absent = plan.run( context );
	assert( !absent && std::get<Delivery>( absent.error() ) == Delivery::Unhandled );
	assert( world.attach( player, TraversalComponent{} ) );
	auto invalid = player.send( Command{ q } ).run( context );
	assert( !invalid && std::get<TraverseError>( invalid.error() ) == TraverseError::InvalidCommand );
	assert( !source.ground.queries );
	auto unsupported = source.q;
	unsupported.run = { { 0, 0, 10 }, .12f, .31f, .35f, 1, true };
	const auto badPlant = player.send( Command{ unsupported } ).run( context );
	assert( !badPlant && std::get<TraverseError>( badPlant.error() ) == TraverseError::InvalidCommand );
	assert( !source.ground.queries );
	const auto start = plan.run( context );
	assert( start && start.value().ownsRoot && start.value().changes().to == P::Catch );
	assert( !world.get<TraversalComponent>( player )->actor.state.engaged() );
	const auto again =
		plan.map( []( const TraversalReply& r ) { return hash( r.next.actor.state ); } ).run( context );
	assert( again && again.value() == hash( start.value().next.actor.state ) );
	assert( world.replace( player, start.value().next ) );
	const auto prior = hash( world.get<TraversalComponent>( player )->actor.state );
	source.ground.loaded = false;
	const auto lost = plan.run( context );
	assert( !lost && std::get<TraverseError>( lost.error() ) == TraverseError::LostSupport );
	assert( hash( world.get<TraversalComponent>( player )->actor.state ) == prior );
	source.ground.loaded = true;
	auto invalidProfile = Dancer.data;
	invalidProfile.vaultRotationLength = 0;
	assert( !validTraversal( invalidProfile ) );
	auto badSupport = Dancer.data;
	badSupport.vaultLoadingShare = 0;
	assert( !validTraversal( badSupport ) );
	auto arc = Dancer.data;
	arc.catchReachEnd = .65f;
	assert( !validTraversal( arc ) );
	arc = Dancer.data;
	arc.catchBlend = 0.f;
	assert( !validTraversal( arc ) );
	arc = Dancer.data;
	arc.catchClearEnd = arc.catchClearStart;
	assert( !validTraversal( arc ) );
	const Uuid other{ { 1 } };
	const Resource<Data> invalidResource{ other, invalidProfile };
	assert( world.replace( player, TraversalComponent{ { &invalidResource } } ) );
	const auto rejected = plan.run( context );
	assert( !rejected && std::get<TraverseError>( rejected.error() ) == TraverseError::InvalidMotion );
	auto slower = Dancer.data;
	slower.catchSeconds *= 2;
	const Resource<Data> modified{ other, slower };
	assert( world.replace( player, TraversalComponent{ { &modified } } ) );
	const auto retimed = plan.run( context );
	assert( retimed && retimed.value().next.actor.base == &modified );
	assert( retimed.value().next.actor.state.fraction() < .51f * start.value().next.actor.state.fraction() );
	const auto snapshot = world;
	assert( world.destroy( player ) );
	const auto stale = plan.run( context );
	assert( !stale && std::get<Delivery>( stale.error() ) == Delivery::Stale );
	assert( snapshot.get<TraversalComponent>( player )->actor.base == &modified );
	assert( start.value().changes().to == P::Catch );
	auto crossed = Dancer.data;
	crossed.ladderSecondStart = crossed.ladderFirstEnd;
	assert( !validTraversal( crossed ) );
	auto malformed = Dancer.data;
	malformed.vaultFastSeconds = malformed.vaultSlowSeconds + .01f;
	assert( !validTraversal( malformed ) );
	graph::VaultFlight::Trace trace{};
	auto flight = graph::VaultFlight::inspect( { 200, 500, 1, 180, .59f, .56f, .89f, .86f, 105 }, trace );
	assert( flight.seconds == .56f && flight.exitCmS == trace.maximum && trace.preserved > flight.exitCmS );
}
void profiles() {
	// Ground is observed through the same immutable service the actor received.
	const V2 up{ 1, 0 };
	const V3 lip{ 2845, 2115, 0 }, bar{ 1435, 2076, 0 };
	Trial shortReach( bar ), grip( lip ), jump( bar );
	shortReach.profile.normalReachMinCm = 37.f;
	shortReach.profile.normalReachMaxCm = 52.f;
	assert( !shortReach.step( up, V ) && !shortReach.t.engaged() );
	grip.profile.minHaulHandCapacity = .87f;
	grip.q.hand[1] = .67f;
	assert( !grip.step( up, V ) && !grip.t.engaged() );
	jump.profile.minVaultCapacity = .88f;
	jump.q.legs = .71f;
	assert( !jump.step( up, V ) && !jump.t.engaged() );

	// Same launch target and gait speed. A different rise moves only the
	// vertical arc. The descent and landing energy must use the same height.
	Trial a( V3{ 1390, 2076, 0 } ), b( V3{ 1390, 2076, 0 } );
	a.q.velocity = b.q.velocity = V3{ 350, 0, 0 };
	b.profile.vaultApexRiseCm = 48.f;
	float peakA = 0, peakB = 0;
	for ( int n = 0; n < 220; ++n ) {
		assert( a.step( up, V ) && b.step( up, V ) );
		assert( a.t.phase == b.t.phase );
		assert( simd_all( a.q.old.xy == b.q.old.xy ) );
		peakA = std::max( peakA, a.q.old.z );
		peakB = std::max( peakB, b.q.old.z );
		if ( a.t.landed ) {
			assert( b.t.landed && b.t.landingSpeed > a.t.landingSpeed );
			break;
		}
	}
	assert( a.hits == 1 && b.hits == 1 );
	assert( std::abs( peakB - peakA - 4.f ) < .02f );

	Trial low( V3{} );
	low.profile.standingHeightCm = 183.f;
	low.profile.crouchDropCm = 38.f;
	for ( int i = 0; i < 180; ++i )
		low.step( {}, X );
	assert( low.t.low == 1.f && Traversal::height( low.t.low, low.profile ) == 145.f );
	low.ground.overhead = 155.f;
	for ( int i = 0; i < 180; ++i )
		low.step();
	assert( std::abs( Traversal::height( low.t.low, low.profile ) - 155.f ) < .01f );
	low.ground.overhead = 500.f;
	for ( int i = 0; i < 180; ++i )
		low.step();
	assert( low.t.low == 0.f && low.t.lowRate == 0.f );
	assert( low.t.phase == P::Free && !low.t.changes().any() );

	// A fitted host provides its own radius. Do not hydrate another body
	// from the actor's standalone clearance, even on the first low step.
	struct Roof : Ground {
		mutable float radiusSeen{};
		float ceiling( V3 p, float radius ) const {
			radiusSeen = radius;
			return p.z + 300.f;
		}
	} roof;
	auto q = low.q;
	q.intent = { X, X };
	Traversal one;
	auto& data = resources::NellTraversal::Dancer.data;
	assert( !one.step( roof, roof, q, data, Traversal::Clearance( low.profile, 22.5f ) ) );
	assert( roof.radiusSeen == 22.5f );
	one.reset();
	low.profile.defaultCapsuleRadiusCm = 29.25f;
	assert( !one.step( roof, roof, q, data, low.clearance() ) && roof.radiusSeen == 29.25f );
}

} // namespace
int main() {
	profiles();
	runningContact();
	effects();
	capHeight();
	static_assert( !std::is_assignable_v<decltype( ( std::declval<Traversal::Changes>().grip ) ), uint8_t> );
	Trial bar( V3{ 1435, 2076, 0 } );
	bar.ground.upperBar = true;
	assert( !bar.step( {}, V ) );
	assert( !bar.t.changes().any() && !bar.t.engaged() );
	bar.ground.upperBar = false;
	assert( bar.step( {}, V ) );
	auto before = bar.t.changes();
	bar.seek( P::Free );
	assert( before.from == P::Free && before.to == P::Vault );
	Trial reordered( V3{ 2845, 2115, 0 } );
	reordered.step( {}, V );
	reordered.seek( P::Hang );
	std::swap( reordered.ground.sites[1], reordered.ground.sites[2] );
	reordered.step();
	assert( reordered.t.phase == P::Hang && !reordered.t.changes().any() );
	reordered.ground.sites[2].brace.projection = 4.f;
	bool replaced = false;
	try {
		reordered.step();
	} catch ( const std::logic_error& ) {
		replaced = true;
	}
	assert( replaced );
	Trial runner( V3{ 1390, 2076, 0 } );
	runner.q.velocity = V3{ 460, 0, 0 };
	runner.step( V2{ 1, 0 }, V );
	runner.seek( P::Free, V2{ 1, 0 }, V );
	assert( runner.t.runout() && runner.t.changes().plant == 2 && runner.q.velocity.x > 350 );
	unsigned quiet = runner.ground.queries;
	for ( int i = 0; i < 35; i++ )
		runner.step( {}, V );
	assert( !runner.t.runout() && !runner.t.awake( { 0, V }, false ) && runner.ground.queries == quiet );
	runner.step();
	assert( !runner.t.awake( {}, false ) );
	Trial walker( V3{ 1435, 2076, 0 } );
	walker.q.freeHands = 2;
	walker.step( V2{ 1, 0 }, V );
	walker.seek( P::Free, V2{ 1, 0 } );
	assert( walker.t.runout() && walker.t.changes().plant == 1 && walker.q.velocity.x > 100 );

	Trial edges( V3{ 2845, 2115, 0 } );
	assert( !edges.t.awake( {}, false ) );
	for ( int i = 0; i < 36; ++i )
		assert( !edges.step() );
	assert( edges.ground.queries == 0 );
	unsigned grip = 0, drop = 0, ground = 0, released = 0, acquired = 0, lowered = 0, rise = 0;
	int landing = -1;
	float priorWeight = 1, travel = 0;
	for ( int i = 0; i < 520; ++i ) {
		edges.step( {}, 0, false, i == 4 || i == 352 ? X : i == 154 ? V : 0 );
		auto& t = edges.t;
		acquired += t.entered;
		lowered += t.changes().lower;
		rise += t.changes().rise;
		grip += t.changes().grip;
		released += t.changes().letGo;
		drop += t.changes().drop;
		ground += t.landed;
		const float hand = t.shape().hand[0].weight;
		if ( t.landed ) {
			landing = i;
			travel = priorWeight - hand;
			assert( travel > .005f );
		} else if ( landing >= 0 && i == landing + 1 ) {
			// The arm is still moving through boot receipt, on its original clock.
			assert( priorWeight - hand > .5f * travel && priorWeight - hand < 1.5f * travel );
		}
		priorWeight = hand;
	}
	assert( lowered == 1 && rise == 1 && acquired == 1 && grip == 3 && drop == 1 && released == 3 &&
			ground == 1 );
	assert( !edges.t.awake( {}, false ) );
	// The same request from rest with either free hand, both hands at
	// close quarters, and an already single-supported approach.
	for ( const auto& mode : std::array<std::array<unsigned, 3>, 4>{
			{ {1,3,1}, {2,3,2}, {3,3,3}, {3,2,1} } } ) {
		Trial bound( V3{ mode[2] == 3 ? 1453.f : 1435.f, 2076.f, 0.f } );
		bound.q.freeHands = mode[0];
		bound.q.stance = mode[1];
		unsigned lifted=0, loaded=0, free=0, arrivals=0, flights=0;
		int supporting=0, press=0, first=-1, next=-1;
		unsigned received=0;
		for ( int n=0; n<240; ++n ) {
			assert( bound.step( {}, n ? 0 : V ) );
			const auto signal = bound.t.changes();
			if ( n == 0 )
				assert( bound.t.vaulting() && bound.t.hands() == mode[2] && bound.t.grounded() );
			if ( bound.t.vaulting() && bound.t.grounded() ) {
				++supporting;
				assert( !bound.t.launched && bound.t.position.z == 0 && !signal.grip );
			}
			if ( signal.lift ) {
				assert( ( signal.lift & lifted ) == 0 );
				lifted |= signal.lift;
			}
			if ( bound.t.launched ) {
				assert( lifted == mode[1] && !bound.t.grounded() && !signal.grip );
				++flights;
			}
			if ( signal.grip ) {
				assert( flights==1 && !loaded && signal.grip==mode[2] );
				loaded=signal.grip;
			}
			if ( signal.letGo ) {
				assert( loaded && !free && signal.letGo==loaded );
				free=signal.letGo;
			}
			if ( bound.t.vaulting() && loaded && !free ) ++press;
			if ( signal.plant ) {
				assert( !signal.lift && free == mode[2] && ( received & signal.plant ) == 0 );
				if ( !received ) {
					assert( bound.t.landed && signal.plant == ( 1u << bound.t.leadingFoot() ) );
					first = n;
				} else {
					assert( !bound.t.landed && first < n );
					next = n;
				}
				received |= signal.plant;
			}
			if ( bound.t.landed ) {
				assert( free==mode[2] && bound.t.grounded() );
				++arrivals;
			}
			if ( !bound.t.engaged() ) break;
		}
		assert( received == 3 && next > first );
		assert( supporting>=12 && flights==1 && press>=2 && arrivals==1 && !bound.t.engaged() );
		std::printf("Rail from %u supporting feet, hands %u, floor %d grip %d\n", mode[1],mode[2],supporting,press);
	}

	Trial repeated( V3{ 1435, 2076, 0 } );
	for ( unsigned wanted : { 1u, 1u, 2u, 1u, 3u, 1u, 1u, 1u } ) {
		repeated.q.old = V3{ 1435, 2076, 0 };
		assert( repeated.step( {}, 0, false, V ) );
		assert( repeated.t.vaulting() && repeated.t.hands() == wanted );
		unsigned take = 0, give = 0;
		while ( repeated.t.engaged() ) {
			take += repeated.t.changes().grip;
			give += repeated.t.changes().letGo;
			repeated.step();
		}
		assert( take == wanted && give == wanted );
		for ( int n = 0; n < 22; ++n )
			repeated.step();
		assert( !repeated.t.awake( {}, false ) );
	}
	assert( repeated.hits == 8 );
	repeated.summary( "Repeated cap" );

	Trial idle( V3{ 0, 0, 0 } );
	for ( int i = 0; i < 95; ++i )
		assert( !idle.step( {}, X ) );
	assert( idle.t.low > .99f );
	idle.ground.overhead = 140;
	for ( int i = 0; i < 100; ++i )
		idle.step();
	assert( Traversal::height( idle.t.low, idle.profile ) <= 140.01f );
	idle.ground.overhead = 50000;
	for ( int i = 0; i < 150; ++i )
		idle.step();
	assert( idle.t.low == 0 && idle.t.lowRate == 0 );
	const V2 up{ 1, 0 }, down{ -1, 0 }, right{ 0, 1 }, left{ 0, -1 };
	Trial lip( V3{ 2845, 2115, 0 } );
	lip.trace = true;
	for ( int i = 0; i <= 620; ++i ) {
		lip.step( i >= 260 && i < 320	? right
				  : i >= 350 && i < 410 ? left
										: V2{},
				  0, i == 445, i == 150 ? V : 0 );
		if ( i == 245 )
			assert( lip.t.phase == P::Hang );
	}
	assert( !lip.t.engaged() && lip.q.old.z == 202 && std::abs( lip.q.old.y - 2115 ) < .02 );
	lip.summary( "Lip" );
	Trial pull( V3{ 3053, 2115, 202 } );
	pull.step( up, V );
	pull.seek( P::Pull, up, V );
	pull.seek( P::Free );
	assert( pull.q.old.z == 384 );
	pull.summary( "Upper lip" );
	Trial lower( V3{ 3171, 2115, 384 }, float( M_PI ) );
	lower.step( down, V );
	lower.seek( P::Hang );
	lower.step( {}, 0, false, X );
	lower.seek( P::Free );
	assert( lower.q.old.z == 202 && lower.hits == 1 );
	lower.summary( "Lower/drop" );
	Trial ladder( V3{ 3044, 2720, 0 } );
	ladder.trace = true;
	ladder.step( up, V );
	ladder.seek( P::Over, up, V );
	ladder.seek( P::Free );
	assert( ladder.q.old.z == 384 );
	ladder.summary( "Ladder" );
	Trial descent( V3{ 3171, 2720, 384 }, float( M_PI ) );
	descent.trace = true;
	descent.step( down, V );
	descent.seek( P::Leave, down, V );
	descent.seek( P::Free );
	assert( descent.q.old.z == 0 );
	descent.summary( "Descend" );
	Trial reverse( V3{ 3044, 2720, 0 } );
	reverse.step( up, V );
	reverse.seek( P::Climb, up, V );
	reverse.seek( P::OnRungs );
	reverse.step( down, V );
	reverse.seek( P::Leave, down, V );
	reverse.seek( P::Free );
	assert( reverse.q.old.z == 0 );
	Trial weak( V3{ 2845, 2115, 0 } );
	weak.q.hand[0] = .08f;
	assert( !weak.step( up, V ) );
	weak.q.hand[0] = 1;
	weak.q.freeHands = 1;
	assert( !weak.step( up, V ) );
	weak.q.freeHands = 3;
	weak.ground.sealed = true;
	assert( !weak.step( up, V ) );
	weak.ground.sealed = false;
	weak.step( up, V );
	weak.seek( P::Hang );
	weak.q.hand[1] = .08f;
	weak.step();
	assert( weak.t.phase == P::Fall );
	weak.seek( P::Free );
	assert( weak.hits == 1 );
	Trial sudden( V3{ 2845, 2115, 0 } );
	sudden.step( up, V );
	sudden.seek( P::Hang );
	sudden.ground.loaded = false;
	bool lost = false;
	try {
		sudden.step();
	} catch ( const std::logic_error& ) {
		lost = true;
	}
	assert( lost );
	sudden.t.reset();
	assert( !sudden.t.engaged() && sudden.t.low == 0 );
	Trial cap( V3{ 1390, 2076, 0 } );
	cap.q.velocity = { 350, 0, 0 };
	cap.step( up, V );
	assert( cap.t.vaulting() && cap.t.hands() == 1 );
	cap.seek( P::Free );
	assert( cap.hits == 1 && cap.q.old.z == 0 );
	cap.summary( "Vault" );
	Trial rightHand( V3{ 1434, 2076, 0 } );
	rightHand.q.freeHands = 2;
	rightHand.step( up, V );
	assert( rightHand.t.hands() == 2 );
	Trial noHand( V3{ 1434, 2076, 0 } );
	noHand.q.freeHands = 0;
	assert( !noHand.step( up, V ) );
	Trial lift( V3{ 2845, 2115, 0 } );
	float prior[2]{};
	for ( int n = 0; n < 52; ++n ) {
		lift.step( up, n ? 0 : V );
		for ( int side = 0; side < 2; ++side ) {
			const auto& limb = lift.t.shape().hand[side];
			assert( limb.weight >= prior[side] && limb.weight - prior[side] < .035f );
			assert( !limb.load || limb.weight == 1.f );
			prior[side] = limb.weight;
		}
		if ( n == 10 )
			assert( prior[0] > .12f && prior[1] > 0 && prior[0] > prior[1] );
	}
	assert( lift.t.grip( 0 ) > 0 && lift.t.grip( 1 ) > 0 );
	Trial actualAir( V3{ 2865, 2115, 25 } );
	actualAir.q.grounded = false;
	actualAir.q.airborne = true;
	actualAir.step( up, V );
	assert( simd_all( actualAir.t.shape().clearance[0] == V2{ 1.28f, 1.42f } ) );
	actualAir.seek( P::Hang );
	assert( actualAir.t.phase == P::Hang && actualAir.t.grip( 1 ) > .5f );
	actualAir.summary( "Air catch" );
}
