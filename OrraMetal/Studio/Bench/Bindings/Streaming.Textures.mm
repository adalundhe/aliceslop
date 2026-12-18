// Streaming: which mips of a texture are asked for, and which are held when there is not room for all of them.

#include "Studio/Bench/Gpu.hpp"
#include "Engine/Streaming/TextureStreamPool.hpp"

#include <algorithm>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

using namespace engine::streaming;
using orra::bench::Gpu;
namespace fx = engine::fx;

namespace {

const char* const feedbackKernels = "OrraMetal/Engine/Streaming/StreamingFeedback.metal";

[[nodiscard]] Uuid uuid( uint32_t domain, uint32_t id ) {
	Uuid out{};
	std::memcpy( out.bytes.data(), &domain, 4 );
	std::memcpy( out.bytes.data() + 4, &id, 4 );
	const uint64_t tag = 0x4F5252415354524DULL ^ ( uint64_t( domain ) << 32 ) ^ uint64_t( id );
	std::memcpy( out.bytes.data() + 8, &tag, 8 );
	return out;
}

// Every mip of one square texture, written into a pack: the bands of the engine's own test, which compress well.
[[nodiscard]] fx::Result<std::vector<MipDiskLocation>, StreamError> written( TextureMipPackWriter& writer, uint32_t texture,
																			  uint32_t sizePx ) {
	using Told = fx::Result<std::vector<MipDiskLocation>, StreamError>;
	std::vector<MipDiskLocation> out;
	for ( uint32_t mip = 0, side = sizePx; side; ++mip, side /= 2 ) {
		std::vector<uint8_t> pixels( size_t( side ) * side * 4 );
		for ( uint32_t y = 0; y < side; ++y )
			for ( uint32_t x = 0; x < side; ++x ) {
				uint8_t* pixel = pixels.data() + ( size_t( y ) * side + x ) * 4;
				pixel[0] = uint8_t( ( x >> 2 ) * 7u + texture * 29u + mip * 5u );
				pixel[1] = uint8_t( ( y >> 2 ) * 11u + mip * 37u + texture * 3u );
				pixel[2] = uint8_t( ( ( x ^ y ) >> 1 ) + texture * 13u + mip * 19u );
				pixel[3] = 255;
			}
		const auto at = writer.appendMip( side, side, side * 4, pixels );
		if ( !at )
			return Told::failure( at.error() );
		out.push_back( at.value() );
	}
	return Told::success( std::move( out ) );
}

// --- The pool ----------------------------------------------------------------------------------------

// Square RGBA8 textures in one pack on disk.
struct Textures {
	uint32_t textureCount = 8, textureSizePx = 256;
	TextureCompressionCodec codec = TextureCompressionCodec::Lzfse;
	// How many of them the high-mip pool is made to hold whole, as the engine's test makes it to force eviction.
	// 0 leaves the pool at the config's high_mip_pool_bytes.
	uint32_t poolFitsTextures = 3;
};

// Which of them something close to the camera is drawn with: so many, from this one on.
struct Demand {
	uint32_t nearFirst = 0, nearCount = 3, desiredMip = 0;
	float priorityBoost = 100.f;
};

struct Streamed {
	TextureStreamPool pool;
};

// What a tick scheduled and evicted, and what the wait for the disk then brought in. The wait is there so that a
// run is the same every time: in a game the mips arrive some frames later.
struct Ticked {
	uint32_t scheduledLoads = 0;
	uint64_t scheduledIoBytes = 0;
	uint32_t evictedCount = 0;
	uint64_t evictedBytes = 0;
	bool budgetPressure = false;
	uint32_t completedLoads = 0, failedLoads = 0;
	size_t promotions = 0;
	uint64_t usedHighMipBytes = 0, highMipPoolCapacityBytes = 0;
};

struct Texture {
	uint32_t residentMip = 0;
	bool highMipResident = false, tailResident = false;
};

// The pool's receipt for the disk without its latency, and every texture.
struct Held {
	uint64_t ioSubmitted = 0, ioCompleted = 0, ioFailed = 0, ioBytes = 0;
	size_t usedTailBytes = 0;
	std::vector<Texture> textures;
};

// --- What the GPU asks for ---------------------------------------------------------------------------

// A FeedbackDrawItem and the FeedbackCameraUniforms it is seen with. The camera looks along x and moves along it.
struct Seen {
	float distanceCm = 2000.f, boundingRadiusCm = 100.f, texelDensityScale = 2.56f;
	uint32_t totalMips = 10;
	bool forceHighPriority = false;
	float viewportHeightPx = 1080.f, tanHalfFovY = .57735027f, lodBias = 0.f;
	float cameraVelXCmPerSec = 0.f, predictionLeadSec = .25f;
};

constexpr uint32_t rungs = 48;
constexpr float farthestCm = 24000.f;

struct Asked {
	uint32_t minRequestedMip = 0, maxCoverageFixed = 0;
	// The same thing at 48 distances from here to 240 m.
	std::vector<uint32_t> mipByDistance;
};

// A pool with as many small textures as there are distances to ask about, since feedback is kept by texture.
struct Probe {
	std::unique_ptr<TextureStreamPool> pool = std::make_unique<TextureStreamPool>();
};

const orra::bench::Bound textures{ []( orra::bench::Bindings& bind ) {
	const char* header = "OrraMetal/Engine/Streaming/TextureStreamPool.hpp";
	bind.at( header, "Mip promotion, hysteresis and eviction in a tight pool" )
		.config<TextureStreamPoolConfig>()
		.input<Textures>()
		.input<Demand>()
		.limit( "textureCount", 1, 32 )
		.limit( "textureSizePx", 128, 1024 )
		.limit( "poolFitsTextures", 0, 32 )
		.limit( "nearFirst", 0, 31 )
		.limit( "nearCount", 0, 32 )
		.limit( "desiredMip", 0, 10 )
		.limit( "priorityBoost", 0., 10000. )
		.make( []( Gpu& gpu, const TextureStreamPoolConfig& config, const Textures& in,
				   orra::bench::Scratch& scratch ) -> fx::Result<std::unique_ptr<Streamed>, StreamError> {
			using Made = fx::Result<std::unique_ptr<Streamed>, StreamError>;
			const std::string path = ( scratch.folder() / "textures.mipbin" ).string();
			std::vector<std::vector<MipDiskLocation>> mips;
			{
				TextureMipPackWriter writer;
				if ( const auto begun = writer.begin( path, in.codec ); !begun )
					return Made::failure( begun.error() );
				for ( uint32_t i = 0; i < in.textureCount; ++i ) {
					auto each = written( writer, i, in.textureSizePx );
					if ( !each )
						return Made::failure( each.error() );
					mips.push_back( std::move( each ).value() );
				}
				if ( const auto finished = writer.finish(); !finished )
					return Made::failure( finished.error() );
			}
			TextureStreamPoolConfig tight = config;
			if ( in.poolFitsTextures ) {
				// What one whole texture takes of a heap is asked of the device, as the engine's test asks it.
				MTLTextureDescriptor* whole = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA8Unorm
																								   width:in.textureSizePx
																								  height:in.textureSizePx
																							   mipmapped:YES];
				whole.storageMode = MTLStorageModePrivate;
				whole.usage = MTLTextureUsageShaderRead;
				const MTLSizeAndAlign one = [gpu.device() heapTextureSizeAndAlignWithDescriptor:whole];
				tight.highMipPoolBytes = engine::core::alignUp( size_t( one.size ) * in.poolFitsTextures + one.align, size_t( 65536 ) );
			}
			auto made = std::make_unique<Streamed>();
			if ( const auto ready = made->pool.initialize( gpu.device(), gpu.library( feedbackKernels ), tight ); !ready )
				return Made::failure( ready.error() );
			for ( uint32_t i = 0; i < in.textureCount; ++i ) {
				StreamedTextureDesc texture;
				texture.uuid = uuid( 2, i + 1 );
				texture.filePath = path;
				texture.codec = in.codec;
				texture.width = texture.height = in.textureSizePx;
				texture.mips = mips[i];
				if ( const auto registered = made->pool.registerTexture( texture ); !registered )
					return Made::failure( registered.error() );
			}
			made->pool.drainAllInFlight();
			return Made::success( std::move( made ) );
		} )
		.step( []( Streamed& made, const Demand& in ) -> fx::Result<Ticked, StreamError> {
			std::vector<TextureCpuHint> hints;
			for ( uint32_t i = 0; i < in.nearCount; ++i )
				hints.push_back( { in.nearFirst + i, in.desiredMip, in.priorityBoost } );
			const auto ticked = made.pool.tick( hints );
			if ( !ticked )
				return fx::Result<Ticked, StreamError>::failure( ticked.error() );
			const TextureTickReport& told = ticked.value();
			const TextureTickReport arrived = made.pool.drainAllInFlight();
			return fx::Result<Ticked, StreamError>::success(
				Ticked{ told.scheduledLoads, told.scheduledIoBytes, told.evictedCount, told.evictedBytes, told.budgetPressure,
						arrived.completedLoads, arrived.failedLoads, arrived.promotions.size(), arrived.usedHighMipBytes,
						arrived.highMipPoolCapacityBytes } );
		} )
		.answer( []( const Streamed& made ) {
			const TextureIoReceipt io = made.pool.ioReceipt();
			Held out{ io.submitted, io.completed, io.failed, io.bytes, made.pool.usedTailBytes(), {} };
			for ( uint32_t i = 0; i < made.pool.textureCount(); ++i )
				out.textures.push_back( { made.pool.residentMip( i ), made.pool.isHighMipResident( i ), made.pool.isTailResident( i ) } );
			return out;
		} )
		// The engine's test: three textures come close, then three others, and the pool holds three. The first three
		// were promoted twelve frames before, so they are kept until hysteresis_frames have gone by since then; when
		// the camera goes back, the other three have been there long enough and go at once.
		.over( "nearFirst", { { 0., 0. }, { .4, 3. }, { 2., 0. } } )
		.during( 3., 30. );

	bind.at( header, "Mip requested by distance, texel density and look-ahead", "Feedback" )
		.input<Seen>()
		.limit( "distanceCm", 0., farthestCm )
		.limit( "boundingRadiusCm", 1., 5000. )
		.limit( "texelDensityScale", .01, 100. )
		.limit( "totalMips", 1, 15 )
		.limit( "viewportHeightPx", 240., 4320. )
		.limit( "tanHalfFovY", .05, 3. )
		.limit( "lodBias", -4., 4. )
		.limit( "cameraVelXCmPerSec", -60000., 60000. )
		.limit( "predictionLeadSec", 0., 2. )
		.line( "mipByDistance", "distanceCm", farthestCm * .5f / float( rungs ), farthestCm * ( float( rungs ) - .5f ) / float( rungs ) )
		.make( []( Gpu& gpu, orra::bench::Scratch& scratch ) -> fx::Result<Probe, StreamError> {
			using Made = fx::Result<Probe, StreamError>;
			const std::string path = ( scratch.folder() / "probe.mipbin" ).string();
			TextureMipPackWriter writer;
			if ( const auto begun = writer.begin( path, TextureCompressionCodec::Uncompressed ); !begun )
				return Made::failure( begun.error() );
			auto mips = written( writer, 0, 4 );
			if ( !mips )
				return Made::failure( mips.error() );
			if ( const auto finished = writer.finish(); !finished )
				return Made::failure( finished.error() );
			// Nothing is streamed here, so the pool is as small as it may be.
			TextureStreamPoolConfig small;
			small.maxTextures = rungs + 1;
			small.maxFeedbackItems = 256;
			small.tailHeapBytes = 4u << 20;
			small.highMipPoolBytes = 65536;
			Probe made;
			if ( const auto ready = made.pool->initialize( gpu.device(), gpu.library( feedbackKernels ), small ); !ready )
				return Made::failure( ready.error() );
			for ( uint32_t i = 0; i <= rungs; ++i ) {
				StreamedTextureDesc texture;
				texture.uuid = uuid( 3, i + 1 );
				texture.filePath = path;
				texture.width = texture.height = 4;
				texture.mips = mips.value();
				texture.loadTailImmediately = false;
				if ( const auto registered = made.pool->registerTexture( texture ); !registered )
					return Made::failure( registered.error() );
			}
			return Made::success( std::move( made ) );
		} )
		.answer( []( Gpu& gpu, const Probe& probe, const Seen& in ) -> fx::Result<Asked, StreamError> {
			const auto item = [&]( uint32_t texture, float distanceCm ) {
				FeedbackDrawItem out;
				out.worldPosX = distanceCm;
				out.boundingRadiusCm = in.boundingRadiusCm;
				out.textureId = texture;
				out.texelDensityScale = in.texelDensityScale;
				out.totalMips = in.totalMips;
				out.flags = in.forceHighPriority ? 3u : 1u;
				return out;
			};
			std::vector<FeedbackDrawItem> items{ item( 0, in.distanceCm ) };
			for ( uint32_t i = 0; i < rungs; ++i )
				items.push_back( item( i + 1, farthestCm * ( float( i ) + .5f ) / float( rungs ) ) );
			FeedbackCameraUniforms camera;
			camera.cameraVelX = in.cameraVelXCmPerSec;
			camera.viewportHeightPx = in.viewportHeightPx;
			camera.tanHalfFovY = in.tanHalfFovY;
			camera.predictionLeadSec = in.predictionLeadSec;
			camera.lodBias = in.lodBias;
			StreamError problem = StreamError::Ok;
			gpu.run( [&]( id<MTLCommandBuffer> commands ) {
				if ( const auto encoded = probe.pool->encodeFeedbackPass( commands, items, camera ); !encoded )
					problem = encoded.error();
			} );
			if ( problem != StreamError::Ok )
				return fx::Result<Asked, StreamError>::failure( problem );
			probe.pool->swapFeedbackBuffers();
			std::vector<uint32_t> mips, coverage;
			probe.pool->snapshotFeedback( mips, coverage );
			return fx::Result<Asked, StreamError>::success( Asked{ mips[0], coverage[0], { mips.begin() + 1, mips.end() } } );
		} )
		.sweep( "distanceCm", 100., farthestCm );
} };

} // namespace
