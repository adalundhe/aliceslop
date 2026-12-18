#pragma once
#ifndef ORRA_ENGINE_CORE_DIAGNOSTICS_CONFIG_PROVENANCE_AND_WIRING_AUDITOR_H_INCLUDED
#define ORRA_ENGINE_CORE_DIAGNOSTICS_CONFIG_PROVENANCE_AND_WIRING_AUDITOR_H_INCLUDED

// Pure C++20 trivially-copyable PODs, enums, ABI constants, and constexpr name
// helpers for OrraMetal's 6-Layer Config Provenance Tracer, Transactional
// Hot-Reload & Rollback Engine, Live Dead-Wire Signal-Flow Auditor, and
// Mermaid/Graphviz/JSON Topology Exporter.
//
// Zero Objective-C, Metal, or project-specific dependencies. Compiles cleanly
// under both pure C++20 (-x c++) and Objective-C++ (-x objective-c++).

#include <cstddef>
#include <cstdint>
#include <string_view>
#include <type_traits>

namespace engine::core::diagnostics {

// Immutable ABI / sentinel constants (runtime operational capacities load
// strictly from Core/Diagnostics/config_provenance_and_wiring_auditor_config.json).
inline constexpr uint32_t kAuditorSchemaVersion = 1u;
inline constexpr uint32_t kInvalidAuditorIndex = 0xFFFFFFFFu;
inline constexpr uint64_t kInvalidGenerationId = 0ull;
inline constexpr uint32_t kConfigProvenanceLayerCount = 6u;
inline constexpr uint32_t kWiringNodeKindCount = 7u;
inline constexpr uint32_t kWiringDefectKindCount = 6u;

// Canonical PhysicalFieldBus channel names emitted by ingestFromPhysicalFieldBus().
inline constexpr std::string_view kChannelPfbVelocityPressure = "pfb.velocity_pressure";
inline constexpr std::string_view kChannelPfbSurfaceLiquid = "pfb.surface_liquid";
inline constexpr std::string_view kChannelPfbThermalPhase = "pfb.thermal_phase";
inline constexpr std::string_view kChannelPfbPorousSubstrate = "pfb.porous_substrate";
inline constexpr std::string_view kChannelPfbGeometrySdf = "pfb.geometry_sdf";
inline constexpr std::string_view kChannelPfbSpectralIlluminants = "pfb.spectral_illuminants";

// ============================================================================
// 1. 6-Layer Configuration Provenance Precedence (Ascending Precedence Order)
//    Aligned with Engine/Core/Config.hpp overlay resolution semantics.
// ============================================================================

enum class ConfigProvenanceLayer : uint8_t {
	EngineBase = 0u,
	PresetStack = 1u,
	Environment = 2u,
	RegisteredSearchRoot = 3u,
	GameSparseOverride = 4u,
	ProgrammaticRuntimeOverride = 5u,
};

[[nodiscard]] constexpr uint8_t configProvenanceLayerRank( ConfigProvenanceLayer layer ) noexcept {
	return static_cast<uint8_t>( layer );
}

[[nodiscard]] constexpr std::string_view configProvenanceLayerName( ConfigProvenanceLayer layer ) noexcept {
	switch ( layer ) {
		case ConfigProvenanceLayer::EngineBase:
			return "EngineBase";
		case ConfigProvenanceLayer::PresetStack:
			return "PresetStack";
		case ConfigProvenanceLayer::Environment:
			return "Environment";
		case ConfigProvenanceLayer::RegisteredSearchRoot:
			return "RegisteredSearchRoot";
		case ConfigProvenanceLayer::GameSparseOverride:
			return "GameSparseOverride";
		case ConfigProvenanceLayer::ProgrammaticRuntimeOverride:
			return "ProgrammaticRuntimeOverride";
	}
	return "Unknown";
}

// ============================================================================
// 2. Transactional Hot-Reload Diff & Rollback Status Codes
// ============================================================================

enum class ConfigFieldChangeKind : uint8_t {
	Added = 0u,
	Modified = 1u,
	Removed = 2u,
};

[[nodiscard]] constexpr std::string_view configFieldChangeKindName( ConfigFieldChangeKind kind ) noexcept {
	switch ( kind ) {
		case ConfigFieldChangeKind::Added:
			return "Added";
		case ConfigFieldChangeKind::Modified:
			return "Modified";
		case ConfigFieldChangeKind::Removed:
			return "Removed";
	}
	return "Unknown";
}

enum class RollbackStatus : uint8_t {
	Committed = 0u,
	Unchanged = 1u,
	PreservedLiveSnapshot = 2u,
	RolledBack = 3u,
	GenerationNotFound = 4u,
	RollbackFailed = 5u,
	Disabled = 6u,
};

[[nodiscard]] constexpr std::string_view rollbackStatusName( RollbackStatus status ) noexcept {
	switch ( status ) {
		case RollbackStatus::Committed:
			return "Committed";
		case RollbackStatus::Unchanged:
			return "Unchanged";
		case RollbackStatus::PreservedLiveSnapshot:
			return "PreservedLiveSnapshot";
		case RollbackStatus::RolledBack:
			return "RolledBack";
		case RollbackStatus::GenerationNotFound:
			return "GenerationNotFound";
		case RollbackStatus::RollbackFailed:
			return "RollbackFailed";
		case RollbackStatus::Disabled:
			return "Disabled";
	}
	return "Unknown";
}

// ============================================================================
// 3. Live Signal-Flow Wiring Node Kinds, Defect Classes & Severities
// ============================================================================

enum class WiringNodeKind : uint8_t {
	Studio = 0u,
	Subsystem = 1u,
	PhysicalFieldBusPort = 2u,
	EventBusTopic = 3u,
	RenderStage = 4u,
	AutomationChannel = 5u,
	ConfigModule = 6u,
};

[[nodiscard]] constexpr std::string_view wiringNodeKindName( WiringNodeKind kind ) noexcept {
	switch ( kind ) {
		case WiringNodeKind::Studio:
			return "Studio";
		case WiringNodeKind::Subsystem:
			return "Subsystem";
		case WiringNodeKind::PhysicalFieldBusPort:
			return "PhysicalFieldBusPort";
		case WiringNodeKind::EventBusTopic:
			return "EventBusTopic";
		case WiringNodeKind::RenderStage:
			return "RenderStage";
		case WiringNodeKind::AutomationChannel:
			return "AutomationChannel";
		case WiringNodeKind::ConfigModule:
			return "ConfigModule";
	}
	return "Unknown";
}

// Mediating hub nodes connect incoming producer edges to outgoing consumer edges
// on named channels/topics so orphaned producers, starved consumers, equal-priority
// write conflicts, and producer-vs-consumer SI unit mismatches are detected cleanly.
[[nodiscard]] constexpr bool isChannelMediatingNodeKind( WiringNodeKind kind ) noexcept {
	return kind == WiringNodeKind::PhysicalFieldBusPort || kind == WiringNodeKind::EventBusTopic ||
		   kind == WiringNodeKind::AutomationChannel;
}

enum class WiringDefectKind : uint8_t {
	OrphanedProducer = 0u,
	StarvedConsumer = 1u,
	UnarbitratedWriteConflict = 2u,
	SiUnitMismatch = 3u,
	UndampedFeedbackCycle = 4u,
	UnreadConfigKey = 5u,
};

[[nodiscard]] constexpr std::string_view wiringDefectKindName( WiringDefectKind kind ) noexcept {
	switch ( kind ) {
		case WiringDefectKind::OrphanedProducer:
			return "OrphanedProducer";
		case WiringDefectKind::StarvedConsumer:
			return "StarvedConsumer";
		case WiringDefectKind::UnarbitratedWriteConflict:
			return "UnarbitratedWriteConflict";
		case WiringDefectKind::SiUnitMismatch:
			return "SiUnitMismatch";
		case WiringDefectKind::UndampedFeedbackCycle:
			return "UndampedFeedbackCycle";
		case WiringDefectKind::UnreadConfigKey:
			return "UnreadConfigKey";
	}
	return "Unknown";
}

enum class WiringSeverity : uint8_t {
	Info = 0u,
	Warning = 1u,
	Error = 2u,
};

[[nodiscard]] constexpr std::string_view wiringSeverityName( WiringSeverity severity ) noexcept {
	switch ( severity ) {
		case WiringSeverity::Info:
			return "Info";
		case WiringSeverity::Warning:
			return "Warning";
		case WiringSeverity::Error:
			return "Error";
	}
	return "Unknown";
}

// ============================================================================
// 4. Trivially-Copyable Telemetry & Audit Summary PODs
// ============================================================================

struct ProvenanceStatsPod {
	uint32_t trackedKeyCount = 0u;
	uint32_t totalOverrideRecords = 0u;
	uint32_t consumedKeyCount = 0u;
	uint32_t unreadKeyCount = 0u;
	uint32_t droppedKeyCount = 0u;
	uint32_t reserved = 0u;
	uint64_t latestRevision = 0ull;
	uint8_t enabled = 0u;
	uint8_t pad[7]{};
};
static_assert( std::is_trivially_copyable_v<ProvenanceStatsPod> );

struct WiringAuditSummaryPod {
	uint32_t nodeCount = 0u;
	uint32_t activeNodeCount = 0u;
	uint32_t edgeCount = 0u;
	uint32_t activeEdgeCount = 0u;
	uint32_t totalDefectCount = 0u;
	uint32_t orphanedProducerCount = 0u;
	uint32_t starvedConsumerCount = 0u;
	uint32_t unarbitratedWriteConflictCount = 0u;
	uint32_t siUnitMismatchCount = 0u;
	uint32_t undampedFeedbackCycleCount = 0u;
	uint32_t unreadConfigKeyCount = 0u;
	uint32_t dampedCycleCount = 0u;
	uint32_t cyclicSccCount = 0u;
	uint8_t auditorEnabled = 0u;
	uint8_t healthy = 1u;
	uint8_t pad[2]{};
};
static_assert( std::is_trivially_copyable_v<WiringAuditSummaryPod> );

struct PhysicalFieldBusIngestionSummaryPod {
	uint32_t portNodesRegistered = 0u;
	uint32_t activePortCount = 0u;
	uint32_t activeProducerBindings = 0u;
	uint32_t synergyConsumerBindings = 0u;
	uint32_t feedbackReceiverBindings = 0u;
	uint32_t gpuBoundPortCount = 0u;
	uint32_t pressureImpulsePublished = 0u;
	uint32_t surfaceDepositPublished = 0u;
	uint8_t busInitialized = 0u;
	uint8_t auditorEnabled = 0u;
	uint8_t pad[2]{};
};
static_assert( std::is_trivially_copyable_v<PhysicalFieldBusIngestionSummaryPod> );

} // namespace engine::core::diagnostics

#endif // ORRA_ENGINE_CORE_DIAGNOSTICS_CONFIG_PROVENANCE_AND_WIRING_AUDITOR_H_INCLUDED
