#include "Game/Runtime/ExportStats.hpp"
#include <cassert>
#include <iterator>
#include <limits>
#ifdef NDEBUG
#error ExportStatsTest requires assertions.
#endif

namespace {
using orra::ExportStats;

template <class Exception = std::invalid_argument> void rejects( auto action ) {
	try {
		action();
		assert( false );
	} catch ( const Exception& ) {
	}
}

void rejectedFrames() {
	rejects( [] { ExportStats stats( 0 ); } );
	rejects( [] { ExportStats stats( 7201 ); } );
	rejects( [] { ExportStats stats( std::numeric_limits<std::size_t>::max() ); } );
	ExportStats stats( 2 );
	rejects<std::logic_error>( [&] { stats.summary(); } );
	rejects( [&] { stats.add( 1, 0, 1, 10 ); } );
	stats.add( 0, 80, 0, 20 );
	rejects( [&] { stats.add( 0, 80, 0, 40 ); } );
	rejects( [&] { stats.add( 1, 79, 1, 40 ); } );
	rejects( [&] { stats.add( 1, 90, 5, 40 ); } );
	for ( double ms :
		  { 0., -1., std::numeric_limits<double>::quiet_NaN(), std::numeric_limits<double>::infinity() } )
		rejects( [&] { stats.add( 1, 90, 1, ms ); } );
	rejects<std::logic_error>( [&] { stats.summary(); } );
	stats.add( 1, 81, 1, 19 );
	rejects( [&] { stats.add( 2, 82, 2, 40 ); } );
	const auto s = stats.summary();
	assert( s.all.totalMs == 39 && s.all.tailMs == 20 );
	assert( s.all.samples == 2 && s.all.peakMs == 20 && s.longestOverBudget == 2 );
	assert( s.byStage[0].samples == 1 && s.byStage[1].samples == 1 && s.byStage[2].samples == 0 );
}

void heldFrames() {
	ExportStats lower( 7 );
	const double bound = FrameStats::standalone().floorMs();
	const double costs[] = { bound, bound + .000002, bound + .0000005, 35., 36., 37., 18. };
	for ( unsigned i = 0; i < 7; ++i )
		lower.add( i, i, i % 2, costs[i] );
	auto run = lower.summary();
	assert( run.all.overFloor == 4 && run.byStage[0].overFloor == 1 && run.byStage[1].overFloor == 3 );
	assert( run.longestOverFloor == 3 && run.floorFirstFrame == 3 );
	ExportStats single( 1 );
	single.add( 0, 0, 4, 7 );
	const auto s = single.summary();
	assert( s.all.samples == 1 && s.all.worstFrame == 0 && s.all.worstTick == 0 && s.worstStage == 4 );
	assert( s.all.medianMs == 7 && s.all.p95Ms == 7 && s.all.p99Ms == 7 && !s.longestOverBudget );
	assert( s.byStage[4].peakMs == 7 && !s.byStage[4].overBudget );
	for ( unsigned stage = 0; stage < 4; ++stage )
		assert( !s.byStage[stage].samples && !s.byStage[stage].overBudget );

	constexpr double budget = 1000. / 60.;
	ExportStats held( 3 );
	held.add( 0, 42, 3, budget );
	held.add( 1, 42, 3, budget + .0000005 );
	held.add( 2, 42, 4, budget + .000002 );
	const auto h = held.summary();
	assert( h.all.overBudget == 1 && h.longestOverBudget == 1 && h.longestFirstFrame == 2 );
	assert( h.all.worstTick == 42 && h.all.worstFrame == 2 && h.worstStage == 4 );
}

void crossingStages() {
	constexpr double ms[] = { 18, 17, 10, 20, 23, 23, 16, 17 };
	constexpr unsigned stage[] = { 0, 1, 2, 3, 4, 3, 4, 2 };
	ExportStats stats( std::size( ms ) );
	constexpr std::uint64_t start = 1ULL << 40;
	for ( std::size_t i = 0; i < std::size( ms ); ++i )
		stats.add( i, start + 2 * i, stage[i], ms[i] );
	for ( int repeat = 0; repeat < 2; ++repeat ) {
		const auto s = stats.summary();
		assert( s.all.samples == 8 && s.all.overBudget == 6 && s.all.peakMs == 23 );
		assert( s.all.medianMs == 17 && s.all.p95Ms == 23 && s.all.p99Ms == 23 );
		// First tied peak wins. A change in hair detail must not reset a run.
		assert( s.all.worstFrame == 4 && s.all.worstTick == start + 8 && s.worstStage == 4 );
		assert( s.longestOverBudget == 3 && s.longestFirstFrame == 3 );
		assert( s.byStage[3].worstFrame == 5 && s.byStage[3].worstTick == start + 10 );
		assert( s.byStage[3].medianMs == 20 && s.byStage[3].p95Ms == 23 && s.byStage[3].overBudget == 2 );
		assert( s.byStage[4].medianMs == 16 && s.byStage[4].p95Ms == 23 && s.byStage[4].overBudget == 1 );
	}
}

void maximumTrace() {
	ExportStats stats( 7200 );
	for ( unsigned i = 0; i < 7200; ++i )
		stats.add( i, 2 * i, i % 5, 7200 - i );
	const auto s = stats.summary();
	assert( s.all.samples == 7200 && s.all.overBudget == 7184 && s.longestOverBudget == 7184 );
	assert( s.all.tailMs == 7193 && s.all.totalMs == 7200. * 7201 / 2. );
	assert( s.all.peakMs == 7200 && s.all.worstFrame == 0 && s.longestFirstFrame == 0 );
	assert( s.all.medianMs == 3600 && s.all.p95Ms == 6840 && s.all.p99Ms == 7128 );
	for ( unsigned stage = 0; stage < 5; ++stage ) {
		const auto& d = s.byStage[stage];
		assert( d.samples == 1440 && d.overBudget == ( stage == 4 ? 1436 : 1437 ) );
		assert( d.peakMs == 7200 - stage && d.worstFrame == stage && d.worstTick == 2 * stage );
		assert( d.medianMs == 3600 - stage && d.p95Ms == 6840 - stage && d.p99Ms == 7130 - stage );
	}
}
} // namespace

int main() {
	{
		using namespace engine::core;
		auto registry = game::orra::runtime::projectRegistry();
		registry->setGameOverrideJson( "Runtime/FrameStats", R"({
            "target_fps":40.0, "floor_fps":24.0, "tolerance_ms":0.002
        })" );
		const auto config = *requireConfigOrThrow( FrameStats::Profile::loadDefaultConfig( *registry ) );
		ExportStats film( 4, config );
		film.add( 0, 0, 0, 25.001 );
		film.add( 1, 2, 1, 25.003 );
		film.add( 2, 4, 0, 31. );
		film.add( 3, 6, 0, 42. );
		auto result = film.report( false );
		assert( result.all.overBudget == 3 && result.all.overFloor == 1 );
	}
	rejectedFrames();
	heldFrames();
	crossingStages();
	maximumTrace();
}
