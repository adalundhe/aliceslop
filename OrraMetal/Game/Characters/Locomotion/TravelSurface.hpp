#pragma once
#include "Engine/Core/Scene.hpp"
#include "Game/Core/EngineBindings.hpp"
#include <cmath>
#include <cstdint>

namespace orra {

// Rigid contact frame in centimetres. The origin is the centre of the
// near lip (top tread centre on a ladder). +forward enters the structure.
// Contact state holds a value, never a reference into a parcel cache.
struct TravelSurface {
	enum class Form : uint8_t { Cap, Lip, Ladder };
	uint64_t id{};
	Form form{};
	V3 origin{};
	V2 forward{};
	float halfWidth = 0, depth = 0, baseZ = 0, rung = 0;
	// Optional horizontal kick rails, measured from the top edge
	// down and from the face outward. A flush wall has zero offset.
	struct Bracing {
		float projection = 0, high = 130.f, low = 152.f;
		float level( int i ) const { return i ? low : high; }
	} brace{};
	V2 right() const { return { -forward.y, forward.x }; }
	float along( V3 p ) const { return simd_dot( p.xy - origin.xy, forward ); }
	float across( V3 p ) const { return simd_dot( p.xy - origin.xy, right() ); }
	V3 point( float along, float across, float rise = 0 ) const {
		return origin + simd_make_float3( forward * along + right() * across, rise );
	}
	bool valid() const {
		const bool braceable = brace.projection == 0.f ||
							   ( form == Form::Lip && brace.projection > 0.f && brace.projection <= 9.f );
		return braceable && brace.high >= 110.f && brace.high <= 140.f && brace.low >= brace.high + 10.f &&
			   brace.low <= 164.f && id &&
			   std::isfinite( simd_length_squared( origin ) + baseZ + halfWidth + depth + rung ) &&
			   std::abs( simd_length_squared( forward ) - 1.f ) < .00001f && halfWidth > 0 && depth > 0 &&
			   origin.z > baseZ && ( form == Form::Ladder ? rung > 0 : rung == 0 );
	}
};
} // namespace orra
