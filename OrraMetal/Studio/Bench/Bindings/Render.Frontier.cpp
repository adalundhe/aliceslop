// Render: a frame made larger, and a frame made up between two that were drawn.

#include "Studio/Bench/Bind.hpp"
#include "Engine/Render/Frontier/MetalFxUpscalingOpticalFlowAndUnifiedTlas.hpp"

using namespace engine::render::frontier;
using orra::bench::Picture;

namespace {

// --- Optical flow ---------------------------------------------------------------------------------------

// Two small frames of the smooth pattern of the engine's own test, the second moved by this much.
struct Shift {
	float shiftXPx = 3.35f, shiftYPx = -1.7f;
	uint32_t widthPx = 48, heightPx = 36;
};

struct Flow {
	// Where the middle of the frame came from, which is the shift the other way round.
	simd_float2 flowAtCentrePx{};
	float meanFlowMagPx = 0.f;
	uint32_t executedPyramidLevels = 0, validPixelCount = 0, clampedMotionCount = 0, disoccludedPixelCount = 0;
	// The frame that was drawn last, and the one the engine makes up after it.
	Picture current, extrapolated;
};

[[nodiscard]] simd_float4 patternAt( float x, float y ) {
	const float r = .42f + .2f * std::sin( .27f * x + .09f * y ) + .15f * std::cos( .19f * y - .13f * x ) + .05f * std::sin( .51f * x + .37f * y );
	const float g = .45f + .19f * std::cos( .23f * x - .16f * y ) + .16f * std::sin( .31f * y + .07f * x ) + .04f * std::cos( .43f * y - .29f * x );
	const float b = .36f + .17f * std::sin( .17f * ( x + y ) ) + .14f * std::cos( .29f * ( x - y ) ) + .04f * std::sin( .39f * x - .47f * y );
	return simd_make_float4( std::max( r, .02f ), std::max( g, .02f ), std::max( b, .02f ), 1.f );
}

[[nodiscard]] Picture pictureOf( const std::vector<simd_float4>& pixels, uint32_t width, uint32_t height ) {
	Picture out;
	out.width = width;
	out.height = height;
	out.pixels = pixels;
	return out;
}

// --- A frame made larger --------------------------------------------------------------------------------

// What is drawn is this many times smaller each way than what is shown.
struct Upscale {
	uint32_t outputWidthPx = 2560, outputHeightPx = 1440;
	float upscaleRatio = 2.f;
	uint32_t frameIndex = 1;
};

struct Plan {
	uint32_t inputWidthPx = 0, inputHeightPx = 0;
	float mipLodBias = 0.f;
	simd_float2 jitterPx{};
	uint32_t opticalFlowPyramidLevels = 0;
};

const orra::bench::Bound frontier{ []( orra::bench::Bindings& bind ) {
	const char* const header = "OrraMetal/Engine/Render/Frontier/MetalFxUpscalingOpticalFlowAndUnifiedTlas.hpp";

	bind.at( header, "Optical flow and frame extrapolation of a shifted frame" )
		.config<MetalFxUpscalingOpticalFlowAndUnifiedTlasConfig>()
		.input<Shift>()
		.limit( "shiftXPx", -32., 32. )
		.limit( "shiftYPx", -32., 32. )
		.limit( "widthPx", 16, 96 )
		.limit( "heightPx", 16, 96 )
		.answer( []( const MetalFxUpscalingOpticalFlowAndUnifiedTlasConfig& config, const Shift& in ) {
			const float nearCm = 2.f, farCm = 50000.f, wallCm = 500.f;
			const size_t count = size_t( in.widthPx ) * in.heightPx;
			std::vector<simd_float4> previous( count ), current( count );
			for ( uint32_t y = 0; y < in.heightPx; ++y )
				for ( uint32_t x = 0; x < in.widthPx; ++x ) {
					previous[size_t( y ) * in.widthPx + x] = patternAt( float( x ), float( y ) );
					current[size_t( y ) * in.widthPx + x] = patternAt( float( x ) - in.shiftXPx, float( y ) - in.shiftYPx );
				}
			// A flat wall five metres away in both frames, as the depth buffer writes it.
			const std::vector<float> depth( count, nearCm * ( farCm - wallCm ) / ( wallCm * ( farCm - nearCm ) ) );
			const OpticalFlowUniforms uniforms = config.makeOpticalFlowUniforms( in.widthPx, in.heightPx, in.widthPx, in.heightPx, 0u, nearCm, farCm );
			const optical_flow_ref::CpuOpticalFlowOutput flow = optical_flow_ref::computeOpticalFlowCpu( uniforms, previous, current );
			const optical_flow_ref::CpuFrameGenOutput made = optical_flow_ref::extrapolateFrameCpu( uniforms, previous, current, depth, depth, flow.flowRgba );
			Flow out;
			if ( flow.flowRgba.size() == count )
				out.flowAtCentrePx = flow.flowRgba[size_t( in.heightPx / 2 ) * in.widthPx + in.widthPx / 2].xy;
			out.meanFlowMagPx = flow.meanFlowMagPx();
			out.executedPyramidLevels = flow.executedPyramidLevels;
			out.validPixelCount = flow.stats.validPixelCount;
			out.clampedMotionCount = flow.stats.clampedMotionCount;
			out.disoccludedPixelCount = made.stats.disoccludedPixelCount;
			out.current = pictureOf( current, in.widthPx, in.heightPx );
			out.extrapolated = pictureOf( made.syntheticRgba, in.widthPx, in.heightPx );
			return out;
		} )
		// The flow follows the shift until about half the frame has gone out of it, and then finds the wrong match.
		.sweep( "shiftXPx", -32., 32. );

	bind.at( header, "Upscale ratio bounds, MIP bias and jitter", "Upscale" )
		.config<MetalFxUpscalingOpticalFlowAndUnifiedTlasConfig>()
		.input<Upscale>()
		.limit( "outputWidthPx", 64, 7680 )
		.limit( "outputHeightPx", 64, 4320 )
		.limit( "upscaleRatio", .5, 6. )
		.limit( "frameIndex", 0, 64 )
		.answer( []( const MetalFxUpscalingOpticalFlowAndUnifiedTlasConfig& config, const Upscale& in ) {
			Plan out;
			out.inputWidthPx = uint32_t( std::lround( float( in.outputWidthPx ) / in.upscaleRatio ) );
			out.inputHeightPx = uint32_t( std::lround( float( in.outputHeightPx ) / in.upscaleRatio ) );
			MetalFxAndFrameGenPipeline pipeline;
			std::string problem;
			if ( !pipeline.initialize( config, out.inputWidthPx, out.inputHeightPx, in.outputWidthPx, in.outputHeightPx, &problem ) )
				throw std::runtime_error( problem );
			out.mipLodBias = pipeline.currentMipLodBias();
			out.jitterPx = pipeline.jitterPxForFrame( in.frameIndex );
			out.opticalFlowPyramidLevels = MetalFxUpscalingOpticalFlowAndUnifiedTlasConfig::computeOpticalFlowPyramidLevelCount(
				out.inputWidthPx, out.inputHeightPx, config.opticalFlowPyramidLevels );
			return out;
		} )
		.sweep( "upscaleRatio", 1., 4. );
} };

} // namespace
