#include "Game/Runtime/ExportStats.hpp"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <string>
#ifdef __OBJC__
#import <QuartzCore/QuartzCore.h>
#endif

#ifdef NDEBUG
#error SubmissionCostTest requires assertions.
#endif

namespace {
using Work = FrameStats::Commands;

bool near( double a, double b ) {
	return std::abs( a - b ) < 1e-6;
}

// The street build begins before the renderer. The two intervals overlap,
// so summed command durations are neither GPU occupancy nor display time.
void multipleCommands() {
	Work crossing;
	crossing.add( Work::Stream, 1., 1.009 );
	crossing.add( Work::Stream, 1.008, 1.012 );
	crossing.add( Work::Render, 1.011, 1.018 );
	assert( crossing.count() == 3 && near( crossing.totalMs(), 20. ) );
	FrameStats live;
	const auto first = live.submit( 0, 1, 1 );
	const auto next = live.submit( 2, 1, 1 );
	live.complete( next, 2., 2.007, false );
	live.complete( first, crossing );
	live.present( first, 3. );
	live.present( next, 3. + 1. / 60. );
	const auto s = live.snapshot();
	assert( s.submitted == 2 && s.completed == 2 && s.commands.count() == 4 );
	assert( s.gpu.samples == 2 && s.gpu.worst.frame == first.frame && near( s.gpu.peakMs, 20. ) );
	assert( s.gpu.overBudget == 1 && s.display.overBudget == 0 );
	assert( !s.metBudget( 2 ) && s.metFloor( 2 ) );
	assert( near( s.commands.totalMs(), 27. ) );
	orra::ExportStats movie( 2 );
	movie.add( 0, 0, 1, crossing );
	// The isolated-pass path includes the final grade exactly once.
	Work split;
	split.add( Work::Render, 4., 4.003 );
	split.add( Work::Render, 4.008, 4.012 );
	movie.add( 1, 2, 1, split );
	const auto offline = movie.summary();
	assert( offline.commands.count() == 5 && near( offline.all.totalMs, s.commands.totalMs() ) );
	assert( offline.all.overBudget == 1 && near( offline.all.medianMs, 7. ) );
}

void missingOrBadEvidence() {
	for ( unsigned trial = 0; trial != 3; ++trial ) {
		Work bad;
		bad.add( Work::Stream, 1., trial == 1 ? NAN : 1.005, trial == 2 );
		if ( trial )
			bad.add( Work::Render, 1.005, 1.009 );
		FrameStats live;
		live.complete( live.submit( 2, 0, 0 ), bad );
		const auto s = live.snapshot();
		assert( s.completed == 1 && !s.gpu.samples && !s.observed( 2 ) );
		assert( s.invalidGpu + s.failed == 1 && s.failed == ( trial == 2 ) );
		orra::ExportStats movie( 1 );
		try {
			movie.add( 0, 2, 0, bad );
			assert( false );
		} catch ( const std::invalid_argument& ) {
		}
		Work good;
		good.add( Work::Render, 2., 2.010 );
		good.add( Work::Readback, 2.015, 2.023 );
		movie.add( 0, 2, 0, good );
		assert( movie.summary().commands.count() == 2 && near( movie.summary().all.totalMs, 18. ) );
	}
}

void profilerTrace() {
	engine::telemetry::Profiler profiler( 1, 64, {}, 64, 64, 16 );
	Work work;
	const double epoch = 1024.;
	work.record( Work::Stream, epoch + .125, epoch + .140625, false, profiler, epoch );
	work.record( Work::Render, epoch + .140625, epoch + .15625, false, profiler, epoch );
	assert( work.validFrame() && near( work.totalMs(), 31.25 ) );
	FrameStats live;
	for ( int i = 0; i < 2; ++i ) {
		auto receipt = live.submit( i * 2, 0, 0 );
		if ( i ) {
			work = {};
			work.record( Work::Render, epoch + .17, epoch + .174, false, profiler, epoch );
		}
		live.complete( receipt, work );
		live.present( receipt, 1. + i / 60. );
	}
	game::orra::runtime::recordFrameStatsToProfiler( live.snapshot(), profiler );
	Work missing;
	missing.record( Work::Readback, 0., 0., false, profiler, epoch );
	missing.record( Work::Upload, epoch + .25, epoch + .26, true, profiler, epoch );
	assert( missing.invalid == 1 && missing.errors == 1 );
	std::string trace;
	profiler.formatChromeTraceJson( trace );
	assert( trace.find( "SaintOrra.StreetAcceleration" ) != std::string::npos );
	assert( trace.find( "SaintOrra.Render" ) != std::string::npos );
	assert( trace.find( R"("ts":125000.000,"dur":15625.000)" ) != std::string::npos );
	assert( trace.find( R"("ts":140625.000,"dur":15625.000)" ) != std::string::npos );
	assert( trace.find( "SaintOrra.Gpu" ) == std::string::npos );
	assert( trace.find( "SaintOrra.Readback" ) == std::string::npos );
	assert( trace.find( "SaintOrra.MipUpload" ) == std::string::npos );
	const auto causal = profiler.snapshotCausalTrace();
	assert( causal.size() == 1 && causal.front().tick == 2 && causal.front().succeeded );
}

#ifdef __OBJC__
// Compile as Objective-C++ on a Metal host to exercise the same detached
// batches as a drawable callback. Real blits supply the command intervals.
void metalQueue() {
	using Submissions = game::orra::runtime::MetalSubmissions;
	using Command = Submissions::Command;
	id<MTLDevice> device = MTLCreateSystemDefaultDevice();
	id<MTLCommandQueue> queue = [device newCommandQueue];
	constexpr NSUInteger bytes = 1u << 20;
	id<MTLBuffer> source = [device newBufferWithLength:bytes options:MTLResourceStorageModePrivate];
	id<MTLBuffer> output = [device newBufferWithLength:bytes options:MTLResourceStorageModeShared];
	assert( queue && source && output );
	auto fill = [&]( uint8_t value ) -> Command {
		Command cmd = [queue commandBuffer];
		auto blit = [cmd blitCommandEncoder];
		assert( blit );
		[blit fillBuffer:source range:NSMakeRange( 0, bytes ) value:value];
		[blit endEncoding];
		return cmd;
	};
	auto profiler = std::make_shared<engine::telemetry::Profiler>( 1, 64 );
	Submissions submissions{ profiler, CACurrentMediaTime() };
	auto startup = fill( 0 );
	[startup commit];
	[startup waitUntilCompleted];
	submissions.report( "Metal fixture startup", Work::Upload, startup );

	auto first = fill( 1 );
	[first commit];
	submissions.stream( first );
	[first waitUntilCompleted];
	auto second = fill( 2 );
	[second commit];
	submissions.stream( second );
	submissions.stream( nil );
	auto replay = submissions;
	(void)replay.take();
	assert( !replay.streams().count() );
	const auto batch = submissions.take();
	assert( !submissions.streams().count() );
	auto render = fill( 3 );
	auto live = std::make_shared<FrameStats>();
	const auto receipt = live->submit( 0, 0, 0 );
	[render addCompletedHandler:^( Command done ) {
	  auto work = batch.streams();
	  batch.measure( work, Work::Render, done );
	  live->complete( receipt, work );
	}];
	[render commit];
	[render waitUntilCompleted];
	auto observation = live->snapshot();
	auto work = observation.commands;
	assert( observation.completed == 1 && work.validFrame() && work.count() == 3 );
	auto ms = []( Command cmd ) { return 1000. * ( cmd.GPUEndTime - cmd.GPUStartTime ); };
	assert( near( observation.gpu.peakMs, ms( first ) + ms( second ) + ms( render ) ) );
	assert( work.parts[Work::Stream].count == 2 && work.parts[Work::Render].count == 1 );

	Command readback = [queue commandBuffer];
	auto blit = [readback blitCommandEncoder];
	[blit copyFromBuffer:source sourceOffset:0 toBuffer:output destinationOffset:0 size:bytes];
	[blit endEncoding];
	[readback commit];
	[readback waitUntilCompleted];
	submissions.measure( work, Work::Readback, readback );
	assert( static_cast<const uint8_t*>( output.contents )[bytes - 1] == 3 );
	orra::ExportStats movie( 1 );
	movie.add( 0, 0, 1, work );
	const auto film = movie.summary();
	assert( film.commands.count() == 4 && film.commands.parts[Work::Upload].count == 0 );
	assert( near( film.all.totalMs, observation.gpu.peakMs + ms( readback ) ) );
	film.commands.report( "Metal fixture" );
	std::string trace;
	profiler->formatChromeTraceJson( trace );
	for ( const char* label : { "StreetAcceleration", "Render", "Readback", "MipUpload" } )
		assert( trace.find( std::string( "SaintOrra." ) + label ) != std::string::npos );
}
#endif
} // namespace

int main() {
	multipleCommands();
	missingOrBadEvidence();
	profilerTrace();
#ifdef __OBJC__
	@autoreleasepool {
		metalQueue();
	}
#endif
	std::puts( "GPU submission accounting passed for crossings, split passes, readbacks and missing data." );
}
