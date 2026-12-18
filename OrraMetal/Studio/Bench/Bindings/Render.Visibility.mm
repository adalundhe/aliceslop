// Render: what is left to draw of a field of things once the GPU has thrown out what cannot be seen.

#include "Studio/Bench/Gpu.hpp"
#include "Engine/Render/Visibility/GpuVisibility.hpp"

#include <cmath>

using namespace engine::render::visibility;
using orra::bench::Gpu;
using orra::bench::Picture;

namespace {

[[nodiscard]] float radians( float degrees ) { return degrees * float( M_PI ) / 180.f; }

enum class Pass { Main, Shadow, Reflection };

// Small props in rows on flat ground. Each has a far stand-in that takes over at a distance and casts no shadow.
struct Field {
	uint32_t side = 48;
	float spacingCm = 600.f, propHalfCm = 10.f;
	float lodSwitchCm = 6000.f, lodTransitionWidthCm = 1500.f;
	// Panels that face back along x in place of props seen from all round.
	bool oneSided = false;
};

// The camera stands a quarter of the way into the field, at eye height, and turns. It looks along x at 0.
struct Camera {
	Pass pass = Pass::Main;
	float yawDeg = 0.f, horizontalFovDeg = 90.f, farCm = 50000.f;
	float lodBias = 1.f, minSubPixelExtentPx = 1.f;
};

// What stood in front of the camera a frame ago, as the depth it left behind: a wall over the right of the picture.
struct Occluder {
	float wallCover01 = .35f, wallDistanceCm = 3000.f;
	// Whether it has gone since, so that what it hid is found again within the frame.
	bool wallGone = false;
};

struct Culled {
	uint32_t instanceCount = 0;
	uint32_t phase1VisibleCount = 0, phase2CandidateCount = 0, phase2VisibleCount = 0;
	uint32_t filterCulledCount = 0, lodCulledCount = 0, frustumCulledCount = 0, coneCulledCount = 0;
	uint32_t subPixelCulledCount = 0, hiZCulledCount = 0;
	uint32_t simdAtomicBatches = 0, hiZMipCount = 0;
	// The field from above, with the camera a quarter of the way up the middle. Props are warm and their far
	// stand-ins cool, each as bright as its share of the cross-fade. What is not drawn is black.
	Picture field;
};

[[nodiscard]] VisibilityPassProfile profileOf( Pass pass ) {
	switch ( pass ) {
		case Pass::Shadow:
			return VisibilityPassProfile::shadowPass( false );
		case Pass::Reflection:
			return VisibilityPassProfile::reflectionPass( false );
		default:
			return VisibilityPassProfile::mainPass( false );
	}
}

[[nodiscard]] uint32_t filterOf( Pass pass ) {
	return pass == Pass::Shadow ? kVisFilterShadow : pass == Pass::Reflection ? kVisFilterReflection : kVisFilterMain;
}

// A depth buffer with nothing in it but a wall over the right of the picture.
[[nodiscard]] id<MTLTexture> depthOf( Gpu& gpu, simd_uint2 size, float cover01, float wallDepth ) {
	std::vector<float> depth( size_t( size.x ) * size.y, 0.f );
	const uint32_t from = uint32_t( std::lround( float( size.x ) * ( 1.f - std::clamp( cover01, 0.f, 1.f ) ) ) );
	for ( uint32_t y = 0; y < size.y; ++y )
		for ( uint32_t x = from; x < size.x; ++x )
			depth[size_t( y ) * size.x + x] = wallDepth;
	MTLTextureDescriptor* plain = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatR32Float
																				 width:size.x
																				height:size.y
																			 mipmapped:NO];
	plain.storageMode = MTLStorageModeShared;
	plain.usage = MTLTextureUsageShaderRead;
	id<MTLTexture> made = [gpu.device() newTextureWithDescriptor:plain];
	if ( made == nil )
		throw std::runtime_error( "There is no room on the GPU for the depth buffer" );
	[made replaceRegion:MTLRegionMake2D( 0, 0, size.x, size.y )
			mipmapLevel:0
			  withBytes:depth.data()
			bytesPerRow:size.x * sizeof( float )];
	return made;
}

const orra::bench::Bound visibility{ []( orra::bench::Bindings& bind ) {
	bind.at( "OrraMetal/Engine/Render/Visibility/GpuVisibility.hpp", "Two-phase GPU culling of an instance field" )
		.config<GpuVisibilityConfig>()
		.input<Field>()
		.input<Camera>()
		.input<Occluder>()
		.limit( "side", 4, 64 )
		.limit( "spacingCm", 50., 2000. )
		.limit( "propHalfCm", 1., 400. )
		.limit( "lodSwitchCm", 200., 50000. )
		.limit( "lodTransitionWidthCm", 0., 10000. )
		.limit( "yawDeg", -180., 180. )
		.limit( "horizontalFovDeg", 20., 150. )
		.limit( "farCm", 1000., 200000. )
		.limit( "lodBias", .1, 8. )
		.limit( "minSubPixelExtentPx", 0., 64. )
		.limit( "wallCover01", 0., 1. )
		.limit( "wallDistanceCm", 50., 50000. )
		.make( []( Gpu& gpu, const GpuVisibilityConfig& config ) {
			// Nothing is drawn here, so no draw commands are encoded.
			GpuVisibilityConfig culling = config;
			culling.enableICB = false;
			GpuVisibilityPipeline made;
			made.initialize( gpu.device(), gpu.library( "OrraMetal/Engine/Render/Visibility/GpuVisibility.metal" ), culling );
			// The kernels of the passes that are not the main one are made when they are first used.
			VisibilityFrameUniforms nothing{};
			nothing.setupCount = 1u;
			gpu.run( [&]( id<MTLCommandBuffer> commands ) {
				for ( const Pass pass : { Pass::Shadow, Pass::Reflection } ) {
					made.encodePhase1Cull( commands, nothing, profileOf( pass ) );
					made.encodePhase2Cull( commands, nothing, profileOf( pass ) );
				}
			} );
			return made;
		} )
		.answer( []( Gpu& gpu, GpuVisibilityPipeline pipeline, const Field& field, const Camera& camera, const Occluder& wall ) {
			const uint32_t places = field.side * field.side, count = 2u * places;
			const float depthCm = float( field.side ) * field.spacingCm;
			std::vector<QueryInstance> instances( count );
			for ( uint32_t place = 0; place < places; ++place ) {
				// The top row of the picture is the far end of the field.
				const double x = ( double( field.side - 1u - place / field.side ) + .5 ) * field.spacingCm - .25 * depthCm;
				const double y = ( double( place % field.side ) + .5 ) * field.spacingCm - .5 * depthCm;
				for ( uint32_t lod = 0; lod < 2u; ++lod ) {
					QueryInstance& prop = instances[lod * places + place];
					GpuVisibilityPipeline::splitWorldPosCm( x, y, field.propHalfCm, prop.worldCellM, prop.localOffsetCm );
					prop.localBoundsCenterRadius = simd_make_float4( 0.f, 0.f, 0.f, 1.7320508f * field.propHalfCm );
					prop.localBoundsExtent = simd_make_float3( field.propHalfCm, field.propHalfCm, field.propHalfCm );
					// The cone of the engine's own test, twenty degrees about the normal. A cutoff of 1 is no cone.
					prop.normalConeAxisCutoff = field.oneSided ? simd_make_float4( -1.f, 0.f, 0.f, .342f ) : simd_make_float4( 0.f, 0.f, 0.f, 1.f );
					prop.filterMask = lod == 0u ? kVisFilterMain | kVisFilterShadow | kVisFilterReflection : kVisFilterMain | kVisFilterReflection;
					prop.parentLodDistCm = lod == 0u ? field.lodSwitchCm : 0.f;
					prop.childLodDistCm = lod == 0u ? 0.f : field.lodSwitchCm;
					prop.lodTransitionWidthCm = field.lodTransitionWidthCm;
					prop.parentInstanceId = kVisNoParent;
				}
			}
			QuerySetup setup{};
			setup.indexCount = 36u;
			QueryObject object{};
			object.localTransform = object.prevLocalTransform = matrix_identity_float4x4;

			const simd_float3 forward{ std::cos( radians( camera.yawDeg ) ), std::sin( radians( camera.yawDeg ) ), 0.f };
			VisibilityFrameUniforms uniforms{};
			uniforms.viewProj = uniforms.prevViewProj = GpuVisibilityPipeline::makeCameraRelativeViewProj(
				forward, 1.f / std::tan( .5f * radians( camera.horizontalFovDeg ) ), 16.f / 9.f, 20.f, camera.farCm );
			GpuVisibilityPipeline::extractFrustumPlanes( uniforms.viewProj, uniforms.frustumPlanes );
			GpuVisibilityPipeline::splitWorldPosCm( 0., 0., 170., uniforms.cameraCellM, uniforms.cameraLocalCm );
			uniforms.viewportSizePx = simd_make_float2( 1920.f, 1080.f );
			uniforms.passFilterMask = filterOf( camera.pass );
			uniforms.instanceCount = count;
			uniforms.lodBias = camera.lodBias;
			uniforms.setupCount = 1u;
			uniforms.minSubPixelExtentPx = camera.minSubPixelExtentPx;
			uniforms.prevHiZAvailable = 1u;

			// The wall's depth is what the engine's own projection makes of its distance.
			const simd_float4 clip = simd_mul( uniforms.viewProj, simd_make_float4( forward * wall.wallDistanceCm, 1.f ) );
			id<MTLTexture> before = depthOf( gpu, pipeline.hiZSize(), wall.wallCover01, clip.z / clip.w );
			id<MTLTexture> now = wall.wallGone ? depthOf( gpu, pipeline.hiZSize(), 0.f, 0.f ) : before;

			const size_t bytes = size_t( count ) * sizeof( VisibleInstance );
			id<MTLBuffer> first = [gpu.device() newBufferWithLength:bytes options:MTLResourceStorageModeShared];
			id<MTLBuffer> second = [gpu.device() newBufferWithLength:bytes options:MTLResourceStorageModeShared];
			id<MTLBuffer> told = [gpu.device() newBufferWithLength:sizeof( VisibilityStats ) options:MTLResourceStorageModeShared];
			if ( first == nil || second == nil || told == nil )
				throw std::runtime_error( "There is no room on the GPU for what is read back" );
			const VisibilityPassProfile profile = profileOf( camera.pass );
			gpu.run( [&]( id<MTLCommandBuffer> commands ) {
				pipeline.uploadScene( commands, instances, std::span( &setup, 1 ), std::span( &object, 1 ) );
				// Everything was seen a frame ago, with the wall where it then stood.
				pipeline.seedAllPreviousVisible( commands, count );
				pipeline.encodeHiZ( commands, before, true );
				pipeline.encodePhase1Cull( commands, uniforms, profile );
				// Both phases write their lists into one buffer, so the first is taken before the second is made.
				GpuVisibilityPipeline::encodeReadbackBuffer( commands, pipeline.phase1VisibleBuffer(), first, bytes );
				pipeline.encodeHiZ( commands, now, false );
				pipeline.encodePhase2Cull( commands, uniforms, profile );
				GpuVisibilityPipeline::encodeReadbackBuffer( commands, pipeline.phase2VisibleBuffer(), second, bytes );
				GpuVisibilityPipeline::encodeReadbackBuffer( commands, pipeline.statsBuffer(), told, sizeof( VisibilityStats ) );
			} );

			const VisibilityStats stats = *static_cast<const VisibilityStats*>( told.contents );
			Culled out{ count,					   stats.phase1VisibleCount,  stats.phase2CandidateCount, stats.phase2VisibleCount,
						stats.filterCulledCount,   stats.lodCulledCount,	  stats.frustumCulledCount,	  stats.coneCulledCount,
						stats.subPixelCulledCount, stats.hiZCulledCount,	  stats.simdAtomicBatches,	  pipeline.hiZMipCount(),
						{} };
			out.field.width = out.field.height = field.side;
			out.field.ready = true;
			out.field.pixels.assign( places, simd_make_float4( 0.f, 0.f, 0.f, 1.f ) );
			const auto draw = [&]( id<MTLBuffer> list, uint32_t listed ) {
				const VisibleInstance* seen = static_cast<const VisibleInstance*>( list.contents );
				for ( uint32_t i = 0; i < std::min( listed, count ); ++i ) {
					const uint32_t index = seen[i].instanceIndex;
					if ( index < count )
						out.field.pixels[index % places] += seen[i].lodFade * ( index < places ? simd_make_float4( 1.f, .62f, .2f, 0.f )
																							   : simd_make_float4( .2f, .62f, 1.f, 0.f ) );
				}
			};
			draw( first, stats.phase1VisibleCount );
			draw( second, stats.phase2VisibleCount );
			return out;
		} )
		.sweep( "yawDeg", -180., 180. );
} };

} // namespace
