#pragma once
#include "Resource.hpp"
#include <string_view>
namespace orra::graph {
// Static identity and execution metadata. Functions remain ordinary C++
// calls, so the optimiser still sees every arithmetic operation.
struct Program {
	std::string_view name, domain;
	uint16_t inputs, nodes, outputs, states;
};
template <class S> using Playback = ::orra::Instance<Program, S>;
} // namespace orra::graph
