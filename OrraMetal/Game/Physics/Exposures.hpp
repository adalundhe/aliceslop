#pragma once
#include "Game/Physics/CarrierHistory.hpp"
#include "Engine/Core/SimulationTime.hpp"
#include "Game/Core/EngineBindings.hpp"

namespace orra::physics::field {
// A departure is an instantaneous fact from the last positive simulation
// interval. Visibility during the preceding portion of the shutter is a
// rendering question. This value cannot write back to the moving owner.
// Retain a tail only until the next interval consumes its last light.
class Exposures {
	static constexpr unsigned maxCount = CarrierHistory::capacity;
	struct Tail {
		impact::Departure at;
		float lag;
	};
	std::array<Tail, maxCount> tails{};
	std::array<impact::Carrier, maxCount> images{};
	std::array<float, maxCount> lag{};
	unsigned pending{}, active{};
	static bool same( const impact::Carrier& a, const impact::Carrier& b ) {
		return a.id == b.id && a.owner == b.owner;
	}
	static constexpr float shutter = fall::sample.sampleSeconds;

public:
	void clear() { pending = active = 0; }
	void set( std::span<const impact::Carrier> current, std::span<const impact::Departure> ended ) {
		validate( current, ended );
		unsigned n = 0;
		for ( unsigned i = 0; i < pending; ++i ) {
			Tail a = tails[i];
			a.lag += SimulationTick;
			if ( a.lag < shutter )
				tails[n++] = a;
		}
		for ( const auto& e : ended ) {
			float delay = ( 1.f - e.fraction ) * SimulationTick;
			if ( delay < shutter && e.carrier.trajectoryAgeSeconds > 0.f )
				tails[n++] = { e, delay };
		}
		active = unsigned( current.size() );
		pending = n;
		std::copy( current.begin(), current.end(), images.begin() );
		std::fill_n( lag.begin(), active, 0.f );
		for ( unsigned i = 0; i < pending; ++i ) {
			images[active + i] = tails[i].at.carrier;
			lag[active + i] = tails[i].lag;
		}
	}
	std::span<const impact::Carrier> lights() const { return { images.data(), active + pending }; }
	// Apply the visible interval once for illumination as for direct sight.
	float exposedAreaCm2( unsigned i ) const {
		if ( i >= active + pending )
			throw std::out_of_range( "Emitter index" );
		const auto& source = images[i];
		const float share = i < active ? 1.f : CarrierHistory::visibleSeconds( source, lag[i] ) / shutter;
		return source.areaCm2 * share;
	}
	unsigned count() const { return pending; }
	const impact::Departure* departure( unsigned i ) const {
		return i >= active && i < active + pending ? &tails[i - active].at : nullptr;
	}
	unsigned write( CarrierHistory& history, const Observer& eye, std::span<FieldBatch> rows ) const {
		return history.write( lights(), eye, rows, { lag.data(), active + pending }, active );
	}

private:
	void validate( std::span<const impact::Carrier> current, std::span<const impact::Departure> ended ) const {
		if ( current.size() > maxCount || ended.size() > maxCount )
			throw std::length_error( "Too many physical emitters" );
		std::array<const impact::Carrier*, maxCount> seen;
		unsigned n = 0;
		auto unique = [&]( const impact::Carrier& c ) {
			if ( !c.id || !c.owner )
				throw std::invalid_argument( "No emitting identity" );
			for ( unsigned i = 0; i < n; ++i )
				if ( same( c, *seen[i] ) )
					throw std::invalid_argument( "Active and departed twice" );
			if ( n >= maxCount )
				throw std::length_error( "Overlapping emission windows" );
			seen[n++] = &c;
		};
		for ( const auto& c : current )
			unique( c );
		for ( unsigned i = 0; i < pending; ++i )
			if ( tails[i].lag + SimulationTick < shutter )
				unique( tails[i].at.carrier );
		float last = 0;
		for ( const auto& e : ended ) {
			if ( !( e.fraction >= last && e.fraction <= 1.f ) ||
				 unsigned( e.end ) > unsigned( impact::Departure::End::Expired ) )
				throw std::invalid_argument( "Unordered emission exits" );
			last = e.fraction;
			unique( e.carrier );
		}
	}
};
} // namespace orra::physics::field
