// Audio, frontier: zero-latency partitioned convolution with an impulse response, a vocal tract that breathes, grunts
// and roars from a model rather than recordings, and sound carried from one medium into another. Nothing plays: the
// calls render into buffers or answer numbers.

#include "Studio/Bench/Bind.hpp"
#include "Engine/Audio/Frontier/GenerativeMusicLipSyncAndMediumAudio.hpp"
#include "Engine/Audio/Frontier/PartitionedConvolutionAndVocalSynth.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <vector>

using namespace engine::audio::frontier;

namespace {

constexpr float sampleRateHz = 48000.f;

// The engine test's impulse response: a decaying pair of tones behind a direct tap, of a length to choose; and its
// test signal, a click followed by two tones.
struct Response {
	uint32_t irLengthSamples = 1337;
	float decayRate = 3.5f, directTap = .75f;
};

struct Convolved {
	// The first sample out, for the click that goes in first: with no latency it is the direct tap.
	float firstWetSample = 0.f;
	uint64_t totalCpuBytes = 0, irBanksBytes = 0, fdlBytes = 0, fftTablesBytes = 0, scratchBytes = 0;
	uint32_t blockSize = 0;
	std::vector<float> dry, wet;
};

struct Voice {
	VocalGestureKind kind = VocalGestureKind::Grunt;
	// The test's grunt: hard effort, a little tired, mid exhale, an adult's tract.
	float exertion01 = .85f, fatigue01 = .2f, breathPhase01 = .6f, tractLengthScale = 1.f;
	float durationSec = .35f, pitchScale = 1.f, roughness01 = 0.f;
};

struct Voiced {
	uint32_t formantCount = 0;
	uint64_t totalCpuBytes = 0, wavAssetBytes = 0;
	std::vector<float> samples;
};

// A sound's path from a source in one medium to a listener in another, as the engine's test sets air against water.
struct Path {
	AcousticMediumKind source = AcousticMediumKind::Air, listener = AcousticMediumKind::Water;
	float propagationDistanceM = 50.f, submersionDepth01 = 1.f, interveningWallSurfaceMassKgM2 = 0.f;
	float sourceVelocityTowardListenerMps = 0.f;
};

// Each kind as the engine makes it: air and water from the config, the others from their own defaults.
[[nodiscard]] AcousticMediumProperties mediumOf( const AcousticMediumTransitionDsp& dsp, AcousticMediumKind kind ) {
	switch ( kind ) {
		case AcousticMediumKind::Air:
			return dsp.makeDefaultAir();
		case AcousticMediumKind::Water:
			return dsp.makeDefaultWater();
		case AcousticMediumKind::Seawater:
			return AcousticMediumProperties::seawater();
		case AcousticMediumKind::SolidWall:
			return AcousticMediumProperties::solidWall();
		case AcousticMediumKind::Vacuum:
			return AcousticMediumProperties::vacuum();
		case AcousticMediumKind::Custom:
			break;
	}
	throw std::runtime_error( "A custom medium has no properties of its own to take here" );
}

const orra::bench::Bound frontierAudio{ []( orra::bench::Bindings& bind ) {
	bind.at( "OrraMetal/Engine/Audio/Frontier/PartitionedConvolutionAndVocalSynth.hpp", "Zero-latency partitioned convolution with an impulse response" )
		.config<PartitionedConvolutionAndVocalSynthConfig>()
		.input<Response>()
		.limit( "irLengthSamples", 1., 480000. )
		.limit( "decayRate", 0., 50. )
		.limit( "directTap", -2., 2. )
		.answer( []( const PartitionedConvolutionAndVocalSynthConfig& config, const Response& in ) {
			PartitionedConvolutionEngine engine( config );
			std::vector<float> response( std::max<uint32_t>( 1u, in.irLengthSamples ) );
			for ( size_t k = 0; k < response.size(); ++k )
				response[k] = std::exp( -in.decayRate * float( k ) / float( response.size() ) ) *
							  ( .6f * std::cos( .19f * float( k ) ) + .4f * std::sin( .63f * float( k ) ) );
			response[0] = in.directTap;
			(void)engine.loadImpulseResponse( response, true );
			const uint32_t block = engine.blockSize();
			Convolved out;
			out.blockSize = block;
			out.dry.resize( size_t( block ) * 16u );
			for ( size_t n = 0; n < out.dry.size(); ++n )
				out.dry[n] = .5f * std::sin( .07f * float( n ) ) + .35f * std::cos( .31f * float( n ) + .4f );
			out.dry[0] = 1.f;
			out.wet.resize( out.dry.size() );
			for ( uint32_t at = 0; at < 16u; ++at )
				engine.processBlock( out.dry.data() + size_t( at ) * block, out.wet.data() + size_t( at ) * block, block );
			out.firstWetSample = out.wet.front();
			const PartitionedConvolutionMemoryFootprint footprint = engine.memoryFootprint();
			out.totalCpuBytes = footprint.totalCpuBytes;
			out.irBanksBytes = footprint.irBanksBytes;
			out.fdlBytes = footprint.fdlBytes;
			out.fftTablesBytes = footprint.fftTablesBytes;
			out.scratchBytes = footprint.scratchBytes;
			return out;
		} )
		.sweep( "directTap", -1., 1. );

	bind.at( "OrraMetal/Engine/Audio/Frontier/PartitionedConvolutionAndVocalSynth.hpp", "Glottal and formant vocal tract gestures from effort",
			 "Vocal tract" )
		.config<PartitionedConvolutionAndVocalSynthConfig>()
		.input<Voice>()
		.limit( "exertion01", 0., 1. )
		.limit( "fatigue01", 0., 1. )
		.limit( "breathPhase01", 0., 1. )
		.limit( "tractLengthScale", .25, 4. )
		.limit( "durationSec", .02, 3. )
		.limit( "pitchScale", .25, 4. )
		.limit( "roughness01", 0., 1. )
		.answer( []( const PartitionedConvolutionAndVocalSynthConfig& config, const Voice& in ) {
			VocalTractSynthesizer synth( config );
			VocalVoiceParams voice;
			voice.kind = in.kind;
			voice.bio = VocalBiomechanicalState{ in.exertion01, in.fatigue01, in.breathPhase01, in.tractLengthScale };
			voice.durationSec = in.durationSec;
			voice.pitchScale = in.pitchScale;
			voice.roughness01 = in.roughness01;
			(void)synth.triggerVoice( voice );
			Voiced out;
			out.samples.resize( size_t( std::max( 1.f, in.durationSec * sampleRateHz ) ) );
			synth.renderBlock( out.samples.data(), uint32_t( out.samples.size() ) );
			out.formantCount = synth.formantCount();
			const VocalSynthMemoryFootprint footprint = synth.memoryFootprint();
			out.totalCpuBytes = footprint.totalCpuBytes;
			out.wavAssetBytes = footprint.wavAssetBytes;
			return out;
		} )
		.line( "samples", "seconds", 0., .35 )
		.sweep( "durationSec", .05, 1. );

	bind.at( "OrraMetal/Engine/Audio/Frontier/GenerativeMusicLipSyncAndMediumAudio.hpp", "Sound crossing between air, water and walls" )
		.config<GenerativeMusicLipSyncAndMediumAudioConfig>()
		.input<Path>()
		.limit( "propagationDistanceM", 0., 10000. )
		.limit( "submersionDepth01", 0., 1. )
		.limit( "interveningWallSurfaceMassKgM2", 0., 2000. )
		.limit( "sourceVelocityTowardListenerMps", -300., 300. )
		.make( []( const GenerativeMusicLipSyncAndMediumAudioConfig& config ) {
			AcousticMediumTransitionDsp dsp;
			dsp.prepare( config );
			return dsp;
		} )
		.answer( []( const AcousticMediumTransitionDsp& dsp, const Path& in ) {
			MediumTransitionParams path;
			path.sourceMedium = mediumOf( dsp, in.source );
			path.listenerMedium = mediumOf( dsp, in.listener );
			path.propagationDistanceM = in.propagationDistanceM;
			path.submersionDepth01 = in.submersionDepth01;
			path.interveningWallSurfaceMassKgM2 = in.interveningWallSurfaceMassKgM2;
			path.sourceVelocityTowardListenerMps = in.sourceVelocityTowardListenerMps;
			const MediumTransitionTelemetry told = dsp.evaluateTransition( path );
			return told;
		} )
		.sweep( "propagationDistanceM", 0., 2000. );
} };

} // namespace
