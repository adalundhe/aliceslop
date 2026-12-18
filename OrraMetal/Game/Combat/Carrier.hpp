#pragma once
#include "Engine/Core/Resource.hpp"
#include "Game/Core/EngineBindings.hpp"
#include "Engine/Core/Scene.hpp"
#include <span>
#include <cmath>

namespace orra::impact {
// Immutable optical provenance of the last, accepted contact only.
// Hit supplies world point, signed normal, local chart, fraction, recipient
// and serial. No separate transfer, renderer timer or mutable association.
struct CarrierSource {
	uint64_t id = 0;
	float radiusCm = 0, areaCm2 = 0;
	Uuid material{};
	V3 velocityMps{}, emittedRGB{};
	bool empty() const noexcept {
		return !id && radiusCm == 0 && areaCm2 == 0 && !material && simd_all( velocityMps == V3{} ) &&
			   simd_all( emittedRGB == V3{} );
	}
	bool valid() const noexcept {
		const float flux = simd_length_squared( emittedRGB );
		return id && material && radiusCm > 0.f && radiusCm <= 1000.f && areaCm2 > 0.f &&
			   std::isfinite( areaCm2 ) && std::isfinite( simd_length_squared( velocityMps ) ) && flux > 0.f &&
			   std::isfinite( flux ) && simd_all( emittedRGB >= 0.f );
	}
};
// Read-only after combat settlement until the next solver call. The renderer
// owns previous displayed positions and cuts. Simulation owns identity and age.
// A live id follows one charged origin into free travel and never changes owner.
// World positions are absolute. Radiance is linear and independent of area.
struct Carrier {
	uint64_t id = 0;
	uint32_t owner = 0;
	V3 worldCm{}, velocityMps{};
	float radiusCm = 0, ageSeconds = 0;
	Uuid material{};
	V3 emittedRGB{};
	float areaCm2 = 0;
	// Duration for which this velocity can reconstruct unpaired history.
	// A launch changes trajectory without resetting the carrier lifetime.
	float trajectoryAgeSeconds = 0;
};
// One terminal optical sample for a visible free flight. World position
// is the centre at the exact end of travel, not the contact patch. Age
// and trajectoryAgeSeconds already include the elapsed fraction. The
// consumer borrows this interval until the next positive solver step.
// No gameplay effect, extra impulse or extrapolation beyond this point.
struct Departure {
	Carrier carrier{};
	float fraction = 0;
	enum class End : uint8_t { Contact, Cover, Expired } end = End::Expired;
};
} // namespace orra::impact
