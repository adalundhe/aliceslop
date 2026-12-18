// Audio, runtime: a compiled DSP graph, the streaming codec, the dynamic mix and the spatial voice engine. Nothing here
// plays: every call renders into buffers that the page reads.

#include "Studio/Bench/Bind.hpp"
#include "Engine/Audio/AudioDspGraph.hpp"
#include "Engine/Audio/AudioStreamDecoder.hpp"
#include "Engine/Audio/DynamicMixAndMusic.hpp"
#include "Engine/Audio/SpatialAudioEngine.hpp"

#include <array>
#include <cmath>
#include <memory>
#include <numbers>
#include <stdexcept>
#include <string>
#include <vector>

using namespace engine::audio;
using orra::bench::Moment;
namespace fx = engine::fx;

namespace {

constexpr float twoPi = 2.f * std::numbers::pi_v<float>;
constexpr uint32_t rateHz = 48000;

// --- A filter in a DSP graph -------------------------------------------------------------------------------------

// A sine through the engine's zero-delay-feedback state-variable filter, as its test measures it; the graph's own
// envelope follower on the filter's output says how loud it comes out.
struct Tone {
	float toneHz = 1000.f, toneAmplitude = .5f, cutoffHz = 1000.f, q = 8.f;
	ZdfFilterMode mode = ZdfFilterMode::Lowpass;
};

struct Filtered {
	float envelope = 0.f;
	uint32_t instructions = 0, registerCount = 0, totalStateBytes = 0;
	uint64_t memoryBytes = 0;
	std::vector<float> lastBlock;
};

// --- The streaming codec -----------------------------------------------------------------------------------------

// The engine test's source: three harmonics of a tone.
struct Clip {
	AudioCodecMode codec = AudioCodecMode::ImaAdpcm4Bit;
	float durationMs = 500.f, toneHz = 330.f;
};

struct Encoded {
	uint64_t compressedPayloadBytes = 0, residentRamBytes = 0;
	uint32_t totalBlocks = 0, tailBlocks = 0;
	float compressionRatioVsPcm16 = 0.f, compressionRatioVsFloat32 = 0.f;
	bool integrityVerified = false;
	// The first block as it went in and as it decodes.
	std::vector<float> sourceFirstBlock, decodedFirstBlock;
};

// --- The mix -----------------------------------------------------------------------------------------------------

// The engine test's scene: an ambient bed at 55 dB SPL and a thunderclap of 128 dB SPL on the weather bus.
struct Weather {
	float ambientSplDb = 55.f, thunderSplDb = 128.f;
	bool thunder = false;
};

struct Mixed {
	float ambientGain = 0.f, weatherGain = 0.f, hdrWindowTopDb = 0.f;
	float momentaryLufs = 0.f, shortTermLufs = 0.f, masterPeakLinear = 0.f;
};

constexpr uint32_t mixBlock = 256;

struct Mixer {
	DynamicMixGraph graph;
	std::array<float, mixBlock> ambientL{}, ambientR{}, thunderL{}, thunderR{}, masterL{}, masterR{};

	explicit Mixer( const DynamicMixAndMusicConfig& config ) : graph( config ) {}

	Mixed step( const Weather& in, const Moment& now ) {
		const double first = now.seconds * double( rateHz );
		for ( uint32_t i = 0; i < mixBlock; ++i ) {
			const float t = float( ( first + double( i ) ) / double( rateHz ) );
			ambientL[i] = ambientR[i] = .18f * std::sin( twoPi * 300.f * t );
			thunderL[i] = 3.8f * std::sin( twoPi * 3200.f * t );
			thunderR[i] = 3.8f * std::cos( twoPi * 4100.f * t );
		}
		graph.beginBlock( mixBlock );
		graph.submitBusAudio( MixBusId::Ambient, ambientL.data(), ambientR.data(), mixBlock, in.ambientSplDb );
		if ( in.thunder ) {
			graph.submitBusAudio( MixBusId::Weather, thunderL.data(), thunderR.data(), mixBlock, in.thunderSplDb );
			graph.notifyHdrEvent( MixBusId::Weather, in.thunderSplDb );
		}
		const MixBusTelemetry told = graph.processMixBlock( masterL.data(), masterR.data(), mixBlock );
		return { told.busEffectiveGain[size_t( MixBusId::Ambient )],
				 told.busEffectiveGain[size_t( MixBusId::Weather )],
				 told.hdrWindowTopDb,
				 told.momentaryLufs,
				 told.shortTermLufs,
				 told.masterPeakLinear };
	}
};

// --- A voice passing the listener --------------------------------------------------------------------------------

struct Passby {
	float sourceXCm = -4000.f, sourceYCm = 200.f, sourceVelXMps = 20.f, toneHz = 220.f, occlusion01 = 0.f;
};

struct Heard {
	float peakAbsSample = 0.f;
	uint32_t activePhysicalVoices = 0, activeVirtualVoices = 0, commandsProcessed = 0;
};

struct Street {
	SpatialAudioEngine engine;
	VoiceHandle voice{};
	std::vector<float> interleaved;

	Street( const SpatialAudioEngineConfig& config, const Passby& in ) : engine( config ) {
		const auto started = engine.playContinuous( in.toneHz, spatialOf( in ) );
		if ( !started )
			throw std::runtime_error( "The engine refused the voice: error " + std::to_string( int( started.error() ) ) );
		voice = started.value();
	}

	[[nodiscard]] static VoiceSpatialParams spatialOf( const Passby& in ) {
		VoiceSpatialParams spatial;
		spatial.posCm = { in.sourceXCm, in.sourceYCm, 0.f };
		spatial.velMps = { in.sourceVelXMps, 0.f, 0.f };
		spatial.occlusion01 = in.occlusion01;
		return spatial;
	}

	Heard step( const Passby& in, float dt ) {
		(void)engine.updateVoice( voice, spatialOf( in ) );
		const uint32_t frames = uint32_t( std::lround( double( dt ) * double( rateHz ) ) );
		interleaved.assign( size_t( frames ) * 2u, 0.f );
		const AudioRenderTelemetry told = engine.renderBlock( interleaved.data(), frames, rateHz );
		return { told.peakAbsSample, told.activePhysicalVoices, told.activeVirtualVoices, told.commandsProcessed };
	}
};

// --- The bindings ------------------------------------------------------------------------------------------------

const orra::bench::Bound runtime{ []( orra::bench::Bindings& bind ) {
	bind.at( "OrraMetal/Engine/Audio/AudioDspGraph.hpp", "Resonant state-variable filter response in a compiled graph" )
		.config<AudioDspGraphConfig>()
		.input<Tone>()
		.limit( "toneHz", 20., 20000. )
		.limit( "cutoffHz", 20., 20000. )
		.limit( "q", .1, 40. )
		.limit( "toneAmplitude", 0., 4. )
		.answer( []( const AudioDspGraphConfig& config, const Tone& in ) -> fx::Result<Filtered, DspGraphError> {
			AudioDspGraphBuilder builder( config );
			const DspNodeRef tone = builder.oscillator( OscWaveform::Sine, in.toneHz, in.toneAmplitude );
			const DspNodeRef filter = builder.zdfSvf( tone, in.mode, in.cutoffHz, in.q );
			builder.setStereoOutputs( filter, builder.envelopeFollower( filter, 4.f, 60.f ) );
			auto compiled = builder.compile();
			if ( !compiled )
				return fx::Result<Filtered, DspGraphError>::failure( compiled.error() );
			const CompiledAudioDspGraph& graph = compiled.value();
			AudioDspGraphInstance instance;
			instance.bind( graph, config );
			std::array<float, 256> left{}, right{};
			// Sixteen blocks, as the test lets the filter and the follower settle.
			for ( int block = 0; block < 16; ++block )
				instance.processBlock( left.data(), right.data(), 256u, float( rateHz ) );
			return fx::Result<Filtered, DspGraphError>::success( Filtered{ right.back(), uint32_t( graph.tape.size() ), graph.registerCount,
																		   graph.totalStateBytes, uint64_t( graph.memoryBytes() ),
																		   std::vector<float>( left.begin(), left.end() ) } );
		} )
		.sweep( "toneHz", 100., 5000. );

	bind.at( "OrraMetal/Engine/Audio/AudioStreamDecoder.hpp", "ADPCM stream encoding: bytes, resident head and blocks" )
		.config<AudioStreamDecoderConfig>()
		.input<Clip>()
		.limit( "durationMs", 10., 20000. )
		.limit( "toneHz", 20., 20000. )
		.answer( []( const AudioStreamDecoderConfig& config, const Clip& in ) {
			std::vector<float> pcm( size_t( std::max( 1.f, in.durationMs * float( rateHz ) / 1000.f ) ) );
			for ( size_t i = 0; i < pcm.size(); ++i ) {
				const float t = float( i ) / float( rateHz );
				pcm[i] = .52f * std::cos( twoPi * in.toneHz * t ) + .24f * std::sin( twoPi * 2.f * in.toneHz * t + .4f ) +
						 .12f * std::sin( twoPi * 4.f * in.toneHz * t + 1.1f );
			}
			const CompressedAudioAsset asset = encodeCompressedAudioAsset( 1u, pcm, rateHz, config.residentHeadDurationMs, in.codec );
			Encoded out{ uint64_t( asset.compressedPayloadBytes() ), uint64_t( asset.residentRamBytes() ), asset.totalBlocks(),
						 asset.tailBlockCount(), asset.compressionRatioVsPcm16(), asset.compressionRatioVsFloat32(),
						 asset.verifyIntegrity(), {}, {} };
			if ( !asset.residentHeadBlocks.empty() ) {
				std::array<float, kStreamBlockSamples> decoded{};
				const uint32_t got = decodeAudioBlock( asset.residentHeadBlocks.front(), decoded.data() );
				out.decodedFirstBlock.assign( decoded.begin(), decoded.begin() + got );
				out.sourceFirstBlock.assign( pcm.begin(), pcm.begin() + std::min<size_t>( got, pcm.size() ) );
			}
			return out;
		} )
		.sweep( "durationMs", 20., 3000. );

	bind.at( "OrraMetal/Engine/Audio/DynamicMixAndMusic.hpp", "HDR ducking of ambience under a thunderclap" )
		.config<DynamicMixAndMusicConfig>()
		.input<Weather>()
		.limit( "ambientSplDb", 0., 140. )
		.limit( "thunderSplDb", 0., 160. )
		.make( []( const DynamicMixAndMusicConfig& config ) { return std::make_unique<Mixer>( config ); } )
		.step( []( Mixer& made, const Weather& in, const Moment& now ) { return made.step( in, now ); } )
		.over( "thunder", { { 2., 0. }, { 2., 1. }, { 3.5, 1. }, { 3.5, 0. } } )
		// One step for each block of 256 samples at 48 kHz.
		.during( 6., double( rateHz ) / double( mixBlock ) );

	bind.at( "OrraMetal/Engine/Audio/SpatialAudioEngine.hpp", "A voice passing the listener: distance, Doppler, voices" )
		.config<SpatialAudioEngineConfig>()
		.input<Passby>()
		.limit( "toneHz", 20., 20000. )
		.limit( "occlusion01", 0., 1. )
		.make( []( const SpatialAudioEngineConfig& config, const Passby& in ) { return std::make_unique<Street>( config, in ); } )
		.step( []( Street& made, const Passby& in, float dt ) { return made.step( in, dt ); } )
		// At 20 m/s from 40 m on one side to 40 m on the other, 2 m from the listener.
		.over( "sourceXCm", { { 0., -4000. }, { 4., 4000. } } )
		.during( 4., 60. );
} };

} // namespace
