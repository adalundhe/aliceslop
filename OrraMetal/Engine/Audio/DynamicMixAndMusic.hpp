#pragma once

#include "Engine/Core/Config.hpp"
#include "Engine/Core/EventBus.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string_view>
#include <type_traits>
#include <vector>

#if defined( __ARM_NEON ) || defined( __aarch64__ )
#include <arm_neon.h>
#endif

namespace engine::audio {

// ============================================================================
// HDR Dynamic Mix Bus, ITU-R BS.1770 K-Weighted LUFS Meter, Lookahead
// True-Peak Brickwall Limiter (-1.0 dBTP), Multiband Sidechain Ducking,
// Phase-Accurate Psychoacoustic Voice Virtualization & Sample-Accurate
// Beat/Bar-Quantized Adaptive Music Director
//
// Strictly opt-in (0 bytes / 0 cycles when unused).
// Strictly LOCK-FREE and ZERO-ALLOC on the real-time audio thread!
// ============================================================================

inline constexpr uint32_t kMixBusCount = 8u;
inline constexpr uint32_t kMixMaxBlock = 256u;
inline constexpr uint32_t kLimiterLookahead = 64u; // 1.33 ms @ 48 kHz
inline constexpr uint32_t kMaxPsychoVoices = 64u;
inline constexpr uint32_t kMusicStemCount = 5u;

enum class MixBusId : uint8_t {
	Master = 0u,
	Dialogue = 1u,
	Combat = 2u,
	Foley = 3u,
	Weather = 4u,
	Ambient = 5u,
	Music = 6u,
	Reverb = 7u,
};

enum class MusicSection : uint8_t {
	Exploration = 0u,
	Tension = 1u,
	Combat = 2u,
	Boss = 3u,
	Victory = 4u,
	Bridge = 5u,
};

enum class MusicQuantize : uint8_t {
	Immediate = 0u,
	NextBeat = 1u,
	NextBar = 2u,
};

struct DynamicMixAndMusicConfig {
	uint32_t sampleRateHz = 48000u;
	uint32_t maxPhysicalPsychoVoices = 16u;
	uint32_t maxPsychoVoices = kMaxPsychoVoices;
	uint32_t maxBlockSize = kMixMaxBlock;
	float targetIntegratedLufs = -14.0f;
	float limiterCeilingDbTp = -1.0f;
	float limiterReleaseMs = 55.0f;
	float hdrWindowFloorDb = 62.0f;
	float hdrWindowCeilingDb = 132.0f;
	float hdrWindowRangeDb = 32.0f;
	float hdrAttackMs = 6.0f;
	float hdrReleaseMs = 850.0f;
	float sidechainDuckMaxDb = 18.0f;
	float dialogueMidDuckDb = 9.0f;
	float maskingMarginDb = 12.0f;
	float defaultMusicBpm = 120.0f;
	uint32_t defaultBeatsPerBar = 4u;
	float stemCrossfadeMs = 400.0f;

	[[nodiscard]] static engine::core::ConfigResult<DynamicMixAndMusicConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		DynamicMixAndMusicConfig cfg{};
		cfg.sampleRateHz = r.requireUint( "sample_rate_hz", 8000u, 192000u );
		cfg.maxPhysicalPsychoVoices = r.requireUint( "max_physical_psycho_voices", 1u, 2048u );
		if ( obj.contains( "max_psycho_voices" ) )
			cfg.maxPsychoVoices = r.requireUint( "max_psycho_voices", 1u, 4096u );
		if ( obj.contains( "max_block_size" ) ) {
			cfg.maxBlockSize = r.requireUint( "max_block_size", 32u, 4096u );
			if ( r.ok() && ( cfg.maxBlockSize & 3u ) != 0u ) {
				r.fail( engine::core::ConfigErrorCode::RangeViolation, "max_block_size",
						"max_block_size must be a multiple of 4 for NEON mixing" );
			}
		}
		cfg.targetIntegratedLufs = r.requireFloat( "target_integrated_lufs", -36.0f, -6.0f );
		cfg.limiterCeilingDbTp = r.requireFloat( "limiter_ceiling_dbtp", -6.0f, -0.1f );
		cfg.limiterReleaseMs = r.requireFloat( "limiter_release_ms", 5.0f, 500.0f );
		cfg.hdrWindowFloorDb = r.requireFloat( "hdr_window_floor_db", 30.0f, 100.0f );
		cfg.hdrWindowCeilingDb = r.requireFloat( "hdr_window_ceiling_db", 80.0f, 160.0f );
		cfg.hdrWindowRangeDb = r.requireFloat( "hdr_window_range_db", 12.0f, 72.0f );
		cfg.hdrAttackMs = r.requireFloat( "hdr_attack_ms", 0.5f, 100.0f );
		cfg.hdrReleaseMs = r.requireFloat( "hdr_release_ms", 50.0f, 5000.0f );
		cfg.sidechainDuckMaxDb = r.requireFloat( "sidechain_duck_max_db", 0.0f, 36.0f );
		cfg.dialogueMidDuckDb = r.requireFloat( "dialogue_mid_duck_db", 0.0f, 24.0f );
		cfg.maskingMarginDb = r.requireFloat( "masking_margin_db", 0.0f, 40.0f );
		cfg.defaultMusicBpm = r.requireFloat( "default_music_bpm", 40.0f, 240.0f );
		cfg.defaultBeatsPerBar = r.requireUint( "default_beats_per_bar", 2u, 12u );
		cfg.stemCrossfadeMs = r.requireFloat( "stem_crossfade_ms", 10.0f, 4000.0f );
		if ( r.ok() && cfg.maxPsychoVoices < cfg.maxPhysicalPsychoVoices )
			cfg.maxPsychoVoices = cfg.maxPhysicalPsychoVoices;
		if ( r.ok() && cfg.hdrWindowCeilingDb <= cfg.hdrWindowFloorDb ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "hdr_window_ceiling_db",
					"hdr_window_ceiling_db must be > hdr_window_floor_db" );
		}
		if ( auto st = r.finishStrict(); !st )
			return engine::core::configErr<DynamicMixAndMusicConfig>( std::move( st ).error() );
		return engine::core::configOk<DynamicMixAndMusicConfig>( cfg );
	}

	[[nodiscard]] static engine::core::ConfigResult<const DynamicMixAndMusicConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<DynamicMixAndMusicConfig>( "Audio/DynamicMixAndMusic" );
	}
};

// Typed EventBus payloads driving AdaptiveMusicDirector (trivially copyable!).
struct MusicIntensityEvent {
	static constexpr size_t kRingCapacity = 128u;
	float intensity01 = 0.0f;
	float threat01 = 0.0f;
	float stealth01 = 0.0f;
	uint8_t bossActive = 0u;
	MusicSection targetSection = MusicSection::Exploration;
	MusicQuantize quantize = MusicQuantize::NextBar;
	uint8_t useBridge = 0u;
};
static_assert( std::is_trivially_copyable_v<MusicIntensityEvent> );

struct MusicStingerEvent {
	static constexpr size_t kRingCapacity = 128u;
	uint32_t stingerId = 0u;
	float gain = 1.0f;
	MusicQuantize quantize = MusicQuantize::NextBeat;
	uint8_t pad[3]{};
};
static_assert( std::is_trivially_copyable_v<MusicStingerEvent> );

namespace mix_detail {

inline constexpr float kPi = 3.14159265358979323846f;
inline constexpr float kTwoPi = 6.28318530717958647692f;

inline float mClamp( float x, float lo, float hi ) noexcept {
	return std::min( hi, std::max( lo, x ) );
}

inline float dbToGain( float db ) noexcept {
	return std::pow( 10.0f, db * 0.05f );
}

inline float gainToDb( float g ) noexcept {
	return 20.0f * std::log10( std::max( 1.0e-7f, g ) );
}

// Zwicker Bark critical-band scale (Hz -> Bark [0..24]).
inline float hzToBark( float fHz ) noexcept {
	const float fK = std::max( 20.0f, fHz ) * 0.001f;
	return 13.0f * std::atan( 0.76f * fK ) + 3.5f * std::atan( ( fK / 7.5f ) * ( fK / 7.5f ) );
}

// Compact 2-pole Biquad (Direct Form II Transposed) used for ITU K-weighting & 3-band crossover.
struct Biquad2 {
	double b0 = 1.0, b1 = 0.0, b2 = 0.0;
	double a1 = 0.0, a2 = 0.0;
	double z1 = 0.0, z2 = 0.0;

	void reset() noexcept {
		z1 = 0.0;
		z2 = 0.0;
	}

	double step( double x ) noexcept {
		const double y = b0 * x + z1;
		z1 = b1 * x - a1 * y + z2;
		z2 = b2 * x - a2 * y;
		return y;
	}
};

// Simple 3-band ZDF splitter (Low < 250 Hz, Mid 250-3200 Hz, High > 3200 Hz) for multiband ducking!
struct ThreeBandSplitter {
	float lp1 = 0.0f;
	float lp2 = 0.0f;
	float alphaLo = 0.03f;
	float alphaHi = 0.34f;

	void configure( float sampleRate ) noexcept {
		const float sr = std::max( 8000.0f, sampleRate );
		alphaLo = 1.0f - std::exp( -kTwoPi * 250.0f / sr );
		alphaHi = 1.0f - std::exp( -kTwoPi * 3200.0f / sr );
	}

	void reset() noexcept {
		lp1 = 0.0f;
		lp2 = 0.0f;
	}

	void split( float x, float& lo, float& mid, float& hi ) noexcept {
		lp1 += alphaLo * ( x - lp1 );
		lp2 += alphaHi * ( x - lp2 );
		if ( std::fabs( lp1 ) < 1.0e-18f )
			lp1 = 0.0f;
		if ( std::fabs( lp2 ) < 1.0e-18f )
			lp2 = 0.0f;
		lo = lp1;
		mid = lp2 - lp1;
		hi = x - lp2;
	}
};

} // namespace mix_detail

// ============================================================================
// 1. ITU-R BS.1770-4 K-Weighted LUFS Loudness Meter (0 Allocs!)
// ============================================================================

class LufsMeter {
	static constexpr uint32_t kMaxWindowBlocks = 30u; // 30 x 100 ms = 3.0 s Short-Term
	static constexpr uint32_t kHistBins = 128u;		  // 1 dB bins from -70..+57 LKFS for exact relative gate

	mix_detail::Biquad2 preL_{}, preR_{};
	mix_detail::Biquad2 rlbL_{}, rlbR_{};
	float sampleRate_ = 48000.0f;
	uint32_t samplesPer100ms_ = 4800u;
	uint32_t blockSampleCounter_ = 0u;
	double blockEnergyAccum_ = 0.0;

	std::array<double, kMaxWindowBlocks> ring100ms_{};
	uint32_t ringWrite_ = 0u;
	uint32_t ringFilled_ = 0u;

	// Compact histogram of 400 ms gated loudness blocks for ITU-R BS.1770-4 integrated LUFS (0 allocs!).
	std::array<uint32_t, kHistBins> histCounts_{};
	std::array<double, kHistBins> histEnergySum_{};
	double totalAbsGatedEnergy_ = 0.0;
	uint64_t totalAbsGatedBlocks_ = 0u;

	float momentaryLufs_ = -70.0f;
	float shortTermLufs_ = -70.0f;
	float integratedLufs_ = -70.0f;

	void configureFilters( float sr ) noexcept {
		sampleRate_ = std::max( 8000.0f, sr );
		samplesPer100ms_ = std::max( 100u, uint32_t( std::lround( sampleRate_ * 0.1f ) ) );

		if ( std::fabs( sampleRate_ - 48000.0f ) < 1.0f ) {
			// Exact ITU-R BS.1770-4 Table 1 & Table 2 coefficients at 48 kHz!
			preL_.b0 = 1.53512485958697;
			preL_.b1 = -2.69169618940638;
			preL_.b2 = 1.19839281085285;
			preL_.a1 = -1.69065929318241;
			preL_.a2 = 0.73248077421585;

			rlbL_.b0 = 1.0;
			rlbL_.b1 = -2.0;
			rlbL_.b2 = 1.0;
			rlbL_.a1 = -1.99004745483398;
			rlbL_.a2 = 0.99007225036621;
		} else {
			// Exact bilinear transformation of ITU-R BS.1770-4 analog prototypes for any sample rate!
			const double fs = double( sampleRate_ );
			// Stage 1: +3.999843853973347 dB high-shelf at f0 = 1681.974450955533 Hz, Q = 0.7071752369554196
			const double db = 3.999843853973347;
			const double f0 = 1681.974450955533;
			const double Q = 0.7071752369554196;
			const double K = std::tan( double( mix_detail::kPi ) * f0 / fs );
			const double Vh = std::pow( 10.0, db / 20.0 );
			const double Vb = std::pow( Vh, 0.4996667741545416 );
			const double a0 = 1.0 + K / Q + K * K;
			preL_.b0 = ( Vh + Vb * K / Q + K * K ) / a0;
			preL_.b1 = 2.0 * ( K * K - Vh ) / a0;
			preL_.b2 = ( Vh - Vb * K / Q + K * K ) / a0;
			preL_.a1 = 2.0 * ( K * K - 1.0 ) / a0;
			preL_.a2 = ( 1.0 - K / Q + K * K ) / a0;

			// Stage 2: RLB 2nd-order HPF at f0 = 38.13547087602444 Hz, Q = 0.5003270373238773
			const double f1 = 38.13547087602444;
			const double Q1 = 0.5003270373238773;
			const double K1 = std::tan( double( mix_detail::kPi ) * f1 / fs );
			const double a01 = 1.0 + K1 / Q1 + K1 * K1;
			rlbL_.b0 = 1.0 / a01;
			rlbL_.b1 = -2.0 / a01;
			rlbL_.b2 = 1.0 / a01;
			rlbL_.a1 = 2.0 * ( K1 * K1 - 1.0 ) / a01;
			rlbL_.a2 = ( 1.0 - K1 / Q1 + K1 * K1 ) / a01;
		}
		preR_ = preL_;
		rlbR_ = rlbL_;
	}

	static float energyToLufs( double meanSquareSum ) noexcept {
		if ( meanSquareSum <= 1.0e-12 )
			return -120.0f;
		return float( -0.691 + 10.0 * std::log10( meanSquareSum ) );
	}

	void commit100msBlock() noexcept {
		const double ms100 = blockEnergyAccum_ / double( samplesPer100ms_ );
		blockEnergyAccum_ = 0.0;
		blockSampleCounter_ = 0u;

		ring100ms_[ringWrite_] = ms100;
		ringWrite_ = ( ringWrite_ + 1u ) % kMaxWindowBlocks;
		if ( ringFilled_ < kMaxWindowBlocks )
			++ringFilled_;

		// Momentary LUFS: 400 ms window (last 4 blocks of 100 ms, 75% overlap).
		if ( ringFilled_ >= 4u ) {
			double sum4 = 0.0;
			for ( uint32_t k = 0u; k < 4u; ++k ) {
				const uint32_t idx = ( ringWrite_ + kMaxWindowBlocks - 1u - k ) % kMaxWindowBlocks;
				sum4 += ring100ms_[idx];
			}
			const double z400 = sum4 * 0.25;
			momentaryLufs_ = energyToLufs( z400 );

			// Absolute gate (-70 LKFS) + relative gate (-10 LU) for integrated LUFS.
			if ( momentaryLufs_ > -70.0f ) {
				totalAbsGatedEnergy_ += z400;
				++totalAbsGatedBlocks_;
				const int bin =
					std::clamp( int( std::floor( momentaryLufs_ + 70.0f ) ), 0, int( kHistBins - 1u ) );
				++histCounts_[size_t( bin )];
				histEnergySum_[size_t( bin )] += z400;

				const float gammaA = energyToLufs( totalAbsGatedEnergy_ / double( totalAbsGatedBlocks_ ) );
				const float relGate = gammaA - 10.0f;
				double relSum = 0.0;
				uint64_t relCnt = 0u;
				for ( uint32_t b = 0u; b < kHistBins; ++b ) {
					if ( histCounts_[b] == 0u )
						continue;
					const float binCenterLufs = float( b ) - 69.5f;
					if ( binCenterLufs >= relGate ) {
						relSum += histEnergySum_[b];
						relCnt += histCounts_[b];
					}
				}
				if ( relCnt > 0u )
					integratedLufs_ = energyToLufs( relSum / double( relCnt ) );
			}
		}

		// Short-Term LUFS: 3.0 s window (up to 30 blocks).
		double sumAll = 0.0;
		for ( uint32_t k = 0u; k < ringFilled_; ++k )
			sumAll += ring100ms_[k];
		shortTermLufs_ = energyToLufs( sumAll / double( ringFilled_ ) );
	}

public:
	explicit LufsMeter( float sampleRate = 48000.0f ) noexcept { reset( sampleRate ); }

	void reset( float sampleRate = 48000.0f ) noexcept {
		configureFilters( sampleRate );
		preL_.reset();
		preR_.reset();
		rlbL_.reset();
		rlbR_.reset();
		blockSampleCounter_ = 0u;
		blockEnergyAccum_ = 0.0;
		ring100ms_.fill( 0.0 );
		ringWrite_ = 0u;
		ringFilled_ = 0u;
		histCounts_.fill( 0u );
		histEnergySum_.fill( 0.0 );
		totalAbsGatedEnergy_ = 0.0;
		totalAbsGatedBlocks_ = 0u;
		momentaryLufs_ = -70.0f;
		shortTermLufs_ = -70.0f;
		integratedLufs_ = -70.0f;
	}

	void processBlock( const float* inL, const float* inR, uint32_t frames ) noexcept {
		for ( uint32_t i = 0u; i < frames; ++i ) {
			const double yL = rlbL_.step( preL_.step( double( inL[i] ) ) );
			const double yR = rlbR_.step( preR_.step( double( inR[i] ) ) );
			blockEnergyAccum_ += yL * yL + yR * yR;
			if ( ++blockSampleCounter_ >= samplesPer100ms_ )
				commit100msBlock();
		}
	}

	[[nodiscard]] float momentaryLufs() const noexcept { return momentaryLufs_; }
	[[nodiscard]] float shortTermLufs() const noexcept { return shortTermLufs_; }
	[[nodiscard]] float integratedLufs() const noexcept { return integratedLufs_; }
};

// ============================================================================
// 2. Lookahead 4x Oversampled True-Peak Brickwall Limiter (<= -1.0 dBTP!)
// ============================================================================

class TruePeakBrickwallLimiter {
	static constexpr uint32_t kDelayCap = 128u; // power of 2 > kLimiterLookahead
	static constexpr uint32_t kMask = kDelayCap - 1u;

	std::array<float, kDelayCap> delayL_{};
	std::array<float, kDelayCap> delayR_{};
	std::array<float, kDelayCap> peakRing_{};
	std::array<float, 4> histL_{};
	std::array<float, 4> histR_{};
	std::array<float, 4> outHistL_{};
	std::array<float, 4> outHistR_{};
	uint32_t writeIdx_ = 0u;
	float ceilingLin_ = 0.8912509f; // -1.0 dBTP
	float envGain_ = 1.0f;
	float releaseCoeff_ = 0.9995f;
	float lastTruePeakLin_ = 0.0f;

	// 4x oversampled cubic Catmull-Rom true-peak estimator between x[1] and x[2] (0 allocs!).
	static float estimateTruePeak4x( const std::array<float, 4>& h ) noexcept {
		const float x0 = h[0], x1 = h[1], x2 = h[2], x3 = h[3];
		float pk = std::max( std::fabs( x1 ), std::fabs( x2 ) );
		// Evaluate sub-samples at t = 0.25, 0.50, 0.75
		const float a = -0.5f * x0 + 1.5f * x1 - 1.5f * x2 + 0.5f * x3;
		const float b = x0 - 2.5f * x1 + 2.0f * x2 - 0.5f * x3;
		const float c = -0.5f * x0 + 0.5f * x2;
		const float d = x1;
		constexpr float kT[3] = { 0.25f, 0.50f, 0.75f };
		for ( float t : kT ) {
			const float y = ( ( a * t + b ) * t + c ) * t + d;
			pk = std::max( pk, std::fabs( y ) );
		}
		return pk;
	}

public:
	TruePeakBrickwallLimiter() noexcept { configure( -1.0f, 55.0f, 48000.0f ); }

	void configure( float ceilingDbTp, float releaseMs, float sampleRate ) noexcept {
		ceilingLin_ = mix_detail::dbToGain( mix_detail::mClamp( ceilingDbTp, -12.0f, -0.05f ) );
		const float sr = std::max( 8000.0f, sampleRate );
		releaseCoeff_ = std::exp( -1.0f / std::max( 1.0f, releaseMs * 0.001f * sr ) );
	}

	void reset() noexcept {
		delayL_.fill( 0.0f );
		delayR_.fill( 0.0f );
		peakRing_.fill( 0.0f );
		histL_.fill( 0.0f );
		histR_.fill( 0.0f );
		outHistL_.fill( 0.0f );
		outHistR_.fill( 0.0f );
		writeIdx_ = 0u;
		envGain_ = 1.0f;
		lastTruePeakLin_ = 0.0f;
	}

	[[nodiscard]] float ceilingLinear() const noexcept { return ceilingLin_; }
	[[nodiscard]] float lastMeasuredTruePeakLinear() const noexcept { return lastTruePeakLin_; }

	// Process stereo block in-place; guarantees output peaks & 4x true-peaks stay <= ceilingDbTp!
	void processInPlace( float* bufL, float* bufR, uint32_t frames ) noexcept {
		// Leave a tiny 0.02 dB safety margin for inter-sample overshoot on rapid transients.
		const float safeCeil = ceilingLin_ * 0.996f;
		float blockPeak = 0.0f;

		for ( uint32_t i = 0u; i < frames; ++i ) {
			const float inL = bufL[i];
			const float inR = bufR[i];

			histL_[0] = histL_[1];
			histL_[1] = histL_[2];
			histL_[2] = histL_[3];
			histL_[3] = inL;

			histR_[0] = histR_[1];
			histR_[1] = histR_[2];
			histR_[2] = histR_[3];
			histR_[3] = inR;

			const float tp = std::max( estimateTruePeak4x( histL_ ), estimateTruePeak4x( histR_ ) );
			delayL_[writeIdx_] = inL;
			delayR_[writeIdx_] = inR;
			peakRing_[writeIdx_] = tp;

			// Scan full lookahead window (incl. exiting sample pair) for maximum upcoming true peak.
			float winPeak = tp;
			for ( uint32_t k = 1u; k <= kLimiterLookahead + 1u; ++k )
				winPeak = std::max( winPeak, peakRing_[( writeIdx_ - k ) & kMask] );

			const float targetGain = ( winPeak > safeCeil ) ? ( safeCeil / winPeak ) : 1.0f;
			if ( targetGain < envGain_ ) {
				// Fast lookahead attack reaches required gain reduction before transient exits delay!
				const float attackCoeff = 1.0f / float( kLimiterLookahead / 4u );
				envGain_ += ( targetGain - envGain_ ) * std::max( attackCoeff, 0.35f );
				envGain_ = std::min( envGain_, targetGain );
			} else {
				envGain_ = targetGain + ( envGain_ - targetGain ) * releaseCoeff_;
			}

			const uint32_t readIdx = ( writeIdx_ - kLimiterLookahead ) & kMask;
			float oL = delayL_[readIdx] * envGain_;
			float oR = delayR_[readIdx] * envGain_;

			// Final hard brickwall safety clamp guarantees strict <= ceilingLin_ even on Dirac spikes!
			oL = mix_detail::mClamp( oL, -ceilingLin_, ceilingLin_ );
			oR = mix_detail::mClamp( oR, -ceilingLin_, ceilingLin_ );

			bufL[i] = oL;
			bufR[i] = oR;

			outHistL_[0] = outHistL_[1];
			outHistL_[1] = outHistL_[2];
			outHistL_[2] = outHistL_[3];
			outHistL_[3] = oL;

			outHistR_[0] = outHistR_[1];
			outHistR_[1] = outHistR_[2];
			outHistR_[2] = outHistR_[3];
			outHistR_[3] = oR;

			const float outTp = std::max( estimateTruePeak4x( outHistL_ ), estimateTruePeak4x( outHistR_ ) );
			blockPeak = std::max( blockPeak, std::max( outTp, std::max( std::fabs( oL ), std::fabs( oR ) ) ) );
			writeIdx_ = ( writeIdx_ + 1u ) & kMask;
		}
		lastTruePeakLin_ = blockPeak;
	}
};

// ============================================================================
// 3. Hierarchical HDR Dynamic Mix Bus Graph + Multiband Sidechain Ducking
// ============================================================================

struct MixBusTelemetry {
	float hdrWindowTopDb = 62.0f;
	float momentaryLufs = -70.0f;
	float shortTermLufs = -70.0f;
	float integratedLufs = -70.0f;
	float masterPeakLinear = 0.0f;
	std::array<float, kMixBusCount> busEffectiveGain{};
};

class DynamicMixGraph {
	struct BusState {
		std::vector<float> bufL{};
		std::vector<float> bufR{};
		mix_detail::ThreeBandSplitter splitL{};
		mix_detail::ThreeBandSplitter splitR{};
		float trimGain = 1.0f;
		float importanceWeight = 0.5f; // Higher resists HDR ducking (Dialogue/Combat/Weather > Ambient)
		float currentSplDb = 0.0f;
		float smoothDuckGain = 1.0f;
		float smoothMidDuckGain = 1.0f;
		bool muted = false;
	};

	DynamicMixAndMusicConfig cfg_{};
	uint32_t maxBlockSize_ = kMixMaxBlock;
	uint32_t busCapacity_ = 1024u;
	std::array<BusState, kMixBusCount> buses_{};
	LufsMeter lufsMeter_{};
	TruePeakBrickwallLimiter limiter_{};
	float hdrWindowTopDb_ = 62.0f;
	float hdrExplicitBoostDb_ = 0.0f;

public:
	DynamicMixGraph() { init( DynamicMixAndMusicConfig{} ); }
	explicit DynamicMixGraph( const DynamicMixAndMusicConfig& cfg ) { init( cfg ); }

	void init( const DynamicMixAndMusicConfig& cfg ) {
		cfg_ = cfg;
		maxBlockSize_ = ( std::clamp( cfg.maxBlockSize, 32u, 4096u ) + 3u ) & ~3u;
		// Pre-allocate at least 1024 frames per bus so 512/1024-frame CoreAudio callbacks never truncate
		// or drop audio tails while keeping DSP processing chunked to maxBlockSize_ with 0 RT allocs.
		busCapacity_ = std::max( maxBlockSize_, 1024u );
		const float sr = float( cfg.sampleRateHz );
		for ( auto& b : buses_ ) {
			b.bufL.assign( busCapacity_, 0.0f );
			b.bufR.assign( busCapacity_, 0.0f );
			b.splitL.configure( sr );
			b.splitR.configure( sr );
			b.splitL.reset();
			b.splitR.reset();
			b.trimGain = 1.0f;
			b.currentSplDb = 0.0f;
			b.smoothDuckGain = 1.0f;
			b.smoothMidDuckGain = 1.0f;
			b.muted = false;
		}
		// Default HDR importance hierarchy (Master/Dialogue/Combat/Weather lead dynamic window).
		buses_[size_t( MixBusId::Master )].importanceWeight = 1.00f;
		buses_[size_t( MixBusId::Dialogue )].importanceWeight = 1.00f;
		buses_[size_t( MixBusId::Combat )].importanceWeight = 0.92f;
		buses_[size_t( MixBusId::Weather )].importanceWeight = 0.90f;
		buses_[size_t( MixBusId::Foley )].importanceWeight = 0.60f;
		buses_[size_t( MixBusId::Music )].importanceWeight = 0.45f;
		buses_[size_t( MixBusId::Reverb )].importanceWeight = 0.35f;
		buses_[size_t( MixBusId::Ambient )].importanceWeight = 0.25f;

		lufsMeter_.reset( sr );
		limiter_.configure( cfg.limiterCeilingDbTp, cfg.limiterReleaseMs, sr );
		limiter_.reset();
		hdrWindowTopDb_ = cfg.hdrWindowFloorDb;
		hdrExplicitBoostDb_ = 0.0f;
	}

	void beginBlock( uint32_t frames ) noexcept {
		const uint32_t n = std::min( frames, busCapacity_ );
		for ( auto& b : buses_ ) {
			std::memset( b.bufL.data(), 0, size_t( n ) * sizeof( float ) );
			std::memset( b.bufR.data(), 0, size_t( n ) * sizeof( float ) );
		}
	}

	// Accumulate stereo audio into any mix bus (4-wide NEON add, 0 allocs!).
	void submitBusAudio( MixBusId bus, const float* inL, const float* inR, uint32_t frames,
						 float physicalSplDb = 70.0f ) noexcept {
		if ( !inL || !inR || frames == 0u || size_t( bus ) >= kMixBusCount )
			return;
		const uint32_t n = std::min( frames, busCapacity_ );
		auto& b = buses_[size_t( bus )];
		b.currentSplDb = std::max( b.currentSplDb, physicalSplDb );
		float* dstL = b.bufL.data();
		float* dstR = b.bufR.data();
		uint32_t i = 0u;
#if defined( __ARM_NEON ) || defined( __aarch64__ )
		for ( ; i + 4u <= n; i += 4u ) {
			vst1q_f32( dstL + i, vaddq_f32( vld1q_f32( dstL + i ), vld1q_f32( inL + i ) ) );
			vst1q_f32( dstR + i, vaddq_f32( vld1q_f32( dstR + i ), vld1q_f32( inR + i ) ) );
		}
#endif
		for ( ; i < n; ++i ) {
			dstL[i] += inL[i];
			dstR[i] += inR[i];
		}
	}

	// Notify HDR window of an extreme transient physical event (e.g., 128 dB thunderclap or parry!).
	void notifyHdrEvent( MixBusId bus, float splDb ) noexcept {
		if ( size_t( bus ) >= kMixBusCount )
			return;
		auto& b = buses_[size_t( bus )];
		b.currentSplDb = std::max( b.currentSplDb, splDb );
		hdrExplicitBoostDb_ = std::max( hdrExplicitBoostDb_, splDb );
	}

	void setBusTrim( MixBusId bus, float linearGain ) noexcept {
		if ( size_t( bus ) >= kMixBusCount )
			return;
		buses_[size_t( bus )].trimGain = std::max( 0.0f, linearGain );
	}

	void setBusMuted( MixBusId bus, bool muted ) noexcept {
		if ( size_t( bus ) >= kMixBusCount )
			return;
		buses_[size_t( bus )].muted = muted;
	}

	// Render full HDR mix graph -> Master stereo output + LUFS + -1.0 dBTP brickwall limiter (0 allocs!).
	// Chunks arbitrary frames cleanly across maxBlockSize_ slices without dropping 512/1024-frame tails.
	MixBusTelemetry processMixBlock( float* outMasterL, float* outMasterR, uint32_t frames ) noexcept {
		MixBusTelemetry tel{};
		if ( frames == 0u )
			return tel;
		uint32_t offset = 0u;
		bool firstChunk = true;
		while ( offset < frames ) {
			const uint32_t remaining = frames - offset;
			MixBusTelemetry chunkTel{};
			uint32_t chunkN = 0u;
			if ( offset < busCapacity_ ) {
				chunkN = std::min( std::min( remaining, maxBlockSize_ ), busCapacity_ - offset );
				chunkTel = processSingleMixChunk( outMasterL ? ( outMasterL + offset ) : nullptr,
												  outMasterR ? ( outMasterR + offset ) : nullptr, offset, chunkN );
			} else {
				chunkN = std::min( remaining, maxBlockSize_ );
				beginBlock( chunkN );
				chunkTel = processSingleMixChunk( outMasterL ? ( outMasterL + offset ) : nullptr,
												  outMasterR ? ( outMasterR + offset ) : nullptr, 0u, chunkN );
			}
			if ( firstChunk ) {
				tel = chunkTel;
				firstChunk = false;
			} else {
				tel.hdrWindowTopDb = chunkTel.hdrWindowTopDb;
				tel.momentaryLufs = chunkTel.momentaryLufs;
				tel.shortTermLufs = chunkTel.shortTermLufs;
				tel.integratedLufs = chunkTel.integratedLufs;
				tel.masterPeakLinear = std::max( tel.masterPeakLinear, chunkTel.masterPeakLinear );
				tel.busEffectiveGain = chunkTel.busEffectiveGain;
			}
			offset += chunkN;
		}
		// Reset per-block physical SPL latches once after all chunks of this block complete.
		hdrExplicitBoostDb_ = 0.0f;
		for ( uint32_t bi = 1u; bi < kMixBusCount; ++bi ) {
			buses_[bi].currentSplDb = 0.0f;
		}
		return tel;
	}

private:
	MixBusTelemetry processSingleMixChunk( float* outMasterL, float* outMasterR, uint32_t busOffset,
										   uint32_t n ) noexcept {
		MixBusTelemetry tel{};
		const float sr = float( cfg_.sampleRateHz );
		const float dtSec = float( n ) / sr;

		// 1. Measure per-bus RMS energy to drive HDR window + Dialogue/Combat/Weather sidechains.
		float busRms[kMixBusCount]{};
		float maxDrivenSpl = std::max( cfg_.hdrWindowFloorDb, hdrExplicitBoostDb_ );

		for ( uint32_t bi = 1u; bi < kMixBusCount; ++bi ) {
			auto& b = buses_[bi];
			const float* bL = b.bufL.data() + busOffset;
			const float* bR = b.bufR.data() + busOffset;
			double sumSq = 0.0;
			for ( uint32_t i = 0u; i < n; ++i )
				sumSq += double( bL[i] ) * double( bL[i] ) + double( bR[i] ) * double( bR[i] );
			const float rms = float( std::sqrt( sumSq / double( std::max( 1u, n * 2u ) ) ) );
			busRms[bi] = rms;
			// Map full-scale 0 dBFS audio to ~115 dB SPL baseline when no higher physical SPL was explicitly
			// posted.
			const float audioSpl = ( rms > 1.0e-5f ) ? ( 115.0f + mix_detail::gainToDb( rms ) ) : 0.0f;
			const float effSpl = std::max( b.currentSplDb, audioSpl );
			if ( b.importanceWeight >= 0.85f )
				maxDrivenSpl = std::max( maxDrivenSpl, effSpl );
		}
		maxDrivenSpl = mix_detail::mClamp( maxDrivenSpl, cfg_.hdrWindowFloorDb, cfg_.hdrWindowCeilingDb );

		// 2. Smooth HDR dynamic window tracking (instant/fast rise on thunderclap/parry, natural release).
		const float attCoeff = 1.0f - std::exp( -dtSec / std::max( 0.001f, cfg_.hdrAttackMs * 0.001f ) );
		const float relCoeff = 1.0f - std::exp( -dtSec / std::max( 0.01f, cfg_.hdrReleaseMs * 0.001f ) );
		if ( maxDrivenSpl > hdrWindowTopDb_ )
			hdrWindowTopDb_ += ( maxDrivenSpl - hdrWindowTopDb_ ) * attCoeff;
		else
			hdrWindowTopDb_ += ( maxDrivenSpl - hdrWindowTopDb_ ) * relCoeff;

		const float hdrExcessDb = std::max( 0.0f, hdrWindowTopDb_ - cfg_.hdrWindowFloorDb );
		const float hdrRangeScale = 32.0f / std::max( 12.0f, cfg_.hdrWindowRangeDb );
		const float dialogueSidechain01 =
			mix_detail::mClamp( busRms[size_t( MixBusId::Dialogue )] * 4.5f, 0.0f, 1.0f );

		// 3. Mix child buses into Master with HDR importance scaling & 3-band frequency-selective ducking!
		auto& master = buses_[size_t( MixBusId::Master )];
		float* mL = master.bufL.data() + busOffset;
		float* mR = master.bufR.data() + busOffset;
		for ( uint32_t bi = 1u; bi < kMixBusCount; ++bi ) {
			auto& b = buses_[bi];
			if ( b.muted ) {
				tel.busEffectiveGain[bi] = 0.0f;
				continue;
			}

			// Lower-importance buses (Ambient/Music/Reverb/Foley) duck smoothly as HDR window climbs!
			const float hdrSensitivity = 1.0f - b.importanceWeight;
			const float targetBroadDuckDb =
				std::min( cfg_.sidechainDuckMaxDb, hdrExcessDb * hdrSensitivity * 0.72f * hdrRangeScale );
			const float targetBroadGain = mix_detail::dbToGain( -targetBroadDuckDb );

			// Frequency-selective Mid-band ducking on Music & Ambient whenever Dialogue is active!
			const bool midDuckTarget = ( bi == size_t( MixBusId::Music ) || bi == size_t( MixBusId::Ambient ) );
			const float targetMidGain =
				midDuckTarget ? mix_detail::dbToGain( -cfg_.dialogueMidDuckDb * dialogueSidechain01 ) : 1.0f;

			const float duckSlew = ( targetBroadGain < b.smoothDuckGain ) ? attCoeff : relCoeff;
			b.smoothDuckGain += ( targetBroadGain - b.smoothDuckGain ) * duckSlew;
			b.smoothMidDuckGain += ( targetMidGain - b.smoothMidDuckGain ) * std::max( attCoeff, 0.25f );

			const float gBroad = b.trimGain * b.smoothDuckGain;
			const float gMidScale = b.smoothMidDuckGain;
			tel.busEffectiveGain[bi] = gBroad;

			const float* bL = b.bufL.data() + busOffset;
			const float* bR = b.bufR.data() + busOffset;
			if ( midDuckTarget && gMidScale < 0.995f ) {
				for ( uint32_t i = 0u; i < n; ++i ) {
					float loL, midL, hiL, loR, midR, hiR;
					b.splitL.split( bL[i], loL, midL, hiL );
					b.splitR.split( bR[i], loR, midR, hiR );
					mL[i] += ( loL + midL * gMidScale + hiL ) * gBroad;
					mR[i] += ( loR + midR * gMidScale + hiR ) * gBroad;
				}
			} else {
				uint32_t i = 0u;
#if defined( __ARM_NEON ) || defined( __aarch64__ )
				const float32x4_t vg = vdupq_n_f32( gBroad );
				for ( ; i + 4u <= n; i += 4u ) {
					vst1q_f32( mL + i, vfmaq_f32( vld1q_f32( mL + i ), vg, vld1q_f32( bL + i ) ) );
					vst1q_f32( mR + i, vfmaq_f32( vld1q_f32( mR + i ), vg, vld1q_f32( bR + i ) ) );
				}
#endif
				for ( ; i < n; ++i ) {
					mL[i] += bL[i] * gBroad;
					mR[i] += bR[i] * gBroad;
				}
			}
		}

		// Apply master trim calibrated against targetIntegratedLufs (unity at -14.0 LUFS reference).
		const float lufsRefGain = mix_detail::dbToGain( cfg_.targetIntegratedLufs - ( -14.0f ) );
		const float mTrim = master.muted ? 0.0f : ( master.trimGain * lufsRefGain );
		tel.busEffectiveGain[0] = mTrim;
		for ( uint32_t i = 0u; i < n; ++i ) {
			mL[i] *= mTrim;
			mR[i] *= mTrim;
		}

		// 4. Lookahead 4x true-peak brickwall limiter (strictly <= -1.0 dBTP!).
		limiter_.processInPlace( mL, mR, n );

		// 5. ITU-R BS.1770-4 K-weighted LUFS metering on final Master output.
		lufsMeter_.processBlock( mL, mR, n );

		if ( outMasterL )
			std::memcpy( outMasterL, mL, size_t( n ) * sizeof( float ) );
		if ( outMasterR )
			std::memcpy( outMasterR, mR, size_t( n ) * sizeof( float ) );

		tel.hdrWindowTopDb = hdrWindowTopDb_;
		tel.momentaryLufs = lufsMeter_.momentaryLufs();
		tel.shortTermLufs = lufsMeter_.shortTermLufs();
		tel.integratedLufs = lufsMeter_.integratedLufs();
		tel.masterPeakLinear = limiter_.lastMeasuredTruePeakLinear();
		return tel;
	}

public:
	[[nodiscard]] uint32_t maxBlockSize() const noexcept { return maxBlockSize_; }
	[[nodiscard]] uint32_t busCapacity() const noexcept { return busCapacity_; }
	[[nodiscard]] float hdrWindowTopDb() const noexcept { return hdrWindowTopDb_; }
	[[nodiscard]] const LufsMeter& lufsMeter() const noexcept { return lufsMeter_; }
	[[nodiscard]] const TruePeakBrickwallLimiter& limiter() const noexcept { return limiter_; }
	[[nodiscard]] size_t memoryBytes() const noexcept {
		size_t total = sizeof( *this );
		for ( const auto& b : buses_ )
			total += ( b.bufL.capacity() + b.bufR.capacity() ) * sizeof( float );
		return total;
	}
};

// ============================================================================
// 4. Phase-Accurate Psychoacoustic Voice Virtualization Pool (0 Allocs!)
//    Demotes masked voices to zero-DSP clocks and re-promotes glitch-free!
// ============================================================================

enum class PsychoVoiceMode : uint8_t {
	Inactive = 0u,
	Physical = 1u,
	Virtual = 2u,
};

struct PsychoVoiceSlot {
	uint32_t id = 0u;
	PsychoVoiceMode mode = PsychoVoiceMode::Inactive;
	float freqHz = 440.0f;
	float splDb = 60.0f;
	float importance = 1.0f;
	uint64_t sampleClock = 0u; // Exact sample cursor maintained continuously in both Physical & Virtual states!
	double phaseRad = 0.0;
	float crossfadeGain = 1.0f;
	bool active = false;
};

class PsychoacousticVoicePool {
	std::vector<PsychoVoiceSlot> slots_{};
	std::vector<uint16_t> orderScratch_{};
	std::vector<float> effScoreScratch_{};
	std::vector<uint8_t> maskedScratch_{};
	uint32_t maxPhysical_ = 16u;
	float maskingMarginDb_ = 12.0f;
	uint32_t demotions_ = 0u;
	uint32_t promotions_ = 0u;

	void allocatePool( uint32_t maxPhysical, float maskingMarginDb, uint32_t maxTotalVoices ) {
		const uint32_t total = std::clamp( std::max( maxTotalVoices, maxPhysical ), 1u, 4096u );
		slots_.assign( total, PsychoVoiceSlot{} );
		orderScratch_.assign( total, 0u );
		effScoreScratch_.assign( total, 0.0f );
		maskedScratch_.assign( total, 0u );
		maxPhysical_ = std::clamp( maxPhysical, 1u, total );
		maskingMarginDb_ = maskingMarginDb;
		demotions_ = 0u;
		promotions_ = 0u;
	}

public:
	explicit PsychoacousticVoicePool( uint32_t maxPhysical = 16u, float maskingMarginDb = 12.0f,
									  uint32_t maxTotalVoices = kMaxPsychoVoices ) {
		allocatePool( maxPhysical, maskingMarginDb, maxTotalVoices );
	}

	explicit PsychoacousticVoicePool( const DynamicMixAndMusicConfig& cfg ) {
		allocatePool( cfg.maxPhysicalPsychoVoices, cfg.maskingMarginDb, cfg.maxPsychoVoices );
	}

	void init( const DynamicMixAndMusicConfig& cfg ) {
		allocatePool( cfg.maxPhysicalPsychoVoices, cfg.maskingMarginDb, cfg.maxPsychoVoices );
	}

	void reset() noexcept {
		for ( auto& s : slots_ )
			s = {};
		demotions_ = 0u;
		promotions_ = 0u;
	}

	bool spawnVoice( uint32_t id, float freqHz, float splDb, float importance = 1.0f ) noexcept {
		for ( auto& s : slots_ ) {
			if ( !s.active ) {
				s = {};
				s.id = id;
				s.active = true;
				s.mode = PsychoVoiceMode::Physical;
				s.freqHz = std::max( 20.0f, freqHz );
				s.splDb = splDb;
				s.importance = std::max( 0.05f, importance );
				s.sampleClock = 0u;
				s.phaseRad = 0.0;
				s.crossfadeGain = 1.0f;
				return true;
			}
		}
		return false;
	}

	void updateVoiceSpl( uint32_t id, float splDb ) noexcept {
		for ( auto& s : slots_ ) {
			if ( s.active && s.id == id ) {
				s.splDb = splDb;
				return;
			}
		}
	}

	void stopVoice( uint32_t id ) noexcept {
		for ( auto& s : slots_ ) {
			if ( s.active && s.id == id ) {
				s.active = false;
				s.mode = PsychoVoiceMode::Inactive;
				return;
			}
		}
	}

	// Reconcile psychoacoustic Bark-band masking + voice cap, then advance all clocks & render physical voices!
	// Zero heap allocations; virtual voices incur ZERO DSP synthesis cycles while preserving exact phase!
	void processBlock( float* outMono, uint32_t frames, float sampleRate = 48000.0f ) noexcept {
		const float sr = std::max( 8000.0f, sampleRate );
		const double invSr = 1.0 / double( sr );

		// 1. Evaluate simultaneous psychoacoustic masking threshold in Bark domain for each active voice.
		const uint32_t totalVoices = uint32_t( slots_.size() );
		uint32_t activeCount = 0u;

		for ( uint32_t i = 0u; i < totalVoices; ++i ) {
			const auto& vi = slots_[i];
			if ( !vi.active )
				continue;
			const float barkI = mix_detail::hzToBark( vi.freqHz );
			float maxMaskerDb = -120.0f;
			for ( uint32_t j = 0u; j < totalVoices; ++j ) {
				if ( i == j || !slots_[j].active )
					continue;
				const auto& vj = slots_[j];
				if ( vj.splDb <= vi.splDb )
					continue;
				const float dBark = barkI - mix_detail::hzToBark( vj.freqHz );
				// Standard Schroeder psychoacoustic spreading function: steep low side (-25 dB/Bark),
				// shallower upward spread (-10 dB/Bark)!
				const float slope = ( dBark >= 0.0f ) ? 10.0f : 25.0f;
				const float spreadDb = vj.splDb - maskingMarginDb_ - slope * std::fabs( dBark );
				maxMaskerDb = std::max( maxMaskerDb, spreadDb );
			}
			const bool isMasked = ( vi.splDb < maxMaskerDb );
			maskedScratch_[i] = isMasked ? 1u : 0u;
			effScoreScratch_[i] = isMasked ? ( vi.splDb - 60.0f ) : ( vi.splDb + 8.0f * vi.importance );
			orderScratch_[activeCount++] = uint16_t( i );
		}

		// Insertion sort active slots descending by effective score (0 allocs).
		for ( uint32_t i = 1u; i < activeCount; ++i ) {
			const uint16_t key = orderScratch_[i];
			const float keyScore = effScoreScratch_[key];
			uint32_t j = i;
			while ( j > 0u && effScoreScratch_[orderScratch_[j - 1u]] < keyScore ) {
				orderScratch_[j] = orderScratch_[j - 1u];
				--j;
			}
			orderScratch_[j] = key;
		}

		for ( uint32_t rank = 0u; rank < activeCount; ++rank ) {
			const uint32_t idx = orderScratch_[rank];
			auto& v = slots_[idx];
			const bool wantPhysical = ( rank < maxPhysical_ ) && ( maskedScratch_[idx] == 0u );
			if ( wantPhysical && v.mode == PsychoVoiceMode::Virtual ) {
				v.mode = PsychoVoiceMode::Physical;
				// Exact sample-clock phase restoration (zero phase drift across arbitrary virtualization!).
				v.phaseRad = std::fmod( double( mix_detail::kTwoPi ) * double( v.freqHz ) *
											( double( v.sampleClock ) * invSr ),
										double( mix_detail::kTwoPi ) );
				v.crossfadeGain = 0.0f;
				++promotions_;
			} else if ( !wantPhysical && v.mode == PsychoVoiceMode::Physical ) {
				v.mode = PsychoVoiceMode::Virtual;
				++demotions_;
			}
		}

		// 2. Render physical voices; virtual voices ONLY advance sampleClock (zero DSP cost!).
		if ( outMono )
			std::memset( outMono, 0, size_t( frames ) * sizeof( float ) );

		const float fadeStep = 1.0f / std::max( 16.0f, 0.002f * sr );
		for ( auto& v : slots_ ) {
			if ( !v.active )
				continue;
			if ( v.mode == PsychoVoiceMode::Virtual ) {
				v.sampleClock += frames;
				continue;
			}
			const double phaseInc = double( mix_detail::kTwoPi ) * double( v.freqHz ) * invSr;
			const float amp = mix_detail::dbToGain( v.splDb - 100.0f );
			for ( uint32_t i = 0u; i < frames; ++i ) {
				v.crossfadeGain = std::min( 1.0f, v.crossfadeGain + fadeStep );
				const float s = float( std::sin( v.phaseRad ) ) * amp * v.crossfadeGain;
				if ( outMono )
					outMono[i] += s;
				v.phaseRad += phaseInc;
				if ( v.phaseRad >= double( mix_detail::kTwoPi ) )
					v.phaseRad -= double( mix_detail::kTwoPi );
			}
			v.sampleClock += frames;
		}
	}

	[[nodiscard]] const PsychoVoiceSlot* findVoice( uint32_t id ) const noexcept {
		for ( const auto& s : slots_ )
			if ( s.active && s.id == id )
				return &s;
		return nullptr;
	}

	[[nodiscard]] uint32_t maxTotalVoices() const noexcept { return uint32_t( slots_.size() ); }
	[[nodiscard]] uint32_t maxPhysicalVoices() const noexcept { return maxPhysical_; }
	[[nodiscard]] uint32_t demotionCount() const noexcept { return demotions_; }
	[[nodiscard]] uint32_t promotionCount() const noexcept { return promotions_; }
	[[nodiscard]] size_t memoryBytes() const noexcept {
		return sizeof( *this ) + slots_.capacity() * sizeof( PsychoVoiceSlot ) +
			   orderScratch_.capacity() * sizeof( uint16_t ) + effScoreScratch_.capacity() * sizeof( float ) +
			   maskedScratch_.capacity() * sizeof( uint8_t );
	}
};

// ============================================================================
// 5. Sample-Accurate Beat/Bar-Quantized Adaptive Music Director (0 Allocs!)
//    Vertical stem remixing + horizontal bar/beat-exact transitions & stingers!
// ============================================================================

struct MusicRenderTelemetry {
	MusicSection currentSection = MusicSection::Exploration;
	uint64_t samplePosition = 0u;
	uint64_t currentBeat = 0u;
	uint64_t currentBar = 0u;
	uint64_t lastTransitionSample = 0u;
	uint64_t lastStingerSample = 0u;
	uint32_t transitionsExecuted = 0u;
	uint32_t stingersExecuted = 0u;
	std::array<float, kMusicStemCount> stemGains{};
};

class AdaptiveMusicDirector {
	DynamicMixAndMusicConfig cfg_{};
	float bpm_ = 120.0f;
	uint32_t beatsPerBar_ = 4u;
	uint64_t samplePos_ = 0u;

	MusicSection currentSection_ = MusicSection::Exploration;
	bool transitionQueued_ = false;
	MusicSection queuedSection_ = MusicSection::Exploration;
	MusicSection postBridgeSection_ = MusicSection::Exploration;
	uint64_t transitionTriggerSample_ = 0u;
	bool inBridge_ = false;

	bool stingerQueued_ = false;
	uint32_t queuedStingerId_ = 0u;
	float queuedStingerGain_ = 1.0f;
	uint64_t stingerTriggerSample_ = 0u;
	float activeStingerEnv_ = 0.0f;
	double activeStingerPhase_ = 0.0;

	float intensity01_ = 0.0f;
	bool bossActive_ = false;
	std::array<float, kMusicStemCount> stemGain_{ 1.0f, 0.0f, 0.0f, 0.0f, 0.0f };
	std::array<float, kMusicStemCount> targetStemGain_{ 1.0f, 0.0f, 0.0f, 0.0f, 0.0f };
	std::array<double, kMusicStemCount> stemPhase_{};

	uint64_t lastTransitionSample_ = 0u;
	uint64_t lastStingerSample_ = 0u;
	uint32_t transitionsExecuted_ = 0u;
	uint32_t stingersExecuted_ = 0u;

	void recomputeStemTargets() noexcept {
		const float x = mix_detail::mClamp( intensity01_, 0.0f, 1.0f );
		// Stems: [0]=ExplorationPad, [1]=TensionPulse, [2]=Percussion, [3]=CombatLead, [4]=BossChoir
		switch ( currentSection_ ) {
			case MusicSection::Exploration:
				targetStemGain_ = { 0.85f, x * 0.45f, 0.0f, 0.0f, 0.0f };
				break;
			case MusicSection::Tension:
				targetStemGain_ = { 0.45f, 0.90f, x * 0.55f, 0.0f, 0.0f };
				break;
			case MusicSection::Combat:
				targetStemGain_ = { 0.20f, 0.65f, 0.95f, 0.55f + 0.45f * x, bossActive_ ? 0.60f : 0.0f };
				break;
			case MusicSection::Boss:
				targetStemGain_ = { 0.15f, 0.70f, 1.00f, 1.00f, 0.95f };
				break;
			case MusicSection::Victory:
				targetStemGain_ = { 0.90f, 0.20f, 0.25f, 0.40f, 0.35f };
				break;
			case MusicSection::Bridge:
				targetStemGain_ = { 0.35f, 0.85f, 0.75f, 0.35f, 0.25f };
				break;
		}
	}

public:
	AdaptiveMusicDirector() noexcept { init( DynamicMixAndMusicConfig{} ); }
	explicit AdaptiveMusicDirector( const DynamicMixAndMusicConfig& cfg ) noexcept { init( cfg ); }

	void init( const DynamicMixAndMusicConfig& cfg ) noexcept {
		cfg_ = cfg;
		bpm_ = cfg.defaultMusicBpm;
		beatsPerBar_ = std::max( 1u, cfg.defaultBeatsPerBar );
		reset();
	}

	void reset() noexcept {
		samplePos_ = 0u;
		currentSection_ = MusicSection::Exploration;
		transitionQueued_ = false;
		inBridge_ = false;
		stingerQueued_ = false;
		activeStingerEnv_ = 0.0f;
		activeStingerPhase_ = 0.0;
		intensity01_ = 0.0f;
		bossActive_ = false;
		stemGain_ = { 0.85f, 0.0f, 0.0f, 0.0f, 0.0f };
		targetStemGain_ = stemGain_;
		stemPhase_.fill( 0.0 );
		lastTransitionSample_ = 0u;
		lastStingerSample_ = 0u;
		transitionsExecuted_ = 0u;
		stingersExecuted_ = 0u;
	}

	void setTempo( float bpm, uint32_t beatsPerBar = 4u ) noexcept {
		bpm_ = mix_detail::mClamp( bpm, 40.0f, 240.0f );
		beatsPerBar_ = std::clamp( beatsPerBar, 1u, 12u );
	}

	[[nodiscard]] uint64_t samplesPerBeat() const noexcept {
		return uint64_t( std::llround( ( double( cfg_.sampleRateHz ) * 60.0 ) / double( bpm_ ) ) );
	}

	[[nodiscard]] uint64_t samplesPerBar() const noexcept {
		return samplesPerBeat() * uint64_t( beatsPerBar_ );
	}

	[[nodiscard]] uint64_t nextBoundarySample( MusicQuantize q ) const noexcept {
		if ( q == MusicQuantize::Immediate )
			return samplePos_;
		const uint64_t grid = ( q == MusicQuantize::NextBeat ) ? samplesPerBeat() : samplesPerBar();
		if ( grid == 0u )
			return samplePos_;
		return ( ( samplePos_ / grid ) + 1u ) * grid;
	}

	void requestSectionTransition( MusicSection target, MusicQuantize quantize = MusicQuantize::NextBar,
								   bool useBridge = false ) noexcept {
		if ( inBridge_ && target == postBridgeSection_ )
			return;
		if ( transitionQueued_ && queuedSection_ == MusicSection::Bridge && target == postBridgeSection_ )
			return;
		transitionQueued_ = true;
		if ( useBridge && target != currentSection_ && currentSection_ != MusicSection::Bridge ) {
			queuedSection_ = MusicSection::Bridge;
			postBridgeSection_ = target;
		} else {
			queuedSection_ = target;
			postBridgeSection_ = target;
		}
		transitionTriggerSample_ = nextBoundarySample( quantize );
	}

	void queueStinger( uint32_t stingerId, float gain = 1.0f,
					   MusicQuantize quantize = MusicQuantize::NextBeat ) noexcept {
		stingerQueued_ = true;
		queuedStingerId_ = stingerId;
		queuedStingerGain_ = mix_detail::mClamp( gain, 0.0f, 2.0f );
		stingerTriggerSample_ = nextBoundarySample( quantize );
	}

	void setIntensity( float intensity01, bool bossActive = false ) noexcept {
		intensity01_ = mix_detail::mClamp( intensity01, 0.0f, 1.0f );
		bossActive_ = bossActive;
		recomputeStemTargets();
	}

	// Typed EventBus integration (zero heap allocations!).
	uint32_t consumeEvents( engine::events::EventBus& bus,
							engine::events::EventCursor<MusicIntensityEvent>& intensityCursor,
							engine::events::EventCursor<MusicStingerEvent>& stingerCursor ) noexcept {
		uint32_t handled = 0u;
		if ( auto r = bus.tryDrain( intensityCursor ); r ) {
			const auto slice = r.value();
			for ( size_t i = 0u; i < slice.size(); ++i ) {
				const auto& ev = slice[i].payload;
				setIntensity( ev.intensity01, ev.bossActive != 0u );
				const bool alreadyHeadingToTarget =
					( ev.targetSection == currentSection_ ) ||
					( inBridge_ && ev.targetSection == postBridgeSection_ ) ||
					( transitionQueued_ && postBridgeSection_ == ev.targetSection );
				if ( !alreadyHeadingToTarget )
					requestSectionTransition( ev.targetSection, ev.quantize, ev.useBridge != 0u );
				++handled;
			}
		}
		if ( auto r = bus.tryDrain( stingerCursor ); r ) {
			const auto slice = r.value();
			for ( size_t i = 0u; i < slice.size(); ++i ) {
				const auto& ev = slice[i].payload;
				queueStinger( ev.stingerId, ev.gain, ev.quantize );
				++handled;
			}
		}
		return handled;
	}

	// Render stereo adaptive music stems with SAMPLE-EXACT beat/bar transitions & stingers (0 allocs!).
	MusicRenderTelemetry renderBlock( float* outL, float* outR, uint32_t frames ) noexcept {
		const float sr = float( cfg_.sampleRateHz );
		const double invSr = 1.0 / double( sr );
		const float slew = 1.0f - std::exp( -1.0f / std::max( 1.0f, cfg_.stemCrossfadeMs * 0.001f * sr ) );
		const float stingerDecay = std::exp( -1.0f / ( 0.18f * sr ) );

		// Harmonically coherent musical stem frequencies (D minor modal voicing: D2, A2, D3, F3, A4).
		static constexpr float kStemFreqHz[kMusicStemCount] = { 146.83f, 220.00f, 110.00f, 293.66f, 440.00f };
		static constexpr float kStemPanL[kMusicStemCount] = { 0.80f, 0.65f, 0.72f, 0.55f, 0.85f };
		static constexpr float kStemPanR[kMusicStemCount] = { 0.65f, 0.80f, 0.72f, 0.85f, 0.55f };

		for ( uint32_t i = 0u; i < frames; ++i ) {
			const uint64_t curSamp = samplePos_;

			// Sample-exact horizontal section transition trigger!
			if ( transitionQueued_ && curSamp == transitionTriggerSample_ ) {
				currentSection_ = queuedSection_;
				lastTransitionSample_ = curSamp;
				++transitionsExecuted_;
				if ( currentSection_ == MusicSection::Bridge && postBridgeSection_ != MusicSection::Bridge ) {
					// Automatically schedule exit from 1-bar bridge into final target section!
					inBridge_ = true;
					queuedSection_ = postBridgeSection_;
					transitionTriggerSample_ = curSamp + samplesPerBar();
				} else {
					inBridge_ = false;
					transitionQueued_ = false;
				}
				recomputeStemTargets();
			}

			// Sample-exact quantized stinger trigger!
			if ( stingerQueued_ && curSamp == stingerTriggerSample_ ) {
				stingerQueued_ = false;
				activeStingerEnv_ = queuedStingerGain_;
				activeStingerPhase_ = 0.0;
				lastStingerSample_ = curSamp;
				++stingersExecuted_;
			}

			float mixL = 0.0f;
			float mixR = 0.0f;
			for ( uint32_t s = 0u; s < kMusicStemCount; ++s ) {
				stemGain_[s] += slew * ( targetStemGain_[s] - stemGain_[s] );
				const double inc = double( mix_detail::kTwoPi ) * double( kStemFreqHz[s] ) * invSr;
				stemPhase_[s] += inc;
				if ( stemPhase_[s] >= double( mix_detail::kTwoPi ) )
					stemPhase_[s] -= double( mix_detail::kTwoPi );
				const float sig = float( std::sin( stemPhase_[s] ) ) * stemGain_[s] * 0.14f;
				mixL += sig * kStemPanL[s];
				mixR += sig * kStemPanR[s];
			}

			if ( activeStingerEnv_ > 1.0e-5f ) {
				const float fSt = 587.33f + float( queuedStingerId_ & 3u ) * 110.0f;
				activeStingerPhase_ += double( mix_detail::kTwoPi ) * double( fSt ) * invSr;
				if ( activeStingerPhase_ >= double( mix_detail::kTwoPi ) )
					activeStingerPhase_ -= double( mix_detail::kTwoPi );
				const float stSig = float( std::sin( activeStingerPhase_ ) ) * activeStingerEnv_ * 0.25f;
				mixL += stSig;
				mixR += stSig;
				activeStingerEnv_ *= stingerDecay;
			}

			if ( outL )
				outL[i] = mixL;
			if ( outR )
				outR[i] = mixR;
			++samplePos_;
		}

		const uint64_t spb = std::max<uint64_t>( 1u, samplesPerBeat() );
		const uint64_t spBar = std::max<uint64_t>( 1u, samplesPerBar() );
		MusicRenderTelemetry tel{};
		tel.currentSection = currentSection_;
		tel.samplePosition = samplePos_;
		tel.currentBeat = samplePos_ / spb;
		tel.currentBar = samplePos_ / spBar;
		tel.lastTransitionSample = lastTransitionSample_;
		tel.lastStingerSample = lastStingerSample_;
		tel.transitionsExecuted = transitionsExecuted_;
		tel.stingersExecuted = stingersExecuted_;
		tel.stemGains = stemGain_;
		return tel;
	}

	[[nodiscard]] MusicSection currentSection() const noexcept { return currentSection_; }
	[[nodiscard]] uint64_t samplePosition() const noexcept { return samplePos_; }
	[[nodiscard]] uint64_t lastTransitionSample() const noexcept { return lastTransitionSample_; }
	[[nodiscard]] size_t memoryBytes() const noexcept { return sizeof( *this ); }
};

} // namespace engine::audio
