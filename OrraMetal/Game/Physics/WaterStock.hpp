#pragma once
#include <algorithm>
#include <cstdint>

namespace orra::physics::water {
// First connected lateral spill, in metres above this hydraulic bed.
// Street benches and the receiving shelf have independent inventories.
struct Rim {
	uint64_t reach{};
	double spillM{};
};
struct Stock {
	double liquidM3{}, occupiedM3{}, areaM2{}, capacityM3{};
	// Total freeboard and surcharge. The condition for lateral
	// discharge is evaluated at the surveyed mouth independently.
	double freeM3{}, excessM3{}, spillM{}, rainM3{}, runoffM3{};
	double rejectedM3{}, rejectedRainM3{}, rejectedArrivalM3{};
	double spilledM3{}, withdrawnM3{};
	bool authored{};
};
// Both coordinates describe the same stock. Near the bed preserve
// tiny refills directly. Near the nominal stage preserve small changes
// against rest, rather than subtracting two nearly equal reservoirs.
struct Stored {
	double liquidM3{}, departureM3{}, solidM3{}, correctionM3{};
	// Preserve a small refill while a much larger, unrelated wet
	// column still dominates the chart. Knuth TwoSum, with its low
	// word accumulated until the next direct inventory measurement.
	void accrue( double quantity ) {
		const double sum = liquidM3 + quantity;
		const double taken = sum - liquidM3;
		correctionM3 += ( liquidM3 - ( sum - taken ) ) + ( quantity - taken );
		liquidM3 = sum;
	}
	double volume() const { return liquidM3 + correctionM3; }
	void add( double quantity ) {
		accrue( quantity );
		departureM3 += quantity;
	}
	void measure( double wetM, double departureM, double solidM, double planM2 ) {
		accrue( wetM * planM2 );
		departureM3 += departureM * planM2;
		solidM3 += solidM * planM2;
	}
};
struct Pool {
	Stored held{};
	int skySite = -1;
	double rimM{}, rejectedRainM3{}, rejectedArrivalM3{}, spilledM3{}, withdrawnM3{};
};
} // namespace orra::physics::water
