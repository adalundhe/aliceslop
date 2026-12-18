#pragma once
#include "Game/Physics/District.hpp"
#include "Game/Physics/StreetFace.hpp"
#include "Game/Physics/StreetFilm.hpp"

namespace orra::physics {
// Run only at impact commit, after the swept first-receiver decision.
// Unregistered slabs and side contacts are handled by their usual owners.
template <drainage::GrateReceiver Sink>
std::optional<drainage::GrateReceipt> grateImpact( const District& district, StreetFilm& film, Sink& drains,
												   uint64_t id, const drainage::GrateStrike& p ) {
	const auto* g = district.grate( id );
	if ( !g || !( p.velocityMps.z < 0.f && p.radiusCm > 0.f && simd_length_squared( p.velocityMps ) < 1.e12f ) )
		return {};
	const auto cell = street_film::upperCell( district.staticBounds(), id, p.pointCm, p.normal );
	if ( !cell )
		return {};
	return film.arrive( g->port, cell->centreCm, g->thicknessCm, p, drains );
}
} // namespace orra::physics
