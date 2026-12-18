// Render: the resolution a frame is drawn at, held to a budget of GPU time.

#include "Studio/Bench/Bind.hpp"
#include "Engine/Render/TAA/CheckerboardTAA.hpp"

using namespace engine::render::taa;

namespace {

struct Display {
	uint32_t displayW = 3840, displayH = 2160;
};

// How long the GPU took over the frame before.
struct Load {
	float gpuFrameMs = 8.f;
};

// What the controller says after a frame, without the padding of the struct it keeps for the GPU.
struct Scaled {
	float currentScale = 0.f, smoothedGpuMs = 0.f, predictedGpuMs = 0.f, headroomMs = 0.f, integralErrorMs = 0.f, derivativeMs = 0.f;
	uint32_t internalW = 0, internalH = 0, cbW = 0, cbH = 0;
	uint32_t consecutiveHeavyFrames = 0, consecutiveLightFrames = 0, scaleDownEvents = 0, scaleUpEvents = 0;
};

const orra::bench::Bound taa{ []( orra::bench::Bindings& bind ) {
	bind.at( "OrraMetal/Engine/Render/TAA/CheckerboardTAA.hpp", "Dynamic resolution scaling under a GPU load spike" )
		.config<CheckerboardTaaConfig>()
		.input<Display>()
		.input<Load>()
		.limit( "displayW", 2, 7680 )
		.limit( "displayH", 2, 4320 )
		.limit( "gpuFrameMs", 0., 100. )
		.make( []( const CheckerboardTaaConfig& config, const Display& in ) {
			return DrsController( in.displayW, in.displayH, config.drs, config.adaptiveDownstepLimit );
		} )
		.step( []( DrsController& drs, const Load& in ) {
			const DrsTelemetry told = drs.update( in.gpuFrameMs );
			return Scaled{ told.currentScale,		   told.smoothedGpuMs,			told.predictedGpuMs,  told.headroomMs,
						   told.integralErrorMs,	   told.derivativeMs,			told.internalW,		  told.internalH,
						   told.cbW,				   told.cbH,					told.consecutiveHeavyFrames,
						   told.consecutiveLightFrames, told.scaleDownEvents,		told.scaleUpEvents };
		} )
		// The fight of the engine's own test: fifteen frames of 18 ms, a recovery at 8 ms, then 13 ms inside the dead band.
		.over( "gpuFrameMs", { { 0., 8. }, { .5, 8. }, { .5, 18. }, { .75, 18. }, { .75, 8. }, { 2.5, 8. }, { 2.5, 13. } } )
		.during( 4., 60. );
} };

} // namespace
