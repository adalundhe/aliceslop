#pragma once

#include "Engine/Camera/CameraDirector.hpp"
#include "Engine/Core/Config.hpp"
#include "Engine/Core/CoreFile.hpp"
#include "Engine/Core/Effect.hpp"
#include "Engine/Core/EventBus.hpp"
#include "Engine/Core/SimulationTime.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <iomanip>
#include <limits>
#include <simd/simd.h>
#include <span>
#include <sstream>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

namespace engine::cinematics {

// ============================================================================
// Decima-Class Deterministic Cinematic & Facial Performance Sequencer
//
// Ruthlessly memory-compact (>10x smaller than UE 5.9 ULevelSequence):
//  - Zero UObject / per-channel heap overhead; 100% flat contiguous keyframe
//    tracks with exact static_assert byte footprints:
//      FacsKeyframe        =  8 B   TimeDilationKey =  8 B
//      VisemeKeyframe      = 12 B   GazeKeyframe    = 24 B
//      EventTriggerKey     = 32 B   AtmosphereKey   = 40 B
//      AudioCueKey         = 40 B   ActorClipSeg    = 44 B
//      ActorTransformKey   = 64 B   CameraTrackKey  = 88 B
//  - Decima Resource / Instance split: immutable shared SequenceAsset + tiny
//    SequencePlayer instance; ZERO steady-state heap allocations in seek(),
//    step(), and evaluate()
//  - Exact rational tick timebase (24,000,000 ticks/sec) dividing 24 fps film,
//    30/60 fps gameplay, 120 Hz SimulationTime, and NTSC 23.976/59.94 cleanly
//  - Seamless C1/C2 gameplay <-> cutscene camera handoff (Quintic C2 & Bollo
//    Critically-Damped Inertial Spring) integrating directly with CameraDirector
//  - Binary ("OSQ1" + ARM64 CRC32) & Strict RFC 8259 JSON round-trip
// ============================================================================

inline constexpr int64_t kTicksPerSecond = 24'000'000LL;
inline constexpr uint32_t kCompactTicksPerSecond =
	60'000u; // Exact for 24, 25, 30, 48, 50, 60, 120, 240, 1000 fps
inline constexpr int64_t kTicksPerCompactTick =
	kTicksPerSecond / static_cast<int64_t>( kCompactTicksPerSecond );
inline constexpr uint32_t kSequenceBinaryMagic = 0x3151534Fu; // "OSQ1"
inline constexpr uint32_t kSequenceBinaryVersion = 3u;
inline constexpr float kSeqPi = 3.14159265358979323846f;
inline constexpr float kSeqDegToRad = kSeqPi / 180.0f;
inline constexpr float kSeqRadToDeg = 180.0f / kSeqPi;

// Built-in FACS enum vocabulary size & 12-bit binary keyframe encoding ABI limit (0..4095).
inline constexpr uint32_t kBuiltinFacsChannelCount = 53u;
inline constexpr uint32_t kFacsEncodingMaxChannels = 4096u;

// Config-backed lean defaults (overridable via sequencer_config.json; 0 max = unbounded growth!).
inline constexpr uint32_t kDefaultFacsChannels = 64u;
inline constexpr uint32_t kDefaultSequenceActors = 32u;
inline constexpr uint32_t kDefaultActiveClipsPerActor = 4u;
inline constexpr uint32_t kDefaultEventsPerStep = 32u;

#ifndef ORRA_SEQUENCER_EVENT_RING_CAPACITY
#define ORRA_SEQUENCER_EVENT_RING_CAPACITY 256u
#endif
inline constexpr size_t kDefaultEventRingCapacity = ORRA_SEQUENCER_EVENT_RING_CAPACITY;

static_assert( ( kTicksPerSecond % engine::core::SimulationHz ) == 0,
			   "kTicksPerSecond must divide engine::core::SimulationHz evenly" );
static_assert( ( kTicksPerSecond % 24 ) == 0 && ( kTicksPerSecond % 60 ) == 0,
			   "kTicksPerSecond must divide 24 fps and 60 fps evenly" );
static_assert( ( kCompactTicksPerSecond % 24u ) == 0u && ( kCompactTicksPerSecond % 60u ) == 0u &&
				   ( kCompactTicksPerSecond % static_cast<uint32_t>( engine::core::SimulationHz ) ) == 0u,
			   "kCompactTicksPerSecond must divide 24/60/120 Hz evenly" );

enum class SequencerError : uint8_t {
	None = 0,
	BadMagic = 1,
	UnsupportedVersion = 2,
	TruncatedBuffer = 3,
	CorruptChecksum = 4,
	InvalidTrackData = 5,
	JsonParseError = 6,
	UnboundSequence = 7,
};

// ============================================================================
// Exact Rational Frame Rate, Tick Timebase & 8-Byte Smallest-Three Quaternion
// ============================================================================
struct FrameRate {
	uint32_t numerator = 60u;
	uint32_t denominator = 1u;

	static constexpr FrameRate fps24() noexcept { return { 24u, 1u }; }
	static constexpr FrameRate fps23_976() noexcept { return { 24000u, 1001u }; }
	static constexpr FrameRate fps30() noexcept { return { 30u, 1u }; }
	static constexpr FrameRate fps60() noexcept { return { 60u, 1u }; }
	static constexpr FrameRate fps59_94() noexcept { return { 60000u, 1001u }; }
	static constexpr FrameRate sim120Hz() noexcept {
		return { static_cast<uint32_t>( engine::core::SimulationHz ), 1u };
	}

	constexpr double framesPerSecond() const noexcept {
		return ( denominator > 0u ) ? ( static_cast<double>( numerator ) / static_cast<double>( denominator ) )
									: 60.0;
	}

	constexpr double frameDurationSec() const noexcept {
		return ( numerator > 0u ) ? ( static_cast<double>( denominator ) / static_cast<double>( numerator ) )
								  : ( 1.0 / 60.0 );
	}

	constexpr bool operator==( const FrameRate& ) const noexcept = default;
};

struct SequenceTick {
	int64_t value = 0;

	constexpr SequenceTick() noexcept = default;
	constexpr explicit SequenceTick( int64_t ticks ) noexcept : value( ticks ) {}

	static SequenceTick fromSeconds( double seconds ) noexcept {
		if ( std::isnan( seconds ) )
			return SequenceTick( 0 );
		const double scaled = seconds * static_cast<double>( kTicksPerSecond );
		const double clamped =
			std::clamp( scaled, static_cast<double>( std::numeric_limits<int64_t>::min() / 4 ),
						static_cast<double>( std::numeric_limits<int64_t>::max() / 4 ) );
		return SequenceTick( static_cast<int64_t>( std::llround( clamped ) ) );
	}

	static constexpr SequenceTick fromFrame( int64_t frameIndex, FrameRate rate ) noexcept {
		const __int128 num = static_cast<__int128>( frameIndex ) * static_cast<__int128>( kTicksPerSecond ) *
							 static_cast<__int128>( rate.denominator > 0u ? rate.denominator : 1u );
		const __int128 den = static_cast<__int128>( rate.numerator > 0u ? rate.numerator : 60u );
		const __int128 half = ( num >= 0 ) ? ( den / 2 ) : -( den / 2 );
		return SequenceTick( static_cast<int64_t>( ( num + half ) / den ) );
	}

	static constexpr SequenceTick fromSimTicks( int64_t simTicks ) noexcept {
		return SequenceTick( simTicks * ( kTicksPerSecond / engine::core::SimulationHz ) );
	}

	static constexpr SequenceTick fromCompact60k( uint32_t compactTicks ) noexcept {
		return SequenceTick( static_cast<int64_t>( compactTicks ) * kTicksPerCompactTick );
	}

	constexpr uint32_t toCompact60k() const noexcept {
		if ( value <= 0 )
			return 0u;
		const int64_t q = ( value + ( kTicksPerCompactTick / 2 ) ) / kTicksPerCompactTick;
		return static_cast<uint32_t>(
			std::min<int64_t>( q, static_cast<int64_t>( std::numeric_limits<uint32_t>::max() ) ) );
	}

	constexpr double toSeconds() const noexcept {
		return static_cast<double>( value ) / static_cast<double>( kTicksPerSecond );
	}

	constexpr int64_t toFrameFloor( FrameRate rate ) const noexcept {
		const __int128 num = static_cast<__int128>( value ) *
							 static_cast<__int128>( rate.numerator > 0u ? rate.numerator : 60u );
		const __int128 den = static_cast<__int128>( kTicksPerSecond ) *
							 static_cast<__int128>( rate.denominator > 0u ? rate.denominator : 1u );
		if ( num >= 0 )
			return static_cast<int64_t>( num / den );
		return static_cast<int64_t>( ( num - den + 1 ) / den );
	}

	constexpr engine::events::SimTimeNs toSimTimeNs() const noexcept {
		if ( value <= 0 )
			return 0ull;
		const __int128 ns = ( static_cast<__int128>( value ) * 125 ) / 3;
		return static_cast<engine::events::SimTimeNs>( ns );
	}

	constexpr auto operator<=>( const SequenceTick& ) const noexcept = default;
	constexpr SequenceTick operator+( SequenceTick rhs ) const noexcept {
		return SequenceTick( value + rhs.value );
	}
	constexpr SequenceTick operator-( SequenceTick rhs ) const noexcept {
		return SequenceTick( value - rhs.value );
	}
};

// 8-byte smallest-three 20-bit quantized unit quaternion (< 0.0003 deg worst-case angular error across all
// SO(3), exact identity round-trip, 2x smaller than float4; stored as two uint32_t words to preserve 4-byte
// alignment in CameraTrackKey / ActorTransformKey).
struct PackedQuat64 {
	static constexpr uint32_t kCompBits = 20u;
	static constexpr uint64_t kCompMask = ( 1ull << kCompBits ) - 1ull; // 0xFFFFF
	static constexpr int32_t kMaxQ = ( 1 << ( kCompBits - 1u ) ) - 1;	// 524,287 (symmetric: exact 0.0)

	// Bit layout of 64-bit word (uint64_t(hi) << 32 | lo):
	//   bits  0.. 1 : largestIdx (0..3, default 3 => identity (0, 0, 0, 1))
	//   bits  2..21 : signed 20-bit two's complement component 0 in [-524287, +524287]
	//   bits 22..41 : signed 20-bit two's complement component 1 in [-524287, +524287]
	//   bits 42..61 : signed 20-bit two's complement component 2 in [-524287, +524287]
	//   bits 62..63 : reserved (0)
	uint32_t lo = 3u;
	uint32_t hi = 0u;

	[[nodiscard]] static constexpr int32_t signExtend20( uint64_t raw ) noexcept {
		const uint32_t v = static_cast<uint32_t>( raw & kCompMask );
		return ( ( v & ( 1u << ( kCompBits - 1u ) ) ) != 0u )
				   ? static_cast<int32_t>( v | ~static_cast<uint32_t>( kCompMask ) )
				   : static_cast<int32_t>( v );
	}

	static PackedQuat64 pack( simd_quatf q ) noexcept {
		const double qx = static_cast<double>( q.vector.x );
		const double qy = static_cast<double>( q.vector.y );
		const double qz = static_cast<double>( q.vector.z );
		const double qw = static_cast<double>( q.vector.w );
		const double lenSq = qx * qx + qy * qy + qz * qz + qw * qw;
		double comp[4] = { 0.0, 0.0, 0.0, 1.0 };
		if ( std::isfinite( lenSq ) && lenSq >= 1e-12 ) {
			const double invLen = 1.0 / std::sqrt( lenSq );
			comp[0] = qx * invLen;
			comp[1] = qy * invLen;
			comp[2] = qz * invLen;
			comp[3] = qw * invLen;
		}
		uint32_t best = 0u;
		double bestAbs = std::fabs( comp[0] );
		for ( uint32_t i = 1u; i < 4u; ++i ) {
			const double av = std::fabs( comp[i] );
			if ( av > bestAbs ) {
				bestAbs = av;
				best = i;
			}
		}
		if ( comp[best] < 0.0 ) {
			for ( double& v : comp )
				v = -v;
		}
		constexpr double kScale = static_cast<double>( kMaxQ ) * 1.41421356237309504880;
		uint64_t bits = static_cast<uint64_t>( best & 3u );
		uint32_t shift = 2u;
		for ( uint32_t i = 0u; i < 4u; ++i ) {
			if ( i == best )
				continue;
			const double scaled =
				std::clamp( comp[i] * kScale, -static_cast<double>( kMaxQ ), static_cast<double>( kMaxQ ) );
			const int32_t qi = static_cast<int32_t>( std::llround( scaled ) );
			bits |= ( static_cast<uint64_t>( static_cast<uint32_t>( qi ) ) & kCompMask ) << shift;
			shift += kCompBits;
		}
		return PackedQuat64{ static_cast<uint32_t>( bits & 0xFFFFFFFFull ),
							 static_cast<uint32_t>( bits >> 32u ) };
	}

	simd_quatf unpack() const noexcept {
		const uint64_t bits = static_cast<uint64_t>( lo ) | ( static_cast<uint64_t>( hi ) << 32u );
		constexpr double kInvScale = 0.70710678118654752440 / static_cast<double>( kMaxQ );
		const double vals[3] = {
			static_cast<double>( std::clamp( signExtend20( bits >> 2u ), -kMaxQ, kMaxQ ) ) * kInvScale,
			static_cast<double>( std::clamp( signExtend20( bits >> 22u ), -kMaxQ, kMaxQ ) ) * kInvScale,
			static_cast<double>( std::clamp( signExtend20( bits >> 42u ), -kMaxQ, kMaxQ ) ) * kInvScale,
		};
		const double sq = vals[0] * vals[0] + vals[1] * vals[1] + vals[2] * vals[2];
		const double missing = std::sqrt( std::max( 0.0, 1.0 - sq ) );
		double comp[4]{};
		const uint32_t best = static_cast<uint32_t>( bits & 3ull );
		int k = 0;
		for ( uint32_t i = 0u; i < 4u; ++i )
			comp[i] = ( i == best ) ? missing : vals[k++];
		const double lenSq =
			comp[0] * comp[0] + comp[1] * comp[1] + comp[2] * comp[2] + comp[3] * comp[3];
		const double invLen = ( lenSq > 1e-18 ) ? ( 1.0 / std::sqrt( lenSq ) ) : 1.0;
		return simd_quaternion( static_cast<float>( comp[0] * invLen ), static_cast<float>( comp[1] * invLen ),
								static_cast<float>( comp[2] * invLen ), static_cast<float>( comp[3] * invLen ) );
	}
};
static_assert( sizeof( PackedQuat64 ) == 8 );
static_assert( alignof( PackedQuat64 ) <= 4 );
static_assert( std::is_trivially_copyable_v<PackedQuat64> );

enum class PlaybackMode : uint8_t {
	Once = 0,
	Loop = 1,
	PingPong = 2,
	HoldEnd = 3,
};

enum class CameraInterpMode : uint8_t {
	CatmullRom = 0,
	CubicHermite = 1,
	Linear = 2,
	HardCut = 3,
};

enum class HandoffBlendMode : uint8_t {
	QuinticC2 = 0,
	InertialSpringC1 = 1,
};

enum class HandoffPhase : uint8_t {
	Inactive = 0,
	BlendingIn = 1,
	CutsceneFull = 2,
	BlendingOut = 3,
};

enum class EventFirePolicy : uint8_t {
	OncePerRun = 0,				// Never double-fires even after scrub-back + replay until reset()
	OncePerForwardCrossing = 1, // Re-arms on scrub-back past event so forward re-crossing fires once
};

enum class EventDispatchMode : uint8_t {
	Staged = 0,	   // Uses EventBus::tryPublish (0 heap allocs on pre-registered channels)
	Immediate = 1, // Uses EventBus::publishImmediate
};

// ============================================================================
// Typed Cross-System EventBus Payloads (Trivially Copyable, Zero-Alloc Ring)
// ============================================================================
struct SequenceAudioCueEvent {
	static constexpr size_t kRingCapacity = kDefaultEventRingCapacity;
	uint32_t sequenceId = 0u;
	uint32_t cueId = 0u;
	uint64_t audioAssetHash = 0ull;
	uint32_t actorId = 0u;
	int64_t sequenceTick = 0;
	float volume = 1.0f;
	float pitch = 1.0f;
	float spatialBlend = 1.0f;
	float worldPosCm[3]{ 0.0f, 0.0f, 0.0f };
};
static_assert( std::is_trivially_copyable_v<SequenceAudioCueEvent> );

struct SequenceTriggerEvent {
	static constexpr size_t kRingCapacity = kDefaultEventRingCapacity;
	uint32_t sequenceId = 0u;
	uint32_t eventId = 0u;
	uint32_t categoryId = 0u;
	uint32_t actorId = 0u;
	int64_t sequenceTick = 0;
	float param0 = 0.0f;
	float param1 = 0.0f;
	float param2 = 0.0f;
	uint32_t flags = 0u;
};
static_assert( std::is_trivially_copyable_v<SequenceTriggerEvent> );

// ============================================================================
// Mirrored Config Schema (Engine/Config/Cinematics/sequencer_config.json)
// ============================================================================
struct SequencerConfig {
	uint32_t defaultFpsNum = 60u;
	uint32_t defaultFpsDen = 1u;
	float defaultBlendInSec = 0.65f;
	float defaultBlendOutSec = 0.75f;
	float defaultHandoffSpringOmega = 11.0f;
	float minTimeDilation = 0.05f;
	float maxTimeDilation = 4.0f;
	float defaultVisemeAnticipationSec = 0.055f;
	float defaultVisemeReleaseSec = 0.075f;
	float bilabialDominanceBoost = 1.65f;
	float maxEyeYawDeg = 35.0f;
	float maxEyePitchUpDeg = 20.0f;
	float maxEyePitchDownDeg = 25.0f;
	float blinkMaskThreshold = 0.35f;
	float eyelidGazeCoupling = 0.32f;
	float restingBlinkIntervalSec = 3.8f;
	float restingBlinkDurationSec = 0.16f;
	float restingBreathHz = 0.24f;
	uint32_t defaultFacsChannels = kDefaultFacsChannels;
	uint32_t maxFacsChannels = 0u; // 0 = unbounded (up to 4,096 12-bit keyframe encoding ABI)
	uint32_t initialSequenceActors = kDefaultSequenceActors;
	uint32_t maxSequenceActors = 0u; // 0 = unbounded
	uint32_t initialActiveClipsPerActor = kDefaultActiveClipsPerActor;
	uint32_t maxActiveClipsPerActor = 0u; // 0 = unbounded
	uint32_t initialEventsPerStep = kDefaultEventsPerStep;
	uint32_t maxEventsPerStep = 0u; // 0 = unbounded
	uint32_t eventRingCapacity = static_cast<uint32_t>( kDefaultEventRingCapacity );
	engine::events::DomainId eventSourceDomain = 9u;

	[[nodiscard]] static engine::core::ConfigResult<SequencerConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		SequencerConfig cfg{};
		cfg.defaultFpsNum = r.requireUint( "default_fps_num", 1u, 120000u );
		cfg.defaultFpsDen = r.requireUint( "default_fps_den", 1u, 10000u );
		cfg.defaultBlendInSec = r.requireFloat( "default_blend_in_sec", 0.0f, 30.0f );
		cfg.defaultBlendOutSec = r.requireFloat( "default_blend_out_sec", 0.0f, 30.0f );
		cfg.defaultHandoffSpringOmega = r.requireFloat( "default_handoff_spring_omega", 0.5f, 100.0f );
		cfg.minTimeDilation = r.requireFloat( "min_time_dilation", 0.001f, 1.0f );
		cfg.maxTimeDilation = r.requireFloat( "max_time_dilation", 1.0f, 32.0f );
		cfg.defaultVisemeAnticipationSec = r.requireFloat( "default_viseme_anticipation_sec", 0.005f, 0.5f );
		cfg.defaultVisemeReleaseSec = r.requireFloat( "default_viseme_release_sec", 0.005f, 0.5f );
		cfg.bilabialDominanceBoost = r.requireFloat( "bilabial_dominance_boost", 0.5f, 4.0f );
		cfg.maxEyeYawDeg = r.requireFloat( "max_eye_yaw_deg", 5.0f, 60.0f );
		cfg.maxEyePitchUpDeg = r.requireFloat( "max_eye_pitch_up_deg", 5.0f, 45.0f );
		cfg.maxEyePitchDownDeg = r.requireFloat( "max_eye_pitch_down_deg", 5.0f, 45.0f );
		cfg.blinkMaskThreshold = r.requireFloat( "blink_mask_threshold", 0.05f, 0.95f );
		cfg.eyelidGazeCoupling = r.requireFloat( "eyelid_gaze_coupling", 0.0f, 1.0f );
		cfg.restingBlinkIntervalSec = r.requireFloat( "resting_blink_interval_sec", 0.5f, 20.0f );
		cfg.restingBlinkDurationSec = r.requireFloat( "resting_blink_duration_sec", 0.05f, 1.0f );
		cfg.restingBreathHz = r.requireFloat( "resting_breath_hz", 0.05f, 2.0f );
		cfg.defaultFacsChannels =
			r.requireUint( "default_facs_channels", kBuiltinFacsChannelCount, kFacsEncodingMaxChannels );
		cfg.maxFacsChannels = r.requireUint( "max_facs_channels", 0u, kFacsEncodingMaxChannels );
		cfg.initialSequenceActors = r.requireUint( "initial_sequence_actors", 1u, 65536u );
		cfg.maxSequenceActors = r.requireUint( "max_sequence_actors", 0u, 1048576u );
		cfg.initialActiveClipsPerActor = r.requireUint( "initial_active_clips_per_actor", 1u, 1024u );
		cfg.maxActiveClipsPerActor = r.requireUint( "max_active_clips_per_actor", 0u, 65536u );
		cfg.initialEventsPerStep = r.requireUint( "initial_events_per_step", 1u, 65536u );
		cfg.maxEventsPerStep = r.requireUint( "max_events_per_step", 0u, 1048576u );
		cfg.eventRingCapacity = r.requireUint( "event_ring_capacity", 16u, 65536u );
		cfg.eventSourceDomain =
			static_cast<engine::events::DomainId>( r.requireUint( "event_source_domain", 0u, 63u ) );
		if ( r.ok() && cfg.minTimeDilation > cfg.maxTimeDilation ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "max_time_dilation",
					"min_time_dilation must be <= max_time_dilation" );
		}
		if ( r.ok() && cfg.maxFacsChannels > 0u && cfg.maxFacsChannels < kBuiltinFacsChannelCount ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "max_facs_channels",
					"non-zero max_facs_channels must be >= 53 (built-in FACS vocabulary)" );
		}
		if ( r.ok() && ( cfg.eventRingCapacity & ( cfg.eventRingCapacity - 1u ) ) != 0u ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "event_ring_capacity",
					"event_ring_capacity must be a power of two" );
		}
		if ( auto st = r.finishStrict(); !st )
			return engine::core::configErr<SequencerConfig>( std::move( st ).error() );
		return engine::core::configOk<SequencerConfig>( std::move( cfg ) );
	}

	[[nodiscard]] static engine::core::ConfigResult<const SequencerConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<SequencerConfig>( "Cinematics/Sequencer" );
	}
};

// ============================================================================
// FACS Blendshape Channels & Co-Articulated Lip-Sync Viseme Vocabulary
// ============================================================================
enum class FacsChannel : uint8_t {
	BrowInnerUp = 0,
	BrowDownLeft = 1,
	BrowDownRight = 2,
	BrowOuterUpLeft = 3,
	BrowOuterUpRight = 4,
	EyeBlinkLeft = 5,
	EyeBlinkRight = 6,
	EyeWideLeft = 7,
	EyeWideRight = 8,
	EyeSquintLeft = 9,
	EyeSquintRight = 10,
	EyeLookUpLeft = 11,
	EyeLookUpRight = 12,
	EyeLookDownLeft = 13,
	EyeLookDownRight = 14,
	EyeLookInLeft = 15,
	EyeLookInRight = 16,
	EyeLookOutLeft = 17,
	EyeLookOutRight = 18,
	CheekPuff = 19,
	CheekSquintLeft = 20,
	CheekSquintRight = 21,
	NoseSneerLeft = 22,
	NoseSneerRight = 23,
	JawOpen = 24,
	JawForward = 25,
	JawLeft = 26,
	JawRight = 27,
	MouthClose = 28,
	MouthFunnel = 29,
	MouthPucker = 30,
	MouthLeft = 31,
	MouthRight = 32,
	MouthSmileLeft = 33,
	MouthSmileRight = 34,
	MouthFrownLeft = 35,
	MouthFrownRight = 36,
	MouthDimpleLeft = 37,
	MouthDimpleRight = 38,
	MouthStretchLeft = 39,
	MouthStretchRight = 40,
	MouthRollLower = 41,
	MouthRollUpper = 42,
	MouthShrugLower = 43,
	MouthShrugUpper = 44,
	MouthPressLeft = 45,
	MouthPressRight = 46,
	MouthLowerDownLeft = 47,
	MouthLowerDownRight = 48,
	MouthUpperUpLeft = 49,
	MouthUpperUpRight = 50,
	NostrilFlare = 51,
	TongueOut = 52,
};

enum class Viseme : uint8_t {
	Silence = 0,
	AA = 1,
	AE = 2,
	AH = 3,
	AO = 4,
	AW = 5,
	AY = 6,
	BMP = 7,
	ChJSh = 8,
	DTN = 9,
	EH = 10,
	ER = 11,
	FV = 12,
	GKNG = 13,
	IH = 14,
	IY = 15,
	L = 16,
	OW = 17,
	OY = 18,
	R = 19,
	SZ = 20,
	TH = 21,
	UH = 22,
	UW = 23,
	W = 24,
	Count = 25,
};
inline constexpr uint32_t kVisemeCount = static_cast<uint32_t>( Viseme::Count );

// ============================================================================
// Quantization Helpers for Compact Flat Track Keyframes
// ============================================================================
namespace detail {

inline uint16_t quantU16( float x, float maxVal ) noexcept {
	const float u = std::clamp( x / std::max( maxVal, 1e-6f ), 0.0f, 1.0f );
	return static_cast<uint16_t>( std::lrintf( u * 65535.0f ) );
}

inline float dequantU16( uint16_t q, float maxVal ) noexcept {
	return ( static_cast<float>( q ) * ( 1.0f / 65535.0f ) ) * maxVal;
}

inline uint8_t quantU8( float x ) noexcept {
	return static_cast<uint8_t>( std::lrintf( std::clamp( x, 0.0f, 1.0f ) * 255.0f ) );
}

inline float dequantU8( uint8_t q ) noexcept {
	return static_cast<float>( q ) * ( 1.0f / 255.0f );
}

inline uint16_t quantFixedU16( float x, float scale ) noexcept {
	return static_cast<uint16_t>( std::lrintf( std::clamp( x * scale, 0.0f, 65535.0f ) ) );
}

inline int16_t quantFixedS16( float x, float scale ) noexcept {
	return static_cast<int16_t>( std::lrintf( std::clamp( x * scale, -32767.0f, 32767.0f ) ) );
}

inline void storeVec3( float dst[3], simd_float3 v ) noexcept {
	dst[0] = v.x;
	dst[1] = v.y;
	dst[2] = v.z;
}

inline simd_float3 loadVec3( const float src[3] ) noexcept {
	return simd_float3{ src[0], src[1], src[2] };
}

} // namespace detail

// ============================================================================
// Ruthlessly Memory-Compact Flat Keyframe Structures (Exact Byte Sizes!)
// ============================================================================

// 8 bytes (vs UE 5.9 32+ B FMovieSceneDoubleValue + UObject track overhead)
struct TimeDilationKey {
	uint32_t time60k = 0u;
	uint16_t scaleFixed1024 = 1024u; // 1.0 == 1024, range [0..64x]
	uint8_t smooth = 1u;
	uint8_t pad = 0u;

	SequenceTick time() const noexcept { return SequenceTick::fromCompact60k( time60k ); }
	float scale() const noexcept { return static_cast<float>( scaleFixed1024 ) * ( 1.0f / 1024.0f ); }

	static TimeDilationKey make( SequenceTick t, float s, bool sm ) noexcept {
		return TimeDilationKey{ t.toCompact60k(), detail::quantFixedU16( s, 1024.0f ),
								static_cast<uint8_t>( sm ? 1u : 0u ), 0u };
	}
};
static_assert( sizeof( TimeDilationKey ) == 8 );

// 88 bytes (vs UE 5.9 416 B across 13 separate double/float camera channels + ~25 KiB UObjects!)
struct CameraTrackKey {
	int64_t timeTicks = 0; // Exact 24M ticks/sec (NTSC & film exact!)
	float posCm[3]{ 0.0f, 0.0f, 150.0f };
	float inTanCmPerSec[3]{ 0.0f, 0.0f, 0.0f };
	float outTanCmPerSec[3]{ 0.0f, 0.0f, 0.0f };
	PackedQuat64 rotation{};
	PackedQuat64 squadTangent{};
	float focusDistanceCm = 350.0f;
	float focalInTanMmPerSec = 0.0f;
	float focalOutTanMmPerSec = 0.0f;
	uint16_t focalLength_x64 = 35u * 64u;
	uint16_t sensorWidth_x256 = 36u * 256u;
	uint16_t aperture_x1024 = 2867u; // ~2.8
	int16_t exposure_x1024 = 0;
	uint16_t nearCm_x64 = 128u; // 2.0 cm
	uint16_t far10m = 100u;		// 1000 m = 100,000 cm
	uint16_t shotId = 0u;
	uint8_t interpMode = 0u;
	uint8_t isCutBoundary = 0u;

	SequenceTick time() const noexcept { return SequenceTick( timeTicks ); }
	simd_float3 positionCm() const noexcept { return detail::loadVec3( posCm ); }
	simd_float3 inTangentCmPerSec() const noexcept { return detail::loadVec3( inTanCmPerSec ); }
	simd_float3 outTangentCmPerSec() const noexcept { return detail::loadVec3( outTanCmPerSec ); }
	CameraInterpMode mode() const noexcept { return static_cast<CameraInterpMode>( interpMode ); }
	float exposureEv100() const noexcept { return static_cast<float>( exposure_x1024 ) * ( 1.0f / 1024.0f ); }

	engine::camera::CameraLens lens() const noexcept {
		engine::camera::CameraLens l{};
		l.focalLengthMm = static_cast<float>( focalLength_x64 ) * ( 1.0f / 64.0f );
		l.sensorWidthMm = static_cast<float>( sensorWidth_x256 ) * ( 1.0f / 256.0f );
		l.apertureFStop = static_cast<float>( aperture_x1024 ) * ( 1.0f / 1024.0f );
		l.focusDistanceCm = focusDistanceCm;
		l.nearPlaneCm = static_cast<float>( nearCm_x64 ) * ( 1.0f / 64.0f );
		l.farPlaneCm = static_cast<float>( far10m ) * 1000.0f;
		return l;
	}

	void setLens( const engine::camera::CameraLens& l ) noexcept {
		focalLength_x64 = detail::quantFixedU16( l.focalLengthMm, 64.0f );
		sensorWidth_x256 = detail::quantFixedU16( l.sensorWidthMm, 256.0f );
		aperture_x1024 = detail::quantFixedU16( l.apertureFStop, 1024.0f );
		focusDistanceCm = l.focusDistanceCm;
		nearCm_x64 = detail::quantFixedU16( l.nearPlaneCm, 64.0f );
		far10m = detail::quantFixedU16( l.farPlaneCm, 0.001f );
	}
};
static_assert( sizeof( CameraTrackKey ) == 88 );

// 8 bytes per FACS blendshape keyframe (supports up to 4,096 FACS blendshapes via 12-bit channel ID!)
struct FacsKeyframe {
	uint32_t time60k = 0u;
	// Bits [0..11]: channel (0..4095), bit 12: smooth, bits [13..19]: 7-bit overrideWeight [0..127],
	// bits [20..31]: 12-bit value [0..4095] (< 0.00013 max quantization error).
	uint32_t packedPayload = 0u;

	SequenceTick time() const noexcept { return SequenceTick::fromCompact60k( time60k ); }
	uint16_t channel() const noexcept { return static_cast<uint16_t>( packedPayload & 0xFFFu ); }
	bool smooth() const noexcept { return ( ( packedPayload >> 12u ) & 1u ) != 0u; }
	float overrideWeight() const noexcept {
		return static_cast<float>( ( packedPayload >> 13u ) & 0x7Fu ) * ( 1.0f / 127.0f );
	}
	float value() const noexcept {
		return static_cast<float>( ( packedPayload >> 20u ) & 0xFFFu ) * ( 1.0f / 4095.0f );
	}

	static FacsKeyframe make( SequenceTick t, uint16_t ch, float val, float ovWeight, bool sm ) noexcept {
		const uint32_t ch12 = static_cast<uint32_t>( ch ) & 0xFFFu;
		const uint32_t ov7 =
			static_cast<uint32_t>( std::lrintf( std::clamp( ovWeight, 0.0f, 1.0f ) * 127.0f ) ) & 0x7Fu;
		const uint32_t v12 =
			static_cast<uint32_t>( std::lrintf( std::clamp( val, 0.0f, 1.0f ) * 4095.0f ) ) & 0xFFFu;
		const uint32_t packed = ch12 | ( sm ? ( 1u << 12u ) : 0u ) | ( ov7 << 13u ) | ( v12 << 20u );
		return FacsKeyframe{ t.toCompact60k(), packed };
	}
};
static_assert( sizeof( FacsKeyframe ) == 8 );

// 12 bytes per lip-sync phoneme viseme keyframe!
struct VisemeKeyframe {
	uint32_t time60k = 0u;
	uint8_t viseme = 0u;
	uint8_t intensityU8 = 255u;
	uint16_t holdTenthMs = 450u; // 0.1 ms units up to 6.55 s
	uint16_t antTenthMs = 0u;
	uint16_t relTenthMs = 0u;

	SequenceTick time() const noexcept { return SequenceTick::fromCompact60k( time60k ); }
	Viseme visemeId() const noexcept { return static_cast<Viseme>( viseme ); }
	float intensity() const noexcept { return detail::dequantU8( intensityU8 ); }
	float holdSec() const noexcept { return static_cast<float>( holdTenthMs ) * 1e-4f; }
	float anticipationSec() const noexcept { return static_cast<float>( antTenthMs ) * 1e-4f; }
	float releaseSec() const noexcept { return static_cast<float>( relTenthMs ) * 1e-4f; }

	static VisemeKeyframe make( SequenceTick t, Viseme v, float intensity, float holdS, float antS,
								float relS ) noexcept {
		return VisemeKeyframe{ t.toCompact60k(),
							   static_cast<uint8_t>( v ),
							   detail::quantU8( intensity ),
							   detail::quantFixedU16( holdS, 10000.0f ),
							   detail::quantFixedU16( antS, 10000.0f ),
							   detail::quantFixedU16( relS, 10000.0f ) };
	}
};
static_assert( sizeof( VisemeKeyframe ) == 12 );

// 24 bytes per eye-gaze keyframe!
struct GazeKeyframe {
	uint32_t time60k = 0u;
	float targetWorldPosCm[3]{ 200.0f, 0.0f, 160.0f };
	uint16_t gazeWeightU16 = 65535u;
	uint16_t headFollowU16 = 22937u;
	uint8_t blinkMaskU8 = 230u;
	uint8_t isCutBoundary = 0u;
	uint16_t pad = 0u;

	SequenceTick time() const noexcept { return SequenceTick::fromCompact60k( time60k ); }
	simd_float3 targetPosCm() const noexcept { return detail::loadVec3( targetWorldPosCm ); }
	float gazeWeight() const noexcept { return detail::dequantU16( gazeWeightU16, 1.0f ); }
	float headFollowWeight() const noexcept { return detail::dequantU16( headFollowU16, 1.0f ); }
	float blinkMaskStrength() const noexcept { return detail::dequantU8( blinkMaskU8 ); }

	static GazeKeyframe make( SequenceTick t, simd_float3 pos, float gw, float hw, float bm,
							  bool cut ) noexcept {
		GazeKeyframe k{};
		k.time60k = t.toCompact60k();
		detail::storeVec3( k.targetWorldPosCm, pos );
		k.gazeWeightU16 = detail::quantU16( gw, 1.0f );
		k.headFollowU16 = detail::quantU16( hw, 1.0f );
		k.blinkMaskU8 = detail::quantU8( bm );
		k.isCutBoundary = cut ? 1u : 0u;
		return k;
	}
};
static_assert( sizeof( GazeKeyframe ) == 24 );

inline constexpr uint32_t kAtmoMaskTimeOfDay = 1u << 0u;
inline constexpr uint32_t kAtmoMaskSunSky = 1u << 1u;
inline constexpr uint32_t kAtmoMaskFog = 1u << 2u;
inline constexpr uint32_t kAtmoMaskWeather = 1u << 3u;
inline constexpr uint32_t kAtmoMaskWetness = 1u << 4u;
inline constexpr uint32_t kAtmoMaskAll = 0x1Fu;

struct AtmosphereState {
	float timeOfDayHours = 12.0f;
	float sunIntensityScale = 1.0f;
	simd_float3 sunColorTint{ 1.0f, 1.0f, 1.0f };
	simd_float3 skyMoodTint{ 1.0f, 1.0f, 1.0f };
	float fogDensity = 0.0f;
	float fogHeightFalloff = 0.02f;
	float rainIntensity = 0.0f;
	float stormIntensity = 0.0f;
	float windSpeedMps = 2.0f;
	float cloudCoverage = 0.35f;
	float wetness = 0.0f;
};

// 40 bytes per full lighting/weather/atmosphere override keyframe!
struct AtmosphereKeyframe {
	uint32_t time60k = 0u;
	uint16_t timeOfDay_x1024 = 12u * 1024u;
	uint16_t sunIntensity_x1024 = 1024u;
	uint16_t sunColor_x4096[3]{ 4096u, 4096u, 4096u };
	uint16_t skyMood_x4096[3]{ 4096u, 4096u, 4096u };
	uint16_t fogDensity_x4096 = 0u;
	uint16_t fogFalloff_x4096 = 82u;
	uint16_t rainU16 = 0u;
	uint16_t stormU16 = 0u;
	uint16_t wind_x256 = 512u;
	uint16_t cloudU16 = 22937u;
	uint16_t wetnessU16 = 0u;
	uint16_t overrideWeightU16 = 65535u;
	uint8_t domainMask = static_cast<uint8_t>( kAtmoMaskAll );
	uint8_t pad[3]{};

	SequenceTick time() const noexcept { return SequenceTick::fromCompact60k( time60k ); }
	float overrideWeight() const noexcept { return detail::dequantU16( overrideWeightU16, 1.0f ); }

	AtmosphereState unpackState() const noexcept {
		AtmosphereState s{};
		s.timeOfDayHours = static_cast<float>( timeOfDay_x1024 ) * ( 1.0f / 1024.0f );
		s.sunIntensityScale = static_cast<float>( sunIntensity_x1024 ) * ( 1.0f / 1024.0f );
		s.sunColorTint = simd_float3{ static_cast<float>( sunColor_x4096[0] ) * ( 1.0f / 4096.0f ),
									  static_cast<float>( sunColor_x4096[1] ) * ( 1.0f / 4096.0f ),
									  static_cast<float>( sunColor_x4096[2] ) * ( 1.0f / 4096.0f ) };
		s.skyMoodTint = simd_float3{ static_cast<float>( skyMood_x4096[0] ) * ( 1.0f / 4096.0f ),
									 static_cast<float>( skyMood_x4096[1] ) * ( 1.0f / 4096.0f ),
									 static_cast<float>( skyMood_x4096[2] ) * ( 1.0f / 4096.0f ) };
		s.fogDensity = static_cast<float>( fogDensity_x4096 ) * ( 1.0f / 4096.0f );
		s.fogHeightFalloff = static_cast<float>( fogFalloff_x4096 ) * ( 1.0f / 4096.0f );
		s.rainIntensity = detail::dequantU16( rainU16, 1.0f );
		s.stormIntensity = detail::dequantU16( stormU16, 1.0f );
		s.windSpeedMps = static_cast<float>( wind_x256 ) * ( 1.0f / 256.0f );
		s.cloudCoverage = detail::dequantU16( cloudU16, 1.0f );
		s.wetness = detail::dequantU16( wetnessU16, 1.0f );
		return s;
	}

	static AtmosphereKeyframe make( SequenceTick t, const AtmosphereState& s, float ovW,
									uint32_t mask ) noexcept {
		AtmosphereKeyframe k{};
		k.time60k = t.toCompact60k();
		float h = std::fmod( s.timeOfDayHours, 24.0f );
		if ( h < 0.0f )
			h += 24.0f;
		k.timeOfDay_x1024 = detail::quantFixedU16( h, 1024.0f );
		k.sunIntensity_x1024 = detail::quantFixedU16( s.sunIntensityScale, 1024.0f );
		k.sunColor_x4096[0] = detail::quantFixedU16( s.sunColorTint.x, 4096.0f );
		k.sunColor_x4096[1] = detail::quantFixedU16( s.sunColorTint.y, 4096.0f );
		k.sunColor_x4096[2] = detail::quantFixedU16( s.sunColorTint.z, 4096.0f );
		k.skyMood_x4096[0] = detail::quantFixedU16( s.skyMoodTint.x, 4096.0f );
		k.skyMood_x4096[1] = detail::quantFixedU16( s.skyMoodTint.y, 4096.0f );
		k.skyMood_x4096[2] = detail::quantFixedU16( s.skyMoodTint.z, 4096.0f );
		k.fogDensity_x4096 = detail::quantFixedU16( s.fogDensity, 4096.0f );
		k.fogFalloff_x4096 = detail::quantFixedU16( s.fogHeightFalloff, 4096.0f );
		k.rainU16 = detail::quantU16( s.rainIntensity, 1.0f );
		k.stormU16 = detail::quantU16( s.stormIntensity, 1.0f );
		k.wind_x256 = detail::quantFixedU16( s.windSpeedMps, 256.0f );
		k.cloudU16 = detail::quantU16( s.cloudCoverage, 1.0f );
		k.wetnessU16 = detail::quantU16( s.wetness, 1.0f );
		k.overrideWeightU16 = detail::quantU16( ovW, 1.0f );
		k.domainMask = static_cast<uint8_t>( mask & kAtmoMaskAll );
		return k;
	}
};
static_assert( sizeof( AtmosphereKeyframe ) == 40 );

// 40 bytes per exact-tick spatial audio cue!
struct AudioCueKey {
	int64_t timeTicks = 0;
	uint64_t audioAssetHash = 0ull;
	float worldPosCm[3]{ 0.0f, 0.0f, 0.0f };
	uint32_t cueId = 0u;
	uint16_t actorId = 0u;
	uint16_t volume_x4096 = 4096u;
	uint16_t pitch_x4096 = 4096u;
	uint8_t spatialU8 = 255u;
	uint8_t firePolicy = static_cast<uint8_t>( EventFirePolicy::OncePerForwardCrossing );

	SequenceTick time() const noexcept { return SequenceTick( timeTicks ); }
	EventFirePolicy policy() const noexcept { return static_cast<EventFirePolicy>( firePolicy ); }
	float volume() const noexcept { return static_cast<float>( volume_x4096 ) * ( 1.0f / 4096.0f ); }
	float pitch() const noexcept { return static_cast<float>( pitch_x4096 ) * ( 1.0f / 4096.0f ); }
	float spatialBlend() const noexcept { return detail::dequantU8( spatialU8 ); }
};
static_assert( sizeof( AudioCueKey ) == 40 );

// 32 bytes per exact-tick typed EventBus trigger!
struct EventTriggerKey {
	int64_t timeTicks = 0;
	uint32_t eventId = 0u;
	float param0 = 0.0f;
	float param1 = 0.0f;
	float param2 = 0.0f;
	uint16_t categoryId = 0u;
	uint16_t actorId = 0u;
	uint16_t flags = 0u;
	uint8_t firePolicy = static_cast<uint8_t>( EventFirePolicy::OncePerRun );
	uint8_t pad = 0u;

	SequenceTick time() const noexcept { return SequenceTick( timeTicks ); }
	EventFirePolicy policy() const noexcept { return static_cast<EventFirePolicy>( firePolicy ); }
};
static_assert( sizeof( EventTriggerKey ) == 32 );

// 64 bytes (half an Apple Silicon cache line) per actor root transform keyframe!
struct ActorTransformKey {
	uint32_t time60k = 0u;
	float posCm[3]{ 0.0f, 0.0f, 0.0f };
	float inTanCmPerSec[3]{ 0.0f, 0.0f, 0.0f };
	float outTanCmPerSec[3]{ 0.0f, 0.0f, 0.0f };
	PackedQuat64 rotation{};
	PackedQuat64 squadTangent{};
	uint16_t scale_x256[3]{ 256u, 256u, 256u };
	uint8_t isCutBoundary = 0u;
	uint8_t pad = 0u;

	SequenceTick time() const noexcept { return SequenceTick::fromCompact60k( time60k ); }
	simd_float3 positionCm() const noexcept { return detail::loadVec3( posCm ); }
	simd_float3 inTangentCmPerSec() const noexcept { return detail::loadVec3( inTanCmPerSec ); }
	simd_float3 outTangentCmPerSec() const noexcept { return detail::loadVec3( outTanCmPerSec ); }
	simd_float3 scale() const noexcept {
		return simd_float3{ static_cast<float>( scale_x256[0] ) * ( 1.0f / 256.0f ),
							static_cast<float>( scale_x256[1] ) * ( 1.0f / 256.0f ),
							static_cast<float>( scale_x256[2] ) * ( 1.0f / 256.0f ) };
	}
};
static_assert( sizeof( ActorTransformKey ) == 64 );

// 44 bytes per actor skeletal animation clip segment!
struct ActorClipSegment {
	engine::core::Uuid clipUuid{};
	uint32_t startTick60k = 0u;
	uint32_t endTick60k = 0u;
	uint32_t clipId = 0u;
	float clipStartSec = 0.0f;
	uint16_t playRate_x1024 = 1024u;
	uint16_t blendInMs = 150u;
	uint16_t blendOutMs = 150u;
	uint16_t weightU16 = 65535u;
	uint8_t looping = 0u;
	uint8_t pad[3]{};

	SequenceTick startTick() const noexcept { return SequenceTick::fromCompact60k( startTick60k ); }
	SequenceTick endTick() const noexcept { return SequenceTick::fromCompact60k( endTick60k ); }
	float playRate() const noexcept { return static_cast<float>( playRate_x1024 ) * ( 1.0f / 1024.0f ); }
	float blendInSec() const noexcept { return static_cast<float>( blendInMs ) * 1e-3f; }
	float blendOutSec() const noexcept { return static_cast<float>( blendOutMs ) * 1e-3f; }
	float weight() const noexcept { return detail::dequantU16( weightU16, 1.0f ); }
};
static_assert( sizeof( ActorClipSegment ) == 44 );

// 20 bytes per bound actor header (indexes flat transform + clip arrays -> ZERO per-actor heap allocations!).
struct ActorTrackSlice {
	uint32_t actorId = 0u;
	uint32_t transformOffset = 0u;
	uint32_t transformCount = 0u;
	uint32_t clipOffset = 0u;
	uint32_t clipCount = 0u;
};
static_assert( sizeof( ActorTrackSlice ) == 20 );

// ============================================================================
// Evaluated Per-Frame Output PODs (Zero Heap Allocations!)
// ============================================================================
struct CameraEvalSample {
	engine::camera::CameraPose pose{};
	simd_float3 velocityCmPerSec{ 0.0f, 0.0f, 0.0f };
	simd_float3 angularVelocityRadPerSec{ 0.0f, 0.0f, 0.0f };
	float focalLengthVelMmPerSec = 0.0f;
	float exposureEv100 = 0.0f;
	uint32_t shotId = 0u;
	float blendWeight = 1.0f;
	HandoffPhase handoffPhase = HandoffPhase::CutsceneFull;
	bool valid = false;
	bool cutOccurred = false;
};

struct FacialEvalSample {
	std::vector<float> facsWeights{};
	std::vector<float> facsAuthoringMask{};
	std::array<float, kVisemeCount> visemeWeights{};
	simd_float3 gazeTargetWorldCm{ 200.0f, 0.0f, 160.0f };
	float eyeYawRad = 0.0f;
	float eyePitchRad = 0.0f;
	float effectiveGazeWeight = 0.0f;
	float headFollowWeight = 0.0f;
	float blinkMaskFactor = 0.0f;
	float restingBreathPhase = 0.0f;
	float restingBlinkWeight = 0.0f;
	Viseme dominantViseme = Viseme::Silence;
	bool valid = false;

	void prepare( uint32_t facsChannelCount ) {
		if ( facsWeights.size() < facsChannelCount )
			facsWeights.resize( facsChannelCount, 0.0f );
		if ( facsAuthoringMask.size() < facsChannelCount )
			facsAuthoringMask.resize( facsChannelCount, 0.0f );
	}

	void resetPreservingCapacity( uint32_t facsChannelCount ) noexcept {
		if ( facsWeights.size() != facsChannelCount )
			facsWeights.resize( facsChannelCount );
		if ( facsAuthoringMask.size() != facsChannelCount )
			facsAuthoringMask.resize( facsChannelCount );
		std::fill( facsWeights.begin(), facsWeights.end(), 0.0f );
		std::fill( facsAuthoringMask.begin(), facsAuthoringMask.end(), 0.0f );
		visemeWeights.fill( 0.0f );
		gazeTargetWorldCm = simd_float3{ 200.0f, 0.0f, 160.0f };
		eyeYawRad = 0.0f;
		eyePitchRad = 0.0f;
		effectiveGazeWeight = 0.0f;
		headFollowWeight = 0.0f;
		blinkMaskFactor = 0.0f;
		restingBreathPhase = 0.0f;
		restingBlinkWeight = 0.0f;
		dominantViseme = Viseme::Silence;
		valid = false;
	}
};

struct AtmosphereEvalSample {
	AtmosphereState state{};
	float overrideWeight = 0.0f;
	uint32_t domainMask = 0u;
	bool valid = false;
};

struct ActiveClipEval {
	engine::core::Uuid clipUuid{};
	uint32_t clipId = 0u;
	float clipTimeSec = 0.0f;
	float blendWeight = 0.0f;
};

struct ActorEvalSample {
	uint32_t actorId = 0u;
	simd_float3 positionCm{ 0.0f, 0.0f, 0.0f };
	simd_quatf rotation = simd_quaternion( 0.0f, 0.0f, 0.0f, 1.0f );
	simd_float3 scale{ 1.0f, 1.0f, 1.0f };
	simd_float3 velocityCmPerSec{ 0.0f, 0.0f, 0.0f };
	std::vector<ActiveClipEval> activeClips{};
	uint32_t activeClipCount = 0u;
	bool cutOccurred = false;

	void prepare( uint32_t clipCapacity ) {
		if ( activeClips.capacity() < clipCapacity )
			activeClips.reserve( clipCapacity );
	}

	void resetPreservingCapacity() noexcept {
		actorId = 0u;
		positionCm = simd_float3{ 0.0f, 0.0f, 0.0f };
		rotation = simd_quaternion( 0.0f, 0.0f, 0.0f, 1.0f );
		scale = simd_float3{ 1.0f, 1.0f, 1.0f };
		velocityCmPerSec = simd_float3{ 0.0f, 0.0f, 0.0f };
		activeClips.clear();
		activeClipCount = 0u;
		cutOccurred = false;
	}
};

struct SequenceEvaluation {
	uint32_t sequenceId = 0u;
	SequenceTick sequenceTick{};
	double sequenceTimeSec = 0.0;
	int64_t frameIndex = 0;
	float timeDilation = 1.0f;
	uint32_t loopCount = 0u;
	bool finished = false;
	bool reversedDirection = false;

	CameraEvalSample camera{};
	FacialEvalSample facial{};
	AtmosphereEvalSample atmosphere{};

	std::vector<ActorEvalSample> actors{};
	uint32_t actorCount = 0u;

	std::vector<SequenceAudioCueEvent> firedAudioCues{};
	uint32_t firedAudioCueCount = 0u;
	std::vector<SequenceTriggerEvent> firedTriggers{};
	uint32_t firedTriggerCount = 0u;

	void prepare( uint32_t facsChannelCount, uint32_t actorCapacity, uint32_t clipsPerActorCapacity,
				  uint32_t eventsPerStepCapacity ) {
		facial.prepare( facsChannelCount );
		if ( actors.size() < actorCapacity )
			actors.resize( actorCapacity );
		for ( auto& a : actors )
			a.prepare( clipsPerActorCapacity );
		if ( firedAudioCues.capacity() < eventsPerStepCapacity )
			firedAudioCues.reserve( eventsPerStepCapacity );
		if ( firedTriggers.capacity() < eventsPerStepCapacity )
			firedTriggers.reserve( eventsPerStepCapacity );
	}

	const ActorEvalSample* findActor( uint32_t actorId ) const noexcept {
		const size_t n = std::min<size_t>( actorCount, actors.size() );
		for ( size_t i = 0u; i < n; ++i ) {
			if ( actors[i].actorId == actorId )
				return &actors[i];
		}
		return nullptr;
	}
};
using SequenceEvalFrame = SequenceEvaluation;

// ============================================================================
// Pure Math, Interpolation & Serialization Helpers
// ============================================================================
namespace detail {

inline float quinticSmoothstep( float u ) noexcept {
	const float t = std::clamp( u, 0.0f, 1.0f );
	return t * t * t * ( t * ( t * 6.0f - 15.0f ) + 10.0f );
}

inline float quinticSmoothstepDerivative( float u ) noexcept {
	const float t = std::clamp( u, 0.0f, 1.0f );
	const float om = 1.0f - t;
	return 30.0f * t * t * om * om;
}

inline float cubicSmoothstep( float u ) noexcept {
	const float t = std::clamp( u, 0.0f, 1.0f );
	return t * t * ( 3.0f - 2.0f * t );
}

inline float cubicSmoothstepRange( float edge0, float edge1, float x ) noexcept {
	if ( edge1 <= edge0 )
		return ( x >= edge1 ) ? 1.0f : 0.0f;
	return cubicSmoothstep( ( x - edge0 ) / ( edge1 - edge0 ) );
}

inline float wrapHours24( float h ) noexcept {
	float w = std::fmod( h, 24.0f );
	if ( w < 0.0f )
		w += 24.0f;
	return w;
}

inline float lerpHoursShortest24( float a, float b, float t ) noexcept {
	const float wa = wrapHours24( a );
	const float wb = wrapHours24( b );
	float delta = wb - wa;
	if ( delta > 12.0f )
		delta -= 24.0f;
	else if ( delta < -12.0f )
		delta += 24.0f;
	return wrapHours24( wa + delta * std::clamp( t, 0.0f, 1.0f ) );
}

inline simd_float3 evalCubicHermitePos( simd_float3 p0, simd_float3 m0, simd_float3 p1, simd_float3 m1,
										float u ) noexcept {
	const float u2 = u * u;
	const float u3 = u2 * u;
	const float h00 = 2.0f * u3 - 3.0f * u2 + 1.0f;
	const float h10 = u3 - 2.0f * u2 + u;
	const float h01 = -2.0f * u3 + 3.0f * u2;
	const float h11 = u3 - u2;
	return p0 * h00 + m0 * h10 + p1 * h01 + m1 * h11;
}

inline simd_float3 evalCubicHermiteDeriv( simd_float3 p0, simd_float3 m0, simd_float3 p1, simd_float3 m1,
										  float u, float invDt ) noexcept {
	const float u2 = u * u;
	const float dh00 = 6.0f * u2 - 6.0f * u;
	const float dh10 = 3.0f * u2 - 4.0f * u + 1.0f;
	const float dh01 = -6.0f * u2 + 6.0f * u;
	const float dh11 = 3.0f * u2 - 2.0f * u;
	return ( p0 * dh00 + m0 * dh10 + p1 * dh01 + m1 * dh11 ) * invDt;
}

inline float evalCubicHermiteScalar( float p0, float m0, float p1, float m1, float u ) noexcept {
	const float u2 = u * u;
	const float u3 = u2 * u;
	const float h00 = 2.0f * u3 - 3.0f * u2 + 1.0f;
	const float h10 = u3 - 2.0f * u2 + u;
	const float h01 = -2.0f * u3 + 3.0f * u2;
	const float h11 = u3 - u2;
	return p0 * h00 + m0 * h10 + p1 * h01 + m1 * h11;
}

inline float evalCubicHermiteScalarDeriv( float p0, float m0, float p1, float m1, float u,
										  float invDt ) noexcept {
	const float u2 = u * u;
	const float dh00 = 6.0f * u2 - 6.0f * u;
	const float dh10 = 3.0f * u2 - 4.0f * u + 1.0f;
	const float dh01 = -6.0f * u2 + 6.0f * u;
	const float dh11 = 3.0f * u2 - 2.0f * u;
	return ( p0 * dh00 + m0 * dh10 + p1 * dh01 + m1 * dh11 ) * invDt;
}

inline simd_float3 quatDeltaToAngularVel( simd_quatf q0, simd_quatf q1, float dtSec ) noexcept {
	if ( dtSec <= 1e-6f )
		return simd_float3{ 0.0f, 0.0f, 0.0f };
	const simd_quatf aligned = engine::camera::detail::alignHemisphere( q0, q1 );
	const simd_quatf dq = simd_normalize( simd_mul( aligned, simd_inverse( q0 ) ) );
	const simd_float3 v{ dq.vector.x, dq.vector.y, dq.vector.z };
	const float sinHalf = simd_length( v );
	if ( sinHalf < 1e-6f )
		return simd_float3{ 0.0f, 0.0f, 0.0f };
	const float angle = 2.0f * std::atan2( sinHalf, std::clamp( dq.vector.w, -1.0f, 1.0f ) );
	return ( v / sinHalf ) * ( angle / dtSec );
}

inline simd_float3 besselTangent3( simd_float3 pPrev, double tPrev, simd_float3 pCurr, double tCurr,
								   simd_float3 pNext, double tNext ) noexcept {
	const double dt0 = std::max( tCurr - tPrev, 1e-6 );
	const double dt1 = std::max( tNext - tCurr, 1e-6 );
	const simd_float3 s0 = ( pCurr - pPrev ) * static_cast<float>( 1.0 / dt0 );
	const simd_float3 s1 = ( pNext - pCurr ) * static_cast<float>( 1.0 / dt1 );
	const float w0 = static_cast<float>( dt1 / ( dt0 + dt1 ) );
	const float w1 = static_cast<float>( dt0 / ( dt0 + dt1 ) );
	return s0 * w0 + s1 * w1;
}

inline float besselTangent1( float pPrev, double tPrev, float pCurr, double tCurr, float pNext,
							 double tNext ) noexcept {
	const double dt0 = std::max( tCurr - tPrev, 1e-6 );
	const double dt1 = std::max( tNext - tCurr, 1e-6 );
	const float s0 = ( pCurr - pPrev ) * static_cast<float>( 1.0 / dt0 );
	const float s1 = ( pNext - pCurr ) * static_cast<float>( 1.0 / dt1 );
	const float w0 = static_cast<float>( dt1 / ( dt0 + dt1 ) );
	const float w1 = static_cast<float>( dt0 / ( dt0 + dt1 ) );
	return s0 * w0 + s1 * w1;
}

inline AtmosphereState lerpAtmosphereState( const AtmosphereState& a, const AtmosphereState& b,
											float t ) noexcept {
	const float u = std::clamp( t, 0.0f, 1.0f );
	AtmosphereState out{};
	out.timeOfDayHours = lerpHoursShortest24( a.timeOfDayHours, b.timeOfDayHours, u );
	out.sunIntensityScale = a.sunIntensityScale + ( b.sunIntensityScale - a.sunIntensityScale ) * u;
	out.sunColorTint = a.sunColorTint + ( b.sunColorTint - a.sunColorTint ) * u;
	out.skyMoodTint = a.skyMoodTint + ( b.skyMoodTint - a.skyMoodTint ) * u;
	out.fogDensity = a.fogDensity + ( b.fogDensity - a.fogDensity ) * u;
	out.fogHeightFalloff = a.fogHeightFalloff + ( b.fogHeightFalloff - a.fogHeightFalloff ) * u;
	out.rainIntensity = a.rainIntensity + ( b.rainIntensity - a.rainIntensity ) * u;
	out.stormIntensity = a.stormIntensity + ( b.stormIntensity - a.stormIntensity ) * u;
	out.windSpeedMps = a.windSpeedMps + ( b.windSpeedMps - a.windSpeedMps ) * u;
	out.cloudCoverage = a.cloudCoverage + ( b.cloudCoverage - a.cloudCoverage ) * u;
	out.wetness = a.wetness + ( b.wetness - a.wetness ) * u;
	return out;
}

inline bool isClosureViseme( Viseme v ) noexcept {
	return v == Viseme::BMP || v == Viseme::FV;
}

inline void projectVisemesToLipFacs( const std::array<float, kVisemeCount>& visemes,
									 std::array<float, kBuiltinFacsChannelCount>& lipFacs ) noexcept {
	lipFacs.fill( 0.0f );
	auto add = [&]( FacsChannel ch, float val ) noexcept {
		const size_t idx = static_cast<size_t>( ch );
		lipFacs[idx] = std::clamp( lipFacs[idx] + val, 0.0f, 1.0f );
	};

	const float vAA = visemes[static_cast<size_t>( Viseme::AA )];
	const float vAE = visemes[static_cast<size_t>( Viseme::AE )];
	const float vAH = visemes[static_cast<size_t>( Viseme::AH )];
	const float vAO = visemes[static_cast<size_t>( Viseme::AO )];
	const float vAW = visemes[static_cast<size_t>( Viseme::AW )];
	const float vAY = visemes[static_cast<size_t>( Viseme::AY )];
	const float vBMP = visemes[static_cast<size_t>( Viseme::BMP )];
	const float vCh = visemes[static_cast<size_t>( Viseme::ChJSh )];
	const float vDTN = visemes[static_cast<size_t>( Viseme::DTN )];
	const float vEH = visemes[static_cast<size_t>( Viseme::EH )];
	const float vER = visemes[static_cast<size_t>( Viseme::ER )];
	const float vFV = visemes[static_cast<size_t>( Viseme::FV )];
	const float vGK = visemes[static_cast<size_t>( Viseme::GKNG )];
	const float vIH = visemes[static_cast<size_t>( Viseme::IH )];
	const float vIY = visemes[static_cast<size_t>( Viseme::IY )];
	const float vL = visemes[static_cast<size_t>( Viseme::L )];
	const float vOW = visemes[static_cast<size_t>( Viseme::OW )];
	const float vOY = visemes[static_cast<size_t>( Viseme::OY )];
	const float vR = visemes[static_cast<size_t>( Viseme::R )];
	const float vSZ = visemes[static_cast<size_t>( Viseme::SZ )];
	const float vTH = visemes[static_cast<size_t>( Viseme::TH )];
	const float vUH = visemes[static_cast<size_t>( Viseme::UH )];
	const float vUW = visemes[static_cast<size_t>( Viseme::UW )];
	const float vW = visemes[static_cast<size_t>( Viseme::W )];

	const float jawOpen =
		std::clamp( vAA * 0.78f + vAE * 0.56f + vAH * 0.62f + vAO * 0.66f + vAW * 0.64f + vAY * 0.52f +
						vEH * 0.44f + vER * 0.34f + vGK * 0.36f + vIH * 0.28f + vIY * 0.22f + vL * 0.30f +
						vOW * 0.48f + vOY * 0.52f + vR * 0.26f + vDTN * 0.22f + vSZ * 0.16f + vTH * 0.24f +
						vUH * 0.34f + vUW * 0.24f - vBMP * 0.85f - vFV * 0.45f,
					0.0f, 1.0f );
	add( FacsChannel::JawOpen, jawOpen );
	add( FacsChannel::MouthClose, std::clamp( vBMP * 0.95f + vFV * 0.42f, 0.0f, 1.0f ) );
	add( FacsChannel::MouthPressLeft, vBMP * 0.85f );
	add( FacsChannel::MouthPressRight, vBMP * 0.85f );
	add( FacsChannel::MouthRollLower, vFV * 0.82f + vBMP * 0.20f );
	add( FacsChannel::MouthFunnel, vAO * 0.65f + vOW * 0.78f + vCh * 0.72f + vR * 0.46f + vER * 0.42f );
	add( FacsChannel::MouthPucker, vUW * 0.88f + vW * 0.92f + vOY * 0.55f + vOW * 0.42f );
	const float stretch = vIY * 0.74f + vAE * 0.45f + vEH * 0.35f + vSZ * 0.42f + vIH * 0.38f;
	add( FacsChannel::MouthStretchLeft, stretch );
	add( FacsChannel::MouthStretchRight, stretch );
	add( FacsChannel::MouthUpperUpLeft, vFV * 0.36f + vSZ * 0.25f + vAE * 0.22f );
	add( FacsChannel::MouthUpperUpRight, vFV * 0.36f + vSZ * 0.25f + vAE * 0.22f );
	add( FacsChannel::MouthLowerDownLeft, vAA * 0.42f + vAH * 0.32f + vTH * 0.24f );
	add( FacsChannel::MouthLowerDownRight, vAA * 0.42f + vAH * 0.32f + vTH * 0.24f );
	add( FacsChannel::TongueOut, vTH * 0.55f + vL * 0.28f );
}

inline void appendJsonEscaped( std::ostringstream& oss, std::string_view text ) {
	oss << '"';
	for ( const char ch : text ) {
		switch ( ch ) {
			case '"':
				oss << "\\\"";
				break;
			case '\\':
				oss << "\\\\";
				break;
			case '\n':
				oss << "\\n";
				break;
			case '\r':
				oss << "\\r";
				break;
			case '\t':
				oss << "\\t";
				break;
			default:
				if ( static_cast<unsigned char>( ch ) >= 0x20u )
					oss << ch;
				break;
		}
	}
	oss << '"';
}

inline void appendBinaryPod( std::vector<uint8_t>& out, const void* ptr, size_t bytes ) {
	if ( bytes == 0u )
		return;
	const size_t off = out.size();
	out.resize( off + bytes );
	std::memcpy( out.data() + off, ptr, bytes );
}

template <class T> inline void appendBinaryValue( std::vector<uint8_t>& out, const T& val ) {
	static_assert( std::is_trivially_copyable_v<T> );
	appendBinaryPod( out, &val, sizeof( T ) );
}

} // namespace detail

// Blends evaluated cutscene lighting/weather overrides with live world state.
// Guarantees exact bit-identity with `liveWorld` when `overrideSample.overrideWeight <= 0`.
inline AtmosphereState blendAtmosphereWithWorld( const AtmosphereState& liveWorld,
												 const AtmosphereEvalSample& overrideSample ) noexcept {
	if ( !overrideSample.valid || overrideSample.overrideWeight <= 0.0f || overrideSample.domainMask == 0u )
		return liveWorld;
	const float w = std::clamp( overrideSample.overrideWeight, 0.0f, 1.0f );
	AtmosphereState out = liveWorld;
	const AtmosphereState& ov = overrideSample.state;
	if ( ( overrideSample.domainMask & kAtmoMaskTimeOfDay ) != 0u )
		out.timeOfDayHours = detail::lerpHoursShortest24( liveWorld.timeOfDayHours, ov.timeOfDayHours, w );
	if ( ( overrideSample.domainMask & kAtmoMaskSunSky ) != 0u ) {
		out.sunIntensityScale =
			liveWorld.sunIntensityScale + ( ov.sunIntensityScale - liveWorld.sunIntensityScale ) * w;
		out.sunColorTint = liveWorld.sunColorTint + ( ov.sunColorTint - liveWorld.sunColorTint ) * w;
		out.skyMoodTint = liveWorld.skyMoodTint + ( ov.skyMoodTint - liveWorld.skyMoodTint ) * w;
	}
	if ( ( overrideSample.domainMask & kAtmoMaskFog ) != 0u ) {
		out.fogDensity = liveWorld.fogDensity + ( ov.fogDensity - liveWorld.fogDensity ) * w;
		out.fogHeightFalloff =
			liveWorld.fogHeightFalloff + ( ov.fogHeightFalloff - liveWorld.fogHeightFalloff ) * w;
	}
	if ( ( overrideSample.domainMask & kAtmoMaskWeather ) != 0u ) {
		out.rainIntensity = liveWorld.rainIntensity + ( ov.rainIntensity - liveWorld.rainIntensity ) * w;
		out.stormIntensity = liveWorld.stormIntensity + ( ov.stormIntensity - liveWorld.stormIntensity ) * w;
		out.windSpeedMps = liveWorld.windSpeedMps + ( ov.windSpeedMps - liveWorld.windSpeedMps ) * w;
		out.cloudCoverage = liveWorld.cloudCoverage + ( ov.cloudCoverage - liveWorld.cloudCoverage ) * w;
	}
	if ( ( overrideSample.domainMask & kAtmoMaskWetness ) != 0u ) {
		out.wetness = liveWorld.wetness + ( ov.wetness - liveWorld.wetness ) * w;
	}
	return out;
}

// ============================================================================
// Immutable Shared SequenceAsset (Decima Resource — Flat Zero-Slack Storage!)
// ============================================================================
struct SequenceAsset {
	struct FacsChannelSlice {
		uint32_t offset = 0u;
		uint32_t count = 0u;
	};

	uint32_t sequenceId = 0u;
	std::string name{};
	FrameRate frameRate = FrameRate::fps60();
	SequenceTick duration{};
	PlaybackMode playbackMode = PlaybackMode::Once;
	HandoffBlendMode blendInMode = HandoffBlendMode::QuinticC2;
	HandoffBlendMode blendOutMode = HandoffBlendMode::QuinticC2;
	float blendInDurationSec = 0.65f;
	float blendOutDurationSec = 0.75f;
	float handoffSpringOmega = 11.0f;

	// 100% flat contiguous keyframe arrays — ZERO nested std::vector allocations!
	std::vector<TimeDilationKey> timeDilationKeys{};
	std::vector<CameraTrackKey> cameraKeys{};
	std::vector<FacsKeyframe> facsKeys{};
	std::vector<FacsChannelSlice> facsSlices{};
	std::vector<VisemeKeyframe> visemeKeys{};
	std::vector<GazeKeyframe> gazeKeys{};
	std::vector<AtmosphereKeyframe> atmosphereKeys{};
	std::vector<AudioCueKey> audioCues{};
	std::vector<EventTriggerKey> eventTriggers{};
	std::vector<ActorTrackSlice> actorSlices{};
	std::vector<ActorTransformKey> actorTransformKeys{};
	std::vector<ActorClipSegment> actorClips{};

	double durationSeconds() const noexcept { return duration.toSeconds(); }
	int64_t totalFrames() const noexcept { return duration.toFrameFloor( frameRate ); }
	size_t totalEventCount() const noexcept { return audioCues.size() + eventTriggers.size(); }
	uint32_t facsChannelCount() const noexcept { return static_cast<uint32_t>( facsSlices.size() ); }

	size_t totalKeyframeCount() const noexcept {
		return timeDilationKeys.size() + cameraKeys.size() + facsKeys.size() + visemeKeys.size() +
			   gazeKeys.size() + atmosphereKeys.size() + audioCues.size() + eventTriggers.size() +
			   actorTransformKeys.size() + actorClips.size();
	}

	// Exact resident memory footprint (bytes) of this shared immutable SequenceAsset resource.
	size_t trackPayloadBytes() const noexcept {
		return timeDilationKeys.size() * sizeof( TimeDilationKey ) +
			   cameraKeys.size() * sizeof( CameraTrackKey ) + facsKeys.size() * sizeof( FacsKeyframe ) +
			   visemeKeys.size() * sizeof( VisemeKeyframe ) + gazeKeys.size() * sizeof( GazeKeyframe ) +
			   atmosphereKeys.size() * sizeof( AtmosphereKeyframe ) + audioCues.size() * sizeof( AudioCueKey ) +
			   eventTriggers.size() * sizeof( EventTriggerKey ) +
			   actorSlices.size() * sizeof( ActorTrackSlice ) +
			   actorTransformKeys.size() * sizeof( ActorTransformKey ) +
			   actorClips.size() * sizeof( ActorClipSegment );
	}

	size_t memoryFootprintBytes() const noexcept {
		return sizeof( SequenceAsset ) + name.capacity() +
			   timeDilationKeys.capacity() * sizeof( TimeDilationKey ) +
			   cameraKeys.capacity() * sizeof( CameraTrackKey ) + facsKeys.capacity() * sizeof( FacsKeyframe ) +
			   facsSlices.capacity() * sizeof( FacsChannelSlice ) +
			   visemeKeys.capacity() * sizeof( VisemeKeyframe ) + gazeKeys.capacity() * sizeof( GazeKeyframe ) +
			   atmosphereKeys.capacity() * sizeof( AtmosphereKeyframe ) +
			   audioCues.capacity() * sizeof( AudioCueKey ) +
			   eventTriggers.capacity() * sizeof( EventTriggerKey ) +
			   actorSlices.capacity() * sizeof( ActorTrackSlice ) +
			   actorTransformKeys.capacity() * sizeof( ActorTransformKey ) +
			   actorClips.capacity() * sizeof( ActorClipSegment );
	}

	double averageBytesPerKeyframe() const noexcept {
		const size_t n = totalKeyframeCount();
		return ( n > 0u ) ? ( static_cast<double>( trackPayloadBytes() ) / static_cast<double>( n ) ) : 0.0;
	}

	void finalizeTracks() {
		std::stable_sort(
			timeDilationKeys.begin(), timeDilationKeys.end(),
			[]( const TimeDilationKey& a, const TimeDilationKey& b ) { return a.time60k < b.time60k; } );
		std::stable_sort(
			cameraKeys.begin(), cameraKeys.end(),
			[]( const CameraTrackKey& a, const CameraTrackKey& b ) { return a.timeTicks < b.timeTicks; } );
		std::stable_sort(
			visemeKeys.begin(), visemeKeys.end(),
			[]( const VisemeKeyframe& a, const VisemeKeyframe& b ) { return a.time60k < b.time60k; } );
		std::stable_sort( gazeKeys.begin(), gazeKeys.end(), []( const GazeKeyframe& a, const GazeKeyframe& b ) {
			return a.time60k < b.time60k;
		} );
		std::stable_sort(
			atmosphereKeys.begin(), atmosphereKeys.end(),
			[]( const AtmosphereKeyframe& a, const AtmosphereKeyframe& b ) { return a.time60k < b.time60k; } );
		std::stable_sort( audioCues.begin(), audioCues.end(), []( const AudioCueKey& a, const AudioCueKey& b ) {
			return a.timeTicks < b.timeTicks;
		} );
		std::stable_sort(
			eventTriggers.begin(), eventTriggers.end(),
			[]( const EventTriggerKey& a, const EventTriggerKey& b ) { return a.timeTicks < b.timeTicks; } );

		std::stable_sort( facsKeys.begin(), facsKeys.end(), []( const FacsKeyframe& a, const FacsKeyframe& b ) {
			if ( a.channel() != b.channel() )
				return a.channel() < b.channel();
			return a.time60k < b.time60k;
		} );
		if ( facsKeys.empty() ) {
			facsSlices.clear();
		} else {
			const uint16_t maxCh = facsKeys.back().channel();
			facsSlices.assign( size_t( maxCh ) + 1u, FacsChannelSlice{} );
			for ( uint32_t i = 0u; i < static_cast<uint32_t>( facsKeys.size() ); ++i ) {
				const uint16_t ch = facsKeys[i].channel();
				if ( facsSlices[ch].count == 0u )
					facsSlices[ch].offset = i;
				++facsSlices[ch].count;
			}
		}

		// Precompute shot-isolated Catmull-Rom Bessel tangents & SQUAD intermediate quaternions.
		const size_t nCam = cameraKeys.size();
		size_t shotStart = 0u;
		while ( shotStart < nCam ) {
			size_t shotEnd = shotStart + 1u;
			while ( shotEnd < nCam && cameraKeys[shotEnd].isCutBoundary == 0u &&
					cameraKeys[shotEnd - 1u].mode() != CameraInterpMode::HardCut ) {
				++shotEnd;
			}
			const size_t shotLen = shotEnd - shotStart;
			std::vector<simd_quatf> qShot( shotLen );
			for ( size_t j = 0u; j < shotLen; ++j ) {
				simd_quatf q = cameraKeys[shotStart + j].rotation.unpack();
				if ( j > 0u )
					q = engine::camera::detail::alignHemisphere( qShot[j - 1u], q );
				qShot[j] = q;
				cameraKeys[shotStart + j].rotation = PackedQuat64::pack( q );
			}

			for ( size_t j = 0u; j < shotLen; ++j ) {
				const size_t i = shotStart + j;
				auto& k = cameraKeys[i];
				if ( k.mode() == CameraInterpMode::CatmullRom ) {
					simd_float3 tang{ 0.0f, 0.0f, 0.0f };
					float focalTang = 0.0f;
					if ( shotLen >= 2u ) {
						const float fCurr = k.lens().focalLengthMm;
						if ( j == 0u ) {
							const double dt =
								std::max( ( cameraKeys[i + 1u].time() - k.time() ).toSeconds(), 1e-6 );
							tang = ( cameraKeys[i + 1u].positionCm() - k.positionCm() ) *
								   static_cast<float>( 1.0 / dt );
							focalTang = ( cameraKeys[i + 1u].lens().focalLengthMm - fCurr ) *
										static_cast<float>( 1.0 / dt );
						} else if ( j + 1u == shotLen ) {
							const double dt =
								std::max( ( k.time() - cameraKeys[i - 1u].time() ).toSeconds(), 1e-6 );
							tang = ( k.positionCm() - cameraKeys[i - 1u].positionCm() ) *
								   static_cast<float>( 1.0 / dt );
							focalTang = ( fCurr - cameraKeys[i - 1u].lens().focalLengthMm ) *
										static_cast<float>( 1.0 / dt );
						} else {
							tang = detail::besselTangent3(
								cameraKeys[i - 1u].positionCm(), cameraKeys[i - 1u].time().toSeconds(),
								k.positionCm(), k.time().toSeconds(), cameraKeys[i + 1u].positionCm(),
								cameraKeys[i + 1u].time().toSeconds() );
							focalTang = detail::besselTangent1(
								cameraKeys[i - 1u].lens().focalLengthMm, cameraKeys[i - 1u].time().toSeconds(),
								fCurr, k.time().toSeconds(), cameraKeys[i + 1u].lens().focalLengthMm,
								cameraKeys[i + 1u].time().toSeconds() );
						}
					}
					detail::storeVec3( k.inTanCmPerSec, tang );
					detail::storeVec3( k.outTanCmPerSec, tang );
					k.focalInTanMmPerSec = focalTang;
					k.focalOutTanMmPerSec = focalTang;
				}
				const simd_quatf qPrev = ( j > 0u ) ? qShot[j - 1u] : qShot[j];
				const simd_quatf qNext = ( j + 1u < shotLen ) ? qShot[j + 1u] : qShot[j];
				k.squadTangent =
					PackedQuat64::pack( engine::camera::detail::squadIntermediate( qPrev, qShot[j], qNext ) );
			}
			shotStart = shotEnd;
		}

		// Finalize flat actor transform & clip slices.
		for ( const auto& sl : actorSlices ) {
			const size_t tBeg = std::min<size_t>( sl.transformOffset, actorTransformKeys.size() );
			const size_t tAvail = actorTransformKeys.size() - tBeg;
			const size_t tEnd = tBeg + std::min<size_t>( sl.transformCount, tAvail );
			std::stable_sort( actorTransformKeys.begin() + static_cast<ptrdiff_t>( tBeg ),
							  actorTransformKeys.begin() + static_cast<ptrdiff_t>( tEnd ),
							  []( const ActorTransformKey& a, const ActorTransformKey& b ) {
								  return a.time60k < b.time60k;
							  } );
			const size_t cBeg = std::min<size_t>( sl.clipOffset, actorClips.size() );
			const size_t cAvail = actorClips.size() - cBeg;
			const size_t cEnd = cBeg + std::min<size_t>( sl.clipCount, cAvail );
			std::stable_sort( actorClips.begin() + static_cast<ptrdiff_t>( cBeg ),
							  actorClips.begin() + static_cast<ptrdiff_t>( cEnd ),
							  []( const ActorClipSegment& a, const ActorClipSegment& b ) {
								  return a.startTick60k < b.startTick60k;
							  } );

			size_t segStart = tBeg;
			while ( segStart < tEnd ) {
				size_t segEnd = segStart + 1u;
				while ( segEnd < tEnd && actorTransformKeys[segEnd].isCutBoundary == 0u )
					++segEnd;
				const size_t len = segEnd - segStart;
				std::vector<simd_quatf> qSeg( len );
				for ( size_t j = 0u; j < len; ++j ) {
					simd_quatf q = actorTransformKeys[segStart + j].rotation.unpack();
					if ( j > 0u )
						q = engine::camera::detail::alignHemisphere( qSeg[j - 1u], q );
					qSeg[j] = q;
					actorTransformKeys[segStart + j].rotation = PackedQuat64::pack( q );
				}
				for ( size_t j = 0u; j < len; ++j ) {
					const size_t i = segStart + j;
					auto& k = actorTransformKeys[i];
					simd_float3 tang{ 0.0f, 0.0f, 0.0f };
					if ( len >= 2u ) {
						if ( j == 0u ) {
							const double dt =
								std::max( ( actorTransformKeys[i + 1u].time() - k.time() ).toSeconds(), 1e-6 );
							tang = ( actorTransformKeys[i + 1u].positionCm() - k.positionCm() ) *
								   static_cast<float>( 1.0 / dt );
						} else if ( j + 1u == len ) {
							const double dt =
								std::max( ( k.time() - actorTransformKeys[i - 1u].time() ).toSeconds(), 1e-6 );
							tang = ( k.positionCm() - actorTransformKeys[i - 1u].positionCm() ) *
								   static_cast<float>( 1.0 / dt );
						} else {
							tang = detail::besselTangent3( actorTransformKeys[i - 1u].positionCm(),
														   actorTransformKeys[i - 1u].time().toSeconds(),
														   k.positionCm(), k.time().toSeconds(),
														   actorTransformKeys[i + 1u].positionCm(),
														   actorTransformKeys[i + 1u].time().toSeconds() );
						}
					}
					detail::storeVec3( k.inTanCmPerSec, tang );
					detail::storeVec3( k.outTanCmPerSec, tang );
					const simd_quatf qPrev = ( j > 0u ) ? qSeg[j - 1u] : qSeg[j];
					const simd_quatf qNext = ( j + 1u < len ) ? qSeg[j + 1u] : qSeg[j];
					k.squadTangent = PackedQuat64::pack(
						engine::camera::detail::squadIntermediate( qPrev, qSeg[j], qNext ) );
				}
				segStart = segEnd;
			}
		}

		SequenceTick maxTick = duration;
		auto bump = [&]( SequenceTick t ) noexcept {
			if ( t > maxTick )
				maxTick = t;
		};
		for ( const auto& k : timeDilationKeys )
			bump( k.time() );
		for ( const auto& k : cameraKeys )
			bump( k.time() );
		for ( const auto& k : facsKeys )
			bump( k.time() );
		for ( const auto& k : visemeKeys )
			bump( k.time() + SequenceTick::fromSeconds( k.holdSec() ) );
		for ( const auto& k : gazeKeys )
			bump( k.time() );
		for ( const auto& k : atmosphereKeys )
			bump( k.time() );
		for ( const auto& k : audioCues )
			bump( k.time() );
		for ( const auto& k : eventTriggers )
			bump( k.time() );
		for ( const auto& k : actorTransformKeys )
			bump( k.time() );
		for ( const auto& c : actorClips )
			bump( c.endTick() );
		duration = maxTick;

		// Eliminate all std::vector geometric growth slack on immutable cooked SequenceAsset!
		name.shrink_to_fit();
		timeDilationKeys.shrink_to_fit();
		cameraKeys.shrink_to_fit();
		facsKeys.shrink_to_fit();
		facsSlices.shrink_to_fit();
		visemeKeys.shrink_to_fit();
		gazeKeys.shrink_to_fit();
		atmosphereKeys.shrink_to_fit();
		audioCues.shrink_to_fit();
		eventTriggers.shrink_to_fit();
		actorSlices.shrink_to_fit();
		actorTransformKeys.shrink_to_fit();
		actorClips.shrink_to_fit();
	}
};

// ============================================================================
// Fluent SequenceBuilder API (Packs Into Flat Zero-Slack SequenceAsset)
// ============================================================================
class SequenceBuilder {
	struct PendingActor {
		uint32_t actorId = 0u;
		std::vector<ActorTransformKey> transforms{};
		std::vector<ActorClipSegment> clips{};
	};

	SequenceAsset asset_{};
	std::vector<PendingActor> pendingActors_{};

	PendingActor& ensureActor( uint32_t actorId ) {
		for ( auto& a : pendingActors_ ) {
			if ( a.actorId == actorId )
				return a;
		}
		PendingActor a{};
		a.actorId = actorId;
		pendingActors_.push_back( std::move( a ) );
		return pendingActors_.back();
	}

public:
	SequenceBuilder() = default;
	explicit SequenceBuilder( uint32_t sequenceId, std::string name = {} ) {
		asset_.sequenceId = sequenceId;
		asset_.name = std::move( name );
	}

	SequenceBuilder& setId( uint32_t id ) noexcept {
		asset_.sequenceId = id;
		return *this;
	}

	SequenceBuilder& setName( std::string name ) {
		asset_.name = std::move( name );
		return *this;
	}

	SequenceBuilder& setFrameRate( FrameRate rate ) noexcept {
		asset_.frameRate = rate;
		return *this;
	}

	SequenceBuilder& setDurationSeconds( double seconds ) noexcept {
		asset_.duration = SequenceTick::fromSeconds( std::max( seconds, 0.0 ) );
		return *this;
	}

	SequenceBuilder& setDurationFrames( int64_t frames ) noexcept {
		asset_.duration = SequenceTick::fromFrame( std::max<int64_t>( frames, 0 ), asset_.frameRate );
		return *this;
	}

	SequenceBuilder& setPlaybackMode( PlaybackMode mode ) noexcept {
		asset_.playbackMode = mode;
		return *this;
	}

	SequenceBuilder& setBlendIn( float durationSec,
								 HandoffBlendMode mode = HandoffBlendMode::QuinticC2 ) noexcept {
		asset_.blendInDurationSec = std::max( durationSec, 0.0f );
		asset_.blendInMode = mode;
		return *this;
	}

	SequenceBuilder& setBlendOut( float durationSec,
								  HandoffBlendMode mode = HandoffBlendMode::QuinticC2 ) noexcept {
		asset_.blendOutDurationSec = std::max( durationSec, 0.0f );
		asset_.blendOutMode = mode;
		return *this;
	}

	SequenceBuilder& setHandoffSpringOmega( float omega ) noexcept {
		asset_.handoffSpringOmega = std::max( omega, 0.5f );
		return *this;
	}

	SequenceBuilder& addTimeDilationKey( double timeSec, float scale, bool smooth = true ) {
		asset_.timeDilationKeys.push_back(
			TimeDilationKey::make( SequenceTick::fromSeconds( timeSec ), scale, smooth ) );
		return *this;
	}

	SequenceBuilder& addCameraKey( double timeSec, simd_float3 posCm, simd_quatf rot,
								   const engine::camera::CameraLens& lens = {}, float exposureEv100 = 0.0f,
								   uint32_t shotId = 0u, CameraInterpMode mode = CameraInterpMode::CatmullRom,
								   bool isCutBoundary = false ) {
		CameraTrackKey k{};
		k.timeTicks = SequenceTick::fromSeconds( timeSec ).value;
		detail::storeVec3( k.posCm, posCm );
		k.rotation = PackedQuat64::pack( rot );
		k.setLens( lens );
		k.exposure_x1024 = detail::quantFixedS16( exposureEv100, 1024.0f );
		k.shotId = static_cast<uint16_t>( shotId );
		k.interpMode = static_cast<uint8_t>( mode );
		k.isCutBoundary = isCutBoundary ? 1u : 0u;
		asset_.cameraKeys.push_back( k );
		return *this;
	}

	SequenceBuilder& addCameraHermiteKey( double timeSec, simd_float3 posCm, simd_float3 inTangentCmPerSec,
										  simd_float3 outTangentCmPerSec, simd_quatf rot,
										  const engine::camera::CameraLens& lens = {},
										  float exposureEv100 = 0.0f, uint32_t shotId = 0u,
										  bool isCutBoundary = false ) {
		CameraTrackKey k{};
		k.timeTicks = SequenceTick::fromSeconds( timeSec ).value;
		detail::storeVec3( k.posCm, posCm );
		detail::storeVec3( k.inTanCmPerSec, inTangentCmPerSec );
		detail::storeVec3( k.outTanCmPerSec, outTangentCmPerSec );
		k.rotation = PackedQuat64::pack( rot );
		k.setLens( lens );
		k.exposure_x1024 = detail::quantFixedS16( exposureEv100, 1024.0f );
		k.shotId = static_cast<uint16_t>( shotId );
		k.interpMode = static_cast<uint8_t>( CameraInterpMode::CubicHermite );
		k.isCutBoundary = isCutBoundary ? 1u : 0u;
		asset_.cameraKeys.push_back( k );
		return *this;
	}

	SequenceBuilder& addCameraLookAt( double timeSec, simd_float3 eyeCm, simd_float3 targetCm,
									  const engine::camera::CameraLens& lens = {}, float rollRad = 0.0f,
									  float exposureEv100 = 0.0f, uint32_t shotId = 0u,
									  CameraInterpMode mode = CameraInterpMode::CatmullRom,
									  bool isCutBoundary = false ) {
		return addCameraKey( timeSec, eyeCm,
							 engine::camera::CameraPose::lookRotation( eyeCm, targetCm, rollRad ), lens,
							 exposureEv100, shotId, mode, isCutBoundary );
	}

	SequenceBuilder& addCameraCut( double timeSec, simd_float3 eyeCm, simd_float3 targetCm, uint32_t newShotId,
								   const engine::camera::CameraLens& lens = {}, float rollRad = 0.0f,
								   float exposureEv100 = 0.0f ) {
		return addCameraLookAt( timeSec, eyeCm, targetCm, lens, rollRad, exposureEv100, newShotId,
								CameraInterpMode::CatmullRom, true );
	}

	SequenceBuilder& addFacsKey( double timeSec, FacsChannel channel, float value, float overrideWeight = 1.0f,
								 bool smooth = true ) {
		return addFacsChannelKey( timeSec, static_cast<uint32_t>( channel ), value, overrideWeight, smooth );
	}

	SequenceBuilder& addFacsChannelKey( double timeSec, uint32_t channelIdx, float value,
										float overrideWeight = 1.0f, bool smooth = true ) {
		if ( channelIdx < kFacsEncodingMaxChannels ) {
			asset_.facsKeys.push_back( FacsKeyframe::make( SequenceTick::fromSeconds( timeSec ),
														   static_cast<uint16_t>( channelIdx ), value,
														   overrideWeight, smooth ) );
		}
		return *this;
	}

	SequenceBuilder& addViseme( double timeSec, Viseme viseme, float intensity = 1.0f, float holdSec = 0.045f,
								float anticipationSec = 0.0f, float releaseSec = 0.0f ) {
		asset_.visemeKeys.push_back( VisemeKeyframe::make( SequenceTick::fromSeconds( timeSec ), viseme,
														   intensity, holdSec, anticipationSec, releaseSec ) );
		return *this;
	}

	SequenceBuilder& addGazeKey( double timeSec, simd_float3 targetWorldPosCm, float gazeWeight = 1.0f,
								 float headFollowWeight = 0.35f, float blinkMaskStrength = 0.90f,
								 bool isCutBoundary = false ) {
		asset_.gazeKeys.push_back( GazeKeyframe::make( SequenceTick::fromSeconds( timeSec ), targetWorldPosCm,
													   gazeWeight, headFollowWeight, blinkMaskStrength,
													   isCutBoundary ) );
		return *this;
	}

	SequenceBuilder& addAtmosphereKey( double timeSec, const AtmosphereState& state,
									   float overrideWeight = 1.0f, uint32_t domainMask = kAtmoMaskAll ) {
		asset_.atmosphereKeys.push_back( AtmosphereKeyframe::make( SequenceTick::fromSeconds( timeSec ), state,
																   overrideWeight, domainMask ) );
		return *this;
	}

	SequenceBuilder& addAudioCue( double timeSec, uint32_t cueId, uint64_t audioAssetHash,
								  uint32_t actorId = 0u, float volume = 1.0f, float pitch = 1.0f,
								  simd_float3 worldPosCm = { 0.0f, 0.0f, 0.0f }, float spatialBlend = 1.0f,
								  EventFirePolicy policy = EventFirePolicy::OncePerForwardCrossing ) {
		AudioCueKey k{};
		k.timeTicks = SequenceTick::fromSeconds( timeSec ).value;
		k.audioAssetHash = audioAssetHash;
		detail::storeVec3( k.worldPosCm, worldPosCm );
		k.cueId = cueId;
		k.actorId = static_cast<uint16_t>( actorId );
		k.volume_x4096 = detail::quantFixedU16( volume, 4096.0f );
		k.pitch_x4096 = detail::quantFixedU16( std::clamp( pitch, 0.1f, 4.0f ), 4096.0f );
		k.spatialU8 = detail::quantU8( spatialBlend );
		k.firePolicy = static_cast<uint8_t>( policy );
		asset_.audioCues.push_back( k );
		return *this;
	}

	SequenceBuilder& addEventTrigger( double timeSec, uint32_t eventId, uint32_t categoryId = 0u,
									  uint32_t actorId = 0u, float param0 = 0.0f, float param1 = 0.0f,
									  float param2 = 0.0f, uint32_t flags = 0u,
									  EventFirePolicy policy = EventFirePolicy::OncePerRun ) {
		EventTriggerKey k{};
		k.timeTicks = SequenceTick::fromSeconds( timeSec ).value;
		k.eventId = eventId;
		k.param0 = param0;
		k.param1 = param1;
		k.param2 = param2;
		k.categoryId = static_cast<uint16_t>( categoryId );
		k.actorId = static_cast<uint16_t>( actorId );
		k.flags = static_cast<uint16_t>( flags );
		k.firePolicy = static_cast<uint8_t>( policy );
		asset_.eventTriggers.push_back( k );
		return *this;
	}

	SequenceBuilder& addActorTransformKey( uint32_t actorId, double timeSec, simd_float3 posCm, simd_quatf rot,
										   simd_float3 scale = { 1.0f, 1.0f, 1.0f },
										   bool isCutBoundary = false ) {
		auto& a = ensureActor( actorId );
		ActorTransformKey k{};
		k.time60k = SequenceTick::fromSeconds( timeSec ).toCompact60k();
		detail::storeVec3( k.posCm, posCm );
		k.rotation = PackedQuat64::pack( rot );
		k.scale_x256[0] = detail::quantFixedU16( scale.x, 256.0f );
		k.scale_x256[1] = detail::quantFixedU16( scale.y, 256.0f );
		k.scale_x256[2] = detail::quantFixedU16( scale.z, 256.0f );
		k.isCutBoundary = isCutBoundary ? 1u : 0u;
		a.transforms.push_back( k );
		return *this;
	}

	SequenceBuilder& addActorClip( uint32_t actorId, uint32_t clipId, engine::core::Uuid clipUuid,
								   double startSec, double endSec, float clipStartSec = 0.0f,
								   float playRate = 1.0f, float blendInSec = 0.15f, float blendOutSec = 0.15f,
								   float weight = 1.0f, bool looping = false ) {
		auto& a = ensureActor( actorId );
		ActorClipSegment seg{};
		seg.clipUuid = clipUuid;
		seg.startTick60k = SequenceTick::fromSeconds( startSec ).toCompact60k();
		seg.endTick60k = SequenceTick::fromSeconds( std::max( endSec, startSec ) ).toCompact60k();
		seg.clipId = clipId;
		seg.clipStartSec = clipStartSec;
		seg.playRate_x1024 = detail::quantFixedU16( playRate, 1024.0f );
		seg.blendInMs = detail::quantFixedU16( blendInSec, 1000.0f );
		seg.blendOutMs = detail::quantFixedU16( blendOutSec, 1000.0f );
		seg.weightU16 = detail::quantU16( weight, 1.0f );
		seg.looping = looping ? 1u : 0u;
		a.clips.push_back( seg );
		return *this;
	}

	[[nodiscard]] SequenceAsset build() {
		// Flatten all actor tracks into single contiguous arrays (zero per-actor heap allocations!).
		std::sort( pendingActors_.begin(), pendingActors_.end(),
				   []( const PendingActor& a, const PendingActor& b ) { return a.actorId < b.actorId; } );
		asset_.actorSlices.clear();
		asset_.actorTransformKeys.clear();
		asset_.actorClips.clear();
		asset_.actorSlices.reserve( pendingActors_.size() );
		for ( const auto& pa : pendingActors_ ) {
			ActorTrackSlice sl{};
			sl.actorId = pa.actorId;
			sl.transformOffset = static_cast<uint32_t>( asset_.actorTransformKeys.size() );
			sl.transformCount = static_cast<uint32_t>( pa.transforms.size() );
			sl.clipOffset = static_cast<uint32_t>( asset_.actorClips.size() );
			sl.clipCount = static_cast<uint32_t>( pa.clips.size() );
			asset_.actorTransformKeys.insert( asset_.actorTransformKeys.end(), pa.transforms.begin(),
											  pa.transforms.end() );
			asset_.actorClips.insert( asset_.actorClips.end(), pa.clips.begin(), pa.clips.end() );
			asset_.actorSlices.push_back( sl );
		}
		asset_.finalizeTracks();
		return std::move( asset_ );
	}
};

// ============================================================================
// Binary ("OSQ1" + ARM64 4-Way CRC32) & Strict RFC 8259 JSON Serialization
// ============================================================================
struct SequenceBinaryHeader {
	uint32_t magic = kSequenceBinaryMagic;
	uint32_t version = kSequenceBinaryVersion;
	uint32_t totalBytes = 0u;
	uint32_t crc32 = 0u;
	uint32_t sequenceId = 0u;
	uint32_t nameBytes = 0u;
	uint32_t fpsNum = 60u;
	uint32_t fpsDen = 1u;
	int64_t durationTicks = 0;
	uint8_t playbackMode = 0u;
	uint8_t blendInMode = 0u;
	uint8_t blendOutMode = 0u;
	uint8_t pad0 = 0u;
	float blendInDurationSec = 0.65f;
	float blendOutDurationSec = 0.75f;
	float handoffSpringOmega = 11.0f;
	uint32_t timeDilationCount = 0u;
	uint32_t cameraKeyCount = 0u;
	uint32_t facsKeyCount = 0u;
	uint32_t visemeKeyCount = 0u;
	uint32_t gazeKeyCount = 0u;
	uint32_t atmosphereKeyCount = 0u;
	uint32_t audioCueCount = 0u;
	uint32_t eventTriggerCount = 0u;
	uint32_t actorSliceCount = 0u;
	uint32_t actorTransformCount = 0u;
	uint32_t actorClipCount = 0u;
};

[[nodiscard]] inline std::vector<uint8_t> serializeSequenceBinary( const SequenceAsset& seq ) {
	std::vector<uint8_t> blob;
	blob.reserve( sizeof( SequenceBinaryHeader ) + seq.name.size() + seq.trackPayloadBytes() );

	SequenceBinaryHeader hdr{};
	hdr.sequenceId = seq.sequenceId;
	hdr.nameBytes = static_cast<uint32_t>( seq.name.size() );
	hdr.fpsNum = seq.frameRate.numerator;
	hdr.fpsDen = seq.frameRate.denominator;
	hdr.durationTicks = seq.duration.value;
	hdr.playbackMode = static_cast<uint8_t>( seq.playbackMode );
	hdr.blendInMode = static_cast<uint8_t>( seq.blendInMode );
	hdr.blendOutMode = static_cast<uint8_t>( seq.blendOutMode );
	hdr.blendInDurationSec = seq.blendInDurationSec;
	hdr.blendOutDurationSec = seq.blendOutDurationSec;
	hdr.handoffSpringOmega = seq.handoffSpringOmega;
	hdr.timeDilationCount = static_cast<uint32_t>( seq.timeDilationKeys.size() );
	hdr.cameraKeyCount = static_cast<uint32_t>( seq.cameraKeys.size() );
	hdr.facsKeyCount = static_cast<uint32_t>( seq.facsKeys.size() );
	hdr.visemeKeyCount = static_cast<uint32_t>( seq.visemeKeys.size() );
	hdr.gazeKeyCount = static_cast<uint32_t>( seq.gazeKeys.size() );
	hdr.atmosphereKeyCount = static_cast<uint32_t>( seq.atmosphereKeys.size() );
	hdr.audioCueCount = static_cast<uint32_t>( seq.audioCues.size() );
	hdr.eventTriggerCount = static_cast<uint32_t>( seq.eventTriggers.size() );
	hdr.actorSliceCount = static_cast<uint32_t>( seq.actorSlices.size() );
	hdr.actorTransformCount = static_cast<uint32_t>( seq.actorTransformKeys.size() );
	hdr.actorClipCount = static_cast<uint32_t>( seq.actorClips.size() );

	detail::appendBinaryValue( blob, hdr );
	detail::appendBinaryPod( blob, seq.name.data(), seq.name.size() );
	auto writeVec = [&]( const auto& vec ) {
		using Elem = typename std::remove_cvref_t<decltype( vec )>::value_type;
		if ( !vec.empty() )
			detail::appendBinaryPod( blob, vec.data(), vec.size() * sizeof( Elem ) );
	};
	writeVec( seq.timeDilationKeys );
	writeVec( seq.cameraKeys );
	writeVec( seq.facsKeys );
	writeVec( seq.visemeKeys );
	writeVec( seq.gazeKeys );
	writeVec( seq.atmosphereKeys );
	writeVec( seq.audioCues );
	writeVec( seq.eventTriggers );
	writeVec( seq.actorSlices );
	writeVec( seq.actorTransformKeys );
	writeVec( seq.actorClips );

	const uint32_t totalBytes = static_cast<uint32_t>( blob.size() );
	std::memcpy( blob.data() + offsetof( SequenceBinaryHeader, totalBytes ), &totalBytes,
				 sizeof( totalBytes ) );
	const uint32_t zeroCrc = 0u;
	std::memcpy( blob.data() + offsetof( SequenceBinaryHeader, crc32 ), &zeroCrc, sizeof( zeroCrc ) );
	const uint32_t crc = engine::core::fastCrc32( blob );
	std::memcpy( blob.data() + offsetof( SequenceBinaryHeader, crc32 ), &crc, sizeof( crc ) );
	return blob;
}

[[nodiscard]] inline engine::fx::Result<SequenceAsset, SequencerError>
deserializeSequenceBinary( std::span<const uint8_t> blob ) {
	using Res = engine::fx::Result<SequenceAsset, SequencerError>;
	if ( blob.size() < sizeof( SequenceBinaryHeader ) )
		return Res::failure( SequencerError::TruncatedBuffer );

	SequenceBinaryHeader hdr{};
	std::memcpy( &hdr, blob.data(), sizeof( hdr ) );
	if ( hdr.magic != kSequenceBinaryMagic )
		return Res::failure( SequencerError::BadMagic );
	if ( hdr.version != kSequenceBinaryVersion )
		return Res::failure( SequencerError::UnsupportedVersion );
	if ( hdr.totalBytes != blob.size() )
		return Res::failure( SequencerError::TruncatedBuffer );

	constexpr size_t kCrcOff = offsetof( SequenceBinaryHeader, crc32 );
	constexpr size_t kTailOff = kCrcOff + sizeof( uint32_t );
	constexpr uint32_t kZero = 0u;
	const uint32_t cHead = engine::core::resources::checksumUpdate( 0u, blob.data(), kCrcOff );
	const uint32_t cZero = engine::core::resources::checksumUpdate( cHead, &kZero, sizeof( kZero ) );
	const size_t tailBytes = blob.size() - kTailOff;
	const uint32_t cTail = engine::core::fastCrc32Update( 0u, blob.data() + kTailOff, tailBytes );
	const uint32_t computedCrc = engine::core::fastCrc32Combine( cZero, cTail, tailBytes );
	if ( computedCrc != hdr.crc32 )
		return Res::failure( SequencerError::CorruptChecksum );

	if ( hdr.fpsNum < 1u || hdr.fpsNum > 120000u || hdr.fpsDen < 1u || hdr.fpsDen > 10000u ||
		 hdr.durationTicks < 0 || hdr.durationTicks > std::numeric_limits<int64_t>::max() / 4 ||
		 hdr.playbackMode > 3u || hdr.blendInMode > 1u || hdr.blendOutMode > 1u ||
		 !std::isfinite( hdr.blendInDurationSec ) || hdr.blendInDurationSec < 0.0f ||
		 hdr.blendInDurationSec > 30.0f || !std::isfinite( hdr.blendOutDurationSec ) ||
		 hdr.blendOutDurationSec < 0.0f || hdr.blendOutDurationSec > 30.0f ||
		 !std::isfinite( hdr.handoffSpringOmega ) || hdr.handoffSpringOmega < 0.5f ||
		 hdr.handoffSpringOmega > 100.0f ) {
		return Res::failure( SequencerError::InvalidTrackData );
	}

	size_t cursor = sizeof( SequenceBinaryHeader );
	SequenceAsset seq{};
	seq.sequenceId = hdr.sequenceId;
	seq.frameRate = FrameRate{ hdr.fpsNum, hdr.fpsDen };
	seq.duration = SequenceTick( hdr.durationTicks );
	seq.playbackMode = static_cast<PlaybackMode>( hdr.playbackMode );
	seq.blendInMode = static_cast<HandoffBlendMode>( hdr.blendInMode );
	seq.blendOutMode = static_cast<HandoffBlendMode>( hdr.blendOutMode );
	seq.blendInDurationSec = hdr.blendInDurationSec;
	seq.blendOutDurationSec = hdr.blendOutDurationSec;
	seq.handoffSpringOmega = hdr.handoffSpringOmega;

	if ( hdr.nameBytes > blob.size() - cursor )
		return Res::failure( SequencerError::TruncatedBuffer );
	seq.name.assign( reinterpret_cast<const char*>( blob.data() + cursor ), hdr.nameBytes );
	cursor += hdr.nameBytes;

	auto readVec = [&]( auto& vec, uint32_t count ) -> bool {
		using Elem = typename std::remove_reference_t<decltype( vec )>::value_type;
		if ( size_t( count ) > ( blob.size() - cursor ) / sizeof( Elem ) )
			return false;
		const size_t bytes = size_t( count ) * sizeof( Elem );
		vec.resize( count );
		if ( bytes > 0u )
			std::memcpy( vec.data(), blob.data() + cursor, bytes );
		cursor += bytes;
		return true;
	};

	if ( !readVec( seq.timeDilationKeys, hdr.timeDilationCount ) ||
		 !readVec( seq.cameraKeys, hdr.cameraKeyCount ) || !readVec( seq.facsKeys, hdr.facsKeyCount ) ||
		 !readVec( seq.visemeKeys, hdr.visemeKeyCount ) || !readVec( seq.gazeKeys, hdr.gazeKeyCount ) ||
		 !readVec( seq.atmosphereKeys, hdr.atmosphereKeyCount ) ||
		 !readVec( seq.audioCues, hdr.audioCueCount ) || !readVec( seq.eventTriggers, hdr.eventTriggerCount ) ||
		 !readVec( seq.actorSlices, hdr.actorSliceCount ) ||
		 !readVec( seq.actorTransformKeys, hdr.actorTransformCount ) ||
		 !readVec( seq.actorClips, hdr.actorClipCount ) ) {
		return Res::failure( SequencerError::TruncatedBuffer );
	}

	if ( cursor != blob.size() )
		return Res::failure( SequencerError::InvalidTrackData );

	// Validate actor slices do not reference out-of-bounds keys.
	for ( const auto& sl : seq.actorSlices ) {
		if ( static_cast<uint64_t>( sl.transformOffset ) + sl.transformCount > seq.actorTransformKeys.size() ||
			 static_cast<uint64_t>( sl.clipOffset ) + sl.clipCount > seq.actorClips.size() ) {
			return Res::failure( SequencerError::InvalidTrackData );
		}
	}

	seq.finalizeTracks();
	return Res::success( std::move( seq ) );
}

[[nodiscard]] inline std::string serializeSequenceJson( const SequenceAsset& seq ) {
	std::ostringstream oss;
	oss << std::setprecision( 9 );
	oss << "{\n";
	oss << "  \"schema_version\": 1,\n";
	oss << "  \"sequence_id\": " << seq.sequenceId << ",\n";
	oss << "  \"name\": ";
	detail::appendJsonEscaped( oss, seq.name );
	oss << ",\n";
	oss << "  \"fps_num\": " << seq.frameRate.numerator << ",\n";
	oss << "  \"fps_den\": " << seq.frameRate.denominator << ",\n";
	oss << "  \"duration_ticks\": " << seq.duration.value << ",\n";
	oss << "  \"playback_mode\": " << static_cast<uint32_t>( seq.playbackMode ) << ",\n";
	oss << "  \"blend_in_sec\": " << seq.blendInDurationSec << ",\n";
	oss << "  \"blend_out_sec\": " << seq.blendOutDurationSec << ",\n";
	oss << "  \"handoff_spring_omega\": " << seq.handoffSpringOmega << ",\n";

	oss << "  \"camera_keys\": [";
	for ( size_t i = 0u; i < seq.cameraKeys.size(); ++i ) {
		const auto& k = seq.cameraKeys[i];
		const simd_quatf rq = k.rotation.unpack();
		const auto lens = k.lens();
		if ( i > 0u )
			oss << ',';
		oss << "\n    {\"tick\":" << k.timeTicks << ",\"shot_id\":" << k.shotId
			<< ",\"interp\":" << static_cast<uint32_t>( k.interpMode )
			<< ",\"cut\":" << ( k.isCutBoundary != 0u ? "true" : "false" ) << ",\"pos\":[" << k.posCm[0] << ','
			<< k.posCm[1] << ',' << k.posCm[2] << "],\"rot\":[" << rq.vector.x << ',' << rq.vector.y << ','
			<< rq.vector.z << ',' << rq.vector.w << "],\"focal_mm\":" << lens.focalLengthMm
			<< ",\"fstop\":" << lens.apertureFStop << ",\"focus_cm\":" << lens.focusDistanceCm
			<< ",\"exposure\":" << k.exposureEv100() << '}';
	}
	oss << "\n  ],\n";

	oss << "  \"viseme_keys\": [";
	for ( size_t i = 0u; i < seq.visemeKeys.size(); ++i ) {
		const auto& k = seq.visemeKeys[i];
		if ( i > 0u )
			oss << ',';
		oss << "\n    {\"tick\":" << k.time().value << ",\"viseme\":" << static_cast<uint32_t>( k.viseme )
			<< ",\"intensity\":" << k.intensity() << ",\"hold_sec\":" << k.holdSec()
			<< ",\"anticipation_sec\":" << k.anticipationSec() << ",\"release_sec\":" << k.releaseSec() << '}';
	}
	oss << "\n  ],\n";

	oss << "  \"event_triggers\": [";
	for ( size_t i = 0u; i < seq.eventTriggers.size(); ++i ) {
		const auto& k = seq.eventTriggers[i];
		if ( i > 0u )
			oss << ',';
		oss << "\n    {\"tick\":" << k.timeTicks << ",\"event_id\":" << k.eventId
			<< ",\"category_id\":" << k.categoryId << ",\"actor_id\":" << k.actorId
			<< ",\"policy\":" << static_cast<uint32_t>( k.firePolicy ) << ",\"p0\":" << k.param0
			<< ",\"p1\":" << k.param1 << ",\"p2\":" << k.param2 << ",\"flags\":" << k.flags << '}';
	}
	oss << "\n  ]\n";
	oss << "}\n";
	return oss.str();
}

[[nodiscard]] inline engine::fx::Result<SequenceAsset, SequencerError>
deserializeSequenceJson( std::string_view jsonText ) {
	using Res = engine::fx::Result<SequenceAsset, SequencerError>;
	auto parsed = engine::core::parseConfigJson( jsonText, "<sequence>" );
	if ( !parsed || !parsed.value().isObject() )
		return Res::failure( SequencerError::JsonParseError );

	engine::core::ConfigReader r( parsed.value().asObject(), "<sequence>" );
	(void)r.requireSchemaVersion( 1u );
	SequenceAsset seq{};
	seq.sequenceId = r.requireUint( "sequence_id", 0u, std::numeric_limits<uint32_t>::max() );
	seq.name = r.requireString( "name", true );
	seq.frameRate.numerator = r.requireUint( "fps_num", 1u, 120000u );
	seq.frameRate.denominator = r.requireUint( "fps_den", 1u, 10000u );
	seq.duration =
		SequenceTick( r.requireInt64( "duration_ticks", 0, std::numeric_limits<int64_t>::max() / 4 ) );
	seq.playbackMode = static_cast<PlaybackMode>( r.requireUint( "playback_mode", 0u, 3u ) );
	seq.blendInDurationSec = r.requireFloat( "blend_in_sec", 0.0f, 30.0f );
	seq.blendOutDurationSec = r.requireFloat( "blend_out_sec", 0.0f, 30.0f );
	seq.handoffSpringOmega = r.requireFloat( "handoff_spring_omega", 0.5f, 100.0f );

	r.requireObjectArray(
		"camera_keys", 0u, std::numeric_limits<size_t>::max(), [&]( size_t, engine::core::ConfigReader& k ) {
			CameraTrackKey ck{};
			ck.timeTicks = k.requireInt64( "tick", 0, std::numeric_limits<int64_t>::max() / 4 );
			ck.shotId = static_cast<uint16_t>( k.requireUint( "shot_id", 0u, 65535u ) );
			ck.interpMode = static_cast<uint8_t>( k.requireUint( "interp", 0u, 3u ) );
			ck.isCutBoundary = k.requireBool( "cut" ) ? 1u : 0u;
			detail::storeVec3( ck.posCm, k.requireVec3As<simd_float3>( "pos", -1e8f, 1e8f ) );
			std::array<float, 4> rq{ 0.0f, 0.0f, 0.0f, 1.0f };
			k.requireFloatArray( "rot", rq, -2.0f, 2.0f );
			const float qLenSq = rq[0] * rq[0] + rq[1] * rq[1] + rq[2] * rq[2] + rq[3] * rq[3];
			if ( !std::isfinite( qLenSq ) || qLenSq < 1e-8f ) {
				k.fail( engine::core::ConfigErrorCode::RangeViolation, "rot",
						"camera rotation quaternion must have non-zero norm" );
			} else {
				ck.rotation = PackedQuat64::pack( simd_quaternion( rq[0], rq[1], rq[2], rq[3] ) );
			}
			engine::camera::CameraLens lens{};
			lens.focalLengthMm = k.requireFloat( "focal_mm", 8.0f, 400.0f );
			lens.apertureFStop = k.requireFloat( "fstop", 0.7f, 32.0f );
			lens.focusDistanceCm = k.requireFloat( "focus_cm", 1.0f, 1e7f );
			ck.setLens( lens );
			ck.exposure_x1024 = detail::quantFixedS16( k.requireFloat( "exposure", -20.0f, 20.0f ), 1024.0f );
			seq.cameraKeys.push_back( ck );
		} );

	r.requireObjectArray(
		"viseme_keys", 0u, std::numeric_limits<size_t>::max(), [&]( size_t, engine::core::ConfigReader& k ) {
			const SequenceTick t( k.requireInt64( "tick", 0, std::numeric_limits<int64_t>::max() / 4 ) );
			const auto v = static_cast<Viseme>( k.requireUint( "viseme", 0u, kVisemeCount - 1u ) );
			const float intensity = k.requireFloat( "intensity", 0.0f, 1.0f );
			const float hold = k.requireFloat( "hold_sec", 0.0f, 6.5f );
			const float ant = k.requireFloat( "anticipation_sec", 0.0f, 2.0f );
			const float rel = k.requireFloat( "release_sec", 0.0f, 2.0f );
			seq.visemeKeys.push_back( VisemeKeyframe::make( t, v, intensity, hold, ant, rel ) );
		} );

	r.requireObjectArray(
		"event_triggers", 0u, std::numeric_limits<size_t>::max(), [&]( size_t, engine::core::ConfigReader& k ) {
			EventTriggerKey ek{};
			ek.timeTicks = k.requireInt64( "tick", 0, std::numeric_limits<int64_t>::max() / 4 );
			ek.eventId = k.requireUint( "event_id", 0u, std::numeric_limits<uint32_t>::max() );
			ek.categoryId = static_cast<uint16_t>( k.requireUint( "category_id", 0u, 65535u ) );
			ek.actorId = static_cast<uint16_t>( k.requireUint( "actor_id", 0u, 65535u ) );
			ek.firePolicy = static_cast<uint8_t>( k.requireUint( "policy", 0u, 1u ) );
			ek.param0 = k.requireFloat( "p0", -1e9f, 1e9f );
			ek.param1 = k.requireFloat( "p1", -1e9f, 1e9f );
			ek.param2 = k.requireFloat( "p2", -1e9f, 1e9f );
			ek.flags = static_cast<uint16_t>( k.requireUint( "flags", 0u, 65535u ) );
			seq.eventTriggers.push_back( ek );
		} );

	if ( !r.finishStrict() )
		return Res::failure( SequencerError::JsonParseError );

	seq.finalizeTracks();
	return Res::success( std::move( seq ) );
}

// ============================================================================
// Gameplay Camera Snapshot for Seamless C1/C2 Handoff
// ============================================================================
struct LiveCameraInput {
	engine::camera::CameraPose pose{};
	simd_float3 velocityCmPerSec{ 0.0f, 0.0f, 0.0f };
	float focalLengthVelMmPerSec = 0.0f;
	float exposureEv100 = 0.0f;
};

// ============================================================================
// SequencePlayer: Lightweight Shared-Resource Instance (Zero Steady-State Allocs)
// ============================================================================
class SequencePlayer {
	const SequenceAsset* sequence_ = nullptr;
	SequencerConfig cfg_{};

	SequenceTick rawTick_{};
	SequenceTick currentTick_{};
	SequenceTick lastEventEvalTick_{};
	SequenceTick lastEventEvalRawTick_{};
	uint32_t loopCount_ = 0u;
	uint32_t lastShotId_ = 0u;
	bool hasEvaluated_ = false;
	bool finished_ = false;
	bool reversed_ = false;
	bool playing_ = false;

	// Independent resting facial micro-timing clock (decoupled from cuts & time-dilation)
	double restingClockSec_ = 0.0;

	// Seamless Gameplay <-> Cutscene Camera Handoff state (exact SequenceTick prevents float32 drift!)
	HandoffPhase handoffPhase_ = HandoffPhase::Inactive;
	HandoffBlendMode handoffMode_ = HandoffBlendMode::QuinticC2;
	bool autoBlendOut_ = true;
	SequenceTick handoffElapsedTicks_{};
	SequenceTick handoffDurationTicks_{};

	simd_float3 inertialPosOffsetCm_{ 0.0f, 0.0f, 0.0f };
	simd_float3 inertialPosVelCm_{ 0.0f, 0.0f, 0.0f };
	float inertialFocalOffsetMm_ = 0.0f;
	float inertialFocalVelMm_ = 0.0f;
	simd_quatf inertialRotStart_ = simd_quaternion( 0.0f, 0.0f, 0.0f, 1.0f );
	float inertialRotWeight_ = 0.0f;
	float inertialRotVel_ = 0.0f;

	// Pre-allocated fired event bitmasks (sized ONCE in bind() -> 0 allocs in evaluate()!)
	std::vector<uint64_t> firedAudioBits_{};
	std::vector<uint64_t> firedTriggerBits_{};

	static bool testBit( const std::vector<uint64_t>& bits, size_t idx ) noexcept {
		const size_t w = idx >> 6u;
		return ( w < bits.size() ) && ( ( bits[w] & ( 1ull << ( idx & 63u ) ) ) != 0ull );
	}

	static void setBit( std::vector<uint64_t>& bits, size_t idx ) noexcept {
		const size_t w = idx >> 6u;
		if ( w < bits.size() )
			bits[w] |= ( 1ull << ( idx & 63u ) );
	}

	static void clearBit( std::vector<uint64_t>& bits, size_t idx ) noexcept {
		const size_t w = idx >> 6u;
		if ( w < bits.size() )
			bits[w] &= ~( 1ull << ( idx & 63u ) );
	}

	void foldRawTick( SequenceTick raw, SequenceTick& outFolded, uint32_t& outLoop, bool& outFinished,
					  bool& outReversed ) const noexcept {
		outFinished = false;
		outReversed = false;
		outLoop = 0u;
		if ( sequence_ == nullptr || sequence_->duration.value <= 0 ) {
			outFolded = SequenceTick( 0 );
			return;
		}
		const int64_t dur = sequence_->duration.value;
		const int64_t r = std::max<int64_t>( raw.value, 0 );
		switch ( sequence_->playbackMode ) {
			case PlaybackMode::Once:
				if ( r >= dur ) {
					outFolded = SequenceTick( dur );
					outFinished = true;
				} else {
					outFolded = SequenceTick( r );
				}
				break;
			case PlaybackMode::HoldEnd:
				outFolded = SequenceTick( std::min( r, dur ) );
				break;
			case PlaybackMode::Loop:
				outLoop = static_cast<uint32_t>( r / dur );
				outFolded = SequenceTick( r % dur );
				break;
			case PlaybackMode::PingPong: {
				const int64_t period = dur * 2LL;
				outLoop = static_cast<uint32_t>( r / period );
				const int64_t rem = r % period;
				if ( rem <= dur ) {
					outFolded = SequenceTick( rem );
					outReversed = false;
				} else {
					outFolded = SequenceTick( period - rem );
					outReversed = true;
				}
				break;
			}
		}
	}

	float evaluateTimeDilationAt( SequenceTick tick ) const noexcept {
		if ( sequence_ == nullptr || sequence_->timeDilationKeys.empty() )
			return 1.0f;
		const auto& keys = sequence_->timeDilationKeys;
		if ( keys.size() == 1u || tick <= keys.front().time() )
			return std::clamp( keys.front().scale(), cfg_.minTimeDilation, cfg_.maxTimeDilation );
		if ( tick >= keys.back().time() )
			return std::clamp( keys.back().scale(), cfg_.minTimeDilation, cfg_.maxTimeDilation );

		const auto it =
			std::upper_bound( keys.begin(), keys.end(), tick,
							  []( SequenceTick t, const TimeDilationKey& k ) { return t < k.time(); } );
		const size_t i1 = static_cast<size_t>( it - keys.begin() );
		const size_t i0 = i1 - 1u;
		const double dt = std::max( ( keys[i1].time() - keys[i0].time() ).toSeconds(), 1e-9 );
		const float u =
			std::clamp( static_cast<float>( ( tick - keys[i0].time() ).toSeconds() / dt ), 0.0f, 1.0f );
		const float w = ( keys[i0].smooth != 0u ) ? detail::cubicSmoothstep( u ) : u;
		return std::clamp( keys[i0].scale() + ( keys[i1].scale() - keys[i0].scale() ) * w, cfg_.minTimeDilation,
						   cfg_.maxTimeDilation );
	}

	CameraEvalSample evaluateRawCamera( SequenceTick tick ) const noexcept {
		CameraEvalSample out{};
		if ( sequence_ == nullptr || sequence_->cameraKeys.empty() )
			return out;

		const auto& keys = sequence_->cameraKeys;
		out.valid = true;
		if ( keys.size() == 1u || tick <= keys.front().time() ) {
			out.pose.positionCm = keys.front().positionCm();
			out.pose.rotation = keys.front().rotation.unpack();
			out.pose.lens = keys.front().lens();
			out.velocityCmPerSec = keys.front().outTangentCmPerSec();
			out.focalLengthVelMmPerSec = keys.front().focalOutTanMmPerSec;
			out.exposureEv100 = keys.front().exposureEv100();
			out.shotId = keys.front().shotId;
			return out;
		}
		if ( tick >= keys.back().time() ) {
			out.pose.positionCm = keys.back().positionCm();
			out.pose.rotation = keys.back().rotation.unpack();
			out.pose.lens = keys.back().lens();
			out.velocityCmPerSec = keys.back().inTangentCmPerSec();
			out.focalLengthVelMmPerSec = keys.back().focalInTanMmPerSec;
			out.exposureEv100 = keys.back().exposureEv100();
			out.shotId = keys.back().shotId;
			return out;
		}

		const auto it =
			std::upper_bound( keys.begin(), keys.end(), tick,
							  []( SequenceTick t, const CameraTrackKey& k ) { return t < k.time(); } );
		const size_t i1 = static_cast<size_t>( it - keys.begin() );
		const size_t i0 = i1 - 1u;
		const auto& k0 = keys[i0];
		const auto& k1 = keys[i1];

		if ( k0.mode() == CameraInterpMode::HardCut || k1.isCutBoundary != 0u ) {
			out.pose.positionCm = k0.positionCm();
			out.pose.rotation = k0.rotation.unpack();
			out.pose.lens = k0.lens();
			out.exposureEv100 = k0.exposureEv100();
			out.shotId = k0.shotId;
			out.cutOccurred = ( tick == k0.time() && k0.isCutBoundary != 0u );
			return out;
		}

		const double dt = std::max( ( k1.time() - k0.time() ).toSeconds(), 1e-9 );
		const float dtF = static_cast<float>( dt );
		const float invDt = static_cast<float>( 1.0 / dt );
		const float u = std::clamp( static_cast<float>( ( tick - k0.time() ).toSeconds() / dt ), 0.0f, 1.0f );

		const simd_float3 p0 = k0.positionCm();
		const simd_float3 p1 = k1.positionCm();
		const simd_quatf q0 = k0.rotation.unpack();
		const simd_quatf q1 = engine::camera::detail::alignHemisphere( q0, k1.rotation.unpack() );
		const auto l0 = k0.lens();
		const auto l1 = k1.lens();

		if ( k0.mode() == CameraInterpMode::Linear ) {
			out.pose.positionCm = p0 + ( p1 - p0 ) * u;
			out.velocityCmPerSec = ( p1 - p0 ) * invDt;
			out.pose.rotation = simd_normalize( simd_slerp( q0, q1, u ) );
			out.angularVelocityRadPerSec = detail::quatDeltaToAngularVel( q0, q1, dtF );
			out.pose.lens = engine::camera::lerpLens( l0, l1, u );
			out.focalLengthVelMmPerSec = ( l1.focalLengthMm - l0.focalLengthMm ) * invDt;
			out.exposureEv100 = k0.exposureEv100() + ( k1.exposureEv100() - k0.exposureEv100() ) * u;
		} else {
			const simd_float3 m0 = k0.outTangentCmPerSec() * dtF;
			const simd_float3 m1 = k1.inTangentCmPerSec() * dtF;
			out.pose.positionCm = detail::evalCubicHermitePos( p0, m0, p1, m1, u );
			out.velocityCmPerSec = detail::evalCubicHermiteDeriv( p0, m0, p1, m1, u, invDt );

			const simd_quatf s0 = k0.squadTangent.unpack();
			const simd_quatf s1 = k1.squadTangent.unpack();
			out.pose.rotation = engine::camera::detail::squadInterpolate( q0, q1, s0, s1, u );
			const float eps = 1e-3f;
			const float ua = std::max( 0.0f, u - eps );
			const float ub = std::min( 1.0f, u + eps );
			const simd_quatf qa = engine::camera::detail::squadInterpolate( q0, q1, s0, s1, ua );
			const simd_quatf qb = engine::camera::detail::squadInterpolate( q0, q1, s0, s1, ub );
			out.angularVelocityRadPerSec = detail::quatDeltaToAngularVel( qa, qb, ( ub - ua ) * dtF );

			const float s = detail::cubicSmoothstep( u );
			out.pose.lens = engine::camera::lerpLens( l0, l1, s );
			const float fm0 = k0.focalOutTanMmPerSec * dtF;
			const float fm1 = k1.focalInTanMmPerSec * dtF;
			out.pose.lens.focalLengthMm =
				std::clamp( detail::evalCubicHermiteScalar( l0.focalLengthMm, fm0, l1.focalLengthMm, fm1, u ),
							8.0f, 400.0f );
			out.focalLengthVelMmPerSec =
				detail::evalCubicHermiteScalarDeriv( l0.focalLengthMm, fm0, l1.focalLengthMm, fm1, u, invDt );
			out.exposureEv100 = k0.exposureEv100() + ( k1.exposureEv100() - k0.exposureEv100() ) * s;
		}

		out.shotId = k0.shotId;
		out.cutOccurred = ( tick == k0.time() && k0.isCutBoundary != 0u );
		return out;
	}

	uint32_t resolvedFacsChannelCount() const noexcept {
		const uint32_t seqCh = sequence_ ? sequence_->facsChannelCount() : 0u;
		uint32_t want = std::max( { kBuiltinFacsChannelCount, cfg_.defaultFacsChannels, seqCh } );
		if ( cfg_.maxFacsChannels > 0u )
			want = std::min( want, std::max( kBuiltinFacsChannelCount, cfg_.maxFacsChannels ) );
		return std::min( want, kFacsEncodingMaxChannels );
	}

	uint32_t resolvedActorCount() const noexcept {
		const uint32_t seqActors = sequence_ ? static_cast<uint32_t>( sequence_->actorSlices.size() ) : 0u;
		return ( cfg_.maxSequenceActors > 0u ) ? std::min( seqActors, cfg_.maxSequenceActors ) : seqActors;
	}

	uint32_t resolvedMaxClipsForActor( uint32_t sliceClipCount ) const noexcept {
		return ( cfg_.maxActiveClipsPerActor > 0u ) ? std::min( sliceClipCount, cfg_.maxActiveClipsPerActor )
													: sliceClipCount;
	}

	uint32_t resolvedMaxEventsPerStep() const noexcept {
		return ( cfg_.maxEventsPerStep > 0u ) ? cfg_.maxEventsPerStep : std::numeric_limits<uint32_t>::max();
	}

	uint32_t resolvedEventReserve( size_t trackEventCount ) const noexcept {
		const uint32_t cap = resolvedMaxEventsPerStep();
		const uint32_t init = std::min<uint32_t>( cfg_.initialEventsPerStep, cap );
		const uint32_t trackNeed = static_cast<uint32_t>( std::min<size_t>( trackEventCount, size_t( cap ) ) );
		return std::max( init, trackNeed );
	}

	void ensureEvaluationPrepared( SequenceEvaluation& out ) const {
		const uint32_t facsCount = resolvedFacsChannelCount();
		if ( out.facial.facsWeights.size() < facsCount )
			out.facial.facsWeights.resize( facsCount, 0.0f );
		if ( out.facial.facsAuthoringMask.size() < facsCount )
			out.facial.facsAuthoringMask.resize( facsCount, 0.0f );

		const uint32_t actorCount = resolvedActorCount();
		const uint32_t initActors = ( cfg_.maxSequenceActors > 0u )
										? std::min( cfg_.initialSequenceActors, cfg_.maxSequenceActors )
										: cfg_.initialSequenceActors;
		const uint32_t actorCap = std::max( actorCount, initActors );
		if ( out.actors.size() < actorCap )
			out.actors.resize( actorCap );

		const uint32_t initClips =
			( cfg_.maxActiveClipsPerActor > 0u )
				? std::min( cfg_.initialActiveClipsPerActor, cfg_.maxActiveClipsPerActor )
				: cfg_.initialActiveClipsPerActor;
		for ( uint32_t a = 0u; a < actorCount; ++a ) {
			const uint32_t sliceClips =
				sequence_ ? resolvedMaxClipsForActor( sequence_->actorSlices[a].clipCount ) : 0u;
			const uint32_t clipCap = std::max( initClips, sliceClips );
			if ( out.actors[a].activeClips.capacity() < clipCap )
				out.actors[a].activeClips.reserve( clipCap );
		}

		const uint32_t audioCap = resolvedEventReserve( sequence_ ? sequence_->audioCues.size() : 0u );
		const uint32_t trigCap = resolvedEventReserve( sequence_ ? sequence_->eventTriggers.size() : 0u );
		if ( out.firedAudioCues.capacity() < audioCap )
			out.firedAudioCues.reserve( audioCap );
		if ( out.firedTriggers.capacity() < trigCap )
			out.firedTriggers.reserve( trigCap );
	}

	void evaluateFacialTrack( SequenceTick tick, simd_float3 headWorldPosCm, simd_quatf headWorldRot,
							  FacialEvalSample& out ) const noexcept {
		const uint32_t facsCount = resolvedFacsChannelCount();
		out.resetPreservingCapacity( facsCount );
		if ( sequence_ == nullptr )
			return;

		const double timeSec = tick.toSeconds();
		out.valid =
			!sequence_->facsKeys.empty() || !sequence_->visemeKeys.empty() || !sequence_->gazeKeys.empty();

		const uint32_t sliceLimit =
			std::min<uint32_t>( facsCount, static_cast<uint32_t>( sequence_->facsSlices.size() ) );
		for ( uint32_t ch = 0u; ch < sliceLimit; ++ch ) {
			const auto slice = sequence_->facsSlices[ch];
			if ( slice.count == 0u )
				continue;
			const auto begin = sequence_->facsKeys.begin() + slice.offset;
			const auto end = begin + slice.count;
			if ( slice.count == 1u || tick <= begin->time() ) {
				out.facsWeights[ch] = begin->value();
				out.facsAuthoringMask[ch] = begin->overrideWeight();
			} else if ( tick >= ( end - 1 )->time() ) {
				out.facsWeights[ch] = ( end - 1 )->value();
				out.facsAuthoringMask[ch] = ( end - 1 )->overrideWeight();
			} else {
				const auto it = std::upper_bound(
					begin, end, tick, []( SequenceTick t, const FacsKeyframe& k ) { return t < k.time(); } );
				const auto& k1 = *it;
				const auto& k0 = *( it - 1 );
				const double dt = std::max( ( k1.time() - k0.time() ).toSeconds(), 1e-9 );
				const float u =
					std::clamp( static_cast<float>( ( tick - k0.time() ).toSeconds() / dt ), 0.0f, 1.0f );
				const float w = k0.smooth() ? detail::cubicSmoothstep( u ) : u;
				out.facsWeights[ch] = k0.value() + ( k1.value() - k0.value() ) * w;
				out.facsAuthoringMask[ch] =
					k0.overrideWeight() + ( k1.overrideWeight() - k0.overrideWeight() ) * w;
			}
		}

		if ( !sequence_->visemeKeys.empty() ) {
			std::array<float, kVisemeCount> accum{};
			float totalWeight = 0.0f;
			float closureDominance = 0.0f;

			for ( const auto& vk : sequence_->visemeKeys ) {
				const double onset = vk.time().toSeconds();
				const float antF = vk.anticipationSec();
				const float relF = vk.releaseSec();
				const double ant = ( antF > 0.0f ) ? static_cast<double>( antF )
												   : static_cast<double>( cfg_.defaultVisemeAnticipationSec );
				const double rel = ( relF > 0.0f ) ? static_cast<double>( relF )
												   : static_cast<double>( cfg_.defaultVisemeReleaseSec );
				const double holdEnd = onset + static_cast<double>( vk.holdSec() );
				if ( timeSec < onset - ant || timeSec > holdEnd + rel )
					continue;

				float env = 1.0f;
				if ( timeSec < onset )
					env = detail::cubicSmoothstep( static_cast<float>( ( timeSec - ( onset - ant ) ) / ant ) );
				else if ( timeSec > holdEnd )
					env = 1.0f - detail::cubicSmoothstep( static_cast<float>( ( timeSec - holdEnd ) / rel ) );

				const float intens = vk.intensity();
				float dom = env * intens;
				if ( detail::isClosureViseme( vk.visemeId() ) ) {
					dom *= cfg_.bilabialDominanceBoost;
					closureDominance = std::max( closureDominance, env * intens );
				}
				const size_t vIdx = static_cast<size_t>( vk.viseme );
				if ( vIdx < kVisemeCount ) {
					accum[vIdx] += dom;
					totalWeight += dom;
				}
			}

			if ( closureDominance > 0.01f ) {
				const float vowelSuppress = 1.0f - std::clamp( closureDominance * 0.72f, 0.0f, 0.85f );
				totalWeight = 0.0f;
				for ( uint32_t v = 0u; v < kVisemeCount; ++v ) {
					if ( !detail::isClosureViseme( static_cast<Viseme>( v ) ) )
						accum[v] *= vowelSuppress;
					totalWeight += accum[v];
				}
			}

			const float normScale = ( totalWeight > 1.0f ) ? ( 1.0f / totalWeight ) : 1.0f;
			float bestW = 0.0f;
			Viseme bestV = Viseme::Silence;
			for ( uint32_t v = 0u; v < kVisemeCount; ++v ) {
				out.visemeWeights[v] = std::clamp( accum[v] * normScale, 0.0f, 1.0f );
				if ( v != 0u && out.visemeWeights[v] > bestW ) {
					bestW = out.visemeWeights[v];
					bestV = static_cast<Viseme>( v );
				}
			}
			out.dominantViseme = bestV;

			std::array<float, kBuiltinFacsChannelCount> lipFacs{};
			detail::projectVisemesToLipFacs( out.visemeWeights, lipFacs );
			const float speechActivity = std::clamp( totalWeight, 0.0f, 1.0f );
			const uint32_t lipLimit = std::min<uint32_t>( kBuiltinFacsChannelCount, facsCount );
			for ( uint32_t ch = static_cast<uint32_t>( FacsChannel::JawOpen ); ch < lipLimit; ++ch ) {
				if ( lipFacs[ch] > 1e-4f ) {
					const float authMask = out.facsAuthoringMask[ch];
					out.facsWeights[ch] = std::clamp(
						out.facsWeights[ch] * authMask + lipFacs[ch] * ( 1.0f - authMask * 0.5f ), 0.0f, 1.0f );
					out.facsAuthoringMask[ch] = std::max( out.facsAuthoringMask[ch], speechActivity );
				}
			}
		}

		// Independent resting facial micro-timing (autonomous breathing + spontaneous blink).
		const double breathPhase =
			std::fmod( restingClockSec_ * static_cast<double>( cfg_.restingBreathHz ), 1.0 );
		out.restingBreathPhase = static_cast<float>( breathPhase );
		const float breathWave = 0.5f - 0.5f * std::cos( static_cast<float>( breathPhase ) * 2.0f * kSeqPi );

		const double blinkPeriod = std::max( static_cast<double>( cfg_.restingBlinkIntervalSec ), 0.5 );
		const double blinkDur = std::max( static_cast<double>( cfg_.restingBlinkDurationSec ), 0.05 );
		const double blinkPhase = std::fmod( restingClockSec_, blinkPeriod );
		float restingBlink = 0.0f;
		if ( blinkPhase < blinkDur ) {
			const float u = static_cast<float>( blinkPhase / blinkDur );
			restingBlink = ( u < 0.35f ) ? detail::cubicSmoothstep( u / 0.35f )
										 : ( 1.0f - detail::cubicSmoothstep( ( u - 0.35f ) / 0.65f ) );
		}
		out.restingBlinkWeight = restingBlink;

		auto blendRestingChannel = [&]( FacsChannel ch, float restVal ) noexcept {
			const size_t idx = static_cast<size_t>( ch );
			if ( idx >= out.facsWeights.size() )
				return;
			const float restMask = 1.0f - std::clamp( out.facsAuthoringMask[idx], 0.0f, 1.0f );
			out.facsWeights[idx] = std::clamp( out.facsWeights[idx] + restVal * restMask, 0.0f, 1.0f );
		};
		blendRestingChannel( FacsChannel::EyeBlinkLeft, restingBlink );
		blendRestingChannel( FacsChannel::EyeBlinkRight, restingBlink );
		blendRestingChannel( FacsChannel::NostrilFlare, breathWave * 0.08f );
		blendRestingChannel( FacsChannel::JawOpen, breathWave * 0.025f );

		if ( !sequence_->gazeKeys.empty() ) {
			const auto& gkeys = sequence_->gazeKeys;
			simd_float3 targetPos = gkeys.front().targetPosCm();
			float gazeW = gkeys.front().gazeWeight();
			float headFollowW = gkeys.front().headFollowWeight();
			float blinkMaskStr = gkeys.front().blinkMaskStrength();

			if ( gkeys.size() > 1u && tick > gkeys.front().time() ) {
				if ( tick >= gkeys.back().time() ) {
					targetPos = gkeys.back().targetPosCm();
					gazeW = gkeys.back().gazeWeight();
					headFollowW = gkeys.back().headFollowWeight();
					blinkMaskStr = gkeys.back().blinkMaskStrength();
				} else {
					const auto it = std::upper_bound(
						gkeys.begin(), gkeys.end(), tick,
						[]( SequenceTick t, const GazeKeyframe& k ) { return t < k.time(); } );
					const auto& k1 = *it;
					const auto& k0 = *( it - 1 );
					if ( k1.isCutBoundary != 0u ) {
						targetPos = k0.targetPosCm();
						gazeW = k0.gazeWeight();
						headFollowW = k0.headFollowWeight();
						blinkMaskStr = k0.blinkMaskStrength();
					} else {
						const double dt = std::max( ( k1.time() - k0.time() ).toSeconds(), 1e-9 );
						const float u = detail::cubicSmoothstep(
							static_cast<float>( ( tick - k0.time() ).toSeconds() / dt ) );
						targetPos = k0.targetPosCm() + ( k1.targetPosCm() - k0.targetPosCm() ) * u;
						gazeW = k0.gazeWeight() + ( k1.gazeWeight() - k0.gazeWeight() ) * u;
						headFollowW =
							k0.headFollowWeight() + ( k1.headFollowWeight() - k0.headFollowWeight() ) * u;
						blinkMaskStr =
							k0.blinkMaskStrength() + ( k1.blinkMaskStrength() - k0.blinkMaskStrength() ) * u;
					}
				}
			}

			out.gazeTargetWorldCm = targetPos;
			const float maxBlink =
				std::max( out.facsWeights[static_cast<size_t>( FacsChannel::EyeBlinkLeft )],
						  out.facsWeights[static_cast<size_t>( FacsChannel::EyeBlinkRight )] );
			const float blinkMask =
				detail::cubicSmoothstepRange( cfg_.blinkMaskThreshold, 1.0f, maxBlink ) * blinkMaskStr;
			out.blinkMaskFactor = std::clamp( blinkMask, 0.0f, 1.0f );
			out.effectiveGazeWeight = std::clamp( gazeW * ( 1.0f - out.blinkMaskFactor ), 0.0f, 1.0f );
			out.headFollowWeight = headFollowW * ( 1.0f - 0.5f * out.blinkMaskFactor );

			const simd_float3 deltaWorld = targetPos - headWorldPosCm;
			const simd_float3 localDir = simd_act( simd_inverse( headWorldRot ), deltaWorld );
			const float horizLen = std::hypot( localDir.x, localDir.y );
			const float rawYaw = ( horizLen > 1e-4f ) ? std::atan2( localDir.y, localDir.x ) : 0.0f;
			const float rawPitch = ( horizLen > 1e-4f || std::abs( localDir.z ) > 1e-4f )
									   ? std::atan2( localDir.z, horizLen )
									   : 0.0f;

			const float maxYaw = cfg_.maxEyeYawDeg * kSeqDegToRad;
			const float maxUp = cfg_.maxEyePitchUpDeg * kSeqDegToRad;
			const float maxDown = cfg_.maxEyePitchDownDeg * kSeqDegToRad;
			out.eyeYawRad = std::clamp( rawYaw, -maxYaw, maxYaw ) * out.effectiveGazeWeight;
			out.eyePitchRad = std::clamp( rawPitch, -maxDown, maxUp ) * out.effectiveGazeWeight;

			const float yawNorm = ( maxYaw > 1e-4f ) ? ( out.eyeYawRad / maxYaw ) : 0.0f;
			const float pitchUpNorm = ( maxUp > 1e-4f ) ? std::max( 0.0f, out.eyePitchRad / maxUp ) : 0.0f;
			const float pitchDownNorm =
				( maxDown > 1e-4f ) ? std::max( 0.0f, -out.eyePitchRad / maxDown ) : 0.0f;

			out.facsWeights[static_cast<size_t>( FacsChannel::EyeLookUpLeft )] =
				std::max( out.facsWeights[static_cast<size_t>( FacsChannel::EyeLookUpLeft )], pitchUpNorm );
			out.facsWeights[static_cast<size_t>( FacsChannel::EyeLookUpRight )] =
				std::max( out.facsWeights[static_cast<size_t>( FacsChannel::EyeLookUpRight )], pitchUpNorm );
			out.facsWeights[static_cast<size_t>( FacsChannel::EyeLookDownLeft )] =
				std::max( out.facsWeights[static_cast<size_t>( FacsChannel::EyeLookDownLeft )], pitchDownNorm );
			out.facsWeights[static_cast<size_t>( FacsChannel::EyeLookDownRight )] = std::max(
				out.facsWeights[static_cast<size_t>( FacsChannel::EyeLookDownRight )], pitchDownNorm );
			if ( yawNorm >= 0.0f ) {
				out.facsWeights[static_cast<size_t>( FacsChannel::EyeLookOutLeft )] = yawNorm;
				out.facsWeights[static_cast<size_t>( FacsChannel::EyeLookInRight )] = yawNorm;
			} else {
				out.facsWeights[static_cast<size_t>( FacsChannel::EyeLookInLeft )] = -yawNorm;
				out.facsWeights[static_cast<size_t>( FacsChannel::EyeLookOutRight )] = -yawNorm;
			}
			const float lidDrop = pitchDownNorm * cfg_.eyelidGazeCoupling;
			out.facsWeights[static_cast<size_t>( FacsChannel::EyeBlinkLeft )] =
				std::max( out.facsWeights[static_cast<size_t>( FacsChannel::EyeBlinkLeft )], lidDrop );
			out.facsWeights[static_cast<size_t>( FacsChannel::EyeBlinkRight )] =
				std::max( out.facsWeights[static_cast<size_t>( FacsChannel::EyeBlinkRight )], lidDrop );
		}
	}

	AtmosphereEvalSample evaluateAtmosphereTrack( SequenceTick tick ) const noexcept {
		AtmosphereEvalSample out{};
		if ( sequence_ == nullptr || sequence_->atmosphereKeys.empty() )
			return out;
		const auto& keys = sequence_->atmosphereKeys;
		out.valid = true;
		if ( keys.size() == 1u || tick <= keys.front().time() ) {
			out.state = keys.front().unpackState();
			out.overrideWeight = keys.front().overrideWeight();
			out.domainMask = keys.front().domainMask;
			return out;
		}
		if ( tick >= keys.back().time() ) {
			out.state = keys.back().unpackState();
			out.overrideWeight = keys.back().overrideWeight();
			out.domainMask = keys.back().domainMask;
			return out;
		}
		const auto it =
			std::upper_bound( keys.begin(), keys.end(), tick,
							  []( SequenceTick t, const AtmosphereKeyframe& k ) { return t < k.time(); } );
		const auto& k1 = *it;
		const auto& k0 = *( it - 1 );
		const double dt = std::max( ( k1.time() - k0.time() ).toSeconds(), 1e-9 );
		const float u = detail::cubicSmoothstep( static_cast<float>( ( tick - k0.time() ).toSeconds() / dt ) );
		out.state = detail::lerpAtmosphereState( k0.unpackState(), k1.unpackState(), u );
		out.overrideWeight = k0.overrideWeight() + ( k1.overrideWeight() - k0.overrideWeight() ) * u;
		out.domainMask = static_cast<uint32_t>( k0.domainMask | k1.domainMask );
		return out;
	}

	void evaluateActorTracks( SequenceTick tick, SequenceEvaluation& eval ) const {
		eval.actorCount = 0u;
		if ( sequence_ == nullptr )
			return;
		const double timeSec = tick.toSeconds();
		const uint32_t maxActors = resolvedActorCount();
		for ( uint32_t a = 0u; a < maxActors; ++a ) {
			const auto& sl = sequence_->actorSlices[a];
			ActorEvalSample& dst = eval.actors[eval.actorCount++];
			dst.resetPreservingCapacity();
			dst.actorId = sl.actorId;

			if ( sl.transformCount > 0u ) {
				const auto tks = std::span<const ActorTransformKey>(
					sequence_->actorTransformKeys.data() + sl.transformOffset, sl.transformCount );
				if ( tks.size() == 1u || tick <= tks.front().time() ) {
					dst.positionCm = tks.front().positionCm();
					dst.rotation = tks.front().rotation.unpack();
					dst.scale = tks.front().scale();
					dst.velocityCmPerSec = tks.front().outTangentCmPerSec();
				} else if ( tick >= tks.back().time() ) {
					dst.positionCm = tks.back().positionCm();
					dst.rotation = tks.back().rotation.unpack();
					dst.scale = tks.back().scale();
					dst.velocityCmPerSec = tks.back().inTangentCmPerSec();
				} else {
					const auto it = std::upper_bound(
						tks.begin(), tks.end(), tick,
						[]( SequenceTick t, const ActorTransformKey& k ) { return t < k.time(); } );
					const auto& k1 = *it;
					const auto& k0 = *( it - 1 );
					if ( k1.isCutBoundary != 0u ) {
						dst.positionCm = k0.positionCm();
						dst.rotation = k0.rotation.unpack();
						dst.scale = k0.scale();
						dst.cutOccurred = ( tick == k0.time() && k0.isCutBoundary != 0u );
					} else {
						const double dt = std::max( ( k1.time() - k0.time() ).toSeconds(), 1e-9 );
						const float dtF = static_cast<float>( dt );
						const float invDt = static_cast<float>( 1.0 / dt );
						const float u = std::clamp( static_cast<float>( ( tick - k0.time() ).toSeconds() / dt ),
													0.0f, 1.0f );
						dst.positionCm =
							detail::evalCubicHermitePos( k0.positionCm(), k0.outTangentCmPerSec() * dtF,
														 k1.positionCm(), k1.inTangentCmPerSec() * dtF, u );
						dst.velocityCmPerSec = detail::evalCubicHermiteDeriv(
							k0.positionCm(), k0.outTangentCmPerSec() * dtF, k1.positionCm(),
							k1.inTangentCmPerSec() * dtF, u, invDt );
						const simd_quatf q0 = k0.rotation.unpack();
						const simd_quatf q1 =
							engine::camera::detail::alignHemisphere( q0, k1.rotation.unpack() );
						dst.rotation = engine::camera::detail::squadInterpolate(
							q0, q1, k0.squadTangent.unpack(), k1.squadTangent.unpack(), u );
						dst.scale = k0.scale() + ( k1.scale() - k0.scale() ) * u;
					}
				}
			}

			if ( sl.clipCount > 0u ) {
				const uint32_t maxClips = resolvedMaxClipsForActor( sl.clipCount );
				const auto clips = std::span<const ActorClipSegment>(
					sequence_->actorClips.data() + sl.clipOffset, sl.clipCount );
				for ( const auto& seg : clips ) {
					if ( tick < seg.startTick() || tick > seg.endTick() )
						continue;
					if ( dst.activeClipCount >= maxClips )
						break;
					const double segStart = seg.startTick().toSeconds();
					const double segEnd = seg.endTick().toSeconds();
					const double localElapsed = timeSec - segStart;
					const double segLen = std::max( segEnd - segStart, 1e-6 );

					float fadeIn = 1.0f;
					if ( seg.blendInSec() > 1e-5f )
						fadeIn =
							detail::cubicSmoothstep( static_cast<float>( localElapsed / seg.blendInSec() ) );
					float fadeOut = 1.0f;
					if ( seg.blendOutSec() > 1e-5f )
						fadeOut = detail::cubicSmoothstep(
							static_cast<float>( ( segEnd - timeSec ) / seg.blendOutSec() ) );

					float clipT = seg.clipStartSec + static_cast<float>( localElapsed ) * seg.playRate();
					if ( seg.looping != 0u && segLen > 1e-5 ) {
						clipT = seg.clipStartSec +
								static_cast<float>(
									std::fmod( std::max( localElapsed * seg.playRate(), 0.0 ), segLen ) );
					}

					ActiveClipEval cOut{};
					cOut.clipUuid = seg.clipUuid;
					cOut.clipId = seg.clipId;
					cOut.clipTimeSec = clipT;
					cOut.blendWeight = std::clamp( seg.weight() * fadeIn * fadeOut, 0.0f, 1.0f );
					dst.activeClips.push_back( cOut );
					++dst.activeClipCount;
				}
			}
		}
	}

	void rearmForwardCrossings( SequenceTick lowTick, SequenceTick highTick ) noexcept {
		if ( sequence_ == nullptr )
			return;
		const bool hitZero = ( lowTick.value == 0 );
		for ( size_t i = 0u; i < sequence_->audioCues.size(); ++i ) {
			const auto& cue = sequence_->audioCues[i];
			if ( cue.policy() != EventFirePolicy::OncePerForwardCrossing )
				continue;
			const SequenceTick t = cue.time();
			if ( ( t > lowTick && t <= highTick ) || ( hitZero && t.value == 0 ) )
				clearBit( firedAudioBits_, i );
		}
		for ( size_t i = 0u; i < sequence_->eventTriggers.size(); ++i ) {
			const auto& tr = sequence_->eventTriggers[i];
			if ( tr.policy() != EventFirePolicy::OncePerForwardCrossing )
				continue;
			const SequenceTick t = tr.time();
			if ( ( t > lowTick && t <= highTick ) || ( hitZero && t.value == 0 ) )
				clearBit( firedTriggerBits_, i );
		}
	}

	template <class Payload>
	static void tryPublishMatchingRing( engine::events::EventBus& bus, uint32_t cap,
										engine::events::SimTimeNs simNs, engine::events::DomainId dom,
										const Payload& ev, uint16_t localOrder ) noexcept {
		switch ( cap ) {
			case 16u:
				(void)bus.tryPublish<Payload, 16u>( simNs, dom, ev, engine::ecs::Entity{}, localOrder );
				break;
			case 32u:
				(void)bus.tryPublish<Payload, 32u>( simNs, dom, ev, engine::ecs::Entity{}, localOrder );
				break;
			case 64u:
				(void)bus.tryPublish<Payload, 64u>( simNs, dom, ev, engine::ecs::Entity{}, localOrder );
				break;
			case 128u:
				(void)bus.tryPublish<Payload, 128u>( simNs, dom, ev, engine::ecs::Entity{}, localOrder );
				break;
			case 256u:
				(void)bus.tryPublish<Payload, 256u>( simNs, dom, ev, engine::ecs::Entity{}, localOrder );
				break;
			case 512u:
				(void)bus.tryPublish<Payload, 512u>( simNs, dom, ev, engine::ecs::Entity{}, localOrder );
				break;
			case 1024u:
				(void)bus.tryPublish<Payload, 1024u>( simNs, dom, ev, engine::ecs::Entity{}, localOrder );
				break;
			case 2048u:
				(void)bus.tryPublish<Payload, 2048u>( simNs, dom, ev, engine::ecs::Entity{}, localOrder );
				break;
			case 4096u:
				(void)bus.tryPublish<Payload, 4096u>( simNs, dom, ev, engine::ecs::Entity{}, localOrder );
				break;
			case 8192u:
				(void)bus.tryPublish<Payload, 8192u>( simNs, dom, ev, engine::ecs::Entity{}, localOrder );
				break;
			case 16384u:
				(void)bus.tryPublish<Payload, 16384u>( simNs, dom, ev, engine::ecs::Entity{}, localOrder );
				break;
			case 32768u:
				(void)bus.tryPublish<Payload, 32768u>( simNs, dom, ev, engine::ecs::Entity{}, localOrder );
				break;
			case 65536u:
				(void)bus.tryPublish<Payload, 65536u>( simNs, dom, ev, engine::ecs::Entity{}, localOrder );
				break;
			default:
				break;
		}
	}

	template <size_t RingCapacity = kDefaultEventRingCapacity>
	void dispatchForwardWindow( SequenceTick prevTick, SequenceTick currTick, bool inclusiveStart,
								bool loopedForward, engine::events::EventBus* bus,
								EventDispatchMode dispatchMode, SequenceEvaluation& eval ) {
		if ( sequence_ == nullptr )
			return;
		if ( !inclusiveStart && !loopedForward && currTick <= prevTick )
			return;

		auto matchesWindow = [&]( SequenceTick evTick ) noexcept -> bool {
			if ( inclusiveStart )
				return evTick >= prevTick && evTick <= currTick;
			if ( loopedForward )
				return ( evTick > prevTick && evTick <= sequence_->duration ) ||
					   ( evTick >= SequenceTick( 0 ) && evTick <= currTick );
			return evTick > prevTick && evTick <= currTick;
		};

		const uint32_t maxEvents = resolvedMaxEventsPerStep();

		for ( size_t i = 0u; i < sequence_->audioCues.size() && eval.firedAudioCueCount < maxEvents; ++i ) {
			const auto& cue = sequence_->audioCues[i];
			if ( !matchesWindow( cue.time() ) || testBit( firedAudioBits_, i ) )
				continue;
			setBit( firedAudioBits_, i );

			SequenceAudioCueEvent ev{};
			ev.sequenceId = sequence_->sequenceId;
			ev.cueId = cue.cueId;
			ev.audioAssetHash = cue.audioAssetHash;
			ev.actorId = cue.actorId;
			ev.sequenceTick = cue.timeTicks;
			ev.volume = cue.volume();
			ev.pitch = cue.pitch();
			ev.spatialBlend = cue.spatialBlend();
			ev.worldPosCm[0] = cue.worldPosCm[0];
			ev.worldPosCm[1] = cue.worldPosCm[1];
			ev.worldPosCm[2] = cue.worldPosCm[2];

			eval.firedAudioCues.push_back( ev );
			++eval.firedAudioCueCount;
			if ( bus != nullptr ) {
				const engine::events::SimTimeNs simNs = cue.time().toSimTimeNs();
				if ( dispatchMode == EventDispatchMode::Immediate ) {
					if constexpr ( RingCapacity == kDefaultEventRingCapacity ) {
						if ( bus->channelCapacity<SequenceAudioCueEvent>() == 0u ) {
							bus->registerEvent<SequenceAudioCueEvent, kDefaultEventRingCapacity>(
								bus->config().defaultOverflowPolicy, cfg_.eventRingCapacity );
						}
					}
					(void)bus->publishImmediate<SequenceAudioCueEvent, RingCapacity>(
						simNs, cfg_.eventSourceDomain, ev );
				} else {
					const auto pubRes = bus->tryPublish<SequenceAudioCueEvent, RingCapacity>(
						simNs, cfg_.eventSourceDomain, ev, engine::ecs::Entity{},
						static_cast<uint16_t>( eval.firedAudioCueCount ) );
					if constexpr ( RingCapacity == kDefaultEventRingCapacity ) {
						if ( !pubRes && pubRes.error() == engine::events::EventError::ChannelUnregistered &&
							 bus->channelCapacity<SequenceAudioCueEvent>() == cfg_.eventRingCapacity &&
							 cfg_.eventRingCapacity != kDefaultEventRingCapacity ) {
							tryPublishMatchingRing( *bus, cfg_.eventRingCapacity, simNs, cfg_.eventSourceDomain,
													ev, static_cast<uint16_t>( eval.firedAudioCueCount ) );
						}
					}
				}
			}
		}

		for ( size_t i = 0u; i < sequence_->eventTriggers.size() && eval.firedTriggerCount < maxEvents; ++i ) {
			const auto& tr = sequence_->eventTriggers[i];
			if ( !matchesWindow( tr.time() ) || testBit( firedTriggerBits_, i ) )
				continue;
			setBit( firedTriggerBits_, i );

			SequenceTriggerEvent ev{};
			ev.sequenceId = sequence_->sequenceId;
			ev.eventId = tr.eventId;
			ev.categoryId = tr.categoryId;
			ev.actorId = tr.actorId;
			ev.sequenceTick = tr.timeTicks;
			ev.param0 = tr.param0;
			ev.param1 = tr.param1;
			ev.param2 = tr.param2;
			ev.flags = tr.flags;

			eval.firedTriggers.push_back( ev );
			++eval.firedTriggerCount;
			if ( bus != nullptr ) {
				const engine::events::SimTimeNs simNs = tr.time().toSimTimeNs();
				if ( dispatchMode == EventDispatchMode::Immediate ) {
					if constexpr ( RingCapacity == kDefaultEventRingCapacity ) {
						if ( bus->channelCapacity<SequenceTriggerEvent>() == 0u ) {
							bus->registerEvent<SequenceTriggerEvent, kDefaultEventRingCapacity>(
								bus->config().defaultOverflowPolicy, cfg_.eventRingCapacity );
						}
					}
					(void)bus->publishImmediate<SequenceTriggerEvent, RingCapacity>(
						simNs, cfg_.eventSourceDomain, ev );
				} else {
					const auto pubRes = bus->tryPublish<SequenceTriggerEvent, RingCapacity>(
						simNs, cfg_.eventSourceDomain, ev, engine::ecs::Entity{},
						static_cast<uint16_t>( eval.firedTriggerCount ) );
					if constexpr ( RingCapacity == kDefaultEventRingCapacity ) {
						if ( !pubRes && pubRes.error() == engine::events::EventError::ChannelUnregistered &&
							 bus->channelCapacity<SequenceTriggerEvent>() == cfg_.eventRingCapacity &&
							 cfg_.eventRingCapacity != kDefaultEventRingCapacity ) {
							tryPublishMatchingRing( *bus, cfg_.eventRingCapacity, simNs, cfg_.eventSourceDomain,
													ev, static_cast<uint16_t>( eval.firedTriggerCount ) );
						}
					}
				}
			}
		}
	}

	void clearOncePerForwardCrossingBits() noexcept {
		if ( sequence_ == nullptr )
			return;
		for ( size_t i = 0u; i < sequence_->audioCues.size(); ++i ) {
			if ( sequence_->audioCues[i].policy() == EventFirePolicy::OncePerForwardCrossing )
				clearBit( firedAudioBits_, i );
		}
		for ( size_t i = 0u; i < sequence_->eventTriggers.size(); ++i ) {
			if ( sequence_->eventTriggers[i].policy() == EventFirePolicy::OncePerForwardCrossing )
				clearBit( firedTriggerBits_, i );
		}
	}

	template <size_t RingCapacity = kDefaultEventRingCapacity>
	void dispatchCrossingEvents( SequenceTick prevTick, SequenceTick currTick, bool isFirstEval,
								 bool loopedForward, engine::events::EventBus* bus,
								 EventDispatchMode dispatchMode, SequenceEvaluation& eval ) {
		eval.firedAudioCues.clear();
		eval.firedAudioCueCount = 0u;
		eval.firedTriggers.clear();
		eval.firedTriggerCount = 0u;
		if ( sequence_ == nullptr )
			return;

		if ( loopedForward )
			clearOncePerForwardCrossingBits();

		dispatchForwardWindow<RingCapacity>( prevTick, currTick, isFirstEval, loopedForward, bus, dispatchMode,
											 eval );
	}

	template <size_t RingCapacity = kDefaultEventRingCapacity>
	void dispatchLoopEvents( SequenceTick prevRaw, SequenceTick currRaw, bool isFirstEval,
							 engine::events::EventBus* bus, EventDispatchMode dispatchMode,
							 SequenceEvaluation& eval ) {
		eval.firedAudioCues.clear();
		eval.firedAudioCueCount = 0u;
		eval.firedTriggers.clear();
		eval.firedTriggerCount = 0u;
		if ( sequence_ == nullptr || sequence_->duration.value <= 0 )
			return;
		const int64_t dur = sequence_->duration.value;
		const int64_t r0 = std::max<int64_t>( prevRaw.value, 0 );
		const int64_t r1 = std::max<int64_t>( currRaw.value, 0 );
		if ( r1 < r0 )
			return;
		if ( r1 == r0 ) {
			if ( isFirstEval ) {
				const SequenceTick f( r0 % dur );
				dispatchForwardWindow<RingCapacity>( f, f, true, false, bus, dispatchMode, eval );
			}
			return;
		}
		if ( sequence_->audioCues.empty() && sequence_->eventTriggers.empty() )
			return;

		const uint32_t maxEvents = resolvedMaxEventsPerStep();
		const int64_t endLap = r1 / dur;
		int64_t pos = r0;
		bool enteredNewLap = false;
		while ( pos < r1 ) {
			const int64_t lap = pos / dur;
			const int64_t lapEnd = ( lap + 1LL ) * dur;
			const int64_t segEnd = std::min( r1, lapEnd );
			const SequenceTick f0( pos - lap * dur );
			const SequenceTick f1( segEnd - lap * dur );
			const bool inclusive = ( isFirstEval && pos == r0 ) || enteredNewLap;
			const uint32_t beforeAudio = eval.firedAudioCueCount;
			const uint32_t beforeTrig = eval.firedTriggerCount;
			dispatchForwardWindow<RingCapacity>( f0, f1, inclusive, false, bus, dispatchMode, eval );
			const bool firedAny =
				( eval.firedAudioCueCount > beforeAudio ) || ( eval.firedTriggerCount > beforeTrig );
			const bool wasFullCleanLap = enteredNewLap && f0.value == 0 && f1.value == dur;
			pos = segEnd;
			if ( pos == lapEnd ) {
				clearOncePerForwardCrossingBits();
				enteredNewLap = true;
				if ( pos == r1 ) {
					dispatchForwardWindow<RingCapacity>( SequenceTick( 0 ), SequenceTick( 0 ), true, false, bus,
														 dispatchMode, eval );
				}
			}
			const bool audioDone = sequence_->audioCues.empty() || eval.firedAudioCueCount >= maxEvents;
			const bool trigDone = sequence_->eventTriggers.empty() || eval.firedTriggerCount >= maxEvents;
			if ( audioDone && trigDone ) {
				if ( lap < endLap )
					clearOncePerForwardCrossingBits();
				break;
			}
			if ( wasFullCleanLap && !firedAny ) {
				if ( lap < endLap )
					clearOncePerForwardCrossingBits();
				break;
			}
		}
	}

	template <size_t RingCapacity = kDefaultEventRingCapacity>
	void dispatchPingPongEvents( SequenceTick prevRaw, SequenceTick currRaw, bool isFirstEval,
								 engine::events::EventBus* bus, EventDispatchMode dispatchMode,
								 SequenceEvaluation& eval ) {
		eval.firedAudioCues.clear();
		eval.firedAudioCueCount = 0u;
		eval.firedTriggers.clear();
		eval.firedTriggerCount = 0u;
		if ( sequence_ == nullptr || sequence_->duration.value <= 0 )
			return;
		const int64_t dur = sequence_->duration.value;
		const int64_t r0 = std::max<int64_t>( prevRaw.value, 0 );
		const int64_t r1 = std::max<int64_t>( currRaw.value, 0 );
		if ( r1 < r0 )
			return;
		if ( r1 == r0 ) {
			if ( isFirstEval ) {
				const int64_t k = r0 / dur;
				if ( ( k & 1LL ) == 0LL ) {
					const SequenceTick f( r0 - k * dur );
					dispatchForwardWindow<RingCapacity>( f, f, true, false, bus, dispatchMode, eval );
				}
			}
			return;
		}
		if ( sequence_->audioCues.empty() && sequence_->eventTriggers.empty() )
			return;

		const uint32_t maxEvents = resolvedMaxEventsPerStep();
		int64_t pos = r0;
		while ( pos < r1 ) {
			const int64_t k = pos / dur;
			const int64_t segEnd = std::min( r1, ( k + 1LL ) * dur );
			if ( ( k & 1LL ) == 0LL ) {
				const SequenceTick f0( pos - k * dur );
				const SequenceTick f1( segEnd - k * dur );
				const bool inclusive = ( isFirstEval && pos == r0 ) || ( k > 0LL && f0.value == 0 );
				dispatchForwardWindow<RingCapacity>( f0, f1, inclusive, false, bus, dispatchMode, eval );
			} else {
				const SequenceTick fHigh( ( k + 1LL ) * dur - pos );
				const SequenceTick fLow( ( k + 1LL ) * dur - segEnd );
				rearmForwardCrossings( fLow, fHigh );
			}
			pos = segEnd;
			if ( eval.firedAudioCueCount >= maxEvents && eval.firedTriggerCount >= maxEvents ) {
				const int64_t endK = r1 / dur;
				if ( ( endK & 1LL ) != 0LL ) {
					const SequenceTick fLow( ( endK + 1LL ) * dur - r1 );
					rearmForwardCrossings( fLow, SequenceTick( dur ) );
				}
				break;
			}
		}
	}

	void advanceInertialSpring( float stepDtSec ) noexcept {
		if ( stepDtSec <= 0.0f || handoffPhase_ != HandoffPhase::BlendingIn ||
			 handoffMode_ != HandoffBlendMode::InertialSpringC1 ) {
			return;
		}
		const float omega =
			( sequence_ != nullptr ) ? sequence_->handoffSpringOmega : cfg_.defaultHandoffSpringOmega;
		engine::camera::detail::stepCriticallyDampedSpring3(
			inertialPosOffsetCm_, inertialPosVelCm_, simd_float3{ 0.0f, 0.0f, 0.0f }, omega, stepDtSec );
		engine::camera::detail::stepCriticallyDampedSpring( inertialFocalOffsetMm_, inertialFocalVelMm_, 0.0f,
															omega, stepDtSec );
		engine::camera::detail::stepCriticallyDampedSpring( inertialRotWeight_, inertialRotVel_, 0.0f, omega,
															stepDtSec );
		inertialRotWeight_ = std::clamp( inertialRotWeight_, 0.0f, 1.0f );
	}

	CameraEvalSample blendCameraHandoff( const CameraEvalSample& rawCine,
										 const LiveCameraInput* liveCam ) const noexcept {
		if ( !rawCine.valid || liveCam == nullptr || handoffPhase_ == HandoffPhase::CutsceneFull ) {
			CameraEvalSample out = rawCine;
			out.handoffPhase = handoffPhase_;
			out.blendWeight = ( handoffPhase_ == HandoffPhase::Inactive ) ? 0.0f : 1.0f;
			return out;
		}
		if ( handoffPhase_ == HandoffPhase::Inactive ) {
			CameraEvalSample out{};
			out.pose = liveCam->pose;
			out.velocityCmPerSec = liveCam->velocityCmPerSec;
			out.focalLengthVelMmPerSec = liveCam->focalLengthVelMmPerSec;
			out.exposureEv100 = liveCam->exposureEv100;
			out.blendWeight = 0.0f;
			out.handoffPhase = HandoffPhase::Inactive;
			out.valid = true;
			return out;
		}

		if ( handoffMode_ == HandoffBlendMode::QuinticC2 || handoffPhase_ == HandoffPhase::BlendingOut ) {
			const float dur = std::max( static_cast<float>( handoffDurationTicks_.toSeconds() ), 1e-4f );
			const float u =
				std::clamp( static_cast<float>(
								static_cast<double>( handoffElapsedTicks_.value ) /
								static_cast<double>( std::max<int64_t>( handoffDurationTicks_.value, 1 ) ) ),
							0.0f, 1.0f );
			const float q = detail::quinticSmoothstep( u );
			const float dqDt = detail::quinticSmoothstepDerivative( u ) / dur;

			const bool isOut = ( handoffPhase_ == HandoffPhase::BlendingOut );
			const float w = isOut ? ( 1.0f - q ) : q;
			const float dwDt = isOut ? -dqDt : dqDt;

			CameraEvalSample out = rawCine;
			out.pose.positionCm =
				liveCam->pose.positionCm + ( rawCine.pose.positionCm - liveCam->pose.positionCm ) * w;
			out.velocityCmPerSec = liveCam->velocityCmPerSec * ( 1.0f - w ) + rawCine.velocityCmPerSec * w +
								   ( rawCine.pose.positionCm - liveCam->pose.positionCm ) * dwDt;
			out.pose.rotation = simd_normalize( simd_slerp(
				liveCam->pose.rotation,
				engine::camera::detail::alignHemisphere( liveCam->pose.rotation, rawCine.pose.rotation ), w ) );
			out.pose.lens = engine::camera::lerpLens( liveCam->pose.lens, rawCine.pose.lens, w );
			out.focalLengthVelMmPerSec =
				liveCam->focalLengthVelMmPerSec * ( 1.0f - w ) + rawCine.focalLengthVelMmPerSec * w +
				( rawCine.pose.lens.focalLengthMm - liveCam->pose.lens.focalLengthMm ) * dwDt;
			out.exposureEv100 = liveCam->exposureEv100 + ( rawCine.exposureEv100 - liveCam->exposureEv100 ) * w;
			out.blendWeight = w;
			out.handoffPhase = handoffPhase_;
			return out;
		}

		CameraEvalSample out = rawCine;
		out.pose.positionCm = rawCine.pose.positionCm + inertialPosOffsetCm_;
		out.velocityCmPerSec = rawCine.velocityCmPerSec + inertialPosVelCm_;
		out.pose.rotation = simd_normalize(
			simd_slerp( rawCine.pose.rotation,
						engine::camera::detail::alignHemisphere( rawCine.pose.rotation, inertialRotStart_ ),
						inertialRotWeight_ ) );
		out.pose.lens.focalLengthMm =
			std::clamp( rawCine.pose.lens.focalLengthMm + inertialFocalOffsetMm_, 8.0f, 400.0f );
		out.focalLengthVelMmPerSec = rawCine.focalLengthVelMmPerSec + inertialFocalVelMm_;
		out.blendWeight = 1.0f - inertialRotWeight_;
		out.handoffPhase = handoffPhase_;
		return out;
	}

public:
	SequencePlayer() = default;
	explicit SequencePlayer( const SequencerConfig& cfg ) noexcept : cfg_( cfg ) {}

	template <size_t RingCapacity = kDefaultEventRingCapacity>
	static void registerEventChannels(
		engine::events::EventBus& bus,
		engine::events::OverflowPolicy policy = engine::events::OverflowPolicy::DropOldestCounted ) {
		bus.registerEvent<SequenceAudioCueEvent, RingCapacity>( policy );
		bus.registerEvent<SequenceTriggerEvent, RingCapacity>( policy );
	}

	static void registerEventChannels(
		engine::events::EventBus& bus, const SequencerConfig& cfg,
		engine::events::OverflowPolicy policy = engine::events::OverflowPolicy::DropOldestCounted ) {
		bus.registerEvent<SequenceAudioCueEvent, kDefaultEventRingCapacity>( policy, cfg.eventRingCapacity );
		bus.registerEvent<SequenceTriggerEvent, kDefaultEventRingCapacity>( policy, cfg.eventRingCapacity );
	}

	void registerEventChannelsForConfig(
		engine::events::EventBus& bus,
		engine::events::OverflowPolicy policy = engine::events::OverflowPolicy::DropOldestCounted ) const {
		registerEventChannels( bus, cfg_, policy );
	}

	void setConfig( const SequencerConfig& cfg ) noexcept { cfg_ = cfg; }
	const SequencerConfig& config() const noexcept { return cfg_; }

	// Pre-size & pre-reserve a SequenceEvaluation buffer for the currently bound SequenceAsset +
	// SequencerConfig so every subsequent step()/evaluate() performs strictly 0 heap allocations!
	void prepare( SequenceEvaluation& out ) const { ensureEvaluationPrepared( out ); }
	void prepareEvaluation( SequenceEvaluation& out ) const { prepare( out ); }

	size_t instanceMemoryBytes() const noexcept {
		return sizeof( SequencePlayer ) +
			   ( firedAudioBits_.capacity() + firedTriggerBits_.capacity() ) * sizeof( uint64_t );
	}

	void bind( const SequenceAsset& sequence ) {
		sequence_ = &sequence;
		const size_t audioWords = ( sequence.audioCues.size() + 63u ) >> 6u;
		const size_t triggerWords = ( sequence.eventTriggers.size() + 63u ) >> 6u;
		firedAudioBits_.assign( audioWords, 0ull );
		firedTriggerBits_.assign( triggerWords, 0ull );
		firedAudioBits_.shrink_to_fit();
		firedTriggerBits_.shrink_to_fit();
		reset();
	}

	void reset() noexcept {
		rawTick_ = SequenceTick( 0 );
		currentTick_ = SequenceTick( 0 );
		lastEventEvalTick_ = SequenceTick( 0 );
		lastEventEvalRawTick_ = SequenceTick( 0 );
		loopCount_ = 0u;
		lastShotId_ = 0u;
		hasEvaluated_ = false;
		finished_ = false;
		reversed_ = false;
		playing_ = false;
		handoffPhase_ = HandoffPhase::Inactive;
		handoffElapsedTicks_ = SequenceTick( 0 );
		handoffDurationTicks_ = SequenceTick( 0 );
		std::fill( firedAudioBits_.begin(), firedAudioBits_.end(), 0ull );
		std::fill( firedTriggerBits_.begin(), firedTriggerBits_.end(), 0ull );
	}

	void playWithBlendIn( const LiveCameraInput& liveGameplayCamera, float blendInOverrideSec = -1.0f,
						  bool autoBlendOut = true ) noexcept {
		reset();
		playing_ = true;
		autoBlendOut_ = autoBlendOut;
		const float dur = ( blendInOverrideSec >= 0.0f )
							  ? blendInOverrideSec
							  : ( sequence_ ? sequence_->blendInDurationSec : cfg_.defaultBlendInSec );
		handoffDurationTicks_ = SequenceTick::fromSeconds( static_cast<double>( std::max( dur, 0.0f ) ) );
		handoffElapsedTicks_ = SequenceTick( 0 );
		handoffMode_ = sequence_ ? sequence_->blendInMode : HandoffBlendMode::QuinticC2;

		if ( dur > 1e-4f ) {
			handoffPhase_ = HandoffPhase::BlendingIn;
			if ( handoffMode_ == HandoffBlendMode::InertialSpringC1 && sequence_ != nullptr ) {
				const CameraEvalSample startCine = evaluateRawCamera( SequenceTick( 0 ) );
				inertialPosOffsetCm_ = liveGameplayCamera.pose.positionCm - startCine.pose.positionCm;
				inertialPosVelCm_ = liveGameplayCamera.velocityCmPerSec - startCine.velocityCmPerSec;
				inertialFocalOffsetMm_ =
					liveGameplayCamera.pose.lens.focalLengthMm - startCine.pose.lens.focalLengthMm;
				inertialFocalVelMm_ =
					liveGameplayCamera.focalLengthVelMmPerSec - startCine.focalLengthVelMmPerSec;
				inertialRotStart_ = liveGameplayCamera.pose.rotation;
				inertialRotWeight_ = 1.0f;
				inertialRotVel_ = 0.0f;
			}
		} else {
			handoffPhase_ = HandoffPhase::CutsceneFull;
		}
	}

	void playImmediate( bool autoBlendOut = false ) noexcept {
		reset();
		playing_ = true;
		autoBlendOut_ = autoBlendOut;
		handoffPhase_ = HandoffPhase::CutsceneFull;
		handoffDurationTicks_ = SequenceTick( 0 );
		handoffElapsedTicks_ = SequenceTick( 0 );
	}

	void beginBlendOut( float blendOutOverrideSec = -1.0f ) noexcept {
		const float dur = ( blendOutOverrideSec >= 0.0f )
							  ? blendOutOverrideSec
							  : ( sequence_ ? sequence_->blendOutDurationSec : cfg_.defaultBlendOutSec );
		handoffMode_ = sequence_ ? sequence_->blendOutMode : HandoffBlendMode::QuinticC2;
		handoffDurationTicks_ = SequenceTick::fromSeconds( static_cast<double>( std::max( dur, 0.0f ) ) );
		handoffElapsedTicks_ = SequenceTick( 0 );
		handoffPhase_ = ( dur > 1e-4f ) ? HandoffPhase::BlendingOut : HandoffPhase::Inactive;
		if ( handoffPhase_ == HandoffPhase::Inactive )
			playing_ = false;
	}

	void seekTick( SequenceTick targetTick ) noexcept {
		if ( sequence_ == nullptr )
			return;
		rawTick_ = SequenceTick( std::max<int64_t>( targetTick.value, 0 ) );
		foldRawTick( rawTick_, currentTick_, loopCount_, finished_, reversed_ );
		lastEventEvalTick_ = currentTick_;
		lastEventEvalRawTick_ = rawTick_;
		hasEvaluated_ = true;

		for ( size_t i = 0u; i < sequence_->audioCues.size(); ++i ) {
			if ( sequence_->audioCues[i].policy() == EventFirePolicy::OncePerForwardCrossing &&
				 sequence_->audioCues[i].time() > currentTick_ ) {
				clearBit( firedAudioBits_, i );
			}
		}
		for ( size_t i = 0u; i < sequence_->eventTriggers.size(); ++i ) {
			if ( sequence_->eventTriggers[i].policy() == EventFirePolicy::OncePerForwardCrossing &&
				 sequence_->eventTriggers[i].time() > currentTick_ ) {
				clearBit( firedTriggerBits_, i );
			}
		}
	}

	void seek( double timeSeconds ) noexcept { seekTick( SequenceTick::fromSeconds( timeSeconds ) ); }

	void seekFrame( int64_t frameIndex, FrameRate rate ) noexcept {
		seekTick( SequenceTick::fromFrame( frameIndex, rate ) );
	}

	void seekFrame( int64_t frameIndex ) noexcept {
		const FrameRate rate =
			sequence_ ? sequence_->frameRate : FrameRate{ cfg_.defaultFpsNum, cfg_.defaultFpsDen };
		seekTick( SequenceTick::fromFrame( frameIndex, rate ) );
	}

	void setRestingClockSeconds( double seconds ) noexcept { restingClockSec_ = std::max( seconds, 0.0 ); }
	double restingClockSeconds() const noexcept { return restingClockSec_; }

	SequenceTick currentTick() const noexcept { return currentTick_; }
	double currentTimeSeconds() const noexcept { return currentTick_.toSeconds(); }
	HandoffPhase handoffPhase() const noexcept { return handoffPhase_; }
	bool isPlaying() const noexcept { return playing_; }
	bool isFinished() const noexcept { return finished_; }

	void evaluate( SequenceEvaluation& out, const LiveCameraInput* liveGameplayCamera = nullptr,
				   simd_float3 headWorldPosCm = { 0.0f, 0.0f, 160.0f },
				   simd_quatf headWorldRot = simd_quaternion( 0.0f, 0.0f, 0.0f, 1.0f ) ) const {
		out.firedAudioCues.clear();
		out.firedAudioCueCount = 0u;
		out.firedTriggers.clear();
		out.firedTriggerCount = 0u;
		if ( sequence_ == nullptr ) {
			out.camera.valid = false;
			out.facial.valid = false;
			out.atmosphere.valid = false;
			out.actorCount = 0u;
			return;
		}
		ensureEvaluationPrepared( out );
		out.sequenceId = sequence_->sequenceId;
		out.sequenceTick = currentTick_;
		out.sequenceTimeSec = currentTick_.toSeconds();
		out.frameIndex = currentTick_.toFrameFloor( sequence_->frameRate );
		out.timeDilation = evaluateTimeDilationAt( currentTick_ );
		out.loopCount = loopCount_;
		out.finished = finished_;
		out.reversedDirection = reversed_;

		const CameraEvalSample rawCam = evaluateRawCamera( currentTick_ );
		out.camera = blendCameraHandoff( rawCam, liveGameplayCamera );
		evaluateFacialTrack( currentTick_, headWorldPosCm, headWorldRot, out.facial );
		out.atmosphere = evaluateAtmosphereTrack( currentTick_ );
		evaluateActorTracks( currentTick_, out );
	}

	template <size_t RingCapacity = kDefaultEventRingCapacity>
	void stepWithRingCapacity( double realDtSec, SequenceEvaluation& out,
							   engine::events::EventBus* bus = nullptr,
							   const LiveCameraInput* liveGameplayCamera = nullptr,
							   EventDispatchMode dispatchMode = EventDispatchMode::Staged,
							   simd_float3 headWorldPosCm = { 0.0f, 0.0f, 160.0f },
							   simd_quatf headWorldRot = simd_quaternion( 0.0f, 0.0f, 0.0f, 1.0f ) ) {
		if ( sequence_ == nullptr ) {
			evaluate( out, liveGameplayCamera, headWorldPosCm, headWorldRot );
			return;
		}
		ensureEvaluationPrepared( out );

		const double clampedDt = std::max( realDtSec, 0.0 );
		restingClockSec_ += clampedDt;

		const bool wasFirstEval = !hasEvaluated_;

		const float d0 = evaluateTimeDilationAt( currentTick_ );
		const SequenceTick halfTick =
			rawTick_ + SequenceTick::fromSeconds( 0.5 * clampedDt * static_cast<double>( d0 ) );
		SequenceTick midFolded{};
		uint32_t midLoop = 0u;
		bool midFin = false, midRev = false;
		foldRawTick( halfTick, midFolded, midLoop, midFin, midRev );
		const float dMid = evaluateTimeDilationAt( midFolded );
		const SequenceTick deltaTicks = SequenceTick::fromSeconds( clampedDt * static_cast<double>( dMid ) );

		if ( playing_ ) {
			rawTick_ = rawTick_ + deltaTicks;
			foldRawTick( rawTick_, currentTick_, loopCount_, finished_, reversed_ );
		}

		bool justEnteredBlendOut = false;
		if ( playing_ && autoBlendOut_ && sequence_->playbackMode == PlaybackMode::Once &&
			 handoffPhase_ == HandoffPhase::CutsceneFull && sequence_->blendOutDurationSec > 1e-4f ) {
			const double remSec = ( sequence_->duration - currentTick_ ).toSeconds();
			if ( remSec <= static_cast<double>( sequence_->blendOutDurationSec ) ) {
				handoffPhase_ = HandoffPhase::BlendingOut;
				handoffMode_ = sequence_->blendOutMode;
				handoffDurationTicks_ =
					SequenceTick::fromSeconds( static_cast<double>( sequence_->blendOutDurationSec ) );
				handoffElapsedTicks_ = SequenceTick::fromSeconds(
					std::max( 0.0, static_cast<double>( sequence_->blendOutDurationSec ) - remSec ) );
				justEnteredBlendOut = true;
			}
		}

		const float dtF = static_cast<float>( clampedDt );
		const SequenceTick realDtTicks = SequenceTick::fromSeconds( clampedDt );
		advanceInertialSpring( dtF );
		if ( handoffPhase_ == HandoffPhase::BlendingIn ) {
			handoffElapsedTicks_ = handoffElapsedTicks_ + realDtTicks;
			if ( handoffElapsedTicks_ >= handoffDurationTicks_ ) {
				handoffElapsedTicks_ = handoffDurationTicks_;
				handoffPhase_ = HandoffPhase::CutsceneFull;
			}
		} else if ( handoffPhase_ == HandoffPhase::BlendingOut ) {
			if ( !justEnteredBlendOut )
				handoffElapsedTicks_ = handoffElapsedTicks_ + realDtTicks;
			if ( handoffElapsedTicks_ >= handoffDurationTicks_ ) {
				handoffElapsedTicks_ = handoffDurationTicks_;
				handoffPhase_ = HandoffPhase::Inactive;
				playing_ = false;
			}
		}

		if ( playing_ && finished_ && autoBlendOut_ && sequence_->playbackMode == PlaybackMode::Once &&
			 handoffPhase_ == HandoffPhase::CutsceneFull && sequence_->blendOutDurationSec <= 1e-4f ) {
			handoffPhase_ = HandoffPhase::Inactive;
			handoffDurationTicks_ = SequenceTick( 0 );
			handoffElapsedTicks_ = SequenceTick( 0 );
			playing_ = false;
		}

		out.sequenceId = sequence_->sequenceId;
		out.sequenceTick = currentTick_;
		out.sequenceTimeSec = currentTick_.toSeconds();
		out.frameIndex = currentTick_.toFrameFloor( sequence_->frameRate );
		out.timeDilation = evaluateTimeDilationAt( currentTick_ );
		out.loopCount = loopCount_;
		out.finished = finished_;
		out.reversedDirection = reversed_;

		const CameraEvalSample rawCam = evaluateRawCamera( currentTick_ );
		out.camera = blendCameraHandoff( rawCam, liveGameplayCamera );
		if ( !wasFirstEval && out.camera.valid && out.camera.shotId != lastShotId_ )
			out.camera.cutOccurred = true;
		if ( out.camera.valid )
			lastShotId_ = out.camera.shotId;
		evaluateFacialTrack( currentTick_, headWorldPosCm, headWorldRot, out.facial );
		out.atmosphere = evaluateAtmosphereTrack( currentTick_ );
		evaluateActorTracks( currentTick_, out );

		if ( sequence_->playbackMode == PlaybackMode::PingPong ) {
			const SequenceTick prevRaw = wasFirstEval ? SequenceTick( 0 ) : lastEventEvalRawTick_;
			dispatchPingPongEvents<RingCapacity>( prevRaw, rawTick_, wasFirstEval, bus, dispatchMode, out );
		} else if ( sequence_->playbackMode == PlaybackMode::Loop ) {
			const SequenceTick prevRaw = wasFirstEval ? SequenceTick( 0 ) : lastEventEvalRawTick_;
			dispatchLoopEvents<RingCapacity>( prevRaw, rawTick_, wasFirstEval, bus, dispatchMode, out );
		} else {
			const SequenceTick eventFrom = wasFirstEval ? SequenceTick( 0 ) : lastEventEvalTick_;
			if ( !reversed_ )
				dispatchCrossingEvents<RingCapacity>( eventFrom, currentTick_, wasFirstEval, false, bus,
													  dispatchMode, out );
			else {
				out.firedAudioCues.clear();
				out.firedAudioCueCount = 0u;
				out.firedTriggers.clear();
				out.firedTriggerCount = 0u;
			}
		}
		lastEventEvalTick_ = currentTick_;
		lastEventEvalRawTick_ = rawTick_;
		hasEvaluated_ = true;

		if ( finished_ && handoffPhase_ == HandoffPhase::CutsceneFull && !autoBlendOut_ )
			playing_ = false;
	}

	void step( double realDtSec, SequenceEvaluation& out, engine::events::EventBus* bus = nullptr,
			   const LiveCameraInput* liveGameplayCamera = nullptr,
			   EventDispatchMode dispatchMode = EventDispatchMode::Staged,
			   simd_float3 headWorldPosCm = { 0.0f, 0.0f, 160.0f },
			   simd_quatf headWorldRot = simd_quaternion( 0.0f, 0.0f, 0.0f, 1.0f ) ) {
		stepWithRingCapacity<kDefaultEventRingCapacity>( realDtSec, out, bus, liveGameplayCamera, dispatchMode,
														 headWorldPosCm, headWorldRot );
	}

	static void applyToCameraDirector( engine::camera::CameraDirector& director, uint32_t customLayerSlot,
									   const CameraEvalSample& camSample ) noexcept {
		if ( !director.isValidLayerHandle( customLayerSlot ) ) {
			return;
		}
		if ( !camSample.valid ) {
			director.setLayerPose( customLayerSlot, director.currentPose(), 0.0f );
			return;
		}
		director.setLayerPose( customLayerSlot, camSample.pose, camSample.blendWeight );
	}
};

} // namespace engine::cinematics
