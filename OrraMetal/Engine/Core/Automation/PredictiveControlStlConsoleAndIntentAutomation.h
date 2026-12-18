#pragma once
#ifndef ORRA_ENGINE_CORE_AUTOMATION_PREDICTIVE_CONTROL_STL_CONSOLE_AND_INTENT_AUTOMATION_H_INCLUDED
#define ORRA_ENGINE_CORE_AUTOMATION_PREDICTIVE_CONTROL_STL_CONSOLE_AND_INTENT_AUTOMATION_H_INCLUDED

// Pure C++20 trivially-copyable PODs, enums, wire codecs, and snapshot contracts
// for OrraMetal's Predictive Control, Signal Temporal Logic (STL/CEP),
// Lexicographic Null-Space Constraint Arbitration, Signal-Flow Stability Analyzer,
// Console Automation (Read/Touch/Latch/Write/Trim + RDP Curve Thinning),
// MIDI 2.0 UMP / GrandMA3 Show-File Import, Authoritative Networked Master Cues,
// Auto-DP/Auto-Scout QA Bot, and "Directing by Intent" Semantic Macro Expander.
//
// Composes cleanly with Engine/Core/Automation/UniversalAutomationDirector.h.
// Zero Objective-C, Metal, or Game dependencies.

#include "Engine/Core/Automation/UniversalAutomationDirector.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <string_view>
#include <type_traits>

namespace engine::core::automation {

// ABI wire constants & structural POD capacities for trivially-copyable snapshots.
// Runtime operational capacities load strictly from JSON config (never hard-coded here).
inline constexpr uint32_t kPredictiveSnapshotMagic = 0x5041524Fu; // 'ORAP'
inline constexpr uint16_t kPredictiveSnapshotVersion = 1u;
inline constexpr uint32_t kMaxCoupledConstraintTerms = 4u;
inline constexpr uint32_t kSnapshotMaxMpcChannels = 32u;
inline constexpr uint32_t kSnapshotMaxStlMonitors = 32u;
inline constexpr uint32_t kSnapshotMaxStlSignals = 16u;
inline constexpr uint32_t kSnapshotMaxStlRingSamples = 256u;
inline constexpr uint32_t kSnapshotMaxConsoleTracks = 32u;
inline constexpr uint32_t kSnapshotMaxNetworkedPeers = 32u;
inline constexpr uint32_t kSnapshotMaxNetworkedCues = 32u;
inline constexpr uint32_t kInvalidStlNodeIndex = 0xFFFFFFFFu;
inline constexpr uint32_t kInvalidDagNodeIndex = 0xFFFFFFFFu;

// MIDI 2.0 UMP Message Type 0x4 (64-bit Channel Voice Messages) constants.
inline constexpr uint8_t kMidi2UmpMessageTypeChannelVoice = 0x4u;
inline constexpr uint8_t kMidi2StatusControlChange = 0xBu;
inline constexpr uint8_t kMidi2StatusRegisteredPerNote = 0x2u;
inline constexpr uint8_t kMidi2StatusAssignablePerNote = 0x3u;
inline constexpr uint8_t kMidi2StatusPitchBend = 0xEu;

// ============================================================================
// 1. Receding-Horizon Model Predictive Control (MPC) & Minimum-Jerk PODs
// ============================================================================

enum class MpcPreviewInterpMode : uint8_t {
	Linear = 0u,
	StepHold = 1u,
};

struct MpcHorizonConfig {
	uint32_t horizonSteps = 0u;
	float stepDtSec = 0.0f;
	float weightTrackingQ = 0.0f;
	float weightControlR = 0.0f;
	float weightJerkJ = 0.0f;
	float weightTerminalP = 0.0f;
	float maxVelocity = 0.0f;
	float maxAcceleration = 0.0f;
	float maxJerk = 0.0f;
	uint32_t solverIterations = 0u;
	float stepSizeSafetyScale = 0.0f;
	float convergenceTolerance = 0.0f;
	MpcPreviewInterpMode interpMode = MpcPreviewInterpMode::Linear;
	uint8_t clampToParamTraits = 1u;
	uint8_t pad[2]{};
};
static_assert( std::is_trivially_copyable_v<MpcHorizonConfig> );

struct MpcPreviewPoint {
	float timeOffsetSec = 0.0f;
	float targetValue = 0.0f;
	float trackingWeight = 1.0f;
	uint32_t flags = 0u;
};
static_assert( std::is_trivially_copyable_v<MpcPreviewPoint> );

struct MpcStatePod {
	uint32_t channelId = 0u;
	AutomationParamId targetParam = AutomationParamId::CameraExposureBiasEv;
	uint8_t active = 0u;
	uint8_t initialized = 0u;
	float value = 0.0f;
	float velocity = 0.0f;
	float prevVelocity = 0.0f;
	float prevPrevVelocity = 0.0f;
	float acceleration = 0.0f;
	float jerk = 0.0f;
	float lastTarget = 0.0f;
	float lastOptimalControl = 0.0f;
	float lastObjectiveCost = 0.0f;
	float peakAbsJerk = 0.0f;
	uint32_t lastSolverIterations = 0u;
	uint32_t stepCount = 0u;
};
static_assert( std::is_trivially_copyable_v<MpcStatePod> );

struct MpcStepDiagnostics {
	float appliedValue = 0.0f;
	float appliedVelocity = 0.0f;
	float appliedAcceleration = 0.0f;
	float appliedJerk = 0.0f;
	float objectiveCost = 0.0f;
	float predictedTerminalValue = 0.0f;
	uint32_t iterationsUsed = 0u;
	uint8_t converged = 0u;
	uint8_t clampedVelocity = 0u;
	uint8_t clampedAcceleration = 0u;
	uint8_t valid = 0u;
};
static_assert( std::is_trivially_copyable_v<MpcStepDiagnostics> );

// ============================================================================
// 2. Lexicographic Priority Constraint Arbitration (Null-Space + Feasibility)
// ============================================================================

enum class PriorityConstraintTier : uint8_t {
	HardSafetyWcag = 0u,
	PhysicalAntiClip = 1u,
	CompositionGrammar = 2u,
	ArtisticStyle = 3u,
	Count = 4u,
};

inline constexpr size_t kPriorityConstraintTierCount = static_cast<size_t>( PriorityConstraintTier::Count );

enum class PriorityConstraintKind : uint8_t {
	BoxBounds = 0u,
	RateLimit = 1u,
	TargetGoal = 2u,
	LinearEquality = 3u,
	LinearInequality = 4u,
};

struct PriorityConstraintRule {
	uint32_t ruleId = 0u;
	PriorityConstraintTier tier = PriorityConstraintTier::ArtisticStyle;
	PriorityConstraintKind kind = PriorityConstraintKind::TargetGoal;
	uint8_t enabled = 1u;
	uint8_t lockNullSpace = 0u; // When 1 on TargetGoal, locks channel in null-space basis for lower tiers
	AutomationParamId targetParam = AutomationParamId::CameraExposureBiasEv;
	uint16_t coupledTermCount = 0u;
	float minValue = -std::numeric_limits<float>::max();
	float maxValue = std::numeric_limits<float>::max();
	float targetOrRhs = 0.0f;
	float prevReferenceValue = 0.0f;
	float maxDeltaPerStep = 0.0f;
	float weight = 1.0f;
	std::array<AutomationParamId, kMaxCoupledConstraintTerms> coupledParams{};
	std::array<float, kMaxCoupledConstraintTerms> coupledCoeffs{};
};
static_assert( std::is_trivially_copyable_v<PriorityConstraintRule> );

struct ArbitratedChannelResult {
	AutomationParamId param = AutomationParamId::CameraExposureBiasEv;
	PriorityConstraintTier limitingTier = PriorityConstraintTier::ArtisticStyle;
	uint8_t clampedByHigherTier = 0u;
	float inputValue = 0.0f;
	float resolvedValue = 0.0f;
	float feasibleMin = 0.0f;
	float feasibleMax = 0.0f;
	uint8_t overriddenByHigherTier = 0u;
	uint8_t solvedInNullSpace = 0u;
	uint8_t valid = 0u;
	uint8_t pad = 0u;
};
static_assert( std::is_trivially_copyable_v<ArbitratedChannelResult> );

struct ArbitrationBatchReport {
	uint32_t channelCount = 0u;
	uint32_t rulesEvaluated = 0u;
	uint32_t higherTierClamps = 0u;
	uint32_t nullSpaceSolves = 0u;
	uint32_t activeNullSpaceRank = 0u;
	uint8_t wcagInvariantPreserved = 1u;
	uint8_t antiClipInvariantPreserved = 1u;
	uint8_t valid = 0u;
	uint8_t pad = 0u;
};
static_assert( std::is_trivially_copyable_v<ArbitrationBatchReport> );

// ============================================================================
// 3. Signal Temporal Logic (STL) / Complex Event Processing (CEP)
// ============================================================================

enum class StlOpKind : uint8_t {
	AtomGT = 0u,
	AtomLT = 1u,
	And = 2u,
	Or = 3u,
	Not = 4u,
	AlwaysWindow = 5u,
	EventuallyWindow = 6u,
	DwellAtLeast = 7u,
};

struct StlFormulaNode {
	StlOpKind op = StlOpKind::AtomGT;
	uint8_t enabled = 1u;
	uint8_t pad[2]{};
	uint32_t signalSlot = 0u;
	uint32_t childA = kInvalidStlNodeIndex;
	uint32_t childB = kInvalidStlNodeIndex;
	float threshold = 0.0f;
	float windowStartSec = 0.0f; // 'a' in [a, b]
	float windowEndSec = 0.0f;   // 'b' in [a, b], or 'T' in DwellAtLeast[T]
};
static_assert( std::is_trivially_copyable_v<StlFormulaNode> );

struct StlMonitorDesc {
	uint32_t monitorId = 0u;
	uint32_t rootNodeIndex = kInvalidStlNodeIndex;
	uint32_t targetCueId = 0u;
	float risingThreshold = 0.0f;
	float fallingHysteresis = 0.0f;
	float cooldownSec = 0.0f;
	uint8_t enabled = 1u;
	uint8_t pad[3]{};
};
static_assert( std::is_trivially_copyable_v<StlMonitorDesc> );

struct StlMonitorRuntimePod {
	float lastRobustness = -1.0f;
	float cooldownRemainingSec = 0.0f;
	uint32_t triggerCount = 0u;
	uint32_t suppressedByCooldownCount = 0u;
	uint8_t latched = 0u;
	uint8_t hasEvaluated = 0u;
	uint8_t pad[2]{};
};
static_assert( std::is_trivially_copyable_v<StlMonitorRuntimePod> );

struct StlEvalResult {
	uint32_t monitorId = 0u;
	uint32_t targetCueId = 0u;
	float robustness = -1.0f;
	float cooldownRemainingSec = 0.0f;
	uint32_t triggerCount = 0u;
	uint8_t satisfied = 0u;
	uint8_t triggeredThisStep = 0u;
	uint8_t latched = 0u;
	uint8_t suppressedByCooldown = 0u;
};
static_assert( std::is_trivially_copyable_v<StlEvalResult> );

// ============================================================================
// 4. Compile-Time / Bind-Time Signal-Flow Feedback-Loop Stability Analyzer
// ============================================================================

struct SignalFlowEdge {
	uint32_t edgeId = 0u;
	uint32_t fromNode = 0u;
	uint32_t toNode = 0u;
	float gain = 1.0f;
	uint32_t delayFrames = 0u; // 0 = combinational same-frame algebraic edge
	uint8_t enabled = 1u;
	uint8_t dampedByAnalyzer = 0u;
	uint8_t delayInsertedByAnalyzer = 0u;
	uint8_t pad = 0u;
};
static_assert( std::is_trivially_copyable_v<SignalFlowEdge> );

struct FeedbackStabilityReport {
	uint32_t nodeCount = 0u;
	uint32_t edgeCount = 0u;
	uint32_t sccCount = 0u;
	uint32_t cyclicSccCount = 0u;
	uint32_t algebraicCycleCount = 0u;
	uint32_t unstableLoopCount = 0u;
	uint32_t dampedEdgeCount = 0u;
	uint32_t delayedEdgeCount = 0u;
	float maxObservedLoopGainAbs = 0.0f;
	float maxObservedSpectralRadius = 0.0f;
	float postMitigationMaxLoopGainAbs = 0.0f;
	float postMitigationSpectralRadius = 0.0f;
	uint8_t isAcyclic = 1u;
	uint8_t isStableBeforeMitigation = 1u;
	uint8_t isStableAfterMitigation = 1u;
	uint8_t rejectedUndamped = 0u;
};
static_assert( std::is_trivially_copyable_v<FeedbackStabilityReport> );

// ============================================================================
// 5. Extended Cross-Domain Automation Targets
// ============================================================================

enum class ExtendedAutomationTargetDomain : uint8_t {
	WeatherAndAtmosphericElectricity = 0u,
	DecimaWorldDataLayersAndStamps = 1u,
	HydrologyAndZoneVolumes = 2u,
	GroomAndFoliageDynamics = 3u,
	VisBufferMetalFx4dgsAndMedia = 4u,
	AuthoritativeNetworkedMasterCues = 5u,
	Count = 6u,
};

inline constexpr size_t kExtendedAutomationDomainCount =
	static_cast<size_t>( ExtendedAutomationTargetDomain::Count );

struct ExtendedDomainTargetsOutput {
	// Weather & Atmospheric Electricity
	float stormFrontIntensity01 = 0.0f;
	float atmosphericChargeKvPerM = 0.0f;
	float precipitationRateMmPerHr = 0.0f;
	float windShearMps = 0.0f;

	// Decima Open-World Data Layers & Procedural Stamps
	float worldDataLayerWeight01 = 1.0f;
	float proceduralStampDensity01 = 1.0f;
	float biomeClimateBlend01 = 0.0f;

	// Hydrology & Zone Volumes
	float hydrologyStageElevationM = 0.0f;
	float hydrologyDischargeM3PerS = 0.0f;
	float zoneVolumeOverrideWeight01 = 0.0f;

	// Groom & Foliage Dynamics
	float groomStrandStiffnessScale = 1.0f;
	float foliageWindCoupling01 = 0.25f;

	// VisBuffer / MetalFX / 4DGS / VideoToolbox Media
	float visBufferClusterLodScale = 1.0f;
	float metalFxTemporalUpscaleRatio = 1.0f;
	float splat4dgsBudgetScale01 = 1.0f;
	float videoToolboxBitrateScale = 1.0f;

	// Authoritative Networked Master Cue Sync Telemetry
	uint64_t lastAuthoritativeCueTick = 0ull;
	uint32_t lastAuthoritativeCueId = 0u;
	uint32_t activeNetworkedCueCount = 0u;
};
static_assert( std::is_trivially_copyable_v<ExtendedDomainTargetsOutput> );

// ============================================================================
// 6. Console Automation (Read/Touch/Latch/Write/Trim + RDP), MIDI 2.0, GrandMA3
// ============================================================================

enum class ConsoleWriteMode : uint8_t {
	Read = 0u,
	Touch = 1u,
	Latch = 2u,
	Write = 3u,
	Trim = 4u,
};

struct ConsoleKeyPoint {
	double timeSec = 0.0;
	float value = 0.0f;
	uint32_t flags = 0u;
};
static_assert( std::is_trivially_copyable_v<ConsoleKeyPoint> );

struct ConsoleTrackRuntimePod {
	uint32_t trackId = 0u;
	AutomationParamId targetParam = AutomationParamId::CameraExposureBiasEv;
	ConsoleWriteMode mode = ConsoleWriteMode::Read;
	uint8_t active = 0u;
	uint8_t isTouched = 0u;
	uint8_t latchActive = 0u;
	uint8_t punchActive = 0u;
	uint8_t pad0 = 0u;
	double punchInTimeSec = 0.0;
	double lastSampleTimeSec = 0.0;
	float lastOutputValue = 0.0f;
	float lastTouchedValue = 0.0f;
	float returnStartValue = 0.0f;
	float returnElapsedSec = 0.0f;
	float trimOffset = 0.0f;
	uint32_t keyframeCount = 0u;
	uint32_t capturedSampleCount = 0u;
	uint32_t lastThinnedCount = 0u;
};
static_assert( std::is_trivially_copyable_v<ConsoleTrackRuntimePod> );

struct Midi2ControlMessage {
	uint32_t word0 = 0u;
	uint32_t word1 = 0u;
	uint8_t messageType = 0u;
	uint8_t group = 0u;
	uint8_t statusNibble = 0u;
	uint8_t channel = 0u;
	uint8_t controllerIndex = 0u;
	uint8_t reservedByte = 0u;
	uint8_t valid = 0u;
	uint8_t pad = 0u;
	uint32_t value32 = 0u;
	double normalizedValue01 = 0.0;
};
static_assert( std::is_trivially_copyable_v<Midi2ControlMessage> );

struct Midi2ParamBinding {
	uint8_t group = 0u;
	uint8_t channel = 0u;
	uint8_t controllerIndex = 0u;
	uint8_t enabled = 1u;
	AutomationParamId targetParam = AutomationParamId::LightingKeyDimmer01;
	uint16_t pad = 0u;
	float minValue = 0.0f;
	float maxValue = 1.0f;
};
static_assert( std::is_trivially_copyable_v<Midi2ParamBinding> );

struct GrandMa3CueImportRecord {
	uint32_t sequenceId = 1u;
	uint32_t cueNumberMilli = 1000u; // Cue 1.000 = 1000, Cue 12.5 = 12500
	uint32_t masterCueId = 0u;
	AutomationParamId targetParam = AutomationParamId::LightingKeyDimmer01;
	uint8_t isHardCut = 0u;
	uint8_t valid = 0u;
	float targetValue = 0.0f;
	float fadeInSec = 0.0f;
	float delaySec = 0.0f;
	float followSec = -1.0f; // < 0 means manual Go
};
static_assert( std::is_trivially_copyable_v<GrandMa3CueImportRecord> );

// ============================================================================
// 7. Authoritative Networked Master Cue Sync
// ============================================================================

struct NetworkedCuePeerState {
	uint32_t peerId = 0u;
	uint32_t rttTicks = 0u;
	uint64_t currentTick = 0ull;
	uint32_t lastExecutedCueId = 0u;
	uint32_t executedCueCount = 0u;
	uint64_t lastExecutedTick = 0ull;
	int64_t lastTickSkew = 0;
	uint8_t resyncRequired = 0u;
	uint8_t active = 0u;
	uint8_t pad[6]{};
};
static_assert( std::is_trivially_copyable_v<NetworkedCuePeerState> );

struct NetworkedMasterCuePacket {
	uint32_t cueId = 0u;
	uint32_t sequenceNumber = 0u;
	uint64_t issuedAtServerTick = 0ull;
	uint64_t executeAtTick = 0ull;
	AutomationParamId targetParam = AutomationParamId::LightingKeyDimmer01;
	ExtendedAutomationTargetDomain extDomain =
		ExtendedAutomationTargetDomain::AuthoritativeNetworkedMasterCues;
	uint8_t isExtendedTarget = 0u;
	float targetValue = 0.0f;
	float fadeDurationSec = 0.0f;
	uint64_t payloadChecksumFnv64 = 0ull;
};
static_assert( std::is_trivially_copyable_v<NetworkedMasterCuePacket> );

struct NetworkedCueSyncReport {
	uint64_t serverTick = 0ull;
	uint32_t scheduledCueCount = 0u;
	uint32_t peerCount = 0u;
	uint32_t dispatchedThisTickCount = 0u;
	int64_t maxObservedSkewTicks = 0;
	uint8_t allPeersTickAligned = 1u;
	uint8_t anyResyncRequired = 0u;
	uint8_t valid = 0u;
	uint8_t pad[5]{};
};
static_assert( std::is_trivially_copyable_v<NetworkedCueSyncReport> );

// ============================================================================
// 8. Auto-DP / Auto-Scout QA Bot
// ============================================================================

enum AutoScoutViolationBits : uint32_t {
	kAutoScoutViolationNone = 0u,
	kAutoScoutViolationCameraClip = 1u << 0u,
	kAutoScoutViolationWcagFlash = 1u << 1u,
	kAutoScoutViolationLuminanceSpike = 1u << 2u,
	kAutoScoutViolationExposureCorridor = 1u << 3u,
	kAutoScoutViolationLowContrast = 1u << 4u,
	kAutoScoutViolationNonFinite = 1u << 5u,
};

struct AutoScoutWaypointSample {
	uint32_t waypointId = 0u;
	Vec3f cameraPosCm{ 0.0f, 0.0f, 150.0f };
	float wallClearanceCm = 100.0f;
	float measuredExposureEv = 0.0f;
	float rollingFlashesPerSec = 0.0f;
	float luminanceStepNits = 0.0f;
	float subjectContrastRatio = 3.0f;
	uint8_t cameraClipped = 0u;
	uint8_t pad[3]{};
};
static_assert( std::is_trivially_copyable_v<AutoScoutWaypointSample> );

struct AutoScoutWaypointAudit {
	uint32_t waypointId = 0u;
	uint32_t violationMask = kAutoScoutViolationNone;
	uint8_t passed = 1u;
	uint8_t pad[3]{};
	float suggestedPullbackCm = 0.0f;
	float suggestedExposureDeltaEv = 0.0f;
	float suggestedClampedFlashHz = 0.0f;
};
static_assert( std::is_trivially_copyable_v<AutoScoutWaypointAudit> );

struct AutoScoutDailiesReport {
	uint32_t totalAudited = 0u;
	uint32_t passedCount = 0u;
	uint32_t failedCount = 0u;
	uint32_t cameraClipCount = 0u;
	uint32_t wcagFlashViolationCount = 0u;
	uint32_t luminanceSpikeCount = 0u;
	uint32_t exposureCorridorViolationCount = 0u;
	uint32_t lowContrastCount = 0u;
	uint32_t nonFiniteCount = 0u;
	float minObservedClearanceCm = std::numeric_limits<float>::max();
	float maxObservedFlashesPerSec = 0.0f;
	float maxObservedEvDeviation = 0.0f;
	uint64_t reportChecksumFnv64 = 0ull;
};
static_assert( std::is_trivially_copyable_v<AutoScoutDailiesReport> );

// ============================================================================
// 9. "Directing by Intent" Semantic Macro Expander
// ============================================================================

enum class DirectorIntentPreset : uint8_t {
	NoirClimax = 0u,
	PastoralDawn = 1u,
	SuperstormDread = 2u,
	CustomMacro = 3u,
	Count = 4u,
};

struct DirectorIntentRequest {
	DirectorIntentPreset preset = DirectorIntentPreset::NoirClimax;
	uint8_t applyLeafOverrides = 1u;
	uint8_t pad[2]{};
	uint32_t customMacroId = 0u;
	float intensity01 = 1.0f;
	float blendDurationSec = 1.25f;
	int32_t priority = 100;
	uint32_t seed = 0u;
};
static_assert( std::is_trivially_copyable_v<DirectorIntentRequest> );

struct ExpandedIntentBinding {
	AutomationParamId targetParam = AutomationParamId::CameraExposureBiasEv;
	ExtendedAutomationTargetDomain extDomain =
		ExtendedAutomationTargetDomain::WeatherAndAtmosphericElectricity;
	uint8_t isExtendedTarget = 0u;
	BlendMode blendMode = BlendMode::Override;
	uint8_t overriddenByLeaf = 0u;
	uint8_t extFieldSlot = 0u;
	uint8_t pad = 0u;
	int32_t priority = 100;
	float baseDefaultValue = 0.0f;
	float resolvedValue = 0.0f;
	float blendDurationSec = 1.25f;
};
static_assert( std::is_trivially_copyable_v<ExpandedIntentBinding> );

struct IntentLeafOverride {
	AutomationParamId targetParam = AutomationParamId::CameraExposureBiasEv;
	BlendMode blendMode = BlendMode::Override;
	uint8_t enabled = 1u;
	float value = 0.0f;
};
static_assert( std::is_trivially_copyable_v<IntentLeafOverride> );

struct IntentExpansionResult {
	DirectorIntentPreset preset = DirectorIntentPreset::NoirClimax;
	uint8_t deterministicValid = 0u;
	uint8_t pad[2]{};
	uint32_t bindingCount = 0u;
	uint32_t leafOverridesApplied = 0u;
	uint64_t expansionChecksumFnv64 = 0ull;
};
static_assert( std::is_trivially_copyable_v<IntentExpansionResult> );

// ============================================================================
// 10. Bit-Exact Trivially-Copyable POD Scrubbing Snapshot
// ============================================================================

struct AutomationEngineSnapshotPod {
	uint32_t magic = kPredictiveSnapshotMagic;
	uint16_t version = kPredictiveSnapshotVersion;
	uint16_t flags = 0u; // bit 0: truncated if active runtime state exceeded wire POD capacity
	uint64_t snapshotTick = 0ull;
	double simTimeSec = 0.0;

	// MPC deterministic state
	uint32_t mpcChannelCount = 0u;
	uint32_t padMpc = 0u;
	std::array<MpcStatePod, kSnapshotMaxMpcChannels> mpcChannels{};

	// STL deterministic state (monitors + raw signal ring buffer)
	double stlSimTimeSec = 0.0;
	uint32_t stlSignalCount = 0u;
	uint32_t stlRingCount = 0u;
	uint32_t stlRingWriteHead = 0u;
	uint32_t stlMonitorCount = 0u;
	std::array<double, kSnapshotMaxStlRingSamples> stlTimestampsSec{};
	std::array<float, kSnapshotMaxStlSignals * kSnapshotMaxStlRingSamples> stlSignalSamples{};
	std::array<StlMonitorRuntimePod, kSnapshotMaxStlMonitors> stlMonitors{};

	// Console automation playhead & live track states
	double consolePlayheadSec = 0.0;
	uint32_t consoleTrackCount = 0u;
	uint32_t padConsole = 0u;
	std::array<ConsoleTrackRuntimePod, kSnapshotMaxConsoleTracks> consoleTracks{};

	// Networked authoritative cue sync state
	uint64_t networkServerTick = 0ull;
	uint32_t networkCueSequenceCounter = 0u;
	uint32_t networkPeerCount = 0u;
	uint32_t networkPendingCueCount = 0u;
	uint32_t padNet = 0u;
	std::array<NetworkedCuePeerState, kSnapshotMaxNetworkedPeers> networkPeers{};
	std::array<NetworkedMasterCuePacket, kSnapshotMaxNetworkedCues> networkPendingCues{};

	// Extended cross-domain outputs
	ExtendedDomainTargetsOutput extendedTargets{};

	uint64_t checksumFnv64 = 0ull;
};
static_assert( std::is_trivially_copyable_v<AutomationEngineSnapshotPod> );

// ============================================================================
// Pure Constexpr MIDI 2.0 32-bit UMP Codec Helpers (Zero Allocations)
// ============================================================================

[[nodiscard]] constexpr Midi2ControlMessage encodeMidi2UmpCc( uint8_t group, uint8_t channel,
															  uint8_t controllerIndex,
															  uint32_t value32 ) noexcept {
	Midi2ControlMessage msg{};
	msg.messageType = kMidi2UmpMessageTypeChannelVoice;
	msg.group = static_cast<uint8_t>( group & 0x0Fu );
	msg.statusNibble = kMidi2StatusControlChange;
	msg.channel = static_cast<uint8_t>( channel & 0x0Fu );
	msg.controllerIndex = static_cast<uint8_t>( controllerIndex & 0x7Fu );
	msg.reservedByte = 0u;
	msg.value32 = value32;
	msg.word0 = ( static_cast<uint32_t>( msg.messageType ) << 28u ) |
				( static_cast<uint32_t>( msg.group ) << 24u ) |
				( static_cast<uint32_t>( msg.statusNibble ) << 20u ) |
				( static_cast<uint32_t>( msg.channel ) << 16u ) |
				( static_cast<uint32_t>( msg.controllerIndex ) << 8u ) |
				static_cast<uint32_t>( msg.reservedByte );
	msg.word1 = value32;
	msg.normalizedValue01 = static_cast<double>( value32 ) / 4294967295.0;
	msg.valid = 1u;
	return msg;
}

[[nodiscard]] inline Midi2ControlMessage encodeMidi2UmpCcNormalized( uint8_t group, uint8_t channel,
																	 uint8_t controllerIndex,
																	 double normalized01 ) noexcept {
	const double clamped =
		std::isfinite( normalized01 ) ? std::clamp( normalized01, 0.0, 1.0 ) : 0.0;
	const uint64_t raw = static_cast<uint64_t>( std::llround( clamped * 4294967295.0 ) );
	const uint32_t val32 =
		( raw > 0xFFFFFFFFull ) ? 0xFFFFFFFFu : static_cast<uint32_t>( raw );
	return encodeMidi2UmpCc( group, channel, controllerIndex, val32 );
}

[[nodiscard]] constexpr bool decodeMidi2Ump( uint32_t word0, uint32_t word1,
											 Midi2ControlMessage& outMsg ) noexcept {
	const uint8_t mt = static_cast<uint8_t>( ( word0 >> 28u ) & 0x0Fu );
	const uint8_t grp = static_cast<uint8_t>( ( word0 >> 24u ) & 0x0Fu );
	const uint8_t status = static_cast<uint8_t>( ( word0 >> 20u ) & 0x0Fu );
	const uint8_t ch = static_cast<uint8_t>( ( word0 >> 16u ) & 0x0Fu );
	const uint8_t index = static_cast<uint8_t>( ( word0 >> 8u ) & 0xFFu );
	const uint8_t reserved = static_cast<uint8_t>( word0 & 0xFFu );

	if ( mt != kMidi2UmpMessageTypeChannelVoice ) {
		outMsg = Midi2ControlMessage{};
		return false;
	}
	if ( status == kMidi2StatusControlChange && ( index > 127u || reserved != 0u ) ) {
		outMsg = Midi2ControlMessage{};
		return false;
	}
	outMsg.word0 = word0;
	outMsg.word1 = word1;
	outMsg.messageType = mt;
	outMsg.group = grp;
	outMsg.statusNibble = status;
	outMsg.channel = ch;
	outMsg.controllerIndex = index;
	outMsg.reservedByte = reserved;
	outMsg.value32 = word1;
	outMsg.normalizedValue01 = static_cast<double>( word1 ) / 4294967295.0;
	outMsg.valid = 1u;
	return true;
}

} // namespace engine::core::automation

#endif // ORRA_ENGINE_CORE_AUTOMATION_PREDICTIVE_CONTROL_STL_CONSOLE_AND_INTENT_AUTOMATION_H_INCLUDED
