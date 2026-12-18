// Comprehensive Verification Suite for Lane 25:
//   - OrraMetal/Engine/Render/Lighting/TracksAndAutomation/LightingTrackAndAutomation.h
//   - OrraMetal/Engine/Render/Lighting/TracksAndAutomation/LightingTrackAndAutomation.hpp
//   - OrraMetal/Engine/Config/Render/Lighting/TracksAndAutomation/lighting_track_and_automation_config.json

#import <Foundation/Foundation.h>
#import <Metal/Metal.h>

#include "Engine/Core/Config.hpp"
#include "Engine/Render/Lighting/TracksAndAutomation/LightingTrackAndAutomation.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <iostream>
#include <limits>
#include <new>
#include <span>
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

using namespace engine::core;
using namespace engine::render::lighting;
using namespace engine::render::lighting::tracks;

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

inline simd_float3 f3( float x, float y, float z ) noexcept {
	return simd_make_float3( x, y, z );
}

struct PlaneWallCollision {
	float planeXCm = 120.0f;

	static bool raycast( const void* ctx, simd_float3 originCm, simd_float3 unitDir, float maxDistCm,
						 float& outHitDistCm ) noexcept {
		const auto* wall = static_cast<const PlaneWallCollision*>( ctx );
		if ( std::fabs( unitDir.x ) < 1e-6f ) {
			return false;
		}
		const float t = ( wall->planeXCm - originCm.x ) / unitDir.x;
		if ( t > 0.0f && t <= maxDistCm ) {
			outHitDistCm = t;
			return true;
		}
		return false;
	}
};

struct CueCapture {
	uint32_t count = 0u;
	LightingCueEvent lastEvent{};

	static void onCue( void* ctx, const LightingCueEvent& ev ) noexcept {
		auto* cap = static_cast<CueCapture*>( ctx );
		++cap->count;
		cap->lastEvent = ev;
	}
};

// ============================================================================
// Suite 1: Mirrored JSON Config, Upward Override & 6 Typed Negative Overrides
// ============================================================================
LightingTrackAndAutomationConfig testConfigAndNegativeOverrides( const std::filesystem::path& orraRoot ) {
	ConfigRegistry reg( orraRoot );
	const auto res = LightingTrackAndAutomationConfig::loadDefaultConfig( reg );
	CHECK( static_cast<bool>( res ) );
	if ( !res ) {
		std::cerr << "Config load failed: " << res.error().format() << "\n";
		return LightingTrackAndAutomationConfig{};
	}
	const LightingTrackAndAutomationConfig baseCfg = *res.value();
	CHECK( baseCfg.maxRigs == 128u );
	CHECK( baseCfg.maxAutomationLanes == 256u );
	CHECK_NEAR( baseCfg.photometrics.tungstenTauHeatSec, 0.085f, 1e-6f );
	CHECK_NEAR( baseCfg.photometrics.tungstenTauCoolSec, 0.28f, 1e-6f );
	CHECK_NEAR( baseCfg.followRig.defaultRembrandtAzimuthDeg, 45.0f, 1e-5f );
	CHECK_NEAR( baseCfg.followRig.defaultRembrandtElevationDeg, 35.0f, 1e-5f );
	CHECK( baseCfg.dmxShowControl.defaultDimmerCurve == DimmerCurveProfile::Cie1931Perceptual );

	// Positive upward override check.
	{
		ConfigRegistry upReg( orraRoot );
		upReg.setEngineOverrideJson(
			"Render/Lighting/TracksAndAutomation/LightingTrackAndAutomation",
			R"({"max_rigs": 512, "photometrics": {"tungsten_tau_cool_sec": 0.40}, "dmx_show_control": {"default_dimmer_curve": "s_curve"}})" );
		const auto upRes = LightingTrackAndAutomationConfig::loadDefaultConfig( upReg );
		CHECK( static_cast<bool>( upRes ) );
		if ( upRes ) {
			CHECK( upRes.value()->maxRigs == 512u );
			CHECK_NEAR( upRes.value()->photometrics.tungstenTauCoolSec, 0.40f, 1e-5f );
			CHECK( upRes.value()->dmxShowControl.defaultDimmerCurve == DimmerCurveProfile::SCurve );
		}
	}

	// 6 Typed Negative Overrides rejected strictly.
	const std::string_view kModPath = "Render/Lighting/TracksAndAutomation/LightingTrackAndAutomation";
	{
		ConfigRegistry negReg( orraRoot );
		negReg.setEngineOverrideJson( kModPath, R"({"schema_version": 99})" );
		const auto r = LightingTrackAndAutomationConfig::loadDefaultConfig( negReg );
		CHECK( !r && r.error().code == ConfigErrorCode::SchemaVersionMismatch );
	}
	{
		ConfigRegistry negReg( orraRoot );
		negReg.setEngineOverrideJson( kModPath, R"({"photometrics": {"tungsten_tau_cool_sec": -0.5}})" );
		const auto r = LightingTrackAndAutomationConfig::loadDefaultConfig( negReg );
		CHECK( !r && r.error().code == ConfigErrorCode::RangeViolation );
	}
	{
		ConfigRegistry negReg( orraRoot );
		negReg.setEngineOverrideJson( kModPath, R"({"max_rigs": "not_a_number"})" );
		const auto r = LightingTrackAndAutomationConfig::loadDefaultConfig( negReg );
		CHECK( !r && r.error().code == ConfigErrorCode::TypeMismatch );
	}
	{
		ConfigRegistry negReg( orraRoot );
		negReg.setEngineOverrideJson( kModPath, R"({"rogue_unknown_key": 123})" );
		const auto r = LightingTrackAndAutomationConfig::loadDefaultConfig( negReg );
		CHECK( !r && r.error().code == ConfigErrorCode::UnknownKey );
	}
	{
		ConfigRegistry negReg( orraRoot );
		const auto r = negReg.loadFromMemory<LightingTrackAndAutomationConfig>( "neg_missing",
																				R"({"schema_version": 1})" );
		CHECK( !r && r.error().code == ConfigErrorCode::MissingRequiredKey );
	}
	{
		ConfigRegistry negReg( orraRoot );
		negReg.setEngineOverrideJson(
			kModPath, R"({"dmx_show_control": {"default_dimmer_curve": "invalid_curve_mode"}})" );
		const auto r = LightingTrackAndAutomationConfig::loadDefaultConfig( negReg );
		CHECK( !r && r.error().code == ConfigErrorCode::RangeViolation );
	}

	std::cout << "[PASS] Suite 1: Mirrored JSON config + upward override + 6 typed negative overrides\n";
	return baseCfg;
}

// ============================================================================
// Suite 2: Spatial Lighting Tracks (Gauss-Legendre Spline, Overhead Cart,
//          TimeSpeedTrolley, DualPathAimRail, CondorCraneBoomRig)
// ============================================================================
void testSpatialLightingTracks( const LightingTrackAndAutomationConfig& cfg ) {
	// 2A. 5-pt Gauss-Legendre overhead lighting truss spline arc-length precision (< 0.01 cm).
	ArcLengthSpline overheadTruss{};
	overheadTruss.setCurveType( LightingSplineCurveType::CentripetalCatmullRom );
	overheadTruss.addKnot( LightingSplineKnot{ f3( 0.0f, 0.0f, 380.0f ), f3( 0.0f, 0.0f, 150.0f ) } );
	overheadTruss.addKnot( LightingSplineKnot{ f3( 250.0f, 180.0f, 400.0f ), f3( 250.0f, 100.0f, 150.0f ) } );
	overheadTruss.addKnot( LightingSplineKnot{ f3( 520.0f, -140.0f, 410.0f ), f3( 520.0f, -50.0f, 150.0f ) } );
	overheadTruss.addKnot( LightingSplineKnot{ f3( 820.0f, 120.0f, 390.0f ), f3( 820.0f, 60.0f, 150.0f ) } );
	overheadTruss.addKnot( LightingSplineKnot{ f3( 1100.0f, 0.0f, 380.0f ), f3( 1100.0f, 0.0f, 150.0f ) } );
	overheadTruss.rebuildArcLengthTable();

	const double totalLen = overheadTruss.totalArcLengthCm();
	CHECK( totalLen > 1100.0 );
	double maxArcErrCm = 0.0;
	for ( uint32_t i = 0u; i <= 100u; ++i ) {
		const double targetS = totalLen * ( static_cast<double>( i ) / 100.0 );
		const LightingSplineSample s = overheadTruss.sampleAtArcLength( targetS );
		const double exactS =
			overheadTruss.arcLengthAtSegmentU( s.segmentIndex, static_cast<double>( s.segmentU ) );
		maxArcErrCm = std::max( maxArcErrCm, std::fabs( exactS - targetS ) );
	}
	CHECK( maxArcErrCm < 0.01 );

	// 2B. SubjectProjectedOverheadCart gliding smoothly over moving actor.
	LightingTrackAndAutomationEngine eng( cfg );
	LightingRigDesc cartDesc{};
	cartDesc.rigId = 10u;
	cartDesc.rigKind = LightingRigKind::SubjectProjectedOverheadCart;
	cartDesc.primarySpline = &overheadTruss;
	cartDesc.projectedSubjectLookBlend = 1.0f;
	eng.addRig( cartDesc );

	LightingSceneFrameInput scene{};
	scene.dtSec = 1.0f / 60.0f;
	scene.subjectPosCm = f3( 0.0f, 0.0f, 0.0f );
	CHECK( eng.resetRigSubjectProjection( 10u, scene.subjectPosCm ) );

	float prevArc = 0.0f;
	float maxStepObserved = 0.0f;
	for ( uint32_t frame = 0u; frame < 180u; ++frame ) {
		const float frac = static_cast<float>( frame ) / 180.0f;
		scene.subjectPosCm = f3( frac * 1050.0f, std::sin( frac * 6.0f ) * 120.0f, 0.0f );
		scene.frameIndex = frame;
		eng.evaluateFrame( scene );
		const AutomatedLightRigState* st = eng.findRigState( 10u );
		CHECK( st != nullptr && st->isAllFinite() );
		if ( frame > 0u && st != nullptr ) {
			const float step = std::fabs( st->trackArcLengthCm - prevArc );
			maxStepObserved = std::max( maxStepObserved, step );
			CHECK( step <= cfg.trackRig.projectedMaxStepCm + 1e-3f );
		}
		if ( st != nullptr ) {
			prevArc = st->trackArcLengthCm;
		}
	}
	const AutomatedLightRigState* endCart = eng.findRigState( 10u );
	CHECK( endCart != nullptr );
	if ( endCart != nullptr ) {
		CHECK( endCart->trackArcLengthCm > static_cast<float>( totalLen * 0.70 ) );
		CHECK( endCart->positionCm.z > 370.0f );
		// Verify beam aims toward subject's torso target.
		const simd_float3 toSubj =
			simd_normalize( ( scene.subjectPosCm + cartDesc.subjectAimOffsetCm ) - endCart->positionCm );
		CHECK( simd_dot( endCart->forwardDir, toSubj ) > 0.99f );
	}

	// 2C. DualPathAimRail synchronizing LampPositionSpline + AimTargetSpline by arc-length ratio.
	ArcLengthSpline parapetRail{};
	parapetRail.addKnot( LightingSplineKnot{ f3( 0.0f, -300.0f, 450.0f ), f3( 0.0f, 0.0f, 0.0f ) } );
	parapetRail.addKnot( LightingSplineKnot{ f3( 400.0f, -260.0f, 460.0f ), f3( 400.0f, 0.0f, 0.0f ) } );
	parapetRail.addKnot( LightingSplineKnot{ f3( 800.0f, -300.0f, 450.0f ), f3( 800.0f, 0.0f, 0.0f ) } );
	parapetRail.rebuildArcLengthTable();

	ArcLengthSpline courtyardAimRail{};
	courtyardAimRail.addKnot( LightingSplineKnot{ f3( 50.0f, 200.0f, 100.0f ), f3( 50.0f, 200.0f, 100.0f ) } );
	courtyardAimRail.addKnot( LightingSplineKnot{ f3( 350.0f, 50.0f, 120.0f ), f3( 350.0f, 50.0f, 120.0f ) } );
	courtyardAimRail.addKnot(
		LightingSplineKnot{ f3( 750.0f, 220.0f, 110.0f ), f3( 750.0f, 220.0f, 110.0f ) } );
	courtyardAimRail.rebuildArcLengthTable();

	LightingTrackAndAutomationEngine dualEng( cfg );
	LightingRigDesc dualDesc{};
	dualDesc.rigId = 20u;
	dualDesc.rigKind = LightingRigKind::DualPathAimRail;
	dualDesc.primarySpline = &parapetRail;
	dualDesc.aimSpline = &courtyardAimRail;
	dualDesc.trolleySpeedCmPerSec = 200.0f;
	dualDesc.dualRailSyncByArcFraction = true;
	dualDesc.scrubDeterministic = true;
	dualEng.addRig( dualDesc );

	LightingRigDesc craneDesc{};
	craneDesc.rigId = 21u;
	craneDesc.rigKind = LightingRigKind::CondorCraneBoomRig;
	craneDesc.craneAnchorToSubject = true;
	craneDesc.craneBaseArmCm = 250.0f;
	craneDesc.craneExtendedArmCm = 750.0f;
	craneDesc.craneBaseElevationCm = 220.0f;
	craneDesc.craneExtendedElevationCm = 540.0f;
	craneDesc.craneExtension01 = 0.0f;
	dualEng.addRig( craneDesc );

	LightingSceneFrameInput dualScene{};
	dualScene.dtSec = 1.0f / 60.0f;
	dualScene.subjectPosCm = f3( 200.0f, 0.0f, 0.0f );
	dualScene.groundHeightCm = 0.0f;

	dualEng.scrubToTime( 2.0, dualScene );
	const AutomatedLightRigState* dualAt2 = dualEng.findRigState( 20u );
	CHECK( dualAt2 != nullptr && dualAt2->isAllFinite() );
	if ( dualAt2 != nullptr ) {
		const double expectedU = std::clamp( ( 2.0 * 200.0 ) / parapetRail.totalArcLengthCm(), 0.0, 1.0 );
		const simd_float3 expectedLamp = parapetRail.sampleAtArcFraction( expectedU ).positionCm;
		const simd_float3 expectedAim = courtyardAimRail.sampleAtArcFraction( expectedU ).positionCm;
		CHECK( simd_length( dualAt2->positionCm - expectedLamp ) < 0.05f );
		CHECK( simd_length( dualAt2->aimTargetCm - expectedAim ) < 0.05f );
	}

	// Condor crane boom extension elevates cleanly & respects ground clearance.
	const float baseCraneZ = dualEng.findRigState( 21u )->positionCm.z;
	dualEng.setRigCraneExtension( 21u, 1.0f );
	for ( uint32_t i = 0u; i < 120u; ++i ) {
		dualEng.evaluateFrame( dualScene );
	}
	const AutomatedLightRigState* craneExt = dualEng.findRigState( 21u );
	CHECK( craneExt != nullptr && craneExt->isAllFinite() );
	if ( craneExt != nullptr ) {
		CHECK( craneExt->positionCm.z > baseCraneZ + 200.0f );
		CHECK( craneExt->positionCm.z >= dualScene.groundHeightCm + cfg.trackRig.craneMinGroundClearanceCm );
	}

	std::cout << "[PASS] Suite 2: Spatial lighting tracks (maxArcErr=" << maxArcErrCm
			  << " cm, overhead cart maxStep=" << maxStepObserved << " cm, DualPathAimRail, CondorCrane)\n";
}

// ============================================================================
// Suite 3: Subject-Anchored Follow Rigs, Pan/Tilt Moving-Head Servo & Gaffer Rigs
// ============================================================================
void testFollowRigsYokeServoAndGaffer( const LightingTrackAndAutomationConfig& cfg ) {
	LightingTrackAndAutomationEngine eng( cfg );

	// 3A. RembrandtKeyFollow (exact 45 deg azimuth, 35 deg elevation around moving/rotating actor).
	LightingRigDesc rembrandt{};
	rembrandt.rigId = 100u;
	rembrandt.rigKind = LightingRigKind::RembrandtKeyFollow;
	rembrandt.groupId = LightGroupId::Key;
	rembrandt.rembrandtRelativeToCamera = false;
	rembrandt.followAzimuthDeg = 45.0f;
	rembrandt.followElevationDeg = 35.0f;
	rembrandt.followStandoffCm = 240.0f;
	rembrandt.followSideSign = 1.0f;
	rembrandt.followOmega = 0.0f; // Exact kinematic lock for angular precision check.
	eng.addRig( rembrandt );

	// 3B. RimBacklightFollow + EyeCatchlightFollow (kHeroEyeChannel).
	LightingRigDesc rim{};
	rim.rigId = 101u;
	rim.rigKind = LightingRigKind::RimBacklightFollow;
	rim.groupId = LightGroupId::Rim;
	rim.followAzimuthDeg = 160.0f;
	rim.followElevationDeg = 30.0f;
	rim.followStandoffCm = 220.0f;
	rim.followOmega = 0.0f;
	eng.addRig( rim );

	LightingRigDesc eyeCatch{};
	eyeCatch.rigId = 102u;
	eyeCatch.rigKind = LightingRigKind::EyeCatchlightFollow;
	eyeCatch.groupId = LightGroupId::Key;
	eyeCatch.shape = kAreaShapeDisk;
	eyeCatch.baseDiskRadiusCm = 12.0f;
	eng.addRig( eyeCatch );

	// 3C. Motorized Gaffer Negative-Fill Flag & Bounce-Card tracking Rembrandt Key.
	LightingRigDesc negFlag{};
	negFlag.rigId = 103u;
	negFlag.rigKind = LightingRigKind::GafferFlagOrBounceRig;
	negFlag.gafferKind = GafferModifierKind::NegativeFillFlag;
	negFlag.masterKeyRigId = 100u;
	negFlag.gafferDistanceCm = 140.0f;
	negFlag.negativeFillAbsorption01 = 0.85f;
	eng.addRig( negFlag );

	LightingRigDesc bounceCard{};
	bounceCard.rigId = 104u;
	bounceCard.rigKind = LightingRigKind::GafferFlagOrBounceRig;
	bounceCard.gafferKind = GafferModifierKind::BounceCard;
	bounceCard.groupId = LightGroupId::Fill;
	bounceCard.masterKeyRigId = 100u;
	bounceCard.gafferDistanceCm = 160.0f;
	bounceCard.bounceReflectance01 = 0.82f;
	eng.addRig( bounceCard );

	LightingSceneFrameInput scene{};
	scene.dtSec = 1.0f / 60.0f;
	scene.cameraPosCm = f3( -300.0f, 0.0f, 165.0f );
	scene.cameraForwardDir = f3( 1.0f, 0.0f, 0.0f );
	scene.cameraRightDir = f3( 0.0f, -1.0f, 0.0f );
	scene.cameraUpDir = f3( 0.0f, 0.0f, 1.0f );

	for ( uint32_t step = 0u; step < 8u; ++step ) {
		const float yawRad = static_cast<float>( step ) * ( kLightTrackTwoPi / 8.0f );
		scene.subjectPosCm =
			f3( static_cast<float>( step ) * 110.0f, static_cast<float>( step ) * 45.0f, 10.0f );
		scene.subjectForwardDir = f3( std::cos( yawRad ), std::sin( yawRad ), 0.0f );
		scene.cameraPosCm = scene.subjectPosCm + f3( -280.0f, 0.0f, 165.0f );
		eng.evaluateFrame( scene );

		const AutomatedLightRigState* kSt = eng.findRigState( 100u );
		const AutomatedLightRigState* rSt = eng.findRigState( 101u );
		const AutomatedLightRigState* eSt = eng.findRigState( 102u );
		const AutomatedLightRigState* nfSt = eng.findRigState( 103u );
		const AutomatedLightRigState* bcSt = eng.findRigState( 104u );
		CHECK( kSt != nullptr && rSt != nullptr && eSt != nullptr && nfSt != nullptr && bcSt != nullptr );

		const simd_float3 anchor = scene.subjectPosCm + rembrandt.subjectAimOffsetCm;
		const simd_float3 relKey = kSt->positionCm - anchor;
		const float keyDist = simd_length( relKey );
		CHECK_NEAR( keyDist, 240.0f, 0.05f );
		const float elevDeg = std::asin( std::clamp( relKey.z / keyDist, -1.0f, 1.0f ) ) * kLightTrackRadToDeg;
		const simd_float3 relKeyXY = simd_normalize( f3( relKey.x, relKey.y, 0.0f ) );
		const float azDeg =
			std::acos( std::clamp( simd_dot( relKeyXY, scene.subjectForwardDir ), -1.0f, 1.0f ) ) *
			kLightTrackRadToDeg;
		CHECK_NEAR( azDeg, 45.0f, 0.05f );
		CHECK_NEAR( elevDeg, 35.0f, 0.05f );

		// Rim must sit behind subject relative to camera-to-subject vector.
		const simd_float3 toCamXY =
			simd_normalize( f3( scene.cameraPosCm.x - anchor.x, scene.cameraPosCm.y - anchor.y, 0.0f ) );
		const simd_float3 relRimXY =
			simd_normalize( f3( rSt->positionCm.x - anchor.x, rSt->positionCm.y - anchor.y, 0.0f ) );
		CHECK( simd_dot( relRimXY, toCamXY ) < -0.8f );

		// Eye catchlight must be linked exclusively to kHeroEyeChannel and shadowless.
		CHECK( eSt->channelMask == kHeroEyeChannel );
		CHECK( !eSt->castsShadows );
		const AreaLightGpuRecord eyeGpu = eSt->toAreaLightGpuRecord();
		CHECK( eyeGpu.channelMaskLo == static_cast<uint32_t>( kHeroEyeChannel ) );

		// Negative-Fill Flag and Bounce Card must sit opposite the Rembrandt key light.
		const simd_float3 relNfXY =
			simd_normalize( f3( nfSt->positionCm.x - anchor.x, nfSt->positionCm.y - anchor.y, 0.0f ) );
		const simd_float3 relBcXY =
			simd_normalize( f3( bcSt->positionCm.x - anchor.x, bcSt->positionCm.y - anchor.y, 0.0f ) );
		CHECK( simd_dot( relKeyXY, relNfXY ) < -0.95f );
		CHECK( simd_dot( relKeyXY, relBcXY ) < -0.95f );

		const AreaLightGpuRecord nfGpu = nfSt->toAreaLightGpuRecord();
		const AreaLightGpuRecord bcGpu = bcSt->toAreaLightGpuRecord();
		CHECK( ( ( nfGpu.meta.x >> 8u ) & kAreaFlagNegativeFill ) != 0u );
		CHECK( nfGpu.colorScale.w < -0.5f );
		CHECK( ( ( bcGpu.meta.x >> 8u ) & kAreaFlagBounceCard ) != 0u );
	}

	// Collision pull-in check on RembrandtKeyFollow.
	PlaneWallCollision wall{ 100.0f };
	scene.subjectPosCm = f3( 0.0f, 0.0f, 0.0f );
	scene.subjectForwardDir = f3( 1.0f, 0.0f, 0.0f );
	scene.collision = LightingCollisionQuery{ &PlaneWallCollision::raycast, &wall };
	eng.evaluateFrame( scene );
	const AutomatedLightRigState* pulledKey = eng.findRigState( 100u );
	CHECK( pulledKey != nullptr && pulledKey->collisionPulledIn );
	CHECK( pulledKey->positionCm.x < 100.0f );

	// 3D. Motorized Pan/Tilt Moving-Head Yoke Servo exact slew-rate, accel & travel stop limits.
	LightingTrackAndAutomationEngine yokeEng( cfg );
	LightingRigDesc mover{};
	mover.rigId = 110u;
	mover.rigKind = LightingRigKind::StaticFixture;
	mover.shape = kAreaShapeIesSpot;
	mover.basePositionCm = f3( 0.0f, 0.0f, 300.0f );
	mover.baseAimTargetCm = f3( -100.0f, 173.205f, 200.0f ); // ~+120 deg yaw, depressed pitch
	mover.yoke.enabled = true;
	mover.yoke.allowMultiTurnWrap = true;
	mover.yoke.maxPanSpeedDps = 90.0f;
	mover.yoke.maxTiltSpeedDps = 60.0f;
	mover.yoke.maxPanAccelDps2 = 180.0f;
	mover.yoke.maxTiltAccelDps2 = 120.0f;
	mover.yoke.panLimitMinDeg = -100.0f;
	mover.yoke.panLimitMaxDeg = 100.0f;
	mover.yoke.tiltLimitMinDeg = -75.0f;
	mover.yoke.tiltLimitMaxDeg = 75.0f;
	yokeEng.addRig( mover );
	CHECK( yokeEng.resetRigYokeAngles( 110u, 0.0f, 0.0f ) );

	LightingSceneFrameInput yokeScene{};
	yokeScene.dtSec = 1.0f / 60.0f;
	float prevYaw = 0.0f;
	float prevVel = 0.0f;
	float maxObservedSpeed = 0.0f;
	float maxObservedAccel = 0.0f;
	for ( uint32_t f = 0u; f < 150u; ++f ) {
		yokeEng.evaluateFrame( yokeScene );
		const AutomatedLightRigState* st = yokeEng.findRigState( 110u );
		CHECK( st != nullptr && st->isAllFinite() );
		const float instSpeed = ( st->yokeYawDeg - prevYaw ) / yokeScene.dtSec;
		const float instAccel = ( instSpeed - prevVel ) / yokeScene.dtSec;
		maxObservedSpeed = std::max( maxObservedSpeed, std::fabs( instSpeed ) );
		maxObservedAccel = std::max( maxObservedAccel, std::fabs( instAccel ) );
		CHECK( std::fabs( instSpeed ) <= mover.yoke.maxPanSpeedDps + 0.05f );
		CHECK( std::fabs( instAccel ) <= mover.yoke.maxPanAccelDps2 + 0.5f );
		CHECK( st->yokeYawDeg <= mover.yoke.panLimitMaxDeg + 1e-3f );
		prevYaw = st->yokeYawDeg;
		prevVel = instSpeed;
	}
	const AutomatedLightRigState* finalMover = yokeEng.findRigState( 110u );
	CHECK( finalMover != nullptr && finalMover->yokeTravelClamped );
	CHECK_NEAR( finalMover->yokeYawDeg, 100.0f, 0.1f );

	// Shortest-arc multi-turn wrap across +-180 deg (+170 deg -> -170 deg takes +20 deg to +190 deg!).
	MovingHeadYokeServo wrapServo{};
	MovingHeadYokeParams wrapParams{};
	wrapParams.enabled = true;
	wrapParams.allowMultiTurnWrap = true;
	wrapParams.panLimitMinDeg = -270.0f;
	wrapParams.panLimitMaxDeg = 270.0f;
	wrapParams.maxPanSpeedDps = 180.0f;
	wrapParams.maxPanAccelDps2 = 540.0f;
	wrapServo.reset( 170.0f, 0.0f );
	const simd_float3 targetDirMinus170 = MovingHeadYokeServo::yawPitchDegToDirection( -170.0f, 0.0f );
	bool wrapClamped = false;
	for ( uint32_t f = 0u; f < 60u; ++f ) {
		(void)wrapServo.update( targetDirMinus170, wrapParams, 1.0f / 60.0f, wrapClamped );
	}
	CHECK( !wrapClamped );
	CHECK_NEAR( wrapServo.yawDeg, 190.0f, 0.1f );

	// 3E. SearchlightSweepRig acquisition + HandheldLanternPendulum inertia + PassingVehicleOrTrainSweep.
	LightingTrackAndAutomationEngine dynEng( cfg );
	LightingRigDesc searchlight{};
	searchlight.rigId = 120u;
	searchlight.rigKind = LightingRigKind::SearchlightSweepRig;
	searchlight.basePositionCm = f3( 0.0f, 0.0f, 500.0f );
	searchlight.sweepCenterYawDeg = 0.0f;
	searchlight.sweepHalfAngleDeg = 45.0f;
	searchlight.sweepPitchDeg = -30.0f;
	searchlight.searchlightLockOnRangeCm = 1500.0f;
	searchlight.searchlightLockOnConeDeg = 25.0f;
	searchlight.searchlightPredictiveLeadSec = 0.30f;
	dynEng.addRig( searchlight );

	LightingRigDesc lantern{};
	lantern.rigId = 121u;
	lantern.rigKind = LightingRigKind::HandheldLanternPendulum;
	lantern.pendulumLengthCm = 45.0f;
	lantern.pendulumDampingRatio = 0.15f;
	dynEng.addRig( lantern );

	LightingRigDesc passSweep{};
	passSweep.rigId = 122u;
	passSweep.rigKind = LightingRigKind::PassingVehicleOrTrainSweep;
	passSweep.basePositionCm = f3( 0.0f, 0.0f, 0.0f );
	passSweep.sweepStartOffsetCm = f3( -500.0f, 200.0f, 120.0f );
	passSweep.sweepEndOffsetCm = f3( 500.0f, 200.0f, 120.0f );
	passSweep.sweepSpeedCmPerSec = 500.0f;
	passSweep.sweepPeriodSec = 4.0f;
	dynEng.addRig( passSweep );

	LightingSceneFrameInput dynScene{};
	dynScene.dtSec = 1.0f / 60.0f;
	dynScene.subjectPosCm = f3( 600.0f, 0.0f, 0.0f );
	dynScene.subjectVelCmPerSec = f3( 0.0f, 0.0f, 0.0f );
	dynEng.evaluateFrame( dynScene );
	CHECK( dynEng.findRigState( 120u )->searchlightLockedOn );

	// Accelerate carrier abruptly to excite handheld lantern pendulum swing.
	float peakSwingRad = 0.0f;
	for ( uint32_t f = 0u; f < 45u; ++f ) {
		dynScene.subjectVelCmPerSec = ( f < 10u ) ? f3( 450.0f, 0.0f, 0.0f ) : f3( 0.0f, 0.0f, 0.0f );
		dynScene.subjectPosCm += dynScene.subjectVelCmPerSec * dynScene.dtSec;
		dynEng.evaluateFrame( dynScene );
		peakSwingRad = std::max( peakSwingRad, std::fabs( dynEng.findRigState( 121u )->pendulumAngleXRad ) );
	}
	CHECK( peakSwingRad > 0.05f );
	const float sweepPosXMid = dynEng.findRigState( 122u )->positionCm.x;
	CHECK( sweepPosXMid > -450.0f );

	std::cout << "[PASS] Suite 3: Rembrandt 45/35 deg + Rim + EyeCatchlight + Gaffer + Yoke Servo (maxSpd="
			  << maxObservedSpeed << " dps, maxAcc=" << maxObservedAccel << " dps2) + Pendulum/Searchlight\n";
}

// ============================================================================
// Suite 4: Photometric Solvers (Inverse-Square Constant-Illuminance Lock,
//          Key-to-Fill 4:1 Ratio Lock, Tungsten Filament Lag vs LED, Cinema Gels)
// ============================================================================
void testPhotometricSolvers( const LightingTrackAndAutomationConfig& cfg ) {
	// 4A. Inverse-Square Constant-Illuminance Lock across distance 2 m -> 6 m (< 0.1% error).
	LightingTrackAndAutomationEngine eng( cfg );
	LightingRigDesc lockedKey{};
	lockedKey.rigId = 200u;
	lockedKey.rigKind = LightingRigKind::StaticFixture;
	lockedKey.shape = kAreaShapeIesSpot;
	lockedKey.basePositionCm = f3( 0.0f, 0.0f, 150.0f );
	lockedKey.subjectAimOffsetCm = f3( 0.0f, 0.0f, 150.0f );
	lockedKey.lockConstantIlluminanceLux = 250.0f;
	lockedKey.maxFixtureCandela = 500000.0f;
	eng.addRig( lockedKey );

	LightingSceneFrameInput scene{};
	scene.dtSec = 1.0f / 60.0f;
	const std::array<float, 5> distancesM = { { 2.0f, 3.0f, 4.0f, 5.0f, 6.0f } };
	float prevCd = 0.0f;
	for ( float dM : distancesM ) {
		scene.subjectPosCm = f3( dM * 100.0f, 0.0f, 0.0f );
		eng.evaluateFrame( scene );
		const AutomatedLightRigState* st = eng.findRigState( 200u );
		CHECK( st != nullptr && st->isAllFinite() );
		CHECK( !st->constantIlluminanceClamped );
		const float relErr = std::fabs( st->evaluatedSubjectIlluminanceLux - 250.0f ) / 250.0f;
		CHECK( relErr < 0.001f );
		CHECK_NEAR( st->peakCandela, 250.0f * dM * dM, 0.25f );
		CHECK( st->peakCandela > prevCd );
		prevCd = st->peakCandela;
	}
	// Extreme distance clamps cleanly at maxFixtureCandela.
	scene.subjectPosCm = f3( 8000.0f, 0.0f, 0.0f ); // 80 m -> needs 1.6M cd > 500k cd cap
	eng.evaluateFrame( scene );
	CHECK( eng.findRigState( 200u )->constantIlluminanceClamped );

	// 4B. Automated Key-to-Fill 4:1 Contrast Ratio Lock across dynamic key fades & movement.
	LightingTrackAndAutomationEngine ratioEng( cfg );
	LightingRigDesc masterKey{};
	masterKey.rigId = 210u;
	masterKey.groupId = LightGroupId::Key;
	masterKey.basePositionCm = f3( 200.0f, 200.0f, 250.0f );
	masterKey.baseLuminousFluxLm = 12000.0f;
	masterKey.baseIntensityScalar = 1.0f;
	ratioEng.addRig( masterKey );

	LightingRigDesc slaveFill{};
	slaveFill.rigId = 211u;
	slaveFill.groupId = LightGroupId::Fill;
	slaveFill.basePositionCm = f3( -280.0f, -150.0f, 210.0f );
	slaveFill.contrastLockMasterRigId = 210u;
	slaveFill.targetKeyToFillRatio = 4.0f;
	slaveFill.contrastConvention = ContrastRatioConvention::DirectKeyToFill;
	ratioEng.addRig( slaveFill );

	LightingRigDesc combinedFill{};
	combinedFill.rigId = 212u;
	combinedFill.groupId = LightGroupId::Fill;
	combinedFill.basePositionCm = f3( -240.0f, 180.0f, 200.0f );
	combinedFill.contrastLockMasterRigId = 210u;
	combinedFill.targetKeyToFillRatio = 4.0f;
	combinedFill.contrastConvention = ContrastRatioConvention::CombinedHighlightToShadow;
	ratioEng.addRig( combinedFill );

	LightingSceneFrameInput rScene{};
	rScene.dtSec = 1.0f / 60.0f;
	const std::array<float, 5> keyFades = { { 1.0f, 0.72f, 0.40f, 0.15f, 0.88f } };
	for ( size_t i = 0u; i < keyFades.size(); ++i ) {
		ratioEng.setRigBaseIntensity( 210u, keyFades[i] );
		rScene.subjectPosCm = f3( static_cast<float>( i ) * 45.0f, 0.0f, 0.0f );
		ratioEng.evaluateFrame( rScene );
		const AutomatedLightRigState* kSt = ratioEng.findRigState( 210u );
		const AutomatedLightRigState* fSt = ratioEng.findRigState( 211u );
		const AutomatedLightRigState* cSt = ratioEng.findRigState( 212u );
		CHECK( kSt != nullptr && fSt != nullptr && cSt != nullptr );
		const float directRatio = kSt->evaluatedSubjectIlluminanceLux / fSt->evaluatedSubjectIlluminanceLux;
		CHECK_NEAR( directRatio, 4.0f, 0.01f );
		CHECK_NEAR( fSt->evaluatedKeyToFillRatio, 4.0f, 0.01f );
		const float combinedRatio =
			( kSt->evaluatedSubjectIlluminanceLux + cSt->evaluatedSubjectIlluminanceLux ) /
			cSt->evaluatedSubjectIlluminanceLux;
		CHECK_NEAR( combinedRatio, 4.0f, 0.01f );
		CHECK_NEAR( cSt->evaluatedKeyToFillRatio, 4.0f, 0.01f );
	}

	// 4C. Tungsten Thermal Filament Lag vs LED Instantaneous Response.
	LightingTrackAndAutomationEngine thermalEng( cfg );
	LightingRigDesc tungsten{};
	tungsten.rigId = 220u;
	tungsten.emitterTech = LampEmitterTechnology::TungstenIncandescent;
	tungsten.baseColorTemperatureK = 3200.0f;
	tungsten.baseIntensityScalar = 1.0f;
	thermalEng.addRig( tungsten );

	LightingRigDesc led{};
	led.rigId = 221u;
	led.emitterTech = LampEmitterTechnology::LedSolidState;
	led.baseColorTemperatureK = 3200.0f;
	led.baseIntensityScalar = 1.0f;
	thermalEng.addRig( led );

	LightingSceneFrameInput tScene{};
	tScene.dtSec = 1.0f / 60.0f;
	thermalEng.evaluateFrame( tScene );
	CHECK_NEAR( thermalEng.findRigState( 220u )->colorTemperatureK, 3200.0f, 2.0f );

	// Cut both fixtures abruptly to 0.0.
	thermalEng.setRigBaseIntensity( 220u, 0.0f );
	thermalEng.setRigBaseIntensity( 221u, 0.0f );
	thermalEng.evaluateFrame( tScene );

	// LED must hit 0 immediately on frame 1; Tungsten retains strong thermal afterglow.
	CHECK_NEAR( thermalEng.findRigState( 221u )->intensityScalar, 0.0f, 1e-5f );
	CHECK( thermalEng.findRigState( 220u )->intensityScalar > 0.80f );

	// Cool for ~0.75 s (45 frames): Tungsten still shows ember afterglow and CCT < 2200 K.
	for ( uint32_t f = 0u; f < 44u; ++f ) {
		thermalEng.evaluateFrame( tScene );
	}
	const AutomatedLightRigState* tungCooled = thermalEng.findRigState( 220u );
	CHECK( tungCooled->intensityScalar > 0.01f && tungCooled->intensityScalar < 0.20f );
	CHECK( tungCooled->colorTemperatureK < 2200.0f && tungCooled->colorTemperatureK >= 1850.0f );
	CHECK_NEAR( thermalEng.findRigState( 221u )->colorTemperatureK, 3200.0f, 2.0f );

	// 4D. Calibrated Rosco/Lee Cinema Gel Crossfade Library.
	const CinemaGelSample ctoFull =
		evaluateCinemaGelCrossfade( CinemaGelId::FullCTO, CinemaGelId::FullCTB, 0.0f );
	const CinemaGelSample ctoMid =
		evaluateCinemaGelCrossfade( CinemaGelId::FullCTO, CinemaGelId::FullCTB, 0.5f );
	const CinemaGelSample ctbFull =
		evaluateCinemaGelCrossfade( CinemaGelId::FullCTO, CinemaGelId::FullCTB, 1.0f );
	CHECK( ctoFull.miredShift > 150.0f && ctbFull.miredShift < -130.0f );
	CHECK( ctoMid.miredShift < ctoFull.miredShift && ctoMid.miredShift > ctbFull.miredShift );
	const float warmedCct = applyMiredShiftToKelvin( 5600.0f, ctoFull.miredShift );
	CHECK( warmedCct > 2800.0f && warmedCct < 3400.0f );
	for ( uint32_t g = 0u; g < kCinemaGelCount; ++g ) {
		const CinemaGelSpec& sp = cinemaGelSpec( static_cast<CinemaGelId>( g ) );
		CHECK( sp.luminousTransmission > 0.0f && sp.luminousTransmission <= 1.0f );
	}

	std::cout
		<< "[PASS] Suite 4: Constant-Illuminance Lock (<0.1% err), 4:1 Contrast Lock, Tungsten Lag (cooled CCT="
		<< tungCooled->colorTemperatureK << " K), 12-gel crossfade library\n";
}

// ============================================================================
// Suite 5: DMX-512 Show Control Cue Stack & All 7 Practical Modulators
// ============================================================================
void testDmxCueStackAndPracticalModulators( const LightingTrackAndAutomationConfig& cfg ) {
	LightingTrackAndAutomationEngine eng( cfg );

	LightingRigDesc rigA{};
	rigA.rigId = 300u;
	rigA.groupId = LightGroupId::Key;
	eng.addRig( rigA );

	LightingRigDesc rigB{};
	rigB.rigId = 301u;
	rigB.groupId = LightGroupId::Fill;
	eng.addRig( rigB );

	const std::array<DmxRigCueTarget, 2> cue10Targets = { {
		DmxRigCueTarget{ 300u, 0.2f, 5600.0f, CinemaGelId::None, 0.0f, 35.0f },
		DmxRigCueTarget{ 301u, 1.0f, 5600.0f, CinemaGelId::None, 0.0f, 35.0f },
	} };
	const std::array<DmxRigCueTarget, 2> cue20Targets = { {
		DmxRigCueTarget{ 300u, 1.0f, 3200.0f, CinemaGelId::DeepCrimson, 0.8f, 22.0f },
		DmxRigCueTarget{ 301u, 0.2f, 3200.0f, CinemaGelId::None, 0.0f, 45.0f },
	} };
	const std::array<DmxRigCueTarget, 2> cue30Targets = { {
		DmxRigCueTarget{ 300u, 0.75f, 4800.0f, CinemaGelId::HalfCTO, 0.5f, 30.0f },
		DmxRigCueTarget{ 301u, 0.75f, 4800.0f, CinemaGelId::None, 0.0f, 30.0f },
	} };

	eng.addDmxCue( 10u, cue10Targets, 0.0f, 0.0f, 0.0f, -1.0f, 0u, DimmerCurveProfile::Linear );
	eng.addDmxCue( 20u, cue20Targets, 1.0f, 4.0f, 0.2f, 1.5f, 30u, DimmerCurveProfile::Linear );
	eng.addDmxCue( 30u, cue30Targets, 0.5f, 0.5f, 0.0f, -1.0f, 0u, DimmerCurveProfile::Cie1931Perceptual );

	LightingSceneFrameInput scene{};
	scene.dtSec = 0.05f;
	CHECK( eng.goDmxCue( 10u ) );
	eng.evaluateFrame( scene );
	CHECK_NEAR( eng.findRigState( 300u )->intensityScalar, 0.2f, 1e-4f );
	CHECK_NEAR( eng.findRigState( 301u )->intensityScalar, 1.0f, 1e-4f );

	// Fire Cue 20: 0.2s delay, 1.0s UpFade (Rig A 0.2->1.0), 4.0s DownFade (Rig B 1.0->0.2), 1.5s AutoFollow ->
	// Cue 30.
	CHECK( eng.goDmxCue( 20u ) );
	// 2 steps = 0.10s (still in delay window).
	eng.evaluateFrame( scene );
	eng.evaluateFrame( scene );
	CHECK_NEAR( eng.findRigState( 300u )->intensityScalar, 0.2f, 1e-4f );
	CHECK_NEAR( eng.findRigState( 301u )->intensityScalar, 1.0f, 1e-4f );

	// Advance 12 more steps -> total elapsed = 0.70s (0.50s past delay):
	// Rig A: 0.5/1.0 = 50% up -> 0.2 + 0.8*0.5 = 0.60; Rig B: 0.5/4.0 = 12.5% down -> 1.0 - 0.8*0.125 = 0.90.
	for ( uint32_t k = 0u; k < 12u; ++k ) {
		eng.evaluateFrame( scene );
	}
	CHECK_NEAR( eng.findRigState( 300u )->intensityScalar, 0.60f, 1e-3f );
	CHECK_NEAR( eng.findRigState( 301u )->intensityScalar, 0.90f, 1e-3f );

	// Advance past 1.5s AutoFollow -> Cue 30 activates automatically.
	for ( uint32_t k = 0u; k < 18u; ++k ) {
		eng.evaluateFrame( scene );
	}
	CHECK( eng.activeDmxCueId() == 30u );

	// Group Submaster & Grand Master Blackout.
	for ( uint32_t k = 0u; k < 15u; ++k ) {
		eng.evaluateFrame( scene );
	}
	const float keyBeforeSub = eng.findRigState( 300u )->intensityScalar;
	const float fillBeforeSub = eng.findRigState( 301u )->intensityScalar;
	eng.setGroupSubmaster( LightGroupId::Key, 0.5f );
	eng.evaluateFrame( scene );
	CHECK_NEAR( eng.findRigState( 300u )->intensityScalar, keyBeforeSub * 0.5f, 1e-3f );
	CHECK_NEAR( eng.findRigState( 301u )->intensityScalar, fillBeforeSub, 1e-3f );

	eng.setBlackout( true );
	eng.evaluateFrame( scene );
	CHECK_NEAR( eng.findRigState( 300u )->intensityScalar, 0.0f, 1e-6f );
	CHECK_NEAR( eng.findRigState( 301u )->intensityScalar, 0.0f, 1e-6f );

	// 5B. All 7 Procedural Practical Modulators produce finite, physically distinct waveforms.
	const std::array<PracticalModulatorKind, 7> mods = { {
		PracticalModulatorKind::FireCandlePlume,
		PracticalModulatorKind::FluorescentBallastFault,
		PracticalModulatorKind::ArcWelderStrobe,
		PracticalModulatorKind::LightningStormPulse,
		PracticalModulatorKind::PassingTrainWindows,
		PracticalModulatorKind::WaterCausticBounce,
		PracticalModulatorKind::EmergencyDualBeacon,
	} };

	std::array<float, 7> meanVals{};
	std::array<float, 7> minVals{};
	std::array<float, 7> maxVals{};
	for ( size_t m = 0u; m < mods.size(); ++m ) {
		float mn = 1e9f;
		float mx = -1e9f;
		double sum = 0.0;
		bool sawWarmDip = false;
		bool sawGreenDuv = false;
		bool sawCoolSpike = false;
		bool sawColorSwap = false;
		for ( uint32_t s = 0u; s < 240u; ++s ) {
			const double t = static_cast<double>( s ) * ( 4.0 / 240.0 );
			const PracticalModulatorOutput o = evaluatePracticalModulator( mods[m], t, 0.42f, 1.0f );
			CHECK( std::isfinite( o.intensityMultiplier ) && std::isfinite( o.cctDeltaK ) &&
				   std::isfinite( o.duvDelta ) && std::isfinite( o.rotationDegDelta ) &&
				   std::isfinite( o.colorMultiplierRgb.x ) && std::isfinite( o.colorMultiplierRgb.y ) &&
				   std::isfinite( o.colorMultiplierRgb.z ) );
			mn = std::min( mn, o.intensityMultiplier );
			mx = std::max( mx, o.intensityMultiplier );
			sum += static_cast<double>( o.intensityMultiplier );
			if ( o.cctDeltaK < -50.0f ) {
				sawWarmDip = true;
			}
			if ( o.duvDelta > 0.005f ) {
				sawGreenDuv = true;
			}
			if ( o.cctDeltaK > 500.0f ) {
				sawCoolSpike = true;
			}
			if ( std::fabs( o.colorMultiplierRgb.x - o.colorMultiplierRgb.z ) > 0.4f ) {
				sawColorSwap = true;
			}
		}
		minVals[m] = mn;
		maxVals[m] = mx;
		meanVals[m] = static_cast<float>( sum / 240.0 );
		CHECK( mx - mn > 0.25f );
		if ( mods[m] == PracticalModulatorKind::FireCandlePlume ) {
			CHECK( sawWarmDip );
		} else if ( mods[m] == PracticalModulatorKind::FluorescentBallastFault ) {
			CHECK( sawGreenDuv && mn < 0.35f );
		} else if ( mods[m] == PracticalModulatorKind::ArcWelderStrobe ) {
			CHECK( sawCoolSpike && mx > 1.30f );
		} else if ( mods[m] == PracticalModulatorKind::LightningStormPulse ) {
			CHECK( sawCoolSpike && mn < 0.05f );
		} else if ( mods[m] == PracticalModulatorKind::PassingTrainWindows ) {
			CHECK( mn < 0.10f && mx > 0.90f );
		} else if ( mods[m] == PracticalModulatorKind::WaterCausticBounce ) {
			CHECK( mn >= 0.35f && mx <= 1.75f );
		} else if ( mods[m] == PracticalModulatorKind::EmergencyDualBeacon ) {
			CHECK( sawColorSwap );
		}
	}
	// Confirm waveforms are mutually distinct by mean/range signatures.
	for ( size_t a = 0u; a < mods.size(); ++a ) {
		for ( size_t b = a + 1u; b < mods.size(); ++b ) {
			const float diff = std::fabs( meanVals[a] - meanVals[b] ) + std::fabs( maxVals[a] - maxVals[b] ) +
							   std::fabs( minVals[a] - minVals[b] );
			CHECK( diff > 0.05f );
		}
	}

	std::cout << "[PASS] Suite 5: DMX Cue Stack (split Up/Down fade, AutoFollow, Submasters, Blackout) + 7 "
				 "Modulators\n";
}

// ============================================================================
// Suite 6: Four Composable Automation Pillars (Location + Event/Trigger +
//          Temporal + Effect-Based) Standalone & Composed Simultaneously!
// ============================================================================
void testFourPillarComposableAutomation( const LightingTrackAndAutomationConfig& cfg ) {
	// 6A. Pillar 1: Location-Based Automation (All 5 Volume Shapes + Smooth Feather + Priority Blend).
	ArcLengthSpline corridorSpline{};
	corridorSpline.addKnot( LightingSplineKnot{ f3( 0.0f, 500.0f, 100.0f ), f3( 100.0f, 500.0f, 100.0f ) } );
	corridorSpline.addKnot( LightingSplineKnot{ f3( 400.0f, 500.0f, 100.0f ), f3( 500.0f, 500.0f, 100.0f ) } );
	corridorSpline.rebuildArcLengthTable();

	const auto vSphere = LightingAutomationVolume::makeSphere( 1u, 10, f3( 0.0f, 0.0f, 0.0f ), 100.0f, 100.0f );
	const auto vCapsule = LightingAutomationVolume::makeCapsule( 2u, 10, f3( 0.0f, 200.0f, 0.0f ),
																 f3( 200.0f, 200.0f, 0.0f ), 50.0f, 50.0f );
	const auto vSpline = LightingAutomationVolume::makeSplineCorridor( 3u, 10, &corridorSpline, 60.0f, 60.0f );
	const auto vAlt = LightingAutomationVolume::makeAltitudeBand( 4u, 10, 200.0f, 400.0f, 100.0f );
	CHECK_NEAR( vSphere.evaluateWeight( f3( 0.0f, 0.0f, 0.0f ) ), 1.0f, 1e-5f );
	CHECK_NEAR( vSphere.evaluateWeight( f3( 150.0f, 0.0f, 0.0f ) ), 0.5f, 1e-4f );
	CHECK_NEAR( vSphere.evaluateWeight( f3( 250.0f, 0.0f, 0.0f ) ), 0.0f, 1e-5f );
	CHECK_NEAR( vCapsule.evaluateWeight( f3( 100.0f, 200.0f, 0.0f ) ), 1.0f, 1e-5f );
	CHECK_NEAR( vSpline.evaluateWeight( f3( 200.0f, 500.0f, 100.0f ) ), 1.0f, 1e-5f );
	CHECK_NEAR( vAlt.evaluateWeight( f3( 0.0f, 0.0f, 300.0f ) ), 1.0f, 1e-5f );
	CHECK_NEAR( vAlt.evaluateWeight( f3( 0.0f, 0.0f, 450.0f ) ), 0.5f, 1e-4f );
	CHECK_NEAR( vAlt.evaluateWeight( f3( 0.0f, 0.0f, 600.0f ) ), 0.0f, 1e-5f );

	LightingTrackAndAutomationEngine locEng( cfg );
	LightingRigDesc locKey{};
	locKey.rigId = 400u;
	locKey.baseColorTemperatureK = 5600.0f;
	locKey.baseVolumetricScatterGain = 1.0f;
	locEng.addRig( locKey );

	auto corridorBox = LightingAutomationVolume::makeBox( 10u, 20, f3( 500.0f, 0.0f, 100.0f ),
														  f3( 100.0f, 100.0f, 150.0f ), 100.0f );
	corridorBox.addParamTarget( LightingParamId::ColorTemperatureK, 3000.0f, AutomationBlendMode::Override );
	corridorBox.addParamTarget( LightingParamId::VolumetricScatterGain, 3.0f, AutomationBlendMode::Override );
	locEng.addSpatialVolume( corridorBox );

	LightingSceneFrameInput locScene{};
	locScene.subjectPosCm = f3( 100.0f, 0.0f, 100.0f ); // Sunlit plaza outside
	locEng.evaluateFrame( locScene );
	CHECK_NEAR( locEng.findRigState( 400u )->colorTemperatureK, 5600.0f, 1.0f );

	locScene.subjectPosCm = f3( 350.0f, 0.0f, 100.0f ); // Halfway through feather band (sdf = 50 / 100)
	locEng.evaluateFrame( locScene );
	CHECK_NEAR( locEng.findRigState( 400u )->colorTemperatureK, 4300.0f, 2.0f );
	CHECK_NEAR( locEng.findRigState( 400u )->volumetricScatterGain, 2.0f, 0.01f );

	locScene.subjectPosCm = f3( 500.0f, 0.0f, 100.0f ); // Core of shadowed corridor
	locEng.evaluateFrame( locScene );
	CHECK_NEAR( locEng.findRigState( 400u )->colorTemperatureK, 3000.0f, 1.0f );
	CHECK_NEAR( locEng.findRigState( 400u )->volumetricScatterGain, 3.0f, 0.01f );

	// 6B. Pillar 2: Event / Trigger-Based Automation + Bidirectional Spatial Marker Cue Sync.
	ArcLengthSpline markerRail{};
	markerRail.addKnot( LightingSplineKnot{ f3( 0.0f, 0.0f, 300.0f ), f3( 0.0f, 0.0f, 150.0f ) } );
	markerRail.addKnot( LightingSplineKnot{ f3( 600.0f, 0.0f, 300.0f ), f3( 600.0f, 0.0f, 150.0f ) } );
	markerRail.rebuildArcLengthTable();

	LightingTrackAndAutomationEngine trigEng( cfg );
	CueCapture cueCap{};
	trigEng.setCueCallback( &CueCapture::onCue, &cueCap );

	LightingRigDesc trolley{};
	trolley.rigId = 410u;
	trolley.rigKind = LightingRigKind::TimeSpeedTrolley;
	trolley.primarySpline = &markerRail;
	trolley.trolleySpeedCmPerSec = 300.0f;
	trigEng.addRig( trolley );

	LightingTriggerRule markerRule{};
	markerRule.triggerId = 1u;
	markerRule.kind = LightingTriggerKind::OnTrackMarker;
	markerRule.sourceRigId = 410u;
	markerRule.markerArcOrU = 300.0f; // Midpoint at t = 1.0 s
	markerRule.action = TriggerActionKind::EmitCueEvent;
	markerRule.actionCueId = 777u;
	markerRule.actionFadeDurationSec = 1.25f;
	markerRule.actionPayloadValue = 0.85f;
	markerRule.oneShot = true;
	trigEng.addTriggerRule( markerRule );

	// Conflict policy tests: IgnoreIfActive vs Queue.
	constexpr uint32_t kEvtAlarm = hashLightingEventName( "alarm_pulse" );
	LightingTriggerRule ignoreRule{};
	ignoreRule.triggerId = 2u;
	ignoreRule.kind = LightingTriggerKind::OnNamedEvent;
	ignoreRule.eventOrCueId = kEvtAlarm;
	ignoreRule.action = TriggerActionKind::ActivateTriggerEnvelope;
	ignoreRule.conflictPolicy = TriggerConflictPolicy::IgnoreIfActive;
	ignoreRule.activeDurationSec = 0.5f;
	trigEng.addTriggerRule( ignoreRule );

	LightingTriggerRule queueRule{};
	queueRule.triggerId = 3u;
	queueRule.kind = LightingTriggerKind::OnNamedEvent;
	queueRule.eventOrCueId = kEvtAlarm;
	queueRule.action = TriggerActionKind::ActivateTriggerEnvelope;
	queueRule.conflictPolicy = TriggerConflictPolicy::Queue;
	queueRule.activeDurationSec = 0.25f;
	trigEng.addTriggerRule( queueRule );

	LightingSceneFrameInput trigScene{};
	trigScene.dtSec = 0.05f;
	bool sawEmittedMarkerCue = false;
	for ( uint32_t step = 0u; step < 30u; ++step ) {
		if ( step == 2u || step == 3u ) {
			CHECK( trigEng.pushNamedEvent( kEvtAlarm, 1.0f ) );
		}
		trigScene.frameIndex = step;
		trigEng.evaluateFrame( trigScene );
		for ( const LightingCueEvent& ev : trigEng.emittedCueEvents() ) {
			if ( ev.cueId == 777u ) {
				sawEmittedMarkerCue = true;
				CHECK_NEAR( ev.fadeDurationSec, 1.25f, 1e-4f );
				CHECK_NEAR( ev.payloadValue, 0.85f, 1e-4f );
			}
		}
	}
	CHECK( sawEmittedMarkerCue );
	CHECK( cueCap.count == 1u && cueCap.lastEvent.cueId == 777u );
	CHECK( trigEng.triggerFireCount( 1u ) == 1u );
	CHECK( trigEng.triggerFireCount( 2u ) == 1u ); // IgnoreIfActive dropped second overlapping event
	CHECK( trigEng.triggerFireCount( 3u ) == 2u ); // Queue fired second after 0.25s activeDuration

	// 6C. Pillar 3: Temporal / Time-Based Automation (Multi-Clock, Scrub Parity, Diurnal, BPM, Interp Modes).
	LightingTrackAndAutomationEngine timeEng( cfg );
	LightingRigDesc timeRig{};
	timeRig.rigId = 420u;
	timeRig.rigKind = LightingRigKind::TimeSpeedTrolley;
	timeRig.primarySpline = &markerRail;
	timeRig.trolleySpeedCmPerSec = 100.0f;
	timeRig.practicalModulator = PracticalModulatorKind::WaterCausticBounce;
	timeRig.baseGoboRotationSpeedDps = 36.0f;
	timeEng.addRig( timeRig );

	LightingAutomationLane diurnalCct{};
	diurnalCct.laneId = 1u;
	diurnalCct.targetRigId = 420u;
	diurnalCct.param = LightingParamId::ColorTemperatureK;
	diurnalCct.driver = AutomationDriverKind::CameraCueOrTimeOfDay;
	diurnalCct.interp = AutomationInterpMode::Linear;
	diurnalCct.addKeyframe( 0.0f, 4000.0f );
	diurnalCct.addKeyframe( 6.0f, 2600.0f );
	diurnalCct.addKeyframe( 12.0f, 5600.0f );
	diurnalCct.addKeyframe( 18.0f, 2800.0f );
	diurnalCct.addKeyframe( 24.0f, 4000.0f );
	timeEng.addAutomationLane( diurnalCct );

	LightingAutomationLane beatFlux{};
	beatFlux.laneId = 2u;
	beatFlux.targetRigId = 420u;
	beatFlux.param = LightingParamId::LuminousFluxLm;
	beatFlux.driver = AutomationDriverKind::MusicalBeatPhase;
	beatFlux.interp = AutomationInterpMode::LogStops;
	beatFlux.loopDriver = true;
	beatFlux.loopPeriod = 1.0f;
	beatFlux.addKeyframe( 0.0f, 1000.0f );
	beatFlux.addKeyframe( 0.5f, 4000.0f );
	beatFlux.addKeyframe( 1.0f, 1000.0f );
	timeEng.addAutomationLane( beatFlux );

	LightingSceneFrameInput timeScene{};
	timeEng.setBpm( 120.0f ); // 2 beats/sec
	timeEng.setWorldTimeOfDayHours( 12.0f );
	timeEng.scrubToTime( 2.25, timeScene ); // 4.5 beats -> fractional beat phase 0.5 -> flux = 4000 lm
	const AutomatedLightRigState scrubA = *timeEng.findRigState( 420u );
	CHECK_NEAR( scrubA.colorTemperatureK, 5600.0f, 1.0f );
	CHECK_NEAR( scrubA.luminousFluxLm, 4000.0f, 2.0f );

	// Deterministic scrub parity: scrub away and scrub back -> bit-identical!
	timeEng.setWorldTimeOfDayHours( 6.0f );
	timeEng.scrubToTime( 0.5, timeScene );
	CHECK_NEAR( timeEng.findRigState( 420u )->colorTemperatureK, 2600.0f, 1.0f );
	timeEng.setWorldTimeOfDayHours( 12.0f );
	timeEng.scrubToTime( 2.25, timeScene );
	const AutomatedLightRigState scrubB = *timeEng.findRigState( 420u );
	CHECK( std::memcmp( &scrubA, &scrubB, sizeof( AutomatedLightRigState ) ) == 0 );

	// Pause freezes timeline clock; reverse rewinds it.
	timeEng.pause();
	timeScene.dtSec = 0.1f;
	timeEng.evaluateFrame( timeScene );
	CHECK_NEAR( timeEng.timeContext().timelineElapsedSec, 2.25, 1e-6 );
	timeEng.play();
	timeEng.setReversePlayback( true );
	timeEng.evaluateFrame( timeScene );
	CHECK_NEAR( timeEng.timeContext().timelineElapsedSec, 2.15, 1e-5 );

	// 6D. Pillar 4: Effect-Based Automation (Power-Grid Brownout + Blast Swing + Fog Scatter + Audio Gobo).
	LightingTrackAndAutomationEngine fxEng( cfg );

	LightingRigDesc brownoutLamp{};
	brownoutLamp.rigId = 430u;
	brownoutLamp.emitterTech = LampEmitterTechnology::TungstenIncandescent;
	brownoutLamp.baseColorTemperatureK = 3200.0f;
	brownoutLamp.baseIntensityScalar = 1.0f;
	fxEng.addRig( brownoutLamp );

	LightingRigDesc hangingLamp{};
	hangingLamp.rigId = 431u;
	hangingLamp.rigKind = LightingRigKind::HandheldLanternPendulum;
	hangingLamp.baseVolumetricScatterGain = 1.0f;
	hangingLamp.baseGoboRotationSpeedDps = 10.0f;
	fxEng.addRig( hangingLamp );

	// Brownout voltage sag binding (1.0 -> 0.55 sags intensity -> warms tungsten filament CCT!).
	EffectAutomationBinding brownoutBind{};
	brownoutBind.bindingId = 1u;
	brownoutBind.targetRigId = 430u;
	brownoutBind.channel = EffectChannelKind::PowerGridVoltage01;
	brownoutBind.targetParam = LightingParamId::IntensityScalar;
	brownoutBind.curve = EffectTransferCurve::Smoothstep;
	brownoutBind.blend = AutomationBlendMode::Multiply;
	brownoutBind.inputMin = 0.5f;
	brownoutBind.inputMax = 1.0f;
	brownoutBind.outputAtZero = 0.08f;
	brownoutBind.outputAtOne = 1.0f;
	brownoutBind.attackSec = 0.03f;
	brownoutBind.releaseSec = 0.04f;
	fxEng.addEffectBinding( brownoutBind );

	// Blast overpressure binding -> pendulum swing impulse + dust volumetric scatter surge!
	EffectAutomationBinding blastBind{};
	blastBind.bindingId = 2u;
	blastBind.targetRigId = 431u;
	blastBind.channel = EffectChannelKind::BlastOverpressurePa;
	blastBind.targetParam = LightingParamId::VolumetricScatterGain;
	blastBind.curve = EffectTransferCurve::ThresholdKnee;
	blastBind.blend = AutomationBlendMode::Additive;
	blastBind.inputMin = 0.0f;
	blastBind.inputMax = 20000.0f;
	blastBind.thresholdKnee01 = 0.1f;
	blastBind.outputAtZero = 0.0f;
	blastBind.outputAtOne = 4.0f;
	blastBind.attackSec = 0.01f;
	blastBind.releaseSec = 0.40f;
	blastBind.pendulumImpulseGain = 1.5f;
	fxEng.addEffectBinding( blastBind );

	// Wetness/Fog volumetric scatter surge + AudioBass gobo spin + CustomChannel 3.
	EffectAutomationBinding fogBind{};
	fogBind.bindingId = 3u;
	fogBind.targetRigId = 431u;
	fogBind.channel = EffectChannelKind::WetnessAndFog01;
	fogBind.targetParam = LightingParamId::VolumetricScatterGain;
	fogBind.curve = EffectTransferCurve::Linear;
	fogBind.blend = AutomationBlendMode::Additive;
	fogBind.outputAtZero = 0.0f;
	fogBind.outputAtOne = 2.5f;
	fogBind.attackSec = 0.0f;
	fogBind.releaseSec = 0.0f;
	fxEng.addEffectBinding( fogBind );

	EffectAutomationBinding audioGoboBind{};
	audioGoboBind.bindingId = 4u;
	audioGoboBind.targetRigId = 431u;
	audioGoboBind.channel = EffectChannelKind::AudioBass01;
	audioGoboBind.targetParam = LightingParamId::GoboRotationSpeedDps;
	audioGoboBind.curve = EffectTransferCurve::Power;
	audioGoboBind.curveExponent = 1.5f;
	audioGoboBind.blend = AutomationBlendMode::Additive;
	audioGoboBind.outputAtZero = 0.0f;
	audioGoboBind.outputAtOne = 120.0f;
	audioGoboBind.attackSec = 0.0f;
	audioGoboBind.releaseSec = 0.0f;
	fxEng.addEffectBinding( audioGoboBind );

	LightingSceneFrameInput fxScene{};
	fxScene.dtSec = 1.0f / 60.0f;
	fxScene.effects.powerGridVoltage01 = 1.0f;
	fxEng.evaluateFrame( fxScene );
	CHECK_NEAR( fxEng.findRigState( 430u )->colorTemperatureK, 3200.0f, 2.0f );

	// Trigger brownout + blast + fog + bass!
	fxScene.effects.powerGridVoltage01 = 0.52f;
	fxScene.effects.blastOverpressurePa = 18000.0f;
	fxScene.effects.blastImpulseDir = f3( 1.0f, 0.0f, 0.0f );
	fxScene.effects.wetnessAndFog01 = 0.8f;
	fxScene.effects.audioBass01 = 1.0f;
	float peakBlastSwingRad = 0.0f;
	float peakBlastScatter = 0.0f;
	for ( uint32_t f = 0u; f < 45u; ++f ) {
		if ( f == 2u ) {
			fxScene.effects.blastOverpressurePa = 0.0f; // Brief shockwave pulse
		}
		fxEng.evaluateFrame( fxScene );
		const AutomatedLightRigState* lanternCur = fxEng.findRigState( 431u );
		peakBlastSwingRad = std::max( peakBlastSwingRad, std::fabs( lanternCur->pendulumAngleXRad ) );
		peakBlastScatter = std::max( peakBlastScatter, lanternCur->volumetricScatterGain );
	}
	const AutomatedLightRigState* saggedTung = fxEng.findRigState( 430u );
	const AutomatedLightRigState* blastedLantern = fxEng.findRigState( 431u );
	CHECK( saggedTung->intensityScalar < 0.25f );
	CHECK( saggedTung->colorTemperatureK < 2500.0f ); // Brownout warm-sag!
	CHECK( peakBlastSwingRad > 0.05f );
	CHECK( peakBlastScatter > 4.0f ); // Blast dust + fog surge!
	CHECK( blastedLantern->volumetricScatterGain > 2.8f );
	CHECK_NEAR( blastedLantern->goboRotationSpeedDps, 130.0f, 0.5f );

	// 6E. Simultaneous Composition of ALL FOUR Pillars (Location + Event/Trigger + Temporal + Effect)!
	LightingTrackAndAutomationEngine quadEng( cfg );
	LightingRigDesc heroKey{};
	heroKey.rigId = 500u;
	heroKey.baseColorTemperatureK = 5600.0f;
	heroKey.baseIntensityScalar = 1.0f;
	heroKey.baseVolumetricScatterGain = 1.0f;
	quadEng.addRig( heroKey );

	// Pillar 1 (Location): Box sets CCT = 3400K (prio 10)
	auto quadBox = LightingAutomationVolume::makeBox( 50u, 10, f3( 0.0f, 0.0f, 0.0f ),
													  f3( 200.0f, 200.0f, 200.0f ), 50.0f );
	quadBox.addParamTarget( LightingParamId::ColorTemperatureK, 3400.0f, AutomationBlendMode::Override );
	quadEng.addSpatialVolume( quadBox );

	// Pillar 2 (Event/Trigger): Named event activates TriggerLocalAgeSec envelope adding +0.5 intensity (prio
	// 20)
	constexpr uint32_t kEvtSurge = hashLightingEventName( "combat_flash" );
	LightingTriggerRule surgeTrig{};
	surgeTrig.triggerId = 51u;
	surgeTrig.kind = LightingTriggerKind::OnNamedEvent;
	surgeTrig.eventOrCueId = kEvtSurge;
	surgeTrig.action = TriggerActionKind::ActivateTriggerEnvelope;
	surgeTrig.activeDurationSec = 1.0f;
	quadEng.addTriggerRule( surgeTrig );

	LightingAutomationLane trigEnvLane{};
	trigEnvLane.laneId = 52u;
	trigEnvLane.targetRigId = 500u;
	trigEnvLane.param = LightingParamId::IntensityScalar;
	trigEnvLane.driver = AutomationDriverKind::TriggerLocalAgeSec;
	trigEnvLane.driverSourceId = 51u;
	trigEnvLane.blend = AutomationBlendMode::Additive;
	trigEnvLane.priority = 20;
	trigEnvLane.addKeyframe( 0.0f, 0.5f );
	trigEnvLane.addKeyframe( 0.5f, 0.0f );
	quadEng.addAutomationLane( trigEnvLane );

	// Pillar 3 (Temporal): Timeline multiplies intensity by 2.0 at t >= 0.5s (prio 30)
	LightingAutomationLane temporalMult{};
	temporalMult.laneId = 53u;
	temporalMult.targetRigId = 500u;
	temporalMult.param = LightingParamId::IntensityScalar;
	temporalMult.driver = AutomationDriverKind::ElapsedTimeSec;
	temporalMult.blend = AutomationBlendMode::Multiply;
	temporalMult.priority = 30;
	temporalMult.addKeyframe( 0.0f, 1.0f );
	temporalMult.addKeyframe( 0.5f, 2.0f );
	quadEng.addAutomationLane( temporalMult );

	// Pillar 4 (Effect): Fog adds +2.0 volumetric scatter (prio 40)
	EffectAutomationBinding quadFog{};
	quadFog.bindingId = 54u;
	quadFog.targetRigId = 500u;
	quadFog.channel = EffectChannelKind::WetnessAndFog01;
	quadFog.targetParam = LightingParamId::VolumetricScatterGain;
	quadFog.blend = AutomationBlendMode::Additive;
	quadFog.priority = 40;
	quadFog.outputAtZero = 0.0f;
	quadFog.outputAtOne = 2.0f;
	quadFog.attackSec = 0.0f;
	quadFog.releaseSec = 0.0f;
	quadEng.addEffectBinding( quadFog );

	LightingSceneFrameInput qScene{};
	qScene.dtSec = 0.5f;
	qScene.subjectPosCm = f3( 0.0f, 0.0f, 0.0f );
	qScene.effects.wetnessAndFog01 = 1.0f;
	CHECK( quadEng.pushNamedEvent( kEvtSurge, 1.0f ) );
	quadEng.evaluateFrame( qScene );
	const AutomatedLightRigState* qSt = quadEng.findRigState( 500u );
	CHECK( qSt != nullptr && qSt->isAllFinite() );
	// Expected composed outputs:
	//  - Location CCT = 3400 K
	//  - Intensity = (base 1.0 + triggerEnv 0.5 at age 0) * temporalMult 2.0 at t=0.5s = 3.0
	//  - VolumetricScatter = base 1.0 + fog 2.0 = 3.0
	CHECK_NEAR( qSt->colorTemperatureK, 3400.0f, 1.0f );
	CHECK_NEAR( qSt->intensityScalar, 3.0f, 0.02f );
	CHECK_NEAR( qSt->volumetricScatterGain, 3.0f, 0.02f );

	std::cout << "[PASS] Suite 6: All 4 Automation Pillars (Location + Event/Trigger + Temporal + Effect) "
				 "standalone & composed\n";
}

// ============================================================================
// Suite 7: AreaLightGpuRecord & SpectralIlluminantSample Packing +
//          ScopedZeroAllocProbe (EXACT 0 Steady-State Heap Allocations!)
// ============================================================================
void testGpuPackingAndZeroAllocSteadyState( const LightingTrackAndAutomationConfig& cfg ) {
	ArcLengthSpline trackSpline{};
	trackSpline.addKnot( LightingSplineKnot{ f3( 0.0f, 0.0f, 360.0f ), f3( 0.0f, 0.0f, 150.0f ) } );
	trackSpline.addKnot( LightingSplineKnot{ f3( 400.0f, 200.0f, 380.0f ), f3( 400.0f, 100.0f, 150.0f ) } );
	trackSpline.addKnot( LightingSplineKnot{ f3( 800.0f, -120.0f, 360.0f ), f3( 800.0f, 0.0f, 150.0f ) } );
	trackSpline.rebuildArcLengthTable();

	LightingTrackAndAutomationEngine eng( cfg );

	LightingRigDesc r0{};
	r0.rigId = 1u;
	r0.rigKind = LightingRigKind::SubjectProjectedOverheadCart;
	r0.primarySpline = &trackSpline;
	r0.shape = kAreaShapeRect;
	r0.baseBarnDoorsDeg = simd_make_float4( 15.0f, 15.0f, 20.0f, 10.0f );
	r0.goboSlice = 2u;
	r0.lockConstantIlluminanceLux = 200.0f;
	eng.addRig( r0 );

	LightingRigDesc r1{};
	r1.rigId = 2u;
	r1.rigKind = LightingRigKind::RembrandtKeyFollow;
	r1.emitterTech = LampEmitterTechnology::TungstenIncandescent;
	r1.baseColorTemperatureK = 3200.0f;
	r1.baseGelA = CinemaGelId::HalfCTO;
	r1.baseGelMix01 = 0.5f;
	r1.yoke.enabled = true;
	eng.addRig( r1 );

	LightingRigDesc r2{};
	r2.rigId = 3u;
	r2.rigKind = LightingRigKind::GafferFlagOrBounceRig;
	r2.gafferKind = GafferModifierKind::BounceCard;
	r2.groupId = LightGroupId::Fill;
	r2.masterKeyRigId = 2u;
	r2.contrastLockMasterRigId = 2u;
	r2.targetKeyToFillRatio = 4.0f;
	eng.addRig( r2 );

	LightingRigDesc r3{};
	r3.rigId = 4u;
	r3.rigKind = LightingRigKind::EyeCatchlightFollow;
	r3.shape = kAreaShapeDisk;
	eng.addRig( r3 );

	LightingRigDesc r4{};
	r4.rigId = 5u;
	r4.rigKind = LightingRigKind::HandheldLanternPendulum;
	r4.practicalModulator = PracticalModulatorKind::FireCandlePlume;
	eng.addRig( r4 );

	auto vol = LightingAutomationVolume::makeSphere( 10u, 10, f3( 300.0f, 0.0f, 0.0f ), 250.0f, 120.0f );
	vol.addParamTarget( LightingParamId::VolumetricScatterGain, 2.5f, AutomationBlendMode::Override );
	eng.addSpatialVolume( vol );

	LightingAutomationLane lane{};
	lane.laneId = 10u;
	lane.targetRigId = 2u;
	lane.param = LightingParamId::ExposureOffsetEv;
	lane.driver = AutomationDriverKind::ElapsedTimeSec;
	lane.loopDriver = true;
	lane.loopPeriod = 2.0f;
	lane.addKeyframe( 0.0f, -0.5f );
	lane.addKeyframe( 1.0f, +0.5f );
	lane.addKeyframe( 2.0f, -0.5f );
	eng.addAutomationLane( lane );

	EffectAutomationBinding fx{};
	fx.bindingId = 10u;
	fx.targetRigId = 5u;
	fx.channel = EffectChannelKind::WetnessAndFog01;
	fx.targetParam = LightingParamId::VolumetricScatterGain;
	fx.blend = AutomationBlendMode::Additive;
	fx.outputAtZero = 0.0f;
	fx.outputAtOne = 1.5f;
	eng.addEffectBinding( fx );

	LightingTriggerRule tr{};
	tr.triggerId = 10u;
	tr.kind = LightingTriggerKind::OnEnterZone;
	tr.targetZoneId = 10u;
	tr.action = TriggerActionKind::EmitCueEvent;
	tr.actionCueId = 900u;
	eng.addTriggerRule( tr );

	std::array<AreaLightGpuRecord, 8> gpuOut{};
	std::array<engine::core::fields::SpectralIlluminantSample, 8> specOut{};
	LightingSceneFrameInput scene{};
	scene.dtSec = 1.0f / 60.0f;

	// Warmup frame to initialize projection/springs.
	eng.evaluateFrame( scene );

	// 2,000 steady-state frames strictly under ScopedZeroAllocProbe!
	uint64_t steadyAllocs = 0ull;
	size_t packedCount = 0u;
	size_t specCount = 0u;
	bool allFinite = true;
	{
		ScopedZeroAllocProbe probe;
		for ( uint32_t f = 0u; f < 2000u; ++f ) {
			const float u = static_cast<float>( f % 360u ) / 360.0f;
			scene.subjectPosCm = f3( u * 750.0f, std::sin( u * 6.283185f ) * 120.0f, 0.0f );
			scene.subjectVelCmPerSec = f3( 125.0f, std::cos( u * 6.283185f ) * 80.0f, 0.0f );
			scene.cameraPosCm = scene.subjectPosCm + f3( -260.0f, 0.0f, 165.0f );
			scene.effects.wetnessAndFog01 = 0.5f + 0.5f * std::sin( u * 6.283185f );
			scene.effects.audioBass01 = 0.5f + 0.5f * std::cos( u * 12.56637f );
			scene.frameIndex = f;

			eng.evaluateFrame( scene );
			packedCount = eng.packAreaLightGpuRecords( gpuOut );
			specCount = eng.exportSpectralIlluminants( specOut );
			for ( const AutomatedLightRigState& s : eng.evaluatedRigStates() ) {
				if ( !s.isAllFinite() ) {
					allFinite = false;
				}
			}
		}
		steadyAllocs = probe.allocations();
	}

	CHECK( allFinite );
	CHECK( steadyAllocs == 0ull );
	CHECK( packedCount == 5u );
	CHECK( specCount == 5u );

	// Validate packed 128-byte AreaLightGpuRecord basis orthonormality, barn-doors, gobo & finiteness.
	for ( size_t i = 0u; i < packedCount; ++i ) {
		const AreaLightGpuRecord& g = gpuOut[i];
		const simd_float3 t = f3( g.tangentHalfW.x, g.tangentHalfW.y, g.tangentHalfW.z );
		const simd_float3 b = f3( g.bitangentHalfH.x, g.bitangentHalfH.y, g.bitangentHalfH.z );
		const simd_float3 n = f3( g.normalPeak.x, g.normalPeak.y, g.normalPeak.z );
		CHECK_NEAR( simd_length( t ), 1.0f, 1e-4f );
		CHECK_NEAR( simd_length( b ), 1.0f, 1e-4f );
		CHECK_NEAR( simd_length( n ), 1.0f, 1e-4f );
		CHECK_NEAR( simd_dot( t, b ), 0.0f, 1e-4f );
		CHECK_NEAR( simd_dot( t, n ), 0.0f, 1e-4f );
		CHECK_NEAR( simd_dot( b, n ), 0.0f, 1e-4f );
		CHECK( std::isfinite( g.normalPeak.w ) && std::isfinite( g.colorScale.w ) &&
			   std::isfinite( g.goboTanHalfFov ) );
	}
	// Rig 0 had barn doors & gobo slice 2.
	CHECK( ( ( gpuOut[0].meta.x >> 8u ) & kAreaFlagBarnDoors ) != 0u );
	CHECK( ( ( gpuOut[0].meta.x >> 8u ) & kAreaFlagUseGobo ) != 0u );
	CHECK( ( ( gpuOut[0].meta.y >> 16u ) & 0xFFFFu ) == 2u );

	// Verify ObjC++ / Metal ABI coexistence outside the zero-alloc probe.
	@autoreleasepool {
		static_assert( sizeof( AreaLightGpuRecord ) == 128u );
		static_assert( sizeof( engine::core::fields::SpectralIlluminantSample ) == 32u );
		NSString* tag = @"LightingTrackAndAutomationVerified";
		CHECK( tag.length > 0u );
	}

	std::cout << "[PASS] Suite 7: AreaLightGpuRecord (128B) + SpectralIlluminantSample (32B) packing, "
				 "steadyAllocs="
			  << steadyAllocs << " (EXACT 0 across 2000 frames), 0 NaN/Inf\n";
}

// ============================================================================
// Suite 8: Blind Adversarial Review Regressions (P0/P1/P2 Root-Cause Proofs)
// ============================================================================
void testAdversarialReviewRegressions( const LightingTrackAndAutomationConfig& cfg ) {
	// 8A [P0]: AreaLightGpuRecord ABI, shape-aware areaM2 (Disk 5.09x, Tube), 4x area-luminance
	//          fix, kAreaFlagTexturedEmitter, and CPU/GPU 1:1 4:1 Key(Spot)-to-Fill(Rect) parity.
	{
		LightingTrackAndAutomationEngine eng( cfg );

		LightingRigDesc diskRig{};
		diskRig.rigId = 800u;
		diskRig.shape = kAreaShapeDisk;
		diskRig.basePositionCm = f3( 0.0f, 0.0f, 350.0f );
		diskRig.baseAimTargetCm = f3( 0.0f, 0.0f, 150.0f );
		diskRig.baseSoftboxWidthCm = 100.0f;
		diskRig.baseSoftboxHeightCm = 100.0f;
		diskRig.baseDiskRadiusCm = 25.0f;
		diskRig.baseLuminousFluxLm = 3000.0f;
		CHECK( eng.addRig( diskRig ) != kInvalidLightRigId );

		LightingRigDesc tubeRig{};
		tubeRig.rigId = 801u;
		tubeRig.shape = kAreaShapeTube;
		tubeRig.basePositionCm = f3( 10.0f, 20.0f, 350.0f );
		tubeRig.baseAimTargetCm = f3( 10.0f, 20.0f, 150.0f );
		tubeRig.baseSoftboxWidthCm = 120.0f;
		tubeRig.baseDiskRadiusCm = 2.0f;
		tubeRig.baseLuminousFluxLm = 2400.0f;
		CHECK( eng.addRig( tubeRig ) != kInvalidLightRigId );

		LightingRigDesc lockedRect{};
		lockedRect.rigId = 802u;
		lockedRect.shape = kAreaShapeRect;
		lockedRect.basePositionCm = f3( 200.0f, 0.0f, 150.0f );
		lockedRect.baseAimTargetCm = f3( 0.0f, 0.0f, 150.0f );
		lockedRect.baseSoftboxWidthCm = 100.0f;
		lockedRect.baseSoftboxHeightCm = 100.0f;
		lockedRect.lockConstantIlluminanceLux = 250.0f;
		lockedRect.emitterTexSlice = 3u;
		CHECK( eng.addRig( lockedRect ) != kInvalidLightRigId );

		LightingRigDesc spotKey{};
		spotKey.rigId = 803u;
		spotKey.groupId = LightGroupId::Key;
		spotKey.shape = kAreaShapeIesSpot;
		spotKey.basePositionCm = f3( 200.0f, 0.0f, 150.0f );
		spotKey.baseAimTargetCm = f3( 0.0f, 0.0f, 150.0f );
		spotKey.baseLuminousFluxLm = 12000.0f;
		CHECK( eng.addRig( spotKey ) != kInvalidLightRigId );

		LightingRigDesc rectFill{};
		rectFill.rigId = 804u;
		rectFill.groupId = LightGroupId::Fill;
		rectFill.shape = kAreaShapeRect;
		rectFill.basePositionCm = f3( -300.0f, 0.0f, 150.0f );
		rectFill.baseAimTargetCm = f3( 0.0f, 0.0f, 150.0f );
		rectFill.baseSoftboxWidthCm = 100.0f;
		rectFill.baseSoftboxHeightCm = 100.0f;
		rectFill.contrastLockMasterRigId = 803u;
		rectFill.targetKeyToFillRatio = 4.0f;
		rectFill.contrastConvention = ContrastRatioConvention::DirectKeyToFill;
		CHECK( eng.addRig( rectFill ) != kInvalidLightRigId );

		LightingRigDesc bounceFill{};
		bounceFill.rigId = 805u;
		bounceFill.rigKind = LightingRigKind::GafferFlagOrBounceRig;
		bounceFill.gafferKind = GafferModifierKind::BounceCard;
		bounceFill.groupId = LightGroupId::Fill;
		bounceFill.masterKeyRigId = 803u;
		bounceFill.contrastLockMasterRigId = 803u;
		bounceFill.targetKeyToFillRatio = 4.0f;
		bounceFill.gafferDistanceCm = 200.0f;
		bounceFill.gafferHeightOffsetCm = 150.0f;
		bounceFill.bounceReflectance01 = 0.80f;
		bounceFill.baseSoftboxWidthCm = 100.0f;
		bounceFill.baseSoftboxHeightCm = 100.0f;
		CHECK( eng.addRig( bounceFill ) != kInvalidLightRigId );

		LightingSceneFrameInput sc{};
		sc.subjectPosCm = f3( 0.0f, 0.0f, 0.0f );
		eng.evaluateFrame( sc );

		// Disk area = pi * 0.25^2; luminanceNits = 3000 / (pi * areaM2) (fixing 5.09x softW*softH bug).
		const AutomatedLightRigState* dSt = eng.findRigState( 800u );
		CHECK( dSt != nullptr );
		const float expectedDiskAreaM2 = kLightTrackPi * 0.25f * 0.25f;
		const float expectedDiskNits = 3000.0f / ( kLightTrackPi * expectedDiskAreaM2 );
		CHECK_NEAR( dSt->luminanceNits, expectedDiskNits, 0.5f );
		CHECK_NEAR( dSt->evaluatedSubjectIlluminanceLux,
					( expectedDiskNits * expectedDiskAreaM2 ) / ( 2.0f * 2.0f ), 0.1f );
		const AreaLightGpuRecord dGpu = dSt->toAreaLightGpuRecord();
		CHECK( ( dGpu.meta.x & 0xFFu ) == kAreaShapeDisk );
		CHECK_NEAR( dGpu.tangentHalfW.w, 25.0f, 1e-4f );
		CHECK( ( ( dGpu.meta.x >> 8u ) & kAreaFlagTexturedEmitter ) == 0u );

		// Tube area = 2*pi*r*L + 4*pi*r^2; GPU packing matches AreaIesGoboLights.metal:310-312.
		const AutomatedLightRigState* tSt = eng.findRigState( 801u );
		CHECK( tSt != nullptr );
		const float expectedTubeAreaM2 =
			kLightTrackTwoPi * 0.02f * 1.20f + 4.0f * kLightTrackPi * 0.02f * 0.02f;
		const float expectedTubeNits = 2400.0f / ( kLightTrackPi * expectedTubeAreaM2 );
		CHECK_NEAR( tSt->luminanceNits, expectedTubeNits, 0.5f );
		const AreaLightGpuRecord tGpu = tSt->toAreaLightGpuRecord();
		CHECK( ( tGpu.meta.x & 0xFFu ) == kAreaShapeTube );
		const simd_float3 tubeA = f3( tGpu.posRadiusCm.x, tGpu.posRadiusCm.y, tGpu.posRadiusCm.z );
		const simd_float3 tubeB = f3( tGpu.tangentHalfW.x, tGpu.tangentHalfW.y, tGpu.tangentHalfW.z );
		const simd_float3 tubeMid = ( tubeA + tubeB ) * 0.5f;
		const simd_float3 tubeAxis = tubeB - tubeA;
		const float tubeLen = simd_length( tubeAxis );
		const simd_float3 tubeUnitAxis = tubeAxis / tubeLen;
		CHECK( simd_length( tubeMid - tSt->positionCm ) < 1e-3f );
		CHECK_NEAR( tubeLen, 120.0f, 1e-3f );
		CHECK_NEAR( tGpu.tangentHalfW.w, 2.0f, 1e-4f );
		CHECK( simd_length( f3( tGpu.bitangentHalfH.x, tGpu.bitangentHalfH.y, tGpu.bitangentHalfH.z ) -
							tubeUnitAxis ) < 1e-4f );
		CHECK_NEAR( tGpu.bitangentHalfH.w, 60.0f, 1e-3f );

		// Locked Rect: L = requiredCd / areaM2 = 1000 nits (NOT 4000!), flux = 1000*pi lm, textured flag set.
		const AutomatedLightRigState* lrSt = eng.findRigState( 802u );
		CHECK( lrSt != nullptr );
		CHECK_NEAR( lrSt->luminanceNits, 1000.0f, 0.25f );
		CHECK_NEAR( lrSt->luminousFluxLm, 1000.0f * kLightTrackPi, 0.5f );
		CHECK_NEAR( lrSt->evaluatedSubjectIlluminanceLux, 250.0f, 0.1f );
		const AreaLightGpuRecord lrGpu = lrSt->toAreaLightGpuRecord();
		CHECK( ( ( lrGpu.meta.x >> 8u ) & kAreaFlagTexturedEmitter ) != 0u );
		CHECK( ( lrGpu.meta.w & 0xFFFFu ) == 3u );

		// 4:1 Key(Spot) to Fill(Rect) & BounceCard GPU luminance parity at Grand Master = 1.0 AND 0.5!
		for ( float gm : { 1.0f, 0.5f } ) {
			eng.setGrandMaster( gm );
			eng.evaluateFrame( sc );
			const AutomatedLightRigState* kSt = eng.findRigState( 803u );
			const AutomatedLightRigState* fSt = eng.findRigState( 804u );
			const AutomatedLightRigState* bSt = eng.findRigState( 805u );
			CHECK( kSt != nullptr && fSt != nullptr && bSt != nullptr );
			CHECK_NEAR( kSt->evaluatedSubjectIlluminanceLux / fSt->evaluatedSubjectIlluminanceLux, 4.0f,
						0.01f );
			CHECK_NEAR( fSt->evaluatedKeyToFillRatio, 4.0f, 0.01f );
			CHECK_NEAR( kSt->evaluatedSubjectIlluminanceLux / bSt->evaluatedSubjectIlluminanceLux, 4.0f,
						0.01f );
			CHECK_NEAR( bSt->evaluatedKeyToFillRatio, 4.0f, 0.01f );

			const AreaLightGpuRecord kGpu = kSt->toAreaLightGpuRecord();
			const AreaLightGpuRecord fGpu = fSt->toAreaLightGpuRecord();
			const AreaLightGpuRecord bGpu = bSt->toAreaLightGpuRecord();
			const float gpuKeyIrr =
				( areaLuminance( f3( kGpu.colorScale.x, kGpu.colorScale.y, kGpu.colorScale.z ) ) *
				  kGpu.normalPeak.w * kGpu.colorScale.w ) /
				( kSt->subjectDistanceM * kSt->subjectDistanceM );
			const float fAreaM2 = ( 2.0f * fGpu.tangentHalfW.w * kLightTrackCmToM ) *
								  ( 2.0f * fGpu.bitangentHalfH.w * kLightTrackCmToM );
			const float gpuFillIrr =
				( areaLuminance( f3( fGpu.colorScale.x, fGpu.colorScale.y, fGpu.colorScale.z ) ) *
				  fGpu.normalPeak.w * fGpu.colorScale.w * fAreaM2 ) /
				( fSt->subjectDistanceM * fSt->subjectDistanceM );
			const float bAreaM2 = ( 2.0f * bGpu.tangentHalfW.w * kLightTrackCmToM ) *
								  ( 2.0f * bGpu.bitangentHalfH.w * kLightTrackCmToM );
			const float gpuBounceIrr =
				( areaLuminance( f3( bGpu.colorScale.x, bGpu.colorScale.y, bGpu.colorScale.z ) ) *
				  bGpu.normalPeak.w * bGpu.colorScale.w * bAreaM2 ) /
				( bSt->subjectDistanceM * bSt->subjectDistanceM );
			CHECK_NEAR( gpuKeyIrr / gpuFillIrr, 4.0f, 0.01f );
			CHECK_NEAR( gpuKeyIrr / gpuBounceIrr, 4.0f, 0.01f );
		}
	}

	// 8B [P1]: DMX Cue Preemption (tracking preservation), asymmetric colorFade, delay before 0-fade,
	//          explicit releaseDmxChannel/resetDmxCueStack.
	{
		LightingTrackAndAutomationEngine eng( cfg );
		LightingRigDesc rigA{};
		rigA.rigId = 810u;
		rigA.baseColorTemperatureK = 5600.0f;
		rigA.baseSpotOuterConeDeg = 40.0f;
		CHECK( eng.addRig( rigA ) != kInvalidLightRigId );

		LightingRigDesc rigB{};
		rigB.rigId = 811u;
		rigB.baseColorTemperatureK = 5600.0f;
		CHECK( eng.addRig( rigB ) != kInvalidLightRigId );

		// Cue 1: Sets Rig A to 3200K, FullCTO (mix 1.0), cone 20 deg instantly.
		const std::array<DmxRigCueTarget, 1> cue1 = { {
			DmxRigCueTarget{ 810u, 0.8f, 3200.0f, CinemaGelId::FullCTO, 1.0f, 20.0f },
		} };
		// Cue 2: Targets ONLY Rig B -> Rig A MUST preserve its CCT, Gel, and Cone!
		const std::array<DmxRigCueTarget, 1> cue2 = { {
			DmxRigCueTarget{ 811u, 0.4f, 4200.0f, CinemaGelId::None, 0.0f, 30.0f },
		} };
		// Cue 3: Targets Rig A dimmer only (CCT <= 0, gelMix < 0, cone <= 0 preserve current).
		const std::array<DmxRigCueTarget, 1> cue3 = { {
			DmxRigCueTarget{ 810u, 0.5f, 0.0f, CinemaGelId::None, -1.0f, 0.0f },
		} };
		// Cue 4: Asymmetric fade (up=0, down=4) changing Rig B CCT 4200 -> 2800 (must NOT snap on frame 0!).
		const std::array<DmxRigCueTarget, 1> cue4 = { {
			DmxRigCueTarget{ 811u, 0.8f, 2800.0f, CinemaGelId::None, -1.0f, 0.0f },
		} };
		// Cue 5: Zero-fade with 0.5s delay (must HOLD start values during delay!).
		const std::array<DmxRigCueTarget, 1> cue5 = { {
			DmxRigCueTarget{ 811u, 0.1f, 6500.0f, CinemaGelId::None, -1.0f, 0.0f },
		} };

		CHECK( eng.addDmxCue( 1u, cue1, 0.0f, 0.0f, 0.0f, -1.0f, 0u, DimmerCurveProfile::Linear ) );
		CHECK( eng.addDmxCue( 2u, cue2, 0.0f, 0.0f, 0.0f, -1.0f, 0u, DimmerCurveProfile::Linear ) );
		CHECK( eng.addDmxCue( 3u, cue3, 0.0f, 0.0f, 0.0f, -1.0f, 0u, DimmerCurveProfile::Linear ) );
		CHECK( eng.addDmxCue( 4u, cue4, 0.0f, 4.0f, 0.0f, -1.0f, 0u, DimmerCurveProfile::Linear ) );
		CHECK( eng.addDmxCue( 5u, cue5, 0.0f, 0.0f, 0.5f, -1.0f, 0u, DimmerCurveProfile::Linear ) );

		LightingSceneFrameInput sc{};
		sc.dtSec = 0.1f;
		CHECK( eng.goDmxCue( 1u ) );
		eng.evaluateFrame( sc );
		const float rigACctCue1 = eng.findRigState( 810u )->colorTemperatureK;
		const simd_float3 rigAColCue1 = eng.findRigState( 810u )->resolvedLinearColorRgb;
		CHECK_NEAR( eng.findRigState( 810u )->spotOuterConeDeg, 20.0f, 1e-3f );
		CHECK_NEAR( eng.findRigState( 810u )->gelMix01, 1.0f, 1e-4f );

		// Cue 2 targets only Rig B -> Rig A unchanged!
		CHECK( eng.goDmxCue( 2u ) );
		eng.evaluateFrame( sc );
		CHECK_NEAR( eng.findRigState( 810u )->colorTemperatureK, rigACctCue1, 1e-3f );
		CHECK( simd_length( eng.findRigState( 810u )->resolvedLinearColorRgb - rigAColCue1 ) < 1e-5f );
		CHECK_NEAR( eng.findRigState( 810u )->spotOuterConeDeg, 20.0f, 1e-3f );
		CHECK_NEAR( eng.findRigState( 810u )->gelMix01, 1.0f, 1e-4f );

		// Cue 3 updates Rig A dimmer only while preserving CCT/Gel/Cone!
		CHECK( eng.goDmxCue( 3u ) );
		eng.evaluateFrame( sc );
		CHECK_NEAR( eng.findRigState( 810u )->intensityScalar, 0.5f, 1e-4f );
		CHECK_NEAR( eng.findRigState( 810u )->colorTemperatureK, rigACctCue1, 1e-3f );
		CHECK_NEAR( eng.findRigState( 810u )->spotOuterConeDeg, 20.0f, 1e-3f );

		// Asymmetric Cue 4 (up=0, down=4): at t=0.5s CCT must still be fading (NOT snapped to 2800K).
		CHECK( eng.goDmxCue( 4u ) );
		for ( int k = 0; k < 5; ++k ) {
			eng.evaluateFrame( sc );
		}
		const float rigBCctMid = eng.findRigState( 811u )->colorTemperatureK;
		CHECK( rigBCctMid > 3800.0f && rigBCctMid < 4199.0f );

		// Zero-fade Cue 5 with 0.5s delay: at t=0.2s still at prior values; at t=0.6s snapped to target!
		const float rigBDimBefore5 = eng.findRigState( 811u )->intensityScalar;
		const float rigBCctBefore5 = eng.findRigState( 811u )->colorTemperatureK;
		CHECK( eng.goDmxCue( 5u ) );
		eng.evaluateFrame( sc );
		eng.evaluateFrame( sc );
		CHECK_NEAR( eng.findRigState( 811u )->intensityScalar, rigBDimBefore5, 1e-4f );
		CHECK_NEAR( eng.findRigState( 811u )->colorTemperatureK, rigBCctBefore5, 1e-2f );
		for ( int k = 0; k < 4; ++k ) {
			eng.evaluateFrame( sc );
		}
		CHECK_NEAR( eng.findRigState( 811u )->intensityScalar, 0.1f, 1e-4f );
		CHECK_NEAR( eng.findRigState( 811u )->colorTemperatureK, 6500.0f, 1.0f );

		// Explicit channel release restores Rig A back to base descriptor values.
		CHECK( eng.releaseDmxChannel( 810u ) );
		eng.evaluateFrame( sc );
		CHECK_NEAR( eng.findRigState( 810u )->colorTemperatureK, 5600.0f, 1.0f );
		CHECK_NEAR( eng.findRigState( 810u )->spotOuterConeDeg, 40.0f, 1e-3f );
		CHECK_NEAR( eng.findRigState( 810u )->gelMix01, 0.0f, 1e-4f );
		eng.resetDmxCueStack();
		CHECK( eng.activeDmxCueId() == 0u );
	}

	// 8C [P1]: Cinema Gel Base vs DMX Parity, Zero Double-Warming & Luminous Transmission.
	{
		LightingTrackAndAutomationEngine eng( cfg );

		LightingRigDesc bareRig{};
		bareRig.rigId = 820u;
		bareRig.baseColorTemperatureK = 5600.0f;
		bareRig.baseLuminousFluxLm = 10000.0f;
		CHECK( eng.addRig( bareRig ) != kInvalidLightRigId );

		LightingRigDesc baseGelRig = bareRig;
		baseGelRig.rigId = 821u;
		baseGelRig.baseGelA = CinemaGelId::FullCTO;
		baseGelRig.baseGelMix01 = 1.0f;
		CHECK( eng.addRig( baseGelRig ) != kInvalidLightRigId );

		LightingRigDesc dmxGelRig = bareRig;
		dmxGelRig.rigId = 822u;
		CHECK( eng.addRig( dmxGelRig ) != kInvalidLightRigId );

		LightingRigDesc halfMixRig = bareRig;
		halfMixRig.rigId = 823u;
		halfMixRig.baseGelA = CinemaGelId::FullCTO;
		halfMixRig.baseGelMix01 = 0.5f;
		CHECK( eng.addRig( halfMixRig ) != kInvalidLightRigId );

		const std::array<DmxRigCueTarget, 1> gelCue = { {
			DmxRigCueTarget{ 822u, 1.0f, 0.0f, CinemaGelId::FullCTO, 1.0f, 0.0f },
		} };
		CHECK( eng.addDmxCue( 1u, gelCue, 0.0f, 0.0f ) );
		CHECK( eng.goDmxCue( 1u ) );

		LightingSceneFrameInput sc{};
		eng.evaluateFrame( sc );

		const AutomatedLightRigState* bare = eng.findRigState( 820u );
		const AutomatedLightRigState* baseG = eng.findRigState( 821u );
		const AutomatedLightRigState* dmxG = eng.findRigState( 822u );
		const AutomatedLightRigState* halfG = eng.findRigState( 823u );
		CHECK( bare != nullptr && baseG != nullptr && dmxG != nullptr && halfG != nullptr );

		// Base gel and DMX gel MUST produce identical color, CCT, Duv, flux, and illuminance!
		CHECK( simd_length( baseG->resolvedLinearColorRgb - dmxG->resolvedLinearColorRgb ) < 1e-5f );
		CHECK_NEAR( baseG->colorTemperatureK, dmxG->colorTemperatureK, 1e-3f );
		CHECK_NEAR( baseG->duvTint, dmxG->duvTint, 1e-5f );
		CHECK_NEAR( baseG->luminousFluxLm, dmxG->luminousFluxLm, 1e-3f );
		CHECK_NEAR( baseG->evaluatedSubjectIlluminanceLux, dmxG->evaluatedSubjectIlluminanceLux, 1e-3f );

		// Single-application color oracle (zero double-warming): normalize(Planck(5600K) * FullCTO_rgb).
		const CinemaGelSpec& cto = cinemaGelSpec( CinemaGelId::FullCTO );
		const simd_float3 planck5600 = areaKelvinDuvToLinearRgb( 5600.0f, 0.0f );
		simd_float3 expectedSingle =
			simd_make_float3( planck5600.x * cto.transmissionR, planck5600.y * cto.transmissionG,
							  planck5600.z * cto.transmissionB );
		expectedSingle /= areaLuminance( expectedSingle );
		CHECK( simd_length( baseG->resolvedLinearColorRgb - expectedSingle ) < 1e-4f );
		CHECK_NEAR( baseG->colorTemperatureK, applyMiredShiftToKelvin( 5600.0f, cto.miredShift ), 0.5f );

		// Calibrated luminous transmission scales flux & lux by lerp(1.0, T, gelMix).
		CHECK_NEAR( baseG->luminousFluxLm, bare->luminousFluxLm * cto.luminousTransmission, 0.5f );
		CHECK_NEAR( baseG->evaluatedSubjectIlluminanceLux,
					bare->evaluatedSubjectIlluminanceLux * cto.luminousTransmission, 0.1f );
		const float halfTrans = 1.0f + ( cto.luminousTransmission - 1.0f ) * 0.5f;
		CHECK_NEAR( halfG->luminousFluxLm, bare->luminousFluxLm * halfTrans, 0.5f );
	}

	// 8D [P1]: Pendulum high-dt/high-zeta stability, dt==0 hold (no teleport), and nadir pan whip fix.
	{
		LightingTrackAndAutomationEngine eng( cfg );

		LightingRigDesc pend{};
		pend.rigId = 830u;
		pend.rigKind = LightingRigKind::HandheldLanternPendulum;
		pend.pendulumLengthCm = 5.0f;
		pend.pendulumDampingRatio = 5.0f;
		pend.pendulumMaxAngleDeg = 55.0f;
		CHECK( eng.addRig( pend ) != kInvalidLightRigId );

		LightingRigDesc crane{};
		crane.rigId = 831u;
		crane.rigKind = LightingRigKind::CondorCraneBoomRig;
		crane.craneBaseElevationCm = 200.0f;
		crane.craneExtendedElevationCm = 600.0f;
		crane.craneExtension01 = 0.0f;
		CHECK( eng.addRig( crane ) != kInvalidLightRigId );

		LightingRigDesc follow{};
		follow.rigId = 832u;
		follow.rigKind = LightingRigKind::RembrandtKeyFollow;
		follow.followOmega = 8.0f;
		CHECK( eng.addRig( follow ) != kInvalidLightRigId );

		LightingRigDesc search{};
		search.rigId = 833u;
		search.rigKind = LightingRigKind::SearchlightSweepRig;
		search.basePositionCm = f3( 0.0f, 0.0f, 500.0f );
		search.sweepCenterYawDeg = 0.0f;
		search.sweepHalfAngleDeg = 45.0f;
		search.sweepPitchDeg = -30.0f;
		search.searchlightLockOnRangeCm = 2000.0f;
		search.searchlightLockOnConeDeg = 35.0f;
		search.followOmega = 8.0f;
		CHECK( eng.addRig( search ) != kInvalidLightRigId );

		LightingRigDesc yokeRig{};
		yokeRig.rigId = 834u;
		yokeRig.rigKind = LightingRigKind::StaticFixture;
		yokeRig.basePositionCm = f3( 0.0f, 0.0f, 300.0f );
		yokeRig.baseAimTargetCm = f3( 100.0f, 100.0f, 200.0f );
		yokeRig.yoke.enabled = true;
		CHECK( eng.addRig( yokeRig ) != kInvalidLightRigId );
		CHECK( eng.resetRigYokeAngles( 834u, 0.0f, 0.0f ) );

		// Warmup frame to initialize follow & searchlight lock-on.
		LightingSceneFrameInput sc{};
		sc.dtSec = 1.0f / 60.0f;
		sc.subjectPosCm = f3( 600.0f, 0.0f, 0.0f );
		sc.subjectVelCmPerSec = f3( 0.0f, 0.0f, 0.0f );
		eng.evaluateFrame( sc );
		CHECK( eng.findRigState( 833u )->searchlightLockedOn );

		const float craneZBefore = eng.findRigState( 831u )->positionCm.z;
		const simd_float3 followPosBefore = eng.findRigState( 832u )->positionCm;
		const simd_float3 searchAimBefore = eng.findRigState( 833u )->aimTargetCm;
		const float yokeYawBefore = eng.findRigState( 834u )->yokeYawDeg;

		// dt == 0 MUST HOLD current state across crane, follow, searchlight, and yoke (NEVER teleport!).
		CHECK( eng.setRigCraneExtension( 831u, 1.0f ) );
		CHECK( eng.setRigBaseAimTarget( 834u, f3( -200.0f, 0.0f, 200.0f ) ) );
		sc.dtSec = 0.0f;
		sc.subjectPosCm = f3( 900.0f, 400.0f, 0.0f );
		eng.evaluateFrame( sc );
		CHECK_NEAR( eng.findRigState( 831u )->positionCm.z, craneZBefore, 1e-3f );
		CHECK( simd_length( eng.findRigState( 832u )->positionCm - followPosBefore ) < 1e-3f );
		CHECK( simd_length( eng.findRigState( 833u )->aimTargetCm - searchAimBefore ) < 1e-3f );
		CHECK_NEAR( eng.findRigState( 834u )->yokeYawDeg, yokeYawBefore, 1e-3f );

		// High-dt (0.5s) + high-zeta (5.0) + short L (5cm) + huge impulse MUST remain finite & bounded!
		const float maxRad = 55.0f * kLightTrackDegToRad;
		sc.dtSec = 0.5f;
		sc.subjectVelCmPerSec = f3( 2500.0f, -1800.0f, 0.0f );
		for ( int k = 0; k < 10; ++k ) {
			if ( k == 2 ) {
				sc.subjectVelCmPerSec = f3( 0.0f, 0.0f, 0.0f );
			}
			eng.evaluateFrame( sc );
			const AutomatedLightRigState* pSt = eng.findRigState( 830u );
			CHECK( pSt != nullptr && pSt->isAllFinite() );
			CHECK( std::fabs( pSt->pendulumAngleXRad ) <= maxRad + 1e-4f );
			CHECK( std::fabs( pSt->pendulumAngleYRad ) <= maxRad + 1e-4f );
		}
		CHECK( std::fabs( eng.findRigState( 830u )->pendulumAngleXRad ) < 0.05f );

		// Nadir pan whip immunity: preserve prior yawDeg when hypot(x, y) < 1e-4f!
		MovingHeadYokeServo nadirServo{};
		MovingHeadYokeParams yp{};
		yp.enabled = true;
		nadirServo.reset( 42.0f, -45.0f );
		bool clamped = false;
		(void)nadirServo.update(
			engine::render::lighting::tracks::detail::safeNormalize3( f3( -1e-6f, 0.0f, -1.0f ) ), yp,
			1.0f / 60.0f, clamped );
		CHECK_NEAR( nadirServo.yawDeg, 42.0f, 1e-3f );
		// Snap vs dt==0 on direct MovingHeadYokeServo::update():
		const simd_float3 target90 = MovingHeadYokeServo::yawPitchDegToDirection( 120.0f, 0.0f );
		(void)nadirServo.update( target90, yp, 0.0f, clamped, false );
		CHECK_NEAR( nadirServo.yawDeg, 42.0f, 1e-3f );
		(void)nadirServo.update( target90, yp, 0.0f, clamped, true );
		CHECK_NEAR( nadirServo.yawDeg, 120.0f, 1e-3f );
	}

	// 8E [P1]: LightingAutomationVolume::Box zero-quat NaN safety & OnTrackMarker loop wrap.
	{
		const simd_quatf zeroQuat = simd_quaternion( 0.0f, 0.0f, 0.0f, 0.0f );
		auto boxViaFactory = LightingAutomationVolume::makeBox( 1u, 10, f3( 0.0f, 0.0f, 0.0f ),
																f3( 100.0f, 100.0f, 100.0f ), 50.0f, zeroQuat );
		CHECK( std::isfinite( boxViaFactory.signedDistanceCm( f3( 0.0f, 0.0f, 0.0f ) ) ) );
		CHECK_NEAR( boxViaFactory.evaluateWeight( f3( 0.0f, 0.0f, 0.0f ) ), 1.0f, 1e-5f );
		CHECK_NEAR( boxViaFactory.evaluateWeight( f3( 200.0f, 0.0f, 0.0f ) ), 0.0f, 1e-5f );

		LightingAutomationVolume rawZeroBox{};
		rawZeroBox.volumeId = 2u;
		rawZeroBox.shape = LightingVolumeShape::Box;
		rawZeroBox.centerCm = f3( 0.0f, 0.0f, 0.0f );
		rawZeroBox.halfExtentsOrEndCm = f3( 100.0f, 100.0f, 100.0f );
		rawZeroBox.rotation = zeroQuat;
		rawZeroBox.featherMarginCm = 50.0f;
		rawZeroBox.addParamTarget( LightingParamId::ColorTemperatureK, 3000.0f );
		CHECK( std::isfinite( rawZeroBox.signedDistanceCm( f3( 0.0f, 0.0f, 0.0f ) ) ) );
		CHECK_NEAR( rawZeroBox.evaluateWeight( f3( 0.0f, 0.0f, 0.0f ) ), 1.0f, 1e-5f );

		LightingTrackAndAutomationEngine boxEng( cfg );
		LightingRigDesc br{};
		br.rigId = 840u;
		CHECK( boxEng.addRig( br ) != kInvalidLightRigId );
		CHECK( boxEng.addSpatialVolume( rawZeroBox ) );
		LightingSceneFrameInput bsc{};
		boxEng.evaluateFrame( bsc );
		CHECK( boxEng.findRigState( 840u )->isAllFinite() );
		CHECK_NEAR( boxEng.findRigState( 840u )->colorTemperatureK, 3000.0f, 1.0f );

		// Looped spline OnTrackMarker wrap: crossing 990 -> 10 cm must NOT reverse-fire marker at 500 cm,
		// while genuinely firing marker at 5 cm!
		ArcLengthSpline loopRail{};
		loopRail.addKnot( LightingSplineKnot{ f3( 0.0f, 0.0f, 300.0f ), f3( 0.0f, 0.0f, 150.0f ) } );
		loopRail.addKnot( LightingSplineKnot{ f3( 1000.0f, 0.0f, 300.0f ), f3( 1000.0f, 0.0f, 150.0f ) } );
		loopRail.rebuildArcLengthTable();

		LightingTrackAndAutomationEngine loopEng( cfg );
		LightingRigDesc loopTrolley{};
		loopTrolley.rigId = 841u;
		loopTrolley.rigKind = LightingRigKind::TimeSpeedTrolley;
		loopTrolley.primarySpline = &loopRail;
		loopTrolley.trackWrap = LightingTrackWrap::Loop;
		loopTrolley.trolleySpeedCmPerSec = 100.0f;
		loopTrolley.scrubDeterministic = true;
		CHECK( loopEng.addRig( loopTrolley ) != kInvalidLightRigId );

		LightingTriggerRule midMarker{};
		midMarker.triggerId = 1u;
		midMarker.kind = LightingTriggerKind::OnTrackMarker;
		midMarker.sourceRigId = 841u;
		midMarker.markerArcOrU = 500.0f;
		midMarker.action = TriggerActionKind::ActivateTriggerEnvelope;
		CHECK( loopEng.addTriggerRule( midMarker ) );

		LightingTriggerRule seamMarker{};
		seamMarker.triggerId = 2u;
		seamMarker.kind = LightingTriggerKind::OnTrackMarker;
		seamMarker.sourceRigId = 841u;
		seamMarker.markerArcOrU = 5.0f;
		seamMarker.action = TriggerActionKind::ActivateTriggerEnvelope;
		CHECK( loopEng.addTriggerRule( seamMarker ) );

		LightingSceneFrameInput lsc{};
		lsc.dtSec = 0.2f;
		loopEng.scrubToTime( 9.9, lsc );			   // arc = 990 cm
		loopEng.evaluateFrame( lsc );				   // t = 10.1 s -> wraps 990 -> 10 cm!
		CHECK( loopEng.triggerFireCount( 1u ) == 0u ); // Mid-loop marker at 500 cm MUST NOT reverse-fire!
		CHECK( loopEng.triggerFireCount( 2u ) == 1u ); // Seam marker at 5 cm MUST fire!
	}

	// 8F [P2]: Config caps & unique IDs, PriorityWeighted, BlendAdditive, Paused freeze,
	//          blackoutFadeSec ramp, and addKeyframe NaN rejection.
	{
		// Caps & duplicate ID enforcement.
		LightingTrackAndAutomationConfig smallCfg = cfg;
		smallCfg.maxRigs = 2u;
		smallCfg.maxSpatialVolumes = 1u;
		smallCfg.maxAutomationLanes = 1u;
		smallCfg.maxTriggers = 1u;
		smallCfg.maxEffectBindings = 1u;
		smallCfg.maxDmxCues = 1u;
		LightingTrackAndAutomationEngine capEng( smallCfg );

		LightingRigDesc r1{};
		r1.rigId = 1u;
		LightingRigDesc r2{};
		r2.rigId = 2u;
		LightingRigDesc r3{};
		r3.rigId = 3u;
		CHECK( capEng.addRig( r1 ) != kInvalidLightRigId );
		CHECK( capEng.addRig( r1 ) == kInvalidLightRigId ); // Duplicate ID rejected!
		CHECK( capEng.addRig( r2 ) != kInvalidLightRigId );
		CHECK( capEng.addRig( r3 ) == kInvalidLightRigId ); // maxRigs cap rejected!
		CHECK( capEng.rigCount() == 2u );

		auto v1 = LightingAutomationVolume::makeSphere( 1u, 0, f3( 0.0f, 0.0f, 0.0f ), 100.0f, 0.0f );
		auto v2 = LightingAutomationVolume::makeSphere( 2u, 0, f3( 0.0f, 0.0f, 0.0f ), 100.0f, 0.0f );
		CHECK( capEng.addSpatialVolume( v1 ) );
		CHECK( !capEng.addSpatialVolume( v1 ) );
		CHECK( !capEng.addSpatialVolume( v2 ) );

		LightingAutomationLane l1{};
		l1.laneId = 1u;
		CHECK( !l1.addKeyframe( std::numeric_limits<float>::quiet_NaN(), 1.0f ) );
		CHECK( !l1.addKeyframe( 0.0f, std::numeric_limits<float>::infinity() ) );
		CHECK( l1.addKeyframe( 0.0f, 1.0f ) );
		CHECK( l1.keyframes.size() == 1u );
		LightingAutomationLane l2{};
		l2.laneId = 2u;
		CHECK( capEng.addAutomationLane( l1 ) );
		CHECK( !capEng.addAutomationLane( l1 ) );
		CHECK( !capEng.addAutomationLane( l2 ) );

		LightingTriggerRule tr1{};
		tr1.triggerId = 1u;
		LightingTriggerRule tr2{};
		tr2.triggerId = 2u;
		CHECK( capEng.addTriggerRule( tr1 ) );
		CHECK( !capEng.addTriggerRule( tr1 ) );
		CHECK( !capEng.addTriggerRule( tr2 ) );

		EffectAutomationBinding eb1{};
		eb1.bindingId = 1u;
		EffectAutomationBinding eb2{};
		eb2.bindingId = 2u;
		CHECK( capEng.addEffectBinding( eb1 ) );
		CHECK( !capEng.addEffectBinding( eb1 ) );
		CHECK( !capEng.addEffectBinding( eb2 ) );

		const std::array<DmxRigCueTarget, 1> ct = { { DmxRigCueTarget{ 1u, 1.0f } } };
		CHECK( capEng.addDmxCue( 1u, ct ) );
		CHECK( !capEng.addDmxCue( 1u, ct ) );
		CHECK( !capEng.addDmxCue( 2u, ct ) );

		// Genuine PriorityWeighted blending vs Override.
		LightingTrackAndAutomationEngine pwEng( cfg );
		LightingRigDesc pwRig{};
		pwRig.rigId = 850u;
		pwRig.baseColorTemperatureK = 5600.0f;
		CHECK( pwEng.addRig( pwRig ) != kInvalidLightRigId );

		auto pwLow = LightingAutomationVolume::makeSphere( 1u, 10, f3( 0.0f, 0.0f, 0.0f ), 200.0f, 0.0f );
		pwLow.addParamTarget( LightingParamId::ColorTemperatureK, 3000.0f,
							  AutomationBlendMode::PriorityWeighted );
		auto pwHigh = LightingAutomationVolume::makeSphere( 2u, 11, f3( 0.0f, 0.0f, 0.0f ), 200.0f, 0.0f );
		pwHigh.addParamTarget( LightingParamId::ColorTemperatureK, 6000.0f,
							   AutomationBlendMode::PriorityWeighted );
		CHECK( pwEng.addSpatialVolume( pwLow ) );
		CHECK( pwEng.addSpatialVolume( pwHigh ) );

		LightingSceneFrameInput pwSc{};
		pwEng.evaluateFrame( pwSc );
		// Relative weights: prio 10 -> 1, prio 11 -> 2 -> (1*3000 + 2*6000)/3 = 5000K (NOT 6000K Override!).
		CHECK_NEAR( pwEng.findRigState( 850u )->colorTemperatureK, 5000.0f, 1.0f );

		// Genuine BlendAdditive trigger instances (superposition without clobbering earlier pulse).
		LightingTrackAndAutomationEngine baEng( cfg );
		LightingRigDesc baRig{};
		baRig.rigId = 860u;
		baRig.baseIntensityScalar = 1.0f;
		CHECK( baEng.addRig( baRig ) != kInvalidLightRigId );

		constexpr uint32_t kEvtAddPulse = hashLightingEventName( "additive_spark" );
		LightingTriggerRule baRule{};
		baRule.triggerId = 10u;
		baRule.kind = LightingTriggerKind::OnNamedEvent;
		baRule.eventOrCueId = kEvtAddPulse;
		baRule.action = TriggerActionKind::ActivateTriggerEnvelope;
		baRule.conflictPolicy = TriggerConflictPolicy::BlendAdditive;
		baRule.activeDurationSec = 0.5f;
		CHECK( baEng.addTriggerRule( baRule ) );

		LightingAutomationLane baLane{};
		baLane.laneId = 10u;
		baLane.targetRigId = 860u;
		baLane.param = LightingParamId::IntensityScalar;
		baLane.driver = AutomationDriverKind::TriggerLocalAgeSec;
		baLane.driverSourceId = 10u;
		baLane.blend = AutomationBlendMode::Additive;
		CHECK( baLane.addKeyframe( 0.0f, 0.5f ) );
		CHECK( baLane.addKeyframe( 0.5f, 0.0f ) );
		CHECK( baEng.addAutomationLane( baLane ) );

		LightingSceneFrameInput baSc{};
		baSc.dtSec = 0.25f;
		CHECK( baEng.pushNamedEvent( kEvtAddPulse ) );
		baEng.evaluateFrame( baSc ); // Pulse 1 at age 0.0 -> 1.0 + 0.5 = 1.5
		CHECK_NEAR( baEng.findRigState( 860u )->intensityScalar, 1.5f, 1e-3f );
		CHECK( baEng.pushNamedEvent( kEvtAddPulse ) );
		baEng.evaluateFrame( baSc ); // Pulse 1 at age 0.25 (+0.25) + Pulse 2 at age 0.0 (+0.50) = 1.75!
		CHECK_NEAR( baEng.findRigState( 860u )->intensityScalar, 1.75f, 1e-3f );

		// Paused freezes kinematics, DMX fades, tungsten thermal decay, and gobo spin!
		LightingTrackAndAutomationEngine pauseEng( cfg );
		LightingRigDesc tung{};
		tung.rigId = 870u;
		tung.emitterTech = LampEmitterTechnology::TungstenIncandescent;
		tung.baseColorTemperatureK = 3200.0f;
		tung.baseIntensityScalar = 1.0f;
		tung.baseGoboRotationSpeedDps = 90.0f;
		tung.scrubDeterministic = false;
		CHECK( pauseEng.addRig( tung ) != kInvalidLightRigId );

		const std::array<DmxRigCueTarget, 1> fadeCue = { { DmxRigCueTarget{ 870u, 0.0f } } };
		CHECK( pauseEng.addDmxCue( 1u, fadeCue, 1.0f, 1.0f, 0.0f, -1.0f, 0u, DimmerCurveProfile::Linear ) );
		LightingSceneFrameInput pSc{};
		pSc.dtSec = 0.1f;
		pauseEng.evaluateFrame( pSc );
		CHECK( pauseEng.goDmxCue( 1u ) );
		pauseEng.evaluateFrame( pSc );
		pauseEng.evaluateFrame( pSc ); // Partially faded & cooling tungsten + spinning gobo.
		const AutomatedLightRigState frozenSnap = *pauseEng.findRigState( 870u );

		pauseEng.pause();
		for ( int k = 0; k < 10; ++k ) {
			pauseEng.evaluateFrame( pSc );
		}
		const AutomatedLightRigState afterPause = *pauseEng.findRigState( 870u );
		CHECK_NEAR( afterPause.intensityScalar, frozenSnap.intensityScalar, 1e-6f );
		CHECK_NEAR( afterPause.filamentThermalState01, frozenSnap.filamentThermalState01, 1e-6f );
		CHECK_NEAR( afterPause.colorTemperatureK, frozenSnap.colorTemperatureK, 1e-4f );
		CHECK_NEAR( afterPause.goboRotationDeg, frozenSnap.goboRotationDeg, 1e-4f );

		// blackoutFadeSec smooth ramp (down and back up).
		LightingTrackAndAutomationConfig boCfg = cfg;
		boCfg.dmxShowControl.blackoutFadeSec = 1.0f;
		LightingTrackAndAutomationEngine boEng( boCfg );
		LightingRigDesc boRig{};
		boRig.rigId = 880u;
		boRig.baseIntensityScalar = 1.0f;
		CHECK( boEng.addRig( boRig ) != kInvalidLightRigId );

		LightingSceneFrameInput boSc{};
		boSc.dtSec = 0.25f;
		boEng.evaluateFrame( boSc );
		CHECK_NEAR( boEng.findRigState( 880u )->intensityScalar, 1.0f, 1e-5f );
		boEng.setBlackout( true );
		boEng.evaluateFrame( boSc );
		boEng.evaluateFrame( boSc ); // 0.5s of 1.0s fade -> 0.50!
		CHECK_NEAR( boEng.findRigState( 880u )->intensityScalar, 0.50f, 1e-4f );
		boEng.evaluateFrame( boSc );
		boEng.evaluateFrame( boSc ); // 1.0s -> 0.00!
		CHECK_NEAR( boEng.findRigState( 880u )->intensityScalar, 0.0f, 1e-5f );
		boEng.setBlackout( false );
		boEng.evaluateFrame( boSc );
		boEng.evaluateFrame( boSc ); // 0.5s back up -> 0.50!
		CHECK_NEAR( boEng.findRigState( 880u )->intensityScalar, 0.50f, 1e-4f );
	}

	std::cout << "[PASS] Suite 8: Blind Adversarial Review Regressions (P0 ABI/4x/Disk/Tube/TexFlag, P1 "
				 "Contrast/DMX/Gels/Pendulum/Hold/Nadir/BoxNaN/LoopWrap, P2 Caps/PW/BA/Pause/BlackoutFade)\n";
}

} // namespace

int main() {
	try {
		std::cout << "=== OrraMetal LightingTrackAndAutomation Verification Suite ===\n";
		const std::filesystem::path orraRoot = engine::core::detail::discoverConfigRoot( {} );
		const LightingTrackAndAutomationConfig cfg = testConfigAndNegativeOverrides( orraRoot );
		testSpatialLightingTracks( cfg );
		testFollowRigsYokeServoAndGaffer( cfg );
		testPhotometricSolvers( cfg );
		testDmxCueStackAndPracticalModulators( cfg );
		testFourPillarComposableAutomation( cfg );
		testGpuPackingAndZeroAllocSteadyState( cfg );
		testAdversarialReviewRegressions( cfg );

		if ( gFailures != 0 ) {
			std::cerr << "=== LightingTrackAndAutomationTest FAILED (" << gFailures << " failure(s)) ===\n";
			return 1;
		}
		std::cout << "=== ALL LightingTrackAndAutomationTest SUITES PASSED (0 failures)! ===\n";
		return 0;
	} catch ( const std::exception& e ) {
		std::cerr << "UNHANDLED EXCEPTION: " << e.what() << "\n";
		return 1;
	}
}
