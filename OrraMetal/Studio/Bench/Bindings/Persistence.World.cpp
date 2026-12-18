// Persistence: an open world saved as what has changed in it, cell by cell.

#include "Studio/Bench/Bind.hpp"
#include "Engine/Persistence/Frontier/StreamingWorldDeltaStore.hpp"

#include <cstdint>
#include <cstring>

using namespace engine::persistence::frontier;
using engine::core::Uuid;
namespace fx = engine::fx;

namespace {

// A world of cells, and how much of it somebody has changed. Some of what was changed is put back as it was.
struct World {
	uint32_t cells = 16, entitiesPerCell = 128;
	float changedShare01 = .02f, putBackShare01 = 0.f;
	uint64_t worldSeed = 0x5EED2026;
};

// What the store keeps, what its archive weighs, and what a second store reads back from it. A
// DeltaArchiveStats and a QuickLoadReport without their times and their threads.
struct Kept {
	// Cells the store would not take, since it holds as many as it may.
	uint32_t cellsRefused = 0;
	uint64_t storeEntityDeltas = 0;
	uint32_t snapshotCells = 0;
	uint64_t archiveEntityDeltas = 0, uncompressedPayloadBytes = 0, compressedArchiveBytes = 0;
	uint32_t loadedCells = 0;
	uint64_t loadedEntityDeltas = 0;
	uint32_t unknownFieldsSkipped = 0, migratedEntities = 0;
};

[[nodiscard]] Uuid uuidOf( uint32_t cell, uint32_t entity ) noexcept {
	Uuid out{};
	std::memcpy( out.bytes.data(), &cell, 4 );
	std::memcpy( out.bytes.data() + 4, &entity, 4 );
	out.bytes[15] = 1;
	return out;
}

// Whether a share of the entities takes this one, spread evenly through each cell.
[[nodiscard]] bool within( uint32_t cell, uint32_t entity, uint32_t salt, float share01 ) noexcept {
	const uint32_t spread = ( entity * 2654435761u + cell * 40503u + salt * 7919u ) >> 8u;
	return float( spread ) < share01 * 16777216.f;
}

const orra::bench::Bound world{ []( orra::bench::Bindings& bind ) {
	bind.at( "OrraMetal/Engine/Persistence/Frontier/StreamingWorldDeltaStore.hpp", "Sparse per-cell world delta archive and quick-load" )
		.config<StreamingWorldDeltaStoreConfig>()
		.input<World>()
		.limit( "cells", 1, 64 )
		.limit( "entitiesPerCell", 1, 512 )
		.limit( "changedShare01", 0., 1. )
		.limit( "putBackShare01", 0., 1. )
		.answer( []( const World& in, const StreamingWorldDeltaStoreConfig& config ) -> fx::Result<Kept, DeltaStoreError> {
			using Answer = fx::Result<Kept, DeltaStoreError>;
			StreamingWorldDeltaStore store( config, 3u, 0xDEADBEEF12345678ull, in.worldSeed );
			const std::vector<uint8_t> health = field_value::encodeF32( 100.f ), hurt = field_value::encodeF32( 37.5f );
			const std::vector<uint8_t> stood = field_value::encodeVec3( 1.f, 2.f, 3.f ), moved = field_value::encodeVec3( 1.f, 2.f, 2.25f );
			Kept out;
			for ( uint32_t cell = 0; cell < in.cells; ++cell ) {
				const WorldCellCoord coord{ int32_t( cell % 8u ) - 4, int32_t( cell / 8u ) - 4, 0 };
				out.cellsRefused += !store.bindCellBaseline( coord, uuidOf( cell, 0xFFFFFFFFu ), uint64_t( cell + 1u ) * 0x9e3779b9ull );
				for ( uint32_t entity = 0; entity < in.entitiesPerCell; ++entity ) {
					if ( !within( cell, entity, 0u, in.changedShare01 ) )
						continue;
					// One in seven is looted and gone, one is carved terrain that moved, and the rest are hurt.
					const DeltaDomain domain = DeltaDomain( entity % 7u );
					const Uuid uuid = uuidOf( cell, entity );
					const bool back = within( cell, entity, 1u, in.putBackShare01 );
					if ( domain == DeltaDomain::ContainerLoot ) {
						(void)store.markEntityRemovedFromBaseline( coord, uuid, domain );
					} else if ( domain == DeltaDomain::TerrainCarve ) {
						(void)store.recordFieldDelta( coord, uuid, domain, 6u, FieldWireType::Vec3F32, moved, stood );
						if ( back )
							(void)store.recordFieldDelta( coord, uuid, domain, 6u, FieldWireType::Vec3F32, stood, stood );
					} else {
						(void)store.recordFieldDelta( coord, uuid, domain, 1u, FieldWireType::Fixed32, hurt, health );
						if ( back )
							(void)store.recordFieldDelta( coord, uuid, domain, 1u, FieldWireType::Fixed32, health, health );
					}
				}
			}
			out.storeEntityDeltas = store.totalEntityDeltaCount();
			const WorldDeltaSnapshot snapshot = store.captureCowSnapshot();
			out.snapshotCells = uint32_t( snapshot.cellCount() );
			DeltaArchiveStats stats{};
			const auto archive = StreamingWorldDeltaStore::serializeSnapshotParallel( snapshot, config, &stats );
			if ( !archive )
				return Answer::failure( archive.error() );
			out.archiveEntityDeltas = stats.entityDeltaCount;
			out.uncompressedPayloadBytes = stats.uncompressedPayloadBytes;
			out.compressedArchiveBytes = stats.compressedArchiveBytes;
			StreamingWorldDeltaStore restored( config );
			const auto loaded = restored.quickLoadArchive( archive.value() );
			if ( !loaded )
				return Answer::failure( loaded.error() );
			out.loadedCells = loaded.value().cellCount;
			out.loadedEntityDeltas = loaded.value().entityDeltaCount;
			out.unknownFieldsSkipped = loaded.value().unknownFieldsSkipped;
			out.migratedEntities = loaded.value().migratedEntities;
			return Answer::success( out );
		} )
		.sweep( "changedShare01", 0., .25 );
} };

} // namespace
