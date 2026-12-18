// Persistence: a save that says when it is damaged, and a recording that can be wound back.

#include "Studio/Bench/Bind.hpp"
#include "Engine/Persistence/SaveReplaySystem.hpp"

#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <span>
#include <vector>

using namespace engine::persistence;
namespace fx = engine::fx;

namespace {

// --- An archive ---------------------------------------------------------------------------------------

struct Saved {
	uint32_t chunks = 3, chunkBytes = 256;
	uint64_t worldSeed = 2026, simTick = 7200;
};

// One byte of the archive turned over, as a failing disk might. Its header is the first 64.
struct Damage {
	int32_t damagedByte = 70;
};

struct Sealed {
	std::vector<uint8_t> bytes;
};

// What the reader made of it: which of its checks refused it, or what it read.
struct Verified {
	SaveError error = SaveError::None;
	uint32_t archiveBytes = 0, chunksRead = 0, schemaVersion = 0;
	uint64_t payloadBytes = 0;
	uint32_t crc32 = 0;
};

// --- A recording --------------------------------------------------------------------------------------
// A ring is handed the game's own state and step. This one is the engine test's, made smaller.

struct World {
	int32_t xMm = 0, yMm = 0, vxMm = 0, vyMm = 0;
	uint32_t actions = 0;

	void step( const QuantizedInputFrame& in ) noexcept {
		vxMm = vxMm * 7 / 8 + in.moveX / 256;
		vyMm = vyMm * 7 / 8 + in.moveY / 256;
		xMm += vxMm;
		yMm += vyMm;
		actions = actions * 31u + in.actionMask;
	}
	[[nodiscard]] uint64_t digest() const noexcept {
		uint64_t hash = 14695981039346656037ull;
		for ( const uint32_t each : { uint32_t( xMm ), uint32_t( yMm ), uint32_t( vxMm ), uint32_t( vyMm ), actions } )
			hash = ( hash ^ each ) * 1099511628211ull;
		return hash;
	}
	[[nodiscard]] std::array<uint8_t, 20> bytes() const noexcept {
		std::array<uint8_t, 20> out{};
		std::memcpy( out.data(), this, out.size() );
		return out;
	}
	[[nodiscard]] bool restore( std::span<const uint8_t> from ) noexcept {
		if ( from.size() != 20 )
			return false;
		std::memcpy( this, from.data(), from.size() );
		return true;
	}
};
static_assert( sizeof( World ) == 20 );

struct Tape {
	uint32_t ticks = 6000, keyframeEveryTicks = 60;
};

struct Scrub {
	uint32_t targetTick = 4500;
};

const orra::bench::Bound persistence{ []( orra::bench::Bindings& bind ) {
	constexpr std::string_view header = "OrraMetal/Engine/Persistence/SaveReplaySystem.hpp";

	bind.at( header, "Save archive checks against a damaged byte" )
		.config<SaveReplaySystemConfig>()
		.input<Damage>()
		.input<Saved>( "saved" )
		.limit( "damagedByte", -1, 4096 )
		.limit( "saved.chunks", 0, 16 )
		.limit( "saved.chunkBytes", 0, 4096 )
		.make( []( const SaveReplaySystemConfig& config, const Saved& in ) {
			SaveArchiveWriter writer( config.archiveSchemaVersion, in.worldSeed, 0xB01Dull, in.simTick, 0ull,
									  kSaveFlagDeltaEntities );
			std::vector<uint8_t> payload( in.chunkBytes );
			for ( uint32_t i = 0; i < in.chunks; ++i ) {
				for ( size_t at = 0; at < payload.size(); ++at )
					payload[at] = uint8_t( at * 7u + i );
				writer.addChunk( i ? kTagEntityDelta : kTagWorldState, 1u, payload );
			}
			return Sealed{ writer.finalize() };
		} )
		.answer( []( const Sealed& sealed, const Damage& in ) {
			std::vector<uint8_t> bytes = sealed.bytes;
			if ( in.damagedByte >= 0 && size_t( in.damagedByte ) < bytes.size() )
				bytes[size_t( in.damagedByte )] = uint8_t( ~bytes[size_t( in.damagedByte )] );
			Verified out;
			out.archiveBytes = uint32_t( bytes.size() );
			const auto read = SaveArchiveReader::parseAndVerify( bytes );
			if ( !read ) {
				out.error = read.error();
				return out;
			}
			const SaveArchiveHeader& head = read.value().header;
			out.chunksRead = uint32_t( read.value().chunks.size() );
			out.schemaVersion = head.schemaVersion;
			out.payloadBytes = head.payloadBytes;
			out.crc32 = head.crc32;
			return out;
		} )
		.sweep( "damagedByte", -1, 127 );

	bind.at( header, "Time scrub from the nearest keyframe in a ring", "Scrub" )
		.config<SaveReplaySystemConfig>()
		.input<Scrub>()
		.input<Tape>( "tape" )
		.limit( "targetTick", 0, 20000 )
		.limit( "tape.ticks", 1, 20000 )
		.limit( "tape.keyframeEveryTicks", 1, 2000 )
		.make( []( const SaveReplaySystemConfig& config, const Tape& in ) {
			auto ring = std::make_unique<TimeScrubRing>( config );
			World world;
			for ( uint32_t tick = 0; tick < in.ticks; ++tick ) {
				// The stick goes round and a button is pressed now and then, as in the engine's own test.
				const float angle = float( tick ) * .09f;
				const QuantizedInputFrame frame =
					QuantizedInputFrame::make( tick, ( tick % 17u ) < 4u ? 1u : 0u, std::cos( angle ), std::sin( angle ) );
				world.step( frame );
				ring->recordTick( frame, world.digest() );
				if ( tick % in.keyframeEveryTicks == 0 )
					(void)ring->recordKeyframe( tick, world.bytes(), world.digest() );
			}
			return ring;
		} )
		.answer( []( const TimeScrubRing& ring, const Scrub& in ) {
			World world;
			return ring.scrubToTick(
				in.targetTick, [&]( std::span<const uint8_t> keyframe ) { return world.restore( keyframe ); },
				[&]( const QuantizedInputFrame& frame ) { world.step( frame ); }, [&] { return world.digest(); } );
		} )
		.answer( "oldestAvailableTick", []( const TimeScrubRing& ring ) { return ring.oldestAvailableTick(); } )
		.sweep( "targetTick", 1800, 5999 );
} };

} // namespace
