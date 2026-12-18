#pragma once
#include "Engine/Core/Scene.hpp"
#include "Game/Core/EngineBindings.hpp"
#include "Engine/Core/Resource.hpp"
#include <optional>
#include <algorithm>
#include <cstdint>

namespace orra::physics {
// A matched receiver is identified by the solid placement AND its
// material. pointCm is the world point sampled on that receiver.
// Direction and moment require a resolved witness. A fluid shear
// supplies a direction but not a body contact or a measured torque.
// Water mass and capacity are per square metre of this contact footprint. The
// cavity volume belongs to the remaining solid at the last solved
// pressure. A zero stored mass on a porous support is a valid sample.
// A sealed, absent or exhausted support has no saturation measurement.
struct PoreContent {
	double waterKgM2{}, capacityKgM2{};
	// Local liquid density used for that capacity at the contact.
	double densityKgM3{};
	double fraction() const { return capacityKgM2 > 0. ? std::clamp( waterKgM2 / capacityKgM2, 0., 1. ) : 0.; }
};
// Reports of dry solids have two distinct reference areas. The
// substrate and its original cover are measured per square metre of
// that registered contact. Travelling grains are measured per square
// metre of the entire hydraulic site where they currently reside.
struct SurfaceStock {
	double initialKgM2{}, remainingKgM2{}, areaFraction{};
};
struct GrainLoad {
	double carriedKgM2{}, settledKgM2{};
	// Cross section of spherical grains per bed area. Overlaps count
	// separately. This is an area ratio, not an opacity or coverage.
	double carriedSection{}, settledSection{};
	double totalKgM2() const { return carriedKgM2 + settledKgM2; }
};
struct SurfaceGrains {
	Uuid material{};
	V3 centreCm{};
	double planM2{};
	GrainLoad load{};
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
	std::optional<SurfaceStock> stock;
};
} // namespace orra::physics
