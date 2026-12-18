#pragma once
#include "Engine/Graph/Spring.hpp"
#include "Engine/Core/Resource.hpp"

#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <dlfcn.h>
#include <filesystem>
#include <fstream>
#include <string>
#include <unistd.h>
#include <utility>
#include <vector>

namespace engine::graph {

inline constexpr uint32_t kDylibAbiMagic = 0x4F524744u; // 'ORGD'
inline constexpr uint32_t kDylibAbiVersion = 1u;

using DylibAbiMagicFn = uint32_t ( * )();
using DylibAbiVersionFn = uint32_t ( * )();
using DylibUuidFn = const uint8_t* (*)();
using DylibSchemaHashFn = uint64_t ( * )();
using DylibSizesFn = void ( * )( size_t*, size_t*, size_t* );
using DylibEvalFn = void ( * )( const void*, const void*, void* );
using DylibEvalBatchFn = void ( * )( const void*, const void*, void*, size_t );
using DylibExportStateFn = bool ( * )( const void*, void* );
using DylibImportStateFn = bool ( * )( void*, const void* );

enum class ReloadError : uint8_t {
	None = 0,
	FileMissing,
	CopyFailed,
	DlOpenFailed,
	MissingSymbol,
	AbiMagicMismatch,
	AbiVersionMismatch,
	UuidMismatch,
	SchemaMismatch,
	LayoutMismatch,
	CompileFailed,
	StateMigrationFailed,
};

struct ReloadStatus {
	ReloadError error = ReloadError::None;
	uint64_t generation = 0;
	uint64_t contentHash = 0;
	bool changed = false;
	bool stateMigrated = false;
	std::string detail{};

	explicit operator bool() const noexcept { return error == ReloadError::None; }
};

namespace detail {

inline uint64_t hashFileFnv1a( const std::filesystem::path& path, bool& ok ) noexcept {
	ok = false;
	std::ifstream file( path, std::ios::binary );
	if ( !file )
		return 0;
	uint64_t h = 14695981039346656037ull;
	char buf[4096];
	while ( file ) {
		file.read( buf, sizeof( buf ) );
		const std::streamsize n = file.gcount();
		for ( std::streamsize i = 0; i < n; ++i ) {
			h ^= static_cast<uint8_t>( buf[i] );
			h *= 1099511628211ull;
		}
	}
	if ( file.bad() )
		return 0;
	ok = true;
	return h;
}

template <class Fn> inline Fn lookupSymbol( void* handle, const char* name ) noexcept {
	void* raw = ::dlsym( handle, name );
	Fn fn = nullptr;
	std::memcpy( &fn, &raw, sizeof( fn ) );
	return fn;
}

inline std::filesystem::path defaultStagingDir() {
	std::error_code ec;
	auto base = std::filesystem::temp_directory_path( ec );
	if ( ec || base.empty() )
		base = std::filesystem::path( "/tmp" );
	return base / "orra_graph_hotreload";
}

} // namespace detail

// Production macOS live native .dylib hot-reloader for compiled NodeGraphs.
// Defeats macOS dyld path-cache aliasing by staging unique versioned copies
// before dlopen(), verifies ABI magic/version/UUID/schema/layout via dlsym(),
// atomically swaps live function pointers, supports state-preserving POD
// migration for stateful spring-dampers/blends, and retains the last valid
// .dylib cleanly on any failure.
class GraphHotReloader {
public:
	struct Contract {
		engine::core::Uuid expectedUuid{};
		uint64_t expectedSchemaHash = 0;
		size_t inputBytes = 0;
		size_t outputBytes = 0;
		size_t stateBytes = 0;
		bool requireExactSchema = true;
	};

private:
	struct LoadedModule {
		void* handle = nullptr;
		std::filesystem::path stagedPath{};
		uint64_t generation = 0;
		uint64_t contentHash = 0;
		std::filesystem::file_time_type sourceMtime{};
		DylibExportStateFn exportState = nullptr;
		DylibImportStateFn importState = nullptr;
	};

	Contract contract_{};
	std::filesystem::path watchedPath_{};
	std::filesystem::path stagingDir_{};
	std::atomic<DylibEvalFn> liveEval_{ nullptr };
	std::atomic<DylibEvalBatchFn> liveEvalBatch_{ nullptr };
	LoadedModule current_{};
	std::vector<LoadedModule> retired_{};
	uint64_t nextGeneration_ = 1;
	uint64_t lastSeenHash_ = 0;
	std::filesystem::file_time_type lastSeenMtime_{};
	bool hasSeenSource_ = false;
	bool stagingDirOwned_ = false;

	static void closeModule( LoadedModule& mod ) noexcept {
		if ( mod.handle ) {
			::dlclose( mod.handle );
			mod.handle = nullptr;
		}
		if ( !mod.stagedPath.empty() ) {
			std::error_code ec;
			std::filesystem::remove( mod.stagedPath, ec );
			mod.stagedPath.clear();
		}
		mod.exportState = nullptr;
		mod.importState = nullptr;
	}

	ReloadStatus loadCandidate( const std::filesystem::path& dylibPath, bool migrateState, void* liveState,
								DylibExportStateFn fallbackExporter ) {
		std::error_code ec;
		if ( !std::filesystem::is_regular_file( dylibPath, ec ) || ec ) {
			return { ReloadError::FileMissing,
					 current_.generation,
					 current_.contentHash,
					 false,
					 false,
					 "dylib file not found: " + dylibPath.string() };
		}

		const auto mtime = std::filesystem::last_write_time( dylibPath, ec );
		bool hashOk = false;
		const uint64_t contentHash = detail::hashFileFnv1a( dylibPath, hashOk );
		if ( !hashOk ) {
			return { ReloadError::CopyFailed,
					 current_.generation,
					 current_.contentHash,
					 false,
					 false,
					 "failed to hash dylib: " + dylibPath.string() };
		}

		// Ensure staging directory exists and copy to a unique versioned filename
		// so macOS dyld never returns a cached previous image for the same path.
		std::filesystem::create_directories( stagingDir_, ec );
		if ( ec ) {
			return { ReloadError::CopyFailed,
					 current_.generation,
					 current_.contentHash,
					 false,
					 false,
					 "failed to create staging dir: " + ec.message() };
		}

		const uint64_t gen = nextGeneration_++;
		char suffix[96];
		std::snprintf( suffix, sizeof( suffix ), "_p%lld_g%llu_%016llx.dylib",
					   static_cast<long long>( ::getpid() ), static_cast<unsigned long long>( gen ),
					   static_cast<unsigned long long>( contentHash ) );
		const std::string stem = dylibPath.stem().empty() ? std::string( "graph" ) : dylibPath.stem().string();
		const std::filesystem::path staged = stagingDir_ / ( stem + suffix );

		std::filesystem::copy_file( dylibPath, staged, std::filesystem::copy_options::overwrite_existing, ec );
		if ( ec ) {
			return { ReloadError::CopyFailed,
					 current_.generation,
					 current_.contentHash,
					 false,
					 false,
					 "failed to stage versioned dylib: " + ec.message() };
		}

		// Clear stale dlerror state before dlopen.
		(void)::dlerror();
		void* handle = ::dlopen( staged.c_str(), RTLD_NOW | RTLD_LOCAL );
		if ( !handle ) {
			const char* errStr = ::dlerror();
			std::filesystem::remove( staged, ec );
			return { ReloadError::DlOpenFailed,
					 current_.generation,
					 current_.contentHash,
					 false,
					 false,
					 errStr ? std::string( errStr ) : std::string( "dlopen failed" ) };
		}

		auto reject = [&]( ReloadError code, std::string msg ) -> ReloadStatus {
			::dlclose( handle );
			std::filesystem::remove( staged, ec );
			return { code, current_.generation, current_.contentHash, false, false, std::move( msg ) };
		};

		const auto magicFn = detail::lookupSymbol<DylibAbiMagicFn>( handle, "orra_graph_abi_magic" );
		const auto versionFn = detail::lookupSymbol<DylibAbiVersionFn>( handle, "orra_graph_abi_version" );
		const auto uuidFn = detail::lookupSymbol<DylibUuidFn>( handle, "orra_graph_uuid" );
		const auto schemaFn = detail::lookupSymbol<DylibSchemaHashFn>( handle, "orra_graph_schema_hash" );
		const auto sizesFn = detail::lookupSymbol<DylibSizesFn>( handle, "orra_graph_sizes" );
		const auto evalFn = detail::lookupSymbol<DylibEvalFn>( handle, "orra_graph_eval" );
		const auto batchFn = detail::lookupSymbol<DylibEvalBatchFn>( handle, "orra_graph_eval_batch" );
		const auto exportFn = detail::lookupSymbol<DylibExportStateFn>( handle, "orra_graph_export_state" );
		const auto importFn = detail::lookupSymbol<DylibImportStateFn>( handle, "orra_graph_import_state" );

		if ( !magicFn || !versionFn || !uuidFn || !schemaFn || !sizesFn || !evalFn ) {
			return reject( ReloadError::MissingSymbol,
						   "required orra_graph_* ABI symbol missing in " + dylibPath.string() );
		}

		const uint32_t magic = magicFn();
		if ( magic != kDylibAbiMagic ) {
			return reject( ReloadError::AbiMagicMismatch, "ABI magic mismatch" );
		}

		const uint32_t version = versionFn();
		if ( version != kDylibAbiVersion ) {
			return reject( ReloadError::AbiVersionMismatch, "ABI version mismatch" );
		}

		const uint8_t* rawUuid = uuidFn();
		if ( !rawUuid || std::memcmp( rawUuid, contract_.expectedUuid.bytes.data(), 16 ) != 0 ) {
			return reject( ReloadError::UuidMismatch, "graph UUID mismatch" );
		}

		const uint64_t schema = schemaFn();
		if ( contract_.requireExactSchema && schema != contract_.expectedSchemaHash ) {
			return reject( ReloadError::SchemaMismatch, "graph schema hash mismatch" );
		}

		size_t inSz = 0, outSz = 0, stateSz = 0;
		sizesFn( &inSz, &outSz, &stateSz );
		if ( inSz != contract_.inputBytes || outSz != contract_.outputBytes ||
			 stateSz != contract_.stateBytes ) {
			return reject( ReloadError::LayoutMismatch, "graph ABI struct size mismatch" );
		}

		// State-preserving POD migration for stateful springs/blends before swapping live pointer.
		bool didMigrate = false;
		if ( migrateState && liveState != nullptr && contract_.stateBytes > 0 ) {
			StateSnapshot snapshot{};
			DylibExportStateFn exporter = current_.exportState ? current_.exportState : fallbackExporter;
			if ( !exporter || !importFn ) {
				return reject( ReloadError::StateMigrationFailed,
							   "state migration requested but export/import ABI missing" );
			}
			if ( !exporter( liveState, &snapshot ) || !snapshot.valid() ) {
				return reject( ReloadError::StateMigrationFailed,
							   "failed to export live graph state snapshot" );
			}
			if ( !importFn( liveState, &snapshot ) ) {
				return reject( ReloadError::StateMigrationFailed,
							   "failed to import state snapshot into new dylib" );
			}
			didMigrate = true;
		}

		// Atomic swap of live function pointers (release-publish before retiring old handle).
		liveEval_.store( evalFn, std::memory_order_release );
		liveEvalBatch_.store( batchFn, std::memory_order_release );

		if ( current_.handle )
			retired_.push_back( std::move( current_ ) );

		current_ = LoadedModule{ handle, staged, gen, contentHash, mtime, exportFn, importFn };
		lastSeenHash_ = contentHash;
		lastSeenMtime_ = mtime;
		hasSeenSource_ = true;

		return { ReloadError::None, gen, contentHash, true, didMigrate, {} };
	}

public:
	explicit GraphHotReloader( Contract contract, std::filesystem::path stagingDir = {} )
		: contract_( contract ),
		  stagingDir_( stagingDir.empty() ? detail::defaultStagingDir() : std::move( stagingDir ) ),
		  stagingDirOwned_( false ) {}

	GraphHotReloader( const GraphHotReloader& ) = delete;
	GraphHotReloader& operator=( const GraphHotReloader& ) = delete;

	~GraphHotReloader() {
		liveEval_.store( nullptr, std::memory_order_release );
		liveEvalBatch_.store( nullptr, std::memory_order_release );
		closeModule( current_ );
		purgeRetired();
		if ( stagingDirOwned_ && !stagingDir_.empty() ) {
			std::error_code ec;
			std::filesystem::remove_all( stagingDir_, ec );
		}
	}

	void watch( std::filesystem::path dylibPath ) { watchedPath_ = std::move( dylibPath ); }
	const std::filesystem::path& watchedPath() const noexcept { return watchedPath_; }
	uint64_t generation() const noexcept { return current_.generation; }
	uint64_t contentHash() const noexcept { return current_.contentHash; }
	bool loaded() const noexcept { return current_.handle != nullptr; }
	size_t retiredCount() const noexcept { return retired_.size(); }

	DylibEvalFn liveEval() const noexcept { return liveEval_.load( std::memory_order_acquire ); }
	DylibEvalBatchFn liveEvalBatch() const noexcept { return liveEvalBatch_.load( std::memory_order_acquire ); }

	bool hasSourceChanged( const std::filesystem::path& path ) const noexcept {
		std::error_code ec;
		if ( !std::filesystem::is_regular_file( path, ec ) || ec )
			return false;
		const auto mtime = std::filesystem::last_write_time( path, ec );
		if ( !hasSeenSource_ )
			return true;
		if ( !ec && mtime != lastSeenMtime_ )
			return true;
		bool ok = false;
		const uint64_t h = detail::hashFileFnv1a( path, ok );
		return ok && h != lastSeenHash_;
	}

	ReloadStatus reloadFromDylib( const std::filesystem::path& dylibPath ) {
		return loadCandidate( dylibPath, false, nullptr, nullptr );
	}

	ReloadStatus reloadPreservingState( const std::filesystem::path& dylibPath, void* liveState,
										DylibExportStateFn initialExporter = nullptr ) {
		return loadCandidate( dylibPath, true, liveState, initialExporter );
	}

	// Poll the watched .dylib (fast mtime + hash check; reloads only when changed).
	ReloadStatus pollAndReload( void* liveState = nullptr, DylibExportStateFn initialExporter = nullptr ) {
		if ( watchedPath_.empty() ) {
			return { ReloadError::FileMissing,			current_.generation, current_.contentHash, false, false,
					 "no watched dylib path configured" };
		}
		std::error_code ec;
		if ( !std::filesystem::is_regular_file( watchedPath_, ec ) || ec ) {
			return { ReloadError::FileMissing,
					 current_.generation,
					 current_.contentHash,
					 false,
					 false,
					 "watched dylib missing: " + watchedPath_.string() };
		}
		if ( !hasSourceChanged( watchedPath_ ) ) {
			return { ReloadError::None, current_.generation, current_.contentHash, false, false, {} };
		}
		return loadCandidate( watchedPath_, liveState != nullptr && contract_.stateBytes > 0, liveState,
							  initialExporter );
	}

	// Poll a JSON source file; invoke compileFn(jsonPath, dylibOutPath) when source changes,
	// retaining the previous live .dylib cleanly if compilation fails.
	template <class CompileFn>
	ReloadStatus pollJsonAndReload( const std::filesystem::path& jsonPath,
									const std::filesystem::path& dylibOutPath, CompileFn&& compileFn,
									void* liveState = nullptr, DylibExportStateFn initialExporter = nullptr ) {
		std::error_code ec;
		if ( !std::filesystem::is_regular_file( jsonPath, ec ) || ec ) {
			return { ReloadError::FileMissing,
					 current_.generation,
					 current_.contentHash,
					 false,
					 false,
					 "graph JSON missing: " + jsonPath.string() };
		}
		bool ok = false;
		const uint64_t jsonHash = detail::hashFileFnv1a( jsonPath, ok );
		if ( !ok ) {
			return { ReloadError::FileMissing,	 current_.generation, current_.contentHash, false, false,
					 "unable to read graph JSON" };
		}
		if ( hasSeenSource_ && jsonHash == lastSeenHash_ ) {
			return { ReloadError::None, current_.generation, current_.contentHash, false, false, {} };
		}
		if ( !compileFn( jsonPath, dylibOutPath ) ) {
			return { ReloadError::CompileFailed,
					 current_.generation,
					 current_.contentHash,
					 false,
					 false,
					 "graph compile failed; retaining previous valid dylib" };
		}
		auto status = loadCandidate( dylibOutPath, liveState != nullptr && contract_.stateBytes > 0, liveState,
									 initialExporter );
		if ( status )
			lastSeenHash_ = jsonHash;
		return status;
	}

	// Safe reclamation of retired dylib handles once no worker threads remain inside old calls.
	void purgeRetired() noexcept {
		for ( auto& mod : retired_ )
			closeModule( mod );
		retired_.clear();
	}
};

// Strongly-typed wrapper binding a compiled NodeGraph namespace to GraphHotReloader
// with zero-overhead atomic dispatch and static compiled-in fallback.
template <class Inputs, class Outputs, class State = void> class TypedGraphReloader {
	static constexpr bool kHasState = !std::is_void_v<State>;
	struct UnusedState {};
	using SafeState = std::conditional_t<kHasState, State, UnusedState>;
	using StaticEvalFn = std::conditional_t<kHasState, Outputs ( * )( const Inputs&, const SafeState& ),
											Outputs ( * )( const Inputs& )>;
	using StaticBatchFn =
		std::conditional_t<kHasState, void ( * )( const Inputs*, const SafeState&, Outputs*, size_t ),
						   void ( * )( const Inputs*, Outputs*, size_t )>;

	GraphHotReloader loader_;
	StaticEvalFn fallbackEval_ = nullptr;
	StaticBatchFn fallbackBatch_ = nullptr;

	static bool staticExportState( const void* state, void* outSnapshot ) {
		if constexpr ( kHasState ) {
			if ( !state || !outSnapshot )
				return false;
			static_cast<const State*>( state )->exportSnapshot( *static_cast<StateSnapshot*>( outSnapshot ) );
			return true;
		} else {
			(void)state;
			(void)outSnapshot;
			return false;
		}
	}

public:
	TypedGraphReloader( engine::core::Uuid uuid, uint64_t schemaHash, StaticEvalFn fallbackEval,
						StaticBatchFn fallbackBatch = nullptr, std::filesystem::path stagingDir = {} )
		: loader_( GraphHotReloader::Contract{ uuid, schemaHash, sizeof( Inputs ), sizeof( Outputs ),
											   []() constexpr -> size_t {
												   if constexpr ( kHasState )
													   return sizeof( State );
												   else
													   return 0;
											   }(),
											   true },
				   std::move( stagingDir ) ),
		  fallbackEval_( fallbackEval ), fallbackBatch_( fallbackBatch ) {}

	GraphHotReloader& raw() noexcept { return loader_; }
	const GraphHotReloader& raw() const noexcept { return loader_; }
	void watch( std::filesystem::path dylibPath ) { loader_.watch( std::move( dylibPath ) ); }
	uint64_t generation() const noexcept { return loader_.generation(); }
	bool loaded() const noexcept { return loader_.loaded(); }
	void purgeRetired() noexcept { loader_.purgeRetired(); }

	ReloadStatus reloadFromDylib( const std::filesystem::path& path ) {
		return loader_.reloadFromDylib( path );
	}
	ReloadStatus pollAndReload() { return loader_.pollAndReload(); }

	template <class S = State>
		requires( !std::is_void_v<S> )
	ReloadStatus reloadPreservingState( const std::filesystem::path& path, S& liveState ) {
		return loader_.reloadPreservingState( path, &liveState, &staticExportState );
	}

	template <class S = State>
		requires( !std::is_void_v<S> )
	ReloadStatus pollAndReload( S& liveState ) {
		return loader_.pollAndReload( &liveState, &staticExportState );
	}

	template <class S = State>
		requires( std::is_void_v<S> )
	Outputs evaluate( const Inputs& in ) const {
		if ( const auto fn = loader_.liveEval() ) {
			Outputs out{};
			fn( &in, nullptr, &out );
			return out;
		}
		return fallbackEval_( in );
	}

	template <class S = State>
		requires( !std::is_void_v<S> )
	Outputs evaluate( const Inputs& in, const S& state ) const {
		if ( const auto fn = loader_.liveEval() ) {
			Outputs out{};
			fn( &in, &state, &out );
			return out;
		}
		return fallbackEval_( in, state );
	}

	template <class S = State>
		requires( std::is_void_v<S> )
	void evaluateBatch( const Inputs* in, Outputs* out, size_t count ) const {
		if ( const auto fn = loader_.liveEvalBatch() ) {
			fn( in, nullptr, out, count );
			return;
		}
		if ( fallbackBatch_ ) {
			fallbackBatch_( in, out, count );
			return;
		}
		for ( size_t i = 0; i < count; ++i )
			out[i] = evaluate( in[i] );
	}

	template <class S = State>
		requires( !std::is_void_v<S> )
	void evaluateBatch( const Inputs* in, const S& state, Outputs* out, size_t count ) const {
		if ( const auto fn = loader_.liveEvalBatch() ) {
			fn( in, &state, out, count );
			return;
		}
		if ( fallbackBatch_ ) {
			fallbackBatch_( in, state, out, count );
			return;
		}
		for ( size_t i = 0; i < count; ++i )
			out[i] = evaluate( in[i], state );
	}
};

} // namespace engine::graph
