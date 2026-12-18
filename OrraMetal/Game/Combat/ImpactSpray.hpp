#pragma once
#include "Game/Combat/ContactEvents.hpp"
#include "Game/City/Exposure.hpp"
#include "Game/Characters/Nell/NellParts.hpp"
#include "OrraMoisture.h"

namespace orra::impact {
// Consume a committed water event once, before the normal air, rain,
// capillary transport and evaporation step. Supply and capacities are kg.
// No elapsed simulated rain or second integration is needed for a splash.
inline float wetNell( const Event& e, weather::Coating& skin, FOrraMoisture& dress ) {
	const auto& h = e.hit;
	const auto& t = e.response.transfer;
	if ( h.recipient != nell || h.shape.object != Object::Water || !e.response.effective() || !t.moving() )
		return 0;
	const unsigned site = h.site.part;
	const bool shielded = anatomy::carried( site );
	const bool lower = anatomy::legSide( site ) >= 0;
	const bool foot = site == anatomy::FootL || site == anatomy::FootR;
	// Cap the retained fraction. Most of the flowing mass moves on to
	// the deck. Absolute cloth load is independent of the frame rate.
	const float spread = unit( sqrtf( t.areaCm2 ) / 26.f );
	const float moving = rise( ( t.normalNs + .31f * t.slideNs ) * .063f );
	const float film = ( .19f + .77f * spread ) * moving * ( shielded ? .37f : 1.f );
	const float available = std::min( .063f * h.shape.massKg, .84f * film );
	skin.water = unionOf( skin.water, film * ( lower ? .22f : 1.f ) );
	skin.drops = unionOf( skin.drops, film * ( foot ? .19f : 1.f ) );
	skin.bootWater = unionOf( skin.bootWater, film * ( lower ? 1.f : .41f ) );
	skin.sediment *= 1.f - .28f * film;
	const int first = foot || site == anatomy::CalfL || site == anatomy::CalfR ? 3
					  : lower												   ? 2
					  : site == anatomy::Pelvis || site == anatomy::Lumbar	   ? 1
																			   : 0;
	return float( dress.Deposit( first, available ).RetainedKg() );
}
} // namespace orra::impact
