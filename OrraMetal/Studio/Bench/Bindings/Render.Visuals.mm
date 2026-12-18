// Render: what a surface does with the light that reaches it. The lobes of its material, the light its own
// corners keep from it, and what a film of liquid on it sends back.

#include "Studio/Bench/Gpu.hpp"
#include "Engine/Render/Visuals/AaaShadingModels.hpp"
#include "Engine/Render/Visuals/GtaoAndTemporalVisuals.hpp"
#include "Engine/Render/Visuals/HybridReflections.hpp"

using namespace engine::render::visuals;
namespace thermo = engine::physics::thermo;
using orra::bench::Gpu;
using orra::bench::Picture;

namespace {

[[nodiscard]] float radians( float degrees ) { return degrees * float( M_PI ) / 180.f; }

// --- The lobes of a material ----------------------------------------------------------------------------

// Which of the engine's models shades it: kAaaLobeBasePbr, kAaaLobeSubsurface or kAaaLobeMarschnerHair.
enum class Model { BasePbr, Subsurface, MarschnerHair };

// Brushed metal of the engine's own white-furnace test. A layer is laid on when its amount is more than nothing.
struct Material {
	Model model = Model::BasePbr;
	simd_float3 baseColor{ 1.f, .78f, .34f };
	float metallic = 1.f, roughness = .45f, anisotropy = .75f;
	float thinFilmNm = 0.f, thinFilmIor = 1.5f;
	float clearcoat = 0.f, clearcoatRoughness = .25f;
	float sheen = 0.f, sheenRoughness = .45f;
};

// The eye and one light, each by its angle off the surface's normal, on either side of it.
struct Lamp {
	float viewAngleDeg = 30.f, lightAngleDeg = 30.f;
	// Which way the grain runs, from the plane the eye and the light are in.
	float tangentAngleDeg = 0.f;
	float exposure = 2.f;
};

struct Lobes {
	// The BRDF times the cosine of the light's angle, for that one light.
	simd_float3 totalRgb{}, specularRgb{};
	float nDotL = 0.f;
	// The strongest channel of the same with the light at every angle, from the eye's side at -89° to 89°.
	std::vector<float> lobe;
	uint64_t transientBytes = 0;
	// A ball of the material seen from the front, with the light as far round from the eye as it is above.
	Picture sphere;
};

struct Flow {
	float surfaceFlowSpeedMps = .4f;
};

// --- Occlusion --------------------------------------------------------------------------------------------

// A camera as the engine's own tests make one: Z up, and depth from 1 at the near plane to 0 at the far one.
struct Camera {
	simd_float3 pos{}, right{}, up{}, forward{};
	float tanHalfFovX = 0.f, tanHalfFovY = 0.f, nearCm = 0.f, farCm = 0.f;
	simd_float4x4 viewProj{};
};

[[nodiscard]] Camera cameraOf( simd_float3 eye, simd_float3 target, float fovYDeg, float aspect, float nearCm, float farCm ) {
	Camera out;
	out.pos = eye;
	out.forward = simd_normalize( target - eye );
	out.right = simd_normalize( simd_cross( out.forward, simd_make_float3( 0.f, 0.f, 1.f ) ) );
	out.up = simd_cross( out.right, out.forward );
	out.tanHalfFovY = std::tan( .5f * radians( fovYDeg ) );
	out.tanHalfFovX = out.tanHalfFovY * aspect;
	out.nearCm = nearCm;
	out.farCm = farCm;
	const simd_float4x4 view = simd_matrix( simd_make_float4( out.right.x, out.up.x, out.forward.x, 0.f ),
											simd_make_float4( out.right.y, out.up.y, out.forward.y, 0.f ),
											simd_make_float4( out.right.z, out.up.z, out.forward.z, 0.f ),
											simd_make_float4( -simd_dot( out.right, eye ), -simd_dot( out.up, eye ),
															  -simd_dot( out.forward, eye ), 1.f ) );
	const float a = -nearCm / ( farCm - nearCm ), b = nearCm * farCm / ( farCm - nearCm );
	const simd_float4x4 projection =
		simd_matrix( simd_make_float4( 1.f / out.tanHalfFovX, 0.f, 0.f, 0.f ), simd_make_float4( 0.f, 1.f / out.tanHalfFovY, 0.f, 0.f ),
					 simd_make_float4( 0.f, 0.f, a, 1.f ), simd_make_float4( 0.f, 0.f, b, 0.f ) );
	out.viewProj = simd_mul( projection, view );
	return out;
}

[[nodiscard]] id<MTLTexture> textureOf( Gpu& gpu, MTLPixelFormat format, uint32_t wide, uint32_t high, const void* bytes,
										 size_t bytesPerPixel ) {
	MTLTextureDescriptor* plain = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:format width:wide height:high mipmapped:NO];
	plain.usage = MTLTextureUsageShaderRead;
	plain.storageMode = MTLStorageModeShared;
	id<MTLTexture> made = [gpu.device() newTextureWithDescriptor:plain];
	if ( made == nil )
		throw std::runtime_error( "There is no room on the GPU for the scene" );
	[made replaceRegion:MTLRegionMake2D( 0, 0, wide, high ) mipmapLevel:0 withBytes:bytes bytesPerRow:wide * bytesPerPixel];
	return made;
}

[[nodiscard]] id<MTLTexture> halfTextureOf( Gpu& gpu, uint32_t wide, uint32_t high, const std::vector<simd_float4>& pixels ) {
	std::vector<__fp16> halves;
	halves.reserve( pixels.size() * 4 );
	for ( const simd_float4 pixel : pixels )
		for ( int part = 0; part < 4; ++part )
			halves.push_back( __fp16( pixel[part] ) );
	return textureOf( gpu, MTLPixelFormatRGBA16Float, wide, high, halves.data(), 8 );
}

// A floor with a step up at its left: the corner of the engine's own test when it is tall, and its ridge when
// it is a few centimetres.
struct Step {
	float stepHeightCm = 60.f, albedo01 = .6f;
};

// Where the sun stands, behind the step.
struct Sun {
	float lightElevationDeg = 38.7f;
};

// A place on the floor, by how far it is from the foot of the step.
struct Probe {
	float floorXCm = 6.f;
};

inline constexpr uint32_t wide = 192, high = 108;

struct Stepped {
	GtaoAndTemporalVisualsPipeline pipeline;
	Camera camera;
	id<MTLTexture> depth = nil, normalRough = nil, albedo = nil;
};

struct Occlusion {
	float ambientOcclusion01 = 0.f, specularOcclusion01 = 0.f, contactShadow01 = 0.f;
	simd_float3 bentNormal{};
	uint64_t totalAllocatedBytes = 0;
	Picture occlusion, contact;
};

// --- Films of liquid ------------------------------------------------------------------------------------

struct Puddle {
	float viewAngleDeg = 60.f, baseRoughness = .6f, wetness = 1.f, puddleDepthCm = 1.5f;
};

// Oil on a wet road, four hundred nanometres of it.
struct Film {
	thermo::LiquidSpeciesKind species = thermo::kLiquidSpeciesCrudeMotorOil;
	float viewAngleDeg = 30.f, baseRoughness = .6f, wetness = 1.f, filmDepthCm = 4e-5f;
	float ageSec = 0.f, tempC = 20.f, relativeHumidity01 = .55f;
};

// The pan of the engine's own test: a lamp mirrored in a floor, seen by a camera that has moved sideways.
struct Pan {
	float cameraPanCm = 45.f;
	simd_float3 lampCm{ 20.f, 480.f, 120.f };
	float cameraHeightCm = 120.f;
};

struct Reprojected {
	// Where the reflection was in the last frame, and the two guesses at it, across and down from 0 to 1.
	simd_float2 truePrevUv{}, surfaceMotionUv{}, virtualHitUv{};
	float hitDistCm = 0.f;
};

struct Rain {
	float timeSec = 1.37f, rainIntensity = 1.f, wetness = 1.f;
	float spanCm = 128.f;
	// How strongly the picture shows the tilt.
	float gain = 4.f;
};

struct Rippled {
	// The surface's normal at the middle of the patch.
	simd_float3 normal{};
	Picture normals;
};

const orra::bench::Bound visuals{ []( orra::bench::Bindings& bind ) {
	const char* const shading = "OrraMetal/Engine/Render/Visuals/AaaShadingModels.hpp";

	bind.at( shading, "Multi-lobe BRDF by light angle on a lit sphere" )
		.config<AaaShadingModelsConfig>()
		.input<Material>()
		.input<Lamp>()
		.limit( "baseColor", 0., 1. )
		.limit( "metallic", 0., 1. )
		.limit( "roughness", 0., 1. )
		.limit( "anisotropy", -1., 1. )
		.limit( "thinFilmNm", 0., 1200. )
		.limit( "thinFilmIor", 1., 2.5 )
		.limit( "clearcoat", 0., 1. )
		.limit( "clearcoatRoughness", 0., 1. )
		.limit( "sheen", 0., 1. )
		.limit( "sheenRoughness", 0.05, 1. )
		.limit( "viewAngleDeg", 0., 89. )
		.limit( "lightAngleDeg", -89., 89. )
		.limit( "tangentAngleDeg", -180., 180. )
		.limit( "exposure", 0., 20. )
		.make( []( Gpu& gpu, const AaaShadingModelsConfig& config ) {
			AaaShadingModelsPipeline made;
			std::string problem;
			if ( !made.initialize( gpu.device(), gpu.library( "OrraMetal/Engine/Render/Visuals/AaaShadingModels.metal" ), 16u, 16u, config,
								   &problem ) )
				throw std::runtime_error( problem );
			return made;
		} )
		.answer( []( Gpu& gpu, AaaShadingModelsPipeline pipeline, const AaaShadingModelsConfig& config, const Material& in,
					 const Lamp& lamp ) {
			static constexpr uint32_t side = 96, fan = 179;
			const uint32_t flags = in.model == Model::MarschnerHair ? uint32_t( kAaaLobeMarschnerHair )
								   : ( kAaaLobeBasePbr | kAaaLobeAnisotropic | kAaaLobeThinFilm | kAaaLobeClearcoat | kAaaLobeFabricSheen |
									   ( in.model == Model::Subsurface ? uint32_t( kAaaLobeSubsurface ) : 0u ) );
			const simd_float3 grain{ std::cos( radians( lamp.tangentAngleDeg ) ), std::sin( radians( lamp.tangentAngleDeg ) ), 0.f };
			const auto probe = [&]( simd_float3 normal, simd_float3 tangent, simd_float3 view, simd_float3 light ) {
				AaaBrdfEvalInput out{};
				out.baseColorMetal = simd_make_float4( in.baseColor, in.metallic );
				out.normalRough = simd_make_float4( normal, in.roughness );
				out.tangentAniso = simd_make_float4( tangent, in.anisotropy );
				out.viewThinFilm = simd_make_float4( view, in.thinFilmNm );
				out.lightThinIor = simd_make_float4( light, in.thinFilmIor );
				out.coatSheen = simd_make_float4( in.clearcoat, in.clearcoatRoughness, in.sheen, in.sheenRoughness );
				out.flagsAux = simd_make_uint4( flags, 0u, 0u, 0u );
				return out;
			};
			// Off the normal by so much, away from the eye's side.
			const auto away = []( float degrees ) { return simd_make_float3( -std::sin( radians( degrees ) ), 0.f, std::cos( radians( degrees ) ) ); };
			const simd_float3 up{ 0.f, 0.f, 1.f }, eye = away( -lamp.viewAngleDeg );
			std::vector<AaaBrdfEvalInput> probes;
			probes.reserve( side * side + fan + 1 );
			// Where on the picture each probe of the ball is. Beside the ball nothing is asked, and the picture stays black.
			std::vector<uint32_t> ball;
			const simd_float3 round = away( lamp.viewAngleDeg + lamp.lightAngleDeg );
			for ( uint32_t i = 0; i < side * side; ++i ) {
				const float x = 1.04f * ( 2.f * ( float( i % side ) + .5f ) / float( side ) - 1.f );
				const float y = 1.04f * ( 1.f - 2.f * ( float( i / side ) + .5f ) / float( side ) );
				const float flat = x * x + y * y;
				if ( flat >= 1.f )
					continue;
				const simd_float3 normal = simd_make_float3( x, y, std::sqrt( 1.f - flat ) );
				// The grain lies along the ball, as brushing or a groom of hair does: a strand's direction is its tangent.
				const simd_float3 along = grain - normal * simd_dot( normal, grain );
				ball.push_back( i );
				probes.push_back( probe( normal, simd_length_squared( along ) > 1e-6f ? simd_normalize( along ) : grain, up, round ) );
			}
			const uint32_t onBall = uint32_t( ball.size() );
			for ( uint32_t i = 0; i < fan; ++i )
				probes.push_back( probe( up, grain, eye, away( float( i ) - 89.f ) ) );
			probes.push_back( probe( up, grain, eye, away( lamp.lightAngleDeg ) ) );

			const uint32_t count = uint32_t( probes.size() );
			id<MTLBuffer> asked = [gpu.device() newBufferWithBytes:probes.data()
															 length:probes.size() * sizeof( AaaBrdfEvalInput )
															options:MTLResourceStorageModeShared];
			id<MTLBuffer> answered = [gpu.device() newBufferWithLength:probes.size() * sizeof( AaaBrdfEvalOutput )
																options:MTLResourceStorageModeShared];
			if ( asked == nil || answered == nil )
				throw std::runtime_error( "There is no room on the GPU for the probes" );
			const AaaShadingUniforms uniforms =
				makeAaaShadingUniforms( config, matrix_identity_float4x4, simd_make_float3( 0.f, 0.f, 100.f ), 1u, 1u, 5.f, up, 1.f,
										simd_make_float3( 1.f, 1.f, 1.f ), 0.f );
			gpu.run( [&]( id<MTLCommandBuffer> commands ) { pipeline.encodeBrdfEvalBatch( commands, uniforms, asked, answered, count ); } );
			const AaaBrdfEvalOutput* told = static_cast<const AaaBrdfEvalOutput*>( answered.contents );
			const AaaBrdfEvalOutput& read = told[onBall + fan];
			Lobes out{ read.diffuseSpecSum.xyz, read.specularOnly.xyz, read.diffuseSpecSum.w, {}, pipeline.transientBytes(), {} };
			for ( uint32_t i = 0; i < fan; ++i )
				out.lobe.push_back( told[onBall + i].specularOnly.w );
			out.sphere.width = out.sphere.height = side;
			out.sphere.pixels.assign( side * side, simd_make_float4( 0.f, 0.f, 0.f, 1.f ) );
			for ( uint32_t k = 0; k < onBall; ++k )
				out.sphere.pixels[ball[k]] = simd_make_float4( told[k].diffuseSpecSum.xyz * lamp.exposure, 1.f );
			return out;
		} )
		.line( "lobe", "lightAngleDeg", -89., 89. )
		.sweep( "lightAngleDeg", -89., 89. );

	bind.at( shading, "Liquid film roughness under tangential flow", "Liquid flow" )
		.config<AaaShadingModelsConfig>()
		.input<Flow>()
		.limit( "surfaceFlowSpeedMps", 0., 10. )
		.answer( "filmRoughness",
				 []( const AaaShadingModelsConfig& config, const Flow& in ) {
					 return evalLiquidFlowRoughness( config.liquidFilmRoughness, in.surfaceFlowSpeedMps, config.liquidMotionRoughness,
													 config.liquidMotionSpeedMps );
				 } )
		.sweep( "surfaceFlowSpeedMps", 0., 1.6 );

	bind.at( "OrraMetal/Engine/Render/Visuals/GtaoAndTemporalVisuals.hpp", "GTAO, bent normals and contact shadows beside a step" )
		.config<GtaoAndTemporalVisualsConfig>()
		.input<Step>()
		.input<Sun>()
		.input<Probe>()
		.limit( "stepHeightCm", 1., 300. )
		.limit( "albedo01", 0., 1. )
		.limit( "lightElevationDeg", 2., 88. )
		.limit( "floorXCm", .5, 150. )
		.make( []( Gpu& gpu, const GtaoAndTemporalVisualsConfig& config, const Step& in ) {
			Stepped made;
			std::string problem;
			if ( !made.pipeline.initialize( gpu.device(), gpu.library( "OrraMetal/Engine/Render/Visuals/GtaoAndTemporalVisuals.metal" ), wide,
											high, wide, high, config, &problem ) )
				throw std::runtime_error( problem );
			made.camera = cameraOf( simd_make_float3( 55.f, -180.f, 85.f ), simd_make_float3( 20.f, 0.f, 5.f ), 55.f, float( wide ) / float( high ),
									config.nearPlaneCm, config.farPlaneCm );
			const Camera& camera = made.camera;
			std::vector<float> depth( wide * high, 0.f );
			std::vector<simd_float4> normals( wide * high, simd_make_float4( 0.f, 0.f, 1.f, .5f ) );
			const std::vector<simd_float4> albedo( wide * high, simd_make_float4( in.albedo01, in.albedo01, in.albedo01, 1.f ) );
			for ( uint32_t i = 0; i < wide * high; ++i ) {
				const float across = 2.f * ( float( i % wide ) + .5f ) / float( wide ) - 1.f, down = 1.f - 2.f * ( float( i / wide ) + .5f ) / float( high );
				const simd_float3 way =
					simd_normalize( camera.forward + camera.right * ( across * camera.tanHalfFovX ) + camera.up * ( down * camera.tanHalfFovY ) );
				float nearest = camera.farCm;
				simd_float3 normal{ 0.f, 0.f, 1.f };
				// The floor in front of the step, the top of the step, and its face.
				const auto plane = [&]( float distance, bool within, simd_float3 facing ) {
					if ( distance > camera.nearCm && distance < nearest && within ) {
						nearest = distance;
						normal = facing;
					}
				};
				if ( way.z < -1e-4f ) {
					const float floor = -camera.pos.z / way.z, top = ( in.stepHeightCm - camera.pos.z ) / way.z;
					plane( floor, camera.pos.x + way.x * floor >= 0.f, simd_make_float3( 0.f, 0.f, 1.f ) );
					plane( top, camera.pos.x + way.x * top <= 0.f, simd_make_float3( 0.f, 0.f, 1.f ) );
				}
				if ( way.x < -1e-4f ) {
					const float face = -camera.pos.x / way.x, height = camera.pos.z + way.z * face;
					plane( face, height >= 0.f && height <= in.stepHeightCm, simd_make_float3( 1.f, 0.f, 0.f ) );
				}
				if ( nearest < camera.farCm ) {
					const float viewZ = simd_dot( way * nearest, camera.forward );
					depth[i] = camera.nearCm * ( camera.farCm - viewZ ) / ( viewZ * ( camera.farCm - camera.nearCm ) );
				}
				normals[i] = simd_make_float4( normal, .5f );
			}
			made.depth = textureOf( gpu, MTLPixelFormatR32Float, wide, high, depth.data(), 4 );
			made.normalRough = halfTextureOf( gpu, wide, high, normals );
			made.albedo = halfTextureOf( gpu, wide, high, albedo );
			return made;
		} )
		.answer( []( Gpu& gpu, Stepped scene, const GtaoAndTemporalVisualsConfig& config, const Sun& sun, const Probe& probe ) {
			const Camera& camera = scene.camera;
			const float elevation = radians( sun.lightElevationDeg );
			const GtaoTemporalUniforms uniforms =
				makeGtaoTemporalUniforms( config, camera.viewProj, camera.pos, camera.right, camera.up, camera.forward, camera.tanHalfFovX,
										  camera.tanHalfFovY, wide, high, wide, high,
										  simd_make_float3( -std::cos( elevation ), 0.f, std::sin( elevation ) ), 4.f,
										  simd_make_float3( 1.f, .95f, .85f ), 0u, false );
			gpu.run( [&]( id<MTLCommandBuffer> commands ) {
				scene.pipeline.encodeGtaoAndBentNormals( commands, uniforms, scene.depth, scene.normalRough, scene.albedo );
				scene.pipeline.encodeContactMicroShadows( commands, uniforms, scene.depth, scene.normalRough );
			} );
			const Picture occlusion = gpu.picture( scene.pipeline.gtaoBentNormalTexture() );
			const Picture contact = gpu.picture( scene.pipeline.contactShadowTexture() );
			const simd_float2 uv = hybrid_refl_ref::projectWorldToUv( camera.viewProj, simd_make_float3( probe.floorXCm, 0.f, 0.f ) );
			const auto at = [&]( const Picture& picture ) {
				const uint32_t x = uint32_t( std::clamp( int( uv.x * float( picture.width ) ), 0, int( picture.width ) - 1 ) );
				const uint32_t y = uint32_t( std::clamp( int( uv.y * float( picture.height ) ), 0, int( picture.height ) - 1 ) );
				return picture.pixels[size_t( y ) * picture.width + x];
			};
			const simd_float4 read = at( occlusion );
			Occlusion out{ read.z, read.w, at( contact ).x, decodeGtaoBentNormalOct( read.x, read.y ), scene.pipeline.totalAllocatedBytes(), {}, {} };
			out.occlusion.width = occlusion.width;
			out.occlusion.height = occlusion.height;
			for ( const simd_float4 pixel : occlusion.pixels )
				out.occlusion.pixels.push_back( simd_make_float4( pixel.z, pixel.z, pixel.z, 1.f ) );
			out.contact.width = contact.width;
			out.contact.height = contact.height;
			for ( const simd_float4 pixel : contact.pixels )
				out.contact.pixels.push_back( simd_make_float4( pixel.x, pixel.x, pixel.x, 1.f ) );
			return out;
		} )
		.sweep( "floorXCm", 1., 150. );

	const char* const reflections = "OrraMetal/Engine/Render/Visuals/HybridReflections.hpp";

	bind.at( reflections, "Water film Fresnel, Beer-Lambert transmittance and roughness" )
		.config<HybridReflectionsConfig>()
		.input<Puddle>()
		.limit( "viewAngleDeg", 0., 89.9 )
		.limit( "baseRoughness", 0., 1. )
		.limit( "wetness", 0., 1. )
		.limit( "puddleDepthCm", 0., 100. )
		.answer( []( const HybridReflectionsConfig& config, const Puddle& in ) {
			return hybrid_refl_ref::evaluateWaterFilmOptics(
				std::cos( radians( in.viewAngleDeg ) ), in.baseRoughness, in.wetness, in.puddleDepthCm,
				simd_make_float3( config.waterAbsorptionSigmaM.x, config.waterAbsorptionSigmaM.y, config.waterAbsorptionSigmaM.z ) );
		} )
		.sweep( "viewAngleDeg", 0., 89.9 );

	bind.at( reflections, "Liquid species film optics with Airy oil sheen", "Liquid species" )
		.also( "OrraMetal/Engine/Physics/Thermo/LiquidSpecies.h" )
		.input<Film>()
		.limit( "viewAngleDeg", 0., 89.9 )
		.limit( "baseRoughness", 0., 1. )
		.limit( "wetness", 0., 1. )
		.limit( "filmDepthCm", 0., 5. )
		.limit( "ageSec", 0., 2.6e6 )
		.limit( "tempC", -20., 80. )
		.limit( "relativeHumidity01", 0., 1. )
		.answer( []( const Film& in ) {
			return evaluateLiquidSpeciesFilmOptics( std::cos( radians( in.viewAngleDeg ) ), in.baseRoughness, in.wetness, in.filmDepthCm,
													thermo::makeBuiltinLiquidSpecies( uint32_t( in.species ) ), in.ageSec, in.tempC,
													in.relativeHumidity01 );
		} )
		.sweep( "viewAngleDeg", 0., 89.9 );

	bind.at( reflections, "Virtual-hit reprojection of a reflection under a camera pan", "Reprojection" )
		.input<Pan>()
		.limit( "cameraPanCm", -200., 200. )
		.limit( "lampCm", -2000., 2000. )
		.limit( "cameraHeightCm", 20., 400. )
		.answer( []( const Pan& in ) {
			const float aspect = 1920.f / 1080.f;
			const Camera before = cameraOf( simd_make_float3( 0.f, 0.f, in.cameraHeightCm ), simd_make_float3( 0.f, 240.f, 0.f ), 60.f, aspect, 2.f, 50000.f );
			const Camera now = cameraOf( simd_make_float3( in.cameraPanCm, 0.f, in.cameraHeightCm ), simd_make_float3( in.cameraPanCm, 240.f, 0.f ),
										 60.f, aspect, 2.f, 50000.f );
			// The lamp's image stands still under the floor, and each camera sees it through another place on the floor.
			const simd_float3 image = simd_make_float3( in.lampCm.x, in.lampCm.y, -in.lampCm.z );
			const auto through = [&]( const Camera& camera ) { return camera.pos + ( image - camera.pos ) * ( camera.pos.z / ( camera.pos.z - image.z ) ); };
			const simd_float3 floorBefore = through( before ), floorNow = through( now );
			Reprojected out;
			out.hitDistCm = simd_length( image - floorNow );
			out.truePrevUv = hybrid_refl_ref::projectWorldToUv( before.viewProj, floorBefore );
			out.surfaceMotionUv = hybrid_refl_ref::projectWorldToUv( before.viewProj, floorNow );
			out.virtualHitUv = hybrid_refl_ref::reprojectVirtualHitUv( before.viewProj, now.pos, floorNow, out.hitDistCm );
			return out;
		} )
		.sweep( "cameraPanCm", -120., 120. );

	bind.at( reflections, "Rain ripple normals on a puddle", "Rain ripples" )
		.input<Rain>()
		.limit( "timeSec", 0., 60. )
		.limit( "rainIntensity", 0., 4. )
		.limit( "wetness", 0., 1. )
		.limit( "spanCm", 8., 1024. )
		.limit( "gain", 0., 20. )
		.answer( []( const Rain& in ) {
			static constexpr uint32_t side = 64;
			const simd_float3 flat{ 0.f, 0.f, 1.f };
			const auto normalAt = [&]( float x, float y ) {
				return hybrid_refl_ref::perturbWaterRippleNormal( flat, simd_make_float3( x, y, 0.f ), in.wetness, in.rainIntensity, in.timeSec );
			};
			Rippled out{ normalAt( .5f * in.spanCm, .5f * in.spanCm ), {} };
			out.normals.width = out.normals.height = side;
			out.normals.ready = true;
			for ( uint32_t i = 0; i < side * side; ++i ) {
				const simd_float3 normal = normalAt( in.spanCm * ( float( i % side ) + .5f ) / float( side ), in.spanCm * ( 1.f - ( float( i / side ) + .5f ) / float( side ) ) );
				out.normals.pixels.push_back( simd_make_float4( .5f + in.gain * normal.x, .5f + in.gain * normal.y, normal.z, 1.f ) );
			}
			return out;
		} )
		.sweep( "timeSec", 0., 3. );
} };

} // namespace
