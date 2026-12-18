#include "Game/Combat/CombatPose.hpp"
#include "tests/ReturnReceipt.inl"
#include <cassert>
#include <cstdio>

using namespace orra;
using namespace orra::combat;
namespace {
constexpr Admission fresh{ true, true, true, 0, 1, 1, 1, 1 };
Perception visible() {
	Perception cue;
	cue.target = cue.challenger = 201;
	cue.interest = .96f;
	cue.breadth = .74f;
	cue.warning = .8f;
	cue.overhead = .44f;
	return cue;
}
void offer( Command move, int lostAt, bool hold ) {
	Sequence s;
	const auto span = plan( move );
	const bool left = move == Command::HighReturn;
	const uint8_t side = left ? 1 : 2;
	float peak = 0, last = 0;
	for ( int i = 1; i <= span.end + 60; ++i ) {
		auto gate = fresh;
		gate.held = i <= span.end + 18 && hold ? side : 0;
		auto cue = i < 5 ? Perception{} : visible();
		if ( i == span.open + 1 )
			confirmReturn( cue, 201, 17 );
		if ( i == lostAt ) {
			cue.contact = .86f;
			cue.serial = 18;
		}
		const float charge = s.step( cue, i == 1 ? move : Command::None, gate );
		assert( charge == ( i == 1 ? actionCost( move ) : 0 ) );
		const auto v = pose( s );
		assert( !s.eligible() && !s.id && !s.answer && !s.loaded );
		assert( v.amount >= 0 && v.amount <= 1 && std::abs( v.amount - last ) < .083f );
		if ( v.amount > 0 )
			assert( std::abs( simd_length( v.focus ) - 1 ) < .00001f );
		if ( i == lostAt )
			assert( s.phase == Sequence::Phase::Interrupted && !s.guard );
		if ( !lostAt && hold )
			assert( s.guard == gate.held );
		if ( !lostAt && i == span.close ) {
			const auto full = withGuard( {}, left ? 1 : 0, left ? 0 : 1 );
			for ( auto e : { simd_length( v.left - full.left ), simd_length( v.right - full.right ),
							 simd_length( v.ribs - full.ribs ), simd_length( v.centre - full.centre ) } )
				assert( e < .00001f );
		}
		last = v.amount;
		peak = std::max( peak, last );
	}
	assert( peak > 0 && ( !lostAt ? peak > .99f : true ) );
	assert( !last && !s.active() && !s.voluntary && !s.guard );
}
void real( Command move ) {
	auto cue = visible();
	Sequence s;
	s.step( cue, move, fresh );
	assert( !s.voluntary );
	for ( int i = 2; i <= plan( move ).open; ++i )
		s.step( cue, Command::None, fresh );
	assert( s.eligible() == 201 && s.gather > 0 );
	confirmReturn( cue, 201, 8 );
	s.step( cue, Command::None, fresh );
	assert( s.phase == Sequence::Phase::Return && s.received( cue ) );
}
} // namespace
int main() {
	for ( auto m : { Command::HighReturn, Command::SideReturn } ) {
		for ( int i : { 0, 6, plan( m ).open, plan( m ).close + 3 } )
			for ( bool held : { false, true } )
				offer( m, i, held );
		real( m );
	}
	std::puts( "Voluntary offers, held transitions, changed sight, interruption and real replies passed." );
}
