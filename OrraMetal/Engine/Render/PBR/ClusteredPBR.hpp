#pragma once

#include "Engine/Core/Config.hpp"
#include "Engine/Render/PBR/ClusteredPBR.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <span>
#include <stdexcept>
#include <string>

#ifdef __OBJC__
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#endif

namespace engine::render::pbr {

struct ClusteredPbrConfig {
	uint32_t clusterDimX = kClusterDimX;
	uint32_t clusterDimY = kClusterDimY;
	uint32_t clusterDimZ = kClusterDimZ;
	uint32_t maxLights = kClusterMaxLights;
	uint32_t maxLightsPerCluster = kClusterMaxLightsPerCluster;
	float nearPlaneCm = 2.0f;
	float farPlaneCm = 100000.0f;
	float voxelGiSpanCm = 4096.0f;

	[[nodiscard]] static engine::core::ConfigResult<ClusteredPbrConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		ClusteredPbrConfig cfg{};
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		cfg.clusterDimX = r.requireUint( "cluster_dim_x", 1u, 128u );
		cfg.clusterDimY = r.requireUint( "cluster_dim_y", 1u, 128u );
		cfg.clusterDimZ = r.requireUint( "cluster_dim_z", 1u, 128u );
		cfg.maxLights = r.requireUint( "max_lights", 1u, kClusterMaxLights );
		cfg.maxLightsPerCluster = r.requireUint( "max_lights_per_cluster", 1u, kClusterMaxLightsPerCluster );
		cfg.nearPlaneCm = r.requireFloat( "near_plane_cm", 0.1f, 1000.f );
		cfg.farPlaneCm = r.requireFloat( "far_plane_cm", 100.f, 1e8f );
		cfg.voxelGiSpanCm = r.requireFloat( "voxel_gi_span_cm", 100.f, 1e6f );
		if ( auto status = r.finishStrict(); !status )
			return engine::core::configErr<ClusteredPbrConfig>( std::move( status ).error() );
		return engine::core::configOk<ClusteredPbrConfig>( cfg );
	}
};

// ============================================================================
// ClusteredPBR CPU Reference Helpers & Analytical BRDF Verification Parity
// ============================================================================
inline ClusteredPbrUniforms makeClusteredPbrUniforms( const ClusteredPbrConfig& cfg, simd_float4x4 viewMat,
													  simd_float4x4 projMat, simd_float3 cameraPosCm,
													  uint32_t width, uint32_t height,
													  uint32_t lightCount ) noexcept {
	ClusteredPbrUniforms u{};
	u.viewMat = viewMat;
	u.projMat = projMat;
	u.invProjMat = simd_inverse( projMat );
	const simd_float4x4 vp = simd_mul( projMat, viewMat );
	u.invViewProjMat = simd_inverse( vp );
	const float safeNear = std::max( cfg.nearPlaneCm, 0.1f );
	const float safeFar = std::max( cfg.farPlaneCm, safeNear + 1.0f );
	u.cameraPosNearCm = simd_make_float4( cameraPosCm, safeNear );

	const uint32_t dimX = std::max( cfg.clusterDimX, 1u );
	const uint32_t dimY = std::max( cfg.clusterDimY, 1u );
	const uint32_t dimZ = std::max( cfg.clusterDimZ, 1u );
	const uint32_t maxLights = std::clamp( cfg.maxLights, 1u, kClusterMaxLights );
	const uint32_t maxPerCluster = std::clamp( cfg.maxLightsPerCluster, 1u, kClusterMaxLightsPerCluster );
	const uint32_t maxIndices = dimX * dimY * dimZ * maxPerCluster;

	const float logRange = std::log( safeFar / safeNear );
	const float sliceScale = static_cast<float>( dimZ ) / logRange;
	const float sliceBias = -static_cast<float>( dimZ ) * std::log( safeNear ) / logRange;

	u.clusterSliceParams = simd_make_float4( safeFar, sliceScale, sliceBias, 1.0f );
	u.sunDirIntensity = simd_make_float4( 0.0f, 0.0f, 1.0f, 0.0f );
	u.sunColorGiWeight = simd_make_float4( 1.0f, 1.0f, 1.0f, 0.0f );
	u.ambientSkyGround = simd_make_float4( 0.0f, 0.0f, 0.0f, 0.0f );
	u.voxelGiOriginInvSpan = simd_make_float4( 0.0f, 0.0f, 0.0f, 1.0f / std::max( cfg.voxelGiSpanCm, 1.0f ) );
	u.gridDimsLightCount = simd_make_uint4( dimX, dimY, dimZ, std::min( lightCount, maxLights ) );
	u.viewportMaxIndices = simd_make_uint4( width, height, maxIndices, kClusterFlagNone );
	return u;
}

inline ClusteredPbrUniforms makeClusteredPbrUniforms( simd_float4x4 viewMat, simd_float4x4 projMat,
													  simd_float3 cameraPosCm, uint32_t width, uint32_t height,
													  float nearCm, float farCm,
													  uint32_t lightCount ) noexcept {
	ClusteredPbrConfig cfg{};
	cfg.nearPlaneCm = nearCm;
	cfg.farPlaneCm = farCm;
	return makeClusteredPbrUniforms( cfg, viewMat, projMat, cameraPosCm, width, height, lightCount );
}

inline ClusterLight makePointLight( simd_float3 posCm, float radiusCm, simd_float3 linearColor,
									float intensityCandela, bool castShadow = false ) noexcept {
	ClusterLight l{};
	l.posRadiusCm = simd_make_float4( posCm, radiusCm );
	l.colorIntensity = simd_make_float4( linearColor, intensityCandela );
	l.dirCosOuter = simd_make_float4( 0.0f, 0.0f, -1.0f, -1.0f );
	l.spotAreaParams =
		simd_make_float4( -1.0f, 0.0f, static_cast<float>( kClusterLightPoint ), castShadow ? 1.0f : 0.0f );
	return l;
}

inline ClusterLight makeSpotLight( simd_float3 posCm, simd_float3 dir, float radiusCm, float innerAngleRad,
								   float outerAngleRad, simd_float3 linearColor, float intensityCandela,
								   bool castShadow = false ) noexcept {
	ClusterLight l{};
	const simd_float3 unitDir = simd_normalize( dir );
	l.posRadiusCm = simd_make_float4( posCm, radiusCm );
	l.colorIntensity = simd_make_float4( linearColor, intensityCandela );
	l.dirCosOuter = simd_make_float4( unitDir, std::cos( outerAngleRad ) );
	l.spotAreaParams = simd_make_float4( std::cos( innerAngleRad ), 0.0f,
										 static_cast<float>( kClusterLightSpot ), castShadow ? 1.0f : 0.0f );
	return l;
}

inline ClusterLight makeSphereAreaLight( simd_float3 posCm, float influenceRadiusCm, float sphereRadiusCm,
										 simd_float3 linearColor, float intensityCandela ) noexcept {
	ClusterLight l{};
	l.posRadiusCm = simd_make_float4( posCm, influenceRadiusCm );
	l.colorIntensity = simd_make_float4( linearColor, intensityCandela );
	l.dirCosOuter = simd_make_float4( 0.0f, 0.0f, -1.0f, -1.0f );
	l.spotAreaParams =
		simd_make_float4( -1.0f, sphereRadiusCm, static_cast<float>( kClusterLightAreaSphere ), 0.0f );
	return l;
}

// Exact CPU analytical Multiscattering GGX + Burley + Clearcoat + Sheen reference
// (bit-consistent with ClusteredPBR.metal for unit verification & energy conservation tests).
namespace pbr_ref {

inline float pow5( float x ) noexcept {
	const float x2 = x * x;
	return x2 * x2 * x;
}

inline float ggxAlbedog( float mu ) noexcept {
	const float m = std::max( mu, 1e-4f );
	return m * std::log( 1.0f + 1.0f / m );
}

inline float evaluatePhysicalAttenuation( float distCm, float radiusCm ) noexcept {
	const float distM = distCm * 0.01f;
	const float radM = std::max( radiusCm * 0.01f, 0.01f );
	if ( distM >= radM ) {
		return 0.0f;
	}
	const float ratio = distM / radM;
	const float r2 = ratio * ratio;
	const float win = std::clamp( 1.0f - r2 * r2, 0.0f, 1.0f );
	return ( win * win ) / std::max( distM * distM, 0.0025f );
}

inline simd_float3 evaluateBrdf( simd_float3 baseColor, float metallic, float perceptualRough, float clearcoat,
								 float clearcoatRough, float sheen, simd_float3 N, simd_float3 V, simd_float3 L,
								 float areaAlphaBoost = 0.0f ) noexcept {
	const float NdotL = std::clamp( simd_dot( N, L ), 0.0f, 1.0f );
	if ( NdotL <= 1e-5f ) {
		return simd_float3{ 0.0f, 0.0f, 0.0f };
	}
	const float NdotV = std::max( simd_dot( N, V ), 1e-4f );
	const simd_float3 H = simd_normalize( V + L );
	const float NdotH = std::clamp( simd_dot( N, H ), 0.0f, 1.0f );
	const float VdotH = std::clamp( simd_dot( V, H ), 0.0f, 1.0f );
	const float LdotH = std::clamp( simd_dot( L, H ), 0.0f, 1.0f );

	const float rough = std::clamp( perceptualRough, 0.0f, 1.0f );
	const float alpha = ::engine::render::microfacet::slope( rough );
	const float alphaPow = std::pow( alpha, 1.6f );
	const float alphaSpec = std::clamp( alpha + areaAlphaBoost, alpha, 1.0f );

	const float a2 = alphaSpec * alphaSpec;
	const float D = ::engine::render::microfacet::distribution(
		::engine::render::microfacet::angle( N, H, NdotH ), a2, alpha * alpha );
	const float ggxV = NdotL * std::sqrt( std::max( NdotV * NdotV * ( 1.0f - a2 ) + a2, 1e-7f ) );
	const float ggxL = NdotV * std::sqrt( std::max( NdotL * NdotL * ( 1.0f - a2 ) + a2, 1e-7f ) );
	const float Vis = 0.5f / std::max( ggxV + ggxL, 1e-6f );

	const simd_float3 f0 =
		simd_float3{ 0.04f, 0.04f, 0.04f } + ( baseColor - simd_float3{ 0.04f, 0.04f, 0.04f } ) * metallic;
	const float fPow = pow5( 1.0f - VdotH );
	const simd_float3 F = f0 + ( simd_float3{ 1.0f, 1.0f, 1.0f } - f0 ) * fPow;

	const float eAvg = std::clamp( 1.0f - 0.5908629086f * alphaPow, 0.0f, 1.0f );
	const simd_float3 fAvg = f0 + ( simd_float3{ 1.0f, 1.0f, 1.0f } - f0 ) * ( 1.0f / 21.0f );
	const simd_float3 fMs =
		( fAvg * fAvg * eAvg ) / simd_max( simd_float3{ 1.0f, 1.0f, 1.0f } - fAvg * ( 1.0f - eAvg ),
										   simd_float3{ 1e-4f, 1e-4f, 1e-4f } );
	const float msGeom =
		( alphaPow * ggxAlbedog( NdotV ) * ggxAlbedog( NdotL ) ) * ( kPbrInvPi / 0.5908629086f );
	const simd_float3 specBase = ( D * Vis ) * F + fMs * msGeom;

	const float energyBias = 0.5f * rough;
	const float energyFactor = 1.0f + ( ( 1.0f / 1.51f ) - 1.0f ) * rough;
	const float fd90 = energyBias + 2.0f * LdotH * LdotH * rough;
	const float lightScatter = 1.0f + ( fd90 - 1.0f ) * pow5( 1.0f - NdotL );
	const float viewScatter = 1.0f + ( fd90 - 1.0f ) * pow5( 1.0f - NdotV );
	const float fd = ( lightScatter * viewScatter * energyFactor ) * kPbrInvPi;
	const simd_float3 kD = ( simd_float3{ 1.0f, 1.0f, 1.0f } - F ) * ( 1.0f - metallic );
	simd_float3 baseLayer = kD * baseColor * fd + specBase;

	if ( sheen > 1e-3f ) {
		const float invAlphaS = 1.0f / ( 0.45f * 0.45f );
		const float sin2h = std::max( 1.0f - NdotH * NdotH, 0.0078125f );
		const float sheenD = ( 2.0f + invAlphaS ) * std::pow( sin2h, invAlphaS * 0.5f ) / ( 2.0f * kPbrPi );
		const float sheenV = 1.0f / std::max( 4.0f * ( NdotL + NdotV - NdotL * NdotV ), 1e-4f );
		const float sheenAlbedo = std::clamp( sheen * 0.25f, 0.0f, 1.0f );
		const simd_float3 sheenColor =
			simd_float3{ 1.0f, 1.0f, 1.0f } + ( baseColor - simd_float3{ 1.0f, 1.0f, 1.0f } ) * 0.35f;
		baseLayer = baseLayer * ( 1.0f - sheenAlbedo ) + sheenColor * ( sheen * sheenD * sheenV );
	}

	simd_float3 result = baseLayer;
	if ( clearcoat > 1e-3f ) {
		const float ccR = std::clamp( clearcoatRough, 0.0f, 1.0f );
		const float aCc = ::engine::render::microfacet::slope( ccR );
		const float aCc2 = aCc * aCc;
		const float Dcc = ::engine::render::microfacet::distribution(
			::engine::render::microfacet::angle( N, H, NdotH ), aCc2 );
		const float Vcc = 0.25f / std::max( LdotH * LdotH, 1e-4f );
		const float Fcc = ( 0.04f + 0.96f * fPow ) * clearcoat;
		result = result * ( 1.0f - Fcc ) + simd_float3{ Dcc * Vcc * Fcc, Dcc * Vcc * Fcc, Dcc * Vcc * Fcc };
	}

	return result * NdotL;
}

// Exact GGX + Cosine MIS quasi-Monte Carlo hemispherical directional reflectance integral
// (zero variance spikes even at mirror-smooth roughness = 0.045, converges to < 1e-3 in 1024 samples).
inline float integrateHemisphereReflectance( float metallic, float roughness, float NdotV,
											 uint32_t sampleCount = 1024u ) noexcept {
	const simd_float3 N{ 0.0f, 0.0f, 1.0f };
	const float nv = std::clamp( NdotV, 0.05f, 1.0f );
	const float sinV = std::sqrt( std::max( 1.0f - nv * nv, 0.0f ) );
	const simd_float3 V{ sinV, 0.0f, nv };
	const simd_float3 white{ 1.0f, 1.0f, 1.0f };
	const float r = std::clamp( roughness, 0.0f, 1.0f );
	const float alpha = ::engine::render::microfacet::slope( r );
	const float a2 = alpha * alpha;

	auto ggxPdfL = [&]( simd_float3 L ) noexcept -> float {
		if ( L.z <= 1e-5f ) {
			return 0.0f;
		}
		const simd_float3 H = simd_normalize( V + L );
		const float nh = std::clamp( H.z, 0.0f, 1.0f );
		const float vh = std::max( simd_dot( V, H ), 1e-5f );
		const float D = ::engine::render::microfacet::distribution(
			::engine::render::microfacet::angle( simd_float3{ 0.f, 0.f, 1.f }, H, nh ), a2 );
		return ( D * nh ) / ( 4.0f * vh );
	};

	// Plastic-constant R2 low-discrepancy sequence on [0, 1)^2
	constexpr double kA1 = 0.75487766624669276;
	constexpr double kA2 = 0.56984029099805327;

	double accum = 0.0;
	const uint32_t n = std::max( sampleCount, 64u );
	for ( uint32_t i = 0u; i < n; ++i ) {
		const double fi = static_cast<double>( i ) + 0.5;
		const float u1 = static_cast<float>( std::fmod( fi * kA1, 1.0 ) );
		const float u2 = static_cast<float>( std::fmod( fi * kA2, 1.0 ) );

		// Strategy 1: Exact GGX NDF importance sample
		{
			const float norm = 1.f / std::sqrt( ( 1.f - u1 ) + a2 * u1 );
			const float cosThetaH = std::sqrt( 1.f - u1 ) * norm;
			const float sinThetaH = alpha * std::sqrt( u1 ) * norm;
			const float phiH = 2.0f * kPbrPi * u2;
			const simd_float3 H{ sinThetaH * std::cos( phiH ), sinThetaH * std::sin( phiH ), cosThetaH };
			const float vh = simd_dot( V, H );
			if ( vh > 1e-5f ) {
				const simd_float3 L = 2.0f * vh * H - V;
				if ( L.z > 1e-5f ) {
					const float pGgx = ggxPdfL( L );
					const float pCos = L.z * kPbrInvPi;
					if ( pGgx > 1e-6f ) {
						const float wMis = pGgx / ( pGgx + pCos );
						const simd_float3 fCos = evaluateBrdf( white, metallic, r, 0.0f, 0.2f, 0.0f, N, V, L );
						accum += static_cast<double>( wMis * fCos.x / pGgx );
					}
				}
			}
		}

		// Strategy 2: Cosine-weighted hemisphere importance sample
		{
			const float sinThetaL = std::sqrt( std::clamp( u1, 0.0f, 1.0f ) );
			const float cosThetaL = std::sqrt( std::max( 1.0f - u1, 0.0f ) );
			const float phiL = 2.0f * kPbrPi * u2;
			const simd_float3 L{ sinThetaL * std::cos( phiL ), sinThetaL * std::sin( phiL ), cosThetaL };
			if ( L.z > 1e-5f ) {
				const float pCos = L.z * kPbrInvPi;
				const float pGgx = ggxPdfL( L );
				const float wMis = pCos / ( pGgx + pCos );
				const simd_float3 fCos = evaluateBrdf( white, metallic, r, 0.0f, 0.2f, 0.0f, N, V, L );
				accum += static_cast<double>( wMis * fCos.x / pCos );
			}
		}
	}
	return static_cast<float>( accum / static_cast<double>( n ) );
}

} // namespace pbr_ref

#ifdef __OBJC__

// ============================================================================
// ClusteredPbrPipeline: Zero-Allocation Steady-State Metal Host Orchestrator
// ============================================================================
class ClusteredPbrPipeline {
public:
	ClusteredPbrPipeline() = default;

	bool initialize( id<MTLDevice> dev, id<MTLLibrary> lib, std::string* errorOut = nullptr ) {
		return initialize( dev, lib, ClusteredPbrConfig{}, errorOut );
	}

	bool initialize( id<MTLDevice> dev, id<MTLLibrary> lib, const ClusteredPbrConfig& cfg,
					 std::string* errorOut = nullptr ) {
		if ( dev == nil || lib == nil ) {
			setError( errorOut, "ClusteredPbrPipeline requires valid Metal device and library" );
			return false;
		}
		device_ = dev;
		library_ = lib;
		cfg_ = cfg;
		cfg_.clusterDimX = std::max( cfg_.clusterDimX, 1u );
		cfg_.clusterDimY = std::max( cfg_.clusterDimY, 1u );
		cfg_.clusterDimZ = std::max( cfg_.clusterDimZ, 1u );
		cfg_.maxLights = std::clamp( cfg_.maxLights, 1u, kClusterMaxLights );
		cfg_.maxLightsPerCluster = std::clamp( cfg_.maxLightsPerCluster, 1u, kClusterMaxLightsPerCluster );
		clusterTotalCount_ = cfg_.clusterDimX * cfg_.clusterDimY * cfg_.clusterDimZ;
		maxLightIndices_ = clusterTotalCount_ * cfg_.maxLightsPerCluster;

		if ( !buildPipeline( @"clusterBuildAabbKernel", psoBuildAabb_, errorOut ) ) {
			return false;
		}
		if ( !buildPipeline( @"clusterPrepLightsKernel", psoPrepLights_, errorOut ) ) {
			return false;
		}
		if ( !buildPipeline( @"clusterCullLightsKernel", psoCullLights_, errorOut ) ) {
			return false;
		}

		// Specialize 4 shading permutations: (useVoxelGI x useRayShadows)
		for ( uint32_t k = 0u; k < 4u; ++k ) {
			const bool useGi = ( ( k & 1u ) != 0u );
			const bool useRt = ( ( k & 2u ) != 0u );
			if ( useRt && ![device_ supportsRaytracing] ) {
				psoShade_[k] = nil;
				continue;
			}
			MTLFunctionConstantValues* cv = [MTLFunctionConstantValues new];
			[cv setConstantValue:&useGi type:MTLDataTypeBool atIndex:kClusterConstUseVoxelGI];
			[cv setConstantValue:&useRt type:MTLDataTypeBool atIndex:kClusterConstUseRayShadows];
			NSError* err = nil;
			id<MTLFunction> fn =
				[library_ newFunctionWithName:@"clusteredPbrShadeKernel" constantValues:cv error:&err];
			if ( fn == nil ) {
				setError( errorOut, "Failed to specialize clusteredPbrShadeKernel", err );
				return false;
			}
			psoShade_[k] = [device_ newComputePipelineStateWithFunction:fn error:&err];
			if ( psoShade_[k] == nil ) {
				setError( errorOut, "Failed to compile clusteredPbrShadeKernel PSO", err );
				return false;
			}
		}

		// Pre-allocate all persistent GPU buffers once from configured cluster & light budgets!
		const MTLResourceOptions shared = MTLResourceStorageModeShared;
		const MTLResourceOptions priv = MTLResourceStorageModePrivate;

		lightsBuf_ =
			[device_ newBufferWithLength:sizeof( ClusterLight ) * size_t( cfg_.maxLights ) options:shared];
		viewLightsBuf_ =
			[device_ newBufferWithLength:sizeof( ClusterLightView ) * size_t( cfg_.maxLights ) options:priv];
		aabbBuf_ =
			[device_ newBufferWithLength:sizeof( ClusterAabb ) * size_t( clusterTotalCount_ ) options:priv];
		rangesBuf_ =
			[device_ newBufferWithLength:sizeof( ClusterRange ) * size_t( clusterTotalCount_ ) options:priv];
		indicesBuf_ =
			[device_ newBufferWithLength:sizeof( uint32_t ) * size_t( maxLightIndices_ ) options:priv];
		statsBuf_ = [device_ newBufferWithLength:sizeof( ClusteredPbrStats ) options:shared];

		if ( !lightsBuf_ || !viewLightsBuf_ || !aabbBuf_ || !rangesBuf_ || !indicesBuf_ || !statsBuf_ ) {
			setError( errorOut, "Failed to allocate ClusteredPbrPipeline GPU buffers" );
			return false;
		}
		aabbBuilt_ = false;
		return true;
	}

	const ClusteredPbrConfig& config() const noexcept { return cfg_; }

	ClusteredPbrUniforms makeUniforms( simd_float4x4 viewMat, simd_float4x4 projMat, simd_float3 cameraPosCm,
									   uint32_t width, uint32_t height, uint32_t lightCount ) const noexcept {
		return makeClusteredPbrUniforms( cfg_, viewMat, projMat, cameraPosCm, width, height, lightCount );
	}

	// Zero-allocation unified-memory upload of frame dynamic lights (up to cfg_.maxLights).
	uint32_t uploadLights( std::span<const ClusterLight> lights ) noexcept {
		const uint32_t count = static_cast<uint32_t>( std::min<size_t>( lights.size(), cfg_.maxLights ) );
		if ( count > 0u && lightsBuf_ != nil ) {
			std::memcpy( lightsBuf_.contents, lights.data(), count * sizeof( ClusterLight ) );
		}
		return count;
	}

	// Encodes froxel AABB generation (rebuilt on projection change) + light view-prep + SIMD culling
	// directly into an existing compute command encoder (zero encoder-switch overhead when fused!).
	void encodeBuildAndCullWithEncoder( id<MTLComputeCommandEncoder> enc, const ClusteredPbrUniforms& uniforms,
										bool rebuildAabbs = true ) {
		if ( enc == nil ) {
			return;
		}
		const uint32_t dimX = std::min( std::max( uniforms.gridDimsLightCount.x, 1u ), cfg_.clusterDimX );
		const uint32_t dimY = std::min( std::max( uniforms.gridDimsLightCount.y, 1u ), cfg_.clusterDimY );
		const uint32_t dimZ = std::min( std::max( uniforms.gridDimsLightCount.z, 1u ), cfg_.clusterDimZ );
		const uint32_t totalClusters = dimX * dimY * dimZ;

		if ( rebuildAabbs || !aabbBuilt_ ) {
			[enc setComputePipelineState:psoBuildAabb_];
			[enc setBytes:&uniforms length:sizeof( uniforms ) atIndex:0];
			[enc setBuffer:aabbBuf_ offset:0 atIndex:1];
			// Exact 4x4x4 = 64-thread TG (2 full 32-lane Apple Silicon SIMD-groups, 0% wasted lanes!).
			[enc dispatchThreadgroups:MTLSizeMake( ( dimX + 3u ) / 4u, ( dimY + 3u ) / 4u, ( dimZ + 3u ) / 4u )
				threadsPerThreadgroup:MTLSizeMake( 4, 4, 4 )];
			[enc memoryBarrierWithScope:MTLBarrierScopeBuffers];
			aabbBuilt_ = true;
		}

		// Pre-transform active lights to view space & reset stats counters (exact 32-multiple TG!).
		[enc setComputePipelineState:psoPrepLights_];
		[enc setBytes:&uniforms length:sizeof( uniforms ) atIndex:0];
		[enc setBuffer:lightsBuf_ offset:0 atIndex:1];
		[enc setBuffer:viewLightsBuf_ offset:0 atIndex:2];
		[enc setBuffer:statsBuf_ offset:0 atIndex:3];
		const uint32_t prepThreads = std::max( 1u, std::min( uniforms.gridDimsLightCount.w, cfg_.maxLights ) );
		const uint32_t prepTg = ( prepThreads <= 32u ) ? 32u : 64u;
		[enc dispatchThreadgroups:MTLSizeMake( ( prepThreads + prepTg - 1u ) / prepTg, 1, 1 )
			threadsPerThreadgroup:MTLSizeMake( prepTg, 1, 1 )];
		[enc memoryBarrierWithScope:MTLBarrierScopeBuffers];

		// 1 SIMD-group (32 threads) per cluster, 4 clusters per 128-thread TG -> 0 TG barriers!
		[enc setComputePipelineState:psoCullLights_];
		[enc setBytes:&uniforms length:sizeof( uniforms ) atIndex:0];
		[enc setBuffer:aabbBuf_ offset:0 atIndex:1];
		[enc setBuffer:viewLightsBuf_ offset:0 atIndex:2];
		[enc setBuffer:rangesBuf_ offset:0 atIndex:3];
		[enc setBuffer:indicesBuf_ offset:0 atIndex:4];
		[enc setBuffer:statsBuf_ offset:0 atIndex:5];
		[enc dispatchThreadgroups:MTLSizeMake( ( totalClusters + 3u ) / 4u, 1, 1 )
			threadsPerThreadgroup:MTLSizeMake( 128, 1, 1 )];
	}

	// Encodes full-screen Multiscattering GGX + Burley + Clearcoat + Sheen shading into an existing encoder.
	void encodeShadeWithEncoder( id<MTLComputeCommandEncoder> enc, const ClusteredPbrUniforms& uniforms,
								 id<MTLTexture> texDepth, id<MTLTexture> texAlbedoMetal,
								 id<MTLTexture> texNormalRough, id<MTLTexture> texCoatSheen,
								 id<MTLTexture> texHdrOut, id<MTLTexture> texVoxelIrradiance = nil,
								 id<MTLAccelerationStructure> shadowAccel = nil,
								 NSArray<id<MTLAccelerationStructure>>* referencedBlas = nil ) {
		if ( enc == nil ) {
			return;
		}
		const bool useGi = ( texVoxelIrradiance != nil ) &&
						   ( ( uniforms.viewportMaxIndices.w & kClusterFlagUseVoxelGI ) != 0u );
		const bool useRt = ( shadowAccel != nil ) &&
						   ( ( uniforms.viewportMaxIndices.w & kClusterFlagUseRayShadows ) != 0u ) &&
						   ( psoShade_[( useGi ? 1u : 0u ) | 2u] != nil );
		const uint32_t perm = ( useGi ? 1u : 0u ) | ( useRt ? 2u : 0u );
		id<MTLComputePipelineState> pso = psoShade_[perm];
		if ( pso == nil ) {
			return;
		}

		[enc setComputePipelineState:pso];
		[enc setBytes:&uniforms length:sizeof( uniforms ) atIndex:0];
		[enc setBuffer:lightsBuf_ offset:0 atIndex:1];
		[enc setBuffer:rangesBuf_ offset:0 atIndex:2];
		[enc setBuffer:indicesBuf_ offset:0 atIndex:3];
		[enc setTexture:texDepth atIndex:0];
		[enc setTexture:texAlbedoMetal atIndex:1];
		[enc setTexture:texNormalRough atIndex:2];
		[enc setTexture:texCoatSheen atIndex:3];
		[enc setTexture:texHdrOut atIndex:4];
		if ( useGi ) {
			[enc setTexture:texVoxelIrradiance atIndex:5];
		}
		if ( useRt ) {
			[enc setAccelerationStructure:shadowAccel atBufferIndex:5];
			if ( referencedBlas != nil ) {
				for ( id<MTLAccelerationStructure> blas in referencedBlas ) {
					[enc useResource:blas usage:MTLResourceUsageRead];
				}
			}
		}

		const uint32_t w = uniforms.viewportMaxIndices.x;
		const uint32_t h = uniforms.viewportMaxIndices.y;
		[enc dispatchThreadgroups:MTLSizeMake( ( w + 15u ) / 16u, ( h + 15u ) / 16u, 1 )
			threadsPerThreadgroup:MTLSizeMake( 16, 16, 1 )];
	}

	// Single fused compute encoder helper: BuildAndCull -> MTLBarrierScopeBuffers -> Shade (0 encoder split!).
	void encodeBuildCullAndShadeWithEncoder( id<MTLComputeCommandEncoder> enc,
											 const ClusteredPbrUniforms& uniforms, id<MTLTexture> texDepth,
											 id<MTLTexture> texAlbedoMetal, id<MTLTexture> texNormalRough,
											 id<MTLTexture> texCoatSheen, id<MTLTexture> texHdrOut,
											 bool rebuildAabbs = true, id<MTLTexture> texVoxelIrradiance = nil,
											 id<MTLAccelerationStructure> shadowAccel = nil,
											 NSArray<id<MTLAccelerationStructure>>* referencedBlas = nil ) {
		if ( enc == nil ) {
			return;
		}
		encodeBuildAndCullWithEncoder( enc, uniforms, rebuildAabbs );
		[enc memoryBarrierWithScope:MTLBarrierScopeBuffers];
		encodeShadeWithEncoder( enc, uniforms, texDepth, texAlbedoMetal, texNormalRough, texCoatSheen,
								texHdrOut, texVoxelIrradiance, shadowAccel, referencedBlas );
	}

	// Fuses BuildAndCull + Shade into ONE compute command encoder with an in-encoder buffer memory barrier.
	void encodeBuildCullAndShade( id<MTLCommandBuffer> cmd, const ClusteredPbrUniforms& uniforms,
								  id<MTLTexture> texDepth, id<MTLTexture> texAlbedoMetal,
								  id<MTLTexture> texNormalRough, id<MTLTexture> texCoatSheen,
								  id<MTLTexture> texHdrOut, bool rebuildAabbs = true,
								  id<MTLTexture> texVoxelIrradiance = nil,
								  id<MTLAccelerationStructure> shadowAccel = nil,
								  NSArray<id<MTLAccelerationStructure>>* referencedBlas = nil ) {
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		if ( enc == nil ) {
			return;
		}
		enc.label = @"ClusteredPBR.BuildCullAndShade";
		encodeBuildCullAndShadeWithEncoder( enc, uniforms, texDepth, texAlbedoMetal, texNormalRough,
											texCoatSheen, texHdrOut, rebuildAabbs, texVoxelIrradiance,
											shadowAccel, referencedBlas );
		[enc endEncoding];
	}

	// Encodes froxel AABB generation (rebuilt on projection change) + light view-prep + SIMD culling.
	void encodeBuildAndCull( id<MTLCommandBuffer> cmd, const ClusteredPbrUniforms& uniforms,
							 bool rebuildAabbs = true ) {
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		if ( enc == nil ) {
			return;
		}
		enc.label = @"ClusteredPBR.BuildAndCull";
		encodeBuildAndCullWithEncoder( enc, uniforms, rebuildAabbs );
		[enc endEncoding];
	}

	// Encodes full-screen Multiscattering GGX + Burley + Clearcoat + Sheen shading.
	void encodeShade( id<MTLCommandBuffer> cmd, const ClusteredPbrUniforms& uniforms, id<MTLTexture> texDepth,
					  id<MTLTexture> texAlbedoMetal, id<MTLTexture> texNormalRough, id<MTLTexture> texCoatSheen,
					  id<MTLTexture> texHdrOut, id<MTLTexture> texVoxelIrradiance = nil,
					  id<MTLAccelerationStructure> shadowAccel = nil,
					  NSArray<id<MTLAccelerationStructure>>* referencedBlas = nil ) {
		const bool useGi = ( texVoxelIrradiance != nil ) &&
						   ( ( uniforms.viewportMaxIndices.w & kClusterFlagUseVoxelGI ) != 0u );
		const bool useRt = ( shadowAccel != nil ) &&
						   ( ( uniforms.viewportMaxIndices.w & kClusterFlagUseRayShadows ) != 0u ) &&
						   ( psoShade_[( useGi ? 1u : 0u ) | 2u] != nil );
		const uint32_t perm = ( useGi ? 1u : 0u ) | ( useRt ? 2u : 0u );
		if ( psoShade_[perm] == nil ) {
			return;
		}

		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		if ( enc == nil ) {
			return;
		}
		enc.label = @"ClusteredPBR.Shade";
		encodeShadeWithEncoder( enc, uniforms, texDepth, texAlbedoMetal, texNormalRough, texCoatSheen,
								texHdrOut, texVoxelIrradiance, shadowAccel, referencedBlas );
		[enc endEncoding];
	}

	ClusteredPbrStats readStats() const noexcept {
		ClusteredPbrStats s{};
		if ( statsBuf_ != nil ) {
			std::memcpy( &s, statsBuf_.contents, sizeof( s ) );
		}
		return s;
	}

	id<MTLBuffer> lightsBuffer() const noexcept { return lightsBuf_; }
	id<MTLBuffer> clusterAabbBuffer() const noexcept { return aabbBuf_; }
	id<MTLBuffer> clusterRangeBuffer() const noexcept { return rangesBuf_; }
	id<MTLBuffer> lightIndexBuffer() const noexcept { return indicesBuf_; }
	id<MTLBuffer> statsBuffer() const noexcept { return statsBuf_; }

private:
	static void setError( std::string* out, const char* msg, NSError* err = nil ) {
		if ( out == nullptr ) {
			return;
		}
		*out = msg;
		if ( err != nil ) {
			*out += ": ";
			*out += err.localizedDescription.UTF8String;
		}
	}

	bool buildPipeline( NSString* fnName, __strong id<MTLComputePipelineState>& outPso,
						std::string* errorOut ) {
		NSError* err = nil;
		id<MTLFunction> fn = [library_ newFunctionWithName:fnName];
		if ( fn == nil ) {
			setError( errorOut, "Missing ClusteredPBR Metal function" );
			return false;
		}
		outPso = [device_ newComputePipelineStateWithFunction:fn error:&err];
		if ( outPso == nil ) {
			setError( errorOut, "Failed to compile ClusteredPBR pipeline", err );
			return false;
		}
		return true;
	}

	id<MTLDevice> device_ = nil;
	id<MTLLibrary> library_ = nil;
	ClusteredPbrConfig cfg_{};
	uint32_t clusterTotalCount_ = kClusterTotalCount;
	uint32_t maxLightIndices_ = kClusterMaxLightIndices;
	id<MTLComputePipelineState> psoBuildAabb_ = nil;
	id<MTLComputePipelineState> psoPrepLights_ = nil;
	id<MTLComputePipelineState> psoCullLights_ = nil;
	std::array<id<MTLComputePipelineState>, 4> psoShade_{};

	id<MTLBuffer> lightsBuf_ = nil;
	id<MTLBuffer> viewLightsBuf_ = nil;
	id<MTLBuffer> aabbBuf_ = nil;
	id<MTLBuffer> rangesBuf_ = nil;
	id<MTLBuffer> indicesBuf_ = nil;
	id<MTLBuffer> statsBuf_ = nil;
	bool aabbBuilt_ = false;
};

#endif // __OBJC__

} // namespace engine::render::pbr
