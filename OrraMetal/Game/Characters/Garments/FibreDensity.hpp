#pragma once
#include <algorithm>
#include <cmath>

namespace orra {
// Thin half of each remaining population at a time. For every departing
// sibling, add its optical weight to the retained one. Keep the full dye
// and physical radius of each individual in close views.
struct FibreDensity {
	float width[8]{ 1, 1, 1, 1, 1, 1, 1, 1 };
	unsigned stage = 0;
	explicit FibreDensity( float lod ) {
		float phase = std::clamp( lod, 0.f, 1.f ) * 4.f;
		stage = unsigned( phase );
		float gain = 1.f;
		for ( unsigned i = 0; i < 4; ++i ) {
			const float u = std::clamp( phase - float( i ), 0.f, 1.f );
			const float transfer = u * u * ( 3.f - 2.f * u );
			width[4 + i] = gain * ( 1.f - transfer );
			gain *= 1.f + transfer;
			if ( i == 1 )
				width[2] = gain;
		}
		width[3] = gain;
	}
};
} // namespace orra
