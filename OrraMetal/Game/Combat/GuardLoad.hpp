#pragma once
#include "Game/Combat/GuardImpact.hpp"
#include "Game/Graphs/Generated/GuardLoad.hpp"
#include "Game/Characters/Nell/NellParts.hpp"
#include "Resources/Generated/GuardResponse.hpp"
#include <stdexcept>

namespace orra::combat {
// Use the state at acceptance. Do not charge a second burst counter or
// alter the already committed impulse, even when the stance gives way.
struct GuardSupport {
	float massKg, arm, legs, form, burst, integrity;
	bool planted;
};
using GuardProfile = resources::GuardResponse::Data;
inline constexpr auto& plantedGuard = resources::GuardResponse::Planted;
constexpr bool validGuardProfile( const GuardProfile& d ) {
	return d.limitMps > 0 && d.limitMps < 100 && d.reserveFloor >= 0 && d.reserveFloor < 1 &&
		   d.formFloor >= 0 && d.formFloor < 1 && d.effortScale > 0 && d.effortScale <= 1;
}
static_assert( validGuardProfile( plantedGuard.data ) );

inline GuardImpact guardLoad( GuardImpact q, GuardSupport s,
							  const Resource<GuardProfile>& profile = plantedGuard ) {
	if ( !q.serial )
		return {};
	const auto& d = profile.data;
	const float impulse = simd_length( q.impulseNs );
	if ( !( q.fraction >= 0.f && q.fraction <= 1.f ) || !anatomy::carried( q.site ) ||
		 !( impulse > 0 && std::isfinite( impulse ) ) || !std::isfinite( simd_length_squared( q.pointCm ) ) ||
		 !( s.massKg >= .01f && s.massKg <= 1.e6f ) || !validGuardProfile( d ) )
		throw std::invalid_argument( "Invalid guard support" );
	for ( float v : { s.arm, s.legs, s.form, s.burst, s.integrity } )
		if ( !( v >= 0 && v <= 1 ) )
			throw std::invalid_argument( "Invalid support reserve" );
	const auto result =
		graph::GuardLoad::evaluate( { impulse, s.massKg, s.arm, s.legs, s.form, s.burst, s.integrity, s.planted,
									  d.limitMps, d.reserveFloor, d.formFloor } );
	q.load = result.load;
	q.broken = result.broken;
	return q;
}
} // namespace orra::combat
