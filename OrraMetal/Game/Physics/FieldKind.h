#pragma once
#include "Engine/Core/Scene.hpp"
#include "Game/Core/EngineBindings.hpp"
#include <cstdint>

namespace orra::physics {
// Render populations and deposited payloads. A material describes the
// bulk substance. One material can drive several transport regimes.
enum class FieldKind : uint8_t { None, Rain, Condensate, Ash, Soot, Ember, Snow, Sleet, Dust, Spark, Count };
// Time-averaged port area projected on the outlet normal. Does not
// include transient sparks or the same opening in another parcel.
struct Glow {
	V3 centreCm{};
	float kelvin{}, areaM2{};
	uint32_t source{};
};
} // namespace orra::physics
