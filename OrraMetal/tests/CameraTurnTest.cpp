// A turn across the edge of a fixed, narrow obstruction, at the travel marks
// and keyboard speed used in Saint Orra. No screen, particles, actors or timebase.
#include "Game/Runtime/ProjectConfig.hpp"
#include "Game/Lighting/SceneCamera.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace {
using V = simd_float3;
using game::orra::lighting::TravelHead;

// Single vertical post, matching City::Solid::clip in XY. No floor contact.
struct Post {
	bool present;
	float clearance;
	float halfWidth = 2.f;
	V camera( V p, V q, float inflation ) const {
		const V ray = q - p;
		float enter = 0.f, leave = 1.f;
		if ( present ) {
			const V lo{ -224.f, -halfWidth, 0.f }, hi{ -220.f, halfWidth, 0.f };
			for ( int i = 0; i < 2; ++i ) {
				const float a = lo[i] - inflation - p[i], b = hi[i] + inflation - p[i];
				if ( std::abs( ray[i] ) < 1.e-5f ) {
					if ( a > 0.f || b < 0.f )
						return p + ray;
				} else {
					enter = std::max( enter, std::min( a / ray[i], b / ray[i] ) );
					leave = std::min( leave, std::max( a / ray[i], b / ray[i] ) );
				}
			}
		}
		return p + ray * ( enter > 0.f && enter <= leave ? enter : 1.f );
	}
	V camera( V p, V q ) const { return camera( p, q, clearance ); }
	V travelCamera( V p, V q ) const { return camera( p, q ); }
};

bool turn( engine::core::ConfigRegistry& registry, Post post, float direction ) {
	TravelHead boom( registry );
	constexpr V pivot{ 0.f, 0.f, 93.f };
	constexpr float dt = 1.f / 120.f, rate = 1.65f, span = 457.f, pitch = .128f;
	float previous = 0.f, peak = 0.f, release = 0.f, initial = 0.f, internal = 0.f;
	unsigned tickAtPeak = 0;
	bool ok = true;
	V desired{};
	for ( unsigned tick = 0; tick <= 400; ++tick ) {
		const float yaw = direction * float( std::min( tick, 8u ) ) * rate * dt;
		desired = pivot - span * V{ cosf( pitch ) * cosf( yaw ), cosf( pitch ) * sinf( yaw ), -sinf( pitch ) };
		const V safe = boom.place( post, pivot, desired, tick, dt, tick == 0 );
		const float distance = simd_distance( pivot, safe );
		if ( tick == 0 ) {
			initial = distance;
			internal = boom.contact().effectiveArmLengthCm;
			ok &= std::abs( internal - distance ) < .002f;
		} else if ( distance - previous > peak ) {
			peak = distance - previous;
			release = distance;
			tickAtPeak = tick;
		}
		ok &= simd_equal( safe, boom.place( post, pivot, desired, tick, dt, false ) );
		ok &= std::isfinite( distance ) && simd_distance( safe, post.travelCamera( pivot, safe ) ) < .003f;
		if ( !post.present )
			ok &= simd_distance( safe, desired ) < .003f;
		previous = distance;
	}
	ok &= !post.present || ( initial >= 180.f && initial <= 225.f );
	ok &= simd_distance( desired, boom.place( post, pivot, desired, 400, dt, false ) ) < .05f;
	const V blocked = pivot + V{ -span, 0.f, 0.f };
	boom.place( post, pivot, blocked, 401, dt, true );
	ok &= simd_distance( desired, boom.place( post, pivot, desired, 402, dt, true ) ) < .003f;
	// Even twice the requested orbit arc is generous for 7.5/s spring recovery
	// over a 250 cm deficit (peak speed approx. 690 cm/s).
	ok &= peak < 2.f * rate * dt * span;
	std::printf( "post=%d clearance=%.2f turn=%+.0f first=%.3f solver=%.3f max_release=%.3f cm tick=%u "
				 "from=%.3f to=%.3f %s\n",
				 int( post.present ), post.clearance, direction, initial, internal, peak, tickAtPeak,
				 release - peak, release, ok ? "PASS" : "FAIL" );
	return ok;
}
} // namespace

int main() {
	auto registry = game::orra::runtime::projectRegistry();
	bool ok = true;
	for ( float sign : { -1.f, 1.f } ) {
		ok &= turn( *registry, { false, 10.f }, sign );
		ok &= turn( *registry, { true, 10.f }, sign );
		ok &= turn( *registry, { true, 4.f }, sign );
	}
	TravelHead boom( *registry );
	const V pivot{ 0.f, 0.f, 93.f }, desired{ -457.f, 0.f, 93.f };
	const auto stop = boom.place( Post{ true, 10.f, 500.f }, pivot, desired, 100, 1.f / 120.f, true );
	const auto released = boom.place( Post{ false, 10.f }, pivot, desired, 101, 1.f / 120.f, false );
	const float jump = simd_distance( stop, released );
	std::printf( "Cut into wall and release %.4f cm, visible stop %.4f cm\n", jump,
				 simd_distance( pivot, stop ) );
	ok &= simd_distance( pivot, stop ) <= 210.f && jump < 12.f;
	// The operator opens the field in a translated district. Reconstructing
	// focus from the world-space eye alone would refit Frontier on each turn.
	const V offset{ 10000, 2500, 93 };
	TravelHead clear( *registry );
	unsigned changed = 0;
	for ( unsigned tick = 0; tick < 120; ++tick ) {
		const float yaw = -.971f + .01f * tick;
		const float radius = tick < 60 ? 457.f : 457.f - ( tick - 60 ) * .3f;
		const V eye =
			offset - radius * V{ cosf( .128f ) * cosf( yaw ), cosf( .128f ) * sinf( yaw ), -sinf( .128f ) };
		const auto result = clear.place( Post{ false, 10.f }, offset, eye, tick, 1.f / 120.f, tick == 0 );
		changed += !simd_equal( result, offset + ( eye - offset ) );
	}
	std::printf( "Altered open endpoints %u of 120\n", changed );
	return ok && !changed ? 0 : 1;
}
