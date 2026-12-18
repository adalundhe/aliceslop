// Color: from the light of a scene to what a display is sent.

#include "Studio/Bench/Bind.hpp"
#include "Engine/Color/ColorManagement.hpp"
#include "Engine/Color/HdrDisplayAndGrading.hpp"

using namespace engine::color;

namespace {

// A colour no display can show: the neon amber of the engine's own gamut test, in ACEScg.
struct Swatch {
	simd_float3 rgb{ 1.f, .35f, -.25f };
	ColorSpaceId from = kColorSpaceAcesCg_Ap1, to = kColorSpaceRec709_sRgb;
	// How bright a white of 1 is, which is what JzCzhz is worked out at.
	float whiteNits = 100.f;
};

struct Converted {
	// In ACEScg, before and after the gamut is compressed, and what the inverse makes of that.
	simd_float3 acesCg{}, compressed{}, restored{};
	// The compressed colour in the space asked for.
	simd_float3 converted{};
	// What is seen of it: lightness, chroma and hue.
	simd_float3 oklch{}, jzczhz{};
};

// A pair of Sharma, Wu and Dalal's published ones, in CIE L*a*b*. Their difference is 27.1492.
struct Pair {
	simd_float3 labA{ 50.f, 2.5f, 0.f }, labB{ 73.f, 25.f, -18.f };
};

struct Difference {
	double deltaE2000 = 0.;
	// The same as the GPU works it out, in single precision.
	float deltaE2000Single = 0.f;
};

// One colour of a scene and the display it is graded for.
struct Scene {
	simd_float3 sceneRgb{ .9f, .18f, .09f };
	ColorSpaceId workingSpace = kColorSpaceAcesCg_Ap1;
	DisplayTargetId display = kDisplayAppleXdrEdr;
	ToneMapperId toneMapper = kToneMapperAces2_0;
	float edrHeadroom = 8.f;
};

struct Graded {
	// What the display is sent: linear light for an EDR screen, and a code value for the others.
	simd_float3 displayValue{};
	float targetPeakNits = 0.f;
	bool outOfGamut = false;
};

[[nodiscard]] HdrGradingUniforms uniformsOf( const HdrDisplayAndGradingConfig& config, const Scene& in ) {
	return buildHdrGradingUniforms( config, ColorManagementConfig{}, 1u, 1u, in.workingSpace, in.display, in.toneMapper,
									in.edrHeadroom, nullptr );
}

// Every hue from left to right, and from six stops over middle grey at the top to six under it.
struct Chart {
	DisplayTargetId display = kDisplaySrgbIec;
	ToneMapperId toneMapper = kToneMapperAces2_0;
	float edrHeadroom = 1.f, chroma = .18f;
	float topEv = 6.f, bottomEv = -6.f;
};

struct Charted {
	orra::bench::Picture chart;
	float targetPeakNits = 0.f;
	// How many of its pixels the display could not show before they were clamped.
	uint32_t outOfGamutPixels = 0, pixels = 0;
};

// A look, baked into a lattice of this many places a side: a tone mapper after a CDL.
struct Lattice {
	uint32_t dim = 17;
	ToneMapperId toneMapper = kToneMapperAgX;
	simd_float3 from{ .1f, .16f, .34f }, to{ .95f, .7f, .3f };
};

struct Baked {
	// Along the way from one colour to the other: the look itself, and what comes out of the lattice. Green.
	std::vector<float> look, lattice;
	uint32_t entries = 0;
	uint64_t gpuBufferBytes = 0;
	simd_float3 outMin{}, outRange{};
};

const orra::bench::Bound grading{ []( orra::bench::Bindings& bind ) {
	bind.at( "OrraMetal/Engine/Color/ColorManagement.hpp", "Gamut conversion and ACES reference gamut compression" )
		.config<ColorManagementConfig>()
		.input<Swatch>()
		.limit( "rgb", -1., 2. )
		.limit( "whiteNits", 1., 10000. )
		.make( []( const ColorManagementConfig& config ) {
			ColorManagementTable table;
			table.rebuild( config );
			return table;
		} )
		.answer( []( const ColorManagementTable& table, const ColorManagementConfig& config, const Swatch& in ) {
			Converted out;
			const AcesRgcParams gamut = config.toRgcParams();
			out.acesCg = table.convert( in.rgb, in.from, kColorSpaceAcesCg_Ap1 );
			out.compressed = acesRgcForward( out.acesCg, gamut );
			out.restored = acesRgcInverse( out.compressed, gamut );
			out.converted = table.convert( out.compressed, kColorSpaceAcesCg_Ap1, in.to );
			// By way of sRGB, whose white is the D65 that both of these are made for.
			const simd_float3 srgb = table.convert( out.compressed, kColorSpaceAcesCg_Ap1, kColorSpaceRec709_sRgb );
			out.oklch = oklabToOklch( linearSrgbToOklab( srgb ) );
			out.jzczhz = jzAzBzToJzCzhz( table.xyzD65NitsToJzAzBzConfigured(
				table.convert( srgb, kColorSpaceRec709_sRgb, kColorSpaceCieXyz ) * in.whiteNits ) );
			return out;
		} )
		.sweep( "rgb.z", -.6, 1. );

	bind.at( "OrraMetal/Engine/Color/ColorManagement.hpp", "CIEDE2000 colour difference of two Lab swatches", "Delta E" )
		.config<ColorManagementConfig>()
		.input<Pair>()
		.limit( "labA", -100., 100. )
		.limit( "labB", -100., 100. )
		.answer( []( const Pair& in, const ColorManagementConfig& config ) {
			return Difference{ cieDeltaE2000Double( { in.labA.x, in.labA.y, in.labA.z }, { in.labB.x, in.labB.y, in.labB.z },
													config.deltaE2000KL, config.deltaE2000KC, config.deltaE2000KH ),
							   cieDeltaE2000( in.labA, in.labB, config.deltaE2000KL, config.deltaE2000KC, config.deltaE2000KH ) };
		} )
		.sweep( "labB.y", -80., 80. );

	bind.at( "OrraMetal/Engine/Color/HdrDisplayAndGrading.hpp", "Tone curve, grade and display encoding by target" )
		.config<HdrDisplayAndGradingConfig>()
		.input<Scene>()
		.limit( "sceneRgb", 0., 16. )
		.limit( "edrHeadroom", 1., 16. )
		.limit( "config.exposure_ev", -10., 10. )
		.answer( []( const HdrDisplayAndGradingConfig& config, const Scene& in ) {
			const HdrGradingUniforms uniforms = uniformsOf( config, in );
			Graded out;
			out.displayValue = evalFullMasteringPipelineWithOog( in.sceneRgb, uniforms, nullptr, out.outOfGamut );
			out.targetPeakNits = uniforms.displayNits.y;
			return out;
		} )
		.sweep( "config.exposure_ev", -8., 8. );

	bind.at( "OrraMetal/Engine/Color/HdrDisplayAndGrading.hpp", "Hue and exposure chart through a tone mapper", "Chart" )
		.config<HdrDisplayAndGradingConfig>()
		.input<Chart>()
		.limit( "edrHeadroom", 1., 16. )
		.limit( "chroma", 0., .32 )
		.limit( "topEv", 0., 10. )
		.limit( "bottomEv", -10., 0. )
		.answer( []( const HdrDisplayAndGradingConfig& config, const Chart& in ) {
			Scene scene;
			scene.workingSpace = kColorSpaceRec709_sRgb;
			scene.display = in.display;
			scene.toneMapper = in.toneMapper;
			scene.edrHeadroom = in.edrHeadroom;
			Charted out;
			out.chart.width = 96;
			out.chart.height = 48;
			// An EDR screen takes light that adds up, and the others take a code made for them.
			out.chart.ready = in.display != kDisplayAppleXdrEdr;
			out.pixels = out.chart.width * out.chart.height;
			out.chart.pixels.reserve( out.pixels );
			for ( uint32_t y = 0; y < out.chart.height; ++y ) {
				HdrDisplayAndGradingConfig exposed = config;
				exposed.exposureEv += std::lerp( in.topEv, in.bottomEv, float( y ) / float( out.chart.height - 1 ) );
				const HdrGradingUniforms uniforms = uniformsOf( exposed, scene );
				out.targetPeakNits = uniforms.displayNits.y;
				for ( uint32_t x = 0; x < out.chart.width; ++x ) {
					const float hue = kColorTwoPi * float( x ) / float( out.chart.width );
					// Oklab's lightness of middle grey is .5627.
					const simd_float3 light = oklabToLinearSrgb( oklchToOklab( makeColorF3( .5627f, in.chroma, hue ) ) );
					bool beyond = false;
					out.chart.pixels.push_back( simd_make_float4( evalFullMasteringPipelineWithOog( light, uniforms, nullptr, beyond ), 1.f ) );
					out.outOfGamutPixels += beyond;
				}
			}
			return out;
		} )
		.sweep( "config.exposure_ev", -8., 8. );

	bind.at( "OrraMetal/Engine/Color/HdrDisplayAndGrading.hpp", "Cube LUT baking and tetrahedral interpolation", "Cube LUT" )
		.config<HdrDisplayAndGradingConfig>()
		.input<Lattice>()
		.limit( "dim", 2, 33 )
		.limit( "from", 0., 1. )
		.limit( "to", 0., 1. )
		.answer( []( const HdrDisplayAndGradingConfig& config, const Lattice& in ) {
			Scene scene;
			scene.workingSpace = kColorSpaceRec709_sRgb;
			scene.display = kDisplaySrgbIec;
			scene.toneMapper = in.toneMapper;
			const HdrGradingUniforms uniforms = uniformsOf( config, scene );
			const auto look = [&]( ColorF3 rgb ) { return evalFullMasteringPipeline( rgb, uniforms, nullptr ); };
			AdobeCubeLut3D lut;
			std::string problem;
			if ( !parseAdobeCubeLut3D( generateAdobeCubeLut3DText( in.dim, "Look", look ), lut, &problem, config.maxCubeLutDim ) )
				throw std::runtime_error( problem );
			Baked out;
			for ( uint32_t i = 0; i < 129; ++i ) {
				const simd_float3 at = simd_mix( in.from, in.to, simd_float3( float( i ) / 128.f ) );
				out.look.push_back( look( at ).y );
				out.lattice.push_back( lut.sampleCpuTetrahedral( at ).y );
			}
			out.entries = uint32_t( lut.packedEntries.size() );
			out.gpuBufferBytes = lut.gpuBufferBytes();
			out.outMin = lut.outMin;
			out.outRange = lut.outRange;
			return out;
		} )
		.line( "look", "share", 0., 1. )
		.line( "lattice", "share", 0., 1. )
		.sweep( "dim", 2, 33 );
} };

} // namespace
