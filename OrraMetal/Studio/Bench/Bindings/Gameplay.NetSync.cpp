// Gameplay: how two machines agree on one game over a line that is late and loses things.

#include "Studio/Bench/Bind.hpp"
#include "Engine/Gameplay/DeterministicNetSync.hpp"
#include "Engine/Network/Frontier/RollbackNetcodeCloudAndPortalStreaming.hpp"

using namespace engine::netsync;
namespace frontier = engine::network::frontier;
namespace fx = engine::fx;

namespace {

// --- The game both machines run ------------------------------------------------------------------------
// A session is handed the game's own step. This one, its players and its digest are the engine test's.

struct Buttons {
	int8_t moveX = 0, moveY = 0;
	uint8_t buttons = 0, pad = 0;
	bool operator==( const Buttons& ) const = default;
};

struct Fighters {
	std::array<int32_t, 2> xMm{ -500, 500 }, yMm{}, vxMm{}, parryTicks{};
	uint32_t clashCount = 0;
};

[[nodiscard]] uint64_t digestOf( const Fighters& state ) noexcept {
	uint64_t hash = 14695981039346656037ull;
	const auto mix = [&]( uint64_t value ) { hash = ( hash ^ value ) * 1099511628211ull; };
	for ( size_t i = 0; i < 2; ++i ) {
		mix( uint32_t( state.xMm[i] ) );
		mix( uint32_t( state.yMm[i] ) );
		mix( uint32_t( state.vxMm[i] ) );
		mix( uint32_t( state.parryTicks[i] ) );
	}
	mix( state.clashCount );
	return hash;
}

void stepFighters( Fighters& state, uint64_t, std::span<const Buttons> inputs ) noexcept {
	for ( size_t player = 0; player < 2; ++player ) {
		const Buttons& in = inputs[player];
		state.vxMm[player] = state.vxMm[player] * 7 / 8 + int32_t( in.moveX ) * 40;
		state.xMm[player] += state.vxMm[player];
		state.yMm[player] += int32_t( in.moveY ) * 25;
		if ( in.buttons & 1u )
			state.parryTicks[player] = 6;
		else if ( state.parryTicks[player] > 0 )
			--state.parryTicks[player];
	}
}

[[nodiscard]] Buttons played( uint32_t player, uint64_t tick ) noexcept {
	const uint64_t phase = ( tick + player * 13u ) % 24u;
	return { int8_t( phase < 8u ? 1 : phase < 16u ? -1 : 0 ), int8_t( ( ( tick / 7u + player ) & 1u ) ? 1 : -1 ), 0, 0 };
}

// --- The line between them ----------------------------------------------------------------------------

struct Line {
	double baseLatencyMs = 90., jitterMs = 40., packetLossRate01 = .2;
	uint64_t seed = 0x12345678;
};

using Session = RollbackSession<Fighters, Buttons, 2u, 128u>;
using Packet = RedundantInputPacket<Buttons, 8u>;

struct Match {
	std::array<Session, 2> peers;
	std::array<frontier::DeterministicPacketChannel<Packet>, 2> lines;
};

struct Agreed {
	uint64_t tick = 0;
	bool rolledBack = false;
	uint32_t resimulatedTicks = 0;
	// The other player as the first machine shows it, and as it is on that player's own.
	int32_t remoteXMm = 0, trueXMm = 0;
	RollbackStats telemetry{};
	uint64_t droppedPackets = 0;
};

// --- What is sent of a world ---------------------------------------------------------------------------

struct Budget {
	uint32_t maxPacketBytes = 240, entities = 32;
	float spacingCm = 300.f;
};

struct Sent {
	uint32_t netId = 0;
	simd_float3 posCm{}, velMps{};
	uint32_t healthQ = 0;
};

struct Packed {
	InterestPacketReport report{};
	std::vector<Sent> decoded;
};

// One entity as it was and as it is.
struct Change {
	simd_float3 movedCm{ 50.f, 25.f, 10.f };
	simd_float3 velMps{};
	float turnedRad = 0.f;
	bool animState = false, healthQ = true, tagBits = false;
};

struct Delta {
	bool pos = false, vel = false, rot = false, anim = false, health = false, tags = false;
	uint32_t bitsWritten = 0, bytesWritten = 0;
	float posErrorCm = 0.f;
	simd_float3 decodedPosCm{};
};

const orra::bench::Bound netsync{ []( orra::bench::Bindings& bind ) {
	bind.at( "OrraMetal/Engine/Gameplay/DeterministicNetSync.hpp", "Rollback and resimulation over a lossy line" )
		.also( "OrraMetal/Engine/Network/Frontier/RollbackNetcodeCloudAndPortalStreaming.hpp" )
		.config<DeterministicNetSyncConfig>()
		.input<Line>()
		.limit( "baseLatencyMs", 0., 400. )
		.limit( "jitterMs", 0., 200. )
		.make( []( const DeterministicNetSyncConfig& config, const Line& in ) -> fx::Result<std::unique_ptr<Match>, NetSyncError> {
			using Made = fx::Result<std::unique_ptr<Match>, NetSyncError>;
			auto match = std::make_unique<Match>();
			for ( uint32_t i = 0; i < 2; ++i ) {
				RollbackConfig rollback = config.rollback;
				rollback.peerCount = 2u;
				rollback.localPeerId = i;
				if ( const auto ready = match->peers[i].initialize( rollback, Fighters{}, digestOf ); !ready )
					return Made::failure( ready.error() );
				(void)match->lines[i].initialize( 128u, in.seed + i, in.packetLossRate01, in.baseLatencyMs, in.jitterMs );
			}
			return Made::success( std::move( match ) );
		} )
		.step( []( Match& match, const orra::bench::Moment& now ) -> fx::Result<Agreed, NetSyncError> {
			using Answer = fx::Result<Agreed, NetSyncError>;
			const double nowMs = now.seconds * 1000.;
			Agreed out;
			for ( size_t i = 0; i < 2; ++i ) {
				Packet packet{};
				while ( match.lines[1 - i].pollReady( nowMs, packet ) )
					(void)match.peers[i].receiveRedundantPacket( packet );
			}
			for ( uint32_t i = 0; i < 2; ++i ) {
				const auto ticked = match.peers[i].advanceTick( played( i, now.step + 1 ), stepFighters, digestOf );
				if ( !ticked )
					return Answer::failure( ticked.error() );
				(void)match.lines[i].send( nowMs, match.peers[i].buildLocalRedundantPacket<8u>( ticked.value().localInputTargetTick ) );
				if ( i == 0 ) {
					out.tick = ticked.value().simulatedTick;
					out.rolledBack = ticked.value().rolledBack;
					out.resimulatedTicks = ticked.value().resimulatedTicks;
				}
			}
			out.remoteXMm = match.peers[0].state().xMm[1];
			out.trueXMm = match.peers[1].state().xMm[1];
			out.telemetry = match.peers[0].telemetry();
			out.droppedPackets = match.lines[1].stats().droppedPackets;
			return Answer::success( out );
		} )
		.during( 3., 60. );

	bind.at( "OrraMetal/Engine/Gameplay/DeterministicNetSync.hpp", "Entities replicated within a bandwidth budget", "Interest" )
		.config<DeterministicNetSyncConfig>()
		.input<Budget>()
		.limit( "maxPacketBytes", 0, 1200 )
		.limit( "entities", 1, 128 )
		.answer( []( const Budget& in, const DeterministicNetSyncConfig& config ) -> fx::Result<Packed, NetSyncError> {
			using Answer = fx::Result<Packed, NetSyncError>;
			InterestManager interest( config.initialTrackedEntities );
			for ( uint32_t i = 0; i < in.entities; ++i ) {
				// All around whoever looks, each a little further off than the one before.
				const float angle = .7f * float( i ), distance = in.spacingCm * float( i + 1 );
				EntityNetState state;
				state.netId = i + 1;
				state.posCm = { std::cos( angle ) * distance, std::sin( angle ) * distance, 0.f };
				state.velMps = { 2.f, 0.f, 0.f };
				state.healthQ = uint16_t( 100u + i );
				(void)interest.upsertEntity( state, 40.f, 1.f );
			}
			ObserverView observer;
			observer.maxRelevancyDistCm = config.maxRelevancyDistCm;
			observer.frustumBoost = config.frustumBoost;
			observer.dirtyBoost = config.dirtyBoost;
			observer.useFrustum = config.useFrustum;
			// A quarter of the way round, about the x axis. The other four planes let everything through.
			observer.frustumPlanes[0] = { float( M_SQRT1_2 ), float( M_SQRT1_2 ), 0.f, 0.f };
			observer.frustumPlanes[1] = { float( M_SQRT1_2 ), -float( M_SQRT1_2 ), 0.f, 0.f };
			std::vector<uint8_t> packet( std::max<size_t>( 2, in.maxPacketBytes ) );
			const auto built = interest.buildBudgetedPacket( 1u, observer, in.maxPacketBytes, packet, config.quantization );
			if ( !built )
				return Answer::failure( built.error() );
			Packed out{ built.value(), {} };
			const auto read = InterestManager::decodeBudgetedPacket(
				std::span<const uint8_t>( packet.data(), built.value().bytesWritten ),
				[]( uint32_t ) { return EntityNetState{}; },
				[&]( const EntityNetState& each, uint8_t ) { out.decoded.push_back( { each.netId, each.posCm, each.velMps, each.healthQ } ); },
				config.quantization );
			return read ? Answer::success( std::move( out ) ) : Answer::failure( read.error() );
		} )
		.sweep( "maxPacketBytes", 2, 700 );

	bind.at( "OrraMetal/Engine/Gameplay/DeterministicNetSync.hpp", "Quantized delta snapshot size by changed field", "Delta" )
		.config<DeterministicNetSyncConfig>()
		.input<Change>()
		.limit( "turnedRad", -3.2, 3.2 )
		.answer( []( const Change& in, const DeterministicNetSyncConfig& config ) -> fx::Result<Delta, NetSyncError> {
			using Answer = fx::Result<Delta, NetSyncError>;
			EntityNetState was;
			was.netId = 17u;
			was.posCm = { 100.f, 200.f, 0.f };
			was.healthQ = 1000u;
			was.tagBits = 0xCAFEBABEu;
			EntityNetState is = was;
			is.posCm += in.movedCm;
			is.velMps = in.velMps;
			is.rot = simd_quaternion( in.turnedRad, simd_float3{ 0.f, 0.f, 1.f } );
			is.animState = in.animState ? 5u : 0u;
			is.healthQ = in.healthQ ? 875u : was.healthQ;
			is.tagBits = in.tagBits ? 0xCAFEBABFu : was.tagBits;
			const uint8_t dirty = DeltaSnapshotCodec::computeDirtyMask( is, was, config.quantization );
			std::array<uint8_t, 64> bytes{};
			BitWriter writer( bytes );
			if ( !DeltaSnapshotCodec::encodeEntityDelta( writer, is, dirty, config.quantization ) )
				return Answer::failure( NetSyncError::BufferOverflow );
			BitReader reader( std::span<const uint8_t>( bytes.data(), writer.bytesWritten() ) );
			EntityNetState back;
			if ( const auto read = DeltaSnapshotCodec::decodeEntityDelta( reader, was, back, config.quantization ); !read )
				return Answer::failure( read.error() );
			return Answer::success( { ( dirty & kDeltaFieldPos ) != 0, ( dirty & kDeltaFieldVel ) != 0,
									  ( dirty & kDeltaFieldRot ) != 0, ( dirty & kDeltaFieldAnim ) != 0,
									  ( dirty & kDeltaFieldHealth ) != 0, ( dirty & kDeltaFieldTags ) != 0,
									  uint32_t( writer.bitsWritten() ), uint32_t( writer.bytesWritten() ),
									  simd_length( back.posCm - is.posCm ), back.posCm } );
		} )
		.sweep( "movedCm.x", -3., 3. );
} };

} // namespace
