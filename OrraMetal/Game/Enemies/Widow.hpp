#pragma once
#include "Engine/Core/Scene.hpp"
#include "Game/Core/EngineBindings.hpp"
#include <algorithm>
#include <array>

namespace orra {

// Caller bind space, centimetres, +X forward. The simulation owns phase.
// Each call opens its answer at .65. All three joins have zero velocity
// and acceleration so a held pose, repeat or second stroke can meet there.
inline std::array<M4, 4> widowPose( float phase ) {
	const bool second = phase >= 1.f;
	const float t = second ? phase - 1.f : phase;
	auto ease = []( float x ) {
		const float u = std::clamp( x, 0.f, 1.f );
		return u * u * u * ( 10.f + u * ( 6.f * u - 15.f ) );
	};
	auto arc = [&]( float start, float peak, float end ) {
		return t < peak ? ease( ( t - start ) / ( peak - start ) ) : ease( ( end - t ) / ( end - peak ) );
	};

	// The second call suspends the hand a little longer before a firmer
	// return. Stagger the peaks so the whole figure never stops on the toll.
	const float listen = arc( 0, second ? .21f : .27f, .57f );
	const float gather = arc( .07f, .36f, .61f );
	const float draw = arc( .19f, second ? .48f : .43f, .63f );
	const float drive = arc( .38f, .59f, .86f );
	const float ring = arc( second ? .49f : .44f, .68f, second ? .93f : .98f );
	const float check = arc( .55f, .73f, .96f );
	const float settle = arc( .69f, second ? .88f : .84f, 1.f );

	// Compose local rotations about an attachment before inheriting
	// the parent's frame. A single matrix carries the grip and bell.
	auto pivot = []( V3 joint, float roll, float pitch, float yaw ) {
		constexpr float radians = .01745329252f;
		const auto x = simd_quaternion( radians * roll, V3{ 1, 0, 0 } );
		const auto y = simd_quaternion( radians * pitch, V3{ 0, 1, 0 } );
		const auto z = simd_quaternion( radians * yaw, V3{ 0, 0, 1 } );
		auto m = simd_matrix4x4( simd_mul( z, simd_mul( y, x ) ) );
		m.columns[3].xyz = joint - simd_mul( m, simd_make_float4( joint, 0 ) ).xyz;
		return m;
	};
	const auto body = pivot( V3{ 0, 0, 102 }, -1.4f * gather + 1.9f * drive - .6f * settle,
							 -1.6f * gather + 2.7f * drive - 1.2f * check + .5f * settle,
							 -2.1f * gather + ( second ? 4.1f : 3.3f ) * drive - 1.1f * settle );
	const auto neck = pivot( V3{ 0, 0, 160 }, ( second ? 4.f : -3.f ) * listen - 2.f * check,
							 4.7f * listen - 3.f * drive + ( second ? 6.f : 3.5f ) * check,
							 -4.f * listen - 2.f * drive + 2.7f * settle );
	const auto shoulder = pivot( V3{ 0, -21.8f, 152.1f }, -2.4f * draw + 2.1f * ring,
								 2.6f * draw - ( second ? 14.5f : 11.f ) * ring + 1.3f * settle,
								 -2.5f * draw + 5.f * ring - 1.2f * settle );

	// ORR1 slots 1–4. Some rib strands share armR, so keep that sleeve
	// on the chest. Legs and crinoline remain on the gallery floor.
	return { body, simd_mul( body, neck ), simd_mul( body, shoulder ), body };
}

} // namespace orra
