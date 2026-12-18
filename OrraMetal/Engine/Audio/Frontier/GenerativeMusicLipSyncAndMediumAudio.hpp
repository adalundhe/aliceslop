#pragma once
// Frontier Generative Adaptive Music Engine, Real-Time Phoneme/Viseme FACS Lip-Sync
// Analyzer & Physical Acoustic Medium-Transition DSP (Air <-> Water <-> Solid <-> Vacuum).
//
// Strictly opt-in (0 heap bytes / 0 cycles until prepare() is invoked).
// Pure C++20: compiles cleanly without Objective-C or game-layer includes.
// Real-time DSP render and analysis callbacks are 100% lock-free and zero-allocation.

#include "Engine/Audio/Frontier/GenerativeMusicLipSyncAndMediumAudio.h"
#include "Engine/Core/Config.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <span>
#include <string_view>
#include <type_traits>
#include <vector>

namespace engine::audio::frontier {

static_assert( std::is_trivially_copyable_v<MusicalClockState> );
static_assert( std::is_trivially_copyable_v<VerticalRemixState> );
static_assert( std::is_trivially_copyable_v<HorizontalTransitionTelemetry> );
static_assert( std::is_trivially_copyable_v<SectionMusicalSpec> );
static_assert( std::is_trivially_copyable_v<VisemeWeights> );
static_assert( std::is_trivially_copyable_v<FacsLipSyncWeights> );
static_assert( std::is_trivially_copyable_v<SpeechFrameFeatures> );
static_assert( std::is_trivially_copyable_v<TimedVisemeCue> );
static_assert( std::is_trivially_copyable_v<AcousticMediumProperties> );
static_assert( std::is_trivially_copyable_v<MediumTransitionParams> );
static_assert( std::is_trivially_copyable_v<MediumTransitionTelemetry> );

inline constexpr size_t kGenAudioCacheLine = 128u;

// ============================================================================
// Strict Mirrored Config Schema
// ============================================================================

struct GenerativeMusicLipSyncAndMediumAudioConfig {
	uint32_t sampleRateHz = 48000u;
	uint32_t maxBlockSize = 512u;
	float defaultBpm = 120.0f;
	uint32_t defaultBeatsPerBar = 4u;
	uint32_t defaultBeatUnit = 4u;
	uint32_t subdivisionsPerBeat = 4u;
	float verticalCrossfadeMs = 250.0f;
	float horizontalTailOverlapMs = 600.0f;
	float stingerGain = 0.65f;
	float musicMasterGain = 0.80f;
	uint32_t musicCommandQueueCapacity = 64u;
	float karplusMinFreqHz = 40.0f;
	float karplusDefaultDamping = 0.996f;
	float synthFilterCutoffHz = 3200.0f;
	float synthFilterResonanceQ = 0.85f;

	float lipsyncNoiseFloorRms = 0.012f;
	float lipsyncVisemeAttackMs = 14.0f;
	float lipsyncVisemeReleaseMs = 65.0f;
	float lipsyncOnsetThresholdDb = 6.0f;
	uint32_t lipsyncMaxTimelineCues = 256u;
	float lipsyncDefaultPhonemesPerSec = 12.0f;
	float lipsyncCoarticulationOverlapMs = 35.0f;

	float airSpeedOfSoundMps = 343.0f;
	float airDensityKgM3 = 1.2041f;
	float airHumidity01 = 0.50f;
	float airTemperatureC = 20.0f;
	float waterSpeedOfSoundMps = 1480.0f;
	float waterDensityKgM3 = 998.2f;
	float waterSalinityPpt = 0.0f;
	float waterPh = 8.0f;
	float underwaterSubmersionCutoffHz = 550.0f;
	float underwaterBubbleResonanceHz = 820.0f;
	float underwaterBubbleRateHz = 5.5f;
	float boneConductionResonanceHz = 360.0f;
	float boneConductionBandwidthHz = 650.0f;
	float defaultWallSurfaceMassKgM2 = 60.0f;
	float maxDopplerDelayMs = 120.0f;
	float maxDopplerPitchRatio = 2.0f;
	float mediumParamSlewMs = 15.0f;

	[[nodiscard]] static engine::core::ConfigResult<GenerativeMusicLipSyncAndMediumAudioConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		GenerativeMusicLipSyncAndMediumAudioConfig c{};
		c.sampleRateHz = r.requireUintAtLeast( "sample_rate_hz", 8000u );
		c.maxBlockSize = r.requireUintAtLeast( "max_block_size", 16u );
		c.defaultBpm = r.requireFloat( "default_bpm", 20.0f, 360.0f );
		c.defaultBeatsPerBar = r.requireUint( "default_beats_per_bar", 1u, 32u );
		c.defaultBeatUnit = r.requirePowerOfTwoUint( "default_beat_unit", 1u, 32u );
		c.subdivisionsPerBeat = r.requireUint( "subdivisions_per_beat", 1u, 16u );
		c.verticalCrossfadeMs = r.requireFloatAtLeast( "vertical_crossfade_ms", 1.0f );
		c.horizontalTailOverlapMs = r.requireFloatAtLeast( "horizontal_tail_overlap_ms", 0.0f );
		c.stingerGain = r.requireFloat( "stinger_gain", 0.0f, 4.0f );
		c.musicMasterGain = r.requireFloat( "music_master_gain", 0.0f, 4.0f );
		c.musicCommandQueueCapacity = r.requirePowerOfTwoUint( "music_command_queue_capacity", 8u );
		c.karplusMinFreqHz = r.requireFloat( "karplus_min_freq_hz", 16.0f, 500.0f );
		c.karplusDefaultDamping = r.requireFloat( "karplus_default_damping", 0.80f, 0.9999f );
		c.synthFilterCutoffHz = r.requireFloatAtLeast( "synth_filter_cutoff_hz", 80.0f );
		c.synthFilterResonanceQ = r.requireFloat( "synth_filter_resonance_q", 0.5f, 16.0f );

		c.lipsyncNoiseFloorRms = r.requireFloat( "lipsync_noise_floor_rms", 1.0e-5f, 0.5f );
		c.lipsyncVisemeAttackMs = r.requireFloat( "lipsync_viseme_attack_ms", 1.0f, 500.0f );
		c.lipsyncVisemeReleaseMs = r.requireFloat( "lipsync_viseme_release_ms", 1.0f, 1000.0f );
		c.lipsyncOnsetThresholdDb = r.requireFloat( "lipsync_onset_threshold_db", 1.0f, 36.0f );
		c.lipsyncMaxTimelineCues = r.requireUintAtLeast( "lipsync_max_timeline_cues", 16u );
		c.lipsyncDefaultPhonemesPerSec = r.requireFloat( "lipsync_default_phonemes_per_sec", 2.0f, 40.0f );
		c.lipsyncCoarticulationOverlapMs = r.requireFloat( "lipsync_coarticulation_overlap_ms", 0.0f, 250.0f );

		c.airSpeedOfSoundMps = r.requireFloat( "air_speed_of_sound_mps", 150.0f, 600.0f );
		c.airDensityKgM3 = r.requireFloat( "air_density_kg_m3", 0.1f, 10.0f );
		c.airHumidity01 = r.requireFloat( "air_humidity_01", 0.01f, 1.0f );
		c.airTemperatureC = r.requireFloat( "air_temperature_c", -60.0f, 80.0f );
		c.waterSpeedOfSoundMps = r.requireFloat( "water_speed_of_sound_mps", 1000.0f, 2000.0f );
		c.waterDensityKgM3 = r.requireFloat( "water_density_kg_m3", 900.0f, 1200.0f );
		c.waterSalinityPpt = r.requireFloat( "water_salinity_ppt", 0.0f, 50.0f );
		c.waterPh = r.requireFloat( "water_ph", 5.0f, 10.0f );
		c.underwaterSubmersionCutoffHz = r.requireFloatAtLeast( "underwater_submersion_cutoff_hz", 80.0f );
		c.underwaterBubbleResonanceHz = r.requireFloatAtLeast( "underwater_bubble_resonance_hz", 100.0f );
		c.underwaterBubbleRateHz = r.requireFloat( "underwater_bubble_rate_hz", 0.1f, 40.0f );
		c.boneConductionResonanceHz = r.requireFloatAtLeast( "bone_conduction_resonance_hz", 80.0f );
		c.boneConductionBandwidthHz = r.requireFloatAtLeast( "bone_conduction_bandwidth_hz", 40.0f );
		c.defaultWallSurfaceMassKgM2 = r.requireFloatAtLeast( "default_wall_surface_mass_kg_m2", 0.5f );
		c.maxDopplerDelayMs = r.requireFloatAtLeast( "max_doppler_delay_ms", 5.0f );
		c.maxDopplerPitchRatio = r.requireFloat( "max_doppler_pitch_ratio", 1.05f, 8.0f );
		c.mediumParamSlewMs = r.requireFloat( "medium_param_slew_ms", 0.5f, 500.0f );

		if ( r.ok() && c.lipsyncVisemeAttackMs > c.lipsyncVisemeReleaseMs ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "lipsync_viseme_attack_ms",
					"lipsync_viseme_attack_ms must be <= lipsync_viseme_release_ms" );
		}
		if ( r.ok() && c.karplusMinFreqHz >= 0.25f * float( c.sampleRateHz ) ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "karplus_min_freq_hz",
					"karplus_min_freq_hz must be < 0.25 * sample_rate_hz" );
		}
		if ( r.ok() && c.synthFilterCutoffHz >= 0.48f * float( c.sampleRateHz ) ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "synth_filter_cutoff_hz",
					"synth_filter_cutoff_hz must be < 0.48 * sample_rate_hz" );
		}
		if ( r.ok() && c.underwaterSubmersionCutoffHz >= 0.45f * float( c.sampleRateHz ) ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "underwater_submersion_cutoff_hz",
					"underwater_submersion_cutoff_hz must be < 0.45 * sample_rate_hz" );
		}
		if ( r.ok() && c.underwaterBubbleResonanceHz >= 0.45f * float( c.sampleRateHz ) ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "underwater_bubble_resonance_hz",
					"underwater_bubble_resonance_hz must be < 0.45 * sample_rate_hz" );
		}
		if ( r.ok() && c.boneConductionResonanceHz >= 0.45f * float( c.sampleRateHz ) ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "bone_conduction_resonance_hz",
					"bone_conduction_resonance_hz must be < 0.45 * sample_rate_hz" );
		}
		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<GenerativeMusicLipSyncAndMediumAudioConfig>(
				std::move( st ).error() );
		}
		return engine::core::configOk<GenerativeMusicLipSyncAndMediumAudioConfig>( c );
	}

	[[nodiscard]] static engine::core::ConfigResult<const GenerativeMusicLipSyncAndMediumAudioConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<GenerativeMusicLipSyncAndMediumAudioConfig>(
			"Audio/Frontier/GenerativeMusicLipSyncAndMediumAudio" );
	}
};

// ============================================================================
// Reusable Zero-Alloc Real-Time DSP Building Blocks
// ============================================================================

namespace gen_audio_detail {

[[nodiscard]] inline float clampF( float x, float lo, float hi ) noexcept {
	if ( !std::isfinite( x ) )
		return lo;
	return x < lo ? lo : ( x > hi ? hi : x );
}

[[nodiscard]] inline float flushDenormal( float x ) noexcept {
	return ( std::fabs( x ) < 1.0e-24f || !std::isfinite( x ) ) ? 0.0f : x;
}

[[nodiscard]] inline float smoothStep01( float edge0, float edge1, float x ) noexcept {
	const float denom = edge1 - edge0;
	if ( std::fabs( denom ) <= 1.0e-12f )
		return x >= edge1 ? 1.0f : 0.0f;
	const float t = clampF( ( x - edge0 ) / denom, 0.0f, 1.0f );
	return t * t * ( 3.0f - 2.0f * t );
}

[[nodiscard]] inline float onePoleCoeff( float timeMs, float sampleRateHz ) noexcept {
	const float sec = std::max( 1.0e-5f, timeMs * 0.001f );
	const float sr = std::max( 1.0f, sampleRateHz );
	return 1.0f - std::exp( -1.0f / ( sec * sr ) );
}

[[nodiscard]] inline uint32_t nextPowerOfTwoU32( uint32_t v ) noexcept {
	if ( v <= 1u )
		return 1u;
	--v;
	v |= v >> 1u;
	v |= v >> 2u;
	v |= v >> 4u;
	v |= v >> 8u;
	v |= v >> 16u;
	return v + 1u;
}

[[nodiscard]] inline uint32_t xorshift32( uint32_t& state ) noexcept {
	uint32_t x = state ? state : 0x9E3779B9u;
	x ^= x << 13u;
	x ^= x >> 17u;
	x ^= x << 5u;
	state = x;
	return x;
}

[[nodiscard]] inline float whiteNoiseBipolar( uint32_t& state ) noexcept {
	const uint32_t r = xorshift32( state );
	return ( float( r >> 8u ) * ( 2.0f / 16777216.0f ) ) - 1.0f;
}

// Polynomial band-limited step (PolyBLEP) residual for discontinuity at t=0 / t=1.
[[nodiscard]] inline float polyBlep( float t, float dt ) noexcept {
	if ( dt <= 0.0f )
		return 0.0f;
	if ( t < dt ) {
		const float u = t / dt;
		return u + u - u * u - 1.0f;
	}
	if ( t > 1.0f - dt ) {
		const float u = ( t - 1.0f ) / dt;
		return u * u + u + u + 1.0f;
	}
	return 0.0f;
}

// Polynomial band-limited ramp (PolyBLAMP) residual for slope discontinuity at t=0 / t=1.
[[nodiscard]] inline float polyBlamp( float t, float dt ) noexcept {
	if ( dt <= 0.0f )
		return 0.0f;
	if ( t < dt ) {
		const float u = t / dt - 1.0f;
		return -( 1.0f / 3.0f ) * u * u * u;
	}
	if ( t > 1.0f - dt ) {
		const float u = ( t - 1.0f ) / dt + 1.0f;
		return ( 1.0f / 3.0f ) * u * u * u;
	}
	return 0.0f;
}

[[nodiscard]] inline float dbToLinear( float db ) noexcept {
	return std::pow( 10.0f, clampF( db, -140.0f, 40.0f ) * 0.05f );
}

[[nodiscard]] inline float linearToDb( float lin ) noexcept {
	return 20.0f * std::log10( std::max( 1.0e-7f, lin ) );
}

[[nodiscard]] inline float gaussianScore( float x, float center, float sigma ) noexcept {
	const float d = ( x - center ) / std::max( 1.0f, sigma );
	return std::exp( -0.5f * d * d );
}

} // namespace gen_audio_detail

// Lock-free Single-Producer Single-Consumer ring buffer (pre-allocated in prepare()).
template <typename T> class AudioSpscRing {
	static_assert( std::is_trivially_copyable_v<T> );

	std::vector<T> slots_{};
	uint32_t mask_ = 0u;
	alignas( kGenAudioCacheLine ) std::atomic<uint32_t> writeIdx_{ 0u };
	alignas( kGenAudioCacheLine ) std::atomic<uint32_t> readIdx_{ 0u };

public:
	void prepare( uint32_t capacityPow2 ) {
		const uint32_t cap = std::max( 8u, gen_audio_detail::nextPowerOfTwoU32( capacityPow2 ) );
		slots_.assign( cap, T{} );
		mask_ = cap - 1u;
		writeIdx_.store( 0u, std::memory_order_relaxed );
		readIdx_.store( 0u, std::memory_order_relaxed );
	}

	void clear() noexcept {
		readIdx_.store( writeIdx_.load( std::memory_order_acquire ), std::memory_order_release );
	}

	[[nodiscard]] bool tryPush( const T& item ) noexcept {
		if ( slots_.empty() )
			return false;
		const uint32_t w = writeIdx_.load( std::memory_order_relaxed );
		const uint32_t nextW = ( w + 1u ) & mask_;
		if ( nextW == readIdx_.load( std::memory_order_acquire ) )
			return false;
		slots_[w] = item;
		writeIdx_.store( nextW, std::memory_order_release );
		return true;
	}

	[[nodiscard]] bool tryPop( T& out ) noexcept {
		if ( slots_.empty() )
			return false;
		const uint32_t r = readIdx_.load( std::memory_order_relaxed );
		if ( r == writeIdx_.load( std::memory_order_acquire ) )
			return false;
		out = slots_[r];
		readIdx_.store( ( r + 1u ) & mask_, std::memory_order_release );
		return true;
	}

	[[nodiscard]] uint32_t capacity() const noexcept { return uint32_t( slots_.size() ); }
	[[nodiscard]] size_t memoryBytes() const noexcept { return slots_.capacity() * sizeof( T ); }
};

// Unconditionally stable Andrew Simper (Cytomic) TPT State-Variable Filter.
class CytomicSvf {
	float k_ = 1.41421356f;
	float a1_ = 0.0f;
	float a2_ = 0.0f;
	float a3_ = 0.0f;
	float ic1eq_ = 0.0f;
	float ic2eq_ = 0.0f;

public:
	CytomicSvf() noexcept { setParams( 1000.0f, 0.70710678f, 48000.0f ); }

	void setParams( float cutoffHz, float q, float sampleRateHz ) noexcept {
		const float sr = std::max( 8000.0f, sampleRateHz );
		const float fc = gen_audio_detail::clampF( cutoffHz, 15.0f, 0.485f * sr );
		const float qClamped = gen_audio_detail::clampF( q, 0.5f, 24.0f );
		const float g = std::tan( kGenAudioPi * fc / sr );
		k_ = 1.0f / qClamped;
		a1_ = 1.0f / ( 1.0f + g * ( g + k_ ) );
		a2_ = g * a1_;
		a3_ = g * a2_;
	}

	void reset() noexcept {
		ic1eq_ = 0.0f;
		ic2eq_ = 0.0f;
	}

	void processAll( float x, float& lp, float& bp, float& hp, float& notch ) noexcept {
		const float in = std::isfinite( x ) ? x : 0.0f;
		const float v3 = in - ic2eq_;
		const float v1 = a1_ * ic1eq_ + a2_ * v3;
		const float v2 = ic2eq_ + a2_ * ic1eq_ + a3_ * v3;
		ic1eq_ = gen_audio_detail::flushDenormal( 2.0f * v1 - ic1eq_ );
		ic2eq_ = gen_audio_detail::flushDenormal( 2.0f * v2 - ic2eq_ );
		lp = v2;
		bp = v1;
		hp = in - k_ * v1 - v2;
		notch = in - k_ * v1;
	}

	[[nodiscard]] float processSample( float x, SvfFilterMode mode ) noexcept {
		float lp = 0.0f, bp = 0.0f, hp = 0.0f, notch = 0.0f;
		processAll( x, lp, bp, hp, notch );
		switch ( mode ) {
			case SvfFilterMode::LowPass:
				return lp;
			case SvfFilterMode::BandPass:
				return bp;
			case SvfFilterMode::HighPass:
				return hp;
			case SvfFilterMode::Notch:
				return notch;
		}
		return lp;
	}
};

// RBJ Direct-Form II Transposed Biquad Filter (zero-alloc, denormal-safe).
class BiquadFilter {
	float b0_ = 1.0f;
	float b1_ = 0.0f;
	float b2_ = 0.0f;
	float a1_ = 0.0f;
	float a2_ = 0.0f;
	float z1_ = 0.0f;
	float z2_ = 0.0f;

public:
	void setIdentity() noexcept {
		b0_ = 1.0f;
		b1_ = 0.0f;
		b2_ = 0.0f;
		a1_ = 0.0f;
		a2_ = 0.0f;
	}

	void reset() noexcept {
		z1_ = 0.0f;
		z2_ = 0.0f;
	}

	void setHighShelf( float freqHz, float gainDb, float slopeQ, float sampleRateHz ) noexcept {
		const float sr = std::max( 8000.0f, sampleRateHz );
		const float fc = gen_audio_detail::clampF( freqHz, 20.0f, 0.47f * sr );
		const float gDb = gen_audio_detail::clampF( gainDb, -48.0f, 24.0f );
		if ( std::fabs( gDb ) < 1.0e-3f ) {
			setIdentity();
			return;
		}
		const double A = std::pow( 10.0, double( gDb ) / 40.0 );
		const double w0 = kGenAudioTwoPiD * double( fc ) / double( sr );
		const double cosW = std::cos( w0 );
		const double sinW = std::sin( w0 );
		const double q = double( gen_audio_detail::clampF( slopeQ, 0.25f, 4.0f ) );
		const double alpha = sinW / ( 2.0 * q );
		const double twoSqrtAAlpha = 2.0 * std::sqrt( A ) * alpha;

		const double b0 = A * ( ( A + 1.0 ) + ( A - 1.0 ) * cosW + twoSqrtAAlpha );
		const double b1 = -2.0 * A * ( ( A - 1.0 ) + ( A + 1.0 ) * cosW );
		const double b2 = A * ( ( A + 1.0 ) + ( A - 1.0 ) * cosW - twoSqrtAAlpha );
		const double a0 = ( A + 1.0 ) - ( A - 1.0 ) * cosW + twoSqrtAAlpha;
		const double a1 = 2.0 * ( ( A - 1.0 ) - ( A + 1.0 ) * cosW );
		const double a2 = ( A + 1.0 ) - ( A - 1.0 ) * cosW - twoSqrtAAlpha;

		const double invA0 = 1.0 / std::max( 1.0e-12, a0 );
		b0_ = float( b0 * invA0 );
		b1_ = float( b1 * invA0 );
		b2_ = float( b2 * invA0 );
		a1_ = float( a1 * invA0 );
		a2_ = float( a2 * invA0 );
	}

	void setBandPass( float centerHz, float q, float sampleRateHz ) noexcept {
		const float sr = std::max( 8000.0f, sampleRateHz );
		const float fc = gen_audio_detail::clampF( centerHz, 20.0f, 0.47f * sr );
		const double w0 = kGenAudioTwoPiD * double( fc ) / double( sr );
		const double cosW = std::cos( w0 );
		const double sinW = std::sin( w0 );
		const double qClamped = double( gen_audio_detail::clampF( q, 0.25f, 16.0f ) );
		const double alpha = sinW / ( 2.0 * qClamped );
		const double a0 = 1.0 + alpha;
		const double invA0 = 1.0 / std::max( 1.0e-12, a0 );
		b0_ = float( alpha * invA0 );
		b1_ = 0.0f;
		b2_ = float( -alpha * invA0 );
		a1_ = float( ( -2.0 * cosW ) * invA0 );
		a2_ = float( ( 1.0 - alpha ) * invA0 );
	}

	[[nodiscard]] float processSample( float x ) noexcept {
		const float in = std::isfinite( x ) ? x : 0.0f;
		const float y = b0_ * in + z1_;
		z1_ = gen_audio_detail::flushDenormal( b1_ * in - a1_ * y + z2_ );
		z2_ = gen_audio_detail::flushDenormal( b2_ * in - a2_ * y );
		return std::isfinite( y ) ? y : 0.0f;
	}
};

// Band-limited PolyBLEP / PolyBLAMP oscillator with double-precision phase accumulator.
class PolyBlepOscillator {
	double phase_ = 0.0;

public:
	void reset( double phase01 = 0.0 ) noexcept { phase_ = phase01 - std::floor( phase01 ); }

	[[nodiscard]] float processSample( float freqHz, float sampleRateHz, SynthWaveform waveform,
									   float pulseWidth = 0.5f ) noexcept {
		const double sr = std::max( 8000.0, double( sampleRateHz ) );
		const double f = gen_audio_detail::clampF( freqHz, 0.0f, 0.48f * float( sr ) );
		const double dtD = f / sr;
		const float dt = float( dtD );
		const float t = float( phase_ );
		float out = 0.0f;

		switch ( waveform ) {
			case SynthWaveform::Sine:
				out = float( std::sin( kGenAudioTwoPiD * phase_ ) );
				break;
			case SynthWaveform::Saw:
				out = ( 2.0f * t - 1.0f ) - gen_audio_detail::polyBlep( t, dt );
				break;
			case SynthWaveform::Square: {
				const float pw = gen_audio_detail::clampF( pulseWidth, 0.05f, 0.95f );
				float t2 = t + ( 1.0f - pw );
				if ( t2 >= 1.0f )
					t2 -= 1.0f;
				out = ( t < pw ? 1.0f : -1.0f ) + gen_audio_detail::polyBlep( t, dt ) -
					  gen_audio_detail::polyBlep( t2, dt );
				break;
			}
			case SynthWaveform::Triangle: {
				const float rawTri = ( t < 0.5f ) ? ( 4.0f * t - 1.0f ) : ( 3.0f - 4.0f * t );
				float tHalf = t + 0.5f;
				if ( tHalf >= 1.0f )
					tHalf -= 1.0f;
				// Slope discontinuity +8 at t=0, -8 at t=0.5.
				out = rawTri + 4.0f * dt * gen_audio_detail::polyBlamp( t, dt ) -
					  4.0f * dt * gen_audio_detail::polyBlamp( tHalf, dt );
				break;
			}
			case SynthWaveform::Count:
				out = 0.0f;
				break;
		}

		phase_ += dtD;
		if ( phase_ >= 1.0 )
			phase_ -= std::floor( phase_ );
		return out;
	}
};

// Click-free ADSR Envelope Generator.
class AdsrEnvelope {
	enum class Stage : uint8_t { Idle = 0u, Attack, Decay, Sustain, Release };

	Stage stage_ = Stage::Idle;
	float level_ = 0.0f;
	float velocity_ = 1.0f;
	float attackSec_ = 0.01f;
	float decaySec_ = 0.12f;
	float sustainLevel_ = 0.65f;
	float releaseSec_ = 0.25f;

public:
	void reset() noexcept {
		stage_ = Stage::Idle;
		level_ = 0.0f;
	}

	void trigger( float velocity01, float attackSec, float decaySec, float sustainLevel,
				  float releaseSec ) noexcept {
		velocity_ = gen_audio_detail::clampF( velocity01, 0.0f, 1.0f );
		attackSec_ = std::max( 0.0005f, attackSec );
		decaySec_ = std::max( 0.001f, decaySec );
		sustainLevel_ = gen_audio_detail::clampF( sustainLevel, 0.0f, 1.0f );
		releaseSec_ = std::max( 0.002f, releaseSec );
		stage_ = Stage::Attack;
	}

	void release() noexcept {
		if ( stage_ != Stage::Idle )
			stage_ = Stage::Release;
	}

	[[nodiscard]] float processSample( float sampleRateHz ) noexcept {
		const float sr = std::max( 8000.0f, sampleRateHz );
		switch ( stage_ ) {
			case Stage::Idle:
				return 0.0f;
			case Stage::Attack:
				level_ += 1.0f / ( attackSec_ * sr );
				if ( level_ >= 1.0f ) {
					level_ = 1.0f;
					stage_ = Stage::Decay;
				}
				break;
			case Stage::Decay:
				level_ -= ( 1.0f - sustainLevel_ ) / ( decaySec_ * sr );
				if ( level_ <= sustainLevel_ ) {
					level_ = sustainLevel_;
					stage_ = ( sustainLevel_ > 1.0e-5f ) ? Stage::Sustain : Stage::Idle;
				}
				break;
			case Stage::Sustain:
				level_ = sustainLevel_;
				break;
			case Stage::Release: {
				// Exponential -60 dB (RT60 = ln(1000)) release over releaseSec_ with smooth floor to Idle.
				const float relStep = std::min( 1.0f, 6.90775528f / ( releaseSec_ * sr ) );
				level_ -= std::max( level_, 0.001f ) * relStep;
				if ( level_ <= 1.0e-5f ) {
					level_ = 0.0f;
					stage_ = Stage::Idle;
				}
				break;
			}
		}
		return level_ * velocity_;
	}

	[[nodiscard]] bool isActive() const noexcept { return stage_ != Stage::Idle; }
	[[nodiscard]] float level() const noexcept { return level_ * velocity_; }
};

// Pitch-accurate Karplus-Strong plucked string synthesizer with 1st-order Thiran allpass fractional delay.
// Zero allocations after prepare().
class KarplusStrongVoice {
	std::vector<float> delayLine_{};
	uint32_t sampleRateHz_ = 48000u;
	uint32_t writeIdx_ = 0u;
	uint32_t intDelay_ = 100u;
	float apCoeff_ = 0.0f;
	float lpPrev_ = 0.0f;
	float apPrevX_ = 0.0f;
	float apPrevY_ = 0.0f;
	float damping_ = 0.996f;
	float energyEnv_ = 0.0f;
	bool active_ = false;

public:
	void prepare( uint32_t sampleRateHz, float minFreqHz = 40.0f ) {
		sampleRateHz_ = std::max( 8000u, sampleRateHz );
		const float fMin = std::max( 16.0f, minFreqHz );
		const uint32_t needed =
			static_cast<uint32_t>( std::ceil( double( sampleRateHz_ ) / double( fMin ) ) ) + 16u;
		delayLine_.assign( std::max( 64u, needed ), 0.0f );
		reset();
	}

	void reset() noexcept {
		std::fill( delayLine_.begin(), delayLine_.end(), 0.0f );
		writeIdx_ = 0u;
		lpPrev_ = 0.0f;
		apPrevX_ = 0.0f;
		apPrevY_ = 0.0f;
		energyEnv_ = 0.0f;
		active_ = false;
	}

	void pluck( float freqHz, float velocity01, float damping = 0.996f, float brightness01 = 0.7f,
				uint32_t seed = 1337u ) noexcept {
		if ( delayLine_.size() < 16u )
			return;
		const uint32_t maxDelay = uint32_t( delayLine_.size() ) - 4u;
		const float sr = float( sampleRateHz_ );
		const float fClamped = gen_audio_detail::clampF( freqHz, sr / float( maxDelay ), 0.25f * sr );
		const float exactPeriod = sr / fClamped;
		// Averaging 2-tap LP introduces exact 0.5-sample phase delay; allpass handles fractional remainder.
		const float delayNeeded = std::max( 2.0f, exactPeriod - 0.5f );
		intDelay_ = std::min( maxDelay, static_cast<uint32_t>( std::floor( delayNeeded ) ) );
		const float frac = gen_audio_detail::clampF( delayNeeded - float( intDelay_ ), 0.0f, 0.999f );
		apCoeff_ = ( 1.0f - frac ) / ( 1.0f + frac );
		damping_ = gen_audio_detail::clampF( damping, 0.80f, 0.9998f );

		const float vel = gen_audio_detail::clampF( velocity01, 0.0f, 1.0f );
		const float bright = gen_audio_detail::clampF( brightness01, 0.05f, 1.0f );
		std::fill( delayLine_.begin(), delayLine_.end(), 0.0f );

		// Fill one period with DC-removed, brightness-shaped deterministic noise burst.
		uint32_t rng = seed ? seed : 0xA5A51337u;
		float lpState = 0.0f;
		float mean = 0.0f;
		for ( uint32_t i = 0u; i < intDelay_; ++i ) {
			const float n = gen_audio_detail::whiteNoiseBipolar( rng );
			lpState += bright * ( n - lpState );
			delayLine_[i] = lpState * vel;
			mean += delayLine_[i];
		}
		mean /= float( std::max( 1u, intDelay_ ) );
		for ( uint32_t i = 0u; i < intDelay_; ++i )
			delayLine_[i] -= mean;

		writeIdx_ = intDelay_ % uint32_t( delayLine_.size() );
		lpPrev_ = 0.0f;
		apPrevX_ = 0.0f;
		apPrevY_ = 0.0f;
		energyEnv_ = vel;
		active_ = vel > 1.0e-5f;
	}

	void release( float fastDamp = 0.94f ) noexcept {
		damping_ = std::min( damping_, gen_audio_detail::clampF( fastDamp, 0.80f, 0.995f ) );
	}

	[[nodiscard]] float processSample() noexcept {
		if ( !active_ || delayLine_.empty() )
			return 0.0f;
		const uint32_t sz = uint32_t( delayLine_.size() );
		const uint32_t readIdx = ( writeIdx_ + sz - intDelay_ ) % sz;
		const float delayed = delayLine_[readIdx];
		const float lp = 0.5f * ( delayed + lpPrev_ );
		lpPrev_ = delayed;
		const float ap = apCoeff_ * ( lp - apPrevY_ ) + apPrevX_;
		apPrevX_ = lp;
		apPrevY_ = gen_audio_detail::flushDenormal( ap );
		const float out = gen_audio_detail::flushDenormal( apPrevY_ * damping_ );
		delayLine_[writeIdx_] = out;
		writeIdx_ = ( writeIdx_ + 1u ) % sz;

		energyEnv_ = 0.9992f * energyEnv_ + 0.0008f * std::fabs( out );
		if ( energyEnv_ < 1.0e-5f && std::fabs( out ) < 1.0e-5f ) {
			active_ = false;
			return 0.0f;
		}
		return out;
	}

	[[nodiscard]] bool isActive() const noexcept { return active_; }
	[[nodiscard]] size_t memoryBytes() const noexcept { return delayLine_.capacity() * sizeof( float ); }
};

// Zero-alloc procedural percussion voice (Kick / Snare / HiHat / Rim).
class ProceduralPercussionVoice {
	PercussionVoiceKind kind_ = PercussionVoiceKind::Kick;
	bool active_ = false;
	float velocity_ = 0.0f;
	float timeSec_ = 0.0f;
	float phase_ = 0.0f;
	uint32_t rng_ = 1u;
	CytomicSvf filter_{};

public:
	void reset() noexcept {
		active_ = false;
		timeSec_ = 0.0f;
		phase_ = 0.0f;
		filter_.reset();
	}

	void trigger( PercussionVoiceKind kind, float velocity01, uint32_t seed, float sampleRateHz ) noexcept {
		kind_ = kind;
		velocity_ = gen_audio_detail::clampF( velocity01, 0.0f, 1.0f );
		timeSec_ = 0.0f;
		phase_ = 0.0f;
		rng_ = seed ? seed : 0x517CC1B7u;
		filter_.reset();
		if ( kind == PercussionVoiceKind::Snare )
			filter_.setParams( 2100.0f, 1.2f, sampleRateHz );
		else if ( kind == PercussionVoiceKind::HiHatClosed || kind == PercussionVoiceKind::HiHatOpen )
			filter_.setParams( 7600.0f, 1.5f, sampleRateHz );
		else if ( kind == PercussionVoiceKind::Rim )
			filter_.setParams( 1650.0f, 4.5f, sampleRateHz );
		active_ = velocity_ > 1.0e-4f;
	}

	[[nodiscard]] float processSample( float sampleRateHz ) noexcept {
		if ( !active_ )
			return 0.0f;
		const float sr = std::max( 8000.0f, sampleRateHz );
		const float dt = 1.0f / sr;
		float out = 0.0f;

		switch ( kind_ ) {
			case PercussionVoiceKind::Kick: {
				const float pitchHz = 46.0f + 115.0f * std::exp( -timeSec_ / 0.028f );
				const float amp = std::exp( -timeSec_ / 0.14f );
				const float click = std::exp( -timeSec_ / 0.003f ) * 0.35f;
				phase_ += kGenAudioTwoPi * pitchHz * dt;
				if ( phase_ >= kGenAudioTwoPi )
					phase_ -= kGenAudioTwoPi;
				out = ( std::sin( phase_ ) + click ) * amp;
				if ( timeSec_ > 0.45f )
					active_ = false;
				break;
			}
			case PercussionVoiceKind::Snare: {
				const float bodyAmp = std::exp( -timeSec_ / 0.055f );
				const float noiseAmp = std::exp( -timeSec_ / 0.11f );
				phase_ += kGenAudioTwoPi * 192.0f * dt;
				if ( phase_ >= kGenAudioTwoPi )
					phase_ -= kGenAudioTwoPi;
				const float n = filter_.processSample( gen_audio_detail::whiteNoiseBipolar( rng_ ),
													   SvfFilterMode::BandPass );
				out = 0.45f * std::sin( phase_ ) * bodyAmp + 0.85f * n * noiseAmp;
				if ( timeSec_ > 0.35f )
					active_ = false;
				break;
			}
			case PercussionVoiceKind::HiHatClosed:
			case PercussionVoiceKind::HiHatOpen: {
				const float decay = ( kind_ == PercussionVoiceKind::HiHatOpen ) ? 0.18f : 0.032f;
				const float amp = std::exp( -timeSec_ / decay );
				const float n = filter_.processSample( gen_audio_detail::whiteNoiseBipolar( rng_ ),
													   SvfFilterMode::HighPass );
				out = 0.55f * n * amp;
				if ( timeSec_ > decay * 5.0f )
					active_ = false;
				break;
			}
			case PercussionVoiceKind::Rim: {
				const float amp = std::exp( -timeSec_ / 0.022f );
				const float exc = ( timeSec_ < 0.0015f ) ? gen_audio_detail::whiteNoiseBipolar( rng_ ) : 0.0f;
				out = 1.6f * filter_.processSample( exc, SvfFilterMode::BandPass ) * amp;
				if ( timeSec_ > 0.09f )
					active_ = false;
				break;
			}
			case PercussionVoiceKind::Count:
				active_ = false;
				break;
		}
		timeSec_ += dt;
		return out * velocity_;
	}

	[[nodiscard]] bool isActive() const noexcept { return active_; }
};

// Scale & chord-progression theory utilities (zero-alloc).
namespace music_theory {

[[nodiscard]] inline uint8_t scaleLength( MusicalScaleKind scale ) noexcept {
	return ( scale == MusicalScaleKind::PentatonicMinor ) ? 5u : 7u;
}

[[nodiscard]] inline uint8_t scaleIntervalSemitones( MusicalScaleKind scale, uint32_t step ) noexcept {
	static constexpr uint8_t kMajor[7] = { 0, 2, 4, 5, 7, 9, 11 };
	static constexpr uint8_t kNaturalMinor[7] = { 0, 2, 3, 5, 7, 8, 10 };
	static constexpr uint8_t kDorian[7] = { 0, 2, 3, 5, 7, 9, 10 };
	static constexpr uint8_t kPhrygian[7] = { 0, 1, 3, 5, 7, 8, 10 };
	static constexpr uint8_t kLydian[7] = { 0, 2, 4, 6, 7, 9, 11 };
	static constexpr uint8_t kMixolydian[7] = { 0, 2, 4, 5, 7, 9, 10 };
	static constexpr uint8_t kHarmonicMinor[7] = { 0, 2, 3, 5, 7, 8, 11 };
	static constexpr uint8_t kPentMinor[5] = { 0, 3, 5, 7, 10 };

	const uint32_t len = scaleLength( scale );
	const uint32_t idx = step % len;
	switch ( scale ) {
		case MusicalScaleKind::Major:
			return kMajor[idx];
		case MusicalScaleKind::NaturalMinor:
			return kNaturalMinor[idx];
		case MusicalScaleKind::Dorian:
			return kDorian[idx];
		case MusicalScaleKind::Phrygian:
			return kPhrygian[idx];
		case MusicalScaleKind::Lydian:
			return kLydian[idx];
		case MusicalScaleKind::Mixolydian:
			return kMixolydian[idx];
		case MusicalScaleKind::HarmonicMinor:
			return kHarmonicMinor[idx];
		case MusicalScaleKind::PentatonicMinor:
			return kPentMinor[idx];
		case MusicalScaleKind::Count:
			return 0u;
	}
	return 0u;
}

[[nodiscard]] inline float scaleDegreeToMidi( uint8_t rootMidi, MusicalScaleKind scale,
											  int32_t degree ) noexcept {
	const int32_t len = int32_t( scaleLength( scale ) );
	int32_t octaves = degree / len;
	int32_t rem = degree % len;
	if ( rem < 0 ) {
		rem += len;
		--octaves;
	}
	const int32_t midi =
		int32_t( rootMidi ) + octaves * 12 + int32_t( scaleIntervalSemitones( scale, uint32_t( rem ) ) );
	return gen_audio_detail::clampF( float( midi ), 12.0f, 116.0f );
}

inline void buildTriadAndOctaveMidi( uint8_t rootMidi, MusicalScaleKind scale, int32_t chordDegree,
									 float outNotes[4] ) noexcept {
	outNotes[0] = scaleDegreeToMidi( rootMidi, scale, chordDegree );
	outNotes[1] = scaleDegreeToMidi( rootMidi, scale, chordDegree + 2 );
	outNotes[2] = scaleDegreeToMidi( rootMidi, scale, chordDegree + 4 );
	outNotes[3] = scaleDegreeToMidi( rootMidi, scale, chordDegree + 7 );
}

[[nodiscard]] inline SectionMusicalSpec defaultSectionSpec( GenerativeMusicSectionId id ) noexcept {
	SectionMusicalSpec s{};
	switch ( id ) {
		case GenerativeMusicSectionId::Ambient:
			s.rootMidiNote = 45u; // A2
			s.scale = MusicalScaleKind::Dorian;
			s.chordDegrees[0] = 0u;
			s.chordDegrees[1] = 3u;
			s.chordDegrees[2] = 5u;
			s.chordDegrees[3] = 4u;
			s.arpPattern = ArpPatternKind::Broken;
			s.kickMask16 = 0x0001u;
			s.snareMask16 = 0x0000u;
			s.hatMask16 = 0x0100u;
			s.filterCutoffHz = 1400.0f;
			s.pluckDamping = 0.997f;
			break;
		case GenerativeMusicSectionId::Exploration:
			s.rootMidiNote = 50u; // D3
			s.scale = MusicalScaleKind::Dorian;
			s.chordDegrees[0] = 0u;
			s.chordDegrees[1] = 5u;
			s.chordDegrees[2] = 3u;
			s.chordDegrees[3] = 4u;
			s.arpPattern = ArpPatternKind::UpDown;
			s.kickMask16 = 0x0101u;
			s.snareMask16 = 0x1000u;
			s.hatMask16 = 0x5555u;
			s.filterCutoffHz = 2600.0f;
			s.pluckDamping = 0.996f;
			break;
		case GenerativeMusicSectionId::Tension:
			s.rootMidiNote = 40u; // E2
			s.scale = MusicalScaleKind::Phrygian;
			s.chordDegrees[0] = 0u;
			s.chordDegrees[1] = 1u;
			s.chordDegrees[2] = 5u;
			s.chordDegrees[3] = 4u;
			s.arpPattern = ArpPatternKind::Down;
			s.kickMask16 = 0x1105u;
			s.snareMask16 = 0x1010u;
			s.hatMask16 = 0xAAAAu;
			s.filterCutoffHz = 2100.0f;
			s.pluckDamping = 0.994f;
			break;
		case GenerativeMusicSectionId::Combat:
			s.rootMidiNote = 45u; // A2
			s.scale = MusicalScaleKind::HarmonicMinor;
			s.chordDegrees[0] = 0u;
			s.chordDegrees[1] = 5u;
			s.chordDegrees[2] = 3u;
			s.chordDegrees[3] = 4u;
			s.arpPattern = ArpPatternKind::Up;
			s.kickMask16 = 0x4515u;
			s.snareMask16 = 0x1010u;
			s.hatMask16 = 0xFFFFu;
			s.filterCutoffHz = 4200.0f;
			s.pluckDamping = 0.993f;
			break;
		case GenerativeMusicSectionId::Boss:
			s.rootMidiNote = 38u; // D2
			s.scale = MusicalScaleKind::HarmonicMinor;
			s.chordDegrees[0] = 0u;
			s.chordDegrees[1] = 1u;
			s.chordDegrees[2] = 5u;
			s.chordDegrees[3] = 4u;
			s.arpPattern = ArpPatternKind::UpDown;
			s.kickMask16 = 0x5555u;
			s.snareMask16 = 0x1210u;
			s.hatMask16 = 0xFFFFu;
			s.filterCutoffHz = 5600.0f;
			s.pluckDamping = 0.992f;
			break;
		case GenerativeMusicSectionId::Bridge:
			s.rootMidiNote = 48u; // C3
			s.scale = MusicalScaleKind::Lydian;
			s.chordDegrees[0] = 0u;
			s.chordDegrees[1] = 1u;
			s.chordDegrees[2] = 4u;
			s.chordDegrees[3] = 3u;
			s.arpPattern = ArpPatternKind::Broken;
			s.kickMask16 = 0x0101u;
			s.snareMask16 = 0x0010u;
			s.hatMask16 = 0x4444u;
			s.filterCutoffHz = 3200.0f;
			s.pluckDamping = 0.996f;
			break;
		case GenerativeMusicSectionId::Victory:
			s.rootMidiNote = 50u; // D3
			s.scale = MusicalScaleKind::Major;
			s.chordDegrees[0] = 0u;
			s.chordDegrees[1] = 3u;
			s.chordDegrees[2] = 4u;
			s.chordDegrees[3] = 0u;
			s.arpPattern = ArpPatternKind::Up;
			s.kickMask16 = 0x1111u;
			s.snareMask16 = 0x1010u;
			s.hatMask16 = 0x5555u;
			s.filterCutoffHz = 4800.0f;
			s.pluckDamping = 0.997f;
			break;
		case GenerativeMusicSectionId::Count:
			break;
	}
	return s;
}

} // namespace music_theory

// ============================================================================
// 1. Beat/Bar-Quantized Adaptive Music Engine & Procedural Synth
// ============================================================================

class AdaptiveGenerativeMusicEngine {
	enum class CommandKind : uint8_t {
		SetIntensity = 0u,
		SetCustomStemMix = 1u,
		ScheduleTransition = 2u,
		TriggerStinger = 3u,
		SetTempo = 4u,
	};

	struct Command {
		CommandKind kind = CommandKind::SetIntensity;
		GenerativeMusicSectionId section = GenerativeMusicSectionId::Ambient;
		MusicalQuantizeGrid quantize = MusicalQuantizeGrid::NextBar;
		uint8_t flag = 0u;
		uint32_t u32Param = 0u;
		float fParam0 = 0.0f;
		float stemWeights[kVerticalRemixStemCount]{};
	};

	struct SynthDeck {
		GenerativeMusicSectionId sectionId = GenerativeMusicSectionId::Ambient;
		SectionMusicalSpec spec{};
		uint32_t sectionStepCounter = 0u;
		uint32_t pluckVoiceCursor = 0u;

		// Stem 0 (Ambient): 2 detuned pad oscillators + SVF + ADSR
		PolyBlepOscillator padOsc[3]{};
		AdsrEnvelope padEnv{};
		CytomicSvf padFilter{};
		float padFreqHz[3]{ 220.0f, 330.0f, 440.0f };

		// Stem 1 (Exploration): 2 Karplus-Strong plucked string voices
		KarplusStrongVoice plucks[2]{};

		// Stem 2 (Tension): pulsing bassline voice + SVF + ADSR
		PolyBlepOscillator bassOsc{};
		AdsrEnvelope bassEnv{};
		CytomicSvf bassFilter{};
		float bassFreqHz = 110.0f;

		// Stem 3 (Combat): rhythmic lead polyBLEP + SVF + percussion kit
		PolyBlepOscillator leadOsc{};
		AdsrEnvelope leadEnv{};
		CytomicSvf leadFilter{};
		float leadFreqHz = 440.0f;
		ProceduralPercussionVoice kick{};
		ProceduralPercussionVoice snare{};
		ProceduralPercussionVoice hat{};

		// Stem 4 (Boss): octave sub + harmonic saw power synth + SVF
		PolyBlepOscillator bossOscA{};
		PolyBlepOscillator bossOscB{};
		AdsrEnvelope bossEnv{};
		CytomicSvf bossFilter{};
		float bossFreqHz = 146.83f;

		void prepare( uint32_t sr, float karplusMinFreqHz ) {
			for ( auto& p : plucks )
				p.prepare( sr, karplusMinFreqHz );
			reset();
		}

		void reset() noexcept {
			sectionStepCounter = 0u;
			pluckVoiceCursor = 0u;
			for ( auto& o : padOsc )
				o.reset();
			padEnv.reset();
			padFilter.reset();
			for ( auto& p : plucks )
				p.reset();
			bassOsc.reset();
			bassEnv.reset();
			bassFilter.reset();
			leadOsc.reset();
			leadEnv.reset();
			leadFilter.reset();
			kick.reset();
			snare.reset();
			hat.reset();
			bossOscA.reset();
			bossOscB.reset();
			bossEnv.reset();
			bossFilter.reset();
		}

		void releaseAll() noexcept {
			padEnv.release();
			bassEnv.release();
			leadEnv.release();
			bossEnv.release();
			for ( auto& p : plucks )
				p.release( 0.94f );
		}

		void triggerStep( uint32_t stepInBar, uint32_t barInSection, float sampleRateHz, float configCutoffHz,
						  float configQ, uint32_t seedBase ) noexcept {
			const uint32_t chordSlot = barInSection & 3u;
			const int32_t degree = int32_t( spec.chordDegrees[chordSlot] );
			float chordNotes[4]{};
			music_theory::buildTriadAndOctaveMidi( spec.rootMidiNote, spec.scale, degree, chordNotes );

			const float effCutoff = std::min( configCutoffHz * 1.6f, spec.filterCutoffHz );
			padFilter.setParams( effCutoff * 0.48f, std::max( 0.6f, configQ * 0.85f ), sampleRateHz );
			bassFilter.setParams( effCutoff * 0.40f, configQ, sampleRateHz );
			leadFilter.setParams( effCutoff, configQ, sampleRateHz );
			bossFilter.setParams( effCutoff * 1.25f, std::min( 4.0f, configQ * 1.3f ), sampleRateHz );

			// Pad chord re-articulates cleanly on bar downbeat (step 0).
			if ( stepInBar == 0u ) {
				padFreqHz[0] = midiNoteToHz( chordNotes[0] );
				padFreqHz[1] = midiNoteToHz( chordNotes[1] );
				padFreqHz[2] = midiNoteToHz( chordNotes[2] );
				padEnv.trigger( 0.72f, 0.08f, 0.25f, 0.78f, 0.55f );
			}

			// Arpeggio / Karplus-Strong pluck on every 2nd 16th-note (8th notes).
			if ( ( stepInBar & 1u ) == 0u ) {
				const uint32_t arpIdxRaw = ( stepInBar >> 1u );
				uint32_t noteIdx = 0u;
				switch ( spec.arpPattern ) {
					case ArpPatternKind::Up:
						noteIdx = arpIdxRaw & 3u;
						break;
					case ArpPatternKind::Down:
						noteIdx = 3u - ( arpIdxRaw & 3u );
						break;
					case ArpPatternKind::UpDown: {
						static constexpr uint32_t kUpDown[6] = { 0u, 1u, 2u, 3u, 2u, 1u };
						noteIdx = kUpDown[arpIdxRaw % 6u];
						break;
					}
					case ArpPatternKind::Broken: {
						static constexpr uint32_t kBroken[4] = { 0u, 2u, 1u, 3u };
						noteIdx = kBroken[arpIdxRaw & 3u];
						break;
					}
				}
				const float pluckHz = midiNoteToHz( chordNotes[noteIdx] + 12.0f );
				KarplusStrongVoice& pv = plucks[pluckVoiceCursor & 1u];
				pluckVoiceCursor ^= 1u;
				pv.pluck( pluckHz, 0.75f, spec.pluckDamping, 0.68f, seedBase + stepInBar * 31u + 17u );
			}

			// Pulsing Tension bass on 8th notes.
			if ( ( stepInBar & 1u ) == 0u ) {
				const float bassMidi =
					( ( stepInBar & 3u ) == 0u ) ? ( chordNotes[0] - 12.0f ) : ( chordNotes[2] - 12.0f );
				bassFreqHz = midiNoteToHz( std::max( 24.0f, bassMidi ) );
				bassEnv.trigger( ( stepInBar == 0u ) ? 0.90f : 0.68f, 0.005f, 0.11f, 0.35f, 0.09f );
			}

			// Combat lead melody on syncopated 16th-note grid.
			if ( ( stepInBar % 3u ) == 0u ) {
				const uint32_t idx = ( stepInBar / 3u ) & 3u;
				leadFreqHz = midiNoteToHz( chordNotes[idx] + 12.0f );
				leadEnv.trigger( 0.72f, 0.008f, 0.12f, 0.42f, 0.14f );
			}

			// Boss driving octave power synth on every 4th step (quarter notes).
			if ( ( stepInBar & 3u ) == 0u ) {
				bossFreqHz = midiNoteToHz( chordNotes[0] );
				bossEnv.trigger( 0.85f, 0.006f, 0.16f, 0.55f, 0.20f );
			}

			// Procedural percussion masks (16-step pattern).
			const uint32_t bit = 1u << ( stepInBar & 15u );
			if ( ( spec.kickMask16 & bit ) != 0u )
				kick.trigger( PercussionVoiceKind::Kick, 0.88f, seedBase + 101u, sampleRateHz );
			if ( ( spec.snareMask16 & bit ) != 0u )
				snare.trigger( PercussionVoiceKind::Snare, 0.74f, seedBase + 211u, sampleRateHz );
			if ( ( spec.hatMask16 & bit ) != 0u ) {
				const bool openHat = ( stepInBar == 14u );
				hat.trigger( openHat ? PercussionVoiceKind::HiHatOpen : PercussionVoiceKind::HiHatClosed,
							 openHat ? 0.55f : 0.42f, seedBase + 307u, sampleRateHz );
			}
		}

		void renderSample( float sampleRateHz, const float stemGains[kVerticalRemixStemCount], float& outL,
						   float& outR ) noexcept {
			// Stem 0: Ambient pad
			float s0 = 0.0f;
			if ( padEnv.isActive() ) {
				const float e = padEnv.processSample( sampleRateHz );
				const float raw =
					0.40f * padOsc[0].processSample( padFreqHz[0], sampleRateHz, SynthWaveform::Triangle ) +
					0.32f *
						padOsc[1].processSample( padFreqHz[1] * 1.003f, sampleRateHz, SynthWaveform::Sine ) +
					0.28f * padOsc[2].processSample( padFreqHz[2] * 0.997f, sampleRateHz, SynthWaveform::Saw );
				s0 = padFilter.processSample( raw * e, SvfFilterMode::LowPass );
			}

			// Stem 1: Exploration Karplus-Strong plucks
			const float p0 = plucks[0].processSample();
			const float p1 = plucks[1].processSample();
			const float s1L = 0.65f * p0 + 0.35f * p1;
			const float s1R = 0.35f * p0 + 0.65f * p1;

			// Stem 2: Tension bassline
			float s2 = 0.0f;
			if ( bassEnv.isActive() ) {
				const float e = bassEnv.processSample( sampleRateHz );
				const float raw = bassOsc.processSample( bassFreqHz, sampleRateHz, SynthWaveform::Saw );
				s2 = bassFilter.processSample( raw * e, SvfFilterMode::LowPass );
			}

			// Stem 3: Combat lead + drums
			float s3Lead = 0.0f;
			if ( leadEnv.isActive() ) {
				const float e = leadEnv.processSample( sampleRateHz );
				const float raw =
					leadOsc.processSample( leadFreqHz, sampleRateHz, SynthWaveform::Square, 0.38f );
				s3Lead = leadFilter.processSample( raw * e, SvfFilterMode::LowPass );
			}
			const float drums = 0.55f * kick.processSample( sampleRateHz ) +
								0.40f * snare.processSample( sampleRateHz ) +
								0.30f * hat.processSample( sampleRateHz );
			const float s3L = 0.55f * s3Lead + drums;
			const float s3R = 0.45f * s3Lead + drums;

			// Stem 4: Boss power synth + extra punch
			float s4 = 0.0f;
			if ( bossEnv.isActive() ) {
				const float e = bossEnv.processSample( sampleRateHz );
				const float a = bossOscA.processSample( bossFreqHz, sampleRateHz, SynthWaveform::Saw );
				const float b =
					bossOscB.processSample( bossFreqHz * 2.004f, sampleRateHz, SynthWaveform::Square, 0.5f );
				s4 = bossFilter.processSample( 0.55f * ( a + 0.7f * b ) * e, SvfFilterMode::LowPass ) +
					 0.55f * drums;
			}

			outL = stemGains[0] * s0 + stemGains[1] * s1L + stemGains[2] * s2 + stemGains[3] * s3L +
				   stemGains[4] * s4;
			outR = stemGains[0] * s0 + stemGains[1] * s1R + stemGains[2] * s2 + stemGains[3] * s3R +
				   stemGains[4] * s4;
		}

		[[nodiscard]] size_t memoryBytes() const noexcept {
			return plucks[0].memoryBytes() + plucks[1].memoryBytes();
		}
	};

	struct StingerVoice {
		PolyBlepOscillator osc[3]{};
		AdsrEnvelope env{};
		CytomicSvf filter{};
		float freqsHz[3]{ 293.66f, 440.0f, 587.33f };
		float gain = 0.65f;
		float timeSec = 0.0f;

		void reset() noexcept {
			for ( auto& o : osc )
				o.reset();
			env.reset();
			filter.reset();
			timeSec = 0.0f;
		}

		void trigger( uint32_t stingerId, float rootMidi, float gainScale, float sampleRateHz ) noexcept {
			const float baseMidi = rootMidi + 12.0f + float( ( stingerId % 3u ) * 2u );
			freqsHz[0] = midiNoteToHz( baseMidi );
			freqsHz[1] = midiNoteToHz( baseMidi + 7.0f );
			freqsHz[2] = midiNoteToHz( baseMidi + 12.0f );
			gain = gen_audio_detail::clampF( gainScale, 0.0f, 4.0f );
			timeSec = 0.0f;
			filter.reset();
			filter.setParams( 4800.0f, 1.2f, sampleRateHz );
			env.trigger( 1.0f, 0.008f, 0.28f, 0.15f, 0.35f );
		}

		[[nodiscard]] float processSample( float sampleRateHz ) noexcept {
			if ( !env.isActive() )
				return 0.0f;
			const float e = env.processSample( sampleRateHz );
			timeSec += 1.0f / std::max( 8000.0f, sampleRateHz );
			if ( timeSec > 0.30f )
				env.release();
			const float s = 0.45f * osc[0].processSample( freqsHz[0], sampleRateHz, SynthWaveform::Saw ) +
							0.32f * osc[1].processSample( freqsHz[1], sampleRateHz, SynthWaveform::Triangle ) +
							0.23f * osc[2].processSample( freqsHz[2], sampleRateHz, SynthWaveform::Sine );
			return filter.processSample( s * e, SvfFilterMode::LowPass ) * gain;
		}

		[[nodiscard]] bool isActive() const noexcept { return env.isActive(); }
	};

	GenerativeMusicLipSyncAndMediumAudioConfig cfg_{};
	bool prepared_ = false;
	AudioSpscRing<Command> cmdRing_{};
	std::array<SectionMusicalSpec, size_t( GenerativeMusicSectionId::Count )> sectionSpecs_{};

	// Exact sample-accurate musical clock state.
	uint64_t samplePos_ = 0u;
	uint64_t tempoAnchorSample_ = 0u;
	uint64_t anchorBarOffset_ = 0u;
	uint64_t anchorBeatOffset_ = 0u;
	uint64_t anchorSubdivOffset_ = 0u;
	double samplesPerBeatExact_ = 24000.0;
	double samplesPerBarExact_ = 96000.0;
	double samplesPerSubdivExact_ = 6000.0;
	MusicalClockState clock_{};

	// Equal-power vertical remix state.
	VerticalRemixState vertical_{};
	float rawStemGains_[kVerticalRemixStemCount]{ 1.0f, 0.0f, 0.0f, 0.0f, 0.0f };
	float verticalSlewCoeff_ = 0.0001f;

	// Dual-deck horizontal resequencing + tail overlap + stinger.
	SynthDeck decks_[2]{};
	uint32_t activeDeckIdx_ = 0u;
	uint32_t tailTotalSamples_ = 0u;
	uint32_t tailRemainingSamples_ = 0u;
	bool pendingTransitionWithStinger_ = false;
	bool hasPendingStinger_ = false;
	uint64_t stingerScheduledSample_ = 0u;
	uint32_t pendingStingerId_ = 0u;
	float pendingStingerGainScale_ = 1.0f;
	StingerVoice stinger_{};
	HorizontalTransitionTelemetry horizontal_{};

	uint64_t nextSubdivTriggerSample_ = 0u;
	uint64_t nextSubdivRelIndex_ = 0u;

	[[nodiscard]] uint64_t relBarBoundarySample( uint64_t relBar ) const noexcept {
		return tempoAnchorSample_ +
			   static_cast<uint64_t>( std::llround( double( relBar ) * samplesPerBarExact_ ) );
	}

	[[nodiscard]] uint64_t relBeatBoundarySample( uint64_t relBeat ) const noexcept {
		return tempoAnchorSample_ +
			   static_cast<uint64_t>( std::llround( double( relBeat ) * samplesPerBeatExact_ ) );
	}

	[[nodiscard]] uint64_t relSubdivBoundarySample( uint64_t relSubdiv ) const noexcept {
		return tempoAnchorSample_ +
			   static_cast<uint64_t>( std::llround( double( relSubdiv ) * samplesPerSubdivExact_ ) );
	}

	void refreshClockFields() noexcept {
		const uint64_t relSamples =
			( samplePos_ >= tempoAnchorSample_ ) ? ( samplePos_ - tempoAnchorSample_ ) : 0u;
		const uint32_t bpb = std::max( 1u, clock_.beatsPerBar );
		const uint32_t spbDiv = std::max( 1u, clock_.subdivisionsPerBeat );

		uint64_t relBar = static_cast<uint64_t>( std::floor( double( relSamples ) / samplesPerBarExact_ ) );
		while ( relBar > 0u && relBarBoundarySample( relBar ) > samplePos_ )
			--relBar;
		while ( relBarBoundarySample( relBar + 1u ) <= samplePos_ )
			++relBar;

		uint64_t relBeat = static_cast<uint64_t>( std::floor( double( relSamples ) / samplesPerBeatExact_ ) );
		while ( relBeat > 0u && relBeatBoundarySample( relBeat ) > samplePos_ )
			--relBeat;
		while ( relBeatBoundarySample( relBeat + 1u ) <= samplePos_ )
			++relBeat;

		uint64_t relSub = static_cast<uint64_t>( std::floor( double( relSamples ) / samplesPerSubdivExact_ ) );
		while ( relSub > 0u && relSubdivBoundarySample( relSub ) > samplePos_ )
			--relSub;
		while ( relSubdivBoundarySample( relSub + 1u ) <= samplePos_ )
			++relSub;

		clock_.samplePosition = samplePos_;
		clock_.samplesPerBeatExact = samplesPerBeatExact_;
		clock_.samplesPerBarExact = samplesPerBarExact_;
		clock_.barIndex = anchorBarOffset_ + relBar;
		clock_.totalBeats = anchorBeatOffset_ + relBeat;
		clock_.totalSubdivisions = anchorSubdivOffset_ + relSub;
		clock_.beatInBar = uint32_t( relBeat % uint64_t( bpb ) );
		clock_.subdivisionInBeat = uint32_t( relSub % uint64_t( spbDiv ) );
		clock_.nextBarSample = relBarBoundarySample( relBar + 1u );
		clock_.nextBeatSample = relBeatBoundarySample( relBeat + 1u );
		clock_.nextSubdivisionSample = relSubdivBoundarySample( relSub + 1u );

		const uint64_t barStart = relBarBoundarySample( relBar );
		const uint64_t beatStart = relBeatBoundarySample( relBeat );
		clock_.barPhase01 =
			double( samplePos_ - barStart ) / std::max( 1.0, double( clock_.nextBarSample - barStart ) );
		clock_.beatPhase01 =
			double( samplePos_ - beatStart ) / std::max( 1.0, double( clock_.nextBeatSample - beatStart ) );
	}

	[[nodiscard]] uint64_t computeQuantizedTargetSample( MusicalQuantizeGrid grid ) noexcept {
		refreshClockFields();
		switch ( grid ) {
			case MusicalQuantizeGrid::Immediate:
				return samplePos_;
			case MusicalQuantizeGrid::NextSubdivision:
				return clock_.nextSubdivisionSample;
			case MusicalQuantizeGrid::NextBeat:
				return clock_.nextBeatSample;
			case MusicalQuantizeGrid::NextBar:
				return clock_.nextBarSample;
		}
		return clock_.nextBarSample;
	}

	void computeEqualPowerIntensityTargets( float intensity01 ) noexcept {
		const float clamped = gen_audio_detail::clampF( intensity01, 0.0f, 1.0f );
		vertical_.intensity01 = clamped;
		vertical_.customMixActive = 0u;
		for ( uint32_t k = 0u; k < kVerticalRemixStemCount; ++k )
			vertical_.stemTargetGains[k] = 0.0f;

		// Piecewise equal-power cosine panning across the 5 stems: sum(g^2) == 1.0 everywhere.
		const float pos = clamped * float( kVerticalRemixStemCount - 1u );
		uint32_t lo = static_cast<uint32_t>( std::floor( pos ) );
		if ( lo >= kVerticalRemixStemCount - 1u ) {
			vertical_.stemTargetGains[kVerticalRemixStemCount - 1u] = 1.0f;
		} else {
			const float frac = pos - float( lo );
			vertical_.stemTargetGains[lo] = std::cos( kGenAudioHalfPi * frac );
			vertical_.stemTargetGains[lo + 1u] = std::sin( kGenAudioHalfPi * frac );
		}
	}

	void applyCustomStemMixTargets( const float weights[kVerticalRemixStemCount] ) noexcept {
		vertical_.customMixActive = 1u;
		double sumSq = 0.0;
		for ( uint32_t k = 0u; k < kVerticalRemixStemCount; ++k ) {
			const float w = std::max( 0.0f, std::isfinite( weights[k] ) ? weights[k] : 0.0f );
			vertical_.stemTargetGains[k] = w;
			sumSq += double( w ) * double( w );
		}
		if ( sumSq > 1.0e-12 ) {
			const float invNorm = float( 1.0 / std::sqrt( sumSq ) );
			for ( uint32_t k = 0u; k < kVerticalRemixStemCount; ++k )
				vertical_.stemTargetGains[k] *= invNorm;
		}
	}

	void stepVerticalGains() noexcept {
		double sumSq = 0.0;
		for ( uint32_t k = 0u; k < kVerticalRemixStemCount; ++k ) {
			rawStemGains_[k] += verticalSlewCoeff_ * ( vertical_.stemTargetGains[k] - rawStemGains_[k] );
			rawStemGains_[k] = std::max( 0.0f, rawStemGains_[k] );
			sumSq += double( rawStemGains_[k] ) * double( rawStemGains_[k] );
		}
		if ( sumSq > 1.0e-12 ) {
			const float invNorm = float( 1.0 / std::sqrt( sumSq ) );
			double checkSq = 0.0;
			for ( uint32_t k = 0u; k < kVerticalRemixStemCount; ++k ) {
				const float g = rawStemGains_[k] * invNorm;
				vertical_.stemCurrentGains[k] = g;
				checkSq += double( g ) * double( g );
			}
			vertical_.sumSquaredGain = float( checkSq );
		} else {
			for ( uint32_t k = 0u; k < kVerticalRemixStemCount; ++k )
				vertical_.stemCurrentGains[k] = 0.0f;
			vertical_.sumSquaredGain = 0.0f;
		}
	}

	void applyTempoInternal( float bpm, uint32_t beatsPerBar ) noexcept {
		refreshClockFields();
		tempoAnchorSample_ = samplePos_;
		anchorBarOffset_ = clock_.barIndex;
		anchorBeatOffset_ = clock_.totalBeats;
		anchorSubdivOffset_ = clock_.totalSubdivisions;

		clock_.bpm = gen_audio_detail::clampF( bpm, 20.0f, 360.0f );
		if ( beatsPerBar > 0u )
			clock_.beatsPerBar = std::clamp( beatsPerBar, 1u, 32u );
		samplesPerBeatExact_ = ( 60.0 * double( clock_.sampleRateHz ) ) / double( clock_.bpm );
		samplesPerBarExact_ = samplesPerBeatExact_ * double( clock_.beatsPerBar );
		samplesPerSubdivExact_ = samplesPerBeatExact_ / double( std::max( 1u, clock_.subdivisionsPerBeat ) );
		nextSubdivRelIndex_ = 1u;
		nextSubdivTriggerSample_ = relSubdivBoundarySample( nextSubdivRelIndex_ );
		refreshClockFields();
	}

	void executeHorizontalTransitionNow() noexcept {
		const uint32_t oldIdx = activeDeckIdx_;
		const uint32_t newIdx = oldIdx ^ 1u;

		// Outgoing deck shifts cleanly to release tail overlap.
		decks_[oldIdx].releaseAll();
		tailTotalSamples_ = static_cast<uint32_t>(
			std::llround( double( cfg_.horizontalTailOverlapMs ) * 0.001 * double( cfg_.sampleRateHz ) ) );
		tailRemainingSamples_ = tailTotalSamples_;

		// Incoming deck starts fresh on exact beat 0 / bar 0 of the new section.
		activeDeckIdx_ = newIdx;
		SynthDeck& nextDeck = decks_[newIdx];
		nextDeck.reset();
		nextDeck.sectionId = horizontal_.pendingSection;
		const size_t specIdx = std::min( size_t( horizontal_.pendingSection ), sectionSpecs_.size() - 1u );
		nextDeck.spec = sectionSpecs_[specIdx];
		nextDeck.triggerStep( 0u, 0u, float( cfg_.sampleRateHz ), cfg_.synthFilterCutoffHz,
							  cfg_.synthFilterResonanceQ, uint32_t( samplePos_ & 0xFFFFFFFFu ) ^ 0x4219u );
		nextDeck.sectionStepCounter = 1u;

		horizontal_.activeSection = horizontal_.pendingSection;
		horizontal_.hasPendingTransition = 0u;
		horizontal_.lastTransitionSample = samplePos_;
		horizontal_.lastTransitionDriftSamples =
			static_cast<int64_t>( samplePos_ ) - static_cast<int64_t>( horizontal_.transitionScheduledSample );
		++horizontal_.transitionsCompleted;

		if ( pendingTransitionWithStinger_ ) {
			stinger_.trigger( horizontal_.transitionsCompleted, float( nextDeck.spec.rootMidiNote ),
							  cfg_.stingerGain, float( cfg_.sampleRateHz ) );
			horizontal_.stingerTriggerSample = samplePos_;
			++horizontal_.stingersTriggered;
			pendingTransitionWithStinger_ = false;
		}
	}

	void drainCommands() noexcept {
		Command cmd{};
		while ( cmdRing_.tryPop( cmd ) ) {
			switch ( cmd.kind ) {
				case CommandKind::SetIntensity:
					computeEqualPowerIntensityTargets( cmd.fParam0 );
					break;
				case CommandKind::SetCustomStemMix:
					applyCustomStemMixTargets( cmd.stemWeights );
					break;
				case CommandKind::ScheduleTransition:
					scheduleSectionTransitionImmediate( cmd.section, cmd.quantize, cmd.flag != 0u );
					break;
				case CommandKind::TriggerStinger:
					triggerStingerImmediate( cmd.u32Param, cmd.quantize, cmd.fParam0 );
					break;
				case CommandKind::SetTempo:
					applyTempoInternal( cmd.fParam0, cmd.u32Param );
					break;
			}
		}
	}

	void processSubBlock( float* outLeft, float* outRight, uint32_t numFrames ) noexcept {
		drainCommands();

		const float sr = float( clock_.sampleRateHz );
		const uint32_t stepsPerBar = std::max( 1u, clock_.beatsPerBar * clock_.subdivisionsPerBeat );
		const float masterGain = cfg_.musicMasterGain;

		for ( uint32_t i = 0u; i < numFrames; ++i ) {
			// 1. Sample-exact horizontal section transition (0 sample drift).
			bool transitionedThisSample = false;
			if ( horizontal_.hasPendingTransition != 0u &&
				 samplePos_ == horizontal_.transitionScheduledSample ) {
				executeHorizontalTransitionNow();
				transitionedThisSample = true;
			}

			// 2. Sample-exact standalone quantized stinger.
			if ( hasPendingStinger_ && samplePos_ == stingerScheduledSample_ ) {
				stinger_.trigger( pendingStingerId_, float( decks_[activeDeckIdx_].spec.rootMidiNote ),
								  cfg_.stingerGain * pendingStingerGainScale_, sr );
				horizontal_.stingerTriggerSample = samplePos_;
				++horizontal_.stingersTriggered;
				hasPendingStinger_ = false;
			}

			// 3. Subdivision rhythmic trigger (skipped on transition sample since Beat 0 already fired).
			if ( samplePos_ >= nextSubdivTriggerSample_ ) {
				if ( !transitionedThisSample ) {
					SynthDeck& active = decks_[activeDeckIdx_];
					const uint32_t stepInBar = active.sectionStepCounter % stepsPerBar;
					const uint32_t barInSec = active.sectionStepCounter / stepsPerBar;
					active.triggerStep( stepInBar, barInSec, sr, cfg_.synthFilterCutoffHz,
										cfg_.synthFilterResonanceQ,
										uint32_t( samplePos_ & 0xFFFFFFFFu ) ^ 0x1357u );
					++active.sectionStepCounter;
				} else {
					decks_[activeDeckIdx_].sectionStepCounter = 1u;
				}
				++nextSubdivRelIndex_;
				nextSubdivTriggerSample_ = relSubdivBoundarySample( nextSubdivRelIndex_ );
			}

			// 4. Smooth equal-power vertical remix stem gains.
			stepVerticalGains();

			// 5. Render active deck + equal-power tail overlap deck + stinger.
			float l = 0.0f;
			float r = 0.0f;
			decks_[activeDeckIdx_].renderSample( sr, vertical_.stemCurrentGains, l, r );

			if ( tailRemainingSamples_ > 0u ) {
				float tl = 0.0f;
				float tr = 0.0f;
				decks_[activeDeckIdx_ ^ 1u].renderSample( sr, vertical_.stemCurrentGains, tl, tr );
				const float progress =
					1.0f - ( float( tailRemainingSamples_ ) / float( std::max( 1u, tailTotalSamples_ ) ) );
				const float tailGain =
					std::cos( kGenAudioHalfPi * gen_audio_detail::clampF( progress, 0.0f, 1.0f ) );
				l += tl * tailGain;
				r += tr * tailGain;
				--tailRemainingSamples_;
			}

			if ( stinger_.isActive() ) {
				const float st = stinger_.processSample( sr );
				l += st;
				r += st;
			}

			// Soft headroom limiter guaranteeing clean bounded finite output.
			const float finalL = std::tanh( l * masterGain );
			const float finalR = std::tanh( r * masterGain );
			if ( outLeft )
				outLeft[i] = std::isfinite( finalL ) ? finalL : 0.0f;
			if ( outRight )
				outRight[i] = std::isfinite( finalR ) ? finalR : 0.0f;

			++samplePos_;
		}

		horizontal_.tailRemainingSamples = tailRemainingSamples_;
		horizontal_.tailOverlapActive = ( tailRemainingSamples_ > 0u ) ? 1u : 0u;
		horizontal_.stingerActive = stinger_.isActive() ? 1u : 0u;
		refreshClockFields();
	}

public:
	void prepare( const GenerativeMusicLipSyncAndMediumAudioConfig& cfg ) {
		cfg_ = cfg;
		cmdRing_.prepare( cfg_.musicCommandQueueCapacity );
		for ( size_t i = 0u; i < sectionSpecs_.size(); ++i )
			sectionSpecs_[i] = music_theory::defaultSectionSpec( static_cast<GenerativeMusicSectionId>( i ) );

		for ( auto& deck : decks_ )
			deck.prepare( cfg_.sampleRateHz, cfg_.karplusMinFreqHz );

		prepared_ = true;
		reset( GenerativeMusicSectionId::Ambient, 0.0f );
	}

	void reset( GenerativeMusicSectionId initialSection = GenerativeMusicSectionId::Ambient,
				float initialIntensity01 = 0.0f ) noexcept {
		cmdRing_.clear();
		samplePos_ = 0u;
		tempoAnchorSample_ = 0u;
		anchorBarOffset_ = 0u;
		anchorBeatOffset_ = 0u;
		anchorSubdivOffset_ = 0u;

		clock_ = MusicalClockState{};
		clock_.sampleRateHz = std::max( 8000u, cfg_.sampleRateHz );
		clock_.bpm = gen_audio_detail::clampF( cfg_.defaultBpm, 20.0f, 360.0f );
		clock_.beatsPerBar = std::clamp( cfg_.defaultBeatsPerBar, 1u, 32u );
		clock_.beatUnit = std::max( 1u, cfg_.defaultBeatUnit );
		clock_.subdivisionsPerBeat = std::clamp( cfg_.subdivisionsPerBeat, 1u, 16u );
		samplesPerBeatExact_ = ( 60.0 * double( clock_.sampleRateHz ) ) / double( clock_.bpm );
		samplesPerBarExact_ = samplesPerBeatExact_ * double( clock_.beatsPerBar );
		samplesPerSubdivExact_ = samplesPerBeatExact_ / double( clock_.subdivisionsPerBeat );

		verticalSlewCoeff_ =
			gen_audio_detail::onePoleCoeff( cfg_.verticalCrossfadeMs, float( clock_.sampleRateHz ) );
		computeEqualPowerIntensityTargets( initialIntensity01 );
		for ( uint32_t k = 0u; k < kVerticalRemixStemCount; ++k ) {
			rawStemGains_[k] = vertical_.stemTargetGains[k];
			vertical_.stemCurrentGains[k] = vertical_.stemTargetGains[k];
		}
		vertical_.sumSquaredGain = 1.0f;

		activeDeckIdx_ = 0u;
		tailTotalSamples_ = 0u;
		tailRemainingSamples_ = 0u;
		pendingTransitionWithStinger_ = false;
		hasPendingStinger_ = false;
		stingerScheduledSample_ = 0u;
		stinger_.reset();

		for ( auto& d : decks_ )
			d.reset();
		decks_[activeDeckIdx_].sectionId = initialSection;
		const size_t specIdx = std::min( size_t( initialSection ), sectionSpecs_.size() - 1u );
		decks_[activeDeckIdx_].spec = sectionSpecs_[specIdx];

		horizontal_ = HorizontalTransitionTelemetry{};
		horizontal_.activeSection = initialSection;
		horizontal_.pendingSection = initialSection;

		nextSubdivRelIndex_ = 0u;
		nextSubdivTriggerSample_ = 0u;
		refreshClockFields();
	}

	void setSectionSpec( GenerativeMusicSectionId id, const SectionMusicalSpec& spec ) noexcept {
		const size_t idx = size_t( id );
		if ( idx < sectionSpecs_.size() ) {
			sectionSpecs_[idx] = spec;
			if ( decks_[activeDeckIdx_].sectionId == id )
				decks_[activeDeckIdx_].spec = spec;
		}
	}

	// Lock-free, zero-allocation game-thread command producers.
	[[nodiscard]] bool enqueueIntensity( float intensity01 ) noexcept {
		Command c{};
		c.kind = CommandKind::SetIntensity;
		c.fParam0 = intensity01;
		return cmdRing_.tryPush( c );
	}

	[[nodiscard]] bool
	enqueueCustomStemMix( const std::array<float, kVerticalRemixStemCount>& weights ) noexcept {
		Command c{};
		c.kind = CommandKind::SetCustomStemMix;
		for ( uint32_t k = 0u; k < kVerticalRemixStemCount; ++k )
			c.stemWeights[k] = weights[k];
		return cmdRing_.tryPush( c );
	}

	[[nodiscard]] bool enqueueSectionTransition( GenerativeMusicSectionId target,
												 MusicalQuantizeGrid quantize = MusicalQuantizeGrid::NextBar,
												 bool withStinger = true ) noexcept {
		Command c{};
		c.kind = CommandKind::ScheduleTransition;
		c.section = target;
		c.quantize = quantize;
		c.flag = withStinger ? 1u : 0u;
		return cmdRing_.tryPush( c );
	}

	[[nodiscard]] bool enqueueStinger( uint32_t stingerId,
									   MusicalQuantizeGrid quantize = MusicalQuantizeGrid::NextBeat,
									   float gainScale = 1.0f ) noexcept {
		Command c{};
		c.kind = CommandKind::TriggerStinger;
		c.u32Param = stingerId;
		c.quantize = quantize;
		c.fParam0 = gainScale;
		return cmdRing_.tryPush( c );
	}

	[[nodiscard]] bool enqueueTempoChange( float bpm, uint32_t beatsPerBar = 0u ) noexcept {
		Command c{};
		c.kind = CommandKind::SetTempo;
		c.fParam0 = bpm;
		c.u32Param = beatsPerBar;
		return cmdRing_.tryPush( c );
	}

	// Direct audio-thread setters (zero-alloc).
	void setIntensityImmediate( float intensity01 ) noexcept {
		computeEqualPowerIntensityTargets( intensity01 );
	}

	void scheduleSectionTransitionImmediate( GenerativeMusicSectionId target,
											 MusicalQuantizeGrid quantize = MusicalQuantizeGrid::NextBar,
											 bool withStinger = true ) noexcept {
		horizontal_.pendingSection = target;
		horizontal_.hasPendingTransition = 1u;
		horizontal_.transitionScheduledSample = computeQuantizedTargetSample( quantize );
		pendingTransitionWithStinger_ = withStinger;
	}

	void triggerStingerImmediate( uint32_t stingerId,
								  MusicalQuantizeGrid quantize = MusicalQuantizeGrid::NextBeat,
								  float gainScale = 1.0f ) noexcept {
		hasPendingStinger_ = true;
		pendingStingerId_ = stingerId;
		pendingStingerGainScale_ = gainScale;
		stingerScheduledSample_ = computeQuantizedTargetSample( quantize );
	}

	// Hard real-time audio render callback: 100% lock-free, 0 heap allocations, 0 NaN/Inf.
	void processBlock( float* outLeft, float* outRight, uint32_t numFrames ) noexcept {
		if ( !prepared_ || numFrames == 0u )
			return;
		const uint32_t maxBlock = std::max( 16u, cfg_.maxBlockSize );
		uint32_t offset = 0u;
		while ( offset < numFrames ) {
			const uint32_t chunk = std::min( maxBlock, numFrames - offset );
			float* chunkL = outLeft ? ( outLeft + offset ) : nullptr;
			float* chunkR = outRight ? ( outRight + offset ) : nullptr;
			processSubBlock( chunkL, chunkR, chunk );
			offset += chunk;
		}
	}

	void processBlockMono( float* outMono, uint32_t numFrames ) noexcept {
		if ( !prepared_ || numFrames == 0u )
			return;
		processBlock( outMono, nullptr, numFrames );
	}

	[[nodiscard]] bool isPrepared() const noexcept { return prepared_; }
	[[nodiscard]] const MusicalClockState& clockState() const noexcept { return clock_; }
	[[nodiscard]] const VerticalRemixState& verticalRemixState() const noexcept { return vertical_; }
	[[nodiscard]] const HorizontalTransitionTelemetry& horizontalTelemetry() const noexcept {
		return horizontal_;
	}
	[[nodiscard]] size_t memoryBytes() const noexcept {
		return sizeof( *this ) + cmdRing_.memoryBytes() + decks_[0].memoryBytes() + decks_[1].memoryBytes();
	}
};

// ============================================================================
// 2. Real-Time Phoneme / 15-Viseme & FACS Lip-Sync Analyzer + Timed Cue Timeline
// ============================================================================

class VisemeCueTimeline {
	std::vector<TimedVisemeCue> cues_{};
	uint32_t count_ = 0u;

	[[nodiscard]] static char toLowerAscii( char c ) noexcept {
		return ( c >= 'A' && c <= 'Z' ) ? char( c - 'A' + 'a' ) : c;
	}

	[[nodiscard]] static bool isAsciiAlpha( char c ) noexcept {
		const char lo = toLowerAscii( c );
		return lo >= 'a' && lo <= 'z';
	}

public:
	void prepare( uint32_t maxCues ) {
		cues_.assign( std::max( 16u, maxCues ), TimedVisemeCue{} );
		count_ = 0u;
	}

	void clear() noexcept { count_ = 0u; }

	[[nodiscard]] bool addCue( const TimedVisemeCue& cue ) noexcept {
		if ( count_ >= cues_.size() )
			return false;
		cues_[count_++] = cue;
		return true;
	}

	// Zero-allocation text-to-viseme grapheme/digraph scheduler into pre-allocated cue storage.
	uint32_t buildFromText( std::string_view text, float startTimeSec = 0.0f, float phonemesPerSec = 12.0f,
							float coarticulationOverlapSec = 0.035f ) noexcept {
		count_ = 0u;
		if ( cues_.empty() )
			return 0u;
		const float rate = gen_audio_detail::clampF( phonemesPerSec, 2.0f, 40.0f );
		const float stepSec = 1.0f / rate;
		const float overlap = gen_audio_detail::clampF( coarticulationOverlapSec, 0.0f, stepSec * 0.75f );
		float t = std::max( 0.0f, startTimeSec );

		size_t i = 0u;
		while ( i < text.size() && count_ < cues_.size() ) {
			const char c0 = toLowerAscii( text[i] );
			const char c1 = ( i + 1u < text.size() ) ? toLowerAscii( text[i + 1u] ) : '\0';

			if ( c0 == ' ' || c0 == '\t' || c0 == '\n' ) {
				t += stepSec * 0.55f;
				++i;
				continue;
			}
			if ( c0 == ',' || c0 == ';' ) {
				TimedVisemeCue pause{};
				pause.startTimeSec = t;
				pause.durationSec = stepSec * 1.4f;
				pause.viseme = VisemeId::sil;
				pause.weight = 1.0f;
				pause.blendInSec = overlap * 0.5f;
				pause.blendOutSec = overlap * 0.5f;
				cues_[count_++] = pause;
				t += pause.durationSec;
				++i;
				continue;
			}
			if ( c0 == '.' || c0 == '!' || c0 == '?' ) {
				TimedVisemeCue pause{};
				pause.startTimeSec = t;
				pause.durationSec = stepSec * 2.4f;
				pause.viseme = VisemeId::sil;
				pause.weight = 1.0f;
				pause.blendInSec = overlap * 0.5f;
				pause.blendOutSec = overlap * 0.5f;
				cues_[count_++] = pause;
				t += pause.durationSec;
				++i;
				continue;
			}
			if ( !isAsciiAlpha( c0 ) ) {
				++i;
				continue;
			}

			VisemeId v = VisemeId::sil;
			size_t advance = 1u;
			float durMult = 1.0f;

			// Digraphs first.
			if ( c0 == 't' && c1 == 'h' ) {
				v = VisemeId::TH;
				advance = 2u;
			} else if ( ( c0 == 'c' && c1 == 'h' ) || ( c0 == 's' && c1 == 'h' ) ||
						( c0 == 'z' && c1 == 'h' ) ) {
				v = VisemeId::CH;
				advance = 2u;
			} else if ( c0 == 'p' && c1 == 'h' ) {
				v = VisemeId::FF;
				advance = 2u;
			} else if ( c0 == 'n' && c1 == 'g' ) {
				v = VisemeId::nn;
				advance = 2u;
			} else if ( ( c0 == 'o' && c1 == 'o' ) || ( c0 == 'o' && c1 == 'u' ) ||
						( c0 == 'e' && c1 == 'w' ) ) {
				v = VisemeId::ou;
				advance = 2u;
				durMult = 1.25f;
			} else if ( ( c0 == 'o' && c1 == 'a' ) || ( c0 == 'o' && c1 == 'w' ) ) {
				v = VisemeId::oh;
				advance = 2u;
				durMult = 1.20f;
			} else if ( ( c0 == 'e' && c1 == 'e' ) || ( c0 == 'e' && c1 == 'a' ) ) {
				v = VisemeId::ih;
				advance = 2u;
				durMult = 1.20f;
			} else {
				switch ( c0 ) {
					case 'p':
					case 'b':
					case 'm':
						v = VisemeId::PP;
						durMult = 0.85f;
						break;
					case 'f':
					case 'v':
						v = VisemeId::FF;
						break;
					case 't':
					case 'd':
					case 'l':
						v = VisemeId::DD;
						durMult = 0.85f;
						break;
					case 'k':
					case 'g':
					case 'c':
					case 'q':
						v = VisemeId::kk;
						durMult = 0.85f;
						break;
					case 'j':
						v = VisemeId::CH;
						break;
					case 's':
					case 'z':
					case 'x':
						v = VisemeId::SS;
						break;
					case 'n':
						v = VisemeId::nn;
						break;
					case 'r':
						v = VisemeId::RR;
						break;
					case 'a':
						v = VisemeId::aa;
						durMult = 1.20f;
						break;
					case 'e':
						v = VisemeId::E;
						durMult = 1.10f;
						break;
					case 'i':
					case 'y':
						v = VisemeId::ih;
						durMult = 1.10f;
						break;
					case 'o':
						v = VisemeId::oh;
						durMult = 1.15f;
						break;
					case 'u':
					case 'w':
						v = VisemeId::ou;
						durMult = 1.15f;
						break;
					case 'h':
						v = VisemeId::aa;
						durMult = 0.70f;
						break;
					default:
						v = VisemeId::sil;
						break;
				}
			}

			TimedVisemeCue cue{};
			cue.startTimeSec = t;
			cue.durationSec = stepSec * durMult;
			cue.viseme = v;
			cue.weight = 1.0f;
			cue.blendInSec = overlap;
			cue.blendOutSec = overlap;
			cues_[count_++] = cue;
			t += cue.durationSec;
			i += advance;
		}
		return count_;
	}

	// Zero-allocation evaluation at arbitrary playback time with raised-cosine coarticulation.
	void evaluateAtTime( float timeSec, VisemeWeights& outVisemes ) const noexcept {
		for ( uint32_t k = 0u; k < kOculusVisemeCount; ++k )
			outVisemes.weights[k] = 0.0f;

		float speechSum = 0.0f;
		for ( uint32_t i = 0u; i < count_; ++i ) {
			const TimedVisemeCue& c = cues_[i];
			const float endT = c.startTimeSec + c.durationSec;
			const float winStart = c.startTimeSec - c.blendInSec;
			const float winEnd = endT + c.blendOutSec;
			if ( timeSec < winStart || timeSec > winEnd )
				continue;

			float env = 1.0f;
			if ( timeSec < c.startTimeSec && c.blendInSec > 1.0e-5f ) {
				const float u = ( timeSec - winStart ) / c.blendInSec;
				env = 0.5f - 0.5f * std::cos( kGenAudioPi * gen_audio_detail::clampF( u, 0.0f, 1.0f ) );
			} else if ( timeSec > endT && c.blendOutSec > 1.0e-5f ) {
				const float u = ( winEnd - timeSec ) / c.blendOutSec;
				env = 0.5f - 0.5f * std::cos( kGenAudioPi * gen_audio_detail::clampF( u, 0.0f, 1.0f ) );
			}
			const uint32_t idx = uint32_t( c.viseme );
			if ( idx < kOculusVisemeCount ) {
				const float w = env * gen_audio_detail::clampF( c.weight, 0.0f, 1.0f );
				outVisemes.weights[idx] = std::max( outVisemes.weights[idx], w );
				if ( c.viseme != VisemeId::sil )
					speechSum += w;
			}
		}

		float total = 0.0f;
		for ( uint32_t k = 1u; k < kOculusVisemeCount; ++k )
			total += outVisemes.weights[k];

		if ( total < 1.0e-4f ) {
			outVisemes.weights[0] = 1.0f;
			outVisemes.dominantViseme = VisemeId::sil;
			outVisemes.dominantWeight = 1.0f;
			outVisemes.speechConfidence01 = 0.0f;
			return;
		}

		const float invScale = ( total > 1.0f ) ? ( 1.0f / total ) : 1.0f;
		float bestW = 0.0f;
		uint32_t bestIdx = 0u;
		for ( uint32_t k = 1u; k < kOculusVisemeCount; ++k ) {
			outVisemes.weights[k] = gen_audio_detail::clampF( outVisemes.weights[k] * invScale, 0.0f, 1.0f );
			if ( outVisemes.weights[k] > bestW ) {
				bestW = outVisemes.weights[k];
				bestIdx = k;
			}
		}
		outVisemes.weights[0] = gen_audio_detail::clampF( 1.0f - std::min( 1.0f, total ), 0.0f, 1.0f );
		if ( outVisemes.weights[0] > bestW ) {
			bestW = outVisemes.weights[0];
			bestIdx = 0u;
		}
		outVisemes.dominantViseme = static_cast<VisemeId>( bestIdx );
		outVisemes.dominantWeight = bestW;
		outVisemes.speechConfidence01 = gen_audio_detail::clampF( speechSum, 0.0f, 1.0f );
	}

	[[nodiscard]] uint32_t cueCount() const noexcept { return count_; }
	[[nodiscard]] uint32_t capacity() const noexcept { return uint32_t( cues_.size() ); }
	[[nodiscard]] std::span<const TimedVisemeCue> cues() const noexcept {
		return std::span<const TimedVisemeCue>( cues_.data(), count_ );
	}
	[[nodiscard]] size_t memoryBytes() const noexcept { return cues_.capacity() * sizeof( TimedVisemeCue ); }
};

class RealTimeLipSyncAnalyzer {
	static constexpr uint32_t kCentroidBandCount = 10u;
	static constexpr uint32_t kLpcOrder = 10u;
	static constexpr uint32_t kLpcGridCount = 48u;
	static constexpr uint32_t kMaxDecimSamples = 512u;

	static constexpr std::array<float, kCentroidBandCount> kCentroidBandHz = {
		180.0f, 320.0f, 500.0f, 750.0f, 1100.0f, 1600.0f, 2300.0f, 3400.0f, 5200.0f, 7800.0f,
	};

	GenerativeMusicLipSyncAndMediumAudioConfig cfg_{};
	bool prepared_ = false;
	uint32_t sampleRateHz_ = 48000u;
	uint32_t lpcDecimFactor_ = 4u;
	float lpcSampleRateHz_ = 12000.0f;

	// 3-band formant crossover filters + 10-band spectral centroid & flux bank.
	CytomicSvf bandLowFilter_{};
	CytomicSvf bandMidLowCut_{};
	CytomicSvf bandMidHighCut_{};
	CytomicSvf bandHighFilter_{};
	std::array<CytomicSvf, kCentroidBandCount> centroidBank_{};
	std::array<float, kCentroidBandCount> prevBandMag_{};

	// Precomputed cos/sin table for zero-trig, zero-alloc LPC spectral envelope evaluation.
	std::array<float, kLpcGridCount> lpcGridHz_{};
	std::array<float, kLpcGridCount * kLpcOrder> lpcCosTable_{};
	std::array<float, kLpcGridCount * kLpcOrder> lpcSinTable_{};

	// Temporal onset & viseme smoothing state.
	float prevRmsDb_ = -52.0f;
	float fastEnvDb_ = -52.0f;
	VisemeWeights smoothedVisemes_{};
	FacsLipSyncWeights lastFacs_{};
	SpeechFrameFeatures lastFeatures_{};
	VisemeCueTimeline timeline_{};

	void estimateLpcFormants( std::span<const float> pcm, float& outF1, float& outF2,
							  float& outF3 ) const noexcept {
		outF1 = 500.0f;
		outF2 = 1500.0f;
		outF3 = 2600.0f;

		const uint32_t decim = std::max( 1u, lpcDecimFactor_ );
		const size_t maxInput = size_t( kMaxDecimSamples ) * size_t( decim );
		const size_t start = ( pcm.size() > maxInput ) ? ( pcm.size() - maxInput ) : 0u;
		const size_t avail = pcm.size() - start;
		const uint32_t decLen = std::min( kMaxDecimSamples, uint32_t( avail / decim ) );
		if ( decLen < 24u )
			return;

		// Boxcar anti-alias decimation + pre-emphasis + Hann window on stack (0 allocs).
		float w[kMaxDecimSamples]{};
		float prev = 0.0f;
		const float invDec = 1.0f / float( decim );
		const float invNm1 = 1.0f / float( decLen - 1u );
		for ( uint32_t i = 0u; i < decLen; ++i ) {
			float acc = 0.0f;
			const size_t base = start + size_t( i ) * size_t( decim );
			for ( uint32_t d = 0u; d < decim; ++d ) {
				const float s = pcm[base + d];
				acc += std::isfinite( s ) ? s : 0.0f;
			}
			const float x = acc * invDec;
			const float pre = x - 0.92f * prev;
			prev = x;
			const float hann = 0.5f * ( 1.0f - std::cos( kGenAudioTwoPi * float( i ) * invNm1 ) );
			w[i] = pre * hann;
		}

		// Autocorrelation R[0..P].
		double R[kLpcOrder + 1u]{};
		for ( uint32_t k = 0u; k <= kLpcOrder; ++k ) {
			double sum = 0.0;
			for ( uint32_t i = k; i < decLen; ++i )
				sum += double( w[i] ) * double( w[i - k] );
			R[k] = sum;
		}
		if ( !( R[0] > 1.0e-12 ) )
			return;
		R[0] *= 1.0001;

		// Levinson-Durbin recursion for AR(10) polynomial.
		double a[kLpcOrder + 1u]{};
		double aNext[kLpcOrder + 1u]{};
		a[0] = 1.0;
		double err = R[0];
		for ( uint32_t m = 1u; m <= kLpcOrder; ++m ) {
			double acc = R[m];
			for ( uint32_t j = 1u; j < m; ++j )
				acc += a[j] * R[m - j];
			double kRefl = -acc / std::max( err, 1.0e-15 );
			kRefl = std::clamp( kRefl, -0.995, 0.995 );
			aNext[0] = 1.0;
			aNext[m] = kRefl;
			for ( uint32_t j = 1u; j < m; ++j )
				aNext[j] = a[j] + kRefl * a[m - j];
			for ( uint32_t j = 0u; j <= m; ++j )
				a[j] = aNext[j];
			err *= ( 1.0 - kRefl * kRefl );
		}

		// Evaluate LPC spectral envelope via precomputed cos/sin table.
		float spec[kLpcGridCount]{};
		for ( uint32_t g = 0u; g < kLpcGridCount; ++g ) {
			float re = 1.0f;
			float im = 0.0f;
			const uint32_t row = g * kLpcOrder;
			for ( uint32_t k = 0u; k < kLpcOrder; ++k ) {
				const float ak = float( a[k + 1u] );
				re += ak * lpcCosTable_[row + k];
				im -= ak * lpcSinTable_[row + k];
			}
			spec[g] = 1.0f / std::max( 1.0e-12f, re * re + im * im );
		}

		// Pick dominant local maxima in physiological F1, F2, F3 frequency bands.
		float best1 = -1.0f;
		for ( uint32_t g = 1u; g + 1u < kLpcGridCount; ++g ) {
			const float f = lpcGridHz_[g];
			if ( f < 220.0f || f > 1020.0f )
				continue;
			if ( spec[g] > spec[g - 1u] && spec[g] >= spec[g + 1u] && spec[g] > best1 ) {
				best1 = spec[g];
				outF1 = f;
			}
		}

		float best2 = -1.0f;
		const float f2Min = std::max( outF1 + 220.0f, 750.0f );
		for ( uint32_t g = 1u; g + 1u < kLpcGridCount; ++g ) {
			const float f = lpcGridHz_[g];
			if ( f < f2Min || f > 2850.0f )
				continue;
			if ( spec[g] > spec[g - 1u] && spec[g] >= spec[g + 1u] && spec[g] > best2 ) {
				best2 = spec[g];
				outF2 = f;
			}
		}

		float best3 = -1.0f;
		const float f3Min = std::max( outF2 + 300.0f, 1800.0f );
		for ( uint32_t g = 1u; g + 1u < kLpcGridCount; ++g ) {
			const float f = lpcGridHz_[g];
			if ( f < f3Min || f > 4100.0f )
				continue;
			if ( spec[g] > spec[g - 1u] && spec[g] >= spec[g + 1u] && spec[g] > best3 ) {
				best3 = spec[g];
				outF3 = f;
			}
		}
	}

public:
	// Maps the 15 Oculus/MPEG-4 visemes onto anatomical [0, 1] FACS blend weights.
	[[nodiscard]] static FacsLipSyncWeights mapVisemesToFacs( const VisemeWeights& v ) noexcept {
		const float wPP = v.weights[uint32_t( VisemeId::PP )];
		const float wFF = v.weights[uint32_t( VisemeId::FF )];
		const float wTH = v.weights[uint32_t( VisemeId::TH )];
		const float wDD = v.weights[uint32_t( VisemeId::DD )];
		const float wKK = v.weights[uint32_t( VisemeId::kk )];
		const float wCH = v.weights[uint32_t( VisemeId::CH )];
		const float wSS = v.weights[uint32_t( VisemeId::SS )];
		const float wNN = v.weights[uint32_t( VisemeId::nn )];
		const float wRR = v.weights[uint32_t( VisemeId::RR )];
		const float wAA = v.weights[uint32_t( VisemeId::aa )];
		const float wE = v.weights[uint32_t( VisemeId::E )];
		const float wIH = v.weights[uint32_t( VisemeId::ih )];
		const float wOH = v.weights[uint32_t( VisemeId::oh )];
		const float wOU = v.weights[uint32_t( VisemeId::ou )];

		FacsLipSyncWeights f{};
		f.jawDrop = gen_audio_detail::clampF(
			0.10f * wFF + 0.18f * wTH + 0.25f * wDD + 0.35f * wKK + 0.22f * wCH + 0.10f * wSS + 0.18f * wNN +
				0.22f * wRR + 0.88f * wAA + 0.45f * wE + 0.22f * wIH + 0.55f * wOH + 0.20f * wOU,
			0.0f, 1.0f );
		f.mouthStretch = gen_audio_detail::clampF( 0.48f * wAA + 0.22f * wOH + 0.15f * wE, 0.0f, 1.0f );
		f.lipsPart = gen_audio_detail::clampF(
			0.20f * wFF + 0.35f * wTH + 0.40f * wDD + 0.45f * wKK + 0.45f * wCH + 0.38f * wSS + 0.30f * wNN +
				0.35f * wRR + 0.85f * wAA + 0.65f * wE + 0.52f * wIH + 0.65f * wOH + 0.35f * wOU,
			0.0f, 1.0f );
		f.lipFunnel =
			gen_audio_detail::clampF( 0.65f * wCH + 0.45f * wRR + 0.85f * wOH + 0.72f * wOU, 0.0f, 1.0f );
		f.lipPucker =
			gen_audio_detail::clampF( 0.35f * wRR + 0.45f * wOH + 0.90f * wOU + 0.30f * wCH, 0.0f, 1.0f );
		f.lipStretch =
			gen_audio_detail::clampF( 0.15f * wDD + 0.58f * wSS + 0.55f * wE + 0.85f * wIH, 0.0f, 1.0f );
		f.lipCornerPull = gen_audio_detail::clampF( 0.25f * wSS + 0.40f * wE + 0.65f * wIH, 0.0f, 1.0f );
		f.lipPress = gen_audio_detail::clampF( 0.90f * wPP + 0.15f * wFF, 0.0f, 1.0f );
		f.lipTighten = gen_audio_detail::clampF( 0.45f * wPP + 0.35f * wFF + 0.20f * wSS, 0.0f, 1.0f );
		f.lipSuck = gen_audio_detail::clampF( 0.72f * wFF, 0.0f, 1.0f );
		f.upperLipRaise = gen_audio_detail::clampF( 0.40f * wFF + 0.20f * wSS + 0.15f * wAA, 0.0f, 1.0f );
		f.lowerLipDepress = gen_audio_detail::clampF( 0.35f * wAA + 0.25f * wE + 0.20f * wOH, 0.0f, 1.0f );
		f.chinRaise = gen_audio_detail::clampF( 0.28f * wPP + 0.20f * wOU, 0.0f, 1.0f );
		f.tongueTipUp =
			gen_audio_detail::clampF( 0.85f * wTH + 0.75f * wDD + 0.65f * wNN + 0.30f * wSS, 0.0f, 1.0f );
		f.tongueBodyHigh = gen_audio_detail::clampF( 0.80f * wKK + 0.55f * wIH + 0.30f * wE, 0.0f, 1.0f );
		f.tongueRetract = gen_audio_detail::clampF( 0.50f * wKK + 0.60f * wRR + 0.25f * wOH, 0.0f, 1.0f );
		f.lipProtrusion =
			gen_audio_detail::clampF( 0.55f * wCH + 0.55f * wOH + 0.85f * wOU + 0.30f * wRR, 0.0f, 1.0f );
		f.bilabialSeal = gen_audio_detail::clampF( 0.95f * wPP, 0.0f, 1.0f );
		return f;
	}

	void prepare( const GenerativeMusicLipSyncAndMediumAudioConfig& cfg ) {
		cfg_ = cfg;
		sampleRateHz_ = std::max( 8000u, cfg_.sampleRateHz );
		lpcDecimFactor_ =
			std::max( 1u, static_cast<uint32_t>( std::lround( double( sampleRateHz_ ) / 12000.0 ) ) );
		lpcSampleRateHz_ = float( sampleRateHz_ ) / float( lpcDecimFactor_ );

		const float sr = float( sampleRateHz_ );
		bandLowFilter_.setParams( 800.0f, 0.70710678f, sr );
		bandMidLowCut_.setParams( 800.0f, 0.70710678f, sr );
		bandMidHighCut_.setParams( 2800.0f, 0.70710678f, sr );
		bandHighFilter_.setParams( 2800.0f, 0.70710678f, sr );

		for ( uint32_t b = 0u; b < kCentroidBandCount; ++b )
			centroidBank_[b].setParams( std::min( kCentroidBandHz[b], 0.45f * sr ), 1.6f, sr );

		for ( uint32_t g = 0u; g < kLpcGridCount; ++g ) {
			const float f = 200.0f + ( 4000.0f * float( g ) ) / float( kLpcGridCount - 1u );
			lpcGridHz_[g] = f;
			const double w0 = kGenAudioTwoPiD * double( f ) / double( lpcSampleRateHz_ );
			for ( uint32_t k = 0u; k < kLpcOrder; ++k ) {
				const double ang = w0 * double( k + 1u );
				lpcCosTable_[g * kLpcOrder + k] = float( std::cos( ang ) );
				lpcSinTable_[g * kLpcOrder + k] = float( std::sin( ang ) );
			}
		}

		timeline_.prepare( cfg_.lipsyncMaxTimelineCues );
		prepared_ = true;
		reset();
	}

	void reset() noexcept {
		bandLowFilter_.reset();
		bandMidLowCut_.reset();
		bandMidHighCut_.reset();
		bandHighFilter_.reset();
		for ( auto& f : centroidBank_ )
			f.reset();
		prevBandMag_.fill( 0.0f );
		const float floorDb = gen_audio_detail::linearToDb( cfg_.lipsyncNoiseFloorRms ) - 12.0f;
		prevRmsDb_ = floorDb;
		fastEnvDb_ = floorDb;
		smoothedVisemes_ = VisemeWeights{};
		lastFacs_ = FacsLipSyncWeights{};
		lastFeatures_ = SpeechFrameFeatures{};
	}

	// Real-time live PCM speech frame analyzer: 100% lock-free, 0 heap allocations, 0 NaN/Inf.
	void analyzeFrame( std::span<const float> pcmMono, VisemeWeights& outVisemes,
					   FacsLipSyncWeights& outFacs ) noexcept {
		if ( !prepared_ || pcmMono.empty() ) {
			outVisemes = smoothedVisemes_;
			outFacs = lastFacs_;
			return;
		}
		const size_t maxBlock = size_t( std::max( 16u, cfg_.maxBlockSize ) );
		size_t offset = 0u;
		while ( offset < pcmMono.size() ) {
			const size_t chunk = std::min( maxBlock, pcmMono.size() - offset );
			analyzeSubFrame( pcmMono.subspan( offset, chunk ), outVisemes, outFacs );
			offset += chunk;
		}
	}

private:
	void analyzeSubFrame( std::span<const float> pcmMono, VisemeWeights& outVisemes,
						  FacsLipSyncWeights& outFacs ) noexcept {
		const float sr = float( sampleRateHz_ );
		const size_t n = pcmMono.size();
		const float invN = 1.0f / float( n );

		double sumSq = 0.0;
		float peak = 0.0f;
		uint32_t zeroCrossings = 0u;
		float prevSample = std::isfinite( pcmMono[0] ) ? pcmMono[0] : 0.0f;

		double lowE = 0.0;
		double midE = 0.0;
		double highE = 0.0;
		double bandE[kCentroidBandCount]{};

		for ( size_t i = 0u; i < n; ++i ) {
			const float x = std::isfinite( pcmMono[i] ) ? pcmMono[i] : 0.0f;
			sumSq += double( x ) * double( x );
			const float ax = std::fabs( x );
			if ( ax > peak )
				peak = ax;
			if ( i > 0u && ( ( prevSample >= 0.0f ) != ( x >= 0.0f ) ) )
				++zeroCrossings;
			prevSample = x;

			const float lowS = bandLowFilter_.processSample( x, SvfFilterMode::LowPass );
			const float midS = bandMidHighCut_.processSample(
				bandMidLowCut_.processSample( x, SvfFilterMode::HighPass ), SvfFilterMode::LowPass );
			const float highS = bandHighFilter_.processSample( x, SvfFilterMode::HighPass );
			lowE += double( lowS ) * double( lowS );
			midE += double( midS ) * double( midS );
			highE += double( highS ) * double( highS );

			for ( uint32_t b = 0u; b < kCentroidBandCount; ++b ) {
				const float bs = centroidBank_[b].processSample( x, SvfFilterMode::BandPass );
				bandE[b] += double( bs ) * double( bs );
			}
		}

		SpeechFrameFeatures feat{};
		feat.rmsEnergy = float( std::sqrt( sumSq * double( invN ) ) );
		feat.peakAmplitude = peak;
		feat.zeroCrossingRateHz =
			( n > 1u ) ? ( float( zeroCrossings ) / float( n - 1u ) ) * ( 0.5f * sr ) : 0.0f;

		feat.lowBandEnergy = float( lowE * double( invN ) );
		feat.midBandEnergy = float( midE * double( invN ) );
		feat.highBandEnergy = float( highE * double( invN ) );
		const float totalBandE = feat.lowBandEnergy + feat.midBandEnergy + feat.highBandEnergy;
		if ( totalBandE > 1.0e-12f ) {
			const float invTot = 1.0f / totalBandE;
			feat.lowBandRatio = feat.lowBandEnergy * invTot;
			feat.midBandRatio = feat.midBandEnergy * invTot;
			feat.highBandRatio = feat.highBandEnergy * invTot;
		}

		double centroidNum = 0.0;
		double centroidDen = 0.0;
		float flux = 0.0f;
		for ( uint32_t b = 0u; b < kCentroidBandCount; ++b ) {
			const float e = float( bandE[b] * double( invN ) );
			const float mag = std::sqrt( std::max( 0.0f, e ) );
			if ( mag > prevBandMag_[b] )
				flux += ( mag - prevBandMag_[b] );
			prevBandMag_[b] = mag;
			centroidNum += double( kCentroidBandHz[b] ) * double( e );
			centroidDen += double( e );
		}
		feat.spectralCentroidHz = ( centroidDen > 1.0e-12 ) ? float( centroidNum / centroidDen ) : 0.0f;
		feat.spectralFlux = flux;

		// Energy onset detection (sharp frame-to-frame / fast-envelope rise for plosives).
		const float floorDb = gen_audio_detail::linearToDb( cfg_.lipsyncNoiseFloorRms ) - 12.0f;
		const float rmsDb = std::max( floorDb, gen_audio_detail::linearToDb( feat.rmsEnergy ) );
		const float frameDtMs = ( float( n ) / sr ) * 1000.0f;
		const float stepRiseDb = rmsDb - prevRmsDb_;
		const float envRiseDb = rmsDb - fastEnvDb_;
		const float effectiveOnsetDb = std::max( stepRiseDb, 0.55f * envRiseDb );
		feat.onsetStrength01 =
			gen_audio_detail::clampF( ( effectiveOnsetDb - cfg_.lipsyncOnsetThresholdDb ) / 18.0f, 0.0f, 1.0f );
		prevRmsDb_ = rmsDb;
		const float envAlpha = 1.0f - std::exp( -frameDtMs / 18.0f );
		fastEnvDb_ += envAlpha * ( rmsDb - fastEnvDb_ );

		const float speechConf = gen_audio_detail::smoothStep01(
			cfg_.lipsyncNoiseFloorRms, cfg_.lipsyncNoiseFloorRms * 2.4f, feat.rmsEnergy );

		if ( speechConf > 0.02f ) {
			estimateLpcFormants( pcmMono, feat.f1EstHz, feat.f2EstHz, feat.f3EstHz );
		}

		const float unvoicedZcr = gen_audio_detail::smoothStep01( 1600.0f, 4200.0f, feat.zeroCrossingRateHz );
		const float unvoicedHigh = gen_audio_detail::smoothStep01( 0.25f, 0.60f, feat.highBandRatio );
		const float fricativeProb = std::max( unvoicedZcr * 0.7f + unvoicedHigh * 0.3f, unvoicedHigh );
		feat.voicedProbability01 = gen_audio_detail::clampF( 1.0f - fricativeProb, 0.0f, 1.0f );
		lastFeatures_ = feat;

		// Score the 14 active speech visemes (indices 1..14).
		float raw[kOculusVisemeCount]{};
		if ( speechConf <= 1.0e-4f ) {
			raw[uint32_t( VisemeId::sil )] = 1.0f;
		} else {
			const float crest = feat.peakAmplitude / std::max( 1.0e-6f, feat.rmsEnergy );
			const float impulseHint = gen_audio_detail::smoothStep01( 2.4f, 4.2f, crest );

			// 1. Sibilant & fricative visemes (SS, CH, FF, TH).
			const float ssZcr = gen_audio_detail::smoothStep01( 2800.0f, 5200.0f, feat.zeroCrossingRateHz );
			const float ssCent = gen_audio_detail::smoothStep01( 3600.0f, 5600.0f, feat.spectralCentroidHz );
			const float ssHigh = gen_audio_detail::smoothStep01( 0.42f, 0.75f, feat.highBandRatio );
			raw[uint32_t( VisemeId::SS )] = 1.8f * ssHigh * ( 0.55f * ssCent + 0.45f * ssZcr );

			const float chCent = gen_audio_detail::gaussianScore( feat.spectralCentroidHz, 3200.0f, 750.0f );
			raw[uint32_t( VisemeId::CH )] = 1.25f * fricativeProb * chCent * ( 1.0f - 0.55f * ssCent );

			const float ffBroad =
				gen_audio_detail::smoothStep01( 0.18f, 0.45f, feat.midBandRatio + feat.highBandRatio ) *
				( 1.0f - 0.7f * ssHigh );
			raw[uint32_t( VisemeId::FF )] = 0.85f * fricativeProb * ffBroad;
			raw[uint32_t( VisemeId::TH )] =
				0.55f * fricativeProb * ( 1.0f - ssHigh ) *
				gen_audio_detail::gaussianScore( feat.spectralCentroidHz, 2200.0f, 900.0f );

			// 2. Plosive / bilabial stop visemes (PP, DD, kk).
			// PP captures both low-mid bilabial plosive release bursts after closure AND low-frequency bilabial
			// voice-bar murmurs.
			const float lowMidBurstGate =
				( 1.0f - feat.highBandRatio ) *
				gen_audio_detail::smoothStep01( 2000.0f, 950.0f, feat.spectralCentroidHz );
			const float ppPlosive =
				2.1f * std::max( feat.onsetStrength01, 0.85f * impulseHint * feat.onsetStrength01 ) *
				lowMidBurstGate;
			const float ppMurmur = 1.95f * gen_audio_detail::smoothStep01( 0.76f, 0.90f, feat.lowBandRatio ) *
								   gen_audio_detail::smoothStep01( 460.0f, 260.0f, feat.spectralCentroidHz ) *
								   gen_audio_detail::smoothStep01( 480.0f, 240.0f, feat.zeroCrossingRateHz ) *
								   gen_audio_detail::smoothStep01( 0.22f, 0.06f, feat.midBandRatio );
			raw[uint32_t( VisemeId::PP )] = std::max( ppPlosive, ppMurmur );

			const float plosiveSuppressVowels =
				gen_audio_detail::clampF( 1.0f - 0.85f * std::max( ppPlosive, ppMurmur ), 0.05f, 1.0f );

			raw[uint32_t( VisemeId::DD )] =
				1.45f * feat.onsetStrength01 *
				gen_audio_detail::gaussianScore( feat.spectralCentroidHz, 2600.0f, 700.0f );
			raw[uint32_t( VisemeId::kk )] =
				1.35f * feat.onsetStrength01 *
				gen_audio_detail::gaussianScore( feat.spectralCentroidHz, 1650.0f, 450.0f );

			// 3. Voiced vowel & sonorant prototypes in (F1, F2, F3) formant space.
			const float vWeight = feat.voicedProbability01 * plosiveSuppressVowels;
			const float f1 = feat.f1EstHz;
			const float f2 = feat.f2EstHz;
			const float f3 = feat.f3EstHz;

			const float aaFormant = gen_audio_detail::gaussianScore( f1, 740.0f, 175.0f ) *
									gen_audio_detail::gaussianScore( f2, 1180.0f, 280.0f );
			const float aaMidBoost = gen_audio_detail::smoothStep01( 0.12f, 0.35f, feat.midBandRatio );
			raw[uint32_t( VisemeId::aa )] = 1.85f * vWeight * aaFormant * ( 0.65f + 0.35f * aaMidBoost );

			raw[uint32_t( VisemeId::E )] = 1.45f * vWeight *
										   gen_audio_detail::gaussianScore( f1, 550.0f, 130.0f ) *
										   gen_audio_detail::gaussianScore( f2, 1850.0f, 280.0f );

			raw[uint32_t( VisemeId::ih )] = 1.55f * vWeight *
											gen_audio_detail::gaussianScore( f1, 310.0f, 115.0f ) *
											gen_audio_detail::gaussianScore( f2, 2320.0f, 320.0f );

			raw[uint32_t( VisemeId::oh )] = 1.45f * vWeight *
											gen_audio_detail::gaussianScore( f1, 490.0f, 115.0f ) *
											gen_audio_detail::gaussianScore( f2, 880.0f, 190.0f );

			const float ouResonanceGate =
				gen_audio_detail::smoothStep01( 320.0f, 480.0f, feat.spectralCentroidHz );
			raw[uint32_t( VisemeId::ou )] = 1.45f * vWeight * ouResonanceGate *
											gen_audio_detail::gaussianScore( f1, 330.0f, 105.0f ) *
											gen_audio_detail::gaussianScore( f2, 760.0f, 180.0f );

			raw[uint32_t( VisemeId::nn )] = 0.85f * vWeight *
											gen_audio_detail::gaussianScore( f1, 300.0f, 95.0f ) *
											gen_audio_detail::gaussianScore( f2, 1520.0f, 260.0f ) *
											gen_audio_detail::smoothStep01( 0.50f, 0.82f, feat.lowBandRatio );

			raw[uint32_t( VisemeId::RR )] = 1.15f * vWeight *
											gen_audio_detail::gaussianScore( f1, 460.0f, 125.0f ) *
											gen_audio_detail::gaussianScore( f2, 1350.0f, 250.0f ) *
											gen_audio_detail::smoothStep01( 2200.0f, 1650.0f, f3 );

			// Power-sharpen & normalize speech visemes to [0, 1] weighted by speechConfidence01.
			float speechScoreSum = 0.0f;
			for ( uint32_t k = 1u; k < kOculusVisemeCount; ++k ) {
				raw[k] = raw[k] * raw[k];
				speechScoreSum += raw[k];
			}
			if ( speechScoreSum > 1.0e-8f ) {
				const float scale = speechConf / speechScoreSum;
				for ( uint32_t k = 1u; k < kOculusVisemeCount; ++k )
					raw[k] *= scale;
				raw[uint32_t( VisemeId::sil )] = 1.0f - speechConf;
			} else {
				raw[uint32_t( VisemeId::sil )] = 1.0f;
			}
		}

		// Asymmetric attack/release temporal smoothing per viseme channel.
		const float alphaAtk = 1.0f - std::exp( -frameDtMs / std::max( 0.5f, cfg_.lipsyncVisemeAttackMs ) );
		const float alphaRel = 1.0f - std::exp( -frameDtMs / std::max( 0.5f, cfg_.lipsyncVisemeReleaseMs ) );

		float bestW = -1.0f;
		uint32_t bestIdx = 0u;
		for ( uint32_t k = 0u; k < kOculusVisemeCount; ++k ) {
			const float target = gen_audio_detail::clampF( raw[k], 0.0f, 1.0f );
			const float cur = smoothedVisemes_.weights[k];
			// Silence drops at speech attack rate on speech onset and returns at speech release rate.
			const float alpha = ( k == 0u ) ? ( ( target < cur ) ? alphaAtk : alphaRel )
											: ( ( target > cur ) ? alphaAtk : alphaRel );
			const float next = gen_audio_detail::clampF( cur + alpha * ( target - cur ), 0.0f, 1.0f );
			smoothedVisemes_.weights[k] = next;
			if ( next > bestW ) {
				bestW = next;
				bestIdx = k;
			}
		}
		smoothedVisemes_.dominantViseme = static_cast<VisemeId>( bestIdx );
		smoothedVisemes_.dominantWeight = bestW;
		smoothedVisemes_.speechConfidence01 = speechConf;

		lastFacs_ = mapVisemesToFacs( smoothedVisemes_ );
		outVisemes = smoothedVisemes_;
		outFacs = lastFacs_;
	}

public:
	uint32_t buildTextTimeline( std::string_view text, float startTimeSec = 0.0f,
								float phonemesPerSec = 0.0f ) noexcept {
		const float rate = ( phonemesPerSec > 0.0f ) ? phonemesPerSec : cfg_.lipsyncDefaultPhonemesPerSec;
		return timeline_.buildFromText( text, startTimeSec, rate,
										cfg_.lipsyncCoarticulationOverlapMs * 0.001f );
	}

	void evaluateTimeline( float timeSec, VisemeWeights& outVisemes,
						   FacsLipSyncWeights& outFacs ) const noexcept {
		timeline_.evaluateAtTime( timeSec, outVisemes );
		outFacs = mapVisemesToFacs( outVisemes );
	}

	[[nodiscard]] VisemeCueTimeline& timeline() noexcept { return timeline_; }
	[[nodiscard]] const VisemeCueTimeline& timeline() const noexcept { return timeline_; }
	[[nodiscard]] const SpeechFrameFeatures& lastFeatures() const noexcept { return lastFeatures_; }
	[[nodiscard]] const VisemeWeights& lastVisemes() const noexcept { return smoothedVisemes_; }
	[[nodiscard]] const FacsLipSyncWeights& lastFacs() const noexcept { return lastFacs_; }
	[[nodiscard]] bool isPrepared() const noexcept { return prepared_; }
	[[nodiscard]] size_t memoryBytes() const noexcept { return sizeof( *this ) + timeline_.memoryBytes(); }
};

// ============================================================================
// 3. Physical Acoustic Medium-Transition DSP (Air <-> Water <-> Solid <-> Vacuum)
// ============================================================================

class AcousticMediumTransitionDsp {
	// Zero-allocation cubic Hermite fractional Doppler delay line with click-free wrap recentering.
	class DopplerDelayLine {
		std::vector<float> buf_{};
		uint32_t mask_ = 0u;
		uint32_t writePos_ = 0u;
		double readDelaySamples_ = 0.0;
		double altDelaySamples_ = 0.0;
		float xfadeProgress_ = 1.0f;
		uint32_t xfadeLenSamples_ = 256u;
		double maxSafeDelay_ = 2048.0;
		bool active_ = false;

		[[nodiscard]] float readCubic( double delaySamples ) const noexcept {
			const double d = std::clamp( delaySamples, 1.0, maxSafeDelay_ );
			const double readPosD = double( writePos_ ) - d;
			const int64_t i1Raw = static_cast<int64_t>( std::floor( readPosD ) );
			const float frac = float( readPosD - double( i1Raw ) );
			const uint32_t sz = uint32_t( buf_.size() );
			const uint32_t i1 = static_cast<uint32_t>( i1Raw & static_cast<int64_t>( mask_ ) );
			const uint32_t i0 = ( i1 + sz - 1u ) & mask_;
			const uint32_t i2 = ( i1 + 1u ) & mask_;
			const uint32_t i3 = ( i1 + 2u ) & mask_;

			const float y0 = buf_[i0];
			const float y1 = buf_[i1];
			const float y2 = buf_[i2];
			const float y3 = buf_[i3];

			// Catmull-Rom cubic Hermite interpolation.
			const float c0 = y1;
			const float c1 = 0.5f * ( y2 - y0 );
			const float c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3;
			const float c3 = 0.5f * ( y3 - y0 ) + 1.5f * ( y1 - y2 );
			return ( ( c3 * frac + c2 ) * frac + c1 ) * frac + c0;
		}

	public:
		void prepare( uint32_t sampleRateHz, float maxDelayMs ) {
			const double needed =
				double( std::max( 8000u, sampleRateHz ) ) * double( std::max( 5.0f, maxDelayMs ) ) * 0.001 +
				64.0;
			const uint32_t cap =
				std::max( 512u, gen_audio_detail::nextPowerOfTwoU32( uint32_t( std::ceil( needed ) ) ) );
			buf_.assign( cap, 0.0f );
			mask_ = cap - 1u;
			maxSafeDelay_ = double( cap - 16u );
			xfadeLenSamples_ = std::min( 256u, cap / 8u );
			reset();
		}

		void reset() noexcept {
			std::fill( buf_.begin(), buf_.end(), 0.0f );
			writePos_ = 0u;
			readDelaySamples_ = 0.0;
			altDelaySamples_ = 0.0;
			xfadeProgress_ = 1.0f;
			active_ = false;
		}

		[[nodiscard]] float processSample( float x, double dopplerRatio ) noexcept {
			if ( buf_.empty() )
				return x;
			buf_[writePos_] = std::isfinite( x ) ? x : 0.0f;

			const double safeRatio =
				( std::isfinite( dopplerRatio ) && dopplerRatio > 0.0 ) ? dopplerRatio : 1.0;
			const double ratioDelta = std::fabs( safeRatio - 1.0 );
			const bool needShift = ratioDelta > 1.0e-5;
			if ( !active_ && !needShift ) {
				writePos_ = ( writePos_ + 1u ) & mask_;
				return x;
			}

			// Scale wrap guard to cover dual-tap Hann crossfade travel without clamping starvation.
			const uint32_t xfadeLen = std::max( 16u, xfadeLenSamples_ );
			const double guardCap = std::max( 6.0, 0.30 * maxSafeDelay_ );
			const double wrapGuard = std::clamp( double( xfadeLen + 1u ) * ratioDelta + 6.0, 6.0, guardCap );
			const double loGuard = wrapGuard;
			const double hiGuard = maxSafeDelay_ - wrapGuard;

			if ( !active_ && needShift ) {
				active_ = true;
				const double initHighDelay =
					std::clamp( std::max( 1024.0, loGuard + 128.0 ), loGuard + 1.0, 0.65 * maxSafeDelay_ );
				readDelaySamples_ = ( safeRatio > 1.0 ) ? initHighDelay : 8.0;
				altDelaySamples_ = readDelaySamples_;
				xfadeProgress_ = 1.0f;
			}

			// Trigger smooth Hann dual-tap wrap when approaching buffer guard margins along drift direction.
			const bool approachingLo = ( safeRatio > 1.0 && readDelaySamples_ < loGuard );
			const bool approachingHi = ( safeRatio < 1.0 && readDelaySamples_ > hiGuard );
			if ( xfadeProgress_ >= 1.0f && ( approachingLo || approachingHi ) ) {
				altDelaySamples_ = readDelaySamples_;
				readDelaySamples_ = ( safeRatio > 1.0 ) ? ( 0.65 * maxSafeDelay_ ) : ( 0.35 * maxSafeDelay_ );
				xfadeProgress_ = 0.0f;
			}

			float out = readCubic( readDelaySamples_ );
			if ( xfadeProgress_ < 1.0f ) {
				const float alt = readCubic( altDelaySamples_ );
				const float wNew = 0.5f - 0.5f * std::cos( kGenAudioPi * xfadeProgress_ );
				out = alt * ( 1.0f - wNew ) + out * wNew;
				xfadeProgress_ = std::min( 1.0f, xfadeProgress_ + 1.0f / float( xfadeLen ) );
				altDelaySamples_ = std::clamp( altDelaySamples_ + ( 1.0 - safeRatio ), 1.0, maxSafeDelay_ );
			}

			readDelaySamples_ = std::clamp( readDelaySamples_ + ( 1.0 - safeRatio ), 1.0, maxSafeDelay_ );
			writePos_ = ( writePos_ + 1u ) & mask_;
			return out;
		}

		[[nodiscard]] size_t memoryBytes() const noexcept { return buf_.capacity() * sizeof( float ); }
	};

	struct ChannelDspState {
		DopplerDelayLine doppler{};
		BiquadFilter absorptionShelf1{};
		BiquadFilter absorptionShelf2{};
		CytomicSvf submersionLpf1{};
		CytomicSvf submersionLpf2{};
		CytomicSvf bubbleResonator{};
		BiquadFilter boneConductionBp{};
		CytomicSvf boneConductionLpf{};
		double wallOnePoleState = 0.0;
		float bubblePhaseA = 0.0f;
		float bubblePhaseB = 0.0f;

		void prepare( uint32_t sr, float maxDopplerDelayMs ) {
			doppler.prepare( sr, maxDopplerDelayMs );
			reset();
		}

		void reset() noexcept {
			doppler.reset();
			absorptionShelf1.setIdentity();
			absorptionShelf1.reset();
			absorptionShelf2.setIdentity();
			absorptionShelf2.reset();
			submersionLpf1.reset();
			submersionLpf2.reset();
			bubbleResonator.reset();
			boneConductionBp.setIdentity();
			boneConductionBp.reset();
			boneConductionLpf.reset();
			wallOnePoleState = 0.0;
			bubblePhaseA = 0.0f;
			bubblePhaseB = 0.0f;
		}

		[[nodiscard]] size_t memoryBytes() const noexcept { return doppler.memoryBytes(); }
	};

	GenerativeMusicLipSyncAndMediumAudioConfig cfg_{};
	bool prepared_ = false;
	bool hasProcessedBlock_ = false;
	ChannelDspState channels_[2]{};
	float smoothedGain_ = 1.0f;
	float smoothedSubmersionCutoffHz_ = 18000.0f;
	double smoothedDopplerRatio_ = 1.0;
	MediumTransitionTelemetry lastTelemetry_{};

	[[nodiscard]] float effectiveSubmersion01( const MediumTransitionParams& p ) const noexcept {
		const float explicitSub = gen_audio_detail::clampF( p.submersionDepth01, 0.0f, 1.0f );
		if ( explicitSub > 0.0f )
			return explicitSub;
		if ( p.listenerMedium.kind == AcousticMediumKind::Water ||
			 p.listenerMedium.kind == AcousticMediumKind::Seawater )
			return 1.0f;
		return 0.0f;
	}

	void configureChannelFilters( ChannelDspState& ch, const MediumTransitionParams& p,
								  const MediumTransitionTelemetry& tel, float subCutoffHz ) noexcept {
		const float sr = float( cfg_.sampleRateHz );

		// 1. Distance-dependent Thorp/Stokes absorption biquad cascade.
		const float diffMidDb = -( tel.absorptionDbAt1kHz - tel.absorptionDbAt200Hz );
		const float diffHighDb = -( tel.absorptionDbAt8kHz - tel.absorptionDbAt1kHz );
		ch.absorptionShelf1.setHighShelf( 1000.0f, diffMidDb, 0.70710678f, sr );
		ch.absorptionShelf2.setHighShelf( 4500.0f, diffHighDb, 0.70710678f, sr );

		// 2. 4th-order Butterworth underwater submersion low-pass cascade (Q1=0.5412, Q2=1.3066).
		ch.submersionLpf1.setParams( subCutoffHz, 0.5411961f, sr );
		ch.submersionLpf2.setParams( subCutoffHz, 1.3065630f, sr );

		// 3. Resonant Minnaert bubble bandpass & cranial bone-conduction voice filter.
		const float bubbleFc =
			( p.bubbleResonanceHz > 60.0f ) ? p.bubbleResonanceHz : cfg_.underwaterBubbleResonanceHz;
		ch.bubbleResonator.setParams( bubbleFc, 4.5f, sr );
		const float boneQ = std::max( 0.5f, cfg_.boneConductionResonanceHz /
												std::max( 40.0f, cfg_.boneConductionBandwidthHz ) );
		ch.boneConductionBp.setBandPass( cfg_.boneConductionResonanceHz, boneQ, sr );
		ch.boneConductionLpf.setParams( 1400.0f, 0.70710678f, sr );
	}

	void processChannelSamples( ChannelDspState& ch, const float* inBuf, float* outBuf, uint32_t numFrames,
								const MediumTransitionParams& p, const MediumTransitionTelemetry& tel,
								bool updateSharedSmoothers ) noexcept {
		if ( !inBuf || !outBuf || numFrames == 0u )
			return;
		if ( tel.isVacuumPath != 0u ) {
			std::memset( outBuf, 0, size_t( numFrames ) * sizeof( float ) );
			return;
		}

		const float sr = float( cfg_.sampleRateHz );
		const float slew = gen_audio_detail::onePoleCoeff( cfg_.mediumParamSlewMs, sr );
		const float baseAbsGain = gen_audio_detail::dbToLinear( -tel.absorptionDbAt200Hz );
		const float targetExtGain = float( tel.amplitudeTransmissionGain ) * baseAbsGain;
		const float sub01 = effectiveSubmersion01( p );
		const float boneMix = gen_audio_detail::clampF( p.boneConductionMix01, 0.0f, 1.0f );
		const float bubbleDepth = gen_audio_detail::clampF( p.bubbleModDepth01, 0.0f, 1.0f ) * sub01;
		const float bubbleRate = ( p.bubbleRateHz > 0.05f ) ? p.bubbleRateHz : cfg_.underwaterBubbleRateHz;

		float curGain = hasProcessedBlock_ ? smoothedGain_ : targetExtGain;
		float curSubCut = hasProcessedBlock_ ? smoothedSubmersionCutoffHz_ : tel.submersionCutoffHz;
		double curDoppler = hasProcessedBlock_ ? smoothedDopplerRatio_ : tel.dopplerPitchRatio;

		configureChannelFilters( ch, p, tel, curSubCut );

		// Exact limp-wall mass law 1-pole matched filter in double precision:
		// f_c = Z_ref / (pi * m), p = exp(-2*pi*f_c / sr).
		const bool hasWall = ( p.interveningWallSurfaceMassKgM2 > 0.0f );
		double wallPole = 0.0;
		if ( hasWall ) {
			const double zRef = ( p.sourceMedium.acousticImpedanceRayl > 0.0f )
									? double( p.sourceMedium.acousticImpedanceRayl )
									: double( kAirAcousticImpedanceRayl );
			const double fcWall = zRef / ( kGenAudioPiD * double( p.interveningWallSurfaceMassKgM2 ) );
			wallPole = std::exp( -kGenAudioTwoPiD * fcWall / double( sr ) );
		}
		const double wallB0 = 1.0 - wallPole;
		const float bubbleIncA = kGenAudioTwoPi * bubbleRate / sr;
		const float bubbleIncB = kGenAudioTwoPi * ( bubbleRate * 1.6180339f ) / sr;

		for ( uint32_t i = 0u; i < numFrames; ++i ) {
			curGain += slew * ( targetExtGain - curGain );
			curSubCut += slew * ( tel.submersionCutoffHz - curSubCut );
			curDoppler += double( slew ) * ( tel.dopplerPitchRatio - curDoppler );

			// Update submersion cutoff every 32 samples if slewing substantially.
			if ( ( i & 31u ) == 0u && std::fabs( curSubCut - tel.submersionCutoffHz ) > 2.0f ) {
				ch.submersionLpf1.setParams( curSubCut, 0.5411961f, sr );
				ch.submersionLpf2.setParams( curSubCut, 1.3065630f, sr );
			}

			const float dry = std::isfinite( inBuf[i] ) ? inBuf[i] : 0.0f;
			// 1. Medium-speed-of-sound Doppler shift.
			float sig = ch.doppler.processSample( dry, curDoppler );

			// 2. External Fresnel impedance transmission & Thorp/Stokes distance absorption cascade.
			float ext = sig * curGain;
			ext = ch.absorptionShelf1.processSample( ext );
			ext = ch.absorptionShelf2.processSample( ext );

			// 3. Solid-wall mass-law transmission filter (exact 20*log10(m*f) rolloff).
			if ( hasWall ) {
				ch.wallOnePoleState = wallB0 * double( ext ) + wallPole * ch.wallOnePoleState;
				if ( std::fabs( ch.wallOnePoleState ) < 1.0e-30 || !std::isfinite( ch.wallOnePoleState ) )
					ch.wallOnePoleState = 0.0;
				ext = float( ch.wallOnePoleState );
			}

			// 4. Underwater submersion 4th-order Butterworth low-pass + resonant bubble modulation.
			if ( sub01 > 0.001f ) {
				float subSig = ch.submersionLpf2.processSample(
					ch.submersionLpf1.processSample( ext, SvfFilterMode::LowPass ), SvfFilterMode::LowPass );
				if ( bubbleDepth > 0.001f ) {
					ch.bubblePhaseA += bubbleIncA;
					if ( ch.bubblePhaseA >= kGenAudioTwoPi )
						ch.bubblePhaseA -= kGenAudioTwoPi;
					ch.bubblePhaseB += bubbleIncB;
					if ( ch.bubblePhaseB >= kGenAudioTwoPi )
						ch.bubblePhaseB -= kGenAudioTwoPi;
					const float lfo =
						0.5f + 0.30f * std::sin( ch.bubblePhaseA ) + 0.20f * std::sin( ch.bubblePhaseB );
					const float bub = ch.bubbleResonator.processSample( ext, SvfFilterMode::BandPass );
					subSig =
						subSig * ( 1.0f - 0.18f * bubbleDepth * lfo ) + bub * ( 0.35f * bubbleDepth * lfo );
				}
				ext = ext * ( 1.0f - sub01 ) + subSig * sub01;
			}

			// 5. Parallel cranial bone-conduction voice filter (bypasses external air-water impedance barrier).
			float outSample = ext;
			if ( boneMix > 0.001f ) {
				const float bone = ch.boneConductionLpf.processSample( ch.boneConductionBp.processSample( sig ),
																	   SvfFilterMode::LowPass );
				outSample = ext + boneMix * bone;
			}

			outBuf[i] = std::isfinite( outSample ) ? outSample : 0.0f;
		}

		if ( updateSharedSmoothers ) {
			smoothedGain_ = curGain;
			smoothedSubmersionCutoffHz_ = curSubCut;
			smoothedDopplerRatio_ = curDoppler;
			hasProcessedBlock_ = true;
		}
	}

public:
	void prepare( const GenerativeMusicLipSyncAndMediumAudioConfig& cfg ) {
		cfg_ = cfg;
		for ( auto& ch : channels_ )
			ch.prepare( cfg_.sampleRateHz, cfg_.maxDopplerDelayMs );
		prepared_ = true;
		reset();
	}

	void reset() noexcept {
		for ( auto& ch : channels_ )
			ch.reset();
		hasProcessedBlock_ = false;
		smoothedGain_ = 1.0f;
		smoothedSubmersionCutoffHz_ = 18000.0f;
		smoothedDopplerRatio_ = 1.0;
		lastTelemetry_ = MediumTransitionTelemetry{};
	}

	[[nodiscard]] AcousticMediumProperties makeDefaultAir() const noexcept {
		return AcousticMediumProperties::air( cfg_.airSpeedOfSoundMps, cfg_.airDensityKgM3, cfg_.airHumidity01,
											  cfg_.airTemperatureC );
	}

	[[nodiscard]] AcousticMediumProperties makeDefaultWater() const noexcept {
		return AcousticMediumProperties::water( cfg_.waterSpeedOfSoundMps, cfg_.waterDensityKgM3,
												cfg_.waterSalinityPpt, cfg_.airTemperatureC, cfg_.waterPh );
	}

	[[nodiscard]] MediumTransitionTelemetry
	evaluateTransition( const MediumTransitionParams& p ) const noexcept {
		MediumTransitionTelemetry tel{};
		const double z1 = double( p.sourceMedium.acousticImpedanceRayl );
		const double z2 = double( p.listenerMedium.acousticImpedanceRayl );
		const double c1 = double( p.sourceMedium.speedOfSoundMps );
		const double c2 = double( p.listenerMedium.speedOfSoundMps );

		const bool vac = ( p.sourceMedium.kind == AcousticMediumKind::Vacuum ||
						   p.listenerMedium.kind == AcousticMediumKind::Vacuum || !( z1 > 0.0 ) ||
						   !( z2 > 0.0 ) || !( c1 > 0.0 ) || !( c2 > 0.0 ) || !std::isfinite( z1 ) ||
						   !std::isfinite( z2 ) || !std::isfinite( c1 ) || !std::isfinite( c2 ) );
		tel.isVacuumPath = vac ? 1u : 0u;
		tel.sourceSpeedOfSoundMps = vac ? 0.0f : float( c1 );
		tel.listenerSpeedOfSoundMps = vac ? 0.0f : float( c2 );

		if ( vac ) {
			tel.energyTransmissionCoeff = 0.0;
			tel.amplitudeTransmissionGain = 0.0;
			tel.reflectedEnergyCoeff = 1.0;
			tel.dopplerPitchRatio = 0.0;
			tel.submersionCutoffHz = 0.0f;
			return tel;
		}

		tel.energyTransmissionCoeff = computeFresnelAcousticTransmission( z1, z2 );
		tel.amplitudeTransmissionGain = std::sqrt( tel.energyTransmissionCoeff );
		tel.reflectedEnergyCoeff = 1.0 - tel.energyTransmissionCoeff;
		tel.dopplerPitchRatio = computeMediumDopplerRatio( c1, c2, double( p.sourceVelocityTowardListenerMps ),
														   double( p.listenerVelocityTowardSourceMps ),
														   double( cfg_.maxDopplerPitchRatio ) );

		// Frequency-dependent Thorp (water) / ISO-Stokes (air) absorption across propagationDistanceM.
		const double distM = ( std::isfinite( p.propagationDistanceM ) && p.propagationDistanceM > 0.0f )
								 ? std::min( double( p.propagationDistanceM ), 1.0e6 )
								 : 0.0;
		const bool waterProp = ( p.sourceMedium.kind == AcousticMediumKind::Water ||
								 p.sourceMedium.kind == AcousticMediumKind::Seawater ) &&
							   ( p.listenerMedium.kind == AcousticMediumKind::Water ||
								 p.listenerMedium.kind == AcousticMediumKind::Seawater );
		if ( waterProp ) {
			const double distKm = distM * 0.001;
			tel.absorptionDbAt200Hz =
				float( computeThorpWaterAbsorptionDbPerKm( 200.0, p.sourceMedium.temperatureC,
														   p.sourceMedium.salinityPpt, p.sourceMedium.ph ) *
					   distKm );
			tel.absorptionDbAt1kHz =
				float( computeThorpWaterAbsorptionDbPerKm( 1000.0, p.sourceMedium.temperatureC,
														   p.sourceMedium.salinityPpt, p.sourceMedium.ph ) *
					   distKm );
			tel.absorptionDbAt8kHz =
				float( computeThorpWaterAbsorptionDbPerKm( 8000.0, p.sourceMedium.temperatureC,
														   p.sourceMedium.salinityPpt, p.sourceMedium.ph ) *
					   distKm );
		} else {
			tel.absorptionDbAt200Hz = float( computeAirStokesAbsorptionDbPerM( 200.0, p.sourceMedium.humidity01,
																			   p.sourceMedium.temperatureC ) *
											 distM );
			tel.absorptionDbAt1kHz = float( computeAirStokesAbsorptionDbPerM( 1000.0, p.sourceMedium.humidity01,
																			  p.sourceMedium.temperatureC ) *
											distM );
			tel.absorptionDbAt8kHz = float( computeAirStokesAbsorptionDbPerM( 8000.0, p.sourceMedium.humidity01,
																			  p.sourceMedium.temperatureC ) *
											distM );
		}

		// Solid-wall mass law TL ~ 20*log10(m*f).
		if ( p.interveningWallSurfaceMassKgM2 > 0.0f ) {
			tel.wallMassLawLossDbAt200Hz =
				float( computeSolidWallMassLawLossDb( p.interveningWallSurfaceMassKgM2, 200.0, z1 ) );
			tel.wallMassLawLossDbAt1kHz =
				float( computeSolidWallMassLawLossDb( p.interveningWallSurfaceMassKgM2, 1000.0, z1 ) );
			tel.wallMassLawLossDbAt8kHz =
				float( computeSolidWallMassLawLossDb( p.interveningWallSurfaceMassKgM2, 8000.0, z1 ) );
		}

		// Submersion cutoff frequency (log-interpolated from open air down to underwaterSubmersionCutoffHz).
		const float sub01 = effectiveSubmersion01( p );
		const float openCutoff = std::min( 18000.0f, 0.44f * float( cfg_.sampleRateHz ) );
		const float subCutoff = std::min( cfg_.underwaterSubmersionCutoffHz, openCutoff );
		tel.submersionCutoffHz =
			( sub01 > 0.001f ) ? ( openCutoff * std::pow( subCutoff / openCutoff, sub01 ) ) : openCutoff;
		return tel;
	}

	// Hard real-time mono DSP callback: 100% lock-free, 0 heap allocations, 0 NaN/Inf.
	void processBlock( const float* inMono, float* outMono, uint32_t numFrames,
					   const MediumTransitionParams& params ) noexcept {
		if ( !prepared_ || numFrames == 0u || !inMono || !outMono )
			return;
		lastTelemetry_ = evaluateTransition( params );
		const uint32_t maxBlock = std::max( 16u, cfg_.maxBlockSize );
		uint32_t offset = 0u;
		while ( offset < numFrames ) {
			const uint32_t chunk = std::min( maxBlock, numFrames - offset );
			processChannelSamples( channels_[0], inMono + offset, outMono + offset, chunk, params,
								   lastTelemetry_, true );
			offset += chunk;
		}
	}

	// Hard real-time stereo DSP callback: 100% lock-free, 0 heap allocations, 0 NaN/Inf.
	void processBlockStereo( const float* inL, const float* inR, float* outL, float* outR, uint32_t numFrames,
							 const MediumTransitionParams& params ) noexcept {
		if ( !prepared_ || numFrames == 0u )
			return;
		lastTelemetry_ = evaluateTransition( params );
		const uint32_t maxBlock = std::max( 16u, cfg_.maxBlockSize );
		const bool hasRight = ( inR != nullptr && outR != nullptr );
		uint32_t offset = 0u;
		while ( offset < numFrames ) {
			const uint32_t chunk = std::min( maxBlock, numFrames - offset );
			const float* cInL = inL ? ( inL + offset ) : nullptr;
			const float* cInR = inR ? ( inR + offset ) : nullptr;
			float* cOutL = outL ? ( outL + offset ) : nullptr;
			float* cOutR = outR ? ( outR + offset ) : nullptr;
			processChannelSamples( channels_[0], cInL, cOutL, chunk, params, lastTelemetry_, !hasRight );
			processChannelSamples( channels_[1], cInR, cOutR, chunk, params, lastTelemetry_, true );
			offset += chunk;
		}
	}

	[[nodiscard]] const MediumTransitionTelemetry& lastTelemetry() const noexcept { return lastTelemetry_; }
	[[nodiscard]] bool isPrepared() const noexcept { return prepared_; }
	[[nodiscard]] size_t memoryBytes() const noexcept {
		return sizeof( *this ) + channels_[0].memoryBytes() + channels_[1].memoryBytes();
	}
};

} // namespace engine::audio::frontier
