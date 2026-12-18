#pragma once
#ifndef ORRA_ENGINE_PERSISTENCE_DIAGNOSTICS_ASSET_PROVENANCE_AND_TIME_TRAVEL_REPRO_H_INCLUDED
#define ORRA_ENGINE_PERSISTENCE_DIAGNOSTICS_ASSET_PROVENANCE_AND_TIME_TRAVEL_REPRO_H_INCLUDED

// ============================================================================
// OrraMetal DX Pillars #10 & #11 — Pure C++20 Domain Types, Binary ABI & Config
//   1. End-to-End 5-Stage Asset Provenance Ledger & Omission-Canary Self-Test
//      (SourceAuthored -> Exported -> Imported -> BoundLive -> FinalRendered)
//   2. 1-Click .orrarepro Time-Travel Bug Capsules, Integrity Framing
//      (IEEE-802.3 CRC32 + FIPS 180-4 SHA-256) & Deterministic Bisect Bridge
//
// Zero __OBJC__ dependencies. Engine-only: zero project-specific dependencies.
// Compiles cleanly under both pure C++20 (-x c++) and Objective-C++ (-x objective-c++).
// ============================================================================

#include "Engine/Core/Config.hpp"
#include "Engine/Core/Effect.hpp"
#include "Engine/Persistence/Frontier/Sha256.hpp"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <limits>
#include <optional>
#include <span>
#include <sstream>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

namespace engine::persistence::diagnostics {

using Sha256Digest = engine::persistence::frontier::Sha256Digest;

// ============================================================================
// Immutable Binary ABI Constants (Not Policy Limits)
// ============================================================================

inline constexpr uint32_t kReproCapsuleMagic = 0x5052524Fu; // "ORRP" little-endian
inline constexpr uint32_t kReproCapsuleVersion = 1u;
inline constexpr size_t kReproCapsuleHeaderBytes = 96u;
inline constexpr uint32_t kAssetChannelKindCount = 9u;
inline constexpr uint32_t kPipelineStageCount = 5u;
inline constexpr uint32_t kProvenanceDefectKindCount = 4u;
inline constexpr uint64_t kFnv1aOffsetBasis64 = 14695981039346656037ull;
inline constexpr uint64_t kFnv1aPrime64 = 1099511628211ull;

inline constexpr uint32_t kReproFlagNone = 0u;
inline constexpr uint32_t kReproFlagHasConfigSnapshot = 1u << 0u;
inline constexpr uint32_t kReproFlagHasPresets = 1u << 1u;
inline constexpr uint32_t kReproFlagHasGpuTrap = 1u << 2u;
inline constexpr uint32_t kReproFlagHasPerfettoSummary = 1u << 3u;
inline constexpr uint32_t kReproFlagRingWrapped = 1u << 4u;

// ============================================================================
// Typed Diagnostics Status & Algebraic Result
// ============================================================================

enum class DiagnosticsStatus : uint8_t {
	Ok = 0u,
	Disabled = 1u,
	InvalidArgument = 2u,
	CapacityExceeded = 3u,
	AssetNotFound = 4u,
	SlotNotFound = 5u,
	DuplicateAsset = 6u,
	DuplicateSlot = 7u,
	InvalidMagic = 8u,
	UnsupportedVersion = 9u,
	Truncated = 10u,
	TrailingBytes = 11u,
	HeaderCrcMismatch = 12u,
	PayloadSha256Mismatch = 13u,
	CapsuleTooLarge = 14u,
	IoError = 15u,
	FrameOutOfRange = 16u,
	EmptyCapsule = 17u,
	ReplayDiverged = 18u,
	CanaryFailed = 19u,
	NonFiniteValue = 20u,
};

[[nodiscard]] constexpr std::string_view diagnosticsStatusName( DiagnosticsStatus status ) noexcept {
	switch ( status ) {
		case DiagnosticsStatus::Ok:
			return "Ok";
		case DiagnosticsStatus::Disabled:
			return "Disabled";
		case DiagnosticsStatus::InvalidArgument:
			return "InvalidArgument";
		case DiagnosticsStatus::CapacityExceeded:
			return "CapacityExceeded";
		case DiagnosticsStatus::AssetNotFound:
			return "AssetNotFound";
		case DiagnosticsStatus::SlotNotFound:
			return "SlotNotFound";
		case DiagnosticsStatus::DuplicateAsset:
			return "DuplicateAsset";
		case DiagnosticsStatus::DuplicateSlot:
			return "DuplicateSlot";
		case DiagnosticsStatus::InvalidMagic:
			return "InvalidMagic";
		case DiagnosticsStatus::UnsupportedVersion:
			return "UnsupportedVersion";
		case DiagnosticsStatus::Truncated:
			return "Truncated";
		case DiagnosticsStatus::TrailingBytes:
			return "TrailingBytes";
		case DiagnosticsStatus::HeaderCrcMismatch:
			return "HeaderCrcMismatch";
		case DiagnosticsStatus::PayloadSha256Mismatch:
			return "PayloadSha256Mismatch";
		case DiagnosticsStatus::CapsuleTooLarge:
			return "CapsuleTooLarge";
		case DiagnosticsStatus::IoError:
			return "IoError";
		case DiagnosticsStatus::FrameOutOfRange:
			return "FrameOutOfRange";
		case DiagnosticsStatus::EmptyCapsule:
			return "EmptyCapsule";
		case DiagnosticsStatus::ReplayDiverged:
			return "ReplayDiverged";
		case DiagnosticsStatus::CanaryFailed:
			return "CanaryFailed";
		case DiagnosticsStatus::NonFiniteValue:
			return "NonFiniteValue";
	}
	return "Unknown";
}

struct DiagnosticsError {
	DiagnosticsStatus status = DiagnosticsStatus::InvalidArgument;
	std::string context{};
	std::string message{};

	[[nodiscard]] std::string format() const {
		std::ostringstream oss;
		oss << '[' << diagnosticsStatusName( status ) << ']';
		if ( !context.empty() ) {
			oss << ' ' << context << ':';
		}
		if ( !message.empty() ) {
			oss << ' ' << message;
		}
		return oss.str();
	}
};

template <class T> using DiagnosticsResult = engine::fx::Result<T, DiagnosticsError>;

template <class T> [[nodiscard]] inline DiagnosticsResult<T> diagOk( T value ) {
	return DiagnosticsResult<T>::success( std::move( value ) );
}

template <class T> [[nodiscard]] inline DiagnosticsResult<T> diagErr( DiagnosticsError err ) {
	return DiagnosticsResult<T>::failure( std::move( err ) );
}

template <class T>
[[nodiscard]] inline DiagnosticsResult<T> diagErr( DiagnosticsStatus status, std::string_view context,
												   std::string_view message ) {
	return DiagnosticsResult<T>::failure(
		DiagnosticsError{ status, std::string( context ), std::string( message ) } );
}

// ============================================================================
// 1. Strict Engine-Only Mirrored Config Schema
//    Mirrors: OrraMetal/Engine/Config/Persistence/Diagnostics/
//             asset_provenance_and_time_travel_repro_config.json
// ============================================================================

struct AssetProvenanceAndTimeTravelReproConfig {
	uint32_t schemaVersion = 1u;
	bool enabled = true;
	uint32_t maxTrackedAssets = 4096u;
	uint32_t maxSlotsPerAsset = 256u;
	bool requireOmissionCanaryPass = true;
	uint32_t maxReproRingFrames = 3600u;
	uint32_t maxReproInputEvents = 65536u;
	uint32_t maxReproBreadcrumbs = 4096u;
	uint32_t maxReproCapsuleMiB = 64u;
	bool verifyCrc32AndSha256OnLoad = true;

	[[nodiscard]] constexpr bool operator==( const AssetProvenanceAndTimeTravelReproConfig& ) const noexcept =
		default;

	[[nodiscard]] constexpr uint64_t maxCapsuleBytes() const noexcept {
		return static_cast<uint64_t>( maxReproCapsuleMiB ) * 1024ull * 1024ull;
	}

	[[nodiscard]] constexpr bool isValid() const noexcept {
		return schemaVersion == 1u && maxTrackedAssets >= 1u && maxSlotsPerAsset >= 1u &&
			   maxReproRingFrames >= 1u && maxReproInputEvents >= 1u && maxReproBreadcrumbs >= 1u &&
			   maxReproCapsuleMiB >= 1u;
	}

	[[nodiscard]] static engine::core::ConfigResult<AssetProvenanceAndTimeTravelReproConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		AssetProvenanceAndTimeTravelReproConfig cfg{};
		cfg.schemaVersion = r.requireSchemaVersion( 1u );
		cfg.enabled = r.requireBool( "enabled" );
		cfg.maxTrackedAssets = r.requireUintAtLeast( "max_tracked_assets", 1u );
		cfg.maxSlotsPerAsset = r.requireUintAtLeast( "max_slots_per_asset", 1u );
		cfg.requireOmissionCanaryPass = r.requireBool( "require_omission_canary_pass" );
		cfg.maxReproRingFrames = r.requireUintAtLeast( "max_repro_ring_frames", 1u );
		cfg.maxReproInputEvents = r.requireUintAtLeast( "max_repro_input_events", 1u );
		cfg.maxReproBreadcrumbs = r.requireUintAtLeast( "max_repro_breadcrumbs", 1u );
		cfg.maxReproCapsuleMiB = r.requireUintAtLeast( "max_repro_capsule_mib", 1u );
		cfg.verifyCrc32AndSha256OnLoad = r.requireBool( "verify_crc32_and_sha256_on_load" );
		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<AssetProvenanceAndTimeTravelReproConfig>( std::move( st ).error() );
		}
		return engine::core::configOk<AssetProvenanceAndTimeTravelReproConfig>( std::move( cfg ) );
	}

	[[nodiscard]] static engine::core::ConfigResult<const AssetProvenanceAndTimeTravelReproConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<AssetProvenanceAndTimeTravelReproConfig>(
			"Persistence/Diagnostics/AssetProvenanceAndTimeTravelRepro" );
	}
};

static_assert( engine::core::ConfigSchema<AssetProvenanceAndTimeTravelReproConfig> );

// ============================================================================
// 2. Asset Provenance Ledger Domain Types
// ============================================================================

enum class AssetChannelKind : uint8_t {
	Bone = 0u,
	Blendshape = 1u,
	MaterialSlot = 2u,
	UvChannel = 3u,
	GroomAttribute = 4u,
	TextureMap = 5u,
	ShaderFeature = 6u,
	PhysicsCollider = 7u,
	AudioSocket = 8u,
};

[[nodiscard]] constexpr std::string_view assetChannelKindName( AssetChannelKind kind ) noexcept {
	switch ( kind ) {
		case AssetChannelKind::Bone:
			return "Bone";
		case AssetChannelKind::Blendshape:
			return "Blendshape";
		case AssetChannelKind::MaterialSlot:
			return "MaterialSlot";
		case AssetChannelKind::UvChannel:
			return "UvChannel";
		case AssetChannelKind::GroomAttribute:
			return "GroomAttribute";
		case AssetChannelKind::TextureMap:
			return "TextureMap";
		case AssetChannelKind::ShaderFeature:
			return "ShaderFeature";
		case AssetChannelKind::PhysicsCollider:
			return "PhysicsCollider";
		case AssetChannelKind::AudioSocket:
			return "AudioSocket";
	}
	return "Unknown";
}

enum class PipelineStage : uint8_t {
	SourceAuthored = 0u,
	Exported = 1u,
	Imported = 2u,
	BoundLive = 3u,
	FinalRendered = 4u,
};

[[nodiscard]] constexpr std::string_view pipelineStageName( PipelineStage stage ) noexcept {
	switch ( stage ) {
		case PipelineStage::SourceAuthored:
			return "SourceAuthored";
		case PipelineStage::Exported:
			return "Exported";
		case PipelineStage::Imported:
			return "Imported";
		case PipelineStage::BoundLive:
			return "BoundLive";
		case PipelineStage::FinalRendered:
			return "FinalRendered";
	}
	return "Unknown";
}

enum class ProvenanceDefectKind : uint8_t {
	OmittedAtExport = 0u,
	ExportedButUnused = 1u,
	ImportedButUnbound = 2u,
	OverriddenDownstream = 3u,
};

[[nodiscard]] constexpr std::string_view provenanceDefectKindName( ProvenanceDefectKind kind ) noexcept {
	switch ( kind ) {
		case ProvenanceDefectKind::OmittedAtExport:
			return "OmittedAtExport";
		case ProvenanceDefectKind::ExportedButUnused:
			return "ExportedButUnused";
		case ProvenanceDefectKind::ImportedButUnbound:
			return "ImportedButUnbound";
		case ProvenanceDefectKind::OverriddenDownstream:
			return "OverriddenDownstream";
	}
	return "Unknown";
}

enum class ReportFormat : uint8_t {
	Human = 0u,
	Json = 1u,
};

struct StageBounds3f {
	float minX = 0.0f;
	float minY = 0.0f;
	float minZ = 0.0f;
	float maxX = 0.0f;
	float maxY = 0.0f;
	float maxZ = 0.0f;

	[[nodiscard]] constexpr bool operator==( const StageBounds3f& ) const noexcept = default;

	[[nodiscard]] bool isFinite() const noexcept {
		return std::isfinite( minX ) && std::isfinite( minY ) && std::isfinite( minZ ) &&
			   std::isfinite( maxX ) && std::isfinite( maxY ) && std::isfinite( maxZ );
	}

	[[nodiscard]] bool isValid() const noexcept {
		return isFinite() && minX <= maxX && minY <= maxY && minZ <= maxZ;
	}

	[[nodiscard]] bool isNonDegenerate() const noexcept {
		return isValid() && ( ( maxX - minX ) > 0.0f || ( maxY - minY ) > 0.0f || ( maxZ - minZ ) > 0.0f );
	}
};

static_assert( sizeof( StageBounds3f ) == 24u );
static_assert( alignof( StageBounds3f ) == 4u );
static_assert( std::is_trivially_copyable_v<StageBounds3f> );
static_assert( std::is_standard_layout_v<StageBounds3f> );

struct StageEvidence {
	bool present = false;
	std::string stageTag{};
	uint64_t contentHash64 = 0ull;
	uint32_t elementCount = 0u;
	StageBounds3f bounds{};
	bool hasBounds = false;
	bool nonDegenerateCheckPassed = true;
	bool authorizedOverride = false;
	std::string overrideReason{};
	uint64_t timestampNs = 0ull;
};

struct AssetChannelRecord {
	std::string slotName{};
	AssetChannelKind channelKind = AssetChannelKind::Bone;
	std::array<StageEvidence, kPipelineStageCount> stages{};
};

struct AssetManifest {
	std::string assetId{};
	std::string sourcePath{};
	std::string cookedPath{};
	std::vector<AssetChannelRecord> slots{};
};

struct ProvenanceStageSnapshot {
	PipelineStage stage = PipelineStage::SourceAuthored;
	bool present = false;
	std::string stageTag{};
	uint64_t contentHash64 = 0ull;
	uint32_t elementCount = 0u;
	bool authorizedOverride = false;
	bool nonDegenerateCheckPassed = true;
	std::string overrideReason{};
};

struct ProvenanceDefect {
	std::string assetId{};
	std::string slotName{};
	AssetChannelKind channelKind = AssetChannelKind::Bone;
	ProvenanceDefectKind defectKind = ProvenanceDefectKind::OmittedAtExport;
	PipelineStage failedStage = PipelineStage::Exported;
	uint64_t expectedHash64 = 0ull;
	uint64_t observedHash64 = 0ull;
	uint32_t expectedElementCount = 0u;
	uint32_t observedElementCount = 0u;
	std::string message{};
	std::array<ProvenanceStageSnapshot, kPipelineStageCount> provenanceChain{};
};

struct ProvenanceAuditReport {
	bool passed = false;
	bool canaryRequired = false;
	bool canaryExecuted = false;
	bool canaryPassed = false;
	uint32_t assetsAudited = 0u;
	uint32_t channelsAudited = 0u;
	uint32_t authorizedOverrideCount = 0u;
	std::array<uint32_t, kProvenanceDefectKindCount> defectCountsByKind{};
	std::vector<ProvenanceDefect> defects{};

	[[nodiscard]] uint32_t defectCount( ProvenanceDefectKind kind ) const noexcept {
		return defectCountsByKind[static_cast<size_t>( kind )];
	}
};

struct OmissionCanaryCaseResult {
	std::string caseName{};
	AssetChannelKind channelKind = AssetChannelKind::Bone;
	std::string slotName{};
	ProvenanceDefectKind expectedDefect = ProvenanceDefectKind::OmittedAtExport;
	PipelineStage mutatedStage = PipelineStage::Exported;
	bool caught = false;
	uint32_t defectCountObserved = 0u;
};

struct OmissionCanarySelfTestReport {
	bool passed = false;
	bool baselineClean = false;
	bool caughtOmittedAtExport = false;
	bool caughtExportedButUnused = false;
	bool caughtImportedButUnbound = false;
	bool caughtImportedButNotRendered = false;
	bool caughtOverriddenDownstream = false;
	bool caughtDegenerateFinalRender = false;
	std::vector<OmissionCanaryCaseResult> cases{};
	std::string summary{};
};

// ============================================================================
// 3. Time-Travel Repro Capsule (.orrarepro) Fixed ABI & Domain Types
// ============================================================================

struct OrraReproCapsuleHeader {
	uint32_t magic = kReproCapsuleMagic;
	uint32_t version = kReproCapsuleVersion;
	uint32_t flags = kReproFlagNone;
	uint32_t headerCrc32 = 0u;
	uint64_t rngSeed = 0ull;
	uint64_t fixedDtNs = 0ull;
	uint64_t payloadBytes = 0ull;
	uint32_t frameCount = 0u;
	uint32_t inputEventCount = 0u;
	uint32_t breadcrumbCount = 0u;
	uint32_t gpuDiagEventCount = 0u;
	uint32_t perfettoSpanCount = 0u;
	uint32_t reserved0 = 0u;
	Sha256Digest payloadSha256{};

	[[nodiscard]] constexpr bool operator==( const OrraReproCapsuleHeader& ) const = default;
};

static_assert( sizeof( OrraReproCapsuleHeader ) == kReproCapsuleHeaderBytes );
static_assert( alignof( OrraReproCapsuleHeader ) == 8u );
static_assert( std::is_trivially_copyable_v<OrraReproCapsuleHeader> );
static_assert( std::is_standard_layout_v<OrraReproCapsuleHeader> );
static_assert( offsetof( OrraReproCapsuleHeader, magic ) == 0u );
static_assert( offsetof( OrraReproCapsuleHeader, version ) == 4u );
static_assert( offsetof( OrraReproCapsuleHeader, flags ) == 8u );
static_assert( offsetof( OrraReproCapsuleHeader, headerCrc32 ) == 12u );
static_assert( offsetof( OrraReproCapsuleHeader, rngSeed ) == 16u );
static_assert( offsetof( OrraReproCapsuleHeader, fixedDtNs ) == 24u );
static_assert( offsetof( OrraReproCapsuleHeader, payloadBytes ) == 32u );
static_assert( offsetof( OrraReproCapsuleHeader, frameCount ) == 40u );
static_assert( offsetof( OrraReproCapsuleHeader, inputEventCount ) == 44u );
static_assert( offsetof( OrraReproCapsuleHeader, breadcrumbCount ) == 48u );
static_assert( offsetof( OrraReproCapsuleHeader, gpuDiagEventCount ) == 52u );
static_assert( offsetof( OrraReproCapsuleHeader, perfettoSpanCount ) == 56u );
static_assert( offsetof( OrraReproCapsuleHeader, reserved0 ) == 60u );
static_assert( offsetof( OrraReproCapsuleHeader, payloadSha256 ) == 64u );

struct ReproFrameSnapshotHeader {
	uint64_t frameIndex = 0ull;
	uint64_t simTimeNs = 0ull;
	uint64_t stateHash64 = 0ull;
	uint64_t vramBytes = 0ull;
	float frameTimeMs = 0.0f;
	uint32_t rawStateByteCount = 0u;

	[[nodiscard]] constexpr bool operator==( const ReproFrameSnapshotHeader& ) const noexcept = default;
};

static_assert( sizeof( ReproFrameSnapshotHeader ) == 40u );
static_assert( alignof( ReproFrameSnapshotHeader ) == 8u );
static_assert( std::is_trivially_copyable_v<ReproFrameSnapshotHeader> );
static_assert( std::is_standard_layout_v<ReproFrameSnapshotHeader> );
static_assert( offsetof( ReproFrameSnapshotHeader, frameIndex ) == 0u );
static_assert( offsetof( ReproFrameSnapshotHeader, simTimeNs ) == 8u );
static_assert( offsetof( ReproFrameSnapshotHeader, stateHash64 ) == 16u );
static_assert( offsetof( ReproFrameSnapshotHeader, vramBytes ) == 24u );
static_assert( offsetof( ReproFrameSnapshotHeader, frameTimeMs ) == 32u );
static_assert( offsetof( ReproFrameSnapshotHeader, rawStateByteCount ) == 36u );

enum class ReproInputKind : uint8_t {
	ButtonDown = 0u,
	ButtonUp = 1u,
	AxisMove = 2u,
	PointerDelta = 3u,
	Command = 4u,
	Custom = 5u,
};

[[nodiscard]] constexpr std::string_view reproInputKindName( ReproInputKind kind ) noexcept {
	switch ( kind ) {
		case ReproInputKind::ButtonDown:
			return "ButtonDown";
		case ReproInputKind::ButtonUp:
			return "ButtonUp";
		case ReproInputKind::AxisMove:
			return "AxisMove";
		case ReproInputKind::PointerDelta:
			return "PointerDelta";
		case ReproInputKind::Command:
			return "Command";
		case ReproInputKind::Custom:
			return "Custom";
	}
	return "Unknown";
}

struct ReproInputEvent {
	uint64_t frameIndex = 0ull;
	uint64_t timestampNs = 0ull;
	uint32_t deviceId = 0u;
	uint32_t controlCode = 0u;
	uint8_t inputKind = static_cast<uint8_t>( ReproInputKind::ButtonDown );
	uint8_t modifiers = 0u;
	uint16_t flags = 0u;
	float valueX = 0.0f;
	float valueY = 0.0f;
	uint32_t payloadBits = 0u;

	[[nodiscard]] constexpr bool operator==( const ReproInputEvent& ) const noexcept = default;
};

static_assert( sizeof( ReproInputEvent ) == 40u );
static_assert( alignof( ReproInputEvent ) == 8u );
static_assert( std::is_trivially_copyable_v<ReproInputEvent> );
static_assert( std::is_standard_layout_v<ReproInputEvent> );
static_assert( offsetof( ReproInputEvent, frameIndex ) == 0u );
static_assert( offsetof( ReproInputEvent, timestampNs ) == 8u );
static_assert( offsetof( ReproInputEvent, deviceId ) == 16u );
static_assert( offsetof( ReproInputEvent, controlCode ) == 20u );
static_assert( offsetof( ReproInputEvent, inputKind ) == 24u );
static_assert( offsetof( ReproInputEvent, modifiers ) == 25u );
static_assert( offsetof( ReproInputEvent, flags ) == 26u );
static_assert( offsetof( ReproInputEvent, valueX ) == 28u );
static_assert( offsetof( ReproInputEvent, valueY ) == 32u );
static_assert( offsetof( ReproInputEvent, payloadBits ) == 36u );

enum class GpuDiagTrapKind : uint8_t {
	None = 0u,
	NanOrInfDetected = 1u,
	OutOfBoundsBuffer = 2u,
	ShaderAssertFailed = 3u,
	CommandBufferFault = 4u,
	VramPressureSpike = 5u,
	FenceTimeout = 6u,
};

[[nodiscard]] constexpr std::string_view gpuDiagTrapKindName( GpuDiagTrapKind kind ) noexcept {
	switch ( kind ) {
		case GpuDiagTrapKind::None:
			return "None";
		case GpuDiagTrapKind::NanOrInfDetected:
			return "NanOrInfDetected";
		case GpuDiagTrapKind::OutOfBoundsBuffer:
			return "OutOfBoundsBuffer";
		case GpuDiagTrapKind::ShaderAssertFailed:
			return "ShaderAssertFailed";
		case GpuDiagTrapKind::CommandBufferFault:
			return "CommandBufferFault";
		case GpuDiagTrapKind::VramPressureSpike:
			return "VramPressureSpike";
		case GpuDiagTrapKind::FenceTimeout:
			return "FenceTimeout";
	}
	return "Unknown";
}

struct ReproCapsuleMetadata {
	std::string engineVersion{};
	std::string commitSha{};
	std::string platformTag{};
	std::string capsuleLabel{};
	std::string configSnapshotJson{};
	std::vector<std::string> activePresetStackIds{};
	uint64_t rngSeed = 0ull;
	uint64_t fixedDtNs = 16666667ull;
	uint32_t userFlags = 0u;

	[[nodiscard]] bool operator==( const ReproCapsuleMetadata& ) const = default;
};

struct ReproFrameSnapshot {
	uint64_t frameIndex = 0ull;
	uint64_t simTimeNs = 0ull;
	uint64_t stateHash64 = 0ull;
	std::vector<uint8_t> rawStateBytes{};
	uint64_t vramBytes = 0ull;
	float frameTimeMs = 0.0f;
	bool isKeyframe = true;

	[[nodiscard]] bool operator==( const ReproFrameSnapshot& ) const = default;
};

struct ReproBreadcrumb {
	uint64_t sequence = 0ull;
	uint64_t timestampNs = 0ull;
	uint64_t frameIndex = 0ull;
	uint32_t threadId = 0u;
	uint8_t severity = 0u;
	std::string category{};
	std::string message{};

	[[nodiscard]] bool operator==( const ReproBreadcrumb& ) const = default;
};

struct ReproGpuDiagEvent {
	uint64_t frameIndex = 0ull;
	uint64_t timestampNs = 0ull;
	GpuDiagTrapKind trapKind = GpuDiagTrapKind::None;
	uint32_t dispatchX = 0u;
	uint32_t dispatchY = 0u;
	uint32_t dispatchZ = 0u;
	uint32_t errorCode = 0u;
	std::string passName{};
	std::string shaderFunction{};
	std::string detailMessage{};

	[[nodiscard]] bool operator==( const ReproGpuDiagEvent& ) const = default;
};

struct ReproPerfettoSpanSummary {
	std::string spanName{};
	std::string category{};
	uint32_t invocationCount = 0u;
	double minDurationMs = 0.0;
	double meanDurationMs = 0.0;
	double p95DurationMs = 0.0;
	double maxDurationMs = 0.0;
	double totalDurationMs = 0.0;

	[[nodiscard]] bool operator==( const ReproPerfettoSpanSummary& ) const = default;
};

// ============================================================================
// 4. Deterministic Frame Scrubber & OrraDagBisectEngine Bridge Contracts
// ============================================================================

struct ScrubStepContext {
	uint64_t fromFrameIndex = 0ull;
	uint64_t targetFrameIndex = 0ull;
	uint64_t simTimeNs = 0ull;
	uint64_t fixedDtNs = 0ull;
	uint64_t rngSeed = 0ull;
	std::span<const ReproInputEvent> inputsForTargetFrame{};
};

struct ReplayVerificationReport {
	bool bitExact = false;
	bool diverged = false;
	std::optional<uint64_t> firstDivergentFrame{};
	uint64_t expectedHash64 = 0ull;
	uint64_t observedHash64 = 0ull;
	uint32_t framesVerified = 0u;
	uint32_t totalFramesChecked = 0u;
	std::string detailMessage{};
};

struct ReproBisectSpec {
	std::string targetMetric = "determinism_state_hash";
	uint64_t failingFrameIndex = 0ull;
	std::string capsulePath{};
	std::vector<std::string> presetStackIds{};
	uint64_t rngSeed = 0ull;
	uint64_t fixedDtNs = 16666667ull;
	std::string engineVersion{};
	std::string commitSha{};
	std::string platformTag{};
	uint64_t expectedStateHash64 = 0ull;
	uint64_t observedStateHash64 = 0ull;
	double observedFrameTimeMs = 0.0;
	uint64_t observedVramBytes = 0ull;
	uint32_t gpuTrapCount = 0u;

	// OrraDagBisectEngine::BisectMetricGate compatible thresholds
	double maxLatencyRegressionPct = 5.0;
	double welchAlpha = 0.05;
	int64_t maxVramRegressionBytes = 16777216ll;
	double maxFlipRegression = 0.02;
	bool requireZeroCanaryFailures = true;
	uint32_t minSamplesPerRevision = 5u;
};

} // namespace engine::persistence::diagnostics

#endif // ORRA_ENGINE_PERSISTENCE_DIAGNOSTICS_ASSET_PROVENANCE_AND_TIME_TRAVEL_REPRO_H_INCLUDED
