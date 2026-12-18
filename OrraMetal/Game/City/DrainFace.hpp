#pragma once
#include "Engine/Core/Scene.hpp"
#include "Game/Core/EngineBindings.hpp"
#include "Resources/Generated/StreetGrate.hpp"

namespace orra::street_grate {
using Profile = Resource<resources::StreetGrate::Data>;
// Position relative to the atmospheric vent. Axis is the direction of
// the casting's long edge in the same world XY frame. Both banks share
// the same sump. No dimensions are inferred from the air opening.
struct Face {
	const Profile* base{};
	V2 centreOffsetCm{}, axis{ 1, 0 };
	explicit operator bool() const { return base != nullptr; }
};
} // namespace orra::street_grate
