// ============================================================================
// Verification Suite for Breadth Tier 3 Lane 5:
// Complete Genre Camera Rigs & Frontier Multi-Track Nonlinear Cinematic Sequencer
// (OrraMetal/Engine/Camera/Frontier/GenreCamerasAndFrontierCinematics.{h,hpp})
// ============================================================================

#import <Foundation/Foundation.h>

#include "Engine/Camera/Frontier/GenreCamerasAndFrontierCinematics.hpp"
#include "Engine/Core/Config.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <new>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace {
std::atomic<bool> gCountAllocs{ false };
std::atomic<uint64_t> gAllocCount{ 0u };
} // namespace

void* operator new( std::size_t sz ) {
	if ( gCountAllocs.load( std::memory_order_relaxed ) ) {
		gAllocCount.fetch_add( 1u, std::memory_order_relaxed );
	}
	void* p = std::malloc( sz == 0u ? 1u : sz );
	if ( !p ) {
		throw std::bad_alloc();
	}
	return p;
}

void operator delete( void* p ) noexcept {
	std::free( p );
}

void operator delete( void* p, std::size_t ) noexcept {
	std::free( p );
}

namespace {

using namespace engine::camera::frontier;
using namespace engine::core;

void need( bool ok, std::string_view msg ) {
	if ( !ok ) {
		gCountAllocs.store( false, std::memory_order_seq_cst );
		throw std::runtime_error( std::string( msg ) );
	}
}

bool nearD( double a, double b, double tol = 1e-4 ) noexcept {
	return std::isfinite( a ) && std::isfinite( b ) && std::abs( a - b ) <= tol;
}

class ScopedZeroAllocCheck {
public:
	explicit ScopedZeroAllocCheck( const char* label ) : label_( label ) {
		gAllocCount.store( 0u, std::memory_order_seq_cst );
		gCountAllocs.store( true, std::memory_order_seq_cst );
	}
	~ScopedZeroAllocCheck() noexcept { gCountAllocs.store( false, std::memory_order_seq_cst ); }

	void verifyZero() {
		gCountAllocs.store( false, std::memory_order_seq_cst );
		const uint64_t count = gAllocCount.load( std::memory_order_seq_cst );
		need( count == 0u, std::string( "Non-zero steady-state allocations in " ) + label_ + ": " +
							   std::to_string( count ) );
	}

private:
	const char* label_ = "";
};

// ============================================================================
// TEST 1: Mirrored Strict JSON Config, Negative Controls & Opt-In Zero-Cost
// ============================================================================
GenreCamerasAndFrontierCinematicsConfig testMirroredConfigAndNegativeOverrides( const std::string& base ) {
	ConfigRegistry reg( base );
	auto loaded = GenreCamerasAndFrontierCinematicsConfig::loadDefaultConfig( reg );
	need( bool( loaded ), "Failed loading genre_cameras_and_frontier_cinematics_config.json: " +
							  ( loaded ? std::string{} : loaded.error().format() ) );
	const GenreCamerasAndFrontierCinematicsConfig cfg = *loaded.value();

	need( cfg.schemaVersion == 1u, "schema_version mismatch" );
	need( cfg.limits.maxSequencerKeyframes == 2048u, "limits.max_sequencer_keyframes mismatch" );
	need( nearD( cfg.sideScroller.deadzoneHalfWidthM, 1.6, 1e-5 ), "side_scroller deadzone mismatch" );
	need( nearD( cfg.splitScreen.mergeDistanceM, 8.0, 1e-5 ), "split_screen merge_distance_m mismatch" );
	need( nearD( cfg.dialogue.minLineOfActionMarginM, 0.35, 1e-5 ), "dialogue margin mismatch" );

	// Negative control 1: schema version mismatch.
	auto badVer = GenreCamerasAndFrontierCinematicsConfig::fromJsonString( R"({"schema_version": 2})" );
	need( !badVer && badVer.error().code == ConfigErrorCode::SchemaVersionMismatch,
		  "Expected SchemaVersionMismatch for schema_version=2" );

	// Negative control 2: unknown key rejected by finishStrict().
	auto badUnknown =
		GenreCamerasAndFrontierCinematicsConfig::fromJsonString( R"({"schema_version": 1, "rogue_knob": 42})" );
	need( !badUnknown, "Expected rejection of unknown key" );

	// Negative control 3: malformed / non-finite JSON rejected strictly.
	auto badNan = GenreCamerasAndFrontierCinematicsConfig::fromJsonString( R"({"schema_version": NaN})" );
	need( !badNan && badNan.error().code == ConfigErrorCode::ParseError,
		  "Expected ParseError for NaN JSON constant" );

	// Positive upward capacity override via ConfigRegistry deep-JSON overlay.
	{
		ConfigRegistry upReg( base );
		upReg.setEngineOverrideJson(
			"Camera/Frontier/GenreCamerasAndFrontierCinematics",
			R"({"limits": {"max_sequencer_keyframes": 8192, "max_take_samples": 65536}})" );
		auto upCfg = GenreCamerasAndFrontierCinematicsConfig::loadDefaultConfig( upReg );
		need( bool( upCfg ),
			  "Upward capacity override failed: " + ( upCfg ? std::string{} : upCfg.error().format() ) );
		need( upCfg.value()->limits.maxSequencerKeyframes == 8192u &&
				  upCfg.value()->limits.maxTakeSamples == 65536u,
			  "Upward capacity override values did not take effect" );
	}

	// Negative override 4: cross-field RangeViolation (split_distance_m <= merge_distance_m).
	{
		ConfigRegistry badReg( base );
		badReg.setEngineOverrideJson(
			"Camera/Frontier/GenreCamerasAndFrontierCinematics",
			R"({"dynamic_split_screen": {"merge_distance_m": 20.0, "split_distance_m": 10.0}})" );
		auto res = GenreCamerasAndFrontierCinematicsConfig::loadDefaultConfig( badReg );
		need( !res && res.error().code == ConfigErrorCode::RangeViolation,
			  "Expected RangeViolation when split_distance_m <= merge_distance_m" );
	}

	// Negative override 5: cross-field RangeViolation (far_pitch_deg >= close_pitch_deg).
	{
		ConfigRegistry badReg( base );
		badReg.setEngineOverrideJson(
			"Camera/Frontier/GenreCamerasAndFrontierCinematics",
			R"({"isometric_rts": {"close_pitch_deg": -60.0, "far_pitch_deg": -40.0}})" );
		auto res = GenreCamerasAndFrontierCinematicsConfig::loadDefaultConfig( badReg );
		need( !res && res.error().code == ConfigErrorCode::RangeViolation,
			  "Expected RangeViolation when far_pitch_deg >= close_pitch_deg" );
	}

	// Negative override 6: dialogue preferred_line_side_sign == 0 rejected.
	{
		ConfigRegistry badReg( base );
		badReg.setEngineOverrideJson( "Camera/Frontier/GenreCamerasAndFrontierCinematics",
									  R"({"dialogue_director": {"preferred_line_side_sign": 0.0}})" );
		auto res = GenreCamerasAndFrontierCinematicsConfig::loadDefaultConfig( badReg );
		need( !res && res.error().code == ConfigErrorCode::RangeViolation,
			  "Expected RangeViolation for preferred_line_side_sign == 0.0" );
	}

	// Negative override 7: nested unknown key rejected by finishStrict().
	{
		ConfigRegistry badReg( base );
		badReg.setEngineOverrideJson( "Camera/Frontier/GenreCamerasAndFrontierCinematics",
									  R"({"sequencer": {"rogue_nested_key": 99}})" );
		auto res = GenreCamerasAndFrontierCinematicsConfig::loadDefaultConfig( badReg );
		need( !res && res.error().code == ConfigErrorCode::UnknownKey,
			  "Expected UnknownKey for nested unknown sequencer key" );
	}

	// Negative override 8: invalid enum string rejected.
	{
		ConfigRegistry badReg( base );
		badReg.setEngineOverrideJson( "Camera/Frontier/GenreCamerasAndFrontierCinematics",
									  R"({"sequencer": {"default_cue_policy": "invalid_policy"}})" );
		auto res = GenreCamerasAndFrontierCinematicsConfig::loadDefaultConfig( badReg );
		need( !res && res.error().code == ConfigErrorCode::RangeViolation,
			  "Expected RangeViolation for invalid default_cue_policy" );
	}

	// Verify missing required keys produce MissingRequiredKey.
	auto missingSection = GenreCamerasAndFrontierCinematicsConfig::fromJsonString(
		R"({"schema_version": 1, "limits": {"max_twin_stick_targets": 16}})" );
	need( !missingSection && missingSection.error().code == ConfigErrorCode::MissingRequiredKey,
		  "Expected MissingRequiredKey for partial config" );

	// Verify opt-in zero-cost suite when disabled.
	{
		ScopedZeroAllocCheck z( "OptInSuiteDisabled" );
		GenreCameraAndCinematicSuite suite{};
		CameraFrameOutput out{};
		need( !suite.isEnabled(), "Default suite must be opt-in disabled" );
		need( !suite.tryGetActiveOutput( out ), "Disabled suite must not emit active frame" );
		z.verifyZero();
	}

	std::printf( "[Test 1] Mirrored Strict Config, Negative Controls & Opt-In Zero-Cost PASS\n" );
	return cfg;
}

// ============================================================================
// TEST 2: 2.5D / Side-Scroller Rig
// ============================================================================
void testSideScroller25DRig( const GenreCamerasAndFrontierCinematicsConfig& cfg ) {
	SideScroller25DRig rig( cfg );
	rig.reset( simd_make_float3( 0.0f, 0.0f, 0.0f ), 16.0f / 9.0f );
	const simd_float3 initialPos = rig.currentOutput().positionM();

	// 2A. Movement strictly inside deadzone window (halfWidth = 1.6 m) MUST keep camera completely still.
	{
		ScopedZeroAllocCheck z( "SideScroller25D_InsideDeadzone" );
		for ( int i = 0; i < 120; ++i ) {
			const float phase = static_cast<float>( i ) * 0.1f;
			SideScroller25DInput in{};
			in.targetPositionM = simd_make_float3( 1.4f * std::sin( phase ), 0.0f, 0.0f );
			in.targetVelocityMps = simd_make_float3( 1.4f * std::cos( phase ), 0.0f, 0.0f );
			in.platformGroundZM = 0.0f;
			in.isGrounded = true;
			const CameraFrameOutput& out = rig.step( in, 1.0f / 60.0f );
			need( out.isAllFinite(), "SideScroller25D produced non-finite output inside deadzone" );
			need( simd_length( out.positionM() - initialPos ) < 1e-6f,
				  "SideScroller25D camera drifted while target stayed inside deadzone window" );
		}
		z.verifyZero();
	}

	// 2B. Movement outside deadzone tracks smoothly + leads ahead in facing direction.
	{
		ScopedZeroAllocCheck z( "SideScroller25D_TrackAndLookAhead" );
		float prevCamX = rig.currentOutput().positionM().x;
		float maxJumpPerFrame = 0.0f;
		for ( int i = 1; i <= 180; ++i ) {
			const float px = std::min( 10.0f, static_cast<float>( i ) * 0.12f );
			SideScroller25DInput in{};
			in.targetPositionM = simd_make_float3( px, 0.0f, 0.0f );
			in.targetVelocityMps = simd_make_float3( ( px < 10.0f ) ? 7.2f : 0.0f, 0.0f, 0.0f );
			in.facingSign = 1.0f;
			in.platformGroundZM = 0.0f;
			in.isGrounded = true;
			const CameraFrameOutput& out = rig.step( in, 1.0f / 60.0f );
			need( out.isAllFinite(), "SideScroller25D non-finite while tracking" );
			maxJumpPerFrame = std::max( maxJumpPerFrame, std::abs( out.positionM().x - prevCamX ) );
			prevCamX = out.positionM().x;
		}
		z.verifyZero();
		need( maxJumpPerFrame < 0.6f, "SideScroller25D had discontinuous horizontal jump" );
		need( rig.currentOutput().positionM().x > 10.2f,
			  "SideScroller25D directional look-ahead did not lead ahead of player" );
	}

	// 2C. Vertical platform-snap grounding: jump inside soft-zone holds Z; landing on upper ledge snaps Z.
	const float zBeforeJump = rig.currentOutput().positionM().z;
	for ( int i = 0; i < 30; ++i ) {
		SideScroller25DInput in{};
		in.targetPositionM = simd_make_float3( 10.0f, 0.0f, 1.5f );
		in.isGrounded = false;
		in.platformGroundZM = 0.0f;
		(void)rig.step( in, 1.0f / 60.0f );
	}
	need( std::abs( rig.currentOutput().positionM().z - zBeforeJump ) < 1e-4f,
		  "SideScroller25D bobbed vertically during jump inside airborne soft zone" );

	for ( int i = 0; i < 120; ++i ) {
		SideScroller25DInput in{};
		in.targetPositionM = simd_make_float3( 10.0f, 0.0f, 3.6f );
		in.isGrounded = true;
		in.platformGroundZM = 3.6f;
		(void)rig.step( in, 1.0f / 60.0f );
	}
	need( nearD( rig.currentOutput().positionM().z, 3.6 + cfg.sideScroller.verticalFramingOffsetM, 0.05 ),
		  "SideScroller25D failed vertical platform-snap grounding" );

	// 2D. Room-bounds clamping keeps visible frustum strictly inside room walls.
	SideScroller25DInput clampedIn{};
	clampedIn.targetPositionM = simd_make_float3( 29.0f, 0.0f, 15.0f );
	clampedIn.facingSign = 1.0f;
	clampedIn.isGrounded = true;
	clampedIn.platformGroundZM = 15.0f;
	clampedIn.hasRoomBounds = true;
	clampedIn.roomMinXM = 0.0f;
	clampedIn.roomMaxXM = 30.0f;
	clampedIn.roomMinZM = -2.0f;
	clampedIn.roomMaxZM = 16.0f;
	clampedIn.aspectRatio = 16.0f / 9.0f;
	for ( int i = 0; i < 120; ++i ) {
		(void)rig.step( clampedIn, 1.0f / 60.0f );
	}
	const CameraFrameOutput& bounded = rig.currentOutput();
	const float halfVisZ =
		cfg.sideScroller.cameraDepthM * std::tan( 0.5f * cfg.sideScroller.verticalFovDeg * kFrontierDegToRad );
	const float halfVisX = halfVisZ * clampedIn.aspectRatio;
	need( ( bounded.flags & kCameraFlagBoundsClamped ) != 0u,
		  "SideScroller25D failed to set bounds-clamped flag" );
	need( bounded.positionM().x + halfVisX <= clampedIn.roomMaxXM + 1e-3f &&
			  bounded.positionM().x - halfVisX >= clampedIn.roomMinXM - 1e-3f,
		  "SideScroller25D horizontal frustum escaped room bounds" );
	need( bounded.positionM().z + halfVisZ <= clampedIn.roomMaxZM + 1e-3f,
		  "SideScroller25D vertical frustum escaped room bounds" );

	std::printf( "[Test 2] 2.5D Side-Scroller Rig (Deadzone, Look-Ahead, Platform Snap, Bounds) PASS\n" );
}

// ============================================================================
// TEST 3: Isometric / RTS Tactical Rig
// ============================================================================
void testIsometricRtsRig( const GenreCamerasAndFrontierCinematicsConfig& cfg ) {
	IsometricRtsRig rig( cfg );
	rig.reset( simd_make_float3( 0.0f, 0.0f, 0.0f ), 0.0f, 0.0f, 16.0f / 9.0f );

	// 3A. Strict zoom-altitude, zoom-pitch, and zoom-FOV monotonicity.
	float prevAlt = rig.altitudeForZoom( 0.0f );
	float prevPitch = rig.pitchDegForZoom( 0.0f );
	float prevFov = rig.fovDegForZoom( 0.0f );
	for ( int i = 1; i <= 20; ++i ) {
		const float z = static_cast<float>( i ) / 20.0f;
		const float alt = rig.altitudeForZoom( z );
		const float pitch = rig.pitchDegForZoom( z );
		const float fov = rig.fovDegForZoom( z );
		need( alt > prevAlt, "RTS altitudeForZoom must be strictly monotonically increasing" );
		need( pitch < prevPitch, "RTS pitchDegForZoom must pitch strictly steeper downward with zoom" );
		need( fov <= prevFov, "RTS fovDegForZoom violated monotonic zoom curve" );
		prevAlt = alt;
		prevPitch = pitch;
		prevFov = fov;
	}

	// 3B. WASD pan + inertia glide + orbital yaw snap + bounds + terrain height clamp (0 allocs).
	{
		ScopedZeroAllocCheck z( "IsometricRts_SteadyState" );
		for ( int i = 0; i < 30; ++i ) {
			IsometricRtsInput in{};
			in.wasdPanInput = simd_make_float2( 1.0f, 0.5f );
			const CameraFrameOutput& out = rig.step( in, 1.0f / 60.0f );
			need( out.isAllFinite(), "RTS non-finite during WASD pan" );
		}
		const simd_float2 posAtRelease = rig.currentFocusXY();
		const float speedAtRelease = simd_length( rig.currentPanVelocityXY() );
		need( speedAtRelease > 5.0f, "RTS failed to build pan velocity" );

		// Release input -> verify smooth inertia glide distance and decay.
		for ( int i = 0; i < 60; ++i ) {
			IsometricRtsInput in{};
			(void)rig.step( in, 1.0f / 60.0f );
		}
		const float glideDist = simd_length( rig.currentFocusXY() - posAtRelease );
		const float speedAfterGlide = simd_length( rig.currentPanVelocityXY() );
		need( glideDist > 0.5f && speedAfterGlide < 0.1f * speedAtRelease,
			  "RTS inertia glide or exponential drag failed" );

		// Edge-pan verification: cursor near right edge (u=0.99) pans right.
		const simd_float2 beforeEdge = rig.currentFocusXY();
		for ( int i = 0; i < 20; ++i ) {
			IsometricRtsInput edgeIn{};
			edgeIn.enableEdgePan = true;
			edgeIn.cursorUv = simd_make_float2( 0.99f, 0.5f );
			(void)rig.step( edgeIn, 1.0f / 60.0f );
		}
		need( simd_length( rig.currentFocusXY() - beforeEdge ) > 0.3f,
			  "RTS screen-edge pan failed to move focus" );

		// Orbital yaw snap +2 steps (+90 deg) and map bounds + valley/cliff terrain clamp.
		// At yaw=+90 deg camera looks north (+Y) into a valley (y>18 => z=0 m) over a tall southern ridge
		// (y<=18 => z=25 m).
		IsometricRtsInput snapIn{};
		snapIn.yawSnapStepDelta = 2;
		snapIn.hasMapBounds = true;
		snapIn.mapMinXM = -25.0f;
		snapIn.mapMaxXM = 25.0f;
		snapIn.mapMinYM = -25.0f;
		snapIn.mapMaxYM = 25.0f;
		snapIn.wasdPanInput = simd_make_float2( 0.0f, 1.0f );
		auto ridgeTerrain = []( float, float y ) noexcept -> float { return ( y <= 18.0f ) ? 25.0f : 0.0f; };
		for ( int i = 0; i < 240; ++i ) {
			if ( i > 0 ) {
				snapIn.yawSnapStepDelta = 0;
			}
			const CameraFrameOutput& out = rig.step( snapIn, 1.0f / 60.0f, ridgeTerrain );
			need( out.isAllFinite(), "RTS non-finite under yaw snap and terrain clamp" );
		}
		z.verifyZero();
	}

	need( nearD( rig.currentYawDeg(), 90.0, 0.5 ), "RTS orbital yaw snap failed to reach 90 deg" );
	need( rig.currentFocusXY().x >= -25.001f && rig.currentFocusXY().x <= 25.001f &&
			  rig.currentFocusXY().y >= -25.001f && rig.currentFocusXY().y <= 25.001f,
		  "RTS map bounds clamp failed" );
	need( ( rig.currentOutput().flags & kCameraFlagBoundsClamped ) != 0u,
		  "RTS failed to flag map bounds clamp" );
	need( rig.currentOutput().positionM().z >= 25.0f + cfg.isometricRts.minTerrainClearanceM - 1e-3f,
		  "RTS terrain-height clearance clamp failed" );
	need( ( rig.currentOutput().flags & kCameraFlagTerrainClamped ) != 0u, "RTS failed to flag terrain clamp" );

	std::printf( "[Test 3] Isometric / RTS Rig (Monotonic Zoom/Pitch, Glide, Yaw Snap, Terrain Clamp) PASS\n" );
}

// ============================================================================
// TEST 4: Top-Down Twin-Stick Rig
// ============================================================================
void testTopDownTwinStickRig( const GenreCamerasAndFrontierCinematicsConfig& cfg ) {
	TopDownTwinStickRig rig( cfg );
	rig.reset( simd_make_float3( 0.0f, 0.0f, 0.0f ), 16.0f / 9.0f );

	// 4A. Asymmetric cursor/aim lead with solo player.
	{
		ScopedZeroAllocCheck z( "TwinStick_AimLeadAndAutoZoom" );
		TopDownTwinStickInput in{};
		in.playerPositionM = simd_make_float3( 0.0f, 0.0f, 0.0f );
		in.aimVectorWorldXY = simd_make_float2( 12.0f, 0.0f );
		for ( int i = 0; i < 90; ++i ) {
			const CameraFrameOutput& out = rig.step( in, {}, 1.0f / 60.0f );
			need( out.isAllFinite(), "TwinStick non-finite during aim lead" );
		}
		const float soloAlt = rig.currentAltitudeM();
		need( rig.currentAimLeadXY().x > 2.0f && rig.currentAimLeadXY().x <= cfg.twinStick.maxAimLeadM + 1e-4f,
			  "TwinStick aim lead failed to shift along cursor vector within cap" );

		// 4B. Multi-target bounding-box auto-zoom pulls altitude out cleanly.
		const std::array<TwinStickTarget, 4> enemies = {
			TwinStickTarget{ simd_make_float3( 15.0f, 10.0f, 0.0f ), 1.0f, 1.0f },
			TwinStickTarget{ simd_make_float3( -14.0f, 12.0f, 0.0f ), 1.0f, 1.0f },
			TwinStickTarget{ simd_make_float3( 12.0f, -13.0f, 0.0f ), 1.0f, 1.0f },
			TwinStickTarget{ simd_make_float3( -12.0f, -11.0f, 0.0f ), 1.0f, 1.0f },
		};
		for ( int i = 0; i < 120; ++i ) {
			const CameraFrameOutput& out = rig.step( in, enemies, 1.0f / 60.0f );
			need( out.isAllFinite(), "TwinStick non-finite during multi-target auto-zoom" );
		}
		const float multiAlt = rig.currentAltitudeM();
		need( multiAlt > soloAlt + 5.0f && multiAlt <= cfg.twinStick.maxAltitudeM + 1e-4f,
			  "TwinStick multi-target bounding-box auto-zoom failed to zoom out" );
		z.verifyZero();
	}

	std::printf( "[Test 4] Top-Down Twin-Stick Rig (Asymmetric Aim Lead & Multi-Target Auto-Zoom) PASS\n" );
}

// ============================================================================
// TEST 5: Dynamic Split-Screen & Voronoi / Merge Multi-Player Solver
// ============================================================================
void testDynamicSplitScreenSolver( const GenreCamerasAndFrontierCinematicsConfig& cfg ) {
	DynamicSplitScreenSolver solver( cfg );

	// 5A. Close players merge into single unified viewport.
	DynamicSplitScreenInput in2p{};
	in2p.playerCount = 2u;
	in2p.playerPositionsM[0] = simd_make_float3( -1.5f, 0.0f, 0.0f );
	in2p.playerPositionsM[1] = simd_make_float3( 1.5f, 0.0f, 0.0f );
	solver.reset( in2p );

	{
		ScopedZeroAllocCheck z( "DynamicSplitScreen_2P_to_4P" );
		const SplitScreenUniforms& merged = solver.step( in2p, 1.0f / 60.0f );
		need( merged.layoutMode == kSplitLayoutSingleMerged,
			  "Close players must merge into SingleMerged layout" );
		need( merged.splitFactor01 < 1e-3f, "Close players must have splitFactor01 ~= 0" );
		need( nearD( merged.slices[0].viewportRectUv.x, 0.0, 1e-5 ) &&
				  nearD( merged.slices[0].viewportRectUv.z, 1.0, 1e-5 ),
			  "Merged viewport must cover full [0, 1] width" );

		// 5B. Separate players diagonally past splitDistanceM -> smooth split along separation axis!
		in2p.playerPositionsM[0] = simd_make_float3( -12.0f, 12.0f, 0.0f );
		in2p.playerPositionsM[1] = simd_make_float3( 12.0f, -12.0f, 0.0f );
		for ( int i = 0; i < 120; ++i ) {
			const SplitScreenUniforms& u = solver.step( in2p, 1.0f / 60.0f );
			need( u.slices[0].camera.isAllFinite() && u.slices[1].camera.isAllFinite(),
				  "SplitScreen non-finite camera during 2P split" );
		}
		const SplitScreenUniforms& split2p = solver.currentUniforms();
		need( split2p.layoutMode == kSplitLayoutVoronoi2P && split2p.splitFactor01 > 0.98f,
			  "Far-apart 2P players failed to transition into Voronoi2P split" );
		const simd_float2 s0 =
			simd_make_float2( split2p.slices[0].seedAndWeight.x, split2p.slices[0].seedAndWeight.y );
		const simd_float2 s1 =
			simd_make_float2( split2p.slices[1].seedAndWeight.x, split2p.slices[1].seedAndWeight.y );
		need( solver.classifyScreenUvOwner( s0 ) == 0u && solver.classifyScreenUvOwner( s1 ) == 1u,
			  "2P Voronoi half-plane classifier failed on player seeds" );

		// 5C. Re-merge when players walk back together.
		in2p.playerPositionsM[0] = simd_make_float3( -1.0f, 0.0f, 0.0f );
		in2p.playerPositionsM[1] = simd_make_float3( 1.0f, 0.0f, 0.0f );
		for ( int i = 0; i < 150; ++i ) {
			(void)solver.step( in2p, 1.0f / 60.0f );
		}
		need( solver.currentUniforms().layoutMode == kSplitLayoutSingleMerged,
			  "2P players failed to smoothly re-merge when returning close" );

		// 5D. 4-player Voronoi quad partition + degeneracy resilience.
		DynamicSplitScreenInput in4p{};
		in4p.playerCount = 4u;
		in4p.playerPositionsM[0] = simd_make_float3( 15.0f, 15.0f, 0.0f );
		in4p.playerPositionsM[1] = simd_make_float3( 15.0f, -15.0f, 0.0f );
		in4p.playerPositionsM[2] = simd_make_float3( -15.0f, 15.0f, 0.0f );
		in4p.playerPositionsM[3] = simd_make_float3( -15.0f, -15.0f, 0.0f );
		solver.reset( in4p );
		const SplitScreenUniforms& split4p = solver.step( in4p, 1.0f / 60.0f );
		need( split4p.layoutMode == kSplitLayoutVoronoi4P, "4P separated players failed to enter Voronoi4P" );
		for ( uint32_t i = 0u; i < 4u; ++i ) {
			const simd_float4 rect = split4p.slices[i].viewportRectUv;
			need( ( rect.z - rect.x ) > 0.1f && ( rect.w - rect.y ) > 0.1f,
				  "4P Voronoi slice produced degenerate empty rect" );
			const simd_float2 seed =
				simd_make_float2( split4p.slices[i].seedAndWeight.x, split4p.slices[i].seedAndWeight.y );
			need( solver.classifyScreenUvOwner( seed ) == i, "4P Voronoi classifier mismatch on player seed" );
		}

		// NaN input resilience check.
		DynamicSplitScreenInput nanIn = in4p;
		nanIn.playerPositionsM[2] = simd_make_float3( std::numeric_limits<float>::quiet_NaN(), 0.0f, 0.0f );
		const SplitScreenUniforms& safeOut = solver.step( nanIn, 1.0f / 60.0f );
		for ( uint32_t i = 0u; i < 4u; ++i ) {
			need( safeOut.slices[i].camera.isAllFinite(), "SplitScreen leaked NaN from corrupt player input" );
		}
		z.verifyZero();
	}

	std::printf( "[Test 5] Dynamic Split-Screen & 2..4P Voronoi/Merge Viewport Solver PASS\n" );
}

// ============================================================================
// TEST 6: Vehicle Chase / Cockpit / Hood / Drift-Lag Rig
// ============================================================================
void testVehicleCameraRig( const GenreCamerasAndFrontierCinematicsConfig& cfg ) {
	VehicleCameraRig rig( cfg );
	VehicleCameraInput in{};
	in.chassisPositionM = simd_make_float3( 0.0f, 0.0f, 0.0f );
	in.chassisRotation = simd_quaternion( 0.0f, 0.0f, 0.0f, 1.0f );
	rig.reset( in );

	// 6A. Monotonic speed-dependent FOV widening.
	const std::array<float, 5> speeds = { 0.0f, 18.0f, 36.0f, 55.0f, 75.0f };
	float prevFov = 0.0f;
	{
		ScopedZeroAllocCheck z( "VehicleRig_AllMounts" );
		for ( size_t sIdx = 0u; sIdx < speeds.size(); ++sIdx ) {
			in.linearVelocityMps = simd_make_float3( speeds[sIdx], 0.0f, 0.0f );
			for ( int i = 0; i < 120; ++i ) {
				(void)rig.step( in, 1.0f / 60.0f );
			}
			const float fov = rig.currentOutput().verticalFovDeg();
			need( rig.currentOutput().isAllFinite(), "VehicleRig non-finite output" );
			if ( sIdx > 0u ) {
				need( fov > prevFov + 1.5f, "VehicleRig FOV failed to widen monotonically with speed" );
			}
			prevFov = fov;
		}

		// 6B. Drift-Lag look-into-turn under high lateral slip angle.
		rig.setMount( kVehicleMountDriftLag );
		in.linearVelocityMps = simd_make_float3( 24.0f, 11.0f, 0.0f ); // ~24.6 deg left drift
		for ( int i = 0; i < 120; ++i ) {
			(void)rig.step( in, 1.0f / 60.0f );
		}
		need( rig.currentSlipAngleRad() > 0.35f && rig.currentChaseYawRad() > 0.15f,
			  "VehicleRig drift-lag failed to track lateral slip angle into turn" );

		// 6C. Cockpit G-force head-bob & roll counter-lean strictly within safety box.
		rig.setMount( kVehicleMountCockpit );
		in.linearAccelMps2 = simd_make_float3( 2.0f * kFrontierGravityMps2, 1.6f * kFrontierGravityMps2, 0.0f );
		for ( int i = 0; i < 90; ++i ) {
			const CameraFrameOutput& out = rig.step( in, 1.0f / 60.0f );
			need( out.isAllFinite(), "VehicleRig cockpit non-finite" );
			need( simd_length( rig.currentCockpitHeadOffsetLocalM() ) <=
					  cfg.vehicle.cockpitHeadMaxOffsetM + 1e-4f,
				  "VehicleRig cockpit head offset breached safety head-box clamp" );
		}
		need( rig.currentCockpitHeadOffsetLocalM().x < -0.04f &&
				  rig.currentCockpitHeadOffsetLocalM().y < -0.03f,
			  "VehicleRig cockpit head failed to lag opposite forward & lateral G-forces" );
		need( std::abs( rig.currentCockpitRollRad() ) > 0.04f,
			  "VehicleRig cockpit failed to apply lateral-G roll lean" );

		// 6D. Hood mount forward offset verification.
		rig.setMount( kVehicleMountHood );
		const CameraFrameOutput& hood = rig.step( in, 1.0f / 60.0f );
		need( hood.positionM().x > 1.2f && hood.isAllFinite(), "VehicleRig hood mount offset incorrect" );
		z.verifyZero();
	}

	std::printf( "[Test 6] Vehicle Rig (Speed FOV, Drift-Lag Slip, Cockpit G-Force Head-Bob, Hood) PASS\n" );
}

// ============================================================================
// TEST 7: Photo Mode Studio Rig
// ============================================================================
void testPhotoModeStudioRig( const GenreCamerasAndFrontierCinematicsConfig& cfg ) {
	PhotoModeStudioRig rig( cfg );
	rig.reset( simd_make_float3( -3.0f, 0.0f, 1.6f ), simd_make_float3( 0.0f, 0.0f, 1.6f ), 16.0f / 9.0f );
	need( bool( rig.addObstacleSphere( simd_make_float3( 5.0f, 0.0f, 1.6f ), 1.5f ) ),
		  "Failed adding photo mode obstacle sphere" );

	// Live lens overrides & framing guides.
	rig.setApertureFStop( 1.4f );
	rig.setFocusDistanceM( 2.85f );
	rig.setFocalLengthMm( 85.0f );
	rig.setRollDeg( 15.0f );
	rig.setGuideKind( kCompositionGuideRuleOfThirds );
	const PhotoModeGuideUniforms thirds = rig.buildGuideUniforms();
	need( thirds.lineCount == 4u && nearD( thirds.lines[0].x, 1.0 / 3.0, 1e-5 ) &&
			  nearD( thirds.lines[1].x, 2.0 / 3.0, 1e-5 ),
		  "Rule-of-thirds guide lines mismatch" );
	rig.setGuideKind( kCompositionGuideGoldenRatioPhi );
	const PhotoModeGuideUniforms phi = rig.buildGuideUniforms();
	need( phi.lineCount == 4u && nearD( phi.lines[0].x, 1.0 - kFrontierInvGoldenRatio, 1e-5 ) &&
			  nearD( phi.lines[1].x, kFrontierInvGoldenRatio, 1e-5 ),
		  "Golden-ratio guide lines mismatch" );

	{
		ScopedZeroAllocCheck z( "PhotoModeStudio_FlyOrbitCollision" );
		// Fly straight into obstacle sphere at (5,0,1.6) radius 1.5 -> must stay outside radius + camSphere!
		PhotoModeInput flyIn{};
		flyIn.localMoveAxis = simd_make_float3( 0.0f, 0.0f, 1.0f );
		flyIn.fastMove = true;
		bool hitCollision = false;
		for ( int i = 0; i < 60; ++i ) {
			const CameraFrameOutput& out = rig.step( flyIn, 1.0f / 60.0f );
			need( out.isAllFinite(), "PhotoMode non-finite during 6-DOF fly" );
			const float dObs = simd_length( out.positionM() - simd_make_float3( 5.0f, 0.0f, 1.6f ) );
			need( dObs >= 1.5f + cfg.photoMode.collisionSphereRadiusM - 1e-3f,
				  "PhotoMode collision sphere failed to keep camera outside obstacle" );
			if ( ( out.flags & kCameraFlagCollisionClamped ) != 0u ) {
				hitCollision = true;
			}
		}
		need( hitCollision, "PhotoMode never detected obstacle sphere collision" );

		// Verify live overrides landed in CameraFrameOutput.
		const CameraFrameOutput& ov = rig.currentOutput();
		need( nearD( ov.apertureFStop(), 1.4, 1e-4 ) && nearD( ov.focusDistanceM(), 2.85, 1e-4 ) &&
				  nearD( ov.focalLengthMm(), 85.0, 0.05 ) &&
				  nearD( ov.rollRad(), 15.0 * kFrontierDegToRad, 1e-4 ),
			  "PhotoMode live optical overrides did not reach CameraFrameOutput" );

		// Switch to orbital turntable and sweep 1 second.
		rig.setControlMode( kPhotoModeOrbitalTurntable );
		PhotoModeInput orbIn{};
		orbIn.turntableSpeedRadps = 1.2f;
		orbIn.autoFocusOrbitTarget = true;
		const float startOrbitDist =
			simd_length( rig.currentOutput().positionM() - simd_make_float3( 0.0f, 0.0f, 1.6f ) );
		for ( int i = 0; i < 60; ++i ) {
			const CameraFrameOutput& out = rig.step( orbIn, 1.0f / 60.0f );
			need( out.isAllFinite(), "PhotoMode non-finite during turntable orbit" );
		}
		const float endOrbitDist =
			simd_length( rig.currentOutput().positionM() - simd_make_float3( 0.0f, 0.0f, 1.6f ) );
		need( nearD( startOrbitDist, endOrbitDist, 0.05 ), "PhotoMode orbital turntable drifted off radius" );
		z.verifyZero();
	}

	std::printf(
		"[Test 7] Photo Mode Studio Rig (6-DOF Fly, Turntable, Collision Sphere, Guides, Lens) PASS\n" );
}

// ============================================================================
// TEST 8: Frontier Multi-Track Nonlinear Cinematic Sequencer
// ============================================================================
void testNonlinearCinematicSequencer( const GenreCamerasAndFrontierCinematicsConfig& cfg ) {
	NonlinearCinematicSequencer seq( cfg );
	seq.setSequenceDuration( 0u, secondsToTick( 6.0 ) );

	// Root sequence: Track 0 (Catmull-Rom) and Track 1 (CubicHermite).
	auto t0Res = seq.addCameraTrack( 0u );
	auto t1Res = seq.addCameraTrack( 0u );
	need( bool( t0Res ) && bool( t1Res ), "Failed creating sequencer camera tracks" );

	auto makeKey = []( double sec, simd_float3 pos, simd_float3 lookTarget, float fovDeg, float fStop,
					   CurveInterpMode mode, simd_float3 tanIn = simd_make_float3( 0.0f, 0.0f, 0.0f ),
					   simd_float3 tanOut = simd_make_float3( 0.0f, 0.0f, 0.0f ) ) -> TransformLensKeyframe {
		TransformLensKeyframe k{};
		k.tick = secondsToTick( sec );
		k.interpMode = static_cast<uint32_t>( mode );
		k.posAndFov = simd_make_float4( pos.x, pos.y, pos.z, fovDeg );
		k.quatXyzw = engine::camera::frontier::detail::makeLookRotation( lookTarget - pos, 0.0f ).vector;
		k.inTangentAndFocal = simd_make_float4( tanIn.x, tanIn.y, tanIn.z, 35.0f );
		k.outTangentAndAperture = simd_make_float4( tanOut.x, tanOut.y, tanOut.z, fStop );
		k.focusRollSensorPad = simd_make_float4( simd_length( lookTarget - pos ), 0.0f, 36.0f, 0.0f );
		return k;
	};

	const simd_float3 hero = simd_make_float3( 0.0f, 5.0f, 1.6f );
	need( bool( seq.addCameraKeyframe( 0u, 0u,
									   makeKey( 0.0, simd_make_float3( -6.0f, 0.0f, 1.6f ), hero, 45.0f, 2.8f,
												kCurveInterpCatmullRom ) ) ),
		  "k0" );
	need( bool( seq.addCameraKeyframe( 0u, 0u,
									   makeKey( 1.5, simd_make_float3( -2.0f, -1.0f, 2.0f ), hero, 40.0f, 2.4f,
												kCurveInterpCatmullRom ) ) ),
		  "k1" );
	need( bool( seq.addCameraKeyframe( 0u, 0u,
									   makeKey( 3.0, simd_make_float3( 3.0f, 0.0f, 2.4f ), hero, 35.0f, 2.0f,
												kCurveInterpCatmullRom ) ) ),
		  "k2" );
	need( bool( seq.addCameraKeyframe( 0u, 0u,
									   makeKey( 4.5, simd_make_float3( 6.0f, 2.0f, 1.8f ), hero, 42.0f, 2.8f,
												kCurveInterpCatmullRom ) ) ),
		  "k3" );
	need( bool( seq.addCameraKeyframe( 0u, 0u,
									   makeKey( 6.0, simd_make_float3( 8.0f, 4.0f, 1.6f ), hero, 50.0f, 3.2f,
												kCurveInterpCatmullRom ) ) ),
		  "k4" );

	need( bool( seq.addCameraKeyframe( 0u, 1u,
									   makeKey( 1.5, simd_make_float3( 0.0f, -4.0f, 4.0f ), hero, 32.0f, 2.0f,
												kCurveInterpCubicHermite, simd_make_float3( 0.0f, 0.0f, 0.0f ),
												simd_make_float3( 2.0f, 1.0f, -0.5f ) ) ) ),
		  "t1k0" );
	need( bool( seq.addCameraKeyframe( 0u, 1u,
									   makeKey( 4.5, simd_make_float3( 4.0f, -2.0f, 2.2f ), hero, 28.0f, 1.8f,
												kCurveInterpCubicHermite, simd_make_float3( 1.0f, 0.5f, -0.2f ),
												simd_make_float3( 0.0f, 0.0f, 0.0f ) ) ) ),
		  "t1k1" );

	// Camera Cut / Blend Track: Track 0 -> QuinticC2 Blend to Track 1 -> Hard Cut back to Track 0.
	need( bool( seq.addCutSegment( 0u, CameraCutSegment{ secondsToTick( 0.0 ), secondsToTick( 2.0 ), 0LL, 0u,
														 static_cast<uint16_t>( kCutBlendHardCut ), 10u } ) ),
		  "cut0" );
	need( bool( seq.addCutSegment( 0u, CameraCutSegment{ secondsToTick( 2.0 ), secondsToTick( 4.0 ),
														 secondsToTick( 0.5 ), 1u,
														 static_cast<uint16_t>( kCutBlendQuinticC2 ), 20u } ) ),
		  "cut1" );
	need( bool( seq.addCutSegment( 0u, CameraCutSegment{ secondsToTick( 4.0 ), secondsToTick( 6.0 ), 0LL, 0u,
														 static_cast<uint16_t>( kCutBlendHardCut ), 30u } ) ),
		  "cut2" );

	// Nested Sub-Sequence 1 active during [2.5s .. 3.5s] at 1.5x time scale with its own camera + VFX cue.
	auto childSeqRes = seq.createSequence( secondsToTick( 2.0 ) );
	need( bool( childSeqRes ), "Failed creating child sub-sequence" );
	const uint32_t childSeq = childSeqRes.value();
	need( bool( seq.addCameraTrack( childSeq ) ), "Failed adding child camera track" );
	need( bool( seq.addCameraKeyframe(
			  childSeq, 0u,
			  makeKey( 0.0, simd_make_float3( 0.0f, 2.5f, 1.7f ), hero, 26.0f, 1.8f, kCurveInterpLinear ) ) ),
		  "childK0" );
	need( bool( seq.addCameraKeyframe(
			  childSeq, 0u,
			  makeKey( 1.5, simd_make_float3( 0.8f, 2.6f, 1.75f ), hero, 24.0f, 1.8f, kCurveInterpLinear ) ) ),
		  "childK1" );
	need( bool( seq.addCue( childSeq, SequencerCueKeyframe{ secondsToTick( 0.6 ), 501u, kSequencerCueVfx, 1u,
															0u, 1.0f, 0.0f } ) ),
		  "childCue" );
	need( bool( seq.addSubSequenceClip( 0u, SubSequenceClip{ secondsToTick( 2.5 ), secondsToTick( 3.5 ), 0LL,
															 1.5, childSeq, 10, 0u, 0u } ) ),
		  "subClip" );

	// Root Audio/VFX/Event Cues.
	need( bool( seq.addCue( 0u, SequencerCueKeyframe{ secondsToTick( 0.5 ), 101u, kSequencerCueAudio, 0u, 0u,
													  1.0f, 0.0f } ) ),
		  "cue0" );
	need( bool( seq.addCue(
			  0u, SequencerCueKeyframe{ secondsToTick( 1.75 ), 102u, kSequencerCueVfx, 1u, 0u, 0.8f, 0.0f } ) ),
		  "cue1" );
	need( bool( seq.addCue( 0u, SequencerCueKeyframe{ secondsToTick( 4.25 ), 103u, kSequencerCueGameplayEvent,
													  2u, 0u, 0.5f, 0.0f } ) ),
		  "cue2" );
	need( bool( seq.addCue( 0u, SequencerCueKeyframe{ secondsToTick( 5.5 ), 104u, kSequencerCueAudio, 3u, 0u,
													  1.0f, 0.0f } ) ),
		  "cue3" );

	// Time-Dilation Track: 0.5x slow-mo [1s..2s], ramp to 2.0x [3s..4s].
	need( bool( seq.addTimeDilationKey(
			  0u, TimeDilationKeyframe{ secondsToTick( 0.0 ), 1.0f, kCurveInterpStep } ) ),
		  "td0" );
	need( bool( seq.addTimeDilationKey(
			  0u, TimeDilationKeyframe{ secondsToTick( 1.0 ), 0.5f, kCurveInterpLinear } ) ),
		  "td1" );
	need( bool( seq.addTimeDilationKey(
			  0u, TimeDilationKeyframe{ secondsToTick( 2.0 ), 0.5f, kCurveInterpLinear } ) ),
		  "td2" );
	need( bool( seq.addTimeDilationKey(
			  0u, TimeDilationKeyframe{ secondsToTick( 3.0 ), 2.0f, kCurveInterpStep } ) ),
		  "td3" );
	need( bool( seq.addTimeDilationKey(
			  0u, TimeDilationKeyframe{ secondsToTick( 4.0 ), 1.0f, kCurveInterpStep } ) ),
		  "td4" );

	// 8A. Bit-exact forward, backward & deterministic random-access scrub parity (0 allocs!).
	constexpr size_t kSampleCount = 121u;
	std::array<int64_t, kSampleCount> ticks{};
	std::array<CameraFrameOutput, kSampleCount> forwardFrames{};
	std::array<size_t, kSampleCount> randOrder{};
	for ( size_t i = 0u; i < kSampleCount; ++i ) {
		ticks[i] = frameToTick( static_cast<int64_t>( i * 3u ), 60u, 1u ); // 0.00s .. 6.00s step 0.05s
		randOrder[i] = i;
	}
	// Deterministic Fisher-Yates shuffle (fixed seed).
	uint32_t rng = 0x5EED1234u;
	for ( size_t i = kSampleCount - 1u; i > 0u; --i ) {
		rng = rng * 1664525u + 1013904223u;
		const size_t j = static_cast<size_t>( rng ) % ( i + 1u );
		std::swap( randOrder[i], randOrder[j] );
	}

	std::array<FiredSequencerCue, 32> cueScratch{};
	uint32_t cueCount = 0u;
	{
		ScopedZeroAllocCheck z( "Sequencer_BitExactScrubAndCues" );
		seq.resetCursor( 0LL );
		for ( size_t i = 0u; i < kSampleCount; ++i ) {
			forwardFrames[i] = seq.scrubToTick( ticks[i], cueScratch, cueCount, kScrubCueSuppress );
			need( forwardFrames[i].isAllFinite(), "Sequencer produced non-finite frame during forward scrub" );
		}
		// Verify sub-sequence flag active at t=3.0s (index 60).
		need( ( forwardFrames[60].flags & kCameraFlagSubSequenceActive ) != 0u,
			  "Nested sub-sequence did not activate at t=3.0s" );

		// Backward scrub: MUST be bit-exact identical to forward scrub!
		for ( size_t idx = kSampleCount; idx > 0u; --idx ) {
			const size_t i = idx - 1u;
			const CameraFrameOutput backFrame =
				seq.scrubToTick( ticks[i], cueScratch, cueCount, kScrubCueSuppress );
			if ( !backFrame.bitEquals( forwardFrames[i] ) ) {
				need( false,
					  "Backward scrub frame differed from forward scrub at sample " + std::to_string( i ) );
			}
		}

		// Random jump scrub: MUST be bit-exact identical to forward scrub!
		for ( size_t stepIdx = 0u; stepIdx < kSampleCount; ++stepIdx ) {
			const size_t i = randOrder[stepIdx];
			const CameraFrameOutput randFrame =
				seq.scrubToTick( ticks[i], cueScratch, cueCount, kScrubCueSuppress );
			if ( !randFrame.bitEquals( forwardFrames[i] ) ) {
				need( false, "Random-access scrub frame differed from forward scrub at sample " +
								 std::to_string( i ) );
			}
		}

		// 8B. Event cues fire strictly ONCE per crossing across 360 fine forward steps (root + sub-sequence!).
		seq.resetCursor( 0LL );
		std::array<uint32_t, 5> expectedIds = { 101u, 102u, 501u, 103u, 104u };
		std::array<uint32_t, 5> fireCounts = { 0u, 0u, 0u, 0u, 0u };
		uint32_t totalFired = 0u;
		for ( int f = 1; f <= 360; ++f ) {
			const int64_t t = frameToTick( static_cast<int64_t>( f ), 60u, 1u );
			(void)seq.scrubToTick( t, cueScratch, cueCount, kScrubCueForwardOnly );
			for ( uint32_t c = 0u; c < cueCount; ++c ) {
				++totalFired;
				for ( size_t e = 0u; e < expectedIds.size(); ++e ) {
					if ( cueScratch[c].cueId == expectedIds[e] ) {
						++fireCounts[e];
					}
				}
			}
		}
		if ( totalFired != 5u ) {
			need( false,
				  "Expected 5 total cues fired across 6s forward scrub, got " + std::to_string( totalFired ) );
		}
		for ( size_t e = 0u; e < fireCounts.size(); ++e ) {
			if ( fireCounts[e] != 1u ) {
				need( false, "Cue id " + std::to_string( expectedIds[e] ) + " did not fire exactly once" );
			}
		}

		// Re-scrubbing same tick fires 0 cues.
		(void)seq.scrubToTick( frameToTick( 360LL, 60u, 1u ), cueScratch, cueCount, kScrubCueForwardOnly );
		need( cueCount == 0u, "Stationary scrub fired duplicate cues" );

		// Reverse scrub with Bidirectional policy fires all 5 cues once in reverse.
		uint32_t revFired = 0u;
		for ( int f = 359; f >= 0; --f ) {
			const int64_t t = frameToTick( static_cast<int64_t>( f ), 60u, 1u );
			(void)seq.scrubToTick( t, cueScratch, cueCount, kScrubCueBidirectional );
			revFired += cueCount;
		}
		need( revFired == 5u, "Bidirectional reverse scrub did not fire all 5 cues exactly once" );

		// 8C. Analytic time-dilation invertibility & playback rate check.
		for ( int s = 0; s <= 12; ++s ) {
			const int64_t t = secondsToTick( 0.5 * static_cast<double>( s ) );
			const double wall = seq.sequenceTickToWallTimeSec( 0u, t );
			const int64_t roundTrip = seq.wallTimeSecToSequenceTick( 0u, wall );
			need( std::abs( roundTrip - t ) <= 2LL,
				  "Analytic time-dilation round-trip error exceeded 2 ticks" );
		}
		seq.resetCursor( secondsToTick( 1.0 ) );
		(void)seq.stepWallTime( 0.5, cueScratch, cueCount );
		const int64_t slowAdvance = seq.currentTick() - secondsToTick( 1.0 );
		seq.resetCursor( secondsToTick( 3.0 ) );
		(void)seq.stepWallTime( 0.5, cueScratch, cueCount );
		const int64_t fastAdvance = seq.currentTick() - secondsToTick( 3.0 );
		need( nearD( tickToSeconds( slowAdvance ), 0.25, 1e-3 ) &&
				  nearD( tickToSeconds( fastAdvance ), 1.0, 1e-3 ),
			  "Time-dilation playback did not advance at 0.5x vs 2.0x exact rate" );
		z.verifyZero();
	}

	std::printf(
		"[Test 8] Nonlinear Sequencer (Bit-Exact Scrub, Cues Once, Sub-Sequences, Time-Dilation) PASS\n" );
}

// ============================================================================
// TEST 9: Automated Shot-Reverse-Shot Dialogue Cinematographer (180-Deg Rule)
// ============================================================================
void testAutomatedDialogueDirector( const GenreCamerasAndFrontierCinematicsConfig& cfg ) {
	AutomatedDialogueDirector director( cfg );

	DialogueSceneState scene{};
	scene.actorA = DialogueActorState{
		1u,
		simd_make_float3( 0.0f, 0.0f, 1.65f ),
		engine::camera::frontier::detail::safeNormalize3( simd_make_float3( 2.6f, 0.9f, 0.0f ),
														  simd_make_float3( 1.0f, 0.0f, 0.0f ) ),
		0.44f,
	};
	scene.actorB = DialogueActorState{
		2u,
		simd_make_float3( 2.6f, 0.9f, 1.65f ),
		engine::camera::frontier::detail::safeNormalize3( simd_make_float3( -2.6f, -0.9f, 0.0f ),
														  simd_make_float3( -1.0f, 0.0f, 0.0f ) ),
		0.44f,
	};
	scene.activeSpeakerId = 1u;
	scene.aspectRatio = 16.0f / 9.0f;

	// Start on positive half-plane of oblique line of action.
	director.beginConversation( scene, simd_make_float3( 0.5f, 3.5f, 1.65f ) );
	need( director.lockedLineSideSign() > 0.0f, "DialogueDirector failed to lock positive half-plane" );

	simd_float3 otsSpeakerAPos = simd_make_float3( 0.0f, 0.0f, 0.0f );
	simd_float3 otsSpeakerBPos = simd_make_float3( 0.0f, 0.0f, 0.0f );
	bool sawOtsA = false;
	bool sawOtsB = false;
	bool sawCloseUp = false;
	bool sawReaction = false;

	{
		ScopedZeroAllocCheck z( "AutomatedDialogueDirector_180Rule" );
		constexpr int kTotalFrames = 1440; // 24 seconds at 60 Hz
		for ( int f = 0; f < kTotalFrames; ++f ) {
			const float tSec = static_cast<float>( f ) / 60.0f;
			if ( tSec < 8.0f ) {
				scene.activeSpeakerId = 1u; // Long monologue -> triggers OTS A + Listener B reaction insert!
				scene.dramaticIntensity01 = 0.3f;
			} else if ( tSec < 13.0f ) {
				scene.activeSpeakerId = 2u; // Speaker B turn -> OTS B (reverse shot on SAME 180 half-plane!)
				scene.dramaticIntensity01 = 0.4f;
			} else if ( tSec < 18.0f ) {
				scene.activeSpeakerId = 1u; // Dramatic peak -> Close-Up Speaker A!
				scene.dramaticIntensity01 = 0.9f;
			} else {
				scene.activeSpeakerId = 2u;
				scene.dramaticIntensity01 = 0.3f;
			}

			const CameraFrameOutput& out = director.step( scene, 1.0f / 60.0f );
			need( out.isAllFinite(), "DialogueDirector produced non-finite frame" );

			// STRICT 180-DEGREE LINE OF ACTION CHECK ON EVERY SINGLE FRAME!
			const float signedDist = director.signedLineOfActionDistanceM(
				out.positionM(), scene.actorA.headPositionM, scene.actorB.headPositionM );
			if ( signedDist < cfg.dialogue.minLineOfActionMarginM - 1e-4f ) {
				need( false, "180-DEGREE LINE VIOLATION at frame " + std::to_string( f ) +
								 " (signedDist=" + std::to_string( signedDist ) + ")" );
			}

			if ( director.activeShot() == kDialogueShotOverTheShoulderSpeaker &&
				 director.activeSpeakerId() == 1u ) {
				otsSpeakerAPos = out.positionM();
				sawOtsA = true;
			}
			if ( director.activeShot() == kDialogueShotOverTheShoulderSpeaker &&
				 director.activeSpeakerId() == 2u ) {
				otsSpeakerBPos = out.positionM();
				sawOtsB = true;
			}
			if ( director.activeShot() == kDialogueShotCloseUpSpeaker ) {
				sawCloseUp = true;
			}
			if ( director.activeShot() == kDialogueShotReactionListener ) {
				sawReaction = true;
			}
		}
		z.verifyZero();
	}

	need( sawOtsA && sawOtsB, "DialogueDirector failed to shoot both OTS A and reverse OTS B" );
	need( simd_length( otsSpeakerAPos - otsSpeakerBPos ) > 2.5f,
		  "OTS A and reverse OTS B camera positions did not actually reverse across shoulders" );
	need( sawCloseUp, "DialogueDirector failed to cut to Close-Up during high dramatic intensity" );
	need( sawReaction && director.reactionShotCount() >= 1u,
		  "DialogueDirector failed to insert listener reaction shot during monologue" );
	need( director.cutCount() >= 4u, "DialogueDirector cut count unexpectedly low" );

	// Also prove locking the OPPOSITE half-plane (-1) keeps all shots strictly on that opposite half-plane!
	director.beginConversation( scene, simd_make_float3( 2.0f, -3.5f, 1.65f ) );
	need( director.lockedLineSideSign() < 0.0f, "DialogueDirector failed to lock negative half-plane" );
	const std::array<DialogueShotType, 5> allShots = {
		kDialogueShotEstablishingTwoShot, kDialogueShotOverTheShoulderSpeaker, kDialogueShotCloseUpSpeaker,
		kDialogueShotReactionListener,	  kDialogueShotMediumTwoShot,
	};
	const std::array<uint32_t, 2> speakers = { 1u, 2u };
	for ( DialogueShotType st : allShots ) {
		for ( uint32_t spk : speakers ) {
			const CameraFrameOutput cam =
				director.computeShotCamera( st, scene.actorA, scene.actorB, spk, 16.0f / 9.0f );
			const float sd = director.signedLineOfActionDistanceM( cam.positionM(), scene.actorA.headPositionM,
																   scene.actorB.headPositionM );
			need( sd >= cfg.dialogue.minLineOfActionMarginM - 1e-4f,
				  "Negative half-plane 180-degree invariant violated" );
		}
	}

	std::printf( "[Test 9] Automated Dialogue Director (Strict 180-Deg Line, OTS/CU/2-Shot/Reaction) PASS\n" );
}

// ============================================================================
// TEST 10: Zero-Alloc Live Take Recorder -> Exact Sequencer Replay
// ============================================================================
void testRecordedOptics( GenreCamerasAndFrontierCinematicsConfig cfg ) {
	cfg.takeRecorder.positionDedupEpsilonM = .001f;
	cfg.takeRecorder.rotationDedupEpsilonRad = .001f;
	LiveTakeRecorder rec( cfg );
	TransformLensTrack track;
	track.reserve( 32u );
	const auto step = rec.samplePeriodTicks();
	constexpr uint32_t actor = 15u, other = 32u;
	constexpr int64_t origin = -83LL;
	constexpr float aspect = 16.f / 9.f;
	const auto initial = engine::camera::frontier::detail::buildCameraFrameFromQuat(
		simd_make_float3( 1.f, 0.f, 2.f ), simd_quaternion( 0.f, 0.f, 0.f, 1.f ), 40.f, 24.f, 3.f, 6.f, 0.f,
		.1f, 120.f, aspect, kGenreCameraCinematicSequencer );
	auto f = initial;
	auto evaluate = [&]( int64_t localTick ) {
		return track.evaluateAtTick( localTick, .5f, aspect, .1f, 120.f, 23u, kCameraFlagNone );
	};
	{
		ScopedZeroAllocCheck z( "LiveTakeRecorder_OpticalCut" );
		rec.beginTake( origin );
		need( rec.recordCameraFrame( origin, actor, f ), "Opening camera" );
		need( rec.recordCameraFrame( origin + step, actor, f ), "Static camera" );
		need( rec.sampleCount() == 1u, "Exact duplicate should be coalesced" );
		f.upAndFocus.w = 3.f;
		need( rec.recordCameraFrame( origin + step * 2, actor, f ), "Focus" );
		f.rightAndAperture.w = 1.6f;
		need( rec.recordCameraFrame( origin + step * 3, actor, f ), "Aperture" );
		f.opticsAndPlanes.y = .25f;
		need( rec.recordCameraFrame( origin + step * 4, actor, f ), "Roll" );
		f.opticsAndPlanes.x = 30.f;
		f.forwardAndFocal.w *= 30.f / 24.f;
		need( rec.recordCameraFrame( origin + step * 5, actor, f ), "Sensor" );
		f.flags = kCameraFlagCollisionClamped;
		need( rec.recordCameraFrame( origin + step * 6, actor, f ), "Bounds" );
		need( rec.recordCameraFrame( origin + step * 6, other, initial ), "Other camera" );
		need( rec.sampleCount() == 7u, "Still optics change or second track lost" );
		const int64_t cut = step * 6 + step / 2;
		f.positionAndFov.x = 21.f;
		f.flags = kCameraFlagHardCut;
		need( rec.recordCameraFrame( origin + cut, actor, f ), "Cut" );
		f.positionAndFov.x = 22.f;
		f.flags = 0u;
		need( rec.recordCameraFrame( origin + cut, actor, f ), "Same time final correction" );
		need( !rec.recordCameraFrame( origin + cut - 1, actor, f ), "Reversed input accepted" );
		f.positionAndFov.x = 200.f;
		need( rec.recordCameraFrame( origin + cut + 1, actor, f ), "Within sample interval" );
		f.positionAndFov.x = 23.f;
		need( rec.recordCameraFrame( origin + cut + step, actor, f ), "Cut movement" );
		rec.endTake();
		need( rec.sampleCount() == 9 && rec.droppedSampleCount() == 1, "Take admission" );
		need( rec.bakeToTransformLensTrack( actor, track, kCurveInterpCatmullRom ) == 8u, "Track size" );
		need( evaluate( 0 ).sensorWidthMm() == 24.f && evaluate( 2 * step ).focusDistanceM() == 3.f &&
				  evaluate( 3 * step ).apertureFStop() == 1.6f && evaluate( 4 * step ).rollRad() == .25f &&
				  evaluate( 5 * step ).sensorWidthMm() == 30.f &&
				  evaluate( 6 * step ).flags == kCameraFlagCollisionClamped,
			  "Lens or flags lost in playback" );
		need( evaluate( 6 * step - step / 2 ).positionM().x == 1.f &&
				  evaluate( cut - 1 ).positionM().x == 1.f && evaluate( cut ).positionM().x == 22.f &&
				  evaluate( cut ).flags == kCameraFlagHardCut && evaluate( cut + 1 ).flags == 0u,
			  "Cut anticipated or leaked past sample" );
		need( rec.bakeToTransformLensTrack( other, track ) == 1u &&
				  evaluate( 6 * step ).sensorWidthMm() == 24.f,
			  "Gate from other actor" );
		z.verifyZero();
	}
	track.reserve( 2 );
	need( rec.bakeToTransformLensTrack( actor, track ) == 2u, "Shrunken key budget" );
	rec.reserve( 2u, 1u );
	rec.beginTake( 10 );
	need( !rec.recordCameraFrame( 9, actor, initial ) && rec.recordCameraFrame( 10, actor, initial ) &&
			  !rec.recordCameraFrame( 10, other, initial ),
		  "Start or track boundary" );
	need( rec.recordCameraFrame( 10 + step, actor, f ) && rec.recordCameraFrame( 10 + 2 * step, actor, f ) &&
			  !rec.recordCameraFrame( 10 + 3 * step, actor, initial ) && rec.sampleCount() == 2u,
		  "Shrunken sample budget" );
	rec.beginTake( std::numeric_limits<int64_t>::min() );
	need( !rec.recordCameraFrame( 0, actor, initial ) && rec.recordCameraFrame( -1, actor, initial ) &&
			  rec.bakeToTransformLensTrack( actor, track ) == 1u &&
			  track.keyframes().back().tick == std::numeric_limits<int64_t>::max(),
		  "Relative tick range" );
	std::printf( "[Test 11] Film gate, focus, aperture, cut boundary and changed limits PASS\n" );
}

void testZeroAllocTakeRecorderAndReplay( const GenreCamerasAndFrontierCinematicsConfig& cfg ) {
	LiveTakeRecorder recorder( cfg );
	NonlinearCinematicSequencer replaySeq( cfg );
	need( bool( replaySeq.addCameraTrack( 0u ) ), "Failed creating replay track" );
	TransformLensTrack* replayTrack = replaySeq.mutableCameraTrack( 0u, 0u );
	need( replayTrack != nullptr, "Null replay track" );

	VehicleCameraRig liveRig( cfg );
	liveRig.setMount( kVehicleMountDriftLag );
	VehicleCameraInput vIn{};
	liveRig.reset( vIn );

	constexpr uint32_t kRecordedFrames = 180u;
	std::array<CameraFrameOutput, kRecordedFrames> capturedFrames{};

	// Record 180 frames + bake into pre-reserved sequencer track with ZERO heap allocations!
	{
		ScopedZeroAllocCheck z( "LiveTakeRecorder_CaptureAndBake" );
		recorder.beginTake( 0LL );
		for ( uint32_t f = 0u; f < kRecordedFrames; ++f ) {
			const float t = static_cast<float>( f ) / 60.0f;
			vIn.chassisPositionM = simd_make_float3( 15.0f * t, 2.5f * std::sin( t * 1.4f ), 0.0f );
			vIn.linearVelocityMps = simd_make_float3( 15.0f, 3.5f * std::cos( t * 1.4f ), 0.0f );
			const float yaw = 0.2f * std::cos( t * 1.4f );
			vIn.chassisRotation = simd_quaternion( yaw, simd_make_float3( 0.0f, 0.0f, 1.0f ) );
			capturedFrames[f] = liveRig.step( vIn, 1.0f / 60.0f );
			const int64_t tick = frameToTick( static_cast<int64_t>( f ), 60u, 1u );
			need( recorder.recordCameraFrame( tick, 1u, capturedFrames[f] ), "Take recorder dropped sample" );
		}
		recorder.endTake();
		const uint32_t baked = recorder.bakeToTransformLensTrack( 1u, *replayTrack, kCurveInterpCatmullRom );
		need( baked == kRecordedFrames, "Take recorder baked keyframe count mismatch" );
		z.verifyZero();
	}

	// Verify exact trajectory replay at every recorded tick (forward & reverse) with ZERO heap allocations!
	{
		ScopedZeroAllocCheck z( "LiveTakeRecorder_ExactReplay" );
		float maxPosErrM = 0.0f;
		float maxFovErrDeg = 0.0f;
		for ( uint32_t f = 0u; f < kRecordedFrames; ++f ) {
			const int64_t tick = frameToTick( static_cast<int64_t>( f ), 60u, 1u );
			const CameraFrameOutput replayed = replaySeq.evaluateAtTick( tick, 16.0f / 9.0f );
			need( replayed.isAllFinite(), "Replayed take frame is non-finite" );
			maxPosErrM =
				std::max( maxPosErrM, simd_length( replayed.positionM() - capturedFrames[f].positionM() ) );
			maxFovErrDeg = std::max(
				maxFovErrDeg, std::abs( replayed.verticalFovDeg() - capturedFrames[f].verticalFovDeg() ) );
			const float qDot = std::abs( simd_dot( replayed.rotationQuat, capturedFrames[f].rotationQuat ) );
			need( qDot > 0.99999f, "Replayed take rotation drifted from recorded trajectory" );
		}
		if ( maxPosErrM >= 1e-5f ) {
			need( false, "Replayed take position error exceeded 1e-5 m: " + std::to_string( maxPosErrM ) );
		}
		need( maxFovErrDeg < 1e-4f, "Replayed take FOV error exceeded 1e-4 deg" );
		z.verifyZero();
	}

	std::printf( "[Test 10] Zero-Alloc Live Take Recorder & Exact Deterministic Sequencer Replay PASS\n" );
}

} // namespace

int main( int argc, char** argv ) {
	const std::string base =
		( argc > 1 && argv[1] != nullptr ) ? std::string( argv[1] ) : std::string( "OrraMetal" );
	@autoreleasepool {
		try {
			const GenreCamerasAndFrontierCinematicsConfig cfg = testMirroredConfigAndNegativeOverrides( base );
			testSideScroller25DRig( cfg );
			testIsometricRtsRig( cfg );
			testTopDownTwinStickRig( cfg );
			testDynamicSplitScreenSolver( cfg );
			testVehicleCameraRig( cfg );
			testPhotoModeStudioRig( cfg );
			testNonlinearCinematicSequencer( cfg );
			testAutomatedDialogueDirector( cfg );
			testZeroAllocTakeRecorderAndReplay( cfg );
			testRecordedOptics( cfg );
			std::printf(
				"[GenreCamerasAndCinematicsTest] ALL 10 GENRE CAMERA RIGS, FRONTIER NONLINEAR SEQUENCER, "
				"180-DEGREE DIALOGUE DIRECTOR & ZERO-ALLOC TAKE RECORDER SUITES PASSED!\n" );
			return 0;
		} catch ( const std::exception& e ) {
			std::fprintf( stderr, "[GenreCamerasAndCinematicsTest FAIL] %s\n", e.what() );
			return 1;
		}
	}
}
