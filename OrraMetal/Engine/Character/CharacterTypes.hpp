#pragma once

// ============================================================================
// OrraMetal Engine-Generic Character Control, Traversal & Player Input Types
//
// Shared POD vocabulary for:
//   - CharacterMovementController (capsule modes, steps, slopes, jump, climb,
//     hang, vault, dodge, root-motion blending, moving platforms)
//   - TraversalDetector (vault edges, ledges, hang points, shimmy spans,
//     ladders, drop-offs -> MultiAnchorMotionWarper anchors)
//   - CharacterControllerOrchestrator (fixed-order per-tick player/NPC layer:
//     input -> intent -> attention/lock-on/rest -> state/combat -> movement ->
//     warping/IK -> powered physics + single PhysiologyExertion model)
//   - PlatformInputHub (KB+Mouse, Apple Trackpad+KB, Steam/Steam Deck, Xbox,
//     PlayStation DualSense/DS4, Switch Pro, Generic MFi/HID)
//
// Strictly engine-generic: zero game-specific assets, characters, or constants.
// Coordinate convention: right-handed Z-up (+Z up, centimetres, radians, sec).
// ============================================================================

#include "Engine/Core/AllCoreRuntime.hpp"

#include <array>
#include <cmath>
#include <cstdint>

namespace engine::character {

using engine::core::V2;
using engine::core::V3;
using engine::core::V4;

// ============================================================================
// Movement Modes, Gait, Dodge & Hand Availability
// ============================================================================

enum class MovementMode : uint8_t {
	Grounded = 0,
	Crouched = 1,
	Airborne = 2,
	Hanging = 3,
	Climbing = 4,
	Vaulting = 5,
	Mantling = 6,
	Dodging = 7,
	RootMotionLocked = 8,
	RagdollRecovery = 9,
};

enum class GaitKind : uint8_t {
	Idle = 0,
	Walk = 1,
	Jog = 2,
	Run = 3,
	Dash = 4,
	CrouchIdle = 5,
	CrouchWalk = 6,
};

enum class DodgeKind : uint8_t {
	None = 0,
	Roll = 1,
	SidestepLeft = 2,
	SidestepRight = 3,
	Backstep = 4,
};

enum class HangStyle : uint8_t {
	None = 0,
	Braced = 1, // Wall below supports feet
	Free = 2,   // Open air below feet
};

enum class HandAvailability : uint8_t {
	BothFree = 0,
	RightOccupied = 1, // Prefer left-handed vault/catch
	LeftOccupied = 2,  // Prefer right-handed vault/catch
	BothOccupied = 3,
};

enum class VaultHandedness : uint8_t {
	None = 0,
	LeftHand = 1,
	RightHand = 2,
	TwoHanded = 3,
};

// ============================================================================
// Authored Character Body Geometry & Motion Profile (Per-Character Data)
// ============================================================================

struct CharacterBodySpec {
	float capsuleRadiusCm = 26.0f;
	float standingHalfHeightCm = 58.0f;   // Total height = 2*(halfHeight + radius)
	float crouchedHalfHeightCm = 32.0f;
	float eyeHeightStandingCm = 154.0f;
	float eyeHeightCrouchedCm = 98.0f;
	float shoulderWidthCm = 38.0f;
	float armReachUpCm = 205.0f;          // Standing reach overhead from feet
	float handGripRadiusCm = 5.0f;
	float bodyMassKg = 60.0f;
	float carriedMassKg = 0.0f;
	float neckMaxYawRad = 1.22f;          // ~70 deg anatomical yaw limit
	float neckMaxPitchUpRad = 0.78f;      // ~45 deg up
	float neckMaxPitchDownRad = 0.87f;    // ~50 deg down

	// Gait target speeds (cm/s) — authored per character/archetype
	float walkSpeedCmS = 140.0f;
	float jogSpeedCmS = 280.0f;
	float runSpeedCmS = 440.0f;
	float dashSpeedCmS = 620.0f;
	float crouchSpeedCmS = 115.0f;
	float backwardSpeedScale = 0.72f;
	float strafeSpeedScale = 0.85f;
	float jumpTakeoffSpeedCmS = 470.0f;
	float climbSpeedCmS = 135.0f;
	float shimmySpeedCmS = 95.0f;
	float rollDistanceCm = 230.0f;
	float rollDurationSec = 0.56f;
	float sidestepDistanceCm = 125.0f;
	float sidestepDurationSec = 0.34f;
	float backstepDistanceCm = 145.0f;
	float backstepDurationSec = 0.38f;
};

// ============================================================================
// Traversal Opportunities & World Contact Anchors
// ============================================================================

enum class TraversalOpportunityKind : uint8_t {
	None = 0,
	Vault = 1,
	Mantle = 2,
	LedgeCatch = 3,
	LedgeDropToHang = 4,
	LadderMountBottom = 5,
	LadderMountTop = 6,
	LadderAirCatch = 7,
	DropOff = 8,
};

struct LadderDescriptor {
	uint64_t ladderId = 0u;
	V3 bottomCenterCm{};                  // Base center on ground at ladder face
	V3 topCenterCm{};                     // Top center at top edge
	V3 faceNormal{ 0.0f, -1.0f, 0.0f };   // Outward normal facing climber
	float widthCm = 46.0f;
	float rungSpacingCm = 30.0f;
	float standOffsetCm = 34.0f;          // Climber capsule center offset along faceNormal
	uint32_t rungCount = 0u;              // 0 = auto-derive from height / rungSpacingCm
	bool allowTopMount = true;
	bool allowBottomMount = true;
	bool allowAirCatch = true;
};

struct TraversalOpportunity {
	TraversalOpportunityKind kind = TraversalOpportunityKind::None;
	VaultHandedness vaultHand = VaultHandedness::None;
	HangStyle hangStyle = HangStyle::None;
	uint64_t surfaceId = 0u;              // Collider ID or Ladder ID
	float score = 0.0f;
	float obstacleHeightCm = 0.0f;        // Relative to character feet Z
	float obstacleDepthCm = 0.0f;         // Thickness across vault deck
	float dropHeightCm = 0.0f;            // Vertical drop on far side (for vaults/drop-offs)

	// World-space contact & clearance anchors feeding MultiAnchorMotionWarper
	V3 approachPosCm{};
	V3 edgePointCm{};                     // Primary edge/ledge lip center
	V3 wallNormal{ 0.0f, -1.0f, 0.0f };   // Outward normal facing character
	V3 surfaceNormal{ 0.0f, 0.0f, 1.0f }; // Top deck normal
	V3 leftHandAnchorCm{};
	V3 rightHandAnchorCm{};
	V3 clearanceApexCm{};                 // Mid-air pelvis/foot clearance peak
	V3 landingPosCm{};                    // Far-side landing or mantle top standing feet pos
	V3 landingNormal{ 0.0f, 0.0f, 1.0f };
	float targetYawRad = 0.0f;            // Facing toward obstacle/wall/ladder

	// Ledge / ladder extras
	bool canShimmyLeft = false;
	bool canShimmyRight = false;
	bool canPullUp = false;
	uint32_t ladderRungIndex = 0u;
	float ladderRungZCm = 0.0f;
};

// ============================================================================
// Attention, Lock-On, Threat Awareness & Rest Presence
// ============================================================================

enum class ThreatPresenceLevel : uint8_t {
	CalmRest = 0,             // No threat, low exertion: planted feet, natural glances & fidgets
	Attentive = 1,            // Curious/aware or moving briskly
	Targeted = 2,             // Enemy targeting or lock-on engaged
	ImmediateDanger = 3,      // Incoming strike/hazard/combat proximity
	ExertionRecovery = 4,     // Post-effort heavy breathing recovery settling back to calm
};

struct TargetCandidate {
	uint64_t entityId = 0u;
	V3 worldPosCm{};
	V3 focusPointCm{};        // Chest/head lock-on point
	V3 velocityCmS{};
	float threatWeight01 = 0.0f;
	bool isHostile = true;
	bool isTargetingMe = false;
	bool isTelegraphingAttack = false;
	bool isAlive = true;
};

struct AttentionAndPresenceState {
	ThreatPresenceLevel presence = ThreatPresenceLevel::CalmRest;
	uint64_t lockedTargetId = 0u;
	bool lockOnActive = false;
	V3 lockedTargetPosCm{};
	V3 lockedTargetFocusCm{};
	float lockedTargetDistCm = 0.0f;

	// Threat & rest-behavior weights in [0, 1]
	float threatLevel01 = 0.0f;
	float calmRestWeight01 = 1.0f;
	float vigilanceWeight01 = 0.0f;
	float exertionRecoveryWeight01 = 0.0f;
	bool beingTargeted = false;
	bool incomingDanger = false;
	float timeSinceLastThreatSec = 60.0f;
	float timeInCalmRestSec = 0.0f;

	// Anatomically clamped gaze & rest-fidget state
	V3 gazeTargetWorldCm{};
	float gazeYawLocalRad = 0.0f;
	float gazePitchLocalRad = 0.0f;
	float gazeBlendWeight01 = 0.0f;
	bool fidgetTriggeredThisTick = false;
	uint32_t fidgetVariantIndex = 0u;
};

// ============================================================================
// Normalized Character Intent (Shared by Player Input AND NPC/AI Brains!)
// ============================================================================

enum class CombatRequestKind : uint8_t {
	None = 0,
	PrimaryCut = 1,
	HeavyCut = 2,
	Lunge = 3,
	Sweep = 4,
	PrecisionStab = 5,
	Parry = 6,
	BlockHold = 7,
};

struct CharacterIntent {
	// Horizontal movement intent in world XY (length in [0, 1]; analog speed!)
	V2 moveWorldXY{};
	float moveMagnitude01 = 0.0f;
	float desiredFacingYawRad = 0.0f;
	bool hasExplicitFacing = false; // e.g., lock-on strafe or aim facing

	// Analog camera/look request (radians delta or normalized stick rate)
	V2 lookDeltaRad{};
	float zoomDelta = 0.0f;

	// Gait & posture toggles/holds
	bool sprintHeld = false;
	bool dashPressed = false;
	bool crouchHeld = false;
	bool crouchTogglePressed = false;

	// Vertical / traversal actions
	bool jumpPressed = false;
	bool jumpHeld = false;
	bool traversalPressed = false;      // Vault / mantle / climb / ledge catch
	bool dropOrReleasePressed = false;  // Release hang / drop from ledge / quick dismount
	float climbVerticalAxis = 0.0f;     // [-1, +1] up/down on ladder or wall
	float shimmyLateralAxis = 0.0f;     // [-1, +1] left/right while hanging

	// Evasion & combat
	bool dodgePressed = false;
	DodgeKind explicitDodgeKind = DodgeKind::None; // None = derive from stick + lock-on
	CombatRequestKind combatRequest = CombatRequestKind::None;
	bool blockHeld = false;
	bool interactPressed = false;

	// Lock-on & target switch
	bool lockOnTogglePressed = false;
	int8_t switchTargetDir = 0;         // -1 left, +1 right, 0 none

	// Equipment / hand availability (drives left/right/two-handed vault selection)
	HandAvailability handAvailability = HandAvailability::BothFree;
};

// ============================================================================
// Platform Controller Families & Unified Action IDs
// ============================================================================

enum class ControllerFamily : uint8_t {
	KeyboardMouse = 0,
	TrackpadKeyboard = 1,
	Xbox = 2,
	Steam = 3,           // Steam Controller / Steam Deck / Steam Input
	PlayStation = 4,     // DualSense / DualSense Edge / DualShock 4
	SwitchPro = 5,
	GenericGamepad = 6,
};

// Canonical engine player actions bound across KB+Mouse, Trackpad, Steam, Xbox, PS, Switch
enum class PlayerAction : uint16_t {
	Sprint = 0,
	Dash = 1,
	Crouch = 2,
	Jump = 3,
	VaultOrClimb = 4,
	DropOrRelease = 5,
	Dodge = 6,
	PrimaryAttack = 7,
	HeavyAttack = 8,
	SweepOrSpecial = 9,
	LungeOrStab = 10,
	ParryOrBlock = 11,
	LockOn = 12,
	SwitchTargetLeft = 13,
	SwitchTargetRight = 14,
	Interact = 15,
	Pause = 16,
	Count = 17,
};

enum class PlayerAxis2D : uint16_t {
	Move = 0,
	Look = 1,
	Count = 2,
};

} // namespace engine::character
