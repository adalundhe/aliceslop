#pragma once

#include "Engine/Core/CoreFile.hpp"
#include "Engine/Core/FlatHashMap.hpp"
#include "Engine/Core/Memory.hpp"
#include "Engine/Core/Effect.hpp"
#include "Engine/Core/Resource.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cerrno>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <span>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include <compression.h>
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

#ifdef __OBJC__
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#endif

namespace engine::streaming {

using engine::core::Uuid;
namespace resources = engine::core::resources;

// ============================================================================
// Typed Streaming Errors (zero silent failures, composes with engine::fx::Result)
// ============================================================================
enum class StreamError : uint8_t {
	Ok = 0,
	InvalidArgument,
	IoOpenFailed,
	IoReadFailed,
	IoWriteFailed,
	MmapFailed,
	InvalidMagic,
	UnsupportedVersion,
	TruncatedArchive,
	CorruptHeaderCrc,
	CorruptTocCrc,
	CorruptEntryCrc,
	CompressionFailed,
	DecompressionFailed,
	AssetNotFound,
	DuplicateAssetUuid,
	MissingDependency,
	CyclicDependency,
	OutOfMemory,
	InvalidCoreFile,
	MetalDeviceUnavailable,
	MetalIoUnavailable,
	MetalIoFailed,
	MetalHeapExhausted,
	ShaderLibraryError,
	BinaryArchiveError,
	BinaryArchiveMiss,
	PipelineCompileFailed,
	BudgetExceeded,
	UnsupportedPlatform,
};

inline constexpr const char* streamErrorName( StreamError err ) noexcept {
	switch ( err ) {
		case StreamError::Ok:
			return "Ok";
		case StreamError::InvalidArgument:
			return "InvalidArgument";
		case StreamError::IoOpenFailed:
			return "IoOpenFailed";
		case StreamError::IoReadFailed:
			return "IoReadFailed";
		case StreamError::IoWriteFailed:
			return "IoWriteFailed";
		case StreamError::MmapFailed:
			return "MmapFailed";
		case StreamError::InvalidMagic:
			return "InvalidMagic";
		case StreamError::UnsupportedVersion:
			return "UnsupportedVersion";
		case StreamError::TruncatedArchive:
			return "TruncatedArchive";
		case StreamError::CorruptHeaderCrc:
			return "CorruptHeaderCrc";
		case StreamError::CorruptTocCrc:
			return "CorruptTocCrc";
		case StreamError::CorruptEntryCrc:
			return "CorruptEntryCrc";
		case StreamError::CompressionFailed:
			return "CompressionFailed";
		case StreamError::DecompressionFailed:
			return "DecompressionFailed";
		case StreamError::AssetNotFound:
			return "AssetNotFound";
		case StreamError::DuplicateAssetUuid:
			return "DuplicateAssetUuid";
		case StreamError::MissingDependency:
			return "MissingDependency";
		case StreamError::CyclicDependency:
			return "CyclicDependency";
		case StreamError::OutOfMemory:
			return "OutOfMemory";
		case StreamError::InvalidCoreFile:
			return "InvalidCoreFile";
		case StreamError::MetalDeviceUnavailable:
			return "MetalDeviceUnavailable";
		case StreamError::MetalIoUnavailable:
			return "MetalIoUnavailable";
		case StreamError::MetalIoFailed:
			return "MetalIoFailed";
		case StreamError::MetalHeapExhausted:
			return "MetalHeapExhausted";
		case StreamError::ShaderLibraryError:
			return "ShaderLibraryError";
		case StreamError::BinaryArchiveError:
			return "BinaryArchiveError";
		case StreamError::BinaryArchiveMiss:
			return "BinaryArchiveMiss";
		case StreamError::PipelineCompileFailed:
			return "PipelineCompileFailed";
		case StreamError::BudgetExceeded:
			return "BudgetExceeded";
		case StreamError::UnsupportedPlatform:
			return "UnsupportedPlatform";
	}
	return "UnknownStreamError";
}

// ============================================================================
// Decima ".orrapak" Binary Archive Format
//
// Designed for Apple M5 Max NVMe + Unified Memory Architecture:
//   - 64 KiB (or 256 KiB) page-aligned payloads matching NVMe/APFS & 16 KiB
//     Apple Silicon vm_page_size so uncompressed entries mount ZERO-COPY via
//     mmap() and Metal newBufferWithBytesNoCopy:.
//   - Per-entry hardware Apple Compression (LZFSE / LZ4 / uncompressed) with
//     thread-local scratch reuse (0 heap churn during background decode).
//   - Hardware ARMv8 IEEE-802.3 CRC32 verification on header, TOC+depTable,
//     stored bytes, and decoded payload (~20-25 GB/s).
//   - Pre-baked bottom-up transitive dependency table (depOffset, depCount)
//     for O(1) zero-allocation leaf-first streaming without runtime graph DFS
//     or string/path hashing.
// ============================================================================
inline constexpr uint32_t kOrraPakMagic = 0x4B50524Fu; // "ORPK"
inline constexpr uint32_t kOrraPakVersion = 1u;
inline constexpr uint32_t kOrraPakDefaultPageAlign = 65536u; // 64 KiB (4x 16 KiB ARM64 pages)
inline constexpr uint32_t kOrraPakLargePageAlign = 262144u;	 // 256 KiB

enum class AssetCompression : uint8_t {
	None = 0,
	Lz4 = 1,
	Lzfse = 2,
};

enum class AssetKind : uint8_t {
	RawBlob = 0,
	CoreFile = 1,
	StaticTile = 2,
	Geometry = 3,
	TextureMips = 4,
	ShaderLib = 5,
	ZoneManifest = 6,
};

struct alignas( 8 ) OrraPakHeader {
	uint32_t magic = kOrraPakMagic;
	uint32_t version = kOrraPakVersion;
	uint32_t pageAlignment = kOrraPakDefaultPageAlign;
	uint32_t entryCount = 0;
	uint32_t depTableCount = 0;
	uint32_t flags = 0;
	uint64_t tocOffset = 0;
	uint64_t tocByteSize = 0;
	uint64_t depTableOffset = 0;
	uint64_t depTableByteSize = 0;
	uint64_t fileTotalBytes = 0;
	uint32_t tocCrc32 = 0;	  // CRC32 over [PackEntry table || Uuid depTable]
	uint32_t headerCrc32 = 0; // CRC32 over OrraPakHeader with headerCrc32 zeroed
};
static_assert( sizeof( OrraPakHeader ) == 72 );

struct alignas( 8 ) PackEntry {
	Uuid uuid{};
	uint64_t dataOffset = 0;		// page-aligned file offset
	uint64_t storedBytes = 0;		// exact stored byte count (compressed or raw)
	uint64_t uncompressedBytes = 0; // exact logical byte count
	uint64_t paddedDiskBytes = 0;	// page-aligned reservation on disk (>= storedBytes)
	uint32_t uncompressedCrc32 = 0; // hardware CRC32 over uncompressed payload
	uint32_t storedCrc32 = 0;		// hardware CRC32 over on-disk stored bytes
	uint32_t depOffset = 0;			// start index in pre-baked bottom-up transitive dep table
	uint32_t depCount = 0;			// count of transitive dependencies (strict leaf-first order)
	uint8_t compression = 0;		// AssetCompression
	uint8_t kind = 0;				// AssetKind
	uint16_t flags = 0;
	uint32_t userTag = 0;
};
static_assert( sizeof( PackEntry ) == 72 );

namespace detail {

struct ScopedFd {
	int fd = -1;
	ScopedFd() = default;
	explicit ScopedFd( int raw ) noexcept : fd( raw ) {}
	~ScopedFd() { reset(); }
	ScopedFd( const ScopedFd& ) = delete;
	ScopedFd& operator=( const ScopedFd& ) = delete;
	ScopedFd( ScopedFd&& other ) noexcept : fd( std::exchange( other.fd, -1 ) ) {}
	ScopedFd& operator=( ScopedFd&& other ) noexcept {
		if ( this != &other ) {
			reset();
			fd = std::exchange( other.fd, -1 );
		}
		return *this;
	}
	void reset( int next = -1 ) noexcept {
		if ( fd >= 0 )
			::close( fd );
		fd = next;
	}
	explicit operator bool() const noexcept { return fd >= 0; }
};

inline bool writeAllFd( int fd, const void* data, size_t bytes ) noexcept {
	const auto* p = static_cast<const uint8_t*>( data );
	size_t written = 0;
	while ( written < bytes ) {
		const ssize_t n = ::write( fd, p + written, bytes - written );
		if ( n < 0 ) {
			if ( errno == EINTR )
				continue;
			return false;
		}
		if ( n == 0 )
			return false;
		written += size_t( n );
	}
	return true;
}

inline bool writeZerosFd( int fd, size_t bytes ) noexcept {
	alignas( 64 ) static constexpr std::array<uint8_t, 4096> kZeroPage{};
	while ( bytes > 0 ) {
		const size_t chunk = std::min( bytes, kZeroPage.size() );
		if ( !writeAllFd( fd, kZeroPage.data(), chunk ) )
			return false;
		bytes -= chunk;
	}
	return true;
}

inline bool preadAllFd( int fd, void* dst, size_t bytes, uint64_t offset ) noexcept {
	auto* p = static_cast<uint8_t*>( dst );
	size_t done = 0;
	while ( done < bytes ) {
		const ssize_t n = ::pread( fd, p + done, bytes - done, off_t( offset + done ) );
		if ( n < 0 ) {
			if ( errno == EINTR )
				continue;
			return false;
		}
		if ( n == 0 )
			return false;
		done += size_t( n );
	}
	return true;
}

inline uint32_t computeHeaderCrc( const OrraPakHeader& hdr ) noexcept {
	OrraPakHeader copy = hdr;
	copy.headerCrc32 = 0u;
	return resources::checksumUpdate( 0u, &copy, sizeof( copy ) );
}

inline compression_algorithm toAppleCompression( AssetCompression c ) noexcept {
	return ( c == AssetCompression::Lz4 ) ? COMPRESSION_LZ4 : COMPRESSION_LZFSE;
}

inline std::vector<uint8_t>& threadDecodeScratch( size_t needed ) {
	static thread_local std::vector<uint8_t> scratch;
	if ( scratch.size() < needed )
		scratch.resize( needed );
	return scratch;
}

inline std::vector<uint8_t>& threadEncodeScratch( size_t needed ) {
	static thread_local std::vector<uint8_t> scratch;
	if ( scratch.size() < needed )
		scratch.resize( needed );
	return scratch;
}

inline size_t hostVmPageSize() noexcept {
	static const size_t page = []() {
		const long p = ::sysconf( _SC_PAGESIZE );
		return ( p > 0 ) ? size_t( p ) : size_t( 16384u );
	}();
	return page;
}

} // namespace detail

// ============================================================================
// Offline / Cook-Time ".orrapak" Binary Archive Builder
//
// Validates acyclic UUID dependency graphs, bakes flat bottom-up transitive
// dependency slices, compresses payloads via Apple hardware LZFSE/LZ4, aligns
// every entry to pageAlignment (64 KiB / 256 KiB), and stamps hardware CRC32s.
// ============================================================================
class AssetBundleWriter {
	struct StagedAsset {
		Uuid uuid{};
		AssetKind kind = AssetKind::RawBlob;
		AssetCompression compression = AssetCompression::None;
		uint32_t userTag = 0;
		uint64_t uncompressedBytes = 0;
		uint32_t uncompressedCrc32 = 0;
		uint32_t storedCrc32 = 0;
		std::vector<uint8_t> storedPayload;
		std::vector<Uuid> directDeps;
	};

	uint32_t pageAlign = kOrraPakDefaultPageAlign;
	std::vector<StagedAsset> staged;
	core::FlatHashMap<Uuid, uint32_t, core::UuidHash> uuidToIndex;

public:
	struct WriteStats {
		uint32_t assetCount = 0;
		uint32_t depTableEntries = 0;
		uint64_t totalUncompressedBytes = 0;
		uint64_t totalStoredBytes = 0;
		uint64_t fileTotalBytes = 0;
	};

	explicit AssetBundleWriter( uint32_t pageAlignment = kOrraPakDefaultPageAlign )
		: pageAlign( pageAlignment ) {
		if ( !std::has_single_bit( pageAlign ) || pageAlign < 4096u )
			pageAlign = kOrraPakDefaultPageAlign;
	}

	uint32_t pageAlignment() const noexcept { return pageAlign; }
	size_t assetCount() const noexcept { return staged.size(); }

	// Add an asset blob with optional Apple hardware compression (LZFSE / LZ4)
	// and direct UUID dependencies. When `forceCompression == false` and the
	// encoded output does not shrink, stores uncompressed for zero-copy mount.
	fx::Result<fx::Unit, StreamError> addAsset( const Uuid& uuid, AssetKind kind,
												std::span<const uint8_t> payload,
												AssetCompression compression = AssetCompression::Lzfse,
												std::span<const Uuid> directDeps = {}, uint32_t userTag = 0,
												bool forceCompression = false ) {
		if ( !uuid )
			return fx::Result<fx::Unit, StreamError>::failure( StreamError::InvalidArgument );
		if ( uuidToIndex.contains( uuid ) )
			return fx::Result<fx::Unit, StreamError>::failure( StreamError::DuplicateAssetUuid );

		StagedAsset item{};
		item.uuid = uuid;
		item.kind = kind;
		item.userTag = userTag;
		item.uncompressedBytes = payload.size();
		item.uncompressedCrc32 = core::fastCrc32( payload );
		item.directDeps.assign( directDeps.begin(), directDeps.end() );

		if ( compression == AssetCompression::None || payload.empty() ) {
			item.compression = AssetCompression::None;
			item.storedPayload.assign( payload.begin(), payload.end() );
			item.storedCrc32 = item.uncompressedCrc32;
		} else {
			const compression_algorithm algo = detail::toAppleCompression( compression );
			const size_t scratchBytes = compression_encode_scratch_buffer_size( algo );
			void* scratch = scratchBytes ? detail::threadEncodeScratch( scratchBytes ).data() : nullptr;
			const size_t dstCap = payload.size() + std::max<size_t>( payload.size() / 8u, 4096u );
			std::vector<uint8_t> compressed( dstCap );
			const size_t encoded = compression_encode_buffer( compressed.data(), compressed.size(),
															  payload.data(), payload.size(), scratch, algo );
			if ( encoded == 0 ) {
				if ( forceCompression )
					return fx::Result<fx::Unit, StreamError>::failure( StreamError::CompressionFailed );
				item.compression = AssetCompression::None;
				item.storedPayload.assign( payload.begin(), payload.end() );
				item.storedCrc32 = item.uncompressedCrc32;
			} else if ( !forceCompression && encoded >= payload.size() ) {
				item.compression = AssetCompression::None;
				item.storedPayload.assign( payload.begin(), payload.end() );
				item.storedCrc32 = item.uncompressedCrc32;
			} else {
				compressed.resize( encoded );
				item.compression = compression;
				item.storedCrc32 = core::fastCrc32( compressed );
				item.storedPayload = std::move( compressed );
			}
		}

		const uint32_t idx = uint32_t( staged.size() );
		staged.push_back( std::move( item ) );
		uuidToIndex.insert_or_assign( uuid, idx );
		return fx::Result<fx::Unit, StreamError>::success( fx::Unit{} );
	}

	// Convenience helper for CoreFile blobs: extracts direct imports automatically
	// or merges caller-supplied file-level dependencies.
	fx::Result<fx::Unit, StreamError> addCoreFile( std::span<const uint8_t> coreBlob,
												   AssetCompression compression = AssetCompression::None,
												   std::span<const Uuid> fileDeps = {}, uint32_t userTag = 0 ) {
		core::CoreFileHeader hdr{};
		if ( !core::CoreStreamer::validateBlob( coreBlob, hdr ) )
			return fx::Result<fx::Unit, StreamError>::failure( StreamError::InvalidCoreFile );
		return addAsset( hdr.fileUuid, AssetKind::CoreFile, coreBlob, compression, fileDeps, userTag );
	}

	// Validate DAG, bake strict bottom-up transitive dependency slices, and write
	// the complete page-aligned .orrapak file to disk.
	fx::Result<WriteStats, StreamError> writeToFile( const std::string& path ) const {
		if ( path.empty() )
			return fx::Result<WriteStats, StreamError>::failure( StreamError::InvalidArgument );

		// 1. Validate acyclic DAG & bake bottom-up transitive closure per asset.
		//    Each asset's slice [depOffset .. depOffset + depCount) lists all
		//    transitive dependencies strictly leaf-first (excluding self).
		std::vector<PackEntry> toc( staged.size() );
		std::vector<Uuid> depTable;
		depTable.reserve( staged.size() * 2u );

		std::vector<uint8_t> globalState( staged.size(), 0u ); // 0=unvisited, 1=visiting, 2=done
		auto validateDfs = [&]( auto&& self, uint32_t idx ) -> StreamError {
			if ( globalState[idx] == 2u )
				return StreamError::Ok;
			if ( globalState[idx] == 1u )
				return StreamError::CyclicDependency;
			globalState[idx] = 1u;
			for ( const Uuid& dep : staged[idx].directDeps ) {
				const uint32_t* depIdx = uuidToIndex.findPtr( dep );
				if ( !depIdx )
					return StreamError::MissingDependency;
				const StreamError err = self( self, *depIdx );
				if ( err != StreamError::Ok )
					return err;
			}
			globalState[idx] = 2u;
			return StreamError::Ok;
		};
		for ( uint32_t i = 0; i < uint32_t( staged.size() ); ++i ) {
			const StreamError err = validateDfs( validateDfs, i );
			if ( err != StreamError::Ok )
				return fx::Result<WriteStats, StreamError>::failure( err );
		}

		std::vector<uint8_t> localVisited( staged.size(), 0u );
		std::vector<uint32_t> touched;
		touched.reserve( staged.size() );
		for ( uint32_t i = 0; i < uint32_t( staged.size() ); ++i ) {
			const uint32_t depStart = uint32_t( depTable.size() );
			touched.clear();
			auto collectDeps = [&]( auto&& self, uint32_t cur ) -> void {
				for ( const Uuid& dep : staged[cur].directDeps ) {
					const uint32_t depIdx = *uuidToIndex.findPtr( dep );
					if ( localVisited[depIdx] )
						continue;
					localVisited[depIdx] = 1u;
					touched.push_back( depIdx );
					self( self, depIdx );
					depTable.push_back( dep );
				}
			};
			collectDeps( collectDeps, i );
			for ( uint32_t t : touched )
				localVisited[t] = 0u;

			toc[i].uuid = staged[i].uuid;
			toc[i].storedBytes = staged[i].storedPayload.size();
			toc[i].uncompressedBytes = staged[i].uncompressedBytes;
			toc[i].uncompressedCrc32 = staged[i].uncompressedCrc32;
			toc[i].storedCrc32 = staged[i].storedCrc32;
			toc[i].depOffset = depStart;
			toc[i].depCount = uint32_t( depTable.size() ) - depStart;
			toc[i].compression = uint8_t( staged[i].compression );
			toc[i].kind = uint8_t( staged[i].kind );
			toc[i].flags = 0u;
			toc[i].userTag = staged[i].userTag;
		}

		// 2. Open output file and write page-aligned sections.
		detail::ScopedFd fd( ::open( path.c_str(), O_CREAT | O_TRUNC | O_WRONLY, 0644 ) );
		if ( !fd )
			return fx::Result<WriteStats, StreamError>::failure( StreamError::IoOpenFailed );

		// Reserve first aligned page [0 .. pageAlign) for OrraPakHeader.
		if ( !detail::writeZerosFd( fd.fd, pageAlign ) )
			return fx::Result<WriteStats, StreamError>::failure( StreamError::IoWriteFailed );

		uint64_t cursor = pageAlign;
		WriteStats stats{};
		stats.assetCount = uint32_t( staged.size() );
		stats.depTableEntries = uint32_t( depTable.size() );

		for ( size_t i = 0; i < staged.size(); ++i ) {
			const auto& src = staged[i];
			const uint64_t minReservation =
				( src.compression == AssetCompression::None )
					? std::max<uint64_t>( src.storedPayload.size(), src.uncompressedBytes )
					: uint64_t( src.storedPayload.size() );
			const uint64_t padded =
				( minReservation == 0 ) ? pageAlign : core::alignUp( minReservation, pageAlign );

			toc[i].dataOffset = cursor;
			toc[i].paddedDiskBytes = padded;

			if ( !src.storedPayload.empty() &&
				 !detail::writeAllFd( fd.fd, src.storedPayload.data(), src.storedPayload.size() ) ) {
				return fx::Result<WriteStats, StreamError>::failure( StreamError::IoWriteFailed );
			}
			const uint64_t padRemainder = padded - uint64_t( src.storedPayload.size() );
			if ( padRemainder > 0 && !detail::writeZerosFd( fd.fd, size_t( padRemainder ) ) )
				return fx::Result<WriteStats, StreamError>::failure( StreamError::IoWriteFailed );

			cursor += padded;
			stats.totalUncompressedBytes += src.uncompressedBytes;
			stats.totalStoredBytes += src.storedPayload.size();
		}

		// Write TOC and depTable at page-aligned tail.
		const uint64_t tocOffset = cursor;
		const uint64_t tocBytes = uint64_t( toc.size() ) * sizeof( PackEntry );
		if ( tocBytes > 0 && !detail::writeAllFd( fd.fd, toc.data(), size_t( tocBytes ) ) )
			return fx::Result<WriteStats, StreamError>::failure( StreamError::IoWriteFailed );
		cursor += tocBytes;

		const uint64_t depOffset = core::alignUp( cursor, 16u );
		if ( depOffset > cursor && !detail::writeZerosFd( fd.fd, size_t( depOffset - cursor ) ) )
			return fx::Result<WriteStats, StreamError>::failure( StreamError::IoWriteFailed );
		cursor = depOffset;

		const uint64_t depBytes = uint64_t( depTable.size() ) * sizeof( Uuid );
		if ( depBytes > 0 && !detail::writeAllFd( fd.fd, depTable.data(), size_t( depBytes ) ) )
			return fx::Result<WriteStats, StreamError>::failure( StreamError::IoWriteFailed );
		cursor += depBytes;

		uint32_t tocCrc = 0u;
		if ( tocBytes > 0 )
			tocCrc = core::fastCrc32Update( tocCrc, toc.data(), size_t( tocBytes ) );
		if ( depBytes > 0 )
			tocCrc = core::fastCrc32Update( tocCrc, depTable.data(), size_t( depBytes ) );

		OrraPakHeader hdr{};
		hdr.magic = kOrraPakMagic;
		hdr.version = kOrraPakVersion;
		hdr.pageAlignment = pageAlign;
		hdr.entryCount = uint32_t( toc.size() );
		hdr.depTableCount = uint32_t( depTable.size() );
		hdr.flags = 0u;
		hdr.tocOffset = tocOffset;
		hdr.tocByteSize = tocBytes;
		hdr.depTableOffset = depOffset;
		hdr.depTableByteSize = depBytes;
		hdr.fileTotalBytes = cursor;
		hdr.tocCrc32 = tocCrc;
		hdr.headerCrc32 = detail::computeHeaderCrc( hdr );

		if ( ::lseek( fd.fd, 0, SEEK_SET ) != 0 || !detail::writeAllFd( fd.fd, &hdr, sizeof( hdr ) ) )
			return fx::Result<WriteStats, StreamError>::failure( StreamError::IoWriteFailed );

		stats.fileTotalBytes = cursor;
		return fx::Result<WriteStats, StreamError>::success( stats );
	}
};

// ============================================================================
// Runtime ".orrapak" Zero-Copy Unified Memory Archive Reader
//
// Maps archive read-only via mmap(), validates header + TOC/depTable CRC32s,
// builds O(1) FlatHashMap<Uuid, PackEntry> once at mount, and exposes:
//   - O(1) zero-copy pre-baked transitive dependency spans
//   - Zero-copy mmap spans + madvise(MADV_WILLNEED) prefetching
//   - Zero-copy Metal newBufferWithBytesNoCopy: unified GPU buffers
//   - Zero-alloc Apple hardware LZFSE/LZ4 decompression into RelocatableHeap
//   - Zero-staging CoreFile in-place mounting with bottom-up dependency order
// ============================================================================
class AssetBundleReader {
	detail::ScopedFd fd;
	uint8_t* mappedBase = nullptr;
	size_t mappedBytes = 0;
	std::string filePath;
	OrraPakHeader header{};
	std::vector<PackEntry> entries;
	core::FlatHashMap<Uuid, uint32_t, core::UuidHash> indexByUuid;

	void releaseMapping() noexcept {
		if ( mappedBase && mappedBytes > 0 ) {
			::munmap( mappedBase, mappedBytes );
		}
		mappedBase = nullptr;
		mappedBytes = 0;
		fd.reset();
		filePath.clear();
		header = {};
		entries.clear();
		indexByUuid.clear();
	}

public:
	AssetBundleReader() = default;
	~AssetBundleReader() { releaseMapping(); }

	AssetBundleReader( const AssetBundleReader& ) = delete;
	AssetBundleReader& operator=( const AssetBundleReader& ) = delete;

	AssetBundleReader( AssetBundleReader&& other ) noexcept
		: fd( std::move( other.fd ) ), mappedBase( std::exchange( other.mappedBase, nullptr ) ),
		  mappedBytes( std::exchange( other.mappedBytes, 0 ) ), filePath( std::move( other.filePath ) ),
		  header( other.header ), entries( std::move( other.entries ) ),
		  indexByUuid( std::move( other.indexByUuid ) ) {
		other.header = {};
	}

	AssetBundleReader& operator=( AssetBundleReader&& other ) noexcept {
		if ( this != &other ) {
			releaseMapping();
			fd = std::move( other.fd );
			mappedBase = std::exchange( other.mappedBase, nullptr );
			mappedBytes = std::exchange( other.mappedBytes, 0 );
			filePath = std::move( other.filePath );
			header = other.header;
			entries = std::move( other.entries );
			indexByUuid = std::move( other.indexByUuid );
			other.header = {};
		}
		return *this;
	}

	fx::Result<fx::Unit, StreamError> open( const std::string& path, bool verifyAllEntries = false ) {
		releaseMapping();
		if ( path.empty() )
			return fx::Result<fx::Unit, StreamError>::failure( StreamError::InvalidArgument );

		detail::ScopedFd opened( ::open( path.c_str(), O_RDONLY ) );
		if ( !opened )
			return fx::Result<fx::Unit, StreamError>::failure( StreamError::IoOpenFailed );

		struct stat st{};
		if ( ::fstat( opened.fd, &st ) != 0 || st.st_size < off_t( sizeof( OrraPakHeader ) ) )
			return fx::Result<fx::Unit, StreamError>::failure( StreamError::TruncatedArchive );

		const size_t fileSize = size_t( st.st_size );
		void* mapPtr = ::mmap( nullptr, fileSize, PROT_READ, MAP_PRIVATE, opened.fd, 0 );
		if ( mapPtr == MAP_FAILED || mapPtr == nullptr )
			return fx::Result<fx::Unit, StreamError>::failure( StreamError::MmapFailed );

		auto* base = static_cast<uint8_t*>( mapPtr );
		OrraPakHeader hdr{};
		std::memcpy( &hdr, base, sizeof( hdr ) );

		auto failClose = [&]( StreamError err ) {
			::munmap( base, fileSize );
			return fx::Result<fx::Unit, StreamError>::failure( err );
		};

		if ( hdr.magic != kOrraPakMagic )
			return failClose( StreamError::InvalidMagic );
		if ( hdr.version != kOrraPakVersion )
			return failClose( StreamError::UnsupportedVersion );
		if ( !std::has_single_bit( hdr.pageAlignment ) || hdr.pageAlignment < 4096u )
			return failClose( StreamError::CorruptHeaderCrc );
		if ( detail::computeHeaderCrc( hdr ) != hdr.headerCrc32 )
			return failClose( StreamError::CorruptHeaderCrc );
		if ( hdr.fileTotalBytes != fileSize )
			return failClose( StreamError::TruncatedArchive );

		const uint64_t expectedTocBytes = uint64_t( hdr.entryCount ) * sizeof( PackEntry );
		const uint64_t expectedDepBytes = uint64_t( hdr.depTableCount ) * sizeof( Uuid );
		if ( hdr.tocByteSize != expectedTocBytes || hdr.depTableByteSize != expectedDepBytes )
			return failClose( StreamError::TruncatedArchive );
		if ( hdr.tocOffset > fileSize || hdr.tocByteSize > fileSize - hdr.tocOffset )
			return failClose( StreamError::TruncatedArchive );
		if ( hdr.depTableOffset > fileSize || hdr.depTableByteSize > fileSize - hdr.depTableOffset )
			return failClose( StreamError::TruncatedArchive );

		uint32_t tocCrc = 0u;
		if ( hdr.tocByteSize > 0 )
			tocCrc = core::fastCrc32Update( tocCrc, base + hdr.tocOffset, size_t( hdr.tocByteSize ) );
		if ( hdr.depTableByteSize > 0 ) {
			tocCrc = core::fastCrc32Update( tocCrc, base + hdr.depTableOffset, size_t( hdr.depTableByteSize ) );
		}
		if ( tocCrc != hdr.tocCrc32 )
			return failClose( StreamError::CorruptTocCrc );

		std::vector<PackEntry> parsedEntries( hdr.entryCount );
		if ( hdr.tocByteSize > 0 )
			std::memcpy( parsedEntries.data(), base + hdr.tocOffset, size_t( hdr.tocByteSize ) );

		core::FlatHashMap<Uuid, uint32_t, core::UuidHash> map( std::max<size_t>( hdr.entryCount * 2u, 16u ) );
		for ( uint32_t i = 0; i < hdr.entryCount; ++i ) {
			const PackEntry& e = parsedEntries[i];
			if ( !e.uuid || e.compression > uint8_t( AssetCompression::Lzfse ) )
				return failClose( StreamError::CorruptTocCrc );
			if ( e.dataOffset > fileSize || e.storedBytes > fileSize - e.dataOffset ||
				 e.paddedDiskBytes < e.storedBytes || e.paddedDiskBytes > fileSize - e.dataOffset ) {
				return failClose( StreamError::TruncatedArchive );
			}
			if ( AssetCompression( e.compression ) == AssetCompression::None ) {
				if ( e.uncompressedBytes != e.storedBytes )
					return failClose( StreamError::TruncatedArchive );
			} else if ( e.uncompressedBytes > 0u && e.storedBytes == 0u ) {
				return failClose( StreamError::TruncatedArchive );
			}
			if ( e.depOffset > hdr.depTableCount || e.depCount > hdr.depTableCount - e.depOffset )
				return failClose( StreamError::TruncatedArchive );
			if ( map.contains( e.uuid ) )
				return failClose( StreamError::DuplicateAssetUuid );
			map.insert_or_assign( e.uuid, i );

			if ( verifyAllEntries ) {
				const uint32_t actualStoredCrc =
					core::fastCrc32Update( 0u, base + e.dataOffset, size_t( e.storedBytes ) );
				if ( actualStoredCrc != e.storedCrc32 )
					return failClose( StreamError::CorruptEntryCrc );
			}
		}

		fd = std::move( opened );
		mappedBase = base;
		mappedBytes = fileSize;
		filePath = path;
		header = hdr;
		entries = std::move( parsedEntries );
		indexByUuid = std::move( map );
		return fx::Result<fx::Unit, StreamError>::success( fx::Unit{} );
	}

	bool isOpen() const noexcept { return mappedBase != nullptr; }
	const std::string& path() const noexcept { return filePath; }
	const OrraPakHeader& archiveHeader() const noexcept { return header; }
	size_t fileSizeBytes() const noexcept { return mappedBytes; }
	size_t entryCount() const noexcept { return entries.size(); }
	std::span<const PackEntry> allEntries() const noexcept { return entries; }

	const PackEntry* findEntry( const Uuid& uuid ) const noexcept {
		const uint32_t* idx = indexByUuid.findPtr( uuid );
		return idx ? &entries[*idx] : nullptr;
	}

	bool contains( const Uuid& uuid ) const noexcept { return findEntry( uuid ) != nullptr; }

	// O(1) zero-copy, zero-allocation span of pre-baked strict bottom-up
	// transitive dependencies for `uuid` directly inside the mmap'd depTable.
	std::span<const Uuid> transitiveDeps( const Uuid& uuid ) const noexcept {
		const PackEntry* e = findEntry( uuid );
		if ( !e || e->depCount == 0 || !mappedBase )
			return {};
		const auto* table = reinterpret_cast<const Uuid*>( mappedBase + header.depTableOffset );
		return std::span<const Uuid>( table + e->depOffset, e->depCount );
	}

	// Non-blocking OS page-cache prefetch hint (madvise MADV_WILLNEED) on a
	// page-aligned entry span before background decode or GPU mount.
	bool prefetch( const Uuid& uuid ) const noexcept {
		const PackEntry* e = findEntry( uuid );
		if ( !e || !mappedBase || e->paddedDiskBytes == 0 )
			return false;
		const size_t vmPage = detail::hostVmPageSize();
		const size_t start = size_t( e->dataOffset ) & ~( vmPage - 1u );
		const size_t end =
			std::min( mappedBytes, core::alignUp( size_t( e->dataOffset + e->storedBytes ), vmPage ) );
		if ( end <= start )
			return false;
		return ::madvise( mappedBase + start, end - start, MADV_WILLNEED ) == 0;
	}

	// Zero-copy read-only mmap view for uncompressed entries (zero malloc, zero memcpy).
	fx::Result<std::span<const uint8_t>, StreamError> viewUncompressed( const Uuid& uuid,
																		bool verifyCrc = true ) const noexcept {
		const PackEntry* e = findEntry( uuid );
		if ( !e )
			return fx::Result<std::span<const uint8_t>, StreamError>::failure( StreamError::AssetNotFound );
		if ( AssetCompression( e->compression ) != AssetCompression::None )
			return fx::Result<std::span<const uint8_t>, StreamError>::failure( StreamError::InvalidArgument );
		if ( mappedBase == nullptr || e->dataOffset > mappedBytes || e->uncompressedBytes != e->storedBytes ||
			 e->uncompressedBytes > mappedBytes - e->dataOffset ) {
			return fx::Result<std::span<const uint8_t>, StreamError>::failure( StreamError::TruncatedArchive );
		}
		const std::span<const uint8_t> view( mappedBase + e->dataOffset, size_t( e->uncompressedBytes ) );
		if ( verifyCrc && core::fastCrc32( view ) != e->uncompressedCrc32 )
			return fx::Result<std::span<const uint8_t>, StreamError>::failure( StreamError::CorruptEntryCrc );
		return fx::Result<std::span<const uint8_t>, StreamError>::success( view );
	}

	// Direct decode / copy into a caller-supplied buffer (e.g., RelocatableHeap
	// block, Arena slice, or shared MTLBuffer) with zero heap churn.
	fx::Result<size_t, StreamError> readIntoBuffer( const Uuid& uuid, std::span<uint8_t> dst,
													bool verifyCrc = true ) const {
		const PackEntry* e = findEntry( uuid );
		if ( !e )
			return fx::Result<size_t, StreamError>::failure( StreamError::AssetNotFound );
		if ( mappedBase == nullptr || e->dataOffset > mappedBytes ||
			 e->storedBytes > mappedBytes - e->dataOffset ) {
			return fx::Result<size_t, StreamError>::failure( StreamError::TruncatedArchive );
		}
		const auto comp = AssetCompression( e->compression );
		if ( comp == AssetCompression::None && ( e->uncompressedBytes != e->storedBytes ||
												 e->uncompressedBytes > mappedBytes - e->dataOffset ) ) {
			return fx::Result<size_t, StreamError>::failure( StreamError::TruncatedArchive );
		}
		if ( dst.size() < e->uncompressedBytes )
			return fx::Result<size_t, StreamError>::failure( StreamError::OutOfMemory );

		const uint8_t* src = mappedBase + e->dataOffset;
		if ( e->uncompressedBytes == 0 )
			return fx::Result<size_t, StreamError>::success( 0u );

		if ( comp == AssetCompression::None ) {
			std::memcpy( dst.data(), src, size_t( e->uncompressedBytes ) );
			if ( verifyCrc ) {
				const uint32_t outCrc = core::fastCrc32Update( 0u, dst.data(), size_t( e->uncompressedBytes ) );
				if ( outCrc != e->storedCrc32 || outCrc != e->uncompressedCrc32 )
					return fx::Result<size_t, StreamError>::failure( StreamError::CorruptEntryCrc );
			}
			return fx::Result<size_t, StreamError>::success( size_t( e->uncompressedBytes ) );
		}

		if ( verifyCrc ) {
			const uint32_t storedCrc = core::fastCrc32Update( 0u, src, size_t( e->storedBytes ) );
			if ( storedCrc != e->storedCrc32 )
				return fx::Result<size_t, StreamError>::failure( StreamError::CorruptEntryCrc );
		}

		const compression_algorithm algo = detail::toAppleCompression( comp );
		const size_t scratchBytes = compression_decode_scratch_buffer_size( algo );
		void* scratch = scratchBytes ? detail::threadDecodeScratch( scratchBytes ).data() : nullptr;
		const size_t decoded = compression_decode_buffer( dst.data(), size_t( e->uncompressedBytes ), src,
														  size_t( e->storedBytes ), scratch, algo );
		if ( decoded != e->uncompressedBytes )
			return fx::Result<size_t, StreamError>::failure( StreamError::DecompressionFailed );
		if ( verifyCrc ) {
			const uint32_t outCrc = core::fastCrc32Update( 0u, dst.data(), decoded );
			if ( outCrc != e->uncompressedCrc32 )
				return fx::Result<size_t, StreamError>::failure( StreamError::CorruptEntryCrc );
		}
		return fx::Result<size_t, StreamError>::success( decoded );
	}

	// Direct pread() into RelocatableHeap (bypasses mmap page fault overhead when
	// streaming cold sequential blobs into a managed arena).
	fx::Result<core::RelocatableHandle, StreamError> readIntoRelocatableHeap( const Uuid& uuid,
																			  core::RelocatableHeap& heap,
																			  uint32_t alignment = 64,
																			  bool verifyCrc = true ) const {
		const PackEntry* e = findEntry( uuid );
		if ( !e )
			return fx::Result<core::RelocatableHandle, StreamError>::failure( StreamError::AssetNotFound );
		const size_t allocBytes = std::max<size_t>( size_t( e->uncompressedBytes ), 16u );
		const core::RelocatableHandle handle = heap.allocate( allocBytes, alignment );
		if ( !handle )
			return fx::Result<core::RelocatableHandle, StreamError>::failure( StreamError::OutOfMemory );
		auto* dst = static_cast<uint8_t*>( heap.resolve( handle ) );
		if ( !dst ) {
			heap.free( handle );
			return fx::Result<core::RelocatableHandle, StreamError>::failure( StreamError::OutOfMemory );
		}

		if ( AssetCompression( e->compression ) == AssetCompression::None && e->uncompressedBytes > 0 ) {
			if ( !detail::preadAllFd( fd.fd, dst, size_t( e->uncompressedBytes ), e->dataOffset ) ) {
				heap.free( handle );
				return fx::Result<core::RelocatableHandle, StreamError>::failure( StreamError::IoReadFailed );
			}
			if ( verifyCrc &&
				 core::fastCrc32Update( 0u, dst, size_t( e->uncompressedBytes ) ) != e->uncompressedCrc32 ) {
				heap.free( handle );
				return fx::Result<core::RelocatableHandle, StreamError>::failure(
					StreamError::CorruptEntryCrc );
			}
			return fx::Result<core::RelocatableHandle, StreamError>::success( handle );
		}

		auto decoded =
			readIntoBuffer( uuid, std::span<uint8_t>( dst, size_t( e->uncompressedBytes ) ), verifyCrc );
		if ( !decoded ) {
			heap.free( handle );
			return fx::Result<core::RelocatableHandle, StreamError>::failure( decoded.error() );
		}
		return fx::Result<core::RelocatableHandle, StreamError>::success( handle );
	}

	// Mount a single CoreFile asset directly into CoreStreamer:
	//   - Uncompressed: ZERO staging copy + SINGLE-PASS 4-way ARM64 dual-CRC
	//     verifying both PackEntry::uncompressedCrc32 and CoreFileHeader::crc32!
	//   - Compressed: hardware LZFSE/LZ4 decode straight into pre-reserved scratchArena (0 mallocs!)
	fx::Result<core::RelocatableHandle, StreamError> mountCoreFileInPlace( const Uuid& uuid,
																		   core::CoreStreamer& streamer,
																		   core::Arena& scratchArena,
																		   bool verifyCrc = true ) const {
		const PackEntry* e = findEntry( uuid );
		if ( !e )
			return fx::Result<core::RelocatableHandle, StreamError>::failure( StreamError::AssetNotFound );

		std::span<const uint8_t> coreBytes;
		bool checkRawInStreamer = false;
		core::ArenaScope scope( scratchArena );
		if ( AssetCompression( e->compression ) == AssetCompression::None ) {
			coreBytes = std::span<const uint8_t>( mappedBase + e->dataOffset, size_t( e->uncompressedBytes ) );
			checkRawInStreamer = verifyCrc;
		} else {
			const size_t alignedUsed = core::alignUp( scratchArena.used(), 64u );
			if ( alignedUsed > scratchArena.capacity() ||
				 e->uncompressedBytes > scratchArena.capacity() - alignedUsed ) {
				return fx::Result<core::RelocatableHandle, StreamError>::failure( StreamError::OutOfMemory );
			}
			auto* dst = static_cast<uint8_t*>( scratchArena.allocate( size_t( e->uncompressedBytes ), 64u ) );
			auto decoded =
				readIntoBuffer( uuid, std::span<uint8_t>( dst, size_t( e->uncompressedBytes ) ), verifyCrc );
			if ( !decoded )
				return fx::Result<core::RelocatableHandle, StreamError>::failure( decoded.error() );
			coreBytes = std::span<const uint8_t>( dst, decoded.value() );
		}

		try {
			const core::RelocatableHandle h =
				streamer.mountInPlaceVerified( coreBytes, e->uncompressedCrc32, checkRawInStreamer );
			return fx::Result<core::RelocatableHandle, StreamError>::success( h );
		} catch ( const std::bad_alloc& ) {
			return fx::Result<core::RelocatableHandle, StreamError>::failure( StreamError::OutOfMemory );
		} catch ( const std::invalid_argument& ) {
			return fx::Result<core::RelocatableHandle, StreamError>::failure(
				checkRawInStreamer ? StreamError::CorruptEntryCrc : StreamError::InvalidCoreFile );
		} catch ( const std::logic_error& ) {
			return fx::Result<core::RelocatableHandle, StreamError>::failure( StreamError::DuplicateAssetUuid );
		} catch ( const std::runtime_error& ) {
			return fx::Result<core::RelocatableHandle, StreamError>::failure( StreamError::MissingDependency );
		}
	}

	// Single-slab adaptive parallel batch mount for a bottom-up ordered list of CoreFile UUIDs.
	// Uncompressed entries validate + copy + patch vtables in ONE fused pass into ONE single
	// RelocatableHeap slab; compressed entries decode in parallel first.
	fx::Result<uint32_t, StreamError>
	mountCoreFileBatchParallel( std::span<const Uuid> orderedUuids, core::CoreStreamer& streamer,
								std::vector<core::RelocatableHandle>& outHandles,
								bool verifyCrc = true ) const {
		const size_t n = orderedUuids.size();
		outHandles.clear();
		if ( n == 0u )
			return fx::Result<uint32_t, StreamError>::success( 0u );

		static thread_local std::vector<const PackEntry*> entryPtrs;
		static thread_local std::vector<std::span<const uint8_t>> blobs;
		static thread_local std::vector<uint32_t> expectedCrcs;
		entryPtrs.resize( n );
		blobs.resize( n );
		expectedCrcs.resize( n );

		size_t totalCompressedOutBytes = 0u;
		for ( size_t i = 0u; i < n; ++i ) {
			const PackEntry* e = findEntry( orderedUuids[i] );
			if ( !e )
				return fx::Result<uint32_t, StreamError>::failure( StreamError::AssetNotFound );
			entryPtrs[i] = e;
			expectedCrcs[i] = e->uncompressedCrc32;
			if ( AssetCompression( e->compression ) != AssetCompression::None )
				totalCompressedOutBytes += core::alignUp( size_t( e->uncompressedBytes ), 64u );
		}

		std::vector<uint8_t> decodedStorage;
		std::vector<size_t> decodedOffsets;
		if ( totalCompressedOutBytes > 0u ) {
			decodedStorage.resize( totalCompressedOutBytes );
			decodedOffsets.assign( n, 0u );
			size_t cur = 0u;
			for ( size_t i = 0u; i < n; ++i ) {
				if ( AssetCompression( entryPtrs[i]->compression ) != AssetCompression::None ) {
					decodedOffsets[i] = cur;
					cur += core::alignUp( size_t( entryPtrs[i]->uncompressedBytes ), 64u );
				}
			}
			std::atomic<uint8_t> decodeErr{ 0u };
			core::allCoreTeam().parallelForDeterministic( n, [&]( size_t i ) {
				const PackEntry* e = entryPtrs[i];
				if ( AssetCompression( e->compression ) == AssetCompression::None )
					return;
				const auto comp = AssetCompression( e->compression );
				const uint8_t* src = mappedBase + e->dataOffset;
				uint8_t* dst = decodedStorage.data() + decodedOffsets[i];
				if ( verifyCrc &&
					 core::fastCrc32Update( 0u, src, size_t( e->storedBytes ) ) != e->storedCrc32 ) {
					decodeErr.store( uint8_t( StreamError::CorruptEntryCrc ), std::memory_order_relaxed );
					return;
				}
				const compression_algorithm algo = detail::toAppleCompression( comp );
				const size_t scratchBytes = compression_decode_scratch_buffer_size( algo );
				void* scratch = scratchBytes ? detail::threadDecodeScratch( scratchBytes ).data() : nullptr;
				const size_t got = compression_decode_buffer( dst, size_t( e->uncompressedBytes ), src,
															  size_t( e->storedBytes ), scratch, algo );
				if ( got != e->uncompressedBytes )
					decodeErr.store( uint8_t( StreamError::DecompressionFailed ), std::memory_order_relaxed );
			} );
			const uint8_t errCode = decodeErr.load( std::memory_order_acquire );
			if ( errCode != 0u )
				return fx::Result<uint32_t, StreamError>::failure( StreamError( errCode ) );
		}

		for ( size_t i = 0u; i < n; ++i ) {
			const PackEntry* e = entryPtrs[i];
			if ( AssetCompression( e->compression ) == AssetCompression::None ) {
				blobs[i] =
					std::span<const uint8_t>( mappedBase + e->dataOffset, size_t( e->uncompressedBytes ) );
			} else {
				blobs[i] = std::span<const uint8_t>( decodedStorage.data() + decodedOffsets[i],
													 size_t( e->uncompressedBytes ) );
			}
		}

		try {
			streamer.mountBatchParallel( blobs, expectedCrcs, verifyCrc, outHandles );
			return fx::Result<uint32_t, StreamError>::success( uint32_t( n ) );
		} catch ( const std::bad_alloc& ) {
			return fx::Result<uint32_t, StreamError>::failure( StreamError::OutOfMemory );
		} catch ( const std::invalid_argument& ) {
			return fx::Result<uint32_t, StreamError>::failure( verifyCrc ? StreamError::CorruptEntryCrc
																		 : StreamError::InvalidCoreFile );
		} catch ( const std::logic_error& ) {
			return fx::Result<uint32_t, StreamError>::failure( StreamError::DuplicateAssetUuid );
		} catch ( const std::runtime_error& ) {
			return fx::Result<uint32_t, StreamError>::failure( StreamError::MissingDependency );
		}
	}

	// True Decima Zero-Copy MAP_PRIVATE CoW Batch Mount directly over mapped .orrapak pages:
	//   - ONE single mmap(PROT_READ|PROT_WRITE, MAP_PRIVATE) covering the entire batch!
	//   - ZERO memcpy, ZERO RelocatableHeap bytes consumed, untouched pages stay shared clean RAM!
	//   - Owned by CoreStreamer and cleanly unmapped via ::munmap when all files unmount.
	fx::Result<uint32_t, StreamError> mountMappedBatchZeroCopy( std::span<const Uuid> orderedUuids,
																core::CoreStreamer& streamer,
																bool verifyCrc = true ) const {
		const size_t n = orderedUuids.size();
		if ( n == 0u )
			return fx::Result<uint32_t, StreamError>::success( 0u );
		if ( !isOpen() || !fd )
			return fx::Result<uint32_t, StreamError>::failure( StreamError::IoOpenFailed );

		static thread_local std::vector<const PackEntry*> entryPtrs;
		static thread_local std::vector<std::span<uint8_t>> mappedSlices;
		static thread_local std::vector<uint32_t> expectedCrcs;
		entryPtrs.resize( n );
		mappedSlices.resize( n );
		expectedCrcs.resize( n );

		uint64_t minOff = std::numeric_limits<uint64_t>::max();
		uint64_t maxEnd = 0u;
		for ( size_t i = 0u; i < n; ++i ) {
			const PackEntry* e = findEntry( orderedUuids[i] );
			if ( !e )
				return fx::Result<uint32_t, StreamError>::failure( StreamError::AssetNotFound );
			if ( AssetCompression( e->compression ) != AssetCompression::None )
				return fx::Result<uint32_t, StreamError>::failure( StreamError::InvalidArgument );
			entryPtrs[i] = e;
			expectedCrcs[i] = e->uncompressedCrc32;
			minOff = std::min<uint64_t>( minOff, e->dataOffset );
			maxEnd = std::max<uint64_t>( maxEnd, e->dataOffset + e->uncompressedBytes );
		}

		const size_t vmPage = detail::hostVmPageSize();
		const uint64_t mapStart = minOff & ~( uint64_t( vmPage ) - 1ull );
		const uint64_t mapEnd =
			std::min<uint64_t>( uint64_t( mappedBytes ), core::alignUp( size_t( maxEnd ), vmPage ) );
		if ( mapEnd <= mapStart )
			return fx::Result<uint32_t, StreamError>::failure( StreamError::TruncatedArchive );
		const size_t mapLen = size_t( mapEnd - mapStart );

		void* cowMap = ::mmap( nullptr, mapLen, PROT_READ | PROT_WRITE, MAP_PRIVATE, fd.fd, off_t( mapStart ) );
		if ( cowMap == MAP_FAILED || cowMap == nullptr )
			return fx::Result<uint32_t, StreamError>::failure( StreamError::MmapFailed );
		(void)::madvise( cowMap, mapLen, MADV_WILLNEED );

		auto* base = static_cast<uint8_t*>( cowMap );
		for ( size_t i = 0u; i < n; ++i ) {
			const PackEntry* e = entryPtrs[i];
			mappedSlices[i] =
				std::span<uint8_t>( base + size_t( e->dataOffset - mapStart ), size_t( e->uncompressedBytes ) );
		}

		try {
			streamer.mountMappedBatchZeroCopy( mappedSlices, expectedCrcs, verifyCrc, cowMap, mapLen, true,
											   false );
			return fx::Result<uint32_t, StreamError>::success( uint32_t( n ) );
		} catch ( const std::bad_alloc& ) {
			return fx::Result<uint32_t, StreamError>::failure( StreamError::OutOfMemory );
		} catch ( const std::invalid_argument& ) {
			return fx::Result<uint32_t, StreamError>::failure( verifyCrc ? StreamError::CorruptEntryCrc
																		 : StreamError::InvalidCoreFile );
		} catch ( const std::logic_error& ) {
			return fx::Result<uint32_t, StreamError>::failure( StreamError::DuplicateAssetUuid );
		} catch ( const std::runtime_error& ) {
			return fx::Result<uint32_t, StreamError>::failure( StreamError::MissingDependency );
		}
	}

	// Zero-Copy Read-Only Direct Batch Mount for POD / OffsetPtr CoreFiles (0 vtables, 0 imports):
	//   - Mounts directly over this reader's existing PROT_READ mmap — ZERO mmap syscall, ZERO CoW faults,
	//     ZERO memcpy, ZERO RelocatableHeap bytes! (Caller keeps AssetBundleReader alive while mounted.)
	fx::Result<uint32_t, StreamError> mountReadOnlyMappedBatchZeroCopy( std::span<const Uuid> orderedUuids,
																		core::CoreStreamer& streamer,
																		bool verifyCrc = true ) const {
		const size_t n = orderedUuids.size();
		if ( n == 0u )
			return fx::Result<uint32_t, StreamError>::success( 0u );
		if ( !isOpen() )
			return fx::Result<uint32_t, StreamError>::failure( StreamError::IoOpenFailed );

		static thread_local std::vector<std::span<uint8_t>> mappedSlices;
		static thread_local std::vector<uint32_t> expectedCrcs;
		mappedSlices.resize( n );
		expectedCrcs.resize( n );

		for ( size_t i = 0u; i < n; ++i ) {
			const PackEntry* e = findEntry( orderedUuids[i] );
			if ( !e )
				return fx::Result<uint32_t, StreamError>::failure( StreamError::AssetNotFound );
			if ( AssetCompression( e->compression ) != AssetCompression::None )
				return fx::Result<uint32_t, StreamError>::failure( StreamError::InvalidArgument );
			expectedCrcs[i] = e->uncompressedCrc32;
			mappedSlices[i] = std::span<uint8_t>( mappedBase + e->dataOffset, size_t( e->uncompressedBytes ) );
		}

		try {
			streamer.mountMappedBatchZeroCopy( mappedSlices, expectedCrcs, verifyCrc, mappedBase, 0u, false,
											   true );
			return fx::Result<uint32_t, StreamError>::success( uint32_t( n ) );
		} catch ( const std::bad_alloc& ) {
			return fx::Result<uint32_t, StreamError>::failure( StreamError::OutOfMemory );
		} catch ( const std::invalid_argument& ) {
			return fx::Result<uint32_t, StreamError>::failure( verifyCrc ? StreamError::CorruptEntryCrc
																		 : StreamError::InvalidCoreFile );
		} catch ( const std::logic_error& ) {
			return fx::Result<uint32_t, StreamError>::failure( StreamError::DuplicateAssetUuid );
		} catch ( const std::runtime_error& ) {
			return fx::Result<uint32_t, StreamError>::failure( StreamError::MissingDependency );
		}
	}

	// Single-file Decima Zero-Copy MAP_PRIVATE CoW CoreFile Mount (0 memcpy, 0 RelocatableHeap bytes!).
	fx::Result<fx::Unit, StreamError>
	mountMappedCoreFileZeroCopy( const Uuid& uuid, core::CoreStreamer& streamer, bool verifyCrc = true ) const {
		const Uuid single[1] = { uuid };
		auto res = mountMappedBatchZeroCopy( single, streamer, verifyCrc );
		if ( !res )
			return fx::Result<fx::Unit, StreamError>::failure( res.error() );
		return fx::Result<fx::Unit, StreamError>::success( fx::Unit{} );
	}

	// Stream an entire CoreFile asset + its pre-baked transitive dependency DAG
	// in strict bottom-up leaf-first order with zero runtime graph traversal.
	template <class AlreadyMountedPred, class OnMountedFn>
	fx::Result<uint32_t, StreamError>
	mountCoreFileGraphBottomUp( const Uuid& rootUuid, core::CoreStreamer& streamer, core::Arena& scratchArena,
								AlreadyMountedPred&& isAlreadyMounted, OnMountedFn&& onMounted,
								bool verifyCrc = true ) const {
		const PackEntry* rootEntry = findEntry( rootUuid );
		if ( !rootEntry )
			return fx::Result<uint32_t, StreamError>::failure( StreamError::AssetNotFound );

		uint32_t newlyMounted = 0u;
		const auto deps = transitiveDeps( rootUuid );
		for ( const Uuid& depUuid : deps ) {
			if ( isAlreadyMounted( depUuid ) )
				continue;
			auto mounted = mountCoreFileInPlace( depUuid, streamer, scratchArena, verifyCrc );
			if ( !mounted )
				return fx::Result<uint32_t, StreamError>::failure( mounted.error() );
			onMounted( depUuid, mounted.value() );
			++newlyMounted;
		}
		if ( !isAlreadyMounted( rootUuid ) ) {
			auto mounted = mountCoreFileInPlace( rootUuid, streamer, scratchArena, verifyCrc );
			if ( !mounted )
				return fx::Result<uint32_t, StreamError>::failure( mounted.error() );
			onMounted( rootUuid, mounted.value() );
			++newlyMounted;
		}
		return fx::Result<uint32_t, StreamError>::success( newlyMounted );
	}

#ifdef __OBJC__
	// Zero-copy Apple Silicon Unified Memory Metal buffer mount:
	//   - Uncompressed 64 KiB page-aligned entry: creates an independent
	//     MAP_PRIVATE mmap slice wrapped with newBufferWithBytesNoCopy: and a
	//     munmap() deallocator — ZERO malloc, ZERO CPU copy, lifetime-safe even
	//     if AssetBundleReader closes!
	//   - Compressed entry: allocates a Shared MTLBuffer and decodes LZFSE/LZ4
	//     directly into buffer.contents with zero intermediate staging buffer!
	fx::Result<id<MTLBuffer>, StreamError> mountUnifiedMetalBuffer( id<MTLDevice> device, const Uuid& uuid,
																	bool verifyCrc = true ) const {
		if ( device == nil )
			return fx::Result<id<MTLBuffer>, StreamError>::failure( StreamError::MetalDeviceUnavailable );
		const PackEntry* e = findEntry( uuid );
		if ( !e )
			return fx::Result<id<MTLBuffer>, StreamError>::failure( StreamError::AssetNotFound );

		const size_t logicalBytes = size_t( e->uncompressedBytes );
		if ( logicalBytes == 0 ) {
			id<MTLBuffer> emptyBuf = [device newBufferWithLength:16 options:MTLResourceStorageModeShared];
			if ( emptyBuf == nil )
				return fx::Result<id<MTLBuffer>, StreamError>::failure( StreamError::OutOfMemory );
			return fx::Result<id<MTLBuffer>, StreamError>::success( emptyBuf );
		}

		if ( AssetCompression( e->compression ) == AssetCompression::None ) {
			auto view = viewUncompressed( uuid, verifyCrc );
			if ( !view )
				return fx::Result<id<MTLBuffer>, StreamError>::failure( view.error() );

			const size_t vmPage = detail::hostVmPageSize();
			const size_t alignedLen = core::alignUp( logicalBytes, vmPage );
			if ( ( e->dataOffset % vmPage ) == 0 && alignedLen <= e->paddedDiskBytes ) {
				// MAP_PRIVATE + PROT_READ|PROT_WRITE on O_RDONLY fd shares kernel
				// page-cache pages zero-copy (copy-on-write only if mutated) and
				// satisfies Metal unified-memory buffer page table requirements.
				void* slice = ::mmap( nullptr, alignedLen, PROT_READ | PROT_WRITE, MAP_PRIVATE, fd.fd,
									  off_t( e->dataOffset ) );
				if ( slice == MAP_FAILED || slice == nullptr ) {
					slice =
						::mmap( nullptr, alignedLen, PROT_READ, MAP_PRIVATE, fd.fd, off_t( e->dataOffset ) );
				}
				if ( slice != MAP_FAILED && slice != nullptr ) {
					id<MTLBuffer> noCopyBuf = [device newBufferWithBytesNoCopy:slice
																		length:alignedLen
																	   options:MTLResourceStorageModeShared
																   deallocator:^( void* ptr, NSUInteger len ) {
																	 ::munmap( ptr, len );
																   }];
					if ( noCopyBuf != nil )
						return fx::Result<id<MTLBuffer>, StreamError>::success( noCopyBuf );
					::munmap( slice, alignedLen );
				}
			}
			// Fallback if entry alignment predates vm_page_size (should never happen with >= 64 KiB pageAlign).
			id<MTLBuffer> sharedBuf = [device newBufferWithBytes:view.value().data()
														  length:logicalBytes
														 options:MTLResourceStorageModeShared];
			if ( sharedBuf == nil )
				return fx::Result<id<MTLBuffer>, StreamError>::failure( StreamError::OutOfMemory );
			return fx::Result<id<MTLBuffer>, StreamError>::success( sharedBuf );
		}

		// Compressed asset: decode directly into unified Shared MTLBuffer.
		const size_t allocLen = core::alignUp( logicalBytes, 16u );
		id<MTLBuffer> sharedBuf = [device newBufferWithLength:allocLen options:MTLResourceStorageModeShared];
		if ( sharedBuf == nil )
			return fx::Result<id<MTLBuffer>, StreamError>::failure( StreamError::OutOfMemory );
		auto decoded = readIntoBuffer(
			uuid, std::span<uint8_t>( static_cast<uint8_t*>( sharedBuf.contents ), logicalBytes ), verifyCrc );
		if ( !decoded )
			return fx::Result<id<MTLBuffer>, StreamError>::failure( decoded.error() );
		return fx::Result<id<MTLBuffer>, StreamError>::success( sharedBuf );
	}

	// Open a native Metal 3+ MTLIOFileHandle for direct NVMe -> GPU DMA of
	// uncompressed page-aligned entries inside this .orrapak archive.
	fx::Result<id<MTLIOFileHandle>, StreamError> makeMetalIoFileHandle( id<MTLDevice> device ) const {
		if ( device == nil )
			return fx::Result<id<MTLIOFileHandle>, StreamError>::failure( StreamError::MetalDeviceUnavailable );
		if ( !isOpen() )
			return fx::Result<id<MTLIOFileHandle>, StreamError>::failure( StreamError::IoOpenFailed );
		if ( @available( macOS 14.0, * ) ) {
			NSURL* url = [NSURL fileURLWithPath:[NSString stringWithUTF8String:filePath.c_str()]];
			NSError* err = nil;
			id<MTLIOFileHandle> handle = [device newIOFileHandleWithURL:url error:&err];
			if ( handle == nil )
				return fx::Result<id<MTLIOFileHandle>, StreamError>::failure( StreamError::MetalIoFailed );
			return fx::Result<id<MTLIOFileHandle>, StreamError>::success( handle );
		}
		return fx::Result<id<MTLIOFileHandle>, StreamError>::failure( StreamError::UnsupportedPlatform );
	}
#endif
};

} // namespace engine::streaming
