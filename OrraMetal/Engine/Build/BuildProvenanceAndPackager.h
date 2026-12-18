#pragma once

#include "Engine/Build/MachineLock.hpp"
#include "Engine/Core/Config.hpp"
#include "Engine/Core/Effect.hpp"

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

namespace engine::build {

// ============================================================================
// OrraMetal Native Build Provenance, Incremental Binding Builder &
// Atomic Staged Packager — Pure C++20 Contracts & Mirrored Config Schema
//
// Mirrors:
//   OrraMetal/Engine/Config/Build/build_provenance_and_packager_config.json
// ============================================================================

enum class BuildGuardStatus : uint8_t {
	Ok = 0,
	Disabled,
	InvalidArgument,
	IoError,
	ParseError,
	SymlinkRejected,
	EmptyFileRejected,
	PathTraversalRejected,
	LimitExceeded,
	ConcurrentEditDetected,
	DigestMismatch,
	SignatureMismatch,
	SubprocessFailed,
	SubprocessTimedOut,
	VerificationFailed,
	LockFailed,
};

[[nodiscard]] constexpr std::string_view buildGuardStatusName( BuildGuardStatus status ) noexcept {
	switch ( status ) {
		case BuildGuardStatus::Ok:
			return "Ok";
		case BuildGuardStatus::Disabled:
			return "Disabled";
		case BuildGuardStatus::InvalidArgument:
			return "InvalidArgument";
		case BuildGuardStatus::IoError:
			return "IoError";
		case BuildGuardStatus::ParseError:
			return "ParseError";
		case BuildGuardStatus::SymlinkRejected:
			return "SymlinkRejected";
		case BuildGuardStatus::EmptyFileRejected:
			return "EmptyFileRejected";
		case BuildGuardStatus::PathTraversalRejected:
			return "PathTraversalRejected";
		case BuildGuardStatus::LimitExceeded:
			return "LimitExceeded";
		case BuildGuardStatus::ConcurrentEditDetected:
			return "ConcurrentEditDetected";
		case BuildGuardStatus::DigestMismatch:
			return "DigestMismatch";
		case BuildGuardStatus::SignatureMismatch:
			return "SignatureMismatch";
		case BuildGuardStatus::SubprocessFailed:
			return "SubprocessFailed";
		case BuildGuardStatus::SubprocessTimedOut:
			return "SubprocessTimedOut";
		case BuildGuardStatus::VerificationFailed:
			return "VerificationFailed";
		case BuildGuardStatus::LockFailed:
			return "LockFailed";
	}
	return "Unknown";
}

struct BuildGuardError {
	BuildGuardStatus status = BuildGuardStatus::Ok;
	std::string path{};
	std::string message{};

	[[nodiscard]] std::string format() const {
		std::ostringstream oss;
		oss << '[' << buildGuardStatusName( status ) << ']';
		if ( !path.empty() ) {
			oss << ' ' << path << ':';
		}
		if ( !message.empty() ) {
			oss << ' ' << message;
		}
		return oss.str();
	}
};

template <class T> using BuildGuardResult = engine::fx::Result<T, BuildGuardError>;

template <class T> [[nodiscard]] inline BuildGuardResult<T> buildGuardOk( T value ) {
	return BuildGuardResult<T>::success( std::move( value ) );
}

template <class T> [[nodiscard]] inline BuildGuardResult<T> buildGuardErr( BuildGuardError err ) {
	return BuildGuardResult<T>::failure( std::move( err ) );
}

template <class T>
[[nodiscard]] inline BuildGuardResult<T> buildGuardErr( BuildGuardStatus status, std::string path,
														std::string message ) {
	return BuildGuardResult<T>::failure(
		BuildGuardError{ status, std::move( path ), std::move( message ) } );
}

// ============================================================================
// SHA-256 Digest Value Type (ODR-independent of OrraDag.h)
// ============================================================================

struct BuildDigest256 {
	std::array<uint8_t, 32> bytes{};

	[[nodiscard]] constexpr bool operator==( const BuildDigest256& ) const noexcept = default;
	[[nodiscard]] constexpr auto operator<=>( const BuildDigest256& ) const noexcept = default;

	[[nodiscard]] constexpr bool isZero() const noexcept {
		for ( const uint8_t b : bytes ) {
			if ( b != 0u ) {
				return false;
			}
		}
		return true;
	}

	[[nodiscard]] std::string toHex() const {
		static constexpr char kHex[] = "0123456789abcdef";
		std::string out( 64u, '0' );
		for ( size_t i = 0; i < 32u; ++i ) {
			out[i * 2u] = kHex[bytes[i] >> 4u];
			out[i * 2u + 1u] = kHex[bytes[i] & 0x0Fu];
		}
		return out;
	}

	[[nodiscard]] static std::optional<BuildDigest256> fromHex( std::string_view hex ) noexcept {
		if ( hex.size() != 64u ) {
			return std::nullopt;
		}
		auto hexVal = []( char c ) noexcept -> int {
			if ( c >= '0' && c <= '9' ) {
				return c - '0';
			}
			if ( c >= 'a' && c <= 'f' ) {
				return 10 + ( c - 'a' );
			}
			if ( c >= 'A' && c <= 'F' ) {
				return 10 + ( c - 'A' );
			}
			return -1;
		};
		BuildDigest256 d{};
		for ( size_t i = 0; i < 32u; ++i ) {
			const int hi = hexVal( hex[i * 2u] );
			const int lo = hexVal( hex[i * 2u + 1u] );
			if ( hi < 0 || lo < 0 ) {
				return std::nullopt;
			}
			d.bytes[i] = static_cast<uint8_t>( ( hi << 4 ) | lo );
		}
		return d;
	}
};

// ============================================================================
// Strict Mirrored Config Schema
// ============================================================================

struct BuildProvenanceAndPackagerConfig {
	uint32_t schemaVersion = 1u;
	bool enabled = true;
	std::string lockRelpath = "Saved/OrraMetal/MachineJob.lock";
	std::string compileLockRelpath = "Saved/OrraMetal/Compile.lock";
	std::string guardRecordRelpath = "Saved/OrraMetal/CompileInputs.json";
	std::string buildsDirRelpath = "Saved/OrraMetal/Builds";
	std::vector<std::string> protectedEditorProcesses{ "UnrealEditor", "UnrealEditor-Cmd",
													   "UnrealBuildTool" };
	uint32_t minFreePhysicalGib = 0u;
	size_t maxSingleInputBytes = 16777216u;
	size_t maxTotalSnapshotBytes = 67108864u;
	size_t maxDepfileBytes = 1048576u;
	size_t maxGuardRecordBytes = 1048576u;
	uint32_t bindingParallelJobs = 2u;
	std::string bindingCompilerPath = "/usr/bin/xcrun";
	std::string bindingCxxStd = "c++20";
	std::string bindingOptFlag = "-O2";
	std::string bindingStackSizeHex = "0x10000000";
	uint32_t bindingProcessTimeoutMs = 120000u;
	bool bindingLocalizeSymbols = true;
	bool packagerFullFsync = true;
	bool packagerVerifyStagedDigests = true;
	bool packagerRejectSymlinks = true;
	bool packagerRequireNonEmptyFiles = true;
	std::string packagerReleaseReceiptFilename = "Release.json";
	std::string packagerInventoryFilename = "Content.tsv";

	[[nodiscard]] bool operator==( const BuildProvenanceAndPackagerConfig& ) const = default;

	[[nodiscard]] MachineLockOptions makeMachineLockOptions(
		MachineLockBackend backend = MachineLockBackend::Flock,
		MachineLockClass lockClass = MachineLockClass::Exclusive ) const {
		MachineLockOptions opts{};
		opts.backend = backend;
		opts.lockClass = lockClass;
		opts.protectedProcesses = protectedEditorProcesses;
		opts.minFreePhysicalGib = minFreePhysicalGib;
		return opts;
	}

	[[nodiscard]] static engine::core::ConfigResult<BuildProvenanceAndPackagerConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		BuildProvenanceAndPackagerConfig cfg{};
		cfg.schemaVersion = r.requireSchemaVersion( 1u );
		cfg.enabled = r.requireBool( "enabled" );
		cfg.lockRelpath = r.requireString( "lock_relpath", false );
		cfg.compileLockRelpath = r.requireString( "compile_lock_relpath", false );
		cfg.guardRecordRelpath = r.requireString( "guard_record_relpath", false );
		cfg.buildsDirRelpath = r.requireString( "builds_dir_relpath", false );
		cfg.protectedEditorProcesses =
			r.requireStringVector( "protected_editor_processes", 0u, 128u, false );
		cfg.minFreePhysicalGib = r.requireUint( "min_free_physical_gib", 0u, 1024u );
		cfg.maxSingleInputBytes = r.requireSizeAtLeast( "max_single_input_bytes", 1024u );
		cfg.maxTotalSnapshotBytes = r.requireSizeAtLeast( "max_total_snapshot_bytes", 1024u );
		cfg.maxDepfileBytes = r.requireSizeAtLeast( "max_depfile_bytes", 1024u );
		cfg.maxGuardRecordBytes = r.requireSizeAtLeast( "max_guard_record_bytes", 1024u );
		cfg.bindingParallelJobs = r.requireUint( "binding_parallel_jobs", 1u, 128u );
		cfg.bindingCompilerPath = r.requireString( "binding_compiler_path", false );
		cfg.bindingCxxStd = r.requireString( "binding_cxx_std", false );
		cfg.bindingOptFlag = r.requireString( "binding_opt_flag", false );
		cfg.bindingStackSizeHex = r.requireString( "binding_stack_size_hex", false );
		cfg.bindingProcessTimeoutMs = r.requireUint( "binding_process_timeout_ms", 1000u, 3600000u );
		cfg.bindingLocalizeSymbols = r.requireBool( "binding_localize_symbols" );
		cfg.packagerFullFsync = r.requireBool( "packager_full_fsync" );
		cfg.packagerVerifyStagedDigests = r.requireBool( "packager_verify_staged_digests" );
		cfg.packagerRejectSymlinks = r.requireBool( "packager_reject_symlinks" );
		cfg.packagerRequireNonEmptyFiles = r.requireBool( "packager_require_non_empty_files" );
		cfg.packagerReleaseReceiptFilename =
			r.requireString( "packager_release_receipt_filename", false );
		cfg.packagerInventoryFilename = r.requireString( "packager_inventory_filename", false );

		if ( r.ok() && cfg.maxTotalSnapshotBytes < cfg.maxSingleInputBytes ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "max_total_snapshot_bytes",
					"max_total_snapshot_bytes must be >= max_single_input_bytes" );
		}
		if ( r.ok() && cfg.packagerReleaseReceiptFilename == cfg.packagerInventoryFilename ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "packager_inventory_filename",
					"packager_inventory_filename must differ from packager_release_receipt_filename" );
		}
		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<BuildProvenanceAndPackagerConfig>( std::move( st ).error() );
		}
		return engine::core::configOk<BuildProvenanceAndPackagerConfig>( std::move( cfg ) );
	}

	[[nodiscard]] static engine::core::ConfigResult<const BuildProvenanceAndPackagerConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<BuildProvenanceAndPackagerConfig>( "Build/BuildProvenanceAndPackager" );
	}
};

// ============================================================================
// Provenance Guard Data Contracts
// ============================================================================

struct ProvenanceFileStamp {
	uint64_t dev = 0u;
	uint64_t inode = 0u;
	uint64_t sizeBytes = 0u;
	int64_t mtimeNs = 0;
	int64_t ctimeNs = 0;
	uint32_t modeBits = 0u;

	[[nodiscard]] constexpr bool operator==( const ProvenanceFileStamp& ) const noexcept = default;

	[[nodiscard]] constexpr bool matchesMetadata( const ProvenanceFileStamp& other ) const noexcept {
		return inode == other.inode && sizeBytes == other.sizeBytes && mtimeNs == other.mtimeNs &&
			   ctimeNs == other.ctimeNs;
	}
};

struct ProvenanceFileRecord {
	std::string path{};
	ProvenanceFileStamp stamp{};
	BuildDigest256 sha256{};

	[[nodiscard]] bool operator==( const ProvenanceFileRecord& ) const = default;
};

struct ParsedDepfile {
	std::string target{};
	std::vector<std::string> dependencies{};
	std::vector<std::string> phonyTargets{};
};

enum class ProvenanceFreshnessReason : uint8_t {
	Current = 0,
	MissingRecord,
	ConfigKeyChanged,
	TargetMissing,
	TargetMetadataChanged,
	TargetContentChanged,
	InputSetChanged,
	InputMissing,
	InputMetadataChanged,
	InputContentChanged,
};

[[nodiscard]] constexpr std::string_view
provenanceFreshnessReasonName( ProvenanceFreshnessReason reason ) noexcept {
	switch ( reason ) {
		case ProvenanceFreshnessReason::Current:
			return "Current";
		case ProvenanceFreshnessReason::MissingRecord:
			return "MissingRecord";
		case ProvenanceFreshnessReason::ConfigKeyChanged:
			return "ConfigKeyChanged";
		case ProvenanceFreshnessReason::TargetMissing:
			return "TargetMissing";
		case ProvenanceFreshnessReason::TargetMetadataChanged:
			return "TargetMetadataChanged";
		case ProvenanceFreshnessReason::TargetContentChanged:
			return "TargetContentChanged";
		case ProvenanceFreshnessReason::InputSetChanged:
			return "InputSetChanged";
		case ProvenanceFreshnessReason::InputMissing:
			return "InputMissing";
		case ProvenanceFreshnessReason::InputMetadataChanged:
			return "InputMetadataChanged";
		case ProvenanceFreshnessReason::InputContentChanged:
			return "InputContentChanged";
	}
	return "Unknown";
}

struct ProvenanceCheckResult {
	bool current = false;
	ProvenanceFreshnessReason reason = ProvenanceFreshnessReason::MissingRecord;
	std::string changedPath{};
	std::string detail{};
};

struct TrackedProductRecord {
	std::string productKey{};
	std::string configKey{};
	ProvenanceFileRecord output{};
	std::vector<ProvenanceFileRecord> inputs{};
};

struct BuildSnapshotSpec {
	std::string producer{};
	std::string targetName{};
	std::filesystem::path rootDir{};
	std::filesystem::path outputPath{};
	std::vector<std::filesystem::path> inputPaths{};
	std::vector<std::pair<std::string, std::string>> metadata{};
};

struct SignedBuildSnapshot {
	uint32_t schemaVersion = 1u;
	std::string producer{};
	std::string targetName{};
	ProvenanceFileRecord output{};
	std::vector<ProvenanceFileRecord> inputs{};
	std::vector<std::pair<std::string, std::string>> metadata{};
	BuildDigest256 inputsTreeDigest{};
	BuildDigest256 recordDigest{};
	std::string canonicalJson{};
};

// ============================================================================
// Subprocess & Binding Builder Contracts
// ============================================================================

struct SubprocessSpec {
	std::vector<std::string> argv{};
	std::filesystem::path workingDir{};
	std::vector<std::pair<std::string, std::string>> extraEnv{};
	int inheritedLockFd = -1;
	uint32_t timeoutMs = 120000u;
};

struct SubprocessResult {
	int exitCode = -1;
	int termSignal = 0;
	bool timedOut = false;
	uint64_t durationMs = 0u;
	std::string stdoutText{};
	std::string stderrText{};

	[[nodiscard]] constexpr bool succeeded() const noexcept {
		return !timedOut && termSignal == 0 && exitCode == 0;
	}
};

using CommandRunnerFn = std::function<BuildGuardResult<SubprocessResult>( const SubprocessSpec& )>;

struct BindingUnitSpec {
	std::string name{};
	std::filesystem::path sourcePath{};
	bool isHostUnit = false;
	std::vector<std::string> extraFlags{};
};

enum class BindingUnitStatus : uint8_t {
	UpToDate = 0,
	Compiled,
	CompileFailed,
	LinkFailed,
};

struct BindingUnitResult {
	std::string name{};
	BindingUnitStatus status = BindingUnitStatus::UpToDate;
	std::filesystem::path objectPath{};
	std::filesystem::path depfilePath{};
	std::vector<std::string> dependencies{};
	std::vector<std::string> frameworks{};
	std::vector<std::string> libraries{};
	std::string firstError{};
	std::string stderrText{};
};

struct BindingBuildSpec {
	std::filesystem::path rootDir{};
	std::filesystem::path buildDir{};
	std::filesystem::path outputBinaryPath{};
	std::filesystem::path missingDomainsSourcePath{};
	std::vector<std::filesystem::path> includeDirs{};
	std::vector<std::string> commonFlags{};
	std::vector<std::string> baseFrameworks{};
	std::vector<std::string> baseLibraries{};
	std::vector<BindingUnitSpec> units{};
	std::vector<std::string> knownDomains{};
	std::string configKey{};
	int inheritedLockFd = -1;
	// A diagnostic subset is an explicit request. A lost host or a
	// host-only replacement for a populated catalog is never useful.
	bool allowPartial = false;
	[[nodiscard]] bool accepts( size_t requested, size_t linked, size_t hosts, size_t linkedHosts ) const {
		return linkedHosts == hosts && linked > 0 && ( linked == requested || ( allowPartial && linked > hosts ) );
	}
};

struct BindingBuildReport {
	bool linked = false;
	bool binaryUpdated = false;
	bool preservedPreviousBinary = false;
	uint32_t compiledUnits = 0u;
	uint32_t upToDateUnits = 0u;
	uint32_t failedCompileUnits = 0u;
	uint32_t failedLinkUnits = 0u;
	std::vector<BindingUnitResult> units{};
	std::vector<std::string> resolvedFrameworks{};
	std::vector<std::string> resolvedLibraries{};
	std::vector<std::string> linkedUnits{};
	std::string generatedMissingSource{};
	std::string linkStderr{};
};

// ============================================================================
// Atomic Packager Contracts
// ============================================================================

struct PackageArtifactSpec {
	std::string relPath{};
	std::filesystem::path sourcePath{};
	bool executable = false;
};

struct PackagePublishSpec {
	std::string packageId{};
	std::string versionLabel{};
	std::filesystem::path stagingParentDir{};
	std::filesystem::path installDir{};
	std::vector<PackageArtifactSpec> artifacts{};
	std::vector<std::pair<std::string, std::string>> metadata{};
};

struct PackageInventoryEntry {
	std::string relPath{};
	uint64_t sizeBytes = 0u;
	bool executable = false;
	BuildDigest256 sha256{};
};

struct PackageReceipt {
	uint32_t schemaVersion = 1u;
	std::string packageId{};
	std::string versionLabel{};
	std::string inventoryFilename{};
	BuildDigest256 inventorySha256{};
	BuildDigest256 treeDigestSha256{};
	BuildDigest256 signatureSha256{};
	BuildDigest256 receiptFileSha256{};
	uint64_t totalArtifactBytes = 0u;
	uint32_t artifactCount = 0u;
	std::vector<PackageInventoryEntry> entries{};
	std::vector<std::pair<std::string, std::string>> metadata{};
	std::filesystem::path installedDir{};
	std::filesystem::path receiptPath{};
	std::filesystem::path inventoryPath{};
};

struct PackageVerifyReport {
	bool valid = false;
	uint32_t verifiedFiles = 0u;
	uint64_t verifiedBytes = 0u;
	BuildDigest256 receiptFileSha256{};
	BuildDigest256 signatureSha256{};
	BuildDigest256 inventorySha256{};
	std::string failurePath{};
	std::string failureDetail{};
};

} // namespace engine::build
