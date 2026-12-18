// ============================================================================
// Live Apple Silicon Verification Suite for Cinema Frontier Lane 2:
//   AutonomousDirectorAndMultiCamEditorial
//     - OrraMetal/Engine/Cinematics/CinemaFrontier/AutonomousDirectorAndMultiCamEditorial.h
//     - OrraMetal/Engine/Cinematics/CinemaFrontier/AutonomousDirectorAndMultiCamEditorial.hpp
//     - OrraMetal/Engine/Config/Cinematics/CinemaFrontier/
//         autonomous_director_and_multi_cam_editorial_config.json
//
// Suites:
//   Suite 0: Config load (Engine-only, no Game duplicate), upward overrides,
//            8 strict negative controls & zero-cost disabled path (0 allocs)
//   Suite 1: 180-deg Line-of-Action violation vs legal reverse shot, neutral
//            cutaway axis bridge, 30-deg / 20% focal jump-cut guard, Eyeline
//            screen-direction matching, Multi-Subject Ensemble Framing &
//            anti-joint-crop proof
//   Suite 2: Virtual 1st AC torque/velocity-limited focus pull, anticipation
//            lead, dialogue & threat S-curve rack-focus beats, and 7-rig
//            Operator Physics (Steadicam strictly damps handheld footstep shock)
//   Suite 3: Live Multi-Cam Production Switcher (J-Cut audio lead, L-Cut audio
//            trail, Match-on-Action peak-velocity cut, Whip-Pan Oner continuous
//            angular velocity across hidden splice, Foreground-Wipe Oner, AI
//            Grammar Director & C1/C2 zero-pop Gameplay <-> Cinematic handoff)
//   Suite 4: Non-Linear Editorial Conform round-trip (CMX 3600 EDL bit-exact
//            timecodes, OpenTimelineIO .otio JSON clips/takes/speed-ramps,
//            FCPXML 1.10 export, Slip/Slide/Ripple edits, Aspect-Ratio morph
//            2.39 -> 1.43 monotonic, Virtual Scouting lens/ephemeris/shot-list
//            CSV+JSON, and strictly 0 steady-state allocs over 600 hot ticks!)
// ============================================================================

#import <Foundation/Foundation.h>

#include "Engine/Cinematics/CinemaFrontier/AutonomousDirectorAndMultiCamEditorial.hpp"
#include "Engine/Core/Config.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <new>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace {

std::atomic<bool> gTrackAllocs{ false };
std::atomic<uint64_t> gAllocCount{ 0ull };

void* trackedAlloc( std::size_t size, std::size_t alignment ) {
	if ( gTrackAllocs.load( std::memory_order_relaxed ) ) {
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

class ScopedZeroAllocProbe {
public:
	explicit ScopedZeroAllocProbe( const char* label ) noexcept : label_( label ) {
		gAllocCount.store( 0ull, std::memory_order_seq_cst );
		gTrackAllocs.store( true, std::memory_order_seq_cst );
	}
	~ScopedZeroAllocProbe() noexcept { gTrackAllocs.store( false, std::memory_order_seq_cst ); }

	void verifyZero() {
		gTrackAllocs.store( false, std::memory_order_seq_cst );
		const uint64_t count = gAllocCount.load( std::memory_order_seq_cst );
		if ( count != 0ull ) {
			throw std::runtime_error( std::string( "Non-zero steady-state heap allocations in " ) + label_ +
									  ": " + std::to_string( count ) );
		}
	}

private:
	const char* label_ = "";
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

namespace {

using namespace engine::cinematics::cinema_frontier;
using namespace engine::core;

void need( bool cond, std::string_view msg ) {
	if ( !cond ) {
		gTrackAllocs.store( false, std::memory_order_seq_cst );
		throw std::runtime_error( std::string( msg ) );
	}
}

bool nearD( double a, double b, double tol = 1e-4 ) noexcept {
	return std::isfinite( a ) && std::isfinite( b ) && std::fabs( a - b ) <= tol;
}

std::filesystem::path locateOrraMetalRoot() {
	std::error_code ec;
	std::filesystem::path cur = std::filesystem::current_path( ec );
	for ( int depth = 0; depth < 6; ++depth ) {
		if ( std::filesystem::is_directory( cur / "OrraMetal" / "Engine" / "Config", ec ) ) {
			return cur / "OrraMetal";
		}
		if ( std::filesystem::is_directory( cur / "Engine" / "Config", ec ) ) {
			return cur;
		}
		if ( !cur.has_parent_path() || cur.parent_path() == cur ) {
			break;
		}
		cur = cur.parent_path();
	}
	return std::filesystem::path( "OrraMetal" );
}

ActorStagePose makeActor( uint32_t id, simd_float3 worldPos, simd_float3 lookDir, float speakW = 0.0f,
						  float threatW = 0.0f, simd_float3 vel = simd_make_float3( 0.0f, 0.0f, 0.0f ) ) noexcept {
	ActorStagePose a{};
	a.worldPos = worldPos;
	a.eyePos = simd_make_float3( worldPos.x, worldPos.y, worldPos.z + 1.60f );
	a.lookDir = lookDir;
	a.headTopZ = worldPos.z + 1.76f;
	a.jointHeights[kJointBandAnkle] = 0.10f;
	a.jointHeights[kJointBandKnee] = 0.50f;
	a.jointHeights[kJointBandWristHip] = 0.90f;
	a.jointHeights[kJointBandNeck] = 1.44f;
	a.speakingWeight01 = speakW;
	a.threatWeight01 = threatW;
	a.actorId = id;
	a.bodyRadiusM = 0.24f;
	a.velocityMps = vel;
	return a;
}

// ============================================================================
// Suite 0: Config Load, Upward Overrides, 8 Strict Negative Controls &
//          Zero-Cost Disabled Path (0 Allocations)
// ============================================================================
AutonomousDirectorAndMultiCamEditorialConfig testSuite0ConfigAndDisabled( const std::filesystem::path& orraRoot ) {
	const std::filesystem::path engineJsonPath =
		orraRoot /
		"Engine/Config/Cinematics/CinemaFrontier/autonomous_director_and_multi_cam_editorial_config.json";
	const std::filesystem::path forbiddenGameDupPath =
		orraRoot /
		"Game/Config/Cinematics/CinemaFrontier/autonomous_director_and_multi_cam_editorial_config.json";

	std::error_code ec;
	need( std::filesystem::is_regular_file( engineJsonPath, ec ),
		  "Engine config JSON missing at expected CinemaFrontier path" );
	need( !std::filesystem::exists( forbiddenGameDupPath, ec ),
		  "Config mirror rule violated: no duplicate config allowed under Game/Config/Cinematics/CinemaFrontier/" );

	ConfigRegistry reg( orraRoot );
	const auto loadRes = AutonomousDirectorAndMultiCamEditorialConfig::loadDefaultConfig( reg );
	need( bool( loadRes ),
		  "Failed loading AutonomousDirectorAndMultiCamEditorialConfig: " +
			  ( loadRes ? std::string{} : loadRes.error().format() ) );

	const AutonomousDirectorAndMultiCamEditorialConfig baseCfg = *loadRes.value();
	need( baseCfg.schemaVersion == 1u, "schema_version must be 1" );
	need( baseCfg.enabled, "Default config must be enabled" );
	need( baseCfg.limits.maxActors == 32u, "Default max_actors mismatch" );
	need( baseCfg.limits.maxCameraRigs == 16u, "Default max_camera_rigs mismatch" );
	need( nearD( baseCfg.filmGrammar.minCutAngleDeg, 30.0, 1e-5 ), "Default min_cut_angle_deg mismatch" );
	need( nearD( baseCfg.filmGrammar.minFocalSizeDeltaFrac, 0.20, 1e-5 ),
		  "Default min_focal_size_delta_frac mismatch" );
	need( nearD( baseCfg.switcher.defaultJCutLeadSec, 0.45, 1e-5 ), "Default J-cut lead mismatch" );
	need( nearD( baseCfg.switcher.defaultLCutTrailSec, 0.55, 1e-5 ), "Default L-cut trail mismatch" );
	need( baseCfg.editorial.scoutingLensKitFocalMm.size() == 6u, "Default lens kit count mismatch" );
	need( baseCfg.editorial.scoutingLensKitMinTStop.size() == 6u, "Default lens kit T-stop count mismatch" );

	// Upward overrides (zero hardcoded policy ceilings!).
	const std::string_view kModPath = "Cinematics/CinemaFrontier/AutonomousDirectorAndMultiCamEditorial";
	{
		ConfigRegistry upReg( orraRoot );
		upReg.setEngineOverrideJson(
			kModPath,
			R"({"limits":{"max_actors":256,"max_camera_rigs":64,"max_clips_per_track":4096},"film_grammar":{"ensemble_max_focal_mm":600.0,"ensemble_max_pullback_m":120.0},"focus_puller":{"max_motor_velocity_mps":25.0,"max_focus_distance_m":500.0},"editorial":{"max_speed_ramp_multiplier":64.0}})" );
		const auto upRes = AutonomousDirectorAndMultiCamEditorialConfig::loadDefaultConfig( upReg );
		need( bool( upRes ),
			  "Upward override rejected: " + ( upRes ? std::string{} : upRes.error().format() ) );
		const auto& u = *upRes.value();
		need( u.limits.maxActors == 256u && u.limits.maxCameraRigs == 64u && u.limits.maxClipsPerTrack == 4096u,
			  "Upward limit overrides not applied" );
		need( nearD( u.filmGrammar.ensembleMaxFocalMm, 600.0, 1e-4 ) &&
				  nearD( u.filmGrammar.ensembleMaxPullbackM, 120.0, 1e-4 ),
			  "Upward film_grammar overrides not applied" );
		need( nearD( u.focusPuller.maxMotorVelocityMps, 25.0, 1e-4 ) &&
				  nearD( u.focusPuller.maxFocusDistanceM, 500.0, 1e-4 ),
			  "Upward focus_puller overrides not applied" );
		need( nearD( u.editorial.maxSpeedRampMultiplier, 64.0, 1e-4 ),
			  "Upward editorial speed-ramp override not applied" );
	}

	// 8 Strict Negative Controls:
	// NC1: Wrong schema_version
	{
		ConfigRegistry badReg( orraRoot );
		badReg.setEngineOverrideJson( kModPath, R"({"schema_version": 2})" );
		const auto r = AutonomousDirectorAndMultiCamEditorialConfig::loadDefaultConfig( badReg );
		need( !r && r.error().code == ConfigErrorCode::SchemaVersionMismatch,
			  "NC1: Expected SchemaVersionMismatch for schema_version=2" );
	}
	// NC2: Unknown key rejected by finishStrict()
	{
		ConfigRegistry badReg( orraRoot );
		badReg.setEngineOverrideJson( kModPath, R"({"rogue_director_knob": 42})" );
		const auto r = AutonomousDirectorAndMultiCamEditorialConfig::loadDefaultConfig( badReg );
		need( !r && r.error().code == ConfigErrorCode::UnknownKey,
			  "NC2: Expected UnknownKey for rogue_director_knob" );
	}
	// NC3: Inverted ensemble focal range (min >= max)
	{
		ConfigRegistry badReg( orraRoot );
		badReg.setEngineOverrideJson(
			kModPath, R"({"film_grammar":{"ensemble_min_focal_mm":140.0,"ensemble_max_focal_mm":85.0}})" );
		const auto r = AutonomousDirectorAndMultiCamEditorialConfig::loadDefaultConfig( badReg );
		need( !r && r.error().code == ConfigErrorCode::RangeViolation,
			  "NC3: Expected RangeViolation when ensemble_min_focal_mm >= ensemble_max_focal_mm" );
	}
	// NC4: Inverted focus distance range (min >= max)
	{
		ConfigRegistry badReg( orraRoot );
		badReg.setEngineOverrideJson(
			kModPath, R"({"focus_puller":{"min_focus_distance_m":8.0,"max_focus_distance_m":4.0}})" );
		const auto r = AutonomousDirectorAndMultiCamEditorialConfig::loadDefaultConfig( badReg );
		need( !r && r.error().code == ConfigErrorCode::RangeViolation,
			  "NC4: Expected RangeViolation when min_focus_distance_m >= max_focus_distance_m" );
	}
	// NC5: Physically invalid Steadicam amplification > handheld gain
	{
		ConfigRegistry badReg( orraRoot );
		badReg.setEngineOverrideJson(
			kModPath,
			R"({"operator_rig":{"handheld_footstep_impulse_gain":0.4,"steadicam_footstep_attenuation":0.9}})" );
		const auto r = AutonomousDirectorAndMultiCamEditorialConfig::loadDefaultConfig( badReg );
		need( !r && r.error().code == ConfigErrorCode::RangeViolation,
			  "NC5: Expected RangeViolation when steadicam_footstep_attenuation > handheld_footstep_impulse_gain" );
	}
	// NC6: Mismatched scouting lens kit array lengths
	{
		ConfigRegistry badReg( orraRoot );
		badReg.setEngineOverrideJson(
			kModPath,
			R"({"editorial":{"scouting_lens_kit_focal_mm":[24.0,50.0],"scouting_lens_kit_min_tstop":[1.4]}})" );
		const auto r = AutonomousDirectorAndMultiCamEditorialConfig::loadDefaultConfig( badReg );
		need( !r && r.error().code == ConfigErrorCode::RangeViolation,
			  "NC6: Expected RangeViolation for mismatched lens kit array sizes" );
	}
	// NC7: Invalid drop-frame flag at 24 fps
	{
		ConfigRegistry badReg( orraRoot );
		badReg.setEngineOverrideJson(
			kModPath, R"({"editorial":{"default_fps_num":24,"default_fps_den":1,"default_drop_frame":true}})" );
		const auto r = AutonomousDirectorAndMultiCamEditorialConfig::loadDefaultConfig( badReg );
		need( !r && r.error().code == ConfigErrorCode::RangeViolation,
			  "NC7: Expected RangeViolation for drop_frame=true at 24 fps" );
	}
	// NC8: Non-finite JSON literal rejected strictly
	{
		const auto r = AutonomousDirectorAndMultiCamEditorialConfig::fromJsonString( R"({"schema_version":NaN})" );
		need( !r && r.error().code == ConfigErrorCode::ParseError,
			  "NC8: Expected ParseError for non-finite NaN JSON" );
	}

	// Zero-cost disabled path proof (STRICTLY 0 heap allocations!).
	{
		AutonomousDirectorAndMultiCamEditorialConfig disabledCfg = baseCfg;
		disabledCfg.enabled = false;
		const std::array<ActorStagePose, 1> dummyActors = { {
			makeActor( 1u, simd_make_float3( 0.0f, 3.0f, 0.0f ), simd_make_float3( 0.0f, -1.0f, 0.0f ), 1.0f ),
		} };
		ScopedZeroAllocProbe z( "Suite0_DisabledZeroCostPath" );
		AutonomousDirectorAndMultiCamEditorialEngine eng{};
		eng.initialize( disabledCfg );
		need( !eng.isEnabled(), "Disabled engine must report !isEnabled()" );
		AutonomousDirectorFrameInput fi{};
		fi.actors = dummyActors;
		const AutonomousDirectorFrameOutput fo = eng.stepFrame( fi );
		need( !fo.active, "Disabled engine stepFrame must return active=false" );
		need( !eng.switcher().requestCut( 0u, kCutHard ), "Disabled switcher must reject cuts cleanly" );
		need( !eng.scoutingViewfinder().selectLensKitIndex( 0u ),
			  "Disabled viewfinder must reject lens swap cleanly" );
		z.verifyZero();
	}

	std::printf( "[PASS] Suite 0: Config load, upward overrides, 8 negative controls & 0-alloc disabled path\n" );
	return baseCfg;
}

// ============================================================================
// Suite 1: 180-deg Line of Action, 30-deg Jump-Cut Guard, Eyeline Matching,
//          Multi-Subject Ensemble Framing & Anti-Joint-Crop Proof
// ============================================================================
void testSuite1FilmGrammarAndEnsemble( const AutonomousDirectorAndMultiCamEditorialConfig& cfg ) {
	FilmGrammarAndEnsembleDpSolver solver{};
	solver.configure( cfg );

	const ActorStagePose actorA =
		makeActor( 1u, simd_make_float3( -1.5f, 0.0f, 0.0f ), simd_make_float3( 1.0f, 0.0f, 0.0f ), 1.0f );
	const ActorStagePose actorB =
		makeActor( 2u, simd_make_float3( +1.5f, 0.0f, 0.0f ), simd_make_float3( -1.0f, 0.0f, 0.0f ), 0.0f );
	const std::array<ActorStagePose, 2> pairActors = { { actorA, actorB } };

	// Establishing / Shot A on y < 0 half-space looking at Speaker A.
	const CinemaCameraPose shotA = CinemaCameraPose::lookAt(
		simd_make_float3( +1.0f, -2.0f, 1.60f ), actorA.eyePos, 50.0f, 36.0f, 2.39f );
	solver.establishLineOfAction( shotA, actorA, actorB );
	need( solver.isAxisLocked(), "Axis lock must be active after establishLineOfAction" );

	// Verify Speaker A looks screen-right in Shot A.
	const float dotLookARight = simd_dot( actorA.lookDir, shotA.right() );
	need( dotLookARight > 0.30f, "Speaker A must look screen-right in Shot A" );

	// 1A. Legal reverse shot synthesized on SAME half-space -> Speaker B looks screen-left!
	const CinemaCameraPose legalRevB = solver.solveLegalReverseShot( shotA, actorA, actorB );
	const float dotLookBRight = simd_dot( actorB.lookDir, legalRevB.right() );
	need( dotLookBRight < -0.30f, "Legal reverse shot must make Speaker B look screen-left!" );

	CutBridgeContext revCtx{};
	revCtx.samePrimarySubject = false;
	const FilmGrammarAudit legalAudit =
		solver.auditCut( shotA, legalRevB, actorA, actorB, pairActors, revCtx );
	need( !legalAudit.violates180Line, "Legal reverse shot must NOT violate 180-deg line" );
	need( legalAudit.axisBridgeValid, "Legal reverse shot must have axisBridgeValid=true" );
	need( legalAudit.eyelineOpposedMatch, "Legal reverse shot must oppose screen direction" );
	need( legalAudit.eyelineMismatchDeg < 1.0f, "Legal reverse shot eyeline mismatch should be near 0 deg" );
	need( legalAudit.grammarScore01 >= 0.85f, "Legal reverse shot grammarScore01 should be high" );

	// 1B. Illegal 180-deg line-crossing shot on opposite y > 0 half-space -> both look screen-right!
	const CinemaCameraPose crossedRevB = CinemaCameraPose::lookAt(
		simd_make_float3( -1.0f, +2.0f, 1.60f ), actorB.eyePos, 50.0f, 36.0f, 2.39f );
	const float dotCrossedBRight = simd_dot( actorB.lookDir, crossedRevB.right() );
	need( dotCrossedBRight > 0.30f, "Crossed reverse shot mistakenly makes Speaker B also look screen-right" );

	const FilmGrammarAudit crossedAudit =
		solver.auditCut( shotA, crossedRevB, actorA, actorB, pairActors, revCtx );
	need( crossedAudit.violates180Line, "Crossed reverse shot MUST trigger violates180Line" );
	need( !crossedAudit.axisBridgeValid, "Unbridged crossing hard cut must have axisBridgeValid=false" );
	need( !crossedAudit.eyelineOpposedMatch, "Crossed reverse shot must fail eyelineOpposedMatch" );
	need( crossedAudit.eyelineMismatchDeg > 40.0f, "Crossed reverse shot must report large eyeline mismatch" );
	need( crossedAudit.grammarScore01 < legalAudit.grammarScore01 - 0.50f,
		  "Crossed shot score must be strictly worse than legal reverse shot" );

	// 1C. Legal axis-crossing via neutral overhead cutaway bridge!
	const CinemaCameraPose overheadCutaway = CinemaCameraPose::lookAt(
		simd_make_float3( 0.0f, 0.0f, 6.5f ), simd_make_float3( 0.0f, 0.0f, 1.6f ), 35.0f, 36.0f, 2.39f );
	const FilmGrammarAudit toNeutralAudit =
		solver.auditCut( shotA, overheadCutaway, actorA, actorB, pairActors, revCtx );
	need( toNeutralAudit.axisBridgeValid && !toNeutralAudit.violates180Line,
		  "Neutral overhead cutaway must be accepted as a valid axis bridge" );
	solver.commitAcceptedShot( overheadCutaway, actorA, actorB, true );
	const FilmGrammarAudit afterNeutralAudit =
		solver.auditCut( overheadCutaway, crossedRevB, actorA, actorB, pairActors, revCtx );
	need( afterNeutralAudit.axisBridgeValid && !afterNeutralAudit.violates180Line,
		  "Re-establishing opposite half-space after neutral bridge must be legal" );
	solver.establishLineOfAction( shotA, actorA, actorB );

	// 1D. 30-degree minimum angle / 20% focal-size jump-cut guard
	const CinemaCameraPose baseSolo = CinemaCameraPose::lookAt(
		simd_make_float3( -1.5f, -3.5f, 1.60f ), actorA.eyePos, 50.0f, 36.0f, 2.39f );
	// Bad jump cut: 10 deg orbit and 52 mm (+4% size change)
	const float tenDeg = 10.0f * kCinemaDegToRad;
	const CinemaCameraPose badJumpShot = CinemaCameraPose::lookAt(
		simd_make_float3( -1.5f + 3.5f * std::sin( tenDeg ), -3.5f * std::cos( tenDeg ), 1.60f ),
		actorA.eyePos, 52.0f, 36.0f, 2.39f );
	CutBridgeContext sameCtx{};
	sameCtx.samePrimarySubject = true;
	const FilmGrammarAudit jumpAudit =
		solver.auditCut( baseSolo, badJumpShot, actorA, actorB, pairActors, sameCtx );
	need( jumpAudit.violates30DegJumpCut, "10-deg / 4% focal change on same subject MUST trigger 30-deg jump cut" );

	// Legal cut via >= 30 deg orbit (42 deg, same 50 mm)
	const float fortyTwoDeg = 42.0f * kCinemaDegToRad;
	const CinemaCameraPose legalAngleShot = CinemaCameraPose::lookAt(
		simd_make_float3( -1.5f + 3.5f * std::sin( fortyTwoDeg ), -3.5f * std::cos( fortyTwoDeg ), 1.60f ),
		actorA.eyePos, 50.0f, 36.0f, 2.39f );
	const FilmGrammarAudit angleOkAudit =
		solver.auditCut( baseSolo, legalAngleShot, actorA, actorB, pairActors, sameCtx );
	need( !angleOkAudit.violates30DegJumpCut && angleOkAudit.cameraAngleDeltaDeg >= 30.0f,
		  "42-deg orbit cut must pass 30-deg jump-cut rule" );

	// Legal cut via >= 20% focal punch-in (8 deg orbit, 68 mm = +36% magnification)
	const CinemaCameraPose legalPunchShot = CinemaCameraPose::lookAt(
		simd_make_float3( -1.5f + 3.5f * std::sin( tenDeg * 0.8f ), -3.5f * std::cos( tenDeg * 0.8f ), 1.60f ),
		actorA.eyePos, 68.0f, 36.0f, 2.39f );
	const FilmGrammarAudit punchOkAudit =
		solver.auditCut( baseSolo, legalPunchShot, actorA, actorB, pairActors, sameCtx );
	need( !punchOkAudit.violates30DegJumpCut && punchOkAudit.focalSizeDeltaFrac >= 0.20f,
		  "36% focal punch-in must pass jump-cut rule even under 30 deg" );

	// 1E. Multi-Subject Ensemble Framing (4 moving actors) + Anti-Joint-Crop Proof
	const std::array<ActorStagePose, 4> ensemble = { {
		makeActor( 10u, simd_make_float3( -2.1f, 0.2f, 0.0f ), simd_make_float3( 0.9f, -0.4f, 0.0f ), 0.9f ),
		makeActor( 11u, simd_make_float3( -0.7f, -0.3f, 0.0f ), simd_make_float3( 0.7f, -0.7f, 0.0f ), 0.2f ),
		makeActor( 12u, simd_make_float3( +0.8f, 0.4f, 0.0f ), simd_make_float3( -0.6f, -0.8f, 0.0f ), 0.1f ),
		makeActor( 13u, simd_make_float3( +2.2f, -0.1f, 0.0f ), simd_make_float3( -0.9f, -0.4f, 0.0f ), 0.4f ),
	} };
	const EnsembleFramingResult ensRes = solver.solveEnsembleFraming(
		ensemble, simd_make_float3( 0.0f, -1.0f, 0.0f ), 2.39f, kShotScaleAutoEnsemble );
	need( ensRes.valid, "Ensemble framing solve must succeed" );
	need( ensRes.framedActorCount == 4u, "All 4 ensemble actors must be cleanly framed" );
	need( ensRes.audit.badJointCropMask == 0u, "Ensemble solver must clear all forbidden joint-crop bands" );
	need( ensRes.audit.silhouetteMergerCount == 0u, "Ensemble solver must avoid silhouette mergers" );
	need( ensRes.achievedHeadroomNdc >= 0.04f && ensRes.achievedHeadroomNdc <= 0.35f,
		  "Ensemble headroom must stay within cinematic bounds" );

	// Direct anti-joint-crop proof: intentionally slice right across knee (z=0.50m) and wrist/hip (z=0.90m)!
	const std::array<ActorStagePose, 1> soloActor = { {
		makeActor( 20u, simd_make_float3( 0.0f, 0.0f, 0.0f ), simd_make_float3( 0.4f, -0.9f, 0.0f ), 1.0f ),
	} };
	// Exact knee slice at ndcY = -1.0: cam at (0, -3, 1.25), halfH = 0.75m -> focal = 3*36/(2*2.39*0.75) = 30.1255mm
	const CinemaCameraPose badKneeCrop = CinemaCameraPose::lookAt(
		simd_make_float3( 0.0f, -3.0f, 1.25f ), simd_make_float3( 0.0f, 0.0f, 1.25f ), 30.1255f, 36.0f, 2.39f );
	const FilmGrammarAudit badKneeAudit = solver.auditComposition( badKneeCrop, soloActor );
	need( ( badKneeAudit.badJointCropMask & kJointCropMaskKnee ) != 0u,
		  "Intentional knee-level frame edge MUST flag kJointCropMaskKnee" );
	FilmGrammarAudit nudgedKneeAudit{};
	const CinemaCameraPose nudgedKneePose =
		solver.nudgePoseOffForbiddenJointCrops( badKneeCrop, soloActor, &nudgedKneeAudit );
	need( nudgedKneeAudit.badJointCropMask == 0u,
		  "nudgePoseOffForbiddenJointCrops must eliminate knee joint slice" );
	simd_float2 hNdc{};
	float hDepth = 0.0f;
	need( nudgedKneePose.projectWorldToNdc( simd_make_float3( 0.0f, 0.0f, soloActor[0].headTopZ ), hNdc, hDepth ) &&
			  hNdc.y <= 0.98f,
		  "Nudged pose must keep actor head cleanly inside frame" );

	// Exact wrist/hip slice at ndcY = -1.0: cam at (0, -3, 1.40), halfH = 0.50m -> focal = 45.1883mm
	const CinemaCameraPose badWristCrop = CinemaCameraPose::lookAt(
		simd_make_float3( 0.0f, -3.0f, 1.40f ), simd_make_float3( 0.0f, 0.0f, 1.40f ), 45.1883f, 36.0f, 2.39f );
	const FilmGrammarAudit badWristAudit = solver.auditComposition( badWristCrop, soloActor );
	need( ( badWristAudit.badJointCropMask & kJointCropMaskWristHip ) != 0u,
		  "Intentional wrist/hip frame edge MUST flag kJointCropMaskWristHip" );
	FilmGrammarAudit nudgedWristAudit{};
	(void)solver.nudgePoseOffForbiddenJointCrops( badWristCrop, soloActor, &nudgedWristAudit );
	need( nudgedWristAudit.badJointCropMask == 0u,
		  "nudgePoseOffForbiddenJointCrops must eliminate wrist/hip joint slice" );

	std::printf( "[PASS] Suite 1: 180-deg line, neutral bridge, 30-deg guard, eyeline match, ensemble & anti-joint-crop\n" );
}

// ============================================================================
// Suite 2: Virtual 1st AC Focus Puller & Physical 7-Rig Operator Ergonomics
// ============================================================================
void testSuite2FocusPullerAndOperatorPhysics( const AutonomousDirectorAndMultiCamEditorialConfig& cfg ) {
	VirtualFirstAcAndOperatorPhysics ac{};
	ac.configure( cfg );

	const CinemaCameraPose cam = CinemaCameraPose::lookAt(
		simd_make_float3( 0.0f, 0.0f, 1.60f ), simd_make_float3( 0.0f, 10.0f, 1.60f ), 50.0f, 36.0f, 2.39f );

	// 2A. Torque/velocity-limited focus pull with anticipation lead on receding subject
	ac.resetFocus( 2.0f, 1u );
	const float dt = 1.0f / 60.0f;
	const float effMaxAccel = ac.effectiveMaxMotorAccelMps2();
	float actorY = 5.5f;
	const float actorSpeedY = 1.8f; // Moving away from camera
	float maxObsVel = 0.0f;
	float maxObsAccel = 0.0f;
	FocusPullerState st{};

	for ( int f = 0; f < 120; ++f ) {
		actorY += actorSpeedY * dt;
		const std::array<ActorStagePose, 1> movingActors = { {
			makeActor( 1u, simd_make_float3( 0.0f, actorY, 0.0f ), simd_make_float3( 0.0f, -1.0f, 0.0f ), 1.0f,
					   0.0f, simd_make_float3( 0.0f, actorSpeedY, 0.0f ) ),
		} };
		st = ac.stepFocusPuller( cam, movingActors, dt );
		maxObsVel = std::max( maxObsVel, std::fabs( st.motorVelocityMps ) );
		maxObsAccel = std::max( maxObsAccel, std::fabs( st.motorAccelMps2 ) );
		need( std::fabs( st.motorVelocityMps ) <= cfg.focusPuller.maxMotorVelocityMps + 1e-3f,
			  "Focus motor exceeded max_motor_velocity_mps" );
		need( std::fabs( st.motorAccelMps2 ) <= effMaxAccel + 1e-3f,
			  "Focus motor exceeded torque/accel limit" );
	}
	need( maxObsVel > 1.5f, "Focus motor must actively slew during pull" );
	need( maxObsAccel > 2.0f, "Focus motor must accelerate cleanly" );
	const float expectedAnticipatedY = actorY + actorSpeedY * cfg.focusPuller.defaultAnticipationLeadSec;
	need( std::fabs( st.currentFocusM - expectedAnticipatedY ) < 0.20f,
		  "Focus puller must converge closely to anticipated receding depth" );
	need( st.currentFocusM > actorY + 0.05f,
		  "Anticipation lead must place focus slightly ahead of instantaneous receding depth" );

	// Verify torque-limit scaling physics: lower maxMotorTorqueNm reduces effective accel ceiling!
	{
		AutonomousDirectorAndMultiCamEditorialConfig lowTorqueCfg = cfg;
		lowTorqueCfg.focusPuller.maxMotorTorqueNm = 0.25f;
		VirtualFirstAcAndOperatorPhysics slowAc{};
		slowAc.configure( lowTorqueCfg );
		need( slowAc.effectiveMaxMotorAccelMps2() < ac.effectiveMaxMotorAccelMps2() * 0.35f,
			  "Lower lens motor torque must physically lower max acceleration" );
		slowAc.resetFocus( 2.0f, 1u );
		const std::array<ActorStagePose, 1> farActor = { {
			makeActor( 1u, simd_make_float3( 0.0f, 12.0f, 0.0f ), simd_make_float3( 0.0f, -1.0f, 0.0f ), 1.0f ),
		} };
		for ( int f = 0; f < 30; ++f ) {
			const FocusPullerState lowSt = slowAc.stepFocusPuller( cam, farActor, dt );
			need( std::fabs( lowSt.motorAccelMps2 ) <= slowAc.effectiveMaxMotorAccelMps2() + 1e-3f,
				  "Low-torque focus motor must strictly obey reduced torque-limited acceleration" );
		}
	}

	// 2B. Dialogue turn-taking & threat spike S-curve rack-focus beats
	ac.resetFocus( 2.5f, 1u );
	std::array<ActorStagePose, 3> sceneCast = { {
		makeActor( 1u, simd_make_float3( -0.3f, 2.5f, 0.0f ), simd_make_float3( 0.0f, 1.0f, 0.0f ), 0.9f, 0.0f ),
		makeActor( 2u, simd_make_float3( +0.4f, 8.5f, 0.0f ), simd_make_float3( 0.0f, -1.0f, 0.0f ), 0.0f, 0.0f ),
		makeActor( 3u, simd_make_float3( 0.0f, 4.2f, 0.0f ), simd_make_float3( 0.0f, -1.0f, 0.0f ), 0.0f, 0.0f ),
	} };
	for ( int f = 0; f < 20; ++f ) {
		st = ac.stepFocusPuller( cam, sceneCast, dt );
	}
	need( nearD( st.currentFocusM, 2.5, 0.05 ), "Initial focus should hold on Speaker 1 (2.5m)" );

	// Dialogue turn-taking: Speaker 2 starts speaking at 8.5m!
	sceneCast[0].speakingWeight01 = 0.0f;
	sceneCast[1].speakingWeight01 = 0.92f;
	st = ac.stepFocusPuller( cam, sceneCast, dt );
	need( st.rackBeatActive, "Dialogue turn-taking must auto-trigger an S-curve rack-focus beat" );

	float prevRackProg = st.rackProgress01;
	for ( int f = 0; f < 100; ++f ) {
		st = ac.stepFocusPuller( cam, sceneCast, dt );
		need( st.rackProgress01 >= prevRackProg - 1e-5f, "Rack-focus S-curve progress must be monotonic" );
		prevRackProg = st.rackProgress01;
	}
	need( !st.rackBeatActive && std::fabs( st.currentFocusM - 8.5f ) < 0.08f,
		  "Dialogue rack-focus beat must complete cleanly on Speaker 2 (8.5m)" );

	// Threat spike on Actor 3 at 4.2m overrides dialogue immediately!
	sceneCast[2].threatWeight01 = 0.95f;
	st = ac.stepFocusPuller( cam, sceneCast, dt );
	need( st.rackBeatActive && st.trackedActorId == 3u,
		  "Threat spike must immediately trigger rack-focus beat onto Threat Actor 3" );
	for ( int f = 0; f < 90; ++f ) {
		st = ac.stepFocusPuller( cam, sceneCast, dt );
	}
	need( std::fabs( st.currentFocusM - 4.2f ) < 0.08f, "Threat rack-focus must lock onto 4.2m" );

	// 2C. Operator Rig Ergonomics Physics: Steadicam strictly damps handheld footstep shock!
	VirtualFirstAcAndOperatorPhysics handheldSim{};
	VirtualFirstAcAndOperatorPhysics steadicamSim{};
	VirtualFirstAcAndOperatorPhysics tripodSim{};
	VirtualFirstAcAndOperatorPhysics gimbalSim{};
	VirtualFirstAcAndOperatorPhysics dollySim{};
	VirtualFirstAcAndOperatorPhysics craneSim{};
	VirtualFirstAcAndOperatorPhysics russianSim{};
	handheldSim.configure( cfg );
	steadicamSim.configure( cfg );
	tripodSim.configure( cfg );
	gimbalSim.configure( cfg );
	dollySim.configure( cfg );
	craneSim.configure( cfg );
	russianSim.configure( cfg );

	const CinemaCameraPose basePose = CinemaCameraPose::lookAt(
		simd_make_float3( 0.0f, -4.0f, 1.60f ), simd_make_float3( 0.0f, 0.0f, 1.55f ), 35.0f, 36.0f, 2.39f );
	handheldSim.resetOperatorRig( basePose );
	steadicamSim.resetOperatorRig( basePose );
	tripodSim.resetOperatorRig( basePose );
	gimbalSim.resetOperatorRig( basePose );
	dollySim.resetOperatorRig( basePose );
	craneSim.resetOperatorRig( basePose );
	russianSim.resetOperatorRig( basePose );

	float handheldPeakZ = 0.0f, steadicamPeakZ = 0.0f;
	double handheldSqZ = 0.0, steadicamSqZ = 0.0;
	double handheldSqRoll = 0.0, steadicamSqRoll = 0.0, gimbalSqRoll = 0.0;
	float tripodMaxOff = 0.0f;

	for ( int f = 0; f < 180; ++f ) {
		OperatorRigInput rigIn{};
		rigIn.operatorSpeedMps = 1.6f;
		rigIn.footstepImpulse = ( ( f % 30 ) == 5 ) ? 0.90f : 0.0f; // Periodic walking footsteps at 2 Hz
		rigIn.breathStress01 = 0.35f;

		OperatorRigTelemetry hhTel{}, stTel{}, trTel{}, gmTel{};
		(void)handheldSim.stepOperatorRig( kRigHandheldShoulder, basePose, rigIn, dt, &hhTel );
		(void)steadicamSim.stepOperatorRig( kRigSteadicamIsoElastic, basePose, rigIn, dt, &stTel );
		(void)tripodSim.stepOperatorRig( kRigLockedTripod, basePose, rigIn, dt, &trTel );
		(void)gimbalSim.stepOperatorRig( kRigThreeAxisGimbal, basePose, rigIn, dt, &gmTel );

		handheldPeakZ = std::max( handheldPeakZ, std::fabs( hhTel.verticalDisplacementM ) );
		steadicamPeakZ = std::max( steadicamPeakZ, std::fabs( stTel.verticalDisplacementM ) );
		handheldSqZ += static_cast<double>( hhTel.verticalDisplacementM ) * hhTel.verticalDisplacementM;
		steadicamSqZ += static_cast<double>( stTel.verticalDisplacementM ) * stTel.verticalDisplacementM;
		handheldSqRoll += static_cast<double>( hhTel.rollOffsetRad ) * hhTel.rollOffsetRad;
		steadicamSqRoll += static_cast<double>( stTel.rollOffsetRad ) * stTel.rollOffsetRad;
		gimbalSqRoll += static_cast<double>( gmTel.rollOffsetRad ) * gmTel.rollOffsetRad;
		tripodMaxOff = std::max( tripodMaxOff, simd_length( trTel.positionalOffsetM ) );
	}
	const double handheldRmsZ = std::sqrt( handheldSqZ / 180.0 );
	const double steadicamRmsZ = std::sqrt( steadicamSqZ / 180.0 );
	const double handheldRmsRoll = std::sqrt( handheldSqRoll / 180.0 );
	const double steadicamRmsRoll = std::sqrt( steadicamSqRoll / 180.0 );
	const double gimbalRmsRoll = std::sqrt( gimbalSqRoll / 180.0 );

	need( tripodMaxOff == 0.0f, "Locked tripod must have zero displacement under footstep shock" );
	need( handheldPeakZ > 0.02f, "Handheld shoulder rig must physically exhibit footstep/breathing bounce" );
	need( steadicamPeakZ < handheldPeakZ * 0.30f,
		  "Steadicam iso-elastic arm must strictly damp peak footstep displacement vs handheld" );
	need( steadicamRmsZ < handheldRmsZ * 0.30f,
		  "Steadicam must strictly reduce RMS vertical shock vs handheld" );
	need( steadicamRmsRoll < handheldRmsRoll * 0.30f,
		  "Steadicam must strictly reduce RMS roll jitter vs handheld" );
	need( gimbalRmsRoll < handheldRmsRoll * 0.30f,
		  "3-Axis Gimbal must strictly stabilize roll vs handheld" );

	// Exercise Dolly, Technocrane Boom inertia, and Russian Arm pursuit suspension!
	CinemaCameraPose movedPose = basePose;
	movedPose.positionM.x += 2.5f;
	OperatorRigTelemetry dlTel{}, crTel0{}, crTelEnd{}, raTel{};
	OperatorRigInput fastIn{};
	fastIn.operatorSpeedMps = 4.0f;
	fastIn.groundRoughness01 = 0.6f;
	fastIn.carrierAccelMps2 = simd_make_float3( 9.0f, 0.0f, 0.0f );

	(void)dollySim.stepOperatorRig( kRigDollyOnRails, movedPose, fastIn, dt, &dlTel );
	need( std::fabs( dlTel.verticalDisplacementM ) < 0.005f, "Dolly on rails must remain ultra-flat" );

	(void)craneSim.stepOperatorRig( kRigTechnocrane, movedPose, fastIn, dt, &crTel0 );
	need( simd_length( crTel0.positionalOffsetM ) > 1.5f,
		  "Technocrane boom must show physical mass inertia lag on sudden step target" );
	for ( int f = 0; f < 240; ++f ) {
		(void)craneSim.stepOperatorRig( kRigTechnocrane, movedPose, fastIn, dt, &crTelEnd );
	}
	need( simd_length( crTelEnd.positionalOffsetM ) < 0.05f,
		  "Technocrane boom must smoothly settle onto desired pose" );

	for ( int f = 0; f < 60; ++f ) {
		(void)russianSim.stepOperatorRig( kRigRussianArmVehicle, basePose, fastIn, dt, &raTel );
	}
	need( simd_length( raTel.positionalOffsetM ) > 0.05f &&
			  simd_length( raTel.positionalOffsetM ) <= cfg.operatorRig.russianArmMaxAccelLagM + 0.10f,
		  "Russian Arm pursuit vehicle must exhibit bounded inertial accel lag & suspension travel" );

	std::printf( "[PASS] Suite 2: Virtual 1st AC focus pull/rack beats & 7-rig operator physics (Steadicam %.1fx quieter)\n",
				 handheldRmsZ / std::max( steadicamRmsZ, 1e-6 ) );
}

// ============================================================================
// Suite 3: Live Multi-Cam Production Switcher
//   (J-Cut, L-Cut, Match-on-Action, Whip-Pan Oner, Foreground-Wipe Oner,
//    AI Grammar Director & Zero-Pop C2 Gameplay <-> Cinematic Handoff)
// ============================================================================
void testSuite3LiveMultiCamSwitcher( const AutonomousDirectorAndMultiCamEditorialConfig& cfg ) {
	FilmGrammarAndEnsembleDpSolver grammar{};
	grammar.configure( cfg );

	LiveMultiCamProductionSwitcher sw{};
	sw.initialize( cfg );

	const ActorStagePose actorA =
		makeActor( 1u, simd_make_float3( -1.5f, 0.0f, 0.0f ), simd_make_float3( 1.0f, 0.0f, 0.0f ), 1.0f );
	const ActorStagePose actorB =
		makeActor( 2u, simd_make_float3( +1.5f, 0.0f, 0.0f ), simd_make_float3( -1.0f, 0.0f, 0.0f ), 0.0f );
	const std::array<ActorStagePose, 2> cast = { { actorA, actorB } };

	const CinemaCameraPose poseCamA = CinemaCameraPose::lookAt(
		simd_make_float3( +1.0f, -2.0f, 1.60f ), actorA.eyePos, 50.0f, 36.0f, 2.39f );
	grammar.establishLineOfAction( poseCamA, actorA, actorB );
	const CinemaCameraPose poseCamB = grammar.solveLegalReverseShot( poseCamA, actorA, actorB );
	const CinemaCameraPose poseCamC = CinemaCameraPose::lookAt(
		simd_make_float3( 0.0f, -4.5f, 1.65f ), simd_make_float3( 0.0f, 0.0f, 1.55f ), 35.0f, 36.0f, 2.39f );
	const CinemaCameraPose poseCamDIllegal = CinemaCameraPose::lookAt(
		simd_make_float3( -1.0f, +2.0f, 1.60f ), actorB.eyePos, 50.0f, 36.0f, 2.39f );

	need( sw.registerOrUpdateRig( 0u, "CAM_A_OTS", poseCamA, kRigSteadicamIsoElastic, 1u ),
		  "Failed registering CAM_A" );
	need( sw.registerOrUpdateRig( 1u, "CAM_B_REV", poseCamB, kRigSteadicamIsoElastic, 2u ),
		  "Failed registering CAM_B" );
	need( sw.registerOrUpdateRig( 2u, "CAM_C_WIDE", poseCamC, kRigDollyOnRails, 0u ),
		  "Failed registering CAM_C" );
	need( sw.registerOrUpdateRig( 3u, "CAM_D_CROSS180", poseCamDIllegal, kRigHandheldShoulder, 2u ),
		  "Failed registering CAM_D" );
	sw.setInitialActiveRig( 0u );

	const float dt = 1.0f / 60.0f;

	// 3A. J-Cut Audio Lead: Audio MUST switch to CAM_B strictly BEFORE Video!
	need( sw.requestCut( 1u, kCutJCutAudioLead ), "J-cut request failed" );
	double jAudioCutSec = -1.0;
	double jVideoCutSec = -1.0;
	bool observedSplitLeadWindow = false;
	for ( int f = 0; f < 45; ++f ) {
		SwitcherStepInput in{};
		in.dtSec = dt;
		const SwitcherFrameOutput o = sw.step( in );
		if ( o.audioCutTriggeredThisFrame ) {
			jAudioCutSec = sw.clockSec();
		}
		if ( o.videoCutTriggeredThisFrame ) {
			jVideoCutSec = sw.clockSec();
		}
		if ( o.activeAudioRigId == 1u && o.activeVideoRigId == 0u ) {
			observedSplitLeadWindow = true;
		}
	}
	need( jAudioCutSec > 0.0 && jVideoCutSec > 0.0, "J-cut must trigger both audio and video cuts" );
	need( observedSplitLeadWindow, "J-cut must have active audio on incoming rig before video cuts" );
	need( jAudioCutSec < jVideoCutSec, "J-cut audio MUST precede video cut" );
	need( nearD( jVideoCutSec - jAudioCutSec, cfg.switcher.defaultJCutLeadSec, dt * 2.0 ),
		  "J-cut audio lead interval must match config default_j_cut_lead_sec" );

	// 3B. L-Cut Audio Trail: Video MUST switch to CAM_C strictly BEFORE Audio!
	need( sw.requestCut( 2u, kCutLCutAudioTrail ), "L-cut request failed" );
	double lVideoCutSec = -1.0;
	double lAudioCutSec = -1.0;
	bool observedSplitTrailWindow = false;
	for ( int f = 0; f < 55; ++f ) {
		SwitcherStepInput in{};
		in.dtSec = dt;
		const SwitcherFrameOutput o = sw.step( in );
		if ( o.videoCutTriggeredThisFrame ) {
			lVideoCutSec = sw.clockSec();
		}
		if ( o.audioCutTriggeredThisFrame ) {
			lAudioCutSec = sw.clockSec();
		}
		if ( o.activeVideoRigId == 2u && o.activeAudioRigId == 1u ) {
			observedSplitTrailWindow = true;
		}
	}
	need( lVideoCutSec > 0.0 && lAudioCutSec > 0.0, "L-cut must trigger both video and audio cuts" );
	need( observedSplitTrailWindow, "L-cut must trail outgoing audio after video cuts" );
	need( lVideoCutSec < lAudioCutSec, "L-cut video MUST precede audio trail switch" );
	need( nearD( lAudioCutSec - lVideoCutSec, cfg.switcher.defaultLCutTrailSec, dt * 2.0 ),
		  "L-cut audio trail interval must match config default_l_cut_trail_sec" );

	// 3C. Match-on-Action: Fires STRICTLY at peak swing velocity!
	need( sw.requestCut( 0u, kCutMatchOnAction ), "Match-on-Action arm failed" );
	int firedFrame = -1;
	for ( int f = 0; f < 45; ++f ) {
		const float df = static_cast<float>( f - 20 );
		const float swingVel = 9.6f * std::exp( -( df * df ) / 22.0f ); // Smooth peak at frame 20
		SwitcherStepInput in{};
		in.dtSec = dt;
		in.actionVelocityMps = swingVel;
		const SwitcherFrameOutput o = sw.step( in );
		if ( o.videoCutTriggeredThisFrame ) {
			need( firedFrame < 0, "Match-on-Action must fire strictly once" );
			need( o.activeCutKind == kCutMatchOnAction && o.activeVideoRigId == 0u,
				  "Match-on-Action must report kCutMatchOnAction and target rig 0" );
			firedFrame = f;
		}
	}
	need( firedFrame >= 21 && firedFrame <= 23,
		  "Match-on-Action must ignore slow windup and fire strictly at peak swing velocity (frame 21..23)" );

	// 3D. Whip-Pan Hidden-Cut "Oner": Continuous angular velocity across hidden midpoint splice!
	const CinemaCameraPose whipPoseA = CinemaCameraPose::lookAt(
		simd_make_float3( 0.0f, -3.0f, 1.60f ), simd_make_float3( 0.0f, 1.0f, 1.60f ), 35.0f, 36.0f, 2.39f );
	const float whipYawRad = 115.0f * kCinemaDegToRad; // > 65 deg -> high-speed continuous single arc
	const CinemaCameraPose whipPoseB = CinemaCameraPose::lookAt(
		simd_make_float3( 0.5f, -2.8f, 1.60f ),
		simd_make_float3( 0.5f + 4.0f * std::sin( whipYawRad ), -2.8f + 4.0f * std::cos( whipYawRad ), 1.60f ),
		40.0f, 36.0f, 2.39f );
	need( sw.updateRigPose( 0u, whipPoseA ), "Failed updating CAM_A for whip-pan" );
	need( sw.updateRigPose( 1u, whipPoseB ), "Failed updating CAM_B for whip-pan" );
	sw.setInitialActiveRig( 0u );
	need( sw.requestCut( 1u, kCutWhipPanOner ), "Whip-pan Oner request failed" );

	const float dtWhip = 1.0f / 120.0f;
	std::vector<SwitcherFrameOutput> whipFrames;
	int spliceIdx = -1;
	for ( int f = 0; f < 40; ++f ) {
		SwitcherStepInput in{};
		in.dtSec = dtWhip;
		const SwitcherFrameOutput o = sw.step( in );
		if ( o.hiddenSpliceOccurred ) {
			spliceIdx = f;
		}
		whipFrames.push_back( o );
	}
	need( spliceIdx > 2 && spliceIdx + 2 < static_cast<int>( whipFrames.size() ),
		  "Whip-Pan Oner must splice near midpoint" );
	need( whipFrames[static_cast<size_t>( spliceIdx )].motionBlurMask01 > 0.94f,
		  "Whip-Pan motion blur mask must peak near 1.0 at hidden splice" );

	const float wBefore = simd_length( whipFrames[static_cast<size_t>( spliceIdx - 1 )].outputAngularVelRadps );
	const float wAt = simd_length( whipFrames[static_cast<size_t>( spliceIdx )].outputAngularVelRadps );
	const float wAfter = simd_length( whipFrames[static_cast<size_t>( spliceIdx + 1 )].outputAngularVelRadps );
	need( wAt >= cfg.switcher.whipPanMinAngVelRadps,
		  "Whip-Pan angular velocity at splice must reach configured whip_pan_min_ang_vel_radps" );
	need( std::fabs( wAt - wBefore ) < 1.0f && std::fabs( wAfter - wAt ) < 1.0f,
		  "Whip-Pan analytic angular velocity must remain continuous across hidden splice" );

	// Also verify finite-difference quaternion angular velocity continuity across splice!
	const float fdBefore =
		simd_length( engine::cinematics::cinema_frontier::detail::rotationVectorBetween(
			whipFrames[static_cast<size_t>( spliceIdx - 2 )].outputPose.rotation,
			whipFrames[static_cast<size_t>( spliceIdx - 1 )].outputPose.rotation ) ) /
		dtWhip;
	const float fdAcross =
		simd_length( engine::cinematics::cinema_frontier::detail::rotationVectorBetween(
			whipFrames[static_cast<size_t>( spliceIdx - 1 )].outputPose.rotation,
			whipFrames[static_cast<size_t>( spliceIdx )].outputPose.rotation ) ) /
		dtWhip;
	const float fdAfter =
		simd_length( engine::cinematics::cinema_frontier::detail::rotationVectorBetween(
			whipFrames[static_cast<size_t>( spliceIdx )].outputPose.rotation,
			whipFrames[static_cast<size_t>( spliceIdx + 1 )].outputPose.rotation ) ) /
		dtWhip;
	need( std::fabs( fdAcross - fdBefore ) < 1.0f && std::fabs( fdAfter - fdAcross ) < 1.0f,
		  "Whip-Pan finite-difference angular velocity must be continuous across splice!" );

	// 3E. Foreground-Wipe Oner & AI Grammar Director
	need( sw.requestCut( 2u, kCutForegroundWipeOner ), "Foreground-Wipe Oner failed" );
	bool wipeSpliced = false;
	for ( int f = 0; f < 30; ++f ) {
		SwitcherStepInput in{};
		in.dtSec = dt;
		const SwitcherFrameOutput o = sw.step( in );
		if ( o.hiddenSpliceOccurred ) {
			need( o.foregroundWipeProgress01 >= 0.5f && o.activeVideoRigId == 2u,
				  "Foreground-Wipe must splice at >= 50% occluder wipe" );
			wipeSpliced = true;
		}
	}
	need( wipeSpliced, "Foreground-Wipe Oner must complete splice" );

	// Restore canonical dialogue rigs & verify AI Grammar Director selects legal CAM_B (1) and rejects crossed CAM_D (3)!
	need( sw.updateRigPose( 0u, poseCamA ), "Restore CAM_A failed" );
	need( sw.updateRigPose( 1u, poseCamB ), "Restore CAM_B failed" );
	sw.setInitialActiveRig( 0u );
	sw.setControlMode( kSwitcherAiGrammarDirector );

	std::array<ActorStagePose, 2> turnCast = cast;
	turnCast[0].speakingWeight01 = 0.0f;
	turnCast[1].speakingWeight01 = 1.0f;
	bool aiCutOccurred = false;
	for ( int f = 0; f < 75; ++f ) {
		SwitcherStepInput in{};
		in.dtSec = dt;
		const SwitcherFrameOutput o = sw.step( in, &grammar, turnCast );
		if ( o.videoCutTriggeredThisFrame ) {
			need( o.activeVideoRigId == 1u,
				  "AI Grammar Director MUST select 180-deg legal CAM_B (1) and reject crossed CAM_D (3)" );
			need( !o.lastDecisionAudit.violates180Line && o.lastDecisionAudit.eyelineOpposedMatch,
				  "AI Grammar Director decision audit must be grammar-legal" );
			aiCutOccurred = true;
			break;
		}
	}
	need( aiCutOccurred, "AI Grammar Director must trigger legal speaker cut once hold timer elapses" );
	sw.setControlMode( kSwitcherManual );

	// 3F. Zero-Pop C1/C2 Continuous Gameplay <-> Cinematic Handoff!
	const simd_float3 gpStartPos = simd_make_float3( 0.0f, -6.0f, 1.80f );
	const simd_float3 gpVel = simd_make_float3( 3.6f, 1.2f, 0.0f );
	const simd_float3 gpAngVel = simd_make_float3( 0.0f, 0.0f, 0.35f );
	const CinemaCameraPose gpStartPose = CinemaCameraPose::lookAt(
		gpStartPos, simd_make_float3( 0.0f, 0.0f, 1.50f ), 32.0f, 36.0f, 2.39f );

	simd_float3 cinePos = simd_make_float3( 2.0f, -3.5f, 1.60f );
	const simd_float3 cineVel = simd_make_float3( 0.0f, 2.4f, 0.30f );
	const CinemaCameraPose cineInitPose = CinemaCameraPose::lookAt(
		cinePos, simd_make_float3( 2.0f, 2.0f, 1.60f ), 50.0f, 36.0f, 2.39f );
	need( sw.updateRigPose( 1u, cineInitPose, cineVel ), "Failed setting moving cinematic rig" );

	const float handoffDur = 0.60f;
	const float dtHo = 1.0f / 120.0f;
	const int hoSteps = 72; // 72 / 120 = 0.60 s exact
	need( sw.beginGameplayToCinematicHandoff( gpStartPose, gpVel, gpAngVel, 1u, handoffDur ),
		  "Gameplay handoff start failed" );

	simd_float3 prevPos = gpStartPos;
	simd_float3 prevFdVel = gpVel;
	float maxVelJump = 0.0f;
	for ( int f = 1; f <= hoSteps + 3; ++f ) {
		cinePos += cineVel * dtHo;
		const CinemaCameraPose liveCine = CinemaCameraPose::lookAt(
			cinePos, cinePos + simd_make_float3( 0.0f, 4.0f, 0.0f ), 50.0f, 36.0f, 2.39f );
		need( sw.updateRigPose( 1u, liveCine, cineVel ), "Live cine rig update failed" );

		SwitcherStepInput in{};
		in.dtSec = dtHo;
		const SwitcherFrameOutput o = sw.step( in );
		const simd_float3 fdVel = ( o.outputPose.positionM - prevPos ) / dtHo;

		if ( f == 1 ) {
			// Exact C1 entry velocity match against outgoing gameplay velocity!
			need( simd_length( fdVel - gpVel ) < 0.05f,
				  "Gameplay handoff entry velocity must match outgoing gameplay velocity (C1 continuous)" );
		}
		if ( f == hoSteps + 1 ) {
			// Exact C1 exit velocity match against live incoming moving cinematic rig!
			need( simd_length( fdVel - cineVel ) < 0.02f,
				  "Gameplay handoff exit velocity must match live cinematic velocity (C1 continuous)" );
		}
		maxVelJump = std::max( maxVelJump, simd_length( fdVel - prevFdVel ) );
		prevPos = o.outputPose.positionM;
		prevFdVel = fdVel;
	}
	need( maxVelJump < 0.75f, "Gameplay handoff must have smooth acceleration with zero velocity pop" );

	std::printf( "[PASS] Suite 3: Multi-cam switcher (J-Cut, L-Cut, Match-on-Action, Whip-Pan, Wipe, AI Grammar & C2 Handoff)\n" );
}

// ============================================================================
// Suite 4: Non-Linear Editorial Conform (CMX 3600 EDL, .otio JSON, FCPXML,
//          Slip/Slide/Ripple, Multi-Take, Speed-Ramp, Aspect Morph 2.39->1.43,
//          Virtual Scouting & Strictly 0 Steady-State Allocs in Hot Tick)
// ============================================================================
void testSuite4EditorialConformAndZeroAllocHotTick( const AutonomousDirectorAndMultiCamEditorialConfig& cfg ) {
	NonLinearEditorialAndConformEngine ed{};
	ed.configure( cfg );

	// 4A. Drop-Frame SMPTE 12M bijection sanity check (29.97 DF skips :00/:01 at minute 01, keeps at min 10)
	{
		const std::string tcBefore = NonLinearEditorialAndConformEngine::formatTimecode( 1799LL, 30000u, 1001u, true );
		const std::string tcAfter = NonLinearEditorialAndConformEngine::formatTimecode( 1800LL, 30000u, 1001u, true );
		need( tcBefore == "00:00:59;29" && tcAfter == "00:01:00;02",
			  "29.97 DF timecode must skip ;00/;01 at minute 01" );
		int64_t parsedFrame = -1LL;
		need( NonLinearEditorialAndConformEngine::parseTimecode( tcAfter, 30000u, 1001u, true, parsedFrame ) &&
				  parsedFrame == 1800LL,
			  "29.97 DF timecode parse must invert bijectively" );
	}

	// Build rich multi-track timeline at 24 fps starting at 01:00:00:00 (86400 frames).
	EditorialTimeline tl{};
	tl.title = "SCENE_042_MASTER";
	tl.fpsNumerator = 24u;
	tl.fpsDenominator = 1u;
	tl.dropFrame = false;
	tl.startTimecodeFrame = 86400LL; // 01:00:00:00
	tl.aspectPreset = kAspect239Scope;

	EditorialTrack v1{};
	v1.trackId = 1u;
	v1.name = "V1";
	v1.kind = kTrackVideo;
	v1.channelIndex = 1u;

	EditorialClip c1{};
	c1.clipId = 1u;
	c1.clipName = "SHOT_010_ESTABLISH";
	c1.reelName = "CAM_A";
	c1.mediaUrl = "file:///media/scene042/camA_t1.mov";
	c1.cameraRigId = 0u;
	c1.sourceInFrame = 24LL;
	c1.sourceOutFrame = 120LL; // 96 frames (4.0s)
	c1.recordInFrame = 0LL;
	c1.recordOutFrame = 96LL;
	c1.handleInFrames = 24LL;
	c1.handleOutFrames = 48LL;
	c1.mediaDurationFrames = 168LL;
	c1.activeTakeIndex = 1u;
	c1.alternateTakes = {
		EditorialTakeAlternate{ "Take_1_CamA", "CAM_A", "file:///media/scene042/camA_t1.mov", 0u, 0LL },
		EditorialTakeAlternate{ "Take_2_CamA_Hero", "CAM_A2", "file:///media/scene042/camA_t2.mov", 0u, 12LL },
		EditorialTakeAlternate{ "Take_3_CamB_Alt", "CAM_B", "file:///media/scene042/camB_t3.mov", 1u, 24LL },
	};
	c1.speedRamps = {
		SpeedRampKeyframe{ 0.0, 1.0, true },
		SpeedRampKeyframe{ 1.0, 0.25, true },
		SpeedRampKeyframe{ 2.0, 2.5, false },
	};

	EditorialClip c2{};
	c2.clipId = 2u;
	c2.clipName = "SHOT_020_REVERSE";
	c2.reelName = "CAM_B";
	c2.mediaUrl = "file:///media/scene042/camB_t1.mov";
	c2.cameraRigId = 1u;
	c2.sourceInFrame = 48LL;
	c2.sourceOutFrame = 168LL; // 120 frames (5.0s)
	c2.recordInFrame = 96LL;
	c2.recordOutFrame = 216LL;
	c2.handleInFrames = 36LL;
	c2.handleOutFrames = 36LL;
	c2.mediaDurationFrames = 204LL;
	c2.transitionInKind = kCutHard;
	c2.transitionInFrames = 12LL; // 12-frame dissolve

	EditorialClip c3{};
	c3.clipId = 3u;
	c3.clipName = "SHOT_030_CLIMAX";
	c3.reelName = "CAM_C";
	c3.mediaUrl = "file:///media/scene042/camC_t1.mov";
	c3.cameraRigId = 2u;
	c3.sourceInFrame = 30LL;
	c3.sourceOutFrame = 150LL; // 120 frames
	c3.recordInFrame = 216LL;
	c3.recordOutFrame = 336LL;
	c3.handleInFrames = 24LL;
	c3.handleOutFrames = 24LL;
	c3.mediaDurationFrames = 174LL;
	c3.audioOffsetFrames = -11LL; // J-cut lead offset

	v1.clips = { c1, c2, c3 };
	tl.tracks.push_back( v1 );

	EditorialTrack a1{};
	a1.trackId = 2u;
	a1.name = "A1_DIALOGUE";
	a1.kind = kTrackDialogue;
	a1.channelIndex = 1u;
	EditorialClip ac1{};
	ac1.clipId = 4u;
	ac1.clipName = "DLG_010_BOOM";
	ac1.reelName = "SND01";
	ac1.mediaUrl = "file:///media/scene042/boom_01.wav";
	ac1.sourceInFrame = 0LL;
	ac1.sourceOutFrame = 216LL;
	ac1.recordInFrame = 0LL;
	ac1.recordOutFrame = 216LL;
	ac1.handleInFrames = 0LL;
	ac1.handleOutFrames = 48LL;
	ac1.mediaDurationFrames = 264LL;
	a1.clips.push_back( ac1 );
	tl.tracks.push_back( a1 );

	// 4B. CMX 3600 EDL export -> reparse bit-exact timecodes!
	const std::string edlText = ed.exportCmx3600Edl( tl );
	need( edlText.find( "TITLE: SCENE_042_MASTER" ) != std::string::npos, "EDL missing TITLE header" );
	need( edlText.find( "FCM: NON-DROP FRAME" ) != std::string::npos, "EDL missing FCM header" );
	need( edlText.find( "* FROM CLIP NAME: SHOT_020_REVERSE" ) != std::string::npos,
		  "EDL missing FROM CLIP NAME comment" );

	EditorialTimeline edlReparsed{};
	need( ed.parseCmx3600Edl( edlText, edlReparsed, 24u, 1u ), "CMX 3600 EDL reparse failed" );
	need( edlReparsed.title == tl.title, "EDL title mismatch" );
	need( edlReparsed.tracks.size() == 2u, "EDL reparsed track count mismatch" );
	need( edlReparsed.tracks[0].clips.size() == 3u, "EDL reparsed video clip count mismatch" );
	for ( size_t i = 0u; i < 3u; ++i ) {
		const EditorialClip& orig = tl.tracks[0].clips[i];
		const EditorialClip& rep = edlReparsed.tracks[0].clips[i];
		need( rep.clipName == orig.clipName, "EDL clipName mismatch" );
		need( rep.reelName == orig.reelName, "EDL reelName mismatch" );
		need( rep.sourceInFrame == orig.sourceInFrame && rep.sourceOutFrame == orig.sourceOutFrame,
			  "EDL source timecodes must round-trip bit-exactly" );
		need( rep.recordInFrame == tl.startTimecodeFrame + orig.recordInFrame &&
				  rep.recordOutFrame == tl.startTimecodeFrame + orig.recordOutFrame,
			  "EDL record timecodes must round-trip bit-exactly" );
		need( rep.transitionInFrames == orig.transitionInFrames, "EDL dissolve duration mismatch" );
	}

	// 4C. OpenTimelineIO (.otio RFC 8259 JSON) export -> strict JSON validate -> reparse exact!
	const std::string otioText = ed.exportOtioJson( tl );
	const auto otioStrictDoc = parseConfigJson( otioText, "<otio_roundtrip>" );
	need( bool( otioStrictDoc ), "Exported .otio JSON must pass strict RFC 8259 JSON parser" );

	EditorialTimeline otioReparsed{};
	need( ed.parseOtioJson( otioText, otioReparsed ), "OTIO JSON reparse failed" );
	need( otioReparsed.title == tl.title && otioReparsed.startTimecodeFrame == tl.startTimecodeFrame,
		  "OTIO timeline header mismatch" );
	need( otioReparsed.tracks.size() == tl.tracks.size(), "OTIO track count mismatch" );
	need( otioReparsed.tracks[0].clips.size() == 3u, "OTIO video clip count mismatch" );
	const EditorialClip& otioC1 = otioReparsed.tracks[0].clips[0];
	need( otioC1.sourceInFrame == c1.sourceInFrame && otioC1.sourceOutFrame == c1.sourceOutFrame &&
			  otioC1.recordInFrame == c1.recordInFrame && otioC1.recordOutFrame == c1.recordOutFrame &&
			  otioC1.handleInFrames == c1.handleInFrames && otioC1.handleOutFrames == c1.handleOutFrames,
		  "OTIO clip ranges & handles mismatch" );
	need( otioC1.activeTakeIndex == 1u && otioC1.alternateTakes.size() == 3u &&
			  otioC1.alternateTakes[2].takeName == "Take_3_CamB_Alt" &&
			  otioC1.alternateTakes[2].sourceOffsetFrames == 24LL,
		  "OTIO multi-take alternate angles mismatch" );
	need( otioC1.speedRamps.size() == 3u && nearD( otioC1.speedRamps[1].speedMultiplier, 0.25, 1e-5 ) &&
			  nearD( otioC1.speedRamps[2].speedMultiplier, 2.5, 1e-5 ) && !otioC1.speedRamps[2].smooth,
		  "OTIO speed-ramp keyframes mismatch" );

	// 4D. FCPXML 1.10 export check
	const std::string fcpxml = ed.exportFcpxml( tl );
	need( fcpxml.find( "<fcpxml version=\"1.10\">" ) != std::string::npos &&
			  fcpxml.find( "frameDuration=\"1/24s\"" ) != std::string::npos &&
			  fcpxml.find( "<asset-clip name=\"SHOT_010_ESTABLISH\"" ) != std::string::npos &&
			  fcpxml.find( "<timeMap>" ) != std::string::npos &&
			  fcpxml.find( "<timept " ) != std::string::npos,
		  "FCPXML export missing required 1.10 structure or speed-ramp timeMap" );

	// 4E. Non-destructive Ripple / Slip / Slide / Multi-Take / Speed-Ramp verification
	EditorialTimeline editTl = tl;
	int64_t applied = 0LL;
	// Ripple clip 0 out by +18 frames -> shifts clips 1 & 2 downstream by strictly +18 frames!
	need( ed.rippleEditClipOut( editTl, 0u, 0u, +18LL, &applied ) && applied == 18LL,
		  "Ripple edit failed" );
	need( editTl.tracks[0].clips[0].recordOutFrame == 114LL && editTl.tracks[0].clips[0].sourceOutFrame == 138LL &&
			  editTl.tracks[0].clips[0].handleOutFrames == 30LL,
		  "Ripple edit must extend clip 0 source & record out and decrement handleOut" );
	need( editTl.tracks[0].clips[1].recordInFrame == 114LL && editTl.tracks[0].clips[1].recordOutFrame == 234LL &&
			  editTl.tracks[0].clips[2].recordInFrame == 234LL && editTl.tracks[0].clips[2].recordOutFrame == 354LL,
		  "Ripple edit must shift ALL downstream clips accurately by +18 frames" );

	// Slip clip 1 by +10 frames -> source shifts +10, record stays fixed!
	need( ed.slipClip( editTl, 0u, 1u, +10LL, &applied ) && applied == 10LL, "Slip edit failed" );
	need( editTl.tracks[0].clips[1].sourceInFrame == 58LL && editTl.tracks[0].clips[1].sourceOutFrame == 178LL &&
			  editTl.tracks[0].clips[1].recordInFrame == 114LL && editTl.tracks[0].clips[1].recordOutFrame == 234LL &&
			  editTl.tracks[0].clips[1].handleInFrames == 46LL && editTl.tracks[0].clips[1].handleOutFrames == 26LL,
		  "Slip edit must shift source & handles while holding record placement constant" );

	// Slide clip 1 by -8 frames -> moves clip 1 earlier by 8, trims clip 0 out by -8, extends clip 2 in by -8!
	const int64_t totalBeforeSlide = editTl.tracks[0].clips[2].recordOutFrame;
	need( ed.slideClip( editTl, 0u, 1u, -8LL, &applied ) && applied == -8LL, "Slide edit failed" );
	need( editTl.tracks[0].clips[1].recordInFrame == 106LL && editTl.tracks[0].clips[1].recordOutFrame == 226LL &&
			  editTl.tracks[0].clips[1].sourceInFrame == 58LL && editTl.tracks[0].clips[0].recordOutFrame == 106LL &&
			  editTl.tracks[0].clips[2].recordInFrame == 226LL &&
			  editTl.tracks[0].clips[2].recordOutFrame == totalBeforeSlide,
		  "Slide edit must maintain gapless total duration while trimming neighbors" );

	// Multi-take angle switch on clip 0 (take 1 -> take 2, +12 frame offset delta)
	const int64_t srcInBeforeTake = editTl.tracks[0].clips[0].sourceInFrame;
	need( ed.switchClipTake( editTl, 0u, 0u, 2u ), "Multi-take switch failed" );
	need( editTl.tracks[0].clips[0].activeTakeIndex == 2u && editTl.tracks[0].clips[0].reelName == "CAM_B" &&
			  editTl.tracks[0].clips[0].sourceInFrame == srcInBeforeTake + 12LL,
		  "Multi-take switch must update activeTakeIndex, reelName & source offset" );

	// Speed-ramp analytical time remapping monotonicity & rate accuracy
	const double s0 = ed.evaluateClipSourceTimeSec( c1, 0.0 );
	const double s05 = ed.evaluateClipSourceTimeSec( c1, 0.5 );
	const double s10 = ed.evaluateClipSourceTimeSec( c1, 1.0 );
	const double s20 = ed.evaluateClipSourceTimeSec( c1, 2.0 );
	const double s30 = ed.evaluateClipSourceTimeSec( c1, 3.0 );
	need( s0 == 0.0 && s0 < s05 && s05 < s10 && s10 < s20 && s20 < s30,
		  "Speed-ramp source time must be strictly monotonically increasing" );
	need( ( s10 - s0 ) < 0.70 && ( s30 - s20 ) > 2.45,
		  "Speed-ramp must slow down during 1.0->0.25 segment and accelerate to 2.5x tail" );

	// 4F. Animated Aspect-Ratio Matte Morphing (2.39:1 Scope -> 1.43:1 IMAX monotonic!)
	AspectRatioMatteMorpher morph{};
	morph.configure( cfg );
	morph.beginMorph( kAspect239Scope, kAspect143Imax, 1.20f );
	AspectMatteState ms = morph.step( 0.0f, 16.0f / 9.0f );
	need( nearD( ms.currentAspectRatio, 2.39, 1e-4 ) && ms.isLetterboxed && !ms.isPillarboxed,
		  "2.39 Scope on 16:9 must start letterboxed" );
	float prevAspect = ms.currentAspectRatio;
	for ( int f = 1; f <= 72; ++f ) {
		ms = morph.step( 1.0f / 60.0f, 16.0f / 9.0f );
		need( ms.currentAspectRatio <= prevAspect + 1e-6f,
			  "Aspect-ratio morph 2.39 -> 1.43 must be monotonically decreasing" );
		if ( f > 1 && f < 72 ) {
			need( ms.currentAspectRatio < prevAspect,
				  "Aspect-ratio morph must strictly advance on interior frames" );
		}
		prevAspect = ms.currentAspectRatio;
	}
	need( nearD( ms.currentAspectRatio, 1.43, 1e-4 ) && !ms.morphActive && ms.isPillarboxed && !ms.isLetterboxed,
		  "1.43 IMAX climax on 16:9 must end pillarboxed at exact 1.43" );

	// 4G. Virtual Scouting Viewfinder (turret lens swap, solar ephemeris sun-seeker, CSV + JSON export)
	VirtualScoutingViewfinder scout{};
	scout.initialize( cfg );
	need( nearD( scout.cameraPose().focalLengthMm, 18.0, 1e-4 ), "Initial turret lens should be 18mm" );
	scout.cycleNextLens(); // 24mm
	scout.cycleNextLens(); // 35mm
	need( scout.lensKitIndex() == 2u && nearD( scout.cameraPose().focalLengthMm, 35.0, 1e-4 ),
		  "Turret lens cycle must advance cleanly to 35mm" );

	const SolarEphemerisSample morningSun = scout.setSunSeeker( 7.5f, 34.05f, 172u );
	const SolarEphemerisSample noonSun = scout.setSunSeeker( 12.0f, 34.05f, 172u );
	const SolarEphemerisSample afternoonSun = scout.setSunSeeker( 16.5f, 34.05f, 172u );
	need( noonSun.solarElevationDeg > morningSun.solarElevationDeg + 25.0f &&
			  noonSun.solarElevationDeg > afternoonSun.solarElevationDeg + 25.0f,
		  "Solar noon must be strictly higher than morning and afternoon" );
	need( morningSun.solarAzimuthDeg < 180.0f && afternoonSun.solarAzimuthDeg > 180.0f,
		  "Morning sun must be Eastern (<180 deg) and afternoon sun Western (>180 deg)" );

	const float goldenHour = scout.seekSolarHourForElevation( 10.0f, true );
	need( goldenHour > 16.0f && goldenHour < 20.5f && nearD( scout.ephemeris().solarElevationDeg, 10.0, 0.15 ),
		  "Sun-seeker must accurately solve golden hour for 10 deg elevation" );

	need( scout.captureSnapshot( "SCOUT_A_GOLDEN_35MM" ), "Snapshot 1 capture failed" );
	(void)scout.selectLensKitIndex( 4u ); // 85mm
	(void)scout.setSunSeeker( 12.0f, 34.05f, 172u );
	need( scout.captureSnapshot( "SCOUT_B_NOON_85MM" ), "Snapshot 2 capture failed" );

	const std::string csv = scout.exportShotListCsv();
	const std::string json = scout.exportShotListJson();
	need( csv.find( "SCOUT_A_GOLDEN_35MM" ) != std::string::npos &&
			  csv.find( "SCOUT_B_NOON_85MM" ) != std::string::npos,
		  "Scouting CSV export missing captured shot labels" );
	const auto scoutJsonDoc = parseConfigJson( json, "<scout_shot_list>" );
	need( bool( scoutJsonDoc ) && json.find( "SCOUT_A_GOLDEN_35MM" ) != std::string::npos &&
			  json.find( "SCOUT_B_NOON_85MM" ) != std::string::npos,
		  "Scouting JSON export must be strict RFC 8259 JSON with all shots" );

	// 4H. Strictly 0 steady-state heap allocations over 600 consecutive hot frames!
	AutonomousDirectorAndMultiCamEditorialEngine engine{};
	engine.initialize( cfg );
	const CinemaCameraPose rigPose0 = CinemaCameraPose::lookAt(
		simd_make_float3( 0.0f, -4.5f, 1.65f ), simd_make_float3( 0.0f, 0.0f, 1.55f ), 35.0f, 36.0f, 2.39f );
	const CinemaCameraPose rigPose1 = CinemaCameraPose::lookAt(
		simd_make_float3( 2.2f, -3.2f, 1.60f ), simd_make_float3( -1.0f, 0.0f, 1.60f ), 50.0f, 36.0f, 2.39f );
	need( engine.switcher().registerOrUpdateRig( 0u, "HOT_CAM_A", rigPose0, kRigSteadicamIsoElastic, 1u ),
		  "Hot rig A registration failed" );
	need( engine.switcher().registerOrUpdateRig( 1u, "HOT_CAM_B", rigPose1, kRigSteadicamIsoElastic, 2u ),
		  "Hot rig B registration failed" );
	engine.switcher().setInitialActiveRig( 0u );
	engine.aspectMorpher().beginMorph( kAspect239Scope, kAspect143Imax, 4.0f );
	engine.firstAcAndRig().resetFocus( 4.0f, 1u );
	engine.firstAcAndRig().resetOperatorRig( rigPose0 );

	std::array<ActorStagePose, 3> hotActors = { {
		makeActor( 1u, simd_make_float3( -1.2f, 0.0f, 0.0f ), simd_make_float3( 1.0f, 0.0f, 0.0f ), 0.9f ),
		makeActor( 2u, simd_make_float3( +1.2f, 0.2f, 0.0f ), simd_make_float3( -1.0f, 0.0f, 0.0f ), 0.1f ),
		makeActor( 3u, simd_make_float3( 0.0f, 1.0f, 0.0f ), simd_make_float3( 0.0f, -1.0f, 0.0f ), 0.0f ),
	} };

	// Warmup 5 frames
	for ( int w = 0; w < 5; ++w ) {
		AutonomousDirectorFrameInput fi{};
		fi.dtSec = 1.0f / 60.0f;
		fi.actors = hotActors;
		(void)engine.stepFrame( fi );
	}

	{
		ScopedZeroAllocProbe z( "Suite4_HotFrame600Ticks" );
		for ( int f = 0; f < 600; ++f ) {
			const float t = static_cast<float>( f ) * ( 1.0f / 60.0f );
			hotActors[0].worldPos.x = -1.2f + 0.35f * std::sin( t );
			hotActors[0].eyePos.x = hotActors[0].worldPos.x;
			hotActors[1].speakingWeight01 = ( f >= 240 ) ? 0.95f : 0.1f;
			hotActors[0].speakingWeight01 = ( f >= 240 ) ? 0.1f : 0.9f;
			if ( f == 120 ) {
				(void)engine.switcher().requestCut( 1u, kCutJCutAudioLead );
			} else if ( f == 360 ) {
				(void)engine.switcher().requestCut( 0u, kCutLCutAudioTrail );
			}
			(void)engine.scoutingViewfinder().setSunSeeker( 10.0f + 0.01f * t, 34.05f, 172u );

			AutonomousDirectorFrameInput fi{};
			fi.dtSec = 1.0f / 60.0f;
			fi.actors = hotActors;
			fi.activeOperatorRig = kRigSteadicamIsoElastic;
			fi.operatorRigInput.operatorSpeedMps = 1.4f;
			fi.operatorRigInput.footstepImpulse = ( ( f % 30 ) == 0 ) ? 0.65f : 0.0f;
			const AutonomousDirectorFrameOutput fo = engine.stepFrame( fi );
			need( fo.active && fo.cameraFrame.isAllFinite(), "Hot frame output must remain finite" );
		}
		z.verifyZero();
	}

	std::printf( "[PASS] Suite 4: CMX 3600 EDL, .otio JSON, FCPXML, Slip/Slide/Ripple, Aspect Morph, Scouting & 0-alloc hot tick\n" );
}

} // namespace

int main() {
	@autoreleasepool {
		try {
			const std::filesystem::path orraRoot = locateOrraMetalRoot();
			const AutonomousDirectorAndMultiCamEditorialConfig cfg = testSuite0ConfigAndDisabled( orraRoot );
			testSuite1FilmGrammarAndEnsemble( cfg );
			testSuite2FocusPullerAndOperatorPhysics( cfg );
			testSuite3LiveMultiCamSwitcher( cfg );
			testSuite4EditorialConformAndZeroAllocHotTick( cfg );
			std::printf( "\n=== ALL AutonomousDirectorAndMultiCamEditorialTest SUITES PASSED (5/5)! ===\n" );
			return 0;
		} catch ( const std::exception& ex ) {
			gTrackAllocs.store( false, std::memory_order_seq_cst );
			std::fprintf( stderr, "[AutonomousDirectorAndMultiCamEditorialTest FAIL] %s\n", ex.what() );
			return 1;
		}
	}
}
