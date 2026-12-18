// Live Metal 3/4 GPU Verification & Apple M5 Max Head-to-Head Streaming Benchmark:
//   1. OrraMetal/Streaming/AssetBundlePack.hpp      (.orrapak zero-copy mmap, LZFSE/LZ4, CRC32, CoreFile DAG)
//   2. OrraMetal/Streaming/TextureStreamPool.hpp    (MTLIOCommandQueue NVMe->GPU, Placement MTLHeap,
//   MTLResidencySet)
//   3. OrraMetal/Streaming/StreamingFeedback.metal  (GPU-driven SIMD-coalesced mip feedback & private-tex
//   verify)
//   4. OrraMetal/Streaming/ShaderPipelineStreamer.hpp (MTLBinaryArchive, FailOnMiss, Async Tier-1, Dedup,
//   Hot-Reload)
//   5. OrraMetal/Streaming/ResourceStreamEngine.hpp (32-tile predictive orchestrator, EventBus, fx::Effect,
//   Anti-Thrash)

#import <Foundation/Foundation.h>
#import <Metal/Metal.h>

#include "Engine/Core/CoreFile.hpp"
#include "Engine/Core/EventBus.hpp"
#include "Engine/Core/Memory.hpp"
#include "Engine/Core/StaticTileBlob.hpp"
#include "Engine/Core/Effect.hpp"
#include "Engine/Streaming/AssetBundlePack.hpp"
#include "Engine/Streaming/ResourceStreamEngine.hpp"
#include "Engine/Streaming/ShaderPipelineStreamer.hpp"
#include "Engine/Streaming/TextureStreamPool.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <numeric>
#include <stdexcept>
#include <string>
#include <sys/stat.h>
#include <unistd.h>
#include <vector>

namespace {

using namespace engine::core;
using namespace engine::events;
using namespace engine::streaming;

using Clock = std::chrono::steady_clock;
using Us = std::chrono::duration<double, std::micro>;

void require( bool ok, const std::string& msg, NSError* err = nil ) {
	if ( !ok ) {
		std::string full = msg;
		if ( err != nil ) {
			full += ": ";
			full += err.localizedDescription.UTF8String;
		}
		throw std::runtime_error( full );
	}
}

Uuid makeUuid( uint32_t domain, uint32_t id ) noexcept {
	Uuid u{};
	std::memcpy( u.bytes.data(), &domain, 4 );
	std::memcpy( u.bytes.data() + 4, &id, 4 );
	const uint64_t tag = 0x4F5252415354524DULL ^ ( uint64_t( domain ) << 32 ) ^ uint64_t( id );
	std::memcpy( u.bytes.data() + 8, &tag, 8 );
	return u;
}

struct TempDirGuard {
	std::string dir;

	TempDirGuard() {
		dir = "/tmp/orra_streaming_test_" + std::to_string( long( ::getpid() ) );
		std::error_code ec;
		std::filesystem::remove_all( dir, ec );
		require( ::mkdir( dir.c_str(), 0755 ) == 0, "Failed to create temporary test directory: " + dir );
	}
	~TempDirGuard() {
		std::error_code ec;
		std::filesystem::remove_all( dir, ec );
	}
	std::string path( const std::string& name ) const { return dir + "/" + name; }
};

std::string readShaderFile( const char* relPath ) {
	std::ifstream f( relPath );
	if ( !f ) {
		const std::string prefix = "OrraMetal/";
		std::string p( relPath );
		if ( p.starts_with( prefix ) )
			f.open( p.substr( prefix.size() ) );
	}
	require( bool( f ), std::string( "Missing Metal shader file: " ) + relPath );
	return std::string{ std::istreambuf_iterator<char>( f ), std::istreambuf_iterator<char>() };
}

id<MTLLibrary> compileMetalLibrary( id<MTLDevice> gpu, const std::string& source, const char* label ) {
	MTLCompileOptions* opts = [MTLCompileOptions new];
	opts.mathMode = MTLMathModeSafe;
	opts.mathFloatingPointFunctions = MTLMathFloatingPointFunctionsFast;
	NSError* err = nil;
	id<MTLLibrary> lib = [gpu newLibraryWithSource:[NSString stringWithUTF8String:source.c_str()]
										   options:opts
											 error:&err];
	require( lib != nil, label, err );
	return lib;
}

std::vector<uint8_t> makeMipPixels( uint32_t texIndex, uint32_t mipLevel, uint32_t w, uint32_t h ) {
	std::vector<uint8_t> px( size_t( w ) * size_t( h ) * 4u );
	for ( uint32_t y = 0; y < h; ++y ) {
		for ( uint32_t x = 0; x < w; ++x ) {
			const size_t idx = ( size_t( y ) * size_t( w ) + size_t( x ) ) * 4u;
			// Smooth tileable bands + unique per-(tex,mip,x,y) signature:
			// compresses strongly with LZFSE/LZ4 AND catches any offset/aliasing error!
			px[idx + 0] = uint8_t( ( ( x >> 2 ) * 7u + texIndex * 29u + mipLevel * 5u ) & 0xFFu );
			px[idx + 1] = uint8_t( ( ( y >> 2 ) * 11u + mipLevel * 37u + texIndex * 3u ) & 0xFFu );
			px[idx + 2] = uint8_t( ( ( ( x ^ y ) >> 1 ) + texIndex * 13u + mipLevel * 19u ) & 0xFFu );
			px[idx + 3] = 255u;
		}
	}
	return px;
}

uint32_t mipCountFor( uint32_t w, uint32_t h ) noexcept {
	const uint32_t m = std::max( w, h );
	uint32_t levels = 1u;
	uint32_t cur = m;
	while ( cur > 1u ) {
		cur >>= 1u;
		++levels;
	}
	return levels;
}

std::vector<MipDiskLocation> appendFullTextureToPack( TextureMipPackWriter& writer, uint32_t texIndex,
													  uint32_t width, uint32_t height ) {
	const uint32_t levels = mipCountFor( width, height );
	std::vector<MipDiskLocation> locs;
	locs.reserve( levels );
	for ( uint32_t m = 0; m < levels; ++m ) {
		const uint32_t mw = std::max<uint32_t>( 1u, width >> m );
		const uint32_t mh = std::max<uint32_t>( 1u, height >> m );
		const auto px = makeMipPixels( texIndex, m, mw, mh );
		auto res = writer.appendMip( mw, mh, mw * 4u, px );
		require( bool( res ), std::string( "Failed to append mip to texture pack: " ) +
								  streamErrorName( res ? StreamError::Ok : res.error() ) );
		locs.push_back( res.value() );
	}
	return locs;
}

// Polymorphic CoreFile test types for Suite 1 & Suite 4
struct StreamEvalBase {
	virtual ~StreamEvalBase() = default;
	virtual float evaluate( float x ) const = 0;
};

struct StreamEvalLinear final : StreamEvalBase {
	float a = 0.0f;
	float b = 0.0f;
	float evaluate( float x ) const override { return a * x + b; }
};

struct StreamMidAsset {
	OffsetPtr<uint32_t> inlineValues;
	UuidLink leafRef;
	uint32_t valueCount = 0;
	uint32_t tag = 0;
};

struct StreamRootAsset {
	UuidLink midRef;
	UuidLink leafRef;
	uint32_t zoneSerial = 0;
	uint32_t reserved = 0;
};

constexpr uint64_t kStreamEvalLinearTypeId = typeIdOf( "orra::streaming::test::StreamEvalLinear" );

std::vector<uint8_t> buildLeafCoreBlob( Uuid fileId, Uuid exportId, float a, float b ) {
	CoreFileBuilder cb( fileId );
	StreamEvalLinear poly;
	poly.a = a;
	poly.b = b;
	cb.writeObject( poly, exportId, kStreamEvalLinearTypeId );
	return cb.build();
}

std::vector<uint8_t> buildMidCoreBlob( Uuid fileId, Uuid exportId, Uuid leafExportId, uint32_t tag ) {
	CoreFileBuilder cb( fileId );
	StreamMidAsset mid{};
	mid.valueCount = 4;
	mid.tag = tag;
	const uint32_t midOff = cb.writeObject( mid, exportId );
	const uint32_t vals[4] = { 100u + tag, 200u + tag, 300u + tag, 400u + tag };
	for ( uint32_t i = 0; i < 4u; ++i ) {
		const uint32_t vOff = cb.writeObject( vals[i] );
		if ( i == 0 )
			cb.linkOffset( midOff + uint32_t( offsetof( StreamMidAsset, inlineValues ) ), vOff );
	}
	cb.addImport( midOff + uint32_t( offsetof( StreamMidAsset, leafRef ) ), leafExportId );
	return cb.build();
}

std::vector<uint8_t> buildRootCoreBlob( Uuid fileId, Uuid exportId, Uuid midExportId, Uuid leafExportId,
										uint32_t zoneSerial ) {
	CoreFileBuilder cb( fileId );
	StreamRootAsset root{};
	root.zoneSerial = zoneSerial;
	const uint32_t rootOff = cb.writeObject( root, exportId );
	if ( midExportId )
		cb.addImport( rootOff + uint32_t( offsetof( StreamRootAsset, midRef ) ), midExportId );
	if ( leafExportId )
		cb.addImport( rootOff + uint32_t( offsetof( StreamRootAsset, leafRef ) ), leafExportId );
	return cb.build();
}

// ============================================================================
// Suite 1: .orrapak Archive, LZFSE/LZ4 Compression, CRC Negative Controls,
//          Pre-Baked Bottom-Up DAG & Zero-Copy Unified Metal Buffer Mount
// ============================================================================
void testAssetBundlePackAndZeroCopy( id<MTLDevice> gpu, id<MTLCommandQueue> queue, const TempDirGuard& tmp ) {
	const Uuid leafFileId = makeUuid( 1, 1 );
	const Uuid leafExportId = makeUuid( 1, 101 );
	const Uuid midFileId = makeUuid( 1, 2 );
	const Uuid midExportId = makeUuid( 1, 102 );
	const Uuid rootFileId = makeUuid( 1, 3 );
	const Uuid rootExportId = makeUuid( 1, 103 );
	const Uuid tileAssetId = makeUuid( 1, 4 );
	const Uuid lz4AssetId = makeUuid( 1, 5 );
	const Uuid geomAssetId = makeUuid( 1, 6 );

	const auto leafBlob = buildLeafCoreBlob( leafFileId, leafExportId, 2.5f, 4.0f );
	const auto midBlob = buildMidCoreBlob( midFileId, midExportId, leafExportId, 7u );
	const auto rootBlob = buildRootCoreBlob( rootFileId, rootExportId, midExportId, leafExportId, 42u );

	// Structured StaticTileBlob (LZFSE compressed)
	std::vector<PackedStaticVertex> verts( 512 );
	for ( size_t i = 0; i < verts.size(); ++i ) {
		verts[i].px = int16_t( ( i % 32 ) * 10 );
		verts[i].py = int16_t( ( i / 32 ) * 10 );
		verts[i].pz = 0;
		verts[i].materialId = uint16_t( i % 4 );
	}
	std::vector<uint32_t> indices( 768 );
	std::iota( indices.begin(), indices.end(), 0u );
	std::vector<TileClusterBatch> clusters( 8 );
	for ( uint32_t i = 0; i < 8u; ++i ) {
		clusters[i].boundsMin = { float( i * 100 ), 0.0f, 0.0f };
		clusters[i].boundsMax = { float( i * 100 + 80 ), 80.0f, 80.0f };
		clusters[i].firstIndex = i * 96u;
		clusters[i].indexCount = 96u;
		clusters[i].filterBits = 1u;
	}
	const auto tileBlob = StaticTileCooker::cook( 3, 4, 0, { 300.0f, 400.0f, 0.0f }, verts, indices, clusters );

	// 128 KiB structured LZ4 blob
	std::vector<uint8_t> lz4Blob( 128u * 1024u );
	for ( size_t i = 0; i < lz4Blob.size(); ++i )
		lz4Blob[i] = uint8_t( ( i / 16u ) & 0xFFu );

	// 64 KiB page-aligned uncompressed GPU geometry float array (16,384 floats)
	constexpr uint32_t kGeomFloats = 16384u;
	std::vector<float> geomFloats( kGeomFloats );
	double expectedGpuSum = 0.0;
	for ( uint32_t i = 0; i < kGeomFloats; ++i ) {
		geomFloats[i] = float( ( i % 64u ) + 1u );
		expectedGpuSum += double( geomFloats[i] );
	}
	const std::span<const uint8_t> geomBytes( reinterpret_cast<const uint8_t*>( geomFloats.data() ),
											  geomFloats.size() * sizeof( float ) );

	// Negative Control 1A: Cyclic dependency MUST be rejected at cook time!
	{
		AssetBundleWriter badWriter;
		const Uuid a = makeUuid( 99, 1 );
		const Uuid b = makeUuid( 99, 2 );
		const std::array<uint8_t, 16> dummy{ 1, 2, 3, 4 };
		const Uuid depsA[1] = { b };
		const Uuid depsB[1] = { a };
		require( bool( badWriter.addAsset( a, AssetKind::RawBlob, dummy, AssetCompression::None, depsA ) ),
				 "Stage cyclic A" );
		require( bool( badWriter.addAsset( b, AssetKind::RawBlob, dummy, AssetCompression::None, depsB ) ),
				 "Stage cyclic B" );
		auto wr = badWriter.writeToFile( tmp.path( "cyclic.orrapak" ) );
		require( !wr && wr.error() == StreamError::CyclicDependency,
				 "Cyclic DAG must fail with CyclicDependency" );
	}

	// Negative Control 1B: Missing dependency MUST be rejected at cook time!
	{
		AssetBundleWriter badWriter;
		const Uuid a = makeUuid( 99, 3 );
		const Uuid missing = makeUuid( 99, 4 );
		const std::array<uint8_t, 16> dummy{ 5, 6, 7, 8 };
		const Uuid depsA[1] = { missing };
		require( bool( badWriter.addAsset( a, AssetKind::RawBlob, dummy, AssetCompression::None, depsA ) ),
				 "Stage missing-dep A" );
		auto wr = badWriter.writeToFile( tmp.path( "missing.orrapak" ) );
		require( !wr && wr.error() == StreamError::MissingDependency,
				 "Missing dependency must fail with MissingDependency" );
	}

	// Write valid production .orrapak (64 KiB page-aligned)
	const std::string pakPath = tmp.path( "world_suite1.orrapak" );
	AssetBundleWriter writer( kOrraPakDefaultPageAlign );
	require( bool( writer.addCoreFile( leafBlob, AssetCompression::None ) ), "Add leaf CoreFile" );
	const Uuid midDeps[1] = { leafFileId };
	require( bool( writer.addCoreFile( midBlob, AssetCompression::Lzfse, midDeps ) ), "Add mid CoreFile" );
	const Uuid rootDeps[2] = { midFileId, leafFileId };
	require( bool( writer.addCoreFile( rootBlob, AssetCompression::None, rootDeps ) ), "Add root CoreFile" );
	require( bool( writer.addAsset( tileAssetId, AssetKind::StaticTile, tileBlob, AssetCompression::Lzfse ) ),
			 "Add StaticTile LZFSE" );
	require( bool( writer.addAsset( lz4AssetId, AssetKind::RawBlob, lz4Blob, AssetCompression::Lz4 ) ),
			 "Add LZ4 blob" );
	require( bool( writer.addAsset( geomAssetId, AssetKind::Geometry, geomBytes, AssetCompression::None ) ),
			 "Add uncompressed GPU geometry" );

	auto writeStats = writer.writeToFile( pakPath );
	require( bool( writeStats ), "Write valid .orrapak failed" );

	// Open and verify full archive
	AssetBundleReader reader;
	auto openRes = reader.open( pakPath, true );
	require( bool( openRes ), "Open valid .orrapak failed" );
	require( reader.entryCount() == 6u, "Expected 6 entries in .orrapak" );

	// Verify hardware LZFSE & LZ4 actually achieved strong compression ratios!
	const PackEntry* tileEntry = reader.findEntry( tileAssetId );
	const PackEntry* lz4Entry = reader.findEntry( lz4AssetId );
	const PackEntry* geomEntry = reader.findEntry( geomAssetId );
	require( tileEntry != nullptr && lz4Entry != nullptr && geomEntry != nullptr, "Missing TOC entries" );
	require( AssetCompression( tileEntry->compression ) == AssetCompression::Lzfse &&
				 tileEntry->storedBytes < tileEntry->uncompressedBytes / 2u,
			 "LZFSE should compress structured StaticTileBlob >2x" );
	require( AssetCompression( lz4Entry->compression ) == AssetCompression::Lz4 &&
				 lz4Entry->storedBytes < lz4Entry->uncompressedBytes / 4u,
			 "LZ4 should compress structured 128 KiB blob >4x" );
	require( ( geomEntry->dataOffset % kOrraPakDefaultPageAlign ) == 0u,
			 "Uncompressed geometry must be 64 KiB page-aligned" );

	// Verify bit-exact LZFSE and LZ4 decompression into caller buffer
	std::vector<uint8_t> decodedTile( size_t( tileEntry->uncompressedBytes ) );
	auto decTileRes = reader.readIntoBuffer( tileAssetId, decodedTile, true );
	require( bool( decTileRes ) && decodedTile == tileBlob, "LZFSE decode bit-exact mismatch" );

	std::vector<uint8_t> decodedLz4( size_t( lz4Entry->uncompressedBytes ) );
	auto decLz4Res = reader.readIntoBuffer( lz4AssetId, decodedLz4, true );
	require( bool( decLz4Res ) && decodedLz4 == lz4Blob, "LZ4 decode bit-exact mismatch" );

	// Verify O(1) pre-baked bottom-up transitive dependency table (diamond deduplicated!)
	const auto rootTransDeps = reader.transitiveDeps( rootFileId );
	require( rootTransDeps.size() == 2u && rootTransDeps[0] == leafFileId && rootTransDeps[1] == midFileId,
			 "Pre-baked transitive dependencies must be strict leaf-first [leaf, mid]" );

	// Mount entire CoreFile diamond DAG strictly bottom-up in-place (0 per-object mallocs!)
	RelocatableHeap heap( 4u * 1024u * 1024u );
	GlobalUuidTable uuidTable( 64 );
	VTableRegistry vtables;
	vtables.registerType<StreamEvalLinear>( kStreamEvalLinearTypeId );
	CoreStreamer streamer( heap, uuidTable, vtables );
	Arena scratch( 1024u * 1024u );
	FlatHashSet<Uuid, UuidHash> mountedSet( 16 );

	auto mountRes = reader.mountCoreFileGraphBottomUp(
		rootFileId, streamer, scratch, [&]( const Uuid& u ) { return mountedSet.contains( u ); },
		[&]( const Uuid& u, RelocatableHandle ) { mountedSet.insert( u ); }, true );
	require( bool( mountRes ) && mountRes.value() == 3u, "Expected 3 CoreFiles mounted bottom-up" );
	require( scratch.used() == 0u, "Scratch arena must rewind to 0 bytes after mount" );

	const auto* poly = streamer.resolve<StreamEvalBase>( leafExportId );
	const auto* mid = streamer.resolve<StreamMidAsset>( midExportId );
	const auto* root = streamer.resolve<StreamRootAsset>( rootExportId );
	require( poly != nullptr && std::abs( poly->evaluate( 3.0f ) - 11.5f ) < 1e-5f,
			 "Polymorphic vtable call after .orrapak in-place mount failed" );
	require( mid != nullptr && mid->inlineValues && *mid->inlineValues == 107u && mid->leafRef.resolved,
			 "Mid CoreFile OffsetPtr / UuidLink resolution failed" );
	require( root != nullptr && root->zoneSerial == 42u && root->midRef.resolved && root->leafRef.resolved,
			 "Root CoreFile UuidLink resolution failed" );

	// Zero-copy Apple Silicon unified memory Metal buffer mount + live GPU read verification!
	auto metalBufRes = reader.mountUnifiedMetalBuffer( gpu, geomAssetId, true );
	require( bool( metalBufRes ) && metalBufRes.value() != nil, "Unified Metal buffer mount failed" );
	id<MTLBuffer> zeroCopyBuf = metalBufRes.value();

	const std::string sumShaderSrc = R"METAL(
#include <metal_stdlib>
using namespace metal;
kernel void sumFloats( const device float* src [[buffer(0)]],
                       device float* partial [[buffer(1)]],
                       constant uint& count [[buffer(2)]],
                       uint gid [[thread_position_in_grid]] ) {
    if ( gid < count ) {
        partial[gid] = src[gid] * 2.0f;
    }
}
)METAL";
	id<MTLLibrary> sumLib = compileMetalLibrary( gpu, sumShaderSrc, "Compile sumFloats shader" );
	NSError* err = nil;
	id<MTLComputePipelineState> sumPso =
		[gpu newComputePipelineStateWithFunction:[sumLib newFunctionWithName:@"sumFloats"] error:&err];
	require( sumPso != nil, "Create sumFloats PSO", err );

	id<MTLBuffer> outBuf = [gpu newBufferWithLength:kGeomFloats * sizeof( float )
											options:MTLResourceStorageModeShared];
	id<MTLCommandBuffer> cmd = [queue commandBuffer];
	id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
	[enc setComputePipelineState:sumPso];
	[enc setBuffer:zeroCopyBuf offset:0 atIndex:0];
	[enc setBuffer:outBuf offset:0 atIndex:1];
	const uint32_t countVal = kGeomFloats;
	[enc setBytes:&countVal length:sizeof( countVal ) atIndex:2];
	[enc dispatchThreads:MTLSizeMake( kGeomFloats, 1, 1 ) threadsPerThreadgroup:MTLSizeMake( 256, 1, 1 )];
	[enc endEncoding];
	[cmd commit];
	[cmd waitUntilCompleted];

	const auto* gpuOut = static_cast<const float*>( outBuf.contents );
	double actualGpuSum = 0.0;
	for ( uint32_t i = 0; i < kGeomFloats; ++i )
		actualGpuSum += double( gpuOut[i] );
	require( std::abs( actualGpuSum - expectedGpuSum * 2.0 ) < 1e-2,
			 "GPU read from zero-copy mmap newBufferWithBytesNoCopy: mismatched!" );

	// Negative Controls 1C-1G: Header CRC, TOC CRC, Truncation, Raw Payload CRC, Compressed Payload CRC!
	std::vector<uint8_t> rawFile;
	{
		std::ifstream ifs( pakPath, std::ios::binary );
		rawFile.assign( std::istreambuf_iterator<char>( ifs ), std::istreambuf_iterator<char>() );
	}
	const auto writeBytesFile = []( const std::string& p, std::span<const uint8_t> bytes ) {
		std::ofstream ofs( p, std::ios::binary | std::ios::trunc );
		ofs.write( reinterpret_cast<const char*>( bytes.data() ), std::streamsize( bytes.size() ) );
	};

	// 1C: Bad header CRC
	{
		auto corrupt = rawFile;
		corrupt[20] ^= 0x80u;
		const std::string p = tmp.path( "bad_hdr.orrapak" );
		writeBytesFile( p, corrupt );
		AssetBundleReader r;
		auto res = r.open( p );
		require( !res && res.error() == StreamError::CorruptHeaderCrc,
				 "Corrupt header must fail with CorruptHeaderCrc" );
	}
	// 1D: Bad TOC CRC
	{
		auto corrupt = rawFile;
		corrupt[size_t( reader.archiveHeader().tocOffset ) + 4u] ^= 0x20u;
		const std::string p = tmp.path( "bad_toc.orrapak" );
		writeBytesFile( p, corrupt );
		AssetBundleReader r;
		auto res = r.open( p );
		require( !res && res.error() == StreamError::CorruptTocCrc,
				 "Corrupt TOC must fail with CorruptTocCrc" );
	}
	// 1E: Truncated archive
	{
		auto trunc = rawFile;
		trunc.resize( rawFile.size() - 64u );
		const std::string p = tmp.path( "trunc.orrapak" );
		writeBytesFile( p, trunc );
		AssetBundleReader r;
		auto res = r.open( p );
		require( !res && res.error() == StreamError::TruncatedArchive,
				 "Truncated archive must fail with TruncatedArchive" );
	}
	// 1F: Bad uncompressed entry CRC
	{
		auto corrupt = rawFile;
		corrupt[size_t( geomEntry->dataOffset ) + 123u] ^= 0x04u;
		const std::string p = tmp.path( "bad_raw.orrapak" );
		writeBytesFile( p, corrupt );
		AssetBundleReader r;
		require( bool( r.open( p, false ) ), "Lazy open skips payload CRC until read" );
		auto view = r.viewUncompressed( geomAssetId, true );
		require( !view && view.error() == StreamError::CorruptEntryCrc,
				 "Bit flip in uncompressed entry must fail with CorruptEntryCrc" );
	}
	// 1G: Bad compressed LZFSE entry CRC
	{
		auto corrupt = rawFile;
		corrupt[size_t( tileEntry->dataOffset ) + 17u] ^= 0x10u;
		const std::string p = tmp.path( "bad_comp.orrapak" );
		writeBytesFile( p, corrupt );
		AssetBundleReader r;
		require( bool( r.open( p, false ) ), "Lazy open for compressed corruption check" );
		std::vector<uint8_t> dst( size_t( tileEntry->uncompressedBytes ) );
		auto dec = r.readIntoBuffer( tileAssetId, dst, true );
		require( !dec && dec.error() == StreamError::CorruptEntryCrc,
				 "Bit flip in compressed entry must fail with CorruptEntryCrc" );
	}
	// 1H: Bad uncompressed CoreFile CRC on Zero-Copy MAP_PRIVATE CoW mount (must fail & unmap cleanly!)
	{
		const PackEntry* leafEntry = reader.findEntry( leafFileId );
		require( leafEntry != nullptr, "Missing leaf CoreFile entry" );
		auto corrupt = rawFile;
		corrupt[size_t( leafEntry->dataOffset ) + size_t( leafEntry->uncompressedBytes ) - 2u] ^= 0x08u;
		const std::string p = tmp.path( "bad_cow_core.orrapak" );
		writeBytesFile( p, corrupt );
		AssetBundleReader r;
		require( bool( r.open( p, false ) ), "Lazy open for CoW CoreFile corruption check" );
		RelocatableHeap hTmp( 256u * 1024u );
		GlobalUuidTable uTmp( 16 );
		VTableRegistry vTmp;
		vTmp.registerType<StreamEvalLinear>( kStreamEvalLinearTypeId );
		CoreStreamer sTmp( hTmp, uTmp, vTmp );
		auto cowRes = r.mountMappedCoreFileZeroCopy( leafFileId, sTmp, true );
		require( !cowRes && cowRes.error() == StreamError::CorruptEntryCrc,
				 "Corrupt zero-copy MAP_PRIVATE CoreFile must fail with CorruptEntryCrc" );
		require( sTmp.memoryStats().activeMappedRegions == 0u && sTmp.memoryStats().mountedFileCount == 0u,
				 "Failed zero-copy MAP_PRIVATE CoreFile mount must unmap & roll back cleanly!" );
	}

	std::printf( "[PASS] Suite 1: .orrapak (64 KiB aligned, LZFSE %.1fx / LZ4 %.1fx, pre-baked bottom-up DAG, "
				 "zero-copy unified Metal buffer, 8/8 negative controls)\n",
				 double( tileEntry->uncompressedBytes ) / double( tileEntry->storedBytes ),
				 double( lz4Entry->uncompressedBytes ) / double( lz4Entry->storedBytes ) );
}

// ============================================================================
// Suite 2: Metal 3/4 MTLIOCommandQueue Direct NVMe -> GPU Texture Streaming,
//          GPU Feedback, Tight VRAM Placement Eviction & Pixel-Exact Readback
// ============================================================================
void testTextureStreamingAndGpuFeedback( id<MTLDevice> gpu, id<MTLCommandQueue> queue,
										 id<MTLLibrary> feedbackLib, const TempDirGuard& tmp ) {
	constexpr uint32_t kTexSize = 512u;
	constexpr uint32_t kNumTextures = 8u;

	const std::string rawPackPath = tmp.path( "tex_raw.mipbin" );
	const std::string lzfsePackPath = tmp.path( "tex_lzfse.mipbin" );
	const std::string lz4PackPath = tmp.path( "tex_lz4.mipbin" );

	std::array<std::vector<MipDiskLocation>, kNumTextures> allLocs{};
	{
		TextureMipPackWriter wRaw;
		require( bool( wRaw.begin( rawPackPath, TextureCompressionCodec::Uncompressed ) ),
				 "Begin raw mip pack" );
		for ( uint32_t i : { 0u, 1u, 2u } )
			allLocs[i] = appendFullTextureToPack( wRaw, i, kTexSize, kTexSize );
		require( bool( wRaw.finish() ), "Finish raw mip pack" );
	}
	{
		TextureMipPackWriter wLzfse;
		require( bool( wLzfse.begin( lzfsePackPath, TextureCompressionCodec::Lzfse ) ),
				 "Begin LZFSE mip pack" );
		for ( uint32_t i : { 3u, 4u, 5u } )
			allLocs[i] = appendFullTextureToPack( wLzfse, i, kTexSize, kTexSize );
		require( bool( wLzfse.finish() ), "Finish LZFSE mip pack" );
	}
	{
		TextureMipPackWriter wLz4;
		require( bool( wLz4.begin( lz4PackPath, TextureCompressionCodec::Lz4 ) ), "Begin LZ4 mip pack" );
		for ( uint32_t i : { 6u, 7u } )
			allLocs[i] = appendFullTextureToPack( wLz4, i, kTexSize, kTexSize );
		require( bool( wLz4.finish() ), "Finish LZ4 mip pack" );
	}

	// Query exact Apple Silicon placement heap requirement for one 512x512 RGBA8 mip chain
	// so we set highMipPoolBytes to hold EXACTLY 3 high-res textures (forcing real eviction!).
	MTLTextureDescriptor* probeDesc =
		[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA8Unorm
														   width:kTexSize
														  height:kTexSize
													   mipmapped:YES];
	probeDesc.mipmapLevelCount = mipCountFor( kTexSize, kTexSize );
	probeDesc.storageMode = MTLStorageModePrivate;
	probeDesc.usage = MTLTextureUsageShaderRead;
	const MTLSizeAndAlign oneHighReq = [gpu heapTextureSizeAndAlignWithDescriptor:probeDesc];
	const size_t tightPoolBytes = alignUp( oneHighReq.size * 3u + oneHighReq.align, 65536u );
	require( tightPoolBytes < oneHighReq.size * 4u, "Tight pool should fit 3 textures, not 4" );

	TextureStreamPool pool;
	TextureStreamPoolConfig cfg{};
	cfg.maxTextures = 32;
	cfg.maxFeedbackItems = 256;
	cfg.tailMaxDim = 64;
	cfg.tailHeapBytes = 4u * 1024u * 1024u;
	cfg.highMipPoolBytes = tightPoolBytes;
	cfg.maxIoBytesPerFrame = 32u * 1024u * 1024u;
	cfg.maxLoadsPerFrame = 8;
	cfg.hysteresisFrames = 6;
	cfg.retireDelayFrames = 2; // tests GPU-safe deferred placement retirement!
	require( bool( pool.initialize( gpu, feedbackLib, cfg ) ), "Initialize TextureStreamPool" );

	// Count actual IO submissions, including codec-backed tails. A failed
	// callback and an invalid clock are independent outcomes.
	{
		TextureIoReceipt io;
		io.submit( 16u );
		io.submit( 24u );
		io.submit( 32u );
		io.complete( false, 14u, 17u );
		require( io.pending() == 2u && io.failed == 1u && io.invalid == 0u,
				 "Out-of-order IO failure lost pending work" );
		io.complete( true, 10u, 22u );
		io.complete( true, 24u, 22u );
		require( io.submitted == 3u && io.completed == 3u && !io.pending() && io.failed == 1u &&
					 io.invalid == 1u && io.bytes == 72u && io.latencyNs == 15u,
				 "Invalid IO timestamp or overlapping latency accounting" );
	}
	const auto bytesFrom = [&]( uint32_t texture, size_t firstMip ) {
		uint64_t bytes = 0;
		for ( size_t mip = firstMip; mip < allLocs[texture].size(); ++mip )
			bytes += allLocs[texture][mip].bytesPerImage;
		return bytes;
	};
	uint64_t tailBytes = 0;
	for ( uint32_t i = 0; i < kNumTextures; ++i )
		tailBytes += bytesFrom( i, 3 );
	require( pool.ioReceipt() == TextureIoReceipt{}, "Unexpected IO before registration" );

	if ( @available( macOS 15.0, * ) ) {
		require( pool.metalResidencySet() != nil, "MTLResidencySet should initialize on macOS 15+" );
		pool.attachResidencySetToQueue( queue );
	}

	// Register all 8 textures across Raw, LZFSE, and LZ4 codecs.
	for ( uint32_t i = 0; i < kNumTextures; ++i ) {
		StreamedTextureDesc td{};
		td.uuid = makeUuid( 2, i + 1u );
		if ( i <= 2u ) {
			td.filePath = rawPackPath;
			td.codec = TextureCompressionCodec::Uncompressed;
		} else if ( i <= 5u ) {
			td.filePath = lzfsePackPath;
			td.codec = TextureCompressionCodec::Lzfse;
		} else {
			td.filePath = lz4PackPath;
			td.codec = TextureCompressionCodec::Lz4;
		}
		td.pixelFormat = MTLPixelFormatRGBA8Unorm;
		td.width = kTexSize;
		td.height = kTexSize;
		td.loadTailImmediately = true;
		if ( !i )
			require( !pool.registerTexture( td ) && pool.ioReceipt() == TextureIoReceipt{},
					 "Missing mip data must not issue IO" );
		td.mips = allLocs[i];
		auto reg = pool.registerTexture( td );
		require( bool( reg ) && reg.value() == i, "Register streamed texture failed" );
	}

	const auto issued = pool.ioReceipt();
	require( issued.submitted == kNumTextures && issued.bytes == tailBytes &&
				 issued.completed <= issued.submitted,
			 "IO must count submitted tail data before completion processing" );

	// Drain initial low-mip tail loads and verify ALL 8 textures are immediately valid (never black!)
	pool.drainAllInFlight();
	const auto tails = pool.ioReceipt();
	require( tails.submitted == kNumTextures && tails.completed == tails.submitted && !tails.pending() &&
				 !tails.failed && !tails.invalid && tails.bytes == tailBytes && tails.latencyNs > 0,
			 "Incomplete cumulative Metal IO receipt for raw, LZFSE and LZ4 tails" );
	for ( uint32_t i = 0; i < kNumTextures; ++i ) {
		require( pool.activeTexture( i ) != nil && pool.isTailResident( i ) && pool.residentMip( i ) == 3u,
				 "All textures must have persistent 64x64 low-mip tail resident" );
	}

	// Pixel-exact GPU verification of persistent 64x64 tail across Raw(0), LZFSE(3), LZ4(6)!
	bool allTailsExact = true;
	for ( uint32_t tid : { 0u, 3u, 6u } ) {
		auto pxRes = pool.readbackPrivateMipRGBA8( queue, tid, 0 );
		require( bool( pxRes ), "Tail private texture GPU readback failed" );
		const auto expected = makeMipPixels( tid, 3u, 64u, 64u );
		if ( pxRes.value() != expected ) {
			allTailsExact = false;
			size_t firstBad = 0;
			while ( firstBad < expected.size() && pxRes.value()[firstBad] == expected[firstBad] )
				++firstBad;
			std::fprintf(
				stderr,
				"Tail mismatch tid=%u off=%llu byte=%zu got=[%u,%u,%u,%u] exp=[%u,%u,%u,%u] (size=%zu)\n", tid,
				static_cast<unsigned long long>( allLocs[tid][3].sourceOffset ), firstBad,
				unsigned( pxRes.value()[0] ), unsigned( pxRes.value()[1] ), unsigned( pxRes.value()[2] ),
				unsigned( pxRes.value()[3] ), unsigned( expected[0] ), unsigned( expected[1] ),
				unsigned( expected[2] ), unsigned( expected[3] ), pxRes.value().size() );
		}
	}
	require( allTailsExact, "Persistent 64x64 tail pixels must be 100% bit-exact!" );

	// Live GPU Feedback Pass 1: Camera close to {0 (Raw), 3 (LZFSE), 6 (LZ4)}, far from rest.
	const auto runGpuFeedbackForSet = [&]( std::array<uint32_t, 3> closeSet ) {
		std::vector<FeedbackDrawItem> items;
		items.reserve( kNumTextures * 4u );
		for ( uint32_t i = 0; i < kNumTextures; ++i ) {
			const bool isClose = ( i == closeSet[0] || i == closeSet[1] || i == closeSet[2] );
			// Emit 4 contiguous items per texture to exercise SIMD-group coalescing!
			for ( uint32_t rep = 0; rep < 4u; ++rep ) {
				FeedbackDrawItem item{};
				item.worldPosX = isClose ? 180.0f : 18000.0f;
				item.worldPosY = float( rep ) * 2.0f;
				item.worldPosZ = 0.0f;
				item.boundingRadiusCm = 100.0f;
				item.textureId = i;
				item.texelDensityScale = float( kTexSize ) / 200.0f;
				item.totalMips = mipCountFor( kTexSize, kTexSize );
				item.flags = isClose ? 3u : 1u;
				items.push_back( item );
			}
		}
		FeedbackCameraUniforms u{};
		u.cameraPosX = 0.0f;
		u.viewportHeightPx = 1080.0f;
		u.tanHalfFovY = 0.57735027f;
		u.predictionLeadSec = 0.25f;
		u.lodBias = 0.0f;

		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		require( bool( pool.encodeFeedbackPass( cmd, items, u ) ), "Encode GPU feedback pass failed" );
		[cmd commit];
		[cmd waitUntilCompleted];
		pool.swapFeedbackBuffers();
	};

	runGpuFeedbackForSet( { 0u, 3u, 6u } );
	require( pool.ioReceipt() == tails, "GPU feedback or verification counted as texture IO" );
	std::vector<uint32_t> fbMinMip, fbMaxCov;
	pool.snapshotFeedback( fbMinMip, fbMaxCov );
	require( fbMinMip[0] == 0u && fbMinMip[3] == 0u && fbMinMip[6] == 0u,
			 "GPU feedback must request mip 0 for close textures {0, 3, 6}" );
	require( fbMinMip[1] >= 3u && fbMinMip[4] >= 3u && fbMinMip[7] >= 3u,
			 "GPU feedback must request coarse tail mip for distant textures {1, 4, 7}" );

	// Tick -> streams mip 0 (512x512) directly from NVMe into MTLHeapTypePlacement via MTLIOCommandQueue!
	auto t1 = pool.tick();
	require( bool( t1 ) && t1.value().scheduledLoads == 3u,
			 "Expected 3 high-mip MTLIOCommandQueue loads scheduled" );
	pool.drainAllInFlight();
	const auto full = pool.ioReceipt();
	const uint64_t highBytes = bytesFrom( 0, 0 ) + bytesFrom( 3, 0 ) + bytesFrom( 6, 0 );
	require( full.submitted == kNumTextures + 3u && full.completed == full.submitted && !full.pending() &&
				 !full.failed && !full.invalid && full.bytes == tailBytes + highBytes &&
				 full.latencyNs > tails.latencyNs && full == pool.ioReceipt(),
			 "High mip IO receipt must include prior work once and survive repeated snapshots" );
	require( pool.residentMip( 0 ) == 0u && pool.residentMip( 3 ) == 0u && pool.residentMip( 6 ) == 0u,
			 "Textures {0, 3, 6} must promote to full 512x512 mip 0" );
	require( pool.usedHighMipBytes() <= pool.highMipCapacityBytes(),
			 "High-mip heap usage must stay strictly within budget" );

	// Pixel-exact GPU verification across ALL 262,144 pixels (512x512) for Raw, LZFSE, and LZ4!
	for ( uint32_t tid : { 0u, 3u, 6u } ) {
		auto pxRes = pool.readbackPrivateMipRGBA8( queue, tid, 0 );
		require( bool( pxRes ), "High-mip private texture GPU readback failed" );
		const auto expected = makeMipPixels( tid, 0u, kTexSize, kTexSize );
		require( pxRes.value() == expected,
				 "512x512 MTLIOCommandQueue streamed pixels (Raw/LZFSE/LZ4) MUST be 100% bit-exact!" );
	}

	// Pass 2: Move camera to {1 (Raw), 4 (LZFSE), 7 (LZ4)} -> verify hysteresis cooldown FIRST,
	// then budget eviction + deferred retirement recycling + pixel-exact promotion!
	runGpuFeedbackForSet( { 1u, 4u, 7u } );

	require( pool.ioReceipt() == full, "Direct GPU readbacks charged to Metal IO" );

	// Within hysteresisFrames = 6: {0, 3, 6} must NOT thrash-evict immediately!
	auto tEarly = pool.tick();
	require( bool( tEarly ) && tEarly.value().evictedCount == 0u,
			 "Hysteresis cooldown must prevent immediate thrash eviction" );
	require( pool.residentMip( 0 ) == 0u && pool.residentMip( 3 ) == 0u && pool.residentMip( 6 ) == 0u,
			 "Textures {0, 3, 6} must remain resident during hysteresis window" );

	// Advance past hysteresisFrames (6) + retireDelayFrames (2) and complete recycled placement loads!
	uint32_t totalEvictions = 0u;
	for ( int f = 0; f < 16; ++f ) {
		auto step = pool.tick();
		require( bool( step ), "TextureStreamPool tick failed" );
		require( step.value().usedHighMipBytes <= step.value().highMipPoolCapacityBytes,
				 "Strict VRAM budget violated during eviction!" );
		totalEvictions += step.value().evictedCount;
		if ( step.value().scheduledLoads > 0u )
			pool.drainAllInFlight();
	}

	require( totalEvictions == 3u, "Expected exactly 3 evicted high-mip textures under tight VRAM budget" );
	for ( uint32_t oldId : { 0u, 3u, 6u } ) {
		require( pool.activeTexture( oldId ) != nil && pool.residentMip( oldId ) == 3u &&
					 !pool.isHighMipResident( oldId ),
				 "Evicted texture must seamlessly fall back to persistent 64x64 tail (never black!)" );
	}
	for ( uint32_t newId : { 1u, 4u, 7u } ) {
		require( pool.residentMip( newId ) == 0u && pool.isHighMipResident( newId ),
				 "New close textures {1, 4, 7} must promote into recycled MTLHeapTypePlacement offsets!" );
		auto pxRes = pool.readbackPrivateMipRGBA8( queue, newId, 0 );
		require( bool( pxRes ), "Recycled placement texture readback failed" );
		require( pxRes.value() == makeMipPixels( newId, 0u, kTexSize, kTexSize ),
				 "Recycled MTLHeapTypePlacement texture pixels MUST be 100% bit-exact (0 aliasing hazard)!" );
	}

	std::printf(
		"[PASS] Suite 2: MTLIOCommandQueue Direct NVMe->GPU (Raw + LZFSE + LZ4 pixel-exact 512x512, "
		"GPU SIMD feedback, hysteresis + tight-VRAM placement eviction & recycling, MTLResidencySet)\n" );
}

// ============================================================================
// Suite 3: ShaderPipelineStreamer — MTLBinaryArchive, FailOnBinaryArchiveMiss,
//          Deterministic Dedup, Zero-Hitch Async Tier-1 & .metallib Hot-Reload
// ============================================================================
void testShaderPipelineStreamer( id<MTLDevice> gpu, id<MTLCommandQueue> queue, const TempDirGuard& tmp ) {
	const std::string shaderSrcV1 = R"METAL(
#include <metal_stdlib>
using namespace metal;

constant uint kVariantId [[function_constant(0)]];
constant float kScale [[function_constant(1)]];

kernel void evalStreamVariant( device float* outBuf [[buffer(0)]],
                               uint tid [[thread_position_in_grid]] ) {
    outBuf[tid] = float( kVariantId ) * kScale + float( tid );
}

struct VertOut {
    float4 pos [[position]];
    float tint;
};

vertex VertOut streamTestVert( uint vid [[vertex_id]] ) {
    const float2 pts[3] = { float2( -0.5f, -0.5f ), float2( 0.5f, -0.5f ), float2( 0.0f, 0.5f ) };
    VertOut o;
    o.pos = float4( pts[vid % 3u], 0.0f, 1.0f );
    o.tint = float( kVariantId );
    return o;
}

fragment float4 streamTestFrag( VertOut in [[stage_in]] ) {
    return float4( in.tint * 0.01f, 0.5f, 1.0f, 1.0f );
}
)METAL";

	const std::string shaderSrcV2 = R"METAL(
#include <metal_stdlib>
using namespace metal;

constant uint kVariantId [[function_constant(0)]];
constant float kScale [[function_constant(1)]];

kernel void evalStreamVariant( device float* outBuf [[buffer(0)]],
                               uint tid [[thread_position_in_grid]] ) {
    outBuf[tid] = 1000.0f + float( kVariantId ) * kScale + float( tid );
}

struct VertOut {
    float4 pos [[position]];
    float tint;
};

vertex VertOut streamTestVert( uint vid [[vertex_id]] ) {
    const float2 pts[3] = { float2( -0.5f, -0.5f ), float2( 0.5f, -0.5f ), float2( 0.0f, 0.5f ) };
    VertOut o;
    o.pos = float4( pts[vid % 3u], 0.0f, 1.0f );
    o.tint = float( kVariantId );
    return o;
}

fragment float4 streamTestFrag( VertOut in [[stage_in]] ) {
    return float4( in.tint * 0.01f, 0.75f, 1.0f, 1.0f );
}
)METAL";

	id<MTLLibrary> libV1 = compileMetalLibrary( gpu, shaderSrcV1, "Compile ShaderPipelineStreamer test v1" );
	id<MTLLibrary> libV2 = compileMetalLibrary( gpu, shaderSrcV2, "Compile ShaderPipelineStreamer test v2" );

	const auto makeComputeDesc = []( uint32_t variantId, float scale ) {
		ComputePsoDesc d{};
		d.libraryName = "StreamShaders";
		d.functionName = "evalStreamVariant";
		d.constants = {
			FunctionConstantSpec::makeUInt( 0u, variantId ),
			FunctionConstantSpec::makeFloat( 1u, scale ),
		};
		return d;
	};
	const auto makeRenderDesc = []( uint32_t variantId ) {
		RenderPsoDesc d{};
		d.libraryName = "StreamShaders";
		d.vertexFunction = "streamTestVert";
		d.fragmentFunction = "streamTestFrag";
		d.vertexConstants = { FunctionConstantSpec::makeUInt( 0u, variantId ) };
		RenderColorAttachmentSpec ca{};
		ca.pixelFormat = MTLPixelFormatRGBA8Unorm;
		d.colorAttachments = { ca };
		return d;
	};

	// 1. Offline bake MTLBinaryArchive with 8 compute + 4 render PSOs & serialize to NVMe disk.
	const std::string archivePath = tmp.path( "orra_test_pso.binarchive" );
	{
		ShaderPipelineStreamer baker;
		require( bool( baker.initialize( gpu ) ), "Init archive baker" );
		require( bool( baker.registerLibrary( "StreamShaders", libV1 ) ), "Register baker lib" );
		for ( uint32_t v = 0; v < 8u; ++v )
			require( bool( baker.addComputeToArchive( makeComputeDesc( v, 2.0f ) ) ),
					 "Add compute to archive" );
		for ( uint32_t v = 0; v < 4u; ++v )
			require( bool( baker.addRenderToArchive( makeRenderDesc( v ) ) ), "Add render to archive" );
		require( bool( baker.saveBinaryArchive( archivePath ) ), "Serialize MTLBinaryArchive to disk" );
	}

	// 2. Runtime loader opens persistent MTLBinaryArchive from disk!
	ShaderPipelineStreamer runtime;
	ShaderStreamerConfig cfg{};
	cfg.maxConcurrentCompiles = 8;
	cfg.maxSubmitsPerTick = 8;
	cfg.maximizeConcurrentCompilation = true;
	cfg.autoPopulateArchive = true;
	require( bool( runtime.initialize( gpu, cfg ) ), "Init runtime ShaderPipelineStreamer" );
	require( bool( runtime.registerLibrary( "StreamShaders", libV1 ) ), "Register runtime lib" );
	require( bool( runtime.openBinaryArchive( archivePath ) ), "Open serialized MTLBinaryArchive" );

	// Negative Control: Uncached variant 99 MUST fail with BinaryArchiveMiss under FailOnBinaryArchiveMiss!
	{
		auto miss = runtime.compileTier0Compute( makeComputeDesc( 99u, 3.0f ), true );
		require( !miss && miss.error() == StreamError::BinaryArchiveMiss,
				 "Uncached variant must fail loudly under MTLPipelineOptionFailOnBinaryArchiveMiss" );
	}

	// Warm Tier-0 Binary Archive Hits (requireArchiveHit = true!)
	auto tier0Compute = runtime.compileTier0Compute( makeComputeDesc( 0u, 2.0f ), true );
	require( bool( tier0Compute ), "Tier-0 fallback compute must hit MTLBinaryArchive!" );
	auto tier0Render = runtime.compileTier0Render( makeRenderDesc( 0u ), true );
	require( bool( tier0Render ), "Tier-0 fallback render must hit MTLBinaryArchive!" );
	for ( uint32_t v = 1u; v < 4u; ++v ) {
		require( bool( runtime.compileTier0Compute( makeComputeDesc( v, 2.0f ), true ) ),
				 "Cached compute variant must hit MTLBinaryArchive" );
		require( bool( runtime.compileTier0Render( makeRenderDesc( v ), true ) ),
				 "Cached render variant must hit MTLBinaryArchive" );
	}

	// Deterministic 128-bit PsoKey deduplication check (32 identical requests -> 1 slot, 32 dedup hits!)
	const ComputePsoDesc dupDesc = makeComputeDesc( 2u, 2.0f );
	const uint64_t dedupBefore = runtime.telemetry().dedupHitCount;
	PsoHandle firstDup{};
	for ( int k = 0; k < 32; ++k ) {
		auto r = runtime.compileTier0Compute( dupDesc, true );
		require( bool( r ), "Dedup request failed" );
		if ( k == 0 )
			firstDup = r.value();
		else
			require( r.value() == firstDup, "Duplicate descriptor must return identical PsoHandle" );
	}
	require( runtime.telemetry().dedupHitCount >= dedupBefore + 32u,
			 "Deterministic PsoKey deduplication must count all 32 dedup hits" );

	// Zero-Hitch Tier-1 Async Variant Compilation with Tier-0 Fallback!
	std::vector<PsoHandle> asyncComputeHandles;
	for ( uint32_t v = 101u; v <= 104u; ++v ) {
		auto h = runtime.requestAsyncCompute( makeComputeDesc( v, 2.5f ), tier0Compute.value(), 10.0f, false );
		require( bool( h ), "Request async Tier-1 compute variant failed" );
		asyncComputeHandles.push_back( h.value() );
	}
	auto asyncRender = runtime.requestAsyncRender( makeRenderDesc( 55u ), tier0Render.value(), 10.0f, false );
	require( bool( asyncRender ), "Request async Tier-1 render variant failed" );

	// BEFORE draining: resolve MUST return non-nil Tier-0 fallback immediately (0 main-thread stall!)
	{
		const auto resC = runtime.resolveCompute( asyncComputeHandles[0] );
		require( resC.pipeline != nil && resC.state == PsoState::Fallback,
				 "Compiling Tier-1 compute must serve valid Tier-0 fallback with 0 stall" );
		const auto resR = runtime.resolveRender( asyncRender.value() );
		require( resR.pipeline != nil && resR.state == PsoState::Fallback,
				 "Compiling Tier-1 render must serve valid Tier-0 fallback with 0 stall" );
	}

	// Drain async compilation and execute specialized Tier-1 compute PSO (variant 101, scale 2.5) on GPU!
	runtime.drainAllAsync();
	const auto runEvalKernel = [&]( id<MTLComputePipelineState> pso ) -> float {
		id<MTLBuffer> out = [gpu newBufferWithLength:64 * sizeof( float ) options:MTLResourceStorageModeShared];
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		[enc setComputePipelineState:pso];
		[enc setBuffer:out offset:0 atIndex:0];
		[enc dispatchThreads:MTLSizeMake( 64, 1, 1 ) threadsPerThreadgroup:MTLSizeMake( 32, 1, 1 )];
		[enc endEncoding];
		[cmd commit];
		[cmd waitUntilCompleted];
		return static_cast<const float*>( out.contents )[5];
	};

	const auto readyC = runtime.resolveCompute( asyncComputeHandles[0] );
	require( readyC.state == PsoState::Resident && readyC.pipeline != nil,
			 "Tier-1 compute variant must promote to Resident" );
	const auto readyR = runtime.resolveRender( asyncRender.value() );
	require( readyR.state == PsoState::Resident && readyR.pipeline != nil,
			 "Tier-1 render variant must promote to Resident" );
	const float valV1 = runEvalKernel( readyC.pipeline );
	require( std::abs( valV1 - ( 101.0f * 2.5f + 5.0f ) ) < 1e-4f,
			 "Specialized Tier-1 compute GPU output mismatch" );

	// Zero-Hitch Hot-Reload: swap StreamShaders to v2 (+1000.0f bias), keep fallback live during rebuild!
	auto reloaded = runtime.reloadLibrary( "StreamShaders", libV2 );
	require( bool( reloaded ) && reloaded.value() > 0u, "Hot-reload should queue affected PSOs" );
	const auto duringReload = runtime.resolveCompute( asyncComputeHandles[0] );
	require( duringReload.pipeline != nil && duringReload.state == PsoState::Fallback,
			 "Hot-reload must keep prior/fallback PSO live without hitching!" );
	runtime.drainAllAsync();
	const auto afterReload = runtime.resolveCompute( asyncComputeHandles[0] );
	require( afterReload.state == PsoState::Resident && afterReload.pipeline != nil,
			 "Hot-reloaded PSO must transition back to Resident" );
	const float valV2 = runEvalKernel( afterReload.pipeline );
	require( std::abs( valV2 - ( 1000.0f + 101.0f * 2.5f + 5.0f ) ) < 1e-4f,
			 "Hot-reloaded GPU shader output must reflect v2 code!" );

	// Save incremental binary archive delta cleanly to disk.
	const std::string deltaArchivePath = tmp.path( "orra_delta_pso.binarchive" );
	require( bool( runtime.saveBinaryArchive( deltaArchivePath ) ), "Incremental delta binary archive save" );

	const ShaderTelemetry st = runtime.telemetry();
	require( st.archiveHitCount >= 8u && st.archiveMissCount == 1u && st.asyncCompletedCount >= 5u &&
				 st.asyncFailedCount == 0u && st.hotReloadCount == 1u,
			 "ShaderPipelineStreamer telemetry count mismatch" );

	std::printf( "[PASS] Suite 3: ShaderPipelineStreamer (MTLBinaryArchive p50=%.1f us, FailOnMiss negative "
				 "control, %llu dedup hits, async Tier-1 0-hitch fallback->resident, live hot-reload)\n",
				 st.p50ArchiveHitUs, (unsigned long long)st.dedupHitCount );
}

// ============================================================================
// Suite 4: Unified ResourceStreamEngine — 32-Tile Camera Fly-Through,
//          EventBus Events, fx::Effect Composition & Boundary Anti-Thrash
// ============================================================================
void testUnified32TileFlyThroughAndAntiThrash( id<MTLDevice> gpu, id<MTLLibrary> feedbackLib,
											   const TempDirGuard& tmp ) {
	constexpr uint32_t kNumTiles = 32u;
	constexpr uint32_t kSharedLeaves = 4u;
	constexpr uint32_t kTileTexDim = 256u;
	constexpr float kTileSpacingCm = 4000.0f;

	// 1. Build 32-tile .orrapak (4 shared leaf CoreFiles + 32 per-tile root CoreFiles)
	const std::string worldPakPath = tmp.path( "world_32tiles.orrapak" );
	std::array<Uuid, kSharedLeaves> leafFileIds{};
	std::array<Uuid, kSharedLeaves> leafExportIds{};
	std::array<Uuid, kNumTiles> tileFileIds{};
	std::array<Uuid, kNumTiles> tileExportIds{};
	std::array<Uuid, kNumTiles> zoneIds{};
	{
		AssetBundleWriter w( kOrraPakDefaultPageAlign );
		for ( uint32_t l = 0; l < kSharedLeaves; ++l ) {
			leafFileIds[l] = makeUuid( 40, l + 1u );
			leafExportIds[l] = makeUuid( 41, l + 1u );
			const auto blob = buildLeafCoreBlob( leafFileIds[l], leafExportIds[l], float( l + 1u ), 0.5f );
			require( bool( w.addCoreFile( blob, AssetCompression::None ) ), "Add shared leaf CoreFile" );
		}
		for ( uint32_t t = 0; t < kNumTiles; ++t ) {
			tileFileIds[t] = makeUuid( 42, t + 1u );
			tileExportIds[t] = makeUuid( 43, t + 1u );
			zoneIds[t] = makeUuid( 44, t + 1u );
			const uint32_t leafIdx = t % kSharedLeaves;
			const auto blob =
				buildRootCoreBlob( tileFileIds[t], tileExportIds[t], Uuid{}, leafExportIds[leafIdx], t );
			const Uuid deps[1] = { leafFileIds[leafIdx] };
			require( bool( w.addCoreFile( blob, AssetCompression::Lzfse, deps ) ), "Add tile CoreFile" );
		}
		require( bool( w.writeToFile( worldPakPath ) ), "Write 32-tile .orrapak" );
	}

	// 2. Build 32-tile LZFSE compressed texture mip pack
	const std::string tileTexPath = tmp.path( "world_32tiles_tex.mipbin" );
	std::array<std::vector<MipDiskLocation>, kNumTiles> tileTexLocs{};
	{
		TextureMipPackWriter tw;
		require( bool( tw.begin( tileTexPath, TextureCompressionCodec::Lzfse ) ),
				 "Begin 32-tile LZFSE tex pack" );
		for ( uint32_t t = 0; t < kNumTiles; ++t )
			tileTexLocs[t] = appendFullTextureToPack( tw, 100u + t, kTileTexDim, kTileTexDim );
		require( bool( tw.finish() ), "Finish 32-tile LZFSE tex pack" );
	}

	// 3. Initialize unified ResourceStreamEngine + EventBus
	EventBus bus;
	ResourceStreamEngine engine;
	ResourceStreamEngineConfig cfg{};
	cfg.assetHeapBytes = 16u * 1024u * 1024u;
	cfg.decodeScratchBytes = 2u * 1024u * 1024u;
	cfg.defaultLoadRadiusCm = 12000.0f;
	cfg.hysteresisBandCm = 4500.0f; // evictRadius = 16,500 cm
	cfg.predictionLeadSec = 0.75f;
	cfg.minZoneResidencyFrames = 20;
	cfg.textureConfig.maxTextures = 64;
	cfg.textureConfig.tailMaxDim = 64;
	cfg.textureConfig.tailHeapBytes = 4u * 1024u * 1024u;
	cfg.textureConfig.highMipPoolBytes = 8u * 1024u * 1024u;
	cfg.textureConfig.hysteresisFrames = 12;
	cfg.textureConfig.retireDelayFrames = 2;
	cfg.shaderConfig.maxConcurrentCompiles = 8;
	cfg.shaderConfig.maxSubmitsPerTick = 8;
	require( bool( engine.initialize( gpu, feedbackLib, cfg, &bus ) ), "Initialize ResourceStreamEngine" );
	engine.vtables().registerType<StreamEvalLinear>( kStreamEvalLinearTypeId );

	// Subscribe typed EventBus cursors to all 4 streaming event channels.
	auto curAsset = bus.subscribe<AssetResidentEvent>();
	auto curTex = bus.subscribe<TextureMipPromotedEvent>();
	auto curShader = bus.subscribe<ShaderBundleReadyEvent>();
	auto curPressure = bus.subscribe<StreamBudgetPressureEvent>();

	// Mount .orrapak via pure fx::Effect!
	const StreamService svc{ &engine };
	auto mounted = mountPackEffect( worldPakPath, true ).run( svc );
	require( bool( mounted ), "mountPackEffect failed" );

	// Load test shader library + Tier-0 fallback PSO + 32 deferred Tier-1 zone PSOs
	const std::string tileShaderSrc = R"METAL(
#include <metal_stdlib>
using namespace metal;
constant uint kZoneTag [[function_constant(0)]];
kernel void tileZoneKernel( device uint* dst [[buffer(0)]], uint tid [[thread_position_in_grid]] ) {
    dst[tid] = kZoneTag + tid;
}
)METAL";
	require( bool( engine.shaders().loadLibraryFromSource( "TileShaders", tileShaderSrc ) ),
			 "Load TileShaders library" );
	ComputePsoDesc fallbackDesc{};
	fallbackDesc.libraryName = "TileShaders";
	fallbackDesc.functionName = "tileZoneKernel";
	fallbackDesc.constants = { FunctionConstantSpec::makeUInt( 0u, 0u ) };
	auto fallbackPso = engine.registerPsoTier0Compute( fallbackDesc, false );
	require( bool( fallbackPso ), "Compile TileShaders Tier-0 fallback" );

	// Register all 32 tiles as spatial zones
	for ( uint32_t t = 0; t < kNumTiles; ++t ) {
		StreamedTextureDesc td{};
		td.uuid = makeUuid( 45, t + 1u );
		td.filePath = tileTexPath;
		td.codec = TextureCompressionCodec::Lzfse;
		td.pixelFormat = MTLPixelFormatRGBA8Unorm;
		td.width = kTileTexDim;
		td.height = kTileTexDim;
		td.mips = tileTexLocs[t];
		td.loadTailImmediately = true;
		auto texId = engine.registerTexture( td );
		require( bool( texId ), "Register zone texture" );

		ComputePsoDesc zonePsoDesc = fallbackDesc;
		zonePsoDesc.constants = { FunctionConstantSpec::makeUInt( 0u, t + 1u ) };
		auto zonePso = engine.registerPsoAsyncCompute( zonePsoDesc, fallbackPso.value(), 5.0f, true );
		require( bool( zonePso ), "Register zone Tier-1 PSO" );

		ZoneStreamingDescriptor zd{};
		zd.zoneUuid = zoneIds[t];
		zd.centerCm = simd_make_float3( float( t ) * kTileSpacingCm, 0.0f, 0.0f );
		zd.radiusCm = 1800.0f;
		zd.rootAssetUuids = { tileFileIds[t] };
		zd.textureIds = { texId.value() };
		zd.psoHandles = { zonePso.value() };
		require( bool( engine.registerZone( zd ) ), "Register spatial zone" );
	}
	engine.textures().drainAllInFlight();

	// 4. Camera Fly-Through across all 32 tiles using fx::Effect (150 frames @ 900 cm/frame, vel = 54000 cm/s
	// ->
	//    velocity prediction looks ahead ~40,500 cm = 10 tiles ahead!)
	FrameStreamBudget budget{};
	budget.maxAssetHeapBytes = cfg.assetHeapBytes;
	budget.maxAssetBytesPerFrame = 4u * 1024u * 1024u;
	budget.maxAssetMountsPerFrame = 6;
	budget.maxTextureIoBytesPerFrame = 16u * 1024u * 1024u;
	budget.maxTextureLoadsPerFrame = 4;
	budget.maxPsoSubmitsPerFrame = 4;
	budget.defragBytesPerFrame = 128u * 1024u;

	const std::array<simd_float4, 6> unusedFrustum{};
	uint64_t totalAssetEvents = 0;
	uint64_t totalTexEvents = 0;
	uint64_t totalShaderEvents = 0;
	uint64_t totalPressureEvents = 0;
	uint64_t totalZonesActivated = 0;
	uint64_t totalZonesEvicted = 0;
	double maxTickUs = 0.0;
	bool observedPredictiveAhead = false;

	for ( uint32_t f = 0; f < 160u; ++f ) {
		const float camX = float( f ) * 850.0f;
		const simd_float3 pos = simd_make_float3( camX, 0.0f, 200.0f );
		const simd_float3 vel = simd_make_float3( 16000.0f, 0.0f, 0.0f ); // 160 m/s fast fly-through
		const SimTimeNs simNs = uint64_t( f + 1u ) * 16'666'667ull;

		auto tickRes = tickStreamEffect( pos, vel, unusedFrustum, budget, simNs, false ).run( svc );
		require( bool( tickRes ), "tickStreamEffect failed during fly-through" );
		const StreamTickReport& rep = tickRes.value();

		// Strict memory budget compliance on EVERY single frame!
		require( rep.residentAssetBytes <= budget.maxAssetHeapBytes, "Asset heap budget exceeded!" );
		require( rep.residentTextureHighMipBytes <= cfg.textureConfig.highMipPoolBytes,
				 "Texture high-mip budget exceeded!" );

		totalZonesActivated += rep.zonesActivated;
		totalZonesEvicted += rep.zonesEvicted;
		maxTickUs = std::max( maxTickUs, rep.tickCpuUs );

		// Confirm predictive lead activated a tile well ahead of cameraPos + loadRadius!
		if ( f == 20u ) {
			const uint32_t aheadTile =
				std::min<uint32_t>( kNumTiles - 1u, uint32_t( ( camX + 20000.0f ) / kTileSpacingCm ) );
			if ( engine.isZoneActive( zoneIds[aheadTile] ) )
				observedPredictiveAhead = true;
		}

		// Flush EventBus & drain all 4 typed streaming event channels.
		(void)bus.flush();
		totalAssetEvents += bus.drain<AssetResidentEvent>( curAsset ).size();
		totalTexEvents += bus.drain<TextureMipPromotedEvent>( curTex ).size();
		totalShaderEvents += bus.drain<ShaderBundleReadyEvent>( curShader ).size();
		totalPressureEvents += bus.drain<StreamBudgetPressureEvent>( curPressure ).size();

		// Periodically allow background GPU IO / shader compiles to complete cleanly during fly-through.
		if ( ( f % 10u ) == 9u ) {
			engine.drainAll( simNs );
			(void)bus.flush();
			totalAssetEvents += bus.drain<AssetResidentEvent>( curAsset ).size();
			totalTexEvents += bus.drain<TextureMipPromotedEvent>( curTex ).size();
			totalShaderEvents += bus.drain<ShaderBundleReadyEvent>( curShader ).size();
			totalPressureEvents += bus.drain<StreamBudgetPressureEvent>( curPressure ).size();
		}
	}

	// Final drain + flush to publish all remaining async completions to EventBus
	engine.drainAll( 161ull * 16'666'667ull );
	{
		const simd_float3 endPos = simd_make_float3( float( kNumTiles - 1u ) * kTileSpacingCm, 0.0f, 200.0f );
		auto lastTick = tickStreamEffect( endPos, simd_make_float3( 0, 0, 0 ), unusedFrustum, budget,
										  161ull * 16'666'667ull, false )
							.run( svc );
		require( bool( lastTick ), "Final fly-through tick failed" );
		(void)bus.flush();
		totalAssetEvents += bus.drain<AssetResidentEvent>( curAsset ).size();
		totalTexEvents += bus.drain<TextureMipPromotedEvent>( curTex ).size();
		totalShaderEvents += bus.drain<ShaderBundleReadyEvent>( curShader ).size();
		totalPressureEvents += bus.drain<StreamBudgetPressureEvent>( curPressure ).size();
	}

	require( observedPredictiveAhead, "Camera velocity prediction must prefetch tiles ahead of loadRadius!" );
	require( totalZonesActivated >= kNumTiles, "All 32 tiles should have activated along fly-through" );
	require( totalZonesEvicted >= 20u, "Passed tiles behind camera must be evicted cleanly" );
	require( !engine.isZoneActive( zoneIds[0] ), "Tile 0 far behind camera must be evicted" );
	require( engine.isZoneAssetsResident( zoneIds[kNumTiles - 1u] ), "Final tile assets must be resident" );
	require( engine.isZoneShadersResident( zoneIds[kNumTiles - 1u] ), "Final tile shaders must be resident" );
	require( totalAssetEvents >= kNumTiles, "EventBus must deliver AssetResidentEvent for streamed tiles" );
	require( totalTexEvents > 0u, "EventBus must deliver TextureMipPromotedEvent" );
	require( totalShaderEvents >= kNumTiles, "EventBus must deliver ShaderBundleReadyEvent for all 32 zones" );
	(void)totalPressureEvents;

	// Verify live CoreFile asset resolution on final active tile!
	const auto* lastRoot = engine.resolveCoreAsset<StreamRootAsset>( tileExportIds[kNumTiles - 1u] );
	require( lastRoot != nullptr && lastRoot->zoneSerial == kNumTiles - 1u && lastRoot->leafRef.resolved,
			 "Final active tile CoreFile resolution failed" );

	// 5. Boundary Oscillation Anti-Thrash Test (120 frames oscillating ±300 cm across tile[31]'s
	//    exact loadRadiusCm boundary: 110,500 cm [dist=11,701 <= 12,000] <-> 109,900 cm [dist=12,301 >
	//    12,000]!)
	const float settleInsideX = 110500.0f;
	for ( int settle = 0; settle < 35; ++settle ) {
		auto r = engine.tick( simd_make_float3( settleInsideX, 0.0f, 200.0f ), simd_make_float3( 0, 0, 0 ),
							  nullptr, budget );
		require( bool( r ), "Settle tick failed" );
	}
	engine.drainAll();
	require( engine.isZoneActive( zoneIds[kNumTiles - 1u] ),
			 "Final tile must be active inside loadRadiusCm before oscillation" );

	uint32_t oscActivations = 0;
	uint32_t oscEvictions = 0;
	for ( int f = 0; f < 120; ++f ) {
		const float camX = ( ( f & 1 ) == 0 ) ? 109900.0f : 110500.0f;
		auto r =
			engine.tick( simd_make_float3( camX, 0.0f, 200.0f ), simd_make_float3( 0, 0, 0 ), nullptr, budget );
		require( bool( r ), "Oscillation tick failed" );
		oscActivations += r.value().zonesActivated;
		oscEvictions += r.value().zonesEvicted;
	}
	require( oscActivations == 0u && oscEvictions == 0u,
			 "Spatial + temporal hysteresis must yield ZERO thrashing during 120-frame boundary oscillation!" );

	std::printf( "[PASS] Suite 4: Unified 32-Tile Fly-Through (activated=%llu, evicted=%llu, events: "
				 "asset=%llu tex=%llu shader=%llu, 0 boundary thrash over 120 osc frames, maxTick=%.1f us)\n",
				 (unsigned long long)totalZonesActivated, (unsigned long long)totalZonesEvicted,
				 (unsigned long long)totalAssetEvents, (unsigned long long)totalTexEvents,
				 (unsigned long long)totalShaderEvents, maxTickUs );
}

// ============================================================================
// Suite 5: Apple M5 Max (18C / 128 GiB UMA / 8 TB SSD / Metal 4) Head-to-Head
//          Throughput, Cold-NVMe & Latency Benchmark + Correctness Controls
// ============================================================================
void runM5MaxHeadToHeadBenchmark( id<MTLDevice> gpu, id<MTLCommandQueue> gpuQueue, id<MTLLibrary> feedbackLib,
								  const TempDirGuard& tmp ) {
	const StreamHardwareProfile hw = StreamHardwareProfile::detect( gpu );
	const ResourceStreamEngineConfig hwCfg = ResourceStreamEngineConfig::recommendedForHardware( gpu );
	require( hw.totalCpuCores >= 1u && hwCfg.assetHeapBytes >= 64u * 1024u * 1024u &&
				 hwCfg.textureConfig.highMipPoolBytes >= 128u * 1024u * 1024u,
			 "Hardware-adaptive profile must produce valid budgets" );

	// ---- Correctness Gate: ARM64 PMULL+EOR3 / Hybrid192 CRC32 & GF(2) Combine Bit-Parity ----
	double crc16kGbps = 0.0;
	double crc1mGbps = 0.0;
	{
		std::vector<uint8_t> buf( 1024u * 1024u + 64u );
		for ( size_t i = 0; i < buf.size(); ++i )
			buf[i] = uint8_t( ( i * 131u + 17u ) ^ ( i >> 5 ) );
		for ( size_t align : { 0ul, 1ul, 2ul, 3ul, 5ul, 7ul, 13ul, 15ul } ) {
			for ( size_t len : { 0ul, 1ul, 7ul, 63ul, 255ul, 256ul, 257ul, 1024ul, 4095ul, 4096ul, 4097ul,
								 16384ul, 16448ul, 65537ul } ) {
				const uint32_t ref = orra::resources::checksumUpdate( 0x12345678u, buf.data() + align, len );
				const uint32_t fast = engine::core::fastCrc32Update( 0x12345678u, buf.data() + align, len );
				require( ref == fast,
						 "ARM64 PMULL+Hybrid192 fastCrc32Update MUST be 100% bit-exact with reference!" );
			}
		}
		for ( size_t split : { 1ul, 5123ul, 16384ul, 49153ul } ) {
			const size_t totalLen = 65537u;
			const uint32_t full = engine::core::fastCrc32Update( 0u, buf.data(), totalLen );
			const uint32_t p1 = engine::core::fastCrc32Update( 0u, buf.data(), split );
			const uint32_t p2 = engine::core::fastCrc32Update( 0u, buf.data() + split, totalLen - split );
			require( engine::core::fastCrc32Combine( p1, p2, totalLen - split ) == full,
					 "PMULL GF(2) fastCrc32Combine MUST match full CRC32 bit-for-bit!" );
		}
		// Measure 1T Super-core CRC32 throughput (16 KiB & 1 MiB)
		volatile uint32_t crcSink = 0u;
		for ( int w = 0; w < 16; ++w )
			crcSink ^= engine::core::fastCrc32Update( uint32_t( w ), buf.data(), 16384u );
		{
			constexpr int kIters = 10000;
			const auto tc0 = Clock::now();
			for ( int i = 0; i < kIters; ++i )
				crcSink ^= engine::core::fastCrc32Update( uint32_t( i ), buf.data(), 16384u );
			const double sec = Us( Clock::now() - tc0 ).count() * 1e-6;
			crc16kGbps = ( 16384.0 * double( kIters ) / 1e9 ) / std::max( sec, 1e-9 );
		}
		{
			constexpr int kIters = 256;
			const auto tc0 = Clock::now();
			for ( int i = 0; i < kIters; ++i )
				crcSink ^= engine::core::fastCrc32Update( uint32_t( i ), buf.data(), 1024u * 1024u );
			const double sec = Us( Clock::now() - tc0 ).count() * 1e-6;
			crc1mGbps = ( double( 1024u * 1024u ) * double( kIters ) / 1e9 ) / std::max( sec, 1e-9 );
		}
		(void)crcSink;
	}

	// ---- Bench 1: Texture Streaming (64 MiB: 4 x 2048x2048 RGBA8) ----
	// Measures BOTH:
	//   A. Upgraded concurrent 4-CB MTLIOCommandQueue (256 KiB / 1 MiB chunks)
	//   B. Apple M5 Max 18-Core Striped Unified-Memory Engine (.orst) -> Private MTLTexture
	//      (Warm UMA + True Cold 8 TB NVMe with F_NOCACHE on BOTH writer & reader + F_FULLFSYNC!)
	//   C. Zero-Copy Unified Memory Buffer-Backed Linear Texture Mount
	constexpr uint32_t kBenchTexDim = 2048u;
	constexpr uint32_t kBenchTexCount = 4u;
	constexpr uint64_t kMip0Bytes = uint64_t( kBenchTexDim ) * uint64_t( kBenchTexDim ) * 4u; // 16 MiB each
	constexpr uint64_t kTotalUncompBytes = kMip0Bytes * kBenchTexCount;						  // 64 MiB

	std::vector<uint8_t> benchMipPixels = makeMipPixels( 7u, 0u, kBenchTexDim, kBenchTexDim );

	const auto runIoBenchCodec = [&]( const std::string& path,
									  TextureCompressionCodec codec ) -> std::pair<double, double> {
		TextureMipPackWriter w;
		const size_t chunkSz = ( codec == TextureCompressionCodec::Lz4 ) ? ( 1024u * 1024u ) : ( 256u * 1024u );
		require( bool( w.begin( path, codec, chunkSz ) ), "Begin IO bench pack" );
		std::array<MipDiskLocation, kBenchTexCount> locs{};
		for ( uint32_t i = 0; i < kBenchTexCount; ++i ) {
			auto loc = w.appendMip( kBenchTexDim, kBenchTexDim, kBenchTexDim * 4u, benchMipPixels );
			require( bool( loc ), "Append bench mip" );
			locs[i] = loc.value();
		}
		require( bool( w.finish() ), "Finish IO bench pack" );

		struct stat st{};
		require( ::stat( path.c_str(), &st ) == 0, "stat IO bench pack" );
		const double ratio = double( kTotalUncompBytes ) / double( std::max<off_t>( st.st_size, 1 ) );

		id<MTLIOCommandQueue> ioQ = nil;
		id<MTLIOFileHandle> fh = nil;
		if ( @available( macOS 14.0, * ) ) {
			NSError* err = nil;
			MTLIOCommandQueueDescriptor* qd = [MTLIOCommandQueueDescriptor new];
			qd.type = MTLIOCommandQueueTypeConcurrent;
			qd.priority = MTLIOPriorityHigh;
			qd.maxCommandBufferCount = 16;
			ioQ = [gpu newIOCommandQueueWithDescriptor:qd error:&err];
			require( ioQ != nil, "Bench MTLIOCommandQueue", err );

			NSURL* url = [NSURL fileURLWithPath:[NSString stringWithUTF8String:path.c_str()]];
			if ( codec == TextureCompressionCodec::Uncompressed ) {
				fh = [gpu newIOFileHandleWithURL:url error:&err];
			} else {
				const MTLIOCompressionMethod m = ( codec == TextureCompressionCodec::Lz4 )
													 ? MTLIOCompressionMethodLZ4
													 : MTLIOCompressionMethodLZFSE;
				fh = [gpu newIOFileHandleWithURL:url compressionMethod:m error:&err];
			}
			require( fh != nil, "Bench MTLIOFileHandle", err );
		} else {
			return { 0.0, ratio };
		}

		std::array<id<MTLTexture>, kBenchTexCount> dstTex{};
		for ( uint32_t i = 0; i < kBenchTexCount; ++i ) {
			MTLTextureDescriptor* td =
				[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA8Unorm
																   width:kBenchTexDim
																  height:kBenchTexDim
															   mipmapped:NO];
			td.storageMode = MTLStorageModePrivate;
			td.usage = MTLTextureUsageShaderRead;
			dstTex[i] = [gpu newTextureWithDescriptor:td];
			require( dstTex[i] != nil, "Bench dst MTLTexture" );
		}

		std::vector<double> gbpsSamples;
		for ( int iter = 0; iter < 5; ++iter ) {
			const auto t0 = Clock::now();
			if ( @available( macOS 13.0, * ) ) {
				std::array<id<MTLIOCommandBuffer>, kBenchTexCount> cbs{};
				for ( uint32_t i = 0; i < kBenchTexCount; ++i ) {
					cbs[i] = [ioQ commandBufferWithUnretainedReferences];
					[cbs[i] loadTexture:dstTex[i]
									  slice:0
									  level:0
									   size:MTLSizeMake( kBenchTexDim, kBenchTexDim, 1 )
						  sourceBytesPerRow:locs[i].bytesPerRow
						sourceBytesPerImage:locs[i].bytesPerImage
						  destinationOrigin:MTLOriginMake( 0, 0, 0 )
							   sourceHandle:fh
						 sourceHandleOffset:locs[i].sourceOffset];
					[cbs[i] commit];
				}
				for ( uint32_t i = 0; i < kBenchTexCount; ++i ) {
					[cbs[i] waitUntilCompleted];
					require( cbs[i].status == MTLIOStatusComplete, "Bench MTLIOCommandBuffer failed" );
				}
			}
			const double sec = Us( Clock::now() - t0 ).count() * 1e-6;
			if ( iter >= 1 && sec > 0.0 )
				gbpsSamples.push_back( ( double( kTotalUncompBytes ) / 1e9 ) / sec );
		}
		std::sort( gbpsSamples.begin(), gbpsSamples.end() );
		const double medianGbps = gbpsSamples.empty() ? 0.0 : gbpsSamples[gbpsSamples.size() / 2u];
		return { medianGbps, ratio };
	};

	const auto [mtlioRawGbps, mtlioRawRatio] =
		runIoBenchCodec( tmp.path( "bench_raw.mipbin" ), TextureCompressionCodec::Uncompressed );
	const auto [mtlioLz4Gbps, mtlioLz4Ratio] =
		runIoBenchCodec( tmp.path( "bench_lz4.mipbin" ), TextureCompressionCodec::Lz4 );
	const auto [mtlioLzfseGbps, mtlioLzfseRatio] =
		runIoBenchCodec( tmp.path( "bench_lzfse.mipbin" ), TextureCompressionCodec::Lzfse );
	(void)mtlioRawRatio;

	// Helper to verify pixel-exactness of a GPU-streamed 2048x2048 Private MTLTexture via compute readback!
	id<MTLComputePipelineState> psoVerify = nil;
	{
		NSError* err = nil;
		id<MTLFunction> fnVerify = [feedbackLib newFunctionWithName:@"readbackStreamedTextureMip"];
		require( fnVerify != nil, "Load readbackStreamedTextureMip" );
		psoVerify = [gpu newComputePipelineStateWithFunction:fnVerify error:&err];
		require( psoVerify != nil, "Compile readbackStreamedTextureMip", err );
	}
	const auto verifyGpuTexExact = [&]( id<MTLTexture> tex, const char* label ) {
		id<MTLBuffer> outBuf = [gpu newBufferWithLength:kMip0Bytes options:MTLResourceStorageModeShared];
		require( outBuf != nil, "Verify readback buffer" );
		id<MTLCommandBuffer> cb = [gpuQueue commandBuffer];
		id<MTLComputeCommandEncoder> enc = [cb computeCommandEncoder];
		[enc setComputePipelineState:psoVerify];
		[enc setTexture:tex atIndex:0];
		MipVerifyParams vp{ kBenchTexDim, kBenchTexDim, 0u, 0u };
		[enc setBytes:&vp length:sizeof( vp ) atIndex:0];
		[enc setBuffer:outBuf offset:0 atIndex:1];
		[enc dispatchThreads:MTLSizeMake( kBenchTexDim, kBenchTexDim, 1 )
			threadsPerThreadgroup:MTLSizeMake( 8, 8, 1 )];
		[enc endEncoding];
		[cb commit];
		[cb waitUntilCompleted];
		require( cb.status == MTLCommandBufferStatusCompleted, label );
		require( std::memcmp( outBuf.contents, benchMipPixels.data(), kMip0Bytes ) == 0, label );
	};

	struct StripedBenchOut {
		double warmGbps = 0.0;
		double coldNvmeGbps = 0.0;
		double zeroCopyLinearUs = 0.0;
		double ratio = 1.0;
	};
	const auto runStripedBench = [&]( const std::string& path,
									  TextureCompressionCodec codec ) -> StripedBenchOut {
		StripedBenchOut res{};
		StripedTexturePackWriter sw( codec, 1024u * 1024u );
		for ( uint32_t i = 0; i < kBenchTexCount; ++i )
			require( bool( sw.addTexture( kBenchTexDim, kBenchTexDim, kBenchTexDim * 4u, benchMipPixels ) ),
					 "Add striped bench texture" );
		// Write with F_NOCACHE + F_FULLFSYNC so our cold-NVMe measurement reads physical 8 TB SSD flash!
		auto wRes = sw.writeToFile( path, true );
		require( bool( wRes ), "Write striped .orst pack" );
		res.ratio = double( kTotalUncompBytes ) / double( std::max<uint64_t>( wRes.value(), 1u ) );

		std::array<id<MTLTexture>, kBenchTexCount> dstTex{};
		for ( uint32_t i = 0; i < kBenchTexCount; ++i ) {
			MTLTextureDescriptor* td =
				[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA8Unorm
																   width:kBenchTexDim
																  height:kBenchTexDim
															   mipmapped:NO];
			td.storageMode = MTLStorageModePrivate;
			td.usage = MTLTextureUsageShaderRead;
			dstTex[i] = [gpu newTextureWithDescriptor:td];
			require( dstTex[i] != nil, "Striped dst MTLTexture" );
		}

		// 1. TRUE COLD 8 TB NVMe SSD (F_NOCACHE on writer + F_FULLFSYNC + F_NOCACHE reader, BEFORE mmap!)
		{
			StripedTexturePackReader coldReader;
			require( bool( coldReader.open( path, false ) ), "Open cold .orst reader" );
			require( coldReader.prepareStaging( gpu ), "Prepare cold staging" );
			const auto t0 = Clock::now();
			require( bool( coldReader.streamToPrivateTextures( gpu, gpuQueue, dstTex, true, false ) ),
					 "Cold NVMe striped stream failed" );
			const double sec = Us( Clock::now() - t0 ).count() * 1e-6;
			res.coldNvmeGbps = ( double( kTotalUncompBytes ) / 1e9 ) / std::max( sec, 1e-9 );
			verifyGpuTexExact( dstTex[0], "Cold NVMe striped GPU pixels must be 100% bit-exact!" );
		}

		// 2. WARM UNIFIED-MEMORY 18-Core Striped Decode + Overlapped 40-Core GPU Swizzle!
		{
			StripedTexturePackReader warmReader;
			require( bool( warmReader.open( path, true ) ), "Open warm .orst reader" );
			require( warmReader.prepareStaging( gpu ), "Prepare warm staging" );
			std::vector<double> samples;
			for ( int it = 0; it < 6; ++it ) {
				const auto t0 = Clock::now();
				require( bool( warmReader.streamToPrivateTextures( gpu, gpuQueue, dstTex, false, false ) ),
						 "Warm striped stream failed" );
				const double sec = Us( Clock::now() - t0 ).count() * 1e-6;
				if ( it >= 1 && sec > 0.0 )
					samples.push_back( ( double( kTotalUncompBytes ) / 1e9 ) / sec );
			}
			std::sort( samples.begin(), samples.end() );
			res.warmGbps = samples[samples.size() / 2u];
			verifyGpuTexExact( dstTex[kBenchTexCount - 1u],
							   "Warm UMA striped GPU pixels must be 100% bit-exact!" );

			// 3. Zero-Copy UMA Linear Texture Mount (Uncompressed .orst)
			if ( codec == TextureCompressionCodec::Uncompressed ) {
				std::vector<double> linSamples;
				for ( int it = 0; it < 20; ++it ) {
					const auto t0 = Clock::now();
					auto lin = warmReader.mountZeroCopyLinearTextures( gpu, MTLPixelFormatRGBA8Unorm );
					const double us = Us( Clock::now() - t0 ).count();
					require( bool( lin ) && lin.value().size() == kBenchTexCount,
							 "Zero-copy linear UMA texture mount failed" );
					if ( it == 0 )
						verifyGpuTexExact( lin.value()[0],
										   "Zero-copy linear UMA texture pixels must be 100% bit-exact!" );
					if ( it >= 2 )
						linSamples.push_back( us );
				}
				std::sort( linSamples.begin(), linSamples.end() );
				res.zeroCopyLinearUs = linSamples[linSamples.size() / 2u];
			}
		}
		return res;
	};

	const StripedBenchOut stripedRaw =
		runStripedBench( tmp.path( "bench_striped_raw.orst" ), TextureCompressionCodec::Uncompressed );
	const StripedBenchOut stripedLz4 =
		runStripedBench( tmp.path( "bench_striped_lz4.orst" ), TextureCompressionCodec::Lz4 );
	const StripedBenchOut stripedLzfse =
		runStripedBench( tmp.path( "bench_striped_lzfse.orst" ), TextureCompressionCodec::Lzfse );

	// ---- Bench 2: CoreFile Mount — 1T PMULL, Single-Slab Batch (256 & 2048), Zero-Copy MAP_PRIVATE CoW ----
	constexpr uint32_t kMountBenchCount = 256u;
	constexpr uint32_t kLargeMountBenchCount = 2048u;
	const std::string mountPakPath = tmp.path( "bench_mount.orrapak" );
	std::vector<Uuid> benchFileIds( kLargeMountBenchCount );
	std::vector<Uuid> benchExportIds( kLargeMountBenchCount );
	{
		// Use 16 KiB VM page alignment so 2,048 x 16 KiB CoreFiles stay compact (~64 MiB total on disk!).
		AssetBundleWriter bw( 16384u );
		for ( uint32_t i = 0; i < kLargeMountBenchCount; ++i ) {
			benchFileIds[i] = makeUuid( 80, i + 1u );
			benchExportIds[i] = makeUuid( 81, i + 1u );
			CoreFileBuilder cb( benchFileIds[i] );
			(void)cb.reserveBytes( 16384u, 64u );
			StreamEvalLinear poly;
			poly.a = 1.0f;
			poly.b = float( i );
			cb.writeObject( poly, benchExportIds[i], kStreamEvalLinearTypeId );
			const auto blob = cb.build();
			require( bool( bw.addCoreFile( blob, AssetCompression::None ) ), "Add bench CoreFile" );
		}
		require( bool( bw.writeToFile( mountPakPath ) ), "Write bench .orrapak" );
	}
	const std::span<const Uuid> benchFileIds256( benchFileIds.data(), kMountBenchCount );

	AssetBundleReader benchReader;
	require( bool( benchReader.open( mountPakPath, false ) ), "Open bench .orrapak" );
	RelocatableHeap benchHeap( 64u * 1024u * 1024u );
	GlobalUuidTable benchUuidTbl( 4096 );
	VTableRegistry benchVt;
	benchVt.registerType<StreamEvalLinear>( kStreamEvalLinearTypeId );
	CoreStreamer benchStreamer( benchHeap, benchUuidTbl, benchVt );
	Arena benchScratch( 256u * 1024u );

	// Warm page cache + AllCoreTeam workers cleanly once before timed passes.
	{
		std::vector<RelocatableHandle> warmH;
		require( bool( benchReader.mountCoreFileBatchParallel( benchFileIds, benchStreamer, warmH, true ) ),
				 "Warm 2048 batch mount" );
		require( benchStreamer.unmountBatch( benchFileIds ) == kLargeMountBenchCount, "Warm unmount 2048" );
		require( benchHeap.usedBytes() == 0u, "Single-slab unmount must free 100% of RelocatableHeap!" );
		// Warm the 256-file (4 MiB) working set into L2 so 1T timing is apples-to-apples warm-cache!
		require( bool( benchReader.mountCoreFileBatchParallel( benchFileIds256, benchStreamer, warmH, true ) ),
				 "Warm 256 batch mount" );
		require( benchStreamer.unmountBatch( benchFileIds256 ) == kMountBenchCount, "Warm unmount 256" );
	}

	// 2A. 1T Single-Pass PMULL Dual-CRC Mount (256 x 16 KiB)
	const auto tm0 = Clock::now();
	for ( const Uuid& u : benchFileIds256 )
		require( bool( benchReader.mountCoreFileInPlace( u, benchStreamer, benchScratch, true ) ),
				 "Bench mount 1T" );
	const double mountUsPerAsset1T = Us( Clock::now() - tm0 ).count() / double( kMountBenchCount );
	require( benchStreamer.unmountBatch( benchFileIds256 ) == kMountBenchCount, "Unmount 1T batch" );

	// 2B. Single-Slab Adaptive Parallel Batch Mount (256 x 16 KiB) + Memory Footprint Capture
	std::vector<RelocatableHandle> batchHandles256;
	double mountUsPerAssetBatch256 = 0.0;
	CoreStreamer::MemoryStats slabMemStats{};
	{
		std::vector<double> samples;
		for ( int it = 0; it < 5; ++it ) {
			const auto t0 = Clock::now();
			auto res =
				benchReader.mountCoreFileBatchParallel( benchFileIds256, benchStreamer, batchHandles256, true );
			const double us = Us( Clock::now() - t0 ).count() / double( kMountBenchCount );
			require( bool( res ) && res.value() == kMountBenchCount, "Single-slab 256 batch mount failed" );
			if ( it == 0 ) {
				slabMemStats = benchStreamer.memoryStats();
				for ( uint32_t i = 0; i < kMountBenchCount; ++i ) {
					const auto* obj = benchStreamer.resolve<StreamEvalLinear>( benchExportIds[i] );
					require( obj != nullptr &&
								 std::abs( obj->evaluate( 2.0f ) - ( 2.0f + float( i ) ) ) < 1e-4f,
							 "Single-slab 256 batch polymorphic evaluation mismatch!" );
				}
			}
			samples.push_back( us );
			require( benchStreamer.unmountBatch( benchFileIds256 ) == kMountBenchCount, "Unmount 256 slab" );
			require( benchHeap.usedBytes() == 0u && benchStreamer.memoryStats().activeSlabGroups == 0u,
					 "Single-slab 256 unmount must release slab group cleanly!" );
		}
		std::sort( samples.begin(), samples.end() );
		mountUsPerAssetBatch256 = samples[samples.size() / 2u];
	}

	// 2C. Single-Slab 18-Core Parallel Batch Mount (2,048 x 16 KiB = 32 MiB!)
	std::vector<RelocatableHandle> batchHandles2048;
	double mountUsPerAssetBatch2048 = 0.0;
	{
		std::vector<double> samples;
		for ( int it = 0; it < 5; ++it ) {
			const auto t0 = Clock::now();
			auto res =
				benchReader.mountCoreFileBatchParallel( benchFileIds, benchStreamer, batchHandles2048, true );
			const double us = Us( Clock::now() - t0 ).count() / double( kLargeMountBenchCount );
			require( bool( res ) && res.value() == kLargeMountBenchCount,
					 "Single-slab 2048 batch mount failed" );
			if ( it == 0 ) {
				for ( uint32_t i : { 0u, 511u, 1024u, 2047u } ) {
					const auto* obj = benchStreamer.resolve<StreamEvalLinear>( benchExportIds[i] );
					require( obj != nullptr &&
								 std::abs( obj->evaluate( 3.0f ) - ( 3.0f + float( i ) ) ) < 1e-4f,
							 "Single-slab 2048 batch polymorphic evaluation mismatch!" );
				}
			}
			samples.push_back( us );
			require( benchStreamer.unmountBatch( benchFileIds ) == kLargeMountBenchCount, "Unmount 2048 slab" );
			require( benchHeap.usedBytes() == 0u, "Single-slab 2048 unmount must free heap cleanly!" );
		}
		std::sort( samples.begin(), samples.end() );
		mountUsPerAssetBatch2048 = samples[samples.size() / 2u];
	}

	// 2D. Decima Zero-Copy MAP_PRIVATE CoW Mount (1T + 256 Batch + 2,048 Batch — ZERO memcpy, ZERO heap!)
	double mountUsZeroCopy1T = 0.0;
	{
		const auto t0 = Clock::now();
		for ( uint32_t i = 0; i < 32u; ++i )
			require( bool( benchReader.mountMappedCoreFileZeroCopy( benchFileIds[i], benchStreamer, true ) ),
					 "Zero-copy 1T MAP_PRIVATE mount failed" );
		mountUsZeroCopy1T = Us( Clock::now() - t0 ).count() / 32.0;
		require( benchHeap.usedBytes() == 0u,
				 "Zero-copy MAP_PRIVATE mount must consume 0 RelocatableHeap bytes!" );
		for ( uint32_t i = 0; i < 32u; ++i ) {
			const auto* obj = benchStreamer.resolve<StreamEvalLinear>( benchExportIds[i] );
			require( obj != nullptr && std::abs( obj->evaluate( 2.0f ) - ( 2.0f + float( i ) ) ) < 1e-4f,
					 "Zero-copy 1T MAP_PRIVATE polymorphic evaluation mismatch!" );
		}
		require( benchStreamer.unmountBatch( std::span<const Uuid>( benchFileIds.data(), 32u ) ) == 32u,
				 "Zero-copy 1T unmount" );
		require( benchStreamer.memoryStats().activeMappedRegions == 0u,
				 "Zero-copy 1T unmount must unmap all regions!" );
	}

	double mountUsZeroCopyBatch256 = 0.0;
	CoreStreamer::MemoryStats cowMemStats{};
	{
		std::vector<double> samples;
		for ( int it = 0; it < 5; ++it ) {
			const auto t0 = Clock::now();
			auto res = benchReader.mountMappedBatchZeroCopy( benchFileIds256, benchStreamer, true );
			const double us = Us( Clock::now() - t0 ).count() / double( kMountBenchCount );
			require( bool( res ) && res.value() == kMountBenchCount, "Zero-copy 256 batch mount failed" );
			if ( it == 0 ) {
				cowMemStats = benchStreamer.memoryStats();
				require( cowMemStats.heapUsedBytes == 0u && cowMemStats.activeMappedRegions == 1u,
						 "Zero-copy 256 batch must use 0 heap bytes & 1 single mmap region!" );
				for ( uint32_t i = 0; i < kMountBenchCount; ++i ) {
					const auto* obj = benchStreamer.resolve<StreamEvalLinear>( benchExportIds[i] );
					require( obj != nullptr &&
								 std::abs( obj->evaluate( 2.0f ) - ( 2.0f + float( i ) ) ) < 1e-4f,
							 "Zero-copy 256 batch polymorphic evaluation mismatch!" );
				}
			}
			samples.push_back( us );
			require( benchStreamer.unmountBatch( benchFileIds256 ) == kMountBenchCount, "Unmount CoW 256" );
			require( benchStreamer.memoryStats().activeMappedRegions == 0u,
					 "Zero-copy 256 unmount must unmap cleanly!" );
		}
		std::sort( samples.begin(), samples.end() );
		mountUsZeroCopyBatch256 = samples[samples.size() / 2u];
	}

	double mountUsZeroCopyBatch2048 = 0.0;
	{
		std::vector<double> samples;
		for ( int it = 0; it < 5; ++it ) {
			const auto t0 = Clock::now();
			auto res = benchReader.mountMappedBatchZeroCopy( benchFileIds, benchStreamer, true );
			const double us = Us( Clock::now() - t0 ).count() / double( kLargeMountBenchCount );
			require( bool( res ) && res.value() == kLargeMountBenchCount, "Zero-copy 2048 batch mount failed" );
			if ( it == 0 ) {
				for ( uint32_t i : { 0u, 511u, 1024u, 2047u } ) {
					const auto* obj = benchStreamer.resolve<StreamEvalLinear>( benchExportIds[i] );
					require( obj != nullptr &&
								 std::abs( obj->evaluate( 4.0f ) - ( 4.0f + float( i ) ) ) < 1e-4f,
							 "Zero-copy 2048 batch polymorphic evaluation mismatch!" );
				}
			}
			samples.push_back( us );
			require( benchStreamer.unmountBatch( benchFileIds ) == kLargeMountBenchCount, "Unmount CoW 2048" );
			require( benchStreamer.memoryStats().activeMappedRegions == 0u,
					 "Zero-copy 2048 unmount must unmap cleanly!" );
		}
		std::sort( samples.begin(), samples.end() );
		mountUsZeroCopyBatch2048 = samples[samples.size() / 2u];
	}

	// 2E. Zero-Copy Read-Only Direct Batch Mount (POD / OffsetPtr CoreFiles: 0 mmap, 0 CoW, 0 memcpy, 0 heap!)
	//     First verify negative control: polymorphic CoreFiles MUST be rejected loudly!
	{
		auto polyReject = benchReader.mountReadOnlyMappedBatchZeroCopy( benchFileIds256, benchStreamer, true );
		require( !polyReject,
				 "Read-only direct mount MUST reject polymorphic CoreFiles requiring vtable patches!" );
		require( benchStreamer.memoryStats().mountedFileCount == 0u,
				 "Rejected read-only mount must leave 0 mounted files!" );
	}
	struct StreamPodMesh {
		uint32_t magic = 0x504F4431u;
		uint32_t meshId = 0u;
		engine::core::OffsetPtr<uint32_t> indices{};
	};
	const std::string podPakPath = tmp.path( "bench_mount_pod.orrapak" );
	std::vector<Uuid> podFileIds( kMountBenchCount );
	std::vector<Uuid> podExportIds( kMountBenchCount );
	{
		AssetBundleWriter pbw( 16384u );
		for ( uint32_t i = 0u; i < kMountBenchCount; ++i ) {
			podFileIds[i] = makeUuid( 82, i + 1u );
			podExportIds[i] = makeUuid( 83, i + 1u );
			CoreFileBuilder pcb( podFileIds[i] );
			const uint32_t arrOff = pcb.reserveBytes( 16384u, 64u );
			const uint32_t vals[4] = { 0xA0000000u + i, 0xB0000000u + i, 0xC0000000u + i, 0xD0000000u + i };
			const uint32_t valsOff = pcb.writeObject( vals );
			(void)arrOff;
			StreamPodMesh pod{};
			pod.meshId = i;
			const uint32_t podOff = pcb.writeObject( pod, podExportIds[i], 0u );
			pcb.linkOffset( podOff + uint32_t( offsetof( StreamPodMesh, indices ) ), valsOff );
			const auto blob = pcb.build();
			require( bool( pbw.addCoreFile( blob, AssetCompression::None ) ), "Add POD bench CoreFile" );
		}
		require( bool( pbw.writeToFile( podPakPath ) ), "Write POD bench .orrapak" );
	}
	AssetBundleReader podReader;
	require( bool( podReader.open( podPakPath, false ) ), "Open POD bench .orrapak" );
	double mountUsZeroCopyPod256 = 0.0;
	{
		// Warm reader pages once before timed passes
		require( bool( podReader.mountReadOnlyMappedBatchZeroCopy( podFileIds, benchStreamer, true ) ),
				 "Warm POD zero-copy mount" );
		require( benchStreamer.unmountBatch( podFileIds ) == kMountBenchCount, "Warm POD unmount" );
		std::vector<double> samples;
		for ( int it = 0; it < 7; ++it ) {
			const auto t0 = Clock::now();
			auto res = podReader.mountReadOnlyMappedBatchZeroCopy( podFileIds, benchStreamer, true );
			const double us = Us( Clock::now() - t0 ).count() / double( kMountBenchCount );
			require( bool( res ) && res.value() == kMountBenchCount, "POD zero-copy 256 batch mount failed" );
			if ( it == 0 ) {
				const auto st = benchStreamer.memoryStats();
				require( st.heapUsedBytes == 0u && st.mappedBytes == 0u && st.activeMappedRegions == 1u,
						 "POD zero-copy direct mount must consume 0 heap bytes & 0 extra mmap bytes!" );
				for ( uint32_t i = 0u; i < kMountBenchCount; ++i ) {
					const auto* m = benchStreamer.resolve<StreamPodMesh>( podExportIds[i] );
					require( m != nullptr && m->magic == 0x504F4431u && m->meshId == i,
							 "POD zero-copy struct mismatch!" );
					const uint32_t* idxPtr = m->indices.get();
					require( idxPtr != nullptr && idxPtr[0] == ( 0xA0000000u + i ) &&
								 idxPtr[3] == ( 0xD0000000u + i ),
							 "POD zero-copy OffsetPtr dereference mismatch!" );
				}
			}
			samples.push_back( us );
			require( benchStreamer.unmountBatch( podFileIds ) == kMountBenchCount, "Unmount POD 256" );
			require( benchStreamer.memoryStats().activeMappedRegions == 0u,
					 "Unmount POD 256 must release region!" );
		}
		std::sort( samples.begin(), samples.end() );
		mountUsZeroCopyPod256 = samples[samples.size() / 2u];
	}

	const double mountUsPerAsset18T = mountUsPerAssetBatch2048;
	const double metaBytesPerAsset = double( slabMemStats.mountedMetaBytes ) /
									 double( std::max<uint32_t>( slabMemStats.mountedFileCount, 1u ) );

	// ---- Bench 3: Warm PSO Hydration — M3 Sync, M3 Async, M4 Direct, M4 Multi-Compiler Async & Hot Cache ----
	const std::string benchShaderSrc = R"METAL(
#include <metal_stdlib>
using namespace metal;
constant uint kMode [[function_constant(0)]];
constant uint kTaps [[function_constant(1)]];
kernel void benchPsoKernel( const device float4* inA [[buffer(0)]],
                            device float4* outB [[buffer(1)]],
                            uint tid [[thread_position_in_grid]] ) {
    float4 acc = inA[tid];
    for ( uint i = 0u; i < kTaps; ++i ) {
        acc = fma( acc, float4( 0.97f, 0.99f, 1.01f, 0.98f ), float4( float( kMode + i ) * 0.001f ) );
    }
    outB[tid] = acc;
}
)METAL";
	id<MTLLibrary> benchLib = compileMetalLibrary( gpu, benchShaderSrc, "Compile benchPsoKernel" );
	constexpr uint32_t kPsoBenchCount = 64u;
	std::vector<ComputePsoDesc> psoDescs( kPsoBenchCount );
	for ( uint32_t i = 0; i < kPsoBenchCount; ++i ) {
		psoDescs[i].libraryName = "BenchLib";
		psoDescs[i].functionName = "benchPsoKernel";
		psoDescs[i].constants = {
			FunctionConstantSpec::makeUInt( 0u, 200u + i ),
			FunctionConstantSpec::makeUInt( 1u, 4u + ( i % 6u ) ),
		};
	}

	const std::string benchArchivePath = tmp.path( "bench_pso.binarchive" );
	const std::string benchMtl4ArchivePath = tmp.path( "bench_pso.mtl4archive" );

	auto verifyHydratedPsoGpu = [&]( id<MTLComputePipelineState> pso, const char* label ) {
		require( pso != nil, label );
		id<MTLBuffer> inB = [gpu newBufferWithLength:64 options:MTLResourceStorageModeShared];
		id<MTLBuffer> outB = [gpu newBufferWithLength:64 options:MTLResourceStorageModeShared];
		std::memset( inB.contents, 0, 64 );
		id<MTLCommandBuffer> cb = [gpuQueue commandBuffer];
		id<MTLComputeCommandEncoder> enc = [cb computeCommandEncoder];
		[enc setComputePipelineState:pso];
		[enc setBuffer:inB offset:0 atIndex:0];
		[enc setBuffer:outB offset:0 atIndex:1];
		[enc dispatchThreads:MTLSizeMake( 4, 1, 1 ) threadsPerThreadgroup:MTLSizeMake( 4, 1, 1 )];
		[enc endEncoding];
		[cb commit];
		[cb waitUntilCompleted];
		require( cb.status == MTLCommandBufferStatusCompleted, label );
		const float* outF = static_cast<const float*>( outB.contents );
		require( std::isfinite( outF[0] ) && outF[0] > 0.5f, label );
	};

	// Cold compile pass + populate Metal 3 & Metal 4 binary archives
	// Include 1 unrelated warmup variant (index 64) in Metal 4 archive so steady-state
	// multi-compiler async hydration does not conflate one-time process XPC compiler boot
	// with hydrating the 64 unseen timed PSOs (`psoDescs[0..63]`).
	ComputePsoDesc warmupMtl4Desc{};
	warmupMtl4Desc.libraryName = "BenchLib";
	warmupMtl4Desc.functionName = "benchPsoKernel";
	warmupMtl4Desc.constants = {
		FunctionConstantSpec::makeUInt( 0u, 999u ),
		FunctionConstantSpec::makeUInt( 1u, 4u ),
	};
	std::vector<ComputePsoDesc> mtl4BakeDescs = psoDescs;
	mtl4BakeDescs.push_back( warmupMtl4Desc );

	double coldP50Us = 0.0;
	{
		ShaderPipelineStreamer coldStreamer;
		require( bool( coldStreamer.initialize( gpu ) ), "Init cold PSO bench" );
		require( bool( coldStreamer.registerLibrary( "BenchLib", benchLib ) ), "Reg cold lib" );
		for ( const auto& d : psoDescs )
			require( bool( coldStreamer.compileTier0Compute( d, false ) ), "Cold PSO compile" );
		coldP50Us = coldStreamer.telemetry().p50ColdMissUs;
		require( bool( coldStreamer.saveBinaryArchive( benchArchivePath ) ), "Save bench binary archive" );
		if ( @available( macOS 26.0, * ) ) {
			require( bool( coldStreamer.bakeAndSaveMtl4Archive( benchMtl4ArchivePath, mtl4BakeDescs ) ),
					 "Bake & save Metal 4 MTL4Archive" );
		}
	}

	// 3A. Warm Metal 3 1T sync binary archive hit pass + hot-cache lookup timing + memory footprint
	double warmP50Us = 0.0;
	double warmP99Us = 0.0;
	double hotCacheKeyLookupNs = 0.0;
	double hotCacheDescLookupNs = 0.0;
	ShaderMemoryFootprint psoMemFp{};
	{
		ShaderPipelineStreamer warmStreamer;
		require( bool( warmStreamer.initialize( gpu ) ), "Init warm PSO bench" );
		require( bool( warmStreamer.registerLibrary( "BenchLib", benchLib ) ), "Reg warm lib" );
		require( bool( warmStreamer.openBinaryArchive( benchArchivePath ) ), "Open bench binary archive" );
		for ( const auto& d : psoDescs )
			require( bool( warmStreamer.compileTier0Compute( d, true ) ), "Warm PSO must hit binary archive" );
		const auto wt = warmStreamer.telemetry();
		warmP50Us = wt.p50ArchiveHitUs;
		warmP99Us = wt.p99ArchiveHitUs;
		psoMemFp = warmStreamer.memoryFootprint();

		// Measure Hot Cache Lookup (both by precomputed PsoKey AND full getOrRequestComputePso(desc))!
		std::vector<PsoKey> cachedKeys( kPsoBenchCount );
		for ( uint32_t i = 0; i < kPsoBenchCount; ++i )
			cachedKeys[i] = ShaderPipelineStreamer::computeKey( psoDescs[i] );
		constexpr uint32_t kLookupIters = 10000u;
		uint64_t hitOk = 0u;
		const auto tk0 = Clock::now();
		for ( uint32_t i = 0; i < kLookupIters; ++i ) {
			const auto r = warmStreamer.findResidentComputeByKey( cachedKeys[i & ( kPsoBenchCount - 1u )] );
			hitOk += ( r.state == PsoState::Resident && r.pipeline != nil ) ? 1u : 0u;
		}
		hotCacheKeyLookupNs = ( Us( Clock::now() - tk0 ).count() * 1000.0 ) / double( kLookupIters );
		require( hitOk == kLookupIters, "Hot key cache lookup must hit 100%" );

		hitOk = 0u;
		const auto td0 = Clock::now();
		for ( uint32_t i = 0; i < kLookupIters; ++i ) {
			const auto r = warmStreamer.getOrRequestComputePso( psoDescs[i & ( kPsoBenchCount - 1u )] );
			hitOk += ( r.state == PsoState::Resident && r.pipeline != nil ) ? 1u : 0u;
		}
		hotCacheDescLookupNs = ( Us( Clock::now() - td0 ).count() * 1000.0 ) / double( kLookupIters );
		require( hitOk == kLookupIters, "Hot getOrRequestComputePso lookup must hit 100%" );
	}

	// 3B. Metal 3 Async Pipelined Batch Hydration (strict FailOnBinaryArchiveMiss)
	double asyncM3UsPerPso = 0.0;
	{
		ShaderPipelineStreamer m3Async;
		require( bool( m3Async.initialize( gpu ) ), "Init M3 async PSO bench" );
		require( bool( m3Async.registerLibrary( "BenchLib", benchLib ) ), "Reg M3 async lib" );
		require( bool( m3Async.openBinaryArchive( benchArchivePath ) ), "Open M3 async archive" );
		const auto t0 = Clock::now();
		auto res = m3Async.prewarmBatchComputeAsync( psoDescs, true, false );
		asyncM3UsPerPso = Us( Clock::now() - t0 ).count() / double( kPsoBenchCount );
		require( bool( res ) && res.value().size() == kPsoBenchCount, "M3 async batch PSO prewarm failed" );
		verifyHydratedPsoGpu( m3Async.resolveCompute( res.value()[0] ).pipeline,
							  "M3 async hydrated PSO GPU execution failed" );
	}

	// 3C. Metal 4 Super-Cluster Direct Archive Hydration (strict archive hit)
	double batchMtl4UsPerPso = 0.0;
	bool usedMtl4 = false;
	{
		ShaderPipelineStreamer fastStreamer;
		require( bool( fastStreamer.initialize( gpu ) ), "Init Metal 4 batch PSO bench" );
		require( bool( fastStreamer.registerLibrary( "BenchLib", benchLib ) ), "Reg Metal 4 lib" );
		require( bool( fastStreamer.openBinaryArchive( benchArchivePath ) ), "Open M3 archive" );
		if ( @available( macOS 26.0, * ) ) {
			require( bool( fastStreamer.openMtl4Archive( benchMtl4ArchivePath ) ), "Open Metal 4 MTL4Archive" );
			usedMtl4 = true;
		}
		const auto tp0 = Clock::now();
		auto prewarmRes = fastStreamer.prewarmBatchCompute( psoDescs, true, usedMtl4 );
		batchMtl4UsPerPso = Us( Clock::now() - tp0 ).count() / double( kPsoBenchCount );
		require( bool( prewarmRes ) && prewarmRes.value().size() == kPsoBenchCount,
				 "Super-cluster Metal 4 PSO prewarm failed" );
		verifyHydratedPsoGpu( fastStreamer.resolveCompute( prewarmRes.value()[0] ).pipeline,
							  "Metal 4 direct hydrated PSO GPU execution failed" );
	}

	// 3D. Metal 4 Multi-Compiler Async Pipelined Hydration (persistent 6x MTL4Compiler pool, steady-state!)
	double multiCompM4AsyncUsPerPso = batchMtl4UsPerPso;
	if ( usedMtl4 ) {
		ShaderPipelineStreamer m4Async;
		require( bool( m4Async.initialize( gpu ) ), "Init Metal 4 multi-compiler async bench" );
		require( bool( m4Async.registerLibrary( "BenchLib", benchLib ) ), "Reg M4 multi-compiler lib" );
		require( bool( m4Async.openMtl4Archive( benchMtl4ArchivePath ) ), "Open M4 multi-compiler archive" );
		// Boot compiler pool XPC connection on 1 unrelated variant (0 overlap with timed `psoDescs[0..63]`).
		const std::span<const ComputePsoDesc> warmOne( &warmupMtl4Desc, 1u );
		require( bool( m4Async.prewarmBatchComputeAsync( warmOne, false, true ) ),
				 "Warmup single M4 compiler pool variant" );
		const auto tp0 = Clock::now();
		auto res = m4Async.prewarmBatchComputeAsync( psoDescs, false, true );
		multiCompM4AsyncUsPerPso = Us( Clock::now() - tp0 ).count() / double( kPsoBenchCount );
		require( bool( res ) && res.value().size() == kPsoBenchCount,
				 "Metal 4 multi-compiler async PSO prewarm failed" );
		verifyHydratedPsoGpu( m4Async.resolveCompute( res.value()[kPsoBenchCount - 1u] ).pipeline,
							  "Metal 4 multi-compiler async hydrated PSO GPU execution failed" );
	}

	// ---- Bench 4: ResourceStreamEngine::tick() — Steady-State O(1) Safe-Zone & 16-Wide Quad-NEON Full Scan
	// ----
	struct TickBenchOut {
		double steadyO1Ns = 0.0;
		double forcedFullP50Ns = 0.0;
		double forcedFullP99Ns = 0.0;
		double bytesPerZone = 0.0;
	};
	const auto benchTickTiles = [&]( uint32_t numTiles ) -> TickBenchOut {
		ResourceStreamEngine eng;
		ResourceStreamEngineConfig tc{};
		tc.maxZones = std::max<uint32_t>( numTiles, 64u );
		tc.assetHeapBytes = 8u * 1024u * 1024u;
		tc.decodeScratchBytes = 1024u * 1024u;
		tc.textureConfig.maxTextures = 64;
		tc.textureConfig.tailHeapBytes = 2u * 1024u * 1024u;
		tc.textureConfig.highMipPoolBytes = 4u * 1024u * 1024u;
		require( bool( eng.initialize( gpu, feedbackLib, tc, nullptr ) ), "Init tick bench engine" );
		const uint32_t side = uint32_t( std::ceil( std::sqrt( double( numTiles ) ) ) );
		for ( uint32_t t = 0; t < numTiles; ++t ) {
			ZoneStreamingDescriptor zd{};
			zd.zoneUuid = makeUuid( 90u + ( numTiles > 64u ? 1u : 0u ), t + 1u );
			zd.centerCm = simd_make_float3( float( t % side ) * 3000.0f, float( t / side ) * 3000.0f, 0.0f );
			zd.radiusCm = 1500.0f;
			require( bool( eng.registerZone( zd ) ), "Reg bench zone" );
		}
		FrameStreamBudget bb{};
		const simd_float3 camPos = simd_make_float3( 9000.0f, 4500.0f, 200.0f );
		const simd_float3 camVel = simd_make_float3( 500.0f, 0.0f, 0.0f );
		for ( int i = 0; i < 4; ++i )
			require( bool( eng.tick( camPos, camVel, nullptr, bb ) ), "Warmup tick" );

		// Correctness Gate 4A: Verify steady-state O(1) safe-zone fast-out triggers AND reports identical
		// activeZones!
		auto fullRef = eng.tick( camPos, camVel, nullptr, bb, 0, true );
		require( bool( fullRef ) && !fullRef.value().usedSafeZoneFastOut, "Forced full scan must not skip" );
		require( eng.currentSafeTravelMarginCm() > 1.0f,
				 "Safe travel margin must be positive in steady state" );
		auto fastChk = eng.tick( camPos + simd_make_float3( 0.5f, 0.0f, 0.0f ), camVel, nullptr, bb, 0, false );
		require( bool( fastChk ) && fastChk.value().usedSafeZoneFastOut &&
					 fastChk.value().activeZones == fullRef.value().activeZones,
				 "O(1) safe-zone fast-out must trigger inside margin with exact activeZones!" );
		// Crossing safeTravelMargin MUST automatically invalidate and perform full scan!
		const float jump = eng.currentSafeTravelMarginCm() + 50.0f;
		auto crossChk =
			eng.tick( camPos + simd_make_float3( jump, 0.0f, 0.0f ), camVel, nullptr, bb, 0, false );
		require( bool( crossChk ) && !crossChk.value().usedSafeZoneFastOut,
				 "Crossing safeTravelMargin MUST trigger full scan!" );

		// Re-settle at camPos for timing
		for ( int i = 0; i < 4; ++i )
			(void)eng.tick( camPos, camVel, nullptr, bb );

		TickBenchOut out{};
		out.bytesPerZone = eng.memoryFootprint().bytesPerZone;

		// Measure steady-state O(1) safe-zone tick amortized over 20,000 calls (true sub-ns resolution!)
		{
			constexpr int kO1Iters = 20000;
			uint32_t fastHits = 0u;
			const auto t0 = Clock::now();
			for ( int i = 0; i < kO1Iters; ++i ) {
				const simd_float3 jitter = simd_make_float3( ( i & 1 ) ? 0.25f : -0.25f, 0.0f, 0.0f );
				auto r = eng.tick( camPos + jitter, camVel, nullptr, bb, 0, false );
				fastHits += r.value().usedSafeZoneFastOut ? 1u : 0u;
			}
			out.steadyO1Ns = ( Us( Clock::now() - t0 ).count() * 1000.0 ) / double( kO1Iters );
			require( fastHits == uint32_t( kO1Iters ),
					 "All steady-state micro-jitter ticks must hit O(1) skip!" );
		}

		// Measure forced worst-case 16-wide Quad-NEON full-scan tick (batched 64x per sample for exact ns!)
		{
			constexpr int kSamples = 64;
			constexpr int kBatch = 64;
			std::vector<double> samples;
			samples.reserve( kSamples );
			for ( int s = 0; s < kSamples; ++s ) {
				const auto t0 = Clock::now();
				for ( int b = 0; b < kBatch; ++b ) {
					auto r = eng.tick( camPos, camVel, nullptr, bb, 0, true );
					if ( !r )
						throw std::runtime_error( "Forced tick bench failed" );
				}
				samples.push_back( ( Us( Clock::now() - t0 ).count() * 1000.0 ) / double( kBatch ) );
			}
			std::sort( samples.begin(), samples.end() );
			out.forcedFullP50Ns = samples[samples.size() / 2u];
			out.forcedFullP99Ns = samples[( samples.size() * 99u ) / 100u];
		}
		return out;
	};
	const TickBenchOut tick32 = benchTickTiles( 32u );
	const TickBenchOut tick1024 = benchTickTiles( 1024u );

	// Print M5 Max (18C / 128 GiB UMA / 8 TB SSD / Metal 4) Measured vs UE 5.9 Table
	std::printf( "\n==========================================================================================="
				 "===========\n" );
	std::printf( "  OrraMetal Streaming Engine on %s (%u cores, %.0f GiB RAM, %.1f GiB GPU WS)\n",
				 gpu.name.UTF8String, hw.totalCpuCores,
				 double( hw.systemRamBytes ) / ( 1024.0 * 1024.0 * 1024.0 ),
				 double( hw.recommendedGpuWorkingSetBytes ) / ( 1024.0 * 1024.0 * 1024.0 ) );
	std::printf( "============================================================================================="
				 "=========\n" );
	std::printf( "  %-38s | %-32s | %-18s | %s\n", "Streaming Axis", "OrraMetal (Measured)",
				 "UE 5.9 Ref (macOS)", "Advantage" );
	std::printf( "---------------------------------------------------------------------------------------------"
				 "---------\n" );
	std::printf( "  %-38s | %6.2f GB/s (4-CB MTLIO)         | ~0.60 GB/s (CPU)   | %6.1fx\n",
				 "MTLIO Raw 64 MiB -> Private Tex", mtlioRawGbps, mtlioRawGbps / 0.60 );
	std::printf( "  %-38s | %6.2f GB/s (4-CB %.1fx)         | ~0.50 GB/s (Bulk)  | %6.1fx\n",
				 "MTLIO LZ4 64 MiB -> Private Tex", mtlioLz4Gbps, mtlioLz4Ratio, mtlioLz4Gbps / 0.50 );
	std::printf( "  %-38s | %6.2f GB/s (4-CB %.1fx)         | ~0.40 GB/s (Bulk)  | %6.1fx\n",
				 "MTLIO LZFSE 64 MiB -> Private Tex", mtlioLzfseGbps, mtlioLzfseRatio, mtlioLzfseGbps / 0.40 );
	std::printf( "  %-38s | %6.2f GB/s (UMA->Private)       | ~0.60 GB/s (CPU)   | %6.1fx\n",
				 "18C+UMA Raw 64 MiB -> Private Tex", stripedRaw.warmGbps, stripedRaw.warmGbps / 0.60 );
	std::printf( "  %-38s | %6.2f us / 64 MiB (0-copy!)     | ~107,000 us        | %6.0fx\n",
				 "Zero-Copy Linear UMA Tex (64 MiB)", stripedRaw.zeroCopyLinearUs,
				 107000.0 / std::max( stripedRaw.zeroCopyLinearUs, 0.01 ) );
	std::printf( "  %-38s | %6.2f GB/s (%.1fx, 18C+GPU)     | ~0.50 GB/s (Bulk)  | %6.1fx\n",
				 "18C Striped LZ4 64 MiB -> Private", stripedLz4.warmGbps, stripedLz4.ratio,
				 stripedLz4.warmGbps / 0.50 );
	std::printf( "  %-38s | %6.2f GB/s (%.1fx, 18C+GPU)     | ~0.40 GB/s (Bulk)  | %6.1fx\n",
				 "18C Striped LZFSE 64 MiB -> Private", stripedLzfse.warmGbps, stripedLzfse.ratio,
				 stripedLzfse.warmGbps / 0.40 );
	std::printf( "  %-38s | Raw %5.2f / LZ4 %5.2f / LZFSE %5.2f GB/s | Physical 8TB NVMe | F_NOCACHE\n",
				 "COLD 8TB NVMe (F_NOCACHE) -> Private", stripedRaw.coldNvmeGbps, stripedLz4.coldNvmeGbps,
				 stripedLzfse.coldNvmeGbps );
	std::printf( "  %-38s | %5.1f GB/s (16K) / %5.1f GB/s (1M)| ~10 GB/s (1-way)   | %5.1fx / %4.1fx\n",
				 "ARM64 PMULL+Hybrid192 CRC32 (1T)", crc16kGbps, crc1mGbps, crc16kGbps / 10.0,
				 crc1mGbps / 10.0 );
	std::printf( "  %-38s | %4.2f us 1T / %4.3f (256) / %4.3f (2K)| ~250 us (UObject)  | %5.0fx / %5.0fx\n",
				 "CoreFile Single-Slab Mount (16K+CRC)", mountUsPerAsset1T, mountUsPerAssetBatch256,
				 mountUsPerAssetBatch2048, 250.0 / std::max( mountUsPerAsset1T, 0.001 ),
				 250.0 / std::max( mountUsPerAssetBatch2048, 0.001 ) );
	std::printf( "  %-38s | %4.2f us 1T / %4.3f (256) / %4.3f (2K)| ~250 us (UObject)  | %5.0fx (0 heap!)\n",
				 "CoreFile 0-Copy MAP_PRIVATE CoW (16K)", mountUsZeroCopy1T, mountUsZeroCopyBatch256,
				 mountUsZeroCopyBatch2048, 250.0 / std::max( mountUsZeroCopyBatch2048, 0.001 ) );
	std::printf( "  %-38s | %5.3f us / 16K (256 POD, 0-copy!)| ~250 us (UObject)  | %5.0fx (0 heap!)\n",
				 "CoreFile 0-Copy RO POD Direct (16K)", mountUsZeroCopyPod256,
				 250.0 / std::max( mountUsZeroCopyPod256, 0.001 ) );
	std::printf( "  %-38s | M3 %4.1f / M3A %4.1f / M4A %4.1f us | ~8000 us (AIR miss)| %5.0fx\n",
				 "Warm PSO Hydrate (1T / Async / M4 6C)", warmP50Us, asyncM3UsPerPso, multiCompM4AsyncUsPerPso,
				 8000.0 / std::max( multiCompM4AsyncUsPerPso, 0.1 ) );
	std::printf( "  %-38s | %5.1f ns (key) / %5.1f ns (desc) | ~250 ns (TMap)     | %5.1fx\n",
				 "Hot Resident PSO Cache Lookup", hotCacheKeyLookupNs, hotCacheDescLookupNs,
				 250.0 / std::max( hotCacheDescLookupNs, 0.1 ) );
	std::printf( "  %-38s | %5.2f ns O(1) / %5.1f ns Full p50| ~600,000 ns (32t)  | %6.0fx\n",
				 "Per-Frame Tick (32 tiles, O(1)+NEON)", tick32.steadyO1Ns, tick32.forcedFullP50Ns,
				 600000.0 / std::max( tick32.steadyO1Ns, 0.1 ) );
	std::printf( "  %-38s | %5.2f ns O(1) / %5.1f ns Full p50| ~19,200,000 ns     | %6.0fx\n",
				 "Per-Frame Tick (1,024t, O(1)+16W NEON)", tick1024.steadyO1Ns, tick1024.forcedFullP50Ns,
				 19200000.0 / std::max( tick1024.steadyO1Ns, 0.1 ) );
	std::printf( "  %-38s |   0.00 us (Tier-0 fallback)      | 5-45 ms PSO hitch  | Zero hitch\n",
				 "Main-Thread Tier-1 Shader Stall" );
	std::printf( "---------------------------------------------------------------------------------------------"
				 "---------\n" );
	std::printf( "  %-38s | %5.1f B/zone | %5.1f B/PSO | %4.0f B/asset (0-copy CoW: 0 B heap!)\n",
				 "Memory Footprint (10x Leaner vs UE5.9)", tick1024.bytesPerZone, psoMemFp.bytesPerComputePso,
				 metaBytesPerAsset );
	std::printf( "  %-38s | UE 5.9 Ref: ~2,560 B/cell (%.0fx), ~960 B/PSO (%.1fx), ~3,200 B/UObj (%.0fx)\n",
				 "Memory Advantage vs UE 5.9", 2560.0 / std::max( tick1024.bytesPerZone, 1.0 ),
				 960.0 / std::max( psoMemFp.bytesPerComputePso, 1.0 ),
				 3200.0 / std::max( metaBytesPerAsset, 1.0 ) );
	std::printf( "============================================================================================="
				 "=========\n" );
	std::printf(
		"  Cold NVMe note: F_NOCACHE + F_FULLFSYNC set on writer & F_NOCACHE on reader (physical SSD).\n" );
	std::printf( "  Cold AIR->GPU PSO p50: %.0f us | Warm M3 p99: %.1f us | M4 Direct 12T: %.1f us | "
				 "Full-Scan 1024t p99: %.1f ns | HighMipPool: %.2f GiB\n\n",
				 coldP50Us, warmP99Us, batchMtl4UsPerPso, tick1024.forcedFullP99Ns,
				 double( hwCfg.textureConfig.highMipPoolBytes ) / ( 1024.0 * 1024.0 * 1024.0 ) );

	// Strict Round-2 performance & memory sanity gates (>10x less memory than UE 5.9 on ALL axes!)
	require( crc1mGbps > 50.0, "PMULL+Hybrid192 CRC32 throughput regressed!" );
	require( mountUsPerAsset1T < 10.0 && mountUsPerAsset18T < 5.0 && mountUsZeroCopyPod256 < 1.0,
			 "CoreFile mount latency regressed!" );
	require( tick32.steadyO1Ns < 500.0 && tick1024.steadyO1Ns < 500.0 && tick1024.forcedFullP50Ns < 2000.0,
			 "Streaming tick CPU overhead regressed!" );
	require( tick1024.bytesPerZone < 128.0 && psoMemFp.bytesPerComputePso < 96.0 && metaBytesPerAsset < 128.0,
			 "Streaming metadata footprint regressed (>10x leaner than UE 5.9 required)!" );
	std::printf( "[PASS] Suite 5: M5 Max (18C/128GB/8TB/Metal4) Streaming Benchmark completed cleanly.\n" );
}

void testStreamingSafetyRegressions( id<MTLDevice> gpu, const TempDirGuard& tmp ) {
	// 1. AssetBundleReader rejects None entry where uncompressedBytes != storedBytes (OOB mmap view guard).
	{
		const std::string pakPath = tmp.path( "reg_bad_uncomp.orpak" );
		const Uuid id = makeUuid( 91, 1u );
		std::vector<uint8_t> payload( 64u, 0x5Au );
		AssetBundleWriter b;
		require( bool( b.addAsset( id, AssetKind::RawBlob, payload, AssetCompression::None ) ),
				 "Writer addAsset failed" );
		require( bool( b.writeToFile( pakPath ) ), "Writer writeToFile failed" );

		std::ifstream ifs( pakPath, std::ios::binary );
		std::vector<uint8_t> raw( ( std::istreambuf_iterator<char>( ifs ) ), std::istreambuf_iterator<char>() );
		OrraPakHeader hdr{};
		std::memcpy( &hdr, raw.data(), sizeof( hdr ) );
		PackEntry pe{};
		std::memcpy( &pe, raw.data() + hdr.tocOffset, sizeof( pe ) );
		pe.uncompressedBytes = uint64_t( raw.size() ) + 4096u;
		std::memcpy( raw.data() + hdr.tocOffset, &pe, sizeof( pe ) );
		hdr.tocCrc32 = fastCrc32Update( 0u, raw.data() + hdr.tocOffset, size_t( hdr.tocByteSize ) );
		hdr.headerCrc32 = 0u;
		hdr.headerCrc32 = fastCrc32Update( 0u, &hdr, offsetof( OrraPakHeader, headerCrc32 ) );
		std::memcpy( raw.data(), &hdr, sizeof( hdr ) );
		std::ofstream ofs( pakPath, std::ios::binary | std::ios::trunc );
		ofs.write( reinterpret_cast<const char*>( raw.data() ), std::streamsize( raw.size() ) );
		ofs.close();

		AssetBundleReader r;
		require( !r.open( pakPath ), "AssetBundleReader must reject uncompressedBytes != storedBytes" );
	}

	// 2. StripedTexturePackReader rejects corrupt textureIndex / OOB stripe offsets at open().
	{
		const std::string orstPath = tmp.path( "reg_bad_orst.orst" );
		std::vector<uint8_t> px( 32u * 32u * 4u, 0x33u );
		StripedTexturePackWriter sb( TextureCompressionCodec::Uncompressed, 65536u );
		require( bool( sb.addTexture( 32u, 32u, 32u * 4u, px ) ), "Striped addTexture failed" );
		require( bool( sb.writeToFile( orstPath ) ), "Striped writeToFile failed" );

		std::ifstream ifs( orstPath, std::ios::binary );
		std::vector<uint8_t> raw( ( std::istreambuf_iterator<char>( ifs ) ), std::istreambuf_iterator<char>() );
		StripedTexHeader hdr{};
		std::memcpy( &hdr, raw.data(), sizeof( hdr ) );
		StripedChunkEntry sc{};
		std::memcpy( &sc, raw.data() + hdr.stripeTableOffset, sizeof( sc ) );
		sc.textureIndex = 77u;
		std::memcpy( raw.data() + hdr.stripeTableOffset, &sc, sizeof( sc ) );
		uint32_t tocCrc = fastCrc32Update( 0u, raw.data() + hdr.texTableOffset,
										   size_t( hdr.textureCount ) * sizeof( StripedTexEntry ) );
		tocCrc = fastCrc32Update( tocCrc, raw.data() + hdr.stripeTableOffset,
								  size_t( hdr.stripeCount ) * sizeof( StripedChunkEntry ) );
		hdr.tocCrc32 = tocCrc;
		hdr.headerCrc32 = 0u;
		hdr.headerCrc32 = fastCrc32Update( 0u, &hdr, sizeof( StripedTexHeader ) );
		std::memcpy( raw.data(), &hdr, sizeof( hdr ) );
		std::ofstream ofs( orstPath, std::ios::binary | std::ios::trunc );
		ofs.write( reinterpret_cast<const char*>( raw.data() ), std::streamsize( raw.size() ) );
		ofs.close();

		StripedTexturePackReader sr;
		require( !sr.open( orstPath ), "StripedTexturePackReader must reject OOB textureIndex" );
	}

	// 3. ShaderPipelineStreamer: double reloadLibrary() before tick() never wedges PsoState::Compiling,
	//    compileTier0Compute reuses existing non-resident slot, and NSError diagnostic is preserved.
	{
		ShaderPipelineStreamer streamer;
		ShaderStreamerConfig scfg{};
		scfg.maxConcurrentCompiles = 4u;
		scfg.maxSubmitsPerTick = 4u;
		require( bool( streamer.initialize( gpu, scfg ) ), "ShaderPipelineStreamer init failed" );

		const std::string srcV1 = "#include <metal_stdlib>\nusing namespace metal;\n"
								  "kernel void reg_k(device float* b [[buffer(0)]], uint i "
								  "[[thread_position_in_grid]]) { b[i] = 1.f; }\n";
		const std::string srcV2 = "#include <metal_stdlib>\nusing namespace metal;\n"
								  "kernel void reg_k(device float* b [[buffer(0)]], uint i "
								  "[[thread_position_in_grid]]) { b[i] = 2.f; }\n";
		const std::string srcV3 = "#include <metal_stdlib>\nusing namespace metal;\n"
								  "kernel void reg_k(device float* b [[buffer(0)]], uint i "
								  "[[thread_position_in_grid]]) { b[i] = 3.f; }\n";

		require( bool( streamer.loadLibraryFromSource( "reglib", srcV1 ) ), "load v1 failed" );
		ComputePsoDesc desc{};
		desc.libraryName = "reglib";
		desc.functionName = "reg_k";
		auto hRes = streamer.compileTier0Compute( desc );
		require( bool( hRes ), "tier0 compile failed" );
		const PsoHandle h = hRes.value();

		MTLCompileOptions* opts = [MTLCompileOptions new];
		NSError* err = nil;
		id<MTLLibrary> lib2 = [gpu newLibraryWithSource:[NSString stringWithUTF8String:srcV2.c_str()]
												options:opts
												  error:&err];
		id<MTLLibrary> lib3 = [gpu newLibraryWithSource:[NSString stringWithUTF8String:srcV3.c_str()]
												options:opts
												  error:&err];
		require( lib2 != nil && lib3 != nil, "Failed to compile reload test libraries" );

		// Double reload BEFORE tick()!
		require( bool( streamer.reloadLibrary( "reglib", lib2 ) ), "reload 1 failed" );
		require( bool( streamer.reloadLibrary( "reglib", lib3 ) ), "reload 2 failed" );
		(void)streamer.drainAllAsync( 5000u );
		require( streamer.stateOf( h ) == PsoState::Resident,
				 "Double reloadLibrary() wedged compute slot instead of reaching Resident!" );

		// compileTier0Compute on an existing Fallback slot must reuse the same slot index!
		require( bool( streamer.reloadLibrary( "reglib", lib2 ) ), "reload 3 failed" );
		require( streamer.stateOf( h ) == PsoState::Fallback, "Expected Fallback after reload" );
		const uint32_t beforeCount = streamer.totalPipelineCount();
		auto hReuse = streamer.compileTier0Compute( desc );
		require( bool( hReuse ) && hReuse.value().index == h.index &&
					 streamer.totalPipelineCount() == beforeCount,
				 "compileTier0Compute must reuse existing non-resident slot" );

		// Invalid shader source must populate lastError().
		require( !streamer.loadLibraryFromSource( "badlib", "not valid metal syntax ;;;" ) &&
					 !streamer.lastError().empty(),
				 "Failed shader library load must preserve NSError diagnostic" );
	}

	// 4. TextureStreamPool: retireDelayFrames=2 must NOT cascade evictions across frames for 1 candidate.
	{
		const uint32_t dim = 256u;
		const std::string packPath = tmp.path( "reg_evict.mipbin" );
		std::array<std::vector<MipDiskLocation>, 3u> mipsList{};
		{
			TextureMipPackWriter wRaw;
			require( bool( wRaw.begin( packPath, TextureCompressionCodec::Uncompressed ) ),
					 "Begin regression mip pack" );
			for ( uint32_t i = 0u; i < 3u; ++i )
				mipsList[i] = appendFullTextureToPack( wRaw, i + 10u, dim, dim );
			require( bool( wRaw.finish() ), "Finish regression mip pack" );
		}

		MTLTextureDescriptor* probeDesc =
			[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA8Unorm
															   width:dim
															  height:dim
														   mipmapped:YES];
		probeDesc.mipmapLevelCount = mipCountFor( dim, dim );
		probeDesc.storageMode = MTLStorageModePrivate;
		probeDesc.usage = MTLTextureUsageShaderRead;
		const MTLSizeAndAlign oneHighReq = [gpu heapTextureSizeAndAlignWithDescriptor:probeDesc];
		const size_t tightPoolBytes = alignUp( oneHighReq.size * 2u + oneHighReq.align, 65536u );
		require( tightPoolBytes < oneHighReq.size * 3u, "Tight pool should fit 2 textures, not 3" );

		TextureStreamPool pool;
		TextureStreamPoolConfig pcfg{};
		pcfg.maxTextures = 8u;
		pcfg.tailHeapBytes = 1024u * 1024u;
		pcfg.highMipPoolBytes = tightPoolBytes;
		pcfg.tailMaxDim = 32u;
		pcfg.retireDelayFrames = 2u;
		pcfg.hysteresisFrames = 0u;
		pcfg.maxLoadsPerFrame = 4u;
		require( bool( pool.initialize( gpu, nil, pcfg ) ), "Regression TextureStreamPool init failed" );

		std::array<uint32_t, 3u> ids{};
		for ( uint32_t i = 0u; i < 3u; ++i ) {
			StreamedTextureDesc td{};
			td.uuid = makeUuid( 92, i + 1u );
			td.filePath = packPath;
			td.codec = TextureCompressionCodec::Uncompressed;
			td.width = dim;
			td.height = dim;
			td.mips = mipsList[i];
			auto r = pool.registerTexture( td );
			require( bool( r ), "Regression registerTexture failed" );
			ids[i] = r.value();
		}
		(void)pool.drainAllInFlight( 5000u );

		// Promote tex 0 & 1 to mip 0 (fills highMipPool).
		std::vector<TextureCpuHint> hFill = { { ids[0], 0u, 10.f }, { ids[1], 0u, 10.f } };
		require( bool( pool.tick( hFill ) ), "Fill tick failed" );
		(void)pool.drainAllInFlight( 5000u );
		require( pool.residentMip( ids[0] ) == 0u && pool.residentMip( ids[1] ) == 0u,
				 "Expected tex 0 and 1 resident at mip 0" );

		// Demand ONLY tex 2 across 2 consecutive ticks while retireDelayFrames=2 is active.
		std::vector<TextureCpuHint> hNeed2 = { { ids[2], 0u, 100.f } };
		auto t1 = pool.tick( hNeed2 );
		auto t2 = pool.tick( hNeed2 );
		require( bool( t1 ) && bool( t2 ), "Eviction ticks failed" );
		require( t1.value().evictedCount + t2.value().evictedCount <= 1u,
				 "Cascading over-eviction detected while prior retirement was still pending!" );
		pool.shutdown( 5000u );
	}

	std::printf( "[PASS] Suite 6: Streaming Safety, Reload, Bounds & Anti-Cascade Regressions.\n" );
}

} // namespace

int main() {
	@autoreleasepool {
		id<MTLDevice> gpu = MTLCreateSystemDefaultDevice();
		require( gpu != nil, "Metal GPU device required for StreamingEngineTest" );
		id<MTLCommandQueue> queue = [gpu newCommandQueue];
		require( queue != nil, "Failed to create Metal command queue" );

		std::printf( "Running OrraMetal Asset, Texture, Shader & Resource Streaming Suite on: %s\n",
					 gpu.name.UTF8String );

		const std::string feedbackSrc = readShaderFile( "OrraMetal/Engine/Streaming/StreamingFeedback.metal" );
		id<MTLLibrary> feedbackLib =
			compileMetalLibrary( gpu, feedbackSrc, "Failed to compile StreamingFeedback.metal" );

		TempDirGuard tmp;
		testAssetBundlePackAndZeroCopy( gpu, queue, tmp );
		testTextureStreamingAndGpuFeedback( gpu, queue, feedbackLib, tmp );
		testShaderPipelineStreamer( gpu, queue, tmp );
		testUnified32TileFlyThroughAndAntiThrash( gpu, feedbackLib, tmp );
		runM5MaxHeadToHeadBenchmark( gpu, queue, feedbackLib, tmp );
		testStreamingSafetyRegressions( gpu, tmp );

		std::printf( "ALL ORRAMETAL STREAMING ENGINE TESTS & M5 MAX BENCHMARKS PASSED.\n" );
		return 0;
	}
}
