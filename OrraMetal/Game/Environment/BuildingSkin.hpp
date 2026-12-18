#pragma once
#include "Game/Environment/Laid.h"
#include "Resources/Generated/Fabric.hpp"
#include <cstdint>
namespace orra::fabrication {
// This immutable sample describes the material in place. All changing
// charge, eroded mass, temperature, contact and wear belong to physics.
struct Layer {
	uint64_t id{};
	Uuid material{};
	resources::Fabric::Data data{};
	float thicknessM{}, ageSeconds{}, damageFraction{};
	uint32_t variation{};
	V2 orientation{};
};
struct Section {
	Layer body, deposit;
};
inline Layer make( Address owner, const Resource<resources::Fabric::Data>& base, float thicknessM, float years,
				   float damage, uint32_t variation, V2 axis ) {
	const uint64_t id = uint64_t( owner.first ) | ( uint64_t( owner.second ) << 32 );
	Layer s{ id, base.uuid, base.data, thicknessM, years * 31557600.f, damage, variation, axis };
	auto& d = s.data;
	const float shift = grain( variation, 0x74a7u ) - .5f;
	const float rough = 1.f + .22f * shift + .28f * damage;
	d.roughnessM *= rough;
	d.manningN *= 1.f + .10f * shift + .14f * damage;
	d.retainedMm *= rough;
	d.connectedFraction = std::min( .99f, d.connectedFraction * ( 1.f + .12f * shift + .12f * damage ) );
	d.capillaryFraction =
		std::min( d.connectedFraction, d.capillaryFraction * ( 1.f + .12f * shift + .07f * damage ) );
	d.sorptivityKgM2RootS *= 1.f + .13f * shift + .19f * damage;
	d.conductivityMps *= 1.f + .25f * shift + .61f * damage;
	d.durabilityJm2 *= 1.f - .72f * damage;
	d.compliancePerPa *= 1.f + .52f * damage;
	d.erosionThresholdPa *= 1.f - .44f * damage;
	d.erodibilityKgM2SPa *= 1.f + .62f * damage;
	return s;
}
inline Section paving( V2 worldCm ) {
	const auto stone = street::course::at( worldCm );
	const auto site = lot( worldCm, stone );
	const auto axis = stone.swap ? V2{ 0, 1 } : V2{ 1, 0 };
	const auto& face = resources::Fabric::all[site.stock];
	auto addr = stone.address;
	if ( site.stock == Pointing || site.stock == Sand )
		addr.second |= 0x20000000u;
	Layer rock =
		make( addr, face, face.data.referenceThicknessM, site.years, site.distress, site.variation, axis );
	rock.data.roughness = std::clamp( rock.data.roughness - .17f * site.polishing, .08f, .99f );
	rock.data.roughnessM *= 1.f - .51f * site.polishing;
	addr.second |= 0x40000000u;
	const auto& dust = resources::Fabric::all[site.fines];
	// The age of loose surface debris is unknown on first visit.
	const Layer loose = make( addr, dust, .001f * site.dustMm, 0.f, 0.f, permute( site.variation + 1u ), axis );
	return { rock, loose };
}
} // namespace orra::fabrication
