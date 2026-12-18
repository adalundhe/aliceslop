#pragma once
#include <simd/simd.h>
#include <algorithm>
#include <cmath>

namespace engine::physics::frontier {
// Signed distance error in metres, COMPLIANCE / h² and inverse kilograms.
// Preserve the multiplier within a substep. A slack seam can release a
// previous tensile load, but it cannot push either endpoint apart.
struct XpbdDistance {
	enum class Mode { Bilateral, Tension };

	static float multiplier( float gapM, float inverseKg, float scaledCompliance,
							 float* history, Mode mode = Mode::Bilateral ) noexcept {
		if ( inverseKg <= 0.f || !std::isfinite( scaledCompliance ) ) {
			if ( history )
				*history = 0.f;
			return 0.f;
		}
		const float old = history ? *history : 0.f;
		const float delta = ( -gapM - scaledCompliance * old ) / ( inverseKg + scaledCompliance );
		float next = old + delta;
		if ( mode == Mode::Tension )
			next = std::min( 0.f, next );
		if ( history )
			*history = next;
		return mode == Mode::Tension ? next - old : delta;
	}
	// Both ordinary particles and articulated supports use this gradient
	// and the same mass split. The caller supplies the measured norm used
	// for its constitutive law, damage and changing rest metric.
	struct Correction {
		simd_float3 first{}, second{};
	};
	static Correction project( simd_float3 span, float lengthM, float targetM, float a, float b,
							   float scaledCompliance, float* history, Mode mode = Mode::Bilateral ) noexcept {
		if ( lengthM <= 1.e-8f || a + b <= 0.f )
			return {};
		const float dl = multiplier( lengthM - targetM, a + b, scaledCompliance, history, mode );
		const simd_float3 axis = span * ( 1.f / lengthM );
		return { axis * ( -a * dl ), axis * ( b * dl ) };
	}
};
} // namespace engine::physics::frontier
