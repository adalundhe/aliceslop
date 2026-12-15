#pragma once
#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstdio>
#include <mutex>
#include <stdexcept>

// Metal callbacks capture only the shared monitor and this submission's
// receipt. Never read the current simulation tick on a callback thread.
class FrameStats {
public:
	using Count = unsigned long long;
	static constexpr std::size_t capacity = 60 * 120;
	// Allow 1 ns for cancellation when subtracting host timestamps.
	static constexpr double toleranceMs = .000001;
	static constexpr double frameMs = 1000. / 60., tickMs = 1000. / 120., floorMs = 1000. / 30.;
	struct Receipt {
		Count frame = 0, tick = 0;
		bool resumed = false;
	};
	// Nearest rank in a nonempty, ascending sequence. Split the product
	// to keep the calculation exact even for very large sample counts.
	static constexpr std::size_t percentileIndex( std::size_t n, unsigned percent ) {
		if ( !n || !percent || percent > 100 )
			throw std::invalid_argument( "Invalid sample count or percentile" );
		return ( n / 100 ) * percent + ( ( n % 100 ) * percent + 99 ) / 100 - 1;
	}
	struct Distribution {
		Count samples = 0, overBudget = 0, overFloor = 0;
		double peakMs = 0;
		Receipt worst;
		std::size_t window = 0;
		double medianMs = 0, p95Ms = 0, p99Ms = 0, p999Ms = 0;
	};
	struct Motion {
		Count firstTick = 0, repeats = 0, regressions = 0, maxStepTicks = 0;
		double maxHoldMs = 0, maxDriftMs = 0;
		Receipt worstStep, worstHold, worstDrift;
		// The measured route starts at tick zero. A 60 Hz picture may
		// advance at most two 120 Hz ticks. Faster displays may repeat a
		// tick if the total time showing it still fits in one frame.
		// Compare elapsed presentation time with simulation time at
		// every picture. Allow one tick for sampling a continuous clock
		// at integer ticks. This does not measure startup latency.
		bool continuous( Count ticksPerFrame = 2 ) const {
			return !firstTick && !regressions && maxStepTicks <= ticksPerFrame &&
				   maxHoldMs <= tickMs * ticksPerFrame + toleranceMs && maxDriftMs <= tickMs + toleranceMs;
		}
	};
	struct Summary {
		Count submitted = 0, completed = 0, failed = 0, missingDrawable = 0;
		Count presented = 0, dropped = 0, invalidStamp = 0, nonmonotonic = 0;
		Count invalidGpu = 0, pendingDisplay = 0, pendingGpu = 0;
		Count reordered = 0, expired = 0, late = 0, recovered = 0, resumes = 0;
		Count processPeakBytes = 0, metalPeakBytes = 0, processSamples = 0;
		Distribution display, gpu;
		Motion motion;
		Receipt lastPresented;
		// A reported drop is a known outcome. Keep its cost in the next
		// interval. Missing or damaged evidence cannot certify a timed run.
		bool observed( Count finalTick ) const {
			return display.samples > 0 && lastPresented.frame == submitted && lastPresented.tick == finalTick &&
				   completed == submitted && gpu.samples == submitted && presented + dropped == submitted &&
				   !failed && !pendingGpu && !pendingDisplay && !invalidGpu && !invalidStamp && !nonmonotonic &&
				   !expired && !late;
		}
		// Strict coverage at both budgets uses the same lifetime receipts.
		// A 30 Hz floor allows four ticks between adjacent presentations.
		bool uninterrupted( Count finalTick ) const {
			return observed( finalTick ) && !dropped && !missingDrawable && !resumes && !recovered &&
				   submitted > 1 && display.samples == submitted - 1 && finalTick > 0;
		}
		bool metFloor( Count finalTick ) const {
			return uninterrupted( finalTick ) && !display.overFloor && !gpu.overFloor && motion.continuous( 4 );
		}
		// Strict 60 Hz coverage across the whole run. Only the first picture
		// lacks a preceding interval. An export pause breaks this guarantee.
		bool metBudget( Count finalTick ) const {
			return uninterrupted( finalTick ) && !display.overBudget && !gpu.overBudget && motion.continuous();
		}
	};

	std::atomic<Count> failed{ 0 };

	// The last pre-export drawable may still be awaiting presentation.
	// Break the interval when the first resumed receipt reaches the front.
	void markResume() {
		std::lock_guard guard( mutex );
		resuming = true;
	}

	Receipt submit( Count tick, Count processBytes, Count metalBytes ) {
		std::lock_guard guard( mutex );
		totals.processPeakBytes = std::max( totals.processPeakBytes, processBytes );
		totals.metalPeakBytes = std::max( totals.metalPeakBytes, metalBytes );
		if ( processBytes )
			++totals.processSamples; // task_info failure returns zero.
		++totals.submitted;
		// Age at most one missing receipt per submission. Do not walk an
		// arbitrarily large gap on a Metal thread when presentation resumes.
		if ( totals.submitted >= nextDisplay + queue.size() ) {
			++totals.expired;
			previous = {};
			++nextDisplay;
			drain();
		}
		Receipt receipt{ totals.submitted, tick, resuming };
		if ( resuming ) {
			++totals.resumes;
			resuming = false;
		}
		return receipt;
	}

	void missDrawable() {
		std::lock_guard guard( mutex );
		++totals.missingDrawable;
	}

	void complete( Receipt receipt, double start, double end, bool error ) {
		std::lock_guard guard( mutex );
		++totals.completed;
		const double ms = ( end - start ) * 1000.;
		if ( error )
			++failed;
		else if ( !( start > 0 && ms > 0 && std::isfinite( ms ) ) )
			++totals.invalidGpu;
		else
			gpu.add( ms, receipt );
		changed.notify_all();
	}

	// The drawable and command each invoke one independent callback per submission.
	// Preserve frame order across short callback delays. If a receipt never
	// arrives, resume after a bounded gap without inventing a long interval.
	void present( Receipt receipt, double stamp ) {
		std::lock_guard guard( mutex );
		++callbacks;
		if ( receipt.frame < nextDisplay ) {
			++totals.late;
		} else {
			if ( receipt.frame != nextDisplay )
				++totals.reordered;
			queue[receipt.frame % queue.size()] = { receipt, stamp };
			drain();
		}
		changed.notify_all();
	}
	unsigned presented() const {
		std::lock_guard guard( mutex );
		return static_cast<unsigned>( totals.presented );
	}

	// Only call after submission stops. A GPU wait doesn't drain the
	// presentation handlers. A minimized window must never block shutdown.
	Summary snapshot( std::chrono::milliseconds wait = {} ) {
		std::unique_lock lock( mutex );
		if ( wait.count() > 0 )
			changed.wait_for( lock, wait, [&] {
				return callbacks >= totals.submitted && totals.completed >= totals.submitted;
			} );
		Summary s = totals;
		s.failed = failed.load();
		s.pendingDisplay = s.submitted - std::min( s.submitted, callbacks );
		s.pendingGpu = s.submitted - std::min( s.submitted, s.completed );
		auto intervals = display;
		auto durations = gpu;
		// At most 32 submissions remain. Preserve each contiguous run
		// after a missing callback. A later receipt can still fill the
		// hole in the live monitor, so finalize only the copied samples.
		auto last = previous;
		for ( auto frame = nextDisplay; frame <= s.submitted; ++frame ) {
			const auto& item = queue[frame % queue.size()];
			if ( item.receipt.frame != frame ) {
				last = {};
				continue;
			}
			++s.recovered;
			consume( s, intervals, last, item );
		}
		lock.unlock();
		s.display = intervals.summarize();
		s.gpu = durations.summarize();
		return s;
	}

	Summary report() {
		const Summary s = snapshot( std::chrono::milliseconds( 100 ) );
		std::fprintf(
			stderr,
			"Window submitted %llu, completed %llu, failed %llu, presented %llu, missing drawable %llu\n",
			s.submitted, s.completed, s.failed, s.presented, s.missingDrawable );
		std::fprintf( stderr,
					  "Presentation dropped %llu, invalid %llu, nonmonotonic %llu, reordered %llu, expired "
					  "%llu, late %llu, recovered after gaps %llu, pending %llu, resumes %llu. "
					  "GPU invalid %llu, pending %llu\n",
					  s.dropped, s.invalidStamp, s.nonmonotonic, s.reordered, s.expired, s.late, s.recovered,
					  s.pendingDisplay, s.resumes, s.invalidGpu, s.pendingGpu );
		std::fprintf( stderr, "Peak samples at submission, process %.1f MiB (%llu valid), Metal %.1f MiB\n",
					  s.processPeakBytes / 1048576., s.processSamples, s.metalPeakBytes / 1048576. );
		print( "Presentation intervals", s.display );
		print( "GPU command durations", s.gpu );
		if ( !s.presented )
			return s;
		const auto& m = s.motion;
		std::fprintf( stderr,
					  "Presented motion starts at tick %llu, repeats %llu, regressions %llu. "
					  "Largest step %llu ticks at frame %llu, longest hold %.3f ms at frame %llu, "
					  "peak clock drift %.3f ms at frame %llu\n",
					  m.firstTick, m.repeats, m.regressions, m.maxStepTicks, m.worstStep.frame, m.maxHoldMs,
					  m.worstHold.frame, m.maxDriftMs, m.worstDrift.frame );
		return s;
	}

private:
	struct Samples {
		Distribution lifetime;
		std::array<double, capacity> ring{};
		void add( double ms, Receipt receipt ) {
			ring[lifetime.samples++ % capacity] = ms;
			// Count intervals above the 60 Hz budget, not inferred lost vsyncs.
			if ( ms > frameMs + toleranceMs )
				++lifetime.overBudget;
			if ( ms > floorMs + toleranceMs )
				++lifetime.overFloor;
			if ( ms > lifetime.peakMs ) {
				lifetime.peakMs = ms;
				lifetime.worst = receipt;
			}
		}
		// Sort only a snapshot copy. The live ring retains insertion order.
		Distribution summarize() {
			auto result = lifetime;
			const std::size_t n = std::min<Count>( result.samples, capacity );
			if ( !n )
				return result;
			std::sort( ring.begin(), ring.begin() + n );
			result.window = n;
			result.medianMs = ring[percentileIndex( n, 50 )];
			result.p95Ms = ring[percentileIndex( n, 95 )];
			result.p99Ms = ring[percentileIndex( n, 99 )];
			result.p999Ms = ring[n - 1 - n / 1000];
			return result;
		}
	};
	struct Stamp {
		Receipt receipt;
		double seconds = 0;
	};
	// Start a fresh clock after a missing callback or a blocking export.
	// Lifetime maxima survive even when the percentile rings wrap.
	struct Timeline {
		double seconds = 0, start = 0, changed = 0;
		Count startTick = 0;
		void advance( Summary& summary, const Stamp& item ) {
			auto& m = summary.motion;
			const Count tick = item.receipt.tick;
			if ( !summary.presented )
				m.firstTick = tick;
			if ( !seconds ) {
				seconds = start = changed = item.seconds;
				startTick = tick;
				return;
			}
			const Count prior = summary.lastPresented.tick;
			if ( tick < prior )
				++m.regressions;
			else if ( tick == prior )
				++m.repeats;
			else if ( tick - prior > m.maxStepTicks ) {
				m.maxStepTicks = tick - prior;
				m.worstStep = item.receipt;
			}
			const double hold = ( item.seconds - changed ) * 1000.;
			if ( hold > m.maxHoldMs ) {
				m.maxHoldMs = hold;
				m.worstHold = item.receipt;
			}
			if ( tick != prior )
				changed = item.seconds;
			const double ticks = tick >= startTick ? double( tick - startTick ) : -double( startTick - tick );
			const double drift = std::abs( ticks * tickMs - ( item.seconds - start ) * 1000. );
			if ( drift > m.maxDriftMs ) {
				m.maxDriftMs = drift;
				m.worstDrift = item.receipt;
			}
			seconds = item.seconds;
		}
	};
	bool resuming = false;
	std::array<Stamp, 32> queue{};
	Count nextDisplay = 1, callbacks = 0;
	Timeline previous;
	Samples display, gpu;
	Summary totals;
	mutable std::mutex mutex;
	std::condition_variable changed;

	void drain() {
		while ( true ) {
			const auto& item = queue[nextDisplay % queue.size()];
			if ( item.receipt.frame != nextDisplay )
				return;
			consume( totals, display, previous, item );
			++nextDisplay;
		}
	}
	static void consume( Summary& summary, Samples& intervals, Timeline& last, const Stamp& item ) {
		if ( item.receipt.resumed )
			last = {};
		const double ms = ( item.seconds - last.seconds ) * 1000.;
		if ( item.seconds == 0 )
			++summary.dropped;
		else if ( item.seconds < 0 || !std::isfinite( ms ) )
			++summary.invalidStamp;
		else if ( item.seconds <= last.seconds )
			++summary.nonmonotonic;
		else {
			if ( last.seconds > 0 )
				intervals.add( ms, item.receipt );
			last.advance( summary, item );
			summary.lastPresented = item.receipt;
			++summary.presented;
		}
	}
	static void print( const char* label, const Distribution& d ) {
		if ( !d.samples ) {
			std::fprintf( stderr, "%s n=0, no valid samples\n", label );
			return;
		}
		std::fprintf( stderr,
					  "%s n=%zu median %.3f ms p95 %.3f ms p99 %.3f ms. Lifetime n=%llu over 1/60 s %llu peak "
					  "%.3f ms at frame %llu tick %llu\n",
					  label, d.window, d.medianMs, d.p95Ms, d.p99Ms, d.samples, d.overBudget, d.peakMs,
					  d.worst.frame, d.worst.tick );
		std::fprintf( stderr, "%s p99.9 %.3f ms. Lifetime over 1/30 s %llu of %llu\n", label, d.p999Ms,
					  d.overFloor, d.samples );
	}
};
