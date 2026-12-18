#pragma once
#include <cstdint>

namespace orra::combat {
enum class Command : uint8_t { None, Cut, BackCut, Sweep, Lunge, Point, Return, HighReturn, SideReturn };
constexpr bool directed( Command a ) {
	return a >= Command::Cut && a <= Command::Point;
}
constexpr bool returning( Command a ) {
	return a >= Command::Return && a <= Command::SideReturn;
}
struct Sample {
	Command move{};
	uint32_t stroke = 0;
	bool contact = false;
	uint8_t guard = 0; // GuardLeft bit 0, GuardRight bit 1. Both expire on release.
	constexpr bool active() const { return contact && stroke && directed( move ); }
};
} // namespace orra::combat
