#include "Game/Combat/Authority.hpp"
#include "Game/Combat/Combat.hpp"
#include "Game/Enemies/ApplauseHunt.hpp"
#include "tests/ReturnReceipt.inl"
#include <source_location>
#include <stdexcept>
#include <string>

using namespace orra;
using namespace orra::combat;
using enum Command;
namespace {
void check( bool value, std::source_location line = std::source_location::current() ) {
	if ( !value )
		throw std::logic_error( "Combat authority line " + std::to_string( line.line() ) );
}
constexpr Admission fresh{ true, true, true, 0, 1, 1, 1, 1 };
constexpr auto left = 1u << anatomy::CuffL;
constexpr auto right = 1u << anatomy::CuffR;
constexpr auto carried = 1u << anatomy::Carried;

void alternatives( const Perception& cue ) {
	for ( unsigned mask : { 0u, left, right, carried, left | right, left | carried, right | carried,
							left | right | carried } ) {
		auto gate = fresh;
		applause::Receipt body;
		body.unavailable = mask | ( 1u << anatomy::FootL );
		gate.authority = { body.unavailable };
		for ( unsigned site = 0; site <= anatomy::Count; ++site )
			check( gate.authority.usable( site ) == body.usable( site ) );
		check( !gate.authority.usable( 255 ) && !gate.permits( Command( 255 ) ) && !gate.permits( None ) );
		const bool l = !( mask & left ), r = !( mask & right ) || !( mask & carried );
		for ( Command move : { Cut, BackCut, Sweep, Lunge, Point, Return, HighReturn, SideReturn } ) {
			Sequence s;
			const bool possible = directed( move )	   ? !( mask & carried )
								  : move == Return	   ? l || r
								  : move == HighReturn ? l
													   : r;
			check( s.step( cue, move, gate ) == ( possible ? actionCost( move ) : 0.f ) );
			check( s.active() == possible && s.stroke == unsigned( possible && directed( move ) ) );
			check( !s.step( cue, None, gate ) );
		}
		gate.held = 3;
		Sequence s;
		check( !s.step( cue, None, gate ) && s.guard == unsigned( l ) + 2u * unsigned( r ) );
		gate.equipped = false;
		check( !s.step( cue, HighReturn, gate ) && !s.guard && !s.active() );
	}
}
void changing( Perception cue ) {
	auto broken = fresh;
	broken.authority = { carried };
	auto air = fresh;
	air.supported = false;
	Sequence q;
	check( !q.step( cue, Cut, air ) && q.queued == Cut );
	auto retained = q;
	air.authority = { left };
	check( !retained.step( cue, HighReturn, air ) && retained.queued == Cut );
	air.supported = true;
	check( retained.step( cue, None, air ) == actionCost( Cut ) && retained.stroke == 1 );
	check( !retained.step( cue, None, air ) && retained.queued == None );
	air.supported = false;
	air.authority = { carried };
	check( !q.step( cue, Cut, air ) && q.queued == None && !q.expires );
	check( !q.step( cue, None, fresh ) && !q.active() );
	check( q.step( cue, Cut, fresh ) == actionCost( Cut ) );
	check( !q.step( cue, None, broken ) && q.phase == Sequence::Phase::Interrupted );
	check( !q.step( cue, None, fresh ) && !q.sample().active() && q.stroke == 1 );

	Sequence offer;
	check( offer.step( cue, HighReturn, fresh ) == actionCost( HighReturn ) );
	for ( int age = 1; age < plan( HighReturn ).open; ++age )
		check( !offer.step( cue, None, fresh ) );
	check( offer.eligible() == cue.target );
	auto paid = offer;
	broken.authority = { left };
	broken.held = 3;
	for ( int i = 0; i < plan( HighReturn ).end; ++i ) {
		check( !offer.step( cue, None, broken ) && !offer.eligible() && !( offer.guard & 1 ) );
	}
	check( !offer.active() && offer.guard == 2 );
	confirmReturn( cue, cue.target, 91 );
	check( !paid.step( cue, SideReturn, broken ) && paid.received( cue ) && !paid.eligible() );
}
} // namespace
int main() {
	Perception cue{};
	cue.target = cue.challenger = 17;
	alternatives( cue );
	changing( cue );
}
