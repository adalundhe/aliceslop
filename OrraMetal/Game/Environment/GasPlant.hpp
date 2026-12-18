#pragma once
#include "Game/City/WorldVariation.hpp"
#include "Game/Lighting/FixturePlacement.hpp"
#include "Resources/Generated/Fittings.hpp"
namespace orra::gas {
// The fitter and gas inspector read the same physical head at both LODs.
// Missing trim and high deposits are evidence of overdue maintenance.
// They do not imply a broken window or a missing light source.
inline bool serviceable( const fixture::Source& source, const fixture::Placement& site ) {
	if ( source.uuid != resources::Fixture::WindsorMantle.uuid ||
		 ( site.role != fixture::Role::Street && site.role != fixture::Role::Threshold ) )
		return false;
	auto key =
		Variation::at( resources::Fittings::LampNear.uuid, StaticTile::source.data.seed, site.owner, site.key );
	const auto signs = environment::Upkeep::existing( key );
	return signs.lost != 0 || signs.deposit > .86f || site.role == fixture::Role::Threshold;
}
} // namespace orra::gas
