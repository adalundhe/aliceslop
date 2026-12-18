#pragma once
#include "Engine/Core/Jobs.hpp"
#include "Engine/Telemetry/Profiler.hpp"
#include "Game/Physics/StreetFilm.hpp"
#include <array>
#include <optional>
#include <stdexcept>

namespace orra::physics {
struct IntegrationJobs {
	template <class Fn> void operator()( size_t count, const Fn& calculate ) const {
		if ( !jobs::parallelForNested( count, 1, calculate ) )
			throw std::runtime_error( "Physics batch stopped before join" );
	}
};

// The simulation thread owns each interval. The previous phase is complete
// only after its last worker has joined. No lane is rebound per tick.
struct StreetJobs : IntegrationJobs {
	using Phase = street_film::JoinPhase;
	inline static constexpr auto names =
		std::array{ "Physics.Street.Setup",	   "Physics.Street.Pressure", "Physics.Street.Flux",
					"Physics.Street.Carriers", "Physics.Street.Exchange", "Physics.Street.Merge" };
	static_assert( names.size() == size_t( Phase::Merge ) );
	mutable std::optional<::engine::telemetry::ProfileScope> interval;
	void filmPhase( Phase phase ) const noexcept {
		if ( phase == Phase::Merge )
			interval.reset();
		else
			interval.emplace( names[size_t( phase )] );
	}
};
} // namespace orra::physics
