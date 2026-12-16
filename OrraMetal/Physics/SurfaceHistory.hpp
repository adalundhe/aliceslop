#pragma once
#include "Scene.hpp"
#include "Resource.hpp"
#include <optional>
#include <cstdint>

namespace orra::physics {
// A matched receiver is identified by the solid placement AND its
// material. pointCm is the world point sampled on that receiver.
// Direction and moment require a resolved witness. A fluid shear
// supplies a direction but not a body contact or a measured torque.
struct SurfaceHistory {
	uint64_t layer{};
	Uuid material{};
	V3 pointCm{};
	std::optional<V3> tangent;
	double shearJm2{}, peakPa{}, lossM{}, cycles{}, saturation{};
	std::optional<V3> momentNm;
	// Additional routing information only when provided by the contact owner.
	struct Address {
		uint64_t feature{}, contact{}, recipient{};
		unsigned side{};
	};
	std::optional<Address> witness;
	double damage{}, detachedKgM2{};
};
} // namespace orra::physics
