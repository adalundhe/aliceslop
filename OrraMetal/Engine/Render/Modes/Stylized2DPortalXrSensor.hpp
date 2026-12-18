#pragma once

#include "Engine/Core/Config.hpp"
#include "Engine/Core/PhysicalFieldBus.h"
#include "Engine/Render/Modes/Stylized2DPortalXrSensor.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#ifdef __OBJC__
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#endif

namespace engine::render::modes {

// ============================================================================
// Stylized2DPortalXrSensorConfig: Strict Fail-Loudly Mirrored Configuration
// ============================================================================
struct Stylized2DPortalXrSensorConfig {
	uint32_t renderWidth = 640u;
	uint32_t renderHeight = 360u;

	// 1. NPR / Stylized Suite
	uint32_t nprCelBandCount = 4u;
	float nprCelBandSmoothness = 0.04f;
	float nprCelShadowFloor = 0.22f;
	float nprHairSpecPower = 48.0f;
	float nprHairSpecShift = 0.15f;
	float nprHairSpecStrength = 0.65f;
	float nprRimPower = 3.0f;
	float nprRimIntensity = 0.55f;
	float nprRimThreshold = 0.35f;
	float nprDepthEdgeThreshold = 0.08f;
	float nprNormalEdgeThreshold = 0.35f;
	float nprOutlineWidthNearPx = 2.5f;
	float nprOutlineWidthFarPx = 0.75f;
	float nprOutlineTaperNearM = 2.0f;
	float nprOutlineTaperFarM = 30.0f;
	float nprInkStrength = 0.92f;
	float nprHatchScalePx = 8.0f;
	float nprHatchStrength = 0.55f;
	float nprKuwaharaRadiusPx = 3.0f;
	float nprKuwaharaAnisotropy = 0.5f;
	float nprHalftoneFreqPx = 6.0f;
	float nprHalftoneStrength = 0.45f;
	float nprHalftoneAngleDeg = 45.0f;

	// 2. 2D Rendering Pipeline
	uint32_t pipeline2dMaxSprites = 4096u;
	uint32_t pipeline2dMaxLights = 128u;
	uint32_t pipeline2dMaxOccluders = 256u;
	uint32_t pipeline2dMaxTileCols = 64u;
	uint32_t pipeline2dMaxTileRows = 64u;
	float pipeline2dShadowRayBiasPx = 0.5f;

	// 3. 3D Gaussian Splatting (3DGS)
	uint32_t gsMaxSplats = 16384u;
	uint32_t gsMaxSplatsPerTile = 256u;
	float gsLowpassFilterEps = 0.3f;
	float gsMinAlphaCutoff = 1.0f / 255.0f;
	float gsEarlyOutTransmittance = 0.001f;
	float gsMaxAlphaClamp = 0.99f;
	float gsTanHalfFovClamp = 1.3f;

	// 4. Non-Euclidean Portals & Planar Mirrors
	uint32_t portalMaxPortals = 32u;
	uint32_t portalMaxRecursionDepth = 4u;
	float portalObliqueClipBias = 0.001f;
	float portalRecursionAttenuation = 0.96f;

	// 5. Stereo XR / VisionOS Foveated Rendering
	float xrDefaultIpdM = 0.063f;
	float xrDefaultVergenceM = 2.5f;
	float xrNearPlaneM = 0.05f;
	float xrFarPlaneM = 500.0f;
	float xrFoveaInnerRadiusUv = 0.16f;
	float xrFoveaMidRadiusUv = 0.34f;
	float xrFoveaInnerRate = 1.0f;
	float xrFoveaMidRate = 0.5f;
	float xrFoveaOuterRate = 0.25f;

	// 6. Multi-Sensor Imaging Modes
	float sensorThermalMinTempK = 270.0f;
	float sensorThermalMaxTempK = 340.0f;
	float sensorThermalAmbientTempK = 290.0f;
	float sensorThermalLambdaMinUm = 8.0f;
	float sensorThermalLambdaMaxUm = 14.0f;
	float sensorThermalDefaultEmissivity = 0.95f;
	float sensorThermalAtmExtinctionPerKm = 0.15f;
	float sensorThermalNetdK = 0.04f;
	float sensorNvgTubeGain = 6.0f;
	float sensorNvgShotNoiseSigma = 0.04f;
	float sensorNvgAutoGateCeiling = 1.0f;
	float sensorNvgBloomThreshold = 0.72f;
	float sensorSonarPulseWidthM = 1.5f;
	float sensorSonarMaxRangeM = 120.0f;
	float sensorSonarAbsorptionPerM = 0.015f;
	float sensorLidarSectorHalfDeg = 18.0f;
	uint32_t sensorLidarElevationRings = 32u;
	float sensorLidarMaxRangeM = 150.0f;
	float sensorXrayIncidentIntensity = 1.0f;
	float sensorXrayAttenuationScale = 1.0f;
	float sensorXrayMinTransmittance = 0.005f;

	[[nodiscard]] bool operator==( const Stylized2DPortalXrSensorConfig& ) const noexcept = default;

	[[nodiscard]] static engine::core::ConfigResult<Stylized2DPortalXrSensorConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		Stylized2DPortalXrSensorConfig cfg{};
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );

		cfg.renderWidth = r.requireUint( "render_width", 32u, 3840u );
		cfg.renderHeight = r.requireUint( "render_height", 32u, 2160u );

		cfg.nprCelBandCount = r.requireUint( "npr_cel_band_count", 2u, 16u );
		cfg.nprCelBandSmoothness = r.requireFloat( "npr_cel_band_smoothness", 0.001f, 0.45f );
		cfg.nprCelShadowFloor = r.requireFloat( "npr_cel_shadow_floor", 0.0f, 0.9f );
		cfg.nprHairSpecPower = r.requireFloat( "npr_hair_spec_power", 2.0f, 256.0f );
		cfg.nprHairSpecShift = r.requireFloat( "npr_hair_spec_shift", -1.0f, 1.0f );
		cfg.nprHairSpecStrength = r.requireFloat( "npr_hair_spec_strength", 0.0f, 4.0f );
		cfg.nprRimPower = r.requireFloat( "npr_rim_power", 0.5f, 16.0f );
		cfg.nprRimIntensity = r.requireFloat( "npr_rim_intensity", 0.0f, 4.0f );
		cfg.nprRimThreshold = r.requireFloat( "npr_rim_threshold", 0.0f, 0.95f );
		cfg.nprDepthEdgeThreshold = r.requireFloat( "npr_depth_edge_threshold", 0.001f, 4.0f );
		cfg.nprNormalEdgeThreshold = r.requireFloat( "npr_normal_edge_threshold", 0.01f, 2.0f );
		cfg.nprOutlineWidthNearPx = r.requireFloat( "npr_outline_width_near_px", 0.5f, 8.0f );
		cfg.nprOutlineWidthFarPx = r.requireFloat( "npr_outline_width_far_px", 0.25f, 8.0f );
		cfg.nprOutlineTaperNearM = r.requireFloat( "npr_outline_taper_near_m", 0.1f, 500.0f );
		cfg.nprOutlineTaperFarM = r.requireFloat( "npr_outline_taper_far_m", 0.2f, 5000.0f );
		cfg.nprInkStrength = r.requireFloat( "npr_ink_strength", 0.0f, 1.0f );
		cfg.nprHatchScalePx = r.requireFloat( "npr_hatch_scale_px", 2.0f, 64.0f );
		cfg.nprHatchStrength = r.requireFloat( "npr_hatch_strength", 0.0f, 1.0f );
		cfg.nprKuwaharaRadiusPx = r.requireFloat( "npr_kuwahara_radius_px", 1.0f, 4.0f );
		cfg.nprKuwaharaAnisotropy = r.requireFloat( "npr_kuwahara_anisotropy", 0.0f, 1.0f );
		cfg.nprHalftoneFreqPx = r.requireFloat( "npr_halftone_freq_px", 2.0f, 32.0f );
		cfg.nprHalftoneStrength = r.requireFloat( "npr_halftone_strength", 0.0f, 1.0f );
		cfg.nprHalftoneAngleDeg = r.requireFloat( "npr_halftone_angle_deg", 0.0f, 360.0f );

		cfg.pipeline2dMaxSprites = r.requireUint( "pipeline2d_max_sprites", 16u, 65536u );
		cfg.pipeline2dMaxLights = r.requireUint( "pipeline2d_max_lights", 1u, 1024u );
		cfg.pipeline2dMaxOccluders = r.requireUint( "pipeline2d_max_occluders", 1u, 4096u );
		cfg.pipeline2dMaxTileCols = r.requireUint( "pipeline2d_max_tile_cols", 4u, 512u );
		cfg.pipeline2dMaxTileRows = r.requireUint( "pipeline2d_max_tile_rows", 4u, 512u );
		cfg.pipeline2dShadowRayBiasPx = r.requireFloat( "pipeline2d_shadow_ray_bias_px", 0.01f, 16.0f );

		cfg.gsMaxSplats = r.requireUint( "gs_max_splats", 16u, 262144u );
		cfg.gsMaxSplatsPerTile = r.requirePowerOfTwoUint( "gs_max_splats_per_tile", 16u, kModeGsMaxTileSplats );
		cfg.gsLowpassFilterEps = r.requireFloat( "gs_lowpass_filter_eps", 0.01f, 4.0f );
		cfg.gsMinAlphaCutoff = r.requireFloat( "gs_min_alpha_cutoff", 1e-5f, 0.2f );
		cfg.gsEarlyOutTransmittance = r.requireFloat( "gs_early_out_transmittance", 1e-5f, 0.1f );
		cfg.gsMaxAlphaClamp = r.requireFloat( "gs_max_alpha_clamp", 0.5f, 1.0f );
		cfg.gsTanHalfFovClamp = r.requireFloat( "gs_tan_half_fov_clamp", 0.5f, 4.0f );

		cfg.portalMaxPortals = r.requireUint( "portal_max_portals", 1u, 256u );
		cfg.portalMaxRecursionDepth =
			r.requireUint( "portal_max_recursion_depth", 1u, kModeMaxPortalRecursion );
		cfg.portalObliqueClipBias = r.requireFloat( "portal_oblique_clip_bias", 0.0f, 0.25f );
		cfg.portalRecursionAttenuation = r.requireFloat( "portal_recursion_attenuation", 0.5f, 1.0f );

		cfg.xrDefaultIpdM = r.requireFloat( "xr_default_ipd_m", 0.045f, 0.085f );
		cfg.xrDefaultVergenceM = r.requireFloat( "xr_default_vergence_m", 0.25f, 100.0f );
		cfg.xrNearPlaneM = r.requireFloat( "xr_near_plane_m", 0.005f, 5.0f );
		cfg.xrFarPlaneM = r.requireFloat( "xr_far_plane_m", 5.0f, 50000.0f );
		cfg.xrFoveaInnerRadiusUv = r.requireFloat( "xr_fovea_inner_radius_uv", 0.02f, 0.5f );
		cfg.xrFoveaMidRadiusUv = r.requireFloat( "xr_fovea_mid_radius_uv", 0.05f, 0.9f );
		cfg.xrFoveaInnerRate = r.requireFloat( "xr_fovea_inner_rate", 0.25f, 1.0f );
		cfg.xrFoveaMidRate = r.requireFloat( "xr_fovea_mid_rate", 0.125f, 1.0f );
		cfg.xrFoveaOuterRate = r.requireFloat( "xr_fovea_outer_rate", 0.0625f, 1.0f );

		cfg.sensorThermalMinTempK = r.requireFloat( "sensor_thermal_min_temp_k", 50.0f, 1000.0f );
		cfg.sensorThermalMaxTempK = r.requireFloat( "sensor_thermal_max_temp_k", 100.0f, 4000.0f );
		cfg.sensorThermalAmbientTempK = r.requireFloat( "sensor_thermal_ambient_temp_k", 100.0f, 1000.0f );
		cfg.sensorThermalLambdaMinUm = r.requireFloat( "sensor_thermal_lambda_min_um", 1.0f, 20.0f );
		cfg.sensorThermalLambdaMaxUm = r.requireFloat( "sensor_thermal_lambda_max_um", 2.0f, 30.0f );
		cfg.sensorThermalDefaultEmissivity = r.requireFloat( "sensor_thermal_default_emissivity", 0.05f, 1.0f );
		cfg.sensorThermalAtmExtinctionPerKm =
			r.requireFloat( "sensor_thermal_atm_extinction_per_km", 0.0f, 10.0f );
		cfg.sensorThermalNetdK = r.requireFloat( "sensor_thermal_netd_k", 0.0f, 2.0f );
		cfg.sensorNvgTubeGain = r.requireFloat( "sensor_nvg_tube_gain", 0.5f, 1000.0f );
		cfg.sensorNvgShotNoiseSigma = r.requireFloat( "sensor_nvg_shot_noise_sigma", 0.0f, 1.0f );
		cfg.sensorNvgAutoGateCeiling = r.requireFloat( "sensor_nvg_auto_gate_ceiling", 0.1f, 4.0f );
		cfg.sensorNvgBloomThreshold = r.requireFloat( "sensor_nvg_bloom_threshold", 0.05f, 4.0f );
		cfg.sensorSonarPulseWidthM = r.requireFloat( "sensor_sonar_pulse_width_m", 0.1f, 20.0f );
		cfg.sensorSonarMaxRangeM = r.requireFloat( "sensor_sonar_max_range_m", 5.0f, 2000.0f );
		cfg.sensorSonarAbsorptionPerM = r.requireFloat( "sensor_sonar_absorption_per_m", 0.0f, 1.0f );
		cfg.sensorLidarSectorHalfDeg = r.requireFloat( "sensor_lidar_sector_half_deg", 1.0f, 180.0f );
		cfg.sensorLidarElevationRings = r.requireUint( "sensor_lidar_elevation_rings", 4u, 256u );
		cfg.sensorLidarMaxRangeM = r.requireFloat( "sensor_lidar_max_range_m", 5.0f, 2000.0f );
		cfg.sensorXrayIncidentIntensity = r.requireFloat( "sensor_xray_incident_intensity", 0.1f, 100.0f );
		cfg.sensorXrayAttenuationScale = r.requireFloat( "sensor_xray_attenuation_scale", 0.05f, 20.0f );
		cfg.sensorXrayMinTransmittance = r.requireFloat( "sensor_xray_min_transmittance", 0.0f, 0.25f );

		if ( r.ok() && cfg.nprOutlineTaperFarM <= cfg.nprOutlineTaperNearM ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "npr_outline_taper_far_m",
					"npr_outline_taper_far_m must be > npr_outline_taper_near_m" );
		}
		if ( r.ok() && cfg.nprOutlineWidthNearPx < cfg.nprOutlineWidthFarPx ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "npr_outline_width_near_px",
					"npr_outline_width_near_px must be >= npr_outline_width_far_px" );
		}
		if ( r.ok() && cfg.xrFarPlaneM <= cfg.xrNearPlaneM ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "xr_far_plane_m",
					"xr_far_plane_m must be > xr_near_plane_m" );
		}
		if ( r.ok() && cfg.xrFoveaMidRadiusUv <= cfg.xrFoveaInnerRadiusUv ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "xr_fovea_mid_radius_uv",
					"xr_fovea_mid_radius_uv must be > xr_fovea_inner_radius_uv" );
		}
		if ( r.ok() &&
			 ( cfg.xrFoveaInnerRate < cfg.xrFoveaMidRate || cfg.xrFoveaMidRate < cfg.xrFoveaOuterRate ) ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "xr_fovea_mid_rate",
					"xr foveation rates must be monotonically non-increasing from inner to outer" );
		}
		if ( r.ok() && cfg.sensorThermalMaxTempK <= cfg.sensorThermalMinTempK ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "sensor_thermal_max_temp_k",
					"sensor_thermal_max_temp_k must be > sensor_thermal_min_temp_k" );
		}
		if ( r.ok() && cfg.sensorThermalLambdaMaxUm <= cfg.sensorThermalLambdaMinUm ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "sensor_thermal_lambda_max_um",
					"sensor_thermal_lambda_max_um must be > sensor_thermal_lambda_min_um" );
		}
		if ( r.ok() && cfg.sensorNvgBloomThreshold > cfg.sensorNvgAutoGateCeiling ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "sensor_nvg_bloom_threshold",
					"sensor_nvg_bloom_threshold must be <= sensor_nvg_auto_gate_ceiling" );
		}

		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<Stylized2DPortalXrSensorConfig>( std::move( st ).error() );
		}
		return engine::core::configOk<Stylized2DPortalXrSensorConfig>( cfg );
	}

	[[nodiscard]] static engine::core::ConfigResult<const Stylized2DPortalXrSensorConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<Stylized2DPortalXrSensorConfig>( "Render/Modes/Stylized2DPortalXrSensor" );
	}
};

// ============================================================================
// Pure C++20 Camera, Portal, 3DGS, 2D & XR Mathematical Utilities (0 Heap Allocs)
// ============================================================================

[[nodiscard]] inline simd_float4x4 buildLookAtRH( simd_float3 eye, simd_float3 target,
												  simd_float3 up ) noexcept {
	const simd_float3 fwd = simd_normalize( target - eye );
	const simd_float3 right = simd_normalize( simd_cross( fwd, up ) );
	const simd_float3 camUp = simd_cross( right, fwd );
	const simd_float3 back = -fwd;

	simd_float4x4 m = matrix_identity_float4x4;
	m.columns[0] = simd_make_float4( right.x, camUp.x, back.x, 0.0f );
	m.columns[1] = simd_make_float4( right.y, camUp.y, back.y, 0.0f );
	m.columns[2] = simd_make_float4( right.z, camUp.z, back.z, 0.0f );
	m.columns[3] =
		simd_make_float4( -simd_dot( right, eye ), -simd_dot( camUp, eye ), -simd_dot( back, eye ), 1.0f );
	return m;
}

// Asymmetric RH Metal [0, 1] perspective projection from tangent half-angles (tanL < tanR, tanD < tanU).
[[nodiscard]] inline simd_float4x4 buildAsymmetricPerspectiveMetal( float tanL, float tanR, float tanD,
																	float tanU, float nearZ,
																	float farZ ) noexcept {
	const float invW = 1.0f / std::max( tanR - tanL, 1e-6f );
	const float invH = 1.0f / std::max( tanU - tanD, 1e-6f );
	const float invZ = 1.0f / std::max( farZ - nearZ, 1e-6f );

	simd_float4x4 m{};
	m.columns[0] = simd_make_float4( 2.0f * invW, 0.0f, 0.0f, 0.0f );
	m.columns[1] = simd_make_float4( 0.0f, 2.0f * invH, 0.0f, 0.0f );
	m.columns[2] = simd_make_float4( ( tanR + tanL ) * invW, ( tanU + tanD ) * invH, -farZ * invZ, -1.0f );
	m.columns[3] = simd_make_float4( 0.0f, 0.0f, -( farZ * nearZ ) * invZ, 0.0f );
	return m;
}

[[nodiscard]] inline simd_float4x4 buildPerspectiveMetal( float fovYRad, float aspect, float nearZ,
														  float farZ ) noexcept {
	const float tanHalfY = std::tan( 0.5f * fovYRad );
	const float tanHalfX = tanHalfY * std::max( aspect, 1e-4f );
	return buildAsymmetricPerspectiveMetal( -tanHalfX, tanHalfX, -tanHalfY, tanHalfY, nearZ, farZ );
}

// Exact Lengyel oblique near-plane clipping matrix adapted for Metal [0, 1] clip-space depth.
// clipPlaneCam = (n_in.x, n_in.y, n_in.z, -dot(n_in, p0_cam)) where kept points satisfy dot(C, v) >= 0.
[[nodiscard]] inline simd_float4x4 buildLengyelObliqueProjectionMetal( simd_float4x4 proj,
																	   simd_float4 clipPlaneCam ) noexcept {
	if ( clipPlaneCam.w >= -1e-6f ) {
		return proj;
	}
	auto sgn = []( float x ) noexcept -> float { return x > 0.0f ? 1.0f : ( x < 0.0f ? -1.0f : 0.0f ); };
	const simd_float4 qClip = simd_make_float4( sgn( clipPlaneCam.x ), sgn( clipPlaneCam.y ), 1.0f, 1.0f );
	const simd_float4 qCam = simd_mul( simd_inverse( proj ), qClip );

	const float denom = simd_dot( clipPlaneCam, qCam );
	if ( denom <= 1e-6f || !std::isfinite( denom ) ) {
		return proj;
	}
	const simd_float4 row3 =
		simd_make_float4( proj.columns[0][3], proj.columns[1][3], proj.columns[2][3], proj.columns[3][3] );
	const float scale = simd_dot( row3, qCam ) / denom;
	if ( scale <= 0.0f || !std::isfinite( scale ) ) {
		return proj;
	}

	const simd_float4 newRow2 = clipPlaneCam * scale;
	simd_float4x4 out = proj;
	out.columns[0][2] = newRow2.x;
	out.columns[1][2] = newRow2.y;
	out.columns[2][2] = newRow2.z;
	out.columns[3][2] = newRow2.w;
	return out;
}

[[nodiscard]] inline simd_float4 makeClipPlaneCameraSpace( simd_float4x4 viewMatrix,
														   simd_float3 planePointWorld,
														   simd_float3 inwardNormalWorld,
														   float clipBias = 0.0f ) noexcept {
	const simd_float3 nWorld = simd_normalize( inwardNormalWorld );
	const simd_float3 pCam = simd_mul( viewMatrix, simd_make_float4( planePointWorld, 1.0f ) ).xyz;
	const simd_float3 nCam = simd_normalize( simd_mul( viewMatrix, simd_make_float4( nWorld, 0.0f ) ).xyz );
	const float d = -simd_dot( nCam, pCam ) - clipBias;
	return simd_make_float4( nCam, d );
}

// Rigid 180-degree portal-pair transform: entering src along -src.normal emerges from dst along +dst.normal.
[[nodiscard]] inline simd_float4x4 buildPortalPairTeleportMatrix( const PortalDescGpu& src,
																  const PortalDescGpu& dst ) noexcept {
	const simd_float3 sR = simd_normalize( src.rightAndKind.xyz );
	const simd_float3 sU = simd_normalize( src.upAndClipBias.xyz );
	const simd_float3 sN = simd_normalize( src.normalAndHalfH.xyz );
	const simd_float3 sC = src.centerAndHalfW.xyz;

	const simd_float3 dR = simd_normalize( dst.rightAndKind.xyz );
	const simd_float3 dU = simd_normalize( dst.upAndClipBias.xyz );
	const simd_float3 dN = simd_normalize( dst.normalAndHalfH.xyz );
	const simd_float3 dC = dst.centerAndHalfW.xyz;

	// Local (u, v, w) -> (-u, +v, -w) preserves right-handedness (det = +1) and makes M(B->A) * M(A->B) == I.
	const simd_float3x3 basisA = simd_matrix( sR, sU, sN );
	const simd_float3x3 basisBFlipped = simd_matrix( -dR, dU, -dN );
	const simd_float3x3 rot = simd_mul( basisBFlipped, simd_transpose( basisA ) );
	const simd_float3 trans = dC - simd_mul( rot, sC );

	simd_float4x4 m = matrix_identity_float4x4;
	m.columns[0] = simd_make_float4( rot.columns[0], 0.0f );
	m.columns[1] = simd_make_float4( rot.columns[1], 0.0f );
	m.columns[2] = simd_make_float4( rot.columns[2], 0.0f );
	m.columns[3] = simd_make_float4( trans, 1.0f );
	return m;
}

// Exact Householder reflection matrix across plane (planePoint, planeNormal).
[[nodiscard]] inline simd_float4x4 buildPlanarMirrorMatrix( simd_float3 planePoint,
															simd_float3 planeNormal ) noexcept {
	const simd_float3 n = simd_normalize( planeNormal );
	const float d = simd_dot( n, planePoint );
	simd_float4x4 m = matrix_identity_float4x4;
	m.columns[0] = simd_make_float4( 1.0f - 2.0f * n.x * n.x, -2.0f * n.y * n.x, -2.0f * n.z * n.x, 0.0f );
	m.columns[1] = simd_make_float4( -2.0f * n.x * n.y, 1.0f - 2.0f * n.y * n.y, -2.0f * n.z * n.y, 0.0f );
	m.columns[2] = simd_make_float4( -2.0f * n.x * n.z, -2.0f * n.y * n.z, 1.0f - 2.0f * n.z * n.z, 0.0f );
	m.columns[3] = simd_make_float4( 2.0f * d * n.x, 2.0f * d * n.y, 2.0f * d * n.z, 1.0f );
	return m;
}

[[nodiscard]] inline PortalDescGpu makePortalDescriptor( uint32_t portalId, uint32_t linkedPortalId,
														 uint32_t stencilRef, PortalKind kind,
														 simd_float3 center, simd_float3 outwardNormal,
														 simd_float3 upHint, float halfW, float halfH,
														 float clipBias = 0.001f ) noexcept {
	const simd_float3 n = simd_normalize( outwardNormal );
	simd_float3 rawRight = simd_cross( upHint, n );
	if ( simd_length_squared( rawRight ) < 1e-6f ) {
		const simd_float3 altUp = ( std::fabs( n.x ) < 0.9f ) ? simd_make_float3( 1.0f, 0.0f, 0.0f )
															  : simd_make_float3( 0.0f, 1.0f, 0.0f );
		rawRight = simd_cross( altUp, n );
	}
	const simd_float3 r = simd_normalize( rawRight );
	const simd_float3 u = simd_normalize( simd_cross( n, r ) );

	PortalDescGpu p{};
	p.centerAndHalfW = simd_make_float4( center, halfW );
	p.normalAndHalfH = simd_make_float4( n, halfH );
	p.rightAndKind = simd_make_float4( r, static_cast<float>( kind ) );
	p.upAndClipBias = simd_make_float4( u, clipBias );
	p.teleportMatrix =
		( kind == kPortalKindPlanarMirror ) ? buildPlanarMirrorMatrix( center, n ) : matrix_identity_float4x4;
	p.tintAndOpacity = simd_make_float4( 1.0f, 1.0f, 1.0f, 0.04f );
	p.idsAndFlags = simd_make_uint4( portalId, linkedPortalId, stencilRef, kPortalFlagActive );
	return p;
}

inline void linkPortalPair( PortalDescGpu& a, PortalDescGpu& b ) noexcept {
	a.idsAndFlags.y = b.idsAndFlags.x;
	b.idsAndFlags.y = a.idsAndFlags.x;
	a.teleportMatrix = buildPortalPairTeleportMatrix( a, b );
	b.teleportMatrix = buildPortalPairTeleportMatrix( b, a );
}

[[nodiscard]] inline simd_float3 teleportPoint( const PortalDescGpu& portal, simd_float3 worldPoint ) noexcept {
	return simd_mul( portal.teleportMatrix, simd_make_float4( worldPoint, 1.0f ) ).xyz;
}

[[nodiscard]] inline simd_float3 teleportDirection( const PortalDescGpu& portal,
													simd_float3 worldDir ) noexcept {
	return simd_mul( portal.teleportMatrix, simd_make_float4( worldDir, 0.0f ) ).xyz;
}

struct PortalRay {
	simd_float3 origin{};
	simd_float3 direction{};
};

[[nodiscard]] inline PortalRay teleportRay( const PortalDescGpu& portal, PortalRay ray ) noexcept {
	return PortalRay{ teleportPoint( portal, ray.origin ),
					  simd_normalize( teleportDirection( portal, ray.direction ) ) };
}

struct PortalViewChainEntry {
	simd_float4x4 virtualViewMatrix = matrix_identity_float4x4;
	simd_float4x4 obliqueProjMatrix = matrix_identity_float4x4;
	simd_float4 clipPlaneCam{};
	uint32_t recursionDepth = 0u;
	uint32_t exitPortalId = 0u;
};

// Chains recursive portal virtual camera transforms and Lengyel oblique projections with zero heap allocations.
// Pass an explicit portal index sequence (or repeat a single entry portal for recursive infinite-corridor
// views).
[[nodiscard]] inline uint32_t chainPortalViewsSequence( simd_float4x4 baseViewMatrix,
														simd_float4x4 baseProjMatrix,
														std::span<const PortalDescGpu> portals,
														std::span<const uint32_t> portalSequence,
														std::span<PortalViewChainEntry> outChain ) noexcept {
	if ( portals.empty() || portalSequence.empty() || outChain.empty() ) {
		return 0u;
	}
	const uint32_t limit = std::min<uint32_t>( static_cast<uint32_t>( portalSequence.size() ),
											   static_cast<uint32_t>( outChain.size() ) );
	simd_float4x4 curView = baseViewMatrix;
	uint32_t written = 0u;

	for ( uint32_t step = 0u; step < limit; ++step ) {
		const uint32_t srcIdx = portalSequence[step];
		if ( srcIdx >= portals.size() ) {
			break;
		}
		const PortalDescGpu& src = portals[srcIdx];
		if ( ( src.idsAndFlags.w & kPortalFlagActive ) == 0u ) {
			break;
		}
		const bool isMirror =
			( static_cast<uint32_t>( std::lround( src.rightAndKind.w ) ) == kPortalKindPlanarMirror );
		const simd_float4x4 invTeleport = simd_inverse( src.teleportMatrix );
		const simd_float4x4 nextView = simd_mul( curView, invTeleport );

		uint32_t exitIdx = srcIdx;
		if ( !isMirror ) {
			for ( uint32_t i = 0u; i < portals.size(); ++i ) {
				if ( portals[i].idsAndFlags.x == src.idsAndFlags.y ) {
					exitIdx = i;
					break;
				}
			}
		}
		const PortalDescGpu& exitPortal = portals[exitIdx];
		// For both PortalPair and PlanarMirror, invTeleport maps +exitPortal.normal into the inward virtual
		// camera half-space.
		const simd_float4 clipPlane =
			makeClipPlaneCameraSpace( nextView, exitPortal.centerAndHalfW.xyz, exitPortal.normalAndHalfH.xyz,
									  exitPortal.upAndClipBias.w );
		const simd_float4x4 obliqueProj = buildLengyelObliqueProjectionMetal( baseProjMatrix, clipPlane );

		outChain[written++] = PortalViewChainEntry{
			nextView, obliqueProj, clipPlane, step + 1u, exitPortal.idsAndFlags.x,
		};
		curView = nextView;
	}
	return written;
}

[[nodiscard]] inline uint32_t chainPortalViews( simd_float4x4 baseViewMatrix, simd_float4x4 baseProjMatrix,
												std::span<const PortalDescGpu> portals, uint32_t entryPortalIdx,
												uint32_t maxDepth,
												std::span<PortalViewChainEntry> outChain ) noexcept {
	const uint32_t clampedDepth = std::min<uint32_t>( maxDepth, kModeMaxPortalRecursion );
	std::array<uint32_t, kModeMaxPortalRecursion> seq{};
	for ( uint32_t i = 0u; i < clampedDepth; ++i ) {
		seq[i] = entryPortalIdx;
	}
	return chainPortalViewsSequence( baseViewMatrix, baseProjMatrix, portals,
									 std::span<const uint32_t>( seq.data(), clampedDepth ), outChain );
}

// ============================================================================
// 3D Gaussian Splatting (48 B Compact Packer & Analytical CPU EWA Oracle)
// ============================================================================

[[nodiscard]] inline GaussianSplat3DGpu
packGaussianSplat3D( simd_float3 worldPos, simd_float3 scale, simd_float4 quatXYZW, float opacity,
					 simd_float3 dcRgb, const std::array<float, 9>& sh1Coeffs = {}, uint8_t flags = 0u,
					 uint8_t lodLevel = 0u ) noexcept {
	GaussianSplat3DGpu out{};
	out.posX = worldPos.x;
	out.posY = worldPos.y;
	out.posZ = worldPos.z;
	out.scaleXHalf = modeFloatToHalfBits( std::max( scale.x, 1e-5f ) );
	out.scaleYHalf = modeFloatToHalfBits( std::max( scale.y, 1e-5f ) );
	out.scaleZHalf = modeFloatToHalfBits( std::max( scale.z, 1e-5f ) );
	out.opacityHalf = modeFloatToHalfBits( std::clamp( opacity, 0.0f, 1.0f ) );

	const float qLen = simd_length( quatXYZW );
	const simd_float4 q = ( qLen > 1e-6f ) ? ( quatXYZW / qLen ) : simd_make_float4( 0.0f, 0.0f, 0.0f, 1.0f );
	auto quantSnorm16 = []( float v ) noexcept -> int16_t {
		return static_cast<int16_t>(
			std::clamp<long>( std::lround( std::clamp( v, -1.0f, 1.0f ) * 32767.0f ), -32767L, 32767L ) );
	};
	out.quatX = quantSnorm16( q.x );
	out.quatY = quantSnorm16( q.y );
	out.quatZ = quantSnorm16( q.z );
	out.quatW = quantSnorm16( q.w );

	out.dcRHalf = modeFloatToHalfBits( std::max( dcRgb.x, 0.0f ) );
	out.dcGHalf = modeFloatToHalfBits( std::max( dcRgb.y, 0.0f ) );
	out.dcBHalf = modeFloatToHalfBits( std::max( dcRgb.z, 0.0f ) );

	float maxSh1 = 0.0f;
	for ( float c : sh1Coeffs ) {
		maxSh1 = std::max( maxSh1, std::fabs( c ) );
	}
	out.sh1ScaleHalf = modeFloatToHalfBits( maxSh1 );
	const float effScale = modeHalfBitsToFloat( out.sh1ScaleHalf );
	const float invScale = ( effScale > 1e-6f ) ? ( 127.0f / effScale ) : 0.0f;
	for ( size_t i = 0u; i < 9u; ++i ) {
		out.sh1[i] =
			static_cast<int8_t>( std::clamp<long>( std::lround( sh1Coeffs[i] * invScale ), -127L, 127L ) );
	}
	out.flags = flags;
	out.lodLevel = lodLevel;
	out.pad0 = 0u;
	return out;
}

// ============================================================================
// 2D Pipeline CPU Batcher (Zero Steady-State Heap Allocs via Fixed Capacity)
// ============================================================================

struct Sprite2DBatch {
	std::vector<Sprite2DGpu> sprites{};

	void reserve( uint32_t maxSprites ) { sprites.reserve( maxSprites ); }
	void clear() noexcept { sprites.clear(); }

	bool push( Sprite2DGpu sprite ) noexcept {
		if ( sprites.size() >= sprites.capacity() ) {
			return false;
		}
		sprite.atlasAndFlags.w = static_cast<uint32_t>( sprites.size() );
		sprites.push_back( sprite );
		return true;
	}

	// Deterministic back-to-front Z-sort using original submission index as tiebreaker (0 heap allocs).
	void sortBackToFront() noexcept {
		std::sort( sprites.begin(), sprites.end(), []( const Sprite2DGpu& a, const Sprite2DGpu& b ) noexcept {
			if ( a.transformMeta.y != b.transformMeta.y ) {
				return a.transformMeta.y < b.transformMeta.y;
			}
			return a.atlasAndFlags.w < b.atlasAndFlags.w;
		} );
	}

	[[nodiscard]] std::span<const Sprite2DGpu> view() const noexcept { return sprites; }
	[[nodiscard]] size_t cpuAllocatedBytes() const noexcept {
		return sprites.capacity() * sizeof( Sprite2DGpu );
	}
};

struct TileCoord2D {
	int32_t col = 0;
	int32_t row = 0;

	[[nodiscard]] constexpr bool operator==( const TileCoord2D& ) const noexcept = default;
};

[[nodiscard]] inline TileCoord2D worldToTileCoord2DCpu( simd_float2 worldPos, TilemapTopology2D topology,
														float tileW, float tileH ) noexcept {
	const float w = std::max( tileW, 1e-4f );
	const float h = std::max( tileH, 1e-4f );
	if ( topology == kTileTopologyIsometric ) {
		const float uIso = worldPos.x / ( 0.5f * w );
		const float vIso = worldPos.y / ( 0.5f * h );
		return TileCoord2D{ static_cast<int32_t>( std::lround( 0.5f * ( uIso + vIso ) ) ),
							static_cast<int32_t>( std::lround( 0.5f * ( vIso - uIso ) ) ) };
	}
	if ( topology == kTileTopologyHexPointy || topology == kTileTopologyHexFlat ) {
		int32_t approxCol = 0;
		int32_t approxRow = 0;
		if ( topology == kTileTopologyHexPointy ) {
			approxRow = static_cast<int32_t>( std::lround( worldPos.y / ( 0.75f * h ) ) );
			const float off = ( ( approxRow & 1 ) != 0 ) ? ( 0.5f * w ) : 0.0f;
			approxCol = static_cast<int32_t>( std::lround( ( worldPos.x - off ) / w ) );
		} else {
			approxCol = static_cast<int32_t>( std::lround( worldPos.x / ( 0.75f * w ) ) );
			const float off = ( ( approxCol & 1 ) != 0 ) ? ( 0.5f * h ) : 0.0f;
			approxRow = static_cast<int32_t>( std::lround( ( worldPos.y - off ) / h ) );
		}
		TileCoord2D best{ approxCol, approxRow };
		float bestD2 = std::numeric_limits<float>::max();
		for ( int32_t dr = -1; dr <= 1; ++dr ) {
			for ( int32_t dc = -1; dc <= 1; ++dc ) {
				const int32_t cc = approxCol + dc;
				const int32_t rr = approxRow + dr;
				const simd_float2 c = modeTileCoordToWorld2D( cc, rr, topology, w, h );
				const simd_float2 diff = worldPos - c;
				const float d2 = simd_dot( diff, diff );
				if ( d2 < bestD2 ) {
					bestD2 = d2;
					best = TileCoord2D{ cc, rr };
				}
			}
		}
		return best;
	}
	return TileCoord2D{ static_cast<int32_t>( std::floor( worldPos.x / w ) ),
						static_cast<int32_t>( std::floor( worldPos.y / h ) ) };
}

// ============================================================================
// Stereo XR / VisionOS Off-Axis Frusta & Gaze-Tracked Foveation Builder
// ============================================================================

inline void buildStereoXrEyeViews( simd_float3 headPos, simd_float3 headRight, simd_float3 headUp,
								   simd_float3 headForward, float ipdM, float vergenceDistM,
								   simd_float4 leftBaseTanLRDU, simd_float4 rightBaseTanLRDU,
								   simd_float2 leftGazeUv, simd_float2 rightGazeUv, uint32_t eyeWidth,
								   uint32_t eyeHeight, const Stylized2DPortalXrSensorConfig& cfg,
								   XrEyeViewGpu& outLeft, XrEyeViewGpu& outRight ) noexcept {
	const simd_float3 fAxis = simd_normalize( headForward );
	const simd_float3 rOrtho = headRight - fAxis * simd_dot( headRight, fAxis );
	const simd_float3 rAxis =
		simd_normalize( ( simd_length_squared( rOrtho ) > 1e-6f ) ? rOrtho : simd_cross( fAxis, headUp ) );
	simd_float3 uAxis = simd_normalize( simd_cross( rAxis, fAxis ) );
	if ( simd_dot( uAxis, headUp ) < 0.0f ) {
		uAxis = -uAxis;
	}
	const float halfIpd = 0.5f * std::max( ipdM, 0.0f );
	const float vergDist = std::max( vergenceDistM, cfg.xrNearPlaneM + 0.05f );
	const float deltaTan = halfIpd / vergDist;

	const uint32_t tilesX = ( eyeWidth + kModeTileSize - 1u ) / kModeTileSize;
	const uint32_t tilesY = ( eyeHeight + kModeTileSize - 1u ) / kModeTileSize;
	const uint32_t packedTiles = ( tilesX & 0xFFFFu ) | ( ( tilesY & 0xFFFFu ) << 16u );

	auto populateEye = [&]( uint32_t eyeIdx, simd_float3 eyePos, simd_float4 tanLRDU, simd_float2 gazeUv,
							XrEyeViewGpu& out ) noexcept {
		out.viewMatrix = buildLookAtRH( eyePos, eyePos + fAxis, uAxis );
		out.projMatrix = buildAsymmetricPerspectiveMetal( tanLRDU.x, tanLRDU.y, tanLRDU.z, tanLRDU.w,
														  cfg.xrNearPlaneM, cfg.xrFarPlaneM );
		out.viewProjMatrix = simd_mul( out.projMatrix, out.viewMatrix );
		out.frustumTanLRDU = tanLRDU;
		out.gazeAndFovea =
			simd_make_float4( gazeUv.x, gazeUv.y, cfg.xrFoveaInnerRadiusUv, cfg.xrFoveaMidRadiusUv );
		out.rateMultipliers =
			simd_make_float4( cfg.xrFoveaInnerRate, cfg.xrFoveaMidRate, cfg.xrFoveaOuterRate, ipdM );
		out.eyeViewportAndPad = simd_make_uint4( eyeIdx, eyeWidth, eyeHeight, packedTiles );
	};

	const simd_float4 leftTan = simd_make_float4( leftBaseTanLRDU.x + deltaTan, leftBaseTanLRDU.y + deltaTan,
												  leftBaseTanLRDU.z, leftBaseTanLRDU.w );
	const simd_float4 rightTan = simd_make_float4( rightBaseTanLRDU.x - deltaTan, rightBaseTanLRDU.y - deltaTan,
												   rightBaseTanLRDU.z, rightBaseTanLRDU.w );

	populateEye( 0u, headPos - rAxis * halfIpd, leftTan, leftGazeUv, outLeft );
	populateEye( 1u, headPos + rAxis * halfIpd, rightTan, rightGazeUv, outRight );
}

[[nodiscard]] inline simd_float3 projectWorldPointToEyeNdc( const XrEyeViewGpu& eye,
															simd_float3 worldPt ) noexcept {
	const simd_float4 clip = simd_mul( eye.viewProjMatrix, simd_make_float4( worldPt, 1.0f ) );
	const float invW = ( std::fabs( clip.w ) > 1e-7f ) ? ( 1.0f / clip.w ) : 0.0f;
	return simd_make_float3( clip.x * invW, clip.y * invW, clip.z * invW );
}

// ============================================================================
// Multi-Sensor CPU Param Builders & Beer-Lambert Multi-Layer Chain
// ============================================================================

struct XrayMaterialLayer {
	float muCm2PerG = 0.0f;
	float densityGPerCm3 = 0.0f;
	float thicknessCm = 0.0f;
};

[[nodiscard]] inline float evaluateBeerLambertLayers( std::span<const XrayMaterialLayer> layers,
													  float attenuationScale = 1.0f ) noexcept {
	float totalOpticalDepth = 0.0f;
	const float scale = std::max( attenuationScale, 0.0f );
	for ( const auto& layer : layers ) {
		totalOpticalDepth += std::max( layer.muCm2PerG, 0.0f ) * std::max( layer.densityGPerCm3, 0.0f ) *
							 std::max( layer.thicknessCm, 0.0f ) * scale;
	}
	return std::exp( -totalOpticalDepth );
}

[[nodiscard]] inline NprParamsGpu
makeDefaultNprParams( const Stylized2DPortalXrSensorConfig& cfg, uint32_t featureBits,
					  NprOutlineOperator outlineOp = kNprOutlineSobel,
					  simd_float3 lightDir = simd_make_float3( 0.4f, 0.5f, 0.76f ) ) noexcept {
	NprParamsGpu p{};
	p.dimsAndFlags = simd_make_uint4( cfg.renderWidth, cfg.renderHeight, featureBits,
									  static_cast<uint32_t>( outlineOp ) | ( cfg.nprCelBandCount << 8u ) );
	p.celAndRim = simd_make_float4( cfg.nprCelBandSmoothness, cfg.nprRimPower, cfg.nprRimIntensity,
									cfg.nprHairSpecPower );
	p.outlineThresholds = simd_make_float4( cfg.nprDepthEdgeThreshold, cfg.nprNormalEdgeThreshold,
											cfg.nprOutlineWidthNearPx, cfg.nprOutlineWidthFarPx );
	p.outlineTaperAndHair = simd_make_float4( cfg.nprOutlineTaperNearM, cfg.nprOutlineTaperFarM,
											  cfg.nprInkStrength, cfg.nprHairSpecShift );
	p.hatchAndHalftone = simd_make_float4( cfg.nprHatchScalePx, cfg.nprHatchStrength, cfg.nprHalftoneFreqPx,
										   cfg.nprHalftoneStrength );
	p.kuwaharaAndSpec = simd_make_float4( cfg.nprKuwaharaRadiusPx, cfg.nprKuwaharaAnisotropy,
										  cfg.nprHalftoneAngleDeg * kModeDegToRad, cfg.nprHairSpecStrength );
	p.lightDirAndRimThresh = simd_make_float4( simd_normalize( lightDir ), cfg.nprRimThreshold );
	p.inkAndShadowTint = simd_make_float4( 0.03f, 0.03f, 0.04f, cfg.nprCelShadowFloor );
	return p;
}

[[nodiscard]] inline SensorModeParamsGpu makeDefaultSensorParams( const Stylized2DPortalXrSensorConfig& cfg,
																  SensorModeKind mode,
																  uint32_t paletteOrPhosphor = 0u,
																  uint32_t frameIndex = 0u,
																  uint32_t rngSeed = 0x5E50F123u ) noexcept {
	SensorModeParamsGpu p{};
	p.modeAndDims =
		simd_make_uint4( static_cast<uint32_t>( mode ), cfg.renderWidth, cfg.renderHeight, paletteOrPhosphor );
	p.thermalRange = simd_make_float4( cfg.sensorThermalMinTempK, cfg.sensorThermalMaxTempK,
									   cfg.sensorThermalAmbientTempK, cfg.sensorThermalAtmExtinctionPerKm );
	p.thermalBandUm = simd_make_float4( cfg.sensorThermalLambdaMinUm, cfg.sensorThermalLambdaMaxUm,
										cfg.sensorThermalDefaultEmissivity, cfg.sensorThermalNetdK );
	p.nvgParams = simd_make_float4( cfg.sensorNvgTubeGain, cfg.sensorNvgShotNoiseSigma,
									cfg.sensorNvgAutoGateCeiling, cfg.sensorNvgBloomThreshold );
	p.sonarParams = simd_make_float4( 12.0f, cfg.sensorSonarPulseWidthM, cfg.sensorSonarMaxRangeM,
									  cfg.sensorSonarAbsorptionPerM );
	p.lidarParams =
		simd_make_float4( 0.0f, cfg.sensorLidarSectorHalfDeg * kModeDegToRad,
						  static_cast<float>( cfg.sensorLidarElevationRings ), cfg.sensorLidarMaxRangeM );
	p.xrayParams = simd_make_float4( cfg.sensorXrayIncidentIntensity, cfg.sensorXrayAttenuationScale,
									 cfg.sensorXrayMinTransmittance, 0.0f );
	p.frameSeedAndFlags = simd_make_uint4( frameIndex, rngSeed, 0u, 0u );
	return p;
}

#ifdef __OBJC__

// ============================================================================
// Stylized2DPortalXrSensorGpuEngine: Opt-In Zero-Cost Metal 3.1 Orchestrator
//   - 0 B CPU/GPU allocated when disabled or default-constructed.
//   - 0 steady-state heap allocations per frame during uploads & dispatches.
// ============================================================================
class Stylized2DPortalXrSensorGpuEngine {
public:
	Stylized2DPortalXrSensorGpuEngine() noexcept = default;

	bool initialize( id<MTLDevice> dev, id<MTLLibrary> lib, const Stylized2DPortalXrSensorConfig& cfg,
					 uint32_t enabledModesMask = kRenderModeNone, std::string* errorOut = nullptr ) {
		shutdown();
		cfg_ = cfg;
		enabledModesMask_ = enabledModesMask & kRenderModeAll;
		if ( enabledModesMask_ == kRenderModeNone ) {
			return true; // Opt-in zero-cost: 0 B GPU, 0 B CPU.
		}
		if ( dev == nil || lib == nil ) {
			setError( errorOut, "Stylized2DPortalXrSensorGpuEngine requires valid Metal device and library" );
			enabledModesMask_ = kRenderModeNone;
			return false;
		}
		device_ = dev;

		auto makePipe = [&]( NSString* name ) -> id<MTLComputePipelineState> {
			id<MTLFunction> fn = [lib newFunctionWithName:name];
			if ( fn == nil ) {
				setError( errorOut, std::string( "Missing Metal kernel: " ) + name.UTF8String );
				return nil;
			}
			NSError* err = nil;
			id<MTLComputePipelineState> pso = [device_ newComputePipelineStateWithFunction:fn error:&err];
			if ( pso == nil ) {
				setError( errorOut, std::string( "Pipeline compile failed for " ) + name.UTF8String + ": " +
										( err ? err.localizedDescription.UTF8String : "unknown" ) );
				return nil;
			}
			return pso;
		};

		auto allocShared = [&]( size_t bytes ) -> id<MTLBuffer> {
			const size_t sz = std::max<size_t>( bytes, 16u );
			id<MTLBuffer> b = [device_ newBufferWithLength:sz options:MTLResourceStorageModeShared];
			if ( b != nil ) {
				gpuAllocatedBytes_ += sz;
			}
			return b;
		};

		auto allocPrivate = [&]( size_t bytes ) -> id<MTLBuffer> {
			const size_t sz = std::max<size_t>( bytes, 16u );
			id<MTLBuffer> b = [device_ newBufferWithLength:sz options:MTLResourceStorageModePrivate];
			if ( b != nil ) {
				gpuAllocatedBytes_ += sz;
			}
			return b;
		};

		const size_t pixelCount = size_t( cfg_.renderWidth ) * size_t( cfg_.renderHeight );
		tilesX_ = ( cfg_.renderWidth + kModeTileSize - 1u ) / kModeTileSize;
		tilesY_ = ( cfg_.renderHeight + kModeTileSize - 1u ) / kModeTileSize;
		const size_t tileCount = size_t( tilesX_ ) * size_t( tilesY_ );

		// Single shared HDR output texture and diagnostic pixel buffer reused across all enabled modes.
		MTLTextureDescriptor* outDesc =
			[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA16Float
															   width:cfg_.renderWidth
															  height:cfg_.renderHeight
														   mipmapped:NO];
		outDesc.usage = MTLTextureUsageShaderRead | MTLTextureUsageShaderWrite;
		outDesc.storageMode = MTLStorageModePrivate;
		sharedOutTex_ = [device_ newTextureWithDescriptor:outDesc];
		if ( sharedOutTex_ == nil ) {
			setError( errorOut, "Failed creating shared RGBA16F output texture" );
			shutdown();
			return false;
		}
		gpuAllocatedBytes_ += pixelCount * 8u;

		sharedOutPixelsBuf_ = allocShared( pixelCount * sizeof( simd_float4 ) );
		if ( sharedOutPixelsBuf_ == nil ) {
			setError( errorOut, "Failed creating shared output pixel buffer" );
			shutdown();
			return false;
		}

		if ( ( enabledModesMask_ & kRenderModeNpr ) != 0u ) {
			psoNpr_ = makePipe( @"nprStylizedPassKernel" );
			nprInputBuf_ = allocShared( pixelCount * sizeof( NprScenePixelGpu ) );
			if ( psoNpr_ == nil || nprInputBuf_ == nil ) {
				shutdown();
				return false;
			}
		}

		if ( ( enabledModesMask_ & kRenderMode2D ) != 0u ) {
			pso2D_ = makePipe( @"render2DScenePassKernel" );
			sprites2DBuf_ = allocShared( size_t( cfg_.pipeline2dMaxSprites ) * sizeof( Sprite2DGpu ) );
			lights2DBuf_ = allocShared( size_t( cfg_.pipeline2dMaxLights ) * sizeof( Light2DGpu ) );
			occluders2DBuf_ =
				allocShared( size_t( cfg_.pipeline2dMaxOccluders ) * sizeof( ShadowOccluder2DGpu ) );
			tiles2DBuf_ = allocShared( size_t( cfg_.pipeline2dMaxTileCols ) *
									   size_t( cfg_.pipeline2dMaxTileRows ) * sizeof( TileCell2DGpu ) );
			if ( pso2D_ == nil || sprites2DBuf_ == nil || lights2DBuf_ == nil || occluders2DBuf_ == nil ||
				 tiles2DBuf_ == nil ) {
				shutdown();
				return false;
			}
		}

		if ( ( enabledModesMask_ & kRenderMode3DGS ) != 0u ) {
			psoGsProject_ = makePipe( @"gsProjectAndBinKernel" );
			psoGsComposite_ = makePipe( @"gsSortAndCompositeTileKernel" );
			gsSplatsBuf_ = allocShared( size_t( cfg_.gsMaxSplats ) * sizeof( GaussianSplat3DGpu ) );
			gsProjectedBuf_ = allocShared( size_t( cfg_.gsMaxSplats ) * sizeof( ProjectedSplat2DGpu ) );
			gsTileCountsBuf_ = allocPrivate( tileCount * sizeof( uint32_t ) );
			gsTileIndicesBuf_ =
				allocPrivate( tileCount * size_t( cfg_.gsMaxSplatsPerTile ) * sizeof( uint32_t ) );
			if ( psoGsProject_ == nil || psoGsComposite_ == nil || gsSplatsBuf_ == nil ||
				 gsProjectedBuf_ == nil || gsTileCountsBuf_ == nil || gsTileIndicesBuf_ == nil ) {
				shutdown();
				return false;
			}
		}

		if ( ( enabledModesMask_ & kRenderModePortal ) != 0u ) {
			psoPortal_ = makePipe( @"portalObliqueProjectKernel" );
			portalSamplesBuf_ = allocShared( pixelCount * sizeof( PortalSampleInputGpu ) );
			if ( psoPortal_ == nil || portalSamplesBuf_ == nil ) {
				shutdown();
				return false;
			}
		}

		if ( ( enabledModesMask_ & kRenderModeXrFoveated ) != 0u ) {
			psoXrClassify_ = makePipe( @"xrClassifyFoveationTilesKernel" );
			psoXrShade_ = makePipe( @"xrFoveatedShadeKernel" );
			xrTileTiersBuf_ = allocShared( tileCount * sizeof( uint8_t ) );
			xrStatsBuf_ = allocShared( sizeof( XrFoveaStatsGpu ) );
			if ( psoXrClassify_ == nil || psoXrShade_ == nil || xrTileTiersBuf_ == nil || xrStatsBuf_ == nil ) {
				shutdown();
				return false;
			}
		}

		if ( ( enabledModesMask_ & kRenderModeMultiSensor ) != 0u ) {
			psoSensor_ = makePipe( @"multiSensorVisionKernel" );
			sensorInputBuf_ = allocShared( pixelCount * sizeof( SensorPixelInputGpu ) );
			if ( psoSensor_ == nil || sensorInputBuf_ == nil ) {
				shutdown();
				return false;
			}
		}

		return true;
	}

	void shutdown() noexcept {
		device_ = nil;
		sharedOutTex_ = nil;
		sharedOutPixelsBuf_ = nil;
		psoNpr_ = nil;
		nprInputBuf_ = nil;
		pso2D_ = nil;
		sprites2DBuf_ = nil;
		lights2DBuf_ = nil;
		occluders2DBuf_ = nil;
		tiles2DBuf_ = nil;
		psoGsProject_ = nil;
		psoGsComposite_ = nil;
		gsSplatsBuf_ = nil;
		gsProjectedBuf_ = nil;
		gsTileCountsBuf_ = nil;
		gsTileIndicesBuf_ = nil;
		psoPortal_ = nil;
		portalSamplesBuf_ = nil;
		psoXrClassify_ = nil;
		psoXrShade_ = nil;
		xrTileTiersBuf_ = nil;
		xrStatsBuf_ = nil;
		psoSensor_ = nil;
		sensorInputBuf_ = nil;
		enabledModesMask_ = kRenderModeNone;
		gpuAllocatedBytes_ = 0u;
		tilesX_ = 0u;
		tilesY_ = 0u;
	}

	[[nodiscard]] uint32_t enabledModesMask() const noexcept { return enabledModesMask_; }
	[[nodiscard]] size_t gpuAllocatedBytes() const noexcept { return gpuAllocatedBytes_; }
	[[nodiscard]] size_t cpuAllocatedBytes() const noexcept { return 0u; }
	[[nodiscard]] const Stylized2DPortalXrSensorConfig& config() const noexcept { return cfg_; }
	[[nodiscard]] id<MTLTexture> outputTexture() const noexcept { return sharedOutTex_; }

	[[nodiscard]] std::span<const simd_float4> outputPixels() const noexcept {
		if ( sharedOutPixelsBuf_ == nil ) {
			return {};
		}
		return std::span<const simd_float4>( static_cast<const simd_float4*>( sharedOutPixelsBuf_.contents ),
											 size_t( cfg_.renderWidth ) * size_t( cfg_.renderHeight ) );
	}

	// ---- Mode 1: NPR / Stylized ----
	void uploadNprInputs( std::span<const NprScenePixelGpu> pixels ) noexcept {
		if ( nprInputBuf_ == nil || pixels.empty() ) {
			return;
		}
		const size_t n = std::min( pixels.size(), size_t( cfg_.renderWidth ) * size_t( cfg_.renderHeight ) );
		std::memcpy( nprInputBuf_.contents, pixels.data(), n * sizeof( NprScenePixelGpu ) );
	}

	bool encodeNprPass( id<MTLCommandBuffer> cmd, const NprParamsGpu& params ) const noexcept {
		if ( cmd == nil || psoNpr_ == nil || nprInputBuf_ == nil || sharedOutPixelsBuf_ == nil ||
			 sharedOutTex_ == nil ) {
			return false;
		}
		const uint32_t w = std::min( params.dimsAndFlags.x, cfg_.renderWidth );
		const uint32_t h = std::min( params.dimsAndFlags.y, cfg_.renderHeight );
		if ( w == 0u || h == 0u ) {
			return false;
		}
		NprParamsGpu safeParams = params;
		safeParams.dimsAndFlags.x = w;
		safeParams.dimsAndFlags.y = h;
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		if ( enc == nil ) {
			return false;
		}
		[enc setComputePipelineState:psoNpr_];
		[enc setBytes:&safeParams length:sizeof( safeParams ) atIndex:0u];
		[enc setBuffer:nprInputBuf_ offset:0u atIndex:1u];
		[enc setBuffer:sharedOutPixelsBuf_ offset:0u atIndex:2u];
		[enc setTexture:sharedOutTex_ atIndex:0u];
		[enc dispatchThreads:MTLSizeMake( w, h, 1u ) threadsPerThreadgroup:MTLSizeMake( 16u, 8u, 1u )];
		[enc endEncoding];
		return true;
	}

	// ---- Mode 2: 2D Pipeline ----
	void upload2DScene( std::span<const Sprite2DGpu> sprites, std::span<const Light2DGpu> lights,
						std::span<const ShadowOccluder2DGpu> occluders,
						std::span<const TileCell2DGpu> tiles ) noexcept {
		if ( sprites2DBuf_ != nil && !sprites.empty() ) {
			const size_t n = std::min<size_t>( sprites.size(), cfg_.pipeline2dMaxSprites );
			std::memcpy( sprites2DBuf_.contents, sprites.data(), n * sizeof( Sprite2DGpu ) );
		}
		if ( lights2DBuf_ != nil && !lights.empty() ) {
			const size_t n = std::min<size_t>( lights.size(), cfg_.pipeline2dMaxLights );
			std::memcpy( lights2DBuf_.contents, lights.data(), n * sizeof( Light2DGpu ) );
		}
		if ( occluders2DBuf_ != nil && !occluders.empty() ) {
			const size_t n = std::min<size_t>( occluders.size(), cfg_.pipeline2dMaxOccluders );
			std::memcpy( occluders2DBuf_.contents, occluders.data(), n * sizeof( ShadowOccluder2DGpu ) );
		}
		if ( tiles2DBuf_ != nil && !tiles.empty() ) {
			const size_t cap = size_t( cfg_.pipeline2dMaxTileCols ) * size_t( cfg_.pipeline2dMaxTileRows );
			const size_t n = std::min( tiles.size(), cap );
			std::memcpy( tiles2DBuf_.contents, tiles.data(), n * sizeof( TileCell2DGpu ) );
		}
	}

	bool encode2DScenePass( id<MTLCommandBuffer> cmd, const Scene2DParamsGpu& params ) const noexcept {
		if ( cmd == nil || pso2D_ == nil || sprites2DBuf_ == nil || lights2DBuf_ == nil ||
			 occluders2DBuf_ == nil || tiles2DBuf_ == nil || sharedOutPixelsBuf_ == nil ||
			 sharedOutTex_ == nil ) {
			return false;
		}
		const uint32_t w = std::min( params.dimsAndCounts.x, cfg_.renderWidth );
		const uint32_t h = std::min( params.dimsAndCounts.y, cfg_.renderHeight );
		if ( w == 0u || h == 0u ) {
			return false;
		}
		Scene2DParamsGpu safeParams = params;
		safeParams.dimsAndCounts.x = w;
		safeParams.dimsAndCounts.y = h;
		safeParams.dimsAndCounts.z = std::min( params.dimsAndCounts.z, cfg_.pipeline2dMaxSprites );
		safeParams.dimsAndCounts.w = std::min( params.dimsAndCounts.w, cfg_.pipeline2dMaxLights );
		safeParams.occluderAndTilemap.x = std::min( params.occluderAndTilemap.x, cfg_.pipeline2dMaxOccluders );
		safeParams.occluderAndTilemap.y = std::min( params.occluderAndTilemap.y, cfg_.pipeline2dMaxTileCols );
		safeParams.occluderAndTilemap.z = std::min( params.occluderAndTilemap.z, cfg_.pipeline2dMaxTileRows );
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		if ( enc == nil ) {
			return false;
		}
		[enc setComputePipelineState:pso2D_];
		[enc setBytes:&safeParams length:sizeof( safeParams ) atIndex:0u];
		[enc setBuffer:sprites2DBuf_ offset:0u atIndex:1u];
		[enc setBuffer:lights2DBuf_ offset:0u atIndex:2u];
		[enc setBuffer:occluders2DBuf_ offset:0u atIndex:3u];
		[enc setBuffer:tiles2DBuf_ offset:0u atIndex:4u];
		[enc setBuffer:sharedOutPixelsBuf_ offset:0u atIndex:5u];
		[enc setTexture:sharedOutTex_ atIndex:0u];
		[enc dispatchThreads:MTLSizeMake( w, h, 1u ) threadsPerThreadgroup:MTLSizeMake( 16u, 8u, 1u )];
		[enc endEncoding];
		return true;
	}

	// ---- Mode 3: 3D Gaussian Splatting (3DGS) ----
	uint32_t uploadGaussianSplats( std::span<const GaussianSplat3DGpu> splats ) noexcept {
		if ( gsSplatsBuf_ == nil || splats.empty() ) {
			return 0u;
		}
		const uint32_t n = std::min<uint32_t>( static_cast<uint32_t>( splats.size() ), cfg_.gsMaxSplats );
		std::memcpy( gsSplatsBuf_.contents, splats.data(), size_t( n ) * sizeof( GaussianSplat3DGpu ) );
		return n;
	}

	bool encode3DGaussianSplatPass( id<MTLCommandBuffer> cmd,
									const GaussianSplatParamsGpu& params ) const noexcept {
		if ( cmd == nil || psoGsProject_ == nil || psoGsComposite_ == nil || gsSplatsBuf_ == nil ||
			 gsProjectedBuf_ == nil || gsTileCountsBuf_ == nil || gsTileIndicesBuf_ == nil ||
			 sharedOutPixelsBuf_ == nil || sharedOutTex_ == nil ) {
			return false;
		}
		const uint32_t splatCount = std::min( params.countsAndTiles.x, cfg_.gsMaxSplats );
		const uint32_t tX = std::min( params.countsAndTiles.y, tilesX_ );
		const uint32_t tY = std::min( params.countsAndTiles.z, tilesY_ );
		const uint32_t maxPerTile =
			std::min( std::min( params.countsAndTiles.w, cfg_.gsMaxSplatsPerTile ), kModeGsMaxTileSplats );
		const float rawW = std::isfinite( params.screenAndFocal.x ) ? params.screenAndFocal.x : 0.0f;
		const float rawH = std::isfinite( params.screenAndFocal.y ) ? params.screenAndFocal.y : 0.0f;
		const float safeW = std::clamp( rawW, 0.0f, float( cfg_.renderWidth ) );
		const float safeH = std::clamp( rawH, 0.0f, float( cfg_.renderHeight ) );
		if ( tX == 0u || tY == 0u || static_cast<uint32_t>( safeW ) == 0u ||
			 static_cast<uint32_t>( safeH ) == 0u ) {
			return false;
		}
		GaussianSplatParamsGpu safeParams = params;
		safeParams.screenAndFocal.x = safeW;
		safeParams.screenAndFocal.y = safeH;
		safeParams.countsAndTiles = simd_make_uint4( splatCount, tX, tY, maxPerTile );

		// Clear tile splat counters on GPU with zero CPU stall.
		id<MTLBlitCommandEncoder> blit = [cmd blitCommandEncoder];
		if ( blit == nil ) {
			return false;
		}
		[blit fillBuffer:gsTileCountsBuf_
				   range:NSMakeRange( 0u, size_t( tX ) * size_t( tY ) * sizeof( uint32_t ) )
				   value:0u];
		[blit endEncoding];

		if ( splatCount > 0u ) {
			id<MTLComputeCommandEncoder> projEnc = [cmd computeCommandEncoder];
			if ( projEnc == nil ) {
				return false;
			}
			[projEnc setComputePipelineState:psoGsProject_];
			[projEnc setBytes:&safeParams length:sizeof( safeParams ) atIndex:0u];
			[projEnc setBuffer:gsSplatsBuf_ offset:0u atIndex:1u];
			[projEnc setBuffer:gsProjectedBuf_ offset:0u atIndex:2u];
			[projEnc setBuffer:gsTileCountsBuf_ offset:0u atIndex:3u];
			[projEnc setBuffer:gsTileIndicesBuf_ offset:0u atIndex:4u];
			[projEnc dispatchThreads:MTLSizeMake( splatCount, 1u, 1u )
				threadsPerThreadgroup:MTLSizeMake( 128u, 1u, 1u )];
			[projEnc endEncoding];
		}

		// Uniform 16x16 threadgroups for in-threadgroup Bitonic depth sort & alpha compositing.
		id<MTLComputeCommandEncoder> compEnc = [cmd computeCommandEncoder];
		if ( compEnc == nil ) {
			return false;
		}
		[compEnc setComputePipelineState:psoGsComposite_];
		[compEnc setBytes:&safeParams length:sizeof( safeParams ) atIndex:0u];
		[compEnc setBuffer:gsProjectedBuf_ offset:0u atIndex:1u];
		[compEnc setBuffer:gsTileCountsBuf_ offset:0u atIndex:2u];
		[compEnc setBuffer:gsTileIndicesBuf_ offset:0u atIndex:3u];
		[compEnc setBuffer:sharedOutPixelsBuf_ offset:0u atIndex:4u];
		[compEnc setTexture:sharedOutTex_ atIndex:0u];
		[compEnc dispatchThreadgroups:MTLSizeMake( tX, tY, 1u )
				threadsPerThreadgroup:MTLSizeMake( kModeTileSize, kModeTileSize, 1u )];
		[compEnc endEncoding];
		return true;
	}

	[[nodiscard]] std::span<const ProjectedSplat2DGpu> projectedSplats( uint32_t count ) const noexcept {
		if ( gsProjectedBuf_ == nil ) {
			return {};
		}
		return std::span<const ProjectedSplat2DGpu>(
			static_cast<const ProjectedSplat2DGpu*>( gsProjectedBuf_.contents ),
			std::min( count, cfg_.gsMaxSplats ) );
	}

	// ---- Mode 4: Non-Euclidean Portals ----
	void uploadPortalSamples( std::span<const PortalSampleInputGpu> samples ) noexcept {
		if ( portalSamplesBuf_ == nil || samples.empty() ) {
			return;
		}
		const size_t n = std::min( samples.size(), size_t( cfg_.renderWidth ) * size_t( cfg_.renderHeight ) );
		std::memcpy( portalSamplesBuf_.contents, samples.data(), n * sizeof( PortalSampleInputGpu ) );
	}

	bool encodePortalProjectionPass( id<MTLCommandBuffer> cmd,
									 const PortalRenderParamsGpu& params ) const noexcept {
		if ( cmd == nil || psoPortal_ == nil || portalSamplesBuf_ == nil || sharedOutPixelsBuf_ == nil ||
			 sharedOutTex_ == nil ) {
			return false;
		}
		const uint32_t w = std::min( params.dimsAndMeta.x, cfg_.renderWidth );
		const uint32_t h = std::min( params.dimsAndMeta.y, cfg_.renderHeight );
		if ( w == 0u || h == 0u ) {
			return false;
		}
		PortalRenderParamsGpu safeParams = params;
		safeParams.dimsAndMeta.x = w;
		safeParams.dimsAndMeta.y = h;
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		if ( enc == nil ) {
			return false;
		}
		[enc setComputePipelineState:psoPortal_];
		[enc setBytes:&safeParams length:sizeof( safeParams ) atIndex:0u];
		[enc setBuffer:portalSamplesBuf_ offset:0u atIndex:1u];
		[enc setBuffer:sharedOutPixelsBuf_ offset:0u atIndex:2u];
		[enc setTexture:sharedOutTex_ atIndex:0u];
		[enc dispatchThreads:MTLSizeMake( w, h, 1u ) threadsPerThreadgroup:MTLSizeMake( 16u, 8u, 1u )];
		[enc endEncoding];
		return true;
	}

	// ---- Mode 5: Stereo XR / VisionOS Foveated Rendering ----
	bool encodeXrFoveatedPass( id<MTLCommandBuffer> cmd, const XrEyeViewGpu& eye ) const noexcept {
		if ( cmd == nil || psoXrClassify_ == nil || psoXrShade_ == nil || xrTileTiersBuf_ == nil ||
			 xrStatsBuf_ == nil || sharedOutPixelsBuf_ == nil || sharedOutTex_ == nil ) {
			return false;
		}
		const uint32_t w = std::min( eye.eyeViewportAndPad.y, cfg_.renderWidth );
		const uint32_t h = std::min( eye.eyeViewportAndPad.z, cfg_.renderHeight );
		const uint32_t tX = std::min( eye.eyeViewportAndPad.w & 0xFFFFu, tilesX_ );
		const uint32_t tY = std::min( ( eye.eyeViewportAndPad.w >> 16u ) & 0xFFFFu, tilesY_ );
		if ( w == 0u || h == 0u || tX == 0u || tY == 0u ) {
			return false;
		}
		XrEyeViewGpu safeEye = eye;
		safeEye.eyeViewportAndPad =
			simd_make_uint4( eye.eyeViewportAndPad.x, w, h, ( tX & 0xFFFFu ) | ( ( tY & 0xFFFFu ) << 16u ) );

		id<MTLBlitCommandEncoder> blit = [cmd blitCommandEncoder];
		if ( blit == nil ) {
			return false;
		}
		[blit fillBuffer:xrStatsBuf_ range:NSMakeRange( 0u, sizeof( XrFoveaStatsGpu ) ) value:0u];
		[blit endEncoding];

		id<MTLComputeCommandEncoder> clsEnc = [cmd computeCommandEncoder];
		if ( clsEnc == nil ) {
			return false;
		}
		[clsEnc setComputePipelineState:psoXrClassify_];
		[clsEnc setBytes:&safeEye length:sizeof( safeEye ) atIndex:0u];
		[clsEnc setBuffer:xrTileTiersBuf_ offset:0u atIndex:1u];
		[clsEnc setBuffer:xrStatsBuf_ offset:0u atIndex:2u];
		[clsEnc dispatchThreads:MTLSizeMake( tX, tY, 1u ) threadsPerThreadgroup:MTLSizeMake( 8u, 8u, 1u )];
		[clsEnc endEncoding];

		id<MTLComputeCommandEncoder> shdEnc = [cmd computeCommandEncoder];
		if ( shdEnc == nil ) {
			return false;
		}
		[shdEnc setComputePipelineState:psoXrShade_];
		[shdEnc setBytes:&safeEye length:sizeof( safeEye ) atIndex:0u];
		[shdEnc setBuffer:xrTileTiersBuf_ offset:0u atIndex:1u];
		[shdEnc setBuffer:sharedOutPixelsBuf_ offset:0u atIndex:2u];
		[shdEnc setTexture:sharedOutTex_ atIndex:0u];
		[shdEnc dispatchThreadgroups:MTLSizeMake( tX, tY, 1u )
			   threadsPerThreadgroup:MTLSizeMake( kModeTileSize, kModeTileSize, 1u )];
		[shdEnc endEncoding];
		return true;
	}

	[[nodiscard]] XrFoveaStatsGpu xrFoveationStats() const noexcept {
		XrFoveaStatsGpu s{};
		if ( xrStatsBuf_ != nil ) {
			std::memcpy( &s, xrStatsBuf_.contents, sizeof( s ) );
		}
		return s;
	}

	[[nodiscard]] std::span<const uint8_t> xrTileTiers() const noexcept {
		if ( xrTileTiersBuf_ == nil ) {
			return {};
		}
		return std::span<const uint8_t>( static_cast<const uint8_t*>( xrTileTiersBuf_.contents ),
										 size_t( tilesX_ ) * size_t( tilesY_ ) );
	}

	// ---- Mode 6: Multi-Sensor Imaging ----
	void uploadSensorInputs( std::span<const SensorPixelInputGpu> inputs ) noexcept {
		if ( sensorInputBuf_ == nil || inputs.empty() ) {
			return;
		}
		const size_t n = std::min( inputs.size(), size_t( cfg_.renderWidth ) * size_t( cfg_.renderHeight ) );
		std::memcpy( sensorInputBuf_.contents, inputs.data(), n * sizeof( SensorPixelInputGpu ) );
	}

	bool encodeMultiSensorPass( id<MTLCommandBuffer> cmd, const SensorModeParamsGpu& params ) const noexcept {
		if ( cmd == nil || psoSensor_ == nil || sensorInputBuf_ == nil || sharedOutPixelsBuf_ == nil ||
			 sharedOutTex_ == nil ) {
			return false;
		}
		const uint32_t w = std::min( params.modeAndDims.y, cfg_.renderWidth );
		const uint32_t h = std::min( params.modeAndDims.z, cfg_.renderHeight );
		if ( w == 0u || h == 0u ) {
			return false;
		}
		SensorModeParamsGpu safeParams = params;
		safeParams.modeAndDims.y = w;
		safeParams.modeAndDims.z = h;
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		if ( enc == nil ) {
			return false;
		}
		[enc setComputePipelineState:psoSensor_];
		[enc setBytes:&safeParams length:sizeof( safeParams ) atIndex:0u];
		[enc setBuffer:sensorInputBuf_ offset:0u atIndex:1u];
		[enc setBuffer:sharedOutPixelsBuf_ offset:0u atIndex:2u];
		[enc setTexture:sharedOutTex_ atIndex:0u];
		[enc dispatchThreads:MTLSizeMake( w, h, 1u ) threadsPerThreadgroup:MTLSizeMake( 16u, 8u, 1u )];
		[enc endEncoding];
		return true;
	}

private:
	static void setError( std::string* out, const std::string& msg ) {
		if ( out != nullptr ) {
			*out = msg;
		}
	}

	Stylized2DPortalXrSensorConfig cfg_{};
	uint32_t enabledModesMask_ = kRenderModeNone;
	size_t gpuAllocatedBytes_ = 0u;
	uint32_t tilesX_ = 0u;
	uint32_t tilesY_ = 0u;

	id<MTLDevice> device_ = nil;
	id<MTLTexture> sharedOutTex_ = nil;
	id<MTLBuffer> sharedOutPixelsBuf_ = nil;

	id<MTLComputePipelineState> psoNpr_ = nil;
	id<MTLBuffer> nprInputBuf_ = nil;

	id<MTLComputePipelineState> pso2D_ = nil;
	id<MTLBuffer> sprites2DBuf_ = nil;
	id<MTLBuffer> lights2DBuf_ = nil;
	id<MTLBuffer> occluders2DBuf_ = nil;
	id<MTLBuffer> tiles2DBuf_ = nil;

	id<MTLComputePipelineState> psoGsProject_ = nil;
	id<MTLComputePipelineState> psoGsComposite_ = nil;
	id<MTLBuffer> gsSplatsBuf_ = nil;
	id<MTLBuffer> gsProjectedBuf_ = nil;
	id<MTLBuffer> gsTileCountsBuf_ = nil;
	id<MTLBuffer> gsTileIndicesBuf_ = nil;

	id<MTLComputePipelineState> psoPortal_ = nil;
	id<MTLBuffer> portalSamplesBuf_ = nil;

	id<MTLComputePipelineState> psoXrClassify_ = nil;
	id<MTLComputePipelineState> psoXrShade_ = nil;
	id<MTLBuffer> xrTileTiersBuf_ = nil;
	id<MTLBuffer> xrStatsBuf_ = nil;

	id<MTLComputePipelineState> psoSensor_ = nil;
	id<MTLBuffer> sensorInputBuf_ = nil;
};

#endif // __OBJC__

} // namespace engine::render::modes
