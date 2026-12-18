#pragma once

#include "Engine/Core/Config.hpp"
#include "Engine/Core/Units.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <thread>
#include <utility>

namespace engine::render {

inline constexpr uint32_t kFramePacerMinHistoryWindow = 8u;
inline constexpr uint32_t kFramePacerMaxHistoryWindow = 1024u;

enum class FramePacerMode : uint8_t {
	FixedLock = 0,
	Unlocked = 1,
	ProMotionAdaptive = 2,
	DeterministicCapture = 3,
};

[[nodiscard]] constexpr std::string_view framePacerModeName( FramePacerMode mode ) noexcept {
	switch ( mode ) {
		case FramePacerMode::FixedLock:
			return "FixedLock";
		case FramePacerMode::Unlocked:
			return "Unlocked";
		case FramePacerMode::ProMotionAdaptive:
			return "ProMotionAdaptive";
		case FramePacerMode::DeterministicCapture:
			return "DeterministicCapture";
	}
	return "FixedLock";
}

[[nodiscard]] constexpr bool parseFramePacerMode( std::string_view name, FramePacerMode& out ) noexcept {
	if ( name == "FixedLock" ) {
		out = FramePacerMode::FixedLock;
		return true;
	}
	if ( name == "Unlocked" ) {
		out = FramePacerMode::Unlocked;
		return true;
	}
	if ( name == "ProMotionAdaptive" ) {
		out = FramePacerMode::ProMotionAdaptive;
		return true;
	}
	if ( name == "DeterministicCapture" ) {
		out = FramePacerMode::DeterministicCapture;
		return true;
	}
	return false;
}

struct FramePacerConfig {
	FramePacerMode mode = FramePacerMode::FixedLock;
	double targetFps = 60.0;
	double minFps = 30.0;
	double maxFps = 120.0;
	double maxDtSec = 0.05;
	double spinTailUs = 150.0;
	bool enableVsyncPhaseLock = true;
	double captureFps = 60.0;
	uint32_t frameHistoryWindow = 120u;

	[[nodiscard]] bool operator==( const FramePacerConfig& ) const noexcept = default;

	[[nodiscard]] bool isValid() const noexcept {
		if ( static_cast<uint8_t>( mode ) > static_cast<uint8_t>( FramePacerMode::DeterministicCapture ) ) {
			return false;
		}
		if ( !std::isfinite( targetFps ) || targetFps < 15.0 || targetFps > 240.0 ) {
			return false;
		}
		if ( !std::isfinite( minFps ) || minFps < 15.0 || minFps > 240.0 ) {
			return false;
		}
		if ( !std::isfinite( maxFps ) || maxFps < 15.0 || maxFps > 240.0 || minFps > maxFps ) {
			return false;
		}
		if ( !std::isfinite( maxDtSec ) || maxDtSec < 0.001 || maxDtSec > 1.0 ) {
			return false;
		}
		if ( !std::isfinite( spinTailUs ) || spinTailUs < 0.0 || spinTailUs > 2000.0 ) {
			return false;
		}
		if ( !std::isfinite( captureFps ) || captureFps < 1.0 || captureFps > 240.0 ) {
			return false;
		}
		if ( frameHistoryWindow < kFramePacerMinHistoryWindow ||
			 frameHistoryWindow > kFramePacerMaxHistoryWindow ) {
			return false;
		}
		return true;
	}

	[[nodiscard]] static engine::core::ConfigResult<FramePacerConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		FramePacerConfig cfg{};

		const std::string modeStr = r.requireString( "mode" );
		if ( r.ok() && !parseFramePacerMode( modeStr, cfg.mode ) ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "mode",
					"expected one of: FixedLock, Unlocked, ProMotionAdaptive, DeterministicCapture" );
		}
		cfg.targetFps = r.requireDouble( "target_fps", 15.0, 240.0 );
		cfg.minFps = r.requireDouble( "min_fps", 15.0, 240.0 );
		cfg.maxFps = r.requireDouble( "max_fps", 15.0, 240.0 );
		if ( r.ok() && cfg.minFps > cfg.maxFps ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "min_fps", "min_fps must be <= max_fps" );
		}
		cfg.maxDtSec = r.requireDouble( "max_dt_sec", 0.001, 1.0 );
		cfg.spinTailUs = r.requireDouble( "spin_tail_us", 0.0, 2000.0 );
		cfg.enableVsyncPhaseLock = r.requireBool( "enable_vsync_phase_lock" );
		cfg.captureFps = r.requireDouble( "capture_fps", 1.0, 240.0 );
		cfg.frameHistoryWindow =
			r.requireUint( "frame_history_window", kFramePacerMinHistoryWindow, kFramePacerMaxHistoryWindow );

		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<FramePacerConfig>( std::move( st ).error() );
		}
		return engine::core::configOk<FramePacerConfig>( cfg );
	}

	[[nodiscard]] static engine::core::ConfigResult<const FramePacerConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<FramePacerConfig>( "Render/FramePacer" );
	}
};

struct FrameStep {
	double dtSec = 0.0;
	double unclampedDtSec = 0.0;
	double elapsedSec = 0.0;
	double targetFrameMs = 0.0;
	uint64_t frameIndex = 0ull;
	uint64_t timestampNs = 0ull;
	bool requiresDeterministicDrain = false;
	bool overBudget = false;

	[[nodiscard]] constexpr engine::units::Seconds dt() const noexcept {
		return engine::units::Seconds( static_cast<float>( dtSec ) );
	}
};

struct FramePacerStats {
	double p50Ms = 0.0;
	double p95Ms = 0.0;
	double p99Ms = 0.0;
	double meanMs = 0.0;
	double minMs = 0.0;
	double maxMs = 0.0;
	double jitterMs = 0.0;
	double lastFrameMs = 0.0;
	double effectiveFps = 0.0;
	double targetFrameMs = 0.0;
	uint64_t frameIndex = 0ull;
	uint64_t overBudgetCount = 0ull;
	uint32_t sampleCount = 0u;
	FramePacerMode mode = FramePacerMode::FixedLock;
};

namespace detail {

inline void pacerCpuRelax() noexcept {
#if defined( __aarch64__ )
	asm volatile( "yield" ::: "memory" );
#elif defined( __x86_64__ ) || defined( _M_X64 )
	asm volatile( "pause" ::: "memory" );
#else
	std::this_thread::yield();
#endif
}

[[nodiscard]] inline uint64_t pacerSteadyTimePointNs( std::chrono::steady_clock::time_point tp ) noexcept {
	return static_cast<uint64_t>(
		std::chrono::duration_cast<std::chrono::nanoseconds>( tp.time_since_epoch() ).count() );
}

[[nodiscard]] inline uint64_t pacerSteadyNowNs() noexcept {
	return pacerSteadyTimePointNs( std::chrono::steady_clock::now() );
}

} // namespace detail

// Universal engine frame pacer with zero-allocation ring telemetry, hybrid sleep +
// sub-millisecond spin-tail pacing, ProMotion adaptive clamping, and exact constant-dt
// deterministic capture stepping.
// Note: DeterministicCapture intentionally emits unclamped 1.0 / captureFps timesteps
// regardless of maxDtSec so offline captures keep exact drift-free frame timestamps.
class FramePacer {
	// Adaptive ProMotion controller constants:
	// - 20% headroom deadband avoids oscillation between adjacent ProMotion refresh steps.
	// - 0.50 blend converges smoothly toward sustainable/nominal FPS without overshoot.
	// - 0.25 Hz snap epsilon ensures exact recovery to nominal targetFps.
	// - 1 us timing tolerance prevents integer-ns llround quantization from triggering downshifts.
	static constexpr double kAdaptiveHeadroomRatio = 0.80;
	static constexpr double kAdaptiveStepBlend = 0.50;
	static constexpr double kAdaptiveSnapEpsilonFps = 0.25;
	static constexpr double kAdaptiveTimingToleranceMs = 0.001;
	static constexpr uint32_t kAdaptiveMinRecoverFrames = 4u;
	static constexpr uint32_t kAdaptiveRecoverWindowDivisor = 16u;

	FramePacerConfig cfg_{};
	std::array<double, kFramePacerMaxHistoryWindow> frameMsRing_{};

	uint64_t frameIndex_ = 0ull;
	uint64_t overBudgetCount_ = 0ull;
	uint64_t lastFrameStartNs_ = 0ull;
	uint64_t lastPaceExitNs_ = 0ull;
	uint64_t phaseOriginNs_ = 0ull;
	uint64_t nextDeadlineNs_ = 0ull;
	double elapsedSec_ = 0.0;
	double lastFrameMs_ = 0.0;
	double lastWorkMs_ = 0.0;
	double lastGpuWorkMs_ = 0.0;
	double adaptiveTargetFps_ = 60.0;
	uint32_t ringCursor_ = 0u;
	uint32_t ringCount_ = 0u;
	uint32_t adaptiveHeadroomStreak_ = 0u;
	bool hasTimestamp_ = false;
	bool hasPaceExit_ = false;
	bool hasDeadline_ = false;
	bool hasWorkSample_ = false;
	bool hasGpuWorkSample_ = false;
	bool lastPaceRecorded_ = false;
	bool lastPaceOverran_ = false;

	void recordSampleMs( double frameMs ) noexcept {
		const uint32_t window =
			std::clamp( cfg_.frameHistoryWindow, kFramePacerMinHistoryWindow, kFramePacerMaxHistoryWindow );
		frameMsRing_[ringCursor_] = frameMs;
		ringCursor_ = ( ringCursor_ + 1u ) % window;
		if ( ringCount_ < window ) {
			++ringCount_;
		}
		lastFrameMs_ = frameMs;
	}

	void reanchorPhaseGrid( uint64_t anchorNs ) noexcept {
		const uint64_t periodNs = targetFramePeriodNs();
		if ( periodNs > 0ull ) {
			phaseOriginNs_ = anchorNs;
			nextDeadlineNs_ = anchorNs + periodNs;
			hasDeadline_ = true;
		} else {
			hasDeadline_ = false;
		}
	}

	void updateAdaptiveTarget( double workMs, uint64_t anchorNs ) noexcept {
		if ( cfg_.mode != FramePacerMode::ProMotionAdaptive ) {
			return;
		}
		const double prevTarget = adaptiveTargetFps_;
		const double nominalTarget = std::clamp( cfg_.targetFps, cfg_.minFps, cfg_.maxFps );
		const double budgetMs = engine::units::kMsPerSec / adaptiveTargetFps_;
		const double downshiftLimitMs = budgetMs + kAdaptiveTimingToleranceMs;
		if ( workMs > downshiftLimitMs ) {
			adaptiveHeadroomStreak_ = 0u;
			const double sustainableFps = workMs > 0.0 ? ( engine::units::kMsPerSec / workMs ) : cfg_.minFps;
			const double stepped = kAdaptiveStepBlend * ( adaptiveTargetFps_ + sustainableFps );
			adaptiveTargetFps_ = std::clamp( stepped, cfg_.minFps, cfg_.maxFps );
		} else if ( workMs < budgetMs * kAdaptiveHeadroomRatio && adaptiveTargetFps_ < nominalTarget ) {
			++adaptiveHeadroomStreak_;
			const uint32_t recoverFrames = std::max<uint32_t>(
				kAdaptiveMinRecoverFrames, cfg_.frameHistoryWindow / kAdaptiveRecoverWindowDivisor );
			if ( adaptiveHeadroomStreak_ >= recoverFrames ) {
				adaptiveHeadroomStreak_ = 0u;
				double stepped =
					adaptiveTargetFps_ + ( nominalTarget - adaptiveTargetFps_ ) * kAdaptiveStepBlend;
				if ( nominalTarget - stepped <= kAdaptiveSnapEpsilonFps ) {
					stepped = nominalTarget;
				}
				adaptiveTargetFps_ = std::clamp( stepped, cfg_.minFps, nominalTarget );
			}
		} else {
			adaptiveHeadroomStreak_ = 0u;
		}
		if ( adaptiveTargetFps_ != prevTarget ) {
			reanchorPhaseGrid( anchorNs );
		}
	}

	[[nodiscard]] bool beginPace( uint64_t nowNs, uint64_t periodNs, uint64_t& outDeadlineNs ) noexcept {
		if ( hasTimestamp_ ) {
			// Measure full active non-sleep frame duration from the earlier of lastPaceExitNs_
			// (captures GPU-wait stalls before advance()) and lastFrameStartNs_ (captures CPU work).
			const uint64_t workStartNs =
				hasPaceExit_ ? std::min( lastFrameStartNs_, lastPaceExitNs_ ) : lastFrameStartNs_;
			const uint64_t workNs = ( nowNs >= workStartNs ) ? ( nowNs - workStartNs ) : 0ull;
			lastWorkMs_ = static_cast<double>( workNs ) / 1000000.0;
			hasWorkSample_ = true;
		}

		if ( !hasDeadline_ ) {
			phaseOriginNs_ = nowNs;
			nextDeadlineNs_ = nowNs + periodNs;
			hasDeadline_ = true;
		}

		if ( nowNs >= nextDeadlineNs_ ) {
			lastPaceRecorded_ = true;
			lastPaceOverran_ = true;
			lastPaceExitNs_ = nowNs;
			hasPaceExit_ = true;
			if ( cfg_.enableVsyncPhaseLock && nowNs >= phaseOriginNs_ ) {
				const uint64_t elapsed = nowNs - phaseOriginNs_;
				const uint64_t nextSlot = ( elapsed / periodNs ) + 1ull;
				nextDeadlineNs_ = phaseOriginNs_ + nextSlot * periodNs;
			} else {
				nextDeadlineNs_ = nowNs + periodNs;
			}
			return false;
		}

		outDeadlineNs = nextDeadlineNs_;
		return true;
	}

	uint64_t completePace( uint64_t nowNs, uint64_t deadlineNs, uint64_t wakeNs, uint64_t periodNs,
						   uint64_t spinTailNs ) noexcept {
		lastPaceRecorded_ = true;
		lastPaceExitNs_ = wakeNs;
		hasPaceExit_ = true;
		const uint64_t oversleepMarginNs =
			std::min<uint64_t>( periodNs, std::max<uint64_t>( spinTailNs, periodNs / 20ull ) );
		const bool overslept = ( wakeNs > deadlineNs ) && ( ( wakeNs - deadlineNs ) >= oversleepMarginNs );
		lastPaceOverran_ = overslept;

		if ( cfg_.enableVsyncPhaseLock ) {
			nextDeadlineNs_ = deadlineNs + periodNs;
			if ( nextDeadlineNs_ <= wakeNs && wakeNs >= phaseOriginNs_ ) {
				const uint64_t nextSlot = ( ( wakeNs - phaseOriginNs_ ) / periodNs ) + 1ull;
				nextDeadlineNs_ = phaseOriginNs_ + nextSlot * periodNs;
			}
		} else {
			nextDeadlineNs_ = wakeNs + periodNs;
		}
		return wakeNs > nowNs ? ( wakeNs - nowNs ) : 0ull;
	}

public:
	FramePacer() noexcept { reset(); }

	explicit FramePacer( const FramePacerConfig& cfg ) noexcept {
		reset();
		(void)configure( cfg );
	}

	// Validates cfg at the boundary; returns false without mutating live config or state if invalid.
	bool configure( const FramePacerConfig& cfg ) noexcept {
		if ( !cfg.isValid() ) {
			return false;
		}
		cfg_ = cfg;
		reset();
		return true;
	}

	void reset() noexcept {
		frameIndex_ = 0ull;
		overBudgetCount_ = 0ull;
		lastFrameStartNs_ = 0ull;
		lastPaceExitNs_ = 0ull;
		phaseOriginNs_ = 0ull;
		nextDeadlineNs_ = 0ull;
		elapsedSec_ = 0.0;
		lastFrameMs_ = 0.0;
		lastWorkMs_ = 0.0;
		lastGpuWorkMs_ = 0.0;
		adaptiveTargetFps_ = std::clamp( cfg_.targetFps, cfg_.minFps, cfg_.maxFps );
		ringCursor_ = 0u;
		ringCount_ = 0u;
		adaptiveHeadroomStreak_ = 0u;
		hasTimestamp_ = false;
		hasPaceExit_ = false;
		hasDeadline_ = false;
		hasWorkSample_ = false;
		hasGpuWorkSample_ = false;
		lastPaceRecorded_ = false;
		lastPaceOverran_ = false;
	}

	// Optional external GPU command-buffer duration sample (ms) for ProMotionAdaptive load tracking.
	void recordGpuFrameTimeMs( double gpuMs ) noexcept {
		if ( std::isfinite( gpuMs ) && gpuMs > 0.0 ) {
			lastGpuWorkMs_ = gpuMs;
			hasGpuWorkSample_ = true;
		}
	}

	[[nodiscard]] const FramePacerConfig& config() const noexcept { return cfg_; }
	[[nodiscard]] FramePacerMode mode() const noexcept { return cfg_.mode; }
	[[nodiscard]] uint64_t frameIndex() const noexcept { return frameIndex_; }

	[[nodiscard]] bool requiresDeterministicDrain() const noexcept {
		return cfg_.mode == FramePacerMode::DeterministicCapture;
	}

	[[nodiscard]] double effectiveTargetFps() const noexcept {
		switch ( cfg_.mode ) {
			case FramePacerMode::Unlocked:
				return 0.0;
			case FramePacerMode::FixedLock:
				return cfg_.targetFps;
			case FramePacerMode::ProMotionAdaptive:
				return std::clamp( adaptiveTargetFps_, cfg_.minFps, cfg_.maxFps );
			case FramePacerMode::DeterministicCapture:
				return cfg_.captureFps;
		}
		return cfg_.targetFps;
	}

	[[nodiscard]] double targetFrameMs() const noexcept {
		const double fps = effectiveTargetFps();
		return fps > 0.0 ? ( engine::units::kMsPerSec / fps ) : 0.0;
	}

	[[nodiscard]] uint64_t targetFramePeriodNs() const noexcept {
		const double fps = effectiveTargetFps();
		if ( fps <= 0.0 ) {
			return 0ull;
		}
		return static_cast<uint64_t>( std::llround( engine::units::kNsPerSec / fps ) );
	}

	void setAdaptiveTargetFps( double requestedFps ) noexcept {
		if ( !std::isfinite( requestedFps ) ) {
			return;
		}
		const double clamped = std::clamp( requestedFps, cfg_.minFps, cfg_.maxFps );
		if ( clamped != adaptiveTargetFps_ ) {
			adaptiveTargetFps_ = clamped;
			if ( hasTimestamp_ ) {
				reanchorPhaseGrid( lastFrameStartNs_ );
			} else {
				hasDeadline_ = false;
			}
		}
	}

	// Advances one frame using an explicit monotonic timestamp (enables deterministic unit tests
	// and live steady_clock pacing through the exact same state machine).
	[[nodiscard]] FrameStep advanceAt( uint64_t nowNs ) noexcept {
		++frameIndex_;
		FrameStep step{};
		step.frameIndex = frameIndex_;
		step.timestampNs = nowNs;
		step.requiresDeterministicDrain = requiresDeterministicDrain();

		if ( cfg_.mode == FramePacerMode::DeterministicCapture ) {
			const double fixedDtSec = 1.0 / cfg_.captureFps;
			const double fixedMs = engine::units::kMsPerSec / cfg_.captureFps;
			elapsedSec_ = static_cast<double>( frameIndex_ ) / cfg_.captureFps;
			step.dtSec = fixedDtSec;
			step.unclampedDtSec = fixedDtSec;
			step.elapsedSec = elapsedSec_;
			step.targetFrameMs = fixedMs;
			step.overBudget = false;
			recordSampleMs( fixedMs );
			return step;
		}

		const double targetFps = effectiveTargetFps();
		const uint64_t tgtPeriodNs = targetFramePeriodNs();

		double unclampedSec = 0.0;
		uint64_t deltaNs = 0ull;
		if ( !hasTimestamp_ ) {
			hasTimestamp_ = true;
			lastFrameStartNs_ = nowNs;
			if ( tgtPeriodNs > 0ull && !hasDeadline_ ) {
				phaseOriginNs_ = nowNs;
				nextDeadlineNs_ = nowNs + tgtPeriodNs;
				hasDeadline_ = true;
			}
			const double nominalFps = targetFps > 0.0 ? targetFps : cfg_.targetFps;
			unclampedSec = nominalFps > 0.0 ? ( 1.0 / nominalFps ) : ( 1.0 / 60.0 );
			deltaNs = static_cast<uint64_t>( std::llround( unclampedSec * engine::units::kNsPerSec ) );
		} else {
			deltaNs = ( nowNs >= lastFrameStartNs_ ) ? ( nowNs - lastFrameStartNs_ ) : 0ull;
			lastFrameStartNs_ = std::max( lastFrameStartNs_, nowNs );
			unclampedSec = static_cast<double>( deltaNs ) / engine::units::kNsPerSec;
		}

		const double clampedSec = std::clamp( unclampedSec, 0.0, cfg_.maxDtSec );
		elapsedSec_ += clampedSec;

		const double measuredMs = unclampedSec * engine::units::kMsPerSec;
		recordSampleMs( measuredMs );

		const bool paceRecorded = lastPaceRecorded_;
		const bool paceOverran = lastPaceOverran_;
		const bool hadWorkSample = hasWorkSample_;
		const double workMs = lastWorkMs_;
		lastPaceRecorded_ = false;
		lastPaceOverran_ = false;
		hasWorkSample_ = false;

		const bool overBudget = ( tgtPeriodNs > 0ull && frameIndex_ > 1ull ) &&
								( paceRecorded ? paceOverran : ( deltaNs > tgtPeriodNs ) );
		if ( overBudget ) {
			++overBudgetCount_;
		}
		if ( frameIndex_ > 1ull ) {
			// Drive ProMotionAdaptive from non-sleep active work duration (including pre-advance
			// GPU waits) plus optional explicit GPU timing so pacing sleep never traps the rate.
			double adaptiveSampleMs = hadWorkSample ? workMs : measuredMs;
			if ( hasGpuWorkSample_ ) {
				adaptiveSampleMs = std::max( adaptiveSampleMs, lastGpuWorkMs_ );
				hasGpuWorkSample_ = false;
				lastGpuWorkMs_ = 0.0;
			}
			updateAdaptiveTarget( adaptiveSampleMs, lastFrameStartNs_ );
		}

		step.dtSec = clampedSec;
		step.unclampedDtSec = unclampedSec;
		step.elapsedSec = elapsedSec_;
		step.targetFrameMs = targetFrameMs();
		step.overBudget = overBudget;
		return step;
	}

	[[nodiscard]] FrameStep advance() noexcept { return advanceAt( detail::pacerSteadyNowNs() ); }

	// Hybrid sleep_until + sub-millisecond monotonic spin-tail pacing.
	// Returns actual waited nanoseconds (always 0 in Unlocked and DeterministicCapture modes).
	uint64_t paceToNextFrame() noexcept {
		if ( cfg_.mode == FramePacerMode::Unlocked || cfg_.mode == FramePacerMode::DeterministicCapture ) {
			return 0ull;
		}
		const uint64_t periodNs = targetFramePeriodNs();
		if ( periodNs == 0ull ) {
			return 0ull;
		}

		const auto nowTp = std::chrono::steady_clock::now();
		const uint64_t nowNs = detail::pacerSteadyTimePointNs( nowTp );

		uint64_t deadlineNs = 0ull;
		if ( !beginPace( nowNs, periodNs, deadlineNs ) ) {
			return 0ull;
		}

		const uint64_t spinTailNs = static_cast<uint64_t>( std::llround( cfg_.spinTailUs * 1000.0 ) );
		if ( ( deadlineNs - nowNs ) > spinTailNs ) {
			const uint64_t sleepNs = ( deadlineNs - nowNs ) - spinTailNs;
			std::this_thread::sleep_until( nowTp + std::chrono::nanoseconds( sleepNs ) );
		}
		while ( detail::pacerSteadyNowNs() < deadlineNs ) {
			detail::pacerCpuRelax();
		}

		const uint64_t wakeNs = detail::pacerSteadyNowNs();
		return completePace( nowNs, deadlineNs, wakeNs, periodNs, spinTailNs );
	}

	// Deterministic pacing step exercising the exact same deadline/oversleep/phase state machine
	// as paceToNextFrame() without wall-clock sleeps.
	uint64_t paceAt( uint64_t nowNs, uint64_t wakeJitterNs = 0ull ) noexcept {
		if ( cfg_.mode == FramePacerMode::Unlocked || cfg_.mode == FramePacerMode::DeterministicCapture ) {
			return 0ull;
		}
		const uint64_t periodNs = targetFramePeriodNs();
		if ( periodNs == 0ull ) {
			return 0ull;
		}

		uint64_t deadlineNs = 0ull;
		if ( !beginPace( nowNs, periodNs, deadlineNs ) ) {
			return 0ull;
		}

		const uint64_t spinTailNs = static_cast<uint64_t>( std::llround( cfg_.spinTailUs * 1000.0 ) );
		const uint64_t wakeNs = deadlineNs + wakeJitterNs;
		return completePace( nowNs, deadlineNs, wakeNs, periodNs, spinTailNs );
	}

	// Zero-allocation rolling percentile and jitter telemetry snapshot (safe for concurrent const readers).
	[[nodiscard]] FramePacerStats telemetry() const noexcept {
		FramePacerStats s{};
		s.frameIndex = frameIndex_;
		s.overBudgetCount = overBudgetCount_;
		s.sampleCount = ringCount_;
		s.lastFrameMs = lastFrameMs_;
		s.targetFrameMs = targetFrameMs();
		s.mode = cfg_.mode;

		if ( ringCount_ == 0u ) {
			return s;
		}

		std::array<double, kFramePacerMaxHistoryWindow> scratch{};
		double sum = 0.0;
		for ( uint32_t i = 0u; i < ringCount_; ++i ) {
			const double v = frameMsRing_[i];
			scratch[i] = v;
			sum += v;
		}
		std::sort( scratch.begin(), scratch.begin() + static_cast<std::ptrdiff_t>( ringCount_ ) );

		auto percentile = [&]( double q ) noexcept -> double {
			if ( ringCount_ == 1u ) {
				return scratch[0];
			}
			const double pos = q * static_cast<double>( ringCount_ - 1u );
			const uint32_t lo = static_cast<uint32_t>( pos );
			const uint32_t hi = std::min<uint32_t>( lo + 1u, ringCount_ - 1u );
			const double frac = pos - static_cast<double>( lo );
			return scratch[lo] + ( scratch[hi] - scratch[lo] ) * frac;
		};

		const double mean = sum / static_cast<double>( ringCount_ );
		double varSum = 0.0;
		for ( uint32_t i = 0u; i < ringCount_; ++i ) {
			const double d = scratch[i] - mean;
			varSum += d * d;
		}

		s.minMs = scratch[0];
		s.maxMs = scratch[ringCount_ - 1u];
		s.meanMs = mean;
		s.p50Ms = percentile( 0.50 );
		s.p95Ms = percentile( 0.95 );
		s.p99Ms = percentile( 0.99 );
		s.jitterMs = std::sqrt( varSum / static_cast<double>( ringCount_ ) );
		s.effectiveFps = mean > 0.0 ? ( engine::units::kMsPerSec / mean ) : 0.0;
		return s;
	}
};

} // namespace engine::render
