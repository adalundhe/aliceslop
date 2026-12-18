#pragma once
#include "Engine/Core/Config.hpp"
#include "Engine/Core/SimulationTime.hpp"
#include "Engine/Telemetry/Profiler.hpp"
#include "Game/Runtime/ProjectConfig.hpp"
#ifdef __OBJC__
#import <Metal/Metal.h>
#endif
#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstdio>
#include <memory>
#include <mutex>
#include <stdexcept>
#include <vector>

namespace game::orra::runtime {

struct FrameStatsConfig {
	double frameMs() const { return 1000. / targetFps; }
	double tickMs() const { return 1000. / simulationHz; }
	double floorMs() const { return 1000. / floorFps; }
	uint32_t historyCapacity = 7200u;
	uint32_t callbackQueueDepth = 32u;
	double targetFps = 60.0;
	double simulationHz = ::engine::core::SimulationHz;
	double floorFps = 30.0;
	double toleranceMs = 0.000001;
	uint32_t maxTicksPerFrameBudget = 2u;
	uint32_t maxTicksPerFrameFloor = 4u;
	uint32_t shutdownWaitMs = 100u;

	[[nodiscard]] static ::engine::core::ConfigResult<FrameStatsConfig>
	fromConfig( const ::engine::core::ConfigObject& obj, std::string_view filePath ) {
		FrameStatsConfig cfg{};
		::engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		cfg.historyCapacity = r.requireUint( "history_capacity", 60u, 1000000u );
		cfg.callbackQueueDepth = r.requireUint( "callback_queue_depth", 4u, 256u );
		cfg.targetFps = r.requireDouble( "target_fps", 15.0, 240.0 );
		cfg.simulationHz = r.requireDouble( "simulation_hz", 30.0, 480.0 );
		cfg.floorFps = r.requireDouble( "floor_fps", 10.0, 120.0 );
		cfg.toleranceMs = r.requireDouble( "tolerance_ms", 0.0, 1.0 );
		cfg.maxTicksPerFrameBudget = r.requireUint( "max_ticks_per_frame_budget", 1u, 16u );
		cfg.maxTicksPerFrameFloor = r.requireUint( "max_ticks_per_frame_floor", 1u, 32u );
		cfg.shutdownWaitMs = r.requireUint( "shutdown_wait_ms", 0u, 5000u );
		using enum ::engine::core::ConfigErrorCode;
		if ( cfg.floorFps > cfg.targetFps )
			r.fail( RangeViolation, "floor_fps", "floor exceeds the target" );
		if ( cfg.maxTicksPerFrameFloor < cfg.maxTicksPerFrameBudget )
			r.fail( RangeViolation, "max_ticks_per_frame_floor", "floor admits fewer ticks than the target" );
		if ( auto status = r.finishStrict(); !status )
			return ::engine::core::configErr<FrameStatsConfig>( std::move( status ).error() );
		return ::engine::core::configOk<FrameStatsConfig>( cfg );
	}

	[[nodiscard]] static ::engine::core::ConfigResult<const FrameStatsConfig*>
	loadDefaultConfig( ::engine::core::ConfigRegistry& registry ) {
		return registry.loadGame<FrameStatsConfig>( "Runtime/FrameStats" );
	}
};

} // namespace game::orra::runtime

// Metal callbacks capture only the shared monitor and this submission's
// receipt. Never read the current simulation tick on a callback thread.
class FrameStats {
public:
	using Count = unsigned long long;
	using Profile = game::orra::runtime::FrameStatsConfig;
	const Profile profile;
	static const Profile& standalone() {
		static const Profile limits = [] {
			auto registry = game::orra::runtime::projectRegistry();
			return *engine::core::requireConfigOrThrow( Profile::loadDefaultConfig( *registry ) );
		}();
		return limits;
	}

	explicit FrameStats( const Profile& config = standalone() )
		: profile( config ), queue( profile.callbackQueueDepth ), display( profile ), gpu( profile ) {
		if ( queue.empty() || !profile.historyCapacity )
			throw std::invalid_argument( "Frame telemetry requires nonempty history and callback windows" );
		totals.motion.profile = profile;
	}
	struct Receipt {
		Count frame = 0, tick = 0;
		bool resumed = false;
	};
	// Group every submission with the picture that consumed it. Command
	// intervals can overlap. Their sum is a workload measure, never a
	// replacement for the independently observed display intervals.
	struct Commands {
		enum Kind { Render, Stream, Readback, Upload };
		struct Part {
			Count count = 0;
			double ms = 0;
		};
		std::array<Part, 4> parts{};
		Count invalid = 0, errors = 0;
		double add( Kind kind, double start, double end, bool error = false ) {
			auto& part = parts[kind];
			++part.count;
			const double ms = ( end - start ) * 1000.;
			if ( error )
				++errors;
			else if ( !( start > 0 && ms > 0 && std::isfinite( ms ) ) )
				++invalid;
			else {
				part.ms += ms;
				return ms;
			}
			return 0;
		}
		double record( Kind kind, double start, double end, bool failed,
					   ::engine::telemetry::Profiler& profiler, double epoch ) {
			static constexpr const char* labels[] = { "SaintOrra.Render", "SaintOrra.StreetAcceleration",
													  "SaintOrra.Readback", "SaintOrra.MipUpload" };
			const double ms = add( kind, start, end, failed );
			if ( ms > 0 && start >= epoch && end - epoch < double( UINT64_MAX ) / 1.e9 )
				profiler.recordGpuPass( labels[kind], uint64_t( ( start - epoch ) * 1.e9 ),
										uint64_t( ( end - epoch ) * 1.e9 ) );
			return ms;
		}
		Count count() const {
			Count result = 0;
			for ( const auto& part : parts )
				result += part.count;
			return result;
		}
		double totalMs() const {
			double result = 0;
			for ( const auto& part : parts )
				result += part.ms;
			return result;
		}
		bool validFrame() const {
			return parts[Render].count && !invalid && !errors && std::isfinite( totalMs() ) && totalMs() > 0;
		}
		void merge( const Commands& other ) {
			for ( size_t i = 0; i < parts.size(); ++i ) {
				parts[i].count += other.parts[i].count;
				parts[i].ms += other.parts[i].ms;
			}
			errors += other.errors;
			invalid += other.invalid;
		}
		void report( const char* scope ) const {
			std::fprintf(
				stderr,
				"%s GPU submissions %llu sum %.3f ms (overlap possible), render %llu/%.3f ms, "
				"stream %llu/%.3f ms, readback %llu/%.3f ms, upload %llu/%.3f ms, invalid %llu, failed %llu\n",
				scope, count(), totalMs(), parts[Render].count, parts[Render].ms, parts[Stream].count,
				parts[Stream].ms, parts[Readback].count, parts[Readback].ms, parts[Upload].count,
				parts[Upload].ms, invalid, errors );
		}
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
		Profile profile;
		Count firstTick = 0, repeats = 0, regressions = 0, maxStepTicks = 0;
		double maxHoldMs = 0, maxDriftMs = 0;
		Receipt worstStep, worstHold, worstDrift;
		// The measured route starts at tick zero. A 60 Hz picture may
		// advance at most two 120 Hz ticks. Faster displays may repeat a
		// tick if the total time showing it still fits in one frame.
		// Compare elapsed presentation time with simulation time at
		// every picture. Allow one tick for sampling a continuous clock
		// at integer ticks. This does not measure startup latency.
		bool continuous() const { return continuous( profile.maxTicksPerFrameBudget ); }
		bool continuous( Count ticksPerFrame ) const {
			return !firstTick && !regressions && maxStepTicks <= ticksPerFrame &&
				   maxHoldMs <= profile.tickMs() * ticksPerFrame + profile.toleranceMs &&
				   maxDriftMs <= profile.tickMs() + profile.toleranceMs;
		}
	};
	struct Summary {
		Count submitted = 0, completed = 0, failed = 0, missingDrawable = 0;
		Count presented = 0, dropped = 0, invalidStamp = 0, nonmonotonic = 0;
		Count invalidGpu = 0, pendingDisplay = 0, pendingGpu = 0;
		Count reordered = 0, expired = 0, late = 0, recovered = 0, resumes = 0;
		Count processPeakBytes = 0, metalPeakBytes = 0, processSamples = 0;
		Distribution display, gpu;
		Commands commands;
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
		// Each profile defines both interval and simulation-step limits.
		bool uninterrupted( Count finalTick ) const {
			return observed( finalTick ) && !dropped && !missingDrawable && !resumes && !recovered &&
				   submitted > 1 && display.samples == submitted - 1 && finalTick > 0;
		}
		bool metFloor( Count finalTick ) const {
			return uninterrupted( finalTick ) && !display.overFloor && !gpu.overFloor &&
				   motion.continuous( motion.profile.maxTicksPerFrameFloor );
		}
		// Strict budget coverage across the whole run. Only the first picture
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
		Commands work;
		work.add( Commands::Render, start, end, error );
		complete( receipt, work );
	}

	void complete( Receipt receipt, const Commands& work ) {
		std::lock_guard guard( mutex );
		++totals.completed;
		totals.commands.merge( work );
		if ( work.errors )
			++failed;
		else if ( !work.validFrame() )
			++totals.invalidGpu;
		else
			gpu.add( work.totalMs(), receipt );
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
		// Only the configured callback window remains. Preserve each contiguous run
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
		const Summary s = snapshot( std::chrono::milliseconds( profile.shutdownWaitMs ) );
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
		s.commands.report( "Window" );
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
		std::vector<double> ring;
		double budget, floor;
		explicit Samples( const Profile& config )
			: ring( config.historyCapacity ), budget( config.frameMs() + config.toleranceMs ),
			  floor( config.floorMs() + config.toleranceMs ) {}
		void add( double ms, Receipt receipt ) {
			ring[lifetime.samples++ % ring.size()] = ms;
			// Count intervals above the configured budget.
			if ( ms > budget )
				++lifetime.overBudget;
			if ( ms > floor )
				++lifetime.overFloor;
			if ( ms > lifetime.peakMs ) {
				lifetime.peakMs = ms;
				lifetime.worst = receipt;
			}
		}
		// Sort only a snapshot copy. The live ring retains insertion order.
		Distribution summarize() {
			auto result = lifetime;
			const std::size_t n = std::min<Count>( result.samples, ring.size() );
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
			const double drift = std::abs( ticks * m.profile.tickMs() - ( item.seconds - start ) * 1000. );
			if ( drift > m.maxDriftMs ) {
				m.maxDriftMs = drift;
				m.worstDrift = item.receipt;
			}
			seconds = item.seconds;
		}
	};
	bool resuming = false;
	std::vector<Stamp> queue;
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
	void print( const char* label, const Distribution& d ) const {
		if ( !d.samples ) {
			std::fprintf( stderr, "%s n=0, no valid samples\n", label );
			return;
		}
		std::fprintf( stderr,
					  "%s n=%zu median %.3f ms p95 %.3f ms p99 %.3f ms. Lifetime n=%llu over 1/%g s %llu peak "
					  "%.3f ms at frame %llu tick %llu\n",
					  label, d.window, d.medianMs, d.p95Ms, d.p99Ms, d.samples, profile.targetFps, d.overBudget,
					  d.peakMs, d.worst.frame, d.worst.tick );
		std::fprintf( stderr, "%s p99.9 %.3f ms. Lifetime over 1/%g s %llu of %llu\n", label, d.p999Ms,
					  profile.floorFps, d.overFloor, d.samples );
	}
};

namespace game::orra::runtime {
#ifdef __OBJC__
// Street builds and renders share a command queue. Detach the preceding
// builds at submission, then read their timestamps when the final command
// finishes. The callback owns the detached batch and never touches Engine.
struct MetalSubmissions {
	using Command = id<MTLCommandBuffer>;
	using Work = ::FrameStats::Commands;
	std::shared_ptr<::engine::telemetry::Profiler> profiler;
	double epoch;
	NSMutableArray<Command>* pending = nil;
	Work finished{};

	double measure( Work& work, Work::Kind kind, Command command ) const {
		return work.record( kind, command.GPUStartTime, command.GPUEndTime,
							command.status != MTLCommandBufferStatusCompleted, *profiler, epoch );
	}
	void stream( Command command ) {
		if ( !command )
			return;
		// Input commissioning can cross many windows before the first draw.
		// Release completed buffers as we go, without waiting on live play.
		while ( pending.count && pending.firstObject.status >= MTLCommandBufferStatusCompleted ) {
			measure( finished, Work::Stream, pending.firstObject );
			[pending removeObjectAtIndex:0];
		}
		if ( !pending )
			pending = [NSMutableArray array];
		[pending addObject:command];
	}
	MetalSubmissions take() {
		auto detached = *this;
		pending = nil;
		finished = {};
		return detached;
	}
	Work streams() const {
		Work work = finished;
		for ( Command command in pending )
			measure( work, Work::Stream, command );
		return work;
	}
	void report( const char* scope, Work::Kind kind, Command command ) const {
		Work work;
		measure( work, kind, command );
		work.report( scope );
		if ( work.errors || work.invalid )
			throw std::runtime_error( "Incomplete GPU submission timing" );
	}
	// Initialization or shutdown only. Keep these submissions separate
	// from the workload of individual presented or recorded pictures.
	void flush( const char* scope ) {
		if ( !pending.count && !finished.count() )
			return;
		for ( Command command in pending )
			[command waitUntilCompleted];
		const auto work = take().streams();
		work.report( scope );
		if ( work.errors || work.invalid )
			throw std::runtime_error( "Incomplete street build timing" );
	}
};
#endif

// Only hardware intervals belong in the GPU ring. Keep summary
// percentiles in the report, so they never count as extra passes.
inline void recordFrameStatsToProfiler( const ::FrameStats::Summary& summary,
										::engine::telemetry::Profiler& profiler ) noexcept {
	constexpr double kNsPerMs = 1'000'000.0;
	if ( summary.display.samples > 0 ) {
		const uint64_t dispP99Ns = static_cast<uint64_t>( std::max( 0.0, summary.display.p99Ms ) * kNsPerMs );
		const bool clean = summary.metFloor( summary.lastPresented.tick );
		profiler.recordCausal( static_cast<uint64_t>( summary.lastPresented.tick ), "FrameStats",
							   "DisplayCadenceP99", ::engine::ecs::Entity{}, dispP99Ns, clean );
	}
}

} // namespace game::orra::runtime
