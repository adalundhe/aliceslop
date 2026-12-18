// Core: what is cooked into one block of bytes and used where it lies.

#include "Studio/Bench/Bind.hpp"
#include "Engine/Core/CoreFile.hpp"
#include "Engine/Core/StaticTileBlob.hpp"

#include <cstddef>
#include <numeric>

namespace core = engine::core;

namespace {

// --- CoreFiles ---------------------------------------------------------------------------------------------
// The engine test's two resources: a polymorphic leaf, and a parent with a pointer into its own bytes and a
// link to another file. Here the parents are a chain, each linked to the file before it.

struct PolyResource {
	virtual ~PolyResource() = default;
	virtual float evaluate( float x ) const = 0;
};
struct LinearPoly final : PolyResource {
	float slope = 0.f, bias = 0.f;
	float evaluate( float x ) const override { return slope * x + bias; }
};
struct ParentAsset {
	core::OffsetPtr<uint32_t> inlinePayload;
	core::UuidLink dependency;
	uint32_t count = 0;
};

// As the planner says, or the root before what it depends on, which the streamer refuses.
enum class MountOrder { BottomUp, RootFirst };

// A block is taken from the heap before the files are mounted and given back after, so that compaction has to
// slide every one of them. One bit of the root's file may be turned over first.
struct Chain {
	uint32_t files = 4, payloadValues = 4;
	MountOrder order = MountOrder::BottomUp;
	uint32_t spacerBytes = 4096;
	int32_t damagedByte = -1;
	float slope = 3.5f, bias = 1.25f, x = 2.f;
};

// What a file's header says of it, as the streamer read it.
struct Packed {
	uint32_t totalBytes = 0, payloadBytes = 0, exportCount = 0, importCount = 0, vtablePatchCount = 0;
};

struct Mounted {
	uint32_t plannedFiles = 0;
	bool leafPlannedFirst = false;
	Packed leaf, root;
	uint32_t mountedFileCount = 0;
	uint64_t mountedMetaBytes = 0, uuidTableBytes = 0, heapUsedBytes = 0;
	uint64_t movedBytes = 0;
	uint32_t linksResolved = 0;
	float leafValue = 0.f;
	uint32_t firstInlineValue = 0;
	uint64_t unmountedFiles = 0, heapUsedAfterUnmountBytes = 0;
};

// The id of a file, or of what it exports, with the file's number in its last byte.
[[nodiscard]] core::Uuid idOf( uint8_t kind, uint32_t file ) {
	return core::Uuid{ { 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, kind, uint8_t( file + 1u ) } };
}
constexpr uint8_t fileId = 1, exportId = 2;

[[nodiscard]] Packed packed( std::span<const uint8_t> blob ) {
	core::CoreFileHeader header{};
	if ( !core::CoreStreamer::validateBlob( blob, header ) )
		return {};
	return { header.totalBytes, header.payloadBytes, header.exportCount, header.importCount, header.vtablePatchCount };
}

[[nodiscard]] Mounted mounted( const Chain& in ) {
	static constexpr uint64_t polyType = core::typeIdOf( "orra::bench::LinearPoly" );
	core::VTableRegistry vtables;
	vtables.registerType<LinearPoly>( polyType );

	std::vector<std::vector<uint8_t>> blobs;
	{
		core::CoreFileBuilder builder( idOf( fileId, 0 ) );
		LinearPoly poly;
		poly.slope = in.slope;
		poly.bias = in.bias;
		builder.writeObject( poly, idOf( exportId, 0 ), polyType );
		blobs.push_back( builder.build() );
	}
	for ( uint32_t file = 1; file < in.files; ++file ) {
		core::CoreFileBuilder builder( idOf( fileId, file ) );
		ParentAsset parent{};
		parent.count = in.payloadValues;
		const uint32_t at = builder.writeObject( parent, idOf( exportId, file ) );
		for ( uint32_t i = 0; i < in.payloadValues; ++i ) {
			const uint32_t valueAt = builder.writeObject( uint32_t( 10u * ( i + 1u ) ) );
			if ( i == 0 )
				builder.linkOffset( at + uint32_t( offsetof( ParentAsset, inlinePayload ) ), valueAt );
		}
		builder.addImport( at + uint32_t( offsetof( ParentAsset, dependency ) ), idOf( exportId, file - 1 ) );
		blobs.push_back( builder.build() );
	}
	if ( in.damagedByte >= 0 && size_t( in.damagedByte ) < blobs.back().size() )
		blobs.back()[size_t( in.damagedByte )] ^= 0x40;

	Mounted out;
	out.leaf = packed( blobs.front() );
	out.root = packed( blobs.back() );

	const core::Uuid rootExport = idOf( exportId, in.files - 1 );
	std::vector<uint32_t> order;
	if ( in.order == MountOrder::BottomUp ) {
		const std::vector<core::Uuid> planned =
			core::CoreStreamer::bottomUpOrder( rootExport, [&]( const core::Uuid& id ) -> std::span<const uint8_t> {
				const size_t file = size_t( id.bytes[15] ) - 1u;
				return file < blobs.size() ? std::span<const uint8_t>( blobs[file] ) : std::span<const uint8_t>();
			} );
		out.plannedFiles = uint32_t( planned.size() );
		out.leafPlannedFirst = !planned.empty() && planned.front() == idOf( exportId, 0 );
		for ( const core::Uuid& id : planned )
			order.push_back( uint32_t( id.bytes[15] ) - 1u );
	} else {
		for ( uint32_t file = in.files; file-- > 0; )
			order.push_back( file );
	}

	core::RelocatableHeap heap( 1024 * 1024 );
	core::GlobalUuidTable table( 64 );
	core::CoreStreamer streamer( heap, table, vtables );
	const core::RelocatableHandle spacer = in.spacerBytes ? heap.allocate( in.spacerBytes, 64 ) : core::RelocatableHandle{};
	for ( const uint32_t file : order )
		(void)streamer.mountInPlace( blobs[file] );
	heap.free( spacer );
	out.movedBytes = heap.defragmentStep( 1024 * 1024 );

	// From the root down its links to the leaf, after everything has moved.
	const void* at = streamer.resolve<void>( rootExport );
	for ( uint32_t file = in.files - 1; file > 0 && at; --file ) {
		const auto* parent = static_cast<const ParentAsset*>( at );
		if ( file == in.files - 1 && parent->inlinePayload )
			out.firstInlineValue = *parent->inlinePayload;
		at = parent->dependency.resolveRaw( heap );
		out.linksResolved += at != nullptr;
	}
	if ( at )
		out.leafValue = static_cast<const PolyResource*>( at )->evaluate( in.x );

	const core::CoreStreamer::MemoryStats stats = streamer.memoryStats();
	out.mountedFileCount = stats.mountedFileCount;
	out.mountedMetaBytes = stats.mountedMetaBytes;
	out.uuidTableBytes = stats.uuidTableBytes;
	out.heapUsedBytes = stats.heapUsedBytes;

	std::vector<core::Uuid> files;
	for ( uint32_t file = in.files; file-- > 0; )
		files.push_back( idOf( fileId, file ) );
	out.unmountedFiles = streamer.unmountBatch( files );
	out.heapUsedAfterUnmountBytes = heap.usedBytes();
	return out;
}

// --- Static tiles ------------------------------------------------------------------------------------------

// The engine test's parcel: boxes of 80 cm in a row every metre along X, a quad each, and a frustum that is a
// box from 200 to 600 cm. One bit of the cooked tile may be turned over before it is looked at.
struct Parcel {
	uint32_t clusters = 16;
	float spacingCm = 100.f, sizeCm = 80.f;
	float frustumMinXCm = 200.f, frustumMaxXCm = 600.f;
	uint32_t requiredFilterBits = 1;
	int32_t damagedByte = -1;
};

struct Seen {
	uint32_t firstIndex = 0, indexCount = 0;
	simd_float3 boundsMinCm{}, boundsMaxCm{};
};

struct Culled {
	uint32_t visibleClusters = 0;
	bool valid = false;
	uint32_t vertexCount = 0, indexCount = 0, clusterCount = 0, bvhNodeCount = 0, totalBytes = 0;
	simd_float3 boundsMinCm{}, boundsMaxCm{};
	std::vector<Seen> visible;
};

const orra::bench::Bound files{ []( orra::bench::Bindings& bind ) {
	bind.at( "OrraMetal/Engine/Core/CoreFile.hpp", "CoreFile packing, bottom-up mount order and relocation" )
		.input<Chain>()
		.limit( "files", 1, 64 )
		.limit( "payloadValues", 0, 4096 )
		.limit( "spacerBytes", 0, 262144 )
		.limit( "damagedByte", -1, 65536 )
		.answer( []( const Chain& in ) { return mounted( in ); } )
		.sweep( "files", 1, 64 );

	bind.at( "OrraMetal/Engine/Core/StaticTileBlob.hpp", "Static tile cooking and QBVH4 frustum culling" )
		.input<Parcel>()
		.limit( "clusters", 0, 1024 )
		.limit( "spacingCm", 1., 1000. )
		.limit( "sizeCm", 1., 1000. )
		.limit( "frustumMinXCm", -1000., 100000. )
		.limit( "frustumMaxXCm", -1000., 100000. )
		.limit( "requiredFilterBits", 0, 15 )
		.limit( "damagedByte", -1, 1 << 20 )
		.answer( []( const Parcel& in ) {
			std::vector<core::PackedStaticVertex> vertices( size_t( in.clusters ) * 4u );
			std::vector<uint32_t> indices( size_t( in.clusters ) * 6u );
			std::iota( indices.begin(), indices.end(), 0u );
			std::vector<core::TileClusterBatch> clusters;
			for ( uint32_t i = 0; i < in.clusters; ++i ) {
				core::TileClusterBatch cluster{};
				cluster.boundsMin = { float( i ) * in.spacingCm, 0.f, 0.f };
				cluster.boundsMax = { float( i ) * in.spacingCm + in.sizeCm, in.sizeCm, in.sizeCm };
				cluster.firstIndex = i * 6u;
				cluster.indexCount = 6u;
				cluster.filterBits = 0x3u;
				clusters.push_back( cluster );
			}
			std::vector<uint8_t> blob =
				core::StaticTileCooker::cook( 1, 2, 0, { 100.f, 200.f, 0.f }, vertices, indices, std::move( clusters ) );
			if ( in.damagedByte >= 0 && size_t( in.damagedByte ) < blob.size() )
				blob[size_t( in.damagedByte )] ^= 0x40;

			Culled out;
			out.valid = core::SpatialRingStreamer::validateStaticTileBlob( blob );
			const auto* tile = reinterpret_cast<const core::StaticTileHeader*>( blob.data() );
			out.vertexCount = tile->vertexCount;
			out.indexCount = tile->indexCount;
			out.clusterCount = tile->clusterCount;
			out.bvhNodeCount = tile->bvhNodeCount;
			out.totalBytes = tile->totalBytes;
			out.boundsMinCm = tile->boundsMin;
			out.boundsMaxCm = tile->boundsMax;
			// A tile that does not hold is never looked into, as the streamer never commits one.
			if ( !out.valid )
				return out;
			const simd_float4 planes[6] = {
				{ 1.f, 0.f, 0.f, -in.frustumMinXCm }, { -1.f, 0.f, 0.f, in.frustumMaxXCm }, { 0.f, 1.f, 0.f, 100.f },
				{ 0.f, -1.f, 0.f, 200.f },			  { 0.f, 0.f, 1.f, 100.f },				{ 0.f, 0.f, -1.f, 200.f },
			};
			core::cullTileFrustumNEON( *tile, planes, simd_float3{ 0.f, 0.f, 0.f }, uint16_t( in.requiredFilterBits ),
									   [&]( const core::TileClusterBatch& seen ) {
										   ++out.visibleClusters;
										   out.visible.push_back(
											   { seen.firstIndex, seen.indexCount, seen.boundsMin, seen.boundsMax } );
									   } );
			return out;
		} )
		.sweep( "frustumMaxXCm", 0., 1700. );
} };

} // namespace
