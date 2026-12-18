#include "Game/Characters/Locomotion/FloorCatch.hpp"
#include <cstdio>
#include <limits>
#include <stdexcept>

using Catch = orra::player::FloorCatch;
struct Ground {
	static constexpr float width = 200, depth = 180;
	float value = 0;
	mutable int calls = 0;
	float landingFloor( Catch::V, simd_float2 ) const {
		++calls;
		return value;
	}
};
void check( bool condition, const char* reason ) {
	if ( !condition )
		throw std::logic_error( reason );
}
int main() {
	Ground g{};
	auto at = [&]( float height, float gap, float x = 0.f ) {
		g.value = height;
		return Catch::probe( g, Catch::V{ 0, 0, height }, Catch::V{ x, 0, height + gap } );
	};
	auto in = at( 17, .047f );
	auto plant = at( 17, .023f );
	check( plant.closing( in, false, true ), "closed material pair absent" );
	check( plant.closing( plant, true, true ), "held heel vanished" );
	check( !plant.closing( plant, false, true ), "idle proximity bought drive" );
	check( !in.closing( plant, true, true ), "leaving touch still loaded" );
	check( !at( 17, .022f, .12f ).closing( in, false, true ), "sliding palm accepted" );
	check( !at( 17, -.07f ).closing( in, false, true ), "buried pole accepted" );
	check( !at( 17, .091f ).closing( at( 17, .104f ), true, true ), "floating heel accepted" );
	check( !at( 16, .023f ).closing( in, true, false ), "ledge drop accepted" );
	check( !at( 17, .028f ).closing( at( 17.04f, .023f ), true, false ), "world descent masked separation" );
	check( at( 17, .023f ).closing( at( 16.96f, .03f ), false, false ), "relative approach ignored" );
	check( at( 17, .09f ).closing( at( 17, .38f ), false, false ), "missing arriving shoulder" );
	check( !plant.closing( {}, true, true ), "default support" );
	auto touch = at( 17, .083f, .039f );
	check( plant.arrived( touch ) && !plant.closing( touch, false, true ), "moving arrival paid as planted" );
	check( plant.closing( plant, plant.arrived( touch ), true ), "first stable pair after closure missed" );
	check( !plant.arrived( at( 17, .083f, .06f ) ), "tangential glide retained" );
	check( !plant.arrived( plant ) && !plant.closing( plant, plant.arrived( plant ), true ),
		   "unearned static hold" );
	check( !in.closing( plant, plant.arrived( touch ), true ), "pending arrival survived separation" );
	const auto outside = at( 17, .125f, .044f );
	check( plant.arrived( outside ) && !plant.closing( outside, false, true ),
		   "crossing directly bought pressure" );
	check( plant.closing( plant, plant.arrived( outside ), true ), "following settled pair lost" );
	check( !at( 17, .095f ).arrived( outside ), "open gap primed" );
	check( !plant.arrived( at( 17, .125f, .056f ) ), "sliding entry primed" );
	check( !plant.arrived( at( 16, .125f, .012f ) ), "different floor primed" );
	check( !plant.arrived( {} ), "invalid entry primed" );
	check( !plant.closing( plant, plant.arrived( in ) && plant.arrived( plant ), true ),
		   "expired entry persisted" );
	const float nan = std::numeric_limits<float>::quiet_NaN();
	const int n = g.calls;
	check( !at( 17, .02f, 101.f ).valid && !at( 17, nan ).valid && !at( nan, .02f ).valid && g.calls == n,
		   "unsafe floor probe" );
	g.value = nan;
	check( !Catch::probe( g, Catch::V{ 0, 0, 0 }, Catch::V{ 0, 0, 0 } ).valid, "non-finite world accepted" );
	g.value = 9;
	check( !Catch::probe( g, Catch::V{ 0, 0, 0 }, Catch::V{ 0, 0, 9 } ).valid, "other tread accepted" );
	std::puts( "FloorCatchTest actual approach, unilateral separation, retained heel, floor breaks and invalid "
			   "geometry OK" );
}
