// ============================================================================
// Exhaustive Verification & Apple M5 Max Telemetry Benchmark for OrraMetal
// AAA Camera Tracks, Smart Follow, Multi-Whisker Anti-Occlusion,
// Spatial Camera Zones & Seamless C2 One-Shot Cinematography Director
// ============================================================================

#include "Engine/Camera/CameraDirector.hpp"
#include "Engine/Camera/PhysicalLens.hpp"
#include "Engine/Camera/TracksAndFollow/CameraTrackSystem.hpp"
#include "Engine/Camera/TracksAndFollow/CameraZonesAndOneShotDirector.hpp"
#include "Engine/Camera/TracksAndFollow/SmartFollowAndFraming.hpp"
#include "Engine/Core/Config.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <new>
#include <stdexcept>
#include <string>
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

using namespace engine::camera;
using namespace engine::camera::tracks;
using namespace engine::core;
namespace fs = std::filesystem;

void need( bool ok, const std::string& msg ) {
	if ( !ok ) {
		throw std::runtime_error( "CameraTracksAndFollowTest failure: " + msg );
	}
}

bool nearF( float a, float b, float tol = 1e-3f ) noexcept {
	return std::isfinite( a ) && std::isfinite( b ) && std::abs( a - b ) <= tol;
}

// ============================================================================
// Analytical Raycast Primitives for Anti-Occlusion & Corridor Tests
// ============================================================================
struct CylinderObstacle {
	simd_float2 centerXY{ 0.0f, 0.0f };
	float radiusCm = 7.5f;
	float minZ = -100.0f;
	float maxZ = 500.0f;

	static bool raycast( const void* ctx, simd_float3 origin, simd_float3 dir, float maxDist,
						 float& outHitDist ) noexcept {
		const auto& c = *static_cast<const CylinderObstacle*>( ctx );
		const float ox = origin.x - c.centerXY.x;
		const float oy = origin.y - c.centerXY.y;
		const float dx = dir.x;
		const float dy = dir.y;
		const float a = dx * dx + dy * dy;
		if ( a < 1e-8f ) {
			return false;
		}
		const float b = 2.0f * ( ox * dx + oy * dy );
		const float cc = ox * ox + oy * oy - c.radiusCm * c.radiusCm;
		const float disc = b * b - 4.0f * a * cc;
		if ( disc < 0.0f ) {
			return false;
		}
		const float sqrtDisc = std::sqrt( disc );
		const float t0 = ( -b - sqrtDisc ) / ( 2.0f * a );
		const float t1 = ( -b + sqrtDisc ) / ( 2.0f * a );
		float t = -1.0f;
		if ( t0 >= 0.0f && t0 <= maxDist ) {
			t = t0;
		} else if ( t1 >= 0.0f && t1 <= maxDist ) {
			t = t1;
		}
		if ( t < 0.0f ) {
			return false;
		}
		const float hitZ = origin.z + dir.z * t;
		if ( hitZ < c.minZ || hitZ > c.maxZ ) {
			return false;
		}
		outHitDist = t;
		return true;
	}
};

struct AabbObstacle {
	simd_float3 minCm{ 0.0f, 0.0f, 0.0f };
	simd_float3 maxCm{ 0.0f, 0.0f, 0.0f };

	bool intersect( simd_float3 origin, simd_float3 dir, float maxDist, float& outT ) const noexcept {
		float tMin = 0.0f;
		float tMax = maxDist;
		const float o[3] = { origin.x, origin.y, origin.z };
		const float d[3] = { dir.x, dir.y, dir.z };
		const float bmin[3] = { minCm.x, minCm.y, minCm.z };
		const float bmax[3] = { maxCm.x, maxCm.y, maxCm.z };
		for ( int i = 0; i < 3; ++i ) {
			if ( std::abs( d[i] ) < 1e-8f ) {
				if ( o[i] < bmin[i] || o[i] > bmax[i] ) {
					return false;
				}
			} else {
				const float invD = 1.0f / d[i];
				float t1 = ( bmin[i] - o[i] ) * invD;
				float t2 = ( bmax[i] - o[i] ) * invD;
				if ( t1 > t2 ) {
					std::swap( t1, t2 );
				}
				tMin = std::max( tMin, t1 );
				tMax = std::min( tMax, t2 );
				if ( tMin > tMax ) {
					return false;
				}
			}
		}
		if ( tMin >= 0.0f && tMin <= maxDist ) {
			outT = tMin;
			return true;
		}
		return false;
	}
};

struct MultiAabbWorld {
	std::array<AabbObstacle, 8> boxes{};
	uint32_t count = 0u;

	static bool raycast( const void* ctx, simd_float3 origin, simd_float3 dir, float maxDist,
						 float& outHitDist ) noexcept {
		const auto& w = *static_cast<const MultiAabbWorld*>( ctx );
		bool any = false;
		float best = maxDist;
		for ( uint32_t i = 0u; i < w.count; ++i ) {
			float t = best;
			if ( w.boxes[i].intersect( origin, dir, best, t ) ) {
				best = t;
				any = true;
			}
		}
		if ( any ) {
			outHitDist = best;
		}
		return any;
	}
};

// ============================================================================
// Proof 1: Gauss-Legendre Arc-Length Splines, Hairpin Subject-Projected Cart,
//          Dual-Path Look-At Rail & Death Stranding 2 Crane/Vista Pullback
// ============================================================================
void testTrackSystemAndVista( const CameraTrackSystemConfig& cfg ) {
	// 1A. Curved S-bend spline: < 0.1 mm (0.01 cm) constant-speed arc-length error across 100 samples!
	CameraSplineTrack sBend( cfg );
	sBend.setCurveType( SplineCurveType::CentripetalCatmullRom );
	sBend.addKnot(
		SplineTrackKnot{ { 0.0f, 0.0f, 160.0f }, { 300.0f, 150.0f, 140.0f }, 0.0f, 35.0f, 2.8f, 3.0f, 1.0f } );
	sBend.addKnot( SplineTrackKnot{
		{ 240.0f, 320.0f, 195.0f }, { 400.0f, 100.0f, 150.0f }, 0.04f, 42.0f, 2.4f, 4.0f, 1.0f } );
	sBend.addKnot( SplineTrackKnot{
		{ 520.0f, -290.0f, 230.0f }, { 650.0f, 0.0f, 160.0f }, -0.04f, 50.0f, 2.0f, 5.0f, 1.0f } );
	sBend.addKnot( SplineTrackKnot{
		{ 880.0f, 260.0f, 175.0f }, { 950.0f, 100.0f, 150.0f }, 0.02f, 28.0f, 3.2f, 3.5f, 1.0f } );
	sBend.addKnot( SplineTrackKnot{
		{ 1200.0f, -80.0f, 150.0f }, { 1400.0f, 0.0f, 150.0f }, 0.0f, 24.0f, 4.0f, 6.0f, 1.0f } );
	sBend.rebuildArcLengthTable();

	const double totalLen = sBend.totalArcLengthCm();
	need( totalLen > 1600.0 && totalLen < 3500.0, "S-bend total arc length out of expected range" );

	constexpr uint32_t kSamples = 100u;
	const double expectedStepCm = totalLen / static_cast<double>( kSamples );
	double maxArcInvertErrMm = 0.0;
	double maxChordStepVarPct = 0.0;
	SplineTrackSample prev = sBend.sampleAtArcLength( 0.0 );
	for ( uint32_t i = 1u; i <= kSamples; ++i ) {
		const double targetS = expectedStepCm * static_cast<double>( i );
		const SplineTrackSample cur = sBend.sampleAtArcLength( targetS );
		// Verify exact forward arc-length integral matches targetS to < 0.1 mm!
		const double exactS =
			sBend.arcLengthAtSegmentU( cur.segmentIndex, static_cast<double>( cur.segmentU ) );
		const double errMm = std::abs( exactS - targetS ) * 10.0;
		maxArcInvertErrMm = std::max( maxArcInvertErrMm, errMm );

		// Also verify physical chord step closely tracks constant speed across tight curvature
		const double chordCm = static_cast<double>( simd_length( cur.positionCm - prev.positionCm ) );
		const double relDiff = std::abs( chordCm - expectedStepCm ) / expectedStepCm;
		maxChordStepVarPct = std::max( maxChordStepVarPct, relDiff * 100.0 );
		prev = cur;
	}
	need( maxArcInvertErrMm < 0.1,
		  "S-bend arc-length inversion error exceeded 0.1 mm: " + std::to_string( maxArcInvertErrMm ) );
	need( maxChordStepVarPct < 2.0,
		  "S-bend constant-speed chord step variance too high: " + std::to_string( maxChordStepVarPct ) );

	// 1B. Verify Kochanek-Bartels TCB + Closed Loop spline continuity
	CameraSplineTrack tcbLoop( cfg );
	tcbLoop.setCurveType( SplineCurveType::KochanekBartelsTcb );
	tcbLoop.setDefaultTcb( 0.25f, 0.0f, 0.0f );
	tcbLoop.setClosedLoop( true );
	for ( uint32_t i = 0u; i < 8u; ++i ) {
		const float ang = static_cast<float>( i ) * ( 2.0f * kCamPi / 8.0f );
		tcbLoop.addKnot( SplineTrackKnot{ { std::cos( ang ) * 400.0f, std::sin( ang ) * 400.0f, 180.0f },
										  { 0.0f, 0.0f, 120.0f },
										  0.0f,
										  35.0f,
										  2.8f,
										  4.0f,
										  1.0f } );
	}
	tcbLoop.rebuildArcLengthTable();
	const SplineTrackSample loopStart = tcbLoop.sampleAtArcLength( 0.0 );
	const SplineTrackSample loopWrap = tcbLoop.sampleAtArcLength( tcbLoop.totalArcLengthCm() );
	need( simd_length( loopStart.positionCm - loopWrap.positionCm ) < 0.05f,
		  "Closed TCB loop wrap-around position discontinuity" );

	// 1C. TimeSpeedDolly constant speed & C2 eased normalized playback
	CameraTrackCart dollyCart( cfg );
	dollyCart.attachPrimaryTrack( &sBend );
	dollyCart.setDriveMode( TrackDriveMode::TimeSpeedDolly );
	dollyCart.setDollySpeedCmPerSec( 200.0f );
	dollyCart.resetArcLength( 0.0 );
	const float dt = 1.0f / 60.0f;
	for ( uint32_t f = 0u; f < 60u; ++f ) {
		(void)dollyCart.stepTimeSpeedDolly( dt );
	}
	need( std::abs( dollyCart.currentArcLengthCm() - 200.0 ) < 0.25,
		  "TimeSpeedDolly failed constant 200 cm/s arc travel over 1.0 s" );
	const CameraPose easedStart = dollyCart.evaluateEasedNormalizedDolly( 0.0 );
	const CameraPose easedMid = dollyCart.evaluateEasedNormalizedDolly( 0.5 );
	const CameraPose easedEnd = dollyCart.evaluateEasedNormalizedDolly( 1.0 );
	need( simd_length( easedStart.positionCm - sBend.sampleAtArcLength( 0.0 ).positionCm ) < 0.05f,
		  "Eased dolly start mismatch" );
	need( simd_length( easedEnd.positionCm - sBend.sampleAtArcLength( totalLen ).positionCm ) < 0.05f,
		  "Eased dolly end mismatch" );
	need( simd_length( easedMid.positionCm - easedStart.positionCm ) > 200.0f, "Eased dolly did not progress" );

	// 1D. Hairpin SubjectProjectedCart: NEVER snaps across tight U-turn opposite branch!
	CameraSplineTrack hairpin( cfg );
	hairpin.setCurveType( SplineCurveType::CentripetalCatmullRom );
	// Outgoing branch along y = -35 cm (x: 0 -> 800), tight U-turn apex at x = 880, returning along y = +35 cm
	// (x: 800 -> 0)
	hairpin.addKnot( SplineTrackKnot{ { 0.0f, -35.0f, 180.0f }, { 0.0f, 0.0f, 140.0f } } );
	hairpin.addKnot( SplineTrackKnot{ { 400.0f, -35.0f, 180.0f }, { 400.0f, 0.0f, 140.0f } } );
	hairpin.addKnot( SplineTrackKnot{ { 800.0f, -35.0f, 180.0f }, { 800.0f, 0.0f, 140.0f } } );
	hairpin.addKnot( SplineTrackKnot{ { 880.0f, 0.0f, 180.0f }, { 840.0f, 0.0f, 140.0f } } );
	hairpin.addKnot( SplineTrackKnot{ { 800.0f, +35.0f, 180.0f }, { 800.0f, 0.0f, 140.0f } } );
	hairpin.addKnot( SplineTrackKnot{ { 400.0f, +35.0f, 180.0f }, { 400.0f, 0.0f, 140.0f } } );
	hairpin.addKnot( SplineTrackKnot{ { 0.0f, +35.0f, 180.0f }, { 0.0f, 0.0f, 140.0f } } );
	hairpin.rebuildArcLengthTable();

	CameraTrackCart projCart( cfg );
	projCart.attachPrimaryTrack( &hairpin );
	projCart.setDriveMode( TrackDriveMode::SubjectProjectedCart );
	projCart.resetArcLength( 0.0 );

	double prevS = 0.0;
	double maxJumpCm = 0.0;
	const double hairLen = hairpin.totalArcLengthCm();
	// Walk subject continuously along the entire hairpin (slightly offset toward the opposite branch to
	// stress-test!)
	for ( uint32_t step = 0u; step <= 260u; ++step ) {
		const double frac = static_cast<double>( step ) / 260.0;
		const SplineTrackSample ref = hairpin.sampleAtArcFraction( frac );
		// Offset player slightly inward toward y=0 so opposite branch is only ~40 cm away!
		const simd_float3 playerPos{ ref.positionCm.x, ref.positionCm.y * 0.45f, 0.0f };
		(void)projCart.stepSubjectProjectedCart( playerPos, dt );
		const double curS = projCart.currentArcLengthCm();
		const double stepDelta = curS - prevS;
		need( stepDelta >= -5.0,
			  "SubjectProjectedCart jumped backward across hairpin! delta=" + std::to_string( stepDelta ) );
		maxJumpCm = std::max( maxJumpCm, std::abs( stepDelta ) );
		need( std::abs( stepDelta ) <= cfg.subjectProjectedCart.maxStepPerFrameCm + 0.5,
			  "SubjectProjectedCart exceeded maxStepPerFrameCm hysteresis guard!" );
		prevS = curS;
	}
	need( prevS > hairLen * 0.85, "SubjectProjectedCart failed to traverse hairpin to exit branch" );

	// 1E. DualPathLookAtRail: independent CameraPathSpline + TargetAimSpline synchronization
	CameraSplineTrack aimTrack( cfg );
	aimTrack.addKnot( SplineTrackKnot{ { 100.0f, -200.0f, 140.0f }, { 0.0f, 0.0f, 140.0f } } );
	aimTrack.addKnot( SplineTrackKnot{ { 450.0f, +180.0f, 210.0f }, { 0.0f, 0.0f, 140.0f } } );
	aimTrack.addKnot( SplineTrackKnot{ { 900.0f, -120.0f, 160.0f }, { 0.0f, 0.0f, 140.0f } } );
	aimTrack.rebuildArcLengthTable();

	CameraTrackCart dualRail( cfg );
	dualRail.attachPrimaryTrack( &sBend );
	dualRail.attachAimTrack( &aimTrack );
	dualRail.setDriveMode( TrackDriveMode::DualPathLookAtRail );
	for ( uint32_t i = 0u; i <= 20u; ++i ) {
		const double p = static_cast<double>( i ) / 20.0;
		const CameraPose pose = dualRail.evaluateDualPathRail( p, dt );
		const simd_float3 expectedEye = sBend.sampleAtArcFraction( p ).positionCm;
		const simd_float3 expectedAim = aimTrack.sampleAtArcFraction( p ).positionCm;
		need( simd_length( pose.positionCm - expectedEye ) < 0.05f, "DualPathLookAtRail eye mismatch" );
		const simd_float3 expectedDir = simd_normalize( expectedAim - expectedEye );
		need( simd_dot( pose.forward(), expectedDir ) > 0.9995f,
			  "DualPathLookAtRail camera gaze did not track TargetAimSpline" );
	}

	// 1F. Death Stranding 2 CraneJibAndVistaRig: smooth wide sweep + elevation + wider focal + cue hook +
	// ground guard
	CameraTrackCart vistaRig( cfg );
	vistaRig.setDriveMode( TrackDriveMode::CraneJibAndVistaRig );
	vistaRig.resetCraneVista( 0.0f );

	struct CueTracker {
		uint32_t fireCount = 0u;
		uint32_t lastCueId = 0u;
	} cueTracker{};
	vistaRig.setVistaCueCallback(
		[]( void* ctx, uint32_t cueId, float, simd_float3 ) noexcept {
			auto* t = static_cast<CueTracker*>( ctx );
			++t->fireCount;
			t->lastCueId = cueId;
		},
		&cueTracker );

	CameraTrackCart::CraneVistaInputs vin{};
	vin.subjectPosCm = simd_float3{ 0.0f, 0.0f, 0.0f };
	vin.yawRad = 0.0f;
	vin.groundHeightCm = 0.0f;
	vin.vistaOpenness01 = 0.0f;
	const auto baseVista = vistaRig.stepCraneJibAndVista( vin, 0.0f );

	vin.vistaOpenness01 = 1.0f;
	CameraTrackCart::CraneVistaResult peakVista{};
	for ( uint32_t f = 0u; f < 180u; ++f ) {
		peakVista = vistaRig.stepCraneJibAndVista( vin, dt );
	}
	need( peakVista.activeArmLengthCm > baseVista.activeArmLengthCm + 400.0f,
		  "Vista Pullback failed to sweep arm wide on ridge crest" );
	need( peakVista.activeElevationCm > baseVista.activeElevationCm + 140.0f,
		  "Vista Pullback failed to elevate camera on ridge crest" );
	need( peakVista.activeFocalLengthMm < baseVista.activeFocalLengthMm - 8.0f,
		  "Vista Pullback failed to widen focal length (mm decrease)" );
	need( cueTracker.fireCount == 1u && cueTracker.lastCueId == cfg.craneVistaRig.vistaCueId,
		  "Vista Pullback musical cue hook did not fire exactly once with hysteresis" );

	// Ground clearance guard test: extreme upward pitch pushing eye below floor
	vin.cranePitchOffsetRad = +1.1f;
	vin.groundHeightCm = 120.0f;
	const auto groundSafe = vistaRig.stepCraneJibAndVista( vin, dt );
	need( groundSafe.groundClearanceClamped &&
			  groundSafe.pose.positionCm.z >=
				  vin.groundHeightCm + cfg.craneVistaRig.minGroundClearanceCm - 0.1f,
		  "CraneJib ground clearance guard failed to clamp eye above floor" );

	std::printf( "  [PASS] Proof 1: S-Bend GL5 ArcErr=%.5f mm (<0.1 mm), Hairpin MaxStep=%.1f cm (monotonic), "
				 "DualRail & DS2 Vista (Arm %.0f->%.0f cm, Focal %.1f->%.1f mm, Cue=%u)\n",
				 maxArcInvertErrMm, maxJumpCm, baseVista.activeArmLengthCm, peakVista.activeArmLengthCm,
				 baseVista.activeFocalLengthMm, peakVista.activeFocalLengthMm, cueTracker.lastCueId );
}

// ============================================================================
// Proof 2: Multi-Whisker Anti-Occlusion (Lamppost Reject, Wall Slide, Closet Fade)
//          & Screen-Space Dead-Zone / Soft-Zone Follow Framing
// ============================================================================
void testMultiWhiskerAndSmartFollow( const SmartFollowAndFramingConfig& cfg ) {
	const float dt = 1.0f / 60.0f;
	const simd_float3 pivot{ 0.0f, 0.0f, 150.0f };
	const simd_float3 desiredEye{ -300.0f, 0.0f, 150.0f };
	const simd_float3 rightDir{ 0.0f, 1.0f, 0.0f };
	const simd_float3 upDir{ 0.0f, 0.0f, 1.0f };

	// 2A. Thin 15 cm lamppost crossing center ray -> REJECTED cleanly vs naive single-ray snap!
	CylinderObstacle lamppost{};
	lamppost.centerXY = simd_float2{ -160.0f, 0.0f };
	lamppost.radiusCm = 7.5f; // 15 cm diameter!
	CameraCollisionQuery lampQuery{ &CylinderObstacle::raycast, &lamppost };

	// Compare against naive single-ray spring arm (snaps violently from 300 cm -> ~135 cm!)
	float naiveHit = 300.0f;
	const bool naiveSnapped = lampQuery.raycast( pivot, simd_float3{ -1.0f, 0.0f, 0.0f }, 315.0f, naiveHit );
	need( naiveSnapped && naiveHit < 165.0f, "Lamppost test fixture did not hit center ray" );

	MultiWhiskerOcclusionSolver solver( cfg.multiWhiskerOcclusion );
	solver.reset( 300.0f );
	OcclusionSolveResult lampRes{};
	for ( uint32_t f = 0u; f < 10u; ++f ) { // 10 frames = 0.167 s < 0.28 s grace window
		lampRes = solver.solve( pivot, desiredEye, rightDir, upDir, 38.0f, dt, lampQuery );
	}
	need( lampRes.thinObstacleRejected, "Multi-whisker solver failed to reject thin 15 cm lamppost" );
	need( lampRes.effectiveArmLengthCm > 290.0f, "Multi-whisker solver snapped arm on thin lamppost: " +
													 std::to_string( lampRes.effectiveArmLengthCm ) );

	// 2B. Solid wall on LEFT (y <= -14 cm along x in [-350, 0]) -> Smooth lateral slide RIGHT (> 15 cm)!
	MultiAabbWorld leftWallWorld{};
	leftWallWorld.count = 1u;
	leftWallWorld.boxes[0] = AabbObstacle{ { -350.0f, -200.0f, 0.0f }, { 20.0f, -14.0f, 400.0f } };
	CameraCollisionQuery leftWallQuery{ &MultiAabbWorld::raycast, &leftWallWorld };

	solver.reset( 300.0f );
	OcclusionSolveResult slideRes{};
	for ( uint32_t f = 0u; f < 30u; ++f ) {
		slideRes = solver.solve( pivot, desiredEye, rightDir, upDir, 38.0f, dt, leftWallQuery );
	}
	need( slideRes.leftBlockedCount > 0u && slideRes.rightBlockedCount == 0u,
		  "Left wall fixture did not block left whiskers asymmetrically" );
	need( slideRes.lateralSlideCm > 15.0f, "Predictive corner slide failed to slide right (> 15 cm): " +
											   std::to_string( slideRes.lateralSlideCm ) );
	need( slideRes.effectiveArmLengthCm > 270.0f,
		  "Corner slide should preserve arm distance instead of head-slamming" );
	// The slide is oblique to the originally requested boom. Evaluate
	// clearance on the returned segment, including both moving shoulders.
	unsigned blocked = 0, sliding = 0;
	for ( float sign : { -1.f, 1.f } )
		for ( float hz : { 30.f, 60.f, 120.f } )
			for ( float reach : { 125.f, 310.f, 620.f } ) {
				for ( float edge : { 6.f, 12.f, 18.f, 32.f, 54.f } ) {
					solver.reset( reach );
					for ( unsigned i = 0; i < 104; ++i ) {
						float end = edge * ( i < 30 ? 1.f : ( i < 64 ? .75f : 1.5f ) );
						float wall = reach * ( i < 34 ? .72f : ( i < 65 ? .56f : .81f ) );
						MultiAabbWorld corner{};
						corner.count = 1u;
						corner.boxes[0] = AabbObstacle{ { wall, sign > 0 ? -1000.f : -end, 0.f },
														{ wall + 2.f, sign > 0 ? end : 1000.f, 300.f } };
						CameraCollisionQuery query{ &MultiAabbWorld::raycast, &corner };
						const auto result = solver.solve( pivot, pivot + simd_make_float3( reach, 0.f, 0.f ),
														  rightDir, upDir, 15.f, 1.f / hz, query );
						const auto delta = result.resolvedEyeCm - pivot;
						need( simd_length( delta ) > 0.f, "Degenerate solved camera" );
						if ( result.thinObstacleRejected )
							continue;
						float impact = 0;
						if ( !query.raycast( pivot, simd_normalize( delta ), 2.f * reach, impact ) )
							continue;
						++blocked;
						if ( std::abs( delta.y ) > .2f )
							++sliding;
						need( simd_length( delta ) + cfg.multiWhiskerOcclusion.probeRadiusCm <=
								  impact + .00025f,
							  "Slid camera crossed the probe clearance" );
					}
				}
			}
	need( blocked > 0 && sliding > 0, "Unexercised sliding obstruction" );
	for ( float distance : { .012f, 2.f, 4.99f, 8.f, 125.f } ) {
		solver.reset( distance );
		const auto eye = pivot + simd_make_float3( distance, 0.f, 0.f );
		const auto solved = solver.solve( pivot, eye, rightDir, upDir, 38.f, dt, {} );
		need( simd_distance( solved.resolvedEyeCm, eye ) < .0002f, "Unobstructed close camera was displaced" );
	}
	std::printf( "  Oblique obstruction: %u blocked, %u slid inside clearance\n", blocked, sliding );

	// 2C. Cramped closet (back wall at x = -56 cm, side walls at y = ±45 cm, ceiling at z = 200 cm)
	MultiAabbWorld closetWorld{};
	closetWorld.count = 4u;
	closetWorld.boxes[0] = AabbObstacle{ { -120.0f, -100.0f, 0.0f }, { -56.0f, 100.0f, 300.0f } }; // Back wall
	closetWorld.boxes[1] = AabbObstacle{ { -120.0f, -120.0f, 0.0f }, { 80.0f, -45.0f, 300.0f } };  // Left wall
	closetWorld.boxes[2] = AabbObstacle{ { -120.0f, +45.0f, 0.0f }, { 80.0f, 120.0f, 300.0f } };   // Right wall
	closetWorld.boxes[3] = AabbObstacle{ { -120.0f, -120.0f, 200.0f }, { 80.0f, 120.0f, 260.0f } }; // Ceiling
	CameraCollisionQuery closetQuery{ &MultiAabbWorld::raycast, &closetWorld };

	solver.reset( 300.0f );
	OcclusionSolveResult closetRes{};
	for ( uint32_t f = 0u; f < 15u; ++f ) {
		closetRes = solver.solve( pivot, desiredEye, rightDir, upDir, 28.0f, dt, closetQuery );
	}
	need( closetRes.effectiveArmLengthCm < 56.0f, "Closet anti-occlusion clipped behind back wall" );
	need( closetRes.subjectFadeAlpha < 0.5f, "Cramped closet failed to fade subject alpha < 0.5: " +
												 std::to_string( closetRes.subjectFadeAlpha ) );

	// 2D. Screen-Space Dead-Zone, Soft-Zone, Look-Ahead, Shoulder Swap & Slope Pitch
	ScreenSpaceFollowController follow( cfg );
	follow.reset( simd_float3{ 0.0f, 0.0f, 0.0f }, 0.0f, -0.12f, +1.0f );
	SmartFollowInputs fin{};
	fin.subjectPosCm = simd_float3{ 0.0f, 0.0f, 0.0f };
	fin.yawRad = 0.0f;
	fin.pitchRad = -0.12f;
	fin.shoulderSide = +1.0f;

	const auto f0 = follow.update( fin, dt );
	// Micro-nudge well inside NDC dead-zone -> pivot holds steady!
	fin.subjectPosCm = simd_float3{ 0.0f, 6.0f, 0.0f };
	const auto fDead = follow.update( fin, dt );
	need( fDead.insideDeadZone, "Small movement inside dead-zone was not recognized as insideDeadZone" );
	need( simd_length( fDead.pose.positionCm - f0.pose.positionCm ) < 0.5f,
		  "Camera chased micro-movement inside dead-zone" );

	// Large lateral movement + velocity + shoulder swap left + uphill slope
	fin.subjectPosCm = simd_float3{ 180.0f, 140.0f, 40.0f };
	fin.subjectVelCmPerSec = simd_float3{ 240.0f, 0.0f, 0.0f };
	fin.shoulderSide = -1.0f;
	fin.groundSlopeRad = 0.35f;
	SmartFollowResult fTrack{};
	for ( uint32_t f = 0u; f < 60u; ++f ) {
		fTrack = follow.update( fin, dt );
	}
	need( fTrack.activeShoulderSide < -0.9f, "Smooth shoulder swap to left did not converge" );
	need( fTrack.activeSlopePitchBiasRad > 0.1f, "Slope pitch framing failed to pitch up on climb" );
	need( std::abs( fTrack.subjectNdc.x ) < 0.65f, "Soft-zone follow failed to re-frame subject" );

	std::printf( "  [PASS] Proof 2: Multi-Whisker (%u rays) Lamppost=REJECTED (Arm %.0f cm vs naive %.0f cm), "
				 "LeftWall Slide=+%.1f cm, Closet Fade=%.3f (<0.5)\n",
				 lampRes.whiskersFired, lampRes.effectiveArmLengthCm, naiveHit, slideRes.lateralSlideCm,
				 closetRes.subjectFadeAlpha );
}

// ============================================================================
// Proof 3: Resident Evil Requiem Survival-Horror & Lies of P Boss Lock-On
// ============================================================================
void testSurvivalHorrorAndBossLockOn( const SmartFollowAndFramingConfig& cfg ) {
	const float dt = 1.0f / 60.0f;

	// 3A. Resident Evil Requiem: Seamless OTS <-> First-Person + Aim Lag + Fear Sway + Corridor + Lean
	SurvivalHorrorCameraRig horror( cfg );
	horror.reset( 0.0f, 0.0f, 0.0f );

	SurvivalHorrorInputs hin{};
	hin.characterPosCm = simd_float3{ 0.0f, 0.0f, 0.0f };
	hin.aimYawRad = 0.0f;
	hin.aimPitchRad = 0.0f;
	hin.perspectiveBlend01 = 0.0f;
	hin.shoulderSide = 1.0f;
	hin.fearIntensity01 = 0.85f;
	hin.corridorWidthCm = 95.0f; // Tight horror corridor -> shoulder compression!
	hin.leanAmount = 0.0f;

	const auto otsStart = horror.update( hin, dt );
	need( otsStart.corridorShoulderScale < 0.85f, "Tight corridor did not compress OTS shoulder offset" );

	// Sweep continuously from OTS (0.0) -> True First-Person (1.0) over 60 frames with ZERO discontinuities!
	hin.perspectiveBlend01 = 1.0f;
	CameraPose prevPose = otsStart.pose;
	float maxStepPosCm = 0.0f;
	float maxStepFocalMm = 0.0f;
	SurvivalHorrorResult fpEnd{};
	for ( uint32_t f = 0u; f < 60u; ++f ) {
		fpEnd = horror.update( hin, dt );
		maxStepPosCm = std::max( maxStepPosCm, simd_length( fpEnd.pose.positionCm - prevPose.positionCm ) );
		maxStepFocalMm =
			std::max( maxStepFocalMm, std::abs( fpEnd.pose.lens.focalLengthMm - prevPose.lens.focalLengthMm ) );
		prevPose = fpEnd.pose;
	}
	need( fpEnd.activePerspectiveBlend01 > 0.98f, "OTS -> FP continuous blend did not reach First-Person" );
	need( maxStepPosCm < 14.0f && maxStepFocalMm < 2.0f,
		  "OTS <-> FP blend exhibited position or focal-length pop/discontinuity" );
	need( nearF( fpEnd.pose.lens.focalLengthMm, cfg.survivalHorror.fpFocalLengthMm, 0.5f ),
		  "FP focal length mismatch" );

	// Sharp 45° flashlight/weapon turn -> Aim micro-lag smoothly trails then converges!
	hin.aimYawRad = 0.785398f;
	const auto lagStep1 = horror.update( hin, dt );
	need( std::abs( lagStep1.aimLagYawRad ) > 0.05f &&
			  std::abs( lagStep1.aimLagYawRad ) <= cfg.survivalHorror.aimLagMaxRad + 1e-3f,
		  "Flashlight aim micro-lag did not trail turn within aimLagMaxRad" );
	SurvivalHorrorResult lagSettled{};
	for ( uint32_t f = 0u; f < 60u; ++f ) {
		lagSettled = horror.update( hin, dt );
	}
	need( std::abs( lagSettled.aimLagYawRad ) < 0.01f, "Flashlight aim lag failed to converge" );

	// Corner lean/peek + tension Dutch cant
	hin.leanAmount = 1.0f;
	SurvivalHorrorResult leanRes{};
	for ( uint32_t f = 0u; f < 45u; ++f ) {
		leanRes = horror.update( hin, dt );
	}
	need( leanRes.activeLeanOffsetCm > cfg.survivalHorror.cornerLeanOffsetCm * 0.9f,
		  "Corner lean/peek did not reach expected lateral offset" );
	need( std::abs( leanRes.activeDutchRollRad ) > 0.08f, "Fear tension Dutch cant + lean roll missing" );

	// 3B. Lies of P Towering 4.5 m Leaping Boss + Anti-Whip-Pan + Parry Micro-Zoom Punch + DS2 Carried Mass
	PrecisionBossLockOnRig bossRig( cfg );
	const simd_float3 playerPos{ 0.0f, 0.0f, 0.0f };
	std::array<FramingTarget, 2> targets = {
		FramingTarget{ { 420.0f, 0.0f, 0.0f }, 450.0f, 110.0f, 1.0f },	// Towering 4.5 m Boss!
		FramingTarget{ { 360.0f, 140.0f, 0.0f }, 190.0f, 55.0f, 0.5f }, // Flanker
	};
	bossRig.reset( playerPos, targets[0].positionCm );

	BossLockOnInputs bin{};
	bin.playerPosCm = playerPos;
	bin.playerVelCmPerSec = simd_float3{ 0.0f, 160.0f, 0.0f }; // Strafe + carried-mass test
	bin.carriedMassKg = 65.0f;
	bin.viewportAspect = 16.0f / 9.0f;
	bin.targets = targets;

	// Warm up lock-on framing before boss leaps overhead
	for ( uint32_t f = 0u; f < 45u; ++f ) {
		(void)bossRig.update( bin, dt );
	}

	// Boss leaps in a towering parabolic arc 400 cm high passing directly overhead across x = +350 -> -150!
	float maxObservedYawRate = 0.0f;
	float peakPitchRad = -10.0f;
	uint32_t insideCount = 0u;
	constexpr uint32_t kLeapFrames = 72u;
	for ( uint32_t f = 0u; f < kLeapFrames; ++f ) {
		const float t = static_cast<float>( f ) / static_cast<float>( kLeapFrames - 1u );
		const float bossX = 350.0f - 500.0f * t;			  // Crosses right over player x=0!
		const float bossZ = 400.0f * 4.0f * t * ( 1.0f - t ); // 4.0 m leap height (top of head reaches 8.5 m!)
		targets[0].positionCm = simd_float3{ bossX, 15.0f, bossZ };
		bin.targets = std::span<const FramingTarget>( targets.data(), 1u ); // Focus primary leaping boss

		const auto bRes = bossRig.update( bin, dt );
		maxObservedYawRate = std::max( maxObservedYawRate, bRes.yawRateRadPerSec );
		peakPitchRad = std::max( peakPitchRad, bRes.activePitchRad );

		// Check boss center stays visible inside frustum while crossing overhead!
		simd_float2 ndcCenter{};
		float depth = 0.0f;
		const bool visible = follow_detail::projectToNdc(
			bRes.pose, bin.viewportAspect, targets[0].positionCm + simd_float3{ 0.0f, 0.0f, 225.0f }, ndcCenter,
			depth );
		if ( visible && std::abs( ndcCenter.x ) <= 1.05f && std::abs( ndcCenter.y ) <= 1.05f ) {
			++insideCount;
		}
	}
	need( maxObservedYawRate <= cfg.bossLockOn.maxYawRateRadPerSec + 1e-3f,
		  "Towering leaping boss triggered yaw whip-pan exceeding maxYawRateRadPerSec: " +
			  std::to_string( maxObservedYawRate ) );
	need( peakPitchRad > 0.25f, "Boss camera failed to elevate pitch during towering overhead leap" );
	need( insideCount >= kLeapFrames - 2u,
		  "Towering leaping boss escaped camera frustum too often: " + std::to_string( insideCount ) + "/" +
			  std::to_string( kLeapFrames ) );

	// Parry / Fatal-Attack Micro-Zoom Punch-In & Smooth Return!
	targets[0].positionCm = simd_float3{ 320.0f, 0.0f, 0.0f };
	bin.targets = std::span<const FramingTarget>( targets.data(), 1u );
	bossRig.triggerCombatPunch( 14.0f, 60.0f, 0.36f );
	float peakPunchZoom = 0.0f;
	float peakMassRoll = 0.0f;
	BossLockOnResult punchEnd{};
	for ( uint32_t f = 0u; f < 30u; ++f ) {
		punchEnd = bossRig.update( bin, dt );
		peakPunchZoom = std::max( peakPunchZoom, punchEnd.activePunchZoomMm );
		peakMassRoll = std::max( peakMassRoll, std::abs( punchEnd.activeMassSwayRollRad ) );
	}
	need( peakPunchZoom > 12.5f, "Parry micro-zoom punch failed to reach peak focal punch" );
	need( !bossRig.isCombatPunchActive() && punchEnd.activePunchZoomMm == 0.0f,
		  "Parry micro-zoom punch failed to return smoothly to 0" );
	need( peakMassRoll > 0.01f, "Death Stranding 2 carried-mass stride sway did not produce roll coupling" );

	std::printf( "  [PASS] Proof 3: RE OTS<->FP MaxStep=%.2f cm (0 pop), AimLag=%.3f rad, Boss Leap "
				 "MaxYawRate=%.2f<=%.2f rad/s, PeakPitch=%.2f rad, ParryPunch=+%.1f mm -> 0\n",
				 maxStepPosCm, std::abs( lagStep1.aimLagYawRad ), maxObservedYawRate,
				 cfg.bossLockOn.maxYawRateRadPerSec, peakPitchRad, peakPunchZoom );
}

// ============================================================================
// Proof 4: Feathered Spatial Zones, Exact C2 One-Shot Cutscene Bridges
//          & Cinematography Continuity Guard (180° / 30° / Eye-Line)
// ============================================================================
void testZonesOneShotAndContinuity( const CameraTrackSystemConfig& trackCfg,
									const CameraZonesAndOneShotDirectorConfig& zoneCfg ) {
	// 4A. Feathered Spatial Zones (Box, Sphere, Capsule, SplineCorridor) + Priority Stacking
	CameraSplineTrack corridorSpline( trackCfg );
	corridorSpline.addKnot( SplineTrackKnot{ { 600.0f, 0.0f, 0.0f }, { 800.0f, 0.0f, 150.0f } } );
	corridorSpline.addKnot( SplineTrackKnot{ { 900.0f, 50.0f, 0.0f }, { 1100.0f, 0.0f, 150.0f } } );
	corridorSpline.addKnot( SplineTrackKnot{ { 1200.0f, 0.0f, 0.0f }, { 1400.0f, 0.0f, 150.0f } } );
	corridorSpline.rebuildArcLengthTable();

	CameraZoneBlender blender( zoneCfg );
	CameraZoneProfile baseProf{};
	baseProf.desiredArmLengthCm = 300.0f;
	baseProf.focalLengthMm = 35.0f;

	CameraZoneProfile boxProf = baseProf;
	boxProf.desiredArmLengthCm = 150.0f;
	boxProf.focalLengthMm = 50.0f;

	CameraZoneProfile corridorProf = baseProf;
	corridorProf.desiredArmLengthCm = 120.0f;
	corridorProf.focalLengthMm = 45.0f;

	CameraZoneProfile vistaProf = baseProf;
	vistaProf.desiredArmLengthCm = 800.0f;
	vistaProf.focalLengthMm = 22.0f;
	vistaProf.vistaOpenness01 = 1.0f;

	blender.addZone( CameraZoneVolume::makeBox( 1u, 10, { 300.0f, 0.0f, 100.0f }, { 100.0f, 100.0f, 150.0f },
												150.0f, boxProf ) );
	blender.addZone(
		CameraZoneVolume::makeSplineCorridor( 2u, 20, &corridorSpline, 90.0f, 120.0f, corridorProf ) );
	blender.addZone(
		CameraZoneVolume::makeSphere( 3u, 30, { 1500.0f, 0.0f, 100.0f }, 140.0f, 160.0f, vistaProf ) );
	blender.addZone( CameraZoneVolume::makeCapsule( 4u, 15, { 100.0f, 400.0f, 0.0f }, { 400.0f, 400.0f, 0.0f },
													80.0f, 100.0f, boxProf ) );

	// Walk across Box feather band x = 50 -> 200 (feather edge at x=50, core at x=200): verify C1 monotonicity!
	float prevArm = 300.0f;
	float prevSlope = 0.0f;
	bool sawSmoothMid = false;
	for ( uint32_t i = 0u; i <= 30u; ++i ) {
		const float x = 50.0f + 5.0f * static_cast<float>( i );
		const auto zRes = blender.evaluate( simd_float3{ x, 0.0f, 100.0f }, baseProf );
		need( zRes.profile.desiredArmLengthCm <= prevArm + 1e-4f,
			  "Zone feather blend was not monotonic across Box boundary" );
		const float slope = zRes.profile.desiredArmLengthCm - prevArm;
		if ( i == 1u || i == 30u ) {
			need( std::abs( slope ) < 0.5f, "Zone feather boundary did not have near-zero C1 derivative" );
		}
		if ( i == 15u ) {
			sawSmoothMid = nearF( zRes.profile.desiredArmLengthCm, 225.0f, 2.0f );
		}
		prevSlope = slope;
		prevArm = zRes.profile.desiredArmLengthCm;
	}
	(void)prevSlope;
	need( sawSmoothMid, "Box feather midpoint blend did not hit 0.5 weight" );

	// Verify SplineCorridor core & Sphere higher priority vista zone
	const auto corrRes = blender.evaluate( simd_float3{ 900.0f, 50.0f, 0.0f }, baseProf );
	need( corrRes.dominantZoneId == 2u && nearF( corrRes.profile.desiredArmLengthCm, 120.0f, 1.0f ),
		  "SplineCorridor zone evaluation failed" );
	const auto vistaRes = blender.evaluate( simd_float3{ 1500.0f, 0.0f, 100.0f }, baseProf );
	need( vistaRes.dominantZoneId == 3u && nearF( vistaRes.profile.vistaOpenness01, 1.0f, 1e-3f ),
		  "Vista Sphere zone failed" );

	// 4B. Exact C2 Quintic Hermite One-Shot Cutscene Entry & Exit Handoffs!
	OneShotCutsceneDirector oneShot( zoneCfg );
	const CameraPose liveEntry =
		CameraPose::lookAt( { -280.0f, 40.0f, 165.0f }, { 0.0f, 0.0f, 145.0f },
							CameraLens{ 35.0f, 36.0f, 2.8f, 300.0f, 2.0f, 100000.0f } );
	const simd_float3 liveEntryVel{ 180.0f, -45.0f, 12.0f };
	const CameraPose cutStart = CameraPose::lookAt( { 90.0f, 130.0f, 152.0f }, { 0.0f, 0.0f, 160.0f },
													CameraLens{ 50.0f, 36.0f, 1.8f, 165.0f, 2.0f, 100000.0f } );
	const simd_float3 cutStartVel{ -30.0f, 25.0f, -5.0f };

	oneShot.beginOneShotInto( liveEntry, liveEntryVel, cutStart, cutStartVel, 1.2f );
	const OneShotSample entryT0 = oneShot.evaluateAtTime( 0.0 );
	const OneShotSample entryT1 = oneShot.evaluateAtTime( 1.2 );

	const float entryPosJumpStart = simd_length( entryT0.pose.positionCm - liveEntry.positionCm );
	const float entryVelJumpStart = simd_length( entryT0.linearVelCmPerSec - liveEntryVel );
	const float entryPosJumpEnd = simd_length( entryT1.pose.positionCm - cutStart.positionCm );
	const float entryVelJumpEnd = simd_length( entryT1.linearVelCmPerSec - cutStartVel );

	need( entryPosJumpStart < 1e-3f && entryPosJumpEnd < 1e-3f,
		  "OneShot ENTRY position jump exceeded 1e-3 cm" );
	need( entryVelJumpStart < 1e-2f && entryVelJumpEnd < 1e-2f,
		  "OneShot ENTRY velocity jump exceeded 1e-2 cm/s" );
	need( nearF( entryT0.pose.lens.focalLengthMm, 35.0f, 1e-3f ) &&
			  nearF( entryT1.pose.lens.focalLengthMm, 50.0f, 1e-3f ),
		  "OneShot ENTRY focal length endpoints mismatch" );

	// Verify numerical velocity continuity across 72 frames (finite difference matches analytical velocity!)
	const float dt = 1.0f / 60.0f;
	float maxAccelJerk = 0.0f;
	OneShotSample prevS = oneShot.evaluateAtTime( 0.0 );
	for ( uint32_t f = 1u; f <= 72u; ++f ) {
		const OneShotSample curS = oneShot.step( dt );
		const simd_float3 fdVel = ( curS.pose.positionCm - prevS.pose.positionCm ) / dt;
		const simd_float3 avgVel = 0.5f * ( curS.linearVelCmPerSec + prevS.linearVelCmPerSec );
		const float velDiff = simd_length( fdVel - avgVel );
		need( velDiff < 1.5f, "OneShot ENTRY numerical velocity smoothness violated" );
		maxAccelJerk =
			std::max( maxAccelJerk, simd_length( curS.linearAccelCmPerSec2 - prevS.linearAccelCmPerSec2 ) );
		prevS = curS;
	}

	// Symmetric EXIT handoff back into moving live gameplay camera!
	const CameraPose cutEnd = CameraPose::lookAt( { 140.0f, -95.0f, 170.0f }, { 0.0f, 0.0f, 155.0f },
												  CameraLens{ 65.0f, 36.0f, 2.0f, 190.0f, 2.0f, 100000.0f } );
	const simd_float3 cutEndVel{ 20.0f, 40.0f, -8.0f };
	const CameraPose liveExit = CameraPose::lookAt( { -260.0f, -20.0f, 160.0f }, { 20.0f, 0.0f, 145.0f },
													CameraLens{ 35.0f, 36.0f, 2.8f, 285.0f, 2.0f, 100000.0f } );
	const simd_float3 liveExitVel{ 120.0f, 15.0f, 0.0f };

	oneShot.beginOneShotOutOf( cutEnd, cutEndVel, liveExit, liveExitVel, 1.0f );
	const OneShotSample exitT0 = oneShot.evaluateAtTime( 0.0 );
	const OneShotSample exitT1 = oneShot.evaluateAtTime( 1.0 );
	const float exitPosJump = std::max( simd_length( exitT0.pose.positionCm - cutEnd.positionCm ),
										simd_length( exitT1.pose.positionCm - liveExit.positionCm ) );
	const float exitVelJump = std::max( simd_length( exitT0.linearVelCmPerSec - cutEndVel ),
										simd_length( exitT1.linearVelCmPerSec - liveExitVel ) );
	need( exitPosJump < 1e-3f && exitVelJump < 1e-2f,
		  "OneShot EXIT continuity violated: pos=" + std::to_string( exitPosJump ) +
			  " vel=" + std::to_string( exitVelJump ) );

	// 4C. Cinematography Continuity Guard: 180° Line-of-Action + <30° Jump-Cut + Eye-Line Match!
	CinematographyContinuityGuard guard( zoneCfg );
	const simd_float3 actorA{ 0.0f, 0.0f, 0.0f };
	const simd_float3 actorB{ 240.0f, 0.0f, 0.0f };
	const simd_float3 establishingEye{ 120.0f, -260.0f, 165.0f }; // Established on -Y side!
	need( guard.establishLineOfAction( actorA, actorB, establishingEye ),
		  "Failed to establish 180° line of action" );

	// Violating reverse-shot on +Y side (crossed the 180° axis!)
	ContinuityCheckRequest bad180{};
	bad180.hasPreviousPose = true;
	bad180.previousPose = CameraPose::lookAt( establishingEye, { 120.0f, 0.0f, 155.0f } );
	bad180.proposedPose = CameraPose::lookAt( { 180.0f, +190.0f, 165.0f }, { 0.0f, 0.0f, 162.0f } );
	bad180.primarySubjectPosCm = simd_float3{ 0.0f, 0.0f, 162.0f };
	bad180.subjectEyePosCm = simd_float3{ 0.0f, 0.0f, 162.0f };
	bad180.counterpartEyePosCm = simd_float3{ 240.0f, 0.0f, 168.0f };
	bad180.checkEyeLineMatch = true;

	const auto res180 = guard.evaluateCut( bad180 );
	need( res180.hasViolation( LineOfActionCrossed ), "ContinuityGuard missed 180° LineOfActionCrossed" );
	need( res180.wasAutoCorrected, "ContinuityGuard did not auto-mirror 180° violation" );
	need( res180.correctedPose.positionCm.y < -100.0f,
		  "Auto-mirrored reverse-shot did not reflect onto established -Y side" );

	// Violating < 30° jump cut (only 12° camera shift on same subject, same side)
	ContinuityCheckRequest bad30{};
	bad30.hasPreviousPose = true;
	bad30.previousPose = CameraPose::lookAt( { 0.0f, -250.0f, 165.0f }, { 0.0f, 0.0f, 160.0f } );
	const float ang12 = static_cast<float>( 12.0 * kZoneDegToRad );
	bad30.proposedPose = CameraPose::lookAt(
		{ std::sin( ang12 ) * 250.0f, -std::cos( ang12 ) * 250.0f, 165.0f }, { 0.0f, 0.0f, 160.0f } );
	bad30.primarySubjectPosCm = simd_float3{ 0.0f, 0.0f, 160.0f };
	const auto res30 = guard.evaluateCut( bad30 );
	need( res30.hasViolation( JumpCutWarning ) && res30.cutAngleDeg < 15.0f,
		  "ContinuityGuard missed < 30° JumpCutWarning" );
	need( res30.wasAutoCorrected, "ContinuityGuard did not auto-adjust < 30° jump-cut pose" );
	// Verify corrected pose is now >= 30° away from previousPose!
	const simd_float3 vPrev =
		simd_normalize( simd_float3{ bad30.previousPose.positionCm.x, bad30.previousPose.positionCm.y, 0.0f } );
	const simd_float3 vCorr = simd_normalize(
		simd_float3{ res30.correctedPose.positionCm.x, res30.correctedPose.positionCm.y, 0.0f } );
	const double corrAngleDeg =
		std::acos( std::clamp( static_cast<double>( simd_dot( vPrev, vCorr ) ), -1.0, 1.0 ) ) * kZoneRadToDeg;
	need( corrAngleDeg >= 30.0, "Corrected pose did not resolve 30° jump-cut rule" );

	// Eye-Line Mismatch test: camera pitched sharply downward 20° off actor eyeline
	ContinuityCheckRequest badEye{};
	badEye.proposedPose = CameraPose::lookAt( { 180.0f, -200.0f, 165.0f }, { 0.0f, 0.0f, 40.0f } );
	badEye.primarySubjectPosCm = simd_float3{ 0.0f, 0.0f, 162.0f };
	badEye.subjectEyePosCm = simd_float3{ 0.0f, 0.0f, 162.0f };
	badEye.counterpartEyePosCm = simd_float3{ 240.0f, 0.0f, 162.0f };
	badEye.checkEyeLineMatch = true;
	const auto resEye = guard.evaluateCut( badEye );
	need( resEye.hasViolation( EyeLineMismatch ) && resEye.eyeLineErrorDeg > 10.0f,
		  "ContinuityGuard missed EyeLineMismatch" );

	std::printf(
		"  [PASS] Proof 4: Feathered Zones (Box/Sphere/Capsule/Corridor), OneShot C2 "
		"EntryJump=(%.5f cm, %.5f cm/s) ExitJump=(%.5f cm, %.5f cm/s), 180° Mirror & 30° Fix (%.1f°->%.1f°)\n",
		std::max( entryPosJumpStart, entryPosJumpEnd ), std::max( entryVelJumpStart, entryVelJumpEnd ),
		exitPosJump, exitVelJump, res30.cutAngleDeg, corrAngleDeg );
}

// ============================================================================
// Proof 5: Zero Steady-State Allocs, < 5 us/frame M5 Max Telemetry,
//          Upward JSON Overrides (1024 knots / 32 targets / 256 zones),
//          Strict Negative Schema Controls & All 5 Curated Studio Presets!
// ============================================================================
void testZeroAllocsPerfOverridesAndPresets( const fs::path& orraRoot, const CameraTrackSystemConfig& trackCfg,
											const SmartFollowAndFramingConfig& followCfg,
											const CameraZonesAndOneShotDirectorConfig& zoneCfg ) {
	// 5A. Upward JSON overrides (Zero Arbitrary Hard Caps!)
	{
		ConfigRegistry upReg( orraRoot );
		upReg.setEngineOverrideJson( "Camera/TracksAndFollow/CameraTrackSystem",
									 R"({"max_spline_knots": 1024})" );
		upReg.setEngineOverrideJson(
			"Camera/TracksAndFollow/SmartFollowAndFraming",
			R"({"max_group_targets": 32, "multi_whisker_occlusion": {"whisker_count": 13}})" );
		upReg.setEngineOverrideJson( "Camera/TracksAndFollow/CameraZonesAndOneShotDirector",
									 R"({"max_zones": 256})" );

		const auto tRes = CameraTrackSystemConfig::loadDefaultConfig( upReg );
		const auto fRes = SmartFollowAndFramingConfig::loadDefaultConfig( upReg );
		const auto zRes = CameraZonesAndOneShotDirectorConfig::loadDefaultConfig( upReg );
		need( static_cast<bool>( tRes ) && tRes.value()->maxSplineKnots == 1024u,
			  "Upward override max_spline_knots=1024 failed" );
		need( static_cast<bool>( fRes ) && fRes.value()->maxGroupTargets == 32u &&
				  fRes.value()->multiWhiskerOcclusion.whiskerCount == 13u,
			  "Upward override max_group_targets=32 / whisker_count=13 failed" );
		need( static_cast<bool>( zRes ) && zRes.value()->maxZones == 256u,
			  "Upward override max_zones=256 failed" );

		// Exercise 1024 knots, 32 group targets, 13 whiskers, and 256 zones with ZERO steady-state allocs!
		CameraSplineTrack bigTrack( *tRes.value() );
		for ( uint32_t i = 0u; i < 1024u; ++i ) {
			const float x = static_cast<float>( i ) * 25.0f;
			const float y = std::sin( static_cast<float>( i ) * 0.1f ) * 80.0f;
			bigTrack.addKnot( SplineTrackKnot{ { x, y, 160.0f }, { x + 100.0f, 0.0f, 150.0f } } );
		}
		bigTrack.rebuildArcLengthTable();
		need( bigTrack.knotCount() == 1024u, "1024-knot track count mismatch" );

		PrecisionBossLockOnRig bigBoss( *fRes.value() );
		std::vector<FramingTarget> targets32;
		targets32.reserve( 32u );
		for ( uint32_t i = 0u; i < 32u; ++i ) {
			const float a = static_cast<float>( i ) * ( 2.0f * kCamPi / 32.0f );
			targets32.push_back( FramingTarget{
				{ 400.0f + std::cos( a ) * 120.0f, std::sin( a ) * 120.0f, 0.0f }, 220.0f, 50.0f, 1.0f } );
		}
		BossLockOnInputs bin32{};
		bin32.targets = targets32;
		(void)bigBoss.update( bin32, 1.0f / 60.0f );

		CameraZoneBlender bigZones( *zRes.value() );
		CameraZoneProfile zp{};
		for ( uint32_t i = 0u; i < 256u; ++i ) {
			bigZones.addZone( CameraZoneVolume::makeSphere( i + 1u, static_cast<int32_t>( i ),
															{ static_cast<float>( i ) * 400.0f, 0.0f, 0.0f },
															120.0f, 80.0f, zp ) );
		}
		need( bigZones.zoneCount() == 256u, "256-zone blender count mismatch" );

		gAllocCount.store( 0u, std::memory_order_relaxed );
		gCountAllocs.store( true, std::memory_order_release );
		(void)bigTrack.sampleAtArcFraction( 0.63 );
		const auto br32 = bigBoss.update( bin32, 1.0f / 60.0f );
		const auto zr256 = bigZones.evaluate( { 800.0f, 0.0f, 0.0f }, zp );
		gCountAllocs.store( false, std::memory_order_release );
		need( gAllocCount.load( std::memory_order_relaxed ) == 0u,
			  "Upward-override steady-state path allocated on heap!" );
		need( br32.targetsFramed == 32u && br32.occlusion.whiskersFired == 13u && zr256.dominantZoneId == 3u,
			  "Upward-override runtime results mismatch" );
	}

	// 5B. Strict Negative Schema Controls (UnknownKey, SchemaVersionMismatch, RangeViolation, TypeMismatch,
	// MissingRequiredKey)
	{
		ConfigRegistry negReg( orraRoot );
		negReg.setEngineOverrideJson( "Camera/TracksAndFollow/CameraTrackSystem",
									  R"({"bogus_unknown_key": 42})" );
		const auto rUnknown = CameraTrackSystemConfig::loadDefaultConfig( negReg );
		need( !rUnknown && rUnknown.error().code == ConfigErrorCode::UnknownKey,
			  "Negative control failed: UnknownKey not rejected" );

		negReg.clearOverrides();
		negReg.setEngineOverrideJson( "Camera/TracksAndFollow/CameraTrackSystem", R"({"schema_version": 99})" );
		const auto rSchema = CameraTrackSystemConfig::loadDefaultConfig( negReg );
		need( !rSchema && rSchema.error().code == ConfigErrorCode::SchemaVersionMismatch,
			  "Negative control failed: SchemaVersionMismatch not rejected" );

		negReg.clearOverrides();
		negReg.setEngineOverrideJson( "Camera/TracksAndFollow/SmartFollowAndFraming",
									  R"({"follow_framing": {"dead_zone_ndc_x": 5.0}})" );
		const auto rRange = SmartFollowAndFramingConfig::loadDefaultConfig( negReg );
		need( !rRange && rRange.error().code == ConfigErrorCode::RangeViolation,
			  "Negative control failed: RangeViolation not rejected" );

		negReg.clearOverrides();
		negReg.setEngineOverrideJson( "Camera/TracksAndFollow/CameraZonesAndOneShotDirector",
									  R"({"max_zones": "not_an_integer"})" );
		const auto rType = CameraZonesAndOneShotDirectorConfig::loadDefaultConfig( negReg );
		need( !rType && rType.error().code == ConfigErrorCode::TypeMismatch,
			  "Negative control failed: TypeMismatch not rejected" );

		const auto rMissing = negReg.loadFromMemory<CameraZonesAndOneShotDirectorConfig>(
			"neg_missing", R"({"schema_version": 1})" );
		need( !rMissing && rMissing.error().code == ConfigErrorCode::MissingRequiredKey,
			  "Negative control failed: MissingRequiredKey not rejected" );
	}

	// 5C. Validate ALL 5 Curated Studio Presets via strict ConfigReader manifest & deep-subset checks!
	auto validateDeepSubset = []( auto&& self, const ConfigObject& baseObj, const ConfigObject& ovObj,
								  const std::string& label ) -> void {
		for ( size_t i = 0u; i < ovObj.size(); ++i ) {
			const ConfigMember& m = ovObj.memberAt( i );
			const ConfigValue* bv = baseObj.find( m.key );
			need( bv != nullptr, label + ": unknown overlay key '" + m.key + "'" );
			need( bv->kind() == m.value.kind(), label + ": value kind mismatch for key '" + m.key + "'" );
			if ( m.key == "schema_version" ) {
				need( bv->asInt() == m.value.asInt(), label + ": schema_version mismatch" );
			}
			if ( bv->isObject() ) {
				self( self, bv->asObject(), m.value.asObject(), label + "." + m.key );
			}
		}
	};

	const std::array<std::string, 5> presetNames = {
		"DeathStranding2_VistaPullback_OneShot",  "ResidentEvilRequiem_ClaustrophobicOTS_FP",
		"LiesOfP_PrecisionBossLockOn_ParryPunch", "GodOfWar_IntimateOneShot_OverShoulder",
		"Uncharted_SubjectProjected_DollyRail",
	};
	const fs::path presetBaseDir = orraRoot / "Engine" / "Presets" / "Subsystems" / "CameraTracksAndFollow";
	const fs::path baseConfigDir = orraRoot / "Engine" / "Config";
	for ( const std::string& name : presetNames ) {
		const fs::path pDir = presetBaseDir / name;
		const fs::path manifestPath = pDir / "preset_manifest.json";
		need( fs::is_regular_file( manifestPath ), "Missing preset manifest: " + manifestPath.string() );

		auto mDoc = parseConfigFile( manifestPath );
		need( static_cast<bool>( mDoc ) && mDoc.value().isObject(),
			  "Failed to parse manifest " + name + ": " + ( mDoc ? "not object" : mDoc.error().format() ) );
		ConfigReader mr( mDoc.value().asObject(), manifestPath.string() );
		(void)mr.requireSchemaVersion( 1u );
		const std::string id = mr.requireString( "id", false );
		const std::string category = mr.requireString( "category", false );
		(void)mr.requireString( "title", false );
		(void)mr.requireString( "summary", false );
		(void)mr.requireUint( "recommended_stack_layer", 1u, 5u );
		(void)mr.requireStringVector( "tags", 1u, 32u, false );
		(void)mr.requireString( "target_hardware", false );
		(void)mr.requireString( "memory_budget_note", false );
		(void)mr.requireString( "frame_budget_note", false );
		const auto modules = mr.requireStringVector( "overridden_modules", 1u, 32u, false );
		const auto mStrict = mr.finishStrict();
		need( static_cast<bool>( mStrict ), "Strict manifest schema failed for " + name + ": " +
												( mStrict ? "" : mStrict.error().format() ) );
		need( id == "Subsystems/CameraTracksAndFollow/" + name, "Preset manifest id mismatch for " + name );
		need( category == "Subsystems/CameraTracksAndFollow", "Preset category mismatch for " + name );
		need( modules.size() == 3u, "Expected 3 overridden_modules for " + name );

		// Audit every overlay against its base config for strict deep-subset & exact value kind parity!
		for ( const std::string& relMod : modules ) {
			const fs::path basePath = baseConfigDir / relMod;
			const fs::path ovPath = pDir / relMod;
			need( fs::is_regular_file( basePath ), "Missing base config for overlay: " + basePath.string() );
			need( fs::is_regular_file( ovPath ), "Missing overlay file: " + ovPath.string() );
			auto bDoc = parseConfigFile( basePath );
			auto oDoc = parseConfigFile( ovPath );
			need( static_cast<bool>( bDoc ) && bDoc.value().isObject(),
				  "Base parse failed: " + basePath.string() );
			need( static_cast<bool>( oDoc ) && oDoc.value().isObject(),
				  "Overlay parse failed: " + ovPath.string() );
			validateDeepSubset( validateDeepSubset, bDoc.value().asObject(), oDoc.value().asObject(),
								name + "/" + relMod );
		}

		ConfigRegistry pReg( orraRoot );
		pReg.addOverrideSearchRoot( pDir );
		const auto pt = CameraTrackSystemConfig::loadDefaultConfig( pReg );
		const auto pf = SmartFollowAndFramingConfig::loadDefaultConfig( pReg );
		const auto pz = CameraZonesAndOneShotDirectorConfig::loadDefaultConfig( pReg );
		need( static_cast<bool>( pt ) && static_cast<bool>( pf ) && static_cast<bool>( pz ),
			  "Live config load with preset overlay failed for " + name );
		if ( name == "DeathStranding2_VistaPullback_OneShot" ) {
			need( nearF( pt.value()->craneVistaRig.vistaFocalLengthMm, 21.0f, 1e-3f ),
				  "DS2 preset vista focal length override did not apply" );
		} else if ( name == "ResidentEvilRequiem_ClaustrophobicOTS_FP" ) {
			need( pf.value()->multiWhiskerOcclusion.whiskerCount == 9u &&
					  nearF( pf.value()->survivalHorror.otsFocalLengthMm, 50.0f, 1e-3f ),
				  "RE Requiem preset overrides did not apply" );
		} else if ( name == "LiesOfP_PrecisionBossLockOn_ParryPunch" ) {
			need( nearF( pf.value()->bossLockOn.defaultPunchZoomMm, 14.0f, 1e-3f ),
				  "Lies of P preset parry punch override did not apply" );
		} else if ( name == "GodOfWar_IntimateOneShot_OverShoulder" ) {
			need( nearF( pf.value()->followFraming.desiredArmLengthCm, 195.0f, 1e-3f ) &&
					  nearF( pz.value()->oneShotDirector.defaultHandoffDurationSec, 1.35f, 1e-3f ),
				  "God of War preset overrides did not apply" );
		} else if ( name == "Uncharted_SubjectProjected_DollyRail" ) {
			need( pt.value()->maxSplineKnots == 256u &&
					  nearF( pt.value()->subjectProjectedCart.searchWindowCm, 420.0f, 1e-3f ),
				  "Uncharted preset overrides did not apply" );
		}
	}

	// 5D. Full-Stack Steady-State 0-Alloc Proof & < 5 us/frame Apple M5 Max Benchmark!
	TracksAndFollowSuite suite{};
	suite.configureAll( trackCfg, followCfg, zoneCfg );

	CameraSplineTrack benchTrack( trackCfg );
	for ( uint32_t i = 0u; i < 16u; ++i ) {
		const float x = static_cast<float>( i ) * 120.0f;
		const float y = std::sin( static_cast<float>( i ) * 0.45f ) * 180.0f;
		benchTrack.addKnot( SplineTrackKnot{ { x, y, 165.0f }, { x + 150.0f, 0.0f, 150.0f } } );
	}
	benchTrack.rebuildArcLengthTable();
	suite.trackCart.attachPrimaryTrack( &benchTrack );
	suite.trackCart.resetSubjectProjection( { 100.0f, 0.0f, 0.0f } );
	suite.smartFollow.reset( { 100.0f, 0.0f, 0.0f } );
	suite.survivalHorror.reset( 0.0f, 0.0f, 0.35f );

	std::array<FramingTarget, 2> benchTargets = {
		FramingTarget{ { 450.0f, 30.0f, 0.0f }, 420.0f, 95.0f, 1.0f },
		FramingTarget{ { 380.0f, -110.0f, 0.0f }, 185.0f, 50.0f, 0.5f },
	};
	suite.bossLockOn.reset( { 100.0f, 0.0f, 0.0f }, benchTargets[0].positionCm );

	CameraZoneProfile baseZp{};
	for ( uint32_t i = 0u; i < 8u; ++i ) {
		suite.zoneBlender.addZone( CameraZoneVolume::makeBox(
			i + 1u, static_cast<int32_t>( i * 10u ), { static_cast<float>( i ) * 220.0f, 0.0f, 100.0f },
			{ 100.0f, 100.0f, 150.0f }, 120.0f, baseZp ) );
	}

	const CameraPose pA = CameraPose::lookAt( { -200.0f, 0.0f, 160.0f }, { 0.0f, 0.0f, 150.0f } );
	const CameraPose pB = CameraPose::lookAt( { 80.0f, 140.0f, 155.0f }, { 0.0f, 0.0f, 155.0f } );
	suite.oneShotDirector.beginOneShotInto( pA, { 100.0f, 0.0f, 0.0f }, pB, { 0.0f, 20.0f, 0.0f }, 1.25f );
	(void)suite.continuityGuard.establishLineOfAction( { 0.0f, 0.0f, 0.0f }, { 250.0f, 0.0f, 0.0f },
													   { 125.0f, -240.0f, 160.0f } );

	MultiAabbWorld benchWorld{};
	benchWorld.count = 2u;
	benchWorld.boxes[0] = AabbObstacle{ { -400.0f, -250.0f, 0.0f }, { 2000.0f, -160.0f, 400.0f } };
	benchWorld.boxes[1] = AabbObstacle{ { -400.0f, +160.0f, 0.0f }, { 2000.0f, +250.0f, 400.0f } };
	CameraCollisionQuery benchQuery{ &MultiAabbWorld::raycast, &benchWorld };

	SmartFollowInputs sfIn{};
	sfIn.subjectPosCm = { 240.0f, 10.0f, 0.0f };
	sfIn.subjectVelCmPerSec = { 180.0f, 0.0f, 0.0f };
	sfIn.collision = benchQuery;

	SurvivalHorrorInputs shIn{};
	shIn.characterPosCm = { 240.0f, 10.0f, 0.0f };
	shIn.perspectiveBlend01 = 0.45f;
	shIn.fearIntensity01 = 0.6f;
	shIn.leanAmount = 0.5f;
	shIn.collision = benchQuery;

	BossLockOnInputs blIn{};
	blIn.playerPosCm = { 240.0f, 10.0f, 0.0f };
	blIn.playerVelCmPerSec = { 0.0f, 120.0f, 0.0f };
	blIn.carriedMassKg = 45.0f;
	blIn.targets = benchTargets;
	blIn.collision = benchQuery;

	ContinuityCheckRequest cReq{};
	cReq.hasPreviousPose = true;
	cReq.previousPose = pA;
	cReq.proposedPose = pB;
	cReq.primarySubjectPosCm = { 0.0f, 0.0f, 155.0f };

	// Warmup
	const float dt = 1.0f / 60.0f;
	for ( uint32_t w = 0u; w < 100u; ++w ) {
		(void)suite.trackCart.stepSubjectProjectedCart( sfIn.subjectPosCm, dt );
		(void)suite.smartFollow.update( sfIn, dt );
		(void)suite.survivalHorror.update( shIn, dt );
		(void)suite.bossLockOn.update( blIn, dt );
		(void)suite.zoneBlender.evaluate( sfIn.subjectPosCm, baseZp );
		(void)suite.oneShotDirector.evaluateAtTime( 0.5 );
		(void)suite.continuityGuard.evaluateCut( cReq );
	}

	constexpr uint32_t kIters = 10000u;
	float sink = 0.0f;
	gAllocCount.store( 0u, std::memory_order_relaxed );
	gCountAllocs.store( true, std::memory_order_release );
	const auto t0 = std::chrono::steady_clock::now();
	for ( uint32_t i = 0u; i < kIters; ++i ) {
		const float x = 150.0f + static_cast<float>( i % 500u ) * 2.0f;
		sfIn.subjectPosCm.x = x;
		shIn.characterPosCm.x = x;
		blIn.playerPosCm.x = x;
		const auto c1 = suite.trackCart.stepSubjectProjectedCart( sfIn.subjectPosCm, dt );
		const auto c2 = suite.smartFollow.update( sfIn, dt );
		const auto c3 = suite.survivalHorror.update( shIn, dt );
		const auto c4 = suite.bossLockOn.update( blIn, dt );
		const auto c5 = suite.zoneBlender.evaluate( sfIn.subjectPosCm, baseZp );
		const auto c6 = suite.oneShotDirector.evaluateAtTime( 0.5 );
		const auto c7 = suite.continuityGuard.evaluateCut( cReq );
		sink += c1.positionCm.x + c2.pose.positionCm.x + c3.pose.positionCm.x + c4.pose.positionCm.x +
				c5.profile.desiredArmLengthCm + c6.pose.positionCm.x + c7.cutAngleDeg;
	}
	const auto t1 = std::chrono::steady_clock::now();
	gCountAllocs.store( false, std::memory_order_release );

	const uint64_t steadyAllocs = gAllocCount.load( std::memory_order_relaxed );
	const double totalUs = std::chrono::duration_cast<std::chrono::nanoseconds>( t1 - t0 ).count() * 1e-3;
	const double usPerFrame = totalUs / static_cast<double>( kIters );
	need( std::isfinite( sink ), "Benchmark produced non-finite output" );
	need( steadyAllocs == 0u,
		  "Steady-state full-stack heap allocations != 0: " + std::to_string( steadyAllocs ) );
	need( usPerFrame < 5.0,
		  "Full-stack per-frame runtime exceeded 5.0 us budget: " + std::to_string( usPerFrame ) + " us" );

	std::printf(
		"  [PASS] Proof 5: Steady-State Allocs=%llu (EXACT 0), Full Stack=%.3f us/frame (<5 us), "
		"Upward Overrides (1024/32/256/13) OK, 5 Negative Controls OK, 5/5 Studio Presets Validated!\n",
		static_cast<unsigned long long>( steadyAllocs ), usPerFrame );
}

} // namespace

int main() {
	try {
		std::printf( "=== OrraMetal CameraTracksAndFollow Verification Suite ===\n" );
		const fs::path orraRoot = engine::core::detail::discoverConfigRoot( {} );
		ConfigRegistry registry( orraRoot );

		const auto trackCfgRes = CameraTrackSystemConfig::loadDefaultConfig( registry );
		need( static_cast<bool>( trackCfgRes ), "Failed to load camera_track_system_config.json: " +
													( trackCfgRes ? "" : trackCfgRes.error().format() ) );

		const auto followCfgRes = SmartFollowAndFramingConfig::loadDefaultConfig( registry );
		need( static_cast<bool>( followCfgRes ), "Failed to load smart_follow_and_framing_config.json: " +
													 ( followCfgRes ? "" : followCfgRes.error().format() ) );

		const auto zoneCfgRes = CameraZonesAndOneShotDirectorConfig::loadDefaultConfig( registry );
		need( static_cast<bool>( zoneCfgRes ),
			  "Failed to load camera_zones_and_one_shot_director_config.json: " +
				  ( zoneCfgRes ? "" : zoneCfgRes.error().format() ) );

		testTrackSystemAndVista( *trackCfgRes.value() );
		testMultiWhiskerAndSmartFollow( *followCfgRes.value() );
		testSurvivalHorrorAndBossLockOn( *followCfgRes.value() );
		testZonesOneShotAndContinuity( *trackCfgRes.value(), *zoneCfgRes.value() );
		testZeroAllocsPerfOverridesAndPresets( orraRoot, *trackCfgRes.value(), *followCfgRes.value(),
											   *zoneCfgRes.value() );

		std::printf( "=== ALL CameraTracksAndFollow PROOFS PASSED! ===\n" );
		return 0;
	} catch ( const std::exception& e ) {
		std::fprintf( stderr, "ERROR: %s\n", e.what() );
		return 1;
	}
}
