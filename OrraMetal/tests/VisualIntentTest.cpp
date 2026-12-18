#include "Game/Combat/CombatPose.hpp"
#include <cassert>
#include <cstdio>
#include <limits>

namespace {
using namespace orra;
using namespace orra::combat;
using enum Command;
constexpr Admission fresh{ true, true, true, 0, 1, 1, 1, 1 };

void landing() {
	struct Frame {
		V3 position;
		float yaw;
	} a{ { 19, -53, 12 }, 1.570796327f };
	auto p = VisualIntent::landing( a, V3{ 19 - 21, -53 + 140, 12 + 117 }, 2.f );
	assert( p.influence == 1.f && simd_distance( p.pointCm, V3{ 140, 21, 117 } ) < .00002f );
	assert( !VisualIntent::landing( a, V3{}, -1.f ).influence );
}
void focus( Command input ) {
	Sequence s;
	const auto span = plan( input );
	const MotionLimits limits;
	float previous = 0;
	for ( int t = 1; t <= span.end + 16; ++t ) {
		s.step( {}, t == 1 ? input : None, fresh );
		const auto v = pose( s );
		const auto w = v.sight.influence;
		assert( w >= 0 && w <= 1 );
		assert( std::abs( w - previous ) < .26f );
		if ( t < span.end ) {
			const auto& data = s.trajectory();
			assert( simd_all( v.sight.pointCm == data.lookAheadCm ) );
			assert( !simd_all( v.sight.pointCm == v.focus ) );
			if ( t == 1 ) {
				for ( V3 bad : { V3{}, V3{ 185, 88, 137 }, V3{ 175, -12, 210 }, V3{ 430, 0, 144 },
								 V3{ 194, 0, std::numeric_limits<float>::quiet_NaN() } } ) {
					auto broken = data;
					broken.lookAheadCm = bad;
					assert( !limits.permits( broken ) );
				}
			}
			if ( t == span.prepare / 2 )
				assert( w > .98f && v.amount < .70f );
			if ( s.live() )
				assert( w == 1 );
			if ( t == 2 || t == span.open || t == span.release ) {
				auto lost = s;
				auto old = w;
				for ( int i = 1; i <= 26; ++i ) {
					Perception cue;
					cue.contact = i == 1 ? 1.f : 0.f;
					lost.step( cue, None, fresh );
					auto retreat = pose( lost ).sight;
					assert( !lost.sample().active() && retreat.influence <= old && retreat.influence >= 0 );
					assert( old - retreat.influence < .12f );
					old = retreat.influence;
				}
				assert( old == 0 );
			}
		} else
			assert( !w );
		previous = w;
	}
}
void idle( Command input ) {
	Sequence s;
	auto gate = fresh;
	if ( directed( input ) )
		gate.legs = 0;
	else
		gate.held = 1;
	for ( int i = 0; i < 130; ++i ) {
		s.step( {}, i == 0 ? input : None, gate );
		assert( !pose( s ).sight.influence );
	}
}
} // namespace
int main() {
	landing();
	for ( auto key : { Cut, BackCut, Sweep, Lunge, Point } )
		focus( key );
	for ( auto key : { None, Return, HighReturn, SideReturn, Cut, BackCut, Sweep, Lunge, Point } )
		idle( key );
	std::puts( "Visual intent directions, muscle refusal, release and interruption passed." );
}
