#pragma once
#include "Resources/Generated/AirColumn.hpp"
#include "OrraVapour.h"
#include <algorithm>
#include <stdexcept>

namespace orra::physics {
inline constexpr const auto& column = resources::AirColumn::Coastal.data;
static_assert( column.pressurePa > 0 && column.dryR > 0 && column.vapourR > column.dryR &&
			   column.referenceC > -100 );
inline constexpr float referenceAirKgM3 = column.pressurePa / ( column.dryR * ( 273.15f + column.referenceC ) );

// Ideal mixture at the authored pressure. Vapour displaces dry air.
// Use the same saturation law as the garment evaporation calculation.
inline float airDensityKgM3( float celsius, float humidity = 0.f ) {
	if ( !( celsius >= -100 && celsius <= 100 && humidity >= 0 && humidity <= 1 ) )
		throw std::invalid_argument( "Invalid air sample" );
	const float steam =
		humidity == 0.f
			? 0.f
			: std::min( column.pressurePa, float( FOrraVapour::SaturationKPa( celsius ) * 1000. * humidity ) );
	return ( ( column.pressurePa - steam ) / column.dryR + steam / column.vapourR ) / ( 273.15f + celsius );
}
} // namespace orra::physics
