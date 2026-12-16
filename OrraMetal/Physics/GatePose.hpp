#pragma once
namespace orra::physics::drainage {
// angleRad is a right-handed rotation about the surveyed hinge.
// Other fields use the fixed city datum in cm and actual accepted m³/s.
struct GatePose {
	bool valid{};
	float angleRad{}, rateRadS{}, chamberCm{}, tailCm{}, flowM3s{};
};
} // namespace orra::physics::drainage
