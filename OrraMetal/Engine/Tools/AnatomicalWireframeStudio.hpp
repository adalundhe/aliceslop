#pragma once

#include "Engine/Animation/AnimationRuntime.hpp"
#include "Engine/Core/Config.hpp"
#include "Engine/Core/Effect.hpp"
#include "Engine/Tools/AnatomicalWireframeStudio.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <memory>
#include <mutex>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#ifdef __OBJC__
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#endif

namespace engine::tools::modeling {

using engine::animation::PoseBuffer;
using engine::animation::Quat;
using engine::animation::SkeletonData;
using engine::core::V2;
using engine::core::V3;

inline constexpr float kStudioPi = 3.14159265358979323846f;
inline constexpr float kStudioDegToRad = kStudioPi / 180.0f;

// ============================================================================
// AnatomicalWireframeStudioConfig — Strict Mirrored Engine Configuration
// ============================================================================
// All capacities default cleanly from JSON and allow upward overrides;
// `maxPrimitiveCapacity == 0` and `maxMotionArcSamples == 0` denote unbounded
// dynamic growth (zero arbitrary engine hard caps).

struct AnatomicalWireframeStudioConfig {
	uint32_t defaultPrimitiveCapacity = 16384u;
	uint32_t maxPrimitiveCapacity = 0u; // 0 = unbounded dynamic growth
	uint32_t defaultRenderWidth = 1920u;
	uint32_t defaultRenderHeight = 1080u;
	uint32_t maxPanels = 6u;
	float defaultOrthoHalfHeightCm = 115.0f;
	float defaultCameraDistanceCm = 320.0f;
	float defaultFovDeg = 40.0f;
	float cameraNearCm = 1.0f;
	float cameraFarCm = 5000.0f;
	float threeQuarterAzimuthDeg = 38.0f;
	float threeQuarterElevationDeg = 12.0f;
	float floorZCm = 0.0f;
	float gridExtentCm = 180.0f;
	float gridStepCm = 20.0f;
	float boneLineRadiusCm = 0.55f;
	float jointSphereRadiusCm = 1.45f;
	float axisGizmoLengthCm = 8.5f;
	float muscleFiberRadiusCm = 0.65f;
	float tendonSegmentRadiusCm = 0.48f;
	float motionArcRadiusCm = 0.45f;
	float spacingTickLengthCm = 2.2f;
	float grfArrowScaleCmPerN = 0.035f;
	float contactDiscRadiusCm = 5.5f;
	uint32_t capsuleRingSegments = 12u;
	uint32_t capsuleStations = 3u;
	float aaFeatherPx = 1.25f;
	bool defaultSilhouetteOnly = false;
	uint32_t defaultLayerMask = kLayerMaskAllWireframe;
	uint32_t maxMotionArcSamples = 256u; // 0 = unbounded

	uint32_t paletteCenterRgba = packWireRgba8( 255u, 198u, 88u, 255u );
	uint32_t paletteLeftRgba = packWireRgba8( 52u, 238u, 210u, 255u );
	uint32_t paletteRightRgba = packWireRgba8( 252u, 112u, 58u, 255u );
	uint32_t paletteTendonRgba = packWireRgba8( 238u, 246u, 255u, 255u );
	uint32_t paletteSilhouetteFgRgba = packWireRgba8( 242u, 246u, 250u, 255u );
	uint32_t paletteSilhouetteBgRgba = packWireRgba8( 10u, 16u, 24u, 255u );
	uint32_t paletteStudioBgRgba = packWireRgba8( 12u, 20u, 28u, 255u );

	[[nodiscard]] static engine::core::ConfigResult<AnatomicalWireframeStudioConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		AnatomicalWireframeStudioConfig c{};
		c.defaultPrimitiveCapacity = r.requireUintAtLeast( "default_primitive_capacity", 64u );
		c.maxPrimitiveCapacity = r.requireUintAtLeast( "max_primitive_capacity", 0u );
		c.defaultRenderWidth = r.requireUint( "default_render_width", 64u, 16384u );
		c.defaultRenderHeight = r.requireUint( "default_render_height", 64u, 16384u );
		c.maxPanels = r.requireUintAtLeast( "max_panels", 1u );
		c.defaultOrthoHalfHeightCm = r.requireFloat( "default_ortho_half_height_cm", 1.0f, 100000.0f );
		c.defaultCameraDistanceCm = r.requireFloat( "default_camera_distance_cm", 5.0f, 1000000.0f );
		c.defaultFovDeg = r.requireFloat( "default_fov_deg", 5.0f, 165.0f );
		c.cameraNearCm = r.requireFloat( "camera_near_cm", 0.01f, 10000.0f );
		c.cameraFarCm = r.requireFloat( "camera_far_cm", 10.0f, 10000000.0f );
		c.threeQuarterAzimuthDeg = r.requireFloat( "three_quarter_azimuth_deg", -180.0f, 180.0f );
		c.threeQuarterElevationDeg = r.requireFloat( "three_quarter_elevation_deg", -85.0f, 85.0f );
		c.floorZCm = r.requireFloat( "floor_z_cm", -100000.0f, 100000.0f );
		c.gridExtentCm = r.requireFloat( "grid_extent_cm", 10.0f, 100000.0f );
		c.gridStepCm = r.requireFloat( "grid_step_cm", 1.0f, 10000.0f );
		c.boneLineRadiusCm = r.requireFloat( "bone_line_radius_cm", 0.05f, 50.0f );
		c.jointSphereRadiusCm = r.requireFloat( "joint_sphere_radius_cm", 0.1f, 50.0f );
		c.axisGizmoLengthCm = r.requireFloat( "axis_gizmo_length_cm", 0.5f, 200.0f );
		c.muscleFiberRadiusCm = r.requireFloat( "muscle_fiber_radius_cm", 0.05f, 50.0f );
		c.tendonSegmentRadiusCm = r.requireFloat( "tendon_segment_radius_cm", 0.05f, 50.0f );
		c.motionArcRadiusCm = r.requireFloat( "motion_arc_radius_cm", 0.05f, 50.0f );
		c.spacingTickLengthCm = r.requireFloat( "spacing_tick_length_cm", 0.1f, 100.0f );
		c.grfArrowScaleCmPerN = r.requireFloat( "grf_arrow_scale_cm_per_n", 0.0001f, 10.0f );
		c.contactDiscRadiusCm = r.requireFloat( "contact_disc_radius_cm", 0.2f, 200.0f );
		c.capsuleRingSegments = r.requireUint( "capsule_ring_segments", 6u, 128u );
		c.capsuleStations = r.requireUint( "capsule_stations", 1u, 32u );
		c.aaFeatherPx = r.requireFloat( "aa_feather_px", 0.25f, 8.0f );
		c.defaultSilhouetteOnly = r.requireBool( "default_silhouette_only" );
		c.defaultLayerMask = r.requireUint( "default_layer_mask", 0u, 63u );
		c.maxMotionArcSamples = r.requireUintAtLeast( "max_motion_arc_samples", 0u );

		auto readRgba = [&]( std::string_view key ) -> uint32_t {
			const auto v = r.requireIntVector( key, 4u, 4u, 0, 255 );
			if ( v.size() != 4u ) {
				return packWireRgba8( 255u, 255u, 255u, 255u );
			}
			return packWireRgba8( static_cast<uint8_t>( v[0] ), static_cast<uint8_t>( v[1] ),
								  static_cast<uint8_t>( v[2] ), static_cast<uint8_t>( v[3] ) );
		};

		c.paletteCenterRgba = readRgba( "palette_center_rgba" );
		c.paletteLeftRgba = readRgba( "palette_left_rgba" );
		c.paletteRightRgba = readRgba( "palette_right_rgba" );
		c.paletteTendonRgba = readRgba( "palette_tendon_rgba" );
		c.paletteSilhouetteFgRgba = readRgba( "palette_silhouette_fg_rgba" );
		c.paletteSilhouetteBgRgba = readRgba( "palette_silhouette_bg_rgba" );
		c.paletteStudioBgRgba = readRgba( "palette_studio_bg_rgba" );

		if ( r.ok() && c.cameraNearCm >= c.cameraFarCm ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "camera_near_cm",
					"camera_near_cm must be strictly less than camera_far_cm" );
		}
		if ( r.ok() && c.maxPrimitiveCapacity > 0u && c.defaultPrimitiveCapacity > c.maxPrimitiveCapacity ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "default_primitive_capacity",
					"default_primitive_capacity cannot exceed non-zero max_primitive_capacity" );
		}
		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<AnatomicalWireframeStudioConfig>( std::move( st ).error() );
		}
		return engine::core::configOk<AnatomicalWireframeStudioConfig>( c );
	}

	[[nodiscard]] static engine::core::ConfigResult<const AnatomicalWireframeStudioConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<AnatomicalWireframeStudioConfig>( "Tools/AnatomicalWireframeStudio" );
	}
};

// ============================================================================
// Camera Views, Tracking Modes, Contact-Sheet Layouts & Anatomical Descriptors
// ============================================================================

enum class StudioViewKind : uint8_t {
	OrthoSide = 0,		   // Default primary review view: true orthographic sagittal profile (+X right, +Z up)
	OrthoFront = 1,		   // True orthographic front (+X looking -X)
	ThreeQuarter = 2,	   // Synchronized 3/4 view (configurable azimuth/elevation)
	OrthoOppositeSide = 3, // Opposite orthographic sagittal profile (+Y looking -Y)
	OrthoRear = 4,		   // True orthographic rear (-X looking +X)
	OrthoTop = 5,		   // True orthographic top-down (+Z looking -Z)
	SilhouetteOnly = 6,	   // Pure line-free high-contrast solid silhouette clarity check
};

enum class CameraFollowMode : uint8_t {
	Tracking = 0,	// Follows subject pelvis X-Y so stride mechanics stay centered
	FixedWorld = 1, // Locked to world origin so true travel speed & foot slide are unmistakable
};

enum class ContactSheetLayout : uint8_t {
	Single = 0,
	Quad2x2 = 1, // 4-pane synchronized: OrthoSide, OrthoFront, ThreeQuarter, OrthoTop
	SixPane3x2 =
		2 // 6-pane synchronized: OrthoSide, OrthoFront, ThreeQuarter, OrthoRear, OrthoTop, SilhouetteOnly
};

enum class AnatomicalSide : uint8_t {
	Center = 0,
	Left = 1,
	Right = 2,
	Neutral = 3,
};

struct StudioCamera {
	StudioViewKind kind = StudioViewKind::OrthoSide;
	CameraFollowMode followMode = CameraFollowMode::Tracking;
	V3 eyeCm{};
	V3 targetCm{};
	V3 upDir{ 0.0f, 0.0f, 1.0f };
	bool isOrthographic = true;
	bool silhouetteOnly = false;
	float orthoHalfHeightCm = 115.0f;
	float fovDeg = 40.0f;
	float nearCm = 1.0f;
	float farCm = 5000.0f;
	simd_float4x4 viewMatrix = matrix_identity_float4x4;
	simd_float4x4 projMatrix = matrix_identity_float4x4;
};

struct StudioViewportPanel {
	StudioCamera camera{};
	uint32_t originX = 0u;
	uint32_t originY = 0u;
	uint32_t width = 0u;
	uint32_t height = 0u;
	std::string label{};
};

struct AnatomicalLandmarkSpec {
	std::vector<uint32_t> spineBones{};
	int32_t pelvisBone = 0;
	int32_t thoraxBone = -1;
	int32_t leftScapulaBone = -1;
	int32_t rightScapulaBone = -1;
	V3 pelvisRadiiCm{ 9.5f, 14.5f, 6.0f };
	V3 thoraxRadiiCm{ 11.5f, 15.5f, 16.5f };
	std::vector<AnatomicalSide> boneSides{};
	bool drawJointAxes = true;
};

struct MuscleFiberSample {
	uint32_t originBone = 0u;
	V3 originLocalCm{};
	int32_t viaBone = -1; // -1 = direct 2-point line of pull; >=0 = wrapped muscle path
	V3 viaLocalCm{};
	uint32_t insertionBone = 0u;
	V3 insertionLocalCm{};
	float tendonFractionOrigin = 0.18f;
	float tendonFractionInsertion = 0.22f;
	float activation = 0.0f; // [0..1] live neural/muscle activation
	float strain = 0.0f;	 // [-0.5..+0.5] relative fiber stretch
	float tensionN = 0.0f;	 // Live tendon tension in Newtons
	AnatomicalSide side = AnatomicalSide::Center;
};

struct VolumetricCapsuleSpec {
	uint32_t boneA = 0u;
	uint32_t boneB = 0u;
	V3 localOffsetACm{};
	V3 localOffsetBCm{};
	float radiusACm = 5.0f;
	float radiusBCm = 4.0f;
	AnatomicalSide side = AnatomicalSide::Center;
};

struct ContactSample {
	V3 worldPosCm{};
	V3 worldNormal{ 0.0f, 0.0f, 1.0f };
	V3 grfForceN{};
	float radiusCm = 5.5f;
	bool contactActive = true;
	AnatomicalSide side = AnatomicalSide::Center;
};

struct MotionArcTrack {
	std::string name{};
	uint32_t rgba8 = packWireRgba8( 82u, 232u, 255u, 255u );
	AnatomicalSide side = AnatomicalSide::Neutral;
	std::vector<V3> samplesCm{};
	uint32_t tickEveryNFrames = 1u;
};

// ============================================================================
// Pure Math Helpers (Camera Projection, Convex Support Hull, Color Mapping)
// ============================================================================

namespace detail {

inline simd_float4x4 studioLookAtRH( V3 eye, V3 target, V3 up ) noexcept {
	const V3 delta = target - eye;
	const float len = simd_length( delta );
	const V3 f = ( len > 1e-6f ) ? ( delta / len ) : V3{ 0.0f, 1.0f, 0.0f };
	V3 s = simd_cross( f, up );
	const float sLen = simd_length( s );
	s = ( sLen > 1e-6f ) ? ( s / sLen ) : V3{ 1.0f, 0.0f, 0.0f };
	const V3 u = simd_cross( s, f );

	simd_float4x4 m = matrix_identity_float4x4;
	m.columns[0] = simd_make_float4( s.x, u.x, -f.x, 0.0f );
	m.columns[1] = simd_make_float4( s.y, u.y, -f.y, 0.0f );
	m.columns[2] = simd_make_float4( s.z, u.z, -f.z, 0.0f );
	m.columns[3] = simd_make_float4( -simd_dot( s, eye ), -simd_dot( u, eye ), simd_dot( f, eye ), 1.0f );
	return m;
}

inline simd_float4x4 studioOrthoMetalRH( float halfW, float halfH, float zn, float zf ) noexcept {
	const float invW = 1.0f / std::max( halfW, 1e-3f );
	const float invH = 1.0f / std::max( halfH, 1e-3f );
	const float invSpan = 1.0f / std::max( zf - zn, 1e-3f );
	simd_float4x4 m{};
	m.columns[0] = simd_make_float4( invW, 0.0f, 0.0f, 0.0f );
	m.columns[1] = simd_make_float4( 0.0f, invH, 0.0f, 0.0f );
	m.columns[2] = simd_make_float4( 0.0f, 0.0f, -invSpan, 0.0f );
	m.columns[3] = simd_make_float4( 0.0f, 0.0f, -zn * invSpan, 1.0f );
	return m;
}

inline simd_float4x4 studioPerspMetalRH( float fovDeg, float aspect, float zn, float zf ) noexcept {
	const float rad = std::clamp( fovDeg, 2.0f, 175.0f ) * kStudioDegToRad;
	const float f = 1.0f / std::tan( 0.5f * rad );
	const float safeNear = std::max( zn, 1e-3f );
	const float span = std::max( zf - safeNear, 1e-3f );
	const float safeFar = safeNear + span;
	const float invSpan = -1.0f / span;
	simd_float4x4 m{};
	m.columns[0] = simd_make_float4( f / std::max( aspect, 1e-3f ), 0.0f, 0.0f, 0.0f );
	m.columns[1] = simd_make_float4( 0.0f, f, 0.0f, 0.0f );
	m.columns[2] = simd_make_float4( 0.0f, 0.0f, safeFar * invSpan, -1.0f );
	m.columns[3] = simd_make_float4( 0.0f, 0.0f, ( safeFar * safeNear ) * invSpan, 0.0f );
	return m;
}

inline float cross2D( V2 o, V2 a, V2 b ) noexcept {
	return ( a.x - o.x ) * ( b.y - o.y ) - ( a.y - o.y ) * ( b.x - o.x );
}

inline void buildOrthonormalBasis( V3 n, V3& outT, V3& outB ) noexcept {
	const float l = simd_length( n );
	const V3 unitN = ( l > 1e-6f ) ? ( n / l ) : V3{ 0.0f, 0.0f, 1.0f };
	const V3 ref = ( std::fabs( unitN.z ) < 0.9f ) ? V3{ 0.0f, 0.0f, 1.0f } : V3{ 1.0f, 0.0f, 0.0f };
	outT = simd_normalize( simd_cross( ref, unitN ) );
	outB = simd_cross( unitN, outT );
}

} // namespace detail

// Andrew's monotone chain 2D convex hull into caller-supplied scratch (0 allocs when capacity reserved).
inline void computeConvexSupportHull2D( std::span<const V2> points, std::vector<V2>& sortedScratch,
										std::vector<V2>& outHull ) {
	outHull.clear();
	if ( points.empty() ) {
		return;
	}
	sortedScratch.assign( points.begin(), points.end() );
	std::sort( sortedScratch.begin(), sortedScratch.end(),
			   []( V2 a, V2 b ) noexcept { return ( a.x < b.x ) || ( a.x == b.x && a.y < b.y ); } );
	// Deduplicate near-identical points.
	size_t uniqueCount = 0u;
	for ( size_t i = 0u; i < sortedScratch.size(); ++i ) {
		if ( uniqueCount == 0u || simd_length( sortedScratch[i] - sortedScratch[uniqueCount - 1u] ) > 1e-3f ) {
			sortedScratch[uniqueCount++] = sortedScratch[i];
		}
	}
	sortedScratch.resize( uniqueCount );

	if ( uniqueCount <= 2u ) {
		outHull.assign( sortedScratch.begin(), sortedScratch.end() );
		return;
	}

	outHull.resize( uniqueCount * 2u );
	size_t k = 0u;
	for ( size_t i = 0u; i < uniqueCount; ++i ) {
		while ( k >= 2u && detail::cross2D( outHull[k - 2u], outHull[k - 1u], sortedScratch[i] ) <= 0.0f ) {
			--k;
		}
		outHull[k++] = sortedScratch[i];
	}
	const size_t lowerCount = k + 1u;
	for ( size_t i = uniqueCount; i-- > 0u; ) {
		while ( k >= lowerCount &&
				detail::cross2D( outHull[k - 2u], outHull[k - 1u], sortedScratch[i] ) <= 0.0f ) {
			--k;
		}
		outHull[k++] = sortedScratch[i];
	}
	if ( k > 0u ) {
		--k;
	}
	outHull.resize( k );
}

inline bool isPointInConvexPolygon2D( V2 p, std::span<const V2> ccwHull, float marginCm = 0.0f ) noexcept {
	if ( ccwHull.empty() ) {
		return false;
	}
	if ( ccwHull.size() == 1u ) {
		return simd_length( p - ccwHull[0] ) <= std::max( marginCm, 1e-3f );
	}
	if ( ccwHull.size() == 2u ) {
		const V2 ab = ccwHull[1] - ccwHull[0];
		const float l2 = simd_length_squared( ab );
		const float t = ( l2 > 1e-6f ) ? std::clamp( simd_dot( p - ccwHull[0], ab ) / l2, 0.0f, 1.0f ) : 0.0f;
		return simd_length( p - ( ccwHull[0] + ab * t ) ) <= std::max( marginCm, 1e-3f );
	}
	for ( size_t i = 0u; i < ccwHull.size(); ++i ) {
		const V2 a = ccwHull[i];
		const V2 b = ccwHull[( i + 1u ) % ccwHull.size()];
		const float edgeLen = std::max( simd_length( b - a ), 1e-6f );
		const float signedDist = detail::cross2D( a, b, p ) / edgeLen;
		if ( signedDist < -marginCm ) {
			return false;
		}
	}
	return true;
}

// Color-map live muscle activation [0..1] + strain -> slate-indigo -> crimson -> hot gold.
inline uint32_t muscleActivationHeatmapRgba( float activation, float strain = 0.0f ) noexcept {
	const float a = std::clamp( activation + std::max( strain, 0.0f ) * 0.25f, 0.0f, 1.0f );
	if ( a < 0.5f ) {
		const float t = a * 2.0f;
		const uint8_t r = static_cast<uint8_t>( 76.0f + t * ( 244.0f - 76.0f ) );
		const uint8_t g = static_cast<uint8_t>( 98.0f + t * ( 58.0f - 98.0f ) );
		const uint8_t b = static_cast<uint8_t>( 168.0f + t * ( 66.0f - 168.0f ) );
		return packWireRgba8( r, g, b, 255u );
	}
	const float t = ( a - 0.5f ) * 2.0f;
	const uint8_t r = static_cast<uint8_t>( 244.0f + t * ( 255.0f - 244.0f ) );
	const uint8_t g = static_cast<uint8_t>( 58.0f + t * ( 232.0f - 58.0f ) );
	const uint8_t b = static_cast<uint8_t>( 66.0f + t * ( 92.0f - 66.0f ) );
	return packWireRgba8( r, g, b, 255u );
}

// ============================================================================
// AnatomicalWireframeStudio: CPU Primitive Compiler & Synchronized View Planner
// ============================================================================

class AnatomicalWireframeStudio {
	AnatomicalWireframeStudioConfig cfg_{};
	std::vector<WireframePrimitiveGpu> volumetricPrims_{};
	std::vector<WireframePrimitiveGpu> overlayPrims_{};
	std::vector<WireframePrimitiveGpu> packedPrims_{};
	std::vector<V2> hullInputScratch_{};
	std::vector<V2> hullSortedScratch_{};
	std::vector<V2> hullOutScratch_{};
	uint32_t activeLayerMask_ = kLayerMaskAllWireframe;
	bool silhouetteOnly_ = false;
	uint32_t droppedPrimitives_ = 0u;

	[[nodiscard]] bool canAppend( size_t currentTotal ) const noexcept {
		return cfg_.maxPrimitiveCapacity == 0u || currentTotal < cfg_.maxPrimitiveCapacity;
	}

	void pushVolumetric( const WireframePrimitiveGpu& prim ) {
		const size_t total = volumetricPrims_.size() + overlayPrims_.size();
		if ( !canAppend( total ) ) {
			++droppedPrimitives_;
			return;
		}
		volumetricPrims_.push_back( prim );
	}

	void pushOverlay( const WireframePrimitiveGpu& prim ) {
		const size_t total = volumetricPrims_.size() + overlayPrims_.size();
		if ( !canAppend( total ) ) {
			++droppedPrimitives_;
			return;
		}
		overlayPrims_.push_back( prim );
	}

	void emitRingSegments( V3 center, V3 axisU, V3 axisV, uint32_t segments, float lineRadiusCm, uint32_t rgba8,
						   uint8_t layerIdx, uint8_t sideTag, bool depthBiasFront ) {
		const uint32_t segs = std::max<uint32_t>( 6u, segments );
		const float step = ( 2.0f * kStudioPi ) / static_cast<float>( segs );
		V3 prev = center + axisU;
		for ( uint32_t i = 1u; i <= segs; ++i ) {
			const float ang = static_cast<float>( i ) * step;
			const V3 cur = center + axisU * std::cos( ang ) + axisV * std::sin( ang );
			WireframePrimitiveGpu p{};
			p.ax = prev.x;
			p.ay = prev.y;
			p.az = prev.z;
			p.bx = cur.x;
			p.by = cur.y;
			p.bz = cur.z;
			p.rgba8 = rgba8;
			p.radiusScaled = packWireRadiusCm( lineRadiusCm );
			p.kind = kPrimLineSegment;
			p.layerAndFlags = packWireLayerFlags( layerIdx, sideTag, false, false, depthBiasFront );
			pushOverlay( p );
			prev = cur;
		}
	}

	void emitArrow( V3 a, V3 b, float radiusCm, uint32_t rgba8, uint8_t layerIdx, uint8_t sideTag ) {
		WireframePrimitiveGpu shaft{};
		shaft.ax = a.x;
		shaft.ay = a.y;
		shaft.az = a.z;
		shaft.bx = b.x;
		shaft.by = b.y;
		shaft.bz = b.z;
		shaft.rgba8 = rgba8;
		shaft.radiusScaled = packWireRadiusCm( radiusCm );
		shaft.kind = kPrimLineSegment;
		shaft.layerAndFlags = packWireLayerFlags( layerIdx, sideTag, false, false, true );
		pushOverlay( shaft );

		const V3 delta = b - a;
		const float len = simd_length( delta );
		if ( len <= 1e-3f ) {
			return;
		}
		const V3 dir = delta / len;
		V3 t{}, u{};
		detail::buildOrthonormalBasis( dir, t, u );
		const float headLen = std::clamp( len * 0.22f, 1.5f, 8.0f );
		const float headW = headLen * 0.45f;
		const V3 base = b - dir * headLen;
		const std::array<V3, 2> tips = { base + t * headW, base - t * headW };
		for ( const V3& tip : tips ) {
			WireframePrimitiveGpu barb = shaft;
			barb.ax = b.x;
			barb.ay = b.y;
			barb.az = b.z;
			barb.bx = tip.x;
			barb.by = tip.y;
			barb.bz = tip.z;
			pushOverlay( barb );
		}
	}

public:
	AnatomicalWireframeStudio() = default;

	explicit AnatomicalWireframeStudio( const AnatomicalWireframeStudioConfig& cfg ) noexcept
		: cfg_( cfg ), activeLayerMask_( cfg.defaultLayerMask ), silhouetteOnly_( cfg.defaultSilhouetteOnly ) {}

	void reserveFromConfig() {
		const size_t cap = std::max<size_t>( 64u, cfg_.defaultPrimitiveCapacity );
		volumetricPrims_.reserve( cap / 4u + 64u );
		overlayPrims_.reserve( cap );
		packedPrims_.reserve( cap );
		hullInputScratch_.reserve( 32u );
		hullSortedScratch_.reserve( 32u );
		hullOutScratch_.reserve( 64u );
	}

	[[nodiscard]] const AnatomicalWireframeStudioConfig& config() const noexcept { return cfg_; }
	[[nodiscard]] uint32_t activeLayerMask() const noexcept { return activeLayerMask_; }
	[[nodiscard]] bool isSilhouetteOnly() const noexcept { return silhouetteOnly_; }
	[[nodiscard]] uint32_t droppedPrimitives() const noexcept { return droppedPrimitives_; }

	void setLayerMask( uint32_t mask ) noexcept { activeLayerMask_ = mask & 0x3Fu; }
	void setLayerEnabled( uint32_t layerBit, bool enabled ) noexcept {
		if ( enabled ) {
			activeLayerMask_ |= ( layerBit & 0x3Fu );
		} else {
			activeLayerMask_ &= ~( layerBit & 0x3Fu );
		}
	}
	void setSilhouetteOnly( bool enabled ) noexcept { silhouetteOnly_ = enabled; }

	[[nodiscard]] uint32_t sideColorRgba( AnatomicalSide side ) const noexcept {
		switch ( side ) {
			case AnatomicalSide::Center:
				return cfg_.paletteCenterRgba;
			case AnatomicalSide::Left:
				return cfg_.paletteLeftRgba;
			case AnatomicalSide::Right:
				return cfg_.paletteRightRgba;
			case AnatomicalSide::Neutral:
				return packWireRgba8( 212u, 224u, 236u, 255u );
		}
		return cfg_.paletteCenterRgba;
	}

	static constexpr uint8_t sideToTag( AnatomicalSide side ) noexcept {
		switch ( side ) {
			case AnatomicalSide::Center:
				return kSideTagCenter;
			case AnatomicalSide::Left:
				return kSideTagLeft;
			case AnatomicalSide::Right:
				return kSideTagRight;
			case AnatomicalSide::Neutral:
				return kSideTagNeutral;
		}
		return kSideTagCenter;
	}

	// Zero-allocation frame reset (retains vector capacities).
	void beginFrame() noexcept {
		volumetricPrims_.clear();
		overlayPrims_.clear();
		packedPrims_.clear();
		droppedPrimitives_ = 0u;
	}

	// Build exact orthographic/perspective camera for any studio blocking angle.
	[[nodiscard]] StudioCamera makeCamera( StudioViewKind kind, V3 subjectCenterCm, float aspect,
										   CameraFollowMode followMode = CameraFollowMode::Tracking,
										   V3 fixedOriginCm = { 0.0f, 0.0f, 90.0f },
										   float zoomScale = 1.0f ) const noexcept {
		StudioCamera cam{};
		cam.kind = kind;
		cam.followMode = followMode;
		const V3 anchor = ( followMode == CameraFollowMode::FixedWorld )
							  ? V3{ fixedOriginCm.x, fixedOriginCm.y, subjectCenterCm.z }
							  : subjectCenterCm;
		cam.targetCm = anchor;
		cam.orthoHalfHeightCm = cfg_.defaultOrthoHalfHeightCm / std::clamp( zoomScale, 0.1f, 20.0f );
		cam.fovDeg = cfg_.defaultFovDeg;
		cam.nearCm = cfg_.cameraNearCm;
		cam.farCm = cfg_.cameraFarCm;
		cam.silhouetteOnly = ( kind == StudioViewKind::SilhouetteOnly );

		const float d = cfg_.defaultCameraDistanceCm;
		switch ( kind ) {
			case StudioViewKind::OrthoSide:
			case StudioViewKind::SilhouetteOnly:
				// Unobstructed true orthographic profile facing right (+X right, +Z up).
				cam.eyeCm = anchor + V3{ 0.0f, -d, 0.0f };
				cam.upDir = V3{ 0.0f, 0.0f, 1.0f };
				cam.isOrthographic = true;
				break;
			case StudioViewKind::OrthoOppositeSide:
				cam.eyeCm = anchor + V3{ 0.0f, d, 0.0f };
				cam.upDir = V3{ 0.0f, 0.0f, 1.0f };
				cam.isOrthographic = true;
				break;
			case StudioViewKind::OrthoFront:
				cam.eyeCm = anchor + V3{ d, 0.0f, 0.0f };
				cam.upDir = V3{ 0.0f, 0.0f, 1.0f };
				cam.isOrthographic = true;
				break;
			case StudioViewKind::OrthoRear:
				cam.eyeCm = anchor + V3{ -d, 0.0f, 0.0f };
				cam.upDir = V3{ 0.0f, 0.0f, 1.0f };
				cam.isOrthographic = true;
				break;
			case StudioViewKind::OrthoTop:
				cam.eyeCm = anchor + V3{ 0.0f, 0.0f, d };
				cam.upDir = V3{ 1.0f, 0.0f, 0.0f };
				cam.isOrthographic = true;
				break;
			case StudioViewKind::ThreeQuarter: {
				const float az = -cfg_.threeQuarterAzimuthDeg * kStudioDegToRad;
				const float el = cfg_.threeQuarterElevationDeg * kStudioDegToRad;
				cam.eyeCm = anchor + V3{ d * std::cos( el ) * std::cos( az ),
										 d * std::cos( el ) * std::sin( az ), d * std::sin( el ) };
				cam.upDir = V3{ 0.0f, 0.0f, 1.0f };
				cam.isOrthographic = true;
				break;
			}
		}

		cam.viewMatrix = detail::studioLookAtRH( cam.eyeCm, cam.targetCm, cam.upDir );
		cam.projMatrix = cam.isOrthographic
							 ? detail::studioOrthoMetalRH( cam.orthoHalfHeightCm * aspect,
														   cam.orthoHalfHeightCm, cam.nearCm, cam.farCm )
							 : detail::studioPerspMetalRH( cam.fovDeg, aspect, cam.nearCm, cam.farCm );
		return cam;
	}

	// Build synchronized 1-, 4-, or 6-pane contact sheet viewports sharing the exact same pose sample.
	[[nodiscard]] std::vector<StudioViewportPanel>
	makeContactSheetPanels( ContactSheetLayout layout, uint32_t totalWidth, uint32_t totalHeight,
							V3 subjectCenterCm, CameraFollowMode followMode = CameraFollowMode::Tracking,
							V3 fixedOriginCm = { 0.0f, 0.0f, 90.0f },
							StudioViewKind singleView = StudioViewKind::OrthoSide ) const {
		std::vector<StudioViewportPanel> panels;
		if ( layout == ContactSheetLayout::Single ) {
			const float aspect = static_cast<float>( totalWidth ) / std::max( 1.0f, float( totalHeight ) );
			panels.push_back( StudioViewportPanel{
				makeCamera( singleView, subjectCenterCm, aspect, followMode, fixedOriginCm ),
				0u,
				0u,
				totalWidth,
				totalHeight,
				"Primary",
			} );
			return panels;
		}

		const uint32_t cols = ( layout == ContactSheetLayout::Quad2x2 ) ? 2u : 3u;
		const uint32_t rows = 2u;
		const uint32_t panelCount = std::min( cols * rows, std::max( 1u, cfg_.maxPanels ) );
		const uint32_t cellW = std::max( 1u, totalWidth / cols );
		const uint32_t cellH = std::max( 1u, totalHeight / rows );
		const float aspect = static_cast<float>( cellW ) / static_cast<float>( cellH );

		struct PanelDef {
			StudioViewKind kind;
			const char* label;
		};
		const std::array<PanelDef, 4> quadDefs = { {
			{ StudioViewKind::OrthoSide, "Ortho Side" },
			{ StudioViewKind::OrthoFront, "Ortho Front" },
			{ StudioViewKind::ThreeQuarter, "Three-Quarter" },
			{ StudioViewKind::OrthoTop, "Ortho Top" },
		} };
		const std::array<PanelDef, 6> sixDefs = { {
			{ StudioViewKind::OrthoSide, "Ortho Side" },
			{ StudioViewKind::OrthoFront, "Ortho Front" },
			{ StudioViewKind::ThreeQuarter, "Three-Quarter" },
			{ StudioViewKind::OrthoRear, "Ortho Rear" },
			{ StudioViewKind::OrthoTop, "Ortho Top" },
			{ StudioViewKind::SilhouetteOnly, "Silhouette" },
		} };

		panels.reserve( panelCount );
		for ( uint32_t i = 0u; i < panelCount; ++i ) {
			const uint32_t c = i % cols;
			const uint32_t r = i / cols;
			const PanelDef def = ( layout == ContactSheetLayout::Quad2x2 ) ? quadDefs[i] : sixDefs[i];
			panels.push_back( StudioViewportPanel{
				makeCamera( def.kind, subjectCenterCm, aspect, followMode, fixedOriginCm ),
				c * cellW,
				r * cellH,
				cellW,
				cellH,
				def.label,
			} );
		}
		return panels;
	}

	// Emit common ground plane baseline & cm scale grid (suppressed automatically in SilhouetteOnly mode).
	void emitGroundGrid( V3 anchorXYCm = {} ) {
		const float ext = cfg_.gridExtentCm;
		const float step = std::max( cfg_.gridStepCm, 2.0f );
		const float z0 = cfg_.floorZCm;
		const float snapX = std::floor( anchorXYCm.x / step ) * step;
		const float snapY = std::floor( anchorXYCm.y / step ) * step;
		const uint32_t minorCol = packWireRgba8( 48u, 66u, 82u, 175u );
		const uint32_t baselineCol = packWireRgba8( 116u, 154u, 168u, 235u );

		for ( float off = -ext; off <= ext + 0.01f; off += step ) {
			const bool isMajor = std::fabs( off ) < 0.01f;
			const uint32_t col = isMajor ? baselineCol : minorCol;
			const float rad = isMajor ? 0.35f : 0.2f;

			WireframePrimitiveGpu gx{};
			gx.ax = snapX - ext;
			gx.ay = snapY + off;
			gx.az = z0;
			gx.bx = snapX + ext;
			gx.by = snapY + off;
			gx.bz = z0;
			gx.rgba8 = col;
			gx.radiusScaled = packWireRadiusCm( rad );
			gx.kind = kPrimGroundGridLine;
			gx.layerAndFlags =
				packWireLayerFlags( kLayerIdxSkeletalLandmarks, kSideTagNeutral, false, false, false );
			pushOverlay( gx );

			WireframePrimitiveGpu gy = gx;
			gy.ax = snapX + off;
			gy.ay = snapY - ext;
			gy.bx = snapX + off;
			gy.by = snapY + ext;
			pushOverlay( gy );
		}
	}

	// Layer 3: Volumetric Anatomical Cage (proportionate body mass under costume + silhouette contributor).
	void emitVolumetricCage( const PoseBuffer& pose, std::span<const VolumetricCapsuleSpec> capsules ) {
		const uint32_t n = pose.boneCount;
		const uint32_t ringSegs = std::max<uint32_t>( 6u, cfg_.capsuleRingSegments );
		const uint32_t stations = std::max<uint32_t>( 1u, cfg_.capsuleStations );

		for ( const auto& cap : capsules ) {
			if ( cap.boneA >= n || cap.boneB >= n ) {
				continue;
			}
			const V3 pA = pose.modelPos( cap.boneA ) +
						  engine::animation::quatRotate( pose.modelRot( cap.boneA ), cap.localOffsetACm );
			const V3 pB = pose.modelPos( cap.boneB ) +
						  engine::animation::quatRotate( pose.modelRot( cap.boneB ), cap.localOffsetBCm );
			const float avgR = 0.5f * ( cap.radiusACm + cap.radiusBCm );
			const uint32_t col = sideColorRgba( cap.side );
			const uint8_t sideTag = sideToTag( cap.side );

			// Core volumetric capsule (contributes both depth-buffered volume and solid silhouette!).
			WireframePrimitiveGpu solid{};
			solid.ax = pA.x;
			solid.ay = pA.y;
			solid.az = pA.z;
			solid.bx = pB.x;
			solid.by = pB.y;
			solid.bz = pB.z;
			solid.rgba8 = col;
			solid.radiusScaled = packWireRadiusCm( avgR );
			solid.kind = kPrimVolumetricCapsule;
			solid.layerAndFlags =
				packWireLayerFlags( kLayerIdxVolumetricAnatomicalCage, sideTag, true, false, false );
			pushVolumetric( solid );

			// Wireframe anatomical cross-section hoops revealing limb twist & volume cleanly.
			const V3 axis = pB - pA;
			const float len = simd_length( axis );
			if ( len > 1e-3f ) {
				V3 t{}, u{};
				detail::buildOrthonormalBasis( axis / len, t, u );
				for ( uint32_t s = 0u; s <= stations; ++s ) {
					const float frac = static_cast<float>( s ) / static_cast<float>( stations );
					const V3 c = pA + axis * frac;
					const float r = cap.radiusACm + ( cap.radiusBCm - cap.radiusACm ) * frac;
					emitRingSegments( c, t * r, u * r, ringSegs, cfg_.boneLineRadiusCm * 0.42f, col,
									  kLayerIdxVolumetricAnatomicalCage, sideTag, false );
				}
			}
		}
	}

	// Layer 1: Skeletal Landmarks (vertebrae, ribcage ellipses, pelvic ring, scapulae, joints & local axes).
	void emitSkeletalLandmarks( const SkeletonData& skel, const PoseBuffer& pose,
								const AnatomicalLandmarkSpec& spec ) {
		const uint32_t n = std::min( skel.boneCount(), pose.boneCount );

		// 1. Bone chains & joint centers + synovial local axes.
		for ( uint32_t b = 0u; b < n; ++b ) {
			const V3 pos = pose.modelPos( b );
			const Quat rot = pose.modelRot( b );
			const AnatomicalSide side =
				( b < spec.boneSides.size() ) ? spec.boneSides[b] : AnatomicalSide::Center;
			const uint32_t col = sideColorRgba( side );
			const uint8_t sTag = sideToTag( side );

			const int16_t pi = skel.parentIndex[b];
			if ( pi >= 0 && static_cast<uint32_t>( pi ) < n ) {
				const V3 parentPos = pose.modelPos( static_cast<uint32_t>( pi ) );
				WireframePrimitiveGpu bone{};
				bone.ax = parentPos.x;
				bone.ay = parentPos.y;
				bone.az = parentPos.z;
				bone.bx = pos.x;
				bone.by = pos.y;
				bone.bz = pos.z;
				bone.rgba8 = col;
				bone.radiusScaled = packWireRadiusCm( cfg_.boneLineRadiusCm );
				bone.kind = kPrimLineSegment;
				bone.layerAndFlags = packWireLayerFlags( kLayerIdxSkeletalLandmarks, sTag, false, false, true );
				pushOverlay( bone );
			}

			WireframePrimitiveGpu joint{};
			joint.ax = pos.x;
			joint.ay = pos.y;
			joint.az = pos.z;
			joint.bx = pos.x;
			joint.by = pos.y;
			joint.bz = pos.z;
			joint.rgba8 = col;
			joint.radiusScaled = packWireRadiusCm( cfg_.jointSphereRadiusCm );
			joint.kind = kPrimJointSphere;
			joint.layerAndFlags = packWireLayerFlags( kLayerIdxSkeletalLandmarks, sTag, false, false, true );
			pushOverlay( joint );

			if ( spec.drawJointAxes ) {
				const float axisLen = cfg_.axisGizmoLengthCm * 0.65f;
				const std::array<std::pair<V3, uint32_t>, 3> axes = { {
					{ V3{ axisLen, 0.0f, 0.0f }, packWireRgba8( 245u, 78u, 78u, 220u ) },
					{ V3{ 0.0f, axisLen, 0.0f }, packWireRgba8( 82u, 232u, 118u, 220u ) },
					{ V3{ 0.0f, 0.0f, axisLen }, packWireRgba8( 86u, 162u, 252u, 220u ) },
				} };
				for ( const auto& [localDir, axisCol] : axes ) {
					const V3 end = pos + engine::animation::quatRotate( rot, localDir );
					WireframePrimitiveGpu ax{};
					ax.ax = pos.x;
					ax.ay = pos.y;
					ax.az = pos.z;
					ax.bx = end.x;
					ax.by = end.y;
					ax.bz = end.z;
					ax.rgba8 = axisCol;
					ax.radiusScaled = packWireRadiusCm( cfg_.boneLineRadiusCm * 0.45f );
					ax.kind = kPrimLineSegment;
					ax.layerAndFlags =
						packWireLayerFlags( kLayerIdxSkeletalLandmarks, sTag, false, false, true );
					pushOverlay( ax );
				}
			}
		}

		// 2. Vertebral column landmarks (bright spinous-process cross ticks).
		const uint32_t spineCol = cfg_.paletteCenterRgba;
		for ( uint32_t vIdx : spec.spineBones ) {
			if ( vIdx >= n ) {
				continue;
			}
			const V3 vp = pose.modelPos( vIdx );
			const Quat vr = pose.modelRot( vIdx );
			const V3 lat = engine::animation::quatRotate( vr, V3{ 0.0f, 3.2f, 0.0f } );
			WireframePrimitiveGpu disc{};
			disc.ax = vp.x - lat.x;
			disc.ay = vp.y - lat.y;
			disc.az = vp.z - lat.z;
			disc.bx = vp.x + lat.x;
			disc.by = vp.y + lat.y;
			disc.bz = vp.z + lat.z;
			disc.rgba8 = spineCol;
			disc.radiusScaled = packWireRadiusCm( cfg_.boneLineRadiusCm * 0.8f );
			disc.kind = kPrimLineSegment;
			disc.layerAndFlags =
				packWireLayerFlags( kLayerIdxSkeletalLandmarks, kSideTagCenter, false, true, true );
			pushOverlay( disc );
		}

		// 3. Pelvic ring landmark ellipse.
		if ( spec.pelvisBone >= 0 && static_cast<uint32_t>( spec.pelvisBone ) < n ) {
			const uint32_t pb = static_cast<uint32_t>( spec.pelvisBone );
			const V3 pc = pose.modelPos( pb );
			const Quat pr = pose.modelRot( pb );
			const V3 rx = engine::animation::quatRotate( pr, V3{ spec.pelvisRadiiCm.x, 0.0f, 0.0f } );
			const V3 ry = engine::animation::quatRotate( pr, V3{ 0.0f, spec.pelvisRadiiCm.y, 0.0f } );
			emitRingSegments( pc, rx, ry, cfg_.capsuleRingSegments, cfg_.boneLineRadiusCm * 0.72f, spineCol,
							  kLayerIdxSkeletalLandmarks, kSideTagCenter, true );
		}

		// 4. Ribcage volumetric ellipses (3 stacked thoracic contour bands).
		if ( spec.thoraxBone >= 0 && static_cast<uint32_t>( spec.thoraxBone ) < n ) {
			const uint32_t tb = static_cast<uint32_t>( spec.thoraxBone );
			const V3 tc = pose.modelPos( tb );
			const Quat tr = pose.modelRot( tb );
			constexpr std::array<float, 3> kBandZ = { -0.55f, 0.0f, 0.55f };
			constexpr std::array<float, 3> kBandScale = { 0.86f, 1.0f, 0.82f };
			for ( size_t i = 0u; i < 3u; ++i ) {
				const V3 bandCenter = tc + engine::animation::quatRotate(
											   tr, V3{ 0.0f, 0.0f, spec.thoraxRadiiCm.z * kBandZ[i] } );
				const V3 rx =
					engine::animation::quatRotate( tr, V3{ spec.thoraxRadiiCm.x * kBandScale[i], 0.0f, 0.0f } );
				const V3 ry =
					engine::animation::quatRotate( tr, V3{ 0.0f, spec.thoraxRadiiCm.y * kBandScale[i], 0.0f } );
				emitRingSegments( bandCenter, rx, ry, cfg_.capsuleRingSegments, cfg_.boneLineRadiusCm * 0.65f,
								  spineCol, kLayerIdxSkeletalLandmarks, kSideTagCenter, true );
			}
		}

		// 5. Left & Right Scapulae triangular dorsal plates.
		auto emitScapula = [&]( int32_t boneIdx, AnatomicalSide side ) {
			if ( boneIdx < 0 || static_cast<uint32_t>( boneIdx ) >= n ) {
				return;
			}
			const uint32_t sb = static_cast<uint32_t>( boneIdx );
			const V3 p = pose.modelPos( sb );
			const Quat r = pose.modelRot( sb );
			const float ySign = ( side == AnatomicalSide::Left ) ? 1.0f : -1.0f;
			const V3 medSup = p + engine::animation::quatRotate( r, V3{ -5.0f, -2.5f * ySign, 3.5f } );
			const V3 acromion = p + engine::animation::quatRotate( r, V3{ -1.5f, 4.5f * ySign, 2.5f } );
			const V3 infAngle = p + engine::animation::quatRotate( r, V3{ -6.0f, -1.0f * ySign, -7.5f } );
			const uint32_t col = sideColorRgba( side );
			const uint8_t sTag = sideToTag( side );
			const std::array<std::pair<V3, V3>, 3> edges = {
				{ { medSup, acromion }, { acromion, infAngle }, { infAngle, medSup } } };
			for ( const auto& [ea, eb] : edges ) {
				WireframePrimitiveGpu e{};
				e.ax = ea.x;
				e.ay = ea.y;
				e.az = ea.z;
				e.bx = eb.x;
				e.by = eb.y;
				e.bz = eb.z;
				e.rgba8 = col;
				e.radiusScaled = packWireRadiusCm( cfg_.boneLineRadiusCm * 0.72f );
				e.kind = kPrimLineSegment;
				e.layerAndFlags = packWireLayerFlags( kLayerIdxSkeletalLandmarks, sTag, false, false, true );
				pushOverlay( e );
			}
		};
		emitScapula( spec.leftScapulaBone, AnatomicalSide::Left );
		emitScapula( spec.rightScapulaBone, AnatomicalSide::Right );
	}

	// Layer 2: Muscle & Tendon Fibers (activation/strain color-mapped belly + bright tendon tension segments).
	void emitMuscleAndTendonFibers( const PoseBuffer& pose, std::span<const MuscleFiberSample> muscles ) {
		const uint32_t n = pose.boneCount;
		for ( const auto& m : muscles ) {
			if ( m.originBone >= n || m.insertionBone >= n ) {
				continue;
			}
			const V3 p0 = pose.modelPos( m.originBone ) +
						  engine::animation::quatRotate( pose.modelRot( m.originBone ), m.originLocalCm );
			const V3 p2 = pose.modelPos( m.insertionBone ) +
						  engine::animation::quatRotate( pose.modelRot( m.insertionBone ), m.insertionLocalCm );
			const bool hasVia = ( m.viaBone >= 0 && static_cast<uint32_t>( m.viaBone ) < n );
			const V3 p1 = hasVia ? ( pose.modelPos( static_cast<uint32_t>( m.viaBone ) ) +
									 engine::animation::quatRotate(
										 pose.modelRot( static_cast<uint32_t>( m.viaBone ) ), m.viaLocalCm ) )
								 : ( 0.5f * ( p0 + p2 ) );

			const float fOrig = std::clamp( m.tendonFractionOrigin, 0.05f, 0.42f );
			const float fIns = std::clamp( m.tendonFractionInsertion, 0.05f, 0.42f );
			const uint8_t sTag = sideToTag( m.side );
			const uint32_t bellyCol = muscleActivationHeatmapRgba( m.activation, m.strain );
			const uint32_t tendonCol = cfg_.paletteTendonRgba;

			// Compute origin tendon end -> belly -> insertion tendon start along wrapped path.
			const V3 tOrigEnd = p0 + ( p1 - p0 ) * std::clamp( fOrig * 2.0f, 0.08f, 0.9f );
			const V3 tInsStart = p2 + ( p1 - p2 ) * std::clamp( fIns * 2.0f, 0.08f, 0.9f );

			auto addSeg = [&]( V3 a, V3 b, float radCm, uint32_t col ) {
				WireframePrimitiveGpu seg{};
				seg.ax = a.x;
				seg.ay = a.y;
				seg.az = a.z;
				seg.bx = b.x;
				seg.by = b.y;
				seg.bz = b.z;
				seg.rgba8 = col;
				seg.radiusScaled = packWireRadiusCm( radCm );
				seg.kind = kPrimLineSegment;
				seg.layerAndFlags =
					packWireLayerFlags( kLayerIdxMuscleAndTendonFibers, sTag, false, false, true );
				pushOverlay( seg );
			};

			const float bellyScale = 1.0f + std::clamp( m.activation, 0.0f, 1.0f ) * 0.45f;
			addSeg( p0, tOrigEnd, cfg_.tendonSegmentRadiusCm, tendonCol );
			if ( hasVia ) {
				addSeg( tOrigEnd, p1, cfg_.muscleFiberRadiusCm * bellyScale, bellyCol );
				addSeg( p1, tInsStart, cfg_.muscleFiberRadiusCm * bellyScale, bellyCol );
			} else {
				addSeg( tOrigEnd, tInsStart, cfg_.muscleFiberRadiusCm * bellyScale, bellyCol );
			}
			addSeg( tInsStart, p2, cfg_.tendonSegmentRadiusCm, tendonCol );
		}
	}

	// Layer 4: Contacts, GRF vectors, CoM plumb-line & 2D convex support-polygon projection.
	void emitContactsAndSupport( std::span<const ContactSample> contacts, V3 centerOfMassCm,
								 bool* outComInsideSupport = nullptr ) {
		const float z0 = cfg_.floorZCm;
		hullInputScratch_.clear();

		for ( const auto& c : contacts ) {
			if ( !c.contactActive ) {
				continue;
			}
			hullInputScratch_.push_back( V2{ c.worldPosCm.x, c.worldPosCm.y } );
			const uint8_t sTag = sideToTag( c.side );
			const uint32_t discCol = sideColorRgba( c.side );

			WireframePrimitiveGpu disc{};
			disc.ax = c.worldPosCm.x;
			disc.ay = c.worldPosCm.y;
			disc.az = c.worldPosCm.z;
			const float nLen = simd_length( c.worldNormal );
			const V3 unitN = ( nLen > 1e-5f ) ? ( c.worldNormal / nLen ) : V3{ 0.0f, 0.0f, 1.0f };
			disc.bx = unitN.x;
			disc.by = unitN.y;
			disc.bz = unitN.z;
			disc.rgba8 = discCol;
			disc.radiusScaled = packWireRadiusCm( c.radiusCm > 0.0f ? c.radiusCm : cfg_.contactDiscRadiusCm );
			disc.kind = kPrimContactDisc;
			disc.layerAndFlags = packWireLayerFlags( kLayerIdxContactsAndSupport, sTag, false, false, true );
			pushOverlay( disc );

			const float grfMag = simd_length( c.grfForceN );
			if ( grfMag > 1.0f ) {
				const V3 grfTip = c.worldPosCm + c.grfForceN * cfg_.grfArrowScaleCmPerN;
				emitArrow( c.worldPosCm, grfTip, cfg_.boneLineRadiusCm * 0.85f,
						   packWireRgba8( 255u, 224u, 72u, 255u ), kLayerIdxContactsAndSupport, sTag );
			}
		}

		computeConvexSupportHull2D( hullInputScratch_, hullSortedScratch_, hullOutScratch_ );
		const bool comInside = isPointInConvexPolygon2D( V2{ centerOfMassCm.x, centerOfMassCm.y },
														 hullOutScratch_, cfg_.contactDiscRadiusCm );
		if ( outComInsideSupport != nullptr ) {
			*outComInsideSupport = comInside;
		}

		// Convex support polygon edges projected onto floorZ.
		const uint32_t polyCol = packWireRgba8( 72u, 232u, 245u, 240u );
		if ( hullOutScratch_.size() >= 2u ) {
			const size_t edgeCount = ( hullOutScratch_.size() == 2u ) ? 1u : hullOutScratch_.size();
			for ( size_t i = 0u; i < edgeCount; ++i ) {
				const V2 a = hullOutScratch_[i];
				const V2 b = hullOutScratch_[( i + 1u ) % hullOutScratch_.size()];
				WireframePrimitiveGpu edge{};
				edge.ax = a.x;
				edge.ay = a.y;
				edge.az = z0 + 0.35f;
				edge.bx = b.x;
				edge.by = b.y;
				edge.bz = z0 + 0.35f;
				edge.rgba8 = polyCol;
				edge.radiusScaled = packWireRadiusCm( cfg_.boneLineRadiusCm * 0.85f );
				edge.kind = kPrimLineSegment;
				edge.layerAndFlags =
					packWireLayerFlags( kLayerIdxContactsAndSupport, kSideTagNeutral, false, false, true );
				pushOverlay( edge );
			}
		}

		// CoM sphere + vertical plumb-line to floorZ.
		const uint32_t comCol =
			comInside ? packWireRgba8( 68u, 240u, 132u, 255u ) : packWireRgba8( 255u, 62u, 62u, 255u );
		const V3 plumbFloor{ centerOfMassCm.x, centerOfMassCm.y, z0 + 0.35f };

		WireframePrimitiveGpu plumb{};
		plumb.ax = centerOfMassCm.x;
		plumb.ay = centerOfMassCm.y;
		plumb.az = centerOfMassCm.z;
		plumb.bx = plumbFloor.x;
		plumb.by = plumbFloor.y;
		plumb.bz = plumbFloor.z;
		plumb.rgba8 = comCol;
		plumb.radiusScaled = packWireRadiusCm( cfg_.boneLineRadiusCm * 0.78f );
		plumb.kind = kPrimLineSegment;
		plumb.layerAndFlags =
			packWireLayerFlags( kLayerIdxContactsAndSupport, kSideTagCenter, false, true, true );
		pushOverlay( plumb );

		WireframePrimitiveGpu comBall{};
		comBall.ax = centerOfMassCm.x;
		comBall.ay = centerOfMassCm.y;
		comBall.az = centerOfMassCm.z;
		comBall.bx = centerOfMassCm.x;
		comBall.by = centerOfMassCm.y;
		comBall.bz = centerOfMassCm.z;
		comBall.rgba8 = comCol;
		comBall.radiusScaled = packWireRadiusCm( cfg_.jointSphereRadiusCm * 1.9f );
		comBall.kind = kPrimJointSphere;
		comBall.layerAndFlags =
			packWireLayerFlags( kLayerIdxContactsAndSupport, kSideTagCenter, false, false, true );
		pushOverlay( comBall );

		WireframePrimitiveGpu floorDot = comBall;
		floorDot.ax = plumbFloor.x;
		floorDot.ay = plumbFloor.y;
		floorDot.az = plumbFloor.z;
		floorDot.bx = plumbFloor.x;
		floorDot.by = plumbFloor.y;
		floorDot.bz = plumbFloor.z;
		floorDot.radiusScaled = packWireRadiusCm( cfg_.jointSphereRadiusCm * 1.25f );
		pushOverlay( floorDot );
	}

	// Layer 5: 3D Motion Arcs & Per-Frame Spacing Tick Marks (exposes ease-in/ease-out & velocity pops!).
	void emitMotionArcsAndSpacing( std::span<const MotionArcTrack> tracks ) {
		const uint32_t maxSamples = cfg_.maxMotionArcSamples;
		for ( const auto& tr : tracks ) {
			if ( tr.samplesCm.size() < 2u ) {
				continue;
			}
			const size_t total = tr.samplesCm.size();
			const size_t start = ( maxSamples > 0u && total > maxSamples ) ? ( total - maxSamples ) : 0u;
			const uint8_t sTag = sideToTag( tr.side );
			const uint32_t tickStep = std::max<uint32_t>( 1u, tr.tickEveryNFrames );

			for ( size_t i = start + 1u; i < total; ++i ) {
				const V3 a = tr.samplesCm[i - 1u];
				const V3 b = tr.samplesCm[i];

				WireframePrimitiveGpu ribbon{};
				ribbon.ax = a.x;
				ribbon.ay = a.y;
				ribbon.az = a.z;
				ribbon.bx = b.x;
				ribbon.by = b.y;
				ribbon.bz = b.z;
				ribbon.rgba8 = tr.rgba8;
				ribbon.radiusScaled = packWireRadiusCm( cfg_.motionArcRadiusCm );
				ribbon.kind = kPrimMotionArcRibbon;
				ribbon.layerAndFlags =
					packWireLayerFlags( kLayerIdxMotionArcsAndSpacing, sTag, false, false, true );
				pushOverlay( ribbon );

				if ( ( i - start ) % tickStep == 0u ) {
					const V3 tangent = b - a;
					const float segLen = simd_length( tangent );
					V3 t{}, u{};
					detail::buildOrthonormalBasis(
						segLen > 1e-4f ? ( tangent / segLen ) : V3{ 1.0f, 0.0f, 0.0f }, t, u );
					const float halfTick = cfg_.spacingTickLengthCm * 0.5f;
					WireframePrimitiveGpu tick{};
					tick.ax = b.x - u.x * halfTick;
					tick.ay = b.y - u.y * halfTick;
					tick.az = b.z - u.z * halfTick;
					tick.bx = b.x + u.x * halfTick;
					tick.by = b.y + u.y * halfTick;
					tick.bz = b.z + u.z * halfTick;
					tick.rgba8 = packWireRgba8( 248u, 252u, 255u, 255u );
					tick.radiusScaled = packWireRadiusCm( cfg_.motionArcRadiusCm * 0.72f );
					tick.kind = kPrimMotionArcRibbon;
					tick.layerAndFlags =
						packWireLayerFlags( kLayerIdxMotionArcsAndSpacing, sTag, false, true, true );
					pushOverlay( tick );
				}
			}
		}
	}

	// Finalize contiguous [volumetric | overlay] GPU upload buffer (0 allocs when capacity already reserved).
	[[nodiscard]] std::span<const WireframePrimitiveGpu> finalizePrimitives() {
		packedPrims_.clear();
		const size_t total = volumetricPrims_.size() + overlayPrims_.size();
		if ( packedPrims_.capacity() < total ) {
			packedPrims_.reserve( total );
		}
		packedPrims_.insert( packedPrims_.end(), volumetricPrims_.begin(), volumetricPrims_.end() );
		packedPrims_.insert( packedPrims_.end(), overlayPrims_.begin(), overlayPrims_.end() );
		return packedPrims_;
	}

	[[nodiscard]] uint32_t volumetricPrimitiveCount() const noexcept {
		return static_cast<uint32_t>( volumetricPrims_.size() );
	}
	[[nodiscard]] uint32_t overlayPrimitiveCount() const noexcept {
		return static_cast<uint32_t>( overlayPrims_.size() );
	}
	[[nodiscard]] uint32_t totalPrimitiveCount() const noexcept {
		return static_cast<uint32_t>( volumetricPrims_.size() + overlayPrims_.size() );
	}
};

// ============================================================================
// MetalWireframeStudioRenderer (40-Core Apple Silicon Hardware SDF Rasterizer)
// ============================================================================

#ifdef __OBJC__
class MetalWireframeStudioRenderer {
	struct UploadBuffer {
		id<MTLBuffer> buffer = nil;
		uint32_t capacityPrims = 0u;
		uint32_t writeCursorPrims = 0u;
		std::atomic<uint32_t> inFlightUses{ 0u };
		std::atomic<bool> retired{ false };
	};

	struct UploadPool {
		std::mutex mutex{};
		std::vector<std::shared_ptr<UploadBuffer>> freeList{};
	};

	AnatomicalWireframeStudioConfig cfg_{};
	id<MTLDevice> device_ = nil;
	id<MTLRenderPipelineState> volumetricPipe_ = nil;
	id<MTLRenderPipelineState> overlayPipe_ = nil;
	id<MTLDepthStencilState> depthVolumetric_ = nil;
	id<MTLDepthStencilState> depthOverlay_ = nil;
	id<MTLDepthStencilState> depthSilhouette_ = nil;
	id<MTLBuffer> primBuffer_ = nil;
	id<MTLTexture> colorTex_ = nil;
	id<MTLTexture> depthTex_ = nil;
	std::shared_ptr<UploadPool> uploadPool_{};
	std::shared_ptr<UploadBuffer> activeUpload_{};
	std::shared_ptr<UploadBuffer> lastUploaded_{};
	NSUInteger lastUploadedByteOffset_ = 0u;
	uint32_t lastUploadedVolCount_ = 0u;
	uint32_t lastUploadedOvCount_ = 0u;
	uint32_t primCapacity_ = 0u;
	uint32_t renderWidth_ = 0u;
	uint32_t renderHeight_ = 0u;
	double lastGpuMs_ = 0.0;

	static void recycleRetiredBuffer( const std::shared_ptr<UploadPool>& pool,
									  const std::shared_ptr<UploadBuffer>& buf ) {
		if ( !pool || !buf ) {
			return;
		}
		std::lock_guard<std::mutex> lock( pool->mutex );
		if ( pool->freeList.size() < 4u ) {
			buf->writeCursorPrims = 0u;
			pool->freeList.push_back( buf );
		}
	}

	std::shared_ptr<UploadBuffer> allocateUploadBuffer( uint32_t capPrims, std::string* outErr ) {
		if ( uploadPool_ ) {
			std::lock_guard<std::mutex> lock( uploadPool_->mutex );
			for ( size_t i = 0u; i < uploadPool_->freeList.size(); ++i ) {
				auto& cand = uploadPool_->freeList[i];
				if ( cand && cand->buffer != nil && cand->capacityPrims >= capPrims &&
					 cand->inFlightUses.load( std::memory_order_acquire ) == 0u ) {
					auto chosen = std::move( cand );
					uploadPool_->freeList.erase( uploadPool_->freeList.begin() + static_cast<ptrdiff_t>( i ) );
					chosen->writeCursorPrims = 0u;
					chosen->retired.store( false, std::memory_order_relaxed );
					return chosen;
				}
			}
		}
		id<MTLBuffer> buf =
			[device_ newBufferWithLength:static_cast<NSUInteger>( capPrims ) * sizeof( WireframePrimitiveGpu )
								 options:MTLResourceStorageModeShared];
		if ( buf == nil ) {
			if ( outErr ) {
				*outErr = "Failed to allocate WireframePrimitiveGpu Metal buffer";
			}
			return nullptr;
		}
		auto ub = std::make_shared<UploadBuffer>();
		ub->buffer = buf;
		ub->capacityPrims = capPrims;
		ub->writeCursorPrims = 0u;
		return ub;
	}

	void retireActiveUpload() {
		if ( !activeUpload_ ) {
			return;
		}
		auto oldBuf = std::move( activeUpload_ );
		oldBuf->retired.store( true, std::memory_order_seq_cst );
		if ( oldBuf->inFlightUses.load( std::memory_order_seq_cst ) == 0u &&
			 oldBuf->retired.exchange( false, std::memory_order_seq_cst ) ) {
			recycleRetiredBuffer( uploadPool_, oldBuf );
		}
	}

	void trackCommandBufferUse( id<MTLCommandBuffer> cmd, const std::shared_ptr<UploadBuffer>& buf ) {
		if ( !buf ) {
			return;
		}
		buf->inFlightUses.fetch_add( 1u, std::memory_order_seq_cst );
		std::shared_ptr<UploadPool> poolRef = uploadPool_;
		std::shared_ptr<UploadBuffer> bufRef = buf;
		[cmd addCompletedHandler:^( id<MTLCommandBuffer> ) {
		  const uint32_t prev = bufRef->inFlightUses.fetch_sub( 1u, std::memory_order_seq_cst );
		  if ( prev == 1u && bufRef->retired.exchange( false, std::memory_order_seq_cst ) ) {
			  recycleRetiredBuffer( poolRef, bufRef );
		  }
		}];
	}

	bool ensureRenderTargets( uint32_t width, uint32_t height, std::string* outErr ) {
		if ( colorTex_ != nil && depthTex_ != nil && renderWidth_ == width && renderHeight_ == height ) {
			return true;
		}
		// Private storage enables hardware lossless TBDR framebuffer compression on Apple Silicon!
		MTLTextureDescriptor* cDesc =
			[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA8Unorm
															   width:width
															  height:height
														   mipmapped:NO];
		cDesc.storageMode = MTLStorageModePrivate;
		cDesc.usage = MTLTextureUsageRenderTarget | MTLTextureUsageShaderRead;
		colorTex_ = [device_ newTextureWithDescriptor:cDesc];
		if ( colorTex_ == nil ) {
			if ( outErr ) {
				*outErr = "Failed to allocate RGBA8 wireframe studio color texture";
			}
			return false;
		}

		// Memoryless Depth16Unorm lives 100% in on-chip TBDR tile SRAM (0 B VRAM & 0 DRAM traffic!).
		MTLTextureDescriptor* dDesc =
			[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatDepth16Unorm
															   width:width
															  height:height
														   mipmapped:NO];
		dDesc.storageMode = MTLStorageModeMemoryless;
		dDesc.usage = MTLTextureUsageRenderTarget;
		depthTex_ = [device_ newTextureWithDescriptor:dDesc];
		if ( depthTex_ == nil ) {
			if ( outErr ) {
				*outErr = "Failed to allocate memoryless Depth16Unorm wireframe studio depth texture";
			}
			return false;
		}
		renderWidth_ = width;
		renderHeight_ = height;
		return true;
	}

	bool ensurePrimitiveBuffer( uint32_t count, std::string* outErr ) {
		if ( cfg_.maxPrimitiveCapacity > 0u && count > cfg_.maxPrimitiveCapacity ) {
			if ( outErr ) {
				*outErr = "Wireframe primitive count exceeds configured maxPrimitiveCapacity";
			}
			return false;
		}
		const uint32_t needed = std::max<uint32_t>( count, 1u );
		if ( activeUpload_ && activeUpload_->buffer != nil && activeUpload_->capacityPrims >= needed ) {
			primBuffer_ = activeUpload_->buffer;
			primCapacity_ = activeUpload_->capacityPrims;
			return true;
		}
		uint32_t nextCap = std::max( cfg_.defaultPrimitiveCapacity, needed );
		if ( primCapacity_ > 0u ) {
			nextCap = std::max( nextCap, primCapacity_ * 2u );
		}
		if ( cfg_.maxPrimitiveCapacity > 0u ) {
			nextCap = std::min( nextCap, cfg_.maxPrimitiveCapacity );
		}
		if ( nextCap < needed ) {
			if ( outErr ) {
				*outErr = "Wireframe primitive buffer capacity below required count";
			}
			return false;
		}
		auto nextBuf = allocateUploadBuffer( nextCap, outErr );
		if ( !nextBuf ) {
			return false;
		}
		retireActiveUpload();
		activeUpload_ = std::move( nextBuf );
		primBuffer_ = activeUpload_->buffer;
		primCapacity_ = activeUpload_->capacityPrims;
		return true;
	}

	bool acquireUploadSlice( uint32_t totalPrims, std::shared_ptr<UploadBuffer>& outBuf, uint32_t& outStartPrim,
							 std::string* outErr ) {
		if ( !ensurePrimitiveBuffer( totalPrims, outErr ) ) {
			return false;
		}
		if ( activeUpload_->inFlightUses.load( std::memory_order_acquire ) == 0u ) {
			activeUpload_->writeCursorPrims = 0u;
		}
		const uint32_t alignedAdvance = ( totalPrims + 7u ) & ~7u;
		if ( totalPrims > activeUpload_->capacityPrims - activeUpload_->writeCursorPrims ) {
			const uint32_t nextCap = ( cfg_.maxPrimitiveCapacity > 0u )
										 ? std::min( std::max( activeUpload_->capacityPrims, totalPrims ),
													 cfg_.maxPrimitiveCapacity )
										 : std::max( activeUpload_->capacityPrims, totalPrims );
			if ( nextCap < totalPrims ) {
				if ( outErr ) {
					*outErr = "Wireframe primitive count exceeds configured maxPrimitiveCapacity";
				}
				return false;
			}
			auto nextBuf = allocateUploadBuffer( nextCap, outErr );
			if ( !nextBuf ) {
				return false;
			}
			retireActiveUpload();
			activeUpload_ = std::move( nextBuf );
			primBuffer_ = activeUpload_->buffer;
			primCapacity_ = activeUpload_->capacityPrims;
		}
		outStartPrim = activeUpload_->writeCursorPrims;
		const uint32_t adv = std::max( alignedAdvance, totalPrims );
		activeUpload_->writeCursorPrims = ( adv > activeUpload_->capacityPrims - outStartPrim )
											  ? activeUpload_->capacityPrims
											  : ( outStartPrim + adv );
		outBuf = activeUpload_;
		return true;
	}

public:
	MetalWireframeStudioRenderer() = default;

	bool initialize( id<MTLDevice> gpu, id<MTLLibrary> lib, const AnatomicalWireframeStudioConfig& cfg,
					 std::string* outErr = nullptr ) {
		device_ = gpu;
		cfg_ = cfg;
		if ( device_ == nil || lib == nil ) {
			if ( outErr ) {
				*outErr = "Null MTLDevice or MTLLibrary";
			}
			return false;
		}

		id<MTLFunction> vFn = [lib newFunctionWithName:@"wireframePrimitiveVertex"];
		id<MTLFunction> fVolFn = [lib newFunctionWithName:@"wireframeVolumetricFragment"];
		id<MTLFunction> fOvFn = [lib newFunctionWithName:@"wireframeOverlayFragment"];
		if ( vFn == nil || fVolFn == nil || fOvFn == nil ) {
			if ( outErr ) {
				*outErr = "Missing wireframe shader entry points in MTLLibrary";
			}
			return false;
		}

		MTLRenderPipelineDescriptor* pDesc = [MTLRenderPipelineDescriptor new];
		pDesc.vertexFunction = vFn;
		pDesc.fragmentFunction = fVolFn;
		pDesc.colorAttachments[0].pixelFormat = MTLPixelFormatRGBA8Unorm;
		pDesc.colorAttachments[0].blendingEnabled = YES;
		pDesc.colorAttachments[0].rgbBlendOperation = MTLBlendOperationAdd;
		pDesc.colorAttachments[0].alphaBlendOperation = MTLBlendOperationAdd;
		pDesc.colorAttachments[0].sourceRGBBlendFactor = MTLBlendFactorSourceAlpha;
		pDesc.colorAttachments[0].destinationRGBBlendFactor = MTLBlendFactorOneMinusSourceAlpha;
		pDesc.colorAttachments[0].sourceAlphaBlendFactor = MTLBlendFactorOne;
		pDesc.colorAttachments[0].destinationAlphaBlendFactor = MTLBlendFactorOneMinusSourceAlpha;
		pDesc.depthAttachmentPixelFormat = MTLPixelFormatDepth16Unorm;

		NSError* err = nil;
		volumetricPipe_ = [device_ newRenderPipelineStateWithDescriptor:pDesc error:&err];
		if ( volumetricPipe_ == nil ) {
			if ( outErr ) {
				*outErr = err ? err.localizedDescription.UTF8String : "volumetricPipe creation failed";
			}
			return false;
		}

		pDesc.fragmentFunction = fOvFn;
		overlayPipe_ = [device_ newRenderPipelineStateWithDescriptor:pDesc error:&err];
		if ( overlayPipe_ == nil ) {
			if ( outErr ) {
				*outErr = err ? err.localizedDescription.UTF8String : "overlayPipe creation failed";
			}
			return false;
		}

		MTLDepthStencilDescriptor* dsVol = [MTLDepthStencilDescriptor new];
		dsVol.depthCompareFunction = MTLCompareFunctionLessEqual;
		dsVol.depthWriteEnabled = YES;
		depthVolumetric_ = [device_ newDepthStencilStateWithDescriptor:dsVol];

		MTLDepthStencilDescriptor* dsOv = [MTLDepthStencilDescriptor new];
		dsOv.depthCompareFunction = MTLCompareFunctionLessEqual;
		dsOv.depthWriteEnabled = NO;
		depthOverlay_ = [device_ newDepthStencilStateWithDescriptor:dsOv];

		MTLDepthStencilDescriptor* dsSil = [MTLDepthStencilDescriptor new];
		dsSil.depthCompareFunction = MTLCompareFunctionAlways;
		dsSil.depthWriteEnabled = NO;
		depthSilhouette_ = [device_ newDepthStencilStateWithDescriptor:dsSil];

		uploadPool_ = std::make_shared<UploadPool>();
		activeUpload_.reset();
		lastUploaded_.reset();
		lastUploadedByteOffset_ = 0u;
		lastUploadedVolCount_ = 0u;
		lastUploadedOvCount_ = 0u;
		primBuffer_ = nil;
		primCapacity_ = 0u;

		const uint32_t initCap = ( cfg_.maxPrimitiveCapacity > 0u )
									 ? std::min( cfg_.defaultPrimitiveCapacity, cfg_.maxPrimitiveCapacity )
									 : cfg_.defaultPrimitiveCapacity;
		if ( !ensurePrimitiveBuffer( initCap, outErr ) ) {
			return false;
		}
		return ensureRenderTargets( cfg_.defaultRenderWidth, cfg_.defaultRenderHeight, outErr );
	}

	// Embed studio render pass directly into an existing frame MTLCommandBuffer (zero extra CB overhead!).
	bool encodeRenderPass( id<MTLCommandBuffer> cmd, AnatomicalWireframeStudio& studio,
						   std::span<const StudioViewportPanel> panels, uint32_t width = 0u,
						   uint32_t height = 0u, bool uploadPrimitives = true, std::string* outErr = nullptr ) {
		if ( cmd == nil || volumetricPipe_ == nil || overlayPipe_ == nil || panels.empty() ) {
			if ( outErr ) {
				*outErr = "Renderer uninitialized, null command buffer, or empty panel span";
			}
			return false;
		}
		const uint32_t targetW = ( width > 0u ) ? width : cfg_.defaultRenderWidth;
		const uint32_t targetH = ( height > 0u ) ? height : cfg_.defaultRenderHeight;
		if ( !ensureRenderTargets( targetW, targetH, outErr ) ) {
			return false;
		}

		const uint32_t reqVolCount = studio.volumetricPrimitiveCount();
		const uint32_t reqOvCount = studio.overlayPrimitiveCount();
		std::shared_ptr<UploadBuffer> drawUpload{};
		NSUInteger drawBaseByteOffset = 0u;
		uint32_t volCount = 0u;
		uint32_t ovCount = 0u;

		if ( uploadPrimitives ) {
			const auto prims = studio.finalizePrimitives();
			if ( prims.size() > std::numeric_limits<uint32_t>::max() ) {
				if ( outErr ) {
					*outErr = "Wireframe primitive count exceeds uint32_t range";
				}
				return false;
			}
			const uint32_t totalPrims = static_cast<uint32_t>( prims.size() );
			uint32_t startPrim = 0u;
			if ( !acquireUploadSlice( totalPrims, drawUpload, startPrim, outErr ) ) {
				return false;
			}
			const uint32_t availPrims =
				( drawUpload->capacityPrims > startPrim ) ? ( drawUpload->capacityPrims - startPrim ) : 0u;
			const uint32_t copyPrims = std::min( totalPrims, availPrims );
			drawBaseByteOffset = static_cast<NSUInteger>( startPrim ) * sizeof( WireframePrimitiveGpu );
			if ( copyPrims > 0u ) {
				auto* dstBytes = static_cast<uint8_t*>( drawUpload->buffer.contents ) +
								 static_cast<size_t>( drawBaseByteOffset );
				std::memcpy( dstBytes, prims.data(),
							 static_cast<size_t>( copyPrims ) * sizeof( WireframePrimitiveGpu ) );
			}
			volCount = std::min( reqVolCount, copyPrims );
			ovCount = std::min( reqOvCount, copyPrims - volCount );
			lastUploaded_ = drawUpload;
			lastUploadedByteOffset_ = drawBaseByteOffset;
			lastUploadedVolCount_ = volCount;
			lastUploadedOvCount_ = ovCount;
		} else if ( lastUploaded_ && lastUploaded_->buffer != nil ) {
			drawUpload = lastUploaded_;
			drawBaseByteOffset = lastUploadedByteOffset_;
			volCount = std::min( reqVolCount, lastUploadedVolCount_ );
			ovCount = std::min( reqOvCount, lastUploadedOvCount_ );
		}

		if ( drawUpload && ( volCount > 0u || ovCount > 0u ) ) {
			trackCommandBufferUse( cmd, drawUpload );
		}
		id<MTLBuffer> drawPrimBuffer = drawUpload ? drawUpload->buffer : nil;

		const bool singleSilhouette =
			( panels.size() == 1u ) && ( panels[0].camera.silhouetteOnly || studio.isSilhouetteOnly() );
		const WireVec4 clearBg =
			unpackWireRgba8Float( singleSilhouette ? cfg_.paletteSilhouetteBgRgba : cfg_.paletteStudioBgRgba );

		MTLRenderPassDescriptor* rp = [MTLRenderPassDescriptor renderPassDescriptor];
		rp.colorAttachments[0].texture = colorTex_;
		rp.colorAttachments[0].loadAction = MTLLoadActionClear;
		rp.colorAttachments[0].storeAction = MTLStoreActionStore;
		rp.colorAttachments[0].clearColor = MTLClearColorMake( clearBg.x, clearBg.y, clearBg.z, 1.0 );
		rp.depthAttachment.texture = depthTex_;
		rp.depthAttachment.loadAction = MTLLoadActionClear;
		rp.depthAttachment.storeAction = MTLStoreActionDontCare;
		rp.depthAttachment.clearDepth = 1.0;

		id<MTLRenderCommandEncoder> enc = [cmd renderCommandEncoderWithDescriptor:rp];
		const WireVec4 silFg = unpackWireRgba8Float( cfg_.paletteSilhouetteFgRgba );
		const WireVec4 stuBg = unpackWireRgba8Float( cfg_.paletteStudioBgRgba );

		for ( const auto& panel : panels ) {
			const uint32_t px = std::min( panel.originX, targetW - 1u );
			const uint32_t py = std::min( panel.originY, targetH - 1u );
			const uint32_t pw = std::min( std::max( 1u, panel.width ), targetW - px );
			const uint32_t ph = std::min( std::max( 1u, panel.height ), targetH - py );

			MTLViewport vp{ double( px ), double( py ), double( pw ), double( ph ), 0.0, 1.0 };
			MTLScissorRect sc{ px, py, pw, ph };
			[enc setViewport:vp];
			[enc setScissorRect:sc];

			const bool panelSil = panel.camera.silhouetteOnly || studio.isSilhouetteOnly() ||
								  ( ( studio.activeLayerMask() & kLayerBitSilhouetteMask ) != 0u &&
									( studio.activeLayerMask() & kLayerMaskAllWireframe ) == 0u );

			WireframeViewUniforms u{};
			u.viewMatrix = panel.camera.viewMatrix;
			u.projMatrix = panel.camera.projMatrix;
			u.viewportSizeAa = simd_make_float4( float( pw ), float( ph ), cfg_.aaFeatherPx,
												 panel.camera.isOrthographic ? 1.0f : 0.0f );
			u.silhouetteFgRgba = silFg;
			u.studioBgRgba = stuBg;
			u.cameraPosOrtho = simd_make_float4( panel.camera.eyeCm.x, panel.camera.eyeCm.y,
												 panel.camera.eyeCm.z, panel.camera.orthoHalfHeightCm );
			u.activeLayerMask = studio.activeLayerMask();
			u.silhouetteOnly = panelSil ? 1u : 0u;
			u.flags = kViewFlagDrawCapsuleFill | kViewFlagHighlightSideRim;

			if ( panelSil ) {
				if ( volCount > 0u && drawPrimBuffer != nil ) {
					u.primitiveCount = volCount;
					[enc setRenderPipelineState:overlayPipe_];
					[enc setDepthStencilState:depthSilhouette_];
					[enc setVertexBytes:&u length:sizeof( u ) atIndex:0];
					[enc setFragmentBytes:&u length:sizeof( u ) atIndex:0];
					[enc setVertexBuffer:drawPrimBuffer offset:drawBaseByteOffset atIndex:1];
					[enc drawPrimitives:MTLPrimitiveTypeTriangle
							vertexStart:0
							vertexCount:6
						  instanceCount:volCount];
				}
			} else {
				if ( volCount > 0u && drawPrimBuffer != nil ) {
					u.primitiveCount = volCount;
					[enc setRenderPipelineState:volumetricPipe_];
					[enc setDepthStencilState:depthVolumetric_];
					[enc setVertexBytes:&u length:sizeof( u ) atIndex:0];
					[enc setFragmentBytes:&u length:sizeof( u ) atIndex:0];
					[enc setVertexBuffer:drawPrimBuffer offset:drawBaseByteOffset atIndex:1];
					[enc drawPrimitives:MTLPrimitiveTypeTriangle
							vertexStart:0
							vertexCount:6
						  instanceCount:volCount];
				}
				if ( ovCount > 0u && drawPrimBuffer != nil ) {
					u.primitiveCount = ovCount;
					[enc setRenderPipelineState:overlayPipe_];
					[enc setDepthStencilState:depthOverlay_];
					[enc setVertexBytes:&u length:sizeof( u ) atIndex:0];
					[enc setFragmentBytes:&u length:sizeof( u ) atIndex:0];
					[enc setVertexBuffer:drawPrimBuffer
								  offset:drawBaseByteOffset +
										 static_cast<NSUInteger>( volCount ) * sizeof( WireframePrimitiveGpu )
								 atIndex:1];
					[enc drawPrimitives:MTLPrimitiveTypeTriangle
							vertexStart:0
							vertexCount:6
						  instanceCount:ovCount];
				}
			}
		}

		[enc endEncoding];
		return true;
	}

	id<MTLCommandBuffer> renderPanelsAsync( id<MTLCommandQueue> queue, AnatomicalWireframeStudio& studio,
											std::span<const StudioViewportPanel> panels, uint32_t width = 0u,
											uint32_t height = 0u, bool uploadPrimitives = true,
											std::string* outErr = nullptr ) {
		if ( queue == nil ) {
			if ( outErr ) {
				*outErr = "Null MTLCommandQueue";
			}
			return nil;
		}
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		if ( !encodeRenderPass( cmd, studio, panels, width, height, uploadPrimitives, outErr ) ) {
			return nil;
		}
		[cmd commit];
		return cmd;
	}

	bool renderPanels( id<MTLCommandQueue> queue, AnatomicalWireframeStudio& studio,
					   std::span<const StudioViewportPanel> panels, uint32_t width = 0u, uint32_t height = 0u,
					   bool waitForCompletion = true, std::string* outErr = nullptr ) {
		id<MTLCommandBuffer> cmd = renderPanelsAsync( queue, studio, panels, width, height, true, outErr );
		if ( cmd == nil ) {
			return false;
		}
		if ( waitForCompletion ) {
			[cmd waitUntilCompleted];
			lastGpuMs_ = ( cmd.GPUEndTime - cmd.GPUStartTime ) * 1000.0;
		}
		return true;
	}

	// On-demand GPU->CPU blit readback (zero persistent staging VRAM overhead when unused!).
	void readbackRgba8( id<MTLCommandQueue> queue, std::vector<uint8_t>& outPixels ) const {
		if ( queue == nil || colorTex_ == nil || renderWidth_ == 0u || renderHeight_ == 0u ) {
			outPixels.clear();
			return;
		}
		const size_t bytesPerRow = static_cast<size_t>( renderWidth_ ) * 4u;
		const size_t totalBytes = bytesPerRow * static_cast<size_t>( renderHeight_ );
		id<MTLBuffer> staging = [device_ newBufferWithLength:totalBytes options:MTLResourceStorageModeShared];
		if ( staging == nil ) {
			outPixels.clear();
			return;
		}
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		id<MTLBlitCommandEncoder> blit = [cmd blitCommandEncoder];
		[blit copyFromTexture:colorTex_
						 sourceSlice:0
						 sourceLevel:0
						sourceOrigin:MTLOriginMake( 0, 0, 0 )
						  sourceSize:MTLSizeMake( renderWidth_, renderHeight_, 1 )
							toBuffer:staging
				   destinationOffset:0
			  destinationBytesPerRow:bytesPerRow
			destinationBytesPerImage:totalBytes];
		[blit endEncoding];
		[cmd commit];
		[cmd waitUntilCompleted];
		outPixels.resize( totalBytes );
		std::memcpy( outPixels.data(), staging.contents, totalBytes );
	}

	[[nodiscard]] size_t primitiveBufferVramBytes() const noexcept {
		size_t total = primBuffer_ ? static_cast<size_t>( [primBuffer_ allocatedSize] ) : 0u;
		if ( uploadPool_ ) {
			std::lock_guard<std::mutex> lock( uploadPool_->mutex );
			for ( const auto& b : uploadPool_->freeList ) {
				if ( b && b->buffer != nil && b->buffer != primBuffer_ ) {
					total += static_cast<size_t>( [b->buffer allocatedSize] );
				}
			}
		}
		return total;
	}

	[[nodiscard]] size_t renderTargetsVramBytes() const noexcept {
		size_t total = 0u;
		if ( colorTex_ ) {
			total += static_cast<size_t>( [colorTex_ allocatedSize] );
		}
		if ( depthTex_ ) {
			total += static_cast<size_t>( [depthTex_ allocatedSize] );
		}
		return total;
	}

	[[nodiscard]] size_t totalAllocatedVramBytes() const noexcept {
		return primitiveBufferVramBytes() + renderTargetsVramBytes();
	}

	[[nodiscard]] double lastGpuMs() const noexcept { return lastGpuMs_; }
	[[nodiscard]] uint32_t renderWidth() const noexcept { return renderWidth_; }
	[[nodiscard]] uint32_t renderHeight() const noexcept { return renderHeight_; }
};
#endif

} // namespace engine::tools::modeling
