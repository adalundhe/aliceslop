#include "Game/Combat/HitMotion.hpp"
#include "Engine/Core/SimulationTime.hpp"
#include <cstdio>

using namespace orra;
using namespace orra::impact;
namespace {
void require( bool condition, const char* why ) {
	if ( !condition )
		throw std::logic_error( why );
}
constexpr V3 x{ 1, 0, 0 }, y{ 0, 1, 0 }, z{ 0, 0, 1 };
const V3 hip{ 0, 0, 86 };
const combat::ResponseFrame view{ {}, 0, hip };

Hit contact( V3 point, V3 dir, Action action = Action::Strike, uint8_t site = anatomy::Thorax ) {
	return { 1,
			 321,
			 nell,
			 { impact::Object::Palm, action, 18.6f, { 25.f, 18.f } },
			 { point, dir, 6.f * dir, {}, .5f },
			 { point, -dir, site } };
}
anatomy::HitMotion respond( Hit a, const Hit* b = nullptr ) {
	Injuries health;
	Events events;
	require( events.apply( health, a, anatomy::tissue( a.site.part ) ), "Missing load" );
	require( !events.apply( health, a, anatomy::tissue( a.site.part ) ), "Repeated contact" );
	if ( b ) {
		auto other = *b;
		other.serial++;
		require( events.apply( health, other, anatomy::tissue( other.site.part ) ), "Missing second load" );
	}
	anatomy::HitMotion motion{};
	const auto loss = motion.step( events, view, SimulationTick );
	require( loss.foot < 0, "Broad impulse requested a second support step" );
	return motion;
}
void centre() {
	for ( uint8_t site : { anatomy::Pelvis, anatomy::Thorax, anatomy::Ribs, anatomy::Head } ) {
		const auto a = respond( contact( hip + 41.f * z, x, Action::Strike, site ) );
		const auto b = respond( contact( hip + 41.f * z, -x, Action::Strike, site ) );
		require( a.recoil.value() > 0 && b.recoil.value() < 0, "Lost fore-aft sign" );
		for ( const auto& v : { a, b } ) {
			require( !v.list.value() && !v.axial.value() && !v.release.value() && !v.neck.value(),
					 "Centred turn bias" );
			require( v.side[0].wince.value() == v.side[1].wince.value() &&
						 v.side[0].retract.value() == v.side[1].retract.value() &&
						 v.side[0].open.value() == v.side[1].open.value(),
					 "Asymmetric centre response" );
		}
	}
}
void turns() {
	const auto point = hip + 18.f * y + 32.f * z;
	const auto a = respond( contact( point, x ) ), b = respond( contact( point, -x ) );
	require( a.axial.value() < 0 && b.axial.value() > 0 && !a.list.value(), "Yaw lost the signed arm" );
	const auto d = respond( contact( point, -z ) ), u = respond( contact( point, z ) );
	require( d.list.value() > 0 && u.list.value() < 0 && !d.axial.value(), "Vertical moment lost" );
	const auto pin = respond( contact( point, -z, Action::Pin, anatomy::Head ) );
	require( !pin.axial.value() && !pin.list.value() && !pin.recoil.value() && pin.breathe.value() > 0,
			 "Pin moved twice or lost its own response" );
	const auto other = contact( point, -x );
	const auto cancel = respond( contact( point, x ), &other );
	require( !cancel.axial.value() && !cancel.recoil.value(), "Opposing impulses failed to cancel" );
	const auto offset = contact( hip - 18.f * y + 32.f * z, -x );
	const auto couple = respond( contact( point, x ), &offset );
	require( couple.axial.value() < a.axial.value() && !couple.recoil.value(), "Pure couple lost" );
	auto arm = respond( contact( point, x, Action::Strike, anatomy::HandR ) );
	require( arm.side[1].retract.value() > 0 && !arm.side[0].retract.value(), "Local withdrawal lost" );
	Events empty{};
	for ( int k = 0; k < 960; ++k )
		arm.step( empty, view, SimulationTick );
	require( !arm.tension() && !arm.list.value() && !arm.axial.value(), "Did not settle" );
}
void axes() {
	auto m = matrix_identity_float4x4;
	m.columns[3].xyz = V3{ 3, -8, -7 };
	anatomy::HitMotion a;
	a.capture( m, 86 );
	require( simd_all( a.hipCm == V3{ 3, -8, 79 } ), "Fitted hip ignored" );
	constexpr V3 point{ 2, 3, 77 }, j{ 2, -6, 14 };
	for ( int k = 0; k < 32; ++k ) {
		const float yaw = .197f * k, c = cosf( yaw ), s = sinf( yaw );
		const auto world = [&]( V3 v ) { return V3{ c * v.x - s * v.y, s * v.x + c * v.y, v.z }; };
		const combat::ResponseFrame frame{ { 32512, -47462, 124 }, yaw, a.hipCm };
		auto load = frame.project( frame.originCm + world( point ), world( j ) );
		require( simd_distance( load.impulseNs, j ) < .00001f && simd_distance( load.pointCm, point ) < .004f &&
					 simd_distance( load.angularNms, simd_cross( .01f * ( point - a.hipCm ), j ) ) < .001f,
				 "World axes leaked into the local moment" );
	}
}
} // namespace
int main() {
	axes();
	centre();
	turns();
	std::puts( "ResponseFrame: translated and rotated roots, central symmetry, axial reversal, vertical load, "
			   "pin, cancellation, couple, local arm and recovery" );
}
