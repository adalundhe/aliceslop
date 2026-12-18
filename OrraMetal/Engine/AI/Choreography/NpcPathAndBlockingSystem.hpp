#pragma once

#include "Engine/AI/Choreography/UniversalTriggerSystem.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

namespace engine::ai::choreography {

// ============================================================================
// NPC Pathing, Theatrical Blocking, Dynamic Relative Staging, Camera Cheating,
// Doorway Etiquette, Walk-and-Talk Pacing, Bounding Overwatch & Formations
// ============================================================================

struct NpcPathAndBlockingConfig {
	uint32_t maxPaths = 256u;
	uint32_t maxWaypointsPerPath = 64u;
	uint32_t maxBranchesPerWaypoint = 8u;
	uint32_t maxBlockingMarks = 256u;
	uint32_t maxSyncedBeats = 128u;
	uint32_t maxFormations = 64u;
	uint32_t maxActors = 1024u;
	uint32_t maxOverwatchGroups = 32u;
	uint32_t maxWalkAndTalkPairs = 32u;
	float defaultArrivalRadiusCm = 35.0f;
	float defaultMarkToleranceCm = 25.0f;
	float catmullRomTension = 0.5f;
	float gaitSpeedSneakCmps = 110.0f;
	float gaitSpeedWalkCmps = 155.0f;
	float gaitSpeedBriskWalkCmps = 210.0f;
	float gaitSpeedJogCmps = 340.0f;
	float gaitSpeedSprintCmps = 560.0f;
	float gaitSpeedCrouchWalkCmps = 125.0f;
	float gaitSpeedStrafeReadyCmps = 200.0f;
	float gaitSpeedWoundedLimpCmps = 85.0f;
	float gaitSpeedFly3dCmps = 480.0f;
	float turnRateRadPerSec = 6.0f;
	float formationCatchUpSpeedScale = 1.35f;
	float formationSlowDownBandCm = 120.0f;
	float formationNarrowCorridorThresholdCm = 220.0f;
	float formationInPositionToleranceCm = 45.0f;
	float formationSlotSpacingCm = 140.0f;
	float doorwayEtiquetteRadiusCm = 160.0f;
	float doorwayYieldLateralCm = 65.0f;
	float doorwayShoulderTurnDeg = 45.0f;
	float doorwayYieldHoldSec = 0.85f;
	float walkAndTalkLeadCm = 130.0f;
	float walkAndTalkMaxAheadCm = 280.0f;
	float walkAndTalkPlayerStopPauseSec = 0.45f;
	float brakingDistanceCm = 150.0f;
	float cameraCheatOpenAngleDeg = 110.0f;
	float envCostLightWeight = 1.0f;
	float envCostAcousticWeight = 1.0f;
	float envCostScentWeight = 1.0f;
	float envCostShelterWeight = 1.0f;
	uint32_t parallelMinActors = 64u;
	bool autoGrowCapacity = true;

	[[nodiscard]] static engine::core::ConfigResult<NpcPathAndBlockingConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		NpcPathAndBlockingConfig cfg{};
		cfg.maxPaths = r.requireUintAtLeast( "max_paths", 1u );
		cfg.maxWaypointsPerPath = r.requireUintAtLeast( "max_waypoints_per_path", 1u );
		cfg.maxBranchesPerWaypoint = r.requireUintAtLeast( "max_branches_per_waypoint", 1u );
		cfg.maxBlockingMarks = r.requireUintAtLeast( "max_blocking_marks", 1u );
		cfg.maxSyncedBeats = r.requireUintAtLeast( "max_synced_beats", 1u );
		cfg.maxFormations = r.requireUintAtLeast( "max_formations", 1u );
		cfg.maxActors = r.requireUintAtLeast( "max_actors", 1u );
		cfg.maxOverwatchGroups = r.requireUintAtLeast( "max_overwatch_groups", 1u );
		cfg.maxWalkAndTalkPairs = r.requireUintAtLeast( "max_walk_and_talk_pairs", 1u );
		cfg.defaultArrivalRadiusCm = r.requireFloatAtLeast( "default_arrival_radius_cm", 1.0f );
		cfg.defaultMarkToleranceCm = r.requireFloatAtLeast( "default_mark_tolerance_cm", 1.0f );
		cfg.catmullRomTension = r.requireFloat( "catmull_rom_tension", 0.0f, 1.0f );
		cfg.gaitSpeedSneakCmps = r.requireFloatAtLeast( "gait_speed_sneak_cmps", 1.0f );
		cfg.gaitSpeedWalkCmps = r.requireFloatAtLeast( "gait_speed_walk_cmps", 1.0f );
		cfg.gaitSpeedBriskWalkCmps = r.requireFloatAtLeast( "gait_speed_brisk_walk_cmps", 1.0f );
		cfg.gaitSpeedJogCmps = r.requireFloatAtLeast( "gait_speed_jog_cmps", 1.0f );
		cfg.gaitSpeedSprintCmps = r.requireFloatAtLeast( "gait_speed_sprint_cmps", 1.0f );
		cfg.gaitSpeedCrouchWalkCmps = r.requireFloatAtLeast( "gait_speed_crouch_walk_cmps", 1.0f );
		cfg.gaitSpeedStrafeReadyCmps = r.requireFloatAtLeast( "gait_speed_strafe_ready_cmps", 1.0f );
		cfg.gaitSpeedWoundedLimpCmps = r.requireFloatAtLeast( "gait_speed_wounded_limp_cmps", 1.0f );
		cfg.gaitSpeedFly3dCmps = r.requireFloatAtLeast( "gait_speed_fly3d_cmps", 1.0f );
		cfg.turnRateRadPerSec = r.requireFloatAtLeast( "turn_rate_rad_per_sec", 0.1f );
		cfg.formationCatchUpSpeedScale = r.requireFloat( "formation_catch_up_speed_scale", 1.0f, 3.0f );
		cfg.formationSlowDownBandCm = r.requireFloatAtLeast( "formation_slow_down_band_cm", 5.0f );
		cfg.formationNarrowCorridorThresholdCm =
			r.requireFloatAtLeast( "formation_narrow_corridor_threshold_cm", 20.0f );
		cfg.formationInPositionToleranceCm =
			r.requireFloatAtLeast( "formation_in_position_tolerance_cm", 1.0f );
		cfg.formationSlotSpacingCm = r.requireFloatAtLeast( "formation_slot_spacing_cm", 10.0f );
		cfg.doorwayEtiquetteRadiusCm = r.requireFloatAtLeast( "doorway_etiquette_radius_cm", 10.0f );
		cfg.doorwayYieldLateralCm = r.requireFloatAtLeast( "doorway_yield_lateral_cm", 5.0f );
		cfg.doorwayShoulderTurnDeg = r.requireFloat( "doorway_shoulder_turn_deg", 0.0f, 90.0f );
		cfg.doorwayYieldHoldSec = r.requireFloatAtLeast( "doorway_yield_hold_sec", 0.05f );
		cfg.walkAndTalkLeadCm = r.requireFloatAtLeast( "walk_and_talk_lead_cm", 0.0f );
		cfg.walkAndTalkMaxAheadCm = r.requireFloatAtLeast( "walk_and_talk_max_ahead_cm", 20.0f );
		cfg.walkAndTalkPlayerStopPauseSec =
			r.requireFloatAtLeast( "walk_and_talk_player_stop_pause_sec", 0.01f );
		cfg.brakingDistanceCm = r.requireFloatAtLeast( "braking_distance_cm", 10.0f );
		cfg.cameraCheatOpenAngleDeg = r.requireFloat( "camera_cheat_open_angle_deg", 20.0f, 180.0f );
		cfg.envCostLightWeight = r.requireFloatAtLeast( "env_cost_light_weight", 0.0f );
		cfg.envCostAcousticWeight = r.requireFloatAtLeast( "env_cost_acoustic_weight", 0.0f );
		cfg.envCostScentWeight = r.requireFloatAtLeast( "env_cost_scent_weight", 0.0f );
		cfg.envCostShelterWeight = r.requireFloatAtLeast( "env_cost_shelter_weight", 0.0f );
		cfg.parallelMinActors = r.requireUintAtLeast( "parallel_min_actors", 1u );
		cfg.autoGrowCapacity = r.requireBool( "auto_grow_capacity" );
		if ( auto st = r.finishStrict(); !st )
			return engine::core::configErr<NpcPathAndBlockingConfig>( std::move( st ).error() );
		return engine::core::configOk<NpcPathAndBlockingConfig>( cfg );
	}

	[[nodiscard]] static engine::core::ConfigResult<const NpcPathAndBlockingConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<NpcPathAndBlockingConfig>( "AI/Choreography/NpcPathAndBlockingSystem" );
	}
};

// ============================================================================
// Core Enums
// ============================================================================
enum class PathPlaybackMode : uint8_t {
	LinearOneShot = 0u,
	Loop = 1u,
	PingPong = 2u,
	WeightedBranching = 3u,
};

enum class MovementGait : uint8_t {
	Sneak = 0u,
	Walk = 1u,
	BriskWalk = 2u,
	Jog = 3u,
	Sprint = 4u,
	CrouchWalk = 5u,
	StrafeReady = 6u,
	WoundedLimp = 7u,
	Fly3D = 8u,
};

enum class FacingMode : uint8_t {
	AlongPath = 0u,
	FixedYaw = 1u,
	LookAtPoint = 2u,
	ScanArc = 3u,
};

enum class NpcGesture : uint8_t {
	None = 0u,
	IdleScan = 1u,
	LeanWall = 2u,
	WarmHands = 3u,
	InspectClue = 4u,
	CheckWeapon = 5u,
	Converse = 6u,
	GuardPost = 7u,
	CrouchCover = 8u,
	YieldStep = 9u,
	SuppressiveFire = 10u,
	PauseLookBack = 11u,
	SaluteHandover = 12u,
	DragAlly = 13u,
};

enum class BlockingPosture : uint8_t {
	Standing = 0u,
	Crouched = 1u,
	Leaning = 2u,
	Seated = 3u,
	Prone = 4u,
	WallCover = 5u,
	LedgeReady = 6u,
};

enum class FormationPreset : uint8_t {
	Column = 0u,
	Wedge = 1u,
	EchelonLeft = 2u,
	EchelonRight = 3u,
	SkirmishLine = 4u,
	ProtectiveRing = 5u,
	CompanionSideFollow = 6u,
	Custom = 7u,
};

enum class RelativeAnchorKind : uint8_t {
	WorldStatic = 0u,
	BehindCoverFromTarget = 1u,
	TargetBlindSpotArc = 2u,
	UpwindOfTarget = 3u,
	SilhouettedAgainstLight = 4u,
	ConversationalSemiCircleCheatedToCamera = 5u,
};

enum class OverwatchRole : uint8_t {
	None = 0u,
	Suppressing = 1u,
	Bounding = 2u,
	HoldingCover = 3u,
};

enum class PlantFootHint : uint8_t {
	Auto = 0u,
	Left = 1u,
	Right = 2u,
};

enum class ActorChoreoMode : uint8_t {
	Idle = 0u,
	FollowingPath = 1u,
	MovingToMark = 2u,
	HoldingMark = 3u,
	InFormation = 4u,
	WalkAndTalk = 5u,
	Overwatch = 6u,
	PairedBeat = 7u,
};

// ============================================================================
// Pluggable NavMesh / VolumetricNav Route Callback (Zero-Alloc)
// ============================================================================
struct PathRouteCallback {
	using Fn = uint32_t ( * )( void* ctx, V3 fromCm, V3 toCm, V3* outPoints, uint32_t maxPoints ) noexcept;
	Fn fn = nullptr;
	void* ctx = nullptr;

	[[nodiscard]] uint32_t query( V3 fromCm, V3 toCm, V3* outPoints, uint32_t maxPoints ) const noexcept {
		return fn ? fn( ctx, fromCm, toCm, outPoints, maxPoints ) : 0u;
	}

	template <class Callable> static PathRouteCallback bind( Callable& callable ) noexcept {
		return PathRouteCallback{
			[]( void* p, V3 a, V3 b, V3* outPts, uint32_t cap ) noexcept -> uint32_t {
				return ( *static_cast<Callable*>( p ) )( a, b, outPts, cap );
			},
			std::addressof( callable ),
		};
	}
};

// ============================================================================
// Authorable Movement Paths & Fluent NpcPathBuilder
// ============================================================================
struct WaypointBranch {
	uint32_t targetKnotIdx = 0u;
	float weight = 1.0f;
};

struct WaypointNode {
	V3 posCm{ 0.0f, 0.0f, 0.0f };
	float arrivalRadiusCm = 35.0f;
	MovementGait gait = MovementGait::Walk;
	FacingMode facingMode = FacingMode::AlongPath;
	float fixedYawRad = 0.0f;
	V3 lookAtPointCm{ 0.0f, 0.0f, 0.0f };
	float scanArcDeg = 60.0f;
	float dwellSec = 0.0f;
	float dwellJitterSec = 0.0f;
	NpcGesture gesture = NpcGesture::None;
	uint64_t smartObjectId = 0ull;
	uint64_t emitSignalHash = 0ull;
	uint64_t waitForSignalHash = 0ull;
	std::vector<WaypointBranch> branches{};
};

struct NpcMovementPath {
	std::string name{};
	uint64_t pathHash = 0ull;
	PathPlaybackMode mode = PathPlaybackMode::Loop;
	bool useSplineInterpolation = false;
	bool useNavRouteCallback = false;
	uint64_t rngSeed = 0x5EED1234ull;
	std::vector<WaypointNode> waypoints{};
};

class NpcPathBuilder {
	NpcMovementPath path_{};

public:
	explicit NpcPathBuilder( std::string_view name ) {
		path_.name = std::string( name );
		path_.pathHash = hashId( name );
	}

	NpcPathBuilder& linearOneShot() {
		path_.mode = PathPlaybackMode::LinearOneShot;
		return *this;
	}
	NpcPathBuilder& loop() {
		path_.mode = PathPlaybackMode::Loop;
		return *this;
	}
	NpcPathBuilder& pingPong() {
		path_.mode = PathPlaybackMode::PingPong;
		return *this;
	}
	NpcPathBuilder& weightedBranching( uint64_t seed = 0x5EED1234ull ) {
		path_.mode = PathPlaybackMode::WeightedBranching;
		path_.rngSeed = seed;
		return *this;
	}
	NpcPathBuilder& useSpline( bool en = true ) {
		path_.useSplineInterpolation = en;
		return *this;
	}
	NpcPathBuilder& useNavRouting( bool en = true ) {
		path_.useNavRouteCallback = en;
		return *this;
	}

	NpcPathBuilder& addWaypoint( V3 posCm, MovementGait gait = MovementGait::Walk, float dwellSec = 0.0f,
								 NpcGesture gesture = NpcGesture::None ) {
		WaypointNode w{};
		w.posCm = posCm;
		w.gait = gait;
		w.dwellSec = std::max( 0.0f, dwellSec );
		w.gesture = gesture;
		path_.waypoints.push_back( std::move( w ) );
		return *this;
	}

	NpcPathBuilder& withArrivalRadius( float radiusCm ) {
		if ( !path_.waypoints.empty() )
			path_.waypoints.back().arrivalRadiusCm = std::max( 1.0f, radiusCm );
		return *this;
	}
	NpcPathBuilder& withFacingFixedYaw( float yawRad ) {
		if ( !path_.waypoints.empty() ) {
			path_.waypoints.back().facingMode = FacingMode::FixedYaw;
			path_.waypoints.back().fixedYawRad = yawRad;
		}
		return *this;
	}
	NpcPathBuilder& withFacingLookAt( V3 targetCm ) {
		if ( !path_.waypoints.empty() ) {
			path_.waypoints.back().facingMode = FacingMode::LookAtPoint;
			path_.waypoints.back().lookAtPointCm = targetCm;
		}
		return *this;
	}
	NpcPathBuilder& withScanArc( float arcDeg ) {
		if ( !path_.waypoints.empty() ) {
			path_.waypoints.back().facingMode = FacingMode::ScanArc;
			path_.waypoints.back().scanArcDeg = std::clamp( arcDeg, 5.0f, 360.0f );
		}
		return *this;
	}
	NpcPathBuilder& withDwell( float sec, float jitterSec = 0.0f ) {
		if ( !path_.waypoints.empty() ) {
			path_.waypoints.back().dwellSec = std::max( 0.0f, sec );
			path_.waypoints.back().dwellJitterSec = std::max( 0.0f, jitterSec );
		}
		return *this;
	}
	NpcPathBuilder& withGesture( NpcGesture g ) {
		if ( !path_.waypoints.empty() )
			path_.waypoints.back().gesture = g;
		return *this;
	}
	NpcPathBuilder& withSmartObject( std::string_view smartObjName ) {
		if ( !path_.waypoints.empty() )
			path_.waypoints.back().smartObjectId = hashId( smartObjName );
		return *this;
	}
	NpcPathBuilder& withEmitSignal( std::string_view signalName ) {
		if ( !path_.waypoints.empty() )
			path_.waypoints.back().emitSignalHash = hashId( signalName );
		return *this;
	}
	NpcPathBuilder& withWaitForSignal( std::string_view signalName ) {
		if ( !path_.waypoints.empty() )
			path_.waypoints.back().waitForSignalHash = hashId( signalName );
		return *this;
	}
	NpcPathBuilder& withBranch( uint32_t targetKnotIdx, float weight ) {
		if ( !path_.waypoints.empty() )
			path_.waypoints.back().branches.push_back(
				WaypointBranch{ targetKnotIdx, std::max( 0.001f, weight ) } );
		return *this;
	}

	[[nodiscard]] NpcMovementPath build() const { return path_; }
};

// ============================================================================
// Theatrical & Dynamic Relative Blocking Marks + Synced Multi-Actor Beats
// ============================================================================
struct CoverSegmentRef {
	uint32_t coverId = 0u;
	float posCm[3]{ 0.0f, 0.0f, 0.0f };
	float normal[3]{ 1.0f, 0.0f, 0.0f };
	float halfWidthCm = 100.0f;
	float standoffCm = 55.0f;
	uint8_t intact = 1u;
	uint8_t pad[3]{};
};

struct LightSourceRef {
	float posCm[3]{ 0.0f, 0.0f, 250.0f };
	float intensityLux = 400.0f;
};

struct DynamicStagingContext {
	V3 primaryTargetPosCm{ 0.0f, 0.0f, 0.0f };
	V3 primaryTargetForward{ 1.0f, 0.0f, 0.0f };
	V3 windVelocityMps{ 0.0f, 0.0f, 0.0f };
	float rainIntensity01 = 0.0f;
	CameraFrustumSnapshot camera{};
	std::span<const CoverSegmentRef> coverSegments{};
	std::span<const LightSourceRef> lightSources{};
	// Player kinematics for Walk-and-Talk rubber-band pacing
	uint32_t playerActorId = 0u;
	V3 playerPosCm{ 0.0f, 0.0f, 0.0f };
	V3 playerVelCmps{ 0.0f, 0.0f, 0.0f };
	V3 playerForward{ 1.0f, 0.0f, 0.0f };
	float playerSpeedCmps = 0.0f;
	float playerStoppedSec = 0.0f;
};

struct BlockingMark {
	std::string name{};
	uint64_t markHash = 0ull;
	V3 posCm{ 0.0f, 0.0f, 0.0f };
	float facingYawRad = 0.0f;
	BlockingPosture posture = BlockingPosture::Standing;
	V3 gazeTargetCm{ 0.0f, 0.0f, 0.0f };
	bool hasGazeTarget = false;
	NpcGesture gesture = NpcGesture::None;
	float arrivalToleranceCm = 25.0f;

	// Dynamic Relative Anchor + Camera/Off-Screen Controls
	RelativeAnchorKind anchorKind = RelativeAnchorKind::WorldStatic;
	float anchorOffsetDistCm = 250.0f;
	float anchorAngleOffsetRad = 0.0f;
	uint16_t conversationSlotIdx = 0u;
	uint16_t conversationSlotCount = 1u;
	bool requireOffScreenEntry = false;

	[[nodiscard]] static BlockingMark makeStatic( std::string_view name, V3 posCm, float facingYawRad = 0.0f,
												  BlockingPosture posture = BlockingPosture::Standing,
												  NpcGesture gesture = NpcGesture::None, float tolCm = 25.0f ) {
		BlockingMark m{};
		m.name = std::string( name );
		m.markHash = hashId( name );
		m.posCm = posCm;
		m.facingYawRad = facingYawRad;
		m.posture = posture;
		m.gesture = gesture;
		m.arrivalToleranceCm = tolCm;
		return m;
	}

	[[nodiscard]] static BlockingMark makeRelative( std::string_view name, RelativeAnchorKind anchor,
													float distCm, float angleOffsetRad = 0.0f,
													BlockingPosture posture = BlockingPosture::Crouched,
													NpcGesture gesture = NpcGesture::CrouchCover ) {
		BlockingMark m{};
		m.name = std::string( name );
		m.markHash = hashId( name );
		m.anchorKind = anchor;
		m.anchorOffsetDistCm = distCm;
		m.anchorAngleOffsetRad = angleOffsetRad;
		m.posture = posture;
		m.gesture = gesture;
		return m;
	}
};

struct SyncedBeatAssignment {
	uint32_t actorId = 0u;
	uint64_t markHash = 0ull;
	MovementGait approachGait = MovementGait::Jog;
	NpcGesture holdGesture = NpcGesture::CrouchCover;
	BlockingPosture holdPosture = BlockingPosture::WallCover;
	uint64_t nextPathHash = 0ull;
	uint64_t nextMarkHash = 0ull;
	uint8_t arrived = 0u;
	uint8_t roleTag = 0u;
};

struct SyncedBlockingBeatDesc {
	std::string name{};
	uint64_t beatHash = 0ull;
	uint64_t releaseSignalHash = 0ull;	   // 0 = auto-release when all assigned actors arrive
	uint64_t emitOnReadySignalHash = 0ull; // emitted on simultaneous release
	uint64_t nextBeatHash = 0ull;
	bool autoStart = true;
	bool requireOffScreenEntry = false;
	std::vector<SyncedBeatAssignment> assignments{};
};

// ============================================================================
// Elastic Formations, Walk-and-Talk Pacer & Bounding Overwatch Descriptors
// ============================================================================
struct FormationMemberDesc {
	uint32_t actorId = 0u;
	V3 customLocalOffsetCm{ 0.0f, 0.0f, 0.0f };
};

struct FormationGroupDesc {
	uint32_t groupId = 1u;
	uint32_t leaderActorId = 0u;
	FormationPreset preset = FormationPreset::Wedge;
	float spacingCm = 140.0f;
	float catchUpSpeedScale = 1.35f;
	float slowDownBandCm = 120.0f;
	float narrowCorridorThresholdCm = 220.0f;
	float corridorWidthCm = 1000.0f;
	std::vector<FormationMemberDesc> members{};
};

struct WalkAndTalkDesc {
	uint32_t pairId = 1u;
	uint32_t companionActorId = 0u;
	uint64_t guidePathHash = 0ull;
	float desiredLeadCm = 130.0f;
	float maxAheadCm = 280.0f;
	float catchUpBehindCm = 150.0f;
	float playerStopPauseSec = 0.45f;
	bool active = true;
};

struct BoundingOverwatchDesc {
	uint32_t groupId = 1u;
	std::vector<uint32_t> fireteamA{};
	std::vector<uint32_t> fireteamB{};
	std::vector<V3> coverPositionsCm{};
	V3 objectivePosCm{ 2000.0f, 0.0f, 0.0f };
	MovementGait boundGait = MovementGait::Sprint;
	bool active = true;
};

// ============================================================================
// Environmental Path-Cost Modulator (Light, Acoustics, Scent Wind, Shelter)
// ============================================================================
struct EnvironmentalPathPreferences {
	float shadowAffinity = 0.0f;		  // >0 prefers shadow (stealth), <0 prefers bright lantern light
	float quietSurfaceAffinity = 0.0f;	  // >0 penalizes loud gravel/glass surfaces
	float downwindStealthAffinity = 0.0f; // >0 penalizes being upwind of target nose
	float rainShelterAffinity = 0.0f;	  // >0 prefers dry roof overhangs in rain
};

struct EnvironmentalPathSample {
	V3 posCm{ 0.0f, 0.0f, 0.0f };
	float luminanceLux = 100.0f;
	float surfaceAcousticDb = 30.0f; // MaterialTraits acoustic footstep dB
	float shelter01 = 0.0f;			 // [0..1] rain cover overhang
};

// ============================================================================
// Anticipatory Braking & Arrival Foot-Orientation Hints (LocomotionWarping)
// ============================================================================
struct LocomotionWarpHint {
	float distToGoalCm = 0.0f;
	float brakingAlpha01 = 0.0f;
	float desiredArrivalYawRad = 0.0f;
	float projectedStopTimeSec = 0.0f;
	PlantFootHint suggestedPlantFoot = PlantFootHint::Auto;
	uint8_t warpWindowActive = 0u;
	uint8_t pad[2]{};
};
static_assert( std::is_trivially_copyable_v<LocomotionWarpHint> );

// ============================================================================
// Compact Per-Actor Choreography State (<= 208 B, Trivially Copyable!)
// ============================================================================
struct ChoreographyActorState {
	static constexpr uint16_t kFlagActive = 1u << 0u;
	static constexpr uint16_t kFlagPingPongRev = 1u << 1u;
	static constexpr uint16_t kFlagDwelling = 1u << 2u;
	static constexpr uint16_t kFlagWaitingSignal = 1u << 3u;
	static constexpr uint16_t kFlagAtMark = 1u << 4u;
	static constexpr uint16_t kFlagInPosition = 1u << 5u;
	static constexpr uint16_t kFlagHasGaze = 1u << 6u;
	static constexpr uint16_t kFlagPathCompleted = 1u << 7u;
	static constexpr uint16_t kFlagYielding = 1u << 8u;
	static constexpr uint16_t kFlagIncapacitated = 1u << 9u;
	static constexpr uint16_t kFlagWaitingOffScreen = 1u << 10u;

	uint32_t actorId = 0u;						  //   4 B
	uint32_t groupId = 0u;						  //   4 B
	float posCm[3]{ 0.0f, 0.0f, 0.0f };			  //  12 B
	float velCmps[3]{ 0.0f, 0.0f, 0.0f };		  //  12 B
	float desiredTargetCm[3]{ 0.0f, 0.0f, 0.0f }; // 12 B
	float gazeTargetCm[3]{ 0.0f, 0.0f, 0.0f };	  //  12 B
	float yawRad = 0.0f;						  //   4 B
	float desiredYawRad = 0.0f;					  //   4 B
	float speedCmps = 0.0f;						  //   4 B
	float gaitSpeedScale = 1.0f;				  //   4 B
	uint64_t activePathHash = 0ull;				  //   8 B
	uint64_t activeMarkHash = 0ull;				  //   8 B
	uint64_t waitingSignalHash = 0ull;			  //   8 B
	uint32_t activePathIdx = kInvalidIndex;		  //   4 B
	uint32_t currentKnotIdx = 0u;				  //   4 B
	uint32_t activeBeatIdx = kInvalidIndex;		  //   4 B
	uint32_t activeMarkIdx = kInvalidIndex;		  //   4 B
	float dwellRemainingSec = 0.0f;				  //   4 B
	float splineT = 0.0f;						  //   4 B
	float scanPhaseSec = 0.0f;					  //   4 B
	float gestureTimerSec = 0.0f;				  //   4 B
	float shoulderTurnRad = 0.0f;				  //   4 B
	float yieldTimerSec = 0.0f;					  //   4 B
	float brakingAlpha01 = 0.0f;				  //   4 B
	float distToGoalCm = 0.0f;					  //   4 B
	float dialoguePacingFactor = 1.0f;			  //   4 B
	float corridorWidthCm = 1000.0f;			  //   4 B
	uint32_t rngStep = 0u;						  //   4 B
	uint16_t flags = kFlagActive;				  //   2 B
	uint16_t squadId = 0u;						  //   2 B
	uint16_t factionId = 1u;					  //   2 B
	uint8_t mode = 0u;							  //   1 B (ActorChoreoMode)
	uint8_t gait = 1u;							  //   1 B (MovementGait)
	uint8_t posture = 0u;						  //   1 B (BlockingPosture)
	uint8_t gesture = 0u;						  //   1 B (NpcGesture)
	uint8_t facingMode = 0u;					  //   1 B (FacingMode)
	uint8_t alertState = 0u;					  //   1 B (AlertState)
	uint8_t socialRank = 1u;					  //   1 B (0=Civilian, 1=Guard, 2=Officer, 3=Commander)
	uint8_t roleTag = 0u;						  //   1 B
	uint8_t overwatchTeam = 0u;					  //   1 B (0=none, 1=A, 2=B)
	uint8_t overwatchRole = 0u;					  //   1 B (OverwatchRole)
	uint8_t suggestedPlantFoot = 0u;			  //   1 B (PlantFootHint)
	uint8_t warpWindowActive = 0u;				  //   1 B
	uint8_t pad[2]{ 0u, 0u };					  //   2 B (explicit zero padding -> 176 B, 0 unnamed pad)

	[[nodiscard]] V3 positionCm() const noexcept { return V3{ posCm[0], posCm[1], posCm[2] }; }
	[[nodiscard]] V3 velocityCmps() const noexcept { return V3{ velCmps[0], velCmps[1], velCmps[2] }; }
	[[nodiscard]] V3 targetPosCm() const noexcept {
		return V3{ desiredTargetCm[0], desiredTargetCm[1], desiredTargetCm[2] };
	}
	[[nodiscard]] ActorChoreoMode choreoMode() const noexcept { return static_cast<ActorChoreoMode>( mode ); }
	[[nodiscard]] MovementGait movementGait() const noexcept { return static_cast<MovementGait>( gait ); }
	[[nodiscard]] BlockingPosture blockingPosture() const noexcept {
		return static_cast<BlockingPosture>( posture );
	}
	[[nodiscard]] NpcGesture activeGesture() const noexcept { return static_cast<NpcGesture>( gesture ); }
	[[nodiscard]] OverwatchRole currentOverwatchRole() const noexcept {
		return static_cast<OverwatchRole>( overwatchRole );
	}
	[[nodiscard]] bool isDwelling() const noexcept { return ( flags & kFlagDwelling ) != 0u; }
	[[nodiscard]] bool isWaitingForSignal() const noexcept { return ( flags & kFlagWaitingSignal ) != 0u; }
	[[nodiscard]] bool isAtBlockingMark() const noexcept { return ( flags & kFlagAtMark ) != 0u; }
	[[nodiscard]] bool isYielding() const noexcept { return ( flags & kFlagYielding ) != 0u; }
	[[nodiscard]] bool isIncapacitated() const noexcept { return ( flags & kFlagIncapacitated ) != 0u; }
	[[nodiscard]] bool isPathCompleted() const noexcept { return ( flags & kFlagPathCompleted ) != 0u; }
	[[nodiscard]] LocomotionWarpHint locomotionWarpHint() const noexcept {
		LocomotionWarpHint h{};
		h.distToGoalCm = distToGoalCm;
		h.brakingAlpha01 = brakingAlpha01;
		h.desiredArrivalYawRad = desiredYawRad;
		h.projectedStopTimeSec = speedCmps > 1e-2f ? ( distToGoalCm / speedCmps ) : 0.0f;
		h.suggestedPlantFoot = static_cast<PlantFootHint>( suggestedPlantFoot );
		h.warpWindowActive = warpWindowActive;
		return h;
	}
};
static_assert( std::is_standard_layout_v<ChoreographyActorState> );
static_assert( offsetof( ChoreographyActorState, pad ) == 174u );
static_assert( sizeof( ChoreographyActorState ) == 176u );
static_assert( sizeof( ChoreographyActorState ) <= 192u );
static_assert( std::is_trivially_copyable_v<ChoreographyActorState> );

// ============================================================================
// Pure Geometry Helpers: Catmull-Rom Splines, Camera-Cheated Staging & Env Cost
// ============================================================================
[[nodiscard]] inline V3 sampleCatmullRom( V3 p0, V3 p1, V3 p2, V3 p3, float t, float tension = 0.5f ) noexcept {
	const float u = clamp01( t );
	const float u2 = u * u;
	const float u3 = u2 * u;
	const float s = tension;
	auto evalAxis = [&]( float y0, float y1, float y2, float y3 ) noexcept -> float {
		const float m1 = s * ( y2 - y0 );
		const float m2 = s * ( y3 - y1 );
		const float h00 = 2.0f * u3 - 3.0f * u2 + 1.0f;
		const float h10 = u3 - 2.0f * u2 + u;
		const float h01 = -2.0f * u3 + 3.0f * u2;
		const float h11 = u3 - u2;
		return h00 * y1 + h10 * m1 + h01 * y2 + h11 * m2;
	};
	return V3{
		evalAxis( p0.x, p1.x, p2.x, p3.x ),
		evalAxis( p0.y, p1.y, p2.y, p3.y ),
		evalAxis( p0.z, p1.z, p2.z, p3.z ),
	};
}

[[nodiscard]] inline V3 sampleCatmullRomTangent( V3 p0, V3 p1, V3 p2, V3 p3, float t, float tension = 0.5f ) noexcept {
	const float u = clamp01( t );
	const float u2 = u * u;
	const float s = tension;
	auto evalDeriv = [&]( float y0, float y1, float y2, float y3 ) noexcept -> float {
		const float m1 = s * ( y2 - y0 );
		const float m2 = s * ( y3 - y1 );
		const float dh00 = 6.0f * u2 - 6.0f * u;
		const float dh10 = 3.0f * u2 - 4.0f * u + 1.0f;
		const float dh01 = -6.0f * u2 + 6.0f * u;
		const float dh11 = 3.0f * u2 - 2.0f * u;
		return dh00 * y1 + dh10 * m1 + dh01 * y2 + dh11 * m2;
	};
	return V3{
		evalDeriv( p0.x, p1.x, p2.x, p3.x ),
		evalDeriv( p0.y, p1.y, p2.y, p3.y ),
		evalDeriv( p0.z, p1.z, p2.z, p3.z ),
	};
}

// Deterministic SplitMix64 hash -> [0, 1)
[[nodiscard]] inline float deterministicUnitFloat( uint64_t seed, uint32_t a, uint64_t b, uint32_t c,
												   uint32_t step ) noexcept {
	uint64_t z = seed ^ ( uint64_t( a ) * 0x9E3779B97F4A7C15ull ) ^ ( b * 0xBF58476D1CE4E5B9ull ) ^
				 ( ( uint64_t( c ) << 32u ) | uint64_t( step ) );
	z = ( z ^ ( z >> 30u ) ) * 0xBF58476D1CE4E5B9ull;
	z = ( z ^ ( z >> 27u ) ) * 0x94D049BB133111EBull;
	z = z ^ ( z >> 31u );
	return static_cast<float>( ( z >> 40u ) & 0xFFFFFFull ) * ( 1.0f / 16777216.0f );
}

[[nodiscard]] inline float evaluateEnvironmentalSegmentCost( const EnvironmentalPathSample& sample,
															 const EnvironmentalPathPreferences& prefs,
															 const DynamicStagingContext& ctx,
															 const NpcPathAndBlockingConfig& cfg ) noexcept {
	float cost = 1.0f;

	// 1. Lighting luminance cost (stealth hugs shadows; wary guards hug lit lanes)
	const float lightNorm = clamp01( std::log10( std::max( 1.0f, sample.luminanceLux ) ) * 0.25f );
	if ( prefs.shadowAffinity > 0.0f )
		cost += cfg.envCostLightWeight * prefs.shadowAffinity * lightNorm * 2.5f;
	else if ( prefs.shadowAffinity < 0.0f )
		cost += cfg.envCostLightWeight * ( -prefs.shadowAffinity ) * ( 1.0f - lightNorm ) * 2.5f;

	// 2. Surface acoustic loudness cost (gravel/glass vs moss/carpet)
	const float acousticNorm = clamp01( ( sample.surfaceAcousticDb - 20.0f ) / 60.0f );
	cost += cfg.envCostAcousticWeight * std::max( 0.0f, prefs.quietSurfaceAffinity ) * acousticNorm * 3.0f;

	// 3. Upwind scent exposure penalty (wind blows FROM sample TOWARD target => target smells actor!)
	const float wLen = std::sqrt( ctx.windVelocityMps.x * ctx.windVelocityMps.x +
								  ctx.windVelocityMps.y * ctx.windVelocityMps.y );
	if ( wLen > 0.2f && prefs.downwindStealthAffinity > 0.0f ) {
		const float dx = ctx.primaryTargetPosCm.x - sample.posCm.x;
		const float dy = ctx.primaryTargetPosCm.y - sample.posCm.y;
		const float dLen = std::sqrt( dx * dx + dy * dy );
		if ( dLen > 1.0f ) {
			const float align = ( ( dx / dLen ) * ( ctx.windVelocityMps.x / wLen ) ) +
								( ( dy / dLen ) * ( ctx.windVelocityMps.y / wLen ) );
			if ( align > 0.0f )
				cost += cfg.envCostScentWeight * prefs.downwindStealthAffinity * align * 3.5f;
		}
	}

	// 4. Storm shelter overhang preference during rain
	if ( ctx.rainIntensity01 > 0.1f && prefs.rainShelterAffinity > 0.0f ) {
		const float exposure = 1.0f - clamp01( sample.shelter01 );
		cost += cfg.envCostShelterWeight * prefs.rainShelterAffinity * ctx.rainIntensity01 * exposure * 2.5f;
	}

	return std::max( 0.05f, cost );
}

// ============================================================================
// NpcPathAndBlockingSystem — Complete Zero-Alloc Runtime
// ============================================================================
class NpcPathAndBlockingSystem {
public:
	struct FlatWaypoint {
		float posCm[3]{ 0.0f, 0.0f, 0.0f };
		float arrivalRadiusCm = 35.0f;
		float fixedYawRad = 0.0f;
		float lookAtPointCm[3]{ 0.0f, 0.0f, 0.0f };
		float scanArcDeg = 60.0f;
		float dwellSec = 0.0f;
		float dwellJitterSec = 0.0f;
		uint64_t smartObjectId = 0ull;
		uint64_t emitSignalHash = 0ull;
		uint64_t waitForSignalHash = 0ull;
		uint32_t branchOffset = 0u;
		uint32_t branchCount = 0u;
		MovementGait gait = MovementGait::Walk;
		FacingMode facingMode = FacingMode::AlongPath;
		NpcGesture gesture = NpcGesture::None;
		uint8_t pad = 0u;
	};

	struct FlatPath {
		uint64_t pathHash = 0ull;
		uint64_t rngSeed = 0x5EED1234ull;
		uint32_t wpOffset = 0u;
		uint32_t wpCount = 0u;
		PathPlaybackMode mode = PathPlaybackMode::Loop;
		uint8_t useSpline = 0u;
		uint8_t useNavRoute = 0u;
		uint8_t pad = 0u;
	};

	struct ResolvedMark {
		V3 posCm{ 0.0f, 0.0f, 0.0f };
		float facingYawRad = 0.0f;
		V3 gazeTargetCm{ 0.0f, 0.0f, 0.0f };
		bool hasGazeTarget = false;
	};

	struct SyncedBeatRuntime {
		uint64_t beatHash = 0ull;
		uint64_t releaseSignalHash = 0ull;
		uint64_t emitOnReadySignalHash = 0ull;
		uint64_t nextBeatHash = 0ull;
		uint32_t assignOffset = 0u;
		uint32_t assignCount = 0u;
		uint8_t active = 0u;
		uint8_t completed = 0u;
		uint8_t releaseSignalReceived = 0u;
		uint8_t requireOffScreenEntry = 0u;
	};

	struct FormationMemberRuntime {
		uint32_t actorId = 0u;
		uint32_t actorSlotIdx = kInvalidIndex;
		V3 customLocalOffsetCm{ 0.0f, 0.0f, 0.0f };
		V3 computedWorldTargetCm{ 0.0f, 0.0f, 0.0f };
		float computedTargetSpeedCmps = 155.0f;
		float computedTargetYawRad = 0.0f;
		uint8_t inPosition = 0u;
		uint8_t pad[3]{};
	};

	struct FormationGroupRuntime {
		uint32_t groupId = 0u;
		uint32_t leaderActorId = 0u;
		uint32_t leaderSlotIdx = kInvalidIndex;
		FormationPreset preset = FormationPreset::Wedge;
		FormationPreset effectivePreset = FormationPreset::Wedge;
		uint8_t allInPosition = 0u;
		uint8_t active = 1u;
		float spacingCm = 140.0f;
		float catchUpSpeedScale = 1.35f;
		float slowDownBandCm = 120.0f;
		float narrowCorridorThresholdCm = 220.0f;
		float corridorWidthCm = 1000.0f;
		uint32_t memberOffset = 0u;
		uint32_t memberCount = 0u;
	};

	struct WalkAndTalkRuntime {
		uint32_t pairId = 0u;
		uint32_t companionActorId = 0u;
		uint32_t companionSlotIdx = kInvalidIndex;
		uint32_t guidePathIdx = kInvalidIndex;
		uint32_t guideKnotIdx = 0u;
		float desiredLeadCm = 130.0f;
		float maxAheadCm = 280.0f;
		float catchUpBehindCm = 150.0f;
		float playerStopPauseSec = 0.45f;
		float dialoguePacingFactor = 1.0f;
		uint8_t active = 1u;
		uint8_t waitingForPlayer = 0u;
		uint8_t pad[2]{};
	};

	struct BoundingOverwatchRuntime {
		uint32_t groupId = 0u;
		uint32_t teamAOffset = 0u;
		uint32_t teamACount = 0u;
		uint32_t teamBOffset = 0u;
		uint32_t teamBCount = 0u;
		uint32_t coverOffset = 0u;
		uint32_t coverCount = 0u;
		uint32_t currentTier = 0u;
		uint32_t swapCount = 0u;
		V3 objectivePosCm{ 2000.0f, 0.0f, 0.0f };
		MovementGait boundGait = MovementGait::Sprint;
		uint8_t teamASuppressing = 1u; // 1 => A suppresses & B bounds; 0 => B suppresses & A bounds
		uint8_t active = 1u;
		uint8_t pad = 0u;
	};

	struct PerActorStepEvent {
		uint8_t arrivedWaypoint = 0u;
		uint8_t arrivedMark = 0u;
		uint8_t pad[2]{};
		uint32_t arrivedKnotIdx = 0u;
		uint64_t arrivedPathHash = 0ull;
		uint64_t arrivedMarkHash = 0ull;
		uint64_t emittedSignalHash = 0ull;
	};
	static_assert( std::is_trivially_copyable_v<PerActorStepEvent> );

private:
	NpcPathAndBlockingConfig cfg_{};
	std::vector<FlatPath> paths_{};
	std::vector<std::string> pathNames_{};
	std::vector<FlatWaypoint> waypoints_{};
	std::vector<WaypointBranch> branches_{};

	std::vector<BlockingMark> marks_{};
	std::vector<ResolvedMark> resolvedMarks_{};

	std::vector<SyncedBeatRuntime> syncedBeats_{};
	std::vector<std::string> syncedBeatNames_{};
	std::vector<SyncedBeatAssignment> beatAssignments_{};

	std::vector<FormationGroupRuntime> formations_{};
	std::vector<FormationMemberRuntime> formationMembers_{};

	std::vector<WalkAndTalkRuntime> walkAndTalks_{};
	std::vector<BoundingOverwatchRuntime> overwatchGroups_{};
	std::vector<uint32_t> overwatchActorIds_{};
	std::vector<V3> overwatchCoverPos_{};

	struct YieldStepState {
		float remainingLateralX = 0.0f;
		float remainingLateralY = 0.0f;
		float targetShoulderTurnRad = 0.0f;
	};
	static_assert( std::is_trivially_copyable_v<YieldStepState> );

	std::vector<ChoreographyActorState> actors_{};
	std::vector<PerActorStepEvent> perActorEvents_{};
	std::vector<YieldStepState> yieldSteps_{};
	std::vector<uint32_t> actorHashBuckets_{};
	std::vector<uint32_t> actorHashNext_{};

	// Deterministic zero-alloc output buffers populated each step
	std::vector<WaypointArrivalEvent> waypointArrivals_{};
	std::vector<BlockingMarkArrivalEvent> markArrivals_{};
	std::vector<uint64_t> emittedSignals_{};
	std::vector<uint32_t> formationsInPosition_{};

	PathRouteCallback navRouteCallback_{};

	[[nodiscard]] float gaitSpeedCmps( MovementGait g ) const noexcept {
		switch ( g ) {
			case MovementGait::Sneak:
				return cfg_.gaitSpeedSneakCmps;
			case MovementGait::Walk:
				return cfg_.gaitSpeedWalkCmps;
			case MovementGait::BriskWalk:
				return cfg_.gaitSpeedBriskWalkCmps;
			case MovementGait::Jog:
				return cfg_.gaitSpeedJogCmps;
			case MovementGait::Sprint:
				return cfg_.gaitSpeedSprintCmps;
			case MovementGait::CrouchWalk:
				return cfg_.gaitSpeedCrouchWalkCmps;
			case MovementGait::StrafeReady:
				return cfg_.gaitSpeedStrafeReadyCmps;
			case MovementGait::WoundedLimp:
				return cfg_.gaitSpeedWoundedLimpCmps;
			case MovementGait::Fly3D:
				return cfg_.gaitSpeedFly3dCmps;
		}
		return cfg_.gaitSpeedWalkCmps;
	}

	[[nodiscard]] static uint32_t hashActorId( uint32_t id ) noexcept {
		id ^= id >> 16u;
		id *= 0x7FEB352Du;
		id ^= id >> 15u;
		id *= 0x846CA68Bu;
		id ^= id >> 16u;
		return id;
	}

	void rehashActorTable( size_t newBucketCount ) {
		size_t b = 64u;
		while ( b < newBucketCount )
			b <<= 1u;
		actorHashBuckets_.assign( b, kInvalidIndex );
		actorHashNext_.assign( actors_.size(), kInvalidIndex );
		const size_t mask = b - 1u;
		for ( size_t i = 0u; i < actors_.size(); ++i ) {
			const size_t bucket = static_cast<size_t>( hashActorId( actors_[i].actorId ) ) & mask;
			actorHashNext_[i] = actorHashBuckets_[bucket];
			actorHashBuckets_[bucket] = static_cast<uint32_t>( i );
		}
	}

	[[nodiscard]] uint32_t findSlotByActorId( uint32_t actorId ) const noexcept {
		if ( actorHashBuckets_.empty() )
			return kInvalidIndex;
		const size_t mask = actorHashBuckets_.size() - 1u;
		uint32_t s = actorHashBuckets_[static_cast<size_t>( hashActorId( actorId ) ) & mask];
		while ( s != kInvalidIndex ) {
			if ( actors_[s].actorId == actorId )
				return s;
			s = actorHashNext_[s];
		}
		return kInvalidIndex;
	}

	void resolveAllDynamicMarks( const DynamicStagingContext& ctx ) noexcept {
		for ( size_t i = 0u; i < marks_.size(); ++i ) {
			const BlockingMark& m = marks_[i];
			ResolvedMark rm{};
			rm.posCm = m.posCm;
			rm.facingYawRad = m.facingYawRad;
			rm.gazeTargetCm = m.gazeTargetCm;
			rm.hasGazeTarget = m.hasGazeTarget;

			switch ( m.anchorKind ) {
				case RelativeAnchorKind::WorldStatic:
					break;

				case RelativeAnchorKind::BehindCoverFromTarget: {
					float bestDist2 = 1e30f;
					const CoverSegmentRef* bestCover = nullptr;
					for ( const auto& seg : ctx.coverSegments ) {
						if ( seg.intact == 0u )
							continue;
						const float dx = seg.posCm[0] - m.posCm.x;
						const float dy = seg.posCm[1] - m.posCm.y;
						const float d2 = dx * dx + dy * dy;
						if ( d2 < bestDist2 ) {
							bestDist2 = d2;
							bestCover = &seg;
						}
					}
					if ( bestCover ) {
						// Place on opposite side of cover from primaryTargetPosCm
						const float toTx = ctx.primaryTargetPosCm.x - bestCover->posCm[0];
						const float toTy = ctx.primaryTargetPosCm.y - bestCover->posCm[1];
						const float len = std::sqrt( toTx * toTx + toTy * toTy );
						const float awayX = len > 1e-4f ? ( -toTx / len ) : -bestCover->normal[0];
						const float awayY = len > 1e-4f ? ( -toTy / len ) : -bestCover->normal[1];
						const float standoff = std::max( 35.0f, bestCover->standoffCm );
						rm.posCm = V3{ bestCover->posCm[0] + awayX * standoff,
									   bestCover->posCm[1] + awayY * standoff, bestCover->posCm[2] };
						rm.facingYawRad = std::atan2( -awayY, -awayX );
						rm.gazeTargetCm = ctx.primaryTargetPosCm;
						rm.hasGazeTarget = true;
					} else {
						// All cover destroyed: fallback tactical standoff away from target
						const float dx = m.posCm.x - ctx.primaryTargetPosCm.x;
						const float dy = m.posCm.y - ctx.primaryTargetPosCm.y;
						const float len = std::sqrt( dx * dx + dy * dy );
						const float ux = len > 1e-4f ? dx / len : 1.0f;
						const float uy = len > 1e-4f ? dy / len : 0.0f;
						rm.posCm = V3{ ctx.primaryTargetPosCm.x + ux * m.anchorOffsetDistCm,
									   ctx.primaryTargetPosCm.y + uy * m.anchorOffsetDistCm, m.posCm.z };
						rm.facingYawRad = std::atan2( -uy, -ux );
					}
					break;
				}

				case RelativeAnchorKind::TargetBlindSpotArc: {
					const float baseYaw =
						std::atan2( -ctx.primaryTargetForward.y, -ctx.primaryTargetForward.x ) +
						m.anchorAngleOffsetRad;
					rm.posCm = V3{
						ctx.primaryTargetPosCm.x + std::cos( baseYaw ) * m.anchorOffsetDistCm,
						ctx.primaryTargetPosCm.y + std::sin( baseYaw ) * m.anchorOffsetDistCm,
						ctx.primaryTargetPosCm.z,
					};
					rm.facingYawRad = wrapAngleRad( baseYaw + kChoreoPi );
					rm.gazeTargetCm = ctx.primaryTargetPosCm;
					rm.hasGazeTarget = true;
					break;
				}

				case RelativeAnchorKind::UpwindOfTarget: {
					// Wind vector points from -> to; upwind direction is -normalize(wind)
					const float wLen = std::sqrt( ctx.windVelocityMps.x * ctx.windVelocityMps.x +
												  ctx.windVelocityMps.y * ctx.windVelocityMps.y );
					const float ux = wLen > 1e-4f ? ( -ctx.windVelocityMps.x / wLen ) : 1.0f;
					const float uy = wLen > 1e-4f ? ( -ctx.windVelocityMps.y / wLen ) : 0.0f;
					rm.posCm = V3{
						ctx.primaryTargetPosCm.x + ux * m.anchorOffsetDistCm,
						ctx.primaryTargetPosCm.y + uy * m.anchorOffsetDistCm,
						ctx.primaryTargetPosCm.z,
					};
					rm.facingYawRad = std::atan2( -uy, -ux );
					rm.gazeTargetCm = ctx.primaryTargetPosCm;
					rm.hasGazeTarget = true;
					break;
				}

				case RelativeAnchorKind::SilhouettedAgainstLight: {
					const LightSourceRef* bestLight = nullptr;
					float bestLux = -1.0f;
					for ( const auto& ls : ctx.lightSources ) {
						if ( ls.intensityLux > bestLux ) {
							bestLux = ls.intensityLux;
							bestLight = &ls;
						}
					}
					if ( bestLight ) {
						const V3 viewer = ctx.camera.valid ? V3{ ctx.camera.posCm[0], ctx.camera.posCm[1],
																 ctx.camera.posCm[2] }
														   : ctx.primaryTargetPosCm;
						const float dx = viewer.x - bestLight->posCm[0];
						const float dy = viewer.y - bestLight->posCm[1];
						const float len = std::sqrt( dx * dx + dy * dy );
						const float ux = len > 1e-4f ? dx / len : 1.0f;
						const float uy = len > 1e-4f ? dy / len : 0.0f;
						const float dist = std::min( m.anchorOffsetDistCm, std::max( 60.0f, len * 0.4f ) );
						rm.posCm =
							V3{ bestLight->posCm[0] + ux * dist, bestLight->posCm[1] + uy * dist, m.posCm.z };
						rm.facingYawRad = std::atan2( uy, ux );
						rm.gazeTargetCm = viewer;
						rm.hasGazeTarget = true;
					}
					break;
				}

				case RelativeAnchorKind::ConversationalSemiCircleCheatedToCamera: {
					// Open semi-circle centered at m.posCm, oriented so its open face points
					// straight toward the player camera (stage/film "cheating out").
					const float camDx =
						( ctx.camera.valid ? ctx.camera.posCm[0] : ctx.playerPosCm.x ) - m.posCm.x;
					const float camDy =
						( ctx.camera.valid ? ctx.camera.posCm[1] : ctx.playerPosCm.y ) - m.posCm.y;
					const float toCamYaw = std::atan2( camDy, camDx );
					const float backCenterYaw = wrapAngleRad( toCamYaw + kChoreoPi );
					const float openSpanRad = cfg_.cameraCheatOpenAngleDeg * kChoreoDegToRad;
					const uint32_t n = std::max<uint32_t>( 1u, m.conversationSlotCount );
					const float frac =
						( n > 1u )
							? ( static_cast<float>( m.conversationSlotIdx ) / static_cast<float>( n - 1u ) -
								0.5f )
							: 0.0f;
					const float slotAngle = backCenterYaw + frac * openSpanRad + m.anchorAngleOffsetRad;
					rm.posCm = V3{
						m.posCm.x + std::cos( slotAngle ) * m.anchorOffsetDistCm,
						m.posCm.y + std::sin( slotAngle ) * m.anchorOffsetDistCm,
						m.posCm.z,
					};
					// Cheat torso/facing 35% toward camera while still engaging conversation center!
					const float towardCenterYaw = wrapAngleRad( slotAngle + kChoreoPi );
					const float diffToCam = wrapAngleRad( toCamYaw - towardCenterYaw );
					rm.facingYawRad = wrapAngleRad( towardCenterYaw + 0.35f * diffToCam );
					rm.gazeTargetCm = m.posCm;
					rm.hasGazeTarget = true;
					break;
				}
			}
			resolvedMarks_[i] = rm;
		}
	}

	[[nodiscard]] V3 computeFormationLocalOffset( FormationPreset preset, uint32_t slotIdx, float spacingCm,
												  V3 customOffset ) const noexcept {
		// Local frame: +X = leader forward, +Y = leader right
		const float row = static_cast<float>( ( slotIdx / 2u ) + 1u );
		const float side = ( ( slotIdx & 1u ) == 0u ) ? -1.0f : 1.0f;
		switch ( preset ) {
			case FormationPreset::Column:
				return V3{ -spacingCm * static_cast<float>( slotIdx + 1u ), 0.0f, 0.0f };
			case FormationPreset::Wedge:
				return V3{ -spacingCm * row, side * spacingCm * row * 0.85f, 0.0f };
			case FormationPreset::EchelonLeft:
				return V3{ -spacingCm * static_cast<float>( slotIdx + 1u ) * 0.75f,
						   -spacingCm * static_cast<float>( slotIdx + 1u ) * 0.75f, 0.0f };
			case FormationPreset::EchelonRight:
				return V3{ -spacingCm * static_cast<float>( slotIdx + 1u ) * 0.75f,
						   spacingCm * static_cast<float>( slotIdx + 1u ) * 0.75f, 0.0f };
			case FormationPreset::SkirmishLine: {
				const float k = static_cast<float>( ( slotIdx / 2u ) + 1u ) * side;
				return V3{ -spacingCm * 0.35f, k * spacingCm, 0.0f };
			}
			case FormationPreset::ProtectiveRing: {
				const float ang = kChoreoTwoPi * static_cast<float>( slotIdx ) / 6.0f;
				return V3{ std::cos( ang ) * spacingCm, std::sin( ang ) * spacingCm, 0.0f };
			}
			case FormationPreset::CompanionSideFollow:
				return V3{ -spacingCm * 0.55f, side * spacingCm * 0.85f, 0.0f };
			case FormationPreset::Custom:
				return customOffset;
		}
		return V3{ -spacingCm, 0.0f, 0.0f };
	}

	void updateFormationsPrePass() noexcept {
		formationsInPosition_.clear();
		for ( auto& fg : formations_ ) {
			if ( fg.active == 0u )
				continue;
			// Narrow corridor auto-collapse to single-file Column, fan back when corridor opens!
			if ( fg.corridorWidthCm < fg.narrowCorridorThresholdCm )
				fg.effectivePreset = FormationPreset::Column;
			else
				fg.effectivePreset = fg.preset;

			V3 leaderPos{ 0.0f, 0.0f, 0.0f };
			float leaderYaw = 0.0f;
			float leaderSpeed = cfg_.gaitSpeedWalkCmps;
			if ( fg.leaderSlotIdx != kInvalidIndex && fg.leaderSlotIdx < actors_.size() ) {
				const auto& ldr = actors_[fg.leaderSlotIdx];
				leaderPos = ldr.positionCm();
				leaderYaw = ldr.yawRad;
				leaderSpeed = ldr.speedCmps;
			}

			const float cy = std::cos( leaderYaw );
			const float sy = std::sin( leaderYaw );
			bool allReady = ( fg.memberCount > 0u );

			for ( uint32_t m = 0u; m < fg.memberCount; ++m ) {
				auto& mem = formationMembers_[fg.memberOffset + m];
				if ( mem.actorSlotIdx == kInvalidIndex || mem.actorSlotIdx >= actors_.size() )
					continue;
				const auto& act = actors_[mem.actorSlotIdx];
				if ( act.isIncapacitated() )
					continue;

				const V3 local =
					computeFormationLocalOffset( fg.effectivePreset, m, fg.spacingCm, mem.customLocalOffsetCm );
				// Rotate local (+X fwd, +Y right) by leaderYaw
				const V3 worldSlot{
					leaderPos.x + local.x * cy - local.y * sy,
					leaderPos.y + local.x * sy + local.y * cy,
					leaderPos.z + local.z,
				};
				mem.computedWorldTargetCm = worldSlot;
				mem.computedTargetYawRad = leaderYaw;

				const float dx = worldSlot.x - act.posCm[0];
				const float dy = worldSlot.y - act.posCm[1];
				const float dz = worldSlot.z - act.posCm[2];
				const float dist = std::sqrt( dx * dx + dy * dy + dz * dz );

				const float baseSpeed = std::max( leaderSpeed, cfg_.gaitSpeedWalkCmps );
				if ( dist <= cfg_.formationInPositionToleranceCm ) {
					mem.inPosition = 1u;
					mem.computedTargetSpeedCmps = leaderSpeed;
				} else {
					mem.inPosition = 0u;
					allReady = false;
					if ( dist >= fg.slowDownBandCm ) {
						mem.computedTargetSpeedCmps = baseSpeed * fg.catchUpSpeedScale;
					} else {
						const float alpha = clamp01( dist / std::max( 1.0f, fg.slowDownBandCm ) );
						mem.computedTargetSpeedCmps =
							leaderSpeed + ( baseSpeed * fg.catchUpSpeedScale - leaderSpeed ) * alpha;
					}
				}
			}

			fg.allInPosition = allReady ? 1u : 0u;
			if ( allReady && formationsInPosition_.size() < formationsInPosition_.capacity() )
				formationsInPosition_.push_back( fg.groupId );
		}
	}

	void updateWalkAndTalkPrePass( const DynamicStagingContext& ctx ) noexcept {
		for ( auto& wt : walkAndTalks_ ) {
			if ( wt.active == 0u || wt.companionSlotIdx == kInvalidIndex ||
				 wt.companionSlotIdx >= actors_.size() )
				continue;
			auto& comp = actors_[wt.companionSlotIdx];
			if ( comp.isIncapacitated() )
				continue;

			// Determine guide waypoint target ahead of player
			V3 goalPos = V3{
				ctx.playerPosCm.x + ctx.playerForward.x * wt.desiredLeadCm,
				ctx.playerPosCm.y + ctx.playerForward.y * wt.desiredLeadCm,
				ctx.playerPosCm.z,
			};
			if ( wt.guidePathIdx != kInvalidIndex && wt.guidePathIdx < paths_.size() ) {
				const auto& p = paths_[wt.guidePathIdx];
				if ( p.wpCount > 0u ) {
					const auto& wp = waypoints_[p.wpOffset + std::min( wt.guideKnotIdx, p.wpCount - 1u )];
					goalPos = V3{ wp.posCm[0], wp.posCm[1], wp.posCm[2] };
					const float dwp = std::hypot( goalPos.x - comp.posCm[0], goalPos.y - comp.posCm[1] );
					if ( dwp <= wp.arrivalRadiusCm && wt.guideKnotIdx + 1u < p.wpCount )
						++wt.guideKnotIdx;
				}
			}

			// Compute signed projection of companion ahead of player along player forward / path direction
			const float relX = comp.posCm[0] - ctx.playerPosCm.x;
			const float relY = comp.posCm[1] - ctx.playerPosCm.y;
			const float distToPlayer = std::hypot( relX, relY );
			const float alongFwd = relX * ctx.playerForward.x + relY * ctx.playerForward.y;

			comp.mode = static_cast<uint8_t>( ActorChoreoMode::WalkAndTalk );
			comp.desiredTargetCm[0] = goalPos.x;
			comp.desiredTargetCm[1] = goalPos.y;
			comp.desiredTargetCm[2] = goalPos.z;

			// Player stopped => companion pauses, turns back to face player, pauses dialogue beat
			if ( ctx.playerStoppedSec >= wt.playerStopPauseSec ) {
				wt.waitingForPlayer = 1u;
				wt.dialoguePacingFactor = 0.0f;
				comp.dialoguePacingFactor = 0.0f;
				comp.gaitSpeedScale = 0.0f;
				comp.gesture = static_cast<uint8_t>( NpcGesture::PauseLookBack );
				comp.facingMode = static_cast<uint8_t>( FacingMode::LookAtPoint );
				comp.gazeTargetCm[0] = ctx.playerPosCm.x;
				comp.gazeTargetCm[1] = ctx.playerPosCm.y;
				comp.gazeTargetCm[2] = ctx.playerPosCm.z;
				comp.flags |= ChoreographyActorState::kFlagHasGaze;
				comp.desiredYawRad =
					std::atan2( ctx.playerPosCm.y - comp.posCm[1], ctx.playerPosCm.x - comp.posCm[0] );
			} else if ( alongFwd > wt.maxAheadCm ) {
				// Companion got too far ahead => slow down and look back over shoulder
				wt.waitingForPlayer = 1u;
				wt.dialoguePacingFactor = 0.35f;
				comp.dialoguePacingFactor = 0.35f;
				comp.gait = static_cast<uint8_t>( MovementGait::Sneak );
				comp.gaitSpeedScale = 0.35f;
				comp.gesture = static_cast<uint8_t>( NpcGesture::PauseLookBack );
				comp.facingMode = static_cast<uint8_t>( FacingMode::LookAtPoint );
				comp.gazeTargetCm[0] = ctx.playerPosCm.x;
				comp.gazeTargetCm[1] = ctx.playerPosCm.y;
				comp.gazeTargetCm[2] = ctx.playerPosCm.z;
			} else {
				// Elastic gait & speed matching to player live speed!
				wt.waitingForPlayer = 0u;
				wt.dialoguePacingFactor = 1.0f;
				comp.dialoguePacingFactor = 1.0f;
				comp.gesture = static_cast<uint8_t>( NpcGesture::Converse );
				comp.facingMode = static_cast<uint8_t>( FacingMode::AlongPath );
				const float pSpd = ctx.playerSpeedCmps;
				if ( pSpd >= cfg_.gaitSpeedJogCmps * 1.15f ||
					 ( alongFwd < -wt.catchUpBehindCm && distToPlayer > wt.catchUpBehindCm ) ) {
					comp.gait = static_cast<uint8_t>( MovementGait::Sprint );
					comp.gaitSpeedScale = std::clamp(
						std::max( pSpd, cfg_.gaitSpeedSprintCmps ) / cfg_.gaitSpeedSprintCmps, 0.85f, 1.25f );
				} else if ( pSpd >= cfg_.gaitSpeedBriskWalkCmps * 1.1f ) {
					comp.gait = static_cast<uint8_t>( MovementGait::Jog );
					comp.gaitSpeedScale = std::clamp( pSpd / cfg_.gaitSpeedJogCmps, 0.7f, 1.2f );
				} else {
					comp.gait = static_cast<uint8_t>( MovementGait::Walk );
					comp.gaitSpeedScale = std::clamp(
						std::max( pSpd, cfg_.gaitSpeedSneakCmps ) / cfg_.gaitSpeedWalkCmps, 0.6f, 1.25f );
				}
			}
		}
	}

	void updateOverwatchPrePass() noexcept {
		for ( auto& ow : overwatchGroups_ ) {
			if ( ow.active == 0u || ow.coverCount == 0u )
				continue;

			const uint32_t boundOff = ow.teamASuppressing != 0u ? ow.teamBOffset : ow.teamAOffset;
			const uint32_t boundCnt = ow.teamASuppressing != 0u ? ow.teamBCount : ow.teamACount;
			const uint32_t suppOff = ow.teamASuppressing != 0u ? ow.teamAOffset : ow.teamBOffset;
			const uint32_t suppCnt = ow.teamASuppressing != 0u ? ow.teamACount : ow.teamBCount;

			const uint32_t targetTier = std::min( ow.currentTier, ow.coverCount - 1u );
			const V3 tierCover = overwatchCoverPos_[ow.coverOffset + targetTier];

			// Suppressing team holds cover in WallCover + SuppressiveFire facing objective
			for ( uint32_t i = 0u; i < suppCnt; ++i ) {
				const uint32_t slot = findSlotByActorId( overwatchActorIds_[suppOff + i] );
				if ( slot == kInvalidIndex || actors_[slot].isIncapacitated() )
					continue;
				auto& a = actors_[slot];
				a.mode = static_cast<uint8_t>( ActorChoreoMode::Overwatch );
				a.overwatchRole = static_cast<uint8_t>( OverwatchRole::Suppressing );
				a.posture = static_cast<uint8_t>( BlockingPosture::WallCover );
				a.gesture = static_cast<uint8_t>( NpcGesture::SuppressiveFire );
				a.desiredTargetCm[0] = a.posCm[0];
				a.desiredTargetCm[1] = a.posCm[1];
				a.desiredTargetCm[2] = a.posCm[2];
				a.desiredYawRad =
					std::atan2( ow.objectivePosCm.y - a.posCm[1], ow.objectivePosCm.x - a.posCm[0] );
			}

			// Bounding team sprints to next forward cover tier (spread laterally by index)
			for ( uint32_t i = 0u; i < boundCnt; ++i ) {
				const uint32_t slot = findSlotByActorId( overwatchActorIds_[boundOff + i] );
				if ( slot == kInvalidIndex || actors_[slot].isIncapacitated() )
					continue;
				auto& a = actors_[slot];
				const float latOffset =
					( static_cast<float>( i ) - 0.5f * static_cast<float>( std::max( 1u, boundCnt ) - 1u ) ) *
					95.0f;
				a.mode = static_cast<uint8_t>( ActorChoreoMode::Overwatch );
				a.overwatchRole = static_cast<uint8_t>( OverwatchRole::Bounding );
				a.gait = static_cast<uint8_t>( ow.boundGait );
				a.gaitSpeedScale = 1.0f;
				a.posture = static_cast<uint8_t>( BlockingPosture::Standing );
				a.gesture = static_cast<uint8_t>( NpcGesture::None );
				a.desiredTargetCm[0] = tierCover.x;
				a.desiredTargetCm[1] = tierCover.y + latOffset;
				a.desiredTargetCm[2] = tierCover.z;
			}
		}
	}

#if defined( __clang__ ) || defined( __GNUC__ )
	__attribute__( ( noinline ) )
#endif
	void stepSingleActor( size_t idx, float dtSec ) noexcept {
		auto& a = actors_[idx];
		auto& ev = perActorEvents_[idx];
		ev = PerActorStepEvent{};

		if ( ( a.flags & ChoreographyActorState::kFlagActive ) == 0u || a.isIncapacitated() ) {
			a.velCmps[0] = a.velCmps[1] = a.velCmps[2] = 0.0f;
			a.speedCmps = 0.0f;
			return;
		}
		const float safeDt = ( std::isfinite( dtSec ) && dtSec > 0.0f ) ? dtSec : 0.0f;
		const float maxTurn = cfg_.turnRateRadPerSec * safeDt;

		if ( a.gestureTimerSec > 0.0f ) {
			a.gestureTimerSec = std::max( 0.0f, a.gestureTimerSec - safeDt );
		}

		// Yield timer & smooth bounded lateral yield step (doorway etiquette)
		auto& ys = yieldSteps_[idx];
		if ( a.yieldTimerSec > 0.0f ) {
			a.yieldTimerSec = std::max( 0.0f, a.yieldTimerSec - safeDt );
			if ( a.yieldTimerSec <= 0.0f ) {
				a.flags &= ~ChoreographyActorState::kFlagYielding;
				ys.remainingLateralX = 0.0f;
				ys.remainingLateralY = 0.0f;
				ys.targetShoulderTurnRad = 0.0f;
			} else {
				const float turnErr = ys.targetShoulderTurnRad - a.shoulderTurnRad;
				a.shoulderTurnRad += std::clamp( turnErr, -maxTurn, maxTurn );
			}
		}
		if ( !a.isYielding() && std::abs( a.shoulderTurnRad ) > 1e-4f ) {
			a.shoulderTurnRad += std::clamp( -a.shoulderTurnRad, -maxTurn, maxTurn );
			if ( std::abs( a.shoulderTurnRad ) <= 1e-4f ) {
				a.shoulderTurnRad = 0.0f;
			}
		}
		if ( a.isYielding() ) {
			const float remDist = std::hypot( ys.remainingLateralX, ys.remainingLateralY );
			if ( remDist > 1e-4f && safeDt > 1e-6f ) {
				const float yieldSpeed = std::max( cfg_.gaitSpeedWalkCmps, cfg_.gaitSpeedStrafeReadyCmps );
				const float stepDist = std::min( remDist, yieldSpeed * safeDt );
				const float invR = 1.0f / remDist;
				const float dirX = ys.remainingLateralX * invR;
				const float dirY = ys.remainingLateralY * invR;
				const float stepX = dirX * stepDist;
				const float stepY = dirY * stepDist;
				a.posCm[0] += stepX;
				a.posCm[1] += stepY;
				ys.remainingLateralX -= stepX;
				ys.remainingLateralY -= stepY;
				const float actualSpeed = stepDist / safeDt;
				a.velCmps[0] = dirX * actualSpeed;
				a.velCmps[1] = dirY * actualSpeed;
				a.velCmps[2] = 0.0f;
				a.speedCmps = actualSpeed;
			} else {
				a.velCmps[0] = a.velCmps[1] = a.velCmps[2] = 0.0f;
				a.speedCmps = 0.0f;
			}
			return;
		}

		auto updateBrakingHint = [&]( float distToGoal ) noexcept {
			a.distToGoalCm = distToGoal;
			if ( distToGoal <= cfg_.brakingDistanceCm ) {
				a.brakingAlpha01 = clamp01( 1.0f - distToGoal / std::max( 1.0f, cfg_.brakingDistanceCm ) );
				a.warpWindowActive = 1u;
				const float yawDiff = wrapAngleRad( a.desiredYawRad - a.yawRad );
				a.suggestedPlantFoot =
					static_cast<uint8_t>( yawDiff >= 0.0f ? PlantFootHint::Left : PlantFootHint::Right );
			} else {
				a.brakingAlpha01 = 0.0f;
				a.warpWindowActive = 0u;
				a.suggestedPlantFoot = static_cast<uint8_t>( PlantFootHint::Auto );
			}
		};

		auto moveTowardTarget = [&]( V3 target, float desiredSpeed, float arrivalRad,
									 bool allow3D ) noexcept -> bool {
			const float dx = target.x - a.posCm[0];
			const float dy = target.y - a.posCm[1];
			const float dz = allow3D ? ( target.z - a.posCm[2] ) : 0.0f;
			const float dist = std::sqrt( dx * dx + dy * dy + dz * dz );
			const float effSpeed = std::max( 0.0f, desiredSpeed );

			if ( dist <= 1e-4f || effSpeed <= 1e-4f || safeDt <= 1e-6f ) {
				updateBrakingHint( dist );
				a.velCmps[0] = a.velCmps[1] = a.velCmps[2] = 0.0f;
				a.speedCmps = 0.0f;
				const float err = wrapAngleRad( a.desiredYawRad - a.yawRad );
				a.yawRad = wrapAngleRad( a.yawRad + std::clamp( err, -maxTurn, maxTurn ) );
				return dist <= arrivalRad;
			}

			// Smooth bounded convergence per dtSec (never teleports across arrivalRad!)
			const float stepDist = std::min( dist, effSpeed * safeDt );
			const float invD = 1.0f / dist;
			const float actualSpeed = stepDist / safeDt;
			const float vx = dx * invD * actualSpeed;
			const float vy = dy * invD * actualSpeed;
			const float vz = dz * invD * actualSpeed;

			a.posCm[0] += dx * invD * stepDist;
			a.posCm[1] += dy * invD * stepDist;
			if ( allow3D )
				a.posCm[2] += dz * invD * stepDist;
			a.velCmps[0] = vx;
			a.velCmps[1] = vy;
			a.velCmps[2] = vz;
			a.speedCmps = actualSpeed;

			if ( a.facingMode == static_cast<uint8_t>( FacingMode::AlongPath ) && actualSpeed > 1e-2f &&
				 std::hypot( dx, dy ) > 1e-4f ) {
				a.desiredYawRad = std::atan2( dy, dx );
			}
			const float err = wrapAngleRad( a.desiredYawRad - a.yawRad );
			a.yawRad = wrapAngleRad( a.yawRad + std::clamp( err, -maxTurn, maxTurn ) );

			const float remDist = std::max( 0.0f, dist - stepDist );
			updateBrakingHint( remDist );
			return remDist <= arrivalRad;
		};

		const auto mode = a.choreoMode();
		switch ( mode ) {
			case ActorChoreoMode::Idle:
			case ActorChoreoMode::PairedBeat:
				a.velCmps[0] = a.velCmps[1] = a.velCmps[2] = 0.0f;
				a.speedCmps = 0.0f;
				break;

			case ActorChoreoMode::FollowingPath: {
				if ( a.activePathIdx == kInvalidIndex || a.activePathIdx >= paths_.size() )
					break;
				const FlatPath& path = paths_[a.activePathIdx];
				if ( path.wpCount == 0u )
					break;

				const uint32_t knot = std::min( a.currentKnotIdx, path.wpCount - 1u );
				const FlatWaypoint& wp = waypoints_[path.wpOffset + knot];
				const bool allow3D = ( wp.gait == MovementGait::Fly3D );
				const V3 knotGoal{ wp.posCm[0], wp.posCm[1], wp.posCm[2] };

				// Currently dwelling or waiting for signal at this waypoint?
				if ( a.isDwelling() || a.isWaitingForSignal() ) {
					a.velCmps[0] = a.velCmps[1] = a.velCmps[2] = 0.0f;
					a.speedCmps = 0.0f;
					if ( a.isDwelling() ) {
						a.dwellRemainingSec = std::max( 0.0f, a.dwellRemainingSec - safeDt );
						if ( a.dwellRemainingSec <= 0.0f )
							a.flags &= ~ChoreographyActorState::kFlagDwelling;
					}
					// ScanArc sweep while dwelling/waiting
					if ( wp.facingMode == FacingMode::ScanArc ) {
						a.scanPhaseSec += safeDt;
						const float halfArcRad = 0.5f * wp.scanArcDeg * kChoreoDegToRad;
						a.desiredYawRad =
							wrapAngleRad( wp.fixedYawRad + std::sin( a.scanPhaseSec * 1.5f ) * halfArcRad );
					} else if ( wp.facingMode == FacingMode::FixedYaw ) {
						a.desiredYawRad = wp.fixedYawRad;
					} else if ( wp.facingMode == FacingMode::LookAtPoint ) {
						a.desiredYawRad =
							std::atan2( wp.lookAtPointCm[1] - a.posCm[1], wp.lookAtPointCm[0] - a.posCm[0] );
					}
					const float err = wrapAngleRad( a.desiredYawRad - a.yawRad );
					a.yawRad = wrapAngleRad( a.yawRad + std::clamp( err, -maxTurn, maxTurn ) );

					if ( !a.isDwelling() && !a.isWaitingForSignal() )
						advancePathKnot( a, path, knot );
					break;
				}

				a.gait = static_cast<uint8_t>( wp.gait );
				a.facingMode = static_cast<uint8_t>( wp.facingMode );
				const float speed = gaitSpeedCmps( wp.gait ) * a.gaitSpeedScale;

				if ( wp.facingMode == FacingMode::FixedYaw ) {
					a.desiredYawRad = wp.fixedYawRad;
				} else if ( wp.facingMode == FacingMode::LookAtPoint ) {
					a.desiredYawRad =
						std::atan2( wp.lookAtPointCm[1] - a.posCm[1], wp.lookAtPointCm[0] - a.posCm[0] );
				} else if ( wp.facingMode == FacingMode::ScanArc ) {
					a.scanPhaseSec += safeDt;
					const float halfArcRad = 0.5f * wp.scanArcDeg * kChoreoDegToRad;
					a.desiredYawRad =
						wrapAngleRad( wp.fixedYawRad + std::sin( a.scanPhaseSec * 1.5f ) * halfArcRad );
				}

				// One-shot path already completed: smoothly finish settling onto final waypoint at bounded speed.
				if ( a.isPathCompleted() ) {
					const float rx = knotGoal.x - a.posCm[0];
					const float ry = knotGoal.y - a.posCm[1];
					const float rz = allow3D ? ( knotGoal.z - a.posCm[2] ) : 0.0f;
					const float rem = std::sqrt( rx * rx + ry * ry + rz * rz );
					if ( rem > 1e-2f && speed > 1e-4f && safeDt > 1e-6f ) {
						(void)moveTowardTarget( knotGoal, speed, 0.0f, allow3D );
					} else {
						a.velCmps[0] = a.velCmps[1] = a.velCmps[2] = 0.0f;
						a.speedCmps = 0.0f;
						a.distToGoalCm = 0.0f;
						const float err = wrapAngleRad( a.desiredYawRad - a.yawRad );
						a.yawRad = wrapAngleRad( a.yawRad + std::clamp( err, -maxTurn, maxTurn ) );
					}
					break;
				}

				bool arrivedAtKnot = false;
				const bool useSplineSeg =
					( path.useSpline != 0u && path.wpCount >= 3u &&
					  ( path.mode != PathPlaybackMode::LinearOneShot || knot > 0u ) );

				if ( useSplineSeg ) {
					uint32_t prevIdx = 0u;
					uint32_t prev2Idx = 0u;
					uint32_t nextIdx = 0u;
					if ( path.mode == PathPlaybackMode::LinearOneShot ) {
						prevIdx = knot - 1u;
						prev2Idx = ( prevIdx > 0u ) ? ( prevIdx - 1u ) : 0u;
						nextIdx = std::min( knot + 1u, path.wpCount - 1u );
					} else if ( path.mode == PathPlaybackMode::PingPong ) {
						const bool rev = ( a.flags & ChoreographyActorState::kFlagPingPongRev ) != 0u;
						if ( !rev ) {
							prevIdx = ( knot > 0u ) ? ( knot - 1u ) : 0u;
							prev2Idx = ( prevIdx > 0u ) ? ( prevIdx - 1u ) : 0u;
							nextIdx = std::min( knot + 1u, path.wpCount - 1u );
						} else {
							prevIdx = std::min( knot + 1u, path.wpCount - 1u );
							prev2Idx = std::min( prevIdx + 1u, path.wpCount - 1u );
							nextIdx = ( knot > 0u ) ? ( knot - 1u ) : 0u;
						}
					} else {
						prevIdx = ( knot > 0u ) ? ( knot - 1u ) : ( path.wpCount - 1u );
						prev2Idx = ( prevIdx > 0u ) ? ( prevIdx - 1u ) : ( path.wpCount - 1u );
						nextIdx = ( knot + 1u ) % path.wpCount;
					}

					const auto& p0 = waypoints_[path.wpOffset + prev2Idx];
					const auto& p1 = waypoints_[path.wpOffset + prevIdx];
					const auto& p3 = waypoints_[path.wpOffset + nextIdx];
					const V3 v0{ p0.posCm[0], p0.posCm[1], p0.posCm[2] };
					const V3 v1{ p1.posCm[0], p1.posCm[1], p1.posCm[2] };
					const V3 v2 = knotGoal;
					const V3 v3{ p3.posCm[0], p3.posCm[1], p3.posCm[2] };

					const float chordLen =
						allow3D ? std::sqrt( ( v2.x - v1.x ) * ( v2.x - v1.x ) + ( v2.y - v1.y ) * ( v2.y - v1.y ) +
											 ( v2.z - v1.z ) * ( v2.z - v1.z ) )
								: std::hypot( v2.x - v1.x, v2.y - v1.y );
					if ( a.splineT <= 0.0f && chordLen > 1e-2f ) {
						const float fromP1x = a.posCm[0] - v1.x;
						const float fromP1y = a.posCm[1] - v1.y;
						const float fromP1z = allow3D ? ( a.posCm[2] - v1.z ) : 0.0f;
						const float dFromP1 = std::sqrt( fromP1x * fromP1x + fromP1y * fromP1y + fromP1z * fromP1z );
						if ( dFromP1 < chordLen * 0.5f ) {
							const float proj = ( fromP1x * ( v2.x - v1.x ) + fromP1y * ( v2.y - v1.y ) +
												 fromP1z * ( v2.z - v1.z ) ) /
											   ( chordLen * chordLen );
							if ( proj > 0.0f ) {
								a.splineT = clamp01( proj );
							}
						}
					}

					const float effSpeed = std::max( 0.0f, speed );
					const float stepBudget = effSpeed * safeDt;
					const V3 curCurvePt = sampleCatmullRom( v0, v1, v2, v3, a.splineT, cfg_.catmullRomTension );
					const float offX = curCurvePt.x - a.posCm[0];
					const float offY = curCurvePt.y - a.posCm[1];
					const float offZ = allow3D ? ( curCurvePt.z - a.posCm[2] ) : 0.0f;
					const float offCurveDist = std::sqrt( offX * offX + offY * offY + offZ * offZ );

					if ( effSpeed > 1e-4f && safeDt > 1e-6f ) {
						const V3 tangCur =
							sampleCatmullRomTangent( v0, v1, v2, v3, a.splineT, cfg_.catmullRomTension );
						const float tangLen = allow3D ? std::sqrt( tangCur.x * tangCur.x + tangCur.y * tangCur.y +
																   tangCur.z * tangCur.z )
													  : std::hypot( tangCur.x, tangCur.y );
						const float arcScale = std::max( 1.0f, tangLen > 1e-2f ? tangLen : chordLen );
						const float catchUpBand = std::max( wp.arrivalRadiusCm, stepBudget * 2.0f );
						if ( offCurveDist <= catchUpBand ) {
							a.splineT = clamp01( a.splineT + stepBudget / arcScale );
						}
					}

					const V3 moveTarget = sampleCatmullRom( v0, v1, v2, v3, a.splineT, cfg_.catmullRomTension );
					const V3 moveTangent =
						sampleCatmullRomTangent( v0, v1, v2, v3, a.splineT, cfg_.catmullRomTension );
					a.desiredTargetCm[0] = moveTarget.x;
					a.desiredTargetCm[1] = moveTarget.y;
					a.desiredTargetCm[2] = moveTarget.z;

					const float dx = moveTarget.x - a.posCm[0];
					const float dy = moveTarget.y - a.posCm[1];
					const float dz = allow3D ? ( moveTarget.z - a.posCm[2] ) : 0.0f;
					const float distToStep = std::sqrt( dx * dx + dy * dy + dz * dz );

					if ( effSpeed > 1e-4f && safeDt > 1e-6f && distToStep > 1e-5f ) {
						const float stepDist = std::min( distToStep, stepBudget );
						const float invD = 1.0f / distToStep;
						const float actualSpeed = stepDist / safeDt;
						a.posCm[0] += dx * invD * stepDist;
						a.posCm[1] += dy * invD * stepDist;
						if ( allow3D )
							a.posCm[2] += dz * invD * stepDist;
						a.velCmps[0] = dx * invD * actualSpeed;
						a.velCmps[1] = dy * invD * actualSpeed;
						a.velCmps[2] = dz * invD * actualSpeed;
						a.speedCmps = actualSpeed;

						if ( a.facingMode == static_cast<uint8_t>( FacingMode::AlongPath ) ) {
							const float tangXY = std::hypot( moveTangent.x, moveTangent.y );
							if ( distToStep <= std::max( wp.arrivalRadiusCm, stepBudget * 2.0f ) && tangXY > 1e-3f ) {
								a.desiredYawRad = std::atan2( moveTangent.y, moveTangent.x );
							} else if ( std::hypot( dx, dy ) > 1e-4f ) {
								a.desiredYawRad = std::atan2( dy, dx );
							}
						}
					} else {
						a.velCmps[0] = a.velCmps[1] = a.velCmps[2] = 0.0f;
						a.speedCmps = 0.0f;
					}

					const float yawErr = wrapAngleRad( a.desiredYawRad - a.yawRad );
					a.yawRad = wrapAngleRad( a.yawRad + std::clamp( yawErr, -maxTurn, maxTurn ) );

					// Evaluate anticipatory braking and arrival against the ACTUAL waypoint goal!
					const float gx = knotGoal.x - a.posCm[0];
					const float gy = knotGoal.y - a.posCm[1];
					const float gz = allow3D ? ( knotGoal.z - a.posCm[2] ) : 0.0f;
					const float distToKnot = std::sqrt( gx * gx + gy * gy + gz * gz );
					updateBrakingHint( distToKnot );
					arrivedAtKnot = ( distToKnot <= wp.arrivalRadiusCm );
				} else {
					V3 moveTarget = knotGoal;
					if ( path.useNavRoute != 0u && navRouteCallback_.fn != nullptr ) {
						V3 routed[4]{};
						const uint32_t rCnt = navRouteCallback_.query( a.positionCm(), moveTarget, routed, 4u );
						if ( rCnt > 0u )
							moveTarget = routed[0];
					}
					a.desiredTargetCm[0] = moveTarget.x;
					a.desiredTargetCm[1] = moveTarget.y;
					a.desiredTargetCm[2] = moveTarget.z;
					const bool reachedStep = moveTowardTarget( moveTarget, speed, wp.arrivalRadiusCm, allow3D );
					const float gx = knotGoal.x - a.posCm[0];
					const float gy = knotGoal.y - a.posCm[1];
					const float gz = allow3D ? ( knotGoal.z - a.posCm[2] ) : 0.0f;
					const float distToKnot = std::sqrt( gx * gx + gy * gy + gz * gz );
					if ( path.useNavRoute != 0u && navRouteCallback_.fn != nullptr ) {
						updateBrakingHint( distToKnot );
					}
					arrivedAtKnot = ( reachedStep && distToKnot <= wp.arrivalRadiusCm );
				}

				if ( arrivedAtKnot ) {
					a.splineT = 0.0f;
					ev.arrivedWaypoint = 1u;
					ev.arrivedKnotIdx = knot;
					ev.arrivedPathHash = path.pathHash;
					ev.emittedSignalHash = wp.emitSignalHash;

					a.gesture = static_cast<uint8_t>( wp.gesture );
					if ( wp.dwellSec > 0.0f ) {
						const float jitter =
							wp.dwellJitterSec > 0.0f
								? ( deterministicUnitFloat( path.rngSeed, a.actorId, path.pathHash, knot,
															a.rngStep++ ) *
										2.0f -
									1.0f ) *
									  wp.dwellJitterSec
								: 0.0f;
						a.dwellRemainingSec = std::max( 0.0f, wp.dwellSec + jitter );
						a.flags |= ChoreographyActorState::kFlagDwelling;
					}
					if ( wp.waitForSignalHash != 0ull ) {
						a.waitingSignalHash = wp.waitForSignalHash;
						a.flags |= ChoreographyActorState::kFlagWaitingSignal;
					}
					if ( !a.isDwelling() && !a.isWaitingForSignal() )
						advancePathKnot( a, path, knot );
				}
				break;
			}

			case ActorChoreoMode::MovingToMark: {
				if ( a.activeMarkIdx == kInvalidIndex || a.activeMarkIdx >= marks_.size() )
					break;
				if ( ( a.flags & ChoreographyActorState::kFlagWaitingOffScreen ) != 0u ) {
					a.velCmps[0] = a.velCmps[1] = a.velCmps[2] = 0.0f;
					a.speedCmps = 0.0f;
					break;
				}
				const BlockingMark& bm = marks_[a.activeMarkIdx];
				const ResolvedMark& rm = resolvedMarks_[a.activeMarkIdx];
				a.desiredTargetCm[0] = rm.posCm.x;
				a.desiredTargetCm[1] = rm.posCm.y;
				a.desiredTargetCm[2] = rm.posCm.z;
				a.desiredYawRad = rm.facingYawRad;
				const float speed = gaitSpeedCmps( a.movementGait() ) * a.gaitSpeedScale;
				if ( moveTowardTarget( rm.posCm, speed, bm.arrivalToleranceCm,
									   a.movementGait() == MovementGait::Fly3D ) ) {
					a.mode = static_cast<uint8_t>( ActorChoreoMode::HoldingMark );
					a.flags |= ChoreographyActorState::kFlagAtMark;
					a.posture = static_cast<uint8_t>( bm.posture );
					a.gesture = static_cast<uint8_t>( bm.gesture );
					a.desiredYawRad = rm.facingYawRad;
					if ( rm.hasGazeTarget ) {
						a.gazeTargetCm[0] = rm.gazeTargetCm.x;
						a.gazeTargetCm[1] = rm.gazeTargetCm.y;
						a.gazeTargetCm[2] = rm.gazeTargetCm.z;
						a.flags |= ChoreographyActorState::kFlagHasGaze;
					}
					ev.arrivedMark = 1u;
					ev.arrivedMarkHash = bm.markHash;
				}
				break;
			}

			case ActorChoreoMode::HoldingMark: {
				if ( a.activeMarkIdx != kInvalidIndex && a.activeMarkIdx < resolvedMarks_.size() ) {
					const auto& rm = resolvedMarks_[a.activeMarkIdx];
					const bool allow3D = ( a.movementGait() == MovementGait::Fly3D );
					const float dx = rm.posCm.x - a.posCm[0];
					const float dy = rm.posCm.y - a.posCm[1];
					const float dz = allow3D ? ( rm.posCm.z - a.posCm[2] ) : 0.0f;
					const float dist = std::sqrt( dx * dx + dy * dy + dz * dz );
					if ( dist > 1e-2f && safeDt > 1e-6f ) {
						const float settleSpeed =
							std::max( cfg_.gaitSpeedWalkCmps, gaitSpeedCmps( a.movementGait() ) * a.gaitSpeedScale );
						const float stepDist = std::min( dist, settleSpeed * safeDt );
						const float invD = 1.0f / dist;
						const float actualSpeed = stepDist / safeDt;
						a.posCm[0] += dx * invD * stepDist;
						a.posCm[1] += dy * invD * stepDist;
						if ( allow3D )
							a.posCm[2] += dz * invD * stepDist;
						a.velCmps[0] = dx * invD * actualSpeed;
						a.velCmps[1] = dy * invD * actualSpeed;
						a.velCmps[2] = dz * invD * actualSpeed;
						a.speedCmps = actualSpeed;
						a.distToGoalCm = std::max( 0.0f, dist - stepDist );
					} else {
						a.velCmps[0] = a.velCmps[1] = a.velCmps[2] = 0.0f;
						a.speedCmps = 0.0f;
						a.distToGoalCm = 0.0f;
					}
					a.desiredYawRad = rm.facingYawRad;
					const float err = wrapAngleRad( a.desiredYawRad - a.yawRad );
					a.yawRad = wrapAngleRad( a.yawRad + std::clamp( err, -maxTurn, maxTurn ) );
				} else {
					a.velCmps[0] = a.velCmps[1] = a.velCmps[2] = 0.0f;
					a.speedCmps = 0.0f;
				}
				break;
			}

			case ActorChoreoMode::InFormation: {
				// Find actor's formation member entry
				for ( const auto& fg : formations_ ) {
					if ( fg.active == 0u || fg.groupId != a.groupId )
						continue;
					for ( uint32_t m = 0u; m < fg.memberCount; ++m ) {
						const auto& mem = formationMembers_[fg.memberOffset + m];
						if ( mem.actorId == a.actorId ) {
							a.desiredTargetCm[0] = mem.computedWorldTargetCm.x;
							a.desiredTargetCm[1] = mem.computedWorldTargetCm.y;
							a.desiredTargetCm[2] = mem.computedWorldTargetCm.z;
							a.desiredYawRad = mem.computedTargetYawRad;
							(void)moveTowardTarget( mem.computedWorldTargetCm, mem.computedTargetSpeedCmps,
													5.0f, false );
							if ( mem.inPosition != 0u )
								a.flags |= ChoreographyActorState::kFlagInPosition;
							else
								a.flags &= ~ChoreographyActorState::kFlagInPosition;
							break;
						}
					}
					break;
				}
				break;
			}

			case ActorChoreoMode::WalkAndTalk: {
				const float speed = gaitSpeedCmps( a.movementGait() ) * a.gaitSpeedScale;
				if ( speed <= 1e-3f ) {
					a.velCmps[0] = a.velCmps[1] = a.velCmps[2] = 0.0f;
					a.speedCmps = 0.0f;
					const float err = wrapAngleRad( a.desiredYawRad - a.yawRad );
					a.yawRad = wrapAngleRad( a.yawRad + std::clamp( err, -maxTurn, maxTurn ) );
				} else {
					(void)moveTowardTarget( a.targetPosCm(), speed, 20.0f, false );
				}
				break;
			}

			case ActorChoreoMode::Overwatch: {
				if ( a.currentOverwatchRole() == OverwatchRole::Bounding ) {
					const float speed = gaitSpeedCmps( a.movementGait() ) * a.gaitSpeedScale;
					if ( moveTowardTarget( a.targetPosCm(), speed, cfg_.defaultMarkToleranceCm, false ) ) {
						a.overwatchRole = static_cast<uint8_t>( OverwatchRole::HoldingCover );
						a.posture = static_cast<uint8_t>( BlockingPosture::WallCover );
					}
				} else {
					a.velCmps[0] = a.velCmps[1] = a.velCmps[2] = 0.0f;
					a.speedCmps = 0.0f;
					const float err = wrapAngleRad( a.desiredYawRad - a.yawRad );
					a.yawRad = wrapAngleRad( a.yawRad + std::clamp( err, -maxTurn, maxTurn ) );
				}
				break;
			}
		}
	}

	void advancePathKnot( ChoreographyActorState& a, const FlatPath& path, uint32_t knot ) noexcept {
		if ( path.wpCount <= 1u ) {
			a.flags |= ChoreographyActorState::kFlagPathCompleted;
			return;
		}
		switch ( path.mode ) {
			case PathPlaybackMode::LinearOneShot:
				if ( knot + 1u < path.wpCount )
					a.currentKnotIdx = knot + 1u;
				else
					a.flags |= ChoreographyActorState::kFlagPathCompleted;
				break;

			case PathPlaybackMode::Loop:
				a.currentKnotIdx = ( knot + 1u ) % path.wpCount;
				break;

			case PathPlaybackMode::PingPong: {
				const bool rev = ( a.flags & ChoreographyActorState::kFlagPingPongRev ) != 0u;
				if ( !rev ) {
					if ( knot + 1u < path.wpCount )
						a.currentKnotIdx = knot + 1u;
					else {
						a.flags |= ChoreographyActorState::kFlagPingPongRev;
						a.currentKnotIdx = knot - 1u;
					}
				} else {
					if ( knot > 0u )
						a.currentKnotIdx = knot - 1u;
					else {
						a.flags &= ~ChoreographyActorState::kFlagPingPongRev;
						a.currentKnotIdx = 1u;
					}
				}
				break;
			}

			case PathPlaybackMode::WeightedBranching: {
				const FlatWaypoint& wp = waypoints_[path.wpOffset + knot];
				if ( wp.branchCount > 0u ) {
					float totalW = 0.0f;
					for ( uint32_t b = 0u; b < wp.branchCount; ++b )
						totalW += branches_[wp.branchOffset + b].weight;
					const float roll =
						deterministicUnitFloat( path.rngSeed, a.actorId, path.pathHash, knot, a.rngStep++ ) *
						totalW;
					float acc = 0.0f;
					uint32_t chosen = branches_[wp.branchOffset].targetKnotIdx;
					for ( uint32_t b = 0u; b < wp.branchCount; ++b ) {
						acc += branches_[wp.branchOffset + b].weight;
						if ( roll <= acc ) {
							chosen = branches_[wp.branchOffset + b].targetKnotIdx;
							break;
						}
					}
					a.currentKnotIdx = std::min( chosen, path.wpCount - 1u );
				} else {
					a.currentKnotIdx = ( knot + 1u ) % path.wpCount;
				}
				break;
			}
		}
	}

	// Deterministic Narrow-Corridor Doorway Etiquette & Yield Choreography
	void stepDoorwayEtiquettePostPass() noexcept {
		const size_t n = actors_.size();
		if ( n < 2u )
			return;
		const float rad2 = cfg_.doorwayEtiquetteRadiusCm * cfg_.doorwayEtiquetteRadiusCm;
		const float shoulderRad = cfg_.doorwayShoulderTurnDeg * kChoreoDegToRad;

		for ( size_t i = 0u; i < n; ++i ) {
			auto& a = actors_[i];
			if ( a.isIncapacitated() || a.isYielding() || a.speedCmps < 10.0f ||
				 a.corridorWidthCm > cfg_.formationNarrowCorridorThresholdCm )
				continue;
			for ( size_t j = i + 1u; j < n; ++j ) {
				auto& b = actors_[j];
				if ( b.isIncapacitated() || b.isYielding() || b.speedCmps < 10.0f ||
					 b.corridorWidthCm > cfg_.formationNarrowCorridorThresholdCm )
					continue;
				const float dx = b.posCm[0] - a.posCm[0];
				const float dy = b.posCm[1] - a.posCm[1];
				const float d2 = dx * dx + dy * dy;
				if ( d2 > rad2 || d2 < 1e-4f )
					continue;

				// Check opposing travel directions (dot < -0.35)
				const float invA = 1.0f / std::max( 1e-4f, a.speedCmps );
				const float invB = 1.0f / std::max( 1e-4f, b.speedCmps );
				const float dot = ( a.velCmps[0] * invA ) * ( b.velCmps[0] * invB ) +
								  ( a.velCmps[1] * invA ) * ( b.velCmps[1] * invB );
				if ( dot > -0.35f )
					continue;

				// Lower social rank yields! (Ties broken deterministically by higher actorId yielding)
				const bool aYields = ( a.socialRank < b.socialRank ) ||
									 ( a.socialRank == b.socialRank && a.actorId > b.actorId );
				const size_t yieldIdx = aYields ? i : j;
				auto& yielder = actors_[yieldIdx];
				const auto& passer = aYields ? b : a;
				if ( !yielder.isYielding() ) {
					const float invP = 1.0f / std::max( 1e-4f, passer.speedCmps );
					const float rightX = -passer.velCmps[1] * invP;
					const float rightY = passer.velCmps[0] * invP;
					// Queue bounded smooth lateral sidestep & shoulder turn instead of single-frame teleport.
					auto& ys = yieldSteps_[yieldIdx];
					ys.remainingLateralX = rightX * cfg_.doorwayYieldLateralCm;
					ys.remainingLateralY = rightY * cfg_.doorwayYieldLateralCm;
					ys.targetShoulderTurnRad = shoulderRad;
					yielder.velCmps[0] = yielder.velCmps[1] = yielder.velCmps[2] = 0.0f;
					yielder.speedCmps = 0.0f;
					yielder.yieldTimerSec = cfg_.doorwayYieldHoldSec;
					yielder.flags |= ChoreographyActorState::kFlagYielding;
					yielder.gesture = static_cast<uint8_t>( NpcGesture::YieldStep );
					yielder.posture = static_cast<uint8_t>( BlockingPosture::Leaning );
					if ( aYields ) {
						break;
					}
				}
			}
		}
	}

	void stepSyncedBeatsPostPass( const DynamicStagingContext& ctx ) noexcept {
		for ( size_t b = 0u; b < syncedBeats_.size(); ++b ) {
			auto& beat = syncedBeats_[b];
			if ( beat.active == 0u || beat.completed != 0u )
				continue;

			// Off-screen entry guard: hold assigned actors until marks/actors are off-screen
			if ( beat.requireOffScreenEntry != 0u && ctx.camera.valid ) {
				bool anyVisible = false;
				for ( uint32_t i = 0u; i < beat.assignCount; ++i ) {
					const auto& asg = beatAssignments_[beat.assignOffset + i];
					const uint32_t mIdx = findMarkIndex( asg.markHash );
					if ( mIdx != kInvalidIndex && ctx.camera.containsPoint( resolvedMarks_[mIdx].posCm ) )
						anyVisible = true;
				}
				for ( uint32_t i = 0u; i < beat.assignCount; ++i ) {
					const uint32_t s = findSlotByActorId( beatAssignments_[beat.assignOffset + i].actorId );
					if ( s != kInvalidIndex ) {
						if ( anyVisible )
							actors_[s].flags |= ChoreographyActorState::kFlagWaitingOffScreen;
						else
							actors_[s].flags &= ~ChoreographyActorState::kFlagWaitingOffScreen;
					}
				}
				if ( anyVisible )
					continue;
			}

			bool allArrived = ( beat.assignCount > 0u );
			for ( uint32_t i = 0u; i < beat.assignCount; ++i ) {
				auto& asg = beatAssignments_[beat.assignOffset + i];
				const uint32_t slot = findSlotByActorId( asg.actorId );
				if ( slot == kInvalidIndex || actors_[slot].isIncapacitated() ) {
					allArrived = false;
					continue;
				}
				auto& act = actors_[slot];
				if ( act.isAtBlockingMark() && act.activeMarkHash == asg.markHash ) {
					asg.arrived = 1u;
					act.posture = static_cast<uint8_t>( asg.holdPosture );
					act.gesture = static_cast<uint8_t>( asg.holdGesture );
				} else {
					asg.arrived = 0u;
					allArrived = false;
				}
			}

			const bool releaseOk = ( beat.releaseSignalHash == 0ull ) || ( beat.releaseSignalReceived != 0u );
			if ( allArrived && releaseOk ) {
				beat.completed = 1u;
				beat.active = 0u;
				if ( beat.emitOnReadySignalHash != 0ull && emittedSignals_.size() < emittedSignals_.capacity() )
					emittedSignals_.push_back( beat.emitOnReadySignalHash );

				// Advance ALL assigned actors simultaneously on this EXACT same frame!
				for ( uint32_t i = 0u; i < beat.assignCount; ++i ) {
					const auto& asg = beatAssignments_[beat.assignOffset + i];
					if ( asg.nextPathHash != 0ull )
						(void)assignPath( asg.actorId, asg.nextPathHash, 0u, 1.0f );
					else if ( asg.nextMarkHash != 0ull )
						(void)moveToBlockingMark( asg.actorId, asg.nextMarkHash,
												  static_cast<int32_t>( asg.approachGait ) );
				}
				if ( beat.nextBeatHash != 0ull )
					(void)startSyncedBeat( beat.nextBeatHash );
			}
		}
	}

	void stepOverwatchPostPass() noexcept {
		for ( auto& ow : overwatchGroups_ ) {
			if ( ow.active == 0u || ow.coverCount == 0u )
				continue;
			const uint32_t boundOff = ow.teamASuppressing != 0u ? ow.teamBOffset : ow.teamAOffset;
			const uint32_t boundCnt = ow.teamASuppressing != 0u ? ow.teamBCount : ow.teamACount;
			bool allBoundedInCover = ( boundCnt > 0u );
			for ( uint32_t i = 0u; i < boundCnt; ++i ) {
				const uint32_t slot = findSlotByActorId( overwatchActorIds_[boundOff + i] );
				if ( slot == kInvalidIndex || actors_[slot].isIncapacitated() )
					continue;
				if ( actors_[slot].currentOverwatchRole() != OverwatchRole::HoldingCover ) {
					allBoundedInCover = false;
					break;
				}
			}
			if ( allBoundedInCover ) {
				// Swap Suppressing <-> Bounding fireteams and advance cover tier!
				ow.teamASuppressing = ow.teamASuppressing != 0u ? 0u : 1u;
				ow.swapCount += 1u;
				if ( ow.currentTier + 1u < ow.coverCount )
					ow.currentTier += 1u;
			}
		}
	}

public:
	explicit NpcPathAndBlockingSystem( const NpcPathAndBlockingConfig& cfg = {} ) { configure( cfg ); }

	void configure( const NpcPathAndBlockingConfig& cfg ) {
		cfg_ = cfg;
		paths_.reserve( cfg_.maxPaths );
		pathNames_.reserve( cfg_.maxPaths );
		waypoints_.reserve( size_t( cfg_.maxPaths ) * std::min<uint32_t>( cfg_.maxWaypointsPerPath, 16u ) );
		branches_.reserve( cfg_.maxPaths * 8u );
		marks_.reserve( cfg_.maxBlockingMarks );
		resolvedMarks_.reserve( cfg_.maxBlockingMarks );
		syncedBeats_.reserve( cfg_.maxSyncedBeats );
		syncedBeatNames_.reserve( cfg_.maxSyncedBeats );
		beatAssignments_.reserve( cfg_.maxSyncedBeats * 4u );
		formations_.reserve( cfg_.maxFormations );
		formationMembers_.reserve( cfg_.maxFormations * 8u );
		walkAndTalks_.reserve( cfg_.maxWalkAndTalkPairs );
		overwatchGroups_.reserve( cfg_.maxOverwatchGroups );
		overwatchActorIds_.reserve( cfg_.maxOverwatchGroups * 8u );
		overwatchCoverPos_.reserve( cfg_.maxOverwatchGroups * 8u );
		actors_.reserve( cfg_.maxActors );
		perActorEvents_.reserve( cfg_.maxActors );
		yieldSteps_.reserve( cfg_.maxActors );
		actorHashNext_.reserve( cfg_.maxActors );
		rehashActorTable( static_cast<size_t>( cfg_.maxActors ) * 2u );
		waypointArrivals_.reserve( cfg_.maxActors );
		markArrivals_.reserve( cfg_.maxActors );
		emittedSignals_.reserve( cfg_.maxActors + cfg_.maxSyncedBeats );
		formationsInPosition_.reserve( cfg_.maxFormations );
	}

	[[nodiscard]] const NpcPathAndBlockingConfig& config() const noexcept { return cfg_; }
	void setNavRouteCallback( PathRouteCallback cb ) noexcept { navRouteCallback_ = cb; }

	// Registration APIs
	uint32_t addPath( const NpcMovementPath& path ) {
		if ( !cfg_.autoGrowCapacity && paths_.size() >= cfg_.maxPaths )
			return kInvalidIndex;
		if ( !cfg_.autoGrowCapacity && path.waypoints.size() > cfg_.maxWaypointsPerPath )
			return kInvalidIndex;
		const uint32_t idx = static_cast<uint32_t>( paths_.size() );
		FlatPath fp{};
		fp.pathHash = path.pathHash != 0ull ? path.pathHash : hashId( path.name );
		fp.rngSeed = path.rngSeed;
		fp.mode = path.mode;
		fp.useSpline = path.useSplineInterpolation ? 1u : 0u;
		fp.useNavRoute = path.useNavRouteCallback ? 1u : 0u;
		fp.wpOffset = static_cast<uint32_t>( waypoints_.size() );
		fp.wpCount = static_cast<uint32_t>( path.waypoints.size() );
		for ( const auto& w : path.waypoints ) {
			FlatWaypoint fw{};
			fw.posCm[0] = w.posCm.x;
			fw.posCm[1] = w.posCm.y;
			fw.posCm[2] = w.posCm.z;
			fw.arrivalRadiusCm = w.arrivalRadiusCm > 0.0f ? w.arrivalRadiusCm : cfg_.defaultArrivalRadiusCm;
			fw.gait = w.gait;
			fw.facingMode = w.facingMode;
			fw.fixedYawRad = w.fixedYawRad;
			fw.lookAtPointCm[0] = w.lookAtPointCm.x;
			fw.lookAtPointCm[1] = w.lookAtPointCm.y;
			fw.lookAtPointCm[2] = w.lookAtPointCm.z;
			fw.scanArcDeg = w.scanArcDeg;
			fw.dwellSec = w.dwellSec;
			fw.dwellJitterSec = w.dwellJitterSec;
			fw.gesture = w.gesture;
			fw.smartObjectId = w.smartObjectId;
			fw.emitSignalHash = w.emitSignalHash;
			fw.waitForSignalHash = w.waitForSignalHash;
			fw.branchOffset = static_cast<uint32_t>( branches_.size() );
			fw.branchCount = static_cast<uint32_t>( w.branches.size() );
			for ( const auto& br : w.branches )
				branches_.push_back( br );
			waypoints_.push_back( fw );
		}
		paths_.push_back( fp );
		pathNames_.push_back( path.name );
		return idx;
	}

	uint32_t addBlockingMark( const BlockingMark& mark ) {
		if ( !cfg_.autoGrowCapacity && marks_.size() >= cfg_.maxBlockingMarks )
			return kInvalidIndex;
		BlockingMark copy = mark;
		if ( copy.markHash == 0ull )
			copy.markHash = hashId( copy.name );
		if ( copy.arrivalToleranceCm <= 0.0f )
			copy.arrivalToleranceCm = cfg_.defaultMarkToleranceCm;
		const uint32_t idx = static_cast<uint32_t>( marks_.size() );
		marks_.push_back( std::move( copy ) );
		resolvedMarks_.push_back(
			ResolvedMark{ mark.posCm, mark.facingYawRad, mark.gazeTargetCm, mark.hasGazeTarget } );
		return idx;
	}

	uint32_t addSyncedBeat( const SyncedBlockingBeatDesc& desc ) {
		if ( !cfg_.autoGrowCapacity && syncedBeats_.size() >= cfg_.maxSyncedBeats )
			return kInvalidIndex;
		const uint32_t idx = static_cast<uint32_t>( syncedBeats_.size() );
		SyncedBeatRuntime rt{};
		rt.beatHash = desc.beatHash != 0ull ? desc.beatHash : hashId( desc.name );
		rt.releaseSignalHash = desc.releaseSignalHash;
		rt.emitOnReadySignalHash = desc.emitOnReadySignalHash;
		rt.nextBeatHash = desc.nextBeatHash;
		rt.assignOffset = static_cast<uint32_t>( beatAssignments_.size() );
		rt.assignCount = static_cast<uint32_t>( desc.assignments.size() );
		rt.active = desc.autoStart ? 1u : 0u;
		rt.requireOffScreenEntry = desc.requireOffScreenEntry ? 1u : 0u;
		for ( const auto& asg : desc.assignments )
			beatAssignments_.push_back( asg );
		syncedBeats_.push_back( rt );
		syncedBeatNames_.push_back( desc.name );
		const size_t minSigCap = actors_.size() + syncedBeats_.size();
		if ( emittedSignals_.capacity() < minSigCap )
			emittedSignals_.reserve( minSigCap );
		if ( desc.autoStart )
			(void)startSyncedBeat( rt.beatHash );
		return idx;
	}

	uint32_t addFormation( const FormationGroupDesc& desc ) {
		if ( !cfg_.autoGrowCapacity && formations_.size() >= cfg_.maxFormations )
			return kInvalidIndex;
		const uint32_t idx = static_cast<uint32_t>( formations_.size() );
		FormationGroupRuntime fg{};
		fg.groupId = desc.groupId;
		fg.leaderActorId = desc.leaderActorId;
		fg.leaderSlotIdx = findSlotByActorId( desc.leaderActorId );
		fg.preset = desc.preset;
		fg.effectivePreset = desc.preset;
		fg.spacingCm = desc.spacingCm > 0.0f ? desc.spacingCm : cfg_.formationSlotSpacingCm;
		fg.catchUpSpeedScale =
			desc.catchUpSpeedScale > 0.0f ? desc.catchUpSpeedScale : cfg_.formationCatchUpSpeedScale;
		fg.slowDownBandCm = desc.slowDownBandCm > 0.0f ? desc.slowDownBandCm : cfg_.formationSlowDownBandCm;
		fg.narrowCorridorThresholdCm = desc.narrowCorridorThresholdCm > 0.0f
										   ? desc.narrowCorridorThresholdCm
										   : cfg_.formationNarrowCorridorThresholdCm;
		fg.corridorWidthCm = desc.corridorWidthCm;
		fg.memberOffset = static_cast<uint32_t>( formationMembers_.size() );
		fg.memberCount = static_cast<uint32_t>( desc.members.size() );
		for ( const auto& m : desc.members ) {
			FormationMemberRuntime mr{};
			mr.actorId = m.actorId;
			mr.actorSlotIdx = findSlotByActorId( m.actorId );
			mr.customLocalOffsetCm = m.customLocalOffsetCm;
			formationMembers_.push_back( mr );
			if ( mr.actorSlotIdx != kInvalidIndex ) {
				actors_[mr.actorSlotIdx].groupId = fg.groupId;
				actors_[mr.actorSlotIdx].mode = static_cast<uint8_t>( ActorChoreoMode::InFormation );
			}
		}
		formations_.push_back( fg );
		if ( formationsInPosition_.capacity() < formations_.size() )
			formationsInPosition_.reserve( formations_.size() );
		return idx;
	}

	uint32_t addWalkAndTalk( const WalkAndTalkDesc& desc ) {
		WalkAndTalkRuntime rt{};
		rt.pairId = desc.pairId;
		rt.companionActorId = desc.companionActorId;
		rt.companionSlotIdx = findSlotByActorId( desc.companionActorId );
		rt.guidePathIdx = findPathIndex( desc.guidePathHash );
		rt.desiredLeadCm = desc.desiredLeadCm > 0.0f ? desc.desiredLeadCm : cfg_.walkAndTalkLeadCm;
		rt.maxAheadCm = desc.maxAheadCm > 0.0f ? desc.maxAheadCm : cfg_.walkAndTalkMaxAheadCm;
		rt.catchUpBehindCm = desc.catchUpBehindCm;
		rt.playerStopPauseSec =
			desc.playerStopPauseSec > 0.0f ? desc.playerStopPauseSec : cfg_.walkAndTalkPlayerStopPauseSec;
		rt.active = desc.active ? 1u : 0u;
		const uint32_t idx = static_cast<uint32_t>( walkAndTalks_.size() );
		walkAndTalks_.push_back( rt );
		return idx;
	}

	uint32_t addBoundingOverwatch( const BoundingOverwatchDesc& desc ) {
		BoundingOverwatchRuntime rt{};
		rt.groupId = desc.groupId;
		rt.teamAOffset = static_cast<uint32_t>( overwatchActorIds_.size() );
		rt.teamACount = static_cast<uint32_t>( desc.fireteamA.size() );
		for ( uint32_t id : desc.fireteamA ) {
			overwatchActorIds_.push_back( id );
			if ( uint32_t s = findSlotByActorId( id ); s != kInvalidIndex )
				actors_[s].overwatchTeam = 1u;
		}
		rt.teamBOffset = static_cast<uint32_t>( overwatchActorIds_.size() );
		rt.teamBCount = static_cast<uint32_t>( desc.fireteamB.size() );
		for ( uint32_t id : desc.fireteamB ) {
			overwatchActorIds_.push_back( id );
			if ( uint32_t s = findSlotByActorId( id ); s != kInvalidIndex )
				actors_[s].overwatchTeam = 2u;
		}
		rt.coverOffset = static_cast<uint32_t>( overwatchCoverPos_.size() );
		rt.coverCount = static_cast<uint32_t>( desc.coverPositionsCm.size() );
		for ( V3 cp : desc.coverPositionsCm )
			overwatchCoverPos_.push_back( cp );
		rt.objectivePosCm = desc.objectivePosCm;
		rt.boundGait = desc.boundGait;
		rt.active = desc.active ? 1u : 0u;
		const uint32_t idx = static_cast<uint32_t>( overwatchGroups_.size() );
		overwatchGroups_.push_back( rt );
		return idx;
	}

	uint32_t registerActor( uint32_t actorId, V3 posCm, float yawRad = 0.0f, uint16_t squadId = 0u,
							uint16_t factionId = 1u, uint8_t socialRank = 1u, uint8_t roleTag = 0u ) {
		if ( !cfg_.autoGrowCapacity && actors_.size() >= cfg_.maxActors )
			return kInvalidIndex;
		const uint32_t slot = static_cast<uint32_t>( actors_.size() );
		ChoreographyActorState st{};
		st.actorId = actorId;
		st.posCm[0] = posCm.x;
		st.posCm[1] = posCm.y;
		st.posCm[2] = posCm.z;
		st.yawRad = yawRad;
		st.desiredYawRad = yawRad;
		st.squadId = squadId;
		st.factionId = factionId;
		st.socialRank = socialRank;
		st.roleTag = roleTag;
		actors_.push_back( st );
		perActorEvents_.push_back( PerActorStepEvent{} );
		yieldSteps_.push_back( YieldStepState{} );
		if ( actorHashBuckets_.empty() || actors_.size() * 2u > actorHashBuckets_.size() ) {
			rehashActorTable( actors_.size() * 4u );
		} else {
			const size_t bucket =
				static_cast<size_t>( hashActorId( actorId ) ) & ( actorHashBuckets_.size() - 1u );
			actorHashNext_.push_back( actorHashBuckets_[bucket] );
			actorHashBuckets_[bucket] = slot;
		}
		if ( waypointArrivals_.capacity() < actors_.size() )
			waypointArrivals_.reserve( actors_.size() );
		if ( markArrivals_.capacity() < actors_.size() )
			markArrivals_.reserve( actors_.size() );
		const size_t minSigCap = actors_.size() + syncedBeats_.size();
		if ( emittedSignals_.capacity() < minSigCap )
			emittedSignals_.reserve( minSigCap );

		// Backfill formation/walkAndTalk slots if registered after formation creation
		for ( auto& fg : formations_ ) {
			if ( fg.leaderActorId == actorId )
				fg.leaderSlotIdx = slot;
			for ( uint32_t m = 0u; m < fg.memberCount; ++m ) {
				if ( formationMembers_[fg.memberOffset + m].actorId == actorId ) {
					formationMembers_[fg.memberOffset + m].actorSlotIdx = slot;
					actors_[slot].groupId = fg.groupId;
					actors_[slot].mode = static_cast<uint8_t>( ActorChoreoMode::InFormation );
				}
			}
		}
		for ( auto& wt : walkAndTalks_ ) {
			if ( wt.companionActorId == actorId )
				wt.companionSlotIdx = slot;
		}
		return slot;
	}

	// Control commands (zero-alloc)
	[[nodiscard]] uint32_t findPathIndex( uint64_t pathHash ) const noexcept {
		for ( size_t i = 0u; i < paths_.size(); ++i ) {
			if ( paths_[i].pathHash == pathHash )
				return static_cast<uint32_t>( i );
		}
		return kInvalidIndex;
	}

	[[nodiscard]] uint32_t findMarkIndex( uint64_t markHash ) const noexcept {
		for ( size_t i = 0u; i < marks_.size(); ++i ) {
			if ( marks_[i].markHash == markHash )
				return static_cast<uint32_t>( i );
		}
		return kInvalidIndex;
	}

	[[nodiscard]] uint32_t findSyncedBeatIndex( uint64_t beatHash ) const noexcept {
		for ( size_t i = 0u; i < syncedBeats_.size(); ++i ) {
			if ( syncedBeats_[i].beatHash == beatHash )
				return static_cast<uint32_t>( i );
		}
		return kInvalidIndex;
	}

	bool assignPath( uint32_t actorId, uint64_t pathHash, uint32_t startKnot = 0u,
					 float speedScale = 1.0f ) noexcept {
		const uint32_t s = findSlotByActorId( actorId );
		const uint32_t pIdx = findPathIndex( pathHash );
		if ( s == kInvalidIndex || pIdx == kInvalidIndex )
			return false;
		auto& a = actors_[s];
		a.activePathHash = pathHash;
		a.activePathIdx = pIdx;
		a.currentKnotIdx = std::min( startKnot, paths_[pIdx].wpCount > 0u ? paths_[pIdx].wpCount - 1u : 0u );
		a.gaitSpeedScale = speedScale > 0.0f ? speedScale : 1.0f;
		a.splineT = 0.0f;
		a.dwellRemainingSec = 0.0f;
		a.waitingSignalHash = 0ull;
		a.flags &= ~( ChoreographyActorState::kFlagDwelling | ChoreographyActorState::kFlagWaitingSignal |
					  ChoreographyActorState::kFlagAtMark | ChoreographyActorState::kFlagPathCompleted );
		a.mode = static_cast<uint8_t>( ActorChoreoMode::FollowingPath );
		return true;
	}

	bool jumpToWaypoint( uint32_t actorId, uint64_t pathHash, uint32_t knotIdx ) noexcept {
		return assignPath( actorId, pathHash, knotIdx, 1.0f );
	}

	bool moveToBlockingMark( uint32_t actorId, uint64_t markHash, int32_t gaitOverride = -1 ) noexcept {
		const uint32_t s = findSlotByActorId( actorId );
		const uint32_t mIdx = findMarkIndex( markHash );
		if ( s == kInvalidIndex || mIdx == kInvalidIndex )
			return false;
		auto& a = actors_[s];
		a.activeMarkHash = markHash;
		a.activeMarkIdx = mIdx;
		a.mode = static_cast<uint8_t>( ActorChoreoMode::MovingToMark );
		a.flags &= ~( ChoreographyActorState::kFlagAtMark | ChoreographyActorState::kFlagDwelling |
					  ChoreographyActorState::kFlagWaitingSignal );
		if ( gaitOverride >= 0 )
			a.gait = static_cast<uint8_t>( gaitOverride );
		else
			a.gait = static_cast<uint8_t>( MovementGait::Sprint );
		a.gaitSpeedScale = 1.0f;
		return true;
	}

	bool startSyncedBeat( uint64_t beatHash ) noexcept {
		const uint32_t bIdx = findSyncedBeatIndex( beatHash );
		if ( bIdx == kInvalidIndex )
			return false;
		auto& beat = syncedBeats_[bIdx];
		beat.active = 1u;
		beat.completed = 0u;
		beat.releaseSignalReceived = 0u;
		for ( uint32_t i = 0u; i < beat.assignCount; ++i ) {
			auto& asg = beatAssignments_[beat.assignOffset + i];
			asg.arrived = 0u;
			(void)moveToBlockingMark( asg.actorId, asg.markHash, static_cast<int32_t>( asg.approachGait ) );
			if ( uint32_t s = findSlotByActorId( asg.actorId ); s != kInvalidIndex )
				actors_[s].activeBeatIdx = bIdx;
		}
		return true;
	}

	bool assignFormationPreset( uint32_t groupId, FormationPreset preset,
								uint32_t newLeaderActorId = 0u ) noexcept {
		for ( auto& fg : formations_ ) {
			if ( fg.groupId == groupId ) {
				fg.preset = preset;
				fg.active = 1u;
				if ( newLeaderActorId != 0u ) {
					fg.leaderActorId = newLeaderActorId;
					fg.leaderSlotIdx = findSlotByActorId( newLeaderActorId );
				}
				return true;
			}
		}
		return false;
	}

	void setFormationCorridorWidth( uint32_t groupId, float widthCm ) noexcept {
		for ( auto& fg : formations_ ) {
			if ( fg.groupId == groupId ) {
				fg.corridorWidthCm = std::max( 20.0f, widthCm );
				for ( uint32_t m = 0u; m < fg.memberCount; ++m ) {
					const uint32_t s = formationMembers_[fg.memberOffset + m].actorSlotIdx;
					if ( s != kInvalidIndex )
						actors_[s].corridorWidthCm = fg.corridorWidthCm;
				}
				return;
			}
		}
	}

	void setActorCorridorWidth( uint32_t actorId, float widthCm ) noexcept {
		if ( uint32_t s = findSlotByActorId( actorId ); s != kInvalidIndex )
			actors_[s].corridorWidthCm = std::max( 20.0f, widthCm );
	}

	void setActorGait( uint32_t actorId, MovementGait g ) noexcept {
		if ( uint32_t s = findSlotByActorId( actorId ); s != kInvalidIndex )
			actors_[s].gait = static_cast<uint8_t>( g );
	}
	void setActorGesture( uint32_t actorId, NpcGesture g, float durSec = 2.0f ) noexcept {
		if ( uint32_t s = findSlotByActorId( actorId ); s != kInvalidIndex ) {
			actors_[s].gesture = static_cast<uint8_t>( g );
			actors_[s].gestureTimerSec = durSec;
		}
	}
	void setActorPosture( uint32_t actorId, BlockingPosture p ) noexcept {
		if ( uint32_t s = findSlotByActorId( actorId ); s != kInvalidIndex )
			actors_[s].posture = static_cast<uint8_t>( p );
	}
	void setActorPosition( uint32_t actorId, V3 posCm ) noexcept {
		if ( uint32_t s = findSlotByActorId( actorId ); s != kInvalidIndex ) {
			actors_[s].posCm[0] = posCm.x;
			actors_[s].posCm[1] = posCm.y;
			actors_[s].posCm[2] = posCm.z;
		}
	}
	void setActorIncapacitated( uint32_t actorId, bool incap ) noexcept {
		if ( uint32_t s = findSlotByActorId( actorId ); s != kInvalidIndex ) {
			if ( incap )
				actors_[s].flags |= ChoreographyActorState::kFlagIncapacitated;
			else
				actors_[s].flags &= ~ChoreographyActorState::kFlagIncapacitated;
		}
	}

	void setSquadAlertState( uint32_t squadId, engine::ai::AlertState lvl ) noexcept {
		for ( auto& a : actors_ ) {
			if ( squadId == 0u || a.squadId == squadId )
				a.alertState = static_cast<uint8_t>( lvl );
		}
	}

	void switchOverwatchMode( uint32_t groupId, int32_t mode ) noexcept {
		for ( auto& ow : overwatchGroups_ ) {
			if ( ow.groupId == groupId ) {
				ow.active = ( mode >= 0 ) ? 1u : 0u;
				if ( mode == 1 )
					ow.teamASuppressing = 1u;
				else if ( mode == 2 )
					ow.teamASuppressing = 0u;
			}
		}
	}

	// Deliver scripted signal to unlock waiting waypoints and release-gated synced beats (zero-alloc)
	void notifySignal( uint64_t signalHash ) noexcept {
		if ( signalHash == 0ull )
			return;
		for ( auto& a : actors_ ) {
			if ( a.isWaitingForSignal() && a.waitingSignalHash == signalHash ) {
				a.flags &= ~ChoreographyActorState::kFlagWaitingSignal;
				a.waitingSignalHash = 0ull;
				if ( !a.isDwelling() && a.activePathIdx != kInvalidIndex && a.activePathIdx < paths_.size() ) {
					advancePathKnot( a, paths_[a.activePathIdx], a.currentKnotIdx );
				}
			}
		}
		for ( auto& beat : syncedBeats_ ) {
			if ( beat.active != 0u && beat.releaseSignalHash == signalHash )
				beat.releaseSignalReceived = 1u;
		}
	}

	// Reassign a vacated synced-beat slot or mark to an eligible ally!
	bool reassignBeatActor( uint32_t beatIdx, uint32_t oldActorId, uint32_t newActorId ) noexcept {
		if ( beatIdx >= syncedBeats_.size() )
			return false;
		auto& beat = syncedBeats_[beatIdx];
		for ( uint32_t i = 0u; i < beat.assignCount; ++i ) {
			auto& asg = beatAssignments_[beat.assignOffset + i];
			if ( asg.actorId == oldActorId ) {
				asg.actorId = newActorId;
				asg.arrived = 0u;
				(void)moveToBlockingMark( newActorId, asg.markHash, static_cast<int32_t>( asg.approachGait ) );
				if ( uint32_t s = findSlotByActorId( newActorId ); s != kInvalidIndex )
					actors_[s].activeBeatIdx = beatIdx;
				return true;
			}
		}
		return false;
	}

	// 18-Core Deterministic Parallel Step (1T == 18T Bit-Exact, 0 Steady-State Allocs!)
	void step( float dtSec, const DynamicStagingContext& ctx, uint32_t requestedThreads = 1u ) {
		waypointArrivals_.clear();
		markArrivals_.clear();
		emittedSignals_.clear();

		// 1. Pre-pass: resolve dynamic marks, formations, walk-and-talk, overwatch
		resolveAllDynamicMarks( ctx );
		updateFormationsPrePass();
		updateWalkAndTalkPrePass( ctx );
		updateOverwatchPrePass();

		// 2. Parallel actor kinematics update (strictly disjoint per-actor writes!)
		const size_t nActors = actors_.size();
		if ( requestedThreads != 1u && nActors >= cfg_.parallelMinActors ) {
			engine::core::allCoreTeam().parallelForDeterministic(
				nActors, [this, dtSec]( size_t i ) noexcept { stepSingleActor( i, dtSec ); },
				requestedThreads );
		} else {
			for ( size_t i = 0u; i < nActors; ++i )
				stepSingleActor( i, dtSec );
		}

		// 3. Deterministic post-pass: collect arrival/signal events, doorway etiquette, synced beats, overwatch
		// swap
		for ( size_t i = 0u; i < nActors; ++i ) {
			const auto& ev = perActorEvents_[i];
			const uint32_t aid = actors_[i].actorId;
			if ( ev.arrivedWaypoint != 0u && waypointArrivals_.size() < waypointArrivals_.capacity() )
				waypointArrivals_.push_back(
					WaypointArrivalEvent{ aid, ev.arrivedKnotIdx, ev.arrivedPathHash } );
			if ( ev.arrivedMark != 0u && markArrivals_.size() < markArrivals_.capacity() )
				markArrivals_.push_back( BlockingMarkArrivalEvent{ aid, ev.arrivedMarkHash } );
			if ( ev.emittedSignalHash != 0ull && emittedSignals_.size() < emittedSignals_.capacity() )
				emittedSignals_.push_back( ev.emittedSignalHash );
		}

		stepDoorwayEtiquettePostPass();
		stepSyncedBeatsPostPass( ctx );
		stepOverwatchPostPass();
	}

	// Inspection & Accessors
	[[nodiscard]] std::span<const WaypointArrivalEvent> waypointArrivals() const noexcept {
		return waypointArrivals_;
	}
	[[nodiscard]] std::span<const BlockingMarkArrivalEvent> markArrivals() const noexcept {
		return markArrivals_;
	}
	[[nodiscard]] std::span<const uint64_t> emittedSignals() const noexcept { return emittedSignals_; }
	[[nodiscard]] std::span<const uint32_t> formationsInPosition() const noexcept {
		return formationsInPosition_;
	}
	[[nodiscard]] uint32_t findActorSlot( uint32_t actorId ) const noexcept {
		return findSlotByActorId( actorId );
	}
	[[nodiscard]] const ChoreographyActorState* findActor( uint32_t actorId ) const noexcept {
		const uint32_t s = findSlotByActorId( actorId );
		return s == kInvalidIndex ? nullptr : &actors_[s];
	}
	[[nodiscard]] ChoreographyActorState* findActorMutable( uint32_t actorId ) noexcept {
		const uint32_t s = findSlotByActorId( actorId );
		return s == kInvalidIndex ? nullptr : &actors_[s];
	}
	[[nodiscard]] std::span<const ChoreographyActorState> actors() const noexcept { return actors_; }
	[[nodiscard]] std::span<ChoreographyActorState> actorsMutable() noexcept { return actors_; }
	[[nodiscard]] const ResolvedMark* resolvedMark( uint64_t markHash ) const noexcept {
		const uint32_t idx = findMarkIndex( markHash );
		return idx == kInvalidIndex ? nullptr : &resolvedMarks_[idx];
	}
	[[nodiscard]] const FormationGroupRuntime* findFormation( uint32_t groupId ) const noexcept {
		for ( const auto& fg : formations_ ) {
			if ( fg.groupId == groupId )
				return &fg;
		}
		return nullptr;
	}
	[[nodiscard]] const SyncedBeatRuntime* findSyncedBeat( uint64_t beatHash ) const noexcept {
		const uint32_t idx = findSyncedBeatIndex( beatHash );
		return idx == kInvalidIndex ? nullptr : &syncedBeats_[idx];
	}
	[[nodiscard]] const WalkAndTalkRuntime* findWalkAndTalk( uint32_t pairId ) const noexcept {
		for ( const auto& wt : walkAndTalks_ ) {
			if ( wt.pairId == pairId )
				return &wt;
		}
		return nullptr;
	}
	[[nodiscard]] const BoundingOverwatchRuntime* findOverwatch( uint32_t groupId ) const noexcept {
		for ( const auto& ow : overwatchGroups_ ) {
			if ( ow.groupId == groupId )
				return &ow;
		}
		return nullptr;
	}
	[[nodiscard]] const std::vector<FlatPath>& paths() const noexcept { return paths_; }
	[[nodiscard]] const std::vector<FlatWaypoint>& waypoints() const noexcept { return waypoints_; }
	[[nodiscard]] const std::vector<BlockingMark>& marks() const noexcept { return marks_; }
	[[nodiscard]] const std::vector<SyncedBeatRuntime>& syncedBeats() const noexcept { return syncedBeats_; }
	[[nodiscard]] const std::vector<std::string>& syncedBeatNames() const noexcept { return syncedBeatNames_; }
	[[nodiscard]] const std::vector<SyncedBeatAssignment>& beatAssignments() const noexcept {
		return beatAssignments_;
	}
	[[nodiscard]] size_t pathCount() const noexcept { return paths_.size(); }
	[[nodiscard]] size_t markCount() const noexcept { return marks_.size(); }
	[[nodiscard]] size_t actorCount() const noexcept { return actors_.size(); }
};

} // namespace engine::ai::choreography
