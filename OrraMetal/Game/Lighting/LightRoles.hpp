#pragma once
#include "Game/Lighting/Beam.h"
#include "Game/Lighting/FixturePlacement.hpp"
#include "Resources/Generated/LightRole.hpp"

namespace orra::fixture {
constexpr const Resource<resources::LightRole::Data>& design( Role role ) {
	namespace table = resources::LightRole;
	switch ( role ) {
		case Role::Street:
			return table::Street;
		case Role::Threshold:
			return table::Threshold;
		case Role::Beacon:
			return table::Beacon;
		case Role::Passage:
			return table::Passage;
		case Role::Work:
			return table::Work;
		case Role::Warning:
			return table::Warning;
		case Role::Lure:
			return table::Lure;
	}
	throw std::invalid_argument( "Unregistered fixture role" );
}
constexpr Beam beam( Role role ) {
	const auto& d = design( role ).data;
	if ( !( d.fraction >= 0.f && d.fraction <= 1.f &&
			( d.power == 1 || d.power == 2 || d.power == 4 || d.power == 8 ) ) )
		throw std::invalid_argument( "Invalid angular luminous distribution" );
	return { d.fraction, d.power };
}
} // namespace orra::fixture

namespace orra::fixture {
inline V4 direction( const Placement& p ) {
	const auto b = beam( p.role );
	if ( !( std::abs( simd_length_squared( p.axis ) - 1.f ) < .0001f ) )
		throw std::invalid_argument( "Expected a unit fixture direction" );
	return simd_make_float4( p.axis, float( b.power ) + .5f * b.fraction );
}
inline float outgoing( const Placement& p, V3 ray ) {
	return distribution( beam( p.role ), simd_dot( p.axis, ray ) );
}
} // namespace orra::fixture
