#pragma once
#include "Game/Runtime/Shared.h"
#include "Engine/Physics/Thermo/LiquidProperties.hpp"
#include "Game/Core/EngineBindings.hpp"
namespace orra::physics::liquids {
struct LiquidSurface {
	uint64_t id;
	V3 lowerCm, upperCm;
	const Profile* profile;
	Properties properties;
};
} // namespace orra::physics::liquids
