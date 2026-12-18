#pragma once
#include "Engine/Physics/Rigid/Types.hpp"
#include "Game/Core/EngineBindings.hpp"
#include "Game/Physics/Air.hpp"
#include "Resources/Generated/Matter.hpp"
#include <algorithm>
#include <stdexcept>

namespace orra::physics {
using Substance = resources::Matter::Data;
using MatterResource = Resource<Substance>;
// Numeric slots are a compact optical ABI. UUIDs identify resources in
// content and saved data. Source file ordering never chooses a material.
inline constexpr auto matterBySlot = []() {
	std::array<const MatterResource*, unsigned( Material::Count )> slots{};
	static_assert( resources::Matter::all.size() + 1 == slots.size() );
	for ( const auto& record : resources::Matter::all ) {
		const auto& d = record.data;
		if ( !record.uuid || !d.materialSlot || d.materialSlot >= slots.size() || slots[d.materialSlot] ||
			 !( d.densityKgM3 > 0 && d.densityKgM3 <= 1.e5f && d.friction >= 0 && d.friction <= 16.f &&
				d.restitution >= 0 && d.restitution <= 1.f && d.dragCoefficient >= 0 &&
				d.dragCoefficient <= 100.f && d.shearKPa >= 0 && d.separationJm2 >= 0 &&
				( d.shearKPa > 0 ) == ( d.separationJm2 > 0 ) ) )
			throw std::invalid_argument( "Invalid physics material resource" );
		slots[d.materialSlot] = &record;
	}
	return slots;
}();
inline constexpr const MatterResource& matterResource( Material m ) {
	if ( m == Material::None || m >= Material::Count )
		throw std::invalid_argument( "Undefined substance" );
	return *matterBySlot[unsigned( m )];
}
inline constexpr const Substance& substance( Material m ) {
	return matterResource( m ).data;
}
inline constexpr bool translucent( Material m ) {
	using enum Material;
	return m == Blood || m == Oil || m == Spray || m == Water || m == Dust || m == Smoke || m == Glass ||
		   m == Snow || m == Sleet;
}
inline constexpr bool liquid( Material m ) {
	using enum Material;
	return m == Blood || m == Oil || m == Spray || m == Water;
}
inline constexpr bool cloud( Material m ) {
	return m == Material::Dust || m == Material::Smoke;
}
inline float sphereKg( float radiusCm, float densityKgM3 ) {
	return ( 4.188790205e-6f * radiusCm ) * radiusCm * radiusCm * densityKgM3;
}
} // namespace orra::physics
