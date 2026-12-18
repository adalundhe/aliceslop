#pragma once
#ifndef ORRA_ENGINE_PHYSICS_FRONTIERNEXT_INTERACTIVE_BIO_AND_SLICING_PHYSICS_H_INCLUDED
#define ORRA_ENGINE_PHYSICS_FRONTIERNEXT_INTERACTIVE_BIO_AND_SLICING_PHYSICS_H_INCLUDED

// ============================================================================
// OrraMetal Physics Wave C2 — Interactive Bio & Slicing Physics
// POD ABI & Anatomical / Contact-Mechanics Primitives (Pure C++20, Zero Allocs)
//
// Physics Foundations:
//  1. Multi-Finger Tendon-Driven Compliant Grasping (`TendonGraspSolver`):
//     - 5-finger x 3-phalanx anatomical hand (Thumb, Index, Middle, Ring, Little)
//     - Contact-conforming SDF finger curling (zero clipping / zero penetration)
//     - Projected Gauss-Seidel wrench-equilibrium solver optimizing physiological
//       flexor tendon tensions inside Coulomb friction cones
//     - Force-closure wrench-space quality margin & DualSense trigger haptics
//  2. Physical Blade-Edge Alignment, Cutting Drag, Glancing Armor Deflection &
//     Steel-on-Steel Parry Binding / Sliding / Winding (`BladeContactMechanics`)
// ============================================================================

#include <array>
#include <cstddef>
#include <cstdint>
#include <simd/simd.h>
#include <type_traits>

namespace engine::physics::frontier {

inline constexpr float kBioPi = 3.14159265358979323846f;
inline constexpr uint32_t kBioFingerCount = 5u;
inline constexpr uint32_t kBioPhalangesPerFinger = 3u;
inline constexpr uint32_t kBioMaxGraspContacts = 6u; // 5 fingers + optional palm opposition pad

enum GraspTargetKind : uint32_t {
	kGraspTargetCylinder = 0u, // Hilt, rope, bar, pole
	kGraspTargetLedge = 1u,    // Climbable ledge / masonry lip
	kGraspTargetSphere = 2u,   // Pommel, knob, stone
	kGraspTargetBox = 3u,      // Beam, crate edge, flat grip
};

enum BladeContactOutcome : uint32_t {
	kBladeOutcomeNone = 0u,
	kBladeOutcomeCleanCut = 1u,
	kBladeOutcomeStalledCut = 2u,
	kBladeOutcomeFlatSlap = 3u,
	kBladeOutcomeGlancingDeflect = 4u,
};

enum BladeBindRegime : uint32_t {
	kBladeBindNone = 0u,
	kBladeBindClash = 1u,
	kBladeBindLocked = 2u,
	kBladeBindSliding = 3u,
};

struct alignas( 16 ) GraspTargetDesc {
	simd_float3 centerM = simd_make_float3( 0.0f, 0.0f, 0.0f );
	simd_float3 primaryAxis = simd_make_float3( 0.0f, 0.0f, 1.0f );  // Cylinder axis or ledge top normal (+Z)
	simd_float3 secondaryAxis = simd_make_float3( 0.0f, 1.0f, 0.0f ); // Ledge front normal (facing hand) or box Y
	simd_float3 halfExtentsM = simd_make_float3( 0.25f, 0.15f, 0.15f );
	float radiusM = 0.022f;          // Cylinder/sphere radius or ledge lip rounding radius
	float halfLengthM = 0.12f;       // Cylinder half-length or ledge half-width
	float frictionMu = 0.72f;        // Skin/glove-to-surface Coulomb friction coefficient
	float complianceMPerN = 1.0e-5f; // Surface compliance (0 = rigid steel, higher = rope/leather)
	uint32_t kind = kGraspTargetCylinder;
};
static_assert( std::is_trivially_copyable_v<GraspTargetDesc> && std::is_standard_layout_v<GraspTargetDesc> );

struct alignas( 16 ) HandGraspPoseInput {
	simd_float3 palmCenterM = simd_make_float3( 0.0f, 0.0f, 0.0f );
	simd_float3 palmNormalUnit = simd_make_float3( 0.0f, 1.0f, 0.0f );  // Out of palm toward target
	simd_float3 palmForwardUnit = simd_make_float3( 0.0f, 0.0f, 1.0f ); // Toward fingertips
	simd_float3 palmThumbUnit = simd_make_float3( 1.0f, 0.0f, 0.0f );   // Radial thumb side
	simd_float3 externalForceN = simd_make_float3( 0.0f, 0.0f, 0.0f );  // Load exerted on object (or weight)
	simd_float3 externalTorqueNm = simd_make_float3( 0.0f, 0.0f, 0.0f );
	float gripEffort01 = 0.75f; // Normalized volitional flexor command [0..1]
	float handScale = 1.0f;
	bool allowPalmOpposition = true;
};

struct alignas( 16 ) FingerGraspState {
	simd_float3 contactPosM = simd_make_float3( 0.0f, 0.0f, 0.0f );
	simd_float3 contactNormalIntoObj = simd_make_float3( 0.0f, 0.0f, 0.0f );
	simd_float3 contactForceN = simd_make_float3( 0.0f, 0.0f, 0.0f );
	std::array<float, kBioPhalangesPerFinger> jointAnglesRad{ 0.0f, 0.0f, 0.0f };
	float tendonTensionN = 0.0f;
	float maxTendonTensionN = 90.0f;
	float normalForceN = 0.0f;
	float tangentialForceN = 0.0f;
	float frictionConeSlackN = 0.0f;
	float penetrationDepthM = 0.0f;
	bool inContact = false;
};

struct GraspSolveResult {
	std::array<FingerGraspState, kBioFingerCount> fingers{};
	simd_float3 palmContactPosM = simd_make_float3( 0.0f, 0.0f, 0.0f );
	simd_float3 palmContactForceN = simd_make_float3( 0.0f, 0.0f, 0.0f );
	bool palmInContact = false;

	uint32_t activeContactCount = 0u;
	bool forceClosureAchieved = false;
	float forceClosureMarginN = 0.0f;
	float wrenchResidualNorm = 0.0f;
	float totalGripForceN = 0.0f;
	float maxPenetrationM = 0.0f;
	float slipRisk01 = 1.0f;
	float dualSenseTriggerResistance01 = 0.0f;
	float dualSenseTriggerStartPos01 = 0.2f;
};

struct BladePhysicsDesc {
	float massKg = 1.15f;
	float inertiaKgM2 = 0.14f;
	float bladeLengthM = 0.85f;
	float chordWidthM = 0.042f;
	float edgeBevelHalfAngleRad = 0.18f; // ~10.3 deg per side (sharp sword/knife bevel)
	float sharpness01 = 0.92f;
	float hardnessHv = 600.0f;           // ~55 HRC hardened blade steel
	float steelFrictionStatic = 0.36f;
	float steelFrictionKinetic = 0.22f;
	float steelRestitution = 0.22f;
};

struct alignas( 16 ) CutTargetMaterialDesc {
	simd_float3 surfaceNormalUnit = simd_make_float3( 0.0f, 0.0f, 1.0f );
	float fractureToughnessJPerM2 = 1800.0f; // G_c [J/m^2]
	float yieldStrengthPa = 2.0e6f;          // Bulk shear/compressive yield stress [Pa]
	float hardnessHv = 40.0f;                // Vickers hardness (soft organic ~25-40, plate armor ~550-700)
	float thicknessM = 0.18f;
	float frictionMu = 0.25f;
	bool isArmor = false;
};

struct alignas( 16 ) BladeCutResult {
	simd_float3 cuttingDragForceN = simd_make_float3( 0.0f, 0.0f, 0.0f );
	simd_float3 exitVelocityMps = simd_make_float3( 0.0f, 0.0f, 0.0f );
	simd_float3 twistTorqueNm = simd_make_float3( 0.0f, 0.0f, 0.0f );
	simd_float3 deflectNormalImpulseNs = simd_make_float3( 0.0f, 0.0f, 0.0f );
	float edgeAlignmentAngleRad = 0.0f;
	float incidenceAngleRad = 0.0f;
	float criticalDeflectAngleRad = 0.0f;
	float slicePushRatio = 0.0f;
	float cutDepthM = 0.0f;
	float cuttingDragMagN = 0.0f;
	float sparkIntensity01 = 0.0f;
	uint32_t outcome = kBladeOutcomeNone;
};

struct alignas( 16 ) BladeMotionState {
	simd_float3 hiltPosM = simd_make_float3( 0.0f, 0.0f, 0.0f );
	simd_float3 tipPosM = simd_make_float3( 0.0f, 0.85f, 0.0f );
	simd_float3 edgeDirUnit = simd_make_float3( 1.0f, 0.0f, 0.0f );
	simd_float3 linearVelMps = simd_make_float3( 0.0f, 0.0f, 0.0f );
	simd_float3 angularVelRadPerS = simd_make_float3( 0.0f, 0.0f, 0.0f );
	float pressForceN = 0.0f; // Sustained active bind pressure toward opponent
	BladePhysicsDesc desc{};
};

struct alignas( 16 ) BladeBindResult {
	simd_float3 contactPosAM = simd_make_float3( 0.0f, 0.0f, 0.0f );
	simd_float3 contactPosBM = simd_make_float3( 0.0f, 0.0f, 0.0f );
	simd_float3 contactNormalBToA = simd_make_float3( 0.0f, 0.0f, 1.0f );
	simd_float3 linearImpulseOnANs = simd_make_float3( 0.0f, 0.0f, 0.0f );
	simd_float3 linearImpulseOnBNs = simd_make_float3( 0.0f, 0.0f, 0.0f );
	simd_float3 angularImpulseOnANms = simd_make_float3( 0.0f, 0.0f, 0.0f );
	simd_float3 angularImpulseOnBNms = simd_make_float3( 0.0f, 0.0f, 0.0f );
	simd_float3 windTorqueOnANm = simd_make_float3( 0.0f, 0.0f, 0.0f );
	float contactFracA01 = 0.5f; // 0 = forte (hilt), 1 = foible (tip)
	float contactFracB01 = 0.5f;
	float leverageRatioAOverB = 1.0f;
	float normalImpulseMagNs = 0.0f;
	float tangentialSlideSpeedMps = 0.0f;
	float sparkIntensity01 = 0.0f;
	uint32_t regime = kBladeBindNone;
};

} // namespace engine::physics::frontier

#endif // ORRA_ENGINE_PHYSICS_FRONTIERNEXT_INTERACTIVE_BIO_AND_SLICING_PHYSICS_H_INCLUDED
