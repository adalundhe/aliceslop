// Input: what a device says and what the game is told.

#include "Studio/Bench/Bind.hpp"
#include "Engine/Input/InputActionSystem.hpp"

using namespace engine::input;

namespace {

struct Stick {
	simd_float2 raw{ .55f, 0.f };
};

const orra::bench::Bound input{ []( orra::bench::Bindings& bind ) {
	bind.at( "OrraMetal/Engine/Input/InputActionSystem.hpp", "Stick dead zone and response curve" )
		.config<InputActionSystemConfig>()
		.input<Stick>()
		.limit( "raw", -1., 1. )
		.answer( "processed", []( const Stick& in, const InputActionSystemConfig& config ) {
			return processStick2D( in.raw, config.defaultStick );
		} )
		.sweep( "raw.x", -1., 1. );
} };

} // namespace
