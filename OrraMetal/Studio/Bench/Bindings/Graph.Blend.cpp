// Graph: layers that fade in and out when something tells them to.

#include "Studio/Bench/Bind.hpp"
#include "Engine/Graph/Blend.hpp"

using engine::graph::Blend;
using engine::graph::BlendConfig;

namespace {

// What two layers are told to become.
struct Targets {
	float aim = 0.f, guard = 0.f;
};

struct Weights {
	float aim = 0.f, guard = 0.f;
	bool moving = false;
	uint32_t layersMoving = 0;
};

const orra::bench::Bound graph{ []( orra::bench::Bindings& bind ) {
	bind.at( "OrraMetal/Engine/Graph/Blend.hpp", "Layer weight easing with retargeting mid-transition" )
		.config<BlendConfig>()
		.input<Targets>()
		.limit( "aim", 0., 1. )
		.limit( "guard", 0., 1. )
		.make( []( const BlendConfig& config ) {
			const Blend<2>::Timing timing{ config.defaultEnterSec, config.defaultExitSec, config.defaultInitial };
			return Blend<2>( { timing, timing } );
		} )
		.step( []( Blend<2>& blend, const Targets& in, float dt ) {
			(void)blend.set( 0, in.aim );
			(void)blend.set( 1, in.guard );
			(void)blend.advance( dt );
		} )
		.answer( []( const Blend<2>& blend ) {
			return Weights{ blend.weight( 0 ), blend.weight( 1 ), blend.moving(), uint32_t( std::popcount( blend.transitions() ) ) };
		} )
		// The first is let in, called back before it is there, and let in again. The second goes half way.
		.over( "aim", { { .1, 0. }, { .1, 1. }, { .18, 1. }, { .18, 0. }, { .5, 0. }, { .5, 1. } } )
		.over( "guard", { { .3, 0. }, { .3, .5 } } )
		.during( .75, 240. );
} };

} // namespace
