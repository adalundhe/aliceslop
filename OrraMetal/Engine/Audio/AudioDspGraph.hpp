#pragma once

#include "Engine/Core/Config.hpp"
#include "Engine/Core/Effect.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <span>
#include <string_view>
#include <type_traits>
#include <vector>

#if defined( __ARM_NEON ) || defined( __aarch64__ )
#include <arm_neon.h>
#endif

namespace engine::audio {

// ============================================================================
// Compiled Flat-Tape ARM64 NEON Procedural Audio NodeGraph
// (Decima / MetaSounds Class — Zero VM Overhead, Zero Virtual Calls, 0 Allocs!)
//
// Strictly opt-in (0 bytes / 0 cycles when unused).
//   - Fluent AudioDspGraphBuilder supports all 13 core procedural DSP nodes:
//       Oscillator, NoiseWhitePink, ZdfStateVariableFilter, DelayLine,
//       SoftClipper, BiquadEq, EnvelopeADSR, GainPan, RingMod,
//       EnvelopeFollower, MixAdd, GranularTap, KarplusStrong.
//   - Offline/load-time compile() performs Kahn topological sort (cycle
//     detection -> typed DspGraphError), register liveness allocation, and
//     emits a flat POD instruction tape (CompiledAudioDspGraph: shared
//     immutable Resource!).
//   - AudioDspGraphInstance holds only NEON-aligned block registers (64 or 256
//     samples) + a single flat contiguous state buffer -> ZERO virtual calls,
//     ZERO heap allocations, ZERO mutexes on the real-time audio callback!
// ============================================================================

inline constexpr uint32_t kDspMaxNodes = 128u;
inline constexpr uint32_t kDspMaxRegisters = 32u;
inline constexpr uint32_t kDspMaxBlockSize = 256u;
inline constexpr uint32_t kDspMaxDelaySamples = 8192u;
inline constexpr uint32_t kDspMaxParams = 64u;
inline constexpr uint16_t kDspInvalidReg = 0xFFFFu;
inline constexpr uint16_t kDspInvalidNode = 0xFFFFu;

enum class DspGraphError : uint8_t {
	None = 0u,
	EmptyGraph = 1u,
	CycleDetected = 2u,
	NodeLimitExceeded = 3u,
	RegisterLimitExceeded = 4u,
	InvalidNodeRef = 5u,
	MissingOutput = 6u,
	InvalidParamSlot = 7u,
};

enum class DspOpcode : uint8_t {
	Oscillator = 0u,
	NoiseWhitePink = 1u,
	ZdfStateVariableFilter = 2u,
	DelayLine = 3u,
	SoftClipper = 4u,
	BiquadEq = 5u,
	EnvelopeADSR = 6u,
	GainPan = 7u,
	RingMod = 8u,
	EnvelopeFollower = 9u,
	MixAdd = 10u,
	GranularTap = 11u,
	KarplusStrong = 12u,
};

enum class OscWaveform : uint8_t {
	Sine = 0u,
	Saw = 1u,
	Triangle = 2u,
	Square = 3u,
};

enum class NoiseColor : uint8_t {
	White = 0u,
	Pink = 1u,
};

enum class ZdfFilterMode : uint8_t {
	Lowpass = 0u,
	Highpass = 1u,
	Bandpass = 2u,
	Notch = 3u,
};

enum class BiquadMode : uint8_t {
	Lowpass = 0u,
	Highpass = 1u,
	Bandpass = 2u,
	Peaking = 3u,
	LowShelf = 4u,
	HighShelf = 5u,
};

struct AudioDspGraphConfig {
	uint32_t defaultBlockSize = 256u;
	uint32_t defaultSampleRateHz = 48000u;
	uint32_t maxNodesPerGraph = kDspMaxNodes;
	uint32_t maxBlockRegisters = kDspMaxRegisters;
	uint32_t maxDelayLineSamples = kDspMaxDelaySamples;
	uint32_t maxParamsPerGraph = kDspMaxParams;
	float defaultSoftClipDrive = 1.5f;
	float denormalFlushThreshold = 1.0e-18f;

	[[nodiscard]] static engine::core::ConfigResult<AudioDspGraphConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		AudioDspGraphConfig cfg{};
		cfg.defaultBlockSize = r.requireUint( "default_block_size", 32u, 4096u );
		cfg.defaultSampleRateHz = r.requireUint( "default_sample_rate_hz", 8000u, 192000u );
		cfg.maxNodesPerGraph = r.requireUint( "max_nodes_per_graph", 4u, 4096u );
		cfg.maxBlockRegisters = r.requireUint( "max_block_registers", 4u, 512u );
		cfg.maxDelayLineSamples = r.requireUint( "max_delay_line_samples", 64u, 262144u );
		if ( obj.contains( "max_params_per_graph" ) )
			cfg.maxParamsPerGraph = r.requireUint( "max_params_per_graph", 4u, 2048u );
		cfg.defaultSoftClipDrive = r.requireFloat( "default_soft_clip_drive", 0.25f, 16.0f );
		cfg.denormalFlushThreshold = r.requireFloat( "denormal_flush_threshold", 1.0e-25f, 1.0e-10f );
		if ( r.ok() && ( cfg.defaultBlockSize & 3u ) != 0u ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "default_block_size",
					"default_block_size must be a multiple of 4 for NEON registers" );
		}
		if ( auto st = r.finishStrict(); !st )
			return engine::core::configErr<AudioDspGraphConfig>( std::move( st ).error() );
		return engine::core::configOk<AudioDspGraphConfig>( cfg );
	}

	[[nodiscard]] static engine::core::ConfigResult<const AudioDspGraphConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<AudioDspGraphConfig>( "Audio/AudioDspGraph" );
	}
};

struct DspNodeRef {
	uint16_t index = kDspInvalidNode;
	[[nodiscard]] constexpr bool valid() const noexcept { return index != kDspInvalidNode; }
};

namespace dsp_detail {

inline constexpr float kPi = 3.14159265358979323846f;
inline constexpr float kTwoPi = 6.28318530717958647692f;

inline float dClamp( float x, float lo, float hi ) noexcept {
	return std::min( hi, std::max( lo, x ) );
}

inline float xorshiftF( uint32_t& s ) noexcept {
	uint32_t x = s ? s : 0x6D2B79F5u;
	x ^= x << 13;
	x ^= x >> 17;
	x ^= x << 5;
	s = x;
	return float( int32_t( x ) ) * ( 1.0f / 2147483648.0f );
}

// Fast smooth tanh rational approximation (exact to ~1e-3 in [-3, 3], strictly bounded in [-1, 1], NEON-ready).
inline float fastTanh( float x ) noexcept {
	const float xc = dClamp( x, -3.0f, 3.0f );
	const float x2 = xc * xc;
	return xc * ( 27.0f + x2 ) / ( 27.0f + 9.0f * x2 );
}

#if defined( __ARM_NEON ) || defined( __aarch64__ )
inline float32x4_t fastTanh4( float32x4_t x ) noexcept {
	const float32x4_t xc = vmaxq_f32( vdupq_n_f32( -3.0f ), vminq_f32( vdupq_n_f32( 3.0f ), x ) );
	const float32x4_t x2 = vmulq_f32( xc, xc );
	const float32x4_t num = vmulq_f32( xc, vaddq_f32( vdupq_n_f32( 27.0f ), x2 ) );
	const float32x4_t den = vfmaq_f32( vdupq_n_f32( 27.0f ), vdupq_n_f32( 9.0f ), x2 );
	return vdivq_f32( num, den );
}
#endif

// Compact POD per-node runtime states stored inside flat contiguous state blob.
struct alignas( 16 ) OscState {
	double phase = 0.0;
};

struct alignas( 16 ) NoiseState {
	uint32_t rng = 0x13579BDFu;
	float b0 = 0.f, b1 = 0.f, b2 = 0.f, b3 = 0.f, b4 = 0.f, b5 = 0.f, b6 = 0.f;
};

struct alignas( 16 ) ZdfSvfState {
	float ic1 = 0.f;
	float ic2 = 0.f;
};

struct alignas( 16 ) BiquadState {
	float z1 = 0.f;
	float z2 = 0.f;
	float b0 = 1.f, b1 = 0.f, b2 = 0.f, a1 = 0.f, a2 = 0.f;
	float cachedFreq = -1.f;
	float cachedQ = -1.f;
	float cachedGainDb = -999.f;
	float cachedSr = -1.f;
};

struct alignas( 16 ) AdsrState {
	enum Stage : uint8_t { Idle = 0, Attack = 1, Decay = 2, Sustain = 3, Release = 4 };
	float level = 0.f;
	Stage stage = Idle;
	bool gate = false;
	uint8_t pad[2]{};
};

struct alignas( 16 ) EnvFollowerState {
	float env = 0.f;
};

struct alignas( 16 ) DelayLineState {
	uint32_t writeIdx = 0u;
	uint32_t capacity = 0u; // power of 2 <= kDspMaxDelaySamples
	float lpState = 0.f;
	uint32_t pad = 0u;
	// Followed immediately in state blob by `capacity` floats!
};

struct alignas( 16 ) GranularState {
	static constexpr uint32_t kGrains = 4u;
	uint32_t writeIdx = 0u;
	uint32_t capacity = 0u;
	uint32_t spawnTimer = 0u;
	uint32_t rng = 0xCAFEBABEu;
	float grainPos[kGrains]{};
	float grainPhase[kGrains]{}; // [0..1]
	float grainInc[kGrains]{};
	float grainRate[kGrains]{};
	// Followed immediately in state blob by `capacity` floats!
};

struct alignas( 16 ) KarplusState {
	uint32_t writeIdx = 0u;
	uint32_t capacity = 0u;
	uint32_t rng = 0x9E3779B9u;
	float lpState = 0.f;
	float lastPluckParam = 0.f;
	bool excited = false;
	uint8_t pad[3]{};
	// Followed immediately in state blob by `capacity` floats!
};

inline uint32_t nextPow2( uint32_t v, uint32_t maxCap = kDspMaxDelaySamples ) noexcept {
	const uint32_t cap = std::max( 64u, maxCap );
	uint32_t p = 64u;
	while ( p < v && p < cap )
		p <<= 1u;
	return std::min( p, cap );
}

inline size_t align16( size_t n ) noexcept {
	return ( n + 15u ) & ~size_t( 15u );
}

} // namespace dsp_detail

// ============================================================================
// Flat POD Tape Instruction (48 Bytes, Cache-Line Friendly, Zero Pointers!)
// ============================================================================

struct alignas( 16 ) DspInstruction {
	DspOpcode opcode = DspOpcode::Oscillator;
	uint8_t subMode = 0u;
	uint16_t dstReg = kDspInvalidReg;
	uint16_t dstRegAlt = kDspInvalidReg; // Right output register for GainPan
	uint16_t srcReg[4] = { kDspInvalidReg, kDspInvalidReg, kDspInvalidReg, kDspInvalidReg };
	uint32_t stateOffsetBytes = 0u;
	uint32_t auxDelayCap = 0u;
	int16_t paramSlot = -1; // Optional runtime parameter binding index into instance params[]
	uint16_t flags = 0u;
	float p[4]{}; // Static / default node parameters
};
static_assert( std::is_trivially_copyable_v<DspInstruction> );

// Immutable Compiled DSP Graph Resource (shared read-only across all voices/instances!).
struct CompiledAudioDspGraph {
	std::vector<DspInstruction> tape{};
	uint32_t registerCount = 0u;
	uint32_t totalStateBytes = 0u;
	uint32_t paramCount = 0u;
	uint32_t maxBlockSize = kDspMaxBlockSize;
	uint16_t outputRegL = kDspInvalidReg;
	uint16_t outputRegR = kDspInvalidReg;
	std::vector<float> defaultParams{};

	[[nodiscard]] size_t memoryBytes() const noexcept {
		return sizeof( *this ) + tape.capacity() * sizeof( DspInstruction ) +
			   defaultParams.capacity() * sizeof( float );
	}
};

// ============================================================================
// Fluent Offline / Load-Time AudioDspGraphBuilder
// ============================================================================

class AudioDspGraphBuilder {
	struct PendingNode {
		DspOpcode opcode = DspOpcode::Oscillator;
		uint8_t subMode = 0u;
		uint16_t inputs[4] = { kDspInvalidNode, kDspInvalidNode, kDspInvalidNode, kDspInvalidNode };
		uint32_t auxDelayCap = 0u;
		int16_t paramSlot = -1;
		float p[4]{};
		bool hasAltOut = false;
	};

	std::vector<PendingNode> nodes_{};
	std::vector<float> defaultParams_{};
	uint32_t paramCount_ = 0u;
	uint32_t maxNodes_ = kDspMaxNodes;
	uint32_t maxRegisters_ = kDspMaxRegisters;
	uint32_t maxDelaySamples_ = kDspMaxDelaySamples;
	uint32_t maxParams_ = kDspMaxParams;
	uint32_t defaultBlockSize_ = kDspMaxBlockSize;
	uint16_t outNodeL_ = kDspInvalidNode;
	uint16_t outNodeR_ = kDspInvalidNode;
	bool outRUsesAlt_ = false;
	bool nodeLimitExceeded_ = false;

	DspNodeRef pushNode( const PendingNode& n ) {
		if ( nodes_.size() >= maxNodes_ ) {
			nodeLimitExceeded_ = true;
			return {};
		}
		const uint16_t idx = uint16_t( nodes_.size() );
		nodes_.push_back( n );
		return DspNodeRef{ idx };
	}

public:
	AudioDspGraphBuilder() { nodes_.reserve( 32u ); }
	explicit AudioDspGraphBuilder( const AudioDspGraphConfig& cfg ) {
		setLimits( cfg );
		nodes_.reserve( std::min<uint32_t>( 32u, maxNodes_ ) );
	}

	void setLimits( const AudioDspGraphConfig& cfg ) noexcept {
		maxNodes_ = std::clamp( cfg.maxNodesPerGraph, 4u, 4096u );
		maxRegisters_ = std::clamp( cfg.maxBlockRegisters, 4u, 512u );
		maxDelaySamples_ = std::clamp( cfg.maxDelayLineSamples, 64u, 262144u );
		maxParams_ = std::clamp( cfg.maxParamsPerGraph, 4u, 2048u );
		defaultBlockSize_ = std::clamp( cfg.defaultBlockSize, 32u, 4096u );
	}

	int16_t addParameter( float defaultValue ) {
		if ( paramCount_ >= maxParams_ )
			return -1;
		const int16_t slot = int16_t( paramCount_++ );
		defaultParams_.push_back( defaultValue );
		return slot;
	}

	DspNodeRef oscillator( OscWaveform wave, float freqHz, float amp = 1.0f, DspNodeRef fmMod = {},
						   float fmDepthHz = 0.0f, int16_t freqParam = -1 ) {
		PendingNode n{};
		n.opcode = DspOpcode::Oscillator;
		n.subMode = uint8_t( wave );
		n.inputs[0] = fmMod.index;
		n.paramSlot = freqParam;
		n.p[0] = freqHz;
		n.p[1] = amp;
		n.p[2] = fmDepthHz;
		return pushNode( n );
	}

	DspNodeRef noise( NoiseColor color, float amp = 1.0f, uint32_t seed = 0x13579BDFu ) {
		PendingNode n{};
		n.opcode = DspOpcode::NoiseWhitePink;
		n.subMode = uint8_t( color );
		n.p[0] = amp;
		n.p[1] = float( seed & 0xFFFFu );
		return pushNode( n );
	}

	DspNodeRef zdfSvf( DspNodeRef in, ZdfFilterMode mode, float cutoffHz, float q = 0.7071f,
					   DspNodeRef cutoffMod = {}, float modDepthHz = 0.0f, int16_t cutoffParam = -1 ) {
		PendingNode n{};
		n.opcode = DspOpcode::ZdfStateVariableFilter;
		n.subMode = uint8_t( mode );
		n.inputs[0] = in.index;
		n.inputs[1] = cutoffMod.index;
		n.paramSlot = cutoffParam;
		n.p[0] = cutoffHz;
		n.p[1] = q;
		n.p[2] = modDepthHz;
		return pushNode( n );
	}

	DspNodeRef delayLine( DspNodeRef in, float delayMs, float feedback = 0.35f, float wetMix = 0.35f,
						  float damp01 = 0.25f, uint32_t maxSamples = 4096u ) {
		PendingNode n{};
		n.opcode = DspOpcode::DelayLine;
		n.inputs[0] = in.index;
		n.auxDelayCap = dsp_detail::nextPow2( maxSamples, maxDelaySamples_ );
		n.p[0] = delayMs;
		n.p[1] = feedback;
		n.p[2] = wetMix;
		n.p[3] = damp01;
		return pushNode( n );
	}

	DspNodeRef softClipper( DspNodeRef in, float drive = 1.5f, float outputGain = 1.0f ) {
		PendingNode n{};
		n.opcode = DspOpcode::SoftClipper;
		n.inputs[0] = in.index;
		n.p[0] = drive;
		n.p[1] = outputGain;
		return pushNode( n );
	}

	DspNodeRef biquadEq( DspNodeRef in, BiquadMode mode, float freqHz, float q = 0.7071f,
						 float gainDb = 0.0f ) {
		PendingNode n{};
		n.opcode = DspOpcode::BiquadEq;
		n.subMode = uint8_t( mode );
		n.inputs[0] = in.index;
		n.p[0] = freqHz;
		n.p[1] = q;
		n.p[2] = gainDb;
		return pushNode( n );
	}

	DspNodeRef envelopeAdsr( float attackSec, float decaySec, float sustain01, float releaseSec,
							 int16_t gateParam = -1 ) {
		PendingNode n{};
		n.opcode = DspOpcode::EnvelopeADSR;
		n.paramSlot = gateParam;
		n.p[0] = attackSec;
		n.p[1] = decaySec;
		n.p[2] = sustain01;
		n.p[3] = releaseSec;
		return pushNode( n );
	}

	DspNodeRef gainPan( DspNodeRef in, float gain = 1.0f, float panMinus1To1 = 0.0f, DspNodeRef gainMod = {},
						int16_t gainParam = -1 ) {
		PendingNode n{};
		n.opcode = DspOpcode::GainPan;
		n.inputs[0] = in.index;
		n.inputs[1] = gainMod.index;
		n.paramSlot = gainParam;
		n.p[0] = gain;
		n.p[1] = panMinus1To1;
		n.hasAltOut = true;
		return pushNode( n );
	}

	DspNodeRef ringMod( DspNodeRef carrier, DspNodeRef modulator, float wetMix = 1.0f ) {
		PendingNode n{};
		n.opcode = DspOpcode::RingMod;
		n.inputs[0] = carrier.index;
		n.inputs[1] = modulator.index;
		n.p[0] = wetMix;
		return pushNode( n );
	}

	DspNodeRef envelopeFollower( DspNodeRef in, float attackMs = 4.0f, float releaseMs = 60.0f ) {
		PendingNode n{};
		n.opcode = DspOpcode::EnvelopeFollower;
		n.inputs[0] = in.index;
		n.p[0] = attackMs;
		n.p[1] = releaseMs;
		return pushNode( n );
	}

	DspNodeRef mixAdd( DspNodeRef a, DspNodeRef b, float wA = 1.0f, float wB = 1.0f, DspNodeRef c = {},
					   float wC = 0.0f, DspNodeRef d = {}, float wD = 0.0f ) {
		PendingNode n{};
		n.opcode = DspOpcode::MixAdd;
		n.inputs[0] = a.index;
		n.inputs[1] = b.index;
		n.inputs[2] = c.index;
		n.inputs[3] = d.index;
		n.p[0] = wA;
		n.p[1] = wB;
		n.p[2] = wC;
		n.p[3] = wD;
		return pushNode( n );
	}

	DspNodeRef granularTap( DspNodeRef in, float grainSizeMs = 35.0f, float pitchRatio = 1.0f,
							float densityHz = 18.0f, float wetMix = 0.65f, uint32_t maxSamples = 4096u ) {
		PendingNode n{};
		n.opcode = DspOpcode::GranularTap;
		n.inputs[0] = in.index;
		n.auxDelayCap = dsp_detail::nextPow2( maxSamples, maxDelaySamples_ );
		n.p[0] = grainSizeMs;
		n.p[1] = pitchRatio;
		n.p[2] = densityHz;
		n.p[3] = wetMix;
		return pushNode( n );
	}

	DspNodeRef karplusStrong( float freqHz, float damping01 = 0.15f, float decay01 = 0.992f,
							  DspNodeRef exciterIn = {}, int16_t pluckParam = -1,
							  uint32_t maxSamples = 2048u ) {
		PendingNode n{};
		n.opcode = DspOpcode::KarplusStrong;
		n.inputs[0] = exciterIn.index;
		n.paramSlot = pluckParam;
		n.auxDelayCap = dsp_detail::nextPow2( maxSamples, maxDelaySamples_ );
		n.p[0] = freqHz;
		n.p[1] = damping01;
		n.p[2] = decay01;
		return pushNode( n );
	}

	// Explicit back-edge helper (for testing cycle rejection cleanly!).
	void connectRawInput( DspNodeRef dst, uint32_t inputSlot, DspNodeRef src ) noexcept {
		if ( dst.index < nodes_.size() && inputSlot < 4u )
			nodes_[dst.index].inputs[inputSlot] = src.index;
	}

	void setMonoOutput( DspNodeRef node ) noexcept {
		outNodeL_ = node.index;
		outNodeR_ = node.index;
		outRUsesAlt_ = false;
	}

	void setStereoOutputFromPan( DspNodeRef gainPanNode ) noexcept {
		outNodeL_ = gainPanNode.index;
		outNodeR_ = gainPanNode.index;
		outRUsesAlt_ = true;
	}

	void setStereoOutputs( DspNodeRef left, DspNodeRef right ) noexcept {
		outNodeL_ = left.index;
		outNodeR_ = right.index;
		outRUsesAlt_ = false;
	}

	// Compile into an immutable flat topological instruction tape with register allocation!
	[[nodiscard]] engine::fx::Result<CompiledAudioDspGraph, DspGraphError> compile() const {
		if ( nodeLimitExceeded_ )
			return engine::fx::Result<CompiledAudioDspGraph, DspGraphError>::failure(
				DspGraphError::NodeLimitExceeded );
		const size_t nCount = nodes_.size();
		if ( nCount == 0u )
			return engine::fx::Result<CompiledAudioDspGraph, DspGraphError>::failure(
				DspGraphError::EmptyGraph );
		if ( outNodeL_ >= nCount || outNodeR_ >= nCount )
			return engine::fx::Result<CompiledAudioDspGraph, DspGraphError>::failure(
				DspGraphError::MissingOutput );

		// 1. Validate param slots, required inputs, & build adjacency for Kahn topological sort.
		std::vector<uint32_t> inDeg( nCount, 0u );
		std::vector<std::vector<uint16_t>> dependents( nCount );
		for ( size_t i = 0u; i < nCount; ++i ) {
			const PendingNode& pn = nodes_[i];
			if ( pn.paramSlot < -1 ||
				 ( pn.paramSlot >= 0 && uint32_t( pn.paramSlot ) >= defaultParams_.size() ) ) {
				return engine::fx::Result<CompiledAudioDspGraph, DspGraphError>::failure(
					DspGraphError::InvalidParamSlot );
			}
			switch ( pn.opcode ) {
				case DspOpcode::ZdfStateVariableFilter:
				case DspOpcode::DelayLine:
				case DspOpcode::SoftClipper:
				case DspOpcode::BiquadEq:
				case DspOpcode::GainPan:
				case DspOpcode::EnvelopeFollower:
				case DspOpcode::GranularTap:
					if ( pn.inputs[0] == kDspInvalidNode ) {
						return engine::fx::Result<CompiledAudioDspGraph, DspGraphError>::failure(
							DspGraphError::InvalidNodeRef );
					}
					break;
				case DspOpcode::RingMod:
					if ( pn.inputs[0] == kDspInvalidNode || pn.inputs[1] == kDspInvalidNode ) {
						return engine::fx::Result<CompiledAudioDspGraph, DspGraphError>::failure(
							DspGraphError::InvalidNodeRef );
					}
					break;
				case DspOpcode::Oscillator:
				case DspOpcode::NoiseWhitePink:
				case DspOpcode::EnvelopeADSR:
				case DspOpcode::MixAdd:
				case DspOpcode::KarplusStrong:
					break;
			}
			for ( uint16_t src : pn.inputs ) {
				if ( src == kDspInvalidNode )
					continue;
				if ( src >= nCount ) {
					return engine::fx::Result<CompiledAudioDspGraph, DspGraphError>::failure(
						DspGraphError::InvalidNodeRef );
				}
				++inDeg[i];
				dependents[src].push_back( uint16_t( i ) );
			}
		}

		std::vector<uint16_t> order;
		order.reserve( nCount );
		for ( size_t i = 0u; i < nCount; ++i ) {
			if ( inDeg[i] == 0u )
				order.push_back( uint16_t( i ) );
		}
		for ( size_t q = 0u; q < order.size(); ++q ) {
			const uint16_t u = order[q];
			for ( uint16_t v : dependents[u] ) {
				if ( --inDeg[v] == 0u )
					order.push_back( v );
			}
		}
		if ( order.size() != nCount ) {
			return engine::fx::Result<CompiledAudioDspGraph, DspGraphError>::failure(
				DspGraphError::CycleDetected );
		}

		// 2. Compute last-use step for each node to enable optimal register reuse!
		std::vector<uint32_t> lastUse( nCount, 0u );
		for ( uint32_t step = 0u; step < uint32_t( order.size() ); ++step ) {
			const uint16_t u = order[step];
			lastUse[u] = std::max( lastUse[u], step );
			for ( uint16_t src : nodes_[u].inputs ) {
				if ( src != kDspInvalidNode )
					lastUse[src] = std::max( lastUse[src], step );
			}
		}
		// Keep graph outputs alive until the end of the tape.
		lastUse[outNodeL_] = uint32_t( order.size() );
		lastUse[outNodeR_] = uint32_t( order.size() );

		// 3. Linear-scan register allocator + flat state-blob layout!
		std::vector<uint16_t> nodeReg( nCount, kDspInvalidReg );
		std::vector<uint16_t> nodeRegAlt( nCount, kDspInvalidReg );
		std::vector<uint32_t> regFreeAt( maxRegisters_, 0u );
		uint32_t maxRegUsed = 0u;

		auto allocReg = [&]( uint32_t curStep, uint32_t holdUntil ) -> uint16_t {
			for ( uint32_t r = 0u; r < maxRegisters_; ++r ) {
				if ( regFreeAt[r] <= curStep ) {
					regFreeAt[r] = holdUntil + 1u;
					maxRegUsed = std::max( maxRegUsed, r + 1u );
					return uint16_t( r );
				}
			}
			return kDspInvalidReg;
		};

		CompiledAudioDspGraph out{};
		out.tape.reserve( nCount );
		out.paramCount = paramCount_;
		out.maxBlockSize = defaultBlockSize_;
		out.defaultParams = defaultParams_;
		size_t stateCursor = 0u;

		for ( uint32_t step = 0u; step < uint32_t( order.size() ); ++step ) {
			const uint16_t u = order[step];
			const PendingNode& pn = nodes_[u];

			DspInstruction inst{};
			inst.opcode = pn.opcode;
			inst.subMode = pn.subMode;
			inst.paramSlot = pn.paramSlot;
			inst.auxDelayCap = pn.auxDelayCap;
			for ( int k = 0; k < 4; ++k ) {
				inst.p[k] = pn.p[k];
				if ( pn.inputs[k] != kDspInvalidNode )
					inst.srcReg[k] = nodeReg[pn.inputs[k]];
			}

			// Allocate destination register(s).
			const uint16_t dst = allocReg( step, lastUse[u] );
			if ( dst == kDspInvalidReg ) {
				return engine::fx::Result<CompiledAudioDspGraph, DspGraphError>::failure(
					DspGraphError::RegisterLimitExceeded );
			}
			nodeReg[u] = dst;
			inst.dstReg = dst;

			if ( pn.hasAltOut ) {
				const uint16_t alt = allocReg( step, lastUse[u] );
				if ( alt == kDspInvalidReg ) {
					return engine::fx::Result<CompiledAudioDspGraph, DspGraphError>::failure(
						DspGraphError::RegisterLimitExceeded );
				}
				nodeRegAlt[u] = alt;
				inst.dstRegAlt = alt;
			}

			// Reserve aligned per-node state inside contiguous stateBlob.
			size_t stateNeed = 0u;
			switch ( pn.opcode ) {
				case DspOpcode::Oscillator:
					stateNeed = sizeof( dsp_detail::OscState );
					break;
				case DspOpcode::NoiseWhitePink:
					stateNeed = sizeof( dsp_detail::NoiseState );
					break;
				case DspOpcode::ZdfStateVariableFilter:
					stateNeed = sizeof( dsp_detail::ZdfSvfState );
					break;
				case DspOpcode::DelayLine:
					stateNeed = dsp_detail::align16( sizeof( dsp_detail::DelayLineState ) ) +
								size_t( pn.auxDelayCap ) * sizeof( float );
					break;
				case DspOpcode::BiquadEq:
					stateNeed = sizeof( dsp_detail::BiquadState );
					break;
				case DspOpcode::EnvelopeADSR:
					stateNeed = sizeof( dsp_detail::AdsrState );
					break;
				case DspOpcode::EnvelopeFollower:
					stateNeed = sizeof( dsp_detail::EnvFollowerState );
					break;
				case DspOpcode::GranularTap:
					stateNeed = dsp_detail::align16( sizeof( dsp_detail::GranularState ) ) +
								size_t( pn.auxDelayCap ) * sizeof( float );
					break;
				case DspOpcode::KarplusStrong:
					stateNeed = dsp_detail::align16( sizeof( dsp_detail::KarplusState ) ) +
								size_t( pn.auxDelayCap ) * sizeof( float );
					break;
				case DspOpcode::SoftClipper:
				case DspOpcode::GainPan:
				case DspOpcode::RingMod:
				case DspOpcode::MixAdd:
					stateNeed = 0u;
					break;
			}
			stateCursor = dsp_detail::align16( stateCursor );
			inst.stateOffsetBytes = uint32_t( stateCursor );
			stateCursor += dsp_detail::align16( stateNeed );
			out.tape.push_back( inst );
		}

		out.registerCount = maxRegUsed;
		out.totalStateBytes = uint32_t( stateCursor );
		out.outputRegL = nodeReg[outNodeL_];
		out.outputRegR = ( outRUsesAlt_ && nodeRegAlt[outNodeR_] != kDspInvalidReg ) ? nodeRegAlt[outNodeR_]
																					 : nodeReg[outNodeR_];
		return engine::fx::Result<CompiledAudioDspGraph, DspGraphError>::success( std::move( out ) );
	}
};

// ============================================================================
// Zero-Alloc, Lock-Free Flat-Tape Graph Executor (Real-Time Audio Thread!)
// ============================================================================

class AudioDspGraphInstance {
	static_assert( std::atomic<float>::is_always_lock_free,
				   "AudioDspGraphInstance atomic float parameters must be lock-free" );

	const CompiledAudioDspGraph* graph_ = nullptr;
	std::vector<float> regs_{};
	uint32_t regCount_ = 0u;
	uint32_t regStride_ = kDspMaxBlockSize;
	std::vector<uint8_t> stateBlob_{};
	std::unique_ptr<std::atomic<float>[]> params_{};
	uint32_t paramCount_ = 0u;
	float denormalFloor_ = 1.0e-18f;

	[[nodiscard]] float* regPtr( uint16_t reg ) noexcept {
		return regs_.data() + size_t( reg ) * size_t( regStride_ );
	}
	[[nodiscard]] const float* regPtr( uint16_t reg ) const noexcept {
		return regs_.data() + size_t( reg ) * size_t( regStride_ );
	}
	[[nodiscard]] const float* regPtrChecked( uint16_t reg ) const noexcept {
		return ( reg < regCount_ ) ? ( regs_.data() + size_t( reg ) * size_t( regStride_ ) ) : nullptr;
	}
	[[nodiscard]] float loadParam( int16_t slot, float fallback ) const noexcept {
		return ( slot >= 0 && uint32_t( slot ) < paramCount_ && params_ )
				   ? params_[size_t( slot )].load( std::memory_order_acquire )
				   : fallback;
	}

	template <class T> T& stateAt( uint32_t offset ) noexcept {
		return *reinterpret_cast<T*>( stateBlob_.data() + offset );
	}

	float* delaySamplesAt( uint32_t offset, size_t headerBytes ) noexcept {
		return reinterpret_cast<float*>( stateBlob_.data() + offset + dsp_detail::align16( headerBytes ) );
	}

	static void updateBiquadCoeffs( dsp_detail::BiquadState& st, BiquadMode mode, float freqHz, float q,
									float gainDb, float sr ) noexcept {
		if ( std::fabs( st.cachedFreq - freqHz ) < 0.05f && std::fabs( st.cachedQ - q ) < 1.0e-4f &&
			 std::fabs( st.cachedGainDb - gainDb ) < 0.01f && std::fabs( st.cachedSr - sr ) < 1.0f )
			return;
		st.cachedFreq = freqHz;
		st.cachedQ = q;
		st.cachedGainDb = gainDb;
		st.cachedSr = sr;

		const float fc = dsp_detail::dClamp( freqHz, 20.0f, sr * 0.45f );
		const float qq = dsp_detail::dClamp( q, 0.25f, 25.0f );
		const float w0 = dsp_detail::kTwoPi * fc / sr;
		const float cw = std::cos( w0 );
		const float sw = std::sin( w0 );
		const float alpha = sw / ( 2.0f * qq );
		const float A = std::pow( 10.0f, gainDb * 0.025f );

		float b0 = 1.f, b1 = 0.f, b2 = 0.f, a0 = 1.f, a1 = 0.f, a2 = 0.f;
		switch ( mode ) {
			case BiquadMode::Lowpass:
				b0 = ( 1.f - cw ) * 0.5f;
				b1 = 1.f - cw;
				b2 = b0;
				a0 = 1.f + alpha;
				a1 = -2.f * cw;
				a2 = 1.f - alpha;
				break;
			case BiquadMode::Highpass:
				b0 = ( 1.f + cw ) * 0.5f;
				b1 = -( 1.f + cw );
				b2 = b0;
				a0 = 1.f + alpha;
				a1 = -2.f * cw;
				a2 = 1.f - alpha;
				break;
			case BiquadMode::Bandpass:
				b0 = alpha;
				b1 = 0.f;
				b2 = -alpha;
				a0 = 1.f + alpha;
				a1 = -2.f * cw;
				a2 = 1.f - alpha;
				break;
			case BiquadMode::Peaking:
				b0 = 1.f + alpha * A;
				b1 = -2.f * cw;
				b2 = 1.f - alpha * A;
				a0 = 1.f + alpha / A;
				a1 = -2.f * cw;
				a2 = 1.f - alpha / A;
				break;
			case BiquadMode::LowShelf: {
				const float sA = std::sqrt( A );
				const float tA = 2.f * sA * alpha;
				b0 = A * ( ( A + 1.f ) - ( A - 1.f ) * cw + tA );
				b1 = 2.f * A * ( ( A - 1.f ) - ( A + 1.f ) * cw );
				b2 = A * ( ( A + 1.f ) - ( A - 1.f ) * cw - tA );
				a0 = ( A + 1.f ) + ( A - 1.f ) * cw + tA;
				a1 = -2.f * ( ( A - 1.f ) + ( A + 1.f ) * cw );
				a2 = ( A + 1.f ) + ( A - 1.f ) * cw - tA;
				break;
			}
			case BiquadMode::HighShelf: {
				const float sA = std::sqrt( A );
				const float tA = 2.f * sA * alpha;
				b0 = A * ( ( A + 1.f ) + ( A - 1.f ) * cw + tA );
				b1 = -2.f * A * ( ( A - 1.f ) + ( A + 1.f ) * cw );
				b2 = A * ( ( A + 1.f ) + ( A - 1.f ) * cw - tA );
				a0 = ( A + 1.f ) - ( A - 1.f ) * cw + tA;
				a1 = 2.f * ( ( A - 1.f ) - ( A + 1.f ) * cw );
				a2 = ( A + 1.f ) - ( A - 1.f ) * cw - tA;
				break;
			}
		}
		const float invA0 = 1.0f / std::max( 1.0e-7f, a0 );
		st.b0 = b0 * invA0;
		st.b1 = b1 * invA0;
		st.b2 = b2 * invA0;
		st.a1 = a1 * invA0;
		st.a2 = a2 * invA0;
	}

public:
	AudioDspGraphInstance() = default;

	void bind( const CompiledAudioDspGraph& graph, float denormalFloor = 1.0e-18f,
			   uint32_t maxBlockSize = 0u ) {
		graph_ = &graph;
		denormalFloor_ = denormalFloor;
		const uint32_t blk = maxBlockSize > 0u ? maxBlockSize : std::max( 32u, graph.maxBlockSize );
		regStride_ = ( std::clamp( blk, 32u, 4096u ) + 3u ) & ~3u;
		regCount_ = std::max( 1u, graph.registerCount );
		regs_.assign( size_t( regCount_ ) * size_t( regStride_ ), 0.0f );
		paramCount_ = uint32_t( graph.defaultParams.size() );
		if ( paramCount_ > 0u ) {
			params_ = std::make_unique<std::atomic<float>[]>( paramCount_ );
			for ( uint32_t i = 0u; i < paramCount_; ++i )
				params_[i].store( graph.defaultParams[i], std::memory_order_release );
		} else {
			params_.reset();
		}
		stateBlob_.assign( std::max<size_t>( 16u, size_t( graph.totalStateBytes ) + 16u ), 0u );
		resetState();
	}

	void bind( const CompiledAudioDspGraph& graph, const AudioDspGraphConfig& cfg ) {
		bind( graph, cfg.denormalFlushThreshold, cfg.defaultBlockSize );
	}

	[[nodiscard]] uint32_t maxBlockSize() const noexcept { return regStride_; }

	void resetState() noexcept {
		if ( !graph_ )
			return;
		std::memset( stateBlob_.data(), 0, stateBlob_.size() );
		for ( const auto& inst : graph_->tape ) {
			if ( inst.opcode == DspOpcode::NoiseWhitePink ) {
				auto& st = stateAt<dsp_detail::NoiseState>( inst.stateOffsetBytes );
				st.rng = uint32_t( inst.p[1] ) ? ( uint32_t( inst.p[1] ) * 2654435761u ) : 0x13579BDFu;
			} else if ( inst.opcode == DspOpcode::DelayLine ) {
				auto& st = stateAt<dsp_detail::DelayLineState>( inst.stateOffsetBytes );
				st.capacity = inst.auxDelayCap;
			} else if ( inst.opcode == DspOpcode::GranularTap ) {
				auto& st = stateAt<dsp_detail::GranularState>( inst.stateOffsetBytes );
				st.capacity = inst.auxDelayCap;
				st.rng = 0xCAFEBABEu ^ ( inst.stateOffsetBytes * 2654435761u );
			} else if ( inst.opcode == DspOpcode::KarplusStrong ) {
				auto& st = stateAt<dsp_detail::KarplusState>( inst.stateOffsetBytes );
				st.capacity = inst.auxDelayCap;
				st.rng = 0x9E3779B9u ^ ( inst.stateOffsetBytes * 2654435761u );
				st.lastPluckParam = 0.0f;
				st.excited = false;
			} else if ( inst.opcode == DspOpcode::BiquadEq ) {
				auto& st = stateAt<dsp_detail::BiquadState>( inst.stateOffsetBytes );
				st.cachedFreq = -1.f;
				st.cachedSr = -1.f;
			}
		}
	}

	// Lock-free, zero-alloc live parameter update.
	void setParam( int16_t slot, float value ) noexcept {
		if ( slot >= 0 && uint32_t( slot ) < paramCount_ && params_ )
			params_[size_t( slot )].store( value, std::memory_order_release );
	}

	[[nodiscard]] float getParam( int16_t slot ) const noexcept { return loadParam( slot, 0.0f ); }

	// Execute compiled flat instruction tape across arbitrary block sizes (chunked in regStride_ steps).
	// Strictly ZERO virtual calls, ZERO heap allocations, ZERO locks!
	void processBlock( float* outL, float* outR, uint32_t frames, float sampleRate = 48000.0f ) noexcept {
		if ( frames == 0u )
			return;
		if ( !graph_ ) {
			if ( outL )
				std::memset( outL, 0, size_t( frames ) * sizeof( float ) );
			if ( outR )
				std::memset( outR, 0, size_t( frames ) * sizeof( float ) );
			return;
		}
		const float sr = std::max( 8000.0f, sampleRate );
		const float invSr = 1.0f / sr;

		uint32_t offset = 0u;
		while ( offset < frames ) {
			const uint32_t n = std::min( frames - offset, regStride_ );
			processSubBlock( outL ? ( outL + offset ) : nullptr, outR ? ( outR + offset ) : nullptr, n, sr,
							 invSr );
			offset += n;
		}
	}

private:
	void processSubBlock( float* outL, float* outR, uint32_t n, float sr, float invSr ) noexcept {
		for ( const DspInstruction& inst : graph_->tape ) {
			if ( inst.dstReg >= regCount_ )
				continue;
			float* dst = regPtr( inst.dstReg );
			const float p0 = loadParam( inst.paramSlot, inst.p[0] );

			switch ( inst.opcode ) {
				case DspOpcode::Oscillator: {
					auto& st = stateAt<dsp_detail::OscState>( inst.stateOffsetBytes );
					const float amp = inst.p[1];
					const float fmDepth = inst.p[2];
					const float* fmBuf = regPtrChecked( inst.srcReg[0] );
					const auto wave = OscWaveform( inst.subMode );
					double ph = st.phase;

					for ( uint32_t i = 0u; i < n; ++i ) {
						const float fHz =
							dsp_detail::dClamp( p0 + ( fmBuf ? fmBuf[i] * fmDepth : 0.0f ), 1.0f, sr * 0.48f );
						const double inc = double( fHz ) * double( invSr );
						float s = 0.0f;
						const float t = float( ph );
						if ( wave == OscWaveform::Sine ) {
							s = std::sin( dsp_detail::kTwoPi * t );
						} else if ( wave == OscWaveform::Saw ) {
							// PolyBLEP anti-aliased sawtooth
							s = 2.0f * t - 1.0f;
							const float dt = float( inc );
							if ( t < dt ) {
								const float u = t / dt;
								s -= u + u - u * u - 1.0f;
							} else if ( t > 1.0f - dt ) {
								const float u = ( t - 1.0f ) / dt;
								s -= u * u + u + u + 1.0f;
							}
						} else if ( wave == OscWaveform::Triangle ) {
							s = 1.0f - 4.0f * std::fabs( t - 0.5f );
						} else {
							s = ( t < 0.5f ) ? 1.0f : -1.0f;
						}
						dst[i] = s * amp;
						ph += inc;
						if ( ph >= 1.0 )
							ph -= std::floor( ph );
					}
					st.phase = ph;
					break;
				}

				case DspOpcode::NoiseWhitePink: {
					auto& st = stateAt<dsp_detail::NoiseState>( inst.stateOffsetBytes );
					const float amp = inst.p[0];
					const bool pink = ( NoiseColor( inst.subMode ) == NoiseColor::Pink );
					if ( !pink ) {
						for ( uint32_t i = 0u; i < n; ++i )
							dst[i] = dsp_detail::xorshiftF( st.rng ) * amp;
					} else {
						// Paul Kellet 7-pole pink noise filter (-3 dB/octave)
						for ( uint32_t i = 0u; i < n; ++i ) {
							const float w = dsp_detail::xorshiftF( st.rng );
							st.b0 = 0.99886f * st.b0 + w * 0.0555179f;
							st.b1 = 0.99332f * st.b1 + w * 0.0750759f;
							st.b2 = 0.96900f * st.b2 + w * 0.1538520f;
							st.b3 = 0.86650f * st.b3 + w * 0.3104856f;
							st.b4 = 0.55000f * st.b4 + w * 0.5329522f;
							st.b5 = -0.7616f * st.b5 - w * 0.0168980f;
							const float pOut =
								( st.b0 + st.b1 + st.b2 + st.b3 + st.b4 + st.b5 + st.b6 + w * 0.5362f ) * 0.11f;
							st.b6 = w * 0.115926f;
							dst[i] = pOut * amp;
						}
					}
					break;
				}

				case DspOpcode::ZdfStateVariableFilter: {
					auto& st = stateAt<dsp_detail::ZdfSvfState>( inst.stateOffsetBytes );
					const float* in = regPtrChecked( inst.srcReg[0] );
					if ( !in ) {
						std::memset( dst, 0, size_t( n ) * sizeof( float ) );
						break;
					}
					const float* mod = regPtrChecked( inst.srcReg[1] );
					const float q = dsp_detail::dClamp( inst.p[1], 0.5f, 30.0f );
					const float k = 1.0f / q;
					const float modDepth = inst.p[2];
					const auto mode = ZdfFilterMode( inst.subMode );

					float g = std::tan( dsp_detail::kPi * dsp_detail::dClamp( p0 * invSr, 0.0004f, 0.47f ) );
					float a1 = 1.0f / ( 1.0f + g * ( g + k ) );
					float a2 = g * a1;
					float a3 = g * a2;

					float ic1 = st.ic1;
					float ic2 = st.ic2;
					for ( uint32_t i = 0u; i < n; ++i ) {
						if ( mod ) {
							const float fc = dsp_detail::dClamp( p0 + mod[i] * modDepth, 20.0f, sr * 0.47f );
							g = std::tan( dsp_detail::kPi * fc * invSr );
							a1 = 1.0f / ( 1.0f + g * ( g + k ) );
							a2 = g * a1;
							a3 = g * a2;
						}
						const float x = in[i];
						const float v3 = x - ic2;
						const float v1 = a1 * ic1 + a2 * v3;
						const float v2 = ic2 + a2 * ic1 + a3 * v3;
						ic1 = 2.0f * v1 - ic1;
						ic2 = 2.0f * v2 - ic2;

						if ( mode == ZdfFilterMode::Lowpass )
							dst[i] = v2;
						else if ( mode == ZdfFilterMode::Bandpass )
							dst[i] = v1;
						else if ( mode == ZdfFilterMode::Highpass )
							dst[i] = x - k * v1 - v2;
						else
							dst[i] = x - k * v1;
					}
					st.ic1 = ( std::fabs( ic1 ) < denormalFloor_ ) ? 0.0f : ic1;
					st.ic2 = ( std::fabs( ic2 ) < denormalFloor_ ) ? 0.0f : ic2;
					break;
				}

				case DspOpcode::DelayLine: {
					auto& st = stateAt<dsp_detail::DelayLineState>( inst.stateOffsetBytes );
					float* ring = delaySamplesAt( inst.stateOffsetBytes, sizeof( dsp_detail::DelayLineState ) );
					const float* in = regPtrChecked( inst.srcReg[0] );
					if ( !in ) {
						std::memset( dst, 0, size_t( n ) * sizeof( float ) );
						break;
					}
					const uint32_t cap = std::max( 16u, st.capacity );
					const uint32_t mask = cap - 1u;
					const float delaySamp =
						dsp_detail::dClamp( inst.p[0] * 0.001f * sr, 1.0f, float( cap - 2u ) );
					const uint32_t dInt = uint32_t( delaySamp );
					const float dFrac = delaySamp - float( dInt );
					const float fb = dsp_detail::dClamp( inst.p[1], 0.0f, 0.96f );
					const float wet = dsp_detail::dClamp( inst.p[2], 0.0f, 1.0f );
					const float dry = 1.0f - wet;
					const float damp = dsp_detail::dClamp( inst.p[3], 0.0f, 0.95f );

					uint32_t w = st.writeIdx;
					float lp = st.lpState;
					for ( uint32_t i = 0u; i < n; ++i ) {
						const uint32_t r0 = ( w - dInt ) & mask;
						const uint32_t r1 = ( r0 - 1u ) & mask;
						const float delayed = ring[r0] + ( ring[r1] - ring[r0] ) * dFrac;
						lp = delayed * ( 1.0f - damp ) + lp * damp;
						const float x = in[i];
						ring[w] = x + lp * fb;
						w = ( w + 1u ) & mask;
						dst[i] = x * dry + delayed * wet;
					}
					st.writeIdx = w;
					st.lpState = ( std::fabs( lp ) < denormalFloor_ ) ? 0.0f : lp;
					break;
				}

				case DspOpcode::SoftClipper: {
					const float* in = regPtrChecked( inst.srcReg[0] );
					if ( !in ) {
						std::memset( dst, 0, size_t( n ) * sizeof( float ) );
						break;
					}
					const float drive = std::max( 0.05f, inst.p[0] );
					const float outG = inst.p[1];
					uint32_t i = 0u;
#if defined( __ARM_NEON ) || defined( __aarch64__ )
					const float32x4_t vDrv = vdupq_n_f32( drive );
					const float32x4_t vOut = vdupq_n_f32( outG );
					for ( ; i + 4u <= n; i += 4u ) {
						const float32x4_t x = vmulq_f32( vld1q_f32( in + i ), vDrv );
						vst1q_f32( dst + i, vmulq_f32( dsp_detail::fastTanh4( x ), vOut ) );
					}
#endif
					for ( ; i < n; ++i )
						dst[i] = dsp_detail::fastTanh( in[i] * drive ) * outG;
					break;
				}

				case DspOpcode::BiquadEq: {
					auto& st = stateAt<dsp_detail::BiquadState>( inst.stateOffsetBytes );
					const float* in = regPtrChecked( inst.srcReg[0] );
					if ( !in ) {
						std::memset( dst, 0, size_t( n ) * sizeof( float ) );
						break;
					}
					updateBiquadCoeffs( st, BiquadMode( inst.subMode ), inst.p[0], inst.p[1], inst.p[2], sr );
					float z1 = st.z1;
					float z2 = st.z2;
					const float b0 = st.b0, b1 = st.b1, b2 = st.b2, a1 = st.a1, a2 = st.a2;
					for ( uint32_t i = 0u; i < n; ++i ) {
						const float x = in[i];
						const float y = b0 * x + z1;
						z1 = b1 * x - a1 * y + z2;
						z2 = b2 * x - a2 * y;
						dst[i] = y;
					}
					st.z1 = ( std::fabs( z1 ) < denormalFloor_ ) ? 0.0f : z1;
					st.z2 = ( std::fabs( z2 ) < denormalFloor_ ) ? 0.0f : z2;
					break;
				}

				case DspOpcode::EnvelopeADSR: {
					auto& st = stateAt<dsp_detail::AdsrState>( inst.stateOffsetBytes );
					const bool gateOn = ( loadParam( inst.paramSlot, 1.0f ) > 0.5f );
					if ( gateOn && !st.gate ) {
						st.stage = dsp_detail::AdsrState::Attack;
					} else if ( !gateOn && st.gate ) {
						st.stage = dsp_detail::AdsrState::Release;
					}
					st.gate = gateOn;

					const float attInc = 1.0f / std::max( 1.0f, inst.p[0] * sr );
					const float decCoeff = 1.0f - std::exp( -3.5f / std::max( 1.0f, inst.p[1] * sr ) );
					const float sus = dsp_detail::dClamp( inst.p[2], 0.0f, 1.0f );
					const float relCoeff = 1.0f - std::exp( -4.5f / std::max( 1.0f, inst.p[3] * sr ) );

					for ( uint32_t i = 0u; i < n; ++i ) {
						switch ( st.stage ) {
							case dsp_detail::AdsrState::Idle:
								st.level = 0.0f;
								break;
							case dsp_detail::AdsrState::Attack:
								st.level += attInc;
								if ( st.level >= 1.0f ) {
									st.level = 1.0f;
									st.stage = dsp_detail::AdsrState::Decay;
								}
								break;
							case dsp_detail::AdsrState::Decay:
								st.level += decCoeff * ( sus - st.level );
								if ( std::fabs( st.level - sus ) < 1.0e-4f ) {
									st.level = sus;
									st.stage = dsp_detail::AdsrState::Sustain;
								}
								break;
							case dsp_detail::AdsrState::Sustain:
								st.level = sus;
								break;
							case dsp_detail::AdsrState::Release:
								st.level -= relCoeff * st.level;
								if ( st.level < 1.0e-5f ) {
									st.level = 0.0f;
									st.stage = dsp_detail::AdsrState::Idle;
								}
								break;
						}
						dst[i] = st.level;
					}
					break;
				}

				case DspOpcode::GainPan: {
					const float* in = regPtrChecked( inst.srcReg[0] );
					float* dstR = ( inst.dstRegAlt < regCount_ ) ? regPtr( inst.dstRegAlt ) : nullptr;
					if ( !in ) {
						std::memset( dst, 0, size_t( n ) * sizeof( float ) );
						if ( dstR )
							std::memset( dstR, 0, size_t( n ) * sizeof( float ) );
						break;
					}
					const float* gMod = regPtrChecked( inst.srcReg[1] );
					const float pan = dsp_detail::dClamp( inst.p[1], -1.0f, 1.0f );
					const float ang = ( pan + 1.0f ) * ( dsp_detail::kPi * 0.25f );
					const float gL = p0 * std::cos( ang );
					const float gR = p0 * std::sin( ang );

					uint32_t i = 0u;
#if defined( __ARM_NEON ) || defined( __aarch64__ )
					const float32x4_t vgL = vdupq_n_f32( gL );
					const float32x4_t vgR = vdupq_n_f32( gR );
					if ( !gMod ) {
						for ( ; i + 4u <= n; i += 4u ) {
							const float32x4_t x = vld1q_f32( in + i );
							vst1q_f32( dst + i, vmulq_f32( x, vgL ) );
							if ( dstR )
								vst1q_f32( dstR + i, vmulq_f32( x, vgR ) );
						}
					} else {
						for ( ; i + 4u <= n; i += 4u ) {
							const float32x4_t xm = vmulq_f32( vld1q_f32( in + i ), vld1q_f32( gMod + i ) );
							vst1q_f32( dst + i, vmulq_f32( xm, vgL ) );
							if ( dstR )
								vst1q_f32( dstR + i, vmulq_f32( xm, vgR ) );
						}
					}
#endif
					for ( ; i < n; ++i ) {
						const float x = in[i] * ( gMod ? gMod[i] : 1.0f );
						dst[i] = x * gL;
						if ( dstR )
							dstR[i] = x * gR;
					}
					break;
				}

				case DspOpcode::RingMod: {
					const float* a = regPtrChecked( inst.srcReg[0] );
					const float* b = regPtrChecked( inst.srcReg[1] );
					if ( !a || !b ) {
						std::memset( dst, 0, size_t( n ) * sizeof( float ) );
						break;
					}
					const float wet = dsp_detail::dClamp( inst.p[0], 0.0f, 1.0f );
					const float dry = 1.0f - wet;
					uint32_t i = 0u;
#if defined( __ARM_NEON ) || defined( __aarch64__ )
					const float32x4_t vw = vdupq_n_f32( wet );
					const float32x4_t vd = vdupq_n_f32( dry );
					for ( ; i + 4u <= n; i += 4u ) {
						const float32x4_t va = vld1q_f32( a + i );
						const float32x4_t vb = vld1q_f32( b + i );
						vst1q_f32( dst + i, vfmaq_f32( vmulq_f32( va, vd ), vmulq_f32( va, vb ), vw ) );
					}
#endif
					for ( ; i < n; ++i )
						dst[i] = a[i] * dry + ( a[i] * b[i] ) * wet;
					break;
				}

				case DspOpcode::EnvelopeFollower: {
					auto& st = stateAt<dsp_detail::EnvFollowerState>( inst.stateOffsetBytes );
					const float* in = regPtrChecked( inst.srcReg[0] );
					if ( !in ) {
						std::memset( dst, 0, size_t( n ) * sizeof( float ) );
						break;
					}
					const float att = 1.0f - std::exp( -1.0f / std::max( 1.0f, inst.p[0] * 0.001f * sr ) );
					const float rel = 1.0f - std::exp( -1.0f / std::max( 1.0f, inst.p[1] * 0.001f * sr ) );
					float env = st.env;
					for ( uint32_t i = 0u; i < n; ++i ) {
						const float mag = std::fabs( in[i] );
						const float c = ( mag > env ) ? att : rel;
						env += c * ( mag - env );
						dst[i] = env;
					}
					st.env = ( env < denormalFloor_ ) ? 0.0f : env;
					break;
				}

				case DspOpcode::MixAdd: {
					std::memset( dst, 0, size_t( n ) * sizeof( float ) );
					for ( uint32_t k = 0u; k < 4u; ++k ) {
						const float* src = regPtrChecked( inst.srcReg[k] );
						if ( !src || std::fabs( inst.p[k] ) < 1.0e-8f )
							continue;
						const float w = inst.p[k];
						uint32_t i = 0u;
#if defined( __ARM_NEON ) || defined( __aarch64__ )
						const float32x4_t vw = vdupq_n_f32( w );
						for ( ; i + 4u <= n; i += 4u )
							vst1q_f32( dst + i, vfmaq_f32( vld1q_f32( dst + i ), vw, vld1q_f32( src + i ) ) );
#endif
						for ( ; i < n; ++i )
							dst[i] += w * src[i];
					}
					break;
				}

				case DspOpcode::GranularTap: {
					auto& st = stateAt<dsp_detail::GranularState>( inst.stateOffsetBytes );
					float* ring = delaySamplesAt( inst.stateOffsetBytes, sizeof( dsp_detail::GranularState ) );
					const float* in = regPtrChecked( inst.srcReg[0] );
					if ( !in ) {
						std::memset( dst, 0, size_t( n ) * sizeof( float ) );
						break;
					}
					const uint32_t cap = std::max( 64u, st.capacity );
					const uint32_t mask = cap - 1u;
					const float grainLenSamp =
						dsp_detail::dClamp( inst.p[0] * 0.001f * sr, 32.0f, float( cap / 2u ) );
					const float pitchRatio = dsp_detail::dClamp( inst.p[1], 0.25f, 4.0f );
					const uint32_t spawnPeriod =
						uint32_t( dsp_detail::dClamp( sr / std::max( 1.0f, inst.p[2] ), 32.0f, float( cap ) ) );
					const float wet = dsp_detail::dClamp( inst.p[3], 0.0f, 1.0f );

					for ( uint32_t i = 0u; i < n; ++i ) {
						const float x = in[i];
						ring[st.writeIdx] = x;
						st.writeIdx = ( st.writeIdx + 1u ) & mask;

						if ( st.spawnTimer == 0u ) {
							// Trigger an idle grain slot inside the ring history.
							for ( uint32_t g = 0u; g < dsp_detail::GranularState::kGrains; ++g ) {
								if ( st.grainInc[g] == 0.0f ) {
									const float jitter = 0.5f + 0.5f * dsp_detail::xorshiftF( st.rng );
									const float back = grainLenSamp * ( 0.4f + 0.6f * jitter );
									st.grainPos[g] = float( ( st.writeIdx + cap - uint32_t( back ) ) & mask );
									st.grainPhase[g] = 0.0f;
									st.grainInc[g] = 1.0f / grainLenSamp;
									st.grainRate[g] = pitchRatio;
									break;
								}
							}
							st.spawnTimer = spawnPeriod;
						} else {
							--st.spawnTimer;
						}

						float gSum = 0.0f;
						for ( uint32_t g = 0u; g < dsp_detail::GranularState::kGrains; ++g ) {
							if ( st.grainInc[g] <= 0.0f )
								continue;
							const float ph = st.grainPhase[g];
							const float win = 0.5f - 0.5f * std::cos( dsp_detail::kTwoPi * ph );
							const uint32_t idx0 = uint32_t( st.grainPos[g] ) & mask;
							const uint32_t idx1 = ( idx0 + 1u ) & mask;
							const float frac = st.grainPos[g] - std::floor( st.grainPos[g] );
							const float samp = ring[idx0] + ( ring[idx1] - ring[idx0] ) * frac;
							gSum += samp * win;

							st.grainPos[g] += st.grainRate[g];
							if ( st.grainPos[g] >= float( cap ) )
								st.grainPos[g] -= float( cap );
							st.grainPhase[g] += st.grainInc[g];
							if ( st.grainPhase[g] >= 1.0f )
								st.grainInc[g] = 0.0f;
						}
						dst[i] = x * ( 1.0f - wet ) + ( gSum * 0.5f ) * wet;
					}
					break;
				}

				case DspOpcode::KarplusStrong: {
					auto& st = stateAt<dsp_detail::KarplusState>( inst.stateOffsetBytes );
					float* ring = delaySamplesAt( inst.stateOffsetBytes, sizeof( dsp_detail::KarplusState ) );
					const float* exc = regPtrChecked( inst.srcReg[0] );
					const uint32_t cap = std::max( 64u, st.capacity );
					const uint32_t mask = cap - 1u;
					const float fHz = dsp_detail::dClamp( inst.p[0], 40.0f, sr * 0.25f );
					const float periodSamp = dsp_detail::dClamp( sr / fHz, 2.0f, float( cap - 2u ) );
					const uint32_t dInt = uint32_t( periodSamp );
					const float dFrac = periodSamp - float( dInt );
					const float damp = dsp_detail::dClamp( inst.p[1], 0.02f, 0.90f );
					const float decay = dsp_detail::dClamp( inst.p[2], 0.50f, 0.9995f );

					const bool hasPluckParam =
						( inst.paramSlot >= 0 && uint32_t( inst.paramSlot ) < paramCount_ && params_ );
					const float pluckVal = hasPluckParam ? loadParam( inst.paramSlot, 0.0f ) : 0.0f;
					const bool pluckTrig =
						hasPluckParam && ( pluckVal > 0.5f ) && ( pluckVal != st.lastPluckParam );
					st.lastPluckParam = pluckVal;
					if ( !st.excited || pluckTrig ) {
						// Seed delay line with filtered noise burst (authentic plucked string excitation!).
						for ( uint32_t k = 0u; k <= dInt && k < cap; ++k ) {
							const uint32_t idx = ( st.writeIdx - k ) & mask;
							ring[idx] = dsp_detail::xorshiftF( st.rng ) * 0.85f;
						}
						st.excited = true;
					}

					uint32_t w = st.writeIdx;
					float lp = st.lpState;
					for ( uint32_t i = 0u; i < n; ++i ) {
						const uint32_t r0 = ( w - dInt ) & mask;
						const uint32_t r1 = ( r0 - 1u ) & mask;
						const float y = ring[r0] + ( ring[r1] - ring[r0] ) * dFrac;
						lp = ( y * ( 1.0f - damp ) + lp * damp ) * decay;
						const float inject = exc ? exc[i] : 0.0f;
						ring[w] = lp + inject;
						w = ( w + 1u ) & mask;
						dst[i] = y;
					}
					st.writeIdx = w;
					st.lpState = ( std::fabs( lp ) < denormalFloor_ ) ? 0.0f : lp;
					break;
				}
			}
		}

		if ( outL ) {
			if ( const float* srcL = regPtrChecked( graph_->outputRegL ) )
				std::memcpy( outL, srcL, size_t( n ) * sizeof( float ) );
			else
				std::memset( outL, 0, size_t( n ) * sizeof( float ) );
		}
		if ( outR ) {
			if ( const float* srcR = regPtrChecked( graph_->outputRegR ) )
				std::memcpy( outR, srcR, size_t( n ) * sizeof( float ) );
			else
				std::memset( outR, 0, size_t( n ) * sizeof( float ) );
		}
	}

public:
	[[nodiscard]] size_t instanceMemoryBytes() const noexcept {
		return sizeof( *this ) + regs_.capacity() * sizeof( float ) +
			   size_t( paramCount_ ) * sizeof( std::atomic<float> ) + stateBlob_.capacity();
	}
};

} // namespace engine::audio
