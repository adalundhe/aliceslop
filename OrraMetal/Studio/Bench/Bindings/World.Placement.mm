// World: what grows about the player, placed on the GPU by the engine's own kernels and handed to the game as it comes and goes.

#include "Studio/Bench/Gpu.hpp"
#include "Engine/World/Placement/ProceduralPlacement.hpp"

#include <cstring>
#include <memory>
#include <vector>

using namespace engine::world::placement;
using orra::bench::Gpu;

namespace {

// Where the player stands on level ground 320 m across, with a road from north to south 90 m to the east, and how
// much of each of the engine test's three layers there is: rocks that collide, herbs to gather, reeds that sound.
struct Walk {
	simd_float3 playerPosCm{ 0.f, 0.f, 0.f };
	float innerRingKeepRadiusCm = 1200.f, maxGlobalDistanceCm = 3200.f;
	float rockDensity = .08f, herbDensity = .14f, reedDensity = .06f;
	float minRoadDistCm = 150.f;
	uint32_t worldSeed = 0xCAFEBABEu;
};

struct Ground {
	ProceduralPlacementPipeline pipeline;
	engine::ecs::Registry registry;
	id<MTLTexture> terrainHeightNormal = nil, biomeSplat = nil, roadRiverSdf = nil;
	id<MTLBuffer> counters = nil;
	std::vector<ProceduralReadbackEntry> entered;
};

// What one frame's readback came to.
struct Streamed {
	size_t spawned = 0, despawned = 0;
	uint32_t keptCount = 0, liveCount = 0;
	bool readbackTruncated = false;
};

struct Instance {
	uint32_t layerId = 0, variantId = 0;
	simd_float3 positionCm{};
	float yaw = 0.f, scale = 0.f, footprintRadiusCm = 0.f;
	bool collider = false, interactive = false, audioEmitter = false;
};
struct Placed {
	size_t liveInnerRingEntityCount = 0, registrySize = 0;
	// The kernels' own counters for the frame.
	PlacementCounters counters{};
	// What came into the inner ring in the frame.
	std::vector<Instance> entered;
};

[[nodiscard]] uint16_t half( float value ) {
	const _Float16 narrow = static_cast<_Float16>( value );
	uint16_t bits = 0;
	std::memcpy( &bits, &narrow, sizeof( bits ) );
	return bits;
}

[[nodiscard]] id<MTLTexture> texture( id<MTLDevice> device, MTLPixelFormat format, uint32_t size, const void* bytes, size_t bytesPerRow ) {
	MTLTextureDescriptor* about = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:format width:size height:size mipmapped:NO];
	about.storageMode = MTLStorageModeShared;
	about.usage = MTLTextureUsageShaderRead;
	id<MTLTexture> made = [device newTextureWithDescriptor:about];
	if ( made == nil )
		throw std::runtime_error( "There is no room on the GPU for the ground" );
	[made replaceRegion:MTLRegionMake2D( 0, 0, size, size ) mipmapLevel:0 withBytes:bytes bytesPerRow:bytesPerRow];
	return made;
}

constexpr simd_float2 groundOriginCm{ -16000.f, -16000.f }, groundExtentCm{ 32000.f, 32000.f };

// A layer as the engine's test makes one.
[[nodiscard]] PlacementLayerDesc layer( uint32_t id, uint32_t flags, float density, float footprintRadiusCm, const Walk& in ) {
	PlacementLayerDesc out{};
	out.layerId = id;
	out.flags = flags;
	out.cellSizeCm = 1600.f;
	out.maxDistanceCm = 12000.f;
	out.innerRingRadiusCm = 1100.f;
	out.footprintRadiusCm = footprintRadiusCm;
	out.minScale = .85f;
	out.maxScale = 1.25f;
	out.minSlopeCos = .5f;
	out.maxSlopeCos = 1.f;
	out.minHeightCm = -1000.f;
	out.maxHeightCm = 1000.f;
	out.biomeChannelWeight[0] = 1.f;
	out.minRoadDistCm = in.minRoadDistCm;
	out.baseDensity = density;
	out.noiseFrequency = .0008f;
	out.noiseWeight = .35f;
	out.jitterAmount = .4f;
	out.boundsRadiusCm = 50.f;
	out.variantCount = 4;
	out.indexCount = 36;
	out.ditherMask = 3;
	out.ditherSlot = id;
	out.maxInstances = 4096;
	out.instanceOffset = id * 4096u;
	return out;
}

const orra::bench::Bound placement{ []( orra::bench::Bindings& bind ) {
	bind.at( "OrraMetal/Engine/World/Placement/ProceduralPlacement.hpp", "Inner-ring spawn and despawn as the player walks" )
		.config<ProceduralPlacementConfig>()
		.input<Walk>()
		.limit( "playerPosCm", -14000., 14000. )
		.limit( "innerRingKeepRadiusCm", 100., 3200. )
		.limit( "maxGlobalDistanceCm", 1600., 6400. )
		.limit( "rockDensity", 0., 1. )
		.limit( "herbDensity", 0., 1. )
		.limit( "reedDensity", 0., 1. )
		.limit( "minRoadDistCm", 0., 2000. )
		.make( []( Gpu& gpu, const ProceduralPlacementConfig& config ) {
			auto made = std::make_unique<Ground>();
			made->pipeline.initialize( gpu.device(), gpu.library( "OrraMetal/Engine/World/Placement/ProceduralPlacement.metal" ), config );
			constexpr uint32_t size = 128;
			std::vector<uint16_t> heightNormal( size_t( size ) * size * 4 ), road( size_t( size ) * size );
			const std::vector<uint8_t> biome( size_t( size ) * size * 4, 255 );
			for ( uint32_t y = 0; y < size; ++y )
				for ( uint32_t x = 0; x < size; ++x ) {
					const size_t at = size_t( y ) * size + x;
					heightNormal[at * 4 + 3] = half( 1.f );
					const float east = groundOriginCm.x + ( float( x ) + .5f ) / float( size ) * groundExtentCm.x;
					road[at] = half( std::fabs( east - 9000.f ) - 250.f );
				}
			made->terrainHeightNormal = texture( gpu.device(), MTLPixelFormatRGBA16Float, size, heightNormal.data(), size * 4 * sizeof( uint16_t ) );
			made->biomeSplat = texture( gpu.device(), MTLPixelFormatRGBA8Unorm, size, biome.data(), size * 4 );
			made->roadRiverSdf = texture( gpu.device(), MTLPixelFormatR16Float, size, road.data(), size * sizeof( uint16_t ) );
			made->counters = [gpu.device() newBufferWithLength:sizeof( PlacementCounters ) options:MTLResourceStorageModeShared];
			if ( made->counters == nil )
				throw std::runtime_error( "There is no room on the GPU for the counters" );
			return made;
		} )
		.step( []( Gpu& gpu, Ground& ground, const Walk& in ) {
			const PlacementLayerDesc layers[] = {
				layer( 0, kPlacementPhysicsCollider | kPlacementWritesExclusion, in.rockDensity, 65.f, in ),
				layer( 1, kPlacementGameplayInteractive | kPlacementReadsExclusion, in.herbDensity, 20.f, in ),
				layer( 2, kPlacementAudioEmitter | kPlacementReadsExclusion, in.reedDensity, 20.f, in ),
			};
			PlacementLayerDesc rocks = layers[0];
			rocks.exclusionRadiusCm = 90.f;
			const PlacementLayerDesc all[] = { rocks, layers[1], layers[2] };
			ground.pipeline.setLayers( all );

			PlacementFrameUniforms frame{};
			frame.viewProj = matrix_identity_float4x4;
			frame.cameraPosCm = in.playerPosCm + simd_float3{ 0.f, 0.f, 200.f };
			frame.playerPosCm = in.playerPosCm;
			frame.terrainOriginCm = groundOriginCm;
			frame.terrainInvExtentCm = 1.f / groundExtentCm;
			frame.windDirXY = { 1.f, 0.f };
			frame.cellSizeCm = 1600.f;
			frame.maxGlobalDistanceCm = in.maxGlobalDistanceCm;
			frame.innerRingKeepRadiusCm = in.innerRingKeepRadiusCm;
			frame.terrainMinZCm = -200.f;
			frame.terrainMaxZCm = 200.f;
			frame.worldSeed = in.worldSeed;
			ProceduralPlacementPipeline::fillCandidateWindow( frame );

			gpu.run( [&]( id<MTLCommandBuffer> commands ) {
				ground.pipeline.encodePlacement( commands, frame, ground.terrainHeightNormal, ground.biomeSplat, ground.roadRiverSdf );
				ProceduralPlacementPipeline::encodeReadbackBuffer( commands, ground.pipeline.countersBuffer(), ground.counters,
																   sizeof( PlacementCounters ) );
			} );
			ground.pipeline.waitForCompletedReadback();
			ground.entered.clear();
			Streamed out;
			if ( const auto diff = ground.pipeline.pollInnerRingDiff( ground.registry ) ) {
				out.spawned = diff->spawned.size();
				out.despawned = diff->despawned.size();
				out.keptCount = diff->keptCount;
				out.liveCount = diff->liveCount;
				out.readbackTruncated = diff->readbackTruncated;
				for ( const SpawnedInstance& each : diff->spawned )
					ground.entered.push_back( each.data );
			}
			return out;
		} )
		.answer( []( const Ground& ground ) {
			Placed out;
			out.liveInnerRingEntityCount = ground.pipeline.liveInnerRingEntityCount();
			out.registrySize = ground.registry.size();
			std::memcpy( &out.counters, ground.counters.contents, sizeof( out.counters ) );
			for ( const ProceduralReadbackEntry& from : ground.entered ) {
				Instance each;
				each.layerId = from.layerId;
				each.variantId = from.variantId;
				each.positionCm = from.positionCm;
				each.yaw = from.yaw;
				each.scale = from.scale;
				each.footprintRadiusCm = from.footprintRadiusCm;
				each.collider = from.flags & kPlacementPhysicsCollider;
				each.interactive = from.flags & kPlacementGameplayInteractive;
				each.audioEmitter = from.flags & kPlacementAudioEmitter;
				out.entered.push_back( each );
			}
			return out;
		} )
		// Stands for two seconds, then walks east at 10 m/s and crosses the road. Two frames a second keep the GPU's share small.
		.over( "playerPosCm.x", { { 0., 0. }, { 2., 0. }, { 12., 10000. } } )
		.during( 12., 2. );
} };

} // namespace
