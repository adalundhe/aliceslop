// Network: a reliable, encrypted channel over a line that loses, reorders, damages and repeats packets. Nothing here
// opens a line: both ends are made here and the packets are handed from one to the other, as the engine test does.

#include "Studio/Bench/Bind.hpp"
#include "Engine/Network/Frontier/EncryptedDeltaReplication.hpp"

#include <array>
#include <cstdint>
#include <vector>

using namespace engine::network::frontier;
namespace fx = engine::fx;

namespace {

// A server sends so many reliable messages of 16 bytes to a client, a packet each, 2 ms apart, from 100 ms, as the
// engine test does. The line loses every so many packets (0 loses none) and may swap each pair of packets that get
// through; the first packet also arrives once with a bit of its header flipped, and the second that gets through
// arrives twice. At 155 ms the client acknowledges, and the server hears it at 195 ms and sends again what that shows
// lost; the client acknowledges again on receipt. At 500 ms, past its retransmit timeout, the server sends again what
// is still not acknowledged. The client reads its channel in order after each.
struct Line {
	uint32_t messages = 12, loseEvery = 3;
	bool swapNeighbours = true, tamperFirst = true, replayOne = true;
};

// What each end counted, and what the client could read when.
struct Carried {
	uint32_t packetsLost = 0, framesAccepted = 0;
	NetFrontierError tamperedRefusedAs = NetFrontierError::None, replayRefusedAs = NetFrontierError::None;
	uint32_t readBeforeAck = 0;
	uint32_t framesResentOnAck = 0, readAfterAck = 0;
	uint32_t framesResentOnTimeout = 0, readAfterTimeout = 0;
	uint32_t cwndBeforeLossBytes = 0;
	TransportTelemetry server{}, client{};
};

const orra::bench::Bound transport{ []( orra::bench::Bindings& bind ) {
	bind.at( "OrraMetal/Engine/Network/Frontier/EncryptedDeltaReplication.hpp",
			 "Authenticated reliable channel over a lossy reordering line", "Transport" )
		.config<EncryptedDeltaReplicationConfig>()
		.input<Line>()
		.limit( "messages", 1, 64 )
		.limit( "loseEvery", 0, 12 )
		.answer( []( const Line& in, const EncryptedDeltaReplicationConfig& config ) -> fx::Result<Carried, NetFrontierError> {
			using Answer = fx::Result<Carried, NetFrontierError>;
			std::array<uint8_t, kChaChaKeyBytes> key{};
			for ( size_t at = 0; at < key.size(); ++at )
				key[at] = uint8_t( 0x31u + at * 7u );
			const std::array<uint8_t, 4> salt{ 0x10u, 0x20u, 0x30u, 0x40u };
			const std::array<ChannelMode, 4> modes{ ChannelMode::ReliableOrdered, ChannelMode::ReliableOrdered,
													ChannelMode::UnreliableUnsequenced, ChannelMode::UnreliableUnsequenced };
			AuthenticatedTransport server, client;
			if ( const auto made = server.init( config.transport, key, salt, modes, PeerRole::Server ); !made )
				return Answer::failure( made.error() );
			if ( const auto made = client.init( config.transport, key, salt, modes, PeerRole::Client ); !made )
				return Answer::failure( made.error() );

			const size_t packetBytes = config.transport.maxPacketBytes;
			std::vector<std::vector<uint8_t>> wire( in.messages, std::vector<uint8_t>( packetBytes ) );
			std::vector<size_t> lengths( in.messages );
			double nowMs = 100.;
			for ( uint32_t each = 0; each < in.messages; ++each ) {
				std::array<uint8_t, 16> message{};
				crypto::storeLe32( message.data(), 0xCAFE0000u + each );
				crypto::storeLe32( message.data() + 4u, each );
				if ( const auto queued = server.enqueueMessage( 0u, message ); !queued )
					return Answer::failure( queued.error() );
				const auto built = server.buildOutgoingPacket( nowMs, wire[each] );
				if ( !built )
					return Answer::failure( built.error() );
				lengths[each] = built.value();
				nowMs += 2.;
			}

			Carried out;
			if ( in.tamperFirst ) {
				std::vector<uint8_t> damaged( wire[0].begin(), wire[0].begin() + std::ptrdiff_t( lengths[0] ) );
				damaged[10] ^= 1u;
				if ( const auto heard = client.receivePacket( 140., damaged ); !heard )
					out.tamperedRefusedAs = heard.error();
			}
			std::vector<uint32_t> through;
			for ( uint32_t each = 0; each < in.messages; ++each ) {
				if ( in.loseEvery && each % in.loseEvery == in.loseEvery - 1u )
					++out.packetsLost;
				else
					through.push_back( each );
			}
			if ( in.swapNeighbours )
				for ( size_t at = 0; at + 1 < through.size(); at += 2 )
					std::swap( through[at], through[at + 1] );
			for ( const uint32_t each : through ) {
				const auto heard = client.receivePacket( 150., std::span<const uint8_t>( wire[each].data(), lengths[each] ) );
				if ( heard )
					out.framesAccepted += heard.value();
			}
			if ( in.replayOne && through.size() > 1 ) {
				const uint32_t again = through[1];
				if ( const auto heard = client.receivePacket( 152., std::span<const uint8_t>( wire[again].data(), lengths[again] ) );
					 !heard )
					out.replayRefusedAs = heard.error();
			}
			std::vector<uint8_t> read( 256u );
			size_t readBytes = 0;
			while ( client.pollDeliveredMessage( 0u, read, readBytes ) )
				++out.readBeforeAck;

			std::vector<uint8_t> ack( packetBytes ), retransmit( packetBytes );
			// The client's acknowledgement, built at one time and heard by the server at another.
			const auto acknowledge = [&]( double builtMs, double heardMs ) -> NetFrontierError {
				const auto built = client.buildOutgoingPacket( builtMs, ack, true );
				if ( !built )
					return built.error();
				const auto heard = server.receivePacket( heardMs, std::span<const uint8_t>( ack.data(), built.value() ) );
				return heard ? NetFrontierError::None : heard.error();
			};
			// What the server sends again at one time, heard by the client at another: how many frames it carried.
			const auto resend = [&]( double sentMs, double heardMs ) -> uint32_t {
				const auto again = server.buildOutgoingPacket( sentMs, retransmit );
				if ( !again )
					return 0u;
				const auto heard = client.receivePacket( heardMs, std::span<const uint8_t>( retransmit.data(), again.value() ) );
				return heard ? heard.value() : 0u;
			};
			out.cwndBeforeLossBytes = server.telemetry().cwndBytes;
			if ( const NetFrontierError refused = acknowledge( 155., 195. ); refused != NetFrontierError::None )
				return Answer::failure( refused );
			out.framesResentOnAck = resend( 196., 240. );
			while ( client.pollDeliveredMessage( 0u, read, readBytes ) )
				++out.readAfterAck;
			if ( const NetFrontierError refused = acknowledge( 241., 281. ); refused != NetFrontierError::None )
				return Answer::failure( refused );
			out.framesResentOnTimeout = resend( 500., 544. );
			while ( client.pollDeliveredMessage( 0u, read, readBytes ) )
				++out.readAfterTimeout;
			out.server = server.telemetry();
			out.client = client.telemetry();
			return Answer::success( out );
		} )
		.sweep( "loseEvery", 0, 12 );
} };

} // namespace
