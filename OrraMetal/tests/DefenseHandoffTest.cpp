// Exercise live player support and both solved arm chains. Only the
// caller and its reply are synthetic. ParryTest independently checks
// actual geometry, winding, eligibility and opposed contact.
#include "Game/Enemies/Cast.hpp"
#include "Game/City/City.hpp"
#include "Game/Characters/Nell/Rig.hpp"
#include "Game/Combat/Combat.hpp"
#include "Game/Characters/Garments/Sole.hpp"
#include "tests/ReturnReceipt.inl"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <stdexcept>

namespace {
using namespace orra;
using namespace orra::combat;
using enum Command;
struct Peak {
	float value = 0.f;
	int tick = 0;
	void take( float v, int t ) {
		if ( !std::isfinite( v ) )
			throw std::runtime_error( "Invalid joint" );
		if ( v > value ) {
			value = v;
			tick = t;
		}
	}
};
V3 point( const Rig& r, int j, V3 p ) {
	return simd_mul( r.bones[j], simd_make_float4( p, 1.f ) ).xyz;
}
float degrees( M4 a, M4 b ) {
	const float d = std::abs( simd_dot( simd_quaternion( a ).vector, simd_quaternion( b ).vector ) );
	return 2.f * std::acos( std::min( d, 1.f ) ) * float( 180. / M_PI );
}
struct Travel {
	Peak upper, fore, hand, wrist, tip, socket, knee, plant;
	void step( const Rig& old, const Rig& r, int t ) {
		float grounded = 1.e6f;
		for ( int k : { 0, 1 } ) {
			const float side = k ? 1.f : -1.f;
			const int arm = 3 + 3 * k, leg = 10 + 3 * k;
			const V3 e{ -3.88f, 21.915f * side, 107.7f }, w{ 8.015f, 26.673f * side, 88.668f };
			const V3 lower{ 1.2f, 8.8f * side, 49.3f };
			socket.take( simd_distance( point( r, arm, e ), point( r, arm + 1, e ) ), t );
			socket.take( simd_distance( point( r, arm + 1, w ), point( r, arm + 2, w ) ), t );
			upper.take( degrees( old.bones[arm], r.bones[arm] ), t );
			fore.take( degrees( old.bones[arm + 1], r.bones[arm + 1] ), t );
			hand.take( degrees( old.bones[arm + 2], r.bones[arm + 2] ), t );
			wrist.take( simd_distance( point( old, arm + 2, w ), point( r, arm + 2, w ) ), t );
			tip.take( simd_distance( old.digitCm( k, 2, 3 ), r.digitCm( k, 2, 3 ) ), t );
			knee.take( simd_distance( point( old, leg, lower ), point( r, leg, lower ) ), t );
			for ( const auto& p : boot::tread ) {
				const V3 q{ float( p.x ), k ? p.right : p.left, float( p.z ) };
				const auto v = point( r, leg + 1, q );
				grounded = std::min( grounded, v.z );
			}
		}
		plant.take( std::abs( grounded ), t );
	}
	bool print() const {
		for ( auto& p : { upper, fore, hand, wrist, tip, knee, plant, socket } )
			std::printf( " %.4f@%d", p.value, p.tick );
		return upper.value < 8.f && fore.value < 12.f && hand.value < 12.f && wrist.value < 5.4f &&
			   tip.value < 7.f && socket.value < .003f && knee.value < 5.2f && plant.value < .6f;
	}
};
struct Cue {
	uint32_t owner;
	float side, high, width;
	Perception operator()() const {
		Perception q{};
		q.target = q.challenger = owner;
		q.arrival = side;
		q.crossing = -side;
		q.breadth = width;
		q.overhead = high;
		q.markCm = V3{ 220, -89.f * side, 154.f + high * 60.f };
		q.interest = .96f;
		q.warning = .93f;
		return q;
	}
};
bool trial( const City& city, const Cast& cast, Command first, Command next, bool late ) {
	const Cue a{ 10, late ? -1.f : 1.f, late ? 0.f : .5f, late ? .55f : .86f };
	const Cue b{ late ? 10u : 11u, -a.side, .5f - a.high, 1.4f - a.width };
	const int answer = ( late ? plan( first ).close : plan( first ).open ) + 1;
	const int turn = answer + 16;
	const int end = turn + plan( next ).open;
	Rig r;
	Travel all, entry, exit;
	for ( int t = -50; t < end + 111; ++t ) {
		auto q = t < turn ? a() : t <= end ? b() : Perception{};
		if ( t == answer || t == end )
			confirmReturn( q, q.target, t == answer ? 2 : 18 );
		const auto cmd = t == 1 ? first : t == turn ? next : None;
		PlayerIntent input;
		if ( cmd == HighReturn || cmd == SideReturn )
			input.pressed =
				PlayerIntent::bit( cmd == HighReturn ? ActionKey::GuardLeft : ActionKey::GuardRight );
		const auto old = r;
		r.stepTick( {}, false, city, cast, false, false, q, cmd == Return, input );
		const int age = t - turn + 1;
		if ( age <= 0 )
			continue;
		if ( ( t < end && r.combatSample().move != next ) ||
			 r.parryTarget() != ( t == end - 1 ? b.owner : 0u ) ||
			 ( t == turn && !( r.burstReserve() < old.burstReserve() ) ) )
			throw std::runtime_error( "Lost ownership, unpaid input or wrong return interval" );
		all.step( old, r, age );
		if ( age <= 2 )
			entry.step( old, r, age );
		if ( std::abs( age - plan( next ).close ) <= 1 )
			exit.step( old, r, age );
	}
	std::printf( "pair %u%u caller%u late%d", unsigned( first ), unsigned( next ), b.owner, int( late ) );
	bool pass = all.print();
	std::printf( " entry" );
	pass &= entry.print();
	std::printf( " exit" );
	pass &= exit.print();
	std::puts( "" );
	return pass && !r.parrying() && !r.parryTarget();
}
} // namespace
int main() {
	City city;
	city.stream( {} );
	const Cast cast;
	bool passed = true;
	std::puts( "upper fore hand deg/step, wrist tip knee cm/step, floor and socket cm" );
	constexpr Command choices[] = { Return, HighReturn, SideReturn };
	for ( Command first : choices )
		for ( Command next : choices )
			for ( bool late : { false, true } )
				passed &= trial( city, cast, first, next, late );
	return passed ? 0 : 1;
}
