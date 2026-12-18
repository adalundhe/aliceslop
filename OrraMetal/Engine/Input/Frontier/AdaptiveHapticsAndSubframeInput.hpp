#pragma once

// ============================================================================
// Frontier Sub-Frame Microsecond Input, DualSense-Class Adaptive Triggers,
// Audio-Driven HD Voice-Coil Haptics & Multi-Device Accessibility Remapping
//
// Strictly opt-in, composable, zero-arbitrary-cap C++20 engine mirroring
// `Engine/Config/Input/Frontier/adaptive_haptics_and_subframe_input_config.json`.
//
// Zero steady-state heap allocations on all hot paths:
//   - Sub-frame 1000-8000 Hz event ingestion & intra-frame duty-cycle solver
//   - Damped Kalman 2D cursor & 3D gyro motion prediction
//   - DualSense-class adaptive trigger resistance & LUT synthesis
//   - 48 kHz dual-channel L/R LRA voice-coil haptic audio synthesis
//   - Multi-device hot-swap, hold-to-toggle, rapid-tap assist & 1-hand mirroring
// ============================================================================

#include "Engine/Core/Config.hpp"
#include "Engine/Core/FlatHashMap.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace engine::input::frontier {

inline constexpr float kFrontierInputTwoPi = 6.28318530717958647692f;
inline constexpr double kNsToSec = 1e-9;

// ============================================================================
// 1. Strict Mirrored Configuration (`adaptive_haptics_and_subframe_input_config.json`)
//    Zero arbitrary hard caps: dynamic capacities support `0` = unbounded or
//    clean upward overrides via ConfigReader::require*AtLeast.
// ============================================================================
struct AdaptiveHapticsAndSubframeInputConfig {
	uint32_t initialEventQueueCapacity = 2048u;
	uint32_t maxEventQueueCapacity = 0u; // 0 = unbounded dynamic growth
	uint32_t expectedPollingRateHz = 4000u;
	float maxPredictionHorizonMs = 12.0f;
	float cursorKalmanProcessNoise = 250000.0f; // CWNA spectral density S_a (px^2 / s^3)
	float cursorKalmanMeasurementNoise = 0.35f;
	float cursorVelocityDamping = 0.92f;
	float gyroKalmanProcessNoise = 240.0f; // CWNA spectral density S_alpha (rad^2 / s^3)
	float gyroKalmanMeasurementNoise = 0.08f;
	float gyroAngularDamping = 0.94f;
	uint32_t triggerLutSamples = 32u;
	float triggerMaxForceNewtons = 14.0f;
	uint32_t hapticSampleRateHz = 48000u;
	float hapticLraMinFreqHz = 80.0f;
	float hapticLraMaxFreqHz = 320.0f;
	float hapticLraResonantHz = 165.0f;
	float hapticAudioLpfCutoffHz = 260.0f;
	uint32_t hapticMaxActiveImpulses = 32u;
	float hapticSoftClipGain = 1.25f;
	uint32_t initialDeviceCapacity = 16u;
	uint32_t maxDevices = 0u; // 0 = unbounded
	uint32_t initialRemapProfileCapacity = 8u;
	uint32_t maxRemapProfiles = 0u; // 0 = unbounded
	uint32_t initialBindingCapacity = 64u;
	float rapidTapDefaultHz = 12.0f;
	float holdToggleDebounceMs = 35.0f;

	[[nodiscard]] static engine::core::ConfigResult<AdaptiveHapticsAndSubframeInputConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		AdaptiveHapticsAndSubframeInputConfig cfg{};
		cfg.initialEventQueueCapacity = r.requireUintAtLeast( "initial_event_queue_capacity", 16u );
		cfg.maxEventQueueCapacity = r.requireUintAtLeast( "max_event_queue_capacity", 0u );
		cfg.expectedPollingRateHz = r.requireUintAtLeast( "expected_polling_rate_hz", 60u );
		cfg.maxPredictionHorizonMs = r.requireFloatAtLeast( "max_prediction_horizon_ms", 0.0f );
		cfg.cursorKalmanProcessNoise = r.requireFloatAtLeast( "cursor_kalman_process_noise", 1e-4f );
		cfg.cursorKalmanMeasurementNoise = r.requireFloatAtLeast( "cursor_kalman_measurement_noise", 1e-5f );
		cfg.cursorVelocityDamping = r.requireFloat( "cursor_velocity_damping", 0.0f, 1.0f );
		cfg.gyroKalmanProcessNoise = r.requireFloatAtLeast( "gyro_kalman_process_noise", 1e-4f );
		cfg.gyroKalmanMeasurementNoise = r.requireFloatAtLeast( "gyro_kalman_measurement_noise", 1e-5f );
		cfg.gyroAngularDamping = r.requireFloat( "gyro_angular_damping", 0.0f, 1.0f );
		cfg.triggerLutSamples = r.requireUintAtLeast( "trigger_lut_samples", 8u );
		cfg.triggerMaxForceNewtons = r.requireFloatAtLeast( "trigger_max_force_newtons", 0.1f );
		cfg.hapticSampleRateHz = r.requireUintAtLeast( "haptic_sample_rate_hz", 1000u );
		cfg.hapticLraMinFreqHz = r.requireFloat( "haptic_lra_min_freq_hz", 20.0f, 200.0f );
		cfg.hapticLraMaxFreqHz = r.requireFloat( "haptic_lra_max_freq_hz", 120.0f, 1000.0f );
		cfg.hapticLraResonantHz = r.requireFloat( "haptic_lra_resonant_hz", 40.0f, 500.0f );
		cfg.hapticAudioLpfCutoffHz = r.requireFloatAtLeast( "haptic_audio_lpf_cutoff_hz", 20.0f );
		cfg.hapticMaxActiveImpulses = r.requireUintAtLeast( "haptic_max_active_impulses", 1u );
		cfg.hapticSoftClipGain = r.requireFloatAtLeast( "haptic_soft_clip_gain", 0.1f );
		cfg.initialDeviceCapacity = r.requireUintAtLeast( "initial_device_capacity", 1u );
		cfg.maxDevices = r.requireUintAtLeast( "max_devices", 0u );
		cfg.initialRemapProfileCapacity = r.requireUintAtLeast( "initial_remap_profile_capacity", 1u );
		cfg.maxRemapProfiles = r.requireUintAtLeast( "max_remap_profiles", 0u );
		cfg.initialBindingCapacity = r.requireUintAtLeast( "initial_binding_capacity", 1u );
		cfg.rapidTapDefaultHz = r.requireFloatAtLeast( "rapid_tap_default_hz", 1.0f );
		cfg.holdToggleDebounceMs = r.requireFloatAtLeast( "hold_toggle_debounce_ms", 0.0f );

		if ( r.ok() && cfg.hapticLraMaxFreqHz <= cfg.hapticLraMinFreqHz ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "haptic_lra_max_freq_hz",
					"haptic_lra_max_freq_hz must be strictly greater than haptic_lra_min_freq_hz" );
		}
		if ( r.ok() && ( cfg.hapticLraResonantHz < cfg.hapticLraMinFreqHz ||
						 cfg.hapticLraResonantHz > cfg.hapticLraMaxFreqHz ) ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "haptic_lra_resonant_hz",
					"haptic_lra_resonant_hz must lie inside [haptic_lra_min_freq_hz, haptic_lra_max_freq_hz]" );
		}
		if ( r.ok() && cfg.maxEventQueueCapacity > 0u &&
			 cfg.initialEventQueueCapacity > cfg.maxEventQueueCapacity ) {
			cfg.initialEventQueueCapacity = cfg.maxEventQueueCapacity;
		}
		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<AdaptiveHapticsAndSubframeInputConfig>( std::move( st ).error() );
		}
		return engine::core::configOk<AdaptiveHapticsAndSubframeInputConfig>( std::move( cfg ) );
	}

	[[nodiscard]] static engine::core::ConfigResult<const AdaptiveHapticsAndSubframeInputConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<AdaptiveHapticsAndSubframeInputConfig>(
			"Input/Frontier/AdaptiveHapticsAndSubframeInput" );
	}
};

// ============================================================================
// 2. Sub-Frame Microsecond-Timestamped Input Stream & Damped Kalman Predictors
// ============================================================================
enum class SubframeEventKind : uint8_t {
	ButtonPress = 0,
	ButtonRelease = 1,
	AnalogTrigger = 2,
	CursorDelta = 3,
	CursorAbsolute = 4,
	GyroSample = 5,
	StickAxis = 6,
};

// Compact 32-byte microsecond/nanosecond hardware input sample (1000-8000+ Hz).
struct SubframeInputEvent {
	uint64_t timestampNs = 0u;
	uint32_t deviceId = 0u;
	uint16_t code = 0u;
	uint8_t kind = 0u;
	uint8_t flags = 0u;
	float valueX = 0.0f;
	float valueY = 0.0f;
	float valueZ = 0.0f;
	uint32_t sequenceId = 0u;
};
static_assert( sizeof( SubframeInputEvent ) == 32, "SubframeInputEvent must be exactly 32 bytes" );

struct SubframeButtonTiming {
	uint16_t code = 0u;
	bool startedDown = false;
	bool endedDown = false;
	uint16_t pressCount = 0u;
	uint16_t releaseCount = 0u;
	float firstPressFraction01 = -1.0f;	 // Exact 0..1 within frame (or -1 if no press)
	float lastReleaseFraction01 = -1.0f; // Exact 0..1 within frame (or -1 if no release)
	float dutyCycle01 = 0.0f;			 // Exact fraction of frame held down (0..1)
	bool risingEdge = false;			 // Distinguish a fresh press from auto-repeat on a held button.
	uint64_t firstPressTimestampNs = 0u;
	uint64_t lastReleaseTimestampNs = 0u;
};

struct Vec2f {
	float x = 0.0f;
	float y = 0.0f;
};

struct Vec3f {
	float x = 0.0f;
	float y = 0.0f;
	float z = 0.0f;
};

struct SubframeAnalogTiming {
	uint16_t code = 0u;
	uint16_t sampleCount = 0u;
	float latestValue = 0.0f;
	float peakValue = 0.0f;
	float lastSampleFraction01 = -1.0f;
	uint64_t lastTimestampNs = 0u;
};

struct SubframeStickTiming {
	uint16_t code = 0u;
	uint16_t sampleCount = 0u;
	Vec2f latestAxis{};
	Vec2f peakAxis{};
	float lastSampleFraction01 = -1.0f;
	uint64_t lastTimestampNs = 0u;
};

// Constant-velocity 2-state [pos, vel] Kalman filter with continuous damped extrapolation.
class DampedKalmanAxis1D {
	double pos_ = 0.0;
	double vel_ = 0.0;
	double p00_ = 1.0;
	double p01_ = 0.0;
	double p11_ = 100.0;
	double processNoise_ = 250000.0;
	double measurementNoise_ = 0.35;
	double dampingPer60HzFrame_ = 0.92;
	bool initialized_ = false;

public:
	void configure( float processNoise, float measurementNoise, float dampingPerFrame ) noexcept {
		processNoise_ = std::max( 1e-6, static_cast<double>( processNoise ) );
		measurementNoise_ = std::max( 1e-6, static_cast<double>( measurementNoise ) );
		dampingPer60HzFrame_ = std::clamp( static_cast<double>( dampingPerFrame ), 0.01, 1.0 );
	}

	void reset( double initialPos = 0.0, double initialVel = 0.0 ) noexcept {
		pos_ = initialPos;
		vel_ = initialVel;
		p00_ = 1.0;
		p01_ = 0.0;
		p11_ = 100.0;
		initialized_ = false;
	}

	void update( double measuredPos, double dtSec ) noexcept {
		if ( !initialized_ ) {
			pos_ = measuredPos;
			vel_ = 0.0;
			p00_ = measurementNoise_;
			p01_ = 0.0;
			p11_ = processNoise_;
			initialized_ = true;
			return;
		}
		const double dt = std::clamp( dtSec, 1e-6, 0.25 );
		const double dt2 = dt * dt;
		const double dt3 = dt2 * dt;

		// Predict state & covariance (true continuous white-noise acceleration CWNA model):
		//   Q(dt) = S_a * [ dt^3/3, dt^2/2 ; dt^2/2, dt ]
		const double predPos = pos_ + vel_ * dt;
		const double predVel = vel_;
		const double q00 = ( 1.0 / 3.0 ) * dt3 * processNoise_;
		const double q01 = 0.5 * dt2 * processNoise_;
		const double q11 = dt * processNoise_;

		const double np00 = p00_ + dt * ( 2.0 * p01_ + dt * p11_ ) + q00;
		const double np01 = p01_ + dt * p11_ + q01;
		const double np11 = p11_ + q11;

		// Kalman update with scalar position measurement z = measuredPos.
		const double innovation = measuredPos - predPos;
		const double S = np00 + measurementNoise_;
		const double invS = 1.0 / std::max( 1e-12, S );
		const double k0 = np00 * invS;
		const double k1 = np01 * invS;

		pos_ = predPos + k0 * innovation;
		vel_ = predVel + k1 * innovation;

		p00_ = std::max( 1e-9, ( 1.0 - k0 ) * np00 );
		p01_ = ( 1.0 - k0 ) * np01;
		p11_ = std::max( 1e-9, np11 - k1 * np01 );
	}

	// Exponentially damped look-ahead prediction:
	//   pos(t + H) = pos + vel * integral_0^H exp(-lambda * s) ds
	// Prevents wild overshoot on abrupt stops while cutting motion-to-photon latency.
	[[nodiscard]] double predict( double horizonSec ) const noexcept {
		if ( !initialized_ || horizonSec <= 0.0 )
			return pos_;
		const double h = std::max( 0.0, horizonSec );
		if ( dampingPer60HzFrame_ >= 0.9999 ) {
			return pos_ + vel_ * h;
		}
		const double lambda = -std::log( dampingPer60HzFrame_ ) * 60.0;
		const double effHorizon = ( 1.0 - std::exp( -lambda * h ) ) / std::max( 1e-6, lambda );
		return pos_ + vel_ * effHorizon;
	}

	[[nodiscard]] double position() const noexcept { return pos_; }
	[[nodiscard]] double velocity() const noexcept { return vel_; }
	[[nodiscard]] bool initialized() const noexcept { return initialized_; }
};

class SubframeInputStream {
	AdaptiveHapticsAndSubframeInputConfig cfg_{};
	std::vector<SubframeInputEvent> ring_{};
	size_t head_ = 0u;
	size_t count_ = 0u;
	uint32_t nextSequence_ = 1u;
	uint64_t droppedCount_ = 0u;

	static constexpr size_t kMaxAnalogChannels = 16u;
	static constexpr size_t kMaxStickChannels = 8u;

	// Pre-allocated steady-state scratch state for button & analog timing (0 allocs on resolveFrame!).
	std::array<uint8_t, 512> buttonDownAtFrameStart_{};
	std::array<uint8_t, 512> buttonDownCurrent_{};
	std::array<uint64_t, 512> buttonLastEdgeNs_{};
	std::array<uint64_t, 512> buttonDownDurationNs_{};
	std::array<SubframeButtonTiming, 512> buttonTimings_{};
	std::vector<uint16_t> touchedCodes_{};
	std::array<uint8_t, 512> codeTouchedMask_{};
	std::array<SubframeAnalogTiming, kMaxAnalogChannels> analogTimings_{};
	std::array<uint8_t, kMaxAnalogChannels> analogTouched_{};
	std::array<SubframeStickTiming, kMaxStickChannels> stickTimings_{};
	std::array<uint8_t, kMaxStickChannels> stickTouched_{};

	// Cursor & Gyro microsecond Kalman predictors
	DampedKalmanAxis1D cursorX_{};
	DampedKalmanAxis1D cursorY_{};
	Vec2f rawCursorPos_{};
	uint64_t lastCursorTsNs_ = 0u;
	bool hasCursorTs_ = false;

	DampedKalmanAxis1D gyroPitch_{};
	DampedKalmanAxis1D gyroYaw_{};
	DampedKalmanAxis1D gyroRoll_{};
	Vec3f rawGyroRadSec_{};
	Vec3f integratedGyroAngleRad_{};
	uint64_t lastGyroTsNs_ = 0u;
	bool hasGyroTs_ = false;

	bool growRing() {
		const size_t curCap = ring_.size();
		if ( cfg_.maxEventQueueCapacity > 0u && curCap >= cfg_.maxEventQueueCapacity )
			return false;
		size_t newCap = std::max<size_t>( 32u, curCap * 2u );
		if ( cfg_.maxEventQueueCapacity > 0u )
			newCap = std::min<size_t>( newCap, cfg_.maxEventQueueCapacity );
		std::vector<SubframeInputEvent> nextRing( newCap );
		for ( size_t i = 0u; i < count_; ++i ) {
			nextRing[i] = ring_[( head_ + i ) % curCap];
		}
		ring_ = std::move( nextRing );
		head_ = 0u;
		return true;
	}

	void markTouched( uint16_t code, uint64_t frameStartNs ) noexcept {
		if ( code >= 512u )
			return;
		if ( codeTouchedMask_[code] == 0u ) {
			codeTouchedMask_[code] = 1u;
			touchedCodes_.push_back( code );
			auto& t = buttonTimings_[code];
			t = SubframeButtonTiming{};
			t.code = code;
			t.startedDown = ( buttonDownAtFrameStart_[code] != 0u );
			t.endedDown = t.startedDown;
			buttonDownCurrent_[code] = buttonDownAtFrameStart_[code];
			buttonLastEdgeNs_[code] = frameStartNs;
			buttonDownDurationNs_[code] = 0u;
		}
	}

public:
	SubframeInputStream() { configure( AdaptiveHapticsAndSubframeInputConfig{} ); }
	explicit SubframeInputStream( const AdaptiveHapticsAndSubframeInputConfig& cfg ) { configure( cfg ); }

	void configure( const AdaptiveHapticsAndSubframeInputConfig& cfg ) {
		cfg_ = cfg;
		// A reservation floor must never override a smaller explicit limit.
		const auto initial = std::max<uint32_t>( 16u, cfg_.initialEventQueueCapacity );
		const auto capacity =
			cfg_.maxEventQueueCapacity ? std::min( initial, cfg_.maxEventQueueCapacity ) : initial;
		ring_.assign( capacity, SubframeInputEvent{} );
		head_ = 0u;
		count_ = 0u;
		nextSequence_ = 1u;
		droppedCount_ = 0u;
		buttonDownAtFrameStart_.fill( 0u );
		buttonDownCurrent_.fill( 0u );
		buttonLastEdgeNs_.fill( 0u );
		buttonDownDurationNs_.fill( 0u );
		codeTouchedMask_.fill( 0u );
		touchedCodes_.clear();
		touchedCodes_.reserve( 512u );
		analogTimings_.fill( SubframeAnalogTiming{} );
		analogTouched_.fill( 0u );
		stickTimings_.fill( SubframeStickTiming{} );
		stickTouched_.fill( 0u );

		cursorX_.configure( cfg_.cursorKalmanProcessNoise, cfg_.cursorKalmanMeasurementNoise,
							cfg_.cursorVelocityDamping );
		cursorY_.configure( cfg_.cursorKalmanProcessNoise, cfg_.cursorKalmanMeasurementNoise,
							cfg_.cursorVelocityDamping );
		cursorX_.reset();
		cursorY_.reset();
		rawCursorPos_ = Vec2f{};
		lastCursorTsNs_ = 0u;
		hasCursorTs_ = false;

		gyroPitch_.configure( cfg_.gyroKalmanProcessNoise, cfg_.gyroKalmanMeasurementNoise,
							  cfg_.gyroAngularDamping );
		gyroYaw_.configure( cfg_.gyroKalmanProcessNoise, cfg_.gyroKalmanMeasurementNoise,
							cfg_.gyroAngularDamping );
		gyroRoll_.configure( cfg_.gyroKalmanProcessNoise, cfg_.gyroKalmanMeasurementNoise,
							 cfg_.gyroAngularDamping );
		gyroPitch_.reset();
		gyroYaw_.reset();
		gyroRoll_.reset();
		rawGyroRadSec_ = Vec3f{};
		integratedGyroAngleRad_ = Vec3f{};
		lastGyroTsNs_ = 0u;
		hasGyroTs_ = false;
	}

	// Ingest a single microsecond-timestamped hardware event (0 allocs while within capacity).
	bool pushEvent( SubframeInputEvent ev ) {
		if ( count_ >= ring_.size() ) {
			if ( !growRing() ) {
				++droppedCount_;
				return false;
			}
		}
		ev.sequenceId = nextSequence_++;
		const size_t tail = ( head_ + count_ ) % ring_.size();
		ring_[tail] = ev;
		++count_;
		return true;
	}

	// Resolves all queued events up to `frameEndNs` with exact sub-frame 0..1 interpolation
	// fractions, intra-frame duty cycle, and damped Kalman cursor/gyro state updates.
	// Strictly ZERO heap allocations in steady state!
	uint32_t resolveFrame( uint64_t frameStartNs, uint64_t frameEndNs ) noexcept {
		for ( uint16_t code : touchedCodes_ ) {
			codeTouchedMask_[code] = 0u;
		}
		touchedCodes_.clear();
		analogTouched_.fill( 0u );
		stickTouched_.fill( 0u );

		const uint64_t frameDurNs = ( frameEndNs > frameStartNs ) ? ( frameEndNs - frameStartNs ) : 1u;
		const double invDur = 1.0 / static_cast<double>( frameDurNs );
		uint32_t consumed = 0u;

		const size_t cap = ring_.size();
		const size_t initialCount = ( cap > 0u ) ? count_ : 0u;
		size_t writeOffset = 0u;

		// Scan and compact all queued events: process every event with timestampNs <= frameEndNs
		// while preserving future-timestamped events in order (eliminates multi-device HoL stalls!).
		for ( size_t i = 0u; i < initialCount; ++i ) {
			const SubframeInputEvent ev = ring_[( head_ + i ) % cap];
			if ( ev.timestampNs > frameEndNs ) {
				if ( writeOffset != i ) {
					ring_[( head_ + writeOffset ) % cap] = ev;
				}
				++writeOffset;
				continue;
			}
			++consumed;

			const uint64_t clampedTs = std::clamp( ev.timestampNs, frameStartNs, frameEndNs );
			const float frac01 = static_cast<float>(
				std::clamp( static_cast<double>( clampedTs - frameStartNs ) * invDur, 0.0, 1.0 ) );

			switch ( static_cast<SubframeEventKind>( ev.kind ) ) {
				case SubframeEventKind::ButtonPress: {
					if ( ev.code < 512u ) {
						markTouched( ev.code, frameStartNs );
						auto& t = buttonTimings_[ev.code];
						t.risingEdge = t.risingEdge || buttonDownCurrent_[ev.code] == 0u;
						if ( buttonDownCurrent_[ev.code] != 0u ) {
							buttonDownDurationNs_[ev.code] += ( clampedTs >= buttonLastEdgeNs_[ev.code] )
																  ? ( clampedTs - buttonLastEdgeNs_[ev.code] )
																  : 0u;
						}
						buttonDownCurrent_[ev.code] = 1u;
						buttonLastEdgeNs_[ev.code] = clampedTs;
						if ( t.pressCount == 0u ) {
							t.firstPressFraction01 = frac01;
							t.firstPressTimestampNs = ev.timestampNs;
						}
						++t.pressCount;
					}
					break;
				}
				case SubframeEventKind::ButtonRelease: {
					if ( ev.code < 512u ) {
						markTouched( ev.code, frameStartNs );
						auto& t = buttonTimings_[ev.code];
						if ( buttonDownCurrent_[ev.code] != 0u ) {
							buttonDownDurationNs_[ev.code] += ( clampedTs >= buttonLastEdgeNs_[ev.code] )
																  ? ( clampedTs - buttonLastEdgeNs_[ev.code] )
																  : 0u;
						}
						buttonDownCurrent_[ev.code] = 0u;
						buttonLastEdgeNs_[ev.code] = clampedTs;
						t.lastReleaseFraction01 = frac01;
						t.lastReleaseTimestampNs = ev.timestampNs;
						++t.releaseCount;
					}
					break;
				}
				case SubframeEventKind::CursorDelta:
				case SubframeEventKind::CursorAbsolute: {
					if ( !std::isfinite( ev.valueX ) || !std::isfinite( ev.valueY ) )
						break;
					const double dtSec =
						hasCursorTs_ && ev.timestampNs > lastCursorTsNs_
							? static_cast<double>( ev.timestampNs - lastCursorTsNs_ ) * kNsToSec
							: ( 1.0 /
								static_cast<double>( std::max<uint32_t>( 60u, cfg_.expectedPollingRateHz ) ) );
					if ( static_cast<SubframeEventKind>( ev.kind ) == SubframeEventKind::CursorDelta ) {
						rawCursorPos_.x += ev.valueX;
						rawCursorPos_.y += ev.valueY;
					} else {
						rawCursorPos_.x = ev.valueX;
						rawCursorPos_.y = ev.valueY;
					}
					cursorX_.update( static_cast<double>( rawCursorPos_.x ), dtSec );
					cursorY_.update( static_cast<double>( rawCursorPos_.y ), dtSec );
					lastCursorTsNs_ = ev.timestampNs;
					hasCursorTs_ = true;
					break;
				}
				case SubframeEventKind::GyroSample: {
					if ( !std::isfinite( ev.valueX ) || !std::isfinite( ev.valueY ) ||
						 !std::isfinite( ev.valueZ ) )
						break;
					const double dtSec =
						hasGyroTs_ && ev.timestampNs > lastGyroTsNs_
							? static_cast<double>( ev.timestampNs - lastGyroTsNs_ ) * kNsToSec
							: ( 1.0 /
								static_cast<double>( std::max<uint32_t>( 60u, cfg_.expectedPollingRateHz ) ) );
					rawGyroRadSec_ = Vec3f{ ev.valueX, ev.valueY, ev.valueZ };
					integratedGyroAngleRad_.x += static_cast<float>( static_cast<double>( ev.valueX ) * dtSec );
					integratedGyroAngleRad_.y += static_cast<float>( static_cast<double>( ev.valueY ) * dtSec );
					integratedGyroAngleRad_.z += static_cast<float>( static_cast<double>( ev.valueZ ) * dtSec );
					gyroPitch_.update( static_cast<double>( integratedGyroAngleRad_.x ), dtSec );
					gyroYaw_.update( static_cast<double>( integratedGyroAngleRad_.y ), dtSec );
					gyroRoll_.update( static_cast<double>( integratedGyroAngleRad_.z ), dtSec );
					lastGyroTsNs_ = ev.timestampNs;
					hasGyroTs_ = true;
					break;
				}
				case SubframeEventKind::AnalogTrigger: {
					if ( ev.code < kMaxAnalogChannels && std::isfinite( ev.valueX ) ) {
						auto& a = analogTimings_[ev.code];
						const float val = std::clamp( ev.valueX, 0.0f, 1.0f );
						if ( analogTouched_[ev.code] == 0u ) {
							analogTouched_[ev.code] = 1u;
							a.code = ev.code;
							a.sampleCount = 0u;
							a.peakValue = val;
						} else {
							a.peakValue = std::max( a.peakValue, val );
						}
						a.latestValue = val;
						a.lastSampleFraction01 = frac01;
						a.lastTimestampNs = ev.timestampNs;
						++a.sampleCount;
					}
					break;
				}
				case SubframeEventKind::StickAxis: {
					if ( ev.code < kMaxStickChannels && std::isfinite( ev.valueX ) &&
						 std::isfinite( ev.valueY ) ) {
						auto& s = stickTimings_[ev.code];
						const Vec2f axis{ std::clamp( ev.valueX, -1.0f, 1.0f ),
										  std::clamp( ev.valueY, -1.0f, 1.0f ) };
						if ( stickTouched_[ev.code] == 0u ) {
							stickTouched_[ev.code] = 1u;
							s.code = ev.code;
							s.sampleCount = 0u;
							s.peakAxis = axis;
						} else {
							const float curMag2 = axis.x * axis.x + axis.y * axis.y;
							const float peakMag2 = s.peakAxis.x * s.peakAxis.x + s.peakAxis.y * s.peakAxis.y;
							if ( curMag2 >= peakMag2 )
								s.peakAxis = axis;
						}
						s.latestAxis = axis;
						s.lastSampleFraction01 = frac01;
						s.lastTimestampNs = ev.timestampNs;
						++s.sampleCount;
					}
					break;
				}
				default:
					break;
			}
		}
		count_ = writeOffset;
		if ( count_ == 0u ) {
			head_ = 0u;
		}

		// Finalize exact duty-cycle integration for every button touched this frame.
		for ( uint16_t code : touchedCodes_ ) {
			auto& t = buttonTimings_[code];
			if ( buttonDownCurrent_[code] != 0u ) {
				buttonDownDurationNs_[code] +=
					( frameEndNs >= buttonLastEdgeNs_[code] ) ? ( frameEndNs - buttonLastEdgeNs_[code] ) : 0u;
			}
			t.endedDown = ( buttonDownCurrent_[code] != 0u );
			t.dutyCycle01 = static_cast<float>(
				std::clamp( static_cast<double>( buttonDownDurationNs_[code] ) * invDur, 0.0, 1.0 ) );
			buttonDownAtFrameStart_[code] = buttonDownCurrent_[code];
		}

		return consumed;
	}

	[[nodiscard]] const SubframeButtonTiming* buttonTiming( uint16_t code ) const noexcept {
		if ( code >= 512u || codeTouchedMask_[code] == 0u )
			return nullptr;
		return &buttonTimings_[code];
	}

	// A hold survives empty frames. A tap exists only in the frame in which
	// the transition occurred, even if a release followed on the same frame.
	[[nodiscard]] bool buttonDown( uint16_t code ) const noexcept {
		return code < buttonDownAtFrameStart_.size() && buttonDownAtFrameStart_[code] != 0u;
	}
	[[nodiscard]] bool buttonPressed( uint16_t code ) const noexcept {
		const auto* timing = buttonTiming( code );
		return timing && timing->risingEdge;
	}

	// Resolve through the focus or device cut first. Future queued events
	// remain eligible, while a cancelled tap leaves no action on this tick.
	void cancelButton( uint16_t code ) noexcept {
		if ( code >= buttonDownAtFrameStart_.size() )
			return;
		buttonDownAtFrameStart_[code] = 0u;
		codeTouchedMask_[code] = 0u;
	}

	[[nodiscard]] const SubframeAnalogTiming* analogTriggerTiming( uint16_t code ) const noexcept {
		if ( code >= kMaxAnalogChannels || analogTouched_[code] == 0u )
			return nullptr;
		return &analogTimings_[code];
	}
	[[nodiscard]] float analogTriggerValue( uint16_t code ) const noexcept {
		return ( code < kMaxAnalogChannels ) ? analogTimings_[code].latestValue : 0.0f;
	}
	[[nodiscard]] const SubframeStickTiming* stickAxisTiming( uint16_t code ) const noexcept {
		if ( code >= kMaxStickChannels || stickTouched_[code] == 0u )
			return nullptr;
		return &stickTimings_[code];
	}
	[[nodiscard]] Vec2f stickAxisValue( uint16_t code ) const noexcept {
		return ( code < kMaxStickChannels ) ? stickTimings_[code].latestAxis : Vec2f{};
	}

	[[nodiscard]] Vec2f cursorFilteredPos() const noexcept {
		return Vec2f{ static_cast<float>( cursorX_.position() ), static_cast<float>( cursorY_.position() ) };
	}

	[[nodiscard]] Vec2f cursorVelocityPxPerSec() const noexcept {
		return Vec2f{ static_cast<float>( cursorX_.velocity() ), static_cast<float>( cursorY_.velocity() ) };
	}

	[[nodiscard]] Vec2f predictCursorPos( float horizonMs ) const noexcept {
		const double clampedSec =
			static_cast<double>( std::clamp( horizonMs, 0.0f, cfg_.maxPredictionHorizonMs ) ) * 1e-3;
		return Vec2f{ static_cast<float>( cursorX_.predict( clampedSec ) ),
					  static_cast<float>( cursorY_.predict( clampedSec ) ) };
	}

	[[nodiscard]] Vec3f predictGyroOrientationRad( float horizonMs ) const noexcept {
		const double clampedSec =
			static_cast<double>( std::clamp( horizonMs, 0.0f, cfg_.maxPredictionHorizonMs ) ) * 1e-3;
		return Vec3f{ static_cast<float>( gyroPitch_.predict( clampedSec ) ),
					  static_cast<float>( gyroYaw_.predict( clampedSec ) ),
					  static_cast<float>( gyroRoll_.predict( clampedSec ) ) };
	}

	[[nodiscard]] Vec3f gyroFilteredOrientationRad() const noexcept {
		return Vec3f{ static_cast<float>( gyroPitch_.position() ), static_cast<float>( gyroYaw_.position() ),
					  static_cast<float>( gyroRoll_.position() ) };
	}

	[[nodiscard]] size_t pendingEventCount() const noexcept { return count_; }
	[[nodiscard]] size_t queueCapacity() const noexcept { return ring_.size(); }
	[[nodiscard]] uint64_t droppedEventCount() const noexcept { return droppedCount_; }

	[[nodiscard]] size_t memoryBytes() const noexcept {
		return ring_.capacity() * sizeof( SubframeInputEvent ) + touchedCodes_.capacity() * sizeof( uint16_t ) +
			   sizeof( SubframeInputStream );
	}
};

// ============================================================================
// 3. Adaptive Trigger Force-Feedback Synthesizer (DualSense-Class)
// ============================================================================
enum class TriggerSide : uint8_t {
	Left = 0,
	Right = 1,
};

enum class AdaptiveTriggerMode : uint8_t {
	Off = 0,
	ContinuousResistance = 1,
	BowTensionCurve = 2,
	BreakWallDetent = 3,
	TriggerVibration = 4,
	MaterialCoupledResistance = 5,
};

struct AdaptiveTriggerProfile {
	AdaptiveTriggerMode mode = AdaptiveTriggerMode::Off;
	float startPosition01 = 0.10f;	// Travel position where resistance begins (0..1)
	float endPosition01 = 1.00f;	// End of active zone (0..1)
	float baseForce01 = 0.0f;		// Baseline resistance (0..1)
	float peakForce01 = 0.85f;		// Peak / barrier resistance (0..1)
	float curveExponent = 2.2f;		// Elastic exponent for BowTensionCurve
	float wallPosition01 = 0.55f;	// Break-wall detent position for BreakWallDetent
	float wallWidth01 = 0.12f;		// Width of detent peak before crisp tactile snap
	float postBreakForce01 = 0.15f; // Residual resistance after breaking past detent
	float vibrationFreqHz = 28.0f;	// Oscillation frequency for TriggerVibration
	float vibrationAmp01 = 0.45f;	// Oscillation amplitude (0..1)
	// Physical material coupling terms for MaterialCoupledResistance:
	float materialStiffness = 0.70f;
	float materialViscousDamping = 0.25f;
	float materialFriction = 0.15f;
	float materialChatterHz = 18.0f;
	float materialChatterAmp = 0.12f;
	float fatigueScale = 1.0f; // Multiplier coupling exertion/load cleanly into resistance
};

struct AdaptiveTriggerSample {
	float resistance01 = 0.0f;
	float forceNewtons = 0.0f;
	bool pastBreakWall = false;
};

class AdaptiveTriggerSynthesizer {
	AdaptiveHapticsAndSubframeInputConfig cfg_{};
	std::array<AdaptiveTriggerProfile, 2> profiles_{};

	static float clamp01( float x ) noexcept { return std::clamp( x, 0.0f, 1.0f ); }

public:
	AdaptiveTriggerSynthesizer() = default;
	explicit AdaptiveTriggerSynthesizer( const AdaptiveHapticsAndSubframeInputConfig& cfg ) noexcept
		: cfg_( cfg ) {}

	void configure( const AdaptiveHapticsAndSubframeInputConfig& cfg ) noexcept { cfg_ = cfg; }

	void setProfile( TriggerSide side, const AdaptiveTriggerProfile& profile ) noexcept {
		profiles_[static_cast<size_t>( side )] = profile;
	}

	[[nodiscard]] const AdaptiveTriggerProfile& profile( TriggerSide side ) const noexcept {
		return profiles_[static_cast<size_t>( side )];
	}

	// Exact analytical force evaluation vs trigger travel `travel01` in [0, 1],
	// trigger pull velocity `travelVelPerSec`, and `timeSec` (0 heap allocations!).
	[[nodiscard]] AdaptiveTriggerSample evaluate( TriggerSide side, float travel01,
												  float travelVelPerSec = 0.0f,
												  double timeSec = 0.0 ) const noexcept {
		const AdaptiveTriggerProfile& p = profiles_[static_cast<size_t>( side )];
		const float x = clamp01( travel01 );
		AdaptiveTriggerSample out{};

		switch ( p.mode ) {
			case AdaptiveTriggerMode::Off: {
				out.resistance01 = 0.0f;
				break;
			}
			case AdaptiveTriggerMode::ContinuousResistance: {
				if ( x < p.startPosition01 || x > p.endPosition01 ) {
					out.resistance01 = 0.0f;
				} else {
					const float span = std::max( 1e-4f, p.endPosition01 - p.startPosition01 );
					const float t = clamp01( ( x - p.startPosition01 ) / span );
					out.resistance01 = clamp01( p.baseForce01 + ( p.peakForce01 - p.baseForce01 ) * t );
				}
				break;
			}
			case AdaptiveTriggerMode::BowTensionCurve: {
				if ( x <= p.startPosition01 ) {
					out.resistance01 = clamp01( p.baseForce01 );
				} else {
					const float span = std::max( 1e-4f, p.endPosition01 - p.startPosition01 );
					const float t = clamp01( ( x - p.startPosition01 ) / span );
					const float expVal = std::max( 0.25f, p.curveExponent );
					const float draw = std::pow( t, expVal );
					out.resistance01 = clamp01( p.baseForce01 + ( p.peakForce01 - p.baseForce01 ) * draw );
				}
				break;
			}
			case AdaptiveTriggerMode::BreakWallDetent: {
				const float wallStart = clamp01( p.wallPosition01 - 0.5f * p.wallWidth01 );
				const float wallEnd = clamp01( p.wallPosition01 + 0.5f * p.wallWidth01 );
				if ( x < p.startPosition01 ) {
					out.resistance01 = 0.0f;
				} else if ( x < wallStart ) {
					// Pre-travel take-up ramping into the mechanical wall.
					const float span = std::max( 1e-4f, wallStart - p.startPosition01 );
					const float t = clamp01( ( x - p.startPosition01 ) / span );
					out.resistance01 = clamp01( p.baseForce01 + ( 0.45f * p.peakForce01 - p.baseForce01 ) * t );
				} else if ( x <= wallEnd ) {
					// Steep crisp tactile barrier peaking right at wallPosition01.
					const float halfW = std::max( 1e-4f, 0.5f * ( wallEnd - wallStart ) );
					const float distNorm = clamp01( std::fabs( x - p.wallPosition01 ) / halfW );
					const float bell = 1.0f - distNorm * distNorm;
					out.resistance01 = clamp01( 0.55f * p.peakForce01 + 0.45f * p.peakForce01 * bell );
				} else {
					// Crisp post-break drop (snap cliff)!
					out.pastBreakWall = true;
					out.resistance01 = clamp01( p.postBreakForce01 );
				}
				break;
			}
			case AdaptiveTriggerMode::TriggerVibration: {
				if ( x < p.startPosition01 ) {
					out.resistance01 = 0.0f;
				} else {
					const float wave =
						0.5f + 0.5f * std::sin( kFrontierInputTwoPi * std::max( 0.5f, p.vibrationFreqHz ) *
												static_cast<float>( timeSec ) );
					out.resistance01 = clamp01( p.baseForce01 + p.vibrationAmp01 * wave );
				}
				break;
			}
			case AdaptiveTriggerMode::MaterialCoupledResistance: {
				if ( x < p.startPosition01 ) {
					out.resistance01 = 0.0f;
				} else {
					const float depth =
						clamp01( ( x - p.startPosition01 ) / std::max( 1e-4f, 1.0f - p.startPosition01 ) );
					const float elastic = p.materialStiffness * depth;
					const float viscous = p.materialViscousDamping * std::max( 0.0f, travelVelPerSec ) * 0.2f;
					const float friction =
						( travelVelPerSec > 1e-3f || depth > 0.02f ) ? p.materialFriction : 0.0f;
					const float chatter =
						p.materialChatterAmp *
						( 0.5f +
						  0.5f * std::sin( kFrontierInputTwoPi * ( p.materialChatterHz * depth +
																   4.0f * static_cast<float>( timeSec ) ) ) );
					out.resistance01 = clamp01( ( elastic + viscous + friction + chatter ) *
												std::max( 0.1f, p.fatigueScale ) );
				}
				break;
			}
		}

		out.forceNewtons = out.resistance01 * cfg_.triggerMaxForceNewtons;
		return out;
	}

	// Samples a DualSense-compatible quantized force curve LUT across travel [0..1] (0 heap allocs!).
	uint32_t sampleForceCurveLut( TriggerSide side, std::span<float> outResistance01, double timeSec = 0.0,
								  float travelVelPerSec = 0.0f ) const noexcept {
		const size_t n = outResistance01.size();
		if ( n == 0u )
			return 0u;
		const float invDenom = ( n > 1u ) ? ( 1.0f / static_cast<float>( n - 1u ) ) : 0.0f;
		for ( size_t i = 0u; i < n; ++i ) {
			const float travel = static_cast<float>( i ) * invDenom;
			outResistance01[i] = evaluate( side, travel, travelVelPerSec, timeSec ).resistance01;
		}
		return static_cast<uint32_t>( n );
	}

	[[nodiscard]] uint32_t configuredLutSamples() const noexcept { return cfg_.triggerLutSamples; }
};

// ============================================================================
// 4. Audio-Driven HD Voice-Coil Haptics Synthesizer (Dual-Channel L/R LRA)
//    Strictly ZERO real-time heap allocations on trigger & audio synthesis!
// ============================================================================
struct HapticImpulseDesc {
	float amplitude01 = 0.8f;
	float startFreqHz = 220.0f; // Initial transient frequency (clamped to LRA band)
	float endFreqHz = 120.0f;	// Settling resonant thump frequency
	float durationSec = 0.08f;
	float decayRate = 28.0f; // Exponential damping factor (1/s)
	float panLR = 0.0f;		 // -1 = full left, 0 = center, +1 = full right
};

class HdVoiceCoilHapticsSynth {
	struct ActiveImpulse {
		bool active = false;
		float amplitude = 0.0f;
		float startFreqHz = 165.0f;
		float endFreqHz = 165.0f;
		float durationSec = 0.05f;
		float elapsedSec = 0.0f;
		float decayRate = 25.0f;
		float gainL = 1.0f;
		float gainR = 1.0f;
		double phaseRad = 0.0;
	};

	struct AudioEnvelopeExtractor {
		// 2-stage cascaded one-pole LPF (12 dB/oct) + asymmetric peak/RMS envelope follower
		float lpf1 = 0.0f;
		float lpf2 = 0.0f;
		float env = 0.0f;

		void reset() noexcept {
			lpf1 = 0.0f;
			lpf2 = 0.0f;
			env = 0.0f;
		}

		float processSample( float audioIn, float lpfAlpha, float attackCoeff, float releaseCoeff ) noexcept {
			const float cleanIn = std::isfinite( audioIn ) ? std::clamp( audioIn, -1e6f, 1e6f ) : 0.0f;
			if ( !std::isfinite( lpf1 ) )
				lpf1 = 0.0f;
			if ( !std::isfinite( lpf2 ) )
				lpf2 = 0.0f;
			if ( !std::isfinite( env ) )
				env = 0.0f;
			lpf1 += lpfAlpha * ( cleanIn - lpf1 );
			lpf2 += lpfAlpha * ( lpf1 - lpf2 );
			const float rect = std::fabs( lpf2 );
			const float coeff = ( rect > env ) ? attackCoeff : releaseCoeff;
			env += coeff * ( rect - env );
			return env;
		}
	};

	AdaptiveHapticsAndSubframeInputConfig cfg_{};
	std::vector<ActiveImpulse> impulses_{}; // Pre-allocated from config; 0 RT allocs!

	// Dual-channel L/R LRA resonant carrier oscillators (80-320 Hz).
	float carrierAmpL_ = 0.0f;
	float carrierAmpR_ = 0.0f;
	float carrierFreqL_ = 165.0f;
	float carrierFreqR_ = 165.0f;
	double carrierPhaseL_ = 0.0;
	double carrierPhaseR_ = 0.0;

	// Audio-driven tactile modulation state.
	float audioDriveGain_ = 1.0f;
	AudioEnvelopeExtractor envL_{};
	AudioEnvelopeExtractor envR_{};
	double audioCarrierPhaseL_ = 0.0;
	double audioCarrierPhaseR_ = 0.0;

	[[nodiscard]] float clampLraFreq( float hz ) const noexcept {
		return std::clamp( hz, cfg_.hapticLraMinFreqHz, cfg_.hapticLraMaxFreqHz );
	}

public:
	HdVoiceCoilHapticsSynth() { configure( AdaptiveHapticsAndSubframeInputConfig{} ); }
	explicit HdVoiceCoilHapticsSynth( const AdaptiveHapticsAndSubframeInputConfig& cfg ) { configure( cfg ); }

	void configure( const AdaptiveHapticsAndSubframeInputConfig& cfg ) {
		cfg_ = cfg;
		impulses_.assign( std::max<uint32_t>( 1u, cfg_.hapticMaxActiveImpulses ), ActiveImpulse{} );
		carrierAmpL_ = 0.0f;
		carrierAmpR_ = 0.0f;
		carrierFreqL_ = clampLraFreq( cfg_.hapticLraResonantHz );
		carrierFreqR_ = clampLraFreq( cfg_.hapticLraResonantHz );
		carrierPhaseL_ = 0.0;
		carrierPhaseR_ = 0.0;
		audioDriveGain_ = 1.0f;
		envL_.reset();
		envR_.reset();
		audioCarrierPhaseL_ = 0.0;
		audioCarrierPhaseR_ = 0.0;
	}

	// Fires a resonant impact impulse (strictly 0 heap allocations; steals quietest slot if full).
	void triggerImpulse( const HapticImpulseDesc& desc ) noexcept {
		if ( impulses_.empty() )
			return;
		size_t chosen = impulses_.size();
		float quietestScore = std::numeric_limits<float>::max();
		for ( size_t i = 0u; i < impulses_.size(); ++i ) {
			if ( !impulses_[i].active ) {
				chosen = i;
				break;
			}
			const float curEnv =
				impulses_[i].amplitude * std::exp( -impulses_[i].decayRate * impulses_[i].elapsedSec );
			if ( curEnv < quietestScore ) {
				quietestScore = curEnv;
				chosen = i;
			}
		}
		if ( chosen >= impulses_.size() )
			return;

		const float safePan = std::isfinite( desc.panLR ) ? desc.panLR : 0.0f;
		const float pan = std::clamp( safePan, -1.0f, 1.0f );
		const float angle = ( pan + 1.0f ) * 0.7853981633974483f; // [0 .. pi/2] constant-power pan
		ActiveImpulse& slot = impulses_[chosen];
		slot.active = true;
		slot.amplitude = std::isfinite( desc.amplitude01 ) ? std::clamp( desc.amplitude01, 0.0f, 2.0f ) : 0.0f;
		slot.startFreqHz =
			clampLraFreq( std::isfinite( desc.startFreqHz ) ? desc.startFreqHz : cfg_.hapticLraResonantHz );
		slot.endFreqHz =
			clampLraFreq( std::isfinite( desc.endFreqHz ) ? desc.endFreqHz : cfg_.hapticLraResonantHz );
		slot.durationSec = std::isfinite( desc.durationSec ) ? std::max( 0.002f, desc.durationSec ) : 0.002f;
		slot.elapsedSec = 0.0f;
		slot.decayRate = std::isfinite( desc.decayRate ) ? std::max( 0.5f, desc.decayRate ) : 25.0f;
		slot.gainL = std::cos( angle );
		slot.gainR = std::sin( angle );
		slot.phaseRad = 0.0;
	}

	void setContinuousCarrier( float ampL, float freqLHz, float ampR, float freqRHz ) noexcept {
		carrierAmpL_ = std::isfinite( ampL ) ? std::clamp( ampL, 0.0f, 1.0f ) : 0.0f;
		carrierAmpR_ = std::isfinite( ampR ) ? std::clamp( ampR, 0.0f, 1.0f ) : 0.0f;
		carrierFreqL_ = clampLraFreq( std::isfinite( freqLHz ) ? freqLHz : cfg_.hapticLraResonantHz );
		carrierFreqR_ = clampLraFreq( std::isfinite( freqRHz ) ? freqRHz : cfg_.hapticLraResonantHz );
	}

	void setAudioDriveGain( float gain ) noexcept {
		audioDriveGain_ = std::isfinite( gain ) ? std::clamp( gain, 0.0f, 4.0f ) : 0.0f;
	}

	// Renders one real-time stereo L/R voice-coil haptic block (strictly ZERO heap allocations!).
	// Optional `audioInL` / `audioInR` feed low-pass filtered procedural audio envelope extraction.
	void renderStereoBlock( std::span<float> outLeft, std::span<float> outRight,
							std::span<const float> audioInL = {},
							std::span<const float> audioInR = {} ) noexcept {
		const size_t n = std::min( outLeft.size(), outRight.size() );
		if ( n == 0u )
			return;

		const double sampleRate = static_cast<double>( std::max<uint32_t>( 1000u, cfg_.hapticSampleRateHz ) );
		const double dt = 1.0 / sampleRate;
		const float dtF = static_cast<float>( dt );

		// 1-pole LPF coefficient: alpha = 1 - exp(-2*pi*fc / fs)
		const float lpfAlpha = 1.0f - std::exp( -kFrontierInputTwoPi * cfg_.hapticAudioLpfCutoffHz * dtF );
		const float attackCoeff = 1.0f - std::exp( -dtF / 0.0025f ); // 2.5 ms fast tactile attack
		const float releaseCoeff = 1.0f - std::exp( -dtF / 0.045f ); // 45 ms natural LRA ring-down
		const double resOmega = static_cast<double>( kFrontierInputTwoPi ) *
								static_cast<double>( clampLraFreq( cfg_.hapticLraResonantHz ) ) * dt;
		const double carOmegaL =
			static_cast<double>( kFrontierInputTwoPi ) * static_cast<double>( carrierFreqL_ ) * dt;
		const double carOmegaR =
			static_cast<double>( kFrontierInputTwoPi ) * static_cast<double>( carrierFreqR_ ) * dt;
		const float softGain = cfg_.hapticSoftClipGain;

		for ( size_t i = 0u; i < n; ++i ) {
			float sumL = 0.0f;
			float sumR = 0.0f;

			// 1. Resonant damped impact impulses with frequency chirp.
			for ( auto& imp : impulses_ ) {
				if ( !imp.active )
					continue;
				const float tNorm = std::clamp( imp.elapsedSec / imp.durationSec, 0.0f, 1.0f );
				const float freq = imp.startFreqHz + ( imp.endFreqHz - imp.startFreqHz ) * tNorm;
				const float env = imp.amplitude * std::exp( -imp.decayRate * imp.elapsedSec );
				const float sample = env * static_cast<float>( std::sin( imp.phaseRad ) );
				sumL += sample * imp.gainL;
				sumR += sample * imp.gainR;

				imp.phaseRad += static_cast<double>( kFrontierInputTwoPi ) * static_cast<double>( freq ) * dt;
				if ( imp.phaseRad > static_cast<double>( kFrontierInputTwoPi ) )
					imp.phaseRad -= static_cast<double>( kFrontierInputTwoPi );
				imp.elapsedSec += dtF;
				if ( imp.elapsedSec >= imp.durationSec ) {
					imp.active = false;
				}
			}

			// 2. Continuous dual-channel LRA resonant carrier waveforms (80-320 Hz).
			if ( carrierAmpL_ > 1e-4f ) {
				sumL += carrierAmpL_ * static_cast<float>( std::sin( carrierPhaseL_ ) );
			}
			if ( carrierAmpR_ > 1e-4f ) {
				sumR += carrierAmpR_ * static_cast<float>( std::sin( carrierPhaseR_ ) );
			}
			carrierPhaseL_ += carOmegaL;
			if ( carrierPhaseL_ > static_cast<double>( kFrontierInputTwoPi ) )
				carrierPhaseL_ -= static_cast<double>( kFrontierInputTwoPi );
			carrierPhaseR_ += carOmegaR;
			if ( carrierPhaseR_ > static_cast<double>( kFrontierInputTwoPi ) )
				carrierPhaseR_ -= static_cast<double>( kFrontierInputTwoPi );

			// 3. Low-pass filtered procedural audio envelope extraction -> LRA tactile carrier.
			const float aInL = ( i < audioInL.size() ) ? audioInL[i] : 0.0f;
			const float aInR = ( i < audioInR.size() ) ? audioInR[i] : aInL;
			const float envValL = envL_.processSample( aInL, lpfAlpha, attackCoeff, releaseCoeff );
			const float envValR = envR_.processSample( aInR, lpfAlpha, attackCoeff, releaseCoeff );
			if ( audioDriveGain_ > 1e-4f ) {
				sumL += envValL * audioDriveGain_ * static_cast<float>( std::sin( audioCarrierPhaseL_ ) );
				sumR += envValR * audioDriveGain_ * static_cast<float>( std::sin( audioCarrierPhaseR_ ) );
			}
			audioCarrierPhaseL_ += resOmega;
			if ( audioCarrierPhaseL_ > static_cast<double>( kFrontierInputTwoPi ) )
				audioCarrierPhaseL_ -= static_cast<double>( kFrontierInputTwoPi );
			audioCarrierPhaseR_ += resOmega;
			if ( audioCarrierPhaseR_ > static_cast<double>( kFrontierInputTwoPi ) )
				audioCarrierPhaseR_ -= static_cast<double>( kFrontierInputTwoPi );

			outLeft[i] = std::tanh( sumL * softGain );
			outRight[i] = std::tanh( sumR * softGain );
		}
	}

	[[nodiscard]] uint32_t activeImpulseCount() const noexcept {
		uint32_t c = 0u;
		for ( const auto& imp : impulses_ ) {
			if ( imp.active )
				++c;
		}
		return c;
	}

	[[nodiscard]] uint32_t maxImpulsesCapacity() const noexcept {
		return static_cast<uint32_t>( impulses_.size() );
	}

	[[nodiscard]] size_t memoryBytes() const noexcept {
		return impulses_.capacity() * sizeof( ActiveImpulse ) + sizeof( HdVoiceCoilHapticsSynth );
	}
};

// ============================================================================
// 5. Multi-Device Hot-Swap & Accessibility Remapping
//    (Hold-to-Toggle, Rapid-Tap Assist, One-Handed Mirror Bindings)
// ============================================================================
enum class InputDeviceKind : uint8_t {
	KeyboardMouse = 0,
	Gamepad = 1,
	DualSense = 2,
	Gyro = 3,
	AdaptiveController = 4,
};

enum class AccessibilityAssistMode : uint8_t {
	Direct = 0,
	HoldToToggle = 1,
	RapidTapAssist = 2,
};

// Canonical logical button/control codes supporting symmetric one-handed mirroring.
enum CanonicalControlCode : uint16_t {
	kCtrlNone = 0u,
	kCtrlLeftBumper = 10u,
	kCtrlRightBumper = 11u,
	kCtrlLeftTrigger = 12u,
	kCtrlRightTrigger = 13u,
	kCtrlLeftStickClick = 14u,
	kCtrlRightStickClick = 15u,
	kCtrlDPadUp = 20u,
	kCtrlDPadDown = 21u,
	kCtrlDPadLeft = 22u,
	kCtrlDPadRight = 23u,
	kCtrlFaceNorth = 24u,
	kCtrlFaceSouth = 25u,
	kCtrlFaceWest = 26u,
	kCtrlFaceEast = 27u,
	kCtrlLeftStickX = 30u,
	kCtrlRightStickX = 31u,
	kCtrlLeftStickY = 32u,
	kCtrlRightStickY = 33u,
};

[[nodiscard]] inline uint16_t mirrorControlCodeOneHanded( uint16_t code ) noexcept {
	switch ( code ) {
		case kCtrlLeftBumper:
			return kCtrlRightBumper;
		case kCtrlRightBumper:
			return kCtrlLeftBumper;
		case kCtrlLeftTrigger:
			return kCtrlRightTrigger;
		case kCtrlRightTrigger:
			return kCtrlLeftTrigger;
		case kCtrlLeftStickClick:
			return kCtrlRightStickClick;
		case kCtrlRightStickClick:
			return kCtrlLeftStickClick;
		case kCtrlDPadUp:
			return kCtrlFaceNorth;
		case kCtrlFaceNorth:
			return kCtrlDPadUp;
		case kCtrlDPadDown:
			return kCtrlFaceSouth;
		case kCtrlFaceSouth:
			return kCtrlDPadDown;
		case kCtrlDPadLeft:
			return kCtrlFaceWest;
		case kCtrlFaceWest:
			return kCtrlDPadLeft;
		case kCtrlDPadRight:
			return kCtrlFaceEast;
		case kCtrlFaceEast:
			return kCtrlDPadRight;
		case kCtrlLeftStickX:
			return kCtrlRightStickX;
		case kCtrlRightStickX:
			return kCtrlLeftStickX;
		case kCtrlLeftStickY:
			return kCtrlRightStickY;
		case kCtrlRightStickY:
			return kCtrlLeftStickY;
		default:
			return code;
	}
}

struct ConnectedDevice {
	uint32_t deviceId = 0u;
	InputDeviceKind kind = InputDeviceKind::Gamepad;
	bool connected = false;
	bool hasAdaptiveTriggers = false;
	bool hasHdHaptics = false;
	bool hasGyro = false;
	bool isAdaptiveAccessibility = false;
	uint64_t lastActiveTimestampNs = 0u;
	std::array<char, 48> name{};
};

struct RemapRule {
	uint16_t physicalCode = kCtrlNone;
	uint16_t logicalAction = 0u;
	AccessibilityAssistMode assistMode = AccessibilityAssistMode::Direct;
	float rapidTapHz = 0.0f; // 0 = use config rapidTapDefaultHz
};

struct RemapProfile {
	uint32_t profileId = 0u;
	std::array<char, 48> name{};
	bool oneHandedMirror = false;
	std::vector<RemapRule> rules{};
};

struct RemappedActionState {
	uint16_t logicalAction = 0u;
	bool active = false;
	bool pulseTriggered = false; // True on rising edge or rapid-tap pulse tick
	bool toggledLatched = false;
};

class MultiDeviceRemapper {
	struct RuleRuntimeState {
		bool physDown = false;
		bool toggledOn = false;
		double lastToggleTimeSec = -10.0;
		double rapidTapPhaseSec = 0.0;
		bool rapidPulseHigh = false;
		uint64_t lastFrameEpoch = 0u;
		double lastEvalClockSec = 0.0;
	};

	AdaptiveHapticsAndSubframeInputConfig cfg_{};
	std::vector<ConnectedDevice> devices_{};
	std::vector<RemapProfile> profiles_{};
	std::vector<std::vector<RuleRuntimeState>> ruleStates_{};
	uint32_t activeProfileIndex_ = 0u;
	uint32_t activeDeviceId_ = 0u;
	uint64_t hotSwapCount_ = 0u;
	double clockSec_ = 0.0;
	uint64_t frameEpoch_ = 0u;
	bool frameClockAdvanced_ = false;

	static void applyDeviceCapabilitiesAndName( ConnectedDevice& dev, InputDeviceKind kind,
												std::string_view name ) noexcept {
		dev.kind = kind;
		dev.hasAdaptiveTriggers = ( kind == InputDeviceKind::DualSense );
		dev.hasHdHaptics = ( kind == InputDeviceKind::DualSense );
		dev.hasGyro = ( kind == InputDeviceKind::DualSense || kind == InputDeviceKind::Gyro );
		dev.isAdaptiveAccessibility = ( kind == InputDeviceKind::AdaptiveController );
		const size_t copyLen = std::min<size_t>( name.size(), dev.name.size() - 1u );
		if ( copyLen > 0u )
			std::memcpy( dev.name.data(), name.data(), copyLen );
		dev.name[copyLen] = '\0';
	}

public:
	MultiDeviceRemapper() { configure( AdaptiveHapticsAndSubframeInputConfig{} ); }
	explicit MultiDeviceRemapper( const AdaptiveHapticsAndSubframeInputConfig& cfg ) { configure( cfg ); }

	void configure( const AdaptiveHapticsAndSubframeInputConfig& cfg ) {
		cfg_ = cfg;
		devices_.clear();
		devices_.reserve( cfg_.initialDeviceCapacity );
		profiles_.clear();
		profiles_.reserve( cfg_.initialRemapProfileCapacity );
		ruleStates_.clear();
		ruleStates_.reserve( cfg_.initialRemapProfileCapacity );
		activeProfileIndex_ = 0u;
		activeDeviceId_ = 0u;
		hotSwapCount_ = 0u;
		clockSec_ = 0.0;
		frameEpoch_ = 0u;
		frameClockAdvanced_ = false;
	}

	// Explicitly advances the remapper frame clock once per simulation tick before polling controls.
	void beginFrame( double dtSec ) noexcept {
		const double safeDt = ( std::isfinite( dtSec ) && dtSec > 0.0 ) ? dtSec : 0.0;
		++frameEpoch_;
		clockSec_ += safeDt;
		frameClockAdvanced_ = true;
	}

	// Hot-plugs or reconnects a device (0 arbitrary cap when maxDevices == 0).
	bool connectDevice( uint32_t deviceId, InputDeviceKind kind, std::string_view name,
						uint64_t timestampNs = 0u ) {
		for ( auto& d : devices_ ) {
			if ( d.deviceId == deviceId ) {
				const bool wasDisconnected = !d.connected;
				d.connected = true;
				applyDeviceCapabilitiesAndName( d, kind, name );
				d.lastActiveTimestampNs = timestampNs;
				if ( wasDisconnected )
					++hotSwapCount_;
				activeDeviceId_ = deviceId;
				return true;
			}
		}
		if ( cfg_.maxDevices > 0u && devices_.size() >= cfg_.maxDevices )
			return false;
		ConnectedDevice dev{};
		dev.deviceId = deviceId;
		dev.connected = true;
		applyDeviceCapabilitiesAndName( dev, kind, name );
		dev.lastActiveTimestampNs = timestampNs;
		devices_.push_back( dev );
		activeDeviceId_ = deviceId;
		++hotSwapCount_;
		return true;
	}

	bool disconnectDevice( uint32_t deviceId ) noexcept {
		for ( auto& d : devices_ ) {
			if ( d.deviceId == deviceId && d.connected ) {
				d.connected = false;
				++hotSwapCount_;
				if ( activeDeviceId_ == deviceId ) {
					activeDeviceId_ = 0u;
					for ( const auto& other : devices_ ) {
						if ( other.connected ) {
							activeDeviceId_ = other.deviceId;
							break;
						}
					}
				}
				return true;
			}
		}
		return false;
	}

	void markDeviceActivity( uint32_t deviceId, uint64_t timestampNs ) noexcept {
		for ( auto& d : devices_ ) {
			if ( d.deviceId == deviceId && d.connected ) {
				d.lastActiveTimestampNs = timestampNs;
				if ( activeDeviceId_ != deviceId ) {
					activeDeviceId_ = deviceId;
					++hotSwapCount_;
				}
				return;
			}
		}
	}

	[[nodiscard]] uint32_t createProfile( std::string_view name, bool oneHandedMirror = false ) {
		if ( cfg_.maxRemapProfiles > 0u && profiles_.size() >= cfg_.maxRemapProfiles )
			return UINT32_MAX;
		const uint32_t idx = static_cast<uint32_t>( profiles_.size() );
		RemapProfile prof{};
		prof.profileId = idx;
		prof.oneHandedMirror = oneHandedMirror;
		prof.rules.reserve( cfg_.initialBindingCapacity );
		const size_t copyLen = std::min<size_t>( name.size(), prof.name.size() - 1u );
		if ( copyLen > 0u )
			std::memcpy( prof.name.data(), name.data(), copyLen );
		prof.name[copyLen] = '\0';
		profiles_.push_back( std::move( prof ) );
		std::vector<RuleRuntimeState> states;
		states.reserve( cfg_.initialBindingCapacity );
		ruleStates_.push_back( std::move( states ) );
		return idx;
	}

	bool addRule( uint32_t profileIndex, const RemapRule& rule ) {
		if ( profileIndex >= profiles_.size() )
			return false;
		profiles_[profileIndex].rules.push_back( rule );
		ruleStates_[profileIndex].push_back( RuleRuntimeState{} );
		return true;
	}

	bool setActiveProfile( uint32_t profileIndex ) noexcept {
		if ( profileIndex >= profiles_.size() )
			return false;
		activeProfileIndex_ = profileIndex;
		return true;
	}

	void setOneHandedMirror( uint32_t profileIndex, bool enabled ) noexcept {
		if ( profileIndex < profiles_.size() )
			profiles_[profileIndex].oneHandedMirror = enabled;
	}

	// Translates a physical control input through the active profile (respecting one-handed
	// mirroring, hold-to-toggle latching with debounce, and rapid-tap assist) with ZERO allocs!
	// Advances `clockSec_` at most once per frame even when multiple controls pass `dtSec` in the
	// same tick, and computes each rule's elapsed delta from `clockSec_` so controls evaluated with
	// `dtSec == 0` after `beginFrame()` or another control stay perfectly synchronized.
	RemappedActionState evaluateControl( uint16_t rawPhysicalCode, bool physDown ) noexcept {
		return evaluateControl( rawPhysicalCode, physDown, 0.0 );
	}

	RemappedActionState evaluateControl( uint16_t rawPhysicalCode, bool physDown, double dtSec ) noexcept {
		const double safeDt = ( std::isfinite( dtSec ) && dtSec > 0.0 ) ? dtSec : 0.0;
		RemappedActionState out{};
		if ( activeProfileIndex_ >= profiles_.size() )
			return out;

		const RemapProfile& prof = profiles_[activeProfileIndex_];
		auto& states = ruleStates_[activeProfileIndex_];
		const uint16_t effectiveCode =
			prof.oneHandedMirror ? mirrorControlCodeOneHanded( rawPhysicalCode ) : rawPhysicalCode;
		const double debounceSec = static_cast<double>( cfg_.holdToggleDebounceMs ) * 1e-3;

		for ( size_t i = 0u; i < prof.rules.size(); ++i ) {
			const RemapRule& r = prof.rules[i];
			if ( r.physicalCode != effectiveCode )
				continue;
			RuleRuntimeState& st = states[i];
			if ( safeDt > 0.0 && ( !frameClockAdvanced_ || st.lastFrameEpoch == frameEpoch_ ) ) {
				++frameEpoch_;
				clockSec_ += safeDt;
				frameClockAdvanced_ = true;
			}
			const double ruleDt = std::max( 0.0, clockSec_ - st.lastEvalClockSec );
			st.lastFrameEpoch = frameEpoch_;
			st.lastEvalClockSec = clockSec_;

			const bool rising = physDown && !st.physDown;
			st.physDown = physDown;
			out.logicalAction = r.logicalAction;

			switch ( r.assistMode ) {
				case AccessibilityAssistMode::Direct: {
					out.active = physDown;
					out.pulseTriggered = rising;
					out.toggledLatched = false;
					break;
				}
				case AccessibilityAssistMode::HoldToToggle: {
					if ( rising && ( clockSec_ - st.lastToggleTimeSec >= debounceSec ) ) {
						st.toggledOn = !st.toggledOn;
						st.lastToggleTimeSec = clockSec_;
						out.pulseTriggered = true;
					}
					out.active = st.toggledOn;
					out.toggledLatched = st.toggledOn;
					break;
				}
				case AccessibilityAssistMode::RapidTapAssist: {
					const float hz = ( r.rapidTapHz > 0.0f ) ? r.rapidTapHz : cfg_.rapidTapDefaultHz;
					const double period = 1.0 / std::max( 1.0, static_cast<double>( hz ) );
					if ( !physDown ) {
						st.rapidTapPhaseSec = 0.0;
						st.rapidPulseHigh = false;
						out.active = false;
						out.pulseTriggered = false;
					} else {
						if ( rising ) {
							st.rapidTapPhaseSec = 0.0;
							st.rapidPulseHigh = true;
							out.active = true;
							out.pulseTriggered = true;
						} else {
							st.rapidTapPhaseSec += ruleDt;
							if ( st.rapidTapPhaseSec >= period ) {
								st.rapidTapPhaseSec = std::fmod( st.rapidTapPhaseSec, period );
								st.rapidPulseHigh = true;
								out.pulseTriggered = true;
							} else {
								st.rapidPulseHigh = ( st.rapidTapPhaseSec < 0.5 * period );
								out.pulseTriggered = false;
							}
							out.active = st.rapidPulseHigh;
						}
					}
					break;
				}
			}
			return out;
		}
		return out;
	}

	[[nodiscard]] uint32_t connectedDeviceCount() const noexcept {
		uint32_t c = 0u;
		for ( const auto& d : devices_ ) {
			if ( d.connected )
				++c;
		}
		return c;
	}

	[[nodiscard]] uint32_t activeDeviceId() const noexcept { return activeDeviceId_; }
	[[nodiscard]] uint64_t hotSwapCount() const noexcept { return hotSwapCount_; }
	[[nodiscard]] uint32_t profileCount() const noexcept { return static_cast<uint32_t>( profiles_.size() ); }
	[[nodiscard]] const ConnectedDevice* findDevice( uint32_t deviceId ) const noexcept {
		for ( const auto& d : devices_ ) {
			if ( d.deviceId == deviceId )
				return &d;
		}
		return nullptr;
	}

	[[nodiscard]] size_t memoryBytes() const noexcept {
		size_t bytes =
			devices_.capacity() * sizeof( ConnectedDevice ) + profiles_.capacity() * sizeof( RemapProfile ) +
			ruleStates_.capacity() * sizeof( std::vector<RuleRuntimeState> ) + sizeof( MultiDeviceRemapper );
		for ( const auto& p : profiles_ )
			bytes += p.rules.capacity() * sizeof( RemapRule );
		for ( const auto& s : ruleStates_ )
			bytes += s.capacity() * sizeof( RuleRuntimeState );
		return bytes;
	}
};

// ============================================================================
// 6. Unified Composable Facade (Optional Convenience Wrapper)
// ============================================================================
struct FrontierInputAndHapticsRuntime {
	AdaptiveHapticsAndSubframeInputConfig config{};
	SubframeInputStream subframe{};
	AdaptiveTriggerSynthesizer triggers{};
	HdVoiceCoilHapticsSynth haptics{};
	MultiDeviceRemapper remapper{};

	void configure( const AdaptiveHapticsAndSubframeInputConfig& cfg ) {
		config = cfg;
		subframe.configure( cfg );
		triggers.configure( cfg );
		haptics.configure( cfg );
		remapper.configure( cfg );
	}

	[[nodiscard]] size_t totalMemoryBytes() const noexcept {
		return subframe.memoryBytes() + sizeof( triggers ) + haptics.memoryBytes() + remapper.memoryBytes();
	}
};

} // namespace engine::input::frontier
