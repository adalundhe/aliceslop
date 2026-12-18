#include "Engine/Combat/ActionTimeline.hpp"
#include "Engine/Combat/CombatInspector.hpp"
#include "Engine/Combat/PartBreakSystem.hpp"
#include "Engine/Combat/PostureAndClash.hpp"
#include "Engine/Core/AllCoreRuntime.hpp"
#include "Engine/Core/Config.hpp"
#include "Engine/Core/EventBus.hpp"
#include "Engine/Gameplay/AbilitySystem.hpp"
#include "Engine/Gameplay/GameplayFramework.hpp"
#include "Engine/Input/InputActionSystem.hpp"
#include "Engine/Materials/MaterialTraits.hpp"
#include "Engine/Physics/Ragdoll/ArticulatedRagdoll.hpp"
#include "Engine/Physics/Rigid/ParallelSolver.hpp"
#include "Engine/Telemetry/DebugDraw.hpp"
#include "Engine/UI/UiEngine.hpp"
#include "Engine/VFX/GpuVfx.hpp"

#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>
#include <string>
#include <vector>

// ============================================================================
// Test-Only Zero-Allocation Guard (tracks normal, array & over-aligned new)
// ============================================================================
namespace {
thread_local bool gTrackHeapAllocs = false;
thread_local uint64_t gHeapAllocCount = 0;

void* allocRaw( std::size_t size, std::size_t alignment ) {
	if ( gTrackHeapAllocs )
		++gHeapAllocCount;
	const std::size_t req = size ? size : 1u;
	if ( alignment <= alignof( std::max_align_t ) ) {
		if ( void* p = std::malloc( req ) )
			return p;
		throw std::bad_alloc();
	}
	const std::size_t effAlign = alignment < sizeof( void* ) ? sizeof( void* ) : alignment;
	void* p = nullptr;
	if ( posix_memalign( &p, effAlign, req ) != 0 || !p )
		throw std::bad_alloc();
	return p;
}
} // namespace

void* operator new( std::size_t size ) {
	return allocRaw( size, alignof( std::max_align_t ) );
}
void* operator new[]( std::size_t size ) {
	return allocRaw( size, alignof( std::max_align_t ) );
}
void* operator new( std::size_t size, std::align_val_t al ) {
	return allocRaw( size, static_cast<std::size_t>( al ) );
}
void* operator new[]( std::size_t size, std::align_val_t al ) {
	return allocRaw( size, static_cast<std::size_t>( al ) );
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

namespace {

using namespace engine::combat;
using namespace engine::gameplay;
using namespace engine::gameplay::literals;
using engine::core::ConfigRegistry;
using engine::core::Uuid;
using engine::core::V3;
using engine::core::V4;
using engine::ecs::Entity;
using engine::events::EventBus;
using engine::events::EventCursor;
using engine::events::EventRuntime;
using engine::input::ActionBinding;
using engine::input::ActionId;
using engine::input::ContextPolicy;
using engine::input::InputActionSystem;
using engine::input::InputBindingProfile;
using engine::input::InputSource;
using engine::input::KeyCode;
using engine::input::RawInputSnapshot;
using engine::input::StandardContext;
using engine::input::TriggerKind;
using engine::materials::MaterialLibrary;
using engine::physics::collision::ConvexShape;
using engine::physics::collision::Transform;
using engine::physics::ragdoll::ArticulatedRig;
using engine::physics::ragdoll::BoneDef;
using engine::physics::rigid::ParallelPhysicsWorld;
using engine::telemetry::DebugDraw;

#define ORRA_CHECK( expr )                                                                                     \
	do {                                                                                                       \
		if ( !( expr ) ) {                                                                                     \
			std::fprintf( stderr, "[FAIL] %s:%d: check failed: %s\n", __FILE__, __LINE__, #expr );             \
			std::abort();                                                                                      \
		}                                                                                                      \
	} while ( 0 )

struct ZeroAllocScope {
	uint64_t startAllocs = 0;
	bool prevTrack = false;

	ZeroAllocScope() noexcept : startAllocs( gHeapAllocCount ), prevTrack( gTrackHeapAllocs ) {
		gTrackHeapAllocs = true;
	}
	~ZeroAllocScope() noexcept { gTrackHeapAllocs = prevTrack; }

	uint64_t allocations() const noexcept { return gHeapAllocCount - startAllocs; }
};

Uuid makeUuid( uint8_t seed ) noexcept {
	Uuid u{};
	for ( size_t i = 0u; i < 16u; ++i )
		u.bytes[i] = uint8_t( ( seed * 37u + i * 19u + 5u ) & 0xFFu );
	return u;
}

V4 quatFromYaw( float yawRad ) noexcept {
	const float h = 0.5f * yawRad;
	return V4{ 0.f, 0.f, std::sin( h ), std::cos( h ) };
}

// ============================================================================
// 0. Memory Budget Verification (10x+ Less Memory Than UE 5.9 GAS+Montage+Chaos)
// ============================================================================
void testMemoryFootprint() {
	const size_t timelineB = sizeof( ActionTimelineInstance );
	const size_t postureB = sizeof( PostureState );
	const size_t hitstopB = sizeof( LocalTimeDilationState );
	const size_t abilityCompB = sizeof( AbilityComponent );
	const size_t activeEffB = sizeof( ActiveGameplayEffect );
	const size_t grantedAbB = sizeof( AbilityInstanceSlot );
	const size_t partAsmB = sizeof( PartBreakAssembly );
	const size_t partInstB = sizeof( ArmorPartInstance );
	const size_t inspFrameB = sizeof( CombatFrameSnapshot );

	const size_t coreCombatantB = timelineB + postureB + hitstopB + abilityCompB;
	const size_t armoredBossB = coreCombatantB + partAsmB;

	CombatTimelineRecorder rec{};
	const size_t ringBytes = rec.memoryBytes();

	// Enforce 10x+ smaller footprints than UE 5.9 (~24-48 KiB/combatant, ~1000 B/effect, ~4-8 KiB/frame):
	ORRA_CHECK( coreCombatantB <= 1600u );
	ORRA_CHECK( activeEffB == 48u );
	ORRA_CHECK( grantedAbB == 8u );
	ORRA_CHECK( partAsmB <= 2048u );
	ORRA_CHECK( inspFrameB <= 368u );
	ORRA_CHECK( ringBytes <= 96u * 1024u );

	std::printf(
		"[MEM] bytes/combatant (ActionTimeline=%zu + Posture=%zu + Hitstop=%zu + AbilityComp=%zu) = %zu B\n",
		timelineB, postureB, hitstopB, abilityCompB, coreCombatantB );
	std::printf( "[MEM] bytes/armored-boss (core + 16-part PartBreakAssembly=%zu B, %zu B/part) = %zu B\n",
				 partAsmB, partInstB, armoredBossB );
	std::printf(
		"[MEM] bytes/active-ability: granted_slot=%zu B | active_effect=%zu B (shared AbilityCatalog!)\n",
		grantedAbB, activeEffB );
	std::printf( "[MEM] bytes/inspector-frame: %zu B/frame | ring (%zu frames) = %zu B (%.1f KiB)\n",
				 inspFrameB, rec.capacity(), ringBytes, double( ringBytes ) / 1024.0 );
}

// ============================================================================
// 1. Mirrored Config Strict Validation & Data-Driven Move Parsing
// ============================================================================
void testConfigs() {
	ConfigRegistry reg;

	auto c1 = ActionTimelineConfig::loadDefaultConfig( reg );
	ORRA_CHECK( c1 && c1.value()->nominalFps == 60u && c1.value()->defaultSweepSubsteps == 8u );

	auto c2 = PostureAndClashConfig::loadDefaultConfig( reg );
	ORRA_CHECK( c2 && std::fabs( c2.value()->riposteDamageMultiplier - 2.4f ) < 1e-4f );

	auto c3 = PartBreakSystemConfig::loadDefaultConfig( reg );
	ORRA_CHECK( c3 && c3.value()->maxPartsPerAssembly == 16u );

	auto c4 = AbilitySystemConfig::loadDefaultConfig( reg );
	ORRA_CHECK( c4 && std::fabs( c4.value()->oilFireDamageMultiplier - 2.4f ) < 1e-4f );
	ORRA_CHECK( c4.value()->maxActiveEffectsPerActor == 16u );

	auto c5 = CombatInspectorConfig::loadDefaultConfig( reg );
	ORRA_CHECK( c5 && c5.value()->ringCapacityFrames == 240u );

	// Negative control: unknown key must fail loudly under finishStrict()!
	auto badJson = engine::core::parseConfigJson( R"({
		"schema_version": 1,
		"nominal_fps": 60,
		"default_sweep_substeps": 8,
		"default_input_buffer_sec": 0.16,
		"default_max_stride_stretch": 1.35,
		"default_min_stride_scale": 0.55,
		"default_max_warp_yaw_rate_rad_s": 9.0,
		"default_max_warp_slope_deg": 38.0,
		"default_max_warp_distance_cm": 240.0,
		"default_min_contact_gap_cm": 55.0,
		"default_hit_confirm_cancel_bonus_frames": 2.0,
		"typo_unexpected_key": 42
	})",
												  "<negative-test>" );
	ORRA_CHECK( badJson );
	auto badCfg = ActionTimelineConfig::fromConfig( badJson.value().asObject(), "<negative-test>" );
	ORRA_CHECK( !badCfg && badCfg.error().code == engine::core::ConfigErrorCode::UnknownKey );

	// Data-driven JSON move parsing test.
	auto moveJson = engine::core::parseConfigJson( R"({
		"schema_version": 1,
		"move_id": 7,
		"name": "JsonSlash",
		"fps": 60,
		"total_frames": 24,
		"authored_root_motion_cm": 65.0,
		"authored_reach_cm": 135.0,
		"allow_instant_startup": false,
		"exertion": {
			"startup_cost": 0.05,
			"active_cost_per_sec": 0.15,
			"whiff_penalty": 0.03,
			"recovery_breath_rate": 0.06,
			"curve_keys": [0.3, 1.0, 0.5, 0.1]
		},
		"windows": [
			{"kind": "windup", "start_frame": 0, "end_frame": 7, "profile_index": 0, "channel_mask": 1, "intensity": 1.0},
			{"kind": "active_hitbox", "start_frame": 7, "end_frame": 12, "profile_index": 0, "channel_mask": 1, "intensity": 1.0},
			{"kind": "cancel_branch", "start_frame": 14, "end_frame": 22, "profile_index": 0, "channel_mask": 3, "intensity": 1.0},
			{"kind": "recovery", "start_frame": 12, "end_frame": 24, "profile_index": 0, "channel_mask": 1, "intensity": 1.0}
		],
		"strike_profiles": [
			{
				"modality": 0,
				"preferred_zone": 2,
				"base_damage": 32.0,
				"posture_damage": 24.0,
				"poise_damage": 20.0,
				"impact_vel_mps": 12.0,
				"tangential_draw_mps": 3.0,
				"hit_impulse_ns": 25.0,
				"hitstop_frames": 4,
				"hitstun_frames": 14,
				"blockstun_frames": 8,
				"capsule_radius_cm": 5.5,
				"unblockable": false,
				"undodgeable": false
			}
		],
		"branches": [
			{
				"input_action_id": 1,
				"input_tag": "Input.Attack.Light",
				"cancel_channel_mask": 1,
				"next_move_id": 8,
				"priority": 2,
				"require_hit_confirm": false,
				"require_parry_confirm": false,
				"min_arm_capacity_01": 0.1
			}
		]
	})",
												   "<move-json>" );
	ORRA_CHECK( moveJson );
	auto parsedMove = ActionMoveData::fromConfig( moveJson.value().asObject(), "<move-json>" );
	ORRA_CHECK( parsedMove );
	ORRA_CHECK( parsedMove.value().moveId == 7u && parsedMove.value().moveName() == "JsonSlash" );
	ORRA_CHECK( parsedMove.value().windowCount == 4u && parsedMove.value().branchCount == 1u );
	std::printf( "[PASS] Mirrored configs (5/5 strict + negative control + JSON move authoring)\n" );
}

// ============================================================================
// 2. ActionTimeline: Combo Branching, Input Buffering, Warping & Swept Hitbox
// ============================================================================
void testActionTimeline() {
	constexpr ActionId kActLight = 1u;
	constexpr ActionId kActHeavy = 2u;
	constexpr ActionId kActParry = 3u;

	MoveStrikeProfile lightStrike{};
	lightStrike.baseDamage = 26.f;
	lightStrike.postureDamage = 20.f;
	lightStrike.hitstunFrames = 14u;
	lightStrike.blockstunFrames = 8u;
	lightStrike.capsuleRadiusCm = 2.0f;

	MoveStrikeProfile heavyStrike = lightStrike;
	heavyStrike.baseDamage = 48.f;
	heavyStrike.postureDamage = 42.f;

	MotionWarpWindow warpWin{};
	warpWin.frames = FrameSpan{ 2u, 10u };
	warpWin.maxStrideStretch = 1.35f;
	warpWin.minStrideScale = 0.55f;
	warpWin.maxYawRateRadS = 9.0f;
	warpWin.maxSlopeDeg = 38.0f;
	warpWin.desiredStopDistCm = 80.0f;
	warpWin.maxEngageDistCm = 240.0f;

	ActionMoveSet moveSet;
	auto m1 = ActionMoveBuilder( 1u, "LightSlash1", 26u, 60u )
				  .windup( 0u, 7u )
				  .activeHitbox( 7u, 12u, 0u )
				  .cancelBranch( 14u, 22u, 1u )
				  .cancelBranch( 12u, 22u, 2u )
				  .recovery( 12u, 26u )
				  .strike( lightStrike )
				  .motionWarp( warpWin )
				  .authoredMotion( 80.f, 130.f )
				  .branchOnAction( kActLight, 2u, 2u, 1u, false )
				  .branchOnAction( kActHeavy, 3u, 3u, 2u, true )
				  .branchOnAction( kActParry, 4u, 9u, 3u, false )
				  .buildResource( makeUuid( 1 ) );
	auto m2 = ActionMoveBuilder( 2u, "LightSlash2", 28u, 60u )
				  .windup( 0u, 8u )
				  .activeHitbox( 8u, 13u, 0u )
				  .recovery( 13u, 28u )
				  .strike( lightStrike )
				  .authoredMotion( 70.f, 130.f )
				  .buildResource( makeUuid( 2 ) );
	auto m3 = ActionMoveBuilder( 3u, "HitConfirmFinisher", 34u, 60u )
				  .windup( 0u, 10u )
				  .activeHitbox( 10u, 16u, 0u )
				  .hyperArmor( 8u, 18u )
				  .recovery( 16u, 34u )
				  .strike( heavyStrike )
				  .authoredMotion( 100.f, 155.f )
				  .buildResource( makeUuid( 3 ) );
	auto m4 = ActionMoveBuilder( 4u, "QuickDeflect", 20u, 60u )
				  .parryDeflect( 1u, 6u )
				  .guard( 1u, 14u )
				  .recovery( 14u, 20u )
				  .buildResource( makeUuid( 4 ) );

	ORRA_CHECK( moveSet.registerMove( std::move( m1 ) ) );
	ORRA_CHECK( moveSet.registerMove( std::move( m2 ) ) );
	ORRA_CHECK( moveSet.registerMove( std::move( m3 ) ) );
	ORRA_CHECK( moveSet.registerMove( std::move( m4 ) ) );

	InputBindingProfile profile{};
	auto* ctx = profile.addContext( static_cast<uint16_t>( StandardContext::Gameplay ), 100,
									ContextPolicy::ConsumeBoundInputs );
	ctx->addBinding(
		{ kActLight, TriggerKind::Pressed, InputSource::key( KeyCode::E ), {}, 0.f, 0.16f, 2u, true } );
	ctx->addBinding(
		{ kActHeavy, TriggerKind::Pressed, InputSource::key( KeyCode::R ), {}, 0.f, 0.16f, 3u, true } );
	ctx->addBinding(
		{ kActParry, TriggerKind::Pressed, InputSource::key( KeyCode::Q ), {}, 0.f, 0.16f, 9u, true } );
	InputActionSystem inputSys;
	inputSys.setProfile( profile );
	inputSys.pushContext( static_cast<uint16_t>( StandardContext::Gameplay ) );

	const std::array<ActionId, 3> watched{ kActLight, kActHeavy, kActParry };
	const std::array<uint8_t, 3> prios{ 2u, 3u, 9u };

	// Test A: Buffered Light input pressed on step 10 triggers on EXACT first legal frame (frame 14)!
	ActionTimelineInstance tl;
	ORRA_CHECK( tl.startMove( 1u, moveSet ) );
	const float dt60 = 1.f / 60.f;
	uint32_t branchedAtPrevFrame = 0u;
	bool branched = false;
	{
		ZeroAllocScope guard;
		for ( uint32_t step = 0u; step < 25u; ++step ) {
			RawInputSnapshot raw{};
			if ( step == 10u )
				raw.setKey( KeyCode::E, true );
			inputSys.update( raw, dt60 );
			tl.buffer().ingestFromInputSystem( inputSys, watched, prios, 0.16f );
			const uint32_t frameBefore = tl.currentFrame();
			const auto res = tl.step( dt60, 1.0f, moveSet );
			if ( res.branchedToNewMove ) {
				branched = true;
				branchedAtPrevFrame = frameBefore;
				ORRA_CHECK( res.currentMoveId == 2u );
				break;
			}
			ORRA_CHECK( frameBefore < 14u );
		}
		ORRA_CHECK( guard.allocations() == 0u );
	}
	ORRA_CHECK( branched && branchedAtPrevFrame == 13u );

	// Test B: Hit-confirm cancel gating (Negative Control vs Confirmed)!
	ORRA_CHECK( tl.startMove( 1u, moveSet ) );
	tl.buffer().clear();
	bool hitConfirmBranchedOnWhiff = false;
	for ( uint32_t step = 0u; step < 20u; ++step ) {
		if ( step == 9u )
			tl.buffer().pushAction( kActHeavy, 0.25f, 3u );
		const auto res = tl.step( dt60, 1.0f, moveSet );
		if ( res.branchedToNewMove )
			hitConfirmBranchedOnWhiff = true;
	}
	ORRA_CHECK( !hitConfirmBranchedOnWhiff );

	ORRA_CHECK( tl.startMove( 1u, moveSet ) );
	tl.buffer().clear();
	bool hitConfirmBranchedOnHit = false;
	uint32_t hitConfirmStep = 0u;
	for ( uint32_t step = 0u; step < 20u; ++step ) {
		if ( step == 8u )
			tl.notifyHitConfirmed();
		if ( step == 9u )
			tl.buffer().pushAction( kActHeavy, 0.25f, 3u );
		const auto res = tl.step( dt60, 1.0f, moveSet );
		if ( res.branchedToNewMove && res.currentMoveId == 3u ) {
			hitConfirmBranchedOnHit = true;
			hitConfirmStep = step;
			break;
		}
	}
	ORRA_CHECK( hitConfirmBranchedOnHit && hitConfirmStep == 11u );

	// Test C: Priority resolution — Parry (prio 9) wins over Light (prio 2)!
	ORRA_CHECK( tl.startMove( 1u, moveSet ) );
	tl.buffer().clear();
	tl.buffer().pushAction( kActLight, 0.30f, 2u );
	tl.buffer().pushAction( kActParry, 0.30f, 9u );
	uint32_t chosenMove = kInvalidMoveId;
	for ( uint32_t step = 0u; step < 20u; ++step ) {
		const auto res = tl.step( dt60, 1.0f, moveSet );
		if ( res.branchedToNewMove ) {
			chosenMove = res.currentMoveId;
			break;
		}
	}
	ORRA_CHECK( chosenMove == 4u );

	// Test D: Motion Warping clamps (stride stretch, zero-motion anti-skating, slope, distance)!
	{
		ZeroAllocScope guard;
		MotionWarpQuery q{};
		q.actorPosCm = { 0.f, 0.f, 0.f };
		q.actorYawRad = 0.f;
		q.authoredRootDeltaCm = { 10.f, 0.f, 0.f };
		q.targetPosCm = { 195.f, 15.f, 0.f };
		q.hasTarget = true;
		q.groundNormal = { 0.f, 0.f, 1.f };
		q.remainingWarpSec = 8.f / 60.f;
		q.dtSec = dt60;
		const auto rClamp = evaluateMotionWarp( warpWin, q );
		ORRA_CHECK( rClamp.active && rClamp.strideClamped );
		ORRA_CHECK( std::fabs( rClamp.appliedStrideScale - 1.35f ) < 1e-4f );
		ORRA_CHECK( std::fabs( simd_length( rClamp.warpedRootDeltaCm ) - 13.5f ) < 1e-2f );

		MotionWarpQuery qZero = q;
		qZero.authoredRootDeltaCm = { 0.f, 0.f, 0.f };
		const auto rZero = evaluateMotionWarp( warpWin, qZero );
		ORRA_CHECK( rZero.active && simd_length( rZero.warpedRootDeltaCm ) == 0.f );

		MotionWarpQuery qSlope = q;
		qSlope.groundNormal = safeNormalize( V3{ 0.82f, 0.f, 0.57f } );
		const auto rSlope = evaluateMotionWarp( warpWin, qSlope );
		ORRA_CHECK( rSlope.slopeClamped && std::fabs( rSlope.appliedStrideScale - 1.0f ) < 1e-5f );

		MotionWarpQuery qFar = q;
		qFar.targetPosCm = { 400.f, 0.f, 0.f };
		const auto rFar = evaluateMotionWarp( warpWin, qFar );
		ORRA_CHECK( rFar.distanceClamped && !rFar.active );
		ORRA_CHECK( guard.allocations() == 0u );
	}

	// Test E: Sub-Frame Continuous Swept Weapon Hitbox Anti-Tunneling Test!
	const float bladeLenCm = 95.f;
	const float a0 = -1.04719755f;
	const float a1 = +1.04719755f;
	const WeaponSocketPose wp0{ { 0.f, 0.f, 110.f },
								{ std::cos( a0 ) * bladeLenCm, std::sin( a0 ) * bladeLenCm, 110.f },
								quatFromYaw( a0 ) };
	const WeaponSocketPose wp1{ { 0.f, 0.f, 110.f },
								{ std::cos( a1 ) * bladeLenCm, std::sin( a1 ) * bladeLenCm, 110.f },
								quatFromYaw( a1 ) };

	const Entity targetEnt{ 42u, 1u };
	std::array<HurtboxVolume, 1> thinTargets{ HurtboxVolume{
		targetEnt, 100u, HitZone::Torso, { 65.f, 0.f, 90.f }, { 65.f, 0.f, 130.f }, 1.5f, true } };

	float s0 = 0.f, t0 = 0.f, s1 = 0.f, t1 = 0.f;
	V3 cA{}, cB{};
	const float d2AtStart = sweep_math::closestPointsSegments(
		wp0.hiltPosCm, wp0.tipPosCm, thinTargets[0].segACm, thinTargets[0].segBCm, s0, t0, cA, cB );
	const float d2AtEnd = sweep_math::closestPointsSegments( wp1.hiltPosCm, wp1.tipPosCm, thinTargets[0].segACm,
															 thinTargets[0].segBCm, s1, t1, cA, cB );
	const float sumR = lightStrike.capsuleRadiusCm + thinTargets[0].radiusCm;
	ORRA_CHECK( d2AtStart > sumR * sumR && d2AtEnd > sumR * sumR );

	SwingHitImmunity<kMaxSwingImmunityEntries> immunity{};
	std::array<SweptHitResult, 8> hits{};
	size_t nHits = 0u;
	size_t nRepeatHits = 0u;
	{
		ZeroAllocScope guard;
		nHits = sweepWeaponHitbox( wp0, wp1, lightStrike, dt60, thinTargets, immunity, hits, 8u );
		nRepeatHits = sweepWeaponHitbox( wp0, wp1, lightStrike, dt60, thinTargets, immunity, hits, 8u );
		ORRA_CHECK( guard.allocations() == 0u );
	}
	ORRA_CHECK( nHits == 1u && nRepeatHits == 0u );
	ORRA_CHECK( hits[0].targetEntity == targetEnt && hits[0].partId == 100u );
	ORRA_CHECK( hits[0].toi > 0.35f && hits[0].toi < 0.65f );
	ORRA_CHECK( hits[0].bladeFraction01 > 0.55f && hits[0].bladeFraction01 < 0.80f );

	MoveStrikeProfile obbStrike = lightStrike;
	obbStrike.volumeShape = HitVolumeShape::OBB;
	obbStrike.obbHalfExtentsCm = V3{ 48.f, 4.f, 4.f };
	immunity.clear();
	ORRA_CHECK( sweepWeaponHitbox( wp0, wp1, obbStrike, dt60, thinTargets, immunity, hits, 12u ) == 1u );

	std::printf( "[PASS] ActionTimeline (combo/buffer/hit-confirm/warp-clamps/anti-tunneling swept hitboxes, 0 "
				 "allocs)\n" );
}

// ============================================================================
// 3. PostureAndClash: Deflect, Guard-Break, Riposte, Clash, Ragdoll & Hitstop
// ============================================================================
void testPostureAndClash() {
	PostureAndClashSolver solver{};
	PostureAndClashConfig cfg{};
	EventBus bus;
	preRegisterPostureEvents( bus );
	EventCursor<PerfectDeflectEvent> deflectCur{};

	const Entity eAtk{ 1u, 1u };
	const Entity eDef{ 2u, 1u };
	const ArmorTissueStack armor = ArmorTissueStack::mailAndGambeson();
	const EnvironmentContactContext env{};
	const StylizationProfile style = StylizationProfile::cinematicAction();

	StrikeInput strike{};
	strike.attacker = eAtk;
	strike.modality = HitModality::Cut;
	strike.hitZone = HitZone::Torso;
	strike.worldPosCm = { 100.f, 0.f, 120.f };
	strike.impactNormal = { -1.f, 0.f, 0.f };
	strike.incomingVelMps = { 13.5f, 0.f, 0.f };
	strike.bladeEdgeDir = { 1.f, 0.f, 0.f };
	strike.weapon = WeaponProfile::longsword();

	// Test A: Negative control — flanking strike outside directional guard arc bypasses guard!
	PostureState atk{ eAtk };
	PostureState def{ eDef };
	LocalTimeDilationState atkHs{}, defHs{};
	def.setGuarding( true );
	def.setGuardForward( { 0.f, 1.f, 0.f } );
	def.guardArcHalfAngleRad = 0.85f;
	{
		ZeroAllocScope guard;
		auto flankRes = solver.resolveExchange( atk, atkHs, def, defHs, strike, armor, env, 0.65f,
												WeaponProfile::armingSword(), style, cfg );
		ORRA_CHECK( flankRes && flankRes.value().bypassedGuardArc );
		ORRA_CHECK( flankRes.value().strikeRes.defense == DefenseOutcome::Unblocked );
		ORRA_CHECK( flankRes.value().appliedHpDamage > 0.f );
		ORRA_CHECK( guard.allocations() == 0u );
	}

	// Test B: Perfect Deflect — 0 HP damage, never guard-breaks defender at 98.5% posture!
	atk = PostureState{ eAtk };
	def = PostureState{ eDef };
	atkHs.clear();
	defHs.clear();
	def.setGuarding( true );
	def.setParryWindowActive( true );
	def.setGuardForward( { -1.f, 0.f, 0.f } );
	def.guardRaisedElapsedSec = 0.02f;
	def.postureDamage = 98.5f;
	auto deflectRes = solver.resolveExchange( atk, atkHs, def, defHs, strike, armor, env, 0.65f,
											  WeaponProfile::armingSword(), style, cfg );
	ORRA_CHECK( deflectRes && deflectRes.value().strikeRes.defense == DefenseOutcome::PerfectDeflect );
	ORRA_CHECK( deflectRes.value().appliedHpDamage == 0.f && !def.isGuardBroken() &&
				def.consecutiveDeflects == 1u );
	ORRA_CHECK( deflectRes.value().appliedAttackerPosture > 40.f );
	ORRA_CHECK( atkHs.isActive() && defHs.isActive() && atkHs.pairContactId == defHs.pairContactId );

	EventRuntime rt{ &bus, 1000ull, 0u };
	ORRA_CHECK( bool( emitExchangeEventsEffect( eAtk, eDef, strike.worldPosCm, deflectRes.value(),
												def.consecutiveDeflects, cfg )
						  .run( rt ) ) );
	bus.flush( []( engine::events::DomainId, engine::events::SimTimeNs ) {} );
	auto defSlice = bus.drain( deflectCur );
	ORRA_CHECK( defSlice.size() == 1u && defSlice[0].payload.consecutiveDeflects == 1u );

	// Test C: Guard-Break -> Riposte/Critical Window -> Riposte + ArticulatedRagdoll additive recoil!
	atk = PostureState{ eAtk };
	def = PostureState{ eDef };
	atkHs.clear();
	defHs.clear();
	def.setGuarding( true );
	def.setGuardForward( { -1.f, 0.f, 0.f } );
	def.guardRaisedElapsedSec = 0.45f;
	def.postureDamage = 88.0f;
	auto gbRes = solver.resolveExchange( atk, atkHs, def, defHs, strike, armor, env, 0.88f,
										 WeaponProfile::armingSword(), style, cfg );
	ORRA_CHECK( gbRes && gbRes.value().defenderPostureBroken && def.isRiposteVulnerable() );

	ParallelPhysicsWorld physWorld;
	ArticulatedRig rig{};
	std::array<BoneDef, 3> bDefs{};
	bDefs[0].boneIndex = 0u;
	bDefs[0].parentBone = -1;
	bDefs[0].massKg = 14.f;
	bDefs[1].boneIndex = 1u;
	bDefs[1].parentBone = 0;
	bDefs[1].massKg = 12.f;
	bDefs[2].boneIndex = 2u;
	bDefs[2].parentBone = 1;
	bDefs[2].massKg = 10.f;
	std::array<Transform, 3> bPoses{ Transform{ { 100.f, 0.f, 95.f }, { 0.f, 0.f, 0.f, 1.f } },
									 Transform{ { 100.f, 0.f, 115.f }, { 0.f, 0.f, 0.f, 1.f } },
									 Transform{ { 100.f, 0.f, 132.f }, { 0.f, 0.f, 0.f, 1.f } } };
	rig.build( physWorld, bDefs, bPoses );
	const auto ragRep = gbRes.value().defenderRecoil.applyToRig( rig );
	ORRA_CHECK( ragRep.applied && ragRep.affectedBones == 3 && ragRep.peakRecoilRad > 0.01f );
	rig.stepAdditiveRecoil( 1.f / 60.f );
	ORRA_CHECK( simd_length( rig.bones[2].recoil.posOffsetCm ) > 0.f );

	auto rip =
		solver.executeRiposte( atk, atkHs, def, defHs, 40.f, strike.worldPosCm, { 1.f, 0.f, 0.f }, style, cfg );
	ORRA_CHECK( rip.executed && std::fabs( rip.criticalDamage - 96.f ) < 1e-3f && def.postureDamage == 0.f );

	// Test D: Hyper-Armor resists poise break while normal stance gets staggered!
	PostureState defNormal{ eDef };
	PostureState defHyper{ eDef };
	defNormal.poise = 34.f;
	defHyper.poise = 34.f;
	defHyper.setHyperArmorActive( true );
	auto rNorm = solver.resolveExchange( atk, atkHs, defNormal, defHs, strike, armor, env, 0.65f,
										 WeaponProfile::armingSword(), style, cfg, 38.f );
	auto rHyp = solver.resolveExchange( atk, atkHs, defHyper, defHs, strike, armor, env, 0.65f,
										WeaponProfile::armingSword(), style, cfg, 38.f );
	ORRA_CHECK( rNorm && rNorm.value().defenderPoiseBroken && defNormal.phase == StancePhase::Staggered );
	ORRA_CHECK( rHyp && !rHyp.value().defenderPoiseBroken && defHyper.phase == StancePhase::Neutral );

	// Test E: Mutual Blade Clash (heavy Forte longsword beats light Foible rapier!).
	PostureState pA{ eAtk }, pB{ eDef };
	LocalTimeDilationState hsA{}, hsB{};
	ClashParticipant cpA{ &pA, &hsA, WeaponProfile::longsword(), { 14.f, 0.f, 0.f }, 0.30f, 0.12f };
	ClashParticipant cpB{ &pB, &hsB, WeaponProfile::rapier(), { -10.f, 0.f, 0.f }, 0.90f, 0.13f };
	const auto clash = solver.resolveMutualClash( cpA, cpB, { 50.f, 0.f, 120.f }, style, cfg );
	ORRA_CHECK( clash.outcome == ClashOutcome::SideAWins && clash.postureDamageB > clash.postureDamageA * 2.f );
	ORRA_CHECK( hsA.isActive() && hsB.isActive() && hsA.pairContactId == hsB.pairContactId );

	// Test F: Contact-Local Hitstop Determinism!
	auto runHitstopTrace = [&]() {
		PostureState ps{ eDef };
		LocalTimeDilationState hs{};
		hs.trigger( 0.10f, 0.04f, HitstopCurveKind::SharpFreezeRamp, 77u );
		float totalGlobal = 0.f;
		float totalLocal = 0.f;
		const float dt = 1.f / 60.f;
		for ( int i = 0; i < 12; ++i ) {
			totalGlobal += dt;
			totalLocal += solver.stepActor( ps, hs, dt, cfg );
		}
		ORRA_CHECK( !hs.isActive() && std::fabs( hs.currentScale - 1.0f ) < 1e-6f );
		ORRA_CHECK( std::fabs( totalGlobal - 0.20f ) < 1e-5f );
		ORRA_CHECK( totalLocal < totalGlobal * 0.65f && totalLocal > 0.08f );
		return std::bit_cast<uint32_t>( totalLocal );
	};
	ORRA_CHECK( runHitstopTrace() == runHitstopTrace() );

	std::printf( "[PASS] PostureAndClash (guard arc, perfect deflect, guard-break->riposte, hyper-armor, "
				 "clash, ragdoll recoil, deterministic hitstop)\n" );
}

// ============================================================================
// 4. PartBreakSystem: Multi-Part Armor Break, Velocity Inheritance & 18-Core
// ============================================================================
void testPartBreakSystem() {
	const MaterialLibrary& matLib = MaterialLibrary::defaultTable();
	const engine::materials::MaterialId ironMatId = matLib.findByFabricStockId( engine::materials::StockIron );
	ORRA_CHECK( ironMatId != engine::materials::InvalidMaterialId );

	GameplayTagRegistry tagReg;
	const auto capDiscLauncher = tagReg.registerTag( "Capability.DiscLauncher" ).value();
	const auto tagCoreExposed = tagReg.registerTag( "State.Weakpoint.CoreExposed" ).value();

	GameplayTagContainer bossTags;
	ORRA_CHECK( bossTags.add( tagReg, capDiscLauncher ) );

	EventBus bus;
	preRegisterPartBreakEvents( bus );
	EventCursor<PartDetachedEvent> detachCur{};

	ParallelPhysicsWorld physWorld;
	(void)physWorld.addBody( ConvexShape::makeBox( { 2000.f, 2000.f, 10.f } ), { 0.f, 0.f, -10.f },
							 { 0.f, 0.f, 0.f, 1.f }, 2500.f, true );

	// Author shared immutable PartBreakArchetype ONCE (Decima Resource/Instance split!).
	ArmorPartDef plate{};
	plate.partId = 10u;
	plate.boneIndex = 1u;
	plate.shieldsPartIndex = 1;
	plate.shapeKind = PartShapeKind::OBB;
	plate.localOffsetCm = { 20.f, 0.f, 0.f };
	plate.halfExtentsCm = { 14.f, 18.f, 18.f };
	plate.maxHp = 180.f;
	plate.armorThicknessMm = 6.f;
	plate.materialId = ironMatId;
	plate.massKg = 12.f;
	plate.damageAbsorption01 = 0.75f;
	plate.detachable = true;
	plate.spawnPickupOnDetach = true;
	plate.capabilityTag = capDiscLauncher;
	plate.exposedWeakpointTag = tagCoreExposed;

	ArmorPartDef core{};
	core.partId = 20u;
	core.boneIndex = 1u;
	core.shapeKind = PartShapeKind::Sphere;
	core.localOffsetCm = { 18.f, 0.f, 0.f };
	core.halfExtentsCm = { 12.f, 12.f, 12.f };
	core.maxHp = 500.f;
	core.isWeakpoint = true;
	core.startsOccludedByArmor = true;
	core.detachable = false;
	core.weakpointDamageMultiplier = 2.50f;

	PartBreakArchetype bossArch{};
	ORRA_CHECK( bossArch.addPart( plate ) == 0 );
	ORRA_CHECK( bossArch.addPart( core ) == 1 );

	PartBreakWorld pbWorld;
	const uint32_t archId = pbWorld.registerArchetype( makeUuid( 60 ), bossArch );
	const Entity bossEnt{ 77u, 1u };
	const uint32_t asmId = pbWorld.createAssembly( bossEnt, archId );
	auto& assembly = pbWorld.assembly( asmId );

	const float dt = 1.f / 60.f;
	const float yawRate = 3.0f;
	const V3 rootVel{ 4.0f, 0.f, 0.f };
	for ( int f = 0; f < 5; ++f ) {
		const float t = float( f ) * dt;
		const float yaw = yawRate * t;
		const V3 rootPos{ 400.f * t, 0.f, 150.f };
		const V4 q = quatFromYaw( yaw );
		const std::array<BoneWorldPose, 2> bones{
			BoneWorldPose{ rootPos, q },
			BoneWorldPose{
				rootPos + engine::physics::collision::gjk_math::quatRotate( q, V3{ 0.f, 35.f, 40.f } ), q },
		};
		assembly.updateKinematics( bones, rootPos, rootVel, { 0.f, 0.f, yawRate }, dt );
	}
	// Exact rigid velocity inheritance check: v_part = v_root + omega x r_part!
	const float midYaw = yawRate * 3.5f * dt;
	const V3 rMidM =
		engine::physics::collision::gjk_math::quatRotate( quatFromYaw( midYaw ), V3{ 0.20f, 0.35f, 0.40f } );
	const V3 expectedVelMps = rootVel + simd_cross( V3{ 0.f, 0.f, yawRate }, rMidM );
	ORRA_CHECK( simd_length( assembly.parts[0].worldLinVelMps() - expectedVelMps ) < 0.15f );
	ORRA_CHECK( std::fabs( assembly.parts[0].worldAngVelRadS().z - yawRate ) < 0.15f );
	ORRA_CHECK( assembly.parts[1].occludedByArmor() );

	// Hit 1: armored plate absorbs 75%, core stays occluded!
	const V3 platePos = assembly.parts[0].worldPosCm();
	PartHitQuery hitQ{};
	hitQ.segStartCm = platePos + V3{ 40.f, 0.f, 0.f };
	hitQ.segEndCm = platePos - V3{ 10.f, 0.f, 0.f };
	hitQ.probeRadiusCm = 5.f;
	hitQ.rawDamage = 40.f;
	hitQ.armorTearBonus = 1.6f;
	hitQ.modality = HitModality::Blunt;
	hitQ.weapon = WeaponProfile::warhammer();
	hitQ.hitImpulseNs = { -45.f, 15.f, 20.f };

	const auto h1 = assembly.applySweptHit( hitQ, &matLib, &tagReg, &bossTags, &physWorld, &bus, 1000ull );
	ORRA_CHECK( h1.hit && h1.hitPartId == 10u && !h1.detachedNow && !h1.hitWeakpoint );
	ORRA_CHECK( std::fabs( h1.damageToBody - 10.f ) < 1e-3f && h1.fractureWear01 > 0.f );
	ORRA_CHECK( bossTags.hasTag( capDiscLauncher ) );

	// Hit 2: structural break -> detaches, spawns dynamic rigid body, disables Capability tag, exposes Core!
	hitQ.rawDamage = 120.f;
	const auto h2 = assembly.applySweptHit( hitQ, &matLib, &tagReg, &bossTags, &physWorld, &bus, 2000ull );
	ORRA_CHECK( h2.hit && h2.detachedNow && h2.capabilityDisabled && h2.exposedNewWeakpoint );
	ORRA_CHECK( assembly.parts[0].detached() && !bossTags.hasTag( capDiscLauncher ) &&
				bossTags.hasTag( tagCoreExposed ) );
	ORRA_CHECK( !assembly.parts[1].occludedByArmor() && assembly.parts[1].exposed() );
	ORRA_CHECK( h2.detachedEvent.spawnedBodySlot != engine::physics::rigid::kWorldBodySlot );

	bus.flush( []( engine::events::DomainId, engine::events::SimTimeNs ) {} );
	auto detSlice = bus.drain( detachCur );
	ORRA_CHECK( detSlice.size() == 1u && detSlice[0].payload.partId == 10u &&
				std::fabs( detSlice[0].payload.angularVelRadS[2] ) > 1.5f );

	const uint32_t dynSlot = h2.detachedEvent.spawnedBodySlot;
	const float zBefore = physWorld.storage().posZ[dynSlot];
	for ( int s = 0; s < 15; ++s )
		physWorld.step( dt );
	ORRA_CHECK( std::fabs( physWorld.storage().posZ[dynSlot] - zBefore ) > 1.0f );

	// Hit 3: strikes EXPOSED weakpoint core for 2.5x damage!
	hitQ.rawDamage = 40.f;
	const auto h3 = assembly.applySweptHit( hitQ, &matLib, &tagReg, &bossTags, &physWorld, &bus, 3000ull );
	ORRA_CHECK( h3.hit && h3.hitPartId == 20u && h3.hitWeakpoint &&
				std::fabs( h3.damageToBody - 100.f ) < 1e-3f );

	// 18-Core vs 1-Core bitwise determinism & zero-alloc verification on 512 assemblies sharing ONE archetype!
	PartBreakArchetype quadArch{};
	for ( uint32_t b = 0u; b < 4u; ++b ) {
		ArmorPartDef d = plate;
		d.partId = b;
		d.boneIndex = b;
		d.shieldsPartIndex = -1;
		(void)quadArch.addPart( d );
	}
	PartBreakWorld world1T, world18T;
	const uint32_t aId1 = world1T.registerArchetype( makeUuid( 61 ), quadArch );
	const uint32_t aId18 = world18T.registerArchetype( makeUuid( 61 ), quadArch );

	constexpr size_t kNumAsm = 512u;
	std::vector<std::array<BoneWorldPose, 4>> poseStorage( kNumAsm );
	std::vector<AssemblyKinematicsInput> kinInputs( kNumAsm );
	for ( size_t i = 0u; i < kNumAsm; ++i ) {
		(void)world1T.createAssembly( Entity{ uint32_t( i + 1u ), 1u }, aId1 );
		(void)world18T.createAssembly( Entity{ uint32_t( i + 1u ), 1u }, aId18 );
		for ( uint32_t b = 0u; b < 4u; ++b ) {
			poseStorage[i][b] = BoneWorldPose{ { float( i ) * 5.f, float( b ) * 25.f, 100.f },
											   quatFromYaw( 0.05f * float( i + b ) ) };
		}
		kinInputs[i] = AssemblyKinematicsInput{
			poseStorage[i], { float( i ) * 5.f, 0.f, 0.f }, { 2.f, 0.5f, 0.f }, { 0.f, 0.f, 1.5f } };
	}

	world1T.batchUpdateKinematicsParallel( kinInputs, dt, 1u );
	world18T.batchUpdateKinematicsParallel( kinInputs, dt, 18u );
	{
		ZeroAllocScope guard;
		world1T.batchUpdateKinematicsParallel( kinInputs, dt, 1u );
		world18T.batchUpdateKinematicsParallel( kinInputs, dt, 18u );
		ORRA_CHECK( guard.allocations() == 0u );
	}
	for ( size_t i = 0u; i < kNumAsm; ++i ) {
		const auto& a1 = world1T.assembly( uint32_t( i ) );
		const auto& a18 = world18T.assembly( uint32_t( i ) );
		ORRA_CHECK( std::memcmp( &a1.parts[0], &a18.parts[0], sizeof( ArmorPartInstance ) * 4u ) == 0 );
		ORRA_CHECK( a1.aabbMinX == a18.aabbMinX && a1.aabbMaxZ == a18.aabbMaxZ );
	}

	std::printf( "[PASS] PartBreakSystem (shared archetype, break->dynamic body, tag strip, weakpoint expose, "
				 "1T==18T bitwise, 0 allocs)\n" );
}

// ============================================================================
// 5. AbilitySystem: Shared Catalog, Stacking, Cancellation & Elemental Synergy
// ============================================================================
void testAbilitySystem() {
	constexpr AttributeId kAttrHp = 0u;
	constexpr AttributeId kAttrFocus = 1u;
	constexpr AttributeId kAttrArmor = 2u;

	GameplayTagRegistry reg;
	const auto statusTags = StatusTagBindings::registerDefaults( reg );
	const auto tagStunned = reg.registerTag( "State.Stunned" ).value();
	const auto tagBuffHaste = reg.registerTag( "Buff.Haste" ).value();

	EventBus bus;
	preRegisterAbilityEvents( bus );
	EventCursor<AbilityActivatedEvent> actCur{};
	EventCursor<ElementalSynergyEvent> synCur{};
	EventRuntime rt{ &bus, 1000ull, 0u };

	AbilitySystemConfig cfg{};
	AbilityCatalog catalog;

	GameplayEffectDef shockDef{};
	shockDef.effectId = 1u;
	shockDef.durationPolicy = EffectDurationPolicy::Instant;
	shockDef.element = ElementKind::Shock;
	shockDef.addMod( kAttrHp, ModifierOp::AddFlat, -20.f );
	const uint16_t idxShock = catalog.registerEffect( shockDef );

	GameplayEffectDef fireBurnDef{};
	fireBurnDef.effectId = 2u;
	fireBurnDef.durationPolicy = EffectDurationPolicy::Periodic;
	fireBurnDef.element = ElementKind::Fire;
	fireBurnDef.durationSec = 3.0f;
	fireBurnDef.maxDurationSec = 12.0f;
	fireBurnDef.periodSec = 1.0f;
	fireBurnDef.executePeriodicOnApply = true;
	fireBurnDef.extinguishableByRain = true;
	fireBurnDef.grantedTags.set( statusTags.burning.bit );
	fireBurnDef.addMod( kAttrHp, ModifierOp::AddFlat, -10.f );
	const uint16_t idxFire = catalog.registerEffect( fireBurnDef );

	GameplayEffectDef frostDef{};
	frostDef.effectId = 3u;
	frostDef.durationPolicy = EffectDurationPolicy::Duration;
	frostDef.element = ElementKind::Frost;
	frostDef.durationSec = 5.0f;
	frostDef.grantedTags.set( statusTags.frosted.bit );
	const uint16_t idxFrost = catalog.registerEffect( frostDef );

	GameplayEffectDef bluntDef{};
	bluntDef.effectId = 4u;
	bluntDef.durationPolicy = EffectDurationPolicy::Instant;
	bluntDef.element = ElementKind::Physical;
	bluntDef.addMod( kAttrHp, ModifierOp::AddFlat, -20.f );
	const uint16_t idxBlunt = catalog.registerEffect( bluntDef );

	GameplayEffectDef armorShredDef{};
	armorShredDef.effectId = 50u;
	armorShredDef.durationPolicy = EffectDurationPolicy::Duration;
	armorShredDef.stackingPolicy = StackingPolicy::AggregateByTarget;
	armorShredDef.durationSec = 4.0f;
	armorShredDef.maxStacks = 3u;
	armorShredDef.grantedTags.set( tagBuffHaste.bit );
	armorShredDef.addMod( kAttrArmor, ModifierOp::AddFlat, -15.f, true );
	const uint16_t idxShred = catalog.registerEffect( armorShredDef );

	GameplayEffectDef cleanseDef{};
	cleanseDef.effectId = 99u;
	cleanseDef.durationPolicy = EffectDurationPolicy::Instant;
	cleanseDef.cancelEffectsWithTags.set( tagBuffHaste.bit );
	const uint16_t idxCleanse = catalog.registerEffect( cleanseDef );

	GameplayAbilityDef shredAbility{};
	shredAbility.abilityId = 101u;
	shredAbility.cooldownSec = 1.0f;
	shredAbility.hasAttributeCost = true;
	shredAbility.costAttributeId = kAttrFocus;
	shredAbility.costAmount = 20.f;
	shredAbility.activationBlockedTags.set( tagStunned.bit );
	shredAbility.effectCatalogIndex = idxShred;
	const uint16_t idxShredAb = catalog.registerAbility( shredAbility );

	const Entity eCaster{ 10u, 1u };
	const Entity eTarget{ 20u, 1u };

	// Test A: Wet cloth + Shock amplifies damage by 1.85 * 1.15 = 2.1275x!
	auto runShock = [&]( bool wet ) -> float {
		GameplayTagContainer tTags;
		AttributeSet tAttrs;
		(void)tAttrs.defineAttribute( kAttrHp, 200.f, 0.f, 200.f );
		if ( wet )
			(void)tTags.add( reg, statusTags.wet );
		AbilityComponent targetAb{};
		ElementalEnvironment env{};
		env.surfaceClass = SurfaceMaterialClass::Cloth;
		auto r = targetAb.applyEffect( catalog, idxShock, eCaster, eTarget, reg, tTags, tAttrs, statusTags, env,
									   cfg, &bus, 1000ull );
		ORRA_CHECK( r );
		if ( wet )
			ORRA_CHECK( r.value().synergy.reaction == SynergyReaction::WetShockConduct );
		return 200.f - tAttrs.getBase( kAttrHp );
	};
	ORRA_CHECK( std::fabs( runShock( false ) - 20.f ) < 1e-3f );
	ORRA_CHECK( std::fabs( runShock( true ) - ( 20.f * 1.85f * 1.15f ) ) < 1e-2f );

	// Test B: OilSoaked + Fire -> OilFireIgnition -> Rain extinguishes surface Fire!
	{
		GameplayTagContainer tTags;
		AttributeSet tAttrs;
		(void)tAttrs.defineAttribute( kAttrHp, 300.f, 0.f, 300.f );
		(void)tTags.add( reg, statusTags.oilSoaked );
		AbilityComponent targetAb{};

		ElementalEnvironment dryEnv{};
		dryEnv.surfaceClass = SurfaceMaterialClass::Cloth;
		auto r = targetAb.applyEffect( catalog, idxFire, eCaster, eTarget, reg, tTags, tAttrs, statusTags,
									   dryEnv, cfg, &bus, 2000ull );
		ORRA_CHECK( r && r.value().synergy.reaction == SynergyReaction::OilFireIgnition );
		ORRA_CHECK( !tTags.hasTag( statusTags.oilSoaked ) && tTags.hasTag( statusTags.burning ) );
		ORRA_CHECK( std::fabs( ( 300.f - tAttrs.getBase( kAttrHp ) ) - 24.f ) < 1e-2f );
		const auto* activeBurn = targetAb.findEffectByCatalogIndex( idxFire );
		ORRA_CHECK( activeBurn && std::fabs( activeBurn->remainingSec - 7.0f ) < 1e-3f );

		ElementalEnvironment rainEnv{};
		rainEnv.rainIntensity01 = 0.85f;
		uint32_t totalExtinguished = 0u;
		{
			ZeroAllocScope guard;
			for ( int s = 0; s < 30; ++s )
				totalExtinguished +=
					targetAb.tick( catalog, 0.1f, reg, tTags, tAttrs, statusTags, rainEnv, cfg )
						.fireEffectsExtinguished;
			ORRA_CHECK( guard.allocations() == 0u );
		}
		ORRA_CHECK( totalExtinguished == 1u && targetAb.activeEffectCount() == 0u );
		ORRA_CHECK( !tTags.hasTag( statusTags.burning ) && tTags.hasTag( statusTags.wet ) );
	}

	// Test C: Frost + Wet -> FlashFreeze -> Brittle amplifies Physical hit by 1.45x!
	{
		GameplayTagContainer tTags;
		AttributeSet tAttrs;
		(void)tAttrs.defineAttribute( kAttrHp, 200.f, 0.f, 200.f );
		(void)tTags.add( reg, statusTags.wet );
		AbilityComponent targetAb{};
		ElementalEnvironment env{};
		auto rFrost = targetAb.applyEffect( catalog, idxFrost, eCaster, eTarget, reg, tTags, tAttrs, statusTags,
											env, cfg );
		ORRA_CHECK( rFrost && rFrost.value().synergy.reaction == SynergyReaction::FlashFreeze );
		ORRA_CHECK( tTags.hasTag( statusTags.brittle ) );
		auto rPhys = targetAb.applyEffect( catalog, idxBlunt, eCaster, eTarget, reg, tTags, tAttrs, statusTags,
										   env, cfg );
		ORRA_CHECK( rPhys && rPhys.value().synergy.reaction == SynergyReaction::FrostEmbrittle );
		ORRA_CHECK( std::fabs( ( 200.f - tAttrs.getBase( kAttrHp ) ) - 29.f ) < 1e-2f );
	}

	// Test D: Stacking, Tag Cancellation, Cooldowns, Costs & Pure fx::Effect Activation (0 allocs!).
	{
		GameplayTagContainer casterTags, targetTags;
		AttributeSet casterAttrs, targetAttrs;
		(void)casterAttrs.defineAttribute( kAttrFocus, 50.f, 0.f, 100.f );
		(void)targetAttrs.defineAttribute( kAttrArmor, 100.f, 0.f, 500.f );
		AbilityComponent casterAb{}, targetAb{};
		ORRA_CHECK( casterAb.grantAbility( idxShredAb ) );

		ElementalEnvironment env{};
		{
			ZeroAllocScope guard;
			auto c1 = casterAb
						  .activateAbilityEffect( catalog, 101u, eCaster, eTarget, targetAb, reg, casterTags,
												  casterAttrs, targetTags, targetAttrs, statusTags, env, cfg )
						  .run( rt );
			ORRA_CHECK( c1 && c1.value().effectResult.resultingStacks == 1u );
			ORRA_CHECK( std::fabs( targetAttrs.getCurrent( kAttrArmor, &targetTags ) - 85.f ) < 1e-3f );

			auto cCd = casterAb
						   .activateAbilityEffect( catalog, 101u, eCaster, eTarget, targetAb, reg, casterTags,
												   casterAttrs, targetTags, targetAttrs, statusTags, env, cfg )
						   .run( rt );
			ORRA_CHECK( !cCd && cCd.error() == AbilityError::OnCooldown );

			(void)casterAb.tick( catalog, 1.1f, reg, casterTags, casterAttrs, statusTags, env, cfg );
			auto c2 = casterAb
						  .activateAbilityEffect( catalog, 101u, eCaster, eTarget, targetAb, reg, casterTags,
												  casterAttrs, targetTags, targetAttrs, statusTags, env, cfg )
						  .run( rt );
			ORRA_CHECK( c2 && c2.value().effectResult.resultingStacks == 2u );
			ORRA_CHECK( std::fabs( targetAttrs.getCurrent( kAttrArmor, &targetTags ) - 70.f ) < 1e-3f );

			(void)casterAb.tick( catalog, 1.1f, reg, casterTags, casterAttrs, statusTags, env, cfg );
			auto cCost =
				casterAb
					.activateAbilityEffect( catalog, 101u, eCaster, eTarget, targetAb, reg, casterTags,
											casterAttrs, targetTags, targetAttrs, statusTags, env, cfg )
					.run( rt );
			ORRA_CHECK( !cCost && cCost.error() == AbilityError::InsufficientCost );

			auto clRes = targetAb.applyEffect( catalog, idxCleanse, eTarget, eTarget, reg, targetTags,
											   targetAttrs, statusTags, env, cfg );
			ORRA_CHECK( clRes && clRes.value().cancelledEffects == 1u );
			ORRA_CHECK( std::fabs( targetAttrs.getCurrent( kAttrArmor, &targetTags ) - 100.f ) < 1e-3f );
			ORRA_CHECK( !targetTags.hasTag( tagBuffHaste ) );
			ORRA_CHECK( guard.allocations() == 0u );
		}
	}

	bus.flush( []( engine::events::DomainId, engine::events::SimTimeNs ) {} );
	ORRA_CHECK( bus.drain( actCur ).size() == 2u && bus.drain( synCur ).size() >= 2u );

	std::printf( "[PASS] AbilitySystem (shared catalog, Wet+Shock, Oil+Fire, Rain extinguish, Frost+Brittle, "
				 "stacking/cancel/cooldowns/cost, 0 allocs)\n" );
}

// ============================================================================
// 6. CombatInspector: Frame-Scrubber, DebugDraw, Studio JSON & Balance Auditor
// ============================================================================
void testCombatInspector() {
	CombatInspectorConfig cfg{};
	CombatTimelineRecorder recorder( cfg );
	DebugDraw dd{};

	ActionMoveSet cleanSet;
	MoveStrikeProfile sp{};
	sp.baseDamage = 28.f;
	sp.postureDamage = 24.f;
	sp.hitstunFrames = 14u;
	sp.blockstunFrames = 8u;
	ORRA_CHECK( cleanSet.registerMove( ActionMoveBuilder( 1u, "CleanSlash", 28u, 60u )
										   .windup( 0u, 8u )
										   .activeHitbox( 8u, 13u, 0u )
										   .cancelBranch( 16u, 24u, 1u )
										   .recovery( 13u, 28u )
										   .strike( sp )
										   .authoredMotion( 60.f, 130.f )
										   .branchOnAction( 1u, 2u, 2u, 1u )
										   .buildResource( makeUuid( 30 ) ) ) );
	ORRA_CHECK( cleanSet.registerMove( ActionMoveBuilder( 2u, "CleanFollowup", 30u, 60u )
										   .windup( 0u, 9u )
										   .activeHitbox( 9u, 14u, 0u )
										   .recovery( 14u, 30u )
										   .strike( sp )
										   .authoredMotion( 70.f, 135.f )
										   .buildResource( makeUuid( 31 ) ) ) );
	ORRA_CHECK( cleanSet.registerMove( ActionMoveBuilder( 3u, "CleanDeflect", 20u, 60u )
										   .parryDeflect( 1u, 6u )
										   .guard( 1u, 14u )
										   .recovery( 14u, 20u )
										   .buildResource( makeUuid( 32 ) ) ) );

	ActionTimelineInstance tl;
	ORRA_CHECK( tl.startMove( 1u, cleanSet ) );
	PostureState ps{ Entity{ 1u, 1u } };
	LocalTimeDilationState hs{};
	std::array<WeaponSocketPose, 1> wp{
		WeaponSocketPose{ { 0.f, 0.f, 110.f }, { 85.f, 0.f, 110.f }, { 0.f, 0.f, 0.f, 1.f } } };

	{
		ZeroAllocScope guard;
		for ( uint32_t f = 0u; f < 40u; ++f ) {
			(void)tl.step( 1.f / 60.f, 1.0f, cleanSet );
			recorder.captureLiveFrame( f, float( f ) / 60.f, Entity{ 1u, 1u }, { float( f ) * 2.f, 0.f, 0.f },
									   tl, cleanSet, ps, hs, 100.f, 100.f, wp );
		}
		recorder.enterScrubMode();
		const auto* f38 = recorder.stepBackward( 1 );
		const auto* f37 = recorder.stepBackward( 1 );
		const auto* f38b = recorder.stepForward( 1 );
		const auto* f10 = recorder.seekToFrameIndex( 10u );
		ORRA_CHECK( f38 && f38->frameIndex == 38u );
		ORRA_CHECK( f37 && f37->frameIndex == 37u );
		ORRA_CHECK( f38b && f38b->frameIndex == 38u );
		ORRA_CHECK( f10 && f10->frameIndex == 10u );
		ORRA_CHECK( hasWindowFlag( f10->activeWindowMask, ActionWindowKind::ActiveHitbox ) );

		CombatTimelineRecorder::renderToDebugDraw( dd, *f10 );
		dd.buildDrawLists();
		ORRA_CHECK( !dd.lineVertices().empty() && dd.textAnchors().size() == 1u );
		ORRA_CHECK( guard.allocations() == 0u );
	}

	const std::string timelineJson = recorder.exportTimelineJson();
	ORRA_CHECK( bool( engine::core::parseConfigJson( timelineJson, "<timeline-export>" ) ) );

	CombatBalanceAuditor auditor( cfg );
	const auto cleanReport = auditor.auditMoveSet( cleanSet );
	ORRA_CHECK( cleanReport.frameData.size() == 3u && cleanReport.errorCount() == 0u );
	ORRA_CHECK( cleanReport.frameData[0].startupFrames == 8u && cleanReport.frameData[0].activeFrames == 5u &&
				cleanReport.frameData[0].recoveryFrames == 15u &&
				cleanReport.frameData[0].advantageOnHit == -6 );

	const std::string studioGraph =
		CombatBalanceAuditor::exportStudioCombatGraphJson( "CleanSlashAudit", cleanReport.frameData[0] );
	ORRA_CHECK( bool( engine::core::parseConfigJson( studioGraph, "<studio-graph>" ) ) );

	// Negative control: intentionally flawed move-set MUST catch ALL 4 defect classes!
	ActionMoveSet flawedSet;
	MoveStrikeProfile loopStrike = sp;
	loopStrike.hitstunFrames = 40u;
	loopStrike.blockstunFrames = 32u;

	ORRA_CHECK( flawedSet.registerMove( ActionMoveBuilder( 10u, "ZeroFrameCheese", 20u, 60u )
											.activeHitbox( 0u, 4u, 0u )
											.recovery( 4u, 20u )
											.strike( sp )
											.buildResource( makeUuid( 40 ) ) ) );
	ORRA_CHECK( flawedSet.registerMove( ActionMoveBuilder( 11u, "BrokenCancel", 24u, 60u )
											.windup( 0u, 6u )
											.activeHitbox( 6u, 10u, 0u )
											.cancelBranch( 12u, 18u, 1u )
											.recovery( 10u, 24u )
											.strike( sp )
											.branchOnAction( 1u, 99u, 1u, 4u )
											.buildResource( makeUuid( 41 ) ) ) );
	ORRA_CHECK( flawedSet.registerMove( ActionMoveBuilder( 12u, "TinyParry", 16u, 60u )
											.parryDeflect( 2u, 3u )
											.recovery( 3u, 16u )
											.buildResource( makeUuid( 42 ) ) ) );
	ORRA_CHECK( flawedSet.registerMove( ActionMoveBuilder( 13u, "InfiniteStagger", 20u, 60u )
											.windup( 0u, 5u )
											.activeHitbox( 5u, 9u, 0u )
											.cancelBranch( 9u, 18u, 1u )
											.recovery( 9u, 20u )
											.strike( loopStrike )
											.branchOnAction( 1u, 13u, 1u, 1u )
											.buildResource( makeUuid( 43 ) ) ) );

	const auto flawedReport = auditor.auditMoveSet( flawedSet );
	ORRA_CHECK( flawedReport.hasIssue( 10u, AuditIssueKind::ZeroFrameHit ) );
	ORRA_CHECK( flawedReport.hasIssue( 11u, AuditIssueKind::UnreachableCancel ) );
	ORRA_CHECK( flawedReport.hasIssue( 12u, AuditIssueKind::NarrowParryWindow ) );
	ORRA_CHECK( flawedReport.hasIssue( 13u, AuditIssueKind::BrokenStaggerLoop ) );
	ORRA_CHECK( bool( engine::core::parseConfigJson( flawedReport.toJson(), "<audit-json>" ) ) );

	std::printf( "[PASS] CombatInspector (360 B/frame scrub, DebugDraw, strict JSON + studio.py graph, auditor "
				 "caught 4/4 flaws)\n" );
}

// ============================================================================
// 7. M5 Max 18-Core + ARM64 NEON Throughput Benchmarks
// ============================================================================
void runBenchmarks() {
	using Clock = std::chrono::steady_clock;

	// Bench 1: 4-Wide NEON Sub-Frame Swept Weapon Hitboxes (16 hurtboxes, 8 substeps)
	{
		constexpr size_t kIters = 50000u;
		std::array<HurtboxVolume, 16> hurtboxes{};
		for ( size_t i = 0u; i < 16u; ++i ) {
			hurtboxes[i] = HurtboxVolume{ Entity{ uint32_t( i + 1u ), 1u },
										  uint32_t( i ),
										  HitZone::Torso,
										  { 200.f + float( i ) * 30.f, float( i & 3u ) * 40.f, 80.f },
										  { 200.f + float( i ) * 30.f, float( i & 3u ) * 40.f, 150.f },
										  15.f,
										  true };
		}
		hurtboxes[3].segACm = { 65.f, 0.f, 90.f };
		hurtboxes[3].segBCm = { 65.f, 0.f, 130.f };
		hurtboxes[3].radiusCm = 8.f;

		const WeaponSocketPose wp0{ { 0.f, 0.f, 110.f }, { 47.5f, -82.2f, 110.f }, quatFromYaw( -1.047f ) };
		const WeaponSocketPose wp1{ { 0.f, 0.f, 110.f }, { 47.5f, +82.2f, 110.f }, quatFromYaw( +1.047f ) };
		MoveStrikeProfile sp{};
		std::array<SweptHitResult, 8> outHits{};
		SwingHitImmunity<kMaxSwingImmunityEntries> imm{};
		uint64_t sink = 0ull;

		const auto t0 = Clock::now();
		for ( size_t i = 0u; i < kIters; ++i ) {
			imm.clear();
			sink += sweepWeaponHitbox( wp0, wp1, sp, 1.f / 60.f, hurtboxes, imm, outHits, 8u );
		}
		const double sec = std::chrono::duration<double>( Clock::now() - t0 ).count();
		std::printf( "[BENCH] SweptHitbox (16 hurtboxes x 8 substeps, NEON): %.1f ns/sweep (%.2f M sweeps/s, "
					 "hits=%llu)\n",
					 ( sec * 1.e9 ) / double( kIters ), double( kIters ) / ( sec * 1.e6 ),
					 static_cast<unsigned long long>( sink ) );
	}

	// Bench 2: PostureAndClashSolver::resolveExchange throughput
	{
		constexpr size_t kIters = 100000u;
		PostureAndClashSolver solver{};
		PostureAndClashConfig cfg{};
		const ArmorTissueStack armor = ArmorTissueStack::mailAndGambeson();
		const EnvironmentContactContext env{};
		const StylizationProfile style = StylizationProfile::cinematicAction();
		StrikeInput strike{};
		strike.attacker = Entity{ 1u, 1u };
		strike.worldPosCm = { 100.f, 0.f, 120.f };
		strike.impactNormal = { -1.f, 0.f, 0.f };
		strike.incomingVelMps = { 12.f, 0.f, 0.f };
		strike.bladeEdgeDir = { 1.f, 0.f, 0.f };
		double sink = 0.0;

		const auto t0 = Clock::now();
		for ( size_t i = 0u; i < kIters; ++i ) {
			PostureState atk{ Entity{ 1u, 1u } }, def{ Entity{ 2u, 1u } };
			LocalTimeDilationState aHs{}, dHs{};
			def.setGuarding( true );
			def.setParryWindowActive( ( i & 1u ) == 0u );
			def.setGuardForward( { -1.f, 0.f, 0.f } );
			auto r = solver.resolveExchange( atk, aHs, def, dHs, strike, armor, env, 0.65f,
											 WeaponProfile::armingSword(), style, cfg );
			sink += double( r.value().appliedAttackerPosture );
		}
		const double sec = std::chrono::duration<double>( Clock::now() - t0 ).count();
		std::printf( "[BENCH] PostureAndClash resolveExchange: %.1f ns/exchange (%.2f M/s, acc=%.0f)\n",
					 ( sec * 1.e9 ) / double( kIters ), double( kIters ) / ( sec * 1.e6 ), sink );
	}

	// Bench 3: PartBreakWorld 18-Core Batch Kinematics (2,048 assemblies x 8 parts = 16,384 parts/frame!)
	{
		constexpr size_t kAssemblies = 2048u;
		constexpr size_t kParts = 8u;
		constexpr size_t kFrames = 200u;
		PartBreakSystemConfig cfg{};
		cfg.maxAssemblies = uint32_t( kAssemblies );
		cfg.parallelBatchMinChunk = 16u;
		PartBreakWorld world( cfg );

		PartBreakArchetype benchArch{};
		for ( uint32_t b = 0u; b < kParts; ++b ) {
			ArmorPartDef d{};
			d.partId = b;
			d.boneIndex = b;
			d.localOffsetCm = { 12.f, float( b ) * 4.f, 5.f };
			(void)benchArch.addPart( d );
		}
		const uint32_t archId = world.registerArchetype( makeUuid( 88 ), benchArch );

		std::vector<std::array<BoneWorldPose, kParts>> poses( kAssemblies );
		std::vector<AssemblyKinematicsInput> inputs( kAssemblies );
		for ( size_t i = 0u; i < kAssemblies; ++i ) {
			(void)world.createAssembly( Entity{ uint32_t( i + 1u ), 1u }, archId );
			for ( uint32_t b = 0u; b < kParts; ++b ) {
				poses[i][b] = BoneWorldPose{ { float( i ) * 3.f, float( b ) * 15.f, 100.f },
											 quatFromYaw( 0.03f * float( i + b ) ) };
			}
			inputs[i] = AssemblyKinematicsInput{
				poses[i], { float( i ) * 3.f, 0.f, 0.f }, { 3.f, 0.f, 0.f }, { 0.f, 0.f, 1.2f } };
		}

		world.batchUpdateKinematicsParallel( inputs, 1.f / 60.f, 1u );
		world.batchUpdateKinematicsParallel( inputs, 1.f / 60.f, 18u );

		const auto t1Start = Clock::now();
		for ( size_t f = 0u; f < kFrames; ++f )
			world.batchUpdateKinematicsParallel( inputs, 1.f / 60.f, 1u );
		const double us1T =
			( std::chrono::duration<double>( Clock::now() - t1Start ).count() * 1.e6 ) / double( kFrames );

		const auto t18Start = Clock::now();
		for ( size_t f = 0u; f < kFrames; ++f )
			world.batchUpdateKinematicsParallel( inputs, 1.f / 60.f, 18u );
		const double us18T =
			( std::chrono::duration<double>( Clock::now() - t18Start ).count() * 1.e6 ) / double( kFrames );

		const uint32_t hwCores = engine::core::allCoreTeam().maxThreads();
		std::printf( "[BENCH] PartBreakWorld (16,384 parts/frame): 1T=%.1f us/frame | %uT=%.1f us/frame (%.2fx "
					 "speedup, %.1f M parts/s)\n",
					 us1T, hwCores, us18T, us1T / std::max( 0.1, us18T ),
					 ( double( kAssemblies * kParts ) / ( us18T * 1.e-6 ) ) * 1.e-6 );
	}

	// Bench 4: AbilityComponent zero-alloc tick throughput
	{
		constexpr size_t kTicks = 200000u;
		GameplayTagRegistry reg;
		const auto statusTags = StatusTagBindings::registerDefaults( reg );
		GameplayTagContainer tags;
		AttributeSet attrs;
		(void)attrs.defineAttribute( 0u, 100000.f, 0.f, 100000.f );
		(void)attrs.defineAttribute( 1u, 100.f, 0.f, 500.f );
		AbilityCatalog catalog;
		AbilityComponent ab{};
		AbilitySystemConfig cfg{};
		ElementalEnvironment env{};

		for ( uint32_t i = 0u; i < 6u; ++i ) {
			GameplayEffectDef e{};
			e.effectId = i + 1u;
			e.durationPolicy =
				( i % 2u == 0u ) ? EffectDurationPolicy::Periodic : EffectDurationPolicy::Infinite;
			e.durationSec = 10000.f;
			e.maxDurationSec = 10000.f;
			e.periodSec = 0.5f;
			e.addMod( i % 2u == 0u ? 0u : 1u, ModifierOp::AddFlat, i % 2u == 0u ? -1.f : 5.f );
			const uint16_t idx = catalog.registerEffect( e );
			(void)ab.applyEffect( catalog, idx, Entity{ 1u, 1u }, Entity{ 2u, 1u }, reg, tags, attrs,
								  statusTags, env, cfg );
		}

		uint64_t pulses = 0ull;
		const auto t0 = Clock::now();
		for ( size_t i = 0u; i < kTicks; ++i )
			pulses +=
				ab.tick( catalog, 1.f / 60.f, reg, tags, attrs, statusTags, env, cfg ).periodicPulsesExecuted;
		const double sec = std::chrono::duration<double>( Clock::now() - t0 ).count();
		std::printf( "[BENCH] AbilityComponent tick (6 active effects): %.1f ns/actor-tick (%.2f M ticks/s, "
					 "pulses=%llu)\n",
					 ( sec * 1.e9 ) / double( kTicks ), double( kTicks ) / ( sec * 1.e6 ),
					 static_cast<unsigned long long>( pulses ) );
	}
}

// ============================================================================
// 8. High-Capacity Config Override Verification (Combat, Gameplay, UI, VFX)
// ============================================================================
void testConfigCapacityOverrides() {
	using namespace engine::core;
	ConfigRegistry cfgReg;

	// 8A. PartBreakSystem: 48-part Horizon-class boss (exceeds default 16-part cap!)
	{
		auto pbRes = cfgReg.loadFromMemory<PartBreakSystemConfig>(
			"override/part_break",
			R"({"schema_version":1,"max_assemblies":512,"max_parts_per_assembly":48,
                "default_weakpoint_multiplier":2.25,"default_armor_absorption_ratio":0.72,
                "default_detach_eject_speed_mps":4.5,"default_detach_spin_rad_s":6.0,
                "fracture_wear_threshold_01":0.35,"parallel_batch_min_chunk":32})" );
		ORRA_CHECK( bool( pbRes ) && pbRes.value()->maxPartsPerAssembly == 48u );
		const auto& pbCfg = *pbRes.value();

		PartBreakArchetype bossArch{};
		for ( uint32_t p = 0u; p < 48u; ++p ) {
			ArmorPartDef d{};
			d.partId = p + 1u;
			d.boneIndex = p;
			d.shapeKind = PartShapeKind::Sphere;
			d.localOffsetCm = { 0.f, 0.f, 0.f };
			d.halfExtentsCm = { 8.f, 8.f, 8.f };
			d.maxHp = 100.f;
			d.isWeakpoint = ( p == 47u );
			d.weakpointDamageMultiplier = 2.5f;
			ORRA_CHECK( bossArch.addPart( d, pbCfg.maxPartsPerAssembly ) == int32_t( p ) );
		}
		PartBreakWorld pbWorld( pbCfg );
		const uint32_t archId = pbWorld.registerArchetype( makeUuid( 91 ), bossArch );
		const uint32_t asmId = pbWorld.createAssembly( Entity{ 901u, 1u }, archId );
		auto& assembly = pbWorld.assembly( asmId );
		ORRA_CHECK( assembly.partCount == 48u );

		std::vector<BoneWorldPose> bones( 48u );
		for ( uint32_t p = 0u; p < 48u; ++p )
			bones[p] = BoneWorldPose{ { float( p ) * 40.f, 0.f, 120.f }, { 0.f, 0.f, 0.f, 1.f } };
		assembly.updateKinematics( bones, { 0.f, 0.f, 0.f }, { 0.f, 0.f, 0.f }, { 0.f, 0.f, 0.f }, 1.f / 60.f );
		{
			ZeroAllocScope guard;
			assembly.updateKinematics( bones, { 0.f, 0.f, 0.f }, { 0.f, 0.f, 0.f }, { 0.f, 0.f, 0.f },
									   1.f / 60.f );
			ORRA_CHECK( guard.allocations() == 0u );
		}
		// Strike part #47 directly!
		PartHitQuery q{};
		q.segStartCm = { 47.f * 40.f, -20.f, 120.f };
		q.segEndCm = { 47.f * 40.f, +20.f, 120.f };
		q.probeRadiusCm = 4.f;
		q.rawDamage = 40.f;
		q.modality = HitModality::Cut;
		const auto hit = assembly.applySweptHit( q, nullptr, nullptr, nullptr, nullptr, nullptr, 1000ull );
		ORRA_CHECK( hit.hit && hit.hitPartId == 48u && hit.hitWeakpoint );
	}

	// 8B. ActionTimeline: 140 moves (> 64), 32 windows (> 24), 6 strikes (> 4), 16 branches (> 12),
	//     16 buffered inputs (> 8), 28 swing immunity entries (> 16)!
	{
		auto atRes = cfgReg.loadFromMemory<ActionTimelineConfig>(
			"override/action_timeline",
			R"({"schema_version":1,"nominal_fps":60,"default_sweep_substeps":8,
                "default_input_buffer_sec":0.22,"default_max_stride_stretch":1.6,
                "default_min_stride_scale":0.45,"default_max_warp_yaw_rate_rad_s":9.0,
                "default_max_warp_slope_deg":42.0,"default_max_warp_distance_cm":260.0,
                "default_min_contact_gap_cm":48.0,"default_hit_confirm_cancel_bonus_frames":4,
                "max_action_windows":48,"max_strike_profiles_per_move":8,
                "max_combo_branches_per_move":24,"max_moves_per_set":256,
                "max_buffered_inputs":20,"max_swing_immunity_entries":40,
                "max_swept_hits_per_step":64})" );
		ORRA_CHECK( bool( atRes ) && atRes.value()->maxMovesPerSet == 256u );
		const auto& atCfg = *atRes.value();

		ActionMoveSet bossMoves( atCfg );
		MoveStrikeProfile sp{};
		sp.baseDamage = 25.f;
		for ( uint32_t m = 1u; m <= 140u; ++m ) {
			ActionMoveBuilder b( m, "BossMove", 120u, 60u );
			if ( m == 140u ) {
				for ( uint32_t w = 0u; w < 32u; ++w )
					b.activeHitbox( w * 3u + 1u, w * 3u + 3u, uint8_t( w % 6u ) );
				for ( uint32_t s = 0u; s < 6u; ++s )
					b.strike( sp );
				for ( uint32_t br = 0u; br < 16u; ++br )
					b.branchOnAction( br + 1u, 1u, 1u, 1u );
			} else {
				b.windup( 0u, 6u ).activeHitbox( 6u, 12u, 0u ).recovery( 12u, 24u ).strike( sp );
			}
			ORRA_CHECK( bossMoves.registerMove( b.buildResource( makeUuid( 500u + m ) ) ) );
		}
		ORRA_CHECK( bossMoves.moveCount() == 140u );
		const auto* m140 = bossMoves.find( 140u );
		ORRA_CHECK( m140 && m140->windowCount == 32u && m140->strikeProfileCount == 6u &&
					m140->branchCount == 16u );

		ActionTimelineInstance tl;
		tl.configure( atCfg );
		ORRA_CHECK( tl.startMove( 140u, bossMoves ) );
		{
			ZeroAllocScope guard;
			for ( uint32_t i = 0u; i < 16u; ++i )
				ORRA_CHECK( tl.buffer().pushAction( i + 1u, 0.25f ) );
			for ( uint32_t i = 0u; i < 28u; ++i )
				ORRA_CHECK( tl.immunity().markHit( Entity{ i + 1u, 1u }, i ) );
			ORRA_CHECK( tl.buffer().activeCount() == 16u );
			ORRA_CHECK( tl.immunity().isImmune( Entity{ 28u, 1u }, 27u ) );
			(void)tl.step( 1.f / 60.f, 1.0f, bossMoves );
			ORRA_CHECK( guard.allocations() == 0u );
		}
	}

	// 8C. GameplayFramework + AbilitySystem + CombatInspector high-capacity overrides
	{
		auto gfRes = cfgReg.loadFromMemory<GameplayFrameworkConfig>(
			"override/gameplay_framework",
			R"({"schema_version":1,"initial_tag_reserve":512,"initial_trigger_volumes":64,
                "initial_active_trigger_pairs":128,"initial_prefab_reserve":64,
                "attribute_change_epsilon":1e-5,"max_registered_tags":1024,
                "max_attributes":64,"max_modifiers_per_set":128})" );
		ORRA_CHECK( bool( gfRes ) && gfRes.value()->maxRegisteredTags == 1024u );
		const auto& gfCfg = *gfRes.value();

		GameplayTagRegistry tagReg( gfCfg );
		const auto statusTags = StatusTagBindings::registerDefaults( tagReg );
		TagHandle lastTag{};
		for ( uint32_t t = 0u; t < 300u; ++t ) {
			auto r = tagReg.registerTag( "BossTag.Slot_" + std::to_string( t ) );
			ORRA_CHECK( bool( r ) );
			lastTag = r.value();
		}
		ORRA_CHECK( tagReg.count() > 300u && lastTag.bit >= 256u );
		GameplayTagContainer tc;
		ORRA_CHECK( tc.add( tagReg, lastTag ) && tc.hasTag( lastTag ) );

		AttributeSet attrs( gfCfg );
		for ( uint16_t a = 0u; a < 48u; ++a )
			ORRA_CHECK( attrs.defineAttribute( a, 100.f, 0.f, 1000.f ) );
		for ( uint32_t m = 0u; m < 80u; ++m ) {
			AttributeModifier mod{};
			mod.attributeId = uint16_t( m % 48u );
			mod.op = ModifierOp::AddFlat;
			mod.magnitude = 1.f;
			ORRA_CHECK( bool( attrs.addModifier( mod ) ) );
		}
		ORRA_CHECK( attrs.getCurrent( 0u, &tc ) > 101.f );

		auto abRes = cfgReg.loadFromMemory<AbilitySystemConfig>(
			"override/ability_system",
			R"({"schema_version":1,"max_active_effects_per_actor":64,"max_abilities_per_actor":64,
                "max_mods_per_effect":12,"wet_shock_damage_multiplier":1.85,
                "metal_shock_bonus_multiplier":1.3,"cloth_wet_shock_bonus_multiplier":1.15,
                "oil_fire_damage_multiplier":2.4,"oil_ignition_bonus_duration_sec":4.0,
                "frost_stiffness_multiplier":1.75,"frost_brittleness_damage_multiplier":1.45,
                "rain_extinguish_rate_per_sec":2.5,"min_rain_extinguish_intensity":0.2,
                "periodic_tick_precision_sec":0.0001})" );
		ORRA_CHECK( bool( abRes ) && abRes.value()->maxActiveEffectsPerActor == 64u );
		const auto& abCfg = *abRes.value();

		AbilityCatalog catalog;
		AbilityComponent abComp;
		abComp.reserveForConfig( abCfg );
		ElementalEnvironment env{};
		for ( uint32_t e = 0u; e < 40u; ++e ) {
			GameplayEffectDef def{};
			def.effectId = e + 1u;
			def.durationPolicy = EffectDurationPolicy::Duration;
			def.durationSec = 10.f;
			def.addMod( uint16_t( e % 48u ), ModifierOp::AddFlat, 2.f );
			const uint16_t cIdx = catalog.registerEffect( def );
			auto ar = abComp.applyEffect( catalog, cIdx, Entity{ 1u, 1u }, Entity{ 2u, 1u }, tagReg, tc, attrs,
										  statusTags, env, abCfg );
			ORRA_CHECK( bool( ar ) );
		}
		ORRA_CHECK( abComp.activeEffectCount() == 40u );
		{
			ZeroAllocScope guard;
			(void)abComp.tick( catalog, 1.f / 60.f, tagReg, tc, attrs, statusTags, env, abCfg );
			ORRA_CHECK( guard.allocations() == 0u );
		}

		// CombatInspector: capture 48 hurtboxes & 40 active effects (> default 8/8!) with 0 allocs!
		auto ciRes = cfgReg.loadFromMemory<CombatInspectorConfig>(
			"override/combat_inspector",
			R"({"schema_version":1,"ring_capacity_frames":32,"max_hitboxes_per_frame":16,
                "max_hurtboxes_per_frame":48,"max_detached_parts_per_frame":16,
                "max_effects_per_frame":64,"audit_min_startup_frames":2,
                "audit_min_parry_frames":3,"audit_max_safe_on_block_advantage":6,
                "audit_max_hitstun_loop_advantage":12,"audit_max_dps_ceiling":220.0,
                "audit_max_safe_warp_stretch":2.25})" );
		ORRA_CHECK( bool( ciRes ) && ciRes.value()->maxHurtboxesPerFrame == 48u );
		CombatTimelineRecorder rec( *ciRes.value() );
		ActionMoveSet emptyMoves;
		ActionTimelineInstance emptyTl;
		PostureState ps{ Entity{ 2u, 1u } };
		LocalTimeDilationState hs{};
		PartBreakArchetype arch40{};
		for ( uint32_t h = 0u; h < 40u; ++h ) {
			ArmorPartDef d{};
			d.partId = h + 1u;
			d.boneIndex = h;
			d.shapeKind = PartShapeKind::Sphere;
			d.halfExtentsCm = { 8.f, 8.f, 8.f };
			d.maxHp = 100.f;
			ORRA_CHECK( arch40.addPart( d, 48u ) == int32_t( h ) );
		}
		PartBreakAssembly asm40{};
		asm40.bindArchetype( &arch40, Entity{ 2u, 1u }, 1u, 48u );
		std::vector<BoneWorldPose> poses40( 40u );
		for ( uint32_t h = 0u; h < 40u; ++h )
			poses40[h] = BoneWorldPose{ { float( h ) * 5.f, 0.f, 100.f }, { 0.f, 0.f, 0.f, 1.f } };
		asm40.updateKinematics( poses40, { 0.f, 0.f, 0.f }, { 0.f, 0.f, 0.f }, { 0.f, 0.f, 0.f }, 1.f / 60.f );
		{
			ZeroAllocScope guard;
			rec.captureLiveFrame( 1u, 0.016f, Entity{ 2u, 1u }, { 0.f, 0.f, 0.f }, emptyTl, emptyMoves, ps, hs,
								  100.f, 100.f, {}, &asm40, &abComp, &catalog );
			ORRA_CHECK( guard.allocations() == 0u );
		}
		ORRA_CHECK( rec.frameHurtboxCount( 0u ) == 40u && rec.frameActiveEffectCount( 0u ) == 40u );
		ORRA_CHECK( bool( parseConfigJson( rec.exportTimelineJson(), "<high-cap-timeline>" ) ) );
	}

	// 8D. UiEngine (> 8192 primitives!) & GpuVfx DynamicRibbonTrailRing (> 256 points!)
	{
		auto uiRes = cfgReg.loadFromMemory<engine::ui::UiEngineConfig>(
			"override/ui_engine",
			R"({"schema_version":1,"max_primitives":32768,"initial_node_reserve":12000,
                "msdf_atlas_width":512,"msdf_atlas_height":256,"msdf_cell_px":32,
                "msdf_px_range":4.0,"default_locale":"en-US",
                "accessibility_scale_min":0.5,"accessibility_scale_max":3.0,
                "default_accessibility_scale":1.0,
                "default_appearance":{"fill_color":[0.1,0.1,0.1,1.0],"border_color":[0.2,0.2,0.2,1.0],
                "focused_border_color":[1.0,0.8,0.2,1.0],"shadow_color":[0.0,0.0,0.0,0.5],
                "text_color":[1.0,1.0,1.0,1.0],"corner_radius_px":4.0,"border_width_px":1.0,
                "focused_border_width_px":2.0,"shadow_blur_px":4.0,"shadow_offset_y_px":2.0,
                "font_size_px":18.0,"opacity":1.0}})" );
		ORRA_CHECK( bool( uiRes ) && uiRes.value()->maxPrimitives == 32768u );
		engine::ui::UiLayoutEngine ui( *uiRes.value() );
		const auto atlas = engine::ui::generateProceduralMsdfAtlas( *uiRes.value() );
		engine::ui::FlexStyle rootStyle{};
		rootStyle.widthMode = engine::ui::SizeMode::FixedPx;
		rootStyle.heightMode = engine::ui::SizeMode::FixedPx;
		rootStyle.width = 1920.f;
		rootStyle.height = 1080.f;
		const auto root = ui.createNode( rootStyle );
		engine::ui::FlexStyle itemStyle{};
		itemStyle.widthMode = engine::ui::SizeMode::FixedPx;
		itemStyle.heightMode = engine::ui::SizeMode::FixedPx;
		itemStyle.width = 10.f;
		itemStyle.height = 10.f;
		itemStyle.flexShrink = 0.0f;
		for ( uint32_t i = 0u; i < 9000u; ++i ) {
			const auto child = ui.createNode( itemStyle );
			ui.appendChild( root, child );
		}
		ui.solveLayout( root, 1920.f, 1080.f );
		const auto prims = ui.buildPrimitives( atlas );
		ORRA_CHECK( prims.size() == 9001u );
		{
			ZeroAllocScope guard;
			ui.solveLayout( root, 1920.f, 1080.f );
			ORRA_CHECK( ui.buildPrimitives( atlas ).size() == 9001u );
			ORRA_CHECK( guard.allocations() == 0u );
		}

		auto vfxRes = cfgReg.loadFromMemory<engine::vfx::GpuVfxConfig>(
			"override/gpu_vfx",
			R"({"schema_version":1,"default_max_particles":1048576,"max_emitters":256,
                "max_ribbon_points":1024,"max_decals":1024,
                "default_velocity_stretch_scale":0.002,"default_decal_roughness_target":0.4,
                "default_decal_roughness_blend":0.5,"default_decal_normal_strength":0.5,
                "decal_fade_cos_min":0.25,"decal_fade_cos_max":0.65,"decal_edge_softness":0.15})" );
		ORRA_CHECK( bool( vfxRes ) && vfxRes.value()->maxRibbonPoints == 1024u );
		engine::vfx::DynamicRibbonTrailRing ribbon( vfxRes.value()->maxRibbonPoints );
		{
			ZeroAllocScope guard;
			for ( uint32_t p = 0u; p < 512u; ++p )
				ribbon.pushPoint( { float( p ), 0.f, 100.f }, 4.f, { 1.f, 1.f, 1.f, 1.f } );
			ribbon.updateAges();
			ORRA_CHECK( guard.allocations() == 0u );
		}
		ORRA_CHECK( ribbon.count() == 512u && ribbon.capacity() == 1024u );
	}

	std::printf( "[PASS] Config Capacity Overrides (48-part boss, 140 moves/32 windows, 300+ tags/48 attrs/40 "
				 "effects, 9001 UI prims, 512 ribbon pts, 0 steady-state allocs)\n" );
}

} // namespace

int main() {
	testMemoryFootprint();
	testConfigs();
	testActionTimeline();
	testPostureAndClash();
	testPartBreakSystem();
	testAbilitySystem();
	testCombatInspector();
	testConfigCapacityOverrides();
	runBenchmarks();
	std::printf( "ALL COMBAT MECHANICS TOOLING TESTS PASSED!\n" );
	return 0;
}
