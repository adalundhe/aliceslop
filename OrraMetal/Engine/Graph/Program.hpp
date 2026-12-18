#pragma once
#include "Engine/Core/Resource.hpp"
#include <string_view>
namespace engine::graph {
// Static identity and execution metadata. Functions remain ordinary C++
// calls, so the optimiser still sees every arithmetic operation.
struct Program {
	std::string_view name, domain;
	uint16_t inputs, nodes, outputs, states;
};
template <class S> using Playback = ::engine::core::Instance<Program, S>;
} // namespace engine::graph
