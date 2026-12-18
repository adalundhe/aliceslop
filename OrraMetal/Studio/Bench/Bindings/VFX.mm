// VFX: sparks, trails and marks, simulated on the GPU by the engine's own kernels.

#include "Studio/Bench/Gpu.hpp"
#include "Engine/Camera/CameraDirector.hpp"
#include "Engine/VFX/GpuVfx.hpp"

using namespace engine::vfx;
using orra::bench::Gpu;
using orra::bench::Picture;

namespace {

// --- Particles ----------------------------------------------------------------------------------------

// A fountain of sparks over a floor. The floor is the depth of a camera that looks straight down on it from six
// metres, which is what the particles collide with.
struct Fountain {
	// How many are spawned in every step.
	uint32_t spawnCount = 2;
	float originHeightCm = 30.f, spawnRadiusCm = 6.f;
	float launchSpeedCmPerSec = 420.f, speedSpreadCmPerSec = 110.f;
	float lifetimeSec = 1.6f, drag = .25f, curlStrength = 80.f, restitution = .55f;
	float gravityCmPerSec2 = -980.f, windCmPerSec2 = 15.f;
	bool depthCollide = true;
	uint32_t seed = 1001;
};

inline constexpr uint32_t depthSide = 64, listed = 256;
inline constexpr simd_float3 above{ 0.f, 0.f, 600.f };

struct Sparks {
	GpuVfxPipeline pipeline;
	engine::camera::CameraPose camera;
	id<MTLTexture> floorDepth = nil;
	id<MTLBuffer> readback = nil;
	uint32_t frame = 0;
	float timeSec = 0.f;
};

struct Spark {
	simd_float3 posCm{};
	float ageSec = 0.f;
	simd_float3 velCmPerSec{};
};

// --- Ribbons ------------------------------------------------------------------------------------------

// The tip of a blade that swings round and rises, as in the engine's own test, and the trail it leaves.
struct Trail {
	// How many spine points the ring keeps before the oldest is written over.
	uint32_t capacity = 48;
	float halfWidthCm = 6.f, swingRadiusCm = 60.f, swingRadPerSec = 7.2f, riseCmPerSec = 120.f;
	float velocityStretchScale = .001f;
};

struct Swing {
	GpuVfxPipeline pipeline;
	DynamicRibbonTrailRing ring;
	float timeSec = 0.f;
};

struct Ring {
	uint32_t count = 0, head = 0, capacity = 0, outputVertexCount = 0;
};

// One corner of the quads the kernel makes of the spine.
struct Corner {
	simd_float3 posCm{};
	float u = 0.f, v = 0.f, alpha = 0.f;
};

// --- Decals -------------------------------------------------------------------------------------------

// A mark on a grey wall four metres in front of the camera, as in the engine's own test and twice as large.
struct Mark {
	DecalStyle style = kDecalStyleScorch;
	simd_float3 fullExtentsCm{ 180.f, 180.f, 30.f };
	simd_float3 albedo{ .08f, .02f, .02f };
	float opacity = .95f, wetnessBoost = .6f;
	// How far the wall is turned away from the way the decal is thrown.
	float surfaceTiltDeg = 0.f;
	// Which of the wall's materials it may mark. The wall is material 0.
	uint32_t materialMask = 0xFFFFFFFFu;
};

inline constexpr uint32_t wallSide = 128;

struct Wall {
	GpuVfxPipeline pipeline;
	id<MTLTexture> depth = nil, albedoIn = nil, normalIn = nil, wetIn = nil, albedoOut = nil, normalOut = nil, wetOut = nil;
	simd_float4x4 viewProj{};
	float nearCm = 0.f, farCm = 0.f;
};

struct Marked {
	// At the middle of the mark: what the wall has become there. It was 0.5 grey, 0.7 rough and dry.
	simd_float3 albedo{};
	float roughness = 0.f, wetness = 0.f;
	Picture wall;
};

[[nodiscard]] GpuVfxPipeline pipelineOf( Gpu& gpu, const GpuVfxConfig& config ) {
	GpuVfxPipeline made;
	std::string problem;
	if ( !made.initialize( gpu.device(), gpu.library( "OrraMetal/Engine/VFX/GpuVfx.metal" ), config, &problem ) )
		throw std::runtime_error( problem );
	return made;
}

[[nodiscard]] id<MTLTexture> textureOf( Gpu& gpu, MTLPixelFormat format, uint32_t side, bool written, const std::vector<float>* values ) {
	MTLTextureDescriptor* plain = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:format width:side height:side mipmapped:NO];
	plain.storageMode = MTLStorageModeShared;
	plain.usage = MTLTextureUsageShaderRead | ( written ? MTLTextureUsageShaderWrite : 0 );
	id<MTLTexture> made = [gpu.device() newTextureWithDescriptor:plain];
	if ( made == nil )
		throw std::runtime_error( "There is no room on the GPU for the wall" );
	if ( values )
		[made replaceRegion:MTLRegionMake2D( 0, 0, side, side )
				mipmapLevel:0
				  withBytes:values->data()
				bytesPerRow:values->size() / side * sizeof( float )];
	return made;
}

const orra::bench::Bound vfx{ []( orra::bench::Bindings& bind ) {
	const char* const header = "OrraMetal/Engine/VFX/GpuVfx.hpp";

	bind.at( header, "Particle emission, curl noise, depth collision and compaction" )
		.also( "OrraMetal/Engine/Camera/CameraDirector.hpp" )
		.config<GpuVfxConfig>()
		.input<Fountain>()
		.limit( "spawnCount", 0, 4096 )
		.limit( "originHeightCm", 1., 400. )
		.limit( "spawnRadiusCm", 0., 100. )
		.limit( "launchSpeedCmPerSec", 0., 1500. )
		.limit( "speedSpreadCmPerSec", 0., 600. )
		.limit( "lifetimeSec", .05, 10. )
		.limit( "drag", 0., 8. )
		.limit( "curlStrength", 0., 2000. )
		.limit( "restitution", 0., 1. )
		.limit( "gravityCmPerSec2", -3000., 0. )
		.limit( "windCmPerSec2", -1000., 1000. )
		.make( []( Gpu& gpu, const GpuVfxConfig& config ) {
			Sparks made{ pipelineOf( gpu, config ), engine::camera::CameraPose::lookAt( above, simd_float3{ 0.f, 0.f, 0.f } ) };
			// The floor is as deep as the camera is high, everywhere.
			const simd_float4 floor = simd_mul( made.camera.viewProjMatrix( 1.f ), simd_make_float4( 0.f, 0.f, 0.f, 1.f ) );
			const std::vector<float> depth( depthSide * depthSide, floor.z / floor.w );
			made.floorDepth = textureOf( gpu, MTLPixelFormatR32Float, depthSide, false, &depth );
			made.readback = [gpu.device() newBufferWithLength:listed * sizeof( GpuParticle ) options:MTLResourceStorageModeShared];
			if ( made.readback == nil )
				throw std::runtime_error( "There is no room on the GPU to read the particles back" );
			return made;
		} )
		.step( []( Gpu& gpu, Sparks& sparks, const Fountain& in, float dt ) {
			const simd_float4x4 viewProj = sparks.camera.viewProjMatrix( 1.f );
			VfxSimUniforms uniforms{};
			uniforms.viewProj = viewProj;
			uniforms.invViewProj = simd_inverse( viewProj );
			uniforms.gravityWindDt = simd_make_float4( in.windCmPerSec2, 0.f, in.gravityCmPerSec2, dt );
			uniforms.curlParams = simd_make_float4( .012f, 1.5f, sparks.timeSec, sparks.camera.lens.nearPlaneCm );
			uniforms.viewportDepth = simd_make_float4( float( depthSide ), float( depthSide ), sparks.camera.lens.farPlaneCm, 40.f );
			uniforms.cameraPosPad = simd_make_float4( above, 0.f );
			uniforms.depthCollideEnable = in.depthCollide;
			uniforms.frameIndex = sparks.frame;
			GpuParticleEmitter emitter{};
			emitter.originRadiusCm = simd_make_float4( 0.f, 0.f, in.originHeightCm, in.spawnRadiusCm );
			emitter.baseVelSpread = simd_make_float4( 0.f, 0.f, in.launchSpeedCmPerSec, in.speedSpreadCmPerSec );
			emitter.colorSize = simd_make_float4( 1.f, .7f, .3f, 2.5f );
			emitter.lifeDragCurlRest = simd_make_float4( in.lifetimeSec, in.drag, in.curlStrength, in.restitution );
			emitter.spawnCount = in.spawnCount;
			emitter.seed = in.seed;
			emitter.flags = kVfxParticleVelocityStretch | ( in.depthCollide ? uint32_t( kVfxParticleDepthCollide ) : 0u );
			gpu.run( [&]( id<MTLCommandBuffer> commands ) {
				sparks.pipeline.encodeParticleStep( commands, uniforms, std::span( &emitter, 1 ), sparks.floorDepth );
				// The first of the particles that are left, which is all of them while one group of threads holds them.
				id<MTLBlitCommandEncoder> copy = [commands blitCommandEncoder];
				[copy copyFromBuffer:sparks.pipeline.activeParticleBuffer()
						sourceOffset:0
							toBuffer:sparks.readback
				   destinationOffset:0
								size:std::min( listed, sparks.pipeline.maxParticles() ) * sizeof( GpuParticle )];
				[copy endEncoding];
			} );
			++sparks.frame;
			sparks.timeSec += dt;
			return sparks.pipeline.readStats();
		} )
		.answer( "particles", []( const Sparks& sparks ) {
			const GpuParticle* particles = static_cast<const GpuParticle*>( sparks.readback.contents );
			std::vector<Spark> out;
			for ( uint32_t i = 0; i < std::min( sparks.pipeline.readStats().aliveCount, listed ); ++i )
				out.push_back( { particles[i].posAge.xyz, particles[i].posAge.w, particles[i].velLife.xyz } );
			return out;
		} )
		.over( "spawnCount", { { 0., 2. }, { 2.4, 0. } } )
		.during( 3., 60. );

	bind.at( header, "Ribbon trail ring and Catmull-Rom quad expansion", "Ribbon" )
		.config<GpuVfxConfig>()
		.input<Trail>()
		.limit( "capacity", 2, 256 )
		.limit( "halfWidthCm", .1, 50. )
		.limit( "swingRadiusCm", 1., 300. )
		.limit( "swingRadPerSec", -30., 30. )
		.limit( "riseCmPerSec", -300., 300. )
		.limit( "velocityStretchScale", 0., 1. )
		.make( []( Gpu& gpu, const GpuVfxConfig& config, const Trail& in ) {
			return Swing{ pipelineOf( gpu, config ), DynamicRibbonTrailRing( in.capacity ) };
		} )
		.step( []( Gpu& gpu, Swing& swing, const Trail& in, float dt ) {
			const float angle = in.swingRadPerSec * swing.timeSec;
			swing.ring.pushPoint( simd_make_float3( 220.f + in.swingRadiusCm * std::cos( angle ), in.swingRadiusCm * std::sin( angle ),
													140.f + in.riseCmPerSec * swing.timeSec ),
								  in.halfWidthCm, simd_make_float4( .9f, .95f, 1.f, 1.f ),
								  simd_make_float3( -in.swingRadiusCm * in.swingRadPerSec * std::sin( angle ),
													in.swingRadiusCm * in.swingRadPerSec * std::cos( angle ), in.riseCmPerSec ) );
			swing.ring.updateAges();
			gpu.run( [&]( id<MTLCommandBuffer> commands ) {
				swing.pipeline.encodeBuildRibbon( commands, swing.ring, simd_float3{ 0.f, 0.f, 150.f }, in.velocityStretchScale );
			} );
			swing.timeSec += dt;
			return Ring{ swing.ring.count(), swing.ring.head(), swing.ring.capacity(), swing.ring.outputVertexCount() };
		} )
		.answer( "vertices", []( const Swing& swing ) {
			std::vector<Corner> out;
			// The kernel is given no more of the spine than the config has room for.
			const uint32_t points = std::min( swing.ring.count(), swing.pipeline.maxRibbonPoints() );
			if ( points < 2 )
				return out;
			const RibbonVertex* vertices = static_cast<const RibbonVertex*>( swing.pipeline.ribbonVertexBuffer().contents );
			for ( uint32_t i = 0; i < ( points - 1 ) * 6; ++i )
				out.push_back( { vertices[i].posU.xyz, vertices[i].posU.w, vertices[i].tangentV.w, vertices[i].colorAlpha.w } );
			return out;
		} )
		.during( 2., 60. );

	bind.at( header, "Deferred projected decal over a G-buffer", "Decal" )
		.also( "OrraMetal/Engine/Camera/CameraDirector.hpp" )
		.config<GpuVfxConfig>()
		.input<Mark>()
		.limit( "fullExtentsCm", 1., 400. )
		.limit( "albedo", 0., 1. )
		.limit( "opacity", 0., 1. )
		.limit( "wetnessBoost", 0., 1. )
		.limit( "surfaceTiltDeg", 0., 89. )
		.make( []( Gpu& gpu, const GpuVfxConfig& config ) {
			Wall made{ pipelineOf( gpu, config ) };
			const engine::camera::CameraPose camera =
				engine::camera::CameraPose::lookAt( simd_float3{ 0.f, 0.f, 150.f }, simd_float3{ 400.f, 0.f, 150.f } );
			made.viewProj = camera.viewProjMatrix( 1.f );
			made.nearCm = camera.lens.nearPlaneCm;
			made.farCm = camera.lens.farPlaneCm;
			// A wall across the way is as deep everywhere as it is far.
			const simd_float4 middle = simd_mul( made.viewProj, simd_make_float4( 400.f, 0.f, 150.f, 1.f ) );
			const size_t texels = size_t( wallSide ) * wallSide;
			const std::vector<float> depth( texels, middle.z / middle.w );
			std::vector<float> albedo( texels * 4 ), normal( texels * 4 ), wet( texels * 4 );
			for ( size_t i = 0; i < texels; ++i ) {
				// Grey, of material 0; facing the camera, and 0.7 rough; dry.
				const float grey[] = { .5f, .5f, .5f, 0.f }, facing[] = { -1.f, 0.f, 0.f, .7f }, dry[] = { 0.f, 0.f, 0.f, 1.f };
				std::copy_n( grey, 4, &albedo[i * 4] );
				std::copy_n( facing, 4, &normal[i * 4] );
				std::copy_n( dry, 4, &wet[i * 4] );
			}
			made.depth = textureOf( gpu, MTLPixelFormatR32Float, wallSide, false, &depth );
			made.albedoIn = textureOf( gpu, MTLPixelFormatRGBA32Float, wallSide, false, &albedo );
			made.normalIn = textureOf( gpu, MTLPixelFormatRGBA32Float, wallSide, false, &normal );
			made.wetIn = textureOf( gpu, MTLPixelFormatRGBA32Float, wallSide, false, &wet );
			made.albedoOut = textureOf( gpu, MTLPixelFormatRGBA32Float, wallSide, true, nullptr );
			made.normalOut = textureOf( gpu, MTLPixelFormatRGBA32Float, wallSide, true, nullptr );
			made.wetOut = textureOf( gpu, MTLPixelFormatRGBA32Float, wallSide, true, nullptr );
			return made;
		} )
		.answer( []( Gpu& gpu, Wall wall, const Mark& in ) {
			const float tilt = in.surfaceTiltDeg * float( M_PI ) / 180.f;
			const ProjectedDecal decal =
				wall.pipeline.makeDecal( simd_float3{ 400.f, 0.f, 150.f }, simd_make_float3( -std::cos( tilt ), std::sin( tilt ), 0.f ),
										 simd_float3{ 0.f, 1.f, 0.f }, in.fullExtentsCm, simd_make_float4( in.albedo, in.opacity ), in.style,
										 in.wetnessBoost, in.materialMask );
			DecalUniforms uniforms{};
			uniforms.invViewProj = simd_inverse( wall.viewProj );
			uniforms.viewProj = wall.viewProj;
			uniforms.viewportNearFar = simd_make_float4( float( wallSide ), float( wallSide ), wall.nearCm, wall.farCm );
			uniforms.width = uniforms.height = wallSide;
			gpu.run( [&]( id<MTLCommandBuffer> commands ) {
				wall.pipeline.encodeDeferredDecals( commands, uniforms, std::span( &decal, 1 ), wall.depth, wall.albedoIn, wall.normalIn,
													wall.wetIn, wall.albedoOut, wall.normalOut, wall.wetOut );
			} );
			Marked out;
			out.wall = gpu.picture( wall.albedoOut );
			const size_t middle = size_t( wallSide / 2 ) * wallSide + wallSide / 2;
			out.albedo = out.wall.pixels[middle].xyz;
			out.roughness = gpu.picture( wall.normalOut ).pixels[middle].w;
			out.wetness = gpu.picture( wall.wetOut ).pixels[middle].x;
			for ( simd_float4& pixel : out.wall.pixels )
				pixel.w = 1.f;
			return out;
		} )
		.sweep( "surfaceTiltDeg", 0., 89. );
} };

} // namespace
