#pragma once
#ifndef ORRA_ENGINE_TOOLS_FRONTIER_MULTI_DOMAIN_GRAPHS_OPEN_ASSETS_AND_TELEMETRY_H_INCLUDED
#define ORRA_ENGINE_TOOLS_FRONTIER_MULTI_DOMAIN_GRAPHS_OPEN_ASSETS_AND_TELEMETRY_H_INCLUDED

// Pure C++20 POD ABI & value types for OrraMetal Tools/Frontier:
//   1. Multi-Domain Typed NodeGraph Compiler Dialects (Shader/Audio/VFX/Anim/Quest/PCG)
//   2. Zero-Dependency OpenUSD (.usda), glTF 2.0 (.gltf/.glb) & Sparse VDB Volumetric I/O
//   3. Fleet-Scale HDR Latency Histogram, 2D/3D Spatial Heatmap & Build Regression Detector
//   4. Composable Genre Starter Preset Packs (10 genres)
// Zero __OBJC__ and zero Game/ dependencies.

#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <string_view>
#include <type_traits>

namespace engine::tools::frontier {

inline constexpr uint32_t kInvalidNodeId = std::numeric_limits<uint32_t>::max();
inline constexpr uint32_t kInvalidIndex = std::numeric_limits<uint32_t>::max();

// glTF 2.0 Binary (.glb) specification constants (Khronos glTF 2.0 §4.4).
inline constexpr uint32_t kGlbMagic = 0x46546C67u;
inline constexpr uint32_t kGlbVersion2 = 2u;
inline constexpr uint32_t kGlbChunkTypeJson = 0x4E4F534Au;
inline constexpr uint32_t kGlbChunkTypeBin = 0x004E4942u;
inline constexpr uint32_t kGltfComponentByte = 5120u;
inline constexpr uint32_t kGltfComponentUnsignedByte = 5121u;
inline constexpr uint32_t kGltfComponentShort = 5122u;
inline constexpr uint32_t kGltfComponentUnsignedShort = 5123u;
inline constexpr uint32_t kGltfComponentUnsignedInt = 5125u;
inline constexpr uint32_t kGltfComponentFloat = 5126u;
inline constexpr uint32_t kGltfTargetArrayBuffer = 34962u;
inline constexpr uint32_t kGltfTargetElementArrayBuffer = 34963u;

// Sparse VDB-compatible 3-level hierarchy constants (OpenVDB 8x8x8 leaf, 4x4x4 internal = 32^3 span).
inline constexpr uint32_t kVdbLeafLog2 = 3u;
inline constexpr uint32_t kVdbLeafDim = 1u << kVdbLeafLog2;
inline constexpr uint32_t kVdbLeafVoxelCount = kVdbLeafDim * kVdbLeafDim * kVdbLeafDim;
inline constexpr uint32_t kVdbLeafMaskWords = kVdbLeafVoxelCount / 64u;
inline constexpr uint32_t kVdbInternalLog2 = 2u;
inline constexpr uint32_t kVdbInternalDim = 1u << kVdbInternalLog2;
inline constexpr uint32_t kVdbInternalChildCount = kVdbInternalDim * kVdbInternalDim * kVdbInternalDim;
inline constexpr uint32_t kVdbTotalLog2 = kVdbLeafLog2 + kVdbInternalLog2;
inline constexpr uint32_t kVdbBinaryMagic = 0x4244564Fu; // "OVDB" little-endian
inline constexpr uint32_t kVdbBinaryVersion = 1u;

// Fixed-capacity bounds for zero-allocation steady-state hot paths.
inline constexpr uint32_t kMaxHdrSubBucketBits = 5u;
inline constexpr uint32_t kMaxHdrOctaves = 32u;
inline constexpr uint32_t kMaxHdrBins = ( 1u << kMaxHdrSubBucketBits ) * kMaxHdrOctaves;
inline constexpr uint32_t kMaxAudioRegisters = 256u;
inline constexpr uint32_t kMaxAnimRegisters = 128u;
inline constexpr uint32_t kAnimPoseChannels = 8u;
inline constexpr uint32_t kGenreStarterCount = 10u;

struct Vec2f {
	float x = 0.0f;
	float y = 0.0f;

	[[nodiscard]] constexpr bool operator==( const Vec2f& ) const noexcept = default;
};
static_assert( sizeof( Vec2f ) == 8u );
static_assert( std::is_trivially_copyable_v<Vec2f> );

struct Vec3f {
	float x = 0.0f;
	float y = 0.0f;
	float z = 0.0f;

	[[nodiscard]] constexpr bool operator==( const Vec3f& ) const noexcept = default;
};
static_assert( sizeof( Vec3f ) == 12u );
static_assert( std::is_trivially_copyable_v<Vec3f> );

struct Vec4f {
	float x = 0.0f;
	float y = 0.0f;
	float z = 0.0f;
	float w = 0.0f;

	[[nodiscard]] constexpr bool operator==( const Vec4f& ) const noexcept = default;
};
static_assert( sizeof( Vec4f ) == 16u );
static_assert( std::is_trivially_copyable_v<Vec4f> );

struct Vec3d {
	double x = 0.0;
	double y = 0.0;
	double z = 0.0;

	[[nodiscard]] constexpr bool operator==( const Vec3d& ) const noexcept = default;
};
static_assert( sizeof( Vec3d ) == 24u );
static_assert( std::is_trivially_copyable_v<Vec3d> );

struct Quatf {
	float w = 1.0f;
	float x = 0.0f;
	float y = 0.0f;
	float z = 0.0f;

	[[nodiscard]] constexpr bool operator==( const Quatf& ) const noexcept = default;
};
static_assert( sizeof( Quatf ) == 16u );
static_assert( std::is_trivially_copyable_v<Quatf> );

// ============================================================================
// 1. Multi-Domain NodeGraph Dialects POD Types
// ============================================================================

enum class GraphDialect : uint8_t {
	ShaderMaterial = 0u,
	AudioDsp = 1u,
	VfxEmitter = 2u,
	AnimationBlend = 3u,
	QuestNarrative = 4u,
	PcgBiomeScatter = 5u,
};

[[nodiscard]] constexpr std::string_view graphDialectName( GraphDialect d ) noexcept {
	switch ( d ) {
		case GraphDialect::ShaderMaterial:
			return "ShaderMaterial";
		case GraphDialect::AudioDsp:
			return "AudioDsp";
		case GraphDialect::VfxEmitter:
			return "VfxEmitter";
		case GraphDialect::AnimationBlend:
			return "AnimationBlend";
		case GraphDialect::QuestNarrative:
			return "QuestNarrative";
		case GraphDialect::PcgBiomeScatter:
			return "PcgBiomeScatter";
	}
	return "Unknown";
}

enum class PinType : uint8_t {
	Scalar = 0u,
	Vec2 = 1u,
	Vec3 = 2u,
	Vec4 = 3u,
	AudioBuffer = 4u,
	ParticleStream = 5u,
	Pose = 6u,
	QuestFlow = 7u,
	SpatialField = 8u,
	Bool = 9u,
};

[[nodiscard]] constexpr std::string_view pinTypeName( PinType t ) noexcept {
	switch ( t ) {
		case PinType::Scalar:
			return "Scalar";
		case PinType::Vec2:
			return "Vec2";
		case PinType::Vec3:
			return "Vec3";
		case PinType::Vec4:
			return "Vec4";
		case PinType::AudioBuffer:
			return "AudioBuffer";
		case PinType::ParticleStream:
			return "ParticleStream";
		case PinType::Pose:
			return "Pose";
		case PinType::QuestFlow:
			return "QuestFlow";
		case PinType::SpatialField:
			return "SpatialField";
		case PinType::Bool:
			return "Bool";
	}
	return "Unknown";
}

enum class GraphOp : uint16_t {
	// Shared math / literals
	ConstScalar = 0u,
	ConstVec3 = 1u,
	ConstVec4 = 2u,
	AddScalar = 3u,
	MulScalar = 4u,
	MixScalar = 5u,
	Clamp01Scalar = 6u,
	AddVec3 = 7u,
	MulVec3 = 8u,
	MixVec3 = 9u,
	ScaleVec3 = 10u,
	SinScalar = 11u,

	// Shader / Material dialect
	ShaderInputUv = 100u,
	ShaderInputNormal = 101u,
	ShaderInputViewDir = 102u,
	ShaderInputTime = 103u,
	ShaderFresnel = 104u,
	ShaderChecker = 105u,
	ShaderOutputPbr = 106u,

	// Audio DSP dialect
	AudioOscSine = 200u,
	AudioOscSaw = 201u,
	AudioWhiteNoise = 202u,
	AudioGain = 203u,
	AudioMix = 204u,
	AudioLowPass = 205u,
	AudioSoftClip = 206u,
	AudioOutputMaster = 207u,

	// VFX Emitter dialect
	VfxSpawnRate = 300u,
	VfxInitVelocityCone = 301u,
	VfxForceGravity = 302u,
	VfxDrag = 303u,
	VfxTurbulence = 304u,
	VfxColorOverLife = 305u,
	VfxSizeOverLife = 306u,
	VfxOutputEmitter = 307u,

	// Animation Blend dialect
	AnimClipSampler = 400u,
	AnimParamScalar = 401u,
	AnimBlend1D = 402u,
	AnimAdditiveBlend = 403u,
	AnimLayeredMask = 404u,
	AnimOutputPose = 405u,

	// Quest / Narrative dialect
	QuestStart = 500u,
	QuestObjective = 501u,
	QuestBranchChoice = 502u,
	QuestJoin = 503u,
	QuestEnding = 504u,

	// PCG Biome / Scatter dialect
	PcgHeightRange = 600u,
	PcgSlopeMask = 601u,
	PcgBiomeNoise = 602u,
	PcgExclusionRadius = 603u,
	PcgFieldMultiply = 604u,
	PcgFieldSubtract = 605u,
	PcgOutputScatter = 606u,
};

enum class DialectGraphError : uint8_t {
	None = 0u,
	Disabled = 1u,
	EmptyGraph = 2u,
	DuplicateNodeId = 3u,
	InvalidNodeId = 4u,
	InvalidPortIndex = 5u,
	TypeMismatch = 6u,
	DialectMismatch = 7u,
	CycleDetected = 8u,
	MissingTerminalOutput = 9u,
	MissingRequiredInput = 10u,
	BudgetExceeded = 11u,
	NonFiniteParameter = 12u,
	QuestMissingStart = 13u,
	QuestMissingEnding = 14u,
	QuestDeadEndTrap = 15u,
	QuestUnreachableEnding = 16u,
	CodegenLimitExceeded = 17u,
};

[[nodiscard]] constexpr std::string_view dialectGraphErrorName( DialectGraphError e ) noexcept {
	switch ( e ) {
		case DialectGraphError::None:
			return "None";
		case DialectGraphError::Disabled:
			return "Disabled";
		case DialectGraphError::EmptyGraph:
			return "EmptyGraph";
		case DialectGraphError::DuplicateNodeId:
			return "DuplicateNodeId";
		case DialectGraphError::InvalidNodeId:
			return "InvalidNodeId";
		case DialectGraphError::InvalidPortIndex:
			return "InvalidPortIndex";
		case DialectGraphError::TypeMismatch:
			return "TypeMismatch";
		case DialectGraphError::DialectMismatch:
			return "DialectMismatch";
		case DialectGraphError::CycleDetected:
			return "CycleDetected";
		case DialectGraphError::MissingTerminalOutput:
			return "MissingTerminalOutput";
		case DialectGraphError::MissingRequiredInput:
			return "MissingRequiredInput";
		case DialectGraphError::BudgetExceeded:
			return "BudgetExceeded";
		case DialectGraphError::NonFiniteParameter:
			return "NonFiniteParameter";
		case DialectGraphError::QuestMissingStart:
			return "QuestMissingStart";
		case DialectGraphError::QuestMissingEnding:
			return "QuestMissingEnding";
		case DialectGraphError::QuestDeadEndTrap:
			return "QuestDeadEndTrap";
		case DialectGraphError::QuestUnreachableEnding:
			return "QuestUnreachableEnding";
		case DialectGraphError::CodegenLimitExceeded:
			return "CodegenLimitExceeded";
	}
	return "Unknown";
}

// Flat zero-alloc Audio DSP bytecode instruction (28 bytes exact).
enum class AudioVmOpcode : uint8_t {
	Nop = 0u,
	OscSine = 1u,
	OscSaw = 2u,
	WhiteNoise = 3u,
	Gain = 4u,
	Mix = 5u,
	LowPass = 6u,
	SoftClip = 7u,
	Output = 8u,
};

struct AudioBytecodeOp {
	AudioVmOpcode opcode = AudioVmOpcode::Nop;
	uint8_t dstReg = 0u;
	uint8_t srcRegA = 0u;
	uint8_t srcRegB = 0u;
	uint32_t stateSlot = 0u;
	float paramA = 0.0f;
	float paramB = 0.0f;
	float paramC = 0.0f;
	uint32_t flags = 0u;
	uint32_t reserved = 0u;
};
static_assert( sizeof( AudioBytecodeOp ) == 28u );
static_assert( std::is_trivially_copyable_v<AudioBytecodeOp> );

// Lowered VFX particle spawn/update descriptor (POD, trivially copyable).
struct CompiledVfxEmitterDescriptor {
	float spawnRatePerSec = 0.0f;
	uint32_t burstCount = 0u;
	float lifetimeSec = 1.0f;
	float speedMinMps = 0.0f;
	float speedMaxMps = 0.0f;
	Vec3f velocityDir{ 0.0f, 1.0f, 0.0f };
	float coneAngleDeg = 0.0f;
	Vec3f gravityMps2{ 0.0f, 0.0f, 0.0f };
	float dragCoeff = 0.0f;
	float turbulenceFreq = 0.0f;
	float turbulenceStrength = 0.0f;
	Vec4f colorStartRgba{ 1.0f, 1.0f, 1.0f, 1.0f };
	Vec4f colorEndRgba{ 1.0f, 1.0f, 1.0f, 0.0f };
	float sizeStartM = 0.1f;
	float sizeEndM = 0.1f;
	uint32_t activeStagesMask = 0u;
};
static_assert( std::is_trivially_copyable_v<CompiledVfxEmitterDescriptor> );

// Animation blend-tree flat evaluation step (24 bytes exact).
enum class AnimEvalOpcode : uint8_t {
	SampleClip = 0u,
	Blend1D = 1u,
	AdditiveBlend = 2u,
	LayeredMask = 3u,
	OutputPose = 4u,
};

struct AnimEvalStep {
	AnimEvalOpcode opcode = AnimEvalOpcode::SampleClip;
	uint8_t dstReg = 0u;
	uint8_t srcRegA = 0u;
	uint8_t srcRegB = 0u;
	uint32_t clipOrParamIndex = 0u;
	uint32_t boneMaskBits = 0xFFFFFFFFu;
	float constantWeight = 0.0f;
	float playbackRate = 1.0f;
	uint8_t useParamWeight = 0u;
	uint8_t looping = 1u;
	uint16_t reserved = 0u;
};
static_assert( sizeof( AnimEvalStep ) == 24u );
static_assert( std::is_trivially_copyable_v<AnimEvalStep> );

struct AnimPose {
	std::array<float, kAnimPoseChannels> channels{};
	float rootMotionZ = 0.0f;
};
static_assert( std::is_trivially_copyable_v<AnimPose> );

// PCG spatial field evaluation instruction (POD).
enum class PcgFieldOpcode : uint8_t {
	HeightRange = 0u,
	SlopeMask = 1u,
	BiomeNoise = 2u,
	ExclusionRadius = 3u,
	Multiply = 4u,
	Subtract = 5u,
};

struct PcgFieldStep {
	PcgFieldOpcode opcode = PcgFieldOpcode::HeightRange;
	uint8_t dstReg = 0u;
	uint8_t srcRegA = 0u;
	uint8_t srcRegB = 0u;
	float p0 = 0.0f;
	float p1 = 0.0f;
	float p2 = 0.0f;
	uint32_t seed = 0u;
};
static_assert( std::is_trivially_copyable_v<PcgFieldStep> );

struct PcgScatterInstance {
	Vec3f positionM{};
	float yawRad = 0.0f;
	float scale = 1.0f;
	float densityScore = 0.0f;
	uint32_t assetId = 0u;
};
static_assert( std::is_trivially_copyable_v<PcgScatterInstance> );

// ============================================================================
// 2. OpenUSD / glTF 2.0 / Sparse VDB Binary Wire Headers & Error Codes
// ============================================================================

enum class AssetIoError : uint8_t {
	None = 0u,
	Disabled = 1u,
	InvalidHeader = 2u,
	UnsupportedVersion = 3u,
	MalformedSyntax = 4u,
	TruncatedBuffer = 5u,
	OutOfBoundsAccessor = 6u,
	BudgetExceeded = 7u,
	NonFiniteValue = 8u,
	ChecksumMismatch = 9u,
	InvalidBase64 = 10u,
};

[[nodiscard]] constexpr std::string_view assetIoErrorName( AssetIoError e ) noexcept {
	switch ( e ) {
		case AssetIoError::None:
			return "None";
		case AssetIoError::Disabled:
			return "Disabled";
		case AssetIoError::InvalidHeader:
			return "InvalidHeader";
		case AssetIoError::UnsupportedVersion:
			return "UnsupportedVersion";
		case AssetIoError::MalformedSyntax:
			return "MalformedSyntax";
		case AssetIoError::TruncatedBuffer:
			return "TruncatedBuffer";
		case AssetIoError::OutOfBoundsAccessor:
			return "OutOfBoundsAccessor";
		case AssetIoError::BudgetExceeded:
			return "BudgetExceeded";
		case AssetIoError::NonFiniteValue:
			return "NonFiniteValue";
		case AssetIoError::ChecksumMismatch:
			return "ChecksumMismatch";
		case AssetIoError::InvalidBase64:
			return "InvalidBase64";
	}
	return "Unknown";
}

struct GlbFileHeader {
	uint32_t magic = kGlbMagic;
	uint32_t version = kGlbVersion2;
	uint32_t length = 0u;
};
static_assert( sizeof( GlbFileHeader ) == 12u );
static_assert( std::is_trivially_copyable_v<GlbFileHeader> );

struct GlbChunkHeader {
	uint32_t chunkLength = 0u;
	uint32_t chunkType = 0u;
};
static_assert( sizeof( GlbChunkHeader ) == 8u );
static_assert( std::is_trivially_copyable_v<GlbChunkHeader> );

struct SparseVdbTransform {
	Vec3f voxelSizeM{ 0.25f, 0.25f, 0.25f };
	Vec3f originWorldM{ 0.0f, 0.0f, 0.0f };
};
static_assert( std::is_trivially_copyable_v<SparseVdbTransform> );

struct SparseVdbBinaryHeader {
	uint32_t magic = kVdbBinaryMagic;
	uint32_t version = kVdbBinaryVersion;
	float backgroundValue = 0.0f;
	SparseVdbTransform transform{};
	uint32_t metadataCount = 0u;
	uint32_t internalNodeCount = 0u;
	uint32_t leafNodeCount = 0u;
	uint32_t payloadCrc32 = 0u;
};
static_assert( sizeof( SparseVdbBinaryHeader ) == 52u );
static_assert( std::is_trivially_copyable_v<SparseVdbBinaryHeader> );

// ============================================================================
// 3. Fleet Spatial Heatmap & Regression Telemetry POD Types
// ============================================================================

struct HdrSummary {
	uint64_t count = 0ull;
	uint64_t invalidCount = 0ull;
	double minUs = 0.0;
	double meanUs = 0.0;
	double p50Us = 0.0;
	double p95Us = 0.0;
	double p99Us = 0.0;
	double p999Us = 0.0;
	double maxUs = 0.0;
};
static_assert( std::is_trivially_copyable_v<HdrSummary> );

enum HotspotFlags : uint32_t {
	kHotspotNone = 0u,
	kHotspotFrameTimeSpike = 1u << 0u,
	kHotspotDrawCallSpike = 1u << 1u,
	kHotspotDeathCluster = 1u << 2u,
	kHotspotStuckPlayerTrap = 1u << 3u,
};

struct SpatialHeatmapCell {
	int32_t cellX = 0;
	int32_t cellY = 0;
	int32_t cellZ = 0;
	uint32_t drawCallMax = 0u;
	uint64_t frameSamples = 0ull;
	double frameTimeMsSum = 0.0;
	double frameTimeMsMax = 0.0;
	uint64_t drawCallSum = 0ull;
	uint32_t drawCallSpikeCount = 0u;
	uint32_t deathCount = 0u;
	uint32_t stuckPlayerCount = 0u;
	uint32_t occupied = 0u;

	[[nodiscard]] double meanFrameTimeMs() const noexcept {
		return frameSamples > 0ull ? ( frameTimeMsSum / static_cast<double>( frameSamples ) ) : 0.0;
	}
	[[nodiscard]] double meanDrawCalls() const noexcept {
		return frameSamples > 0ull
				   ? ( static_cast<double>( drawCallSum ) / static_cast<double>( frameSamples ) )
				   : 0.0;
	}
};
static_assert( std::is_trivially_copyable_v<SpatialHeatmapCell> );

struct SpatialHotspot {
	int32_t cellX = 0;
	int32_t cellY = 0;
	int32_t cellZ = 0;
	uint32_t flags = kHotspotNone;
	double severityScore = 0.0;
	double meanFrameTimeMs = 0.0;
	double maxFrameTimeMs = 0.0;
	double meanDrawCalls = 0.0;
	uint32_t maxDrawCalls = 0u;
	uint32_t deathCount = 0u;
	uint32_t stuckPlayerCount = 0u;
};
static_assert( std::is_trivially_copyable_v<SpatialHotspot> );

enum class RegressionMetric : uint8_t {
	FrameTimeP95 = 0u,
	FrameTimeP99 = 1u,
	MeanDrawCalls = 2u,
	HotspotCount = 3u,
};

enum class AlertSeverity : uint8_t {
	Info = 0u,
	Warning = 1u,
	Critical = 2u,
};

struct RegressionAlert {
	RegressionMetric metric = RegressionMetric::FrameTimeP95;
	AlertSeverity severity = AlertSeverity::Warning;
	double baselineValue = 0.0;
	double candidateValue = 0.0;
	double deltaPct = 0.0;
	double thresholdPct = 0.0;
};
static_assert( std::is_trivially_copyable_v<RegressionAlert> );

// ============================================================================
// 4. Composable Genre Starter Preset Packs (10 Genres) POD Types
// ============================================================================

enum class GenreId : uint8_t {
	ActionRpgSoulslike = 0u,
	TacticalFpsBallistics = 1u,
	OpenWorldRacing = 2u,
	FlightSpaceSim = 3u,
	CityBuilderRts = 4u,
	Cozy2dPlatformer = 5u,
	SurvivalHorror = 6u,
	StylizedCelShadedAdventure = 7u,
	FightingRollbackCompetitive = 8u,
	XrArchitecturalShowcase = 9u,
};

[[nodiscard]] constexpr std::string_view genreIdKey( GenreId id ) noexcept {
	switch ( id ) {
		case GenreId::ActionRpgSoulslike:
			return "action_rpg_soulslike";
		case GenreId::TacticalFpsBallistics:
			return "tactical_fps_ballistics";
		case GenreId::OpenWorldRacing:
			return "open_world_racing";
		case GenreId::FlightSpaceSim:
			return "flight_space_sim";
		case GenreId::CityBuilderRts:
			return "city_builder_rts";
		case GenreId::Cozy2dPlatformer:
			return "cozy_2d_platformer";
		case GenreId::SurvivalHorror:
			return "survival_horror";
		case GenreId::StylizedCelShadedAdventure:
			return "stylized_cel_shaded_adventure";
		case GenreId::FightingRollbackCompetitive:
			return "fighting_rollback_competitive";
		case GenreId::XrArchitecturalShowcase:
			return "xr_architectural_showcase";
	}
	return "unknown";
}

enum class PresetCameraMode : uint8_t {
	FirstPerson = 0u,
	ThirdPersonOrbit = 1u,
	OverShoulder = 2u,
	ChaseCockpit = 3u,
	SixDofCockpit = 4u,
	TopDownRts = 5u,
	Ortho2DSide = 6u,
	Side25DFighting = 7u,
	StereoXr = 8u,
};

struct GenreRenderProfile {
	uint32_t targetFps = 60u;
	float frameBudgetMs = 16.6667f;
	uint32_t maxDrawCalls = 2500u;
	float renderScale = 1.0f;
	float maxViewDistanceM = 1000.0f;
	bool enableRayTracedGi = false;
	bool enableVolumetricFog = false;
	bool enableCelShading = false;
	bool enableStereoXr = false;
	bool enableTemporalAa = true;
};

struct GenreSimulationProfile {
	uint32_t fixedSimHz = 60u;
	uint32_t maxSubsteps = 4u;
	uint32_t maxActiveEntities = 4096u;
	float streamingLookaheadM = 200.0f;
	uint32_t rollbackWindowFrames = 0u;
	bool enableRollbackNetcode = false;
	bool enableLargeWorldOriginShift = false;
	bool enableSubframeBallistics = false;
};

struct GenreCameraProfile {
	PresetCameraMode mode = PresetCameraMode::ThirdPersonOrbit;
	float verticalFovDeg = 60.0f;
	float nearPlaneM = 0.1f;
	float farPlaneM = 2000.0f;
};

struct GenreInputAudioProfile {
	float inputBufferMs = 100.0f;
	uint32_t maxAudioVoices = 64u;
	bool enableSubframeInput = false;
	bool enableAcousticOcclusion = true;
	bool enableAdaptiveHaptics = true;
};

struct GenreTelemetryProfile {
	float hotspotFrameTimeMs = 16.6667f;
	uint32_t hotspotDrawCallThreshold = 2500u;
	float heatmapCellSizeM = 16.0f;
};

} // namespace engine::tools::frontier

#endif // ORRA_ENGINE_TOOLS_FRONTIER_MULTI_DOMAIN_GRAPHS_OPEN_ASSETS_AND_TELEMETRY_H_INCLUDED
