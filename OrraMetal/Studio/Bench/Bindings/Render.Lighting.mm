// Render: light from the sky, made on the GPU by the engine's own kernels.

#include "Studio/Bench/Gpu.hpp"
#include "Engine/Render/Lighting/PhysicalSkyAtmosphere.hpp"

using namespace engine::render::lighting;
using orra::bench::Gpu;
using orra::bench::Picture;

namespace {

// How bright the picture is made, for each candela per square metre of the sky. Twilight wants about twenty times
// more than the golden hour, and moonlight thousands of times more.
struct View {
	float exposure = 1.5e-4f;
};

// The light on the ground, and the sky over it: all the way round from left to right, and from overhead down.
struct Sky {
	float directSunLux = 0.f, diffuseSkyLux = 0.f, directMoonLux = 0.f, totalHorizontalLux = 0.f;
	Picture skyView;
};

const orra::bench::Bound lighting{ []( orra::bench::Bindings& bind ) {
	bind.at( "OrraMetal/Engine/Render/Lighting/PhysicalSkyAtmosphere.hpp", "Sky-view LUT and ground illuminance" )
		.config<PhysicalSkyAtmosphereConfig>()
		.input<SkyAtmosphereState>( [] {
			// The golden hour of the engine's own test.
			SkyAtmosphereState start;
			start.sunElevationDeg = 6.f;
			start.ozoneMultiplier = start.mieTurbidity = 1.f;
			return start;
		}() )
		.input<View>()
		.limit( "sunElevationDeg", -30., 90. )
		.limit( "exposure", 0., 100. )
		.limit( "overcastCoverage", 0., 1. )
		.make( []( Gpu& gpu, const PhysicalSkyAtmosphereConfig& config ) {
			PhysicalSkyAtmosphereEngine made;
			std::string problem;
			if ( !made.initialize( gpu.device(),
								   gpu.library( "OrraMetal/Engine/Render/Lighting/PhysicalSkyAtmosphere.metal" ), config, 0u,
								   &problem ) )
				throw std::runtime_error( problem );
			return made;
		} )
		// By value, a call has its own copy, and may do with it what the engine's method needs.
		.answer( []( Gpu& gpu, PhysicalSkyAtmosphereEngine engine, const SkyAtmosphereState& state, const View& view ) {
			gpu.run( [&]( id<MTLCommandBuffer> commands ) { engine.encodeUpdate( commands, state ); } );
			const simd_float4 lux = engine.iblShData().groundLuxSummary;
			// The LUT keeps radiance divided by a range of the engine's own for the hour (64 by day, 2 in twilight, less
			// at night), which its readers multiply back in. So does the picture: it is radiance at any hour.
			// The LUT's first row looks straight down and its last straight up (skyDirFromViewUv), and a picture is
			// read from the top, so the rows are turned over. Its fourth channel is the mean transmittance, not cover.
			Picture sky = gpu.picture( engine.skyViewLut(), view.exposure * engine.lastUniforms().auroraAndNight.w );
			for ( uint32_t row = 0; row < sky.height / 2; ++row )
				std::swap_ranges( sky.pixels.begin() + row * sky.width, sky.pixels.begin() + ( row + 1 ) * sky.width,
								  sky.pixels.begin() + ( sky.height - 1 - row ) * sky.width );
			for ( simd_float4& pixel : sky.pixels )
				pixel.w = 1.f;
			return Sky{ lux.x, lux.y, lux.z, lux.w, std::move( sky ) };
		} )
		.sweep( "sunElevationDeg", -12., 80. );
} };

} // namespace
