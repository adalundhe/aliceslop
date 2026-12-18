// End-to-end ownership transfer. Compare final joint positions in world cm,
// including the previous held swing and the first print after release.
#include "Game/Enemies/Cast.hpp"
#include "Game/City/City.hpp"
#include "Game/Characters/Nell/Rig.hpp"
#include "tests/FootSupport.hpp"
#include "Game/Combat/Combat.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <stdexcept>

using namespace orra;
namespace {
V3 world( const Rig& r, int bone, V3 bindCm ) {
	const auto v = simd_mul( r.bones[bone], simd_make_float4( bindCm, 1.f ) ).xyz;
	const float c = std::cos( r.yaw ), s = std::sin( r.yaw );
	return r.position + V3{ c * v.x - s * v.y, s * v.x + c * v.y, v.z };
}
struct Trace {
	float kneeStepCm = 0, hipStepCm = 0, lowCm = 0.f, toeDriftCm = 0, socketCm = 0;
	int jump = -1, accepts = 0;
	test::FootSupport feet[2];
	float raisedCm = 0, earlyCm = 0, linkedCm = 0, slideCm = 0, belowCm = 0;
	int supports = 0, free = 0, held = 0, lost = 0;

	void sample( const Rig& old, const Rig& r, int t ) {
		V3 h{ 0, 0, 86 };
		hipStepCm = std::max( hipStepCm, simd_distance( world( old, 0, h ), world( r, 0, h ) ) );
		bool down = false;
		const bool acting = r.combatSample().active();
		for ( int k = 0; k < 2; ++k ) {
			const int joint = 10 + 3 * k;
			const V3 knee{ 1.2f, k ? 8.8f : -8.8f, 49.3f };
			const V3 ankle{ -.8f, k ? 8.8f : -8.8f, 10.f };
			const auto a = world( r, joint, knee );
			const auto ds = simd_distance( a, world( old, joint, knee ) );
			if ( !std::isfinite( ds ) )
				throw std::runtime_error( "non-finite support" );
			if ( ds > kneeStepCm ) {
				kneeStepCm = ds;
				jump = t;
			}
			socketCm = std::max(
				socketCm, std::max( simd_distance( a, world( r, joint - 1, knee ) ),
									simd_distance( world( r, joint, ankle ), world( r, joint + 1, ankle ) ) ) );
			auto& foot = feet[k];
			if ( !foot.valid )
				foot.observe( old, k, old.supportZ() );
			const auto previous = foot.prior;
			const auto floor = foot.grade;
			const auto s = foot.observe( r, k, r.supportZ() );
			down |= s.down;
			belowCm = std::max( belowCm, -s.gapCm );
			if ( !s.down ) {
				++free;
				raisedCm = std::max( raisedCm, s.gapCm );
				earlyCm = std::max( earlyCm, s.travelCm );
			}
			if ( s.linked ) {
				++supports;
				linkedCm = std::max( linkedCm, s.driftCm );
			}
			// Keep the previous stationary-root test as a diagnostic. The
			// lowest corner may still be part of an airborne boot.
			if ( acting && r.speed == 0.f ) {
				lowCm = std::max( lowCm, std::abs( foot.prior[s.lowest].z ) );
				if ( old.combatSample().active() )
					toeDriftCm =
						std::max( toeDriftCm, simd_distance( foot.prior[s.lowest].xy, previous[s.lowest].xy ) );
			}
			// A rolled heel can have a different lowest pad. A contact
			// must be the same material point on the flat paving twice.
			for ( size_t j = 0; j < previous.size(); ++j ) {
				if ( std::abs( previous[j].z - floor ) >= .01f ||
					 std::abs( foot.prior[j].z - foot.grade ) >= .01f )
					continue;
				++held;
				slideCm = std::max( slideCm, simd_distance( foot.prior[j].xy, previous[j].xy ) );
			}
		}
		if ( !down )
			++lost;
		accepts += r.combatSample().active();
	}
};
bool trial( const City& city, const Cast& cast, ActionKey key, int travel, V2 direction ) {
	Rig r;
	Trace trace;
	for ( int t = travel < 0 ? -210 : -16; t <= 135; ++t ) {
		PlayerIntent intent{};
		if ( t == 1 )
			intent.pressed = PlayerIntent::bit( key );
		auto old = r;
		V2 wish = travel && ( travel < 0 || t >= travel ) ? direction : V2{};
		r.stepTick( wish, false, city, cast, false, false, {}, false, intent );
		if ( t > 0 )
			trace.sample( old, r, t );
	}
	std::printf( "action %d move %d (%.0f,%.0f) active %d knee %.3f@%d hip %.3f socket %.5f floorError %.3f "
				 "drift %.3f above %.3f freeTravel %.3f free %d linked %d pathPeak %.5f fixed %d slide %.5f "
				 "below %.5f unsupported %d\n",
				 int( key ), travel, direction.x, direction.y, trace.accepts, trace.kneeStepCm, trace.jump,
				 trace.hipStepCm, trace.socketCm, trace.lowCm, trace.toeDriftCm, trace.raisedCm, trace.earlyCm,
				 trace.free, trace.supports, trace.linkedCm, trace.held, trace.slideCm, trace.belowCm,
				 trace.lost );
	return trace.accepts > 0 && trace.kneeStepCm < 5.2f && trace.hipStepCm < 3.f && trace.socketCm < .01f &&
		   trace.held && trace.supports && trace.belowCm < .016f &&
		   ( travel || ( !trace.lost && trace.slideCm < .12f ) );
}
} // namespace
int main() {
	City city;
	city.stream( {} );
	const Cast cast{};
	bool ok = true;
	for ( auto key :
		  { ActionKey::Cut, ActionKey::BackCut, ActionKey::Sweep, ActionKey::Lunge, ActionKey::Point } )
		ok &= trial( city, cast, key, 0, {} );
	for ( int t : { -1, 17, 34, 50, 66, 81, 96 } )
		ok &= trial( city, cast, ActionKey::Lunge, t, V2{ 1, 0 } );
	ok &= trial( city, cast, ActionKey::Lunge, 36, V2{ 0, 1 } );
	ok &= trial( city, cast, ActionKey::Lunge, 36, V2{ -1, 0 } );
	return ok ? 0 : 1;
}
