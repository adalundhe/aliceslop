// Render: a bolt of lightning that branches and fades, as the engine builds it and as its kernels draw it.

#include "Studio/Bench/Gpu.hpp"
#include "Engine/Render/VFX/VolumetricBeamsAndFluidDecals.hpp"

using namespace engine::render::vfx;
using orra::bench::Gpu;
using orra::bench::Picture;

namespace {

inline constexpr uint32_t side = 96;

// The bolt of the engine's own test, struck across the view four and a half metres ahead of the camera.
struct Bolt {
	simd_float3 startPosM{ -1.6f, 4.5f, -.4f }, endPosM{ 1.6f, 4.5f, .4f };
	simd_float3 colorHdr{ .55f, .8f, 1.f };
	float baseRadiusM = .045f, baseIntensity = 15.f, lifetimeSec = .4f;
	uint32_t seed = 2026;
	// How bright the picture is made.
	float exposure = .15f;
};

// The system that keeps the bolt, the kernels that draw it at the size of the picture, and what they drew last.
struct Storm {
	VolumetricBeamsAndFluidDecalsSystem system;
	VolumetricBeamsAndFluidDecalsGpu renderer;
	std::vector<simd_float4> light;
};

// The camera of the engine's own test, at the origin and looking along y.
[[nodiscard]] VfxCameraParams cameraOf() {
	VfxCameraParams camera;
	camera.positionM = simd_make_float3( 0.f, 0.f, 0.f );
	camera.tanHalfFovY = .55f;
	camera.aspectRatio = 1.f;
	return camera;
}

// One straight piece of the bolt. Generation 0 is the leader from end to end, and each fork is one more.
struct Segment {
	simd_float3 startPosM{}, endPosM{};
	float radiusM = 0.f, intensity = 0.f, ageNorm = 0.f;
	uint32_t generation = 0;
};

struct Arc {
	// Of the first piece of the leader and of the first fork, as they fade.
	float leaderIntensity = 0.f, forkIntensity = 0.f;
	uint32_t segmentCount = 0;
	std::vector<Segment> segments;
	// The view from the camera, as the kernels draw the plasma: light that adds up.
	Picture glow;
};

const orra::bench::Bound beams{ []( orra::bench::Bindings& bind ) {
	bind.at( "OrraMetal/Engine/Render/VFX/VolumetricBeamsAndFluidDecals.hpp", "Branched fractal lightning and its fading forks" )
		.config<VolumetricBeamsAndFluidDecalsConfig>()
		.input<Bolt>()
		.limit( "colorHdr", 0., 4. )
		.limit( "baseRadiusM", .001, .5 )
		.limit( "baseIntensity", 0., 100. )
		.limit( "lifetimeSec", .02, 3. )
		.limit( "exposure", 0., 10. )
		.make( []( Gpu& gpu, const VolumetricBeamsAndFluidDecalsConfig& config, const Bolt& in ) {
			// A screen of the picture's size, with everything else as the config has it.
			VolumetricBeamsAndFluidDecalsConfig small = config;
			small.screenWidth = small.screenHeight = side;
			auto made = std::make_unique<Storm>();
			made->system.initialize( small );
			std::string problem;
			if ( !made->renderer.initialize( gpu.device(), gpu.library( "OrraMetal/Engine/Render/VFX/VolumetricBeamsAndFluidDecals.metal" ),
											 small, &problem ) )
				throw std::runtime_error( problem.empty() ? "The kernels were not made: is the config's enabled false?" : problem );
			BranchedLightningDesc bolt;
			bolt.startPosM = in.startPosM;
			bolt.endPosM = in.endPosM;
			bolt.colorHdr = in.colorHdr;
			bolt.baseRadiusM = in.baseRadiusM;
			bolt.baseIntensity = in.baseIntensity;
			bolt.lifetimeSec = in.lifetimeSec;
			bolt.seed = in.seed;
			if ( made->system.spawnBranchedLightning( bolt ) == 0u )
				throw std::runtime_error( "No bolt was struck: the config leaves no room for lightning" );
			return made;
		} )
		.step( []( Gpu& gpu, Storm& storm, float dt ) {
			storm.system.step( dt );
			storm.renderer.uploadFromSystem( storm.system );
			const VfxFrameUniforms uniforms = storm.system.makeFrameUniforms( cameraOf(), side, side, kVfxFrameFlagWriteLinearReadback );
			std::string problem;
			bool drawn = false;
			gpu.run( [&]( id<MTLCommandBuffer> commands ) { drawn = storm.renderer.encodeBeamsAndLightning( commands, uniforms, &problem ); } );
			if ( !drawn )
				throw std::runtime_error( problem.empty() ? "The kernels drew nothing" : problem );
			const std::span<const simd_float4> light = storm.renderer.beamHdrReadback();
			storm.light.assign( light.begin(), light.end() );
		} )
		.answer( []( const Storm& storm, const Bolt& in ) {
			Arc out;
			const std::span<const LightningSegmentGpu> segments = storm.system.lightningSegments();
			out.segmentCount = uint32_t( segments.size() );
			for ( const LightningSegmentGpu& piece : segments ) {
				out.segments.push_back( { piece.startPosAndRadius.xyz, piece.endPosAndIntensity.xyz, piece.startPosAndRadius.w,
										  piece.endPosAndIntensity.w, piece.colorAndAgeNorm.w, piece.generation } );
				if ( piece.generation == 0u && out.leaderIntensity == 0.f )
					out.leaderIntensity = piece.endPosAndIntensity.w;
				if ( piece.generation > 0u && out.forkIntensity == 0.f )
					out.forkIntensity = piece.endPosAndIntensity.w;
			}
			out.glow.width = out.glow.height = side;
			for ( const simd_float4 pixel : storm.light )
				out.glow.pixels.push_back( simd_make_float4( pixel.xyz * in.exposure, 1.f ) );
			return out;
		} )
		.during( .5, 60. );
} };

} // namespace
