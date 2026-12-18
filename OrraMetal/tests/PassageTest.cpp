#include "Game/Physics/Driven.hpp"
#include "Game/Physics/PassageWater.hpp"
#include "Game/Physics/World.hpp"
#include <cstdio>
#include <stdexcept>

namespace {
using namespace orra;
using namespace orra::physics;
using passage::Edge;
using passage::Fault;
using passage::Reason;
void check( bool test, const char* label ) {
	if ( !test )
		throw std::runtime_error( label );
}
void near( float value, float expected, const char* label ) {
	if ( !( std::abs( value - expected ) < .00001f ) ) {
		std::fprintf( stderr, "%s got %.10g target %.10g\n", label, value, expected );
		throw std::runtime_error( label );
	}
}
struct Bound {
	Registry world;
	DriveBindings drivers;
	Entity foot = attach( 401, patterns::Receiver );
	Entity hull = attach( 402, patterns::Waterplane );
	Entity pads = attach( 404, patterns::PairedPalm );
	Entity other = attach( 403, patterns::Transport );
	Entity attach( uint32_t id, const ContactPattern& pattern ) {
		const auto who = world.create();
		check( world.bind( id, who ), "Register owner" );
		drivers.attach( world, who, id, pattern );
		return who;
	}
	Probe site( Entity e, unsigned index, V3 p = {} ) const {
		const auto* pose = world.get<Driven>( e );
		check( pose && index && index < 0x10000, "Register station" );
		const auto address = pose->shape.state;
		return { address.root | index, p, 2.f, 0, true, address.instance, 7, address.observePassage };
	}
	const passage::Listener& listener( Entity e ) const {
		const auto* p = world.get<PassageObserver>( e );
		check( p != nullptr, "Opt-in observer omitted" );
		return p->policy.state;
	}
};
constexpr auto bound = []( uint64_t ) { return true; };
FluidWorld reach() {
	const FluidBox water{ 700, { -12, -90, -40 }, { 12, 90, 0 } };
	FluidWorld fluid;
	check( fluid.setWater( { &water, 1 } ), "Water setup" );
	return fluid;
}
void through( bool inverse ) {
	Bound b;
	check( !b.world.get<PassageObserver>( b.other ) && b.listener( b.hull ).instance == 402 &&
			   b.listener( b.foot ).instance == 401,
		   "Profile eligibility changed" );
	const Entity who = inverse ? b.hull : b.foot;
	const float x = inverse ? 20.f : -20.f;
	const auto a = b.site( who, 23, { x, 0, -1 } ), z = b.site( who, 23, { -x, 0, -1 } );
	auto fluid = reach();
	auto alone = fluid;
	auto baseline = fluid;
	// Both centres are outside the channel. The older single-point
	// cache cannot infer this path and has no pressure to commit.
	const auto prior = baseline.drive( a.id, a.localCm, a.radiusCm, false );
	baseline.step( earth );
	const auto missed = baseline.drive( z.id, z.localCm, z.radiusCm, true );
	check( prior.state == water::TransitState::Dry && missed.state == water::TransitState::Dry,
		   "Control unexpectedly retained an off-reach path" );
	passage::Water history;
	const auto before = fluid.digest();
	const auto query = fluid.transit( a.localCm, z.localCm, z.radiusCm );
	check( fluid.digest() == before, "Passive probe charged water" );
	const auto load = passage::drive( history, fluid, z, &a, true );
	const auto physics = alone.drive( z.id, a.localCm, z.localCm, z.radiusCm );
	check( query.state == water::TransitState::Wet && load.reach == 700 && !load.startsWet && !load.endsWet &&
			   query.begin == load.begin && query.end == load.end && physics.fraction == load.fraction,
		   "Committed and passive trajectories disagree" );
	check( history.commit( b.world, bound ) == Fault::None, "Crossing delivery" );
	check( history.changes().size() == 1 && !history.contains( z.id ) && history.totals().crossed == 1 &&
			   history.totals().occupied == 0 && b.listener( who ).total.crossed == 1,
		   "Lost or duplicated transit" );
	const auto& event = history.changes().front();
	check( event.site.station == z.id && event.site.reach == 700 && event.site.part == z.part &&
			   event.edge == Edge::Cross && event.reason == Reason::Travel,
		   "Misaddressed passage" );
	near( event.begin, .2f, "Entry fraction" );
	near( event.end, .8f, "Exit fraction" );
	near( load.fraction, 27.f / 32.f, "Mean wet cap" );
	fluid.step( earth );
	alone.step( earth );
	check( fluid.digest() == alone.digest(), "Observer changed physical reaction" );
	check( history.commit( b.world, bound ) == Fault::None && history.changes().empty() &&
			   b.listener( who ).total.crossed == 1,
		   "Cross replayed during an idle publication" );
	std::printf( "passage direction %d old dry, wet %.9g..%.9g share %.9g unchanged fluid %d\n", int( inverse ),
				 load.begin, load.end, load.fraction, int( fluid.digest() == alone.digest() ) );
}
void placement() {
	Bound b;
	auto fluid = reach();
	passage::Water set;
	const auto a = b.site( b.hull, 5, { -80, 0, -1 } ), z = b.site( b.hull, 5, { 80, 0, -1 } );
	const auto reset = passage::drive( set, fluid, z, &a, false );
	check( reset.state == water::TransitState::Dry && set.commit( b.world, bound ) == Fault::None &&
			   set.changes().empty(),
		   "Teleport made an imaginary crossing" );
	const auto wet = b.site( b.hull, 5, { 0, 0, -10 } );
	const auto placed = passage::drive( set, fluid, wet, &a, false );
	check( placed.startsWet && placed.endsWet && set.commit( b.world, bound ) == Fault::None &&
			   set.changes().size() == 1 && set.changes().front().reason == Reason::Placement &&
			   set.changes().front().begin == 1 && set.contains( wet.id ),
		   "Submerged placement began at the wrong time" );
	// An actual admission failure must not be interpreted as a dry exit.
	const auto duplicate = passage::drive( set, fluid, wet, &wet, true );
	check( duplicate.state == water::TransitState::Duplicate &&
			   set.commit( b.world, bound ) == Fault::Duplicate && set.changes().empty() &&
			   set.contains( wet.id ) && b.listener( b.hull ).total.occupied == 1,
		   "Duplicate transfer erased occupancy" );
	fluid.step( earth );
	const V3 shift{ -472.5f, 802.f, 0 };
	fluid.shift( shift );
	auto moved = wet;
	moved.localCm += shift;
	passage::drive( set, fluid, moved, &moved, true );
	check( set.commit( b.world, bound ) == Fault::None && set.changes().empty() && set.contains( wet.id ),
		   "Origin shift created a transition" );
	fluid.step( earth );
	auto outside = moved;
	outside.localCm.x += 24;
	passage::drive( set, fluid, outside, &moved, true );
	check( set.commit( b.world, bound ) == Fault::None && set.changes().size() == 1 &&
			   set.changes()[0].edge == Edge::Exit && !set.contains( wet.id ) &&
			   b.listener( b.hull ).total.occupied == 0,
		   "Wet exit did not retire membership" );
	near( set.changes()[0].begin, .5f, "Outer bank time" );
	std::puts( "passage placement, failed admission, rebase and exit" );
}

passage::Witness wet( const Probe& p, uint64_t reach, bool continuing = false ) {
	return { { p.id, reach, p.instance, p.part }, continuing ? 0.f : .25f, 1, continuing, true, true };
}
void membership() {
	Bound b;
	const auto foot = b.site( b.foot, 4 ), hull = b.site( b.hull, 3 );
	passage::Set<2> events;
	events.offer( wet( hull, 10 ) );
	events.offer( wet( foot, 20 ) );
	auto replay = events;
	auto copy = b.world;
	check( events.commit( b.world, bound ) == Fault::None && events.changes().size() == 2 &&
			   events.totals().occupied == 2 && events.changes()[0].site.station == foot.id,
		   "Unstable station ordering" );
	check( replay.commit( copy, bound ) == Fault::None && replay.digest() == events.digest(),
		   "A copied batch diverged" );
	events.offer( wet( hull, 11, true ) );
	events.offer( wet( foot, 20, true ) );
	replay.offer( wet( foot, 20, true ) );
	replay.offer( wet( hull, 11, true ) );
	check( events.commit( b.world, bound ) == Fault::None && events.changes().empty() &&
			   replay.commit( copy, bound ) == Fault::None && replay.digest() == events.digest() &&
			   b.listener( b.hull ).total.entered == 1,
		   "A connected seam duplicated visits" );
	events.offer( wet( hull, 11, true ) );
	events.offer( wet( foot, 20, true ) );
	events.offer( wet( b.site( b.foot, 9 ), 20 ) );
	check( events.commit( b.world, bound ) == Fault::Capacity && events.contains( hull.id ) &&
			   events.contains( foot.id ) && events.changes().empty(),
		   "Capacity fabricated a dry exit" );
	const auto old = b.hull;
	const auto delayed = old.send( passage::Observe{ old } );
	check( b.world.destroy( old ), "Retire observer" );
	b.hull = b.attach( 402, patterns::Waterplane );
	check( old.index == b.hull.index && old.generation != b.hull.generation, "Generation reuse control" );
	const auto fresh = b.site( b.hull, 3 );
	check( fresh.id != hull.id, "Reused driver station" );
	events.offer( wet( foot, 20, true ) );
	events.offer( wet( fresh, 11 ) );
	check( events.commit( b.world, bound ) == Fault::None && events.changes().size() == 2 &&
			   events.changes()[0].reason == Reason::Retired && events.changes()[0].site.station == hull.id &&
			   events.changes()[1].site.station == fresh.id && b.listener( b.hull ).total.exited == 0 &&
			   b.listener( b.hull ).total.entered == 1,
		   "A replacement inherited an exit" );
	check( !delayed.run( Context<passage::Observe::Services>{ b.world, {} } ),
		   "A destroyed receiver remained addressable" );
	check( events.commit( b.world, []( uint64_t ) { return false; } ) == Fault::None &&
			   events.changes().size() == 2 && !events.totals().occupied &&
			   !b.listener( b.hull ).total.occupied && !b.listener( b.foot ).total.occupied,
		   "Missing sites lost their retirement" );
	std::puts( "passage order, replay, seam, capacity, sparse retirement" );
}
void malformed() {
	Bound b;
	const auto a = b.site( b.foot, 3 );
	auto wrong = b.site( b.hull, 4 );
	wrong.instance = a.instance;
	passage::Set<2> set;
	set.offer( wet( a, 12 ) );
	set.offer( wet( wrong, 12 ) );
	check( set.commit( b.world, bound ) == Fault::Mismatched && !b.listener( b.foot ).total.entered &&
			   !set.totals().occupied,
		   "An invalid owner partially committed" );
	set.offer( wet( a, 12 ) );
	set.offer( wet( a, 12 ) );
	check( set.commit( b.world, bound ) == Fault::Duplicate, "Duplicate accepted" );
	auto invalid = wet( a, 12 );
	invalid.end = invalid.begin;
	set.offer( invalid );
	check( set.commit( b.world, bound ) == Fault::Invalid, "A tangent had positive duration" );
	set.offer( wet( b.site( b.other, 9 ), 12 ) );
	check( set.commit( b.world, bound ) == Fault::Unbound, "Undeclared profile was inferred" );
	const auto orphan = b.site( b.hull, 15 );
	check( b.world.remove<Driven>( b.hull ), "Lost source control" );
	set.offer( wet( orphan, 12 ) );
	check( set.commit( b.world, bound ) == Fault::Unbound && !b.listener( b.hull ).total.entered,
		   "Detached driver still supplied witnesses" );
	check( b.world.remove<PassageObserver>( b.foot ), "Lost observer control" );
	set.offer( wet( a, 12 ) );
	check( set.commit( b.world, bound ) == Fault::Unbound && !set.totals().occupied &&
			   set.totals().rejected == 6,
		   "Missing observer did not fail" );
	std::puts( "passage invalid interval, duplicates, wrong and missing owners" );
}
void resetAndCut() {
	Bound b;
	const auto who = b.pads;
	const auto wet = b.site( who, 5, { 0, 0, -8 } );
	const auto shore = b.site( who, 5, { 300, 0, -8 } );
	auto fluid = reach();
	passage::Water history;
	passage::drive( history, fluid, wet, &wet, false );
	check( history.commit( b.world, bound ) == Fault::None && b.listener( who ).total.occupied == 1,
		   "Cut setup" );
	fluid.step( earth );
	auto snapshot = history;
	auto bodies = b.world;
	auto liquid = fluid;
	const auto liveDigest = history.digest();
	check( snapshot.digest() == liveDigest && snapshot.contains( wet.id ) && snapshot.changes().size() == 1,
		   "Unconsumed membership lost on copy" );
	// The old state may be replaced while the driver remains resident.
	// Releasing the set must not replay any unaccepted crossings.
	history.fail( Fault::Capacity );
	check( history.retire( b.world ) == Fault::None && history.changes().size() == 1 &&
			   history.changes()[0].reason == Reason::Retired && !history.totals().occupied &&
			   !b.listener( who ).total.occupied && b.listener( who ).total.exited == 1,
		   "Surviving driver inherited occupancy on reset" );
	check( history.retire( b.world ) == Fault::None && history.changes().empty() &&
			   b.listener( who ).total.exited == 1,
		   "Retirement replayed" );
	history = {};
	const auto dry = passage::drive( history, fluid, shore, &wet, false );
	check( dry.state == water::TransitState::Dry && history.commit( b.world, bound ) == Fault::None &&
			   history.changes().empty() && !b.listener( who ).total.occupied && history.digest() == 0,
		   "A new dry state inherited the old chart" );
	fluid.step( earth );
	passage::drive( history, fluid, wet, &shore, false );
	check( history.commit( b.world, bound ) == Fault::None && history.changes().size() == 1 &&
			   history.changes()[0].reason == Reason::Placement && b.listener( who ).total.occupied == 1 &&
			   b.listener( who ).total.entered == 2 && b.listener( who ).total.crossed == 0,
		   "Re-entry after a reset" );
	passage::drive( snapshot, liquid, wet, &wet, true );
	check( snapshot.commit( bodies, bound ) == Fault::None && snapshot.changes().empty() &&
			   snapshot.contains( wet.id ) && snapshot.digest() == liveDigest &&
			   bodies.get<PassageObserver>( who )->policy.state.total.entered == 1,
		   "Owner reset changed a saved branch" );
	liquid.step( earth );
	passage::drive( snapshot, liquid, shore, &wet, false );
	check( snapshot.commit( bodies, bound ) == Fault::None && snapshot.changes().size() == 1 &&
			   snapshot.changes()[0].reason == Reason::Interrupted &&
			   snapshot.changes()[0].edge == Edge::Exit && snapshot.changes()[0].begin == 0 &&
			   !snapshot.totals().occupied && !snapshot.totals().crossed,
		   "A cut fabricated continuous travel" );
	std::puts( "passage surviving observer reset, dry restart, saved branch and cut" );
}
void fullFrame() {
	Bound b;
	static_assert( FluidWorld::maxDrivers >= 8 + 18 + 6 );
	auto fluid = reach();
	passage::Water set;
	for ( unsigned i = 0; i < FluidWorld::maxDrivers; ++i ) {
		const auto e = i < 8 ? b.foot : ( i < 26 ? b.pads : b.hull );
		const auto p = b.site( e, i + 1, { 0, -64.f + 4.f * i, -10 } );
		const auto r = passage::drive( set, fluid, p, &p, false );
		check( r.state == water::TransitState::Wet && r.startsWet && r.endsWet,
			   "A displacing station lost admission" );
	}
	check( set.commit( b.world, bound ) == Fault::None && set.totals().occupied == FluidWorld::maxDrivers &&
			   set.changes().size() == FluidWorld::maxDrivers && b.listener( b.foot ).total.occupied == 8 &&
			   b.listener( b.pads ).total.occupied == 18 &&
			   b.listener( b.hull ).total.occupied == FluidWorld::maxDrivers - 26,
		   "Full station set lost observer occupancy" );
	const auto dry = b.site( b.hull, 1000, { 100, 0, 0 } );
	const auto excess = b.site( b.hull, 1001, { 0, 0, -10 } );
	check( passage::drive( set, fluid, dry, &dry, false ).state == water::TransitState::Dry,
		   "Dry observation exhausted water slots" );
	check( passage::drive( set, fluid, excess, &excess, false ).state == water::TransitState::Capacity &&
			   set.commit( b.world, bound ) == Fault::Capacity && set.changes().empty() &&
			   set.totals().occupied == FluidWorld::maxDrivers && b.listener( b.pads ).total.occupied == 18,
		   "A rejected admission silently forced exits" );
	check( set.commit( b.world, []( uint64_t ) { return false; } ) == Fault::None &&
			   set.totals().occupied == 0 && set.changes().size() == FluidWorld::maxDrivers &&
			   !b.listener( b.pads ).total.occupied,
		   "Full retirement lost prior ownership" );
	std::printf( "passage %d occupied, dry when full, rejected overflow, full retirement\n",
				 FluidWorld::maxDrivers );
}
void controls() {
	Bound b;
	for ( bool watch : { false, true } ) {
		auto a = b.site( b.foot, 1, { -20, 0, watch ? 2.f : -1.f } );
		a.observePassage = watch;
		auto z = a;
		z.localCm.x = 20;
		auto fluid = reach();
		auto expected = fluid;
		passage::Water set;
		const auto receipt = passage::drive( set, fluid, z, &a, true );
		const auto physical = expected.drive( a.id, a.localCm, z.localCm, z.radiusCm );
		check( watch == ( receipt.state == water::TransitState::Dry ) && receipt.state == physical.state &&
				   set.commit( b.world, bound ) == Fault::None && set.changes().empty() && !set.digest() &&
				   fluid.digest() == expected.digest(),
			   "Disabled or dry listener altered displacement" );
	}
	auto a = b.site( b.hull, 21, { -20, 0, -1 } );
	a.observePassage = false;
	auto z = a;
	z.localCm.x = 20;
	z.observePassage = true;
	auto fluid = reach();
	passage::Water set;
	const auto receipt = passage::drive( set, fluid, z, &a, true );
	check( receipt.state == water::TransitState::Wet && set.commit( b.world, bound ) == Fault::None &&
			   set.changes().empty(),
		   "A newly added listener fabricated pre-registration history" );
	std::puts( "passage opt-out, tangency and registration controls" );
}
} // namespace

int main() {
	std::setbuf( stdout, nullptr );
	through( false );
	through( true );
	placement();
	membership();
	malformed();
	resetAndCut();
	fullFrame();
	controls();
	std::printf( "Passage passed, ledger %zu B, receiver %zu B, probe %zu B\n", sizeof( passage::Water ),
				 sizeof( PassageObserver ), sizeof( Probe ) );
	return 0;
}
