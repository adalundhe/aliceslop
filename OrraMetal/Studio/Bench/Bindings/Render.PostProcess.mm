// Render: from the light of a scene to what the display is sent. How bright it is taken to be, what blooms,
// and what the tone curve makes of it.

#include "Studio/Bench/Gpu.hpp"
#include "Engine/Render/PostProcess/PostProcess.hpp"

using namespace engine::render::post;
using orra::bench::Gpu;
using orra::bench::Picture;

namespace {

[[nodiscard]] id<MTLTexture> textureOf( Gpu& gpu, MTLPixelFormat format, uint32_t wide, uint32_t high ) {
	MTLTextureDescriptor* plain = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:format width:wide height:high mipmapped:NO];
	plain.usage = MTLTextureUsageShaderRead;
	plain.storageMode = MTLStorageModeShared;
	id<MTLTexture> made = [gpu.device() newTextureWithDescriptor:plain];
	if ( made == nil )
		throw std::runtime_error( "There is no room on the GPU for the scene" );
	return made;
}

void fill( id<MTLTexture> texture, const std::vector<simd_float3>& pixels ) {
	std::vector<__fp16> halves;
	halves.reserve( pixels.size() * 4 );
	for ( const simd_float3 pixel : pixels ) {
		halves.push_back( __fp16( pixel.x ) );
		halves.push_back( __fp16( pixel.y ) );
		halves.push_back( __fp16( pixel.z ) );
		halves.push_back( __fp16( 1.f ) );
	}
	[texture replaceRegion:MTLRegionMake2D( 0, 0, texture.width, texture.height ) mipmapLevel:0 withBytes:halves.data() bytesPerRow:texture.width * 8];
}

[[nodiscard]] PostProcessPipeline pipelineOf( Gpu& gpu, const PostProcessConfig& config, uint32_t wide, uint32_t high ) {
	PostProcessPipeline made;
	std::string problem;
	if ( !made.initialize( gpu.device(), gpu.library( "OrraMetal/Engine/Render/PostProcess/PostProcess.metal" ), wide, high, config, &problem ) )
		throw std::runtime_error( problem );
	return made;
}

// --- A chart through the composite ------------------------------------------------------------------------

inline constexpr uint32_t wide = 160, high = 90;
// Where the chart's cards are read: middle grey, a white card, the lamp, and the dark beside the lamp.
inline constexpr uint32_t cardsRow = 75, greyAt = 26, whiteAt = 80, lampAt = 133, haloAt = 142;

// A grey ramp of sixteen stops over six saturated colours, and under them a grey card, a white one and a lamp
// in the dark. Scene light, where a white card in the sun is 1.
struct Chart {
	float patchRadiance = 4.f, lampRadiance = 600.f;
};

struct Grade {
	// How much the scene is brightened before the tone curve, in stops. Nothing is read from the histogram.
	float exposureEv = 0.f;
	float bloomThreshold = 1.f, bloomSoftKnee = .5f, bloomFilterRadius = 1.25f;
};

struct Charted {
	PostProcessPipeline pipeline;
	id<MTLTexture> hdr = nil, depth = nil;
};

struct Displayed {
	// What the display is sent, as light: of middle grey, of the white card and of the lamp.
	simd_float3 midGreyRgb{}, whiteRgb{}, lampRgb{};
	// In the dark beside the lamp, where only its bloom reaches.
	simd_float3 haloRgb{};
	Picture display;
};

// --- The eye ---------------------------------------------------------------------------------------------

inline constexpr uint32_t eyeSide = 64;

// A room with a window in it. Scene luminance, in the units the histogram is given.
struct Room {
	float sceneLuminance = .05f;
	float windowShare01 = .08f, windowLuminance = 40.f;
};

struct Adapting {
	PostProcessPipeline pipeline;
	id<MTLTexture> hdr = nil;
};

struct Adapted {
	float adaptedLum = 0.f, ev100 = 0.f, exposureScale = 0.f, avgLog2Lum = 0.f;
	uint32_t totalPixels = 0, nonZeroPixels = 0;
};

const orra::bench::Bound postProcess{ []( orra::bench::Bindings& bind ) {
	const char* const header = "OrraMetal/Engine/Render/PostProcess/PostProcess.hpp";

	bind.at( header, "Tone mapping, bloom and display gamut of a chart" )
		.config<PostProcessConfig>()
		.input<Chart>()
		.input<Grade>()
		.limit( "patchRadiance", 0., 64. )
		.limit( "lampRadiance", 0., 60000. )
		.limit( "exposureEv", -10., 10. )
		.limit( "bloomThreshold", 0., 16. )
		.limit( "bloomSoftKnee", 0., 1. )
		.limit( "bloomFilterRadius", .25, 4. )
		.make( []( Gpu& gpu, const PostProcessConfig& config, const Chart& in ) {
			Charted made{ pipelineOf( gpu, config, wide, high ), textureOf( gpu, MTLPixelFormatRGBA16Float, wide, high ),
						  textureOf( gpu, MTLPixelFormatR32Float, wide, high ) };
			static constexpr simd_float3 hues[6] = { { 1.f, 0.f, 0.f }, { 1.f, 1.f, 0.f }, { 0.f, 1.f, 0.f },
													 { 0.f, 1.f, 1.f }, { 0.f, 0.f, 1.f }, { 1.f, 0.f, 1.f } };
			std::vector<simd_float3> pixels( size_t( wide ) * high );
			for ( uint32_t i = 0; i < wide * high; ++i ) {
				const uint32_t x = i % wide, y = i / wide;
				if ( y < 40 ) {
					const float stops = 16.f * ( float( x ) + .5f ) / float( wide ) - 8.f;
					pixels[i] = simd_make_float3( .18f, .18f, .18f ) * std::exp2( stops );
				} else if ( y < 60 ) {
					pixels[i] = hues[std::min( x * 6 / wide, 5u )] * in.patchRadiance;
				} else if ( x < wide / 3 ) {
					pixels[i] = simd_make_float3( .18f, .18f, .18f );
				} else if ( x < 2 * wide / 3 ) {
					pixels[i] = simd_make_float3( 1.f, 1.f, 1.f );
				} else {
					const bool lamp = x + 1 >= lampAt && x <= lampAt + 2 && y + 1 >= cardsRow && y <= cardsRow + 2;
					pixels[i] = lamp ? simd_make_float3( in.lampRadiance, in.lampRadiance, in.lampRadiance ) : simd_make_float3( 0.f, 0.f, 0.f );
				}
			}
			fill( made.hdr, pixels );
			// Everything at the distance the lens is focused on.
			const std::vector<float> depth( size_t( wide ) * high, .005f );
			[made.depth replaceRegion:MTLRegionMake2D( 0, 0, wide, high ) mipmapLevel:0 withBytes:depth.data() bytesPerRow:wide * 4];
			return made;
		} )
		.answer( []( Gpu& gpu, Charted chart, const Grade& in ) {
			PostCompositeUniforms uniforms = chart.pipeline.makeCompositeUniforms();
			uniforms.exposureOverride = std::exp2( in.exposureEv );
			gpu.run( [&]( id<MTLCommandBuffer> commands ) {
				chart.pipeline.encodeBloom( commands, chart.hdr, in.bloomThreshold, in.bloomSoftKnee, in.bloomFilterRadius );
				chart.pipeline.encodeComposite( commands, uniforms, chart.hdr, chart.depth );
			} );
			Displayed out;
			out.display = gpu.picture( chart.pipeline.displayOutputTexture() );
			const auto at = [&]( uint32_t x ) { return out.display.pixels[size_t( cardsRow ) * wide + x].xyz; };
			out.midGreyRgb = at( greyAt );
			out.whiteRgb = at( whiteAt );
			out.lampRgb = at( lampAt );
			out.haloRgb = at( haloAt );
			return out;
		} )
		.sweep( "exposureEv", -8., 8. );

	bind.at( header, "Histogram auto-exposure and eye adaptation after a light change", "Auto exposure" )
		.config<PostProcessConfig>()
		.input<Room>()
		.limit( "sceneLuminance", 0., 100000. )
		.limit( "windowShare01", 0., 1. )
		.limit( "windowLuminance", 0., 100000. )
		.make( []( Gpu& gpu, const PostProcessConfig& config ) {
			return Adapting{ pipelineOf( gpu, config, eyeSide, eyeSide ), textureOf( gpu, MTLPixelFormatRGBA16Float, eyeSide, eyeSide ) };
		} )
		.step( []( Gpu& gpu, Adapting& eye, const Room& in, float dt ) {
			// The window is a band down the right of the picture.
			const uint32_t window = uint32_t( std::lround( std::clamp( in.windowShare01, 0.f, 1.f ) * float( eyeSide ) ) );
			std::vector<simd_float3> pixels( size_t( eyeSide ) * eyeSide );
			for ( uint32_t i = 0; i < eyeSide * eyeSide; ++i ) {
				const float luminance = i % eyeSide >= eyeSide - window ? in.windowLuminance : in.sceneLuminance;
				pixels[i] = simd_make_float3( luminance, luminance, luminance );
			}
			fill( eye.hdr, pixels );
			const ExposureUniforms uniforms = eye.pipeline.makeExposureUniforms( dt, false );
			gpu.run( [&]( id<MTLCommandBuffer> commands ) { eye.pipeline.encodeAutoExposure( commands, eye.hdr, uniforms ); } );
			const ExposureState state = eye.pipeline.readExposureState();
			return Adapted{ state.adaptedLum, state.ev100, state.exposureScale, state.avgLog2Lum, state.totalPixels, state.nonZeroPixels };
		} )
		.answer( "histogram", []( const Adapting& eye ) { return eye.pipeline.readHistogram(); } )
		.line( "histogram", "bin", 0., 255. )
		.over( "sceneLuminance", { { 0., .05 }, { 1.5, .05 }, { 1.5, 20. }, { 5., 20. }, { 5., .05 } } )
		.during( 8., 20. );
} };

} // namespace
