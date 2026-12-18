#include "Game/Characters/Locomotion/SupportStep.hpp"
#include <cassert>
#include <limits>
using namespace orra;
using namespace orra::balance;

int main() {
	for ( float sign : { 1.f, -1.f } ) {
		for ( float t : { .001f, .129f, .13f, .131f, .65f, 1.f } ) {
			const float measured = sign * t;
			for ( float caller : { measured, -sign, 0.f } ) {
				assert( freeFoot( measured, caller ) == int( sign < 0 ) );
			}
		}
		assert( freeFoot( 0, sign ) == int( sign > 0 ) );
	}
	assert( freeFoot( 0, 0 ) == 1 );
	const Support body{ &resources::SupportStep::Nell };
	const auto read = [&]( float breadth, float side, bool high ) {
		auto reply = prepare( { breadth, side, high } ).run( body );
		assert( reply );
		return reply.value();
	};
	for ( bool high : { false, true } ) {
		Step last = read( 0.f, 1.f, high );
		for ( int i = 1; i <= 1000; ++i ) {
			const float width = i * .001f;
			const auto s = read( i / 1000.f, 1.f, high );
			const auto r = read( i / 1000.f, -1.f, high );
			const auto span = s.backCm * s.load.amount;
			assert( s.load.amount >= last.load.amount && s.load.amount <= 1.f );
			assert( s.sideCm == r.sideCm && s.backCm == r.backCm && s.turnDeg == r.turnDeg );
			assert( std::abs( span - last.backCm * last.load.amount ) < .27f );
			assert( std::abs( s.sideCm * s.load.amount - last.sideCm * last.load.amount ) < .13f );
			assert( std::abs( s.turnDeg * s.load.amount - last.turnDeg * last.load.amount ) < .074f );
			assert( std::abs( s.load.seatCm * s.load.amount - last.load.seatCm * last.load.amount ) < .095f );
			if ( width <= .20f )
				assert( !span );
			if ( width >= .50f )
				assert( s.load.amount == 1.f );
			last = s;
		}
	}
	const auto compact = read( .51f, 1.f, false ), broad = read( .78f, 1.f, false ),
			   high = read( 1.f, 1.f, true );
	assert( compact.backCm == 53.f && compact.turnDeg == 8.f && compact.load.seatCm == 18.6f );
	assert( broad.backCm == 44.f && broad.turnDeg == 17.f && broad.sideCm == 25.f );
	assert( high.backCm == 40.f && high.turnDeg == 14.f && high.sideCm == 24.f );
	const auto small = read( .29f, .2f, false );
	assert( small.backCm * small.load.amount < 12.f );
	assert( !prepare( { .6f, 1.1f, false } ).run( body ) );
	assert( !prepare( { std::numeric_limits<float>::quiet_NaN(), .3f, false } ).run( body ) );
	const auto trial = prepare( { .31f, -.65f, false } );
	auto parameters = body.base->data;
	parameters.fullBreadth = .4f;
	const Resource<Profile> lighter{ body.base->uuid, parameters };
	assert( trial.run( Support{ &lighter } ).value().load.amount > trial.run( body ).value().load.amount );
	parameters.beginBreadth = parameters.fullBreadth;
	assert( !valid( parameters ) );
	parameters = body.base->data;
	parameters.compactBackCm = 75.f;
	assert( !valid( parameters ) );
	parameters = body.base->data;
	parameters.broadSeatCm = 60.f;
	const Resource<Profile> bad{ body.base->uuid, parameters };
	const auto refused = trial.run( Support{ &bad } );
	assert( !refused && refused.error() == Fault::InvalidProfile );
	assert( !body.state.amount && !body.state.seatCm );
}
