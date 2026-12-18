// Shaders: how heat, stress, sound and a strong field change what a surface looks like.

#include "Studio/Bench/Bind.hpp"
#include "Engine/Shaders/Frontier/TbdrWaveCompactionSerAndCrossPhysicsOptics.hpp"

#include <algorithm>
#include <cstdint>
#include <iterator>
#include <vector>

using namespace engine::shaders::frontier;
using orra::bench::Picture;

namespace {

using Config = TbdrWaveCompactionSerAndCrossPhysicsOpticsConfig;

// How many places along a strip, from its first value to its last, each one the engine's answer there.
constexpr uint32_t stripWide = 64, stripHigh = 8;

// One sample of the coupler with only the named coupling on, and the config's constants.
[[nodiscard]] CrossPhysicsOpticalOutputGpu coupled( CrossPhysicsOpticalInputGpu in, uint32_t coupling, const Config& config ) {
	in.couplingMask = coupling;
	return CrossPhysicsOpticCoupler::evaluateSample( in, config.makeCrossPhysicsUniforms( 1u, coupling ) );
}

// A strip of what the coupler answers as one input goes from `from` to `to`, left to right.
template <class Set, class Read>
[[nodiscard]] Picture strip( CrossPhysicsOpticalInputGpu in, uint32_t coupling, const Config& config, float from, float to,
							 Set set, Read read ) {
	Picture out;
	out.width = stripWide;
	out.height = stripHigh;
	std::vector<simd_float4> row;
	for ( uint32_t x = 0; x < stripWide; ++x ) {
		set( in, from + ( to - from ) * ( float( x ) + .5f ) / float( stripWide ) );
		row.push_back( simd_make_float4( read( coupled( in, coupling, config ) ), 1.f ) );
	}
	for ( uint32_t y = 0; y < stripHigh; ++y )
		out.pixels.insert( out.pixels.end(), row.begin(), row.end() );
	return out;
}

// --- Wave compaction ---------------------------------------------------------------------------------

// How the material classes lie over the screen: the engine test's worst case, where every lane of a wave differs
// from its neighbour; hashed at random as its other cases are; or one class to each 8 by 8 tile.
enum class Layout { Diagonal, Hashed, TilePatches };

struct Screen {
	uint32_t activeClassCount = 6, widthPx = 64, heightPx = 64;
	Layout layout = Layout::Diagonal;
};

// The engine test's sixteen materials, one of its six archetypes each in turn.
[[nodiscard]] std::vector<WaveMaterialDescriptorGpu> materialsOfTest() {
	std::vector<WaveMaterialDescriptorGpu> out( kSerMaxMaterialClasses );
	for ( uint32_t i = 0; i < kSerMaxMaterialClasses; ++i ) {
		WaveMaterialDescriptorGpu& m = out[i];
		m.vftFunctionIndex = i;
		switch ( i % kSerVftArchetypeCount ) {
			case kMatClassDielectric:
				m.baseColorAndOpacity = simd_make_float4( .62f, .56f, .48f, 1.f );
				m.specAndSubsurface = simd_make_float4( 0.f, 1.f, 0.f, 0.f );
				m.ior = 1.52f;
				break;
			case kMatClassAnisotropicMetal:
				m.baseColorAndOpacity = simd_make_float4( .84f, .72f, .54f, 1.f );
				m.specAndSubsurface = simd_make_float4( 1.f, .85f, 0.f, 0.f );
				m.ior = 2.45f;
				m.anisotropy = .65f;
				break;
			case kMatClassThinFilmIridescent:
				m.baseColorAndOpacity = simd_make_float4( .48f, .52f, .58f, 1.f );
				m.specAndSubsurface = simd_make_float4( .75f, .75f, 48.f + 6.f * float( i ), 0.f );
				m.ior = 2.38f;
				break;
			case kMatClassSubsurfaceOrganic:
				m.baseColorAndOpacity = simd_make_float4( .74f, .48f, .36f, 1.f );
				m.specAndSubsurface = simd_make_float4( 0.f, 1.15f, 0.f, .72f );
				m.ior = 1.38f;
				break;
			case kMatClassWetDecayedStone:
				m.baseColorAndOpacity = simd_make_float4( .44f, .42f, .38f, 1.f );
				m.specAndSubsurface = simd_make_float4( 0.f, 1.f, 0.f, 0.f );
				m.coatAndEmissive = simd_make_float4( 0.f, 0.f, 0.f, .82f );
				m.ior = 1.333f;
				break;
			default:
				m.baseColorAndOpacity = simd_make_float4( .25f, .35f, .85f, 1.f );
				m.specAndSubsurface = simd_make_float4( 0.f, 1.f, 0.f, 0.f );
				m.coatAndEmissive = simd_make_float4( .14f, .08f, .42f, 0.f );
				m.ior = 1.5f;
				break;
		}
	}
	return out;
}

// The engine test's visibility buffer: a plate six metres across, facing up, each pixel of the class its layout gives.
[[nodiscard]] std::vector<VisBufferSampleGpu> visibilityOf( const Screen& in ) {
	std::vector<VisBufferSampleGpu> out( size_t( in.widthPx ) * in.heightPx );
	const uint32_t classes = std::max( in.activeClassCount, 1u );
	for ( uint32_t py = 0; py < in.heightPx; ++py )
		for ( uint32_t px = 0; px < in.widthPx; ++px ) {
			uint32_t cls = ( px + py * 2u ) % classes;
			if ( in.layout == Layout::Hashed ) {
				// The test's own hash of a pixel.
				uint32_t h = px * 374761393u + py * 668265263u;
				h = ( h ^ ( h >> 13u ) ) * 1274126177u;
				cls = ( h ^ ( h >> 16u ) ) % classes;
			} else if ( in.layout == Layout::TilePatches )
				cls = ( px / kSerTileDimPx + py / kSerTileDimPx ) % classes;
			VisBufferSampleGpu& s = out[size_t( py ) * in.widthPx + px];
			s.worldPosAndDepth = simd_make_float4( ( float( px ) + .5f ) / float( in.widthPx ) * 6.f - 3.f,
												   ( float( py ) + .5f ) / float( in.heightPx ) * 6.f - 3.f, 0.f, .5f );
			s.normalAndRoughness = simd_make_float4( 0.f, 0.f, 1.f, .25f + .05f * float( cls ) );
			s.tangentAndAnisotropy = simd_make_float4( 1.f, 0.f, 0.f, .5f );
			s.materialClassId = cls;
			s.materialSlotId = cls;
			s.flags = kVisSampleFlagValid | kVisSampleFlagReceiveShadow;
			s.crossPhysicsIdx = kSerInvalidCrossPhysicsIdx;
		}
	return out;
}

// The engine test's camera, key light and sky.
[[nodiscard]] WaveCompactionUniformsGpu uniformsOf( const Screen& in, const Config& config ) {
	WaveCompactionUniformsGpu u{};
	u.cameraPosAndTime = simd_make_float4( 0.f, -6.f, 5.f, .25f );
	u.lightDirAndIntensity = simd_make_float4( 0.f, 0.f, 1.f, 3.2f );
	u.lightColorAndAmbient = simd_make_float4( 1.f, .96f, .9f, .06f );
	u.skyColorAndRayBias = simd_make_float4( .04f, .06f, .1f, config.rtShadowRayBiasM );
	u.width = in.widthPx;
	u.height = in.heightPx;
	u.tilesX = config.computeTilesX( in.widthPx );
	u.tilesY = config.computeTilesY( in.heightPx );
	u.activeClassCount = in.activeClassCount;
	u.materialCount = kSerMaxMaterialClasses;
	u.crossPhysicsCount = 1u;
	u.flags = config.buildCompactionFlags();
	return u;
}

// The summary of the prefix sum, with its counts by class as lists.
struct Summary {
	uint32_t totalPixels = 0, totalTiles = 0, totalSimdWaves = 0, activeClassesUsed = 0, tileImageblockBytes = 0;
	uint32_t maxClassWaveCount = 0;
	std::vector<uint32_t> globalClassCounts, globalClassOffsets;
};

struct Compacted {
	WaveCoherenceMetrics unsorted, compacted;
	PixelBijectionReport bijection;
	Summary summary;
	size_t allocatedBytes = 0;
	// The screen as it is shaded from the compacted queue, and as it is shaded in screen order: the same picture.
	Picture compactedShaded, naiveShaded;
	// Where each pixel came in the queue, from black for the first to white for the last.
	Picture queueOrder;
};

// --- Temper colours ----------------------------------------------------------------------------------

// Bare steel held at a peak temperature: the engine test's sixty seconds, seen face on.
struct Temper {
	float peakTemperatureC = 280.f, thermalDwellSec = 60.f, existingOxideNm = 0.f, viewCosTheta = 1.f;
};
struct Tempered {
	simd_float3 temperReflectanceRgb{};
	float oxideNm = 0.f, oxideGrowthNm = 0.f;
	simd_float3 combinedTintRgb{};
	// The same steel from 20 to 700 C, left to right.
	Picture byTemperature;
};

// --- Stress fringes ----------------------------------------------------------------------------------

// A glass plate between crossed polarisers, as the engine's test loads it.
struct Stress {
	float principalStressDiffPa = 3.14e6f, stressOpticCoeffPerPa = 3.5e-11f, opticalPathThicknessM = .005f;
	float polarizerAzimuthRad = .25f * kSerPi;
};
struct Fringed {
	simd_float3 stressFringeRgb{};
	float retardance550Rad = 0.f, fringeOrder550 = 0.f;
	// The same plate from no stress to 8 MPa, left to right.
	Picture byStress;
};

// --- Ripples -----------------------------------------------------------------------------------------

// A puddle shaken by sound: the engine test's 40 um capillary ripple at 440 Hz.
struct Ripple {
	float modalDisplacementM = 4.e-5f, modalFrequencyHz = 440.f, surfaceWaveSpeedMps = .35f, wavePhaseSec = 0.f;
	float baseRoughness = .25f;
};
struct Shimmered {
	simd_float3 perturbedNormal{};
	float normalTiltRad = 0.f, shimmerRoughnessDelta = 0.f, effectiveRoughness = 0.f;
};

// --- Corona ------------------------------------------------------------------------------------------

// Air between electrodes, at the engine test's field a quarter above breakdown.
struct Field {
	float electricFieldVm = 3.75e6f, breakdownFieldVm = 3.e6f, humidity01 = 0.f, fluorescenceQuantumYield = 0.f;
};
struct Discharged {
	simd_float3 coronaRgb{};
	float uvIrradiance = 0.f, coronaExcessRatio = 0.f;
};

const orra::bench::Bound optics{ []( orra::bench::Bindings& bind ) {
	const char* header = "OrraMetal/Engine/Shaders/Frontier/TbdrWaveCompactionSerAndCrossPhysicsOptics.hpp";
	const char* shared = "OrraMetal/Engine/Shaders/Frontier/TbdrWaveCompactionSerAndCrossPhysicsOptics.h";

	bind.at( header, "SIMD wave coherence before and after material compaction" )
		.also( shared )
		.config<Config>()
		.input<Screen>()
		.limit( "activeClassCount", 1, 16 )
		.limit( "widthPx", 1, 256 )
		.limit( "heightPx", 1, 256 )
		// By value, a call has its own engine to compact with, and its own scratch for the bijection count.
		.answer( []( const Screen& in, const Config& config ) {
			const std::vector<VisBufferSampleGpu> visibility = visibilityOf( in );
			const std::vector<WaveMaterialDescriptorGpu> materials = materialsOfTest();
			const CrossPhysicsOpticalInputGpu neutral[1] = { CrossPhysicsOpticCoupler::makeNeutralInput() };
			const CrossPhysicsBatchUniformsGpu none = config.makeCrossPhysicsUniforms( 1u, kCrossPhysNone );
			const WaveCompactionUniformsGpu u = uniformsOf( in, config );
			TbdrWaveCompactionSerCpuEngine engine;
			engine.prepare( config, in.widthPx, in.heightPx );
			engine.executeCompactedPipeline( u, visibility, materials, neutral, none, nullptr );
			engine.executeUnsortedReference( u, visibility, materials, neutral, none, nullptr );

			Compacted out;
			out.unsorted = computeUnsortedCoherence( visibility, in.activeClassCount, config.simdWaveWidth );
			out.compacted = computeCompactedCoherence( engine.compactedQueue(), in.activeClassCount, config.simdWaveWidth );
			out.bijection = verifyPixelBijection( engine.compactedQueue(), engine.visitCounts(), in.widthPx, in.heightPx,
												  engine.scratchSeen() );
			const WaveCompactionSummaryGpu& told = engine.summary();
			out.summary = { told.totalPixels,	  told.totalTiles,
							told.totalSimdWaves,  told.activeClassesUsed,
							told.tileImageblockBytes, told.maxClassWaveCount,
							{ std::begin( told.globalClassCounts ), std::end( told.globalClassCounts ) },
							{ std::begin( told.globalClassOffsets ), std::end( told.globalClassOffsets ) } };
			out.allocatedBytes = engine.allocatedBytes();
			for ( Picture* each : { &out.compactedShaded, &out.naiveShaded, &out.queueOrder } ) {
				each->width = std::min( in.widthPx, orra::bench::largestPicture );
				each->height = std::min( in.heightPx, orra::bench::largestPicture );
			}
			// Rows from the top, as a picture is kept; the screen's own rows are from the top as well.
			for ( uint32_t y = 0; y < out.compactedShaded.height; ++y )
				for ( uint32_t x = 0; x < out.compactedShaded.width; ++x ) {
					const size_t at = size_t( y ) * in.widthPx + x;
					out.compactedShaded.pixels.push_back( engine.compactedShaded()[at] );
					out.naiveShaded.pixels.push_back( engine.naiveShaded()[at] );
				}
			out.queueOrder.pixels.assign( size_t( out.queueOrder.width ) * out.queueOrder.height, simd_make_float4( 0.f, 0.f, 0.f, 1.f ) );
			out.queueOrder.ready = true;
			const auto queue = engine.compactedQueue();
			for ( size_t i = 0; i < queue.size(); ++i )
				if ( queue[i].pixelX < out.queueOrder.width && queue[i].pixelY < out.queueOrder.height ) {
					const float rank = float( i ) / float( std::max<size_t>( queue.size() - 1, 1 ) );
					out.queueOrder.pixels[size_t( queue[i].pixelY ) * out.queueOrder.width + queue[i].pixelX] =
						simd_make_float4( rank, rank, rank, 1.f );
				}
			return out;
		} )
		.sweep( "activeClassCount", 1, 16 );

	bind.at( header, "Thin-film temper colours of steel by peak temperature", "Temper colours" )
		.also( shared )
		.config<Config>()
		.input<Temper>()
		.limit( "peakTemperatureC", -50., 1000. )
		.limit( "thermalDwellSec", 0., 36000. )
		.limit( "existingOxideNm", 0., 500. )
		.limit( "viewCosTheta", .05, 1. )
		.answer( []( const Temper& in, const Config& config ) {
			CrossPhysicsOpticalInputGpu sample = CrossPhysicsOpticCoupler::makeNeutralInput();
			sample.peakTemperatureC = in.peakTemperatureC;
			sample.thermalDwellSec = in.thermalDwellSec;
			sample.existingOxideNm = in.existingOxideNm;
			sample.viewCosTheta = in.viewCosTheta;
			const CrossPhysicsOpticalOutputGpu told = coupled( sample, kCrossPhysThermalTemper, config );
			return Tempered{ told.temperReflectanceAndOxideNm.xyz, told.temperReflectanceAndOxideNm.w, told.diagnostics.w,
							 told.combinedTintAndRoughness.xyz,
							 strip( sample, kCrossPhysThermalTemper, config, 20.f, 700.f,
									[]( CrossPhysicsOpticalInputGpu& at, float value ) { at.peakTemperatureC = value; },
									[]( const CrossPhysicsOpticalOutputGpu& out ) { return out.temperReflectanceAndOxideNm.xyz; } ) };
		} )
		.sweep( "peakTemperatureC", 20., 700. );

	bind.at( header, "Photoelastic stress fringes between crossed polarisers", "Stress fringes" )
		.also( shared )
		.config<Config>()
		.input<Stress>()
		.limit( "principalStressDiffPa", 0., 1.e8 )
		.limit( "stressOpticCoeffPerPa", 0., 1.e-9 )
		.limit( "opticalPathThicknessM", 0., .1 )
		.limit( "polarizerAzimuthRad", -3.1416, 3.1416 )
		.answer( []( const Stress& in, const Config& config ) {
			CrossPhysicsOpticalInputGpu sample = CrossPhysicsOpticCoupler::makeNeutralInput();
			sample.principalStressDiffPa = in.principalStressDiffPa;
			sample.stressOpticCoeffPerPa = in.stressOpticCoeffPerPa;
			sample.opticalPathThicknessM = in.opticalPathThicknessM;
			sample.polarizerAzimuthRad = in.polarizerAzimuthRad;
			const CrossPhysicsOpticalOutputGpu told = coupled( sample, kCrossPhysPhotoelasticStress, config );
			return Fringed{ told.stressFringeRgbAndRetardance.xyz, told.stressFringeRgbAndRetardance.w, told.diagnostics.y,
							strip( sample, kCrossPhysPhotoelasticStress, config, 0.f, 8.e6f,
								   []( CrossPhysicsOpticalInputGpu& at, float value ) { at.principalStressDiffPa = value; },
								   []( const CrossPhysicsOpticalOutputGpu& out ) { return out.stressFringeRgbAndRetardance.xyz; } ) };
		} )
		.sweep( "principalStressDiffPa", 0., 8.e6 );

	bind.at( header, "Acoustic micro-ripple normal tilt and shimmer", "Ripples" )
		.also( shared )
		.config<Config>()
		.input<Ripple>()
		.limit( "modalDisplacementM", 0., 1.e-3 )
		.limit( "modalFrequencyHz", 0., 20000. )
		.limit( "surfaceWaveSpeedMps", .01, 6000. )
		.limit( "wavePhaseSec", 0., 100. )
		.limit( "baseRoughness", 0., 1. )
		.answer( []( const Ripple& in, const Config& config ) {
			CrossPhysicsOpticalInputGpu sample = CrossPhysicsOpticCoupler::makeNeutralInput();
			sample.modalDisplacementM = in.modalDisplacementM;
			sample.modalFrequencyHz = in.modalFrequencyHz;
			sample.surfaceWaveSpeedMps = in.surfaceWaveSpeedMps;
			sample.wavePhaseSec = in.wavePhaseSec;
			sample.worldPosAndRoughness.w = in.baseRoughness;
			const CrossPhysicsOpticalOutputGpu told = coupled( sample, kCrossPhysAcousticRipple, config );
			return Shimmered{ told.perturbedNormalAndShimmer.xyz, told.diagnostics.x, told.perturbedNormalAndShimmer.w,
							  told.combinedTintAndRoughness.w };
		} )
		.sweep( "modalDisplacementM", 0., 1.2e-4 );

	bind.at( header, "Corona discharge and fluorescence above the breakdown field", "Corona" )
		.also( shared )
		.config<Config>()
		.input<Field>()
		.limit( "electricFieldVm", 0., 2.e7 )
		.limit( "breakdownFieldVm", 1.e5, 1.e8 )
		.limit( "humidity01", 0., 1. )
		.limit( "fluorescenceQuantumYield", 0., 1. )
		.answer( []( const Field& in, const Config& config ) {
			CrossPhysicsOpticalInputGpu sample = CrossPhysicsOpticCoupler::makeNeutralInput();
			sample.electricFieldVm = in.electricFieldVm;
			sample.breakdownFieldVm = in.breakdownFieldVm;
			sample.humidity01 = in.humidity01;
			sample.fluorescenceQuantumYield = in.fluorescenceQuantumYield;
			const CrossPhysicsOpticalOutputGpu told = coupled( sample, kCrossPhysDielectricCorona, config );
			return Discharged{ told.coronaEmissionAndFluorescence.xyz, told.coronaEmissionAndFluorescence.w, told.diagnostics.z };
		} )
		.sweep( "electricFieldVm", 0., 6.e6 );
} };

} // namespace
