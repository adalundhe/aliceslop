#pragma once

#include "Engine/Animation/AnimationRuntime.hpp"
#include "Engine/Core/Config.hpp"
#include "Engine/Core/Effect.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

namespace engine::rigging::frontier {

using engine::animation::Quat;
using engine::core::V2;
using engine::core::V3;

// ============================================================================
// OrraMetal Anatomical FACS Facial Rig, Vestibulo-Ocular Eye/Lid Coupling &
// Zero-Allocation Real-Time Audio Formant-to-Viseme Driver
//
// Zero hardcoded AU or combo ceilings: channel count & combo capacities load
// from `facial_rig_system_config.json` and scale smoothly upward while keeping
// strictly 0 steady-state heap allocations via pre-sized workspaces!
// ============================================================================

inline constexpr uint32_t kFacsBuiltinAuCount = 40u;
inline constexpr float kFacialPi = 3.14159265358979323846f;
inline constexpr float kFacialDegToRad = kFacialPi / 180.0f;

enum class FacsActionUnit : uint16_t {
	AU1_InnerBrowRaiser = 0,
	AU2_OuterBrowRaiser = 1,
	AU4_BrowLowerer = 2,
	AU5_UpperLidRaiser = 3,
	AU6_CheekRaiser = 4,
	AU7_LidTightener = 5,
	AU9_NoseWrinkler = 6,
	AU10_UpperLipRaiser = 7,
	AU11_NasolabialDeepener = 8,
	AU12_LipCornerPuller = 9,
	AU13_CheekPuffer = 10,
	AU14_Dimpler = 11,
	AU15_LipCornerDepressor = 12,
	AU16_LowerLipDepressor = 13,
	AU17_ChinRaiser = 14,
	AU18_LipPuckerer = 15,
	AU20_LipStretcher = 16,
	AU22_LipFunneler = 17,
	AU23_LipTightener = 18,
	AU24_LipPressor = 19,
	AU25_LipsPart = 20,
	AU26_JawDrop = 21,
	AU27_MouthStretch = 22,
	AU28_LipSuck = 23,
	AU38_NostrilDilator = 24,
	AU43_EyesClosed = 25,
	AU45_Blink = 26,
	AU46_Wink = 27,
	JawThrust = 28,
	JawSideShift = 29,
	TongueTipUp = 30,
	TongueBodyHigh = 31,
	TongueRetract = 32,
	LowerLidRaise = 33,
	UpperLidPitchTrack = 34,
	LowerLidPitchTrack = 35,
	StickyLipSealCenter = 36,
	StickyLipSealOuter = 37,
	StickyLipPopBurst = 38,
	LipProtrusion = 39,
};

struct FacialRigSystemConfig {
	uint32_t auChannelCount = 48u; // Configurable upward (48, 96, 256+ custom AUs!)
	uint32_t maxComboRules = 64u;  // Configurable upward (64, 256, 1024+ combo shapes!)
	float auSmoothRateHz = 28.0f;
	float cheekSquintLowerLidCoupling = 0.68f;
	float lipSealEngageThreshold = 0.55f;
	float stickyLipBreakJawOpen = 0.24f;
	float stickyLipDecayRateHz = 18.0f;
	float saccadeBaseMs = 22.0f;
	float saccadeMsPerDeg = 2.2f;
	float saccadeOvershootRatio = 0.06f;
	float saccadeTriggerDeg = 1.5f;
	float smoothPursuitMaxDegPerSec = 90.0f;
	float vorGain = 0.92f;
	float eyeMaxYawDeg = 35.0f;
	float eyeMaxPitchDeg = 30.0f;
	float upperLidPitchTrackGain = 0.88f;
	float lowerLidPitchTrackGain = 0.52f;
	float upperLidRestOpenDeg = 20.0f;
	float lowerLidRestOpenDeg = 15.0f;
	float lowerLidSquintLiftDeg = 12.0f;
	float scleraMinClearanceDeg = 4.0f;
	float blinkCloseSec = 0.070f;
	float blinkHoldSec = 0.012f;
	float blinkOpenSec = 0.160f;
	float spontaneousBlinkIntervalSec = 3.8f;
	float browGazeCoupling = 0.28f;
	float microSaccadeIntervalMinSec = 1.1f;
	float microSaccadeIntervalMaxSec = 3.0f;
	float microSaccadeMaxDeg = 2.2f;
	float audioNoiseFloorRms = 0.015f;
	float audioEnvelopeAttackHz = 45.0f;
	float audioEnvelopeReleaseHz = 14.0f;
	float nostrilSpeechFlareGain = 0.35f;

	[[nodiscard]] static engine::core::ConfigResult<FacialRigSystemConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		FacialRigSystemConfig c{};
		c.auChannelCount = r.requireUint( "au_channel_count", kFacsBuiltinAuCount, 65535u );
		c.maxComboRules = r.requireUint( "max_combo_rules", 8u, 65535u );
		c.auSmoothRateHz = r.requireFloat( "au_smooth_rate_hz", 1.f, 240.f );
		c.cheekSquintLowerLidCoupling = r.requireFloat( "cheek_squint_lower_lid_coupling", 0.f, 1.5f );
		c.lipSealEngageThreshold = r.requireFloat( "lip_seal_engage_threshold", 0.05f, 1.f );
		c.stickyLipBreakJawOpen = r.requireFloat( "sticky_lip_break_jaw_open", 0.05f, 0.9f );
		c.stickyLipDecayRateHz = r.requireFloat( "sticky_lip_decay_rate_hz", 1.f, 120.f );
		c.saccadeBaseMs = r.requireFloat( "saccade_base_ms", 5.f, 100.f );
		c.saccadeMsPerDeg = r.requireFloat( "saccade_ms_per_deg", 0.2f, 10.f );
		c.saccadeOvershootRatio = r.requireFloat( "saccade_overshoot_ratio", 0.f, 0.25f );
		c.saccadeTriggerDeg = r.requireFloat( "saccade_trigger_deg", 0.1f, 15.f );
		c.smoothPursuitMaxDegPerSec = r.requireFloat( "smooth_pursuit_max_deg_per_sec", 5.f, 360.f );
		c.vorGain = r.requireFloat( "vor_gain", 0.f, 1.2f );
		c.eyeMaxYawDeg = r.requireFloat( "eye_max_yaw_deg", 10.f, 60.f );
		c.eyeMaxPitchDeg = r.requireFloat( "eye_max_pitch_deg", 10.f, 45.f );
		c.upperLidPitchTrackGain = r.requireFloat( "upper_lid_pitch_track_gain", 0.f, 1.5f );
		c.lowerLidPitchTrackGain = r.requireFloat( "lower_lid_pitch_track_gain", 0.f, 1.5f );
		c.upperLidRestOpenDeg = r.requireFloat( "upper_lid_rest_open_deg", 5.f, 40.f );
		c.lowerLidRestOpenDeg = r.requireFloat( "lower_lid_rest_open_deg", 5.f, 35.f );
		c.lowerLidSquintLiftDeg = r.requireFloat( "lower_lid_squint_lift_deg", 0.f, 25.f );
		c.scleraMinClearanceDeg = r.requireFloat( "sclera_min_clearance_deg", 0.5f, 15.f );
		c.blinkCloseSec = r.requireFloat( "blink_close_sec", 0.02f, 0.25f );
		c.blinkHoldSec = r.requireFloat( "blink_hold_sec", 0.f, 0.1f );
		c.blinkOpenSec = r.requireFloat( "blink_open_sec", 0.04f, 0.5f );
		c.spontaneousBlinkIntervalSec = r.requireFloat( "spontaneous_blink_interval_sec", 0.5f, 20.f );
		c.browGazeCoupling = r.requireFloat( "brow_gaze_coupling", 0.f, 1.f );
		c.microSaccadeIntervalMinSec = r.requireFloat( "micro_saccade_interval_min_sec", 0.1f, 10.f );
		c.microSaccadeIntervalMaxSec = r.requireFloat( "micro_saccade_interval_max_sec", 0.2f, 20.f );
		c.microSaccadeMaxDeg = r.requireFloat( "micro_saccade_max_deg", 0.f, 10.f );
		c.audioNoiseFloorRms = r.requireFloat( "audio_noise_floor_rms", 1e-4f, 0.5f );
		c.audioEnvelopeAttackHz = r.requireFloat( "audio_envelope_attack_hz", 1.f, 240.f );
		c.audioEnvelopeReleaseHz = r.requireFloat( "audio_envelope_release_hz", 1.f, 120.f );
		c.nostrilSpeechFlareGain = r.requireFloat( "nostril_speech_flare_gain", 0.f, 1.f );
		if ( r.ok() && c.blinkCloseSec >= c.blinkOpenSec ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "blink_close_sec",
					"physiological blink_close_sec must be strictly less than blink_open_sec" );
		}
		if ( r.ok() && c.microSaccadeIntervalMinSec > c.microSaccadeIntervalMaxSec ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "micro_saccade_interval_min_sec",
					"micro_saccade_interval_min_sec must be <= micro_saccade_interval_max_sec" );
		}
		if ( auto st = r.finishStrict(); !st )
			return engine::core::configErr<FacialRigSystemConfig>( std::move( st ).error() );
		return engine::core::configOk<FacialRigSystemConfig>( c );
	}

	[[nodiscard]] static engine::core::ConfigResult<const FacialRigSystemConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<FacialRigSystemConfig>( "Rigging/Frontier/FacialRigSystem" );
	}
};

struct FacsComboRule {
	uint16_t auA = uint16_t( FacsActionUnit::AU6_CheekRaiser );
	uint16_t auB = uint16_t( FacsActionUnit::AU12_LipCornerPuller );
	uint16_t comboSlot = 0u;
	float gain = 1.0f;
	float power = 1.0f;
};

struct AudioFormantFeatures {
	float rmsEnergy = 0.f;
	float voiceEnvelope01 = 0.f;
	float f1Hz = 500.f;
	float f2Hz = 1500.f;
	float f1Energy = 0.f;
	float f2Energy = 0.f;
	float zeroCrossingRate = 0.f;
	float jawOpenViseme = 0.f;
	float lipRoundViseme = 0.f;
	float lipSpreadViseme = 0.f;
	float tongueElevateViseme = 0.f;
	float bilabialClosureViseme = 0.f;
	float nostrilFlare = 0.f;
};

struct FacialControlInput {
	std::vector<float> auLeft{};
	std::vector<float> auRight{};

	float targetGazeYawDeg = 0.f;
	float targetGazePitchDeg = 0.f;
	V2 headAngularVelDegPerSec{ 0.f, 0.f };
	float exertion01 = 0.f;
	float bilabialClosureCmd = 0.f;
	bool enableRestingMicroSaccades = true;
	bool enableSpontaneousBlink = true;
	bool triggerManualBlink = false;

	explicit FacialControlInput( uint32_t auChannels = 48u ) { prepare( auChannels ); }

	void prepare( uint32_t auChannels ) {
		const uint32_t n = std::max( auChannels, kFacsBuiltinAuCount );
		auLeft.assign( n, 0.f );
		auRight.assign( n, 0.f );
	}

	void clearAus() noexcept {
		std::fill( auLeft.begin(), auLeft.end(), 0.f );
		std::fill( auRight.begin(), auRight.end(), 0.f );
	}

	void setSymmetric( uint16_t auIdx, float value ) noexcept {
		const float v = std::clamp( value, 0.f, 1.f );
		if ( auIdx < auLeft.size() )
			auLeft[auIdx] = v;
		if ( auIdx < auRight.size() )
			auRight[auIdx] = v;
	}

	void setSymmetric( FacsActionUnit au, float value ) noexcept { setSymmetric( uint16_t( au ), value ); }

	void setBilateral( uint16_t auIdx, float leftVal, float rightVal ) noexcept {
		if ( auIdx < auLeft.size() )
			auLeft[auIdx] = std::clamp( leftVal, 0.f, 1.f );
		if ( auIdx < auRight.size() )
			auRight[auIdx] = std::clamp( rightVal, 0.f, 1.f );
	}

	void setBilateral( FacsActionUnit au, float leftVal, float rightVal ) noexcept {
		setBilateral( uint16_t( au ), leftVal, rightVal );
	}
};

struct FacialRigOutput {
	std::vector<float> solvedLeft{};
	std::vector<float> solvedRight{};
	std::vector<float> comboLeft{};
	std::vector<float> comboRight{};

	float eyeYawDeg = 0.f;
	float eyePitchDeg = 0.f;
	float upperLidAngleDegLeft = 20.f;
	float upperLidAngleDegRight = 20.f;
	float lowerLidAngleDegLeft = -15.f;
	float lowerLidAngleDegRight = -15.f;
	float blinkWeightLeft = 0.f;
	float blinkWeightRight = 0.f;
	bool scleraClipDetected = false;

	float lipSealCenter01 = 0.f;
	float lipSealOuter01 = 0.f;
	float stickyPopImpulse01 = 0.f;
	float effectiveLipSeparation01 = 0.f;
	float jawPitchRad = 0.f;

	Quat leftEyeRot = Quat::identity();
	Quat rightEyeRot = Quat::identity();
	Quat jawRot = Quat::identity();

	AudioFormantFeatures lastAudio{};

	explicit FacialRigOutput( uint32_t auChannels = 48u, uint32_t comboSlots = 64u ) {
		prepare( auChannels, comboSlots );
	}

	void prepare( uint32_t auChannels, uint32_t comboSlots ) {
		const uint32_t nAu = std::max( auChannels, kFacsBuiltinAuCount );
		const uint32_t nCb = std::max( comboSlots, 8u );
		solvedLeft.assign( nAu, 0.f );
		solvedRight.assign( nAu, 0.f );
		comboLeft.assign( nCb, 0.f );
		comboRight.assign( nCb, 0.f );
	}

	size_t memoryBytes() const noexcept {
		return sizeof( FacialRigOutput ) + ( solvedLeft.capacity() + solvedRight.capacity() +
											 comboLeft.capacity() + comboRight.capacity() ) *
											   sizeof( float );
	}
};

// ============================================================================
// Zero-Allocation Real-Time Audio Formant-to-Viseme Analyzer (Goertzel Bank)
// ============================================================================

class AudioFormantVisemeDriver {
	static constexpr uint32_t kNumF1Bands = 4u;
	static constexpr uint32_t kNumF2Bands = 5u;
	static constexpr std::array<float, kNumF1Bands> kF1CentersHz{ 300.f, 480.f, 670.f, 840.f };
	static constexpr std::array<float, kNumF2Bands> kF2CentersHz{ 960.f, 1300.f, 1680.f, 2080.f, 2480.f };
	static constexpr float kVoiceFundHz = 185.f;

	float envVoice_ = 0.f;
	float envJaw_ = 0.f;
	float envRound_ = 0.f;
	float envSpread_ = 0.f;
	float envTongue_ = 0.f;
	float envBilabial_ = 0.f;
	float envNostril_ = 0.f;
	float prevVoice_ = 0.f;

	static float goertzelPower( std::span<const float> pcm, float targetHz, float sampleRateHz ) noexcept {
		const size_t n = pcm.size();
		if ( n == 0u || sampleRateHz <= 1.f )
			return 0.f;
		const float omega = 2.f * kFacialPi * targetHz / sampleRateHz;
		const float coeff = 2.f * std::cos( omega );
		float s0 = 0.f;
		float s1 = 0.f;
		float s2 = 0.f;
		for ( size_t i = 0u; i < n; ++i ) {
			const float u = float( i ) / float( std::max<size_t>( 1u, n - 1u ) );
			const float win = 0.5f - 0.5f * std::cos( 2.f * kFacialPi * u );
			s0 = pcm[i] * win + coeff * s1 - s2;
			s2 = s1;
			s1 = s0;
		}
		const float pwr = s1 * s1 + s2 * s2 - coeff * s1 * s2;
		const float norm = float( n ) * float( n );
		return std::max( 0.f, pwr ) / std::max( 1.f, norm );
	}

	static float smoothStep( float e0, float e1, float x ) noexcept {
		const float d = e1 - e0;
		const float t = ( std::fabs( d ) > 1e-6f ) ? std::clamp( ( x - e0 ) / d, 0.f, 1.f ) : 0.f;
		return t * t * ( 3.f - 2.f * t );
	}

	static float expFollow( float cur, float target, float dt, float attackHz, float releaseHz ) noexcept {
		const float rate = ( target > cur ) ? attackHz : releaseHz;
		const float a = 1.f - std::exp( -std::max( 0.f, rate ) * std::max( 0.f, dt ) );
		return cur + ( target - cur ) * a;
	}

public:
	void reset() noexcept {
		envVoice_ = envJaw_ = envRound_ = envSpread_ = envTongue_ = envBilabial_ = envNostril_ = prevVoice_ =
			0.f;
	}

	AudioFormantFeatures analyzeBlock( std::span<const float> pcm, float sampleRateHz,
									   const FacialRigSystemConfig& cfg, float exertion01 = 0.f ) noexcept {
		AudioFormantFeatures out{};
		const size_t n = pcm.size();
		if ( n < 4u || sampleRateHz < 2000.f )
			return out;

		const float dt = float( n ) / sampleRateHz;

		float sqSum = 0.f;
		uint32_t zc = 0u;
		for ( size_t i = 0u; i < n; ++i ) {
			const float s = pcm[i];
			sqSum += s * s;
			if ( i > 0u && ( ( pcm[i - 1u] >= 0.f && s < 0.f ) || ( pcm[i - 1u] < 0.f && s >= 0.f ) ) )
				++zc;
		}
		out.rmsEnergy = std::sqrt( sqSum / float( n ) );
		out.zeroCrossingRate = float( zc ) / float( n - 1u );

		const float pVoice = goertzelPower( pcm, kVoiceFundHz, sampleRateHz );
		float f1Sum = 0.f;
		float f1Weighted = 0.f;
		for ( uint32_t k = 0u; k < kNumF1Bands; ++k ) {
			const float p = goertzelPower( pcm, kF1CentersHz[k], sampleRateHz );
			f1Sum += p;
			f1Weighted += p * kF1CentersHz[k];
		}
		float f2Sum = 0.f;
		float f2Weighted = 0.f;
		for ( uint32_t k = 0u; k < kNumF2Bands; ++k ) {
			const float p = goertzelPower( pcm, kF2CentersHz[k], sampleRateHz );
			f2Sum += p;
			f2Weighted += p * kF2CentersHz[k];
		}

		out.f1Energy = std::sqrt( f1Sum );
		out.f2Energy = std::sqrt( f2Sum );
		out.f1Hz = ( f1Sum > 1e-10f ) ? ( f1Weighted / f1Sum ) : 450.f;
		out.f2Hz = ( f2Sum > 1e-10f ) ? ( f2Weighted / f2Sum ) : 1450.f;

		const float rawVoice =
			smoothStep( cfg.audioNoiseFloorRms, cfg.audioNoiseFloorRms * 8.f, out.rmsEnergy );
		envVoice_ = expFollow( envVoice_, rawVoice, dt, cfg.audioEnvelopeAttackHz, cfg.audioEnvelopeReleaseHz );
		out.voiceEnvelope01 = envVoice_;

		const float f1OpenRatio = smoothStep( 310.f, 760.f, out.f1Hz );
		const float f1Loud =
			smoothStep( cfg.audioNoiseFloorRms * 0.25f, cfg.audioNoiseFloorRms * 4.f, out.f1Energy );
		const float rawJaw =
			std::clamp( rawVoice * ( 0.25f + 0.75f * f1OpenRatio ) * std::max( 0.35f, f1Loud ), 0.f, 1.f );

		const float lowF2 = 1.f - smoothStep( 1050.f, 1650.f, out.f2Hz );
		const float rawRound = std::clamp( rawVoice * lowF2 * ( 1.f - 0.5f * f1OpenRatio ), 0.f, 1.f );

		const float highF2 = smoothStep( 1550.f, 2250.f, out.f2Hz );
		const float rawSpread = std::clamp( rawVoice * highF2 * ( 1.f - 0.6f * f1OpenRatio ), 0.f, 1.f );
		const float fricativeBoost = smoothStep( 0.18f, 0.45f, out.zeroCrossingRate ) * rawVoice;
		const float rawTongue = std::clamp( highF2 * rawVoice * 0.85f + fricativeBoost * 0.55f, 0.f, 1.f );

		const float totalFormant = out.f1Energy + out.f2Energy + 1e-6f;
		const float murmurRatio = std::sqrt( pVoice ) / ( totalFormant + std::sqrt( pVoice ) );
		const float dip = std::max( 0.f, prevVoice_ - rawVoice );
		const float rawBilabial =
			std::clamp( rawVoice * smoothStep( 0.58f, 0.85f, murmurRatio ) + dip * 0.8f, 0.f, 1.f );
		prevVoice_ = rawVoice;

		const float rawNostril = std::clamp(
			rawVoice * cfg.nostrilSpeechFlareGain + std::clamp( exertion01, 0.f, 1.f ) * 0.55f, 0.f, 1.f );

		envJaw_ = expFollow( envJaw_, rawJaw, dt, cfg.audioEnvelopeAttackHz, cfg.audioEnvelopeReleaseHz );
		envRound_ = expFollow( envRound_, rawRound, dt, cfg.audioEnvelopeAttackHz, cfg.audioEnvelopeReleaseHz );
		envSpread_ =
			expFollow( envSpread_, rawSpread, dt, cfg.audioEnvelopeAttackHz, cfg.audioEnvelopeReleaseHz );
		envTongue_ =
			expFollow( envTongue_, rawTongue, dt, cfg.audioEnvelopeAttackHz, cfg.audioEnvelopeReleaseHz );
		envBilabial_ =
			expFollow( envBilabial_, rawBilabial, dt, cfg.audioEnvelopeAttackHz, cfg.audioEnvelopeReleaseHz );
		envNostril_ = expFollow( envNostril_, rawNostril, dt, cfg.audioEnvelopeAttackHz * 0.5f,
								 cfg.audioEnvelopeReleaseHz );

		out.jawOpenViseme = envJaw_;
		out.lipRoundViseme = envRound_;
		out.lipSpreadViseme = envSpread_;
		out.tongueElevateViseme = envTongue_;
		out.bilabialClosureViseme = envBilabial_;
		out.nostrilFlare = envNostril_;
		return out;
	}
};

// ============================================================================
// Anatomical FACS Facial Rig + Vestibulo-Ocular Eye/Lid Controller
// (Dynamically sized from config; strictly 0 steady-state allocs in evaluate!)
// ============================================================================

class FacialRigSystem {
	enum class BlinkPhase : uint8_t {
		Open = 0,
		Closing = 1,
		Hold = 2,
		Opening = 3,
	};

	FacialRigSystemConfig cfg_{};
	std::vector<FacsComboRule> combos_{};
	std::vector<float> curLeft_{};
	std::vector<float> curRight_{};

	float stickyAdhesion_ = 0.f;
	float stickyPopImpulse_ = 0.f;
	bool lipWasSealed_ = false;

	float curEyeYawDeg_ = 0.f;
	float curEyePitchDeg_ = 0.f;
	float saccStartYawDeg_ = 0.f;
	float saccStartPitchDeg_ = 0.f;
	float saccGoalYawDeg_ = 0.f;
	float saccGoalPitchDeg_ = 0.f;
	float saccElapsedSec_ = 0.f;
	float saccDurationSec_ = 0.f;
	float saccOvershootAmp_ = 0.f;
	bool saccActive_ = false;

	float microOffsetYawDeg_ = 0.f;
	float microOffsetPitchDeg_ = 0.f;
	float microTimerSec_ = 1.4f;
	uint32_t rngState_ = 0x51A7C0DEu;

	BlinkPhase blinkPhase_ = BlinkPhase::Open;
	float blinkPhaseElapsedSec_ = 0.f;
	float nextBlinkTimerSec_ = 3.2f;
	float blinkWeight_ = 0.f;

	AudioFormantVisemeDriver audioDriver_{};
	AudioFormantFeatures activeAudio_{};
	bool hasAudioDrive_ = false;

	float nextRand01() noexcept {
		uint32_t x = rngState_;
		x ^= x << 13u;
		x ^= x >> 17u;
		x ^= x << 5u;
		rngState_ = x;
		return float( x & 0x00FFFFFFu ) * ( 1.f / 16777216.f );
	}

	static float smoothStep( float e0, float e1, float x ) noexcept {
		const float d = e1 - e0;
		const float t = ( std::fabs( d ) > 1e-6f ) ? std::clamp( ( x - e0 ) / d, 0.f, 1.f ) : 0.f;
		return t * t * ( 3.f - 2.f * t );
	}

	void allocateBuffersAndDefaults() {
		const uint32_t nAu = std::max( cfg_.auChannelCount, kFacsBuiltinAuCount );
		const uint32_t nCb = std::max( cfg_.maxComboRules, 8u );
		curLeft_.assign( nAu, 0.f );
		curRight_.assign( nAu, 0.f );
		combos_.clear();
		combos_.reserve( nCb );
		addComboRule( FacsActionUnit::AU6_CheekRaiser, FacsActionUnit::AU12_LipCornerPuller, 0u, 1.0f, 1.0f );
		addComboRule( FacsActionUnit::AU4_BrowLowerer, FacsActionUnit::AU9_NoseWrinkler, 1u, 1.0f, 1.0f );
		addComboRule( FacsActionUnit::AU12_LipCornerPuller, FacsActionUnit::AU25_LipsPart, 2u, 1.0f, 1.0f );
		addComboRule( FacsActionUnit::AU18_LipPuckerer, FacsActionUnit::AU26_JawDrop, 3u, 1.0f, 1.0f );
		addComboRule( FacsActionUnit::AU1_InnerBrowRaiser, FacsActionUnit::AU4_BrowLowerer, 4u, 1.0f, 1.0f );
		addComboRule( FacsActionUnit::AU10_UpperLipRaiser, FacsActionUnit::AU12_LipCornerPuller, 5u, 1.0f,
					  1.0f );
		addComboRule( FacsActionUnit::AU6_CheekRaiser, FacsActionUnit::AU7_LidTightener, 6u, 1.0f, 1.0f );
		addComboRule( FacsActionUnit::AU23_LipTightener, FacsActionUnit::AU26_JawDrop, 7u, 1.0f, 1.0f );
	}

	void startSaccade( float goalYawDeg, float goalPitchDeg ) noexcept {
		saccStartYawDeg_ = curEyeYawDeg_;
		saccStartPitchDeg_ = curEyePitchDeg_;
		saccGoalYawDeg_ = std::clamp( goalYawDeg, -cfg_.eyeMaxYawDeg, cfg_.eyeMaxYawDeg );
		saccGoalPitchDeg_ = std::clamp( goalPitchDeg, -cfg_.eyeMaxPitchDeg, cfg_.eyeMaxPitchDeg );
		const float dy = saccGoalYawDeg_ - saccStartYawDeg_;
		const float dp = saccGoalPitchDeg_ - saccStartPitchDeg_;
		const float ampDeg = std::sqrt( dy * dy + dp * dp );
		saccDurationSec_ = std::max( 0.015f, ( cfg_.saccadeBaseMs + cfg_.saccadeMsPerDeg * ampDeg ) * 0.001f );
		saccOvershootAmp_ = cfg_.saccadeOvershootRatio * smoothStep( 8.f, 30.f, ampDeg );
		saccElapsedSec_ = 0.f;
		saccActive_ = true;
	}

	void advanceBlink( float dt, bool manualTrigger, bool enableSpontaneous, float au45 ) noexcept {
		if ( blinkPhase_ == BlinkPhase::Open ) {
			if ( manualTrigger || au45 >= 0.5f ) {
				blinkPhase_ = BlinkPhase::Closing;
				blinkPhaseElapsedSec_ = 0.f;
			} else if ( enableSpontaneous ) {
				nextBlinkTimerSec_ -= dt;
				if ( nextBlinkTimerSec_ <= 0.f ) {
					blinkPhase_ = BlinkPhase::Closing;
					blinkPhaseElapsedSec_ = 0.f;
					nextBlinkTimerSec_ = cfg_.spontaneousBlinkIntervalSec * ( 0.7f + 0.6f * nextRand01() );
				}
			}
		}

		if ( blinkPhase_ == BlinkPhase::Closing ) {
			blinkPhaseElapsedSec_ += dt;
			const float u =
				std::clamp( blinkPhaseElapsedSec_ / std::max( 1e-4f, cfg_.blinkCloseSec ), 0.f, 1.f );
			blinkWeight_ = std::sin( 0.5f * kFacialPi * u );
			blinkWeight_ *= blinkWeight_;
			if ( u >= 1.f ) {
				blinkWeight_ = 1.f;
				blinkPhase_ = ( cfg_.blinkHoldSec > 1e-5f ) ? BlinkPhase::Hold : BlinkPhase::Opening;
				blinkPhaseElapsedSec_ = 0.f;
			}
		} else if ( blinkPhase_ == BlinkPhase::Hold ) {
			blinkPhaseElapsedSec_ += dt;
			blinkWeight_ = 1.f;
			if ( blinkPhaseElapsedSec_ >= cfg_.blinkHoldSec ) {
				blinkPhase_ = BlinkPhase::Opening;
				blinkPhaseElapsedSec_ = 0.f;
			}
		} else if ( blinkPhase_ == BlinkPhase::Opening ) {
			blinkPhaseElapsedSec_ += dt;
			const float u =
				std::clamp( blinkPhaseElapsedSec_ / std::max( 1e-4f, cfg_.blinkOpenSec ), 0.f, 1.f );
			const float ease = 1.f - ( 1.f - u ) * ( 1.f - u ) * ( 1.f - u );
			blinkWeight_ = 1.f - ease;
			if ( u >= 1.f ) {
				blinkWeight_ = 0.f;
				blinkPhase_ = BlinkPhase::Open;
				blinkPhaseElapsedSec_ = 0.f;
			}
		} else {
			blinkWeight_ = 0.f;
		}
	}

public:
	FacialRigSystem() = default;
	explicit FacialRigSystem( const FacialRigSystemConfig& cfg ) : cfg_( cfg ) { allocateBuffersAndDefaults(); }

	void initialize( const FacialRigSystemConfig& cfg = {} ) {
		cfg_ = cfg;
		allocateBuffersAndDefaults();
	}
	bool isInitialized() const noexcept { return !curLeft_.empty(); }

	const FacialRigSystemConfig& config() const noexcept { return cfg_; }
	void setConfig( const FacialRigSystemConfig& cfg ) {
		cfg_ = cfg;
		allocateBuffersAndDefaults();
	}

	uint32_t auChannelCount() const noexcept { return uint32_t( curLeft_.size() ); }
	uint32_t maxComboRules() const noexcept { return std::max( cfg_.maxComboRules, 8u ); }

	FacialControlInput makeInput() const { return FacialControlInput( auChannelCount() ); }
	FacialRigOutput makeOutput() const { return FacialRigOutput( auChannelCount(), maxComboRules() ); }

	void reset( uint32_t seed = 0x51A7C0DEu ) noexcept {
		std::fill( curLeft_.begin(), curLeft_.end(), 0.f );
		std::fill( curRight_.begin(), curRight_.end(), 0.f );
		stickyAdhesion_ = 0.f;
		stickyPopImpulse_ = 0.f;
		lipWasSealed_ = false;
		curEyeYawDeg_ = curEyePitchDeg_ = 0.f;
		saccActive_ = false;
		microOffsetYawDeg_ = microOffsetPitchDeg_ = 0.f;
		microTimerSec_ = cfg_.microSaccadeIntervalMinSec;
		rngState_ = seed ? seed : 0x51A7C0DEu;
		blinkPhase_ = BlinkPhase::Open;
		blinkPhaseElapsedSec_ = 0.f;
		nextBlinkTimerSec_ = cfg_.spontaneousBlinkIntervalSec;
		blinkWeight_ = 0.f;
		audioDriver_.reset();
		activeAudio_ = {};
		hasAudioDrive_ = false;
	}

	bool addComboRule( uint16_t auA, uint16_t auB, uint16_t slot, float gain = 1.f, float power = 1.f ) {
		if ( combos_.size() >= maxComboRules() || slot >= maxComboRules() || auA >= auChannelCount() ||
			 auB >= auChannelCount() )
			return false;
		combos_.push_back( FacsComboRule{ auA, auB, slot, gain, power } );
		return true;
	}

	bool addComboRule( FacsActionUnit a, FacsActionUnit b, uint16_t slot, float gain = 1.f,
					   float power = 1.f ) {
		return addComboRule( uint16_t( a ), uint16_t( b ), slot, gain, power );
	}

	void triggerBlink() noexcept {
		blinkPhase_ = BlinkPhase::Closing;
		blinkPhaseElapsedSec_ = 0.f;
	}

	AudioFormantFeatures ingestAudioBlock( std::span<const float> pcm, float sampleRateHz,
										   float exertion01 = 0.f ) noexcept {
		activeAudio_ = audioDriver_.analyzeBlock( pcm, sampleRateHz, cfg_, exertion01 );
		hasAudioDrive_ = true;
		return activeAudio_;
	}

	void clearAudioDrive() noexcept {
		hasAudioDrive_ = false;
		activeAudio_ = {};
	}

	// Zero-heap-allocation real-time facial solver into caller-owned pre-sized `out`!
	void evaluate( const FacialControlInput& in, float dtSec, FacialRigOutput& out ) noexcept {
		const float dt = std::clamp( dtSec, 0.f, 0.1f );
		const float smoothA = ( dt > 0.f ) ? ( 1.f - std::exp( -cfg_.auSmoothRateHz * dt ) ) : 1.f;
		const uint32_t nAu =
			std::min<uint32_t>( { uint32_t( curLeft_.size() ), uint32_t( out.solvedLeft.size() ),
								  uint32_t( out.solvedRight.size() ) } );
		if ( nAu < kFacsBuiltinAuCount )
			return;

		// 1. Merge manual FACS AUs + live audio formant viseme channels with smooth damping.
		for ( uint32_t i = 0u; i < nAu; ++i ) {
			float tgtL = ( i < in.auLeft.size() ) ? std::clamp( in.auLeft[i], 0.f, 1.f ) : 0.f;
			float tgtR = ( i < in.auRight.size() ) ? std::clamp( in.auRight[i], 0.f, 1.f ) : 0.f;

			if ( hasAudioDrive_ && i < kFacsBuiltinAuCount ) {
				const auto au = static_cast<FacsActionUnit>( i );
				if ( au == FacsActionUnit::AU26_JawDrop ) {
					tgtL = std::max( tgtL, activeAudio_.jawOpenViseme );
					tgtR = std::max( tgtR, activeAudio_.jawOpenViseme );
				} else if ( au == FacsActionUnit::AU18_LipPuckerer || au == FacsActionUnit::AU22_LipFunneler ||
							au == FacsActionUnit::LipProtrusion ) {
					tgtL = std::max( tgtL, activeAudio_.lipRoundViseme );
					tgtR = std::max( tgtR, activeAudio_.lipRoundViseme );
				} else if ( au == FacsActionUnit::AU20_LipStretcher ) {
					tgtL = std::max( tgtL, activeAudio_.lipSpreadViseme );
					tgtR = std::max( tgtR, activeAudio_.lipSpreadViseme );
				} else if ( au == FacsActionUnit::TongueBodyHigh || au == FacsActionUnit::TongueTipUp ) {
					tgtL = std::max( tgtL, activeAudio_.tongueElevateViseme );
					tgtR = std::max( tgtR, activeAudio_.tongueElevateViseme );
				} else if ( au == FacsActionUnit::AU38_NostrilDilator ) {
					tgtL = std::max( tgtL, activeAudio_.nostrilFlare );
					tgtR = std::max( tgtR, activeAudio_.nostrilFlare );
				}
			}

			curLeft_[i] += ( tgtL - curLeft_[i] ) * smoothA;
			curRight_[i] += ( tgtR - curRight_[i] ) * smoothA;
			out.solvedLeft[i] = curLeft_[i];
			out.solvedRight[i] = curRight_[i];
		}

		out.lastAudio = activeAudio_;
		out.scleraClipDetected = false;

		// 2. Vestibulo-Ocular Eye, Saccade, Micro-Saccade & VOR Solver.
		if ( in.enableRestingMicroSaccades && !saccActive_ ) {
			microTimerSec_ -= dt;
			if ( microTimerSec_ <= 0.f ) {
				microOffsetYawDeg_ = ( nextRand01() * 2.f - 1.f ) * cfg_.microSaccadeMaxDeg;
				microOffsetPitchDeg_ = ( nextRand01() * 2.f - 1.f ) * cfg_.microSaccadeMaxDeg * 0.65f;
				microTimerSec_ =
					cfg_.microSaccadeIntervalMinSec +
					( cfg_.microSaccadeIntervalMaxSec - cfg_.microSaccadeIntervalMinSec ) * nextRand01();
			}
		} else if ( !in.enableRestingMicroSaccades ) {
			microOffsetYawDeg_ = 0.f;
			microOffsetPitchDeg_ = 0.f;
		}

		curEyeYawDeg_ -= in.headAngularVelDegPerSec.x * cfg_.vorGain * dt;
		curEyePitchDeg_ -= in.headAngularVelDegPerSec.y * cfg_.vorGain * dt;

		const float goalYaw =
			std::clamp( in.targetGazeYawDeg + microOffsetYawDeg_, -cfg_.eyeMaxYawDeg, cfg_.eyeMaxYawDeg );
		const float goalPitch = std::clamp( in.targetGazePitchDeg + microOffsetPitchDeg_, -cfg_.eyeMaxPitchDeg,
											cfg_.eyeMaxPitchDeg );

		const float remYaw = goalYaw - ( saccActive_ ? saccGoalYawDeg_ : curEyeYawDeg_ );
		const float remPitch = goalPitch - ( saccActive_ ? saccGoalPitchDeg_ : curEyePitchDeg_ );
		const float remDist = std::sqrt( remYaw * remYaw + remPitch * remPitch );
		if ( remDist > cfg_.saccadeTriggerDeg )
			startSaccade( goalYaw, goalPitch );

		if ( saccActive_ ) {
			saccElapsedSec_ += dt;
			const float u = std::clamp( saccElapsedSec_ / std::max( 1e-4f, saccDurationSec_ ), 0.f, 1.f );
			const float baseEase = 1.f - std::pow( 1.f - u, 3.0f );
			const float overshoot = saccOvershootAmp_ *
									std::sin( kFacialPi * std::clamp( ( u - 0.55f ) / 0.45f, 0.f, 1.f ) ) *
									( u > 0.55f ? 1.f : 0.f );
			const float progress = baseEase + overshoot;
			curEyeYawDeg_ = saccStartYawDeg_ + ( saccGoalYawDeg_ - saccStartYawDeg_ ) * progress;
			curEyePitchDeg_ = saccStartPitchDeg_ + ( saccGoalPitchDeg_ - saccStartPitchDeg_ ) * progress;
			if ( u >= 1.f ) {
				curEyeYawDeg_ = saccGoalYawDeg_;
				curEyePitchDeg_ = saccGoalPitchDeg_;
				saccActive_ = false;
			}
		} else {
			const float dy = goalYaw - curEyeYawDeg_;
			const float dp = goalPitch - curEyePitchDeg_;
			const float d = std::sqrt( dy * dy + dp * dp );
			const float maxStep = cfg_.smoothPursuitMaxDegPerSec * dt;
			if ( d > 1e-5f ) {
				const float s = std::min( 1.f, maxStep / d );
				curEyeYawDeg_ += dy * s;
				curEyePitchDeg_ += dp * s;
			}
		}

		curEyeYawDeg_ = std::clamp( curEyeYawDeg_, -cfg_.eyeMaxYawDeg, cfg_.eyeMaxYawDeg );
		curEyePitchDeg_ = std::clamp( curEyePitchDeg_, -cfg_.eyeMaxPitchDeg, cfg_.eyeMaxPitchDeg );
		out.eyeYawDeg = curEyeYawDeg_;
		out.eyePitchDeg = curEyePitchDeg_;

		// 3. Asymmetric Blink Curve & Bilateral Cheek-Squint -> Lower Eyelid Coupling.
		const float au45Max = std::max( curLeft_[size_t( FacsActionUnit::AU45_Blink )],
										curRight_[size_t( FacsActionUnit::AU45_Blink )] );
		advanceBlink( dt, in.triggerManualBlink, in.enableSpontaneousBlink, au45Max );

		const float au43L = out.solvedLeft[size_t( FacsActionUnit::AU43_EyesClosed )];
		const float au43R = out.solvedRight[size_t( FacsActionUnit::AU43_EyesClosed )];
		const float winkL = out.solvedLeft[size_t( FacsActionUnit::AU46_Wink )];
		const float winkR = out.solvedRight[size_t( FacsActionUnit::AU46_Wink )];
		out.blinkWeightLeft = std::clamp( std::max( { blinkWeight_, au43L, winkL } ), 0.f, 1.f );
		out.blinkWeightRight = std::clamp( std::max( { blinkWeight_, au43R, winkR } ), 0.f, 1.f );
		out.solvedLeft[size_t( FacsActionUnit::AU45_Blink )] = out.blinkWeightLeft;
		out.solvedRight[size_t( FacsActionUnit::AU45_Blink )] = out.blinkWeightRight;

		auto solveEyeSide = [&]( std::vector<float>& s, float blinkW, float& outUpperDeg,
								 float& outLowerDeg ) noexcept {
			const float au6 = s[size_t( FacsActionUnit::AU6_CheekRaiser )];
			const float au7 = s[size_t( FacsActionUnit::AU7_LidTightener )];
			const float lowerLift = std::clamp( au7 + au6 * cfg_.cheekSquintLowerLidCoupling, 0.f, 1.f );
			s[size_t( FacsActionUnit::LowerLidRaise )] = lowerLift;
			const float conflictSuppress = 1.f - 0.65f * std::max( { au6, au7, blinkW } );
			s[size_t( FacsActionUnit::AU5_UpperLidRaiser )] *= std::clamp( conflictSuppress, 0.f, 1.f );

			const float openUpperBase = cfg_.upperLidRestOpenDeg +
										curEyePitchDeg_ * cfg_.upperLidPitchTrackGain +
										s[size_t( FacsActionUnit::AU5_UpperLidRaiser )] * 8.f - au7 * 4.f;
			const float openLowerBase = -cfg_.lowerLidRestOpenDeg +
										curEyePitchDeg_ * cfg_.lowerLidPitchTrackGain +
										lowerLift * cfg_.lowerLidSquintLiftDeg;

			float upperOpen = openUpperBase;
			float lowerOpen = openLowerBase;
			const float minUpper = curEyePitchDeg_ + cfg_.scleraMinClearanceDeg;
			const float maxLower = curEyePitchDeg_ - cfg_.scleraMinClearanceDeg * 0.55f;
			if ( upperOpen < minUpper )
				upperOpen = minUpper;
			if ( lowerOpen > maxLower && lowerLift < 0.85f )
				lowerOpen = std::min( lowerOpen, curEyePitchDeg_ - 0.5f );

			const float blinkMeetDeg = curEyePitchDeg_ - 6.f;
			outUpperDeg = upperOpen + ( blinkMeetDeg - upperOpen ) * blinkW;
			outLowerDeg = lowerOpen + ( blinkMeetDeg - lowerOpen ) * ( blinkW * 0.35f );

			s[size_t( FacsActionUnit::UpperLidPitchTrack )] =
				std::clamp( ( outUpperDeg + 30.f ) / 60.f, 0.f, 1.f );
			s[size_t( FacsActionUnit::LowerLidPitchTrack )] =
				std::clamp( ( outLowerDeg + 30.f ) / 60.f, 0.f, 1.f );

			if ( curEyePitchDeg_ > 4.f ) {
				const float upCoupling =
					smoothStep( 4.f, cfg_.eyeMaxPitchDeg, curEyePitchDeg_ ) * cfg_.browGazeCoupling;
				s[size_t( FacsActionUnit::AU1_InnerBrowRaiser )] =
					std::clamp( s[size_t( FacsActionUnit::AU1_InnerBrowRaiser )] + upCoupling, 0.f, 1.f );
				s[size_t( FacsActionUnit::AU2_OuterBrowRaiser )] = std::clamp(
					s[size_t( FacsActionUnit::AU2_OuterBrowRaiser )] + upCoupling * 0.8f, 0.f, 1.f );
			} else if ( curEyePitchDeg_ < -6.f ) {
				const float dnCoupling =
					smoothStep( -6.f, -cfg_.eyeMaxPitchDeg, curEyePitchDeg_ ) * cfg_.browGazeCoupling * 0.6f;
				s[size_t( FacsActionUnit::AU4_BrowLowerer )] =
					std::clamp( s[size_t( FacsActionUnit::AU4_BrowLowerer )] + dnCoupling, 0.f, 1.f );
			}
		};

		solveEyeSide( out.solvedLeft, out.blinkWeightLeft, out.upperLidAngleDegLeft, out.lowerLidAngleDegLeft );
		solveEyeSide( out.solvedRight, out.blinkWeightRight, out.upperLidAngleDegRight,
					  out.lowerLidAngleDegRight );

		if ( out.blinkWeightLeft < 0.05f && out.blinkWeightRight < 0.05f ) {
			const bool clipL = ( out.upperLidAngleDegLeft < curEyePitchDeg_ + 0.5f ) ||
							   ( out.lowerLidAngleDegLeft > curEyePitchDeg_ - 0.1f );
			const bool clipR = ( out.upperLidAngleDegRight < curEyePitchDeg_ + 0.5f ) ||
							   ( out.lowerLidAngleDegRight > curEyePitchDeg_ - 0.1f );
			out.scleraClipDetected = clipL || clipR;
		}

		// 4. Bilabial Sticky-Lip Seal, Elastic Hold & Pop Release (/p/b/m/).
		const float jawOpen = std::max( {
			out.solvedLeft[size_t( FacsActionUnit::AU26_JawDrop )],
			out.solvedRight[size_t( FacsActionUnit::AU26_JawDrop )],
			out.solvedLeft[size_t( FacsActionUnit::AU27_MouthStretch )],
			out.solvedRight[size_t( FacsActionUnit::AU27_MouthStretch )],
		} );
		const float lipPress = std::max( {
			out.solvedLeft[size_t( FacsActionUnit::AU24_LipPressor )],
			out.solvedRight[size_t( FacsActionUnit::AU24_LipPressor )],
			in.bilabialClosureCmd,
			hasAudioDrive_ ? activeAudio_.bilabialClosureViseme : 0.f,
		} );

		stickyPopImpulse_ *= std::exp( -cfg_.stickyLipDecayRateHz * dt );

		if ( lipPress >= cfg_.lipSealEngageThreshold && jawOpen < cfg_.stickyLipBreakJawOpen * 0.85f ) {
			stickyAdhesion_ = std::min( 1.f, stickyAdhesion_ + dt * 16.f + ( lipPress * 0.5f ) );
			lipWasSealed_ = true;
		} else if ( lipWasSealed_ && stickyAdhesion_ > 0.05f ) {
			if ( jawOpen < cfg_.stickyLipBreakJawOpen ) {
				stickyAdhesion_ = std::max( 0.25f, stickyAdhesion_ - dt * 1.5f );
			} else {
				stickyPopImpulse_ = std::clamp( stickyAdhesion_ * ( 0.65f + 0.7f * jawOpen ), 0.f, 1.f );
				stickyAdhesion_ = 0.f;
				lipWasSealed_ = false;
			}
		} else {
			stickyAdhesion_ *= std::exp( -cfg_.stickyLipDecayRateHz * dt );
			if ( stickyAdhesion_ < 0.02f )
				lipWasSealed_ = false;
		}

		const float outerBreak = cfg_.stickyLipBreakJawOpen * 0.65f;
		const float outerPeel = 1.f - smoothStep( outerBreak * 0.5f, outerBreak, jawOpen );
		out.lipSealCenter01 = std::clamp( stickyAdhesion_, 0.f, 1.f );
		out.lipSealOuter01 = std::clamp( stickyAdhesion_ * outerPeel, 0.f, 1.f );
		out.stickyPopImpulse01 = stickyPopImpulse_;

		if ( !lipWasSealed_ && jawOpen > cfg_.stickyLipBreakJawOpen ) {
			const float suppress = 1.f - smoothStep( cfg_.stickyLipBreakJawOpen, 0.55f, jawOpen );
			out.solvedLeft[size_t( FacsActionUnit::AU24_LipPressor )] *= suppress;
			out.solvedRight[size_t( FacsActionUnit::AU24_LipPressor )] *= suppress;
		}

		const float rawPart =
			std::max( jawOpen, std::max( out.solvedLeft[size_t( FacsActionUnit::AU25_LipsPart )],
										 out.solvedRight[size_t( FacsActionUnit::AU25_LipsPart )] ) );
		out.effectiveLipSeparation01 =
			std::clamp( rawPart * ( 1.f - out.lipSealCenter01 ) + stickyPopImpulse_ * 0.22f, 0.f, 1.f );

		out.solvedLeft[size_t( FacsActionUnit::StickyLipSealCenter )] = out.lipSealCenter01;
		out.solvedRight[size_t( FacsActionUnit::StickyLipSealCenter )] = out.lipSealCenter01;
		out.solvedLeft[size_t( FacsActionUnit::StickyLipSealOuter )] = out.lipSealOuter01;
		out.solvedRight[size_t( FacsActionUnit::StickyLipSealOuter )] = out.lipSealOuter01;
		out.solvedLeft[size_t( FacsActionUnit::StickyLipPopBurst )] = stickyPopImpulse_;
		out.solvedRight[size_t( FacsActionUnit::StickyLipPopBurst )] = stickyPopImpulse_;

		const float exertFlare = std::clamp( in.exertion01, 0.f, 1.f ) * 0.45f;
		out.solvedLeft[size_t( FacsActionUnit::AU38_NostrilDilator )] = std::clamp(
			std::max( out.solvedLeft[size_t( FacsActionUnit::AU38_NostrilDilator )], exertFlare ), 0.f, 1.f );
		out.solvedRight[size_t( FacsActionUnit::AU38_NostrilDilator )] = std::clamp(
			std::max( out.solvedRight[size_t( FacsActionUnit::AU38_NostrilDilator )], exertFlare ), 0.f, 1.f );

		// 5. Evaluate Arbitrary Nonlinear Corrective Combo Shapes (AU_i x AU_j).
		std::fill( out.comboLeft.begin(), out.comboLeft.end(), 0.f );
		std::fill( out.comboRight.begin(), out.comboRight.end(), 0.f );
		for ( const auto& r : combos_ ) {
			if ( r.auA >= nAu || r.auB >= nAu || r.comboSlot >= out.comboLeft.size() ||
				 r.comboSlot >= out.comboRight.size() )
				continue;
			const float prodL = out.solvedLeft[r.auA] * out.solvedLeft[r.auB];
			const float prodR = out.solvedRight[r.auA] * out.solvedRight[r.auB];
			out.comboLeft[r.comboSlot] =
				std::clamp( r.gain * ( r.power == 1.f ? prodL : std::pow( prodL, r.power ) ), 0.f, 1.f );
			out.comboRight[r.comboSlot] =
				std::clamp( r.gain * ( r.power == 1.f ? prodR : std::pow( prodR, r.power ) ), 0.f, 1.f );
		}

		// 6. Emit ready-to-apply bone quaternions for eyes & jaw.
		const Quat qYaw =
			engine::animation::quatFromAxisAngle( V3{ 0.f, 0.f, 1.f }, curEyeYawDeg_ * kFacialDegToRad );
		const Quat qPitch =
			engine::animation::quatFromAxisAngle( V3{ 0.f, 1.f, 0.f }, -curEyePitchDeg_ * kFacialDegToRad );
		out.leftEyeRot = engine::animation::quatNormalize( engine::animation::quatMul( qYaw, qPitch ) );
		out.rightEyeRot = out.leftEyeRot;
		out.jawPitchRad = jawOpen * ( 28.0f * kFacialDegToRad );
		out.jawRot = engine::animation::quatFromAxisAngle( V3{ 0.f, 1.f, 0.f }, out.jawPitchRad );
	}

	size_t memoryBytes() const noexcept {
		return sizeof( FacialRigSystem ) + ( curLeft_.capacity() + curRight_.capacity() ) * sizeof( float ) +
			   combos_.capacity() * sizeof( FacsComboRule );
	}
};

} // namespace engine::rigging::frontier
