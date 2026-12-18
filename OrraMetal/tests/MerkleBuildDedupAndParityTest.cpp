// Comprehensive Pure C++20 Test Suite for Phase 0 Item 6:
//   - Mirrored Strict Config Loading, Partial Overrides & Negative Controls
//   - Immutable Binary Merkle Input Snapshot Integrity
//   - Mid-Build Edit Resilience (NEVER Rejects Build; Re-runs At Most 1 Affected Action)
//   - Cross-Build Single-Flight Action Deduplication via Kernel flock(LOCK_EX) (Zero Polling)
//   - Byte-Identical Serial (1T) vs Parallel (4T, Zero Compile Lock) Parity + posix_spawn Action
//   - Generic Multi-Target Application + Concatenated .metallib ShaderLib Recipe & Incremental Edits

#include "Engine/Build/MerkleBuildGraphAndDedup.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <mutex>
#include <sstream>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

#include <sys/stat.h>
#include <unistd.h>

using namespace engine::build::merkle;

namespace {

void require( bool condition, const std::string& message ) {
	if ( !condition ) {
		std::fprintf( stderr, "MerkleBuildDedupAndParityTest FAILED: %s\n", message.c_str() );
		std::exit( 1 );
	}
}

struct TempWorkspaceGuard {
	std::filesystem::path root{};

	explicit TempWorkspaceGuard( std::string_view tag ) {
		static std::atomic<uint64_t> counter{ 1u };
		const uint64_t id = counter.fetch_add( 1u, std::memory_order_relaxed );
		root = std::filesystem::temp_directory_path() /
			   ( "orra_merkle_build_test_" + std::string( tag ) + "_" +
				 std::to_string( static_cast<long long>( ::getpid() ) ) + "_" + std::to_string( id ) );
		std::error_code ec;
		std::filesystem::remove_all( root, ec );
		std::filesystem::create_directories( root, ec );
		require( !ec, "failed to create temp workspace: " + root.string() );
	}

	TempWorkspaceGuard( const TempWorkspaceGuard& ) = delete;
	TempWorkspaceGuard& operator=( const TempWorkspaceGuard& ) = delete;

	~TempWorkspaceGuard() {
		if ( !root.empty() ) {
			std::error_code ec;
			std::filesystem::remove_all( root, ec );
		}
	}
};

void writeTextFile( const std::filesystem::path& path, std::string_view text ) {
	std::error_code ec;
	if ( !path.parent_path().empty() ) {
		std::filesystem::create_directories( path.parent_path(), ec );
		require( !ec, "failed creating parent directory for " + path.string() );
	}
	const auto* ptr = reinterpret_cast<const uint8_t*>( text.data() );
	auto res = detail::atomicWriteFileFsync( path, std::span<const uint8_t>( ptr, text.size() ), 0644u );
	require( static_cast<bool>( res ),
			 "failed writing text file " + path.string() + ": " + ( res ? std::string{} : res.error().format() ) );
}

std::string readTextFile( const std::filesystem::path& path ) {
	auto res = detail::readRegularFileBytes( path, nullptr, true );
	require( static_cast<bool>( res ),
			 "failed reading text file " + path.string() + ": " + ( res ? std::string{} : res.error().format() ) );
	return std::string( reinterpret_cast<const char*>( res.value().data() ), res.value().size() );
}

// Deterministic pure-C++20 mock compiler/linker/shader transform runner that reads all pinned inputs
// in deterministic sorted order, verifies their content, and produces deterministic artifact bytes.
ActionRunnerFn makeDeterministicTransformRunner( std::string stageTag,
												 std::function<void( const ActionExecutionContext& )> hook = {} ) {
	return [tag = std::move( stageTag ),
			onRun = std::move( hook )]( const ActionExecutionContext& ctx ) -> MerkleBuildResult<ActionRunnerResult> {
		std::ostringstream payload;
		payload << "STAGE=" << tag << "\n";
		payload << "ACTION=" << ctx.actionId << "\n";
		payload << "KEY=" << ctx.actionKey.hex << "\n";
		payload << "INPUTS=" << ctx.pinnedInputs.size() << "\n";

		engine::persistence::frontier::Sha256 aggregate;
		for ( const auto& leaf : ctx.pinnedInputs ) {
			auto bytesRes = detail::readRegularFileBytes( leaf.diskPath, nullptr, true );
			if ( !bytesRes ) {
				return merkleErr<ActionRunnerResult>( std::move( bytesRes ).error() );
			}
			const Sha256Bytes diskHash = engine::persistence::frontier::Sha256::hash( bytesRes.value() );
			aggregate.update( leaf.logicalPath.data(), leaf.logicalPath.size() );
			aggregate.update( diskHash.data(), diskHash.size() );
			payload << "IN:" << leaf.logicalPath << ":" << bytesRes.value().size() << ":"
					<< sha256ToHex( diskHash ) << "\n";
			payload << "BODY_BEGIN:" << leaf.logicalPath << "\n";
			payload.write( reinterpret_cast<const char*>( bytesRes.value().data() ),
						   static_cast<std::streamsize>( bytesRes.value().size() ) );
			payload << "\nBODY_END:" << leaf.logicalPath << "\n";
		}

		// Invoke optional test hook after reading inputs (simulating mid-build source edits
		// arriving while an action is mid-execution, BEFORE returning / CAS publication).
		if ( onRun ) {
			onRun( ctx );
		}

		const Sha256Bytes aggDigest = aggregate.finalize();
		payload << "AGGREGATE_SHA256=" << sha256ToHex( aggDigest ) << "\n";
		const std::string outText = payload.str();

		for ( const auto& outRel : ctx.declaredOutputs ) {
			const std::filesystem::path dst = ctx.sandboxOutputPath( outRel );
			const auto* ptr = reinterpret_cast<const uint8_t*>( outText.data() );
			auto wr = detail::atomicWriteFileFsync( dst, std::span<const uint8_t>( ptr, outText.size() ), 0644u );
			if ( !wr ) {
				return merkleErr<ActionRunnerResult>( std::move( wr ).error() );
			}
		}

		ActionRunnerResult res{};
		res.exitCode = 0;
		return merkleOk<ActionRunnerResult>( std::move( res ) );
	};
}

// ============================================================================
// Test 0: Mirrored Strict Config Load + Partial Overrides + Negative Controls
//         + Binary Merkle Input Snapshot Determinism & Integrity
// ============================================================================

void test0StrictConfigAndMerkleSnapshot() {
	engine::core::ConfigRegistry registry;
	auto loaded = MerkleBuildGraphAndDedupConfig::loadDefaultConfig( registry );
	require( static_cast<bool>( loaded ),
			 "failed loading mirrored config Build/MerkleBuildGraphAndDedup: " +
				 ( loaded ? std::string{} : loaded.error().format() ) );

	const MerkleBuildGraphAndDedupConfig& defCfg = *loaded.value();
	require( defCfg.schemaVersion == 1u, "expected schema_version == 1" );
	require( defCfg.casRootDir == "Saved/Build/Cas", "unexpected default cas_root_dir" );
	require( defCfg.inflightDedupDir == "Saved/Build/InFlightDedup", "unexpected default inflight_dedup_dir" );
	require( defCfg.maxParallelActions == 8u, "unexpected default max_parallel_actions" );
	require( defCfg.verifyInputDigestsBeforePublish, "expected verify_input_digests_before_publish == true" );
	require( defCfg.allowMidBuildEditSingleRerun, "expected allow_mid_build_edit_single_rerun == true" );
	require( defCfg.maxActionRetriesOnInputChange == 2u, "unexpected default max_action_retries_on_input_change" );
	require( defCfg.strictByteIdenticalCasVerify, "expected strict_byte_identical_cas_verify == true" );
	require( defCfg.dedupWaitTimeoutMs == 60000u, "unexpected default dedup_wait_timeout_ms" );

	// Partial programmatic override preserves untouched fields and updates overridden fields.
	registry.setEngineOverrideJson(
		"Build/MerkleBuildGraphAndDedup",
		R"({"max_parallel_actions": 4, "max_action_retries_on_input_change": 3, "dedup_wait_timeout_ms": 15000})" );
	auto reloaded = MerkleBuildGraphAndDedupConfig::loadDefaultConfig( registry );
	require( static_cast<bool>( reloaded ), "partial override load failed" );
	require( reloaded.value()->maxParallelActions == 4u, "override max_parallel_actions not applied" );
	require( reloaded.value()->maxActionRetriesOnInputChange == 3u,
			 "override max_action_retries_on_input_change not applied" );
	require( reloaded.value()->dedupWaitTimeoutMs == 15000u, "override dedup_wait_timeout_ms not applied" );
	require( reloaded.value()->casRootDir == "Saved/Build/Cas", "untouched cas_root_dir changed on partial override" );
	require( reloaded.value()->strictByteIdenticalCasVerify,
			 "untouched strict_byte_identical_cas_verify changed on partial override" );

	// Negative control 1: Unknown/misspelled key rejected.
	{
		engine::core::ConfigRegistry negReg;
		negReg.setEngineOverrideJson( "Build/MerkleBuildGraphAndDedup", R"({"bogus_misspelled_key": true})" );
		auto res = MerkleBuildGraphAndDedupConfig::loadDefaultConfig( negReg );
		require( !res && res.error().code == engine::core::ConfigErrorCode::UnknownKey,
				 "expected UnknownKey for misspelled config key" );
	}

	// Negative control 2: Schema version mismatch rejected.
	{
		engine::core::ConfigRegistry negReg;
		negReg.setEngineOverrideJson( "Build/MerkleBuildGraphAndDedup", R"({"schema_version": 2})" );
		auto res = MerkleBuildGraphAndDedupConfig::loadDefaultConfig( negReg );
		require( !res && res.error().code == engine::core::ConfigErrorCode::SchemaVersionMismatch,
				 "expected SchemaVersionMismatch for schema_version=2" );
	}

	// Negative control 3: Out-of-range max_parallel_actions rejected.
	{
		engine::core::ConfigRegistry negReg;
		negReg.setEngineOverrideJson( "Build/MerkleBuildGraphAndDedup", R"({"max_parallel_actions": 0})" );
		auto res = MerkleBuildGraphAndDedupConfig::loadDefaultConfig( negReg );
		require( !res && res.error().code == engine::core::ConfigErrorCode::RangeViolation,
				 "expected RangeViolation for max_parallel_actions=0" );
	}

	// Negative control 4: Out-of-range dedup_wait_timeout_ms rejected.
	{
		engine::core::ConfigRegistry negReg;
		negReg.setEngineOverrideJson( "Build/MerkleBuildGraphAndDedup", R"({"dedup_wait_timeout_ms": 10})" );
		auto res = MerkleBuildGraphAndDedupConfig::loadDefaultConfig( negReg );
		require( !res && res.error().code == engine::core::ConfigErrorCode::RangeViolation,
				 "expected RangeViolation for dedup_wait_timeout_ms=10" );
	}

	// Negative control 5: Type mismatch rejected.
	{
		engine::core::ConfigRegistry negReg;
		negReg.setEngineOverrideJson( "Build/MerkleBuildGraphAndDedup",
									  R"({"strict_byte_identical_cas_verify": "yes"})" );
		auto res = MerkleBuildGraphAndDedupConfig::loadDefaultConfig( negReg );
		require( !res && res.error().code == engine::core::ConfigErrorCode::TypeMismatch,
				 "expected TypeMismatch for non-bool strict_byte_identical_cas_verify" );
	}

	// Negative control 6: Identical cas_root_dir and inflight_dedup_dir rejected.
	{
		engine::core::ConfigRegistry negReg;
		negReg.setEngineOverrideJson( "Build/MerkleBuildGraphAndDedup",
									  R"({"cas_root_dir": "Saved/Same", "inflight_dedup_dir": "Saved/Same"})" );
		auto res = MerkleBuildGraphAndDedupConfig::loadDefaultConfig( negReg );
		require( !res && res.error().code == engine::core::ConfigErrorCode::RangeViolation,
				 "expected RangeViolation when cas_root_dir == inflight_dedup_dir" );
	}

	// Negative control 7: Path traversal rejected.
	{
		engine::core::ConfigRegistry negReg;
		negReg.setEngineOverrideJson( "Build/MerkleBuildGraphAndDedup", R"({"cas_root_dir": "../escape/cas"})" );
		auto res = MerkleBuildGraphAndDedupConfig::loadDefaultConfig( negReg );
		require( !res && res.error().code == engine::core::ConfigErrorCode::RangeViolation,
				 "expected RangeViolation for '..' traversal in cas_root_dir" );
	}

	// Binary Merkle snapshot order-independence & tamper sensitivity.
	TempWorkspaceGuard ws( "test0_merkle" );
	writeTextFile( ws.root / "src/alpha.cpp", "int alpha() { return 1; }\n" );
	writeTextFile( ws.root / "src/beta.cpp", "int beta() { return 2; }\n" );
	writeTextFile( ws.root / "src/gamma.cpp", "int gamma() { return 3; }\n" );

	auto snapA = MerkleInputSnapshotBuilder::buildFromLogicalPaths(
		ws.root, { "src/gamma.cpp", "src/alpha.cpp", "src/beta.cpp" }, 1u );
	auto snapB = MerkleInputSnapshotBuilder::buildFromLogicalPaths(
		ws.root, { "src/beta.cpp", "src/alpha.cpp", "src/gamma.cpp" }, 4u );
	require( static_cast<bool>( snapA ) && static_cast<bool>( snapB ), "Merkle snapshot build failed" );
	require( snapA.value().rootHash == snapB.value().rootHash && snapA.value().rootHex == snapB.value().rootHex,
			 "Merkle snapshot root must be order-independent and thread-count-independent" );
	require( snapA.value().leafCount() == 3u, "expected 3 snapshot leaves" );
	require( MerkleInputSnapshotBuilder::verifySnapshotRoot( snapA.value() ),
			 "verifySnapshotRoot must succeed on valid snapshot" );

	// Tamper 1 bit of a leaf digest and verify root verification catches it.
	MerkleInputSnapshot tampered = snapA.value();
	tampered.leaves[1].sha256[0] ^= 0x01u;
	require( !MerkleInputSnapshotBuilder::verifySnapshotRoot( tampered ),
			 "verifySnapshotRoot must reject tampered leaf digest" );

	// Mutate 1 byte on disk and verify Merkle root changes.
	writeTextFile( ws.root / "src/beta.cpp", "int beta() { return 9; }\n" );
	auto snapC = MerkleInputSnapshotBuilder::buildFromLogicalPaths(
		ws.root, { "src/alpha.cpp", "src/beta.cpp", "src/gamma.cpp" }, 2u );
	require( static_cast<bool>( snapC ), "post-mutation snapshot build failed" );
	require( snapC.value().rootHash != snapA.value().rootHash,
			 "Merkle root must change when 1 input byte mutates" );

	std::printf( "[PASS] Test 0: Strict mirrored config + overrides + 7 negative controls + Merkle snapshot root\n" );
}

// ============================================================================
// Test 1: Mid-Build Edit Resilience (NEVER Rejects the Build!)
//   - Concurrent thread edits src/a.cpp while compile_a runs attempt 0
//   - Proves ZERO build-wide rejection, ONLY compile_a re-runs (at most 1 rerun),
//     stale CAS key is NEVER poisoned, and final linked binary reflects edited v2!
// ============================================================================

void test1MidBuildEditResilience() {
	TempWorkspaceGuard ws( "test1_mid_edit" );
	const std::filesystem::path srcRoot = ws.root / "workspace";
	const std::filesystem::path outRoot = ws.root / "out";
	const std::filesystem::path casRoot = ws.root / "cas";
	const std::filesystem::path dedupDir = ws.root / "dedup";

	writeTextFile( srcRoot / "src/a.cpp", "// VERSION_1_ORIGINAL\nint a() { return 101; }\n" );
	writeTextFile( srcRoot / "src/b.cpp", "// STABLE_B\nint b() { return 202; }\n" );
	writeTextFile( srcRoot / "src/c.cpp", "// STABLE_C\nint c() { return 303; }\n" );
	writeTextFile( srcRoot / "src/d.cpp", "// STABLE_D\nint d() { return 404; }\n" );

	std::mutex mutMtx;
	std::condition_variable mutCv;
	bool actionAStarted = false;
	bool mutationCompleted = false;

	std::thread mutator( [&]() {
		std::unique_lock<std::mutex> lock( mutMtx );
		mutCv.wait( lock, [&]() { return actionAStarted; } );
		lock.unlock();

		// Mutate ONLY src/a.cpp mid-build while compile_a is actively executing!
		writeTextFile( srcRoot / "src/a.cpp", "// VERSION_2_MID_BUILD_EDIT\nint a() { return 999; }\n" );

		lock.lock();
		mutationCompleted = true;
		mutCv.notify_all();
	} );

	auto makeCompileNode = [&]( std::string id, std::string srcRel, std::string objRel,
								std::function<void( const ActionExecutionContext& )> hook = {} ) {
		BuildActionSpec act{};
		act.actionId = std::move( id );
		act.kind = BuildActionKind::CxxCompile;
		act.toolDigest = "test.cxx.v1";
		act.envFingerprint = "test.env.v1";
		act.commandLine = { "mock-cxx", "-c", srcRel, "-o", objRel };
		act.declaredInputs = { srcRel };
		act.declaredOutputs = { objRel };
		act.customRunner = makeDeterministicTransformRunner( "COMPILE", std::move( hook ) );
		return act;
	};

	BuildGraphSpec graph{};
	graph.actions.push_back( makeCompileNode( "compile_a", "src/a.cpp", "obj/a.o", [&]( const ActionExecutionContext& ctx ) {
		if ( ctx.attemptIndex == 0u ) {
			std::unique_lock<std::mutex> lock( mutMtx );
			actionAStarted = true;
			mutCv.notify_all();
			mutCv.wait( lock, [&]() { return mutationCompleted; } );
		}
	} ) );
	graph.actions.push_back( makeCompileNode( "compile_b", "src/b.cpp", "obj/b.o" ) );
	graph.actions.push_back( makeCompileNode( "compile_c", "src/c.cpp", "obj/c.o" ) );
	graph.actions.push_back( makeCompileNode( "compile_d", "src/d.cpp", "obj/d.o" ) );

	BuildActionSpec linkAct{};
	linkAct.actionId = "link_app";
	linkAct.kind = BuildActionKind::ExecutableLink;
	linkAct.toolDigest = "test.link.v1";
	linkAct.envFingerprint = "test.env.v1";
	linkAct.commandLine = { "mock-link", "obj/a.o", "obj/b.o", "obj/c.o", "obj/d.o", "-o", "bin/app" };
	linkAct.declaredInputs = { "obj/a.o", "obj/b.o", "obj/c.o", "obj/d.o" };
	linkAct.declaredOutputs = { "bin/app" };
	linkAct.dependencies = { "compile_a", "compile_b", "compile_c", "compile_d" };
	linkAct.executableOutput = true;
	linkAct.customRunner = makeDeterministicTransformRunner( "LINK" );
	graph.actions.push_back( std::move( linkAct ) );

	MerkleBuildGraphAndDedupConfig cfg{};
	cfg.maxParallelActions = 4u;
	cfg.verifyInputDigestsBeforePublish = true;
	cfg.allowMidBuildEditSingleRerun = true;
	cfg.maxActionRetriesOnInputChange = 2u;
	cfg.strictByteIdenticalCasVerify = true;

	MerkleBuildExecutor executor( cfg );
	BuildExecutionRequest req{};
	req.workspaceRoot = srcRoot;
	req.outputRoot = outRoot;
	req.casRootOverride = casRoot;
	req.dedupDirOverride = dedupDir;

	auto buildRes = executor.execute( graph, req );
	{
		std::lock_guard<std::mutex> lock( mutMtx );
		actionAStarted = true;
		mutCv.notify_all();
	}
	mutator.join();

	require( static_cast<bool>( buildRes ),
			 "Test 1 build must NEVER reject on mid-build edit: " +
				 ( buildRes ? std::string{} : buildRes.error().format() ) );

	const BuildExecutionReport& report = buildRes.value();
	require( report.totalActions == 5u, "expected 5 actions in Test 1" );
	require( report.midBuildEditRerunCount == 1u,
			 "expected EXACTLY 1 mid-build edit rerun across entire DAG, got " +
				 std::to_string( report.midBuildEditRerunCount ) );

	const ActionExecutionOutcome* outA = report.findOutcome( "compile_a" );
	const ActionExecutionOutcome* outB = report.findOutcome( "compile_b" );
	const ActionExecutionOutcome* outC = report.findOutcome( "compile_c" );
	const ActionExecutionOutcome* outD = report.findOutcome( "compile_d" );
	const ActionExecutionOutcome* outLink = report.findOutcome( "link_app" );
	require( outA && outB && outC && outD && outLink, "missing expected action outcomes in Test 1" );

	require( outA->disposition == ActionCacheDisposition::ExecutedAfterMidBuildEditRerun,
			 "compile_a must report ExecutedAfterMidBuildEditRerun" );
	require( outA->inputChangedMidBuild, "compile_a must report inputChangedMidBuild == true" );
	require( outA->midBuildEditReruns == 1u, "compile_a must rerun at most once (1)" );
	require( outA->executionAttempts == 2u, "compile_a must have 2 attempts (1 aborted + 1 clean rerun)" );
	require( outA->changedInputPaths.size() == 1u && outA->changedInputPaths[0] == "src/a.cpp",
			 "compile_a changedInputPaths must report only src/a.cpp" );
	require( outA->initialActionKey != outA->finalActionKey,
			 "compile_a must publish under a new content-addressed key after re-pinning src/a.cpp" );

	// Verify ZERO unrelated actions re-ran!
	for ( const ActionExecutionOutcome* untouched : { outB, outC, outD, outLink } ) {
		require( untouched->midBuildEditReruns == 0u,
				 "untouched action " + untouched->actionId + " must NOT rerun on src/a.cpp edit" );
		require( untouched->executionAttempts == 1u,
				 "untouched action " + untouched->actionId + " must execute exactly once" );
		require( !untouched->inputChangedMidBuild,
				 "untouched action " + untouched->actionId + " must not report inputChangedMidBuild" );
	}

	// Verify stale CAS key was NEVER poisoned and new CAS key is verified valid!
	ContentAddressedActionStore casStore( casRoot );
	auto staleLookup = casStore.lookupVerified( outA->initialActionKey, true );
	require( !staleLookup && staleLookup.error().status == MerkleBuildStatus::CasMiss,
			 "stale initialActionKey must NEVER be poisoned in CAS" );
	auto freshLookup = casStore.lookupVerified( outA->finalActionKey, true );
	require( static_cast<bool>( freshLookup ), "re-pinned finalActionKey must exist and verify in CAS" );

	// Verify final linked executable reflects VERSION_2_MID_BUILD_EDIT and NOT VERSION_1_ORIGINAL!
	const std::string linkedContent = readTextFile( outRoot / "bin/app" );
	require( linkedContent.find( "VERSION_2_MID_BUILD_EDIT" ) != std::string::npos,
			 "linked output must contain updated VERSION_2_MID_BUILD_EDIT payload" );
	require( linkedContent.find( "VERSION_1_ORIGINAL" ) == std::string::npos,
			 "linked output must NOT contain stale VERSION_1_ORIGINAL payload" );

	// Negative sub-control: when allowMidBuildEditSingleRerun == false, mid-build edit fails loudly without CAS poison.
	{
		writeTextFile( srcRoot / "src/a.cpp", "// VERSION_3_PRE_EDIT\n" );
		MerkleBuildGraphAndDedupConfig strictNoRerunCfg = cfg;
		strictNoRerunCfg.allowMidBuildEditSingleRerun = false;
		const std::filesystem::path casNeg = ws.root / "cas_neg";
		const std::filesystem::path dedupNeg = ws.root / "dedup_neg";

		std::mutex negMtx;
		std::condition_variable negCv;
		bool negStarted = false;
		bool negDone = false;
		std::thread negMutator( [&]() {
			std::unique_lock<std::mutex> lk( negMtx );
			negCv.wait( lk, [&]() { return negStarted; } );
			lk.unlock();
			writeTextFile( srcRoot / "src/a.cpp", "// VERSION_4_MUTATED\n" );
			lk.lock();
			negDone = true;
			negCv.notify_all();
		} );

		BuildGraphSpec singleGraph{};
		singleGraph.actions.push_back(
			makeCompileNode( "compile_a_neg", "src/a.cpp", "obj/a.o", [&]( const ActionExecutionContext& ) {
				std::unique_lock<std::mutex> lk( negMtx );
				negStarted = true;
				negCv.notify_all();
				negCv.wait( lk, [&]() { return negDone; } );
			} ) );

		MerkleBuildExecutor negExec( strictNoRerunCfg );
		BuildExecutionRequest negReq{};
		negReq.workspaceRoot = srcRoot;
		negReq.outputRoot = ws.root / "out_neg";
		negReq.casRootOverride = casNeg;
		negReq.dedupDirOverride = dedupNeg;
		auto negRes = negExec.execute( singleGraph, negReq );
		{
			std::lock_guard<std::mutex> lk( negMtx );
			negStarted = true;
			negCv.notify_all();
		}
		negMutator.join();
		require( !negRes && negRes.error().status == MerkleBuildStatus::InputChangedMidBuild,
				 "expected InputChangedMidBuild when allowMidBuildEditSingleRerun == false" );
	}

	std::printf( "[PASS] Test 1: Mid-build edit resilience (0 build rejections, exactly 1 affected rerun, 0 CAS poison)\n" );
}

// ============================================================================
// Test 2: Cross-Build Single-Flight Action Deduplication via Kernel flock(LOCK_EX)
//   - Launches 2 concurrent builds targeting identical actions against a shared CAS + dedup dir
//   - Proves EVERY identical action executed EXACTLY ONCE (executed == 1, dedupWaitHit >= 1)
//   - Proves both builds receive byte-identical verified outputs + CAS tamper detection
// ============================================================================

void test2CrossBuildSingleFlightDeduplication() {
	TempWorkspaceGuard ws( "test2_dedup" );
	const std::filesystem::path srcRoot = ws.root / "workspace";
	const std::filesystem::path outA = ws.root / "out_A";
	const std::filesystem::path outB = ws.root / "out_B";
	const std::filesystem::path sharedCas = ws.root / "shared_cas";
	const std::filesystem::path sharedDedup = ws.root / "shared_dedup";

	// Part A: Deterministic kernel flock(LOCK_EX) contention proof on InFlightActionDeduplicator.
	{
		InFlightActionDeduplicator dedup( sharedDedup );
		BuildActionSpec dummySpec{};
		dummySpec.actionId = "flock_direct_probe";
		dummySpec.toolDigest = "probe.v1";
		dummySpec.commandLine = { "probe" };
		dummySpec.declaredOutputs = { "probe.out" };
		const BuildActionKey probeKey = computeBuildActionKey( dummySpec, {} );

		std::mutex m;
		std::condition_variable cv;
		bool leaderLocked = false;
		bool peerAcquired = false;
		bool peerWaited = false;
		uint64_t peerWaitedUs = 0u;
		uint64_t leaderReleaseUs = 0u;
		uint64_t peerWakeUs = 0u;

		std::thread peerThread( [&]() {
			{
				std::unique_lock<std::mutex> lk( m );
				cv.wait( lk, [&]() { return leaderLocked; } );
			}
			{
				auto lockRes = dedup.acquire( probeKey );
				peerWakeUs = detail::monotonicNowUs();
				require( static_cast<bool>( lockRes ), "peer flock acquire failed" );
				peerWaited = lockRes.value().waitedForPeer();
				peerWaitedUs = lockRes.value().waitedUs();
			}
			std::lock_guard<std::mutex> lk( m );
			peerAcquired = true;
			cv.notify_all();
		} );

		{
			auto leaderLock = dedup.acquire( probeKey );
			require( static_cast<bool>( leaderLock ), "leader flock acquire failed" );
			require( !leaderLock.value().waitedForPeer(), "leader must not have waited on uncontended lock" );
			{
				std::lock_guard<std::mutex> lk( m );
				leaderLocked = true;
				cv.notify_all();
			}
			std::this_thread::sleep_for( std::chrono::milliseconds( 35 ) );
			leaderReleaseUs = detail::monotonicNowUs();
		}

		peerThread.join();
		require( peerAcquired, "peer must acquire lock after leader release" );
		require( peerWaited, "peer must observe contended blocking flock(LOCK_EX) wait" );
		require( peerWaitedUs > 0u && peerWakeUs >= leaderReleaseUs,
				 "peer must wake only after leader releases flock(LOCK_EX)" );
	}

	// Part B: Full 2-build concurrent DAG execution sharing CAS + dedup dir.
	for ( int i = 0; i < 4; ++i ) {
		writeTextFile( srcRoot / ( "src/tu_" + std::to_string( i ) + ".cpp" ),
					   "int tu_" + std::to_string( i ) + "() { return " + std::to_string( ( i + 1 ) * 17 ) + "; }\n" );
	}

	std::array<std::atomic<uint32_t>, 5> execCounts{};
	for ( auto& c : execCounts ) {
		c.store( 0u, std::memory_order_relaxed );
	}

	auto makeBuildGraph = [&]() {
		BuildGraphSpec g{};
		std::vector<std::string> objs;
		std::vector<std::string> deps;
		for ( size_t i = 0u; i < 4u; ++i ) {
			const std::string id = "compile_" + std::to_string( i );
			const std::string src = "src/tu_" + std::to_string( i ) + ".cpp";
			const std::string obj = "obj/tu_" + std::to_string( i ) + ".o";
			BuildActionSpec act{};
			act.actionId = id;
			act.kind = BuildActionKind::CxxCompile;
			act.toolDigest = "dedup.cxx.v1";
			act.envFingerprint = "dedup.env.v1";
			act.commandLine = { "mock-cxx", "-c", src, "-o", obj };
			act.declaredInputs = { src };
			act.declaredOutputs = { obj };
			act.customRunner = makeDeterministicTransformRunner(
				"DEDUP_COMPILE", [&, i]( const ActionExecutionContext& ) {
					execCounts[i].fetch_add( 1u, std::memory_order_relaxed );
					// Hold single-flight leader briefly so concurrent build B deterministically parks on flock.
					std::this_thread::sleep_for( std::chrono::milliseconds( 45 ) );
				} );
			objs.push_back( obj );
			deps.push_back( id );
			g.actions.push_back( std::move( act ) );
		}

		BuildActionSpec link{};
		link.actionId = "link_shared_app";
		link.kind = BuildActionKind::ExecutableLink;
		link.toolDigest = "dedup.link.v1";
		link.envFingerprint = "dedup.env.v1";
		link.commandLine = { "mock-link", "obj/tu_0.o", "obj/tu_1.o", "obj/tu_2.o", "obj/tu_3.o", "-o",
							 "bin/shared_app" };
		link.declaredInputs = objs;
		link.declaredOutputs = { "bin/shared_app" };
		link.dependencies = deps;
		link.executableOutput = true;
		link.customRunner = makeDeterministicTransformRunner( "DEDUP_LINK", [&]( const ActionExecutionContext& ) {
			execCounts[4].fetch_add( 1u, std::memory_order_relaxed );
			std::this_thread::sleep_for( std::chrono::milliseconds( 45 ) );
		} );
		g.actions.push_back( std::move( link ) );
		return g;
	};

	MerkleBuildGraphAndDedupConfig cfg{};
	cfg.maxParallelActions = 4u;
	cfg.verifyInputDigestsBeforePublish = true;
	cfg.strictByteIdenticalCasVerify = true;
	cfg.dedupWaitTimeoutMs = 30000u;

	std::mutex startMtx;
	std::condition_variable startCv;
	uint32_t readyCount = 0u;

	auto waitStartBarrier = [&]() {
		std::unique_lock<std::mutex> lk( startMtx );
		if ( ++readyCount == 2u ) {
			startCv.notify_all();
		} else {
			startCv.wait( lk, [&]() { return readyCount >= 2u; } );
		}
	};

	MerkleBuildResult<BuildExecutionReport> resA =
		merkleErr<BuildExecutionReport>( MerkleBuildStatus::ActionExecutionFailed, {}, {}, "unrun" );
	MerkleBuildResult<BuildExecutionReport> resB =
		merkleErr<BuildExecutionReport>( MerkleBuildStatus::ActionExecutionFailed, {}, {}, "unrun" );

	std::thread threadA( [&]() {
		MerkleBuildExecutor execA( cfg );
		BuildGraphSpec gA = makeBuildGraph();
		BuildExecutionRequest reqA{};
		reqA.workspaceRoot = srcRoot;
		reqA.outputRoot = outA;
		reqA.casRootOverride = sharedCas;
		reqA.dedupDirOverride = sharedDedup;
		waitStartBarrier();
		resA = execA.execute( gA, reqA );
	} );

	std::thread threadB( [&]() {
		MerkleBuildExecutor execB( cfg );
		BuildGraphSpec gB = makeBuildGraph();
		BuildExecutionRequest reqB{};
		reqB.workspaceRoot = srcRoot;
		reqB.outputRoot = outB;
		reqB.casRootOverride = sharedCas;
		reqB.dedupDirOverride = sharedDedup;
		waitStartBarrier();
		resB = execB.execute( gB, reqB );
	} );

	threadA.join();
	threadB.join();

	require( static_cast<bool>( resA ),
			 "Build A failed: " + ( resA ? std::string{} : resA.error().format() ) );
	require( static_cast<bool>( resB ),
			 "Build B failed: " + ( resB ? std::string{} : resB.error().format() ) );

	// EVERY SINGLE identical action must have executed EXACTLY ONCE across BOTH concurrent builds!
	for ( size_t i = 0u; i < execCounts.size(); ++i ) {
		require( execCounts[i].load( std::memory_order_relaxed ) == 1u,
				 "action #" + std::to_string( i ) + " executed " +
					 std::to_string( execCounts[i].load( std::memory_order_relaxed ) ) + " times (expected 1)" );
	}

	const uint32_t combinedExecuted = resA.value().executedFreshCount + resB.value().executedFreshCount;
	const uint32_t combinedDedupHits = resA.value().dedupWaitHitCount + resB.value().dedupWaitHitCount;
	const uint32_t combinedCasHits = resA.value().casHitCount + resB.value().casHitCount;
	require( combinedExecuted == 5u,
			 "expected combined executedFreshCount == 5, got " + std::to_string( combinedExecuted ) );
	require( combinedDedupHits >= 1u,
			 "expected at least 1 cross-build DedupWaitHit on flock(LOCK_EX), got " +
				 std::to_string( combinedDedupHits ) );
	require( combinedDedupHits + combinedCasHits == 5u,
			 "expected combined dedup + cas hits == 5, got " +
				 std::to_string( combinedDedupHits + combinedCasHits ) );

	// Verify every output materialized into outA and outB is byte-for-byte identical.
	const std::vector<std::string> outputs = { "obj/tu_0.o", "obj/tu_1.o", "obj/tu_2.o", "obj/tu_3.o",
											   "bin/shared_app" };
	for ( const auto& rel : outputs ) {
		uint64_t bytesCompared = 0u;
		auto eq = detail::filesByteEqual( outA / rel, outB / rel, bytesCompared );
		require( static_cast<bool>( eq ) && eq.value() && bytesCompared > 0u,
				 "concurrent Build A and Build B outputs differ for " + rel );
	}

	// Verify strict CAS corruption detection catches 1-byte tampering on disk.
	{
		const ActionExecutionOutcome* linkOut = resA.value().findOutcome( "link_shared_app" );
		require( linkOut != nullptr, "missing link_shared_app outcome" );
		ContentAddressedActionStore casStore( sharedCas );
		const std::filesystem::path casPayload =
			linkOut->manifest.casEntryDir / "files" / "bin/shared_app";
		auto bytes = detail::readRegularFileBytes( casPayload, nullptr, true );
		require( static_cast<bool>( bytes ) && !bytes.value().empty(), "failed reading CAS payload for tamper test" );
		auto tampered = bytes.value();
		tampered[0] ^= 0xFFu;
		auto wr = detail::atomicWriteFileFsync( casPayload, tampered, 0755u );
		require( static_cast<bool>( wr ), "failed writing tampered CAS byte" );

		auto corruptCheck = casStore.lookupVerified( linkOut->finalActionKey, true );
		require( !corruptCheck && corruptCheck.error().status == MerkleBuildStatus::CasCorrupt,
				 "strict CAS lookup must detect 1-byte payload tampering and return CasCorrupt" );
	}

	std::printf( "[PASS] Test 2: Cross-build single-flight flock dedup (all 5 actions executed=1, dedupWaitHits=%u, "
				 "casHits=%u, byte-identical + tamper caught)\n",
				 combinedDedupHits, combinedCasHits );
}

// ============================================================================
// Test 3: Byte-Identical Serial (maxParallel=1) vs Parallel (maxParallel=4) Parity
//   - Multi-stage 11-node DAG (6 TUs -> 2 archives + 1 bundle -> merge -> final link)
//   - Deliberately staggered latencies so parallel completion order differs from serial
//   - Proves bit-for-bit identical output bytes & SHA-256 digests + posix_spawn action
// ============================================================================

void test3SerialVsParallelByteParity() {
	TempWorkspaceGuard ws( "test3_parity" );
	const std::filesystem::path srcRoot = ws.root / "workspace";

	for ( int i = 0; i < 6; ++i ) {
		std::ostringstream ss;
		ss << "// Deterministic source unit " << i << "\n";
		for ( int line = 0; line < 32; ++line ) {
			ss << "constexpr int kVal_" << i << "_" << line << " = " << ( ( i + 3 ) * ( line + 7 ) * 31 ) << ";\n";
		}
		writeTextFile( srcRoot / ( "src/unit_" + std::to_string( i ) + ".cpp" ), ss.str() );
	}
	writeTextFile( srcRoot / "assets/constants.dat", "ALPHA=1.0\nBETA=2.718281828\nGAMMA=3.1415926535\n" );

	// Deliberately reversed latencies so parallel workers finish higher-numbered units BEFORE unit 0.
	const std::array<uint32_t, 6> staggerMs = { 24u, 18u, 12u, 6u, 3u, 1u };

	BuildGraphSpec graph{};
	for ( size_t i = 0u; i < 6u; ++i ) {
		const std::string src = "src/unit_" + std::to_string( i ) + ".cpp";
		const std::string obj = "obj/unit_" + std::to_string( i ) + ".o";
		BuildActionSpec act{};
		act.actionId = "compile_" + std::to_string( i );
		act.kind = BuildActionKind::CxxCompile;
		act.toolDigest = "parity.cxx.v1";
		act.envFingerprint = "parity.env.v1";
		act.commandLine = { "mock-cxx", "-O3", "-c", src, "-o", obj };
		act.declaredInputs = { src };
		act.declaredOutputs = { obj };
		act.customRunner = makeDeterministicTransformRunner(
			"PARITY_COMPILE", [delay = staggerMs[i]]( const ActionExecutionContext& ) {
				std::this_thread::sleep_for( std::chrono::milliseconds( delay ) );
			} );
		graph.actions.push_back( std::move( act ) );
	}

	// Archive 0 (units 0..2) and Archive 1 (units 3..5).
	{
		BuildActionSpec ar0{};
		ar0.actionId = "archive_core";
		ar0.kind = BuildActionKind::StaticArchive;
		ar0.toolDigest = "parity.ar.v1";
		ar0.envFingerprint = "parity.env.v1";
		ar0.commandLine = { "mock-ar", "rcs", "lib/libcore.a", "obj/unit_0.o", "obj/unit_1.o", "obj/unit_2.o" };
		ar0.declaredInputs = { "obj/unit_0.o", "obj/unit_1.o", "obj/unit_2.o" };
		ar0.declaredOutputs = { "lib/libcore.a" };
		ar0.dependencies = { "compile_0", "compile_1", "compile_2" };
		ar0.customRunner = makeDeterministicTransformRunner( "PARITY_AR_CORE" );
		graph.actions.push_back( std::move( ar0 ) );

		BuildActionSpec ar1{};
		ar1.actionId = "archive_aux";
		ar1.kind = BuildActionKind::StaticArchive;
		ar1.toolDigest = "parity.ar.v1";
		ar1.envFingerprint = "parity.env.v1";
		ar1.commandLine = { "mock-ar", "rcs", "lib/libaux.a", "obj/unit_3.o", "obj/unit_4.o", "obj/unit_5.o" };
		ar1.declaredInputs = { "obj/unit_3.o", "obj/unit_4.o", "obj/unit_5.o" };
		ar1.declaredOutputs = { "lib/libaux.a" };
		ar1.dependencies = { "compile_3", "compile_4", "compile_5" };
		ar1.customRunner = makeDeterministicTransformRunner( "PARITY_AR_AUX" );
		graph.actions.push_back( std::move( ar1 ) );
	}

	// Data transform node reading external asset + unit_2 object.
	{
		BuildActionSpec bundle{};
		bundle.actionId = "transform_bundle";
		bundle.kind = BuildActionKind::CustomTransform;
		bundle.toolDigest = "parity.bundle.v1";
		bundle.envFingerprint = "parity.env.v1";
		bundle.commandLine = { "mock-bundle", "assets/constants.dat", "obj/unit_2.o", "-o", "pkg/bundle.bin" };
		bundle.declaredInputs = { "assets/constants.dat", "obj/unit_2.o" };
		bundle.declaredOutputs = { "pkg/bundle.bin" };
		bundle.dependencies = { "compile_2" };
		bundle.customRunner = makeDeterministicTransformRunner( "PARITY_BUNDLE" );
		graph.actions.push_back( std::move( bundle ) );
	}

	// Intermediate merge node combining both archives.
	{
		BuildActionSpec merge{};
		merge.actionId = "merge_libs";
		merge.kind = BuildActionKind::DynamicLibLink;
		merge.toolDigest = "parity.dylib.v1";
		merge.envFingerprint = "parity.env.v1";
		merge.commandLine = { "mock-dylib", "lib/libcore.a", "lib/libaux.a", "-o", "lib/libmerged.dylib" };
		merge.declaredInputs = { "lib/libcore.a", "lib/libaux.a" };
		merge.declaredOutputs = { "lib/libmerged.dylib" };
		merge.dependencies = { "archive_core", "archive_aux" };
		merge.executableOutput = true;
		merge.customRunner = makeDeterministicTransformRunner( "PARITY_DYLIB" );
		graph.actions.push_back( std::move( merge ) );
	}

	// Final executable link node depending on merged dylib + bundle.
	{
		BuildActionSpec link{};
		link.actionId = "link_final";
		link.kind = BuildActionKind::ExecutableLink;
		link.toolDigest = "parity.link.v1";
		link.envFingerprint = "parity.env.v1";
		link.commandLine = { "mock-link", "lib/libmerged.dylib", "pkg/bundle.bin", "-o", "bin/final_target" };
		link.declaredInputs = { "lib/libmerged.dylib", "pkg/bundle.bin" };
		link.declaredOutputs = { "bin/final_target" };
		link.dependencies = { "merge_libs", "transform_bundle" };
		link.executableOutput = true;
		link.customRunner = makeDeterministicTransformRunner( "PARITY_LINK_FINAL" );
		graph.actions.push_back( std::move( link ) );
	}

	MerkleBuildGraphAndDedupConfig cfg{};
	cfg.maxParallelActions = 4u;
	cfg.verifyInputDigestsBeforePublish = true;
	cfg.strictByteIdenticalCasVerify = true;
	MerkleBuildExecutor executor( cfg );

	auto parityRes = executor.verifySerialVsParallelParity(
		graph, srcRoot, ws.root / "serial_out", ws.root / "parallel_out", ws.root / "serial_cas",
		ws.root / "parallel_cas", ws.root / "serial_dedup", ws.root / "parallel_dedup", 4u );
	require( static_cast<bool>( parityRes ),
			 "verifySerialVsParallelParity failed: " +
				 ( parityRes ? std::string{} : parityRes.error().format() ) );

	const SerialParallelParityReport& parity = parityRes.value();
	require( parity.byteIdentical, "serial vs parallel mismatch: " + parity.firstMismatchDetail );
	require( parity.comparedOutputCount == 11u,
			 "expected 11 compared outputs, got " + std::to_string( parity.comparedOutputCount ) );
	require( parity.comparedTotalBytes > 0u, "expected non-zero compared total bytes" );
	require( parity.serialReport.effectiveParallelism == 1u, "serial run must use effectiveParallelism == 1" );
	require( parity.parallelReport.effectiveParallelism == 4u, "parallel run must use effectiveParallelism == 4" );
	require( parity.serialReport.executedFreshCount == 11u && parity.parallelReport.executedFreshCount == 11u,
			 "both serial and parallel runs must execute all 11 actions fresh against separate CAS roots" );
	for ( const auto& entry : parity.entries ) {
		require( entry.byteIdentical && entry.serialSha256 == entry.parallelSha256 &&
					 entry.serialSizeBytes == entry.parallelSizeBytes && entry.serialSizeBytes > 0u,
				 "parity entry failed for " + entry.logicalPath );
	}

	// Native posix_spawn action path verification (using standard /bin/cp without shell).
	{
		BuildGraphSpec spawnGraph{};
		BuildActionSpec cpAct{};
		cpAct.actionId = "posix_spawn_copy";
		cpAct.kind = BuildActionKind::CustomTransform;
		cpAct.toolDigest = "posix.bin.cp.v1";
		cpAct.envFingerprint = "posix.env.v1";
		cpAct.declaredInputs = { "assets/constants.dat" };
		cpAct.declaredOutputs = { "spawned/constants_copy.dat" };
		cpAct.commandLine = { "/bin/cp", "${IN:assets/constants.dat}", "${OUT:spawned/constants_copy.dat}" };
		spawnGraph.actions.push_back( std::move( cpAct ) );

		BuildExecutionRequest spawnReq{};
		spawnReq.workspaceRoot = srcRoot;
		spawnReq.outputRoot = ws.root / "spawn_out";
		spawnReq.casRootOverride = ws.root / "spawn_cas";
		spawnReq.dedupDirOverride = ws.root / "spawn_dedup";
		spawnReq.maxParallelOverride = 1u;

		auto run1 = executor.execute( spawnGraph, spawnReq );
		require( static_cast<bool>( run1 ),
				 "posix_spawn action failed: " + ( run1 ? std::string{} : run1.error().format() ) );
		require( run1.value().executedFreshCount == 1u, "expected fresh posix_spawn execution" );

		uint64_t bytesEq = 0u;
		auto same = detail::filesByteEqual( srcRoot / "assets/constants.dat",
											ws.root / "spawn_out/spawned/constants_copy.dat", bytesEq );
		require( static_cast<bool>( same ) && same.value() && bytesEq > 0u,
				 "posix_spawn output must match source byte-for-byte" );

		auto run2 = executor.execute( spawnGraph, spawnReq );
		require( static_cast<bool>( run2 ) && run2.value().casHitCount == 1u && run2.value().executedFreshCount == 0u,
				 "second posix_spawn build must be an immediate verified CAS hit" );
	}

	std::printf( "[PASS] Test 3: Serial (1T) vs Parallel (4T) byte-identical parity (%u outputs, %llu bytes, "
				 "+ posix_spawn verified)\n",
				 parity.comparedOutputCount, static_cast<unsigned long long>( parity.comparedTotalBytes ) );
}

// ============================================================================
// Test 4: Generic Application + Concatenated .metallib ShaderLib Recipe Graph
//   - Declarative ApplicationBuildRecipeSpec (4 TUs + 1 shader library + executable link)
//   - Proves 1-file C++ TU edit rebuilds ONLY 1 TU + link (0 shader rebuilds, 3 TU CAS hits)
//   - Proves 1-file .metal edit rebuilds ONLY shader pipeline (0 TU/link rebuilds)
//   - Proves shared header edit rebuilds ONLY dependent TUs + link
//   - Proves DAG cycle detection fails loudly with CycleDetected
// ============================================================================

void test4ApplicationAndShaderLibRecipeIncremental() {
	TempWorkspaceGuard ws( "test4_recipe" );
	const std::filesystem::path srcRoot = ws.root / "workspace";
	const std::filesystem::path outRoot = ws.root / "out";
	const std::filesystem::path casRoot = ws.root / "cas";
	const std::filesystem::path dedupDir = ws.root / "dedup";

	writeTextFile( srcRoot / "include/common_abi.h", "#pragma once\nconstexpr int kAbiVersion = 1;\n" );
	writeTextFile( srcRoot / "src/math_unit.cpp", "int mathFn() { return 11; }\n" );
	writeTextFile( srcRoot / "src/scene_unit.cpp", "#include \"common_abi.h\"\nint sceneFn() { return 22; }\n" );
	writeTextFile( srcRoot / "src/audio_unit.cpp", "int audioFn() { return 33; }\n" );
	writeTextFile( srcRoot / "src/platform_unit.mm", "#include \"common_abi.h\"\nint platFn() { return 44; }\n" );
	writeTextFile( srcRoot / "shaders/shared_types.h", "struct Uniforms { float exposure; };\n" );
	writeTextFile( srcRoot / "shaders/prelude.metal", "// PRELUDE_KERNEL_V1\ninline float sq(float x){return x*x;}\n" );
	writeTextFile( srcRoot / "shaders/surface.metal", "// SURFACE_KERNEL_V1\nkernel void shade() {}\n" );

	ApplicationBuildRecipeSpec recipe{};
	recipe.targetName = "demo_engine_app";
	recipe.buildOutputPrefix = "build";
	recipe.linkKind = LinkTargetKind::Executable;
	recipe.includeDirs = { "include", "shaders" };
	recipe.commonCxxFlags = { "-Wall", "-Wextra" };
	recipe.frameworks = { "Foundation", "Metal" };
	recipe.translationUnits = {
		TranslationUnitSpec{ "math_unit", "src/math_unit.cpp", {}, TranslationUnitLanguage::Cxx20, {}, {} },
		TranslationUnitSpec{ "scene_unit", "src/scene_unit.cpp", { "include/common_abi.h" },
							 TranslationUnitLanguage::Cxx20, {}, {} },
		TranslationUnitSpec{ "audio_unit", "src/audio_unit.cpp", {}, TranslationUnitLanguage::Cxx20, {}, {} },
		TranslationUnitSpec{ "platform_unit", "src/platform_unit.mm", { "include/common_abi.h" },
							 TranslationUnitLanguage::ObjCxx20, {}, {} },
	};
	recipe.shaderLibraries = {
		ShaderLibrarySpec{
			"core_shaders",
			{ "shaders/prelude.metal", "shaders/surface.metal" },
			{ "shaders/shared_types.h" },
			{},
			{},
			{},
			{ "-std=metal3.2", "-O2" },
			"/usr/bin/xcrun",
			"test.metal.v1",
		},
	};
	// Use deterministic pure-C++20 runners for compile/air/metallib/link while exercising
	// ApplicationBuildRecipeBuilder's built-in native pure-C++20 shader concatenator!
	recipe.cxxCompileRunner = makeDeterministicTransformRunner( "RECIPE_TU" );
	recipe.shaderAirRunner = makeDeterministicTransformRunner( "RECIPE_AIR" );
	recipe.shaderMetallibRunner = makeDeterministicTransformRunner( "RECIPE_METALLIB" );
	recipe.linkRunner = makeDeterministicTransformRunner( "RECIPE_LINK" );

	auto recipeRes = ApplicationBuildRecipeBuilder::buildGraph( recipe );
	require( static_cast<bool>( recipeRes ),
			 "ApplicationBuildRecipeBuilder::buildGraph failed: " +
				 ( recipeRes ? std::string{} : recipeRes.error().format() ) );

	const ApplicationBuildRecipeResult& built = recipeRes.value();
	require( built.tuActionIds.size() == 4u, "expected 4 TU actions" );
	require( built.shaderConcatActionIds.size() == 1u && built.shaderAirActionIds.size() == 1u &&
				 built.shaderMetallibActionIds.size() == 1u,
			 "expected 3 shader pipeline stages (concat -> air -> metallib)" );
	require( built.linkActionId == "link:demo_engine_app", "unexpected linkActionId" );
	require( built.outputBinaryRelPath == "build/bin/demo_engine_app", "unexpected outputBinaryRelPath" );
	require( built.outputMetallibRelPaths.size() == 1u &&
				 built.outputMetallibRelPaths[0] == "build/shaders/core_shaders.metallib",
			 "unexpected outputMetallibRelPath" );
	require( built.graph.actions.size() == 8u, "expected 8 total actions in recipe DAG" );

	MerkleBuildGraphAndDedupConfig cfg{};
	cfg.maxParallelActions = 4u;
	cfg.verifyInputDigestsBeforePublish = true;
	cfg.strictByteIdenticalCasVerify = true;
	MerkleBuildExecutor executor( cfg );

	BuildExecutionRequest req{};
	req.workspaceRoot = srcRoot;
	req.outputRoot = outRoot;
	req.casRootOverride = casRoot;
	req.dedupDirOverride = dedupDir;

	// Build #1: Cold build executes all 8 actions.
	auto coldRes = executor.execute( built.graph, req );
	require( static_cast<bool>( coldRes ),
			 "recipe cold build failed: " + ( coldRes ? std::string{} : coldRes.error().format() ) );
	require( coldRes.value().executedFreshCount == 8u && coldRes.value().casHitCount == 0u,
			 "cold build must execute all 8 actions fresh" );

	// Verify built-in deterministic shader concatenation preserved exact source ordering.
	const std::string concatText = readTextFile( outRoot / "build/shaders/core_shaders.concat.metal" );
	const size_t preludePos = concatText.find( "PRELUDE_KERNEL_V1" );
	const size_t surfacePos = concatText.find( "SURFACE_KERNEL_V1" );
	require( preludePos != std::string::npos && surfacePos != std::string::npos && preludePos < surfacePos,
			 "concatenated .metal must contain prelude before surface in declared order" );

	// Verify linked executable has executable permissions (0755).
	struct stat binSt{};
	require( ::lstat( ( outRoot / built.outputBinaryRelPath ).c_str(), &binSt ) == 0 &&
				 ( static_cast<uint32_t>( binSt.st_mode ) & 0111u ) != 0u,
			 "linked executable must have executable permission bits set" );

	// Build #2: Warm no-op build -> 100% CAS hits (0 executions!).
	auto warmRes = executor.execute( built.graph, req );
	require( static_cast<bool>( warmRes ), "warm no-op build failed" );
	require( warmRes.value().executedFreshCount == 0u && warmRes.value().casHitCount == 8u,
			 "warm no-op build must hit CAS for all 8 actions" );

	// Build #3: Incremental 1-file C++ TU edit (src/audio_unit.cpp) -> rebuilds ONLY 1 TU + link!
	writeTextFile( srcRoot / "src/audio_unit.cpp", "int audioFn() { return 777; } // AUDIO_EDITED_V2\n" );
	auto incTuRes = executor.execute( built.graph, req );
	require( static_cast<bool>( incTuRes ), "incremental 1-TU build failed" );
	require( incTuRes.value().executedFreshCount == 2u && incTuRes.value().casHitCount == 6u,
			 "1-file C++ edit must rebuild ONLY 1 TU + link (2 fresh, 6 CAS hits), got fresh=" +
				 std::to_string( incTuRes.value().executedFreshCount ) + " cas=" +
				 std::to_string( incTuRes.value().casHitCount ) );

	for ( const auto& out : incTuRes.value().outcomes ) {
		const bool expectedRebuilt = ( out.actionId == "tu:audio_unit" || out.actionId == "link:demo_engine_app" );
		if ( expectedRebuilt ) {
			require( out.disposition == ActionCacheDisposition::ExecutedFresh,
					 "expected " + out.actionId + " to rebuild fresh" );
		} else {
			require( out.disposition == ActionCacheDisposition::CasHitImmediate,
					 "expected untouched action " + out.actionId + " to hit CAS" );
		}
	}
	require( readTextFile( outRoot / built.outputBinaryRelPath ).find( "AUDIO_EDITED_V2" ) != std::string::npos,
			 "incrementally linked binary must contain AUDIO_EDITED_V2" );

	// Build #4: Incremental 1-file .metal shader edit -> rebuilds ONLY shader pipeline (0 C++ TUs, 0 links)!
	writeTextFile( srcRoot / "shaders/surface.metal", "// SURFACE_KERNEL_V2\nkernel void shade() {}\n" );
	auto incShaderRes = executor.execute( built.graph, req );
	require( static_cast<bool>( incShaderRes ), "incremental shader build failed" );
	require( incShaderRes.value().executedFreshCount == 3u && incShaderRes.value().casHitCount == 5u,
			 "1-file shader edit must rebuild ONLY 3 shader nodes (5 CAS hits)" );
	const ActionExecutionOutcome* incShaderLink = incShaderRes.value().findOutcome( "link:demo_engine_app" );
	require( incShaderLink != nullptr && incShaderLink->disposition == ActionCacheDisposition::CasHitImmediate,
			 "link target must remain a CAS hit when only .metal shaders change" );
	require( readTextFile( outRoot / "build/shaders/core_shaders.metallib" ).find( "SURFACE_KERNEL_V2" ) !=
				 std::string::npos,
			 "rebuilt .metallib must contain SURFACE_KERNEL_V2" );

	// Build #5: Shared header edit (include/common_abi.h) -> rebuilds ONLY dependent 2 TUs + link!
	writeTextFile( srcRoot / "include/common_abi.h", "#pragma once\nconstexpr int kAbiVersion = 2;\n" );
	auto incHdrRes = executor.execute( built.graph, req );
	require( static_cast<bool>( incHdrRes ), "incremental header build failed" );
	require( incHdrRes.value().executedFreshCount == 3u && incHdrRes.value().casHitCount == 5u,
			 "shared header edit must rebuild ONLY scene_unit + platform_unit + link (3 fresh, 5 CAS hits)" );
	const ActionExecutionOutcome* incHdrMath = incHdrRes.value().findOutcome( "tu:math_unit" );
	const ActionExecutionOutcome* incHdrAudio = incHdrRes.value().findOutcome( "tu:audio_unit" );
	require( incHdrMath != nullptr && incHdrAudio != nullptr &&
				 incHdrMath->disposition == ActionCacheDisposition::CasHitImmediate &&
				 incHdrAudio->disposition == ActionCacheDisposition::CasHitImmediate,
			 "non-dependent TUs must remain CAS hits on header edit" );

	// Negative DAG check: Cycle detection rejects cyclic graphs cleanly.
	{
		BuildGraphSpec cyclic{};
		BuildActionSpec a{};
		a.actionId = "node_a";
		a.declaredOutputs = { "a.out" };
		a.dependencies = { "node_b" };
		BuildActionSpec b{};
		b.actionId = "node_b";
		b.declaredOutputs = { "b.out" };
		b.dependencies = { "node_a" };
		cyclic.actions.push_back( std::move( a ) );
		cyclic.actions.push_back( std::move( b ) );

		auto topoRes = executor.validateAndSortGraph( cyclic );
		require( !topoRes && topoRes.error().status == MerkleBuildStatus::CycleDetected,
				 "expected CycleDetected for cyclic build graph" );
	}

	std::printf( "[PASS] Test 4: Generic Application + ShaderLib recipe graph (8-node cold, 0-exec warm, "
				 "1-TU edit=2 exec, 1-shader edit=3 exec, header edit=3 exec, cycle rejected)\n" );
}

} // namespace

int main() {
	test0StrictConfigAndMerkleSnapshot();
	test1MidBuildEditResilience();
	test2CrossBuildSingleFlightDeduplication();
	test3SerialVsParallelByteParity();
	test4ApplicationAndShaderLibRecipeIncremental();
	std::printf( "ALL MerkleBuildDedupAndParityTest CHECKS PASSED!\n" );
	return 0;
}
