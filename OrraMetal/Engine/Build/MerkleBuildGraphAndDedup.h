#pragma once

#include "Engine/Core/Config.hpp"
#include "Engine/Core/Effect.hpp"
#include "Engine/Persistence/Frontier/Sha256.hpp"

#include <algorithm>
#include <array>
#include <compare>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace engine::build::merkle {

// ============================================================================
// Immutable Merkle Input Snapshot, Cross-Build Single-Flight Action
// Deduplication & Content-Addressed Atomic Build Graph Contracts (Pure C++20)
//
// Mirrors:
//   OrraMetal/Engine/Config/Build/merkle_build_graph_and_dedup_config.json
// ============================================================================

using Sha256Bytes = engine::persistence::frontier::Sha256Digest;

enum class MerkleBuildStatus : uint8_t {
	Ok = 0,
	InvalidArgument,
	IoError,
	ConfigError,
	CycleDetected,
	ActionNotFound,
	MissingInput,
	InputChangedMidBuild,
	ActionExecutionFailed,
	SubprocessTimedOut,
	CasMiss,
	CasCorrupt,
	DedupLockFailed,
	DedupWaitTimedOut,
	VerificationFailed,
	OutputMismatch,
};

[[nodiscard]] constexpr std::string_view merkleBuildStatusName( MerkleBuildStatus status ) noexcept {
	switch ( status ) {
		case MerkleBuildStatus::Ok:
			return "Ok";
		case MerkleBuildStatus::InvalidArgument:
			return "InvalidArgument";
		case MerkleBuildStatus::IoError:
			return "IoError";
		case MerkleBuildStatus::ConfigError:
			return "ConfigError";
		case MerkleBuildStatus::CycleDetected:
			return "CycleDetected";
		case MerkleBuildStatus::ActionNotFound:
			return "ActionNotFound";
		case MerkleBuildStatus::MissingInput:
			return "MissingInput";
		case MerkleBuildStatus::InputChangedMidBuild:
			return "InputChangedMidBuild";
		case MerkleBuildStatus::ActionExecutionFailed:
			return "ActionExecutionFailed";
		case MerkleBuildStatus::SubprocessTimedOut:
			return "SubprocessTimedOut";
		case MerkleBuildStatus::CasMiss:
			return "CasMiss";
		case MerkleBuildStatus::CasCorrupt:
			return "CasCorrupt";
		case MerkleBuildStatus::DedupLockFailed:
			return "DedupLockFailed";
		case MerkleBuildStatus::DedupWaitTimedOut:
			return "DedupWaitTimedOut";
		case MerkleBuildStatus::VerificationFailed:
			return "VerificationFailed";
		case MerkleBuildStatus::OutputMismatch:
			return "OutputMismatch";
	}
	return "Unknown";
}

struct MerkleBuildError {
	MerkleBuildStatus status = MerkleBuildStatus::Ok;
	std::string actionId{};
	std::string path{};
	std::string message{};
	int32_t exitCode = 0;

	[[nodiscard]] std::string format() const {
		std::ostringstream oss;
		oss << '[' << merkleBuildStatusName( status ) << ']';
		if ( !actionId.empty() ) {
			oss << " action=" << actionId;
		}
		if ( !path.empty() ) {
			oss << " path=" << path;
		}
		if ( !message.empty() ) {
			oss << ": " << message;
		}
		if ( exitCode != 0 ) {
			oss << " (exit=" << exitCode << ')';
		}
		return oss.str();
	}
};

template <class T> using MerkleBuildResult = engine::fx::Result<T, MerkleBuildError>;

template <class T> [[nodiscard]] inline MerkleBuildResult<T> merkleOk( T value ) {
	return MerkleBuildResult<T>::success( std::move( value ) );
}

template <class T> [[nodiscard]] inline MerkleBuildResult<T> merkleErr( MerkleBuildError error ) {
	return MerkleBuildResult<T>::failure( std::move( error ) );
}

template <class T>
[[nodiscard]] inline MerkleBuildResult<T> merkleErr( MerkleBuildStatus status, std::string actionId,
													 std::string path, std::string message,
													 int32_t exitCode = 0 ) {
	return MerkleBuildResult<T>::failure(
		MerkleBuildError{ status, std::move( actionId ), std::move( path ), std::move( message ), exitCode } );
}

// ============================================================================
// FIPS 180-4 SHA-256 Digest Formatting Utilities
// ============================================================================

[[nodiscard]] inline std::string sha256ToHex( const Sha256Bytes& digest ) {
	static constexpr char kHex[] = "0123456789abcdef";
	std::string out( 64u, '0' );
	for ( size_t i = 0u; i < digest.size(); ++i ) {
		out[i * 2u] = kHex[( digest[i] >> 4u ) & 0x0Fu];
		out[i * 2u + 1u] = kHex[digest[i] & 0x0Fu];
	}
	return out;
}

[[nodiscard]] inline std::optional<Sha256Bytes> sha256FromHex( std::string_view hex ) noexcept {
	if ( hex.size() != 64u ) {
		return std::nullopt;
	}
	auto nibble = []( char ch ) noexcept -> int {
		if ( ch >= '0' && ch <= '9' ) {
			return ch - '0';
		}
		if ( ch >= 'a' && ch <= 'f' ) {
			return 10 + ( ch - 'a' );
		}
		if ( ch >= 'A' && ch <= 'F' ) {
			return 10 + ( ch - 'A' );
		}
		return -1;
	};
	Sha256Bytes out{};
	for ( size_t i = 0u; i < 32u; ++i ) {
		const int hi = nibble( hex[i * 2u] );
		const int lo = nibble( hex[i * 2u + 1u] );
		if ( hi < 0 || lo < 0 ) {
			return std::nullopt;
		}
		out[i] = static_cast<uint8_t>( ( hi << 4 ) | lo );
	}
	return out;
}

[[nodiscard]] constexpr bool isZeroDigest( const Sha256Bytes& digest ) noexcept {
	for ( const uint8_t b : digest ) {
		if ( b != 0u ) {
			return false;
		}
	}
	return true;
}

// ============================================================================
// Strict Mirrored Config Schema
// ============================================================================

struct MerkleBuildGraphAndDedupConfig {
	uint32_t schemaVersion = 1u;
	std::string casRootDir = "Saved/Build/Cas";
	std::string inflightDedupDir = "Saved/Build/InFlightDedup";
	uint32_t maxParallelActions = 8u;
	bool verifyInputDigestsBeforePublish = true;
	bool allowMidBuildEditSingleRerun = true;
	uint32_t maxActionRetriesOnInputChange = 2u;
	bool strictByteIdenticalCasVerify = true;
	uint32_t dedupWaitTimeoutMs = 60000u;

	[[nodiscard]] bool operator==( const MerkleBuildGraphAndDedupConfig& ) const = default;

	[[nodiscard]] static bool hasUnsafePathSegment( std::string_view path ) noexcept {
		for ( const unsigned char ch : path ) {
			if ( ch < 0x20u || ch == '\\' ) {
				return true;
			}
		}
		size_t pos = 0u;
		while ( pos <= path.size() ) {
			const size_t slash = path.find( '/', pos );
			const std::string_view seg =
				( slash == std::string_view::npos ) ? path.substr( pos ) : path.substr( pos, slash - pos );
			if ( seg == ".." ) {
				return true;
			}
			if ( slash == std::string_view::npos ) {
				break;
			}
			pos = slash + 1u;
		}
		return false;
	}

	[[nodiscard]] static engine::core::ConfigResult<MerkleBuildGraphAndDedupConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		MerkleBuildGraphAndDedupConfig cfg{};
		cfg.schemaVersion = r.requireSchemaVersion( 1u );
		cfg.casRootDir = r.requireString( "cas_root_dir", false );
		cfg.inflightDedupDir = r.requireString( "inflight_dedup_dir", false );
		cfg.maxParallelActions = r.requireUint( "max_parallel_actions", 1u, 256u );
		cfg.verifyInputDigestsBeforePublish = r.requireBool( "verify_input_digests_before_publish" );
		cfg.allowMidBuildEditSingleRerun = r.requireBool( "allow_mid_build_edit_single_rerun" );
		cfg.maxActionRetriesOnInputChange = r.requireUint( "max_action_retries_on_input_change", 0u, 16u );
		cfg.strictByteIdenticalCasVerify = r.requireBool( "strict_byte_identical_cas_verify" );
		cfg.dedupWaitTimeoutMs = r.requireUint( "dedup_wait_timeout_ms", 100u, 3600000u );

		if ( r.ok() && hasUnsafePathSegment( cfg.casRootDir ) ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "cas_root_dir",
					"cas_root_dir must not contain '..' traversal, backslashes, or control characters" );
		}
		if ( r.ok() && hasUnsafePathSegment( cfg.inflightDedupDir ) ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "inflight_dedup_dir",
					"inflight_dedup_dir must not contain '..' traversal, backslashes, or control characters" );
		}
		if ( r.ok() && cfg.casRootDir == cfg.inflightDedupDir ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "inflight_dedup_dir",
					"inflight_dedup_dir must differ from cas_root_dir" );
		}

		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<MerkleBuildGraphAndDedupConfig>( std::move( st ).error() );
		}
		return engine::core::configOk<MerkleBuildGraphAndDedupConfig>( std::move( cfg ) );
	}

	[[nodiscard]] static engine::core::ConfigResult<const MerkleBuildGraphAndDedupConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<MerkleBuildGraphAndDedupConfig>( "Build/MerkleBuildGraphAndDedup" );
	}
};

// ============================================================================
// Immutable Merkle Input Snapshot Contracts
// ============================================================================

struct MerkleFileLeaf {
	std::string logicalPath{};
	std::filesystem::path diskPath{};
	uint64_t sizeBytes = 0u;
	Sha256Bytes sha256{};
	std::string sha256Hex{};
	bool executable = false;

	[[nodiscard]] bool operator==( const MerkleFileLeaf& ) const = default;
};

struct MerkleInputSnapshot {
	Sha256Bytes rootHash{};
	std::string rootHex{};
	std::vector<MerkleFileLeaf> leaves{};
	uint32_t treeHeight = 0u;

	[[nodiscard]] bool empty() const noexcept { return leaves.empty(); }
	[[nodiscard]] size_t leafCount() const noexcept { return leaves.size(); }

	[[nodiscard]] const MerkleFileLeaf* findLeaf( std::string_view logicalPath ) const noexcept {
		const auto it = std::lower_bound(
			leaves.begin(), leaves.end(), logicalPath,
			[]( const MerkleFileLeaf& leaf, std::string_view target ) { return leaf.logicalPath < target; } );
		if ( it == leaves.end() || it->logicalPath != logicalPath ) {
			return nullptr;
		}
		return &( *it );
	}

	[[nodiscard]] bool operator==( const MerkleInputSnapshot& ) const = default;
};

// ============================================================================
// Content-Addressed Action Store & Build Graph Contracts
// ============================================================================

enum class BuildActionKind : uint8_t {
	CxxCompile = 0,
	ObjCxxCompile,
	MetalShaderConcat,
	MetalAirCompile,
	MetalLibLink,
	StaticArchive,
	ExecutableLink,
	DynamicLibLink,
	CustomTransform,
};

[[nodiscard]] constexpr std::string_view buildActionKindName( BuildActionKind kind ) noexcept {
	switch ( kind ) {
		case BuildActionKind::CxxCompile:
			return "cxx_compile";
		case BuildActionKind::ObjCxxCompile:
			return "objcxx_compile";
		case BuildActionKind::MetalShaderConcat:
			return "metal_shader_concat";
		case BuildActionKind::MetalAirCompile:
			return "metal_air_compile";
		case BuildActionKind::MetalLibLink:
			return "metallib_link";
		case BuildActionKind::StaticArchive:
			return "static_archive";
		case BuildActionKind::ExecutableLink:
			return "executable_link";
		case BuildActionKind::DynamicLibLink:
			return "dynamic_lib_link";
		case BuildActionKind::CustomTransform:
			return "custom_transform";
	}
	return "unknown";
}

struct BuildActionKey {
	Sha256Bytes digest{};
	std::string hex{};

	[[nodiscard]] bool isZero() const noexcept { return isZeroDigest( digest ); }

	[[nodiscard]] std::string shardPrefixA() const {
		return hex.size() >= 2u ? hex.substr( 0u, 2u ) : std::string( "00" );
	}

	[[nodiscard]] std::string shardPrefixB() const {
		return hex.size() >= 4u ? hex.substr( 2u, 2u ) : std::string( "00" );
	}

	[[nodiscard]] bool operator==( const BuildActionKey& ) const = default;

	[[nodiscard]] std::strong_ordering operator<=>( const BuildActionKey& rhs ) const noexcept {
		if ( const auto cmp = digest <=> rhs.digest; cmp != 0 ) {
			return cmp;
		}
		const int hexCmp = hex.compare( rhs.hex );
		if ( hexCmp < 0 ) {
			return std::strong_ordering::less;
		}
		if ( hexCmp > 0 ) {
			return std::strong_ordering::greater;
		}
		return std::strong_ordering::equal;
	}
};

struct CasOutputEntry {
	std::string logicalPath{};
	uint64_t sizeBytes = 0u;
	Sha256Bytes sha256{};
	std::string sha256Hex{};
	bool executable = false;

	[[nodiscard]] bool operator==( const CasOutputEntry& ) const = default;
};

struct CasArtifactManifest {
	uint32_t schemaVersion = 1u;
	std::string actionId{};
	std::string actionKeyHex{};
	std::string inputSnapshotRootHex{};
	std::string toolDigest{};
	std::vector<CasOutputEntry> outputs{};
	Sha256Bytes outputsTreeSha256{};
	std::string outputsTreeHex{};
	std::filesystem::path casEntryDir{};

	[[nodiscard]] const CasOutputEntry* findOutput( std::string_view logicalPath ) const noexcept {
		const auto it = std::lower_bound(
			outputs.begin(), outputs.end(), logicalPath,
			[]( const CasOutputEntry& entry, std::string_view target ) { return entry.logicalPath < target; } );
		if ( it == outputs.end() || it->logicalPath != logicalPath ) {
			return nullptr;
		}
		return &( *it );
	}

	[[nodiscard]] bool operator==( const CasArtifactManifest& ) const = default;
};

struct ActionExecutionContext {
	std::string actionId{};
	BuildActionKey actionKey{};
	std::filesystem::path workspaceRoot{};
	std::filesystem::path outputRoot{};
	std::filesystem::path sandboxOutputDir{};
	std::vector<MerkleFileLeaf> pinnedInputs{};
	std::vector<std::string> commandLine{};
	std::vector<std::string> declaredOutputs{};
	std::vector<std::pair<std::string, std::string>> envVars{};
	uint32_t attemptIndex = 0u;

	[[nodiscard]] const MerkleFileLeaf* findPinnedInput( std::string_view logicalPath ) const noexcept {
		const auto it = std::lower_bound(
			pinnedInputs.begin(), pinnedInputs.end(), logicalPath,
			[]( const MerkleFileLeaf& leaf, std::string_view target ) { return leaf.logicalPath < target; } );
		if ( it == pinnedInputs.end() || it->logicalPath != logicalPath ) {
			return nullptr;
		}
		return &( *it );
	}

	[[nodiscard]] std::filesystem::path sandboxOutputPath( std::string_view logicalPath ) const {
		return sandboxOutputDir / std::filesystem::path( logicalPath );
	}
};

struct ActionRunnerResult {
	int32_t exitCode = 0;
	int32_t termSignal = 0;
	bool timedOut = false;
	std::string stdoutText{};
	std::string stderrText{};

	[[nodiscard]] constexpr bool succeeded() const noexcept {
		return !timedOut && termSignal == 0 && exitCode == 0;
	}
};

using ActionRunnerFn = std::function<MerkleBuildResult<ActionRunnerResult>( const ActionExecutionContext& )>;

struct BuildActionSpec {
	std::string actionId{};
	BuildActionKind kind = BuildActionKind::CustomTransform;
	std::string toolDigest{};
	std::vector<std::string> commandLine{};
	std::string envFingerprint{};
	std::vector<std::pair<std::string, std::string>> envVars{};
	std::vector<std::string> declaredInputs{};
	std::vector<std::string> declaredOutputs{};
	std::vector<std::string> dependencies{};
	bool executableOutput = false;
	uint32_t timeoutMs = 120000u;
	ActionRunnerFn customRunner{};
};

struct BuildGraphSpec {
	std::vector<BuildActionSpec> actions{};
};

enum class ActionCacheDisposition : uint8_t {
	ExecutedFresh = 0,
	CasHitImmediate,
	DedupWaitHit,
	ExecutedAfterMidBuildEditRerun,
};

[[nodiscard]] constexpr std::string_view
actionCacheDispositionName( ActionCacheDisposition disposition ) noexcept {
	switch ( disposition ) {
		case ActionCacheDisposition::ExecutedFresh:
			return "ExecutedFresh";
		case ActionCacheDisposition::CasHitImmediate:
			return "CasHitImmediate";
		case ActionCacheDisposition::DedupWaitHit:
			return "DedupWaitHit";
		case ActionCacheDisposition::ExecutedAfterMidBuildEditRerun:
			return "ExecutedAfterMidBuildEditRerun";
	}
	return "Unknown";
}

struct ActionExecutionOutcome {
	std::string actionId{};
	BuildActionKey initialActionKey{};
	BuildActionKey finalActionKey{};
	ActionCacheDisposition disposition = ActionCacheDisposition::ExecutedFresh;
	uint32_t executionAttempts = 0u;
	uint32_t midBuildEditReruns = 0u;
	bool inputChangedMidBuild = false;
	std::vector<std::string> changedInputPaths{};
	CasArtifactManifest manifest{};
	std::vector<std::filesystem::path> materializedOutputs{};
	uint64_t durationUs = 0u;
	uint64_t dedupWaitUs = 0u;
};

struct BuildExecutionRequest {
	std::filesystem::path workspaceRoot{};
	std::filesystem::path outputRoot{};
	std::filesystem::path casRootOverride{};
	std::filesystem::path dedupDirOverride{};
	uint32_t maxParallelOverride = 0u;
};

struct BuildExecutionReport {
	MerkleInputSnapshot initialSnapshot{};
	std::vector<std::string> topologicalOrder{};
	std::vector<ActionExecutionOutcome> outcomes{};
	uint32_t effectiveParallelism = 1u;
	uint32_t totalActions = 0u;
	uint32_t executedFreshCount = 0u;
	uint32_t casHitCount = 0u;
	uint32_t dedupWaitHitCount = 0u;
	uint32_t midBuildEditRerunCount = 0u;
	uint32_t totalExecutionAttempts = 0u;
	uint64_t totalDurationUs = 0u;

	[[nodiscard]] const ActionExecutionOutcome* findOutcome( std::string_view actionId ) const noexcept {
		for ( const auto& outcome : outcomes ) {
			if ( outcome.actionId == actionId ) {
				return &outcome;
			}
		}
		return nullptr;
	}
};

// ============================================================================
// Serial-vs-Parallel Byte-Identity Parity Contracts
// ============================================================================

struct OutputParityEntry {
	std::string logicalPath{};
	uint64_t serialSizeBytes = 0u;
	uint64_t parallelSizeBytes = 0u;
	Sha256Bytes serialSha256{};
	Sha256Bytes parallelSha256{};
	bool byteIdentical = false;
};

struct SerialParallelParityReport {
	bool byteIdentical = false;
	uint32_t comparedOutputCount = 0u;
	uint64_t comparedTotalBytes = 0u;
	std::string serialSnapshotRootHex{};
	std::string parallelSnapshotRootHex{};
	std::vector<OutputParityEntry> entries{};
	std::string firstMismatchDetail{};
	BuildExecutionReport serialReport{};
	BuildExecutionReport parallelReport{};
};

// ============================================================================
// Generic Multi-Target Application & ShaderLib Recipe Contracts
// (100% Engine-Generic — Zero Hardcoded Application/Project File Lists)
// ============================================================================

enum class TranslationUnitLanguage : uint8_t {
	Cxx20 = 0,
	ObjCxx20 = 1,
};

struct TranslationUnitSpec {
	std::string unitName{};
	std::string sourceRelPath{};
	std::vector<std::string> headerDeps{};
	TranslationUnitLanguage language = TranslationUnitLanguage::Cxx20;
	std::vector<std::string> extraFlags{};
	std::string objectRelPath{};
};

struct ShaderLibrarySpec {
	std::string libraryName{};
	std::vector<std::string> metalSourceRelPaths{};
	std::vector<std::string> metalHeaderDeps{};
	std::string concatenatedMetalRelPath{};
	std::string airRelPath{};
	std::string metallibRelPath{};
	std::vector<std::string> metalFlags{};
	std::string metalToolPath = "/usr/bin/xcrun";
	std::string toolDigest{};
};

enum class LinkTargetKind : uint8_t {
	Executable = 0,
	StaticArchive = 1,
	DynamicLibrary = 2,
};

struct ApplicationBuildRecipeSpec {
	std::string targetName{};
	std::string buildOutputPrefix = "build";
	std::string outputBinaryRelPath{};
	LinkTargetKind linkKind = LinkTargetKind::Executable;

	std::string compilerPath = "/usr/bin/xcrun";
	std::string archiverPath = "/usr/bin/ar";
	std::string cxxToolDigest = "toolchain.cxx20.v1";
	std::string linkerToolDigest = "toolchain.link.v1";
	std::string shaderToolDigest = "toolchain.metal.v1";
	std::string envFingerprint = "env.default.v1";
	std::string cxxStd = "c++20";
	std::string optFlag = "-O2";
	std::vector<std::string> includeDirs{};
	std::vector<std::string> commonCxxFlags{};
	std::vector<std::string> commonLinkFlags{};
	std::vector<std::string> frameworks{};
	std::vector<std::string> libraries{};

	std::vector<TranslationUnitSpec> translationUnits{};
	std::vector<ShaderLibrarySpec> shaderLibraries{};

	// Optional runner overrides (when null, uses native posix_spawn toolchain invocations;
	// shader concatenation always executes deterministically in-process unless overridden).
	ActionRunnerFn cxxCompileRunner{};
	ActionRunnerFn shaderConcatRunner{};
	ActionRunnerFn shaderAirRunner{};
	ActionRunnerFn shaderMetallibRunner{};
	ActionRunnerFn linkRunner{};
};

struct ApplicationBuildRecipeResult {
	BuildGraphSpec graph{};
	std::vector<std::string> tuActionIds{};
	std::vector<std::string> shaderConcatActionIds{};
	std::vector<std::string> shaderAirActionIds{};
	std::vector<std::string> shaderMetallibActionIds{};
	std::string linkActionId{};
	std::string outputBinaryRelPath{};
	std::vector<std::string> outputMetallibRelPaths{};
};

} // namespace engine::build::merkle
