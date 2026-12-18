#include "Game/Combat/Combat.hpp"
#include "tests/ReturnReceipt.inl"
#include <cassert>
#include <cstdio>

using namespace orra::combat;
using enum Command;
namespace {
constexpr Admission fresh{ true, true, true, 0, 1, 1, 1, 1 };

// Deliver at most one acknowledgement for the preceding sample. Never
// manufacture contact from the command or from incoming contact energy.
Sequence runCut( int ackAge, int requestAge, Command next, bool wrongId = false ) {
	Sequence s;
	const auto span = plan( Cut );
	assert( s.step( {}, Cut, fresh ) == actionCost( Cut ) );
	for ( int age = 1; age < span.end; ++age ) {
		orra::Perception cue;
		if ( age == ackAge )
			cue.landedStroke = s.stroke + unsigned( wrongId );
		assert( s.step( cue, age == requestAge ? next : None, fresh ) == 0 );
	}
	assert( !s.active() );
	return s;
}

void receipts() {
	constexpr auto span = plan( Cut );
	const int first = span.end - 14;
	for ( int age : { span.open - 1, span.open, span.close, span.close + 1 } ) {
		auto s = runCut( age, first, Sweep );
		const auto cost = s.step( {}, None, fresh );
		if ( age >= span.open && age <= span.close )
			assert( cost == actionCost( Sweep ) && s.move == Sweep && s.stroke == 2 );
		else
			assert( !cost && !s.active() );
	}
	for ( auto s : { runCut( span.open, first, Sweep, true ), runCut( 0, first, Sweep ),
					 runCut( span.open, first - 1, Sweep ), runCut( span.open, first, Return ) } )
		assert( !s.step( {}, None, fresh ) && !s.active() );
	auto miss = runCut( 0, span.end - 1, BackCut );
	assert( miss.step( {}, None, fresh ) == actionCost( BackCut ) );
	auto exhausted = runCut( span.open, first, Sweep );
	auto tired = fresh;
	tired.legs = .33f;
	assert( !exhausted.step( {}, None, tired ) && !exhausted.sample().active() );
	for ( int i = 0; i < plan( Sweep ).end; ++i )
		assert( !exhausted.step( {}, None, fresh ) && !exhausted.sample().active() );
}

void interruption() {
	Sequence s;
	assert( s.step( {}, Cut, fresh ) > 0 );
	for ( int age = 1; age < plan( Cut ).end - 5; ++age ) {
		assert( s.age == age );
		orra::Perception cue;
		if ( s.age == plan( Cut ).open )
			cue.landedStroke = s.stroke;
		assert( !s.step( cue, None, fresh ) );
	}
	assert( !s.step( {}, Sweep, fresh ) );
	assert( !s.step( {}, BackCut, fresh ) && s.queued == Sweep );
	for ( bool lostSupport : { false, true } ) {
		auto cancelled = s;
		auto gate = fresh;
		gate.supported = !lostSupport;
		orra::Perception cue;
		cue.contact = lostSupport ? 0.f : .5f;
		assert( !cancelled.step( cue, None, gate ) && cancelled.queued == None );
		for ( int i = 0; i < 120; ++i )
			assert( !cancelled.step( {}, None, fresh ) );
		assert( !cancelled.active() );
	}
}

void held() {
	Sequence s;
	orra::PlayerIntent input;
	input.pressed = input.held = orra::PlayerIntent::bit( orra::ActionKey::Cut );
	for ( int i = 0; i < 3 * plan( Cut ).end; ++i ) {
		const auto cost = s.step( {}, read( input, false ), fresh );
		assert( cost == ( i ? 0.f : actionCost( Cut ) ) );
		input = input.withoutEdges();
	}
	assert( s.stroke == 1 && !s.active() && s.queued == None );
}
// Quantify the recovery gap independently of a particular animation.
void consecutive() {
	orra::Perception cue;
	cue.target = cue.challenger = 10;
	Sequence s;
	for ( int t = 0; t < plan( Return ).open; ++t )
		s.step( cue, t ? None : Return, fresh );
	assert( s.eligible() == 10 );
	confirmReturn( cue, cue.target, 1 );
	s.step( cue, None, fresh );
	assert( !s.eligible() && s.phase == Sequence::Phase::Return );
	cue.reply = {};
	cue.target = cue.challenger = 11;
	unsigned earliest = 0;
	for ( unsigned delay = 1; delay <= 120; ++delay ) {
		auto copy = s;
		for ( unsigned t = 1; t < delay; ++t )
			copy.step( cue, None, fresh );
		if ( copy.step( cue, Return, fresh ) > 0.f ) {
			assert( copy.id == 11 && !copy.eligible() );
			if ( !earliest )
				earliest = delay;
		} else
			assert( !copy.eligible() );
	}
	assert( earliest == 16 );
	std::printf( "Earliest new defense edge %u ticks after acknowledgment, %.1f ms\n", earliest,
				 1000. * earliest / orra::SimulationHz );
}
// The outgoing endpoint retains only pose data. Exercise both ends of
// both windows, a changed caller, a repeated serial, refusal and expiry.
void repeated() {
	constexpr uint64_t proof = ( uint64_t( 1 ) << 33 ) + 19;
	constexpr Command choices[] = { Return, HighReturn, SideReturn };
	for ( Command old : choices )
		for ( int mature : { plan( old ).open, plan( old ).close } ) {
			orra::Perception first;
			first.target = first.challenger = 10;
			first.overhead = .5f;
			first.breadth = .53f;
			first.arrival = -.91f;
			Sequence initial;
			initial.stroke = 81;
			assert( initial.step( first, old, fresh ) == actionCost( old ) );
			while ( initial.age < mature )
				assert( !initial.step( first, None, fresh ) );
			confirmReturn( first, 10, proof );
			assert( initial.acknowledged( first ) && !initial.step( first, SideReturn, fresh ) );
			assert( !initial.eligible() && initial.phase == Sequence::Phase::Return );
			for ( Command next : choices )
				for ( uint32_t owner : { 10u, 11u } ) {
					orra::Perception cue;
					cue.target = cue.challenger = owner;
					cue.arrival = .84f;
					cue.breadth = .91f;
					auto ready = initial;
					// An extra tap, including an early tap on a different
					// side, is forgotten. No buffer or added motion authority.
					for ( int i = 1; i < 16; ++i ) {
						assert( !ready.step( cue, next, fresh ) );
						assert( ready.move == old && !ready.eligible() && !ready.linked() &&
								ready.queued == None && ready.resultAge == i + 1 );
					}
					for ( int fault = 0; fault < 11; ++fault ) {
						auto refused = ready;
						auto absent = cue;
						auto gate = fresh;
						switch ( fault ) {
							case 0:
								absent.challenger = 0;
								break;
							case 1:
								absent.target = 13;
								break;
							case 2:
								absent.contact = .32f;
								break;
							case 3:
								absent.press = .6f;
								break;
							case 4:
								gate.equipped = false;
								break;
							case 5:
								gate.free = false;
								break;
							case 6:
								gate.supported = false;
								break;
							case 7:
								gate.reserve = .01f;
								break;
							case 8:
								gate.form = .27f;
								break;
							case 9:
								gate.arms = .1f;
								break;
							case 10:
								gate.speedCmS = 172.f;
								break;
						}
						assert( !refused.step( absent, next, gate ) );
						assert( !refused.eligible() && !refused.linked() && !refused.guard &&
								refused.phase == Sequence::Phase::Return && refused.resultAge == 17 );
					}
					auto held = fresh;
					held.held = 3;
					auto lock = ready;
					for ( int i = 16; i < 85; ++i )
						assert( !lock.step( cue, None, held ) && !lock.eligible() && !lock.linked() );
					assert( !lock.active() );
					const auto span = plan( next );
					for ( int delay : { 16, 17, 84, 85 } ) {
						auto second = ready;
						for ( int t = 16; t < delay; ++t )
							assert( !second.step( cue, None, fresh ) );
						assert( second.step( cue, next, fresh ) == actionCost( next ) );
						assert( second.id == owner && !second.eligible() && second.move == next &&
								second.age == 1 && second.linked() == ( delay < 85 ) );
						if ( second.linked() ) {
							const auto out = second.outgoing();
							assert( out.high == 1.f && out.side == first.arrival &&
									out.breadth == first.breadth && second.breadth == cue.breadth &&
									out.id == 0 && !out.eligible() && !out.guard );
						}
						auto stale = cue;
						confirmReturn( stale, owner, proof );
						for ( int age = 1; age <= span.close + 1; ++age ) {
							const bool active = age >= span.open && age <= span.close;
							assert( second.eligible() == ( active ? owner : 0 ) );
							assert( second.stroke == 81 && second.observed == proof );
							if ( age == span.open || age == span.close ) {
								// A fresh serial for a different owner is spent but
								// cannot pay this offer, even if subsequently relabelled.
								auto done = second;
								auto wrong = cue;
								confirmReturn( wrong, owner == 10 ? 11 : 10, proof + 16 );
								assert( !done.acknowledged( wrong ) && !done.step( wrong, None, fresh ) );
								assert( done.phase == Sequence::Phase::Offer && done.observed == proof + 16 );
								auto recycled = cue;
								confirmReturn( recycled, owner, proof + 16 );
								assert( !done.acknowledged( recycled ) );
								auto response = cue;
								confirmReturn( response, owner, proof + 32 );
								if ( age == span.open ) {
									assert( done.acknowledged( response ) );
									assert( !done.step( response, None, fresh ) &&
											done.phase == Sequence::Phase::Return );
								}
								done = second;
								for ( bool crush : { true, false } ) {
									auto fault = done;
									auto hit = response;
									if ( crush )
										hit.press = .25f;
									else
										hit.contact = .25f;
									assert( !fault.acknowledged( hit ) && !fault.step( hit, next, fresh ) );
									assert( fault.phase == Sequence::Phase::Interrupted && !fault.eligible() );
								}
								assert( done.acknowledged( response ) && !done.step( response, next, fresh ) );
								assert( done.phase == Sequence::Phase::Return && !done.eligible() &&
										done.resultAge == 1 );
							}
							assert( !second.step( stale, None, fresh ) &&
									second.phase == Sequence::Phase::Offer );
						}
					}
				}
		}
}
// An unanswered side offer can change on its closing sample. If its
// previous pose still contributes on that tick, the third edge silently
// loses the older shoulder even though the clocks themselves are valid.
void thirdEdge() {
	orra::Perception cue;
	cue.target = cue.challenger = 48;
	cue.overhead = .5f;
	cue.arrival = 1.f;
	cue.breadth = .8f;
	Sequence s;
	assert( s.step( cue, Return, fresh ) == actionCost( Return ) );
	while ( s.age < plan( Return ).open )
		assert( !s.step( cue, None, fresh ) );
	confirmReturn( cue, 48, 3 );
	assert( !s.step( cue, None, fresh ) );
	while ( s.resultAge < 16 )
		assert( !s.step( cue, None, fresh ) );
	for ( Command next : { SideReturn, HighReturn, SideReturn } ) {
		const auto old = s.move;
		assert( !s.linked() );
		cue.arrival = -cue.arrival;
		cue.overhead = 0.f;
		assert( s.step( cue, next, fresh ) == actionCost( next ) );
		assert( s.linked() && s.tail.move == old && !s.eligible() );
		while ( s.age < plan( next ).close )
			assert( !s.step( cue, None, fresh ) );
		assert( !s.linked() && s.eligible() == 48 );
	}
}
} // namespace

int main() {
	receipts();
	interruption();
	held();
	consecutive();
	repeated();
	thirdEdge();
}
