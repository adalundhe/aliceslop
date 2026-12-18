#include "Game/Characters/Locomotion/Perception.hpp"
#include "Game/Combat/Combat.hpp"
#include "Game/Combat/CombatPose.hpp"
#include "tests/ReturnReceipt.inl"
#include "Game/Characters/Locomotion/Recovery.hpp"
#include "Engine/Core/SimulationTime.hpp"
#include "Game/City/SurfaceMarks.hpp"
#include <cmath>
#include <cstdio>
#include <stdexcept>

using namespace orra;
using namespace orra::combat;
namespace {
void check( bool ok, const char* message ) {
	if ( !ok )
		throw std::logic_error( message );
}
impact::Hit contact( uint64_t serial, anatomy::Site site = anatomy::CuffL ) {
	impact::Hit h{};
	h.serial = serial;
	h.source = 75;
	h.recipient = impact::nell;
	h.shape = { impact::Object::Stone, impact::Action::Strike, 13.f, { 19, 16 } };
	h.contact = { { 0, -30, 94 }, { 1, 0, 0 }, { 5, 0, 0 }, {}, .5f };
	h.site = { { 0, -30, 94 }, { -1, 0, 0 }, uint8_t( site ) };
	return h;
}
void sustainedBoundary( const auto& received ) {
	using Phase = Sequence::Phase;
	using enum Command;
	Perception approach, next;
	approach.target = approach.challenger = 75;
	next.target = next.challenger = 76;
	for ( auto move : { HighReturn, SideReturn } ) {
		const auto plate = move == HighReturn ? anatomy::CuffL : anatomy::CuffR;
		const uint8_t side = move == HighReturn ? 1 : 2;
		const Admission gate{ true, true, true, 0, 1, 1, 1, 1, side };
		const int end = plan( move ).end;
		for ( int at : { end - 1, end, end + 1 } ) {
			Sequence prior;
			check( prior.step( approach, move, gate ) == actionCost( move ), "Missing initial offer" );
			for ( int t = 1; t < at; ++t )
				prior.step( approach, None, gate );
			check( prior.guard == side && !prior.eligible() && prior.active() == ( at < end ),
				   "Hold boundary setup" );
			auto clean = prior;
			check( !clean.step( received( false, false, false, plate ), None, gate ) && clean.guard == side &&
					   clean.blockSource == 75 && !clean.active(),
				   "Clean block interrupted a hold" );
			auto release = gate;
			release.held = 0;
			check( !clean.step( next, None, release ) && !clean.guard && !clean.blockSource,
				   "Release retained a caller" );
			if ( at >= end ) {
				// The same visible pressure without a new committed contact
				// can drop a hold but cannot buy a forced recovery.
				auto pressure = next;
				pressure.press = .6f;
				auto stale = prior;
				check( !stale.step( pressure, None, gate ) && !stale.guard && !stale.active(),
					   "Unconfirmed pressure invented an interruption" );
			}
			for ( bool reverse : { false, true } ) {
				auto failed = prior;
				const auto mixed = received( false, true, reverse, plate );
				check( !failed.step( mixed, None, gate ) && !failed.blockSource && failed.move == prior.move,
					   "Mixed contact invented an action or retained a source" );
				for ( int r = 1; r < 46; ++r ) {
					check( failed.phase == Phase::Interrupted && failed.resultAge == r && !failed.eligible() &&
							   !failed.guard && !failed.sample().active(),
						   "Mixed contact skipped recovery" );
					if ( at >= end ) {
						const auto pose = targetPose( failed );
						check( !pose.amount && !pose.grip && !pose.round && !sustained( failed ),
							   "Guard failure supplied an unowned trajectory" );
						const auto tail = withGuard( pose, side == 1 ? .5f : 0.f, side == 2 ? .5f : 0.f );
						check( tail.amount > 0 && !failed.sample().guard, "Arm release reopened guard" );
					}
					check( !failed.step( next, r == 16 || r == 45 ? move : None, gate ),
						   "Recovery charged an offer" );
				}
				check( !failed.active() && !failed.guard && failed.queued == None, "Recovery retained input" );
				auto ready = failed;
				check( ready.step( next, move, gate ) == actionCost( move ), "First legal edge refused" );
				auto tired = gate;
				tired.arms = move == HighReturn ? .44f : .39f;
				check( !failed.step( next, None, tired ) && !failed.guard && !failed.active(),
					   "Elapsed recovery overruled readiness" );
				tired.arms = std::nextafter( tired.arms, 1.f );
				check( !failed.step( next, None, tired ) && failed.guard == side && !failed.eligible(),
					   "Sustained input bought a timed reply" );
				failed.step( next, None, release );
				check( failed.step( next, move, gate ) == actionCost( move ), "Fresh offer refused" );
				for ( int t = 1; t < plan( move ).open; ++t )
					failed.step( next, None, gate );
				auto receipt = next;
				confirmReturn( receipt, 76, 100 );
				check( failed.eligible() == 76 && !failed.step( receipt, None, gate ) &&
						   failed.phase == Phase::Return && failed.received( receipt ),
					   "Fresh caller lost its receipt" );
			}
		}
	}
	Sequence malformed;
	malformed.phase = Phase::Interrupted;
	malformed.move = Cut;
	try {
		targetPose( malformed );
	} catch ( const std::logic_error& ) {
		return;
	}
	throw std::logic_error( "Missing directed trajectory became a neutral hold" );
}
void blockRecovery() {
	using namespace orra::combat;
	// A hold never consumes audio as proof of a block. Preserve it
	// across pressure only for an actual, settled contact.
	const auto received = []( bool worn, bool exposed, bool reverse, anatomy::Site plate = anatomy::CuffL ) {
		impact::Record record{};
		if ( worn )
			record.parts[plate].integrityLoss = .63f;
		impact::Injuries state( record );
		impact::Events events;
		Perception cue;
		cue.target = cue.challenger = 75;
		auto add = [&]( anatomy::Site site ) {
			auto h = contact( events.size() + 1, site );
			h.guarded = site == plate;
			const auto* e = events.apply( state, h, anatomy::tissue( site ) );
			check( e, "Missing guard control" );
			cue.damage.add( h );
			cue.blocks.include( *e );
			cue.react( e->hit, e->response );
		};
		if ( exposed && reverse )
			add( anatomy::Thorax );
		add( plate );
		if ( exposed && !reverse )
			add( anatomy::Thorax );
		check( cue.valid() && cue.contact > 0, "Invalid guard response" );
		return cue;
	};
	sustainedBoundary( received );
	Perception approach;
	approach.target = approach.challenger = 75;
	constexpr Admission planted{ true, true, true, 0, 1, 1, 1, 1, 1 };
	Sequence start;
	start.step( approach, Command::HighReturn, planted );
	check( start.guard == 1 && !start.eligible(), "Missing initial hold" );
	const auto blocked = received( false, false, false );
	auto held = start;
	check( !held.step( blocked, Command::None, planted ) && held.guard == 1 && !held.eligible(),
		   "Successful block released the hold" );
	auto pressure = approach;
	pressure.press = .6f;
	for ( int i = 0; i < 89; i++ ) {
		check( !held.step( pressure, Command::None, planted ) && held.guard == 1 && !held.eligible(),
			   "Held pressure rearmed the timed offer or dropped guard" );
	}
	auto changed = pressure;
	changed.target = changed.challenger = 76;
	auto switched = held;
	switched.step( changed, Command::None, planted );
	check( !switched.guard, "Pressure from a new caller inherited a block" );
	for ( int i = 0; i < 6; i++ ) {
		auto interrupted = held;
		auto gate = planted;
		if ( i == 0 )
			gate.held = 0;
		if ( i == 1 )
			gate.held = 2;
		if ( i == 2 )
			gate.equipped = false;
		if ( i == 3 )
			gate.supported = false;
		if ( i == 4 )
			gate.speedCmS = 172.f;
		if ( i == 5 )
			gate.arms = 0;
		interrupted.step( pressure, Command::None, gate );
		check( !interrupted.guard && !interrupted.blockSource, "Lost support retained guard" );
		interrupted.step( pressure, Command::None, planted );
		check( !interrupted.guard, "Latched pressure reopened a hold" );
	}
	for ( const auto& event :
		  { received( true, false, false ), received( false, true, false ), received( false, true, true ),
			received( false, false, false, anatomy::CuffR ) } ) {
		auto failed = start;
		failed.step( event, Command::None, planted );
		check( !failed.guard && !failed.eligible() && failed.phase == Sequence::Phase::Interrupted,
			   "Uncovered, broken or wrong-side outcome retained guard" );
	}
	for ( int age = 1; age <= plan( Command::HighReturn ).end + 2; age++ ) {
		auto trial = start;
		for ( int j = 1; j < age; j++ )
			trial.step( approach, Command::None, planted );
		trial.step( blocked, Command::None, planted );
		check( trial.guard == 1 && !trial.eligible(), "Block lost protection at phase boundary" );
		for ( int j = 0; j <= plan( Command::HighReturn ).close; j++ ) {
			trial.step( approach, Command::None, planted );
			check( !trial.eligible() && trial.guard == 1, "Old hold bought a timed return" );
		}
	}
	std::puts( "Held guard, lost supports, pressure, mixed receipts and unextended timing passed" );
}
void guarded() {
	impact::Injuries bare, passive, guard;
	auto h = contact( 1 );
	h.shape.effect = Effect::Poison;
	auto profile = anatomy::tissue( h.site.part );
	auto open = profile;
	open.armor = 0;
	auto a = bare.receive( h, open );
	auto b = passive.receive( h, profile );
	h.guarded = true;
	h.stroke = 7;
	check( h.valid(), "Guard erased a directed stroke" );
	auto invalid = h;
	invalid.shape.action = impact::Action::Deflect;
	check( !invalid.valid(), "Turn and block on same hit" );
	auto c = guard.receive( h, profile );
	check( a.outcome.lost > b.outcome.lost && b.outcome.lost > c.outcome.lost &&
			   c.outcome.guard == Guard::Blocked && b.outcome.guard == Guard::Covered,
		   "Protection ordering" );
	check( a.transfer.normalNs == c.transfer.normalNs && a.fracture == c.fracture &&
			   c.outcome.applied == Effect::None && a.outcome.applied == Effect::Poison,
		   "Protection rewrote physics" );
	check( guard.snapshot().vitals.reclaim == c.outcome.lost &&
			   guard.part( anatomy::CuffR ) == impact::Condition{} &&
			   guard.part( anatomy::ForearmR ) == impact::Condition{} &&
			   guard.part( anatomy::ForearmL ).opening == 0.f &&
			   guard.part( anatomy::ForearmL ).integrityLoss == 0.f &&
			   guard.part( anatomy::ForearmL ).stain > 0.f && guard.part( anatomy::ForearmL ).strain > 0.f,
		   "Expected one local bearing load behind the held fitting" );
	const auto before = guard.digest();
	check( !guard.receive( h, profile ).effective() && before == guard.digest(), "Duplicate protection loss" );
	impact::Record damaged;
	damaged.parts[h.site.part].integrityLoss = .63f;
	impact::Injuries worn( damaged );
	auto broken = worn.receive( h, profile );
	check( worn.disabled() && broken.outcome.guard == Guard::Broken && broken.outcome.lost == a.outcome.lost &&
			   broken.outcome.applied == Effect::Poison,
		   "Breaking contact still protected" );
	auto marks = impact::bindMarks( guard );
	check( marks.bounds.x == 1 && marks.rows[0].site.w == float( anatomy::CuffL ), "Lost receiving surface" );
	std::printf( "Same contact, loss open %u covered %u held %u broken %u, normal %.3f Ns\n", a.outcome.lost,
				 b.outcome.lost, c.outcome.lost, broken.outcome.lost, c.transfer.normalNs );
}
void clocks() {
	Vitality x;
	x.lose( 1000, Effect::None, false );
	auto y = x, z = x;
	y.advance( Vitality::window / 2 );
	z.advance( Vitality::window );
	check( x.reply( 200, false ) == 500 && y.reply( 200, false ) == 250 && !z.reply( 200, false ) &&
			   !x.reply( 200, false ),
		   "Reclaim window" );
	Vitality v;
	v.lose( 1600, Effect::Vampirism, false );
	v.advance( 1 );
	check( v.reply( 600, false ) == 996 && v.life == 9395, "Vampirism on real loss" );
	v.lose( 100, Effect::Curse, true );
	check( !v.reply( 900, true ), "Curse permitted regain" );
	v.lose( 0, Effect::Chill, false );
	v.lose( 0, Effect::Poison, false );
	auto single = v;
	v.advance( 90 * SimulationHz );
	for ( int t = 0; t < 90 * SimulationHz; ++t ) {
		single.advance( 1 );
		check( single.valid(), "Invalid status state" );
	}
	check( single == v && v == Vitality{}, "Recovery drift" );
	v.lose( 800, Effect::Chill, false );
	v.advance( Vitality::delay + 1 );
	check( v.life == 9201, "Chill did not slow quiet recovery" );
	v.lose( 10000, Effect::Poison, false );
	v.advance( SimulationHz );
	v.lose( 0, Effect::Poison, false );
	v.advance( 6 * SimulationHz );
	check( v.depleted() && !v.affected( Effect::Poison ) && !v.reply( 1, true ), "Drain or expiry boundary" );
	v.advance( 1 );
	check( !v.depleted(), "No recovery from depletion" );
	Recovery bad;
	bad.damage.vitals.remaining[3] = UINT32_MAX;
	check( !bad.valid(), "Accepted invalid timer" );
	bad = {};
	bad.damage.vitals.lose( 1000, Effect::None, false );
	--bad.damage.vitals.quietTicks;
	check( !bad.valid(), "Accepted inconsistent recovery credit" );
	Vitality empty;
	empty.lose( Vitality::full, Effect::None, false );
	empty.advance( Vitality::delay );
	empty.lose( 10, Effect::None, false );
	empty.advance( 1 );
	check( empty.depleted(), "Recovered during repeated contact" );
}
// A deliberately literal single-tick model. A long jump all the way
// to full recovery would hide a one-tick error at a shared boundary.
void referenceStep( Vitality& v ) {
	const auto drain = 2u * bool( v.remaining[0] ) + unsigned( bool( v.remaining[1] ) );
	if ( drain )
		v.life = v.life > drain ? v.life - drain : 0;
	else if ( !v.quietTicks )
		v.life = std::min( Vitality::full, v.life + ( v.remaining[3] ? 1u : 3u ) );
	for ( auto& n : v.remaining )
		if ( n )
			--n;
	if ( v.quietTicks )
		--v.quietTicks;
	if ( v.reclaimTicks )
		--v.reclaimTicks;
	if ( !v.life || !v.reclaimTicks )
		v.reclaimTicks = v.reclaim = 0;
}
void boundaries() {
	uint32_t comparisons = 0;
	for ( unsigned mask = 0; mask < 16; ++mask )
		for ( unsigned loss : { 1u, 1400u, 9876u, 10000u } )
			for ( bool block : { false, true } ) {
				Vitality v;
				v.lose( loss, Effect::None, block );
				for ( unsigned i = 0; i < 4; ++i )
					if ( mask & ( 1u << i ) )
						v.lose( 0, Effect( i + 1 ), false );
				auto oracle = v;
				for ( unsigned t = 0; t <= 1441; ++t ) {
					auto copy = v;
					copy.advance( t );
					check( copy == oracle && copy.valid(), "Divergent status prefix" );
					++comparisons;
					referenceStep( oracle );
				}
			}
	Vitality refreshed;
	refreshed.lose( 0, Effect::Poison, false );
	refreshed.advance( 119 );
	refreshed.lose( 0, Effect::Poison, false );
	check( refreshed.life == 9762 && refreshed.remaining[0] == 720, "Poison refresh extended or stacked" );
	refreshed.advance( 1 );
	check( refreshed.life == 9760, "Poison refreshed with a second drain" );
	std::printf( "%u status prefixes against independent tick model\n", comparisons );
}
void deadlines() {
	impact::Injuries empty;
	check( std::isinf( empty.nextVitalChange() ), "Healthy actor scheduled work" );
	impact::Record start;
	start.vitals.lose( 9900, Effect::Poison, false );
	impact::Injuries slept( start ), awake( start );
	check( std::abs( slept.nextVitalChange() - 50. / 120. ) < 1.e-10, "Wrong depletion deadline" );
	auto compare = [&] {
		const auto before = slept.digest();
		check( slept.snapshot() == awake.snapshot() && before == awake.digest() &&
				   slept.depleted() == awake.depleted(),
			   "Elapsed state depends on opportunities to wake" );
		check( slept.digest() == before, "Inspection advanced a deadline" );
	};
	for ( unsigned n : { 49u, 1u, 1u, 188u, 1u, 240u, 240u, 1u, 120u, 4000u } ) {
		slept.advance( float( n ) / 120 );
		for ( unsigned k = 0; k < n; ++k )
			awake.advance( 1.f / 120 );
		compare();
	}
	check( !slept.active() && std::isinf( slept.nextVitalChange() ), "Settled actor kept waking" );
	start = {};
	start.vitals.lose( 0, Effect::Curse, false );
	impact::Injuries status( start );
	status.advance( .5f );
	check( !status.physical() && status.nextVitalChange() == 7.5 && status.vitals().remaining[2] == 900,
		   "Status-only wake or projection" );
	status.advance( 1.f / 240 );
	auto copy = impact::Injuries( status.snapshot() );
	status.advance( 1.f / 240 );
	copy.advance( 1.f / 240 );
	check( copy.digest() == status.digest() && copy.vitals().remaining[2] == 899 && !copy.snapshot().residual,
		   "Subinterval phase lost" );
	status.advance( 6000.f );
	check( !status.active(), "Long inactivity retained work" );
}
void exchange() {
	impact::Injuries player, target;
	impact::Events events;
	auto h = contact( 1, anatomy::Thorax );
	h.shape.effect = Effect::Vampirism;
	auto r = player.receive( h, anatomy::tissue( h.site.part ) );
	check( r.outcome.lost && player.snapshot().vitals.affected( Effect::Vampirism ),
		   "No effect on confirmed hit" );
	h.shape.effect = Effect::None;
	std::swap( h.source, h.recipient );
	h.shape.action = impact::Action::Graze;
	auto publish = [&]() {
		auto event = events.apply( target, h, { impact::Medium::Porcelain, 10.f } );
		check( event && event->response.outcome.lost, "Missing opponent receipt" );
		Perception cue;
		cue.confirm( *event );
		return cue;
	};
	auto graze = publish();
	check( !graze.reply.serial() && !graze.landedStroke, "Passive contact paid" );
	h.serial++;
	h.stroke = 5;
	h.shape.action = impact::Action::Strike;
	auto hit = publish();
	check( hit.valid() && hit.landedStroke == 5 && hit.reply.serial() == h.serial, "Lost stroke identity" );
	check( !player.confirmedStroke( hit.reply ), "Offered stroke already credited" );
	check( player.confirm( hit.reply ) && !player.confirm( hit.reply ) &&
			   player.snapshot().vitals.life > Vitality::full - r.outcome.lost,
		   "Repeated credit" );
	check( player.confirmedStroke( hit.reply ), "Lost committed reply identity" );
	impact::Injuries late;
	auto recent = contact( 3, anatomy::Thorax );
	late.receive( recent, anatomy::tissue( recent.site.part ) );
	check( !late.confirm( hit.reply ) && !late.confirm( {} ), "Stale or empty confirmation" );
	check( !late.confirmedStroke( hit.reply ), "Later incoming contact counted as a reply" );
	Perception forged;
	forged.landedStroke = 2;
	check( !forged.valid(), "Unconfirmed link" );
	events.clear();
	h.serial++;
	const auto beforeReplay = player.digest();
	check( !player.confirm( publish().reply ) && beforeReplay == player.digest(),
		   "Repeated stroke changed receipt state" );
	h.serial++;
	h.stroke++;
	check( player.confirm( publish().reply ), "New stroke rejected" );
	h.serial++;
	h.stroke--;
	check( !player.confirm( publish().reply ), "Replayed earlier stroke" );
	h.serial++;
	h.stroke = 0;
	h.shape.action = impact::Action::Deflect;
	auto turned = publish();
	check( !turned.landedStroke && turned.reply.serial() && player.confirm( turned.reply ),
		   "Missing timed return" );
	check( !player.confirmedStroke( turned.reply ) && !player.confirmedStroke( hit.reply ),
		   "Deflection or superseded stroke counted as latest directed credit" );
	impact::Injuries restored( player.snapshot() );
	for ( int i = 0; i < 1400; ++i ) {
		player.advance( SimulationTick );
		restored.advance( SimulationTick );
		check( player.snapshot() == restored.snapshot(), "Recovery restart divergence" );
	}
}
void hazards() {
	auto h = contact( 1, anatomy::ThighR );
	h.shape = { impact::Object::Water, impact::Action::Sweep, 19, { 32, 30 }, Effect::Chill };
	const auto profile = anatomy::tissue( h.site.part );
	impact::Injuries state;
	impact::Events events;
	h.contact.velocityMps.x = -4;
	check( !events.apply( state, h, profile ) && !state.active(), "Receding hazard applied status" );
	h.serial++;
	h.contact.velocityMps.x = 4;
	auto e = events.apply( state, h, profile );
	check( e && e->response.outcome.lost && e->response.debris == impact::Debris::Spray && !e->response.cut &&
			   state.snapshot().vitals.affected( Effect::Chill ),
		   "Missing environmental event" );
	const auto prior = state.digest();
	auto invalid = h;
	invalid.serial++;
	invalid.shape.effect = Effect::Count;
	try {
		events.apply( state, invalid, profile );
	} catch ( const std::invalid_argument& ) {
		check( prior == state.digest(), "Invalid event mutated damage" );
		return;
	}
	throw std::logic_error( "Malformed affliction accepted" );
}
} // namespace
int main() {
	guarded();
	blockRecovery();
	clocks();
	boundaries();
	deadlines();
	exchange();
	hazards();
	std::puts( "CombatPolicyTest passed" );
}
