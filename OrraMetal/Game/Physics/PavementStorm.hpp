#pragma once
#include "Game/Physics/LiquidFlux.hpp"
#include "Game/Physics/RainTemperature.hpp"
#include <cstdint>
#include <vector>

namespace orra::physics::pavement::storm {
// Weather dates are in game ticks. Only the accumulated mass of a natural
// front follows the authored weather clock. Never stretch a drop trajectory,
// the hydraulic solve, a service meter or an impulse.
enum class Clock : uint8_t { Physical, Forecast };
inline constexpr double scale = FOrraPrecipitation::Profile.data.weatherSecondsPerSecond;
inline constexpr uint64_t cycle = uint64_t( weather::Sky::loopSeconds ) * SimulationHz;

// Integrate an exposed horizontal square metre before cutting by the measured
// shelter and grate masks. No inherited rain on a trial or a clear start.
// This is a cold boundary estimate. It does not replay momentum, create a
// charge on the live sewer, or manufacture contact events before publication.
struct Dose {
	double rainM{}, evaporatedM{}, heldM{}, contactSeconds{}, airHeat{}, humidityMass{};
	double kelvin( double pressurePa ) const {
		if ( !( heldM > 0 ) )
			throw std::logic_error( "Dry exposure has no liquid temperature" );
		return rainfall::temperature( airHeat / heldM, std::clamp( humidityMass / heldM, 0., 1. ), pressurePa )
			.kelvin;
	}
};

struct Account {
	double rainM3{}, bypassM3{}, vaporM3{}, excessM3{}, initialM3{};
	double errorM3() const { return rainM3 - ( bypassM3 + vaporM3 + excessM3 + initialM3 ); }
};

class Window {
	struct Segment {
		weather::Sky sky;
		double rainSeconds, elapsedSeconds;
	};
	std::vector<Segment> past;
	V3 gravity;
	float drying;

public:
	const Clock clock;
	explicit Window( uint64_t date, bool trial, V3 g, float dry, int stride = SimulationHz / 2 )
		: gravity( g ), drying( dry ), clock( trial ? Clock::Physical : Clock::Forecast ) {
		if ( stride < 1 || stride > SimulationHz ||
			 !( simd_length_squared( g ) <= 10000 && dry >= 0 && dry <= 1000 ) )
			throw std::invalid_argument( "Invalid street weather reconstruction" );
		if ( trial )
			return;
		const uint64_t start = date - date % cycle;
		past.reserve( ( date - start + stride - 1 ) / stride );
		for ( uint64_t i = start; i < date; ) {
			auto ticks = std::min<uint64_t>( date - i, stride );
			// Average the two central dates on an even-length bin by
			// alternating the half-tick roundoff. No future sky sample.
			auto mid = i + ( ticks - 1 + ( ( i - start ) / stride % 2 ) ) / 2;
			past.push_back( { weather::Sky::at( mid ), double( ticks ) * scale / SimulationHz,
							  double( ticks ) / SimulationHz } );
			i += ticks;
		}
	}
	double normal() const { return std::max( 0.f, -gravity.z ); }
	Dose at( V2 worldCm ) const {
		if ( !std::isfinite( simd_length_squared( worldCm ) ) )
			throw std::invalid_argument( "Invalid catchment location" );
		Dose q;
		for ( const auto& step : past ) {
			const auto air = step.sky.outside( { worldCm.x, worldCm.y, 0 } );
			if ( !( air.liquid() > 0 || q.heldM > 0 ) )
				continue;
			const auto water = surface_flux::supply( air.liquid(), air.airC, air.relativeHumidity, air.windMps,
													 gravity, drying );
			// Match StreetFilm::setWeather. The forecast compresses incoming
			// rain only. Wicking and loss to air use elapsed physical time.
			const double wet = water.rainMps * step.rainSeconds;
			const double available = q.heldM + wet;
			if ( !( available > 0 ) )
				continue;
			const double vapor = std::min( available, water.dryMps * step.elapsedSeconds );
			q.rainM += wet;
			q.evaporatedM += vapor;
			q.heldM = available - vapor;
			const double kept = q.heldM / available;
			q.airHeat = kept * ( q.airHeat + wet * air.airC );
			q.humidityMass = kept * ( q.humidityMass + wet * air.relativeHumidity );
			q.contactSeconds = q.heldM > 0 ? q.contactSeconds + step.elapsedSeconds : 0.;
		}
		return q;
	}
};
} // namespace orra::physics::pavement::storm
