#pragma once
#include "Scene.hpp"
#include "Resource.hpp"
#include <optional>
#include <algorithm>
#include <cstdint>

namespace orra::physics {
// A matched receiver is identified by the solid placement AND its
// material. pointCm is the world point sampled on that receiver.
// Direction and moment require a resolved witness. A fluid shear
// supplies a direction but not a body contact or a measured torque.
// Both values are per square metre of this contact footprint. The
// cavity volume belongs to the remaining solid at the last solved
// pressure. A zero stored mass on a porous support is a valid sample.
// A sealed, absent or exhausted support has no saturation measurement.
struct PoreContent {
	double waterKgM2{}, capacityKgM2{};
	double fraction() const { return capacityKgM2 > 0. ? std::clamp( waterKgM2 / capacityKgM2, 0., 1. ) : 0.; }
};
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
	std::optional<PoreContent> pore;
};
} // namespace orra::physics
