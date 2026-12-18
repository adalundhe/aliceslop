// Comprehensive Live Apple M5 Max Verification Suite for Build/Compile Lane 5:
//   OrraDagDaemonHotReloadRemoteCasAndBisect
//   - Suite 0: Engine JSON Config, Upward Overrides, 9 Negative Controls,
//              and Zero-Cost Disabled Path (0 heap allocations, 0 fds)
//   - Suite 1: Real macOS kqueue / EVFILT_VNODE Resident Merkle Daemon (220+ files,
//              O(1) 1-file rehash without full rescan, atomic rename, dir rename, zero fd leaks)
//   - Suite 2: C++20 Explicit Clang Modules (.pcm) & ThinLTO DAG Planner (deterministic
//              Digest256 action keys, comment/whitespace early cutoff, cycle & depth checks)
//   - Suite 3: REAL Live dlopen .dylib Zero-Restart Hot-Reload (v1=42 -> v2=99 -> ABI
//              reject -> atomic rollback=42) + Live JSON Config Swap & Invalid Reject +
//              Live MTLBinaryArchive Delta Tracker & GPU Compute PSO Hot-Swap
//   - Suite 4: Shared Remote CAS + LZFSE Wire Framing + Dedup + Speculative Pre-Warm +
//              CRC32 & Independent SHA-256 Corruption Rejection
//   - Suite 5: Automated O(log N) OrraDag Bisect Regression Pinpointing across 64 commits
//              (exact revision #37 in <= 7 evals, Welch p-value, FLIP & VRAM deltas, zero FP)

#import <Foundation/Foundation.h>
#import <Metal/Metal.h>

#include "Engine/Build/OrraDagDaemonHotReloadRemoteCasAndBisect.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <memory>
#include <new>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <sys/file.h>
#include <thread>
#include <unordered_map>
#include <unistd.h>
#include <vector>

namespace {

std::atomic<bool> gTrackAllocs{ false };
std::atomic<uint64_t> gAllocCount{ 0ull };

void* trackedAlloc( std::size_t size, std::size_t alignment ) {
	if ( gTrackAllocs.load( std::memory_order_relaxed ) )
		gAllocCount.fetch_add( 1ull, std::memory_order_relaxed );
	const std::size_t req = ( size == 0u ) ? 1u : size;
	if ( alignment <= alignof( std::max_align_t ) ) {
		if ( void* p = std::malloc( req ) )
			return p;
		throw std::bad_alloc();
	}
	const std::size_t effAlign = std::max<std::size_t>( alignment, sizeof( void* ) );
	void* p = nullptr;
	if ( ::posix_memalign( &p, effAlign, req ) != 0 || p == nullptr )
		throw std::bad_alloc();
	return p;
}

struct ScopedZeroAllocProbe {
	ScopedZeroAllocProbe() noexcept {
		gAllocCount.store( 0ull, std::memory_order_release );
		gTrackAllocs.store( true, std::memory_order_release );
	}
	~ScopedZeroAllocProbe() noexcept { gTrackAllocs.store( false, std::memory_order_release ); }

	[[nodiscard]] uint64_t allocations() const noexcept {
		return gAllocCount.load( std::memory_order_acquire );
	}
};

} // namespace

void* operator new( std::size_t size ) {
	return trackedAlloc( size, alignof( std::max_align_t ) );
}
void* operator new[]( std::size_t size ) {
	return trackedAlloc( size, alignof( std::max_align_t ) );
}
void* operator new( std::size_t size, std::align_val_t al ) {
	return trackedAlloc( size, static_cast<std::size_t>( al ) );
}
void* operator new[]( std::size_t size, std::align_val_t al ) {
	return trackedAlloc( size, static_cast<std::size_t>( al ) );
}
void operator delete( void* p ) noexcept {
	std::free( p );
}
void operator delete[]( void* p ) noexcept {
	std::free( p );
}
void operator delete( void* p, std::size_t ) noexcept {
	std::free( p );
}
void operator delete[]( void* p, std::size_t ) noexcept {
	std::free( p );
}
void operator delete( void* p, std::align_val_t ) noexcept {
	std::free( p );
}
void operator delete[]( void* p, std::align_val_t ) noexcept {
	std::free( p );
}
void operator delete( void* p, std::size_t, std::align_val_t ) noexcept {
	std::free( p );
}
void operator delete[]( void* p, std::size_t, std::align_val_t ) noexcept {
	std::free( p );
}

namespace {

using namespace engine::build;
using namespace engine::core;

void require( bool cond, const std::string& msg ) {
	if ( !cond )
		throw std::runtime_error( "OrraDagDaemonHotReloadRemoteCasAndBisectTest FAILED: " + msg );
}

std::filesystem::path findOrraMetalRoot() {
	std::error_code ec;
	std::filesystem::path cur = std::filesystem::current_path( ec );
	for ( int depth = 0; depth < 6; ++depth ) {
		if ( std::filesystem::is_directory( cur / "OrraMetal" / "Engine" / "Config", ec ) )
			return cur / "OrraMetal";
		if ( std::filesystem::is_directory( cur / "Engine" / "Config", ec ) )
			return cur;
		if ( !cur.has_parent_path() || cur.parent_path() == cur )
			break;
		cur = cur.parent_path();
	}
	throw std::runtime_error( "Unable to locate OrraMetal root from current working directory" );
}

struct TempWorkspaceGuard {
	std::filesystem::path root{};

	explicit TempWorkspaceGuard( std::string_view tag ) {
		std::error_code ec;
		root = std::filesystem::temp_directory_path( ec ) /
			   ( "orra_dag_frontier_test_" + std::string( tag ) + "_" + std::to_string( ::getpid() ) + "_" +
				 std::to_string( frontier_detail::nextHotSeq() ) );
		std::filesystem::remove_all( root, ec );
		std::filesystem::create_directories( root, ec );
		require( !ec && std::filesystem::is_directory( root, ec ),
				 "failed to create temp workspace: " + root.string() );
	}

	~TempWorkspaceGuard() {
		std::error_code ec;
		std::filesystem::remove_all( root, ec );
	}

	[[nodiscard]] std::filesystem::path path( const std::filesystem::path& rel ) const { return root / rel; }
};

void writeFileAtomicStrict( const std::filesystem::path& p, std::string_view text ) {
	auto res = engine::build::detail::atomicWriteText( p, text );
	require( bool( res ),
			 "atomicWriteText failed for " + p.string() + ": " + ( res ? "" : res.error().format() ) );
}

void writeFileInPlaceStrict( const std::filesystem::path& p, std::string_view text ) {
	const int fd = ::open( p.c_str(), O_WRONLY | O_TRUNC | O_CLOEXEC );
	require( fd >= 0, "open(O_WRONLY|O_TRUNC) failed for " + p.string() );
	const bool ok = text.empty() || engine::build::detail::writeAllFd( fd, text.data(), text.size() );
	const int closeRc = ::close( fd );
	require( ok && closeRc == 0, "in-place write/close failed for " + p.string() );
}

int probeLowestAvailableFd() {
	const int fd = ::dup( 0 );
	require( fd >= 0, "dup(0) fd watermark probe failed" );
	::close( fd );
	return fd;
}

bool containsArg( const std::vector<std::string>& argv, std::string_view needle ) {
	return std::find( argv.begin(), argv.end(), needle ) != argv.end();
}

// ============================================================================
// Suite 0: Engine JSON Config Load + Upward Overrides + 9 Negative Controls +
//          Zero-Cost Disabled Path (0 Heap Allocations, 0 FDs)
// ============================================================================
void testSuite0ConfigOverridesNegativeControlsAndDisabledPath( const std::filesystem::path& orraRoot ) {
	std::cout << "[Suite 0] Engine JSON config, upward overrides, negative controls & "
				 "zero-cost disabled path...\n";

	// 0a. Verify Engine JSON config exists and is non-empty.
	const std::filesystem::path engineCfgPath =
		orraRoot / "Engine" / "Config" / "Build" /
		"orra_dag_daemon_hot_reload_remote_cas_and_bisect_config.json";

	auto engBytes = engine::build::detail::readFileBytes( engineCfgPath );
	require( bool( engBytes ) && !engBytes.value().empty(),
			 "failed to read Engine/Config/Build JSON config file" );

	// 0b. Load via ConfigRegistry and verify defaults match exactly.
	ConfigRegistry reg( orraRoot );
	auto engLoaded = OrraDagFrontierConfig::loadDefaultConfig( reg );
	require( bool( engLoaded ),
			 "loadDefaultConfig failed: " + ( engLoaded ? "" : engLoaded.error().format() ) );

	const OrraDagFrontierConfig baseCfg = *engLoaded.value();
	require( baseCfg.schemaVersion == 1u && baseCfg.enabled, "unexpected default schema_version/enabled" );
	require( baseCfg.kqueueMaxWatchedDirs == 4096u && baseCfg.kqueueMaxWatchedFiles == 65536u,
			 "unexpected kqueue default caps" );
	require( baseCfg.kqueueDebounceMs == 15u, "unexpected kqueue_debounce_ms default" );
	require( baseCfg.hotReloadRollbackHistoryDepth == 16u, "unexpected rollback history depth default" );
	require( baseCfg.remoteCasMaxConcurrency == 16u && baseCfg.remoteCasTimeoutMs == 5000u,
			 "unexpected remote CAS defaults" );
	require( baseCfg.bisectMinSamples == 5u && std::abs( baseCfg.bisectWelchAlpha - 0.05 ) < 1e-9,
			 "unexpected bisect statistical defaults" );

	// 0c. Upward overrides must succeed cleanly with zero artificial ceilings!
	reg.setEngineOverrideJson( "Build/OrraDagDaemonHotReloadRemoteCasAndBisect", R"({
		"kqueue_max_watched_dirs": 32768,
		"kqueue_max_watched_files": 500000,
		"kqueue_debounce_ms": 50,
		"pcm_cache_max_bytes": 17179869184,
		"thin_lto_cache_max_bytes": 34359738368,
		"max_pcm_transitive_depth": 256,
		"hot_reload_rollback_history_depth": 128,
		"remote_cas_timeout_ms": 30000,
		"remote_cas_max_blob_bytes": 2147483648,
		"remote_cas_max_concurrency": 64,
		"bisect_min_samples": 25,
		"bisect_max_vram_regression_bytes": 134217728,
		"bisect_max_evaluations": 128
	})" );
	auto rel = reg.reloadIfModified( "Engine/Build/OrraDagDaemonHotReloadRemoteCasAndBisect" );
	require( bool( rel ) && rel.value() == ReloadStatus::Reloaded,
			 "upward override reload failed: " + ( rel ? "" : rel.error().format() ) );

	const OrraDagFrontierConfig& upCfg =
		reg.get<OrraDagFrontierConfig>( "Engine/Build/OrraDagDaemonHotReloadRemoteCasAndBisect" );
	require( upCfg.kqueueMaxWatchedDirs == 32768u && upCfg.kqueueMaxWatchedFiles == 500000u,
			 "kqueue upward overrides did not propagate" );
	require( upCfg.pcmCacheMaxBytes == 17179869184ull && upCfg.thinLtoCacheMaxBytes == 34359738368ull,
			 "PCM/ThinLTO upward overrides did not propagate" );
	require( upCfg.hotReloadRollbackHistoryDepth == 128u && upCfg.remoteCasMaxConcurrency == 64u,
			 "hot-reload/remote-CAS upward overrides did not propagate" );
	require( upCfg.remoteCasMaxBlobBytes == 2147483648ull && upCfg.bisectMinSamples == 25u &&
				 upCfg.bisectMaxVramRegressionBytes == 134217728ll && upCfg.bisectMaxEvaluations == 128u,
			 "bisect/remote-CAS upward overrides did not propagate" );

	// 0d. 7 Strict Negative Controls (reject invalid overrides & preserve live valid config).
	auto expectNegativeFail = [&]( std::string_view patch, ConfigErrorCode expectedCode, const char* label ) {
		reg.setEngineOverrideJson( "Build/OrraDagDaemonHotReloadRemoteCasAndBisect", std::string( patch ) );
		auto r = reg.reloadIfModified( "Engine/Build/OrraDagDaemonHotReloadRemoteCasAndBisect" );
		require( !r, std::string( "negative control unexpectedly accepted: " ) + label );
		require( r.error().code == expectedCode,
				 std::string( "wrong ConfigErrorCode for " ) + label + ": " + r.error().format() );
		const auto& preserved =
			reg.get<OrraDagFrontierConfig>( "Engine/Build/OrraDagDaemonHotReloadRemoteCasAndBisect" );
		require( preserved.kqueueMaxWatchedDirs == 32768u && preserved.hotReloadRollbackHistoryDepth == 128u,
				 std::string( "live valid config mutated after rejected override: " ) + label );
	};

	expectNegativeFail( R"({"unknown_frontier_knob": 42})", ConfigErrorCode::UnknownKey, "unknown key" );
	expectNegativeFail( R"({"bisect_welch_alpha": 0.9})", ConfigErrorCode::RangeViolation,
						"welch alpha > 0.5" );
	expectNegativeFail( R"({"bisect_min_samples": 1})", ConfigErrorCode::RangeViolation,
						"bisect min samples < 2" );
	expectNegativeFail( R"({"bisect_max_flip_regression": 1.5})", ConfigErrorCode::RangeViolation,
						"FLIP threshold > 1.0" );
	expectNegativeFail( R"({"hot_reload_shadow_rel_dir": "../escape"})", ConfigErrorCode::RangeViolation,
						"shadow dir path traversal" );
	expectNegativeFail( R"({"remote_cas_endpoint_relpath": "/tmp/escape"})", ConfigErrorCode::RangeViolation,
						"absolute remote CAS path" );
	expectNegativeFail( R"({"hot_reload_rollback_history_depth": 0})", ConfigErrorCode::RangeViolation,
						"zero rollback history depth" );
	expectNegativeFail( R"({"hot_reload_rollback_history_depth": 1})", ConfigErrorCode::RangeViolation,
						"rollback history depth < 2" );
	expectNegativeFail( R"({"kqueue_debounce_ms": "fast"})", ConfigErrorCode::TypeMismatch,
						"debounce ms string type mismatch" );

	// 0e. Zero-cost disabled path: enabled=false => 0 heap allocations, 0 fds, 0 work!
	OrraDagFrontierConfig disabledCfg = baseCfg;
	disabledCfg.enabled = false;

	ResidentKqueueMerkleDaemon daemon;
	ClangModuleAndThinLtoPlanner planner;
	ZeroRestartHotReloadManager hotReload;
	SharedRemoteCasClient remoteCas;
	OrraDagBisectEngine bisect;

	const std::filesystem::path emptyPath{};
	const PcmModuleSpec emptyPcm{};
	const DylibReloadRequest emptyDylib{};
	const std::vector<std::string> emptyRevs{};
	const std::array<Digest256, 1> emptyDeps{};
	const int fdBefore = probeLowestAvailableFd();
	uint64_t disabledAllocs = 0u;
	{
		ScopedZeroAllocProbe probe;
		daemon.configure( disabledCfg );
		auto wRes = daemon.watchWorkspace( emptyPath );
		auto pRes = daemon.pollDirtyEvents( 0u );
		auto aRes = daemon.pollAndComputeAffectedNodes( 0u );

		planner.configure( disabledCfg );
		auto pcmRes = planner.planPcmModule( emptyPcm );

		hotReload.configure( disabledCfg );
		auto hrRes = hotReload.hotReloadDylib( emptyDylib );

		remoteCas.configure( disabledCfg, nullptr, nullptr );
		auto preRes = remoteCas.speculativePrefetch( emptyDeps );

		bisect.configure( disabledCfg );
		auto bRes = bisect.bisect( emptyRevs, nullptr );

		disabledAllocs = probe.allocations();
		require( bool( wRes ) && bool( pRes ) && bool( aRes ) && bool( pcmRes ) && bool( hrRes ) &&
					 bool( preRes ) && bool( bRes ),
				 "disabled zero-cost path returned error" );
		require( !daemon.isOpen() && daemon.watchedFileCount() == 0u && daemon.watchedDirCount() == 0u,
				 "disabled daemon opened fds" );
		require( pRes.value().empty() && aRes.value().affectedNodes.empty() && preRes.value() == 0u &&
					 !bRes.value().foundRegression && bRes.value().evaluationsRun == 0u,
				 "disabled path performed unexpected work" );
	}
	const int fdAfter = probeLowestAvailableFd();
	require( disabledAllocs == 0u,
			 "zero-cost disabled path allocated " + std::to_string( disabledAllocs ) + " times" );
	require( fdAfter == fdBefore, "zero-cost disabled path leaked file descriptors" );

	std::cout << "  [PASS] Suite 0: Engine JSON config, upward overrides, 9 negative "
				 "controls & 0-alloc disabled path verified.\n";
}

// ============================================================================
// Suite 1: Real macOS kqueue Resident Merkle Daemon Proof (220+ Files, O(1) Rehash)
// ============================================================================
void testSuite1KqueueResidentMerkleDaemon( const OrraDagFrontierConfig& baseCfg ) {
	std::cout << "[Suite 1] Real macOS kqueue / EVFILT_VNODE Resident Merkle Daemon (220+ files)...\n";

	TempWorkspaceGuard ws( "kqueue_merkle" );
	constexpr uint32_t kNumDirs = 12u;
	constexpr uint32_t kFilesPerDir = 19u; // 12 * 19 = 228 files!
	for ( uint32_t d = 0u; d < kNumDirs; ++d ) {
		const std::string sub = ( d < 6u ? "inc/sub_" : "src/sub_" ) + std::to_string( d % 6u );
		for ( uint32_t f = 0u; f < kFilesPerDir; ++f ) {
			const std::string ext = ( d < 6u ) ? ".hpp" : ".cpp";
			const std::string name = "unit_" + std::to_string( d ) + "_" + std::to_string( f ) + ext;
			writeFileAtomicStrict( ws.path( sub + "/" + name ),
								   "// file " + name + "\nconstexpr int kVal_" + std::to_string( d ) + "_" +
									   std::to_string( f ) + " = " + std::to_string( d * 100u + f ) + ";\n" );
		}
	}

	const std::string commonRel = "inc/sub_0/unit_0_0.hpp";
	const std::string midRel = "inc/sub_1/unit_1_0.hpp";
	const std::string leafRel = "inc/sub_2/unit_2_5.hpp";

	// 1a. Verify configured kqueue_max_watched_files cap is strictly enforced with zero fd leaks.
	const int fdWatermarkBeforeCapTest = probeLowestAvailableFd();
	{
		OrraDagFrontierConfig smallCap = baseCfg;
		smallCap.kqueueMaxWatchedFiles = 10u;
		ResidentKqueueMerkleDaemon capDaemon;
		capDaemon.configure( smallCap );
		auto res = capDaemon.watchWorkspace( ws.root );
		require( !res && res.error().status == DagStatus::ConfigError,
				 "kqueue_max_watched_files cap must reject 228-file workspace cleanly" );
		require( !capDaemon.isOpen() && capDaemon.watchedFileCount() == 0u,
				 "failed watchWorkspace must release all opened fds" );
	}
	require( probeLowestAvailableFd() == fdWatermarkBeforeCapTest,
			 "failed cap-rejected watchWorkspace leaked file descriptors" );

	// 1b. Watch full 228-file workspace and verify exact fd teardown at end of scope.
	const int fdBeforeWatch = probeLowestAvailableFd();
	{
		ResidentKqueueMerkleDaemon daemon;
		daemon.configure( baseCfg );

		auto watchRes = daemon.watchWorkspace( ws.root );
		require( bool( watchRes ),
				 "watchWorkspace failed: " + ( watchRes ? "" : watchRes.error().format() ) );
		require( daemon.isOpen(), "kqueue fd must be open" );
		require( daemon.watchedFileCount() == static_cast<size_t>( kNumDirs * kFilesPerDir ),
				 "expected 228 watched files, got " + std::to_string( daemon.watchedFileCount() ) );
		require( daemon.watchedDirCount() >= kNumDirs + 3u,
				 "expected >= 15 watched directories, got " + std::to_string( daemon.watchedDirCount() ) );

		// Register reverse header include-dependency graph + downstream DAG link node.
		daemon.registerHeaderInclude( midRel, commonRel );
		const std::vector<std::string> midIncludes = { midRel };
		for ( int i = 0; i < 5; ++i )
			daemon.registerIncludeDependencies( "tu_mid_" + std::to_string( i ), midIncludes );
		const std::vector<std::string> leafIncludes = { leafRel };
		daemon.registerIncludeDependencies( "tu_42", leafIncludes );
		daemon.registerNodeDependency( "link_app", "tu_42" );

		// Initial root Merkle must match independent full-tree oracle bit-for-bit.
		const Digest256 initialRoot = daemon.rootMerkleDigest();
		require( !initialRoot.isZero(), "initial root Merkle digest must be non-zero" );
		auto oracle0 = ResidentKqueueMerkleDaemon::computeFullTreeMerkleOracle( ws.root );
		require( bool( oracle0 ) && oracle0.value() == initialRoot,
				 "initial daemon Merkle root disagrees with full-tree oracle" );

		// Idle poll must return 0 dirty events immediately.
		auto idleRes = daemon.pollAndComputeAffectedNodes( 0u );
		require( bool( idleRes ) && idleRes.value().dirtyEvents.empty(),
				 "idle workspace unexpectedly reported dirty events" );

		// 1c. Mutate 1 header in-place on disk -> kqueue detects immediately with exactly 1 file rehashed!
		writeFileInPlaceStrict( ws.path( leafRel ), "// edited v2\nconstexpr int kLeafEdited = 777;\n" );
		auto scan1 = daemon.pollAndComputeAffectedNodes( 0u );
		require( bool( scan1 ), "pollAndComputeAffectedNodes(1) failed" );
		const auto& r1 = scan1.value();
		require( r1.dirtyEvents.size() == 1u,
				 "expected exactly 1 dirty event, got " + std::to_string( r1.dirtyEvents.size() ) );
		require( r1.dirtyEvents[0].path == leafRel,
				 "wrong dirty path: " + r1.dirtyEvents[0].path + " vs " + leafRel );
		require( hasDirtyFlag( r1.dirtyEvents[0].flags, DaemonDirtyFlags::Modified ),
				 "expected Modified flag on in-place header write" );
		require( r1.filesRehashed == 1u,
				 "expected exactly 1 file rehashed (no full rescan!), got " +
					 std::to_string( r1.filesRehashed ) );
		require( r1.dirsRehashed <= 4u,
				 "expected O(depth) dirs rehashed, got " + std::to_string( r1.dirsRehashed ) );
		require( r1.affectedNodes.size() == 2u && r1.affectedNodes[0] == "link_app" &&
					 r1.affectedNodes[1] == "tu_42",
				 "wrong affected node set for leafRel mutation" );
		require( r1.rootMerkleDigest != initialRoot, "root Merkle digest did not advance after mutation" );
		auto oracle1 = ResidentKqueueMerkleDaemon::computeFullTreeMerkleOracle( ws.root );
		require( bool( oracle1 ) && oracle1.value() == r1.rootMerkleDigest,
				 "incremental Merkle root after 1-file edit disagrees with full-tree oracle" );

		// 1d. Atomic rename edit on transitive root header -> propagates common -> mid -> 5 TUs!
		writeFileAtomicStrict( ws.path( commonRel ), "// atomic rename v2\nconstexpr int kCommon = 909;\n" );
		auto scan2 = daemon.pollAndComputeAffectedNodes( 0u );
		require( bool( scan2 ), "pollAndComputeAffectedNodes(2) failed" );
		const auto& r2 = scan2.value();
		require( !r2.dirtyEvents.empty() && r2.dirtyEvents[0].path == commonRel,
				 "atomic rename edit on commonRel not detected" );
		require( r2.filesRehashed == 1u,
				 "atomic rename scan should rehash only 1 file, got " + std::to_string( r2.filesRehashed ) );
		require( r2.dirsRehashed <= 4u,
				 "atomic rename scan rehashed too many dirs: " + std::to_string( r2.dirsRehashed ) );
		require( r2.affectedNodes.size() == 5u && r2.affectedNodes.front() == "tu_mid_0" &&
					 r2.affectedNodes.back() == "tu_mid_4",
				 "transitive reverse header graph propagation mismatch" );
		auto oracle2 = ResidentKqueueMerkleDaemon::computeFullTreeMerkleOracle( ws.root );
		require( bool( oracle2 ) && oracle2.value() == r2.rootMerkleDigest,
				 "incremental Merkle root after atomic rename disagrees with full-tree oracle" );

		// 1e. File creation & deletion detection via directory EVFILT_VNODE.
		const std::string createdRel = "inc/sub_3/brand_new.hpp";
		writeFileAtomicStrict( ws.path( createdRel ), "constexpr int kFresh = 1;\n" );
		auto scanCreate = daemon.pollAndComputeAffectedNodes( 0u );
		require( bool( scanCreate ) && !scanCreate.value().dirtyEvents.empty(),
				 "new file creation was not detected by directory kqueue watch" );
		bool sawCreated = false;
		for ( const auto& ev : scanCreate.value().dirtyEvents ) {
			if ( ev.path == createdRel && hasDirtyFlag( ev.flags, DaemonDirtyFlags::Created ) )
				sawCreated = true;
		}
		require( sawCreated, "missing Created event for brand_new.hpp" );
		auto oracle3 = ResidentKqueueMerkleDaemon::computeFullTreeMerkleOracle( ws.root );
		require( bool( oracle3 ) && oracle3.value() == daemon.rootMerkleDigest(),
				 "Merkle root after creation disagrees with full-tree oracle" );

		std::error_code remEc;
		std::filesystem::remove( ws.path( createdRel ), remEc );
		require( !remEc, "failed removing brand_new.hpp" );
		auto scanDelete = daemon.pollAndComputeAffectedNodes( 0u );
		require( bool( scanDelete ) && !scanDelete.value().dirtyEvents.empty(),
				 "file deletion was not detected by kqueue" );
		bool sawDeleted = false;
		for ( const auto& ev : scanDelete.value().dirtyEvents ) {
			if ( ev.path == createdRel && hasDirtyFlag( ev.flags, DaemonDirtyFlags::Deleted ) )
				sawDeleted = true;
		}
		require( sawDeleted, "missing Deleted event for brand_new.hpp" );
		auto oracle4 = ResidentKqueueMerkleDaemon::computeFullTreeMerkleOracle( ws.root );
		require( bool( oracle4 ) && oracle4.value() == daemon.rootMerkleDigest(),
				 "Merkle root after deletion disagrees with full-tree oracle" );

		// 1f. Directory rename regression (mv inc/sub_3 inc/sub_x): dependent TUs MUST be in affectedNodes
		//     and Merkle root MUST match the full-tree oracle bit-for-bit!
		const std::string sub3Hdr = "inc/sub_3/unit_3_4.hpp";
		const std::string subxHdr = "inc/sub_x/unit_3_4.hpp";
		const std::vector<std::string> sub3Includes = { sub3Hdr };
		daemon.registerIncludeDependencies( "tu_sub3_dep", sub3Includes );
		daemon.registerNodeDependency( "link_sub3", "tu_sub3_dep" );

		std::error_code dirRenEc;
		std::filesystem::rename( ws.path( "inc/sub_3" ), ws.path( "inc/sub_x" ), dirRenEc );
		require( !dirRenEc, "failed renaming inc/sub_3 -> inc/sub_x: " + dirRenEc.message() );

		auto scanDirRen = daemon.pollAndComputeAffectedNodes( 0u );
		require( bool( scanDirRen ),
				 "pollAndComputeAffectedNodes after dir rename failed: " +
					 ( scanDirRen ? "" : scanDirRen.error().format() ) );
		const auto& rDir = scanDirRen.value();
		const bool hasTuSub3 = std::find( rDir.affectedNodes.begin(), rDir.affectedNodes.end(),
										  "tu_sub3_dep" ) != rDir.affectedNodes.end();
		const bool hasLinkSub3 = std::find( rDir.affectedNodes.begin(), rDir.affectedNodes.end(),
											"link_sub3" ) != rDir.affectedNodes.end();
		require( hasTuSub3 && hasLinkSub3,
				 "directory rename inc/sub_3 -> inc/sub_x missed dependent TUs in affectedNodes!" );
		bool sawSub3Removed = false;
		bool sawSubxCreated = false;
		for ( const auto& ev : rDir.dirtyEvents ) {
			if ( ev.path == sub3Hdr && hasDirtyFlag( ev.flags, DaemonDirtyFlags::Deleted ) &&
				 hasDirtyFlag( ev.flags, DaemonDirtyFlags::Renamed ) ) {
				sawSub3Removed = true;
			}
			if ( ev.path == subxHdr && hasDirtyFlag( ev.flags, DaemonDirtyFlags::Created ) ) {
				sawSubxCreated = true;
			}
		}
		require( sawSub3Removed && sawSubxCreated,
				 "directory rename must emit Deleted|Renamed for old child files and Created for moved files" );
		auto oracleDirRen = ResidentKqueueMerkleDaemon::computeFullTreeMerkleOracle( ws.root );
		require( bool( oracleDirRen ) && oracleDirRen.value() == rDir.rootMerkleDigest,
				 "Merkle root after directory rename disagrees with full-tree oracle" );

		// Verify moved directory subtree has live kqueue watches attached.
		writeFileInPlaceStrict( ws.path( subxHdr ), "// post-rename edit\nconstexpr int kMoved = 314;\n" );
		auto scanPostMove = daemon.pollAndComputeAffectedNodes( 0u );
		require( bool( scanPostMove ) && scanPostMove.value().filesRehashed == 1u &&
					 !scanPostMove.value().dirtyEvents.empty() &&
					 scanPostMove.value().dirtyEvents[0].path == subxHdr,
				 "moved directory subtree failed to track subsequent file edit" );
		auto oraclePostMove = ResidentKqueueMerkleDaemon::computeFullTreeMerkleOracle( ws.root );
		require( bool( oraclePostMove ) && oraclePostMove.value() == scanPostMove.value().rootMerkleDigest,
				 "Merkle root after post-rename edit disagrees with full-tree oracle" );

		// 1g. Absolute depfile prerequisite paths must normalize relative to workspaceRoot_ and match kqueue events!
		DepfileData absDepfile{};
		absDepfile.primaryTarget = "tu_abs_dep.o";
		absDepfile.dependencies = { ws.path( subxHdr ).string() };
		daemon.registerIncludeDependenciesFromDepfile( "tu_abs_dep", absDepfile );
		writeFileInPlaceStrict( ws.path( subxHdr ), "// abs depfile trigger\nconstexpr int kMoved = 628;\n" );
		auto scanAbsDep = daemon.pollAndComputeAffectedNodes( 0u );
		require( bool( scanAbsDep ), "pollAndComputeAffectedNodes after abs depfile edit failed" );
		const bool hasTuAbsDep =
			std::find( scanAbsDep.value().affectedNodes.begin(), scanAbsDep.value().affectedNodes.end(),
					   "tu_abs_dep" ) != scanAbsDep.value().affectedNodes.end();
		require( hasTuAbsDep,
				 "absolute depfile prerequisite path failed to match workspace-relative kqueue event!" );

		std::cout << std::fixed << std::setprecision( 3 )
				  << "  [PASS] Suite 1: Watched " << daemon.watchedFileCount() << " files + "
				  << daemon.watchedDirCount() << " dirs; 1-file edit scan=" << r1.scanElapsedMs
				  << " ms, atomic-rename transitive scan=" << r2.scanElapsedMs
				  << " ms (filesRehashed=1), dir rename affectedNodes & Merkle oracle parity verified.\n";

		daemon.stop();
		require( !daemon.isOpen() && daemon.watchedFileCount() == 0u && daemon.watchedDirCount() == 0u,
				 "daemon.stop() did not reset state cleanly" );
	}
	const int fdAfterWatch = probeLowestAvailableFd();
	require( fdAfterWatch == fdBeforeWatch,
			 "kqueue daemon leaked fds: watermark before=" + std::to_string( fdBeforeWatch ) +
				 ", after=" + std::to_string( fdAfterWatch ) );
}

// ============================================================================
// Suite 2: C++20 Explicit Clang Modules (.pcm) & ThinLTO DAG Planner Proof
// ============================================================================
void testSuite2ClangModulesAndThinLtoPlanner( const OrraDagFrontierConfig& baseCfg ) {
	std::cout << "[Suite 2] C++20 Explicit Clang Modules (.pcm) & ThinLTO DAG Planner...\n";

	TempWorkspaceGuard ws( "pcm_thinlto" );
	const std::filesystem::path coreHdr = ws.path( "include/core_math.hpp" );
	const std::filesystem::path geomHdr = ws.path( "include/geometry.hpp" );
	const std::filesystem::path sceneSrc = ws.path( "src/scene.cpp" );

	writeFileAtomicStrict( coreHdr, R"(#pragma once
inline constexpr int kCoreScale = 4;
inline constexpr const char* kBanner = "// literal comment stays significant";
inline int scaleValue(int x) { return x * kCoreScale; }
)" );
	writeFileAtomicStrict( geomHdr, R"(#pragma once
#include "core_math.hpp"
inline int boxArea(int w, int h) { return scaleValue(w * h); }
)" );
	writeFileAtomicStrict( sceneSrc, R"(#include "geometry.hpp"
int computeScene() { return boxArea(3, 5); }
)" );

	ClangModuleAndThinLtoPlanner planner;
	planner.configure( baseCfg );

	const std::vector<PcmModuleSpec> specs = {
		PcmModuleSpec{
			"core_math",
			coreHdr,
			{ "-I" + ws.path( "include" ).string(), "-Wall", "-Werror" },
			Sha256::hashString( "closure:core_math" ),
			ws.path( "pcm/core_math.pcm" ),
			true,
			{},
			"clang-20-arm64-apple-darwin",
		},
		PcmModuleSpec{
			"geometry",
			geomHdr,
			{ "-I" + ws.path( "include" ).string(), "-Wall", "-Werror" },
			Sha256::hashString( "closure:geometry" ),
			ws.path( "pcm/geometry.pcm" ),
			true,
			{ "core_math" },
			"clang-20-arm64-apple-darwin",
		},
	};

	auto planA = planner.planPcmGraph( specs );
	auto planB = planner.planPcmGraph( specs );
	require( bool( planA ) && bool( planB ) && planA.value().size() == 2u, "planPcmGraph failed" );
	require( planA.value()[0].moduleName == "core_math" && planA.value()[1].moduleName == "geometry",
			 "PCM topological order wrong" );
	require( planA.value()[0].actionKey == planB.value()[0].actionKey &&
				 planA.value()[1].actionKey == planB.value()[1].actionKey,
			 "PCM action keys are not deterministic" );

	// Verify consistent Clang C++20 explicit header-unit flags on producer and consumer
	// (-xc++-header -fmodule-header=user --precompile -fno-implicit-modules -fno-implicit-module-maps,
	//  -fmodule-file=<hdr>=<pcm>, -flto=thin, -Wl,-cache_path_lto,..., NO legacy ObjC -fmodules!).
	const auto& coreArgv = planA.value()[0].argv;
	const auto& geomArgv = planA.value()[1].argv;
	require( containsArg( coreArgv, "-std=c++20" ) && containsArg( coreArgv, "-xc++-header" ) &&
				 containsArg( coreArgv, "-fmodule-header=user" ) && containsArg( coreArgv, "--precompile" ) &&
				 containsArg( coreArgv, "-fno-implicit-modules" ) &&
				 containsArg( coreArgv, "-fno-implicit-module-maps" ) && containsArg( coreArgv, "-flto=thin" ) &&
				 !containsArg( coreArgv, "-fmodules" ),
			 "missing expected C++20 explicit header-unit / ThinLTO compile flags on core_math" );
	require( containsArg( geomArgv, "-fmodule-file=" + coreHdr.string() + "=" +
										ws.path( "pcm/core_math.pcm" ).string() ),
			 "missing consistent header-unit -fmodule-file dependency flag on geometry" );

	ThinLtoCompileSpec tuSpec{};
	tuSpec.nodeId = "cxx:scene";
	tuSpec.sourcePath = sceneSrc;
	tuSpec.outputObjectPath = ws.path( "obj/scene.o" );
	tuSpec.importedPcms = { { geomHdr.string(), ws.path( "pcm/geometry.pcm" ) } };
	tuSpec.importedModuleInterfaceDigests = { { "geometry", planA.value()[1].interfaceDigest } };
	tuSpec.importedModuleActionKeys = { { "geometry", planA.value()[1].actionKey } };
	tuSpec.flags = { "-I" + ws.path( "include" ).string() };
	tuSpec.transitiveIncludeDigest = Sha256::hashString( "closure:scene" );
	auto tuPlan = planner.planThinLtoCompile( tuSpec );
	require( bool( tuPlan ), "planThinLtoCompile failed" );
	require( containsArg( tuPlan.value().argv, "-flto=thin" ) &&
				 containsArg( tuPlan.value().argv, "-fno-implicit-modules" ) &&
				 containsArg( tuPlan.value().argv, "-fno-implicit-module-maps" ) &&
				 !containsArg( tuPlan.value().argv, "-fmodules" ) &&
				 containsArg( tuPlan.value().argv, "-fmodule-file=" + geomHdr.string() + "=" +
													   ws.path( "pcm/geometry.pcm" ).string() ),
			 "ThinLTO compile argv missing consistent C++20 header-unit consumer flags" );

	ThinLtoLinkSpec linkSpec{};
	linkSpec.nodeId = "link:scene_bin";
	linkSpec.outputBinaryPath = ws.path( "bin/scene_bin" );
	linkSpec.objectPaths = { ws.path( "obj/scene.o" ) };
	linkSpec.objectDigests = { tuPlan.value().actionKey };
	linkSpec.ltoCacheDir = ws.path( "lto_cache" );
	auto linkPlan = planner.planThinLtoLink( linkSpec );
	require( bool( linkPlan ), "planThinLtoLink failed" );
	require( containsArg( linkPlan.value().argv, "-flto=thin" ) &&
				 containsArg( linkPlan.value().argv,
							  "-Wl,-cache_path_lto," + ws.path( "lto_cache" ).string() ),
			 "ThinLTO link argv missing -flto=thin or -Wl,-cache_path_lto,..." );

	// Early-cutoff proof: same-line comments & horizontal whitespace only (preserving line numbers for __LINE__)
	// -> identical interfaceDigest & actionKey!
	writeFileAtomicStrict( coreHdr, R"(#pragma once   // header guard doc comment
inline constexpr int    kCoreScale = 4;   // trailing comment
inline constexpr const char* kBanner = "// literal comment stays significant"; /* inline note */
inline int scaleValue(int x) {   /* inline comment */ return x * kCoreScale; }
)" );
	auto planCommentOnly = planner.planPcmGraph( specs );
	require( bool( planCommentOnly ), "planPcmGraph after comment edit failed" );
	require( planCommentOnly.value()[0].interfaceDigest == planA.value()[0].interfaceDigest &&
				 planCommentOnly.value()[0].actionKey == planA.value()[0].actionKey &&
				 planCommentOnly.value()[1].actionKey == planA.value()[1].actionKey,
			 "early-cutoff FAILED: same-line comment/whitespace edit invalidated PCM actionKey!" );

	// Line-structure preservation proof: inserting blank/comment lines shifts __LINE__ / std::source_location
	// and MUST invalidate interfaceDigest & actionKey!
	writeFileAtomicStrict( coreHdr, R"(
// Inserted line shifts __LINE__!
#pragma once
inline constexpr int kCoreScale = 4;
inline constexpr const char* kBanner = "// literal comment stays significant";
inline int scaleValue(int x) { return x * kCoreScale; }
)" );
	auto planLineShift = planner.planPcmGraph( specs );
	require( bool( planLineShift ), "planPcmGraph after line-shift edit failed" );
	require( planLineShift.value()[0].interfaceDigest != planA.value()[0].interfaceDigest &&
				 planLineShift.value()[0].actionKey != planA.value()[0].actionKey,
			 "line-shifting edit failed to invalidate interfaceDigest (__LINE__ semantics lost)!" );

	// Producer flag-change propagation proof: changing compilation flags on core_math MUST invalidate
	// downstream consumer geometry's PCM actionKey even with unchanged header text!
	{
		std::vector<PcmModuleSpec> specsFlagChanged = specs;
		specsFlagChanged[0].flags.push_back( "-DORRA_PRODUCER_FLAG=2" );
		auto planFlagChanged = planner.planPcmGraph( specsFlagChanged );
		require( bool( planFlagChanged ) && planFlagChanged.value().size() == 2u,
				 "planPcmGraph after producer flag edit failed" );
		require( planFlagChanged.value()[0].actionKey != planLineShift.value()[0].actionKey &&
					 planFlagChanged.value()[1].actionKey != planLineShift.value()[1].actionKey,
				 "producer compilation flag change failed to invalidate consumer PCM actionKey!" );
	}

	// Semantic interface change proof: changing string literal OR constant MUST invalidate actionKey!
	writeFileAtomicStrict( coreHdr, R"(#pragma once
inline constexpr int kCoreScale = 8;
inline constexpr const char* kBanner = "// literal comment stays significant";
inline int scaleValue(int x) { return x * kCoreScale; }
)" );
	auto planInterfaceEdit = planner.planPcmGraph( specs );
	require( bool( planInterfaceEdit ), "planPcmGraph after semantic edit failed" );
	require( planInterfaceEdit.value()[0].interfaceDigest != planA.value()[0].interfaceDigest &&
				 planInterfaceEdit.value()[0].actionKey != planA.value()[0].actionKey &&
				 planInterfaceEdit.value()[1].actionKey != planA.value()[1].actionKey,
			 "semantic interface edit failed to invalidate core_math & downstream geometry PCM actionKeys!" );

	// C++14 digit separator regression: 16'384 must NOT enter char-literal mode and eat quotes
	// around subsequent string literals containing apostrophes and "//" URLs!
	{
		const std::string sepV1 = R"(#pragma once
constexpr int kBufBytes = 16'384;
constexpr uint32_t kHexMask = 0xDEAD'BEEFu;
constexpr char8_t kTag = u8'x';
constexpr const char* kUrl = "can't reach http://orra.local/v1";
)";
		const std::string sepV1Commented = R"(#pragma once // comment with 1'000'000
constexpr int    kBufBytes = 16'384; // trailing
constexpr uint32_t kHexMask = 0xDEAD'BEEFu; /* inline 0x1'2 */
constexpr char8_t kTag = u8'x';
constexpr const char* kUrl = "can't reach http://orra.local/v1";
)";
		const std::string sepV2 = R"(#pragma once
constexpr int kBufBytes = 16'384;
constexpr uint32_t kHexMask = 0xDEAD'BEEFu;
constexpr char8_t kTag = u8'x';
constexpr const char* kUrl = "can't reach http://orra.local/v2";
)";
		const Digest256 dV1 = planner.computeInterfaceDigestFromText( sepV1 );
		const Digest256 dV1Commented = planner.computeInterfaceDigestFromText( sepV1Commented );
		const Digest256 dV2 = planner.computeInterfaceDigestFromText( sepV2 );
		require( dV1 == dV1Commented,
				 "C++14 digit-separator header comment/whitespace edit broke early-cutoff digest" );
		require( dV1 != dV2,
				 "C++14 digit separator 16'384 corrupted quote tracking and hid string URL change v1 vs v2!" );
	}

	// CLI flag-order permutation regression: -Ia -Ib vs -Ib -Ia and -DFOO -UFOO vs -UFOO -DFOO
	// must produce DISTINCT action keys across PCM, ThinLTO compile, and ThinLTO link!
	{
		PcmModuleSpec pcmOrderA = specs[0];
		PcmModuleSpec pcmOrderB = specs[0];
		pcmOrderA.flags = { "-I/opt/a", "-I/opt/b", "-DFOO=1", "-UFOO" };
		pcmOrderB.flags = { "-I/opt/b", "-I/opt/a", "-DFOO=1", "-UFOO" };
		PcmModuleSpec pcmOrderC = specs[0];
		pcmOrderC.flags = { "-I/opt/a", "-I/opt/b", "-UFOO", "-DFOO=1" };
		auto pA = planner.planPcmModule( pcmOrderA );
		auto pB = planner.planPcmModule( pcmOrderB );
		auto pC = planner.planPcmModule( pcmOrderC );
		require( bool( pA ) && bool( pB ) && bool( pC ), "flag-order PCM plan failed" );
		require( pA.value().actionKey != pB.value().actionKey,
				 "PCM actionKey collided across -Ia -Ib vs -Ib -Ia!" );
		require( pA.value().actionKey != pC.value().actionKey,
				 "PCM actionKey collided across -DFOO -UFOO vs -UFOO -DFOO!" );

		ThinLtoCompileSpec tuOrderA = tuSpec;
		ThinLtoCompileSpec tuOrderB = tuSpec;
		tuOrderA.flags = { "-I/opt/a", "-I/opt/b" };
		tuOrderB.flags = { "-I/opt/b", "-I/opt/a" };
		auto cA = planner.planThinLtoCompile( tuOrderA );
		auto cB = planner.planThinLtoCompile( tuOrderB );
		require( bool( cA ) && bool( cB ) && cA.value().actionKey != cB.value().actionKey,
				 "ThinLTO compile actionKey collided across swapped -I flag order!" );

		ThinLtoLinkSpec lnkOrderA = linkSpec;
		ThinLtoLinkSpec lnkOrderB = linkSpec;
		lnkOrderA.flags = { "-lalpha", "-lbeta" };
		lnkOrderB.flags = { "-lbeta", "-lalpha" };
		auto lA = planner.planThinLtoLink( lnkOrderA );
		auto lB = planner.planThinLtoLink( lnkOrderB );
		require( bool( lA ) && bool( lB ) && lA.value().actionKey != lB.value().actionKey,
				 "ThinLTO link actionKey collided across swapped linker library order!" );
	}

	// Cycle detection & max_pcm_transitive_depth cap enforcement proofs.
	std::vector<PcmModuleSpec> cyclic = specs;
	cyclic[0].depModuleNames = { "geometry" };
	auto cycRes = planner.planPcmGraph( cyclic );
	require( !cycRes && cycRes.error().status == DagStatus::CycleDetected,
			 "circular PCM graph was not rejected with CycleDetected" );

	OrraDagFrontierConfig shallowCfg = baseCfg;
	shallowCfg.maxPcmTransitiveDepth = 1u;
	ClangModuleAndThinLtoPlanner shallowPlanner;
	shallowPlanner.configure( shallowCfg );
	const std::filesystem::path topHdr = ws.path( "include/top.hpp" );
	writeFileAtomicStrict( topHdr, "#pragma once\ninline int topVal() { return 1; }\n" );
	std::vector<PcmModuleSpec> chain3 = specs;
	chain3.push_back( PcmModuleSpec{
		"top_mod", topHdr, {}, Sha256::hashString( "closure:top" ), ws.path( "pcm/top.pcm" ), true,
		{ "geometry" }, "clang-20-arm64-apple-darwin" } );
	auto depthFail = shallowPlanner.planPcmGraph( chain3 );
	require( !depthFail && depthFail.error().status == DagStatus::ConfigError,
			 "max_pcm_transitive_depth=1 should reject depth-2 module chain" );
	auto depthPass = planner.planPcmGraph( chain3 );
	require( bool( depthPass ) && depthPass.value().size() == 3u,
			 "upward max_pcm_transitive_depth=64 should accept depth-2 module chain" );

	std::cout << "  [PASS] Suite 2: Deterministic PCM/ThinLTO action keys, comment early-cutoff, "
				 "interface invalidation & cycle/depth guards verified.\n";
}

// ============================================================================
// Suite 3: REAL Live dlopen .dylib Zero-Restart Hot-Reload + Atomic Rollback +
//          Live JSON Config Swap + Live MTLBinaryArchive Delta & GPU PSO Swap
// ============================================================================
void testSuite3ZeroRestartLiveHotReload( const OrraDagFrontierConfig& baseCfg ) {
	std::cout << "[Suite 3] REAL Live dlopen .dylib Hot-Reload + Rollback + JSON Config + "
				 "MTLBinaryArchive Delta...\n";

	TempWorkspaceGuard ws( "hot_reload" );
	const std::filesystem::path cppSrc = ws.path( "hot_mod.cpp" );
	const std::filesystem::path dylibPath = ws.path( "libhot_mod.dylib" );

	auto compileDylib = [&]( uint32_t abiVersion, int32_t returnValue ) {
		std::ostringstream src;
		src << "#include <cstdint>\n"
			<< "extern \"C\" uint32_t orra_hot_reload_abi_version() { return " << abiVersion << "u; }\n"
			<< "extern \"C\" int32_t orra_hot_eval() { return " << returnValue << "; }\n";
		writeFileAtomicStrict( cppSrc, src.str() );
		const std::vector<std::string> argv = {
			"/usr/bin/xcrun", "clang++", "-std=c++20", "-O2", "-shared", "-fPIC",
			cppSrc.string(),  "-o",      dylibPath.string(),
		};
		auto proc = ProcessRunner::run( argv, ws.root, {}, 60000u );
		require( bool( proc ) && proc.value().exitCode == 0,
				 "failed compiling live hot-reload .dylib: " +
					 ( proc ? proc.value().stderrText : proc.error().format() ) );
	};

	ZeroRestartHotReloadManager mgr;
	mgr.configure( baseCfg, ws.root );

	using EvalFn = int32_t ( * )();

	// 3a. Compile & live-load v1 (returns 42).
	compileDylib( baseCfg.hotReloadExpectedAbiVersion, 42 );
	DylibReloadRequest req{};
	req.dylibPath = dylibPath;
	req.entrySymbolName = "orra_hot_eval";
	req.abiSymbolName = "orra_hot_reload_abi_version";

	auto tx1 = mgr.hotReloadDylib( req );
	require( bool( tx1 ), "hotReloadDylib(v1) failed: " + ( tx1 ? "" : tx1.error().format() ) );
	require( tx1.value().patchKind == kPatchDylibCode && tx1.value().generationId == 1u &&
				 !tx1.value().rollbackAvailable && !tx1.value().newDigest.isZero(),
			 "unexpected v1 HotReloadTransaction metadata" );
	EvalFn fn1 = mgr.activeDylibSymbolAs<EvalFn>();
	require( fn1 != nullptr && fn1() == 42, "v1 live dylib did not return 42" );

	// 3b. Compile v2 (returns 99) OVER THE SAME PATH -> APFS clonefile shadow defeats dyld caching!
	compileDylib( baseCfg.hotReloadExpectedAbiVersion, 99 );
	auto tx2 = mgr.hotReloadDylib( req );
	require( bool( tx2 ), "hotReloadDylib(v2) failed: " + ( tx2 ? "" : tx2.error().format() ) );
	require( tx2.value().generationId == 2u && tx2.value().rollbackAvailable &&
				 tx2.value().previousDigest == tx1.value().newDigest &&
				 tx2.value().newDigest != tx1.value().newDigest,
			 "unexpected v2 HotReloadTransaction metadata" );
	EvalFn fn2 = mgr.activeDylibSymbolAs<EvalFn>();
	require( fn2 != nullptr && fn2() == 99, "v2 live hot-swapped dylib did not return 99" );

	// 3c. Negative ABI control: compile v3 with incompatible ABI version -> must reject & keep v2=99 live!
	compileDylib( baseCfg.hotReloadExpectedAbiVersion + 77u, 1234 );
	auto txBadAbi = mgr.hotReloadDylib( req );
	require( !txBadAbi && txBadAbi.error().status == DagStatus::ValidationFailed,
			 "incompatible ABI dylib was not rejected" );
	EvalFn fnStillV2 = mgr.activeDylibSymbolAs<EvalFn>();
	require( fnStillV2 != nullptr && fnStillV2() == 99,
			 "live dylib state was disrupted after ABI-mismatch rejection" );

	// 3d. Instant atomic rollback -> returns 42 again with zero recompile!
	auto txRollback = mgr.rollbackDylib();
	require( bool( txRollback ),
			 "rollbackDylib failed: " + ( txRollback ? "" : txRollback.error().format() ) );
	require( txRollback.value().generationId == tx1.value().generationId &&
				 txRollback.value().newDigest == tx1.value().newDigest,
			 "rollback transaction did not restore v1 digest/generation" );
	EvalFn fnRestored = mgr.activeDylibSymbolAs<EvalFn>();
	require( fnRestored != nullptr && fnRestored() == 42,
			 "atomic rollback did not restore live v1 behavior (42)" );
	// Deferred dlclose reader-quiescence proof: rolled-back v2 stays resident until explicit collection.
	require( mgr.retiredDylibImageCount() == 1u,
			 "rollbackDylib must defer dlclose of retired image until reader quiescence" );
	require( fn2() == 99, "retired dylib handle must remain callable prior to collectRetiredImages()" );
	require( mgr.collectRetiredImages() == 1u && mgr.retiredDylibImageCount() == 0u,
			 "collectRetiredImages() did not reclaim retired dylib image cleanly" );

	// 3e. Live JSON Config Hot-Reload + Strict Invalid Rejection + Rollback.
	ConfigRegistry cfgReg;
	const std::string validJson1 = R"({
		"schema_version": 1, "enabled": true,
		"kqueue_max_watched_dirs": 4096, "kqueue_max_watched_files": 65536,
		"kqueue_event_batch_capacity": 512, "kqueue_debounce_ms": 15,
		"kqueue_default_poll_timeout_ms": 5, "enable_explicit_pcm_modules": true,
		"enable_thin_lto": true, "enable_early_cutoff_interface_hash": true,
		"pcm_cache_max_bytes": 2147483648, "thin_lto_cache_max_bytes": 4294967296,
		"max_pcm_transitive_depth": 64, "compiler_path": "/usr/bin/xcrun",
		"cxx_std": "c++20", "opt_flag": "-O3", "enable_hot_reload_dylib": true,
		"enable_hot_reload_metal_archive": true, "enable_hot_reload_json_config": true,
		"enable_apfs_clonefile_shadow": true, "hot_reload_rollback_history_depth": 16,
		"hot_reload_expected_abi_version": 1, "hot_reload_shadow_rel_dir": "Saved/OrraDag/hot_reload_shadow",
		"enable_remote_cas": true, "enable_remote_cas_lzfse": true,
		"enable_remote_cas_prefetch": true, "remote_cas_timeout_ms": 5000,
		"remote_cas_max_blob_bytes": 536870912, "remote_cas_max_concurrency": 16,
		"remote_cas_prefetch_batch_limit": 256, "remote_cas_min_compress_bytes": 256,
		"remote_cas_endpoint_relpath": "Saved/OrraDag/remote_cas",
		"bisect_max_latency_regression_pct": 5.0, "bisect_welch_alpha": 0.05,
		"bisect_min_samples": 5, "bisect_max_flip_regression": 0.02,
		"bisect_max_vram_regression_bytes": 16777216, "bisect_require_zero_canary_failures": true,
		"bisect_max_evaluations": 32
	})";
	std::string validJson2 = validJson1;
	const size_t debPos = validJson2.find( "\"kqueue_debounce_ms\": 15" );
	require( debPos != std::string::npos, "test fixture search failed" );
	validJson2.replace( debPos, std::strlen( "\"kqueue_debounce_ms\": 15" ), "\"kqueue_debounce_ms\": 29" );

	auto jTx1 = mgr.hotReloadJsonConfigText<OrraDagFrontierConfig>( cfgReg, "live_frontier", validJson1 );
	require( bool( jTx1 ) && jTx1.value().patchKind == kPatchJsonConfig &&
				 cfgReg.get<OrraDagFrontierConfig>( "live_frontier" ).kqueueDebounceMs == 15u,
			 "initial JSON config load failed" );

	auto jTx2 = mgr.hotReloadJsonConfigText<OrraDagFrontierConfig>( cfgReg, "live_frontier", validJson2 );
	require( bool( jTx2 ) && cfgReg.get<OrraDagFrontierConfig>( "live_frontier" ).kqueueDebounceMs == 29u,
			 "live JSON config swap to debounce=29 failed" );

	// Reject malformed JSON and schema-violating JSON cleanly while preserving live config=29!
	auto jBadSyntax =
		mgr.hotReloadJsonConfigText<OrraDagFrontierConfig>( cfgReg, "live_frontier", "{ malformed json" );
	require( !jBadSyntax && jBadSyntax.error().status == DagStatus::ConfigError,
			 "malformed JSON hot-reload was not rejected" );
	std::string badAlphaJson = validJson2;
	const size_t alphaPos = badAlphaJson.find( "\"bisect_welch_alpha\": 0.05" );
	require( alphaPos != std::string::npos, "test fixture alpha search failed" );
	badAlphaJson.replace( alphaPos, std::strlen( "\"bisect_welch_alpha\": 0.05" ),
						  "\"bisect_welch_alpha\": 0.99" );
	auto jBadSchema =
		mgr.hotReloadJsonConfigText<OrraDagFrontierConfig>( cfgReg, "live_frontier", badAlphaJson );
	require( !jBadSchema && jBadSchema.error().status == DagStatus::ConfigError,
			 "out-of-range JSON hot-reload was not rejected" );
	require( cfgReg.get<OrraDagFrontierConfig>( "live_frontier" ).kqueueDebounceMs == 29u,
			 "live JSON config was corrupted by rejected swap!" );
	auto activeSnap2 = mgr.activeJsonConfigSnapshot<OrraDagFrontierConfig>( "live_frontier" );
	require( activeSnap2 != nullptr && activeSnap2->kqueueDebounceMs == 29u,
			 "activeJsonConfigSnapshot did not retain current effective config (debounce=29)" );

	// Inject a conflicting programmatic override before rollback: rollback MUST restore the exact
	// retained prior effective config (debounce=15) and override state!
	cfgReg.setOverrideJson( "live_frontier", R"({"kqueue_debounce_ms": 77})" );
	auto jRollback = mgr.rollbackJsonConfig<OrraDagFrontierConfig>( cfgReg, "live_frontier" );
	require( bool( jRollback ) && cfgReg.get<OrraDagFrontierConfig>( "live_frontier" ).kqueueDebounceMs == 15u,
			 "JSON config rollback failed to restore exact prior effective config (debounce=15)" );
	auto activeSnap1 = mgr.activeJsonConfigSnapshot<OrraDagFrontierConfig>( "live_frontier" );
	require( activeSnap1 != nullptr && activeSnap1->kqueueDebounceMs == 15u &&
				 cfgReg.get<OrraDagFrontierConfig>( "live_frontier" ) == *activeSnap1,
			 "rolled-back JSON config disagreed with retained effective snapshot" );

	// 3f. Live MTLBinaryArchive Delta Patch Tracker (+ Live Apple Silicon Metal Compute PSO Swap).
	bool verifiedLiveMetalGpu = false;
	@autoreleasepool {
		id<MTLDevice> gpu = MTLCreateSystemDefaultDevice();
		if ( gpu != nil ) {
			MetalBinaryArchiveHotSwapper swapper;
			swapper.configure( gpu, &mgr, baseCfg );

			static constexpr const char* kMslV1 = R"(
#include <metal_stdlib>
using namespace metal;
kernel void hot_scale(device int* buf [[buffer(0)]], uint gid [[thread_position_in_grid]]) {
	buf[gid] = buf[gid] * 2;
}
kernel void hot_bias(device int* buf [[buffer(0)]], uint gid [[thread_position_in_grid]]) {
	buf[gid] = buf[gid] + 1;
}
)";
			static constexpr const char* kMslV2 = R"(
#include <metal_stdlib>
using namespace metal;
kernel void hot_scale(device int* buf [[buffer(0)]], uint gid [[thread_position_in_grid]]) {
	buf[gid] = buf[gid] * 3;
}
kernel void hot_bias(device int* buf [[buffer(0)]], uint gid [[thread_position_in_grid]]) {
	buf[gid] = buf[gid] + 1;
}
)";
			NSString* mslV1 = [NSString stringWithUTF8String:kMslV1];
			NSString* mslV2 = [NSString stringWithUTF8String:kMslV2];
			NSError* err = nil;
			id<MTLLibrary> libV1 = [gpu newLibraryWithSource:mslV1 options:nil error:&err];
			require( libV1 != nil, "failed compiling live Metal v1 shader library" );
			id<MTLLibrary> libV2 = [gpu newLibraryWithSource:mslV2 options:nil error:&err];
			require( libV2 != nil, "failed compiling live Metal v2 shader library" );

			const std::unordered_map<std::string, Digest256> digestsV1 = {
				{ "hot_scale", Sha256::hashString( "hot_scale_v1" ) },
				{ "hot_bias", Sha256::hashString( "hot_bias_v1" ) },
			};
			const std::unordered_map<std::string, Digest256> digestsV2 = {
				{ "hot_scale", Sha256::hashString( "hot_scale_v2" ) },
				{ "hot_bias", Sha256::hashString( "hot_bias_v1" ) },
			};

			ShaderArchiveDelta delta1{};
			auto mtlTx1 = swapper.hotSwapComputeLibrary(
				libV1, { "hot_scale", "hot_bias" }, digestsV1, ws.path( "shaders_v1.metallib.binarch" ),
				&delta1 );
			require( bool( mtlTx1 ) && mtlTx1.value().patchKind == kPatchMetalBinaryArchive &&
						 delta1.addedShaders.size() == 2u,
					 "MTLBinaryArchive v1 swap failed" );

			auto runKernel = [&]( id<MTLComputePipelineState> pso, int32_t inputVal ) -> int32_t {
				require( pso != nil, "active Metal PSO is nil" );
				id<MTLCommandQueue> q = [gpu newCommandQueue];
				require( q != nil, "newCommandQueue failed" );
				id<MTLBuffer> buf = [gpu newBufferWithLength:sizeof( int32_t )
													 options:MTLResourceStorageModeShared];
				require( buf != nil, "newBufferWithLength failed" );
				*static_cast<int32_t*>( buf.contents ) = inputVal;
				id<MTLCommandBuffer> cb = [q commandBuffer];
				id<MTLComputeCommandEncoder> enc = [cb computeCommandEncoder];
				[enc setComputePipelineState:pso];
				[enc setBuffer:buf offset:0 atIndex:0];
				[enc dispatchThreads:MTLSizeMake( 1, 1, 1 ) threadsPerThreadgroup:MTLSizeMake( 1, 1, 1 )];
				[enc endEncoding];
				[cb commit];
				[cb waitUntilCompleted];
				require( cb.status == MTLCommandBufferStatusCompleted, "Metal command buffer failed" );
				return *static_cast<int32_t*>( buf.contents );
			};

			require( runKernel( swapper.activePipeline( "hot_scale" ), 10 ) == 20,
					 "Metal v1 live PSO did not output 20" );

			ShaderArchiveDelta delta2{};
			auto mtlTx2 = swapper.hotSwapComputeLibrary(
				libV2, { "hot_scale", "hot_bias" }, digestsV2, ws.path( "shaders_v2.metallib.binarch" ),
				&delta2 );
			require( bool( mtlTx2 ) && delta2.modifiedShaders.size() == 1u &&
						 delta2.modifiedShaders[0] == "hot_scale" && delta2.unchangedShaders.size() == 1u &&
						 delta2.unchangedShaders[0] == "hot_bias",
					 "MTLBinaryArchive v2 delta tracking mismatch" );
			require( runKernel( swapper.activePipeline( "hot_scale" ), 10 ) == 30,
					 "Metal v2 hot-swapped PSO did not output 30" );

			auto mtlRb = swapper.rollback();
			require( bool( mtlRb ) && runKernel( swapper.activePipeline( "hot_scale" ), 10 ) == 20,
					 "Metal PSO rollback did not restore v1 output 20" );

			// Disabled MetalBinaryArchiveHotSwapper must gate BEFORE writing archives to disk!
			OrraDagFrontierConfig disabledMtlCfg = baseCfg;
			disabledMtlCfg.enableHotReloadMetalArchive = false;
			MetalBinaryArchiveHotSwapper disabledSwapper;
			disabledSwapper.configure( gpu, &mgr, disabledMtlCfg );
			const std::filesystem::path forbiddenArch = ws.path( "disabled_must_not_exist.metallib.binarch" );
			auto disTx = disabledSwapper.hotSwapComputeLibrary( libV1, { "hot_scale" }, digestsV1, forbiddenArch );
			std::error_code exEc;
			require( bool( disTx ) && disTx.value().generationId == 0u &&
						 !std::filesystem::exists( forbiddenArch, exEc ),
					 "disabled MetalBinaryArchiveHotSwapper unexpectedly wrote archive file to disk!" );

			verifiedLiveMetalGpu = true;
		} else {
			ShaderArchiveDelta d{};
			auto m1 = mgr.applyMetalArchiveDelta(
				{}, { { "kA", Sha256::hashString( "a1" ) }, { "kB", Sha256::hashString( "b1" ) } }, &d );
			require( bool( m1 ) && d.addedShaders.size() == 2u, "archive delta v1 failed" );
			auto m2 = mgr.applyMetalArchiveDelta(
				{}, { { "kA", Sha256::hashString( "a2" ) }, { "kB", Sha256::hashString( "b1" ) } }, &d );
			require( bool( m2 ) && d.modifiedShaders.size() == 1u && d.unchangedShaders.size() == 1u,
					 "archive delta v2 failed" );
		}
	}

	mgr.shutdown();
	std::cout << "  [PASS] Suite 3: Live dlopen .dylib v1(42)->v2(99)->ABI-reject->rollback(42), "
				 "JSON hot-reload/reject/rollback & MTLBinaryArchive delta"
			  << ( verifiedLiveMetalGpu ? " + live Metal GPU PSO swap" : "" ) << " verified.\n";
}

// ============================================================================
// Suite 4: Shared Remote CAS + LZFSE Wire Framing + Corruption Rejection +
//          Speculative Pre-Warm Proof
// ============================================================================
void testSuite4SharedRemoteCasAndPrewarm( const OrraDagFrontierConfig& baseCfg ) {
	std::cout << "[Suite 4] Shared Remote CAS + LZFSE Wire Framing + Speculative Pre-Warm + "
				 "Corruption Rejection...\n";

	TempWorkspaceGuard ws( "remote_cas" );
	auto sharedTransport = std::make_shared<SharedDirRemoteCasTransport>( ws.path( "shared_lan_cas" ) );

	ContentAddressedStore localCasA;
	localCasA.configure( ws.path( "client_a_cas" ), true );
	SharedRemoteCasClient clientA;
	clientA.configure( baseCfg, &localCasA, sharedTransport );

	// 4a. Client A uploads 32 compressible artifacts + 1 incompressible pseudo-random blob.
	std::vector<std::vector<uint8_t>> payloads;
	std::vector<Digest256> digests;
	payloads.reserve( 33u );
	digests.reserve( 33u );

	uint64_t totalRawBytes = 0u;
	for ( uint32_t i = 0u; i < 32u; ++i ) {
		std::vector<uint8_t> buf( 16384u + static_cast<size_t>( i ) * 512u );
		for ( size_t b = 0u; b < buf.size(); ++b ) {
			buf[b] = static_cast<uint8_t>( ( ( b / 32u ) + i * 7u ) & 0xFFu );
		}
		totalRawBytes += buf.size();
		auto up = clientA.uploadBytes( buf );
		require( bool( up ), "Client A uploadBytes failed: " + ( up ? "" : up.error().format() ) );
		digests.push_back( up.value() );
		payloads.push_back( std::move( buf ) );
	}

	// Add 1 incompressible deterministic high-entropy blob to verify zero-expansion raw fallback.
	{
		std::vector<uint8_t> randBuf( 8192u );
		uint64_t s = 0xDEADBEEFCAFE1234ull;
		for ( uint8_t& byte : randBuf ) {
			s ^= s << 13;
			s ^= s >> 7;
			s ^= s << 17;
			byte = static_cast<uint8_t>( s & 0xFFu );
		}
		totalRawBytes += randBuf.size();
		auto up = clientA.uploadBytes( randBuf );
		require( bool( up ), "Client A uploadBytes(random) failed" );
		digests.push_back( up.value() );
		payloads.push_back( std::move( randBuf ) );
	}

	const RemoteCasStats statsA1 = clientA.stats();
	require( statsA1.remoteUploads == 33u,
			 "expected 33 remote uploads, got " + std::to_string( statsA1.remoteUploads ) );
	require( statsA1.bytesUploaded < totalRawBytes / 2u,
			 "LZFSE wire framing did not achieve expected compression ratio" );

	// Re-uploading existing digests must deduplicate cleanly with 0 extra uploads!
	for ( const Digest256& d : digests ) {
		auto dup = clientA.uploadBlob( d );
		require( bool( dup ) && !dup.value(), "duplicate remote upload was not deduplicated" );
	}
	const RemoteCasStats statsA2 = clientA.stats();
	require( statsA2.remoteUploads == 33u && statsA2.dedupSavedBytes > statsA1.dedupSavedBytes,
			 "dedupSavedBytes did not reflect skipped duplicate uploads" );

	// 4b. Client B starts with a completely COLD local CAS -> speculative prefetch 16 deps + pull all 33!
	ContentAddressedStore localCasB;
	localCasB.configure( ws.path( "client_b_cas" ), true );
	SharedRemoteCasClient clientB;
	clientB.configure( baseCfg, &localCasB, sharedTransport );

	std::vector<Digest256> prefetchList( digests.begin(), digests.begin() + 16 );
	clientB.speculativePrefetchAsync( prefetchList );
	clientB.waitForPrefetch();

	const RemoteCasStats statsBPre = clientB.stats();
	require( statsBPre.prefetchedCount == 16u && statsBPre.remoteHits == 16u && statsBPre.remoteMisses == 0u,
			 "speculative pre-warmer count mismatch: prefetched=" +
				 std::to_string( statsBPre.prefetchedCount ) );

	// 4b2. Concurrent speculativePrefetchAsync submissions must serialize safely without std::terminate()!
	{
		ContentAddressedStore localCasConc;
		localCasConc.configure( ws.path( "client_conc_cas" ), true );
		SharedRemoteCasClient clientConc;
		clientConc.configure( baseCfg, &localCasConc, sharedTransport );
		std::vector<std::thread> callers;
		callers.reserve( 4u );
		for ( size_t t = 0u; t < 4u; ++t ) {
			callers.emplace_back( [&, t]() {
				const size_t beginIdx = t * 4u;
				std::vector<Digest256> slice( digests.begin() + static_cast<std::ptrdiff_t>( beginIdx ),
											  digests.begin() + static_cast<std::ptrdiff_t>( beginIdx + 4u ) );
				clientConc.speculativePrefetchAsync( std::move( slice ) );
			} );
		}
		for ( auto& th : callers )
			th.join();
		clientConc.waitForPrefetch();
		for ( size_t i = 0u; i < 16u; ++i ) {
			require( localCasConc.hasBlob( digests[i] ),
					 "concurrent speculativePrefetchAsync missed blob #" + std::to_string( i ) );
		}
	}

	for ( size_t i = 0u; i < digests.size(); ++i ) {
		auto got = clientB.fetchBytes( digests[i] );
		require( bool( got ), "Client B fetchBytes failed for blob #" + std::to_string( i ) );
		require( got.value() == payloads[i],
				 "Client B fetched payload byte mismatch for blob #" + std::to_string( i ) );
	}
	const RemoteCasStats statsBAll = clientB.stats();
	require( statsBAll.remoteHits == 33u && statsBAll.remoteMisses == 0u && statsBAll.corruptRejected == 0u,
			 "Client B did not achieve 100% remote CAS hit rate from cold local cache" );

	// 4c. Corruption rejection #1: flip 1 byte in stored remote frame -> caught & rejected!
	ContentAddressedStore localCasC;
	localCasC.configure( ws.path( "client_c_cas" ), true );
	SharedRemoteCasClient clientC;
	clientC.configure( baseCfg, &localCasC, sharedTransport );

	const std::filesystem::path framePath0 = sharedTransport->framePathFor( digests[0] );
	auto rawFrame0 = engine::build::detail::readFileBytes( framePath0 );
	require( bool( rawFrame0 ) && rawFrame0.value().size() > sizeof( RemoteCasWireHeader ) + 4u,
			 "failed reading remote frame 0 for corruption injection" );
	std::vector<uint8_t> tampered0 = rawFrame0.value();
	tampered0.back() ^= 0x5Au;
	(void)::chmod( framePath0.c_str(), 0644 );
	require( bool( engine::build::detail::atomicWriteBytes( framePath0, tampered0, 0444u ) ),
			 "failed writing bit-flipped remote frame 0" );

	auto corruptRes1 = clientC.fetchBytes( digests[0] );
	require( !corruptRes1 && corruptRes1.error().status == DagStatus::CasCorrupt,
			 "corrupted remote frame was not rejected with CasCorrupt" );
	require( !localCasC.hasBlob( digests[0] ), "corrupt remote blob polluted local CAS C!" );

	// 4d. Corruption rejection #2: forge valid CRC32 over tampered Raw payload to prove SHA-256 verification!
	const std::filesystem::path framePathRand = sharedTransport->framePathFor( digests[32] );
	auto rawFrameRand = engine::build::detail::readFileBytes( framePathRand );
	require( bool( rawFrameRand ) && rawFrameRand.value().size() > sizeof( RemoteCasWireHeader ) + 4u,
			 "failed reading random remote frame for SHA-256 tamper test" );
	std::vector<uint8_t> forged = rawFrameRand.value();
	forged[sizeof( RemoteCasWireHeader ) + 3u] ^= 0x01u;
	RemoteCasWireHeader hdr{};
	std::memcpy( &hdr, forged.data(), sizeof( hdr ) );
	require( hdr.codec == static_cast<uint32_t>( RemoteCasWireCodec::Raw ),
			 "incompressible random blob should fall back to zero-expansion Raw codec" );
	hdr.payloadCrc32 = engine::core::fastCrc32(
		std::span<const uint8_t>( forged.data() + sizeof( hdr ), forged.size() - sizeof( hdr ) ) );
	std::memcpy( forged.data(), &hdr, sizeof( hdr ) );
	(void)::chmod( framePathRand.c_str(), 0644 );
	require( bool( engine::build::detail::atomicWriteBytes( framePathRand, forged, 0444u ) ),
			 "failed writing CRC-forged remote frame" );

	auto corruptRes2 = clientC.fetchBytes( digests[32] );
	require( !corruptRes2 && corruptRes2.error().status == DagStatus::CasCorrupt,
			 "CRC-forged remote blob was not rejected by SHA-256 check!" );
	require( !localCasC.hasBlob( digests[32] ), "SHA-256-tampered blob polluted local CAS C!" );
	require( clientC.stats().corruptRejected == 2u,
			 "expected corruptRejected == 2, got " + std::to_string( clientC.stats().corruptRejected ) );

	// 4e. Bounded Remote CAS LZFSE decode: reject forged extreme expansion ratio before allocating!
	{
		std::vector<uint8_t> bombFrame( sizeof( RemoteCasWireHeader ) + 36u, 0x55u );
		const Digest256 bombDigest = Sha256::hashString( "forged_zip_bomb" );
		RemoteCasWireHeader bombHdr{};
		bombHdr.magic = frontier_detail::kRemoteCasFrameMagic;
		bombHdr.version = frontier_detail::kRemoteCasFrameVersion;
		bombHdr.codec = static_cast<uint32_t>( RemoteCasWireCodec::Lzfse );
		bombHdr.uncompressedBytes = 256ull * 1024ull * 1024ull;
		bombHdr.storedBytes = 36u;
		bombHdr.expectedSha256 = bombDigest.bytes;
		bombHdr.payloadCrc32 = engine::core::fastCrc32(
			std::span<const uint8_t>( bombFrame.data() + sizeof( RemoteCasWireHeader ), 36u ) );
		std::memcpy( bombFrame.data(), &bombHdr, sizeof( bombHdr ) );
		auto bombRes = frontier_detail::decodeRemoteCasWireFrame( bombFrame, bombDigest,
																  baseCfg.remoteCasMaxBlobBytes );
		require( !bombRes && bombRes.error().status == DagStatus::CasCorrupt,
				 "forged extreme LZFSE expansion ratio was not rejected before allocation" );
	}

	// 4f. Enforce remote_cas_max_blob_bytes cap from config.
	OrraDagFrontierConfig tinyBlobCfg = baseCfg;
	tinyBlobCfg.remoteCasMaxBlobBytes = 128u;
	SharedRemoteCasClient tinyClient;
	tinyClient.configure( tinyBlobCfg, &localCasA, sharedTransport );
	std::vector<uint8_t> bigPayload( 256u, 0xABu );
	auto tooBigRes = tinyClient.uploadBytes( bigPayload );
	require( !tooBigRes && tooBigRes.error().status == DagStatus::ConfigError,
			 "remote_cas_max_blob_bytes cap did not reject oversized blob" );

	// 4g. SharedDirRemoteCasTransport must honor timeoutMs deadline under contended flock -> ProcessTimeout!
	{
		const std::filesystem::path lockFile = ws.path( "shared_lan_cas/.orra_remote_cas.lock" );
		const int holdFd = ::open( lockFile.c_str(), O_CREAT | O_RDWR | O_CLOEXEC, 0644 );
		require( holdFd >= 0, "failed opening remote CAS lock file for timeout test" );
		require( ::flock( holdFd, LOCK_EX | LOCK_NB ) == 0,
				 "failed acquiring exclusive test lock on remote CAS lock file" );

		auto fetchTimeout = sharedTransport->fetchFrame( digests[1], 25u );
		require( !fetchTimeout && fetchTimeout.error().status == DagStatus::ProcessTimeout,
				 "SharedDirRemoteCasTransport::fetchFrame did not honor timeoutMs under contended lock" );
		const std::array<uint8_t, 8> probeFrame{};
		auto uploadTimeout =
			sharedTransport->uploadFrame( Sha256::hashString( "timeout_probe_blob" ), probeFrame, 25u );
		require( !uploadTimeout && uploadTimeout.error().status == DagStatus::ProcessTimeout,
				 "SharedDirRemoteCasTransport::uploadFrame did not honor timeoutMs under contended lock" );

		(void)::flock( holdFd, LOCK_UN );
		::close( holdFd );
	}

	std::cout << "  [PASS] Suite 4: LZFSE wire compression (" << totalRawBytes << " B -> "
			  << statsA1.bytesUploaded << " B), dedup, 16-blob async prefetch, 100% cold hit rate & "
				 "2/2 CRC+SHA256 corruption rejections verified.\n";
}

// ============================================================================
// Suite 5: Automated O(log N) OrraDag Bisect Regression Pinpointing Proof
// ============================================================================
void testSuite5AutomatedOrraDagBisect( const OrraDagFrontierConfig& baseCfg ) {
	std::cout << "[Suite 5] Automated O(log N) OrraDag Bisect across 64 revisions...\n";

	OrraDagBisectEngine bisect;
	bisect.configure( baseCfg );

	constexpr size_t kTotalCommits = 64u;
	constexpr size_t kPlantedBadIdx = 37u;
	std::vector<std::string> revisions;
	revisions.reserve( kTotalCommits );
	for ( size_t i = 0u; i < kTotalCommits; ++i ) {
		std::ostringstream oss;
		oss << "rev_" << std::setw( 2 ) << std::setfill( '0' ) << i;
		revisions.push_back( oss.str() );
	}

	auto makeSamples = []( double meanMs, size_t seedIdx ) -> std::vector<double> {
		static constexpr std::array<double, 8> kOffsets = { -0.14, 0.11, -0.08, 0.15,
															-0.05, 0.09, -0.12, 0.04 };
		std::vector<double> out;
		out.reserve( kOffsets.size() );
		for ( size_t s = 0u; s < kOffsets.size(); ++s ) {
			const double shift = kOffsets[( s + seedIdx ) % kOffsets.size()];
			out.push_back( meanMs + shift );
		}
		return out;
	};

	constexpr uint64_t kBaseVram = 256ull * 1024ull * 1024ull;
	constexpr int64_t kPlantedVramDelta = 32ll * 1024ll * 1024ll;

	// 5a. Planted latency (+24%) + VRAM (+32 MiB) + FLIP (+0.055) regression at exact revision #37!
	auto evalPlanted = [&]( size_t idx, const std::string& revId ) -> DagResult<BisectRevisionMetrics> {
		BisectRevisionMetrics m{};
		m.revisionId = revId;
		const bool isBad = ( idx >= kPlantedBadIdx );
		m.latencySamplesMs = makeSamples( isBad ? 12.40 : 10.00, idx );
		m.vramBytes = isBad ? ( kBaseVram + static_cast<uint64_t>( kPlantedVramDelta ) ) : kBaseVram;
		m.flipError = isBad ? 0.065 : 0.010;
		m.canaryFailures = 0u;
		m.oslValidationErrors = 0u;
		return dagOk<BisectRevisionMetrics>( std::move( m ) );
	};

	auto repRes = bisect.bisect( revisions, evalPlanted );
	require( bool( repRes ), "bisect(planted #37) failed: " + ( repRes ? "" : repRes.error().format() ) );
	const BisectReport& rep = repRes.value();
	require( rep.foundRegression, "bisect missed planted regression at #37" );
	require( rep.totalCommits == kTotalCommits, "wrong totalCommits" );
	require( rep.firstBadIndex == kPlantedBadIdx && rep.firstBadRevisionId == "rev_37",
			 "bisect pinpointed wrong revision: #" + std::to_string( rep.firstBadIndex ) + " (" +
				 rep.firstBadRevisionId + ")" );
	require( rep.evaluationsRun <= 7u,
			 "bisect exceeded O(log2 64) evaluation bound: ran " + std::to_string( rep.evaluationsRun ) );
	require( rep.pValue < 0.001, "expected strongly significant Welch p-value < 0.001, got " +
									 std::to_string( rep.pValue ) );
	require( std::abs( rep.flipDelta - 0.055 ) < 1e-6,
			 "wrong FLIP delta reported: " + std::to_string( rep.flipDelta ) );
	require( rep.vramDeltaBytes == kPlantedVramDelta,
			 "wrong VRAM delta reported: " + std::to_string( rep.vramDeltaBytes ) );
	require( rep.baselineMeanMs > 9.8 && rep.baselineMeanMs < 10.2 && rep.firstBadMeanMs > 12.2 &&
				 rep.firstBadMeanMs < 12.6,
			 "baseline/firstBad mean latency out of expected range" );

	// 5b. Zero false positives on 64 clean revisions!
	auto evalClean = [&]( size_t idx, const std::string& revId ) -> DagResult<BisectRevisionMetrics> {
		BisectRevisionMetrics m{};
		m.revisionId = revId;
		m.latencySamplesMs = makeSamples( 10.00 + ( ( idx % 3u ) == 0u ? 0.02 : -0.01 ), idx );
		m.vramBytes = kBaseVram + ( idx % 4u ) * 1024ull * 1024ull; // <= 3 MiB < 16 MiB gate
		m.flipError = 0.010 + ( ( idx % 2u ) == 0u ? 0.003 : 0.0 ); // <= 0.003 < 0.02 gate
		m.canaryFailures = 0u;
		m.oslValidationErrors = 0u;
		return dagOk<BisectRevisionMetrics>( std::move( m ) );
	};
	auto cleanRes = bisect.bisect( revisions, evalClean );
	require( bool( cleanRes ) && !cleanRes.value().foundRegression && cleanRes.value().evaluationsRun <= 7u,
			 "false positive detected on clean 64-revision timeline!" );

	// 5c. Independent single-gate isolation proofs (FLIP-only, VRAM-only, Canary/OSL-only).
	auto evalFlipOnly = [&]( size_t idx, const std::string& revId ) -> DagResult<BisectRevisionMetrics> {
		BisectRevisionMetrics m{};
		m.revisionId = revId;
		m.latencySamplesMs = makeSamples( 10.00, idx );
		m.vramBytes = kBaseVram;
		m.flipError = ( idx >= 19u ) ? 0.055 : 0.010;
		return dagOk<BisectRevisionMetrics>( std::move( m ) );
	};
	auto flipRes = bisect.bisect( revisions, evalFlipOnly );
	require( bool( flipRes ) && flipRes.value().foundRegression && flipRes.value().firstBadIndex == 19u &&
				 flipRes.value().evaluationsRun <= 7u,
			 "FLIP-only bisect failed to pinpoint revision #19" );

	auto evalVramOnly = [&]( size_t idx, const std::string& revId ) -> DagResult<BisectRevisionMetrics> {
		BisectRevisionMetrics m{};
		m.revisionId = revId;
		m.latencySamplesMs = makeSamples( 10.00, idx );
		m.vramBytes = ( idx >= 3u ) ? ( kBaseVram + 24ull * 1024ull * 1024ull ) : kBaseVram;
		m.flipError = 0.010;
		return dagOk<BisectRevisionMetrics>( std::move( m ) );
	};
	auto vramRes = bisect.bisect( revisions, evalVramOnly );
	require( bool( vramRes ) && vramRes.value().foundRegression && vramRes.value().firstBadIndex == 3u &&
				 vramRes.value().evaluationsRun <= 7u,
			 "VRAM-only bisect failed to pinpoint revision #3" );

	auto evalCanaryOnly = [&]( size_t idx, const std::string& revId ) -> DagResult<BisectRevisionMetrics> {
		BisectRevisionMetrics m{};
		m.revisionId = revId;
		m.latencySamplesMs = makeSamples( 10.00, idx );
		m.vramBytes = kBaseVram;
		m.flipError = 0.010;
		m.oslValidationErrors = ( idx >= 51u ) ? 1u : 0u;
		return dagOk<BisectRevisionMetrics>( std::move( m ) );
	};
	auto canaryRes = bisect.bisect( revisions, evalCanaryOnly );
	require( bool( canaryRes ) && canaryRes.value().foundRegression &&
				 canaryRes.value().firstBadIndex == 51u && canaryRes.value().evaluationsRun <= 7u,
			 "Canary/OSL-only bisect failed to pinpoint revision #51" );

	// 5d. Enforce bisect_max_evaluations cap from config.
	OrraDagFrontierConfig tightCap = baseCfg;
	tightCap.bisectMaxEvaluations = 3u;
	OrraDagBisectEngine tightBisect;
	tightBisect.configure( tightCap );
	auto capFail = tightBisect.bisect( revisions, evalPlanted );
	require( !capFail && capFail.error().status == DagStatus::ConfigError,
			 "bisect_max_evaluations=3 cap was not enforced" );

	// 5e. Reject non-finite (NaN / Inf) FLIP and latency measurements BEFORE gate evaluation (never PASS!).
	{
		auto evalNanFlip = [&]( size_t idx, const std::string& revId ) -> DagResult<BisectRevisionMetrics> {
			BisectRevisionMetrics m{};
			m.revisionId = revId;
			m.latencySamplesMs = makeSamples( 10.00, idx );
			m.vramBytes = kBaseVram;
			m.flipError = ( idx >= 10u ) ? std::numeric_limits<double>::quiet_NaN() : 0.010;
			return dagOk<BisectRevisionMetrics>( std::move( m ) );
		};
		auto nanFlipRes = bisect.bisect( revisions, evalNanFlip );
		require( !nanFlipRes && nanFlipRes.error().status == DagStatus::ValidationFailed,
				 "NaN FLIP measurement must fail with ValidationFailed (never produce PASS)!" );

		auto evalInfFlip = [&]( size_t idx, const std::string& revId ) -> DagResult<BisectRevisionMetrics> {
			BisectRevisionMetrics m{};
			m.revisionId = revId;
			m.latencySamplesMs = makeSamples( 10.00, idx );
			m.vramBytes = kBaseVram;
			m.flipError = ( idx >= 10u ) ? std::numeric_limits<double>::infinity() : 0.010;
			return dagOk<BisectRevisionMetrics>( std::move( m ) );
		};
		auto infFlipRes = bisect.bisect( revisions, evalInfFlip );
		require( !infFlipRes && infFlipRes.error().status == DagStatus::ValidationFailed,
				 "+Inf FLIP measurement must fail with ValidationFailed!" );

		auto evalNanLatency = [&]( size_t idx, const std::string& revId ) -> DagResult<BisectRevisionMetrics> {
			BisectRevisionMetrics m{};
			m.revisionId = revId;
			m.latencySamplesMs = makeSamples( 10.00, idx );
			if ( idx >= 10u )
				m.latencySamplesMs[2] = std::numeric_limits<double>::quiet_NaN();
			m.vramBytes = kBaseVram;
			m.flipError = 0.010;
			return dagOk<BisectRevisionMetrics>( std::move( m ) );
		};
		auto nanLatRes = bisect.bisect( revisions, evalNanLatency );
		require( !nanLatRes && nanLatRes.error().status == DagStatus::ValidationFailed,
				 "NaN latency sample must fail with ValidationFailed!" );
	}

	std::cout << std::fixed << std::setprecision( 5 )
			  << "  [PASS] Suite 5: Pinpointed rev_37 across 64 commits in " << rep.evaluationsRun
			  << " evals (p=" << rep.pValue << ", flipDelta=" << rep.flipDelta
			  << ", vramDelta=" << ( rep.vramDeltaBytes / ( 1024ll * 1024ll ) )
			  << " MiB), zero false positives & isolated FLIP/VRAM/Canary gates verified.\n";
}

} // namespace

int main() {
	try {
		@autoreleasepool {
			std::cout << "OrraDagDaemonHotReloadRemoteCasAndBisectTest running on "
					  << engine::build::detail::hostPlatformFingerprint() << "\n";

			const std::filesystem::path orraRoot = findOrraMetalRoot();
			testSuite0ConfigOverridesNegativeControlsAndDisabledPath( orraRoot );

			ConfigRegistry reg( orraRoot );
			auto cfgRes = OrraDagFrontierConfig::loadDefaultConfig( reg );
			require( bool( cfgRes ), "failed loading default config for Suites 1-5" );
			const OrraDagFrontierConfig baseCfg = *cfgRes.value();

			testSuite1KqueueResidentMerkleDaemon( baseCfg );
			testSuite2ClangModulesAndThinLtoPlanner( baseCfg );
			testSuite3ZeroRestartLiveHotReload( baseCfg );
			testSuite4SharedRemoteCasAndPrewarm( baseCfg );
			testSuite5AutomatedOrraDagBisect( baseCfg );

			std::cout << "ALL 6 OrraDagDaemonHotReloadRemoteCasAndBisectTest SUITES (0-5) PASSED!\n";
			return 0;
		}
	} catch ( const std::exception& ex ) {
		std::cerr << "[FATAL] " << ex.what() << "\n";
		return 1;
	}
}
