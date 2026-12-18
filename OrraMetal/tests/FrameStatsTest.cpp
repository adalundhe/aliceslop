// CPU only, run from the project root.
// xcrun clang++ -std=c++20 -Wall -Wextra -Werror OrraMetal/tests/FrameStatsTest.cpp -o /tmp/orra-frame-stats
// /tmp/orra-frame-stats
#include "Game/Runtime/FrameStats.hpp"
#include <cassert>
#include <limits>
#include <thread>
#ifdef NDEBUG
#error FrameStatsTest requires assertions.
#endif

namespace {
using namespace std::chrono_literals;
bool near( double value, double expected ) {
	return std::abs( value - expected ) < 1e-6;
}

void floorCoverage() {
	// Genuine 30 Hz at four ticks is acceptable at the lower bound only.
	FrameStats stats;
	for ( unsigned i = 0; i < 1001; ++i ) {
		auto r = stats.submit( 4 * i, 128, 256 );
		const double t = 1. + i / 30.;
		stats.present( r, t );
		stats.complete( r, t, t + 1. / 30., false );
	}
	const auto s = stats.snapshot();
	assert( s.metFloor( 4000 ) && !s.metBudget( 4000 ) );
	assert( !s.display.overFloor && !s.gpu.overFloor && s.display.overBudget == 1000 );
	assert( near( s.display.p999Ms, FrameStats::standalone().floorMs() ) );
	auto late = stats.submit( 4004, 128, 256 );
	const double t = 1. + 1001. / 30.;
	stats.present( late, t + .000001 );
	stats.complete( late, t, t + 1. / 30., false );
	const auto bad = stats.snapshot();
	assert( bad.display.overFloor == 1 && !bad.gpu.overFloor && !bad.metFloor( 4004 ) );
	FrameStats skip;
	for ( unsigned i = 0; i < 3; ++i ) {
		auto r = skip.submit( i == 1 ? 5 : i * 4, 128, 256 );
		skip.present( r, 3. + i / 30. );
		skip.complete( r, 2. + i / 30., 2.012 + i / 30., false );
	}
	assert( !skip.snapshot().metFloor( 8 ) );
}

void reorderedCallbacks() {
	FrameStats stats;
	stats.missDrawable();
	auto first = stats.submit( 400, 1200, 2500 );
	auto second = stats.submit( 402, 1300, 1800 );
	auto third = stats.submit( 404, 0, 2000 );
	stats.present( first, 6 );
	stats.present( third, 6.032 );
	stats.complete( second, 5, 5.008, false );
	stats.complete( third, 5.01, 5.014, false );
	auto partial = stats.snapshot( 1ms );
	assert( partial.missingDrawable == 1 && partial.pendingDisplay == 1 && partial.pendingGpu == 1 );
	assert( partial.submitted == 3 && partial.completed == 2 && partial.recovered == 1 );
	assert( partial.presented == 2 && partial.lastPresented.frame == 3 && partial.display.samples == 0 );
	assert( stats.presented() == 1 && !partial.observed( 404 ) );
	assert( partial.processPeakBytes == 1300 && partial.metalPeakBytes == 2500 && partial.processSamples == 2 );
	std::thread delayed( [&] {
		stats.complete( first, 4, 4.040, false );
		stats.present( second, 6.012 );
	} );
	auto s = stats.snapshot( 500ms );
	delayed.join();
	assert( s.pendingGpu == 0 && s.pendingDisplay == 0 && s.recovered == 0 );
	assert( s.observed( 404 ) );
	assert( s.presented == 3 && s.reordered == 1 && s.completed == 3 && s.failed == 0 );
	assert( s.display.samples == 2 && s.display.overBudget == 1 && near( s.display.medianMs, 12 ) );
	assert( near( s.display.peakMs, 20 ) && s.display.worst.frame == 3 && s.display.worst.tick == 404 );
	assert( s.gpu.samples == 3 && s.gpu.overBudget == 1 && near( s.gpu.medianMs, 8 ) );
	assert( near( s.gpu.peakMs, 40 ) && s.gpu.worst.frame == 1 && s.gpu.worst.tick == 400 );
}

void invalidTimes() {
	FrameStats stats;
	const double stamps[] = { 1, 0, NAN, -1, INFINITY, 1, .99, 1.05 };
	const double starts[] = { 1, 0, NAN, 1, 1, -1, 1, 1 };
	const double ends[] = { 1.002, .001, 1, INFINITY, .99, 1, 1, 1.001 };
	for ( unsigned i = 0; i < std::size( stamps ); ++i ) {
		auto f = stats.submit( i, 0, 0 );
		stats.complete( f, starts[i], ends[i], i == 7 );
		stats.present( f, stamps[i] );
	}
	auto s = stats.snapshot();
	assert( s.dropped == 1 && s.invalidStamp == 3 && s.nonmonotonic == 2 && s.presented == 2 );
	assert( s.invalidGpu == 6 && s.completed == 8 && s.failed == 1 );
	assert( s.pendingGpu == 0 && s.pendingDisplay == 0 && s.gpu.samples == 1 && near( s.gpu.peakMs, 2 ) );
	assert( s.display.samples == 1 && near( s.display.peakMs, 50 ) );
	assert( !s.observed( 7 ) );
}

void damagedMiddleReceipt() {
	for ( double stamp : { -1., std::numeric_limits<double>::quiet_NaN(), 1., .99, 0., 1.01 } ) {
		FrameStats stats;
		for ( unsigned i = 0; i < 3; ++i ) {
			auto receipt = stats.submit( i * 240, 0, 0 );
			stats.complete( receipt, 1., 1.002, false );
			stats.present( receipt, i == 0 ? 1. : i == 1 ? stamp : 1.04 );
		}
		const auto s = stats.snapshot();
		assert( s.lastPresented.tick == 480 && s.display.samples > 0 && s.gpu.samples == 3 );
		assert( s.observed( 480 ) == ( stamp == 0 || stamp == 1.01 ) );
		if ( stamp == 0 )
			assert( s.dropped == 1 && near( s.display.peakMs, 40 ) );
	}
	FrameStats stats;
	auto first = stats.submit( 0, 0, 0 );
	auto last = stats.submit( 2, 0, 0 );
	stats.present( first, 1. );
	stats.present( last, 1.01 );
	stats.complete( first, 1., 1.005, false );
	assert( !stats.snapshot().observed( 2 ) );
	stats.complete( last, 0., 1.015, false );
	auto s = stats.snapshot();
	assert( s.completed == 2 && s.invalidGpu == 1 && !s.observed( 2 ) );
}

void finalGap() {
	FrameStats stats;
	auto first = stats.submit( 0, 0, 0 );
	stats.complete( first, 1., 1.001, false );
	for ( unsigned i = 2; i <= 25; ++i ) {
		auto f = stats.submit( i * 2, 0, 0 );
		stats.complete( f, 1., 1.001, false );
		stats.present( f, 1. + i * .01 );
	}
	for ( int attempt = 0; attempt < 2; ++attempt ) {
		auto s = stats.snapshot( 1ms );
		assert( s.submitted == 25 && s.completed == 25 && s.pendingDisplay == 1 && s.expired == 0 );
		assert( s.recovered == 24 && s.presented == 24 && s.display.samples == 23 );
		assert( near( s.display.peakMs, 10 ) && s.lastPresented.frame == 25 && !s.observed( 50 ) );
	}
	stats.present( first, 1. );
	auto s = stats.snapshot();
	assert( s.recovered == 0 && s.presented == 25 && s.display.samples == 24 && s.observed( 50 ) );
	assert( near( s.display.peakMs, 20 ) && s.display.worst.frame == 2 );
}

void severalGaps() {
	FrameStats stats;
	for ( unsigned i = 1; i <= 10; ++i ) {
		auto f = stats.submit( i, 0, 0 );
		stats.complete( f, 1., 1.001, false );
		if ( i != 3 && i != 7 && i != 8 )
			stats.present( f, 1. + i * .01 );
	}
	auto s = stats.snapshot();
	assert( s.pendingDisplay == 3 && s.recovered == 5 && s.presented == 7 );
	assert( s.display.samples == 4 && near( s.display.peakMs, 10 ) && !s.observed( 10 ) );
}

void pausedPresentation() {
	FrameStats stats;
	auto first = stats.submit( 0, 0, 0 );
	auto before = stats.submit( 2, 0, 0 );
	stats.present( first, 1. );
	stats.markResume();
	stats.missDrawable();
	stats.markResume();
	auto after = stats.submit( 4, 0, 0 );
	auto next = stats.submit( 6, 0, 0 );
	assert( !before.resumed && after.resumed && !next.resumed );
	for ( auto f : { first, before, after, next } )
		stats.complete( f, 1., 1.008, false );
	stats.present( after, 101. );
	stats.present( next, 101.012 );
	auto partial = stats.snapshot();
	assert( partial.pendingDisplay == 1 && partial.display.samples == 1 && near( partial.display.peakMs, 12 ) );
	stats.present( before, 1.009 );
	auto s = stats.snapshot();
	assert( s.resumes == 1 && s.presented == 4 && s.display.samples == 2 && s.observed( 6 ) );
	assert( near( s.display.medianMs, 9 ) && near( s.display.peakMs, 12 ) && s.display.overBudget == 0 );
	assert( near( s.motion.maxHoldMs, 12 ) && s.motion.maxDriftMs < FrameStats::standalone().tickMs() );
	stats.markResume();
	auto dropped = stats.submit( 8, 0, 0 );
	auto last = stats.submit( 10, 0, 0 );
	stats.complete( dropped, 1., 1.008, false );
	stats.complete( last, 1., 1.008, false );
	stats.present( dropped, 0 );
	stats.present( last, 201.01 );
	s = stats.snapshot();
	assert( s.resumes == 2 && s.dropped == 1 && s.display.samples == 2 && near( s.display.peakMs, 12 ) );
}

void missingCallback() {
	FrameStats stats;
	auto missing = stats.submit( 1, 1, 1 );
	for ( unsigned i = 2; i <= 64; ++i ) {
		auto f = stats.submit( i, 1, 1 );
		stats.present( f, 1. + i * .01 );
		stats.complete( f, 1, 1.001, false );
	}
	auto s = stats.snapshot();
	assert( s.expired == 1 && s.pendingDisplay == 1 && s.pendingGpu == 1 );
	assert( s.presented == 63 && s.recovered == 0 && s.display.samples == 62 );
	stats.present( missing, 1.01 );
	stats.complete( missing, 1, 1.100, false );
	s = stats.snapshot();
	assert( s.late == 1 && s.pendingDisplay == 0 && s.pendingGpu == 0 && s.gpu.worst.tick == 1 );
	assert( s.presented == 63 && near( s.display.peakMs, 10 ) && !s.observed( 64 ) );
}

void rollingHistory() {
	FrameStats stats;
	const unsigned n = FrameStats::standalone().historyCapacity + 2;
	for ( unsigned i = 0; i < n; ++i ) {
		auto f = stats.submit( i * 2, 42, 300 );
		stats.present( f, i == 0 ? 1. : 1.125 + ( i - 1 ) / 60. );
		stats.complete( f, 1, i == 0 ? 1.05 : 1.004, false );
	}
	auto s = stats.snapshot();
	assert( s.display.window == FrameStats::standalone().historyCapacity &&
			s.gpu.window == FrameStats::standalone().historyCapacity );
	assert( s.display.samples == n - 1 && s.gpu.samples == n && s.presented == n );
	assert( s.display.overBudget == 1 && near( s.display.peakMs, 125 ) && s.display.worst.tick == 2 );
	assert( s.gpu.overBudget == 1 && near( s.gpu.peakMs, 50 ) && s.gpu.worst.tick == 0 );
	assert( near( s.display.p95Ms, 1000. / 60. ) && near( s.display.p99Ms, 1000. / 60. ) );
	assert( near( s.gpu.p95Ms, 4 ) && near( s.gpu.p99Ms, 4 ) );
	assert( s.observed( 2 * ( n - 1 ) ) && !s.metBudget( 2 * ( n - 1 ) ) );
}

void cadence() {
	enum Case { Clean, LateGpu, LateDisplay, Dropped, NoDrawable, Resumed };
	for ( auto trial : { Clean, LateGpu, LateDisplay, Dropped, NoDrawable, Resumed } ) {
		FrameStats stats;
		auto first = stats.submit( 0, 0, 0 );
		auto middle = stats.submit( 2, 0, 0 );
		if ( trial == NoDrawable )
			stats.missDrawable();
		if ( trial == Resumed )
			stats.markResume();
		auto last = stats.submit( 4, 0, 0 );
		constexpr double interval = 1. / 60.;
		stats.complete( first, 1., 1. + interval, false );
		stats.complete( middle, 2., 2. + ( trial == LateGpu ? .017 : interval ), false );
		stats.complete( last, 3., 3. + interval, false );
		// Reordered callbacks are harmless once all timestamps are accounted
		// for. Keep the gap across the dropped picture within one interval.
		stats.present( first, 4. );
		const double span = trial == Dropped ? interval : trial == LateDisplay ? .05 : 2 * interval;
		stats.present( last, 4. + span );
		assert( !stats.snapshot().metBudget( 4 ) );
		stats.present( middle, trial == Dropped ? 0. : 4. + interval );
		const auto s = stats.snapshot();
		assert( s.observed( 4 ) && s.reordered == 1 );
		assert( s.gpu.overBudget == ( trial == LateGpu ) );
		assert( s.display.overBudget == ( trial == LateDisplay ) );
		assert( s.metBudget( 4 ) == ( trial == Clean ) );
		assert( !s.metBudget( 6 ) );
	}
}

// Present every submission on time. Only the simulation clock changes.
FrameStats::Summary motionRun( unsigned pictures, double interval, auto tickAt ) {
	FrameStats stats;
	for ( unsigned i = 0; i < pictures; ++i ) {
		auto receipt = stats.submit( tickAt( i ), 0, 0 );
		const double now = 1000. + interval * i;
		stats.complete( receipt, now - .001, now, false );
		stats.present( receipt, now );
	}
	const auto s = stats.snapshot();
	assert( s.observed( tickAt( pictures - 1 ) ) && !s.display.overBudget && !s.gpu.overBudget );
	return s;
}

void motionCoverage() {
	for ( unsigned hz : { 60, 90, 120, 144 } ) {
		const auto s = motionRun( 3 * hz + 1, 1. / hz, [=]( unsigned i ) { return i * 120 / hz; } );
		assert( s.metBudget( 360 ) );
		assert( s.motion.maxStepTicks == ( hz >= 120 ? 1u : 2u ) );
		assert( s.motion.repeats == ( hz == 144 ? 72u : 0u ) );
	}
	// A 120 Hz display can sample one tick twice and then catch up.
	const auto repeat = motionRun( 5, 1. / 120., []( unsigned i ) { return i == 2 ? 1u : i; } );
	assert( repeat.metBudget( 4 ) && repeat.motion.repeats == 1 );
	assert( near( repeat.motion.maxHoldMs, FrameStats::standalone().frameMs() ) );
	assert( near( repeat.motion.maxDriftMs, FrameStats::standalone().tickMs() ) );
	// 360 ticks shown in 180 ms previously satisfied the cadence check.
	const auto sprint = motionRun( 13, .015, []( unsigned i ) { return 30 * i; } );
	assert( !sprint.metBudget( 360 ) && sprint.motion.maxStepTicks == 30 );
	assert( near( sprint.motion.maxDriftMs, 2820 ) && sprint.motion.worstDrift.frame == 13 );
	const auto late = motionRun( 3, 1. / 120., []( unsigned i ) { return i + 1; } );
	assert( !late.metBudget( 3 ) && late.motion.firstTick == 1 );
	const auto slow = motionRun( 5, 1. / 60., []( unsigned i ) { return i; } );
	assert( !slow.metBudget( 4 ) && near( slow.motion.maxDriftMs, 2 * FrameStats::standalone().frameMs() ) );
	const auto backwards = motionRun( 4, 1. / 240., []( unsigned i ) { return i == 2 ? 0u : ( i + 1 ) / 2; } );
	assert( !backwards.metBudget( 2 ) && backwards.motion.regressions == 1 );
	// The clocks agree again by the end. A single excess hold or step
	// must still fail, even after rotating the percentile sample window.
	const auto held = motionRun( 4, 1. / 90., []( unsigned i ) { return i == 1 ? 2u : i * 4 / 3; } );
	assert( !held.metBudget( 4 ) && held.motion.maxDriftMs < FrameStats::standalone().tickMs() );
	assert( near( held.motion.maxHoldMs, 2000. / 90. ) && held.motion.worstHold.frame == 4 );
	const unsigned n = FrameStats::standalone().historyCapacity + 4;
	const auto step = motionRun( n, 1. / 60., []( unsigned i ) { return i == 1 ? 1u : 2 * i; } );
	assert( !step.metBudget( 2 * ( n - 1 ) ) && step.motion.maxStepTicks == 3 );
	assert( step.motion.worstStep.frame == 3 &&
			near( step.motion.maxDriftMs, FrameStats::standalone().tickMs() ) );
}

void nearestRank() {
	static_assert( FrameStats::percentileIndex( 60, 50 ) == 29 );
	static_assert( FrameStats::percentileIndex( 60, 95 ) == 56 );
	static_assert( FrameStats::percentileIndex( 61, 95 ) == 57 );
	static_assert( FrameStats::percentileIndex( 1, 99 ) == 0 );
	static_assert( FrameStats::percentileIndex( SIZE_MAX, 100 ) == SIZE_MAX - 1 );
	auto reject = []( std::size_t n, unsigned percent ) {
		try {
			FrameStats::percentileIndex( n, percent );
			assert( false );
		} catch ( const std::invalid_argument& ) {
		}
	};
	reject( 0, 95 );
	reject( 1, 0 );
	reject( 1, 101 );
	FrameStats stats;
	for ( unsigned i = 1; i <= 100; ++i ) {
		auto f = stats.submit( i, 0, 0 );
		stats.complete( f, 1., 1. + ( 101 - i ) / 1000., false );
	}
	const auto s = stats.snapshot();
	assert( s.pendingDisplay == 100 && s.display.samples == 0 && s.gpu.overBudget == 84 );
	assert( near( s.gpu.medianMs, 50 ) && near( s.gpu.p95Ms, 95 ) && near( s.gpu.p99Ms, 99 ) );
}

void terminalPresentation() {
	FrameStats stats;
	auto first = stats.submit( 0, 0, 0 );
	stats.complete( first, 1., 1.01, false );
	stats.present( first, 1. );
	assert( !stats.snapshot().observed( 0 ) );
	auto second = stats.submit( 473, 0, 0 );
	stats.complete( second, 2., 2.01, false );
	stats.present( second, 4.9 );
	assert( !stats.snapshot().observed( 480 ) );
	auto last = stats.submit( 480, 0, 0 );
	stats.complete( last, 4.95, 4.96, false );
	assert( !stats.snapshot().observed( 480 ) );
	stats.present( last, 5. );
	assert( stats.snapshot().observed( 480 ) );
	auto dropped = stats.submit( 482, 0, 0 );
	stats.complete( dropped, 5., 5.02, false );
	stats.present( dropped, 0. );
	assert( !stats.snapshot().observed( 482 ) );
}
} // namespace

static void configProfiles() {
	using namespace engine::core;
	using Profile = FrameStats::Profile;
	auto registry = game::orra::runtime::projectRegistry();
	const auto incomplete = registry->loadFromMemory<Profile>( "NoTarget", R"({
        "schema_version":1, "floor_fps":24.0, "simulation_hz":120.0,
        "max_ticks_per_frame_budget":3, "max_ticks_per_frame_floor":5,
        "history_capacity":63, "callback_queue_depth":5,
        "tolerance_ms":0.002, "shutdown_wait_ms":1
    })" );
	assert( !incomplete && incomplete.error().code == ConfigErrorCode::MissingRequiredKey );
	assert( incomplete.error().keyPath == "target_fps" );
	registry->setGameOverrideJson( "Runtime/FrameStats", R"({
        "target_fps":40.0, "floor_fps":24.0, "max_ticks_per_frame_budget":3,
        "max_ticks_per_frame_floor":5, "history_capacity":63, "callback_queue_depth":5,
        "tolerance_ms":0.002, "shutdown_wait_ms":1
    })" );
	auto limits = *requireConfigOrThrow( Profile::loadDefaultConfig( *registry ) );
	FrameStats trial( limits );
	for ( unsigned i = 0; i < 174; ++i ) {
		auto r = trial.submit( 3 * i, 128, 256 );
		const double t = 1.0 + i / 40.0;
		trial.present( r, t );
		trial.complete( r, t, t + .025001, false );
	}
	auto summary = trial.snapshot();
	assert( summary.metBudget( 519 ) && summary.metFloor( 519 ) );
	assert( summary.gpu.window == 63 && summary.display.window == 63 );
	assert( !summary.motion.continuous( 2 ) );
	auto r = trial.submit( 524, 128, 256 );
	trial.present( r, 1.0 + 524.0 / 120.0 );
	trial.complete( r, 9., 9.025003, false );
	auto slower = trial.snapshot();
	assert( !slower.metBudget( 524 ) && slower.metFloor( 524 ) );
	assert( slower.display.overBudget == 1 && slower.gpu.overBudget == 1 );
	FrameStats order( limits );
	for ( int i = 0; i < 6; ++i )
		(void)order.submit( i * 3, 4, 8 );
	assert( order.snapshot().expired == 1 );
	for ( auto invalid : { R"({"floor_fps":70.0})", R"({"max_ticks_per_frame_floor":1})",
						   R"({"history_capacity":0})", R"({"callback_queue_depth":0})" } ) {
		registry->setGameOverrideJson( "Runtime/FrameStats", invalid );
		assert( !Profile::loadDefaultConfig( *registry ) );
	}
	std::puts(
		"Configured frame window 63, queue 5, target 40, floor 24, 3/5 ticks, drift and overload checks" );
}

int main() {
	configProfiles();
	floorCoverage();
	reorderedCallbacks();
	invalidTimes();
	damagedMiddleReceipt();
	finalGap();
	severalGaps();
	pausedPresentation();
	missingCallback();
	rollingHistory();
	cadence();
	motionCoverage();
	nearestRank();
	terminalPresentation();
	std::puts( "FrameStats callback order, invalid times, terminal gaps, export pauses, lifetime peaks, "
			   "terminal coverage and cadence passed." );
}
