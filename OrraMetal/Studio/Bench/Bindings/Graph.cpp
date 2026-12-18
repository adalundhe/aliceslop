// Graph: the nodes of a program that keep state.

#include "Studio/Bench/Bind.hpp"
#include "Engine/Graph/Spring.hpp"

using engine::graph::Spring;
using engine::graph::SpringConfig;

namespace {

struct Goal {
	float target = 1.f;
};

// What a spring says of itself.
struct Motion {
	float value = 0.f, vel = 0.f;
	bool settled = false;
};

const orra::bench::Bound graph{ []( orra::bench::Bindings& bind ) {
	bind.at( "OrraMetal/Engine/Graph/Spring.hpp", "Second-order spring-damper, closed-form step response" )
		.config<SpringConfig>()
		.input<Goal>()
		.make( []( const SpringConfig& config ) { return Spring<float>( config.defaultOmega, config.defaultZeta ); } )
		.step( []( Spring<float>& spring, const Goal& in, float dt ) { spring.step( in.target, dt ); } )
		.answer( []( const Spring<float>& spring, const SpringConfig& config ) {
			return Motion{ spring.value(), spring.vel(), spring.settled( config.settlePosEps, config.settleVelEps ) };
		} )
		// Two values at one time are a jump.
		.over( "target", { { 0., 1. }, { 1.5, 1. }, { 1.5, -.5 } } )
		.during( 3., 120. );
} };

} // namespace
