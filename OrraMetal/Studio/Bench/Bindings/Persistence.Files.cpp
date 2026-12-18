// Persistence: a file that is there whole or not at all, and the fingerprint a save is known by.

#include "Studio/Bench/Bind.hpp"
#include "Engine/Persistence/Frontier/AtomicFile.hpp"
#include "Engine/Persistence/Frontier/Sha256.hpp"

#include <cstdint>
#include <cstring>
#include <fstream>
#include <system_error>
#include <vector>

using namespace engine::persistence::frontier;

namespace {

// --- Publishing ---------------------------------------------------------------------------------------

// What is at the name already when the file is published.
enum class Existing { Nothing, SameBytes, OtherBytes };

struct Publish {
	FileDisposition mode = FileDisposition::CreateOrMatch;
	Existing existing = Existing::SameBytes;
	uint32_t payloadBytes = 4096;
};

// What is in the folder afterwards, and what the engine said when it would not publish.
struct Published {
	bool published = false;
	std::string refusal;
	uint64_t fileBytes = 0;
	uint32_t filesInFolder = 0, firstByte = 0;
};

// --- A fingerprint ------------------------------------------------------------------------------------

// A message of bytes that count up from the first by the step, handed to the hash in pieces of this size or all
// at once. As it stands it is "abc", the first message of FIPS 180-4.
struct Message {
	uint32_t messageBytes = 3, firstByte = 97, stepByte = 1, pieceBytes = 0;
	bool enableHardware = true;
};

struct Digested {
	Sha256Digest sha256{};
	uint64_t messageBytes = 0;
	bool hardwareAvailable = false;
};

const orra::bench::Bound files{ []( orra::bench::Bindings& bind ) {
	bind.at( "OrraMetal/Engine/Persistence/Frontier/AtomicFile.hpp", "Atomic file publication over an existing name" )
		.config<AtomicSaveJournalConfig>()
		.input<Publish>()
		.limit( "payloadBytes", 0, 1 << 20 )
		.answer( []( const Publish& in, const AtomicSaveJournalConfig& config, orra::bench::Scratch& scratch ) {
			const std::filesystem::path folder = scratch.folder() / "out", path = folder / "world.bin";
			std::filesystem::remove_all( folder );
			const std::vector<uint8_t> data( in.payloadBytes, uint8_t( 0xA5 ) );
			if ( in.existing != Existing::Nothing ) {
				const std::vector<uint8_t> there( in.payloadBytes, uint8_t( in.existing == Existing::SameBytes ? 0xA5 : 0x5A ) );
				publishAtomicFile( path, there, FileDisposition::Replace, config );
			}
			Published out;
			try {
				publishAtomicFile( path, data, in.mode, config );
				out.published = true;
			} catch ( const std::system_error& refused ) {
				// Its own words name the folder of this run, which is another every time.
				out.refusal = refused.code().message();
			}
			std::error_code ignored;
			for ( const auto& each : std::filesystem::directory_iterator( folder, ignored ) )
				out.filesInFolder += each.is_regular_file();
			out.fileBytes = std::filesystem::file_size( path, ignored );
			if ( std::ifstream file( path, std::ios::binary ); file && out.fileBytes )
				out.firstByte = uint32_t( file.get() );
			return out;
		} );

	bind.at( "OrraMetal/Engine/Persistence/Frontier/Sha256.hpp", "SHA-256 digest of a message, whole or in pieces" )
		.input<Message>()
		.limit( "messageBytes", 0, 1000000 )
		.limit( "firstByte", 0, 255 )
		.limit( "stepByte", 0, 255 )
		.limit( "pieceBytes", 0, 1 << 20 )
		.answer( []( const Message& in ) {
			std::vector<uint8_t> message( in.messageBytes );
			for ( size_t at = 0; at < message.size(); ++at )
				message[at] = uint8_t( in.firstByte + at * in.stepByte );
			Digested out;
			out.messageBytes = message.size();
			out.hardwareAvailable = Sha256::hardwareAvailable();
			if ( !in.pieceBytes ) {
				out.sha256 = Sha256::hash( message, in.enableHardware );
				return out;
			}
			Sha256 hash( in.enableHardware );
			for ( size_t at = 0; at < message.size(); at += in.pieceBytes )
				hash.update( message.data() + at, std::min<size_t>( in.pieceBytes, message.size() - at ) );
			out.sha256 = hash.finalize();
			return out;
		} );
} };

} // namespace
