#pragma once
#include "Game/Combat/GuardDrive.hpp"
#include "Game/Combat/Damage.hpp"
#include "Game/Characters/Nell/WearerSites.hpp"
#include "Resources/Generated/ReturnLoad.hpp"

namespace orra::combat {
// The local load is a response to one side's accounted work. The
// measured area belongs to the outer fitting. Neither a second impulse
// nor a wound at that fitting's (off-body) coordinates is authorized.
inline impact::Response bearing( const GuardDrive& d, V3 impulseNs ) {
	impact::Response effect{};
	if ( !d.source || !anatomy::carried( d.site.part ) || !d.matches( d.site.part, impulseNs ) ||
		 !( d.share.energyJ > 0 ) )
		return effect;
	const auto& p = d.site.part == anatomy::Carried ? resources::ReturnLoad::Palm.data
													: resources::ReturnLoad::Forearm.data;
	const double normal = d.share.normalNs, slip = d.share.slideNs;
	const double compression = normal * normal / ( normal * normal + slip * slip );
	const double patch = p.spreadCm2 / ( p.spreadCm2 + double( d.share.areaCm2 ) );
	const double effort = d.share.energyJ * ( compression + ( 1 - compression ) * p.slipWeight ) * patch;
	const float dose = float( effort / ( p.workJ + effort ) );
	effect.change = impact::Change::Bruise;
	effect.local = p.shock * dose;
	effect.strain = p.strain * dose;
	effect.stain = p.stain * dose * dose;
	return effect;
}
} // namespace orra::combat
