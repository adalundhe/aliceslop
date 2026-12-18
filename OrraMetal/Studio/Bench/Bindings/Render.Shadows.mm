// Render: shadows, and the pages of depth they are kept in.

#include "Studio/Bench/Gpu.hpp"
#include "Engine/Render/Lighting/SoftCachedShadows.hpp"

using namespace engine::render::lighting;
using orra::bench::Gpu;
using orra::bench::Picture;

namespace {

// The casters of the engine's own test over one receiver, in the light's own map: a box, a pane of red glass, and
// hair in three layers. Depth runs from the light at 0 to the far end of its map at 1.
struct Casters {
	float boxDepth01 = .3f, receiverDepth01 = .85f;
	float boxHalfUv = .06f;
	simd_float3 glassSigma{ .06f, 2.8f, 3.f };
	float hairOpticalDepth = 2.4f;
	// A coat eaten by moths in place of the hair, from whole at 0.
	float decay01 = 0.f;
	uint32_t seed = 1337;
};

// A place on the receiver to read the shadow at. The box is centred on 0.3 and 0.3.
struct Reading {
	float u = .37f, v = .3f;
};

struct Shadow {
	float visibility01 = 0.f, penumbraWidthUv = 0.f, avgBlockerDepth01 = 0.f, blockerRatio = 0.f;
	// Through the middle of the glass, and out of the far side of the hair.
	simd_float3 glassRgb{};
	float hairTransmittance = 0.f;
	VsmFrameStats pages{};
	uint64_t vramBytes = 0;
	Picture receiver;
};

// A view that moves over the light's map with an actor in the middle of it, and a wall that is knocked down.
struct Travel {
	simd_float2 viewUv{ .3f, .5f };
	float viewHalfUv = .1f, actorHalfUv = .018f;
	// Whether the wall at 0.5, 0.5 has changed in this frame.
	bool staticChanged = false;
};

const orra::bench::Bound shadows{ []( orra::bench::Bindings& bind ) {
	const char* const header = "OrraMetal/Engine/Render/Lighting/SoftCachedShadows.hpp";

	bind.at( header, "Contact-hardening, stained-glass and hair shadows" )
		.config<SoftCachedShadowsConfig>()
		.input<Casters>()
		.input<Reading>()
		.limit( "boxDepth01", 0., .95 )
		.limit( "boxHalfUv", .005, .12 )
		.limit( "glassSigma", 0., 20. )
		.limit( "hairOpticalDepth", 0., 20. )
		.limit( "u", 0., 1. )
		.limit( "v", 0., 1. )
		.make( []( Gpu& gpu, const SoftCachedShadowsConfig& config, const Casters& in ) {
			SoftCachedShadowsEngine made;
			std::string problem;
			if ( !made.initialize( gpu.device(), gpu.library( "OrraMetal/Engine/Render/Lighting/SoftCachedShadows.metal" ), config, &problem ) )
				throw std::runtime_error( problem );
			const simd_float2 box{ .3f, .3f }, half{ in.boxHalfUv, in.boxHalfUv }, third{ .7f, .7f }, wide{ .1f, .1f };
			std::vector<ShadowCasterGpu> casters{
				makeOpaqueBoxCaster( box, half, in.boxDepth01, in.boxDepth01 + .04f ),
				makeTransmissiveGlassCaster( simd_float2{ .3f, .7f }, wide, .4f, .42f, in.glassSigma ) };
			if ( in.decay01 > 0.f ) {
				casters.push_back( makeDecayPerforatedShadowCaster( third, wide, .6f, .62f, in.decay01, 6.f, .45f, in.seed ) );
			} else {
				casters.push_back( makeFomVolumeSlabCaster( third, wide, .25f, .42f, in.hairOpticalDepth / 3.f ) );
				casters.push_back( makeFomVolumeSlabCaster( third, wide, .42f, .58f, in.hairOpticalDepth / 3.f ) );
				casters.push_back( makeFomVolumeSlabCaster( third, wide, .58f, .75f, in.hairOpticalDepth / 3.f ) );
			}
			made.uploadCasters( casters );
			VsmPageCache& cache = made.pageCache();
			cache.beginFrame();
			// The finest pages are asked for where the box's shadow can reach. The rest is read from the coarse ones.
			const simd_float2 reach{ in.boxHalfUv + .04f, in.boxHalfUv + .04f };
			cache.requestUvRegion( box - reach, box + reach );
			gpu.run( [&]( id<MTLCommandBuffer> commands ) { (void)made.encodeUpdateShadowMaps( commands, true, true ); } );
			return made;
		} )
		.answer( []( Gpu& gpu, SoftCachedShadowsEngine engine, const Casters& in, const Reading& at ) {
			static constexpr uint32_t side = 120;
			std::vector<ShadowReceiverQuery> queries( side * side + 3 );
			const auto ask = [&]( float u, float v, uint32_t seed ) {
				ShadowReceiverQuery query{};
				query.uvDepthBias = simd_make_float4( u, v, in.receiverDepth01, 0.f );
				query.meta = simd_make_uint4( 1u, 0u, 7u, seed );
				return query;
			};
			for ( uint32_t i = 0; i < side * side; ++i )
				queries[i] = ask( .1f + .8f * ( float( i % side ) + .5f ) / float( side ), .1f + .8f * ( float( i / side ) + .5f ) / float( side ), i );
			queries[side * side] = ask( at.u, at.v, 11u );
			queries[side * side + 1] = ask( .3f, .7f, 1u );
			queries[side * side + 2] = ask( .7f, .7f, 2u );
			uint32_t count = 0;
			gpu.run( [&]( id<MTLCommandBuffer> commands ) { count = engine.encodeEvaluateShadows( commands, queries, true, .05f ); } );
			const std::span<const ShadowEvalResult> results = engine.shadowResults( count );
			const ShadowEvalResult& read = results[side * side];
			Shadow out{ read.rgbVisibility.w, read.diagnostics.x, read.diagnostics.y, read.diagnostics.w,
						results[side * side + 1].rgbVisibility.xyz, results[side * side + 2].diagnostics.z,
						engine.pageCache().lastStats(), engine.vramBytes(), {} };
			out.receiver.width = out.receiver.height = side;
			for ( uint32_t i = 0; i < side * side; ++i )
				out.receiver.pixels.push_back( simd_make_float4( results[i].rgbVisibility.xyz, 1.f ) );
			return out;
		} )
		.sweep( "u", .2, .45 );

	bind.at( header, "Virtual shadow map page caching and eviction", "Page cache" )
		.config<SoftCachedShadowsConfig>()
		.input<Travel>()
		.limit( "viewUv", 0., 1. )
		.limit( "viewHalfUv", .01, .5 )
		.limit( "actorHalfUv", .005, .2 )
		.make( []( const SoftCachedShadowsConfig& config ) {
			VsmPageCache made;
			made.initialize( config.vsmVirtualPagesDim, config.vsmPhysicalPagesX, config.vsmPhysicalPagesY, config.enableStaticPageCache );
			return made;
		} )
		.step( []( VsmPageCache& cache, const Travel& in ) {
			const simd_float2 view{ in.viewHalfUv, in.viewHalfUv }, actor{ in.actorHalfUv, in.actorHalfUv }, wall{ .5f, .5f };
			cache.beginFrame();
			cache.requestUvRegion( in.viewUv - view, in.viewUv + view );
			cache.markDynamicUvBounds( in.viewUv - actor, in.viewUv + actor );
			if ( in.staticChanged )
				cache.invalidateStaticUvBounds( wall - .03f, wall + .03f );
			return cache.buildDirtyJobs();
		} )
		.over( "viewUv.x", { { 0., .3 }, { 1., .3 }, { 4., .7 } } )
		.over( "staticChanged", { { 0., 0. }, { 2.5, 1. }, { 2.52, 0. } } )
		.during( 5., 60. );
} };

} // namespace
