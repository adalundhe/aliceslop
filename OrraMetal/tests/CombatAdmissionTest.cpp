#include "Game/Combat/Admission.hpp"
#include "Game/Combat/Evasion.hpp"
#include "OrraExertion.h"
#include "Engine/Core/SimulationTime.hpp"
#include <array>
#include <cassert>
#include <cmath>
#include <limits>

#include "tests/Evasion.inl"

using namespace orra::combat;
using enum Command;

namespace {
void gates() {
	static_assert( actionCost( Return ) == .84f );
	static_assert( ready( Return, .052f, .29f, .40f, 0.f ) );
	assert( !ready( Return, std::nextafter( .052f, 0.f ), 1, 1, 1 ) );
	assert( !ready( Return, 1, .28f, 1, 1 ) );
	assert( !ready( Return, 1, 1, .39f, 1 ) );
	assert( ready( Cut, 1, 1, .41f, .33f ) );
	assert( !ready( Sweep, 1, 1, .41f, 1 ) );
	assert( !ready( Lunge, 1, 1, 1, .33f ) );
	assert( ready( Point, .035f, 1, 1, 1 ) && !ready( Cut, .035f, 1, 1, 1 ) );
	assert( !ready( Cut, 1, 1, 1, .31f ) );
	assert( !ready( Cut, 1, 1, 1, std::numeric_limits<float>::infinity() ) );
	for ( auto c : { None, Command( 255 ) } )
		assert( !actionCost( c ) && !ready( c, 1, 1, 1, 1 ) );
	for ( auto c : { Cut, BackCut, Sweep, Lunge, Point, Return, HighReturn, SideReturn } ) {
		assert( actionCost( c ) > 0 && actionCost( c ) <= 1 );
		assert( ready( c, 1, 1, 1, 1 ) && !ready( c, 0, 1, 1, 1 ) );
		assert( !ready( c, 1, 1, std::numeric_limits<float>::quiet_NaN(), 1 ) );
	}
}

void paths() {
	std::array<float, 10> values{};
	values.fill( 1.f );
	auto read = [&]( int index ) { return values.at( index ); };
	for ( int i : { 2, 3, 6, 7, 8, 9 } ) {
		values[i] = .38f;
		assert( bilateral( read, 4, 1, 3 ) == .38f );
		values[i] = std::numeric_limits<float>::quiet_NaN();
		assert( bilateral( read, 4, 1, 3 ) == 0 );
		values[i] = 1.f;
	}
	values[4] = 0.f;
	assert( bilateral( read, 4, 1, 3 ) == 1.f );
	assert( bilateral( read, -1, 1, 3 ) == 0.f );

	// Isolate a single path using the production local model. Refilling
	// burst alone cannot make up for an exhausted side.
	Orra::FExertion effort;
	Orra::FLocalFatigue local;
	auto admissible = [&]() {
		values[7] = local.Capacity();
		return ready( Return, effort.Burst, effort.Form, bilateral( read, 4, 1, 3 ), 0 );
	};
	assert( admissible() );
	local.Step( 90.f, 1, 1, 0, .46f, effort, Orra::EFatigueJoint::Shoulder );
	assert( !admissible() && effort.Burst == 1.f );
	local.Step( 120.f, 0, 0, 0, .46f, effort, Orra::EFatigueJoint::Shoulder );
	assert( admissible() );

	int count = 0;
	while ( admissible() && count < 16 ) {
		effort.Action( actionCost( Return ) );
		++count;
	}
	assert( count > 0 && count < 16 && !admissible() );
	for ( int i = 0; i < 5 * orra::SimulationHz; ++i )
		effort.Step( orra::SimulationTick, 0, true, false, 0, 0, 1 );
	assert( admissible() );
}

void links() {
	using enum LinkResult;
	assert( canLink( Cut, BackCut, Miss ) && canLink( Cut, BackCut, Hit ) );
	assert( !canLink( Cut, Sweep, Miss ) && canLink( Cut, Sweep, Hit ) );
	assert( !canLink( Lunge, Cut, Miss ) && canLink( Lunge, Cut, Hit ) );
	assert( !canLink( BackCut, Sweep, Hit ) );
	assert( !canLink( Cut, BackCut, LinkResult( 255 ) ) );
	for ( auto from :
		  { None, Cut, BackCut, Sweep, Lunge, Point, Return, HighReturn, SideReturn, Command( 255 ) } )
		for ( auto to :
			  { None, Cut, BackCut, Sweep, Lunge, Point, Return, HighReturn, SideReturn, Command( 255 ) } ) {
			assert( !canLink( from, to, Interrupted ) );
			if ( from == to || !directed( from ) || !directed( to ) )
				assert( !canLink( from, to, Hit ) && !canLink( from, to, Miss ) );
			assert( !canLink( from, to, Miss ) || canLink( from, to, Hit ) );
		}
}
} // namespace

int main() {
	evasion::test();
	gates();
	paths();
	links();
}
