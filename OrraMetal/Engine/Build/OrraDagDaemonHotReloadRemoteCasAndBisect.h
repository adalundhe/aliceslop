#pragma once

#include "Engine/Build/OrraDag.h"
#include "Engine/Core/Config.hpp"

#include <array>
#include <compare>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <iomanip>
#include <optional>
#include <span>
#include <sstream>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

namespace engine::build {

// ============================================================================
// Pure C++20 Domain Types & Strict Mirrored Config Schema for:
//   1. Resident macOS kqueue + In-Memory Merkle Build Daemon
//   2. C++20 Explicit Clang Modules (.pcm) & ThinLTO DAG Nodes
//   3. Zero-Restart Live Hot-Reload (.dylib + MTLBinaryArchive + JSON Config)
//   4. Shared Remote CAS Protocol (LZFSE Wire Framing + Speculative Pre-Warm)
//   5. Automated O(log N) OrraDag Bisect Regression Pinpointing
// ============================================================================

enum class DaemonDirtyFlags : uint32_t {
	None = 0u,
	Modified = 1u << 0u,
	Created = 1u << 1u,
	Deleted = 1u << 2u,
	Renamed = 1u << 3u,
};

[[nodiscard]] constexpr DaemonDirtyFlags operator|( DaemonDirtyFlags a, DaemonDirtyFlags b ) noexcept {
	return static_cast<DaemonDirtyFlags>( static_cast<uint32_t>( a ) | static_cast<uint32_t>( b ) );
}

[[nodiscard]] constexpr DaemonDirtyFlags operator&( DaemonDirtyFlags a, DaemonDirtyFlags b ) noexcept {
	return static_cast<DaemonDirtyFlags>( static_cast<uint32_t>( a ) & static_cast<uint32_t>( b ) );
}

inline constexpr DaemonDirtyFlags& operator|=( DaemonDirtyFlags& a, DaemonDirtyFlags b ) noexcept {
	a = a | b;
	return a;
}

[[nodiscard]] constexpr bool hasDirtyFlag( DaemonDirtyFlags flags, DaemonDirtyFlags bit ) noexcept {
	return ( static_cast<uint32_t>( flags ) & static_cast<uint32_t>( bit ) ) != 0u;
}

struct DaemonDirtyEvent {
	std::string path{};
	DaemonDirtyFlags flags = DaemonDirtyFlags::None;
	uint64_t timestampNs = 0u;
	Digest256 newDigest{};

	[[nodiscard]] bool operator==( const DaemonDirtyEvent& ) const = default;
};

struct DaemonAffectedScanResult {
	std::vector<DaemonDirtyEvent> dirtyEvents{};
	std::vector<std::string> affectedNodes{};
	std::vector<std::string> updatedMerklePaths{};
	Digest256 rootMerkleDigest{};
	double scanElapsedMs = 0.0;
	uint64_t filesRehashed = 0u;
	uint64_t dirsRehashed = 0u;
};

// ============================================================================
// C++20 Explicit Clang Modules (.pcm) & ThinLTO DAG Node Contracts
// ============================================================================

struct PcmModuleSpec {
	std::string moduleName{};
	std::filesystem::path headerUnitPath{};
	std::vector<std::string> flags{};
	Digest256 transitiveIncludeDigest{};
	std::filesystem::path outputPcmPath{};
	bool enableThinLtoBitcode = true;
	std::vector<std::string> depModuleNames{};
	std::string compilerFingerprint{};
};

struct PlannedPcmBuildNode {
	std::string nodeId{};
	std::string moduleName{};
	std::filesystem::path headerUnitPath{};
	Digest256 interfaceDigest{};
	Digest256 actionKey{};
	std::filesystem::path outputPcmPath{};
	std::vector<std::string> argv{};
	DagNodeSpec dagNode{};
};

struct ThinLtoCompileSpec {
	std::string nodeId{};
	std::filesystem::path sourcePath{};
	std::filesystem::path outputObjectPath{};
	std::vector<std::pair<std::string, std::filesystem::path>> importedPcms{};
	std::vector<std::pair<std::string, Digest256>> importedModuleInterfaceDigests{};
	std::vector<std::pair<std::string, Digest256>> importedModuleActionKeys{};
	std::vector<std::string> flags{};
	Digest256 transitiveIncludeDigest{};
	std::string compilerFingerprint{};
};

struct ThinLtoLinkSpec {
	std::string nodeId{};
	std::filesystem::path outputBinaryPath{};
	std::vector<std::filesystem::path> objectPaths{};
	std::vector<Digest256> objectDigests{};
	std::filesystem::path ltoCacheDir{};
	std::vector<std::string> flags{};
	bool isSharedDylib = false;
	std::string linkerFingerprint{};
};

struct PlannedThinLtoNode {
	std::string nodeId{};
	Digest256 actionKey{};
	std::filesystem::path ltoCacheDir{};
	std::vector<std::string> argv{};
	DagNodeSpec dagNode{};
};

// ============================================================================
// Zero-Restart Live Hot-Reload Contracts (.dylib, MTLBinaryArchive, JSON)
// ============================================================================

enum HotReloadPatchKind : uint8_t {
	kPatchDylibCode = 0u,
	kPatchMetalBinaryArchive = 1u,
	kPatchJsonConfig = 2u,
};

[[nodiscard]] constexpr std::string_view hotReloadPatchKindName( HotReloadPatchKind kind ) noexcept {
	switch ( kind ) {
		case kPatchDylibCode:
			return "dylib_code";
		case kPatchMetalBinaryArchive:
			return "metal_binary_archive";
		case kPatchJsonConfig:
			return "json_config";
	}
	return "unknown";
}

struct HotReloadTransaction {
	uint64_t generationId = 0u;
	HotReloadPatchKind patchKind = kPatchDylibCode;
	std::filesystem::path artifactPath{};
	Digest256 previousDigest{};
	Digest256 newDigest{};
	std::string symbolExportName{};
	uint64_t appliedAtNs = 0u;
	bool rollbackAvailable = false;

	[[nodiscard]] bool operator==( const HotReloadTransaction& ) const = default;
};

struct DylibReloadRequest {
	std::filesystem::path dylibPath{};
	std::string entrySymbolName{};
	std::string abiSymbolName = "orra_hot_reload_abi_version";
	std::function<DagResult<engine::fx::Unit>( void* entrySymbol )> validator{};
};

struct ShaderArchiveDelta {
	std::vector<std::string> addedShaders{};
	std::vector<std::string> modifiedShaders{};
	std::vector<std::string> removedShaders{};
	std::vector<std::string> unchangedShaders{};
	Digest256 previousArchiveDigest{};
	Digest256 newArchiveDigest{};

	[[nodiscard]] bool hasChanges() const noexcept {
		return !addedShaders.empty() || !modifiedShaders.empty() || !removedShaders.empty();
	}
};

// ============================================================================
// Shared Remote CAS Protocol & Wire Framing Contracts
// ============================================================================

enum class RemoteCasWireCodec : uint32_t {
	Raw = 0u,
	Lzfse = 1u,
};

struct RemoteCasWireHeader {
	uint32_t magic = 0x52434153u; // "RCAS"
	uint32_t version = 1u;
	uint32_t codec = static_cast<uint32_t>( RemoteCasWireCodec::Raw );
	uint32_t payloadCrc32 = 0u;
	uint64_t uncompressedBytes = 0u;
	uint64_t storedBytes = 0u;
	std::array<uint8_t, 32> expectedSha256{};
};
static_assert( sizeof( RemoteCasWireHeader ) == 64u );

struct RemoteCasStats {
	uint64_t remoteHits = 0u;
	uint64_t remoteMisses = 0u;
	uint64_t remoteUploads = 0u;
	uint64_t bytesFetched = 0u;
	uint64_t bytesUploaded = 0u;
	uint64_t dedupSavedBytes = 0u;
	uint64_t corruptRejected = 0u;
	uint64_t prefetchedCount = 0u;

	[[nodiscard]] bool operator==( const RemoteCasStats& ) const noexcept = default;
};

// ============================================================================
// Automated O(log N) OrraDag Bisect Regression Gate & Report Contracts
// ============================================================================

struct BisectMetricGate {
	double maxLatencyRegressionPct = 5.0;
	double welchAlpha = 0.05;
	int64_t maxVramRegressionBytes = 16777216ll;
	double maxFlipRegression = 0.02;
	bool requireZeroCanaryFailures = true;
	uint32_t minSamplesPerRevision = 5u;

	[[nodiscard]] bool operator==( const BisectMetricGate& ) const noexcept = default;
};

struct BisectRevisionMetrics {
	std::string revisionId{};
	std::vector<double> latencySamplesMs{};
	uint64_t vramBytes = 0u;
	double flipError = 0.0;
	uint32_t canaryFailures = 0u;
	uint32_t oslValidationErrors = 0u;
};

struct BisectRevisionVerdict {
	size_t revisionIndex = 0u;
	std::string revisionId{};
	double meanMs = 0.0;
	double stddevMs = 0.0;
	double latencyDeltaPct = 0.0;
	double welchT = 0.0;
	double welchDf = 0.0;
	double welchPValue = 1.0;
	int64_t vramDeltaBytes = 0;
	double flipDelta = 0.0;
	uint32_t canaryFailures = 0u;
	uint32_t oslValidationErrors = 0u;
	bool latencyRegressed = false;
	bool vramRegressed = false;
	bool flipRegressed = false;
	bool canaryFailed = false;
	bool isBad = false;
};

struct BisectReport {
	size_t totalCommits = 0u;
	uint32_t evaluationsRun = 0u;
	size_t firstBadIndex = 0u;
	std::string firstBadRevisionId{};
	double baselineMeanMs = 0.0;
	double firstBadMeanMs = 0.0;
	double pValue = 1.0;
	double flipDelta = 0.0;
	int64_t vramDeltaBytes = 0;
	bool foundRegression = false;
	std::vector<BisectRevisionVerdict> trace{};

	[[nodiscard]] std::string toMarkdown() const {
		std::ostringstream oss;
		oss << std::fixed << std::setprecision( 4 );
		oss << "### OrraDag Bisect Report (" << totalCommits << " commits, " << evaluationsRun
			<< " evaluations)\n";
		if ( !foundRegression ) {
			oss << "- **Status:** PASS (zero regressions detected)\n";
			oss << "- **Baseline Mean (ms):** " << baselineMeanMs << "\n";
			return oss.str();
		}
		oss << "- **Status:** REGRESSION PINPOINTED\n";
		oss << "- **First Bad Revision:** #" << firstBadIndex << " (`" << firstBadRevisionId << "`)\n";
		oss << "- **Baseline -> First Bad Mean (ms):** " << baselineMeanMs << " -> " << firstBadMeanMs << "\n";
		oss << "- **Welch p-value:** " << std::setprecision( 6 ) << pValue << "\n";
		oss << "- **FLIP Delta:** " << std::setprecision( 4 ) << flipDelta << "\n";
		oss << "- **VRAM Delta (bytes):** " << vramDeltaBytes << "\n";
		return oss.str();
	}
};

// ============================================================================
// Strict Mirrored Config Schema (Zero Hardcoded Policy Limits)
// ============================================================================

struct OrraDagFrontierConfig {
	uint32_t schemaVersion = 1u;
	bool enabled = true;

	// Resident macOS kqueue + In-Memory Merkle Daemon caps
	uint32_t kqueueMaxWatchedDirs = 4096u;
	uint32_t kqueueMaxWatchedFiles = 65536u;
	uint32_t kqueueEventBatchCapacity = 512u;
	uint32_t kqueueDebounceMs = 15u;
	uint32_t kqueueDefaultPollTimeoutMs = 5u;

	// C++20 Explicit Clang Modules (.pcm) & ThinLTO DAG caps
	bool enableExplicitPcmModules = true;
	bool enableThinLto = true;
	bool enableEarlyCutoffInterfaceHash = true;
	uint64_t pcmCacheMaxBytes = 2147483648ull;
	uint64_t thinLtoCacheMaxBytes = 4294967296ull;
	uint32_t maxPcmTransitiveDepth = 64u;
	std::string compilerPath = "/usr/bin/xcrun";
	std::string cxxStd = "c++20";
	std::string optFlag = "-O3";

	// Zero-Restart Live Hot-Reload caps
	bool enableHotReloadDylib = true;
	bool enableHotReloadMetalArchive = true;
	bool enableHotReloadJsonConfig = true;
	bool enableApfsClonefileShadow = true;
	uint32_t hotReloadRollbackHistoryDepth = 16u;
	uint32_t hotReloadExpectedAbiVersion = 1u;
	std::string hotReloadShadowRelDir = "Saved/OrraDag/hot_reload_shadow";

	// Shared Remote CAS Protocol caps
	bool enableRemoteCas = true;
	bool enableRemoteCasLzfse = true;
	bool enableRemoteCasPrefetch = true;
	uint32_t remoteCasTimeoutMs = 5000u;
	uint64_t remoteCasMaxBlobBytes = 536870912ull;
	uint32_t remoteCasMaxConcurrency = 16u;
	uint32_t remoteCasPrefetchBatchLimit = 256u;
	uint32_t remoteCasMinCompressBytes = 256u;
	std::string remoteCasEndpointRelPath = "Saved/OrraDag/remote_cas";

	// Automated OrraDag bisect regression gate caps
	double bisectMaxLatencyRegressionPct = 5.0;
	double bisectWelchAlpha = 0.05;
	uint32_t bisectMinSamples = 5u;
	double bisectMaxFlipRegression = 0.02;
	int64_t bisectMaxVramRegressionBytes = 16777216ll;
	bool bisectRequireZeroCanaryFailures = true;
	uint32_t bisectMaxEvaluations = 32u;

	[[nodiscard]] bool operator==( const OrraDagFrontierConfig& ) const = default;

	[[nodiscard]] BisectMetricGate toBisectGate() const noexcept {
		BisectMetricGate gate{};
		gate.maxLatencyRegressionPct = bisectMaxLatencyRegressionPct;
		gate.welchAlpha = bisectWelchAlpha;
		gate.maxVramRegressionBytes = bisectMaxVramRegressionBytes;
		gate.maxFlipRegression = bisectMaxFlipRegression;
		gate.requireZeroCanaryFailures = bisectRequireZeroCanaryFailures;
		gate.minSamplesPerRevision = bisectMinSamples;
		return gate;
	}

	[[nodiscard]] static engine::core::ConfigResult<OrraDagFrontierConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		OrraDagFrontierConfig cfg{};
		cfg.schemaVersion = r.requireSchemaVersion( 1u );
		cfg.enabled = r.requireBool( "enabled" );

		// Generous lower-bounded integer/size readers allow upward overrides without arbitrary ceilings.
		cfg.kqueueMaxWatchedDirs = r.requireUintAtLeast( "kqueue_max_watched_dirs", 1u );
		cfg.kqueueMaxWatchedFiles = r.requireUintAtLeast( "kqueue_max_watched_files", 1u );
		cfg.kqueueEventBatchCapacity = r.requireUintAtLeast( "kqueue_event_batch_capacity", 1u );
		cfg.kqueueDebounceMs = r.requireUintAtLeast( "kqueue_debounce_ms", 0u );
		cfg.kqueueDefaultPollTimeoutMs = r.requireUintAtLeast( "kqueue_default_poll_timeout_ms", 0u );

		cfg.enableExplicitPcmModules = r.requireBool( "enable_explicit_pcm_modules" );
		cfg.enableThinLto = r.requireBool( "enable_thin_lto" );
		cfg.enableEarlyCutoffInterfaceHash = r.requireBool( "enable_early_cutoff_interface_hash" );
		cfg.pcmCacheMaxBytes = static_cast<uint64_t>( r.requireInt64AtLeast( "pcm_cache_max_bytes", 1024ll ) );
		cfg.thinLtoCacheMaxBytes =
			static_cast<uint64_t>( r.requireInt64AtLeast( "thin_lto_cache_max_bytes", 1024ll ) );
		cfg.maxPcmTransitiveDepth = r.requireUintAtLeast( "max_pcm_transitive_depth", 1u );
		cfg.compilerPath = r.requireString( "compiler_path", false );
		cfg.cxxStd = r.requireString( "cxx_std", false );
		cfg.optFlag = r.requireString( "opt_flag", false );

		cfg.enableHotReloadDylib = r.requireBool( "enable_hot_reload_dylib" );
		cfg.enableHotReloadMetalArchive = r.requireBool( "enable_hot_reload_metal_archive" );
		cfg.enableHotReloadJsonConfig = r.requireBool( "enable_hot_reload_json_config" );
		cfg.enableApfsClonefileShadow = r.requireBool( "enable_apfs_clonefile_shadow" );
		cfg.hotReloadRollbackHistoryDepth = r.requireUintAtLeast( "hot_reload_rollback_history_depth", 2u );
		cfg.hotReloadExpectedAbiVersion = r.requireUintAtLeast( "hot_reload_expected_abi_version", 1u );
		cfg.hotReloadShadowRelDir = r.requireString( "hot_reload_shadow_rel_dir", false );

		cfg.enableRemoteCas = r.requireBool( "enable_remote_cas" );
		cfg.enableRemoteCasLzfse = r.requireBool( "enable_remote_cas_lzfse" );
		cfg.enableRemoteCasPrefetch = r.requireBool( "enable_remote_cas_prefetch" );
		cfg.remoteCasTimeoutMs = r.requireUintAtLeast( "remote_cas_timeout_ms", 1u );
		cfg.remoteCasMaxBlobBytes =
			static_cast<uint64_t>( r.requireInt64AtLeast( "remote_cas_max_blob_bytes", 64ll ) );
		cfg.remoteCasMaxConcurrency = r.requireUintAtLeast( "remote_cas_max_concurrency", 1u );
		cfg.remoteCasPrefetchBatchLimit = r.requireUintAtLeast( "remote_cas_prefetch_batch_limit", 1u );
		cfg.remoteCasMinCompressBytes = r.requireUintAtLeast( "remote_cas_min_compress_bytes", 1u );
		cfg.remoteCasEndpointRelPath = r.requireString( "remote_cas_endpoint_relpath", false );

		cfg.bisectMaxLatencyRegressionPct = r.requireDoubleAtLeast( "bisect_max_latency_regression_pct", 0.0 );
		cfg.bisectWelchAlpha = r.requireDouble( "bisect_welch_alpha", 1e-9, 0.5 );
		cfg.bisectMinSamples = r.requireUintAtLeast( "bisect_min_samples", 2u );
		cfg.bisectMaxFlipRegression = r.requireDouble( "bisect_max_flip_regression", 0.0, 1.0 );
		cfg.bisectMaxVramRegressionBytes = r.requireInt64AtLeast( "bisect_max_vram_regression_bytes", 0ll );
		cfg.bisectRequireZeroCanaryFailures = r.requireBool( "bisect_require_zero_canary_failures" );
		cfg.bisectMaxEvaluations = r.requireUintAtLeast( "bisect_max_evaluations", 1u );

		if ( r.ok() && cfg.cxxStd != "c++20" && cfg.cxxStd != "c++23" ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "cxx_std",
					"expected one of: c++20, c++23" );
		}
		if ( r.ok() && ( cfg.optFlag.size() < 2u || cfg.optFlag[0] != '-' || cfg.optFlag[1] != 'O' ) ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "opt_flag",
					"expected Clang optimization flag starting with '-O'" );
		}

		auto rejectUnsafeRelPath = [&]( std::string_view key, const std::string& rel ) {
			if ( !r.ok() )
				return;
			if ( rel.empty() || rel.front() == '/' || rel.front() == '\\' ||
				 rel.find( '\0' ) != std::string::npos ) {
				r.fail( engine::core::ConfigErrorCode::RangeViolation, key,
						"config path must be a non-empty relative path" );
				return;
			}
			size_t pos = 0u;
			while ( pos <= rel.size() ) {
				const size_t sep = rel.find_first_of( "/\\", pos );
				const std::string_view comp = ( sep == std::string_view::npos )
												  ? std::string_view( rel ).substr( pos )
												  : std::string_view( rel ).substr( pos, sep - pos );
				if ( comp == ".." ) {
					r.fail( engine::core::ConfigErrorCode::RangeViolation, key,
							"relative path must not contain '..' traversal" );
					return;
				}
				if ( sep == std::string_view::npos )
					break;
				pos = sep + 1u;
			}
		};
		rejectUnsafeRelPath( "hot_reload_shadow_rel_dir", cfg.hotReloadShadowRelDir );
		rejectUnsafeRelPath( "remote_cas_endpoint_relpath", cfg.remoteCasEndpointRelPath );

		if ( auto st = r.finishStrict(); !st )
			return engine::core::configErr<OrraDagFrontierConfig>( std::move( st ).error() );
		return engine::core::configOk<OrraDagFrontierConfig>( std::move( cfg ) );
	}

	[[nodiscard]] static engine::core::ConfigResult<const OrraDagFrontierConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<OrraDagFrontierConfig>( "Build/OrraDagDaemonHotReloadRemoteCasAndBisect" );
	}
};

} // namespace engine::build
