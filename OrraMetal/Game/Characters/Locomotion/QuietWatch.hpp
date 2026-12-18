#pragma once
#include "Engine/Character/CharacterControllerOrchestrator.hpp"
#include "Engine/Core/Diagnostics/ModuleAdoptionAndPlatform.h"
#include "Engine/Core/SimulationTime.hpp"
#include "Game/Core/EngineBindings.hpp"
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <iterator>

namespace orra::gesture {
// One fixed-step scheduler for optional actions in Listening, delegated to
// Engine's CalmRestBeatScheduler with Nell's authored beat table. Responding
// to the city, breathing and the independent facial take run outside this clock.
struct QuietWatch {
	enum class Action { Sound, Search, Brush, Inspect, Doubt, Breath };
	struct Beat {
		Action action;
		float length, side, amplitude;
		// Quiet time follows the gesture. These are acting choices in
		// seconds. They do not stretch the neck, breath or eye curves.
		float hold;
	};
	static constexpr Beat beats[] = {
		{ Action::Brush, 4.16f, -1, 1, 17.6f },		{ Action::Sound, 3.18f, 1, .93f, 22.8f },
		{ Action::Search, 3.71f, -1, .90f, 15.3f }, { Action::Inspect, 4.84f, 1, 1, 26.5f },
		{ Action::Doubt, 3.22f, -1, .78f, 18.1f },	{ Action::Breath, 5.03f, 1, .84f, 12.7f },
		{ Action::Search, 3.92f, 1, .75f, 24.6f },	{ Action::Sound, 4.27f, -1, 1.f, 20.4f },
		{ Action::Inspect, 5.91f, 1, .87f, 14.5f }, { Action::Breath, 4.46f, -1, .95f, 16.3f },
		{ Action::Doubt, 4.41f, 1, 1.f, 21.2f },	{ Action::Brush, 5.57f, -1, 1.f, 23.7f },
		{ Action::Sound, 3.82f, 1, .72f, 19.5f },	{ Action::Breath, 5.78f, -1, .58f, 15.1f } };
	// Only uninterrupted idle time can start a spontaneous gesture.
	// Her regular Listening performance, including blinks, keeps time.
	static constexpr unsigned pauses( float seconds ) { return unsigned( seconds / SimulationTick + .5f ); }
	static constexpr float firstPause = 6.9f;
	static constexpr float blendInSec = .42f;
	static constexpr float baseInterruptDecaySec = .34f;

	static constexpr std::array<::engine::character::CalmRestBeatSpec, std::size( beats )>
	authoredSpecs() noexcept {
		std::array<::engine::character::CalmRestBeatSpec, std::size( beats )> specs{};
		for ( std::size_t i = 0; i < std::size( beats ); ++i ) {
			const Beat& b = beats[i];
			specs[i] = ::engine::character::CalmRestBeatSpec{
				static_cast<std::uint32_t>( b.action ),
				b.length,
				b.hold,
				b.side,
				b.amplitude,
				b.action == Action::Inspect,
			};
		}
		return specs;
	}

	unsigned quiet = pauses( firstPause );
	unsigned choice = 0;
	unsigned timer = 0;
	float weight = 0;
	bool interrupted = false;
	::engine::character::CalmRestBeatScheduler scheduler{};

	QuietWatch() {
		const auto specs = authoredSpecs();
		scheduler.configure( firstPause, blendInSec, baseInterruptDecaySec );
		scheduler.setBeats( specs );
	}
	QuietWatch( const QuietWatch& ) = default;
	QuietWatch& operator=( const QuietWatch& ) = default;
	QuietWatch( QuietWatch&& ) noexcept = default;
	QuietWatch& operator=( QuietWatch&& ) noexcept = default;

	void visitClock( const auto& add ) const {
		add( choice );
		add( quiet );
		add( timer );
		add( weight );
		add( interrupted );
		const auto& st = scheduler.state();
		add( st.active );
		add( st.activeSpecIndex );
		add( st.elapsedSec );
		add( st.blendWeight01 );
	}
	void finish() {
		quiet = pauses( beats[choice].hold );
		choice = ( choice + 1u ) % static_cast<unsigned>( std::size( beats ) );
		timer = 0;
		weight = 0;
		interrupted = false;
		scheduler.reset();
	}
	void advanceClock( bool free, bool canInspect, float raisedWrist ) {
		ORRA_MARK_MODULE_RAN( "Character/CharacterControllerOrchestrator" );
		const bool wasActive = timer > 0u;
		const bool wasInterrupted = interrupted;
		const unsigned activeChoice = choice;
		if ( wasActive || wasInterrupted ) {
			// Do not restart an interrupted action halfway through its return.
			const float drop =
				baseInterruptDecaySec + ( beats[choice].action == Action::Brush ? .3f * raisedWrist : 0.f );
			scheduler.configure( firstPause, blendInSec, drop );
		}
		scheduler.step( free, canInspect, SimulationTick );
		if ( scheduler.state().triggeredThisTick ) {
			scheduler.step( free, canInspect, SimulationTick );
			choice = scheduler.state().activeSpecIndex;
			timer = 1u;
			quiet = 0u;
			interrupted = false;
			weight = scheduler.state().blendWeight01;
			return;
		}
		if ( scheduler.state().active ) {
			choice = scheduler.state().activeSpecIndex;
			++timer;
			quiet = 0u;
			interrupted = false;
			weight = scheduler.state().blendWeight01;
			return;
		}
		if ( scheduler.state().interrupted ) {
			interrupted = true;
			weight = scheduler.state().blendWeight01;
			return;
		}
		if ( wasActive || wasInterrupted ) {
			quiet = wasInterrupted ? pauses( firstPause ) : pauses( beats[activeChoice].hold );
			choice = ( activeChoice + 1u ) % static_cast<unsigned>( std::size( beats ) );
			timer = 0u;
			weight = 0.f;
			interrupted = false;
			return;
		}
		if ( !free ) {
			quiet = pauses( firstPause );
		} else if ( quiet > 0u ) {
			--quiet;
		}
	}
};
} // namespace orra::gesture
