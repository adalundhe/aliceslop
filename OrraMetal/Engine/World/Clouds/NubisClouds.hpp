#pragma once

#include "Engine/Core/Config.hpp"
#include "Engine/World/Clouds/NubisClouds.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace engine::world::clouds {

// ============================================================================
// Decima Nubis + Nubis^3 Host State, Weather Presets & Internal Lightning Sim
//
// Owns time-of-day/weather parameters, superstorm vortex evolution, internal
// thunderhead lightning flashes, and 4x4 temporal frame state. Zero heavy 3D
// disk textures are loaded; startup dispatches synthesize all GPU volumes.
// ============================================================================

enum class NubisWeatherPreset : uint32_t { Clear = 0, FairCumulus = 1, OvercastStratus = 2, Superstorm = 3 };

struct NubisCloudConfig {
	float coverage = 0.56f;			  // regional coverage bias [0..1]
	float precipitation = 0.24f;	  // absorption / rain darkening [0..1]
	float cloudType = 0.55f;		  // 0=stratus, 0.5=stratocumulus, 1=cumulonimbus
	float seed = 1.0f;				  // deterministic procedural noise seed
	float cloudBottomM = 1500.0f;	  // tropospheric condensation base (m)
	float cloudTopM = 5000.0f;		  // cumulonimbus anvil ceiling (m)
	float planetRadiusM = 6360000.0f; // planetary shell radius (m)
	float detailScale = 1.0f;		  // high-frequency Worley erosion frequency multiplier
	float extinctionScale = 0.009f;	  // Beer-Lambert tropospheric extinction coefficient (m^-1)
	float powderStrength = 1.0f;	  // Decima Powder in-scatter edge darkening [0..1]
	float silverLiningBoost = 0.85f;  // extra forward-scattering rim gain near sun/moon
	simd_float2 windDir = { 0.866f, 0.5f };
	float windSpeedMps = 14.0f;		   // horizontal drift speed (m/s)
	float windTopShearM = 650.0f;	   // upper-altitude downwind shear offset (m)
	float weatherTileSpanM = 36000.0f; // world span of 512^2 weather tile (m)
	simd_float3 vortexCenterM = { 6500.0f, 0.0f, 2800.0f };
	float vortexRadiusM = 5500.0f;
	float vortexSwirlRate = 0.55f;	  // rad/sec cyclonic spin rate
	float superstormIntensity = 0.0f; // [0..1]
	simd_float3 nearFieldAnchorM = { 0.0f, 0.0f, 120.0f };
	simd_float3 nearFieldHalfExtM = { 180.0f, 180.0f, 90.0f };
	float nearFieldRadiusM = kNubisNearFieldRadiusM;
	float nearFieldDensityScale = 1.0f;
	simd_float3 aerialHorizonColor = { 0.42f, 0.56f, 0.78f };
	float aerialExtinctionPerM = 2.6e-5f; // analytical atmospheric haze blending over tens of km
	uint32_t maxFarSteps = 48u;
	float depthDiscontinuityThresh = 0.04f;
	float temporalBlendAlpha = 0.25f;
	bool enableTemporal = true;
	bool enableNearFieldSdf = true;
	bool enableAerialPerspective = true;
	bool forceFullEval = false;

	[[nodiscard]] static engine::core::ConfigResult<NubisCloudConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		NubisCloudConfig cfg{};
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		cfg.coverage = r.requireFloat( "coverage", 0.f, 1.f );
		cfg.precipitation = r.requireFloat( "precipitation", 0.f, 1.f );
		cfg.cloudType = r.requireFloat( "cloud_type", 0.f, 1.f );
		cfg.seed = r.requireFloat( "seed", -1e6f, 1e6f );
		cfg.cloudBottomM = r.requireFloat( "cloud_bottom_m", 100.f, 20000.f );
		cfg.cloudTopM = r.requireFloat( "cloud_top_m", 500.f, 40000.f );
		cfg.planetRadiusM = r.requireFloat( "planet_radius_m", 100000.f, 1e8f );
		cfg.detailScale = r.requireFloat( "detail_scale", 0.01f, 16.f );
		cfg.extinctionScale = r.requireFloat( "extinction_scale", 0.f, 1.f );
		cfg.powderStrength = r.requireFloat( "powder_strength", 0.f, 2.f );
		cfg.silverLiningBoost = r.requireFloat( "silver_lining_boost", 0.f, 8.f );
		float wdir[2]{};
		r.requireFloatArray( "wind_dir", wdir, -1.f, 1.f );
		cfg.windDir = simd_float2{ wdir[0], wdir[1] };
		cfg.windSpeedMps = r.requireFloat( "wind_speed_mps", 0.f, 200.f );
		cfg.windTopShearM = r.requireFloat( "wind_top_shear_m", -10000.f, 10000.f );
		cfg.weatherTileSpanM = r.requireFloat( "weather_tile_span_m", 500.f, 500000.f );
		cfg.vortexCenterM = r.requireVec3As<simd_float3>( "vortex_center_m", -1e6f, 1e6f );
		cfg.vortexRadiusM = r.requireFloat( "vortex_radius_m", 100.f, 200000.f );
		cfg.vortexSwirlRate = r.requireFloat( "vortex_swirl_rate", -10.f, 10.f );
		cfg.superstormIntensity = r.requireFloat( "superstorm_intensity", 0.f, 1.f );
		cfg.nearFieldAnchorM = r.requireVec3As<simd_float3>( "near_field_anchor_m", -1e6f, 1e6f );
		cfg.nearFieldHalfExtM = r.requireVec3As<simd_float3>( "near_field_half_ext_m", 1.f, 50000.f );
		cfg.nearFieldRadiusM = r.requireFloat( "near_field_radius_m", 1.f, 50000.f );
		cfg.nearFieldDensityScale = r.requireFloat( "near_field_density_scale", 0.f, 16.f );
		cfg.aerialHorizonColor = r.requireVec3As<simd_float3>( "aerial_horizon_color", 0.f, 4.f );
		cfg.aerialExtinctionPerM = r.requireFloat( "aerial_extinction_per_m", 0.f, 0.1f );
		cfg.maxFarSteps = r.requireUint( "max_far_steps", 4u, 256u );
		cfg.depthDiscontinuityThresh = r.requireFloat( "depth_discontinuity_thresh", 0.f, 1.f );
		cfg.temporalBlendAlpha = r.requireFloat( "temporal_blend_alpha", 0.01f, 1.f );
		cfg.enableTemporal = r.requireBool( "enable_temporal" );
		cfg.enableNearFieldSdf = r.requireBool( "enable_near_field_sdf" );
		cfg.enableAerialPerspective = r.requireBool( "enable_aerial_perspective" );
		cfg.forceFullEval = r.requireBool( "force_full_eval" );
		if ( auto status = r.finishStrict(); !status )
			return engine::core::configErr<NubisCloudConfig>( std::move( status ).error() );
		return engine::core::configOk<NubisCloudConfig>( cfg );
	}
};

struct NubisCameraFrame {
	simd_float4x4 viewProj = matrix_identity_float4x4;
	simd_float4x4 invViewProj = matrix_identity_float4x4;
	simd_float3 cameraPosCm = { 0.0f, 0.0f, 170.0f };
	float nearPlaneCm = 10.0f;
	uint32_t width = 1920u;
	uint32_t height = 1080u;
};

struct NubisLightingState {
	simd_float3 sunDir = { 0.45f, 0.20f, 0.87f }; // unit Z-up direction to sun/moon
	float sunIntensity = 6.5f;
	simd_float3 sunColor = { 1.0f, 0.94f, 0.86f };
	simd_float3 ambientBottom = { 0.14f, 0.17f, 0.22f };
	simd_float3 ambientTop = { 0.48f, 0.62f, 0.86f };
};

class NubisCloudSystem {
	NubisCloudConfig cfg{};
	std::array<NubisLightningBolt, kNubisMaxLightningBolts> bolts{};
	uint32_t activeBolts = 0u;
	uint32_t frameIndex = 0u;
	float timeSec = 0.0f;
	simd_float4x4 prevViewProj = matrix_identity_float4x4;
	bool hasHistory = false;

	static simd_float2 normalize2( simd_float2 v ) noexcept {
		const float len = std::hypot( v.x, v.y );
		return ( len > 1e-6f ) ? ( v / len ) : simd_float2{ 1.0f, 0.0f };
	}

	static simd_float3 normalize3( simd_float3 v ) noexcept {
		const float len = simd_length( v );
		return ( len > 1e-6f ) ? ( v / len ) : simd_float3{ 0.0f, 0.0f, 1.0f };
	}

	static bool matricesEqual( simd_float4x4 a, simd_float4x4 b ) noexcept {
		return simd_all( a.columns[0] == b.columns[0] ) && simd_all( a.columns[1] == b.columns[1] ) &&
			   simd_all( a.columns[2] == b.columns[2] ) && simd_all( a.columns[3] == b.columns[3] );
	}

public:
	NubisCloudSystem() = default;

	NubisCloudConfig& config() noexcept { return cfg; }
	const NubisCloudConfig& config() const noexcept { return cfg; }
	uint32_t currentFrame() const noexcept { return frameIndex; }
	float currentTimeSec() const noexcept { return timeSec; }
	uint32_t lightningCount() const noexcept { return activeBolts; }

	void applyPreset( NubisWeatherPreset preset ) noexcept {
		switch ( preset ) {
			case NubisWeatherPreset::Clear:
				cfg.coverage = 0.24f;
				cfg.precipitation = 0.06f;
				cfg.cloudType = 0.30f;
				cfg.superstormIntensity = 0.0f;
				cfg.windSpeedMps = 8.0f;
				cfg.windTopShearM = 350.0f;
				break;
			case NubisWeatherPreset::FairCumulus:
				cfg.coverage = 0.56f;
				cfg.precipitation = 0.22f;
				cfg.cloudType = 0.55f;
				cfg.superstormIntensity = 0.0f;
				cfg.windSpeedMps = 14.0f;
				cfg.windTopShearM = 650.0f;
				break;
			case NubisWeatherPreset::OvercastStratus:
				cfg.coverage = 0.84f;
				cfg.precipitation = 0.58f;
				cfg.cloudType = 0.18f;
				cfg.superstormIntensity = 0.0f;
				cfg.windSpeedMps = 16.0f;
				cfg.windTopShearM = 480.0f;
				break;
			case NubisWeatherPreset::Superstorm:
				cfg.coverage = 0.88f;
				cfg.precipitation = 0.85f;
				cfg.cloudType = 0.96f;
				cfg.superstormIntensity = 1.0f;
				cfg.windSpeedMps = 32.0f;
				cfg.windTopShearM = 1100.0f;
				break;
		}
	}

	void resetTemporalHistory() noexcept {
		frameIndex = 0u;
		hasHistory = false;
	}

	void clearLightning() noexcept {
		activeBolts = 0u;
		for ( auto& b : bolts )
			b = NubisLightningBolt{};
	}

	// Injects an internal point-light lightning flash inside a thunderhead (world metres, Z-up).
	bool addLightningBolt( simd_float3 posM, float radiusM, simd_float3 hdrColor, float intensity ) noexcept {
		if ( activeBolts >= kNubisMaxLightningBolts )
			return false;
		bolts[activeBolts++] =
			NubisLightningBolt{ simd_make_float4( posM, std::max( radiusM, 10.0f ) ),
								simd_make_float4( hdrColor, std::clamp( intensity, 0.0f, 1.0f ) ) };
		return true;
	}

	// Advances wind, vortex animation, and internal superstorm lightning flash decay.
	void tick( float dtSec ) noexcept {
		if ( dtSec <= 0.0f )
			return;
		timeSec += dtSec;
		const float decay = std::exp( -dtSec * 6.5f );
		uint32_t alive = 0u;
		for ( uint32_t i = 0u; i < activeBolts; ++i ) {
			bolts[i].colorIntensity.w *= decay;
			if ( bolts[i].colorIntensity.w > 0.005f )
				bolts[alive++] = bolts[i];
		}
		activeBolts = alive;
	}

	static simd_uint2 quarterDimensions( uint32_t fullWidth, uint32_t fullHeight ) noexcept {
		return simd_uint2{ ( fullWidth + kNubisTemporalBlock - 1u ) / kNubisTemporalBlock,
						   ( fullHeight + kNubisTemporalBlock - 1u ) / kNubisTemporalBlock };
	}

	// Each 8x8 threadgroup in nubisTemporalResolveFast evaluates 16x16 full-res pixels (2x2 per thread).
	static simd_uint2 resolveFastThreadgroups( uint32_t fullWidth, uint32_t fullHeight ) noexcept {
		return simd_uint2{ ( fullWidth + 15u ) / 16u, ( fullHeight + 15u ) / 16u };
	}

	NubisSynthParams makeSynthParams() const noexcept {
		NubisSynthParams s{};
		s.weatherOriginScale =
			simd_float4{ cfg.vortexCenterM.x, cfg.vortexCenterM.y, cfg.weatherTileSpanM, timeSec };
		s.coverageParams =
			simd_float4{ std::clamp( cfg.coverage, 0.0f, 1.0f ), std::clamp( cfg.precipitation, 0.0f, 1.0f ),
						 std::clamp( cfg.cloudType, 0.0f, 1.0f ), cfg.seed };
		const float invSpan = 1.0f / std::max( cfg.weatherTileSpanM, 1000.0f );
		auto wrapUnit = []( float v ) noexcept { return v - std::floor( v ); };
		s.vortexParams = simd_float4{ wrapUnit( cfg.vortexCenterM.x * invSpan + 0.5f ),
									  wrapUnit( cfg.vortexCenterM.y * invSpan + 0.5f ),
									  std::clamp( cfg.vortexRadiusM * invSpan, 0.05f, 0.48f ),
									  std::clamp( cfg.superstormIntensity, 0.0f, 1.0f ) };
		s.sdfBoxHalfExtM = simd_make_float4( cfg.nearFieldHalfExtM, cfg.nearFieldDensityScale );
		return s;
	}

	NubisParams makeFrameParams( const NubisCameraFrame& cam, const NubisLightingState& light ) noexcept {
		NubisParams p{};
		const bool isStaticCam = hasHistory && matricesEqual( prevViewProj, cam.viewProj );
		p.invViewProj = cam.invViewProj;
		p.prevViewProj = hasHistory ? prevViewProj : cam.viewProj;
		p.currClipToPrevClip = ( !hasHistory || isStaticCam ) ? matrix_identity_float4x4
															  : simd_mul( prevViewProj, cam.invViewProj );
		p.cameraPosCm = simd_make_float4( cam.cameraPosCm, cam.nearPlaneCm );
		p.sunDirIntensity = simd_make_float4( normalize3( light.sunDir ), light.sunIntensity );
		p.sunColor = simd_make_float4( light.sunColor, cfg.silverLiningBoost );
		p.ambientBottom = simd_make_float4( light.ambientBottom, std::clamp( cfg.powderStrength, 0.0f, 1.0f ) );
		p.ambientTop = simd_make_float4( light.ambientTop, std::max( cfg.extinctionScale, 0.001f ) );
		p.layerAltitudeM = simd_float4{ cfg.cloudBottomM, cfg.cloudTopM, cfg.planetRadiusM, cfg.detailScale };
		const simd_float2 wDir = normalize2( cfg.windDir );
		p.windAndTime = simd_float4{ wDir.x, wDir.y, cfg.windSpeedMps, timeSec };
		p.windShearVortex = simd_float4{ cfg.windTopShearM, cfg.vortexSwirlRate, cfg.vortexRadiusM,
										 std::clamp( cfg.superstormIntensity, 0.0f, 1.0f ) };
		p.vortexCenterM = simd_make_float4( cfg.vortexCenterM, cfg.weatherTileSpanM );
		p.nearFieldAnchorM = simd_make_float4( cfg.nearFieldAnchorM, cfg.nearFieldRadiusM );
		p.nearFieldHalfExtM = simd_make_float4( cfg.nearFieldHalfExtM, cfg.nearFieldDensityScale );
		p.aerialPerspective =
			simd_make_float4( cfg.aerialHorizonColor, std::max( cfg.aerialExtinctionPerM, 0.0f ) );
		p.renderConfig = simd_float4{ float( cam.width ), float( cam.height ), cfg.depthDiscontinuityThresh,
									  cfg.temporalBlendAlpha };

		// Precompute sky reprojection depth and planetary reciprocal constants once on CPU.
		const float reprojDistCm = std::max( cfg.cloudBottomM * 2.5f, 3500.0f ) * kNubisMToCm;
		const simd_float4 cMid = simd_mul( cam.invViewProj, simd_float4{ 0.0f, 0.0f, 0.5f, 1.0f } );
		const simd_float3 cMidW =
			simd_float3{ cMid.x, cMid.y, cMid.z } / ( ( std::abs( cMid.w ) > 1e-6f ) ? cMid.w : 1.0f );
		const simd_float3 camFwd = normalize3( cMidW - cam.cameraPosCm );
		const simd_float4 skyClip =
			simd_mul( cam.viewProj, simd_make_float4( cam.cameraPosCm + camFwd * reprojDistCm, 1.0f ) );
		const float skyReprojDepth =
			( std::abs( skyClip.w ) > 1e-6f ) ? ( skyClip.z / skyClip.w ) : ( cam.nearPlaneCm / reprojDistCm );
		const float midAltM = 0.5f * ( cfg.cloudBottomM + cfg.cloudTopM );
		const float invTwoRPlanet = 0.5f / std::max( cfg.planetRadiusM + midAltM, 1000.0f );
		const float invLayerThick = 1.0f / std::max( cfg.cloudTopM - cfg.cloudBottomM, 1.0f );
		const float invWeatherSpan = 1.0f / std::max( cfg.weatherTileSpanM, 1000.0f );
		p.precompParams = simd_float4{ skyReprojDepth, invTwoRPlanet, invLayerThick, invWeatherSpan };

		uint32_t flags = 0u;
		if ( cfg.enableTemporal )
			flags |= kNubisFlagTemporal;
		if ( cfg.forceFullEval )
			flags |= kNubisFlagForceFullEval;
		if ( cfg.enableNearFieldSdf )
			flags |= kNubisFlagNearFieldSdf;
		if ( cfg.superstormIntensity > 0.001f )
			flags |= kNubisFlagSuperstorm;
		if ( cfg.enableAerialPerspective )
			flags |= kNubisFlagAerialPerspective;
		if ( isStaticCam )
			flags |= kNubisFlagStaticCamera;
		p.frameAndFlags = simd_uint4{ frameIndex, activeBolts, cfg.maxFarSteps, flags };
		for ( uint32_t i = 0u; i < kNubisMaxLightningBolts; ++i )
			p.bolts[i] = bolts[i];

		prevViewProj = cam.viewProj;
		hasHistory = true;
		++frameIndex;
		return p;
	}
};

} // namespace engine::world::clouds
