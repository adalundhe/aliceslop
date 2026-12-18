// Render: when a frame is begun and how long it may take.

#include "Studio/Bench/Bind.hpp"
#include "Engine/Render/FramePacer.hpp"

using namespace engine::render;

namespace {

struct Work {
	double workMs = 9.;
};

// The pacer on a clock that is told the time, so that a run is the same on every machine. One step is one frame.
struct Paced {
	FramePacer pacer;
	uint64_t nowNs = 1'000'000'000;

	explicit Paced( const FramePacerConfig& config ) : pacer( config ) {}
};

struct Frame {
	double waitedMs = 0.;
	FrameStep step{};
	FramePacerStats stats{};
};

const orra::bench::Bound render{ []( orra::bench::Bindings& bind ) {
	bind.at( "OrraMetal/Engine/Render/FramePacer.hpp", "Frame pacing and jitter under a load spike" )
		.config<FramePacerConfig>()
		.input<Work>()
		.limit( "workMs", 0., 100. )
		.make( []( const FramePacerConfig& config ) { return Paced( config ); } )
		.step( []( Paced& paced, const Work& in ) {
			Frame out;
			paced.nowNs += uint64_t( in.workMs * 1.e6 );
			const uint64_t waitedNs = paced.pacer.paceAt( paced.nowNs );
			paced.nowNs += waitedNs;
			out.waitedMs = double( waitedNs ) / 1.e6;
			out.step = paced.pacer.advanceAt( paced.nowNs );
			out.stats = paced.pacer.telemetry();
			return out;
		} )
		.over( "workMs", { { 0., 9. }, { 1.5, 9. }, { 1.5, 24. }, { 2.5, 24. }, { 2.5, 9. } } )
		.during( 5., 60. );
} };

} // namespace
