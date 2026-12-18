#pragma once
#include <bit>
#include <cmath>
#include <cstdint>
#include <limits>
#include <stdexcept>

namespace engine::core {
inline constexpr int SimulationHz = 120;
inline constexpr float SimulationTick = 1.f / SimulationHz;

// Sample spans used by fixed-step observers. Gameplay hands over integer
// ticks. Elapsed-time callers may split an observation and carry fractions
// across deliveries. The owner commits the remainder only after success.
class SimulationSpan {
	static constexpr double divisions = 1'000'000.;
	double units;
	explicit constexpr SimulationSpan( double value ) : units( value ) {}

public:
	struct Samples {
		unsigned ticks;
		double remainder;
	};
	static constexpr SimulationSpan ticks( unsigned count ) {
		if ( count > SimulationHz )
			throw std::invalid_argument( "Simulation sample count exceeds one second" );
		return SimulationSpan( count * divisions );
	}
	static SimulationSpan seconds( double elapsed ) {
		if ( !( elapsed >= 0 && elapsed <= 1 ) )
			throw std::invalid_argument( "Invalid simulation interval" );
		return SimulationSpan( elapsed * SimulationHz * divisions );
	}
	constexpr bool empty() const { return units == 0; }
	// Only remove floating-point error at exact boundaries. Rounding each
	// delivery independently loses a sample after three thirds of a tick.
	Samples split( double remainder ) const {
		if ( !( remainder >= 0 && remainder < divisions ) )
			throw std::invalid_argument( "Invalid simulation fraction" );
		const double sum = units + remainder;
		const double nearest = std::round( sum );
		constexpr double error = 8 * std::numeric_limits<double>::epsilon() * SimulationHz * divisions;
		const double total = std::abs( sum - nearest ) <= error ? nearest : sum;
		const auto count = unsigned( total / divisions );
		return { count, total - count * divisions };
	}
	// A whole or integral fractional sample retains its existing replay key.
	static void hashFraction( double remainder, auto add ) {
		const auto whole = uint32_t( remainder );
		add( whole );
		if ( remainder != whole ) {
			const auto bits = std::bit_cast<uint64_t>( remainder );
			add( uint32_t( bits ) );
			add( uint32_t( bits >> 32 ) );
		}
	}
};
} // namespace engine::core
