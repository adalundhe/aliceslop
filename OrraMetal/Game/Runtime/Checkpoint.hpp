#pragma once
#include "Game/Enemies/Cast.hpp"
#include "Engine/Core/Jobs.hpp"
#include "Game/Core/EngineBindings.hpp"
#include "Game/Characters/Nell/Rig.hpp"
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
	using Journal = ::engine::persistence::frontier::AtomicSaveJournalConfig;
	explicit Checkpoint( std::string file, Journal config = {} ) : path( std::move( file ) ), io( config ) {
		if ( path.empty() )
			throw std::invalid_argument( "Empty campaign checkpoint path" );
	}
	bool enabled() const { return !path.empty(); }
	bool needsService() const { return inFlight ? inFlight->done() : pending; }

	void step( const Rig& rig, const Cast& cast, const Procession& procession, bool victory = false ) {
		if ( !enabled() )
			return;
		// Procession victories are edges. Retain one until a successful write.
		pending |= victory || cast.dirty();
		if ( inFlight && inFlight->done() )
			flush();
		if ( !rig.supportedForSave() )
			return;
		grounded = TravelState{ rig.position, rig.yaw };
		if ( pending )
			write( rig, cast, procession );
	}

	// Non-blocking campaign checkpoint for live 120 Hz play: serializes only the
	// compact ~60 KB ORCP payload on the simulation thread (zero mesh copy) and
	// dispatches atomic temp-file + fsync + rename onto the dedicated async I/O lane.
	template <class Proc>
	void stepAsync( const Rig& rig, const Cast& cast, const Proc& procession, bool victory = false ) {
		if ( !enabled() )
			return;
		pending |= victory || cast.dirty();
		if ( inFlight && inFlight->done() )
			flush();
		if ( !rig.supportedForSave() )
			return;
		grounded = TravelState{ rig.position, rig.yaw };
		if ( !pending )
			return;
		if ( inFlight )
			return; // coalesce until the previous async fsync finishes
		const auto recovery = rig.recovery();
		auto payload = cast.serializeProgress( path, &procession, *grounded, &recovery );
		inFlight =
			jobs::globalScheduler().submitIO( [file = path, payload = std::move( payload ), config = io] {
				using namespace ::engine::persistence::frontier;
				publishAtomicFile( file, payload, FileDisposition::Replace, config );
			} );
		// Consume only the submitted snapshot. Later changes remain dirty, and
		// a failed completion always re-arms the pending edge before propagating.
		cast.markSaved();
		pending = false;
	}

	void flush() {
		if ( auto task = std::exchange( inFlight, {} ) ) {
			try {
				jobs::globalScheduler().wait( task );
			} catch ( ... ) {
				pending = true;
				throw;
			}
		}
	}

	// A clean exit saves the newest ledger even during flight. Travel resumes
	// from the previous support, never from an inferred floor below the jump.
	void finish( const Rig& rig, const Cast& cast, const Procession& procession ) {
		if ( !enabled() )
			return;
		flush();
		if ( rig.supportedForSave() )
			grounded = TravelState{ rig.position, rig.yaw };
		write( rig, cast, procession );
	}

private:
	void write( const Rig& rig, const Cast& cast, const Procession& procession ) {
		if ( !grounded )
			throw std::logic_error( "No supported pose for campaign checkpoint" );
		flush();
		// Only travel rolls back in flight. Keep effort and injuries together
		// at the exit tick, even if the last support predates a hit.
		const auto recovery = rig.recovery();
		cast.save( path, &procession, grounded, &recovery, io );
		pending = false;
	}

	std::string path;
	Journal io;
	std::optional<TravelState> grounded;
	bool pending = false;
	jobs::JobHandle inFlight;
};
} // namespace orra
