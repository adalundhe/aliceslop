#pragma once

// Whether a client has paused play, and what the input clock needs before ticks may run again.
//
// The clock counts on through a pause, so it has to be started again where play goes on. A resume only asks for
// that, and the next frame does it. Calls are answered while no frame is drawn as well, so the game can be told
// to go on and then to end with no frame between, and the time since the pause began is still not play.

#include <utility>

namespace game::orra::runtime {

class RemotePause {
public:
	[[nodiscard]] bool on() const noexcept { return on_; }

	// Says whether that changed anything.
	bool set( bool on ) noexcept {
		if ( on == on_ )
			return false;
		on_ = on;
		waking_ = !on;
		return true;
	}

	// For the frame that takes play up again: whether the clock must be started first. It is told once.
	[[nodiscard]] bool wake() noexcept { return std::exchange( waking_, false ); }

	// Whether the clock still stands where the pause began, so that what it calls due was never played.
	[[nodiscard]] bool stale() const noexcept { return on_ || waking_; }

private:
	bool on_ = false, waking_ = false;
};

} // namespace game::orra::runtime
