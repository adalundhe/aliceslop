#pragma once
#include "Shared.h"
#include "Physics/LiquidProperties.hpp"
namespace orra::physics::liquids {
struct LiquidSurface {
	uint64_t id;
	V3 lowerCm, upperCm;
	const Profile* profile;
	Properties properties;
};
} // namespace orra::physics::liquids
