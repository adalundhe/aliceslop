#pragma once

#include "Engine/Core/Config.hpp"
#include "Engine/Core/Effect.hpp"

#include <array>
#include <compare>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <functional>
#include <optional>
#include <span>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#if defined( __ARM_FEATURE_CRC32 ) && defined( __ARM_ACLE )
#include <arm_acle.h>
#endif

namespace engine::build {

// Pure C++20 domain types, schema config, Merkle digest, versioning, and A/B contracts
// for OrraMetal's incremental build, shader, cook, bake, version, and test DAG engine.

enum class DagStatus : uint8_t {
	Ok = 0,
	InvalidArgument,
	IoError,
	ConfigError,
	CycleDetected,
	NodeNotFound,
	ExecutionFailed,
	CasCorrupt,
	VersionNotFound,
	VersionAlreadyExists,
	LockFailed,
	AbRegressionDetected,
	ValidationFailed,
	ProcessTimeout,
	Unsupported,
};

[[nodiscard]] constexpr std::string_view dagStatusName( DagStatus status ) noexcept {
	switch ( status ) {
		case DagStatus::Ok:
			return "Ok";
		case DagStatus::InvalidArgument:
			return "InvalidArgument";
		case DagStatus::IoError:
			return "IoError";
		case DagStatus::ConfigError:
			return "ConfigError";
		case DagStatus::CycleDetected:
			return "CycleDetected";
		case DagStatus::NodeNotFound:
			return "NodeNotFound";
		case DagStatus::ExecutionFailed:
			return "ExecutionFailed";
		case DagStatus::CasCorrupt:
			return "CasCorrupt";
		case DagStatus::VersionNotFound:
			return "VersionNotFound";
		case DagStatus::VersionAlreadyExists:
			return "VersionAlreadyExists";
		case DagStatus::LockFailed:
			return "LockFailed";
		case DagStatus::AbRegressionDetected:
			return "AbRegressionDetected";
		case DagStatus::ValidationFailed:
			return "ValidationFailed";
		case DagStatus::ProcessTimeout:
			return "ProcessTimeout";
		case DagStatus::Unsupported:
			return "Unsupported";
	}
	return "Unknown";
}

struct DagError {
	DagStatus status = DagStatus::Ok;
	std::string context{};
	std::string message{};
	int32_t exitCode = 0;

	[[nodiscard]] std::string format() const {
		std::ostringstream oss;
		oss << '[' << dagStatusName( status ) << ']';
		if ( !context.empty() )
			oss << ' ' << context << ':';
		if ( !message.empty() )
			oss << ' ' << message;
		if ( exitCode != 0 )
			oss << " (exit=" << exitCode << ')';
		return oss.str();
	}
};

template <class T> using DagResult = engine::fx::Result<T, DagError>;

template <class T> [[nodiscard]] inline DagResult<T> dagOk( T value ) {
	return DagResult<T>::success( std::move( value ) );
}

template <class T> [[nodiscard]] inline DagResult<T> dagErr( DagError error ) {
	return DagResult<T>::failure( std::move( error ) );
}

template <class T>
[[nodiscard]] inline DagResult<T> dagErr( DagStatus status, std::string context, std::string message,
										  int32_t exitCode = 0 ) {
	return DagResult<T>::failure( DagError{ status, std::move( context ), std::move( message ), exitCode } );
}

struct Digest256 {
	std::array<uint8_t, 32> bytes{};

	[[nodiscard]] constexpr bool operator==( const Digest256& ) const noexcept = default;
	[[nodiscard]] constexpr auto operator<=>( const Digest256& ) const noexcept = default;

	[[nodiscard]] constexpr bool isZero() const noexcept {
		for ( const uint8_t b : bytes ) {
			if ( b != 0u )
				return false;
		}
		return true;
	}

	[[nodiscard]] std::string toHex() const {
		static constexpr char kHex[] = "0123456789abcdef";
		std::string out( 64u, '0' );
		for ( size_t i = 0u; i < bytes.size(); ++i ) {
			out[i * 2u] = kHex[( bytes[i] >> 4u ) & 0x0Fu];
			out[i * 2u + 1u] = kHex[bytes[i] & 0x0Fu];
		}
		return out;
	}

	[[nodiscard]] std::string shortHex( size_t chars = 16u ) const {
		const std::string full = toHex();
		return full.substr( 0u, std::min( chars, full.size() ) );
	}

	[[nodiscard]] static std::optional<Digest256> fromHex( std::string_view hex ) noexcept {
		if ( hex.size() != 64u )
			return std::nullopt;
		auto nibble = []( char ch ) noexcept -> int {
			if ( ch >= '0' && ch <= '9' )
				return ch - '0';
			if ( ch >= 'a' && ch <= 'f' )
				return 10 + ( ch - 'a' );
			if ( ch >= 'A' && ch <= 'F' )
				return 10 + ( ch - 'A' );
			return -1;
		};
		Digest256 out{};
		for ( size_t i = 0u; i < 32u; ++i ) {
			const int hi = nibble( hex[i * 2u] );
			const int lo = nibble( hex[i * 2u + 1u] );
			if ( hi < 0 || lo < 0 )
				return std::nullopt;
			out.bytes[i] = static_cast<uint8_t>( ( hi << 4 ) | lo );
		}
		return out;
	}
};

struct Digest256Hash {
	[[nodiscard]] size_t operator()( const Digest256& d ) const noexcept {
		uint64_t a = 0u;
		uint64_t b = 0u;
		std::memcpy( &a, d.bytes.data(), sizeof( a ) );
		std::memcpy( &b, d.bytes.data() + 8u, sizeof( b ) );
#if defined( __ARM_FEATURE_CRC32 ) && defined( __ARM_ACLE )
		uint32_t h = __crc32cd( 0x9e3779b9u, a );
		h = __crc32cd( h, b );
		return static_cast<size_t>( h );
#else
		uint64_t x = a ^ ( b * 0x9e3779b97f4a7c15ULL );
		x = ( x ^ ( x >> 30 ) ) * 0xbf58476d1ce4e5b9ULL;
		x = ( x ^ ( x >> 27 ) ) * 0x94d049bb133111ebULL;
		return static_cast<size_t>( x ^ ( x >> 31 ) );
#endif
	}
};

enum class NodeKind : uint8_t {
	Source = 0,
	Pch,
	CxxCompile,
	Link,
	ShaderAir,
	ShaderMetallib,
	ShaderBinaryArchive,
	CookAsset,
	ValidateAsset,
	BakeTile,
	Test,
	Custom,
};

[[nodiscard]] constexpr std::string_view nodeKindName( NodeKind kind ) noexcept {
	switch ( kind ) {
		case NodeKind::Source:
			return "source";
		case NodeKind::Pch:
			return "pch";
		case NodeKind::CxxCompile:
			return "cxx_compile";
		case NodeKind::Link:
			return "link";
		case NodeKind::ShaderAir:
			return "shader_air";
		case NodeKind::ShaderMetallib:
			return "shader_metallib";
		case NodeKind::ShaderBinaryArchive:
			return "shader_binary_archive";
		case NodeKind::CookAsset:
			return "cook_asset";
		case NodeKind::ValidateAsset:
			return "validate_asset";
		case NodeKind::BakeTile:
			return "bake_tile";
		case NodeKind::Test:
			return "test";
		case NodeKind::Custom:
			return "custom";
	}
	return "unknown";
}

enum class CacheVolumeKind : uint8_t {
	EnginePch = 0,
	ClangModules = 1,
	ThinLto = 2,
	MetalAir = 3,
	MetalBinaryArchive = 4,
};

[[nodiscard]] constexpr std::string_view cacheVolumeName( CacheVolumeKind kind ) noexcept {
	switch ( kind ) {
		case CacheVolumeKind::EnginePch:
			return "engine_pch";
		case CacheVolumeKind::ClangModules:
			return "clang_modules";
		case CacheVolumeKind::ThinLto:
			return "thin_lto";
		case CacheVolumeKind::MetalAir:
			return "metal_air";
		case CacheVolumeKind::MetalBinaryArchive:
			return "metal_binary_archive";
	}
	return "unknown";
}

struct OrraDagConfig {
	uint32_t schemaVersion = 1u;
	std::string casRootRelPath = "Saved/OrraDag/cas";
	std::string indexRootRelPath = "Saved/OrraDag/index";
	std::string volumesRootRelPath = "Saved/OrraDag/volumes";
	std::string versionsRootRelPath = "Saved/OrraDag/versions";
	std::string abWorkRootRelPath = "Saved/OrraDag/ab";
	std::string jobLockRelPath = "AliceSlop/Saved/UnrealJob.lock";
	double maxCasGib = 32.0;
	uint32_t maxParallelJobs = 18u;
	uint32_t maxHashThreads = 18u;
	bool enableEarlyCutoff = true;
	bool enableApfsClonefile = true;
	bool enablePchVolume = true;
	bool enableClangModulesVolume = true;
	bool enableThinLtoVolume = true;
	bool enableMetalAirVolume = true;
	bool enableMetalBinaryArchive = true;
	bool enableTwoPhaseFlock = true;
	bool verifyCasOnRestore = false;
	uint32_t shaderAbiVersion = 1u;
	uint32_t statCacheMaxEntries = 262144u;
	uint32_t actionCacheMaxEntries = 131072u;
	uint32_t abWarmupTrials = 2u;
	uint32_t abMeasuredTrials = 10u;
	double abMaxRegressionPct = 5.0;
	double abSignificanceAlpha = 0.05;
	uint32_t processTimeoutMs = 120000u;
	std::string compilerPath = "/usr/bin/xcrun";
	std::string defaultCxxStd = "c++20";
	std::string defaultOptFlag = "-O3";
	std::string defaultMetalMathMode = "safe";
	std::string defaultMetalFp32Mode = "fast";

	[[nodiscard]] bool operator==( const OrraDagConfig& ) const = default;

	[[nodiscard]] uint64_t maxCasBytes() const noexcept {
		if ( maxCasGib <= 0.0 )
			return 0ull;
		return static_cast<uint64_t>( maxCasGib * 1024.0 * 1024.0 * 1024.0 );
	}

	[[nodiscard]] static engine::core::ConfigResult<OrraDagConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		OrraDagConfig cfg{};
		cfg.schemaVersion = r.requireSchemaVersion( 1u );
		cfg.casRootRelPath = r.requireString( "cas_root_relpath", false );
		cfg.indexRootRelPath = r.requireString( "index_root_relpath", false );
		cfg.volumesRootRelPath = r.requireString( "volumes_root_relpath", false );
		cfg.versionsRootRelPath = r.requireString( "versions_root_relpath", false );
		cfg.abWorkRootRelPath = r.requireString( "ab_work_root_relpath", false );
		cfg.jobLockRelPath = r.requireString( "job_lock_relpath", false );
		cfg.maxCasGib = r.requireDouble( "max_cas_gib", 0.01, 4096.0 );
		cfg.maxParallelJobs = r.requireUint( "max_parallel_jobs", 1u, 256u );
		cfg.maxHashThreads = r.requireUint( "max_hash_threads", 1u, 256u );
		cfg.enableEarlyCutoff = r.requireBool( "enable_early_cutoff" );
		cfg.enableApfsClonefile = r.requireBool( "enable_apfs_clonefile" );
		cfg.enablePchVolume = r.requireBool( "enable_pch_volume" );
		cfg.enableClangModulesVolume = r.requireBool( "enable_clang_modules_volume" );
		cfg.enableThinLtoVolume = r.requireBool( "enable_thin_lto_volume" );
		cfg.enableMetalAirVolume = r.requireBool( "enable_metal_air_volume" );
		cfg.enableMetalBinaryArchive = r.requireBool( "enable_metal_binary_archive" );
		cfg.enableTwoPhaseFlock = r.requireBool( "enable_two_phase_flock" );
		if ( obj.contains( "verify_cas_on_restore" ) )
			cfg.verifyCasOnRestore = r.requireBool( "verify_cas_on_restore" );
		cfg.shaderAbiVersion = r.requireUint( "shader_abi_version", 1u, 65535u );
		cfg.statCacheMaxEntries = r.requireUint( "stat_cache_max_entries", 1024u, 16777216u );
		cfg.actionCacheMaxEntries = r.requireUint( "action_cache_max_entries", 256u, 16777216u );
		cfg.abWarmupTrials = r.requireUint( "ab_warmup_trials", 0u, 1000u );
		cfg.abMeasuredTrials = r.requireUint( "ab_measured_trials", 2u, 10000u );
		cfg.abMaxRegressionPct = r.requireDouble( "ab_max_regression_pct", 0.0, 500.0 );
		cfg.abSignificanceAlpha = r.requireDouble( "ab_significance_alpha", 1e-6, 0.5 );
		cfg.processTimeoutMs = r.requireUint( "process_timeout_ms", 100u, 3600000u );
		cfg.compilerPath = r.requireString( "compiler_path", false );
		cfg.defaultCxxStd = r.requireString( "default_cxx_std", false );
		cfg.defaultOptFlag = r.requireString( "default_opt_flag", false );
		cfg.defaultMetalMathMode = r.requireString( "default_metal_math_mode", false );
		cfg.defaultMetalFp32Mode = r.requireString( "default_metal_fp32_mode", false );

		if ( r.ok() && cfg.defaultCxxStd != "c++20" && cfg.defaultCxxStd != "c++23" ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "default_cxx_std",
					"expected one of: c++20, c++23" );
		}
		if ( r.ok() && cfg.defaultMetalMathMode != "safe" && cfg.defaultMetalMathMode != "fast" &&
			 cfg.defaultMetalMathMode != "relaxed" ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "default_metal_math_mode",
					"expected one of: safe, fast, relaxed" );
		}
		if ( r.ok() && cfg.defaultMetalFp32Mode != "fast" && cfg.defaultMetalFp32Mode != "precise" ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "default_metal_fp32_mode",
					"expected one of: fast, precise" );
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
				const std::string_view comp = ( sep == std::string::npos )
												  ? std::string_view( rel ).substr( pos )
												  : std::string_view( rel ).substr( pos, sep - pos );
				if ( comp == ".." ) {
					r.fail( engine::core::ConfigErrorCode::RangeViolation, key,
							"relative path must not contain '..' traversal" );
					return;
				}
				if ( sep == std::string::npos )
					break;
				pos = sep + 1u;
			}
		};
		rejectUnsafeRelPath( "cas_root_relpath", cfg.casRootRelPath );
		rejectUnsafeRelPath( "index_root_relpath", cfg.indexRootRelPath );
		rejectUnsafeRelPath( "volumes_root_relpath", cfg.volumesRootRelPath );
		rejectUnsafeRelPath( "versions_root_relpath", cfg.versionsRootRelPath );
		rejectUnsafeRelPath( "ab_work_root_relpath", cfg.abWorkRootRelPath );
		rejectUnsafeRelPath( "job_lock_relpath", cfg.jobLockRelPath );

		if ( auto st = r.finishStrict(); !st )
			return engine::core::configErr<OrraDagConfig>( std::move( st ).error() );
		return engine::core::configOk<OrraDagConfig>( std::move( cfg ) );
	}

	[[nodiscard]] static engine::core::ConfigResult<const OrraDagConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<OrraDagConfig>( "Build/OrraDag" );
	}
};

struct FileStatEntry {
	std::string relPath{};
	uint64_t dev = 0u;
	uint64_t inode = 0u;
	int64_t mtimeSec = 0;
	int64_t mtimeNsec = 0;
	int64_t ctimeSec = 0;
	int64_t ctimeNsec = 0;
	int64_t birthtimeSec = 0;
	int64_t birthtimeNsec = 0;
	uint64_t sizeBytes = 0u;
	uint32_t modeBits = 0u;
	Digest256 contentDigest{};
};

struct ScanStats {
	uint64_t filesScanned = 0u;
	uint64_t dirsScanned = 0u;
	uint64_t statCacheHits = 0u;
	uint64_t sha256HashedFiles = 0u;
	uint64_t totalBytesHashed = 0u;
	double elapsedMs = 0.0;
	Digest256 treeMerkleDigest{};
};

struct DepfileData {
	std::string primaryTarget{};
	std::vector<std::string> dependencies{};
};

struct OutputArtifactRef {
	std::string relPath{};
	Digest256 blobDigest{};
	uint64_t sizeBytes = 0u;
	uint32_t modeBits = 0644u;
};

struct ActionCacheRecord {
	Digest256 baseKey{};
	Digest256 actionKey{};
	Digest256 outputContentDigest{};
	std::vector<OutputArtifactRef> outputs{};
	std::vector<std::string> discoveredDeps{};
	std::vector<std::string> negativeDeps{};
	std::optional<OutputArtifactRef> depfileArtifact{};
	int32_t exitCode = 0;
	uint64_t durationUs = 0u;
	uint64_t timestampUtc = 0u;
	Digest256 stdoutDigest{};
};

struct ProcessResult {
	int32_t exitCode = 0;
	bool timedOut = false;
	uint64_t durationUs = 0u;
	uint64_t peakRssBytes = 0u;
	std::string stdoutText{};
	std::string stderrText{};
};

struct DagExecutionContext {
	std::filesystem::path repoRoot{};
	std::filesystem::path nodeOutputDir{};
	std::string nodeId{};
	const OrraDagConfig* config = nullptr;
};

struct DagNodeSpec {
	std::string id{};
	NodeKind kind = NodeKind::Custom;
	std::vector<std::string> deps{};
	std::vector<std::filesystem::path> inputFiles{};
	std::vector<std::filesystem::path> outputFiles{};
	std::vector<std::string> argv{};
	std::vector<std::pair<std::string, std::string>> env{};
	std::filesystem::path workingDir{};
	std::filesystem::path depfilePath{};
	std::string toolFingerprint{};
	bool requiresGpuOrCompileLock = false;
	bool allowEarlyCutoff = true;
	std::optional<CacheVolumeKind> cacheVolume{};
	std::function<DagResult<engine::fx::Unit>( const DagExecutionContext& )> inProcessFn{};
};

struct DagNodeResult {
	std::string id{};
	NodeKind kind = NodeKind::Custom;
	Digest256 actionKey{};
	Digest256 outputContentDigest{};
	bool cacheHit = false;
	bool earlyCutoffSkip = false;
	bool executed = false;
	bool cachePublished = false;
	bool clonefileRestored = false;
	uint64_t bytesRestored = 0u;
	uint64_t durationUs = 0u;
	uint64_t peakRssBytes = 0u;
	int32_t exitCode = 0;
	std::string stdoutLog{};
	std::string stderrLog{};
};

struct DagPlan {
	std::vector<std::string> topoOrder{};
	std::vector<std::string> affectedNodes{};
	std::vector<std::vector<std::string>> executionWaves{};
	std::vector<std::string> changedFiles{};
	Digest256 graphMerkleDigest{};
};

struct BuildStats {
	uint32_t totalNodes = 0u;
	uint32_t executedNodes = 0u;
	uint32_t casHits = 0u;
	uint32_t earlyCutoffSkips = 0u;
	uint32_t failedNodes = 0u;
	uint32_t clonefileRestores = 0u;
	uint64_t bytesRestored = 0u;
	double hashPhaseMs = 0.0;
	double planPhaseMs = 0.0;
	double execPhaseMs = 0.0;
	double totalMs = 0.0;
	bool lockAcquired = false;
	std::vector<DagNodeResult> nodeResults{};
};

struct CasGcStats {
	uint64_t blobsScanned = 0u;
	uint64_t blobsEvicted = 0u;
	uint64_t pinnedProtected = 0u;
	uint64_t bytesFreed = 0u;
	uint64_t bytesRemaining = 0u;
};

struct BuildVersionSpec {
	uint32_t major = 1u;
	uint32_t minor = 0u;
	uint32_t patch = 0u;
	std::string prerelease{};
	std::string gitCommit{};
	Digest256 dirtyTreeMerkle{};
	Digest256 casRootDigest{};
	uint32_t shaderAbiVersion = 1u;
	Digest256 configSchemaDigest{};
	uint64_t timestampUtc = 0u;
	std::string hostPlatformId{};

	[[nodiscard]] std::string semverString() const {
		std::string s = std::to_string( major ) + "." + std::to_string( minor ) + "." + std::to_string( patch );
		if ( !prerelease.empty() ) {
			s.push_back( '-' );
			s.append( prerelease );
		}
		return s;
	}
};

struct ManifestArtifactEntry {
	std::string relPath{};
	Digest256 blobDigest{};
	uint64_t sizeBytes = 0u;
	uint32_t modeBits = 0644u;
	std::string producingNodeId{};
};

struct BuildManifest {
	std::string tag{};
	BuildVersionSpec version{};
	std::vector<ManifestArtifactEntry> artifacts{};
	Digest256 manifestDigest{};
	uint64_t totalBytes = 0u;
};

struct ManifestDiff {
	std::string tagA{};
	std::string tagB{};
	std::vector<std::string> added{};
	std::vector<std::string> removed{};
	std::vector<std::string> changed{};
	std::vector<std::string> unchanged{};
	int64_t deltaBytes = 0;

	[[nodiscard]] std::string formatSummary() const {
		std::ostringstream oss;
		oss << "Diff " << tagA << " -> " << tagB << ": +" << added.size() << " added, -" << removed.size()
			<< " removed, ~" << changed.size() << " changed, =" << unchanged.size()
			<< " unchanged, deltaBytes=" << deltaBytes;
		return oss.str();
	}
};

struct AbInProcessTrialOutput {
	Digest256 outputDigest{};
	uint64_t artifactBytes = 0u;
	int32_t exitCode = 0;
};

struct AbVariantSpec {
	std::string label{};
	std::string versionTag{};
	std::vector<std::string> commandArgv{};
	std::filesystem::path workingDir{};
	std::vector<std::pair<std::string, std::string>> env{};
	std::filesystem::path outputArtifactPath{};
	std::function<DagResult<AbInProcessTrialOutput>( const std::filesystem::path& sandboxDir )>
		inProcessRunner{};
};

struct AbBenchConfig {
	uint32_t warmupTrials = 2u;
	uint32_t measuredTrials = 10u;
	double maxRegressionPct = 5.0;
	double significanceAlpha = 0.05;
	bool verifyOutputEquivalence = true;
	bool randomizeOrderPerPair = true;
	uint64_t randomSeed = 0x5EED123456789ABCULL;
	std::filesystem::path workRoot{};
};

struct AbTrialSample {
	uint32_t pairIndex = 0u;
	bool isVariantB = false;
	double elapsedMs = 0.0;
	uint64_t peakRssBytes = 0u;
	Digest256 outputDigest{};
	uint64_t artifactBytes = 0u;
	int32_t exitCode = 0;
};

struct AbSummaryStats {
	double meanMs = 0.0;
	double stddevMs = 0.0;
	double minMs = 0.0;
	double p50Ms = 0.0;
	double p95Ms = 0.0;
	double p99Ms = 0.0;
	double maxMs = 0.0;
	uint64_t maxPeakRssBytes = 0u;
	uint64_t artifactBytes = 0u;
};

struct AbComparisonResult {
	std::string labelA{};
	std::string labelB{};
	uint32_t warmupTrials = 0u;
	uint32_t measuredTrials = 0u;
	AbSummaryStats statsA{};
	AbSummaryStats statsB{};
	double deltaMeanMs = 0.0;
	double deltaPct = 0.0;
	double medianDeltaPct = 0.0;
	double speedupAOverB = 1.0;
	double welchT = 0.0;
	double welchDf = 0.0;
	double welchPValue = 1.0;
	double mannWhitneyU = 0.0;
	double mannWhitneyUB = 0.0;
	double mannWhitneyPValue = 1.0;
	bool mannWhitneySlowerDirection = false;
	double ci95LowMs = 0.0;
	double ci95HighMs = 0.0;
	int64_t artifactDeltaBytes = 0;
	bool exactOutputMatch = true;
	bool outputEquivalenceViolation = false;
	bool statisticallySignificant = false;
	bool regressionDetected = false;
	std::vector<AbTrialSample> samples{};

	[[nodiscard]] bool passed() const noexcept { return !regressionDetected && !outputEquivalenceViolation; }

	[[nodiscard]] std::string toJson() const;
	[[nodiscard]] std::string toMarkdownScorecard() const;
};

struct ShaderPrewarmStats {
	uint32_t shadersCompiled = 0u;
	uint32_t shadersCached = 0u;
	uint32_t kernelsPrewarmed = 0u;
	uint64_t metallibBytes = 0u;
	uint64_t archiveBytes = 0u;
	double compileAirMs = 0.0;
	double linkMetallibMs = 0.0;
	double archivePrewarmMs = 0.0;
	double verifyArchiveHitUs = 0.0;
	Digest256 metallibDigest{};
	Digest256 archiveDigest{};
	// Metal prerequisites reported by the compiler, also restored on cache hits.
	std::vector<std::string> compilerInputs;
};

} // namespace engine::build
