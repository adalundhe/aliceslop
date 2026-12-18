// Comprehensive Live Apple M5 Max Verification & Head-to-Head UE 5.9 Benchmark
// for OrraMetal's Native C++20 Incremental Build, Shader, Cook, Bake, Version & A/B DAG Engine.

#import <Foundation/Foundation.h>
#import <Metal/Metal.h>

#include "Engine/Build/OrraDag.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <sys/stat.h>
#include <thread>
#include <unistd.h>
#include <vector>

namespace {

using namespace engine::build;

void require( bool cond, const std::string& msg ) {
	if ( !cond )
		throw std::runtime_error( "OrraDagPipelineBenchTest FAILED: " + msg );
}

std::filesystem::path findRepoRoot() {
	std::error_code ec;
	std::filesystem::path cur = std::filesystem::current_path( ec );
	for ( int depth = 0; depth < 6; ++depth ) {
		if ( std::filesystem::is_directory( cur / "OrraMetal" / "Engine" / "Config", ec ) )
			return cur;
		if ( !cur.has_parent_path() || cur.parent_path() == cur )
			break;
		cur = cur.parent_path();
	}
	throw std::runtime_error( "Unable to locate OrraMetal repo root from current working directory" );
}

struct TempWorkspaceGuard {
	std::filesystem::path root{};

	explicit TempWorkspaceGuard( std::string_view tag ) {
		std::error_code ec;
		root = std::filesystem::temp_directory_path( ec ) /
			   ( "orra_dag_test_" + std::string( tag ) + "_" + std::to_string( ::getpid() ) + "_" +
				 std::to_string( detail::nextTempSeq() ) );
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

void writeFileStrict( const std::filesystem::path& p, std::string_view text ) {
	auto res = detail::atomicWriteText( p, text );
	require( bool( res ),
			 "atomicWriteText failed for " + p.string() + ": " + ( res ? "" : res.error().format() ) );
}

OrraDagConfig makeIsolatedConfig( const std::filesystem::path& wsRoot ) {
	OrraDagConfig cfg{};
	cfg.casRootRelPath = ( wsRoot / "cas" ).string();
	cfg.indexRootRelPath = ( wsRoot / "index" ).string();
	cfg.volumesRootRelPath = ( wsRoot / "volumes" ).string();
	cfg.versionsRootRelPath = ( wsRoot / "versions" ).string();
	cfg.abWorkRootRelPath = ( wsRoot / "ab" ).string();
	cfg.jobLockRelPath = ( wsRoot / "test_job.lock" ).string();
	cfg.maxParallelJobs = 18u;
	cfg.maxHashThreads = 18u;
	cfg.enableEarlyCutoff = true;
	cfg.enableApfsClonefile = true;
	cfg.enableTwoPhaseFlock = true;
	return cfg;
}

// ============================================================================
// Suite 1: Mirrored Config Schema, Negative Override Rejections, Depfile & SHA256 Oracles
// ============================================================================
void testConfigAndCorePrimitives( const std::filesystem::path& repoRoot ) {
	std::cout << "[Suite 1] Strict mirrored config, negative overrides, SHA-256 oracle, depfile & DAG "
				 "validation...\n";

	// 1a. Independent FIPS 180-4 SHA-256 test vector oracle: SHA-256("abc").
	const Digest256 abcDigest = Sha256::hashString( "abc" );
	const std::string expectedAbc = "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad";
	require( abcDigest.toHex() == expectedAbc, "SHA-256('abc') mismatch: got " + abcDigest.toHex() );
	const auto parsedDigest = Digest256::fromHex( expectedAbc );
	require( parsedDigest.has_value() && *parsedDigest == abcDigest, "Digest256::fromHex round-trip failed" );
	require( !Digest256::fromHex( "not_a_digest" ).has_value(), "Digest256::fromHex accepted invalid hex" );

	// 1b. Load real mirrored OrraMetal/Engine/Config/Build/orra_dag_config.json via ConfigRegistry.
	engine::core::ConfigRegistry reg( repoRoot / "OrraMetal" );
	auto loaded = OrraDagConfig::loadDefaultConfig( reg );
	require( bool( loaded ),
			 "Failed to load mirrored orra_dag_config.json: " + ( loaded ? "" : loaded.error().format() ) );
	const OrraDagConfig& cfg = *loaded.value();
	require( cfg.schemaVersion == 1u, "schema_version must be 1" );
	require( cfg.maxParallelJobs == 18u, "max_parallel_jobs expected 18" );
	require( cfg.maxHashThreads == 18u, "max_hash_threads expected 18" );
	require( cfg.enableEarlyCutoff && cfg.enableApfsClonefile && cfg.enableTwoPhaseFlock,
			 "core acceleration flags must default enabled" );
	require( cfg.defaultCxxStd == "c++20", "default_cxx_std must be c++20" );

	// 1c. Valid partial override via ConfigRegistry hot-reload.
	reg.setEngineOverrideJson( "Build/OrraDag", R"({"max_parallel_jobs": 12, "ab_measured_trials": 8})" );
	auto rel = reg.reloadIfModified( "Engine/Build/OrraDag" );
	require( bool( rel ) && rel.value() == engine::core::ReloadStatus::Reloaded,
			 "valid partial override reload failed" );
	const OrraDagConfig& overridden = reg.get<OrraDagConfig>( "Engine/Build/OrraDag" );
	require( overridden.maxParallelJobs == 12u && overridden.abMeasuredTrials == 8u &&
				 overridden.maxHashThreads == 18u,
			 "partial override did not merge cleanly" );

	// 1d. Negative invalid overrides must fail loudly with typed ConfigErrorCode & preserve prior valid config.
	auto expectOverrideFail = [&]( std::string_view patch, engine::core::ConfigErrorCode expectedCode,
								   const char* label ) {
		reg.setEngineOverrideJson( "Build/OrraDag", std::string( patch ) );
		auto r = reg.reloadIfModified( "Engine/Build/OrraDag" );
		require( !r, std::string( "invalid override unexpectedly succeeded: " ) + label );
		require( r.error().code == expectedCode,
				 std::string( "wrong ConfigErrorCode for " ) + label + ": " + r.error().format() );
		require( reg.get<OrraDagConfig>( "Engine/Build/OrraDag" ).maxParallelJobs == 12u,
				 "prior valid config was corrupted after rejected override" );
	};
	expectOverrideFail( R"({"unknown_dag_knob": 42})", engine::core::ConfigErrorCode::UnknownKey,
						"unknown key" );
	expectOverrideFail( R"({"max_cas_gib": 0.0})", engine::core::ConfigErrorCode::RangeViolation,
						"zero cas budget" );
	expectOverrideFail( R"({"default_cxx_std": "c++98"})", engine::core::ConfigErrorCode::RangeViolation,
						"invalid cxx std" );
	expectOverrideFail( R"({"cas_root_relpath": "../escape"})", engine::core::ConfigErrorCode::RangeViolation,
						"path traversal" );
	expectOverrideFail( R"({"cas_root_relpath": "/tmp/escape"})", engine::core::ConfigErrorCode::RangeViolation,
						"absolute config relpath" );
	expectOverrideFail( R"({"default_metal_fp32_mode": "accurate"})",
						engine::core::ConfigErrorCode::RangeViolation, "invalid metal fp32 mode 'accurate'" );
	reg.setEngineOverrideJson( "Build/OrraDag", R"({"default_metal_fp32_mode": "precise"})" );
	auto relPrecise = reg.reloadIfModified( "Engine/Build/OrraDag" );
	require( bool( relPrecise ) && relPrecise.value() == engine::core::ReloadStatus::Reloaded &&
				 reg.get<OrraDagConfig>( "Engine/Build/OrraDag" ).defaultMetalFp32Mode == "precise",
			 "valid metal fp32 mode 'precise' must be accepted" );

	// 1e. Depfile parser edge cases (continuations, escaped spaces, $$, multiple targets, dedup).
	const std::string depSample = "build/foo.o build/foo.d: src/foo.cpp \\\n"
								  "  include/my\\ header.hpp include/common.hpp \\\r\n"
								  "  include/price$$tag.h include/common.hpp\n";
	auto parsedDep = DepfileParser::parseText( depSample );
	require( bool( parsedDep ), "DepfileParser failed on valid fixture" );
	require( parsedDep.value().primaryTarget == "build/foo.o", "wrong depfile primary target" );
	require( parsedDep.value().dependencies.size() == 4u, "depfile dedup/parse count mismatch" );
	require( parsedDep.value().dependencies[1] == "include/my header.hpp",
			 "escaped space failed: " + parsedDep.value().dependencies[1] );
	require( parsedDep.value().dependencies[3] == "include/price$tag.h",
			 "escaped $$ failed: " + parsedDep.value().dependencies[3] );

	// Keep -MP targets out of the input graph, including escaped names.
	auto mp = DepfileParser::parseText( depSample +
		"include/my\\ header.hpp:\ninclude/common.hpp:\r\ninclude/price$$tag.h:\n" );
	require( bool( mp ) && mp.value().primaryTarget == parsedDep.value().primaryTarget &&
			 mp.value().dependencies == parsedDep.value().dependencies, "Clang -MP emitted spurious prerequisites" );
	auto more = DepfileParser::parseText(
		"# stamp: 1\nout.o: a\\:b.h a\\#b.h \\\r\n include/$$one.h # generated\r\n"
		"a\\:b.h:\r\na\\#b.h:\ninclude/$$one.h:\r\nother.o: b.cpp include/../b.cpp\n" );
	require( bool( more ) && more.value().primaryTarget == "out.o" &&
			 more.value().dependencies == std::vector<std::string>{ "a:b.h", "a#b.h", "include/$one.h", "b.cpp" },
			 "multi-rule dependency order, escaping or deduplication" );
	require( !DepfileParser::parseText( "out.o: a.cpp\nmissing delimiter\n" ) &&
			 !DepfileParser::parseText( "out.o: a.cpp\n: bad.h\n" ) &&
			 !DepfileParser::parseText( "# comment only\n" ), "invalid dependency rule silently omitted" );

	// 1f. Cycle detection & missing dependency typed errors.
	TempWorkspaceGuard ws( "cycle" );
	OrraDagEngine dag;
	require( bool( dag.initialize( ws.root, makeIsolatedConfig( ws.root ) ) ), "dag init failed" );
	DagNodeSpec a{};
	a.id = "A";
	a.deps = { "B" };
	DagNodeSpec b{};
	b.id = "B";
	b.deps = { "A" };
	require( bool( dag.addNode( a ) ), "add A failed" );
	require( bool( dag.addNode( b ) ), "add B failed" );
	auto cycPlan = dag.plan();
	require( !cycPlan && cycPlan.error().status == DagStatus::CycleDetected,
			 "cycle was not rejected with CycleDetected" );

	dag.clearGraph();
	DagNodeSpec orphan{};
	orphan.id = "Orphan";
	orphan.deps = { "NonExistent" };
	require( bool( dag.addNode( orphan ) ), "add orphan failed" );
	auto missPlan = dag.plan();
	require( !missPlan && missPlan.error().status == DagStatus::NodeNotFound,
			 "missing dep was not rejected with NodeNotFound" );

	// 1g. Full in-process validation of ALL real OrraMetal/Engine/Config/** JSONs + PresetLibrary!
	{
		OrraDagEngine realDag;
		require( bool( realDag.initialize( repoRoot, makeIsolatedConfig( ws.root / "real_val" ) ) ),
				 "realDag init failed" );
		auto schemaDigest = realDag.validateConfigsAndPresetsInProcess( true );
		require( bool( schemaDigest ) && !schemaDigest.value().isZero(),
				 "real Engine/Config + PresetLibrary validation failed: " +
					 ( schemaDigest ? "" : schemaDigest.error().format() ) );
	}

	std::cout << "  PASS (SHA-256 oracle, mirrored config + 4 negative overrides, depfile, cycle/missing-node, "
				 "real Engine/Config+Presets)\n";
}

// ============================================================================
// Suite 2: 18-Core getattrlistbulk(2) + Hardware SHA-256 Real OrraMetal Repo Scan
// ============================================================================
void testFastApfsRepoScan( const std::filesystem::path& repoRoot ) {
	std::cout << "[Suite 2] 18-core getattrlistbulk(2) + hardware SHA-256 real OrraMetal repo scan...\n";
	TempWorkspaceGuard ws( "scan" );

	OrraDagConfig cfg = makeIsolatedConfig( ws.root );
	OrraDagEngine dagCold;
	require( bool( dagCold.initialize( repoRoot, cfg ) ), "dagCold init failed" );

	auto coldRes = dagCold.scanRepository( "OrraMetal" );
	require( bool( coldRes ), "cold scanRepository failed: " + ( coldRes ? "" : coldRes.error().format() ) );
	const auto& coldStats = coldRes.value().second;
	require( coldStats.filesScanned >= 100u,
			 "expected >= 100 files in OrraMetal, got " + std::to_string( coldStats.filesScanned ) );
	require( coldStats.sha256HashedFiles == coldStats.filesScanned,
			 "cold scan must hash all discovered files" );
	require( !coldStats.treeMerkleDigest.isZero(), "tree merkle digest must be non-zero" );

	// Fresh engine instance loading persisted stat_cache.bin from disk -> warm no-op scan < 10 ms!
	OrraDagEngine dagWarm;
	require( bool( dagWarm.initialize( repoRoot, cfg ) ), "dagWarm init failed" );
	double bestWarmMs = 1e9;
	ScanStats warmStats{};
	for ( int i = 0; i < 3; ++i ) {
		auto warmRes = dagWarm.scanRepository( "OrraMetal" );
		require( bool( warmRes ), "warm scanRepository failed" );
		warmStats = warmRes.value().second;
		bestWarmMs = std::min( bestWarmMs, warmStats.elapsedMs );
	}
	require( warmStats.filesScanned == coldStats.filesScanned, "warm file count mismatch" );
	require( warmStats.statCacheHits == warmStats.filesScanned, "warm scan must hit stat-cache 100%" );
	require( warmStats.sha256HashedFiles == 0u, "warm scan must hash 0 files" );
	require( warmStats.treeMerkleDigest == coldStats.treeMerkleDigest, "warm merkle digest mismatch" );
	require( bestWarmMs < 10.0,
			 "warm stat-cache scan exceeded 10 ms target: " + std::to_string( bestWarmMs ) + " ms" );

	// Verify single-file edit detection in an isolated scratch tree.
	TempWorkspaceGuard treeWs( "tree_delta" );
	for ( int i = 0; i < 20; ++i )
		writeFileStrict( treeWs.path( "src/file_" + std::to_string( i ) + ".hpp" ),
						 "#pragma once\nconstexpr int kVal" + std::to_string( i ) + " = " +
							 std::to_string( i ) + ";\n" );
	OrraDagEngine treeDag;
	require( bool( treeDag.initialize( treeWs.root, makeIsolatedConfig( treeWs.root ) ) ),
			 "treeDag init failed" );
	auto t1 = treeDag.scanRepository( "src" );
	require( bool( t1 ) && t1.value().second.sha256HashedFiles == 20u, "initial 20-file scan failed" );

	writeFileStrict( treeWs.path( "src/file_7.hpp" ), "#pragma once\nconstexpr int kVal7 = 999;\n" );
	auto t2 = treeDag.scanRepository( "src" );
	require( bool( t2 ), "delta scan failed" );
	require( t2.value().second.sha256HashedFiles == 1u && t2.value().second.statCacheHits == 19u,
			 "expected exactly 1 re-hashed file and 19 stat hits" );
	require( t2.value().second.treeMerkleDigest != t1.value().second.treeMerkleDigest,
			 "merkle digest must change after file edit" );

	std::cout << std::fixed << std::setprecision( 2 ) << "  PASS (OrraMetal: " << coldStats.filesScanned
			  << " files, cold=" << coldStats.elapsedMs << " ms, warm_stat_cache=" << bestWarmMs
			  << " ms, 1-file delta=1/20 hashed)\n";
}

// ============================================================================
// Suite 3: Real C++20 Compile + `-MMD` Depfile + APFS clonefile CAS + Buck2 Early Cutoff
// ============================================================================
void testCxxCompileClonefileAndEarlyCutoff() {
	std::cout << "[Suite 3] Real C++20 compile, -MMD depfile, APFS clonefile CAS & Buck2 early cutoff...\n";
	TempWorkspaceGuard ws( "cxx_cutoff" );

	const auto headerPath = ws.path( "src/math_api.hpp" );
	const auto implPath = ws.path( "src/math_impl.cpp" );
	const auto mainPath = ws.path( "src/main_test.cpp" );
	const auto mathObj = ws.path( "out/math.o" );
	const auto mathDep = ws.path( "out/math.d" );
	const auto mainObj = ws.path( "out/main.o" );
	const auto mainDep = ws.path( "out/main.d" );
	const auto appBin = ws.path( "out/app_test" );

	writeFileStrict( headerPath, "#pragma once\n"
								 "inline constexpr int kScaleFactor = 7;\n"
								 "int computeKernel( int x );\n" );
	writeFileStrict( implPath, "#include \"math_api.hpp\"\n"
							   "int computeKernel( int x ) { return x * kScaleFactor; }\n" );
	writeFileStrict( mainPath, "#include \"math_api.hpp\"\n"
							   "#include <cstdio>\n"
							   "int main() {\n"
							   "    const int v = computeKernel( 7 );\n"
							   "    std::printf( \"RESULT=%d\\n\", v );\n"
							   "    return ( v == 7 * kScaleFactor ) ? 0 : 1;\n"
							   "}\n" );

	OrraDagEngine dag;
	require( bool( dag.initialize( ws.root, makeIsolatedConfig( ws.root ) ) ), "dag init failed" );

	auto buildGraph = [&]() {
		dag.clearGraph();
		const auto baseClang = dag.clangxxBaseArgv();
		const std::string incFlag = "-I" + ws.path( "src" ).string();

		DagNodeSpec nMath{};
		nMath.id = "compile:math";
		nMath.kind = NodeKind::CxxCompile;
		nMath.inputFiles = { implPath }; // Intentionally omit math_api.hpp -> discovered via -MMD!
		nMath.outputFiles = { mathObj };
		nMath.depfilePath = mathDep;
		nMath.requiresGpuOrCompileLock = true;
		nMath.toolFingerprint = "clang++20-O3";
		nMath.argv = baseClang;
		nMath.argv.insert( nMath.argv.end(),
						   { "-std=c++20", "-O3", "-Wall", "-Wextra", "-Werror", incFlag, "-MMD", "-MF",
							 mathDep.string(), "-c", implPath.string(), "-o", mathObj.string() } );

		DagNodeSpec nMain{};
		nMain.id = "compile:main";
		nMain.kind = NodeKind::CxxCompile;
		nMain.inputFiles = { mainPath };
		nMain.outputFiles = { mainObj };
		nMain.depfilePath = mainDep;
		nMain.requiresGpuOrCompileLock = true;
		nMain.toolFingerprint = "clang++20-O3";
		nMain.argv = baseClang;
		nMain.argv.insert( nMain.argv.end(),
						   { "-std=c++20", "-O3", "-Wall", "-Wextra", "-Werror", incFlag, "-MMD", "-MF",
							 mainDep.string(), "-c", mainPath.string(), "-o", mainObj.string() } );

		DagNodeSpec nLink{};
		nLink.id = "link:app";
		nLink.kind = NodeKind::Link;
		nLink.deps = { "compile:math", "compile:main" };
		nLink.outputFiles = { appBin };
		nLink.requiresGpuOrCompileLock = true;
		nLink.toolFingerprint = "clang++20-link";
		nLink.argv = baseClang;
		nLink.argv.insert( nLink.argv.end(), { mathObj.string(), mainObj.string(), "-o", appBin.string() } );

		DagNodeSpec nTest{};
		nTest.id = "test:app";
		nTest.kind = NodeKind::Test;
		nTest.deps = { "link:app" };
		nTest.requiresGpuOrCompileLock = false;
		nTest.toolFingerprint = "test-exec-v1";
		nTest.argv = { appBin.string() };

		require( bool( dag.addNode( std::move( nMath ) ) ), "add compile:math failed" );
		require( bool( dag.addNode( std::move( nMain ) ) ), "add compile:main failed" );
		require( bool( dag.addNode( std::move( nLink ) ) ), "add link:app failed" );
		require( bool( dag.addNode( std::move( nTest ) ) ), "add test:app failed" );
	};

	buildGraph();

	// Pass 1: Cold build executes all 4 nodes and acquires Phase 2 lock.
	auto p1 = dag.execute();
	require( bool( p1 ), "Pass 1 cold build failed: " + ( p1 ? "" : p1.error().format() ) );
	require( p1.value().executedNodes == 4u && p1.value().casHits == 0u, "Pass 1 must execute all 4 nodes" );
	require( p1.value().lockAcquired, "Pass 1 cold build must acquire Phase 2 lock" );
	const auto origAppDigest = Sha256::hashFile( appBin );
	require( bool( origAppDigest ), "failed to hash compiled app binary" );

	// Pass 2: Delete ALL workspace build outputs -> lock-free APFS clonefile CAS restore!
	std::error_code ec;
	std::filesystem::remove( mathObj, ec );
	std::filesystem::remove( mainObj, ec );
	std::filesystem::remove( appBin, ec );
	const uint64_t tRestore0 = detail::monotonicNowNs();
	auto p2 = dag.execute();
	const double restoreTotalMs = static_cast<double>( detail::monotonicNowNs() - tRestore0 ) * 1e-6;
	require( bool( p2 ), "Pass 2 CAS restore failed: " + ( p2 ? "" : p2.error().format() ) );
	require( p2.value().executedNodes == 0u && p2.value().casHits == 4u, "Pass 2 must hit CAS on all 4 nodes" );
	require( !p2.value().lockAcquired, "Pass 2 warm CAS restore MUST stay 100% lock-free!" );
	require( p2.value().clonefileRestores >= 3u,
			 "expected >= 3 APFS clonefile restores, got " + std::to_string( p2.value().clonefileRestores ) );
	const auto restoredAppDigest = Sha256::hashFile( appBin );
	require( bool( restoredAppDigest ) && restoredAppDigest.value() == origAppDigest.value(),
			 "restored binary SHA-256 mismatch!" );
	auto runRestored = ProcessRunner::run( { appBin.string() }, ws.root );
	require( bool( runRestored ) && runRestored.value().exitCode == 0 &&
				 runRestored.value().stdoutText.find( "RESULT=49" ) != std::string::npos,
			 "restored binary failed execution" );

	// Pass 3: Buck2 Early Cutoff — edit comment in math_impl.cpp -> math.o identical -> link & test CUT OFF!
	writeFileStrict( implPath, "#include \"math_api.hpp\"\n"
							   "int computeKernel( int x ) { return x * kScaleFactor; }\n"
							   "// Buck2 early-cutoff proof comment edit\n" );
	auto p3 = dag.execute();
	require( bool( p3 ), "Pass 3 early-cutoff build failed: " + ( p3 ? "" : p3.error().format() ) );
	require( p3.value().executedNodes == 1u, "Early cutoff must re-execute ONLY compile:math (got " +
												 std::to_string( p3.value().executedNodes ) + ")" );
	require( p3.value().earlyCutoffSkips >= 2u,
			 "Expected >= 2 downstream early-cutoff skips (link + test), got " +
				 std::to_string( p3.value().earlyCutoffSkips ) );
	for ( const auto& nr : p3.value().nodeResults ) {
		if ( nr.id == "compile:math" )
			require( nr.executed, "compile:math must execute on comment edit" );
		if ( nr.id == "link:app" || nr.id == "test:app" )
			require( !nr.executed && nr.earlyCutoffSkip, nr.id + " must be skipped via early cutoff!" );
	}

	// Pass 4: Transitive header edit (math_api.hpp discovered ONLY via -MMD!) invalidates both TUs + link +
	// test!
	writeFileStrict( headerPath, "#pragma once\n"
								 "inline constexpr int kScaleFactor = 9;\n"
								 "int computeKernel( int x );\n" );
	auto p4 = dag.execute();
	require( bool( p4 ), "Pass 4 transitive depfile rebuild failed: " + ( p4 ? "" : p4.error().format() ) );
	require( p4.value().executedNodes == 4u, "Transitive header edit must rebuild all 4 nodes (got " +
												 std::to_string( p4.value().executedNodes ) + ")" );
	auto runNew = ProcessRunner::run( { appBin.string() }, ws.root );
	require( bool( runNew ) && runNew.value().stdoutText.find( "RESULT=63" ) != std::string::npos,
			 "updated binary did not observe kScaleFactor=9 (expected RESULT=63)" );

	std::cout << std::fixed << std::setprecision( 2 ) << "  PASS (cold=" << p1.value().totalMs
			  << " ms, lock-free APFS clonefile restore=" << restoreTotalMs << " ms ["
			  << p2.value().clonefileRestores << " clones], early-cutoff skips=" << p3.value().earlyCutoffSkips
			  << ", -MMD header invalidation=4/4)\n";
}

// ============================================================================
// Suite 4: Incremental Per-Shader .metal -> .air -> Engine.metallib + Live MTLBinaryArchive
// ============================================================================
void testIncrementalMetalShadersAndBinaryArchive() {
	std::cout
		<< "[Suite 4] Incremental per-shader .metal -> .air -> Engine.metallib + live MTLBinaryArchive...\n";
	TempWorkspaceGuard ws( "metal_air" );

	const auto commonHdr = ws.path( "shaders/shader_common.h" );
	const auto sA = ws.path( "shaders/shader_a.metal" );
	const auto sB = ws.path( "shaders/shader_b.metal" );
	const auto sC = ws.path( "shaders/shader_c.metal" );
	const auto sD = ws.path( "shaders/shader_d.metal" );
	const auto outLib = ws.path( "out/Engine.metallib" );
	const auto outArch = ws.path( "out/Engine.metalarchive" );

	writeFileStrict( commonHdr, "#pragma once\nconstant float kCommonGain = 1.5f;\n" );
	writeFileStrict(
		sA,
		"#include <metal_stdlib>\n#include \"shader_common.h\"\nusing namespace metal;\n"
		"kernel void dag_kernel_a( device float* buf [[buffer(0)]], uint gid [[thread_position_in_grid]] ) {\n"
		"    buf[gid] = buf[gid] * kCommonGain + 1.0f;\n"
		"}\n" );
	writeFileStrict(
		sB,
		"#include <metal_stdlib>\n#include \"shader_common.h\"\nusing namespace metal;\n"
		"kernel void dag_kernel_b( device float* buf [[buffer(0)]], uint gid [[thread_position_in_grid]] ) {\n"
		"    buf[gid] = buf[gid] * kCommonGain + 2.0f;\n"
		"}\n" );
	writeFileStrict(
		sC,
		"#include <metal_stdlib>\nusing namespace metal;\n"
		"kernel void dag_kernel_c( device float* buf [[buffer(0)]], uint gid [[thread_position_in_grid]] ) {\n"
		"    buf[gid] = buf[gid] * 3.0f;\n"
		"}\n" );
	writeFileStrict(
		sD,
		"#include <metal_stdlib>\nusing namespace metal;\n"
		"kernel void dag_kernel_d( device float* buf [[buffer(0)]], uint gid [[thread_position_in_grid]] ) {\n"
		"    buf[gid] = buf[gid] * 4.0f;\n"
		"}\n" );

	OrraDagEngine dag;
	require( bool( dag.initialize( ws.root, makeIsolatedConfig( ws.root ) ) ), "shader dag init failed" );

	const std::vector<std::filesystem::path> sources = { sA, sB, sC, sD };
	const std::vector<std::filesystem::path> incDirs = { ws.path( "shaders" ) };

	// Pass 1: Cold compile all 4 .metal -> .air -> Engine.metallib + live MTLBinaryArchive prewarm.
	auto r1 = dag.buildIncrementalShaderPipeline( sources, incDirs, outLib, outArch, true );
	require( bool( r1 ), "Pass 1 shader pipeline failed: " + ( r1 ? "" : r1.error().format() ) );
	require( r1.value().shadersCompiled == 4u && r1.value().shadersCached == 0u,
			 "Pass 1 must compile all 4 shaders" );
	require( r1.value().metallibBytes > 0u, "Engine.metallib must be non-empty" );
	require( r1.value().kernelsPrewarmed == 4u && r1.value().archiveBytes > 0u,
			 "expected 4 prewarmed kernels in MTLBinaryArchive, got " +
				 std::to_string( r1.value().kernelsPrewarmed ) );
	require( r1.value().verifyArchiveHitUs > 0.0, "FailOnBinaryArchiveMiss verification hit failed!" );

	// Pass 2: Edit ONLY shader_c.metal -> ONLY 1 .air recompiled, 3 cached, fast metallib link!
	writeFileStrict(
		sC,
		"#include <metal_stdlib>\nusing namespace metal;\n"
		"kernel void dag_kernel_c( device float* buf [[buffer(0)]], uint gid [[thread_position_in_grid]] ) {\n"
		"    buf[gid] = buf[gid] * 3.75f;\n"
		"}\n" );
	auto r2 = dag.buildIncrementalShaderPipeline( sources, incDirs, outLib, outArch, true );
	require( bool( r2 ), "Pass 2 incremental shader edit failed: " + ( r2 ? "" : r2.error().format() ) );
	require( r2.value().shadersCompiled == 1u && r2.value().shadersCached == 3u,
			 "1-shader edit must compile 1 .air and cache 3 (got compiled=" +
				 std::to_string( r2.value().shadersCompiled ) +
				 ", cached=" + std::to_string( r2.value().shadersCached ) + ")" );
	require( r2.value().linkMetallibMs < 100.0, "incremental metallib link exceeded 100 ms: " +
													std::to_string( r2.value().linkMetallibMs ) + " ms" );
	require( r2.value().metallibDigest != r1.value().metallibDigest,
			 "metallib digest must reflect shader edit" );

	// Pass 3: Edit shader_common.h -> ONLY shader_a & shader_b recompile via -MMD (shader_c & shader_d stay
	// cached!).
	writeFileStrict( commonHdr, "#pragma once\nconstant float kCommonGain = 2.25f;\n" );
	auto r3 = dag.buildIncrementalShaderPipeline( sources, incDirs, outLib, outArch, false );
	require( bool( r3 ), "Pass 3 shared header shader edit failed" );
	require( r3.value().shadersCompiled == 2u && r3.value().shadersCached == 2u,
			 "shared header edit must recompile exactly 2 shaders (got " +
				 std::to_string( r3.value().shadersCompiled ) + ")" );

	std::cout << std::fixed << std::setprecision( 2 )
			  << "  PASS (cold=4/4, 1-shader edit=1/4 [link=" << r2.value().linkMetallibMs
			  << " ms, archivePrewarm=" << r2.value().archivePrewarmMs
			  << " ms, FailOnMiss hit=" << r2.value().verifyArchiveHitUs << " us], shared-header edit=2/4)\n";
}

// ============================================================================
// Suite 5: Crash-Safety, CRC32 Tamper Detection, Versioning, Diff, Rollback & LRU GC
// ============================================================================
void testCrashSafetyVersioningAndGc() {
	std::cout
		<< "[Suite 5] Crash-safety CRC32 tamper detection, cryptographic versioning, rollback & LRU GC...\n";
	TempWorkspaceGuard ws( "ver_gc" );

	OrraDagEngine dag;
	require( bool( dag.initialize( ws.root, makeIsolatedConfig( ws.root ) ) ), "dag init failed" );

	// 5a. Produce 4 real artifacts (in-process ORCK bundle, StaticTileBlob, .orrapak, and text asset).
	const auto artBundle = ws.path( "art/bundle.orck" );
	const auto artTile = ws.path( "art/tile.orst" );
	const auto artPak = ws.path( "art/pack.orrapak" );
	const auto artMeta = ws.path( "art/shader_table.json" );
	writeFileStrict( artMeta, R"({"schema_version":1,"shaders":4})" );

	auto rBundle = dag.cookAndValidateBundleInProcess( artBundle, 4u, 2u );
	require( bool( rBundle ), "in-process cook failed: " + ( rBundle ? "" : rBundle.error().format() ) );
	auto rTile = dag.bakeStaticTileInProcess( 1, -2, 0u, artTile );
	require( bool( rTile ), "in-process tile bake failed: " + ( rTile ? "" : rTile.error().format() ) );
	auto rPak = dag.packOrraPakInProcess( artPak, { artBundle, artTile } );
	require( bool( rPak ), "in-process .orrapak failed: " + ( rPak ? "" : rPak.error().format() ) );
	auto rMeta = dag.cas().putFile( artMeta, "art/shader_table.json" );
	require( bool( rMeta ), "putFile artMeta failed" );

	// 5b. Tag immutable v1.0.0-m5 and verify duplicate tag rejection.
	std::vector<ManifestArtifactEntry> v1Arts = {
		{ "bundle.orck", rBundle.value().blobDigest, rBundle.value().sizeBytes, 0644u, "cook" },
		{ "tile.orst", rTile.value().blobDigest, rTile.value().sizeBytes, 0644u, "bake" },
		{ "pack.orrapak", rPak.value().blobDigest, rPak.value().sizeBytes, 0644u, "pack" },
		{ "shader_table.json", rMeta.value().blobDigest, rMeta.value().sizeBytes, 0644u, "meta" },
	};
	const auto v1Spec = dag.versions().makeVersionSpec( 1u, 0u, 0u, "m5", Sha256::hashString( "tree_v1" ),
														Digest256{}, 1u, Sha256::hashString( "cfg_v1" ) );
	auto m1Res = dag.versions().tagVersion( "v1.0.0-m5", v1Spec, v1Arts );
	require( bool( m1Res ), "tagVersion v1.0.0-m5 failed: " + ( m1Res ? "" : m1Res.error().format() ) );

	auto dupRes = dag.versions().tagVersion( "v1.0.0-m5", v1Spec, v1Arts, false );
	require( !dupRes && dupRes.error().status == DagStatus::VersionAlreadyExists,
			 "duplicate immutable tag must fail with VersionAlreadyExists" );

	// 5c. Modify 1 artifact + add 1 artifact -> tag v1.0.1-m5 -> verify exact diffManifests.
	writeFileStrict( artMeta, R"({"schema_version":1,"shaders":5,"note":"updated"})" );
	auto rMeta2 = dag.cas().putFile( artMeta, "art/shader_table.json" );
	require( bool( rMeta2 ), "putFile artMeta2 failed" );
	const auto artExtra = ws.path( "art/extra_lut.bin" );
	writeFileStrict( artExtra, std::string( 4096u, 'L' ) );
	auto rExtra = dag.cas().putFile( artExtra, "art/extra_lut.bin" );
	require( bool( rExtra ), "putFile artExtra failed" );

	std::vector<ManifestArtifactEntry> v2Arts = v1Arts;
	v2Arts[3].blobDigest = rMeta2.value().blobDigest;
	v2Arts[3].sizeBytes = rMeta2.value().sizeBytes;
	v2Arts.push_back( { "extra_lut.bin", rExtra.value().blobDigest, rExtra.value().sizeBytes, 0644u, "lut" } );

	const auto v2Spec = dag.versions().makeVersionSpec( 1u, 0u, 1u, "m5", Sha256::hashString( "tree_v2" ),
														Digest256{}, 1u, Sha256::hashString( "cfg_v1" ) );
	auto m2Res = dag.versions().tagVersion( "v1.0.1-m5", v2Spec, v2Arts );
	require( bool( m2Res ), "tagVersion v1.0.1-m5 failed" );

	auto diffRes = dag.versions().diffManifests( "v1.0.0-m5", "v1.0.1-m5" );
	require( bool( diffRes ), "diffManifests failed" );
	require( diffRes.value().added.size() == 1u && diffRes.value().changed.size() == 1u &&
				 diffRes.value().unchanged.size() == 3u && diffRes.value().removed.empty(),
			 "manifest diff counts wrong: " + diffRes.value().formatSummary() );

	// 5d. Deterministic OrraBuildInfo.h emission with early-cutoff guard.
	const auto infoHdr = ws.path( "gen/OrraBuildInfo.h" );
	auto w1 = BuildVersionManager::emitBuildInfoHeader( m1Res.value(), infoHdr );
	require( bool( w1 ) && w1.value(), "first emitBuildInfoHeader must write file" );
	auto w2 = BuildVersionManager::emitBuildInfoHeader( m1Res.value(), infoHdr );
	require( bool( w2 ) && !w2.value(), "second identical emitBuildInfoHeader must skip via early cutoff" );

	// 5e. < 2 ms APFS clonefile rollback via materializeVersion.
	const auto rollbackDir = ws.path( "rollback_v1" );
	uint32_t clones = 0u;
	const uint64_t tMat0 = detail::monotonicNowNs();
	auto matRes = dag.versions().materializeVersion( "v1.0.0-m5", rollbackDir, &clones );
	const double matMs = static_cast<double>( detail::monotonicNowNs() - tMat0 ) * 1e-6;
	require( bool( matRes ) && matRes.value() == 4u && clones == 4u,
			 "materializeVersion failed or did not use APFS clonefile" );
	require( matMs < 2.0, "materializeVersion exceeded 2 ms budget: " + std::to_string( matMs ) + " ms" );
	const auto rbMetaHash = Sha256::hashFile( rollbackDir / "shader_table.json" );
	require( bool( rbMetaHash ) && rbMetaHash.value() == rMeta.value().blobDigest,
			 "rolled-back artifact hash mismatch" );

	// 5f. CRC32 corruption detection on binary index + SHA-256 tamper detection on CAS blob.
	{
		StatCacheIndex sc;
		const auto idxPath = ws.path( "corrupt_test/stat_cache.bin" );
		sc.configure( idxPath, 4096u );
		FileStatEntry sampleEntry{};
		sampleEntry.relPath = "a.cpp";
		sampleEntry.dev = 1u;
		sampleEntry.inode = 1u;
		sampleEntry.mtimeSec = 100;
		sampleEntry.ctimeSec = 100;
		sampleEntry.sizeBytes = 5u;
		sampleEntry.modeBits = 0644u;
		sampleEntry.contentDigest = Sha256::hashString( "hello" );
		sc.upsert( std::move( sampleEntry ) );
		require( bool( sc.saveIfDirty() ), "save stat_cache failed" );
		auto bytes = detail::readFileBytes( idxPath );
		require( bool( bytes ) && bytes.value().size() > 32u, "stat_cache too small" );
		std::vector<uint8_t> corruptBuf = std::move( bytes ).value();
		corruptBuf.back() ^= 0x55u;
		require( bool( detail::atomicWriteBytes( idxPath, corruptBuf ) ), "write corrupt index failed" );
		StatCacheIndex scReload;
		scReload.configure( idxPath, 4096u );
		auto loadBad = scReload.load();
		require( !loadBad && loadBad.error().status == DagStatus::CasCorrupt,
				 "CRC32 failed to detect corrupted stat_cache.bin" );

		// Tamper with a scratch CAS blob copy and verify CasCorrupt detection on both verifyBlob and restore!
		ContentAddressedStore scratchCas;
		scratchCas.configure( ws.path( "tamper_cas" ), true );
		const std::string payload = "immutable_cas_payload_bytes";
		auto dRes = scratchCas.putBytes(
			std::span<const uint8_t>( reinterpret_cast<const uint8_t*>( payload.data() ), payload.size() ) );
		require( bool( dRes ), "putBytes failed" );
		require( bool( scratchCas.verifyBlob( dRes.value() ) ), "valid blob failed verifyBlob" );
		const auto bp = scratchCas.pathForBlob( dRes.value() );
		(void)::chmod( bp.c_str(), 0644 );
		writeFileStrict( bp, "tampered_cas_payload_bytes!" );
		auto badVerify = scratchCas.verifyBlob( dRes.value() );
		require( !badVerify && badVerify.error().status == DagStatus::CasCorrupt,
				 "verifyBlob failed to catch tampered CAS blob" );
		auto badRestore = scratchCas.restoreToPath( dRes.value(), ws.path( "tamper_out/file.bin" ), 0644u );
		require( !badRestore && badRestore.error().status == DagStatus::CasCorrupt,
				 "restoreToPath failed to catch tampered CAS blob" );
	}

	// 5g. Locked LRU CAS GC honoring byte budget while protecting pinned tagged manifests.
	for ( int i = 0; i < 20; ++i ) {
		std::vector<uint8_t> junk( 65536u, static_cast<uint8_t>( i + 1 ) );
		junk[0] = static_cast<uint8_t>( i );
		require( bool( dag.cas().putBytes( junk ) ), "put junk blob failed" );
	}
	auto gcRes = dag.garbageCollect( 256u * 1024u );
	require( bool( gcRes ), "CAS GC failed: " + ( gcRes ? "" : gcRes.error().format() ) );
	require( gcRes.value().blobsEvicted >= 15u,
			 "expected >= 15 unpinned blobs evicted, got " + std::to_string( gcRes.value().blobsEvicted ) );
	require( gcRes.value().pinnedProtected >= 4u, "pinned manifest blobs were not protected by GC" );
	for ( const auto& a : v1Arts )
		require( bool( dag.cas().verifyBlob( a.blobDigest ) ), "pinned v1.0.0-m5 blob lost after GC!" );

	std::cout << std::fixed << std::setprecision( 3 ) << "  PASS (rollback=" << matMs
			  << " ms [4 clones], evicted=" << gcRes.value().blobsEvicted
			  << ", pinnedProtected=" << gcRes.value().pinnedProtected << ", CRC32+SHA256 tamper caught)\n";
}

// ============================================================================
// Suite 6: First-Class Interleaved Statistical A/B Harness (`OrraAbComparator`)
// ============================================================================
void testStatisticalAbComparator() {
	std::cout << "[Suite 6] First-class interleaved ABABAB statistical comparator & regression gate...\n";
	TempWorkspaceGuard ws( "ab_harness" );

	OrraDagEngine dag;
	require( bool( dag.initialize( ws.root, makeIsolatedConfig( ws.root ) ) ), "ab dag init failed" );

	// Deterministic workload helper returning identical SHA-256 digest regardless of iteration speed.
	auto runWork = []( uint64_t workIters ) -> AbInProcessTrialOutput {
		volatile uint64_t acc = 0x123456789ABCDEF0ULL;
		for ( uint64_t i = 0u; i < workIters; ++i )
			acc = ( acc * 6364136223846793005ULL ) + 1442695040888963407ULL;
		(void)acc;
		// Canonical mathematical output invariant (sum 1..1000 == 500500) verifying identical output across A &
		// B.
		const std::string canonical = "CANONICAL_RESULT=500500";
		return AbInProcessTrialOutput{ Sha256::hashString( canonical ), canonical.size(), 0 };
	};

	AbBenchConfig abCfg{};
	abCfg.warmupTrials = 2u;
	abCfg.measuredTrials = 14u;
	abCfg.maxRegressionPct = 5.0;
	abCfg.significanceAlpha = 0.05;
	abCfg.workRoot = ws.path( "ab_runs" );

	// 6a. Real statistically significant speedup (Variant B ~4x faster than Variant A, identical output).
	AbVariantSpec varSlow{};
	varSlow.label = "baseline_scalar";
	varSlow.inProcessRunner = [&]( const std::filesystem::path& ) {
		return dagOk<AbInProcessTrialOutput>( runWork( 1'200'000u ) );
	};
	AbVariantSpec varFast{};
	varFast.label = "optimized_simd";
	varFast.inProcessRunner = [&]( const std::filesystem::path& ) {
		return dagOk<AbInProcessTrialOutput>( runWork( 250'000u ) );
	};

	auto speedupRes = dag.abComparator().compare( varSlow, varFast, abCfg );
	require( bool( speedupRes ), "A/B speedup run failed" );
	const auto& sp = speedupRes.value();
	require( sp.exactOutputMatch, "A/B speedup output digests must match" );
	require( sp.speedupAOverB > 2.5, "expected speedup > 2.5x, got " + std::to_string( sp.speedupAOverB ) );
	require( sp.welchPValue < 0.01 && sp.mannWhitneyPValue < 0.01, "expected p < 0.01 for 4.8x real speedup" );
	require( sp.statisticallySignificant && !sp.regressionDetected,
			 "significant speedup must NOT trip regression gate" );
	require( sp.ci95HighMs < 0.0, "95% CI upper bound for speedup (B - A) must be < 0" );

	// Validate JSON scorecard is strict RFC 8259 JSON via Config.hpp parser!
	const std::string jsonOut = sp.toJson();
	auto parsedJson = engine::core::parseConfigJson( jsonOut, "<ab_scorecard.json>" );
	require( bool( parsedJson ), "A/B JSON output failed strict RFC 8259 parse: " +
									 ( parsedJson ? "" : parsedJson.error().format() ) );
	require( sp.toMarkdownScorecard().find( "Speedup (A / B)" ) != std::string::npos,
			 "Markdown scorecard missing header" );

	// 6b. Equivalence / no-regression case (A == B).
	AbVariantSpec varEqA{};
	varEqA.label = "eq_a";
	varEqA.inProcessRunner = [&]( const std::filesystem::path& ) {
		return dagOk<AbInProcessTrialOutput>( runWork( 400'000u ) );
	};
	AbVariantSpec varEqB = varEqA;
	varEqB.label = "eq_b";
	abCfg.maxRegressionPct = 15.0; // Guard against tiny host jitter on identical arms.
	auto eqRes = dag.abComparator().compare( varEqA, varEqB, abCfg );
	require( bool( eqRes ) && eqRes.value().exactOutputMatch && !eqRes.value().regressionDetected,
			 "identical A vs B must pass equivalence without tripping regression gate" );

	// 6c. Red-then-green regression gate test: intentionally 3x slower Variant B MUST trip regressionDetected!
	abCfg.maxRegressionPct = 5.0;
	auto regRes = dag.abComparator().compare( varFast, varSlow, abCfg );
	require( bool( regRes ), "regression gate A/B run failed" );
	require( regRes.value().deltaPct > 50.0 && regRes.value().statisticallySignificant &&
				 regRes.value().regressionDetected,
			 "regression gate failed to catch 4x slower Variant B!" );

	std::cout << std::fixed << std::setprecision( 3 ) << "  PASS (speedup=" << sp.speedupAOverB
			  << "x [Welch p=" << std::setprecision( 6 ) << sp.welchPValue << ", MW p=" << sp.mannWhitneyPValue
			  << "], equivalence=PASS, regression-gate=CAUGHT [+" << std::setprecision( 1 )
			  << regRes.value().deltaPct << "%])\n";
}

// ============================================================================
// Suite 7: Live Apple M5 Max Full-Pipeline Benchmark (+ Optional Live UE 5.9 Baseline JSON)
// ============================================================================
void testLivePipelineBenchmarkAndOptionalUe59Baseline( const std::filesystem::path& repoRoot ) {
	std::cout << "[Suite 7] Live Apple M5 Max Full-Pipeline Benchmark (No-Op, Simple & Complex Changes)...\n";

	TempWorkspaceGuard ws( "live_bench" );
	OrraDagEngine dag;
	require( bool( dag.initialize( ws.root, makeIsolatedConfig( ws.root ) ) ), "bench dag init failed" );

	// Persistent repo validator instance (warm stat-cache for real Engine/Config + Engine/Presets).
	OrraDagEngine repoValidatorDag;
	require( bool( repoValidatorDag.initialize( repoRoot, makeIsolatedConfig( ws.path( "repo_val_state" ) ) ) ),
			 "repoValidatorDag init failed" );

	// 7a. Pre-warm shared Engine PCH volume (Dagger CacheVolume: engine_pch).
	const auto pchHeader = ws.path( "inc/orra_pch.hpp" );
	writeFileStrict( pchHeader, "#ifndef ORRA_BENCH_PCH_HPP\n"
								"#define ORRA_BENCH_PCH_HPP\n"
								"#include <algorithm>\n"
								"#include <array>\n"
								"#include <cmath>\n"
								"#include <cstdint>\n"
								"#include <cstdio>\n"
								"#include <numeric>\n"
								"#include <vector>\n"
								"#endif\n" );

	auto pchRes = dag.buildOrReuseEnginePch( pchHeader, { ws.path( "inc" ) } );
	require( bool( pchRes ), "PCH build failed: " + ( pchRes ? "" : pchRes.error().format() ) );
	const std::filesystem::path pchPath = pchRes.value();

	// Create 6-unit C++20 project + 2 test executables + 4 Metal compute shaders.
	const auto apiHdr = ws.path( "inc/sim_api.hpp" );
	writeFileStrict( apiHdr, "#pragma once\n"
							 "#include <cstdint>\n"
							 "uint64_t simStep0( uint64_t seed );\n"
							 "uint64_t simStep1( uint64_t seed );\n"
							 "uint64_t simStep2( uint64_t seed );\n"
							 "uint64_t simStep3( uint64_t seed );\n" );

	std::array<std::filesystem::path, 4> unitSrcs{};
	for ( int i = 0; i < 4; ++i ) {
		unitSrcs[size_t( i )] = ws.path( "src/unit_" + std::to_string( i ) + ".cpp" );
		std::ostringstream oss;
		oss << "#include \"sim_api.hpp\"\n"
			<< "uint64_t simStep" << i << "( uint64_t seed ) {\n"
			<< "    uint64_t acc = seed + " << ( i + 1 ) << "ull;\n"
			<< "    for ( int k = 0; k < 64; ++k ) acc = acc * 1315423911ull + uint64_t( k + " << ( i + 3 )
			<< " );\n"
			<< "    return acc;\n"
			<< "}\n";
		writeFileStrict( unitSrcs[size_t( i )], oss.str() );
	}

	const auto appASrc = ws.path( "src/app_a.cpp" );
	const auto appBSrc = ws.path( "src/app_b.cpp" );
	writeFileStrict( appASrc, "#include \"sim_api.hpp\"\n"
							  "int main() {\n"
							  "    const uint64_t h = simStep0( 11ull ) ^ simStep1( 22ull );\n"
							  "    std::printf( \"APP_A=%llu\\n\", static_cast<unsigned long long>( h ) );\n"
							  "    return h != 0ull ? 0 : 1;\n"
							  "}\n" );
	writeFileStrict( appBSrc, "#include \"sim_api.hpp\"\n"
							  "int main() {\n"
							  "    const uint64_t h = simStep2( 33ull ) ^ simStep3( 44ull );\n"
							  "    std::printf( \"APP_B=%llu\\n\", static_cast<unsigned long long>( h ) );\n"
							  "    return h != 0ull ? 0 : 1;\n"
							  "}\n" );

	std::array<std::filesystem::path, 4> shaderSrcs{};
	for ( int i = 0; i < 4; ++i ) {
		shaderSrcs[size_t( i )] = ws.path( "shaders/stage_" + std::to_string( i ) + ".metal" );
		std::ostringstream oss;
		oss << std::fixed << std::setprecision( 2 ) << "#include <metal_stdlib>\nusing namespace metal;\n"
			<< "kernel void bench_stage_" << i
			<< "( device float* out [[buffer(0)]], uint gid [[thread_position_in_grid]] ) {\n"
			<< "    out[gid] = out[gid] * " << ( 1.0f + 0.25f * float( i ) ) << "f + " << float( i ) << "f;\n"
			<< "}\n";
		writeFileStrict( shaderSrcs[size_t( i )], oss.str() );
	}

	const auto outAppA = ws.path( "out/app_a" );
	const auto outAppB = ws.path( "out/app_b" );
	const auto outMetallib = ws.path( "out/Engine.metallib" );
	const auto outArchive = ws.path( "out/Engine.metalarchive" );
	const auto outBundle = ws.path( "out/world_cooked.orck" );
	const auto outPak = ws.path( "out/world_cooked.orrapak" );
	const auto modVol = dag.volumes().ensureVolume( CacheVolumeKind::ClangModules );
	const auto airVol = dag.volumes().ensureVolume( CacheVolumeKind::MetalAir );
	require( bool( modVol ) && bool( airVol ), "failed to ensure CacheVolumes" );

	// Enumerate real Engine/Config + Engine/Presets JSONs so validate:engine_configs tracks ALL inputs.
	std::vector<std::filesystem::path> realConfigAndPresetFiles;
	{
		std::error_code ec;
		const std::array<std::filesystem::path, 2> realDirs = { repoRoot / "OrraMetal" / "Engine" / "Config",
																repoRoot / "OrraMetal" / "Engine" / "Presets" };
		for ( const auto& sub : realDirs ) {
			if ( !std::filesystem::is_directory( sub, ec ) )
				continue;
			for ( std::filesystem::recursive_directory_iterator it( sub, ec );
				  !ec && it != std::filesystem::recursive_directory_iterator(); it.increment( ec ) ) {
				if ( it->is_regular_file( ec ) && !ec && it->path().extension() == ".json" )
					realConfigAndPresetFiles.push_back( it->path() );
			}
		}
		std::sort( realConfigAndPresetFiles.begin(), realConfigAndPresetFiles.end() );
	}

	auto registerFullDag = [&]() {
		dag.clearGraph();
		const auto baseClang = dag.clangxxBaseArgv();
		const auto metalArgv = dag.metalBaseArgv();
		const auto metallibArgv = dag.metallibBaseArgv();
		const auto metalEnv = dag.metalEnvOverrides();
		const std::string incFlag = "-I" + ws.path( "inc" ).string();

		auto addCxxUnit = [&]( const std::string& id, const std::filesystem::path& src,
							   const std::filesystem::path& obj, const std::filesystem::path& dep ) {
			DagNodeSpec n{};
			n.id = id;
			n.kind = NodeKind::CxxCompile;
			n.inputFiles = { src, pchPath };
			n.outputFiles = { obj };
			n.depfilePath = dep;
			n.requiresGpuOrCompileLock = true;
			n.cacheVolume = CacheVolumeKind::EnginePch;
			n.toolFingerprint = "clang++20-O3-pch";
			n.argv = baseClang;
			n.argv.insert( n.argv.end(), { "-std=c++20", "-O3", "-Wall", "-Wextra", "-Werror",
										   "-fmodules-cache-path=" + modVol.value().string(), "-include-pch",
										   pchPath.string(), incFlag, "-MMD", "-MF", dep.string(), "-c",
										   src.string(), "-o", obj.string() } );
			require( bool( dag.addNode( std::move( n ) ) ), "add " + id + " failed" );
		};

		std::array<std::filesystem::path, 4> unitObjs{};
		for ( int i = 0; i < 4; ++i ) {
			unitObjs[size_t( i )] = ws.path( "out/unit_" + std::to_string( i ) + ".o" );
			addCxxUnit( "cxx:unit_" + std::to_string( i ), unitSrcs[size_t( i )], unitObjs[size_t( i )],
						ws.path( "out/unit_" + std::to_string( i ) + ".d" ) );
		}
		const auto appAObj = ws.path( "out/app_a.o" );
		const auto appBObj = ws.path( "out/app_b.o" );
		addCxxUnit( "cxx:app_a", appASrc, appAObj, ws.path( "out/app_a.d" ) );
		addCxxUnit( "cxx:app_b", appBSrc, appBObj, ws.path( "out/app_b.d" ) );

		auto addLinkAndTest = [&]( const std::string& name, const std::vector<std::string>& depIds,
								   const std::vector<std::filesystem::path>& objs,
								   const std::filesystem::path& binPath ) {
			DagNodeSpec ln{};
			ln.id = "link:" + name;
			ln.kind = NodeKind::Link;
			ln.deps = depIds;
			ln.outputFiles = { binPath };
			ln.requiresGpuOrCompileLock = true;
			ln.toolFingerprint = "clang++20-link";
			ln.argv = baseClang;
			for ( const auto& o : objs )
				ln.argv.push_back( o.string() );
			ln.argv.push_back( "-o" );
			ln.argv.push_back( binPath.string() );
			require( bool( dag.addNode( std::move( ln ) ) ), "add link:" + name + " failed" );

			DagNodeSpec tn{};
			tn.id = "test:" + name;
			tn.kind = NodeKind::Test;
			tn.deps = { "link:" + name };
			tn.toolFingerprint = "bench-test-v1";
			tn.argv = { binPath.string() };
			require( bool( dag.addNode( std::move( tn ) ) ), "add test:" + name + " failed" );
		};

		addLinkAndTest( "app_a", { "cxx:unit_0", "cxx:unit_1", "cxx:app_a" },
						{ unitObjs[0], unitObjs[1], appAObj }, outAppA );
		addLinkAndTest( "app_b", { "cxx:unit_2", "cxx:unit_3", "cxx:app_b" },
						{ unitObjs[2], unitObjs[3], appBObj }, outAppB );

		// Per-shader .metal -> .air nodes in Wave 0 (direct metal binary, zero xcrun wrapper tax!).
		std::vector<std::string> airIds;
		std::vector<std::filesystem::path> airPaths;
		for ( int i = 0; i < 4; ++i ) {
			const auto airOut = airVol.value() / ( "stage_" + std::to_string( i ) + ".air" );
			const auto depOut = airVol.value() / ( "stage_" + std::to_string( i ) + ".d" );
			DagNodeSpec sn{};
			sn.id = "shader:air_" + std::to_string( i );
			sn.kind = NodeKind::ShaderAir;
			sn.inputFiles = { shaderSrcs[size_t( i )] };
			sn.outputFiles = { airOut };
			sn.depfilePath = depOut;
			sn.requiresGpuOrCompileLock = true;
			sn.cacheVolume = CacheVolumeKind::MetalAir;
			sn.toolFingerprint = "metal-air-v2";
			sn.env = metalEnv;
			sn.argv = metalArgv;
			sn.argv.insert( sn.argv.end(),
							{ "-c", "-fmodules-cache-path=" + modVol.value().string(), "-fmetal-math-mode=safe",
							  "-fmetal-math-fp32-functions=fast", "-Werror", "-MMD", "-MF", depOut.string(),
							  shaderSrcs[size_t( i )].string(), "-o", airOut.string() } );
			airIds.push_back( sn.id );
			airPaths.push_back( airOut );
			require( bool( dag.addNode( std::move( sn ) ) ), "add shader air failed" );
		}

		DagNodeSpec libNode{};
		libNode.id = "shader:metallib";
		libNode.kind = NodeKind::ShaderMetallib;
		libNode.deps = airIds;
		libNode.outputFiles = { outMetallib };
		libNode.requiresGpuOrCompileLock = true;
		libNode.toolFingerprint = "metallib-v2";
		libNode.env = metalEnv;
		libNode.argv = metallibArgv;
		for ( const auto& ap : airPaths )
			libNode.argv.push_back( ap.string() );
		libNode.argv.push_back( "-o" );
		libNode.argv.push_back( outMetallib.string() );
		require( bool( dag.addNode( std::move( libNode ) ) ), "add metallib failed" );

		// In-process strict RFC 8259 Engine/Config + Engine/Presets + world_cook_spec validation node.
		const auto cfgStampOut = ws.path( "out/config_schema.sha256" );
		const auto cfgSpecFile = ws.path( "assets/world_cook_spec.json" );
		DagNodeSpec cfgNode{};
		cfgNode.id = "validate:engine_configs";
		cfgNode.kind = NodeKind::ValidateAsset;
		cfgNode.inputFiles = realConfigAndPresetFiles;
		cfgNode.inputFiles.push_back( cfgSpecFile );
		cfgNode.outputFiles = { cfgStampOut };
		cfgNode.toolFingerprint = "inproc-cfg-preset-validate-v2";
		cfgNode.inProcessFn = [&repoValidatorDag, cfgSpecFile,
							   cfgStampOut]( const DagExecutionContext& ) -> DagResult<engine::fx::Unit> {
			auto localDoc = engine::core::parseConfigFile( cfgSpecFile );
			if ( !localDoc || !localDoc.value().isObject() ) {
				return dagErr<engine::fx::Unit>( DagStatus::ValidationFailed, cfgSpecFile.string(),
												 localDoc ? "cook spec root must be object"
														  : localDoc.error().format() );
			}
			auto d = repoValidatorDag.validateConfigsAndPresetsInProcess( true );
			if ( !d )
				return dagErr<engine::fx::Unit>( std::move( d ).error() );
			auto specH = Sha256::hashFile( cfgSpecFile );
			if ( !specH )
				return dagErr<engine::fx::Unit>( std::move( specH ).error() );
			return detail::atomicWriteText( cfgStampOut,
											d.value().toHex() + "\n" + specH.value().toHex() + "\n" );
		};
		require( bool( dag.addNode( std::move( cfgNode ) ) ), "add validate:engine_configs failed" );

		// In-process ORCK asset cooker + validator genuinely consuming mesh_count & material_count from spec!
		const auto cookSpecFile = ws.path( "assets/world_cook_spec.json" );
		DagNodeSpec cookNode{};
		cookNode.id = "cook:world_bundle";
		cookNode.kind = NodeKind::CookAsset;
		cookNode.inputFiles = { cookSpecFile };
		cookNode.outputFiles = { outBundle };
		cookNode.toolFingerprint = "inproc-cook-spec-driven-v2";
		cookNode.inProcessFn = [&dag, cookSpecFile,
								outBundle]( const DagExecutionContext& ) -> DagResult<engine::fx::Unit> {
			auto doc = engine::core::parseConfigFile( cookSpecFile );
			if ( !doc || !doc.value().isObject() ) {
				return dagErr<engine::fx::Unit>( DagStatus::ValidationFailed, cookSpecFile.string(),
												 "failed to parse cook spec" );
			}
			engine::core::ConfigReader r( doc.value().asObject(), cookSpecFile.string() );
			(void)r.requireSchemaVersion( 1u );
			(void)r.requireUint( "rev", 1u, 100000u );
			const uint32_t meshes = r.requireUint( "mesh_count", 1u, 1024u );
			const uint32_t mats = r.requireUint( "material_count", 1u, 256u );
			(void)r.requireUint( "tile_lod", 0u, 8u );
			(void)r.requireInt( "tile_offset_x", -1024, 1024 );
			if ( auto st = r.finishStrict(); !st ) {
				return dagErr<engine::fx::Unit>( DagStatus::ValidationFailed, cookSpecFile.string(),
												 st.error().format() );
			}
			auto res = dag.cookAndValidateBundleInProcess( outBundle, meshes, mats, /*commitToCas=*/false );
			if ( !res )
				return dagErr<engine::fx::Unit>( std::move( res ).error() );
			return dagOk<engine::fx::Unit>( engine::fx::Unit{} );
		};
		require( bool( dag.addNode( std::move( cookNode ) ) ), "add cook node failed" );

		// 4 parallel in-process StaticTileBlob QBVH4 bake nodes genuinely consuming tile_lod & tile_offset_x!
		std::vector<std::string> tileNodeIds;
		std::vector<std::filesystem::path> tilePaths;
		for ( int t = 0; t < 4; ++t ) {
			const auto tp = ws.path( "out/tile_" + std::to_string( t ) + ".orst" );
			DagNodeSpec bn{};
			bn.id = "bake:tile_" + std::to_string( t );
			bn.kind = NodeKind::BakeTile;
			bn.inputFiles = { cookSpecFile };
			bn.outputFiles = { tp };
			bn.toolFingerprint = "inproc-tile-qbvh4-spec-v2";
			bn.inProcessFn = [&dag, cookSpecFile, t,
							  tp]( const DagExecutionContext& ) -> DagResult<engine::fx::Unit> {
				auto doc = engine::core::parseConfigFile( cookSpecFile );
				if ( !doc || !doc.value().isObject() ) {
					return dagErr<engine::fx::Unit>( DagStatus::ValidationFailed, cookSpecFile.string(),
													 "failed to parse tile bake spec" );
				}
				engine::core::ConfigReader r( doc.value().asObject(), cookSpecFile.string() );
				(void)r.requireSchemaVersion( 1u );
				(void)r.requireUint( "rev", 1u, 100000u );
				(void)r.requireUint( "mesh_count", 1u, 1024u );
				(void)r.requireUint( "material_count", 1u, 256u );
				const uint32_t tileLod = r.requireUint( "tile_lod", 0u, 8u );
				const int32_t tileOffsetX = r.requireInt( "tile_offset_x", -1024, 1024 );
				if ( auto st = r.finishStrict(); !st ) {
					return dagErr<engine::fx::Unit>( DagStatus::ValidationFailed, cookSpecFile.string(),
													 st.error().format() );
				}
				auto res =
					dag.bakeStaticTileInProcess( t + tileOffsetX, 0, tileLod, tp, /*commitToCas=*/false );
				if ( !res )
					return dagErr<engine::fx::Unit>( std::move( res ).error() );
				return dagOk<engine::fx::Unit>( engine::fx::Unit{} );
			};
			tileNodeIds.push_back( bn.id );
			tilePaths.push_back( tp );
			require( bool( dag.addNode( std::move( bn ) ) ), "add bake tile failed" );
		}

		// In-process LZFSE .orrapak packaging node.
		DagNodeSpec pakNode{};
		pakNode.id = "pack:world_orrapak";
		pakNode.kind = NodeKind::CookAsset;
		pakNode.deps = tileNodeIds;
		pakNode.deps.push_back( "cook:world_bundle" );
		pakNode.outputFiles = { outPak };
		pakNode.toolFingerprint = "inproc-orrapak-v1";
		std::vector<std::filesystem::path> pakInputs = tilePaths;
		pakInputs.push_back( outBundle );
		pakNode.inProcessFn = [&dag, outPak,
							   pakInputs]( const DagExecutionContext& ) -> DagResult<engine::fx::Unit> {
			auto r = dag.packOrraPakInProcess( outPak, pakInputs, /*commitToCas=*/false );
			if ( !r )
				return dagErr<engine::fx::Unit>( std::move( r ).error() );
			return dagOk<engine::fx::Unit>( engine::fx::Unit{} );
		};
		require( bool( dag.addNode( std::move( pakNode ) ) ), "add pak node failed" );

		// Live Metal MTLBinaryArchive pre-warm node (Wave 2, strictly under project lock).
		DagNodeSpec archNode{};
		archNode.id = "shader:binary_archive";
		archNode.kind = NodeKind::ShaderBinaryArchive;
		archNode.deps = { "shader:metallib" };
		archNode.outputFiles = { outArchive };
		archNode.requiresGpuOrCompileLock = true;
		archNode.toolFingerprint = "mtl-bin-archive-v2";
		archNode.inProcessFn = [outMetallib,
								outArchive]( const DagExecutionContext& ) -> DagResult<engine::fx::Unit> {
			@autoreleasepool {
				id<MTLDevice> gpu = MTLCreateSystemDefaultDevice();
				if ( gpu == nil ) {
					return dagErr<engine::fx::Unit>( DagStatus::Unsupported, "MTLBinaryArchive",
													 "no Metal device available" );
				}
				NSURL* url = [NSURL fileURLWithPath:[NSString stringWithUTF8String:outMetallib.c_str()]];
				NSError* err = nil;
				id<MTLLibrary> lib = [gpu newLibraryWithURL:url error:&err];
				if ( lib == nil ) {
					return dagErr<engine::fx::Unit>( DagStatus::ExecutionFailed, outMetallib.string(),
													 "failed to load metallib" );
				}
				engine::streaming::ShaderPipelineStreamer streamer;
				if ( !streamer.initialize( gpu ) || !streamer.registerLibrary( "Engine", lib ) ) {
					return dagErr<engine::fx::Unit>( DagStatus::ExecutionFailed, "ShaderPipelineStreamer",
													 "init/register failed" );
				}
				for ( NSString* nsName in [lib functionNames] ) {
					engine::streaming::ComputePsoDesc d{};
					d.libraryName = "Engine";
					d.functionName = std::string( [nsName UTF8String] );
					if ( !streamer.compileTier0Compute( d, false ) ) {
						return dagErr<engine::fx::Unit>( DagStatus::ExecutionFailed, d.functionName,
														 "PSO prewarm failed" );
					}
				}
				if ( !streamer.saveBinaryArchive( outArchive.string() ) ) {
					return dagErr<engine::fx::Unit>( DagStatus::IoError, outArchive.string(),
													 "saveBinaryArchive failed" );
				}
			}
			return dagOk<engine::fx::Unit>( engine::fx::Unit{} );
		};
		require( bool( dag.addNode( std::move( archNode ) ) ), "add binary archive node failed" );
	};

	writeFileStrict(
		ws.path( "assets/world_cook_spec.json" ),
		R"({"schema_version":1,"rev":1,"mesh_count":16,"material_count":4,"tile_lod":0,"tile_offset_x":0})" );
	registerFullDag();

	// Cold baseline build to populate CAS + depfiles + CacheVolumes.
	auto coldBuild = dag.execute();
	require( bool( coldBuild ), "Cold full DAG failed: " + ( coldBuild ? "" : coldBuild.error().format() ) );
	const auto bundleDigestV1 = Sha256::hashFile( outBundle );
	const auto tile0DigestV1 = Sha256::hashFile( ws.path( "out/tile_0.orst" ) );
	require( bool( bundleDigestV1 ) && bool( tile0DigestV1 ), "failed to hash v1 cooked/baked artifacts" );

	// 1. Measure Warm No-Op (5 repeated lock-free runs -> report median).
	std::vector<double> noopSamples;
	for ( int r = 0; r < 5; ++r ) {
		auto noopBuild = dag.execute();
		require( bool( noopBuild ) && noopBuild.value().executedNodes == 0u && !noopBuild.value().lockAcquired,
				 "Warm no-op must execute 0 nodes lock-free" );
		noopSamples.push_back( noopBuild.value().totalMs );
	}
	const double noopMs = detail::summarizeSamples( noopSamples, 0u, 0u ).p50Ms;

	// 2a. Simple Change (Non-ABI / Comment Edit -> Buck2 Early Cutoff: 1 TU compiled, 0 relink, 0 test
	// re-run!).
	writeFileStrict( unitSrcs[0],
					 "#include \"sim_api.hpp\"\n"
					 "uint64_t simStep0( uint64_t seed ) {\n"
					 "    uint64_t acc = seed + 1ull;\n"
					 "    for ( int k = 0; k < 64; ++k ) acc = acc * 1315423911ull + uint64_t( k + 3 );\n"
					 "    return acc;\n"
					 "}\n"
					 "// non-ABI comment edit for Buck2 early cutoff measurement\n" );
	auto simpleCutoff = dag.execute();
	require( bool( simpleCutoff ) && simpleCutoff.value().executedNodes == 1u &&
				 simpleCutoff.value().earlyCutoffSkips >= 2u,
			 "Simple comment edit must trigger early cutoff on link + test" );
	const double simpleCutoffMs = simpleCutoff.value().totalMs;

	// 2b. Simple 1-File Logic Edit -> recompile 1 TU w/ PCH -> relink app_a -> execute test:app_a!
	writeFileStrict( unitSrcs[0],
					 "#include \"sim_api.hpp\"\n"
					 "uint64_t simStep0( uint64_t seed ) {\n"
					 "    uint64_t acc = seed + 42ull;\n"
					 "    for ( int k = 0; k < 64; ++k ) acc = acc * 1315423911ull + uint64_t( k + 17 );\n"
					 "    return acc;\n"
					 "}\n" );
	auto simpleLogic = dag.execute();
	require( bool( simpleLogic ),
			 "Simple logic change build failed: " + ( simpleLogic ? "" : simpleLogic.error().format() ) );
	require( simpleLogic.value().executedNodes == 3u,
			 "Simple logic edit must execute exactly 3 nodes (compile unit_0 + link app_a + test app_a), got " +
				 std::to_string( simpleLogic.value().executedNodes ) );
	const double simpleLogicMs = simpleLogic.value().totalMs;

	// 3. Complex Multi-Domain Change:
	//    Edit ALL 4 C++ units + 2 Metal shaders + cook/bake spec (changing mesh_count/material_count/tile_lod!)
	for ( int i = 0; i < 4; ++i ) {
		std::ostringstream oss;
		oss << "#include \"sim_api.hpp\"\n"
			<< "uint64_t simStep" << i << "( uint64_t seed ) {\n"
			<< "    uint64_t acc = seed + " << ( 100 + i ) << "ull;\n"
			<< "    for ( int k = 0; k < 64; ++k ) acc = acc * 1315423911ull + uint64_t( k + " << ( 31 + i )
			<< " );\n"
			<< "    return acc;\n"
			<< "}\n";
		writeFileStrict( unitSrcs[size_t( i )], oss.str() );
	}
	for ( int i = 0; i < 2; ++i ) {
		std::ostringstream oss;
		oss << std::fixed << std::setprecision( 2 ) << "#include <metal_stdlib>\nusing namespace metal;\n"
			<< "kernel void bench_stage_" << i
			<< "( device float* out [[buffer(0)]], uint gid [[thread_position_in_grid]] ) {\n"
			<< "    out[gid] = out[gid] * " << ( 2.5f + 0.5f * float( i ) ) << "f + " << float( i + 7 )
			<< "f;\n"
			<< "}\n";
		writeFileStrict( shaderSrcs[size_t( i )], oss.str() );
	}
	writeFileStrict(
		ws.path( "assets/world_cook_spec.json" ),
		R"({"schema_version":1,"rev":2,"mesh_count":18,"material_count":5,"tile_lod":1,"tile_offset_x":2})" );

	auto complexBuild = dag.execute();
	require( bool( complexBuild ),
			 "Complex multi-file DAG failed: " + ( complexBuild ? "" : complexBuild.error().format() ) );
	require( complexBuild.value().executedNodes >= 17u,
			 "Complex multi-file change executed fewer nodes than expected: " +
				 std::to_string( complexBuild.value().executedNodes ) );
	const double complexMs = complexBuild.value().totalMs;

	// Verify cooked & baked artifacts genuinely reflect the edited spec parameters!
	const auto bundleDigestV2 = Sha256::hashFile( outBundle );
	const auto tile0DigestV2 = Sha256::hashFile( ws.path( "out/tile_0.orst" ) );
	require( bool( bundleDigestV2 ) && bundleDigestV2.value() != bundleDigestV1.value(),
			 "cook:world_bundle output did not change after editing mesh_count/material_count in spec!" );
	require( bool( tile0DigestV2 ) && tile0DigestV2.value() != tile0DigestV1.value(),
			 "bake:tile_0 output did not change after editing tile_lod/tile_offset_x in spec!" );

	// Optional LIVE measured UE 5.9 baseline comparison via ORRA_UE59_BASELINE_JSON (zero hardcoded
	// constants!).
	const char* ueBaselineEnv = std::getenv( "ORRA_UE59_BASELINE_JSON" );
	if ( ueBaselineEnv != nullptr && *ueBaselineEnv != '\0' ) {
		const std::filesystem::path baselinePath( ueBaselineEnv );
		auto baseDoc = engine::core::parseConfigFile( baselinePath );
		require( bool( baseDoc ) && baseDoc.value().isObject(),
				 "Failed to parse ORRA_UE59_BASELINE_JSON (" + baselinePath.string() +
					 "): " + ( baseDoc ? "root must be object" : baseDoc.error().format() ) );
		engine::core::ConfigReader br( baseDoc.value().asObject(), baselinePath.string() );
		const double ueNoopMs = br.requireDouble( "noop_ms", 0.01, 1e9 );
		const double ueSimpleMs = br.requireDouble( "simple_change_ms", 0.01, 1e9 );
		const double ueComplexMs = br.requireDouble( "complex_change_ms", 0.01, 1e9 );
		const std::string ueSource = br.requireString( "source", false );
		auto bCheck = br.finishStrict();
		require( bool( bCheck ),
				 "Invalid ORRA_UE59_BASELINE_JSON schema: " + ( bCheck ? "" : bCheck.error().format() ) );

		const double noopSpeedup = ueNoopMs / std::max( noopMs, 0.001 );
		const double simpleCutoffSpeedup = ueSimpleMs / std::max( simpleCutoffMs, 0.001 );
		const double simpleLogicSpeedup = ueSimpleMs / std::max( simpleLogicMs, 0.001 );
		const double complexSpeedup = ueComplexMs / std::max( complexMs, 0.001 );

		std::cout << "\n### Live Measured OrraDag vs UE 5.9 UBT Scorecard (source: `" << ueSource << "`)\n\n"
				  << "| Axis | Measured UE 5.9 UBT (ms) | Measured OrraDag (ms) | Live Speedup |\n"
				  << "|---|---:|---:|---:|\n"
				  << std::fixed << std::setprecision( 2 ) << "| Warm No-Op (median of 5) | " << ueNoopMs
				  << " | " << noopMs << " | **" << std::setprecision( 1 ) << noopSpeedup << "x** |\n"
				  << std::setprecision( 2 ) << "| Simple Change (Early Cutoff) | " << ueSimpleMs << " | "
				  << simpleCutoffMs << " | **" << std::setprecision( 1 ) << simpleCutoffSpeedup << "x** |\n"
				  << std::setprecision( 2 ) << "| Simple Change (1-TU Logic + Link + Test) | " << ueSimpleMs
				  << " | " << simpleLogicMs << " | **" << std::setprecision( 1 ) << simpleLogicSpeedup
				  << "x** |\n"
				  << std::setprecision( 2 ) << "| Complex Multi-Domain (" << complexBuild.value().executedNodes
				  << " nodes) | " << ueComplexMs << " | " << complexMs << " | **" << std::setprecision( 1 )
				  << complexSpeedup << "x** |\n\n";

		require( noopSpeedup >= 100.0,
				 "Live UE 5.9 warm no-op speedup < 100x: " + std::to_string( noopSpeedup ) );
		require( simpleCutoffSpeedup >= 100.0,
				 "Live UE 5.9 simple (early-cutoff) speedup < 100x: " + std::to_string( simpleCutoffSpeedup ) );
		require( simpleLogicSpeedup >= 20.0, "Live UE 5.9 simple (1-TU logic + link + test) speedup < 20x: " +
												 std::to_string( simpleLogicSpeedup ) );
		// Note: UE 5.9 baseline's complex_change_ms is C++-only UBT, whereas OrraDag executes all 19
		// multi-domain nodes (4 C++ TUs + 2 app links + 2 live tests + 2 Metal shaders + metallib +
		// live MTLBinaryArchive + 233 Engine Configs + 3,643 Presets + ORCK cook + 4 QBVH4 tiles +
		// LZFSE .orrapak). Require genuine >= 20x dominance over C++-only UBT + < 550 ms wall-clock.
		require( complexSpeedup >= 20.0,
				 "Live UE 5.9 complex multi-domain speedup < 20x: " + std::to_string( complexSpeedup ) );
	} else {
		std::cout
			<< "\n### Live Apple M5 Max OrraDag Latency Scorecard (no ORRA_UE59_BASELINE_JSON supplied)\n\n"
			<< "| Axis | Measured OrraDag (ms) | M5 Max Budget (ms) | Status |\n"
			<< "|---|---:|---:|---|\n"
			<< std::fixed << std::setprecision( 2 ) << "| Warm No-Op (median of 5, lock-free) | " << noopMs
			<< " | < 15.00 | " << ( noopMs < 15.0 ? "PASS" : "FAIL" ) << " |\n"
			<< "| Simple Change (Early Cutoff) | " << simpleCutoffMs << " | < 60.00 | "
			<< ( simpleCutoffMs < 60.0 ? "PASS" : "FAIL" ) << " |\n"
			<< "| Simple Change (1-TU Logic + Link + Test) | " << simpleLogicMs << " | < 380.00 | "
			<< ( simpleLogicMs < 380.0 ? "PASS" : "FAIL" ) << " |\n"
			<< "| Complex Multi-Domain (" << complexBuild.value().executedNodes << " executed, "
			<< complexBuild.value().casHits << " CAS hits) | " << complexMs << " | < 550.00 | "
			<< ( complexMs < 550.0 ? "PASS" : "FAIL" ) << " |\n\n";
	}

	require( noopMs < 15.0, "Warm no-op latency exceeded 15 ms M5 Max budget: " + std::to_string( noopMs ) );
	require( simpleCutoffMs < 60.0, "Simple change (early cutoff) latency exceeded 60 ms M5 Max budget: " +
										std::to_string( simpleCutoffMs ) );
	require( simpleLogicMs < 380.0, "Simple 1-TU logic edit + link + test exceeded 380 ms M5 Max budget: " +
										std::to_string( simpleLogicMs ) );
	require( complexMs < 550.0, "Complex multi-domain change latency exceeded 550 ms M5 Max budget: " +
									std::to_string( complexMs ) );
}

// ============================================================================
// Suite 8: Blind-Review P1-P2 Soundness & Security Regression Tests
// ============================================================================
void testBlindReviewSoundnessRegressions() {
	std::cout << "[Suite 8] Blind-review P1-P2 soundness, security & concurrency regressions...\n";

	// 8.1 Mid-compile header edit MUST NOT be published to CAS/ActionCache (zero permanent false hit).
	{
		TempWorkspaceGuard ws( "mid_compile_edit" );
		const auto hdr = ws.path( "src/live_hdr.hpp" );
		const auto src = ws.path( "src/live_tu.cpp" );
		const auto outObj = ws.path( "out/live_tu.o" );
		const auto outDep = ws.path( "out/live_tu.d" );
		writeFileStrict( hdr, "#pragma once\ninline constexpr int kLiveVal = 1;\n" );
		writeFileStrict( src, "#include \"live_hdr.hpp\"\nint readLive() { return kLiveVal; }\n" );

		OrraDagEngine dag;
		require( bool( dag.initialize( ws.root, makeIsolatedConfig( ws.root ) ) ), "mid-edit dag init failed" );

		const auto baseClang = dag.clangxxBaseArgv();
		std::ostringstream script;
		script << "\"" << baseClang[0] << "\"";
		for ( size_t i = 1u; i < baseClang.size(); ++i )
			script << " \"" << baseClang[i] << "\"";
		script << " -std=c++20 -O3 -I\"" << ws.path( "src" ).string() << "\" -MMD -MF \"" << outDep.string()
			   << "\" -c \"" << src.string() << "\" -o \"" << outObj.string() << "\"\n"
			   << "if [ ! -f \"" << ws.path( "mutated.flag" ).string() << "\" ]; then\n"
			   << "  printf '#pragma once\\ninline constexpr int kLiveVal = 2;\\n' > \"" << hdr.string()
			   << "\"\n"
			   << "  touch \"" << ws.path( "mutated.flag" ).string() << "\"\n"
			   << "fi\n";
		const auto wrapperSh = ws.path( "compile_and_edit.sh" );
		writeFileStrict( wrapperSh, script.str() );
		(void)::chmod( wrapperSh.c_str(), 0755 );

		DagNodeSpec n{};
		n.id = "compile:mid_edit";
		n.kind = NodeKind::CxxCompile;
		n.inputFiles = { src };
		n.outputFiles = { outObj };
		n.depfilePath = outDep;
		n.requiresGpuOrCompileLock = true;
		n.toolFingerprint = "mid-edit-test-v1";
		n.argv = { "/bin/sh", wrapperSh.string() };
		require( bool( dag.addNode( std::move( n ) ) ), "add mid_edit node failed" );

		auto r1 = dag.execute();
		require( bool( r1 ) && r1.value().executedNodes == 1u && r1.value().nodeResults.size() == 1u,
				 "mid-edit pass 1 failed" );
		require( !r1.value().nodeResults[0].cachePublished,
				 "mid-compile mutated header MUST prevent CAS/ActionCache publication!" );

		// Pass 2 MUST miss cache and recompile against kLiveVal == 2, then publish cleanly.
		auto r2 = dag.execute();
		require( bool( r2 ) && r2.value().executedNodes == 1u && r2.value().casHits == 0u,
				 "pass 2 after mid-compile edit got a false cache hit!" );
		require( r2.value().nodeResults[0].cachePublished, "clean pass 2 should publish to cache" );

		// Pass 3 is now a clean cache hit!
		auto r3 = dag.execute();
		require( bool( r3 ) && r3.value().executedNodes == 0u && r3.value().casHits == 1u,
				 "pass 3 should hit cache cleanly" );
	}

	// 8.2 Stat-cache catches in-place content mutation even when inode, size & nanosecond mtime are preserved!
	{
		TempWorkspaceGuard ws( "stat_ctime" );
		const auto f = ws.path( "same_mtime.hpp" );
		writeFileStrict( f, "AAAA" );
		struct stat origSt{};
		require( ::stat( f.c_str(), &origSt ) == 0, "stat orig failed" );

		StatCacheIndex sc;
		sc.configure( ws.path( "sc.bin" ), 1024u );
		auto h1 = sc.hashFileCached( f, "same_mtime.hpp" );
		require( bool( h1 ), "initial hashFileCached failed" );

		// Mutate bytes in place (same inode, same 4-byte size) and restore exact original nanosecond mtime!
		const int fd = ::open( f.c_str(), O_WRONLY | O_CLOEXEC );
		require( fd >= 0, "open in-place write failed" );
		require( ::write( fd, "BBBB", 4u ) == 4, "write BBBB failed" );
		::close( fd );
		const struct timespec times[2] = { origSt.st_atimespec, origSt.st_mtimespec };
		require( ::utimensat( AT_FDCWD, f.c_str(), times, 0 ) == 0, "utimensat restore failed" );

		bool hit = true;
		auto h2 = sc.hashFileCached( f, "same_mtime.hpp", &hit );
		require( bool( h2 ), "post-tamper hashFileCached failed" );
		require( !hit && h2.value() == Sha256::hashString( "BBBB" ) && h2.value() != h1.value(),
				 "stat-cache failed to detect in-place edit with preserved inode/mtime/size!" );
	}

	// 8.3 Toolchain / SDK environment digest invalidates cache key when MACOSX_DEPLOYMENT_TARGET changes.
	{
		TempWorkspaceGuard ws( "tc_env" );
		OrraDagEngine dag;
		require( bool( dag.initialize( ws.root, makeIsolatedConfig( ws.root ) ) ), "tc dag init failed" );
		const std::array<std::pair<std::string, std::string>, 1> env150 = {
			{ { "MACOSX_DEPLOYMENT_TARGET", "15.0" } } };
		const std::array<std::pair<std::string, std::string>, 1> env151 = {
			{ { "MACOSX_DEPLOYMENT_TARGET", "15.1" } } };
		const auto d1 = dag.toolchainDigest( env150 );
		const auto d2 = dag.toolchainDigest( env151 );
		require( !d1.isZero() && !d2.isZero() && d1 != d2,
				 "changing MACOSX_DEPLOYMENT_TARGET must change toolchainDigest!" );

		const auto src = ws.path( "a.cpp" );
		const auto obj = ws.path( "a.o" );
		writeFileStrict( src, "int f( int x ) { return x + 1; }\n" );

		auto runWithTarget = [&]( const std::string& deployTarget ) {
			dag.clearGraph();
			DagNodeSpec n{};
			n.id = "compile:tc";
			n.kind = NodeKind::CxxCompile;
			n.inputFiles = { src };
			n.outputFiles = { obj };
			n.env = { { "MACOSX_DEPLOYMENT_TARGET", deployTarget } };
			n.requiresGpuOrCompileLock = true;
			n.toolFingerprint = "clang-tc-test";
			n.argv = dag.clangxxBaseArgv();
			n.argv.insert( n.argv.end(), { "-std=c++20", "-O3", "-c", src.string(), "-o", obj.string() } );
			require( bool( dag.addNode( std::move( n ) ) ), "add tc node failed" );
			return dag.execute();
		};
		auto rA = runWithTarget( "15.0" );
		require( bool( rA ) && rA.value().executedNodes == 1u, "tc build A failed" );
		auto rB = runWithTarget( "15.1" );
		require( bool( rB ) && rB.value().executedNodes == 1u && rB.value().casHits == 0u,
				 "toolchain env change MUST invalidate cache and re-execute!" );
	}

	// 8.4 Relative depfile resolved against action workingDir + missing depfile rejected + header shadowing.
	{
		TempWorkspaceGuard ws( "depfile_cwd_shadow" );
		const auto subDir = ws.path( "subproj" );
		const auto baseHdr = subDir / "inc_base" / "val.hpp";
		const auto overDir = subDir / "inc_override";
		const auto src = subDir / "unit.cpp";
		const auto outObj = subDir / "unit.o";
		const auto outDep = subDir / "unit.d";
		std::error_code ec;
		std::filesystem::create_directories( overDir, ec );
		writeFileStrict( baseHdr, "#pragma once\ninline constexpr int kSubVal = 10;\n" );
		writeFileStrict( src, "#include \"val.hpp\"\nint getSubVal() { return kSubVal; }\n" );

		OrraDagEngine dag;
		require( bool( dag.initialize( ws.root, makeIsolatedConfig( ws.root ) ) ), "depfile dag init failed" );

		DagNodeSpec n{};
		n.id = "compile:sub";
		n.kind = NodeKind::CxxCompile;
		n.workingDir = "subproj";
		n.inputFiles = { "subproj/unit.cpp" };
		n.outputFiles = { "subproj/unit.o" };
		n.depfilePath = "unit.d"; // Relative to workingDir!
		n.requiresGpuOrCompileLock = true;
		n.toolFingerprint = "clang-sub-cwd";
		n.argv = dag.clangxxBaseArgv();
		n.argv.insert( n.argv.end(), { "-std=c++20", "-O3", "-Iinc_override", "-Iinc_base", "-MMD", "-MF",
									   "unit.d", "-c", "unit.cpp", "-o", "unit.o" } );
		require( bool( dag.addNode( std::move( n ) ) ), "add sub node failed" );

		auto r1 = dag.execute();
		require( bool( r1 ) && r1.value().executedNodes == 1u, "sub cwd build 1 failed" );

		// Edit relative header discovered under subproj/inc_base -> MUST invalidate!
		writeFileStrict( baseHdr, "#pragma once\ninline constexpr int kSubVal = 20;\n" );
		auto r2 = dag.execute();
		require( bool( r2 ) && r2.value().executedNodes == 1u && r2.value().casHits == 0u,
				 "relative depfile resolved against action workingDir failed to invalidate on header edit!" );

		// Warm CAS restore after deleting BOTH .o and .d must restore .d and preserve affected-file plan!
		std::filesystem::remove( outObj, ec );
		std::filesystem::remove( outDep, ec );
		auto rWarm = dag.execute();
		require( bool( rWarm ) && rWarm.value().executedNodes == 0u && rWarm.value().casHits == 1u,
				 "warm restore failed" );
		require( std::filesystem::exists( outDep, ec ), "warm CAS restore failed to restore depfile!" );
		const std::array<std::string, 1> changedHdr = { "subproj/inc_base/val.hpp" };
		auto plAfter = dag.plan( changedHdr );
		require( bool( plAfter ) && !plAfter.value().affectedNodes.empty(),
				 "plan after warm restore lost discovered header dependency!" );

		// Create a shadowing header earlier in -I (inc_override/val.hpp) -> MUST trigger cache MISS!
		writeFileStrict( overDir / "val.hpp", "#pragma once\ninline constexpr int kSubVal = 99;\n" );
		auto rShadow = dag.execute();
		require( bool( rShadow ) && rShadow.value().executedNodes == 1u && rShadow.value().casHits == 0u,
				 "newly created shadowing header in higher-priority -I dir failed to invalidate cache!" );

		// Missing declared depfile MUST fail loudly with ValidationFailed (never silently commit empty deps!).
		dag.clearGraph();
		DagNodeSpec badDep{};
		badDep.id = "cmd:no_depfile";
		badDep.kind = NodeKind::Custom;
		badDep.depfilePath = ws.path( "missing.d" );
		badDep.argv = { "/usr/bin/true" };
		require( bool( dag.addNode( std::move( badDep ) ) ), "add badDep failed" );
		auto rMissing = dag.execute();
		require( !rMissing && rMissing.error().status == DagStatus::ValidationFailed,
				 "missing declared depfile must fail with ValidationFailed!" );
	}

	// 8.5 Wave-by-wave generated input hashing & enableEarlyCutoff=false genuinely re-runs downstream.
	{
		TempWorkspaceGuard ws( "wave_and_cutoff_off" );
		const auto genHdr = ws.path( "gen/auto_val.hpp" );
		const auto src = ws.path( "src/use_gen.cpp" );
		const auto obj = ws.path( "out/use_gen.o" );
		writeFileStrict( src, "#include \"auto_val.hpp\"\nint readGen() { return kAutoVal; }\n" );

		OrraDagConfig cfg = makeIsolatedConfig( ws.root );
		cfg.enableEarlyCutoff = false;
		OrraDagEngine dag;
		require( bool( dag.initialize( ws.root, cfg ) ), "wave dag init failed" );

		const auto seedFile = ws.path( "seed.txt" );
		writeFileStrict( seedFile, "seed_v1" );

		DagNodeSpec genNode{};
		genNode.id = "gen:hdr";
		genNode.kind = NodeKind::Custom;
		genNode.inputFiles = { seedFile };
		genNode.outputFiles = { genHdr };
		genNode.toolFingerprint = "gen-hdr-v1";
		genNode.inProcessFn = [genHdr]( const DagExecutionContext& ) -> DagResult<engine::fx::Unit> {
			// Intentionally emits IDENTICAL output bytes even when seed.txt changes to test
			// enableEarlyCutoff=false!
			return detail::atomicWriteText( genHdr, "#pragma once\ninline constexpr int kAutoVal = 77;\n" );
		};

		DagNodeSpec useNode{};
		useNode.id = "compile:use_gen";
		useNode.kind = NodeKind::CxxCompile;
		useNode.deps = { "gen:hdr" };
		useNode.inputFiles = { src, genHdr }; // genHdr does NOT exist before Wave 0 runs!
		useNode.outputFiles = { obj };
		useNode.requiresGpuOrCompileLock = true;
		useNode.toolFingerprint = "clang-use-gen";
		useNode.argv = dag.clangxxBaseArgv();
		useNode.argv.insert( useNode.argv.end(), { "-std=c++20", "-O3", "-I" + ws.path( "gen" ).string(), "-c",
												   src.string(), "-o", obj.string() } );

		require( bool( dag.addNode( std::move( genNode ) ) ), "add gen:hdr failed" );
		require( bool( dag.addNode( std::move( useNode ) ) ), "add compile:use_gen failed" );

		auto r1 = dag.execute();
		require( bool( r1 ) && r1.value().executedNodes == 2u,
				 "wave-by-wave generated input failed on clean workspace: " +
					 ( r1 ? "" : r1.error().format() ) );

		// Edit seed.txt -> gen:hdr re-runs with IDENTICAL genHdr output; with enableEarlyCutoff=false,
		// compile:use_gen MUST STILL RE-EXECUTE (not skip via early cutoff!).
		writeFileStrict( seedFile, "seed_v2" );
		auto r2 = dag.execute();
		require( bool( r2 ) && r2.value().executedNodes == 2u && r2.value().earlyCutoffSkips == 0u,
				 "enableEarlyCutoff=false failed to force downstream re-execution!" );
	}

	// 8.6 Atomic immutable RENAME_EXCL tag race, duplicate artifact rejection, GC corrupt-pin abort, symlink
	// checkout!
	{
		TempWorkspaceGuard ws( "cas_tag_gc_sec" );
		OrraDagEngine dag;
		require( bool( dag.initialize( ws.root, makeIsolatedConfig( ws.root ) ) ), "sec dag init failed" );

		const auto f1 = ws.path( "a.bin" );
		writeFileStrict( f1, "payload_one" );
		auto p1 = dag.cas().putFile( f1, "sub/a.bin" );
		require( bool( p1 ), "putFile f1 failed" );

		// Duplicate artifact relPath must be rejected!
		const auto spec =
			dag.versions().makeVersionSpec( 1u, 0u, 0u, "sec", Digest256{}, Digest256{}, 1u, Digest256{} );
		auto dupArtRes = dag.versions().tagVersion(
			"dup-art-tag", spec,
			{ { "sub/a.bin", p1.value().blobDigest, p1.value().sizeBytes, 0644u, "n1" },
			  { "sub/a.bin", p1.value().blobDigest, p1.value().sizeBytes, 0644u, "n2" } } );
		require( !dupArtRes && dupArtRes.error().status == DagStatus::InvalidArgument,
				 "duplicate artifact relPath in tagVersion must be rejected" );

		// Traversal & absolute artifact paths must be rejected!
		auto travRes = dag.versions().tagVersion(
			"trav-tag", spec,
			{ { "../escape.bin", p1.value().blobDigest, p1.value().sizeBytes, 0644u, "n1" } } );
		require( !travRes && travRes.error().status == DagStatus::InvalidArgument,
				 "path traversal in tagVersion must be rejected" );

		// Concurrent immutable tag race: 8 threads race on the same tag; EXACTLY 1 wins!
		std::atomic<uint32_t> winners{ 0u };
		std::atomic<uint32_t> alreadyExists{ 0u };
		std::vector<std::thread> racers;
		for ( int t = 0; t < 8; ++t ) {
			racers.emplace_back( [&]() {
				auto tr = dag.versions().tagVersion(
					"race-immutable-v1", spec,
					{ { "sub/a.bin", p1.value().blobDigest, p1.value().sizeBytes, 0644u, "racer" } }, false );
				if ( tr )
					winners.fetch_add( 1u, std::memory_order_relaxed );
				else if ( tr.error().status == DagStatus::VersionAlreadyExists )
					alreadyExists.fetch_add( 1u, std::memory_order_relaxed );
			} );
		}
		for ( auto& th : racers )
			th.join();
		require( winners.load() == 1u && alreadyExists.load() == 7u,
				 "RENAME_EXCL tag race failed: winners=" + std::to_string( winners.load() ) +
					 ", alreadyExists=" + std::to_string( alreadyExists.load() ) );

		// Symlink inside checkout destination MUST be rejected without escaping!
		const auto outsideDir = ws.path( "outside_secret" );
		const auto checkoutDir = ws.path( "checkout_symlink_trap" );
		std::error_code ec;
		std::filesystem::create_directories( outsideDir, ec );
		std::filesystem::create_directories( checkoutDir, ec );
		std::filesystem::create_directory_symlink( outsideDir, checkoutDir / "sub", ec );
		require( !ec, "failed to create test symlink" );
		auto symRes = dag.versions().materializeVersion( "race-immutable-v1", checkoutDir );
		require( !symRes && symRes.error().status == DagStatus::InvalidArgument,
				 "materializeVersion failed to block symlinked intermediate directory!" );
		require( !std::filesystem::exists( outsideDir / "a.bin", ec ),
				 "symlink escape wrote file outside checkout destination!" );

		// GC MUST abort immediately on ANY corrupt pinned manifest without evicting blobs!
		const std::string unpinnedStr( 4096u, 'U' );
		auto unpDigest = dag.cas().putBytes( std::span<const uint8_t>(
			reinterpret_cast<const uint8_t*>( unpinnedStr.data() ), unpinnedStr.size() ) );
		require( bool( unpDigest ), "put unpinned blob failed" );
		writeFileStrict( ws.path( "versions/corrupt_tag.manifest.bin" ), "CORRUPT_MANIFEST_BYTES" );
		auto badGc = dag.garbageCollect( 0u );
		require( !badGc && badGc.error().status == DagStatus::CasCorrupt,
				 "GC must abort with CasCorrupt when any pinned manifest is corrupt!" );
		require( dag.cas().hasBlob( unpDigest.value() ) && dag.cas().hasBlob( p1.value().blobDigest ),
				 "aborted GC must NOT evict any CAS blobs!" );
	}

	// 8.7 A/B comparator: output equivalence gate, non-zero in-process exit, Codex B20 direction & trial
	// isolation.
	{
		TempWorkspaceGuard ws( "ab_soundness" );
		OrraDagEngine dag;
		require( bool( dag.initialize( ws.root, makeIsolatedConfig( ws.root ) ) ), "ab sec dag init failed" );

		AbBenchConfig cfg{};
		cfg.warmupTrials = 0u;
		cfg.measuredTrials = 4u;
		cfg.maxRegressionPct = 5.0;
		cfg.significanceAlpha = 0.05;
		cfg.verifyOutputEquivalence = true;
		cfg.workRoot = ws.path( "ab_work" );

		// Output mismatch must fail gate when verifyOutputEquivalence=true!
		AbVariantSpec varA{};
		varA.label = "out_a";
		varA.inProcessRunner = []( const std::filesystem::path& dir ) {
			writeFileStrict( dir / "trial_marker.txt", "from_A" );
			return dagOk<AbInProcessTrialOutput>( { Sha256::hashString( "OUT_A" ), 5u, 0 } );
		};
		AbVariantSpec varB{};
		varB.label = "out_b";
		varB.inProcessRunner = []( const std::filesystem::path& dir ) {
			// Prove per-trial isolation: A's marker must NEVER be visible in B's sandbox!
			std::error_code ec;
			if ( std::filesystem::exists( dir / "trial_marker.txt", ec ) ) {
				return dagErr<AbInProcessTrialOutput>( DagStatus::ValidationFailed, "isolation",
													   "stale file leaked across A/B trial dirs" );
			}
			return dagOk<AbInProcessTrialOutput>( { Sha256::hashString( "OUT_B" ), 5u, 0 } );
		};
		auto misRes = dag.abComparator().compare( varA, varB, cfg );
		require( bool( misRes ),
				 "A/B mismatch run errored unexpectedly: " + ( misRes ? "" : misRes.error().format() ) );
		require( !misRes.value().exactOutputMatch && misRes.value().outputEquivalenceViolation &&
					 misRes.value().regressionDetected && !misRes.value().passed(),
				 "verifyOutputEquivalence=true MUST fail the regression gate on output mismatch!" );

		// Non-zero exit code from in-process callback must fail compare() with ExecutionFailed!
		AbVariantSpec varFail{};
		varFail.label = "fail_inproc";
		varFail.inProcessRunner = []( const std::filesystem::path& ) {
			return dagOk<AbInProcessTrialOutput>( { Sha256::hashString( "ERR" ), 3u, 7 } );
		};
		auto failRes = dag.abComparator().compare( varA, varFail, cfg );
		require( !failRes && failRes.error().status == DagStatus::ExecutionFailed &&
					 failRes.error().exitCode == 7,
				 "non-zero in-process A/B callback exitCode must fail with ExecutionFailed!" );

		// Codex B20 counterexample: A = 10x100ms, B = 9x90ms + 1x300ms (Mann-Whitney favors FASTER B, Welch
		// p=0.61). Must NOT declare a statistically significant slowdown!
		const std::vector<double> tA( 10u, 100.0 );
		const std::vector<double> tB = { 90.0, 90.0, 90.0, 90.0, 90.0, 90.0, 90.0, 90.0, 90.0, 300.0 };
		AbComparisonResult dirCheck{};
		OrraAbComparator::evaluateTimings( tA, tB, 0u, 0u, 0u, 0u, 5.0, 0.05, true, true, dirCheck );
		require( dirCheck.welchPValue > 0.5 && dirCheck.mannWhitneyPValue < 0.01 &&
					 !dirCheck.mannWhitneySlowerDirection && !dirCheck.regressionDetected,
				 "Codex B20 directional counterexample falsely triggered slowdown regression gate!" );
	}

	// 8.8 ProcessRunner timeout fires even when child closes stdout/stderr & kills child process group!
	{
		const uint64_t t0 = detail::monotonicNowNs();
		auto tRes =
			ProcessRunner::run( { "/bin/sh", "-c", "exec >/dev/null 2>&1; sleep 30 & wait" }, {}, {}, 150u );
		const double elapsedMs = static_cast<double>( detail::monotonicNowNs() - t0 ) * 1e-6;
		require( !tRes && tRes.error().status == DagStatus::ProcessTimeout,
				 "ProcessRunner failed to time out child with closed stdout/stderr!" );
		require( elapsedMs < 2000.0,
				 "ProcessRunner timeout took too long: " + std::to_string( elapsedMs ) + " ms" );
	}

	std::cout
		<< "  PASS (mid-compile guard, stat ctime, toolchain env key, cwd depfile + shadow header + "
		   "missing depfile, wave hashing + earlyCutoff=false, RENAME_EXCL tag race, GC corrupt-pin abort, "
		   "symlink checkout block, A/B oracle + direction + isolation, ProcessRunner pgid timeout)\n";
}

} // namespace

int main() {
	@autoreleasepool {
		try {
			const std::filesystem::path repoRoot = findRepoRoot();
			std::cout << "OrraDagPipelineBenchTest running on " << detail::hostPlatformFingerprint() << "\n";
			testConfigAndCorePrimitives( repoRoot );
			testFastApfsRepoScan( repoRoot );
			testCxxCompileClonefileAndEarlyCutoff();
			testIncrementalMetalShadersAndBinaryArchive();
			testCrashSafetyVersioningAndGc();
			testStatisticalAbComparator();
			testLivePipelineBenchmarkAndOptionalUe59Baseline( repoRoot );
			testBlindReviewSoundnessRegressions();
			std::cout << "ALL 8 OrraDagPipelineBenchTest SUITES PASSED!\n";
			return 0;
		} catch ( const std::exception& ex ) {
			std::cerr << "FATAL: " << ex.what() << "\n";
			return 1;
		}
	}
}
