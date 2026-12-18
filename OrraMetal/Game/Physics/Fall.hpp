#pragma once
#include "Game/Physics/Matter.hpp"
#include "Resources/Generated/FallField.hpp"
#include "OrraPrecipitation.h"
#include <numbers>

namespace orra::physics::fall {
inline constexpr auto& sample = resources::FallField::Shower.data;
static_assert( sample.minimumRadiusMm > 0 && sample.maximumRadiusMm > sample.minimumRadiusMm &&
			   sample.waterPerSecond > 0 && sample.sideM > 0 && sample.sampleSeconds > 0 &&
			   sample.sampleSeconds <= .04f && sample.pixelMinRadius > 0 && sample.pixelMinRadius <= 1 );
// The CPU follows independent trajectories. One trajectory samples a
// portion of the local optical flux. That importance weight never changes
// the inertia of a real drop or the rate at which clothing absorbs water.
inline constexpr double meanMassKg() {
	constexpr double a = .001 * sample.minimumRadiusMm, b = .001 * sample.maximumRadiusMm;
	const double meanCube = ( a + b ) * ( a * a + b * b ) * .25;
	return 4. * std::numbers::pi / 3. * meanCube * substance( Material::Water ).densityKgM3;
}
inline constexpr float multiplicity = float( FOrraPrecipitation::LiquidKgM2S( 1.f ) * sample.sideM *
											 sample.sideM / ( sample.waterPerSecond * meanMassKg() ) );
static_assert( multiplicity >= 1 && multiplicity < 4096 );
} // namespace orra::physics::fall
