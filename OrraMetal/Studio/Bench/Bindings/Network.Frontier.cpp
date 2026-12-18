// Network: what a server believes of a shot it hears of late, what it sends of a crowd, and what two devices
// make of one save. Nothing here opens a line: these are the parts that decide, on either end of one.

#include "Studio/Bench/Bind.hpp"
#include "Engine/Network/Frontier/EncryptedDeltaReplication.hpp"
#include "Engine/Network/Frontier/RollbackNetcodeCloudAndPortalStreaming.hpp"

#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

using namespace engine::network::frontier;
namespace fx = engine::fx;

namespace {

// --- A shot heard late --------------------------------------------------------------------------------

// Somebody runs past along x. Its three capsules are the engine test's: pelvis, chest and head.
struct Runner {
	float speedMps = 10.f;
};

// The shooter sees the runner this much late and aims at the head as seen. The server rewinds to then, or not.
struct Shot {
	float rttMs = 120.f;
	bool rewinds = true;
};

constexpr uint32_t kRunner = 42u, kShooter = 1u, kTicksRecorded = 60u;

// --- A crowd sent within a budget -----------------------------------------------------------------------

struct Crowd {
	uint32_t entities = 400;
};

// The share of the crowd that moves in a tick.
struct Motion {
	float movingShare01 = 0.f;
};

struct Replica {
	DeltaSnapshotQuantizer server, client;
	SpatialRelevancyLod relevancy;
	std::vector<ReplicatedEntityState> truth, seen;
	std::vector<uint32_t> slots, sent;
	std::vector<uint8_t> dirty, packet;
	uint32_t tick = 1;
};

// One tick's packet, and what whoever received it made of it.
struct Packet {
	uint64_t bytesWritten = 0;
	uint32_t entitiesEncoded = 0, entitiesSkippedUnchanged = 0, entitiesUpdated = 0;
};

// --- One save on two devices --------------------------------------------------------------------------

// What two devices did to one save while neither could reach the other. Device B has the higher replica id.
struct Edits {
	int32_t chapterA = 3, chapterB = 4;
	uint32_t chapterTimestampA = 250, chapterTimestampB = 280;
	uint32_t earnedA = 120, spentA = 40, earnedB = 75, spentB = 25;
	bool aRemovesItem101 = true, bAddsItem101Again = true;
};

struct Merged {
	int64_t chapter = 0, currency = 0;
	bool hasItem101 = false, hasItem102 = false, hasItem201 = false, hasItem202 = false;
	// The same document whichever device is merged into the other.
	Sha256Digest digestAThenB{}, digestBThenA{};
};

// --- What to fetch before it is needed ----------------------------------------------------------------

// Somebody on the way to a portal sixty metres up the z axis, with a chunk ahead and one behind.
struct Viewer {
	RsVec3f posM{ 0.f, 0.f, 0.f };
	float speedMps = 25.f, headingDeg = 0.f;
};

struct Fetch {
	uint64_t chunkId = 0;
	uint32_t worldId = 0;
	float priorityScore = 0.f;
	bool portalDestination = false;
	uint64_t rangeBytes = 0;
};

struct Planned {
	uint32_t requests = 0;
	float firstPriorityScore = 0.f;
	bool firstIsPortalDestination = false;
	std::vector<Fetch> queue;
};

const orra::bench::Bound network{ []( orra::bench::Bindings& bind ) {
	constexpr std::string_view replication = "OrraMetal/Engine/Network/Frontier/EncryptedDeltaReplication.hpp";
	constexpr std::string_view streaming = "OrraMetal/Engine/Network/Frontier/RollbackNetcodeCloudAndPortalStreaming.hpp";

	bind.at( replication, "Lag-compensated hit validation by round-trip time" )
		.config<EncryptedDeltaReplicationConfig>()
		.input<Shot>()
		.input<Runner>( "runner" )
		.limit( "rttMs", 0., 1000. )
		.limit( "runner.speedMps", 0., 40. )
		.make( []( const EncryptedDeltaReplicationConfig& config, const Runner& in ) -> NetResult<LagCompHitboxRing> {
			LagCompHitboxRing ring;
			if ( const auto ready = ring.init( config.lagCompensation ); !ready )
				return netErr<LagCompHitboxRing>( ready.error() );
			const double tickMs = 1000. / config.lagCompensation.serverTickRateHz;
			for ( uint32_t tick = 0; tick < kTicksRecorded; ++tick ) {
				const float x = in.speedMps * float( tick * tickMs * .001 );
				const std::array<HitboxCapsule, 3> capsules{ HitboxCapsule{ { x, .90f, 0.f }, { x, 1.10f, 0.f }, .20f, 0u, 0u },
															 HitboxCapsule{ { x, 1.15f, 0.f }, { x, 1.48f, 0.f }, .22f, 1u, 0u },
															 HitboxCapsule{ { x, 1.60f, 0.f }, { x, 1.72f, 0.f }, .14f, 2u, 1u } };
				if ( const auto kept = ring.recordPose( kRunner, tick, tick * tickMs, capsules ); !kept )
					return netErr<LagCompHitboxRing>( kept.error() );
			}
			return netOk( std::move( ring ) );
		} )
		// By value, since the engine's query is not const.
		.answer( []( LagCompHitboxRing ring, const Shot& in, const Runner& runner, const EncryptedDeltaReplicationConfig& config ) {
			const double serverNowMs = ( kTicksRecorded - 1 ) * 1000. / config.lagCompensation.serverTickRateHz;
			const double seenAtMs = serverNowMs - double( in.rttMs );
			const Vec3f from{ runner.speedMps * float( seenAtMs * .001 ), 1.66f, -10.f };
			return ring.validateRewoundRayHit( from, { 0.f, 0.f, 1.f }, 50.f, in.rewinds ? seenAtMs : serverNowMs, serverNowMs, kShooter );
		} )
		.sweep( "rttMs", 0., 500. );

	bind.at( replication, "Delta snapshots of a crowd under a byte budget", "Delta" )
		.config<EncryptedDeltaReplicationConfig>()
		.input<Motion>()
		.input<Crowd>( "crowd" )
		.limit( "movingShare01", 0., 1. )
		.limit( "crowd.entities", 1, 1024 )
		.make( []( const EncryptedDeltaReplicationConfig& config, const Crowd& in ) -> NetResult<std::unique_ptr<Replica>> {
			using Made = NetResult<std::unique_ptr<Replica>>;
			auto made = std::make_unique<Replica>();
			for ( DeltaSnapshotQuantizer* each : { &made->server, &made->client } )
				if ( const auto ready = each->init( config.quantization, config.replication ); !ready )
					return Made::failure( ready.error() );
			if ( const auto ready = made->relevancy.init( config.replication ); !ready )
				return Made::failure( ready.error() );
			made->truth.resize( in.entities );
			made->seen.resize( in.entities );
			made->slots.resize( in.entities );
			made->sent.resize( in.entities );
			made->dirty.resize( in.entities );
			made->packet.resize( 65536 );
			// A spiral about whoever looks, as in the engine's own test.
			for ( uint32_t i = 0; i < in.entities; ++i ) {
				const float angle = float( i ) * .137f, radius = 2.f + float( i ) * .24f;
				ReplicatedEntityState& each = made->truth[i];
				each.entityId = 1000u + i;
				each.pos = { std::cos( angle ) * radius, .5f * std::sin( angle * 2.f ), std::sin( angle ) * radius };
				each.rot = { 0.f, std::sin( .5f * angle ), 0.f, std::cos( .5f * angle ) };
				each.ownerPeerId = 10u + i % 64u;
				made->seen[i].ownerPeerId = each.ownerPeerId;
				made->slots[i] = i;
			}
			// The first packet is all of it, and is not held to the budget.
			const auto whole = made->server.encodeDeltaSnapshot( 1u, 0u, false, made->truth, made->slots, made->packet.size(), made->packet, made->sent );
			if ( !whole )
				return Made::failure( whole.error() );
			if ( const auto read = made->client.decodeDeltaSnapshot( { made->packet.data(), whole.value().bytesWritten }, made->seen ); !read )
				return Made::failure( read.error() );
			return Made::success( std::move( made ) );
		} )
		.step( []( Replica& replica, const Motion& in, const EncryptedDeltaReplicationConfig& config ) -> NetResult<Packet> {
			const size_t moving = size_t( std::lround( double( in.movingShare01 ) * double( replica.truth.size() ) ) );
			for ( size_t i = 0; i < moving; ++i ) {
				replica.truth[i].pos.x += .12f;
				replica.truth[i].vel = { 7.2f, 0.f, 0.f };
			}
			const RelevancyViewer viewer{ 1u, { 0.f, 0.f, 0.f }, { 1.f, 0.f, 0.f } };
			replica.server.computeAllDirtyMasks( replica.tick, true, replica.truth, replica.dirty );
			const std::span<const uint32_t> ranked = replica.relevancy.accumulateAndRank( viewer, replica.truth, replica.dirty );
			const uint32_t next = replica.tick + 1u;
			const auto sent = replica.server.encodeDeltaSnapshot( next, replica.tick, true, replica.truth, ranked,
																   config.replication.bandwidthBudgetBytesPerTick, replica.packet, replica.sent );
			if ( !sent )
				return netErr<Packet>( sent.error() );
			const auto read = replica.client.decodeDeltaSnapshot( { replica.packet.data(), sent.value().bytesWritten }, replica.seen );
			if ( !read )
				return netErr<Packet>( read.error() );
			replica.relevancy.markSent( { replica.sent.data(), sent.value().entitiesEncoded }, next );
			replica.tick = next;
			return netOk( Packet{ sent.value().bytesWritten, sent.value().entitiesEncoded, sent.value().entitiesSkippedUnchanged,
								  read.value().entitiesUpdated } );
		} )
		// Nobody moves, then everybody does for a third of a second, and then nobody again.
		.over( "movingShare01", { { .2, 0. }, { .2, 1. }, { .5, 1. }, { .5, 0. } } )
		.during( 1., 60. );

	bind.at( streaming, "CRDT cloud save merge of two offline devices" )
		.config<RollbackNetcodeCloudAndPortalStreamingConfig>()
		.input<Edits>()
		.limit( "chapterTimestampA", 101, 1000 )
		.limit( "chapterTimestampB", 101, 1000 )
		.answer( []( const Edits& in, const RollbackNetcodeCloudAndPortalStreamingConfig& config ) {
			// What both had when they last agreed, as in the engine's own test.
			CrdtCloudSaveDocument base;
			base.initialize( config );
			(void)base.setIntRegister( "chapter", 1, 100ull, 0u );
			(void)base.incrementCounter( "currency", 0u, 500ull );
			(void)base.addToSet( "inventory", 101ull, 0u );
			(void)base.addToSet( "inventory", 102ull, 0u );
			CrdtCloudSaveDocument a = base, b = base;
			(void)a.setIntRegister( "chapter", in.chapterA, in.chapterTimestampA, 0u );
			(void)a.incrementCounter( "currency", 0u, in.earnedA );
			(void)a.decrementCounter( "currency", 0u, in.spentA );
			if ( in.aRemovesItem101 )
				(void)a.removeFromSet( "inventory", 101ull );
			(void)a.removeFromSet( "inventory", 102ull );
			(void)a.addToSet( "inventory", 201ull, 0u );
			(void)b.setIntRegister( "chapter", in.chapterB, in.chapterTimestampB, 1u );
			(void)b.incrementCounter( "currency", 1u, in.earnedB );
			(void)b.decrementCounter( "currency", 1u, in.spentB );
			if ( in.bAddsItem101Again )
				(void)b.addToSet( "inventory", 101ull, 1u );
			(void)b.addToSet( "inventory", 202ull, 1u );
			const CrdtCloudSaveDocument ab = CrdtCloudSaveDocument::merged( a, b ), ba = CrdtCloudSaveDocument::merged( b, a );
			Merged out;
			if ( const auto* chapter = ab.getIntRegister( "chapter" ) )
				out.chapter = chapter->value();
			if ( const PnCounter* currency = ab.getCounter( "currency" ) )
				out.currency = currency->value();
			if ( const OrSet* inventory = ab.getSet( "inventory" ) ) {
				out.hasItem101 = inventory->contains( 101ull );
				out.hasItem102 = inventory->contains( 102ull );
				out.hasItem201 = inventory->contains( 201ull );
				out.hasItem202 = inventory->contains( 202ull );
			}
			out.digestAThenB = ab.stateDigest();
			out.digestBThenA = ba.stateDigest();
			return out;
		} )
		.sweep( "chapterTimestampB", 200, 300 );

	bind.at( streaming, "Chunk prefetch by velocity cone and portal destination", "Prefetch" )
		.config<RollbackNetcodeCloudAndPortalStreamingConfig>()
		.input<Viewer>()
		.limit( "speedMps", 0., 80. )
		.limit( "headingDeg", -180., 180. )
		.limit( "posM.z", -400., 100. )
		.answer( []( const Viewer& in, const RollbackNetcodeCloudAndPortalStreamingConfig& config ) -> RollbackStreamResult<Planned> {
			CdnPortalWorldStreamer streamer;
			if ( const auto ready = streamer.initialize( config, 1u ); !ready )
				return rsErr<Planned>( ready.error() );
			// World one has a chunk ahead and one behind. World two is on the far side of the portal.
			const std::array<WorldChunkDescriptor, 4> chunks{ WorldChunkDescriptor{ 101ull, 1u, { 0.f, 0.f, 130.f }, 16.f, 16384ull, {} },
															  WorldChunkDescriptor{ 102ull, 1u, { 0.f, 0.f, -150.f }, 16.f, 16384ull, {} },
															  WorldChunkDescriptor{ 201ull, 2u, { 0.f, 0.f, 0.f }, 32.f, 100000ull, {} },
															  WorldChunkDescriptor{ 202ull, 2u, { 40.f, 0.f, 0.f }, 32.f, 40000ull, {} } };
			for ( const WorldChunkDescriptor& chunk : chunks )
				if ( const auto known = streamer.registerChunk( chunk ); !known )
					return rsErr<Planned>( known.error() );
			const std::array<uint64_t, 2> beyond{ 201ull, 202ull };
			if ( const auto known = streamer.registerPortal( { 10u, 1u, 2u, { 0.f, 0.f, 60.f }, { 0.f, 0.f, -1.f }, 4.f, { 0.f, 0.f, 0.f } }, beyond ); !known )
				return rsErr<Planned>( known.error() );
			const float heading = in.headingDeg * float( M_PI ) / 180.f;
			std::array<CdnChunkFetchRequest, 16> requests{};
			const auto planned = streamer.planPrefetch( in.posM, { std::sin( heading ) * in.speedMps, 0.f, std::cos( heading ) * in.speedMps }, requests );
			if ( !planned )
				return rsErr<Planned>( planned.error() );
			Planned out;
			out.requests = planned.value();
			for ( uint32_t i = 0; i < out.requests && i < requests.size(); ++i )
				out.queue.push_back( { requests[i].chunkId, requests[i].worldId, requests[i].priorityScore, requests[i].portalDestination,
									   requests[i].range.lengthBytes } );
			if ( !out.queue.empty() ) {
				out.firstPriorityScore = out.queue.front().priorityScore;
				out.firstIsPortalDestination = out.queue.front().portalDestination;
			}
			return rsOk( std::move( out ) );
		} )
		.sweep( "posM.z", -250., 50. );
} };

} // namespace
