// Comprehensive Pure C++20 / Objective-C++ Regression & Zero-Allocation Proof Suite for:
//   - OrraMetal/Engine/Character/CharacterTypes.hpp
//   - OrraMetal/Engine/Character/CharacterMovementController.hpp
//   - OrraMetal/Engine/Character/TraversalDetector.hpp
//   - OrraMetal/Engine/Character/KineticParkourAndFlow.hpp
//   - OrraMetal/Engine/Character/CharacterControllerOrchestrator.hpp
//   - OrraMetal/Engine/Input/PlatformInputHub.hpp
//
// Coverage (12 Non-Trivial Behavioral, Physical, Hardware & Allocation Suites):
//   1. Strict Config Loading & Mirroring (all 5 Engine configs + typed ConfigError rejections)
//   2. Core CharacterMovementController (gaits, analog scaling, stairs, 25/68 deg slopes,
//      crouch/overhang, coyote/buffer/apex/cut jump, 4 dodges, moving platform, SI wattage)
//   3. TraversalDetector & MultiAnchorMotionWarper Contact Pinning (88/110 cm vaults,
//      handedness, bisected thickness, 210 cm braced/free ledges, shimmy, ladder, <0.5 mm IK)
//   4. Orthogonal ParkourAgencyProfile (momentumFlow / balancedHybrid / masteryPrecision),
//      ParkourTimingGrade rewards, ContinuousTraversalComposer lookahead & ParkourRigContacts
//   5. Extended Bleeding-Edge Movement Modes (Prone, Crouch-Slide under low gap, Wall-Run L/R +
//      chained Wall-Kick, Quick-Turn 180, Air-Dash, Grapple Swing/Zip, Zipline, Gliding,
//      Swimming/Wading, capability-gated 3D Boost Flight + QB + AB, Weighted vs Responsive)
//   6. Load Balance, Footing & Traction Solver (agile vs heavy carrier on wet muddy downhill
//      cross-slope, heel-brake skidding, unbraced stumble vs active L/R strap stabilization)
//   7. Full 6-Stage CharacterControllerOrchestrator (Player + NPC reuse, FCS hard-lock + lead
//      prediction + target switch, Arkham freeflow soft-lock/counter, Sekiro deflect + guard
//      break, CalmRestBeatScheduler pause/interrupt/no-mid-decay-restart)
//   8. Single Exertion Authority (PhysiologyExertionSystem sustained effort, heart rate/breath/
//      per-limb drop, exertion traversal gating, live station-change serialization, recovery)
//   9. Dynamic Rigid Body Push Coupling (ParallelPhysicsWorld Newton-3rd-law impulse + mass cap)
//  10. Full Hardware Player Input Stack (KB+Mouse, Apple Trackpad + palm/momentum/Force Touch,
//      Steam Deck dual touchpads/paddles/Kalman gyro, Xbox Elite paddles/L3 latch, DualSense
//      10-zone AdaptiveTriggerSynthesizer + HdVoiceCoilHapticsSynth stereo LRA, Switch Pro
//      glyphs, auto device switch, rebinding, hot-plug, macOS PlatformInputHost ARC lifecycle)
//  11. Strict Zero-Steady-State-Allocation Proof (global operator new counter: 0 allocs across
//      1,000 continuous integrated input + orchestrator + combat + haptics ticks!)
//  12. Clean Diagnostic Summary & Exit Code

#import <AppKit/AppKit.h>
#import <CoreHaptics/CoreHaptics.h>
#import <Foundation/Foundation.h>
#import <GameController/GameController.h>

#include "Engine/Animation/Frontier/SyncedInteractionWarp.hpp"
#include "Engine/Character/CharacterControllerOrchestrator.hpp"
#include "Engine/Character/CharacterMovementController.hpp"
#include "Engine/Character/CharacterTypes.hpp"
#include "Engine/Character/KineticParkourAndFlow.hpp"
#include "Engine/Character/TraversalDetector.hpp"
#include "Engine/Core/Config.hpp"
#include "Engine/Input/PlatformInputHub.hpp"
#include "Engine/Physics/Collision/Frontier/ScrewCcdAndSceneQueries.hpp"
#include "Engine/Physics/Rigid/ParallelSolver.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <new>
#include <numbers>
#include <span>
#include <string>
#include <string_view>
#include <vector>

// ============================================================================
// Global Lock-Free Heap Allocation Counter (Strict Zero-Alloc Steady-State Gate)
// ============================================================================

namespace {

std::atomic<bool> gCountAllocations{ false };
std::atomic<uint64_t> gAllocCount{ 0ull };

void* trackedAlloc( std::size_t size, std::size_t alignment ) {
	if ( gCountAllocations.load( std::memory_order_relaxed ) ) {
		gAllocCount.fetch_add( 1ull, std::memory_order_relaxed );
	}
	const std::size_t req = ( size == 0u ) ? 1u : size;
	if ( alignment <= alignof( std::max_align_t ) ) {
		if ( void* p = std::malloc( req ) ) {
			return p;
		}
		throw std::bad_alloc();
	}
	const std::size_t effAlign = std::max<std::size_t>( alignment, sizeof( void* ) );
	void* p = nullptr;
	if ( posix_memalign( &p, effAlign, req ) != 0 || p == nullptr ) {
		throw std::bad_alloc();
	}
	return p;
}

struct ScopedZeroAllocProbe {
	ScopedZeroAllocProbe() noexcept {
		gAllocCount.store( 0ull, std::memory_order_release );
		gCountAllocations.store( true, std::memory_order_release );
	}
	~ScopedZeroAllocProbe() noexcept { gCountAllocations.store( false, std::memory_order_release ); }

	[[nodiscard]] uint64_t allocations() const noexcept {
		return gAllocCount.load( std::memory_order_acquire );
	}
};

} // namespace

void* operator new( std::size_t size ) {
	return trackedAlloc( size, alignof( std::max_align_t ) );
}
void* operator new[]( std::size_t size ) {
	return trackedAlloc( size, alignof( std::max_align_t ) );
}
void* operator new( std::size_t size, std::align_val_t al ) {
	return trackedAlloc( size, static_cast<std::size_t>( al ) );
}
void* operator new[]( std::size_t size, std::align_val_t al ) {
	return trackedAlloc( size, static_cast<std::size_t>( al ) );
}
void operator delete( void* p ) noexcept {
	std::free( p );
}
void operator delete[]( void* p ) noexcept {
	std::free( p );
}
void operator delete( void* p, std::size_t ) noexcept {
	std::free( p );
}
void operator delete[]( void* p, std::size_t ) noexcept {
	std::free( p );
}
void operator delete( void* p, std::align_val_t ) noexcept {
	std::free( p );
}
void operator delete[]( void* p, std::align_val_t ) noexcept {
	std::free( p );
}
void operator delete( void* p, std::size_t, std::align_val_t ) noexcept {
	std::free( p );
}
void operator delete[]( void* p, std::size_t, std::align_val_t ) noexcept {
	std::free( p );
}

// ============================================================================
// Test Assertions, Namespace Aliases & Shared Geometry / Rig Helpers
// ============================================================================

namespace {

namespace core = engine::core;
namespace ch = engine::character;
namespace inp = engine::input;
namespace inpf = engine::input::frontier;
namespace phys = engine::physics::collision::frontier;
namespace coll = engine::physics::collision;
namespace rigid = engine::physics::rigid;
namespace anim = engine::animation;
namespace animf = engine::animation::frontier;

using core::V2;
using core::V3;
using core::V4;

constexpr float kPi = std::numbers::pi_v<float>;
constexpr float kDegToRad = kPi / 180.0f;
constexpr float kDt60 = 1.0f / 60.0f;

int gFailures = 0;

#define CHECK( cond )                                                                                          \
	do {                                                                                                       \
		if ( !( cond ) ) {                                                                                     \
			std::cerr << "[FAIL] " << __FILE__ << ":" << __LINE__ << " -> " << #cond << "\n";                  \
			++gFailures;                                                                                       \
		}                                                                                                      \
	} while ( 0 )

#define CHECK_NEAR( a, b, eps )                                                                                \
	do {                                                                                                       \
		const double _a = static_cast<double>( a );                                                            \
		const double _b = static_cast<double>( b );                                                            \
		const double _e = static_cast<double>( eps );                                                          \
		if ( !std::isfinite( _a ) || !std::isfinite( _b ) || std::fabs( _a - _b ) > _e ) {                     \
			std::cerr << "[FAIL] " << __FILE__ << ":" << __LINE__ << " -> |" << _a << " - " << _b << "| > "    \
					  << _e << " (" << #a << " vs " << #b << ")\n";                                            \
			++gFailures;                                                                                       \
		}                                                                                                      \
	} while ( 0 )

[[nodiscard]] V4 quatFromAxisAngleV4( V3 axis, float rad ) noexcept {
	const float len = simd_length( axis );
	if ( len <= 1e-8f ) {
		return rigid::identity;
	}
	const V3 u = axis / len;
	const float half = 0.5f * rad;
	const float s = std::sin( half );
	const float c = std::cos( half );
	return V4{ u.x * s, u.y * s, u.z * s, c };
}

[[nodiscard]] float wrapAnglePi( float rad ) noexcept {
	float a = std::fmod( rad + kPi, 2.0f * kPi );
	if ( a < 0.0f ) {
		a += 2.0f * kPi;
	}
	return a - kPi;
}

[[nodiscard]] float horizSpeed( V3 v ) noexcept {
	return std::hypot( v.x, v.y );
}

// Adds a sloped ramp box whose top deck meets Z = baseZ at X = startX and rises along +X at `slopeDeg`.
void addSlopedRampBox( phys::SceneQueryWorld& world, uint64_t id, float startX, float centerY, float baseZ,
					   float halfLengthCm, float halfWidthCm, float halfThickCm, float slopeDeg ) {
	const float rad = slopeDeg * kDegToRad;
	const float c = std::cos( rad );
	const float s = std::sin( rad );
	// Rotation about +Y by -slopeDeg maps local +X -> (+cos, 0, +sin) and local +Z -> (-sin, 0, +cos).
	const V4 rot = quatFromAxisAngleV4( V3{ 0.0f, 1.0f, 0.0f }, -rad );
	const V3 center{
		startX + halfLengthCm * c + halfThickCm * s,
		centerY,
		baseZ + halfLengthCm * s - halfThickCm * c,
	};
	world.addBox( id, center, rot, V3{ halfLengthCm, halfWidthCm, halfThickCm } );
}

// 24-bone standard Z-up humanoid test rig for verifying TraversalDetector -> MultiAnchorMotionWarper IK.
struct TestHumanoidRig {
	anim::SkeletonData skel{};
	animf::LimbChainDef leftArm{};
	animf::LimbChainDef rightArm{};
	ch::TraversalRigMapping rigMap{};
};

TestHumanoidRig makeTestHumanoidRig() {
	TestHumanoidRig hr{};
	auto& s = hr.skel;
	constexpr uint32_t kBones = 24u;
	s.parentIndex.resize( kBones, -1 );
	s.bindPos.assign( kBones, V3{ 0.0f, 0.0f, 0.0f } );
	s.bindRot.assign( kBones, anim::Quat::identity() );
	s.bindScale.assign( kBones, V3{ 1.0f, 1.0f, 1.0f } );

	auto setBone = [&]( uint32_t i, int16_t parent, V3 pos ) {
		s.parentIndex[i] = parent;
		s.bindPos[i] = pos;
	};

	setBone( 0u, -1, V3{ 0.0f, 0.0f, 94.0f } );		// Pelvis
	setBone( 1u, 0, V3{ 0.0f, 10.0f, -2.0f } );		// L_Hip
	setBone( 2u, 1, V3{ 0.0f, 0.0f, -42.0f } );		// L_Knee
	setBone( 3u, 2, V3{ 0.0f, 0.0f, -42.0f } );		// L_Ankle (Z = 8 cm)
	setBone( 4u, 0, V3{ 0.0f, -10.0f, -2.0f } );	// R_Hip
	setBone( 5u, 4, V3{ 0.0f, 0.0f, -42.0f } );		// R_Knee
	setBone( 6u, 5, V3{ 0.0f, 0.0f, -42.0f } );		// R_Ankle (Z = 8 cm)
	setBone( 7u, 0, V3{ 0.0f, 0.0f, 14.0f } );		// Spine1
	setBone( 8u, 7, V3{ 0.0f, 0.0f, 15.0f } );		// Spine2
	setBone( 9u, 8, V3{ 0.0f, 0.0f, 16.0f } );		// Chest (Z = 139 cm)
	setBone( 10u, 9, V3{ 0.0f, 0.0f, 11.0f } );		// Neck
	setBone( 11u, 10, V3{ 0.0f, 0.0f, 12.0f } );	// Head
	setBone( 12u, 9, V3{ 0.0f, 8.0f, 4.0f } );		// L_Clavicle
	setBone( 13u, 12, V3{ 0.0f, 10.0f, 0.0f } );	// L_UpperArm
	setBone( 14u, 13, V3{ 24.0f, 4.0f, -20.0f } );	// L_Forearm
	setBone( 15u, 14, V3{ 26.0f, 0.0f, -10.0f } );	// L_Hand
	setBone( 16u, 9, V3{ 0.0f, -8.0f, 4.0f } );		// R_Clavicle
	setBone( 17u, 16, V3{ 0.0f, -10.0f, 0.0f } );	// R_UpperArm
	setBone( 18u, 17, V3{ 24.0f, -4.0f, -20.0f } ); // R_Forearm
	setBone( 19u, 18, V3{ 26.0f, 0.0f, -10.0f } );	// R_Hand
	setBone( 20u, 3, V3{ 14.0f, 0.0f, -8.0f } );	// L_Toe
	setBone( 21u, 6, V3{ 14.0f, 0.0f, -8.0f } );	// R_Toe
	setBone( 22u, 15, V3{ 12.0f, 0.0f, 0.0f } );	// L_Grip
	setBone( 23u, 19, V3{ 12.0f, 0.0f, 0.0f } );	// R_Grip
	s.computeInverseBindPose();
	CHECK( bool( s.validate() ) );

	hr.leftArm = animf::LimbChainDef{ 13u, 14u, 15u, V3{ -0.7f, 0.5f, -0.5f }, true };
	hr.rightArm = animf::LimbChainDef{ 17u, 18u, 19u, V3{ -0.7f, -0.5f, -0.5f }, true };

	hr.rigMap.rootBone = 0u;
	hr.rigMap.leftHandBone = 15u;
	hr.rigMap.rightHandBone = 19u;
	hr.rigMap.leftFootBone = 3u;
	hr.rigMap.rightFootBone = 6u;
	hr.rigMap.leftArmIK = hr.leftArm;
	hr.rigMap.rightArmIK = hr.rightArm;
	return hr;
}

anim::AnimationClipData makeTestVaultClip( const anim::SkeletonData& skel ) {
	const uint32_t frames = 61u; // 1.0s @ 60 Hz
	const uint32_t bones = skel.boneCount();
	std::vector<anim::Transform> aos( static_cast<size_t>( frames ) * bones );
	for ( uint32_t f = 0u; f < frames; ++f ) {
		const float t = static_cast<float>( f ) / static_cast<float>( frames - 1u );
		const float bell = std::sin( t * kPi );
		const float tuck = std::exp( -std::pow( ( t - 0.58f ) / 0.16f, 2.0f ) );
		const float reach = std::exp( -std::pow( ( t - 0.34f ) / 0.20f, 2.0f ) );
		for ( uint32_t b = 0u; b < bones; ++b ) {
			anim::Transform tr{};
			tr.pos = skel.bindPos[b];
			tr.rot = skel.bindRot[b];
			if ( b == 0u ) {
				tr.pos.x = 200.0f * t;
				tr.pos.z = 94.0f + 58.0f * bell;
			} else if ( b == 1u || b == 4u ) {
				tr.rot = anim::quatFromAxisAngle( V3{ 0.0f, 1.0f, 0.0f }, -1.15f * tuck );
			} else if ( b == 2u || b == 5u ) {
				tr.rot = anim::quatFromAxisAngle( V3{ 0.0f, 1.0f, 0.0f }, 1.45f * tuck );
			} else if ( b == 13u || b == 17u ) {
				tr.rot = anim::quatFromAxisAngle( V3{ 0.0f, 1.0f, 0.0f }, 0.55f * reach );
			} else if ( b == 14u || b == 18u ) {
				tr.rot = anim::quatFromAxisAngle( V3{ 0.0f, 1.0f, 0.0f }, -0.35f * reach );
			}
			aos[static_cast<size_t>( f ) * bones + b] = tr;
		}
	}
	auto res = anim::compressClip( aos, bones, frames, 60.0f, false );
	CHECK( bool( res ) );
	return std::move( res ).value();
}

struct TestSummaryMetrics {
	float vaultThicknessCm = 0.0f;
	float vaultHandErrMm = 0.0f;
	float unbracedTiltRad = 0.0f;
	float bracedTiltRad = 0.0f;
	float peakHeartRateBpm = 0.0f;
	float rigidCrateShiftCm = 0.0f;
	uint64_t steadyStateAllocs = UINT64_MAX;
};

// ============================================================================
// TEST 1: Strict Config Loading & Mirroring (All 5 Engine Configs + Rejections)
// ============================================================================

struct LoadedConfigs {
	ch::CharacterMovementControllerConfig movement{};
	ch::TraversalDetectorConfig traversal{};
	ch::KineticParkourAndFlowConfig kinetic{};
	ch::CharacterControllerOrchestratorConfig orchestrator{};
	inp::PlatformInputHubConfig inputHub{};
};

LoadedConfigs test1StrictConfigLoading() {
	LoadedConfigs out{};
	core::ConfigRegistry reg{};

	// 1a. Load all 5 Engine configs and verify mirrored defaults 1:1 with JSON.
	auto rMove = ch::CharacterMovementControllerConfig::loadDefaultConfig( reg );
	CHECK( bool( rMove ) );
	if ( rMove ) {
		out.movement = *rMove.value();
		CHECK_NEAR( out.movement.gravityCmS2, 981.0f, 1e-4f );
		CHECK_NEAR( out.movement.coyoteTimeSec, 0.12f, 1e-5f );
		CHECK_NEAR( out.movement.jumpBufferSec, 0.14f, 1e-5f );
		CHECK_NEAR( out.movement.maxWalkableSlopeDeg, 48.0f, 1e-4f );
		CHECK_NEAR( out.movement.walkToJogThreshold01, 0.42f, 1e-5f );
		CHECK_NEAR( out.movement.jogToRunThreshold01, 0.80f, 1e-5f );
		CHECK_NEAR( out.movement.hardLandingSpeedCmS, 720.0f, 1e-4f );
	}

	auto rTrav = ch::TraversalDetectorConfig::loadDefaultConfig( reg );
	CHECK( bool( rTrav ) );
	if ( rTrav ) {
		out.traversal = *rTrav.value();
		CHECK_NEAR( out.traversal.forwardProbeDistCm, 135.0f, 1e-4f );
		CHECK_NEAR( out.traversal.minVaultHeightCm, 55.0f, 1e-4f );
		CHECK_NEAR( out.traversal.maxVaultHeightCm, 130.0f, 1e-4f );
		CHECK_NEAR( out.traversal.maxVaultThicknessCm, 95.0f, 1e-4f );
		CHECK_NEAR( out.traversal.twoHandedVaultHeightThresholdCm, 102.0f, 1e-4f );
		CHECK_NEAR( out.traversal.maxLedgeCatchHeightCm, 245.0f, 1e-4f );
		CHECK_NEAR( out.traversal.shimmyProbeStepCm, 32.0f, 1e-4f );
		CHECK_NEAR( out.traversal.ladderMountSearchRadiusCm, 110.0f, 1e-4f );
	}

	auto rKin = ch::KineticParkourAndFlowConfig::loadDefaultConfig( reg );
	CHECK( bool( rKin ) );
	if ( rKin ) {
		out.kinetic = *rKin.value();
		CHECK_NEAR( out.kinetic.postureStiffnessRadS2, 28.0f, 1e-4f );
		CHECK_NEAR( out.kinetic.braceSymStiffnessRadS2, 24.0f, 1e-4f );
		CHECK_NEAR( out.kinetic.slideMinEntrySpeedCmS, 240.0f, 1e-4f );
		CHECK_NEAR( out.kinetic.slideClearanceHeightCm, 76.0f, 1e-4f );
		CHECK_NEAR( out.kinetic.wallRunMinEntrySpeedCmS, 260.0f, 1e-4f );
		CHECK_NEAR( out.kinetic.quickTurn180DurationSec, 0.16f, 1e-5f );
		CHECK_NEAR( out.kinetic.airDashSpeedCmS, 980.0f, 1e-4f );
		CHECK_NEAR( out.kinetic.boostFlightCruiseSpeedCmS, 1100.0f, 1e-4f );
		CHECK_NEAR( out.kinetic.assaultBoostSpeedCmS, 2200.0f, 1e-4f );
		CHECK_NEAR( out.kinetic.swimEntrySubmersionRatio, 0.62f, 1e-5f );
		CHECK_NEAR( out.kinetic.swimExitSubmersionRatio, 0.48f, 1e-5f );
	}

	auto rOrch = ch::CharacterControllerOrchestratorConfig::loadDefaultConfig( reg );
	CHECK( bool( rOrch ) );
	if ( rOrch ) {
		out.orchestrator = *rOrch.value();
		CHECK_NEAR( out.orchestrator.lockOnMaxRangeCm, 2400.0f, 1e-4f );
		CHECK_NEAR( out.orchestrator.lockOnBreakRangeCm, 3000.0f, 1e-4f );
		CHECK_NEAR( out.orchestrator.lockOnLeadPredictionSec, 0.22f, 1e-5f );
		CHECK_NEAR( out.orchestrator.freeflowMaxRangeCm, 520.0f, 1e-4f );
		CHECK_NEAR( out.orchestrator.calmRestFirstBeatPauseSec, 6.5f, 1e-4f );
		CHECK_NEAR( out.orchestrator.postureMax, 100.0f, 1e-4f );
		CHECK_NEAR( out.orchestrator.deflectWindowSec, 0.18f, 1e-5f );
		CHECK_NEAR( out.orchestrator.perfectDeflectPostureDamageRatio, 0.25f, 1e-5f );
		CHECK_NEAR( out.orchestrator.rigidPushImpulseScale, 0.85f, 1e-5f );
		CHECK_NEAR( out.orchestrator.rigidMaxPushMassRatio, 3.0f, 1e-4f );
	}

	auto rHub = inp::PlatformInputHubConfig::loadDefaultConfig( reg );
	CHECK( bool( rHub ) );
	if ( rHub ) {
		out.inputHub = *rHub.value();
		CHECK( out.inputHub.eventRingCapacity == 1024u );
		CHECK( out.inputHub.maxSimultaneousGamepads == 4u );
		CHECK_NEAR( out.inputHub.mouseLookSensitivityRadPerPx, 0.0045f, 1e-6f );
		CHECK_NEAR( out.inputHub.trackpadPalmRejectionMs, 180.0f, 1e-4f );
		CHECK( out.inputHub.trackpadFilterMomentumCoast );
		CHECK_NEAR( out.inputHub.gamepadSprintStickThreshold, 0.88f, 1e-5f );
		CHECK( out.inputHub.defaultMoveStick.deadZone == inp::DeadZoneMode::ScaledRadial );
		CHECK( out.inputHub.defaultMoveStick.curve == inp::ResponseCurve::Quadratic );
		CHECK( out.inputHub.defaultLookStick.curve == inp::ResponseCurve::Cubic );
	}

	// 1b. Valid partial override reaches the loaded config cleanly.
	{
		core::ConfigRegistry ovReg{};
		ovReg.setEngineOverrideJson( "Character/CharacterMovementController", R"({"coyote_time_sec": 0.19})" );
		auto res = ch::CharacterMovementControllerConfig::loadDefaultConfig( ovReg );
		CHECK( bool( res ) );
		if ( res ) {
			CHECK_NEAR( res.value()->coyoteTimeSec, 0.19f, 1e-5f );
			CHECK_NEAR( res.value()->gravityCmS2, 981.0f, 1e-4f );
		}
	}

	// 1c. Invalid overrides & malformed schemas rejected cleanly with typed ConfigError.
	{
		core::ConfigRegistry badReg{};
		badReg.setEngineOverrideJson( "Character/CharacterMovementController",
									  R"({"nonexistent_typo_key": 42})" );
		auto res = ch::CharacterMovementControllerConfig::loadDefaultConfig( badReg );
		CHECK( !bool( res ) && res.error().code == core::ConfigErrorCode::UnknownKey );
	}
	{
		core::ConfigRegistry badReg{};
		badReg.setEngineOverrideJson( "Character/CharacterMovementController",
									  R"({"walk_to_jog_threshold_01": 0.85, "jog_to_run_threshold_01": 0.50})" );
		auto res = ch::CharacterMovementControllerConfig::loadDefaultConfig( badReg );
		CHECK( !bool( res ) && res.error().code == core::ConfigErrorCode::RangeViolation );
	}
	{
		core::ConfigRegistry badReg{};
		badReg.setEngineOverrideJson( "Character/TraversalDetector",
									  R"({"min_vault_height_cm": 150.0, "max_vault_height_cm": 100.0})" );
		auto res = ch::TraversalDetectorConfig::loadDefaultConfig( badReg );
		CHECK( !bool( res ) && res.error().code == core::ConfigErrorCode::RangeViolation );
	}
	{
		core::ConfigRegistry badReg{};
		badReg.setEngineOverrideJson( "Character/KineticParkourAndFlow",
									  R"({"swim_entry_submersion_ratio": 0.50, "swim_exit_submersion_ratio": 0.65})" );
		auto res = ch::KineticParkourAndFlowConfig::loadDefaultConfig( badReg );
		CHECK( !bool( res ) && res.error().code == core::ConfigErrorCode::RangeViolation );
	}
	{
		core::ConfigRegistry badReg{};
		badReg.setEngineOverrideJson( "Character/CharacterControllerOrchestrator",
									  R"({"lock_on_max_range_cm": 2500.0, "lock_on_break_range_cm": 2000.0})" );
		auto res = ch::CharacterControllerOrchestratorConfig::loadDefaultConfig( badReg );
		CHECK( !bool( res ) && res.error().code == core::ConfigErrorCode::RangeViolation );
	}
	{
		core::ConfigRegistry badReg{};
		badReg.setEngineOverrideJson( "Input/PlatformInputHub", R"({"event_ring_capacity": 300})" );
		auto res = inp::PlatformInputHubConfig::loadDefaultConfig( badReg );
		CHECK( !bool( res ) && res.error().code == core::ConfigErrorCode::RangeViolation );
	}
	{
		core::ConfigRegistry badReg{};
		badReg.setEngineOverrideJson( "Character/CharacterMovementController", R"({"gravity_cm_s2": "fast"})" );
		auto res = ch::CharacterMovementControllerConfig::loadDefaultConfig( badReg );
		CHECK( !bool( res ) && res.error().code == core::ConfigErrorCode::TypeMismatch );
	}
	{
		auto parsed = core::parseConfigJson( R"({"schema_version": 2})", "bad_schema.json" );
		CHECK( bool( parsed ) );
		auto res = ch::CharacterMovementControllerConfig::fromConfig( parsed.value().asObject(),
																	  "bad_schema.json" );
		CHECK( !bool( res ) && res.error().code == core::ConfigErrorCode::SchemaVersionMismatch );
	}
	{
		auto parsed = core::parseConfigJson( R"({"schema_version": 1})", "missing_keys.json" );
		CHECK( bool( parsed ) );
		auto res = inp::PlatformInputHubConfig::fromConfig( parsed.value().asObject(), "missing_keys.json" );
		CHECK( !bool( res ) && res.error().code == core::ConfigErrorCode::MissingRequiredKey );
	}

	std::printf( "[PASS 1] Strict Config Loading & Mirroring (5 Engine configs + 9 negative error proofs)\n" );
	return out;
}

// ============================================================================
// TEST 2: Core CharacterMovementController (All Modes + Physics Reuse)
// ============================================================================

void test2CoreMovementController( const ch::CharacterMovementControllerConfig& moveCfg ) {
	phys::SceneQueryWorld world{};
	// Massive flat floor Z in [-50, 0]
	world.addBox( 1u, V3{ 1000.0f, 0.0f, -25.0f }, rigid::identity, V3{ 4000.0f, 3000.0f, 25.0f } );

	// Lane Y = 400: 3 step-up stairs (16 cm each -> Z = 16, 32, 48 cm; generous top deck X in [260, 800])
	world.addBox( 10u, V3{ 140.0f, 400.0f, 8.0f }, rigid::identity, V3{ 40.0f, 120.0f, 8.0f } );
	world.addBox( 11u, V3{ 220.0f, 400.0f, 16.0f }, rigid::identity, V3{ 40.0f, 120.0f, 16.0f } );
	world.addBox( 12u, V3{ 530.0f, 400.0f, 24.0f }, rigid::identity, V3{ 270.0f, 120.0f, 24.0f } );

	// Lane Y = 800: 25 deg walkable ramp starting flush with Z = 0 at X = 100
	addSlopedRampBox( world, 20u, 100.0f, 800.0f, 0.0f, 220.0f, 120.0f, 10.0f, 25.0f );

	// Lane Y = 1200: 68 deg unwalkable steep wall/ramp starting at X = 100
	addSlopedRampBox( world, 30u, 100.0f, 1200.0f, 0.0f, 180.0f, 120.0f, 10.0f, 68.0f );

	// Lane Y = 1600: Low ceiling overhang (bottom at Z = 135 cm; standing = 168 cm, crouched = 116 cm)
	world.addBox( 40u, V3{ 200.0f, 1600.0f, 155.0f }, rigid::identity, V3{ 100.0f, 120.0f, 20.0f } );

	// Lane Y = -500: Elevated drop-off deck for coyote-time jump (top at Z = 300, ends at X = 100)
	world.addBox( 50u, V3{ -50.0f, -500.0f, 150.0f }, rigid::identity, V3{ 150.0f, 120.0f, 150.0f } );

	// Lane Y = -1000: Elevated moving platform deck (top at Z = 20 cm, id = 9001, unambiguously above floor 1u)
	world.addBox( 9001u, V3{ 0.0f, -1000.0f, 10.0f }, rigid::identity, V3{ 240.0f, 240.0f, 10.0f } );

	world.rebuildSpatialIndex();

	const ch::CharacterBodySpec body{};
	ch::CharacterMovementController ctrl( moveCfg, body );

	auto runGaitSteady = [&]( float mag01, bool sprint, bool dash, V2 dirXY, bool explicitFace,
							  float faceYaw ) -> ch::CharacterMovementState {
		ctrl.reset( V3{ 0.0f, 0.0f, 0.0f }, faceYaw, true );
		ch::CharacterMoveStepInput in{};
		in.intent.moveWorldXY = dirXY * mag01;
		in.intent.moveMagnitude01 = mag01;
		in.intent.sprintHeld = sprint;
		in.intent.dashPressed = dash;
		in.intent.hasExplicitFacing = explicitFace;
		in.intent.desiredFacingYawRad = faceYaw;
		for ( int i = 0; i < 45; ++i ) {
			(void)ctrl.step( world, in, kDt60 );
		}
		return ctrl.state();
	};

	// 2a. Grounded Walk / Jog / Run / Sprint / Dash + analog proportionality + SI wattage.
	const auto stWalkLow = runGaitSteady( 0.22f, false, false, V2{ 1.0f, 0.0f }, false, 0.0f );
	const auto stWalkHigh = runGaitSteady( 0.40f, false, false, V2{ 1.0f, 0.0f }, false, 0.0f );
	const auto stJog = runGaitSteady( 0.70f, false, false, V2{ 1.0f, 0.0f }, false, 0.0f );
	const auto stRun = runGaitSteady( 1.00f, false, false, V2{ 1.0f, 0.0f }, false, 0.0f );
	const auto stSprint = runGaitSteady( 1.00f, true, false, V2{ 1.0f, 0.0f }, false, 0.0f );
	const auto stDash = runGaitSteady( 0.60f, false, true, V2{ 1.0f, 0.0f }, false, 0.0f );

	CHECK( stWalkLow.gait == ch::GaitKind::Walk );
	CHECK( stWalkHigh.gait == ch::GaitKind::Walk );
	CHECK( stJog.gait == ch::GaitKind::Jog );
	CHECK( stRun.gait == ch::GaitKind::Run );
	CHECK( stSprint.gait == ch::GaitKind::Dash );
	CHECK( stDash.gait == ch::GaitKind::Dash );

	const float vWalkLow = horizSpeed( stWalkLow.velocityCmS );
	const float vWalkHigh = horizSpeed( stWalkHigh.velocityCmS );
	const float vJog = horizSpeed( stJog.velocityCmS );
	const float vRun = horizSpeed( stRun.velocityCmS );
	const float vSprint = horizSpeed( stSprint.velocityCmS );
	const float vDash = horizSpeed( stDash.velocityCmS );
	CHECK( vWalkLow > 40.0f && vWalkLow < vWalkHigh );
	CHECK( vWalkHigh < vJog && vJog < vRun && vRun < vSprint );
	CHECK_NEAR( vRun, body.runSpeedCmS, 8.0f );
	CHECK_NEAR( vSprint, body.dashSpeedCmS, 8.0f );
	CHECK_NEAR( vDash, body.dashSpeedCmS, 8.0f );
	CHECK( stRun.mechanicalPowerDemandW > 100.0f );
	CHECK( stSprint.mechanicalPowerDemandW > stRun.mechanicalPowerDemandW );

	// 2b. Diagonals & backward facing-locked travel.
	const V2 diagDir{ std::sqrt( 0.5f ), std::sqrt( 0.5f ) };
	const auto stDiag = runGaitSteady( 1.0f, false, false, diagDir, false, 0.0f );
	CHECK( stDiag.velocityCmS.x > 250.0f && stDiag.velocityCmS.y > 250.0f );
	CHECK_NEAR( stDiag.yawRad, 0.25f * kPi, 0.08f );

	const auto stBack = runGaitSteady( 1.0f, false, false, V2{ -1.0f, 0.0f }, true, 0.0f );
	CHECK( stBack.velocityCmS.x < -250.0f );
	CHECK_NEAR( horizSpeed( stBack.velocityCmS ), body.runSpeedCmS * body.backwardSpeedScale, 12.0f );
	CHECK_NEAR( stBack.yawRad, 0.0f, 0.05f );

	// 2c. Step-up stairs (3 x 16 cm -> Z = 48 cm).
	{
		ctrl.reset( V3{ 30.0f, 400.0f, 0.0f }, 0.0f, true );
		ch::CharacterMoveStepInput in{};
		in.intent.moveWorldXY = V2{ 1.0f, 0.0f };
		in.intent.moveMagnitude01 = 0.85f;
		bool sawStepUp = false;
		for ( int i = 0; i < 95; ++i ) {
			const auto& st = ctrl.step( world, in, kDt60 );
			if ( st.steppedUp ) {
				sawStepUp = true;
			}
			if ( st.feetPositionCm.x >= 340.0f ) {
				break;
			}
		}
		CHECK( sawStepUp );
		CHECK( ctrl.state().grounded );
		CHECK_NEAR( ctrl.state().feetPositionCm.z, 48.0f, 2.5f );
	}

	// 2d. 25 deg walkable ramp (climbs smoothly, grounded, groundSlopeRad ~ 25 deg).
	{
		ctrl.reset( V3{ 40.0f, 800.0f, 0.0f }, 0.0f, true );
		ch::CharacterMoveStepInput in{};
		in.intent.moveWorldXY = V2{ 1.0f, 0.0f };
		in.intent.moveMagnitude01 = 0.90f;
		float peakSlopeDeg = 0.0f;
		for ( int i = 0; i < 65; ++i ) {
			const auto& st = ctrl.step( world, in, kDt60 );
			if ( st.grounded ) {
				peakSlopeDeg = std::max( peakSlopeDeg, st.groundSlopeRad / kDegToRad );
			}
		}
		CHECK( ctrl.state().grounded );
		CHECK( !ctrl.state().onSteepSlope );
		CHECK( ctrl.state().feetPositionCm.z > 40.0f );
		CHECK_NEAR( peakSlopeDeg, 25.0f, 3.0f );
	}

	// 2e. 68 deg unwalkable steep slope (triggers onSteepSlope & slides downward).
	{
		const float rad68 = 68.0f * kDegToRad;
		const V3 n68{ -std::sin( rad68 ), 0.0f, std::cos( rad68 ) };
		// Point halfway up the 68 deg ramp surface (distance 180 cm along slope from X=100, Z=0).
		const V3 surfPt{ 100.0f + 160.0f * std::cos( rad68 ), 1200.0f, 160.0f * std::sin( rad68 ) };
		// Place capsule bottom hemisphere tangent (+3 cm clearance) outside the 68 deg ramp surface.
		const V3 startFeet = surfPt + n68 * ( body.capsuleRadiusCm + 3.0f ) - V3{ 0.0f, 0.0f, body.capsuleRadiusCm };
		ctrl.reset( startFeet, 0.0f, false );
		ch::CharacterMoveStepInput in{};
		in.intent.moveWorldXY = V2{ 1.0f, 0.0f };
		in.intent.moveMagnitude01 = 0.8f;
		bool sawSteep = false;
		for ( int i = 0; i < 30; ++i ) {
			const auto& st = ctrl.step( world, in, kDt60 );
			if ( st.onSteepSlope ) {
				sawSteep = true;
			}
		}
		CHECK( sawSteep );
		CHECK( !ctrl.state().grounded );
		CHECK( ctrl.state().feetPositionCm.z < startFeet.z - 15.0f );
		CHECK( ctrl.state().feetPositionCm.x < startFeet.x - 5.0f );
	}

	// 2f. Crouch under low ceiling overhang + blockedUncrouch + uncrouch once clear.
	{
		ctrl.reset( V3{ 30.0f, 1600.0f, 0.0f }, 0.0f, true );
		ch::CharacterMoveStepInput in{};
		in.intent.moveWorldXY = V2{ 1.0f, 0.0f };
		in.intent.moveMagnitude01 = 1.0f;
		in.intent.crouchHeld = true;
		for ( int i = 0; i < 95; ++i ) {
			(void)ctrl.step( world, in, kDt60 );
		}
		CHECK( ctrl.state().crouched );
		CHECK( ctrl.state().mode == ch::MovementMode::Crouched );
		CHECK( ctrl.state().feetPositionCm.x > 130.0f && ctrl.state().feetPositionCm.x < 270.0f );

		// Release crouch under the low ceiling (Z = 135 cm < 168 cm standing height) -> blocked!
		in.intent.crouchHeld = false;
		in.intent.moveWorldXY = V2{ 0.0f, 0.0f };
		in.intent.moveMagnitude01 = 0.0f;
		const auto& blockedSt = ctrl.step( world, in, kDt60 );
		CHECK( blockedSt.blockedUncrouch );
		CHECK( blockedSt.crouched );
		CHECK( blockedSt.mode == ch::MovementMode::Crouched );

		// Move past X = 300 overhang edge with crouch released -> automatically stands up!
		in.intent.moveWorldXY = V2{ 1.0f, 0.0f };
		in.intent.moveMagnitude01 = 1.0f;
		for ( int i = 0; i < 120; ++i ) {
			(void)ctrl.step( world, in, kDt60 );
		}
		CHECK( ctrl.state().feetPositionCm.x > 330.0f );
		CHECK( !ctrl.state().crouched );
		CHECK( ctrl.state().mode == ch::MovementMode::Grounded );
		CHECK_NEAR( ctrl.state().currentHalfHeightCm, body.standingHalfHeightCm, 1e-4f );
	}

	// 2g. Jump mechanics: Coyote time, Jump buffer, Apex hang-time, Variable jump cut.
	{
		// Coyote time: run off elevated deck at X = 100, wait 0.05s (< 0.12s), then press jump!
		ctrl.reset( V3{ 82.0f, -500.0f, 300.0f }, 0.0f, true );
		ch::CharacterMoveStepInput in{};
		in.intent.moveWorldXY = V2{ 1.0f, 0.0f };
		in.intent.moveMagnitude01 = 1.0f;
		bool leftDeck = false;
		int airTicks = 0;
		bool coyoteLaunched = false;
		for ( int i = 0; i < 60; ++i ) {
			in.intent.jumpPressed = false;
			in.intent.jumpHeld = false;
			if ( !ctrl.state().grounded ) {
				leftDeck = true;
				++airTicks;
				if ( airTicks == 3 ) {
					CHECK( ctrl.state().coyoteTimerSec > 0.0f );
					in.intent.jumpPressed = true;
					in.intent.jumpHeld = true;
				}
			}
			const auto& st = ctrl.step( world, in, kDt60 );
			if ( st.jumpLaunchedThisTick ) {
				coyoteLaunched = true;
				CHECK( st.velocityCmS.z > 400.0f );
				break;
			}
		}
		CHECK( leftDeck && coyoteLaunched );

		// Full-hold jump vs variable jump-cut + apex hang-time deceleration check.
		ctrl.reset( V3{ 0.0f, 0.0f, 0.0f }, 0.0f, true );
		float fullApexZ = 0.0f;
		float earlyDecel = 0.0f;
		float apexDecel = 0.0f;
		bool sawEarly = false;
		bool sawApex = false;
		for ( int i = 0; i < 80; ++i ) {
			ch::CharacterMoveStepInput jin{};
			jin.intent.jumpPressed = ( i == 0 );
			jin.intent.jumpHeld = true;
			const float prevVz = ctrl.state().velocityCmS.z;
			const auto& st = ctrl.step( world, jin, kDt60 );
			fullApexZ = std::max( fullApexZ, st.feetPositionCm.z );
			if ( i >= 3 && prevVz > 250.0f && !sawEarly ) {
				earlyDecel = ( prevVz - st.velocityCmS.z ) / kDt60;
				sawEarly = true;
			}
			if ( i >= 10 && std::fabs( prevVz ) < 60.0f && !sawApex ) {
				apexDecel = ( prevVz - st.velocityCmS.z ) / kDt60;
				sawApex = true;
			}
		}
		CHECK( sawEarly && sawApex );
		CHECK( apexDecel < earlyDecel * 0.80f ); // Apex gravity scale 0.68x active!

		// Variable jump cut (release jumpHeld after 5 ticks -> strictly lower apex).
		ctrl.reset( V3{ 0.0f, 0.0f, 0.0f }, 0.0f, true );
		float cutApexZ = 0.0f;
		for ( int i = 0; i < 80; ++i ) {
			ch::CharacterMoveStepInput jin{};
			jin.intent.jumpPressed = ( i == 0 );
			jin.intent.jumpHeld = ( i < 5 );
			const auto& st = ctrl.step( world, jin, kDt60 );
			cutApexZ = std::max( cutApexZ, st.feetPositionCm.z );
		}
		CHECK( fullApexZ > 95.0f );
		CHECK( cutApexZ < fullApexZ - 20.0f );

		// Jump buffer: drop from Z = 100, press jump 0.07s before touchdown -> auto-launches on landing!
		ctrl.reset( V3{ 0.0f, 0.0f, 100.0f }, 0.0f, false );
		bool pressedMidAir = false;
		bool bufferedLaunched = false;
		for ( int i = 0; i < 80; ++i ) {
			ch::CharacterMoveStepInput bin{};
			if ( !pressedMidAir && !ctrl.state().grounded && ctrl.state().feetPositionCm.z < 28.0f &&
				 ctrl.state().velocityCmS.z < -200.0f ) {
				bin.intent.jumpPressed = true;
				bin.intent.jumpHeld = true;
				pressedMidAir = true;
			}
			const auto& st = ctrl.step( world, bin, kDt60 );
			if ( pressedMidAir && st.jumpLaunchedThisTick ) {
				bufferedLaunched = true;
				break;
			}
		}
		CHECK( pressedMidAir && bufferedLaunched );
	}

	// 2h. All 4 Dodge Kinds (Roll, SidestepLeft, SidestepRight, Backstep).
	{
		auto runDodge = [&]( ch::DodgeKind kind ) -> V3 {
			ctrl.reset( V3{ 0.0f, 0.0f, 0.0f }, 0.0f, true );
			ch::CharacterMoveStepInput din{};
			din.intent.dodgePressed = true;
			din.intent.explicitDodgeKind = kind;
			const auto& st0 = ctrl.step( world, din, kDt60 );
			CHECK( st0.mode == ch::MovementMode::Dodging );
			CHECK( st0.activeDodge == kind );
			CHECK( st0.mechanicalPowerDemandW > 100.0f );
			din.intent.dodgePressed = false;
			din.intent.explicitDodgeKind = ch::DodgeKind::None;
			for ( int i = 0; i < 50; ++i ) {
				(void)ctrl.step( world, din, kDt60 );
			}
			CHECK( ctrl.state().mode == ch::MovementMode::Grounded );
			return ctrl.state().feetPositionCm;
		};
		const V3 pRoll = runDodge( ch::DodgeKind::Roll );
		const V3 pLeft = runDodge( ch::DodgeKind::SidestepLeft );
		const V3 pRight = runDodge( ch::DodgeKind::SidestepRight );
		const V3 pBack = runDodge( ch::DodgeKind::Backstep );
		CHECK_NEAR( pRoll.x, body.rollDistanceCm, 12.0f );
		CHECK_NEAR( pLeft.y, body.sidestepDistanceCm, 10.0f );
		CHECK_NEAR( pRight.y, -body.sidestepDistanceCm, 10.0f );
		CHECK_NEAR( pBack.x, -body.backstepDistanceCm, 10.0f );
	}

	// 2i. Moving platform rider carry (translation + yaw rotation around pivot).
	{
		ctrl.reset( V3{ 50.0f, -1000.0f, 20.0f }, 0.0f, true );
		ch::CharacterMoveStepInput in{};
		(void)ctrl.step( world, in, kDt60 ); // Establish supportColliderId == 9001
		CHECK( ctrl.state().supportColliderId == 9001u );

		in.platform.colliderId = 9001u;
		in.platform.active = true;
		in.platform.linearDeltaCm = V3{ 4.0f, 2.0f, 0.0f };
		in.platform.yawDeltaRad = 0.04f;
		in.platform.pivotWorldCm = V3{ 0.0f, -1000.0f, 20.0f };
		const V3 startPos = ctrl.state().feetPositionCm;
		for ( int i = 0; i < 10; ++i ) {
			(void)ctrl.step( world, in, kDt60 );
			in.platform.pivotWorldCm += in.platform.linearDeltaCm;
		}
		CHECK( ctrl.state().feetPositionCm.x > startPos.x + 25.0f );
		CHECK( ctrl.state().feetPositionCm.y > startPos.y + 25.0f );
		CHECK_NEAR( ctrl.state().yawRad, 0.40f, 0.02f );
	}

	std::printf( "[PASS 2] Core CharacterMovementController (gaits, stairs, 25/68 deg slopes, overhang, "
				 "coyote/buffer/apex/cut jump, 4 dodges, moving platform, SI watts)\n" );
}

// ============================================================================
// TEST 3: TraversalDetector & MultiAnchorMotionWarper Contact Pinning
// ============================================================================

void test3TraversalDetectorAndWarp( const ch::TraversalDetectorConfig& travCfg,
									const ch::CharacterMovementControllerConfig& moveCfg,
									TestSummaryMetrics& metrics ) {
	phys::SceneQueryWorld world{};
	// Ground plane Z in [-50, 0]
	world.addBox( 1u, V3{ 400.0f, 400.0f, -25.0f }, rigid::identity, V3{ 2000.0f, 2500.0f, 25.0f } );

	// 1. 88 cm waist-high vault wall (55 cm thick: X in [100, 155], Y in [-120, 120], Z in [0, 88])
	world.addBox( 100u, V3{ 127.5f, 0.0f, 44.0f }, rigid::identity, V3{ 27.5f, 120.0f, 44.0f } );

	// 2. 110 cm tall vault wall (55 cm thick: X in [100, 155], Y in [280, 520], Z in [0, 110])
	world.addBox( 101u, V3{ 127.5f, 400.0f, 55.0f }, rigid::identity, V3{ 27.5f, 120.0f, 55.0f } );

	// 3. 210 cm braced ledge wall (X in [100, 260], Y in [680, 920], Z in [0, 210])
	world.addBox( 102u, V3{ 180.0f, 800.0f, 105.0f }, rigid::identity, V3{ 80.0f, 120.0f, 105.0f } );

	// 4. 210 cm free-hang overhang slab (X in [100, 260], Y in [1080, 1320], Z in [165, 210] — open air below!)
	world.addBox( 103u, V3{ 180.0f, 1200.0f, 187.5f }, rigid::identity, V3{ 80.0f, 120.0f, 22.5f } );

	// 5. Top landing deck for ladder at Y = -400 (X in [100, 280], Z in [280, 300])
	world.addBox( 104u, V3{ 190.0f, -400.0f, 290.0f }, rigid::identity, V3{ 90.0f, 120.0f, 10.0f } );

	world.rebuildSpatialIndex();

	ch::TraversalDetector detector( travCfg );
	const ch::CharacterBodySpec body{};

	// Register ladder at X = 100, Y = -400, Z in [0, 300], outward faceNormal = (-1, 0, 0)
	ch::LadderDescriptor ladder{};
	ladder.ladderId = 7001u;
	ladder.bottomCenterCm = V3{ 100.0f, -400.0f, 0.0f };
	ladder.topCenterCm = V3{ 100.0f, -400.0f, 300.0f };
	ladder.faceNormal = V3{ -1.0f, 0.0f, 0.0f };
	ladder.widthCm = 46.0f;
	ladder.rungSpacingCm = 30.0f;
	ladder.standOffsetCm = 34.0f;
	CHECK( detector.registerLadder( ladder ) );

	// 3a. 88 cm waist-high wall: stowed BothFree -> LeftHand preference; LeftOccupied -> RightHand.
	ch::TraversalOpportunity vault88{};
	{
		ch::TraversalQueryContext q{};
		q.feetPositionCm = V3{ 20.0f, 0.0f, 0.0f };
		q.velocityCmS = V3{ 240.0f, 0.0f, 0.0f };
		q.forwardDirXY = V2{ 1.0f, 0.0f };
		q.yawRad = 0.0f;
		q.handAvailability = ch::HandAvailability::BothFree;
		const auto resFree = detector.detect( world, body, q );
		CHECK( resFree.found );
		CHECK( resFree.vaultCandidate.kind == ch::TraversalOpportunityKind::Vault );
		CHECK( resFree.vaultCandidate.vaultHand == ch::VaultHandedness::LeftHand );
		CHECK_NEAR( resFree.vaultCandidate.obstacleHeightCm, 88.0f, 1.0f );
		CHECK_NEAR( resFree.vaultCandidate.obstacleDepthCm, 55.0f, 1.5f );
		vault88 = resFree.vaultCandidate;

		q.handAvailability = ch::HandAvailability::LeftOccupied;
		const auto resLeftOcc = detector.detect( world, body, q );
		CHECK( resLeftOcc.vaultCandidate.kind == ch::TraversalOpportunityKind::Vault );
		CHECK( resLeftOcc.vaultCandidate.vaultHand == ch::VaultHandedness::RightHand );
	}

	// 3b. 110 cm tall vault wall (55 cm thick): BothFree -> TwoHanded, LeftOccupied -> RightHand,
	//     RightOccupied -> LeftHand, far-edge bisection thickness accuracy!
	{
		ch::TraversalQueryContext q{};
		q.feetPositionCm = V3{ 20.0f, 400.0f, 0.0f };
		q.velocityCmS = V3{ 220.0f, 0.0f, 0.0f };
		q.forwardDirXY = V2{ 1.0f, 0.0f };
		q.yawRad = 0.0f;

		q.handAvailability = ch::HandAvailability::BothFree;
		const auto rBoth = detector.detect( world, body, q );
		CHECK( rBoth.vaultCandidate.kind == ch::TraversalOpportunityKind::Vault );
		CHECK( rBoth.vaultCandidate.vaultHand == ch::VaultHandedness::TwoHanded );
		CHECK_NEAR( rBoth.vaultCandidate.obstacleHeightCm, 110.0f, 1.0f );
		CHECK_NEAR( rBoth.vaultCandidate.obstacleDepthCm, 55.0f, 1.5f );
		metrics.vaultThicknessCm = rBoth.vaultCandidate.obstacleDepthCm;

		q.handAvailability = ch::HandAvailability::LeftOccupied;
		const auto rLeftOcc = detector.detect( world, body, q );
		CHECK( rLeftOcc.vaultCandidate.vaultHand == ch::VaultHandedness::RightHand );

		q.handAvailability = ch::HandAvailability::RightOccupied;
		const auto rRightOcc = detector.detect( world, body, q );
		CHECK( rRightOcc.vaultCandidate.vaultHand == ch::VaultHandedness::LeftHand );
	}

	// 3c. 210 cm braced ledge: LedgeCatch + HangStyle::Braced + shimmy probing + mantle pull-up.
	{
		ch::TraversalQueryContext q{};
		q.feetPositionCm = V3{ 35.0f, 800.0f, 0.0f };
		q.forwardDirXY = V2{ 1.0f, 0.0f };
		q.yawRad = 0.0f;
		const auto rLedge = detector.detect( world, body, q );
		CHECK( rLedge.ledgeCandidate.kind == ch::TraversalOpportunityKind::LedgeCatch );
		CHECK( rLedge.ledgeCandidate.hangStyle == ch::HangStyle::Braced );
		CHECK( rLedge.ledgeCandidate.canPullUp );
		CHECK( rLedge.ledgeCandidate.canShimmyLeft );
		CHECK( rLedge.ledgeCandidate.canShimmyRight );

		ch::TraversalOpportunity leftHop{};
		CHECK( detector.probeShimmyStep( world, body, rLedge.ledgeCandidate, -1.0f, 32.0f, ~0u, leftHop ) );
		CHECK( leftHop.edgePointCm.y > rLedge.ledgeCandidate.edgePointCm.y + 25.0f );

		ch::TraversalOpportunity rightHop{};
		CHECK( detector.probeShimmyStep( world, body, rLedge.ledgeCandidate, +1.0f, 32.0f, ~0u, rightHop ) );
		CHECK( rightHop.edgePointCm.y < rLedge.ledgeCandidate.edgePointCm.y - 25.0f );

		// Shimmy all the way past the left wall edge (Y = 920) -> probe cleanly stops!
		ch::TraversalOpportunity edgeProbe = leftHop;
		bool stoppedAtEnd = false;
		for ( int s = 0; s < 6; ++s ) {
			ch::TraversalOpportunity nextHop{};
			if ( !detector.probeShimmyStep( world, body, edgeProbe, -1.0f, 32.0f, ~0u, nextHop ) ) {
				stoppedAtEnd = true;
				break;
			}
			edgeProbe = nextHop;
		}
		CHECK( stoppedAtEnd );

		// Feed LedgeCatch into CharacterMovementController: Hanging -> jumpPressed -> Mantling -> top deck!
		ch::CharacterMovementController ctrl( moveCfg, body );
		ctrl.reset( V3{ 35.0f, 800.0f, 0.0f }, 0.0f, true );
		CHECK( ctrl.beginTraversal( rLedge.ledgeCandidate ) );
		CHECK( ctrl.state().mode == ch::MovementMode::Hanging );
		CHECK( ctrl.state().hangStyle == ch::HangStyle::Braced );

		ch::CharacterMoveStepInput pullIn{};
		pullIn.intent.jumpPressed = true;
		const auto& stStartMantle = ctrl.step( world, pullIn, kDt60 );
		CHECK( stStartMantle.mode == ch::MovementMode::Mantling );
		pullIn.intent.jumpPressed = false;
		for ( int i = 0; i < 60; ++i ) {
			(void)ctrl.step( world, pullIn, kDt60 );
		}
		CHECK( ctrl.state().mode == ch::MovementMode::Grounded );
		CHECK_NEAR( ctrl.state().feetPositionCm.z, 210.0f, 3.0f );
	}

	// 3d. 210 cm free-hang overhang -> HangStyle::Free.
	{
		ch::TraversalQueryContext q{};
		q.feetPositionCm = V3{ 35.0f, 1200.0f, 0.0f };
		q.forwardDirXY = V2{ 1.0f, 0.0f };
		q.yawRad = 0.0f;
		const auto rFree = detector.detect( world, body, q );
		CHECK( rFree.ledgeCandidate.kind == ch::TraversalOpportunityKind::LedgeCatch );
		CHECK( rFree.ledgeCandidate.hangStyle == ch::HangStyle::Free );
	}

	// 3e. Registered Ladder: bottom detection, mount, climb rungs, top dismount onto Z = 300 deck.
	{
		ch::TraversalQueryContext q{};
		q.feetPositionCm = V3{ 45.0f, -400.0f, 0.0f };
		q.forwardDirXY = V2{ 1.0f, 0.0f };
		q.yawRad = 0.0f;
		const auto rLad = detector.detect( world, body, q );
		CHECK( rLad.ladderCandidate.kind == ch::TraversalOpportunityKind::LadderMountBottom );
		CHECK( rLad.ladderCandidate.surfaceId == 7001u );

		ch::CharacterMovementController ctrl( moveCfg, body );
		ctrl.reset( V3{ 45.0f, -400.0f, 0.0f }, 0.0f, true );
		const ch::LadderDescriptor* foundLad = detector.findLadderById( rLad.ladderCandidate.surfaceId );
		CHECK( foundLad != nullptr );
		CHECK( ctrl.beginTraversal( rLad.ladderCandidate, foundLad ) );
		CHECK( ctrl.state().mode == ch::MovementMode::Climbing );

		ch::CharacterMoveStepInput climbIn{};
		climbIn.intent.climbVerticalAxis = 1.0f;
		uint32_t maxRungSeen = 0u;
		for ( int i = 0; i < 180; ++i ) {
			const auto& st = ctrl.step( world, climbIn, kDt60 );
			maxRungSeen = std::max( maxRungSeen, st.activeTraversal.ladderRungIndex );
			if ( st.mode == ch::MovementMode::Grounded ) {
				break;
			}
		}
		CHECK( maxRungSeen >= 5u );
		CHECK( ctrl.state().mode == ch::MovementMode::Grounded );
		CHECK_NEAR( ctrl.state().feetPositionCm.z, 300.0f, 3.0f );
	}

	// 3f. Emit WarpAnchorSpecs from detected 88 cm vault -> MultiAnchorMotionWarper (< 0.5 mm palm pin!).
	{
		const TestHumanoidRig hr = makeTestHumanoidRig();
		const anim::AnimationClipData vaultClip = makeTestVaultClip( hr.skel );
		std::array<animf::WarpAnchorSpec, 6> anchors{};
		const uint32_t anchorCount = detector.buildWarpAnchors( vault88, hr.rigMap, anchors );
		CHECK( anchorCount == 4u );
		for ( uint32_t i = 1u; i < anchorCount; ++i ) {
			CHECK( anchors[i].normalizedTime > anchors[i - 1u].normalizedTime );
		}
		CHECK( anchors[0].kind == animf::WarpAnchorKind::ApproachFoot );
		CHECK( anchors[1].kind == animf::WarpAnchorKind::VaultHandContact );
		CHECK( anchors[1].pinEffectorIK );
		CHECK( anchors[2].kind == animf::WarpAnchorKind::ClearanceApex );
		CHECK( anchors[3].kind == animf::WarpAnchorKind::LandingFoot );

		animf::MultiAnchorMotionWarper warper{};
		anim::PoseBuffer scratch{};
		anim::PoseBuffer evalPose{};
		scratch.resize( hr.skel.boneCount() );
		evalPose.resize( hr.skel.boneCount() );

		anim::Transform startXform{};
		startXform.pos = vault88.approachPosCm;
		startXform.rot = anim::quatFromAxisAngle( V3{ 0.0f, 0.0f, 1.0f }, vault88.targetYawRad );

		auto prep = warper.preparePlan( &hr.skel, &vaultClip, startXform,
										std::span<const animf::WarpAnchorSpec>( anchors.data(), anchorCount ),
										scratch, 0u, 3u, 6u );
		CHECK( bool( prep ) );
		if ( prep ) {
			const auto contactRes = warper.evaluate( anchors[1].normalizedTime, evalPose );
			CHECK( contactRes.contactIkWeight > 0.99f );
			metrics.vaultHandErrMm = contactRes.contactResidualErrorCm * 10.0f;
			CHECK( metrics.vaultHandErrMm < 0.5f );

			const auto apexRes = warper.evaluate( anchors[2].normalizedTime, evalPose );
			CHECK( apexRes.lowestBodyWorldZCm > 88.0f );
		}
	}

	std::printf( "[PASS 3] TraversalDetector & MultiAnchorMotionWarper (bisected thickness=%.2f cm, "
				 "hand IK err=%.4f mm, ledges/shimmy/ladder verified)\n",
				 metrics.vaultThicknessCm, metrics.vaultHandErrMm );
}

// ============================================================================
// TEST 4: Orthogonal Momentum-Flow <-> Mastery-Timing ParkourAgencyProfile
// ============================================================================

void test4ParkourAgencyAndTimingGrades( const ch::KineticParkourAndFlowConfig& kinCfg,
										const ch::TraversalDetectorConfig& travCfg ) {
	// Build a wall-run + chained vault arena.
	phys::SceneQueryWorld world{};
	world.addBox( 1u, V3{ 600.0f, 0.0f, -25.0f }, rigid::identity, V3{ 1600.0f, 1200.0f, 25.0f } );
	// Right wall at Y = -55 (inner face at Y = -55, normal +Y)
	world.addBox( 401u, V3{ 500.0f, -65.0f, 200.0f }, rigid::identity, V3{ 600.0f, 10.0f, 200.0f } );
	// Opposite left wall at Y = +135 (inner face at Y = +135, normal -Y)
	world.addBox( 402u, V3{ 600.0f, 145.0f, 200.0f }, rigid::identity, V3{ 600.0f, 10.0f, 200.0f } );
	// Vaultable hurdle ahead at X = 560, Y in [-20, 120], Z in [0, 88]
	world.addBox( 403u, V3{ 585.0f, 50.0f, 44.0f }, rigid::identity, V3{ 25.0f, 70.0f, 44.0f } );
	world.rebuildSpatialIndex();

	ch::TraversalDetector detector( travCfg );

	const ch::ParkourAgencyProfile flowProf = ch::ParkourAgencyProfile::momentumFlow();
	const ch::ParkourAgencyProfile hybridProf = ch::ParkourAgencyProfile::balancedHybrid();
	const ch::ParkourAgencyProfile masteryProf = ch::ParkourAgencyProfile::masteryPrecision();

	// 4a. Direct timing policy & reward curves across all 3 agency profiles.
	{
		// AutoFlow accepts flowHeld without explicit press as Assisted.
		const auto rAuto = flowProf.evaluateTiming( flowProf.wallRunPolicy, 0.25f, false, true );
		CHECK( rAuto.accepted && rAuto.grade == ch::ParkourTimingGrade::Assisted );

		// BalancedHybrid requires explicit input for wallRun (BufferedIntent) and tight window for wallKick.
		const auto rHybNoPress = hybridProf.evaluateTiming( hybridProf.wallRunPolicy, 0.01f, false, true );
		CHECK( !rHybNoPress.accepted );
		const auto rHybLateKick = hybridProf.evaluateTiming( hybridProf.wallKickPolicy, 0.35f, true, true );
		CHECK( !rHybLateKick.accepted );

		// MasteryPrecision differentiates PerfectMastery > Clean > Standard > Rejected Late.
		const auto rPerf = masteryProf.evaluateTiming( masteryProf.skillRollPolicy, 0.02f, true, false );
		const auto rClean = masteryProf.evaluateTiming( masteryProf.skillRollPolicy, 0.10f, true, false );
		const auto rStd = masteryProf.evaluateTiming( masteryProf.skillRollPolicy, 0.18f, true, false );
		const auto rLate = masteryProf.evaluateTiming( masteryProf.skillRollPolicy, 0.30f, true, false );
		CHECK( rPerf.accepted && rPerf.grade == ch::ParkourTimingGrade::PerfectMastery );
		CHECK( rClean.accepted && rClean.grade == ch::ParkourTimingGrade::Clean );
		CHECK( rStd.accepted && rStd.grade == ch::ParkourTimingGrade::Standard );
		CHECK( !rLate.accepted && rLate.grade == ch::ParkourTimingGrade::None );
		CHECK( rPerf.speedBoostFactor > rClean.speedBoostFactor );
		CHECK( rClean.speedBoostFactor > rStd.speedBoostFactor );
		CHECK( rPerf.metabolicScale < rClean.metabolicScale );
		CHECK( rClean.metabolicScale < rStd.metabolicScale );
	}

	// 4b. Identical live parkour sequence (wall-run -> wall-kick -> timed skill-roll landing)
	//     run across momentumFlow, balancedHybrid, and masteryPrecision!
	struct SeqOutcome {
		bool enteredWallRun = false;
		ch::ParkourTimingGrade wallRunGrade = ch::ParkourTimingGrade::None;
		bool wallKicked = false;
		float postKickSpeedCmS = 0.0f;
		bool skillRolled = false;
		ch::ParkourTimingGrade rollGrade = ch::ParkourTimingGrade::None;
		float impactMitigation01 = 0.0f;
		float postRollSpeedCmS = 0.0f;
		float handoffBlendSec = 1.0f;
		bool lookaheadQueuedNext = false;
		bool rigContactsPopulated = false;
	};

	auto runSequence = [&]( ch::ParkourAgencyProfile agency, bool pressJumpForWallRun,
							float timingErrSec ) -> SeqOutcome {
		SeqOutcome res{};
		ch::CharacterArchetypeProfile arch = ch::CharacterArchetypeProfile::kineticParkourRunner();
		arch.agency = agency;
		ch::KineticFlowEngine kin( kinCfg );
		kin.reset( V3{ 80.0f, -18.0f, 120.0f }, V3{ 420.0f, 0.0f, 40.0f }, 0.0f );

		ch::ExtendedKineticInput in{};
		in.baseMovement.feetPositionCm = V3{ 80.0f, -18.0f, 120.0f };
		in.baseMovement.velocityCmS = V3{ 420.0f, 0.0f, 40.0f };
		in.baseMovement.yawRad = 0.0f;
		in.baseMovement.grounded = false;
		in.baseMovement.mode = ch::MovementMode::Airborne;
		in.syncFromBaseMovement = true;
		in.parkourFlowHeld = true;
		in.intent.jumpPressed = pressJumpForWallRun;
		in.intent.sprintHeld = true;
		in.actionTimingErrorSec = timingErrSec;

		// Step 1: Enter wall-run on right wall
		const auto& st1 = kin.step( world, arch, in, kDt60, &detector );
		res.enteredWallRun = ( st1.mode == ch::ExtendedMovementMode::WallRunningRight );
		res.wallRunGrade = st1.lastTimingGrade;
		if ( !res.enteredWallRun ) {
			return res;
		}

		// Step 2: Advance along wall-run; verify ParkourRigContacts + lookahead handoff contract!
		in.syncFromBaseMovement = false;
		in.intent.jumpPressed = false;
		for ( int i = 0; i < 4; ++i ) {
			const auto& stRun = kin.step( world, arch, in, kDt60, &detector );
			if ( ( stRun.rigContacts.leftFootActive || stRun.rigContacts.rightFootActive ) &&
				 stRun.rigContacts.rightHandActive && stRun.rigContacts.legPowerW > 50.0f &&
				 std::fabs( stRun.rigContacts.spineBankRad ) > 0.1f ) {
				res.rigContactsPopulated = true;
			}
			if ( stRun.handoff.hasNextChainedMove ) {
				res.lookaheadQueuedNext = true;
			}
		}

		// Step 3: Execute Wall-Kick with specified timing error
		in.intent.jumpPressed = true;
		in.actionTimingErrorSec = timingErrSec;
		const auto& stKick = kin.step( world, arch, in, kDt60, &detector );
		res.wallKicked = stKick.wallKickTriggeredThisTick;
		res.postKickSpeedCmS = horizSpeed( stKick.velocityCmS );
		if ( stKick.handoff.hasNextChainedMove ) {
			res.lookaheadQueuedNext = true;
		}

		// Step 4: Hard landing -> Skill-Roll with specified timing error
		ch::ExtendedKineticInput rollIn{};
		rollIn.baseMovement.feetPositionCm = V3{ 380.0f, 50.0f, 0.0f };
		rollIn.baseMovement.velocityCmS = V3{ 380.0f, 0.0f, 0.0f };
		rollIn.baseMovement.yawRad = 0.0f;
		rollIn.baseMovement.grounded = true;
		rollIn.baseMovement.landedThisTick = true;
		rollIn.baseMovement.landingImpactSpeedCmS = 680.0f;
		rollIn.syncFromBaseMovement = true;
		rollIn.skillRollPressed = true;
		rollIn.parkourFlowHeld = true;
		rollIn.actionTimingErrorSec = timingErrSec;
		rollIn.intent.moveWorldXY = V2{ 1.0f, 0.0f };
		const auto& stRoll = kin.step( world, arch, rollIn, kDt60, &detector );
		res.skillRolled = stRoll.skillRollActive;
		res.rollGrade = stRoll.lastTimingGrade;
		res.impactMitigation01 = stRoll.landingImpactMitigation01;
		res.postRollSpeedCmS = horizSpeed( stRoll.velocityCmS );
		res.handoffBlendSec = stRoll.handoff.handoffBlendSec;
		if ( stRoll.handoff.hasNextChainedMove ) {
			res.lookaheadQueuedNext = true;
		}
		return res;
	};

	// MomentumFlow: auto-chains wall-run WITHOUT pressing jump, tolerates late 0.26s wall-kick & skill-roll!
	const SeqOutcome outFlow = runSequence( flowProf, /*pressJumpForWallRun=*/false, 0.26f );
	CHECK( outFlow.enteredWallRun );
	CHECK( outFlow.wallRunGrade == ch::ParkourTimingGrade::Assisted );
	CHECK( outFlow.wallKicked );
	CHECK( outFlow.skillRolled );
	CHECK( outFlow.rollGrade == ch::ParkourTimingGrade::Standard );
	CHECK( outFlow.rigContactsPopulated );

	// BalancedHybrid: refuses hands-off wall-run auto-entry, accepts explicit jump press.
	const SeqOutcome outHybNoPress = runSequence( hybridProf, false, 0.02f );
	CHECK( !outHybNoPress.enteredWallRun );
	const SeqOutcome outHybPress = runSequence( hybridProf, true, 0.04f );
	CHECK( outHybPress.enteredWallRun && outHybPress.wallKicked && outHybPress.skillRolled );

	// MasteryPrecision: Perfect (0.02s) > Clean (0.10s) > Late rejected (0.30s)!
	const SeqOutcome outPerf = runSequence( masteryProf, true, 0.02f );
	const SeqOutcome outClean = runSequence( masteryProf, true, 0.10f );
	const SeqOutcome outLate = runSequence( masteryProf, true, 0.30f );
	CHECK( outPerf.enteredWallRun && outPerf.wallKicked && outPerf.skillRolled );
	CHECK( outPerf.rollGrade == ch::ParkourTimingGrade::PerfectMastery );
	CHECK( outClean.rollGrade == ch::ParkourTimingGrade::Clean );
	CHECK( !outLate.wallKicked );
	CHECK( !outLate.skillRolled );
	CHECK_NEAR( outPerf.impactMitigation01, 0.92f, 1e-4f );
	CHECK_NEAR( outClean.impactMitigation01, 0.80f, 1e-4f );
	CHECK_NEAR( outLate.impactMitigation01, 0.0f, 1e-4f );
	CHECK( outPerf.postKickSpeedCmS > outClean.postKickSpeedCmS );
	CHECK( outPerf.postRollSpeedCmS > outClean.postRollSpeedCmS );
	CHECK( outPerf.handoffBlendSec < outClean.handoffBlendSec );
	CHECK( outPerf.lookaheadQueuedNext );
	CHECK( outPerf.rigContactsPopulated );

	std::printf( "[PASS 4] ParkourAgencyProfile & ContinuousTraversalComposer (AutoFlow Assisted, "
				 "Perfect=%.0f cm/s mit=%.2f > Clean=%.0f cm/s mit=%.2f, lookahead + rig contacts)\n",
				 outPerf.postRollSpeedCmS, outPerf.impactMitigation01, outClean.postRollSpeedCmS,
				 outClean.impactMitigation01 );
}

// ============================================================================
// TEST 5: Extended Bleeding-Edge Movement Modes (All Reference Games)
// ============================================================================

void test5ExtendedMovementModes( const ch::KineticParkourAndFlowConfig& kinCfg,
								 const ch::CharacterMovementControllerConfig& moveCfg ) {
	// 5a. Prone + Crouch-Slide under Low Gap (Mirror's Edge / AC Shadows).
	{
		phys::SceneQueryWorld world{};
		world.addBox( 1u, V3{ 300.0f, 0.0f, -25.0f }, rigid::identity, V3{ 1000.0f, 500.0f, 25.0f } );
		// Low gap slab spanning X in [150, 330], bottom face at Z = 94 cm (blocks standing 172 & crouched 108!)
		world.addBox( 2u, V3{ 240.0f, 0.0f, 114.0f }, rigid::identity, V3{ 90.0f, 200.0f, 20.0f } );
		world.rebuildSpatialIndex();

		const ch::CharacterArchetypeProfile assassin = ch::CharacterArchetypeProfile::stealthAssassin();
		ch::KineticFlowEngine kin( kinCfg );

		// Prone entry -> crawl under low gap -> blocked rise under ceiling -> clear gap -> rise!
		kin.reset( V3{ 60.0f, 0.0f, 0.0f }, V3{}, 0.0f );
		ch::ExtendedKineticInput in{};
		in.baseMovement.feetPositionCm = V3{ 60.0f, 0.0f, 0.0f };
		in.baseMovement.grounded = true;
		in.syncFromBaseMovement = true;
		in.proneTogglePressed = true;
		(void)kin.step( world, assassin, in, kDt60 );
		CHECK( kin.state().mode == ch::ExtendedMovementMode::Prone );

		in.syncFromBaseMovement = false;
		in.proneTogglePressed = false;
		in.intent.moveWorldXY = V2{ 1.0f, 0.0f };
		in.intent.moveMagnitude01 = 1.0f;
		for ( int i = 0; i < 190; ++i ) {
			(void)kin.step( world, assassin, in, kDt60 );
			if ( kin.state().feetPositionCm.x >= 220.0f ) {
				break;
			}
		}
		CHECK( kin.state().feetPositionCm.x >= 200.0f && kin.state().feetPositionCm.x <= 310.0f );

		// Attempt to rise under low ceiling -> blocked!
		in.proneTogglePressed = true;
		(void)kin.step( world, assassin, in, kDt60 );
		CHECK( kin.state().mode == ch::ExtendedMovementMode::Prone );
		CHECK( kin.state().ceilingBlockedRise );

		// Crawl out past X = 370 and rise cleanly!
		in.proneTogglePressed = false;
		for ( int i = 0; i < 240; ++i ) {
			(void)kin.step( world, assassin, in, kDt60 );
			if ( kin.state().feetPositionCm.x > 370.0f ) {
				break;
			}
		}
		CHECK( kin.state().feetPositionCm.x > 360.0f );
		in.proneTogglePressed = true;
		(void)kin.step( world, assassin, in, kDt60 );
		CHECK( kin.state().mode == ch::ExtendedMovementMode::None );
		CHECK( !kin.state().ceilingBlockedRise );

		// Crouch-Slide into low gap: hold under gap even after releasing slide, stand once clear!
		kin.reset( V3{ 70.0f, 0.0f, 0.0f }, V3{ 460.0f, 0.0f, 0.0f }, 0.0f );
		ch::ExtendedKineticInput sIn{};
		sIn.baseMovement.feetPositionCm = V3{ 70.0f, 0.0f, 0.0f };
		sIn.baseMovement.velocityCmS = V3{ 460.0f, 0.0f, 0.0f };
		sIn.baseMovement.grounded = true;
		sIn.syncFromBaseMovement = true;
		sIn.slideOrProneHeld = true;
		sIn.intent.moveWorldXY = V2{ 1.0f, 0.0f };
		(void)kin.step( world, assassin, sIn, kDt60 );
		CHECK( kin.state().mode == ch::ExtendedMovementMode::Sliding );
		CHECK( horizSpeed( kin.state().velocityCmS ) > 460.0f );

		sIn.syncFromBaseMovement = false;
		bool heldLowUnderGap = false;
		bool exitedAfterGap = false;
		for ( int i = 0; i < 180; ++i ) {
			// Release slide hold once under the ceiling; solver MUST keep low clearance until past X=330!
			if ( kin.state().feetPositionCm.x > 165.0f ) {
				sIn.slideOrProneHeld = false;
			}
			const auto& st = kin.step( world, assassin, sIn, kDt60 );
			if ( st.feetPositionCm.x > 170.0f && st.feetPositionCm.x < 310.0f && st.ceilingBlockedRise &&
				 ( st.mode == ch::ExtendedMovementMode::Sliding ||
				   st.mode == ch::ExtendedMovementMode::Prone ) ) {
				heldLowUnderGap = true;
			}
			if ( st.feetPositionCm.x > 350.0f && st.mode == ch::ExtendedMovementMode::None ) {
				exitedAfterGap = true;
				break;
			}
		}
		CHECK( heldLowUnderGap );
		CHECK( exitedAfterGap );
	}

	// 5b. Wall-Run Left/Right + Chained Wall-Kick + Quick-Turn 180 + Air-Dash (Mirror's Edge / Ghostrunner 2).
	{
		phys::SceneQueryWorld world{};
		world.addBox( 1u, V3{ 700.0f, 0.0f, -25.0f }, rigid::identity, V3{ 1600.0f, 800.0f, 25.0f } );
		world.addBox( 5001u, V3{ 700.0f, -65.0f, 200.0f }, rigid::identity, V3{ 700.0f, 10.0f, 200.0f } );
		world.addBox( 5002u, V3{ 700.0f, 125.0f, 200.0f }, rigid::identity, V3{ 700.0f, 10.0f, 200.0f } );
		world.rebuildSpatialIndex();

		const ch::CharacterArchetypeProfile runner = ch::CharacterArchetypeProfile::kineticParkourRunner();
		ch::KineticFlowEngine kin( kinCfg );
		kin.reset( V3{ 80.0f, -18.0f, 130.0f }, V3{ 460.0f, 0.0f, 50.0f }, 0.0f );

		ch::ExtendedKineticInput in{};
		in.baseMovement.feetPositionCm = V3{ 80.0f, -18.0f, 130.0f };
		in.baseMovement.velocityCmS = V3{ 460.0f, 0.0f, 50.0f };
		in.baseMovement.grounded = false;
		in.baseMovement.mode = ch::MovementMode::Airborne;
		in.syncFromBaseMovement = true;
		in.parkourFlowHeld = true;
		in.intent.sprintHeld = true;

		// Attach to right wall (5001)
		(void)kin.step( world, runner, in, kDt60 );
		CHECK( kin.state().mode == ch::ExtendedMovementMode::WallRunningRight );
		in.syncFromBaseMovement = false;
		(void)kin.step( world, runner, in, kDt60 );
		(void)kin.step( world, runner, in, kDt60 );

		// Kick off right wall toward left wall (5002)
		in.intent.jumpPressed = true;
		in.actionTimingErrorSec = 0.01f;
		(void)kin.step( world, runner, in, kDt60 );
		CHECK( kin.state().wallKickTriggeredThisTick );
		CHECK( kin.state().wallKickChainCount == 1u );
		CHECK( kin.state().velocityCmS.y > 250.0f );

		// Ballistic flight across corridor until attaching to left wall (5002)
		in.intent.jumpPressed = false;
		in.baseMovement.feetPositionCm = kin.state().feetPositionCm;
		in.baseMovement.velocityCmS = kin.state().velocityCmS;
		in.baseMovement.yawRad = kin.state().yawRad;
		bool attachedLeftWall = false;
		for ( int i = 0; i < 40; ++i ) {
			in.baseMovement.feetPositionCm += in.baseMovement.velocityCmS * kDt60;
			in.baseMovement.velocityCmS.z -= 981.0f * kDt60;
			in.syncFromBaseMovement = true;
			const auto& st = kin.step( world, runner, in, kDt60 );
			if ( st.mode == ch::ExtendedMovementMode::WallRunningLeft ) {
				attachedLeftWall = true;
				break;
			}
		}
		CHECK( attachedLeftWall );
		CHECK( kin.state().wallColliderId == 5002u );

		// Chain second wall-kick off left wall!
		in.syncFromBaseMovement = false;
		(void)kin.step( world, runner, in, kDt60 );
		in.intent.jumpPressed = true;
		(void)kin.step( world, runner, in, kDt60 );
		CHECK( kin.state().wallKickTriggeredThisTick );
		CHECK( kin.state().wallKickChainCount == 2u );

		// Quick-Turn 180
		kin.reset( V3{ 0.0f, 0.0f, 0.0f }, V3{ 300.0f, 0.0f, 0.0f }, 0.0f );
		ch::ExtendedKineticInput qtIn{};
		qtIn.baseMovement.feetPositionCm = V3{ 0.0f, 0.0f, 0.0f };
		qtIn.baseMovement.velocityCmS = V3{ 300.0f, 0.0f, 0.0f };
		qtIn.baseMovement.grounded = true;
		qtIn.syncFromBaseMovement = true;
		qtIn.quickTurn180Pressed = true;
		(void)kin.step( world, runner, qtIn, kDt60 );
		CHECK( kin.state().quickTurn180Active );
		qtIn.syncFromBaseMovement = false;
		qtIn.quickTurn180Pressed = false;
		for ( int i = 0; i < 14; ++i ) {
			(void)kin.step( world, runner, qtIn, kDt60 );
		}
		CHECK( !kin.state().quickTurn180Active );
		CHECK_NEAR( std::fabs( wrapAnglePi( kin.state().yawRad - kPi ) ), 0.0f, 0.05f );

		// Air-Dash (single charge, rejects second mid-air press, refills on landing)
		kin.reset( V3{ 0.0f, 0.0f, 200.0f }, V3{ 200.0f, 0.0f, -20.0f }, 0.0f );
		ch::ExtendedKineticInput adIn{};
		adIn.baseMovement.feetPositionCm = V3{ 0.0f, 0.0f, 200.0f };
		adIn.baseMovement.velocityCmS = V3{ 200.0f, 0.0f, -20.0f };
		adIn.baseMovement.grounded = false;
		adIn.syncFromBaseMovement = true;
		adIn.airDashPressed = true;
		adIn.intent.moveWorldXY = V2{ 1.0f, 0.0f };
		(void)kin.step( world, runner, adIn, kDt60 );
		CHECK( kin.state().airDashTriggeredThisTick );
		CHECK( kin.state().airDashChargesRemaining == 0u );
		CHECK_NEAR( horizSpeed( kin.state().velocityCmS ), kinCfg.airDashSpeedCmS, 10.0f );

		(void)kin.step( world, runner, adIn, kDt60 );
		CHECK( !kin.state().airDashTriggeredThisTick );

		adIn.baseMovement.grounded = true;
		adIn.airDashPressed = false;
		(void)kin.step( world, runner, adIn, kDt60 );
		CHECK( kin.state().airDashChargesRemaining == kinCfg.airDashMaxCharges );
	}

	// 5c. Grapple Swing / Zip + Zipline (AC Shadows / Sekiro / Arkham).
	{
		phys::SceneQueryWorld world{};
		world.addBox( 1u, V3{ 400.0f, 0.0f, -25.0f }, rigid::identity, V3{ 1600.0f, 800.0f, 25.0f } );
		world.rebuildSpatialIndex();

		const ch::CharacterArchetypeProfile assassin = ch::CharacterArchetypeProfile::stealthAssassin();
		ch::KineticFlowEngine kin( kinCfg );

		// Grapple Swing + release boost
		ch::GrappleAnchor swingAnchor{};
		swingAnchor.id = 6001u;
		swingAnchor.worldPosCm = V3{ 350.0f, 0.0f, 700.0f };
		swingAnchor.maxRangeCm = 1800.0f;
		swingAnchor.allowSwing = true;
		swingAnchor.allowZip = false;
		CHECK( kin.registerGrappleAnchor( swingAnchor ) );

		kin.reset( V3{ 100.0f, 0.0f, 400.0f }, V3{ 220.0f, 0.0f, 0.0f }, 0.0f );
		ch::ExtendedKineticInput gIn{};
		gIn.baseMovement.feetPositionCm = V3{ 100.0f, 0.0f, 400.0f };
		gIn.baseMovement.velocityCmS = V3{ 220.0f, 0.0f, 0.0f };
		gIn.baseMovement.grounded = false;
		gIn.syncFromBaseMovement = true;
		gIn.grapplePressed = true;
		gIn.grappleHeld = true;
		gIn.actionTimingErrorSec = 0.01f;
		(void)kin.step( world, assassin, gIn, kDt60 );
		CHECK( kin.state().mode == ch::ExtendedMovementMode::GrappleSwinging );

		gIn.syncFromBaseMovement = false;
		gIn.grapplePressed = false;
		gIn.intent.moveWorldXY = V2{ 1.0f, 0.0f };
		for ( int i = 0; i < 18; ++i ) {
			(void)kin.step( world, assassin, gIn, kDt60 );
		}
		CHECK( kin.state().feetPositionCm.x > 160.0f );
		gIn.intent.jumpPressed = true;
		gIn.grappleHeld = false;
		(void)kin.step( world, assassin, gIn, kDt60 );
		CHECK( kin.state().grappleReleaseBoostThisTick );
		CHECK( kin.state().mode == ch::ExtendedMovementMode::None );
		CHECK( kin.state().velocityCmS.z > 250.0f );

		// Grapple Zip to vantage perch
		kin.clearGrappleAnchors();
		ch::GrappleAnchor zipAnchor{};
		zipAnchor.id = 6002u;
		zipAnchor.worldPosCm = V3{ 600.0f, 0.0f, 500.0f };
		zipAnchor.maxRangeCm = 1800.0f;
		zipAnchor.allowSwing = false;
		zipAnchor.allowZip = true;
		zipAnchor.isVantagePerch = true;
		CHECK( kin.registerGrappleAnchor( zipAnchor ) );

		kin.reset( V3{ 150.0f, 0.0f, 100.0f }, V3{}, 0.0f );
		ch::ExtendedKineticInput zIn{};
		zIn.baseMovement.feetPositionCm = V3{ 150.0f, 0.0f, 100.0f };
		zIn.baseMovement.grounded = false;
		zIn.syncFromBaseMovement = true;
		zIn.grapplePressed = true;
		zIn.grappleZipRequested = true;
		zIn.actionTimingErrorSec = 0.01f;
		(void)kin.step( world, assassin, zIn, kDt60 );
		CHECK( kin.state().mode == ch::ExtendedMovementMode::GrappleZipping );
		zIn.syncFromBaseMovement = false;
		zIn.grapplePressed = false;
		for ( int i = 0; i < 60; ++i ) {
			(void)kin.step( world, assassin, zIn, kDt60 );
			if ( kin.state().mode == ch::ExtendedMovementMode::None ) {
				break;
			}
		}
		CHECK( kin.state().mode == ch::ExtendedMovementMode::None );
		CHECK_NEAR( kin.state().feetPositionCm.x, 600.0f, 8.0f );
		CHECK_NEAR( kin.state().feetPositionCm.z, 506.0f, 8.0f );

		// Zipline downhill cable glide
		ch::ZiplineCable cable{};
		cable.id = 6003u;
		cable.startPosCm = V3{ 0.0f, 0.0f, 600.0f };
		cable.endPosCm = V3{ 800.0f, 0.0f, 420.0f };
		cable.entryRadiusCm = 140.0f;
		CHECK( kin.registerZipline( cable ) );

		kin.reset( V3{ 30.0f, 0.0f, 430.0f }, V3{ 320.0f, 0.0f, 0.0f }, 0.0f );
		ch::ExtendedKineticInput zipIn{};
		zipIn.baseMovement.feetPositionCm = V3{ 30.0f, 0.0f, 430.0f };
		zipIn.baseMovement.velocityCmS = V3{ 320.0f, 0.0f, 0.0f };
		zipIn.baseMovement.grounded = false;
		zipIn.syncFromBaseMovement = true;
		zipIn.ziplineInteractPressed = true;
		(void)kin.step( world, assassin, zipIn, kDt60 );
		CHECK( kin.state().mode == ch::ExtendedMovementMode::Ziplining );
		const float entryProgress = kin.state().ziplineProgress01;

		zipIn.syncFromBaseMovement = false;
		zipIn.ziplineInteractPressed = false;
		for ( int i = 0; i < 120; ++i ) {
			(void)kin.step( world, assassin, zipIn, kDt60 );
			if ( kin.state().mode == ch::ExtendedMovementMode::None ) {
				break;
			}
		}
		CHECK( kin.state().ziplineProgress01 > entryProgress + 0.8f );
		CHECK( kin.state().mode == ch::ExtendedMovementMode::None );
		CHECK( kin.state().feetPositionCm.x > 760.0f );
	}

	// 5d. Gliding (Arkham: dive builds airspeed, pull-up converts to swoop lift, bank turns yaw).
	{
		phys::SceneQueryWorld world{};
		world.addBox( 1u, V3{ 1000.0f, 0.0f, -25.0f }, rigid::identity, V3{ 4000.0f, 2000.0f, 25.0f } );
		world.rebuildSpatialIndex();

		const ch::CharacterArchetypeProfile brawler = ch::CharacterArchetypeProfile::predatorBrawler();
		ch::KineticFlowEngine kin( kinCfg );
		kin.reset( V3{ 0.0f, 0.0f, 950.0f }, V3{ 600.0f, 0.0f, -60.0f }, 0.0f );

		ch::ExtendedKineticInput gIn{};
		gIn.baseMovement.feetPositionCm = V3{ 0.0f, 0.0f, 950.0f };
		gIn.baseMovement.velocityCmS = V3{ 600.0f, 0.0f, -60.0f };
		gIn.baseMovement.grounded = false;
		gIn.syncFromBaseMovement = true;
		gIn.glideHeld = true;
		(void)kin.step( world, brawler, gIn, kDt60 );
		CHECK( kin.state().mode == ch::ExtendedMovementMode::Gliding );

		// Dive (+forward) -> builds airspeed well above cruise
		gIn.syncFromBaseMovement = false;
		gIn.intent.moveWorldXY = V2{ 1.0f, 0.0f };
		for ( int i = 0; i < 45; ++i ) {
			(void)kin.step( world, brawler, gIn, kDt60 );
		}
		const float diveAirspeed = kin.state().glideAirspeedCmS;
		const float diveVz = kin.state().velocityCmS.z;
		CHECK( diveAirspeed > kinCfg.glideCruiseSpeedCmS + 300.0f );
		CHECK( diveVz < -300.0f );

		// Pull up (-forward) -> converts excess airspeed into positive swoop lift!
		gIn.intent.moveWorldXY = V2{ -1.0f, 0.0f };
		(void)kin.step( world, brawler, gIn, kDt60 );
		CHECK( kin.state().velocityCmS.z > 0.0f );

		// Bank right (0, -1) -> non-zero bank angle and yaw turn
		gIn.intent.moveWorldXY = V2{ 0.0f, -1.0f };
		for ( int i = 0; i < 20; ++i ) {
			(void)kin.step( world, brawler, gIn, kDt60 );
		}
		CHECK( kin.state().glideBankAngleRad > 0.20f );
		CHECK( std::fabs( kin.state().yawRad ) > 0.10f );
	}

	// 5e. Swimming & Wading Hysteresis (Witcher 3).
	{
		phys::SceneQueryWorld world{};
		world.addBox( 1u, V3{ 0.0f, 0.0f, -25.0f }, rigid::identity, V3{ 1000.0f, 1000.0f, 25.0f } );
		world.rebuildSpatialIndex();

		const ch::CharacterArchetypeProfile dancer = ch::CharacterArchetypeProfile::agileDancer();
		ch::KineticFlowEngine kin( kinCfg );

		// Shallow wading (70 cm / 168 cm = 0.417 < 0.62) -> stays None, applies wading speed drag!
		kin.reset( V3{ 0.0f, 0.0f, 0.0f }, V3{ 200.0f, 0.0f, 0.0f }, 0.0f );
		ch::ExtendedKineticInput wIn{};
		wIn.baseMovement.feetPositionCm = V3{ 0.0f, 0.0f, 0.0f };
		wIn.baseMovement.velocityCmS = V3{ 200.0f, 0.0f, 0.0f };
		wIn.baseMovement.grounded = true;
		wIn.syncFromBaseMovement = true;
		wIn.terrain.hasWater = true;
		wIn.terrain.waterDepthCm = 70.0f;
		wIn.terrain.waterSurfaceZCm = 70.0f;
		(void)kin.step( world, dancer, wIn, kDt60 );
		CHECK( kin.state().mode == ch::ExtendedMovementMode::None );
		CHECK( kin.state().loadBalance.effectiveSpeedScale01 < 0.80f );

		// Deep water (submersion 150/168 = 0.89 >= 0.62) -> enters Swimming, dive underwater, exit on shallow!
		kin.reset( V3{ 0.0f, 0.0f, 150.0f }, V3{}, 0.0f );
		wIn.baseMovement.feetPositionCm = V3{ 0.0f, 0.0f, 150.0f };
		wIn.baseMovement.grounded = false;
		wIn.terrain.waterSurfaceZCm = 300.0f;
		wIn.terrain.waterDepthCm = 300.0f;
		(void)kin.step( world, dancer, wIn, kDt60 );
		CHECK( kin.state().mode == ch::ExtendedMovementMode::Swimming );

		wIn.syncFromBaseMovement = false;
		wIn.verticalFlightAxis = -1.0f; // Dive deeper
		for ( int i = 0; i < 40; ++i ) {
			(void)kin.step( world, dancer, wIn, kDt60 );
		}
		CHECK( kin.state().swimUnderwater );
		CHECK( kin.state().feetPositionCm.z < 120.0f );

		// Lower water surface below exit hysteresis threshold (0.48) -> exits Swimming cleanly!
		wIn.verticalFlightAxis = 0.0f;
		wIn.terrain.waterSurfaceZCm = kin.state().feetPositionCm.z + 50.0f;
		(void)kin.step( world, dancer, wIn, kDt60 );
		CHECK( kin.state().mode == ch::ExtendedMovementMode::None );
		CHECK( !kin.state().swimUnderwater );
	}

	// 5f. Capability-Gated 3D Boost Flight + Quick-Boost + Assault-Boost (Armored Core VI).
	{
		phys::SceneQueryWorld world{};
		world.addBox( 1u, V3{ 0.0f, 0.0f, -25.0f }, rigid::identity, V3{ 4000.0f, 4000.0f, 25.0f } );
		world.rebuildSpatialIndex();

		ch::KineticFlowEngine kin( kinCfg );

		// Negative control: agileDancer has canBoostFlight == false -> MUST refuse!
		const ch::CharacterArchetypeProfile dancer = ch::CharacterArchetypeProfile::agileDancer();
		kin.reset( V3{ 0.0f, 0.0f, 100.0f }, V3{}, 0.0f );
		ch::ExtendedKineticInput bIn{};
		bIn.baseMovement.feetPositionCm = V3{ 0.0f, 0.0f, 100.0f };
		bIn.baseMovement.grounded = false;
		bIn.syncFromBaseMovement = true;
		bIn.boostFlightTogglePressed = true;
		bIn.boostHoverHeld = true;
		bIn.assaultBoostHeld = true;
		(void)kin.step( world, dancer, bIn, kDt60 );
		CHECK( kin.state().mode == ch::ExtendedMovementMode::None );

		// Positive control: boostedMechFrame has canBoostFlight == true -> 3D flight + Quick-Boost + Assault-Boost!
		const ch::CharacterArchetypeProfile mech = ch::CharacterArchetypeProfile::boostedMechFrame();
		kin.reset( V3{ 0.0f, 0.0f, 300.0f }, V3{}, 0.0f );
		bIn.baseMovement.feetPositionCm = V3{ 0.0f, 0.0f, 300.0f };
		bIn.assaultBoostHeld = false;
		(void)kin.step( world, mech, bIn, kDt60 );
		CHECK( kin.state().mode == ch::ExtendedMovementMode::BoostedFlight );

		bIn.syncFromBaseMovement = false;
		bIn.boostFlightTogglePressed = false;
		bIn.verticalFlightAxis = 1.0f;
		bIn.intent.moveWorldXY = V2{ 1.0f, 0.0f };
		for ( int i = 0; i < 25; ++i ) {
			(void)kin.step( world, mech, bIn, kDt60 );
		}
		CHECK( kin.state().feetPositionCm.z > 400.0f );

		// Quick-Boost instant burst
		bIn.quickBoostPressed = true;
		bIn.intent.moveWorldXY = V2{ 0.0f, 1.0f };
		(void)kin.step( world, mech, bIn, kDt60 );
		CHECK( kin.state().quickBoostTriggeredThisTick );
		CHECK_NEAR( horizSpeed( kin.state().velocityCmS ), kinCfg.quickBoostImpulseCmS, 20.0f );

		// Assault-Boost high-speed cruise
		bIn.quickBoostPressed = false;
		bIn.assaultBoostHeld = true;
		bIn.verticalFlightAxis = 0.0f;
		bIn.intent.moveWorldXY = V2{ 1.0f, 0.0f };
		for ( int i = 0; i < 60; ++i ) {
			(void)kin.step( world, mech, bIn, kDt60 );
		}
		CHECK( kin.state().assaultBoostActive );
		CHECK( horizSpeed( kin.state().velocityCmS ) > 2000.0f );
	}

	// 5g. Selectable WeightedRealistic vs ResponsiveAlternative Locomotion Response (Witcher 3).
	{
		ch::CharacterArchetypeProfile weighted = ch::CharacterArchetypeProfile::agileDancer();
		weighted.responseMode = ch::LocomotionResponseMode::WeightedRealistic;
		ch::CharacterArchetypeProfile responsive = weighted;
		responsive.responseMode = ch::LocomotionResponseMode::ResponsiveAlternative;

		const auto cfgW = weighted.deriveMovementConfig( moveCfg );
		const auto cfgR = responsive.deriveMovementConfig( moveCfg );
		CHECK( cfgR.groundAccelCmS2 > cfgW.groundAccelCmS2 * 1.35f );
		CHECK( cfgR.groundDecelCmS2 > cfgW.groundDecelCmS2 * 1.45f );
		CHECK( cfgR.turnRateRadPerSec > cfgW.turnRateRadPerSec * 1.50f );
		CHECK( cfgR.airControlFactor > cfgW.airControlFactor * 1.25f );

		// Verify live stopping distance on flat ground is strictly shorter in ResponsiveAlternative.
		phys::SceneQueryWorld world{};
		world.addBox( 1u, V3{ 0.0f, 0.0f, -25.0f }, rigid::identity, V3{ 2000.0f, 2000.0f, 25.0f } );
		world.rebuildSpatialIndex();
		const ch::CharacterBodySpec bSpec = weighted.deriveBodySpec();

		auto measureStopDist = [&]( const ch::CharacterMovementControllerConfig& c ) -> float {
			ch::CharacterMovementController ctrl( c, bSpec );
			ctrl.reset( V3{}, 0.0f, true );
			ch::CharacterMoveStepInput in{};
			in.intent.moveWorldXY = V2{ 1.0f, 0.0f };
			in.intent.moveMagnitude01 = 1.0f;
			for ( int i = 0; i < 40; ++i ) {
				(void)ctrl.step( world, in, kDt60 );
			}
			const float xRelease = ctrl.state().feetPositionCm.x;
			in.intent.moveWorldXY = V2{ 0.0f, 0.0f };
			in.intent.moveMagnitude01 = 0.0f;
			for ( int i = 0; i < 30; ++i ) {
				(void)ctrl.step( world, in, kDt60 );
			}
			return ctrl.state().feetPositionCm.x - xRelease;
		};
		const float stopW = measureStopDist( cfgW );
		const float stopR = measureStopDist( cfgR );
		CHECK( stopR < stopW * 0.78f );
	}

	std::printf( "[PASS 5] Extended Movement Modes (Prone, Slide low-gap, Wall-Run L/R + chain Wall-Kick, "
				 "Quick-180, Air-Dash, Grapple Swing/Zip, Zipline, Glide, Swim/Wade, 3D Boost Flight, "
				 "Weighted vs Responsive)\n" );
}

// ============================================================================
// TEST 6: Load Balance, Footing & Traction Solver (Death Stranding 2)
// ============================================================================

void test6LoadBalanceAndFooting( const ch::KineticParkourAndFlowConfig& kinCfg,
								 TestSummaryMetrics& metrics ) {
	const ch::CharacterBodySpec agileBody = ch::CharacterArchetypeProfile::agileDancer().deriveBodySpec();
	const ch::CharacterBodySpec heavyBody = ch::CharacterArchetypeProfile::heavyLoadCarrier().deriveBodySpec();

	ch::TerrainSurfaceState wetMud{};
	wetMud.frictionCoeff = 0.55f;
	wetMud.wetness01 = 0.45f;
	wetMud.mudDepthCm = 12.0f;

	// Downhill (+X slope 22 deg) combined with rightward cross-slope (-Y tilt 12 deg).
	const V3 groundNormal = simd_normalize(
		V3{ std::sin( 22.0f * kDegToRad ), -std::sin( 12.0f * kDegToRad ), std::cos( 22.0f * kDegToRad ) } );
	const V3 velCmS{ 240.0f, 0.0f, 0.0f };
	const V3 accelCmS2{ 0.0f, 180.0f, 0.0f };

	ch::LoadBalanceAndFootingSolver agileSolver( kinCfg );
	ch::LoadBalanceAndFootingSolver heavyUnbraced( kinCfg );
	ch::LoadBalanceAndFootingSolver heavyBraced( kinCfg );

	for ( int i = 0; i < 90; ++i ) {
		(void)agileSolver.step( agileBody, wetMud, velCmS, accelCmS2, 0.0f, groundNormal, 0.0f, 0.0f, kDt60 );
		(void)heavyUnbraced.step( heavyBody, wetMud, velCmS, accelCmS2, 0.0f, groundNormal, 0.0f, 0.0f, kDt60 );
		(void)heavyBraced.step( heavyBody, wetMud, velCmS, accelCmS2, 0.0f, groundNormal, 1.0f, 1.0f, kDt60 );
	}

	const auto& stAgile = agileSolver.state();
	const auto& stUnbraced = heavyUnbraced.state();
	const auto& stBraced = heavyBraced.state();

	metrics.unbracedTiltRad = stUnbraced.lateralTiltRad;
	metrics.bracedTiltRad = stBraced.lateralTiltRad;

	// Heavy load carrier vs unloaded agile dancer: higher tilt, instability, metabolic power, slower scale!
	CHECK( std::fabs( stUnbraced.lateralTiltRad ) > std::fabs( stAgile.lateralTiltRad ) );
	CHECK( stUnbraced.instability01 > stAgile.instability01 );
	CHECK( stUnbraced.extraMetabolicPowerW > stAgile.extraMetabolicPowerW + 150.0f );
	CHECK( stUnbraced.effectiveSpeedScale01 < stAgile.effectiveSpeedScale01 );

	// Downhill skidding + heel-braking backward lean + unbraced stumble!
	CHECK( stUnbraced.downhillSkidding );
	CHECK( stUnbraced.pitchLeanRad < -0.15f );
	CHECK( stUnbraced.stumbleStepRequired );
	CHECK( simd_length( stUnbraced.stumbleRecoveryDirXY ) > 0.9f );

	// Holding BOTH L+R braces dramatically stabilizes lateral roll & prevents stumble!
	CHECK( std::fabs( stBraced.lateralTiltRad ) < std::fabs( stUnbraced.lateralTiltRad ) * 0.50f );
	CHECK( stBraced.instability01 < stUnbraced.instability01 );
	CHECK( !stBraced.stumbleStepRequired );

	std::printf( "[PASS 6] LoadBalanceAndFootingSolver (unbraced tilt=%.3f rad stumble=1 -> "
				 "braced tilt=%.3f rad stumble=0, heavy extraW=%.1f W vs agile %.1f W)\n",
				 metrics.unbracedTiltRad, metrics.bracedTiltRad, stUnbraced.extraMetabolicPowerW,
				 stAgile.extraMetabolicPowerW );
}

// ============================================================================
// TEST 7: Full 6-Stage CharacterControllerOrchestrator (Player + NPC Reuse,
//         FCS Hard-Lock + Lead, Arkham Freeflow, Sekiro Deflect, Calm-Rest)
// ============================================================================

void test7OrchestratorPlayerNpcCombatAndRest() {
	phys::SceneQueryWorld world{};
	world.addBox( 1u, V3{ 0.0f, 0.0f, -25.0f }, rigid::identity, V3{ 3000.0f, 3000.0f, 25.0f } );
	world.rebuildSpatialIndex();

	core::ConfigRegistry reg{};
	ch::CharacterControllerOrchestrator playerOrch{};
	ch::CharacterControllerOrchestrator npcOrch{};
	CHECK( bool( playerOrch.initialize( reg, ch::CharacterArchetypeProfile::agileDancer() ) ) );
	CHECK( bool( npcOrch.initialize( reg, ch::CharacterArchetypeProfile::samuraiDuelist() ) ) );

	playerOrch.reset( V3{ 0.0f, 0.0f, 0.0f }, 0.0f, true, true );
	npcOrch.reset( V3{ 360.0f, 0.0f, 0.0f }, kPi, true, true );

	// 7a. Independent NPC stepping on the shared SceneQueryWorld (reuses exact same orchestrator!).
	{
		ch::CharacterIntent npcIntent{};
		npcIntent.moveWorldXY = V2{ -1.0f, 0.0f };
		npcIntent.moveMagnitude01 = 0.75f;
		ch::CharacterTickContext npcCtx{};
		for ( int i = 0; i < 20; ++i ) {
			(void)npcOrch.tick( world, npcIntent, npcCtx, kDt60 );
		}
		CHECK( npcOrch.lastResult().movement.feetPositionCm.x < 330.0f );
		CHECK( npcOrch.lastResult().movement.grounded );
	}

	// 7b. FCS Hard-Lock with velocity lead prediction + directional target switch.
	{
		std::array<ch::TargetCandidate, 2> targets{};
		targets[0].entityId = 101u;
		targets[0].worldPosCm = V3{ 400.0f, 20.0f, 0.0f };
		targets[0].focusPointCm = V3{ 400.0f, 20.0f, 120.0f };
		targets[0].velocityCmS = V3{ 0.0f, 200.0f, 0.0f }; // Strafing +Y at 200 cm/s
		targets[0].threatWeight01 = 0.8f;
		targets[0].isHostile = true;
		targets[0].isTargetingMe = true;
		targets[0].isAlive = true;

		targets[1].entityId = 102u;
		targets[1].worldPosCm = V3{ 420.0f, -180.0f, 0.0f };
		targets[1].focusPointCm = V3{ 420.0f, -180.0f, 120.0f };
		targets[1].velocityCmS = V3{ 0.0f, 0.0f, 0.0f };
		targets[1].threatWeight01 = 0.6f;
		targets[1].isHostile = true;
		targets[1].isAlive = true;

		ch::CharacterTickContext ctx{};
		ctx.targets = std::span<const ch::TargetCandidate>( targets );
		ch::CharacterIntent intent{};
		intent.lockOnTogglePressed = true;

		const auto& rLock = playerOrch.tick( world, intent, ctx, kDt60 );
		CHECK( rLock.attention.lockOnActive );
		CHECK( rLock.attention.lockedTargetId == 101u );
		// Lead prediction: 20.0 + 200.0 * 0.22 = 64.0 cm
		CHECK_NEAR( rLock.attention.lockedTargetPosCm.y, 64.0f, 0.5f );
		CHECK_NEAR( rLock.attention.lockedTargetFocusCm.y, 64.0f, 0.5f );

		// Switch lock-on target right (+1) -> switches cleanly to target 102!
		intent.lockOnTogglePressed = false;
		intent.switchTargetDir = 1;
		const auto& rSwitch = playerOrch.tick( world, intent, ctx, kDt60 );
		CHECK( rSwitch.attention.lockOnActive );
		CHECK( rSwitch.attention.lockedTargetId == 102u );

		// Unlock
		intent.switchTargetDir = 0;
		intent.lockOnTogglePressed = true;
		const auto& rUnlock = playerOrch.tick( world, intent, ctx, kDt60 );
		CHECK( !rUnlock.attention.lockOnActive );
	}

	// 7c. Arkham Freeflow directional soft-lock, gap-close vector & counter window.
	{
		playerOrch.reset( V3{ 0.0f, 0.0f, 0.0f }, 0.0f, true, false );
		std::array<ch::TargetCandidate, 2> targets{};
		targets[0].entityId = 201u;
		targets[0].worldPosCm = V3{ 260.0f, 140.0f, 0.0f };
		targets[0].focusPointCm = V3{ 260.0f, 140.0f, 120.0f };
		targets[0].threatWeight01 = 0.7f;
		targets[0].isHostile = true;
		targets[0].isAlive = true;

		targets[1].entityId = 202u;
		targets[1].worldPosCm = V3{ 280.0f, -90.0f, 0.0f }; // dist ~ 294 cm <= 340 cm counter range
		targets[1].focusPointCm = V3{ 280.0f, -90.0f, 120.0f };
		targets[1].threatWeight01 = 0.9f;
		targets[1].isHostile = true;
		targets[1].isTelegraphingAttack = true;
		targets[1].isAlive = true;

		ch::CharacterTickContext ctx{};
		ctx.targets = std::span<const ch::TargetCandidate>( targets );
		ch::CharacterIntent intent{};
		const V2 dirTo201 = simd_normalize( V2{ 260.0f, 140.0f } );
		intent.moveWorldXY = dirTo201;
		intent.moveMagnitude01 = 1.0f;

		const auto& rFlow = playerOrch.tick( world, intent, ctx, kDt60 );
		CHECK( rFlow.freeflow.hasSoftLock );
		CHECK( rFlow.freeflow.softLockTargetId == 201u );
		CHECK( simd_length( rFlow.freeflow.gapCloseDeltaCm ) > 100.0f );
		CHECK( rFlow.freeflow.canCounterNow );
		CHECK( rFlow.freeflow.counterTargetId == 202u );
		CHECK( rFlow.attention.presence == ch::ThreatPresenceLevel::ImmediateDanger );
	}

	// 7d. Sekiro Deflect (perfect deflect caps posture < postureMax) + Guard Break when past window.
	{
		npcOrch.reset( V3{ 300.0f, 0.0f, 0.0f }, kPi, true, true );
		ch::CharacterTickContext ctx{};
		ch::CharacterIntent parryIn{};
		parryIn.combatRequest = ch::CombatRequestKind::Parry;
		parryIn.blockHeld = true;
		const auto& stParry = npcOrch.tick( world, parryIn, ctx, kDt60 );
		CHECK( stParry.posture.deflectActive );

		const auto hit1 = npcOrch.applyIncomingHit( 60.0f );
		CHECK( hit1.perfectDeflected );
		CHECK( !hit1.guardBroken );
		CHECK_NEAR( hit1.appliedPostureDamage, 15.0f, 0.25f );

		// Massive incoming posture damage during perfect deflect STILL caps strictly below postureMax!
		const auto hitCap = npcOrch.applyIncomingHit( 500.0f );
		CHECK( hitCap.perfectDeflected );
		CHECK( !hitCap.guardBroken );
		CHECK( npcOrch.lastResult().posture.postureCurrent < npcOrch.config().postureMax );

		// Hold block past deflectWindowSec (0.18s) -> deflect expires, heavy hit breaks guard!
		parryIn.combatRequest = ch::CombatRequestKind::BlockHold;
		for ( int i = 0; i < 16; ++i ) {
			(void)npcOrch.tick( world, parryIn, ctx, kDt60 );
		}
		CHECK( !npcOrch.lastResult().posture.deflectActive );
		CHECK( npcOrch.lastResult().posture.guarding );

		const auto hitBreak = npcOrch.applyIncomingHit( 80.0f );
		CHECK( !hitBreak.perfectDeflected );
		CHECK( hitBreak.guarded );
		CHECK( hitBreak.guardBroken );
		CHECK( npcOrch.lastResult().posture.guardBroken );
	}

	// 7e. CalmRestBeatScheduler: triggers only when calm & idle, smoothly interrupts, never restarts mid-decay!
	{
		playerOrch.reset( V3{ 0.0f, 0.0f, 0.0f }, 0.0f, true, true );
		ch::CharacterTickContext calmCtx{};
		ch::CharacterIntent idleIn{};

		// Wait 5.0s (< 6.5s firstBeatPauseSec): no beat yet, presence == CalmRest.
		for ( int i = 0; i < 100; ++i ) {
			(void)playerOrch.tick( world, idleIn, calmCtx, 0.05f );
		}
		CHECK( playerOrch.lastResult().attention.presence == ch::ThreatPresenceLevel::CalmRest );
		CHECK( !playerOrch.lastResult().calmRestBeat.active );

		// Advance 2.2s past 6.5s pause -> beat triggers and blends in!
		bool beatTriggered = false;
		for ( int i = 0; i < 44; ++i ) {
			const auto& r = playerOrch.tick( world, idleIn, calmCtx, 0.05f );
			if ( r.calmRestBeat.triggeredThisTick ) {
				beatTriggered = true;
			}
		}
		CHECK( beatTriggered );
		CHECK( playerOrch.lastResult().calmRestBeat.active );
		CHECK( playerOrch.lastResult().calmRestBeat.blendWeight01 > 0.5f );

		// Interrupt via movement input for 2 ticks (0.10s < interruptDecaySec = 0.34s) -> mid-decay!
		ch::CharacterIntent moveIn{};
		moveIn.moveWorldXY = V2{ 1.0f, 0.0f };
		moveIn.moveMagnitude01 = 0.8f;
		(void)playerOrch.tick( world, moveIn, calmCtx, 0.05f );
		const auto& rMid = playerOrch.tick( world, moveIn, calmCtx, 0.05f );
		CHECK( !rMid.calmRestBeat.active );
		CHECK( rMid.calmRestBeat.interrupted );
		const float midWeight = rMid.calmRestBeat.blendWeight01;
		CHECK( midWeight > 0.05f && midWeight < 0.99f );

		// Return immediately to calm idle while mid-decay -> MUST finish decaying to 0 without restarting!
		float prevW = midWeight;
		bool restartedDuringDecay = false;
		bool reachedZero = false;
		for ( int i = 0; i < 20; ++i ) {
			const auto& r = playerOrch.tick( world, idleIn, calmCtx, 0.05f );
			if ( r.calmRestBeat.triggeredThisTick || r.calmRestBeat.active ) {
				restartedDuringDecay = true;
			}
			CHECK( r.calmRestBeat.blendWeight01 <= prevW + 1e-5f );
			prevW = r.calmRestBeat.blendWeight01;
			if ( r.calmRestBeat.blendWeight01 <= 1e-5f ) {
				reachedZero = true;
				break;
			}
		}
		CHECK( !restartedDuringDecay );
		CHECK( reachedZero );
	}

	std::printf( "[PASS 7] 6-Stage CharacterControllerOrchestrator (Player+NPC reuse, FCS lead+switch, "
				 "Arkham freeflow+counter, Sekiro deflect+guard-break, CalmRestBeatScheduler)\n" );
}

// ============================================================================
// TEST 8: Single Exertion Authority (PhysiologyExertionSystem — Effort, Gating,
//         Live Station-Change Serialization & Full Recovery)
// ============================================================================

void test8SingleExertionAuthorityAndSerialization( TestSummaryMetrics& metrics ) {
	phys::SceneQueryWorld world{};
	// Massive flat floor + an 88 cm vaultable wall at X in [100, 155], Y in [-120, 120]
	world.addBox( 1u, V3{ 0.0f, 500.0f, -25.0f }, rigid::identity, V3{ 5000.0f, 3000.0f, 25.0f } );
	world.addBox( 801u, V3{ 127.5f, 0.0f, 44.0f }, rigid::identity, V3{ 27.5f, 120.0f, 44.0f } );
	world.rebuildSpatialIndex();

	// Configure a heavily loaded runner whose per-limb traversal floor (0.55) lies cleanly above
	// PhysiologyExertionConfig's default fatigueForceFloor (0.28) so default engine physics gates it,
	// while carrying 65 kg through deep mud drives both leg and core/grip compartments anaerobic!
	ch::CharacterArchetypeProfile arch = ch::CharacterArchetypeProfile::agileDancer();
	arch.carriedMassKg = 65.0f;
	arch.perLimbVaultMin01 = 0.55f;
	arch.perLimbGripMin01 = 0.55f;
	arch.perLimbHaulLegMin01 = 0.55f;
	arch.perLimbHaulHandMin01 = 0.55f;

	core::ConfigRegistry reg{};
	ch::CharacterControllerOrchestrator orch{};
	CHECK( bool( orch.initialize( reg, arch ) ) );
	orch.reset( V3{ 20.0f, 0.0f, 0.0f }, 0.0f, true, true );

	// Baseline fresh physiology
	const auto basePhys = orch.lastResult().physiology;
	const auto baseBreath = orch.lastResult().breathDrive;
	const float baseLegCap = orch.lastResult().legCapacity01;
	const float baseGripCap = orch.lastResult().gripCapacity01;
	CHECK_NEAR( baseLegCap, 1.0f, 1e-4f );
	CHECK_NEAR( baseGripCap, 1.0f, 1e-4f );

	// Fresh vault attempt in front of 88 cm wall is NOT gated and enters Vaulting cleanly.
	{
		ch::CharacterTickContext probeCtx{};
		ch::CharacterIntent probeIn{};
		probeIn.traversalPressed = true;
		const auto& rFresh = orch.tick( world, probeIn, probeCtx, kDt60 );
		CHECK( rFresh.traversalOpportunities.vaultCandidate.kind == ch::TraversalOpportunityKind::Vault );
		CHECK( !rFresh.traversalGatedByExertion );
		CHECK( rFresh.movement.mode == ch::MovementMode::Vaulting );
	}

	// Drive sustained heavy sprint + deep wet mud drag + bilateral strap bracing on open lane (Y = 800)
	orch.reset( V3{ 0.0f, 800.0f, 0.0f }, 0.0f, true, true );
	ch::CharacterTickContext workCtx{};
	workCtx.terrain.frictionCoeff = 0.50f;
	workCtx.terrain.wetness01 = 0.50f;
	workCtx.terrain.mudDepthCm = 25.0f;
	workCtx.braceLeft01 = 1.0f;
	workCtx.braceRight01 = 1.0f;

	for ( int i = 0; i < 700; ++i ) {
		ch::CharacterIntent workIn{};
		// Shuttle back and forth along X so character stays squarely on the open mud plane.
		const float dirX = ( ( i / 120 ) % 2 == 0 ) ? 1.0f : -1.0f;
		workIn.moveWorldXY = V2{ dirX, 0.0f };
		workIn.moveMagnitude01 = 1.0f;
		workIn.sprintHeld = true;
		workIn.dashPressed = ( i % 10 == 0 );
		workIn.blockHeld = true;
		(void)orch.tick( world, workIn, workCtx, 0.05f );
	}

	const auto& fatigued = orch.lastResult();
	metrics.peakHeartRateBpm = fatigued.physiology.heartRateBpm;
	CHECK( fatigued.physiology.wholeBodyExertion01 > basePhys.wholeBodyExertion01 + 0.25f );
	CHECK( fatigued.physiology.heartRateBpm > basePhys.heartRateBpm + 35.0f );
	CHECK( fatigued.physiology.respiratoryRateBpm > basePhys.respiratoryRateBpm + 8.0f );
	CHECK( fatigued.breathDrive.exertion01 > 0.25f );
	CHECK( fatigued.breathDrive.ribExpansionScale > baseBreath.ribExpansionScale + 0.05f );
	CHECK( fatigued.legCapacity01 < arch.perLimbVaultMin01 );
	CHECK( fatigued.gripCapacity01 < baseGripCap - 0.05f );

	// Reposition in front of 88 cm vault wall preserving exertion (resetExertion = false) -> vault MUST be gated!
	orch.reset( V3{ 20.0f, 0.0f, 0.0f }, 0.0f, true, /*resetExertion=*/false );
	{
		ch::CharacterTickContext gateCtx{};
		ch::CharacterIntent gateIn{};
		gateIn.traversalPressed = true;
		const auto& rGated = orch.tick( world, gateIn, gateCtx, kDt60 );
		CHECK( rGated.traversalOpportunities.vaultCandidate.kind == ch::TraversalOpportunityKind::Vault );
		CHECK( rGated.traversalGatedByExertion );
		CHECK( rGated.movement.mode != ch::MovementMode::Vaulting );
	}

	// Live station-change serialization -> wipe via resetExertion=true -> restore -> exact match!
	{
		const auto snapBefore = orch.lastResult().physiology;
		const float legBefore = orch.lastResult().legCapacity01;
		const float gripBefore = orch.lastResult().gripCapacity01;

		const size_t reqBytes = orch.requiredExertionSerializedBytes();
		CHECK( reqBytes > 0u );
		std::vector<uint8_t> blob( reqBytes, 0u );
		const size_t written = orch.serializeExertionState( blob );
		CHECK( written == reqBytes );

		// Simulate loading into a fresh station (wipes exertion back to rested)
		orch.reset( V3{ 20.0f, 0.0f, 0.0f }, 0.0f, true, /*resetExertion=*/true );
		CHECK( orch.lastResult().legCapacity01 > 0.99f );
		CHECK( orch.lastResult().physiology.heartRateBpm < snapBefore.heartRateBpm - 20.0f );

		// Restore serialized fatigue state across station transition
		CHECK( orch.deserializeExertionState( blob ) );
		CHECK_NEAR( orch.lastResult().physiology.heartRateBpm, snapBefore.heartRateBpm, 1e-4f );
		CHECK_NEAR( orch.lastResult().physiology.wholeBodyExertion01, snapBefore.wholeBodyExertion01, 1e-4f );
		CHECK_NEAR( orch.lastResult().physiology.meanLactateMmolL, snapBefore.meanLactateMmolL, 1e-4f );
		CHECK_NEAR( orch.lastResult().legCapacity01, legBefore, 1e-4f );
		CHECK_NEAR( orch.lastResult().gripCapacity01, gripBefore, 1e-4f );
	}

	// Rest idle to recover -> capacity rises back above threshold and vaulting succeeds again!
	{
		ch::CharacterTickContext restCtx{};
		ch::CharacterIntent restIn{};
		for ( int i = 0; i < 3600; ++i ) {
			(void)orch.tick( world, restIn, restCtx, 0.05f );
		}
		CHECK( orch.lastResult().legCapacity01 > arch.perLimbVaultMin01 + 0.15f );
		CHECK( orch.lastResult().physiology.heartRateBpm < metrics.peakHeartRateBpm - 25.0f );

		restIn.traversalPressed = true;
		const auto& rRecovered = orch.tick( world, restIn, restCtx, kDt60 );
		CHECK( !rRecovered.traversalGatedByExertion );
		CHECK( rRecovered.movement.mode == ch::MovementMode::Vaulting );
	}

	std::printf( "[PASS 8] Single PhysiologyExertion Authority (peak HR=%.1f bpm, leg/grip gating, "
				 "station-change serialize/deserialize exact, full recovery)\n",
				 metrics.peakHeartRateBpm );
}

// ============================================================================
// TEST 9: Dynamic Rigid Body Push Coupling (ParallelPhysicsWorld)
// ============================================================================

void test9DynamicRigidBodyPushCoupling( TestSummaryMetrics& metrics ) {
	rigid::ParallelPhysicsWorld rigidWorld{};
	rigidWorld.reserve( 16u );

	// Static floor in rigid world
	(void)rigidWorld.addBody( coll::ConvexShape::makeBox( V3{ 2000.0f, 2000.0f, 25.0f } ),
							  V3{ 0.0f, 0.0f, -25.0f }, rigid::identity, 1000.0f, /*staticBody=*/true,
							  /*kinematicBody=*/false, 0.5f, 0.05f, /*explicitId=*/1u );

	// Pushable dynamic crate (60x60x80 cm = 0.288 m^3, density 140 kg/m^3 -> ~40.3 kg <= 3 * 58 kg)
	constexpr uint64_t kCrateId = 8001u;
	const V3 crateHalf{ 30.0f, 30.0f, 40.0f };
	const uint32_t crateSlot = rigidWorld.addBody( coll::ConvexShape::makeBox( crateHalf ),
												   V3{ 100.0f, 0.0f, 40.0f }, rigid::identity, 140.0f, false,
												   false, 0.20f, 0.05f, kCrateId );

	// Unpushable heavy dynamic monolith (100x100x100 cm = 1.0 m^3, density 500 kg/m^3 -> 500 kg > 3 * 58 kg)
	constexpr uint64_t kHeavyId = 8002u;
	const V3 heavyHalf{ 50.0f, 50.0f, 50.0f };
	const uint32_t heavySlot = rigidWorld.addBody( coll::ConvexShape::makeBox( heavyHalf ),
												   V3{ 120.0f, 400.0f, 50.0f }, rigid::identity, 500.0f, false,
												   false, 0.60f, 0.05f, kHeavyId );
	(void)rigidWorld.optimizeBroadphase( false );

	phys::SceneQueryWorld sceneWorld{};
	auto syncRigidToScene = [&]() {
		sceneWorld.clear();
		sceneWorld.addBox( 1u, V3{ 0.0f, 0.0f, -25.0f }, rigid::identity, V3{ 2000.0f, 2000.0f, 25.0f } );
		const auto& st = rigidWorld.storage();
		sceneWorld.addBox( kCrateId, st.position( crateSlot ), st.rot[crateSlot], crateHalf );
		sceneWorld.addBox( kHeavyId, st.position( heavySlot ), st.rot[heavySlot], heavyHalf );
		sceneWorld.rebuildSpatialIndex();
	};
	syncRigidToScene();

	core::ConfigRegistry reg{};
	ch::CharacterControllerOrchestrator orch{};
	CHECK( bool( orch.initialize( reg, ch::CharacterArchetypeProfile::agileDancer() ) ) );
	orch.bindings().rigidWorld = &rigidWorld;

	// 9a. Sprint into the 41 kg crate -> Newton-3rd-law impulse moves it cleanly along +X!
	orch.reset( V3{ 25.0f, 0.0f, 0.0f }, 0.0f, true, true );
	const float crateStartX = rigidWorld.storage().position( crateSlot ).x;
	bool sawPush = false;
	ch::CharacterTickContext ctx{};
	ch::CharacterIntent sprintIn{};
	sprintIn.moveWorldXY = V2{ 1.0f, 0.0f };
	sprintIn.moveMagnitude01 = 1.0f;
	sprintIn.sprintHeld = true;

	for ( int i = 0; i < 36; ++i ) {
		const auto& res = orch.tick( sceneWorld, sprintIn, ctx, kDt60 );
		if ( res.pushedDynamicRigidBodyThisTick ) {
			sawPush = true;
		}
		rigidWorld.step( kDt60, rigid::earth );
		syncRigidToScene();
	}

	const float crateShiftX = rigidWorld.storage().position( crateSlot ).x - crateStartX;
	metrics.rigidCrateShiftCm = crateShiftX;
	CHECK( sawPush );
	CHECK( crateShiftX > 15.0f );

	// 9b. Negative control: 500 kg monolith exceeds rigidMaxPushMassRatio (3x) -> NOT pushed!
	orch.reset( V3{ 25.0f, 400.0f, 0.0f }, 0.0f, true, true );
	const float heavyStartX = rigidWorld.storage().position( heavySlot ).x;
	bool sawHeavyPush = false;
	for ( int i = 0; i < 24; ++i ) {
		const auto& res = orch.tick( sceneWorld, sprintIn, ctx, kDt60 );
		if ( res.pushedDynamicRigidBodyThisTick ) {
			sawHeavyPush = true;
		}
		rigidWorld.step( kDt60, rigid::earth );
		syncRigidToScene();
	}
	CHECK( !sawHeavyPush );
	CHECK_NEAR( rigidWorld.storage().position( heavySlot ).x, heavyStartX, 1.0f );

	std::printf( "[PASS 9] Dynamic Rigid Body Push Coupling (41 kg crate shifted +%.1f cm, 500 kg cap honored)\n",
				 metrics.rigidCrateShiftCm );
}

// ============================================================================
// TEST 10: Full Hardware Player Input Stack (All 6 Families + Rebind + Host ARC)
// ============================================================================

void test10FullHardwarePlayerInputStack( inp::PlatformInputHubConfig hubCfg ) {
	hubCfg.gyroAimEnabled = true; // Enable gyro aim so IMU look coupling is verified end-to-end
	inp::PlatformInputHub hub( hubCfg );

	using EGB = inp::ExtendedGamepadButton;
	using PA = ch::PlayerAction;
	using CF = ch::ControllerFamily;

	double now = 1.0;

	// 10a. Family 1 — Mouse + Keyboard (WASD, mouse delta, wheel zoom, Shift+LMB heavy chord).
	{
		CHECK( hub.pushEvent( inp::HardwareInputEvent::makeKey( inp::hid_key::kW, true, now ) ) );
		CHECK( hub.pushEvent( inp::HardwareInputEvent::makeKey( inp::hid_key::kD, true, now ) ) );
		CHECK( hub.pushEvent( inp::HardwareInputEvent::makeMouseMove( 500.0f, 300.0f, 20.0f, -10.0f, now ) ) );
		CHECK( hub.pushEvent( inp::HardwareInputEvent::makeMouseWheel( 2.0f, now ) ) );
		const auto in1 = hub.update( now, kDt60, 0.0f );
		CHECK( hub.activeFamily() == CF::KeyboardMouse );
		CHECK( hub.glyphLabelForAction( PA::Jump ) == "Space" );
		CHECK( hub.glyphLabelForAction( PA::PrimaryAttack ) == "LMB" );
		CHECK( hub.glyphLabelForAction( PA::HeavyAttack ) == "Shift+LMB" );
		CHECK_NEAR( in1.moveMagnitude01, 1.0f, 1e-4f );
		CHECK_NEAR( in1.moveWorldXY.x, std::sqrt( 0.5f ), 1e-3f );
		CHECK_NEAR( in1.moveWorldXY.y, -std::sqrt( 0.5f ), 1e-3f );
		CHECK_NEAR( in1.lookDeltaRad.x, 20.0f * hubCfg.mouseLookSensitivityRadPerPx, 1e-5f );
		CHECK_NEAR( in1.lookDeltaRad.y, -10.0f * hubCfg.mouseLookSensitivityRadPerPx, 1e-5f );
		CHECK_NEAR( in1.zoomDelta, 2.0f * hubCfg.mouseWheelZoomScale, 1e-5f );

		// Shift + LMB chord -> HeavyCut (and suppresses unchorded PrimaryAttack!)
		now += 0.05;
		CHECK( hub.pushEvent( inp::HardwareInputEvent::makeKey( inp::hid_key::kLeftShift, true, now ) ) );
		CHECK( hub.pushEvent( inp::HardwareInputEvent::makeMouseButton( inp::MouseButton::Left, true, now ) ) );
		const auto inChord = hub.update( now, kDt60, 0.0f );
		CHECK( inChord.combatRequest == ch::CombatRequestKind::HeavyCut );
		CHECK( hub.wasActionPressed( PA::HeavyAttack ) );
		CHECK( !hub.wasActionPressed( PA::PrimaryAttack ) );

		// Release KB+Mouse inputs
		now += 0.05;
		CHECK( hub.pushEvent( inp::HardwareInputEvent::makeKey( inp::hid_key::kW, false, now ) ) );
		CHECK( hub.pushEvent( inp::HardwareInputEvent::makeKey( inp::hid_key::kD, false, now ) ) );
		CHECK( hub.pushEvent( inp::HardwareInputEvent::makeKey( inp::hid_key::kLeftShift, false, now ) ) );
		CHECK( hub.pushEvent( inp::HardwareInputEvent::makeMouseButton( inp::MouseButton::Left, false, now ) ) );
		(void)hub.update( now, kDt60, 0.0f );
	}

	// 10b. Family 2 — Apple Trackpad + Keyboard (palm rejection, momentum filter, orbit, pinch, Force Touch).
	{
		// Type a key at `now`, then send trackpad scroll 40 ms later (< 180 ms palm rejection window!)
		now = 2.00;
		CHECK( hub.pushEvent( inp::HardwareInputEvent::makeKey( inp::hid_key::kA, true, now ) ) );
		(void)hub.update( now, kDt60, 0.0f );
		CHECK( hub.pushEvent( inp::HardwareInputEvent::makeKey( inp::hid_key::kA, false, now + 0.01 ) ) );

		now = 2.04;
		CHECK( hub.pushEvent( inp::HardwareInputEvent::makeTrackpadScroll( 30.0f, 12.0f, false, true, now ) ) );
		const auto inPalm = hub.update( now, kDt60, 0.0f );
		CHECK( hub.trackpadState().palmRejectedThisTick );
		CHECK_NEAR( inPalm.lookDeltaRad.x, 0.0f, 1e-6f );

		// Momentum coast after palm window -> filtered cleanly!
		now = 2.40;
		CHECK( hub.pushEvent( inp::HardwareInputEvent::makeTrackpadScroll( 40.0f, 0.0f, true, true, now ) ) );
		const auto inMom = hub.update( now, kDt60, 0.0f );
		CHECK_NEAR( inMom.lookDeltaRad.x, 0.0f, 1e-6f );

		// Intentional two-finger orbit + pinch zoom -> switches activeFamily to TrackpadKeyboard!
		now = 2.50;
		CHECK( hub.pushEvent( inp::HardwareInputEvent::makeTrackpadScroll( 20.0f, 10.0f, false, true, now ) ) );
		CHECK( hub.pushEvent( inp::HardwareInputEvent::makeTrackpadPinch( 0.25f, now ) ) );
		const auto inTp = hub.update( now, kDt60, 0.0f );
		CHECK( hub.activeFamily() == CF::TrackpadKeyboard );
		CHECK( hub.glyphLabelForAction( PA::HeavyAttack ) == "Force Click" );
		CHECK_NEAR( inTp.lookDeltaRad.x, 20.0f * hubCfg.trackpadLookSensitivityRadPerPx, 1e-5f );
		CHECK_NEAR( inTp.zoomDelta, 0.25f * hubCfg.trackpadPinchZoomScale, 1e-5f );

		// Force Touch stage 2 -> HeavyCut!
		now = 2.55;
		CHECK( hub.pushEvent( inp::HardwareInputEvent::makeTrackpadPressure( 0.92f, 2u, now ) ) );
		const auto inForce = hub.update( now, kDt60, 0.0f );
		CHECK( inForce.combatRequest == ch::CombatRequestKind::HeavyCut );
		CHECK( hub.wasActionPressed( PA::HeavyAttack ) );

		now = 2.60;
		CHECK( hub.pushEvent( inp::HardwareInputEvent::makeTrackpadPressure( 0.0f, 0u, now ) ) );
		(void)hub.update( now, kDt60, 0.0f );
	}

	// 10c. Family 3 — Valve Steam Deck / Steam Controller (dual touchpads, L4/L5/R4/R5 paddles, CWNA Kalman gyro).
	{
		now = 3.00;
		CHECK( hub.pushEvent( inp::HardwareInputEvent::makeGamepadConnected( 10u, 0x28DEu, 0x1205u, "Steam Deck",
																			 "Valve", 0u, now ) ) );
		(void)hub.update( now, kDt60, 0.0f );
		const auto* steamGp = hub.findGamepadByDeviceId( 10u );
		CHECK( steamGp != nullptr );
		if ( steamGp != nullptr ) {
			CHECK( steamGp->family == CF::Steam );
			CHECK( steamGp->hasDualTouchpads && steamGp->hasBackPaddles && steamGp->hasGyro );
		}

		inp::GamepadHardwareState st{};
		st.deviceId = 10u;
		st.buttonsMask = inp::extendedGamepadBit( EGB::PaddleR1 | EGB::PaddleL1 );
		st.rightTouchpadDelta = V2{ 0.20f, 0.0f };
		st.gyroRadPerSec = V3{ 0.0f, 1.5f, 0.0f };
		now += kDt60;
		CHECK( hub.pushEvent( inp::HardwareInputEvent::makeGamepadStateUpdate( st, now ) ) );
		const auto inSteam = hub.update( now, kDt60, 0.0f );
		CHECK( hub.activeFamily() == CF::Steam );
		CHECK( hub.glyphLabelForAxis( ch::PlayerAxis2D::Look, CF::Steam ) == "Right Stick / R-Pad" );
		CHECK( inSteam.jumpPressed );  // PaddleR1 bound to Jump
		CHECK( inSteam.dodgePressed ); // PaddleL1 bound to Dodge
		CHECK( inSteam.lookDeltaRad.x > 0.5f );

		// Feed noisy alternating gyro spikes around 1.2 rad/s -> prove CWNA Kalman reduces jitter variance!
		float rawMaxDev = 0.0f;
		float filtMaxDev = 0.0f;
		st.buttonsMask = 0u;
		st.rightTouchpadDelta = V2{ 0.0f, 0.0f };
		for ( int i = 0; i < 24; ++i ) {
			const float rawY = 1.2f + ( ( i % 2 == 0 ) ? 0.6f : -0.6f );
			st.gyroRadPerSec = V3{ 0.0f, rawY, 0.0f };
			now += kDt60;
			CHECK( hub.pushEvent( inp::HardwareInputEvent::makeGamepadStateUpdate( st, now ) ) );
			(void)hub.update( now, kDt60, 0.0f );
			if ( i >= 12 ) {
				rawMaxDev = std::max( rawMaxDev, std::fabs( rawY - 1.2f ) );
				filtMaxDev = std::max( filtMaxDev, std::fabs( hub.filteredGyroRadPerSec().y - 1.2f ) );
			}
		}
		CHECK( filtMaxDev < rawMaxDev * 0.75f );
		CHECK( hub.filteredGyroRadPerSec().y > 0.5f );
	}

	// 10d. Family 4 — Microsoft Xbox Elite Series 2 (paddles, impulse triggers, L3 sprint latch).
	{
		now = 4.00;
		CHECK( hub.pushEvent( inp::HardwareInputEvent::makeGamepadConnected(
			20u, 0x045Eu, 0x0B00u, "Xbox Elite Wireless Controller Series 2", "Microsoft", 0u, now ) ) );
		(void)hub.update( now, kDt60, 0.0f );
		const auto* xboxGp = hub.findGamepadByDeviceId( 20u );
		CHECK( xboxGp != nullptr );
		if ( xboxGp != nullptr ) {
			CHECK( xboxGp->family == CF::Xbox );
			CHECK( xboxGp->hasImpulseTriggers && xboxGp->hasBackPaddles );
		}

		// Press L3 while pushing left stick forward above 0.88 -> latches sprint!
		inp::GamepadHardwareState xst{};
		xst.deviceId = 20u;
		xst.leftStickRaw = V2{ 0.0f, 0.98f };
		xst.buttonsMask = inp::extendedGamepadBit( EGB::LeftStickClick );
		now += kDt60;
		CHECK( hub.pushEvent( inp::HardwareInputEvent::makeGamepadStateUpdate( xst, now ) ) );
		const auto inL3Press = hub.update( now, kDt60, 0.0f );
		CHECK( hub.activeFamily() == CF::Xbox );
		CHECK( hub.glyphLabelForAction( PA::Jump ) == "A" );
		CHECK( hub.glyphLabelForAction( PA::ParryOrBlock ) == "LB" );
		CHECK( inp::gamepadButtonLabel( EGB::PaddleR1, CF::Xbox ) == "P1" );
		CHECK( inL3Press.sprintHeld );

		// Release L3 while keeping stick pinned forward -> sprint stays latched!
		xst.buttonsMask = inp::extendedGamepadBit( EGB::PaddleR2 ); // Also test Elite paddle R2 -> Dash!
		now += kDt60;
		CHECK( hub.pushEvent( inp::HardwareInputEvent::makeGamepadStateUpdate( xst, now ) ) );
		const auto inLatched = hub.update( now, kDt60, 0.0f );
		CHECK( inLatched.sprintHeld );
		CHECK( inLatched.dashPressed );

		// Drop left stick back toward center -> sprint latch clears cleanly!
		xst.leftStickRaw = V2{ 0.0f, 0.15f };
		xst.buttonsMask = 0u;
		now += kDt60;
		CHECK( hub.pushEvent( inp::HardwareInputEvent::makeGamepadStateUpdate( xst, now ) ) );
		const auto inUnlatch = hub.update( now, kDt60, 0.0f );
		CHECK( !inUnlatch.sprintHeld );
	}

	// 10e. Family 5 — Sony PlayStation DualSense (glyphs, touchpad, gyro, 10-zone AdaptiveTrigger LUT, LRA synth).
	{
		now = 5.00;
		CHECK( hub.pushEvent( inp::HardwareInputEvent::makeGamepadConnected(
			30u, 0x054Cu, 0x0CE6u, "DualSense Wireless Controller", "Sony", 0u, now ) ) );
		(void)hub.update( now, kDt60, 0.0f );
		const auto* psGp = hub.findGamepadByDeviceId( 30u );
		CHECK( psGp != nullptr );
		if ( psGp != nullptr ) {
			CHECK( psGp->family == CF::PlayStation );
			CHECK( psGp->hasAdaptiveTriggers && psGp->hasGyro );
		}

		inp::GamepadHardwareState pst{};
		pst.deviceId = 30u;
		pst.buttonsMask = inp::extendedGamepadBit( EGB::South );
		pst.rightTouchpadDelta = V2{ 0.15f, 0.0f };
		pst.gyroRadPerSec = V3{ 0.2f, 0.8f, 0.0f };
		now += kDt60;
		CHECK( hub.pushEvent( inp::HardwareInputEvent::makeGamepadStateUpdate( pst, now ) ) );
		const auto inPs = hub.update( now, kDt60, 0.0f );
		CHECK( hub.activeFamily() == CF::PlayStation );
		CHECK( inPs.jumpPressed );
		CHECK( hub.glyphLabelForAction( PA::Jump ) == "Cross" );
		CHECK( hub.glyphLabelForAction( PA::Dodge ) == "Circle" );
		CHECK( hub.glyphLabelForAction( PA::PrimaryAttack ) == "Square" );
		CHECK( hub.glyphLabelForAction( PA::HeavyAttack ) == "Triangle" );
		CHECK( hub.glyphLabelForAction( PA::Pause ) == "Options" );

		// 10-zone DualSense AdaptiveTriggerSynthesizer resistance LUT
		inpf::AdaptiveTriggerProfile bowProf{};
		bowProf.mode = inpf::AdaptiveTriggerMode::BowTensionCurve;
		bowProf.startPosition01 = 0.20f;
		bowProf.endPosition01 = 1.00f;
		bowProf.baseForce01 = 0.05f;
		bowProf.peakForce01 = 0.90f;
		bowProf.curveExponent = 2.0f;
		hub.setAdaptiveTriggerProfile( inpf::TriggerSide::Right, bowProf );
		CHECK( hub.consumePendingTriggerProfileUpdate() );

		std::array<float, 10> lut{};
		(void)hub.adaptiveTriggerSynthesizer().sampleForceCurveLut( inpf::TriggerSide::Right, lut );
		CHECK_NEAR( lut[0], 0.05f, 1e-4f );
		CHECK( lut[5] > lut[2] );
		CHECK( lut[9] > 0.70f );

		// HdVoiceCoilHapticsSynth stereo LRA waveform rendering
		inp::ControllerHapticOutput hCmd{};
		hCmd.targetDeviceId = 30u;
		hCmd.lowFreqMotor01 = 0.85f;
		hCmd.highFreqMotor01 = 0.75f;
		hCmd.leftTriggerMotor01 = 0.40f;
		hCmd.rightTriggerMotor01 = 0.55f;
		hCmd.durationSec = 0.08f;
		hCmd.leftTriggerResistance01 = 0.50f;
		hCmd.leftTriggerStartPos01 = 0.20f;
		hub.submitHaptics( hCmd );

		std::array<float, 256> outL{};
		std::array<float, 256> outR{};
		hub.renderHapticAudioBlock( outL, outR );
		float maxAbsL = 0.0f;
		float maxAbsR = 0.0f;
		for ( size_t i = 0u; i < outL.size(); ++i ) {
			CHECK( std::isfinite( outL[i] ) && std::isfinite( outR[i] ) );
			maxAbsL = std::max( maxAbsL, std::fabs( outL[i] ) );
			maxAbsR = std::max( maxAbsR, std::fabs( outR[i] ) );
		}
		CHECK( maxAbsL > 0.05f && maxAbsR > 0.05f );

		inp::ControllerHapticOutput consumed{};
		CHECK( hub.consumePendingHaptics( consumed ) );
		CHECK_NEAR( consumed.lowFreqMotor01, 0.85f, 1e-4f );

		// Release DualSense South button cleanly before switching to Switch Pro
		pst.buttonsMask = 0u;
		pst.rightTouchpadDelta = V2{ 0.0f, 0.0f };
		now += kDt60;
		CHECK( hub.pushEvent( inp::HardwareInputEvent::makeGamepadStateUpdate( pst, now ) ) );
		(void)hub.update( now, kDt60, 0.0f );
	}

	// 10f. Family 6 — Nintendo Switch Pro (gyro + physical-to-Nintendo glyph labels).
	{
		now = 6.00;
		CHECK( hub.pushEvent( inp::HardwareInputEvent::makeGamepadConnected(
			40u, 0x057Eu, 0x2009u, "Switch Pro Controller", "Nintendo", 0u, now ) ) );
		(void)hub.update( now, kDt60, 0.0f );
		const auto* swGp = hub.findGamepadByDeviceId( 40u );
		CHECK( swGp != nullptr );
		if ( swGp != nullptr ) {
			CHECK( swGp->family == CF::SwitchPro );
			CHECK( swGp->hasGyro );
		}

		inp::GamepadHardwareState sst{};
		sst.deviceId = 40u;
		sst.buttonsMask = inp::extendedGamepadBit( EGB::South );
		sst.gyroRadPerSec = V3{ 0.3f, 0.9f, 0.0f };
		now += kDt60;
		CHECK( hub.pushEvent( inp::HardwareInputEvent::makeGamepadStateUpdate( sst, now ) ) );
		const auto inSw = hub.update( now, kDt60, 0.0f );
		CHECK( inSw.jumpPressed );
		CHECK( hub.activeFamily() == CF::SwitchPro );
		CHECK( hub.glyphLabelForAction( PA::Jump ) == "B" );
		CHECK( hub.glyphLabelForAction( PA::Dodge ) == "A" );
		CHECK( hub.glyphLabelForAction( PA::PrimaryAttack ) == "Y" );
		CHECK( hub.glyphLabelForAction( PA::HeavyAttack ) == "X" );
		CHECK( hub.glyphLabelForAction( PA::ParryOrBlock ) == "L" );
		CHECK( hub.glyphLabelForAction( PA::Pause ) == "+" );

		// Release Switch Pro button cleanly before rebind verification
		sst.buttonsMask = 0u;
		now += kDt60;
		CHECK( hub.pushEvent( inp::HardwareInputEvent::makeGamepadStateUpdate( sst, now ) ) );
		(void)hub.update( now, kDt60, 0.0f );
	}

	// 10g. Runtime rebindKey / rebindGamepadButton + hot-plug disconnect cleanup.
	{
		CHECK( hub.rebindKey( PA::Jump, inp::hid_key::kJ ) );
		CHECK( hub.glyphLabelForAction( PA::Jump, CF::KeyboardMouse ) == "J" );
		CHECK( hub.rebindGamepadButton( PA::Jump, EGB::North ) );
		CHECK( hub.glyphLabelForAction( PA::Jump, CF::PlayStation ) == "Triangle" );
		CHECK( hub.glyphLabelForAction( PA::Jump, CF::SwitchPro ) == "X" );

		now = 7.00;
		CHECK( hub.pushEvent( inp::HardwareInputEvent::makeKey( inp::hid_key::kJ, true, now ) ) );
		const auto inRebound = hub.update( now, kDt60, 0.0f );
		CHECK( hub.activeFamily() == CF::KeyboardMouse );
		CHECK( inRebound.jumpPressed );
		CHECK( hub.pushEvent( inp::HardwareInputEvent::makeKey( inp::hid_key::kJ, false, now + 0.02 ) ) );
		(void)hub.update( now + 0.02, kDt60, 0.0f );

		CHECK( hub.connectedGamepadCount() == 4u );
		for ( uint32_t devId : { 40u, 30u, 20u, 10u } ) {
			now += 0.05;
			CHECK( hub.pushEvent( inp::HardwareInputEvent::makeGamepadDisconnected( devId, now ) ) );
			(void)hub.update( now, kDt60, 0.0f );
		}
		CHECK( hub.connectedGamepadCount() == 0u );
		CHECK( hub.activeGamepad() == nullptr );
		CHECK( hub.activeFamily() == CF::KeyboardMouse );
	}

	// 10h. Native macOS PlatformInputHost attach/poll/focusLost/detach lifecycle under ARC!
	@autoreleasepool {
		inp::PlatformInputHost host{};
		CHECK( !host.isAttached() );
		CHECK( host.attach( hub ) );
		CHECK( host.isAttached() );
		host.poll( 8.0 );
		host.handleNSEvent( nil );
		host.handleFocusLost( 8.05 );
		(void)hub.update( 8.05, kDt60, 0.0f );
		CHECK( !hub.isWindowFocused() );
		host.detach();
		CHECK( !host.isAttached() );
	}

	std::printf( "[PASS 10] Full Hardware Player Input Stack (KB+M, Trackpad, Steam Deck, Xbox Elite, "
				 "DualSense LUT+LRA, Switch Pro, rebinds, hot-plug, PlatformInputHost ARC)\n" );
}

// ============================================================================
// TEST 11: Strict Zero-Steady-State-Allocation Proof (1,000 Continuous Ticks)
// ============================================================================

void test11ZeroSteadyStateAllocationProof( const inp::PlatformInputHubConfig& hubCfg,
										   TestSummaryMetrics& metrics ) {
	// Set up a rich integrated world with ground, vault wall, wall-run wall, ledge, ladder & grapple.
	phys::SceneQueryWorld world{};
	world.addBox( 1u, V3{ 400.0f, 0.0f, -25.0f }, rigid::identity, V3{ 3000.0f, 3000.0f, 25.0f } );
	world.addBox( 901u, V3{ 140.0f, 0.0f, 44.0f }, rigid::identity, V3{ 27.5f, 120.0f, 44.0f } );
	world.addBox( 902u, V3{ 400.0f, -85.0f, 200.0f }, rigid::identity, V3{ 400.0f, 10.0f, 200.0f } );
	world.addBox( 903u, V3{ 400.0f, 240.0f, 105.0f }, rigid::identity, V3{ 120.0f, 80.0f, 105.0f } );
	world.rebuildSpatialIndex();

	inp::PlatformInputHub hub( hubCfg );
	CHECK( hub.pushEvent( inp::HardwareInputEvent::makeGamepadConnected(
		99u, 0x054Cu, 0x0CE6u, "DualSense Wireless Controller", "Sony", 0u, 0.0 ) ) );
	(void)hub.update( 0.0, kDt60, 0.0f );

	core::ConfigRegistry reg{};
	ch::CharacterControllerOrchestrator orch{};
	CHECK( bool( orch.initialize( reg, ch::CharacterArchetypeProfile::kineticParkourRunner() ) ) );

	ch::LadderDescriptor lad{};
	lad.ladderId = 9901u;
	lad.bottomCenterCm = V3{ 280.0f, 240.0f, 0.0f };
	lad.topCenterCm = V3{ 280.0f, 240.0f, 210.0f };
	lad.faceNormal = V3{ -1.0f, 0.0f, 0.0f };
	CHECK( orch.traversalDetector().registerLadder( lad ) );

	ch::GrappleAnchor grap{};
	grap.id = 9902u;
	grap.worldPosCm = V3{ 300.0f, 0.0f, 650.0f };
	CHECK( orch.kineticFlow().registerGrappleAnchor( grap ) );

	ch::ZiplineCable zip{};
	zip.id = 9903u;
	zip.startPosCm = V3{ 100.0f, -200.0f, 550.0f };
	zip.endPosCm = V3{ 700.0f, -200.0f, 380.0f };
	CHECK( orch.kineticFlow().registerZipline( zip ) );

	orch.reset( V3{ 0.0f, 0.0f, 0.0f }, 0.0f, true, true );

	std::array<ch::TargetCandidate, 2> targets{};
	targets[0].entityId = 501u;
	targets[0].worldPosCm = V3{ 350.0f, 60.0f, 0.0f };
	targets[0].focusPointCm = V3{ 350.0f, 60.0f, 120.0f };
	targets[0].velocityCmS = V3{ 0.0f, 50.0f, 0.0f };
	targets[0].threatWeight01 = 0.7f;
	targets[0].isHostile = true;
	targets[0].isTargetingMe = true;
	targets[0].isAlive = true;

	targets[1].entityId = 502u;
	targets[1].worldPosCm = V3{ 320.0f, -80.0f, 0.0f };
	targets[1].focusPointCm = V3{ 320.0f, -80.0f, 120.0f };
	targets[1].threatWeight01 = 0.5f;
	targets[1].isHostile = true;
	targets[1].isTelegraphingAttack = true;
	targets[1].isAlive = true;

	std::array<float, 64> hapticL{};
	std::array<float, 64> hapticR{};

	auto runIntegratedTick = [&]( uint32_t stepIdx, double nowSec ) noexcept -> bool {
		inp::GamepadHardwareState gp{};
		gp.deviceId = 99u;
		const float phase = static_cast<float>( stepIdx % 120u ) * ( 2.0f * kPi / 120.0f );
		gp.leftStickRaw = V2{ 0.5f * std::sin( phase ), 0.9f * std::cos( phase ) };
		gp.rightStickRaw = V2{ 0.2f * std::cos( phase ), 0.0f };
		gp.leftTriggerRaw = ( ( stepIdx % 60u ) < 15u ) ? 0.85f : 0.0f;
		gp.rightTriggerRaw = ( ( stepIdx % 90u ) < 20u ) ? 0.75f : 0.0f;
		gp.gyroRadPerSec = V3{ 0.1f * std::sin( phase ), 0.4f * std::cos( phase ), 0.0f };
		uint32_t mask = 0u;
		if ( stepIdx % 45u == 5u ) {
			mask |= inp::extendedGamepadBit( inp::ExtendedGamepadButton::South );
		}
		if ( stepIdx % 70u == 10u ) {
			mask |= inp::extendedGamepadBit( inp::ExtendedGamepadButton::LeftBumper );
		}
		if ( stepIdx % 110u == 20u ) {
			mask |= inp::extendedGamepadBit( inp::ExtendedGamepadButton::RightStickClick );
		}
		if ( stepIdx % 55u == 30u ) {
			mask |= inp::extendedGamepadBit( inp::ExtendedGamepadButton::East );
		}
		gp.buttonsMask = mask;

		const bool pushed = hub.pushEvent( inp::HardwareInputEvent::makeGamepadStateUpdate( gp, nowSec ) );
		const auto intent = hub.update( nowSec, kDt60, 0.0f, ch::HandAvailability::BothFree,
										orch.lastResult().attention.lockOnActive );
		const auto& ext = hub.extendedControlSignals();

		ch::CharacterTickContext ctx{};
		ctx.targets = std::span<const ch::TargetCandidate>( targets );
		ctx.braceLeft01 = ext.braceLeft01;
		ctx.braceRight01 = ext.braceRight01;
		ctx.slidePressed = ext.slidePressed;
		ctx.quickTurn180Pressed = ext.quickTurn180Pressed;
		ctx.grapplePressed = ext.grapplePressed;
		ctx.grappleHeld = ext.grappleHeld;
		ctx.glideHeld = ext.glideHeld;
		ctx.verticalAxis = ext.verticalAxis;

		const auto& tickRes = orch.tick( world, intent, ctx, kDt60 );
		if ( stepIdx % 70u == 11u ) {
			(void)orch.applyIncomingHit( 25.0f );
		}

		hub.submitHaptics( tickRes.haptics );
		hub.renderHapticAudioBlock( hapticL, hapticR );
		inp::ControllerHapticOutput consumed{};
		(void)hub.consumePendingHaptics( consumed );
		return pushed && std::isfinite( tickRes.movement.feetPositionCm.x ) &&
			   std::isfinite( tickRes.physiology.heartRateBpm );
	};

	// 10 warmup ticks before engaging zero-allocation gate
	double simTime = 1.0;
	for ( uint32_t w = 0u; w < 10u; ++w ) {
		simTime += static_cast<double>( kDt60 );
		CHECK( runIntegratedTick( w, simTime ) );
	}

	// Strict zero-allocation window across 1,000 continuous full-stack ticks!
	bool allTicksOk = true;
	uint64_t steadyAllocs = UINT64_MAX;
	{
		ScopedZeroAllocProbe probe{};
		for ( uint32_t i = 0u; i < 1000u; ++i ) {
			simTime += static_cast<double>( kDt60 );
			if ( !runIntegratedTick( i + 10u, simTime ) ) {
				allTicksOk = false;
			}
		}
		steadyAllocs = probe.allocations();
	}

	metrics.steadyStateAllocs = steadyAllocs;
	CHECK( allTicksOk );
	CHECK( steadyAllocs == 0ull );
	CHECK( orch.lastResult().tickIndex >= 1010u );

	std::printf( "[PASS 11] Strict Zero-Steady-State-Allocation Proof (1,000 continuous ticks -> %llu allocs)\n",
				 static_cast<unsigned long long>( steadyAllocs ) );
}

} // namespace

// ============================================================================
// TEST 12: Clean Summary & Exit Code
// ============================================================================

int main() {
	TestSummaryMetrics metrics{};

	const LoadedConfigs cfgs = test1StrictConfigLoading();
	test2CoreMovementController( cfgs.movement );
	test3TraversalDetectorAndWarp( cfgs.traversal, cfgs.movement, metrics );
	test4ParkourAgencyAndTimingGrades( cfgs.kinetic, cfgs.traversal );
	test5ExtendedMovementModes( cfgs.kinetic, cfgs.movement );
	test6LoadBalanceAndFooting( cfgs.kinetic, metrics );
	test7OrchestratorPlayerNpcCombatAndRest();
	test8SingleExertionAuthorityAndSerialization( metrics );
	test9DynamicRigidBodyPushCoupling( metrics );
	test10FullHardwarePlayerInputStack( cfgs.inputHub );
	test11ZeroSteadyStateAllocationProof( cfgs.inputHub, metrics );

	std::printf( "\n=== CharacterControllerAndPlayerInputTest Summary ===\n"
				 "  Vault bisected thickness : %.2f cm (expected 55.00 cm)\n"
				 "  Vault palm IK residual   : %.4f mm (< 0.50 mm)\n"
				 "  Load-balance lateral tilt: %.3f rad (unbraced) -> %.3f rad (braced)\n"
				 "  Sustained effort peak HR : %.1f bpm\n"
				 "  Dynamic crate push shift : +%.1f cm\n"
				 "  1,000-tick steady allocs : %llu\n"
				 "  Total assertion failures : %d\n",
				 metrics.vaultThicknessCm, metrics.vaultHandErrMm, metrics.unbracedTiltRad,
				 metrics.bracedTiltRad, metrics.peakHeartRateBpm, metrics.rigidCrateShiftCm,
				 static_cast<unsigned long long>( metrics.steadyStateAllocs ), gFailures );

	if ( gFailures != 0 ) {
		std::fprintf( stderr, "CharacterControllerAndPlayerInputTest FAILED (%d failure(s)).\n", gFailures );
		return 1;
	}
	std::printf( "[PASS 12] CharacterControllerAndPlayerInputTest ALL 12 SUITES PASSED!\n" );
	return 0;
}
