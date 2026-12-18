#include "Engine/Persistence/Frontier/AtomicFile.hpp"
#include "Engine/Persistence/Frontier/Sha256.hpp"
#include "Game/Runtime/ProjectConfig.hpp"
#include <CommonCrypto/CommonDigest.h>
#include <array>
#include <cassert>
#include <cstdio>
#include <fstream>
#include <sys/stat.h>

using namespace engine::persistence::frontier;
namespace fs = std::filesystem;
int main() {
	auto registry = game::orra::runtime::projectRegistry();
	const auto& base =
		*engine::core::requireConfigOrThrow( AtomicSaveJournalConfig::loadDefaultConfig( *registry ) );
	auto other = game::orra::runtime::projectRegistry();
	other->setEngineOverrideJson( "Persistence/Frontier/AtomicSaveJournal",
								  R"({"write_chunk_bytes":4096,"max_payload_bytes":8193,)"
								  R"("enable_hardware_sha256":false})" );
	const auto& limited =
		*engine::core::requireConfigOrThrow( AtomicSaveJournalConfig::loadDefaultConfig( *other ) );
	assert( limited.writeChunkBytes == 4096 && base.writeChunkBytes != limited.writeChunkBytes );
	assert( !limited.enableHardwareSha256 );
	auto dir = ( fs::temp_directory_path() / "orra-atomic-XXXXXX" ).string();
	assert( ::mkdtemp( dir.data() ) );
	const fs::path path = fs::path( dir ) / "nested" / "existing";
	std::array<uint8_t, 8194> data{};
	data.front() = 42;
	data.back() = 24;
	// Existing receipts and independent readers must see the same exact bytes
	// with either implementation, including SHA padding and chunk boundaries.
	for ( size_t size : { 1, 55, 56, 63, 64, 65, 8193, 8194 } ) {
		const std::span<const uint8_t> encoded( data.data(), size );
		Sha256Digest previous{};
		CC_SHA256( encoded.data(), CC_LONG( encoded.size() ), previous.data() );
		assert( Sha256::hash( encoded, true ) == previous );
		assert( Sha256::hash( encoded, limited.enableHardwareSha256 ) == previous );
	}
	std::puts( "Frontier SHA-256 matched CommonCrypto at eight lengths for both acceleration settings." );
	publishAtomicFile( path, data, FileDisposition::Create, base );
	auto original = [&] { return fs::file_size( path ) == data.size() && std::ifstream( path ).get() == 42; };
	assert( original() );
	// An identical receipt can be reused. An identical input tape stays exclusive.
	const auto receipt = fs::path( dir ) / "receipt";
	const auto bytes = std::span{ data }.first( 8193 );
	auto publish = [&]( const fs::path& name ) {
		publishAtomicFile( name, bytes, FileDisposition::CreateOrMatch, limited );
	};
	auto refused = [&]( const fs::path& name ) {
		try {
			publish( name );
			assert( false );
		} catch ( const std::system_error& ) {
		}
	};
	publish( receipt );
	struct stat before{}, after{};
	assert( ::lstat( receipt.c_str(), &before ) == 0 );
	publish( receipt );
	assert( ::lstat( receipt.c_str(), &after ) == 0 && before.st_ino == after.st_ino );
	bytes.back() = 19;
	refused( receipt );
	bytes.back() = 0;
	publish( receipt );
	refused( path ); // Prefix matches, full length differs.
	const auto alias = fs::path( dir ) / "alias";
	fs::create_symlink( receipt, alias );
	refused( alias );
	assert( fs::is_symlink( alias ) && fs::remove( alias ) );
	fs::create_hard_link( receipt, alias );
	refused( alias );
	assert( fs::remove( alias ) );
	fs::create_directory_symlink( path.parent_path(), alias );
	refused( alias / "new" );
	assert( !fs::exists( path.parent_path() / "new" ) && fs::remove( alias ) );
	try {
		publishAtomicFile( path, data, FileDisposition::CreateOrMatch, limited );
		assert( false );
	} catch ( const std::length_error& ) {
		assert( original() );
	}
	try {
		publishAtomicFile( path, data, FileDisposition::Create, base );
		assert( false );
	} catch ( const std::system_error& e ) {
		assert( e.code().value() == EEXIST && original() );
	}
	assert( fs::remove( receipt ) );
	data.front() = 17;
	try {
		publishAtomicFile( path, data, FileDisposition::Create, base );
		assert( false );
	} catch ( const std::system_error& e ) {
		assert( e.code().value() == EEXIST && original() );
	}
	try {
		publishAtomicFile( path, data, FileDisposition::Replace, limited );
		assert( false );
	} catch ( const std::length_error& ) {
		assert( original() );
	}
	publishAtomicFile( path, std::span{ data }.first( 8193 ), FileDisposition::Replace, limited );
	assert( fs::file_size( path ) == 8193 && std::ifstream( path ).get() == 17 );
	assert( fs::remove_all( dir ) == 3 );
	std::puts( "Frontier atomic publish verified identical receipts, rejected conflicts, redirects and "
			   "oversized writes, and retained exclusive tape creation. Three chunks persisted." );
}
