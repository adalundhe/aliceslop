// Exercise TravelHead's actual two-stage collision path. The ray fan is clear.
// The final city clearance alone limits a view looking towards negative Y.
#include "Game/Runtime/ProjectConfig.hpp"
#include "Game/Lighting/SceneCamera.hpp"
#include <cstdio>

namespace {
using V = simd_float3;
using game::orra::lighting::TravelHead;
struct Rail {
	bool present;
	V camera( V, V eye, float = 0.f ) const { return eye; }
	V travelCamera( V, V eye ) const {
		if ( present && eye.y < -210.f )
			eye.y = -210.f;
		return eye;
	}
};
constexpr V pivot{ 0.f, 0.f, 93.f }, side{ -457.f, 0.f, 93.f }, end{ 0.f, -457.f, 93.f };
constexpr V blocked{ 0.f, -210.f, 93.f };

bool redraw( engine::core::ConfigRegistry& registry ) {
	TravelHead head( registry );
	constexpr float dt = 1.f / 120.f;
	const Rail city{ true };
	const V original = head.place( city, pivot, side, 10, dt, true );
	const V preview = head.place( city, pivot, end, 10, dt, false );
	const bool contact = simd_equal( preview, head.contact().resolvedEyeCm ) &&
						 head.contact().effectiveArmLengthCm == simd_distance( pivot, preview );
	const V returned = head.place( city, pivot, side, 10, dt, false );
	const V next = head.place( city, pivot, side, 11, dt, false );
	std::printf( "Same tick original/preview/return/next %.6f %.6f %.6f %.6f cm\n",
				 -original.x, -preview.y, -returned.x, -next.x );
	return contact && simd_equal( preview, blocked ) && simd_equal( original, side ) &&
		   simd_equal( returned, original ) && simd_equal( next, original );
}

bool zoom( engine::core::ConfigRegistry& registry, int hz, bool reverse ) {
	TravelHead head( registry ), clear( registry );
	const float dt = 1.f / hz;
	unsigned tick = 0;
	bool ok = true;
	auto step = [&]( bool rail, V eye, bool compare ) {
		const V actual = head.place( Rail{ rail }, pivot, eye, tick, dt, tick == 0 );
		const V control = clear.place( Rail{ false }, pivot, eye, tick, dt, tick == 0 );
		ok &= simd_equal( control, eye ) && ( !compare || simd_equal( actual, control ) );
		++tick;
		return actual;
	};
	step( false, end, true );
	ok &= simd_equal( step( true, end, false ), blocked );
	const V released = step( false, end, false );
	ok &= released.y < blocked.y && released.y > end.y;
	V before = released;
	if ( reverse ) {
		// An operator request inside the visible arm ends recovery immediately.
		before = step( false, V{ 0.f, -185.f, 93.f }, true );
	} else {
		for ( int i = 1; i < 5 * hz; ++i )
			before = step( false, end, false );
	}
	const V after = step( false, V{ 0.f, -500.f, 93.f }, true );
	std::printf( "%d Hz %s first release %.6f before %.6f zoom %.6f requested 500 cm\n",
				 hz, reverse ? "reverse" : "settled", -released.y, -before.y, -after.y );
	return ok;
}
} // namespace

int main() {
	auto registry = game::orra::runtime::projectRegistry();
	bool ok = redraw( *registry );
	for ( int hz : { 60, 120, 240 } ) {
		ok &= zoom( *registry, hz, false );
		ok &= zoom( *registry, hz, true );
	}
	return ok ? 0 : 1;
}
