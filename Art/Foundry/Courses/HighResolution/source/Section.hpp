#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
namespace orra::section {
struct Spec {
	float widthMm, heightMm, reliefMm, spacingMm, inclusionMm, toothMm;
	float pitchMmX, pitchMmY;
	uint32_t seed;
};
struct Signal {
	// Three independent dimensionless fields in [0,1]. The Maya material
	// maps pigment through its own colour ramp, height through physical
	// reliefMm and scatter through its own dry roughness range.
	float pigment, height, scatter;
};
} // namespace orra::section
