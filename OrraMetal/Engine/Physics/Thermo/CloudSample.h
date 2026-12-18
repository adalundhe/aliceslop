#pragma once
// C++ and Metal quadrature over the measured temperature history of
// a continuous release. The current sample is in the packet. Older
// samples are contiguous, newest first, at offset in the same page.
// Precondition 0 <= lane < lanes and 0 <= ticks <= lanes.
namespace engine::physics::thermo {
// Each solved age of a continuous release has the same duration.
// Allocate adjacent lanes to that age and divide by its actual lane
// count, including when the number of ticks does not divide the SIMD.
struct CloudSample {
	float kelvin, weight;
};
#ifdef __METAL_VERSION__
using PriorTemperatures = const device float*;
#else
using PriorTemperatures = const float*;
#endif
inline CloudSample cloudSample( unsigned lane, unsigned lanes, unsigned ticks, float kelvin,
								PriorTemperatures earlier, unsigned offset ) {
	if ( ticks <= 1u )
		return { kelvin, 1.f };
	const unsigned lag = lane * ticks / lanes;
	const unsigned first = ( lag * lanes + ticks - 1u ) / ticks;
	const unsigned last = ( ( lag + 1u ) * lanes + ticks - 1u ) / ticks;
	const float value = lag ? earlier[offset + lag - 1u] : kelvin;
	return { value, float( lanes ) / float( ticks * ( last - first ) ) };
}
} // namespace engine::physics::thermo
