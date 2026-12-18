// Streaming: a bundle of assets as it is written for a disk and read back from one.

#include "Studio/Bench/Bind.hpp"
#include "Engine/Streaming/AssetBundlePack.hpp"

#include <array>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

using namespace engine::streaming;
namespace fx = engine::fx;

namespace {

// The ids of the engine's own test.
[[nodiscard]] Uuid uuid( uint32_t domain, uint32_t id ) {
	Uuid out{};
	std::memcpy( out.bytes.data(), &domain, 4 );
	std::memcpy( out.bytes.data() + 4, &id, 4 );
	const uint64_t tag = 0x4F5252415354524DULL ^ ( uint64_t( domain ) << 32 ) ^ uint64_t( id );
	std::memcpy( out.bytes.data() + 8, &tag, 8 );
	return out;
}

// What its assets need of each other. The manifest needs the tile and the geometry, and the tile needs the geometry
// and the texture: the geometry is needed twice and listed once.
enum class Needs { Diamond, Cyclic, Missing };

// What a failing disk does to the file after it is written. Each is one of the engine test's own.
enum class Damage { None, HeaderByte, TocByte, StoredPayloadByte, Truncated };

// A zone of four assets. The texture is the engine test's blob of runs of sixteen equal bytes, with noise in it.
struct Bundle {
	uint32_t pageAlignmentBytes = kOrraPakDefaultPageAlign;
	AssetCompression textureCompression = AssetCompression::Lz4;
	uint32_t textureKiB = 128;
	float textureNoise01 = 0.f;
	uint32_t seed = 1;
	bool forceCompression = false;
	Needs needs = Needs::Diamond;
	Damage damage = Damage::None;
	bool verifyAllEntries = true;
};

// A PackEntry, with its kinds by name. Its tag is its place in the order the assets were added.
struct Entry {
	uint32_t userTag = 0;
	AssetKind kind{};
	AssetCompression compression{};
	uint64_t dataOffset = 0, storedBytes = 0, uncompressedBytes = 0, paddedDiskBytes = 0;
	uint32_t depCount = 0;
};

// What the writer said it wrote, what the reader found in the file's header, and the texture read back.
struct Opened {
	uint32_t assetCount = 0, depTableEntries = 0;
	uint64_t totalUncompressedBytes = 0, totalStoredBytes = 0, fileTotalBytes = 0;
	uint32_t pageAlignment = 0;
	uint64_t tocOffset = 0, tocByteSize = 0, depTableByteSize = 0;
	uint64_t textureReadBytes = 0;
	std::vector<Entry> entries;
	// What has to be loaded before the manifest, first to last.
	std::vector<Entry> manifestLoadOrder;
};

[[nodiscard]] Entry entryOf( const PackEntry& from ) {
	return { from.userTag,		 AssetKind( from.kind ), AssetCompression( from.compression ), from.dataOffset,
			 from.storedBytes, from.uncompressedBytes, from.paddedDiskBytes,				   from.depCount };
}

void turn( const std::string& path, uint64_t byte, uint8_t bits ) {
	std::fstream file( path, std::ios::in | std::ios::out | std::ios::binary );
	file.seekg( std::streamoff( byte ) );
	const char was = char( file.get() );
	file.seekp( std::streamoff( byte ) );
	file.put( char( uint8_t( was ) ^ bits ) );
}

const orra::bench::Bound bundles{ []( orra::bench::Bindings& bind ) {
	bind.at( "OrraMetal/Engine/Streaming/AssetBundlePack.hpp", "Bundle compression, page alignment, load order and damage refusal" )
		.input<Bundle>()
		.limit( "pageAlignmentBytes", 4096, kOrraPakLargePageAlign )
		.limit( "textureKiB", 1, 1024 )
		.limit( "textureNoise01", 0., 1. )
		.answer( []( const Bundle& in, orra::bench::Scratch& scratch ) -> fx::Result<Opened, StreamError> {
			using Answer = fx::Result<Opened, StreamError>;
			const Uuid geometry = uuid( 1, 6 ), texture = uuid( 1, 5 ), tile = uuid( 1, 4 ), manifest = uuid( 1, 3 );

			// 16384 floats, which is a page of 64 KiB, as the engine's test stores for the GPU to read in place.
			std::vector<float> floats( 16384 );
			for ( size_t i = 0; i < floats.size(); ++i )
				floats[i] = float( i % 64 + 1 );
			const std::span<const uint8_t> geometryBytes( reinterpret_cast<const uint8_t*>( floats.data() ),
														  floats.size() * sizeof( float ) );
			std::vector<uint8_t> texels( size_t( in.textureKiB ) * 1024 );
			uint32_t random = in.seed * 2654435761u + 1u;
			for ( size_t i = 0; i < texels.size(); ++i ) {
				random ^= random << 13;
				random ^= random >> 17;
				random ^= random << 5;
				const bool noise = float( random >> 8 & 0xFFFFu ) < in.textureNoise01 * 65536.f;
				texels[i] = noise ? uint8_t( random ) : uint8_t( i / 16 );
			}
			const std::array<uint8_t, 16> small{ 1, 2, 3, 4 };

			AssetBundleWriter writer( in.pageAlignmentBytes );
			const Uuid geometryNeeds[1] = { manifest };
			const Uuid tileNeeds[3] = { geometry, texture, uuid( 99, 4 ) };
			const Uuid manifestNeeds[2] = { tile, geometry };
			const auto added = [&]( const fx::Result<fx::Unit, StreamError>& one ) { return one ? StreamError::Ok : one.error(); };
			for ( const StreamError problem :
				  { added( writer.addAsset( geometry, AssetKind::Geometry, geometryBytes, AssetCompression::None,
											std::span( geometryNeeds ).first( in.needs == Needs::Cyclic ? 1 : 0 ), 0 ) ),
					added( writer.addAsset( texture, AssetKind::TextureMips, texels, in.textureCompression, {}, 1,
											in.forceCompression ) ),
					added( writer.addAsset( tile, AssetKind::StaticTile, small, AssetCompression::None,
											std::span( tileNeeds ).first( in.needs == Needs::Missing ? 3 : 2 ), 2 ) ),
					added( writer.addAsset( manifest, AssetKind::ZoneManifest, small, AssetCompression::None, manifestNeeds, 3 ) ) } )
				if ( problem != StreamError::Ok )
					return Answer::failure( problem );

			const std::string path = ( scratch.folder() / "zone.orrapak" ).string();
			const auto written = writer.writeToFile( path );
			if ( !written )
				return Answer::failure( written.error() );

			AssetBundleReader reader;
			if ( in.damage != Damage::None ) {
				// Where its parts are is asked of the file as it was written.
				if ( const auto sound = reader.open( path ); !sound )
					return Answer::failure( sound.error() );
				const uint64_t toc = reader.archiveHeader().tocOffset, stored = reader.findEntry( texture )->dataOffset;
				reader = AssetBundleReader();
				if ( in.damage == Damage::HeaderByte )
					turn( path, 20, 0x80 );
				else if ( in.damage == Damage::TocByte )
					turn( path, toc + 4, 0x20 );
				else if ( in.damage == Damage::StoredPayloadByte )
					turn( path, stored + 17, 0x10 );
				else
					std::filesystem::resize_file( path, written.value().fileTotalBytes - 64 );
			}
			if ( const auto opened = reader.open( path, in.verifyAllEntries ); !opened )
				return Answer::failure( opened.error() );

			const AssetBundleWriter::WriteStats& stats = written.value();
			const OrraPakHeader& header = reader.archiveHeader();
			Opened out{ stats.assetCount,	 stats.depTableEntries, stats.totalUncompressedBytes, stats.totalStoredBytes,
						stats.fileTotalBytes, header.pageAlignment,	header.tocOffset,			  header.tocByteSize,
						header.depTableByteSize, 0, {}, {} };
			for ( const PackEntry& each : reader.allEntries() )
				out.entries.push_back( entryOf( each ) );
			for ( const Uuid& each : reader.transitiveDeps( manifest ) )
				out.manifestLoadOrder.push_back( entryOf( *reader.findEntry( each ) ) );
			std::vector<uint8_t> read( texels.size() );
			const auto decoded = reader.readIntoBuffer( texture, read, true );
			if ( !decoded )
				return Answer::failure( decoded.error() );
			out.textureReadBytes = decoded.value();
			return Answer::success( std::move( out ) );
		} )
		.sweep( "textureNoise01", 0., 1. );
} };

} // namespace
