#pragma once
#include "Engine/Core/SimulationTime.hpp"
#include <cstddef>

namespace orra::recording {
// ORTP stores exact simulation ticks. Only the presentation groups them.
// Keep the final partial group when recording ends between two pictures.
inline constexpr int fps = 60;
inline constexpr int maxSeconds = 120;
inline constexpr int maxFrames = fps * maxSeconds;
static_assert( ::engine::core::SimulationHz % fps == 0 );
inline constexpr int ticksPerFrame = ::engine::core::SimulationHz / fps;
constexpr std::size_t pictures( std::size_t ticks ) {
	return ticks / ticksPerFrame + ( ticks % ticksPerFrame != 0 );
}
static_assert( pictures( 0 ) == 0 && pictures( 1 ) == 1 && pictures( ticksPerFrame ) == 1 &&
			   pictures( ticksPerFrame + 1 ) == 2 );
} // namespace orra::recording
