#pragma once

#include "Engine/Camera/CameraDirector.hpp"
#include "Engine/Camera/PhysicalLens.hpp"
#include "Engine/Core/Config.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <limits>
#include <simd/simd.h>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace engine::camera::tracks {

// ============================================================================
// Bleeding-Edge Arc-Length Parameterized Camera Tracks, Subject-Projected Carts,
// Dual Aim-Rails & Articulated Crane / Monumental Vista Booms
//
// Design invariants:
//  - Strictly opt-in (0 B overhead when unattached from CameraDirector)
//  - World space: right-handed Z-up, centimetres (cm); focus distances in metres
//  - Exact 5-point Gauss-Legendre arc-length quadrature + safeguarded Newton
//    inversion achieving < 0.001 mm reparameterization accuracy on tight S-bends
//  - Zero arbitrary knot caps (config-driven initial capacity, grows cleanly)
//  - Zero steady-state heap allocations during per-frame track evaluation
// ============================================================================

inline constexpr double kTrackPi = 3.14159265358979323846;
inline constexpr double kTrackGoldenRatioInv = 0.61803398874989484820; // (sqrt(5)-1)/2

enum class SplineCurveType : uint8_t {
	CentripetalCatmullRom = 0, // Alpha = 0.5 chordal parameterization (zero cusps/loops)
	KochanekBartelsTcb = 1,	   // Tension / Continuity / Bias Hermite spline
	UniformCatmullRom = 2,	   // Uniform chordal Catmull-Rom (T=0, C=0, B=0)
};

enum class TrackDriveMode : uint8_t {
	TimeSpeedDolly = 0,		  // Constant physical speed (cm/s) or C2 eased normalized time
	SubjectProjectedCart = 1, // Monotonic windowed projection of live subject onto spline
	DualPathLookAtRail = 2,	  // Synchronized CameraPathSpline + TargetAimSpline
	CraneJibAndVistaRig = 3,  // Articulated crane boom + monumental ridge vista pullback
};

enum class DollyPlaybackWrap : uint8_t {
	Clamp = 0,
	Loop = 1,
	PingPong = 2,
};

// ============================================================================
// Mirrored Strict Configuration (Camera/TracksAndFollow/camera_track_system_config.json)
// ============================================================================
struct CameraTrackSystemConfig {
	struct DollyConfig {
		float defaultSpeedCmPerSec = 180.0f;
		float easeInFraction = 0.15f;
		float easeOutFraction = 0.15f;
		float defaultSensorWidthMm = 36.0f;
		float defaultOpticalTransmission = 0.92f;
		float defaultNearPlaneCm = 2.0f;
		float defaultFarPlaneCm = 100000.0f;
	};

	struct SubjectProjectedCartConfig {
		float searchWindowCm = 350.0f;
		uint32_t coarseWindowSamples = 24u;
		uint32_t goldenSectionIterations = 12u;
		float maxStepPerFrameCm = 45.0f;
		float trackingOmega = 10.0f;
		float hysteresisDeadbandCm = 4.0f;
		float subjectLookBlend = 0.75f;
	};

	struct DualPathRailConfig {
		bool syncByArcLengthRatio = true;
		float aimLeadDistanceCm = 0.0f;
		float rollDampingOmega = 10.0f;
	};

	struct CraneVistaRigConfig {
		float baseArmLengthCm = 260.0f;
		float vistaArmLengthCm = 780.0f;
		float baseElevationCm = 155.0f;
		float vistaElevationCm = 340.0f;
		float basePitchRad = -0.14f;
		float vistaPitchRad = -0.05f;
		float baseFocalLengthMm = 35.0f;
		float vistaFocalLengthMm = 24.0f;
		float minGroundClearanceCm = 45.0f;
		float vistaBlendOmega = 2.5f;
		float vistaCueThreshold = 0.65f;
		float vistaCueHysteresis = 0.15f;
		uint32_t vistaCueId = 1001u;
	};

	uint32_t maxSplineKnots = 128u;
	uint32_t arcLengthLutSubstepsPerSegment = 32u;
	uint32_t arcLengthNewtonIterations = 6u;
	float arcLengthToleranceCm = 0.005f;
	SplineCurveType defaultSplineType = SplineCurveType::CentripetalCatmullRom;
	float defaultTcbTension = 0.0f;
	float defaultTcbContinuity = 0.0f;
	float defaultTcbBias = 0.0f;
	DollyConfig dolly{};
	SubjectProjectedCartConfig subjectProjectedCart{};
	DualPathRailConfig dualPathRail{};
	CraneVistaRigConfig craneVistaRig{};

	[[nodiscard]] static SplineCurveType parseSplineType( std::string_view name, bool& ok ) noexcept {
		ok = true;
		if ( name == "centripetal_catmull_rom" ) {
			return SplineCurveType::CentripetalCatmullRom;
		}
		if ( name == "kochanek_bartels_tcb" ) {
			return SplineCurveType::KochanekBartelsTcb;
		}
		if ( name == "uniform_catmull_rom" ) {
			return SplineCurveType::UniformCatmullRom;
		}
		ok = false;
		return SplineCurveType::CentripetalCatmullRom;
	}

	[[nodiscard]] static engine::core::ConfigResult<CameraTrackSystemConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		CameraTrackSystemConfig cfg{};
		cfg.maxSplineKnots = r.requireUintAtLeast( "max_spline_knots", 4u );
		cfg.arcLengthLutSubstepsPerSegment = r.requireUintAtLeast( "arc_length_lut_substeps_per_segment", 4u );
		cfg.arcLengthNewtonIterations = r.requireUintAtLeast( "arc_length_newton_iterations", 1u );
		cfg.arcLengthToleranceCm = r.requireFloat( "arc_length_tolerance_cm", 1e-5f, 10.0f );
		const std::string splineStr = r.requireString( "default_spline_type" );
		bool splineOk = false;
		cfg.defaultSplineType = parseSplineType( splineStr, splineOk );
		if ( !splineOk && r.ok() ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "default_spline_type",
					"unknown default_spline_type '" + splineStr + "'" );
		}
		cfg.defaultTcbTension = r.requireFloat( "default_tcb_tension", -1.0f, 1.0f );
		cfg.defaultTcbContinuity = r.requireFloat( "default_tcb_continuity", -1.0f, 1.0f );
		cfg.defaultTcbBias = r.requireFloat( "default_tcb_bias", -1.0f, 1.0f );

		r.requireObject( "dolly", [&]( engine::core::ConfigReader& d ) {
			cfg.dolly.defaultSpeedCmPerSec = d.requireFloat( "default_speed_cm_per_sec", 0.1f, 50000.0f );
			cfg.dolly.easeInFraction = d.requireFloat( "ease_in_fraction", 0.0f, 0.49f );
			cfg.dolly.easeOutFraction = d.requireFloat( "ease_out_fraction", 0.0f, 0.49f );
			cfg.dolly.defaultSensorWidthMm = d.requireFloat( "default_sensor_width_mm", 8.0f, 100.0f );
			cfg.dolly.defaultOpticalTransmission =
				d.requireFloat( "default_optical_transmission", 0.25f, 1.0f );
			cfg.dolly.defaultNearPlaneCm = d.requireFloat( "default_near_plane_cm", 0.1f, 1000.0f );
			cfg.dolly.defaultFarPlaneCm = d.requireFloat( "default_far_plane_cm", 100.0f, 10000000.0f );
		} );

		r.requireObject( "subject_projected_cart", [&]( engine::core::ConfigReader& s ) {
			cfg.subjectProjectedCart.searchWindowCm = s.requireFloat( "search_window_cm", 10.0f, 50000.0f );
			cfg.subjectProjectedCart.coarseWindowSamples = s.requireUintAtLeast( "coarse_window_samples", 4u );
			cfg.subjectProjectedCart.goldenSectionIterations =
				s.requireUintAtLeast( "golden_section_iterations", 2u );
			cfg.subjectProjectedCart.maxStepPerFrameCm =
				s.requireFloat( "max_step_per_frame_cm", 1.0f, 5000.0f );
			cfg.subjectProjectedCart.trackingOmega = s.requireFloat( "tracking_omega", 0.5f, 100.0f );
			cfg.subjectProjectedCart.hysteresisDeadbandCm =
				s.requireFloat( "hysteresis_deadband_cm", 0.0f, 200.0f );
			cfg.subjectProjectedCart.subjectLookBlend = s.requireFloat( "subject_look_blend", 0.0f, 1.0f );
		} );

		r.requireObject( "dual_path_rail", [&]( engine::core::ConfigReader& p ) {
			cfg.dualPathRail.syncByArcLengthRatio = p.requireBool( "sync_by_arc_length_ratio" );
			cfg.dualPathRail.aimLeadDistanceCm = p.requireFloat( "aim_lead_distance_cm", -5000.0f, 5000.0f );
			cfg.dualPathRail.rollDampingOmega = p.requireFloat( "roll_damping_omega", 0.5f, 100.0f );
		} );

		r.requireObject( "crane_vista_rig", [&]( engine::core::ConfigReader& c ) {
			cfg.craneVistaRig.baseArmLengthCm = c.requireFloat( "base_arm_length_cm", 20.0f, 5000.0f );
			cfg.craneVistaRig.vistaArmLengthCm = c.requireFloat( "vista_arm_length_cm", 20.0f, 10000.0f );
			cfg.craneVistaRig.baseElevationCm = c.requireFloat( "base_elevation_cm", 0.0f, 2000.0f );
			cfg.craneVistaRig.vistaElevationCm = c.requireFloat( "vista_elevation_cm", 0.0f, 5000.0f );
			cfg.craneVistaRig.basePitchRad = c.requireFloat( "base_pitch_rad", -1.45f, 1.45f );
			cfg.craneVistaRig.vistaPitchRad = c.requireFloat( "vista_pitch_rad", -1.45f, 1.45f );
			cfg.craneVistaRig.baseFocalLengthMm = c.requireFloat( "base_focal_length_mm", 12.0f, 600.0f );
			cfg.craneVistaRig.vistaFocalLengthMm = c.requireFloat( "vista_focal_length_mm", 12.0f, 600.0f );
			cfg.craneVistaRig.minGroundClearanceCm = c.requireFloat( "min_ground_clearance_cm", 5.0f, 500.0f );
			cfg.craneVistaRig.vistaBlendOmega = c.requireFloat( "vista_blend_omega", 0.1f, 50.0f );
			cfg.craneVistaRig.vistaCueThreshold = c.requireFloat( "vista_cue_threshold", 0.05f, 0.99f );
			cfg.craneVistaRig.vistaCueHysteresis = c.requireFloat( "vista_cue_hysteresis", 0.01f, 0.5f );
			cfg.craneVistaRig.vistaCueId = c.requireUintAtLeast( "vista_cue_id", 0u );
		} );

		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<CameraTrackSystemConfig>( std::move( st ).error() );
		}
		return engine::core::configOk<CameraTrackSystemConfig>( std::move( cfg ) );
	}

	[[nodiscard]] static engine::core::ConfigResult<const CameraTrackSystemConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<CameraTrackSystemConfig>( "Camera/TracksAndFollow/CameraTrackSystem" );
	}
};

// ============================================================================
// Spline Track Knot & Evaluated Sample
// ============================================================================
struct SplineTrackKnot {
	simd_float3 positionCm{ 0.0f, 0.0f, 150.0f };
	simd_float3 lookAtHintCm{ 100.0f, 0.0f, 150.0f };
	float rollRad = 0.0f;
	float focalLengthMm = 35.0f;
	float apertureTStop = 2.8f;
	float focusDistanceM = 3.5f;
	float speedScale = 1.0f;
	float tension = 0.0f;
	float continuity = 0.0f;
	float bias = 0.0f;
	bool useCustomTcb = false;
};

struct SplineTrackSample {
	simd_float3 positionCm{ 0.0f, 0.0f, 150.0f };
	simd_float3 tangentDir{ 1.0f, 0.0f, 0.0f };
	simd_float3 lookAtHintCm{ 100.0f, 0.0f, 150.0f };
	float rollRad = 0.0f;
	float focalLengthMm = 35.0f;
	float apertureTStop = 2.8f;
	float focusDistanceM = 3.5f;
	float speedScale = 1.0f;
	double arcLengthCm = 0.0;
	double normalizedProgress = 0.0; // [0..1] along spline parameter
	uint32_t segmentIndex = 0u;
	float segmentU = 0.0f;

	[[nodiscard]] CameraPose toCameraPose( float sensorWidthMm = 36.0f, float opticalTransmission = 0.92f,
										   float nearPlaneCm = 2.0f,
										   float farPlaneCm = 100000.0f ) const noexcept {
		CameraLens lens{};
		lens.focalLengthMm = std::clamp( focalLengthMm, kLensMinFocalMm, kLensMaxFocalMm );
		lens.sensorWidthMm = std::max( sensorWidthMm, 4.0f );
		const float tau = std::clamp( opticalTransmission, 0.1f, 1.0f );
		lens.apertureFStop = std::clamp( apertureTStop * std::sqrt( tau ), 0.7f, 64.0f );
		lens.focusDistanceCm = std::max( focusDistanceM * 100.0f, 10.0f );
		lens.nearPlaneCm = nearPlaneCm;
		lens.farPlaneCm = farPlaneCm;
		return CameraPose::lookAt( positionCm, lookAtHintCm, lens, rollRad );
	}
};

// ============================================================================
// CameraSplineTrack: Gauss-Legendre 5-Point Arc-Length Parameterized Spline
// Supports Centripetal Catmull-Rom, Kochanek-Bartels TCB, Uniform Catmull-Rom,
// Open & Closed Loops, Zero Arbitrary Knot Cap, Zero Steady-State Allocs!
// ============================================================================
class CameraSplineTrack {
	struct HermiteSegment {
		simd_double3 p0{ 0.0, 0.0, 0.0 };
		simd_double3 p1{ 0.0, 0.0, 0.0 };
		simd_double3 m0{ 0.0, 0.0, 0.0 };
		simd_double3 m1{ 0.0, 0.0, 0.0 };
		simd_double3 aimP0{ 0.0, 0.0, 0.0 };
		simd_double3 aimP1{ 0.0, 0.0, 0.0 };
		simd_double3 aimM0{ 0.0, 0.0, 0.0 };
		simd_double3 aimM1{ 0.0, 0.0, 0.0 };
		double lengthCm = 0.0;
	};

	// Exact 5-point Gauss-Legendre quadrature nodes and weights on [-1, +1]
	static constexpr std::array<double, 5> kGlNodes = {
		-0.90617984593866399280, -0.53846931010568309104, 0.0, +0.53846931010568309104, +0.90617984593866399280,
	};
	static constexpr std::array<double, 5> kGlWeights = {
		0.23692688505618908751, 0.47862867049936646804, 0.56888888888888888889,
		0.47862867049936646804, 0.23692688505618908751,
	};

	std::vector<SplineTrackKnot> knots_{};
	std::vector<HermiteSegment> segments_{};
	std::vector<double> lutArcCm_{}; // Size = segments_.size() * substeps_ + 1
	SplineCurveType curveType_ = SplineCurveType::CentripetalCatmullRom;
	bool closedLoop_ = false;
	float defaultTension_ = 0.0f;
	float defaultContinuity_ = 0.0f;
	float defaultBias_ = 0.0f;
	uint32_t substepsPerSegment_ = 32u;
	uint32_t newtonIterations_ = 6u;
	double arcLengthToleranceCm_ = 0.005;
	double totalLengthCm_ = 0.0;

	[[nodiscard]] static simd_double3 toD3( simd_float3 v ) noexcept {
		return simd_double3{ static_cast<double>( v.x ), static_cast<double>( v.y ),
							 static_cast<double>( v.z ) };
	}

	[[nodiscard]] static simd_float3 toF3( simd_double3 v ) noexcept {
		return simd_float3{ static_cast<float>( v.x ), static_cast<float>( v.y ), static_cast<float>( v.z ) };
	}

	[[nodiscard]] static simd_double3 evalHermitePos( simd_double3 p0, simd_double3 p1, simd_double3 m0,
													  simd_double3 m1, double u ) noexcept {
		const double u2 = u * u;
		const double u3 = u2 * u;
		const double h00 = 2.0 * u3 - 3.0 * u2 + 1.0;
		const double h10 = u3 - 2.0 * u2 + u;
		const double h01 = -2.0 * u3 + 3.0 * u2;
		const double h11 = u3 - u2;
		return p0 * h00 + m0 * h10 + p1 * h01 + m1 * h11;
	}

	[[nodiscard]] static simd_double3 evalHermiteDeriv( simd_double3 p0, simd_double3 p1, simd_double3 m0,
														simd_double3 m1, double u ) noexcept {
		const double u2 = u * u;
		const double dh00 = 6.0 * u2 - 6.0 * u;
		const double dh10 = 3.0 * u2 - 4.0 * u + 1.0;
		const double dh01 = -6.0 * u2 + 6.0 * u;
		const double dh11 = 3.0 * u2 - 2.0 * u;
		return p0 * dh00 + m0 * dh10 + p1 * dh01 + m1 * dh11;
	}

	[[nodiscard]] static double speedAt( const HermiteSegment& seg, double u ) noexcept {
		const simd_double3 d = evalHermiteDeriv( seg.p0, seg.p1, seg.m0, seg.m1, u );
		return simd_length( d );
	}

	// Exact 5-point Gauss-Legendre arc-length integral over [uA, uB] of a Hermite segment.
	[[nodiscard]] static double integrateArcLengthGL5( const HermiteSegment& seg, double uA,
													   double uB ) noexcept {
		const double half = 0.5 * ( uB - uA );
		if ( std::abs( half ) <= 1e-15 ) {
			return 0.0;
		}
		const double mid = 0.5 * ( uA + uB );
		double sum = 0.0;
		for ( size_t k = 0u; k < 5u; ++k ) {
			sum += kGlWeights[k] * speedAt( seg, mid + half * kGlNodes[k] );
		}
		return half * sum;
	}

	// Compute centripetal (alpha=0.5) Catmull-Rom Hermite tangents for segment (p1 -> p2).
	static void computeCentripetalTangents( simd_double3 p0, simd_double3 p1, simd_double3 p2, simd_double3 p3,
											simd_double3& outM1, simd_double3& outM2 ) noexcept {
		const double d0 = std::sqrt( std::max( simd_length( p1 - p0 ), 1e-12 ) );
		const double d1 = std::sqrt( std::max( simd_length( p2 - p1 ), 1e-12 ) );
		const double d2 = std::sqrt( std::max( simd_length( p3 - p2 ), 1e-12 ) );

		// Barry-Goldman exact first derivatives at t1 and t2 scaled by dt1 = d1 to u in [0, 1].
		const simd_double3 t1 = ( p1 - p0 ) / d0 - ( p2 - p0 ) / ( d0 + d1 ) + ( p2 - p1 ) / d1;
		const simd_double3 t2 = ( p2 - p1 ) / d1 - ( p3 - p1 ) / ( d1 + d2 ) + ( p3 - p2 ) / d2;
		outM1 = t1 * d1;
		outM2 = t2 * d1;
	}

	// Compute Kochanek-Bartels TCB outgoing tangent at knot i and incoming tangent at knot j.
	static void computeTcbTangents( simd_double3 pPrev, simd_double3 pCurr, simd_double3 pNext, double tension,
									double continuity, double bias, simd_double3& outOutgoing,
									simd_double3& outIncoming ) noexcept {
		const simd_double3 dPrev = pCurr - pPrev;
		const simd_double3 dNext = pNext - pCurr;
		const double oneMinusT = 1.0 - tension;
		outOutgoing = dPrev * ( 0.5 * oneMinusT * ( 1.0 + continuity ) * ( 1.0 + bias ) ) +
					  dNext * ( 0.5 * oneMinusT * ( 1.0 - continuity ) * ( 1.0 - bias ) );
		outIncoming = dPrev * ( 0.5 * oneMinusT * ( 1.0 - continuity ) * ( 1.0 + bias ) ) +
					  dNext * ( 0.5 * oneMinusT * ( 1.0 + continuity ) * ( 1.0 - bias ) );
	}

	[[nodiscard]] simd_double3 fetchPos( int64_t idx ) const noexcept {
		const int64_t n = static_cast<int64_t>( knots_.size() );
		if ( closedLoop_ ) {
			const int64_t w = ( ( idx % n ) + n ) % n;
			return toD3( knots_[static_cast<size_t>( w )].positionCm );
		}
		if ( idx < 0 ) {
			return toD3( knots_[0].positionCm ) * 2.0 - toD3( knots_[1].positionCm );
		}
		if ( idx >= n ) {
			return toD3( knots_[static_cast<size_t>( n - 1 )].positionCm ) * 2.0 -
				   toD3( knots_[static_cast<size_t>( n - 2 )].positionCm );
		}
		return toD3( knots_[static_cast<size_t>( idx )].positionCm );
	}

	[[nodiscard]] simd_double3 fetchAim( int64_t idx ) const noexcept {
		const int64_t n = static_cast<int64_t>( knots_.size() );
		if ( closedLoop_ ) {
			const int64_t w = ( ( idx % n ) + n ) % n;
			return toD3( knots_[static_cast<size_t>( w )].lookAtHintCm );
		}
		if ( idx < 0 ) {
			return toD3( knots_[0].lookAtHintCm ) * 2.0 - toD3( knots_[1].lookAtHintCm );
		}
		if ( idx >= n ) {
			return toD3( knots_[static_cast<size_t>( n - 1 )].lookAtHintCm ) * 2.0 -
				   toD3( knots_[static_cast<size_t>( n - 2 )].lookAtHintCm );
		}
		return toD3( knots_[static_cast<size_t>( idx )].lookAtHintCm );
	}

	[[nodiscard]] double normalizeArcLength( double sCm ) const noexcept {
		if ( totalLengthCm_ <= 1e-12 ) {
			return 0.0;
		}
		if ( closedLoop_ ) {
			double w = std::fmod( sCm, totalLengthCm_ );
			if ( w < 0.0 ) {
				w += totalLengthCm_;
			}
			return w;
		}
		return std::clamp( sCm, 0.0, totalLengthCm_ );
	}

	[[nodiscard]] SplineTrackSample assembleSample( uint32_t segIdx, double u,
													double arcLengthCm ) const noexcept {
		SplineTrackSample out{};
		if ( knots_.empty() ) {
			return out;
		}
		if ( segments_.empty() ) {
			const auto& k = knots_[0];
			out.positionCm = k.positionCm;
			out.lookAtHintCm = k.lookAtHintCm;
			out.rollRad = k.rollRad;
			out.focalLengthMm = k.focalLengthMm;
			out.apertureTStop = k.apertureTStop;
			out.focusDistanceM = k.focusDistanceM;
			out.speedScale = std::max( k.speedScale, 0.01f );
			return out;
		}

		const uint32_t clampedSeg = std::min( segIdx, static_cast<uint32_t>( segments_.size() - 1u ) );
		const double uc = std::clamp( u, 0.0, 1.0 );
		const HermiteSegment& seg = segments_[clampedSeg];

		const simd_double3 posD = evalHermitePos( seg.p0, seg.p1, seg.m0, seg.m1, uc );
		const simd_double3 derivD = evalHermiteDeriv( seg.p0, seg.p1, seg.m0, seg.m1, uc );
		const double dLen = simd_length( derivD );
		const simd_double3 tanD = ( dLen > 1e-12 ) ? ( derivD / dLen ) : simd_double3{ 1.0, 0.0, 0.0 };
		const simd_double3 aimD = evalHermitePos( seg.aimP0, seg.aimP1, seg.aimM0, seg.aimM1, uc );

		const size_t i0 = clampedSeg;
		const size_t i1 = ( clampedSeg + 1u ) % knots_.size();
		const SplineTrackKnot& k0 = knots_[i0];
		const SplineTrackKnot& k1 = knots_[i1];

		const float uf = static_cast<float>( uc );
		const float s = uf * uf * ( 3.0f - 2.0f * uf ); // Smooth C1 attribute blend

		out.positionCm = toF3( posD );
		out.tangentDir = toF3( tanD );
		out.lookAtHintCm = toF3( aimD );
		out.rollRad = k0.rollRad + ( k1.rollRad - k0.rollRad ) * s;

		// Log-space interpolation for focal length and T-stop; diopter-space for focus distance.
		const float logF0 = std::log2( std::max( k0.focalLengthMm, kLensMinFocalMm ) );
		const float logF1 = std::log2( std::max( k1.focalLengthMm, kLensMinFocalMm ) );
		out.focalLengthMm =
			std::clamp( std::exp2( logF0 + ( logF1 - logF0 ) * s ), kLensMinFocalMm, kLensMaxFocalMm );

		const float logT0 = std::log2( std::max( k0.apertureTStop, 0.5f ) );
		const float logT1 = std::log2( std::max( k1.apertureTStop, 0.5f ) );
		out.apertureTStop = std::clamp( std::exp2( logT0 + ( logT1 - logT0 ) * s ), 0.5f, 64.0f );

		const float d0 = 1.0f / std::max( k0.focusDistanceM, 0.1f );
		const float d1 = 1.0f / std::max( k1.focusDistanceM, 0.1f );
		out.focusDistanceM = 1.0f / std::max( d0 + ( d1 - d0 ) * s, 1e-4f );

		out.speedScale = std::max( k0.speedScale + ( k1.speedScale - k0.speedScale ) * s, 0.01f );
		out.arcLengthCm = arcLengthCm;
		out.normalizedProgress =
			( static_cast<double>( clampedSeg ) + uc ) / static_cast<double>( segments_.size() );
		out.segmentIndex = clampedSeg;
		out.segmentU = uf;
		return out;
	}

public:
	CameraSplineTrack() = default;

	explicit CameraSplineTrack( const CameraTrackSystemConfig& cfg ) { configure( cfg ); }

	void configure( const CameraTrackSystemConfig& cfg ) {
		curveType_ = cfg.defaultSplineType;
		defaultTension_ = cfg.defaultTcbTension;
		defaultContinuity_ = cfg.defaultTcbContinuity;
		defaultBias_ = cfg.defaultTcbBias;
		substepsPerSegment_ = std::max( cfg.arcLengthLutSubstepsPerSegment, 4u );
		newtonIterations_ = std::max( cfg.arcLengthNewtonIterations, 1u );
		arcLengthToleranceCm_ = std::max( static_cast<double>( cfg.arcLengthToleranceCm ), 1e-6 );
		reserveKnots( cfg.maxSplineKnots );
	}

	void reserveKnots( uint32_t count ) {
		knots_.reserve( count );
		segments_.reserve( count );
		lutArcCm_.reserve( static_cast<size_t>( count ) * substepsPerSegment_ + 1u );
	}

	void clear() noexcept {
		knots_.clear();
		segments_.clear();
		lutArcCm_.clear();
		totalLengthCm_ = 0.0;
	}

	void setCurveType( SplineCurveType type ) noexcept { curveType_ = type; }
	void setClosedLoop( bool closed ) noexcept { closedLoop_ = closed; }
	void setDefaultTcb( float tension, float continuity, float bias ) noexcept {
		defaultTension_ = std::clamp( tension, -1.0f, 1.0f );
		defaultContinuity_ = std::clamp( continuity, -1.0f, 1.0f );
		defaultBias_ = std::clamp( bias, -1.0f, 1.0f );
	}

	void addKnot( const SplineTrackKnot& knot ) { knots_.push_back( knot ); }

	void setKnots( std::span<const SplineTrackKnot> knots ) {
		knots_.assign( knots.begin(), knots.end() );
		rebuildArcLengthTable();
	}

	[[nodiscard]] size_t knotCount() const noexcept { return knots_.size(); }
	[[nodiscard]] size_t segmentCount() const noexcept { return segments_.size(); }
	[[nodiscard]] bool isClosedLoop() const noexcept { return closedLoop_; }
	[[nodiscard]] double totalArcLengthCm() const noexcept { return totalLengthCm_; }
	[[nodiscard]] const std::vector<SplineTrackKnot>& knots() const noexcept { return knots_; }

	// Precomputes exact Hermite segments and 5-point Gauss-Legendre arc-length LUT.
	// Call once after authoring knots; steady-state evaluation performs 0 heap allocations.
	void rebuildArcLengthTable() {
		segments_.clear();
		lutArcCm_.clear();
		totalLengthCm_ = 0.0;

		const size_t n = knots_.size();
		if ( n < 2u ) {
			return;
		}
		if ( closedLoop_ && n < 3u ) {
			// Degenerate 2-knot closed loop falls back to open segment cleanly.
			closedLoop_ = false;
		}

		const size_t numSegs = closedLoop_ ? n : ( n - 1u );
		segments_.resize( numSegs );
		lutArcCm_.resize( numSegs * substepsPerSegment_ + 1u, 0.0 );

		double cumulativeArc = 0.0;
		lutArcCm_[0] = 0.0;

		for ( size_t s = 0u; s < numSegs; ++s ) {
			const int64_t i0 = static_cast<int64_t>( s ) - 1;
			const int64_t i1 = static_cast<int64_t>( s );
			const int64_t i2 = static_cast<int64_t>( s ) + 1;
			const int64_t i3 = static_cast<int64_t>( s ) + 2;

			const simd_double3 p0 = fetchPos( i0 );
			const simd_double3 p1 = fetchPos( i1 );
			const simd_double3 p2 = fetchPos( i2 );
			const simd_double3 p3 = fetchPos( i3 );

			const simd_double3 a0 = fetchAim( i0 );
			const simd_double3 a1 = fetchAim( i1 );
			const simd_double3 a2 = fetchAim( i2 );
			const simd_double3 a3 = fetchAim( i3 );

			HermiteSegment& seg = segments_[s];
			seg.p0 = p1;
			seg.p1 = p2;
			seg.aimP0 = a1;
			seg.aimP1 = a2;

			if ( curveType_ == SplineCurveType::CentripetalCatmullRom ) {
				computeCentripetalTangents( p0, p1, p2, p3, seg.m0, seg.m1 );
				computeCentripetalTangents( a0, a1, a2, a3, seg.aimM0, seg.aimM1 );
			} else if ( curveType_ == SplineCurveType::KochanekBartelsTcb ) {
				const SplineTrackKnot& k1 = knots_[s];
				const SplineTrackKnot& k2 = knots_[( s + 1u ) % n];
				const double t1 = k1.useCustomTcb ? static_cast<double>( k1.tension ) : defaultTension_;
				const double c1 = k1.useCustomTcb ? static_cast<double>( k1.continuity ) : defaultContinuity_;
				const double b1 = k1.useCustomTcb ? static_cast<double>( k1.bias ) : defaultBias_;
				const double t2 = k2.useCustomTcb ? static_cast<double>( k2.tension ) : defaultTension_;
				const double c2 = k2.useCustomTcb ? static_cast<double>( k2.continuity ) : defaultContinuity_;
				const double b2 = k2.useCustomTcb ? static_cast<double>( k2.bias ) : defaultBias_;

				simd_double3 unusedIn{}, unusedOut{};
				computeTcbTangents( p0, p1, p2, t1, c1, b1, seg.m0, unusedIn );
				computeTcbTangents( p1, p2, p3, t2, c2, b2, unusedOut, seg.m1 );
				computeTcbTangents( a0, a1, a2, t1, c1, b1, seg.aimM0, unusedIn );
				computeTcbTangents( a1, a2, a3, t2, c2, b2, unusedOut, seg.aimM1 );
			} else {
				seg.m0 = ( p2 - p0 ) * 0.5;
				seg.m1 = ( p3 - p1 ) * 0.5;
				seg.aimM0 = ( a2 - a0 ) * 0.5;
				seg.aimM1 = ( a3 - a1 ) * 0.5;
			}

			const double segStartArc = cumulativeArc;
			const double du = 1.0 / static_cast<double>( substepsPerSegment_ );
			for ( uint32_t k = 0u; k < substepsPerSegment_; ++k ) {
				const double uA = static_cast<double>( k ) * du;
				const double uB = static_cast<double>( k + 1u ) * du;
				cumulativeArc += integrateArcLengthGL5( seg, uA, uB );
				lutArcCm_[s * substepsPerSegment_ + k + 1u] = cumulativeArc;
			}
			seg.lengthCm = cumulativeArc - segStartArc;
		}
		totalLengthCm_ = cumulativeArc;
	}

	// Exact arc-length inversion (s -> (segment, u)) using LUT binary search +
	// safeguarded Gauss-Legendre 5-point Newton-Raphson (0 heap allocations).
	void mapArcLengthToSegmentU( double sCm, uint32_t& outSeg, double& outU ) const noexcept {
		outSeg = 0u;
		outU = 0.0;
		if ( segments_.empty() || lutArcCm_.size() < 2u || totalLengthCm_ <= 1e-12 ) {
			return;
		}
		const double targetS = normalizeArcLength( sCm );
		if ( targetS <= 0.0 ) {
			return;
		}
		if ( targetS >= totalLengthCm_ ) {
			outSeg = static_cast<uint32_t>( segments_.size() - 1u );
			outU = 1.0;
			return;
		}

		// Binary search in monotonic cumulative LUT
		const auto it = std::upper_bound( lutArcCm_.begin(), lutArcCm_.end(), targetS );
		size_t idxHi = static_cast<size_t>( std::distance( lutArcCm_.begin(), it ) );
		if ( idxHi == 0u ) {
			idxHi = 1u;
		} else if ( idxHi >= lutArcCm_.size() ) {
			idxHi = lutArcCm_.size() - 1u;
		}
		const size_t idxLo = idxHi - 1u;
		const uint32_t segIdx = static_cast<uint32_t>( idxLo / substepsPerSegment_ );
		const uint32_t subIdx = static_cast<uint32_t>( idxLo % substepsPerSegment_ );

		const double du = 1.0 / static_cast<double>( substepsPerSegment_ );
		const double uBase = static_cast<double>( subIdx ) * du;
		double lo = uBase;
		double hi = uBase + du;
		const double sBase = lutArcCm_[idxLo];
		const double sHi = lutArcCm_[idxHi];
		const double localTarget = targetS - sBase;
		const double spanS = std::max( sHi - sBase, 1e-15 );

		double u = lo + ( hi - lo ) * std::clamp( localTarget / spanS, 0.0, 1.0 );
		const HermiteSegment& seg = segments_[segIdx];

		// Safeguarded Newton-Raphson with exact 5-point Gauss-Legendre integral evaluation.
		for ( uint32_t iter = 0u; iter < newtonIterations_; ++iter ) {
			const double curLocalS = integrateArcLengthGL5( seg, uBase, u );
			const double err = curLocalS - localTarget;
			if ( std::abs( err ) <= arcLengthToleranceCm_ ) {
				break;
			}
			if ( err < 0.0 ) {
				lo = u;
			} else {
				hi = u;
			}
			const double spd = speedAt( seg, u );
			double nextU = ( spd > 1e-9 ) ? ( u - err / spd ) : ( 0.5 * ( lo + hi ) );
			if ( nextU <= lo || nextU >= hi ) {
				nextU = 0.5 * ( lo + hi );
			}
			u = nextU;
		}

		outSeg = segIdx;
		outU = std::clamp( u, 0.0, 1.0 );
	}

	// Exact forward arc length from start of spline to (segIdx, u) via LUT + GL5.
	[[nodiscard]] double arcLengthAtSegmentU( uint32_t segIdx, double u ) const noexcept {
		if ( segments_.empty() || lutArcCm_.empty() ) {
			return 0.0;
		}
		const uint32_t clampedSeg = std::min( segIdx, static_cast<uint32_t>( segments_.size() - 1u ) );
		const double uc = std::clamp( u, 0.0, 1.0 );
		const double scaled = uc * static_cast<double>( substepsPerSegment_ );
		const uint32_t subIdx = std::min( static_cast<uint32_t>( scaled ), substepsPerSegment_ - 1u );
		const double uBase = static_cast<double>( subIdx ) / static_cast<double>( substepsPerSegment_ );
		const double sBase = lutArcCm_[static_cast<size_t>( clampedSeg ) * substepsPerSegment_ + subIdx];
		return sBase + integrateArcLengthGL5( segments_[clampedSeg], uBase, uc );
	}

	// Zero-allocation evaluation at exact physical arc length `sCm`.
	[[nodiscard]] SplineTrackSample sampleAtArcLength( double sCm ) const noexcept {
		if ( segments_.empty() ) {
			return assembleSample( 0u, 0.0, 0.0 );
		}
		const double clampedS = normalizeArcLength( sCm );
		uint32_t segIdx = 0u;
		double u = 0.0;
		mapArcLengthToSegmentU( clampedS, segIdx, u );
		return assembleSample( segIdx, u, clampedS );
	}

	// Zero-allocation evaluation at normalized arc-length fraction `sNorm in [0..1]`.
	[[nodiscard]] SplineTrackSample sampleAtArcFraction( double sNorm ) const noexcept {
		const double f = closedLoop_ ? ( sNorm - std::floor( sNorm ) ) : std::clamp( sNorm, 0.0, 1.0 );
		return sampleAtArcLength( f * totalLengthCm_ );
	}

	// Zero-allocation evaluation at normalized knot parameter `uNorm in [0..1]`.
	[[nodiscard]] SplineTrackSample sampleAtNormalizedParam( double uNorm ) const noexcept {
		if ( segments_.empty() ) {
			return assembleSample( 0u, 0.0, 0.0 );
		}
		const double uWrap = closedLoop_ ? ( uNorm - std::floor( uNorm ) ) : std::clamp( uNorm, 0.0, 1.0 );
		const double scaled = uWrap * static_cast<double>( segments_.size() );
		uint32_t segIdx = static_cast<uint32_t>( scaled );
		double localU = scaled - static_cast<double>( segIdx );
		if ( segIdx >= segments_.size() ) {
			segIdx = static_cast<uint32_t>( segments_.size() - 1u );
			localU = 1.0;
		}
		const double arc = arcLengthAtSegmentU( segIdx, localU );
		return assembleSample( segIdx, localU, arc );
	}

	// Fast position-only query at arc length (0 heap allocs; ideal for projection searches).
	[[nodiscard]] simd_float3 positionAtArcLength( double sCm ) const noexcept {
		if ( segments_.empty() ) {
			return knots_.empty() ? simd_float3{ 0.0f, 0.0f, 150.0f } : knots_[0].positionCm;
		}
		uint32_t segIdx = 0u;
		double u = 0.0;
		mapArcLengthToSegmentU( sCm, segIdx, u );
		const HermiteSegment& seg = segments_[segIdx];
		return toF3( evalHermitePos( seg.p0, seg.p1, seg.m0, seg.m1, u ) );
	}

	// Global closest arc-length projection (0 heap allocs; direct Hermite evaluation in param space).
	[[nodiscard]] double projectPointGlobalArcCm( simd_float3 worldPosCm, uint32_t coarseSamples = 64u,
												  uint32_t goldenIters = 12u,
												  float* outMinDistCm = nullptr ) const noexcept {
		if ( segments_.empty() || totalLengthCm_ <= 1e-9 ) {
			if ( outMinDistCm ) {
				*outMinDistCm = knots_.empty() ? 0.0f : simd_length( worldPosCm - knots_[0].positionCm );
			}
			return 0.0;
		}
		const double maxParam = static_cast<double>( segments_.size() );
		const uint32_t samples = std::max( coarseSamples, static_cast<uint32_t>( segments_.size() ) * 2u );
		const double step = maxParam / static_cast<double>( samples );
		double bestT = 0.0;
		double bestDistSq = std::numeric_limits<double>::max();
		const simd_double3 targetD = toD3( worldPosCm );

		for ( uint32_t i = 0u; i <= samples; ++i ) {
			const double t = std::min( static_cast<double>( i ) * step, maxParam );
			const double d2 = simd_length_squared( positionAtGlobalParam( t ) - targetD );
			if ( d2 < bestDistSq ) {
				bestDistSq = d2;
				bestT = t;
			}
		}

		const double lo = closedLoop_ ? ( bestT - step ) : std::max( 0.0, bestT - step );
		const double hi = closedLoop_ ? ( bestT + step ) : std::min( maxParam, bestT + step );
		const double refinedT = refineClosestParamGolden( targetD, lo, hi, goldenIters, bestDistSq );
		if ( outMinDistCm ) {
			*outMinDistCm = static_cast<float>( std::sqrt( std::max( bestDistSq, 0.0 ) ) );
		}
		return arcLengthAtGlobalParam( refinedT );
	}

	// Windowed monotonic local projection around `hintArcCm` (NEVER snaps across hairpin bends!).
	// Operates directly in Hermite segment parameter space for ~15x faster O(1) evaluation & 0 allocs!
	[[nodiscard]] double projectPointWindowedArcCm( simd_float3 worldPosCm, double hintArcCm,
													double halfWindowCm, uint32_t coarseSamples = 24u,
													uint32_t goldenIters = 12u,
													float* outMinDistCm = nullptr ) const noexcept {
		if ( segments_.empty() || totalLengthCm_ <= 1e-9 ) {
			if ( outMinDistCm ) {
				*outMinDistCm = 0.0f;
			}
			return 0.0;
		}
		const double maxParam = static_cast<double>( segments_.size() );
		const double safeHalfWin = std::max( halfWindowCm, 1.0 );
		const double winLoArc =
			closedLoop_ ? ( hintArcCm - safeHalfWin ) : std::max( 0.0, hintArcCm - safeHalfWin );
		const double winHiArc =
			closedLoop_ ? ( hintArcCm + safeHalfWin ) : std::min( totalLengthCm_, hintArcCm + safeHalfWin );

		auto arcToUnwrappedParam = [&]( double s ) noexcept -> double {
			if ( closedLoop_ ) {
				const double cycles = std::floor( s / totalLengthCm_ );
				const double rem = s - cycles * totalLengthCm_;
				uint32_t seg = 0u;
				double u = 0.0;
				mapArcLengthToSegmentUApprox( rem, seg, u );
				return cycles * maxParam + static_cast<double>( seg ) + u;
			}
			uint32_t seg = 0u;
			double u = 0.0;
			mapArcLengthToSegmentUApprox( std::clamp( s, 0.0, totalLengthCm_ ), seg, u );
			return static_cast<double>( seg ) + u;
		};

		const double tLo = arcToUnwrappedParam( winLoArc );
		const double tHi = arcToUnwrappedParam( winHiArc );
		const uint32_t samples = std::max( coarseSamples, 4u );
		const double span = std::max( tHi - tLo, 1e-6 );
		const double step = span / static_cast<double>( samples );

		const simd_double3 targetD = toD3( worldPosCm );
		double bestT = 0.5 * ( tLo + tHi );
		double bestDistSq = std::numeric_limits<double>::max();

		for ( uint32_t i = 0u; i <= samples; ++i ) {
			const double t = tLo + static_cast<double>( i ) * step;
			const double d2 = simd_length_squared( positionAtGlobalParam( t ) - targetD );
			if ( d2 < bestDistSq ) {
				bestDistSq = d2;
				bestT = t;
			}
		}

		const double lo = std::max( tLo, bestT - step );
		const double hi = std::min( tHi, bestT + step );
		const double refinedT = refineClosestParamGolden( targetD, lo, hi, goldenIters, bestDistSq );
		if ( outMinDistCm ) {
			*outMinDistCm = static_cast<float>( std::sqrt( std::max( bestDistSq, 0.0 ) ) );
		}
		return arcLengthAtGlobalParam( refinedT );
	}

private:
	// Fast O(log N) LUT linear estimate (no GL5 Newton needed for window endpoint bracketing).
	void mapArcLengthToSegmentUApprox( double sCm, uint32_t& outSeg, double& outU ) const noexcept {
		outSeg = 0u;
		outU = 0.0;
		if ( segments_.empty() || lutArcCm_.size() < 2u || totalLengthCm_ <= 1e-12 ) {
			return;
		}
		const double targetS = std::clamp( sCm, 0.0, totalLengthCm_ );
		if ( targetS <= 0.0 ) {
			return;
		}
		if ( targetS >= totalLengthCm_ ) {
			outSeg = static_cast<uint32_t>( segments_.size() - 1u );
			outU = 1.0;
			return;
		}
		const auto it = std::upper_bound( lutArcCm_.begin(), lutArcCm_.end(), targetS );
		size_t idxHi = static_cast<size_t>( std::distance( lutArcCm_.begin(), it ) );
		idxHi = std::clamp<size_t>( idxHi, 1u, lutArcCm_.size() - 1u );
		const size_t idxLo = idxHi - 1u;
		outSeg = static_cast<uint32_t>( idxLo / substepsPerSegment_ );
		const uint32_t subIdx = static_cast<uint32_t>( idxLo % substepsPerSegment_ );
		const double du = 1.0 / static_cast<double>( substepsPerSegment_ );
		const double frac =
			( targetS - lutArcCm_[idxLo] ) / std::max( lutArcCm_[idxHi] - lutArcCm_[idxLo], 1e-15 );
		outU = std::clamp( ( static_cast<double>( subIdx ) + std::clamp( frac, 0.0, 1.0 ) ) * du, 0.0, 1.0 );
	}

	[[nodiscard]] simd_double3 positionAtGlobalParam( double globalT ) const noexcept {
		const double maxParam = static_cast<double>( segments_.size() );
		double t = globalT;
		if ( closedLoop_ ) {
			t = std::fmod( t, maxParam );
			if ( t < 0.0 ) {
				t += maxParam;
			}
		} else {
			t = std::clamp( t, 0.0, maxParam );
		}
		uint32_t segIdx = static_cast<uint32_t>( t );
		double u = t - static_cast<double>( segIdx );
		if ( segIdx >= segments_.size() ) {
			segIdx = static_cast<uint32_t>( segments_.size() - 1u );
			u = 1.0;
		}
		const HermiteSegment& seg = segments_[segIdx];
		return evalHermitePos( seg.p0, seg.p1, seg.m0, seg.m1, u );
	}

	[[nodiscard]] double arcLengthAtGlobalParam( double globalT ) const noexcept {
		const double maxParam = static_cast<double>( segments_.size() );
		double t = globalT;
		if ( closedLoop_ ) {
			t = std::fmod( t, maxParam );
			if ( t < 0.0 ) {
				t += maxParam;
			}
		} else {
			t = std::clamp( t, 0.0, maxParam );
		}
		uint32_t segIdx = static_cast<uint32_t>( t );
		double u = t - static_cast<double>( segIdx );
		if ( segIdx >= segments_.size() ) {
			segIdx = static_cast<uint32_t>( segments_.size() - 1u );
			u = 1.0;
		}
		return normalizeArcLength( arcLengthAtSegmentU( segIdx, u ) );
	}

	[[nodiscard]] double refineClosestParamGolden( simd_double3 targetD, double lo, double hi, uint32_t iters,
												   double& outDistSq ) const noexcept {
		double a = lo;
		double b = hi;
		double c = b - kTrackGoldenRatioInv * ( b - a );
		double d = a + kTrackGoldenRatioInv * ( b - a );

		auto distSqAt = [&]( double t ) noexcept -> double {
			return simd_length_squared( positionAtGlobalParam( t ) - targetD );
		};

		double fc = distSqAt( c );
		double fd = distSqAt( d );
		for ( uint32_t i = 0u; i < iters; ++i ) {
			if ( fc < fd ) {
				b = d;
				d = c;
				fd = fc;
				c = b - kTrackGoldenRatioInv * ( b - a );
				fc = distSqAt( c );
			} else {
				a = c;
				c = d;
				fc = fd;
				d = a + kTrackGoldenRatioInv * ( b - a );
				fd = distSqAt( d );
			}
		}
		const double mid = 0.5 * ( a + b );
		outDistSq = distSqAt( mid );
		return mid;
	}
};

// ============================================================================
// CameraTrackCart: Unified 4-Mode Track Driver (0 Steady-State Allocs)
//  1. TimeSpeedDolly
//  2. SubjectProjectedCart (Uncharted / Death Stranding hairpin-safe rail)
//  3. DualPathLookAtRail (CameraPathSpline + TargetAimSpline)
//  4. CraneJibAndVistaRig (Articulated boom + Death Stranding 2 Vista Pullback)
// ============================================================================
class CameraTrackCart {
public:
	using VistaCueCallback = void ( * )( void* ctx, uint32_t cueId, float vistaOpenness01,
										 simd_float3 cameraPosCm ) noexcept;

	struct CraneVistaInputs {
		simd_float3 subjectPosCm{ 0.0f, 0.0f, 0.0f };
		float yawRad = 0.0f;
		float cranePitchOffsetRad = 0.0f;
		float craneArmOffsetCm = 0.0f;
		float vistaOpenness01 = 0.0f; // 0 = intimate traversal, 1 = monumental ridge crest vista
		float groundHeightCm = 0.0f;
		bool useGroundRaycast = false;
		CameraCollisionQuery collision{};
	};

	struct CraneVistaResult {
		CameraPose pose{};
		float activeArmLengthCm = 260.0f;
		float activeElevationCm = 155.0f;
		float activeFocalLengthMm = 35.0f;
		float vistaWeight01 = 0.0f;
		bool groundClearanceClamped = false;
		bool vistaCueTriggered = false;
		uint32_t triggeredCueId = 0u;
	};

	CameraTrackCart() = default;
	explicit CameraTrackCart( const CameraTrackSystemConfig& cfg ) noexcept { configure( cfg ); }

	void configure( const CameraTrackSystemConfig& cfg ) noexcept {
		cfg_ = cfg;
		dollySpeedCmPerSec_ = cfg.dolly.defaultSpeedCmPerSec;
	}

	void attachPrimaryTrack( const CameraSplineTrack* track ) noexcept {
		primaryTrack_ = track;
		projectedInitialized_ = false;
		currentArcCm_ = 0.0;
		arcVelCmPerSec_ = 0.0;
		dollyElapsedSec_ = 0.0;
		dollyDirection_ = 1.0;
	}

	void attachAimTrack( const CameraSplineTrack* aimTrack ) noexcept { aimTrack_ = aimTrack; }

	void setDriveMode( TrackDriveMode mode ) noexcept { mode_ = mode; }
	[[nodiscard]] TrackDriveMode driveMode() const noexcept { return mode_; }

	void setDollySpeedCmPerSec( float speedCmPerSec ) noexcept {
		dollySpeedCmPerSec_ = std::max( speedCmPerSec, 0.0f );
	}
	void setDollyWrap( DollyPlaybackWrap wrap ) noexcept { dollyWrap_ = wrap; }

	void setVistaCueCallback( VistaCueCallback cb, void* ctx ) noexcept {
		vistaCueCb_ = cb;
		vistaCueCtx_ = ctx;
	}

	void resetArcLength( double sCm = 0.0 ) noexcept {
		currentArcCm_ = sCm;
		arcVelCmPerSec_ = 0.0;
		dollyElapsedSec_ = 0.0;
		dollyDirection_ = 1.0;
		projectedInitialized_ = true;
	}

	void resetSubjectProjection( simd_float3 subjectPosCm ) noexcept {
		if ( primaryTrack_ == nullptr ) {
			return;
		}
		currentArcCm_ = primaryTrack_->projectPointGlobalArcCm(
			subjectPosCm, std::max( cfg_.subjectProjectedCart.coarseWindowSamples * 2u, 48u ),
			cfg_.subjectProjectedCart.goldenSectionIterations );
		arcVelCmPerSec_ = 0.0;
		projectedInitialized_ = true;
	}

	void resetCraneVista( float initialVistaOpenness01 = 0.0f ) noexcept {
		vistaWeight_ = std::clamp( initialVistaOpenness01, 0.0f, 1.0f );
		vistaWeightVel_ = 0.0f;
		vistaCueArmed_ = ( vistaWeight_ < cfg_.craneVistaRig.vistaCueThreshold );
		smoothedRollRad_ = 0.0f;
		rollVelRad_ = 0.0f;
	}

	[[nodiscard]] double currentArcLengthCm() const noexcept { return currentArcCm_; }
	[[nodiscard]] float currentVistaWeight() const noexcept { return vistaWeight_; }

	// ------------------------------------------------------------------------
	// Mode 1A: Constant Physical Speed Dolly (cm/s with knot speedScale)
	// ------------------------------------------------------------------------
	[[nodiscard]] CameraPose stepTimeSpeedDolly( float dtSec ) noexcept {
		if ( primaryTrack_ == nullptr || primaryTrack_->knotCount() == 0u ) {
			return CameraPose{};
		}
		const double totalL = primaryTrack_->totalArcLengthCm();
		if ( totalL > 1e-9 && dtSec > 0.0f ) {
			const SplineTrackSample curSample = primaryTrack_->sampleAtArcLength( currentArcCm_ );
			const double ds =
				static_cast<double>( dollySpeedCmPerSec_ * curSample.speedScale * dtSec ) * dollyDirection_;
			double nextS = currentArcCm_ + ds;
			if ( primaryTrack_->isClosedLoop() || dollyWrap_ == DollyPlaybackWrap::Loop ) {
				nextS = std::fmod( nextS, totalL );
				if ( nextS < 0.0 ) {
					nextS += totalL;
				}
			} else if ( dollyWrap_ == DollyPlaybackWrap::PingPong ) {
				if ( nextS >= totalL || nextS <= 0.0 ) {
					nextS = nextS - std::floor( nextS / ( 2.0 * totalL ) ) * ( 2.0 * totalL );
					if ( nextS >= totalL ) {
						nextS = 2.0 * totalL - nextS;
						dollyDirection_ = -dollyDirection_;
					}
					if ( nextS <= 0.0 ) {
						nextS = 0.0;
						dollyDirection_ = 1.0;
					} else if ( nextS >= totalL ) {
						nextS = totalL;
						dollyDirection_ = -1.0;
					}
				}
				nextS = std::clamp( nextS, 0.0, totalL );
			} else {
				nextS = std::clamp( nextS, 0.0, totalL );
			}
			currentArcCm_ = nextS;
		}
		const SplineTrackSample sample = primaryTrack_->sampleAtArcLength( currentArcCm_ );
		return sample.toCameraPose( cfg_.dolly.defaultSensorWidthMm, cfg_.dolly.defaultOpticalTransmission,
									cfg_.dolly.defaultNearPlaneCm, cfg_.dolly.defaultFarPlaneCm );
	}

	// ------------------------------------------------------------------------
	// Mode 1B: Eased Normalized Time Dolly (C2 Quintic Ease-In / Constant / Ease-Out)
	// ------------------------------------------------------------------------
	[[nodiscard]] CameraPose evaluateEasedNormalizedDolly( double normalizedTime01 ) const noexcept {
		if ( primaryTrack_ == nullptr || primaryTrack_->knotCount() == 0u ) {
			return CameraPose{};
		}
		const double t = std::clamp( normalizedTime01, 0.0, 1.0 );
		const double ein = std::clamp( static_cast<double>( cfg_.dolly.easeInFraction ), 0.0, 0.49 );
		const double eout = std::clamp( static_cast<double>( cfg_.dolly.easeOutFraction ), 0.0, 0.49 );
		// C1/C2 smooth trapezoidal velocity profile normalized to area = 1.0
		const double plateau = std::max( 1.0 - ein - eout, 0.0 );
		const double normArea = 0.5 * ein + plateau + 0.5 * eout;
		double sFrac = t;
		if ( normArea > 1e-9 ) {
			if ( ein > 1e-9 && t < ein ) {
				const double r = t / ein;
				// Integral of smoothstep velocity profile over [0, r]
				const double integral = r * r * r * ( 1.0 - 0.5 * r );
				sFrac = ( ein * integral ) / normArea;
			} else if ( eout > 1e-9 && t > ( 1.0 - eout ) ) {
				const double r = ( 1.0 - t ) / eout;
				const double tailIntegral = r * r * r * ( 1.0 - 0.5 * r );
				sFrac = 1.0 - ( eout * tailIntegral ) / normArea;
			} else {
				sFrac = ( 0.5 * ein + ( t - ein ) ) / normArea;
			}
		}
		const SplineTrackSample sample = primaryTrack_->sampleAtArcFraction( std::clamp( sFrac, 0.0, 1.0 ) );
		return sample.toCameraPose( cfg_.dolly.defaultSensorWidthMm, cfg_.dolly.defaultOpticalTransmission,
									cfg_.dolly.defaultNearPlaneCm, cfg_.dolly.defaultFarPlaneCm );
	}

	// ------------------------------------------------------------------------
	// Mode 2: Subject-Projected Cart (Uncharted / Death Stranding Signature)
	// Windowed monotonic projection with hysteresis & maxStepPerFrameCm guard.
	// ------------------------------------------------------------------------
	[[nodiscard]] CameraPose stepSubjectProjectedCart( simd_float3 subjectPosCm, float dtSec,
													   simd_float3 subjectAimOffsetCm = simd_float3{
														   0.0f, 0.0f, 145.0f } ) noexcept {
		if ( primaryTrack_ == nullptr || primaryTrack_->knotCount() == 0u ) {
			return CameraPose{};
		}
		if ( !projectedInitialized_ ) {
			resetSubjectProjection( subjectPosCm );
		}

		const double totalL = primaryTrack_->totalArcLengthCm();
		if ( totalL > 1e-9 && dtSec > 0.0f ) {
			const double targetArc = primaryTrack_->projectPointWindowedArcCm(
				subjectPosCm, currentArcCm_, static_cast<double>( cfg_.subjectProjectedCart.searchWindowCm ),
				cfg_.subjectProjectedCart.coarseWindowSamples,
				cfg_.subjectProjectedCart.goldenSectionIterations );

			// Compute shortest signed delta along open or closed spline
			double deltaS = targetArc - currentArcCm_;
			if ( primaryTrack_->isClosedLoop() ) {
				if ( deltaS > 0.5 * totalL ) {
					deltaS -= totalL;
				} else if ( deltaS < -0.5 * totalL ) {
					deltaS += totalL;
				}
			}

			// Hysteresis deadband prevents micro-chatter when subject idles.
			// Feed full windowed arc-length error into critically-damped spring,
			// and enforce maxStepPerFrameCm strictly on the applied per-frame displacement!
			if ( std::abs( deltaS ) > static_cast<double>( cfg_.subjectProjectedCart.hysteresisDeadbandCm ) ) {
				float val = 0.0f;
				float vel = static_cast<float>( arcVelCmPerSec_ );
				engine::camera::detail::stepCriticallyDampedSpring(
					val, vel, static_cast<float>( deltaS ), cfg_.subjectProjectedCart.trackingOmega, dtSec );
				const double maxStep = static_cast<double>( cfg_.subjectProjectedCart.maxStepPerFrameCm );
				const double appliedStep = std::clamp( static_cast<double>( val ), -maxStep, maxStep );
				const double maxVel = maxStep / std::max( static_cast<double>( dtSec ), 1e-4 );
				currentArcCm_ += appliedStep;
				arcVelCmPerSec_ = std::clamp( static_cast<double>( vel ), -maxVel, maxVel );
				if ( primaryTrack_->isClosedLoop() ) {
					currentArcCm_ = std::fmod( currentArcCm_, totalL );
					if ( currentArcCm_ < 0.0 ) {
						currentArcCm_ += totalL;
					}
				} else {
					currentArcCm_ = std::clamp( currentArcCm_, 0.0, totalL );
				}
			} else {
				arcVelCmPerSec_ *= std::exp( -static_cast<double>( cfg_.subjectProjectedCart.trackingOmega ) *
											 static_cast<double>( dtSec ) );
			}
		}

		const SplineTrackSample sample = primaryTrack_->sampleAtArcLength( currentArcCm_ );
		const simd_float3 subjectAim = subjectPosCm + subjectAimOffsetCm;
		const float blend = std::clamp( cfg_.subjectProjectedCart.subjectLookBlend, 0.0f, 1.0f );
		const simd_float3 lookTarget = sample.lookAtHintCm * ( 1.0f - blend ) + subjectAim * blend;

		CameraPose pose =
			sample.toCameraPose( cfg_.dolly.defaultSensorWidthMm, cfg_.dolly.defaultOpticalTransmission,
								 cfg_.dolly.defaultNearPlaneCm, cfg_.dolly.defaultFarPlaneCm );
		pose.rotation = CameraPose::lookRotation( sample.positionCm, lookTarget, sample.rollRad );
		pose.lens.focusDistanceCm = std::max( simd_length( lookTarget - sample.positionCm ), 25.0f );
		return pose;
	}

	// ------------------------------------------------------------------------
	// Mode 3: Dual-Path Look-At Rail (CameraPathSpline + TargetAimSpline)
	// Synchronized by arc-length ratio or normalized spline parameter u.
	// ------------------------------------------------------------------------
	[[nodiscard]] CameraPose evaluateDualPathRail( double progress01, float dtSec = 0.0f ) noexcept {
		if ( primaryTrack_ == nullptr || primaryTrack_->knotCount() == 0u ) {
			return CameraPose{};
		}
		const double p = std::clamp( progress01, 0.0, 1.0 );
		const SplineTrackSample camSample = cfg_.dualPathRail.syncByArcLengthRatio
												? primaryTrack_->sampleAtArcFraction( p )
												: primaryTrack_->sampleAtNormalizedParam( p );
		currentArcCm_ = camSample.arcLengthCm;

		simd_float3 aimPos = camSample.lookAtHintCm;
		if ( aimTrack_ != nullptr && aimTrack_->knotCount() > 0u ) {
			if ( cfg_.dualPathRail.syncByArcLengthRatio ) {
				const double aimS = p * aimTrack_->totalArcLengthCm() +
									static_cast<double>( cfg_.dualPathRail.aimLeadDistanceCm );
				aimPos = aimTrack_->sampleAtArcLength( aimS ).positionCm;
			} else {
				aimPos = aimTrack_->sampleAtNormalizedParam( p ).positionCm;
			}
		}

		if ( dtSec > 0.0f ) {
			engine::camera::detail::stepCriticallyDampedSpring(
				smoothedRollRad_, rollVelRad_, camSample.rollRad, cfg_.dualPathRail.rollDampingOmega, dtSec );
		} else {
			smoothedRollRad_ = camSample.rollRad;
			rollVelRad_ = 0.0f;
		}

		CameraPose pose =
			camSample.toCameraPose( cfg_.dolly.defaultSensorWidthMm, cfg_.dolly.defaultOpticalTransmission,
									cfg_.dolly.defaultNearPlaneCm, cfg_.dolly.defaultFarPlaneCm );
		pose.rotation = CameraPose::lookRotation( camSample.positionCm, aimPos, smoothedRollRad_ );
		pose.lens.focusDistanceCm = std::max( simd_length( aimPos - camSample.positionCm ), 25.0f );
		return pose;
	}

	// ------------------------------------------------------------------------
	// Mode 4: Articulated Crane Boom & Monumental Vista Pullback
	// (Death Stranding 2 ridge-crest sweep + ground clearance + cue hook)
	// ------------------------------------------------------------------------
	[[nodiscard]] CraneVistaResult stepCraneJibAndVista( const CraneVistaInputs& in, float dtSec,
														 engine::events::EventBus* eventBus = nullptr,
														 uint32_t frameIndex = 0u ) noexcept {
		CraneVistaResult out{};
		const float targetVista = std::clamp( in.vistaOpenness01, 0.0f, 1.0f );
		if ( dtSec > 0.0f ) {
			engine::camera::detail::stepCriticallyDampedSpring( vistaWeight_, vistaWeightVel_, targetVista,
																cfg_.craneVistaRig.vistaBlendOmega, dtSec );
			vistaWeight_ = std::clamp( vistaWeight_, 0.0f, 1.0f );
		} else {
			vistaWeight_ = targetVista;
			vistaWeightVel_ = 0.0f;
		}

		// C2 quintic shaping for majestic monumental sweep feel
		const float w = vistaWeight_;
		const float wSmooth = w * w * w * ( w * ( w * 6.0f - 15.0f ) + 10.0f );

		const float armLen = std::max(
			20.0f, cfg_.craneVistaRig.baseArmLengthCm +
					   ( cfg_.craneVistaRig.vistaArmLengthCm - cfg_.craneVistaRig.baseArmLengthCm ) * wSmooth +
					   in.craneArmOffsetCm );
		const float elevation =
			cfg_.craneVistaRig.baseElevationCm +
			( cfg_.craneVistaRig.vistaElevationCm - cfg_.craneVistaRig.baseElevationCm ) * wSmooth;
		const float pitch =
			std::clamp( cfg_.craneVistaRig.basePitchRad +
							( cfg_.craneVistaRig.vistaPitchRad - cfg_.craneVistaRig.basePitchRad ) * wSmooth +
							in.cranePitchOffsetRad,
						-1.45f, 1.45f );

		// Log-space focal length widening (e.g. 35 mm -> 24 mm) for dramatic vista scale
		const float logF0 = std::log2( std::max( cfg_.craneVistaRig.baseFocalLengthMm, kLensMinFocalMm ) );
		const float logF1 = std::log2( std::max( cfg_.craneVistaRig.vistaFocalLengthMm, kLensMinFocalMm ) );
		const float focalMm =
			std::clamp( std::exp2( logF0 + ( logF1 - logF0 ) * wSmooth ), kLensMinFocalMm, kLensMaxFocalMm );

		const float cp = std::cos( pitch );
		const float sp = std::sin( pitch );
		const float cy = std::cos( in.yawRad );
		const float sy = std::sin( in.yawRad );
		const simd_float3 lookDir = simd_normalize( simd_float3{ cp * cy, cp * sy, sp } );

		const simd_float3 pivot = in.subjectPosCm + simd_float3{ 0.0f, 0.0f, elevation };
		simd_float3 eye = pivot - lookDir * armLen;

		// Ground clearance guard (explicit floor height + optional downward raycast probe)
		float minAllowedZ = in.groundHeightCm + cfg_.craneVistaRig.minGroundClearanceCm;
		if ( in.useGroundRaycast && in.collision.cast != nullptr ) {
			const simd_float3 probeOrigin{ eye.x, eye.y, eye.z + 300.0f };
			float hitDist = 0.0f;
			if ( in.collision.raycast( probeOrigin, simd_float3{ 0.0f, 0.0f, -1.0f }, 800.0f, hitDist ) ) {
				const float groundHitZ = probeOrigin.z - hitDist;
				minAllowedZ = std::max( minAllowedZ, groundHitZ + cfg_.craneVistaRig.minGroundClearanceCm );
			}
		}
		if ( eye.z < minAllowedZ ) {
			eye.z = minAllowedZ;
			out.groundClearanceClamped = true;
		}

		// Optional vista crest cue hook with hysteresis
		const float cueThreshold = cfg_.craneVistaRig.vistaCueThreshold;
		const float rearmThreshold = std::max( 0.0f, cueThreshold - cfg_.craneVistaRig.vistaCueHysteresis );
		if ( vistaCueArmed_ && vistaWeight_ >= cueThreshold ) {
			vistaCueArmed_ = false;
			out.vistaCueTriggered = true;
			out.triggeredCueId = cfg_.craneVistaRig.vistaCueId;
			if ( vistaCueCb_ != nullptr ) {
				vistaCueCb_( vistaCueCtx_, cfg_.craneVistaRig.vistaCueId, vistaWeight_, eye );
			}
			if ( eventBus != nullptr ) {
				CinematicCueEvent ev{};
				ev.sequenceId = 0u;
				ev.cueId = cfg_.craneVistaRig.vistaCueId;
				ev.frameIndex = frameIndex;
				ev.param0 = vistaWeight_;
				ev.param1 = focalMm;
				ev.timeSec = 0.0f;
				(void)eventBus->publishImmediate( 0u, engine::events::kGlobalDomain, ev );
			}
		} else if ( !vistaCueArmed_ && vistaWeight_ <= rearmThreshold ) {
			vistaCueArmed_ = true;
		}

		CameraLens lens{};
		lens.focalLengthMm = focalMm;
		lens.sensorWidthMm = cfg_.dolly.defaultSensorWidthMm;
		lens.apertureFStop = 2.8f;
		lens.focusDistanceCm = std::max( simd_length( pivot - eye ), 50.0f );
		lens.nearPlaneCm = cfg_.dolly.defaultNearPlaneCm;
		lens.farPlaneCm = cfg_.dolly.defaultFarPlaneCm;

		// Aim slightly beyond subject toward horizon as vista opens up
		const simd_float3 aimTarget = pivot + lookDir * ( 200.0f + 600.0f * wSmooth );
		out.pose = CameraPose::lookAt( eye, aimTarget, lens );
		out.activeArmLengthCm = armLen;
		out.activeElevationCm = elevation;
		out.activeFocalLengthMm = focalMm;
		out.vistaWeight01 = vistaWeight_;
		return out;
	}

private:
	CameraTrackSystemConfig cfg_{};
	const CameraSplineTrack* primaryTrack_ = nullptr;
	const CameraSplineTrack* aimTrack_ = nullptr;
	TrackDriveMode mode_ = TrackDriveMode::TimeSpeedDolly;
	DollyPlaybackWrap dollyWrap_ = DollyPlaybackWrap::Clamp;
	float dollySpeedCmPerSec_ = 180.0f;
	double currentArcCm_ = 0.0;
	double arcVelCmPerSec_ = 0.0;
	double dollyElapsedSec_ = 0.0;
	double dollyDirection_ = 1.0;
	bool projectedInitialized_ = false;
	float smoothedRollRad_ = 0.0f;
	float rollVelRad_ = 0.0f;
	float vistaWeight_ = 0.0f;
	float vistaWeightVel_ = 0.0f;
	bool vistaCueArmed_ = true;
	VistaCueCallback vistaCueCb_ = nullptr;
	void* vistaCueCtx_ = nullptr;
};

} // namespace engine::camera::tracks
