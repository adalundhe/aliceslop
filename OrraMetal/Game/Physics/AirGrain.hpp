#pragma once
#include "Game/Physics/FieldKind.h"
#include "Resources/Generated/AirGrain.hpp"
#include <array>
#include <stdexcept>

namespace orra::physics {
using Grain = resources::AirGrain::Data;
using GrainResource = Resource<Grain>;
inline constexpr auto grainSlots = [] {
	std::array<const GrainResource*, unsigned( FieldKind::Count )> table{};
	static_assert( resources::AirGrain::all.size() + 1 == table.size() );
	for ( const auto& r : resources::AirGrain::all ) {
		const auto& v = r.data;
		if ( !r.uuid || v.kind == 0 || v.kind >= table.size() || table[v.kind] ||
			 !( v.densityKgM3 > 0 && v.densityKgM3 < 1.e5f && v.heatJkgK > 0.f && v.heatJkgK <= 1.e5f &&
				v.hotK >= 0 && v.hotK <= 5000 && v.extinctionM2Kg >= 0.f && v.extinctionM2Kg < 1.e6f &&
				v.emissivity > 0.f && v.emissivity <= 1.f && v.drag > 0.f && v.drag <= 16.f &&
				v.entrainment >= 0 && v.entrainment <= 1.f && v.lifeSeconds >= 0 && v.lifeSeconds <= 180 &&
				v.minMm > 0.f && v.minMm <= v.maxMm && v.maxMm < 100.f ) )
			throw std::invalid_argument( "Invalid airborne matter" );
		table[v.kind] = &r;
	}
	return table;
}();
inline constexpr const GrainResource& grainResource( FieldKind kind ) {
	if ( kind == FieldKind::None || kind >= FieldKind::Count )
		throw std::invalid_argument( "Unknown airborne matter" );
	return *grainSlots[unsigned( kind )];
}
inline constexpr const Grain& grain( FieldKind kind ) {
	return grainResource( kind ).data;
}
static_assert( grain( FieldKind::Ember ).hotK > 0 && grain( FieldKind::Soot ).extinctionM2Kg > 0 );
} // namespace orra::physics
