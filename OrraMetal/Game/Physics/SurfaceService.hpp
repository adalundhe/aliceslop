#pragma once
#include "Game/Physics/FieldKind.h"
#include "Engine/Physics/Rigid/Types.hpp"
#include "Game/Core/EngineBindings.hpp"

namespace orra::physics::surface {
// Lifetime receipts. An incidence is not a distinct carrier, a new
// address, a stored quantity or a visible disk. Phases can deflect
// and offer the same unretained kilograms again.
struct Service {
	struct Count {
		uint64_t hits{}, captured{};
		double offeredKg{}, takenKg{}, offeredJ{}, takenJ{};
	};
	Count all{};
	std::array<Count, unsigned( FieldKind::Count )> phases{};
	std::array<Count, unsigned( Material::Count )> finishes{};
	uint64_t merged{}, partial{}, nonsticking{}, saturated{}, noFamily{}, noTarget{}, invalid{};
	uint64_t storage{}, workStorage{}, town{}, linked{}, released{};
	double blockedKg{}, blockedJ{};
};
} // namespace orra::physics::surface
