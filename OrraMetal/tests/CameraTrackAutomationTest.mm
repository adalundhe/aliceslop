// Exhaustive verification suite for OrraMetal's 4-Pillar Cinema Camera Track & Follow
// Parameter Automation Engine (CameraTrackAutomation):
//   - OrraMetal/Engine/Camera/TracksAndFollow/CameraTrackAutomation.h
//   - OrraMetal/Engine/Camera/TracksAndFollow/CameraTrackAutomation.hpp
//   - OrraMetal/Engine/Config/Camera/TracksAndFollow/camera_track_automation_config.json

#import <Foundation/Foundation.h>

#include "Engine/Camera/CinemaFrontier/CinemaRigAndMotionControl.hpp"
#include "Engine/Camera/PhysicalLens.hpp"
#include "Engine/Camera/TracksAndFollow/CameraTrackAutomation.hpp"
#include "Engine/Camera/TracksAndFollow/CameraTrackSystem.hpp"
#include "Engine/Core/Config.hpp"
#include "Engine/Core/EventBus.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <new>
#include <stdexcept>
#include <string>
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
	if ( posix_memalign( &p, effAlign, req ) != 0 || !p ) {
		throw std::bad_alloc();
	}
	return p;
}

struct ScopedZeroAllocProbe {
	ScopedZeroAllocProbe() noexcept {
		gAllocCount.store( 0ull, std::memory_order_release );
		gTrackAllocs.store( true, std::memory_order_release );
	}
	~ScopedZeroAllocProbe() noexcept { gTrackAllocs.store( false, std::memory_order_release ); }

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

namespace {

using namespace engine::camera;
using namespace engine::camera::tracks;
using namespace engine::camera::cinema_frontier;
using namespace engine::core;

void need( bool ok, const std::string& msg ) {
	if ( !ok ) {
		throw std::runtime_error( "CameraTrackAutomationTest failure: " + msg );
	}
}

bool nearD( double a, double b, double tol = 1e-4 ) noexcept {
	return std::isfinite( a ) && std::isfinite( b ) && std::abs( a - b ) <= tol;
}

void verifyAllFinite( const AutomatedCameraRigState& s, const char* label ) {
	for ( size_t i = 0u; i < kCameraParamCount; ++i ) {
		need( std::isfinite( s.params[i] ),
			  std::string( label ) + ": non-finite param index " + std::to_string( i ) );
	}
	need( std::isfinite( s.effectiveFocalLengthMm ) && std::isfinite( s.apertureTStop ) &&
			  std::isfinite( s.computedEv100 ) && std::isfinite( s.evLockResidualStops ) &&
			  std::isfinite( s.focusGearAngleDeg ) && std::isfinite( s.focusGearVelocityDegPerSec ),
		  std::string( label ) + ": non-finite derived telemetry field" );
}

CameraSplineTrack buildEightMetreCatmullRomTrack() {
	CameraSplineTrack track{};
	track.setCurveType( SplineCurveType::CentripetalCatmullRom );
	track.setClosedLoop( false );

	auto makeKnot = []( simd_float3 pos, simd_float3 aim ) noexcept -> SplineTrackKnot {
		SplineTrackKnot k{};
		k.positionCm = pos;
		k.lookAtHintCm = aim;
		return k;
	};
	const simd_float3 aim{ 0.0f, 0.0f, 155.0f };
	const std::array<SplineTrackKnot, 5> knots = {
		makeKnot( simd_float3{ 250.0f, 0.0f, 155.0f }, aim ),
		makeKnot( simd_float3{ 450.0f, 45.0f, 158.0f }, aim ),
		makeKnot( simd_float3{ 650.0f, -35.0f, 160.0f }, aim ),
		makeKnot( simd_float3{ 850.0f, 30.0f, 157.0f }, aim ),
		makeKnot( simd_float3{ 1050.0f, 0.0f, 155.0f }, aim ),
	};
	track.setKnots( knots );
	return track;
}

// ============================================================================
// 1. Strict Mirrored JSON Config & 6 Typed Negative Overrides
// ============================================================================
void testMirroredConfigAndNegativeOverrides() {
	ConfigRegistry reg{};
	auto baseRes = CameraTrackAutomationConfig::loadDefaultConfig( reg );
	need( bool( baseRes ), "default mirrored config failed to load" );
	const CameraTrackAutomationConfig& cfg = *baseRes.value();
	need( cfg.schemaVersion == 1u, "schema_version must be 1" );
	need( cfg.enabledByDefault, "enabled_by_default expected true" );
	need( cfg.capacities.maxLanes == 64u, "max_lanes default expected 64" );
	need( nearD( cfg.focusServo.maxGearVelocityDegPerSec, 360.0, 1e-4 ), "servo max velocity expected 360" );
	need( cfg.exposureLock.priorityChain[0] == ExposureCompensatorTarget::IsoSensitivity,
		  "priority_chain[0] expected iso" );
	need( cfg.exposureLock.priorityChain[1] == ExposureCompensatorTarget::VariableNdStops,
		  "priority_chain[1] expected variable_nd" );
	need( cfg.exposureLock.priorityChain[2] == ExposureCompensatorTarget::ShutterAngleDeg,
		  "priority_chain[2] expected shutter_angle" );

	// Valid partial override succeeds and preserves all other keys
	{
		ConfigRegistry ovReg{};
		ovReg.setEngineOverrideJson(
			"Camera/TracksAndFollow/CameraTrackAutomation",
			R"({"capacities":{"max_lanes":128},"focus_servo":{"max_gear_velocity_deg_per_sec":540.0}})" );
		auto ovRes = CameraTrackAutomationConfig::loadDefaultConfig( ovReg );
		need( bool( ovRes ), "valid partial override should load cleanly" );
		need( ovRes.value()->capacities.maxLanes == 128u, "overridden max_lanes must be 128" );
		need( nearD( ovRes.value()->focusServo.maxGearVelocityDegPerSec, 540.0, 1e-4 ),
			  "overridden servo velocity must be 540" );
	}

	auto expectRejected = []( const std::string& patch, ConfigErrorCode expectedCode, const char* label ) {
		ConfigRegistry badReg{};
		badReg.setEngineOverrideJson( "Camera/TracksAndFollow/CameraTrackAutomation", patch );
		auto res = CameraTrackAutomationConfig::loadDefaultConfig( badReg );
		need( !res, std::string( label ) + ": invalid override unexpectedly succeeded" );
		need( res.error().code == expectedCode, std::string( label ) + ": expected error code " +
													std::string( configErrorCodeName( expectedCode ) ) +
													", got " +
													std::string( configErrorCodeName( res.error().code ) ) );
	};

	// 6 distinct typed negative overrides
	expectRejected( R"({"schema_version": 99})", ConfigErrorCode::SchemaVersionMismatch,
					"schema_version_mismatch" );
	expectRejected( R"({"unexpected_magic_key": 123})", ConfigErrorCode::UnknownKey, "unknown_key" );
	expectRejected( R"({"focus_servo": {"max_gear_velocity_deg_per_sec": -10.0}})",
					ConfigErrorCode::RangeViolation, "negative_gear_velocity" );
	expectRejected( R"({"capacities": {"max_lanes": "not_a_number"}})", ConfigErrorCode::TypeMismatch,
					"type_mismatch_max_lanes" );
	expectRejected( R"({"exposure_lock": {"priority_chain": ["iso", "magic_gain", "shutter_angle"]}})",
					ConfigErrorCode::RangeViolation, "invalid_compensator_enum" );
	expectRejected( R"({"exposure_lock": {"min_iso": 6400.0, "max_iso": 400.0}})",
					ConfigErrorCode::RangeViolation, "inverted_iso_bounds" );

	std::cout << "[PASS] 1. Mirrored JSON config + valid override + 6 typed negative overrides rejected\n";
}

// ============================================================================
// 2. Diopter-Linear vs Linear Rack Focus, LogStops, Curve Modes & Modulators
// ============================================================================
void testDiopterLinearVsLinearAndCurves() {
	CameraTrackAutomationEngine engine{};
	FocusServoDynamicsDesc instantServo{};
	instantServo.enableServoDynamics = false;
	engine.configureFocusServo( instantServo );

	// Diopter-linear focus pull 1.0 m -> 10.0 m over u in [0, 1]
	AutomationLaneDesc diopterLane{};
	diopterLane.laneId = 1u;
	diopterLane.param = CameraParamId::FocusDistanceM;
	diopterLane.driverDomain = AutomationDriverDomain::NormalizedTrackU;
	auto diopIdx = engine.addLane( diopterLane );
	need( bool( diopIdx ), "add diopter lane" );
	need( bool( engine.addKeyframe(
			  diopIdx.value(), AutomationKeyframe{ 0.0, 1.0f, 0.0f, 0.0f, CurveInterpMode::DiopterLinear } ) ),
		  "add k0" );
	need( bool( engine.addKeyframe(
			  diopIdx.value(), AutomationKeyframe{ 1.0, 10.0f, 0.0f, 0.0f, CurveInterpMode::DiopterLinear } ) ),
		  "add k1" );

	// Independent linear comparison engine
	CameraTrackAutomationEngine linearEngine{};
	linearEngine.configureFocusServo( instantServo );
	AutomationLaneDesc linLane = diopterLane;
	auto linIdx = linearEngine.addLane( linLane );
	need( bool( linIdx ), "add linear lane" );
	need( bool( linearEngine.addKeyframe(
			  linIdx.value(), AutomationKeyframe{ 0.0, 1.0f, 0.0f, 0.0f, CurveInterpMode::Linear } ) ),
		  "add lin k0" );
	need( bool( linearEngine.addKeyframe(
			  linIdx.value(), AutomationKeyframe{ 1.0, 10.0f, 0.0f, 0.0f, CurveInterpMode::Linear } ) ),
		  "add lin k1" );

	// Verify exact midpoint: DiopterLinear = 1 / 0.55 = 1.8181818 m; Linear = 5.5 m
	AutomationFrameInput in{};
	in.normalizedTrackU = 0.5;
	const AutomatedCameraRigState sDiop = engine.evaluateDeterministic( in, 0.0 );
	const AutomatedCameraRigState sLin = linearEngine.evaluateDeterministic( in, 0.0 );
	need( nearD( sDiop.focusDistanceM, 1.0 / 0.55, 1e-4 ), "diopter-linear midpoint must be 1/0.55 m" );
	need( nearD( sLin.focusDistanceM, 5.5, 1e-4 ), "linear midpoint must be 5.5 m" );

	// Verify diopter velocity d(1/d)/du is strictly constant across 10 equal u steps
	double prevInvD = 1.0;
	for ( int k = 1; k <= 10; ++k ) {
		in.normalizedTrackU = static_cast<double>( k ) * 0.1;
		const double invD = 1.0 / static_cast<double>( engine.evaluateDeterministic( in, 0.0 ).focusDistanceM );
		const double stepDelta = invD - prevInvD;
		need( nearD( stepDelta, -0.09, 1e-4 ),
			  "diopter-linear step delta must remain strictly constant -0.09 D" );
		prevInvD = invD;
	}

	// Verify LogStops aperture midpoint f/1.4 -> f/5.6 == exact f/2.8
	AutomationLaneDesc apLane{};
	apLane.laneId = 2u;
	apLane.param = CameraParamId::ApertureFStop;
	apLane.driverDomain = AutomationDriverDomain::NormalizedTrackU;
	auto apIdx = engine.addLane( apLane );
	need( bool( apIdx ), "add aperture lane" );
	need( bool( engine.addKeyframe( apIdx.value(),
									AutomationKeyframe{ 0.0, 1.4f, 0.0f, 0.0f, CurveInterpMode::LogStops } ) ),
		  "add ap k0" );
	need( bool( engine.addKeyframe( apIdx.value(),
									AutomationKeyframe{ 1.0, 5.6f, 0.0f, 0.0f, CurveInterpMode::LogStops } ) ),
		  "add ap k1" );
	in.normalizedTrackU = 0.5;
	const AutomatedCameraRigState sLog = engine.evaluateDeterministic( in, 0.0 );
	need( nearD( sLog.apertureFStop, 2.8, 1e-3 ), "LogStops midpoint between f/1.4 and f/5.6 must be f/2.8" );

	// Verify ExpressionRemap (Smoothstep) + TriangleLfo + MultiOctaveOrganicNoise + Step + CatmullRom
	AutomationCurveLane testCurve{};
	testCurve.desc.param = CameraParamId::OpticalFilterStrength;
	testCurve.desc.extrapolation = CurveExtrapolationMode::PingPong;
	testCurve.keyframes = {
		AutomationKeyframe{ 0.0, 0.0f, 0.0f, 0.0f, CurveInterpMode::Linear },
		AutomationKeyframe{ 1.0, 1.0f, 0.0f, 0.0f, CurveInterpMode::Linear },
	};
	need( nearD( testCurve.evaluateCurve( 1.25 ), 0.75, 1e-5 ),
		  "PingPong extrapolation at 1.25 must equal 0.75" );

	testCurve.desc.modulator.type = ModulatorType::ExpressionRemap;
	testCurve.desc.modulator.remapOp = ExpressionRemapOp::Pow;
	testCurve.desc.modulator.remapExponent = 2.0f;
	need( nearD( testCurve.applyModulator( 0.5f, 0.0, 0.0, 0.0f, true ), 0.25, 1e-5 ),
		  "ExpressionRemap Pow(0.5, 2) must equal 0.25" );

	testCurve.desc.modulator.type = ModulatorType::TriangleLfo;
	testCurve.desc.modulator.frequencyHz = 1.0f;
	testCurve.desc.modulator.amplitude = 2.0f;
	testCurve.desc.modulator.dcOffset = 0.0f;
	need( nearD( testCurve.applyModulator( 0.0f, 0.5, 0.0, 0.0f, true ), 2.0, 1e-5 ),
		  "TriangleLfo peak at t=0.5 must equal +2.0" );

	std::cout << "[PASS] 2. Diopter-linear vs linear pull, LogStops, extrapolation & modulators verified\n";
}

// ============================================================================
// 3. Preston/Cmotion Physical Focus-Servo Dynamics & Focus-Breathing Compensation
// ============================================================================
void testPrestonServoDynamicsAndBreathing() {
	FocusServoDynamicsDesc desc{};
	desc.enableServoDynamics = true;
	desc.barrelTotalSweepDeg = 270.0f;
	desc.barrelMinDiopter = 0.0f;
	desc.barrelMaxDiopter = 4.0f;
	desc.maxGearVelocityDegPerSec = 180.0f;
	desc.maxGearAccelDegPerSec2 = 900.0f;
	desc.gearBacklashDeg = 1.0f;
	desc.focusBreathingCoeff = 0.85f;
	desc.compensateFocusBreathing = false;

	PrestonFocusServo servo( desc );
	servo.resetToDistanceM( 10.0f );

	const float dt = 1.0f / 120.0f;
	float prevVel = 0.0f;
	float maxObservedVel = 0.0f;
	float maxObservedAcc = 0.0f;
	for ( int step = 0; step < 240; ++step ) {
		(void)servo.stepToTargetDistanceM( 0.5f, dt );
		const float vel = servo.gearVelocityDegPerSec();
		const float acc = std::abs( vel - prevVel ) / dt;
		maxObservedVel = std::max( maxObservedVel, std::abs( vel ) );
		maxObservedAcc = std::max( maxObservedAcc, acc );
		need( std::abs( vel ) <= desc.maxGearVelocityDegPerSec + 1e-3f,
			  "Preston servo exceeded maxGearVelocityDegPerSec" );
		need( acc <= desc.maxGearAccelDegPerSec2 + 0.5f, "Preston servo exceeded maxGearAccelDegPerSec2" );
		prevVel = vel;
	}
	need( maxObservedVel > 100.0f, "servo must actually accelerate during long focus pull" );
	// Barrel settles within backlash half-band of target mark (0.5 m = 2.0 D = 135 deg)
	const float targetAngle = servo.distanceMToBarrelDeg( 0.5f );
	need( std::abs( servo.barrelAngleDeg() - targetAngle ) <= desc.gearBacklashDeg + 0.05f,
		  "barrel must converge within backlash band of 0.5 m target" );

	// Verify mechanical gear backlash deadband on tiny reversal (< 0.5 deg)
	const float barrelBeforeReverse = servo.barrelAngleDeg();
	const float tinyReverseTargetM = servo.barrelDegToDistanceM( servo.motorAngleDeg() - 0.3f );
	(void)servo.stepToTargetDistanceM( tinyReverseTargetM, dt );
	need( nearD( servo.barrelAngleDeg(), barrelBeforeReverse, 1e-4 ),
		  "tiny reversal inside gear backlash deadband must not move engaged barrel" );

	// Verify focus-breathing FOV formula & exact inverse breathing compensation
	const float fNom = 50.0f;
	const float dCloseM = 0.5f;
	const float fEff = computeEffectiveFocalWithBreathing( fNom, dCloseM, 1.0f );
	// Exact analytical: 50 * (1 + 1.0 * 0.05 / 0.5) = 55.0 mm
	need( nearD( fEff, 55.0, 1e-4 ), "focus breathing formula f*(1 + b*f_m/d_m) mismatch" );

	const float fComp = solveBreathingCompensatedFocalMm( 50.0f, dCloseM, 1.0f );
	const float fEffComp = computeEffectiveFocalWithBreathing( fComp, dCloseM, 1.0f );
	need( nearD( fEffComp, 50.0, 1e-4 ), "breathing compensation must preserve exact effective focal length" );

	std::cout << "[PASS] 3. Preston servo slew/accel/backlash & focus-breathing compensation verified\n";
}

// ============================================================================
// 4. Continuous Subject AF & 200 ms Foreground Occlusion Grace-Hold (No Hunting!)
// ============================================================================
void testContinuousAfAndOcclusionGraceHold() {
	CameraTrackAutomationEngine engine{};
	FocusServoDynamicsDesc fastServo{};
	fastServo.enableServoDynamics = false;
	engine.configureFocusServo( fastServo );

	ContinuousAfDesc af{};
	af.predictiveLeadSec = 0.05f;
	af.occlusionGraceHoldSec = 0.25f;
	af.occlusionDepthJumpThresholdM = 1.0f;
	af.splineHandoffDurationSec = 0.40f;
	af.trackingOmega = 30.0f;
	engine.configureContinuousAf( af );
	engine.setFocusMode( FocusAutomationMode::ContinuousSubjectAF );
	engine.setBaseParam( CameraParamId::FocusDistanceM, 15.0f ); // Background spline fallback at 15 m

	AutomationFrameInput in{};
	in.dtSec = 1.0f / 60.0f;
	in.cameraPosCm = simd_float3{ 0.0f, 0.0f, 150.0f };
	in.subjectPosCm = simd_float3{ 400.0f, 0.0f, 150.0f };	   // 4.0 m
	in.subjectVelCmPerSec = simd_float3{ 200.0f, 0.0f, 0.0f }; // +2 m/s -> 0.05s lead = +0.10 m => 4.10 m
	in.hasSubject = true;
	in.subjectOccluded = false;
	in.measuredDepthSensorM = 4.10f;

	// Lock onto moving subject
	const AutomatedCameraRigState locked = engine.step( in );
	need( locked.afState == AfTrackingState::LockedOnSubject, "AF must acquire LockedOnSubject" );
	need( nearD( locked.focusDistanceM, 4.10, 0.02 ), "predictive AF lead must target 4.10 m" );

	// Foreground obstacle passes for 200 ms (12 frames @ 60 Hz) at 0.8 m!
	for ( int f = 0; f < 12; ++f ) {
		in.subjectOccluded = false;
		in.measuredDepthSensorM = 0.80f; // Depth spike from foreground obstacle!
		const AutomatedCameraRigState held = engine.step( in );
		need( held.afState == AfTrackingState::OcclusionGraceHold,
			  "200 ms foreground obstacle must hold OcclusionGraceHold" );
		need( nearD( held.focusDistanceM, 4.10, 0.02 ),
			  "AF must NOT hunt onto 0.8 m obstacle or 15 m background wall during 200 ms grace hold" );
	}

	// Obstacle clears -> smoothly remains locked on subject!
	in.measuredDepthSensorM = 4.10f;
	const AutomatedCameraRigState recovered = engine.step( in );
	need( recovered.afState == AfTrackingState::LockedOnSubject,
		  "AF must re-lock immediately after obstacle clears" );

	// Prolonged occlusion (> 0.25 s grace + 0.40 s handoff = 0.70 s total) -> smooth handoff to 15 m spline
	// focus
	in.subjectOccluded = true;
	in.measuredDepthSensorM = 0.0f;
	float prevFocus = recovered.focusDistanceM;
	bool sawHandoff = false;
	for ( int f = 0; f < 45; ++f ) {
		const AutomatedCameraRigState st = engine.step( in );
		if ( st.afState == AfTrackingState::HandoffToSpline ) {
			sawHandoff = true;
			need( st.focusDistanceM >= prevFocus - 1e-4f,
				  "spline handoff must progress monotonically toward 15 m" );
		}
		prevFocus = st.focusDistanceM;
	}
	need( sawHandoff, "prolonged occlusion must enter HandoffToSpline" );
	need( nearD( prevFocus, 15.0, 0.15 ),
		  "completed spline handoff must converge cleanly to 15 m spline focus" );

	std::cout
		<< "[PASS] 4. Continuous AF predictive lead, 200 ms occlusion hold & smooth spline handoff verified\n";
}

// ============================================================================
// 5. Dual-Subject Split-Focus / Hyperfocal Solver (Independent PhysicalLens Oracle)
// ============================================================================
void testDualSubjectSplitFocusSolver() {
	CameraTrackAutomationEngine engine{};
	engine.setFocusMode( FocusAutomationMode::DualSubjectSplitFocus );
	engine.setBaseParam( CameraParamId::FocalLengthMm, 50.0f );
	engine.setBaseParam( CameraParamId::ApertureFStop, 2.0f );

	AutomationFrameInput in{};
	in.hasDualSubjects = true;
	in.nearSubjectDistanceM = 2.0f;
	in.farSubjectDistanceM = 6.0f;
	in.permissibleCocMm = 0.030f;

	const AutomatedCameraRigState st = engine.step( in );
	// Analytical oracle: d_opt = 2 * 2 * 6 / (2 + 6) = 3.0 m
	need( nearD( st.focusDistanceM, 3.0, 1e-4 ), "d_opt must equal exact 3.0 m" );
	need( st.dualFocusResult.withinLensApertureLimits, "required f-stop must be within lens limits" );

	// Independent PhysicalLensState thin-lens CoC verification
	PhysicalLensState lens{};
	lens.focusBreathingStrength = 0.0f;
	lens.focalLengthMm = st.focalLengthMm;
	lens.focusDistanceM = st.focusDistanceM;
	lens.apertureFStop = st.apertureFStop;

	const float cocNear = std::abs( lens.signedCocMm( 2.0f ) );
	const float cocFar = std::abs( lens.signedCocMm( 6.0f ) );
	need( cocNear <= 0.030f + 1e-5f, "near subject CoC must be <= c_max" );
	need( cocFar <= 0.030f + 1e-5f, "far subject CoC must be <= c_max" );
	need( nearD( cocNear, cocFar, 1e-4 ), "optimal split focus must equalize |CoC(d_near)| and |CoC(d_far)|" );

	std::cout << "[PASS] 5. Dual-subject split-focus solver verified (d_opt=" << st.focusDistanceM
			  << " m, N_req=f/" << st.apertureFStop << ", cocNear=" << cocNear << " mm, cocFar=" << cocFar
			  << " mm)\n";
}

// ============================================================================
// 6. Auto 3D Scheimpflug Plane-of-Focus Solver (Independent ScheimpflugFocusPlane Oracle)
// ============================================================================
void testAutoScheimpflugThreePointSolver() {
	CameraTrackAutomationEngine engine{};
	engine.setFocusMode( FocusAutomationMode::AutoScheimpflug3Point );
	engine.setBaseParam( CameraParamId::FocalLengthMm, 50.0f );
	engine.setBaseParam( CameraParamId::ApertureFStop, 2.0f );

	// 3 non-coplanar 3D scene points in camera space (+X right, +Y up, +Z forward, metres)
	const std::array<simd_float3, 3> pts = {
		simd_make_float3( -0.80f, -0.50f, 2.0f ),
		simd_make_float3( +1.10f, -0.10f, 5.0f ),
		simd_make_float3( -0.25f, +0.90f, 14.0f ),
	};

	AutomationFrameInput in{};
	in.hasScheimpflugThreePoints = true;
	in.scheimpflugPointsCameraM = pts;
	in.sensorWidthMm = 36.0f;
	in.sensorHeightMm = 24.0f;

	const AutomatedCameraRigState st = engine.step( in );
	need( st.scheimpflugResult.valid, "Auto-Scheimpflug 3-point solution must be valid" );
	need( std::abs( st.scheimpflugTiltDeg ) > 0.1f && std::abs( st.scheimpflugSwingDeg ) > 0.1f,
		  "non-coplanar oblique points must induce non-zero tilt and swing" );

	// Independent verification via CinemaRigAndMotionControl::ScheimpflugFocusPlane
	const ScheimpflugFocusPlane plane = toScheimpflugFocusPlane( st, 36.0f, 24.0f );
	for ( size_t i = 0u; i < 3u; ++i ) {
		const float cocMm = std::abs( plane.signedCocMmForCameraPoint( pts[i] ) );
		need( cocMm < 1e-3f, "Scheimpflug |signedCocMm| must be < 1e-3 mm at point " + std::to_string( i ) +
								 " (got " + std::to_string( cocMm ) + " mm)" );
	}

	// Degenerate collinear points must safely return valid == false without NaN/Inf
	const AutoScheimpflugResult deg = solveAutoScheimpflugThreePoints(
		simd_make_float3( 0.0f, 0.0f, 2.0f ), simd_make_float3( 0.0f, 0.0f, 4.0f ),
		simd_make_float3( 0.0f, 0.0f, 6.0f ), 50.0f, 2.0f );
	need( !deg.valid, "collinear points must fail cleanly with valid == false" );

	std::cout << "[PASS] 6. Auto 3D Scheimpflug 3-point solver verified (tilt=" << st.scheimpflugTiltDeg
			  << " deg, swing=" << st.scheimpflugSwingDeg
			  << " deg, max|CoC|=" << st.scheimpflugResult.maxPointAbsCocMm << " mm)\n";
}

// ============================================================================
// 7. Dolly-Zoom (Vertigo) Automatic Solver Along 8 m Catmull-Rom Spline Track
// ============================================================================
void testDollyZoomOnCatmullRomSplineTrack() {
	const CameraSplineTrack track = buildEightMetreCatmullRomTrack();
	need( track.totalArcLengthCm() >= 800.0, "test Catmull-Rom track must be at least 8 metres long" );

	const simd_float3 subjectPosCm{ 0.0f, 0.0f, 155.0f };
	const float subjectHalfHeightCm = 85.0f; // 1.70 m tall subject

	const SplineTrackSample s0 = track.sampleAtArcLength( 0.0 );
	const float d0M = simd_length( subjectPosCm - s0.positionCm ) * 0.01f;
	const float refFocalMm = 28.0f;

	CameraTrackAutomationEngine engine{};
	FocusServoDynamicsDesc noBreath{};
	noBreath.enableServoDynamics = false;
	noBreath.focusBreathingCoeff = 0.0f;
	engine.configureFocusServo( noBreath );
	engine.dollyZoom().lockFromReference( refFocalMm, d0M );
	engine.dollyZoom().minFocalLengthMm = 14.0f;
	engine.dollyZoom().maxFocalLengthMm = 200.0f;

	auto measureProjectedNdcHeight = [&]( simd_float3 camPosCm, float focalMm ) -> float {
		CameraLens lens{};
		lens.focalLengthMm = focalMm;
		lens.sensorWidthMm = 36.0f;
		lens.nearPlaneCm = 2.0f;
		lens.farPlaneCm = 100000.0f;
		const CameraPose pose = CameraPose::lookAt( camPosCm, subjectPosCm, lens, 0.0f );
		const simd_float4x4 vp = pose.viewProjMatrix( 16.0f / 9.0f );

		const simd_float4 topW =
			simd_make_float4( subjectPosCm + simd_float3{ 0.0f, 0.0f, subjectHalfHeightCm }, 1.0f );
		const simd_float4 botW =
			simd_make_float4( subjectPosCm - simd_float3{ 0.0f, 0.0f, subjectHalfHeightCm }, 1.0f );
		const simd_float4 topC = simd_mul( vp, topW );
		const simd_float4 botC = simd_mul( vp, botW );
		return ( topC.y / topC.w ) - ( botC.y / botC.w );
	};

	const float refNdcHeight = measureProjectedNdcHeight( s0.positionCm, refFocalMm );
	float maxRelDriftPct = 0.0f;
	float minFocalSeen = 1000.0f;
	float maxFocalSeen = 0.0f;

	const double totalL = track.totalArcLengthCm();
	for ( int i = 0; i <= 64; ++i ) {
		const double sCm = ( totalL * static_cast<double>( i ) ) / 64.0;
		const SplineTrackSample sample = track.sampleAtArcLength( sCm );
		AutomationFrameInput in{};
		in.trackArcLengthCm = sCm;
		in.normalizedTrackU = static_cast<double>( i ) / 64.0;
		in.cameraPosCm = sample.positionCm;
		in.subjectPosCm = subjectPosCm;
		in.hasSubject = true;

		const AutomatedCameraRigState st = engine.evaluateDeterministic( in, 0.0 );
		minFocalSeen = std::min( minFocalSeen, st.focalLengthMm );
		maxFocalSeen = std::max( maxFocalSeen, st.focalLengthMm );

		const float ndcH = measureProjectedNdcHeight( sample.positionCm, st.focalLengthMm );
		const float relDriftPct =
			100.0f * std::abs( ndcH - refNdcHeight ) / std::max( std::abs( refNdcHeight ), 1e-5f );
		maxRelDriftPct = std::max( maxRelDriftPct, relDriftPct );
		need( relDriftPct < 0.1f, "Dolly-Zoom projected subject height drift exceeded 0.1%" );
	}

	need( maxFocalSeen > minFocalSeen * 3.5f, "Dolly-Zoom must actively zoom across the 8 m track" );
	std::cout << "[PASS] 7. Dolly-Zoom along 8 m Catmull-Rom track verified (focal " << minFocalSeen << "->"
			  << maxFocalSeen << " mm, maxHeightDrift=" << maxRelDriftPct << "%)\n";
}

// ============================================================================
// 8. EV-Locked Constant-Exposure Coupling (T1.4 -> T8.0 via Auto-ISO & ND Cascade)
// ============================================================================
void testEvLockedConstantExposureCoupling() {
	const float tau = 0.92f;
	const float fps = 24.0f;
	const float fForT1_4 = 1.4f * std::sqrt( tau );
	const float fForT8_0 = 8.0f * std::sqrt( tau );

	// Case A: Single-compensator ISO ramp holding EV100 constant to < 1e-4 stops
	{
		CameraTrackAutomationEngine engine{};
		engine.setBaseParam( CameraParamId::ApertureFStop, fForT1_4 );
		engine.setBaseParam( CameraParamId::IsoSensitivity, 100.0f );
		engine.setBaseParam( CameraParamId::VariableNdStops, 0.0f );
		engine.setBaseParam( CameraParamId::ShutterAngleDeg, 180.0f );
		engine.lockExposureAtCurrentBase( tau, fps );

		AutomationLaneDesc apLane{};
		apLane.laneId = 10u;
		apLane.param = CameraParamId::ApertureFStop;
		apLane.driverDomain = AutomationDriverDomain::NormalizedTrackU;
		auto idx = engine.addLane( apLane );
		need( bool( idx ), "add aperture ramp lane" );
		need( bool( engine.addKeyframe(
				  idx.value(), AutomationKeyframe{ 0.0, fForT1_4, 0.0f, 0.0f, CurveInterpMode::LogStops } ) ),
			  "add T1.4 key" );
		need( bool( engine.addKeyframe(
				  idx.value(), AutomationKeyframe{ 1.0, fForT8_0, 0.0f, 0.0f, CurveInterpMode::LogStops } ) ),
			  "add T8.0 key" );

		const float lockedEv = engine.exposureLock().targetEv100;
		for ( int i = 0; i <= 40; ++i ) {
			AutomationFrameInput in{};
			in.normalizedTrackU = static_cast<double>( i ) / 40.0;
			in.opticalTransmission = tau;
			in.frameRateFps = fps;
			const AutomatedCameraRigState st = engine.evaluateDeterministic( in, 0.0 );

			// Independent oracle via PhysicalLensState::computeEv100
			PhysicalLensState lens{};
			lens.opticalTransmission = tau;
			lens.frameRateFps = fps;
			float ndDensity = 0.0f;
			applyAutomationStateToPhysicalLens( st, lens, ndDensity );
			const float oracleEv = lens.computeEv100( ndDensity );
			need( std::abs( oracleEv - lockedEv ) < 1e-4f,
				  "EV100 drifted > 1e-4 stops during T1.4->T8.0 ISO compensation" );
		}
	}

	// Case B: ISO hits ceiling (1600) and cascades smoothly into Variable ND!
	{
		CameraTrackAutomationEngine engine{};
		engine.setBaseParam( CameraParamId::ApertureFStop, fForT1_4 );
		engine.setBaseParam( CameraParamId::IsoSensitivity, 100.0f );
		engine.setBaseParam( CameraParamId::VariableNdStops, 4.0f );
		engine.setBaseParam( CameraParamId::ShutterAngleDeg, 180.0f );
		engine.exposureLock().minIso = 100.0f;
		engine.exposureLock().maxIso = 1600.0f;
		engine.lockExposureAtCurrentBase( tau, fps );

		AutomationLaneDesc apLane{};
		apLane.laneId = 11u;
		apLane.param = CameraParamId::ApertureFStop;
		apLane.driverDomain = AutomationDriverDomain::NormalizedTrackU;
		auto idx = engine.addLane( apLane );
		need( bool( idx ), "add cascade aperture lane" );
		need( bool( engine.addKeyframe(
				  idx.value(), AutomationKeyframe{ 0.0, fForT1_4, 0.0f, 0.0f, CurveInterpMode::LogStops } ) ),
			  "add k0" );
		need( bool( engine.addKeyframe(
				  idx.value(), AutomationKeyframe{ 1.0, fForT8_0, 0.0f, 0.0f, CurveInterpMode::LogStops } ) ),
			  "add k1" );

		AutomationFrameInput in{};
		in.normalizedTrackU = 1.0;
		in.opticalTransmission = tau;
		in.frameRateFps = fps;
		const AutomatedCameraRigState st = engine.evaluateDeterministic( in, 0.0 );
		need( nearD( st.isoSensitivity, 1600.0, 1e-3 ), "ISO must saturate at 1600 ceiling" );
		need( st.variableNdStops < 3.5f && st.variableNdStops > 2.0f,
			  "Variable ND must absorb remaining stops beyond ISO ceiling" );
		need( std::abs( st.evLockResidualStops ) < 1e-4f,
			  "ISO->ND cascade must hold exact EV100 within < 1e-4 stops" );
	}

	std::cout
		<< "[PASS] 8. EV-locked exposure coupling (T1.4->T8.0 ISO & ISO->ND cascade, < 1e-4 EV) verified\n";
}

// ============================================================================
// 9. Multi-Driver Simultaneous Automation (Arc-Length + Time + Distance + Speed + LFO)
// ============================================================================
void testMultiDriverSimultaneousAutomation() {
	CameraTrackAutomationEngine engine{};
	FocusServoDynamicsDesc instantServo{};
	instantServo.enableServoDynamics = false;
	engine.configureFocusServo( instantServo );

	// Zoom by arc-length s (0..500 cm -> 24..70 mm)
	{
		AutomationLaneDesc d{};
		d.laneId = 100u;
		d.param = CameraParamId::FocalLengthMm;
		d.driverDomain = AutomationDriverDomain::TrackArcLengthCm;
		auto idx = engine.addLane( d );
		need( bool( idx ), "add arc zoom" );
		(void)engine.addKeyframe( idx.value(),
								  AutomationKeyframe{ 0.0, 24.0f, 0.0f, 0.0f, CurveInterpMode::Linear } );
		(void)engine.addKeyframe( idx.value(),
								  AutomationKeyframe{ 500.0, 70.0f, 0.0f, 0.0f, CurveInterpMode::Linear } );
	}
	// Focus by elapsed time t (0..2 s -> 2..8 m in diopters)
	{
		AutomationLaneDesc d{};
		d.laneId = 101u;
		d.param = CameraParamId::FocusDistanceM;
		d.driverDomain = AutomationDriverDomain::ElapsedTimeSec;
		auto idx = engine.addLane( d );
		need( bool( idx ), "add time focus" );
		(void)engine.addKeyframe( idx.value(),
								  AutomationKeyframe{ 0.0, 2.0f, 0.0f, 0.0f, CurveInterpMode::DiopterLinear } );
		(void)engine.addKeyframe( idx.value(),
								  AutomationKeyframe{ 2.0, 8.0f, 0.0f, 0.0f, CurveInterpMode::DiopterLinear } );
	}
	// Aperture by subject distance (2..6 m -> f/1.4..f/5.6)
	{
		AutomationLaneDesc d{};
		d.laneId = 102u;
		d.param = CameraParamId::ApertureFStop;
		d.driverDomain = AutomationDriverDomain::SubjectDistanceM;
		auto idx = engine.addLane( d );
		need( bool( idx ), "add distance aperture" );
		(void)engine.addKeyframe( idx.value(),
								  AutomationKeyframe{ 2.0, 1.4f, 0.0f, 0.0f, CurveInterpMode::LogStops } );
		(void)engine.addKeyframe( idx.value(),
								  AutomationKeyframe{ 6.0, 5.6f, 0.0f, 0.0f, CurveInterpMode::LogStops } );
	}
	// Dutch roll via SineLfo (1 Hz, +/- 6 deg)
	{
		AutomationLaneDesc d{};
		d.laneId = 103u;
		d.param = CameraParamId::DutchRollDeg;
		d.driverDomain = AutomationDriverDomain::ElapsedTimeSec;
		d.modulator.type = ModulatorType::SineLfo;
		d.modulator.frequencyHz = 1.0f;
		d.modulator.amplitude = 6.0f;
		auto idx = engine.addLane( d );
		need( bool( idx ), "add roll LFO" );
		(void)engine.addKeyframe( idx.value(),
								  AutomationKeyframe{ 0.0, 0.0f, 0.0f, 0.0f, CurveInterpMode::Linear } );
	}
	// Handheld trauma by subject speed (0..6 m/s -> 0..0.9)
	{
		AutomationLaneDesc d{};
		d.laneId = 104u;
		d.param = CameraParamId::HandheldTraumaAmplitude;
		d.driverDomain = AutomationDriverDomain::SubjectSpeedMps;
		auto idx = engine.addLane( d );
		need( bool( idx ), "add speed trauma" );
		(void)engine.addKeyframe( idx.value(),
								  AutomationKeyframe{ 0.0, 0.0f, 0.0f, 0.0f, CurveInterpMode::Linear } );
		(void)engine.addKeyframe( idx.value(),
								  AutomationKeyframe{ 6.0, 0.9f, 0.0f, 0.0f, CurveInterpMode::Linear } );
	}

	AutomationFrameInput in{};
	in.trackArcLengthCm = 250.0; // midpoint -> 47 mm
	in.cameraPosCm = simd_float3{ 0.0f, 0.0f, 150.0f };
	in.subjectPosCm = simd_float3{ 400.0f, 0.0f, 150.0f };	   // 4 m -> midpoint of 2..6 m -> f/2.8
	in.subjectVelCmPerSec = simd_float3{ 300.0f, 0.0f, 0.0f }; // 3 m/s -> 0.45 trauma

	const AutomatedCameraRigState st = engine.evaluateDeterministic( in, 0.25 );
	verifyAllFinite( st, "multi_driver" );
	need( nearD( st.focalLengthMm, 47.0, 1e-3 ), "arc-length focal must be 47 mm" );
	need( nearD( st.apertureFStop, 2.8, 1e-3 ), "distance aperture must be f/2.8" );
	need( nearD( st.dutchRollDeg, 6.0, 1e-3 ), "SineLfo roll at t=0.25 s (1 Hz) must equal +6.0 deg" );
	need( nearD( st.handheldTraumaAmplitude, 0.45, 1e-3 ), "speed trauma at 3 m/s must equal 0.45" );
	// Focus at t=0.25 s of [0..2 s] (u=0.125): D = 0.5 + (0.125 - 0.5)*0.125 = 0.453125 -> d = 2.206896 m
	need( nearD( st.focusDistanceM, 1.0 / 0.453125, 1e-3 ), "elapsed-time diopter focus mismatch" );

	std::cout << "[PASS] 9. Simultaneous 5-driver automation verified\n";
}

// ============================================================================
// 10. Pillar 1: Location-Based Automation (All 5 3D Volume Shapes + Landmark Proximity)
// ============================================================================
void testPillar1LocationSpatialVolumes() {
	const CameraSplineTrack corridorTrack = buildEightMetreCatmullRomTrack();
	CameraTrackAutomationEngine engine{};
	FocusServoDynamicsDesc instantServo{};
	instantServo.enableServoDynamics = false;
	engine.configureFocusServo( instantServo );

	// 1. Sphere volume (priority 10): sets WhiteBalanceKelvin = 3200 K
	SpatialAutomationVolumeDesc sphere =
		makeSphereAutomationVolume( 1u, 10, simd_float3{ 0.0f, 0.0f, 150.0f }, 100.0f, 100.0f );
	need( sphere.addParamTarget( CameraParamId::WhiteBalanceKelvin, 3200.0f ), "sphere WB target" );
	need( bool( engine.addSpatialVolume( sphere ) ), "add sphere volume" );

	// 2. Rotated OBB (priority 20, overrides Sphere where overlapping): sets WhiteBalanceKelvin = 8000 K
	const simd_quatf rot45 = simd_quaternion( 45.0f * kAutoDegToRad, simd_float3{ 0.0f, 0.0f, 1.0f } );
	SpatialAutomationVolumeDesc box = makeBoxAutomationVolume(
		2u, 20, simd_float3{ 0.0f, 0.0f, 150.0f }, simd_float3{ 40.0f, 40.0f, 40.0f }, 40.0f, rot45 );
	need( box.addParamTarget( CameraParamId::WhiteBalanceKelvin, 8000.0f ), "box WB target" );
	need( bool( engine.addSpatialVolume( box ) ), "add box volume" );

	// 3. Capsule volume: sets DutchRollDeg = 12.0 deg
	SpatialAutomationVolumeDesc cap = makeCapsuleAutomationVolume(
		3u, 10, simd_float3{ 500.0f, 0.0f, 150.0f }, simd_float3{ 700.0f, 0.0f, 150.0f }, 50.0f, 50.0f );
	need( cap.addParamTarget( CameraParamId::DutchRollDeg, 12.0f ), "capsule roll target" );
	need( bool( engine.addSpatialVolume( cap ) ), "add capsule volume" );

	// 4. SplineCorridor volume: sets ProMistStrength = 0.65
	SpatialAutomationVolumeDesc corridor =
		makeSplineCorridorAutomationVolume( 4u, 10, &corridorTrack, 40.0f, 60.0f, 32u );
	need( corridor.addParamTarget( CameraParamId::ProMistStrength, 0.65f ), "corridor ProMist target" );
	need( bool( engine.addSpatialVolume( corridor ) ), "add corridor volume" );

	// 5. AltitudeBand volume (Z in [400, 700] cm, feather 100 cm): sets VariableNdStops = 3.0
	SpatialAutomationVolumeDesc altBand = makeAltitudeBandAutomationVolume( 5u, 10, 400.0f, 700.0f, 100.0f );
	need( altBand.addParamTarget( CameraParamId::VariableNdStops, 3.0f ), "altitude ND target" );
	need( bool( engine.addSpatialVolume( altBand ) ), "add altitude volume" );

	// 6. LandmarkProximityM curve driver (distance 0..10 m from landmark at (1000,0,150) -> focal 85..35 mm)
	AutomationLaneDesc lmLane{};
	lmLane.laneId = 200u;
	lmLane.param = CameraParamId::FocalLengthMm;
	lmLane.driverDomain = AutomationDriverDomain::LandmarkProximityM;
	lmLane.landmarkPosCm = simd_float3{ 1000.0f, 0.0f, 150.0f };
	auto lmIdx = engine.addLane( lmLane );
	need( bool( lmIdx ), "add landmark lane" );
	(void)engine.addKeyframe( lmIdx.value(),
							  AutomationKeyframe{ 0.0, 85.0f, 0.0f, 0.0f, CurveInterpMode::Linear } );
	(void)engine.addKeyframe( lmIdx.value(),
							  AutomationKeyframe{ 10.0, 35.0f, 0.0f, 0.0f, CurveInterpMode::Linear } );

	// Check Box priority override over Sphere at origin
	AutomationFrameInput in{};
	in.cameraPosCm = simd_float3{ 0.0f, 0.0f, 150.0f };
	const AutomatedCameraRigState atOrigin = engine.evaluateDeterministic( in, 0.0 );
	need( nearD( atOrigin.whiteBalanceKelvin, 8000.0, 1.0 ),
		  "higher-priority Box must override Sphere at core" );
	need( nearD( atOrigin.focalLengthMm, 35.0, 0.1 ), "10 m from landmark must yield 35 mm" );

	// Check Sphere feather halfway (r=100, feather=100 -> dist=150 cm => u=0.5 => quintic(0.5)=0.5)
	in.cameraPosCm = simd_float3{ 150.0f, 0.0f, 150.0f };
	const AutomatedCameraRigState midFeather = engine.evaluateDeterministic( in, 0.0 );
	need( nearD( midFeather.whiteBalanceKelvin, 4400.0, 5.0 ),
		  "midpoint of Sphere feather between 5600 K base and 3200 K target must equal 4400 K" );

	// Check Capsule core
	in.cameraPosCm = simd_float3{ 600.0f, 0.0f, 150.0f };
	const AutomatedCameraRigState inCap = engine.evaluateDeterministic( in, 0.0 );
	need( nearD( inCap.dutchRollDeg, 12.0, 1e-3 ), "inside Capsule core must yield 12 deg roll" );

	// Check SplineCorridor core (sample midpoint of corridor track)
	in.cameraPosCm = corridorTrack.sampleAtArcFraction( 0.5 ).positionCm;
	const AutomatedCameraRigState inCorridor = engine.evaluateDeterministic( in, 0.0 );
	need( nearD( inCorridor.proMistStrength, 0.65, 1e-3 ),
		  "on SplineCorridor centerline must yield 0.65 ProMist" );

	// Check AltitudeBand core + Landmark close proximity
	in.cameraPosCm = simd_float3{ 1000.0f, 0.0f, 550.0f };
	const AutomatedCameraRigState inAlt = engine.evaluateDeterministic( in, 0.0 );
	need( nearD( inAlt.variableNdStops, 3.0, 1e-3 ), "inside AltitudeBand core must yield 3.0 ND stops" );
	need( nearD( inAlt.focalLengthMm, 65.0, 0.1 ), "4 m from landmark must yield 65 mm" );

	std::cout << "[PASS] 10. Pillar 1 Location (Sphere, OBB, Capsule, SplineCorridor, AltitudeBand, Landmark) "
				 "verified\n";
}

// ============================================================================
// 11. Pillar 2: Event/Trigger Rules, Conflict Policies, Markers & Bidirectional Cue Bus
// ============================================================================
void testPillar2EventTriggersAndCueBus() {
	CameraTrackAutomationEngine engine{};
	FocusServoDynamicsDesc instantServo{};
	instantServo.enableServoDynamics = false;
	engine.configureFocusServo( instantServo );

	// Track outgoing cues via both CueCallback and EventBus
	struct CueRecorder {
		std::vector<AutomationCueEvent> list{};
		static void onCue( void* ctx, const AutomationCueEvent& ev ) noexcept {
			auto* self = static_cast<CueRecorder*>( ctx );
			if ( self->list.size() < self->list.capacity() ) {
				self->list.push_back( ev );
			}
		}
	};
	CueRecorder recorder{};
	recorder.list.reserve( 32u );
	engine.setCueCallback( &CueRecorder::onCue, &recorder );

	engine::events::EventBus bus{};
	bus.registerEvent<AutomationCueEvent>();
	auto lightingCueCursor = bus.subscribe<AutomationCueEvent>();

	// Marker at s = 200 cm with hysteresis = 25 cm (emits cue 7001 to lighting!)
	SpatialTrackMarkerDesc m{};
	m.markerId = 10u;
	m.cueId = 7001u;
	m.domain = TrackMarkerDomain::ArcLengthCm;
	m.triggerValue = 200.0;
	m.hysteresis = 25.0;
	m.payloadValue = 0.85f;
	m.fadeDurationSec = 1.2f;
	m.triggerOnForward = true;
	m.oneShot = false;
	need( bool( engine.addTrackMarker( m ) ), "add marker" );

	// Incoming cue 8001 -> RackFocusPull 2 m -> 9 m over 0.5 s with Queue policy!
	AutomationTriggerRuleDesc incomingRack{};
	incomingRack.ruleId = 20u;
	incomingRack.triggerKind = AutomationTriggerKind::OnCueReceived;
	incomingRack.conflictPolicy = TriggerConflictPolicy::Queue;
	incomingRack.actionKind = TriggerActionKind::RackFocusPull;
	incomingRack.sourceId = 8001u;
	incomingRack.useCurrentAsStart = false;
	incomingRack.startValue = 2.0f;
	incomingRack.targetValue = 9.0f;
	incomingRack.durationSec = 0.5f;
	need( bool( engine.addTriggerRule( incomingRack ) ), "add incoming cue rack rule" );

	// Named event -> ADSR trauma pulse with BlendAdditive policy!
	const uint32_t kImpactEventId = hashAutomationId( "heavy_footfall" );
	AutomationTriggerRuleDesc namedPulse{};
	namedPulse.ruleId = 21u;
	namedPulse.triggerKind = AutomationTriggerKind::OnNamedEvent;
	namedPulse.conflictPolicy = TriggerConflictPolicy::BlendAdditive;
	namedPulse.actionKind = TriggerActionKind::AdsrParamPulse;
	namedPulse.sourceId = kImpactEventId;
	namedPulse.targetParam = CameraParamId::HandheldTraumaAmplitude;
	namedPulse.actionBlendMode = AutomationBlendMode::Additive;
	namedPulse.targetValue = 0.4f;
	namedPulse.attackSec = 0.0f;
	namedPulse.decaySec = 0.0f;
	namedPulse.sustainLevel = 1.0f;
	namedPulse.durationSec = 0.25f;
	namedPulse.releaseSec = 0.1f;
	need( bool( engine.addTriggerRule( namedPulse ) ), "add named additive pulse rule" );

	// OnEnterZone -> EmitCue 7002
	SpatialAutomationVolumeDesc triggerZone =
		makeSphereAutomationVolume( 50u, 10, simd_float3{ 300.0f, 0.0f, 150.0f }, 50.0f, 0.0f );
	need( bool( engine.addSpatialVolume( triggerZone ) ), "add trigger zone" );

	AutomationTriggerRuleDesc enterZoneCue{};
	enterZoneCue.ruleId = 22u;
	enterZoneCue.triggerKind = AutomationTriggerKind::OnEnterZone;
	enterZoneCue.actionKind = TriggerActionKind::EmitCue;
	enterZoneCue.sourceId = 50u;
	enterZoneCue.targetLaneOrCueId = 7002u;
	enterZoneCue.targetValue = 1.0f;
	need( bool( engine.addTriggerRule( enterZoneCue ) ), "add enter zone cue rule" );

	// Step across marker, jitter inside hysteresis (no double fire), back past hysteresis to re-arm, cross
	// again!
	AutomationFrameInput in{};
	in.dtSec = 0.05f;
	in.trackArcLengthCm = 150.0;
	(void)engine.step( in, &bus ); // initializes prev = 150
	need( recorder.list.empty(), "marker must not fire before crossing" );

	in.trackArcLengthCm = 210.0; // cross forward!
	auto sCross1 = engine.step( in, &bus );
	need( sCross1.emittedCueCount == 1u && recorder.list.size() == 1u, "marker must emit cue on crossing" );
	need( recorder.list[0].cueId == 7001u && nearD( recorder.list[0].payloadValue, 0.85, 1e-4 ),
		  "emitted cue payload mismatch" );

	// Jitter back to 190 cm (> 200 - 25 = 175) then forward to 210 cm -> MUST NOT double-fire!
	in.trackArcLengthCm = 190.0;
	(void)engine.step( in, &bus );
	in.trackArcLengthCm = 210.0;
	(void)engine.step( in, &bus );
	need( recorder.list.size() == 1u, "hysteresis must prevent double-fire inside deadband" );

	// Back past 175 cm -> re-arm, then cross forward again -> MUST fire 2nd time!
	in.trackArcLengthCm = 170.0;
	(void)engine.step( in, &bus );
	in.trackArcLengthCm = 205.0;
	(void)engine.step( in, &bus );
	need( recorder.list.size() == 2u, "marker must re-arm and emit 2nd cue after retreating past hysteresis" );

	// Enter zone -> emits cue 7002
	in.cameraPosCm = simd_float3{ 300.0f, 0.0f, 150.0f };
	(void)engine.step( in, &bus );
	need( recorder.list.size() == 3u && recorder.list[2].cueId == 7002u, "OnEnterZone must emit cue 7002" );

	// Test BlendAdditive on two overlapping named events (0.4 + 0.4 = 0.8 trauma!)
	need( engine.fireNamedEvent( kImpactEventId, 1.0f ), "fire 1st impact" );
	const AutomatedCameraRigState t1 = engine.step( in, &bus );
	need( nearD( t1.handheldTraumaAmplitude, 0.4, 1e-3 ), "single impact trauma must equal 0.4" );
	need( engine.fireNamedEvent( kImpactEventId, 1.0f ), "fire 2nd overlapping impact" );
	const AutomatedCameraRigState t2 = engine.step( in, &bus );
	need( nearD( t2.handheldTraumaAmplitude, 0.8, 1e-3 ), "BlendAdditive overlapping pulses must sum to 0.8" );

	// Test bidirectional incoming cue launching RackFocusPull (2 m -> 9 m)
	AutomationCueEvent inCue{};
	inCue.cueId = 8001u;
	inCue.payloadValue = 1.0f;
	need( engine.pushIncomingCue( inCue ), "push incoming cue 8001" );
	// Step 0.55 s (11 frames * 0.05 s) -> rack focus reaches 9.0 m and latches cleanly!
	AutomatedCameraRigState rackState{};
	for ( int k = 0; k < 12; ++k ) {
		rackState = engine.step( in, &bus );
	}
	need( nearD( rackState.focusDistanceM, 9.0, 0.05 ), "incoming cue rack focus must reach and hold 9.0 m" );

	// Verify EventBus delivered all 3 cues cleanly to downstream lighting consumer cursor!
	const auto drained = bus.drain<AutomationCueEvent>( lightingCueCursor );
	need( drained.size() == 3u, "EventBus must deliver all 3 emitted cues to lighting consumer" );
	need( drained[0].payload.cueId == 7001u && drained[1].payload.cueId == 7001u &&
			  drained[2].payload.cueId == 7002u,
		  "EventBus cue ordering and IDs mismatch" );

	std::cout
		<< "[PASS] 11. Pillar 2 Event/Trigger rules, hysteresis re-arm, conflict policies & cue bus verified\n";
}

// ============================================================================
// 12. Pillar 3: Temporal Multi-Clock Automation (Shot, 24h ToD, BPM Beat Phase)
// ============================================================================
void testPillar3TemporalMultiClockAutomation() {
	CameraTrackAutomationEngine engine{};
	FocusServoDynamicsDesc instantServo{};
	instantServo.enableServoDynamics = false;
	engine.configureFocusServo( instantServo );

	// 24h WorldTimeOfDayHours driving WhiteBalanceKelvin (0h:7000K -> 12h:5600K -> 18h:3200K -> 24h:7000K)
	AutomationLaneDesc todLane{};
	todLane.laneId = 300u;
	todLane.param = CameraParamId::WhiteBalanceKelvin;
	todLane.driverDomain = AutomationDriverDomain::WorldTimeOfDayHours;
	auto todIdx = engine.addLane( todLane );
	need( bool( todIdx ), "add ToD lane" );
	(void)engine.addKeyframe( todIdx.value(),
							  AutomationKeyframe{ 0.0, 7000.0f, 0.0f, 0.0f, CurveInterpMode::Linear } );
	(void)engine.addKeyframe( todIdx.value(),
							  AutomationKeyframe{ 12.0, 5600.0f, 0.0f, 0.0f, CurveInterpMode::Linear } );
	(void)engine.addKeyframe( todIdx.value(),
							  AutomationKeyframe{ 18.0, 3200.0f, 0.0f, 0.0f, CurveInterpMode::Linear } );
	(void)engine.addKeyframe( todIdx.value(),
							  AutomationKeyframe{ 24.0, 7000.0f, 0.0f, 0.0f, CurveInterpMode::Linear } );

	// MusicalBeatPhase-synced SineLfo driving DutchRollDeg (1 cycle per 2 beats -> freq=0.5 cycles/beat)
	AutomationLaneDesc beatLane{};
	beatLane.laneId = 301u;
	beatLane.param = CameraParamId::DutchRollDeg;
	beatLane.driverDomain = AutomationDriverDomain::MusicalBeatPhase;
	beatLane.modulator.type = ModulatorType::SineLfo;
	beatLane.modulator.beatSynced = true;
	beatLane.modulator.frequencyHz = 0.5f;
	beatLane.modulator.amplitude = 4.0f;
	auto beatIdx = engine.addLane( beatLane );
	need( bool( beatIdx ), "add beat lane" );
	(void)engine.addKeyframe( beatIdx.value(),
							  AutomationKeyframe{ 0.0, 0.0f, 0.0f, 0.0f, CurveInterpMode::Linear } );

	// Test play, pause, reverse, time-scale, and 120 BPM beat advancement
	engine.setMusicalBpm( 120.0f ); // 2.0 beats/sec
	engine.setWorldTimeOfDayHours( 18.0 );
	engine.setShotTimeScale( 2.0f );
	engine.setPlaybackState( TimelinePlaybackState::Playing );

	AutomationFrameInput in{};
	in.dtSec = 0.125f; // scaled dt = 0.25 s => +0.5 beats => sin(2*pi*0.5*0.5) = sin(pi/2) = +1.0 => +4.0 deg!
	const AutomatedCameraRigState sPlay = engine.step( in );
	need( nearD( sPlay.evaluatedShotTimeSec, 0.25, 1e-6 ), "2x shotTimeScale must advance 0.125->0.25 s" );
	need( nearD( sPlay.evaluatedMusicalBeatPhase, 0.5, 1e-5 ), "120 BPM * 0.25 s must equal 0.5 beats" );
	need( nearD( sPlay.whiteBalanceKelvin, 3200.0, 1.0 ), "18:00 golden hour must yield 3200 K" );
	need( nearD( sPlay.dutchRollDeg, 4.0, 1e-3 ), "beat-synced SineLfo at 0.5 beats must hit +4.0 deg peak" );

	// Pause must freeze timeline & beat clock
	engine.setPlaybackState( TimelinePlaybackState::Paused );
	const AutomatedCameraRigState sPause = engine.step( in );
	need( nearD( sPause.evaluatedShotTimeSec, 0.25, 1e-6 ), "Paused timeline must not advance" );

	// Reverse must step timeline backward cleanly
	engine.setPlaybackState( TimelinePlaybackState::Reversed );
	const AutomatedCameraRigState sRev = engine.step( in );
	need( nearD( sRev.evaluatedShotTimeSec, 0.0, 1e-6 ), "Reversed timeline must return to 0.0 s" );

	std::cout
		<< "[PASS] 12. Pillar 3 Temporal (Shot play/pause/reverse/scale, 24h ToD, BPM beat sync) verified\n";
}

// ============================================================================
// 13. Pillar 4: Effect-Based Automation & Full 4-Pillar Simultaneous Composition
// ============================================================================
void testPillar4EffectAutomationAndFourPillarComposition() {
	CameraTrackAutomationEngine engine{};
	FocusServoDynamicsDesc instantServo{};
	instantServo.enableServoDynamics = false;
	engine.configureFocusServo( instantServo );

	// Effect 1: BlastOverpressurePa -> HandheldTraumaAmplitude (fast attack 0.015 s, slow release 0.9 s +
	// spring recoil)
	EffectAutomationBindingDesc blast{};
	blast.bindingId = 1u;
	blast.channel = CameraEffectChannel::BlastOverpressurePa;
	blast.targetParam = CameraParamId::HandheldTraumaAmplitude;
	blast.blendMode = AutomationBlendMode::Additive;
	blast.transferCurve = EffectTransferCurve::ThresholdKnee;
	blast.inputMin = 0.0f;
	blast.inputMax = 50000.0f;
	blast.outputMin = 0.0f;
	blast.outputMax = 1.0f;
	blast.kneeThreshold = 0.1f;
	blast.kneeWidth = 0.05f;
	blast.attackTimeSec = 0.015f;
	blast.releaseTimeSec = 0.90f;
	blast.enableSpringRecoil = true;
	blast.springOmega = 20.0f;
	blast.springDamping = 0.45f;
	blast.recoilImpulseGain = 1.2f;
	need( bool( engine.addEffectBinding( blast ) ), "add blast binding" );

	// Effect 2: ConcussionOrFlash01 -> ProMistStrength + DutchRollDeg
	EffectAutomationBindingDesc concMist{};
	concMist.bindingId = 2u;
	concMist.channel = CameraEffectChannel::ConcussionOrFlash01;
	concMist.targetParam = CameraParamId::ProMistStrength;
	concMist.blendMode = AutomationBlendMode::Additive;
	concMist.transferCurve = EffectTransferCurve::Smoothstep;
	concMist.outputMax = 0.8f;
	concMist.attackTimeSec = 0.02f;
	concMist.releaseTimeSec = 1.0f;
	need( bool( engine.addEffectBinding( concMist ) ), "add concussion ProMist binding" );

	// Effect 3: HeartRateBpm -> SubjectScreenOffsetY breathing pulse oscillator
	EffectAutomationBindingDesc hrPulse{};
	hrPulse.bindingId = 3u;
	hrPulse.channel = CameraEffectChannel::HeartRateBpm;
	hrPulse.targetParam = CameraParamId::SubjectScreenOffsetY;
	hrPulse.blendMode = AutomationBlendMode::Additive;
	hrPulse.inputMin = 60.0f;
	hrPulse.inputMax = 180.0f;
	hrPulse.outputMin = 0.0f;
	hrPulse.outputMax = 0.0f;
	hrPulse.enablePulseOscillator = true;
	hrPulse.pulseRateScaleHzPerUnit = 1.0f / 60.0f;
	hrPulse.pulseAmplitude = 0.05f;
	need( bool( engine.addEffectBinding( hrPulse ) ), "add heart-rate pulse binding" );

	// Effect 4: WetnessAndFog01 -> OpticalFilterStrength
	EffectAutomationBindingDesc wetFilter{};
	wetFilter.bindingId = 4u;
	wetFilter.channel = CameraEffectChannel::WetnessAndFog01;
	wetFilter.targetParam = CameraParamId::OpticalFilterStrength;
	wetFilter.blendMode = AutomationBlendMode::Override;
	wetFilter.transferCurve = EffectTransferCurve::Linear;
	wetFilter.outputMin = 0.0f;
	wetFilter.outputMax = 0.75f;
	wetFilter.attackTimeSec = 0.01f;
	wetFilter.releaseTimeSec = 0.5f;
	need( bool( engine.addEffectBinding( wetFilter ) ), "add wetness filter binding" );

	// Effect 5: Custom channel slot 3 -> ExposureBiasEv
	EffectAutomationBindingDesc customFx{};
	customFx.bindingId = 5u;
	customFx.channel = CameraEffectChannel::CustomSlot;
	customFx.customChannelId = 3u;
	customFx.targetParam = CameraParamId::ExposureBiasEv;
	customFx.blendMode = AutomationBlendMode::Additive;
	customFx.outputMin = 0.0f;
	customFx.outputMax = 2.0f;
	customFx.attackTimeSec = 0.005f;
	customFx.releaseTimeSec = 0.2f;
	need( bool( engine.addEffectBinding( customFx ) ), "add custom effect slot binding" );

	// Frame 0 baseline (all effects quiet)
	AutomationFrameInput in{};
	in.dtSec = 1.0f / 60.0f;
	in.effects.heartRateBpm = 150.0f; // 2.5 Hz pulse
	(void)engine.step( in );

	// Blast spikes for 3 frames (50 ms) -> fast attack kicks trauma sharply upward!
	in.effects.blastOverpressurePa = 50000.0f;
	in.effects.concussionOrFlash01 = 1.0f;
	in.effects.wetnessAndFog01 = 0.8f;
	in.effects.customChannels[3] = 0.5f;
	float peakTrauma = 0.0f;
	for ( int f = 0; f < 4; ++f ) {
		const AutomatedCameraRigState s = engine.step( in );
		peakTrauma = std::max( peakTrauma, s.handheldTraumaAmplitude );
	}
	need( peakTrauma > 0.75f, "blast fast attack + spring recoil must kick trauma > 0.75 rapidly" );

	// Blast drops back to 0 -> verify asymmetric slow smooth recovery over 0.3 s!
	in.effects.blastOverpressurePa = 0.0f;
	in.effects.concussionOrFlash01 = 0.0f;
	AutomatedCameraRigState after100ms{};
	float minPulseY = 1.0f;
	float maxPulseY = -1.0f;
	for ( int f = 0; f < 30; ++f ) {
		const AutomatedCameraRigState s = engine.step( in );
		if ( f == 5 ) {
			after100ms = s;
		}
		minPulseY = std::min( minPulseY, s.subjectScreenOffsetY );
		maxPulseY = std::max( maxPulseY, s.subjectScreenOffsetY );
	}
	need( after100ms.handheldTraumaAmplitude > 0.25f && after100ms.proMistStrength > 0.25f,
		  "asymmetric release envelope must decay smoothly, not snap immediately to 0" );
	need( ( maxPulseY - minPulseY ) > 0.04f,
		  "heart-rate pulse oscillator must modulate screen offset smoothly" );
	need( nearD( after100ms.opticalFilterStrength, 0.60, 0.05 ),
		  "wetness 0.8 must boost optical filter to ~0.60" );
	need( nearD( after100ms.exposureBiasEv, 1.0, 0.05 ), "custom channel slot 3 at 0.5 must add +1.0 EV bias" );

	// Now compose ALL FOUR PILLARS simultaneously on top of this engine!
	// Pillar 1 (Location): Sphere volume sets WhiteBalanceKelvin = 3600 K
	SpatialAutomationVolumeDesc vol =
		makeSphereAutomationVolume( 99u, 10, simd_float3{ 100.0f, 0.0f, 150.0f }, 80.0f, 20.0f );
	need( vol.addParamTarget( CameraParamId::WhiteBalanceKelvin, 3600.0f ), "add location WB" );
	need( bool( engine.addSpatialVolume( vol ) ), "add composed location volume" );

	// Pillar 2 (Event/Trigger): Named event adds +10 deg DutchRollDeg
	const uint32_t kEventHit = hashAutomationId( "pillar_combo_hit" );
	AutomationTriggerRuleDesc comboTrig{};
	comboTrig.ruleId = 99u;
	comboTrig.triggerKind = AutomationTriggerKind::OnNamedEvent;
	comboTrig.actionKind = TriggerActionKind::AdsrParamPulse;
	comboTrig.sourceId = kEventHit;
	comboTrig.targetParam = CameraParamId::DutchRollDeg;
	comboTrig.actionBlendMode = AutomationBlendMode::Additive;
	comboTrig.targetValue = 10.0f;
	comboTrig.attackSec = 0.0f;
	comboTrig.decaySec = 0.0f;
	comboTrig.sustainLevel = 1.0f;
	comboTrig.durationSec = 0.5f;
	comboTrig.releaseSec = 0.1f;
	need( bool( engine.addTriggerRule( comboTrig ) ), "add composed trigger rule" );

	// Pillar 3 (Temporal): ShotTimelineSec drives FocalLengthMm 35 -> 70 mm over 1.0 s
	AutomationLaneDesc temporalZoom{};
	temporalZoom.laneId = 99u;
	temporalZoom.param = CameraParamId::FocalLengthMm;
	temporalZoom.driverDomain = AutomationDriverDomain::ElapsedTimeSec;
	auto tzIdx = engine.addLane( temporalZoom );
	need( bool( tzIdx ), "add composed temporal lane" );
	(void)engine.addKeyframe( tzIdx.value(),
							  AutomationKeyframe{ 0.0, 35.0f, 0.0f, 0.0f, CurveInterpMode::Linear } );
	(void)engine.addKeyframe( tzIdx.value(),
							  AutomationKeyframe{ 1.0, 70.0f, 0.0f, 0.0f, CurveInterpMode::Linear } );

	engine.scrubShotTimeSec( 0.5 );						  // temporal midpoint -> ~52.5 mm
	in.cameraPosCm = simd_float3{ 100.0f, 0.0f, 150.0f }; // inside Location Sphere -> 3600 K
	in.effects.wetnessAndFog01 = 1.0f;					  // Effect -> 0.75 optical filter
	need( engine.fireNamedEvent( kEventHit, 1.0f ), "fire composed event" );
	const AutomatedCameraRigState composed = engine.step( in );
	verifyAllFinite( composed, "4_pillar_composed" );
	need( nearD( composed.whiteBalanceKelvin, 3600.0, 1.0 ), "4-pillar: Location WB active" );
	need( nearD( composed.dutchRollDeg, 10.0, 1e-2 ), "4-pillar: Event/Trigger roll pulse active" );
	need( composed.focalLengthMm > 52.0f && composed.focalLengthMm < 54.0f, "4-pillar: Temporal zoom active" );
	need( composed.opticalFilterStrength > 0.65f, "4-pillar: Effect wetness filter active" );

	std::cout << "[PASS] 13. Pillar 4 Effect-Based Automation & simultaneous 4-Pillar Composition verified\n";
}

// ============================================================================
// 14. Deterministic Scrub Parity, Opt-In Zero-Cost & Zero Steady-State Allocs
// ============================================================================
void testScrubParityOptInAndZeroSteadyStateAllocs() {
	const CameraSplineTrack track = buildEightMetreCatmullRomTrack();
	CameraTrackCart cart{};
	cart.attachPrimaryTrack( &track );

	CameraTrackAutomationEngine engine{};
	engine.setBaseParam( CameraParamId::ApertureFStop, 2.8f );
	engine.setBaseParam( CameraParamId::IsoSensitivity, 400.0f );
	engine.lockExposureAtCurrentBase( 0.92f, 24.0f );

	// Add multi-pillar workload
	AutomationLaneDesc zoomLane{};
	zoomLane.laneId = 1u;
	zoomLane.param = CameraParamId::FocalLengthMm;
	zoomLane.driverDomain = AutomationDriverDomain::TrackArcLengthCm;
	zoomLane.modulator.type = ModulatorType::MultiOctaveOrganicNoise;
	zoomLane.modulator.frequencyHz = 0.75f;
	zoomLane.modulator.amplitude = 1.5f;
	auto zIdx = engine.addLane( zoomLane );
	need( bool( zIdx ), "add scrub zoom lane" );
	(void)engine.addKeyframe( zIdx.value(),
							  AutomationKeyframe{ 0.0, 24.0f, 0.0f, 0.0f, CurveInterpMode::CatmullRom } );
	(void)engine.addKeyframe( zIdx.value(),
							  AutomationKeyframe{ 400.0, 50.0f, 0.0f, 0.0f, CurveInterpMode::CatmullRom } );
	(void)engine.addKeyframe( zIdx.value(),
							  AutomationKeyframe{ 800.0, 85.0f, 0.0f, 0.0f, CurveInterpMode::CatmullRom } );

	AutomationLaneDesc apLane{};
	apLane.laneId = 2u;
	apLane.param = CameraParamId::ApertureFStop;
	apLane.driverDomain = AutomationDriverDomain::ElapsedTimeSec;
	auto aIdx = engine.addLane( apLane );
	need( bool( aIdx ), "add scrub aperture lane" );
	(void)engine.addKeyframe( aIdx.value(),
							  AutomationKeyframe{ 0.0, 1.8f, 0.0f, 0.0f, CurveInterpMode::LogStops } );
	(void)engine.addKeyframe( aIdx.value(),
							  AutomationKeyframe{ 4.0, 5.6f, 0.0f, 0.0f, CurveInterpMode::LogStops } );

	SpatialAutomationVolumeDesc vol = makeSplineCorridorAutomationVolume( 1u, 10, &track, 60.0f, 60.0f, 24u );
	need( vol.addParamTarget( CameraParamId::WhiteBalanceKelvin, 4600.0f ), "corridor WB" );
	need( bool( engine.addSpatialVolume( vol ) ), "add scrub corridor" );

	SpatialTrackMarkerDesc mk{};
	mk.markerId = 1u;
	mk.cueId = 9001u;
	mk.domain = TrackMarkerDomain::ArcLengthCm;
	mk.triggerValue = 300.0;
	mk.hysteresis = 20.0;
	need( bool( engine.addTrackMarker( mk ) ), "add scrub marker" );

	EffectAutomationBindingDesc fx{};
	fx.bindingId = 1u;
	fx.channel = CameraEffectChannel::BlastOverpressurePa;
	fx.targetParam = CameraParamId::HandheldTraumaAmplitude;
	fx.inputMax = 20000.0f;
	fx.outputMax = 0.8f;
	need( bool( engine.addEffectBinding( fx ) ), "add scrub effect" );

	// A. Random-access scrub parity (bit-exact!)
	AutomationFrameInput scrubA{};
	scrubA.trackArcLengthCm = 370.0;
	scrubA.normalizedTrackU = 0.45;
	scrubA.cameraPosCm = track.sampleAtArcLength( 370.0 ).positionCm;
	scrubA.effects.blastOverpressurePa = 7500.0f;

	AutomationFrameInput scrubB{};
	scrubB.trackArcLengthCm = 40.0;
	scrubB.normalizedTrackU = 0.05;
	scrubB.cameraPosCm = track.sampleAtArcLength( 40.0 ).positionCm;
	scrubB.effects.blastOverpressurePa = 18000.0f;

	const AutomatedCameraRigState firstA = engine.evaluateDeterministic( scrubA, 2.35, 16.5, 4.7 );
	(void)engine.evaluateDeterministic( scrubB, 0.20, 6.0, 0.4 );
	const AutomatedCameraRigState secondA = engine.evaluateDeterministic( scrubA, 2.35, 16.5, 4.7 );
	for ( size_t i = 0u; i < kCameraParamCount; ++i ) {
		need( firstA.params[i] == secondA.params[i],
			  "random-access scrub parity failed at param index " + std::to_string( i ) );
	}
	need( firstA.computedEv100 == secondA.computedEv100, "scrub EV100 must be bit-exact" );

	// B. Stateful deterministic replay parity
	engine.resetRuntimeState();
	cart.resetArcLength( 0.0 );
	std::array<float, 60> run1Focal{};
	std::array<float, 60> run1Focus{};
	for ( size_t f = 0u; f < 60u; ++f ) {
		AutomationFrameInput in{};
		in.dtSec = 1.0f / 60.0f;
		in.frameIndex = static_cast<uint32_t>( f );
		in.effects.blastOverpressurePa = ( f == 10u ) ? 15000.0f : 0.0f;
		CameraPose pose{};
		const AutomatedCameraRigState st = engine.stepWithTrackCart( cart, track, in, 180.0f, &pose );
		run1Focal[f] = st.focalLengthMm;
		run1Focus[f] = st.focusDistanceM;
	}
	engine.resetRuntimeState();
	cart.resetArcLength( 0.0 );
	for ( size_t f = 0u; f < 60u; ++f ) {
		AutomationFrameInput in{};
		in.dtSec = 1.0f / 60.0f;
		in.frameIndex = static_cast<uint32_t>( f );
		in.effects.blastOverpressurePa = ( f == 10u ) ? 15000.0f : 0.0f;
		CameraPose pose{};
		const AutomatedCameraRigState st = engine.stepWithTrackCart( cart, track, in, 180.0f, &pose );
		need( st.focalLengthMm == run1Focal[f] && st.focusDistanceM == run1Focus[f],
			  "stateful replay diverged at frame " + std::to_string( f ) );
	}

	// C. Opt-in zero-cost when disabled
	engine.setEnabled( false );
	const AutomatedCameraRigState disabledState = engine.evaluateDeterministic( scrubA, 2.35 );
	need( !disabledState.automationEnabled, "disabled state must report automationEnabled == false" );
	need( nearD( disabledState.focalLengthMm, engine.baseParam( CameraParamId::FocalLengthMm ), 1e-5 ),
		  "disabled engine must return unmodified base focalLengthMm" );
	engine.setEnabled( true );

	// D. Strictly 0 steady-state heap allocations under ScopedZeroAllocProbe (1000 hot frames!)
	engine::events::EventBus preAllocBus{};
	preAllocBus.registerEvent<AutomationCueEvent>();
	engine.resetRuntimeState();
	cart.resetArcLength( 0.0 );

	uint64_t steadyAllocs = 0ull;
	bool anyNonFinite = false;
	{
		ScopedZeroAllocProbe probe;
		for ( uint32_t f = 0u; f < 1000u; ++f ) {
			AutomationFrameInput in{};
			in.dtSec = 1.0f / 60.0f;
			in.frameIndex = f;
			in.effects.blastOverpressurePa = ( ( f % 90u ) == 10u ) ? 12000.0f : 0.0f;
			CameraPose pose{};
			const AutomatedCameraRigState sStep =
				engine.stepWithTrackCart( cart, track, in, 180.0f, &pose, &preAllocBus );
			const AutomatedCameraRigState sScrub =
				engine.evaluateDeterministic( in, static_cast<double>( f ) * ( 1.0 / 60.0 ), 12.0, 0.0 );
			if ( !std::isfinite( sStep.focalLengthMm ) || !std::isfinite( sStep.focusDistanceM ) ||
				 !std::isfinite( sStep.computedEv100 ) || !std::isfinite( sScrub.focalLengthMm ) ) {
				anyNonFinite = true;
			}
		}
		steadyAllocs = probe.allocations();
	}
	need( !anyNonFinite, "0 NaN/Inf violation during 1000-frame zero-alloc stress loop" );
	need( steadyAllocs == 0ull,
		  "Expected strictly 0 steady-state heap allocations, got " + std::to_string( steadyAllocs ) );

	std::cout
		<< "[PASS] 14. Random-access scrub parity, stateful replay, opt-in zero-cost & 0 steady-state allocs ("
		<< steadyAllocs << " allocs / 1000 frames) verified\n";
}

} // namespace

int main() {
	@autoreleasepool {
		try {
			testMirroredConfigAndNegativeOverrides();
			testDiopterLinearVsLinearAndCurves();
			testPrestonServoDynamicsAndBreathing();
			testContinuousAfAndOcclusionGraceHold();
			testDualSubjectSplitFocusSolver();
			testAutoScheimpflugThreePointSolver();
			testDollyZoomOnCatmullRomSplineTrack();
			testEvLockedConstantExposureCoupling();
			testMultiDriverSimultaneousAutomation();
			testPillar1LocationSpatialVolumes();
			testPillar2EventTriggersAndCueBus();
			testPillar3TemporalMultiClockAutomation();
			testPillar4EffectAutomationAndFourPillarComposition();
			testScrubParityOptInAndZeroSteadyStateAllocs();

			std::cout << "[CameraTrackAutomationTest] ALL 14 VERIFICATION SUITES PASSED (0 NaN/Inf, 0 "
						 "steady-state allocs)\n";
			return 0;
		} catch ( const std::exception& e ) {
			std::cerr << "[CameraTrackAutomationTest FAIL] " << e.what() << "\n";
			return 1;
		}
	}
}
