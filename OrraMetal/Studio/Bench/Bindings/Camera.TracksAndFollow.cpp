// Camera, tracks and follow: a follow camera that frames its subject on screen, a lock-on that keeps a leaping boss in
// frame, camera zones that change the shot as a player walks through them, and the hand-offs and rules of a cut.

#include "Studio/Bench/Bind.hpp"
#include "Engine/Camera/TracksAndFollow/CameraZonesAndOneShotDirector.hpp"
#include "Engine/Camera/TracksAndFollow/SmartFollowAndFraming.hpp"

#include <array>
#include <cmath>
#include <numbers>
#include <vector>

using namespace engine::camera;
using namespace engine::camera::tracks;
using orra::bench::Figure;
using orra::bench::Moment;
using orra::bench::Point;

namespace {

constexpr float pi = std::numbers::pi_v<float>;

[[nodiscard]] constexpr float radians( float degrees ) { return degrees * pi / 180.f; }

// From above, a camera at its place with a short line where it looks.
void drawCamera( Figure& figure, const CameraPose& pose, bool fromAbove ) {
	const simd_float3 view = pose.positionCm + 120.f * pose.forward();
	const auto at = [&]( simd_float3 point ) { return fromAbove ? Point{ point.x, point.y } : Point{ point.x, point.z }; };
	figure.line( "first", { at( pose.positionCm ), at( view ) }, "View" );
	figure.dot( "first", at( pose.positionCm ), "Camera" );
}

// --- Screen-space follow ---------------------------------------------------------------------------------------

struct Subject {
	float subjectXCm = 0.f, subjectYCm = 0.f, subjectZCm = 0.f, subjectVelXCmPerSec = 0.f;
	float yawDeg = 0.f, pitchDeg = -7.f, shoulderSide = 1.f, groundSlopeDeg = 0.f;
};

struct Followed {
	simd_float2 subjectNdc{};
	bool insideDeadZone = false;
	float activeShoulderSide = 0.f, activeSlopePitchBiasRad = 0.f, effectiveArmLengthCm = 0.f;
	simd_float3 positionCm{};
};

struct Follow {
	ScreenSpaceFollowController controller;
	SmartFollowResult last;
	Subject subject;

	explicit Follow( const SmartFollowAndFramingConfig& config ) : controller( config ) {
		controller.reset( simd_float3{ 0.f, 0.f, 0.f }, 0.f, radians( -7.f ), 1.f );
	}

	Followed step( const Subject& in, float dt ) {
		SmartFollowInputs inputs;
		inputs.subjectPosCm = { in.subjectXCm, in.subjectYCm, in.subjectZCm };
		inputs.subjectVelCmPerSec = { in.subjectVelXCmPerSec, 0.f, 0.f };
		inputs.yawRad = radians( in.yawDeg );
		inputs.pitchRad = radians( in.pitchDeg );
		inputs.shoulderSide = in.shoulderSide;
		inputs.groundSlopeRad = radians( in.groundSlopeDeg );
		last = controller.update( inputs, dt );
		subject = in;
		return { last.subjectNdc,
				 last.insideDeadZone,
				 last.activeShoulderSide,
				 last.activeSlopePitchBiasRad,
				 last.occlusion.effectiveArmLengthCm,
				 last.pose.positionCm };
	}
};

// --- A lock-on that frames a boss ------------------------------------------------------------------------------

struct Leap {
	// The boss of the engine's test: 4.5 m tall, 1.1 m across, leaping over the player.
	float bossXCm = 350.f, bossZCm = 0.f, bossHeightCm = 450.f, bossRadiusCm = 110.f;
	float playerVelYCmPerSec = 160.f, carriedMassKg = 65.f;
	// A hit lands: the camera punches in once.
	float punchAtSec = 2.6f;
};

struct LockedOn {
	float activePitchRad = 0.f, activeYawRad = 0.f, yawRateRadPerSec = 0.f, activeArmLengthCm = 0.f;
	float activePunchZoomMm = 0.f, activePunchPullCm = 0.f, activeMassSwayRollRad = 0.f;
	uint32_t targetsFramed = 0;
	bool allTargetsInsideFrustum = false;
	simd_float3 positionCm{};
};

struct BossFight {
	PrecisionBossLockOnRig rig;
	std::array<FramingTarget, 1> boss{ FramingTarget{ { 350.f, 15.f, 0.f }, 450.f, 110.f, 1.f } };
	BossLockOnResult last;

	explicit BossFight( const SmartFollowAndFramingConfig& config ) : rig( config ) {
		rig.reset( simd_float3{ 0.f, 0.f, 0.f }, boss[0].positionCm );
	}

	LockedOn step( const Leap& in, const Moment& now ) {
		boss[0] = FramingTarget{ { in.bossXCm, 15.f, in.bossZCm }, in.bossHeightCm, in.bossRadiusCm, 1.f };
		if ( in.punchAtSec >= now.seconds && in.punchAtSec < now.seconds + now.dt )
			rig.triggerDefaultCombatPunch();
		BossLockOnInputs inputs;
		inputs.playerVelCmPerSec = { 0.f, in.playerVelYCmPerSec, 0.f };
		inputs.carriedMassKg = in.carriedMassKg;
		inputs.targets = boss;
		last = rig.update( inputs, float( now.dt ) );
		return { last.activePitchRad,		 last.activeYawRad,			 last.yawRateRadPerSec,
				 last.activeArmLengthCm,	 last.activePunchZoomMm,	 last.activePunchPullCm,
				 last.activeMassSwayRollRad, last.targetsFramed,		 last.allTargetsInsideFrustum,
				 last.pose.positionCm };
	}
};

// --- Zones -------------------------------------------------------------------------------------------------------

// The engine test's zones and profiles: a tight box, a vista sphere further on, and a capsule to one side.
struct Zoned {
	CameraZoneBlender blender;
	CameraZoneProfile base, tight, vista;

	explicit Zoned( const CameraZonesAndOneShotDirectorConfig& config ) : blender( config ) {
		base.desiredArmLengthCm = 300.f;
		base.focalLengthMm = 35.f;
		tight = base;
		tight.desiredArmLengthCm = 150.f;
		tight.focalLengthMm = 50.f;
		vista = base;
		vista.desiredArmLengthCm = 800.f;
		vista.focalLengthMm = 22.f;
		vista.vistaOpenness01 = 1.f;
		blender.addZone( CameraZoneVolume::makeBox( 1u, 10, { 300.f, 0.f, 100.f }, { 100.f, 100.f, 150.f }, 150.f, tight ) );
		blender.addZone( CameraZoneVolume::makeSphere( 3u, 30, { 1500.f, 0.f, 100.f }, 140.f, 160.f, vista ) );
		blender.addZone( CameraZoneVolume::makeCapsule( 4u, 15, { 100.f, 400.f, 0.f }, { 400.f, 400.f, 0.f }, 80.f, 100.f, tight ) );
	}
};

struct Walker {
	float xCm = 250.f, yCm = 0.f, zCm = 100.f;
};

struct Blended {
	float desiredArmLengthCm = 0.f, focalLengthMm = 0.f, apertureFStop = 0.f, shoulderOffsetCm = 0.f, vistaOpenness01 = 0.f;
	uint32_t dominantZoneId = 0;
	float dominantZoneWeight = 0.f;
	uint32_t activeZoneCount = 0;
};

// --- A hand-off into a cutscene ----------------------------------------------------------------------------------

// The engine test's hand-off: from the live camera, moving, into the cutscene's first shot.
struct Handoff {
	float durationSec = 1.2f, timeSec = .6f;
	simd_float3 liveVelCmPerSec{ 180.f, -45.f, 12.f }, cutVelCmPerSec{ -30.f, 25.f, -5.f };
};

struct HandedOff {
	simd_float3 positionCm{}, linearVelCmPerSec{}, linearAccelCmPerSec2{};
	float focalLengthMm = 0.f, apertureFStop = 0.f, focusDistanceCm = 0.f;
	double normalizedT = 0.;
	bool active = false, completed = false;
};

const CameraPose liveEntry = CameraPose::lookAt( { -280.f, 40.f, 165.f }, { 0.f, 0.f, 145.f }, CameraLens{ 35.f, 36.f, 2.8f, 300.f, 2.f, 100000.f } );
const CameraPose cutStart = CameraPose::lookAt( { 90.f, 130.f, 152.f }, { 0.f, 0.f, 160.f }, CameraLens{ 50.f, 36.f, 1.8f, 165.f, 2.f, 100000.f } );

// --- The rules of a cut ------------------------------------------------------------------------------------------

// The engine test's scene: two actors 240 cm apart, the axis established from a camera on the -Y side. The proposed
// camera stands round the first actor, at 0 degrees on the established side, at 180 across the line.
struct Cut {
	float proposedAzimuthDeg = 30.f, proposedDistanceCm = 250.f, proposedHeightCm = 165.f, lookAtHeightCm = 160.f;
	bool checkEyeLineMatch = true;
};

struct Ruled {
	bool lineOfActionCrossed = false, jumpCutWarning = false, eyeLineMismatch = false;
	float signedSideDistanceCm = 0.f, cutAngleDeg = 0.f, eyeLineErrorDeg = 0.f;
	bool wasAutoCorrected = false;
	simd_float3 correctedPositionCm{};
};

const simd_float3 actorA{ 0.f, 0.f, 0.f }, actorB{ 240.f, 0.f, 0.f }, establishingEye{ 120.f, -260.f, 165.f };

[[nodiscard]] ContinuityCheckRequest cutOf( const Cut& in ) {
	ContinuityCheckRequest request;
	request.hasPreviousPose = true;
	request.previousPose = CameraPose::lookAt( establishingEye, { 120.f, 0.f, 155.f } );
	const float turn = radians( in.proposedAzimuthDeg );
	request.proposedPose = CameraPose::lookAt(
		{ in.proposedDistanceCm * std::sin( turn ), -in.proposedDistanceCm * std::cos( turn ), in.proposedHeightCm }, { 0.f, 0.f, in.lookAtHeightCm } );
	request.primarySubjectPosCm = { 0.f, 0.f, 162.f };
	request.subjectEyePosCm = { 0.f, 0.f, 162.f };
	request.counterpartEyePosCm = { 240.f, 0.f, 168.f };
	request.checkEyeLineMatch = in.checkEyeLineMatch;
	return request;
}

// --- The bindings ------------------------------------------------------------------------------------------------

const orra::bench::Bound tracks{ []( orra::bench::Bindings& bind ) {
	bind.at( "OrraMetal/Engine/Camera/TracksAndFollow/SmartFollowAndFraming.hpp", "Screen-space follow with dead zone, look-ahead and slope pitch" )
		.config<SmartFollowAndFramingConfig>()
		.input<Subject>()
		.limit( "shoulderSide", -1., 1. )
		.limit( "pitchDeg", -80., 80. )
		.limit( "groundSlopeDeg", -45., 45. )
		.make( []( const SmartFollowAndFramingConfig& config ) { return Follow( config ); } )
		.step( []( Follow& made, const Subject& in, float dt ) { return made.step( in, dt ); } )
		// The test's moves: a nudge inside the dead zone, then a climb at 240 cm/s up a 20 degree slope with the
		// shoulder swapped, then a stop.
		.over( "subjectYCm", { { .5, 0. }, { .5, 6. } } )
		.over( "subjectXCm", { { 1., 0. }, { 3., 480. } } )
		.over( "subjectZCm", { { 1., 0. }, { 3., 175. } } )
		.over( "subjectVelXCmPerSec", { { 1., 0. }, { 1., 240. }, { 3., 240. }, { 3., 0. } } )
		.over( "groundSlopeDeg", { { 1., 0. }, { 1., 20. }, { 3., 20. }, { 3., 0. } } )
		.over( "shoulderSide", { { 2., 1. }, { 2., -1. } } )
		.during( 5., 60. )
		.figure( []( const Follow& made ) {
			Figure figure( "cm" );
			figure.dot( "solid", { made.subject.subjectXCm, made.subject.subjectYCm }, "Subject" );
			drawCamera( figure, made.last.pose, true );
			return figure;
		} );

	bind.at( "OrraMetal/Engine/Camera/TracksAndFollow/SmartFollowAndFraming.hpp", "Lock-on framing of a tall boss leaping overhead",
			 "Boss lock-on" )
		.config<SmartFollowAndFramingConfig>()
		.input<Leap>()
		.limit( "bossHeightCm", 50., 2000. )
		.limit( "carriedMassKg", 0., 200. )
		.make( []( const SmartFollowAndFramingConfig& config ) { return BossFight( config ); } )
		.step( []( BossFight& made, const Leap& in, const Moment& now ) { return made.step( in, now ); } )
		// The test's leap: from 350 cm in front, 4 m up, to 150 cm behind, in 1.2 s.
		.over( "bossXCm", { { .75, 350. }, { 1.95, -150. } } )
		.over( "bossZCm", { { .75, 0. },	{ .9, 175. },	{ 1.05, 300. }, { 1.2, 375. }, { 1.35, 400. },
							{ 1.5, 375. }, { 1.65, 300. }, { 1.8, 175. },	 { 1.95, 0. } } )
		.during( 4., 60. )
		.figure( []( const BossFight& made ) {
			// From the side: the player at the origin, the boss's height, and the camera.
			const FramingTarget& boss = made.boss[0];
			Figure figure( "cm" );
			figure.line( "ground", { { -400., 0. }, { 500., 0. } } );
			figure.line( "solid", { { 0., 0. }, { 0., 175. } }, "Player" );
			figure.line( "second", { { boss.positionCm.x, boss.positionCm.z }, { boss.positionCm.x, boss.positionCm.z + boss.heightCm } }, "Boss" );
			drawCamera( figure, made.last.pose, false );
			return figure;
		} );

	bind.at( "OrraMetal/Engine/Camera/TracksAndFollow/CameraZonesAndOneShotDirector.hpp", "Feathered camera zones blended by priority along a walk" )
		.config<CameraZonesAndOneShotDirectorConfig>()
		.input<Walker>()
		.make( []( const CameraZonesAndOneShotDirectorConfig& config ) { return Zoned( config ); } )
		// The blender keeps scratch space it fills on every call: a copy for each.
		.answer( []( Zoned made, const Walker& in ) {
			const ZoneBlendResult blended = made.blender.evaluate( { in.xCm, in.yCm, in.zCm }, made.base );
			return Blended{ blended.profile.desiredArmLengthCm, blended.profile.focalLengthMm, blended.profile.apertureFStop,
							blended.profile.shoulderOffsetCm,	blended.profile.vistaOpenness01, blended.dominantZoneId,
							blended.dominantZoneWeight,			blended.activeZoneCount };
		} )
		.sweep( "xCm", -200., 1900. )
		.figure( []( const Walker& in ) {
			// From above: each zone's core and its feather, and where the walker stands.
			const auto circle = []( float xCm, float yCm, float radiusCm ) {
				std::vector<Point> points;
				for ( int i = 0; i <= 48; ++i )
					points.push_back( { xCm + radiusCm * std::cos( 2.f * pi * float( i ) / 48.f ), yCm + radiusCm * std::sin( 2.f * pi * float( i ) / 48.f ) } );
				return points;
			};
			Figure figure( "cm" );
			figure.box( "glass", { 200., -100. }, { 400., 100. }, "Box" );
			figure.line( "quiet", { { 50., -250. }, { 550., -250. }, { 550., 250. }, { 50., 250. }, { 50., -250. } } );
			figure.area( "glass", circle( 1500.f, 0.f, 140.f ), "Vista" ).line( "quiet", circle( 1500.f, 0.f, 300.f ) );
			// The capsule: its segment along x at y 400, swept by its radius.
			std::vector<Point> capsule;
			for ( int i = 0; i <= 24; ++i ) {
				const float turn = -pi / 2.f + pi * float( i ) / 24.f;
				capsule.push_back( { 400. + 80. * std::cos( turn ), 400. + 80. * std::sin( turn ) } );
			}
			for ( int i = 0; i <= 24; ++i ) {
				const float turn = pi / 2.f + pi * float( i ) / 24.f;
				capsule.push_back( { 100. + 80. * std::cos( turn ), 400. + 80. * std::sin( turn ) } );
			}
			figure.area( "glass", capsule, "Capsule" );
			figure.dot( "first", { in.xCm, in.yCm }, "Walker" );
			return figure;
		} );

	bind.at( "OrraMetal/Engine/Camera/TracksAndFollow/CameraZonesAndOneShotDirector.hpp", "Quintic hand-off from the live camera into a cutscene",
			 "Hand-off" )
		.config<CameraZonesAndOneShotDirectorConfig>()
		.input<Handoff>()
		.limit( "durationSec", .05, 10. )
		.limit( "timeSec", 0., 10. )
		.answer( []( const CameraZonesAndOneShotDirectorConfig& config, const Handoff& in ) {
			OneShotCutsceneDirector director( config );
			director.beginOneShotInto( liveEntry, in.liveVelCmPerSec, cutStart, in.cutVelCmPerSec, in.durationSec );
			const OneShotSample sample = director.evaluateAtTime( in.timeSec );
			return HandedOff{ sample.pose.positionCm,		   sample.linearVelCmPerSec,	 sample.linearAccelCmPerSec2,
							  sample.pose.lens.focalLengthMm, sample.pose.lens.apertureFStop, sample.pose.lens.focusDistanceCm,
							  sample.normalizedT,			   sample.active,				 sample.completed };
		} )
		.sweep( "timeSec", 0., 1.5 );

	bind.at( "OrraMetal/Engine/Camera/TracksAndFollow/CameraZonesAndOneShotDirector.hpp", "Line of action, jump cut and eyeline checks",
			 "Continuity" )
		.config<CameraZonesAndOneShotDirectorConfig>()
		.input<Cut>()
		.limit( "proposedAzimuthDeg", -180., 180. )
		.limit( "proposedDistanceCm", 10., 3000. )
		.make( []( const CameraZonesAndOneShotDirectorConfig& config ) {
			CinematographyContinuityGuard guard( config );
			(void)guard.establishLineOfAction( actorA, actorB, establishingEye );
			return guard;
		} )
		.answer( []( const CinematographyContinuityGuard& guard, const Cut& in ) {
			const ContinuityCheckResult told = guard.evaluateCut( cutOf( in ) );
			return Ruled{ told.hasViolation( LineOfActionCrossed ),
						  told.hasViolation( JumpCutWarning ),
						  told.hasViolation( EyeLineMismatch ),
						  told.signedSideDistanceCm,
						  told.cutAngleDeg,
						  told.eyeLineErrorDeg,
						  told.wasAutoCorrected,
						  told.correctedPose.positionCm };
		} )
		.sweep( "proposedAzimuthDeg", -180., 180. )
		.figure( []( const CinematographyContinuityGuard& guard, const Cut& in ) {
			// From above: the two actors and their line, the establishing camera, the proposed one, and where the
			// guard would put it.
			const ContinuityCheckRequest request = cutOf( in );
			const ContinuityCheckResult told = guard.evaluateCut( request );
			Figure figure( "cm" );
			figure.line( "ground", { { -300., 0. }, { 540., 0. } }, "Line of action" );
			figure.dot( "solid", { actorA.x, actorA.y }, "A" ).dot( "solid", { actorB.x, actorB.y }, "B" );
			figure.dot( "quiet", { establishingEye.x, establishingEye.y }, "Established" );
			figure.dot( "second", { request.proposedPose.positionCm.x, request.proposedPose.positionCm.y }, "Proposed" );
			if ( told.wasAutoCorrected )
				figure.dot( "first", { told.correctedPose.positionCm.x, told.correctedPose.positionCm.y }, "Corrected" );
			return figure;
		} );
} };

} // namespace
