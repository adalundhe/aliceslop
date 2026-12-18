#pragma once

// ============================================================================
// World PCG & Spline Graph — Host C++20 Solvers & Metal 3.1 GPU Compute Driver
//
// Components (namespace engine::world::pcg):
//   1. WorldPcgAndSplineGraphConfig : Strict fail-loudly mirrored JSON schema
//      loaded via engine::core::ConfigRegistry / ConfigReader (no hardcoded caps)
//   2. SplineNetworkAndCarver       : Arc-length cubic Hermite / Clothoid-banked
//      road, rail, river, powerline & footpath networks, automatic Bridge /
//      Embankment / Cut / Tunnel classification, anchor emission, intersection +
//      culvert detection, river monotonicity, and CPU heightfield carving
//   3. WaveFunctionCollapse3D       : Deterministic seeded 3D WFC solver with
//      minimum Shannon-entropy selection, AC-3 constraint propagation queue, and
//      snapshot backtracking stack (MAC) guaranteeing 100% 6-neighbor rules
//   4. CityBlockPcgSubdivider       : Deterministic OBB recursive lot partition
//      preserving 100% area conservation, zero overlap, and street frontage
//   5. WorldPcgGpuCarver (#ifdef __OBJC__) : Live Metal 3.1 GPU compute driver
//      for pcgCarveTerrainSplines and pcgComputeSlopeAndFlowMask
//
// 100% engine-generic. Zero project-specific symbols or includes.
// ============================================================================

#include "Engine/Core/Config.hpp"
#include "Engine/World/PCG/WorldPcgAndSplineGraph.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#ifdef __OBJC__
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#endif

namespace engine::world::pcg {

// ============================================================================
// 1. Strict Mirrored JSON Configuration Schema
// ============================================================================

struct SplineNetworkConfig {
	uint32_t maxSplines = 128u;
	uint32_t maxControlPointsPerSpline = 128u;
	uint32_t maxSegments = 4096u;
	uint32_t maxAnchors = 4096u;
	uint32_t maxIntersections = 512u;
	uint32_t subdivisionsPerSpan = 8u;
	uint32_t arcLengthSamplesPerSpan = 16u;
	float defaultRoadHalfWidthM = 4.0f;
	float defaultRoadShoulderM = 2.0f;
	float defaultRailHalfWidthM = 2.5f;
	float defaultRiverHalfWidthM = 6.0f;
	float defaultFootpathHalfWidthM = 1.25f;
	float defaultDesignSpeedMps = 22.0f;
	float maxBankAngleDeg = 12.0f;
	float gradeDeadbandM = 0.25f;
	float bridgeClearanceThreshM = 4.5f;
	float tunnelCoverThreshM = 5.0f;
	float bridgePierSpacingM = 14.0f;
	float utilityPoleSpacingM = 25.0f;
	float lampPostSpacingM = 18.0f;
	float intersectionToleranceM = 0.75f;
	float riverMinSlopeMPerM = 0.002f;

	[[nodiscard]] bool operator==( const SplineNetworkConfig& ) const noexcept = default;
};

struct TerrainCarveConfig {
	uint32_t defaultGridDimX = 128u;
	uint32_t defaultGridDimY = 128u;
	uint32_t maxGridDim = 2048u;
	float maxCutSlope = 0.75f;
	float maxFillSlope = 0.5f;
	float riverBedDepthM = 2.2f;
	float riverBankSlope = 0.6f;
	float blendSearchMarginM = 4.0f;
	float minBlendWeightEps = 1.0e-4f;
	uint32_t curveSubsteps = 12u;
	uint32_t newtonIters = 4u;
	float flowSlopeRef = 1.0f;
	float waterSurfaceOffsetM = 0.35f;

	[[nodiscard]] bool operator==( const TerrainCarveConfig& ) const noexcept = default;
};

struct WfcSolverConfig {
	uint32_t maxGridX = 64u;
	uint32_t maxGridY = 64u;
	uint32_t maxGridZ = 32u;
	uint32_t maxTotalCells = 65536u;
	uint32_t maxBacktracks = 4096u;
	uint32_t maxPropagations = 1048576u;
	float entropyTieJitter = 1.0e-5f;

	[[nodiscard]] bool operator==( const WfcSolverConfig& ) const noexcept = default;
};

struct CityBlockPcgConfig {
	uint32_t maxRecursionDepth = 10u;
	uint32_t maxParcels = 2048u;
	float minLotAreaM2 = 64.0f;
	float maxLotAreaM2 = 900.0f;
	float minFrontageWidthM = 6.0f;
	float minLotDepthM = 8.0f;
	float splitRatioMin = 0.35f;
	float splitRatioMax = 0.65f;
	float plazaHeightLimitM = 4.0f;
	float residentialHeightLimitM = 14.0f;
	float civicHeightLimitM = 24.0f;
	float industrialHeightLimitM = 18.0f;
	float parkHeightLimitM = 3.0f;

	[[nodiscard]] bool operator==( const CityBlockPcgConfig& ) const noexcept = default;
};

struct WorldPcgAndSplineGraphConfig {
	bool enabled = true;
	float gravityMps2 = kPcgStandardGravityMps2;
	SplineNetworkConfig splines{};
	TerrainCarveConfig terrainCarve{};
	WfcSolverConfig wfc{};
	CityBlockPcgConfig cityBlock{};

	[[nodiscard]] bool operator==( const WorldPcgAndSplineGraphConfig& ) const noexcept = default;

	[[nodiscard]] TerrainCarveUniforms makeCarveUniforms( float originX, float originY, float spanX,
														  float spanY, uint32_t dimX, uint32_t dimY,
														  uint32_t segmentCount,
														  uint32_t flags = kCarveFlagAll ) const noexcept {
		TerrainCarveUniforms u{};
		u.gridOriginXY[0] = originX;
		u.gridOriginXY[1] = originY;
		u.gridSpanM[0] = spanX;
		u.gridSpanM[1] = spanY;
		u.gridDim[0] = dimX;
		u.gridDim[1] = dimY;
		u.segmentCount = segmentCount;
		u.flags = flags;
		u.maxCutSlope = terrainCarve.maxCutSlope;
		u.maxFillSlope = terrainCarve.maxFillSlope;
		u.bridgeClearanceThreshM = splines.bridgeClearanceThreshM;
		u.tunnelCoverThreshM = splines.tunnelCoverThreshM;
		u.riverBedDepthM = terrainCarve.riverBedDepthM;
		u.riverBankSlope = terrainCarve.riverBankSlope;
		u.blendSearchMarginM = terrainCarve.blendSearchMarginM;
		u.minBlendWeightEps = terrainCarve.minBlendWeightEps;
		u.curveSubsteps = terrainCarve.curveSubsteps;
		u.newtonIters = terrainCarve.newtonIters;
		u.flowSlopeRef = terrainCarve.flowSlopeRef;
		u.maxBankAngleRad = splines.maxBankAngleDeg * kPcgDegToRad;
		u.waterSurfaceOffsetM = terrainCarve.waterSurfaceOffsetM;
		return u;
	}

	[[nodiscard]] static engine::core::ConfigResult<WorldPcgAndSplineGraphConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		WorldPcgAndSplineGraphConfig cfg{};
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );

		cfg.enabled = r.requireBool( "enabled" );
		cfg.gravityMps2 = r.requireFloat( "gravity_mps2", 0.1f, 100.0f );

		r.requireObject( "splines", [&]( engine::core::ConfigReader& s ) {
			cfg.splines.maxSplines = s.requireUintAtLeast( "max_splines", 1u );
			cfg.splines.maxControlPointsPerSpline =
				s.requireUintAtLeast( "max_control_points_per_spline", 2u );
			cfg.splines.maxSegments = s.requireUintAtLeast( "max_segments", 1u );
			cfg.splines.maxAnchors = s.requireUintAtLeast( "max_anchors", 1u );
			cfg.splines.maxIntersections = s.requireUintAtLeast( "max_intersections", 1u );
			cfg.splines.subdivisionsPerSpan = s.requireUintAtLeast( "subdivisions_per_span", 1u );
			cfg.splines.arcLengthSamplesPerSpan = s.requireUintAtLeast( "arc_length_samples_per_span", 2u );
			cfg.splines.defaultRoadHalfWidthM = s.requireFloatAtLeast( "default_road_half_width_m", 0.25f );
			cfg.splines.defaultRoadShoulderM = s.requireFloatAtLeast( "default_road_shoulder_m", 0.0f );
			cfg.splines.defaultRailHalfWidthM = s.requireFloatAtLeast( "default_rail_half_width_m", 0.25f );
			cfg.splines.defaultRiverHalfWidthM = s.requireFloatAtLeast( "default_river_half_width_m", 0.25f );
			cfg.splines.defaultFootpathHalfWidthM =
				s.requireFloatAtLeast( "default_footpath_half_width_m", 0.15f );
			cfg.splines.defaultDesignSpeedMps = s.requireFloatAtLeast( "default_design_speed_mps", 0.0f );
			cfg.splines.maxBankAngleDeg = s.requireFloat( "max_bank_angle_deg", 0.0f, 45.0f );
			cfg.splines.gradeDeadbandM = s.requireFloatAtLeast( "grade_deadband_m", 0.0f );
			cfg.splines.bridgeClearanceThreshM = s.requireFloatAtLeast( "bridge_clearance_thresh_m", 0.5f );
			cfg.splines.tunnelCoverThreshM = s.requireFloatAtLeast( "tunnel_cover_thresh_m", 0.5f );
			cfg.splines.bridgePierSpacingM = s.requireFloatAtLeast( "bridge_pier_spacing_m", 1.0f );
			cfg.splines.utilityPoleSpacingM = s.requireFloatAtLeast( "utility_pole_spacing_m", 1.0f );
			cfg.splines.lampPostSpacingM = s.requireFloatAtLeast( "lamp_post_spacing_m", 1.0f );
			cfg.splines.intersectionToleranceM = s.requireFloatAtLeast( "intersection_tolerance_m", 0.01f );
			cfg.splines.riverMinSlopeMPerM = s.requireFloat( "river_min_slope_m_per_m", 0.0f, 1.0f );
		} );

		r.requireObject( "terrain_carve", [&]( engine::core::ConfigReader& t ) {
			cfg.terrainCarve.defaultGridDimX = t.requireUintAtLeast( "default_grid_dim_x", 2u );
			cfg.terrainCarve.defaultGridDimY = t.requireUintAtLeast( "default_grid_dim_y", 2u );
			// 16384 is the Metal 2D dispatch / texture hardware limit.
			cfg.terrainCarve.maxGridDim = t.requireUint( "max_grid_dim", 2u, 16384u );
			cfg.terrainCarve.maxCutSlope = t.requireFloat( "max_cut_slope", 0.01f, 20.0f );
			cfg.terrainCarve.maxFillSlope = t.requireFloat( "max_fill_slope", 0.01f, 20.0f );
			cfg.terrainCarve.riverBedDepthM = t.requireFloatAtLeast( "river_bed_depth_m", 0.05f );
			cfg.terrainCarve.riverBankSlope = t.requireFloat( "river_bank_slope", 0.01f, 20.0f );
			cfg.terrainCarve.blendSearchMarginM = t.requireFloatAtLeast( "blend_search_margin_m", 0.0f );
			cfg.terrainCarve.minBlendWeightEps = t.requireFloat( "min_blend_weight_eps", 1.0e-7f, 0.1f );
			cfg.terrainCarve.curveSubsteps = t.requireUint( "curve_substeps", 2u, 256u );
			cfg.terrainCarve.newtonIters = t.requireUint( "newton_iters", 0u, 32u );
			cfg.terrainCarve.flowSlopeRef = t.requireFloatAtLeast( "flow_slope_ref", 1.0e-3f );
			cfg.terrainCarve.waterSurfaceOffsetM = t.requireFloatAtLeast( "water_surface_offset_m", 0.0f );
		} );

		r.requireObject( "wfc", [&]( engine::core::ConfigReader& w ) {
			cfg.wfc.maxGridX = w.requireUintAtLeast( "max_grid_x", 1u );
			cfg.wfc.maxGridY = w.requireUintAtLeast( "max_grid_y", 1u );
			cfg.wfc.maxGridZ = w.requireUintAtLeast( "max_grid_z", 1u );
			cfg.wfc.maxTotalCells = w.requireUintAtLeast( "max_total_cells", 1u );
			cfg.wfc.maxBacktracks = w.requireUintAtLeast( "max_backtracks", 0u );
			cfg.wfc.maxPropagations = w.requireUintAtLeast( "max_propagations", 1u );
			cfg.wfc.entropyTieJitter = w.requireFloat( "entropy_tie_jitter", 0.0f, 0.1f );
		} );

		r.requireObject( "city_block", [&]( engine::core::ConfigReader& b ) {
			cfg.cityBlock.maxRecursionDepth = b.requireUint( "max_recursion_depth", 1u, 24u );
			cfg.cityBlock.maxParcels = b.requireUintAtLeast( "max_parcels", 1u );
			cfg.cityBlock.minLotAreaM2 = b.requireFloatAtLeast( "min_lot_area_m2", 1.0f );
			cfg.cityBlock.maxLotAreaM2 = b.requireFloatAtLeast( "max_lot_area_m2", 1.0f );
			cfg.cityBlock.minFrontageWidthM = b.requireFloatAtLeast( "min_frontage_width_m", 0.5f );
			cfg.cityBlock.minLotDepthM = b.requireFloatAtLeast( "min_lot_depth_m", 0.5f );
			cfg.cityBlock.splitRatioMin = b.requireFloat( "split_ratio_min", 0.1f, 0.5f );
			cfg.cityBlock.splitRatioMax = b.requireFloat( "split_ratio_max", 0.5f, 0.9f );
			cfg.cityBlock.plazaHeightLimitM = b.requireFloatAtLeast( "plaza_height_limit_m", 0.0f );
			cfg.cityBlock.residentialHeightLimitM =
				b.requireFloatAtLeast( "residential_height_limit_m", 0.0f );
			cfg.cityBlock.civicHeightLimitM = b.requireFloatAtLeast( "civic_height_limit_m", 0.0f );
			cfg.cityBlock.industrialHeightLimitM = b.requireFloatAtLeast( "industrial_height_limit_m", 0.0f );
			cfg.cityBlock.parkHeightLimitM = b.requireFloatAtLeast( "park_height_limit_m", 0.0f );
		} );

		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<WorldPcgAndSplineGraphConfig>( std::move( st ).error() );
		}

		// Cross-field physical & invariant checks.
		auto rangeErr = [&]( std::string keyPath, std::string msg ) {
			return engine::core::configErr<WorldPcgAndSplineGraphConfig>( engine::core::ConfigError{
				engine::core::ConfigErrorCode::RangeViolation,
				std::string( filePath ),
				std::move( keyPath ),
				0u,
				0u,
				std::move( msg ),
			} );
		};

		if ( cfg.splines.gradeDeadbandM >= cfg.splines.bridgeClearanceThreshM ) {
			return rangeErr( "splines.grade_deadband_m",
							 "grade_deadband_m must be strictly less than bridge_clearance_thresh_m" );
		}
		if ( cfg.splines.gradeDeadbandM >= cfg.splines.tunnelCoverThreshM ) {
			return rangeErr( "splines.grade_deadband_m",
							 "grade_deadband_m must be strictly less than tunnel_cover_thresh_m" );
		}
		if ( cfg.terrainCarve.defaultGridDimX > cfg.terrainCarve.maxGridDim ||
			 cfg.terrainCarve.defaultGridDimY > cfg.terrainCarve.maxGridDim ) {
			return rangeErr( "terrain_carve.max_grid_dim",
							 "default_grid_dim_x and default_grid_dim_y must be <= max_grid_dim" );
		}
		if ( cfg.cityBlock.minLotAreaM2 > cfg.cityBlock.maxLotAreaM2 ) {
			return rangeErr( "city_block.min_lot_area_m2", "min_lot_area_m2 must be <= max_lot_area_m2" );
		}
		if ( cfg.cityBlock.splitRatioMin > cfg.cityBlock.splitRatioMax ) {
			return rangeErr( "city_block.split_ratio_min", "split_ratio_min must be <= split_ratio_max" );
		}

		return engine::core::configOk<WorldPcgAndSplineGraphConfig>( cfg );
	}

	[[nodiscard]] static engine::core::ConfigResult<const WorldPcgAndSplineGraphConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<WorldPcgAndSplineGraphConfig>( "World/PCG/WorldPcgAndSplineGraph" );
	}
};

// ============================================================================
// 2. Z-Up Metre Terrain Heightfield Container & Bilinear Sampler
// ============================================================================

struct TerrainHeightField {
	float originXY[2]{ 0.0f, 0.0f };
	float spanM[2]{ 100.0f, 100.0f };
	uint32_t dimX = 0u;
	uint32_t dimY = 0u;
	std::vector<float> heightsM{};

	void allocate( float originX, float originY, float spanX, float spanY, uint32_t width, uint32_t height,
				   float fillHeightM = 0.0f ) {
		originXY[0] = originX;
		originXY[1] = originY;
		spanM[0] = spanX;
		spanM[1] = spanY;
		dimX = width;
		dimY = height;
		heightsM.assign( static_cast<size_t>( dimX ) * static_cast<size_t>( dimY ), fillHeightM );
	}

	[[nodiscard]] bool valid() const noexcept {
		return dimX >= 2u && dimY >= 2u && spanM[0] > 0.0f && spanM[1] > 0.0f &&
			   heightsM.size() == static_cast<size_t>( dimX ) * static_cast<size_t>( dimY );
	}

	[[nodiscard]] float cellSizeX() const noexcept {
		return dimX > 1u ? ( spanM[0] / static_cast<float>( dimX - 1u ) ) : 0.0f;
	}

	[[nodiscard]] float cellSizeY() const noexcept {
		return dimY > 1u ? ( spanM[1] / static_cast<float>( dimY - 1u ) ) : 0.0f;
	}

	[[nodiscard]] float at( uint32_t gx, uint32_t gy ) const noexcept {
		return heightsM[static_cast<size_t>( gy ) * static_cast<size_t>( dimX ) + static_cast<size_t>( gx )];
	}

	void set( uint32_t gx, uint32_t gy, float z ) noexcept {
		heightsM[static_cast<size_t>( gy ) * static_cast<size_t>( dimX ) + static_cast<size_t>( gx )] = z;
	}

	[[nodiscard]] float sampleBilinear( float worldX, float worldY ) const noexcept {
		if ( !valid() ) {
			return 0.0f;
		}
		const float dx = cellSizeX();
		const float dy = cellSizeY();
		const float fx =
			std::clamp( ( worldX - originXY[0] ) / dx, 0.0f, static_cast<float>( dimX - 1u ) );
		const float fy =
			std::clamp( ( worldY - originXY[1] ) / dy, 0.0f, static_cast<float>( dimY - 1u ) );
		const uint32_t x0 = static_cast<uint32_t>( fx );
		const uint32_t y0 = static_cast<uint32_t>( fy );
		const uint32_t x1 = std::min( x0 + 1u, dimX - 1u );
		const uint32_t y1 = std::min( y0 + 1u, dimY - 1u );
		const float tx = fx - static_cast<float>( x0 );
		const float ty = fy - static_cast<float>( y0 );

		const float h00 = at( x0, y0 );
		const float h10 = at( x1, y0 );
		const float h01 = at( x0, y1 );
		const float h11 = at( x1, y1 );
		const float h0 = h00 + ( h10 - h00 ) * tx;
		const float h1 = h01 + ( h11 - h01 ) * tx;
		return h0 + ( h1 - h0 ) * ty;
	}
};

// ============================================================================
// 3. SplineNetworkAndCarver — Roads, Railways, Rivers, Powerlines & Footpaths
// ============================================================================

struct SplineControlPoint {
	float posM[3]{ 0.0f, 0.0f, 0.0f };
	float tangentM[3]{ 0.0f, 0.0f, 0.0f };
	bool hasExplicitTangent = false;
};

struct SplineSpec {
	uint32_t splineId = 0u;
	SplineKind kind = kSplineRoad;
	float halfWidthM = 0.0f;	  // <= 0 uses configured kind default
	float shoulderWidthM = -1.0f; // < 0 uses configured default
	float designSpeedMps = -1.0f; // < 0 uses configured default (0 for river/powerline/footpath)
	bool enforceRiverMonotonicity = true;
	bool emitLampPosts = false;
	std::vector<SplineControlPoint> controlPoints{};
};

struct SplineIntersection {
	float worldPos[3]{ 0.0f, 0.0f, 0.0f };
	uint32_t splineIdA = kPcgInvalidId;
	uint32_t splineIdB = kPcgInvalidId;
	uint32_t segmentIndexA = kPcgInvalidId;
	uint32_t segmentIndexB = kPcgInvalidId;
	uint32_t kindA = kSplineRoad;
	uint32_t kindB = kSplineRoad;
};

class SplineNetworkAndCarver {
	struct SegmentMeta {
		uint32_t splineId = 0u;
		uint32_t localIndex = 0u;
		uint32_t splineIndex = 0u;
	};

	WorldPcgAndSplineGraphConfig cfg_{};
	bool initialized_ = false;
	std::vector<SplineSpec> splines_{};
	std::vector<SplineSegmentGpu> segments_{};
	std::vector<SegmentMeta> segmentMeta_{};
	std::vector<SplineAnchorPoint> anchors_{};
	std::vector<SplineIntersection> intersections_{};

	[[nodiscard]] static bool isFinite3( const float v[3] ) noexcept {
		return std::isfinite( v[0] ) && std::isfinite( v[1] ) && std::isfinite( v[2] );
	}

	[[nodiscard]] float resolveHalfWidthM( const SplineSpec& spec ) const noexcept {
		if ( spec.halfWidthM > 0.0f ) {
			return spec.halfWidthM;
		}
		switch ( spec.kind ) {
			case kSplineRoad:
				return cfg_.splines.defaultRoadHalfWidthM;
			case kSplineRailway:
				return cfg_.splines.defaultRailHalfWidthM;
			case kSplineRiver:
				return cfg_.splines.defaultRiverHalfWidthM;
			case kSplinePowerline:
				return 0.5f;
			case kSplineFootpath:
				return cfg_.splines.defaultFootpathHalfWidthM;
		}
		return cfg_.splines.defaultRoadHalfWidthM;
	}

	[[nodiscard]] float resolveShoulderWidthM( const SplineSpec& spec ) const noexcept {
		if ( spec.shoulderWidthM >= 0.0f ) {
			return spec.shoulderWidthM;
		}
		return cfg_.splines.defaultRoadShoulderM;
	}

	[[nodiscard]] float resolveDesignSpeedMps( const SplineSpec& spec ) const noexcept {
		if ( spec.kind == kSplineRiver || spec.kind == kSplinePowerline || spec.kind == kSplineFootpath ) {
			return 0.0f;
		}
		return spec.designSpeedMps >= 0.0f ? spec.designSpeedMps : cfg_.splines.defaultDesignSpeedMps;
	}

	[[nodiscard]] static float segmentClosest2D( const float a0[2], const float a1[2], const float b0[2],
												 const float b1[2], float& outS, float& outT,
												 float outMidXY[2] ) noexcept {
		const float d1x = a1[0] - a0[0];
		const float d1y = a1[1] - a0[1];
		const float d2x = b1[0] - b0[0];
		const float d2y = b1[1] - b0[1];
		const float rx = a0[0] - b0[0];
		const float ry = a0[1] - b0[1];

		const float a = d1x * d1x + d1y * d1y;
		const float e = d2x * d2x + d2y * d2y;
		const float f = d2x * rx + d2y * ry;

		float s = 0.0f;
		float t = 0.0f;
		if ( a <= 1.0e-10f && e <= 1.0e-10f ) {
			s = 0.0f;
			t = 0.0f;
		} else if ( a <= 1.0e-10f ) {
			s = 0.0f;
			t = std::clamp( f / e, 0.0f, 1.0f );
		} else {
			const float c = d1x * rx + d1y * ry;
			if ( e <= 1.0e-10f ) {
				t = 0.0f;
				s = std::clamp( -c / a, 0.0f, 1.0f );
			} else {
				const float b = d1x * d2x + d1y * d2y;
				const float denom = a * e - b * b;
				if ( std::fabs( denom ) > 1.0e-10f ) {
					s = std::clamp( ( b * f - c * e ) / denom, 0.0f, 1.0f );
				} else {
					s = 0.0f;
				}
				t = ( b * s + f ) / e;
				if ( t < 0.0f ) {
					t = 0.0f;
					s = std::clamp( -c / a, 0.0f, 1.0f );
				} else if ( t > 1.0f ) {
					t = 1.0f;
					s = std::clamp( ( b - c ) / a, 0.0f, 1.0f );
				}
			}
		}

		const float c1x = a0[0] + d1x * s;
		const float c1y = a0[1] + d1y * s;
		const float c2x = b0[0] + d2x * t;
		const float c2y = b0[1] + d2y * t;
		outS = s;
		outT = t;
		outMidXY[0] = 0.5f * ( c1x + c2x );
		outMidXY[1] = 0.5f * ( c1y + c2y );
		return std::hypot( c1x - c2x, c1y - c2y );
	}

	PcgError pushAnchor( const float worldPos[3], const float forwardDir[3], AnchorKind kind,
						 uint32_t spacingIdx ) {
		if ( anchors_.size() >= cfg_.splines.maxAnchors ) {
			return PcgErrCapacityExceeded;
		}
		SplineAnchorPoint a{};
		a.worldPos[0] = worldPos[0];
		a.worldPos[1] = worldPos[1];
		a.worldPos[2] = worldPos[2];
		const float len =
			std::sqrt( forwardDir[0] * forwardDir[0] + forwardDir[1] * forwardDir[1] +
					   forwardDir[2] * forwardDir[2] );
		if ( len > kPcgEps ) {
			a.forwardDir[0] = forwardDir[0] / len;
			a.forwardDir[1] = forwardDir[1] / len;
			a.forwardDir[2] = forwardDir[2] / len;
		} else {
			a.forwardDir[0] = 1.0f;
			a.forwardDir[1] = 0.0f;
			a.forwardDir[2] = 0.0f;
		}
		a.anchorKind = static_cast<uint32_t>( kind );
		a.spacingIndex = spacingIdx;
		anchors_.push_back( a );
		return PcgErrNone;
	}

public:
	SplineNetworkAndCarver() noexcept = default;

	void initialize( const WorldPcgAndSplineGraphConfig& cfg ) {
		cfg_ = cfg;
		initialized_ = cfg.enabled;
		splines_.clear();
		segments_.clear();
		segmentMeta_.clear();
		anchors_.clear();
		intersections_.clear();
		if ( !cfg.enabled ) {
			splines_.shrink_to_fit();
			segments_.shrink_to_fit();
			segmentMeta_.shrink_to_fit();
			anchors_.shrink_to_fit();
			intersections_.shrink_to_fit();
		}
	}

	void clear() noexcept {
		splines_.clear();
		segments_.clear();
		segmentMeta_.clear();
		anchors_.clear();
		intersections_.clear();
	}

	[[nodiscard]] bool isEnabled() const noexcept { return initialized_ && cfg_.enabled; }
	[[nodiscard]] const WorldPcgAndSplineGraphConfig& config() const noexcept { return cfg_; }

	[[nodiscard]] size_t allocatedBytes() const noexcept {
		return splines_.capacity() * sizeof( SplineSpec ) +
			   segments_.capacity() * sizeof( SplineSegmentGpu ) +
			   segmentMeta_.capacity() * sizeof( SegmentMeta ) +
			   anchors_.capacity() * sizeof( SplineAnchorPoint ) +
			   intersections_.capacity() * sizeof( SplineIntersection );
	}

	[[nodiscard]] PcgError addSpline( const SplineSpec& spec ) {
		if ( !isEnabled() ) {
			return PcgErrDisabled;
		}
		if ( splines_.size() >= cfg_.splines.maxSplines ) {
			return PcgErrCapacityExceeded;
		}
		if ( spec.controlPoints.size() < 2u ) {
			return PcgErrInvalidInput;
		}
		if ( spec.controlPoints.size() > cfg_.splines.maxControlPointsPerSpline ) {
			return PcgErrCapacityExceeded;
		}
		if ( !std::isfinite( spec.halfWidthM ) || !std::isfinite( spec.shoulderWidthM ) ||
			 !std::isfinite( spec.designSpeedMps ) ) {
			return PcgErrNonFiniteInput;
		}
		for ( const auto& cp : spec.controlPoints ) {
			if ( !isFinite3( cp.posM ) || ( cp.hasExplicitTangent && !isFinite3( cp.tangentM ) ) ) {
				return PcgErrNonFiniteInput;
			}
		}
		splines_.push_back( spec );
		return PcgErrNone;
	}

	[[nodiscard]] PcgError buildNetwork( const TerrainHeightField* terrain ) {
		if ( !isEnabled() ) {
			return PcgErrDisabled;
		}
		segments_.clear();
		segmentMeta_.clear();
		anchors_.clear();
		intersections_.clear();

		const float maxBankRad = cfg_.splines.maxBankAngleDeg * kPcgDegToRad;
		const uint32_t subDivs = std::max( 1u, cfg_.splines.subdivisionsPerSpan );
		const uint32_t arcSamples = std::max( 2u, cfg_.splines.arcLengthSamplesPerSpan );

		for ( uint32_t sIdx = 0u; sIdx < splines_.size(); ++sIdx ) {
			const SplineSpec& spec = splines_[sIdx];
			const size_t nPts = spec.controlPoints.size();
			if ( nPts < 2u ) {
				continue;
			}

			// Copy positions & enforce monotonic river descent on control points.
			std::vector<std::array<float, 3>> pts( nPts );
			for ( size_t i = 0u; i < nPts; ++i ) {
				pts[i] = { spec.controlPoints[i].posM[0], spec.controlPoints[i].posM[1],
						   spec.controlPoints[i].posM[2] };
			}
			if ( spec.kind == kSplineRiver && spec.enforceRiverMonotonicity ) {
				for ( size_t i = 1u; i < nPts; ++i ) {
					const float dsXY =
						std::hypot( pts[i][0] - pts[i - 1u][0], pts[i][1] - pts[i - 1u][1] );
					const float maxAllowedZ = pts[i - 1u][2] - cfg_.splines.riverMinSlopeMPerM * dsXY;
					if ( pts[i][2] > maxAllowedZ ) {
						pts[i][2] = maxAllowedZ;
					}
				}
			}

			// Compute chord-weighted C1 Catmull-Rom unit-speed derivatives dP/ds at knots.
			std::vector<float> chords( nPts - 1u, 1.0f );
			for ( size_t i = 0u; i + 1u < nPts; ++i ) {
				const float dx = pts[i + 1u][0] - pts[i][0];
				const float dy = pts[i + 1u][1] - pts[i][1];
				const float dz = pts[i + 1u][2] - pts[i][2];
				chords[i] = std::max( 1.0e-4f, std::sqrt( dx * dx + dy * dy + dz * dz ) );
			}

			std::vector<std::array<float, 3>> unitDeriv( nPts );
			if ( nPts == 2u ) {
				for ( int k = 0; k < 3; ++k ) {
					const float v = ( pts[1][k] - pts[0][k] ) / chords[0];
					unitDeriv[0][k] = v;
					unitDeriv[1][k] = v;
				}
			} else {
				for ( size_t i = 1u; i + 1u < nPts; ++i ) {
					const float dPrev = chords[i - 1u];
					const float dNext = chords[i];
					const float denom = dPrev + dNext;
					const float wNext = dPrev / denom;
					const float wPrev = dNext / denom;
					for ( int k = 0; k < 3; ++k ) {
						const float sPrev = ( pts[i][k] - pts[i - 1u][k] ) / dPrev;
						const float sNext = ( pts[i + 1u][k] - pts[i][k] ) / dNext;
						unitDeriv[i][k] = wNext * sNext + wPrev * sPrev;
					}
				}
				// Natural zero-curvature endpoints (clothoid-like entry/exit).
				for ( int k = 0; k < 3; ++k ) {
					const float chord0 = ( pts[1][k] - pts[0][k] ) / chords[0];
					unitDeriv[0][k] = 1.5f * chord0 - 0.5f * unitDeriv[1][k];
					const float chordN = ( pts[nPts - 1u][k] - pts[nPts - 2u][k] ) / chords[nPts - 2u];
					unitDeriv[nPts - 1u][k] = 1.5f * chordN - 0.5f * unitDeriv[nPts - 2u][k];
				}
			}

			const float halfW = resolveHalfWidthM( spec );
			const float shoulderW = resolveShoulderWidthM( spec );
			const float designSpeed = resolveDesignSpeedMps( spec );

			uint32_t localSegIdx = 0u;
			float riverRunningZ = pts[0][2];
			bool hasPrevSeg = false;
			uint32_t prevClearanceClass = kClearanceGrade;
			float bridgeRunArcM = 0.0f;
			float nextBridgePierArcM = cfg_.splines.bridgePierSpacingM;
			bool bridgeSpanEmittedPier = false;
			float bridgeSpanMidPos[3]{ 0.0f, 0.0f, 0.0f };
			float bridgeSpanMidDir[3]{ 1.0f, 0.0f, 0.0f };
			float cumArcM = 0.0f;
			float nextPoleArcM = 0.0f;
			float nextLampArcM = cfg_.splines.lampPostSpacingM * 0.5f;
			uint32_t poleIdx = 0u;
			uint32_t pierIdx = 0u;
			uint32_t portalIdx = 0u;
			uint32_t lampIdx = 0u;

			std::vector<float> cumS( arcSamples + 1u, 0.0f );

			for ( size_t span = 0u; span + 1u < nPts; ++span ) {
				const float cLen = chords[span];
				float t0[3]{};
				float t1[3]{};
				for ( int k = 0; k < 3; ++k ) {
					t0[k] = spec.controlPoints[span].hasExplicitTangent
								? spec.controlPoints[span].tangentM[k]
								: ( unitDeriv[span][k] * cLen );
					t1[k] = spec.controlPoints[span + 1u].hasExplicitTangent
								? spec.controlPoints[span + 1u].tangentM[k]
								: ( unitDeriv[span + 1u][k] * cLen );
				}

				auto evalSpanPos = [&]( float u, float outP[3] ) {
					for ( int k = 0; k < 3; ++k ) {
						outP[k] = pcgHermiteEval( pts[span][k], pts[span + 1u][k], t0[k], t1[k], u );
					}
				};
				auto evalSpanVel = [&]( float u, float outV[3] ) {
					for ( int k = 0; k < 3; ++k ) {
						outV[k] = pcgHermiteDeriv1( pts[span][k], pts[span + 1u][k], t0[k], t1[k], u );
					}
				};

				// Build cumulative arc-length LUT across span [0, 1].
				cumS[0] = 0.0f;
				float prevP[3]{};
				evalSpanPos( 0.0f, prevP );
				for ( uint32_t k = 1u; k <= arcSamples; ++k ) {
					const float u = static_cast<float>( k ) / static_cast<float>( arcSamples );
					float curP[3]{};
					evalSpanPos( u, curP );
					const float ds = std::sqrt( ( curP[0] - prevP[0] ) * ( curP[0] - prevP[0] ) +
												( curP[1] - prevP[1] ) * ( curP[1] - prevP[1] ) +
												( curP[2] - prevP[2] ) * ( curP[2] - prevP[2] ) );
					cumS[k] = cumS[k - 1u] + ds;
					prevP[0] = curP[0];
					prevP[1] = curP[1];
					prevP[2] = curP[2];
				}
				const float totalSpanArc = cumS[arcSamples];

				auto invertArcLength = [&]( float targetS ) -> float {
					if ( totalSpanArc <= kPcgEps ) {
						return 0.0f;
					}
					if ( targetS <= 0.0f ) {
						return 0.0f;
					}
					if ( targetS >= totalSpanArc ) {
						return 1.0f;
					}
					auto it = std::lower_bound( cumS.begin(), cumS.end(), targetS );
					const size_t hi = static_cast<size_t>( std::distance( cumS.begin(), it ) );
					if ( hi == 0u ) {
						return 0.0f;
					}
					const size_t lo = hi - 1u;
					const float segS = cumS[hi] - cumS[lo];
					const float frac = segS > kPcgEps ? ( targetS - cumS[lo] ) / segS : 0.0f;
					return ( static_cast<float>( lo ) + frac ) / static_cast<float>( arcSamples );
				};

				for ( uint32_t sub = 0u; sub < subDivs; ++sub ) {
					if ( segments_.size() >= cfg_.splines.maxSegments ) {
						return PcgErrCapacityExceeded;
					}
					const float sA = totalSpanArc * ( static_cast<float>( sub ) / static_cast<float>( subDivs ) );
					const float sB =
						totalSpanArc * ( static_cast<float>( sub + 1u ) / static_cast<float>( subDivs ) );
					const float uA = invertArcLength( sA );
					const float uB = invertArcLength( sB );
					const float du = uB - uA;

					float pA[3]{};
					float pB[3]{};
					float vA[3]{};
					float vB[3]{};
					evalSpanPos( uA, pA );
					evalSpanPos( uB, pB );
					evalSpanVel( uA, vA );
					evalSpanVel( uB, vB );

					if ( spec.kind == kSplineRiver && spec.enforceRiverMonotonicity ) {
						if ( localSegIdx > 0u ) {
							pA[2] = riverRunningZ;
						} else {
							riverRunningZ = pA[2];
						}
						const float segXY = std::hypot( pB[0] - pA[0], pB[1] - pA[1] );
						const float maxEndZ = pA[2] - cfg_.splines.riverMinSlopeMPerM * segXY;
						if ( pB[2] > maxEndZ ) {
							pB[2] = maxEndZ;
						}
						riverRunningZ = pB[2];
					}

					SplineSegmentGpu seg{};
					seg.p0[0] = pA[0];
					seg.p0[1] = pA[1];
					seg.p0[2] = pA[2];
					seg.p1[0] = pB[0];
					seg.p1[1] = pB[1];
					seg.p1[2] = pB[2];
					seg.tangent0[0] = vA[0] * du;
					seg.tangent0[1] = vA[1] * du;
					seg.tangent1[0] = vB[0] * du;
					seg.tangent1[1] = vB[1] * du;
					seg.halfWidthM = halfW;
					seg.shoulderWidthM = shoulderW;
					seg.kind = static_cast<uint32_t>( spec.kind );

					// Analytical signed curvature & Clothoid superelevation banking at midpoint.
					const float kappaMid = pcgEvalSegmentCurvatureXY( seg, 0.5f );
					seg.bankAngleRad =
						pcgComputeSuperelevationRad( kappaMid, designSpeed, cfg_.gravityMps2, maxBankRad );

					float midX = 0.0f;
					float midY = 0.0f;
					pcgEvalSegmentXY( seg, 0.5f, midX, midY );
					const float midZ = 0.5f * ( seg.p0[2] + seg.p1[2] );
					const float terrainMidZ =
						( terrain != nullptr && terrain->valid() ) ? terrain->sampleBilinear( midX, midY ) : midZ;
					const float clearanceM = midZ - terrainMidZ;
					seg.elevationClearanceM = clearanceM;

					uint32_t curClearanceClass = kClearanceGrade;
					if ( spec.kind == kSplinePowerline ) {
						seg.bridgeOrTunnelFlags = kSplineSegFlagNoCarve;
					} else if ( spec.kind == kSplineRiver ) {
						seg.bridgeOrTunnelFlags = kSplineSegFlagRiverBed;
					} else {
						curClearanceClass = pcgClassifySplineClearance(
							clearanceM, cfg_.splines.gradeDeadbandM, cfg_.splines.bridgeClearanceThreshM,
							cfg_.splines.tunnelCoverThreshM );
						seg.bridgeOrTunnelFlags = pcgClearanceClassToFlags( curClearanceClass );
					}

					const float segArcM = std::max( 0.0f, sB - sA );
					float midDir[3]{ 0.0f, 0.0f, 0.0f };
					pcgEvalSegmentTangentXY( seg, 0.5f, midDir[0], midDir[1] );
					midDir[2] = seg.p1[2] - seg.p0[2];

					// Tunnel portal emission on entry / exit transitions.
					if ( spec.kind != kSplinePowerline && spec.kind != kSplineRiver ) {
						const bool wasTunnel = hasPrevSeg && ( prevClearanceClass == kClearanceTunnel );
						const bool isTunnel = ( curClearanceClass == kClearanceTunnel );
						if ( isTunnel && !wasTunnel ) {
							const float entryPos[3]{ seg.p0[0], seg.p0[1], seg.p0[2] };
							const PcgError ae =
								pushAnchor( entryPos, vA, kAnchorTunnelPortal, portalIdx++ );
							if ( ae != PcgErrNone ) {
								return ae;
							}
						} else if ( !isTunnel && wasTunnel ) {
							const float exitDir[3]{ -vA[0], -vA[1], -vA[2] };
							const float exitPos[3]{ seg.p0[0], seg.p0[1], seg.p0[2] };
							const PcgError ae =
								pushAnchor( exitPos, exitDir, kAnchorTunnelPortal, portalIdx++ );
							if ( ae != PcgErrNone ) {
								return ae;
							}
						}

						// Bridge pier emission along valley spans.
						const bool wasBridge = hasPrevSeg && ( prevClearanceClass == kClearanceBridge );
						const bool isBridge = ( curClearanceClass == kClearanceBridge );
						if ( isBridge ) {
							if ( !wasBridge ) {
								bridgeRunArcM = 0.0f;
								nextBridgePierArcM = cfg_.splines.bridgePierSpacingM;
								bridgeSpanEmittedPier = false;
								bridgeSpanMidPos[0] = midX;
								bridgeSpanMidPos[1] = midY;
								bridgeSpanMidPos[2] = terrainMidZ;
								bridgeSpanMidDir[0] = midDir[0];
								bridgeSpanMidDir[1] = midDir[1];
								bridgeSpanMidDir[2] = 0.0f;
							}
							const float prevBridgeArc = bridgeRunArcM;
							bridgeRunArcM += segArcM;
							if ( bridgeRunArcM >= 0.5f * nextBridgePierArcM && !bridgeSpanEmittedPier ) {
								bridgeSpanMidPos[0] = midX;
								bridgeSpanMidPos[1] = midY;
								bridgeSpanMidPos[2] = terrainMidZ;
								bridgeSpanMidDir[0] = midDir[0];
								bridgeSpanMidDir[1] = midDir[1];
								bridgeSpanMidDir[2] = 0.0f;
							}
							while ( bridgeRunArcM >= nextBridgePierArcM && segArcM > kPcgEps ) {
								const float frac =
									std::clamp( ( nextBridgePierArcM - prevBridgeArc ) / segArcM, 0.0f, 1.0f );
								float pierX = 0.0f;
								float pierY = 0.0f;
								float pierTx = 0.0f;
								float pierTy = 0.0f;
								pcgEvalSegmentXY( seg, frac, pierX, pierY );
								pcgEvalSegmentTangentXY( seg, frac, pierTx, pierTy );
								const float pierTerrainZ =
									( terrain != nullptr && terrain->valid() )
										? terrain->sampleBilinear( pierX, pierY )
										: ( seg.p0[2] + ( seg.p1[2] - seg.p0[2] ) * frac );
								const float pierPos[3]{ pierX, pierY, pierTerrainZ };
								const float pierDir[3]{ pierTx, pierTy, 0.0f };
								const PcgError ae =
									pushAnchor( pierPos, pierDir, kAnchorBridgePier, pierIdx++ );
								if ( ae != PcgErrNone ) {
									return ae;
								}
								bridgeSpanEmittedPier = true;
								nextBridgePierArcM += cfg_.splines.bridgePierSpacingM;
							}
						} else if ( wasBridge && !bridgeSpanEmittedPier && bridgeRunArcM > 1.0f ) {
							// Short bridge span still receives a centered structural support pier.
							const PcgError ae = pushAnchor( bridgeSpanMidPos, bridgeSpanMidDir,
															kAnchorBridgePier, pierIdx++ );
							if ( ae != PcgErrNone ) {
								return ae;
							}
						}
					}

					// Utility poles along powerlines.
					if ( spec.kind == kSplinePowerline ) {
						const float prevArc = cumArcM;
						const float nextArc = cumArcM + segArcM;
						while ( nextPoleArcM <= nextArc + kPcgEps && segArcM > kPcgEps ) {
							const float frac =
								std::clamp( ( nextPoleArcM - prevArc ) / segArcM, 0.0f, 1.0f );
							float px = 0.0f;
							float py = 0.0f;
							float tx = 0.0f;
							float ty = 0.0f;
							pcgEvalSegmentXY( seg, frac, px, py );
							pcgEvalSegmentTangentXY( seg, frac, tx, ty );
							const float tz = ( terrain != nullptr && terrain->valid() )
												 ? terrain->sampleBilinear( px, py )
												 : ( seg.p0[2] + ( seg.p1[2] - seg.p0[2] ) * frac );
							const float polePos[3]{ px, py, tz };
							const float poleDir[3]{ tx, ty, 0.0f };
							const PcgError ae = pushAnchor( polePos, poleDir, kAnchorPole, poleIdx++ );
							if ( ae != PcgErrNone ) {
								return ae;
							}
							nextPoleArcM += cfg_.splines.utilityPoleSpacingM;
						}
					}

					// Optional roadside lamp posts outside tunnels.
					if ( spec.emitLampPosts && ( spec.kind == kSplineRoad || spec.kind == kSplineFootpath ) &&
						 curClearanceClass != kClearanceTunnel ) {
						const float prevArc = cumArcM;
						const float nextArc = cumArcM + segArcM;
						while ( nextLampArcM <= nextArc && segArcM > kPcgEps ) {
							const float frac =
								std::clamp( ( nextLampArcM - prevArc ) / segArcM, 0.0f, 1.0f );
							float lx = 0.0f;
							float ly = 0.0f;
							float tx = 0.0f;
							float ty = 0.0f;
							pcgEvalSegmentXY( seg, frac, lx, ly );
							pcgEvalSegmentTangentXY( seg, frac, tx, ty );
							const float tLen = std::hypot( tx, ty );
							const float nLeftX = tLen > kPcgEps ? ( -ty / tLen ) : 0.0f;
							const float nLeftY = tLen > kPcgEps ? ( tx / tLen ) : 1.0f;
							const float offsetM = halfW + 0.5f * shoulderW;
							const float side = ( lampIdx % 2u == 0u ) ? 1.0f : -1.0f;
							const float lpPos[3]{ lx + side * offsetM * nLeftX,
												  ly + side * offsetM * nLeftY,
												  seg.p0[2] + ( seg.p1[2] - seg.p0[2] ) * frac };
							const float lpDir[3]{ tx, ty, 0.0f };
							const PcgError ae = pushAnchor( lpPos, lpDir, kAnchorLampPost, lampIdx++ );
							if ( ae != PcgErrNone ) {
								return ae;
							}
							nextLampArcM += cfg_.splines.lampPostSpacingM;
						}
					}

					segments_.push_back( seg );
					segmentMeta_.push_back( SegmentMeta{ spec.splineId, localSegIdx, sIdx } );
					++localSegIdx;
					cumArcM += segArcM;
					hasPrevSeg = true;
					prevClearanceClass = curClearanceClass;
				}
			}

			// Close trailing bridge / tunnel / powerline anchors at spline end.
			if ( hasPrevSeg && prevClearanceClass == kClearanceTunnel ) {
				const SplineSegmentGpu& last = segments_.back();
				const float exitDir[3]{ -last.tangent1[0], -last.tangent1[1], 0.0f };
				const PcgError ae = pushAnchor( last.p1, exitDir, kAnchorTunnelPortal, portalIdx++ );
				if ( ae != PcgErrNone ) {
					return ae;
				}
			}
			if ( hasPrevSeg && prevClearanceClass == kClearanceBridge && !bridgeSpanEmittedPier &&
				 bridgeRunArcM > 1.0f ) {
				const PcgError ae =
					pushAnchor( bridgeSpanMidPos, bridgeSpanMidDir, kAnchorBridgePier, pierIdx++ );
				if ( ae != PcgErrNone ) {
					return ae;
				}
			}
		}

		// Detect curved cubic-Hermite spline-spline intersections & emit culverts where surface paths cross rivers.
		const float tol = cfg_.splines.intersectionToleranceM;
		const uint32_t curveSub = std::clamp<uint32_t>( cfg_.terrainCarve.curveSubsteps, 4u, 16u );

		// Precompute exact conservative cubic Bezier convex-hull XY AABBs for all segments:
		// B0 = p0, B1 = p0 + t0/3, B2 = p1 - t1/3, B3 = p1 strictly enclose the entire cubic Hermite curve.
		struct SegAabb2D {
			float minX, maxX, minY, maxY;
		};
		std::vector<SegAabb2D> segAabbs( segments_.size() );
		for ( size_t idx = 0u; idx < segments_.size(); ++idx ) {
			const SplineSegmentGpu& seg = segments_[idx];
			const float b1x = seg.p0[0] + seg.tangent0[0] * ( 1.0f / 3.0f );
			const float b1y = seg.p0[1] + seg.tangent0[1] * ( 1.0f / 3.0f );
			const float b2x = seg.p1[0] - seg.tangent1[0] * ( 1.0f / 3.0f );
			const float b2y = seg.p1[1] - seg.tangent1[1] * ( 1.0f / 3.0f );
			segAabbs[idx] = SegAabb2D{
				std::min( { seg.p0[0], b1x, b2x, seg.p1[0] } ),
				std::max( { seg.p0[0], b1x, b2x, seg.p1[0] } ),
				std::min( { seg.p0[1], b1y, b2y, seg.p1[1] } ),
				std::max( { seg.p0[1], b1y, b2y, seg.p1[1] } ),
			};
		}

		// Refine (s, t) directly on exact cubic Hermite curves sA(s), sB(t) via damped 2x2 Gauss-Newton + 1D fallback.
		auto refineCurveClosest = []( const SplineSegmentGpu& sA, const SplineSegmentGpu& sB, float& s,
									  float& t, float outMidXY[2] ) noexcept -> float {
			auto evalDistSq = [&]( float cs, float ct, float& ax, float& ay, float& bx, float& by ) noexcept {
				pcgEvalSegmentXY( sA, cs, ax, ay );
				pcgEvalSegmentXY( sB, ct, bx, by );
				const float dx = ax - bx;
				const float dy = ay - by;
				return dx * dx + dy * dy;
			};
			float ax = 0.0f, ay = 0.0f, bx = 0.0f, by = 0.0f;
			float bestD2 = evalDistSq( s, t, ax, ay, bx, by );
			for ( uint32_t iter = 0u; iter < 8u && bestD2 > 1.0e-12f; ++iter ) {
				float tax = 0.0f, tay = 0.0f, tbx = 0.0f, tby = 0.0f;
				pcgEvalSegmentTangentXY( sA, s, tax, tay );
				pcgEvalSegmentTangentXY( sB, t, tbx, tby );
				const float rx = ax - bx;
				const float ry = ay - by;
				const float det = tay * tbx - tax * tby;
				bool improved = false;
				if ( std::fabs( det ) > 1.0e-9f ) {
					const float ds = ( rx * tby - ry * tbx ) / det;
					const float dt = ( tay * rx - tax * ry ) / det;
					float stepScale = 1.0f;
					for ( int ls = 0; ls < 4; ++ls ) {
						const float ns = std::clamp( s + stepScale * ds, 0.0f, 1.0f );
						const float nt = std::clamp( t + stepScale * dt, 0.0f, 1.0f );
						float nax = 0.0f, nay = 0.0f, nbx = 0.0f, nby = 0.0f;
						const float nd2 = evalDistSq( ns, nt, nax, nay, nbx, nby );
						if ( nd2 < bestD2 ) {
							s = ns;
							t = nt;
							ax = nax;
							ay = nay;
							bx = nbx;
							by = nby;
							bestD2 = nd2;
							improved = true;
							break;
						}
						stepScale *= 0.5f;
					}
				}
				if ( !improved ) {
					// 1D coordinate descent fallback for parallel/tangent grazing curves.
					const float ta2 = tax * tax + tay * tay;
					if ( ta2 > 1.0e-10f ) {
						const float ns = std::clamp( s - ( rx * tax + ry * tay ) / ta2, 0.0f, 1.0f );
						float nax = 0.0f, nay = 0.0f, nbx = 0.0f, nby = 0.0f;
						const float nd2 = evalDistSq( ns, t, nax, nay, nbx, nby );
						if ( nd2 < bestD2 ) {
							s = ns;
							ax = nax;
							ay = nay;
							bx = nbx;
							by = nby;
							bestD2 = nd2;
							improved = true;
						}
					}
					const float tb2 = tbx * tbx + tby * tby;
					if ( tb2 > 1.0e-10f ) {
						const float curRx = ax - bx;
						const float curRy = ay - by;
						const float nt = std::clamp( t + ( curRx * tbx + curRy * tby ) / tb2, 0.0f, 1.0f );
						float nax = 0.0f, nay = 0.0f, nbx = 0.0f, nby = 0.0f;
						const float nd2 = evalDistSq( s, nt, nax, nay, nbx, nby );
						if ( nd2 < bestD2 ) {
							t = nt;
							ax = nax;
							ay = nay;
							bx = nbx;
							by = nby;
							bestD2 = nd2;
							improved = true;
						}
					}
				}
				if ( !improved ) {
					break;
				}
			}
			outMidXY[0] = 0.5f * ( ax + bx );
			outMidXY[1] = 0.5f * ( ay + by );
			return std::sqrt( bestD2 );
		};

		uint32_t culvertIdx = 0u;
		std::array<std::array<float, 3>, 17> polyA{};
		std::array<std::array<float, 3>, 17> polyB{};

		for ( uint32_t i = 0u; i < segments_.size(); ++i ) {
			for ( uint32_t j = i + 1u; j < segments_.size(); ++j ) {
				const SegmentMeta& mA = segmentMeta_[i];
				const SegmentMeta& mB = segmentMeta_[j];
				if ( mA.splineIndex == mB.splineIndex ) {
					const uint32_t diff = mB.localIndex > mA.localIndex ? ( mB.localIndex - mA.localIndex )
																		: ( mA.localIndex - mB.localIndex );
					if ( diff < 3u ) {
						continue;
					}
				}
				const SegAabb2D& bbA = segAabbs[i];
				const SegAabb2D& bbB = segAabbs[j];
				if ( bbA.maxX + tol < bbB.minX || bbB.maxX + tol < bbA.minX ||
					 bbA.maxY + tol < bbB.minY || bbB.maxY + tol < bbA.minY ) {
					continue;
				}

				const SplineSegmentGpu& sA = segments_[i];
				const SplineSegmentGpu& sB = segments_[j];
				const float invSub = 1.0f / static_cast<float>( curveSub );
				for ( uint32_t k = 0u; k <= curveSub; ++k ) {
					const float u = static_cast<float>( k ) * invSub;
					pcgEvalSegmentXY( sA, u, polyA[k][0], polyA[k][1] );
					polyA[k][2] = sA.p0[2] + ( sA.p1[2] - sA.p0[2] ) * u;
					pcgEvalSegmentXY( sB, u, polyB[k][0], polyB[k][1] );
					polyB[k][2] = sB.p0[2] + ( sB.p1[2] - sB.p0[2] ) * u;
				}

				// Check all overlapping sub-chords so curved crossings (even double U-bend crossings!) are caught.
				for ( uint32_t ia = 0u; ia < curveSub; ++ia ) {
					const float chordLenA = std::hypot( polyA[ia + 1u][0] - polyA[ia][0],
														polyA[ia + 1u][1] - polyA[ia][1] );
					const float padA = tol + 0.25f * chordLenA;
					const float minAx = std::min( polyA[ia][0], polyA[ia + 1u][0] ) - padA;
					const float maxAx = std::max( polyA[ia][0], polyA[ia + 1u][0] ) + padA;
					const float minAy = std::min( polyA[ia][1], polyA[ia + 1u][1] ) - padA;
					const float maxAy = std::max( polyA[ia][1], polyA[ia + 1u][1] ) + padA;
					for ( uint32_t ib = 0u; ib < curveSub; ++ib ) {
						const float chordLenB = std::hypot( polyB[ib + 1u][0] - polyB[ib][0],
															polyB[ib + 1u][1] - polyB[ib][1] );
						const float padB = 0.25f * chordLenB;
						const float minBx = std::min( polyB[ib][0], polyB[ib + 1u][0] ) - padB;
						const float maxBx = std::max( polyB[ib][0], polyB[ib + 1u][0] ) + padB;
						const float minBy = std::min( polyB[ib][1], polyB[ib + 1u][1] ) - padB;
						const float maxBy = std::max( polyB[ib][1], polyB[ib + 1u][1] ) + padB;
						if ( maxAx < minBx || maxBx < minAx || maxAy < minBy || maxBy < minAy ) {
							continue;
						}

						float ls = 0.0f;
						float lt = 0.0f;
						float chordMid[2]{ 0.0f, 0.0f };
						const float chordDist = segmentClosest2D( polyA[ia].data(), polyA[ia + 1u].data(),
																  polyB[ib].data(), polyB[ib + 1u].data(), ls, lt,
																  chordMid );
						// Allow slack for curve sagitta before exact Hermite refinement.
						if ( chordDist > padA + padB ) {
							continue;
						}

						float s = ( static_cast<float>( ia ) + ls ) * invSub;
						float t = ( static_cast<float>( ib ) + lt ) * invSub;
						float midXY[2]{ 0.0f, 0.0f };
						const float dist = refineCurveClosest( sA, sB, s, t, midXY );
						if ( dist > tol ) {
							continue;
						}

						segments_[i].bridgeOrTunnelFlags |= kSplineSegFlagIntersection;
						segments_[j].bridgeOrTunnelFlags |= kSplineSegFlagIntersection;

						const float zA = sA.p0[2] + ( sA.p1[2] - sA.p0[2] ) * s;
						const float zB = sB.p0[2] + ( sB.p1[2] - sB.p0[2] ) * t;
						const float mergeRadius =
							std::max( 2.0f * tol, sA.halfWidthM + sB.halfWidthM );

						bool duplicate = false;
						for ( const auto& existing : intersections_ ) {
							const bool samePair =
								( existing.splineIdA == mA.splineId && existing.splineIdB == mB.splineId ) ||
								( existing.splineIdA == mB.splineId && existing.splineIdB == mA.splineId );
							if ( samePair &&
								 std::hypot( existing.worldPos[0] - midXY[0], existing.worldPos[1] - midXY[1] ) <=
									 mergeRadius ) {
								duplicate = true;
								break;
							}
						}
						if ( duplicate ) {
							continue;
						}
						if ( intersections_.size() >= cfg_.splines.maxIntersections ) {
							return PcgErrCapacityExceeded;
						}

						SplineIntersection inter{};
						inter.worldPos[0] = midXY[0];
						inter.worldPos[1] = midXY[1];
						inter.worldPos[2] = 0.5f * ( zA + zB );
						inter.splineIdA = mA.splineId;
						inter.splineIdB = mB.splineId;
						inter.segmentIndexA = i;
						inter.segmentIndexB = j;
						inter.kindA = sA.kind;
						inter.kindB = sB.kind;
						intersections_.push_back( inter );

						// Emit culvert where an on-grade road/rail/footpath crosses a river.
						const bool aRiver = ( sA.kind == kSplineRiver );
						const bool bRiver = ( sB.kind == kSplineRiver );
						if ( aRiver != bRiver ) {
							const SplineSegmentGpu& other = aRiver ? sB : sA;
							const SplineSegmentGpu& river = aRiver ? sA : sB;
							const float riverParam = aRiver ? s : t;
							const bool otherIsSurface =
								( other.kind == kSplineRoad || other.kind == kSplineRailway ||
								  other.kind == kSplineFootpath ) &&
								( ( other.bridgeOrTunnelFlags &
									( kSplineSegFlagBridge | kSplineSegFlagTunnel ) ) == 0u );
							if ( otherIsSurface ) {
								float rtx = 0.0f;
								float rty = 0.0f;
								pcgEvalSegmentTangentXY( river, riverParam, rtx, rty );
								const float dir[3]{ rtx, rty, 0.0f };
								const PcgError ae =
									pushAnchor( inter.worldPos, dir, kAnchorCulvert, culvertIdx++ );
								if ( ae != PcgErrNone ) {
									return ae;
								}
							}
						}
					}
				}
			}
		}

		return PcgErrNone;
	}

	[[nodiscard]] std::span<const SplineSegmentGpu> segments() const noexcept { return segments_; }
	[[nodiscard]] std::span<const SplineAnchorPoint> anchors() const noexcept { return anchors_; }
	[[nodiscard]] std::span<const SplineIntersection> intersections() const noexcept {
		return intersections_;
	}

	[[nodiscard]] PcgError carveHeightfieldCpu( const TerrainHeightField& natural,
												TerrainHeightField& outCarved,
												std::vector<float>& outCorridorMask,
												const TerrainCarveUniforms& uniforms ) const {
		if ( !isEnabled() ) {
			return PcgErrDisabled;
		}
		if ( !natural.valid() || uniforms.gridDim[0] != natural.dimX || uniforms.gridDim[1] != natural.dimY ) {
			return PcgErrInvalidInput;
		}
		if ( natural.dimX > cfg_.terrainCarve.maxGridDim || natural.dimY > cfg_.terrainCarve.maxGridDim ) {
			return PcgErrCapacityExceeded;
		}

		const size_t totalCells = static_cast<size_t>( natural.dimX ) * static_cast<size_t>( natural.dimY );
		// Support aliased in-place carving (&natural == &outCarved) without pre-clearing input heights.
		if ( &natural != &outCarved ) {
			outCarved.allocate( natural.originXY[0], natural.originXY[1], natural.spanM[0], natural.spanM[1],
								natural.dimX, natural.dimY, 0.0f );
		}
		outCorridorMask.assign( totalCells, 0.0f );

		TerrainCarveUniforms safeU = uniforms;
		safeU.segmentCount = std::min<uint32_t>( uniforms.segmentCount,
												 static_cast<uint32_t>( segments_.size() ) );
		const SplineSegmentGpu* segPtr = segments_.empty() ? nullptr : segments_.data();

		for ( uint32_t gy = 0u; gy < natural.dimY; ++gy ) {
			for ( uint32_t gx = 0u; gx < natural.dimX; ++gx ) {
				const size_t idx =
					static_cast<size_t>( gy ) * static_cast<size_t>( natural.dimX ) + static_cast<size_t>( gx );
				const float naturalZ = natural.heightsM[idx];
				float worldX = 0.0f;
				float worldY = 0.0f;
				pcgGridCellCenterXY( gx, gy, safeU, worldX, worldY );
				float mask01 = 0.0f;
				outCarved.heightsM[idx] = pcgEvaluateTerrainCarveAtXY(
					worldX, worldY, naturalZ, segPtr, safeU, mask01 );
				outCorridorMask[idx] = mask01;
			}
		}
		return PcgErrNone;
	}

	[[nodiscard]] PcgError computeSlopeAndFlowMaskCpu( const TerrainHeightField& carved,
													   std::span<const float> corridorMask,
													   std::vector<TerrainSlopeFlowSample>& outSamples,
													   const TerrainCarveUniforms& uniforms ) const {
		if ( !isEnabled() ) {
			return PcgErrDisabled;
		}
		const size_t totalCells = static_cast<size_t>( carved.dimX ) * static_cast<size_t>( carved.dimY );
		if ( !carved.valid() || corridorMask.size() != totalCells || uniforms.gridDim[0] != carved.dimX ||
			 uniforms.gridDim[1] != carved.dimY ) {
			return PcgErrInvalidInput;
		}
		outSamples.resize( totalCells );
		for ( uint32_t gy = 0u; gy < carved.dimY; ++gy ) {
			for ( uint32_t gx = 0u; gx < carved.dimX; ++gx ) {
				const size_t idx =
					static_cast<size_t>( gy ) * static_cast<size_t>( carved.dimX ) + static_cast<size_t>( gx );
				outSamples[idx] = pcgEvaluateSlopeAndFlowCell( gx, gy, carved.heightsM.data(),
															   corridorMask.data(), uniforms );
			}
		}
		return PcgErrNone;
	}
};

// ============================================================================
// 4. WaveFunctionCollapse3D — Deterministic Seeded 3D WFC Solver (MAC + AC-3)
// ============================================================================

struct WfcPinConstraint {
	uint32_t x = 0u;
	uint32_t y = 0u;
	uint32_t z = 0u;
	uint32_t allowedIndexMask = 0xFFFFFFFFu;
};

struct WfcSolveResult {
	PcgError error = PcgErrNone;
	uint32_t dimX = 0u;
	uint32_t dimY = 0u;
	uint32_t dimZ = 0u;
	uint32_t collapsedCells = 0u;
	uint32_t backtracks = 0u;
	uint32_t propagations = 0u;
	size_t peakDecisionStackBytes = 0u;
	size_t peakTrailBytes = 0u;
	std::vector<uint32_t> gridTileIndices{};
	std::vector<uint32_t> gridTileIds{};

	[[nodiscard]] uint32_t tileIdAt( uint32_t x, uint32_t y, uint32_t z ) const noexcept {
		return gridTileIds[( static_cast<size_t>( z ) * dimY + y ) * dimX + x];
	}

	[[nodiscard]] uint32_t tileIndexAt( uint32_t x, uint32_t y, uint32_t z ) const noexcept {
		return gridTileIndices[( static_cast<size_t>( z ) * dimY + y ) * dimX + x];
	}
};

class WaveFunctionCollapse3D {
	WorldPcgAndSplineGraphConfig cfg_{};
	bool initialized_ = false;

	struct WfcTrailEntry {
		uint32_t cell = 0u;
		uint32_t prevMask = 0u;
	};

	struct BacktrackFrame {
		uint32_t cellIndex = 0u;
		uint32_t chosenTile = 0u;
		uint32_t remainingMask = 0u;
		uint32_t trailMark = 0u;
	};

	static constexpr int kDx[6] = { 1, -1, 0, 0, 0, 0 };
	static constexpr int kDy[6] = { 0, 0, 1, -1, 0, 0 };
	static constexpr int kDz[6] = { 0, 0, 0, 0, 1, -1 };

	[[nodiscard]] static uint32_t rawRuleMask( const WfcTileRule& r, uint32_t dir ) noexcept {
		switch ( dir ) {
			case 0u:
				return r.socketMaskPosX;
			case 1u:
				return r.socketMaskNegX;
			case 2u:
				return r.socketMaskPosY;
			case 3u:
				return r.socketMaskNegY;
			case 4u:
				return r.socketMaskPosZ;
			case 5u:
				return r.socketMaskNegZ;
			default:
				return 0u;
		}
	}

	// Builds mutually consistent 6-face compatibility bitmasks (a allows b on d iff b allows a on opp(d)).
	static void buildMutualCompat( std::span<const WfcTileRule> rules,
								   std::array<std::array<uint32_t, 6>, kWfcMaxBitmaskTiles>& outCompat ) noexcept {
		for ( auto& row : outCompat ) {
			row.fill( 0u );
		}
		const uint32_t n = static_cast<uint32_t>( rules.size() );
		const uint32_t validBits = ( n >= 32u ) ? 0xFFFFFFFFu : ( ( 1u << n ) - 1u );
		for ( uint32_t a = 0u; a < n; ++a ) {
			for ( uint32_t d = 0u; d < 6u; ++d ) {
				const uint32_t opp = d ^ 1u;
				const uint32_t rawA = rawRuleMask( rules[a], d ) & validBits;
				uint32_t mutual = 0u;
				for ( uint32_t b = 0u; b < n; ++b ) {
					if ( ( ( rawA >> b ) & 1u ) != 0u &&
						 ( ( rawRuleMask( rules[b], opp ) >> a ) & 1u ) != 0u ) {
						mutual |= ( 1u << b );
					}
				}
				outCompat[a][d] = mutual;
			}
		}
	}

public:
	WaveFunctionCollapse3D() noexcept = default;

	void initialize( const WorldPcgAndSplineGraphConfig& cfg ) noexcept {
		cfg_ = cfg;
		initialized_ = cfg.enabled;
	}

	[[nodiscard]] bool isEnabled() const noexcept { return initialized_ && cfg_.enabled; }
	[[nodiscard]] size_t allocatedBytes() const noexcept { return 0u; }

	[[nodiscard]] WfcSolveResult solve( uint32_t dimX, uint32_t dimY, uint32_t dimZ,
										std::span<const WfcTileRule> rules, uint64_t seed,
										std::span<const WfcPinConstraint> pins = {} ) const {
		WfcSolveResult res{};
		res.dimX = dimX;
		res.dimY = dimY;
		res.dimZ = dimZ;

		if ( !isEnabled() ) {
			res.error = PcgErrDisabled;
			return res;
		}
		if ( dimX == 0u || dimY == 0u || dimZ == 0u || rules.empty() || rules.size() > kWfcMaxBitmaskTiles ) {
			res.error = PcgErrInvalidInput;
			return res;
		}
		if ( dimX > cfg_.wfc.maxGridX || dimY > cfg_.wfc.maxGridY || dimZ > cfg_.wfc.maxGridZ ) {
			res.error = PcgErrCapacityExceeded;
			return res;
		}
		const uint64_t totalCells64 =
			static_cast<uint64_t>( dimX ) * static_cast<uint64_t>( dimY ) * static_cast<uint64_t>( dimZ );
		if ( totalCells64 > static_cast<uint64_t>( cfg_.wfc.maxTotalCells ) ) {
			res.error = PcgErrCapacityExceeded;
			return res;
		}
		const uint32_t totalCells = static_cast<uint32_t>( totalCells64 );
		const uint32_t numTiles = static_cast<uint32_t>( rules.size() );

		std::array<double, kWfcMaxBitmaskTiles> weights{};
		std::array<double, kWfcMaxBitmaskTiles> wLogW{};
		for ( uint32_t t = 0u; t < numTiles; ++t ) {
			if ( !std::isfinite( rules[t].weight ) || rules[t].weight <= 0.0f ) {
				res.error = PcgErrInvalidInput;
				return res;
			}
			const double w = static_cast<double>( rules[t].weight );
			weights[t] = w;
			wLogW[t] = w * std::log( w );
		}

		std::array<std::array<uint32_t, 6>, kWfcMaxBitmaskTiles> compat{};
		buildMutualCompat( rules, compat );

		auto cellIndex = [&]( uint32_t x, uint32_t y, uint32_t z ) noexcept -> uint32_t {
			return ( z * dimY + y ) * dimX + x;
		};

		// Initialize per-cell bitmasks respecting [minZLayer, maxZLayer].
		std::vector<uint32_t> domains( totalCells, 0u );
		for ( uint32_t z = 0u; z < dimZ; ++z ) {
			uint32_t layerMask = 0u;
			for ( uint32_t t = 0u; t < numTiles; ++t ) {
				if ( z >= rules[t].minZLayer && z <= rules[t].maxZLayer ) {
					layerMask |= ( 1u << t );
				}
			}
			for ( uint32_t y = 0u; y < dimY; ++y ) {
				for ( uint32_t x = 0u; x < dimX; ++x ) {
					domains[cellIndex( x, y, z )] = layerMask;
				}
			}
		}

		// Apply optional user-pinned cell constraints.
		const uint32_t validBits = ( numTiles >= 32u ) ? 0xFFFFFFFFu : ( ( 1u << numTiles ) - 1u );
		for ( const auto& pin : pins ) {
			if ( pin.x >= dimX || pin.y >= dimY || pin.z >= dimZ ) {
				res.error = PcgErrInvalidInput;
				return res;
			}
			const uint32_t idx = cellIndex( pin.x, pin.y, pin.z );
			domains[idx] &= ( pin.allowedIndexMask & validBits );
		}

		// Pre-allocated AC-3 circular propagation queue & compact O(cells * tiles) undo trail.
		std::vector<uint32_t> queue( totalCells, 0u );
		std::vector<uint8_t> inQueue( totalCells, 0u );
		std::vector<WfcTrailEntry> trail{};
		trail.reserve( static_cast<size_t>( totalCells ) * std::min<size_t>( numTiles, 4u ) );
		std::vector<BacktrackFrame> backtrackStack{};
		backtrackStack.reserve( totalCells );
		size_t peakTrailEntries = 0u;
		size_t peakStackFrames = 0u;

		auto recordDomainChange = [&]( uint32_t cell, uint32_t newMask ) {
			const uint32_t oldMask = domains[cell];
			if ( newMask != oldMask ) {
				trail.push_back( WfcTrailEntry{ cell, oldMask } );
				domains[cell] = newMask;
				if ( trail.size() > peakTrailEntries ) {
					peakTrailEntries = trail.size();
				}
			}
		};

		auto unwindTrailTo = [&]( uint32_t mark ) noexcept {
			while ( trail.size() > static_cast<size_t>( mark ) ) {
				const WfcTrailEntry entry = trail.back();
				trail.pop_back();
				domains[entry.cell] = entry.prevMask;
			}
		};

		auto finalizePeakMemory = [&]() noexcept {
			res.peakDecisionStackBytes = peakStackFrames * sizeof( BacktrackFrame );
			res.peakTrailBytes = peakTrailEntries * sizeof( WfcTrailEntry );
		};

		auto propagateAc3 = [&]( std::span<const uint32_t> seedCells, bool& outPropLimitHit,
								 bool recordTrail ) -> bool {
			outPropLimitHit = false;
			std::fill( inQueue.begin(), inQueue.end(), static_cast<uint8_t>( 0u ) );
			uint32_t head = 0u;
			uint32_t tail = 0u;
			uint32_t count = 0u;

			auto enqueue = [&]( uint32_t c ) noexcept {
				if ( inQueue[c] == 0u ) {
					inQueue[c] = 1u;
					queue[tail] = c;
					tail = ( tail + 1u == totalCells ) ? 0u : ( tail + 1u );
					++count;
				}
			};

			for ( uint32_t c : seedCells ) {
				if ( domains[c] == 0u ) {
					return false;
				}
				enqueue( c );
			}

			while ( count > 0u ) {
				const uint32_t u = queue[head];
				head = ( head + 1u == totalCells ) ? 0u : ( head + 1u );
				--count;
				inQueue[u] = 0u;

				const uint32_t maskU = domains[u];
				if ( maskU == 0u ) {
					return false;
				}

				++res.propagations;
				if ( res.propagations > cfg_.wfc.maxPropagations ) {
					outPropLimitHit = true;
					return false;
				}

				const uint32_t ux = u % dimX;
				const uint32_t remYZ = u / dimX;
				const uint32_t uy = remYZ % dimY;
				const uint32_t uz = remYZ / dimY;

				for ( uint32_t d = 0u; d < 6u; ++d ) {
					const int nx = static_cast<int>( ux ) + kDx[d];
					const int ny = static_cast<int>( uy ) + kDy[d];
					const int nz = static_cast<int>( uz ) + kDz[d];
					if ( nx < 0 || ny < 0 || nz < 0 || nx >= static_cast<int>( dimX ) ||
						 ny >= static_cast<int>( dimY ) || nz >= static_cast<int>( dimZ ) ) {
						continue;
					}
					const uint32_t v =
						cellIndex( static_cast<uint32_t>( nx ), static_cast<uint32_t>( ny ),
								   static_cast<uint32_t>( nz ) );
					uint32_t supportedAtV = 0u;
					uint32_t rem = maskU;
					while ( rem != 0u ) {
						const uint32_t t = static_cast<uint32_t>( std::countr_zero( rem ) );
						supportedAtV |= compat[t][d];
						rem &= ( rem - 1u );
					}

					const uint32_t nextV = domains[v] & supportedAtV;
					if ( nextV != domains[v] ) {
						if ( nextV == 0u ) {
							return false;
						}
						if ( recordTrail ) {
							recordDomainChange( v, nextV );
						} else {
							domains[v] = nextV;
						}
						enqueue( v );
					}
				}
			}
			return true;
		};

		// Initial global AC-3 arc consistency pass.
		std::vector<uint32_t> allSeeds( totalCells );
		for ( uint32_t c = 0u; c < totalCells; ++c ) {
			allSeeds[c] = c;
		}
		bool propLimitHit = false;
		if ( !propagateAc3( allSeeds, propLimitHit, false ) ) {
			finalizePeakMemory();
			res.error = propLimitHit ? PcgErrPropagationLimit : PcgErrUnsatisfiable;
			return res;
		}

		// Maintaining Arc Consistency (MAC) loop with minimum Shannon entropy & compact undo-trail backtracking.
		uint64_t rngStream = 1ull;
		uint64_t decisionStep = 0ull;

		for ( ;; ) {
			// Select uncollapsed cell with strictly minimum Shannon entropy (+ deterministic jitter).
			uint32_t bestCell = kPcgInvalidId;
			double bestEntropy = std::numeric_limits<double>::infinity();
			uint32_t collapsed = 0u;

			for ( uint32_t c = 0u; c < totalCells; ++c ) {
				const uint32_t m = domains[c];
				const uint32_t pc = static_cast<uint32_t>( std::popcount( m ) );
				if ( pc == 0u ) {
					finalizePeakMemory();
					res.error = PcgErrUnsatisfiable;
					return res;
				}
				if ( pc == 1u ) {
					++collapsed;
					continue;
				}

				double sumW = 0.0;
				double sumWLogW = 0.0;
				uint32_t rem = m;
				while ( rem != 0u ) {
					const uint32_t t = static_cast<uint32_t>( std::countr_zero( rem ) );
					sumW += weights[t];
					sumWLogW += wLogW[t];
					rem &= ( rem - 1u );
				}
				const double shannonH = std::log( sumW ) - ( sumWLogW / sumW );
				const double jitter =
					static_cast<double>( cfg_.wfc.entropyTieJitter ) *
					static_cast<double>( pcgHashToUnitFloat(
						pcgHash32( seed, ( decisionStep << 24u ) ^ static_cast<uint64_t>( c ) ) ) );
				const double score = shannonH + jitter;
				if ( score < bestEntropy ) {
					bestEntropy = score;
					bestCell = c;
				}
			}

			if ( bestCell == kPcgInvalidId ) {
				finalizePeakMemory();
				res.collapsedCells = collapsed;
				res.gridTileIndices.resize( totalCells );
				res.gridTileIds.resize( totalCells );
				for ( uint32_t c = 0u; c < totalCells; ++c ) {
					const uint32_t t = static_cast<uint32_t>( std::countr_zero( domains[c] ) );
					res.gridTileIndices[c] = t;
					res.gridTileIds[c] = rules[t].tileId;
				}
				res.error = PcgErrNone;
				return res;
			}

			++decisionStep;

			// Weighted deterministic tile selection from domains[bestCell].
			const uint32_t cellMask = domains[bestCell];
			double totalW = 0.0;
			uint32_t rem = cellMask;
			while ( rem != 0u ) {
				const uint32_t t = static_cast<uint32_t>( std::countr_zero( rem ) );
				totalW += weights[t];
				rem &= ( rem - 1u );
			}
			const double pick =
				static_cast<double>( pcgHashToUnitFloat( pcgHash32( seed, rngStream++ ) ) ) * totalW;
			uint32_t chosenTile = static_cast<uint32_t>( std::countr_zero( cellMask ) );
			double accW = 0.0;
			rem = cellMask;
			while ( rem != 0u ) {
				const uint32_t t = static_cast<uint32_t>( std::countr_zero( rem ) );
				accW += weights[t];
				chosenTile = t;
				if ( pick < accW ) {
					break;
				}
				rem &= ( rem - 1u );
			}

			const uint32_t trailMark = static_cast<uint32_t>( trail.size() );
			const uint32_t altMask = cellMask & ~( 1u << chosenTile );
			if ( altMask != 0u ) {
				backtrackStack.push_back( BacktrackFrame{ bestCell, chosenTile, altMask, trailMark } );
				if ( backtrackStack.size() > peakStackFrames ) {
					peakStackFrames = backtrackStack.size();
				}
			}

			recordDomainChange( bestCell, ( 1u << chosenTile ) );
			std::array<uint32_t, 1> singleSeed{ bestCell };
			bool ok = propagateAc3( singleSeed, propLimitHit, true );

			while ( !ok ) {
				if ( propLimitHit ) {
					finalizePeakMemory();
					res.error = PcgErrPropagationLimit;
					return res;
				}
				++res.backtracks;
				if ( res.backtracks > cfg_.wfc.maxBacktracks ) {
					finalizePeakMemory();
					res.error = PcgErrBacktrackLimit;
					return res;
				}
				if ( backtrackStack.empty() ) {
					finalizePeakMemory();
					res.error = PcgErrUnsatisfiable;
					return res;
				}

				const BacktrackFrame frame = backtrackStack.back();
				backtrackStack.pop_back();
				unwindTrailTo( frame.trailMark );
				recordDomainChange( frame.cellIndex, frame.remainingMask );
				singleSeed[0] = frame.cellIndex;
				ok = propagateAc3( singleSeed, propLimitHit, true );
			}
		}
	}

	// Independent verifier checking 100% of 6-neighbor adjacency rules & Z-layer bounds.
	[[nodiscard]] static bool verifySolution( const WfcSolveResult& res,
											  std::span<const WfcTileRule> rules,
											  uint32_t* outCheckedPairs = nullptr ) noexcept {
		if ( outCheckedPairs != nullptr ) {
			*outCheckedPairs = 0u;
		}
		if ( res.error != PcgErrNone || res.dimX == 0u || res.dimY == 0u || res.dimZ == 0u || rules.empty() ||
			 rules.size() > kWfcMaxBitmaskTiles ) {
			return false;
		}
		const uint64_t total64 =
			static_cast<uint64_t>( res.dimX ) * static_cast<uint64_t>( res.dimY ) * static_cast<uint64_t>( res.dimZ );
		if ( total64 == 0ull || res.gridTileIndices.size() != total64 || res.gridTileIds.size() != total64 ) {
			return false;
		}

		std::array<std::array<uint32_t, 6>, kWfcMaxBitmaskTiles> compat{};
		buildMutualCompat( rules, compat );

		uint32_t pairs = 0u;
		for ( uint32_t z = 0u; z < res.dimZ; ++z ) {
			for ( uint32_t y = 0u; y < res.dimY; ++y ) {
				for ( uint32_t x = 0u; x < res.dimX; ++x ) {
					const uint32_t a = res.tileIndexAt( x, y, z );
					if ( a >= rules.size() || res.tileIdAt( x, y, z ) != rules[a].tileId ) {
						return false;
					}
					if ( z < rules[a].minZLayer || z > rules[a].maxZLayer ) {
						return false;
					}
					if ( x + 1u < res.dimX ) {
						const uint32_t b = res.tileIndexAt( x + 1u, y, z );
						if ( ( ( compat[a][0] >> b ) & 1u ) == 0u ) {
							return false;
						}
						++pairs;
					}
					if ( y + 1u < res.dimY ) {
						const uint32_t b = res.tileIndexAt( x, y + 1u, z );
						if ( ( ( compat[a][2] >> b ) & 1u ) == 0u ) {
							return false;
						}
						++pairs;
					}
					if ( z + 1u < res.dimZ ) {
						const uint32_t b = res.tileIndexAt( x, y, z + 1u );
						if ( ( ( compat[a][4] >> b ) & 1u ) == 0u ) {
							return false;
						}
						++pairs;
					}
				}
			}
		}
		if ( outCheckedPairs != nullptr ) {
			*outCheckedPairs = pairs;
		}
		return true;
	}
};

// ============================================================================
// 5. CityBlockPcgSubdivider — OBB Recursive Lot Subdivision & Zoning Grammar
// ============================================================================

struct CityBlockObb {
	float centerXY[2]{ 0.0f, 0.0f };
	float axisU[2]{ 1.0f, 0.0f };
	float axisV[2]{ 0.0f, 1.0f };
	float halfExtentU = 40.0f;
	float halfExtentV = 30.0f;
	uint32_t streetEdgeMask = kBlockEdgeAll;
	uint32_t blockId = 0u;

	[[nodiscard]] static CityBlockObb makeAxisAligned( float minX, float minY, float maxX, float maxY,
													   uint32_t edgeMask = kBlockEdgeAll,
													   uint32_t id = 0u ) noexcept {
		CityBlockObb b{};
		b.centerXY[0] = 0.5f * ( minX + maxX );
		b.centerXY[1] = 0.5f * ( minY + maxY );
		b.axisU[0] = 1.0f;
		b.axisU[1] = 0.0f;
		b.axisV[0] = 0.0f;
		b.axisV[1] = 1.0f;
		b.halfExtentU = 0.5f * ( maxX - minX );
		b.halfExtentV = 0.5f * ( maxY - minY );
		b.streetEdgeMask = edgeMask;
		b.blockId = id;
		return b;
	}

	[[nodiscard]] static CityBlockObb makeOriented( float centerX, float centerY, float widthU, float depthV,
													float yawRad, uint32_t edgeMask = kBlockEdgeAll,
													uint32_t id = 0u ) noexcept {
		CityBlockObb b{};
		b.centerXY[0] = centerX;
		b.centerXY[1] = centerY;
		const float c = std::cos( yawRad );
		const float s = std::sin( yawRad );
		b.axisU[0] = c;
		b.axisU[1] = s;
		b.axisV[0] = -s;
		b.axisV[1] = c;
		b.halfExtentU = 0.5f * widthU;
		b.halfExtentV = 0.5f * depthV;
		b.streetEdgeMask = edgeMask;
		b.blockId = id;
		return b;
	}

	[[nodiscard]] float totalAreaM2() const noexcept {
		return ( 2.0f * halfExtentU ) * ( 2.0f * halfExtentV );
	}
};

struct CityBlockSubdivisionResult {
	PcgError error = PcgErrNone;
	CityBlockObb obb{};
	std::vector<CityLotParcel> parcels{};
	float totalParcelAreaM2 = 0.0f;
};

class CityBlockPcgSubdivider {
	WorldPcgAndSplineGraphConfig cfg_{};
	bool initialized_ = false;

	struct SubRect {
		float u0 = 0.0f;
		float v0 = 0.0f;
		float u1 = 0.0f;
		float v1 = 0.0f;
		uint32_t edgeMask = kBlockEdgeNone;
		uint32_t depth = 0u;
		uint64_t nodeKey = 1ull;

		[[nodiscard]] float widthU() const noexcept { return u1 - u0; }
		[[nodiscard]] float widthV() const noexcept { return v1 - v0; }
		[[nodiscard]] float area() const noexcept { return widthU() * widthV(); }
	};

	[[nodiscard]] bool canSplitAxis( const SubRect& r, bool splitAlongU, float& outAlphaLo,
									 float& outAlphaHi ) const noexcept {
		const uint32_t mask0 = splitAlongU ? ( r.edgeMask & ~kBlockEdgePosU ) : ( r.edgeMask & ~kBlockEdgePosV );
		const uint32_t mask1 = splitAlongU ? ( r.edgeMask & ~kBlockEdgeNegU ) : ( r.edgeMask & ~kBlockEdgeNegV );
		// Street-frontage invariant: NEVER create a landlocked child parcel!
		if ( mask0 == kBlockEdgeNone || mask1 == kBlockEdgeNone ) {
			return false;
		}

		const float span = splitAlongU ? r.widthU() : r.widthV();
		const float ortho = splitAlongU ? r.widthV() : r.widthU();
		if ( span <= kPcgEps || ortho <= kPcgEps ) {
			return false;
		}

		auto minSpanForChild = [&]( uint32_t m ) noexcept -> float {
			const bool hasFrontAlongSplit =
				splitAlongU ? ( ( m & ( kBlockEdgeNegV | kBlockEdgePosV ) ) != 0u )
							: ( ( m & ( kBlockEdgeNegU | kBlockEdgePosU ) ) != 0u );
			const bool hasDepthAlongSplit =
				splitAlongU ? ( ( m & ( kBlockEdgeNegU | kBlockEdgePosU ) ) != 0u )
							: ( ( m & ( kBlockEdgeNegV | kBlockEdgePosV ) ) != 0u );
			float req = 0.0f;
			if ( hasFrontAlongSplit ) {
				req = std::max( req, cfg_.cityBlock.minFrontageWidthM );
			}
			if ( hasDepthAlongSplit ) {
				req = std::max( req, cfg_.cityBlock.minLotDepthM );
			}
			req = std::max( req, cfg_.cityBlock.minLotAreaM2 / ortho );
			return req;
		};

		const float min0 = minSpanForChild( mask0 );
		const float min1 = minSpanForChild( mask1 );
		if ( min0 + min1 > span ) {
			return false;
		}

		const float lo = std::max( cfg_.cityBlock.splitRatioMin, min0 / span );
		const float hi = std::min( cfg_.cityBlock.splitRatioMax, 1.0f - ( min1 / span ) );
		if ( lo > hi ) {
			return false;
		}
		outAlphaLo = std::clamp( lo, 0.05f, 0.95f );
		outAlphaHi = std::clamp( hi, 0.05f, 0.95f );
		return true;
	}

	[[nodiscard]] float heightLimitForZone( ZoningKind zone ) const noexcept {
		switch ( zone ) {
			case kZonePlaza:
				return cfg_.cityBlock.plazaHeightLimitM;
			case kZoneResidential:
				return cfg_.cityBlock.residentialHeightLimitM;
			case kZoneCivic:
				return cfg_.cityBlock.civicHeightLimitM;
			case kZoneIndustrial:
				return cfg_.cityBlock.industrialHeightLimitM;
			case kZonePark:
				return cfg_.cityBlock.parkHeightLimitM;
		}
		return cfg_.cityBlock.residentialHeightLimitM;
	}

public:
	CityBlockPcgSubdivider() noexcept = default;

	void initialize( const WorldPcgAndSplineGraphConfig& cfg ) noexcept {
		cfg_ = cfg;
		initialized_ = cfg.enabled;
	}

	[[nodiscard]] bool isEnabled() const noexcept { return initialized_ && cfg_.enabled; }
	[[nodiscard]] size_t allocatedBytes() const noexcept { return 0u; }

	// Projects parcel OBB corners into world XY: [0]=BL, [1]=BR, [2]=TR, [3]=TL.
	static void parcelWorldCorners( const CityBlockObb& obb, const CityLotParcel& parcel,
									float outCornersXY[4][2] ) noexcept {
		const float uVals[4]{ parcel.minXY[0], parcel.maxXY[0], parcel.maxXY[0], parcel.minXY[0] };
		const float vVals[4]{ parcel.minXY[1], parcel.minXY[1], parcel.maxXY[1], parcel.maxXY[1] };
		for ( int i = 0; i < 4; ++i ) {
			outCornersXY[i][0] = uVals[i] * obb.axisU[0] + vVals[i] * obb.axisV[0];
			outCornersXY[i][1] = uVals[i] * obb.axisU[1] + vVals[i] * obb.axisV[1];
		}
	}

	[[nodiscard]] PcgError subdivide( const CityBlockObb& block, uint64_t seed,
									  CityBlockSubdivisionResult& outResult ) const {
		outResult = CityBlockSubdivisionResult{};
		if ( !isEnabled() ) {
			outResult.error = PcgErrDisabled;
			return PcgErrDisabled;
		}
		if ( !std::isfinite( block.centerXY[0] ) || !std::isfinite( block.centerXY[1] ) ||
			 !std::isfinite( block.axisU[0] ) || !std::isfinite( block.axisU[1] ) ||
			 !std::isfinite( block.axisV[0] ) || !std::isfinite( block.axisV[1] ) ||
			 !std::isfinite( block.halfExtentU ) || !std::isfinite( block.halfExtentV ) ) {
			outResult.error = PcgErrNonFiniteInput;
			return PcgErrNonFiniteInput;
		}
		if ( block.halfExtentU <= 0.0f || block.halfExtentV <= 0.0f ||
			 ( block.streetEdgeMask & kBlockEdgeAll ) == 0u ) {
			outResult.error = PcgErrInvalidInput;
			return PcgErrInvalidInput;
		}

		// Orthonormalize OBB basis (right-handed in XY).
		const float uLen = std::hypot( block.axisU[0], block.axisU[1] );
		if ( uLen <= kPcgEps ) {
			outResult.error = PcgErrInvalidInput;
			return PcgErrInvalidInput;
		}
		CityBlockObb normObb = block;
		normObb.axisU[0] = block.axisU[0] / uLen;
		normObb.axisU[1] = block.axisU[1] / uLen;
		normObb.axisV[0] = -normObb.axisU[1];
		normObb.axisV[1] = normObb.axisU[0];
		normObb.streetEdgeMask = block.streetEdgeMask & kBlockEdgeAll;
		outResult.obb = normObb;

		const float uCenter = normObb.centerXY[0] * normObb.axisU[0] + normObb.centerXY[1] * normObb.axisU[1];
		const float vCenter = normObb.centerXY[0] * normObb.axisV[0] + normObb.centerXY[1] * normObb.axisV[1];

		std::vector<SubRect> rects{};
		rects.reserve( std::min<uint32_t>( cfg_.cityBlock.maxParcels, 256u ) );
		rects.push_back( SubRect{ uCenter - normObb.halfExtentU, vCenter - normObb.halfExtentV,
								  uCenter + normObb.halfExtentU, vCenter + normObb.halfExtentV,
								  normObb.streetEdgeMask, 0u, 1ull } );

		const uint64_t blockSeed =
			pcgSplitMix64( seed ^ ( static_cast<uint64_t>( normObb.blockId ) * 0x9e3779b97f4a7c15ull ) );

		while ( rects.size() < cfg_.cityBlock.maxParcels ) {
			size_t bestIdx = rects.size();
			float bestArea = -1.0f;
			bool bestSplitU = true;
			float bestAlphaLo = 0.5f;
			float bestAlphaHi = 0.5f;

			for ( size_t i = 0u; i < rects.size(); ++i ) {
				const SubRect& r = rects[i];
				if ( r.depth >= cfg_.cityBlock.maxRecursionDepth ) {
					continue;
				}
				const float area = r.area();
				// Must split if area > maxLotAreaM2; otherwise probabilistically split large lots.
				const bool mustSplit = area > cfg_.cityBlock.maxLotAreaM2;
				if ( !mustSplit ) {
					if ( area <= 2.2f * cfg_.cityBlock.minLotAreaM2 ) {
						continue;
					}
					const float keepRoll = pcgHashToUnitFloat( pcgHash32( blockSeed, r.nodeKey ^ 0xA55Au ) );
					if ( keepRoll < 0.45f ) {
						continue;
					}
				}

				float uLo = 0.5f;
				float uHi = 0.5f;
				float vLo = 0.5f;
				float vHi = 0.5f;
				const bool okU = canSplitAxis( r, true, uLo, uHi );
				const bool okV = canSplitAxis( r, false, vLo, vHi );
				if ( !okU && !okV ) {
					continue;
				}

				bool chooseU = okU;
				if ( okU && okV ) {
					// Prefer splitting the longer axis for healthy architectural aspect ratios.
					chooseU = ( r.widthU() >= r.widthV() );
				} else {
					chooseU = okU;
				}

				if ( area > bestArea ) {
					bestArea = area;
					bestIdx = i;
					bestSplitU = chooseU;
					bestAlphaLo = chooseU ? uLo : vLo;
					bestAlphaHi = chooseU ? uHi : vHi;
				}
			}

			if ( bestIdx >= rects.size() ) {
				break;
			}

			const SubRect parent = rects[bestIdx];
			const float uRand = pcgHashToUnitFloat( pcgHash32( blockSeed, parent.nodeKey ) );
			const float alpha = bestAlphaLo + ( bestAlphaHi - bestAlphaLo ) * uRand;

			SubRect c0 = parent;
			SubRect c1 = parent;
			c0.depth = parent.depth + 1u;
			c1.depth = parent.depth + 1u;
			c0.nodeKey = parent.nodeKey * 2ull;
			c1.nodeKey = parent.nodeKey * 2ull + 1ull;

			if ( bestSplitU ) {
				const float uSplit = parent.u0 + parent.widthU() * alpha;
				c0.u1 = uSplit;
				c1.u0 = uSplit;
				c0.edgeMask = parent.edgeMask & ~kBlockEdgePosU;
				c1.edgeMask = parent.edgeMask & ~kBlockEdgeNegU;
			} else {
				const float vSplit = parent.v0 + parent.widthV() * alpha;
				c0.v1 = vSplit;
				c1.v0 = vSplit;
				c0.edgeMask = parent.edgeMask & ~kBlockEdgePosV;
				c1.edgeMask = parent.edgeMask & ~kBlockEdgeNegV;
			}

			rects[bestIdx] = c0;
			rects.push_back( c1 );
		}

		// Deterministic spatial ordering by quantized (u0, v0) with strict-weak-ordering tie-breaks.
		std::sort( rects.begin(), rects.end(), []( const SubRect& a, const SubRect& b ) {
			const auto quantize = []( float v ) noexcept -> int64_t {
				return static_cast<int64_t>( std::llround( static_cast<double>( v ) * 1.0e4 ) );
			};
			const int64_t qau = quantize( a.u0 );
			const int64_t qbu = quantize( b.u0 );
			if ( qau != qbu ) {
				return qau < qbu;
			}
			const int64_t qav = quantize( a.v0 );
			const int64_t qbv = quantize( b.v0 );
			if ( qav != qbv ) {
				return qav < qbv;
			}
			if ( a.u0 != b.u0 ) {
				return a.u0 < b.u0;
			}
			if ( a.v0 != b.v0 ) {
				return a.v0 < b.v0;
			}
			return a.nodeKey < b.nodeKey;
		} );

		outResult.parcels.reserve( rects.size() );
		float areaSum = 0.0f;

		for ( uint32_t i = 0u; i < rects.size(); ++i ) {
			const SubRect& r = rects[i];
			CityLotParcel p{};
			p.minXY[0] = r.u0;
			p.minXY[1] = r.v0;
			p.maxXY[0] = r.u1;
			p.maxXY[1] = r.v1;
			p.streetEdgeMask = r.edgeMask;
			p.subdivisionDepth = r.depth;
			p.parcelId = i;
			p.streetDistanceM = 0.0f;

			// Pick longest bordering street edge as primary frontage direction (world XY unit vector).
			float bestFrontLen = -1.0f;
			float dirX = 0.0f;
			float dirY = -1.0f;
			auto considerEdge = [&]( uint32_t bit, float edgeLen, float nx, float ny ) {
				if ( ( r.edgeMask & bit ) != 0u && edgeLen > bestFrontLen ) {
					bestFrontLen = edgeLen;
					dirX = nx;
					dirY = ny;
				}
			};
			considerEdge( kBlockEdgeNegV, r.widthU(), -normObb.axisV[0], -normObb.axisV[1] );
			considerEdge( kBlockEdgePosV, r.widthU(), normObb.axisV[0], normObb.axisV[1] );
			considerEdge( kBlockEdgeNegU, r.widthV(), -normObb.axisU[0], -normObb.axisU[1] );
			considerEdge( kBlockEdgePosU, r.widthV(), normObb.axisU[0], normObb.axisU[1] );
			p.frontEdgeDir[0] = dirX;
			p.frontEdgeDir[1] = dirY;

			// Grammar-driven deterministic zoning assignment.
			const uint32_t edgeCount = static_cast<uint32_t>( std::popcount( r.edgeMask ) );
			const float zRoll =
				pcgHashToUnitFloat( pcgHash32( blockSeed, static_cast<uint64_t>( i ) ^ 0x51A7u ) );
			const float area = r.area();
			ZoningKind zone = kZoneResidential;
			if ( edgeCount >= 2u ) {
				if ( area >= 0.55f * cfg_.cityBlock.maxLotAreaM2 && zRoll < 0.35f ) {
					zone = kZonePlaza;
				} else if ( zRoll < 0.72f ) {
					zone = kZoneCivic;
				} else {
					zone = kZoneResidential;
				}
			} else {
				if ( zRoll < 0.12f ) {
					zone = kZonePark;
				} else if ( zRoll < 0.32f ) {
					zone = kZoneIndustrial;
				} else if ( zRoll < 0.45f ) {
					zone = kZoneCivic;
				} else {
					zone = kZoneResidential;
				}
			}
			p.zoningKind = static_cast<uint32_t>( zone );
			p.buildingHeightLimitM = heightLimitForZone( zone );

			areaSum += area;
			outResult.parcels.push_back( p );
		}

		outResult.totalParcelAreaM2 = areaSum;
		outResult.error = PcgErrNone;
		return PcgErrNone;
	}
};

// ============================================================================
// 6. WorldPcgGpuCarver (#ifdef __OBJC__) — Live Metal 3.1 GPU Terrain Carving
// ============================================================================

#ifdef __OBJC__

class WorldPcgGpuCarver {
	WorldPcgAndSplineGraphConfig cfg_{};
	uint32_t gridDimX_ = 0u;
	uint32_t gridDimY_ = 0u;
	uint32_t maxSegments_ = 0u;
	uint32_t uploadedSegmentCount_ = 0u;
	size_t gpuAllocatedBytes_ = 0u;
	bool hasUploadedInputs_ = false;
	bool initialized_ = false;

	id<MTLDevice> device_ = nil;
	id<MTLComputePipelineState> psoCarve_ = nil;
	id<MTLComputePipelineState> psoSlopeFlow_ = nil;
	id<MTLBuffer> segmentsBuf_ = nil;
	id<MTLBuffer> naturalHeightsBuf_ = nil;
	id<MTLBuffer> carvedHeightsBuf_ = nil;
	id<MTLBuffer> corridorMaskBuf_ = nil;
	id<MTLBuffer> slopeFlowBuf_ = nil;

	static void setErr( std::string* outErr, const std::string& msg ) {
		if ( outErr != nullptr ) {
			*outErr = msg;
		}
	}

public:
	WorldPcgGpuCarver() noexcept = default;
	WorldPcgGpuCarver( const WorldPcgGpuCarver& ) = delete;
	WorldPcgGpuCarver& operator=( const WorldPcgGpuCarver& ) = delete;

	void shutdown() noexcept {
		device_ = nil;
		psoCarve_ = nil;
		psoSlopeFlow_ = nil;
		segmentsBuf_ = nil;
		naturalHeightsBuf_ = nil;
		carvedHeightsBuf_ = nil;
		corridorMaskBuf_ = nil;
		slopeFlowBuf_ = nil;
		gridDimX_ = 0u;
		gridDimY_ = 0u;
		maxSegments_ = 0u;
		uploadedSegmentCount_ = 0u;
		gpuAllocatedBytes_ = 0u;
		hasUploadedInputs_ = false;
		initialized_ = false;
	}

	bool initialize( id<MTLDevice> device, id<MTLLibrary> library,
					 const WorldPcgAndSplineGraphConfig& cfg, uint32_t gridDimX = 0u,
					 uint32_t gridDimY = 0u, std::string* outError = nullptr ) {
		shutdown();
		cfg_ = cfg;
		if ( !cfg.enabled ) {
			return true; // Zero-cost opt-in disabled path: 0 B GPU VRAM allocated.
		}
		if ( device == nil || library == nil ) {
			setErr( outError, "WorldPcgGpuCarver requires non-nil MTLDevice and MTLLibrary" );
			return false;
		}

		const uint32_t dimX = ( gridDimX > 0u ) ? gridDimX : cfg.terrainCarve.defaultGridDimX;
		const uint32_t dimY = ( gridDimY > 0u ) ? gridDimY : cfg.terrainCarve.defaultGridDimY;
		if ( dimX < 2u || dimY < 2u || dimX > cfg.terrainCarve.maxGridDim ||
			 dimY > cfg.terrainCarve.maxGridDim ) {
			setErr( outError, "WorldPcgGpuCarver grid dimensions exceed configured bounds" );
			return false;
		}

		NSError* nsErr = nil;
		id<MTLFunction> fnCarve = [library newFunctionWithName:@"pcgCarveTerrainSplines"];
		if ( fnCarve == nil ) {
			setErr( outError, "Missing Metal compute kernel 'pcgCarveTerrainSplines'" );
			return false;
		}
		psoCarve_ = [device newComputePipelineStateWithFunction:fnCarve error:&nsErr];
		if ( psoCarve_ == nil ) {
			setErr( outError, nsErr ? nsErr.localizedDescription.UTF8String
									: "Failed to build pcgCarveTerrainSplines PSO" );
			shutdown();
			return false;
		}

		id<MTLFunction> fnSlope = [library newFunctionWithName:@"pcgComputeSlopeAndFlowMask"];
		if ( fnSlope == nil ) {
			setErr( outError, "Missing Metal compute kernel 'pcgComputeSlopeAndFlowMask'" );
			shutdown();
			return false;
		}
		psoSlopeFlow_ = [device newComputePipelineStateWithFunction:fnSlope error:&nsErr];
		if ( psoSlopeFlow_ == nil ) {
			setErr( outError, nsErr ? nsErr.localizedDescription.UTF8String
									: "Failed to build pcgComputeSlopeAndFlowMask PSO" );
			shutdown();
			return false;
		}

		const size_t segBytes =
			std::max<size_t>( 1u, cfg.splines.maxSegments ) * sizeof( SplineSegmentGpu );
		const size_t cellCount = static_cast<size_t>( dimX ) * static_cast<size_t>( dimY );
		const size_t heightBytes = cellCount * sizeof( float );
		const size_t slopeBytes = cellCount * sizeof( TerrainSlopeFlowSample );

		segmentsBuf_ = [device newBufferWithLength:segBytes options:MTLResourceStorageModeShared];
		naturalHeightsBuf_ = [device newBufferWithLength:heightBytes options:MTLResourceStorageModeShared];
		carvedHeightsBuf_ = [device newBufferWithLength:heightBytes options:MTLResourceStorageModeShared];
		corridorMaskBuf_ = [device newBufferWithLength:heightBytes options:MTLResourceStorageModeShared];
		slopeFlowBuf_ = [device newBufferWithLength:slopeBytes options:MTLResourceStorageModeShared];

		if ( segmentsBuf_ == nil || naturalHeightsBuf_ == nil || carvedHeightsBuf_ == nil ||
			 corridorMaskBuf_ == nil || slopeFlowBuf_ == nil ) {
			setErr( outError, "Failed to allocate shared Metal buffers for WorldPcgGpuCarver" );
			shutdown();
			return false;
		}

		device_ = device;
		gridDimX_ = dimX;
		gridDimY_ = dimY;
		maxSegments_ = cfg.splines.maxSegments;
		gpuAllocatedBytes_ = segBytes + heightBytes * 3u + slopeBytes;
		initialized_ = true;
		return true;
	}

	[[nodiscard]] bool isEnabled() const noexcept { return initialized_ && cfg_.enabled; }
	[[nodiscard]] id<MTLDevice> device() const noexcept { return device_; }
	[[nodiscard]] size_t gpuAllocatedBytes() const noexcept { return gpuAllocatedBytes_; }
	[[nodiscard]] uint32_t gridDimX() const noexcept { return gridDimX_; }
	[[nodiscard]] uint32_t gridDimY() const noexcept { return gridDimY_; }
	[[nodiscard]] uint32_t uploadedSegmentCount() const noexcept { return uploadedSegmentCount_; }

	bool uploadInputs( std::span<const SplineSegmentGpu> segments,
					   std::span<const float> naturalHeights ) noexcept {
		if ( !isEnabled() ) {
			return false;
		}
		const size_t expectedCells = static_cast<size_t>( gridDimX_ ) * static_cast<size_t>( gridDimY_ );
		if ( naturalHeights.size() != expectedCells || segments.size() > maxSegments_ ) {
			return false;
		}
		if ( !segments.empty() ) {
			std::memcpy( segmentsBuf_.contents, segments.data(),
						 segments.size() * sizeof( SplineSegmentGpu ) );
		}
		std::memcpy( naturalHeightsBuf_.contents, naturalHeights.data(), expectedCells * sizeof( float ) );
		uploadedSegmentCount_ = static_cast<uint32_t>( segments.size() );
		hasUploadedInputs_ = true;
		return true;
	}

	bool encodeCarvePass( id<MTLCommandBuffer> cmd, const TerrainCarveUniforms& uniforms ) const noexcept {
		if ( !isEnabled() || !hasUploadedInputs_ || cmd == nil || psoCarve_ == nil ) {
			return false;
		}
		if ( uniforms.gridDim[0] != gridDimX_ || uniforms.gridDim[1] != gridDimY_ ||
			 uniforms.segmentCount > uploadedSegmentCount_ ) {
			return false;
		}
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		if ( enc == nil ) {
			return false;
		}
		[enc setComputePipelineState:psoCarve_];
		[enc setBytes:&uniforms length:sizeof( uniforms ) atIndex:0u];
		[enc setBuffer:segmentsBuf_ offset:0u atIndex:1u];
		[enc setBuffer:naturalHeightsBuf_ offset:0u atIndex:2u];
		[enc setBuffer:carvedHeightsBuf_ offset:0u atIndex:3u];
		[enc setBuffer:corridorMaskBuf_ offset:0u atIndex:4u];
		[enc dispatchThreads:MTLSizeMake( gridDimX_, gridDimY_, 1u )
			threadsPerThreadgroup:MTLSizeMake( 16u, 8u, 1u )];
		[enc endEncoding];
		return true;
	}

	bool encodeSlopeFlowPass( id<MTLCommandBuffer> cmd,
							  const TerrainCarveUniforms& uniforms ) const noexcept {
		if ( !isEnabled() || cmd == nil || psoSlopeFlow_ == nil ) {
			return false;
		}
		if ( uniforms.gridDim[0] != gridDimX_ || uniforms.gridDim[1] != gridDimY_ ) {
			return false;
		}
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		if ( enc == nil ) {
			return false;
		}
		[enc setComputePipelineState:psoSlopeFlow_];
		[enc setBytes:&uniforms length:sizeof( uniforms ) atIndex:0u];
		[enc setBuffer:carvedHeightsBuf_ offset:0u atIndex:1u];
		[enc setBuffer:corridorMaskBuf_ offset:0u atIndex:2u];
		[enc setBuffer:slopeFlowBuf_ offset:0u atIndex:3u];
		[enc dispatchThreads:MTLSizeMake( gridDimX_, gridDimY_, 1u )
			threadsPerThreadgroup:MTLSizeMake( 16u, 8u, 1u )];
		[enc endEncoding];
		return true;
	}

	[[nodiscard]] std::span<const float> carvedHeights() const noexcept {
		if ( carvedHeightsBuf_ == nil ) {
			return {};
		}
		return std::span<const float>( static_cast<const float*>( carvedHeightsBuf_.contents ),
									   static_cast<size_t>( gridDimX_ ) * static_cast<size_t>( gridDimY_ ) );
	}

	[[nodiscard]] std::span<const float> corridorMask() const noexcept {
		if ( corridorMaskBuf_ == nil ) {
			return {};
		}
		return std::span<const float>( static_cast<const float*>( corridorMaskBuf_.contents ),
									   static_cast<size_t>( gridDimX_ ) * static_cast<size_t>( gridDimY_ ) );
	}

	[[nodiscard]] std::span<const TerrainSlopeFlowSample> slopeFlowSamples() const noexcept {
		if ( slopeFlowBuf_ == nil ) {
			return {};
		}
		return std::span<const TerrainSlopeFlowSample>(
			static_cast<const TerrainSlopeFlowSample*>( slopeFlowBuf_.contents ),
			static_cast<size_t>( gridDimX_ ) * static_cast<size_t>( gridDimY_ ) );
	}
};

#endif // __OBJC__

} // namespace engine::world::pcg
