// Transfer a loaded rig between stations. A discontinuity cancels
// all old motion while keeping the history of already spent replies.
#include "Game/Enemies/Cast.hpp"
#include "Game/City/City.hpp"
#include "Game/Characters/Nell/Rig.hpp"
#include "Game/Combat/Combat.hpp"
#include "tests/ReturnReceipt.inl"
#include <cstdio>
#include <stdexcept>
namespace {
using namespace orra;
void scenario( const City& city, const Cast& cast, bool cut, uint32_t next ) {
	constexpr uint64_t proof = ( uint64_t( 1 ) << 33 ) + 5;
	Rig r;
	Perception q{};
	q.markCm = V3{ 220, 89, 154 };
	q.interest = .96f;
	q.arrival = 1.f;
	q.target = q.challenger = 10;
	auto step = [&]( bool tap = false ) { r.stepTick( {}, false, city, cast, false, false, q, tap ); };
	auto launch = [&] {
		for ( int t = 0; t < combat::plan( combat::Command::Return ).open; ++t )
			step( !t );
		if ( r.parryTarget() != q.target )
			throw std::logic_error( "Missing fresh offer" );
	};
	launch();
	confirmReturn( q, q.target, proof );
	step();
	if ( r.parryTarget() )
		throw std::logic_error( "Unspent first receipt" );
	q.reply = {};
	if ( cut ) {
		r.position.x += 6.f;
		step();
	} else {
		for ( int t = 0; t < 86; ++t )
			step();
	}
	if ( r.parrying() || r.parryTarget() )
		throw std::logic_error( "Retained previous contact" );
	q.target = q.challenger = next;
	launch();
	confirmReturn( q, next, proof );
	step();
	if ( r.parryTarget() != next )
		throw std::logic_error( "Replayed a spent receipt" );
	confirmReturn( q, next, proof + 16 );
	step();
	if ( r.parryTarget() )
		throw std::logic_error( "Rejected a fresh receipt" );
}
} // namespace
int main() {
	orra::City city;
	city.stream( {} );
	const orra::Cast cast;
	for ( bool cut : { false, true } )
		for ( uint32_t next : { 10u, 11u } )
			scenario( city, cast, cut, next );
	std::puts( "Receipt sequence survived station transfer and normal recovery." );
}
