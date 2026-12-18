// Render: light as a wave. Sparkle from flakes smaller than a pixel, glare that a polarizer takes away, and a
// picture shaded coarsely where nobody could see the difference.

#include "Studio/Bench/Gpu.hpp"
#include "Engine/Render/WaveOptics/GlintPolarizedVrs.hpp"

using namespace engine::render::wave_optics;
using orra::bench::Gpu;
using orra::bench::Picture;

namespace {

[[nodiscard]] float radians( float degrees ) { return degrees * kWoDegToRad; }

[[nodiscard]] GlintPolarizedVrsEngine engineOf( Gpu& gpu, GlintPolarizedVrsConfig config, uint32_t glintSamples ) {
	// The traced reflections are not asked for here, and are given the least room the loader allows.
	config.rtWidth = config.rtHeight = 32;
	GlintPolarizedVrsEngine made;
	std::string problem;
	if ( !made.initialize( gpu.device(), gpu.library( "OrraMetal/Engine/Render/WaveOptics/GlintPolarizedVrs.metal" ), config,
						   glintSamples, &problem ) )
		throw std::runtime_error( problem );
	return made;
}

// A screen no larger than a binding's few pixels need, with everything else as the config has it.
[[nodiscard]] GlintPolarizedVrsConfig small( GlintPolarizedVrsConfig config ) {
	config.screenWidth = config.screenHeight = 64;
	return config;
}

// --- Glints -------------------------------------------------------------------------------------------

inline constexpr uint32_t patchSide = 128;

// A patch of metallic paint under one light, as in the engine's own test.
struct Flakes {
	// How wide a pixel is on the surface. The flakes are config.glint_density_per_uv to a unit of it.
	float footprintUv = .004f;
	float roughness = .26f, microRoughness = .04f, metallic01 = 1.f;
	// How far the eye and the light stand off the normal, on either side of it.
	float viewDeg = 15.f, lightDeg = 12.f;
	// How much of the surface is pictured, and how bright.
	float patchUv = .25f, exposure = .008f;
};

struct Sparkle {
	// At the middle of the patch: the density of flakes that face halfway, and the light they send on.
	float dGlint = 0.f, dGgx = 0.f, specGlintNdotL = 0.f, specGgxNdotL = 0.f;
	Picture patch;
};

// --- Polarization -------------------------------------------------------------------------------------

// A puddle on stone under a bright sky, seen from a camera whose polarizer is the config's.
struct Puddle {
	float incidenceDeg = 53.1f;
	// How far the camera is turned about the way it looks, which turns the glare against its polarizer.
	float cameraRollDeg = 0.f;
	float glareRadiance = 25.f;
	simd_float3 substrateRgb{ .42f, .34f, .25f };
	// The sky, by how far from the sun it is looked at.
	float skyAngleFromSunDeg = 90.f;
	simd_float3 skyRgb{ 1.2f, 1.8f, 3.2f };
};

struct Polarized {
	// Of the water alone, for light that swings across the plane of incidence and in it.
	float fresnelRs = 0.f, fresnelRp = 0.f;
	// The puddle before the polarizer, and its glare and its stone before and after.
	float dop01 = 0.f, psiRad = 0.f, preSpecLum = 0.f, postSpecLum = 0.f, postDiffLum = 0.f;
	simd_float3 filteredRgb{};
	float skyDop01 = 0.f, skyPsiRad = 0.f;
	simd_float3 skyFilteredRgb{};
};

// --- Shading rate -------------------------------------------------------------------------------------

// A portrait with the lens of the engine's own test: ground that runs from close at the bottom of the picture to
// far at the top, and somebody standing on it in the middle.
struct Portrait {
	float subjectDepthCm = 250.f, backgroundDepthCm = 1200.f, foregroundDepthCm = 135.f;
	// How far the subject moves across the picture in a frame.
	float subjectMotionPx = 0.f;
};

struct Rates {
	// The blur circle of the subject and of each end of the ground, on a screen as high as the config's.
	float subjectCocPx = 0.f, backgroundCocPx = 0.f, foregroundCocPx = 0.f;
	VrsRateMapReport report{};
	uint32_t tilesX = 0, tilesY = 0;
	// A tile to a pixel: white is shaded at every pixel, grey at every second and dark at every fourth.
	Picture tiles;
};

const orra::bench::Bound waveOptics{ []( orra::bench::Bindings& bind ) {
	const char* const header = "OrraMetal/Engine/Render/WaveOptics/GlintPolarizedVrs.hpp";

	bind.at( header, "Micro-facet glint sparkle against smooth GGX" )
		.config<GlintPolarizedVrsConfig>()
		.input<Flakes>()
		.limit( "footprintUv", .0005, 2. )
		.limit( "roughness", .02, 1. )
		.limit( "microRoughness", .002, .5 )
		.limit( "metallic01", 0., 1. )
		.limit( "viewDeg", 0., 85. )
		.limit( "lightDeg", 0., 85. )
		.limit( "patchUv", .01, 8. )
		.limit( "exposure", 0., 1. )
		.make( []( Gpu& gpu, const GlintPolarizedVrsConfig& config ) { return engineOf( gpu, small( config ), patchSide * patchSide + 1 ); } )
		.answer( []( Gpu& gpu, GlintPolarizedVrsEngine engine, const Flakes& in ) {
			const simd_float3 view{ std::sin( radians( in.viewDeg ) ), 0.f, std::cos( radians( in.viewDeg ) ) };
			const simd_float3 light{ -std::sin( radians( in.lightDeg ) ), 0.f, std::cos( radians( in.lightDeg ) ) };
			std::vector<GlintEvalInput> inputs( patchSide * patchSide + 1 );
			for ( uint32_t i = 0; i < inputs.size(); ++i ) {
				const bool middle = i == patchSide * patchSide;
				const float u = middle ? .5f : ( float( i % patchSide ) + .5f ) / float( patchSide );
				const float v = middle ? .5f : ( float( i / patchSide ) + .5f ) / float( patchSide );
				inputs[i].uvAndFootprint = simd_make_float4( u * in.patchUv, v * in.patchUv, in.footprintUv, in.roughness );
				inputs[i].viewTangent = simd_make_float4( view, in.microRoughness );
				inputs[i].lightTangent = simd_make_float4( light, in.metallic01 );
			}
			const uint32_t count = engine.uploadGlintInputs( inputs );
			gpu.run( [&]( id<MTLCommandBuffer> commands ) { engine.encodeGlintEval( commands, count ); } );
			const std::span<const GlintEvalOutput> outputs = engine.glintOutputs( count );
			const simd_float4 read = outputs[patchSide * patchSide].ndfAndBrdf;
			Sparkle out{ read.x, read.y, read.z, read.w, {} };
			out.patch.width = out.patch.height = patchSide;
			for ( uint32_t i = 0; i < patchSide * patchSide; ++i ) {
				const float bright = outputs[i].ndfAndBrdf.x * in.exposure;
				out.patch.pixels.push_back( simd_make_float4( bright, bright, bright, 1.f ) );
			}
			return out;
		} )
		.sweep( "footprintUv", .001, .2 );

	bind.at( header, "Brewster polarization and polarizer glare cancellation", "Polarizer" )
		.config<GlintPolarizedVrsConfig>()
		.input<Puddle>()
		.limit( "incidenceDeg", 0., 89.9 )
		.limit( "cameraRollDeg", -180., 180. )
		.limit( "glareRadiance", 0., 1000. )
		.limit( "substrateRgb", 0., 4. )
		.limit( "skyAngleFromSunDeg", 0., 180. )
		.limit( "skyRgb", 0., 16. )
		.make( []( Gpu& gpu, const GlintPolarizedVrsConfig& config ) { return engineOf( gpu, small( config ), 64u ); } )
		.answer( []( Gpu& gpu, GlintPolarizedVrsEngine engine, const GlintPolarizedVrsConfig& config, const Puddle& in ) {
			// The camera looks along x and down at the street, so that the glare swings along its right hand.
			const float sine = std::sin( radians( in.incidenceDeg ) ), cosine = std::cos( radians( in.incidenceDeg ) );
			const simd_float3 up{ 0.f, 0.f, 1.f }, sun{ 0.f, 0.f, 1.f }, level{ 0.f, 1.f, 0.f }, tilted{ cosine, 0.f, sine };
			const float roll = radians( in.cameraRollDeg ), fromSun = radians( in.skyAngleFromSunDeg );
			const simd_float3 right = level * std::cos( roll ) + tilted * std::sin( roll );
			const simd_float3 above = tilted * std::cos( roll ) - level * std::sin( roll );
			std::array<PolarizedSurfaceInput, 2> pixels{};
			pixels[0].incidentDirCos = simd_make_float4( -sine, 0.f, cosine, cosine );
			pixels[0].normalAndIor = simd_make_float4( up, config.waterIor );
			pixels[0].specRadianceFlag = simd_make_float4( in.glareRadiance, in.glareRadiance, in.glareRadiance, 0.f );
			pixels[0].diffRadiancePad = simd_make_float4( in.substrateRgb, 1.f );
			pixels[1].incidentDirCos = simd_make_float4( -std::sin( fromSun ), 0.f, -std::cos( fromSun ), 0.f );
			pixels[1].normalAndIor = simd_make_float4( up, 1.f );
			pixels[1].specRadianceFlag = simd_make_float4( in.skyRgb, 1.f );
			pixels[1].diffRadiancePad = simd_make_float4( 0.f, 0.f, 0.f, 1.f );
			engine.uploadPolarizedInputs( pixels );
			gpu.run( [&]( id<MTLCommandBuffer> commands ) {
				engine.encodePolarizedPass( commands, 2u, 1u, config.polarizerEnabled, config.polarizerAngleDeg, right, above, sun,
											true );
			} );
			const std::span<const PolarizedPixelResult> results = engine.polarizedResults( 2u );
			const simd_float2 fresnel = woFresnelDielectricSp( cosine, 1.f, config.waterIor );
			return Polarized{ fresnel.x,
							  fresnel.y,
							  results[0].filteredRgbDoP.w,
							  results[0].preSpecDiffPsi.w,
							  results[0].preSpecDiffPsi.x,
							  results[0].preSpecDiffPsi.y,
							  results[0].preSpecDiffPsi.z,
							  results[0].filteredRgbDoP.xyz,
							  results[1].filteredRgbDoP.w,
							  results[1].preSpecDiffPsi.w,
							  results[1].filteredRgbDoP.xyz };
		} )
		.sweep( "incidenceDeg", 0., 89. );

	bind.at( header, "Shading rate by defocus and motion", "VRS" )
		.config<GlintPolarizedVrsConfig>()
		.input<Portrait>()
		.limit( "subjectDepthCm", 20., 5000. )
		.limit( "backgroundDepthCm", 20., 50000. )
		.limit( "foregroundDepthCm", 20., 5000. )
		.limit( "subjectMotionPx", 0., 64. )
		.make( []( Gpu& gpu, const GlintPolarizedVrsConfig& config ) { return engineOf( gpu, config, 64u ); } )
		.answer( []( Gpu& gpu, GlintPolarizedVrsEngine engine, const GlintPolarizedVrsConfig& config, const Portrait& in ) {
			const uint32_t wide = config.screenWidth, high = config.screenHeight;
			std::vector<simd_float4> depthMotion;
			depthMotion.reserve( size_t( wide ) * high );
			const simd_float4 subject = simd_make_float4( in.subjectDepthCm, in.subjectMotionPx, 0.f, 1.f );
			const uint32_t left = wide * 7 / 20, across = wide * 6 / 20;
			for ( uint32_t y = 0; y < high; ++y ) {
				const simd_float4 ground =
					simd_make_float4( std::lerp( in.backgroundDepthCm, in.foregroundDepthCm, ( float( y ) + .5f ) / float( high ) ), 0.f, 0.f, 1.f );
				const bool body = y * 20 >= high * 5 && y * 20 < high * 17;
				depthMotion.insert( depthMotion.end(), left, ground );
				depthMotion.insert( depthMotion.end(), across, body ? subject : ground );
				depthMotion.insert( depthMotion.end(), wide - left - across, ground );
			}
			engine.uploadVrsDepthMotion( depthMotion );
			gpu.run( [&]( id<MTLCommandBuffer> commands ) { engine.encodeVrsClassify( commands ); } );
			const auto blur = [&]( float depthCm ) {
				return woComputeCoCPixels( depthCm, config.lensFocalLengthMm, config.lensFStop, config.lensFocusDistanceCm,
										   config.lensSensorHeightMm, float( high ) );
			};
			Rates out{ blur( in.subjectDepthCm ), blur( in.backgroundDepthCm ), blur( in.foregroundDepthCm ),
					   engine.buildMetalRasterizationRateMap(), engine.tilesX(), engine.tilesY(), {} };
			out.tiles.width = out.tilesX;
			out.tiles.height = out.tilesY;
			out.tiles.ready = true;
			for ( const uint8_t rate : engine.vrsTileRatesSpan() ) {
				const float shade = rate == kWoVrsRate1x1 ? 1.f : rate == kWoVrsRate2x2 ? .5f : .15f;
				out.tiles.pixels.push_back( simd_make_float4( shade, shade, shade, 1.f ) );
			}
			return out;
		} )
		.sweep( "subjectDepthCm", 100., 1000. );
} };

} // namespace
