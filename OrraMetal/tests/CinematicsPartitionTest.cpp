#include "Engine/Camera/CameraDirector.hpp"
#include "Engine/Cinematics/Sequencer.hpp"
#include "Engine/Core/AllCoreRuntime.hpp"
#include "Engine/Core/Config.hpp"
#include "Engine/Core/EventBus.hpp"
#include "Engine/Telemetry/DebugDraw.hpp"
#include "Engine/World/WorldPartition.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>
#include <simd/simd.h>
#include <string>
#include <vector>

// ============================================================================
// Test-Only Zero-Allocation Guard (covers normal, array, and over-aligned new)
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

using namespace engine::cinematics;
using namespace engine::world;
using engine::camera::CameraDirector;
using engine::camera::CameraLens;
using engine::camera::CameraPose;
using engine::core::ConfigErrorCode;
using engine::core::ConfigRegistry;
using engine::core::Uuid;
using engine::events::EventBus;
using engine::events::EventCursor;
using engine::telemetry::DebugCategory;
using engine::telemetry::DebugDraw;
using engine::telemetry::DebugDrawConfig;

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

Uuid makeUuid( uint64_t hi, uint64_t lo ) noexcept {
	Uuid u{};
	std::memcpy( u.bytes.data(), &hi, 8 );
	std::memcpy( u.bytes.data() + 8, &lo, 8 );
	if ( !u )
		u.bytes[0] = 1u;
	return u;
}

bool nearFloat( float a, float b, float eps = 1e-3f ) noexcept {
	return std::fabs( a - b ) <= eps;
}

bool nearVec3( simd_float3 a, simd_float3 b, float eps = 1e-2f ) noexcept {
	return simd_length( a - b ) <= eps;
}

// ============================================================================
// 1. Mirrored Strict Config Loading & Negative Controls
// ============================================================================
void testMirroredConfigs() {
	ConfigRegistry registry;
	auto seqCfgRes = SequencerConfig::loadDefaultConfig( registry );
	ORRA_CHECK( seqCfgRes );
	const SequencerConfig& seqCfg = *seqCfgRes.value();
	ORRA_CHECK( seqCfg.defaultFpsNum == 60u );
	ORRA_CHECK( seqCfg.defaultFpsDen == 1u );
	ORRA_CHECK( nearFloat( seqCfg.defaultBlendInSec, 0.65f, 1e-5f ) );
	ORRA_CHECK( nearFloat( seqCfg.defaultBlendOutSec, 0.75f, 1e-5f ) );
	ORRA_CHECK( seqCfg.minTimeDilation < seqCfg.maxTimeDilation );
	ORRA_CHECK( seqCfg.defaultFacsChannels == 64u && seqCfg.maxFacsChannels == 0u );
	ORRA_CHECK( seqCfg.initialSequenceActors == 32u && seqCfg.maxSequenceActors == 0u );
	ORRA_CHECK( seqCfg.initialActiveClipsPerActor == 4u && seqCfg.maxActiveClipsPerActor == 0u );
	ORRA_CHECK( seqCfg.initialEventsPerStep == 32u && seqCfg.maxEventsPerStep == 0u );
	ORRA_CHECK( seqCfg.eventRingCapacity == 256u );

	auto wpCfgRes = WorldPartitionConfig::loadDefaultConfig( registry );
	ORRA_CHECK( wpCfgRes );
	const WorldPartitionConfig& wpCfg = *wpCfgRes.value();
	ORRA_CHECK( wpCfg.cellSizeMeters == 1024u );
	ORRA_CHECK( wpCfg.gridCellsX == 8u && wpCfg.gridCellsY == 8u );
	ORRA_CHECK( wpCfg.hlodMaxLevels == 3u );
	ORRA_CHECK( wpCfg.totalMemoryBudgetMb <= 384.0f ); // Lean UE 5.9 / 10x streaming memory ceiling!
	ORRA_CHECK( wpCfg.rings[0].radiusCells < wpCfg.rings[1].radiusCells );
	ORRA_CHECK( wpCfg.rings[1].radiusCells < wpCfg.rings[2].radiusCells );
	ORRA_CHECK( wpCfg.rings[2].radiusCells < wpCfg.rings[3].radiusCells );

	// Negative Control 1: Unknown key rejected by finishStrict().
	{
		const char* badJson = R"({"schema_version":1,"unknown_bogus_key":42})";
		auto res = registry.loadFromMemory<SequencerConfig>( "bad_seq_unknown", badJson );
		ORRA_CHECK( !res );
	}

	// Negative Control 2: Non-power-of-two cell_size_m rejected cleanly.
	{
		const char* badWpJson = R"({
			"schema_version": 1, "cell_size_m": 1000, "grid_cells_x": 8, "grid_cells_y": 8,
			"world_origin_cm": [0, 0, 0], "max_triangles_per_cluster": 512,
			"min_occluder_area_cm2": 40000.0, "lod_screen_error_scale": 14.0,
			"hlod_max_levels": 3, "hlod_target_triangle_ratio": 0.28,
			"hlod_base_switch_dist_cm": 90000.0, "hlod_cross_fade_margin_cm": 8000.0,
			"gi_probe_pitch_cm": 800.0, "gi_probe_height_layers": 4, "gi_bytes_per_probe": 96,
			"gi_cascade0_brick_budget_bytes": 1048576, "gi_rays_per_probe": 64, "gi_bounces": 2,
			"max_traversal_speed_mps": 24.0, "warning_utilization_threshold": 0.85,
			"total_memory_budget_mb": 512.0, "total_io_budget_mb_per_sec": 384.0, "dynamic_reserve_mb": 48.0,
			"rings": {
				"near": {"radius_cells": 1, "lod_level": 0, "memory_budget_mb": 256.0, "io_budget_mb_per_sec": 220.0},
				"mid": {"radius_cells": 2, "lod_level": 1, "memory_budget_mb": 144.0, "io_budget_mb_per_sec": 96.0},
				"far": {"radius_cells": 3, "lod_level": 2, "memory_budget_mb": 72.0, "io_budget_mb_per_sec": 44.0},
				"vista": {"radius_cells": 4, "lod_level": 3, "memory_budget_mb": 40.0, "io_budget_mb_per_sec": 24.0}
			}
		})";
		auto res = registry.loadFromMemory<WorldPartitionConfig>( "bad_wp_npot", badWpJson );
		ORRA_CHECK( !res && res.error().code == ConfigErrorCode::RangeViolation );
	}

	// Negative Control 3: Wrong schema_version rejected.
	{
		const char* badVer = R"({"schema_version":99})";
		auto res = registry.loadFromMemory<SequencerConfig>( "bad_seq_ver", badVer );
		ORRA_CHECK( !res && res.error().code == ConfigErrorCode::SchemaVersionMismatch );
	}

	std::printf( "[PASS] 1. Mirrored Configs (sequencer_config.json & world_partition_config.json) + negative "
				 "controls\n" );
}

// ============================================================================
// 2. Sequencer: Exact Rational Timebase, 24fps/60fps Scrubbing, Cuts, Slow-Mo,
//    Loop & PingPong Modes
// ============================================================================
void testSequencerTimebaseAndScrubbing() {
	// Exact integer tick divisibility across film 24 fps, 60 fps, 120 Hz sim, and NTSC 23.976 fps.
	ORRA_CHECK( SequenceTick::fromFrame( 24, FrameRate::fps24() ).value == kTicksPerSecond );
	ORRA_CHECK( SequenceTick::fromFrame( 60, FrameRate::fps60() ).value == kTicksPerSecond );
	ORRA_CHECK( SequenceTick::fromSimTicks( 120 ).value == kTicksPerSecond );
	ORRA_CHECK( SequenceTick::fromFrame( 1, FrameRate::fps23_976() ).value == 1'001'000LL );
	ORRA_CHECK( SequenceTick::fromFrame( 24, FrameRate::fps24() ).toSimTimeNs() == 1'000'000'000ull );

	CameraLens wideLens{ 28.0f, 36.0f, 2.8f, 400.0f, 2.0f, 100000.0f };
	CameraLens closeLens{ 65.0f, 36.0f, 1.8f, 180.0f, 2.0f, 100000.0f };

	SequenceAsset seq =
		SequenceBuilder( 42u, "HarborArrivalCutscene" )
			.setFrameRate( FrameRate::fps24() )
			.setDurationSeconds( 4.0 )
			.setPlaybackMode( PlaybackMode::Once )
			.addCameraLookAt( 0.0, { 0.0f, -400.0f, 160.0f }, { 0.0f, 0.0f, 150.0f }, wideLens, 0.0f, 0.0f, 0u )
			.addCameraLookAt( 1.0, { 180.0f, -320.0f, 175.0f }, { 20.0f, 0.0f, 155.0f }, wideLens, 0.02f, 0.5f,
							  0u )
			.addCameraLookAt( 2.0, { 340.0f, -180.0f, 185.0f }, { 40.0f, 20.0f, 160.0f }, closeLens, 0.0f, 1.0f,
							  0u )
			// Hard camera cut to Shot 1 on opposite side of the scene!
			.addCameraCut( 2.0001, { -500.0f, 600.0f, 220.0f }, { 40.0f, 20.0f, 160.0f }, 1u, closeLens, -0.03f,
						   -0.5f )
			.addCameraHermiteKey(
				4.0, { -320.0f, 420.0f, 200.0f }, { 90.0f, -90.0f, -10.0f }, { 90.0f, -90.0f, -10.0f },
				CameraPose::lookRotation( { -320.0f, 420.0f, 200.0f }, { 40.0f, 20.0f, 160.0f } ), closeLens,
				-0.25f, 1u )
			.addTimeDilationKey( 0.0, 1.0f )
			.addTimeDilationKey( 1.0, 0.25f )
			.addTimeDilationKey( 2.0, 1.0f )
			.build();

	SequencePlayer linearPlayer;
	linearPlayer.bind( seq );
	linearPlayer.playImmediate( false );

	SequencePlayer scrubPlayer;
	scrubPlayer.bind( seq );
	scrubPlayer.playImmediate( false );

	// Verify 24 fps AND 60 fps deterministic scrubbing produces bit-identical poses to forward stepping.
	for ( const FrameRate rate : { FrameRate::fps24(), FrameRate::fps60() } ) {
		const int64_t totalF = seq.duration.toFrameFloor( rate );
		std::vector<SequenceEvaluation> forwardFrames( static_cast<size_t>( totalF + 1 ) );

		for ( int64_t f = 0; f <= totalF; ++f ) {
			linearPlayer.seekFrame( f, rate );
			linearPlayer.setRestingClockSeconds( static_cast<double>( f ) * rate.frameDurationSec() );
			linearPlayer.evaluate( forwardFrames[static_cast<size_t>( f )] );
		}

		// Reverse / pseudo-random scrub order must yield EXACT bitwise identical results!
		for ( int64_t step = 0; step <= totalF; ++step ) {
			const int64_t f = ( step * 37 ) % ( totalF + 1 );
			scrubPlayer.seekFrame( f, rate );
			scrubPlayer.setRestingClockSeconds( static_cast<double>( f ) * rate.frameDurationSec() );
			SequenceEvaluation ev{};
			scrubPlayer.evaluate( ev );
			const auto& ref = forwardFrames[static_cast<size_t>( f )];
			ORRA_CHECK( std::memcmp( &ev.camera.pose.positionCm, &ref.camera.pose.positionCm,
									 sizeof( simd_float3 ) ) == 0 );
			ORRA_CHECK(
				std::memcmp( &ev.camera.pose.rotation, &ref.camera.pose.rotation, sizeof( simd_quatf ) ) == 0 );
			ORRA_CHECK( std::memcmp( &ev.camera.pose.lens, &ref.camera.pose.lens, sizeof( CameraLens ) ) == 0 );
			ORRA_CHECK( ev.camera.shotId == ref.camera.shotId );
		}
	}

	// Verify camera cut isolation: just before t=2.0 we are still on Shot 0 (+X), right after t=2.01 we are on
	// Shot 1 (-X) with ZERO wall-clipping interpolation between (+340,-180) and (-500,+600)!
	{
		SequenceEvaluation beforeCut{}, afterCut{};
		scrubPlayer.seek( 1.99 );
		scrubPlayer.evaluate( beforeCut );
		scrubPlayer.seek( 2.01 );
		scrubPlayer.evaluate( afterCut );
		ORRA_CHECK( beforeCut.camera.shotId == 0u && beforeCut.camera.pose.positionCm.x > 300.0f );
		ORRA_CHECK( afterCut.camera.shotId == 1u && afterCut.camera.pose.positionCm.x < -450.0f );
	}

	// Verify time-dilation slow-mo actually slows progression around t=1.0!
	{
		SequencePlayer slowPlayer;
		slowPlayer.bind( seq );
		slowPlayer.playImmediate( false );
		slowPlayer.seek( 1.0 );
		SequenceEvaluation ev{};
		slowPlayer.step( 0.4, ev );
		// At t=1.0 dilation is 0.25x, ramping gently toward 1.0x -> elapsed sequence time must be << 0.4s!
		ORRA_CHECK( ev.sequenceTimeSec > 1.08 && ev.sequenceTimeSec < 1.22 );
		ORRA_CHECK( ev.timeDilation < 0.5f );
	}

	// Verify Loop & PingPong folding.
	{
		SequenceAsset loopSeq = SequenceBuilder( 43u, "LoopTest" )
									.setDurationSeconds( 2.0 )
									.setPlaybackMode( PlaybackMode::Loop )
									.addCameraLookAt( 0.0, { 0, 0, 100 }, { 100, 0, 100 } )
									.addCameraLookAt( 2.0, { 200, 0, 100 }, { 300, 0, 100 } )
									.build();
		SequencePlayer lp;
		lp.bind( loopSeq );
		lp.playImmediate( false );
		SequenceEvaluation ev{};
		lp.step( 2.5, ev );
		ORRA_CHECK( ev.loopCount == 1u );
		ORRA_CHECK( std::fabs( ev.sequenceTimeSec - 0.5 ) < 1e-4 );
		ORRA_CHECK( !ev.finished );

		SequenceAsset ppSeq = SequenceBuilder( 44u, "PingPongTest" )
								  .setDurationSeconds( 2.0 )
								  .setPlaybackMode( PlaybackMode::PingPong )
								  .addCameraLookAt( 0.0, { 0, 0, 100 }, { 100, 0, 100 } )
								  .addCameraLookAt( 2.0, { 200, 0, 100 }, { 300, 0, 100 } )
								  .build();
		SequencePlayer pp;
		pp.bind( ppSeq );
		pp.playImmediate( false );
		pp.step( 2.6, ev );
		ORRA_CHECK( ev.reversedDirection );
		ORRA_CHECK( std::fabs( ev.sequenceTimeSec - 1.4 ) < 1e-4 );
	}

	std::printf( "[PASS] 2. Sequencer rational timebase, 24fps/60fps deterministic scrub, cuts, slow-mo & "
				 "loop/ping-pong\n" );
}

// ============================================================================
// 3. Sequencer: Seamless C1/C2 Gameplay <-> Cutscene <-> Gameplay Handoff
// ============================================================================
void testSeamlessCameraHandoff() {
	CameraDirector director;
	const uint32_t cineSlot =
		director.addCustomLayer( 120, engine::camera::BlendTransitionMode::CubicSmoothstep, 20.0f );

	CameraLens gameLens{ 35.0f, 36.0f, 2.8f, 320.0f, 2.0f, 100000.0f };
	CameraLens cineLens{ 55.0f, 36.0f, 1.8f, 210.0f, 2.0f, 100000.0f };

	SequenceAsset seq =
		SequenceBuilder( 77u, "SeamlessDialogueHandoff" )
			.setFrameRate( FrameRate::fps60() )
			.setDurationSeconds( 3.0 )
			.setBlendIn( 0.60f, HandoffBlendMode::QuinticC2 )
			.setBlendOut( 0.60f, HandoffBlendMode::QuinticC2 )
			.addCameraLookAt( 0.0, { 120.0f, -260.0f, 165.0f }, { 100.0f, 40.0f, 155.0f }, cineLens )
			.addCameraLookAt( 1.5, { 240.0f, -190.0f, 172.0f }, { 120.0f, 40.0f, 155.0f }, cineLens )
			.addCameraLookAt( 3.0, { 320.0f, -230.0f, 162.0f }, { 160.0f, 40.0f, 155.0f }, cineLens )
			.build();

	// Smoothly moving gameplay camera at constant velocity (80 cm/s along +X, 20 cm/s along +Y).
	auto evalLiveGameCam = [&]( double t ) -> LiveCameraInput {
		LiveCameraInput lc{};
		const simd_float3 vel{ 80.0f, 20.0f, 0.0f };
		const simd_float3 eye = simd_float3{ -140.0f, -340.0f, 175.0f } + vel * static_cast<float>( t );
		const simd_float3 tgt = simd_float3{ 80.0f, 0.0f, 150.0f } + vel * static_cast<float>( t );
		lc.pose = CameraPose::lookAt( eye, tgt, gameLens );
		lc.velocityCmPerSec = vel;
		lc.focalLengthVelMmPerSec = 0.0f;
		lc.exposureEv100 = 0.0f;
		return lc;
	};

	SequencePlayer player;
	player.bind( seq );
	const LiveCameraInput startGameCam = evalLiveGameCam( 0.0 );
	player.playWithBlendIn( startGameCam, 0.60f, true );

	// At exact t = 0: position, velocity, rotation, and focal length MUST match gameplay camera!
	SequenceEvaluation ev0{};
	player.evaluate( ev0, &startGameCam );
	ORRA_CHECK( nearVec3( ev0.camera.pose.positionCm, startGameCam.pose.positionCm, 1e-3f ) );
	ORRA_CHECK( nearVec3( ev0.camera.velocityCmPerSec, startGameCam.velocityCmPerSec, 1e-3f ) );
	ORRA_CHECK( nearFloat( ev0.camera.pose.lens.focalLengthMm, gameLens.focalLengthMm, 1e-3f ) );
	ORRA_CHECK( ev0.camera.handoffPhase == HandoffPhase::BlendingIn );

	constexpr double dt = 1.0 / 60.0;
	simd_float3 prevPos = ev0.camera.pose.positionCm;
	simd_float3 prevVel = ev0.camera.velocityCmPerSec;
	float prevFocal = ev0.camera.pose.lens.focalLengthMm;
	float maxPosStepErr = 0.0f;
	float maxVelJump = 0.0f;
	float maxFocalJump = 0.0f;
	bool sawBlendingIn = false;
	bool sawFull = false;
	bool sawBlendingOut = false;
	bool sawReturnedToGame = false;

	for ( int frame = 1; frame <= 210; ++frame ) {
		const double t = static_cast<double>( frame ) * dt;
		const LiveCameraInput liveCam = evalLiveGameCam( t );
		SequenceEvaluation ev{};
		player.step( dt, ev, nullptr, &liveCam );

		if ( ev.camera.handoffPhase == HandoffPhase::BlendingIn )
			sawBlendingIn = true;
		if ( ev.camera.handoffPhase == HandoffPhase::CutsceneFull )
			sawFull = true;
		if ( ev.camera.handoffPhase == HandoffPhase::BlendingOut )
			sawBlendingOut = true;
		if ( ev.camera.handoffPhase == HandoffPhase::Inactive )
			sawReturnedToGame = true;

		// Verify C1 continuity: finite-difference velocity matches analytic velocity smoothly with zero snaps!
		const simd_float3 fdVel = ( ev.camera.pose.positionCm - prevPos ) / static_cast<float>( dt );
		const simd_float3 avgAnalyticVel = 0.5f * ( prevVel + ev.camera.velocityCmPerSec );
		const float velStepErr = simd_length( fdVel - avgAnalyticVel );
		maxPosStepErr = std::max( maxPosStepErr, velStepErr * static_cast<float>( dt ) );
		maxVelJump = std::max( maxVelJump, simd_length( ev.camera.velocityCmPerSec - prevVel ) );
		maxFocalJump = std::max( maxFocalJump, std::fabs( ev.camera.pose.lens.focalLengthMm - prevFocal ) );

		// Apply smoothly onto CameraDirector custom slot!
		SequencePlayer::applyToCameraDirector( director, cineSlot, ev.camera );

		prevPos = ev.camera.pose.positionCm;
		prevVel = ev.camera.velocityCmPerSec;
		prevFocal = ev.camera.pose.lens.focalLengthMm;
	}

	ORRA_CHECK( sawBlendingIn && sawFull && sawBlendingOut && sawReturnedToGame );
	// Smooth C1/C2 trajectory guarantees tiny per-frame position/velocity/FOV deltas across BOTH handoffs!
	ORRA_CHECK( maxPosStepErr < 0.75f ); // < 0.75 cm integration residual at 60 fps
	ORRA_CHECK( maxVelJump < 85.0f );	 // Smooth bounded acceleration (zero velocity step discontinuity!)
	ORRA_CHECK( maxFocalJump < 1.5f );	 // Smooth FOV pull (zero lens jump!)

	// At the end of blend-out, pose must have returned EXACTLY to the live gameplay camera!
	const LiveCameraInput endGameCam = evalLiveGameCam( 210.0 * dt );
	SequenceEvaluation evEnd{};
	player.evaluate( evEnd, &endGameCam );
	ORRA_CHECK( evEnd.camera.handoffPhase == HandoffPhase::Inactive );
	ORRA_CHECK( nearVec3( evEnd.camera.pose.positionCm, endGameCam.pose.positionCm, 1e-3f ) );
	ORRA_CHECK( nearVec3( evEnd.camera.velocityCmPerSec, endGameCam.velocityCmPerSec, 1e-3f ) );
	ORRA_CHECK( nearFloat( evEnd.camera.pose.lens.focalLengthMm, gameLens.focalLengthMm, 1e-3f ) );

	// Also verify Bollo Critically-Damped InertialSpringC1 mode matches exact C1 start pose & velocity!
	{
		SequenceAsset springSeq =
			SequenceBuilder( 78u, "SpringInertialHandoff" )
				.setDurationSeconds( 2.0 )
				.setBlendIn( 0.8f, HandoffBlendMode::InertialSpringC1 )
				.setHandoffSpringOmega( 12.0f )
				.addCameraLookAt( 0.0, { 100.0f, -200.0f, 160.0f }, { 100.0f, 0.0f, 150.0f }, cineLens )
				.addCameraLookAt( 2.0, { 200.0f, -200.0f, 160.0f }, { 200.0f, 0.0f, 150.0f }, cineLens )
				.build();
		SequencePlayer sp;
		sp.bind( springSeq );
		sp.playWithBlendIn( startGameCam, 0.8f, false );
		SequenceEvaluation s0{}, sMid{};
		sp.evaluate( s0, &startGameCam );
		ORRA_CHECK( nearVec3( s0.camera.pose.positionCm, startGameCam.pose.positionCm, 1e-3f ) );
		ORRA_CHECK( nearVec3( s0.camera.velocityCmPerSec, startGameCam.velocityCmPerSec, 1e-3f ) );
		for ( int i = 0; i < 48; ++i )
			sp.step( dt, sMid, nullptr, &startGameCam );
		ORRA_CHECK( sMid.camera.handoffPhase == HandoffPhase::CutsceneFull );
	}

	std::printf( "[PASS] 3. Seamless C1/C2 Gameplay<->Cutscene<->Gameplay handoff (maxPosErr=%.3fcm, "
				 "maxVelJump=%.1fcm/s, maxFovJump=%.2fmm)\n",
				 maxPosStepErr, maxVelJump, maxFocalJump );
}

// ============================================================================
// 4. Sequencer: Facial FACS, Lip-Sync Co-Articulation, Gaze + Blink-Masking &
//    Independent Resting Micro-Timing
// ============================================================================
void testFacialLipSyncGazeAndResting() {
	SequenceAsset seq =
		SequenceBuilder( 88u, "DialoguePerformance" )
			.setFrameRate( FrameRate::fps60() )
			.setDurationSeconds( 2.0 )
			// Authored upper-face brow raise + deliberate blink at t=1.0s
			.addFacsKey( 0.0, FacsChannel::BrowInnerUp, 0.15f, 1.0f )
			.addFacsKey( 0.5, FacsChannel::BrowInnerUp, 0.70f, 1.0f )
			.addFacsKey( 0.85, FacsChannel::EyeBlinkLeft, 0.0f, 1.0f )
			.addFacsKey( 1.00, FacsChannel::EyeBlinkLeft, 1.0f, 1.0f )
			.addFacsKey( 1.15, FacsChannel::EyeBlinkLeft, 0.0f, 1.0f )
			.addFacsKey( 0.85, FacsChannel::EyeBlinkRight, 0.0f, 1.0f )
			.addFacsKey( 1.00, FacsChannel::EyeBlinkRight, 1.0f, 1.0f )
			.addFacsKey( 1.15, FacsChannel::EyeBlinkRight, 0.0f, 1.0f )
			// Speech sequence: open vowel AA -> bilabial closure BMP -> rounded vowel UW
			.addViseme( 0.20, Viseme::AA, 0.95f, 0.12f, 0.06f, 0.08f )
			.addViseme( 0.36, Viseme::BMP, 1.00f, 0.06f, 0.05f, 0.06f )
			.addViseme( 0.46, Viseme::UW, 0.90f, 0.14f, 0.06f, 0.08f )
			// Eye gaze tracking a target 30 degrees to the left (+Y in head-local +X forward space)
			.addGazeKey( 0.0, { 300.0f, 173.2f, 160.0f }, 1.0f, 0.4f, 0.95f )
			.addGazeKey( 2.0, { 300.0f, 173.2f, 160.0f }, 1.0f, 0.4f, 0.95f )
			.build();

	SequencePlayer player;
	player.bind( seq );
	player.playImmediate( false );
	const simd_float3 headPos{ 0.0f, 0.0f, 160.0f };
	const simd_quatf headRot = simd_quaternion( 0.0f, 0.0f, 0.0f, 1.0f );

	// Verify anticipation co-articulation before AA onset at t=0.20 (anticipation = 0.06 -> active at t=0.17).
	SequenceEvaluation evAnt{}, evAA{}, evBMP{}, evUW{}, evBlink{};
	player.seek( 0.17 );
	player.setRestingClockSeconds( 1.0 ); // Away from spontaneous blink window
	player.evaluate( evAnt, nullptr, headPos, headRot );
	ORRA_CHECK( evAnt.facial.visemeWeights[static_cast<size_t>( Viseme::AA )] > 0.25f );

	// At AA peak: JawOpen is high and BrowInnerUp is preserved.
	player.seek( 0.25 );
	player.evaluate( evAA, nullptr, headPos, headRot );
	ORRA_CHECK( evAA.facial.dominantViseme == Viseme::AA );
	ORRA_CHECK( evAA.facial.facsWeights[static_cast<size_t>( FacsChannel::JawOpen )] > 0.50f );
	ORRA_CHECK( evAA.facial.facsWeights[static_cast<size_t>( FacsChannel::BrowInnerUp )] > 0.35f );

	// At BMP bilabial peak (t=0.39): bilabial closure punches through flanking vowels!
	player.seek( 0.39 );
	player.evaluate( evBMP, nullptr, headPos, headRot );
	ORRA_CHECK( evBMP.facial.dominantViseme == Viseme::BMP );
	ORRA_CHECK( evBMP.facial.facsWeights[static_cast<size_t>( FacsChannel::MouthClose )] > 0.65f );
	ORRA_CHECK( evBMP.facial.facsWeights[static_cast<size_t>( FacsChannel::JawOpen )] <
				evAA.facial.facsWeights[static_cast<size_t>( FacsChannel::JawOpen )] * 0.4f );

	// At UW peak (t=0.52): MouthPucker high & eye gaze clearly tracking +30 deg left with full weight!
	player.seek( 0.52 );
	player.evaluate( evUW, nullptr, headPos, headRot );
	ORRA_CHECK( evUW.facial.dominantViseme == Viseme::UW );
	ORRA_CHECK( evUW.facial.facsWeights[static_cast<size_t>( FacsChannel::MouthPucker )] > 0.55f );
	ORRA_CHECK( evUW.facial.effectiveGazeWeight > 0.95f );
	ORRA_CHECK( std::fabs( evUW.facial.eyeYawRad - 30.0f * kSeqDegToRad ) < 0.03f );

	// At blink peak (t=1.00): blink-masking suppresses effectiveGazeWeight sharply!
	player.seek( 1.00 );
	player.evaluate( evBlink, nullptr, headPos, headRot );
	ORRA_CHECK( evBlink.facial.blinkMaskFactor > 0.90f );
	ORRA_CHECK( evBlink.facial.effectiveGazeWeight < 0.10f );

	// Verify independent resting facial micro-timing continues even on an un-authored timeline!
	{
		SequenceAsset calmSeq = SequenceBuilder( 89u, "CalmListening" ).setDurationSeconds( 5.0 ).build();
		SequencePlayer restPlayer;
		restPlayer.bind( calmSeq );
		restPlayer.seek( 0.0 );
		restPlayer.setRestingClockSeconds( 0.055 ); // Inside spontaneous resting blink close peak
		SequenceEvaluation rBlink{}, rOpen{};
		restPlayer.evaluate( rBlink );
		restPlayer.setRestingClockSeconds( 2.0 ); // Mid-breath, eyes open
		restPlayer.evaluate( rOpen );
		ORRA_CHECK( rBlink.facial.restingBlinkWeight > 0.70f );
		ORRA_CHECK( rBlink.facial.facsWeights[static_cast<size_t>( FacsChannel::EyeBlinkLeft )] > 0.70f );
		ORRA_CHECK( rOpen.facial.restingBlinkWeight < 0.01f );
		ORRA_CHECK( rOpen.facial.facsWeights[static_cast<size_t>( FacsChannel::NostrilFlare )] > 0.01f );
	}

	std::printf(
		"[PASS] 4. Facial FACS, co-articulated lip-sync visemes, blink-masked gaze & resting micro-timing\n" );
}

// ============================================================================
// 5. Sequencer: Weather/Lighting Override Blend-Out & Circular Midnight ToD
// ============================================================================
void testAtmosphereOverrideBlendOut() {
	AtmosphereState liveDryWorld{};
	liveDryWorld.timeOfDayHours = 14.0f;
	liveDryWorld.sunIntensityScale = 1.0f;
	liveDryWorld.rainIntensity = 0.0f;
	liveDryWorld.stormIntensity = 0.0f;
	liveDryWorld.wetness = 0.0f;
	liveDryWorld.fogDensity = 0.01f;

	AtmosphereState stormStart = liveDryWorld;
	stormStart.timeOfDayHours = 23.5f;
	stormStart.rainIntensity = 0.9f;
	stormStart.stormIntensity = 0.85f;
	stormStart.wetness = 0.95f;
	stormStart.fogDensity = 0.25f;

	AtmosphereState stormAfterMidnight = stormStart;
	stormAfterMidnight.timeOfDayHours = 0.5f; // Crosses midnight shortest-path!

	SequenceAsset seq = SequenceBuilder( 91u, "StormFlashback" )
							.setDurationSeconds( 3.0 )
							.addAtmosphereKey( 0.0, stormStart, 0.0f, kAtmoMaskAll )
							.addAtmosphereKey( 1.0, stormStart, 1.0f, kAtmoMaskAll )
							.addAtmosphereKey( 2.0, stormAfterMidnight, 1.0f, kAtmoMaskAll )
							.addAtmosphereKey( 3.0, stormAfterMidnight, 0.0f, kAtmoMaskAll )
							.build();

	SequencePlayer player;
	player.bind( seq );
	SequenceEvaluation evMid{}, evEnd{};

	// At t=1.5 (halfway between 23:30 and 00:30): circular interpolation must hit midnight (~0.0h or 24.0h),
	// NEVER 12:00 noon!
	player.seek( 1.5 );
	player.evaluate( evMid );
	const AtmosphereState midWorld = blendAtmosphereWithWorld( liveDryWorld, evMid.atmosphere );
	const float distFromMidnight = std::min( midWorld.timeOfDayHours, 24.0f - midWorld.timeOfDayHours );
	ORRA_CHECK( distFromMidnight < 0.05f );
	ORRA_CHECK( nearFloat( midWorld.rainIntensity, 0.9f, 1e-3f ) );
	ORRA_CHECK( nearFloat( midWorld.wetness, 0.95f, 1e-3f ) );

	// At t=3.0 (overrideWeight == 0.0): blends cleanly back to BIT-IDENTICAL dry live world (zero stuck
	// wetness)!
	player.seek( 3.0 );
	player.evaluate( evEnd );
	const AtmosphereState restoredWorld = blendAtmosphereWithWorld( liveDryWorld, evEnd.atmosphere );
	ORRA_CHECK( std::memcmp( &restoredWorld, &liveDryWorld, sizeof( AtmosphereState ) ) == 0 );

	std::printf( "[PASS] 5. Atmosphere/weather override circular midnight ToD & exact dry blend-out\n" );
}

// ============================================================================
// 6. Sequencer: Exact Once-Per-Crossing EventBus Firing (Scrub-Back & Forward!)
// ============================================================================
void testExactOncePerCrossingEvents() {
	EventBus bus;
	SequencePlayer::registerEventChannels( bus );
	auto audioCursor = bus.subscribe<SequenceAudioCueEvent>();
	auto trigCursor = bus.subscribe<SequenceTriggerEvent>();

	SequenceAsset seq =
		SequenceBuilder( 105u, "CuePrecisionTest" )
			.setFrameRate( FrameRate::fps60() )
			.setDurationSeconds( 2.0 )
			.addAudioCue( 0.50, 1001u, 0xABCD1234ull, 7u, 0.9f, 1.0f, { 10, 20, 30 }, 1.0f,
						  EventFirePolicy::OncePerForwardCrossing )
			.addAudioCue( 1.25, 1002u, 0xABCD5678ull, 7u, 1.0f, 1.0f, { 10, 20, 30 }, 1.0f,
						  EventFirePolicy::OncePerForwardCrossing )
			.addEventTrigger( 0.50, 2001u, 1u, 7u, 1.5f, 2.5f, 3.5f, 0x1u, EventFirePolicy::OncePerRun )
			.addEventTrigger( 1.25, 2002u, 2u, 7u, 4.0f, 5.0f, 6.0f, 0x2u,
							  EventFirePolicy::OncePerForwardCrossing )
			.build();

	SequencePlayer player;
	player.bind( seq );
	player.playImmediate( false );

	constexpr double dt = 1.0 / 60.0;
	uint32_t audioCount = 0u;
	uint32_t trig2001Count = 0u;
	uint32_t trig2002Count = 0u;

	auto drainCounts = [&]() {
		bus.flush();
		bus.drainEach( audioCursor, [&]( const auto& ) { ++audioCount; } );
		bus.drainEach( trigCursor, [&]( const auto& env ) {
			if ( env.payload.eventId == 2001u )
				++trig2001Count;
			if ( env.payload.eventId == 2002u )
				++trig2002Count;
		} );
	};

	// Pass 1: step forward across t=0..1.5s -> every cue fires exactly ONCE!
	SequenceEvaluation ev{};
	for ( int f = 0; f < 90; ++f )
		player.step( dt, ev, &bus );
	drainCounts();
	ORRA_CHECK( audioCount == 2u );
	ORRA_CHECK( trig2001Count == 1u );
	ORRA_CHECK( trig2002Count == 1u );

	// Stationary zero-dt evaluations at exact cue timestamp must fire ZERO times!
	player.seek( 0.50 );
	player.step( 0.0, ev, &bus );
	player.step( 0.0, ev, &bus );
	drainCounts();
	ORRA_CHECK( audioCount == 2u && trig2001Count == 1u && trig2002Count == 1u );

	// Scrub backward from 1.5s to 0.25s -> ZERO events fired during backward scrub!
	player.seek( 1.50 );
	player.seek( 0.25 );
	drainCounts();
	ORRA_CHECK( audioCount == 2u && trig2001Count == 1u && trig2002Count == 1u );

	// Pass 2: step forward from 0.25s across 0.50s and 1.25s again:
	//   - OncePerRun trigger 2001 MUST NOT double-fire (stays 1)!
	//   - OncePerForwardCrossing cues (audio 1001/1002 & trigger 2002) re-fire cleanly once each!
	for ( int f = 0; f < 75; ++f )
		player.step( dt, ev, &bus );
	drainCounts();
	ORRA_CHECK( trig2001Count == 1u );
	ORRA_CHECK( audioCount == 4u );
	ORRA_CHECK( trig2002Count == 2u );

	std::printf(
		"[PASS] 6. Exact once-per-crossing EventBus firing (zero double-fire on scrub/rewind & zero-dt)\n" );
}

// ============================================================================
// 7. Sequencer: Actor Clip Blending, Binary ("OSQ1") & JSON Serialization,
//    Zero Steady-State Allocations & Throughput Benchmark
// ============================================================================
void testSequencerActorsSerializationAndZeroAllocBench() {
	const Uuid clipIdle = makeUuid( 0x1111, 0xAAAA );
	const Uuid clipWalk = makeUuid( 0x2222, 0xBBBB );

	SequenceAsset seq =
		SequenceBuilder( 202u, "FullMultiTrackBench" )
			.setFrameRate( FrameRate::fps60() )
			.setDurationSeconds( 4.0 )
			.addCameraLookAt( 0.0, { 0, -300, 160 }, { 0, 0, 150 } )
			.addCameraLookAt( 2.0, { 200, -250, 175 }, { 100, 0, 150 } )
			.addCameraLookAt( 4.0, { 400, -200, 165 }, { 200, 0, 150 } )
			.addFacsKey( 0.0, FacsChannel::MouthSmileLeft, 0.1f )
			.addFacsKey( 2.0, FacsChannel::MouthSmileLeft, 0.8f )
			.addViseme( 0.5, Viseme::AA, 0.9f, 0.08f )
			.addViseme( 0.7, Viseme::BMP, 1.0f, 0.06f )
			.addGazeKey( 0.0, { 300, 100, 160 } )
			.addGazeKey( 4.0, { 300, -100, 160 } )
			.addAtmosphereKey( 0.0, AtmosphereState{}, 0.25f )
			.addAtmosphereKey( 4.0, AtmosphereState{}, 0.0f )
			.addAudioCue( 1.0, 501u, 0xDEADBEEFull, 1u )
			.addEventTrigger( 2.0, 601u, 1u, 1u, 1.0f, 2.0f, 3.0f )
			.addActorTransformKey( 1u, 0.0, { 0, 0, 0 }, simd_quaternion( 0.0f, 0.0f, 0.0f, 1.0f ) )
			.addActorTransformKey( 1u, 4.0, { 400, 0, 0 },
								   simd_quaternion( 0.5f, simd_float3{ 0.0f, 0.0f, 1.0f } ) )
			.addActorClip( 1u, 10u, clipIdle, 0.0, 2.2, 0.0f, 1.0f, 0.2f, 0.4f, 1.0f, true )
			.addActorClip( 1u, 11u, clipWalk, 1.8, 4.0, 0.0f, 1.0f, 0.4f, 0.2f, 1.0f, true )
			.build();

	// Verify overlapping clip cross-fade at t=2.0 (both clips active with smooth weights!).
	{
		SequencePlayer p;
		p.bind( seq );
		p.seek( 2.0 );
		SequenceEvaluation ev{};
		p.evaluate( ev );
		const ActorEvalSample* a = ev.findActor( 1u );
		ORRA_CHECK( a != nullptr );
		ORRA_CHECK( a->activeClipCount == 2u );
		ORRA_CHECK( a->activeClips[0].clipId == 10u && a->activeClips[0].blendWeight > 0.4f );
		ORRA_CHECK( a->activeClips[1].clipId == 11u && a->activeClips[1].blendWeight > 0.4f );
		ORRA_CHECK( nearVec3( a->positionCm, simd_float3{ 200.0f, 0.0f, 0.0f }, 1.0f ) );
	}

	// Binary ("OSQ1") serialization round-trip + negative controls!
	{
		const std::vector<uint8_t> bin = serializeSequenceBinary( seq );
		auto decoded = deserializeSequenceBinary( bin );
		ORRA_CHECK( decoded );
		const SequenceAsset& rt = decoded.value();
		ORRA_CHECK( rt.sequenceId == seq.sequenceId && rt.name == seq.name );
		ORRA_CHECK( rt.cameraKeys.size() == seq.cameraKeys.size() );
		ORRA_CHECK( rt.actorSlices.size() == seq.actorSlices.size() );
		ORRA_CHECK( rt.actorTransformKeys.size() == seq.actorTransformKeys.size() );
		ORRA_CHECK( rt.actorClips.size() == seq.actorClips.size() );

		SequencePlayer pA, pB;
		pA.bind( seq );
		pB.bind( rt );
		pA.seek( 1.75 );
		pB.seek( 1.75 );
		SequenceEvaluation eA{}, eB{};
		pA.evaluate( eA );
		pB.evaluate( eB );
		ORRA_CHECK( nearVec3( eA.camera.pose.positionCm, eB.camera.pose.positionCm, 1e-5f ) );
		ORRA_CHECK( nearVec3( eA.actors[0].positionCm, eB.actors[0].positionCm, 1e-5f ) );

		// Negative controls: corrupt byte, bad magic, truncated buffer
		std::vector<uint8_t> corrupt = bin;
		corrupt.back() ^= 0x55u;
		auto cRes = deserializeSequenceBinary( corrupt );
		ORRA_CHECK( !cRes && cRes.error() == SequencerError::CorruptChecksum );

		std::vector<uint8_t> badMagic = bin;
		badMagic[0] ^= 0xFFu;
		auto mRes = deserializeSequenceBinary( badMagic );
		ORRA_CHECK( !mRes && mRes.error() == SequencerError::BadMagic );

		auto tRes = deserializeSequenceBinary( std::span<const uint8_t>( bin.data(), 16u ) );
		ORRA_CHECK( !tRes && tRes.error() == SequencerError::TruncatedBuffer );
	}

	// Strict JSON serialization round-trip + negative control!
	{
		const std::string json = serializeSequenceJson( seq );
		auto parsed = deserializeSequenceJson( json );
		ORRA_CHECK( parsed );
		ORRA_CHECK( parsed.value().sequenceId == seq.sequenceId );
		ORRA_CHECK( parsed.value().cameraKeys.size() == seq.cameraKeys.size() );
		ORRA_CHECK( parsed.value().visemeKeys.size() == seq.visemeKeys.size() );
		ORRA_CHECK( parsed.value().eventTriggers.size() == seq.eventTriggers.size() );

		auto badJson = deserializeSequenceJson( "{not valid json" );
		ORRA_CHECK( !badJson && badJson.error() == SequencerError::JsonParseError );
	}

	// Zero steady-state heap allocations & M5 Max single-core throughput benchmark!
	EventBus bus;
	SequencePlayer::registerEventChannels( bus );
	auto audioCur = bus.subscribe<SequenceAudioCueEvent>();
	auto trigCur = bus.subscribe<SequenceTriggerEvent>();

	SequencePlayer player;
	player.bind( seq );
	const LiveCameraInput liveCam{};
	player.playWithBlendIn( liveCam, 0.5f, true );
	SequenceEvaluation evalOut{};

	// Warm up caches
	player.step( 1.0 / 60.0, evalOut, &bus, &liveCam );
	bus.flush();
	(void)bus.drain( audioCur );
	(void)bus.drain( trigCur );

	constexpr uint32_t kIters = 10000u;
	const uint64_t t0 = engine::core::readHardwareCounter();
	{
		ZeroAllocScope guard;
		for ( uint32_t i = 0u; i < kIters; ++i ) {
			if ( ( i & 255u ) == 0u ) {
				player.seek( 0.1 );
				bus.flush();
				(void)bus.drain( audioCur );
				(void)bus.drain( trigCur );
			}
			player.step( 1.0 / 60.0, evalOut, &bus, &liveCam );
			player.evaluate( evalOut, &liveCam );
		}
		ORRA_CHECK( guard.allocations() == 0u );
	}
	const double elapsedUs = static_cast<double>( engine::core::readHardwareCounter() - t0 ) * 1e6 /
							 static_cast<double>( engine::core::hardwareCounterFreqHz() );
	const double nsPerEval = ( elapsedUs * 1000.0 ) / static_cast<double>( kIters * 2u );

	// Build a realistic 60-second AAA dialogue + multi-camera cutscene (52 FACS channels x 20 keys + 60 visemes
	// + 30 camera keys + 30 actor transforms + 24 cues) to measure exact bytes/track-keyframe vs UE 5.9!
	SequenceBuilder realisticBuilder( 303u, "RealisticDialogueCutscene" );
	realisticBuilder.setFrameRate( FrameRate::fps24() ).setDurationSeconds( 60.0 );
	for ( uint32_t i = 0u; i < 30u; ++i ) {
		const double t = static_cast<double>( i ) * 2.0;
		realisticBuilder.addCameraLookAt( t, { float( i ) * 40.0f, -250.0f, 160.0f },
										  { float( i ) * 20.0f, 0.0f, 155.0f } );
		realisticBuilder.addActorTransformKey( 1u, t, { float( i ) * 20.0f, 0.0f, 0.0f },
											   simd_quaternion( 0.0f, 0.0f, 0.0f, 1.0f ) );
	}
	for ( uint8_t ch = 0u; ch < 52u; ++ch ) {
		for ( uint32_t k = 0u; k < 20u; ++k )
			realisticBuilder.addFacsChannelKey( static_cast<double>( k ) * 3.0, ch,
												static_cast<float>( ( k + ch ) % 10u ) * 0.1f );
	}
	for ( uint32_t v = 0u; v < 60u; ++v )
		realisticBuilder.addViseme( static_cast<double>( v ) * 0.95, static_cast<Viseme>( 1u + ( v % 24u ) ),
									0.9f );
	for ( uint32_t e = 0u; e < 24u; ++e )
		realisticBuilder.addEventTrigger( static_cast<double>( e ) * 2.5, 1000u + e );
	const SequenceAsset realisticSeq = realisticBuilder.build();
	SequencePlayer realisticPlayer;
	realisticPlayer.bind( realisticSeq );

	// Exact compact size invariants (>10x smaller than UE 5.9 ULevelSequence + UMovieScene UObjects!)
	ORRA_CHECK( sizeof( FacsKeyframe ) == 8u );
	ORRA_CHECK( sizeof( VisemeKeyframe ) == 12u );
	ORRA_CHECK( sizeof( CameraTrackKey ) == 88u );
	ORRA_CHECK( sizeof( ActorTransformKey ) == 64u );
	ORRA_CHECK( realisticSeq.averageBytesPerKeyframe() < 16.0 );
	ORRA_CHECK( realisticSeq.memoryFootprintBytes() < 24u * 1024u ); // < 24 KiB vs UE 5.9 ~250-400 KiB!
	ORRA_CHECK( realisticPlayer.instanceMemoryBytes() < 512u );		 // < 512 B vs UE 5.9 ~150+ KiB!

	std::printf( "[PASS] 7. Sequencer actors, OSQ1 binary/JSON round-trip, 0 heap allocs (%.1f ns/eval, %.2fM "
				 "evals/s)\n",
				 nsPerEval, 1000.0 / std::max( nsPerEval, 1.0 ) );
	std::printf( "       Sequencer Memory: %.2f B/keyframe avg (FACS=%zuB, Viseme=%zuB, Gaze=%zuB, Event=%zuB, "
				 "Actor=%zuB, Cam=%zuB)\n",
				 realisticSeq.averageBytesPerKeyframe(), sizeof( FacsKeyframe ), sizeof( VisemeKeyframe ),
				 sizeof( GazeKeyframe ), sizeof( EventTriggerKey ), sizeof( ActorTransformKey ),
				 sizeof( CameraTrackKey ) );
	std::printf( "       60s Cutscene RAM: %.2f KiB shared asset (%zu keys) + %zu B player instance (>15x "
				 "smaller than UE 5.9)\n",
				 static_cast<double>( realisticSeq.memoryFootprintBytes() ) / 1024.0,
				 realisticSeq.totalKeyframeCount(), realisticPlayer.instanceMemoryBytes() );
}

// ============================================================================
// Helper: Build Realistic 64-Cell (8x8 km) Open World for Partition & Benchmarks
// ============================================================================
struct TestOpenWorld {
	WorldPartitionConfig cfg{};
	SourceMeshLibrary meshes{};
	WorldPartitionGrid grid{};
};

TestOpenWorld build64CellOpenWorld( bool injectOverloadedCell = false ) {
	TestOpenWorld w{};
	ConfigRegistry reg;
	w.cfg = *WorldPartitionConfig::loadDefaultConfig( reg ).value();
	w.grid.reset( w.cfg );

	// Register 4 rich architectural / foliage / rock meshes in shared SourceMeshLibrary.
	const uint32_t meshBuilding = w.meshes.addMesh(
		SourceMesh::makeSubdividedBlock( { 1400.0f, 1200.0f, 2200.0f }, 4u, 4u, 6u, 0xFFC8C2BAu ) ); // 256 tris
	const uint32_t meshKeep = w.meshes.addMesh(
		SourceMesh::makeSubdividedBlock( { 2200.0f, 2200.0f, 3600.0f }, 5u, 5u, 6u, 0xFFB0ACA6u ) ); // 340 tris
	const uint32_t meshCanopy = w.meshes.addMesh(
		SourceMesh::makeSubdividedBlock( { 750.0f, 750.0f, 900.0f }, 3u, 3u, 3u, 0xFF447838u ) ); // 108 tris
	const uint32_t meshBoulder = w.meshes.addMesh(
		SourceMesh::makeSubdividedBlock( { 500.0f, 450.0f, 350.0f }, 2u, 2u, 2u, 0xFF7A7872u ) ); // 48 tris

	const float cs = w.cfg.cellSizeCm();
	uint64_t nextId = 1ull;

	for ( uint32_t cy = 0u; cy < w.cfg.gridCellsY; ++cy ) {
		for ( uint32_t cx = 0u; cx < w.cfg.gridCellsX; ++cx ) {
			const float baseX = w.cfg.worldOriginCm.x + static_cast<float>( cx ) * cs;
			const float baseY = w.cfg.worldOriginCm.y + static_cast<float>( cy ) * cs;
			const uint32_t cellSeed = ( cx * 73856093u ) ^ ( cy * 19349663u );

			// 12 static architectural/terrain meshes per cell (~3,300 tris/cell -> ~211,000 tris across 64
			// cells!)
			for ( uint32_t k = 0u; k < 12u; ++k ) {
				const float fx =
					0.12f + 0.76f * ( static_cast<float>( ( k * 5u + ( cellSeed & 7u ) ) % 11u ) / 10.0f );
				const float fy =
					0.12f +
					0.76f * ( static_cast<float>( ( k * 7u + ( ( cellSeed >> 3u ) & 7u ) ) % 11u ) / 10.0f );
				WorldPlacement p{};
				p.placementId = nextId++;
				p.assetUuid = makeUuid( nextId, 0x100u );
				p.kind = PlacementKind::StaticMesh;
				p.meshIndex = ( k == 0u ) ? meshKeep : ( ( k < 8u ) ? meshBuilding : meshBoulder );
				p.materialId = static_cast<uint16_t>( k % 6u );
				p.surfaceDomain = static_cast<uint16_t>( k % 3u );
				p.positionCm = simd_float3{ baseX + fx * cs, baseY + fy * cs, 1000.0f };
				p.halfExtentsCm = ( k == 0u ) ? simd_float3{ 2200.0f, 2200.0f, 3600.0f }
											  : simd_float3{ 1400.0f, 1200.0f, 2200.0f };
				p.rotation =
					simd_quaternion( static_cast<float>( k ) * 0.35f, simd_float3{ 0.0f, 0.0f, 1.0f } );
				p.textureFootprintBytes =
					512ull * 1024ull; // ~7.5 MiB/cell ASTC 6x6 -> ~205 MiB peak across all 4 rings!
				p.importance = ( k == 0u ) ? 1.5f : 1.0f;
				auto added = w.grid.addPlacement( p );
				ORRA_CHECK( added );
			}

			// 6 foliage canopy placements per cell
			for ( uint32_t k = 0u; k < 6u; ++k ) {
				WorldPlacement p{};
				p.placementId = nextId++;
				p.assetUuid = makeUuid( nextId, 0x200u );
				p.kind = PlacementKind::FoliageLayer;
				p.meshIndex = meshCanopy;
				p.materialId = 10u;
				p.surfaceDomain = 3u;
				p.positionCm = simd_float3{ baseX + ( 0.18f + 0.13f * static_cast<float>( k ) ) * cs,
											baseY + ( 0.80f - 0.11f * static_cast<float>( k ) ) * cs, 450.0f };
				p.halfExtentsCm = simd_float3{ 750.0f, 750.0f, 900.0f };
				p.textureFootprintBytes = 256ull * 1024ull;
				ORRA_CHECK( w.grid.addPlacement( p ) );
			}

			// 2 lights, 2 cover anchors, 1 audio zone, 1 GI volume per cell
			for ( uint32_t l = 0u; l < 2u; ++l ) {
				WorldPlacement p{};
				p.placementId = nextId++;
				p.kind = PlacementKind::Light;
				p.positionCm = simd_float3{ baseX + ( 0.3f + 0.4f * static_cast<float>( l ) ) * cs,
											baseY + 0.5f * cs, 600.0f };
				ORRA_CHECK( w.grid.addPlacement( p ) );
			}
			for ( uint32_t c = 0u; c < 2u; ++c ) {
				WorldPlacement p{};
				p.placementId = nextId++;
				p.kind = PlacementKind::CoverAnchor;
				p.positionCm = simd_float3{ baseX + 0.4f * cs,
											baseY + ( 0.3f + 0.4f * static_cast<float>( c ) ) * cs, 100.0f };
				ORRA_CHECK( w.grid.addPlacement( p ) );
			}
			{
				WorldPlacement p{};
				p.placementId = nextId++;
				p.kind = PlacementKind::AudioZone;
				p.positionCm = simd_float3{ baseX + 0.5f * cs, baseY + 0.5f * cs, 200.0f };
				p.audioFootprintBytes = 512ull * 1024ull;
				ORRA_CHECK( w.grid.addPlacement( p ) );
			}
			{
				WorldPlacement p{};
				p.placementId = nextId++;
				p.kind = PlacementKind::GiVolume;
				p.positionCm = simd_float3{ baseX + 0.5f * cs, baseY + 0.5f * cs, 1200.0f };
				p.halfExtentsCm = simd_float3{ cs * 0.4f, cs * 0.4f, 1200.0f };
				p.giFootprintBytes = 256ull * 1024ull;
				ORRA_CHECK( w.grid.addPlacement( p ) );
			}
		}
	}

	if ( injectOverloadedCell ) {
		// Negative control: intentionally overload cell (5, 3) with massive unstreamed 8K texture + GI + audio
		// budgets!
		const float ox = w.cfg.worldOriginCm.x + 5.5f * cs;
		const float oy = w.cfg.worldOriginCm.y + 3.5f * cs;
		WorldPlacement overload{};
		overload.placementId = nextId++;
		overload.assetUuid = makeUuid( 0xBAD0, 0xCAFE );
		overload.kind = PlacementKind::StaticMesh;
		overload.meshIndex = meshKeep;
		overload.materialId = 99u;
		overload.surfaceDomain = 0u;
		overload.positionCm = simd_float3{ ox, oy, 1500.0f };
		overload.halfExtentsCm = simd_float3{ 2500.0f, 2500.0f, 4000.0f };
		overload.textureFootprintBytes =
			320ull * kBytesPerMiB; // Blows past lean Near (192 MiB) & Total (384 MiB)!
		overload.giFootprintBytes = 48ull * kBytesPerMiB;
		overload.dynamicReserveBytes = 32ull * kBytesPerMiB;
		ORRA_CHECK( w.grid.addPlacement( overload ) );
	}

	return w;
}

// ============================================================================
// 8. WorldPartition: 64-Cell (8x8 km) 18-Core Slicing, StaticTileView Round-Trip,
//    HLOD Reduction & Monotonicity, 4-Key-Time GI Determinism, Budget Heatmap,
//    DebugDraw Zero-Alloc Export & M5 Max Scaling Benchmarks
// ============================================================================
void testWorldPartitionHlodGiAndBudget() {
	TestOpenWorld world = build64CellOpenWorld( false );
	ORRA_CHECK( world.grid.cells().size() == 64u );

	// 8a. 1T vs 18T parallel StaticTileBlob slicing + strict bitwise determinism!
	WorldSliceResult slice1T = WorldTileSlicer::sliceWorldParallel( world.grid, world.meshes, 1u );
	WorldSliceResult sliceNT = WorldTileSlicer::sliceWorldParallel( world.grid, world.meshes, 0u );

	ORRA_CHECK( slice1T.leafTiles.size() == 64u );
	ORRA_CHECK( sliceNT.leafTiles.size() == 64u );
	ORRA_CHECK( sliceNT.totalTriangles > 150000ull );
	ORRA_CHECK( slice1T.totalTriangles == sliceNT.totalTriangles );
	ORRA_CHECK( slice1T.totalVertices == sliceNT.totalVertices );
	ORRA_CHECK( slice1T.totalBlobBytes == sliceNT.totalBlobBytes );

	for ( size_t i = 0u; i < 64u; ++i ) {
		ORRA_CHECK( slice1T.leafTiles[i].blob == sliceNT.leafTiles[i].blob );
		ORRA_CHECK( slice1T.leafTiles[i].geometryHash == sliceNT.leafTiles[i].geometryHash );
	}

	// 8b. Round-trip validate ALL 64 StaticTileBlobs via StaticTileView::open() with ZERO heap allocations!
	{
		// Build a broad frustum covering the origin cell to exercise cullFrustumNEON cleanly.
		const CameraPose cam =
			CameraPose::lookAt( { -409600.0f, -409600.0f, 3000.0f }, { 0.0f, 0.0f, 1000.0f } );
		const simd_float4x4 vp = cam.viewProjMatrix( 16.0f / 9.0f );
		const simd_float4 row0{ vp.columns[0].x, vp.columns[1].x, vp.columns[2].x, vp.columns[3].x };
		const simd_float4 row1{ vp.columns[0].y, vp.columns[1].y, vp.columns[2].y, vp.columns[3].y };
		const simd_float4 row2{ vp.columns[0].z, vp.columns[1].z, vp.columns[2].z, vp.columns[3].z };
		const simd_float4 row3{ vp.columns[0].w, vp.columns[1].w, vp.columns[2].w, vp.columns[3].w };
		const simd_float4 planes[6] = {
			row3 + row0, // left
			row3 - row0, // right
			row3 + row1, // bottom
			row3 - row1, // top
			row3 - row2, // near (reversed-Z: z <= w)
			row2,		 // far  (reversed-Z: z >= 0)
		};

		uint32_t totalCulledSurvivors = 0u;
		ZeroAllocScope guard;
		for ( const auto& tile : sliceNT.leafTiles ) {
			auto opened = StaticTileView::open( tile.blob );
			ORRA_CHECK( opened );
			const auto& view = opened.value();
			ORRA_CHECK( view.header().tileX == tile.coord.x && view.header().tileY == tile.coord.y );
			ORRA_CHECK( view.header().lodLevel == 0u );
			ORRA_CHECK( view.vertices().size() == tile.vertexCount );
			ORRA_CHECK( view.indices().size() == tile.triangleCount * 3u );
			ORRA_CHECK( view.clusters().size() == tile.clusterCount );
			ORRA_CHECK( view.bvhNodes().size() == tile.bvhNodeCount );
			ORRA_CHECK( view.occluders().size() == tile.occluderCount );
			ORRA_CHECK( tile.occluderCount > 0u );

			view.cullFrustumNEON( planes, tile.anchorCm, kFilterBitMain,
								  [&]( const engine::core::TileClusterBatch& ) { ++totalCulledSurvivors; } );
		}
		ORRA_CHECK( guard.allocations() == 0u );
		ORRA_CHECK( totalCulledSurvivors > 0u );
	}

	// Negative Controls on StaticTileView::open(): corrupt CRC32, bad magic, truncated blob, bad OffsetPtr!
	{
		const auto& sample = sliceNT.leafTiles[0].blob;
		std::vector<uint8_t> corrupt = sample;
		corrupt.back() ^= 0x80u;
		auto cRes = StaticTileView::open( corrupt );
		ORRA_CHECK( !cRes && cRes.error() == PartitionError::CorruptChecksum );

		std::vector<uint8_t> badMagic = sample;
		badMagic[0] ^= 0xFFu;
		auto mRes = StaticTileView::open( badMagic );
		ORRA_CHECK( !mRes && mRes.error() == PartitionError::BadMagic );

		auto tRes = StaticTileView::open( std::span<const uint8_t>( sample.data(), 32u ) );
		ORRA_CHECK( !tRes && tRes.error() == PartitionError::TruncatedBlob );

		// Corrupt OffsetPtr inside header AND recompute CRC32 so we prove pointer bounds check triggers!
		std::vector<uint8_t> badPtr = sample;
		auto* hdr = reinterpret_cast<engine::core::StaticTileHeader*>( badPtr.data() );
		hdr->vertices.setRawOffset( 0x3FFFFFFF ); // Way past end of blob!
		hdr->crc32 = 0u;
		hdr->crc32 = engine::core::fastCrc32( badPtr );
		auto pRes = StaticTileView::open( badPtr );
		ORRA_CHECK( !pRes && pRes.error() == PartitionError::InvalidOffsetPtr );
	}

	// 8c. Hierarchical Level-of-Detail (HLOD) Proxy Builder (1T vs 18T determinism + cross-fade monotonicity!)
	HlodHierarchy hlod1T = HlodBuilder::buildHierarchyParallel( world.cfg, slice1T, 1u );
	HlodHierarchy hlodNT = HlodBuilder::buildHierarchyParallel( world.cfg, sliceNT, 0u );

	ORRA_CHECK( hlodNT.levels.size() == 3u );
	ORRA_CHECK( hlodNT.levels[0].size() == 16u ); // 4x4 HLOD1 nodes
	ORRA_CHECK( hlodNT.levels[1].size() == 4u );  // 2x2 HLOD2 nodes
	ORRA_CHECK( hlodNT.levels[2].size() == 1u );  // 1x1 HLOD3 Vista node

	for ( size_t lvl = 0u; lvl < hlodNT.levels.size(); ++lvl ) {
		ORRA_CHECK( hlod1T.levels[lvl].size() == hlodNT.levels[lvl].size() );
		const auto& st = hlodNT.levelStats[lvl];
		// Every HLOD level must achieve genuine dramatic triangle & memory reduction!
		ORRA_CHECK( st.proxyTriangles > 0ull );
		ORRA_CHECK( st.triangleReductionRatio() >= 0.65f );
		ORRA_CHECK( st.memoryReductionRatio() >= 0.55f );

		for ( size_t i = 0u; i < hlodNT.levels[lvl].size(); ++i ) {
			const auto& n1 = hlod1T.levels[lvl][i];
			const auto& nN = hlodNT.levels[lvl][i];
			ORRA_CHECK( n1.proxyBlob == nN.proxyBlob ); // Bit-exact 1T == 18T determinism!

			// Validate every HLOD proxy StaticTileBlob via StaticTileView!
			auto opened = StaticTileView::open( nN.proxyBlob );
			ORRA_CHECK( opened );
			ORRA_CHECK( opened.value().header().lodLevel == static_cast<uint32_t>( lvl + 1u ) );
			for ( const auto& cl : opened.value().clusters() )
				ORRA_CHECK( ( cl.filterBits & kFilterBitParentProxy ) != 0u );
		}
	}

	// Verify Decima parent/child cross-fade distance monotonicity & zero visibility holes!
	{
		const auto& leaf0 = sliceNT.leafTiles[0];
		const auto& st1 = hlodNT.levelStats[0];
		const auto& st2 = hlodNT.levelStats[1];
		const auto& st3 = hlodNT.levelStats[2];

		ORRA_CHECK( nearFloat( leaf0.childFadeOutStartCm, st1.fadeInStartCm, 1e-2f ) );
		ORRA_CHECK( nearFloat( leaf0.childFadeOutEndCm, st1.fadeInEndCm, 1e-2f ) );
		ORRA_CHECK( st1.fadeInStartCm < st1.fadeInEndCm );
		ORRA_CHECK( st1.fadeInEndCm < st1.fadeOutStartCm );
		ORRA_CHECK( nearFloat( st1.fadeOutStartCm, st2.fadeInStartCm, 1e-2f ) );
		ORRA_CHECK( nearFloat( st1.fadeOutEndCm, st2.fadeInEndCm, 1e-2f ) );
		ORRA_CHECK( st2.fadeInEndCm < st2.fadeOutStartCm );
		ORRA_CHECK( nearFloat( st2.fadeOutStartCm, st3.fadeInStartCm, 1e-2f ) );
		ORRA_CHECK( nearFloat( st2.fadeOutEndCm, st3.fadeInEndCm, 1e-2f ) );
		ORRA_CHECK( st3.fadeInEndCm < st3.fadeOutStartCm );
		ORRA_CHECK( st3.fadeOutStartCm < st3.fadeOutEndCm );
	}

	// 8d. Offline 4-Key-Time GI Relight Manifest Determinism + Incremental Dirty-Cell Verification!
	GiBakeManifest giA = GiBakeOrchestrator::buildManifest( world.grid, slice1T );
	GiBakeManifest giB = GiBakeOrchestrator::buildManifest( world.grid, sliceNT );
	ORRA_CHECK( giA.populatedCellCount == 64u );
	ORRA_CHECK( giA.tasks.size() == 64u * 4u );
	ORRA_CHECK( giA.tasksForKeyTime( engine::world::gi::kKeyTimeDawn ) == 64u );
	ORRA_CHECK( giA.tasksForKeyTime( engine::world::gi::kKeyTimeNoon ) == 64u );
	ORRA_CHECK( giA.tasksForKeyTime( engine::world::gi::kKeyTimeDusk ) == 64u );
	ORRA_CHECK( giA.tasksForKeyTime( engine::world::gi::kKeyTimeNight ) == 64u );
	ORRA_CHECK( giA.manifestDigest == giB.manifestDigest );

	// Verify tasks are in strict canonical Morton order.
	for ( size_t i = 1u; i < giA.tasks.size(); ++i ) {
		ORRA_CHECK( giA.tasks[i - 1u].mortonCode <= giA.tasks[i].mortonCode );
	}

	// 8e. 2D World Streaming & Memory Budget Heatmap (Baseline Healthy + Overloaded Cell Negative Control!)
	BudgetHeatmap healthyMap = BudgetHeatmapAuditor::auditParallel( world.grid, sliceNT, hlodNT, giB );
	ORRA_CHECK( healthyMap.width == 8u && healthyMap.height == 8u );
	ORRA_CHECK( healthyMap.violatingCount == 0u );
	ORRA_CHECK( healthyMap.maxMemoryUtilization > 0.1f && healthyMap.maxMemoryUtilization < 0.85f );

	// Negative Control: intentionally overloaded cell (5, 3) MUST be detected accurately!
	TestOpenWorld overloadedWorld = build64CellOpenWorld( true );
	WorldSliceResult sliceOver =
		WorldTileSlicer::sliceWorldParallel( overloadedWorld.grid, overloadedWorld.meshes );
	HlodHierarchy hlodOver = HlodBuilder::buildHierarchyParallel( overloadedWorld.cfg, sliceOver );
	GiBakeManifest giOver = GiBakeOrchestrator::buildManifest( overloadedWorld.grid, sliceOver );

	// Dirty-cell GI manifest check: cell (5, 3) changed contentHash while unaffected cell (0, 0) stayed
	// identical!
	ORRA_CHECK( giOver.manifestDigest != giB.manifestDigest );
	uint64_t hash00Before = 0ull, hash00After = 0ull;
	uint64_t hash53Before = 0ull, hash53After = 0ull;
	for ( const auto& t : giB.tasks ) {
		if ( t.coord.x == 0 && t.coord.y == 0 && t.keyTime == engine::world::gi::kKeyTimeNoon )
			hash00Before = t.contentHash;
		if ( t.coord.x == 5 && t.coord.y == 3 && t.keyTime == engine::world::gi::kKeyTimeNoon )
			hash53Before = t.contentHash;
	}
	for ( const auto& t : giOver.tasks ) {
		if ( t.coord.x == 0 && t.coord.y == 0 && t.keyTime == engine::world::gi::kKeyTimeNoon )
			hash00After = t.contentHash;
		if ( t.coord.x == 5 && t.coord.y == 3 && t.keyTime == engine::world::gi::kKeyTimeNoon )
			hash53After = t.contentHash;
	}
	ORRA_CHECK( hash00Before != 0ull && hash00Before == hash00After );
	ORRA_CHECK( hash53Before != 0ull && hash53Before != hash53After );

	BudgetHeatmap overMap =
		BudgetHeatmapAuditor::auditParallel( overloadedWorld.grid, sliceOver, hlodOver, giOver );
	ORRA_CHECK( overMap.violatingCount > 0u );
	const auto& rep53 = overMap.at( 5u, 3u );
	ORRA_CHECK( rep53.anyViolation() );
	ORRA_CHECK( rep53.overTotalMemoryBudget );
	ORRA_CHECK( ( rep53.ringBudgetExceededMask & ( 1u << static_cast<uint8_t>( StreamingRing::Near ) ) ) !=
				0u );
	ORRA_CHECK( rep53.severity == BudgetSeverity::Exceeded );

	// Distant unaffected cell (0, 0) remains cleanly under budget!
	const auto& rep00 = overMap.at( 0u, 0u );
	ORRA_CHECK( !rep00.anyViolation() && rep00.severity == BudgetSeverity::Ok );

	// 8f. DebugDraw World-Grid + Budget Heatmap Overlay Export (ZERO heap allocations!)
	DebugDrawConfig ddCfg{};
	ddCfg.maxLines = 16384u;
	ddCfg.maxTriangles = 4096u;
	ddCfg.maxTextAnchors = 512u;
	DebugDraw debugDraw( ddCfg );
	{
		ZeroAllocScope guard;
		BudgetHeatmapAuditor::exportDebugOverlay( debugDraw, overloadedWorld.grid, overMap, &hlodOver );
		debugDraw.buildDrawLists( engine::telemetry::categoryBit( DebugCategory::Streaming ) );
		ORRA_CHECK( guard.allocations() == 0u );
	}
	ORRA_CHECK( debugDraw.lineVertices().size() >= 64u * 24u );
	ORRA_CHECK( debugDraw.solidVertices().size() == 64u * 6u );
	ORRA_CHECK( debugDraw.textAnchors().size() == 64u );
	bool foundRedOverLabel = false;
	for ( const auto& ta : debugDraw.textAnchors() ) {
		if ( ta.label().find( "C(5,3)" ) != std::string_view::npos &&
			 ta.label().find( "OVER" ) != std::string_view::npos &&
			 ta.colorRgba8 == engine::telemetry::kColorRed ) {
			foundRedOverLabel = true;
			break;
		}
	}
	ORRA_CHECK( foundRedOverLabel );

	// Print crisp M5 Max 18-core throughput, memory compactness & HLOD reduction telemetry!
	const WorldMemorySummary memSum = WorldMemorySummary::compute( world.grid, sliceNT, hlodNT, healthyMap );
	ORRA_CHECK( sizeof( WorldCell ) == 128u );
	ORRA_CHECK( memSum.bytesPerCellMetadata < 512.0 ); // ~224 B/cell vs UE 5.9 ~128 KiB/cell!
	ORRA_CHECK( memSum.cumulativeVistaMemoryReduction >= 0.90f );
	ORRA_CHECK( memSum.peakResidentWorldMb < world.cfg.totalMemoryBudgetMb );

	const double sliceSpeedup = slice1T.wallTimeMs / std::max( sliceNT.wallTimeMs, 1e-4 );
	const double hlodSpeedup = hlod1T.wallTimeMs / std::max( hlodNT.wallTimeMs, 1e-4 );
	const double mTrisPerSec =
		( static_cast<double>( sliceNT.totalTriangles ) * 1e-6 ) / std::max( sliceNT.wallTimeMs * 1e-3, 1e-6 );
	const double mbPerSec =
		( static_cast<double>( sliceNT.totalBlobBytes ) / static_cast<double>( kBytesPerMiB ) ) /
		std::max( sliceNT.wallTimeMs * 1e-3, 1e-6 );
	const double ue59SavingsFactor = 4096.0 / std::max<double>( memSum.peakResidentWorldMb, 1.0 );

	std::printf( "[PASS] 8. WorldPartition 64-cell (8x8 km) 18-core slicing, StaticTileView, HLOD, GI & Budget "
				 "Heatmap\n" );
	std::printf( "       M5 Max Topology : %u cores (%u Super + %u Perf)\n",
				 engine::core::cpuTopology().totalCores, engine::core::cpuTopology().superCores,
				 engine::core::cpuTopology().perfCores );
	std::printf( "       Tile Slicer     : %llu tris, %.2f MiB blobs | 1T=%.2fms -> %uT=%.2fms (%.2fx speedup, "
				 "%.1f MTris/s, %.1f MiB/s)\n",
				 static_cast<unsigned long long>( sliceNT.totalTriangles ),
				 static_cast<double>( sliceNT.totalBlobBytes ) / static_cast<double>( kBytesPerMiB ),
				 slice1T.wallTimeMs, sliceNT.threadsUsed, sliceNT.wallTimeMs, sliceSpeedup, mTrisPerSec,
				 mbPerSec );
	std::printf( "       World Cell RAM  : %.1f B/cell metadata (WorldCell=%zuB) + %.1f KiB/cell "
				 "StaticTileBlob = %.2f KiB/cell total\n",
				 memSum.bytesPerCellMetadata, sizeof( WorldCell ), memSum.avgStaticTileBytesPerCell / 1024.0,
				 memSum.avgTotalBytesPerCell / 1024.0 );
	std::printf( "       HLOD Hierarchy  : 1T=%.2fms -> %uT=%.2fms (%.2fx speedup) | Vista vs Leaf mem "
				 "reduction=%.2f%%\n",
				 hlod1T.wallTimeMs, hlodNT.threadsUsed, hlodNT.wallTimeMs, hlodSpeedup,
				 memSum.cumulativeVistaMemoryReduction * 100.0f );
	for ( const auto& st : hlodNT.levelStats ) {
		std::printf( "         HLOD%u (%2u nodes): %7llu -> %6llu tris (%.1f%% tri red, %.1f%% mem red) "
					 "fade=[%.0f..%.0f -> %.0f..%.0f cm]\n",
					 st.level, st.nodeCount, static_cast<unsigned long long>( st.sourceTriangles ),
					 static_cast<unsigned long long>( st.proxyTriangles ), st.triangleReductionRatio() * 100.0f,
					 st.memoryReductionRatio() * 100.0f, st.fadeInStartCm, st.fadeInEndCm, st.fadeOutStartCm,
					 st.fadeOutEndCm );
	}
	std::printf(
		"       GI Bake Manifest: %zu tasks (4 key times x %u cells), total=%.2f MiB, digest=0x%016llx\n",
		giB.tasks.size(), giB.populatedCellCount,
		static_cast<double>( giB.totalEstimatedGiBytes ) / static_cast<double>( kBytesPerMiB ),
		static_cast<unsigned long long>( giB.manifestDigest ) );
	std::printf( "       Budget Heatmap  : peak=%.1f MiB / %.0f MiB lean cap (%.1fx < UE 5.9 4GiB), "
				 "maxUtil=%.1f%% (0 violations)\n",
				 memSum.peakResidentWorldMb, world.cfg.totalMemoryBudgetMb, ue59SavingsFactor,
				 healthyMap.maxMemoryUtilization * 100.0f );
	std::printf( "       Negative Control: overloaded C(5,3) util=%.1f%% (%u cells flagged, C(0,0) Ok)\n",
				 rep53.memoryUtilization * 100.0f, overMap.violatingCount );
}

// ============================================================================
// 9. Sequencer: Config-Backed Limit Elimination (256 FACS, 200 Actors, 16 Clips,
//    80 Events/Step) + External Config Override + Zero Steady-State Allocations!
// ============================================================================
void testSequencerConfigLimitsAndZeroAllocScale() {
	constexpr uint32_t kStressFacs = 256u;	 // 4x past old kMaxFacsChannels = 64!
	constexpr uint32_t kStressActors = 200u; // 6.25x past old kMaxSequenceActors = 32!
	constexpr uint32_t kStressClips = 16u;	 // 4x past old kMaxActiveClipsPerActor = 4!
	constexpr uint32_t kStressEvents = 80u;	 // 2.5x past old kMaxFiredEventsPerStep = 32!

	SequenceBuilder b( 909u, "MassiveScaleCutscene" );
	b.setFrameRate( FrameRate::fps60() ).setDurationSeconds( 4.0 );
	b.addCameraLookAt( 0.0, { 0.0f, -300.0f, 160.0f }, { 0.0f, 0.0f, 150.0f } );
	b.addCameraLookAt( 4.0, { 300.0f, -300.0f, 160.0f }, { 100.0f, 0.0f, 150.0f } );

	// 256 FACS blendshapes (channels 0..255)
	for ( uint32_t ch = 0u; ch < kStressFacs; ++ch ) {
		const float targetVal =
			0.20f + 0.70f * ( static_cast<float>( ch ) / static_cast<float>( kStressFacs - 1u ) );
		b.addFacsChannelKey( 0.0, ch, 0.0f, 1.0f, false );
		b.addFacsChannelKey( 2.0, ch, targetVal, 1.0f, false );
	}

	// 200 simultaneous cutscene actors
	for ( uint32_t actor = 1u; actor <= kStressActors; ++actor ) {
		const float baseX = static_cast<float>( actor ) * 10.0f;
		b.addActorTransformKey( actor, 0.0, { baseX, 0.0f, 0.0f }, simd_quaternion( 0.0f, 0.0f, 0.0f, 1.0f ) );
		b.addActorTransformKey( actor, 4.0, { baseX + 400.0f, 0.0f, 0.0f },
								simd_quaternion( 0.0f, 0.0f, 0.0f, 1.0f ) );
	}

	// 16 concurrent overlapping clips on Actor #1 across t = 1.0..3.0s
	for ( uint32_t c = 0u; c < kStressClips; ++c ) {
		b.addActorClip( 1u, 100u + c, makeUuid( 0x5500u + c, 0xAA00u + c ), 0.5, 3.5, 0.0f, 1.0f, 0.1f, 0.1f,
						0.85f, true );
	}

	// 80 AudioCues + 80 EventTriggers firing within a single 0.05s burst window (t=1.01..1.04s)
	for ( uint32_t e = 0u; e < kStressEvents; ++e ) {
		const double t = 1.01 + ( static_cast<double>( e ) / static_cast<double>( kStressEvents ) ) * 0.03;
		b.addAudioCue( t, 5000u + e, 0xABCD0000ull + e, 1u );
		b.addEventTrigger( t, 6000u + e, 1u, 1u, static_cast<float>( e ) );
	}

	const SequenceAsset massiveSeq = b.build();
	ORRA_CHECK( massiveSeq.facsChannelCount() == kStressFacs );
	ORRA_CHECK( massiveSeq.actorSlices.size() == kStressActors );

	// Verify OSQ1 binary round-trip preserves all 256 FACS channels (>64), 200 actors, 16 clips & 80 events!
	const std::vector<uint8_t> bin = serializeSequenceBinary( massiveSeq );
	auto decodedRes = deserializeSequenceBinary( bin );
	ORRA_CHECK( decodedRes );
	const SequenceAsset& rtSeq = decodedRes.value();
	ORRA_CHECK( rtSeq.facsChannelCount() == kStressFacs );
	ORRA_CHECK( rtSeq.actorSlices.size() == kStressActors );

	ConfigRegistry reg;
	const SequencerConfig& defaultCfg = *SequencerConfig::loadDefaultConfig( reg ).value();
	SequencePlayer player( defaultCfg );
	player.bind( rtSeq );
	player.playImmediate( false );

	SequenceEvalFrame eval{};
	player.prepare( eval ); // Pre-reserve ALL dynamic vectors once!

	// Prove STRICTLY 0 heap allocations during steady-state step() + evaluate() at full scale!
	{
		ZeroAllocScope guard;
		player.seek( 1.0 );
		player.step( 0.05, eval ); // Crosses all 80 audio cues + 80 triggers in a single step!
		ORRA_CHECK( eval.firedAudioCueCount == kStressEvents && eval.firedAudioCues.size() == kStressEvents );
		ORRA_CHECK( eval.firedTriggerCount == kStressEvents && eval.firedTriggers.size() == kStressEvents );

		player.seek( 2.0 );
		player.evaluate( eval );
		ORRA_CHECK( eval.facial.facsWeights.size() == kStressFacs );
		ORRA_CHECK( nearFloat( eval.facial.facsWeights[64u], 0.20f + 0.70f * ( 64.0f / 255.0f ), 2e-3f ) );
		ORRA_CHECK( nearFloat( eval.facial.facsWeights[255u], 0.90f, 2e-3f ) );
		ORRA_CHECK( eval.actorCount == kStressActors );
		const ActorEvalSample* lastActor = eval.findActor( kStressActors );
		ORRA_CHECK( lastActor != nullptr &&
					nearVec3( lastActor->positionCm, simd_float3{ 2200.0f, 0.0f, 0.0f }, 1.0f ) );
		const ActorEvalSample* heroActor = eval.findActor( 1u );
		ORRA_CHECK( heroActor != nullptr && heroActor->activeClipCount == kStressClips &&
					heroActor->activeClips.size() == kStressClips );
		ORRA_CHECK( heroActor->activeClips[15u].clipId == 115u );
		ORRA_CHECK( guard.allocations() == 0u );
	}

	// Verify external JSON config overrides for FACS channels, actors, clips, events & ring capacity!
	{
		const char* overrideJson = R"({
			"schema_version": 1,
			"default_fps_num": 60, "default_fps_den": 1,
			"default_blend_in_sec": 0.65, "default_blend_out_sec": 0.75,
			"default_handoff_spring_omega": 11.0,
			"min_time_dilation": 0.05, "max_time_dilation": 4.0,
			"default_viseme_anticipation_sec": 0.055, "default_viseme_release_sec": 0.075,
			"bilabial_dominance_boost": 1.65,
			"max_eye_yaw_deg": 35.0, "max_eye_pitch_up_deg": 20.0, "max_eye_pitch_down_deg": 25.0,
			"blink_mask_threshold": 0.35, "eyelid_gaze_coupling": 0.32,
			"resting_blink_interval_sec": 3.8, "resting_blink_duration_sec": 0.16, "resting_breath_hz": 0.24,
			"default_facs_channels": 128, "max_facs_channels": 128,
			"initial_sequence_actors": 64, "max_sequence_actors": 64,
			"initial_active_clips_per_actor": 8, "max_active_clips_per_actor": 8,
			"initial_events_per_step": 48, "max_events_per_step": 48,
			"event_ring_capacity": 512,
			"event_source_domain": 9
		})";
		auto ovRes = reg.loadFromMemory<SequencerConfig>( "Test/SequencerOverride", overrideJson );
		ORRA_CHECK( ovRes );
		const SequencerConfig& ovCfg = *ovRes.value();
		ORRA_CHECK( ovCfg.maxFacsChannels == 128u && ovCfg.maxSequenceActors == 64u &&
					ovCfg.maxActiveClipsPerActor == 8u && ovCfg.maxEventsPerStep == 48u &&
					ovCfg.eventRingCapacity == 512u );

		SequencePlayer ovPlayer( ovCfg );
		ovPlayer.bind( rtSeq );
		ovPlayer.playImmediate( false );
		SequenceEvalFrame ovEval{};
		ovPlayer.prepare( ovEval );

		ZeroAllocScope guard;
		ovPlayer.seek( 1.0 );
		ovPlayer.step( 0.05, ovEval );
		ORRA_CHECK( ovEval.firedAudioCueCount == 48u && ovEval.firedTriggerCount == 48u );
		ovPlayer.seek( 2.0 );
		ovPlayer.evaluate( ovEval );
		ORRA_CHECK( ovEval.facial.facsWeights.size() == 128u );
		ORRA_CHECK( ovEval.actorCount == 64u );
		ORRA_CHECK( ovEval.findActor( 1u )->activeClipCount == 8u );
		ORRA_CHECK( guard.allocations() == 0u );

		// Negative control: non-power-of-two event_ring_capacity rejected with RangeViolation!
		const char* badRingJson = R"({
			"schema_version": 1,
			"default_fps_num": 60, "default_fps_den": 1,
			"default_blend_in_sec": 0.65, "default_blend_out_sec": 0.75,
			"default_handoff_spring_omega": 11.0,
			"min_time_dilation": 0.05, "max_time_dilation": 4.0,
			"default_viseme_anticipation_sec": 0.055, "default_viseme_release_sec": 0.075,
			"bilabial_dominance_boost": 1.65,
			"max_eye_yaw_deg": 35.0, "max_eye_pitch_up_deg": 20.0, "max_eye_pitch_down_deg": 25.0,
			"blink_mask_threshold": 0.35, "eyelid_gaze_coupling": 0.32,
			"resting_blink_interval_sec": 3.8, "resting_blink_duration_sec": 0.16, "resting_breath_hz": 0.24,
			"default_facs_channels": 64, "max_facs_channels": 0,
			"initial_sequence_actors": 32, "max_sequence_actors": 0,
			"initial_active_clips_per_actor": 4, "max_active_clips_per_actor": 0,
			"initial_events_per_step": 32, "max_events_per_step": 0,
			"event_ring_capacity": 300,
			"event_source_domain": 9
		})";
		auto badRing = reg.loadFromMemory<SequencerConfig>( "Test/SequencerBadRing", badRingJson );
		ORRA_CHECK( !badRing && badRing.error().code == ConfigErrorCode::RangeViolation );
	}

	std::printf( "[PASS] 9. Sequencer dynamic scale & config overrides (%u FACS, %u actors, %u clips/actor, "
				 "%u events/step, 0 steady-state allocs)\n",
				 kStressFacs, kStressActors, kStressClips, kStressEvents );
}

} // namespace

int main() {
	testMirroredConfigs();
	testSequencerTimebaseAndScrubbing();
	testSeamlessCameraHandoff();
	testFacialLipSyncGazeAndResting();
	testAtmosphereOverrideBlendOut();
	testExactOncePerCrossingEvents();
	testSequencerActorsSerializationAndZeroAllocBench();
	testWorldPartitionHlodGiAndBudget();
	testSequencerConfigLimitsAndZeroAllocScale();
	std::printf( "\n[ALL PASS] CinematicsPartitionTest completed with 0 failures!\n" );
	return 0;
}
