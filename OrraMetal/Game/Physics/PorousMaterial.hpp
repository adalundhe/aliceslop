#pragma once
#include "Game/Physics/Matter.hpp"
#include "Resources/Generated/Porosity.hpp"

namespace orra::physics::porous {
using Property = resources::Porosity::Data;
using Profile = Resource<Property>;

constexpr bool valid( const Property& d ) {
	return resources::Matter::find( d.substance ) && d.connectedFraction > 0 && d.connectedFraction < 1 &&
		   d.capillaryFraction > 0 && d.capillaryFraction <= d.connectedFraction && d.endKgM2RootS > 0 &&
		   d.endKgM2RootS < 10 && d.sideKgM2RootS > 0 && d.sideKgM2RootS < 10 && d.dryingKgM2SKPa > 0 &&
		   d.dryingKgM2SKPa < 1 && d.fallingFraction > 0 && d.fallingFraction <= 1 && d.drainSeconds > 0 &&
		   d.drainSeconds < 1.e6f;
}
inline constexpr auto profiles = []() {
	std::array<const Profile*, unsigned( Material::Count )> slots{};
	for ( const auto& p : resources::Porosity::all ) {
		if ( !p.uuid || !valid( p.data ) )
			throw std::invalid_argument( "Invalid pore material" );
		auto& slot = slots[resources::Matter::find( p.data.substance )->data.materialSlot];
		if ( slot )
			throw std::invalid_argument( "Multiple pore materials for one substance" );
		slot = &p;
	}
	return slots;
}();
inline constexpr const Profile* profile( Material m ) {
	return m < Material::Count ? profiles[unsigned( m )] : nullptr;
}
// Capacity is expressed as kilograms of reference water per connected
// void volume. Do not reinterpret already retained mass at the next source's density.
inline constexpr double referenceKgM3 = 1000.;
inline double capacityKg( Material m, float volumeM3 ) {
	const auto* p = profile( m );
	return p ? double( volumeM3 ) * referenceKgM3 * p->data.connectedFraction : 0.;
}
} // namespace orra::physics::porous
