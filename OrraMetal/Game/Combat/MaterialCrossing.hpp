#pragma once
#include "Engine/Core/Scene.hpp"
#include "Game/Core/EngineBindings.hpp"
#include <cstdint>
namespace orra::combat {
struct VertexMotion {
	V3 from{}, to{};
};
// Relative coordinates keep small differences out of the large world
// origin. The first moment stays on exactly the material that was hit.
struct MaterialCrossing {
	VertexMotion relative{};
	V3 earlier{}, inward{}, bindCm{};
	uint32_t targetCorner = UINT32_MAX;
	uint8_t site = UINT8_MAX;
	bool valid() const { return targetCorner != UINT32_MAX; }
};
} // namespace orra::combat
