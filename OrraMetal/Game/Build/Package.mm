// The game declares inputs and names. OrraDag owns scheduling, storage and package encoding.
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#include "Engine/Build/OrraDag.hpp"
#include "Game/Runtime/ProjectConfig.hpp"
#include <fstream>
#include <iostream>
#include <map>
#include <set>

namespace {
using namespace engine::build;
namespace fs = std::filesystem;
using Files = std::vector<fs::path>;

template <class T> T checked( DagResult<T> result ) {
	if ( !result )
		throw std::runtime_error( result.error().format() );
	return std::move( result ).value();
}
void require( bool ok, const std::string& why ) {
	if ( !ok )
		throw std::runtime_error( why );
}
void local( const fs::path& path ) {
	require( !path.empty() && path.is_relative() && path.lexically_normal() == path && *path.begin() != ".." &&
				 fs::weakly_canonical( path ) == fs::absolute( path ),
			 "Expected local project path " + path.string() );
}

// The pack uses the first 128 bits of the payload hash. Keep full hashes and every logical
// name, including aliases. Resolve only paths supplied by the current project inventory.
struct Payload {
	fs::path path;
	Digest256 hash;
	uint64_t size;
	engine::core::Uuid uuid;
};
struct Inventory {
	std::vector<Payload> entries;
	Files unique;
	std::string manifest;
	explicit Inventory( const fs::path& list, const fs::path& atlas = {} ) {
		std::ifstream stream( list );
		std::set<std::string> names;
		std::map<std::string, Digest256> ids;
		std::string name;
		auto add = [&]( const fs::path& source, const std::string& dest ) {
			local( source );
			require( names.insert( dest ).second && fs::is_regular_file( source ), "Bad input " + dest );
			Payload item{ dest, checked( Sha256::hashFile( source ) ), fs::file_size( source ), {} };
			std::memcpy( item.uuid.bytes.data(), item.hash.bytes.data(), 16 );
			auto [it, inserted] = ids.emplace( item.hash.shortHex( 32 ), item.hash );
			require( item.hash == it->second, "Asset key collision " + dest );
			if ( inserted )
				unique.emplace_back( source );
			manifest += item.hash.toHex() + "\t" + std::to_string( item.size ) + "\t" + dest + "\n";
			entries.push_back( item );
		};
		while ( std::getline( stream, name ) )
			add( name, name );
		if ( !atlas.empty() )
			add( atlas, "Districts.orb" );
		require( stream.eof() && !entries.empty(), "Missing or empty package inventory" );
	}

	void install( const fs::path& archive, const fs::path& root ) const {
		engine::streaming::AssetBundleReader reader;
		require( bool( reader.open( archive.string(), true ) ) && reader.entryCount() == unique.size(),
				 "Damaged or incomplete archive " + archive.string() );
		size_t compressed = 0;
		for ( const auto& entry : reader.allEntries() )
			compressed += entry.compression != 0;
		uint64_t bytes = 0;
		std::vector<uint8_t> decoded;
		for ( const Payload& item : entries ) {
			decoded.resize( item.size );
			const auto n = reader.readIntoBuffer( item.uuid, decoded, true );
			require( n && n.value() == item.size && Sha256::hashBytes( decoded ) == item.hash,
					 "Installed bytes differ for " + item.path.string() );
			checked( detail::atomicWriteBytes( root / item.path, decoded ) );
			bytes += item.size;
		}
		std::cout << "Installed " << entries.size() << " paths, " << reader.entryCount() << " payloads, "
				  << compressed << " compressed, " << bytes << " verified bytes\n";
	}
};

// Graph outputs can change on the next cook. Pin the actual CAS blobs, including
// the name table, so an earlier release can be restored after inputs change.
fs::path publish( OrraDagEngine& dag, const fs::path& out, const fs::path& stage ) {
	auto& versions = dag.versions();
	std::vector<ManifestArtifactEntry> files;
	Sha256 key;
	for ( const auto* name : { "Content.tsv", "Content.orrapak", "Districts.orb" } ) {
		const auto path = out / name;
		const auto digest = checked( Sha256::hashFile( path ) );
		key.updateDigest( digest );
		files.push_back( { name, digest, fs::file_size( path ), 0444u,
						   path.extension() == ".orb" ? "bake:SaintOrra:Districts" : "cook:SaintOrra" } );
	}
	const auto tag = "SaintOrra-" + key.finish().toHex();
	auto record = versions.resolveVersion( tag );
	if ( !record && record.error().status == DagStatus::VersionNotFound ) {
		const auto spec = versions.makeVersionSpec( 1, 0, 0, {}, files.front().blobDigest, {},
													dag.config().shaderAbiVersion, {} );
		checked( versions.tagVersion( tag, spec, files ) );
	} else {
		const auto saved = checked( std::move( record ) );
		require( saved.artifacts.size() == files.size(), "Incomplete version " + tag );
		for ( const auto& item : files ) {
			const auto matching = [&]( const auto& entry ) {
				return entry.relPath == item.relPath && entry.blobDigest == item.blobDigest &&
					   entry.sizeBytes == item.sizeBytes && entry.modeBits == item.modeBits;
			};
			require( std::count_if( saved.artifacts.begin(), saved.artifacts.end(), matching ) == 1,
					 "Unexpected version contents " + tag );
			checked( dag.cas().verifyBlob( item.blobDigest ) );
		}
	}
	const auto published = out.parent_path() / "Releases" / tag;
	local( published );
	bool missing = false;
	for ( const auto& item : files ) {
		const auto path = published / item.relPath;
		local( path );
		if ( fs::exists( path ) )
			require( checked( Sha256::hashFile( path ) ) == item.blobDigest,
					 "Changed release " + path.string() );
		else
			missing = true;
	}
	if ( missing ) {
		fs::create_directories( published.parent_path() );
		uint32_t clones = 0;
		const auto count = checked( versions.materializeVersion( tag, published, &clones ) );
		require( count == files.size(), "Incomplete OrraDag release " + tag );
		std::cout << "Restored " << count << " release files, clones " << clones << "\n";
		for ( const auto& item : files ) {
			const auto path = published / item.relPath;
			require( checked( Sha256::hashFile( path ) ) == item.blobDigest,
					 "Failed to restore " + path.string() );
		}
	}
	checked( detail::atomicWriteText( stage.parent_path() / "Version.txt", tag ) );
	return published;
}

void build( const fs::path& tool, const fs::path& list, const fs::path& out, const fs::path& stage,
			std::span<char*> sites ) {
	for ( const auto& path : { tool, list, out, stage } )
		local( path );
	require( !fs::exists( stage ), "Output already exists" );
	auto config = game::orra::runtime::projectRegistry(
		[]( std::string_view bytes ) { return Sha256::hashString( bytes ).toHex(); },
		fs::current_path() / "OrraMetal" );
	OrraDagEngine dag;
	checked( dag.initializeFromConfig( fs::current_path(), *config ) );
	const Inventory inventory( list );
	const auto archive = out / "Content.orrapak", manifest = out / "Content.tsv", atlas = out / "Districts.orb";
	const auto fingerprint = checked( Sha256::hashFile( tool ) ).toHex();
	DagNodeSpec cook;
	cook.kind = NodeKind::CookAsset;
	cook.id = "cook:SaintOrra";
	cook.deps = { "bake:SaintOrra:Districts" };
	cook.inputFiles = { tool, list, atlas };
	for ( const auto& item : inventory.entries )
		cook.inputFiles.push_back( item.path );
	cook.outputFiles = { archive, manifest };
	cook.toolFingerprint = fingerprint + Sha256::hashString( inventory.manifest ).toHex();
	cook.inProcessFn = [&]( const DagExecutionContext& ) -> DagResult<engine::fx::Unit> {
		try {
			const Inventory payload( list, atlas );
			auto packed = dag.packOrraPakInProcess( archive, payload.unique, false );
			if ( !packed )
				return dagErr<engine::fx::Unit>( std::move( packed ).error() );
			return detail::atomicWriteText( manifest, payload.manifest );
		} catch ( const std::exception& error ) {
			return dagErr<engine::fx::Unit>( DagStatus::ExecutionFailed, archive.string(), error.what() );
		}
	};

	DagNodeSpec bake;
	bake.kind = NodeKind::BakeTile;
	bake.id = "bake:SaintOrra:Districts";
	bake.inputFiles = { "Saved/OrraMetal/BakeDistricts", "AliceSlop/Content/Orra/district.orra",
						"Art/Foundry/Fittings.orra", "Art/Foundry/Quarry.orra" };
	bake.outputFiles = { atlas };
	bake.toolFingerprint = fingerprint;
	// Preserve the exact baker and the ordered sites in the node fingerprint.
	// A cache miss can replace a managed output. The ordinary baker still
	// publishes exclusively, including when the command itself is retried.
	require( out.parent_path() == "Saved/OrraDag/SaintOrra" && atlas.filename() == "Districts.orb",
			 "Expected the managed Saint Orra district cache" );
	bake.argv = { bake.inputFiles.front().string(), atlas.string() };
	for ( const auto* coordinate : sites )
		bake.argv.emplace_back( coordinate );
	bake.inProcessFn = [command = bake.argv]( const DagExecutionContext& ctx ) -> DagResult<engine::fx::Unit> {
		const fs::path result = ctx.repoRoot / command[1];
		try {
			fs::create_directories( ctx.nodeOutputDir );
			std::string pattern = ( ctx.nodeOutputDir / ".district.XXXXXX" ).string();
			if ( !::mkdtemp( pattern.data() ) )
				throw std::system_error( errno, std::generic_category(), "Stage lighting atlas" );
			struct Stage {
				fs::path directory, artifact;
				~Stage() {
					std::error_code ec;
					fs::remove( artifact, ec );
					fs::remove( directory, ec );
				}
			};
			const fs::path dir( pattern.c_str() );
			const Stage fresh{ dir, dir / result.filename() };
			auto argv = command;
			argv[1] = fresh.artifact.string();
			const auto run =
				checked( ProcessRunner::run( argv, ctx.repoRoot, {}, ctx.config->processTimeoutMs ) );
			require( run.exitCode == 0 && !run.timedOut, "District bake failed\n" + run.stderrText );
			require( fs::is_regular_file( fs::symlink_status( fresh.artifact ) ) &&
						 fs::file_size( fresh.artifact ) > 0u,
					 "Baker returned without a district atlas" );
			// The baker reopens and checks its output before returning.
			fs::rename( fresh.artifact, result );
			std::cout << run.stdoutText;
			return dagOk( engine::fx::Unit{} );
		} catch ( const std::exception& error ) {
			return dagErr<engine::fx::Unit>( DagStatus::ExecutionFailed, result.string(), error.what() );
		}
	};
	checked( dag.addNode( std::move( bake ) ) );
	checked( dag.addNode( std::move( cook ) ) );
	const auto stats = checked( dag.execute() );
	for ( const auto& row : stats.nodeResults ) {
		require( row.cacheHit || ( row.executed && row.cachePublished ),
				 "Unstable build inputs for " + row.id );
		std::cout << row.id << " ran=" << row.executed << " cache=" << row.cacheHit << " us=" << row.durationUs
				  << " digest=" << row.outputContentDigest.toHex() << "\n"
				  << row.stdoutLog;
	}
	std::cout << "Graph ms " << stats.totalMs << ", failed " << stats.failedNodes << '\n';
	const auto release = publish( dag, out, stage );
	const Inventory deployed( list, release / "Districts.orb" );
	const auto names = checked( detail::readFileBytes( release / "Content.tsv" ) );
	require( std::string( names.begin(), names.end() ) == deployed.manifest, "Stale packaging manifest" );
	require( fs::create_directory( stage ), "Install requires a new directory" );
	deployed.install( release / "Content.orrapak", stage );
}
} // namespace

int main( int argc, char** argv ) {
	@autoreleasepool {
		try {
			require( std::getenv( "ORRA_JOB_FD" ) && argc >= 6 && !( argc % 2 ),
					 "Run SaintOrraPack INVENTORY CACHE STAGE X_CM Y_CM [X_CM Y_CM ...] under Tools/orra lock" );
			build( argv[0], argv[1], argv[2], argv[3], { argv + 4, size_t( argc - 4 ) } );
			return 0;
		} catch ( const std::exception& error ) {
			std::cerr << "Saint Orra package failed: " << error.what() << '\n';
			return 1;
		}
	}
}
