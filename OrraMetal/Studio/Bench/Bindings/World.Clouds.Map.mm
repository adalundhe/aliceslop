// World: the weather a cloudscape grows from, made on the GPU by the engine's own kernel.

#include "Studio/Bench/Gpu.hpp"
#include "Engine/World/Clouds/NubisClouds.hpp"

#include <algorithm>
#include <vector>

using namespace engine::world::clouds;
using orra::bench::Gpu;
using orra::bench::Picture;

namespace {

// How many texels the map is made at each way. The game's own is 512.
constexpr uint32_t side = 256;

struct Weather {
	NubisWeatherPreset preset = NubisWeatherPreset::Superstorm;
	// How long the weather has run: the map drifts with it and the storm's arms turn.
	float timeSec = 0.f;
	// Where in the map the numbers are read, from 0 to 1 each way.
	simd_float2 probeUv{ .62f, .5f };
};

struct Kernel {
	id<MTLComputePipelineState> weather = nil;
	id<MTLTexture> map = nil;
};

// One texel of the map by what its four channels are, and the whole of it: coverage in red, rain in green and
// cloud type in blue; then the storm's spiral by itself.
struct Mapped {
	float coverage01 = 0.f, precipitation01 = 0.f, cloudType01 = 0.f, vortex01 = 0.f;
	Picture weatherMap, vortex;
};

const orra::bench::Bound cloudMap{ []( orra::bench::Bindings& bind ) {
	bind.at( "OrraMetal/Engine/World/Clouds/NubisClouds.hpp", "Weather map coverage, rain and superstorm vortex", "Weather map" )
		.config<NubisCloudConfig>()
		.input<Weather>()
		.limit( "timeSec", 0., 3600. )
		.limit( "probeUv", 0., 1. )
		.make( []( Gpu& gpu ) {
			Kernel made;
			id<MTLLibrary> library = gpu.library( "OrraMetal/Engine/World/Clouds/NubisClouds.metal" );
			id<MTLFunction> function = [library newFunctionWithName:@"nubisBuildWeatherMap"];
			NSError* problem = nil;
			made.weather = function == nil ? nil : [gpu.device() newComputePipelineStateWithFunction:function error:&problem];
			if ( made.weather == nil )
				throw std::runtime_error( "The kernel nubisBuildWeatherMap could not be made ready" );
			MTLTextureDescriptor* plain = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA8Unorm
																							  width:side
																							 height:side
																						  mipmapped:NO];
			plain.usage = MTLTextureUsageShaderRead | MTLTextureUsageShaderWrite;
			plain.storageMode = MTLStorageModeShared;
			made.map = [gpu.device() newTextureWithDescriptor:plain];
			if ( made.map == nil )
				throw std::runtime_error( "There is no room on the GPU for the weather map" );
			return made;
		} )
		.answer( []( Gpu& gpu, const Kernel& kernel, const Weather& in, const NubisCloudConfig& config ) {
			NubisCloudSystem system;
			system.config() = config;
			system.applyPreset( in.preset );
			system.tick( in.timeSec );
			const NubisSynthParams params = system.makeSynthParams();
			gpu.run( [&]( id<MTLCommandBuffer> commands ) {
				id<MTLComputeCommandEncoder> encoder = [commands computeCommandEncoder];
				[encoder setComputePipelineState:kernel.weather];
				[encoder setTexture:kernel.map atIndex:0];
				[encoder setBytes:&params length:sizeof( params ) atIndex:0];
				[encoder dispatchThreads:MTLSizeMake( side, side, 1 ) threadsPerThreadgroup:MTLSizeMake( 16, 16, 1 )];
				[encoder endEncoding];
			} );
			std::vector<uint8_t> texels( size_t( side ) * side * 4 );
			[kernel.map getBytes:texels.data()
					 bytesPerRow:side * 4
					  fromRegion:MTLRegionMake2D( 0, 0, side, side )
					 mipmapLevel:0];
			const auto channel = [&]( size_t texel, size_t which ) { return float( texels[texel * 4 + which] ) / 255.f; };
			const uint32_t x = std::min( side - 1, uint32_t( in.probeUv.x * float( side ) ) );
			const uint32_t y = std::min( side - 1, uint32_t( in.probeUv.y * float( side ) ) );
			const size_t probe = size_t( y ) * side + x;
			Mapped out{ channel( probe, 0 ), channel( probe, 1 ), channel( probe, 2 ), channel( probe, 3 ), {}, {} };
			// The map is numbers and no light: it is looked at as they are stored.
			out.weatherMap.width = out.weatherMap.height = out.vortex.width = out.vortex.height = side;
			out.weatherMap.ready = out.vortex.ready = true;
			for ( size_t texel = 0; texel < size_t( side ) * side; ++texel ) {
				out.weatherMap.pixels.push_back( simd_make_float4( channel( texel, 0 ), channel( texel, 1 ), channel( texel, 2 ), 1.f ) );
				const float storm = channel( texel, 3 );
				out.vortex.pixels.push_back( simd_make_float4( storm, storm, storm, 1.f ) );
			}
			return out;
		} )
		.sweep( "timeSec", 0., 40. );
} };

} // namespace
