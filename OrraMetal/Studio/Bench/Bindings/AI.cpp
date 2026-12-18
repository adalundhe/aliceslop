// AI: what decides how hard a place presses on the player.

#include "Studio/Bench/Bind.hpp"
#include "Engine/AI/PacingAndResponse.hpp"

using namespace engine::ai;

namespace {

const orra::bench::Bound ai{ []( orra::bench::Bindings& bind ) {
	bind.at( "OrraMetal/Engine/AI/PacingAndResponse.hpp", "Encounter pacing phases from player telemetry" )
		.config<PacingAndResponseConfig>()
		.input<PacingTelemetrySample>()
		.make( []( const PacingAndResponseConfig& config ) { return PacingDirector( config ); } )
		.step( []( PacingDirector& director, const PacingTelemetrySample& in, float dt ) {
			return director.tick( dt, in );
		} )
		// The fight of the engine's own test comes after five quiet seconds and is over ten seconds later.
		.over( "inCombat", { { 0., 0. }, { 5., 1. }, { 15., 0. } } )
		.over( "activeThreatCount", { { 0., 0. }, { 5., 3. }, { 15., 0. } } )
		.over( "nearMissRatePerSec", { { 5., 0. }, { 6., 1.8 }, { 14., 1.8 }, { 16., 0. } } )
		.over( "killRatePerSec", { { 5., 0. }, { 6., 1. }, { 14., 1. }, { 16., 0. } } )
		.over( "playerExertion01", { { 5., .1 }, { 9., .85 }, { 15., .85 }, { 25., .1 } } )
		.over( "playerPostureStress01", { { 5., 0. }, { 8., .8 }, { 15., .8 }, { 18., 0. } } )
		.over( "playerHealth01", { { 5., 1. }, { 12., .35 }, { 20., .35 }, { 30., 1. } } )
		.during( 40., 30. );
} };

} // namespace
