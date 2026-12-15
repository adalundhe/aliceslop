#pragma once
#include "Cast.hpp"
#include "Rig.hpp"
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>

namespace orra {
// Only the live campaign supplies a path. Observe the starting pose and
// support, travel and campaign changes, even within one displayed frame.
class Checkpoint {
public:
	Checkpoint() = default;
	explicit Checkpoint( std::string file ) : path( std::move( file ) ) {
		if ( path.empty() )
			throw std::invalid_argument( "Empty campaign checkpoint path" );
	}
	bool enabled() const { return !path.empty(); }

	void step( const Rig& rig, const Cast& cast, const Procession& procession, bool victory = false ) {
		if ( !enabled() )
			return;
		// Procession victories are edges. Retain one until a successful write.
		pending |= victory || cast.dirty();
		if ( !rig.supportedForSave() )
			return;
		grounded = TravelState{ rig.position, rig.yaw };
		if ( pending )
			write( rig, cast, procession );
	}

	// A clean exit saves the newest ledger even during flight. Travel resumes
	// from the previous support, never from an inferred floor below the jump.
	void finish( const Rig& rig, const Cast& cast, const Procession& procession ) {
		if ( !enabled() )
			return;
		if ( rig.supportedForSave() )
			grounded = TravelState{ rig.position, rig.yaw };
		write( rig, cast, procession );
	}

private:
	void write( const Rig& rig, const Cast& cast, const Procession& procession ) {
		if ( !grounded )
			throw std::logic_error( "No supported pose for campaign checkpoint" );
		// Only travel rolls back in flight. Keep effort and injuries together
		// at the exit tick, even if the last support predates a hit.
		const auto recovery = rig.recovery();
		cast.save( path, &procession, grounded, &recovery );
		pending = false;
	}

	std::string path;
	std::optional<TravelState> grounded;
	bool pending = false;
};
} // namespace orra
