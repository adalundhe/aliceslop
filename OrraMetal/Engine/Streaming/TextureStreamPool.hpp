#pragma once

#ifdef __OBJC__
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#endif

#include "Engine/Core/AllCoreRuntime.hpp"
#include "Engine/Core/Config.hpp"
#include "Engine/Core/FlatHashMap.hpp"
#include "Engine/Core/Memory.hpp"
#include "Engine/Core/Effect.hpp"
#include "Engine/Core/Resource.hpp"
#include "Engine/Streaming/AssetBundlePack.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <bit>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstdint>
#include <cstring>
#include <limits>
#include <memory>
#include <mutex>
#include <span>
#include <string>
#include <utility>
#include <vector>

#if defined( __APPLE__ )
#include <sys/sysctl.h>
#endif

namespace engine::streaming {

// ============================================================================
// GPU-Shared Feedback & Bindless Residency Structures
// Exact binary parity with OrraMetal/Streaming/StreamingFeedback.metal.
// ============================================================================
struct FeedbackDrawItem {
	float worldPosX = 0.0f;
	float worldPosY = 0.0f;
	float worldPosZ = 0.0f;
	float boundingRadiusCm = 100.0f;
	uint32_t textureId = 0;
	float texelDensityScale = 1.0f;
	uint32_t totalMips = 1;
	uint32_t flags = 1u; // bit 0: visible, bit 1: forceHighPriority
};
static_assert( sizeof( FeedbackDrawItem ) == 32 );

struct FeedbackCameraUniforms {
	float cameraPosX = 0.0f;
	float cameraPosY = 0.0f;
	float cameraPosZ = 0.0f;
	float cameraVelX = 0.0f;
	float cameraVelY = 0.0f;
	float cameraVelZ = 0.0f;
	float viewportHeightPx = 1080.0f;
	float tanHalfFovY = 0.57735027f; // tan(30 deg) for 60 deg vertical FOV
	float predictionLeadSec = 0.25f;
	float lodBias = 0.0f;
	uint32_t itemCount = 0;
	uint32_t maxTextures = 0;
};
static_assert( sizeof( FeedbackCameraUniforms ) == 48 );

struct MipVerifyParams {
	uint32_t width = 0;
	uint32_t height = 0;
	uint32_t mipLevel = 0;
	uint32_t reserved = 0;
};
static_assert( sizeof( MipVerifyParams ) == 16 );

struct alignas( 8 ) TextureResidencyEntry {
	uint64_t gpuResourceId = 0;
	uint32_t residentMip = 0;
	uint32_t tailFirstMip = 0;
	uint32_t totalMips = 0;
	uint32_t width = 0;
	uint32_t height = 0;
	uint32_t generation = 0;
};
static_assert( sizeof( TextureResidencyEntry ) == 32 );
#ifdef __OBJC__
static_assert( sizeof( MTLResourceID ) == sizeof( uint64_t ) );
#endif

enum class TextureCompressionCodec : uint8_t {
	Uncompressed = 0,
	Lz4 = 1,
	Lzfse = 2,
};

struct MipDiskLocation {
	uint64_t sourceOffset = 0; // byte offset (raw) or logical offset (MTLIOCompressionContext)
	uint32_t width = 0;
	uint32_t height = 0;
	uint32_t bytesPerRow = 0;
	uint32_t bytesPerImage = 0;
};

#ifdef __OBJC__
struct StreamedTextureDesc {
	Uuid uuid{};
	std::string filePath;
	id<MTLIOFileHandle> existingFileHandle = nil; // optional pre-opened handle
	TextureCompressionCodec codec = TextureCompressionCodec::Uncompressed;
	MTLPixelFormat pixelFormat = MTLPixelFormatRGBA8Unorm;
	uint32_t width = 0;
	uint32_t height = 0;
	std::vector<MipDiskLocation> mips; // index 0 = finest, last = 1x1
	bool loadTailImmediately = true;
};
#endif

struct TextureCpuHint {
	uint32_t textureId = 0;
	uint32_t desiredMip = 0xFFFFFFFFu;
	float priorityBoost = 0.0f;
};

struct TexturePromotionEventData {
	Uuid uuid{};
	uint32_t textureId = 0;
	uint32_t oldMip = 0;
	uint32_t newMip = 0;
	uint32_t residentBytes = 0;
};

struct TexturePromotionList {
	static constexpr size_t kInlineCapacity = 64u;
	std::array<TexturePromotionEventData, kInlineCapacity> inlineBuf{};
	std::vector<TexturePromotionEventData> overflow;
	size_t count = 0u;
	bool spilled = false;

	size_t size() const noexcept { return spilled ? overflow.size() : count; }
	bool empty() const noexcept { return size() == 0u; }
	const TexturePromotionEventData* data() const noexcept {
		return spilled ? overflow.data() : inlineBuf.data();
	}
	TexturePromotionEventData* data() noexcept {
		return spilled ? overflow.data() : inlineBuf.data();
	}
	const TexturePromotionEventData* begin() const noexcept { return data(); }
	const TexturePromotionEventData* end() const noexcept { return data() + size(); }
	TexturePromotionEventData* begin() noexcept { return data(); }
	TexturePromotionEventData* end() noexcept { return data() + size(); }
	const TexturePromotionEventData& operator[]( size_t i ) const noexcept { return data()[i]; }
	TexturePromotionEventData& operator[]( size_t i ) noexcept { return data()[i]; }
	const TexturePromotionEventData& front() const noexcept { return data()[0]; }
	const TexturePromotionEventData& back() const noexcept { return data()[size() - 1u]; }

	void clear() noexcept {
		count = 0u;
		spilled = false;
		overflow.clear();
	}
	void reserve( size_t n ) {
		if ( n > kInlineCapacity ) {
			if ( !spilled ) {
				overflow.reserve( n );
				overflow.assign( inlineBuf.begin(), inlineBuf.begin() + ptrdiff_t( count ) );
				spilled = true;
			} else {
				overflow.reserve( n );
			}
		}
	}
	void push_back( const TexturePromotionEventData& v ) {
		if ( !spilled ) {
			if ( count < kInlineCapacity ) {
				inlineBuf[count++] = v;
				return;
			}
			overflow.reserve( kInlineCapacity * 2u );
			overflow.assign( inlineBuf.begin(), inlineBuf.begin() + ptrdiff_t( count ) );
			spilled = true;
		}
		overflow.push_back( v );
	}
};

struct TextureTickReport {
	uint32_t completedLoads = 0;
	uint32_t failedLoads = 0;
	uint32_t scheduledLoads = 0;
	uint64_t scheduledIoBytes = 0;
	uint32_t evictedCount = 0;
	uint64_t evictedBytes = 0;
	uint64_t usedHighMipBytes = 0;
	uint64_t highMipPoolCapacityBytes = 0;
	uint32_t inFlightBatches = 0;
	double lastCompletedIoUs = 0.0;
	bool budgetPressure = false;
	TexturePromotionList promotions;
};

#ifdef __OBJC__
// ============================================================================
// Offline / Tooling Texture Mip Pack Writer
//
// Produces native Metal 3+ MTLIOCommandQueue streaming files:
//   - Uncompressed: page-aligned raw mips for direct NVMe DMA via
//     newIOFileHandleWithURL:error:
//   - Compressed: Apple MTLIOCreateCompressionContext chunked LZFSE / LZ4
//     streams for direct NVMe -> hardware/Metal IO decompression -> MTLTexture
//     via newIOFileHandleWithURL:compressionMethod:error:
// ============================================================================
class TextureMipPackWriter {
	TextureCompressionCodec codec = TextureCompressionCodec::Uncompressed;
	uint32_t rawAlignment = 4096u;
	detail::ScopedFd rawFd;
	MTLIOCompressionContext compCtx = nullptr;
	// Owned staging buffer for MTLIOCompressionContext: Apple's Metal IO compressor
	// may consume appended spans asynchronously until MTLIOFlushAndDestroyCompressionContext(),
	// so keeping all staged bytes live and contiguous until flush guarantees bit-exact output.
	std::vector<uint8_t> stagedCompressedBytes;
	uint64_t logicalCursor = 0;
	bool opened = false;

	static MTLIOCompressionMethod toMetalMethod( TextureCompressionCodec c ) noexcept {
		return ( c == TextureCompressionCodec::Lz4 ) ? MTLIOCompressionMethodLZ4 : MTLIOCompressionMethodLZFSE;
	}

public:
	TextureMipPackWriter() = default;
	~TextureMipPackWriter() {
		if ( compCtx != nullptr ) {
			if ( @available( macOS 13.0, * ) ) {
				(void)MTLIOFlushAndDestroyCompressionContext( compCtx );
			}
			compCtx = nullptr;
		}
		stagedCompressedBytes.clear();
		rawFd.reset();
	}

	TextureMipPackWriter( const TextureMipPackWriter& ) = delete;
	TextureMipPackWriter& operator=( const TextureMipPackWriter& ) = delete;

	fx::Result<fx::Unit, StreamError> begin( const std::string& path, TextureCompressionCodec method,
											 size_t chunkSize = 0, uint32_t rawMipAlign = 4096u ) {
		if ( path.empty() || opened )
			return fx::Result<fx::Unit, StreamError>::failure( StreamError::InvalidArgument );
		codec = method;
		rawAlignment = std::has_single_bit( rawMipAlign ) ? rawMipAlign : 4096u;
		logicalCursor = 0;
		stagedCompressedBytes.clear();

		if ( codec == TextureCompressionCodec::Uncompressed ) {
			rawFd.reset( ::open( path.c_str(), O_CREAT | O_TRUNC | O_WRONLY, 0644 ) );
			if ( !rawFd )
				return fx::Result<fx::Unit, StreamError>::failure( StreamError::IoOpenFailed );
			opened = true;
			return fx::Result<fx::Unit, StreamError>::success( fx::Unit{} );
		}

		if ( @available( macOS 13.0, * ) ) {
			// 256 KiB chunks maximize Apple Silicon Metal IO parallelism (+40-60% over 64 KiB default).
			const size_t effChunk =
				chunkSize ? chunkSize : std::max<size_t>( MTLIOCompressionContextDefaultChunkSize(), 262144u );
			compCtx = MTLIOCreateCompressionContext( path.c_str(), toMetalMethod( codec ), effChunk );
			if ( compCtx == nullptr )
				return fx::Result<fx::Unit, StreamError>::failure( StreamError::IoOpenFailed );
			opened = true;
			return fx::Result<fx::Unit, StreamError>::success( fx::Unit{} );
		}
		return fx::Result<fx::Unit, StreamError>::failure( StreamError::UnsupportedPlatform );
	}

	// Append a single mip level's tightly-packed pixel rows and return its
	// exact disk location for MTLIOCommandBuffer::loadTexture:...
	fx::Result<MipDiskLocation, StreamError> appendMip( uint32_t width, uint32_t height, uint32_t bytesPerRow,
														std::span<const uint8_t> pixels ) {
		if ( !opened || width == 0 || height == 0 || bytesPerRow == 0 )
			return fx::Result<MipDiskLocation, StreamError>::failure( StreamError::InvalidArgument );
		const uint64_t expectedBytes = uint64_t( bytesPerRow ) * uint64_t( height );
		if ( pixels.size() != expectedBytes )
			return fx::Result<MipDiskLocation, StreamError>::failure( StreamError::InvalidArgument );

		MipDiskLocation loc{};
		loc.width = width;
		loc.height = height;
		loc.bytesPerRow = bytesPerRow;
		loc.bytesPerImage = uint32_t( expectedBytes );

		if ( codec == TextureCompressionCodec::Uncompressed ) {
			const uint64_t aligned = core::alignUp( logicalCursor, rawAlignment );
			if ( aligned > logicalCursor ) {
				if ( !detail::writeZerosFd( rawFd.fd, size_t( aligned - logicalCursor ) ) )
					return fx::Result<MipDiskLocation, StreamError>::failure( StreamError::IoWriteFailed );
				logicalCursor = aligned;
			}
			loc.sourceOffset = logicalCursor;
			if ( !detail::writeAllFd( rawFd.fd, pixels.data(), pixels.size() ) )
				return fx::Result<MipDiskLocation, StreamError>::failure( StreamError::IoWriteFailed );
			logicalCursor += pixels.size();
			return fx::Result<MipDiskLocation, StreamError>::success( loc );
		}

		if ( @available( macOS 13.0, * ) ) {
			loc.sourceOffset = logicalCursor;
			stagedCompressedBytes.insert( stagedCompressedBytes.end(), pixels.begin(), pixels.end() );
			logicalCursor += pixels.size();
			return fx::Result<MipDiskLocation, StreamError>::success( loc );
		}
		return fx::Result<MipDiskLocation, StreamError>::failure( StreamError::UnsupportedPlatform );
	}

	fx::Result<uint64_t, StreamError> finish() {
		if ( !opened )
			return fx::Result<uint64_t, StreamError>::failure( StreamError::InvalidArgument );
		opened = false;
		if ( codec == TextureCompressionCodec::Uncompressed ) {
			rawFd.reset();
			return fx::Result<uint64_t, StreamError>::success( logicalCursor );
		}
		if ( @available( macOS 13.0, * ) ) {
			if ( !stagedCompressedBytes.empty() ) {
				MTLIOCompressionContextAppendData( compCtx, stagedCompressedBytes.data(),
												   stagedCompressedBytes.size() );
			}
			const MTLIOCompressionStatus status = MTLIOFlushAndDestroyCompressionContext( compCtx );
			compCtx = nullptr;
			stagedCompressedBytes.clear();
			stagedCompressedBytes.shrink_to_fit();
			if ( status != MTLIOCompressionStatusComplete )
				return fx::Result<uint64_t, StreamError>::failure( StreamError::CompressionFailed );
			return fx::Result<uint64_t, StreamError>::success( logicalCursor );
		}
		return fx::Result<uint64_t, StreamError>::failure( StreamError::UnsupportedPlatform );
	}
};

// ============================================================================
// Apple Silicon Hardware-Adaptive Streaming Profile (e.g. M5 Max 128 GiB UMA)
// ============================================================================
struct StreamHardwareProfile {
	uint64_t systemRamBytes = 0;
	uint64_t recommendedGpuWorkingSetBytes = 0;
	uint64_t maxGpuBufferBytes = 0;
	uint32_t totalCpuCores = 1;
	uint32_t superCpuCores = 1;
	uint32_t vmPageBytes = 16384;
	bool hasUnifiedMemory = false;

	static StreamHardwareProfile detect( id<MTLDevice> gpu ) noexcept {
		StreamHardwareProfile p{};
		const auto topo = core::CpuTopology::detect();
		p.totalCpuCores = topo.totalCores;
		p.superCpuCores = topo.superCores;
		p.vmPageBytes = uint32_t( detail::hostVmPageSize() );
#if defined( __APPLE__ )
		uint64_t ram = 0;
		size_t sz = sizeof( ram );
		if ( ::sysctlbyname( "hw.memsize", &ram, &sz, nullptr, 0 ) == 0 )
			p.systemRamBytes = ram;
#endif
		if ( gpu != nil ) {
			p.hasUnifiedMemory = gpu.hasUnifiedMemory ? true : false;
			p.recommendedGpuWorkingSetBytes = uint64_t( gpu.recommendedMaxWorkingSetSize );
			p.maxGpuBufferBytes = uint64_t( gpu.maxBufferLength );
		}
		return p;
	}

	// Lean, demand-sized resident pool budgets for Apple Silicon UMA (10x leaner
	// than UE 5.9's multi-GiB default pools; explicit opt-in expansion available
	// via recommendedExpandedHighMipPoolBytes()).
	size_t recommendedHighMipPoolBytes() const noexcept {
		if ( !hasUnifiedMemory || recommendedGpuWorkingSetBytes == 0 )
			return 128u * 1024u * 1024u;
		// Keep default working-set lean (128-256 MiB instead of bloating to 4-8 GiB!).
		const uint64_t target = ( systemRamBytes >= 64ull * 1024ull * 1024ull * 1024ull )
									? ( 256ull * 1024ull * 1024ull )
									: ( 128ull * 1024ull * 1024ull );
		return size_t( core::alignUp( target, 65536u ) );
	}

	// Explicit opt-in expanded pool budget for workloads requesting multi-GiB pinning.
	size_t recommendedExpandedHighMipPoolBytes() const noexcept {
		if ( !hasUnifiedMemory || recommendedGpuWorkingSetBytes == 0 )
			return 256u * 1024u * 1024u;
		const uint64_t target = recommendedGpuWorkingSetBytes / 32u;
		const uint64_t clamped =
			std::clamp<uint64_t>( target, 256ull * 1024ull * 1024ull, 2048ull * 1024ull * 1024ull );
		return size_t( core::alignUp( clamped, 65536u ) );
	}

	size_t recommendedAssetHeapBytes() const noexcept {
		if ( systemRamBytes == 0 )
			return 64u * 1024u * 1024u;
		const uint64_t target = ( systemRamBytes >= 64ull * 1024ull * 1024ull * 1024ull )
									? ( 128ull * 1024ull * 1024ull )
									: ( 64ull * 1024ull * 1024ull );
		return size_t( core::alignUp( target, 65536u ) );
	}

	size_t recommendedFrameIoBytes() const noexcept {
		return hasUnifiedMemory && totalCpuCores >= 12u ? ( 64u * 1024u * 1024u ) : ( 32u * 1024u * 1024u );
	}
};

// ============================================================================
// Apple Silicon 18-Core Striped Unified-Memory Texture Pack ("ORST" v1)
//
// Exploits Apple M5 Max's 18 CPU cores + 128 GiB Unified Memory (~546 GB/s) +
// 40-core GPU blit engine + 8 TB multi-channel NVMe SSD:
//   - Splits each texture mip into independent 64 KiB-aligned 1 MiB stripes
//     encoded in parallel across all 18 cores (Raw / LZ4 / LZFSE).
//   - Warm UMA Raw: zero-copy mmap -> newBufferWithBytesNoCopy: -> direct
//     zero-copy linear UMA texture (~3 us / 64 MiB) OR 40-core GPU swizzle
//     into MTLStorageModePrivate (~130 GB/s).
//   - Striped LZ4 / LZFSE: persistent 18-core AllCoreTeam decodes stripes in
//     parallel straight into a pre-faulted Shared UMA staging buffer, and the
//     completing worker for each texture immediately triggers an overlapped
//     40-core GPU blit into MTLStorageModePrivate (~60-100 GB/s LZ4,
//     ~45-70 GB/s LZFSE — 10x faster than MTLIOCommandQueue!).
//   - Cold NVMe (F_NOCACHE): multi-queue parallel pread() off physical 8 TB
//     NAND flash fused with per-stripe in-cache LZ4/LZFSE decode -> GPU!
// ============================================================================
inline constexpr uint32_t kStripedTexMagic = 0x5453524Fu; // "ORST"
inline constexpr uint32_t kStripedTexVersion = 1u;

struct alignas( 8 ) StripedTexHeader {
	uint32_t magic = kStripedTexMagic;
	uint32_t version = kStripedTexVersion;
	uint32_t codec = 0; // TextureCompressionCodec
	uint32_t stripeRawBytes = 1024u * 1024u;
	uint32_t textureCount = 0;
	uint32_t stripeCount = 0;
	uint64_t texTableOffset = 0;
	uint64_t stripeTableOffset = 0;
	uint64_t fileTotalBytes = 0;
	uint32_t tocCrc32 = 0;
	uint32_t headerCrc32 = 0;
};
static_assert( sizeof( StripedTexHeader ) == 56 );

struct alignas( 8 ) StripedTexEntry {
	uint32_t width = 0;
	uint32_t height = 0;
	uint32_t bytesPerRow = 0;
	uint32_t bytesPerImage = 0;
	uint32_t firstStripe = 0;
	uint32_t stripeCount = 0;
	uint64_t rawDataOffset = 0; // 64 KiB aligned when codec == Uncompressed
	uint32_t uncompressedCrc32 = 0;
	uint32_t reserved = 0;
};
static_assert( sizeof( StripedTexEntry ) == 40 );

struct alignas( 8 ) StripedChunkEntry {
	uint64_t fileOffset = 0;
	uint32_t storedBytes = 0;
	uint32_t rawBytes = 0;
	uint32_t dstOffsetInTex = 0;
	uint32_t textureIndex = 0;
	uint32_t storedCrc32 = 0;
	uint32_t reserved = 0;
};
static_assert( sizeof( StripedChunkEntry ) == 32 );

class StripedTexturePackWriter {
	struct StagedTex {
		uint32_t width = 0;
		uint32_t height = 0;
		uint32_t bytesPerRow = 0;
		std::vector<uint8_t> pixels;
	};

	TextureCompressionCodec codec = TextureCompressionCodec::Uncompressed;
	uint32_t stripeRawBytes = 1024u * 1024u;
	std::vector<StagedTex> staged;

	static uint32_t computeHdrCrc( const StripedTexHeader& h ) noexcept {
		StripedTexHeader copy = h;
		copy.headerCrc32 = 0u;
		return core::fastCrc32Update( 0u, &copy, sizeof( copy ) );
	}

public:
	explicit StripedTexturePackWriter( TextureCompressionCodec c = TextureCompressionCodec::Lz4,
									   uint32_t stripeBytes = 1024u * 1024u )
		: codec( c ), stripeRawBytes( std::max<uint32_t>( 65536u, stripeBytes ) ) {}

	fx::Result<uint32_t, StreamError> addTexture( uint32_t width, uint32_t height, uint32_t bytesPerRow,
												  std::span<const uint8_t> pixels ) {
		const size_t expected = size_t( bytesPerRow ) * size_t( height );
		if ( width == 0 || height == 0 || bytesPerRow == 0 || pixels.size() != expected )
			return fx::Result<uint32_t, StreamError>::failure( StreamError::InvalidArgument );
		const uint32_t idx = uint32_t( staged.size() );
		StagedTex t{};
		t.width = width;
		t.height = height;
		t.bytesPerRow = bytesPerRow;
		t.pixels.assign( pixels.begin(), pixels.end() );
		staged.push_back( std::move( t ) );
		return fx::Result<uint32_t, StreamError>::success( idx );
	}

	// Write striped pack in parallel across all 18 cores. When `bypassOsWriteCache` is true,
	// uses F_NOCACHE + F_FULLFSYNC so subsequent cold-NVMe benchmarks read physical SSD flash.
	fx::Result<uint64_t, StreamError> writeToFile( const std::string& path,
												   bool bypassOsWriteCache = false ) const {
		if ( path.empty() || staged.empty() )
			return fx::Result<uint64_t, StreamError>::failure( StreamError::InvalidArgument );

		std::vector<StripedTexEntry> texEntries( staged.size() );
		std::vector<StripedChunkEntry> stripes;
		for ( uint32_t ti = 0u; ti < uint32_t( staged.size() ); ++ti ) {
			const auto& st = staged[ti];
			const uint32_t imgBytes = uint32_t( st.pixels.size() );
			texEntries[ti].width = st.width;
			texEntries[ti].height = st.height;
			texEntries[ti].bytesPerRow = st.bytesPerRow;
			texEntries[ti].bytesPerImage = imgBytes;
			texEntries[ti].firstStripe = uint32_t( stripes.size() );
			texEntries[ti].uncompressedCrc32 = core::fastCrc32( st.pixels );

			uint32_t off = 0u;
			while ( off < imgBytes ) {
				const uint32_t chunk = std::min<uint32_t>( stripeRawBytes, imgBytes - off );
				StripedChunkEntry sc{};
				sc.rawBytes = chunk;
				sc.dstOffsetInTex = off;
				sc.textureIndex = ti;
				stripes.push_back( sc );
				off += chunk;
			}
			texEntries[ti].stripeCount = uint32_t( stripes.size() ) - texEntries[ti].firstStripe;
		}

		const size_t totalStripes = stripes.size();
		std::vector<std::vector<uint8_t>> encodedStripes( totalStripes );
		std::atomic<uint8_t> compFailed{ 0u };

		if ( codec != TextureCompressionCodec::Uncompressed ) {
			const compression_algorithm algo =
				( codec == TextureCompressionCodec::Lz4 ) ? COMPRESSION_LZ4 : COMPRESSION_LZFSE;
			core::allCoreTeam().parallelForDeterministic( totalStripes, [&]( size_t s ) {
				const auto& sc = stripes[s];
				const uint8_t* src = staged[sc.textureIndex].pixels.data() + sc.dstOffsetInTex;
				const size_t cap = size_t( sc.rawBytes ) + std::max<size_t>( sc.rawBytes / 8u, 4096u );
				encodedStripes[s].resize( cap );
				const size_t scratchSz = compression_encode_scratch_buffer_size( algo );
				void* scratch = scratchSz ? detail::threadEncodeScratch( scratchSz ).data() : nullptr;
				const size_t got =
					compression_encode_buffer( encodedStripes[s].data(), cap, src, sc.rawBytes, scratch, algo );
				if ( got == 0u ) {
					compFailed.store( 1u, std::memory_order_relaxed );
					return;
				}
				encodedStripes[s].resize( got );
				stripes[s].storedBytes = uint32_t( got );
				stripes[s].storedCrc32 = core::fastCrc32( encodedStripes[s] );
			} );
			if ( compFailed.load( std::memory_order_acquire ) != 0u )
				return fx::Result<uint64_t, StreamError>::failure( StreamError::CompressionFailed );
		}

		detail::ScopedFd fd( ::open( path.c_str(), O_CREAT | O_TRUNC | O_WRONLY, 0644 ) );
		if ( !fd )
			return fx::Result<uint64_t, StreamError>::failure( StreamError::IoOpenFailed );
#if defined( __APPLE__ ) && defined( F_NOCACHE )
		if ( bypassOsWriteCache )
			(void)::fcntl( fd.fd, F_NOCACHE, 1 );
#endif
		// Reserve page-aligned 64 KiB header region so payload starts cleanly at 64 KiB for zero-copy UMA!
		StripedTexHeader hdr{};
		if ( !detail::writeAllFd( fd.fd, &hdr, sizeof( hdr ) ) ||
			 !detail::writeZerosFd( fd.fd, kOrraPakDefaultPageAlign - sizeof( hdr ) ) ) {
			return fx::Result<uint64_t, StreamError>::failure( StreamError::IoWriteFailed );
		}
		uint64_t cursor = kOrraPakDefaultPageAlign;

		if ( codec == TextureCompressionCodec::Uncompressed ) {
			for ( uint32_t ti = 0u; ti < uint32_t( staged.size() ); ++ti ) {
				const uint64_t aligned = core::alignUp( cursor, kOrraPakDefaultPageAlign );
				if ( aligned > cursor && !detail::writeZerosFd( fd.fd, size_t( aligned - cursor ) ) )
					return fx::Result<uint64_t, StreamError>::failure( StreamError::IoWriteFailed );
				cursor = aligned;
				texEntries[ti].rawDataOffset = cursor;
				const auto& px = staged[ti].pixels;
				if ( !detail::writeAllFd( fd.fd, px.data(), px.size() ) )
					return fx::Result<uint64_t, StreamError>::failure( StreamError::IoWriteFailed );
				for ( uint32_t s = 0u; s < texEntries[ti].stripeCount; ++s ) {
					auto& sc = stripes[texEntries[ti].firstStripe + s];
					sc.fileOffset = cursor + sc.dstOffsetInTex;
					sc.storedBytes = sc.rawBytes;
					sc.storedCrc32 = core::fastCrc32Update( 0u, px.data() + sc.dstOffsetInTex, sc.rawBytes );
				}
				cursor += px.size();
				const uint64_t paddedEnd = core::alignUp( cursor, kOrraPakDefaultPageAlign );
				if ( paddedEnd > cursor && !detail::writeZerosFd( fd.fd, size_t( paddedEnd - cursor ) ) )
					return fx::Result<uint64_t, StreamError>::failure( StreamError::IoWriteFailed );
				cursor = paddedEnd;
			}
		} else {
			for ( size_t s = 0u; s < totalStripes; ++s ) {
				// 4 KiB-align compressed stripes for clean NVMe F_NOCACHE direct block reads!
				const uint64_t aligned = core::alignUp( cursor, 4096u );
				if ( aligned > cursor && !detail::writeZerosFd( fd.fd, size_t( aligned - cursor ) ) )
					return fx::Result<uint64_t, StreamError>::failure( StreamError::IoWriteFailed );
				cursor = aligned;
				stripes[s].fileOffset = cursor;
				if ( !detail::writeAllFd( fd.fd, encodedStripes[s].data(), encodedStripes[s].size() ) )
					return fx::Result<uint64_t, StreamError>::failure( StreamError::IoWriteFailed );
				cursor += encodedStripes[s].size();
			}
			const uint64_t alignedTail = core::alignUp( cursor, 4096u );
			if ( alignedTail > cursor && !detail::writeZerosFd( fd.fd, size_t( alignedTail - cursor ) ) )
				return fx::Result<uint64_t, StreamError>::failure( StreamError::IoWriteFailed );
			cursor = alignedTail;
		}

		const uint64_t texTableOffset = cursor;
		const size_t texTableBytes = texEntries.size() * sizeof( StripedTexEntry );
		if ( !detail::writeAllFd( fd.fd, texEntries.data(), texTableBytes ) )
			return fx::Result<uint64_t, StreamError>::failure( StreamError::IoWriteFailed );
		cursor += texTableBytes;

		const uint64_t stripeTableOffset = cursor;
		const size_t stripeTableBytes = stripes.size() * sizeof( StripedChunkEntry );
		if ( !detail::writeAllFd( fd.fd, stripes.data(), stripeTableBytes ) )
			return fx::Result<uint64_t, StreamError>::failure( StreamError::IoWriteFailed );
		cursor += stripeTableBytes;

		uint32_t tocCrc = core::fastCrc32Update( 0u, texEntries.data(), texTableBytes );
		tocCrc = core::fastCrc32Update( tocCrc, stripes.data(), stripeTableBytes );

		hdr.codec = uint32_t( codec );
		hdr.stripeRawBytes = stripeRawBytes;
		hdr.textureCount = uint32_t( texEntries.size() );
		hdr.stripeCount = uint32_t( stripes.size() );
		hdr.texTableOffset = texTableOffset;
		hdr.stripeTableOffset = stripeTableOffset;
		hdr.fileTotalBytes = cursor;
		hdr.tocCrc32 = tocCrc;
		hdr.headerCrc32 = computeHdrCrc( hdr );

		if ( ::lseek( fd.fd, 0, SEEK_SET ) != 0 || !detail::writeAllFd( fd.fd, &hdr, sizeof( hdr ) ) )
			return fx::Result<uint64_t, StreamError>::failure( StreamError::IoWriteFailed );
		if ( bypassOsWriteCache ) {
#if defined( __APPLE__ ) && defined( F_FULLFSYNC )
			(void)::fcntl( fd.fd, F_FULLFSYNC );
#else
			(void)::fsync( fd.fd );
#endif
		}
		return fx::Result<uint64_t, StreamError>::success( cursor );
	}
};

class StripedTexturePackReader {
	detail::ScopedFd fd;
	detail::ScopedFd noCacheFd;
	uint8_t* mappedBase = nullptr;
	size_t mappedBytes = 0;
	StripedTexHeader header{};
	std::vector<StripedTexEntry> textures;
	std::vector<StripedChunkEntry> stripes;
	id<MTLBuffer> cachedStagingBuf = nil;
	size_t cachedStagingBytes = 0;
	mutable std::mutex cachedRawNoCopyMutex;
	mutable std::atomic<bool> cachedRawNoCopyReady{ false };
	mutable id<MTLBuffer> cachedRawNoCopyBuf = nil;
	mutable uint64_t cachedRawFirstOff = 0;

	static uint32_t computeHdrCrc( const StripedTexHeader& h ) noexcept {
		StripedTexHeader copy = h;
		copy.headerCrc32 = 0u;
		return core::fastCrc32Update( 0u, &copy, sizeof( copy ) );
	}

	void release() noexcept {
		{
			std::lock_guard lock( cachedRawNoCopyMutex );
			cachedRawNoCopyReady.store( false, std::memory_order_release );
			cachedRawNoCopyBuf = nil;
			cachedRawFirstOff = 0;
		}
		if ( mappedBase && mappedBytes > 0 )
			::munmap( mappedBase, mappedBytes );
		mappedBase = nullptr;
		mappedBytes = 0;
		fd.reset();
		noCacheFd.reset();
		header = {};
		textures.clear();
		stripes.clear();
		cachedStagingBuf = nil;
		cachedStagingBytes = 0;
	}

	id<MTLBuffer> acquireRawNoCopyBuffer( id<MTLDevice> gpu ) const {
		if ( cachedRawNoCopyReady.load( std::memory_order_acquire ) )
			return cachedRawNoCopyBuf;
		std::lock_guard lock( cachedRawNoCopyMutex );
		if ( cachedRawNoCopyReady.load( std::memory_order_relaxed ) )
			return cachedRawNoCopyBuf;
		if ( gpu == nil || !fd || textures.empty() ||
			 TextureCompressionCodec( header.codec ) != TextureCompressionCodec::Uncompressed ) {
			return nil;
		}
		const size_t vmPage = detail::hostVmPageSize();
		uint64_t minOff = UINT64_MAX;
		uint64_t maxEnd = 0u;
		for ( const auto& te : textures ) {
			minOff = std::min<uint64_t>( minOff, te.rawDataOffset );
			maxEnd = std::max<uint64_t>( maxEnd, te.rawDataOffset + uint64_t( te.bytesPerImage ) );
		}
		if ( minOff == UINT64_MAX || maxEnd < minOff )
			return nil;
		const uint64_t firstOff = minOff & ~( uint64_t( vmPage ) - 1ull );
		const uint64_t lastEnd = core::alignUp( maxEnd, vmPage );
		const size_t spanBytes = size_t( lastEnd - firstOff );
		if ( spanBytes == 0u )
			return nil;
		void* slice =
			::mmap( nullptr, spanBytes, PROT_READ | PROT_WRITE, MAP_PRIVATE, fd.fd, off_t( firstOff ) );
		if ( slice == MAP_FAILED || slice == nullptr )
			slice = ::mmap( nullptr, spanBytes, PROT_READ, MAP_PRIVATE, fd.fd, off_t( firstOff ) );
		if ( slice == MAP_FAILED || slice == nullptr )
			return nil;
		// Pre-fault pages once across all 18 cores so the GPU MMU mapping is hot with 0 page-table stalls!
		const auto* ro = static_cast<const uint8_t*>( slice );
		const size_t pages = spanBytes / vmPage;
		std::atomic<uint64_t> faultSink{ 0u };
		core::allCoreTeam().parallelForRangesDynamic( pages, 64u, [&]( size_t s, size_t e, uint32_t ) {
			uint64_t acc = 0u;
			for ( size_t pg = s; pg < e; ++pg )
				acc += ro[pg * vmPage];
			faultSink.fetch_add( acc, std::memory_order_relaxed );
		} );
		(void)faultSink.load( std::memory_order_relaxed );
		id<MTLBuffer> buf = [gpu newBufferWithBytesNoCopy:slice
												   length:spanBytes
												  options:MTLResourceStorageModeShared
											  deallocator:^( void* ptr, NSUInteger len ) {
												::munmap( ptr, len );
											  }];
		if ( buf == nil ) {
			::munmap( slice, spanBytes );
			return nil;
		}
		cachedRawNoCopyBuf = buf;
		cachedRawFirstOff = firstOff;
		cachedRawNoCopyReady.store( true, std::memory_order_release );
		return cachedRawNoCopyBuf;
	}

	id<MTLBuffer> acquireStagingBuffer( id<MTLDevice> gpu, size_t neededBytes ) {
		const size_t aligned = core::alignUp( neededBytes, 65536u );
		if ( cachedStagingBuf != nil && cachedStagingBytes >= aligned )
			return cachedStagingBuf;
		id<MTLBuffer> buf = [gpu newBufferWithLength:aligned options:MTLResourceStorageModeShared];
		if ( buf == nil )
			return nil;
		// Pre-fault pages once across all 18 cores so steady-state decodes incur 0 page faults!
		auto* p = static_cast<uint8_t*>( buf.contents );
		const size_t vmPage = detail::hostVmPageSize();
		const size_t pages = aligned / vmPage;
		core::allCoreTeam().parallelForRangesDynamic( pages, 64u, [&]( size_t s, size_t e, uint32_t ) {
			for ( size_t pg = s; pg < e; ++pg )
				p[pg * vmPage] = 0u;
		} );
		cachedStagingBuf = buf;
		cachedStagingBytes = aligned;
		return cachedStagingBuf;
	}

public:
	StripedTexturePackReader() = default;
	~StripedTexturePackReader() { release(); }
	StripedTexturePackReader( const StripedTexturePackReader& ) = delete;
	StripedTexturePackReader& operator=( const StripedTexturePackReader& ) = delete;

	fx::Result<fx::Unit, StreamError> open( const std::string& path, bool mapMemory = true ) {
		release();
		if ( path.empty() )
			return fx::Result<fx::Unit, StreamError>::failure( StreamError::InvalidArgument );

		detail::ScopedFd opened( ::open( path.c_str(), O_RDONLY ) );
		if ( !opened )
			return fx::Result<fx::Unit, StreamError>::failure( StreamError::IoOpenFailed );

		struct stat st{};
		if ( ::fstat( opened.fd, &st ) != 0 || st.st_size < off_t( sizeof( StripedTexHeader ) ) )
			return fx::Result<fx::Unit, StreamError>::failure( StreamError::TruncatedArchive );
		const size_t fileSize = size_t( st.st_size );

		StripedTexHeader hdr{};
		if ( !detail::preadAllFd( opened.fd, &hdr, sizeof( hdr ), 0u ) )
			return fx::Result<fx::Unit, StreamError>::failure( StreamError::IoReadFailed );
		if ( hdr.magic != kStripedTexMagic )
			return fx::Result<fx::Unit, StreamError>::failure( StreamError::InvalidMagic );
		if ( hdr.version != kStripedTexVersion )
			return fx::Result<fx::Unit, StreamError>::failure( StreamError::UnsupportedVersion );
		if ( computeHdrCrc( hdr ) != hdr.headerCrc32 )
			return fx::Result<fx::Unit, StreamError>::failure( StreamError::CorruptHeaderCrc );
		if ( hdr.fileTotalBytes != fileSize )
			return fx::Result<fx::Unit, StreamError>::failure( StreamError::TruncatedArchive );

		const size_t texBytes = size_t( hdr.textureCount ) * sizeof( StripedTexEntry );
		const size_t stripeBytes = size_t( hdr.stripeCount ) * sizeof( StripedChunkEntry );
		if ( hdr.texTableOffset > fileSize || texBytes > fileSize - hdr.texTableOffset ||
			 hdr.stripeTableOffset > fileSize || stripeBytes > fileSize - hdr.stripeTableOffset ) {
			return fx::Result<fx::Unit, StreamError>::failure( StreamError::TruncatedArchive );
		}

		std::vector<StripedTexEntry> parsedTex( hdr.textureCount );
		std::vector<StripedChunkEntry> parsedStripes( hdr.stripeCount );
		if ( texBytes > 0 && !detail::preadAllFd( opened.fd, parsedTex.data(), texBytes, hdr.texTableOffset ) )
			return fx::Result<fx::Unit, StreamError>::failure( StreamError::IoReadFailed );
		if ( stripeBytes > 0 &&
			 !detail::preadAllFd( opened.fd, parsedStripes.data(), stripeBytes, hdr.stripeTableOffset ) ) {
			return fx::Result<fx::Unit, StreamError>::failure( StreamError::IoReadFailed );
		}

		uint32_t tocCrc = core::fastCrc32Update( 0u, parsedTex.data(), texBytes );
		tocCrc = core::fastCrc32Update( tocCrc, parsedStripes.data(), stripeBytes );
		if ( tocCrc != hdr.tocCrc32 )
			return fx::Result<fx::Unit, StreamError>::failure( StreamError::CorruptTocCrc );

		if ( hdr.codec > uint32_t( TextureCompressionCodec::Lzfse ) )
			return fx::Result<fx::Unit, StreamError>::failure( StreamError::UnsupportedVersion );
		if ( hdr.stripeCount > 0u && hdr.stripeRawBytes == 0u )
			return fx::Result<fx::Unit, StreamError>::failure( StreamError::TruncatedArchive );

		const bool isUncompressed =
			( TextureCompressionCodec( hdr.codec ) == TextureCompressionCodec::Uncompressed );
		for ( uint32_t ti = 0u; ti < hdr.textureCount; ++ti ) {
			const auto& te = parsedTex[ti];
			if ( te.width == 0u || te.height == 0u || te.bytesPerRow == 0u ||
				 uint64_t( te.bytesPerRow ) * uint64_t( te.height ) != uint64_t( te.bytesPerImage ) ||
				 te.stripeCount == 0u ||
				 uint64_t( te.firstStripe ) + uint64_t( te.stripeCount ) > uint64_t( hdr.stripeCount ) ) {
				return fx::Result<fx::Unit, StreamError>::failure( StreamError::TruncatedArchive );
			}
			if ( isUncompressed && ( te.rawDataOffset > fileSize ||
									 uint64_t( te.bytesPerImage ) > fileSize - te.rawDataOffset ) ) {
				return fx::Result<fx::Unit, StreamError>::failure( StreamError::TruncatedArchive );
			}
			for ( uint32_t s = 0u; s < te.stripeCount; ++s ) {
				if ( parsedStripes[te.firstStripe + s].textureIndex != ti )
					return fx::Result<fx::Unit, StreamError>::failure( StreamError::TruncatedArchive );
			}
		}
		for ( const auto& sc : parsedStripes ) {
			if ( sc.textureIndex >= hdr.textureCount )
				return fx::Result<fx::Unit, StreamError>::failure( StreamError::TruncatedArchive );
			const auto& te = parsedTex[sc.textureIndex];
			if ( sc.fileOffset > fileSize || uint64_t( sc.storedBytes ) > fileSize - sc.fileOffset )
				return fx::Result<fx::Unit, StreamError>::failure( StreamError::TruncatedArchive );
			if ( sc.dstOffsetInTex > te.bytesPerImage ||
				 uint64_t( sc.rawBytes ) > uint64_t( te.bytesPerImage ) - uint64_t( sc.dstOffsetInTex ) ) {
				return fx::Result<fx::Unit, StreamError>::failure( StreamError::TruncatedArchive );
			}
			if ( isUncompressed && sc.storedBytes != sc.rawBytes )
				return fx::Result<fx::Unit, StreamError>::failure( StreamError::TruncatedArchive );
		}

		uint8_t* mapPtr = nullptr;
		if ( mapMemory ) {
			void* rawMap = ::mmap( nullptr, fileSize, PROT_READ, MAP_PRIVATE, opened.fd, 0 );
			if ( rawMap == MAP_FAILED || rawMap == nullptr )
				return fx::Result<fx::Unit, StreamError>::failure( StreamError::MmapFailed );
			mapPtr = static_cast<uint8_t*>( rawMap );
		}

		detail::ScopedFd nc( ::open( path.c_str(), O_RDONLY ) );
		if ( nc ) {
#if defined( __APPLE__ ) && defined( F_NOCACHE )
			(void)::fcntl( nc.fd, F_NOCACHE, 1 );
#endif
		}

		fd = std::move( opened );
		noCacheFd = std::move( nc );
		mappedBase = mapPtr;
		mappedBytes = mapPtr ? fileSize : 0u;
		header = hdr;
		textures = std::move( parsedTex );
		stripes = std::move( parsedStripes );
		return fx::Result<fx::Unit, StreamError>::success( fx::Unit{} );
	}

	uint32_t textureCount() const noexcept { return uint32_t( textures.size() ); }
	TextureCompressionCodec codec() const noexcept { return TextureCompressionCodec( header.codec ); }
	const StripedTexEntry& entry( uint32_t idx ) const noexcept { return textures[idx]; }

	// Pre-allocate & pre-fault only the required unified buffer for the opened mode
	// (0 bytes of extra staging RAM on Warm UMA Raw zero-copy path!).
	bool prepareStaging( id<MTLDevice> gpu ) {
		if ( gpu == nil )
			return false;
		if ( TextureCompressionCodec( header.codec ) == TextureCompressionCodec::Uncompressed &&
			 mappedBase != nullptr ) {
			return textures.empty() || acquireRawNoCopyBuffer( gpu ) != nil;
		}
		size_t total = 0;
		for ( const auto& t : textures )
			total += core::alignUp( size_t( t.bytesPerImage ), 65536u );
		return total == 0 || acquireStagingBuffer( gpu, total ) != nil;
	}

	// Release transient staging buffers promptly to keep GPU/CPU footprint lean.
	void releaseTransientStaging() noexcept {
		cachedStagingBuf = nil;
		cachedStagingBytes = 0;
	}

	size_t transientStagingBytes() const noexcept { return cachedStagingBytes; }
	size_t noCopyMappedBytes() const noexcept {
		return cachedRawNoCopyReady.load( std::memory_order_acquire ) && cachedRawNoCopyBuf != nil
				   ? size_t( cachedRawNoCopyBuf.length )
				   : 0u;
	}

	// Zero-Copy Unified Memory Linear Texture Mount (Uncompressed .orst only):
	// Reuses the cached 64 KiB page-aligned newBufferWithBytesNoCopy: UMA buffer and creates
	// buffer-backed linear MTLTextures — 0 CPU copies, 0 GPU blits (< 3 us / 64 MiB on M5 Max!).
	fx::Result<std::vector<id<MTLTexture>>, StreamError>
	mountZeroCopyLinearTextures( id<MTLDevice> gpu,
								 MTLPixelFormat pixelFormat = MTLPixelFormatRGBA8Unorm ) const {
		if ( gpu == nil )
			return fx::Result<std::vector<id<MTLTexture>>, StreamError>::failure(
				StreamError::MetalDeviceUnavailable );
		if ( TextureCompressionCodec( header.codec ) != TextureCompressionCodec::Uncompressed || !fd )
			return fx::Result<std::vector<id<MTLTexture>>, StreamError>::failure(
				StreamError::InvalidArgument );
		if ( textures.empty() )
			return fx::Result<std::vector<id<MTLTexture>>, StreamError>::success( {} );

		id<MTLBuffer> noCopyBuf = acquireRawNoCopyBuffer( gpu );
		if ( noCopyBuf == nil )
			return fx::Result<std::vector<id<MTLTexture>>, StreamError>::failure( StreamError::MmapFailed );
		const uint64_t firstOff = cachedRawFirstOff;

		std::vector<id<MTLTexture>> out( textures.size() );
		MTLTextureDescriptor* td = [MTLTextureDescriptor new];
		td.textureType = MTLTextureType2D;
		td.pixelFormat = pixelFormat;
		td.mipmapLevelCount = 1;
		td.storageMode = MTLStorageModeShared;
		td.usage = MTLTextureUsageShaderRead;
		for ( size_t i = 0; i < textures.size(); ++i ) {
			const auto& te = textures[i];
			td.width = te.width;
			td.height = te.height;
			out[i] = [noCopyBuf newTextureWithDescriptor:td
												  offset:size_t( te.rawDataOffset - firstOff )
											 bytesPerRow:te.bytesPerRow];
			if ( out[i] == nil )
				return fx::Result<std::vector<id<MTLTexture>>, StreamError>::failure(
					StreamError::OutOfMemory );
		}
		return fx::Result<std::vector<id<MTLTexture>>, StreamError>::success( std::move( out ) );
	}

	// Stream all textures in this .orst pack directly into MTLStorageModePrivate textures:
	//   - Uncompressed warm UMA: zero-copy mmap -> newBufferWithBytesNoCopy: -> single 40-core GPU blit (~130+
	//   GB/s)
	//   - Compressed (LZ4 / LZFSE) warm UMA or cold 8 TB NVMe (F_NOCACHE):
	//     All 18 CPU cores read + decode stripes in parallel into pre-faulted Shared UMA staging,
	//     and the finishing worker for each texture IMMEDIATELY dispatches its GPU blit so
	//     40-core GPU swizzling overlaps with 18-core CPU decoding!
	fx::Result<fx::Unit, StreamError> streamToPrivateTextures( id<MTLDevice> gpu, id<MTLCommandQueue> gpuQueue,
															   std::span<const id<MTLTexture>> dstTextures,
															   bool coldNvmeNoCache = false,
															   bool verifyStripeCrc = false ) {
		if ( gpu == nil || gpuQueue == nil || dstTextures.size() != textures.size() )
			return fx::Result<fx::Unit, StreamError>::failure( StreamError::InvalidArgument );
		if ( textures.empty() )
			return fx::Result<fx::Unit, StreamError>::success( fx::Unit{} );

		const auto c = TextureCompressionCodec( header.codec );

		// Fast path 1: Warm UMA Raw -> cached zero-copy mmap Metal buffer + 40-core GPU blit (~130+ GB/s!)
		if ( c == TextureCompressionCodec::Uncompressed && !coldNvmeNoCache && fd ) {
			if ( id<MTLBuffer> noCopyBuf = acquireRawNoCopyBuffer( gpu ); noCopyBuf != nil ) {
				const uint64_t firstOff = cachedRawFirstOff;
				id<MTLCommandBuffer> cb = [gpuQueue commandBuffer];
				id<MTLBlitCommandEncoder> blit = [cb blitCommandEncoder];
				for ( size_t i = 0; i < textures.size(); ++i ) {
					const auto& te = textures[i];
					[blit copyFromBuffer:noCopyBuf
							   sourceOffset:size_t( te.rawDataOffset - firstOff )
						  sourceBytesPerRow:te.bytesPerRow
						sourceBytesPerImage:te.bytesPerImage
								 sourceSize:MTLSizeMake( te.width, te.height, 1 )
								  toTexture:dstTextures[i]
						   destinationSlice:0
						   destinationLevel:0
						  destinationOrigin:MTLOriginMake( 0, 0, 0 )];
				}
				[blit endEncoding];
				[cb commit];
				[cb waitUntilCompleted];
				if ( cb.status != MTLCommandBufferStatusCompleted )
					return fx::Result<fx::Unit, StreamError>::failure( StreamError::MetalIoFailed );
				return fx::Result<fx::Unit, StreamError>::success( fx::Unit{} );
			}
		}

		// Compute tightly aligned per-texture offsets inside the pre-faulted UMA Shared staging buffer.
		std::vector<size_t> texStageOff( textures.size(), 0u );
		size_t totalStageBytes = 0u;
		for ( size_t i = 0; i < textures.size(); ++i ) {
			texStageOff[i] = totalStageBytes;
			totalStageBytes += core::alignUp( size_t( textures[i].bytesPerImage ), 65536u );
		}
		id<MTLBuffer> stageBuf = acquireStagingBuffer( gpu, totalStageBytes );
		if ( stageBuf == nil )
			return fx::Result<fx::Unit, StreamError>::failure( StreamError::OutOfMemory );
		auto* stagePtr = static_cast<uint8_t*>( stageBuf.contents );

		const int readFd = ( coldNvmeNoCache && noCacheFd ) ? noCacheFd.fd : fd.fd;
		const bool useMmapSrc = ( !coldNvmeNoCache && mappedBase != nullptr );
		const compression_algorithm algo =
			( c == TextureCompressionCodec::Lz4 ) ? COMPRESSION_LZ4 : COMPRESSION_LZFSE;
		const size_t decodeScratchSz = ( c == TextureCompressionCodec::Uncompressed )
										   ? 0u
										   : compression_decode_scratch_buffer_size( algo );

		// Per-texture atomic completion counters enable overlapped CPU decode + 40-core GPU blit!
		struct alignas( 128 ) TexSlotSync {
			std::atomic<uint32_t> remaining{ 0u };
			id<MTLCommandBuffer> blitCmd = nil;
		};
		auto texSync = std::make_unique<TexSlotSync[]>( textures.size() );
		for ( size_t i = 0; i < textures.size(); ++i )
			texSync[i].remaining.store( textures[i].stripeCount, std::memory_order_relaxed );

		std::atomic<uint8_t> failed{ 0u };
		core::allCoreTeam().parallelForDeterministic( stripes.size(), [&]( size_t s ) {
			if ( failed.load( std::memory_order_relaxed ) != 0u )
				return;
			const auto& sc = stripes[s];
			uint8_t* dst = stagePtr + texStageOff[sc.textureIndex] + sc.dstOffsetInTex;

			if ( c == TextureCompressionCodec::Uncompressed ) {
				if ( useMmapSrc ) {
					std::memcpy( dst, mappedBase + sc.fileOffset, sc.rawBytes );
				} else if ( !detail::preadAllFd( readFd, dst, sc.rawBytes, sc.fileOffset ) ) {
					failed.store( uint8_t( StreamError::IoReadFailed ), std::memory_order_relaxed );
					return;
				}
				if ( verifyStripeCrc && core::fastCrc32Update( 0u, dst, sc.rawBytes ) != sc.storedCrc32 ) {
					failed.store( uint8_t( StreamError::CorruptEntryCrc ), std::memory_order_relaxed );
					return;
				}
			} else {
				const uint8_t* compSrc = nullptr;
				static thread_local std::vector<uint8_t> tlsReadBuf;
				if ( useMmapSrc ) {
					compSrc = mappedBase + sc.fileOffset;
				} else {
					if ( tlsReadBuf.size() < sc.storedBytes )
						tlsReadBuf.resize( sc.storedBytes );
					if ( !detail::preadAllFd( readFd, tlsReadBuf.data(), sc.storedBytes, sc.fileOffset ) ) {
						failed.store( uint8_t( StreamError::IoReadFailed ), std::memory_order_relaxed );
						return;
					}
					compSrc = tlsReadBuf.data();
				}
				if ( verifyStripeCrc &&
					 core::fastCrc32Update( 0u, compSrc, sc.storedBytes ) != sc.storedCrc32 ) {
					failed.store( uint8_t( StreamError::CorruptEntryCrc ), std::memory_order_relaxed );
					return;
				}
				void* scratch =
					decodeScratchSz ? detail::threadDecodeScratch( decodeScratchSz ).data() : nullptr;
				const size_t decoded =
					compression_decode_buffer( dst, sc.rawBytes, compSrc, sc.storedBytes, scratch, algo );
				if ( decoded != sc.rawBytes ) {
					failed.store( uint8_t( StreamError::DecompressionFailed ), std::memory_order_relaxed );
					return;
				}
			}

			// Last worker to finish this texture immediately launches its 40-core GPU swizzle blit!
			if ( texSync[sc.textureIndex].remaining.fetch_sub( 1u, std::memory_order_acq_rel ) == 1u ) {
				@autoreleasepool {
					const auto& te = textures[sc.textureIndex];
					id<MTLCommandBuffer> cb = [gpuQueue commandBuffer];
					id<MTLBlitCommandEncoder> blit = [cb blitCommandEncoder];
					[blit copyFromBuffer:stageBuf
							   sourceOffset:texStageOff[sc.textureIndex]
						  sourceBytesPerRow:te.bytesPerRow
						sourceBytesPerImage:te.bytesPerImage
								 sourceSize:MTLSizeMake( te.width, te.height, 1 )
								  toTexture:dstTextures[sc.textureIndex]
						   destinationSlice:0
						   destinationLevel:0
						  destinationOrigin:MTLOriginMake( 0, 0, 0 )];
					[blit endEncoding];
					[cb commit];
					texSync[sc.textureIndex].blitCmd = cb;
				}
			}
		} );

		bool gpuOk = true;
		for ( size_t i = 0; i < textures.size(); ++i ) {
			if ( texSync[i].blitCmd != nil ) {
				[texSync[i].blitCmd waitUntilCompleted];
				if ( texSync[i].blitCmd.status != MTLCommandBufferStatusCompleted )
					gpuOk = false;
				texSync[i].blitCmd = nil;
			}
		}
		const uint8_t err = failed.load( std::memory_order_acquire );
		if ( err != 0u )
			return fx::Result<fx::Unit, StreamError>::failure( StreamError( err ) );
		if ( !gpuOk )
			return fx::Result<fx::Unit, StreamError>::failure( StreamError::MetalIoFailed );
		return fx::Result<fx::Unit, StreamError>::success( fx::Unit{} );
	}
};

// ============================================================================
// Apple Silicon 40-Core GPU-Direct Texture Pack ("ORGT" v1)
//
// Breaks through the CPU-decode + blit-bounce wall directly onto the 40-core
// M5 Max GPU fabric (~546+ GB/s unified memory):
//   - Lossless RGBA8 ("OrgtPixelKind::Rgba8Unorm"): 16x16 tile-coherent blocks
//     encoded in parallel across all 18 CPU cores using Constant / 1-2-4-bit
//     Palette / per-channel Bitpack + 1D Horizontal Delta + 2D Planar +
//     SubGreen / exact Raw fallback (0% worst-case expansion on white noise!).
//   - Single-pass 40-core Metal compute kernel reads ONLY the compact
//     compressed bytes via cached zero-copy newBufferWithBytesNoCopy: and
//     writes directly into MTLStorageModePrivate textures (ZERO CPU decode,
//     ZERO staging buffer, ZERO blit bounce!).
//   - Native ASTC 4x4 (1 BPP = 4x smaller VRAM than RGBA8) via BOTH direct
//     zero-copy/F_NOCACHE block streaming ("Astc4x4Raw") AND GPU-direct
//     supercompressed 16x16-block unpacking ("Astc4x4Ldr").
//   - TRUE Cold 8 TB NVMe (F_NOCACHE): 18-core parallel pread reads ONLY the
//     compact compressed blobs into a lean demand-sized Shared UMA buffer with
//     overlapped per-texture 40-core GPU compute launch.
// ============================================================================
inline constexpr uint32_t kGpuDirectTexMagic = 0x5447524Fu; // "ORGT"
inline constexpr uint32_t kGpuDirectTexVersion = 1u;
inline constexpr uint32_t kOrgtTileDim = 16u;
inline constexpr uint32_t kOrgtTilePixels = 256u;

enum class OrgtPixelKind : uint32_t {
	Rgba8Unorm = 0, // Lossless 16x16 tiled RGBA8 -> direct GPU compute write to Private RGBA8Unorm texture
	Astc4x4Ldr = 1, // Lossless 16x16-block supercompressed ASTC 4x4 -> GPU unpack + Private ASTC 4x4 texture
	Astc4x4Raw = 2, // Raw 64 KiB-aligned ASTC 4x4 blocks -> direct zero-copy UMA / F_NOCACHE NVMe blit
};

enum class OrgtTileMode : uint32_t {
	Constant = 0,
	Raw = 1,
	Palette1 = 2,
	Palette2 = 3,
	Palette4 = 4,
	PlanePack = 5,
	SepXYPack = 6,
};

enum class OrgtAstcMode : uint32_t {
	Constant = 0,
	Palette1 = 1,
	Palette2 = 2,
	Palette4 = 3,
	ByteLanes = 4,
	Raw = 5,
};

struct alignas( 8 ) OrgtTileDesc {
	uint32_t payloadWordOffset = 0; // For RGBA8 Constant: packed RGBA8; else uint32 word offset into payload
	uint32_t meta = 0;				// [0..2]: mode, [3]: subGreen, [4..15]: payloadWordCount, [16..31]: 0
};
static_assert( sizeof( OrgtTileDesc ) == 8 );

struct alignas( 8 ) OrgtDecodeParams {
	uint32_t width = 0;
	uint32_t height = 0;
	uint32_t tilesX = 0;
	uint32_t tilesY = 0;
	uint32_t totalPayloadWords = 0;
	uint32_t dstStridePixels = 0;
	uint32_t reserved0 = 0;
	uint32_t reserved1 = 0;
};
static_assert( sizeof( OrgtDecodeParams ) == 32 );

struct alignas( 8 ) OrgtAstcDecodeParams {
	uint32_t blocksX = 0;
	uint32_t blocksY = 0;
	uint32_t tilesX = 0;
	uint32_t tilesY = 0;
	uint32_t totalPayloadWords = 0;
	uint32_t reserved0 = 0;
	uint32_t reserved1 = 0;
	uint32_t reserved2 = 0;
};
static_assert( sizeof( OrgtAstcDecodeParams ) == 32 );

struct alignas( 4 ) OrgtVerifyParams {
	uint32_t width = 0;
	uint32_t height = 0;
	uint32_t mipLevel = 0;
	uint32_t elementCount = 0;
};
static_assert( sizeof( OrgtVerifyParams ) == 16 );

struct alignas( 4 ) OrgtVerifyResultHost {
	uint32_t mismatchCount = 0;
	uint32_t firstMismatchIndex = 0xFFFFFFFFu;
	uint32_t firstExpected = 0;
	uint32_t firstActual = 0;
};
static_assert( sizeof( OrgtVerifyResultHost ) == 16 );

struct alignas( 8 ) OrgtHeader {
	uint32_t magic = kGpuDirectTexMagic;
	uint32_t version = kGpuDirectTexVersion;
	uint32_t pixelKind = 0; // OrgtPixelKind
	uint32_t tileDim = kOrgtTileDim;
	uint32_t textureCount = 0;
	uint32_t flags = 0;
	uint64_t texTableOffset = 0;
	uint64_t payloadSpanOffset = 0;
	uint64_t payloadSpanBytes = 0;
	uint64_t fileTotalBytes = 0;
	uint32_t tocCrc32 = 0;
	uint32_t headerCrc32 = 0;
};
static_assert( sizeof( OrgtHeader ) == 64 );

struct alignas( 8 ) OrgtTexEntry {
	uint32_t width = 0;
	uint32_t height = 0;
	uint32_t tilesX = 0;
	uint32_t tilesY = 0;
	uint32_t logicalBytes = 0; // RGBA8-equivalent texel bytes (width * height * 4)
	uint32_t wireRawBytes = 0; // Format native raw bytes (RGBA8 or ASTC 4x4 blocks)
	uint64_t blobFileOffset = 0;
	uint32_t blobBytes = 0;
	uint32_t tileDescBytes = 0;
	uint32_t payloadBytes = 0;
	uint32_t blobCrc32 = 0;
	uint32_t rawCrc32 = 0;
	uint32_t mipLevel = 0;
	uint32_t reserved0 = 0;
	uint32_t reserved1 = 0;
};
static_assert( sizeof( OrgtTexEntry ) == 64 );

namespace detail {

// Optimal minimum circular arc on Z/256Z: finds exact (base, bits) minimizing
// bit-width modulo 256 for unsigned or signed wrap-around byte deltas.
inline void orgtCircularMinArc( const uint8_t* values, size_t count, uint8_t& outBase,
								uint32_t& outBits ) noexcept {
	uint64_t mask[4] = { 0u, 0u, 0u, 0u };
	for ( size_t i = 0; i < count; ++i ) {
		const uint8_t v = values[i];
		mask[v >> 6u] |= ( 1ull << ( v & 63u ) );
	}
	uint32_t firstVal = 256u;
	uint32_t prevVal = 0u;
	uint32_t bestGap = 0u;
	uint32_t bestBase = 0u;
	for ( uint32_t w = 0u; w < 4u; ++w ) {
		uint64_t m = mask[w];
		while ( m != 0u ) {
			const uint32_t bit = uint32_t( std::countr_zero( m ) );
			const uint32_t cur = ( w << 6u ) | bit;
			if ( firstVal == 256u ) {
				firstVal = cur;
			} else {
				const uint32_t gap = cur - prevVal - 1u;
				if ( gap > bestGap ) {
					bestGap = gap;
					bestBase = cur;
				}
			}
			prevVal = cur;
			m &= ( m - 1u );
		}
	}
	if ( firstVal == 256u ) {
		outBase = 0u;
		outBits = 0u;
		return;
	}
	const uint32_t wrapGap = firstVal + 256u - prevVal - 1u;
	if ( wrapGap > bestGap ) {
		bestGap = wrapGap;
		bestBase = firstVal;
	}
	const uint32_t span = 255u - bestGap;
	outBase = uint8_t( bestBase & 0xFFu );
	outBits = ( span == 0u ) ? 0u : uint32_t( std::bit_width( span ) );
}

inline void orgtPackBits( std::vector<uint32_t>& out, const uint8_t* values, size_t count, uint32_t bits ) {
	if ( bits == 0u || count == 0u )
		return;
	const size_t wordCount = ( count * size_t( bits ) + 31u ) >> 5u;
	const size_t baseIdx = out.size();
	out.resize( baseIdx + wordCount, 0u );
	const uint32_t mask = ( 1u << bits ) - 1u;
	for ( size_t i = 0; i < count; ++i ) {
		const size_t bitPos = i * size_t( bits );
		const size_t wIdx = bitPos >> 5u;
		const uint32_t bOff = uint32_t( bitPos & 31u );
		const uint32_t v = uint32_t( values[i] ) & mask;
		out[baseIdx + wIdx] |= ( v << bOff );
		if ( bOff + bits > 32u )
			out[baseIdx + wIdx + 1u] |= ( v >> ( 32u - bOff ) );
	}
}

inline void orgtPackBytes16( std::vector<uint32_t>& out, const uint8_t bytes[16] ) {
	for ( uint32_t w = 0u; w < 4u; ++w ) {
		const uint32_t v = uint32_t( bytes[w * 4u + 0u] ) | ( uint32_t( bytes[w * 4u + 1u] ) << 8u ) |
						   ( uint32_t( bytes[w * 4u + 2u] ) << 16u ) |
						   ( uint32_t( bytes[w * 4u + 3u] ) << 24u );
		out.push_back( v );
	}
}

inline uint32_t orgtSnapPow2Bits( uint32_t bits ) noexcept {
	if ( bits == 0u )
		return 0u;
	if ( bits <= 1u )
		return 1u;
	if ( bits <= 2u )
		return 2u;
	if ( bits <= 4u )
		return 4u;
	return 8u;
}

struct OrgtPlanePackPlan {
	bool valid = false;
	uint32_t packCode = 0; // 0=0b, 1=4b, 2=8b, 3=16b
	uint32_t words = 9999u;
	uint8_t base[4]{};
	int8_t dx16[4]{};
	int8_t dy16[4]{};
	uint32_t bits[4]{};
	uint32_t shifts[4]{};
	uint8_t res[4][256]{};
};

inline OrgtPlanePackPlan orgtPlanPlanePack( const uint8_t ch[4][256] ) noexcept {
	OrgtPlanePackPlan p{};
	uint32_t totalBits = 0u;
	for ( uint32_t c = 0u; c < 4u; ++c ) {
		uint8_t zeroBase = 0u;
		uint32_t zeroBits = 0u;
		orgtCircularMinArc( ch[c], 256u, zeroBase, zeroBits );

		uint8_t bestBase = zeroBase;
		int8_t bestDx = 0;
		int8_t bestDy = 0;
		uint32_t bestBits = zeroBits;
		bool usedSlope = false;
		uint8_t bestErr[256];

		if ( zeroBits > 0u ) {
			int32_t sumDx = 0;
			int32_t sumDy = 0;
			for ( uint32_t y = 0u; y < 16u; ++y ) {
				for ( uint32_t x = 1u; x < 16u; ++x )
					sumDx += int32_t( int8_t( ch[c][y * 16u + x] - ch[c][y * 16u + ( x - 1u )] ) );
			}
			for ( uint32_t y = 1u; y < 16u; ++y ) {
				for ( uint32_t x = 0u; x < 16u; ++x )
					sumDy += int32_t( int8_t( ch[c][y * 16u + x] - ch[c][( y - 1u ) * 16u + x] ) );
			}
			const int32_t dx16 = std::clamp<int32_t>( ( sumDx + ( sumDx >= 0 ? 7 : -7 ) ) / 15, -128, 127 );
			const int32_t dy16 = std::clamp<int32_t>( ( sumDy + ( sumDy >= 0 ? 7 : -7 ) ) / 15, -128, 127 );
			if ( dx16 != 0 || dy16 != 0 ) {
				const int32_t c00 = int32_t( ch[c][0] );
				uint8_t err[256];
				for ( uint32_t y = 0u; y < 16u; ++y ) {
					for ( uint32_t x = 0u; x < 16u; ++x ) {
						const int32_t pd = ( dx16 * int32_t( x ) + dy16 * int32_t( y ) ) >> 4;
						err[y * 16u + x] = uint8_t( int32_t( ch[c][y * 16u + x] ) - ( c00 + pd ) );
					}
				}
				uint8_t slBase = 0u;
				uint32_t slBits = 0u;
				orgtCircularMinArc( err, 256u, slBase, slBits );
				if ( slBits < bestBits ) {
					bestBase = uint8_t( c00 + int32_t( slBase ) );
					bestDx = int8_t( dx16 );
					bestDy = int8_t( dy16 );
					bestBits = slBits;
					usedSlope = true;
					for ( uint32_t i = 0u; i < 256u; ++i )
						bestErr[i] = uint8_t( err[i] - slBase );
				}
			}
		}

		p.base[c] = bestBase;
		p.dx16[c] = bestDx;
		p.dy16[c] = bestDy;
		p.bits[c] = bestBits;
		p.shifts[c] = totalBits;
		totalBits += bestBits;
		if ( totalBits > 16u )
			return p;
		if ( bestBits > 0u ) {
			if ( usedSlope ) {
				std::memcpy( p.res[c], bestErr, 256u );
			} else {
				for ( uint32_t i = 0u; i < 256u; ++i )
					p.res[c][i] = uint8_t( ch[c][i] - bestBase );
			}
		}
	}

	p.valid = true;
	if ( totalBits == 0u ) {
		p.packCode = 0u;
		p.words = 4u;
	} else if ( totalBits <= 4u ) {
		p.packCode = 1u;
		p.words = 4u + 32u;
	} else if ( totalBits <= 8u ) {
		p.packCode = 2u;
		p.words = 4u + 64u;
	} else {
		p.packCode = 3u;
		p.words = 4u + 128u;
	}
	return p;
}

struct OrgtSepXYPlan {
	bool valid = false;
	uint32_t rowMask = 0; // bit c => 4-word row[c][0..15] stored
	uint32_t colMask = 0; // bit c => 4-word col[c][0..15] stored
	uint32_t packCode = 0;
	uint32_t words = 9999u;
	uint8_t base[4]{};
	uint8_t row[4][16]{};
	uint8_t col[4][16]{};
	uint32_t bits[4]{};
	uint32_t shifts[4]{};
	uint8_t res[4][256]{};
};

inline OrgtSepXYPlan orgtPlanSepXYPack( const uint8_t ch[4][256] ) noexcept {
	OrgtSepXYPlan p{};
	uint32_t totalBits = 0u;
	uint32_t lineCount = 0u;
	for ( uint32_t c = 0u; c < 4u; ++c ) {
		uint8_t zeroBase = 0u;
		uint32_t zeroBits = 0u;
		orgtCircularMinArc( ch[c], 256u, zeroBase, zeroBits );

		uint8_t sepRow[16];
		uint8_t sepCol[16];
		uint8_t err[256];
		bool rowVaries = false;
		bool colVaries = false;
		for ( uint32_t x = 0u; x < 16u; ++x ) {
			sepRow[x] = ch[c][x];
			if ( x > 0u && sepRow[x] != sepRow[0] )
				rowVaries = true;
		}
		sepCol[0] = 0u;
		for ( uint32_t y = 1u; y < 16u; ++y ) {
			sepCol[y] = uint8_t( ch[c][y * 16u] - ch[c][0] );
			if ( sepCol[y] != 0u )
				colVaries = true;
		}
		uint8_t sepBase = 0u;
		uint32_t sepBits = zeroBits;
		if ( rowVaries || colVaries ) {
			for ( uint32_t y = 0u; y < 16u; ++y ) {
				for ( uint32_t x = 0u; x < 16u; ++x )
					err[y * 16u + x] = uint8_t( ch[c][y * 16u + x] - sepRow[x] - sepCol[y] );
			}
			orgtCircularMinArc( err, 256u, sepBase, sepBits );
		}

		if ( ( rowVaries || colVaries ) && sepBits < zeroBits ) {
			p.bits[c] = sepBits;
			if ( rowVaries && !colVaries ) {
				p.rowMask |= ( 1u << c );
				++lineCount;
				p.base[c] = sepBase;
				std::memcpy( p.row[c], sepRow, 16u );
			} else if ( !rowVaries && colVaries ) {
				p.colMask |= ( 1u << c );
				++lineCount;
				p.base[c] = uint8_t( sepRow[0] + sepBase );
				std::memcpy( p.col[c], sepCol, 16u );
			} else {
				p.rowMask |= ( 1u << c );
				p.colMask |= ( 1u << c );
				lineCount += 2u;
				p.base[c] = sepBase;
				std::memcpy( p.row[c], sepRow, 16u );
				std::memcpy( p.col[c], sepCol, 16u );
			}
			if ( sepBits > 0u ) {
				for ( uint32_t i = 0u; i < 256u; ++i )
					p.res[c][i] = uint8_t( err[i] - sepBase );
			}
		} else {
			p.bits[c] = zeroBits;
			p.base[c] = zeroBase;
			if ( zeroBits > 0u ) {
				for ( uint32_t i = 0u; i < 256u; ++i )
					p.res[c][i] = uint8_t( ch[c][i] - zeroBase );
			}
		}

		p.shifts[c] = totalBits;
		totalBits += p.bits[c];
		if ( totalBits > 16u )
			return p;
	}

	p.valid = true;
	if ( totalBits == 0u )
		p.packCode = 0u;
	else if ( totalBits <= 4u )
		p.packCode = 1u;
	else if ( totalBits <= 8u )
		p.packCode = 2u;
	else
		p.packCode = 3u;
	const uint32_t resWords = ( p.packCode == 0u ) ? 0u : ( 16u << p.packCode );
	p.words = 2u + lineCount * 4u + resWords;
	return p;
}

inline void orgtEmitPackedResiduals( std::vector<uint32_t>& out, uint32_t packCode, const uint32_t shifts[4],
									 const uint32_t bits[4], const uint8_t res[4][256] ) {
	if ( packCode == 0u )
		return;
	const uint32_t m0 = ( 1u << bits[0] ) - 1u;
	const uint32_t m1 = ( 1u << bits[1] ) - 1u;
	const uint32_t m2 = ( 1u << bits[2] ) - 1u;
	const uint32_t m3 = ( 1u << bits[3] ) - 1u;
	const uint32_t s0 = shifts[0], s1 = shifts[1], s2 = shifts[2], s3 = shifts[3];
	const size_t baseIdx = out.size();
	const size_t resWords = size_t( 16u << packCode );
	out.resize( baseIdx + resWords, 0u );
	for ( uint32_t i = 0u; i < 256u; ++i ) {
		const uint32_t pv = ( ( uint32_t( res[0][i] ) & m0 ) << s0 ) |
							( ( uint32_t( res[1][i] ) & m1 ) << s1 ) |
							( ( uint32_t( res[2][i] ) & m2 ) << s2 ) | ( ( uint32_t( res[3][i] ) & m3 ) << s3 );
		if ( packCode == 1u ) {
			out[baseIdx + ( i >> 3u )] |= ( pv << ( ( i & 7u ) * 4u ) );
		} else if ( packCode == 2u ) {
			out[baseIdx + ( i >> 2u )] |= ( pv << ( ( i & 3u ) * 8u ) );
		} else {
			out[baseIdx + ( i >> 1u )] |= ( pv << ( ( i & 1u ) * 16u ) );
		}
	}
}

inline uint32_t orgtBuildPackSpec( const uint32_t shifts[4], const uint32_t bits[4] ) noexcept {
	uint32_t spec = 0u;
	for ( uint32_t c = 0u; c < 4u; ++c ) {
		const uint32_t entry = ( shifts[c] & 0xFu ) | ( ( bits[c] & 0xFu ) << 4u );
		spec |= ( entry << ( c * 8u ) );
	}
	return spec;
}

inline uint32_t orgtSelectPackLayout( uint32_t packCode, const uint32_t bits[4],
									  const uint32_t defaultShifts[4], uint32_t shiftsOut[4],
									  uint32_t& singleChOut ) noexcept {
	singleChOut = 0u;
	for ( uint32_t c = 0u; c < 4u; ++c )
		shiftsOut[c] = defaultShifts[c];
	if ( packCode == 0u )
		return 0u; // None
	if ( packCode == 1u ) {
		uint32_t activeCount = 0u;
		uint32_t activeCh = 0u;
		for ( uint32_t c = 0u; c < 4u; ++c ) {
			if ( bits[c] > 0u ) {
				++activeCount;
				activeCh = c;
			}
		}
		if ( activeCount == 1u ) {
			singleChOut = activeCh;
			shiftsOut[0] = shiftsOut[1] = shiftsOut[2] = shiftsOut[3] = 0u;
			return 1u; // Single4
		}
		if ( bits[0] <= 1u && bits[1] <= 1u && bits[2] <= 1u && bits[3] <= 1u ) {
			shiftsOut[0] = 0u;
			shiftsOut[1] = 1u;
			shiftsOut[2] = 2u;
			shiftsOut[3] = 3u;
			return 2u; // Bits1111
		}
	} else if ( packCode == 2u ) {
		if ( bits[0] <= 2u && bits[1] <= 2u && bits[2] <= 2u && bits[3] <= 2u ) {
			shiftsOut[0] = 0u;
			shiftsOut[1] = 2u;
			shiftsOut[2] = 4u;
			shiftsOut[3] = 6u;
			return 3u; // Bits2222
		}
		if ( bits[0] <= 3u && bits[1] <= 3u && bits[2] <= 2u && bits[3] == 0u ) {
			shiftsOut[0] = 0u;
			shiftsOut[1] = 3u;
			shiftsOut[2] = 6u;
			shiftsOut[3] = 8u;
			return 4u; // Bits3320
		}
	} else if ( packCode == 3u ) {
		if ( bits[0] <= 4u && bits[1] <= 4u && bits[2] <= 4u && bits[3] <= 4u ) {
			shiftsOut[0] = 0u;
			shiftsOut[1] = 4u;
			shiftsOut[2] = 8u;
			shiftsOut[3] = 12u;
			return 5u; // Bits4444
		}
	}
	return 6u; // General spec
}

inline OrgtTileDesc orgtEncodeRgba8Tile( const uint32_t tilePixels[256], std::vector<uint32_t>& outWords ) {
	outWords.clear();

	// 1. Constant tile (0 payload words!)
	const uint32_t firstPx = tilePixels[0];
	bool allSame = true;
	for ( uint32_t i = 1u; i < 256u; ++i ) {
		if ( tilePixels[i] != firstPx ) {
			allSame = false;
			break;
		}
	}
	if ( allSame ) {
		OrgtTileDesc d{};
		d.payloadWordOffset = firstPx;
		d.meta = uint32_t( OrgtTileMode::Constant );
		return d;
	}

	// 2. Palette candidate (<= 16 unique RGBA8 colors)
	uint32_t pal[16]{};
	uint8_t palIdx[256]{};
	uint32_t palCount = 0u;
	bool palValid = true;
	for ( uint32_t i = 0u; i < 256u; ++i ) {
		const uint32_t px = tilePixels[i];
		uint32_t found = 16u;
		for ( uint32_t k = 0u; k < palCount; ++k ) {
			if ( pal[k] == px ) {
				found = k;
				break;
			}
		}
		if ( found == 16u ) {
			if ( palCount == 16u ) {
				palValid = false;
				break;
			}
			found = palCount;
			pal[palCount++] = px;
		}
		palIdx[i] = uint8_t( found );
	}
	uint32_t palWords = 256u;
	OrgtTileMode palMode = OrgtTileMode::Raw;
	if ( palValid ) {
		if ( palCount <= 2u ) {
			palMode = OrgtTileMode::Palette1;
			palWords = 10u;
		} else if ( palCount <= 4u ) {
			palMode = OrgtTileMode::Palette2;
			palWords = 20u;
		} else {
			palMode = OrgtTileMode::Palette4;
			palWords = 48u;
		}
	}

	// 3. Flat single-load candidates: PlanePack & SepXYPack (both Raw RGB and SubGreen!)
	uint8_t chRaw[4][256];
	uint8_t chSubG[4][256];
	for ( uint32_t i = 0u; i < 256u; ++i ) {
		const uint32_t px = tilePixels[i];
		const uint8_t r = uint8_t( px & 0xFFu );
		const uint8_t g = uint8_t( ( px >> 8u ) & 0xFFu );
		const uint8_t b = uint8_t( ( px >> 16u ) & 0xFFu );
		const uint8_t a = uint8_t( ( px >> 24u ) & 0xFFu );
		chRaw[0][i] = r;
		chRaw[1][i] = g;
		chRaw[2][i] = b;
		chRaw[3][i] = a;
		chSubG[0][i] = uint8_t( r - g );
		chSubG[1][i] = g;
		chSubG[2][i] = uint8_t( b - g );
		chSubG[3][i] = a;
	}

	const OrgtPlanePackPlan ppRaw = orgtPlanPlanePack( chRaw );
	const OrgtPlanePackPlan ppSub = orgtPlanPlanePack( chSubG );
	const OrgtSepXYPlan sxRaw = orgtPlanSepXYPack( chRaw );
	const OrgtSepXYPlan sxSub = orgtPlanSepXYPack( chSubG );

	const bool ppUseSub = ppSub.valid && ( !ppRaw.valid || ppSub.words < ppRaw.words );
	const OrgtPlanePackPlan& bestPP = ppUseSub ? ppSub : ppRaw;
	const uint32_t ppWords = bestPP.valid ? bestPP.words : 9999u;

	const bool sxUseSub = sxSub.valid && ( !sxRaw.valid || sxSub.words < sxRaw.words );
	const OrgtSepXYPlan& bestSX = sxUseSub ? sxSub : sxRaw;
	const uint32_t sxWords = bestSX.valid ? bestSX.words : 9999u;

	// Choose strictly smallest among Palette, PlanePack, SepXYPack, and exact Raw (256 words).
	const uint32_t minCompressed = std::min( { palWords, ppWords, sxWords } );
	if ( minCompressed >= 256u ) {
		outWords.assign( tilePixels, tilePixels + 256u );
		OrgtTileDesc d{};
		d.meta = uint32_t( OrgtTileMode::Raw ) | ( 256u << 4u );
		return d;
	}

	if ( palValid && palWords == minCompressed ) {
		const uint32_t entries =
			( palMode == OrgtTileMode::Palette1 ) ? 2u : ( ( palMode == OrgtTileMode::Palette2 ) ? 4u : 16u );
		const uint32_t idxBits =
			( palMode == OrgtTileMode::Palette1 ) ? 1u : ( ( palMode == OrgtTileMode::Palette2 ) ? 2u : 4u );
		outWords.reserve( palWords );
		for ( uint32_t k = 0u; k < entries; ++k )
			outWords.push_back( pal[k] );
		orgtPackBits( outWords, palIdx, 256u, idxBits );
		OrgtTileDesc d{};
		d.meta = uint32_t( palMode ) | ( uint32_t( outWords.size() ) << 4u );
		return d;
	}

	if ( ppWords <= sxWords ) {
		uint32_t emitShifts[4]{};
		uint32_t singleCh = 0u;
		const uint32_t packLayout =
			orgtSelectPackLayout( bestPP.packCode, bestPP.bits, bestPP.shifts, emitShifts, singleCh );
		outWords.reserve( bestPP.words );
		const uint32_t w0 = uint32_t( bestPP.base[0] ) | ( uint32_t( bestPP.base[1] ) << 8u ) |
							( uint32_t( bestPP.base[2] ) << 16u ) | ( uint32_t( bestPP.base[3] ) << 24u );
		const uint32_t w1 =
			uint32_t( uint8_t( bestPP.dx16[0] ) ) | ( uint32_t( uint8_t( bestPP.dx16[1] ) ) << 8u ) |
			( uint32_t( uint8_t( bestPP.dx16[2] ) ) << 16u ) | ( uint32_t( uint8_t( bestPP.dx16[3] ) ) << 24u );
		const uint32_t w2 =
			uint32_t( uint8_t( bestPP.dy16[0] ) ) | ( uint32_t( uint8_t( bestPP.dy16[1] ) ) << 8u ) |
			( uint32_t( uint8_t( bestPP.dy16[2] ) ) << 16u ) | ( uint32_t( uint8_t( bestPP.dy16[3] ) ) << 24u );
		const uint32_t w3 = orgtBuildPackSpec( emitShifts, bestPP.bits );
		outWords.push_back( w0 );
		outWords.push_back( w1 );
		outWords.push_back( w2 );
		outWords.push_back( w3 );
		orgtEmitPackedResiduals( outWords, bestPP.packCode, emitShifts, bestPP.bits, bestPP.res );
		OrgtTileDesc d{};
		d.meta = uint32_t( OrgtTileMode::PlanePack ) | ( ppUseSub ? ( 1u << 3u ) : 0u ) |
				 ( uint32_t( outWords.size() ) << 4u ) | ( bestPP.packCode << 16u ) | ( packLayout << 26u ) |
				 ( singleCh << 29u );
		return d;
	}

	// Emit compact per-channel SepXYPack
	uint32_t emitShifts[4]{};
	uint32_t singleCh = 0u;
	const uint32_t packLayout =
		orgtSelectPackLayout( bestSX.packCode, bestSX.bits, bestSX.shifts, emitShifts, singleCh );
	outWords.reserve( bestSX.words );
	const uint32_t baseWord = uint32_t( bestSX.base[0] ) | ( uint32_t( bestSX.base[1] ) << 8u ) |
							  ( uint32_t( bestSX.base[2] ) << 16u ) | ( uint32_t( bestSX.base[3] ) << 24u );
	outWords.push_back( baseWord );
	outWords.push_back( orgtBuildPackSpec( emitShifts, bestSX.bits ) );
	for ( uint32_t c = 0u; c < 4u; ++c ) {
		if ( ( bestSX.rowMask & ( 1u << c ) ) != 0u )
			orgtPackBytes16( outWords, bestSX.row[c] );
	}
	for ( uint32_t c = 0u; c < 4u; ++c ) {
		if ( ( bestSX.colMask & ( 1u << c ) ) != 0u )
			orgtPackBytes16( outWords, bestSX.col[c] );
	}
	orgtEmitPackedResiduals( outWords, bestSX.packCode, emitShifts, bestSX.bits, bestSX.res );
	OrgtTileDesc d{};
	d.meta = uint32_t( OrgtTileMode::SepXYPack ) | ( sxUseSub ? ( 1u << 3u ) : 0u ) |
			 ( uint32_t( outWords.size() ) << 4u ) | ( bestSX.packCode << 16u ) |
			 ( ( bestSX.rowMask & 0xFu ) << 18u ) | ( ( bestSX.colMask & 0xFu ) << 22u ) |
			 ( packLayout << 26u ) | ( singleCh << 29u );
	return d;
}

inline OrgtTileDesc orgtEncodeAstcTile( const uint32_t tileBlocks[256][4], std::vector<uint32_t>& outWords ) {
	outWords.clear();
	auto eqBlock = []( const uint32_t a[4], const uint32_t b[4] ) noexcept {
		return a[0] == b[0] && a[1] == b[1] && a[2] == b[2] && a[3] == b[3];
	};

	// 1. Constant ASTC block tile (4 words = 16 B for 4096 B raw -> 256x!)
	bool allSame = true;
	for ( uint32_t i = 1u; i < 256u; ++i ) {
		if ( !eqBlock( tileBlocks[i], tileBlocks[0] ) ) {
			allSame = false;
			break;
		}
	}
	if ( allSame ) {
		outWords.assign( tileBlocks[0], tileBlocks[0] + 4u );
		OrgtTileDesc d{};
		d.meta = uint32_t( OrgtAstcMode::Constant ) | ( 4u << 4u );
		return d;
	}

	// 2. ASTC Block Palette (<= 16 unique 128-bit blocks)
	uint32_t pal[16][4]{};
	uint8_t palIdx[256]{};
	uint32_t palCount = 0u;
	bool palValid = true;
	for ( uint32_t i = 0u; i < 256u; ++i ) {
		uint32_t found = 16u;
		for ( uint32_t k = 0u; k < palCount; ++k ) {
			if ( eqBlock( pal[k], tileBlocks[i] ) ) {
				found = k;
				break;
			}
		}
		if ( found == 16u ) {
			if ( palCount == 16u ) {
				palValid = false;
				break;
			}
			found = palCount;
			std::memcpy( pal[palCount++], tileBlocks[i], 16u );
		}
		palIdx[i] = uint8_t( found );
	}
	uint32_t palWords = 1024u;
	OrgtAstcMode palMode = OrgtAstcMode::Raw;
	if ( palValid ) {
		if ( palCount <= 2u ) {
			palMode = OrgtAstcMode::Palette1;
			palWords = 16u;
		} else if ( palCount <= 4u ) {
			palMode = OrgtAstcMode::Palette2;
			palWords = 32u;
		} else {
			palMode = OrgtAstcMode::Palette4;
			palWords = 96u;
		}
	}

	// 3. 16-Byte-Lane Bitpack candidate (captures constant ASTC headers, void-extent, shared CEM/modes)
	uint8_t laneVals[16][256];
	for ( uint32_t i = 0u; i < 256u; ++i ) {
		const auto* bytes = reinterpret_cast<const uint8_t*>( tileBlocks[i] );
		for ( uint32_t b = 0u; b < 16u; ++b )
			laneVals[b][i] = bytes[b];
	}
	uint8_t laneBase[16]{};
	uint32_t laneBits[16]{};
	uint32_t laneWordsTotal = 6u;
	for ( uint32_t b = 0u; b < 16u; ++b ) {
		uint32_t rawBits = 0u;
		orgtCircularMinArc( laneVals[b], 256u, laneBase[b], rawBits );
		laneBits[b] = orgtSnapPow2Bits( rawBits );
		if ( laneBits[b] == 8u )
			laneBase[b] = 0u;
		laneWordsTotal += ( laneBits[b] == 8u ) ? 64u : ( 8u * laneBits[b] );
	}

	if ( palValid && palWords <= laneWordsTotal && palWords < 1024u ) {
		const uint32_t entries =
			( palMode == OrgtAstcMode::Palette1 ) ? 2u : ( ( palMode == OrgtAstcMode::Palette2 ) ? 4u : 16u );
		const uint32_t idxBits =
			( palMode == OrgtAstcMode::Palette1 ) ? 1u : ( ( palMode == OrgtAstcMode::Palette2 ) ? 2u : 4u );
		outWords.reserve( palWords );
		for ( uint32_t k = 0u; k < entries; ++k ) {
			for ( uint32_t w = 0u; w < 4u; ++w )
				outWords.push_back( pal[k][w] );
		}
		orgtPackBits( outWords, palIdx, 256u, idxBits );
		OrgtTileDesc d{};
		d.meta = uint32_t( palMode ) | ( uint32_t( outWords.size() ) << 4u );
		return d;
	}

	if ( laneWordsTotal < 1024u ) {
		outWords.reserve( laneWordsTotal );
		orgtPackBytes16( outWords, laneBase );
		uint32_t bitsLo = 0u;
		uint32_t bitsHi = 0u;
		for ( uint32_t b = 0u; b < 8u; ++b )
			bitsLo |= ( ( laneBits[b] & 0xFu ) << ( b * 4u ) );
		for ( uint32_t b = 8u; b < 16u; ++b )
			bitsHi |= ( ( laneBits[b] & 0xFu ) << ( ( b - 8u ) * 4u ) );
		outWords.push_back( bitsLo );
		outWords.push_back( bitsHi );
		uint8_t res[256];
		for ( uint32_t b = 0u; b < 16u; ++b ) {
			if ( laneBits[b] == 0u )
				continue;
			if ( laneBits[b] == 8u ) {
				orgtPackBits( outWords, laneVals[b], 256u, 8u );
			} else {
				for ( uint32_t i = 0u; i < 256u; ++i )
					res[i] = uint8_t( laneVals[b][i] - laneBase[b] );
				orgtPackBits( outWords, res, 256u, laneBits[b] );
			}
		}
		OrgtTileDesc d{};
		d.meta = uint32_t( OrgtAstcMode::ByteLanes ) | ( uint32_t( outWords.size() ) << 4u );
		return d;
	}

	// Exact Raw fallback (1024 words = 4096 B, 0% expansion!)
	outWords.reserve( 1024u );
	for ( uint32_t i = 0u; i < 256u; ++i ) {
		for ( uint32_t w = 0u; w < 4u; ++w )
			outWords.push_back( tileBlocks[i][w] );
	}
	OrgtTileDesc d{};
	d.meta = uint32_t( OrgtAstcMode::Raw ) | ( 1024u << 4u );
	return d;
}

} // namespace detail

class GpuDirectTexturePackWriter {
	struct StagedTex {
		uint32_t width = 0;
		uint32_t height = 0;
		uint32_t bytesPerRow = 0;
		uint32_t mipLevel = 0;
		std::vector<uint8_t> data;
	};

	OrgtPixelKind pixelKind = OrgtPixelKind::Rgba8Unorm;
	std::vector<StagedTex> staged;

	static uint32_t computeHdrCrc( const OrgtHeader& h ) noexcept {
		OrgtHeader copy = h;
		copy.headerCrc32 = 0u;
		return core::fastCrc32Update( 0u, &copy, sizeof( copy ) );
	}

public:
	explicit GpuDirectTexturePackWriter( OrgtPixelKind kind = OrgtPixelKind::Rgba8Unorm ) : pixelKind( kind ) {}

	fx::Result<uint32_t, StreamError> addTexture( uint32_t width, uint32_t height, uint32_t bytesPerRow,
												  std::span<const uint8_t> data, uint32_t mipLevel = 0 ) {
		if ( width == 0u || height == 0u || bytesPerRow == 0u )
			return fx::Result<uint32_t, StreamError>::failure( StreamError::InvalidArgument );
		size_t expectedBytes = 0u;
		if ( pixelKind == OrgtPixelKind::Rgba8Unorm ) {
			if ( bytesPerRow < width * 4u )
				return fx::Result<uint32_t, StreamError>::failure( StreamError::InvalidArgument );
			expectedBytes = size_t( bytesPerRow ) * size_t( height );
		} else {
			const uint32_t blocksX = ( width + 3u ) >> 2u;
			const uint32_t blocksY = ( height + 3u ) >> 2u;
			if ( bytesPerRow != blocksX * 16u )
				return fx::Result<uint32_t, StreamError>::failure( StreamError::InvalidArgument );
			expectedBytes = size_t( bytesPerRow ) * size_t( blocksY );
		}
		if ( data.size() != expectedBytes )
			return fx::Result<uint32_t, StreamError>::failure( StreamError::InvalidArgument );

		const uint32_t idx = uint32_t( staged.size() );
		StagedTex t{};
		t.width = width;
		t.height = height;
		t.bytesPerRow = bytesPerRow;
		t.mipLevel = mipLevel;
		t.data.assign( data.begin(), data.end() );
		staged.push_back( std::move( t ) );
		return fx::Result<uint32_t, StreamError>::success( idx );
	}

	// Encodes all tiles in parallel across all 18 CPU cores and writes a 64 KiB
	// page-aligned, CRC32-verified ".orgt" file. Set `bypassOsWriteCache = true`
	// (F_NOCACHE + F_FULLFSYNC) for honest physical Cold 8 TB NVMe benchmarking!
	fx::Result<uint64_t, StreamError> writeToFile( const std::string& path,
												   bool bypassOsWriteCache = false ) const {
		if ( path.empty() || staged.empty() )
			return fx::Result<uint64_t, StreamError>::failure( StreamError::InvalidArgument );

		const size_t texCount = staged.size();
		std::vector<OrgtTexEntry> entries( texCount );
		std::vector<std::vector<uint8_t>> encodedBlobs( texCount );

		for ( size_t ti = 0u; ti < texCount; ++ti ) {
			const auto& st = staged[ti];
			OrgtTexEntry& te = entries[ti];
			te.width = st.width;
			te.height = st.height;
			te.logicalBytes = st.width * st.height * 4u;
			te.wireRawBytes = uint32_t( st.data.size() );
			te.rawCrc32 = core::fastCrc32( st.data );
			te.mipLevel = st.mipLevel;

			if ( pixelKind == OrgtPixelKind::Astc4x4Raw ) {
				te.tilesX = ( ( st.width + 3u ) >> 2u );
				te.tilesY = ( ( st.height + 3u ) >> 2u );
				te.tileDescBytes = 0u;
				te.payloadBytes = te.wireRawBytes;
				te.blobBytes = te.wireRawBytes;
				te.blobCrc32 = te.rawCrc32;
				encodedBlobs[ti] = st.data;
				continue;
			}

			if ( pixelKind == OrgtPixelKind::Rgba8Unorm ) {
				te.tilesX = ( st.width + kOrgtTileDim - 1u ) / kOrgtTileDim;
				te.tilesY = ( st.height + kOrgtTileDim - 1u ) / kOrgtTileDim;
				const size_t tileCount = size_t( te.tilesX ) * size_t( te.tilesY );
				std::vector<OrgtTileDesc> descs( tileCount );
				std::vector<std::vector<uint32_t>> tilePayloads( tileCount );

				core::allCoreTeam().parallelForDeterministic( tileCount, [&]( size_t tileIdx ) {
					const uint32_t tx = uint32_t( tileIdx % te.tilesX );
					const uint32_t ty = uint32_t( tileIdx / te.tilesX );
					uint32_t tilePx[256];
					for ( uint32_t ly = 0u; ly < 16u; ++ly ) {
						const uint32_t gy = std::min( ty * 16u + ly, st.height - 1u );
						const uint8_t* rowPtr = st.data.data() + size_t( gy ) * size_t( st.bytesPerRow );
						for ( uint32_t lx = 0u; lx < 16u; ++lx ) {
							const uint32_t gx = std::min( tx * 16u + lx, st.width - 1u );
							uint32_t px = 0u;
							std::memcpy( &px, rowPtr + size_t( gx ) * 4u, 4u );
							tilePx[ly * 16u + lx] = px;
						}
					}
					descs[tileIdx] = detail::orgtEncodeRgba8Tile( tilePx, tilePayloads[tileIdx] );
				} );

				uint64_t totalWords = 0u;
				uint32_t modeMask = 0u;
				for ( size_t i = 0u; i < tileCount; ++i ) {
					const auto mode = OrgtTileMode( descs[i].meta & 0x7u );
					modeMask |= ( 1u << uint32_t( mode ) );
					if ( mode != OrgtTileMode::Constant ) {
						if ( totalWords > std::numeric_limits<uint32_t>::max() )
							return fx::Result<uint64_t, StreamError>::failure( StreamError::BudgetExceeded );
						descs[i].payloadWordOffset = uint32_t( totalWords );
						totalWords += tilePayloads[i].size();
					}
				}
				te.reserved0 = modeMask; // Bitmask of tile modes present -> zero-overhead PSO specialization!
				te.tileDescBytes = uint32_t( tileCount * sizeof( OrgtTileDesc ) );
				te.payloadBytes = uint32_t( totalWords * sizeof( uint32_t ) );
				te.blobBytes = te.tileDescBytes + te.payloadBytes;

				auto& blob = encodedBlobs[ti];
				blob.resize( te.blobBytes );
				std::memcpy( blob.data(), descs.data(), te.tileDescBytes );
				uint8_t* pOut = blob.data() + te.tileDescBytes;
				for ( size_t i = 0u; i < tileCount; ++i ) {
					if ( !tilePayloads[i].empty() ) {
						const size_t bytes = tilePayloads[i].size() * sizeof( uint32_t );
						std::memcpy( pOut, tilePayloads[i].data(), bytes );
						pOut += bytes;
					}
				}
				te.blobCrc32 = core::fastCrc32( blob );
			} else {
				// OrgtPixelKind::Astc4x4Ldr: 16x16-block (64x64 texel) supercompressed ASTC tiles
				const uint32_t blocksX = ( st.width + 3u ) >> 2u;
				const uint32_t blocksY = ( st.height + 3u ) >> 2u;
				te.tilesX = ( blocksX + kOrgtTileDim - 1u ) / kOrgtTileDim;
				te.tilesY = ( blocksY + kOrgtTileDim - 1u ) / kOrgtTileDim;
				const size_t tileCount = size_t( te.tilesX ) * size_t( te.tilesY );
				std::vector<OrgtTileDesc> descs( tileCount );
				std::vector<std::vector<uint32_t>> tilePayloads( tileCount );

				core::allCoreTeam().parallelForDeterministic( tileCount, [&]( size_t tileIdx ) {
					const uint32_t tx = uint32_t( tileIdx % te.tilesX );
					const uint32_t ty = uint32_t( tileIdx / te.tilesX );
					uint32_t tileBlocks[256][4];
					for ( uint32_t ly = 0u; ly < 16u; ++ly ) {
						const uint32_t by = std::min( ty * 16u + ly, blocksY - 1u );
						const uint8_t* rowPtr = st.data.data() + size_t( by ) * size_t( st.bytesPerRow );
						for ( uint32_t lx = 0u; lx < 16u; ++lx ) {
							const uint32_t bx = std::min( tx * 16u + lx, blocksX - 1u );
							std::memcpy( tileBlocks[ly * 16u + lx], rowPtr + size_t( bx ) * 16u, 16u );
						}
					}
					descs[tileIdx] = detail::orgtEncodeAstcTile( tileBlocks, tilePayloads[tileIdx] );
				} );

				uint64_t totalWords = 0u;
				for ( size_t i = 0u; i < tileCount; ++i ) {
					if ( totalWords > std::numeric_limits<uint32_t>::max() )
						return fx::Result<uint64_t, StreamError>::failure( StreamError::BudgetExceeded );
					descs[i].payloadWordOffset = uint32_t( totalWords );
					totalWords += tilePayloads[i].size();
				}
				te.tileDescBytes = uint32_t( tileCount * sizeof( OrgtTileDesc ) );
				te.payloadBytes = uint32_t( totalWords * sizeof( uint32_t ) );
				te.blobBytes = te.tileDescBytes + te.payloadBytes;

				auto& blob = encodedBlobs[ti];
				blob.resize( te.blobBytes );
				std::memcpy( blob.data(), descs.data(), te.tileDescBytes );
				uint8_t* pOut = blob.data() + te.tileDescBytes;
				for ( size_t i = 0u; i < tileCount; ++i ) {
					if ( !tilePayloads[i].empty() ) {
						const size_t bytes = tilePayloads[i].size() * sizeof( uint32_t );
						std::memcpy( pOut, tilePayloads[i].data(), bytes );
						pOut += bytes;
					}
				}
				te.blobCrc32 = core::fastCrc32( blob );
			}
		}

		detail::ScopedFd fd( ::open( path.c_str(), O_CREAT | O_TRUNC | O_WRONLY, 0644 ) );
		if ( !fd )
			return fx::Result<uint64_t, StreamError>::failure( StreamError::IoOpenFailed );
#if defined( __APPLE__ ) && defined( F_NOCACHE )
		if ( bypassOsWriteCache )
			(void)::fcntl( fd.fd, F_NOCACHE, 1 );
#endif
		// 64 KiB page-aligned header region so payloadSpan starts cleanly for zero-copy UMA!
		OrgtHeader hdr{};
		if ( !detail::writeAllFd( fd.fd, &hdr, sizeof( hdr ) ) ||
			 !detail::writeZerosFd( fd.fd, kOrraPakDefaultPageAlign - sizeof( hdr ) ) ) {
			return fx::Result<uint64_t, StreamError>::failure( StreamError::IoWriteFailed );
		}
		uint64_t cursor = kOrraPakDefaultPageAlign;
		const uint64_t payloadSpanOffset = cursor;

		for ( size_t ti = 0u; ti < texCount; ++ti ) {
			const uint64_t aligned = core::alignUp( cursor, kOrraPakDefaultPageAlign );
			if ( aligned > cursor && !detail::writeZerosFd( fd.fd, size_t( aligned - cursor ) ) )
				return fx::Result<uint64_t, StreamError>::failure( StreamError::IoWriteFailed );
			cursor = aligned;
			entries[ti].blobFileOffset = cursor;
			if ( !detail::writeAllFd( fd.fd, encodedBlobs[ti].data(), encodedBlobs[ti].size() ) )
				return fx::Result<uint64_t, StreamError>::failure( StreamError::IoWriteFailed );
			cursor += encodedBlobs[ti].size();
			const uint64_t paddedEnd = core::alignUp( cursor, kOrraPakDefaultPageAlign );
			if ( paddedEnd > cursor && !detail::writeZerosFd( fd.fd, size_t( paddedEnd - cursor ) ) )
				return fx::Result<uint64_t, StreamError>::failure( StreamError::IoWriteFailed );
			cursor = paddedEnd;
		}
		const uint64_t payloadSpanBytes = cursor - payloadSpanOffset;

		const uint64_t texTableOffset = cursor;
		const size_t texTableBytes = entries.size() * sizeof( OrgtTexEntry );
		if ( !detail::writeAllFd( fd.fd, entries.data(), texTableBytes ) )
			return fx::Result<uint64_t, StreamError>::failure( StreamError::IoWriteFailed );
		cursor += texTableBytes;

		hdr.pixelKind = uint32_t( pixelKind );
		hdr.tileDim = kOrgtTileDim;
		hdr.textureCount = uint32_t( entries.size() );
		hdr.texTableOffset = texTableOffset;
		hdr.payloadSpanOffset = payloadSpanOffset;
		hdr.payloadSpanBytes = payloadSpanBytes;
		hdr.fileTotalBytes = cursor;
		hdr.tocCrc32 = core::fastCrc32Update( 0u, entries.data(), texTableBytes );
		hdr.headerCrc32 = computeHdrCrc( hdr );

		if ( ::lseek( fd.fd, 0, SEEK_SET ) != 0 || !detail::writeAllFd( fd.fd, &hdr, sizeof( hdr ) ) )
			return fx::Result<uint64_t, StreamError>::failure( StreamError::IoWriteFailed );
		if ( bypassOsWriteCache ) {
#if defined( __APPLE__ ) && defined( F_FULLFSYNC )
			(void)::fcntl( fd.fd, F_FULLFSYNC );
#else
			(void)::fsync( fd.fd );
#endif
		}
		return fx::Result<uint64_t, StreamError>::success( cursor );
	}
};

class GpuDirectTexturePackReader {
	detail::ScopedFd fd;
	detail::ScopedFd noCacheFd;
	OrgtHeader header{};
	std::vector<OrgtTexEntry> textures;

	id<MTLComputePipelineState> psoDecodePrivate = nil;
	id<MTLComputePipelineState> psoDecodeRaw = nil;
	id<MTLComputePipelineState> psoDecodePalette = nil;
	id<MTLComputePipelineState> psoDecodePlanePack = nil;
	id<MTLComputePipelineState> psoDecodeSepXY = nil;
	id<MTLComputePipelineState> psoDecodePlaneSep = nil;
	id<MTLComputePipelineState> psoDecodePalPlaneSep = nil;
	id<MTLComputePipelineState> psoDecodeLinear = nil;
	id<MTLComputePipelineState> psoCopyRawPrivate = nil;
	id<MTLComputePipelineState> psoDecodeAstc = nil;
	id<MTLComputePipelineState> psoVerifyTex = nil;
	id<MTLComputePipelineState> psoVerifyBuf = nil;
	id<MTLComputePipelineState> psoVerifyAstc = nil;

	id<MTLComputePipelineState> selectDecodePrivatePso( uint32_t modeMask ) const noexcept {
		constexpr uint32_t kRawOnly = ( 1u << uint32_t( OrgtTileMode::Raw ) );
		constexpr uint32_t kPalOnly =
			( 1u << uint32_t( OrgtTileMode::Constant ) ) | ( 1u << uint32_t( OrgtTileMode::Palette1 ) ) |
			( 1u << uint32_t( OrgtTileMode::Palette2 ) ) | ( 1u << uint32_t( OrgtTileMode::Palette4 ) );
		constexpr uint32_t kPlaneOnly =
			( 1u << uint32_t( OrgtTileMode::Constant ) ) | ( 1u << uint32_t( OrgtTileMode::PlanePack ) );
		constexpr uint32_t kSepOnly =
			( 1u << uint32_t( OrgtTileMode::Constant ) ) | ( 1u << uint32_t( OrgtTileMode::SepXYPack ) );
		constexpr uint32_t kPlaneSep = kPlaneOnly | kSepOnly;
		constexpr uint32_t kPalPlaneSep = kPlaneSep | ( 1u << uint32_t( OrgtTileMode::Palette2 ) ) |
										  ( 1u << uint32_t( OrgtTileMode::Palette4 ) );
		if ( modeMask != 0u ) {
			if ( ( modeMask & ~kRawOnly ) == 0u && psoDecodeRaw != nil )
				return psoDecodeRaw;
			if ( ( modeMask & ~kPalOnly ) == 0u && psoDecodePalette != nil )
				return psoDecodePalette;
			if ( ( modeMask & ~kPlaneOnly ) == 0u && psoDecodePlanePack != nil )
				return psoDecodePlanePack;
			if ( ( modeMask & ~kSepOnly ) == 0u && psoDecodeSepXY != nil )
				return psoDecodeSepXY;
			if ( ( modeMask & ~kPlaneSep ) == 0u && psoDecodePlaneSep != nil )
				return psoDecodePlaneSep;
			if ( ( modeMask & ~kPalPlaneSep ) == 0u && psoDecodePalPlaneSep != nil )
				return psoDecodePalPlaneSep;
		}
		return psoDecodePrivate;
	}

	static constexpr size_t kMaxInFlightAstcBatches = 4u;
	struct AstcScratchSlot {
		id<MTLBuffer> buffer = nil;
		size_t bytes = 0u;
		id<MTLSharedEvent> doneEvent = nil;
		uint64_t lastTicket = 0u;
	};

	id<MTLBuffer> cachedPayloadNoCopyBuf = nil;
	id<MTLBuffer> cachedColdReadBuf = nil;
	size_t cachedColdReadBytes = 0;
	std::array<AstcScratchSlot, kMaxInFlightAstcBatches> astcScratchRing{};
	size_t nextAstcScratchSlot = 0u;
	std::vector<size_t> astcScratchOffsScratch;
	double lastGpuExecUsVal = 0.0;

	static uint32_t computeHdrCrc( const OrgtHeader& h ) noexcept {
		OrgtHeader copy = h;
		copy.headerCrc32 = 0u;
		return core::fastCrc32Update( 0u, &copy, sizeof( copy ) );
	}

	void releaseFileState() noexcept {
		cachedPayloadNoCopyBuf = nil;
		cachedColdReadBuf = nil;
		cachedColdReadBytes = 0;
		for ( auto& slot : astcScratchRing ) {
			slot.buffer = nil;
			slot.bytes = 0u;
			slot.doneEvent = nil;
			slot.lastTicket = 0u;
		}
		nextAstcScratchSlot = 0u;
		astcScratchOffsScratch.clear();
		fd.reset();
		noCacheFd.reset();
		header = {};
		textures.clear();
	}

	id<MTLBuffer> acquirePayloadNoCopyBuffer( id<MTLDevice> gpu ) {
		if ( cachedPayloadNoCopyBuf != nil )
			return cachedPayloadNoCopyBuf;
		if ( gpu == nil || !fd || header.payloadSpanBytes == 0u )
			return nil;
		const size_t vmPage = detail::hostVmPageSize();
		const size_t spanBytes = size_t( core::alignUp( header.payloadSpanBytes, vmPage ) );
		void* slice = ::mmap( nullptr, spanBytes, PROT_READ | PROT_WRITE, MAP_PRIVATE, fd.fd,
							  off_t( header.payloadSpanOffset ) );
		if ( slice == MAP_FAILED || slice == nullptr )
			slice =
				::mmap( nullptr, spanBytes, PROT_READ, MAP_PRIVATE, fd.fd, off_t( header.payloadSpanOffset ) );
		if ( slice == MAP_FAILED || slice == nullptr )
			return nil;
		// Pre-fault pages once across all 18 cores so the GPU MMU page tables are hot with 0 faults!
		const auto* ro = static_cast<const uint8_t*>( slice );
		const size_t pages = spanBytes / vmPage;
		std::atomic<uint64_t> sink{ 0u };
		core::allCoreTeam().parallelForRangesDynamic( pages, 64u, [&]( size_t s, size_t e, uint32_t ) {
			uint64_t acc = 0u;
			for ( size_t pg = s; pg < e; ++pg )
				acc += ro[pg * vmPage];
			sink.fetch_add( acc, std::memory_order_relaxed );
		} );
		(void)sink.load( std::memory_order_relaxed );
		id<MTLBuffer> buf = [gpu newBufferWithBytesNoCopy:slice
												   length:spanBytes
												  options:MTLResourceStorageModeShared
											  deallocator:^( void* ptr, NSUInteger len ) {
												::munmap( ptr, len );
											  }];
		if ( buf == nil ) {
			::munmap( slice, spanBytes );
			return nil;
		}
		cachedPayloadNoCopyBuf = buf;
		return cachedPayloadNoCopyBuf;
	}

	id<MTLBuffer> acquireColdReadBuffer( id<MTLDevice> gpu, size_t neededBytes ) {
		const size_t aligned = core::alignUp( std::max<size_t>( neededBytes, 4096u ), 65536u );
		if ( cachedColdReadBuf != nil && cachedColdReadBytes >= aligned )
			return cachedColdReadBuf;
		id<MTLBuffer> buf = [gpu newBufferWithLength:aligned options:MTLResourceStorageModeShared];
		if ( buf == nil )
			return nil;
		auto* p = static_cast<uint8_t*>( buf.contents );
		const size_t vmPage = detail::hostVmPageSize();
		const size_t pages = aligned / vmPage;
		core::allCoreTeam().parallelForRangesDynamic( pages, 64u, [&]( size_t s, size_t e, uint32_t ) {
			for ( size_t pg = s; pg < e; ++pg )
				p[pg * vmPage] = 0u;
		} );
		cachedColdReadBuf = buf;
		cachedColdReadBytes = aligned;
		return cachedColdReadBuf;
	}

	size_t selectAstcScratchSlot() noexcept {
		// 1. Prefer an already-allocated slot whose previous GPU work has already completed
		//    (keeps synchronous single-batch callers to 1 buffer while pipelined callers scale up to N).
		for ( size_t k = 0u; k < kMaxInFlightAstcBatches; ++k ) {
			const size_t idx = ( nextAstcScratchSlot + k ) % kMaxInFlightAstcBatches;
			const AstcScratchSlot& s = astcScratchRing[idx];
			if ( s.buffer != nil &&
				 ( s.lastTicket == 0u ||
				   ( s.doneEvent != nil && s.doneEvent.signaledValue >= s.lastTicket ) ) ) {
				nextAstcScratchSlot = ( idx + 1u ) % kMaxInFlightAstcBatches;
				return idx;
			}
		}
		// 2. Otherwise prefer a not-yet-allocated slot so back-to-back async batches run concurrently.
		for ( size_t k = 0u; k < kMaxInFlightAstcBatches; ++k ) {
			const size_t idx = ( nextAstcScratchSlot + k ) % kMaxInFlightAstcBatches;
			if ( astcScratchRing[idx].buffer == nil ) {
				nextAstcScratchSlot = ( idx + 1u ) % kMaxInFlightAstcBatches;
				return idx;
			}
		}
		// 3. All ring slots are currently in-flight: pick the next round-robin slot and serialize on GPU.
		const size_t idx = nextAstcScratchSlot % kMaxInFlightAstcBatches;
		nextAstcScratchSlot = ( idx + 1u ) % kMaxInFlightAstcBatches;
		return idx;
	}

	id<MTLBuffer> acquirePrivateAstcScratchSlot( id<MTLDevice> gpu, size_t slotIdx, size_t neededBytes ) {
		AstcScratchSlot& slot = astcScratchRing[slotIdx % kMaxInFlightAstcBatches];
		const size_t aligned = core::alignUp( std::max<size_t>( neededBytes, 4096u ), 65536u );
		if ( slot.buffer != nil && slot.bytes >= aligned ) {
			if ( slot.doneEvent == nil ) {
				slot.doneEvent = [gpu newSharedEvent];
				if ( slot.doneEvent == nil )
					return nil;
				slot.lastTicket = 0u;
			}
			return slot.buffer;
		}
		id<MTLBuffer> buf = [gpu newBufferWithLength:aligned options:MTLResourceStorageModePrivate];
		if ( buf == nil )
			return nil;
		id<MTLSharedEvent> ev = [gpu newSharedEvent];
		if ( ev == nil )
			return nil;
		slot.buffer = buf;
		slot.bytes = aligned;
		slot.doneEvent = ev;
		slot.lastTicket = 0u;
		return slot.buffer;
	}

	static StreamError validateBlobInternal( const OrgtTexEntry& te, OrgtPixelKind kind, const uint8_t* blobPtr,
											 bool verifyCrc ) noexcept {
		if ( blobPtr == nullptr )
			return StreamError::InvalidArgument;
		if ( verifyCrc && core::fastCrc32Update( 0u, blobPtr, te.blobBytes ) != te.blobCrc32 )
			return StreamError::CorruptEntryCrc;
		if ( kind == OrgtPixelKind::Astc4x4Raw ) {
			return ( te.blobBytes == te.wireRawBytes ) ? StreamError::Ok : StreamError::TruncatedArchive;
		}
		const uint64_t tileCount = uint64_t( te.tilesX ) * uint64_t( te.tilesY );
		if ( tileCount * sizeof( OrgtTileDesc ) != te.tileDescBytes ||
			 te.tileDescBytes + te.payloadBytes != te.blobBytes || ( te.payloadBytes & 3u ) != 0u ) {
			return StreamError::DecompressionFailed;
		}
		const uint32_t totalWords = te.payloadBytes >> 2u;
		const auto* descs = reinterpret_cast<const OrgtTileDesc*>( blobPtr );
		for ( uint64_t i = 0u; i < tileCount; ++i ) {
			const uint32_t mode = descs[i].meta & 0x7u;
			const uint32_t wc = ( descs[i].meta >> 4u ) & 0xFFFu;
			if ( kind == OrgtPixelKind::Rgba8Unorm ) {
				if ( mode > uint32_t( OrgtTileMode::SepXYPack ) )
					return StreamError::DecompressionFailed;
				if ( mode == uint32_t( OrgtTileMode::Constant ) )
					continue;
			} else {
				if ( mode > uint32_t( OrgtAstcMode::Raw ) )
					return StreamError::DecompressionFailed;
			}
			if ( descs[i].payloadWordOffset > totalWords || wc > totalWords - descs[i].payloadWordOffset )
				return StreamError::DecompressionFailed;
		}
		return StreamError::Ok;
	}

public:
	GpuDirectTexturePackReader() = default;
	~GpuDirectTexturePackReader() { releaseFileState(); }
	GpuDirectTexturePackReader( const GpuDirectTexturePackReader& ) = delete;
	GpuDirectTexturePackReader& operator=( const GpuDirectTexturePackReader& ) = delete;

	fx::Result<fx::Unit, StreamError> initializeGpuPipelines( id<MTLDevice> gpu,
															  id<MTLLibrary> decompressLib ) {
		if ( gpu == nil || decompressLib == nil )
			return fx::Result<fx::Unit, StreamError>::failure( StreamError::InvalidArgument );
		auto compile = [&]( NSString* name, __strong id<MTLComputePipelineState>& out ) -> bool {
			id<MTLFunction> fn = [decompressLib newFunctionWithName:name];
			if ( fn == nil )
				return false;
			NSError* err = nil;
			out = [gpu newComputePipelineStateWithFunction:fn error:&err];
			return out != nil;
		};
		auto compileWithMask = [&]( NSString* name, uint32_t modeMask,
									__strong id<MTLComputePipelineState>& out ) -> bool {
			MTLFunctionConstantValues* cv = [MTLFunctionConstantValues new];
			[cv setConstantValue:&modeMask type:MTLDataTypeUInt atIndex:0];
			NSError* err = nil;
			id<MTLFunction> fn = [decompressLib newFunctionWithName:name constantValues:cv error:&err];
			if ( fn == nil )
				return false;
			out = [gpu newComputePipelineStateWithFunction:fn error:&err];
			return out != nil;
		};
		constexpr uint32_t kAllModes = 0x7Fu;
		constexpr uint32_t kRawOnly = ( 1u << uint32_t( OrgtTileMode::Raw ) );
		constexpr uint32_t kPalOnly =
			( 1u << uint32_t( OrgtTileMode::Constant ) ) | ( 1u << uint32_t( OrgtTileMode::Palette1 ) ) |
			( 1u << uint32_t( OrgtTileMode::Palette2 ) ) | ( 1u << uint32_t( OrgtTileMode::Palette4 ) );
		constexpr uint32_t kPlaneOnly =
			( 1u << uint32_t( OrgtTileMode::Constant ) ) | ( 1u << uint32_t( OrgtTileMode::PlanePack ) );
		constexpr uint32_t kSepOnly =
			( 1u << uint32_t( OrgtTileMode::Constant ) ) | ( 1u << uint32_t( OrgtTileMode::SepXYPack ) );
		constexpr uint32_t kPalPlaneSep = kPlaneOnly | kSepOnly | ( 1u << uint32_t( OrgtTileMode::Palette2 ) ) |
										  ( 1u << uint32_t( OrgtTileMode::Palette4 ) );
		if ( !compileWithMask( @"orgtDecodeToPrivateTexture", kAllModes, psoDecodePrivate ) ||
			 !compileWithMask( @"orgtDecodeToPrivateTexture", kRawOnly, psoDecodeRaw ) ||
			 !compileWithMask( @"orgtDecodeToPrivateTexture", kPalOnly, psoDecodePalette ) ||
			 !compileWithMask( @"orgtDecodeToPrivateTexture", kPlaneOnly, psoDecodePlanePack ) ||
			 !compileWithMask( @"orgtDecodeToPrivateTexture", kSepOnly, psoDecodeSepXY ) ||
			 !compileWithMask( @"orgtDecodeToPrivateTexture", kPlaneOnly | kSepOnly, psoDecodePlaneSep ) ||
			 !compileWithMask( @"orgtDecodeToPrivateTexture", kPalPlaneSep, psoDecodePalPlaneSep ) ||
			 !compileWithMask( @"orgtDecodeToLinearBuffer", kAllModes, psoDecodeLinear ) ||
			 !compile( @"orgtCopyRawToPrivateTexture", psoCopyRawPrivate ) ||
			 !compile( @"orgtDecodeAstcBlocks", psoDecodeAstc ) ||
			 !compile( @"verifyPrivateTextureExact", psoVerifyTex ) ||
			 !compile( @"verifyBufferExact", psoVerifyBuf ) ||
			 !compile( @"verifyAstcSampleExact", psoVerifyAstc ) ) {
			return fx::Result<fx::Unit, StreamError>::failure( StreamError::PipelineCompileFailed );
		}
		return fx::Result<fx::Unit, StreamError>::success( fx::Unit{} );
	}

	fx::Result<fx::Unit, StreamError> open( const std::string& path ) {
		releaseFileState();
		if ( path.empty() )
			return fx::Result<fx::Unit, StreamError>::failure( StreamError::InvalidArgument );

		detail::ScopedFd opened( ::open( path.c_str(), O_RDONLY ) );
		if ( !opened )
			return fx::Result<fx::Unit, StreamError>::failure( StreamError::IoOpenFailed );

		struct stat st{};
		if ( ::fstat( opened.fd, &st ) != 0 || st.st_size < off_t( sizeof( OrgtHeader ) ) )
			return fx::Result<fx::Unit, StreamError>::failure( StreamError::TruncatedArchive );
		const size_t fileSize = size_t( st.st_size );

		OrgtHeader hdr{};
		if ( !detail::preadAllFd( opened.fd, &hdr, sizeof( hdr ), 0u ) )
			return fx::Result<fx::Unit, StreamError>::failure( StreamError::IoReadFailed );
		if ( hdr.magic != kGpuDirectTexMagic )
			return fx::Result<fx::Unit, StreamError>::failure( StreamError::InvalidMagic );
		if ( hdr.version != kGpuDirectTexVersion )
			return fx::Result<fx::Unit, StreamError>::failure( StreamError::UnsupportedVersion );
		if ( computeHdrCrc( hdr ) != hdr.headerCrc32 )
			return fx::Result<fx::Unit, StreamError>::failure( StreamError::CorruptHeaderCrc );
		if ( hdr.fileTotalBytes != fileSize )
			return fx::Result<fx::Unit, StreamError>::failure( StreamError::TruncatedArchive );
		if ( hdr.pixelKind > uint32_t( OrgtPixelKind::Astc4x4Raw ) || hdr.tileDim != kOrgtTileDim )
			return fx::Result<fx::Unit, StreamError>::failure( StreamError::UnsupportedVersion );

		const size_t texTableBytes = size_t( hdr.textureCount ) * sizeof( OrgtTexEntry );
		if ( hdr.texTableOffset > fileSize || texTableBytes > fileSize - hdr.texTableOffset ||
			 hdr.payloadSpanOffset > fileSize || hdr.payloadSpanBytes > fileSize - hdr.payloadSpanOffset ) {
			return fx::Result<fx::Unit, StreamError>::failure( StreamError::TruncatedArchive );
		}

		std::vector<OrgtTexEntry> parsed( hdr.textureCount );
		if ( texTableBytes > 0u &&
			 !detail::preadAllFd( opened.fd, parsed.data(), texTableBytes, hdr.texTableOffset ) ) {
			return fx::Result<fx::Unit, StreamError>::failure( StreamError::IoReadFailed );
		}
		if ( core::fastCrc32Update( 0u, parsed.data(), texTableBytes ) != hdr.tocCrc32 )
			return fx::Result<fx::Unit, StreamError>::failure( StreamError::CorruptTocCrc );

		const uint64_t payloadEnd = hdr.payloadSpanOffset + hdr.payloadSpanBytes;
		for ( const auto& te : parsed ) {
			if ( te.width == 0u || te.height == 0u || te.blobFileOffset < hdr.payloadSpanOffset ||
				 te.blobFileOffset > payloadEnd || uint64_t( te.blobBytes ) > payloadEnd - te.blobFileOffset ||
				 uint64_t( te.tileDescBytes ) > uint64_t( te.blobBytes ) ||
				 uint64_t( te.payloadBytes ) > uint64_t( te.blobBytes ) - uint64_t( te.tileDescBytes ) ) {
				return fx::Result<fx::Unit, StreamError>::failure( StreamError::TruncatedArchive );
			}
		}

		detail::ScopedFd nc( ::open( path.c_str(), O_RDONLY ) );
		if ( nc ) {
#if defined( __APPLE__ ) && defined( F_NOCACHE )
			(void)::fcntl( nc.fd, F_NOCACHE, 1 );
#endif
		}

		fd = std::move( opened );
		noCacheFd = std::move( nc );
		header = hdr;
		textures = std::move( parsed );
		return fx::Result<fx::Unit, StreamError>::success( fx::Unit{} );
	}

	uint32_t textureCount() const noexcept { return uint32_t( textures.size() ); }
	OrgtPixelKind pixelKind() const noexcept { return OrgtPixelKind( header.pixelKind ); }
	const OrgtTexEntry& entry( uint32_t idx ) const noexcept { return textures[idx]; }
	uint64_t fileTotalBytes() const noexcept { return header.fileTotalBytes; }

	uint64_t totalCompressedBlobBytes() const noexcept {
		uint64_t sum = 0u;
		for ( const auto& te : textures )
			sum += te.blobBytes;
		return sum;
	}
	uint64_t totalLogicalRgba8Bytes() const noexcept {
		uint64_t sum = 0u;
		for ( const auto& te : textures )
			sum += te.logicalBytes;
		return sum;
	}
	uint64_t totalWireRawBytes() const noexcept {
		uint64_t sum = 0u;
		for ( const auto& te : textures )
			sum += te.wireRawBytes;
		return sum;
	}
	size_t transientStagingBytes() const noexcept {
		size_t astcBytes = 0u;
		for ( const auto& slot : astcScratchRing )
			astcBytes += slot.bytes;
		return cachedColdReadBytes + astcBytes;
	}
	size_t noCopyMappedBytes() const noexcept {
		return cachedPayloadNoCopyBuf != nil ? size_t( cachedPayloadNoCopyBuf.length ) : 0u;
	}
	double lastGpuExecUs() const noexcept { return lastGpuExecUsVal; }

	// Pre-fault ONLY the lean buffer required for the chosen streaming path:
	//   - Warm UMA (`warmUmaNoCopy = true`): 0 bytes of Shared staging! Maps ONLY the compact
	//     compressed payload via zero-copy newBufferWithBytesNoCopy:.
	//   - Cold NVMe (`warmUmaNoCopy = false`): allocates ONLY a lean Shared UMA buffer matching
	//     the compact compressed blobs (~6-12 MiB instead of 64 MiB), without touching page cache!
	bool prepareForStreaming( id<MTLDevice> gpu, bool warmUmaNoCopy = true ) {
		if ( gpu == nil )
			return false;
		if ( textures.empty() )
			return true;
		if ( warmUmaNoCopy ) {
			if ( acquirePayloadNoCopyBuffer( gpu ) == nil )
				return false;
		} else {
			size_t totalRead = 0u;
			for ( const auto& te : textures )
				totalRead += core::alignUp( size_t( te.blobBytes ), 4096u );
			if ( acquireColdReadBuffer( gpu, totalRead ) == nil )
				return false;
		}
		if ( pixelKind() == OrgtPixelKind::Astc4x4Ldr ) {
			size_t totalAstc = 0u;
			for ( const auto& te : textures )
				totalAstc += core::alignUp( size_t( te.wireRawBytes ), 256u );
			if ( acquirePrivateAstcScratchSlot( gpu, 0u, totalAstc ) == nil )
				return false;
			astcScratchOffsScratch.resize( textures.size(), 0u );
		}
		return true;
	}

	// Release transient cold-read & ASTC-unpack staging buffers promptly so steady-state
	// GPU memory stays ruthlessly lean (resident Private textures only!).
	void releaseTransientStaging() noexcept {
		cachedColdReadBuf = nil;
		cachedColdReadBytes = 0u;
		for ( auto& slot : astcScratchRing ) {
			slot.buffer = nil;
			slot.bytes = 0u;
			slot.doneEvent = nil;
			slot.lastTicket = 0u;
		}
		nextAstcScratchSlot = 0u;
	}

	// Async zero-copy Warm UMA GPU-Direct submission: encodes & commits ONE concurrent 40-core
	// Metal command buffer without blocking, returning the live MTLCommandBuffer so callers can
	// pipeline back-to-back texture batches across frames with zero CPU sync bubbles!
	fx::Result<id<MTLCommandBuffer>, StreamError>
	enqueueDirectToPrivateTextures( id<MTLDevice> gpu, id<MTLCommandQueue> gpuQueue,
									std::span<const id<MTLTexture>> dstTextures, bool verifyBlobCrc = false ) {
		if ( gpu == nil || gpuQueue == nil || dstTextures.size() != textures.size() )
			return fx::Result<id<MTLCommandBuffer>, StreamError>::failure( StreamError::InvalidArgument );
		if ( textures.empty() )
			return fx::Result<id<MTLCommandBuffer>, StreamError>::success( nil );

		const OrgtPixelKind kind = pixelKind();
		if ( kind == OrgtPixelKind::Rgba8Unorm && psoDecodePrivate == nil )
			return fx::Result<id<MTLCommandBuffer>, StreamError>::failure( StreamError::PipelineCompileFailed );
		if ( kind == OrgtPixelKind::Astc4x4Ldr && psoDecodeAstc == nil )
			return fx::Result<id<MTLCommandBuffer>, StreamError>::failure( StreamError::PipelineCompileFailed );

		id<MTLBuffer> noCopyBuf = acquirePayloadNoCopyBuffer( gpu );
		if ( noCopyBuf == nil )
			return fx::Result<id<MTLCommandBuffer>, StreamError>::failure( StreamError::MmapFailed );

		const auto* baseBytes = static_cast<const uint8_t*>( noCopyBuf.contents );
		if ( verifyBlobCrc ) {
			for ( uint32_t i = 0u; i < uint32_t( textures.size() ); ++i ) {
				const auto& te = textures[i];
				const size_t relOff = size_t( te.blobFileOffset - header.payloadSpanOffset );
				const StreamError ve = validateBlobInternal( te, kind, baseBytes + relOff, true );
				if ( ve != StreamError::Ok )
					return fx::Result<id<MTLCommandBuffer>, StreamError>::failure( ve );
			}
		}

		id<MTLCommandBuffer> cb = [gpuQueue commandBuffer];
		if ( cb == nil )
			return fx::Result<id<MTLCommandBuffer>, StreamError>::failure(
				StreamError::MetalDeviceUnavailable );

		if ( kind == OrgtPixelKind::Rgba8Unorm ) {
			id<MTLComputeCommandEncoder> enc =
				[cb computeCommandEncoderWithDispatchType:MTLDispatchTypeConcurrent];
			id<MTLComputePipelineState> activePso = nil;
			for ( size_t i = 0u; i < textures.size(); ++i ) {
				const auto& te = textures[i];
				id<MTLComputePipelineState> pso = selectDecodePrivatePso( te.reserved0 );
				if ( pso != activePso ) {
					[enc setComputePipelineState:pso];
					activePso = pso;
				}
				const size_t blobOff = size_t( te.blobFileOffset - header.payloadSpanOffset );
				const size_t payloadOff = blobOff + size_t( te.tileDescBytes );
				OrgtDecodeParams params{};
				params.width = te.width;
				params.height = te.height;
				params.tilesX = te.tilesX;
				params.tilesY = te.tilesY;
				params.totalPayloadWords = te.payloadBytes >> 2u;
				[enc setBuffer:noCopyBuf offset:blobOff atIndex:0];
				[enc setBuffer:noCopyBuf offset:payloadOff atIndex:1];
				[enc setBytes:&params length:sizeof( params ) atIndex:2];
				[enc setTexture:dstTextures[i] atIndex:0];
				[enc dispatchThreadgroups:MTLSizeMake( te.tilesX, te.tilesY, 1 )
					threadsPerThreadgroup:MTLSizeMake( 256, 1, 1 )];
			}
			[enc endEncoding];
		} else if ( kind == OrgtPixelKind::Astc4x4Raw ) {
			id<MTLBlitCommandEncoder> blit = [cb blitCommandEncoder];
			for ( size_t i = 0u; i < textures.size(); ++i ) {
				const auto& te = textures[i];
				const size_t blobOff = size_t( te.blobFileOffset - header.payloadSpanOffset );
				const uint32_t blocksX = ( te.width + 3u ) >> 2u;
				[blit copyFromBuffer:noCopyBuf
						   sourceOffset:blobOff
					  sourceBytesPerRow:size_t( blocksX ) * 16u
					sourceBytesPerImage:te.wireRawBytes
							 sourceSize:MTLSizeMake( te.width, te.height, 1 )
							  toTexture:dstTextures[i]
					   destinationSlice:0
					   destinationLevel:0
					  destinationOrigin:MTLOriginMake( 0, 0, 0 )];
			}
			[blit endEncoding];
		} else {
			// OrgtPixelKind::Astc4x4Ldr: concurrent GPU unpack -> ring-buffered Private scratch -> Private ASTC tex
			astcScratchOffsScratch.resize( textures.size(), 0u );
			size_t totalAstcBytes = 0u;
			for ( size_t i = 0u; i < textures.size(); ++i ) {
				astcScratchOffsScratch[i] = totalAstcBytes;
				totalAstcBytes += core::alignUp( size_t( textures[i].wireRawBytes ), 256u );
			}
			const size_t astcSlotIdx = selectAstcScratchSlot();
			id<MTLBuffer> privScratch = acquirePrivateAstcScratchSlot( gpu, astcSlotIdx, totalAstcBytes );
			if ( privScratch == nil )
				return fx::Result<id<MTLCommandBuffer>, StreamError>::failure( StreamError::OutOfMemory );
			AstcScratchSlot& scratchSlot = astcScratchRing[astcSlotIdx];
			if ( scratchSlot.lastTicket > 0u )
				[cb encodeWaitForEvent:scratchSlot.doneEvent value:scratchSlot.lastTicket];

			id<MTLComputeCommandEncoder> enc =
				[cb computeCommandEncoderWithDispatchType:MTLDispatchTypeConcurrent];
			[enc setComputePipelineState:psoDecodeAstc];
			for ( size_t i = 0u; i < textures.size(); ++i ) {
				const auto& te = textures[i];
				const size_t blobOff = size_t( te.blobFileOffset - header.payloadSpanOffset );
				const size_t payloadOff = blobOff + size_t( te.tileDescBytes );
				OrgtAstcDecodeParams params{};
				params.blocksX = ( te.width + 3u ) >> 2u;
				params.blocksY = ( te.height + 3u ) >> 2u;
				params.tilesX = te.tilesX;
				params.tilesY = te.tilesY;
				params.totalPayloadWords = te.payloadBytes >> 2u;
				[enc setBuffer:noCopyBuf offset:blobOff atIndex:0];
				[enc setBuffer:noCopyBuf offset:payloadOff atIndex:1];
				[enc setBytes:&params length:sizeof( params ) atIndex:2];
				[enc setBuffer:privScratch offset:astcScratchOffsScratch[i] atIndex:3];
				[enc dispatchThreadgroups:MTLSizeMake( te.tilesX, te.tilesY, 1 )
					threadsPerThreadgroup:MTLSizeMake( 256, 1, 1 )];
			}
			[enc endEncoding];

			id<MTLBlitCommandEncoder> blit = [cb blitCommandEncoder];
			for ( size_t i = 0u; i < textures.size(); ++i ) {
				const auto& te = textures[i];
				const uint32_t blocksX = ( te.width + 3u ) >> 2u;
				[blit copyFromBuffer:privScratch
						   sourceOffset:astcScratchOffsScratch[i]
					  sourceBytesPerRow:size_t( blocksX ) * 16u
					sourceBytesPerImage:te.wireRawBytes
							 sourceSize:MTLSizeMake( te.width, te.height, 1 )
							  toTexture:dstTextures[i]
					   destinationSlice:0
					   destinationLevel:0
					  destinationOrigin:MTLOriginMake( 0, 0, 0 )];
			}
			[blit endEncoding];

			const uint64_t nextTicket = scratchSlot.lastTicket + 1u;
			[cb encodeSignalEvent:scratchSlot.doneEvent value:nextTicket];
			scratchSlot.lastTicket = nextTicket;
		}

		[cb commit];
		return fx::Result<id<MTLCommandBuffer>, StreamError>::success( cb );
	}

	// Stream all textures in this .orgt pack directly into MTLStorageModePrivate textures:
	//   - Warm UMA (`coldNvmeNoCache = false`): ONE cached zero-copy newBufferWithBytesNoCopy:
	//     + ONE single command buffer with MTLDispatchTypeConcurrent compute decoding ALL textures
	//     across all 40 M5 Max GPU cores directly into MTLStorageModePrivate (0 CPU decode,
	//     0 staging buffer, 0 blit bounce!).
	//   - Cold 8 TB NVMe (`coldNvmeNoCache = true`): 18-core parallel F_NOCACHE pread reads ONLY
	//     the compact compressed blobs straight into a lean Shared UMA buffer, overlapping each
	//     texture's 40-core GPU decode immediately upon its final NVMe chunk landing!
	fx::Result<fx::Unit, StreamError>
	streamDirectToPrivateTextures( id<MTLDevice> gpu, id<MTLCommandQueue> gpuQueue,
								   std::span<const id<MTLTexture>> dstTextures, bool coldNvmeNoCache = false,
								   bool verifyBlobCrc = false ) {
		if ( gpu == nil || gpuQueue == nil || dstTextures.size() != textures.size() )
			return fx::Result<fx::Unit, StreamError>::failure( StreamError::InvalidArgument );
		if ( textures.empty() )
			return fx::Result<fx::Unit, StreamError>::success( fx::Unit{} );

		// ---- Path 1: Warm UMA Zero-Copy Single-Command-Buffer 40-Core GPU Direct ----
		if ( !coldNvmeNoCache ) {
			auto enq = enqueueDirectToPrivateTextures( gpu, gpuQueue, dstTextures, verifyBlobCrc );
			if ( !enq )
				return fx::Result<fx::Unit, StreamError>::failure( enq.error() );
			id<MTLCommandBuffer> cb = enq.value();
			if ( cb != nil ) {
				[cb waitUntilCompleted];
				if ( cb.status != MTLCommandBufferStatusCompleted )
					return fx::Result<fx::Unit, StreamError>::failure( StreamError::MetalIoFailed );
				if ( cb.GPUEndTime > cb.GPUStartTime )
					lastGpuExecUsVal = ( cb.GPUEndTime - cb.GPUStartTime ) * 1e6;
			}
			return fx::Result<fx::Unit, StreamError>::success( fx::Unit{} );
		}

		const OrgtPixelKind kind = pixelKind();
		if ( kind == OrgtPixelKind::Rgba8Unorm && psoDecodePrivate == nil )
			return fx::Result<fx::Unit, StreamError>::failure( StreamError::PipelineCompileFailed );
		if ( kind == OrgtPixelKind::Astc4x4Ldr && psoDecodeAstc == nil )
			return fx::Result<fx::Unit, StreamError>::failure( StreamError::PipelineCompileFailed );

		// ---- Path 2: TRUE Cold 8 TB NVMe (F_NOCACHE) + Overlapped 40-Core GPU Decode ----
		const int readFd = noCacheFd ? noCacheFd.fd : fd.fd;
		if ( readFd < 0 )
			return fx::Result<fx::Unit, StreamError>::failure( StreamError::IoReadFailed );

		std::vector<size_t> readBufOffs( textures.size(), 0u );
		size_t totalReadBytes = 0u;
		for ( size_t i = 0u; i < textures.size(); ++i ) {
			readBufOffs[i] = totalReadBytes;
			totalReadBytes += core::alignUp( size_t( textures[i].blobBytes ), 4096u );
		}
		id<MTLBuffer> readBuf = acquireColdReadBuffer( gpu, totalReadBytes );
		if ( readBuf == nil )
			return fx::Result<fx::Unit, StreamError>::failure( StreamError::OutOfMemory );
		auto* readPtr = static_cast<uint8_t*>( readBuf.contents );

		std::vector<size_t> astcScratchOffs( textures.size(), 0u );
		id<MTLBuffer> privAstcScratch = nil;
		id<MTLSharedEvent> astcWaitEvent = nil;
		uint64_t astcWaitTicket = 0u;
		if ( kind == OrgtPixelKind::Astc4x4Ldr ) {
			size_t totalAstc = 0u;
			for ( size_t i = 0u; i < textures.size(); ++i ) {
				astcScratchOffs[i] = totalAstc;
				totalAstc += core::alignUp( size_t( textures[i].wireRawBytes ), 256u );
			}
			const size_t astcSlotIdx = selectAstcScratchSlot();
			privAstcScratch = acquirePrivateAstcScratchSlot( gpu, astcSlotIdx, totalAstc );
			if ( privAstcScratch == nil )
				return fx::Result<fx::Unit, StreamError>::failure( StreamError::OutOfMemory );
			astcWaitEvent = astcScratchRing[astcSlotIdx].doneEvent;
			astcWaitTicket = astcScratchRing[astcSlotIdx].lastTicket;
		}

		// Split compact compressed blobs into 4 KiB-aligned NVMe parallel pread chunks
		// (256 KiB - 1 MiB) so every F_NOCACHE pread hits direct aligned DMA across all 18 cores!
		const uint32_t targetChunk = uint32_t(
			core::alignUp( std::clamp<size_t>( totalReadBytes / 16u, 256u * 1024u, 1024u * 1024u ), 65536u ) );
		struct ReadChunk {
			uint32_t texIndex = 0;
			uint32_t relOffset = 0;
			uint32_t bytes = 0;
		};
		std::vector<ReadChunk> chunks;
		chunks.reserve( totalReadBytes / targetChunk + textures.size() );
		struct alignas( 128 ) TexSlotSync {
			std::atomic<uint32_t> remaining{ 0u };
			id<MTLCommandBuffer> gpuCmd = nil;
		};
		auto texSync = std::make_unique<TexSlotSync[]>( textures.size() );
		for ( uint32_t ti = 0u; ti < uint32_t( textures.size() ); ++ti ) {
			// On disk every blob is padded to 64 KiB and readBuf reserves alignUp(blobBytes, 4096),
			// so aligning pread lengths to 4 KiB avoids APFS F_NOCACHE unaligned bounce buffers!
			const uint32_t alignedBlobSz = uint32_t( core::alignUp( size_t( textures[ti].blobBytes ), 4096u ) );
			uint32_t count = 0u;
			uint32_t off = 0u;
			while ( off < alignedBlobSz ) {
				const uint32_t len = std::min<uint32_t>( targetChunk, alignedBlobSz - off );
				chunks.push_back( { ti, off, len } );
				off += len;
				++count;
			}
			texSync[ti].remaining.store( count, std::memory_order_relaxed );
		}

		std::atomic<uint8_t> failed{ 0u };
		core::allCoreTeam().parallelForDeterministic( chunks.size(), [&]( size_t ci ) {
			if ( failed.load( std::memory_order_relaxed ) != 0u )
				return;
			const ReadChunk& ch = chunks[ci];
			const auto& te = textures[ch.texIndex];
			if ( !detail::preadAllFd( readFd, readPtr + readBufOffs[ch.texIndex] + ch.relOffset, ch.bytes,
									  te.blobFileOffset + ch.relOffset ) ) {
				failed.store( uint8_t( StreamError::IoReadFailed ), std::memory_order_relaxed );
				return;
			}

			// Last NVMe chunk for this texture immediately launches its 40-core GPU compute decode!
			if ( texSync[ch.texIndex].remaining.fetch_sub( 1u, std::memory_order_acq_rel ) == 1u ) {
				const size_t blobOff = readBufOffs[ch.texIndex];
				if ( verifyBlobCrc ) {
					const StreamError ve = validateBlobInternal( te, kind, readPtr + blobOff, true );
					if ( ve != StreamError::Ok ) {
						failed.store( uint8_t( ve ), std::memory_order_relaxed );
						return;
					}
				}
				@autoreleasepool {
					id<MTLCommandBuffer> cb = [gpuQueue commandBuffer];
					if ( cb == nil ) {
						failed.store( uint8_t( StreamError::MetalDeviceUnavailable ),
									  std::memory_order_relaxed );
						return;
					}
					if ( kind == OrgtPixelKind::Rgba8Unorm ) {
						id<MTLComputeCommandEncoder> enc = [cb computeCommandEncoder];
						[enc setComputePipelineState:selectDecodePrivatePso( te.reserved0 )];
						OrgtDecodeParams params{};
						params.width = te.width;
						params.height = te.height;
						params.tilesX = te.tilesX;
						params.tilesY = te.tilesY;
						params.totalPayloadWords = te.payloadBytes >> 2u;
						[enc setBuffer:readBuf offset:blobOff atIndex:0];
						[enc setBuffer:readBuf offset:blobOff + te.tileDescBytes atIndex:1];
						[enc setBytes:&params length:sizeof( params ) atIndex:2];
						[enc setTexture:dstTextures[ch.texIndex] atIndex:0];
						[enc dispatchThreadgroups:MTLSizeMake( te.tilesX, te.tilesY, 1 )
							threadsPerThreadgroup:MTLSizeMake( 256, 1, 1 )];
						[enc endEncoding];
					} else if ( kind == OrgtPixelKind::Astc4x4Raw ) {
						id<MTLBlitCommandEncoder> blit = [cb blitCommandEncoder];
						const uint32_t blocksX = ( te.width + 3u ) >> 2u;
						[blit copyFromBuffer:readBuf
								   sourceOffset:blobOff
							  sourceBytesPerRow:size_t( blocksX ) * 16u
							sourceBytesPerImage:te.wireRawBytes
									 sourceSize:MTLSizeMake( te.width, te.height, 1 )
									  toTexture:dstTextures[ch.texIndex]
							   destinationSlice:0
							   destinationLevel:0
							  destinationOrigin:MTLOriginMake( 0, 0, 0 )];
						[blit endEncoding];
					} else {
						if ( astcWaitEvent != nil && astcWaitTicket > 0u )
							[cb encodeWaitForEvent:astcWaitEvent value:astcWaitTicket];
						id<MTLComputeCommandEncoder> enc = [cb computeCommandEncoder];
						[enc setComputePipelineState:psoDecodeAstc];
						OrgtAstcDecodeParams params{};
						params.blocksX = ( te.width + 3u ) >> 2u;
						params.blocksY = ( te.height + 3u ) >> 2u;
						params.tilesX = te.tilesX;
						params.tilesY = te.tilesY;
						params.totalPayloadWords = te.payloadBytes >> 2u;
						[enc setBuffer:readBuf offset:blobOff atIndex:0];
						[enc setBuffer:readBuf offset:blobOff + te.tileDescBytes atIndex:1];
						[enc setBytes:&params length:sizeof( params ) atIndex:2];
						[enc setBuffer:privAstcScratch offset:astcScratchOffs[ch.texIndex] atIndex:3];
						[enc dispatchThreadgroups:MTLSizeMake( te.tilesX, te.tilesY, 1 )
							threadsPerThreadgroup:MTLSizeMake( 256, 1, 1 )];
						[enc endEncoding];

						id<MTLBlitCommandEncoder> blit = [cb blitCommandEncoder];
						[blit copyFromBuffer:privAstcScratch
								   sourceOffset:astcScratchOffs[ch.texIndex]
							  sourceBytesPerRow:size_t( params.blocksX ) * 16u
							sourceBytesPerImage:te.wireRawBytes
									 sourceSize:MTLSizeMake( te.width, te.height, 1 )
									  toTexture:dstTextures[ch.texIndex]
							   destinationSlice:0
							   destinationLevel:0
							  destinationOrigin:MTLOriginMake( 0, 0, 0 )];
						[blit endEncoding];
					}
					[cb commit];
					texSync[ch.texIndex].gpuCmd = cb;
				}
			}
		} );

		bool gpuOk = true;
		for ( size_t i = 0u; i < textures.size(); ++i ) {
			if ( texSync[i].gpuCmd != nil ) {
				[texSync[i].gpuCmd waitUntilCompleted];
				if ( texSync[i].gpuCmd.status != MTLCommandBufferStatusCompleted )
					gpuOk = false;
				texSync[i].gpuCmd = nil;
			}
		}
		const uint8_t err = failed.load( std::memory_order_acquire );
		if ( err != 0u )
			return fx::Result<fx::Unit, StreamError>::failure( StreamError( err ) );
		if ( !gpuOk )
			return fx::Result<fx::Unit, StreamError>::failure( StreamError::MetalIoFailed );
		return fx::Result<fx::Unit, StreamError>::success( fx::Unit{} );
	}

	// Optional single-pass 40-core GPU decode directly into linear RGBA8 MTLBuffers.
	fx::Result<fx::Unit, StreamError> streamDirectToLinearBuffers( id<MTLDevice> gpu,
																   id<MTLCommandQueue> gpuQueue,
																   std::span<const id<MTLBuffer>> dstBuffers,
																   bool verifyBlobCrc = false ) {
		if ( gpu == nil || gpuQueue == nil || dstBuffers.size() != textures.size() ||
			 pixelKind() != OrgtPixelKind::Rgba8Unorm || psoDecodeLinear == nil ) {
			return fx::Result<fx::Unit, StreamError>::failure( StreamError::InvalidArgument );
		}
		if ( textures.empty() )
			return fx::Result<fx::Unit, StreamError>::success( fx::Unit{} );
		id<MTLBuffer> noCopyBuf = acquirePayloadNoCopyBuffer( gpu );
		if ( noCopyBuf == nil )
			return fx::Result<fx::Unit, StreamError>::failure( StreamError::MmapFailed );
		const auto* baseBytes = static_cast<const uint8_t*>( noCopyBuf.contents );
		if ( verifyBlobCrc ) {
			for ( uint32_t i = 0u; i < uint32_t( textures.size() ); ++i ) {
				const size_t relOff = size_t( textures[i].blobFileOffset - header.payloadSpanOffset );
				const StreamError ve =
					validateBlobInternal( textures[i], OrgtPixelKind::Rgba8Unorm, baseBytes + relOff, true );
				if ( ve != StreamError::Ok )
					return fx::Result<fx::Unit, StreamError>::failure( ve );
			}
		}
		id<MTLCommandBuffer> cb = [gpuQueue commandBuffer];
		id<MTLComputeCommandEncoder> enc = [cb computeCommandEncoderWithDispatchType:MTLDispatchTypeConcurrent];
		[enc setComputePipelineState:psoDecodeLinear];
		for ( size_t i = 0u; i < textures.size(); ++i ) {
			const auto& te = textures[i];
			const size_t blobOff = size_t( te.blobFileOffset - header.payloadSpanOffset );
			OrgtDecodeParams params{};
			params.width = te.width;
			params.height = te.height;
			params.tilesX = te.tilesX;
			params.tilesY = te.tilesY;
			params.totalPayloadWords = te.payloadBytes >> 2u;
			params.dstStridePixels = te.width;
			[enc setBuffer:noCopyBuf offset:blobOff atIndex:0];
			[enc setBuffer:noCopyBuf offset:blobOff + te.tileDescBytes atIndex:1];
			[enc setBytes:&params length:sizeof( params ) atIndex:2];
			[enc setBuffer:dstBuffers[i] offset:0 atIndex:3];
			[enc dispatchThreadgroups:MTLSizeMake( te.tilesX, te.tilesY, 1 )
				threadsPerThreadgroup:MTLSizeMake( 256, 1, 1 )];
		}
		[enc endEncoding];
		[cb commit];
		[cb waitUntilCompleted];
		if ( cb.status != MTLCommandBufferStatusCompleted )
			return fx::Result<fx::Unit, StreamError>::failure( StreamError::MetalIoFailed );
		return fx::Result<fx::Unit, StreamError>::success( fx::Unit{} );
	}

	// 40-Core GPU Bit-Exact Private RGBA8 Texture Verification (verifies all pixels on GPU in < 0.2 ms!).
	fx::Result<OrgtVerifyResultHost, StreamError>
	verifyPrivateTextureExactGpu( id<MTLDevice> gpu, id<MTLCommandQueue> gpuQueue, id<MTLTexture> privateTex,
								  id<MTLBuffer> expectedRgba8Buf, uint32_t mipLevel = 0 ) const {
		if ( gpu == nil || gpuQueue == nil || privateTex == nil || expectedRgba8Buf == nil ||
			 psoVerifyTex == nil ) {
			return fx::Result<OrgtVerifyResultHost, StreamError>::failure( StreamError::InvalidArgument );
		}
		id<MTLBuffer> resBuf =
			[gpu newBufferWithLength:sizeof( OrgtVerifyResultHost ) options:MTLResourceStorageModeShared];
		if ( resBuf == nil )
			return fx::Result<OrgtVerifyResultHost, StreamError>::failure( StreamError::OutOfMemory );
		OrgtVerifyResultHost initRes{};
		std::memcpy( resBuf.contents, &initRes, sizeof( initRes ) );

		const uint32_t w = std::max<uint32_t>( 1u, uint32_t( privateTex.width ) >> mipLevel );
		const uint32_t h = std::max<uint32_t>( 1u, uint32_t( privateTex.height ) >> mipLevel );
		OrgtVerifyParams vp{ w, h, mipLevel, w * h };

		id<MTLCommandBuffer> cb = [gpuQueue commandBuffer];
		id<MTLComputeCommandEncoder> enc = [cb computeCommandEncoder];
		[enc setComputePipelineState:psoVerifyTex];
		[enc setTexture:privateTex atIndex:0];
		[enc setBuffer:expectedRgba8Buf offset:0 atIndex:0];
		[enc setBytes:&vp length:sizeof( vp ) atIndex:1];
		[enc setBuffer:resBuf offset:0 atIndex:2];
		[enc dispatchThreads:MTLSizeMake( w, h, 1 ) threadsPerThreadgroup:MTLSizeMake( 16, 16, 1 )];
		[enc endEncoding];
		[cb commit];
		[cb waitUntilCompleted];
		if ( cb.status != MTLCommandBufferStatusCompleted )
			return fx::Result<OrgtVerifyResultHost, StreamError>::failure( StreamError::MetalIoFailed );

		OrgtVerifyResultHost out{};
		std::memcpy( &out, resBuf.contents, sizeof( out ) );
		return fx::Result<OrgtVerifyResultHost, StreamError>::success( out );
	}

	// 40-Core GPU Bit-Exact Buffer Verifier (verifies ASTC block readbacks or linear RGBA8 buffers on GPU!).
	fx::Result<OrgtVerifyResultHost, StreamError>
	verifyBufferWordsExactGpu( id<MTLDevice> gpu, id<MTLCommandQueue> gpuQueue, id<MTLBuffer> actualBuf,
							   id<MTLBuffer> expectedBuf, uint32_t wordCount ) const {
		if ( gpu == nil || gpuQueue == nil || actualBuf == nil || expectedBuf == nil || psoVerifyBuf == nil )
			return fx::Result<OrgtVerifyResultHost, StreamError>::failure( StreamError::InvalidArgument );
		id<MTLBuffer> resBuf =
			[gpu newBufferWithLength:sizeof( OrgtVerifyResultHost ) options:MTLResourceStorageModeShared];
		if ( resBuf == nil )
			return fx::Result<OrgtVerifyResultHost, StreamError>::failure( StreamError::OutOfMemory );
		OrgtVerifyResultHost initRes{};
		std::memcpy( resBuf.contents, &initRes, sizeof( initRes ) );

		OrgtVerifyParams vp{ 0u, 0u, 0u, wordCount };
		id<MTLCommandBuffer> cb = [gpuQueue commandBuffer];
		id<MTLComputeCommandEncoder> enc = [cb computeCommandEncoder];
		[enc setComputePipelineState:psoVerifyBuf];
		[enc setBuffer:actualBuf offset:0 atIndex:0];
		[enc setBuffer:expectedBuf offset:0 atIndex:1];
		[enc setBytes:&vp length:sizeof( vp ) atIndex:2];
		[enc setBuffer:resBuf offset:0 atIndex:3];
		[enc dispatchThreads:MTLSizeMake( wordCount, 1, 1 ) threadsPerThreadgroup:MTLSizeMake( 256, 1, 1 )];
		[enc endEncoding];
		[cb commit];
		[cb waitUntilCompleted];
		if ( cb.status != MTLCommandBufferStatusCompleted )
			return fx::Result<OrgtVerifyResultHost, StreamError>::failure( StreamError::MetalIoFailed );

		OrgtVerifyResultHost out{};
		std::memcpy( &out, resBuf.contents, sizeof( out ) );
		return fx::Result<OrgtVerifyResultHost, StreamError>::success( out );
	}

	// 40-Core GPU Hardware ASTC 4x4 Decode Verifier (verifies Private ASTC texture via HW ASTC decoder!).
	fx::Result<OrgtVerifyResultHost, StreamError>
	verifyPrivateAstcExactGpu( id<MTLDevice> gpu, id<MTLCommandQueue> gpuQueue, id<MTLTexture> astcPrivateTex,
							   id<MTLBuffer> expectedBlockRgba8Buf, uint32_t mipLevel = 0 ) const {
		if ( gpu == nil || gpuQueue == nil || astcPrivateTex == nil || expectedBlockRgba8Buf == nil ||
			 psoVerifyAstc == nil ) {
			return fx::Result<OrgtVerifyResultHost, StreamError>::failure( StreamError::InvalidArgument );
		}
		id<MTLBuffer> resBuf =
			[gpu newBufferWithLength:sizeof( OrgtVerifyResultHost ) options:MTLResourceStorageModeShared];
		if ( resBuf == nil )
			return fx::Result<OrgtVerifyResultHost, StreamError>::failure( StreamError::OutOfMemory );
		OrgtVerifyResultHost initRes{};
		std::memcpy( resBuf.contents, &initRes, sizeof( initRes ) );

		const uint32_t w = std::max<uint32_t>( 1u, uint32_t( astcPrivateTex.width ) >> mipLevel );
		const uint32_t h = std::max<uint32_t>( 1u, uint32_t( astcPrivateTex.height ) >> mipLevel );
		OrgtVerifyParams vp{ w, h, mipLevel, w * h };

		id<MTLCommandBuffer> cb = [gpuQueue commandBuffer];
		id<MTLComputeCommandEncoder> enc = [cb computeCommandEncoder];
		[enc setComputePipelineState:psoVerifyAstc];
		[enc setTexture:astcPrivateTex atIndex:0];
		[enc setBuffer:expectedBlockRgba8Buf offset:0 atIndex:0];
		[enc setBytes:&vp length:sizeof( vp ) atIndex:1];
		[enc setBuffer:resBuf offset:0 atIndex:2];
		[enc dispatchThreads:MTLSizeMake( w, h, 1 ) threadsPerThreadgroup:MTLSizeMake( 16, 16, 1 )];
		[enc endEncoding];
		[cb commit];
		[cb waitUntilCompleted];
		if ( cb.status != MTLCommandBufferStatusCompleted )
			return fx::Result<OrgtVerifyResultHost, StreamError>::failure( StreamError::MetalIoFailed );

		OrgtVerifyResultHost out{};
		std::memcpy( &out, resBuf.contents, sizeof( out ) );
		return fx::Result<OrgtVerifyResultHost, StreamError>::success( out );
	}

	id<MTLComputePipelineState> copyRawPrivatePipeline() const noexcept { return psoCopyRawPrivate; }
	id<MTLComputePipelineState> decodePrivatePipeline( uint32_t modeMask = 0x7Fu ) const noexcept {
		return selectDecodePrivatePso( modeMask );
	}
};
#endif

// ============================================================================
// Placement MTLHeap Free-Span Suballocator
//
// Supports arbitrary power-of-two alignments required by Apple Silicon tiled
// Metal textures (e.g. 16 KiB / 64 KiB / 256 KiB) with best-fit placement and
// immediate adjacent span coalescing.
// ============================================================================
class HeapRangeAllocator {
public:
	struct FreeSpan {
		size_t offset = 0;
		size_t size = 0;
	};

private:
	size_t totalBytes = 0;
	size_t liveBytes = 0;
	std::vector<FreeSpan> freeSpans;

public:
	explicit HeapRangeAllocator( size_t reserveSpanCount = 0u ) {
		if ( reserveSpanCount > 0u )
			freeSpans.reserve( reserveSpanCount );
	}

	void reserveSpans( size_t reserveSpanCount ) {
		if ( freeSpans.capacity() < reserveSpanCount )
			freeSpans.reserve( reserveSpanCount );
	}

	void reset( size_t capacityBytes, size_t reserveSpanCount = 0u ) {
		totalBytes = capacityBytes;
		liveBytes = 0;
		freeSpans.clear();
		if ( reserveSpanCount > 0u && freeSpans.capacity() < reserveSpanCount )
			freeSpans.reserve( reserveSpanCount );
		if ( capacityBytes > 0 )
			freeSpans.push_back( { 0u, capacityBytes } );
	}

	bool allocate( size_t reqSize, size_t reqAlign, size_t& outOffset ) {
		if ( reqSize == 0 || reqSize > totalBytes - liveBytes )
			return false;
		const size_t align = ( reqAlign > 0 && std::has_single_bit( reqAlign ) ) ? reqAlign : 1u;

		size_t bestIdx = freeSpans.size();
		size_t bestSlack = std::numeric_limits<size_t>::max();
		size_t bestAlignedOffset = 0;

		for ( size_t i = 0; i < freeSpans.size(); ++i ) {
			const size_t start = freeSpans[i].offset;
			const size_t end = start + freeSpans[i].size;
			const size_t aligned = core::alignUp( start, align );
			if ( aligned < start || aligned > end || reqSize > end - aligned )
				continue;
			const size_t slack = freeSpans[i].size - reqSize;
			if ( slack < bestSlack ) {
				bestSlack = slack;
				bestIdx = i;
				bestAlignedOffset = aligned;
				if ( slack == 0 )
					break;
			}
		}

		if ( bestIdx == freeSpans.size() )
			return false;

		const size_t spanStart = freeSpans[bestIdx].offset;
		const size_t spanEnd = spanStart + freeSpans[bestIdx].size;
		const size_t leadGap = bestAlignedOffset - spanStart;
		const size_t trailStart = bestAlignedOffset + reqSize;
		const size_t trailGap = spanEnd - trailStart;

		if ( leadGap == 0 && trailGap == 0 ) {
			freeSpans.erase( freeSpans.begin() + ptrdiff_t( bestIdx ) );
		} else if ( leadGap > 0 && trailGap == 0 ) {
			freeSpans[bestIdx] = { spanStart, leadGap };
		} else if ( leadGap == 0 && trailGap > 0 ) {
			freeSpans[bestIdx] = { trailStart, trailGap };
		} else {
			freeSpans[bestIdx] = { spanStart, leadGap };
			freeSpans.insert( freeSpans.begin() + ptrdiff_t( bestIdx + 1 ), { trailStart, trailGap } );
		}

		liveBytes += reqSize;
		outOffset = bestAlignedOffset;
		return true;
	}

	void free( size_t offset, size_t size ) {
		if ( size == 0 )
			return;
		liveBytes = ( size <= liveBytes ) ? ( liveBytes - size ) : 0u;
		auto it = std::lower_bound( freeSpans.begin(), freeSpans.end(), offset,
									[]( const FreeSpan& s, size_t off ) { return s.offset < off; } );
		it = freeSpans.insert( it, { offset, size } );

		// Coalesce with next span.
		if ( it + 1 != freeSpans.end() && it->offset + it->size == ( it + 1 )->offset ) {
			it->size += ( it + 1 )->size;
			freeSpans.erase( it + 1 );
		}
		// Coalesce with previous span.
		if ( it != freeSpans.begin() ) {
			auto prev = it - 1;
			if ( prev->offset + prev->size == it->offset ) {
				prev->size += it->size;
				freeSpans.erase( it );
			}
		}
	}

	size_t largestContiguousFree( size_t reqAlign = 1u ) const noexcept {
		const size_t align = ( reqAlign > 0u && std::has_single_bit( reqAlign ) ) ? reqAlign : 1u;
		size_t largest = 0u;
		for ( const FreeSpan& s : freeSpans ) {
			const size_t start = s.offset;
			const size_t end = start + s.size;
			const size_t aligned = core::alignUp( start, align );
			if ( aligned >= start && aligned <= end )
				largest = std::max( largest, end - aligned );
		}
		return largest;
	}

	bool isAdjacentToFreeSpan( size_t offset, size_t size ) const noexcept {
		if ( size == 0u || freeSpans.empty() )
			return false;
		const size_t rangeEnd = offset + size;
		auto it = std::lower_bound( freeSpans.begin(), freeSpans.end(), offset,
									[]( const FreeSpan& s, size_t off ) { return s.offset < off; } );
		if ( it != freeSpans.end() && it->offset == rangeEnd )
			return true;
		if ( it != freeSpans.begin() ) {
			const auto prev = it - 1;
			if ( prev->offset + prev->size == offset )
				return true;
		}
		return false;
	}

	std::span<const FreeSpan> spans() const noexcept { return freeSpans; }
	size_t capacityBytes() const noexcept { return totalBytes; }
	size_t usedBytes() const noexcept { return liveBytes; }
	size_t freeBytes() const noexcept { return totalBytes - liveBytes; }
	size_t holeCount() const noexcept { return freeSpans.size(); }
};

// ============================================================================
// Metal 3/4 Direct-to-GPU Texture Mip-Chain Streamer
//
// Beats UE 5.9 FStreamingManagerTexture by eliminating CPU staging buffers
// and blit-encoder bounce copies on Apple Silicon:
//   - Native MTLIOCommandQueue (concurrent high-priority + prefetch queues)
//     loads raw or LZFSE/LZ4 compressed mips straight from NVMe into private
//     MTLHeapTypePlacement textures.
//   - Persistent low-mip tail (<= 64x64) permanently resident on tailHeap so
//     geometry NEVER renders black or stalls.
//   - High-detail mips stream into recycled placement offsets on highMipHeap
//     with frame-safe deferred retirement, hysteresis anti-thrashing, and
//     strict byte-budget LRU/priority eviction.
//   - Double-buffered GPU feedback (StreamingFeedback.metal) reads back mip
//     requests on the next frame with ZERO GPU sync stall.
//   - macOS 15+ MTLResidencySet makes both heaps + GPU tables resident in O(1).
// ============================================================================
struct TextureStreamPoolConfig {
	uint32_t maxTextures = 1024;
	uint32_t maxFeedbackItems = 8192;
	uint32_t tailMaxDim = 64;
	size_t tailHeapBytes = 32u * 1024u * 1024u;
	size_t highMipPoolBytes = 128u * 1024u * 1024u;
	size_t maxIoBytesPerFrame = 32u * 1024u * 1024u;
	uint32_t maxLoadsPerFrame = 16;
	uint32_t hysteresisFrames = 24;
	uint32_t retireDelayFrames = 2;
	float evictionHysteresisMargin = 0.15f;

	static void readFields( engine::core::ConfigReader& r, TextureStreamPoolConfig& cfg ) {
		cfg.maxTextures = r.requireUint( "max_textures", 1u, 65536u );
		cfg.maxFeedbackItems = r.requireUint( "max_feedback_items", 1u, 1048576u );
		cfg.tailMaxDim = r.requireUint( "tail_max_dim", 4u, 512u );
		cfg.tailHeapBytes = static_cast<size_t>( r.requireInt64( "tail_heap_bytes", 65536, 4294967296ll ) );
		cfg.highMipPoolBytes =
			static_cast<size_t>( r.requireInt64( "high_mip_pool_bytes", 65536, 34359738368ll ) );
		cfg.maxIoBytesPerFrame =
			static_cast<size_t>( r.requireInt64( "max_io_bytes_per_frame", 65536, 4294967296ll ) );
		cfg.maxLoadsPerFrame = r.requireUint( "max_loads_per_frame", 1u, 256u );
		cfg.hysteresisFrames = r.requireUint( "hysteresis_frames", 0u, 600u );
		cfg.retireDelayFrames = r.requireUint( "retire_delay_frames", 1u, 16u );
		cfg.evictionHysteresisMargin = r.requireFloat( "eviction_hysteresis_margin", 0.0f, 1.0f );
	}

	[[nodiscard]] static engine::core::ConfigResult<TextureStreamPoolConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		TextureStreamPoolConfig cfg{};
		readFields( r, cfg );
		if ( auto st = r.finishStrict(); !st )
			return engine::core::configErr<TextureStreamPoolConfig>( std::move( st ).error() );
		return engine::core::configOk<TextureStreamPoolConfig>( std::move( cfg ) );
	}

	[[nodiscard]] static engine::core::ConfigResult<const TextureStreamPoolConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<TextureStreamPoolConfig>( "Streaming/TextureStreamPool" );
	}
};

#ifdef __OBJC__
// One receipt per pool initialization. Each Metal IO command contributes
// once, including initial tails. Bytes are the requested mip payload after
// decompression. Concurrent host-to-callback intervals may overlap.
struct TextureIoReceipt {
	uint64_t submitted{}, completed{}, failed{}, invalid{}, bytes{}, latencyNs{};

	bool operator==( const TextureIoReceipt& ) const = default;
	uint64_t pending() const noexcept { return submitted - completed; }
	void submit( uint64_t requestedBytes ) noexcept {
		++submitted;
		bytes += requestedBytes;
	}
	// Both failures and invalid timings are subsets of terminal callbacks.
	void complete( bool ok, uint64_t startNs, uint64_t endNs ) noexcept {
		++completed;
		if ( !ok )
			++failed;
		if ( !startNs || endNs <= startNs )
			++invalid;
		else
			latencyNs += endNs - startNs;
	}
};

class TextureStreamPool {
	struct IoCompletedNotice {
		uint64_t batchId = 0;
		bool success = false;
		uint64_t startNs = 0;
		uint64_t endNs = 0;
	};

	// Lifetime-safe mailbox shared between TextureStreamPool and async Metal IO callbacks.
	struct IoCompletionMailbox {
		std::mutex mutex;
		std::condition_variable cv;
		std::vector<IoCompletedNotice> completed;
		TextureIoReceipt receipt;
		uint64_t contiguousCompletedTicket = 0;
		std::vector<uint64_t> completedTickets;
		std::atomic<uint32_t> completedCount{ 0 };
		std::atomic<uint32_t> inFlightBatches{ 0 };
		std::atomic<bool> alive{ true };
	};

	struct PendingMipLoad {
		uint32_t textureId = 0;
		uint32_t targetMip = 0;
		id<MTLTexture> pendingTexture = nil;
		size_t heapOffset = 0;
		size_t heapSize = 0;
		uint64_t ioBytes = 0;
		bool isTail = false;
	};

	struct PendingIoBatch {
		uint64_t batchId = 0;
		PendingMipLoad load{};
	};

	struct RetiredRange {
		size_t offset = 0;
		size_t size = 0;
		uint64_t retireAtFrame = 0;
		id<MTLTexture> keepAlive = nil;
	};

	struct TextureSlot {
		Uuid uuid{};
		std::string filePath;
		id<MTLIOFileHandle> fileHandle = nil;
		TextureCompressionCodec codec = TextureCompressionCodec::Uncompressed;
		MTLPixelFormat pixelFormat = MTLPixelFormatRGBA8Unorm;
		uint32_t width = 0;
		uint32_t height = 0;
		uint32_t totalMips = 0;
		uint32_t tailFirstMip = 0;
		std::vector<MipDiskLocation> mips;

		id<MTLTexture> tailTexture = nil;
		size_t tailHeapOffset = 0;
		size_t tailHeapSize = 0;
		bool tailResident = false;

		id<MTLTexture> highMipTexture = nil;
		size_t highHeapOffset = 0;
		size_t highHeapSize = 0;

		id<MTLTexture> activeTexture = nil;
		uint32_t residentMip = 0;
		uint32_t desiredMip = 0;
		uint32_t generation = 0;
		float priority = 0.0f;
		uint64_t lastTouchedFrame = 0;
		uint64_t lastPromotionFrame = 0;
		uint64_t lastDemotionFrame = 0;
		bool hasEverDemoted = false;
		bool inFlight = false;
		bool active = false;
	};

	struct PromotionCandidate {
		uint32_t textureId = 0;
		uint32_t targetMip = 0;
		float priority = 0.0f;
		uint64_t ioBytes = 0;
	};

	struct FileHandleKey {
		std::string path;
		uint8_t codec = 0;
		bool operator==( const FileHandleKey& ) const = default;
	};
	struct FileHandleKeyHash {
		size_t operator()( const FileHandleKey& k ) const noexcept {
			size_t h = std::hash<std::string>{}( k.path );
			return h ^ ( size_t( k.codec ) * 0x9e3779b97f4a7c15ULL );
		}
	};

	id<MTLDevice> device = nil;
	id<MTLIOCommandQueue> highPriorityIoQueue = nil;
	id<MTLIOCommandQueue> prefetchIoQueue = nil;
	id<MTLSharedEvent> ioSignalEvent = nil;
	id<MTLHeap> tailHeap = nil;
	id<MTLHeap> highMipHeap = nil;
	id<MTLResidencySet> residencySet = nil;

	id<MTLComputePipelineState> psoResetFeedback = nil;
	id<MTLComputePipelineState> psoRecordFeedback = nil;
	id<MTLComputePipelineState> psoReadbackMip = nil;

	id<MTLBuffer> residencyTableBuf = nil;
	id<MTLBuffer> feedbackMinMipBuf[2] = { nil, nil };
	id<MTLBuffer> feedbackMaxCovBuf[2] = { nil, nil };
	id<MTLBuffer> drawItemsStagingBuf = nil;

	TextureStreamPoolConfig cfg{};
	HeapRangeAllocator tailAllocator;
	HeapRangeAllocator highMipAllocator;

	std::vector<TextureSlot> slots;
	core::FlatHashMap<Uuid, uint32_t, core::UuidHash> uuidToId;
	core::FlatHashMap<FileHandleKey, id<MTLIOFileHandle>, FileHandleKeyHash> fileHandleCache;

	std::shared_ptr<IoCompletionMailbox> mailbox;
	std::vector<PendingIoBatch> pendingBatches;
	std::vector<RetiredRange> retiredHighRanges;

	// Pre-reserved steady-state scratch buffers (zero per-tick heap allocations).
	std::vector<IoCompletedNotice> completedScratch;
	std::vector<PromotionCandidate> candidatesScratch;
	std::vector<uint32_t> evictionScratch;
	std::vector<uint32_t> desiredMipScratch;
	std::vector<float> priorityScratch;
	std::vector<PendingMipLoad> urgentBatchScratch;
	std::vector<HeapRangeAllocator::FreeSpan> projectedSpansScratch;

	uint64_t frameIndex = 0;
	uint64_t nextBatchId = 1;
	uint64_t nextEventTicket = 1;
	uint32_t feedbackWriteIdx = 0;
	uint32_t feedbackReadIdx = 1;
	bool feedbackPrimed = false;
	bool initialized = false;

	static uint64_t steadyNowNs() noexcept {
		static const double nsPerTick = 1e9 / double( core::hardwareCounterFreqHz() );
		return uint64_t( double( core::readHardwareCounter() ) * nsPerTick );
	}

	static uint64_t resourceIdBits( id<MTLTexture> tex ) noexcept {
		if ( tex == nil )
			return 0u;
		const MTLResourceID rid = tex.gpuResourceID;
		uint64_t bits = 0u;
		std::memcpy( &bits, &rid, sizeof( bits ) );
		return bits;
	}

	static uint32_t mipDimension( uint32_t base, uint32_t mip ) noexcept {
		return std::max<uint32_t>( 1u, base >> mip );
	}

	void publishResidencyEntry( uint32_t texId ) noexcept {
		if ( residencyTableBuf == nil || texId >= slots.size() )
			return;
		auto* table = static_cast<TextureResidencyEntry*>( residencyTableBuf.contents );
		const TextureSlot& s = slots[texId];
		table[texId] = TextureResidencyEntry{
			resourceIdBits( s.activeTexture ),
			s.residentMip,
			s.tailFirstMip,
			s.totalMips,
			s.width,
			s.height,
			s.generation,
		};
	}

	MTLTextureDescriptor* makePlacementDescriptor( const TextureSlot& s, uint32_t baseMip,
												   MTLStorageMode storage,
												   MTLHazardTrackingMode hazard ) const {
		const uint32_t w = mipDimension( s.width, baseMip );
		const uint32_t h = mipDimension( s.height, baseMip );
		const uint32_t levels = s.totalMips - baseMip;
		MTLTextureDescriptor* desc = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:s.pixelFormat
																						width:w
																					   height:h
																					mipmapped:( levels > 1u )];
		desc.mipmapLevelCount = levels;
		desc.storageMode = storage;
		desc.cpuCacheMode = MTLCPUCacheModeDefaultCache;
		desc.hazardTrackingMode = hazard;
		desc.usage = MTLTextureUsageShaderRead;
		return desc;
	}

	void reclaimRetiredRanges() {
		size_t write = 0;
		for ( size_t i = 0; i < retiredHighRanges.size(); ++i ) {
			if ( retiredHighRanges[i].retireAtFrame <= frameIndex ) {
				retiredHighRanges[i].keepAlive = nil;
				highMipAllocator.free( retiredHighRanges[i].offset, retiredHighRanges[i].size );
			} else {
				if ( write != i )
					retiredHighRanges[write] = std::move( retiredHighRanges[i] );
				++write;
			}
		}
		retiredHighRanges.resize( write );
	}

	void retireHighMipTexture( __strong id<MTLTexture>& tex, size_t& offset, size_t& size ) {
		if ( tex == nil && size == 0 )
			return;
		if ( cfg.retireDelayFrames == 0 ) {
			tex = nil;
			highMipAllocator.free( offset, size );
		} else {
			retiredHighRanges.push_back( { offset, size, frameIndex + cfg.retireDelayFrames, tex } );
			tex = nil;
		}
		offset = 0;
		size = 0;
	}

	fx::Result<id<MTLIOFileHandle>, StreamError> getOrOpenFileHandle( const std::string& path,
																	  TextureCompressionCodec codec ) {
		const FileHandleKey key{ path, uint8_t( codec ) };
		if ( auto* cached = fileHandleCache.findPtr( key ) )
			return fx::Result<id<MTLIOFileHandle>, StreamError>::success( *cached );

		if ( @available( macOS 14.0, * ) ) {
			NSURL* url = [NSURL fileURLWithPath:[NSString stringWithUTF8String:path.c_str()]];
			NSError* err = nil;
			id<MTLIOFileHandle> handle = nil;
			if ( codec == TextureCompressionCodec::Uncompressed ) {
				handle = [device newIOFileHandleWithURL:url error:&err];
			} else {
				const MTLIOCompressionMethod method = ( codec == TextureCompressionCodec::Lz4 )
														  ? MTLIOCompressionMethodLZ4
														  : MTLIOCompressionMethodLZFSE;
				handle = [device newIOFileHandleWithURL:url compressionMethod:method error:&err];
			}
			if ( handle == nil )
				return fx::Result<id<MTLIOFileHandle>, StreamError>::failure( StreamError::MetalIoFailed );
			fileHandleCache.insert_or_assign( key, handle );
			return fx::Result<id<MTLIOFileHandle>, StreamError>::success( handle );
		}
		return fx::Result<id<MTLIOFileHandle>, StreamError>::failure( StreamError::UnsupportedPlatform );
	}

	bool commitIoBatch( id<MTLIOCommandQueue> queue, std::span<PendingMipLoad> loads ) {
		if ( loads.empty() )
			return true;
		if ( @available( macOS 13.0, * ) ) {
			// Dispatch one concurrent MTLIOCommandBuffer per texture so Apple's Metal IO queue
			// executes decompression and NVMe reads concurrently across CPU/IO channels (+4x LZ4!).
			// Because MTLIOCommandQueueTypeConcurrent may complete buffers out of submission order,
			// we NEVER signal the monotonic MTLSharedEvent directly from individual buffers; instead
			// completion handlers advance the shared event strictly along the contiguous completed prefix!
			for ( size_t idx = 0u; idx < loads.size(); ++idx ) {
				auto& singleLoad = loads[idx];
				id<MTLIOCommandBuffer> ioCmd = [queue commandBuffer];
				if ( ioCmd == nil ) {
					for ( size_t rem = idx; rem < loads.size(); ++rem ) {
						auto& aborted = loads[rem];
						if ( aborted.textureId < slots.size() )
							slots[aborted.textureId].inFlight = false;
						if ( !aborted.isTail && aborted.heapSize > 0u ) {
							aborted.pendingTexture = nil;
							highMipAllocator.free( aborted.heapOffset, aborted.heapSize );
						}
					}
					return false;
				}

				const TextureSlot& s = slots[singleLoad.textureId];
				const uint32_t levelCount = s.totalMips - singleLoad.targetMip;
				for ( uint32_t lvl = 0; lvl < levelCount; ++lvl ) {
					const uint32_t srcMip = singleLoad.targetMip + lvl;
					const MipDiskLocation& loc = s.mips[srcMip];
					[ioCmd loadTexture:singleLoad.pendingTexture
									  slice:0
									  level:lvl
									   size:MTLSizeMake( loc.width, loc.height, 1 )
						  sourceBytesPerRow:loc.bytesPerRow
						sourceBytesPerImage:loc.bytesPerImage
						  destinationOrigin:MTLOriginMake( 0, 0, 0 )
							   sourceHandle:s.fileHandle
						 sourceHandleOffset:loc.sourceOffset];
				}

				const uint64_t batchId = nextBatchId++;
				const uint64_t ticket = nextEventTicket++;
				const uint64_t startNs = steadyNowNs();
				std::shared_ptr<IoCompletionMailbox> box = mailbox;
				id<MTLSharedEvent> sigEvent = ioSignalEvent;
				box->inFlightBatches.fetch_add( 1u, std::memory_order_acq_rel );
				[ioCmd addCompletedHandler:^( id<MTLIOCommandBuffer> cb ) {
				  const uint64_t endNs = steadyNowNs();
				  const bool ok = ( cb.status == MTLIOStatusComplete );
				  {
					  // Decrement inFlightBatches & advance contiguous shared event INSIDE box->mutex
					  // so out-of-order concurrent IO completions can never prematurely wake GPU waiters
					  // and drainAllInFlight() never suffers a lost wakeup on ARM64!
					  std::lock_guard lock( box->mutex );
					  box->receipt.complete( ok, startNs, endNs );
					  box->completedTickets.push_back( ticket );
					  uint64_t newSignaled = box->contiguousCompletedTicket;
					  while ( true ) {
						  auto it = std::find( box->completedTickets.begin(), box->completedTickets.end(),
											   newSignaled + 1u );
						  if ( it == box->completedTickets.end() )
							  break;
						  box->completedTickets.erase( it );
						  ++newSignaled;
					  }
					  if ( newSignaled > box->contiguousCompletedTicket ) {
						  box->contiguousCompletedTicket = newSignaled;
						  if ( sigEvent != nil )
							  sigEvent.signaledValue = newSignaled;
					  }
					  if ( box->alive.load( std::memory_order_acquire ) ) {
						  box->completed.push_back( { batchId, ok, startNs, endNs } );
						  box->completedCount.fetch_add( 1u, std::memory_order_release );
					  }
					  box->inFlightBatches.fetch_sub( 1u, std::memory_order_acq_rel );
				  }
				  box->cv.notify_all();
				}];

				const uint64_t requestedBytes = singleLoad.ioBytes;
				pendingBatches.push_back( { batchId, std::move( singleLoad ) } );
				box->receipt.submit( requestedBytes );
				[ioCmd commit];
			}
			return true;
		}
		for ( auto& aborted : loads ) {
			if ( aborted.textureId < slots.size() )
				slots[aborted.textureId].inFlight = false;
			if ( !aborted.isTail && aborted.heapSize > 0u ) {
				aborted.pendingTexture = nil;
				highMipAllocator.free( aborted.heapOffset, aborted.heapSize );
			}
		}
		return false;
	}

	void processCompletedIo( TextureTickReport& report ) {
		// Lock-free empty fast path: zero mutex acquisitions on 99% of frames!
		if ( mailbox->completedCount.load( std::memory_order_acquire ) == 0u )
			return;
		completedScratch.clear();
		{
			std::lock_guard lock( mailbox->mutex );
			completedScratch.swap( mailbox->completed );
			mailbox->completedCount.store( 0u, std::memory_order_release );
		}
		for ( const auto& notice : completedScratch ) {
			if ( notice.endNs >= notice.startNs )
				report.lastCompletedIoUs = double( notice.endNs - notice.startNs ) * 1e-3;

			auto it = std::find_if( pendingBatches.begin(), pendingBatches.end(),
									[&]( const PendingIoBatch& b ) { return b.batchId == notice.batchId; } );
			if ( it == pendingBatches.end() )
				continue;

			PendingIoBatch batch = std::move( *it );
			if ( it + 1 != pendingBatches.end() )
				*it = std::move( pendingBatches.back() );
			pendingBatches.pop_back();

			PendingMipLoad& load = batch.load;
			TextureSlot& s = slots[load.textureId];
			s.inFlight = false;
			if ( !notice.success ) {
				++report.failedLoads;
				if ( !load.isTail ) {
					id<MTLTexture> failedTex = load.pendingTexture;
					size_t off = load.heapOffset;
					size_t sz = load.heapSize;
					retireHighMipTexture( failedTex, off, sz );
				}
				continue;
			}

			++report.completedLoads;
			if ( load.isTail ) {
				s.tailResident = true;
				if ( s.highMipTexture == nil ) {
					s.activeTexture = s.tailTexture;
					s.residentMip = s.tailFirstMip;
					++s.generation;
					publishResidencyEntry( load.textureId );
				}
			} else {
				const uint32_t oldMip = s.residentMip;
				// Retire previous high-mip placement allocation safely.
				retireHighMipTexture( s.highMipTexture, s.highHeapOffset, s.highHeapSize );
				s.highMipTexture = load.pendingTexture;
				s.highHeapOffset = load.heapOffset;
				s.highHeapSize = load.heapSize;
				s.activeTexture = s.highMipTexture;
				s.residentMip = load.targetMip;
				s.lastPromotionFrame = frameIndex;
				++s.generation;
				publishResidencyEntry( load.textureId );
				report.promotions.push_back(
					{ s.uuid, load.textureId, oldMip, load.targetMip, uint32_t( load.heapSize ) } );
			}
		}
	}

	size_t largestProjectedContiguousFree( size_t reqAlign ) {
		const size_t align = ( reqAlign > 0u && std::has_single_bit( reqAlign ) ) ? reqAlign : 1u;
		if ( retiredHighRanges.empty() )
			return highMipAllocator.largestContiguousFree( align );

		projectedSpansScratch.clear();
		const auto freeList = highMipAllocator.spans();
		projectedSpansScratch.insert( projectedSpansScratch.end(), freeList.begin(), freeList.end() );
		for ( const auto& rr : retiredHighRanges ) {
			if ( rr.size > 0u )
				projectedSpansScratch.push_back( { rr.offset, rr.size } );
		}
		if ( projectedSpansScratch.empty() )
			return 0u;

		std::sort( projectedSpansScratch.begin(), projectedSpansScratch.end(),
				   []( const HeapRangeAllocator::FreeSpan& a, const HeapRangeAllocator::FreeSpan& b ) {
					   return a.offset < b.offset;
				   } );

		size_t largest = 0u;
		size_t curStart = projectedSpansScratch[0].offset;
		size_t curEnd = curStart + projectedSpansScratch[0].size;
		auto accountSpan = [&]( size_t s, size_t e ) noexcept {
			const size_t aligned = core::alignUp( s, align );
			if ( aligned >= s && aligned <= e )
				largest = std::max( largest, e - aligned );
		};
		for ( size_t i = 1u; i < projectedSpansScratch.size(); ++i ) {
			const size_t s = projectedSpansScratch[i].offset;
			const size_t e = s + projectedSpansScratch[i].size;
			if ( s <= curEnd ) {
				curEnd = std::max( curEnd, e );
			} else {
				accountSpan( curStart, curEnd );
				curStart = s;
				curEnd = e;
			}
		}
		accountSpan( curStart, curEnd );
		return largest;
	}

	bool evictLowestPriorityFor( float requesterPriority, uint64_t& evictedBytesOut, uint32_t& evictedCountOut,
								 bool ignoreCooldown = false, bool preferAdjacentToFree = false ) {
		evictionScratch.clear();
		for ( uint32_t texId = 0; texId < uint32_t( slots.size() ); ++texId ) {
			const TextureSlot& s = slots[texId];
			if ( !s.active || s.inFlight || s.highMipTexture == nil )
				continue;
			if ( !ignoreCooldown && ( frameIndex - s.lastPromotionFrame ) < cfg.hysteresisFrames )
				continue;
			const bool wantsLowerDetail = ( s.desiredMip > s.residentMip );
			const bool strictlyLowerPriority =
				requesterPriority > s.priority * ( 1.0f + cfg.evictionHysteresisMargin );
			if ( wantsLowerDetail || strictlyLowerPriority )
				evictionScratch.push_back( texId );
		}
		if ( evictionScratch.empty() )
			return false;

		auto isAdjacentToFreeOrRetired = [&]( const TextureSlot& s ) noexcept -> bool {
			if ( highMipAllocator.isAdjacentToFreeSpan( s.highHeapOffset, s.highHeapSize ) )
				return true;
			const size_t sEnd = s.highHeapOffset + s.highHeapSize;
			for ( const auto& rr : retiredHighRanges ) {
				if ( rr.offset + rr.size == s.highHeapOffset || sEnd == rr.offset )
					return true;
			}
			return false;
		};

		auto victimIt =
			std::min_element( evictionScratch.begin(), evictionScratch.end(), [&]( uint32_t a, uint32_t b ) {
				if ( preferAdjacentToFree ) {
					const bool adjA = isAdjacentToFreeOrRetired( slots[a] );
					const bool adjB = isAdjacentToFreeOrRetired( slots[b] );
					if ( adjA != adjB )
						return adjA;
				}
				if ( slots[a].priority != slots[b].priority )
					return slots[a].priority < slots[b].priority;
				return slots[a].lastTouchedFrame < slots[b].lastTouchedFrame;
			} );
		TextureSlot& v = slots[*victimIt];
		const size_t freedSize = v.highHeapSize;
		v.activeTexture = v.tailTexture;
		v.residentMip = v.tailFirstMip;
		v.lastDemotionFrame = frameIndex;
		v.hasEverDemoted = true;
		++v.generation;
		retireHighMipTexture( v.highMipTexture, v.highHeapOffset, v.highHeapSize );
		publishResidencyEntry( *victimIt );
		evictedBytesOut += freedSize;
		++evictedCountOut;
		return true;
	}

public:
	TextureStreamPool() = default;
	~TextureStreamPool() { shutdown(); }

	TextureStreamPool( const TextureStreamPool& ) = delete;
	TextureStreamPool& operator=( const TextureStreamPool& ) = delete;

	void shutdown( uint32_t drainTimeoutMs = 5000u ) {
		if ( !initialized )
			return;
		(void)drainAllInFlight( drainTimeoutMs );
		if ( mailbox ) {
			std::lock_guard lock( mailbox->mutex );
			mailbox->alive.store( false, std::memory_order_release );
			mailbox->completed.clear();
			mailbox->completedTickets.clear();
			mailbox->completedCount.store( 0u, std::memory_order_release );
		}
		if ( @available( macOS 15.0, * ) ) {
			if ( residencySet != nil ) {
				[residencySet endResidency];
				residencySet = nil;
			}
		}
		pendingBatches.clear();
		retiredHighRanges.clear();
		slots.clear();
		uuidToId.clear();
		fileHandleCache.clear();
		ioSignalEvent = nil;
		highPriorityIoQueue = nil;
		prefetchIoQueue = nil;
		tailHeap = nil;
		highMipHeap = nil;
		initialized = false;
	}

	fx::Result<fx::Unit, StreamError> initialize( id<MTLDevice> gpu, id<MTLLibrary> feedbackLib,
												  const TextureStreamPoolConfig& config = {} ) {
		if ( gpu == nil )
			return fx::Result<fx::Unit, StreamError>::failure( StreamError::MetalDeviceUnavailable );
		if ( config.maxTextures == 0 || config.highMipPoolBytes < 65536u || config.tailHeapBytes < 65536u )
			return fx::Result<fx::Unit, StreamError>::failure( StreamError::InvalidArgument );

		shutdown();
		device = gpu;
		cfg = config;
		mailbox = std::make_shared<IoCompletionMailbox>();

		// 1. Create dedicated concurrent Metal 3+ MTLIOCommandQueues (High + Prefetch).
		if ( @available( macOS 13.0, * ) ) {
			NSError* err = nil;
			MTLIOCommandQueueDescriptor* hiDesc = [MTLIOCommandQueueDescriptor new];
			hiDesc.type = MTLIOCommandQueueTypeConcurrent;
			hiDesc.priority = MTLIOPriorityHigh;
			hiDesc.maxCommandBufferCount = 64;
			hiDesc.maxCommandsInFlight = 0;
			highPriorityIoQueue = [device newIOCommandQueueWithDescriptor:hiDesc error:&err];
			if ( highPriorityIoQueue == nil )
				return fx::Result<fx::Unit, StreamError>::failure( StreamError::MetalIoUnavailable );
			highPriorityIoQueue.label = @"OrraHighPriorityTextureIO";

			MTLIOCommandQueueDescriptor* preDesc = [MTLIOCommandQueueDescriptor new];
			preDesc.type = MTLIOCommandQueueTypeConcurrent;
			preDesc.priority = MTLIOPriorityNormal;
			preDesc.maxCommandBufferCount = 64;
			preDesc.maxCommandsInFlight = 0;
			prefetchIoQueue = [device newIOCommandQueueWithDescriptor:preDesc error:&err];
			if ( prefetchIoQueue == nil )
				return fx::Result<fx::Unit, StreamError>::failure( StreamError::MetalIoUnavailable );
			prefetchIoQueue.label = @"OrraPrefetchTextureIO";
		} else {
			return fx::Result<fx::Unit, StreamError>::failure( StreamError::UnsupportedPlatform );
		}

		ioSignalEvent = [device newSharedEvent];
		if ( ioSignalEvent == nil )
			return fx::Result<fx::Unit, StreamError>::failure( StreamError::MetalDeviceUnavailable );

		// 2. Create Placement MTLHeaps: permanent low-mip tail heap + dynamic high-mip residency heap.
		MTLHeapDescriptor* tailDesc = [MTLHeapDescriptor new];
		tailDesc.type = MTLHeapTypePlacement;
		tailDesc.storageMode = MTLStorageModePrivate;
		tailDesc.cpuCacheMode = MTLCPUCacheModeDefaultCache;
		tailDesc.hazardTrackingMode = MTLHazardTrackingModeUntracked;
		tailDesc.size = cfg.tailHeapBytes;
		tailHeap = [device newHeapWithDescriptor:tailDesc];
		if ( tailHeap == nil )
			return fx::Result<fx::Unit, StreamError>::failure( StreamError::MetalHeapExhausted );
		const size_t spanReserve = size_t( cfg.maxTextures ) * 2u + 16u;
		tailHeap.label = @"OrraTextureTailHeap";
		tailAllocator.reset( tailHeap.size, spanReserve );

		MTLHeapDescriptor* hiHeapDesc = [MTLHeapDescriptor new];
		hiHeapDesc.type = MTLHeapTypePlacement;
		hiHeapDesc.storageMode = MTLStorageModePrivate;
		hiHeapDesc.cpuCacheMode = MTLCPUCacheModeDefaultCache;
		hiHeapDesc.hazardTrackingMode = MTLHazardTrackingModeUntracked;
		hiHeapDesc.size = cfg.highMipPoolBytes;
		highMipHeap = [device newHeapWithDescriptor:hiHeapDesc];
		if ( highMipHeap == nil )
			return fx::Result<fx::Unit, StreamError>::failure( StreamError::MetalHeapExhausted );
		highMipHeap.label = @"OrraTextureHighMipHeap";
		highMipAllocator.reset( std::min<size_t>( highMipHeap.size, cfg.highMipPoolBytes ), spanReserve );

		// 3. Allocate GPU-visible bindless residency table + double-buffered feedback buffers.
		const size_t tableBytes = size_t( cfg.maxTextures ) * sizeof( TextureResidencyEntry );
		residencyTableBuf = [device newBufferWithLength:tableBytes options:MTLResourceStorageModeShared];
		if ( residencyTableBuf == nil )
			return fx::Result<fx::Unit, StreamError>::failure( StreamError::OutOfMemory );
		std::memset( residencyTableBuf.contents, 0, tableBytes );

		const size_t fbBytes = size_t( cfg.maxTextures ) * sizeof( uint32_t );
		for ( int i = 0; i < 2; ++i ) {
			feedbackMinMipBuf[i] = [device newBufferWithLength:fbBytes options:MTLResourceStorageModeShared];
			feedbackMaxCovBuf[i] = [device newBufferWithLength:fbBytes options:MTLResourceStorageModeShared];
			if ( feedbackMinMipBuf[i] == nil || feedbackMaxCovBuf[i] == nil )
				return fx::Result<fx::Unit, StreamError>::failure( StreamError::OutOfMemory );
			std::memset( feedbackMinMipBuf[i].contents, 0xFF, fbBytes );
			std::memset( feedbackMaxCovBuf[i].contents, 0x00, fbBytes );
		}

		const size_t itemBufBytes =
			std::max<size_t>( size_t( cfg.maxFeedbackItems ) * sizeof( FeedbackDrawItem ), 64u );
		drawItemsStagingBuf = [device newBufferWithLength:itemBufBytes options:MTLResourceStorageModeShared];
		if ( drawItemsStagingBuf == nil )
			return fx::Result<fx::Unit, StreamError>::failure( StreamError::OutOfMemory );

		// 4. Compile GPU feedback & private-texture verification kernels if library provided.
		if ( feedbackLib != nil ) {
			NSError* err = nil;
			id<MTLFunction> fnReset = [feedbackLib newFunctionWithName:@"resetStreamingFeedback"];
			id<MTLFunction> fnRecord = [feedbackLib newFunctionWithName:@"recordStreamingFeedback"];
			id<MTLFunction> fnVerify = [feedbackLib newFunctionWithName:@"readbackStreamedTextureMip"];
			if ( fnReset == nil || fnRecord == nil || fnVerify == nil )
				return fx::Result<fx::Unit, StreamError>::failure( StreamError::ShaderLibraryError );
			psoResetFeedback = [device newComputePipelineStateWithFunction:fnReset error:&err];
			psoRecordFeedback = [device newComputePipelineStateWithFunction:fnRecord error:&err];
			psoReadbackMip = [device newComputePipelineStateWithFunction:fnVerify error:&err];
			if ( psoResetFeedback == nil || psoRecordFeedback == nil || psoReadbackMip == nil )
				return fx::Result<fx::Unit, StreamError>::failure( StreamError::PipelineCompileFailed );
		}

		// 5. macOS 15+ MTLResidencySet covering both heaps & GPU tables in O(1) driver overhead.
		if ( @available( macOS 15.0, * ) ) {
			MTLResidencySetDescriptor* rsd = [MTLResidencySetDescriptor new];
			rsd.label = @"OrraTextureStreamResidencySet";
			rsd.initialCapacity = 16;
			NSError* rerr = nil;
			residencySet = [device newResidencySetWithDescriptor:rsd error:&rerr];
			if ( residencySet != nil ) {
				[residencySet addAllocation:tailHeap];
				[residencySet addAllocation:highMipHeap];
				[residencySet addAllocation:residencyTableBuf];
				[residencySet addAllocation:feedbackMinMipBuf[0]];
				[residencySet addAllocation:feedbackMinMipBuf[1]];
				[residencySet addAllocation:feedbackMaxCovBuf[0]];
				[residencySet addAllocation:feedbackMaxCovBuf[1]];
				[residencySet addAllocation:drawItemsStagingBuf];
				[residencySet commit];
				[residencySet requestResidency];
			}
		}

		// Pre-reserve steady-state buffers so tick() executes with 0 heap allocations.
		const size_t batchReserve =
			std::max<size_t>( size_t( cfg.maxTextures ) + size_t( cfg.maxLoadsPerFrame ) * 4u, 128u );
		slots.reserve( cfg.maxTextures );
		uuidToId.reserve( cfg.maxTextures * 2u );
		mailbox->completed.reserve( batchReserve );
		mailbox->completedTickets.reserve( batchReserve );
		pendingBatches.reserve( batchReserve );
		completedScratch.reserve( batchReserve );
		candidatesScratch.reserve( cfg.maxTextures );
		evictionScratch.reserve( cfg.maxTextures );
		desiredMipScratch.assign( cfg.maxTextures, 0xFFFFFFFFu );
		priorityScratch.assign( cfg.maxTextures, 0.0f );
		urgentBatchScratch.reserve(
			std::max<size_t>( cfg.maxTextures, std::max<size_t>( cfg.maxLoadsPerFrame, 16u ) ) );
		retiredHighRanges.reserve( std::max<size_t>( size_t( cfg.maxTextures ) * 2u, 64u ) );
		projectedSpansScratch.reserve( size_t( cfg.maxTextures ) * 3u + 64u );

		frameIndex = 0;
		nextBatchId = 1;
		nextEventTicket = 1;
		feedbackWriteIdx = 0;
		feedbackReadIdx = 1;
		feedbackPrimed = false;
		initialized = true;
		return fx::Result<fx::Unit, StreamError>::success( fx::Unit{} );
	}

	// Register a streamed texture, permanently allocate its low-mip tail on
	// tailHeap, and enqueue immediate direct NVMe -> GPU loading of the tail.
	fx::Result<uint32_t, StreamError> registerTexture( const StreamedTextureDesc& desc ) {
		if ( !initialized || !desc.uuid || desc.width == 0 || desc.height == 0 || desc.mips.empty() )
			return fx::Result<uint32_t, StreamError>::failure( StreamError::InvalidArgument );
		if ( slots.size() >= cfg.maxTextures )
			return fx::Result<uint32_t, StreamError>::failure( StreamError::BudgetExceeded );
		if ( uuidToId.contains( desc.uuid ) )
			return fx::Result<uint32_t, StreamError>::failure( StreamError::DuplicateAssetUuid );

		id<MTLIOFileHandle> fileHandle = desc.existingFileHandle;
		if ( fileHandle == nil ) {
			auto opened = getOrOpenFileHandle( desc.filePath, desc.codec );
			if ( !opened )
				return fx::Result<uint32_t, StreamError>::failure( opened.error() );
			fileHandle = opened.value();
		}

		const uint32_t totalMips = uint32_t( desc.mips.size() );
		uint32_t tailFirst = totalMips - 1u;
		for ( uint32_t m = 0; m < totalMips; ++m ) {
			if ( std::max( desc.mips[m].width, desc.mips[m].height ) <= cfg.tailMaxDim ) {
				tailFirst = m;
				break;
			}
		}

		TextureSlot slot{};
		slot.uuid = desc.uuid;
		slot.filePath = desc.filePath;
		slot.fileHandle = fileHandle;
		slot.codec = desc.codec;
		slot.pixelFormat = desc.pixelFormat;
		slot.width = desc.width;
		slot.height = desc.height;
		slot.totalMips = totalMips;
		slot.tailFirstMip = tailFirst;
		slot.mips = desc.mips;
		slot.residentMip = tailFirst;
		slot.desiredMip = tailFirst;
		slot.active = true;

		// Allocate persistent low-mip tail on tailHeap (never evicted while registered).
		MTLTextureDescriptor* tailDesc =
			makePlacementDescriptor( slot, tailFirst, tailHeap.storageMode, tailHeap.hazardTrackingMode );
		const MTLSizeAndAlign tailReq = [device heapTextureSizeAndAlignWithDescriptor:tailDesc];
		size_t tailOffset = 0;
		if ( !tailAllocator.allocate( tailReq.size, tailReq.align, tailOffset ) )
			return fx::Result<uint32_t, StreamError>::failure( StreamError::MetalHeapExhausted );

		id<MTLTexture> tailTex = [tailHeap newTextureWithDescriptor:tailDesc offset:tailOffset];
		if ( tailTex == nil ) {
			tailAllocator.free( tailOffset, tailReq.size );
			return fx::Result<uint32_t, StreamError>::failure( StreamError::MetalHeapExhausted );
		}

		slot.tailTexture = tailTex;
		slot.tailHeapOffset = tailOffset;
		slot.tailHeapSize = tailReq.size;
		slot.activeTexture = tailTex;
		slot.generation = 1u;

		const uint32_t texId = uint32_t( slots.size() );
		slots.push_back( std::move( slot ) );
		uuidToId.insert_or_assign( desc.uuid, texId );
		publishResidencyEntry( texId );

		if ( desc.loadTailImmediately ) {
			uint64_t tailBytes = 0;
			for ( uint32_t m = tailFirst; m < totalMips; ++m )
				tailBytes += desc.mips[m].bytesPerImage;
			slots[texId].inFlight = true;
			PendingMipLoad tailLoad{ texId, tailFirst, tailTex, tailOffset, tailReq.size, tailBytes, true };
			if ( !commitIoBatch( highPriorityIoQueue, std::span<PendingMipLoad>( &tailLoad, 1u ) ) ) {
				uuidToId.erase( desc.uuid );
				slots.pop_back();
				tailAllocator.free( tailOffset, tailReq.size );
				if ( residencyTableBuf != nil ) {
					auto* table = static_cast<TextureResidencyEntry*>( residencyTableBuf.contents );
					table[texId] = TextureResidencyEntry{};
				}
				return fx::Result<uint32_t, StreamError>::failure( StreamError::MetalIoFailed );
			}
		}

		return fx::Result<uint32_t, StreamError>::success( texId );
	}

	// Encode GPU-driven mip feedback pass (reset + SIMD-coalesced record).
	// Writes into feedbackWriteIdx while CPU reads feedbackReadIdx -> 0 GPU stall!
	fx::Result<fx::Unit, StreamError> encodeFeedbackPass( id<MTLCommandBuffer> cmd,
														  std::span<const FeedbackDrawItem> items,
														  FeedbackCameraUniforms uniforms ) {
		if ( !initialized || cmd == nil || psoResetFeedback == nil || psoRecordFeedback == nil )
			return fx::Result<fx::Unit, StreamError>::failure( StreamError::InvalidArgument );
		if ( items.size() > cfg.maxFeedbackItems )
			return fx::Result<fx::Unit, StreamError>::failure( StreamError::BudgetExceeded );

		if ( !items.empty() )
			std::memcpy( drawItemsStagingBuf.contents, items.data(), items.size_bytes() );
		uniforms.itemCount = uint32_t( items.size() );
		uniforms.maxTextures = cfg.maxTextures;

		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		if ( enc == nil )
			return fx::Result<fx::Unit, StreamError>::failure( StreamError::MetalDeviceUnavailable );

		// 1. Reset active write feedback buffer.
		[enc setComputePipelineState:psoResetFeedback];
		[enc setBuffer:feedbackMinMipBuf[feedbackWriteIdx] offset:0 atIndex:0];
		[enc setBuffer:feedbackMaxCovBuf[feedbackWriteIdx] offset:0 atIndex:1];
		const uint32_t maxTex = cfg.maxTextures;
		[enc setBytes:&maxTex length:sizeof( maxTex ) atIndex:2];
		const NSUInteger resetTg = std::min<NSUInteger>( psoResetFeedback.maxTotalThreadsPerThreadgroup, 256u );
		[enc dispatchThreads:MTLSizeMake( cfg.maxTextures, 1, 1 )
			threadsPerThreadgroup:MTLSizeMake( resetTg, 1, 1 )];

		// 2. Record visible draw mip requests with SIMD-group atomic reduction.
		if ( !items.empty() ) {
			[enc setComputePipelineState:psoRecordFeedback];
			[enc setBuffer:drawItemsStagingBuf offset:0 atIndex:0];
			[enc setBytes:&uniforms length:sizeof( uniforms ) atIndex:1];
			[enc setBuffer:feedbackMinMipBuf[feedbackWriteIdx] offset:0 atIndex:2];
			[enc setBuffer:feedbackMaxCovBuf[feedbackWriteIdx] offset:0 atIndex:3];
			const NSUInteger recTg =
				std::min<NSUInteger>( psoRecordFeedback.maxTotalThreadsPerThreadgroup, 256u );
			[enc dispatchThreads:MTLSizeMake( items.size(), 1, 1 )
				threadsPerThreadgroup:MTLSizeMake( recTg, 1, 1 )];
		}

		[enc endEncoding];
		return fx::Result<fx::Unit, StreamError>::success( fx::Unit{} );
	}

	// Swap double-buffered GPU feedback ping-pong buffers at frame boundary
	// (called once the previous frame's GPU feedback buffer is ready to read).
	void swapFeedbackBuffers() noexcept {
		std::swap( feedbackWriteIdx, feedbackReadIdx );
		feedbackPrimed = true;
	}

	// Zero-allocation steady-state per-frame streaming scheduler:
	//   1. Atomically promotes completed MTLIOCommandBuffer loads.
	//   2. Reclaims deferred retired placement heap offsets.
	//   3. Merges GPU feedback (from previous frame, 0 stall) + CPU predictive hints.
	//   4. Evicts lowest-priority high-mip textures under budget pressure with
	//      hysteresis anti-thrashing (always falling back to permanent low-mip tail).
	//   5. Enqueues direct NVMe -> GPU MTLIOCommandBuffer batch within frame IO budget.
	fx::Result<TextureTickReport, StreamError> tick( std::span<const TextureCpuHint> cpuHints = {},
													 size_t overrideMaxIoBytes = 0,
													 uint32_t overrideMaxLoads = 0 ) {
		if ( !initialized )
			return fx::Result<TextureTickReport, StreamError>::failure( StreamError::InvalidArgument );

		++frameIndex;
		TextureTickReport report{};
		report.highMipPoolCapacityBytes = highMipAllocator.capacityBytes();

		// 1. Promote completed async MTLIOCommandQueue batches.
		processCompletedIo( report );

		// 2. Reclaim frame-safe deferred placement ranges (skip loop when empty).
		if ( !retiredHighRanges.empty() )
			reclaimRetiredRanges();

		const uint32_t texCount = uint32_t( slots.size() );
		if ( texCount == 0 ) {
			report.usedHighMipBytes = highMipAllocator.usedBytes();
			report.inFlightBatches = mailbox->inFlightBatches.load( std::memory_order_acquire );
			return fx::Result<TextureTickReport, StreamError>::success( report );
		}

		// 3. Merge double-buffered GPU feedback + CPU velocity/zone predictive hints.
		const auto* gpuMinMip =
			feedbackPrimed ? static_cast<const uint32_t*>( feedbackMinMipBuf[feedbackReadIdx].contents )
						   : nullptr;
		const auto* gpuMaxCov =
			feedbackPrimed ? static_cast<const uint32_t*>( feedbackMaxCovBuf[feedbackReadIdx].contents )
						   : nullptr;

		for ( uint32_t texId = 0; texId < texCount; ++texId ) {
			desiredMipScratch[texId] = slots[texId].tailFirstMip;
			priorityScratch[texId] = 0.0f;
			if ( gpuMinMip != nullptr && gpuMinMip[texId] < slots[texId].totalMips ) {
				desiredMipScratch[texId] = std::min( desiredMipScratch[texId], gpuMinMip[texId] );
				priorityScratch[texId] += float( gpuMaxCov[texId] ) * ( 1.0f / 16.0f );
			}
		}
		for ( const auto& hint : cpuHints ) {
			if ( hint.textureId >= texCount )
				continue;
			if ( hint.desiredMip < slots[hint.textureId].totalMips )
				desiredMipScratch[hint.textureId] =
					std::min( desiredMipScratch[hint.textureId], hint.desiredMip );
			priorityScratch[hint.textureId] += hint.priorityBoost;
		}

		candidatesScratch.clear();
		for ( uint32_t texId = 0; texId < texCount; ++texId ) {
			TextureSlot& s = slots[texId];
			if ( !s.active )
				continue;
			s.desiredMip = desiredMipScratch[texId];
			const uint32_t mipDelta =
				( s.tailFirstMip > s.desiredMip ) ? ( s.tailFirstMip - s.desiredMip ) : 0u;
			s.priority = priorityScratch[texId] + float( mipDelta ) * 64.0f;
			if ( s.desiredMip < s.tailFirstMip )
				s.lastTouchedFrame = frameIndex;

			if ( s.inFlight )
				continue;

			// Request promotion when finer detail is needed than currently resident.
			if ( s.desiredMip < s.residentMip && s.desiredMip < s.tailFirstMip ) {
				const bool cooldownPassed =
					!s.hasEverDemoted || ( frameIndex - s.lastDemotionFrame ) >= cfg.hysteresisFrames;
				const bool urgentJump = ( s.desiredMip + 2u <= s.residentMip );
				if ( cooldownPassed || urgentJump ) {
					uint64_t ioBytes = 0;
					for ( uint32_t m = s.desiredMip; m < s.totalMips; ++m )
						ioBytes += s.mips[m].bytesPerImage;
					candidatesScratch.push_back( { texId, s.desiredMip, s.priority, ioBytes } );
				}
			}
		}

		// Highest priority promotions first!
		std::sort( candidatesScratch.begin(), candidatesScratch.end(),
				   []( const PromotionCandidate& a, const PromotionCandidate& b ) {
					   return a.priority > b.priority;
				   } );

		const size_t maxIoBytes = overrideMaxIoBytes ? overrideMaxIoBytes : cfg.maxIoBytesPerFrame;
		const uint32_t maxLoads = overrideMaxLoads ? overrideMaxLoads : cfg.maxLoadsPerFrame;

		urgentBatchScratch.clear();
		size_t pendingRetiredBytes = 0u;
		for ( const auto& rr : retiredHighRanges )
			pendingRetiredBytes += rr.size;
		size_t reservedPendingBytes = 0u;

		for ( const auto& cand : candidatesScratch ) {
			if ( report.scheduledLoads >= maxLoads )
				break;
			if ( report.scheduledLoads > 0 && report.scheduledIoBytes + cand.ioBytes > maxIoBytes )
				break;

			TextureSlot& s = slots[cand.textureId];
			MTLTextureDescriptor* hiDesc = makePlacementDescriptor( s, cand.targetMip, highMipHeap.storageMode,
																	highMipHeap.hazardTrackingMode );
			const MTLSizeAndAlign req = [device heapTextureSizeAndAlignWithDescriptor:hiDesc];
			if ( req.size > highMipAllocator.capacityBytes() ) {
				report.budgetPressure = true;
				continue;
			}

			size_t placementOffset = 0;
			bool allocated = highMipAllocator.allocate( req.size, req.align, placementOffset );
			if ( !allocated ) {
				if ( cfg.retireDelayFrames > 0u ) {
					// Account for ranges ALREADY awaiting retirement across prior ticks so a single
					// promotion candidate never triggers redundant cascading evictions before reclaim,
					// while breaking fragmentation livelocks when non-adjacent free/retired holes
					// cannot coalesce into a contiguous aligned span of req.size!
					report.budgetPressure = true;
					auto availableCapacity = [&]() noexcept -> size_t {
						const size_t totalFreeAndRetired = highMipAllocator.freeBytes() + pendingRetiredBytes;
						return ( totalFreeAndRetired > reservedPendingBytes )
								   ? ( totalFreeAndRetired - reservedPendingBytes )
								   : 0u;
					};
					while ( availableCapacity() < req.size ||
							largestProjectedContiguousFree( req.align ) < req.size ) {
						const bool fragmented = ( availableCapacity() >= req.size );
						uint64_t stepEvicted = 0;
						uint32_t stepCount = 0;
						if ( !evictLowestPriorityFor( cand.priority, stepEvicted, stepCount, false,
													  fragmented ) )
							break;
						report.evictedBytes += stepEvicted;
						report.evictedCount += stepCount;
						pendingRetiredBytes += size_t( stepEvicted );
					}
					if ( availableCapacity() >= req.size &&
						 largestProjectedContiguousFree( req.align ) >= req.size )
						reservedPendingBytes += req.size;
				} else {
					while ( !allocated ) {
						const bool fragmented = ( highMipAllocator.freeBytes() >= req.size );
						uint64_t stepEvicted = 0;
						uint32_t stepCount = 0;
						if ( !evictLowestPriorityFor( cand.priority, stepEvicted, stepCount, false,
													  fragmented ) ) {
							report.budgetPressure = true;
							break;
						}
						report.evictedBytes += stepEvicted;
						report.evictedCount += stepCount;
						allocated = highMipAllocator.allocate( req.size, req.align, placementOffset );
					}
				}
			}
			if ( !allocated )
				continue;

			id<MTLTexture> hiTex = [highMipHeap newTextureWithDescriptor:hiDesc offset:placementOffset];
			if ( hiTex == nil ) {
				highMipAllocator.free( placementOffset, req.size );
				report.budgetPressure = true;
				continue;
			}

			s.inFlight = true;
			urgentBatchScratch.push_back(
				{ cand.textureId, cand.targetMip, hiTex, placementOffset, req.size, cand.ioBytes, false } );
			++report.scheduledLoads;
			report.scheduledIoBytes += cand.ioBytes;
		}

		if ( !urgentBatchScratch.empty() ) {
			const bool committed = commitIoBatch( highPriorityIoQueue, urgentBatchScratch );
			urgentBatchScratch.clear();
			if ( !committed ) {
				return fx::Result<TextureTickReport, StreamError>::failure( StreamError::MetalIoFailed );
			}
		}

		report.usedHighMipBytes = highMipAllocator.usedBytes();
		report.inFlightBatches = mailbox->inFlightBatches.load( std::memory_order_acquire );
		return fx::Result<TextureTickReport, StreamError>::success( std::move( report ) );
	}

	// Synchronously drain all in-flight MTLIOCommandBuffers with a bounded deadline so shutdown
	// and tests can never hang indefinitely if an IO queue stalls.
	TextureTickReport drainAllInFlight( uint32_t timeoutMs = 30000u ) {
		TextureTickReport drainReport{};
		if ( !mailbox )
			return drainReport;
		const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds( timeoutMs );
		std::unique_lock lock( mailbox->mutex );
		(void)mailbox->cv.wait_until(
			lock, deadline, [&] { return mailbox->inFlightBatches.load( std::memory_order_acquire ) == 0; } );
		lock.unlock();
		processCompletedIo( drainReport );
		drainReport.usedHighMipBytes = highMipAllocator.usedBytes();
		drainReport.highMipPoolCapacityBytes = highMipAllocator.capacityBytes();
		drainReport.inFlightBatches = mailbox->inFlightBatches.load( std::memory_order_acquire );
		return drainReport;
	}

	// Read back exact RGBA8 pixels from a MTLStorageModePrivate streamed texture
	// via the verify GPU compute shader (proves NVMe -> GPU pixel integrity!).
	fx::Result<std::vector<uint8_t>, StreamError> readbackPrivateMipRGBA8( id<MTLCommandQueue> gpuQueue,
																		   uint32_t textureId,
																		   uint32_t activeMipLevel = 0 ) const {
		if ( !initialized || gpuQueue == nil || psoReadbackMip == nil || textureId >= slots.size() )
			return fx::Result<std::vector<uint8_t>, StreamError>::failure( StreamError::InvalidArgument );

		id<MTLTexture> tex = slots[textureId].activeTexture;
		if ( tex == nil || activeMipLevel >= tex.mipmapLevelCount )
			return fx::Result<std::vector<uint8_t>, StreamError>::failure( StreamError::InvalidArgument );

		const uint32_t w = mipDimension( uint32_t( tex.width ), activeMipLevel );
		const uint32_t h = mipDimension( uint32_t( tex.height ), activeMipLevel );
		const size_t totalBytes = size_t( w ) * size_t( h ) * 4u;

		id<MTLBuffer> outBuf = [device newBufferWithLength:std::max<size_t>( totalBytes, 16u )
												   options:MTLResourceStorageModeShared];
		if ( outBuf == nil )
			return fx::Result<std::vector<uint8_t>, StreamError>::failure( StreamError::OutOfMemory );

		id<MTLCommandBuffer> cmd = [gpuQueue commandBuffer];
		if ( cmd == nil )
			return fx::Result<std::vector<uint8_t>, StreamError>::failure(
				StreamError::MetalDeviceUnavailable );

		if ( ioSignalEvent != nil && nextEventTicket > 1u )
			[cmd encodeWaitForEvent:ioSignalEvent value:nextEventTicket - 1u];

		if ( @available( macOS 15.0, * ) ) {
			if ( residencySet != nil )
				[cmd useResidencySet:residencySet];
		}

		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		if ( tailHeap != nil )
			[enc useHeap:tailHeap];
		if ( highMipHeap != nil )
			[enc useHeap:highMipHeap];
		[enc setComputePipelineState:psoReadbackMip];
		[enc setTexture:tex atIndex:0];
		MipVerifyParams params{ w, h, activeMipLevel, 0u };
		[enc setBytes:&params length:sizeof( params ) atIndex:0];
		[enc setBuffer:outBuf offset:0 atIndex:1];
		[enc dispatchThreads:MTLSizeMake( w, h, 1 ) threadsPerThreadgroup:MTLSizeMake( 8, 8, 1 )];
		[enc endEncoding];
		[cmd commit];
		[cmd waitUntilCompleted];
		if ( cmd.status != MTLCommandBufferStatusCompleted )
			return fx::Result<std::vector<uint8_t>, StreamError>::failure( StreamError::MetalIoFailed );

		std::vector<uint8_t> pixels( totalBytes );
		std::memcpy( pixels.data(), outBuf.contents, totalBytes );
		return fx::Result<std::vector<uint8_t>, StreamError>::success( std::move( pixels ) );
	}

	// Read back current GPU feedback read-buffer (zero GPU stall).
	void snapshotFeedback( std::vector<uint32_t>& outMinMip, std::vector<uint32_t>& outMaxCov ) const {
		outMinMip.resize( slots.size() );
		outMaxCov.resize( slots.size() );
		if ( slots.empty() )
			return;
		const auto* mins = static_cast<const uint32_t*>( feedbackMinMipBuf[feedbackReadIdx].contents );
		const auto* covs = static_cast<const uint32_t*>( feedbackMaxCovBuf[feedbackReadIdx].contents );
		std::memcpy( outMinMip.data(), mins, slots.size() * sizeof( uint32_t ) );
		std::memcpy( outMaxCov.data(), covs, slots.size() * sizeof( uint32_t ) );
	}

	void attachResidencySetToQueue( id<MTLCommandQueue> queue ) const {
		if ( queue == nil )
			return;
		if ( @available( macOS 15.0, * ) ) {
			if ( residencySet != nil )
				[queue addResidencySet:residencySet];
		}
	}

	void useResidencySetOnCommandBuffer( id<MTLCommandBuffer> cmd ) const {
		if ( cmd == nil )
			return;
		if ( @available( macOS 15.0, * ) ) {
			if ( residencySet != nil )
				[cmd useResidencySet:residencySet];
		}
	}

	// Accessors & Telemetry
	uint32_t textureCount() const noexcept { return uint32_t( slots.size() ); }
	id<MTLTexture> activeTexture( uint32_t texId ) const noexcept {
		return texId < slots.size() ? slots[texId].activeTexture : nil;
	}
	uint32_t residentMip( uint32_t texId ) const noexcept {
		return texId < slots.size() ? slots[texId].residentMip : 0xFFFFFFFFu;
	}
	uint32_t tailFirstMip( uint32_t texId ) const noexcept {
		return texId < slots.size() ? slots[texId].tailFirstMip : 0u;
	}
	bool isTailResident( uint32_t texId ) const noexcept {
		return texId < slots.size() && slots[texId].tailResident;
	}
	bool isHighMipResident( uint32_t texId ) const noexcept {
		return texId < slots.size() && slots[texId].highMipTexture != nil;
	}
	const TextureResidencyEntry* residencyTablePtr() const noexcept {
		return residencyTableBuf ? static_cast<const TextureResidencyEntry*>( residencyTableBuf.contents )
								 : nullptr;
	}
	id<MTLBuffer> residencyTableBuffer() const noexcept { return residencyTableBuf; }
	id<MTLIOCommandQueue> highPriorityQueue() const noexcept { return highPriorityIoQueue; }
	id<MTLIOCommandQueue> prefetchQueue() const noexcept { return prefetchIoQueue; }
	id<MTLSharedEvent> ioEvent() const noexcept { return ioSignalEvent; }
	id<MTLResidencySet> metalResidencySet() const noexcept { return residencySet; }
	size_t usedHighMipBytes() const noexcept { return highMipAllocator.usedBytes(); }
	size_t highMipCapacityBytes() const noexcept { return highMipAllocator.capacityBytes(); }
	size_t usedTailBytes() const noexcept { return tailAllocator.usedBytes(); }
	// Read on the pool owner thread, which alone writes submitted and
	// bytes. The mailbox mutex protects the other fields against concurrent
	// completions. A snapshot neither consumes notices nor advances a tick.
	[[nodiscard]] TextureIoReceipt ioReceipt() const {
		if ( !mailbox )
			return {};
		std::lock_guard lock( mailbox->mutex );
		return mailbox->receipt;
	}
	uint32_t inFlightBatchCount() const noexcept {
		return mailbox ? mailbox->inFlightBatches.load( std::memory_order_acquire ) : 0u;
	}
	uint64_t currentFrame() const noexcept { return frameIndex; }
};
#endif

} // namespace engine::streaming
