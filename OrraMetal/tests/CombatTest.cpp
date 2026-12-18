#include "Game/Combat/CombatPose.hpp"
#include "tests/ReturnReceipt.inl"
#include <cassert>
#include <cmath>
#include <cstdio>
using namespace orra;
using namespace orra::combat;
namespace {
constexpr Admission fresh{ true, true, true, 0, 1, 1, 1, 1 };

PlayerIntent edge( ActionKey name ) {
	PlayerIntent intent;
	intent.pressed = uint16_t( 1u << unsigned( name ) );
	return intent;
}
Perception seen() {
	Perception cue;
	cue.target = cue.challenger = 17;
	cue.arrival = -.8f;
	cue.interest = .92f;
	return cue;
}
void commands() {
	const ActionKey input[]{ ActionKey::Cut,   ActionKey::BackCut,	 ActionKey::Sweep,	   ActionKey::Lunge,
							 ActionKey::Point, ActionKey::GuardLeft, ActionKey::GuardRight };
	const Command expected[]{ Command::Cut,	  Command::BackCut,	   Command::Sweep,	   Command::Lunge,
							  Command::Point, Command::HighReturn, Command::SideReturn };
	for ( size_t i = 0; i < std::size( input ); ++i ) {
		auto p = edge( input[i] );
		assert( read( p, false ) == expected[i] );
		p.held = p.pressed;
		p.pressed = 0;
		assert( read( p, false ) == Command::None );
	}
	assert( read( {}, true ) == Command::Return );
	assert( read( edge( ActionKey::Cut ), true ) == Command::Return );
	assert( read( edge( ActionKey::Stow ), false ) == Command::None );
}
void directedActions() {
	for ( unsigned i = 1; i <= unsigned( Command::Point ); ++i ) {
		const auto a = Command( i );
		auto timing = plan( a );
		Sequence s;
		int contacts = 0, charges = 0;
		float drive = 0, deep = 0, distance = 0;
		Pose last;
		for ( int t = 1; t <= timing.end + 3; ++t ) {
			float cost = s.step( {}, t == 1 ? a : Command::None, fresh );
			charges += cost > 0;
			assert( !s.parrying() && !s.eligible() );
			assert( s.sample().active() == ( t >= timing.open && t <= timing.close ) );
			if ( s.sample().active() )
				++contacts;
			const auto v = pose( s );
			assert( std::isfinite( simd_length_squared( v.right + v.left + v.ribs + v.centre ) ) );
			assert( v.amount >= 0 && v.amount <= 1.00001f );
			if ( v.amount > 0 )
				assert( std::abs( simd_length( v.focus ) - 1.f ) < .00001f );
			drive = std::max( drive, std::abs( v.ribs.y ) );
			deep = std::max( deep, v.centre.z );
			distance = std::max( distance, simd_distance( v.centre, last.centre ) );
			last = v;
		}
		std::printf( "action %u window=%d yaw=%.2f compression=%.2f cm centre step=%.2f cm\n", i, contacts,
					 drive, deep, distance );
		assert( contacts == timing.close - timing.open + 1 && charges == 1 );
		assert( !s.active() && !last.amount && !last.grip && !last.round );
		assert( drive > 8 && deep > 4 && distance < 2.3f );
	}
}
void defence() {
	const auto cue = seen();
	for ( Command c : { Command::Return, Command::HighReturn, Command::SideReturn } ) {
		auto duration = plan( c );
		int spent = 0;
		Sequence s;
		for ( int t = 1; t <= duration.end; ++t ) {
			spent += s.step( cue, c, fresh ) > 0;
			assert( !s.sample().active() );
			bool in = t >= duration.open && t <= duration.close;
			assert( s.eligible() == ( in ? cue.target : 0 ) );
		}
		assert( !s.active() && spent == 1 );
		for ( int i = 0; i < duration.open; ++i )
			s.step( cue, !i ? c : Command::None, fresh );
		auto stolen = s, interrupted = s;
		auto other = cue;
		other.challenger = other.target = 29;
		stolen.step( other, Command::None, fresh );
		assert( !stolen.eligible() && stolen.phase == Sequence::Phase::Interrupted );
		other = cue;
		other.serial = 0x11;
		other.contact = .5f;
		interrupted.step( other, Command::None, fresh );
		assert( !interrupted.eligible() && interrupted.phase == Sequence::Phase::Interrupted );
		auto ack = cue;
		ack.serial = 0x41;
		auto empty = s;
		empty.step( ack, Command::None, fresh );
		assert( empty.phase == Sequence::Phase::Offer );
		auto impostor = ack;
		confirmReturn( impostor, 29, 1 );
		auto wrong = s;
		wrong.step( impostor, Command::None, fresh );
		assert( wrong.phase == Sequence::Phase::Offer );
		ack.serial = 0;
		confirmReturn( ack, cue.target, 1 );
		s.step( ack, Command::None, fresh );
		assert( s.phase == Sequence::Phase::Return && !s.eligible() );
		for ( int i = 0; i < 85; ++i )
			s.step( cue, Command::None, fresh );
		assert( !s.active() );
	}
	Sequence unseen;
	assert( !unseen.step( {}, Command::Return, fresh ) && !unseen.active() );
}
void receiptEdges() {
	const auto cue = seen();
	for ( const auto command : { Command::Return, Command::HighReturn, Command::SideReturn } ) {
		const auto span = plan( command );
		for ( int age : { span.open - 1, span.open, span.close, span.close + 1 } ) {
			Sequence s;
			auto prepare = [&]() {
				for ( int j = 0; j < age; ++j )
					s.step( cue, j ? Command::None : command, fresh );
			};
			prepare();
			auto answer = cue;
			confirmReturn( answer, cue.target, 1 );
			s.step( answer, Command::None, fresh );
			const bool in = age >= span.open && age <= span.close;
			assert( ( s.phase == Sequence::Phase::Return ) == in );
			if ( !in ) {
				s.step( answer, Command::None, fresh );
				assert( s.phase != Sequence::Phase::Return );
				continue;
			}
			for ( int i = 0; i < 100; ++i )
				s.step( cue, Command::None, fresh );
			prepare();
			auto copy = s;
			copy.step( answer, Command::None, fresh );
			assert( copy.phase != Sequence::Phase::Return );
			// The low presentation bits wrap. The full sequence must not.
			confirmReturn( answer, cue.target, ( uint64_t( 1 ) << 32 ) + 1 );
			s.step( answer, Command::None, fresh );
			assert( s.phase == Sequence::Phase::Return );
		}
	}
}
void guards() {
	for ( int bits = 1; bits <= 3; ++bits ) {
		auto gate = fresh;
		PlayerIntent input;
		if ( bits & 1 )
			input.held |= PlayerIntent::bit( ActionKey::GuardLeft );
		if ( bits & 2 )
			input.held |= PlayerIntent::bit( ActionKey::GuardRight );
		gate.held = heldGuard( input );
		assert( gate.held == bits );
		const auto edge = ( bits & 1 ) ? Command::HighReturn : Command::SideReturn;
		const auto span = plan( edge );
		Sequence s;
		for ( int t = 1; t < 180; ++t ) {
			const auto cost = s.step( seen(), t == 1 ? edge : Command::None, gate );
			assert( ( cost > 0 ) == ( t == 1 ) );
			assert( s.sample().guard == bits );
			assert( sustained( s ) == ( t >= span.close ? bits : 0 ) );
			assert( bool( s.eligible() ) == ( t >= span.open && t <= span.close ) );
			assert( !s.sample().active() );
		}
		const auto smooth = withGuard( pose( s ), .7f, .3f );
		assert( std::isfinite( simd_length_squared( smooth.focus ) ) &&
				std::abs( smooth.amount - .79f ) < .00001f );
		auto tired = gate;
		tired.arms = 0;
		s.step( seen(), Command::None, tired );
		assert( !s.sample().guard );
		s.step( {}, Command::None, gate );
		assert( s.sample().guard == bits );
		gate.held = 0;
		s.step( {}, Command::None, gate );
		assert( !s.sample().guard && !s.active() );
	}
}
void staggeredDefence() {
	using enum Command;
	for ( Command old : { HighReturn, SideReturn } ) {
		const auto next = old == HighReturn ? SideReturn : HighReturn;
		const auto span = plan( old );
		auto cue = seen();
		Sequence initial;
		assert( !initial.awake( None, 0 ) && initial.awake( old, 0 ) && initial.awake( None, 2 ) );
		initial.stroke = 18;
		assert( initial.step( cue, old, fresh ) == actionCost( old ) );
		for ( int i = 2; i < span.close; ++i ) {
			assert( initial.awake( None, 0 ) );
			assert( !initial.step( cue, next, fresh ) && initial.move == old && !initial.linked() );
		}
		assert( initial.step( cue, None, fresh ) == 0 && initial.age == span.close );
		auto ack = cue;
		confirmReturn( ack, cue.target, 2 );
		auto answered = initial;
		assert( !answered.step( ack, next, fresh ) );
		assert( answered.phase == Sequence::Phase::Return && answered.move == old );
		for ( int j = 2; j <= 16; ++j )
			assert( !answered.step( ack, next, fresh ) && !answered.linked() );

		for ( int fault = 0; fault < 10; ++fault ) {
			Sequence s = initial;
			auto gate = fresh;
			auto q = cue;
			switch ( fault ) {
				case 0:
					q.challenger = q.target = 66;
					break;
				case 1:
					q.challenger = 0;
					break;
				case 2:
					gate.equipped = false;
					break;
				case 3:
					gate.supported = false;
					break;
				case 4:
					gate.free = false;
					break;
				case 5:
					gate.speedCmS = 172;
					break;
				case 6:
					gate.reserve = .001f;
					break;
				case 7:
					gate.arms = .15f;
					break;
				case 8:
					q.press = .2f;
					break;
				case 9:
					q.contact = .43f;
					break;
			}
			assert( !s.step( q, next, gate ) && !s.linked() && !s.eligible() );
			assert( s.move == old && s.queued == None );
		}
		for ( Sequence start : { initial, answered } ) {
			const auto span = plan( next );
			cue.arrival = .97f;
			float worstMotion = 0, worstTurn = 0;
			for ( int delay = 0; start.active(); ++delay ) {
				Sequence s = start;
				Pose prior = pose( s );
				auto was = s.turnSide();
				for ( int t = 1; t <= span.end; ++t ) {
					const auto cost = s.step( cue, t == 1 ? next : None, fresh );
					assert( cost == ( t == 1 ? actionCost( next ) : 0.f ) );
					assert( s.eligible() == ( t >= span.open && t <= span.close ? cue.target : 0 ) );
					assert( !s.sample().active() && !s.guard && s.stroke == 18 );
					assert( s.linked() == ( t < span.close ) );
					const auto v = pose( s );
					if ( t <= span.close ) {
						V3 idle{ 8, 26, 89 };
						auto wrist = [&]( Pose p ) { return idle + ( p.right - idle ) * p.amount; };
						worstMotion = std::max( worstMotion, simd_distance( wrist( prior ), wrist( v ) ) );
						worstTurn = std::max( worstTurn, std::abs( s.turnSide() - was ) );
					}
					if ( !delay && t <= span.open )
						assert( v.amount > .75f );
					assert( v.amount >= 0 && v.amount <= 1.f &&
							std::isfinite( simd_length_squared( v.focus ) ) );
					prior = v;
					was = s.turnSide();
				}
				assert( !s.awake( None, 0 ) );
				start.step( cue, None, fresh );
			}
			std::printf( "defence %u→%u wrist %.3f cm turn %.3f/tick\n", unsigned( old ), unsigned( next ),
						 worstMotion, worstTurn );
			assert( worstMotion < 5.5f && worstTurn < .17f );
		}
		auto held = fresh;
		held.held = next == HighReturn ? 1 : 2;
		assert( initial.step( cue, next, held ) == actionCost( next ) );
		auto broken = initial;
		auto interrupted = cue;
		interrupted.press = .54f;
		assert( !broken.step( interrupted, old, held ) );
		assert( broken.phase == Sequence::Phase::Interrupted && !broken.eligible() && !broken.guard );
		for ( int t = 0; t < 125; ++t ) {
			assert( !initial.step( cue, None, held ) && initial.guard == held.held );
			assert( bool( initial.eligible() ) ==
					( t + 2 >= plan( next ).open && t + 2 <= plan( next ).close ) );
			assert( !broken.step( cue, None, fresh ) && !broken.eligible() );
		}
		assert( !broken.awake( None, 0 ) && initial.awake( None, 0 ) );
		initial.step( cue, None, fresh );
		assert( !initial.awake( None, 0 ) );
	}
}
void coverage() {
	const auto left = withGuard( {}, 1, 0 );
	const auto right = withGuard( {}, 0, 1 );
	const auto both = withGuard( {}, 1, 1 );
	const auto released = withGuard( {}, 0, 0 );
	assert( left.left.z > left.right.z + 10 && right.right.z > right.left.z + 10 );
	assert( left.palmLoad( true ) > left.palmLoad( false ) );
	assert( right.palmLoad( false ) > right.palmLoad( true ) );
	assert( simd_distance( both.left, left.left ) < .0001f );
	assert( simd_distance( both.right, right.right ) < .0001f );
	assert( both.palmLoad( false ) == right.palmLoad( false ) );
	assert( both.palmLoad( true ) == left.palmLoad( true ) );
	assert( !released.palmLoad( false ) && !released.palmLoad( true ) );
	for ( auto c : { Command::Cut, Command::Sweep, Command::Lunge } ) {
		Sequence s;
		for ( int i = 1; i <= plan( c ).open; ++i )
			s.step( {}, i == 1 ? c : Command::None, fresh );
		const auto full = pose( s );
		const auto v = withGuard( full, .72f, .22f );
		assert( !v.coverLeft && !v.coverRight );
		assert( v.palmLoad( false ) == .86f * full.grip && v.palmLoad( true ) == .31f * full.grip );
	}
}
void links() {
	for ( int mode = 0; mode < 3; ++mode ) {
		Sequence s;
		const auto window = plan( Command::Sweep );
		for ( int tick = 1; tick <= window.end; ++tick ) {
			auto cue = seen();
			if ( tick == window.open + 2 && mode )
				cue.landedStroke = mode == 1 ? s.stroke : s.stroke + 1;
			s.step( cue,
					tick == 1				 ? Command::Sweep
					: tick == window.end - 3 ? Command::Point
											 : Command::None,
					fresh );
		}
		s.step( {}, Command::None, fresh );
		assert( ( s.move == Command::Point ) == ( mode == 1 ) );
	}
}
void collected() {
	for ( unsigned k = 1; k <= unsigned( Command::Point ); ++k ) {
		const auto cmd = Command( k );
		const auto span = plan( cmd );
		const float length = simd_length( bindPhrase( cmd, nullptr )->data.plantCm.xy );
		for ( int cancel :
			  { 0, 2, span.open - 1, span.open + 4, span.close + 1, span.release, span.end - 1 } ) {
			Sequence s;
			Support old{};
			for ( int i = 1; i <= span.end + 46; ++i ) {
				auto gate = fresh;
				gate.equipped = i != cancel;
				s.step( {}, i == 1 ? cmd : Command::None, gate );
				const auto v = s.active() ? support( s ) : Support{};
				assert( v.fraction >= 0 && v.fraction <= 1.f && v.lift >= 0 && v.lift <= 1.f );
				assert( std::abs( v.fraction - old.fraction ) * length < 4.5f );
				assert( std::abs( v.lift - old.lift ) * 6.8f < 2.1f );
				if ( cancel && i >= cancel )
					assert( !s.sample().active() );
				if ( !cancel && i >= span.open && i <= span.close )
					assert( v.fraction == 1.f && !v.lift );
				old = v;
			}
			assert( !s.active() && !old.fraction && !old.lift && !old.tip );
		}
	}
}
void cancellation() {
	for ( auto denied : { &Admission::free, &Admission::equipped } ) {
		Sequence s;
		auto gate = fresh;
		gate.*denied = false;
		assert( !s.step( {}, Command::Lunge, gate ) && !s.active() );
		assert( !s.step( seen(), Command::Return, gate ) && !s.active() );
	}
	auto tired = fresh;
	tired.reserve = 0;
	Sequence s;
	assert( !s.step( {}, Command::Lunge, tired ) && s.phase == Sequence::Phase::Empty );
	for ( int k = 0; k < 65; ++k ) {
		s.step( {}, Command::None, fresh );
		assert( !s.sample().active() );
	}
	assert( !s.active() );
	auto airborne = fresh;
	airborne.supported = false;
	assert( !s.step( {}, Command::Sweep, airborne ) );
	for ( int i = 0; i < 17; ++i )
		s.step( {}, Command::None, airborne );
	assert( !s.step( {}, Command::None, fresh ) && !s.active() );
	s.step( {}, Command::Lunge, airborne );
	assert( s.step( {}, Command::None, fresh ) > 0 );
	const auto first = s.stroke;
	for ( int k = 1; k < plan( Command::Lunge ).open; ++k )
		s.step( {}, Command::None, fresh );
	assert( s.sample().active() );
	Perception hit{};
	hit.contact = .6f;
	hit.serial = 0x22;
	hit.target = 92;
	assert( !s.step( hit, Command::Point, fresh ) && !s.sample().active() );
	assert( pose( s ).amount > .96f );
	for ( int k = 0; k < 46; ++k )
		s.step( {}, Command::None, fresh );
	assert( !s.active() );
	s.step( {}, Command::Cut, fresh );
	assert( s.stroke != first );
	for ( int k = 2; k <= plan( Command::Cut ).end; ++k )
		s.step( {}, k == plan( Command::Cut ).end - 7 ? Command::BackCut : Command::None, fresh );
	assert( s.step( {}, Command::None, fresh ) > 0 && s.move == Command::BackCut );
}
} // namespace
int main() {
	commands();
	directedActions();
	defence();
	receiptEdges();
	guards();
	coverage();
	links();
	staggeredDefence();
	collected();
	cancellation();
	std::puts( "Combat timing passed" );
}
