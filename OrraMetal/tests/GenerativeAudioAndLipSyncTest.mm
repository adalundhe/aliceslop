// Breadth Tier 3 Lane 4 Verification Suite:
//   - Beat/Bar-Quantized Adaptive Music Engine & Procedural Synth
//   - Real-Time Phoneme / 15-Viseme & FACS Lip-Sync Analyzer + Text Timeline
//   - Physical Acoustic Medium-Transition DSP (Air <-> Water <-> Solid Wall <-> Vacuum)
//
// Proves:
//   0. Strict mirrored JSON config, upward zero-cap overrides, negative controls
//   1. Vertical remix equal-power normalization (sum(g^2) == 1.0) & smooth crossfade
//   2. Horizontal resequencing exact bar boundary firing (0 sample drift), stingers & tail overlap
//   3. Procedural synth (PolyBLEP, ADSR, Karplus-Strong, Cytomic SVF, Percussion) fundamental accuracy
//   4. Lip-sync analyzer discrimination: sil vs aa vs SS vs PP (burst & murmur) + [0,1] FACS + text timeline
//   5. Acoustic medium-transition physics: exact Fresnel T = 4*Z1*Z2/(Z1+Z2)^2 (< 1e-5),
//      underwater 8 kHz >> 200 Hz attenuation + Thorp absorption + bubbles + bone conduction,
//      solid-wall mass law TL ~ 20*log10(m*f), vacuum T == 0, medium-c Doppler shift
//   6. Strictly 0 heap allocations in all real-time DSP callbacks & 0 NaN/Inf outputs

#import <Foundation/Foundation.h>

#include "Engine/Audio/Frontier/GenerativeMusicLipSyncAndMediumAudio.hpp"
#include "Engine/Core/Config.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <new>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {

std::atomic<bool> gTrackAllocs{ false };
std::atomic<uint64_t> gTrackedAllocs{ 0u };

} // namespace

void* operator new( std::size_t sz ) {
	if ( gTrackAllocs.load( std::memory_order_relaxed ) ) {
		gTrackedAllocs.fetch_add( 1u, std::memory_order_relaxed );
	}
	if ( void* p = std::malloc( sz ? sz : 1u ) ) {
		return p;
	}
	throw std::bad_alloc();
}

void operator delete( void* p ) noexcept {
	std::free( p );
}

void operator delete( void* p, std::size_t ) noexcept {
	std::free( p );
}

void* operator new( std::size_t sz, std::align_val_t al ) {
	if ( gTrackAllocs.load( std::memory_order_relaxed ) ) {
		gTrackedAllocs.fetch_add( 1u, std::memory_order_relaxed );
	}
	const std::size_t align = std::max( std::size_t( al ), sizeof( void* ) );
	void* p = nullptr;
	if ( posix_memalign( &p, align, sz ? sz : 1u ) == 0 && p ) {
		return p;
	}
	throw std::bad_alloc();
}

void operator delete( void* p, std::align_val_t ) noexcept {
	std::free( p );
}

void operator delete( void* p, std::size_t, std::align_val_t ) noexcept {
	std::free( p );
}

namespace {

using namespace engine::audio::frontier;
using namespace engine::core;

void need( bool ok, std::string_view msg ) {
	if ( !ok ) {
		throw std::runtime_error( std::string( "GenerativeAudioAndLipSyncTest FAILED: " ) +
								  std::string( msg ) );
	}
}

uint64_t measureRtAllocs( auto&& fn ) {
	gTrackedAllocs.store( 0u, std::memory_order_seq_cst );
	gTrackAllocs.store( true, std::memory_order_seq_cst );
	fn();
	gTrackAllocs.store( false, std::memory_order_seq_cst );
	return gTrackedAllocs.load( std::memory_order_seq_cst );
}

void assertAllFinite( std::span<const float> buf, std::string_view label ) {
	for ( size_t i = 0u; i < buf.size(); ++i ) {
		if ( !std::isfinite( buf[i] ) ) {
			throw std::runtime_error( std::string( "Non-finite sample in " ) + std::string( label ) +
									  " at index " + std::to_string( i ) );
		}
	}
}

float computeRms( std::span<const float> buf ) {
	if ( buf.empty() )
		return 0.0f;
	double sumSq = 0.0;
	for ( float x : buf )
		sumSq += double( x ) * double( x );
	return float( std::sqrt( sumSq / double( buf.size() ) ) );
}

// Independent DFT peak-frequency oracle (used to verify synth & Doppler fundamentals).
double detectDominantFrequencyHz( std::span<const float> buf, double sampleRateHz, double fMinHz, double fMaxHz,
								  double stepHz ) {
	double bestFreq = fMinHz;
	double bestPow = -1.0;
	const size_t n = buf.size();
	for ( double f = fMinHz; f <= fMaxHz + 1.0e-9; f += stepHz ) {
		double re = 0.0;
		double im = 0.0;
		const double w = kGenAudioTwoPiD * f / sampleRateHz;
		for ( size_t k = 0u; k < n; ++k ) {
			const double win = 0.5 * ( 1.0 - std::cos( kGenAudioTwoPiD * double( k ) / double( n - 1u ) ) );
			const double s = double( buf[k] ) * win;
			re += s * std::cos( w * double( k ) );
			im += s * std::sin( w * double( k ) );
		}
		const double p = re * re + im * im;
		if ( p > bestPow ) {
			bestPow = p;
			bestFreq = f;
		}
	}
	return bestFreq;
}

void assertFacsWeightsValid01( const FacsLipSyncWeights& f, std::string_view label ) {
	const float vals[] = {
		f.jawDrop,		 f.mouthStretch, f.lipsPart,	   f.lipFunnel,		f.lipPucker,	 f.lipStretch,
		f.lipCornerPull, f.lipPress,	 f.lipTighten,	   f.lipSuck,		f.upperLipRaise, f.lowerLipDepress,
		f.chinRaise,	 f.tongueTipUp,	 f.tongueBodyHigh, f.tongueRetract, f.lipProtrusion, f.bilabialSeal,
	};
	for ( size_t i = 0u; i < std::size( vals ); ++i ) {
		need( std::isfinite( vals[i] ) && vals[i] >= 0.0f && vals[i] <= 1.0f,
			  std::string( "FACS weight out of [0,1] in " ) + std::string( label ) );
	}
}

void assertVisemesValid01( const VisemeWeights& v, std::string_view label ) {
	for ( uint32_t k = 0u; k < kOculusVisemeCount; ++k ) {
		need( std::isfinite( v.weights[k] ) && v.weights[k] >= 0.0f && v.weights[k] <= 1.0f,
			  std::string( "Viseme weight out of [0,1] in " ) + std::string( label ) );
	}
	need( std::isfinite( v.dominantWeight ) && v.dominantWeight >= 0.0f && v.dominantWeight <= 1.0f,
		  std::string( "Dominant viseme weight invalid in " ) + std::string( label ) );
	need( std::isfinite( v.speechConfidence01 ) && v.speechConfidence01 >= 0.0f && v.speechConfidence01 <= 1.0f,
		  std::string( "Speech confidence invalid in " ) + std::string( label ) );
}

// ============================================================================
// Suite 0: Strict Mirrored Config, Upward Overrides & Negative Controls
// ============================================================================

void testMirroredConfigAndNegativeOverrides( GenerativeMusicLipSyncAndMediumAudioConfig& outCfg ) {
	ConfigRegistry reg;
	auto res = GenerativeMusicLipSyncAndMediumAudioConfig::loadDefaultConfig( reg );
	need( bool( res ), "Failed loading generative_music_lip_sync_and_medium_audio_config.json: " +
						   ( res ? std::string{} : res.error().format() ) );
	outCfg = *res.value();
	need( outCfg.sampleRateHz == 48000u && outCfg.maxBlockSize == 512u && outCfg.defaultBeatsPerBar == 4u &&
			  std::fabs( outCfg.defaultBpm - 120.0f ) < 1.0e-4f &&
			  std::fabs( outCfg.waterSpeedOfSoundMps - 1480.0f ) < 1.0e-4f,
		  "Unexpected default config values" );

	// Upward zero-cap overrides via ConfigRegistry programmatic overlay.
	{
		ConfigRegistry ovReg;
		ovReg.setEngineOverrideJson(
			"Audio/Frontier/GenerativeMusicLipSyncAndMediumAudio",
			R"({"sample_rate_hz":96000,"max_block_size":2048,"music_command_queue_capacity":512,"lipsync_max_timeline_cues":2048,"max_doppler_delay_ms":400.0})" );
		auto ov = GenerativeMusicLipSyncAndMediumAudioConfig::loadDefaultConfig( ovReg );
		need( bool( ov ), "Upward override failed: " + ( ov ? std::string{} : ov.error().format() ) );
		need( ov.value()->sampleRateHz == 96000u && ov.value()->maxBlockSize == 2048u &&
				  ov.value()->musicCommandQueueCapacity == 512u &&
				  ov.value()->lipsyncMaxTimelineCues == 2048u && ov.value()->maxDopplerDelayMs >= 399.9f,
			  "Upward overrides did not propagate cleanly" );
	}

	// Negative Controls: every malformed override MUST fail loudly with exact typed ConfigErrorCode.
	{
		ConfigRegistry negReg;

		// 1. Unknown key rejected by finishStrict()
		negReg.setEngineOverrideJson( "Audio/Frontier/GenerativeMusicLipSyncAndMediumAudio",
									  R"({"nonexistent_audio_knob":42})" );
		auto badUnknown = GenerativeMusicLipSyncAndMediumAudioConfig::loadDefaultConfig( negReg );
		need( !badUnknown && badUnknown.error().code == ConfigErrorCode::UnknownKey,
			  "Unknown key override was not rejected with UnknownKey" );

		// 2. Schema version mismatch rejected
		ConfigRegistry negSchema;
		negSchema.setEngineOverrideJson( "Audio/Frontier/GenerativeMusicLipSyncAndMediumAudio",
										 R"({"schema_version":99})" );
		auto badSchema = GenerativeMusicLipSyncAndMediumAudioConfig::loadDefaultConfig( negSchema );
		need( !badSchema && badSchema.error().code == ConfigErrorCode::SchemaVersionMismatch,
			  "Schema version mismatch was not rejected" );

		// 3. Missing required key rejected
		auto badMissing = reg.loadFromMemory<GenerativeMusicLipSyncAndMediumAudioConfig>(
			"Test/MissingKeys", R"({"schema_version":1,"sample_rate_hz":48000})" );
		need( !badMissing && badMissing.error().code == ConfigErrorCode::MissingRequiredKey,
			  "Missing required key was not rejected" );

		// 4. Non-power-of-two command queue capacity rejected
		ConfigRegistry negPow2;
		negPow2.setEngineOverrideJson( "Audio/Frontier/GenerativeMusicLipSyncAndMediumAudio",
									   R"({"music_command_queue_capacity":60})" );
		auto badPow2 = GenerativeMusicLipSyncAndMediumAudioConfig::loadDefaultConfig( negPow2 );
		need( !badPow2 && badPow2.error().code == ConfigErrorCode::RangeViolation,
			  "Non-power-of-two music_command_queue_capacity was not rejected" );

		// 5. Cross-field violation: lipsync_viseme_attack_ms > lipsync_viseme_release_ms
		ConfigRegistry negAtkRel;
		negAtkRel.setEngineOverrideJson(
			"Audio/Frontier/GenerativeMusicLipSyncAndMediumAudio",
			R"({"lipsync_viseme_attack_ms":120.0,"lipsync_viseme_release_ms":30.0})" );
		auto badAtkRel = GenerativeMusicLipSyncAndMediumAudioConfig::loadDefaultConfig( negAtkRel );
		need( !badAtkRel && badAtkRel.error().code == ConfigErrorCode::RangeViolation,
			  "Invalid attack > release was not rejected" );

		// 6. Out-of-range BPM rejected
		ConfigRegistry negBpm;
		negBpm.setEngineOverrideJson( "Audio/Frontier/GenerativeMusicLipSyncAndMediumAudio",
									  R"({"default_bpm":999.0})" );
		auto badBpm = GenerativeMusicLipSyncAndMediumAudioConfig::loadDefaultConfig( negBpm );
		need( !badBpm && badBpm.error().code == ConfigErrorCode::RangeViolation,
			  "Out-of-range default_bpm was not rejected" );
	}

	std::printf( "[PASS] Suite 0: Mirrored config, upward overrides & 6 negative controls verified.\n" );
}

// ============================================================================
// Suite 1: Beat/Bar-Quantized Adaptive Music Engine & Procedural Synth
// ============================================================================

void testAdaptiveMusicAndProceduralSynth( const GenerativeMusicLipSyncAndMediumAudioConfig& cfg ) {
	// 1A. Standalone Procedural Synth fundamental frequency & filter verification.
	{
		const float sr = float( cfg.sampleRateHz );
		const double targetHz = 440.0;
		const size_t n = 4096u;
		std::vector<float> wave( n, 0.0f );

		for ( SynthWaveform wf :
			  { SynthWaveform::Sine, SynthWaveform::Saw, SynthWaveform::Square, SynthWaveform::Triangle } ) {
			PolyBlepOscillator osc;
			for ( size_t i = 0u; i < n; ++i )
				wave[i] = osc.processSample( float( targetHz ), sr, wf, 0.5f );
			assertAllFinite( wave, "PolyBlepOscillator" );
			const double detHz = detectDominantFrequencyHz( wave, double( sr ), 420.0, 460.0, 0.25 );
			need( std::fabs( detHz - targetHz ) <= 1.5,
				  "PolyBLEP fundamental mismatch: detected " + std::to_string( detHz ) + " Hz" );
		}

		// Karplus-Strong plucked string pitch accuracy at 440 Hz and 220 Hz.
		KarplusStrongVoice ks;
		ks.prepare( cfg.sampleRateHz, cfg.karplusMinFreqHz );
		for ( double pluckHz : { 440.0, 220.0 } ) {
			ks.pluck( float( pluckHz ), 0.9f, 0.997f, 0.72f, 2026u );
			std::vector<float> ksBuf( 8192u, 0.0f );
			for ( size_t i = 0u; i < ksBuf.size(); ++i )
				ksBuf[i] = ks.processSample();
			assertAllFinite( ksBuf, "KarplusStrongVoice" );
			need( computeRms( ksBuf ) > 0.02f, "Karplus-Strong produced near-silent waveform" );
			const auto steady = std::span<const float>( ksBuf ).subspan( 2048u, 4096u );
			const double detHz =
				detectDominantFrequencyHz( steady, double( sr ), pluckHz - 15.0, pluckHz + 15.0, 0.25 );
			need( std::fabs( detHz - pluckHz ) <= 2.0, "Karplus-Strong fundamental mismatch at " +
														   std::to_string( pluckHz ) + " Hz: got " +
														   std::to_string( detHz ) + " Hz" );
		}

		// ADSR Envelope + Cytomic SVF frequency selectivity + Percussion voice.
		AdsrEnvelope env;
		env.trigger( 1.0f, 0.01f, 0.05f, 0.5f, 0.04f );
		float maxEnv = 0.0f;
		for ( int i = 0; i < 4800; ++i ) {
			if ( i == 3000 )
				env.release();
			maxEnv = std::max( maxEnv, env.processSample( sr ) );
		}
		need( maxEnv >= 0.99f && env.level() < 0.05f, "ADSR envelope attack/release shape failed" );

		CytomicSvf lpSvf;
		lpSvf.setParams( 600.0f, 0.7071f, sr );
		std::vector<float> lowOut( 2048u, 0.0f ), highOut( 2048u, 0.0f );
		for ( size_t i = 0u; i < lowOut.size(); ++i )
			lowOut[i] = lpSvf.processSample( std::sin( kGenAudioTwoPi * 200.0f * float( i ) / sr ),
											 SvfFilterMode::LowPass );
		lpSvf.reset();
		for ( size_t i = 0u; i < highOut.size(); ++i )
			highOut[i] = lpSvf.processSample( std::sin( kGenAudioTwoPi * 8000.0f * float( i ) / sr ),
											  SvfFilterMode::LowPass );
		const float lp200 = computeRms( std::span<const float>( lowOut ).subspan( 1024u ) );
		const float lp8k = computeRms( std::span<const float>( highOut ).subspan( 1024u ) );
		need( lp200 > lp8k * 20.0f, "Cytomic SVF low-pass failed to strongly attenuate 8 kHz vs 200 Hz" );

		ProceduralPercussionVoice kick;
		kick.trigger( PercussionVoiceKind::Kick, 1.0f, 77u, sr );
		std::vector<float> kickBuf( 2048u, 0.0f );
		for ( size_t i = 0u; i < kickBuf.size(); ++i )
			kickBuf[i] = kick.processSample( sr );
		assertAllFinite( kickBuf, "ProceduralPercussionVoice" );
		need( computeRms( kickBuf ) > 0.05f, "Kick percussion voice produced near-silent output" );
	}

	// 1B. Vertical Remix equal-power gain normalization across all 5 stems + smooth slew.
	AdaptiveGenerativeMusicEngine music;
	music.prepare( cfg );
	std::vector<float> outL( 256u, 0.0f ), outR( 256u, 0.0f );

	const std::array<float, 5> canonicalTiers = { 0.0f, 0.25f, 0.50f, 0.75f, 1.0f };
	for ( uint32_t tier = 0u; tier < 5u; ++tier ) {
		need( music.enqueueIntensity( canonicalTiers[tier] ), "Failed to enqueue intensity" );
		// Render 1.5 seconds in 256-sample blocks to observe both mid-crossfade AND settled state.
		for ( uint32_t b = 0u; b < 280u; ++b ) {
			music.processBlock( outL.data(), outR.data(), 256u );
			const auto& v = music.verticalRemixState();
			double sumSq = 0.0;
			for ( uint32_t k = 0u; k < kVerticalRemixStemCount; ++k ) {
				need( std::isfinite( v.stemCurrentGains[k] ) && v.stemCurrentGains[k] >= 0.0f &&
						  v.stemCurrentGains[k] <= 1.0001f,
					  "Stem gain out of [0,1]" );
				sumSq += double( v.stemCurrentGains[k] ) * double( v.stemCurrentGains[k] );
			}
			need( std::fabs( sumSq - 1.0 ) < 1.0e-4,
				  "Vertical remix equal-power sum(g^2) violated: " + std::to_string( sumSq ) );
		}
		const auto& settled = music.verticalRemixState();
		need( settled.stemCurrentGains[tier] > 0.95f,
			  "Canonical stem did not dominate at tier " + std::to_string( tier ) );
	}

	// Verify mid-point equal-power blend at intensity = 0.375 (50/50 Exploration + Tension).
	need( music.enqueueIntensity( 0.375f ), "Failed to enqueue midpoint intensity" );
	for ( uint32_t b = 0u; b < 300u; ++b )
		music.processBlock( outL.data(), outR.data(), 256u );
	{
		const auto& v = music.verticalRemixState();
		need( std::fabs( v.stemCurrentGains[1] - 0.70710678f ) < 0.03f &&
				  std::fabs( v.stemCurrentGains[2] - 0.70710678f ) < 0.03f &&
				  std::fabs( v.sumSquaredGain - 1.0f ) < 1.0e-4f,
			  "Midpoint equal-power stem blend failed (~0.707 / 0.707 expected)" );
	}

	// 1C. Horizontal Resequencing exact bar boundary (0 sample drift), stingers & tail overlap.
	music.reset( GenerativeMusicSectionId::Ambient, 0.50f );
	// At 48000 Hz, 120 BPM, 4/4: 1 beat = 24000 samples, 1 bar = 96000 samples.
	// Use non-power-of-two block size 300 so bar boundary 96000 is tested with misaligned chunks as well!
	std::vector<float> blkL( 300u, 0.0f ), blkR( 300u, 0.0f );
	double musicEnergySum = 0.0;
	for ( uint32_t i = 0u; i < 67u; ++i ) {
		music.processBlock( blkL.data(), blkR.data(), 300u ); // reaches sample 20100
		assertAllFinite( blkL, "Music pre-transition L" );
		assertAllFinite( blkR, "Music pre-transition R" );
		musicEnergySum += double( computeRms( blkL ) );
	}
	need( musicEnergySum > 0.5, "AdaptiveGenerativeMusicEngine produced silent output" );
	need( music.clockState().samplePosition == 20100u && music.clockState().barIndex == 0u,
		  "Unexpected musical clock position before transition" );

	// Schedule Combat transition quantized to NextBar with stinger!
	need(
		music.enqueueSectionTransition( GenerativeMusicSectionId::Combat, MusicalQuantizeGrid::NextBar, true ),
		"Failed to enqueue horizontal section transition" );

	// Render with 317-sample prime-sized blocks so sample 96000 lands strictly MID-BLOCK!
	std::vector<float> primeL( 317u, 0.0f ), primeR( 317u, 0.0f );
	bool observedTailOverlap = false;
	bool observedStinger = false;
	while ( music.clockState().samplePosition < 105000u ) {
		music.processBlock( primeL.data(), primeR.data(), 317u );
		assertAllFinite( primeL, "Music transition L" );
		assertAllFinite( primeR, "Music transition R" );
		if ( music.clockState().samplePosition > 96000u && music.clockState().samplePosition < 100000u ) {
			const auto& h = music.horizontalTelemetry();
			if ( h.tailOverlapActive != 0u && h.tailRemainingSamples > 0u )
				observedTailOverlap = true;
			if ( h.stingerActive != 0u )
				observedStinger = true;
		}
	}

	const auto& hTel = music.horizontalTelemetry();
	need( hTel.activeSection == GenerativeMusicSectionId::Combat,
		  "Horizontal transition did not switch to Combat" );
	need( hTel.lastTransitionSample == 96000u, "Horizontal transition fired at sample " +
												   std::to_string( hTel.lastTransitionSample ) +
												   " instead of exact bar boundary 96000" );
	need( hTel.lastTransitionDriftSamples == 0,
		  "Horizontal transition drift != 0: " + std::to_string( hTel.lastTransitionDriftSamples ) );
	need( hTel.stingerTriggerSample == 96000u && hTel.stingersTriggered == 1u && observedStinger,
		  "Transition stinger did not fire on exact bar boundary" );
	need( observedTailOverlap, "Horizontal transition tail overlap was not active after section handoff" );

	// Verify tail overlap completes cleanly after horizontalTailOverlapMs (600 ms = 28800 samples).
	while ( music.clockState().samplePosition < 130000u ) {
		music.processBlock( primeL.data(), primeR.data(), 317u );
	}
	need( music.horizontalTelemetry().tailOverlapActive == 0u &&
			  music.horizontalTelemetry().tailRemainingSamples == 0u,
		  "Tail overlap did not complete after horizontalTailOverlapMs" );

	// 1D. Verify ZERO heap allocations in lock-free command enqueue + audio render callback!
	const uint64_t musicAllocs = measureRtAllocs( [&]() {
		(void)music.enqueueIntensity( 0.85f );
		(void)music.enqueueSectionTransition( GenerativeMusicSectionId::Boss, MusicalQuantizeGrid::NextBar,
											  true );
		(void)music.enqueueStinger( 2u, MusicalQuantizeGrid::NextBeat, 0.8f );
		for ( uint32_t b = 0u; b < 48u; ++b )
			music.processBlock( outL.data(), outR.data(), 256u );
	} );
	need( musicAllocs == 0u, "Music DSP callback allocated heap memory: " + std::to_string( musicAllocs ) );

	std::printf( "[PASS] Suite 1: Music vertical sum(g^2)=%.6f, horizontal bar=%llu drift=%lld samples, "
				 "stingers=%u, RT allocs=%llu.\n",
				 music.verticalRemixState().sumSquaredGain,
				 static_cast<unsigned long long>( hTel.lastTransitionSample ),
				 static_cast<long long>( hTel.lastTransitionDriftSamples ), hTel.stingersTriggered,
				 static_cast<unsigned long long>( musicAllocs ) );
}

// ============================================================================
// Suite 2: Real-Time Phoneme / 15-Viseme & FACS Lip-Sync Analyzer + Timeline
// ============================================================================

std::vector<float> makeResonatedSignal( std::span<const float> exc, float fcHz, float bwHz, float sr ) {
	const float r = std::exp( -kGenAudioPi * bwHz / sr );
	const float a1 = -2.0f * r * std::cos( kGenAudioTwoPi * fcHz / sr );
	const float a2 = r * r;
	const float b0 = 1.0f - r;
	float y1 = 0.0f, y2 = 0.0f;
	std::vector<float> out( exc.size(), 0.0f );
	for ( size_t i = 0u; i < exc.size(); ++i ) {
		const float y = b0 * exc[i] - a1 * y1 - a2 * y2;
		y2 = y1;
		y1 = y;
		out[i] = y;
	}
	return out;
}

std::vector<float> synthOpenVowelAA( size_t nSamples, float sr ) {
	std::vector<float> exc( nSamples, 0.0f );
	double phase = 0.0;
	for ( size_t i = 0u; i < nSamples; ++i ) {
		exc[i] = ( phase < 0.04 ) ? 1.0f : -0.04f;
		phase += 140.0 / double( sr );
		if ( phase >= 1.0 )
			phase -= 1.0;
	}
	// Peterson & Barney /a/ formants: F1=730 Hz, F2=1090 Hz, F3=2440 Hz.
	auto r1 = makeResonatedSignal( exc, 730.0f, 90.0f, sr );
	auto r2 = makeResonatedSignal( exc, 1090.0f, 110.0f, sr );
	auto r3 = makeResonatedSignal( exc, 2440.0f, 150.0f, sr );
	std::vector<float> out( nSamples, 0.0f );
	float peak = 1.0e-6f;
	for ( size_t i = 0u; i < nSamples; ++i ) {
		out[i] = r1[i] + 0.70f * r2[i] + 0.25f * r3[i];
		peak = std::max( peak, std::fabs( out[i] ) );
	}
	for ( float& s : out )
		s = 0.45f * s / peak;
	return out;
}

std::vector<float> synthSibilantSS( size_t nSamples, float sr ) {
	CytomicSvf hp;
	hp.setParams( 5200.0f, 0.7071f, sr );
	uint32_t rng = 0x12345678u;
	std::vector<float> out( nSamples, 0.0f );
	for ( size_t i = 0u; i < nSamples; ++i ) {
		const float n = gen_audio_detail::whiteNoiseBipolar( rng );
		out[i] = 0.35f * hp.processSample( n, SvfFilterMode::HighPass );
	}
	return out;
}

std::vector<float> synthBilabialBurstPP( size_t nSamples, float sr ) {
	uint32_t rng = 0x77771111u;
	std::vector<float> out( nSamples, 0.0f );
	for ( size_t i = 0u; i < nSamples; ++i ) {
		const float t = float( i ) / sr;
		const float env = std::exp( -t / 0.004f );
		const float burst = std::sin( kGenAudioTwoPi * 380.0f * t ) +
							0.35f * std::sin( kGenAudioTwoPi * 760.0f * t ) +
							0.15f * gen_audio_detail::whiteNoiseBipolar( rng );
		out[i] = 0.60f * env * burst;
	}
	return out;
}

std::vector<float> synthBilabialMurmurPP( size_t nSamples, float sr ) {
	std::vector<float> out( nSamples, 0.0f );
	for ( size_t i = 0u; i < nSamples; ++i ) {
		const float t = float( i ) / sr;
		out[i] = 0.22f *
				 ( std::sin( kGenAudioTwoPi * 180.0f * t ) + 0.20f * std::sin( kGenAudioTwoPi * 360.0f * t ) );
	}
	return out;
}

void testLipSyncAndFacs( const GenerativeMusicLipSyncAndMediumAudioConfig& cfg ) {
	const float sr = float( cfg.sampleRateHz );
	const size_t frameLen = 512u;
	RealTimeLipSyncAnalyzer analyzer;
	analyzer.prepare( cfg );

	VisemeWeights vis{};
	FacsLipSyncWeights facs{};

	// 2A. Silence -> sil dominates, FACS mouth neutral.
	std::vector<float> silence( frameLen, 0.0f );
	for ( int k = 0; k < 6; ++k )
		analyzer.analyzeFrame( silence, vis, facs );
	assertVisemesValid01( vis, "silence" );
	assertFacsWeightsValid01( facs, "silence" );
	need( vis.dominantViseme == VisemeId::sil && vis.weights[uint32_t( VisemeId::sil )] > 0.95f &&
			  facs.jawDrop < 0.01f && facs.bilabialSeal < 0.01f,
		  "Silence did not classify as sil with neutral FACS" );

	// 2B. Open vowel /a/ -> aa dominates, high jawDrop.
	analyzer.reset();
	auto vowelAA = synthOpenVowelAA( frameLen * 10u, sr );
	for ( size_t k = 2u; k < 10u; ++k )
		analyzer.analyzeFrame( std::span<const float>( vowelAA ).subspan( k * frameLen, frameLen ), vis, facs );
	assertVisemesValid01( vis, "aa" );
	assertFacsWeightsValid01( facs, "aa" );
	const float aaWeight = vis.weights[uint32_t( VisemeId::aa )];
	const float aaJaw = facs.jawDrop;
	need( vis.dominantViseme == VisemeId::aa && aaWeight > 0.65f && aaJaw > 0.55f && facs.lipsPart > 0.50f,
		  "Open vowel /a/ failed classification: aa=" + std::to_string( aaWeight ) +
			  ", jawDrop=" + std::to_string( aaJaw ) );

	// 2C. Sibilant /s/ -> SS dominates, elevated lipStretch & low jawDrop.
	analyzer.reset();
	auto sibSS = synthSibilantSS( frameLen * 8u, sr );
	for ( size_t k = 0u; k < 8u; ++k )
		analyzer.analyzeFrame( std::span<const float>( sibSS ).subspan( k * frameLen, frameLen ), vis, facs );
	assertVisemesValid01( vis, "SS" );
	assertFacsWeightsValid01( facs, "SS" );
	const float ssWeight = vis.weights[uint32_t( VisemeId::SS )];
	const float ssStretch = facs.lipStretch;
	need( vis.dominantViseme == VisemeId::SS && ssWeight > 0.65f && ssStretch > 0.35f && facs.jawDrop < 0.25f,
		  "Sibilant /s/ failed classification: SS=" + std::to_string( ssWeight ) +
			  ", lipStretch=" + std::to_string( ssStretch ) );

	// 2D. Bilabial stop /p/ burst after silence closure -> PP dominates on release onset!
	analyzer.reset();
	for ( int k = 0; k < 4; ++k )
		analyzer.analyzeFrame( silence, vis, facs );
	auto burstPP = synthBilabialBurstPP( frameLen, sr );
	analyzer.analyzeFrame( burstPP, vis, facs );
	assertVisemesValid01( vis, "PP_burst" );
	assertFacsWeightsValid01( facs, "PP_burst" );
	const float ppBurstWeight = vis.weights[uint32_t( VisemeId::PP )];
	const float ppBurstSeal = facs.bilabialSeal;
	need( vis.dominantViseme == VisemeId::PP && ppBurstWeight > 0.45f && ppBurstSeal > 0.40f &&
			  facs.lipPress > 0.35f && facs.jawDrop < 0.20f,
		  "Bilabial plosive burst failed classification: PP=" + std::to_string( ppBurstWeight ) +
			  ", seal=" + std::to_string( ppBurstSeal ) );

	// 2E. Bilabial closure /m/ voice-bar murmur -> PP dominates cleanly with sealed lips!
	analyzer.reset();
	auto murmurPP = synthBilabialMurmurPP( frameLen * 8u, sr );
	for ( size_t k = 0u; k < 8u; ++k )
		analyzer.analyzeFrame( std::span<const float>( murmurPP ).subspan( k * frameLen, frameLen ), vis,
							   facs );
	assertVisemesValid01( vis, "PP_murmur" );
	assertFacsWeightsValid01( facs, "PP_murmur" );
	need( vis.dominantViseme == VisemeId::PP && vis.weights[uint32_t( VisemeId::PP )] > 0.70f &&
			  facs.bilabialSeal > 0.65f && facs.jawDrop < 0.10f,
		  "Bilabial murmur failed classification" );

	// 2F. Non-finite PCM input sanitization (NaN/Inf in buffer produces 0 NaN/Inf out).
	std::vector<float> badPcm( frameLen, std::numeric_limits<float>::quiet_NaN() );
	badPcm[0] = std::numeric_limits<float>::infinity();
	analyzer.analyzeFrame( badPcm, vis, facs );
	assertVisemesValid01( vis, "NaN_input" );
	assertFacsWeightsValid01( facs, "NaN_input" );

	// 2G. Text-to-viseme timed cue timeline (zero-alloc into pre-allocated buffer).
	const uint32_t cueCount = analyzer.buildTextTimeline( "Path smooth open.", 0.10f, 12.0f );
	need( cueCount >= 10u, "Text-to-viseme timeline emitted too few cues" );
	// Before timeline starts -> silence.
	analyzer.evaluateTimeline( 0.0f, vis, facs );
	need( vis.dominantViseme == VisemeId::sil, "Timeline before start time must be sil" );
	// At first cue ('P') -> PP dominates!
	const auto firstCue = analyzer.timeline().cues()[0];
	need( firstCue.viseme == VisemeId::PP, "Expected first cue of 'Path' to be PP" );
	analyzer.evaluateTimeline( firstCue.startTimeSec + 0.5f * firstCue.durationSec, vis, facs );
	assertVisemesValid01( vis, "timeline_PP" );
	assertFacsWeightsValid01( facs, "timeline_PP" );
	need( vis.weights[uint32_t( VisemeId::PP )] > 0.5f && facs.bilabialSeal > 0.4f,
		  "Timeline evaluation at 'P' did not yield strong PP/bilabialSeal" );
	// After timeline ends -> silence.
	analyzer.evaluateTimeline( 10.0f, vis, facs );
	need( vis.dominantViseme == VisemeId::sil, "Timeline after end time must return to sil" );

	// 2H. Strictly 0 heap allocations in lip-sync analysis & timeline evaluation!
	const uint64_t lipAllocs = measureRtAllocs( [&]() {
		for ( int i = 0; i < 16; ++i )
			analyzer.analyzeFrame( std::span<const float>( vowelAA ).subspan( 0u, frameLen ), vis, facs );
		(void)analyzer.buildTextTimeline( "Speak clearly now!", 0.0f, 12.0f );
		for ( int i = 0; i < 32; ++i )
			analyzer.evaluateTimeline( float( i ) * 0.05f, vis, facs );
	} );
	need( lipAllocs == 0u,
		  "Lip-sync analyzer / timeline allocated heap memory: " + std::to_string( lipAllocs ) );

	std::printf( "[PASS] Suite 2: Lip-sync aa=%.3f (jaw=%.2f), SS=%.3f (stretch=%.2f), PP_burst=%.3f "
				 "(seal=%.2f), cues=%u, RT allocs=%llu.\n",
				 aaWeight, aaJaw, ssWeight, ssStretch, ppBurstWeight, ppBurstSeal, cueCount,
				 static_cast<unsigned long long>( lipAllocs ) );
}

// ============================================================================
// Suite 3: Physical Acoustic Medium-Transition DSP (Air/Water/Solid/Vacuum)
// ============================================================================

void testAcousticMediumTransitionDsp( const GenerativeMusicLipSyncAndMediumAudioConfig& cfg ) {
	const float sr = float( cfg.sampleRateHz );
	AcousticMediumTransitionDsp dsp;
	dsp.prepare( cfg );

	const auto air = dsp.makeDefaultAir();
	const auto water = dsp.makeDefaultWater();
	const auto vacuum = AcousticMediumProperties::vacuum();

	// 3A. Exact Fresnel Acoustic Impedance Transmission T = 4*Z1*Z2 / (Z1+Z2)^2 (< 1e-5 error!).
	{
		MediumTransitionParams airToWater{};
		airToWater.sourceMedium = air;
		airToWater.listenerMedium = water;
		airToWater.propagationDistanceM = 0.0f;
		airToWater.submersionDepth01 = 1.0f;

		const auto tel = dsp.evaluateTransition( airToWater );
		const double z1 = double( air.acousticImpedanceRayl );
		const double z2 = double( water.acousticImpedanceRayl );
		const double exactT = ( 4.0 * z1 * z2 ) / ( ( z1 + z2 ) * ( z1 + z2 ) );
		const double fresnelErr = std::fabs( tel.energyTransmissionCoeff - exactT );
		need( fresnelErr < 1.0e-5, "Air->Water Fresnel error >= 1e-5: got " +
									   std::to_string( tel.energyTransmissionCoeff ) + " vs exact " +
									   std::to_string( exactT ) );
		need( tel.energyTransmissionCoeff > 0.0008 && tel.energyTransmissionCoeff < 0.0015,
			  "Air->Water Fresnel transmission should be ~0.11%" );

		// Live audio 200 Hz sine across Air->Water matches sqrt(T_exact)!
		const size_t n = 4800u;
		std::vector<float> in200( n, 0.0f ), out200( n, 0.0f );
		for ( size_t i = 0u; i < n; ++i )
			in200[i] = std::sin( kGenAudioTwoPi * 200.0f * float( i ) / sr );
		dsp.reset();
		dsp.processBlock( in200.data(), out200.data(), uint32_t( n ), airToWater );
		assertAllFinite( out200, "AirToWater 200Hz" );
		const float inRms = computeRms( std::span<const float>( in200 ).subspan( n / 2u ) );
		const float outRms = computeRms( std::span<const float>( out200 ).subspan( n / 2u ) );
		const double measuredGain = double( outRms ) / double( inRms );
		const double expectedGain = std::sqrt( exactT );
		need( std::fabs( measuredGain - expectedGain ) / expectedGain < 0.03,
			  "Air->Water live 200 Hz amplitude gain mismatch: got " + std::to_string( measuredGain ) +
				  " vs expected " + std::to_string( expectedGain ) );

		// Underwater-to-underwater carries far with T == 1.0 and c == 1480 m/s!
		MediumTransitionParams waterToWater{};
		waterToWater.sourceMedium = water;
		waterToWater.listenerMedium = water;
		waterToWater.propagationDistanceM = 50.0f;
		waterToWater.submersionDepth01 = 1.0f;
		const auto wwTel = dsp.evaluateTransition( waterToWater );
		need( std::fabs( wwTel.energyTransmissionCoeff - 1.0 ) < 1.0e-6 &&
				  std::fabs( wwTel.sourceSpeedOfSoundMps - 1480.0f ) < 1.0e-3f &&
				  std::fabs( wwTel.listenerSpeedOfSoundMps - 1480.0f ) < 1.0e-3f,
			  "Water->Water Fresnel / c=1480 m/s invariant failed" );
		need( wwTel.absorptionDbAt8kHz > wwTel.absorptionDbAt1kHz &&
				  wwTel.absorptionDbAt1kHz > wwTel.absorptionDbAt200Hz,
			  "Thorp underwater absorption must increase monotonically with frequency" );

		// 3B. Underwater low-pass attenuates 8 kHz >> 200 Hz!
		std::vector<float> in8k( n, 0.0f ), outWw200( n, 0.0f ), outWw8k( n, 0.0f );
		for ( size_t i = 0u; i < n; ++i )
			in8k[i] = std::sin( kGenAudioTwoPi * 8000.0f * float( i ) / sr );
		dsp.reset();
		dsp.processBlock( in200.data(), outWw200.data(), uint32_t( n ), waterToWater );
		dsp.reset();
		dsp.processBlock( in8k.data(), outWw8k.data(), uint32_t( n ), waterToWater );
		assertAllFinite( outWw200, "WaterToWater 200Hz" );
		assertAllFinite( outWw8k, "WaterToWater 8kHz" );
		const float rms200 = computeRms( std::span<const float>( outWw200 ).subspan( n / 2u ) );
		const float rms8k = computeRms( std::span<const float>( outWw8k ).subspan( n / 2u ) );
		const float attenDeltaDb =
			20.0f * std::log10( std::max( 1.0e-9f, rms200 ) / std::max( 1.0e-9f, rms8k ) );
		need( rms200 > 0.65f && attenDeltaDb > 40.0f,
			  "Underwater submersion LPF failed to attenuate 8 kHz >> 200 Hz (delta=" +
				  std::to_string( attenDeltaDb ) + " dB)" );

		// Bubble modulation + bone-conduction voice filter underwater.
		MediumTransitionParams boneAndBubbles = airToWater;
		boneAndBubbles.bubbleModDepth01 = 0.6f;
		boneAndBubbles.boneConductionMix01 = 0.55f;
		std::vector<float> in360( n, 0.0f ), outBone( n, 0.0f ), outNoBone( n, 0.0f );
		for ( size_t i = 0u; i < n; ++i )
			in360[i] = std::sin( kGenAudioTwoPi * 360.0f * float( i ) / sr );
		dsp.reset();
		dsp.processBlock( in360.data(), outNoBone.data(), uint32_t( n ), airToWater );
		dsp.reset();
		dsp.processBlock( in360.data(), outBone.data(), uint32_t( n ), boneAndBubbles );
		assertAllFinite( outBone, "BoneConduction + Bubbles" );
		need( computeRms( std::span<const float>( outBone ).subspan( n / 2u ) ) >
				  computeRms( std::span<const float>( outNoBone ).subspan( n / 2u ) ) * 5.0f,
			  "Bone-conduction voice filter did not bypass Air->Water impedance barrier" );

		std::printf( "[PASS] Suite 3A-B: Fresnel T=%.7f (err=%.2e), underwater 200Hz vs 8kHz delta=%.1f dB.\n",
					 tel.energyTransmissionCoeff, fresnelErr, attenDeltaDb );
	}

	// 3C. Solid-Wall Mass Law TL ~ 20*log10(m * f).
	{
		const size_t n = 9600u;
		std::vector<float> in200( n, 0.0f ), in2k( n, 0.0f );
		for ( size_t i = 0u; i < n; ++i ) {
			// Cosine excitation yields zero start-up DC transient on a 1-pole limp-wall integrator.
			in200[i] = std::cos( kGenAudioTwoPi * 200.0f * float( i ) / sr );
			in2k[i] = std::cos( kGenAudioTwoPi * 2000.0f * float( i ) / sr );
		}

		MediumTransitionParams wall30{};
		wall30.sourceMedium = air;
		wall30.listenerMedium = air;
		wall30.propagationDistanceM = 0.0f;
		wall30.interveningWallSurfaceMassKgM2 = 30.0f;

		MediumTransitionParams wall60 = wall30;
		wall60.interveningWallSurfaceMassKgM2 = 60.0f;

		std::vector<float> out30_200( n ), out30_2k( n ), out60_200( n ), out60_2k( n );
		dsp.reset();
		dsp.processBlock( in200.data(), out30_200.data(), uint32_t( n ), wall30 );
		dsp.reset();
		dsp.processBlock( in2k.data(), out30_2k.data(), uint32_t( n ), wall30 );
		dsp.reset();
		dsp.processBlock( in200.data(), out60_200.data(), uint32_t( n ), wall60 );
		dsp.reset();
		dsp.processBlock( in2k.data(), out60_2k.data(), uint32_t( n ), wall60 );

		const float r30_200 = computeRms( std::span<const float>( out30_200 ).subspan( n / 2u ) );
		const float r30_2k = computeRms( std::span<const float>( out30_2k ).subspan( n / 2u ) );
		const float r60_200 = computeRms( std::span<const float>( out60_200 ).subspan( n / 2u ) );
		const float r60_2k = computeRms( std::span<const float>( out60_2k ).subspan( n / 2u ) );

		// 10x frequency increase (200 Hz -> 2 kHz) -> exact +20.0 dB loss!
		const float freqSlopeDb = 20.0f * std::log10( r30_200 / std::max( 1.0e-9f, r30_2k ) );
		// 2x surface mass increase (30 -> 60 kg/m^2) -> exact +6.02 dB extra loss!
		const float massSlopeDb = 20.0f * std::log10( r30_2k / std::max( 1.0e-9f, r60_2k ) );
		need( std::fabs( freqSlopeDb - 20.0f ) < 1.5f,
			  "Solid wall mass law frequency slope mismatch (expected ~20 dB/dec, got " +
				  std::to_string( freqSlopeDb ) + " dB)" );
		need( std::fabs( massSlopeDb - 6.02f ) < 1.5f && r60_200 < r30_200,
			  "Solid wall mass law mass-doubling slope mismatch (expected ~6.02 dB, got " +
				  std::to_string( massSlopeDb ) + " dB)" );

		std::printf( "[PASS] Suite 3C: Solid-wall mass law freqSlope=%.2f dB/dec, massDoubling=%.2f dB.\n",
					 freqSlopeDb, massSlopeDb );
	}

	// 3D. Vacuum transmission == 0 (analytical & live samples identically 0.0f).
	{
		const size_t n = 1024u;
		std::vector<float> inSig( n, 0.5f ), outSig( n, 1.0f );
		for ( const auto& [src, dst] :
			  std::array<std::pair<AcousticMediumProperties, AcousticMediumProperties>, 3>{
				  std::pair{ air, vacuum }, std::pair{ vacuum, air }, std::pair{ vacuum, vacuum } } ) {
			MediumTransitionParams vacP{};
			vacP.sourceMedium = src;
			vacP.listenerMedium = dst;
			const auto tel = dsp.evaluateTransition( vacP );
			need( tel.isVacuumPath == 1u && tel.energyTransmissionCoeff == 0.0 &&
					  tel.amplitudeTransmissionGain == 0.0 && tel.dopplerPitchRatio == 0.0,
				  "Vacuum analytical telemetry must be exact 0" );
			std::fill( outSig.begin(), outSig.end(), 1.0f );
			dsp.reset();
			dsp.processBlock( inSig.data(), outSig.data(), uint32_t( n ), vacP );
			for ( float s : outSig )
				need( s == 0.0f, "Vacuum DSP emitted non-zero sample" );
		}
		std::printf( "[PASS] Suite 3D: Vacuum transmission == 0.0 (exact silence across all vacuum paths).\n" );
	}

	// 3E. Medium-speed-of-sound Doppler shift (Air c=343 m/s vs Water c=1480 m/s).
	{
		const size_t n = 6000u;
		std::vector<float> in1k( n, 0.0f ), outAir( n, 0.0f ), outWater( n, 0.0f );
		for ( size_t i = 0u; i < n; ++i )
			in1k[i] = std::sin( kGenAudioTwoPi * 1000.0f * float( i ) / sr );

		MediumTransitionParams doppAir{};
		doppAir.sourceMedium = air;
		doppAir.listenerMedium = air;
		doppAir.propagationDistanceM = 0.0f;
		doppAir.sourceVelocityTowardListenerMps = 34.3f; // 0.1 Mach in air -> ratio = 10/9 = 1.11111

		MediumTransitionParams doppWater{};
		doppWater.sourceMedium = water;
		doppWater.listenerMedium = water;
		doppWater.propagationDistanceM = 0.0f;
		doppWater.submersionDepth01 = 0.0f;
		doppWater.sourceVelocityTowardListenerMps = 34.3f; // 34.3/1480 Mach in water -> ratio = 1.02373
		// Override submersion cutoff high by passing air listener or testing 300 Hz underwater so LPF doesn't
		// block 1 kHz! Better: test Doppler in water at 300 Hz (well below 550 Hz underwater submersion
		// cutoff)!
		std::vector<float> in300( n, 0.0f );
		for ( size_t i = 0u; i < n; ++i )
			in300[i] = std::sin( kGenAudioTwoPi * 300.0f * float( i ) / sr );

		dsp.reset();
		dsp.processBlock( in1k.data(), outAir.data(), uint32_t( n ), doppAir );
		dsp.reset();
		dsp.processBlock( in300.data(), outWater.data(), uint32_t( n ), doppWater );
		assertAllFinite( outAir, "Doppler Air" );
		assertAllFinite( outWater, "Doppler Water" );

		const double fAir = detectDominantFrequencyHz( std::span<const float>( outAir ).subspan( 2000u, 3000u ),
													   double( sr ), 1050.0, 1160.0, 0.5 );
		const double fWater = detectDominantFrequencyHz(
			std::span<const float>( outWater ).subspan( 2000u, 3000u ), double( sr ), 295.0, 325.0, 0.25 );
		const double expAir = 1000.0 * ( 343.0 / ( 343.0 - 34.3 ) );
		const double expWater = 300.0 * ( 1480.0 / ( 1480.0 - 34.3 ) );
		need( std::fabs( fAir - expAir ) < 3.0,
			  "Air Doppler pitch mismatch: got " + std::to_string( fAir ) + " vs " + std::to_string( expAir ) );
		need( std::fabs( fWater - expWater ) < 2.0, "Water Doppler pitch mismatch: got " +
														std::to_string( fWater ) + " vs " +
														std::to_string( expWater ) );
		need( ( fAir / 1000.0 - 1.0 ) > 4.0 * ( fWater / 300.0 - 1.0 ),
			  "Air Doppler shift should be >4x larger than Water Doppler shift at identical velocity" );

		std::printf( "[PASS] Suite 3E: Doppler Air=%.1f Hz (exp %.1f), Water=%.1f Hz (exp %.1f).\n", fAir,
					 expAir, fWater, expWater );
	}

	// 3F. Strictly 0 heap allocations in Medium-Transition mono & stereo DSP callbacks!
	{
		std::vector<float> inL( 256u, 0.25f ), inR( 256u, -0.25f ), outL( 256u, 0.0f ), outR( 256u, 0.0f );
		MediumTransitionParams p{};
		p.sourceMedium = air;
		p.listenerMedium = water;
		p.propagationDistanceM = 15.0f;
		p.interveningWallSurfaceMassKgM2 = 40.0f;
		p.submersionDepth01 = 0.85f;
		p.sourceVelocityTowardListenerMps = 12.0f;
		p.bubbleModDepth01 = 0.4f;
		p.boneConductionMix01 = 0.25f;

		const uint64_t medAllocs = measureRtAllocs( [&]() {
			for ( int i = 0; i < 32; ++i ) {
				(void)dsp.evaluateTransition( p );
				dsp.processBlock( inL.data(), outL.data(), 256u, p );
				dsp.processBlockStereo( inL.data(), inR.data(), outL.data(), outR.data(), 256u, p );
			}
		} );
		assertAllFinite( outL, "Medium RT stereo L" );
		assertAllFinite( outR, "Medium RT stereo R" );
		need( medAllocs == 0u, "Medium-transition DSP allocated heap memory: " + std::to_string( medAllocs ) );
		std::printf( "[PASS] Suite 3F: Medium-transition mono+stereo DSP RT allocs=%llu.\n",
					 static_cast<unsigned long long>( medAllocs ) );
	}
}

} // namespace

int main() {
	@autoreleasepool {
		try {
			GenerativeMusicLipSyncAndMediumAudioConfig cfg{};
			testMirroredConfigAndNegativeOverrides( cfg );
			testAdaptiveMusicAndProceduralSynth( cfg );
			testLipSyncAndFacs( cfg );
			testAcousticMediumTransitionDsp( cfg );
			std::printf( "\nALL GenerativeAudioAndLipSyncTest SUITES PASSED (0 RT allocs, 0 NaN/Inf).\n" );
			return 0;
		} catch ( const std::exception& e ) {
			std::fprintf( stderr, "%s\n", e.what() );
			return 1;
		}
	}
}
