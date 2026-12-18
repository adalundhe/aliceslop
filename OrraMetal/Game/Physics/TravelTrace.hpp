#pragma once
#include "Engine/Physics/Rigid/Types.hpp"
#include "Game/Core/EngineBindings.hpp"
#include <array>
#include <cstdint>
#include <span>

namespace orra::physics::travel {
// The witness is a line on the resolved cylinder against a fixed plane.
// No fitted anatomy, fabric, work share or contact patch is resolved here.
struct Plane {
	V3 lowCm{}, highCm{}, normal{};
	int x{}, y{}, lod{};
	uint32_t raw = UINT32_MAX;
	float radiusCm{}, heightCm{};
	Material material{};
	explicit operator bool() const { return raw != UINT32_MAX; }
};
struct Stop {
	Plane face{};
	uint64_t surface{};
	V3 centreCm{}, axisPointCm{};
	float zMinCm{}, zMaxCm{};
	V3 supportMps{}, relativeBeforeMps{}, relativeAfterMps{};
	double axisFraction{}, massKg{}, normalNs{}, removedJ{};
	// At a zero fraction an independent contact history is required.
	bool beganApart() const { return axisFraction > 0.; }
};
struct Stops {
	std::array<Stop, 2> axes{};
	uint32_t count{};
	uint64_t interval{};
	std::span<const Stop> rows() const { return { axes.data(), count }; }
};
} // namespace orra::physics::travel
