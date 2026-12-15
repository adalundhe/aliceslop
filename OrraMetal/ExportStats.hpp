#pragma once
#include "FrameStats.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <stdexcept>
#include <vector>

namespace orra {
// Offline whole-frame GPU durations grouped by the groom selected at render.
// A stage groups pictures. It does not isolate the cost of drawing the hair.
class ExportStats {
public:
	static constexpr std::size_t capacity = 7200;
	struct Distribution {
		std::size_t samples = 0, overBudget = 0, overFloor = 0, worstFrame = 0;
		std::uint64_t worstTick = 0;
		double medianMs = 0, p95Ms = 0, p99Ms = 0, tailMs = 0, totalMs = 0, peakMs = 0;
	};
	struct Summary {
		Distribution all;
		std::array<Distribution, 5> byStage;
		std::size_t longestOverBudget = 0, longestFirstFrame = 0;
		std::size_t longestOverFloor = 0, floorFirstFrame = 0;
		unsigned worstStage = 0;
	};

	explicit ExportStats( std::size_t count ) {
		if ( !count || count > capacity )
			throw std::invalid_argument( "Export length must be 1 to 7200 frames" );
		trace.resize( count );
	}

	void add( std::size_t frame, std::uint64_t tick, unsigned stage, double ms ) {
		// Held pictures can share a tick. A replay can end on an odd tick.
		if ( frame != totals.all.samples || frame >= trace.size() || tick < previousTick )
			throw std::invalid_argument( "Out-of-order export frame or tick" );
		if ( stage >= totals.byStage.size() || !std::isfinite( ms ) || ms <= 0 )
			throw std::invalid_argument( "Invalid export hair stage or GPU duration" );
		trace[frame] = { ms, stage };
		previousTick = tick;
		// Match FrameStats' 1 ns tolerance for host timestamp cancellation.
		const bool over = ms > FrameStats::frameMs + FrameStats::toleranceMs;
		const bool below = ms > FrameStats::floorMs + FrameStats::toleranceMs;
		for ( auto* d : { &totals.all, &totals.byStage[stage] } ) {
			++d->samples;
			d->totalMs += ms;
			d->overBudget += over;
			d->overFloor += below;
			if ( ms > d->peakMs ) {
				d->peakMs = ms;
				d->worstFrame = frame;
				d->worstTick = tick;
			}
		}
		floorStreak = below ? floorStreak + 1 : 0;
		if ( floorStreak > totals.longestOverFloor ) {
			totals.longestOverFloor = floorStreak;
			totals.floorFirstFrame = frame + 1 - floorStreak;
		}
		streak = over ? streak + 1 : 0;
		if ( streak > totals.longestOverBudget ) {
			totals.longestOverBudget = streak;
			totals.longestFirstFrame = frame + 1 - streak;
		}
	}

	Summary summary() const {
		if ( trace.empty() || totals.all.samples != trace.size() )
			throw std::logic_error( "Incomplete export GPU trace" );
		Summary s = totals;
		s.worstStage = trace[s.all.worstFrame].stage;
		// Reuse one bounded scratch array after rendering. Keep trace in frame order.
		std::vector<double> sorted;
		sorted.reserve( trace.size() );
		for ( const auto& sample : trace )
			sorted.push_back( sample.ms );
		ranks( s.all, sorted );
		for ( unsigned stage = 0; stage < s.byStage.size(); ++stage ) {
			if ( !s.byStage[stage].samples )
				continue;
			sorted.clear();
			for ( const auto& sample : trace )
				if ( sample.stage == stage )
					sorted.push_back( sample.ms );
			ranks( s.byStage[stage], sorted );
		}
		return s;
	}

	Summary report( bool isolated ) const {
		const Summary s = summary();
		std::fprintf( stderr, "Offline %s, whole frames, zero-based indices, no display timing\n",
					  isolated ? "sum of isolated GPU passes" : "GPU durations" );
		std::fprintf( stderr, "All frames " );
		print( s.all );
		std::fprintf( stderr, "GPU over 1/30 s %zu of %zu, longest run %zu frames", s.all.overFloor,
					  s.all.samples, s.longestOverFloor );
		if ( s.longestOverFloor )
			std::fprintf( stderr, " starting at frame %zu", s.floorFirstFrame );
		std::fprintf( stderr, "\n" );
		std::fprintf( stderr, "Hair stage at peak %u, longest run over 1/60 s %zu frames", s.worstStage,
					  s.longestOverBudget );
		if ( s.longestOverBudget )
			std::fprintf( stderr, " starting at frame %zu", s.longestFirstFrame );
		std::fprintf( stderr, "\n" );
		for ( unsigned stage = 0; stage < s.byStage.size(); ++stage ) {
			std::fprintf( stderr, "Hair stage %u ", stage );
			print( s.byStage[stage] );
		}
		return s;
	}

private:
	struct Sample {
		double ms;
		unsigned stage;
	};
	std::vector<Sample> trace;
	Summary totals;
	std::uint64_t previousTick = 0;
	std::size_t streak = 0, floorStreak = 0;

	static void ranks( Distribution& d, std::vector<double>& sorted ) {
		std::sort( sorted.begin(), sorted.end() );
		d.medianMs = sorted[FrameStats::percentileIndex( sorted.size(), 50 )];
		d.p95Ms = sorted[FrameStats::percentileIndex( sorted.size(), 95 )];
		d.p99Ms = sorted[FrameStats::percentileIndex( sorted.size(), 99 )];
		// ceil(.999*n)-1, including n<1000 where this is the peak.
		d.tailMs = sorted[sorted.size() - 1 - sorted.size() / 1000];
	}
	static void print( const Distribution& d ) {
		if ( !d.samples ) {
			std::fprintf( stderr, "n=0\n" );
			return;
		}
		std::fprintf( stderr,
					  "n=%zu median %.3f ms p95 %.3f ms p99 %.3f ms over 1/60 s %zu peak %.3f ms at frame %zu "
					  "tick %llu p99.9 %.3f ms total %.3f ms\n",
					  d.samples, d.medianMs, d.p95Ms, d.p99Ms, d.overBudget, d.peakMs, d.worstFrame,
					  static_cast<unsigned long long>( d.worstTick ), d.tailMs, d.totalMs );
	}
};
} // namespace orra
