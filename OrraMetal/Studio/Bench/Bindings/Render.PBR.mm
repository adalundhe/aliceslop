// Render: many lights on one surface. What the surface sends back of each, how each falls off, and which of
// them reach which part of the view.

#include "Studio/Bench/Gpu.hpp"
#include "Engine/Camera/CameraDirector.hpp"
#include "Engine/Render/PBR/ClusteredPBR.hpp"

using namespace engine::render::pbr;
using orra::bench::Gpu;
using orra::bench::Picture;

namespace {

[[nodiscard]] float radians( float degrees ) { return degrees * float( M_PI ) / 180.f; }

// The lacquered, slightly metallic surface of the engine's own test.
struct Surface {
	simd_float3 baseColor{ .72f, .54f, .36f };
	float metallic = .35f, roughness = .42f;
	float clearcoat = .3f, clearcoatRoughness = .18f, sheen = .25f;
};

// The eye and one light, each by its angle off the normal, on either side of it. The light starts fifteen degrees
// off the mirror direction, where the highlight first grows with roughness and then spreads thin.
struct Lamp {
	float viewAngleDeg = 30.f, lightAngleDeg = 45.f;
	// How much a sphere light widens the highlight: its radius over twice its distance.
	float areaAlphaBoost = 0.f;
};

struct Reflected {
	// The BRDF times the cosine of the light's angle.
	simd_float3 brdfCosRgb{};
	// All that a white surface of this metalness and roughness sends back, seen from this angle: 1 at most.
	float hemisphereReflectance = 0.f;
	// The green of the BRDF with the light at every angle, from the eye's side at -89° to 89°.
	std::vector<float> lobe;
};

struct Reach {
	float distCm = 200.f, radiusCm = 800.f;
};

// Point lights strewn through a hall ahead of the camera, as in the engine's own test of 512 lights.
struct Hall {
	uint32_t lightCount = 512;
	float lightRadiusCm = 220.f;
	float hallLengthCm = 2800.f, hallWidthCm = 1800.f, hallHeightCm = 340.f;
};

struct Clustered {
	uint32_t totalAssignedIndices = 0, maxLightsInAnyCluster = 0, nonEmptyClusters = 0, overflowCount = 0;
	// What the config leaves room for.
	uint32_t activeLightCount = 0, maxLightIndices = 0;
};

// One light before a wall, seen square on.
struct Wall {
	ClusterLightType light = kClusterLightSpot;
	float lightDistanceCm = 160.f, lightOffAxisCm = 60.f, lightHeightCm = 60.f;
	float intensityCandela = 15.f, radiusCm = 900.f;
	float innerConeDeg = 20.f, outerConeDeg = 40.f, sphereRadiusCm = 25.f;
	float exposure = 1.f;
};

struct Shaded {
	// At the middle of the wall: what the GPU shaded.
	simd_float3 shadedRgb{};
	// The two factors of the engine's reference for the same place, whose product times the candela it should be.
	simd_float3 referenceBrdfCosRgb{};
	float referenceAttenuationPerM2 = 0.f;
	ClusteredPbrStats clusters{};
	Picture wall;
};

inline constexpr uint32_t wide = 160, high = 90;
inline constexpr float wallXCm = 400.f;

struct Lit {
	ClusteredPbrPipeline pipeline;
	engine::camera::CameraPose camera;
	id<MTLTexture> depth = nil, albedoMetal = nil, normalRough = nil, coatSheen = nil, hdr = nil;
};

[[nodiscard]] engine::camera::CameraPose cameraOf( const ClusteredPbrConfig& config ) {
	engine::camera::CameraLens lens;
	lens.focalLengthMm = 35.f;
	lens.nearPlaneCm = config.nearPlaneCm;
	lens.farPlaneCm = config.farPlaneCm;
	return engine::camera::CameraPose::lookAt( simd_make_float3( 0.f, 0.f, 150.f ), simd_make_float3( wallXCm, 0.f, 150.f ), lens );
}

[[nodiscard]] ClusteredPbrPipeline pipelineOf( Gpu& gpu, const ClusteredPbrConfig& config ) {
	ClusteredPbrPipeline made;
	std::string problem;
	if ( !made.initialize( gpu.device(), gpu.library( "OrraMetal/Engine/Render/PBR/ClusteredPBR.metal" ), config, &problem ) )
		throw std::runtime_error( problem );
	return made;
}

[[nodiscard]] id<MTLTexture> textureOf( Gpu& gpu, MTLPixelFormat format, MTLTextureUsage usage, const void* bytes, size_t bytesPerPixel ) {
	MTLTextureDescriptor* plain = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:format width:wide height:high mipmapped:NO];
	plain.usage = usage;
	plain.storageMode = MTLStorageModeShared;
	id<MTLTexture> made = [gpu.device() newTextureWithDescriptor:plain];
	if ( made == nil )
		throw std::runtime_error( "There is no room on the GPU for the wall" );
	if ( bytes != nullptr )
		[made replaceRegion:MTLRegionMake2D( 0, 0, wide, high ) mipmapLevel:0 withBytes:bytes bytesPerRow:wide * bytesPerPixel];
	return made;
}

[[nodiscard]] id<MTLTexture> filled( Gpu& gpu, simd_float4 value ) {
	std::vector<__fp16> halves;
	halves.reserve( size_t( wide ) * high * 4 );
	for ( uint32_t i = 0; i < wide * high; ++i )
		for ( int part = 0; part < 4; ++part )
			halves.push_back( __fp16( value[part] ) );
	return textureOf( gpu, MTLPixelFormatRGBA16Float, MTLTextureUsageShaderRead, halves.data(), 8 );
}

const orra::bench::Bound clusteredPbr{ []( orra::bench::Bindings& bind ) {
	const char* const header = "OrraMetal/Engine/Render/PBR/ClusteredPBR.hpp";

	bind.at( header, "Multiscattering GGX, Burley diffuse, clearcoat and sheen BRDF" )
		.input<Surface>()
		.input<Lamp>()
		.limit( "baseColor", 0., 1. )
		.limit( "metallic", 0., 1. )
		.limit( "roughness", 0., 1. )
		.limit( "clearcoat", 0., 1. )
		.limit( "clearcoatRoughness", 0., 1. )
		.limit( "sheen", 0., 1. )
		.limit( "viewAngleDeg", 0., 87. )
		.limit( "lightAngleDeg", -89., 89. )
		.limit( "areaAlphaBoost", 0., 1. )
		.answer( []( const Surface& in, const Lamp& lamp ) {
			const auto away = []( float degrees ) { return simd_make_float3( -std::sin( radians( degrees ) ), 0.f, std::cos( radians( degrees ) ) ); };
			const simd_float3 up{ 0.f, 0.f, 1.f }, eye = away( -lamp.viewAngleDeg );
			const auto brdf = [&]( float lightAngleDeg ) {
				return pbr_ref::evaluateBrdf( in.baseColor, in.metallic, in.roughness, in.clearcoat, in.clearcoatRoughness, in.sheen, up, eye,
											  away( lightAngleDeg ), lamp.areaAlphaBoost );
			};
			Reflected out{ brdf( lamp.lightAngleDeg ),
						   pbr_ref::integrateHemisphereReflectance( in.metallic, in.roughness, std::cos( radians( lamp.viewAngleDeg ) ), 256u ), {} };
			for ( int degrees = -89; degrees <= 89; ++degrees )
				out.lobe.push_back( brdf( float( degrees ) ).y );
			return out;
		} )
		.line( "lobe", "lightAngleDeg", -89., 89. )
		.sweep( "roughness", 0.02, 1. );

	bind.at( header, "Inverse-square falloff windowed to a light's radius", "Attenuation" )
		.input<Reach>()
		.limit( "distCm", 0., 5000. )
		.limit( "radiusCm", 1., 5000. )
		.answer( "attenuationPerM2", []( const Reach& in ) { return pbr_ref::evaluatePhysicalAttenuation( in.distCm, in.radiusCm ); } )
		.sweep( "distCm", 10., 900. );

	bind.at( header, "Froxel light clustering, assignment counts and overflow", "Clusters" )
		.config<ClusteredPbrConfig>()
		.input<Hall>()
		.limit( "lightCount", 1, 1024 )
		.limit( "lightRadiusCm", 5., 3000. )
		.limit( "hallLengthCm", 100., 20000. )
		.limit( "hallWidthCm", 100., 10000. )
		.limit( "hallHeightCm", 50., 2000. )
		.make( []( Gpu& gpu, const ClusteredPbrConfig& config ) { return pipelineOf( gpu, config ); } )
		.answer( []( Gpu& gpu, ClusteredPbrPipeline pipeline, const ClusteredPbrConfig& config, const Hall& in ) {
			std::vector<ClusterLight> lights;
			lights.reserve( in.lightCount );
			for ( uint32_t i = 0; i < in.lightCount; ++i ) {
				const float at = float( i );
				lights.push_back( makePointLight( simd_make_float3( 120.f + std::fmod( at * 37.3f, in.hallLengthCm ),
																	 std::fmod( at * 113.7f, in.hallWidthCm ) - .5f * in.hallWidthCm,
																	 30.f + std::fmod( at * 59.1f, in.hallHeightCm ) ),
												  in.lightRadiusCm, simd_make_float3( 1.f, 1.f, 1.f ), 6.f ) );
			}
			const uint32_t count = pipeline.uploadLights( lights );
			const engine::camera::CameraPose camera = cameraOf( config );
			const ClusteredPbrUniforms uniforms = pipeline.makeUniforms( camera.viewMatrix(), camera.reversedZProjMatrix( float( wide ) / float( high ) ),
																		  camera.positionCm, wide, high, count );
			gpu.run( [&]( id<MTLCommandBuffer> commands ) { pipeline.encodeBuildAndCull( commands, uniforms, true ); } );
			const ClusteredPbrStats stats = pipeline.readStats();
			return Clustered{ stats.totalAssignedIndices, stats.maxLightsInAnyCluster, stats.nonEmptyClusters, stats.overflowCount,
							  uniforms.gridDimsLightCount.w, uniforms.viewportMaxIndices.z };
		} )
		.sweep( "lightRadiusCm", 20., 2400. );

	bind.at( header, "Clustered shading of a wall beside the CPU reference", "Shading" )
		.config<ClusteredPbrConfig>()
		.input<Surface>()
		.input<Wall>()
		.limit( "baseColor", 0., 1. )
		.limit( "metallic", 0., 1. )
		.limit( "roughness", 0., 1. )
		.limit( "clearcoat", 0., 1. )
		.limit( "clearcoatRoughness", 0., 1. )
		.limit( "sheen", 0., 1. )
		.limit( "lightDistanceCm", 5., 395. )
		.limit( "lightOffAxisCm", -400., 400. )
		.limit( "lightHeightCm", -200., 200. )
		.limit( "intensityCandela", 0., 2000. )
		.limit( "radiusCm", 10., 5000. )
		.limit( "innerConeDeg", 1., 88. )
		.limit( "outerConeDeg", 2., 89. )
		.limit( "sphereRadiusCm", 0., 200. )
		.limit( "exposure", 0., 100. )
		.make( []( Gpu& gpu, const ClusteredPbrConfig& config, const Surface& in ) {
			Lit made;
			made.pipeline = pipelineOf( gpu, config );
			made.camera = cameraOf( config );
			// A wall across the view, four metres off. Its depth runs from 1 at the near plane to 0 at the far one.
			const simd_float4x4 viewProj = made.camera.viewProjMatrix( float( wide ) / float( high ) );
			const simd_float4x4 back = simd_inverse( viewProj );
			std::vector<float> depth( size_t( wide ) * high );
			for ( uint32_t i = 0; i < wide * high; ++i ) {
				const simd_float4 far = simd_mul( back, simd_make_float4( 2.f * ( float( i % wide ) + .5f ) / float( wide ) - 1.f,
																		  1.f - 2.f * ( float( i / wide ) + .5f ) / float( high ), 0.f, 1.f ) );
				const simd_float3 way = simd_normalize( far.xyz / far.w - made.camera.positionCm );
				const simd_float4 clip = simd_mul( viewProj, simd_make_float4( made.camera.positionCm + way * ( ( wallXCm - made.camera.positionCm.x ) / way.x ), 1.f ) );
				depth[i] = clip.z / clip.w;
			}
			made.depth = textureOf( gpu, MTLPixelFormatR32Float, MTLTextureUsageShaderRead, depth.data(), 4 );
			made.albedoMetal = filled( gpu, simd_make_float4( in.baseColor, in.metallic ) );
			made.normalRough = filled( gpu, simd_make_float4( -1.f, 0.f, 0.f, in.roughness ) );
			made.coatSheen = filled( gpu, simd_make_float4( in.clearcoat, in.clearcoatRoughness, in.sheen, 1.f ) );
			made.hdr = textureOf( gpu, MTLPixelFormatRGBA16Float, MTLTextureUsageShaderRead | MTLTextureUsageShaderWrite, nullptr, 8 );
			return made;
		} )
		.answer( []( Gpu& gpu, Lit scene, const Surface& surface, const Wall& in ) {
			const simd_float3 at{ wallXCm - in.lightDistanceCm, in.lightOffAxisCm, 150.f + in.lightHeightCm };
			const simd_float3 middle{ wallXCm, 0.f, 150.f }, white{ 1.f, 1.f, 1.f };
			const ClusterLight light =
				in.light == kClusterLightSpot
					? makeSpotLight( at, middle - at, in.radiusCm, radians( in.innerConeDeg ), radians( in.outerConeDeg ), white, in.intensityCandela )
					: in.light == kClusterLightAreaSphere ? makeSphereAreaLight( at, in.radiusCm, in.sphereRadiusCm, white, in.intensityCandela )
														  : makePointLight( at, in.radiusCm, white, in.intensityCandela );
			const uint32_t count = scene.pipeline.uploadLights( std::span( &light, 1 ) );
			const ClusteredPbrUniforms uniforms =
				scene.pipeline.makeUniforms( scene.camera.viewMatrix(), scene.camera.reversedZProjMatrix( float( wide ) / float( high ) ),
											 scene.camera.positionCm, wide, high, count );
			gpu.run( [&]( id<MTLCommandBuffer> commands ) {
				scene.pipeline.encodeBuildAndCull( commands, uniforms, true );
				scene.pipeline.encodeShade( commands, uniforms, scene.depth, scene.albedoMetal, scene.normalRough, scene.coatSheen, scene.hdr );
			} );
			Shaded out;
			out.clusters = scene.pipeline.readStats();
			out.wall = gpu.picture( scene.hdr, in.exposure );
			const Picture raw = gpu.picture( scene.hdr );
			out.shadedRgb = raw.pixels[size_t( high / 2 ) * wide + wide / 2].xyz;
			// The same light by the engine's reference, at the place the middle pixel looks at.
			const simd_float4x4 back = simd_inverse( scene.camera.viewProjMatrix( float( wide ) / float( high ) ) );
			const simd_float4 far = simd_mul( back, simd_make_float4( 2.f * ( float( wide / 2 ) + .5f ) / float( wide ) - 1.f,
																	  1.f - 2.f * ( float( high / 2 ) + .5f ) / float( high ), 0.f, 1.f ) );
			const simd_float3 way = simd_normalize( far.xyz / far.w - scene.camera.positionCm );
			const simd_float3 seen = scene.camera.positionCm + way * ( ( wallXCm - scene.camera.positionCm.x ) / way.x );
			const simd_float3 toLight = at - seen;
			const float distCm = simd_length( toLight );
			// A cone's edge is the kernel's own, and a sphere widens the highlight by its radius over twice its distance.
			out.referenceBrdfCosRgb =
				pbr_ref::evaluateBrdf( surface.baseColor, surface.metallic, surface.roughness, surface.clearcoat, surface.clearcoatRoughness,
									   surface.sheen, simd_make_float3( -1.f, 0.f, 0.f ), -way, toLight / distCm,
									   in.light == kClusterLightAreaSphere ? in.sphereRadiusCm / ( 2.f * std::max( distCm, 1.f ) ) : 0.f );
			out.referenceAttenuationPerM2 = pbr_ref::evaluatePhysicalAttenuation( distCm, in.radiusCm );
			for ( simd_float4& pixel : out.wall.pixels )
				pixel.w = 1.f;
			return out;
		} )
		.sweep( "lightDistanceCm", 20., 390. );
} };

} // namespace
